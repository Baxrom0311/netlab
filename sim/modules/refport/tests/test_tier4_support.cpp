// The support files of the fourth tier, each driven through its own interface from a process the
// way a reference model drives it:
//
//   ip/ip_higher_layer_proto_reg_sup.ex.c   [higher_layer]   utilities/oms/oms_log_support.ex.c [omslog]
//   ip/ip_sim_attr_cache.ex.c               [ipattr]         utilities/oms/oms_dim_stat_support.ex.c [dimstat]
//   ip/ip_mcast_support.ex.c                [mcast]          utilities/oms/oms_buffer.ex.c [omsbuffer]
//   ip/ip_rte_slot.ex.c                     [rteslot]        utilities/oms/oms_rr.ex.c [omsrr]
//   umts/umts_gtp_support.ex.c              [gtp]            utilities/oms/oms_path_support.ex.c [omspath]
//
// (oms_ptree has its own file; oms_dl is in test_tier4_refusals.)
//
// PROVENANCE: ours. Nothing here is copied from the reference. Line numbers cite the copies under
// ref/src (a few lines ahead of the reference's own, for the provenance header). Each expected value
// is what the cited lines say the procedure does, worked out by hand.
//
// THE FILES KEEP STATE AT FILE SCOPE (finding K50, which another change owns), and one test binary
// is one process: a table one case fills is still filled in the next. So the cases here use
// labels and names no other test uses, state what they assume about order where they assume
// anything, and assert relative values where an absolute one would depend on who ran first.

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

#include "script_process.hpp"

extern "C" {
#include "opnet.h"
#include "ip_higher_layer_proto_reg_sup.h"
#include "ip_rte_slot.h"
#include "ip_sim_attr_cache.h"
#include "oms_buffer.h"
#include "oms_dim_stat_support.h"
#include "oms_log_support.h"
#include "oms_path_support.h"
#include "oms_pr.h"
#include "oms_rr.h"
#include "tier4_c_probe.h"
}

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

// ---- ip_higher_layer_proto_reg_sup ---------------------------------------------------------------

TEST_CASE("higher-layer protocol registration: the reference's table, asked first", "[refport][ex][tier4][higher_layer]") {
    struct {
        int a = 0, b = 0, a_again = 0, a_other = 0, c = 0, d = 0, e = 0;
        int found_b = 0, found_a = 0, found_udp = 0, found_nobody = 0;
        Boolean b_inet = OPC_FALSE, a_inet = OPC_TRUE, udp_inet = OPC_FALSE;
        std::string name_a, name_d;
        bool name_missing_is_nil = false;
    } s;
    Script script;
    script.begin = [&s] {
        // :115-121 a label nobody has registered, asked with -1, takes the next custom number
        // (from 500, IPC_INITIAL_HIGHER_LAYER_CUST_PROTO_ID) and moves the counter on.
        s.a = -1;
        Ip_Higher_Layer_Protocol_Register("t4_proto_a", &s.a);
        s.b = -1;
        Inet_Higher_Layer_Protocol_Register("t4_proto_b", &s.b);
        // :73-77 the same label with -1 again is told its number.
        s.a_again = -1;
        Ip_Higher_Layer_Protocol_Register("t4_proto_a", &s.a_again);
        // :80-86 the same label with a different number is told its number and a warning is logged.
        s.a_other = 7777;
        Ip_Higher_Layer_Protocol_Register("t4_proto_a", &s.a_other);
        // :126-141 a new label asking for a number that is taken gets the next custom one, logged.
        s.c = s.a;
        Ip_Higher_Layer_Protocol_Register("t4_proto_c", &s.c);
        // :144-152 a new label with a free number keeps it, and the counter jumps past it.
        s.d = s.c + 1000;
        Ip_Higher_Layer_Protocol_Register("t4_proto_d", &s.d);
        s.e = -1;
        Ip_Higher_Layer_Protocol_Register("t4_proto_e", &s.e);

        s.found_b = ip_higher_layer_proto_id_find("t4_proto_b", &s.b_inet);
        s.found_a = ip_higher_layer_proto_id_find("t4_proto_a", &s.a_inet);
        // Nobody registers "udp" in this binary: the answer is this product's own table
        // (src/ref_ip_support.cpp, finding K63).
        s.found_udp = ip_higher_layer_proto_id_find("udp", &s.udp_inet);
        Boolean scratch = OPC_FALSE;
        s.found_nobody = ip_higher_layer_proto_id_find("t4_proto_nobody", &scratch);
        if (const char* n = ip_higher_layer_proto_name_find(s.a)) s.name_a = n;
        if (const char* n = ip_higher_layer_proto_name_find(s.d)) s.name_d = n;
        s.name_missing_is_nil = ip_higher_layer_proto_name_find(s.d + 500000) == OPC_NIL;
    };
    const ScriptRun run = run_script(script);
    INFO("first custom number " << s.a);
    INFO("run errors: " << joined(run.errors));
    CHECK(run.errors.empty());
    CHECK(s.a >= IPC_INITIAL_HIGHER_LAYER_CUST_PROTO_ID);
    CHECK(s.b == s.a + 1);
    CHECK(s.a_again == s.a);
    CHECK(s.a_other == s.a);
    CHECK(s.c == s.a + 2);
    CHECK(s.d == s.a + 2 + 1000);
    CHECK(s.e == s.d + 1);
    CHECK(s.found_b == s.b);
    CHECK(s.b_inet == OPC_TRUE);
    CHECK(s.found_a == s.a);
    CHECK(s.a_inet == OPC_FALSE);
    CHECK(s.found_udp == IpC_Protocol_Udp);
    CHECK(s.udp_inet == OPC_TRUE);
    CHECK(s.found_nobody == IpC_Protocol_Unspec);
    CHECK(s.name_a == "t4_proto_a");
    CHECK(s.name_d == "t4_proto_d");
    CHECK(s.name_missing_is_nil);
    // The two warnings, one each (:325-352 and :361-388).
    CHECK(count_containing(run.logs, "already registered with") == 1);
    CHECK(count_containing(run.logs, "is assigned to a") == 1);
}

// ---- ip_sim_attr_cache -----------------------------------------------------------------------------

