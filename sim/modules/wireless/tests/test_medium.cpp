// The medium end to end: a two-node link, the distance cliff, and the property that matters
// most - carrier is sensed only after the signal has actually propagated.
#include <cmath>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "test_helpers.hpp"

using Catch::Approx;
using namespace netlab;
using namespace netlab::wireless;
using namespace netlab::wireless::test;

namespace {

StationOptions ad_hoc(double x, std::int64_t address, std::int64_t dest) {
    StationOptions o;
    o.address = address;
    o.bss_id = kBssidNotUsed;  // ad-hoc
    o.position = Position{x, 0, 0};
    o.data_rate_bps = 1'000'000.0;
    o.transmit_power_w = 0.005;
    o.rx_power_threshold_dbm = -95.0;
    o.traffic_destination = dest;
    o.interarrival = "constant (0.1)";
    o.packet_size = "constant (1024)";
    o.start_time = 1.0;
    return o;
}

}  // namespace

TEST_CASE("two ad-hoc nodes exchange frames and the ACK closes the handshake",
          "[wireless][medium]") {
    Scenario s;
    auto a = s.b().add_station("a", ad_hoc(0.0, 1, 2));
    StationOptions bo = ad_hoc(100.0, 2, 1);
    bo.start_time = -1.0;  // b only answers
    bo.interarrival = "constant (1000.0)";
    auto b = s.b().add_station("b", bo);

    REQUIRE(s.n().run_until(SimTime::from_seconds(3.0)).has_value());
    CHECK(s.n().errors().empty());

    WlanMac* ma = s.mac_of(a);
    WlanMac* mb = s.mac_of(b);
    REQUIRE(ma != nullptr);
    REQUIRE(mb != nullptr);

    // a sent its MSDUs at 10 per second from t = 1 s, so about 20 of them by t = 3 s. The last
    // one may still be in the air when the run ends, so the delivered count is its count or one
    // less, never anything else.
    CHECK(ma->fragments_sent() >= 15);
    CHECK(mb->msdus_delivered() >= ma->fragments_sent() - 1);
    CHECK(mb->msdus_delivered() <= ma->fragments_sent());
    // Every delivered frame was acknowledged, so a never retried and never dropped.
    CHECK(mb->acks_sent() == mb->msdus_delivered());
    CHECK(ma->dropped_retry() == 0);
    CHECK(ma->retries() == 0);

    CHECK(s.s().receptions_accepted() > 0);
    // Finding W18, 2026-12-21: REWRITTEN. This asserted that each station also receives its OWN
    // transmission and that those self-receptions are counted as rejected, two per frame. They no
    // longer exist: `wlan_rxgroup.ps.c:116-120` excludes a station's own receiver from its own
    // group, so nothing of the kind is ever begun and nothing is rejected in a clean two-station
    // exchange. The reference's station learns that it was transmitting from its own transmitter,
    // not by hearing itself.
    CHECK(s.s().receptions_rejected() == 0);

    // The statistics the validation harness compares, under the measured names.
    CHECK(s.stat_count(b.mac, stat::kThroughput) > 0);
    CHECK(s.stat_count(b.mac, stat::kDelay) > 0);
    CHECK(s.stat_count(a.mac, stat::kMediaAccessDelay) > 0);
    CHECK(s.stat_count(a.mac, stat::kLoadBits) > 0);
    CHECK(s.global_values(stat::kGlobalThroughput).empty() == false);
    // Retransmission Attempts is written once per successfully delivered MSDU, and every value
    // is 0 because nothing had to be retried.
    const auto attempts = s.stat_values(a.mac, stat::kRetransmissionAttempts);
    CHECK(attempts.size() == mb->acks_sent());
    for (const double v : attempts) CHECK(v == 0.0);
}

