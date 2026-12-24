// The ATM family's first tier: the ten support files sim/tools/opnet/census/atm_closure.py says
// need nothing but the product as it stood, each driven through its own interface from a process
// the way a reference model drives it.
//
//   atm/ams_atm_sim_attr_cache.ex.c  [atmattr]    atm/ams_sscop_support.ex.c            [sscop]
//   atm/ams_atm_rte_support.ex.c     [atmrte]     atm/ams_atm_ima_support.ex.c          [atmima]
//   atm/ams_pk_support.ex.c          [atmpk]      atm/ams_atm_gw.ex.c                   [atmgw]
//   atm/ams_qm_support.ex.c          [atmqm]      pnni/pnni_rte_notif_log_support.ex.c  [atmlog]
//   pnni/pnni_gbl_support.ex.c       [pnnigbl]    utilities/oms/oms_atm_pvc_notif_log_support.ex.c [atmlog]
//
// PROVENANCE: ours. Nothing here is copied from the reference. The calls and the lines they cite
// are in tests/atm_tier1_c_probe.c; each expected value is what the cited lines say the
// procedure does, worked out by hand.
//
// THE FILES KEEP STATE AT FILE SCOPE (finding K50). The reset between networks puts it back, so
// each case starts from the load-time image; where a case depends on that it says so.

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <string>
#include <vector>

#include "script_process.hpp"

extern "C" {
#include "atm_tier1_c_probe.h"
}

using Catch::Approx;
using netlab::refport::testing::run_script;
using netlab::refport::testing::Script;
using netlab::refport::testing::ScriptRun;
namespace process = netlab::process;
namespace packet = netlab::packet;

namespace {

std::string joined(const std::vector<std::string>& lines) {
    std::string out;
    for (const std::string& l : lines) out += "[" + l + "] ";
    return out;
}
std::size_t count_containing(const std::vector<std::string>& lines, const std::string& what) {
    return static_cast<std::size_t>(std::count_if(
        lines.begin(), lines.end(), [&](const std::string& l) { return l.find(what) != std::string::npos; }));
}

}  // namespace

TEST_CASE("ams_atm_sim_attr_cache reads each simulation attribute once, and keeps its default for one that is absent",
          "[refport][ex][atm][atmattr]") {
    A1AttrSeen s{};
    Script script;
    script.seconds = 3.0;
    script.setup = [](process::Network& net, process::ObjId, process::ObjId) {
        // Each is the opposite of the file's own default, so an answer that came from
        // the default and not from the attribute is seen. Three are left out on purpose.
        net.set_sim_attr("ATM Routing Stop Time", process::AttrValue{12.5});
        net.set_sim_attr("ATM VC Routes Export", process::AttrValue{std::int64_t{1}});
        net.set_sim_attr("ATM Dynamic Routing Protocol", process::AttrValue{std::int64_t{2}});
        net.set_sim_attr("compound_cell_enabled", process::AttrValue{std::int64_t{1}});
        net.set_sim_attr("duration", process::AttrValue{3.0});
    };
    script.begin = [&s] { a1_attr_probe(&s); };
    const ScriptRun run = run_script(script);
    INFO("run errors: " << joined(run.errors));
    CHECK(run.errors.empty());
    CHECK(s.stop_first == 12.5);
    CHECK(s.stop_second == 12.5);
    CHECK(s.vc_rte_first == 1);
    CHECK(s.vc_rte_second == 1);
    CHECK(s.drp == 2);
    CHECK(s.compound == 1);
    // Absent: the three keep their initialisers (:148, :207, :118).
    CHECK(s.sscop_eff == 0);
    CHECK(s.sim_eff == 0);
    CHECK(s.addr_info == 0);
    CHECK(s.drp_default == 0);
    // :72-76 the duration is oms_sim_attr_cache's.
    CHECK(s.duration == 3.0);
}

TEST_CASE("ams_atm_sim_attr_cache answers a second network with its own attributes, not the first one's",
          "[refport][ex][atm][atmattr][k50]") {
    // Without the reset of finding K50 the function statics at :38 and :178-179 would still hold
    // 12.5 and 2 from the case above, whichever case ran first.
    A1AttrSeen s{};
    Script script;
    script.setup = [](process::Network& net, process::ObjId, process::ObjId) {
        net.set_sim_attr("ATM Routing Stop Time", process::AttrValue{40.0});
    };
    script.begin = [&s] { a1_attr_probe(&s); };
    const ScriptRun run = run_script(script);
    INFO("run errors: " << joined(run.errors));
    CHECK(run.errors.empty());
    CHECK(s.stop_first == 40.0);
    CHECK(s.drp == s.drp_default);
    CHECK(s.vc_rte_first == 0);
    CHECK(s.compound == 0);
    // :74-76 with no "duration" attribute the answer is AMSC_ATM_SIM_DURATION_DEFAULT.
    CHECK(s.duration == 1000.0);
}