TEST_CASE("ip_sim_attr_cache reads each simulation attribute once", "[refport][ex][tier4][ipattr]") {
    // The first answer is cached in a function static (:74-75, :104-105), so this is the ONLY
    // case in the binary that may call these two getters: a second network would be told the
    // first one's values (K50).
    struct {
        Boolean igmp_first = OPC_TRUE, igmp_second = OPC_TRUE;
        int imp_exp_first = -1, imp_exp_second = -1;
    } s;
    Script script;
    script.setup = [](process::Network& net, process::ObjId, process::ObjId) {
        // Both values are the opposite of the file's own defaults (:28 OPC_TRUE, :30 0), so an
        // answer that came from the default and not from the attribute is seen.
        net.set_sim_attr("IGMP Sim Efficiency", process::AttrValue{std::int64_t{0}});
        net.set_sim_attr("IP Routing Table Export/Import", process::AttrValue{std::int64_t{2}});
    };
    script.begin = [&s] {
        s.igmp_first = ip_igmp_sim_eff_sim_attr_get(OPC_FALSE);
        s.imp_exp_first = ip_rte_imp_exp_sim_attr_get(OPC_FALSE);
        s.igmp_second = ip_igmp_sim_eff_sim_attr_get(OPC_FALSE);
        s.imp_exp_second = ip_rte_imp_exp_sim_attr_get(OPC_FALSE);
    };
    const ScriptRun run = run_script(script);
    INFO("run errors: " << joined(run.errors));
    CHECK(run.errors.empty());
    CHECK(s.igmp_first == OPC_FALSE);
    CHECK(s.imp_exp_first == 2);
    CHECK(s.igmp_second == OPC_FALSE);
    CHECK(s.imp_exp_second == 2);
}

// ---- ip_mcast_support ------------------------------------------------------------------------------

TEST_CASE("multicast group membership by address, interface and port", "[refport][ex][tier4][mcast]") {
    // The calls and the lines they cite are in tests/tier4_c_probe.c (t4_mcast_probe).
    T4McastSeen s{};
    s.before = s.other_port = s.other_intf = s.unicast = s.after_delete = 1;
    Script script;
    script.begin = [&s] { t4_mcast_probe(&s); };
    const ScriptRun run = run_script(script);
    INFO("run errors: " << joined(run.errors));
    CHECK(run.errors.empty());
    CHECK(s.before == 0);
    CHECK(s.size_after_two == 2);
    CHECK(s.size_after_duplicate == 2);
    CHECK(s.size_after_unicast == 2);
    CHECK(s.unicast == 0);
    CHECK(s.exact == 1);
    CHECK(s.other_port == 0);
    CHECK(s.any_port == 1);
    CHECK(s.other_intf == 0);
    CHECK(s.all_intfs_entry == 1);
    CHECK(s.wrong_delete_kept == 1);
    CHECK(s.after_delete == 0);
    CHECK(s.size_end == 0);
}

// ---- ip_rte_slot -----------------------------------------------------------------------------------

TEST_CASE("ip_rte_slot_forward: a direct invocation, or a process interrupt after size over rate",
          "[refport][ex][tier4][rteslot]") {
    struct Seen {
        int type = -1, code = -1;
        double at = -1;
        bool argmem_is_packet = false, ici_present = false;
        long long ici_packet_bits = -1;
        int ici_packet_n = -1;
    };
    struct {
        std::vector<Seen> seen;
        Packet* direct = nullptr;
    } s;
    Script script;
    script.setup = [](process::Network& net, process::ObjId, process::ObjId) {
        // The installation's ip/ip_rte_slot.ic.m declares one attribute, `packet`, a structure
        // defaulting to OPC_NIL; rtesupport/src/registry.cpp declares the same for this product.
        if (net.formats().find("ip_rte_slot") == nullptr)
            (void)net.formats().add(packet::FormatDef{"ip_rte_slot", {packet::FieldDef::packet("packet")}});
        (void)net.formats().add(packet::FormatDef{"t4_slot_pk", {packet::FieldDef::uint_("n", 32)}});
    };
    script.begin = [&s] {
        Prohandle slots[2];
        slots[0] = op_pro_create("test_script_child", OPC_NIL);
        slots[1] = op_pro_create("test_script_child", OPC_NIL);
        IpT_Routing_Slot_Ptc_Mem mem{};
        mem.num_slots = 2;
        mem.slot_prohandles = slots;
        // :34-39 a negative rate: the slot is invoked there and then with the packet as argument.
        mem.forwarding_rate = -1.0;
        s.direct = op_pk_create_fmt("t4_slot_pk");
        ip_rte_slot_forward(s.direct, 1, &mem);
        op_pk_destroy(s.direct);
        // :40-55 otherwise an ICI carries the packet and the slot is interrupted, code 89, after
        // size / rate: 32 bits at 64 bit/s is half a second.
        mem.forwarding_rate = 64.0;
        Packet* later = op_pk_create_fmt("t4_slot_pk");
        op_pk_nfd_set(later, "n", 41);
        ip_rte_slot_forward(later, 0, &mem);
        // In the reference the receiving slot gets this very pointer and destroys it. Here the
        // ICI took a copy (opnet_c_shim.cpp, op_ici_attr_set; finding K77), so the sender's
        // handle is still the sender's and nothing else will free it.
        op_pk_destroy(later);
    };
    script.child = [&s] {
        Seen now;
        now.type = op_intrpt_type();
        now.code = op_intrpt_code();
        now.at = op_sim_time();
        now.argmem_is_packet = s.direct != nullptr && op_pro_argmem_access() == s.direct;
        if (Ici* ici = op_intrpt_ici()) {
            now.ici_present = true;
            Packet* carried = nullptr;
            if (op_ici_attr_get(ici, "packet", &carried) == OPC_COMPCODE_SUCCESS && carried != nullptr) {
                now.ici_packet_bits = static_cast<long long>(op_pk_total_size_get(carried));
                int n = -1;
                op_pk_nfd_get(carried, "n", &n);
                now.ici_packet_n = n;
                op_pk_destroy(carried);
            }
            op_ici_destroy(ici);
        }
        s.seen.push_back(now);
    };
    const ScriptRun run = run_script(script);
    INFO("run errors: " << joined(run.errors));
    CHECK(run.errors.empty());
    REQUIRE(s.seen.size() == 2);
    CHECK(s.seen[0].at == 0.0);
    CHECK(s.seen[0].argmem_is_packet);
    CHECK_FALSE(s.seen[0].ici_present);
    CHECK(s.seen[1].type == OPC_INTRPT_PROCESS);
    CHECK(s.seen[1].code == IPC_ROUTING_SLOT_FORWARD);
    CHECK(s.seen[1].at == 0.5);
    CHECK(s.seen[1].ici_present);
    CHECK(s.seen[1].ici_packet_bits == 32);
    CHECK(s.seen[1].ici_packet_n == 41);
}

// ---- umts_gtp_support ------------------------------------------------------------------------------

