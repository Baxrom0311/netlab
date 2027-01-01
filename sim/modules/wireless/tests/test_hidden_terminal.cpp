// The hidden terminal: two senders that cannot hear each other, both in range of one receiver.
// Carrier sense cannot help them, so this is the scenario RTS/CTS exists for, and the test is
// that turning RTS/CTS on fixes what carrier sense cannot.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "test_helpers.hpp"

using Catch::Approx;
using namespace netlab;
using namespace netlab::wireless;
using namespace netlab::wireless::test;

namespace {

// The geometry: A at -400, the receiver R at 0, B at +400. With closure limited to 500 m, A and
// B are 800 m apart and so are outside each other's receiver group entirely - neither can sense
// the other at all, by construction and not by a power margin. Both are 400 m from R and well
// inside its range.
constexpr double kHalf = 400.0;
constexpr double kRange = 500.0;

struct Topology {
    StationNode a, b, r;
};

Topology build(Scenario& s, std::int64_t rts_threshold_octets, double load_interarrival,
               std::int64_t msdu_octets = 2046, double rate_bps = 11'000'000.0) {
    PipelineDefaults d;
    d.max_range_m = kRange;
    s.s().install_standard_pipeline(d);

    auto sender = [&](const char* name, double x, std::int64_t address) {
        StationOptions o;
        o.address = address;
        o.bss_id = kBssidNotUsed;
        o.position = Position{x, 0, 0};
        o.data_rate_bps = rate_bps;
        o.transmit_power_w = 0.005;
        o.rx_power_threshold_dbm = -95.0;
        o.traffic_destination = 3;  // both send to R
        // 2046-octet MSDUs. The frame size matters to the result: the RTS/CTS exchange costs a
        // fixed 676 us (352 + 304 and two SIFS, control frames going at the 1 Mbit/s minimum
        // mandatory rate), so the longer the data frame it protects, the better the trade.
        o.packet_size = "constant (" + std::to_string(msdu_octets * 8) + ")";
        // A negative value asks for an exponential interarrival of that mean.
        o.interarrival = (load_interarrival < 0.0)
                             ? "exponential (" + std::to_string(-load_interarrival) + ")"
                             : "constant (" + std::to_string(load_interarrival) + ")";
        o.start_time = 0.1;
        o.buffer_bits = 10'000'000;
        o.rts_threshold_octets = rts_threshold_octets;
        o.short_retry_limit = 7;
        return s.b().add_station(name, o);
    };
    const StationNode a = sender("a", -kHalf, 1);
    const StationNode b = sender("b", +kHalf, 2);

    StationOptions ro;
    ro.address = 3;
    ro.bss_id = kBssidNotUsed;
    ro.position = Position{0, 0, 0};
    ro.data_rate_bps = rate_bps;
    ro.transmit_power_w = 0.005;
    ro.rx_power_threshold_dbm = -95.0;
    ro.traffic_destination = 1;
    ro.interarrival = "constant (1000.0)";
    ro.start_time = -1.0;
    ro.rts_threshold_octets = rts_threshold_octets;
    const StationNode r = s.b().add_station("r", ro);
    return {a, b, r};
}

}  // namespace

