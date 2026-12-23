// The first six files of igrp's link closure, each driven through its own interface from a
// process the way a reference model drives it:
//
//   utilities/oms/oms_qm.ex.c          [omsqm]      utilities/oms/oms_routing_convergence.ex.c [convergence]
//   utilities/oms/oms_buffer_pk.ex.c   [omsqm]      igrp/igrp_notif_log_support.ex.c [igrplog]
//   utilities/oms/oms_micro_sim.ex.c   (not run)    mpls/mpls_notif_log_support.ex.c [mplslog]
//
// oms_micro_sim.ex.c is compiled and linked because oms_qm.ex.c calls it, and is NOT counted as
// ported: every one of its procedures is behind background traffic on a queue
// (oms_qm.ex.c:808 `if (!qm_info->iface_bgutil_active) FOUT;`), and nothing here turns that on.
//
// PROVENANCE: ours. Nothing here is copied from the reference. Line numbers cite the copies under
// ref/src (a few lines ahead of the reference's own, for the provenance header). Each expected
// value is what the cited lines say the procedure does, worked out by hand.
//
// THE FILES KEEP STATE AT FILE SCOPE (finding K50): one test binary is one process, and a once-flag
// one case sets is still set in the next. Each file is therefore driven by exactly one case.

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <string>
#include <vector>

#include "script_process.hpp"

extern "C" {
#include "opnet.h"
#include "oms_routing_convergence.h"
#include "igrp_tier_c_probe.h"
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
template <typename T, std::size_t N>
std::vector<T> first(const T (&a)[N], int n) {
    return std::vector<T>(a, a + std::min<std::size_t>(N, static_cast<std::size_t>(std::max(n, 0))));
}

// The reference's OmsT_Qm_Signal (ref/include/oms_qm.h:233-240), restated because that header
// cannot be included here; the probe hands the values back as ints.
constexpr int kDropped = 1, kQueued = 2, kDequeueAbort = 3;

}  // namespace

// ---- oms_qm + oms_buffer_pk ---------------------------------------------------------------------

