// The library's UMTS core-network devices that hold the reference's umts_gtp and umts_sgsn -- the
// three GGSNs and the three SGSN gateways -- built from their device documents and run (D3).
//
// What is asserted is what each does today, read from its code and measured on this tree (GCC 15.2
// Debug, ASan and UBSan, 2026-12-30). Their modules start in the node model's object order since
// finding K192 closed: `udp` (obj [2]) and `ip` come before `gtp`, so UDP and IP have taken their
// begsim steps when the GTP asks UDP for its ports at `init_before_ip1` (ref/src/umts_gtp.pr.c:728,
// :775-786) and looks for its node's IP at `init1` (:570, :387-404). Until K192 closed, the GTP,
// first in name order, asked before UDP had left `init`, and every one of the six ended there.
//  - A GGSN runs as an SGSN, because the document's `UMTS node type` is not applied yet (finding
//    K181). As an SGSN its GTP looks for its node's SGSN process ("umts_protocol" = "cn"), which a
//    GGSN does not hold, and reads the nil handle the empty list gives it (umts_gtp.pr.c:446-456,
//    from `init_before_ip1`'s exit; finding K179): refused by name
//    (netlab_device_umts_ggsn_as_sgsn_nil_handle).
//  - The gateways, and the GGSNs given their node type here, end at t = 0 when the GTP finds no
//    loopback address (:3401-3421): the documents' loopback rows are carried and not applied (K181),
//    and the address is the scenario's (K180).
//  - Given a loopback as well, a GGSN with no SGSN in the network ends on the reference's own
//    "Wrong Core Netwrok Configuration" (:1124-1135): it is the configuration that is wrong.
// Beyond what is asserted: given a loopback, the atm8 GGSN and the three gateways fault in
// ams_ipif_v4 (nato.ex.c:607, through ip_rtab_intf_lower_layer_address_register) on the
// network-wide address table this product's IP does not build; branch sim/ip-address-table builds
// it.
//
// Our own code; the models it asserts on are the reference's (refport/ref/src/umts_gtp.pr.c,
// umts_sgsn.pr.c).
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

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

// The settings the device library does not apply yet: the GGSN's node type (finding K181), and a
// loopback with an address (K181 for the row, K180 for the address). STANDS IN until the branch
// that applies the documents' module attributes (C) lands, and the loopback's address until K180
// closes.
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

}  // namespace

// What the GTP ends on when its node's loopback has no address (umts_gtp.pr.c:3421).
constexpr const char* kLoopbackEnd =
    "Error in GTP process model: The IP address of the loopback interface cannot be read. Simulation will stop, "
    "please see simulation log for details.";
// What it ends on when no GSN of the other kind is in the network (umts_gtp.pr.c:1133).
constexpr const char* kWrongCoreEnd =
    "Error in GTP process model: Wrong Core Netwrok Configuration. Simulation will stop, please see simulation log "
    "for details.";
// op_sim_end leaves the invocation by an exception (finding K42); from an exit executive the engine
// then also records that the chain did not block (sim/modules/process/src/fsm.cpp:276-282).
constexpr const char* kChainBroken = "returned without blocking in an unforced state";

bool has_error(const UmtsRun& r, std::string_view text) {
    return std::any_of(r.errors.begin(), r.errors.end(),
                       [&](const std::string& e) { return e.find(text) != std::string::npos; });
}

// Under the documents as they are, the gateways: UDP's ports and the SGSN's own zero-time chain
// (INIT, three `init_before_ip`, INIT2) reach WAIT, and the GTP's `init2` finds no loopback.
TEST_CASE("each library SGSN gateway ends at t = 0 when its GTP reads no loopback address",
          "[devices][coverage][umts]") {
    for (const char* name : kSgsnGateways) {
        INFO("device " << name);
        const UmtsRun r = run_umts({{name, {}}});
        CHECK(r.ran);
        CHECK(r.ended);
        CHECK(r.end_time == 0.0);
        CHECK(r.end_message == kLoopbackEnd);
        CHECK(r.gtp_state == "init2");
        CHECK(r.sgsn_state == "WAIT");
        CHECK(r.ip_state == "inactive");  // the document carries no interface row
        REQUIRE(r.errors.size() == 1);
        CHECK(has_error(r, kChainBroken));
    }
}

// A GGSN under the documents runs as an SGSN (K181) and reads a nil process handle (K179). The
// abort is checked by ctest, netlab_device_umts_ggsn_as_sgsn_nil_handle.
TEST_CASE("a library GGSN under the documents runs as an SGSN and reads a nil process handle: refused by name",
          "[.umts_ggsn_as_sgsn_abort]") {
    (void)run_umts({{"umts_ggsn_slip8_adv", {}}});
    FAIL("the run returned");
}

// With the node type the GGSN node models set (K181), supplied here by Helper: the GTP finds its
// node's one IP at `init1`, sets its UDP ports up, and ends at `init2` on the loopback. With a
// loopback as well, the two GGSNs without ATM reach `init3` and end on the reference's own check
// that a GSN of the other kind is in the network.
TEST_CASE("a library GGSN given its node type ends on its loopback, and given one on the network's SGSNs",
          "[devices][coverage][umts]") {
    for (const char* name : kGgsns) {
        INFO("device " << name);
        const UmtsRun r = run_umts({{name, {true, ""}}});
        CHECK(r.ended);
        CHECK(r.end_time == 0.0);
        CHECK(r.end_message == kLoopbackEnd);
        CHECK(r.gtp_state == "init2");
        CHECK(r.ip_state == "inactive");
        REQUIRE(r.errors.size() == 1);
        CHECK(has_error(r, kChainBroken));
    }
    for (const char* name : {"umts_ggsn_slip8_adv", "umts_ggsn_ethernet2_slip8_adv"}) {
        INFO("device " << name << " with a loopback");
        const UmtsRun r = run_umts({{name, {true, "192.168.10.1"}}});
        CHECK(r.ended);
        CHECK(r.end_time == 0.0);
        CHECK(r.end_message == kWrongCoreEnd);
        CHECK(r.gtp_state == "init3");
        CHECK(r.ip_state == "idle");
        REQUIRE(r.errors.size() == 1);
        CHECK(has_error(r, kChainBroken));
    }
}

// One partition, any thread count: the same. umts_gtp and umts_sgsn reach network-wide state and
// are refused in more than one partition (finding K50; src/ref_network_wide_models.inc).
TEST_CASE("a library UMTS device's run is the same at every thread count", "[devices][coverage][umts]") {
    const std::pair<const char*, Helper> cases[] = {{"umts_ggsn_slip8_adv", {true, "192.168.10.1"}},
                                                    {"umts_sgsn_ethernet_atm_slip9_adv", {}}};
    for (const auto& [name, h] : cases) {
        INFO("device " << name);
        const UmtsRun one = run_umts({{name, h}}, 1);
        for (const std::uint32_t t : {2u, 4u}) {
            INFO("threads " << t);
            CHECK(run_umts({{name, h}}, t) == one);
        }
    }
}