TEST_CASE("ams_atm_route_lookup: the n-th best next hop of a class, or the one through a stated port",
          "[refport][ex][atm][atmrte]") {
    A1RteSeen s{};
    Script script;
    script.begin = [&s] { a1_rte_probe(&s); };
    const ScriptRun run = run_script(script);
    INFO("run errors: " << joined(run.errors));
    CHECK(run.errors.empty());
    CHECK(s.port_unknown == -2);
    CHECK(s.index_unspec == -1);
    CHECK(s.unknown_dest == 0);
    CHECK(s.unknown_dest_port == s.port_unknown);
    CHECK(s.best == 1);
    CHECK(s.best_port == 3);
    CHECK(s.second == 1);
    CHECK(s.second_port == 5);
    CHECK(s.third == 0);
    CHECK(s.third_port == s.port_unknown);
    CHECK(s.negative_index_port == 3);
    CHECK(s.preferred == 1);
    CHECK(s.preferred_port == 5);
    CHECK(s.preferred_absent == 0);
    CHECK(s.preferred_absent_port == 4);
    CHECK(s.other_class == 1);
    CHECK(s.other_class_port == 8);
}

TEST_CASE("pnni_gbl_support hands out one of each network-wide table, and one topology database per node",
          "[refport][ex][atm][pnnigbl]") {
    // NOT driven: pnni_gbl_support_load_balancing_scheme_get for a node nobody set, once the table
    // exists. :110 gets a nil item and :114 dereferences it (finding K90 (b)).
    A1GblSeen s{};
    Script script;
    script.begin = [&s] { a1_gbl_probe(&s); };
    const ScriptRun run = run_script(script);
    INFO("run errors: " << joined(run.errors));
    CHECK(run.errors.empty());
    CHECK(s.map_same == 1);
    CHECK(s.map_size == 0);
    CHECK(s.names_same == 1);
    CHECK(s.lb_max == 1);
    CHECK(s.lb_before == s.lb_max);
    CHECK(s.lb_after_a == 0);
    CHECK(s.lb_after_b == 3);
    CHECK(s.tdb_same == 1);
    CHECK(s.tdb_count == 0);
    CHECK(s.tdb_peer_nil == 1);
    CHECK(s.tdb_table_set == 1);
    CHECK(s.hello_before == 0);
    CHECK(s.hello_after == 1);
}

TEST_CASE("ams_pk_support: the frame, cell-header and record-route structures as they are made and copied",
          "[refport][ex][atm][atmpk]") {
    A1PkSeen s{};
    Script script;
    script.begin = [&s] { a1_pk_probe(&s); };
    const ScriptRun run = run_script(script);
    INFO("run errors: " << joined(run.errors));
    CHECK(run.errors.empty());
    CHECK(s.frame_all_minus_one == 1);
    CHECK(s.frame_copy_equal == 1);
    CHECK(s.frame_copy_distinct == 1);
    // ams_atm_cell_fdstruct_create. call_ref, the tenth member, is assigned by nothing in the file.
    CHECK(s.cell_gfc == 0);
    CHECK(s.cell_vpi == -1);
    CHECK(s.cell_vci == -1);
    CHECK(s.cell_pt == 0);
    CHECK(s.cell_clp == 0);
    CHECK(s.cell_port == -1);
    CHECK(s.cell_in_port == -1);
    CHECK(s.cell_in_vpi == -1);
    CHECK(s.cell_in_vci == -1);
    CHECK(s.cell_copy_vpi == 3077);
    CHECK(s.cell_copy_distinct == 1);
    CHECK(s.route_lists_nil == 1);
    CHECK(s.route_nil_list_copy_nil == 1);
    CHECK(s.route_copy_size == 21);
    CHECK(s.route_copy_equal_text == 1);
    CHECK(s.route_copy_distinct_strings == 1);
    // :124 thirteen lines for a frame, :378 nine for a cell header; the formats are the
    // file's own.
    CHECK(s.frame_print_lines == 13);
    CHECK(std::string(s.frame_first_line) == "      ID          int         41              (48)");
    CHECK(s.cell_print_lines == 9);
    CHECK(std::string(s.cell_third_line) == "      VCI           int         77              (16)");
}

