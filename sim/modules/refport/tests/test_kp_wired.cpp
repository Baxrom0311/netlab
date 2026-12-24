// The procedures finding K52 found refused in the shim while the KP layer had a body for each,
// driven through the C boundary the reference's sources call them across.
//
// PROVENANCE: ours. Nothing here is copied from the reference. What each case asserts is cited to
// the kernel header or the reference source that says it must hold; where a reference procedure
// that is already ported calls the KP, the case goes through that procedure
// (oms_dist_load_from_file for op_prg_gdf_read).
//
// What is NOT driven through a reference caller, and why: the ported callers of the other names
// sit behind something this product does not have -- oms_bgutil.ex.c's estimator and its
// op_sim_at_end behind a link object, tr_mac_op_v2.pr.c:443's op_intrpt_port_register behind the
// LLC interface model it creates first. Those are driven directly, from inside a process, which is
// where the reference calls them from.

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <array>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#include <unistd.h>

#include "netlab/process/models.hpp"
#include "netlab/process/module.hpp"
#include "netlab/refport/ref_process.hpp"

extern "C" {
#include "opnet.h"

#include "oms_dist_support.h"
}

using namespace netlab;           // NOLINT(google-build-using-namespace)
using namespace netlab::process;  // NOLINT(google-build-using-namespace)

// The kernel's own numbers, as literals: kernel_include/p_irpt_const.h:22-45, p_sr_const.h:25-27,
// p_prg_const.h:52-55, p_prg_type.h:46-53, prg_log.h:84-94. Finding K57 is that every one of
// these differed. They are literals here on purpose -- asserting OPC_INTRPT_STRM == OPC_INTRPT_STRM
// would hold whatever the header said.
static_assert(OPC_INTRPT_RECOVER == 0 && OPC_INTRPT_FAIL == 1 && OPC_INTRPT_PROCEDURE == 2);
static_assert(OPC_INTRPT_SELF == 3 && OPC_INTRPT_STRM == 4 && OPC_INTRPT_REGULAR == 5);
static_assert(OPC_INTRPT_STAT == 6 && OPC_INTRPT_REMOTE == 7 && OPC_INTRPT_BEGSIM == 8);
static_assert(OPC_INTRPT_ENDSIM == 9 && OPC_INTRPT_ACCESS == 11 && OPC_INTRPT_MCAST == 12);
static_assert(OPC_INTRPT_PROCESS == 13 && OPC_INTRPT_INVALID == -2147483647);
static_assert(OPC_INTRPT_LOCAL_ONLY == 1 && OPC_INTRPT_NETWORK_WIDE == 2);
static_assert(OPC_SAR_BUF_TYPE_SEGMENT == 0 && OPC_SAR_BUF_TYPE_RESEGMENT == 1 && OPC_SAR_BUF_TYPE_REASSEMBLY == 2);
static_assert(OPC_LOG_ENTRY_OPTION_NO_SEVERITY == 1 && OPC_LOG_ENTRY_OPTION_NO_TIME == 2);
static_assert(OPC_LOG_ENTRY_OPTION_NO_EVENT == 4 && OPC_LOG_ENTRY_OPTION_NO_NODE == 8);
static_assert(OpC_Log_Category_Lowlevel == 2 && OpC_Log_Category_Results == 3);
static_assert(PrgC_Log_Severity_Debug == 0 && PrgC_Log_Severity_Warning == 3 && PrgC_Log_Severity_Error == 4);

