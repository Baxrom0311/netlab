// The library's UMTS core-network devices that hold the reference's umts_gtp and umts_sgsn, built
// from their device documents and run (D3).
//
// MEASURE: this file is being written from runs; the hidden case below prints what each device
// does, and the assertions follow from it.
//
// Our own code; the models it asserts on are the reference's (refport/ref/src/umts_gtp.pr.c,
// umts_sgsn.pr.c).
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include <sys/wait.h>
#include <unistd.h>

#include <catch2/catch_test_macros.hpp>

#include "json_codec.hpp"
#include "netlab/apps/config.hpp"
#include "netlab/ip/config.hpp"
#include "netlab/model/device_instance.hpp"
#include "netlab/model/model.hpp"
#include "netlab/process/module.hpp"
#include "netlab/registry/all_models.hpp"

namespace fs = std::filesystem;
using namespace netlab;
using model::NodeModel;
using process::AttrValue;
using process::ObjId;

namespace {

std::string slurp(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    REQUIRE(in.good());
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

const std::vector<model::Model>& library() {
    static const std::vector<model::Model> lib = [] {
        const fs::path dir(NLM_DEVICE_LIB_DIR);
        std::vector<fs::path> files;
        for (const auto& e : fs::directory_iterator(dir))
            if (e.is_regular_file() && e.path().extension() == ".json") files.push_back(e.path());
        std::sort(files.begin(), files.end());
        std::vector<model::Model> out;
        for (const auto& f : files) {
            auto m = model::json::from_json(slurp(f));
            REQUIRE(m.has_value());
            out.push_back(std::move(*m));
        }
        REQUIRE(model::apply_module_attr_presets(out, slurp(dir / "module_attr_presets.tsv")).has_value());
        return out;
    }();
    return lib;
}

const NodeModel& device(std::string_view name) {
    for (const auto& m : library())
        for (const auto& nm : m.node_models)
            if (nm.name == name) return nm;
    FAIL("no device " << name);
    throw;  // unreachable
}

constexpr const char* kGgsns[] = {"umts_ggsn_slip8_adv", "umts_ggsn_ethernet2_slip8_adv",
                                  "umts_ggsn_atm8_ethernet8_slip8_adv"};
constexpr const char* kSgsnGateways[] = {"umts_sgsn_ethernet9_atm_slip_adv", "umts_sgsn_ethernet_atm9_slip_adv",
                                         "umts_sgsn_ethernet_atm_slip9_adv"};

// The settings the device library does not carry yet (finding K181): the GGSN's node type, and a
// loopback with an address. STANDS IN until branch sim/device-module-attrs lands the node models'
// module attributes, and an address for the loopback (finding K180).
struct Helper {
    bool ggsn = false;              // gtp's `UMTS node type` = GGSN (1), as the GGSN node models set
    std::string loopback;           // empty: none
};

struct UmtsRun {
    bool ran = false, ended = false;
    double end_time = -1;
    std::string end_message;
    std::string gtp_state, sgsn_state, ip_state;
    std::vector<std::string> errors;
    bool operator==(const UmtsRun&) const = default;
};

std::string root_state(process::Network& net, ObjId id) {
    if (id == process::kInvalidObjId) return {};
    process::ProcessorModule* m = net.module(id);
    process::Process* p = m != nullptr ? m->process(m->root()) : nullptr;
    return p != nullptr ? std::string(p->engine().state_name()) : std::string();
}

// One or more devices in one network, each with its helper settings, run 1 s.
UmtsRun run_umts(const std::vector<std::pair<std::string, Helper>>& nodes, std::uint32_t threads = 1) {
    process::Network net(process::NetworkConfig{.seed = 1, .threads = threads});
    auto env = std::make_shared<apps::AppsEnv>();
    const auto r = registry::register_all_process_models(net, env);
    REQUIRE(r.refusals.empty());
    REQUIRE(net.models().find("umts_gtp") != nullptr);
    REQUIRE(net.models().find("umts_sgsn") != nullptr);
    std::vector<model::DeviceInstance> insts;
    for (std::size_t i = 0; i < nodes.size(); ++i) {
        const auto& [name, h] = nodes[i];
        auto inst = model::instantiate_device(net, device(name), name + "_" + std::to_string(i));
        INFO((inst ? std::string() : inst.error().message));
        REQUIRE(inst.has_value());
        if (h.ggsn) net.set_attr(inst->module("gtp"), "UMTS node type", AttrValue{std::int64_t{1}});
        if (!h.loopback.empty()) {
            ip::NodeIpConfig c;
            ip::IfaceConfig lb = ip::default_loopback();
            lb.address = h.loopback;
            lb.subnet_mask = "255.255.255.255";
            c.loopbacks.push_back(lb);
            ip::apply_config(net, inst->module("ip"), c);
        }
        insts.push_back(std::move(*inst));
    }
    UmtsRun out;
    out.ran = static_cast<bool>(net.run_until(SimTime::from_seconds(1.0), false));
    out.ended = net.sim_ended();
    if (out.ended) {
        out.end_time = net.end_time().seconds();
        out.end_message = net.end_message();
    }
    out.gtp_state = root_state(net, insts.front().module("gtp"));
    ObjId sgsn = insts.front().module("sgsn");
    out.sgsn_state = root_state(net, sgsn);
    out.ip_state = root_state(net, insts.front().module("ip"));
    for (const auto& e : net.errors()) out.errors.push_back(e.message);
    return out;
}

void print(const std::string& what, const UmtsRun& r) {
    std::cout << "MEASURE " << what << ": ran=" << r.ran << " ended=" << r.ended << " t=" << r.end_time
              << " msg=[" << r.end_message << "] gtp=" << r.gtp_state << " sgsn=" << r.sgsn_state
              << " ip=" << r.ip_state << " errors=" << r.errors.size();
    for (const auto& e : r.errors) std::cout << " | " << e;
    std::cout << std::endl;
}

// Each measured run in a child of its own, so that one that aborts or faults is reported and the
// rest still run. MEASURE-ONLY: removed once the assertions are written.
void measure(const std::string& what, const std::vector<std::pair<std::string, Helper>>& nodes) {
    std::cout << std::flush;
    const pid_t pid = ::fork();
    if (pid == 0) {
        try {
            print(what, run_umts(nodes));
        } catch (...) {
            std::cout << "MEASURE " << what << ": threw (a REQUIRE failed)" << std::endl;
            std::_Exit(2);
        }
        std::_Exit(0);
    }
    int st = 0;
    (void)::waitpid(pid, &st, 0);
    std::cout << "MEASURE " << what << " child: " << (WIFEXITED(st) ? "exit " : "signal ")
              << (WIFEXITED(st) ? WEXITSTATUS(st) : WTERMSIG(st)) << std::endl;
}

}  // namespace

TEST_CASE("measure the UMTS devices", "[.umts_measure]") {
    for (const char* g : kGgsns) {
        measure(std::string(g) + " defaults", {{g, {}}});
        measure(std::string(g) + " +ggsn", {{g, {true, ""}}});
        measure(std::string(g) + " +ggsn+lb", {{g, {true, "192.168.10.1"}}});
        measure(std::string(g) + " +lb", {{g, {false, "192.168.10.1"}}});
    }
    for (const char* g : kSgsnGateways) {
        measure(std::string(g) + " defaults", {{g, {}}});
        measure(std::string(g) + " +lb", {{g, {false, "192.168.20.1"}}});
        measure(std::string(g) + " +lb with a GGSN",
                {{g, {false, "192.168.20.1"}}, {"umts_ggsn_slip8_adv", {true, "192.168.10.1"}}});
    }
    for (const char* r : {"umts_rnc_atm2_eth2_slip2_adv", "umts_rnc_ethernet_atm_slip_adv", "umts_sgsn_adv"})
        measure(std::string(r) + " defaults", {{r, {}}});
}

TEST_CASE("a library GGSN under the defaults runs as an SGSN and finds no higher layer: refused by name",
          "[.umts_ggsn_defaults_abort]") {
    (void)run_umts({{"umts_ggsn_slip8_adv", {}}});
    FAIL("the run returned");
}