TEST_CASE("oms_qm: priority queuing serves the high queue first, FIFO serves in arrival order, and a full pool drops",
          "[refport][ex][igrp_tier][omsqm]") {
    static QmSeen fifo, prio;
    fifo = QmSeen{};
    prio = QmSeen{};
    fifo.idle_signal = prio.idle_signal = -1;
    fifo.idle_busy = prio.idle_busy = -1;
    Script script;
    script.setup = [](process::Network& net, process::ObjId, process::ObjId) {
        // What the queue manager asks of the ICI a packet carries: oms_qm.ex.c:624 writes
        // "arrival_time" on enqueue and :3439 reads it back on dequeue. "tag" is the probe's.
        REQUIRE(net.formats().add(packet::FormatDef{
            "qmp_ici", {packet::FieldDef::real("arrival_time", 0.0), packet::FieldDef::int_("tag", 32)}}));
    };
    script.begin = [] {
        qmp_begin(&fifo, QMP_FIFO, 7);
        qmp_begin(&prio, QMP_PRIORITY, 8);
    };
    script.intrpt = [] {
        if (op_intrpt_type() != OPC_INTRPT_SELF) return;
        if (op_intrpt_code() == 7) qmp_service_done(&fifo, QMP_FIFO);
        if (op_intrpt_code() == 8) qmp_service_done(&prio, QMP_PRIORITY);
    };
    const ScriptRun run = run_script(script);
    INFO("run errors: " << joined(run.errors));
    CHECK(run.errors.empty());

    for (const QmSeen* s : {&fifo, &prio}) {
        INFO("scheme " << s->scheme_name);
        REQUIRE(s->created == 1);
        REQUIRE(s->n_arrivals == 5);
        // The first packet is queued and taken into service at once (:3426 leaves the pool by
        // oms_buffer_dequeue), three more fill a pool of three, the fifth finds it full: the
        // buffer refuses it and :592 signals the drop.
        CHECK(first(s->signal, 5) == std::vector<int>{kQueued, kQueued, kQueued, kQueued, kDropped});
        CHECK(s->pool_packets_after_arrivals == 3);
        // oms_buffer_pk.ex.c:105 a packet's size in the pool is its bits over eight: 200 + 100 + 100.
        CHECK(s->pool_bytes_after_arrivals == 400.0);
        REQUIRE(s->n_sent == 4);
        // :1215-1220 the dequeue that finds the pool empty frees the processor and says so.
        CHECK(s->idle_signal == kDequeueAbort);
        CHECK(s->idle_busy == 0);
        // 0.5 s, through the kernel's picosecond clock.
        CHECK(s->idle_t == 0.5);
    }
    // oms_qm.ex.c:3029 the scheme's name, from the file's own table.
    CHECK(std::string(fifo.scheme_name) == "FIFO");
    CHECK(std::string(prio.scheme_name) == "PQ");

    // FIFO: one queue, arrival order. Service is bits over 8000 bit/s (the probe's service-time
    // procedure, as ip_qos_service_time_get has it), and :3454-3457 a packet that waited starts
    // when its predecessor left: 0.1, then 1600 bits to 0.3, then 0.4 and 0.5. The times are the
    // manager's own sums (:3460 `pkt_dequeue_time + svc_time`), so they are spelled as sums here:
    // 0.1 + 0.2 is not the double nearest 0.3.
    const double t1 = 0.0 + 0.1, f2 = t1 + 0.2, f3 = f2 + 0.1, f4 = f3 + 0.1;
    CHECK(first(fifo.queue, 5) == std::vector<int>{0, 0, 0, 0, 0});
    CHECK(first(fifo.sent_tag, 4) == std::vector<int>{0, 1, 2, 3});
    CHECK(first(fifo.sent_dequeue_t, 4) == std::vector<double>{0.0, t1, f2, f3});
    CHECK(first(fifo.sent_complete_t, 4) == std::vector<double>{t1, f2, f3, f4});

    // Priority queuing: :1450-1456 walks the priority mapping from its last entry, so queue 1 is
    // served before queue 0 whenever it holds anything. Arrival 2 (queue 1) overtakes arrival 1.
    CHECK(first(prio.queue, 5) == std::vector<int>{0, 0, 1, 0, 1});
    CHECK(first(prio.sent_tag, 4) == std::vector<int>{0, 2, 1, 3});
    CHECK(first(prio.sent_queue, 4) == std::vector<int>{0, 1, 0, 0});
    const double p2 = t1 + 0.1, p3 = p2 + 0.2, p4 = p3 + 0.1;
    CHECK(first(prio.sent_dequeue_t, 4) == std::vector<double>{0.0, t1, p2, p3});
    CHECK(first(prio.sent_complete_t, 4) == std::vector<double>{t1, p2, p3, p4});
}

// ---- oms_routing_convergence ---------------------------------------------------------------------