namespace {

// Everything the processes observe during a run. Handlers record and never assert: a Catch macro
// inside a handler would run on a kernel thread.
struct Seen {
    // interrupts, as the C numbers op_intrpt_type() answered
    std::vector<int> root_types;
    std::vector<int> child_types;
    std::vector<int> child_strms;
    // events
    void*  ev_state = nullptr;
    void*  ev_state_expected = nullptr;
    int    ev_src = -1;
    int    self_id = -2;
    int    ev_ici_value = -1;
    bool   ev_ici_is_the_block = false;
    // findings K74 and K75
    int    k75_written_after_install = -1;
    bool   k74_pointer_round_trip = false;
    int    k74_small = -1;
    bool   k74_small_guard_intact = false;
    int    ev_type_of_self = -1;
    void*  ev_state_after = &ev_state;   // any non-NIL value: must be overwritten with NIL
    // packets
    int    flag_inner = -1, flag_outer_named = -1, flag_outer_other = -1, flag_outer_numbered = -1;
    int    flag_plain = -1;
    // the run
    int    at_end_begsim = -1, at_end_in_end_call = -1, anim = -1;
    double base_time = 0.0;
    // lists
    std::vector<int> mapped;
    void*  map_state_seen = nullptr;
    int    map_size_after = -1;
    // logs, memory, locks, debugger
    int    log_t = -1, log_opt = -1, log_sev = -1, log_bad = -1;
    int    lock = -1, unlock = -1;
    int    odb = -1;
    int    odb_ran_with = -1;
    bool   mem_ok = false;
    // files
    std::vector<double> scripted;
    bool   gdf_missing_is_nil = false;
    int    gdf_lines = -1;
    std::string gdf_first;
    // state variables
    bool   svar_known = false, svar_unknown_is_nil = false, obj_svar_known = false;
    bool   svar_is_the_handle = false;
    // the estimator
    double qw_ret = -1.0, qw_residual = -1.0, qw_prev_end = -1.0, qw_start = -1.0;
    int    qw_status_created = -1, qw_status_after = -1;
    double qw_bad = 0.0;
    double qw_residual_no_service = -1.0;
    // segmentation
    long long sar_size0 = -1, sar_size1 = -1, sar_size2 = -1, sar_size3 = -1, sar_size4 = -1, sar_after_destroy = -1;
    long long seg_access_bits = -1, seg_remove_bits = -1;
    int    sar_flush_rc = -1;
    int    rsm_count_before = -1, rsm_count_after = -1;
    bool   sar_is_segment = false;
    // the bit ranges of three segments: {label, start bit, count, packet size} each
    std::vector<std::vector<std::array<long long, 4>>> sar_ranges;
    int    sar_ranges_list_left = -1;
    // the kernel's numbers across the C boundary (finding K57)
    int    type_self = -1, type_node = -1, type_top = -1, type_queue = -1, type_invalid = -1;
    std::string top_name;
    int    fixed_subnets = -1, top_child_nodes = -1;
    Objid  by_name = OPC_OBJID_INVALID;
    int    list_head = -1, list_tail = -1, list_first = -1;
    long long fd_size_set = -1, fd_size_missing = -1;
    int    q_head = -1, q_tail = -1;
    double q_pksize = -1.0, q_bitsize = -1.0, subq_pksize = -1.0, subq_free = -1.0, q_not_a_stat = 0.0;
};
Seen g;

std::string g_gdf_path;

int map_proc(void* state, void* element) {
    auto* list = static_cast<List*>(state);
    g.map_state_seen = state;
    g.mapped.push_back(*static_cast<int*>(element));
    // Removing the element it is handed is what the one reference call site's procedure does
    // (ip/ip_cmn_rte_table.ex.c:4447-4448).
    (void)op_prg_list_remove(list, OPC_LISTPOS_HEAD);
    return 0;
}
int odb_proc(const char* arguments, void* state) {
    g.odb_ran_with = (std::strcmp(arguments, "show") == 0 && state == &g) ? 1 : 0;
    return 7;
}
::Evhandle g_probe;
void end_call(void* /*state*/, int /*code*/) {
    g.at_end_in_end_call = op_sim_at_end();
    // The probe event executed at t = 2: its handle names no event any more.
    g.ev_state_after = op_ev_state(g_probe);
}

double qw_work(void* /*state*/, double /*start_service_time*/) { return 1.0; }
double qw_ia(void* /*state*/, double /*rate*/, double /*last*/) { return 1.0; }
double qw_long(void* /*state*/, double /*start*/, double /*end*/, double /*work*/) { return 0.0; }

// The child a port and an interrupt type are registered for. It records what it is entered with.
class Child final : public Process {
public:
    static const FsmDef& table() {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "test_wired_child";
            d.initial = "wait";
            // The enter executive runs once per invocation: on the first, entering the initial
            // state, and on each later one after the self-transition.
            d.states = {{"wait", false, "seen", "", "records each interrupt"}};
            d.transitions = {{"wait", "wait", "", "", "tr_0"}};
            return d;
        }();
        return def;
    }
    const FsmDef& fsm() const override { return table(); }
    void bind(Binder& b) override { b.exec("seen", &Child::seen); }

private:
    void seen() {
        const int type = op_intrpt_type();
        g.child_types.push_back(type);
        if (type == OPC_INTRPT_STRM) {
            g.child_strms.push_back(op_intrpt_strm());
            if (Packet* p = op_pk_get(op_intrpt_strm())) op_pk_destroy(p);
        }
    }
};

// A queue module's process: fills its subqueue from both ends and reads the statistics back
// under the kernel's numbers.
class QueueProbe final : public Process {
public:
    static const FsmDef& table() {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "test_wired_queue";
            d.initial = "wait";
            d.states = {{"wait", false, "probe", "", ""}};
            d.transitions = {{"wait", "wait", "", "", "tr_0"}};
            d.intrpts.begsim = true;
            return d;
        }();
        return def;
    }
    const FsmDef& fsm() const override { return table(); }
    void bind(Binder& b) override { b.exec("probe", &QueueProbe::probe); }

private:
    void probe() {
        if (op_intrpt_type() != OPC_INTRPT_BEGSIM) return;
        g.type_queue = op_id_to_type(op_id_self());
        // 100 bits in at the tail, then 200 at the HEAD: the head is the 200.
        (void)op_subq_pk_insert(0, op_pk_create(100), OPC_QPOS_TAIL);
        (void)op_subq_pk_insert(0, op_pk_create(200), OPC_QPOS_HEAD);
        if (Packet* h = op_subq_pk_access(0, OPC_QPOS_HEAD)) g.q_head = static_cast<int>(op_pk_total_size_get(h));
        if (Packet* t = op_subq_pk_access(0, OPC_QPOS_TAIL)) g.q_tail = static_cast<int>(op_pk_total_size_get(t));
        g.subq_pksize = op_subq_stat(0, OPC_QSTAT_PKSIZE);
        g.subq_free = op_subq_stat(0, OPC_QSTAT_FREE_PKSIZE);
        g.q_pksize = op_q_stat(OPC_QSTAT_PKSIZE);
        g.q_bitsize = op_q_stat(OPC_QSTAT_BITSIZE);
        g.q_not_a_stat = op_q_stat(99);
    }
};

constexpr int kProbeCode = 11;
Objid g_driver_module = OPC_OBJID_INVALID;
Objid g_queue_module = OPC_OBJID_INVALID;

class Driver final : public Process {
public:
    static const FsmDef& table() {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "test_wired_driver";
            d.initial = "init";
            d.states = {{"init", false, "init", "", "every call, once"}, {"wait", false, "seen", "", "later interrupts"}};
            d.transitions = {{"init", "wait", "", "", "tr_0"}, {"wait", "wait", "", "", "tr_1"}};
            d.intrpts.begsim = true;
            return d;
        }();
        return def;
    }
    const FsmDef& fsm() const override { return table(); }
    void bind(Binder& b) override {
        b.exec("init", &Driver::init_enter);
        b.exec("seen", &Driver::seen);
    }