TEST_CASE("umts_gtp_support: discovering the GGSN's GTP module, the HLR lookup and the PDU hand-off",
          "[refport][ex][tier4][gtp]") {
    // The calls and the lines they cite are in tests/tier4_c_probe.c (t4_gtp_probe).
    //
    // NOT driven: the three procedures that build an ICI (umts_gtp_support_iface_ici_create_install,
    // _uninstall and _command_send, :176-257). Their formats, umts_gtp_iface and umts_gtp_command,
    // are declared by no module of this product yet.
    T4GtpSeen s{};
    s.hlr_unknown = 1;
    struct {
        int strm_seen = -1;
        long long delivered_bits = -1;
    } got;
    Script script;
    script.setup = [](process::Network& net, process::ObjId node, process::ObjId module) {
        (void)net.formats().add(packet::FormatDef{"t4_gtp_pdu", {packet::FieldDef::uint_("n", 32)}});
        // The GTP module's input stream 10 has to exist for a packet to be delivered on it: in
        // the reference's node models it is the stream from the IP module.
        process::ModuleAttrs a;
        a.process_model = "sink";
        if (auto ip = net.add_module(node, "ip", process::ModuleKind::Processor, a)) {
            process::StreamAttrs strm;
            strm.dest_index = 10;
            (void)net.add_stream(*ip, module, strm);
        }
    };
    script.begin = [&s] { t4_gtp_probe(&s); };
    script.intrpt = [&got] {
        if (op_intrpt_type() != OPC_INTRPT_STRM) return;
        got.strm_seen = op_intrpt_strm();
        if (Packet* p = op_pk_get(got.strm_seen)) {
            got.delivered_bits = static_cast<long long>(op_pk_total_size_get(p));
            op_pk_destroy(p);
        }
    };
    const ScriptRun run = run_script(script);
    INFO("run errors: " << joined(run.errors));
    CHECK(run.errors.empty());
    CHECK(s.before == s.invalid_objid);
    CHECK(s.info_nil_before == 1);
    CHECK(s.after == s.self);
    CHECK(s.info_set_after == 1);
    CHECK(s.info_objid == s.self);
    CHECK(s.rem == 11);
    CHECK(s.dest == 22);
    CHECK(s.tos == 3);
    CHECK(s.msg == 4);
    CHECK(s.hlr_known == 1);
    CHECK(s.hlr_unknown == 0);
    CHECK(s.strm_constant == 10);
    CHECK(got.strm_seen == s.strm_constant);
    CHECK(got.delivered_bits == 32);
}

// ---- oms_log_support -------------------------------------------------------------------------------

TEST_CASE("oms_log_support collects messages and writes one entry at the dump time", "[refport][ex][tier4][omslog]") {
    struct {
        OmsT_Log_Handle h = nullptr;
        char header[128] = {};
        std::size_t logs_at_begin = 0;
    } s;
    Script script;
    script.seconds = 2.0;
    script.begin = [&s] {
        oms_log_header_message_create(s.header, "T4 HEADER %d", 9);
        // An incident limit of 2: :83 tests num_entries > max BEFORE inserting, so three messages
        // are kept (0, 1 and 2 are not greater than 2), the fourth call stores the notice that
        // there are more, and the fifth is dropped (:85-86).
        s.h = oms_log_handle_create(OpC_Log_Category_Protocol, "T4", "Collected", 2, 0.5, s.header, "T4 TAIL");
        oms_log_handle_severity_set(s.h, PrgC_Log_Severity_Warning);
        oms_log_message_append(s.h, "t4-one %d\n", 1);
        // :125-131 the unique form drops a message that is already there.
        oms_log_message_append_unique(s.h, "t4-one %d\n", 1);
        oms_log_message_append_unique(s.h, "t4-two\n");
        oms_log_message_append(s.h, "t4-three\n");
        oms_log_message_append(s.h, "t4-four\n");
        oms_log_message_append(s.h, "t4-five\n");
        // 1 s is after the dump at 0.5 s: the handle is no longer valid (:215) and :147-148 drops
        // what is appended to it.
        op_intrpt_schedule_self(1.0, 0);
    };
    script.intrpt = [&s] { oms_log_message_append(s.h, "t4-late\n"); };
    script.after = [&s](process::Network&) {
        // The reference never frees the handle after a dump (:214-217 clears it and keeps it);
        // the test does, so that the leak checker has nothing to say about this case.
        oms_log_handle_destroy(s.h);
    };
    const ScriptRun run = run_script(script);
    INFO("run errors: " << joined(run.errors));
    CHECK(run.errors.empty());
    std::string entry;
    std::size_t entries = 0;
    for (const std::string& l : run.logs)
        if (l.find("T4 HEADER 9") != std::string::npos) {
            entry = l;
            ++entries;
        }
    INFO(entry);
    REQUIRE(entries == 1);
    const auto pos = [&](const char* what) { return entry.find(what); };
    CHECK(pos("T4 HEADER 9") < pos("t4-one 1"));
    CHECK(pos("t4-one 1") < pos("t4-two"));
    CHECK(pos("t4-two") < pos("t4-three"));
    CHECK(pos("t4-three") < pos("There are additional messages"));
    CHECK(pos("maximum number of entries limit") != std::string::npos);
    CHECK(pos("There are additional messages") < pos("T4 TAIL"));
    CHECK(pos("t4-four") == std::string::npos);
    CHECK(pos("t4-five") == std::string::npos);
    CHECK(pos("t4-late") == std::string::npos);
    // The duplicate was dropped: "t4-one 1" appears once.
    CHECK(entry.find("t4-one 1", pos("t4-one 1") + 1) == std::string::npos);
}

// ---- oms_dim_stat_support --------------------------------------------------------------------------