TEST_CASE("the distance cliff: delivery falls off a precipice, and SNR is what sets it",
          "[wireless][medium]") {
    // Where the cliff is, and WHY it is there. Two candidates could set it:
    //   * the reception power threshold of -95 dBm = 3.1623e-13 W. With 5 mW at 2.412 GHz the
    //     Friis power reaches that at d = (lambda / 4 pi) * sqrt(0.005 / 3.1623e-13) = 1244 m.
    //   * the signal-to-noise ratio through the ber stage. SNR(d) = 27.45 dB - 20 log10(d/100).
    //     The stage is the reference's wlan_ber.ps.c (finding W27): at 1 Mbit/s it reads the
    //     reference's dpsk table at SNR + 10.41 dB of processing gain, and that table is exactly 0
    //     from 14.8 dB up, so every bit is clean while SNR >= 4.39 dB, i.e. d <= 1422 m.
    // The first is now the more demanding, so the cliff sits at the threshold, 1244 m.
    // PIN MOVED 2026-12-23, towards the reference: before W27 was fixed the stage read a textbook
    // dpsk at the bare SNR, the cliff was the SNR's at about 900 m, and this sweep measured
    // 40 of 40 to 850 m, 36 at 900 m, 6 at 1000 m and 0 from 1200 m. MEASURED now by the same
    // sweep (40 MSDUs offered at each distance, seed 1): 40 of 40 at every distance to 1200 m,
    // 0 at 1300 m and beyond, although the receptions still begin there.
    const double lambda = netmodel::kReferencePropagationVelocity  /* W21 */ / 2'412'000'000.0;
    const double thresh = std::pow(10.0, -95.0 / 10.0) / 1000.0;
    const double power_cliff = (lambda / (4.0 * 3.14159265358979323846)) * std::sqrt(0.005 / thresh);
    CHECK(power_cliff == Approx(1244.0).margin(5.0));

    struct Row {
        double d;
        std::uint64_t min_delivered, max_delivered;
    };
    const Row rows[] = {{100.0, 40, 40},  {700.0, 40, 40}, {1000.0, 40, 40},
                        {1200.0, 40, 40}, {1300.0, 0, 0},  {5000.0, 0, 0}};
    std::uint64_t previous = 41;
    for (const Row& row : rows) {
        Scenario s;
        StationOptions ao = ad_hoc(0.0, 1, 2);
        ao.interarrival = "constant (0.05)";
        (void)s.b().add_station("a", ao);
        StationOptions bo = ad_hoc(row.d, 2, 1);
        bo.start_time = -1.0;
        bo.interarrival = "constant (1000.0)";
        auto b = s.b().add_station("b", bo);
        REQUIRE(s.n().run_until(SimTime::from_seconds(3.0)).has_value());
        WlanMac* mb = s.mac_of(b);
        RadioReceiver* rxb = s.rx_of(b);
        REQUIRE(mb != nullptr);
        REQUIRE(rxb != nullptr);
        const std::uint64_t got = mb->msdus_delivered();
        CHECK(got >= row.min_delivered);
        CHECK(got <= row.max_delivered);
        // Delivery never improves with distance.
        CHECK(got <= previous);
        previous = got;
        if (row.d >= 1300.0) {
            // The signal still arrives - the closure stage lets it through and the receiver
            // begins the reception - it is simply below the reception threshold, which this
            // module applies in the ecc stage (finding W19). "Out of range" by threshold is not
            // the same thing as "out of range" by closure.
            CHECK(rxb->rejected() > 0);
            CHECK(rxb->accepted() == 0);
        }
    }
}