private:
    int      state_block_ = 42;

    void seen() {
        const int type = op_intrpt_type();
        g.root_types.push_back(type);
    }

    Prohandle child_{};

    void init_enter() {
        g.self_id = op_id_self();
        g.at_end_begsim = op_sim_at_end();
        g.anim = op_sim_anim();
        g.base_time = op_sim_base_time_get();
        (void)op_intrpt_schedule_call(OPC_INTRPT_SCHED_CALL_ENDSIM, 0, end_call, OPC_NIL);

        // -- a child, and stream 0 routed to it (tr_mac_op_v2.pr.c:441-448 is this call) --------
        child_ = op_pro_create("test_wired_child", OPC_NIL);
        op_intrpt_port_register(OPC_PORT_TYPE_STRM, 0, child_);
        // ... and every remote interrupt: dhcp/dhcp_mgr.pr.c registers OPC_INTRPT_REMOTE for a child
        // this way, and the reference registers FAIL, RECOVER and STRM in its other five sites.
        op_intrpt_type_register(OPC_INTRPT_REMOTE, child_);

        // -- what a pending event carries -------------------------------------------------------
        Ici* ici = op_ici_create("test_wired_ici");
        (void)op_ici_attr_set_int32(ici, "n", 77);
        (void)op_ici_install(ici);
        (void)op_ev_state_install(&state_block_, OPC_NIL);
        g_probe = op_intrpt_schedule_self(op_sim_time() + 2.0, kProbeCode);
        (void)op_ev_state_install(OPC_NIL, OPC_NIL);
        (void)op_ici_install(OPC_NIL);
        g.ev_state_expected = &state_block_;
        g.ev_state = op_ev_state(g_probe);
        g.ev_src = op_ev_src_id(g_probe);
        g.ev_type_of_self = op_ev_type(g_probe);
        if (Ici* carried = op_ev_ici(g_probe)) {
            OpT_Int32 n = -1;
            (void)op_ici_attr_get_int32(carried, "n", &n);
            g.ev_ici_value = n;
            g.ev_ici_is_the_block = (carried == ici);
        }
        op_ici_destroy(ici);

        // -- finding K75: an installed ICI is the model's own object ------------------------------
        // tr_mac_interface.pr.c:271-272 installs its ICI once, in its init state, and :430 and
        // :437 write the destination and the priority into it before every send. What the event
        // carries is what the object holds when the event is scheduled.
        Ici* live = op_ici_create("test_wired_ici");
        (void)op_ici_attr_set_int32(live, "n", 1);
        (void)op_ici_install(live);
        (void)op_ici_attr_set_int32(live, "n", 2);  // no second install
        ::Evhandle late = op_intrpt_schedule_self(op_sim_time() + 50.0, kProbeCode);
        if (Ici* carried = op_ev_ici(late)) {
            OpT_Int32 n = -1;
            (void)op_ici_attr_get_int32(carried, "n", &n);
            g.k75_written_after_install = n;
        }
        (void)op_ev_cancel(late);
        (void)op_ici_install(OPC_NIL);
        op_ici_destroy(live);

        // -- finding K74: the untyped pair moves eight bytes for a 64-bit attribute ----------------
        // ip_encap_v4.pr.c:485 and :494 pass a structure pointer through them.
        Ici* wide = op_ici_create("test_wired_wide");
        void* handed = &state_block_;
        (void)op_ici_attr_set(wide, "handle", handed);
        void* back = reinterpret_cast<void*>(static_cast<std::uintptr_t>(0x5a5a5a5a5a5a5a5aull));
        (void)op_ici_attr_get(wide, "handle", &back);
        g.k74_pointer_round_trip = (back == handed);
        struct {
            int value;
            int guard;
        } four{-1, 0x1234567};
        (void)op_ici_attr_set(wide, "small", 41);
        (void)op_ici_attr_get(wide, "small", &four.value);
        g.k74_small = four.value;
        g.k74_small_guard_intact = (four.guard == 0x1234567);
        op_ici_destroy(wide);

        // -- encapsulation flags ----------------------------------------------------------------
        Packet* inner = op_pk_create_fmt("test_wired_inner");
        g.flag_plain = op_pk_encap_flag_is_set(inner, 31);
        op_pk_encap_flag_set(inner, 31);
        g.flag_inner = op_pk_encap_flag_is_set(inner, 31);
        Packet* outer = op_pk_create_fmt("test_wired_outer");
        (void)op_pk_nfd_set_pkt(outer, "data", inner);
        g.flag_outer_named = op_pk_encap_flag_is_set(outer, 31);
        g.flag_outer_other = op_pk_encap_flag_is_set(outer, 25);
        Packet* inner2 = op_pk_create_fmt("test_wired_inner");
        op_pk_encap_flag_set(inner2, 25);
        Packet* carrier = op_pk_create(0);
        (void)op_pk_fd_set_pkt(carrier, 3, inner2, 0);
        g.flag_outer_numbered = op_pk_encap_flag_is_set(carrier, 25);
        op_pk_destroy(outer);
        op_pk_destroy(carrier);

        // -- op_prg_list_map: state first, every element, removal allowed -----------------------
        static int values[3] = {10, 20, 30};
        List* list = op_prg_list_create();
        for (int& v : values) (void)op_prg_list_insert(list, &v, OPC_LISTPOS_TAIL);
        op_prg_list_map(list, map_proc, list);
        g.map_size_after = op_prg_list_size(list);
        op_prg_mem_free(list);

        // -- the kernel's numbers across the C boundary (finding K57) ----------------------------
        g.type_self = op_id_to_type(op_id_self());
        g.type_node = op_id_to_type(op_topo_parent(op_id_self()));
        g.type_top = op_id_to_type(op_topo_parent(op_topo_parent(op_id_self())));
        {
            const Objid top = op_topo_parent(op_topo_parent(op_id_self()));
            char name[64] = "";
            (void)op_ima_obj_attr_get(top, "name", name);
            g.top_name = name;
            g.fixed_subnets = op_topo_object_count(OPC_OBJTYPE_SUBNET_FIX);
            g.top_child_nodes = op_topo_child_count(top, OPC_OBJMTYPE_NODE);
        }
        g.type_invalid = op_id_to_type(OPC_OBJID_INVALID);
        g.by_name = op_id_from_name(op_topo_parent(op_id_self()), OPC_OBJTYPE_QUEUE, "queue");
        static int ends[2] = {1, 2};
        List* order = op_prg_list_create();
        (void)op_prg_list_insert(order, &ends[0], OPC_LISTPOS_TAIL);
        (void)op_prg_list_insert(order, &ends[1], OPC_LISTPOS_HEAD);
        g.list_head = *static_cast<int*>(op_prg_list_access(order, OPC_LISTPOS_HEAD));
        g.list_tail = *static_cast<int*>(op_prg_list_access(order, OPC_LISTPOS_TAIL));
        g.list_first = *static_cast<int*>(op_prg_list_access(order, 0));
        (void)op_prg_list_remove(order, OPC_LISTPOS_HEAD);
        (void)op_prg_list_remove(order, OPC_LISTPOS_HEAD);
        op_prg_mem_free(order);
        Packet* sized = op_pk_create_fmt("test_wired_inner");
        (void)op_pk_nfd_set(sized, "n", 5);
        g.fd_size_set = op_pk_nfd_size(sized, "n");
        g.fd_size_missing = op_pk_nfd_size(sized, "no such field");
        op_pk_destroy(sized);

        // -- log entries -------------------------------------------------------------------------
        Log_Handle h = op_prg_log_handle_create(OpC_Log_Category_Protocol, "wired", "probe", 10);
        g.log_sev = op_prg_log_handle_severity_set(&h, PrgC_Log_Severity_Warning);
        g.log_t = op_prg_log_entry_write_t(h, op_sim_time() + 3.0, "stamped %d later", 3);
        g.log_opt = op_prg_log_entry_write_options(h, OPC_LOG_ENTRY_OPTION_NO_NODE, "bare %s", "line");
        Log_Handle bad{0};
        g.log_bad = op_prg_log_entry_write_t(bad, 0.0, "never");

        // -- memory, the lock, a debugger command -----------------------------------------------
        Pmohandle pmo = op_prg_pmo_define("wired pooled", 24, 4);
        Cmohandle cmo = op_prg_cmo_define("wired categorised");
        void* a = op_prg_pmo_alloc(pmo);
        void* b = op_prg_cmo_alloc(cmo, 40);
        g.mem_ok = (a != OPC_NIL && b != OPC_NIL);
        std::memset(b, 0x5a, 40);
        op_prg_pmo_dealloc(a);
        op_prg_cmo_dealloc(b);
        g.lock = op_prg_mt_global_lock();
        g.unlock = op_prg_mt_global_unlock();
        g.odb = op_prg_odb_command_register("wired_status", "wired_status [show]", "wired commands", "status",
                                            "prints the status", odb_proc, &g, OPC_NIL);

        // -- a generic data file, through the reference's own reader ----------------------------
        OmsT_Dist_Handle dist = oms_dist_load_from_file("wired scripted", g_gdf_path.c_str());
        int index = 0;
        for (int i = 0; i < 4; ++i) g.scripted.push_back(oms_dist_scripted_file_outcome(dist, &index));
        // The reference keeps a file distribution for the whole run: nothing in
        // oms_dist_support.ex.c releases one (oms_dist_destroy is for the counted, built-in kind)
        // and the handle's layout is private to that file. tests/test_ip_encap_v4.cpp names the
        // procedure in this binary's leak suppressions for that reason.
        g.gdf_missing_is_nil = (op_prg_gdf_read("/nonexistent/wired.gdf") == OPC_NIL);
        if (List* lines = op_prg_gdf_read(g_gdf_path.c_str())) {
            g.gdf_lines = op_prg_list_size(lines);
            g.gdf_first = static_cast<const char*>(op_prg_list_access(lines, OPC_LISTPOS_HEAD));
            op_prg_list_free(lines);
            op_prg_mem_free(lines);
        }

        // -- a state variable of another process, by name ---------------------------------------
        // The reference's sink keeps three statistic handles (sink.pr.c:375-387).
        Prohandle sink = op_pro_create("sink", OPC_NIL);
        void* sv = op_pro_svar_get(sink, "pkts_rcvd_stathandle");
        g.svar_known = (sv != OPC_NIL);
        g.svar_unknown_is_nil = (op_pro_svar_get(sink, "no_such_variable") == OPC_NIL);
        g.svar_is_the_handle = (sv != OPC_NIL && sv != op_pro_svar_get(sink, "bits_rcvd_stathandle"));
        g.obj_svar_known = (op_ima_obj_svar_get(sink_module_, "bits_rcvd_stathandle") != OPC_NIL);
        (void)op_pro_destroy(sink);

        // -- the waiting-time estimator's zero-rate arm (oms_bgutil.ex.c:9432-9458) --------------
        Qwhandle q = op_dist_qwait_gg1_handle_create(0.0, qw_work, qw_ia, qw_long, 5.0, 50, 10);
        g.qw_status_created = q.status;
        g.qw_ret = op_dist_qwait_est(2.0, 0.0, OPC_NIL, 1.0, &q);
        g.qw_residual = q.residual_work_in_q;
        g.qw_prev_end = q.prev_est_end_time;
        g.qw_start = q.est_start_time;
        g.qw_status_after = q.status;
        // The same call with no outgoing traffic leaves the queue unserviced (:9437-9442).
        Qwhandle q2 = op_dist_qwait_gg1_handle_create(0.0, qw_work, qw_ia, qw_long, 5.0, 50, 10);
        (void)op_dist_qwait_estimate(2.0, 0.0, OPC_NIL, 1.0, OPC_FALSE, 0.0, &q2);
        g.qw_residual_no_service = q2.residual_work_in_q;
        Qwhandle never{};
        never.status = SIMC_DIST_QWAIT_HANDLE_INVALID;
        g.qw_bad = op_dist_qwait_est(2.0, 0.0, OPC_NIL, 1.0, &never);

        // -- segmentation -------------------------------------------------------------------------
        ::Sbhandle seg = op_sar_buf_create(OPC_SAR_BUF_TYPE_SEGMENT, OPC_SAR_BUF_OPT_DEFAULT);
        g.sar_size0 = op_sar_buf_size(seg);
        op_sar_segbuf_pk_insert(seg, op_pk_create(1000), 0);
        g.sar_size1 = op_sar_buf_size(seg);
        if (Packet* peek = op_sar_srcbuf_seg_access(seg, 400)) {
            g.seg_access_bits = op_pk_total_size_get(peek);
            g.sar_is_segment = op_sar_pk_is_segment(peek) != OPC_FALSE;
            op_pk_destroy(peek);
        }
        g.sar_size2 = op_sar_buf_size(seg);
        Packet* piece = op_sar_srcbuf_seg_remove(seg, 400);
        if (piece != OPC_NIL) g.seg_remove_bits = op_pk_total_size_get(piece);
        g.sar_size3 = op_sar_buf_size(seg);
        g.sar_flush_rc = op_sar_srcbuf_bits_flush(seg, 0, 600);
        g.sar_size4 = op_sar_buf_size(seg);
        // A reassembly buffer holding one segment of an incomplete packet, emptied by a flush.
        ::Sbhandle rsm = op_sar_buf_create(OPC_SAR_BUF_TYPE_REASSEMBLY, OPC_SAR_BUF_OPT_DEFAULT);
        op_sar_buf_options_set(rsm, OPC_SAR_BUF_OPT_FLUSH_TIMED, 600.0);
        if (piece != OPC_NIL) (void)op_sar_rsmbuf_seg_insert(rsm, piece);
        g.rsm_count_before = static_cast<int>(op_sar_buf_size(rsm));
        op_sar_rsmbuf_pk_flush(rsm, 0.0);
        g.rsm_count_after = static_cast<int>(op_sar_buf_size(rsm));
        op_sar_buf_destroy(seg);
        g.sar_after_destroy = op_sar_buf_size(seg);

        // -- the bit ranges of a segment ------------------------------------------------------------
        // A 1000-bit packet inserted under label 7 and a 600-bit one under label 0, taken off in
        // 400-bit segments, each read as wimax_mac reads one (its C form :1236-1248): take the
        // list, remove every element from the head, print it, free the list.
        ::Sbhandle two = op_sar_buf_create(OPC_SAR_BUF_TYPE_SEGMENT, OPC_SAR_BUF_OPT_DEFAULT);
        op_sar_segbuf_pk_insert(two, op_pk_create(1000), 7);
        op_sar_segbuf_pk_insert(two, op_pk_create(600), 0);
        while (op_sar_buf_size(two) > 0) {
            Packet* s = op_sar_srcbuf_seg_remove(two, 400);
            if (s == OPC_NIL) break;
            List* ranges = op_sar_seg_bitrange_list_get(s);
            std::vector<std::array<long long, 4>> seen;
            while (op_prg_list_size(ranges) > 0) {
                auto* range = static_cast<Sar_Bitrange*>(op_prg_list_remove(ranges, OPC_LISTPOS_HEAD));
                OpT_Int64 label = -1, start = -1, count = -1, size = -1;
                (void)op_sar_bitrange_info_get(range, OPC_SAR_BITRANGE_PROPERTY_LABEL_INT64, &label);
                (void)op_sar_bitrange_info_get(range, OPC_SAR_BITRANGE_PROPERTY_STARTBIT_INT64, &start);
                (void)op_sar_bitrange_info_get(range, OPC_SAR_BITRANGE_PROPERTY_COUNT_INT64, &count);
                (void)op_sar_bitrange_info_get(range, OPC_SAR_BITRANGE_PROPERTY_PKSIZE_INT64, &size);
                seen.push_back({label, start, count, size});
                op_sar_bitrange_print(range);
                op_sar_bitrange_destroy(range);
            }
            g.sar_ranges_list_left = op_prg_list_size(ranges);
            op_prg_mem_free(ranges);
            g.sar_ranges.push_back(seen);
            op_pk_destroy(s);
        }
        op_sar_buf_destroy(two);
    }

