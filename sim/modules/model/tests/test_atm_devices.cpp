// ATM devices from their documents, run end to end through the reference's own models.
//
// PROVENANCE: ours. The devices are the library's documents (library/devices/atm.json); every
// module runs the reference's own process model, compiled verbatim in sim/modules/refport. What
// each case expects is read off those models' code and cited by file and line.

#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <variant>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "json_codec.hpp"
#include "netlab/apps/config.hpp"
#include "netlab/kernel/event.hpp"
#include "netlab/model/device_instance.hpp"
#include "netlab/model/model.hpp"
#include "netlab/process/module.hpp"
#include "netlab/registry/all_models.hpp"

namespace fs = std::filesystem;
using namespace netlab;
using netlab::model::NodeModel;

namespace {

std::string read_file(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    REQUIRE(in.good());
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

model::Model load_atm_family() {
    auto m = model::json::from_json(read_file(fs::path(NLM_DEVICE_LIB_DIR) / "atm.json"));
    REQUIRE(m.has_value());
    return std::move(*m);
}

const NodeModel& device(const model::Model& fam, const char* name) {
    for (const auto& nm : fam.node_models)
        if (nm.name == name) return nm;
    FAIL("no device " << name);
    throw;
}

struct ModuleState {
    std::string device, module, model, state;
    std::uint64_t invocations = 0;
    std::size_t processes = 0;
    bool operator==(const ModuleState&) const = default;
};

struct AtmRun {
    bool ok = false;
    bool ended = false;
    std::string end_message;
    std::vector<std::string> errors;
    std::vector<ModuleState> modules;
};

struct AtmCfg {
    double until = 0.04;
    std::uint32_t partitions = 1, threads = 1;
};

// atm_uni_src_adv -- atm4_crossconn_adv -- atm_uni_dest_adv, each from its own document, on
// 155.52 Mbit/s duplex links of 1 us between pt_0/pr_0 and the switch's ports 0 and 1.
AtmRun run_atm_uni(const AtmCfg& c) {
    const auto fam = load_atm_family();
    process::NetworkConfig nc{};
    nc.partitions = c.partitions;
    nc.threads = c.threads;
    process::Network net(nc);
    auto env = std::make_shared<apps::AppsEnv>();
    const auto reg = registry::register_all_process_models(net, env);
    REQUIRE(reg.refusals.empty());

    auto src = model::instantiate_device(net, device(fam, "atm_uni_src_adv"), "src");
    auto sw = model::instantiate_device(net, device(fam, "atm4_crossconn_adv"), "sw");
    auto dst = model::instantiate_device(net, device(fam, "atm_uni_dest_adv"), "dst");
    REQUIRE(src.has_value());
    REQUIRE(sw.has_value());
    REQUIRE(dst.has_value());
    process::LinkAttrs la;
    la.data_rate = 155.52e6;
    la.delay = SimTime::from_us(1);
    REQUIRE(net.add_link("src_sw", process::LinkEnds{src->module("pt_0"), src->module("pr_0"), sw->module("pt_0"),
                                                      sw->module("pr_0")}, la).has_value());
    REQUIRE(net.add_link("sw_dst", process::LinkEnds{sw->module("pt_1"), sw->module("pr_1"), dst->module("pt_0"),
                                                      dst->module("pr_0")}, la).has_value());

    AtmRun out;
    out.ok = net.run_until(SimTime::from_seconds(c.until), false).has_value();
    out.ended = net.sim_ended();
    out.end_message = net.end_message();
    for (const auto& e : net.errors()) out.errors.push_back(e.message);
    const std::pair<const char*, const model::DeviceInstance*> devs[] = {{"src", &*src}, {"sw", &*sw}, {"dst", &*dst}};
    for (const auto& [dev, inst] : devs)
        for (const auto& [name, id] : inst->modules) {
            process::ProcessorModule* m = net.module(id);
            if (m == nullptr) continue;
            process::Process* root = m->process(m->root());
            if (root == nullptr) continue;
            const auto pm = net.attr(id, "process model");
            if (!pm || !std::holds_alternative<std::string>(*pm)) continue;
            out.modules.push_back({dev, name, std::get<std::string>(*pm),
                                   std::string(root->engine().state_name()), root->engine().invocations(),
                                   m->live_processes()});
        }
    return out;
}

// What the three do in their first 40 ms. At 50 ms the source's call control asks its AAL for the
// signalling channel, and the SSCOP child's first BGN sets `PDU Parameters` with op_pk_fd_set's
// struct form (ref/src/ams_aal_sscop.pr.c:1383-1385), which is refused by name
// (refport/src/opnet_c_shim.cpp, op_pk_fd_set) and aborts; so no cell and no call yet. Measured
// 2026-12-23 under NETLAB_EVENT_ORDER=lineage, GCC 15.2.0 Debug ASan/UBSan.
const std::vector<ModuleState>& expected_at_40ms() {
    static const std::vector<ModuleState> v = [] {
        std::vector<ModuleState> out;
        const auto stack = [&out](const char* dev) {
            out.push_back({dev, "AAL", "ams_aal_disp_v3", "dispatch", 3, 1});
            out.push_back({dev, "ATM_call_control", "ams_atm_call_control", "idle", 4, 1});
            out.push_back({dev, "ATM_layer", "ams_atm_layer_v3", "wait", 6, 1});
        };
        const auto tail = [&out](const char* dev) {
            out.push_back({dev, "ATM_sig", "ams_atm_signaling", "INIT 2", 2, 1});
            out.push_back({dev, "ATM_switch", "ams_atm_sw_v3", "Wait", 3, 1});
            out.push_back({dev, "ATM_trans", "ams_atm_trans_v3", "wait", 4, 1});
        };
        stack("src");
        tail("src");
        out.push_back({"src", "pr_0", "eth_pt_rx", "idle", 1, 1});
        out.push_back({"src", "pt_0", "eth_pt_tx", "idle", 1, 1});
        out.push_back({"src", "traf_src", "ams_traf_gen_v3", "wait", 2, 1});
        stack("sw");
        out.push_back({"sw", "ATM_rte", "ams_atm_rte", "DV_based", 1, 2});
        tail("sw");
        for (const char* p : {"pr_0", "pr_1", "pr_2", "pr_3"}) out.push_back({"sw", p, "eth_pt_rx", "idle", 1, 1});
        for (const char* p : {"pt_0", "pt_1", "pt_2", "pt_3"}) out.push_back({"sw", p, "eth_pt_tx", "idle", 1, 1});
        stack("dst");
        tail("dst");
        out.push_back({"dst", "pr_0", "eth_pt_rx", "idle", 1, 1});
        out.push_back({"dst", "pt_0", "eth_pt_tx", "idle", 1, 1});
        out.push_back({"dst", "traf_sink", "ams_traf_sink_v3", "sink", 2, 1});
        return out;
    }();
    return v;
}

}  // namespace

TEST_CASE("an ATM UNI source, switch and destination from their documents leave t = 0 and configure",
          "[devices][atm]") {
    if (kernel::default_event_order() == kernel::EventOrder::Source) {
        // Each ATM document creates its layer before its switch, and the layer waits for the
        // switch by rescheduling itself for the current instant (ams_atm_layer_v3.pr.c:330-372).
        // This kernel's default order runs that first, from the lower module id, and the switch
        // never runs, so the layer is refused by name before it starts (finding K72,
        // refport/src/refport_atm_devices.cpp, declare_atm_layer).
        const AtmRun r = run_atm_uni(AtmCfg{});
        CHECK_FALSE(r.ok);
        REQUIRE_FALSE(r.errors.empty());
        CHECK(r.errors.front().find("ams_atm_layer_v3") != std::string::npos);
        CHECK(r.errors.front().find("finding K72") != std::string::npos);
        return;
    }
    // Under the reference's order (netlab_atm_devices_lineage_tests): the run reaches 40 ms, which
    // under the default it never does -- each layer stopped rescheduling once its switch set
    // `vp_state_configured` -- and every module is where the reference's code leaves it then,
    // the switch's router with its distance-vector child (ref/src/ams_atm_rte.pr.c:239).
    const AtmRun r = run_atm_uni(AtmCfg{});
    INFO("end: " << r.end_message);
    for (const auto& e : r.errors) INFO("error: " << e);
    CHECK(r.ok);
    CHECK_FALSE(r.ended);
    CHECK(r.errors.empty());
    CHECK(r.modules == expected_at_40ms());
}

TEST_CASE("the ATM UNI device run is the same at every thread count", "[devices][atm][determinism]") {
    // One partition: every ATM device model keeps network-wide state, and a second partition is
    // refused by name (refport/src/refport_fsm.cpp, finding K50).
    if (kernel::default_event_order() == kernel::EventOrder::Source) SKIP("finding K72: the case above");
    const AtmRun one = run_atm_uni(AtmCfg{.until = 0.04, .partitions = 1, .threads = 1});
    for (std::uint32_t t : {2u, 4u}) {
        INFO("threads " << t);
        const AtmRun r = run_atm_uni(AtmCfg{.until = 0.04, .partitions = 1, .threads = t});
        CHECK(r.ok == one.ok);
        CHECK(r.errors == one.errors);
        CHECK(r.modules == one.modules);
    }
    CHECK(one.modules == expected_at_40ms());
}