TEST_CASE("oms_dim_stat_support hands out the dimensions of a declared statistic, one per key",
          "[refport][ex][tier4][dimstat]") {
    struct {
        bool a = false, b = false, c_nil = false, a_again_same = false, undeclared_nil = false;
        bool valid_a = false, valid_nil = true, got_a_same = false;
        std::vector<process::Sample> dim0, dim1;
    } s;
    Script script;
    script.setup = [](process::Network& net, process::ObjId, process::ObjId module) {
        process::StatDef d;
        d.group = "T4";
        d.name = "Dim";
        d.scope = process::StatScope::Local;
        d.dimension = 2;
        if (auto* m = net.module(module)) m->declare_statistic(d);
    };
    script.begin = [&s] {
        const Objid self = op_id_self();
        OmsT_Dim_Stat_Handle a = Oms_Dim_Stat_Reg(self, "T4", "Dim", "key-a", OPC_STAT_LOCAL);
        OmsT_Dim_Stat_Handle b = Oms_Dim_Stat_Reg(self, "T4", "Dim", "key-b", OPC_STAT_LOCAL);
        // :350 the statistic is declared with two dimensions and both are taken.
        OmsT_Dim_Stat_Handle c = Oms_Dim_Stat_Reg(self, "T4", "Dim", "key-c", OPC_STAT_LOCAL);
        // :168-176 a key that is registered gets its handle back, not a new dimension.
        OmsT_Dim_Stat_Handle a_again = Oms_Dim_Stat_Reg(self, "T4", "Dim", "key-a", OPC_STAT_LOCAL);
        // An undeclared statistic has dimension 0 and admits no registration.
        OmsT_Dim_Stat_Handle none = Oms_Dim_Stat_Reg(self, "T4", "Undeclared", "key-a", OPC_STAT_LOCAL);
        s.a = a != OPC_NIL;
        s.b = b != OPC_NIL && b != a;
        s.c_nil = c == OPC_NIL;
        s.a_again_same = a_again == a;
        s.undeclared_nil = none == OPC_NIL;
        s.valid_a = Oms_Dim_Stat_Handle_Is_Valid(a) == OPC_TRUE;
        s.valid_nil = Oms_Dim_Stat_Handle_Is_Valid(c) == OPC_TRUE;
        Oms_Dim_Stat_Write(a, 5.0);
        Oms_Dim_Stat_Write(b, 7.0);
        Oms_Dim_Stat_Write_T(b, 8.0, 0.25);
        Oms_Dim_Stat_Write(c, 99.0);  // :203 a nil handle writes nothing
    };
    process::ObjId module = process::kInvalidObjId;
    script.after = [&s, &module](process::Network& net) {
        // :356 registers with op_stat_obj_reg on the module, so the series is the OBJECT's.
        if (const auto* v = net.object_stat(module, module, "T4.Dim", 0)) s.dim0 = *v;
        if (const auto* v = net.object_stat(module, module, "T4.Dim", 1)) s.dim1 = *v;
    };
    const auto setup = script.setup;
    script.setup = [&module, setup](process::Network& net, process::ObjId node, process::ObjId m) {
        module = m;
        setup(net, node, m);
    };
    const ScriptRun run = run_script(script);
    INFO("run errors: " << joined(run.errors));
    CHECK(run.errors.empty());
    CHECK(s.a);
    CHECK(s.b);
    CHECK(s.c_nil);
    CHECK(s.a_again_same);
    CHECK(s.undeclared_nil);
    CHECK(s.valid_a);
    CHECK_FALSE(s.valid_nil);
    REQUIRE(s.dim0.size() == 1);
    CHECK(s.dim0[0].value == 5.0);
    REQUIRE(s.dim1.size() == 2);
    CHECK(s.dim1[0].value == 7.0);
    CHECK(s.dim1[1].value == 8.0);
    CHECK(s.dim1[1].time == netlab::SimTime::from_seconds(0.25));
}

// ---- oms_buffer ------------------------------------------------------------------------------------

namespace {
double t4_element_size(void* element) { return *static_cast<double*>(element); }
int t4_destroyed = 0;
void t4_element_destroy(void*) { ++t4_destroyed; }
}  // namespace

TEST_CASE("oms_buffer: a pool's limits, FIFO order, and what an overflow answers", "[refport][ex][tier4][omsbuffer]") {
    static double e10 = 10, e20 = 20, e30 = 30, e45 = 45, e5 = 5;
    struct {
        OmsT_Buffer_Create pool_status = OmsC_Buffer_Create_Memory_Alloc_Failed;
        OmsT_Buffer_Create no_size_proc = OmsC_Buffer_Create_Success;
        OmsT_Buffer_Create buffer_status = OmsC_Buffer_Create_Memory_Alloc_Failed;
        bool no_size_proc_nil = false;
        std::vector<int> enq;
        int null_element = -1, null_handle = -1;
        double elements_after = -1, units_after = -1, pool_units = -1, free_units = -1;
        void* head = nullptr;
        double head_time = -1;
        int find_30 = -2, find_absent = -2;
        void* first_out = nullptr;
        void* second_out = nullptr;
        bool empty_mid = true, empty_end = false;
        int after_room = -1;
    } s;
    Script script;
    script.begin = [&s] {
        // :143-148 a pool with no size procedure is refused, with the reason.
        s.no_size_proc_nil = oms_buffer_pool_create(100, 3, OPC_NIL, OPC_NIL, OPC_NIL, OPC_NIL, OPC_NIL, "t4 none",
                                                    "element", "elements", "unit", "units", OPC_NIL,
                                                    &s.no_size_proc) == OPC_NIL;
        // 60 units and no limit on the number of elements, FIFO (the pool's own criteria
        // procedure answers Insert_After for everything, :1143).
        OmsT_Buffer_Pool_Handle pool = oms_buffer_pool_create(
            60, OmsC_Buffer_Infinite, oms_buffer_pool_criteria_proc, t4_element_size, t4_element_destroy, OPC_NIL,
            OPC_NIL, "t4 pool", "element", "elements", "unit", "units", OPC_NIL, &s.pool_status);
        OmsT_Buffer_Handle buf = oms_buffer_create(pool, 60, 3, oms_buffer_pool_criteria_proc, OPC_NIL, "t4 buffer",
                                                   OPC_NIL, &s.buffer_status, OPC_NIL);
        s.null_handle = oms_buffer_enqueue(OPC_NIL, &e10, OPC_NIL, 0.0);
        s.null_element = oms_buffer_enqueue(buf, OPC_NIL, OPC_NIL, 0.0);
        s.enq.push_back(oms_buffer_enqueue(buf, &e10, OPC_NIL, 0.0));
        s.enq.push_back(oms_buffer_enqueue(buf, &e30, OPC_NIL, 0.0));
        // 10 + 30 + 45 is more than 60 units.
        s.enq.push_back(oms_buffer_enqueue(buf, &e45, OPC_NIL, 0.0));
        s.enq.push_back(oms_buffer_enqueue(buf, &e20, OPC_NIL, 0.0));
        // Three elements are in; the buffer admits three.
        s.enq.push_back(oms_buffer_enqueue(buf, &e5, OPC_NIL, 0.0));
        s.elements_after = oms_buffer_num_elements_get(buf);
        s.units_after = oms_buffer_num_units_get(buf);
        s.pool_units = oms_buffer_pool_num_units_get(pool);
        s.free_units = oms_buffer_pool_free_units_get(pool);
        s.head = oms_buffer_access(buf, 0, &s.head_time);
        double when = -1;
        s.find_30 = oms_buffer_element_find(buf, &e30, &when);
        s.find_absent = oms_buffer_element_find(buf, &e45, &when);
        s.first_out = oms_buffer_dequeue(buf, 0, 0.0);
        s.empty_mid = oms_buffer_is_empty(buf) == OPC_TRUE;
        // One element left the buffer, so there is room for one again.
        s.after_room = oms_buffer_enqueue(buf, &e5, OPC_NIL, 0.0);
        s.second_out = oms_buffer_dequeue(buf, 0, 0.0);
        (void)oms_buffer_dequeue(buf, 0, 0.0);
        (void)oms_buffer_dequeue(buf, 0, 0.0);
        s.empty_end = oms_buffer_is_empty(buf) == OPC_TRUE;
        oms_buffer_destroy(buf);
        oms_buffer_pool_destroy(pool);
    };
    t4_destroyed = 0;
    const ScriptRun run = run_script(script);
    INFO("run errors: " << joined(run.errors));
    CHECK(run.errors.empty());
    CHECK(s.no_size_proc_nil);
    CHECK(s.no_size_proc == OmsC_Buffer_Create_Invalid_Size_Proc);
    CHECK(s.pool_status == OmsC_Buffer_Create_Success);
    CHECK(s.buffer_status == OmsC_Buffer_Create_Success);
    CHECK(s.null_handle == OmsC_Buffer_Enqueue_Null_Handle);
    CHECK(s.null_element == OmsC_Buffer_Enqueue_Null_Element);
    CHECK(s.enq == std::vector<int>{OmsC_Buffer_Enqueue_Success, OmsC_Buffer_Enqueue_Success,
                                    OmsC_Buffer_Enqueue_Units_Overflow, OmsC_Buffer_Enqueue_Success,
                                    OmsC_Buffer_Enqueue_Elements_Overflow});
    CHECK(s.elements_after == 3.0);
    CHECK(s.units_after == 60.0);
    CHECK(s.pool_units == 60.0);
    CHECK(s.free_units == 0.0);
    CHECK(s.head == &e10);
    CHECK(s.find_30 == 1);
    CHECK(s.find_absent < 0);
    CHECK(s.first_out == &e10);
    CHECK_FALSE(s.empty_mid);
    CHECK(s.after_room == OmsC_Buffer_Enqueue_Success);
    CHECK(s.second_out == &e30);
    CHECK(s.empty_end);
    CHECK(t4_destroyed == 0);  // everything was dequeued before the buffer went
}

