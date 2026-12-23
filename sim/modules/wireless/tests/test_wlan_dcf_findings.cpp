// Findings W40 to W46 of sim/docs/reference-findings.md, as tests.
//
// All seven were found on 2026-12-23 by the first comparison of this module against runs of the
// reference simulator's own WLAN models (validation case `wlan-dcf-two-station`, twenty runs, and
// one probe run at a second operating point for W40). Each test below pins what this module does
// and says, next to the number, what the reference does. A fix therefore fails the test that
// describes it, and moves the number to the reference's - which is what makes the register entry
// and the code impossible to change apart. A fixed finding's test is rewritten to the fixed
// behaviour, and says so: W40 on 2026-12-24 (W47's test is in test_error_rate.cpp).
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
    // delivered, a largest media access delay of 0.254749 s. Our window draws are not the
    // reference's - the streams differ - so the second MSDU's delay is a different whole number
    // of slots less the same 132.66 us: 27 slots here, 23 there.
    Scenario s(1415);
    auto a = s.b().add_station("a", dcf_station(0.0, 1, 2, "constant (0.0008)", 0.1));
    auto b = s.b().add_station("b", dcf_station(10.0, 2, 1, "constant (1)", 1000.0));
    REQUIRE(s.n().run_until(SimTime::from_seconds(2.0)).has_value());
    CHECK(s.n().errors().empty());

    const std::size_t writes = s.stat_count(a.mac, stat::kBackoffSlots);
    CHECK(writes == 1950);                                                   // reference: 1944
    CHECK(std::abs(static_cast<double>(writes) - 1944.0) < 0.01 * 1944.0);
    const auto mad = s.stat_values(a.mac, stat::kMediaAccessDelay);
    REQUIRE(mad.size() >= 2);
    // The reference's 327.339 us is 23 slots of 20 us less 132.661 us; ours is 27 less the same.
    CHECK(mad[1] == Catch::Approx(27 * 20e-6 - 132.660606e-6).margin(1e-12)); // reference: 23 slots
    const double worst = largest(mad);
    CHECK(worst == Catch::Approx(0.254749252801).epsilon(1e-9));              // reference: 0.2532 s
    CHECK(std::abs(worst - 0.2532) < 0.02 * 0.2532);
    const auto delivered = s.sink_received(b);
    CHECK(delivered == 1951);                                                // reference: 1945
    CHECK(std::abs(static_cast<double>(delivered) - 1945.0) < 0.01 * 1945.0);
}

TEST_CASE("W41, W42: what the traffic statistics count as a frame's size", "[findings][w41][w42]") {
    Scenario s(1415);
    auto a = s.b().add_station("a", dcf_station(0.0, 1, 2, "constant (0.01)", 0.1));
    auto b = s.b().add_station("b", dcf_station(10.0, 2, 1, "constant (1)", 1000.0));
    REQUIRE(s.n().run_until(SimTime::from_seconds(0.5)).has_value());
    CHECK(s.n().errors().empty());
    REQUIRE(s.sink_received(b) == 40);

    // The reference's packet carries the PLCP preamble and header as bits at the frame's own rate,
    // and that total is what every one of these statistics is written with:
    //   data  1000 + 224 + 192e-6 x 11e6 = 3336        ACK  112 + 192e-6 x 1e6 = 304
    // W41: on transmit this module writes the MAC frame alone.
    CHECK(largest(s.stat_values(a.mac, stat::kDataTrafficSentBits)) == 1224.0);     // reference: 3336
    CHECK(largest(s.stat_values(b.mac, stat::kControlTrafficSentBits)) == 112.0);   // reference: 304
    // On receive it writes the size the medium charged, which is the air time in bits at the
    // CHANNEL's rate. For a frame sent at that rate the two agree ...
    CHECK(largest(s.stat_values(b.mac, stat::kDataTrafficRcvdBits)) == 3336.0);     // reference: 3336
    // ... W42: and for the ACK, sent at 1 Mbit/s on an 11 Mbit/s channel, 304 us x 11e6 = 3344.
    CHECK(largest(s.stat_values(a.mac, stat::kControlTrafficRcvdBits)) == 3344.0);  // reference: 304
}

TEST_CASE("W43, W46: AP Connectivity's value and Management Traffic Sent's registration",
          "[findings][w43][w46]") {
    Scenario s(1415);
    auto a = s.b().add_station("a", dcf_station(0.0, 1, 2, "constant (0.01)", 0.1));
    auto b = s.b().add_station("b", dcf_station(10.0, 2, 1, "constant (1)", 1000.0));
    REQUIRE(s.n().run_until(SimTime::from_seconds(0.2)).has_value());

    // W43: the reference writes WLANC_AP_UNCONNECTED, -1, for a station of an independent BSS
    // (and the BSS identifier for one of an infrastructure BSS).
    const auto conn = s.stat_values(a.mac, stat::kApConnectivity);
    REQUIRE(conn.size() == 1);
    CHECK(conn[0] == 0.0);                                                   // reference: -1

    // W46: the reference registers the two Management Traffic Sent statistics on access points
    // only - the result file of a station holds no such vector at all, where it holds an empty one
    // for Management Traffic Rcvd.
    CHECK(s.n().local_stat(a.mac, stat::kMgmtTrafficSentBits) != nullptr);      // reference: absent
    CHECK(s.n().local_stat(a.mac, stat::kMgmtTrafficSentPackets) != nullptr);   // reference: absent
    CHECK(s.n().local_stat(a.mac, stat::kMgmtTrafficRcvdBits) != nullptr);
    (void)b;
}

TEST_CASE("W44, W45: the transceivers' statistics", "[findings][w44][w45]") {
    Scenario s(1415);
    auto a = s.b().add_station("a", dcf_station(0.0, 1, 2, "constant (0.01)", 0.1));
    auto b = s.b().add_station("b", dcf_station(10.0, 2, 1, "constant (1)", 1000.0));
    REQUIRE(s.n().run_until(SimTime::from_seconds(0.5)).has_value());

    // W44: a reference radio receiver channel also produces these six, and a transmitter channel
    // the three after them; this module's transceivers register busy, received power and SNR, and busy.
    for (const char* name : {"radio receiver.bit error rate", "radio receiver.bit errors per packet",
                             "radio receiver.packet loss ratio", "radio receiver.collision status",
                             "radio receiver.throughput (bits/sec)",
                             "radio receiver.throughput (packets/sec)"}) {
        INFO(name);
        CHECK(s.n().local_stat(b.rx, name) == nullptr);                      // reference: present
    }
    for (const char* name : {"radio transmitter.throughput (bits/sec)",
                             "radio transmitter.throughput (packets/sec)", "radio transmitter.utilization"}) {
        INFO(name);
        CHECK(s.n().local_stat(a.tx, name) == nullptr);                      // reference: present
    }

    // W45: the reference's SNR vector is one value at the start of each reception and UNDEFINED
    // from its end, so it has two entries a frame; ours is one sample a frame, held.
    CHECK(s.stat_count(b.rx, stat::kRadioRxSnr) == 40);                      // reference: 80 entries
}