TEST_CASE("the two senders really are hidden from each other", "[wireless][hidden]") {
    // Before measuring what RTS/CTS fixes, prove the scenario is what it claims to be: A never
    // sees any power from B and vice versa, so physical carrier sense carries no information
    // about the other sender at all.
    Scenario s;
    const Topology t = build(s, kThresholdNone, 0.002);
    REQUIRE(s.n().run_until(SimTime::from_seconds(1.0)).has_value());
    CHECK(s.n().errors().empty());

    // A's receiver only ever sees A's own transmissions (power 0.005 W at zero distance) and
    // R's ACKs (0.005 * (lambda / 4 pi 400)^2 = 3.057e-10 W). It never sees anything at B's
    // 800 m level (7.64e-11 W), because B is not in A's receiver group at all.
    auto levels = [&](ObjId rx) {
        std::vector<double> out;
        const auto* sm = s.n().local_stat(rx, stat::kRadioRxPower);
        REQUIRE(sm != nullptr);
        for (const auto& x : *sm)
            if (x.value > 0.0) out.push_back(x.value);
        std::sort(out.begin(), out.end());
        out.erase(std::unique(out.begin(), out.end()), out.end());
        return out;
    };
    const double lambda = netmodel::kReferencePropagationVelocity  /* W21 */ / 2'412'000'000.0;
    const double at_400 = 0.005 * std::pow(lambda / (4.0 * 3.14159265358979323846 * 400.0), 2.0);
    const double at_800 = 0.005 * std::pow(lambda / (4.0 * 3.14159265358979323846 * 800.0), 2.0);
    // Finding W21, 2026-12-21: lambda = 3.0e8 / 2.412e9 = 0.12437810945273632 m, the reference's
    // PROP_VELOCITY and not the physical constant, so these powers are 1.001385 times what they
    // were (3.057152425162276e-12 and 7.64288106290569e-13 W). At 800 m it is a quarter of 400 m.
    CHECK(at_400 == Approx(3.061386735499136e-12).epsilon(1e-9));
    CHECK(at_800 == Approx(7.65346683874784e-13).epsilon(1e-9));

    for (const ObjId rx : {t.a.rx, t.b.rx}) {
        const auto seen = levels(rx);
        REQUIRE(!seen.empty());
        for (const double v : seen) {
            // Either the station's own transmitter, or R at 400 m, or the two summed. Never the
            // other sender's 800 m level on its own.
            const bool own = v == Approx(0.005).epsilon(1e-9);
            const bool r_at_400 = v == Approx(at_400).epsilon(1e-9);
            const bool both = v == Approx(0.005 + at_400).epsilon(1e-9);
            CHECK((own || r_at_400 || both));
            CHECK(v != Approx(at_800).epsilon(1e-9));
        }
    }
    // And R sees both senders at the same 400 m level, which is why their frames destroy each
    // other when they overlap: equal power is the worst case for SINR.
    const auto at_r = levels(t.r.rx);
    REQUIRE(!at_r.empty());
    bool saw_one = false, saw_two = false;
    for (const double v : at_r) {
        if (v == Approx(at_400).epsilon(1e-9)) saw_one = true;
        if (v == Approx(2.0 * at_400).epsilon(1e-9)) saw_two = true;
    }
    CHECK(saw_one);
    CHECK(saw_two);  // both senders on the air at once, at exactly equal power
}

