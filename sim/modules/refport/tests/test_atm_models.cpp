// The ATM family's three process models, ams_atm_trans_v3, ams_atm_sw_v3 and ams_atm_layer_v3,
// and what the product needs to carry their cells.
//
// PROVENANCE: ours. The calls and the lines they cite are in tests/atm_models_c_probe.c.
#include <catch2/catch_test_macros.hpp>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <functional>
#include <map>
#include <iterator>
#include <string>
#include <vector>
#include "json_codec.hpp"
#include "netlab/refport/ref_process.hpp"
#include "script_process.hpp"
#include "../src/ref_prm_defaults.hpp"
#include "netlab/ethernet/transceiver.hpp"
#include "netlab/atm/scenario.hpp"
#include "netlab/atm/stats.hpp"
#include "netlab/atm/processes.hpp"
extern "C" {
#include "atm_models_c_probe.h"
}

using netlab::refport::testing::run_script;
using netlab::refport::testing::Script;
using netlab::refport::testing::ScriptRun;
namespace process = netlab::process;

namespace {
std::string joined(const std::vector<std::string>& lines) {
    std::string out;
    for (const std::string& l : lines) out += "[" + l + "] ";
    return out;
}

// A library node model's self description, as instantiate_device gives it to the node.
std::vector<process::SelfdescCharacteristic> library_selfdesc(const char* family, const char* device) {
    std::ifstream f(std::string(NLM_DEVICE_LIB_DIR) + "/" + family + ".json", std::ios::binary);
    const std::string text{std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
    auto m = netlab::model::json::from_json(text);
    REQUIRE(m.has_value());
    for (const auto& nm : m->node_models)
        if (nm.name == device) {
            std::vector<process::SelfdescCharacteristic> out;
            for (const auto& c : nm.selfdesc) out.push_back({c.name, static_cast<int>(c.comparator), c.value});
            return out;
        }
    FAIL("no node model " << device << " in " << family << ".json");
    return {};
}

AmSelfdescSeen selfdesc_run(std::vector<process::SelfdescCharacteristic> sd) {
    AmSelfdescSeen s{};
    Script script;
    script.setup = [&sd](process::Network& net, process::ObjId node, process::ObjId) {
        REQUIRE(net.set_selfdesc(node, sd).has_value());
    };
    script.begin = [&s] { am_selfdesc_probe(&s); };
    const ScriptRun run = run_script(script);
    INFO("run errors: " << joined(run.errors));
    CHECK(run.errors.empty());
    return s;
}
}  // namespace

TEST_CASE("op_ima_obj_selfdesc_characteristic_get answers from the node model's self description",
          "[refport][atm][selfdesc]") {
    // srp/ethernet4_slip4_srp_router_adv.nd.m: Vendor = Cisco Systems, machine type = router, both
    // stored with the `equals` comparator, which is OPC_SELFDESC_CHARACTERISTIC_EQUAL (0).
    const AmSelfdescSeen cisco = selfdesc_run(library_selfdesc("srp", "ethernet4_slip4_srp_router_adv"));
    CHECK(cisco.vendor_rc == 1);
    CHECK(std::strcmp(cisco.vendor, "Cisco Systems") == 0);
    CHECK(cisco.vendor_type == 0);
    CHECK(cisco.mtype_rc == 1);
    CHECK(std::strcmp(cisco.mtype, "router") == 0);
    CHECK(cisco.mtype_type == 0);
    // The name is matched exactly: this model says `Vendor`, srp_station says `vendor`.
    CHECK(cisco.lower_rc == 0);
    CHECK(cisco.lower_type == -1);
    // A characteristic the node does not carry: FAILURE, and neither buffer is written.
    CHECK(cisco.missing_rc == 0);
    CHECK(cisco.missing_type == -7);
    CHECK(cisco.missing_buffer_kept == 1);

    const AmSelfdescSeen station = selfdesc_run(library_selfdesc("srp", "srp_station"));
    CHECK(station.vendor_rc == 0);
    CHECK(station.lower_rc == 1);
    CHECK(std::strcmp(station.lower, "Cisco Systems") == 0);
    CHECK(std::strcmp(station.mtype, "station") == 0);

    // zigbee/zigbee_station_adv.nd.m has no self-description characteristic at all.
    REQUIRE(library_selfdesc("zigbee", "zigbee_station_adv").empty());
    const AmSelfdescSeen none = selfdesc_run(library_selfdesc("zigbee", "zigbee_station_adv"));
    CHECK(none.vendor_rc == 0);
    CHECK(none.lower_rc == 0);
    CHECK(none.mtype_rc == 0);
    CHECK(none.missing_rc == 0);
    CHECK(none.missing_buffer_kept == 1);
}

TEST_CASE("ams_atm_cell: the header is carried, written through in place, and copied by value",
          "[refport][atm][atmcell]") {
    AmCellSeen s{};
    Script script;
    script.setup = [](process::Network& net, process::ObjId, process::ObjId) {
        REQUIRE(netlab::refport::register_atm_formats(net.formats()).has_value());
    };
    script.begin = [&s] { am_cell_probe(&s); };
    const ScriptRun run = run_script(script);
    INFO("run errors: " << joined(run.errors));
    CHECK(run.errors.empty());
    REQUIRE(s.created == 1);
    // atm/ams_atm_cell.pk.m: `header fields` 40 bits unset, `payload` unset, `payload_bits` 384 set.
    CHECK(s.fresh_bits == 384);
    CHECK(s.set_rc == 1);
    CHECK(s.set_bits == 424);
    // The packet took the struct the model handed it, so access returns that very pointer, and a
    // write through it is a write to the field.
    CHECK(s.access_rc == 1);
    CHECK(s.access_same == 1);
    CHECK(s.after_write_vpi == 7);
    CHECK(s.copy_vpi == 7);
    CHECK(s.copy_vci == 33);
    CHECK(s.copy_call_ref == 17);
    CHECK(s.get_rc == 1);
    CHECK(s.orig_vpi == 7);
    CHECK(s.orig_vci == 44);
    CHECK(s.orig_port == 2);
    // The get form strips the field: the cell weighs what a fresh one does, and there is nothing
    // left to access.
    CHECK(s.bits_after_get == 384);
    CHECK(s.access_after_get_rc == 0);
}

namespace {
// atm/atm4_crossconn_adv.nd.m, as the device library holds it: ATM_layer, ATM_switch and
// ATM_trans with their stream indices, pr_0..3 into ATM_trans 0..3 and ATM_switch 0..3 out to
// pt_0..3. The AAL, signalling, routing and call-control modules are left out; the script module
// stands in for call control.
struct SwitchNode {
    process::ObjId layer{}, sw{}, trans{};
    process::ObjId pr[4]{}, pt[4]{};
    process::ObjId end[4]{};     // the far end of port i: counts the cells that arrive
    process::ObjId elayer[4]{};  // and its stand-in ATM layer, which sends them
};

// An end station: sends what its script gives it, counts what arrives. PROVENANCE: ours.
struct EndSeen {
    int arrived[4]{};
    std::vector<std::pair<int, int>> vpi_vci[4];
    std::vector<std::int64_t> at_ps[4];
    std::string ended;  // an op_sim_end reached from an end station's C half
};
EndSeen* g_end_seen = nullptr;
class AtmEnd final : public process::Process {
public:
    const process::FsmDef& fsm() const override {
        static const process::FsmDef def = [] {
            process::FsmDef d;
            d.model = "test_atm_end";
            d.initial = "idle";
            d.states = {{"idle", false, "take", "", "register, send or count a cell"}};
            d.transitions = {{"idle", "idle", "", "", "tr_0"}};
            d.intrpts.begsim = true;
            return d;
        }();
        return def;
    }
    void bind(process::Binder& b) override { b.exec("take", &AtmEnd::take); }

private:
    // The C half can reach op_sim_end, which leaves through SimEnded (finding K42); a RefProcess
    // catches it, and so must this, which is not one.
    void take() {
        try {
            take_();
        } catch (const netlab::refport::SimEnded& e) {
            if (g_end_seen) g_end_seen->ended = e.message;
        }
    }
    // Module "end" counts what arrives; module "layer" registers as the node's ATM layer at
    // begsim and sends the cell each remote interrupt asks for (code = VPI << 16 | VCI).
    void take_() {
        namespace kp = process::kp;
        const process::Interrupt& in = intrpt();
        const auto self = *kp::op_id_self();
        const std::string name = *kp::op_ima_obj_hname_get(self);  // "e<port>.end" / "e<port>.layer"
        const int port = name[1] - '0';
        const bool layer = name.ends_with(".layer");
        if (in.type == process::IntrptType::BeginSim) {
            if (layer) am_end_register(100 + port);
            return;
        }
        if (layer && in.type == process::IntrptType::Remote) {
            am_end_send_cell(in.code >> 16, in.code & 0xffff);
            return;
        }
        if (in.type != process::IntrptType::Stream) return;
        int vpi = -1, vci = -1;
        const int got = am_end_take(in.strm, &vpi, &vci);
        if (got != 1 || !g_end_seen) return;
        g_end_seen->arrived[port] += 1;
        g_end_seen->vpi_vci[port].emplace_back(vpi, vci);
        g_end_seen->at_ps[port].push_back(kp::op_sim_time()->ps());
    }
};

// The default row of `ATM Parameters` -> `Per-Port Configuration`, added again for ports 1..n-1,
// read from the decoder's ops the way ref_prm_defaults.cpp builds a compound.
void add_port_rows(process::Network& net, process::ObjId layer, std::size_t model, int ports) {
    namespace prm = netlab::refport::prm;
    using process::AttrValue;
    const auto ops = prm::ops_at(model);
    std::size_t k = 0;
    while (k < ops.size() && !(ops[k].op == prm::Op::Compound && std::string_view(ops[k].name) == "Per-Port Configuration")) ++k;
    REQUIRE(k < ops.size());
    REQUIRE(ops[k].i == 1);
    const int row_depth = ops[k].depth + 1;
    const std::size_t first = k + 2;  // past the Row op
    std::size_t end = first;
    while (end < ops.size() && ops[end].depth > row_depth) ++end;
    const auto value_of = [](const prm::PrmOp& o) {
        if (o.op == prm::Op::Int) return AttrValue{o.i};
        if (o.op == prm::Op::Dbl) return AttrValue{o.d};
        return AttrValue{std::string(o.str ? o.str : "")};
    };
    // Fields one level below the row; a nested compound and its rows, recursively.
    std::function<std::size_t(process::ObjId, std::size_t, int)> fill = [&](process::ObjId owner, std::size_t i, int depth) {
        while (i < end && ops[i].depth == depth) {
            if (ops[i].op == prm::Op::Compound) {
                const auto comp = net.add_compound(owner, ops[i].name);
                REQUIRE(comp.has_value());
                const std::int64_t rows = ops[i].i;
                ++i;
                for (std::int64_t r = 0; r < rows; ++r) {
                    const int field_depth = ops[i].depth + 1;
                    ++i;  // the Row op
                    const auto row = net.add_row(*comp);
                    REQUIRE(row.has_value());
                    i = fill(*row, i, field_depth);
                }
            } else if (ops[i].op == prm::Op::Symbol) {
                ++i;
            } else {
                net.set_attr(owner, ops[i].name, value_of(ops[i]));
                ++i;
            }
        }
        return i;
    };
    const auto params = net.find_child(layer, process::ObjType::Generic, "ATM Parameters");
    REQUIRE(params.has_value());
    REQUIRE_FALSE(net.object(*params).children.empty());
    const process::ObjId params_row = net.object(*params).children.front();
    const auto table = net.find_child(params_row, process::ObjType::Generic, "Per-Port Configuration");
    REQUIRE(table.has_value());
    REQUIRE_FALSE(net.object(*table).children.empty());
    net.set_attr(net.object(*table).children.front(), "Port Name", AttrValue{std::string("P0")});
    for (int p = 1; p < ports; ++p) {
        const auto row = net.add_row(*table);
        REQUIRE(row.has_value());
        (void)fill(*row, first, ops[first].depth);
        net.set_attr(*row, "Port Number", AttrValue{std::int64_t{p}});
        net.set_attr(*row, "Port Name", AttrValue{"P" + std::to_string(p)});
    }
}

SwitchNode build_switch_node(process::Network& net, process::ObjId node) {
    using process::ModuleKind;
    auto add = [&](std::string name, const char* pm, ModuleKind k) {
        process::ModuleAttrs a;
        if (pm) a.process_model = pm;
        auto m = net.add_module(node, std::move(name), k, a);
        REQUIRE(m.has_value());
        return *m;
    };
    auto strm = [&](process::ObjId a, int ai, process::ObjId b, int bi) {
        process::StreamAttrs s;
        s.src_index = ai;
        s.dest_index = bi;
        REQUIRE(net.add_stream(a, b, s).has_value());
    };
    SwitchNode n;
    // The layer is created LAST. It waits for the switch to configure by rescheduling itself for
    // the current instant (ams_atm_layer_v3.pr.c:330-372), which in the reference runs after every
    // event already scheduled for that instant; this kernel orders an instant by source module
    // (finding K72), so with the layer's id below the switch's the run never leaves t = 0.
    n.sw = add("ATM_switch", "ams_atm_sw_v3", ModuleKind::Processor);
    n.trans = add("ATM_trans", "ams_atm_trans_v3", ModuleKind::Processor);
    n.layer = add("ATM_layer", "ams_atm_layer_v3", ModuleKind::Processor);
    // The statistics ams_atm_sw_v3.pr.m declares, with the dimension each is declared with (the
    // int32 after the name in the declaration record, fsm.hpp StatDef): Cell Latency undimensioned,
    // the other ten 1000.
    for (const char* name : {"Buffer Usage (bytes)", "Buffer Usage (packets)", "Cell Latency (secs)",
                             "Queue Delay Deviation (sec)", "Queuing Delay (sec)", "Traffic Dropped (bits/sec)",
                             "Traffic Dropped (packets/sec)", "Traffic Received (bits/sec)",
                             "Traffic Received (packets/sec)", "Traffic Sent (bits/sec)", "Traffic Sent (packets/sec)"}) {
        process::StatDef d;
        d.group = "ATM Switch";
        d.name = name;
        d.scope = process::StatScope::Local;
        d.dimension = std::string_view(name) == "Cell Latency (secs)" ? 0 : 1000;
        net.module(n.sw)->declare_statistic(d);
    }
    for (int i = 0; i < 4; ++i) {
        n.pr[i] = add("pr_" + std::to_string(i), "eth_pt_rx", ModuleKind::PtRx);
        n.pt[i] = add("pt_" + std::to_string(i), "eth_pt_tx", ModuleKind::PtTx);
    }
    for (int i = 0; i < 4; ++i) strm(n.pr[i], 0, n.trans, i);
    strm(n.trans, 0, n.layer, 0);
    strm(n.trans, 2, n.sw, 1);
    strm(n.layer, 0, n.sw, 0);
    for (int i = 0; i < 4; ++i) strm(n.sw, i, n.pt[i], 0);
    // The far ends, one per port, on 155.52 Mbit/s duplex links of 1 us.
    process::LinkAttrs la;
    la.data_rate = 155.52e6;
    la.delay = netlab::SimTime::from_us(1);
    for (int i = 0; i < 4; ++i) {
        const auto e = net.add_node("e" + std::to_string(i));
        REQUIRE(e.has_value());
        process::ModuleAttrs a;
        a.process_model = "test_atm_end";
        auto end = net.add_module(*e, "end", ModuleKind::Processor, a);
        auto elayer = net.add_module(*e, "layer", ModuleKind::Processor, a);
        a.process_model = "eth_pt_tx";
        auto tx = net.add_module(*e, "pt_0", ModuleKind::PtTx, a);
        a.process_model = "eth_pt_rx";
        auto rx = net.add_module(*e, "pr_0", ModuleKind::PtRx, a);
        REQUIRE((end && elayer && tx && rx));
        n.end[i] = *end;
        n.elayer[i] = *elayer;
        strm(*rx, 0, *end, 0);
        strm(*end, 0, *elayer, 0);
        strm(*elayer, 0, *tx, 0);
        net.set_attr(n.pt[i], "data rate", process::AttrValue{la.data_rate});
        net.set_attr(n.pr[i], "data rate", process::AttrValue{la.data_rate});
        net.set_attr(*tx, "data rate", process::AttrValue{la.data_rate});
        net.set_attr(*rx, "data rate", process::AttrValue{la.data_rate});
        REQUIRE(net.add_link("l" + std::to_string(i), process::LinkEnds{n.pt[i], n.pr[i], *tx, *rx}, la).has_value());
    }
    constexpr auto layer_prm = netlab::refport::prm::index_of("ams_atm_layer_v3");
    REQUIRE(netlab::refport::prm::declare_compounds_at(net, n.layer, layer_prm).has_value());
    // atm4_crossconn_adv's node model gives `Per-Port Configuration` four rows where the .pr.m's
    // default has one (EMA export, obj [134]: count 4), each at the declared defaults but for
    // `Port Number` i and `Port Name` "P<i>" (obj [135], [140], [152], [164]).
    add_port_rows(net, n.layer, layer_prm, 4);
    return n;
}
}  // namespace

TEST_CASE("the reference switch node configures", "[refport][atm][atmrun]") {
    EndSeen seen{};
    g_end_seen = &seen;
    Script script;
    script.setup = [](process::Network& net, process::ObjId node, process::ObjId) {
        REQUIRE(netlab::refport::register_atm_formats(net.formats()).has_value());
        netlab::ethernet::register_transceiver_models(net.models());
        REQUIRE(net.models().add("test_atm_end", [] { return std::unique_ptr<process::Process>(std::make_unique<AtmEnd>()); }));
        (void)build_switch_node(net, node);
    };
    script.seconds = 1.0;
    ScriptRun run;
    try {
        run = run_script(script);
    } catch (const netlab::refport::SimEnded& e) {
        seen.ended = "escaped run_script: " + e.message;
    }
    g_end_seen = nullptr;
    INFO("run errors: " << joined(run.errors));
    INFO("logs: " << joined(run.logs));
    CHECK(seen.ended == "");
    CHECK(run.errors.empty());
}

// Item: the stand-in for call control's PVC cross-connect (tests/atm_models_c_probe.c, which cites
// atm/ams_atm_call_control.pr.c line by line). Port 0, VPI 2, VCI 33 in; port 2, VPI 0, VCI 44 out.
TEST_CASE("the call-control stand-in cross-connects a PVC in the switch's VC table", "[refport][atm][atmpvc]") {
    AmPvcSeen s{};
    EndSeen seen{};
    SwitchNode n{};
    g_end_seen = &seen;
    Script script;
    script.setup = [&n](process::Network& net, process::ObjId node, process::ObjId) {
        REQUIRE(netlab::refport::register_atm_formats(net.formats()).has_value());
        netlab::ethernet::register_transceiver_models(net.models());
        REQUIRE(net.models().add("test_atm_end", [] { return std::unique_ptr<process::Process>(std::make_unique<AtmEnd>()); }));
        n = build_switch_node(net, node);
    };
    // The layer registers its state at begsim and finishes neighbour notification within the
    // first instant; the cross-connect runs 1 ms in, as a configuration-time PVC would. Then
    // e0 sends ten cells on VPI 2 / VCI 33, 10 us apart, from 2 ms.
    script.begin = [] { (void)process::kp::op_intrpt_schedule_self(0.001, 0); };
    script.intrpt = [&s, &n] {
        am_pvc_crossconnect("P0", 2, 33, "P2", 44, 1000.0, &s);
        for (int k = 0; k < 10; ++k)
            (void)process::kp::op_intrpt_schedule_remote(0.002 + 1e-5 * k, 2 << 16 | 33, n.elayer[0]);
    };
    ScriptRun run;
    try {
        run = run_script(script);
    } catch (const netlab::refport::SimEnded& e) {
        seen.ended = "escaped run_script: " + e.message;
    }
    g_end_seen = nullptr;
    INFO("run errors: " << joined(run.errors));
    CHECK(seen.ended == "");
    CHECK(run.errors.empty());
    REQUIRE(s.state_found == 1);
    CHECK(s.port_count == 4);
    // The switch numbers its ports in the reverse of the order op_topo_assoc gives their
    // transmitters (each is put at the list's head, ams_atm_sw_v3.pr.c:1271, and the array is
    // filled from the list, :844-849), so P0, behind pt_0, is port 3 here. The VC tables use
    // these numbers; a PVC names its ports.
    CHECK(s.in_port == 3);
    CHECK(s.out_port == 1);
    CHECK(s.out_vp_count > 0);
    CHECK(s.out_vp_supported == 1);
    CHECK(s.out_vc_allocated == 1);
    CHECK(s.in_vp_was_free == 1);
    CHECK(s.in_vp_allocated == 1);
    CHECK(s.in_vc_was_free == 1);
    CHECK(s.in_vp_supported == 1);
    CHECK(s.in_vc_allocated == 1);
    // :1283-1286: the incoming VC forwards to the outgoing port, VPI and VCI.
    CHECK(s.in_next_port == s.out_port);
    CHECK(s.in_next_vpi == 0);
    CHECK(s.in_next_vci == 44);
    CHECK(s.in_forward == 1);
    // :3176-3180: the outgoing VC forwards back to the incoming one.
    CHECK(s.out_next_port == s.in_port);
    CHECK(s.out_next_vpi == 2);
    CHECK(s.out_next_vci == 33);
    CHECK(s.out_forward == 1);
    CHECK(s.in_conn_type == 2);  // AtmC_Conn_Type_PVC, ams_atm_interfaces_v3.h:441
    CHECK(s.out_conn_type == 2);
    CHECK(s.in_call_status == 10);  // AMSC_ATM_CALL_STATUS_ACTIVE, :115
    CHECK(s.in_port_calls == 1);
    CHECK(s.out_port_calls == 1);
    // The cells cross: all ten reach e2, translated to VPI 0 / VCI 44, and nothing else arrives.
    CHECK(seen.arrived[2] == 10);
    CHECK(seen.arrived[0] == 0);
    CHECK(seen.arrived[1] == 0);
    CHECK(seen.arrived[3] == 0);
    for (const auto& [vpi, vci] : seen.vpi_vci[2]) {
        CHECK(vpi == 0);
        CHECK(vci == 44);
    }
    INFO("arrival times (ps): " << [&] { std::string o; for (auto t : seen.at_ps[2]) o += std::to_string(t) + " "; return o; }());
    CHECK(seen.at_ps[2].size() == 10);
}

namespace {
// What one run of the cell test leaves behind.
struct CellRun {
    AmPvcSeen a{}, b{}, c{};
    EndSeen seen{};
    std::string ended;
    std::vector<std::string> errors;
    // name -> samples, for every ATM Switch statistic the switch module holds, dimension 0..15
    std::map<std::string, std::vector<process::Sample>> sw_stats;
};

constexpr const char* kSwStats[] = {
    "ATM Switch.Buffer Usage (packets)", "ATM Switch.Buffer Usage (bytes)", "ATM Switch.Queuing Delay (sec)",
    "ATM Switch.Queue Delay Deviation (sec)", "ATM Switch.Traffic Dropped (packets/sec)",
    "ATM Switch.Traffic Dropped (bits/sec)", "ATM Switch.Traffic Sent (packets/sec)",
    "ATM Switch.Traffic Sent (bits/sec)", "ATM Switch.Traffic Received (packets/sec)",
    "ATM Switch.Traffic Received (bits/sec)"};

// Two sources and two sinks across the reference switch: e0 -> e2 on A and e1 -> e2 on B, and
// e2 -> e3 on C. At 2 ms e0 and e1 each hand their transmitter a burst of ten cells, so P2 is
// offered twice its line rate; C's five cells follow at 3 ms. (C leaves e2 rather than a second
// VC from e1 because sim/modules/atm's scenario takes one source a host.)
CellRun run_cells(std::uint32_t threads) {
    CellRun r;
    SwitchNode n{};
    g_end_seen = &r.seen;
    Script script;
    script.setup = [&n](process::Network& net, process::ObjId node, process::ObjId) {
        REQUIRE(netlab::refport::register_atm_formats(net.formats()).has_value());
        netlab::ethernet::register_transceiver_models(net.models());
        REQUIRE(net.models().add("test_atm_end", [] { return std::unique_ptr<process::Process>(std::make_unique<AtmEnd>()); }));
        n = build_switch_node(net, node);
    };
    script.begin = [] { (void)process::kp::op_intrpt_schedule_self(0.001, 0); };
    script.intrpt = [&r, &n] {
        if (process::kp::op_sim_time_sec().value_or(0.0) > 0.0015) return;
        am_pvc_crossconnect("P0", 2, 33, "P2", 44, 100000.0, &r.a);
        am_pvc_crossconnect("P1", 1, 40, "P2", 45, 100000.0, &r.b);
        am_pvc_crossconnect("P2", 1, 41, "P3", 46, 100000.0, &r.c);
        for (int k = 0; k < 10; ++k) {
            (void)process::kp::op_intrpt_schedule_remote(0.002, 2 << 16 | 33, n.elayer[0]);
            (void)process::kp::op_intrpt_schedule_remote(0.002, 1 << 16 | 40, n.elayer[1]);
        }
        for (int k = 0; k < 5; ++k) (void)process::kp::op_intrpt_schedule_remote(0.003, 1 << 16 | 41, n.elayer[2]);
    };
    script.after = [&r, &n](process::Network& net) {
        for (const char* name : kSwStats)
            for (int d = 0; d < 64; ++d) {
                if (const auto* v = net.object_stat(n.sw, n.sw, name, d); v && !v->empty())
                    r.sw_stats[std::string(name) + "[" + std::to_string(d) + "]"] = *v;
                if (const auto* v = net.local_stat(n.sw, name, d); v && !v->empty())
                    r.sw_stats[std::string(name) + " local[" + std::to_string(d) + "]"] = *v;
            }
    };
    script.seconds = 0.01;
    script.threads = threads;
    ScriptRun run;
    try {
        run = run_script(script);
    } catch (const netlab::refport::SimEnded& e) {
        r.ended = e.message;
    }
    g_end_seen = nullptr;
    r.errors = run.errors;
    return r;
}
}  // namespace

// A vector element by a signed index, for the loops below that count cells.
template <class V>
const auto& at(const V& v, int i) {
    return v[static_cast<std::size_t>(i)];
}

// The cell time on every port: 53 octets at 155.52 Mbit/s.
constexpr double kCellT = 424.0 / 155.52e6;

std::vector<process::Sample> stat_of(const CellRun& r, const std::string& key) {
    const auto it = r.sw_stats.find(key);
    return it == r.sw_stats.end() ? std::vector<process::Sample>{} : it->second;
}
double max_of(const std::vector<process::Sample>& v) {
    double m = -1.0;
    for (const auto& s : v) m = std::max(m, s.value);
    return m;
}
int ones_in(const std::vector<process::Sample>& v) {
    int n = 0;
    for (const auto& s : v) n += s.value == 1.0;
    return n;
}

TEST_CASE("cells cross the reference switch on three PVCs, queue at the shared port and are counted",
          "[refport][atm][atmcells]") {
    const CellRun r = run_cells(1);
    INFO("run errors: " << joined(r.errors));
    CHECK(r.ended == "");
    CHECK(r.seen.ended == "");
    CHECK(r.errors.empty());
    for (const AmPvcSeen* s : {&r.a, &r.b, &r.c}) {
        CHECK(s->in_vc_allocated == 1);
        CHECK(s->in_forward == 1);
    }
    // Every cell crosses, translated: A's ten and B's ten to e2 as 0/44 and 0/45, taking turns
    // because each pair reaches the shared queue at the same instant, A's first; C's five to e3
    // as 0/46. Nothing comes back to a source.
    CHECK(r.seen.arrived[0] == 0);
    CHECK(r.seen.arrived[1] == 0);
    REQUIRE(r.seen.arrived[2] == 20);
    REQUIRE(r.seen.arrived[3] == 5);
    for (int k = 0; k < 20; ++k) CHECK(at(r.seen.vpi_vci[2], k) == std::pair{0, k % 2 == 0 ? 44 : 45});
    for (int k = 0; k < 5; ++k) CHECK(at(r.seen.vpi_vci[3], k) == std::pair{0, 46});
    // The switch dequeues on its port's cell-slot grid, counted from t = 0
    // (atm/ams_qm_support.ex.c:594-651; atm/ams_atm_sw_v3.pr.c:3176-3236): every cell
    // leaves at a whole number of cell times and reaches its sink one cell time (the transmitter)
    // and 1 us (the link) later. A's first cell reaches the switch at 2 ms + T + 1 us + the
    // 1e-10 s VC lookup (slot 734.95) and leaves at slot 735; C's first at slot 1101.75 and 1102.
    // The shared port, backlogged, sends one cell a slot: slots 735 to 754 in turn.
    for (int p : {2, 3})
        for (std::int64_t at : r.seen.at_ps[p]) {
            const double slot = (static_cast<double>(at) * 1e-12 - kCellT - 1e-6) / kCellT;
            CHECK(std::abs(slot - std::round(slot)) < 1e-6);
        }
    const auto slot_of = [](std::int64_t at) {
        return std::lround((static_cast<double>(at) * 1e-12 - kCellT - 1e-6) / kCellT);
    };
    for (int k = 0; k < 20; ++k) CHECK(slot_of(at(r.seen.at_ps[2], k)) == 735 + k);
    for (int k = 0; k < 5; ++k) CHECK(slot_of(at(r.seen.at_ps[3], k)) == 1102 + k);
    // Statistics, one dimension per queue in the order the queues were first used: P2's UBR
    // queue is 0, P3's is 1 (ams_atm_sw_v3.pr.c:4599-4718).
    const auto& buf = stat_of(r, "ATM Switch.Buffer Usage (packets)[0]");
    // Two cells join the queue each slot and one leaves, and a cell is held until its slot, so
    // the queue reaches eleven and drains to nothing.
    CHECK(max_of(buf) == 11.0);
    REQUIRE_FALSE(buf.empty());
    CHECK(buf.back().value == 0.0);
    CHECK(max_of(stat_of(r, "ATM Switch.Buffer Usage (packets)[1]")) == 1.0);
    // Queuing delay is written per cell at its dequeue (utilities/oms/oms_qm.ex.c:2899-2905):
    // B's tenth cell leaves its end's transmitter after ten of that transmitter's cell times
    // (2726337 ps each in this kernel), joins the queue 1 us and the 1e-10 s VC lookup later, and
    // leaves at slot 754.
    const double last_wait = 754 * kCellT - (0.002 + 10 * 2726337e-12 + 1e-6 + 1e-10);
    CHECK(std::abs(max_of(stat_of(r, "ATM Switch.Queuing Delay (sec)[0]")) - last_wait) < 1e-12);
    // The deviation's first sample is the sentinel oms_stat_point_deviance_obtain answers with
    // no earlier sample (utilities/oms/oms_stat_support.ex.c:216-241), written as a value
    // (oms_qm.ex.c:2908-2919).
    const auto& dev = stat_of(r, "ATM Switch.Queue Delay Deviation (sec)[0]");
    REQUIRE_FALSE(dev.empty());
    CHECK(dev.front().value == process::kp::OPC_DBL_INVALID);
    // Received and sent are counted at the output queue, one sample of 1 a cell.
    CHECK(ones_in(stat_of(r, "ATM Switch.Traffic Received (packets/sec)[0]")) == 20);
    CHECK(ones_in(stat_of(r, "ATM Switch.Traffic Sent (packets/sec)[0]")) == 20);
    CHECK(ones_in(stat_of(r, "ATM Switch.Traffic Received (packets/sec)[1]")) == 5);
    CHECK(ones_in(stat_of(r, "ATM Switch.Traffic Sent (packets/sec)[1]")) == 5);
    CHECK(stat_of(r, "ATM Switch.Traffic Dropped (packets/sec)[0]").empty());
}

TEST_CASE("the reference switch's cells and statistics do not depend on the thread count",
          "[refport][atm][atmcells][determinism]") {
    // The three models keep network-wide state (section 18 of sim/docs/atm.md), so they are
    // refused across partitions; the thread count is what can vary.
    const CellRun one = run_cells(1);
    REQUIRE(one.seen.arrived[2] == 20);
    for (std::uint32_t threads : {2u, 4u}) {
        const CellRun other = run_cells(threads);
        INFO("threads " << threads);
        for (int p = 0; p < 4; ++p) {
            CHECK(other.seen.at_ps[p] == one.seen.at_ps[p]);
            CHECK(other.seen.vpi_vci[p] == one.seen.vpi_vci[p]);
        }
        CHECK(other.sw_stats == one.sw_stats);
    }
}

namespace {
// The same three PVCs and the same bursts through sim/modules/atm: one 472-byte PDU (ten cells
// with the AAL5 trailer) from e0 on A and from e1 on B at 2 ms, one 232-byte PDU (five cells)
// from e2 on C at 3 ms.
// The host VCs declare no PCR, so the AAL hands its segments over unpaced (atm.md 8.2), as
// the reference test's ends hand over theirs.
constexpr std::string_view kSameCells = R"(
seed 1
duration 0.01
switch sw ports=4 rate=155.52M buffer=10000
host e0 rate=155.52M buffer=10000
host e1 rate=155.52M buffer=10000
host e2 rate=155.52M buffer=10000
host e3 rate=155.52M buffer=10000
link e0:0 sw:0 delay=1us
link e1:0 sw:1 delay=1us
link e2:0 sw:2 delay=1us
link e3:0 sw:3 delay=1us
vc A host=e0 vpi=2 vci=33 category=ubr
vc B host=e1 vpi=1 vci=40 category=ubr
vc C host=e2 vpi=1 vci=41 category=ubr
xc sw in=0/2/33 out=2/0/44 category=ubr pcr=100000
xc sw in=1/1/40 out=2/0/45 category=ubr pcr=100000
xc sw in=2/1/41 out=3/0/46 category=ubr pcr=100000
term e2 vpi=0 vci=44 category=ubr
term e2 vpi=0 vci=45 category=ubr
term e3 vpi=0 vci=46 category=ubr
source e0 vc=A interarrival=1 size=3776 start=0.002 stop=0.0025
source e1 vc=B interarrival=1 size=3776 start=0.002 stop=0.0025
source e2 vc=C interarrival=1 size=1856 start=0.003 stop=0.0035
sink e2
sink e3
)";
}  // namespace

