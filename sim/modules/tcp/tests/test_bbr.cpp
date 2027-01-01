// BBRv1 behind the congestion-control hook (issue #298), ported from Linux tcp_bbr.c
// (src/cc_bbr.cpp carries the provenance), with pacing in the sender. The first cases are
// ns-3's src/internet/test/tcp-bbr-test.cc (ns-3.46, GPL-2.0-only, Vivek Jain, Viyom Mittal,
// Mohit P. Tahiliani; ~/.cache/import-survey/ns-3.46/) re-asserted with Linux's constants; the
// rest drive the whole connection on the dumbbell of tests/dumbbell.hpp.
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>

#include "dumbbell.hpp"
#include "netlab/rng/generator.hpp"
#include "netlab/tcp/cc.hpp"

using namespace netlab;
using namespace netlab::tcp;
using namespace netlab::tcp::testing;
using namespace netlab::process;

namespace {

constexpr std::uint32_t kUnit = 256;  // BBR_UNIT
constexpr std::uint32_t kHighGain = kUnit * 2885 / 1000 + 1;  // 739
constexpr std::uint32_t kDrainGain = kUnit * 1000 / 2885;     // 88

DumbbellOpts bbr_opts(bool sack = true) {
    DumbbellOpts o;
    const std::string sk = sack ? "Enabled" : "Disabled";
    o.sender_attrs = {{"TCP Parameters.Congestion Control Algorithm", AttrValue{std::string("BBR")}},
                      {"TCP Parameters.Fast Retransmit", AttrValue{std::string("Enabled")}},
                      {"TCP Parameters.Fast Recovery", AttrValue{std::string("New Reno")}},
                      {"TCP Parameters.Selective ACK (SACK)", AttrValue{sk}},
                      {"TCP Parameters.Slow-Start Initial Count", AttrValue{std::int64_t{10}}}};
    o.receiver_attrs = {{"TCP Parameters.Selective ACK (SACK)", AttrValue{sk}}};
    return o;
}

std::vector<std::pair<double, double>> series(const Dumbbell& d, int flow, const std::string& name) {
    return sender_series(d, flow, name);
}

}  // namespace

TEST_CASE("BBR (ns-3 tcp-bbr-test): BBR must turn pacing on, and keeps it on") {
    // ns-3's TcpBbrPacingEnableTest, both cases: whatever the socket said, BBR paces. Linux's
    // form is `bbr_init` setting SK_PACING_NEEDED; ours is `needs_pacing()`, which the
    // connection honours whatever the `Pacing` attribute says.
    auto ops = cc::make_congestion_ops(cc::Algorithm::bbr);
    CHECK(ops->needs_pacing());
    CHECK(ops->has_cong_control());
    CHECK_FALSE(cc::make_congestion_ops(cc::Algorithm::reference)->needs_pacing());
    CHECK_FALSE(cc::make_congestion_ops(cc::Algorithm::cubic)->has_cong_control());
}

TEST_CASE("BBR (ns-3 tcp-bbr-test): each mode sets its pacing and cwnd gains") {
    // ns-3's TcpBbrCheckGainValuesTest with HighGain = 4: STARTUP 4/4, DRAIN 1/4 and 4,
    // PROBE_BW 1.25 (with its random stream 4) and 2, PROBE_RTT 1 and 1. Linux has no HighGain
    // attribute: bbr_high_gain is 2885/1000 in 1/256 (739), the drain gain its reciprocal (88),
    // and the PROBE_BW phase is drawn from {0, 2, ..., 7} (`CYCLE_LEN - 1 - rand(7)`, then one
    // advance), so its pacing gain is 5/4 or 1, never the 3/4 of phase 1.
    cc::Sock sk;
    sk.mss = 1460;
    sk.cwnd = 10 * 1460;
    sk.ssthresh = 0x7fffffff;
    rng::Rng rng(7);
    sk.rng = &rng;
    auto ops = cc::make_congestion_ops(cc::Algorithm::bbr);
    ops->init(sk);
    struct Want {
        cc::BbrMode m;
        std::uint32_t pacing, cwnd;
    };
    for (const Want w : {Want{cc::BbrMode::startup, kHighGain, kHighGain}, Want{cc::BbrMode::drain, kDrainGain, kHighGain},
                         Want{cc::BbrMode::probe_rtt, kUnit, kUnit}}) {
        cc::bbr_enter_mode_for_test(*ops, sk, w.m);
        const auto p = *cc::bbr_probe_for_test(*ops);
        CHECK(p.mode == w.m);
        CHECK(p.pacing_gain == w.pacing);
        CHECK(p.cwnd_gain == w.cwnd);
    }
    std::set<std::uint32_t> phases;
    for (int i = 0; i < 400; ++i) {
        cc::bbr_enter_mode_for_test(*ops, sk, cc::BbrMode::probe_bw);
        const auto p = *cc::bbr_probe_for_test(*ops);
        CHECK(p.mode == cc::BbrMode::probe_bw);
        CHECK(p.cwnd_gain == 2 * kUnit);
        CHECK((p.pacing_gain == kUnit * 5 / 4 || p.pacing_gain == kUnit));
        phases.insert(p.cycle_idx);
    }
    CHECK(phases == std::set<std::uint32_t>{0, 2, 3, 4, 5, 6, 7});
}

