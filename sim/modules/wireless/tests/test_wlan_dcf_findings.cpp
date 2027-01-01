// Findings W40 to W46 of sim/docs/reference-findings.md, as tests.
//
// All seven were found on 2026-12-23 by the first comparison of this module against runs of the
// reference simulator's own WLAN models (validation case `wlan-dcf-two-station`, twenty runs, and
// one probe run at a second operating point for W40). Each test below pins what this module does
// and says, next to the number, what the reference does. A fix therefore fails the test that
// describes it, and moves the number to the reference's - which is what makes the register entry
// and the code impossible to change apart. A fixed finding's test is rewritten to the fixed
// behaviour, and says so: W40 to W43 and W46 on 2026-12-24 (W47's test is in test_error_rate.cpp).
//
// The reference figures are the capture's: sim/validation/reference/wlan-dcf-two-station/opnet.ref
// and sim/validation/cases/wlan-dcf-two-station.md section 3.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "test_helpers.hpp"

using namespace netlab;
using namespace netlab::wireless;
using namespace netlab::wireless::test;

namespace {

// The validation case's two stations: 10 m apart, 11 Mbit/s DSSS, no access point, 1000-bit MSDUs.
StationOptions dcf_station(double x, std::int64_t address, std::int64_t dest, const char* interarrival,
                           double start) {
    StationOptions o;
    o.phy = PhyType::DsssLong;
    o.address = address;
    o.position = Position{x, 0, 0};
    o.data_rate_bps = 11'000'000.0;
    o.channel = 1;
    o.traffic_destination = dest;
    o.packet_size = "constant (1000)";
    o.interarrival = interarrival;
    o.start_time = start;
    o.buffer_bits = 256'000;
    return o;
}

double largest(const std::vector<double>& v) { return v.empty() ? 0.0 : *std::max_element(v.begin(), v.end()); }

}  // namespace

TEST_CASE("W40: a contention window follows every acknowledged frame, queue empty or not",
          "[findings][w40]") {
    // One MSDU every 800 us. An exchange takes 303.273 + 10 + 304 us and the DIFS after it 50 us,
    // so the medium has been idle for a DIFS 667.3 us after each arrival, 132.7 us before the next.
    //
    // The reference (probe run of 2026-12-23, seed 1415, 2 s) then backs off for a contention
    // window whether or not anything is queued: it wrote `Backoff Slots` 1944 times, the second
    // MSDU - which arrived at 0.1008 s, inside the first window of 23 slots - went out at
    // 0.101127339 s with a media access delay of 327.339 us, and with a mean window of 310 us the
    // station cannot keep up with 1250 MSDUs a second: 1945 of the 2376 offered were delivered.
    //
    // REWRITTEN 2026-12-24 when W40 was fixed. Until then this test pinned the defect: 0 writes,
    // a media access delay of 0 on every frame, 2375 delivered. Ours now owes the window
    // (`cw_required_`), defers into it from FRM_END with nothing queued, and goes to IDLE only
    // when it has run out. MEASURED, Debug ASan/UBSan GCC 15.2.0, 2026-12-24: 1950 writes, 1951
    // delivered, a largest media access delay of 0.254749 s - 0.254284 s since W32, whose buffer
    // admits one MSDU fewer, so the last one waits one exchange less. Our window draws are not the
    // reference's - the streams differ - so the second MSDU's delay is a different whole number
    // of slots less the same 132.66 us: 27 slots here, 23 there.
    //
    // RE-PINNED 2026-12-31, a re-draw and not a change of behaviour: a process's random stream is
    // keyed by its name and no longer by its object id (sim/docs/rng.md, "A stream is keyed by a
    // name"), so the windows drawn are others: 1932 writes and 1932 delivered where there were
    // 1950 and 1951, 15 slots for the second MSDU where there were 27, a largest delay of
    // 0.252947 s where 0.254284 s. Under 20 re-draws of the streams (GCC 15.2 Release at
    // 962e0e2b) the writes are 1930 to 1960 and the largest delay 0.2490 to 0.2585 s. The
    // comparisons with the reference's figures below are unchanged and hold as before.
    Scenario s(1415);
    auto a = s.b().add_station("a", dcf_station(0.0, 1, 2, "constant (0.0008)", 0.1));
    auto b = s.b().add_station("b", dcf_station(10.0, 2, 1, "constant (1)", 1000.0));
    REQUIRE(s.n().run_until(SimTime::from_seconds(2.0)).has_value());
    CHECK(s.n().errors().empty());

    const std::size_t writes = s.stat_count(a.mac, stat::kBackoffSlots);
    CHECK(writes == 1932);                                                   // reference: 1944
    CHECK(std::abs(static_cast<double>(writes) - 1944.0) < 0.01 * 1944.0);
    const auto mad = s.stat_values(a.mac, stat::kMediaAccessDelay);
    REQUIRE(mad.size() >= 2);
    // The reference's 327.339 us is 23 slots of 20 us less 132.661 us; ours is 15 less the same.
    CHECK(mad[1] == Catch::Approx(15 * 20e-6 - 132.660606e-6).margin(1e-12)); // reference: 23 slots
    const double worst = largest(mad);
    CHECK(worst == Catch::Approx(0.252946513625).epsilon(1e-9));              // reference: 0.2532 s
    CHECK(std::abs(worst - 0.2532) < 0.02 * 0.2532);
    const auto delivered = s.sink_received(b);
    CHECK(delivered == 1932);                                                // reference: 1945
    CHECK(std::abs(static_cast<double>(delivered) - 1945.0) < 0.01 * 1945.0);
}

