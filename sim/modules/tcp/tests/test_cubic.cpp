// CUBIC (RFC 9438) behind the congestion-control hook, ported from Linux tcp_cubic.c
// (src/cc_cubic.cpp carries the provenance). Issue #294.
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstdio>

#include "dumbbell.hpp"
#include "netlab/tcp/cc.hpp"

using namespace netlab;
using namespace netlab::tcp;
using namespace netlab::tcp::testing;
using namespace netlab::process;

namespace {


// Drives the algorithm object alone, the way Linux's core drives `tcp_congestion_ops`: one
// round trip at a time, the window's worth of segments acknowledged two per ACK, evenly spread
// over the round trip, each ACK carrying an RTT sample of exactly `rtt`.
struct Driver {
    std::unique_ptr<cc::CongestionOps> ops;
    cc::Sock sk;
    SimTime rtt;
    std::uint32_t mss = 1000;

    Driver(SimTime rtt_, std::uint32_t cwnd_segs, bool hystart = false)
        : ops(cc::make_congestion_ops(cc::Algorithm::cubic, cc::Options{.hystart = hystart})), rtt(rtt_) {
        sk.mss = mss;
        sk.cwnd = cwnd_segs * mss;
        sk.ssthresh = 0x7FFFFFFF;
        sk.now = sec(1);
        sk.is_cwnd_limited = true;
        ops->init(sk);
    }
    std::uint32_t segs() const { return sk.cwnd / mss; }
    // A loss detected by duplicate ACKs: ssthresh, Recovery, and the window set to ssthresh.
    void loss() {
        sk.ssthresh = ops->ssthresh(sk, sk.cwnd);
        ops->set_state(sk, cc::CaState::recovery);
        sk.ca_state = cc::CaState::recovery;
        sk.cwnd = sk.ssthresh;
        ops->set_state(sk, cc::CaState::open);
        sk.ca_state = cc::CaState::open;
    }
    void round() {
        const std::uint32_t n = std::max<std::uint32_t>(segs() / 2, 1);
        const SimTime start = sk.now;
        for (std::uint32_t i = 0; i < n; ++i) {
            sk.now = start + SimTime::from_ps(rtt.ps() * (i + 1) / n);
            sk.snd_una += 2 * mss;
            sk.snd_nxt = sk.snd_una + sk.cwnd;
            ops->pkts_acked(sk, cc::AckSample{2 * mss, rtt});
            ops->cong_avoid(sk, 2 * mss);
        }
    }
};

// RFC 9438 eq. 1 and 2, with Linux's constants: C = 410/1024, beta = 717/1024.
double w_cubic(double t, double w_max) {
    const double c = 410.0 / 1024.0, beta = 717.0 / 1024.0;
    const double k = std::cbrt(w_max * (1 - beta) / c);
    return c * std::pow(t - k, 3) + w_max;
}

}  // namespace

TEST_CASE("CUBIC: Linux's integer cube root against the real one") {
    // Linux's cubic_root: a table for the top bits, then one Newton-Raphson step. The file says
    // "avg err ~= 0.195%"; it is never off by more than one unit plus 0.2 % over the domain
    // CUBIC uses (cube_factor times a window gap of up to 2^20 segments), and it is integer,
    // so the K it gives is the same bits on every platform.
    CHECK(cc::cubic_root_for_test(0) == 0);
    CHECK(cc::cubic_root_for_test(1) == 1);
    CHECK(cc::cubic_root_for_test(63) == 4);
    CHECK(cc::cubic_root_for_test(64) == 4);
    CHECK(cc::cubic_root_for_test(1000) == 10);
    CHECK(cc::cubic_root_for_test(1'000'000) == 100);
    double worst = 0;
    const std::uint64_t cube_factor = (1ULL << 40) / 410;
    for (std::uint64_t gap = 1; gap <= (1U << 20); gap = gap * 3 / 2 + 1) {
        const std::uint64_t a = cube_factor * gap;
        const double exact = std::cbrt(static_cast<double>(a));
        const double got = cc::cubic_root_for_test(a);
        CHECK(std::abs(got - exact) <= 1 + exact * 0.002);
        worst = std::max(worst, std::abs(got - exact) / exact);
    }
    for (std::uint64_t a = 1; a < 100'000; a = a * 5 / 4 + 1) {
        const double exact = std::cbrt(static_cast<double>(a));
        CHECK(std::abs(cc::cubic_root_for_test(a) - exact) <= 1 + exact * 0.002);
    }
    // K for W_max = 100 segments and a window of 70 after the loss: cbrt(30 / 0.4) = 4.217 s.
    const std::uint32_t k = cc::cubic_root_for_test(cube_factor * 30);
    CHECK(std::abs(k / 1024.0 - std::cbrt(30 / (410.0 / 1024.0))) < 0.005);
    INFO("worst relative error " << worst);
    CHECK(worst < 0.01);
}