namespace {
// Smallest value at the head. Asked about one existing element at a time, from the tail towards
// the head (:1426-1432): "keep going" while the new one is smaller, "after" at the first that is
// not. Two values are special so that the other two answers are exercised: 25 asks to go BEFORE
// the element it is first compared with, and 99 asks to be ignored.
OmsT_Buffer_Insert t4_sorted_criteria(OmsT_Buffer_Handle, void* insert, void* existing, double, void*) {
    const double v = *static_cast<double*>(insert);
    if (v == 99.0) return OmsC_Buffer_Insert_Ignore_Element;
    if (existing == nullptr) return OmsC_Buffer_Insert_After;  // :1352-1355, the empty buffer
    if (v == 25.0) return OmsC_Buffer_Insert_Before;
    return v < *static_cast<double*>(existing) ? OmsC_Buffer_Insert_Continue : OmsC_Buffer_Insert_After;
}
}  // namespace

TEST_CASE("oms_buffer: an insertion-criteria procedure decides where an element goes", "[refport][ex][tier4][omsbuffer]") {
    // The first case cannot see this path: a buffer created with the pool's own criteria
    // procedure takes the pool's (:1054-1055), a pool created with it has none (:244-245), and
    // :1348 then skips the whole search.
    static double e10 = 10, e20 = 20, e25 = 25, e30 = 30, e99 = 99;
    struct {
        std::vector<int> enq;
        std::vector<double> order;
        double elements = -1;
    } s;
    Script script;
    script.begin = [&s] {
        OmsT_Buffer_Create status = OmsC_Buffer_Create_Memory_Alloc_Failed;
        OmsT_Buffer_Pool_Handle pool = oms_buffer_pool_create(
            OmsC_Buffer_Infinite, OmsC_Buffer_Infinite, oms_buffer_pool_criteria_proc, t4_element_size, OPC_NIL,
            OPC_NIL, OPC_NIL, "t4 sorted pool", "element", "elements", "unit", "units", OPC_NIL, &status);
        OmsT_Buffer_Handle buf = oms_buffer_create(pool, OmsC_Buffer_Infinite, OmsC_Buffer_Infinite,
                                                   t4_sorted_criteria, OPC_NIL, "t4 sorted", OPC_NIL, &status, OPC_NIL);
        for (double* e : {&e30, &e10, &e20, &e99, &e25}) s.enq.push_back(oms_buffer_enqueue(buf, e, OPC_NIL, 0.0));
        s.elements = oms_buffer_num_elements_get(buf);
        while (oms_buffer_is_empty(buf) != OPC_TRUE) {
            void* out = oms_buffer_dequeue(buf, 0, 0.0);
            if (out == nullptr) break;
            s.order.push_back(*static_cast<double*>(out));
        }
        oms_buffer_destroy(buf);
        oms_buffer_pool_destroy(pool);
    };
    const ScriptRun run = run_script(script);
    INFO("run errors: " << joined(run.errors));
    CHECK(run.errors.empty());
    CHECK(s.enq == std::vector<int>{OmsC_Buffer_Enqueue_Success, OmsC_Buffer_Enqueue_Success,
                                    OmsC_Buffer_Enqueue_Success, OmsC_Buffer_Enqueue_Insert_Criteria_Ignore,
                                    OmsC_Buffer_Enqueue_Success});
    CHECK(s.elements == 4.0);
    // 30; 10 keeps going past 30 to the head; 20 keeps going past 30 and stops after 10; 99 is
    // ignored; 25 is compared with the tail, 30, and asks to go before it.
    CHECK(s.order == std::vector<double>{10.0, 20.0, 25.0, 30.0});
}

// ---- oms_rr ----------------------------------------------------------------------------------------

namespace {
struct RrSeen {
    int calls = 0;
    std::string line;
    std::string format;
    int n = -1;
    void* state = nullptr;
};
RrSeen g_rr;
int g_rr_state = 0;
void t4_rr_callback(Packet* inner, const char* line, void* state) {
    ++g_rr.calls;
    g_rr.line = line ? line : "";
    char fmt[128] = {};
    op_pk_format(inner, fmt);
    g_rr.format = fmt;
    int n = -1;
    op_pk_nfd_get(inner, "n", &n);
    g_rr.n = n;
    g_rr.state = state;
}
}  // namespace