TEST_CASE("W32: the buffer counts the MSDU in service, so the queue tops out at Buffer Size",
          "[findings][w32]") {
    // The 800 us probe point of W40, where the 256 000-bit buffer fills with 1000-bit MSDUs. The
    // reference's probe run (staged export `staging-cw/seed-1415.txt`, 2026-12-23) holds `Queue Size`
    // at 256 at most, and so does the reference's own MAC in this kernel (`netlab-validate run-stats
    // wlan-dcf-two-station-refmac --seed 1415` with the case at 0.0008 s and 2 s, 2026-12-24); ours
    // reached 257, because its `Buffer Size` test summed the waiting queue without the MSDU in
    // service, which the reference's `total_hlpk_size` keeps until the MSDU completes. MEASURED,
    // Debug ASan/UBSan GCC 15.2.0, 2026-12-24: 257 before the fix and 256 after; buffer-overflow
    // drops 169 before and 170 after, the reference's probe 176 and its MAC here 157.
    //
    // RE-PINNED 2026-12-31, a re-draw: 188 drops where there were 170, the station's stream being
    // keyed by its name now (sim/docs/rng.md, "A stream is keyed by a name"); 160 to 190 under
    // 20 re-draws of the streams (GCC 15.2 Release at 962e0e2b). The queue's ceiling, which is what the finding is about, is 256
    // under every one.
    Scenario s(1415);
    auto a = s.b().add_station("a", dcf_station(0.0, 1, 2, "constant (0.0008)", 0.1));
    (void)s.b().add_station("b", dcf_station(10.0, 2, 1, "constant (1)", 1000.0));
    REQUIRE(s.n().run_until(SimTime::from_seconds(2.0)).has_value());
    CHECK(largest(s.stat_values(a.mac, stat::kQueueSize)) == 256.0);           // reference: 256
    CHECK(s.mac_of(a)->dropped_overflow() == 188);                        // reference: 176
}

TEST_CASE("W41, W42: the traffic statistics count a frame at its packet's total, PLCP overhead "
          "included and at the frame's own rate",
          "[findings][w41][w42]") {
    Scenario s(1415);
    auto a = s.b().add_station("a", dcf_station(0.0, 1, 2, "constant (0.01)", 0.1));
    auto b = s.b().add_station("b", dcf_station(10.0, 2, 1, "constant (1)", 1000.0));
    REQUIRE(s.n().run_until(SimTime::from_seconds(0.5)).has_value());
    CHECK(s.n().errors().empty());
    REQUIRE(s.sink_received(b) == 40);

    // The reference's packet carries the PLCP preamble and header as bits at the frame's own rate,
    // and that total is what every one of these statistics is written with:
    //   data  1000 + 224 + 192e-6 x 11e6 = 3336        ACK  112 + 192e-6 x 1e6 = 304
    // REWRITTEN 2026-12-24 when W41 and W42 were fixed. Until then this pinned 1224 and 112 on
    // transmit (the MAC frame alone, W41) and 3344 for the ACK on receive (its air time at the
    // CHANNEL's 11 Mbit/s, W42).
    CHECK(largest(s.stat_values(a.mac, stat::kDataTrafficSentBits)) == 3336.0);     // reference: 3336
    CHECK(largest(s.stat_values(b.mac, stat::kControlTrafficSentBits)) == 304.0);   // reference: 304
    CHECK(largest(s.stat_values(b.mac, stat::kDataTrafficRcvdBits)) == 3336.0);     // reference: 3336
    CHECK(largest(s.stat_values(a.mac, stat::kControlTrafficRcvdBits)) == 304.0);   // reference: 304
}