public:
    static inline Objid sink_module_ = OPC_OBJID_INVALID;
};

// Sends one packet down output stream 0 at t = 1.
class Sender final : public Process {
public:
    static const FsmDef& table() {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "test_wired_sender";
            d.initial = "init";
            d.states = {{"init", false, "init", "", ""}, {"send", false, "send", "", ""}};
            d.transitions = {{"init", "send", "", "", "tr_0"}, {"send", "send", "", "", "tr_1"}};
            d.intrpts.begsim = true;
            return d;
        }();
        return def;
    }
    const FsmDef& fsm() const override { return table(); }
    void bind(Binder& b) override {
        b.exec("init", &Sender::init_enter);
        b.exec("send", &Sender::send_enter);
    }

private:
    void init_enter() { (void)op_intrpt_schedule_self(op_sim_time() + 1.0, 0); }
    void send_enter() {
        if (op_intrpt_type() != OPC_INTRPT_SELF) return;
        (void)op_pk_send(op_pk_create(64), 0);
        (void)op_intrpt_schedule_remote(op_sim_time() + 2.0, 5, g_driver_module);
    }
};

struct Ran {
    Seen seen;
    std::vector<std::string> logs;
    int odb_result = -1;
    bool odb_listed = false;
    std::uint64_t driver_invocations = 0;
};

