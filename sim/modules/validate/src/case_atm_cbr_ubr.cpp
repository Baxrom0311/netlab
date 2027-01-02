// PROVENANCE: ours. The four devices are the device library's documents
// (sim/modules/model/library/devices/atm.json, imported from the reference's node models); every
// module of them runs the reference's own process model, compiled verbatim in sim/modules/refport.
// What the case expects is read off those models' code and cited by file and line.
#include "case_atm_cbr_ubr.hpp"

#include <string>
#include <vector>

#include "atm_case_common.hpp"
#include "netlab/ethernet/builder.hpp"
#include "netlab/model/device_instance.hpp"
#include "netlab/model/model.hpp"
#include "netlab/process/module.hpp"
#include "netlab/refport/ref_process.hpp"

namespace netlab::validate {
namespace {

using atm_case::constant;
using atm_case::device;
using atm_case::load_atm_family;
using atm_case::RecordRoutesOff;
using atm_case::set_compound_leaf;
using atm_case::stat;

struct Source {
    const char* name;
    const char* category;
    double call_start;
    double packet_bytes;
};

// One application on one source: its call's category, start and packet size; the rest is the
// generator's .pr.m default (src/ref_prm_defaults.inc) but for the interarrival and the size to send.
Result<void> configure_source(process::Network& net, process::ObjId gen, const Source& s, double interval,
                              double transmission_mb) {
    const auto* decl = net.models().declarer("ams_traf_gen_v3");
    if (decl == nullptr || !(*decl)(net, gen)) return fail(Errc::Run, "declaring the generator's attributes failed");
    const std::vector<std::string> arrival{"ATM Application Parameters", "Arrival Parameters"};
    for (const auto& [name, value] : {std::pair{"Call Start Time", constant(s.call_start)},
                                      std::pair{"Packet Interarrival Time", constant(interval)},
                                      std::pair{"Packet Size", constant(s.packet_bytes)},
                                      std::pair{"Transmission Size", constant(transmission_mb)}})
        if (auto r = set_compound_leaf(net, gen, arrival, name, value); !r) return std::unexpected(r.error());
    return set_compound_leaf(net, gen, {"ATM Application Parameters", "Traffic Contract"}, "Category",
                             std::string(s.category));
}


}  // namespace

// ---- the builder -----------------------------------------------------------------------------
Result<RunOutcome> run_atm_cbr_ubr_priority(const RunRequest& rq) {
    const ValidationCase& c = *rq.kase;
    auto p = [&c](const char* k, double d) { return param_or(c.model.params, k, d); };
    const double ubr_start = p("ubr_call_start_s", 0.1);
    const double cbr_start = p("cbr_call_start_s", 0.1005);
    const double interval = p("interval_s", 0.01);
    const double ubr_bytes = p("ubr_packet_bytes", 9180.0);
    const double cbr_bytes = p("cbr_packet_bytes", 40.0);
    const double transmission_mb = p("transmission_mb", 1000.0);
    const double access_rate = p("access_rate_bps", 155.52e6);
    const double trunk_rate = p("trunk_rate_bps", 77.76e6);
    const double delay = p("link_delay_s", 1e-6);
    if (!(ubr_start > 0 && cbr_start > 0 && interval > 0 && ubr_bytes > 0 && cbr_bytes > 0 && transmission_mb > 0 &&
          access_rate > 0 && trunk_rate > 0 && delay >= 0))
        return fail(Errc::InvalidArgument, "the ATM priority case needs positive starts, interval, sizes and rates "
                                           "and a non-negative link_delay_s");
    // Every ATM model keeps network-wide state, and a second partition is refused by name
    // (refport/src/refport_fsm.cpp, finding K50): the model runs on one partition whatever is asked.

    auto fam = load_atm_family();
    if (!fam) return std::unexpected(fam.error());
    const model::NodeModel* src_nm = device(*fam, "atm_uni_src_adv");
    const model::NodeModel* sw_nm = device(*fam, "atm4_crossconn_adv");
    const model::NodeModel* dst_nm = device(*fam, "atm_uni_dest_adv");
    if (!src_nm || !sw_nm || !dst_nm) return fail(Errc::NotFound, "the ATM device documents lack one of the three");

    process::Network net({.seed = rq.seed, .partitions = 1, .threads = rq.threads});
    observe_network(net);
    if (auto r = refport::register_ref_models(net.models()); !r)
        return fail(Errc::Run, "registering the reference's process models failed");
    if (auto r = refport::register_atm_formats(net.formats()); !r)
        return fail(Errc::Run, "registering the reference's ATM formats failed: " + r.error().message);
    ethernet::register_models(net);

    // Created in this order, which is the order of the nodes in the reference's network NLAC2
    // (`write_network2` in sim/tools/opnet/probes/atm-uni-svc-call/NLACmk.em.c), and the links too.
    auto ubr = model::instantiate_device(net, *src_nm, "ubr");
    auto cbr = model::instantiate_device(net, *src_nm, "cbr");
    auto sw = model::instantiate_device(net, *sw_nm, "sw");
    auto dst = model::instantiate_device(net, *dst_nm, "dst");
    if (!ubr || !cbr || !sw || !dst) return fail(Errc::Run, "instantiating the four ATM devices failed");
    process::LinkAttrs access;
    access.data_rate = access_rate;
    access.delay = SimTime::from_seconds(delay);
    process::LinkAttrs trunk = access;
    trunk.data_rate = trunk_rate;
    if (!net.add_link("ubr_sw", process::LinkEnds{ubr->module("pt_0"), ubr->module("pr_0"), sw->module("pt_0"),
                                                   sw->module("pr_0")}, access))
        return fail(Errc::Run, "linking the UBR source to the switch failed");
    if (!net.add_link("sw_dst", process::LinkEnds{sw->module("pt_1"), sw->module("pr_1"), dst->module("pt_0"),
                                                   dst->module("pr_0")}, trunk))
        return fail(Errc::Run, "linking the switch to the destination failed");
    if (!net.add_link("cbr_sw", process::LinkEnds{cbr->module("pt_0"), cbr->module("pr_0"), sw->module("pt_2"),
                                                   sw->module("pr_2")}, access))
        return fail(Errc::Run, "linking the CBR source to the switch failed");

    // Finding K125: the switch's node model assigns four Per-Port Configuration rows, and the
    // device document carries none of them; without them ports 1-3 admit calls on uninitialised
    // QoS values, and the CBR call is refused at port 1.
    if (auto r = refport::add_atm_switch_port_rows(net, sw->module("ATM_layer"), 4); !r)
        return fail(Errc::Run, "giving the switch its node model's four port rows failed");
    if (auto r = configure_source(net, ubr->module("traf_src"), Source{"ubr", "UBR", ubr_start, ubr_bytes}, interval,
                                  transmission_mb);
        !r)
        return std::unexpected(r.error());
    if (auto r = configure_source(net, cbr->module("traf_src"), Source{"cbr", "CBR", cbr_start, cbr_bytes}, interval,
                                  transmission_mb);
        !r)
        return std::unexpected(r.error());

    const RecordRoutesOff record_routes;
    if (auto r = net.run_until(SimTime::from_seconds(c.duration_s)); !r)
        return fail(Errc::Run, "the ATM priority run was refused by the engine");
    const auto errors = net.errors();
    if (!errors.empty()) return fail(Errc::Run, "the ATM priority run reported an error: " + errors.front().message);
    if (net.sim_ended() && net.end_time() < SimTime::from_seconds(c.duration_s))
        return fail(Errc::Run, "the ATM priority run ended at " + std::to_string(net.end_time().seconds()) +
                                   " s: " + net.end_message());

    auto w = make_run_writer(rq);
    if (!w) return std::unexpected(w.error());
    if (auto r = net.write_results(*w); !r) return fail(Errc::Io, "writing results failed: " + r.error().message);
    if (auto r = w->close(); !r) return fail(Errc::Io, "closing the run directory failed: " + r.error().message);
    RunOutcome out;
    out.seed = rq.seed;
    out.dir = rq.out_dir;
    out.events = net.sim().events_executed();
    out.partitions = 1;
    out.threads = rq.threads == 0 ? 1u : rq.threads;
    return out;
}

// ---- the case --------------------------------------------------------------------------------
ValidationCase atm_cbr_ubr_priority() {
    ValidationCase c;
    c.id = "atm-cbr-ubr-priority";
    c.title = "A CBR and a UBR call into one ATM switch port";
    c.description =
        "Two atm_uni_src_adv, an atm4_crossconn_adv and an atm_uni_dest_adv, each built from its "
        "document in the device library, every module running the reference's own process model "
        "compiled in sim/modules/refport. One source asks for a UBR call at 100 ms and the other for a "
        "CBR call at 100.5 ms, both to the destination, through switch ports 0 and 2 on 155.52 Mbit/s "
        "links and out of port 1 on a 77.76 Mbit/s link, so the switch's output port is where the "
        "cells meet. Every 10 ms the UBR source sends a 9180-byte packet (192 cells) and the CBR "
        "source a 40-byte one (one cell), half a millisecond into the UBR train. With the reference's "
        "default queue configuration, CBR is the low-latency queue, served by priority ahead of the "
        "round-robin pool UBR is in (sim/validation/cases/atm-cbr-ubr-priority.md, section 2), so a "
        "CBR cell waits for at most the cell in service and not for the UBR backlog. Nothing is "
        "random. The case compares both calls' setup times, both sources' loads and packet delays, the "
        "destination's packets and bits, and both classes' cell counts and delays. The counts, loads "
        "and blocking ratios have closed forms; the times and delays are the reference's signalling "
        "and cell-scheduling code, and they rest on the reference simulator's capture (section 4). "
        "The switch carries its node model's four port rows (finding K125).";
    c.model.kind = ModelKind::Builtin;
    c.model.builder = "atm-cbr-ubr-priority";
    // ubr_call_start_s   the UBR application's `Call Start Time`, constant (its default is 250 s).
    // cbr_call_start_s   the CBR application's. Half an interval would put the CBR packet between
    //                    two UBR trains; 0.5 ms after the UBR call puts it 0.5 ms into one, when
    //                    the switch's UBR queue at the trunk port holds about 90 cells. Measured
    //                    2026-12-25 in the switch's own statistics: that queue peaks at 98 cells
    //                    and 531 us, the CBR queue beside it at 4.45 us, under one 5.45 us cell
    //                    time (section 3 of the case document).
    // interval_s         both applications' `Packet Interarrival Time`, constant.
    // ubr_packet_bytes   `Packet Size` in BYTES (ref/src/ams_traf_gen_v3.pr.c:1155 multiplies by 8):
    //                    9180 and the 8-byte AAL5 trailer are 9188, 192 cell payloads of 48.
    // cbr_packet_bytes   40 and the trailer are 48, one cell.
    // transmission_mb    `Transmission Size`, in MB (x 8e6 bits, :1156); far more than the window
    //                    sends, so neither application stops sending. Its default is 1 MB, which the
    //                    UBR application would send in its first 14 packets.
    // access_rate_bps    the two source links: OC-3.
    // trunk_rate_bps     the switch-to-destination link: half of it, so the UBR train queues there.
    // link_delay_s       all three links' propagation delay.
    c.model.params = {{"ubr_call_start_s", 0.1},    {"cbr_call_start_s", 0.1005},  {"interval_s", 0.01},
                      {"ubr_packet_bytes", 9180.0}, {"cbr_packet_bytes", 40.0},    {"transmission_mb", 1000.0},
                      {"access_rate_bps", 155.52e6}, {"trunk_rate_bps", 77.76e6}, {"link_delay_s", 1e-6}};
    // atm-uni-svc-call's seeds: four four-digit blocks of the decimals of pi. Nothing in the scenario
    // draws a random number that reaches a compared statistic (seeds 1415 and 9265 gave
    // byte-identical statistics and the same 279 282 events, 2026-12-25), so the seeds prove
    // reproducibility and estimate nothing.
    c.seeds = {1415, 9265, 3589, 7932};
    // The calls complete about 40 us after 100 ms and 100.5 ms, and each source sends at its
    // completion plus 10 ms, 20 ms, ...: the window [5 ms, 1.005 s) holds 90 packets of each, the
    // last UBR one sent 4.96 ms and the last CBR one 4.46 ms before its end, and each delivered
    // within 1.07 ms.
    c.warmup_s = 0.005;
    c.duration_s = 1.005;
    c.partitions = 1;
    c.threads = 1;

    //  count:  an integer, equal or not.
    //  exact:  a sum of integers over the window, relative to the floating point of the division.
    //  tick:   a time or a delay, atm-uni-svc-call's band. Every delay of this kernel is a whole
    //          picosecond and the reference's a double; that case's capture agreed within 0.95 ps.
    const EquivalenceBand count{.absolute = 0.5, .relative = 0.0};
    const EquivalenceBand exact{.absolute = 0.0, .relative = 1e-12};
    const EquivalenceBand tick{.absolute = 1e-10, .relative = 0.0};
    const EquivalenceBand zero{.absolute = 1e-12, .relative = 0.0};
    const std::string why =
        "No closed form: the reference's signalling (SSCOP and the UNI call states) and its cell "
        "scheduling decide it, and a constant of the scenario is not derived for it here. The "
        "capture is its reference.";
    const auto timed = [&why](StatTarget t) {
        t.no_closed_form = true;
        t.comment = t.comment.empty() ? why : t.comment + " " + why;
        return t;
    };
    const auto delays = [&](const char* owner, const char* name, const char* what, const char* note) {
        const std::string pattern = std::string("...") + owner + "." + name;
        const std::string w(what);
        return std::vector<StatTarget>{
            timed(stat(owner, name, Reduction::Mean, w + ", mean", "s", tick, pattern, note)),
            timed(stat(owner, name, Reduction::Min, w + ", smallest", "s", tick, pattern, "")),
            timed(stat(owner, name, Reduction::Max, w + ", largest", "s", tick, pattern, "")),
        };
    };
    c.stats = {
        // ---- the two calls ----
        timed(stat("ubr.ATM_call_control", "ATM.Call Setup Time (sec)", Reduction::Mean, "UBR call setup time", "s",
                   tick, "...ubr.ATM_call_control.ATM.Call Setup Time (sec)",
                   "Written once, at CONNECT (ref/src/ams_atm_call_control.pr.c:2419).")),
        timed(stat("cbr.ATM_call_control", "ATM.Call Setup Time (sec)", Reduction::Mean, "CBR call setup time", "s",
                   tick, "...cbr.ATM_call_control.ATM.Call Setup Time (sec)",
                   "Admitted at every port only with the switch's port rows (finding K125).")),
        stat("ubr.ATM_call_control", "ATM.Call Blocking Ratio (%)", Reduction::Mean, "UBR call blocking ratio", "%",
             zero, "...ubr.ATM_call_control.ATM.Call Blocking Ratio (%)",
             "Written once, beside the setup time: 0, the call was not blocked."),
        stat("cbr.ATM_call_control", "ATM.Call Blocking Ratio (%)", Reduction::Mean, "CBR call blocking ratio", "%",
             zero, "...cbr.ATM_call_control.ATM.Call Blocking Ratio (%)",
             "0. Without the switch's port rows it was 100 (finding K125)."),
        // ---- the counts ----
        stat("ubr.traf_src", "ATM.Load (bits)", Reduction::SumPerTime, "UBR offered load", "bit/s", exact,
             "...ubr.traf_src.ATM.Load (bits)", "90 packets of 73440 bits in the 1 s window."),
        stat("cbr.traf_src", "ATM.Load (bits)", Reduction::SumPerTime, "CBR offered load", "bit/s", exact,
             "...cbr.traf_src.ATM.Load (bits)", "90 packets of 320 bits in the 1 s window."),
        stat("dst.traf_sink", "ATM.Throughput (pkts)", Reduction::Count, "packets delivered", "packet", count,
             "...dst.traf_sink.ATM.Throughput (pkts)", "Every packet either source sends in the window arrives in it."),
        stat("dst.traf_sink", "ATM.Throughput (bits)", Reduction::SumPerTime, "throughput", "bit/s", exact,
             "...dst.traf_sink.ATM.Throughput (bits)", ""),
        stat("dst.ATM_layer", "ATM.CBR Cell Delay (sec)", Reduction::Count, "CBR cells delivered", "cell", count,
             "...dst.ATM_layer.ATM.CBR Cell Delay (sec)",
             "One cell a packet. The one CBR VC is the class's only one, so the class statistic is the VC's."),
        stat("dst.ATM_layer", "ATM.UBR Cell Delay (sec)", Reduction::Count, "UBR cells delivered", "cell", count,
             "...dst.ATM_layer.ATM.UBR Cell Delay (sec)", "192 cells a packet."),
    };
    // ---- the delays ----
    // The packet delay is the generator's statistic, written by the destination's sink through the
    // handle the packet carries (ref/src/ams_traf_gen_v3.pr.c:1119, :1175-1179;
    // ref/src/ams_traf_sink_v3.pr.c:240-258), so it is recorded under the SOURCE. The generator's
    // `ATM.Delay Variance (secs) -->` is left out: it is the running variance of the same samples
    // (ref/src/oms_stat_support.ex.c:150-183), and measured 2026-12-25 it is bit for bit that of
    // each source's own delays, the UBR series being the CBR one plus 1.046913591 ms.
    for (auto&& t : delays("ubr.traf_src", "ATM.Delay (secs) -->", "UBR packet delay",
                           "From the generator's creation of the packet to the sink's taking it: 192 cells, the last "
                           "of them behind the train at the 77.76 Mbit/s port."))
        c.stats.push_back(std::move(t));
    for (auto&& t : delays("cbr.traf_src", "ATM.Delay (secs) -->", "CBR packet delay",
                           "One cell, created half a millisecond into the UBR train."))
        c.stats.push_back(std::move(t));
    for (auto&& t : delays("dst.ATM_layer", "ATM.CBR Cell Delay (sec)", "CBR cell delay",
                           "From the source ATM layer to the destination's, per cell. The low-latency queue's "
                           "cells wait for the cell in service at the trunk port and not for the UBR backlog."))
        c.stats.push_back(std::move(t));
    for (auto&& t : delays("dst.ATM_layer", "ATM.UBR Cell Delay (sec)", "UBR cell delay",
                           "Per cell: the 192 cells are made at once, queue at the source's own port, which sends them at "
                           "155.52 Mbit/s, and again at the trunk port, which grows by one cell every two."))
        c.stats.push_back(std::move(t));
    // The reference side: the network NLAC2 an EMA program builds over atm-uni-svc-call's private
    // copies (sim/tools/opnet/probes/atm-uni-svc-call/NLACmk.em.c, `net2` and `probe2`), captured
    // 2026-12-25 into opnet.ref (the case document, section 4).
    c.opnet_scenario = "NLAC2";
    c.opnet_probe = "NLAC2";
    c.opnet_record_gstats = false;
    c.opnet_note =
        "Declared 2026-12-25 before any capture, and captured the same day with "
        "sim/tools/opnet/probes/atm-uni-svc-call/nlac_capture.sh, NLAC_CASE=cbr: one trial and four "
        "seed runs of 1.005 s, 314 101 events each, over the same private "
        "NLAC copies as atm-uni-svc-call (its case document, section 4). The network NLAC2 has the "
        "four nodes, the three links and the two applications of this builder; the node models are "
        "the installation's own, whose atm4_crossconn_adv carries its four port rows (finding K125). "
        "The six ATM simulation attributes are not given on the command line, as in atm-uni-svc-call.";
    return c;
}

}  // namespace netlab::validate
