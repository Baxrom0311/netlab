// ATM devices from their documents, run end to end through the reference's own models.
//
// PROVENANCE: ours. The devices are the library's documents (library/devices/atm.json); every
// module runs the reference's own process model, compiled verbatim in sim/modules/refport. What
// each case expects is read off those models' code and cited by file and line.

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <memory>
#include <ostream>
#include <sstream>
#include <string>
#include <variant>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "json_codec.hpp"
#include "netlab/apps/config.hpp"
#include "netlab/model/device_instance.hpp"
#include "netlab/model/model.hpp"
#include "netlab/process/module.hpp"
#include "netlab/refport/ref_process.hpp"
#include "netlab/registry/all_models.hpp"

// ref/src/ams_atm_global_support.ex.c:143: what atm_spvx_conf's "ATM VC Record Routes" attribute
// sets (atm/atm_spvx_conf.pr.c:782-788 of the installation).
extern "C" void ams_atm_record_routes_set(int export_flag);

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
// So that a failed comparison names each module's state rather than printing `{?}`.
std::ostream& operator<<(std::ostream& o, const ModuleState& m) {
    return o << m.device << '.' << m.module << ' ' << m.model << " '" << m.state << "' x" << m.invocations << " p"
             << m.processes;
}

struct AtmRun {
    bool ok = false;
    bool ended = false;
    std::string end_message;
    std::vector<std::string> errors;
    std::vector<ModuleState> modules;
    // The samples of the two statistics that say a call completed and a packet arrived:
    // `ATM.Call Setup Time (sec)` of the source's call control (ref/src/ams_atm_call_control.pr.c,
    // op_stat_write at its CONNECT) and `ATM.Throughput (pkts)` of the destination's sink
    // (ref/src/ams_traf_sink_v3.pr.c, one per packet it takes), and the sink's
    // `ATM.Throughput (bits)` beside it: each packet's size, which says how many cells it took.
    std::vector<process::Sample> call_setups, sink_pkts, sink_bits;
};

struct AtmCfg {
    double until = 0.04;
    std::uint32_t partitions = 1, threads = 1;
    // The source's `Call Start Time`, when not the .pr.m's `constant (250)`.
    std::string call_start;
};

// Writes `value` to `name` in the first row of every compound on the way down `path` from `obj`,
// the way a user edits one leaf of a compound attribute.
void set_compound_leaf(process::Network& net, process::ObjId obj, const std::vector<std::string>& path,
                       const std::string& name, process::AttrValue value) {
    for (const auto& comp : path) {
        const auto c = net.attr(obj, comp);
        REQUIRE(c.has_value());
        REQUIRE(std::holds_alternative<process::ObjId>(*c));
        const auto& rows = net.object(std::get<process::ObjId>(*c)).children;
        REQUIRE_FALSE(rows.empty());
        obj = rows.front();
    }
    REQUIRE(net.attr(obj, name).has_value());
    net.set_attr(obj, name, std::move(value));
}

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
    // Finding K125: the switch's node model assigns four Per-Port Configuration rows, which the
    // device document does not carry; without them ports 1-3 read uninitialised QoS parameters.
    REQUIRE(netlab::refport::add_atm_switch_port_rows(net, sw->module("ATM_layer"), 4).has_value());
    process::LinkAttrs la;
    la.data_rate = 155.52e6;
    la.delay = SimTime::from_us(1);
    REQUIRE(net.add_link("src_sw", process::LinkEnds{src->module("pt_0"), src->module("pr_0"), sw->module("pt_0"),
                                                      sw->module("pr_0")}, la).has_value());
    REQUIRE(net.add_link("sw_dst", process::LinkEnds{sw->module("pt_1"), sw->module("pr_1"), dst->module("pt_0"),
                                                      dst->module("pr_0")}, la).has_value());

    if (!c.call_start.empty()) {
        // The generator's compound defaults are declared at the start of the run on a module that
        // does not carry them; declared here first, its one row's start time is then the case's.
        const process::ObjId gen = src->module("traf_src");
        const auto* decl = net.models().declarer("ams_traf_gen_v3");
        REQUIRE(decl != nullptr);
        REQUIRE((*decl)(net, gen).has_value());
        set_compound_leaf(net, gen, {"ATM Application Parameters", "Arrival Parameters"}, "Call Start Time",
                          c.call_start);
    }

    // A call that completes records its route for the reference's route display, a GDF the
    // destination's call process writes into the network model's directory
    // (ams_atm_call_dst_v3.pr.c:959, oms_ext_file_support.ex.c:140); a run of this product has
    // none, and prg_tfile_path_get refuses that kind by name. The reference turns recording off with
    // atm_spvx_conf's "ATM VC Record Routes" attribute, a configuration node these three devices do
    // not include; this is that setting, put back after the run.
    struct RecordRoutes {
        bool off;
        explicit RecordRoutes(bool o) : off(o) {
            if (off) ams_atm_record_routes_set(0);
        }
        ~RecordRoutes() {
            if (off) ams_atm_record_routes_set(1);
        }
    } record_routes{!c.call_start.empty()};

    AtmRun out;
    out.ok = net.run_until(SimTime::from_seconds(c.until), false).has_value();
    out.ended = net.sim_ended();
    out.end_message = net.end_message();
    for (const auto& e : net.errors()) out.errors.push_back(e.message);
    if (const auto* v = net.local_stat(src->module("ATM_call_control"), "ATM.Call Setup Time (sec)")) out.call_setups = *v;
    if (const auto* v = net.local_stat(dst->module("traf_sink"), "ATM.Throughput (pkts)")) out.sink_pkts = *v;
    if (const auto* v = net.local_stat(dst->module("traf_sink"), "ATM.Throughput (bits)")) out.sink_bits = *v;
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