Ran run_once() {
    g = Seen{};
    // One directory per process: TMPDIR is shared by every tree and run on the machine, and a
    // second netlab_refport_tests truncating this file between the write and the read below left
    // oms_dist_scripted_file_outcome an empty table to index (an ASan heap-buffer-overflow at
    // oms_dist_support.ex.c:678, seen 2026-12-23 while another tree ran the same binary).
    const auto dir = std::filesystem::temp_directory_path() / ("netlab-wired-" + std::to_string(::getpid()));
    std::filesystem::create_directories(dir);
    g_gdf_path = (dir / "scripted.gdf").string();
    {
        // A comment, a blank line and three values: one string per record line is what
        // oms_dist_load_from_file reads back (oms_dist_support.ex.c:462-479).
        std::ofstream out(g_gdf_path);
        out << "# outcomes\n1.5\n\n2.5\n4\n";
    }
    Network net({.seed = 3});
    REQUIRE(refport::register_ref_models(net.models()));
    REQUIRE(net.models().add("test_wired_driver", [] { return std::unique_ptr<Process>(std::make_unique<Driver>()); }));
    REQUIRE(net.models().add("test_wired_child", [] { return std::unique_ptr<Process>(std::make_unique<Child>()); }));
    REQUIRE(net.models().add("test_wired_sender", [] { return std::unique_ptr<Process>(std::make_unique<Sender>()); }));
    REQUIRE(net.models().add("test_wired_queue", [] { return std::unique_ptr<Process>(std::make_unique<QueueProbe>()); }));
    REQUIRE(net.formats().add(packet::FormatDef{"test_wired_inner", {packet::FieldDef::uint_("n", 8)}}));
    REQUIRE(net.formats().add(packet::FormatDef{"test_wired_outer", {packet::FieldDef::packet("data")}}));
    REQUIRE(net.formats().add(packet::FormatDef{"test_wired_ici", {packet::FieldDef::int_("n", 32)}}));
    REQUIRE(net.formats().add(packet::FormatDef{
        "test_wired_wide", {packet::FieldDef::int_("handle", 64, 0), packet::FieldDef::int_("small", 32, 0)}}));
    const ObjId node = *net.add_node("n");
    ModuleAttrs s;
    s.process_model = "sink";
    const ObjId sink = *net.add_module(node, "sink", ModuleKind::Processor, s);
    Driver::sink_module_ = static_cast<Objid>(sink);
    ModuleAttrs a;
    a.process_model = "test_wired_sender";
    const ObjId sender = *net.add_module(node, "sender", ModuleKind::Processor, a);
    a.process_model = "test_wired_driver";
    const ObjId driver = *net.add_module(node, "driver", ModuleKind::Processor, a);
    g_driver_module = static_cast<Objid>(driver);
    ModuleAttrs q;
    q.process_model = "test_wired_queue";
    q.subqueues = 1;
    const ObjId queue = *net.add_module(node, "queue", ModuleKind::Queue, q);
    g_queue_module = static_cast<Objid>(queue);
    REQUIRE(net.add_stream(sender, driver, StreamAttrs{}));
    REQUIRE(net.run_until(SimTime::from_seconds(10.0)));
    Ran r;
    r.seen = g;
    r.logs = net.logs();
    auto odb = net.run_odb_command("wired_status", "show");
    r.odb_result = odb ? *odb : -1;
    for (const auto& c : net.odb_commands()) r.odb_listed = r.odb_listed || c == "wired_status";
    r.seen.odb_ran_with = g.odb_ran_with;
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);  // the run read it at its start; it is this process's own
    return r;
}