TEST_CASE("BBR: the initial pacing rate is high_gain * IW / RTT, Linux's integer arithmetic") {
    // bbr_init_pacing_rate_from_rtt with srtt_us = 42 ms << 3 and IW 10 of 1460 bytes:
    // bw = 10 * 2^24 / 42000 = 3994 (pkts/us << 24, truncated); rate = bw * 1460 * 739 >> 8,
    // * 990000 (1 % pacing margin), >> 24.
    cc::Sock sk;
    sk.mss = 1460;
    sk.cwnd = 10 * 1460;
    sk.srtt_us = 42000 << 3;
    auto ops = cc::make_congestion_ops(cc::Algorithm::bbr);
    ops->init(sk);
    const std::uint64_t bw = (std::uint64_t{10} << 24) / 42000;
    const std::uint64_t want = ((((bw * 1460) * kHighGain) >> 8) * 990000) >> 24;
    CHECK(sk.pacing_rate == want);
    CHECK(sk.pacing_rate == 993300);  // bytes per second, ~2.885 * 10 * 1460 / 42 ms * 0.99
    CHECK(sk.ssthresh == 0x7fffffffu);  // TCP_INFINITE_SSTHRESH (capped to bytes)
}

TEST_CASE("BBR on the dumbbell: STARTUP, DRAIN, then the PROBE_BW gain cycle at the bottleneck rate") {
    DumbbellOpts o = bbr_opts();
    o.stop = sec(30);
    auto d = make_dumbbell(o);
    REQUIRE(d->b->run(o.stop));
    CHECK(d->b->net().errors().empty());
    const FlowSummary f = summarise(*d, 0, 10, 30);
    const auto mode = series(*d, 0, "TCP Connection.BBR Mode");
    const auto gain = series(*d, 0, "TCP Connection.BBR Pacing Gain");
    const auto bw = series(*d, 0, "TCP Connection.BBR Bottleneck Bandwidth (bits/sec)");
    const auto minrtt = series(*d, 0, "TCP Connection.BBR Min RTT (sec)");
    const auto pace = series(*d, 0, "TCP Connection.Pacing Rate (bits/sec)");
    double t_drain = -1, t_probe_bw = -1;
    int probe_rtts = 0;
    double prev_mode = -1;
    for (auto [t, m] : mode) {
        if (m == 1 && t_drain < 0) t_drain = t;
        if (m == 2 && t_probe_bw < 0) t_probe_bw = t;
        if (m == 3 && prev_mode != 3) ++probe_rtts;
        prev_mode = m;
    }
    // Phase starts with gain 1.25, in steady state.
    std::vector<double> up;
    double prev_gain = 0;
    for (auto [t, g] : gain) {
        if (t >= 10 && g == 1.25 && prev_gain != 1.25) up.push_back(t);
        prev_gain = g;
    }
    double cycle = 0;
    for (std::size_t k = 1; k < up.size(); ++k) cycle += up[k] - up[k - 1];
    cycle = up.size() > 1 ? cycle / static_cast<double>(up.size() - 1) : 0;
    const double mean_pace = step_mean(pace, 10, 30);
    const double last_bw = bw.empty() ? 0 : bw.back().second;
    const double last_minrtt = minrtt.empty() ? 0 : minrtt.back().second;
    double rtt_sum = 0, rtt_n = 0;
    for (auto [t, r] : series(*d, 0, "TCP Connection.RTT Sample (sec)"))
        if (t >= 10) {
            rtt_sum += r;
            ++rtt_n;
        }
    const double mean_rtt = rtt_n > 0 ? rtt_sum / rtt_n : 0;
    if (std::getenv("NETLAB_BBR_TRACE")) {
        for (auto [t, g] : gain)
            if (t > 15 && t < 16) std::printf("gain %.6f %.4f\n", t, g);
        for (auto [t, p] : pace)
            if (t > 15 && t < 16) std::printf("pace %.6f %.0f\n", t, p);
        for (auto [t, c] : series(*d, 0, "TCP Connection.Congestion Window Size (bytes)"))
            if (t > 15 && t < 15.1) std::printf("cwnd %.6f %.0f\n", t, c);
    }
    std::printf("bbr goodput %.0f mean_cwnd %.1f max_cwnd %.0f recoveries %d rtos %d retrans %d drops %llu "
                "drain %.6f probe_bw %.6f probe_rtts %d cycle %.6f (%zu) mean_pacing %.0f bw %.0f min_rtt %.6f mean_rtt %.6f\n",
                f.goodput_bps, f.mean_cwnd, f.max_cwnd, f.recoveries, f.rtos, f.retrans,
                static_cast<unsigned long long>(d->counters->drops.load()), t_drain, t_probe_bw, probe_rtts, cycle,
                up.size(), mean_pace, last_bw, last_minrtt, mean_rtt);
    // The link's payload rate is 10 Mbit/s * 1460 / 1502 = 9.7204 Mbit/s (1460 bytes of payload
    // in a 1502-byte frame); BBR paces at 99 % of its estimate while cruising and spends 200 ms of
    // every 10 s at 4 packets in flight.
    constexpr double kPayloadRate = 10e6 * 1460.0 / 1502.0;
    CHECK(f.goodput_bps > 0.97 * kPayloadRate);
    CHECK(t_drain > 1.0);
    CHECK(t_drain < 2.0);
    CHECK(t_probe_bw >= t_drain);
    CHECK(t_probe_bw < 2.5);
    // min_rtt: 2 x (1 + 20) ms of propagation plus one bottleneck serialisation (1502 bytes).
    CHECK(last_minrtt >= 0.0432);
    CHECK(last_minrtt < 0.0445);
    // The bandwidth estimate is the payload rate the bottleneck delivers, or a little above it:
    // the max filter keeps the best sample of ten rounds, and a sample that ends on a delayed
    // ACK's second segment counts one packet more than its interval carried.
    //
    // "The payload rate" as BBR can hold it. Linux keeps the estimate in packets per microsecond
    // scaled by 2^BW_SCALE, BW_SCALE = 24 (src/cc_bbr.cpp, as tcp_bbr.c), in an integer, and the
    // statistic is that integer times MSS * 8e6 / 2^24 (src/conn.cpp). The link's payload rate is
    // 13962.4 such units and a sample at exactly that rate is stored as 13962, which reads
    // 9 720 096.59 bit/s: 2.8e-5 under the real number. Until 2026-12-31 the lower bound here was
    // the real number, and held only when the last ten rounds happened to include a sample from
    // above it; which rounds those are follows BBR's drawn cycle phase, and under 19 of 20
    // re-draws of the random streams the estimate was the truncated rate exactly and the case
    // failed with the estimate right (sim/docs/rng.md). The bound is the truncation.
    constexpr double kBwUnit = 1460.0 * 8e6 / 16777216.0;  // bit/s per unit, at this MSS
    const double payload_rate_as_held = std::floor(kPayloadRate / kBwUnit) * kBwUnit;
    CHECK(payload_rate_as_held > 0.9999 * kPayloadRate);
    CHECK(last_bw >= payload_rate_as_held);
    CHECK(last_bw < 1.03 * kPayloadRate);
    // Cruising (PROBE_BW at gain 1) the pacing rate is 99 % of the estimate, below the link.
    const BbrSummary bs = bbr_summarise(*d, 0, 1, 10, 30);
    std::printf("bbr cruise_pacing %.0f\n", bs.cruise_pacing);
    CHECK(bs.cruise_pacing < kPayloadRate);
    CHECK(bs.cruise_pacing > 0.985 * kPayloadRate);
    // Eight phases of one min_rtt each.
    CHECK(std::abs(cycle - 8 * last_minrtt) / (8 * last_minrtt) < 0.15);
    // PROBE_RTT once per 10 s of min_rtt filter: entered at ~11 s and ~21 s.
    CHECK(probe_rtts >= 2);
    CHECK(probe_rtts <= 3);
}