TEST_CASE("RTS/CTS fixes what carrier sense cannot - and costs when there is nothing to fix",
          "[wireless][hidden]") {
    // The same topology four ways: saturated and lightly loaded, each with RTS/CTS off and on.
    // Both results are real 802.11 results and both are worth pinning:
    //   * saturated, the hidden senders destroy each other's frames and the reservation in the
    //     CTS - which each sender CAN hear, because it comes from the receiver both are in range
    //     of - is the only thing that can silence the other one;
    //   * lightly loaded, there is almost nothing to collide with, and the RTS/CTS exchange is
    //     pure overhead that makes throughput worse.
    struct Outcome {
        std::uint64_t delivered, sent, drops, rts, cts;
        double throughput, success_rate;
    };
    auto run = [](std::int64_t threshold, double interarrival, double seconds, std::uint64_t seed = 1) {
        Scenario s(seed);
        const Topology t = build(s, threshold, interarrival);
        REQUIRE(s.n().run_until(SimTime::from_seconds(seconds + 0.1)).has_value());
        CHECK(s.n().errors().empty());
        WlanMac* ma = s.mac_of(t.a);
        WlanMac* mb = s.mac_of(t.b);
        WlanMac* mr = s.mac_of(t.r);
        Outcome o{};
        o.delivered = mr->msdus_delivered();
        o.sent = ma->fragments_sent() + mb->fragments_sent();
        o.drops = ma->dropped_retry() + mb->dropped_retry();
        o.rts = ma->rts_sent() + mb->rts_sent();
        o.cts = mr->cts_sent();
        o.throughput = static_cast<double>(mr->bits_delivered()) / seconds;
        o.success_rate = static_cast<double>(o.delivered) / static_cast<double>(o.sent);
        return o;
    };

    // 1023-octet payloads, so a threshold of 256 octets protects every one of them and
    // "None" protects none.
    SECTION("saturated, where the hidden terminal bites") {
        const Outcome bare = run(kThresholdNone, 0.0005, 3.0);
        const Outcome prot = run(256, 0.0005, 3.0);

        CHECK(bare.rts == 0);  // with the threshold at None there is no handshake at all
        CHECK(bare.cts == 0);
        CHECK(prot.rts > 0);
        CHECK(prot.cts > 0);
        // Every RTS that got through was answered, so the receiver is not the bottleneck.
        CHECK(prot.cts >= prot.delivered);

        // MEASURED by this test, 3 s of saturated load from each hidden sender, 2046-octet
        // MSDUs at 11 Mbit/s (Debug ASan/UBSan GCC 15.2.0, 2026-12-24, with finding W47 fixed):
        //   RTS/CTS off: 1506 transmissions,  695 delivered (0.461), 3.792 Mbit/s, 63 dropped
        //   RTS/CTS on:  1054 transmissions,  857 delivered (0.813), 4.676 Mbit/s, 22 dropped
        // Without the reservation more than half of everything sent is destroyed, because
        // neither sender can hear the other and physical carrier sense is therefore blind. With
        // it, each sender hears the receiver's CTS - which it CAN hear, the receiver being in
        // range of both - takes a NAV from it, and stays quiet for the reservation.
        //
        // REWRITTEN 2026-12-24 for finding W47. Until then this read 920 transmissions and 915
        // delivered (0.995) with RTS/CTS on, and asserted > 0.95 and > 1.8 times the bare rate.
        // That figure rested on the defect: every 1 Mbit/s control frame was judged by the
        // 11 Mbit/s curve with no processing gain, so two RTSs that overlapped at R destroyed
        // each other. Judged as the reference judges them - dpsk plus 10.4 dB of gain - an RTS
        // survives an equal-power overlap (BER about 8e-6 at 0 dB), R answers the first, and the
        // sender of the second, still on the air while the CTS goes out, never hears it: its RTS
        // times out, it sends again into the data frame, and the data frame is lost. Measured
        // with the gain alone removed again (diagnostic, not committed): 915 transmissions, 908
        // delivered, 0.992. The reservation still roughly doubles the success rate.
        CHECK(bare.success_rate < 0.6);
        CHECK(prot.success_rate > 0.75);
        CHECK(prot.success_rate > bare.success_rate * 1.6);
        // And here the reservation pays for itself in throughput as well as in frames: by more
        // than 15 percent, as a MEAN over a fixed set of eight seeds. One seed is one draw of both
        // runs: MEASURED 2026-12-31, GCC 15.2 Release at 962e0e2b, under 20 re-draws of the random
        // streams (sim/docs/rng.md) the ratio is 1.24 +- 0.05 (sd), minimum 1.129, and under
        // 1.15 in 1 of the 20 -- which this assertion, made of one seed until then, met.
        double ratio_sum = 0;
        for (std::uint64_t seed = 1; seed <= 8; ++seed) {
            const Outcome b = run(kThresholdNone, 0.0005, 3.0, seed);
            const Outcome p = run(256, 0.0005, 3.0, seed);
            INFO("seed " << seed << ": " << p.throughput / b.throughput);
            CHECK(p.throughput > b.throughput);
            ratio_sum += p.throughput / b.throughput;
        }
        INFO("mean ratio of eight " << ratio_sum / 8);
        CHECK(ratio_sum / 8 > 1.15);
        // Fewer MSDUs have to be given up to the retry limit.
        CHECK(bare.drops > 0);
        CHECK(prot.drops < bare.drops);
    }

    SECTION("the two senders share the medium evenly") {
        // A fairness check, and the reason it is here: an earlier version of the backoff code
        // re-armed a frozen backoff timer while the medium was still busy, so the timer expired
        // inside somebody else's frame, the transition refused it, and nothing re-armed it. One
        // station then held the medium for the whole run - 1818 transmissions against 24 - and
        // every aggregate number still looked plausible. Fairness is the cheapest way to see it.
        Scenario s;
        const Topology t = build(s, kThresholdNone, 0.0005);
        REQUIRE(s.n().run_until(SimTime::from_seconds(3.1)).has_value());
        const std::uint64_t sent_a = s.mac_of(t.a)->fragments_sent();
        const std::uint64_t sent_b = s.mac_of(t.b)->fragments_sent();
        REQUIRE(sent_a > 100);
        REQUIRE(sent_b > 100);
        const double ratio = static_cast<double>(sent_a) / static_cast<double>(sent_b);
        CHECK(ratio > 0.6);
        CHECK(ratio < 1.7);
        // Both stations freeze their backoff on the receiver's frames and both resume it: a
        // station that never froze, or never resumed, would show up here as a count of zero.
        CHECK(s.mac_of(t.a)->backoff_freezes() > 0);
        CHECK(s.mac_of(t.b)->backoff_freezes() > 0);
        CHECK(s.mac_of(t.a)->backoff_completions() > 0);
        CHECK(s.mac_of(t.b)->backoff_completions() > 0);
    }

    SECTION("lightly loaded, where RTS/CTS is only overhead") {
        // Exponential rather than constant interarrivals here. With two senders on identical
        // constant timers and identical start times, their arrivals stay locked together for
        // the whole run and every single transmission collides - which measures the arrival
        // pattern, not the protocol.
        const Outcome bare = run(kThresholdNone, -0.2, 10.0);
        const Outcome prot = run(256, -0.2, 10.0);
        // At 5 MSDUs per second each - about 3% of the medium - the chance that one sender is
        // on the air during the other's 1.7 ms frame is a couple of percent, so almost nothing
        // collides and both schemes deliver essentially everything offered. Note how little
        // headroom a hidden terminal needs before it starts to hurt: at 50 MSDUs per second
        // each, a third of the medium, the unprotected success rate is already 0.67.
        //
        // Finding K214 (sim/docs/reference-findings.md, open): the unprotected half of that does
        // not hold. The 0.9 came from the sentence above, not from the reference or a derivation,
        // and it passed on one seed's draw (0.917). MEASURED 2026-12-31, GCC 15.2 Release at
        // 962e0e2b, under 20 re-draws of the random streams (sim/docs/rng.md): the unprotected
        // success rate is 0.896 +- 0.052 (sd), minimum 0.756, maximum 0.962, and under 0.9 in 10
        // of the 20. The original assertion stays, reporting and not failing, until K214 settles
        // what the figure should be.
        CHECK_NOFAIL(bare.success_rate > 0.9);
        CHECK(prot.success_rate > 0.9);
        // What IS asserted of the unprotected run is the measured distribution, over a fixed set
        // of eight seeds, so that a change that moves it is seen. Measured, not known to be right:
        // the mean within 0.85 to 0.95 (0.896 measured, and the mean of eight has an sd of 0.018),
        // and no seed under 0.70 (minimum measured 0.756).
        double sum = 0, lowest = 1;
        for (std::uint64_t seed = 1; seed <= 8; ++seed) {
            const Outcome o = run(kThresholdNone, -0.2, 10.0, seed);
            INFO("seed " << seed << ": " << o.success_rate);
            sum += o.success_rate;
            lowest = std::min(lowest, o.success_rate);
            CHECK(o.success_rate > 0.70);
        }
        INFO("mean of eight " << sum / 8 << ", lowest " << lowest);
        CHECK(sum / 8 > 0.85);
        CHECK(sum / 8 < 0.95);
        // The RTS and CTS still have to be sent, so the protected run puts more on the air for
        // the same delivered payload. That is the cost the threshold attribute exists to let you
        // avoid, and it is why the measured default is None.
        CHECK(prot.rts >= prot.delivered);
        CHECK(bare.rts == 0);
    }
}