bool any_line(const std::vector<std::string>& lines, std::string_view want, std::string_view not_want = {}) {
    for (const auto& l : lines)
        if (l.find(want) != std::string::npos && (not_want.empty() || l.find(not_want) == std::string::npos))
            return true;
    return false;
}

}  // namespace

TEST_CASE("a registered port and a registered interrupt type reach the child, not the root", "[refport][wired]") {
    const Ran r = run_once();
    // irpt_prim_prototypes.h:86-87: the port's interrupts go to the process registered for it.
    // The packet the sender put on stream 0 at t = 1 entered the child with OPC_INTRPT_STRM,
    // which is 4 in the kernel's numbering and was 3 in ours.
    REQUIRE(r.seen.child_strms == std::vector<int>{0});
    // :116-117: the remote interrupt the sender scheduled for t = 3 is the child's too, because
    // OPC_INTRPT_REMOTE (7; it was 5 here) is registered for it.
    CHECK(r.seen.child_types == std::vector<int>{4, 7});
    // The root saw the self interrupt it scheduled for itself at t = 2 (OPC_INTRPT_SELF, 3) and
    // neither of the other two.
    CHECK(r.seen.root_types == std::vector<int>{3});
}

TEST_CASE("a pending event answers for its state, its source and its ICI", "[refport][wired]") {
    const Ran r = run_once();
    // ev_prim_prototypes.h:69 -- the state installed when the event was scheduled.
    CHECK(r.seen.ev_state == r.seen.ev_state_expected);
    CHECK(r.seen.ev_state != nullptr);
    // :81 -- the object that scheduled it.
    CHECK(r.seen.ev_src == r.seen.self_id);
    // :54 -- the ICI installed then, with what was in it: the very block the scheduler created,
    // as in the reference. Until finding K58 was closed this line pinned the opposite, "it is
    // the event's own copy here".
    CHECK(r.seen.ev_ici_value == 77);
    CHECK(r.seen.ev_ici_is_the_block);
    CHECK(r.seen.ev_type_of_self == 3);
    // Once it has executed the handle names nothing, and the answer is OPC_NIL.
    CHECK(r.seen.ev_state_after == nullptr);
}

TEST_CASE("K75 what an installed ICI carries is what it holds when the event is scheduled", "[refport][wired][k75]") {
    const Ran r = run_once();
    // 1 was written before the install and 2 after it, with no second install. Until K75 the
    // event carried 1: the copy taken at the install.
    CHECK(r.seen.k75_written_after_install == 2);
}

TEST_CASE("K74 the untyped ICI accessors move a pointer whole and an int as four bytes", "[refport][wired][k74]") {
    const Ran r = run_once();
    // Until K74 both moved four bytes for every integer attribute: the pointer was cut to its low
    // half on the way in, and only the low half of the caller's variable was written on the way
    // out, so it came back with 0x5a5a5a5a above it.
    CHECK(r.seen.k74_pointer_round_trip);
    // A 32-bit attribute is still four: the int beside it is untouched.
    CHECK(r.seen.k74_small == 41);
    CHECK(r.seen.k74_small_guard_intact);
}