namespace {

// Departure times of the sender's new data (a sequence number above every one sent before).
std::vector<double> new_data_departures(const Dumbbell& d) {
    std::vector<double> out;
    double top = -1;
    for (auto [t, seq] : sender_series(d, 0, "TCP Connection.Sent Segment Sequence Number"))
        if (seq > top) {
            top = seq;
            out.push_back(t);
        }
    return out;
}

DumbbellOpts cubic_opts(bool pacing) {
    DumbbellOpts o;
    o.stop = sec(12);
    o.sender_attrs = {{"TCP Parameters.Congestion Control Algorithm", AttrValue{std::string("CUBIC")}},
                      {"TCP Parameters.Pacing", AttrValue{std::string(pacing ? "Enabled" : "Disabled")}},
                      {"TCP Parameters.Fast Retransmit", AttrValue{std::string("Enabled")}},
                      {"TCP Parameters.Fast Recovery", AttrValue{std::string("New Reno")}},
                      {"TCP Parameters.Selective ACK (SACK)", AttrValue{std::string("Enabled")}},
                      {"TCP Parameters.Slow-Start Initial Count", AttrValue{std::int64_t{10}}}};
    o.receiver_attrs = {{"TCP Parameters.Selective ACK (SACK)", AttrValue{std::string("Enabled")}}};
    return o;
}

}  // namespace