TEST_CASE("oms_routing_convergence: a quiet period after the last trigger ends a convergence, and its duration is written",
          "[refport][ex][igrp_tier][convergence]") {
    struct {
        bool handle = false, same_again = false;
        bool isis_handle = false, isis_second_is_another = false;
        int before = -1, after_first = -1, at_7 = -1, at_9 = -1, at_20 = -1, nil_status = -1;
        std::vector<process::Sample> duration, activity, isis_activity;
    } s;
    static OmsT_Convergence_Handle h = OPC_NIL;
    h = OPC_NIL;
    Script script;
    script.seconds = 30.0;
    script.setup = [](process::Network& net, process::ObjId, process::ObjId module) {
        for (const char* name : {"Convergence Duration", "Convergence Activity", "Isis Duration", "Isis Activity"}) {
            process::StatDef d;
            d.group = "IGT";
            d.name = name;
            d.scope = process::StatScope::Local;
            if (auto* m = net.module(module)) m->declare_statistic(d);
        }
    };
    script.begin = [&s] {
        OmsT_Stat_Names_Set own = {"IGT.Convergence Duration", "IGT.Convergence Activity"};
        // Names no statistic was declared under: op_stat_reg answers an invalid handle, :1049 and
        // :1062 record `used` false, and the parent object is created (:274-283) writing nothing.
        OmsT_Stat_Names_Set parent = {"IGT.No Such Duration", "IGT.No Such Activity"};
        const Objid node = op_topo_parent(op_id_self());
        h = oms_routing_convergence_register(OmsC_Protocol_RIP, node, OPC_NIL, own, parent, OPC_STAT_INDEX_NONE);
        s.handle = h != OPC_NIL;
        // :224-228 the same router registering again is handed the object it has.
        s.same_again =
            oms_routing_convergence_register(OmsC_Protocol_RIP, node, OPC_NIL, own, parent, OPC_STAT_INDEX_NONE) == h;
        // :353-362 an object that has seen no trigger has converged; no object is "in progress".
        s.before = oms_routing_convergence_status_check(h);
        s.nil_status = oms_routing_convergence_status_check(OPC_NIL);
        // Finding K78 (a): :934 has no case for OmsC_Protocol_ISIS, so its table is nil, the
        // object :254-266 creates is stored nowhere (:851 hands the nil table to the hash
        // package, which refuses it here), and the same router registering again is handed a
        // SECOND object -- where every protocol with a case gets the one it had. The two are
        // kept so that the leak checker sees them as held.
        static OmsT_Convergence_Handle isis_a = OPC_NIL, isis_b = OPC_NIL;
        OmsT_Stat_Names_Set isis = {"IGT.Isis Duration", "IGT.Isis Activity"};
        isis_a = oms_routing_convergence_register(OmsC_Protocol_ISIS, node, OPC_NIL, isis, parent, OPC_STAT_INDEX_NONE);
        isis_b = oms_routing_convergence_register(OmsC_Protocol_ISIS, node, OPC_NIL, isis, parent, OPC_STAT_INDEX_NONE);
        s.isis_handle = isis_a != OPC_NIL;
        s.isis_second_is_another = isis_b != OPC_NIL && isis_b != isis_a;
        for (double t : {1.0, 3.0, 7.0, 9.0, 20.0}) op_intrpt_schedule_self(t, static_cast<int>(t));
    };
    script.intrpt = [&s] {
        if (op_intrpt_type() != OPC_INTRPT_SELF) return;
        switch (op_intrpt_code()) {
            case 1:
                // :401-470 the first trigger starts a convergence at t = 1 and arms the quiet
                // period: tau is 5 s (:90, and no "Routing Activity Idle Timer" attribute here).
                oms_routing_convergence_event_trigger(OmsC_Protocol_RIP, h, op_sim_time(), OPC_NIL);
                s.after_first = oms_routing_convergence_status_check(h);
                break;
            case 3:
                // :478-498 a later trigger moves the expiry from 6 to 8.
                oms_routing_convergence_event_trigger(OmsC_Protocol_RIP, h, op_sim_time(), OPC_NIL);
                break;
            case 7: s.at_7 = oms_routing_convergence_status_check(h); break;
            case 9: s.at_9 = oms_routing_convergence_status_check(h); break;
            case 20: s.at_20 = oms_routing_convergence_status_check(h); break;
            default: break;
        }
    };
    script.after = [&s](process::Network& net) {
        for (process::ObjId id = 0; id < 8; ++id) {
            if (const auto* v = net.local_stat(id, "IGT.Convergence Duration"); v && !v->empty()) s.duration = *v;
            if (const auto* v = net.local_stat(id, "IGT.Convergence Activity"); v && !v->empty()) s.activity = *v;
            if (const auto* v = net.local_stat(id, "IGT.Isis Activity"); v && !v->empty()) s.isis_activity = *v;
        }
    };
    const ScriptRun run = run_script(script);
    INFO("run errors: " << joined(run.errors));
    CHECK(run.errors.empty());
    CHECK(s.handle);
    CHECK(s.same_again);
    CHECK(s.isis_handle);
    CHECK(s.isis_second_is_another);
    // ... and each of the two registered its statistic and wrote the zero of :1066.
    CHECK(s.isis_activity == std::vector<process::Sample>{{netlab::SimTime::from_seconds(0.0), 0.0},
                                                          {netlab::SimTime::from_seconds(0.0), 0.0}});
    CHECK(s.before == OmsC_Convergence_Reached);
    CHECK(s.nil_status == OmsC_Convergence_In_Progress);
    CHECK(s.after_first == OmsC_Convergence_In_Progress);
    // The first expiry, at 6, was cancelled by the trigger at 3.
    CHECK(s.at_7 == OmsC_Convergence_In_Progress);
    CHECK(s.at_9 == OmsC_Convergence_Reached);
    CHECK(s.at_20 == OmsC_Convergence_Reached);
    using netlab::SimTime;
    // :541-542 the duration is expiry - tau - start = 8 - 5 - 1, and :571-572 stamps it at
    // expiry - tau = 3, the time of the last trigger.
    CHECK(s.duration == std::vector<process::Sample>{{SimTime::from_seconds(3.0), 2.0}});
    // :1066 a zero when the statistic is registered; :590-591 one at the start, zero at the end.
    CHECK(s.activity == std::vector<process::Sample>{{SimTime::from_seconds(0.0), 0.0},
                                                     {SimTime::from_seconds(1.0), 1.0},
                                                     {SimTime::from_seconds(3.0), 0.0}});
}