// What the three do in their first 40 ms, before the source's call control asks its AAL for the
// signalling channel at 50 ms. Measured 2026-12-23 under NETLAB_EVENT_ORDER=lineage (now the default), GCC 15.2.0
// Debug ASan/UBSan. The switch's translator is invoked three times, not four, since finding K192
// (2026-12-30): atm4_crossconn_adv's object order puts ATM_switch and ATM_trans before the rest
// where name order put them last, so the switch has set `vp_state_configured` by the time the
// translator's neighbour notification completes, and the translator schedules no check interrupt
// to wait for it (ref/src/ams_atm_trans_v3.pr.c:1251-1259). The end nodes' order of the two is the
// same either way (ATM_switch before ATM_trans), and theirs still take four.
const std::vector<ModuleState>& expected_at_40ms() {
    static const std::vector<ModuleState> v = [] {
        std::vector<ModuleState> out;
        const auto stack = [&out](const char* dev) {
            out.push_back({dev, "AAL", "ams_aal_disp_v3", "dispatch", 3, 1});
            out.push_back({dev, "ATM_call_control", "ams_atm_call_control", "idle", 4, 1});
            out.push_back({dev, "ATM_layer", "ams_atm_layer_v3", "wait", 6, 1});
        };
        const auto tail = [&out](const char* dev, std::uint64_t trans_invocations) {
            out.push_back({dev, "ATM_sig", "ams_atm_signaling", "INIT 2", 2, 1});
            out.push_back({dev, "ATM_switch", "ams_atm_sw_v3", "Wait", 3, 1});
            out.push_back({dev, "ATM_trans", "ams_atm_trans_v3", "wait", trans_invocations, 1});
        };
        stack("src");
        tail("src", 4);
        out.push_back({"src", "pr_0", "eth_pt_rx", "idle", 1, 1});
        out.push_back({"src", "pt_0", "eth_pt_tx", "idle", 1, 1});
        out.push_back({"src", "traf_src", "ams_traf_gen_v3", "wait", 2, 1});
        stack("sw");
        out.push_back({"sw", "ATM_rte", "ams_atm_rte", "DV_based", 1, 2});
        tail("sw", 3);
        for (const char* p : {"pr_0", "pr_1", "pr_2", "pr_3"}) out.push_back({"sw", p, "eth_pt_rx", "idle", 1, 1});
        for (const char* p : {"pt_0", "pt_1", "pt_2", "pt_3"}) out.push_back({"sw", p, "eth_pt_tx", "idle", 1, 1});
        stack("dst");
        tail("dst", 4);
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
    // Each ATM document creates its layer before its switch, and the layer waits for the switch by
    // rescheduling itself for the current instant (ams_atm_layer_v3.pr.c:330-372). Under the
    // reference's order of one instant, this kernel's since finding K72 closed, the switch runs
    // between, and the run reaches 40 ms -- each layer stopped rescheduling once its switch set
    // `vp_state_configured` -- with every module where the reference's code leaves it then, the
    // switch's router with its distance-vector child (ref/src/ams_atm_rte.pr.c:239).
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
    const AtmRun one = run_atm_uni(AtmCfg{.until = 0.04, .partitions = 1, .threads = 1, .call_start = {}});
    for (std::uint32_t t : {2u, 4u}) {
        INFO("threads " << t);
        const AtmRun r = run_atm_uni(AtmCfg{.until = 0.04, .partitions = 1, .threads = t, .call_start = {}});
        CHECK(r.ok == one.ok);
        CHECK(r.errors == one.errors);
        CHECK(r.modules == one.modules);
    }
    CHECK(one.modules == expected_at_40ms());
}

// The source's one application starts its call at 100 ms instead of 250 s. Its call control
// signals SETUP through the switch, and on CONNECT writes the call's setup time
// (ref/src/ams_atm_call_control.pr.c:2419); the generator then sends over the VC, and the
// destination's sink writes one throughput sample per packet it takes, each the AAL5 PDU its
// cells were reassembled into (ref/src/ams_traf_sink_v3.pr.c:252). Measured 2026-12-24 under
// NETLAB_EVENT_ORDER=lineage, the order this kernel has had by default since main #326, GCC 15.2.0
// Debug ASan/UBSan: the call completes at 100.027605 ms,
// 27.605 us after it starts, and the first packet arrives at 164.944426 ms, then two more to 300 ms (the run was 300 ms then).
// Both moved on 2026-12-25 with finding K124, the cell going from 808 bits to the reference's 424
// (C = one 424-bit slot = 2.7263 us, e = 40 bits). The call is SETUP (2 cells) and CONNECT
// (1 cell) over two hops each: 6 slots less, less the last hop's 40-bit transmission shortfall,
// 6C - e = 16.1008 us earlier, as the atm-uni-svc-call capture measured. The first packet is
// 727 bits, 3 cells with the AAL5 trailer: it is created 6C - e earlier, and its third cell
// crosses in 4C less, less the one slot the 808-bit run's source did not wait for it -- its
// creation falls 38.37 bits into a slot, inside the 40-bit band where the old phase wrapped (the
// band that holds that case's 94 such packets): 6C - e + 3C = 3776 bits = 24.2798 us earlier.
//
// The packets moved again on 2026-12-30 with finding K192, and the call did not. The devices now
// create their modules in the node model's object order, which puts `traf_src` first in
// atm_uni_src_adv where name order put it last; a process's random stream is keyed by its node and
// module ids (sim/modules/process/src/module.cpp:131), so the generator draws a different, equally
// valid, sequence of sizes and gaps: six packets to 300 ms, the first 37 bits arriving at
// 175.937018 ms. Measured with GCC 15.2.0 Debug ASan/UBSan. Nothing in the reference fixes which
// sequence a run of ours draws; the call's timing, which draws nothing, is unchanged to the ns.
//
// And once more on 2026-12-31, for the last time by that cause: a process's stream is keyed by its
// module's full name now and not by ids (sim/docs/rng.md, "A stream is keyed by a name"), so the
// order modules are created in no longer decides what the generator draws. Under the name key the
// first packet arrives at 300.593 ms, after the old 300 ms window, which under 20 re-draws of the
// streams held 0 to 4 packets (GCC 15.2 Release at 962e0e2b) while the call's two figures were
// the same in all 20. The run is 1 s now, so that the packets the case is named for are there
// under any likely draw: nine of them, the first 334 bits. Measured with GCC 15.2 Release at
// ef1bb626 with this change.
const AtmCfg kCallAt100ms{.until = 1.0, .partitions = 1, .threads = 1, .call_start = "constant (0.1)"};

TEST_CASE("an ATM UNI source's call through the switch completes and its packets reach the destination",
          "[devices][atm][d3]") {
    const AtmRun r = run_atm_uni(kCallAt100ms);
    INFO("end: " << r.end_message);
    for (const auto& e : r.errors) INFO("error: " << e);
    REQUIRE(r.ok);
    CHECK_FALSE(r.ended);
    CHECK(r.errors.empty());

    REQUIRE(r.call_setups.size() == 1);
    CHECK(std::abs(r.call_setups[0].time.seconds() - 0.100027605) < 1e-9);
    CHECK(std::abs(r.call_setups[0].value - 27.605e-6) < 1e-9);

    for (std::size_t i = 0; i < r.sink_pkts.size(); ++i)
        UNSCOPED_INFO("sink packet " << i << " at " << std::setprecision(12) << r.sink_pkts[i].time.seconds() << " s, "
                                     << (i < r.sink_bits.size() ? r.sink_bits[i].value : -1.0) << " bits");
    REQUIRE(r.sink_pkts.size() == 9);
    REQUIRE(r.sink_bits.size() == 9);
    CHECK(r.sink_bits[0].value == 334.0);
    CHECK(std::abs(r.sink_pkts[0].time.seconds() - 0.30059334549) < 1e-9);
    for (const auto& x : r.sink_pkts) {
        CHECK(x.time > r.call_setups[0].time);
        CHECK(x.value == 1.0);
    }
}

TEST_CASE("the ATM UNI call and its packets are the same at every thread count", "[devices][atm][d3][determinism]") {
    const AtmRun one = run_atm_uni(kCallAt100ms);
    REQUIRE_FALSE(one.call_setups.empty());
    REQUIRE_FALSE(one.sink_pkts.empty());
    for (std::uint32_t t : {2u, 4u}) {
        INFO("threads " << t);
        AtmCfg c = kCallAt100ms;
        c.threads = t;
        const AtmRun r = run_atm_uni(c);
        CHECK(r.ok == one.ok);
        CHECK(r.errors == one.errors);
        CHECK(r.modules == one.modules);
        CHECK(r.call_setups == one.call_setups);
        CHECK(r.sink_pkts == one.sink_pkts);
    }
}