TEST_CASE("oms_rr: a route-record update reaches the callback registered for the encapsulated format",
          "[refport][ex][tier4][omsrr]") {
    struct {
        int calls_flagged = -1, calls_unflagged = -1, calls_unregistered = -1;
    } s;
    Script script;
    script.setup = [](process::Network& net, process::ObjId, process::ObjId) {
        (void)net.formats().add(packet::FormatDef{"t4_rr_inner", {packet::FieldDef::uint_("n", 8)}});
        (void)net.formats().add(packet::FormatDef{"t4_rr_other", {packet::FieldDef::uint_("n", 8)}});
        (void)net.formats().add(packet::FormatDef{"t4_rr_outer", {packet::FieldDef::packet("data")}});
    };
    script.begin = [&s] {
        // The table is file scope (:105) and this is the only case that registers in it.
        oms_rr_callback_register("t4_rr_inner", t4_rr_callback, &g_rr_state);
        const auto wrapped = [](const char* inner_format, bool flag) {
            Packet* inner = op_pk_create_fmt(inner_format);
            op_pk_nfd_set(inner, "n", 7);
            if (flag) op_pk_encap_flag_set(inner, OMSC_RR_ENCAP_FLAG_INDEX);
            Packet* outer = op_pk_create_fmt("t4_rr_outer");
            op_pk_nfd_set_pkt(outer, "data", inner);
            return outer;
        };
        // :274-285 the flag is set on what the outer packet carries, and a callback is registered
        // for the carried packet's FORMAT (op_pk_encap_pk_access takes a format name, K62).
        Packet* flagged = wrapped("t4_rr_inner", true);
        oms_rr_info_update(flagged, "hop one");
        s.calls_flagged = g_rr.calls;
        op_pk_destroy(flagged);
        // :272 no flag anywhere in the packet: nothing is looked up.
        Packet* unflagged = wrapped("t4_rr_inner", false);
        oms_rr_info_update(unflagged, "hop two");
        s.calls_unflagged = g_rr.calls;
        op_pk_destroy(unflagged);
        // :296-309 flagged, but no callback is registered for what it carries.
        Packet* unregistered = wrapped("t4_rr_other", true);
        oms_rr_info_update(unregistered, "hop three");
        s.calls_unregistered = g_rr.calls;
        op_pk_destroy(unregistered);
    };
    g_rr = RrSeen{};
    const ScriptRun run = run_script(script);
    INFO("run errors: " << joined(run.errors));
    CHECK(run.errors.empty());
    CHECK(s.calls_flagged == 1);
    CHECK(g_rr.line == "hop one");
    CHECK(g_rr.format == "t4_rr_inner");
    CHECK(g_rr.n == 7);
    CHECK(g_rr.state == &g_rr_state);
    CHECK(s.calls_unflagged == 1);
    CHECK(s.calls_unregistered == 1);
}