TEST_CASE("the hidden sender is silenced by the CTS it can hear, not the RTS it cannot",
          "[wireless][hidden]") {
    // The mechanism, not just the outcome. B's NAV must be advanced by frames B receives from R
    // (CTS and ACK), and B must never receive an RTS from A at all - A is hidden from it.
    Scenario s;
    const Topology t = build(s, 256, 0.004);
    REQUIRE(s.n().run_until(SimTime::from_seconds(2.0)).has_value());
    CHECK(s.n().errors().empty());

    WlanMac* mb = s.mac_of(t.b);
    WlanMac* mr = s.mac_of(t.r);
    REQUIRE(mb != nullptr);
    REQUIRE(mr != nullptr);
    CHECK(mb->frames_received() > 0);
    CHECK(mb->nav_updates_from_others() > 0);
    CHECK(mr->cts_sent() > 0);
    CHECK(s.mac_of(t.a)->rts_sent() > 0);
    CHECK(mb->rts_sent() > 0);

    // The reservation a CTS carries: the RTS's reservation less a SIFS and the CTS's own air
    // time. The RTS reserves SIFS + CTS + SIFS + DATA + SIFS + ACK, so the CTS carries
    // SIFS + DATA + SIFS + ACK. For a 2046-octet payload at 11 Mbit/s with control at 1 Mbit/s,
    // DATA is 192 us + (16368 + 224) / 11e6 = 192 + 1508.3636 = 1700.3636 us, so the exact
    // reservation is 10 + 1700.3636 + 10 + 304 = 2024.3636 us.
    //
    // REWRITTEN (finding W6). Until 2026-12-20 the three lines below asserted
    // `last_cts_duration().ps() == 2'025'000'000` and explained it as "the duration field is 16
    // bits of WHOLE MICROSECONDS, so the model rounds up and never under-reserves". That
    // explanation was this repository's, not the reference's: the reference declares the field
    // `double duration;` (`include/wlan_support.h:344`, `:365`) and carries the raw time, so the
    // 2025 us the test pinned WAS the defect, measured and asserted. What the CTS must carry is
    // the exact remainder, to the picosecond.
    const SimTime data_air =
        SimTime::from_ps(192'000'000 + 16'592LL * 1'000'000'000'000LL / 11'000'000);
    CHECK(data_air.ps() == 1'700'363'636);
    const SimTime exact = SimTime::from_ps(10'000'000) + data_air + SimTime::from_ps(10'000'000) +
                          SimTime::from_ps(304'000'000);
    CHECK(exact.ps() == 2'024'363'636);
    CHECK(mr->last_cts_duration() == exact);
    CHECK(mr->last_cts_duration().ps() == 2'024'363'636);
}

TEST_CASE("a reservation is carried to the picosecond and is never rounded up to a microsecond",
          "[wireless][hidden][w6]") {
    // FALSIFIES W6. The reference's duration field is a `double` in seconds in both header
    // structures (`include/wlan_support.h:344` for data, `:365` for control) and the model never
    // quantises or clamps it; the 16-bit width is air-time bookkeeping. Ours rounded up to whole
    // microseconds and clamped at 65535.
    //
    // The chain under test, all at 11 Mbit/s data with 1 Mbit/s control, 2046-octet payload:
    //   DATA air  = 192 us PLCP + (16368 + 224) / 11e6     = 1 700 363 636 ps
    //   ACK air   = CTS air = 192 us PLCP + 112 / 1e6      =   304 000 000 ps
    //   RTS dur   = SIFS + CTS + SIFS + DATA + SIFS + ACK  = 2 338 363 636 ps
    //   CTS dur   = RTS dur - SIFS - CTS                   = 2 024 363 636 ps
    // With the microsecond rounding the RTS carried ceil(2338.363636) = 2339 us, so the CTS
    // carried 2339 - 10 - 304 = 2025 us = 2 025 000 000 ps: 636 364 ps too long, every exchange.
    Scenario s;
    const Topology t = build(s, 2046, 0.004);
    REQUIRE(s.n().run_until(SimTime::from_seconds(2.0)).has_value());
    CHECK(s.n().errors().empty());

    WlanMac* mr = s.mac_of(t.r);
    REQUIRE(mr != nullptr);
    REQUIRE(mr->cts_sent() > 0);
    // The quantity is exact, not merely close: no rounding step exists any more.
    CHECK(mr->last_cts_duration().ps() == 2'024'363'636);
    CHECK(mr->last_cts_duration().ps() % 1'000'000 != 0);  // not a whole number of microseconds
    CHECK(mr->last_cts_duration().ps() != 2'025'000'000);  // the value W6 recorded

    // And the NAV a third station takes from that CTS is the same exact quantity, so the error
    // does not reappear one hop later. B hears R's CTS and nothing of A.
    WlanMac* mb = s.mac_of(t.b);
    REQUIRE(mb != nullptr);
    CHECK(mb->nav_updates_from_others() > 0);
}

// RETIRED 2026-12-20: "a reservation longer than 65535 microseconds is carried, not clamped".
//
// This test demonstrated the second half of finding W6 - that the reference admits durations
// above 65535 us because its field is a double, where ours clamped - by offering 60000-octet
// MSDUs at 1 Mbit/s, which needed a 480 740 000 000 ps reservation and got the clamp's
// 65 221 000 000 ps. It passed, and its own text said to retire or re-base it if W11 landed.
// W11 has landed, and with it the reference's 18432-bit MSDU maximum, so that input is refused
// at admission and no frame reaches the air: the case failed with `cts_sent() == 0`.
//
// It is RETIRED rather than re-based, because no LEGAL configuration of this module can produce
// a reservation that long. The whole attribute space, not just the default:
//   * the largest MSDU admitted without `Large Packet Processing` is 18432 bits, so the largest
//     frame is 18432 + 224 = 18656 bits;
//   * with `Large Packet Processing` ON a bigger MSDU is admitted, but `accept_from_higher` still
//     refuses it unless the fragmentation threshold keeps every FRAGMENT within 18432 bits, so
//     the largest frame is 18656 bits there too;
//   * the slowest real 802.11 rate is 1 Mbit/s, where an 18656-bit frame takes
//     192 us PLCP + 18656 us = 18848 us on DSSS (18784 us on FHSS, whose preamble is shorter);
//   * since W4, `rts_duration` reserves SIFS + CTS + SIFS + DATA + SIFS + ACK for the FIRST
//     fragment only, and `data_duration` with `more_frag` has the same shape for the next one,
//     so the largest reservation any frame can carry is
//     10 + 304 + 10 + 18848 + 10 + 304 = 19486 us - under a third of the 65535 us ceiling.
// So the clamp was dead code on any tree that enforces the MSDU maximum. It is still removed,
// because it is the same two lines as the rounding, but it was never a live defect there and the
// W6 register entry now says so instead of claiming it was measured. The rounding half is
// measured, by the test above, and that is the half W6 rests on.