TEST_CASE("carrier is sensed only after the signal has propagated", "[wireless][medium]") {
    // This is the property the Ethernet model's open defect E-V6 does NOT have: there, the
    // medium raises carrier at every tap the instant a transmission starts. Here, a station
    // 3000 m from the transmitter must not see the carrier until 10.007 us have passed, and a
    // station 300 m away must see it at 1.0007 us - nine microseconds earlier.
    //
    // The test reads the receivers' own `radio receiver.received power (W)` statistic, which is
    // the statistic the MAC's carrier sense is wired to, and checks the time of its first
    // non-zero sample.
    Scenario s;
    StationOptions sender = ad_hoc(0.0, 1, kBroadcastAddr);
    sender.interarrival = "constant (10.0)";
    sender.start_time = 1.0;
    auto a = s.b().add_station("a", sender);

    StationOptions nearo = ad_hoc(300.0, 2, 1);
    nearo.start_time = -1.0;
    nearo.interarrival = "constant (1000.0)";
    auto nr = s.b().add_station("near", nearo);

    StationOptions faro = ad_hoc(3000.0, 3, 1);
    faro.start_time = -1.0;
    faro.interarrival = "constant (1000.0)";
    auto fr = s.b().add_station("far", faro);

    REQUIRE(s.n().run_until(SimTime::from_seconds(1.5)).has_value());
    CHECK(s.n().errors().empty());

    auto first_rise = [&](ObjId rx) {
        const auto* samples = s.n().local_stat(rx, stat::kRadioRxPower);
        REQUIRE(samples != nullptr);
        for (const auto& sm : *samples)
            if (sm.value > 0.0) return sm.time;
        return SimTime::max();
    };
    const SimTime tn = first_rise(nr.rx);
    const SimTime tf = first_rise(fr.rx);
    REQUIRE(tn != SimTime::max());
    REQUIRE(tf != SimTime::max());

    // The transmission starts at t = 1 s (the source's first packet at its start time, which
    // the MAC sends after finding the medium idle for a DIFS).
    const SimTime start = tn - SimTime::from_seconds(300.0 / netmodel::kReferencePropagationVelocity);
    CHECK(tf == start + SimTime::from_seconds(3000.0 / netmodel::kReferencePropagationVelocity));
    // Finding W21, 2026-12-21: the reference's radio stages divide by `PROP_VELOCITY = 3.0E+08`,
    // not by the physical constant, so 300 m is a flight of EXACTLY one microsecond and 3000 m of
    // exactly ten. That is not a coincidence of this test: `wlan_propdel.ps.c:23-24` builds the
    // standard's 300 m / 1 us rule on the identity (`/* i.e. PROP_VELOCITY * 1 usec = 300 m */`),
    // which holds only at 3.0E+08. These figures were 1 000 692 and 10 006 923 ps.
    CHECK((tn - start).ps() == 1'000'000);
    CHECK((tf - start).ps() == 10'000'000);
    CHECK(tf > tn);
    // Nine microseconds of difference, which in 802.11b is almost half a slot time: enough for
    // the nearer station to win a contention the further one is still blind to.
    // W21: 2700 m at the reference's 3.0e8 is exactly 9 us; it was 9 006 231 ps.
    CHECK((tf - tn).ps() == 9'000'000);

    // And the sender's own transmitter busy statistic rose at `start`, before either receiver.
    const auto* busy = s.n().local_stat(a.tx, stat::kRadioTxBusy);
    REQUIRE(busy != nullptr);
    SimTime tx_rise = SimTime::max();
    for (const auto& sm : *busy)
        if (sm.value > 0.0) {
            tx_rise = sm.time;
            break;
        }
    CHECK(tx_rise == start);
    CHECK(tx_rise < tn);
}

TEST_CASE("a receiver out of the group is never reached at all", "[wireless][medium]") {
    // The closure stage is what makes "out of range" mean "does not interact", as opposed to
    // "interacts weakly". With a 500 m range the 1000 m station gets no reception events.
    Scenario s;
    PipelineDefaults d;
    d.max_range_m = 500.0;
    d.rx_power_threshold_w = 0.0;
    s.s().install_standard_pipeline(d);

    StationOptions sender = ad_hoc(0.0, 1, kBroadcastAddr);
    sender.interarrival = "constant (0.5)";
    sender.start_time = 1.0;
    (void)s.b().add_station("a", sender);
    StationOptions outside = ad_hoc(1000.0, 2, 1);
    outside.start_time = -1.0;
    outside.interarrival = "constant (1000.0)";
    auto b = s.b().add_station("b", outside);

    REQUIRE(s.n().run_until(SimTime::from_seconds(3.0)).has_value());
    const auto* samples = s.n().local_stat(b.rx, stat::kRadioRxPower);
    REQUIRE(samples != nullptr);
    // Only the single 0.0 the receiver writes when it registers the statistic.
    for (const auto& sm : *samples) CHECK(sm.value == 0.0);
    RadioReceiver* rxb = s.rx_of(b);
    REQUIRE(rxb != nullptr);
    CHECK(rxb->accepted() == 0);
    CHECK(rxb->rejected() == 0);
    // Finding W18, 2026-12-21: REWRITTEN. This asserted that the network as a whole still began
    // receptions because the sender's own receiver was in its group. It is not any more
    // (`wlan_rxgroup.ps.c:116-120`), and b is out of the group, so with no other receiver reachable
    // not one reception begins anywhere.
    CHECK(s.s().receptions_begun() == 0);
}