// ---- igrp_notif_log_support, mpls_notif_log_support ----------------------------------------------

TEST_CASE("igrp and mpls notification logs: once-only entries are written once, the rest every time",
          "[refport][ex][igrp_tier][igrplog][mplslog]") {
    Script script;
    script.endsim = true;
    script.begin = [] { igt_logs_probe(); };
    const ScriptRun run = run_script(script);
    INFO("run errors: " << joined(run.errors));
    INFO("logs: " << joined(run.logs));
    CHECK(run.errors.empty());
    // igrp_notif_log_support.ex.c:120-139 the once-flag; the value is formatted into the entry.
    CHECK(count_containing(run.logs, "attribute \"IGRP Sim Efficiency\": igt-bogus") == 1);
    // :549-562 no flag: one entry a call, each with its own value under %.1f.
    CHECK(count_containing(run.logs, "IGRP Start Time, -3.5 .") == 1);
    CHECK(count_containing(run.logs, "IGRP Start Time, -4.5 .") == 1);
    // mpls_notif_log_support.ex.c:149-154 the retry line.
    CHECK(count_containing(run.logs, "LSP [igt_lsp] started from ingress LER [igt_node] failed") == 2);
    CHECK(count_containing(run.logs, "Next attempt at time: 12.500000") == 1);
    CHECK(count_containing(run.logs, "This was the last attempt.") == 1);
    CHECK(count_containing(run.logs, "Number of retries left: 3") == 1);
    // :218-220 once.
    CHECK(count_containing(run.logs, "yet LDP Discovery is not configured to start.") == 1);
    // :568-583 one summary entry at the end of the run, with each name once.
    CHECK(count_containing(run.logs, "The following single-hop LSPs have hindered") == 1);
    const auto summary = std::find_if(run.logs.begin(), run.logs.end(), [](const std::string& l) {
        return l.find("The following single-hop LSPs have hindered") != std::string::npos;
    });
    REQUIRE(summary != run.logs.end());
    const auto occurrences = [&](const std::string& what) {
        std::size_t n = 0;
        for (std::size_t at = summary->find(what); at != std::string::npos; at = summary->find(what, at + 1)) ++n;
        return n;
    };
    CHECK(occurrences("igt_single_a") == 1);
    CHECK(occurrences("igt_single_b") == 1);
}