TEST_CASE("Pacing: CUBIC with Pacing Enabled spaces its new data at Linux's rate; without, it bursts") {
    // Without pacing every delayed ACK of two segments releases two back-to-back segments
    // (the access link has no serialisation). With it, Linux's internal pacing: each segment
    // after the tenth moves the release time on by len / rate, less at most half of that as
    // credit for lateness (tcp_update_skb_after_send), at sk_pacing_rate = 120 % of cwnd /
    // SRTT in congestion avoidance (tcp_update_pacing_rate). The link stays full either way.
    constexpr double kPayloadRate = 10e6 * 1460.0 / 1502.0;
    for (bool pacing : {false, true}) {
        INFO("pacing " << pacing);
        DumbbellOpts o = cubic_opts(pacing);
        auto d = make_dumbbell(o);
        REQUIRE(d->b->run(o.stop));
        REQUIRE(d->b->net().errors().empty());
        const FlowSummary f = summarise(*d, 0, 5, 12);
        CHECK(f.goodput_bps > 0.97 * kPayloadRate);
        const auto dep = new_data_departures(*d);
        const auto pace = sender_series(*d, 0, "TCP Connection.Pacing Rate (bits/sec)");
        std::size_t back_to_back = 0, checked = 0, short_gaps = 0;
        for (std::size_t i = 1; i < dep.size(); ++i) {
            if (dep[i] < 5) continue;
            const double gap = dep[i] - dep[i - 1];
            if (gap < 1e-9) ++back_to_back;
            if (!pacing) continue;
            // The rate in force at the earlier departure; the gap is at least half its len / rate.
            auto it = std::upper_bound(pace.begin(), pace.end(), dep[i - 1],
                                       [](double t, const std::pair<double, double>& p) { return t < p.first; });
            if (it == pace.begin()) continue;
            const double rate = std::prev(it)->second;
            ++checked;
            // Less 5 ns: the release time is integer nanoseconds, len / rate truncated.
            if (gap < 0.5 * 1460 * 8 / rate - 5e-9) ++short_gaps;
        }
        std::printf("pacing %d goodput %.0f new-data segments %zu back-to-back %zu checked %zu short %zu\n",
                    int(pacing), f.goodput_bps, dep.size(), back_to_back, checked, short_gaps);
        if (pacing) {
            CHECK(back_to_back == 0);
            CHECK(checked > 3000);
            CHECK(short_gaps == 0);
            CHECK(!pace.empty());
        } else {
            CHECK(back_to_back > 1000);
            CHECK(pace.empty());  // not registered without pacing or BBR
        }
    }
}
