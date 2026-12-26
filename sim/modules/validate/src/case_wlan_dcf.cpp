#include "case_wlan_dcf.hpp"

#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "netlab/kernel/event.hpp"
#include "netlab/process/module.hpp"
#include "netlab/refport/ref_process.hpp"
#include "netlab/wireless/builder.hpp"
#include "netlab/wireless/constants.hpp"
#include "netlab/wireless/medium.hpp"

namespace netlab::validate {
namespace {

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

Result<RunOutcome> finish_run(process::Network& net, const RunRequest& rq);

}  // namespace

// ---- the builder -----------------------------------------------------------------------------
Result<RunOutcome> run_wlan_dcf_two_station(const RunRequest& rq) {
    const ValidationCase& c = *rq.kase;
    const double distance = param_or(c.model.params, "distance_m", 10.0);
    const double rate = param_or(c.model.params, "data_rate_bps", 11e6);
    const double payload = param_or(c.model.params, "payload_bits", 1000.0);
    const double interval = param_or(c.model.params, "interval_s", 0.01);
    const double start = param_or(c.model.params, "start_s", 0.1);
    const double buffer = param_or(c.model.params, "buffer_bits", 256000.0);
    if (!(distance > 0 && rate > 0 && payload > 0 && interval > 0 && start >= 0 && buffer > 0))
        return fail(Errc::InvalidArgument,
                    "the two-station WLAN case needs positive distance_m, data_rate_bps, payload_bits, "
                    "interval_s and buffer_bits and a non-negative start_s");

    // The shared wireless state MUST outlive the network: every model holds a pointer into it for
    // the length of the run, so it is declared first and destroyed last.
    auto shared = std::make_unique<wireless::WirelessShared>();
    process::Network net({.seed = rq.seed, .partitions = rq.partitions == 0 ? 1u : rq.partitions,
                          .threads = rq.threads});
    wireless::WlanBuilder b(net, *shared);

    char ia[64], pk[64];
    std::snprintf(ia, sizeof ia, "constant (%.17g)", interval);
    std::snprintf(pk, sizeof pk, "constant (%.17g)", payload);

    // The reference's WLAN parameters at the model's own defaults (they are not set on that side
    // at all): Direct Sequence, 11 Mbit/s, channel 1 by automatic assignment (2401 MHz, 22 MHz -
    // printed by the reference's own channel-match stage in the capture), 0.005 W, -95 dBm, no
    // RTS, no fragmentation, retry limits 7 and 4, a 256000-bit buffer, no access point.
    wireless::StationOptions base;
    base.phy = wireless::PhyType::DsssLong;
    base.data_rate_bps = rate;
    base.channel = 1;
    base.buffer_bits = static_cast<std::uint64_t>(buffer);
    base.interarrival = ia;
    base.packet_size = pk;
    base.with_traffic_stack = true;

    wireless::StationOptions oa = base;
    oa.address = 1;
    oa.traffic_destination = 2;
    oa.start_time = start;
    oa.position = wireless::Position{0.0, 0.0, 0.0};
    wireless::StationOptions ob = base;
    ob.address = 2;
    ob.traffic_destination = 1;
    // Present and idle: `b`'s generator is the reference's default, which never starts.
    ob.start_time = c.duration_s * 10.0 + 1.0;
    ob.position = wireless::Position{distance, 0.0, 0.0};
    (void)b.add_station("a", oa);
    (void)b.add_station("b", ob);

    return finish_run(net, rq);
}

namespace {
Result<RunOutcome> finish_run(process::Network& net, const RunRequest& rq) {
    const ValidationCase& c = *rq.kase;
    if (auto r = net.run_until(SimTime::from_seconds(c.duration_s)); !r)
        return fail(Errc::Run, "the two-station WLAN run was refused by the engine");
    const auto errors = net.errors();
    if (!errors.empty())
        return fail(Errc::Run, "the two-station WLAN run reported an error: " + errors.front().message);
    // The reference's MAC ends a run it cannot continue with op_sim_end (wlan_support.ex.c:1264,
    // wlan_error_print) and no error: a run that stopped early measured something else.
    if (net.sim_ended() && net.end_time() < SimTime::from_seconds(c.duration_s))
        return fail(Errc::Run, "the two-station WLAN run ended at " + std::to_string(net.end_time().seconds()) +
                                   " s: " + net.end_message());

    auto w = make_run_writer(rq);
    if (!w) return std::unexpected(w.error());
    if (auto r = net.write_results(*w); !r) return fail(Errc::Io, "writing results failed: " + r.error().message);
    if (auto r = w->close(); !r) return fail(Errc::Io, "closing the run directory failed: " + r.error().message);
    RunOutcome out;
    out.seed = rq.seed;
    out.dir = rq.out_dir;
    out.events = net.sim().events_executed();
    // Every radio node shares the medium's partition (WlanBuilder puts it there whatever is asked
    // for), so the model occupies exactly one.
    out.partitions = 1;
    out.threads = rq.threads == 0 ? 1u : rq.threads;
    return out;
}
}  // namespace

Result<RunOutcome> run_wlan_dcf_two_station_refmac(const RunRequest& rq) {
    const ValidationCase& c = *rq.kase;
    const double distance = param_or(c.model.params, "distance_m", 10.0);
    const double payload = param_or(c.model.params, "payload_bits", 1000.0);
    const double interval = param_or(c.model.params, "interval_s", 0.01);
    const double start = param_or(c.model.params, "start_s", 0.1);
    if (!(distance > 0 && payload > 0 && interval > 0 && start >= 0))
        return fail(Errc::InvalidArgument,
                    "the two-station reference-MAC case needs positive distance_m, payload_bits and interval_s "
                    "and a non-negative start_s");
    auto shared = std::make_unique<wireless::WirelessShared>();
    // The reference's MAC sends its ACK at 1 Mbit/s and says so only in the frame's `Tx Data Rate`
    // field, so the pipeline's txdel and ber are the reference's WLAN ones, which read it
    // (finding K113): without them the ACK takes 27.6 us on the air instead of 304.
    if (auto r = shared->pipeline().replace(wireless::StageId::TxDel, refport::wlan_txdel_stage()); !r)
        return fail(Errc::Run, "installing the reference's wlan_txdel failed: " + r.error());
    if (auto r = shared->pipeline().replace(wireless::StageId::Ber, refport::wlan_ber_stage()); !r)
        return fail(Errc::Run, "installing the reference's wlan_ber failed: " + r.error());
    process::Network net({.seed = rq.seed, .partitions = rq.partitions == 0 ? 1u : rq.partitions,
                          .threads = rq.threads});
    // The reference's packet formats before the wireless module's: wireless registers its own
    // `wlan_mac` and `wlan_control` only when the name is free, and the reference MAC writes the
    // reference's.
    if (auto r = refport::register_wlan_formats(net.formats()); !r)
        return fail(Errc::Run, "registering the reference's WLAN formats failed: " + r.error().message);
    if (auto r = refport::register_ref_models(net.models()); !r)
        return fail(Errc::Run, "registering the reference's process models failed");
    // The three the capture was run with (opnet_sim_attrs of `wlan-dcf-two-station`). The MAC
    // reads the beacon count (wlan_mac.pr.c:1004), whose "Periodic" is -1 (wlan_support.h:184); the
    // other two configure the reference's pipeline stages, which are not the ones that run here.
    net.set_sim_attr("WLAN Beacon Transmission Count", process::AttrValue{std::int64_t{-1}});
    net.set_sim_attr("Closure Method (non-TMM)", process::AttrValue{std::string("No Occlusion")});
    net.set_sim_attr("WLAN Transmission Candidacy", process::AttrValue{std::string("Objects Across Entire Network")});
    wireless::WlanBuilder b(net, *shared);

    char ia[64], pk[64];
    std::snprintf(ia, sizeof ia, "constant (%.17g)", interval);
    std::snprintf(pk, sizeof pk, "constant (%.17g)", payload);
    // Every `Wireless LAN Parameters` field at the dispatcher's declared default
    // (ref/src/wlan_dispatch.pr.c's .pr.m, src/ref_prm_defaults.inc), which is the capture's: the
    // radio is told the same 11 Mbit/s and channel 1 as the other case's.
    wireless::StationOptions base;
    base.phy = wireless::PhyType::DsssLong;
    base.data_rate_bps = 11e6;
    base.channel = 1;
    base.interarrival = ia;
    base.packet_size = pk;
    base.reference_layout = wireless::StationOptions::ReferenceLayout{
        .mac = "wlan_dispatch", .interface = "ref:wlan_mac_interface", .source = "simple_source", .sink = "sink"};
    wireless::StationOptions oa = base;
    oa.address = 1;
    oa.start_time = start;
    oa.position = wireless::Position{0.0, 0.0, 0.0};
    wireless::StationOptions ob = base;
    ob.address = 2;
    ob.start_time = c.duration_s * 10.0 + 1.0;
    ob.position = wireless::Position{distance, 0.0, 0.0};
    const auto a = b.add_station("a", oa);
    const auto bb = b.add_station("b", ob);
    net.set_attr(a.mac_if, "Destination Address", process::AttrValue{std::int64_t{2}});
    net.set_attr(bb.mac_if, "Destination Address", process::AttrValue{std::int64_t{1}});
    return finish_run(net, rq);
}

// ---- the side-by-side grid ------------------------------------------------------------------
// The two builders above with the station list as a parameter. Every setting not named here is
// the one the builder above uses, in the same order.
Result<std::vector<wireless::StationNode>> build_wlan_grid_native(process::Network& net,
                                                                  wireless::WirelessShared& shared,
                                                                  const WlanGridScenario& s) {
    if (s.stations.empty()) return fail(Errc::InvalidArgument, "the WLAN grid needs at least one station");
    wireless::WlanBuilder b(net, shared);
    wireless::StationOptions base;
    base.phy = wireless::PhyType::DsssLong;
    base.data_rate_bps = 11e6;
    base.channel = 1;
    base.buffer_bits = s.buffer_bits;
    base.packet_size = s.packet_size;
    base.with_traffic_stack = true;
    std::vector<wireless::StationNode> out;
    for (const auto& st : s.stations) {
        wireless::StationOptions o = base;
        o.address = st.address;
        o.traffic_destination = st.destination;
        o.interarrival = st.interarrival;
        o.start_time = st.start_s;
        o.position = wireless::Position{st.x_m, 0.0, 0.0};
        out.push_back(b.add_station(st.name, o));
    }
    return out;
}

Result<std::vector<wireless::StationNode>> build_wlan_grid_refmac(process::Network& net,
                                                                  wireless::WirelessShared& shared,
                                                                  const WlanGridScenario& s) {
    if (s.stations.empty()) return fail(Errc::InvalidArgument, "the WLAN grid needs at least one station");
    if (s.buffer_bits != 256000)
        return fail(Errc::InvalidArgument, "the reference MAC's grid runs at its declared 256000-bit buffer");
    if (auto r = shared.pipeline().replace(wireless::StageId::TxDel, refport::wlan_txdel_stage()); !r)
        return fail(Errc::Run, "installing the reference's wlan_txdel failed: " + r.error());
    if (auto r = shared.pipeline().replace(wireless::StageId::Ber, refport::wlan_ber_stage()); !r)
        return fail(Errc::Run, "installing the reference's wlan_ber failed: " + r.error());
    if (auto r = refport::register_wlan_formats(net.formats()); !r)
        return fail(Errc::Run, "registering the reference's WLAN formats failed: " + r.error().message);
    if (auto r = refport::register_ref_models(net.models()); !r)
        return fail(Errc::Run, "registering the reference's process models failed");
    net.set_sim_attr("WLAN Beacon Transmission Count", process::AttrValue{std::int64_t{-1}});
    net.set_sim_attr("Closure Method (non-TMM)", process::AttrValue{std::string("No Occlusion")});
    net.set_sim_attr("WLAN Transmission Candidacy", process::AttrValue{std::string("Objects Across Entire Network")});
    wireless::WlanBuilder b(net, shared);
    wireless::StationOptions base;
    base.phy = wireless::PhyType::DsssLong;
    base.data_rate_bps = 11e6;
    base.channel = 1;
    base.packet_size = s.packet_size;
    base.reference_layout = wireless::StationOptions::ReferenceLayout{
        .mac = "wlan_dispatch", .interface = "ref:wlan_mac_interface", .source = "simple_source", .sink = "sink"};
    std::vector<wireless::StationNode> out;
    for (const auto& st : s.stations) {
        wireless::StationOptions o = base;
        o.address = st.address;
        o.interarrival = st.interarrival;
        o.start_time = st.start_s;
        o.position = wireless::Position{st.x_m, 0.0, 0.0};
        out.push_back(b.add_station(st.name, o));
    }
    for (std::size_t i = 0; i < out.size(); ++i)
        net.set_attr(out[i].mac_if, "Destination Address", process::AttrValue{s.stations[i].destination});
    return out;
}

// ---- the case --------------------------------------------------------------------------------
ValidationCase wlan_dcf_two_station() {
    ValidationCase c;
    c.id = "wlan-dcf-two-station";
    c.title = "Two WLAN stations, no access point: DCF on a clean channel";
    c.description =
        "Two 802.11b stations ten metres apart on one channel and no access point, built through "
        "WlanBuilder out of the wireless module's own process models. Station `a` sends one "
        "1000-bit MSDU every 10 ms to station `b` at 11 Mbit/s from t = 0.1 s; `b` only "
        "acknowledges. Nothing contends, so every number but the rare bit error is a constant: the "
        "frame is 3336 bits on the air (1000 + a 224-bit header + the 192 us long preamble counted "
        "at 11 Mbit/s), the ACK 304 bits at 1 Mbit/s, the crossing 33.3 ns. The reference's "
        "cck_11 curve ends at 5.6e-9 and is held there, so about one frame in 53 000 carries a bit "
        "error on either side, which is what the seed-dependent statistics measure. The reference "
        "side is twenty runs of the reference simulator's own wlan_station_adv node model, "
        "captured 2026-12-23.";
    c.model.kind = ModelKind::Builtin;
    c.model.builder = "wlan-dcf-two-station";
    c.model.params = {{"distance_m", 10.0}, {"data_rate_bps", 11e6}, {"payload_bits", 1000.0},
                      {"interval_s", 0.01}, {"start_s", 0.1},        {"buffer_bits", 256000.0}};
    // Twenty four-digit blocks of the decimals of pi, in order (1415 9265 3589 7932 ...; the
    // seventeenth and twentieth blocks are 0781 and 0899). No four of them are in arithmetic
    // progression.
    c.seeds = {1415, 9265, 3589, 7932, 3846, 2643, 3832, 7950, 2884, 1971,
               6939, 9375, 1058, 2097, 4944, 5923, 781,  6406, 2862, 899};
    // The window edges sit half a millisecond off the 10 ms arrival grid, so no sample of either
    // simulator lies on an edge: 9000 arrivals, at 10.01 ... 100.00 s.
    c.warmup_s = 10.005;
    c.duration_s = 100.005;
    c.partitions = 1;
    c.threads = 1;

    // Three bands, each stated once.
    //  exact: a quantity nothing random touches. 1e-9 relative is a thousand times our kernel's
    //         picosecond against the 303 us frame, and far below anything a model change moves.
    //  rare:  a quantity a retransmission moves. One retransmission in a 9000-frame window moves
    //         the per-run value by about 1.1e-4 of itself, and the table's floor makes that happen
    //         in about one run in six; 1e-3 relative is ten such events in one run.
    //  retx:  retransmissions per frame, absolute. The table's floor implies 3336 x 5.6e-9 =
    //         1.9e-5; the band is five times that.
    const EquivalenceBand exact{.absolute = 0.0, .relative = 1e-9};
    const EquivalenceBand rare{.absolute = 0.0, .relative = 1e-3};
    const EquivalenceBand retx{.absolute = 1e-4, .relative = 0.0};
    const EquivalenceBand zero_s{.absolute = 1e-9, .relative = 0.0};
    //  tick:  a single time. Our kernel counts picoseconds and the reference keeps a double, and
    //         the delay is two terms (3336 / 11e6 s and 10 / 3.0e8 s), each rounded down to a whole
    //         picosecond here: 0.61 ps short of the reference's 303 306 060.61 ps. Two picoseconds.
    const EquivalenceBand tick{.absolute = 2e-12, .relative = 0.0};
    const std::string am = "a.wireless_lan_mac", bm = "b.wireless_lan_mac";
    const std::string pa = "...a.wireless_lan_mac.Wireless Lan.", pb = "...b.wireless_lan_mac.Wireless Lan.";
    const auto L = [](const char* n) { return std::string("Wireless Lan.") + n; };
    const auto G = [](const char* n) { return std::string("Wireless LAN.") + n; };
    c.stats = {
        // ---- the sender's MAC ----
        stat(am, L("Load (bits/sec)"), Reduction::SumPerTime, "a: offered load", "bit/s", exact,
             pa + "Load (bits/sec)", "100 MSDUs of 1000 bits a second."),
        stat(am, L("Load (packets/sec)"), Reduction::SumPerTime, "a: offered load", "packet/s", exact,
             pa + "Load (packets/sec)", ""),
        stat(am, L("Media Access Delay (sec)"), Reduction::Max, "a: media access delay, largest", "s", zero_s,
             pa + "Media Access Delay (sec)",
             "Zero on both sides: the statistic is written when the frame is handed to the "
             "transmitter for the FIRST time, and every MSDU arrives at an idle station."),
        stat(am, L("Retransmission Attempts (packets)"), Reduction::Mean, "a: retransmissions per frame", "1",
             retx, pa + "Retransmission Attempts (packets)",
             "Zero in most runs and 1/9000 or 2/9000 in the rest: the curve's floor at work."),
        stat(am, L("Queue Size (packets)"), Reduction::TimeAverage, "a: queue size, time average", "packet",
             rare, pa + "Queue Size (packets)",
             "1 from the arrival to the end of the ACK, 617.339 us in every 10 ms."),
        stat(am, L("Data Traffic Sent (bits/sec)"), Reduction::SumPerTime, "a: data sent", "bit/s", rare,
             pa + "Data Traffic Sent (bits/sec)",
             "Finding W41 (closed): the reference writes 3336 a frame, the preamble counted as "
             "bits at the frame's rate; ours wrote the 1224 bits of the MAC frame."),
        stat(am, L("Data Traffic Sent (packets/sec)"), Reduction::SumPerTime, "a: data frames sent", "frame/s",
             rare, pa + "Data Traffic Sent (packets/sec)", ""),
        stat(am, L("Control Traffic Rcvd (bits/sec)"), Reduction::SumPerTime, "a: control received", "bit/s",
             exact, pa + "Control Traffic Rcvd (bits/sec)",
             "Finding W42 (closed): the reference writes the ACK's 304 bits; ours wrote 3344, the "
             "ACK's air time counted at the channel's 11 Mbit/s and not at the 1 Mbit/s it was sent at."),
        stat(am, L("Control Traffic Rcvd (packets/sec)"), Reduction::SumPerTime, "a: ACKs received", "frame/s",
             exact, pa + "Control Traffic Rcvd (packets/sec)", ""),
        stat(am, L("Backoff Slots (slots)"), Reduction::CountPerTime, "a: backoffs armed", "1/s", rare,
             pa + "Backoff Slots (slots)",
             "Finding W40 (closed): the reference backs off for a contention window after every "
             "acknowledged frame, queue empty or not, and writes the statistic 100 times a second "
             "(mean 15.48 slots over the twenty runs); ours went straight to IDLE and wrote none."),
        stat(am, L("AP Connectivity"), Reduction::TimeAverage, "a: AP connectivity", "id", zero_s,
             pa + "AP Connectivity",
             "Finding W43 (closed): the reference writes -1 for a station of an ad-hoc BSS (and the "
             "BSS identifier for one of an infrastructure BSS); ours wrote 0 (and 1)."),
        // ---- the receiver's MAC ----
        stat(bm, L("Throughput (bits/sec)"), Reduction::SumPerTime, "b: throughput", "bit/s", exact,
             pb + "Throughput (bits/sec)", "Every MSDU is delivered, once."),
        stat(bm, L("Delay (sec)"), Reduction::Min, "b: MAC delay, smallest", "s", tick, pb + "Delay (sec)",
             "The delay of a frame that was not retransmitted: 3336 bits at 11 Mbit/s plus a "
             "10 m crossing at the reference's 3.0e8 m/s. The sharp one of the two delay lines."),
        stat(bm, L("Delay (sec)"), Reduction::Mean, "b: MAC delay, mean", "s", rare, pb + "Delay (sec)",
             "A retransmitted frame's delay is six to seven times the others'."),
        stat(bm, L("Data Traffic Rcvd (bits/sec)"), Reduction::SumPerTime, "b: data received", "bit/s", exact,
             pb + "Data Traffic Rcvd (bits/sec)",
             "The size agrees where the sent side's does not: a frame sent at the channel's own "
             "rate is charged its air time in bits, which is what the reference's packet carries. "
             "The COUNT was finding W47 (closed): exactly 100 frames a second in the reference, where "
             "a frame with a bit error is not counted and nothing else is ever repeated; ours lost "
             "ACKs judged by the 11 Mbit/s curve, and the frame sent again was counted twice."),
        stat(bm, L("Control Traffic Sent (bits/sec)"), Reduction::SumPerTime, "b: control sent", "bit/s", exact,
             pb + "Control Traffic Sent (bits/sec)",
             "Finding W41 (closed): 304 a frame in the reference; the 112 bits of the ACK here."),
        stat(bm, L("Control Traffic Sent (packets/sec)"), Reduction::SumPerTime, "b: ACKs sent", "frame/s",
             exact, pb + "Control Traffic Sent (packets/sec)",
             "Finding W47 (closed): exactly 100 a second in all twenty reference runs. Ours judged "
             "an ACK by the 11 Mbit/s curve and its 5.6e-9 floor although it is sent at 1 Mbit/s, "
             "where the reference's curve is exactly zero, and lost five of 180 005; it now reads "
             "the rate the frame carries."),
        // ---- the global statistics ----
        stat("(global)", G("Delay (sec)"), Reduction::Mean, "global: MAC delay, mean", "s", rare,
             "Wireless LAN.Delay (sec)", ""),
        stat("(global)", G("Throughput (bits/sec)"), Reduction::SumPerTime, "global: throughput", "bit/s", exact,
             "Wireless LAN.Throughput (bits/sec)", ""),
        stat("(global)", G("Load (bits/sec)"), Reduction::SumPerTime, "global: load", "bit/s", exact,
             "Wireless LAN.Load (bits/sec)", ""),
        stat("(global)", G("Network Load (bits/sec)"), Reduction::SumPerTime, "global: network load", "bit/s",
             exact, "Wireless LAN.Network Load (bits/sec) <lan>",
             "The eighth, dimensioned global of finding W12. The reference labels the ad-hoc BSS's "
             "series with the subnet's name."),
        stat("(global)", G("Media Access Delay (sec)"), Reduction::Max, "global: media access delay, largest",
             "s", zero_s, "Wireless LAN.Media Access Delay (sec)", ""),
        stat("(global)", G("Retransmission Attempts (packets)"), Reduction::Mean,
             "global: retransmissions per frame", "1", retx, "Wireless LAN.Retransmission Attempts (packets)", ""),
        // ---- the radio ----
        stat("b.ra_rx", "radio receiver.received power (W)", Reduction::Max, "b: received power", "W",
             // The converter prints 17 DECIMAL PLACES, not 17 digits: 4.89821878e-09 is all it
             // gives of this number, a quantum of 2e-9 of it.
             EquivalenceBand{.absolute = 0.0, .relative = 1e-8},
             "...b.wlan_port_rx0.channel [0].radio receiver.received power (W)",
             "0.005 W over 10 m of free space at the channel's centre, 2412 MHz: 4.898e-9 W."),
        stat("b.ra_rx", "radio receiver.signal/noise ratio (dB)", Reduction::Mean, "b: SNR", "dB",
             EquivalenceBand{.absolute = 1e-6, .relative = 0.0},
             "...b.wlan_port_rx0.channel [0].radio receiver.signal/noise ratio (dB)",
             "47.4565 dB on every frame: thermal noise at the reference's defaults over 22 MHz."),
        stat("b.ra_rx", "radio receiver.busy", Reduction::TimeAverage, "b: receiver busy", "fraction", rare,
             "...b.wlan_port_rx0.channel [0].radio receiver.busy", "The data frames' air time."),
        stat("a.ra_rx", "radio receiver.busy", Reduction::TimeAverage, "a: receiver busy", "fraction", rare,
             "...a.wlan_port_rx0.channel [0].radio receiver.busy", "The ACKs' air time, 304 us each."),
        stat("a.ra_tx", "radio transmitter.busy", Reduction::TimeAverage, "a: transmitter busy", "fraction", rare,
             "...a.wlan_port_tx0.channel [0].radio transmitter.busy", ""),
        stat("b.ra_tx", "radio transmitter.busy", Reduction::TimeAverage, "b: transmitter busy", "fraction", rare,
             "...b.wlan_port_tx0.channel [0].radio transmitter.busy", ""),
    };
    // Ten of the twenty-nine are moved by a retransmission, and say so in the case definition as
    // well as in analytic.ref's `no-closed-form` line.
    const std::string why =
        "No closed form: a retransmission moves it, and the curve's floor puts one in about one "
        "9000-frame window in six. The expectation has a closed form; a run's value does not.";
    const auto moved = [](const StatKey& k) {
        const bool mean = k.reduction == Reduction::Mean;
        if (k.name == "Wireless Lan.Delay (sec)" || k.name == "Wireless LAN.Delay (sec)") return mean;
        if (k.name.ends_with("Retransmission Attempts (packets)")) return true;
        if (k.owner == "a.wireless_lan_mac")
            return k.name == "Wireless Lan.Queue Size (packets)" || k.name == "Wireless Lan.Backoff Slots (slots)" ||
                   k.name == "Wireless Lan.Data Traffic Sent (bits/sec)" ||
                   k.name == "Wireless Lan.Data Traffic Sent (packets/sec)";
        return (k.owner == "b.ra_rx" && k.name == "radio receiver.busy") || k.owner == "a.ra_tx";
    };
    for (auto& t : c.stats) {
        if (!moved(t.key)) continue;
        t.no_closed_form = true;
        t.comment = t.comment.empty() ? why : t.comment + " " + why;
    }
    c.opnet_scenario = "NLWD2";
    c.opnet_probe = "NLWD2";
    c.opnet_record_gstats = false;
    // The WLAN models' simulation attributes do not exist in a batch run unless they are given on
    // the command line, and without the first of them the default closure stage falls back to an
    // earth line-of-sight test under which two stations at altitude 0 never hear each other.
    c.opnet_sim_attrs = {{"Closure Method (non-TMM)", "No Occlusion"},
                         {"WLAN Transmission Candidacy", "Objects Across Entire Network"},
                         {"WLAN Beacon Transmission Count", "Periodic"}};
    c.opnet_note =
        "The reference scenario is built by an EMA program, `NLWDmk.em.c` (kept with the probe "
        "under sim/tools/opnet/probes/wlan-dcf-two-station/). No WLAN model of the installation "
        "had ever been compiled, and a model compiled where it lies would be a write to the "
        "installation; the program therefore writes private copies of the five process models, "
        "the node model, the nine wlan_* pipeline stages and wlan_support into the user model "
        "directory under the prefix NLWD, changed in nothing but the names they refer to each "
        "other by (and, for the sink, the one transition the installation's own copy is damaged "
        "in). The installation's listing - 13 101 lines of name, size and write time - is "
        "byte-identical before and after every run of the capture. The runs use `-kernel_type "
        "development`, the kernel the installed dependencies are compiled for.";
    return c;
}

// ---- the same scenario, the reference's own MAC -----------------------------------------------
ValidationCase wlan_dcf_two_station_refmac() {
    ValidationCase c = wlan_dcf_two_station();
    c.id = "wlan-dcf-two-station-refmac";
    c.title = "Two WLAN stations, no access point: the reference's own MAC in this kernel";
    c.description =
        "The scenario of wlan-dcf-two-station, compared against that case's capture, with the "
        "reference's own MAC in place of the wireless module's: the reference's wlan_dispatch, "
        "which creates the reference's wlan_mac by name, and the reference's wlan_mac_interface, "
        "verbatim in sim/modules/refport, in the reference's wlan_station_adv node layout, over "
        "this product's radio medium and pipeline. Read beside the other case it separates what "
        "the kernel and the pipeline do from what the MAC does: a statistic both of ours get wrong "
        "is not the MAC's. It needs the reference's order of one instant, which is "
        "this kernel's since finding K72 closed.";
    c.model.builder = "wlan-dcf-two-station-refmac";
    c.reference_case = "wlan-dcf-two-station";
    // The capture is the other case's; this one cannot make one (capture_reference refuses it).
    c.opnet_scenario.clear();
    c.opnet_probe.clear();
    c.opnet_sim_attrs.clear();
    c.opnet_note = "No capture of its own: it is compared against wlan-dcf-two-station's opnet.ref, "
                   "and that case's note says how the capture was made.";
    // The other case's comments describe the wireless module's MAC; what this one measured is said
    // per statistic below, where it differs.
    for (auto& t : c.stats) {
        if (t.comment.find("finding W4") == std::string::npos) continue;
        // Keep the reason a statistic has no closed form, which is the scenario's, not the MAC's.
        const auto why = t.comment.find("No closed form:");
        t.comment = why == std::string::npos ? std::string() : t.comment.substr(why);
    }
    for (auto& t : c.stats) {
        if (t.key.name != "Wireless LAN.Network Load (bits/sec)") continue;
        // The reference's MAC registers it through oms_dim_stat_support as dimension 0 of the
        // 8 wlan_dispatch.pr.m declares, one per BSS (wlan_mac.pr.c:1416), and annotates the
        // dimension with the subnet's name (:6805-6824). This product's results name a dimension
        // by its index, " [0]", and not by its annotation (finding K114); the wireless module's
        // MAC writes the statistic undimensioned, which is why the other case needs no alias.
        t.results_name = "Wireless LAN.Network Load (bits/sec) [0]";
        t.comment = "Dimension 0 of 8, the one BSS; read under this product's name for a dimension, "
                    "finding K114.";
    }
    return c;
}

}  // namespace netlab::validate