TEST_CASE("an encapsulation flag is seen through a packet-valued field", "[refport][wired]") {
    const Ran r = run_once();
    CHECK(r.seen.flag_plain == OPC_FALSE);
    CHECK(r.seen.flag_inner == OPC_TRUE);
    // oms_rr.h:132-135 -- "packets that have the flag set on them (or packets that encapsulate
    // such packets)". The reference encapsulates through a field; both field forms are asked.
    CHECK(r.seen.flag_outer_named == OPC_TRUE);
    CHECK(r.seen.flag_outer_numbered == OPC_TRUE);
    CHECK(r.seen.flag_outer_other == OPC_FALSE);
}

TEST_CASE("the run answers whether it is ending, animated, and based on a date", "[refport][wired]") {
    const Ran r = run_once();
    CHECK(r.seen.at_end_begsim == OPC_FALSE);
    // ip_ot_support.ex.c:215 asks from a procedure scheduled for the end of the simulation.
    CHECK(r.seen.at_end_in_end_call == OPC_TRUE);
    CHECK(r.seen.anim == OPC_FALSE);   // op_kp_cover.h:1811
    // oms_basetraf.ex.c:2337-2340: below zero means no base time was configured.
    CHECK(r.seen.base_time < 0.0);
}

TEST_CASE("op_prg_list_map hands the state first and visits every element", "[refport][wired]") {
    const Ran r = run_once();
    // prg.h:61 -- int (*) (void* state, void* element).
    CHECK(r.seen.mapped == std::vector<int>{10, 20, 30});
    CHECK(r.seen.map_state_seen != nullptr);
    CHECK(r.seen.map_size_after == 0);
}

TEST_CASE("log entries are formatted, stamped and stripped as asked", "[refport][wired]") {
    const Ran r = run_once();
    CHECK(r.seen.log_sev == OPC_COMPCODE_SUCCESS);
    CHECK(r.seen.log_t == OPC_COMPCODE_SUCCESS);
    CHECK(r.seen.log_opt == OPC_COMPCODE_SUCCESS);
    CHECK(r.seen.log_bad == OPC_COMPCODE_FAILURE);
    // printf-style, prg_prim_prototypes.h:197-203.
    CHECK(any_line(r.logs, "stamped 3 later"));
    // OPC_LOG_ENTRY_OPTION_NO_NODE is 8 in the kernel; it was 2 here, which is the kernel's
    // NO_TIME. The line must have lost the node's name and nothing else.
    CHECK(any_line(r.logs, "bare line"));
    CHECK(any_line(r.logs, "[wired/probe] bare line", "driver"));
}

TEST_CASE("pooled and categorised blocks are freed by the family that made them", "[refport][wired]") {
    const Ran r = run_once();
    // AddressSanitizer is the assertion: a free that stepped back over a header the block never
    // had is a heap-buffer-overflow or an invalid free, and this binary runs under it.
    CHECK(r.seen.mem_ok);
    CHECK(r.seen.lock == OPC_COMPCODE_SUCCESS);
    CHECK(r.seen.unlock == OPC_COMPCODE_SUCCESS);
}

TEST_CASE("a debugger command is registered and runs with its state", "[refport][wired]") {
    const Ran r = run_once();
    CHECK(r.seen.odb == OPC_COMPCODE_SUCCESS);
    CHECK(r.odb_listed);
    // p_prg_type.h:40 -- int (*) (const char* arguments, void* state_ptr).
    CHECK(r.odb_result == 7);
    CHECK(r.seen.odb_ran_with == 1);
}

TEST_CASE("oms_dist_load_from_file reads a generic data file through op_prg_gdf_read", "[refport][wired]") {
    const Ran r = run_once();
    // oms_dist_support.ex.c:444-479 stores one outcome per record line, and :668-682 hands them
    // back in file order and starts again at the first.
    CHECK(r.seen.scripted == std::vector<double>{1.5, 2.5, 4.0, 1.5});
    CHECK(r.seen.gdf_lines == 3);
    CHECK(r.seen.gdf_first == "1.5");
    // :444 tests for OPC_NIL and reports the file as unreadable.
    CHECK(r.seen.gdf_missing_is_nil);
}

TEST_CASE("a state variable of another process is found by name", "[refport][wired]") {
    const Ran r = run_once();
    // sink.pr.c:375-387 is the reference's own table of the model's state variables.
    CHECK(r.seen.svar_known);
    CHECK(r.seen.svar_is_the_handle);
    CHECK(r.seen.svar_unknown_is_nil);
    CHECK(r.seen.obj_svar_known);
}

TEST_CASE("the waiting-time estimator services the queue and absorbs new work", "[refport][wired]") {
    const Ran r = run_once();
    CHECK(r.seen.qw_status_created == SIMC_DIST_QWAIT_HANDLE_NEW);
    // oms_bgutil.ex.c:9432-9458 with a rate of zero: MAX (5 - 2, 0) + 1 of new work, the two
    // times moved to the end of the interval, the status back to NEW, and no delay estimated.
    CHECK(r.seen.qw_ret == 0.0);
    CHECK(r.seen.qw_residual == 4.0);
    CHECK(r.seen.qw_prev_end == 2.0);
    CHECK(r.seen.qw_start == 2.0);
    CHECK(r.seen.qw_status_after == SIMC_DIST_QWAIT_HANDLE_NEW);
    // :9437 -- with no outgoing traffic the queue is not serviced: 5 + 1.
    CHECK(r.seen.qw_residual_no_service == 6.0);
    // p_dist_type.h:48-49 -- an INVALID handle "was not created properly"; it is refused.
    CHECK(r.seen.qw_bad == OPC_DBL_INVALID);
}