TEST_CASE("the same cells through sim/modules/atm, and every difference from the reference switch",
          "[refport][atm][atmcompare]") {
    const CellRun ref = run_cells(1);
    REQUIRE(ref.seen.arrived[2] == 20);
    REQUIRE(ref.seen.arrived[3] == 5);
    auto parsed = netlab::atm::Scenario::parse(kSameCells);
    if (!parsed) FAIL(parsed.error().str());
    auto& s = **parsed;
    REQUIRE(s.run() == 0);
    const auto swm = s.switch_process("sw")->module().objid();
    const auto ours_stat = [&](const char* name, int d) -> std::vector<process::Sample> {
        const auto* v = s.net().local_stat(swm, name, d);
        return v ? *v : std::vector<process::Sample>{};
    };
    // Arrival at each sink: our AAL writes one Cell Delay sample a cell as it arrives.
    std::vector<std::int64_t> ours_at[4];
    for (int p : {2, 3}) {
        const auto m = s.host_process("e" + std::to_string(p))->module().objid();
        if (const auto* v = s.net().local_stat(m, std::string(netlab::atm::stat::cell_delay)))
            for (const auto& smp : *v) ours_at[p].push_back(smp.time.ps());
    }
    REQUIRE(ours_at[2].size() == 20);
    REQUIRE(ours_at[3].size() == 5);

    // The same cells reach the switch at the same instants, the first at 2 ms + T + 1 us. The
    // reference's translator then charges its VC Lookup Delay, 1e-10 s by the declared default
    // (ams_atm_trans_v3.pr.c:218 reads it, :492 charges it), before the cell reaches
    // the queue; ours defaults `vc_lookup` to 0 (sim/docs/atm.md section 5). K94 (c).
    const auto first_rcvd = [](const std::vector<process::Sample>& v) {
        return v.empty() ? std::int64_t{-1} : v.front().time.ps();
    };
    CHECK(first_rcvd(ours_stat("ATM Switch.Traffic Received (packets/sec)", 0)) == 2003726337);
    CHECK(first_rcvd(stat_of(ref, "ATM Switch.Traffic Received (packets/sec)[0]")) == 2003726337 + 100);

    // K94. Ours sends a cell the moment its port is free; the reference waits for the port's next
    // cell slot. So every cell is later in the reference by the wait to the next slot boundary,
    // the same for a whole backlog because the backlog leaves one slot a cell on both: 131688 ps
    // for A and B, 697531 ps for C. With no queue on P3 our cell is not held at all.
    // And a second, smaller difference rides on it: the reference's slots are k * T in double,
    // ours adds a cell time rounded to a whole picosecond (2726337 ps for 2726337.4486 ps) once
    // a cell, so ours gains 0.4486 ps a cell on the reference.
    constexpr double kDrift = 424.0 / 155.52e6 * 1e12 - 2726337.0;
    const auto lag = [&](int p, int k) { return at(ref.seen.at_ps[p], k) - at(ours_at[p], k); };
    CHECK(lag(2, 0) == 131688);
    CHECK(lag(3, 0) == 697531);
    for (int k = 0; k < 20; ++k) CHECK(std::abs(static_cast<double>(lag(2, k) - lag(2, 0)) - kDrift * k) <= 1.0);
    for (int k = 0; k < 5; ++k) CHECK(std::abs(static_cast<double>(lag(3, k) - lag(3, 0)) - kDrift * k) <= 1.0);
    // The held cell is in the reference's buffer until its slot, so the shared queue peaks one
    // higher, and the queue on P3 holds each cell for a while where ours never holds one.
    CHECK(max_of(stat_of(ref, "ATM Switch.Buffer Usage (packets)[0]")) == 11.0);
    CHECK(max_of(ours_stat("ATM Switch.Buffer Usage (packets)", 2)) == 10.0);
    CHECK(max_of(stat_of(ref, "ATM Switch.Buffer Usage (packets)[1]")) == 1.0);
    CHECK(max_of(ours_stat("ATM Switch.Buffer Usage (packets)", 3)) == 0.0);

    // K95. The statistics share their names and not their meaning.
    // (a) Queuing Delay: the reference writes each cell's own wait, ours the running mean of the
    // waits so far, so the last sample is the worst wait there and about half of it here.
    const auto& ref_qd = stat_of(ref, "ATM Switch.Queuing Delay (sec)[0]");
    const auto ours_qd = ours_stat("ATM Switch.Queuing Delay (sec)", 2);
    REQUIRE(ref_qd.size() == 20);
    REQUIRE(ours_qd.size() == 20);
    CHECK(ref_qd.back().value == max_of(ref_qd));
    CHECK(ours_qd.back().value < 0.6 * ref_qd.back().value);
    // (b) Queue Delay Deviation: the reference's first sample is the OPC_DBL_INVALID sentinel and
    // the rest are each wait's distance from the mean of the waits before it; ours is a running
    // standard deviation, starting at 0.
    const auto& ref_dev = stat_of(ref, "ATM Switch.Queue Delay Deviation (sec)[0]");
    const auto ours_dev = ours_stat("ATM Switch.Queue Delay Deviation (sec)", 2);
    REQUIRE((ref_dev.size() == 20 && ours_dev.size() == 20));
    CHECK(ref_dev.front().value == process::kp::OPC_DBL_INVALID);
    CHECK(ours_dev.front().value == 0.0);
    {
        double sum = ref_qd[0].value;
        for (std::size_t k = 1; k < 20; ++k) {
            CHECK(std::abs(ref_dev[k].value - std::abs(ref_qd[k].value - sum / static_cast<double>(k))) < 1e-15);
            sum += ref_qd[k].value;
        }
    }
    // (c) Traffic Received: the reference counts a cell at the OUTPUT queue it joins, ours at the
    // INPUT port it arrived on.
    CHECK(ones_in(stat_of(ref, "ATM Switch.Traffic Received (packets/sec)[0]")) == 20);
    CHECK(ones_in(ours_stat("ATM Switch.Traffic Received (packets/sec)", 0)) == 10);
    CHECK(ones_in(ours_stat("ATM Switch.Traffic Received (packets/sec)", 1)) == 10);
    CHECK(ones_in(ours_stat("ATM Switch.Traffic Received (packets/sec)", 2)) == 5);
    // (d) Traffic Sent: the reference writes it at the dequeue. A cell that finds the port idle
    // is dequeued on arrival and sent with the wait to its slot as the send delay
    // (ams_atm_sw_v3.pr.c:2575, `op_pk_send_delayed (..., deq_delay)`), so its sample is at its
    // arrival; a queued cell is dequeued at its slot, T + 1 us before it reaches the sink. Ours
    // writes it when the last bit has left the port, 1 us before the sink, for every cell.
    const auto ref_sent = stat_of(ref, "ATM Switch.Traffic Sent (packets/sec)[0]");
    const auto ours_sent = ours_stat("ATM Switch.Traffic Sent (packets/sec)", 2);
    REQUIRE((ref_sent.size() == 40 && ours_sent.size() == 40));  // a 1 and a 0 a cell
    CHECK(ref_sent[0].time.ps() == 2003726337 + 100);
    for (int k = 1; k < 20; ++k)
        CHECK(std::abs(at(ref.seen.at_ps[2], k) - at(ref_sent, 2 * k).time.ps() - 3726337) <= 1);
    for (int k = 0; k < 20; ++k) CHECK(at(ours_at[2], k) - at(ours_sent, 2 * k).time.ps() == 1000000);
    // (e) The dimension: per queue in the order queues are first used there (P2's is 0, P3's is
    // 1), per port here, with every port's buffer statistics written 0 at t = 0.
    CHECK(stat_of(ref, "ATM Switch.Buffer Usage (packets)[2]").empty());
    CHECK(ours_stat("ATM Switch.Buffer Usage (packets)", 0).size() == 1);
}
