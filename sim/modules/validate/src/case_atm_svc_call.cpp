// PROVENANCE: ours. The three devices are the device library's documents
// (sim/modules/model/library/devices/atm.json, imported from the reference's node models); every
// module of them runs the reference's own process model, compiled verbatim in sim/modules/refport.
// What the case expects is read off those models' code and cited by file and line.
#include "case_atm_svc_call.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <variant>
#include <vector>

#include "json_codec.hpp"
#include "netlab/ethernet/builder.hpp"
#include "netlab/model/device_instance.hpp"
#include "netlab/model/model.hpp"
#include "netlab/process/module.hpp"
#include "netlab/refport/ref_process.hpp"

// ref/src/ams_atm_global_support.ex.c:143 (reference line 139): what atm_spvx_conf's "ATM VC Record
// Routes" attribute sets (atm/atm_spvx_conf.pr.c:782-788 of the installation).
extern "C" void ams_atm_record_routes_set(int export_flag);

namespace netlab::validate {
namespace {

namespace fs = std::filesystem;

StatTarget stat(std::string owner, std::string name, Reduction red, std::string title, std::string unit,
                EquivalenceBand band, std::string opnet_pattern, std::string comment) {
    StatTarget t;
    t.key = StatKey{std::move(owner), std::move(name), red};
    t.title = std::move(title);
    t.unit = std::move(unit);
    t.band = band;
    t.opnet_pattern = std::move(opnet_pattern);
    t.comment = std::move(comment);
    return t;
}

Result<model::Model> load_atm_family() {
    const fs::path p = fs::path(NETLAB_VALIDATE_DEVICE_LIB_DIR) / "atm.json";
    std::ifstream in(p, std::ios::binary);
    if (!in.good()) return fail(Errc::Io, "cannot read the ATM device documents " + p.string());
    std::ostringstream ss;
    ss << in.rdbuf();
    auto m = model::json::from_json(ss.str());
    if (!m) return fail(Errc::Parse, "the ATM device documents do not parse: " + p.string());
    return std::move(*m);
}

const model::NodeModel* device(const model::Model& fam, const char* name) {
    for (const auto& nm : fam.node_models)
        if (nm.name == name) return &nm;
    return nullptr;
}

// Writes `value` to `name` in the first row of every compound on the way down `path` from `obj`,
// the way a user edits one leaf of a compound attribute.
Result<void> set_compound_leaf(process::Network& net, process::ObjId obj, const std::vector<std::string>& path,
                               const std::string& name, process::AttrValue value) {
    for (const auto& comp : path) {
        const auto c = net.attr(obj, comp);
        if (!c || !std::holds_alternative<process::ObjId>(*c))
            return fail(Errc::Run, "the generator has no compound '" + comp + "'");
        const auto& rows = net.object(std::get<process::ObjId>(*c)).children;
        if (rows.empty()) return fail(Errc::Run, "the generator's compound '" + comp + "' has no row");
        obj = rows.front();
    }
    if (!net.attr(obj, name)) return fail(Errc::Run, "the generator has no attribute '" + name + "'");
    net.set_attr(obj, name, std::move(value));
    return {};
}

// A completed call records its route for the reference's route display, a GDF the destination's
// call process writes into the network model's directory (ref/src/ams_atm_call_dst_v3.pr.c:959,
// oms_ext_file_support.ex.c:140); a run of this product has no such directory, and
// prg_tfile_path_get refuses that kind by name. Recording writes a file and moves nothing the case
// compares. The reference turns it off with atm_spvx_conf's "ATM VC Record Routes"; this is that
// setting, put back when the run is over.
struct RecordRoutesOff {
    RecordRoutesOff() { ams_atm_record_routes_set(0); }
    ~RecordRoutesOff() { ams_atm_record_routes_set(1); }
    RecordRoutesOff(const RecordRoutesOff&) = delete;
    RecordRoutesOff& operator=(const RecordRoutesOff&) = delete;
};

std::string constant(double v) {
    char b[64];
    std::snprintf(b, sizeof b, "constant (%.17g)", v);
    return b;
}

}  // namespace

// ---- the builder -----------------------------------------------------------------------------
Result<RunOutcome> run_atm_uni_svc_call(const RunRequest& rq) {
    const ValidationCase& c = *rq.kase;
    const double call_start = param_or(c.model.params, "call_start_s", 0.1);
    const double interval = param_or(c.model.params, "interval_s", 0.01);
    const double bytes = param_or(c.model.params, "packet_bytes", 125.0);
    const double rate = param_or(c.model.params, "data_rate_bps", 155.52e6);
    const double delay = param_or(c.model.params, "link_delay_s", 1e-6);
    if (!(call_start > 0 && interval > 0 && bytes > 0 && rate > 0 && delay >= 0))
        return fail(Errc::InvalidArgument,
                    "the ATM call case needs positive call_start_s, interval_s, packet_bytes and data_rate_bps "
                    "and a non-negative link_delay_s");
    // Every ATM model keeps network-wide state, and a second partition is refused by name
    // (refport/src/refport_fsm.cpp, finding K50): the model runs on one partition whatever is
    // asked, and says so in RunOutcome::partitions, so a determinism gate labels what it ran.

    auto fam = load_atm_family();
    if (!fam) return std::unexpected(fam.error());
    const model::NodeModel* src_nm = device(*fam, "atm_uni_src_adv");
    const model::NodeModel* sw_nm = device(*fam, "atm4_crossconn_adv");
    const model::NodeModel* dst_nm = device(*fam, "atm_uni_dest_adv");
    if (!src_nm || !sw_nm || !dst_nm) return fail(Errc::NotFound, "the ATM device documents lack one of the three");

    process::Network net({.seed = rq.seed, .partitions = 1, .threads = rq.threads});
    if (auto r = refport::register_ref_models(net.models()); !r)
        return fail(Errc::Run, "registering the reference's process models failed");
    if (auto r = refport::register_atm_formats(net.formats()); !r)
        return fail(Errc::Run, "registering the reference's ATM formats failed: " + r.error().message);
    // The point-to-point transceivers of the three documents.
    ethernet::register_models(net);

    auto src = model::instantiate_device(net, *src_nm, "src");
    auto sw = model::instantiate_device(net, *sw_nm, "sw");
    auto dst = model::instantiate_device(net, *dst_nm, "dst");
    if (!src || !sw || !dst) return fail(Errc::Run, "instantiating the three ATM devices failed");
    process::LinkAttrs la;
    la.data_rate = rate;
    la.delay = SimTime::from_seconds(delay);
    if (!net.add_link("src_sw", process::LinkEnds{src->module("pt_0"), src->module("pr_0"), sw->module("pt_0"),
                                                   sw->module("pr_0")}, la))
        return fail(Errc::Run, "linking the source to the switch failed");
    if (!net.add_link("sw_dst", process::LinkEnds{sw->module("pt_1"), sw->module("pr_1"), dst->module("pt_0"),
                                                   dst->module("pr_0")}, la))
        return fail(Errc::Run, "linking the switch to the destination failed");

    // The generator's compound defaults are declared at the start of the run on a module that does
    // not carry them; declared here first, its one application's one arrival row is then the case's.
    // Everything else is the .pr.m's default (src/ref_prm_defaults.inc): UBR, the destination by
    // name resolution, a 300 s call, 1 MB to send.
    const process::ObjId gen = src->module("traf_src");
    const auto* decl = net.models().declarer("ams_traf_gen_v3");
    if (decl == nullptr || !(*decl)(net, gen)) return fail(Errc::Run, "declaring the generator's attributes failed");
    const std::vector<std::string> arrival{"ATM Application Parameters", "Arrival Parameters"};
    for (const auto& [name, value] : {std::pair{"Call Start Time", constant(call_start)},
                                      std::pair{"Packet Interarrival Time", constant(interval)},
                                      std::pair{"Packet Size", constant(bytes)}})
        if (auto r = set_compound_leaf(net, gen, arrival, name, value); !r) return std::unexpected(r.error());

    const RecordRoutesOff record_routes;
    if (auto r = net.run_until(SimTime::from_seconds(c.duration_s)); !r)
        return fail(Errc::Run, "the ATM call run was refused by the engine");
    const auto errors = net.errors();
    if (!errors.empty()) return fail(Errc::Run, "the ATM call run reported an error: " + errors.front().message);
    if (net.sim_ended() && net.end_time() < SimTime::from_seconds(c.duration_s))
        return fail(Errc::Run, "the ATM call run ended at " + std::to_string(net.end_time().seconds()) +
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
ValidationCase atm_uni_svc_call() {
    ValidationCase c;
    c.id = "atm-uni-svc-call";
    c.title = "One ATM switched virtual circuit through one switch";
    c.description =
        "The reference's atm_uni_src_adv, atm4_crossconn_adv and atm_uni_dest_adv, each built from "
        "its document in the device library, every module running the reference's own process "
        "model compiled in sim/modules/refport, on two 155.52 Mbit/s duplex links of 1 us. The "
        "source's one application asks for a UBR call at 100 ms; the call is signalled through the "
        "switch (UNI SETUP and CONNECT over SSCOP and AAL5), and once it is up the generator sends "
        "one 125-byte packet every 10 ms over it, each an AAL5 PDU of three cells. Nothing is "
        "random: the case compares the call's setup time, the instant the destination took the first "
        "packet, the packet and bit counts, and the AAL5 and cell delays, each of which is a "
        "constant of the scenario on both sides. The counts have closed forms; the times and delays "
        "are the reference's signalling and cell-scheduling code and have none, and wait for the "
        "reference simulator's capture (sim/validation/cases/atm-uni-svc-call.md, section 4).";
    c.model.kind = ModelKind::Builtin;
    c.model.builder = "atm-uni-svc-call";
    // call_start_s    the application's `Call Start Time`, constant; its own default is 250 s.
    // interval_s      `Packet Interarrival Time`, constant (the default is exponential (0.1)).
    // packet_bytes    `Packet Size` in BYTES: the generator multiplies it by 8
    //                 (ref/src/ams_traf_gen_v3.pr.c:1155); the default is exponential (125).
    // data_rate_bps   both links; 155.52 Mbit/s is OC-3, the rate of the reference's ATM_OC3.
    // link_delay_s    both links' propagation delay.
    c.model.params = {{"call_start_s", 0.1},      {"interval_s", 0.01},   {"packet_bytes", 125.0},
                      {"data_rate_bps", 155.52e6}, {"link_delay_s", 1e-6}};
    // Four four-digit blocks of the decimals of pi, in order. Nothing in the scenario draws a
    // random number that reaches a compared statistic (the call control's one draw, a uniform
    // choice among ONE AAL client, ref/src/ams_atm_call_control.pr.c:615, always answers 0), so the seeds
    // prove reproducibility and estimate nothing; they are still not a ladder, so the lattice
    // gate of validate() has nothing to waive.
    c.seeds = {1415, 9265, 3589, 7932};
    // The call completes 43.7 us after 100 ms, and the generator sends at the completion plus
    // 10 ms, 20 ms, ...: the window's edges, 5 ms after 0 s and after 10 s, are 4.96 ms from the
    // nearest packet, and the window holds the call and exactly 990 packets.
    c.warmup_s = 0.005;
    c.duration_s = 10.005;
    c.partitions = 1;
    c.threads = 1;

    //  count:  an integer, equal or not.
    //  exact:  a sum of integers over the window, relative to the floating point of the division.
    //  tick:   a time or a delay. Every delay of this kernel is a whole picosecond, the reference's
    //          a double, so each delay of the chain behind one of these numbers can differ by up
    //          to a picosecond; the call's signalling and a packet's three cells are a few dozen
    //          such delays. A hundred picoseconds is that bound; the capture says what it is.
    const EquivalenceBand count{.absolute = 0.5, .relative = 0.0};
    const EquivalenceBand exact{.absolute = 0.0, .relative = 1e-12};
    const EquivalenceBand tick{.absolute = 1e-10, .relative = 0.0};
    const std::string why =
        "No closed form: the reference's signalling (SSCOP and the UNI call states) and its cell "
        "scheduling decide it, and a constant of the scenario is not derived for it here. The "
        "capture is its reference.";
    const auto timed = [&why](StatTarget t) {
        t.no_closed_form = true;
        t.comment = t.comment.empty() ? why : t.comment + " " + why;
        return t;
    };
    // Not a time, and still no closed form: a size the reference's packet kernel decides.
    const auto no_closed = [](StatTarget t) {
        t.no_closed_form = true;
        t.comment += " No closed form: the capture is its reference.";
        return t;
    };
    c.stats = {
        // ---- the call ----
        timed(stat("src.ATM_call_control", "ATM.Call Setup Time (sec)", Reduction::Mean, "call setup time", "s",
                   tick, "...src.ATM_call_control.ATM.Call Setup Time (sec)",
                   "Written once, at CONNECT (ref/src/ams_atm_call_control.pr.c:2419): 43.705473 us here.")),
        stat("src.ATM_call_control", "ATM.Call Blocking Ratio (%)", Reduction::Mean, "call blocking ratio", "%",
             EquivalenceBand{.absolute = 1e-12, .relative = 0.0},
             "...src.ATM_call_control.ATM.Call Blocking Ratio (%)",
             "Written once, beside the setup time: 0, the call was not blocked."),
        // ---- the first packet ----
        timed(stat("dst.traf_sink", "ATM.Throughput (pkts)", Reduction::FirstTime,
                   "first packet at the destination", "s", tick, "...dst.traf_sink.ATM.Throughput (pkts)",
                   "The instant the sink took the first packet (ref/src/ams_traf_sink_v3.pr.c:252): the call's "
                   "completion, the generator's first interarrival, the three cells' crossing and "
                   "the AAL's 10 ns reassembly delay (ref/src/ams_aal5_conn_v3.pr.c:1066).")),
        // ---- the counts ----
        stat("src.traf_src", "ATM.Load (bits)", Reduction::SumPerTime, "offered load", "bit/s", exact,
             "...src.traf_src.ATM.Load (bits)", "990 packets of 1000 bits in the 10 s window."),
        stat("dst.traf_sink", "ATM.Throughput (pkts)", Reduction::Count, "packets delivered", "packet", count,
             "...dst.traf_sink.ATM.Throughput (pkts)", "Every packet sent in the window arrives in it."),
        stat("dst.traf_sink", "ATM.Throughput (bits)", Reduction::SumPerTime, "throughput", "bit/s", exact,
             "...dst.traf_sink.ATM.Throughput (bits)", ""),
        stat("dst.ATM_layer", "ATM.UBR Cell Delay (sec)", Reduction::Count, "cells delivered", "cell", count,
             "...dst.ATM_layer.ATM.UBR Cell Delay (sec)",
             "Three cells a packet: 125 bytes and the 8-byte AAL5 trailer are 133, three 48-byte "
             "payloads. The one VC is the class's only one, so the class statistic is the VC's."),
        // ---- the VC's own statistics (finding K122) ----
        // The reference keeps no per-VC delay: its ATM VC group is load, throughput and
        // utilization (atm/ams_atm_layer_v3.pr.m), and the cell delay is per class, which on this
        // one-VC network is the VC's. The data VC is dimension 0 at both ends: the signalling
        // channel takes none. The reference names the vector by the annotation
        // ref/src/ams_atm_support_v3.ex.c:5733-5735 composes, and a pattern ending in `...` cannot
        // reach inside the last name item, where the annotation sits (hierarchical_match), so the
        // patterns carry it whole, as the capture of 2026-12-25 named it (NLAChdr-try.txt, batch 4).
        stat("src.ATM_layer", "ATM VC.Load (cells) [0]", Reduction::SumPerTime, "VC load", "cell/s", exact,
             "...src.ATM_layer.ATM VC.Load (cells) <[SVC (UBR / VPI : 0 / VCI : 0 / Call# : 0)] net_src --> net_dst>",
             "One sample of 1 per cell the source's layer sends on the VC (ref/src/ams_atm_support_v3.ex.c:5934, :5980): "
             "2970 cells in the 10 s window."),
        stat("dst.ATM_layer", "ATM VC.Throughput (cells) [0]", Reduction::SumPerTime, "VC throughput", "cell/s",
             exact, "...dst.ATM_layer.ATM VC.Throughput (cells) <[SVC (UBR / VPI : 0 / VCI : 0 / Call# : 0)] net_dst <-- net_src>",
             "One sample of 1 per cell the destination's layer takes off the VC."),
        no_closed(stat("dst.ATM_layer", "ATM VC.Throughput (bits) [0]", Reduction::SumPerTime, "VC throughput",
                       "bit/s", exact, "...dst.ATM_layer.ATM VC.Throughput (bits) <[SVC (UBR / VPI : 0 / VCI : 0 / Call# : 0)] net_dst <-- net_src>",
                       "op_pk_total_size_get of each cell (ref/src/ams_atm_support_v3.ex.c:5881). Ours is 808 bits "
                       "a cell: the 40-bit header, the 384-bit segment the layer puts in `payload` "
                       "(ref/src/ams_atm_layer_v3.pr.c:1417) and the 384-bit `payload_bits` the format declares "
                       "set. A 53-byte cell is 424. Which the reference's kernel charges is what this "
                       "number settles.")),
        // ---- the delays ----
        timed(stat("dst.AAL", "ATM.AAL5 Delay (sec)", Reduction::Mean, "AAL5 PDU delay, mean", "s", tick,
                   "...dst.AAL.ATM.AAL5 Delay (sec)",
                   "From the source AAL's segmentation to the reassembly. Not one value: it moves by "
                   "0.206 us from one packet to the next and falls back by a cell time every 13 to "
                   "14 packets, 10 ms being 3667.92 cell times of 424 bits at 155.52 Mbit/s.")),
        timed(stat("dst.AAL", "ATM.AAL5 Delay (sec)", Reduction::Min, "AAL5 PDU delay, smallest", "s", tick,
                   "...dst.AAL.ATM.AAL5 Delay (sec)", "")),
        timed(stat("dst.AAL", "ATM.AAL5 Delay (sec)", Reduction::Max, "AAL5 PDU delay, largest", "s", tick,
                   "...dst.AAL.ATM.AAL5 Delay (sec)", "")),
        timed(stat("dst.ATM_layer", "ATM.UBR Cell Delay (sec)", Reduction::Mean, "cell delay, mean", "s", tick,
                   "...dst.ATM_layer.ATM.UBR Cell Delay (sec)",
                   "From the source ATM layer to the destination's, per cell.")),
        timed(stat("dst.ATM_layer", "ATM.UBR Cell Delay (sec)", Reduction::Min, "cell delay, smallest", "s", tick,
                   "...dst.ATM_layer.ATM.UBR Cell Delay (sec)", "")),
        timed(stat("dst.ATM_layer", "ATM.UBR Cell Delay (sec)", Reduction::Max, "cell delay, largest", "s", tick,
                   "...dst.ATM_layer.ATM.UBR Cell Delay (sec)", "")),
    };
    // The reference side: a scenario built by an EMA program over private copies (the plan is in
    // the case document, section 4). Not built yet, so there is no opnet.ref; these are the names
    // the plan gives it.
    c.opnet_scenario = "NLAC1";
    c.opnet_probe = "NLAC1";
    c.opnet_record_gstats = false;
    c.opnet_note =
        "Not captured yet. No ATM process model of the installation has ever been compiled (none "
        "has an object file), so the scenario has to run on private copies under the prefix NLAC: "
        "27 process models and 15 external files, the three node models pointed at them, a link "
        "model written from scratch with the installation's own dpt_txdel, dpt_propdel, "
        "error_zero_err and ecc_zero_err, the network NLAC1 and its probe list. The plan is section 4 "
        "of sim/validation/cases/atm-uni-svc-call.md. The six ATM simulation attributes are NOT "
        "given on the command line: each is read through ams_atm_sim_attr_cache.ex.c, which takes a "
        "compiled-in default when the attribute does not exist, and that default is what this "
        "product's run takes too.";
    return c;
}

}  // namespace netlab::validate