TEST_CASE("W43, W46: AP Connectivity is the BSS identifier or -1, and Management Traffic Sent "
          "exists on access points only",
          "[findings][w43][w46]") {
    // REWRITTEN 2026-12-24 when W43 and W46 were fixed. Until then this pinned the defects: AP
    // Connectivity 0 for an ad-hoc station, and both Management Traffic Sent statistics present on
    // a station that is not an access point.
    {
        Scenario s(1415);
        auto a = s.b().add_station("a", dcf_station(0.0, 1, 2, "constant (0.01)", 0.1));
        auto b = s.b().add_station("b", dcf_station(10.0, 2, 1, "constant (1)", 1000.0));
        REQUIRE(s.n().run_until(SimTime::from_seconds(0.2)).has_value());

        // W43: the reference writes WLANC_AP_UNCONNECTED, -1, for a station of an independent BSS.
        const auto conn = s.stat_values(a.mac, stat::kApConnectivity);
        REQUIRE(conn.size() == 1);
        CHECK(conn[0] == -1.0);                                                  // reference: -1

        // W46: the reference registers the two Management Traffic Sent statistics on access points
        // only - the result file of a station holds no such vector at all, where it holds an empty
        // one for Management Traffic Rcvd.
        for (const auto& st : {a, b}) {
            CHECK(s.n().local_stat(st.mac, stat::kMgmtTrafficSentBits) == nullptr);     // reference: absent
            CHECK(s.n().local_stat(st.mac, stat::kMgmtTrafficSentPackets) == nullptr);  // reference: absent
            CHECK(s.n().local_stat(st.mac, stat::kMgmtTrafficRcvdBits) != nullptr);
            CHECK(s.n().local_stat(st.mac, stat::kMgmtTrafficRcvdPackets) != nullptr);
        }
    }
    {
        // An infrastructure BSS: the BSS identifier, written once at initialisation by the access
        // point and by its member (`wlan_mac.pr.c:8580`), and not again when the member hears its
        // first beacon - the reference writes it again only on finding a new access point
        // (`:8979`). Read from the reference's source; the capture has no infrastructure run.
        Scenario s(1415);
        StationOptions ap = dcf_station(0.0, 100, 1, "constant (1000)", 1000.0);
        ap.bss_id = 7;
        ap.access_point = true;
        ap.beacon_interval = SimTime::from_seconds(0.02);
        StationOptions m = dcf_station(10.0, 1, 100, "constant (1000)", 1000.0);
        m.bss_id = 7;
        auto a = s.b().add_station("ap", ap);
        auto b = s.b().add_station("m", m);
        REQUIRE(s.n().run_until(SimTime::from_seconds(0.2)).has_value());
        CHECK(s.n().errors().empty());
        REQUIRE(s.mac_of(b)->associated());
        for (const auto& st : {a, b}) {
            const auto conn = s.stat_values(st.mac, stat::kApConnectivity);
            REQUIRE(conn.size() == 1);
            CHECK(conn[0] == 7.0);
        }
        CHECK(s.n().local_stat(a.mac, stat::kMgmtTrafficSentBits) != nullptr);
        CHECK(s.n().local_stat(b.mac, stat::kMgmtTrafficSentBits) == nullptr);
        CHECK(largest(s.stat_values(a.mac, stat::kMgmtTrafficSentPackets)) == 1.0);  // its beacons
    }
}