TEST_CASE("ams_qm_support: the priority mapping, the dequeue time in cell slots, and the ATM row of the queue manager",
          "[refport][ex][atm][atmqm]") {
    A1QmSeen s{};
    Script script;
    script.begin = [&s] { a1_qm_probe(&s); };
    const ScriptRun run = run_script(script);
    INFO("run errors: " << joined(run.errors));
    CHECK(run.errors.empty());
    // Labels {-, 5, 9, 7}: queue 2, then 3, then 1, from the top index down; the signalling
    // queue, index 0, is always last (:247). The labels are consumed (:278).
    CHECK(s.map[3] == 0);
    CHECK(s.map[2] == 2);
    CHECK(s.map[1] == 3);
    CHECK(s.map[0] == 1);
    CHECK(s.labels_after[1] == -1);
    CHECK(s.labels_after[2] == -1);
    CHECK(s.labels_after[3] == -1);
    CHECK(s.labels_after[0] == 99);
    // With a low-latency queue it is queue 1 and sits just under the signalling queue (:253-258).
    CHECK(s.map_llq[3] == 0);
    CHECK(s.map_llq[2] == 1);
    CHECK(s.map_llq[1] == 2);
    CHECK(s.map_llq[0] == 3);
    CHECK(s.delta == 6);
    CHECK(s.dequeue == Approx(0.011).epsilon(1e-12));
    CHECK(s.dequeue_default_rate == Approx(11 * 2.7e-8).epsilon(1e-9));
    CHECK(s.delta_overflow == s.max_int);
    // The reset between networks (K50) puts oms_qm's table back, so the row is empty before.
    CHECK(s.row_set_before == 0);
    CHECK(s.row_set_after == 1);
    CHECK(s.row_is_attr_get == 1);
}

TEST_CASE("ams_sscop_support: PDU names, parameter blocks by kind, and the retransmission queue",
          "[refport][ex][atm][sscop]") {
    A1SscopSeen s{};
    Script script;
    script.setup = [](process::Network& net, process::ObjId, process::ObjId) {
        (void)net.formats().add(packet::FormatDef{"a1_sscop_pdu", {packet::FieldDef::uint_("n", 32)}});
    };
    script.begin = [&s] { a1_sscop_probe(&s); };
    const ScriptRun run = run_script(script);
    INFO("run errors: " << joined(run.errors));
    CHECK(run.errors.empty());
    CHECK(std::string(s.name_sd) == "SD");
    CHECK(std::string(s.name_erak) == "ERAK");
    CHECK(std::string(s.name_high) == "Invalid");
    CHECK(std::string(s.name_negative) == "Invalid");
    CHECK(s.sd_type == 8);
    CHECK(s.stat_type == 11);
    CHECK(s.bgn_type == 1);
    CHECK(s.copy_sd_ns == 12);
    CHECK(s.copy_sd_distinct == 1);
    CHECK(s.stat_copy_list_distinct == 1);
    CHECK(s.stat_copy_size == 1);
    CHECK(s.stat_copy_first == 31);
    CHECK(s.stat_copy_shares_elements == 1);
    CHECK(s.queue_after_insert == 3);
    CHECK(s.queue_after_reset == 0);
}

TEST_CASE("ams_atm_ima_support: round robin over the working member ports, and a flow's outgoing identity per port",
          "[refport][ex][atm][atmima]") {
    // NOT driven: ams_atm_ima_num_active_ports_get with a member bandwidth of zero, which returns
    // a value nothing assigned (:811-818, finding K90 (a)); and the procedures that read a port
    // configuration table, which need the switch's compound attributes.
    A1ImaSeen s{};
    Script script;
    script.begin = [&s] { a1_ima_probe(&s); };
    const ScriptRun run = run_script(script);
    INFO("run errors: " << joined(run.errors));
    CHECK(run.errors.empty());
    // Members 0 and 2 work, member 1 has failed: streams 20, 22, 20, 22, ...
    const int want_stream[6] = {20, 22, 20, 22, 20, 22};
    const int want_index[6] = {0, 2, 0, 2, 0, 2};
    for (int i = 0; i < 6; ++i) {
        INFO("turn " << i);
        CHECK(s.rr[i] == want_stream[i]);
        CHECK(s.rr_index[i] == want_index[i]);
    }
    CHECK(s.failed_stream == 20);
    CHECK(s.failed_index == 0);
    CHECK(s.active_ports == 2);
    CHECK(s.cmp_equal == 0);
    CHECK(s.cmp_less == 1);
    CHECK(s.cmp_greater == -1);
    // oms_basetraf_get_flow_index counts from 1 in a function static, which the reset put back.
    CHECK(s.out_first == 1.0);
    CHECK(s.out_again == 1.0);
    CHECK(s.out_other_flow == 2.0);
    CHECK(s.out_other_port == 3.0);
    CHECK(s.lists_allocated == 1);
    CHECK(s.list0_size == 2);
    CHECK(s.list1_size == -1);
}