TEST_CASE("two overlapping transmissions interfere and both are lost", "[wireless][medium]") {
    // Two stations placed symmetrically either side of a third, each hidden from the other by a
    // range limit, so carrier sense cannot save them. Their frames collide at the middle
    // station and the equal received power drops the segment SINR to just under 0 dB.
    // PIN MOVED 2026-12-23 (finding W27), towards the reference. The case ran at 1 Mbit/s, where
    // a textbook dpsk at the bare SINR lost both frames. The ber stage is now the reference's
    // wlan_ber.ps.c, which at 1 Mbit/s adds 10.41 dB of processing gain: the reference's dpsk at
    // 10.4 dB is a small ratio and a 1 Mbit/s frame survives an equal-power interferer - the
    // second section below pins that. At 11 Mbit/s there is no gain, and the reference's cck_11
    // table at 0 dB (below its first sample, so its 5 dB value, 0.0081 per bit) is a bit error
    // ratio no zero-tolerance receiver accepts: the case runs there now, as it was meant to.
    auto run = [](double rate, std::uint64_t& begun, std::uint64_t& rejected, std::uint64_t& delivered,
                  std::uint64_t seed = 1) {
        Scenario s(seed);
        PipelineDefaults d;
        d.max_range_m = 600.0;
        s.s().install_standard_pipeline(d);

        StationOptions left = ad_hoc(-500.0, 1, 3);
        left.interarrival = "constant (0.2)";
        left.start_time = 1.0;
        left.data_rate_bps = rate;
        (void)s.b().add_station("left", left);
        StationOptions right = ad_hoc(500.0, 2, 3);
        right.interarrival = "constant (0.2)";
        right.start_time = 1.0;  // the same instant, so they always overlap
        right.data_rate_bps = rate;
        (void)s.b().add_station("right", right);
        StationOptions middle = ad_hoc(0.0, 3, kBroadcastAddr);
        middle.start_time = -1.0;
        middle.interarrival = "constant (1000.0)";
        middle.data_rate_bps = rate;
        auto m = s.b().add_station("middle", middle);

        REQUIRE(s.n().run_until(SimTime::from_seconds(2.0)).has_value());
        CHECK(s.n().errors().empty());
        WlanMac* mm = s.mac_of(m);
        REQUIRE(mm != nullptr);
        begun = s.s().receptions_begun();
        rejected = s.s().receptions_rejected();
        delivered = mm->msdus_delivered();
    };

    SECTION("at 11 Mbit/s, no processing gain: the collision destroys the frames") {
        std::uint64_t begun = 0, rejected = 0, delivered = 0;
        run(11e6, begun, rejected, delivered);
        // The middle station saw receptions begin and rejected them.
        CHECK(begun > 0);
        CHECK(rejected > 0);
        // A few frames may still get through when a retry happens to find the medium alone,
        // which is exactly what binary exponential backoff is for; what must not happen is that
        // everything gets through as if there were no collision.
        CHECK(delivered < begun);
    }
    SECTION("at 1 Mbit/s, 10.41 dB of processing gain: an equal-power interferer is survived") {
        // Both colliding frames decode here. The reference's receiver would lock onto the first
        // and take the second as noise (wlan_power.ps.c:178-179, finding W19, open), so there one
        // of the two survives and here both do: that is W19's difference, not this stage's.
        //
        // "Survived" is not "never an error": at 0 dB with the gain the bit error ratio is about
        // 8e-6, so a frame of some thousand bits is now and then rejected, and retried. Until
        // 2026-12-31 this section ran one seed and asserted exactly zero rejections, which was
        // that seed's draw. MEASURED 2026-12-31, GCC 15.2 Release at 962e0e2b, under 20 re-draws
        // of the random streams (sim/docs/rng.md): 0, 1 or 2 rejections of 35 receptions begun,
        // 10 of 700 in all (1.4 %), in 8 of the 20; and all ten MSDUs delivered in every one. So,
        // over a fixed set of eight seeds: every MSDU is delivered in each, and the rejections
        // are under 5 % of the receptions begun -- against 10 to 18 of 40 to 48 at 11 Mbit/s.
        std::uint64_t all_begun = 0, all_rejected = 0;
        for (std::uint64_t seed = 1; seed <= 8; ++seed) {
            INFO("seed " << seed);
            std::uint64_t begun = 0, rejected = 0, delivered = 0;
            run(1e6, begun, rejected, delivered, seed);
            CHECK(begun > 0);
            CHECK(delivered == 10);  // five from each side
            all_begun += begun;
            all_rejected += rejected;
        }
        INFO(all_rejected << " rejected of " << all_begun << " begun");
        CHECK(all_rejected * 20 < all_begun);
    }
}