// The reference probe ~/netlab-oracles/opnet/ema/src/NLENCmk.em.c, mode for mode (finding K62).
// Every expectation below is a line that probe printed on OPNET Modeler 14.5.A, 2026-12-22; the
// captures are beside it under refroot/encap-access-k62/. The one line this product cannot
// reproduce is asserted as what it does instead, and says so.
TEST_CASE("op_pk_encap_pk_access and _get: what the reference kernel answers, case by case", "[refport][tier4][encap_probe]") {
    struct Asked {
        int rc = 99;
        bool nil = true, expected = false, outer = false, same_twice = false;
        std::string format;
    };
    struct {
        Asked field_name, format_in_field, field_name_tracer, self, two_deep, same_format_inside, three_deep;
        Asked other_format, no_such_name, flagged_field_name, after_get;
        int get_rc = 99;
        bool get_is_original = true, data_still_set = false;
        std::string get_format;
        int get_n = -1;
        bool copy_same_pointer = true;
    } s;
    Script script;
    script.setup = [](process::Network& net, process::ObjId, process::ObjId) {
        (void)net.formats().add(packet::FormatDef{"t4_enc_tracer", {packet::FieldDef::uint_("n", 8)}});
        (void)net.formats().add(packet::FormatDef{"t4_enc_other", {packet::FieldDef::uint_("n", 8)}});
        (void)net.formats().add(packet::FormatDef{"t4_enc_dgram", {packet::FieldDef::packet("data")}});
    };
    script.begin = [&s] {
        const auto ask = [](Packet* outer, const char* name, const Packet* expect) {
            Asked a;
            Packet* p1 = OPC_NIL;
            a.rc = op_pk_encap_pk_access(outer, name, &p1);
            a.nil = p1 == OPC_NIL;
            a.expected = expect != OPC_NIL && p1 == expect;
            a.outer = p1 == outer;
            if (a.rc == OPC_COMPCODE_SUCCESS && p1 != OPC_NIL) {
                char fmt[128] = "";
                op_pk_format(p1, fmt);
                a.format = fmt;
                Packet* p2 = OPC_NIL;
                a.same_twice = op_pk_encap_pk_access(outer, name, &p2) == OPC_COMPCODE_SUCCESS && p1 == p2;
            }
            return a;
        };
        // What a packet holds in a field is found again through the outer packet, so `expect` is
        // asked for by format once and the handle compared from then on.
        {  // mode 1: a field's name, an unformatted packet in the field
            Packet* ip = op_pk_create_fmt("t4_enc_dgram");
            op_pk_nfd_set_pkt(ip, "data", op_pk_create(64));
            s.field_name = ask(ip, "data", OPC_NIL);
            op_pk_destroy(ip);
        }
        {  // modes 2, 7 and 8: the tracer in the data field
            Packet* ip = op_pk_create_fmt("t4_enc_dgram");
            Packet* tr = op_pk_create_fmt("t4_enc_tracer");
            op_pk_nfd_set(tr, "n", 41);
            op_pk_nfd_set_pkt(ip, "data", tr);
            Packet* held = OPC_NIL;
            (void)op_pk_encap_pk_access(ip, "t4_enc_tracer", &held);
            s.format_in_field = ask(ip, "t4_enc_tracer", held);
            s.field_name_tracer = ask(ip, "data", held);
            s.other_format = ask(ip, "t4_enc_other", OPC_NIL);
            s.no_such_name = ask(ip, "t4_enc_no_such_thing", OPC_NIL);
            op_pk_encap_flag_set(ip, 31);
            s.flagged_field_name = ask(ip, "data", held);
            // mode 6: the get form
            Packet* got = OPC_NIL;
            s.get_rc = op_pk_encap_pk_get(ip, "t4_enc_tracer", &got);
            s.get_is_original = got == held;
            s.data_still_set = op_pk_nfd_is_set(ip, "data") == OPC_TRUE;
            if (got != OPC_NIL) {
                char fmt[128] = "";
                op_pk_format(got, fmt);
                s.get_format = fmt;
                op_pk_nfd_get(got, "n", &s.get_n);
                op_pk_destroy(got);  // the caller's: destroying it leaves the original where it was
            }
            s.after_get = ask(ip, "t4_enc_tracer", held);
            // mode 5: a copy of the outer packet. The reference's copy holds its own inner packet
            // (same_pointer=0). Here the two share it -- the open part of K62, pinned as ours.
            Packet* cp = op_pk_copy(ip);
            Packet* in_copy = OPC_NIL;
            (void)op_pk_encap_pk_access(cp, "t4_enc_tracer", &in_copy);
            Packet* in_original = OPC_NIL;
            (void)op_pk_encap_pk_access(ip, "t4_enc_tracer", &in_original);
            s.copy_same_pointer = in_copy == in_original;
            op_pk_destroy(cp);
            op_pk_destroy(ip);
        }
        {  // mode 3: a packet that IS of the format
            Packet* tr = op_pk_create_fmt("t4_enc_tracer");
            s.self = ask(tr, "t4_enc_tracer", OPC_NIL);
            op_pk_destroy(tr);
        }
        {  // mode 4: through a numbered field of an unformatted packet, and a datagram in a datagram
            Packet* tr = op_pk_create_fmt("t4_enc_tracer");
            Packet* mid = op_pk_create(0);
            op_pk_fd_set_pkt(mid, 0, tr, 32);
            Packet* ip = op_pk_create_fmt("t4_enc_dgram");
            op_pk_nfd_set_pkt(ip, "data", mid);
            Packet* held = OPC_NIL;
            (void)op_pk_encap_pk_access(ip, "t4_enc_tracer", &held);
            s.two_deep = ask(ip, "t4_enc_tracer", held);
            Packet* ip2 = op_pk_create_fmt("t4_enc_dgram");
            op_pk_nfd_set_pkt(ip2, "data", ip);
            Packet* inner_dgram = OPC_NIL;
            (void)op_pk_encap_pk_access(ip2, "t4_enc_dgram", &inner_dgram);
            s.same_format_inside = ask(ip2, "t4_enc_dgram", inner_dgram);
            Packet* deep = OPC_NIL;
            (void)op_pk_encap_pk_access(ip2, "t4_enc_tracer", &deep);
            s.three_deep = ask(ip2, "t4_enc_tracer", deep);
            op_pk_destroy(ip2);
        }
    };
    const ScriptRun run = run_script(script);
    INFO("run errors: " << joined(run.errors));
    CHECK(run.errors.empty());
    const auto failed = [](const Asked& a) { return a.rc == OPC_COMPCODE_FAILURE && a.nil; };
    const auto found = [](const Asked& a, const char* format) {
        return a.rc == OPC_COMPCODE_SUCCESS && !a.nil && a.expected && !a.outer && a.same_twice && a.format == format;
    };
    // mode 1 line 4, mode 2 line 8, mode 8 line 9: `rc=0 (success is -1) nil=1`
    CHECK(failed(s.field_name));
    CHECK(failed(s.field_name_tracer));
    CHECK(failed(s.flagged_field_name));
    // mode 2 lines 4-6: `rc=-1 ... is_expected=1 is_outer=0`, `second call rc=-1 same_pointer=1`
    CHECK(found(s.format_in_field, "t4_enc_tracer"));
    // mode 3 line 4: a packet of the format does not answer for itself
    CHECK(failed(s.self));
    // mode 4 lines 4-14
    CHECK(found(s.two_deep, "t4_enc_tracer"));
    CHECK(found(s.same_format_inside, "t4_enc_dgram"));
    CHECK(found(s.three_deep, "t4_enc_tracer"));
    // mode 7 lines 4 and 6
    CHECK(failed(s.other_format));
    CHECK(failed(s.no_such_name));
    // mode 6 lines 4-9: `rc=-1 nil=0 is_tracer=0`, `data field is_set=1`, and the access form
    // still finds the original afterwards
    CHECK(s.get_rc == OPC_COMPCODE_SUCCESS);
    CHECK_FALSE(s.get_is_original);
    CHECK(s.get_format == "t4_enc_tracer");
    CHECK(s.get_n == 41);
    CHECK(s.data_still_set);
    CHECK(found(s.after_get, "t4_enc_tracer"));
    // mode 5 line 4 is `same_pointer=0` in the reference. OURS, and open: the copies share it.
    CHECK(s.copy_same_pointer);
}

// ---- oms_path_support ------------------------------------------------------------------------------

namespace {
OmsT_Path_Info g_path{};
int g_path_file_calls = 0;
int g_path_object_calls = 0;
std::string g_path_file_name;
char g_path_name[] = "t4 lsp";
int g_path_attrs = 0;
void t4_path_from_object(Objid, OmsT_Path_Table_Info*) { ++g_path_object_calls; }
void t4_path_from_file(const char* file, OmsT_Path_Table_Info* table) {
    ++g_path_file_calls;
    g_path_file_name = file ? file : "";
    g_path = OmsT_Path_Info{};
    g_path.object_id = OPC_OBJID_INVALID;
    g_path.name = g_path_name;
    g_path.path_attrs = &g_path_attrs;
    void* old = nullptr;
    prg_string_hash_table_item_insert(table->path_table, g_path_name, &g_path, &old);
    List* through = op_prg_list_create();
    op_prg_list_insert(through, &g_path, OPC_LISTPOS_TAIL);
    prg_string_hash_table_item_insert(table->node_table, "t4 net.t4 node", through, &old);
}
}  // namespace