TEST_CASE("ams_atm_layer_find walks the streams into a module until the registry names an ATM layer",
          "[refport][ex][atm][atmgw]") {
    // script <- a <- layer          the walk goes against the streams (OPC_TOPO_ASSOC_IN)      
    // lone   <- ip <- behind_ip     and does not pass a module registered as "ip" (:627)
    A1GwSeen s{};
    struct { process::ObjId a, layer, ip, behind_ip, lone; } m{};
    Script script;
    script.setup = [&m](process::Network& net, process::ObjId node, process::ObjId module) {
        process::ModuleAttrs attrs;
        attrs.process_model = "sink";
        const auto add = [&](const char* name) {
            auto r = net.add_module(node, name, process::ModuleKind::Processor, attrs);
            return r ? *r : process::kInvalidObjId;
        };
        m.a = add("a");
        m.layer = add("layer");
        m.ip = add("ip");
        m.behind_ip = add("behind_ip");
        m.lone = add("lone");
        (void)net.add_stream(m.a, module, process::StreamAttrs{});
        (void)net.add_stream(m.layer, m.a, process::StreamAttrs{});
        (void)net.add_stream(m.ip, m.lone, process::StreamAttrs{});
        (void)net.add_stream(m.behind_ip, m.ip, process::StreamAttrs{});
    };
    script.begin = [&s, &m] {
        a1_gw_probe(&s, static_cast<int>(m.a), static_cast<int>(m.layer), static_cast<int>(m.ip),
                    static_cast<int>(m.behind_ip), static_cast<int>(m.lone));
    };
    const ScriptRun run = run_script(script);
    INFO("run errors: " << joined(run.errors));
    CHECK(run.errors.empty());
    CHECK(s.from_script == static_cast<int>(m.layer));
    CHECK(s.from_a == static_cast<int>(m.layer));
    CHECK(s.from_blocked == s.undef);
    // Nothing sends to `layer`, and the walk never asks about the module it starts from.
    CHECK(s.from_layer_itself == s.undef);
}

TEST_CASE("the ATM PVC and PNNI notification logs write what their sources say, once where they say once",
          "[refport][ex][atm][atmlog]") {
    A1LogSeen s{};
    Script script;
    script.begin = [&s] { a1_log_probe(&s); };
    const ScriptRun run = run_script(script);
    INFO("run errors: " << joined(run.errors));
    INFO("log: " << joined(run.logs));
    CHECK(run.errors.empty());
    // oms_atm_pvc_notif_log_support.ex.c:142: entry number, counted, expected, expected, expected.
    CHECK(count_containing(run.logs, " SPVx Entry Number: 17\n") == 1);
    CHECK(count_containing(run.logs, " Number of fields counted: 3\n Number of fields expected: 5\n") == 1);
    CHECK(count_containing(run.logs, "directory to convert the file to the new 5 field format") == 1);
    // :1178: accepted is attempted less rejected.
    CHECK(count_containing(run.logs, " Routed 8 out of 10 calls \n") == 1);
    // pnni_rte_notif_log_support.ex.c:301 and :233.
    CHECK(std::string(s.cause_no_route) == "No route from source to destination");
    CHECK(std::string(s.cause_unknown) == "Unknown value (-77)");
    CHECK(count_containing(run.logs,
                           "Crankback received from call with reference # = 41\n\nCAUSE: Destination is unreachable from this node\n") == 1);
    // :365 written by the first call only.
    CHECK(count_containing(run.logs, "Load balancing scheme is being changed to") == 1);
}