TEST_CASE("CUBIC: after one loss the window follows W(t) = C(t-K)^3 + W_max (RFC 9438 section 4.2)") {
    // RTT 100 ms, W_max 200 segments: the cubic term is far above the Reno-friendly estimate, so
    // the window is the cubic function itself (Linux aims at W(t + RTT) and gets there within
    // the round trip, so the window at t lies between W(t - RTT) and W(t + RTT)).
    Driver d(ms(100), 200);
    d.loss();
    CHECK(d.segs() == 200 * 717 / 1024);  // max(cwnd * beta, 2) = 140
    const auto p0 = cc::cubic_probe_for_test(*d.ops);
    REQUIRE(p0);
    CHECK(p0->last_max_cwnd == 200);  // no earlier maximum: W_max is the window at the loss
    const SimTime epoch = d.sk.now;
    const double k = std::cbrt(200 * (1 - 717.0 / 1024) / (410.0 / 1024));
    int checked = 0;
    for (int r = 0; r < 120; ++r) {
        const double t = (d.sk.now - epoch).seconds();
        if (r > 0) {
            const double lo = w_cubic(std::max(t - 0.1, 0.0), 200), hi = w_cubic(t + 0.1, 200);
            INFO("round " << r << " t " << t << " cwnd " << d.segs() << " W(t) " << w_cubic(t, 200));
            CHECK(d.segs() >= std::floor(lo) - 1);
            CHECK(d.segs() <= std::ceil(hi) + 1);
            ++checked;
        }
        d.round();
    }
    CHECK(checked == 119);
    const auto p = cc::cubic_probe_for_test(*d.ops);
    REQUIRE(p);
    CHECK(p->origin == 200);
    CHECK(std::abs(p->bic_K / 1024.0 - k) < 0.01);  // K = cbrt(W_max (1 - beta) / C) = 4.24 s
    // The plateau: at t = K the window is W_max, within one segment.
    Driver e(ms(100), 200);
    e.loss();
    const SimTime e0 = e.sk.now;
    while ((e.sk.now - e0).seconds() < k) e.round();
    CHECK(std::abs(static_cast<double>(e.segs()) - 200) <= 2);
}

TEST_CASE("CUBIC: the Reno-friendly region (RFC 9438 section 4.3)") {
    // RTT 2 ms, W_max 100: K is 4.2 s, i.e. some 2100 round trips, and the cubic function adds
    // fewer than three segments in the first 100. The Reno estimate W_est grows by
    // alpha = 3 (1 - beta) / (1 + beta) segments a round trip (eq. 4); Linux and ns-3 both use
    // the integer form 8 / beta_scale with beta_scale = 8 (1024 + 717) / 3 / (1024 - 717) = 15,
    // i.e. 0.533 a round trip against the RFC's 0.529. The window is the estimate.
    Driver d(ms(2), 100);
    d.loss();
    const std::uint32_t w0 = d.segs();
    const SimTime start = d.sk.now;
    for (int r = 0; r < 300; ++r) d.round();
    const double rounds = (d.sk.now - start).seconds() / 0.002;
    const double grown = d.segs() - w0;
    const double cubic_only = w_cubic((d.sk.now - start).seconds(), 100) - w0;
    INFO("w0 " << w0 << " grown " << grown << " over " << rounds << " rounds; cubic alone " << cubic_only);
    CHECK(cubic_only < 15);
    CHECK(grown / rounds == Catch::Approx(8.0 / 15.0).epsilon(0.08));
}