// Finding K152: a receiver whose node is disabled. A frame whose first bit finds the node disabled
// is noise -- the receiver does not lock on to it (`wlan_power.ps.c:144-149`) -- and a frame it
// locked on to is refused if the node is disabled before its last bit (`wlan_ecc.ps.c:61-63`):
// handed up with `Accept` cleared, as every locked-on frame the ecc stage refuses is (fact 32), so
// the MAC does not acknowledge it. From the recovery on, frames lock and are delivered again.
TEST_CASE("K152 a radio whose node is disabled locks on to nothing and accepts nothing", "[wireless][medium][k152]") {
    const auto samples = [](Scenario& s, ObjId module, std::string_view name) {
        std::vector<process::Sample> out;
        if (const auto* m = s.n().module(module))
            for (const auto& st : m->stats())
                if (st.name == name) out.insert(out.end(), st.samples.begin(), st.samples.end());
        return out;
    };
    const auto build = [](Scenario& s) {
        auto a = s.b().add_station("a", ad_hoc(0.0, 1, 2));
        StationOptions bo = ad_hoc(100.0, 2, 1);
        bo.start_time = -1.0;
        bo.interarrival = "constant (1000.0)";
        auto b = s.b().add_station("b", bo);
        return std::pair{a, b};
    };
    // The baseline: where a's first frame is at b.
    SimTime first_start, first_end;
    {
        Scenario s;
        auto [a, b] = build(s);
        REQUIRE(s.n().run_until(SimTime::from_seconds(2.0)).has_value());
        REQUIRE(s.rx_of(b)->rejected() == 0);
        bool on = false;
        for (const auto& sm : samples(s, b.rx, stat::kRadioRxBusy)) {
            if (sm.value == 1.0 && !on) {
                on = true;
                first_start = sm.time;
            } else if (sm.value == 0.0 && on) {
                first_end = sm.time;
                break;
            }
        }
        REQUIRE(first_end > first_start);
    }
    // b's node fails in the middle of that frame and recovers at 1.45 s.
    const SimTime fail_at = SimTime::from_ps(first_start.ps() + (first_end.ps() - first_start.ps()) / 2);
    const SimTime recover_at = SimTime::from_seconds(1.45);
    Scenario s;
    auto [a, b] = build(s);
    REQUIRE(s.n().fail(b.node, fail_at));
    REQUIRE(s.n().recover(b.node, recover_at));
    REQUIRE(s.n().run_until(recover_at, false).has_value());
    CHECK(s.n().errors().empty());
    WlanMac* mb = s.mac_of(b);
    REQUIRE(mb != nullptr);
    // Nothing was delivered while the node was down: the first frame was refused at its end, and
    // every reception that began during the outage was noise.
    CHECK(mb->msdus_delivered() == 0);
    CHECK(s.rx_of(b)->accepted() == 0);
    CHECK(s.rx_of(b)->rejected() > 1);
    CHECK(s.mac_of(a)->retries() > 0);
    // The receiver locked on to the first frame -- its node was up at the first bit, so the
    // frame's throughput is written at its start -- and to nothing that began while it was down.
    std::size_t locked_first = 0, locked_during = 0;
    for (const auto& sm : samples(s, b.rx, stat::kRadioRxThroughputBits)) {
        if (sm.value <= 0.0) continue;
        if (sm.time == first_start) ++locked_first;
        else if (sm.time > first_start && sm.time < recover_at) ++locked_during;
    }
    CHECK(locked_first == 1);
    CHECK(locked_during == 0);
    // From the recovery on, frames lock and are delivered again.
    REQUIRE(s.n().run_until(SimTime::from_seconds(2.5)).has_value());
    CHECK(s.n().errors().empty());
    CHECK(mb->msdus_delivered() > 0);
    CHECK(s.rx_of(b)->accepted() > 0);
}

