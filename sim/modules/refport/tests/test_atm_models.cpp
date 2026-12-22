// The ATM family's three process models, ams_atm_trans_v3, ams_atm_sw_v3 and ams_atm_layer_v3,
// and what the product needs to carry their cells.
//
// PROVENANCE: ours. The calls and the lines they cite are in tests/atm_models_c_probe.c.
#include <catch2/catch_test_macros.hpp>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
#include "json_codec.hpp"
#include "netlab/refport/ref_process.hpp"
#include "script_process.hpp"
#include "../src/ref_prm_defaults.hpp"
#include "netlab/ethernet/transceiver.hpp"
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
    process::ObjId end[4]{};  // the far end of port i: an end station's processor
};

// An end station: sends what its script gives it, counts what arrives. PROVENANCE: ours.
struct EndSeen {
    int arrived[4]{};
    std::vector<std::pair<int, int>> vpi_vci[4];
    std::vector<std::int64_t> at_ps[4];
};
EndSeen* g_end_seen = nullptr;
class AtmEnd final : public process::Process {
public:
    const process::FsmDef& fsm() const override {
        static const process::FsmDef def = [] {
            process::FsmDef d;
            d.model = "test_atm_end";
            d.initial = "idle";
            d.states = {{"idle", false, "", "take", "count an arriving cell"}};
            d.transitions = {{"idle", "idle", "", "", "tr_0"}};
            d.intrpts.begsim = true;
            return d;
        }();
        return def;
    }
    void bind(process::Binder& b) override { b.exec("take", &AtmEnd::take); }

private:
    void take() {
        namespace kp = process::kp;
        const process::Interrupt& in = intrpt();
        if (in.type != process::IntrptType::Stream) return;
        auto pk = kp::op_pk_get(in.strm);
        if (!pk || !g_end_seen) return;
        const auto self = *kp::op_id_self();
        const auto name = *kp::op_ima_obj_hname_get(self);
        const int port = name[1] - '0';  // node "e<port>"
        g_end_seen->arrived[port] += 1;
        g_end_seen->at_ps[port].push_back(kp::op_sim_time()->ps());
    }
};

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
    n.layer = add("ATM_layer", "ams_atm_layer_v3", ModuleKind::Processor);
    n.sw = add("ATM_switch", "ams_atm_sw_v3", ModuleKind::Processor);
    n.trans = add("ATM_trans", "ams_atm_trans_v3", ModuleKind::Processor);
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
        a.process_model = "eth_pt_tx";
        auto tx = net.add_module(*e, "pt_0", ModuleKind::PtTx, a);
        a.process_model = "eth_pt_rx";
        auto rx = net.add_module(*e, "pr_0", ModuleKind::PtRx, a);
        REQUIRE((end && tx && rx));
        n.end[i] = *end;
        strm(*end, 0, *tx, 0);
        strm(*rx, 0, *end, 0);
        net.set_attr(n.pt[i], "data rate", process::AttrValue{la.data_rate});
        net.set_attr(n.pr[i], "data rate", process::AttrValue{la.data_rate});
        net.set_attr(*tx, "data rate", process::AttrValue{la.data_rate});
        net.set_attr(*rx, "data rate", process::AttrValue{la.data_rate});
        REQUIRE(net.add_link("l" + std::to_string(i), process::LinkEnds{n.pt[i], n.pr[i], *tx, *rx}, la).has_value());
    }
    constexpr auto layer_prm = netlab::refport::prm::index_of("ams_atm_layer_v3");
    REQUIRE(netlab::refport::prm::declare_compounds_at(net, n.layer, layer_prm).has_value());
    return n;
}
}  // namespace

TEST_CASE("the reference switch node configures", "[refport][atm][atmrun]") {
    Script script;
    script.setup = [](process::Network& net, process::ObjId node, process::ObjId) {
        REQUIRE(netlab::refport::register_atm_formats(net.formats()).has_value());
        netlab::ethernet::register_transceiver_models(net.models());
        REQUIRE(net.models().add("test_atm_end", [] { return std::unique_ptr<process::Process>(std::make_unique<AtmEnd>()); }));
        (void)build_switch_node(net, node);
    };
    script.seconds = 1.0;
    const ScriptRun run = run_script(script);
    INFO("run errors: " << joined(run.errors));
    INFO("logs: " << joined(run.logs));
    CHECK(run.errors.empty());
}

// Item: the stand-in for call control's PVC cross-connect (tests/atm_models_c_probe.c, which cites
// atm/ams_atm_call_control.pr.c line by line). Port 0, VPI 2, VCI 33 in; port 2, VPI 0, VCI 44 out.
TEST_CASE("the call-control stand-in cross-connects a PVC in the switch's VC table", "[refport][atm][atmpvc]") {
    AmPvcSeen s{};
    Script script;
    script.setup = [](process::Network& net, process::ObjId node, process::ObjId) {
        REQUIRE(netlab::refport::register_atm_formats(net.formats()).has_value());
        netlab::ethernet::register_transceiver_models(net.models());
        REQUIRE(net.models().add("test_atm_end", [] { return std::unique_ptr<process::Process>(std::make_unique<AtmEnd>()); }));
        (void)build_switch_node(net, node);
    };
    // The layer registers its state at begsim and finishes neighbour notification within the
    // first instant; the cross-connect runs 1 ms in, as a configuration-time PVC would.
    script.begin = [] { (void)process::kp::op_intrpt_schedule_self(0.001, 0); };
    script.intrpt = [&s] { am_pvc_crossconnect(0, 2, 33, 2, 44, 1000.0, &s); };
    const ScriptRun run = run_script(script);
    INFO("run errors: " << joined(run.errors));
    CHECK(run.errors.empty());
    REQUIRE(s.state_found == 1);
    CHECK(s.out_vc_allocated == 1);
    CHECK(s.in_vp_was_free == 1);
    CHECK(s.in_vp_allocated == 1);
    CHECK(s.in_vc_was_free == 1);
    CHECK(s.in_vp_supported == 1);
    CHECK(s.in_vc_allocated == 1);
    // :1283-1286: the incoming VC forwards to the outgoing port, VPI and VCI.
    CHECK(s.in_next_port == 2);
    CHECK(s.in_next_vpi == 0);
    CHECK(s.in_next_vci == 44);
    CHECK(s.in_forward == 1);
    // :3176-3180: the outgoing VC forwards back to the incoming one.
    CHECK(s.out_next_port == 0);
    CHECK(s.out_next_vpi == 2);
    CHECK(s.out_next_vci == 33);
    CHECK(s.out_forward == 1);
    CHECK(s.in_conn_type == 2);  // AtmC_Conn_Type_PVC, ams_atm_interfaces_v3.h:441
    CHECK(s.out_conn_type == 2);
    CHECK(s.in_call_status == 10);  // AMSC_ATM_CALL_STATUS_ACTIVE, :115
    CHECK(s.in_port_calls == 1);
    CHECK(s.out_port_calls == 1);
}