TEST_CASE("CUBIC: fast convergence lowers W_max on a loss below it (RFC 9438 section 4.7)") {
    // W_max 400; regrow to 320, short of it, and lose again. (Large enough that the cubic term,
    // not the Reno-friendly estimate, governs the second epoch up to its plateau.)
    Driver d(ms(100), 400);
    d.loss();
    REQUIRE(cc::cubic_probe_for_test(*d.ops)->last_max_cwnd == 400);
    while (d.segs() < 320) d.round();
    const std::uint32_t at_loss = d.segs();
    d.loss();
    // W_max = cwnd (1 + beta) / 2 = cwnd * (1024 + 717) / 2048.
    CHECK(cc::cubic_probe_for_test(*d.ops)->last_max_cwnd == at_loss * (1024 + 717) / 2048);
    CHECK(d.segs() == at_loss * 717 / 1024);
    // A loss above the maximum takes W_max = cwnd.
    Driver u(ms(100), 100);
    u.loss();
    while (u.segs() < 110) u.round();
    const std::uint32_t above = u.segs();
    u.loss();
    CHECK(cc::cubic_probe_for_test(*u.ops)->last_max_cwnd == above);
    // And the plateau of the second epoch is the lowered W_max: at t = K the window is there.
    const double wmax = at_loss * (1024 + 717) / 2048;
    const double k = std::cbrt((wmax - d.segs()) / (410.0 / 1024));
    const SimTime e0 = d.sk.now;
    while ((d.sk.now - e0).seconds() < k) d.round();
    CHECK(std::abs(d.segs() - wmax) <= 2);
}

TEST_CASE("CUBIC: a timeout resets the epoch and W_max (cubictcp_state, TCP_CA_Loss)") {
    Driver d(ms(100), 100);
    d.loss();
    for (int r = 0; r < 5; ++r) d.round();
    d.sk.ssthresh = d.ops->ssthresh(d.sk, d.sk.cwnd);
    d.ops->set_state(d.sk, cc::CaState::loss);
    const auto p = cc::cubic_probe_for_test(*d.ops);
    CHECK(p->last_max_cwnd == 0);
    CHECK(p->epoch_start == 0);
    CHECK(p->bic_K == 0);
}

TEST_CASE("T20: the reference's New Reno deflates the window of a SACK recovery it never inflated, and wraps it") {
    // tcp_conn_v3.pr.c:1704-1710 deflates by every partial ACK while SND.UNA < snd_recover,
    // SACK or not; :1979-1981 inflate only outside a SACK recovery. A cumulative ACK that fills
    // a hole behind several SACKed blocks acknowledges more than the window and the unsigned
    // window wraps. The reference flavour keeps it (finding T20); behind the hook it is gone.
    for (const char* alg : {"Reference", "CUBIC"}) {
        DumbbellOpts o;
        o.stop = sec(4);
        o.sender_attrs = {{"TCP Parameters.Congestion Control Algorithm", AttrValue{std::string(alg)}},
                          {"TCP Parameters.Fast Retransmit", AttrValue{std::string("Enabled")}},
                          {"TCP Parameters.Fast Recovery", AttrValue{std::string("New Reno")}},
                          {"TCP Parameters.Selective ACK (SACK)", AttrValue{std::string("Enabled")}},
                          {"TCP Parameters.Slow-Start Initial Count", AttrValue{std::int64_t{10}}}};
        o.receiver_attrs = {{"TCP Parameters.Selective ACK (SACK)", AttrValue{std::string("Enabled")}}};
        auto d = make_dumbbell(o);
        REQUIRE(d->b->run(o.stop));
        CHECK(d->b->net().errors().empty());
        double top = 0, first_wrap = -1;
        for (const Sample& s : d->b->stat(d->senders[0], "TCP Connection.Congestion Window Size (bytes)", 1)) {
            if (s.value > 2147483648.0 && first_wrap < 0) first_wrap = s.time.seconds();
            top = std::max(top, s.value);
        }
        INFO(alg << ": largest window " << top << " bytes, first above 2^31 at " << first_wrap << " s");
        std::printf("T20 %s: largest window %.0f bytes, first above 2^31 at %.6f s\n", alg, top, first_wrap);
        if (std::string(alg) == "Reference") {
            CHECK(top > 4.0e9);
            CHECK(first_wrap > 1.3);
            CHECK(first_wrap < 2.5);
        } else {
            CHECK(top < 300000);
        }
    }
}