TEST_CASE("a segmentation buffer is measured, read, drained and destroyed", "[refport][wired]") {
    const Ran r = run_once();
    CHECK(r.seen.sar_size0 == 0);
    CHECK(r.seen.sar_size1 == 1000);          // sar_prim_prototypes.h:62-63, in bits
    CHECK(r.seen.seg_access_bits == 400);     // :109-110 -- a segment of the size asked for
    CHECK(r.seen.sar_is_segment);
    CHECK(r.seen.sar_size2 == 1000);          // ... and the buffer keeps what was read
    CHECK(r.seen.seg_remove_bits == 400);     // :120-121
    CHECK(r.seen.sar_size3 == 600);
    CHECK(r.seen.sar_flush_rc == OPC_COMPCODE_SUCCESS);   // :116-117
    CHECK(r.seen.sar_size4 == 0);
    // :106-107 -- the reassembly buffer held 400 bits of an incomplete packet and a flush of
    // age zero discards it.
    CHECK(r.seen.rsm_count_before == 400);
    CHECK(r.seen.rsm_count_after == 0);
    // :36-37 -- a destroyed buffer has no size to report.
    CHECK(r.seen.sar_after_destroy == 0);
}

TEST_CASE("a segment's bit ranges cross the C boundary: label, start bit, count and packet size",
          "[refport][wired][sar][bitrange]") {
    // sar_prim_prototypes.h:39-54 and p_sr_type.h:45-54 name the four properties; the values are
    // our reading of those names (process/include/netlab/process/sar.hpp, SarBitrange). 1000 bits
    // under label 7 and 600 under label 0, in 400-bit segments: the third segment crosses from
    // the first packet into the second and carries one range of each.
    const Ran r = run_once();
    using R = std::vector<std::array<long long, 4>>;
    REQUIRE(r.seen.sar_ranges.size() == 4);
    CHECK(r.seen.sar_ranges[0] == R{{7, 0, 400, 1000}});
    CHECK(r.seen.sar_ranges[1] == R{{7, 400, 400, 1000}});
    CHECK(r.seen.sar_ranges[2] == R{{7, 800, 200, 1000}, {0, 0, 200, 600}});
    CHECK(r.seen.sar_ranges[3] == R{{0, 200, 400, 600}});
    CHECK(r.seen.sar_ranges_list_left == 0);
    // op_sar_bitrange_print: one log line a range, the same four numbers.
    std::size_t printed = 0;
    bool crossing = false;
    for (const std::string& l : r.logs) {
        if (l.find("bitrange: label ") == std::string::npos) continue;
        ++printed;
        if (l.find("bitrange: label 0, start bit 0, count 200, packet size 600") != std::string::npos) crossing = true;
    }
    CHECK(printed == 5);
    CHECK(crossing);
}

TEST_CASE("object types, positions, sizes and queue statistics cross the C boundary as the kernel's numbers",
          "[refport][wired][constants]") {
    // Finding K57. Each of these was translated by a cast -- an object type by
    // static_cast<int>(ObjType), a position passed through as a number -- so a model that
    // compared the answer with a kernel constant, or passed one in, met this product's number.
    const Ran r = run_once();
    // kernel_include/p_objtype_const.h:37,50,51,128, as literals.
    CHECK(r.seen.type_self == 13);          // OPC_OBJTYPE_PROC
    CHECK(r.seen.type_queue == 14);         // OPC_OBJTYPE_QUEUE
    CHECK(r.seen.type_node == 3);           // OPC_OBJTYPE_NDFIX
    CHECK(r.seen.type_invalid == 2147483647);
    // The object above a node is a fixed subnet named "top", as the reference's is (finding K70,
    // measured: probe mode 10 printed parent_type=0 for a node's subnet and for object 0, and
    // counted the top subnet among the fixed ones). Until then this line pinned 1000, a number
    // of ours for an object type of ours.
    CHECK(r.seen.type_top == 0);  // OPC_OBJTYPE_SUBNET_FIX, p_objtype_const.h:27
    CHECK(r.seen.top_name == "top");
    CHECK(r.seen.fixed_subnets == 1);
    CHECK(r.seen.top_child_nodes == 1);
    // A type passed IN is translated too: the queue is found by the kernel's number for a queue.
    CHECK(r.seen.by_name == g_queue_module);
    // p_prg_const.h:52-55: HEAD and TAIL were exchanged, so an insert at the head appended.
    CHECK(r.seen.list_head == 2);
    CHECK(r.seen.list_first == 2);
    CHECK(r.seen.list_tail == 1);
    // p_q_const.h:44-46, the same for a subqueue.
    CHECK(r.seen.q_head == 200);
    CHECK(r.seen.q_tail == 100);
    // p_q_const.h:86-92: PKSIZE is 0 and BITSIZE is 3 (it was 1, which is the kernel's
    // IN_PKSIZE); FREE_PKSIZE is 2 (it was BITSIZE_MAX here).
    CHECK(r.seen.subq_pksize == 2.0);
    CHECK(r.seen.q_pksize == 2.0);
    CHECK(r.seen.q_bitsize == 300.0);
    CHECK(r.seen.subq_free > 1e9);  // an unlimited subqueue
    CHECK(r.seen.q_not_a_stat == OPC_DBL_INVALID);
    // A field's size is a 64-bit number and the failure value is the kernel's 64-bit sentinel
    // (vos.h:262), not an int that a size could equal.
    static_assert(sizeof(op_pk_nfd_size(nullptr, "")) == 8);
    static_assert(sizeof(op_pk_fd_size(nullptr, 0)) == 8);
    CHECK(r.seen.fd_size_set == 8);
    CHECK(r.seen.fd_size_missing == 0x7FFFFFFFFFFFFFFDLL);
}

TEST_CASE("the wired procedures answer the same in every run", "[refport][wired][determinism]") {
    const Ran a = run_once();
    const Ran b = run_once();
    CHECK(a.logs == b.logs);
    CHECK(a.seen.child_types == b.seen.child_types);
    CHECK(a.seen.root_types == b.seen.root_types);
    CHECK(a.seen.scripted == b.seen.scripted);
}