TEST_CASE("W44, W45: the transceivers' statistics have the reference's names and shapes",
          "[findings][w44][w45]") {
    // REWRITTEN 2026-12-24 when W44 and W45 were fixed. Until then this pinned the nine
    // statistics as absent and the SNR vector as one held sample a frame (40 entries, not 80).
    // Every shape below is the capture's, channel 0 of `lan.b.wlan_port_rx0` and of
    // `lan.a.wlan_port_tx0` in the staged export of seed 1415.
    Scenario s(1415);
    auto a = s.b().add_station("a", dcf_station(0.0, 1, 2, "constant (0.01)", 0.1));
    auto b = s.b().add_station("b", dcf_station(10.0, 2, 1, "constant (1)", 1000.0));
    REQUIRE(s.n().run_until(SimTime::from_seconds(0.5)).has_value());

    const auto series = [&](ObjId m, std::string_view name) {
        const auto* v = s.n().local_stat(m, name);
        REQUIRE(v != nullptr);
        return *v;
    };
    // The first data frame: first bit at 0.1 s + 10 m / 3e8 m/s, last at that + 3336 / 11e6 s.
    const double start = 0.10000003333333334, end = 0.10030330606060606;
    const auto at = [](const process::Sample& x, double t) { return x.time.seconds() == Catch::Approx(t).margin(1e-12); };

    // W45: two entries a frame, the value dated the start and `Undefined` at the end.
    const auto snr = series(b.rx, stat::kRadioRxSnr);
    REQUIRE(snr.size() == 80);                                                // reference: 80
    CHECK(at(snr[0], start));
    CHECK(snr[0].value == Catch::Approx(47.456521479187998).margin(1e-9));
    CHECK(at(snr[1], end));
    CHECK(std::isnan(snr[1].value));                                          // reference: Undefined
    // W44, the receiver.
    const auto ber = series(b.rx, stat::kRadioRxBer);
    REQUIRE(ber.size() == 80);
    CHECK((at(ber[0], start) && ber[0].value == 0.0));
    CHECK((at(ber[1], end) && std::isnan(ber[1].value)));
    const auto errs = series(b.rx, stat::kRadioRxBitErrors);
    REQUIRE(errs.size() == 40);
    CHECK((at(errs[0], end) && errs[0].value == 0.0));
    const auto loss = series(b.rx, stat::kRadioRxLoss);
    REQUIRE(loss.size() == 40);
    CHECK((at(loss[0], end) && loss[0].value == 0.0));
    const auto coll = series(b.rx, stat::kRadioRxCollision);
    REQUIRE(coll.size() == 1);                                                // reference: one 0 at t = 0
    CHECK((coll[0].time == SimTime{} && coll[0].value == 0.0));
    const auto rx_bits = series(b.rx, stat::kRadioRxThroughputBits);
    REQUIRE(rx_bits.size() == 81);
    CHECK((rx_bits[0].time == SimTime{} && rx_bits[0].value == 0.0));
    CHECK((at(rx_bits[1], start) && rx_bits[1].value == 3336.0));
    CHECK((at(rx_bits[2], end) && rx_bits[2].value == 0.0));
    const auto rx_pk = series(b.rx, stat::kRadioRxThroughputPackets);
    REQUIRE(rx_pk.size() == 81);
    CHECK((rx_pk[1].value == 1.0 && rx_pk[2].value == 0.0));
    CHECK(largest(s.stat_values(a.rx, stat::kRadioRxThroughputBits)) == 304.0);  // the ACK
    // W44, the transmitter: from 0.1 s exactly to 3336 / 11e6 s later.
    for (const auto& [name, v] : {std::pair{stat::kRadioTxThroughputBits, 3336.0},
                                  std::pair{stat::kRadioTxThroughputPackets, 1.0},
                                  std::pair{stat::kRadioTxUtilization, 100.0}}) {
        INFO(name);
        const auto tx = series(a.tx, name);
        REQUIRE(tx.size() == 81);
        CHECK((tx[0].time == SimTime{} && tx[0].value == 0.0));
        CHECK((at(tx[1], 0.1) && tx[1].value == v));
        CHECK((at(tx[2], 0.10030327272727273) && tx[2].value == 0.0));
    }
}