TEST_CASE("W62 the received power leaves out what the channel match made noise when asked, nothing otherwise",
          "[wireless][medium][w62]") {
    // a sends on channel 1. b listens on channel 3, which overlaps it (|3 - 1| <= 4), so every
    // frame of a reaches b as noise (wlan_chanmatch: frequencies differ); c listens on channel 1
    // and locks on. With the flag off b's statistic shows a's power, the sum it has always been;
    // with it on (what refport::install_wlan_stages sets) b's stays at 0 and c's does not.
    const auto positive = [](Scenario& s, ObjId rx) {
        std::size_t n = 0;
        if (const auto* samples = s.n().local_stat(rx, stat::kRadioRxPower))
            for (const auto& sm : *samples)
                if (sm.value > 0.0) ++n;
        return n;
    };
    for (const bool matched_only : {false, true}) {
        Scenario s;
        s.s().set_rx_power_counts_channel_matched(matched_only);
        (void)s.b().add_station("a", ad_hoc(0.0, 1, kBroadcastAddr));
        StationOptions bo = ad_hoc(100.0, 2, 1);
        bo.channel = 3;
        bo.start_time = -1.0;
        auto b = s.b().add_station("b", bo);
        StationOptions co = ad_hoc(-100.0, 3, 1);
        co.start_time = -1.0;
        auto c = s.b().add_station("c", co);
        REQUIRE(s.n().run_until(SimTime::from_seconds(2.0)).has_value());
        CHECK(s.n().errors().empty());
        INFO("matched_only " << matched_only << ": b " << positive(s, b.rx) << ", c " << positive(s, c.rx));
        CHECK(s.rx_of(b)->accepted() == 0);
        CHECK(s.rx_of(c)->accepted() >= 10);
        CHECK(positive(s, c.rx) >= 10);
        if (matched_only)
            CHECK(positive(s, b.rx) == 0);
        else
            CHECK(positive(s, b.rx) >= 10);
    }
}

// Finding W63: the medium takes the network's placement on the earth from its top object at the
// start of the run; a network that declares none keeps flat metres. The distances measured through
// it are held by netmodel's and test_pipeline.cpp's cases.
TEST_CASE("the medium reads the network's placement on the earth from its top object (W63)", "[wireless][medium]") {
    for (int placed = 0; placed < 2; ++placed) {
        Scenario s;
        if (placed == 1) {
            s.n().set_attr(0, netmodel::kCornerLatitudeAttr, process::AttrValue{25.11876379690947});
            s.n().set_attr(0, netmodel::kCornerLongitudeAttr, process::AttrValue{-53.55189845474614});
        }
        auto a = s.b().add_station("a", ad_hoc(0.0, 1, 2));
        StationOptions bo = ad_hoc(100.0, 2, 1);
        bo.start_time = -1.0;
        auto b = s.b().add_station("b", bo);
        (void)a;
        (void)b;
        REQUIRE(s.n().run_until(SimTime::from_seconds(1.5)).has_value());
        CHECK(s.n().errors().empty());
        INFO("placed " << placed);
        if (placed == 0) {
            CHECK(earth_anchor_of(s.n()) == std::nullopt);
            CHECK(s.s().earth_anchor() == nullptr);
        } else {
            const auto want = netmodel::EarthAnchor{false, 25.11876379690947, -53.55189845474614};
            CHECK(earth_anchor_of(s.n()) == want);
            REQUIRE(s.s().earth_anchor() != nullptr);
            CHECK(*s.s().earth_anchor() == want);
        }
    }
    // A degree grid on the top object places x and y as longitude and latitude.
    Scenario d;
    d.n().set_attr(0, netmodel::kGridUnitAttr, process::AttrValue{std::string("degrees")});
    CHECK(earth_anchor_of(d.n()) == netmodel::EarthAnchor{true, 0.0, 0.0});
}