TEST_CASE("oms_path_support: the LSP table is built by the caller's two parsers and read back by name",
          "[refport][ex][tier4][omspath]") {
    struct {
        bool table_nil_before = false, table_after = false, out_of_range_nil = false, vc_nil = false;
        int count_before = -1, count = -1, count_other_node = -1, count_other_type = -1;
        bool list_has_path = false, info = false, info_missing_nil = false, attrs = false;
        bool state_nil_before = false, state_after = false;
    } s;
    static int state_token = 0;
    Script script;
    script.begin = [&s] {
        // The handle array is file scope (:26) and this is the only case that builds it.
        s.table_nil_before = Oms_Path_Support_Path_Table_Get(OmsC_Path_Type_Mpls_Lsp) == OPC_NIL;
        s.count_before = Oms_Path_Support_Assoc_Count_Get("t4 net.t4 node", OmsC_Path_Type_Mpls_Lsp);
        // :45-67 the object parser is called once per path OBJECT in the network -- there are
        // none in this one -- and the file parser once, with the name it was given.
        Oms_Path_Support_Path_Table_Build(OmsC_Path_Type_Mpls_Lsp, "t4_paths.gdf", t4_path_from_object,
                                          t4_path_from_file);
        s.table_after = Oms_Path_Support_Path_Table_Get(OmsC_Path_Type_Mpls_Lsp) != OPC_NIL;
        s.out_of_range_nil = Oms_Path_Support_Path_Table_Get(static_cast<OmsT_Path_Type>(OMSC_MAX_PATH_TYPES)) == OPC_NIL;
        s.vc_nil = Oms_Path_Support_Path_Table_Get(OmsC_Path_Type_Atm_Vc) == OPC_NIL;
        s.count = Oms_Path_Support_Assoc_Count_Get("t4 net.t4 node", OmsC_Path_Type_Mpls_Lsp);
        s.count_other_node = Oms_Path_Support_Assoc_Count_Get("t4 net.elsewhere", OmsC_Path_Type_Mpls_Lsp);
        s.count_other_type = Oms_Path_Support_Assoc_Count_Get("t4 net.t4 node", OmsC_Path_Type_Atm_Vp);
        List* through = Oms_Path_Support_Assoc_List_Get("t4 net.t4 node", OmsC_Path_Type_Mpls_Lsp);
        s.list_has_path = through != OPC_NIL && op_prg_list_size(through) == 1 &&
                          op_prg_list_access(through, OPC_LISTPOS_HEAD) == &g_path;
        s.info = Oms_Path_Support_Path_Info_Get(OmsC_Path_Type_Mpls_Lsp, g_path_name) == &g_path;
        s.info_missing_nil = Oms_Path_Support_Path_Info_Get(OmsC_Path_Type_Mpls_Lsp, "t4 no such lsp") == OPC_NIL;
        s.attrs = Oms_Path_Support_Path_Attrs_Get(OmsC_Path_Type_Mpls_Lsp, g_path_name) == &g_path_attrs;
        s.state_nil_before = Oms_Path_Support_Path_State_Get(OmsC_Path_Type_Mpls_Lsp, g_path_name) == OPC_NIL;
        Oms_Path_Support_Path_State_Set(OmsC_Path_Type_Mpls_Lsp, g_path_name, &state_token);
        s.state_after = Oms_Path_Support_Path_State_Get(OmsC_Path_Type_Mpls_Lsp, g_path_name) == &state_token;
        // NOT called: Oms_Path_Support_Path_State_Set for a name that is not in the table. :310-313
        // writes through the nil pointer it has just tested (finding K64).
    };
    g_path_file_calls = 0;
    g_path_object_calls = 0;
    const ScriptRun run = run_script(script);
    INFO("run errors: " << joined(run.errors));
    CHECK(run.errors.empty());
    CHECK(s.table_nil_before);
    CHECK(s.count_before == 0);
    CHECK(g_path_file_calls == 1);
    CHECK(g_path_file_name == "t4_paths.gdf");
    CHECK(g_path_object_calls == 0);
    CHECK(s.table_after);
    CHECK(s.out_of_range_nil);
    CHECK(s.vc_nil);
    CHECK(s.count == 1);
    CHECK(s.count_other_node == 0);
    CHECK(s.count_other_type == 0);
    CHECK(s.list_has_path);
    CHECK(s.info);
    CHECK(s.info_missing_nil);
    CHECK(s.attrs);
    CHECK(s.state_nil_before);
    CHECK(s.state_after);
}

// ---- oms_dl ----------------------------------------------------------------------------------------
//
// utilities/oms/oms_dl.ex.c is one procedure, and all it does is load the shared library
// `dci_common_apis` and take six entry points out of it (:42-123). That library is not among the
// 555 sources -- it ships as a binary -- so there is nothing to load and this product REFUSES
// prg_dl_shobj_load by name rather than answer "failed", which the reference's own code would
// take for an installation fault and continue from with six nil function pointers. What is tested
// is that the refusal is what a caller gets, and that it names the procedure.

#include <sys/wait.h>
#include <unistd.h>

extern "C" {
#include "oms_dl.h"
}

TEST_CASE("oms_dl child: load the vendor library", "[.tier4_dl_child]") {
    (void)Oms_Dl_Dci_Redist_Default_Metric_Init();
    SUCCEED("returned");  // reaching this line is the failure the parent case looks for
}

TEST_CASE("oms_dl: loading the vendor's shared library is refused by name", "[refport][ex][tier4][omsdl]") {
    int fd[2];
    REQUIRE(::pipe(fd) == 0);
    const ::pid_t pid = ::fork();
    REQUIRE(pid >= 0);
    if (pid == 0) {
        ::close(fd[0]);
        ::dup2(fd[1], 1);
        ::dup2(fd[1], 2);
        char self[] = "/proc/self/exe";
        char tag[] = "[.tier4_dl_child]";
        char* const argv[] = {self, tag, nullptr};
        ::execv(self, argv);
        ::_exit(5);
    }
    ::close(fd[1]);
    std::string err;
    char buf[4096];
    for (;;) {
        const ::ssize_t n = ::read(fd[0], buf, sizeof buf);
        if (n <= 0) break;
        err.append(buf, static_cast<std::size_t>(n));
    }
    ::close(fd[0]);
    int status = 0;
    REQUIRE(::waitpid(pid, &status, 0) == pid);
    INFO("child status " << status << ", stderr: " << err);
    // The child did not run to the end: it was aborted (a signal, or the sanitizer's exit).
    CHECK_FALSE((WIFEXITED(status) && WEXITSTATUS(status) == 0));
    CHECK(err.find("prg_dl_shobj_load") != std::string::npos);
}

// Finding K108: the reference's nato_table_build_complete holds a table's lock and registers through
// nato_table_inet_address_register, which takes the same lock (ref/src/nato.ex.c:180, :470, :501).
// The holder is let in again, and the lock is free only after the last release.
TEST_CASE("prg_mt_spinlock lets its holder in again and is free after the last release", "[refport][prg]") {
    PrgT_Mt_Spinlock lock = 0;
    prg_mt_spinlock_acquire(&lock);
    prg_mt_spinlock_acquire(&lock);  // a non-re-entrant lock spins here for ever
    prg_mt_spinlock_release(&lock);
    CHECK(lock != 0);  // still held
    prg_mt_spinlock_release(&lock);
    CHECK(lock == 0);
    bool other = false;
    std::thread t([&] {
        prg_mt_spinlock_acquire(&lock);
        other = true;
        prg_mt_spinlock_release(&lock);
    });
    t.join();
    CHECK(other);
    CHECK(lock == 0);
}
