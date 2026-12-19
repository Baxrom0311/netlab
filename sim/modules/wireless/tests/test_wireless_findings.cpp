// The disagreements with the reference recorded in sim/docs/reference-findings.md as findings
// W1 to W17, each closed here by a test that fails on the behaviour the finding describes.
//
// Every expected number in this file is derived from the measured 802.11b constants
// (SIFS 10 us, slot 20 us, DIFS 50 us, long PLCP preamble 192 us, ACK and CTS 112 bits, RTS
// 160 bits, MPDU header 224 bits, control frames at the 1 Mbit/s minimum mandatory rate) and is
// written out in the test that uses it, so a reader can check the arithmetic rather than trust it.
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

StationOptions station(double x, std::int64_t address, std::int64_t dest, double rate = 11'000'000.0) {
    StationOptions o;
    o.address = address;
    o.bss_id = kBssidNotUsed;
    o.position = Position{x, 0, 0};
    o.data_rate_bps = rate;
    o.transmit_power_w = 0.005;
    o.rx_power_threshold_dbm = -95.0;
    o.traffic_destination = dest;
    o.packet_size = "constant (8184)";  // 1023 octets
    o.interarrival = "constant (0.0005)";
    o.start_time = 0.1;
    o.buffer_bits = 10'000'000;
    return o;
}

StationOptions silent(double x, std::int64_t address, std::int64_t dest) {
    StationOptions o = station(x, address, dest);
    o.start_time = -1.0;
    o.interarrival = "constant (1000.0)";
    return o;
}

}  // namespace

namespace {

// The rising and falling edges of a transmitter's `busy` statistic, i.e. every frame it put on
// the air, as (first bit, last bit).
std::vector<std::pair<SimTime, SimTime>> air_of(Scenario& s, ObjId tx) {
    std::vector<std::pair<SimTime, SimTime>> out;
    const auto* sm = s.n().local_stat(tx, stat::kRadioTxBusy);
    if (sm == nullptr) return out;
    SimTime up{};
    bool on = false;
    for (const auto& x : *sm) {
        if (x.value > 0.0 && !on) {
            up = x.time;
            on = true;
        } else if (x.value == 0.0 && on) {
            out.emplace_back(up, x.time);
            on = false;
        }
    }
    return out;
}

}  // namespace

// ---- W14: the receiver-idle clock's initial value (REFUTED) -----------------------------------

TEST_CASE("W14 refuted: the first frame of a run waits a DIFS on the NAV, not on the idle clock",
          "[wireless][findings][W14]") {
    // Finding W14 recorded that the reference starts its receiver-idle clock two DIFS before time
    // zero while ours starts it at the current time, and claimed the observable was that "an MSDU
    // offered in the first DIFS of a run goes straight out there and waits here".
    //
    // The observable is false, and this test is what shows it. The reference's deference condition
    // has TWO idle terms - the medium must have been idle for a DIFS measured from the
    // receiver-idle clock AND from the NAV - and the same init block that puts the idle clock two
    // DIFS in the past puts the NAV at zero. Zero is the later of the two, so the NAV term is
    // strictly the tighter one and the idle clock's initial value cannot decide anything before
    // the first reception; after a reception both models set the idle clock to the current time.
    // Starting it two DIFS early was tried here and moved nothing at all.
    //
    // So the behaviour to pin is the one both models have: an MSDU offered at t = 0 reaches the
    // air at exactly one DIFS, held by the NAV term.
    Scenario s;
    StationOptions o = station(0.0, 1, 2);
    o.start_time = 0.0;                   // the first MSDU is offered at t = 0 exactly
    o.interarrival = "constant (0.01)";
    auto a = s.b().add_station("a", o);
    (void)s.b().add_station("b", silent(5.0, 2, 1));
    REQUIRE(s.n().run_until(SimTime::from_seconds(0.05)).has_value());

    const auto air = air_of(s, a.tx);
    REQUIRE(!air.empty());
    // One DIFS = SIFS + 2 * slot = 10 + 40 = 50 us, and not a picosecond more: no backoff is
    // drawn for a first attempt whose deference completed.
    CHECK(air.front().first.ps() == 50'000'000);
}

// ---- W12: the eighth global statistic ---------------------------------------------------------

TEST_CASE("W12: Wireless LAN.Network Load is registered per BSS and written on every enqueue",
          "[wireless][findings][W12]") {
    // The reference registers EIGHT global statistics, not the seven this module declared. The
    // eighth, "Wireless LAN.Network Load (bits/sec)", is dimensioned on the BSS id, and it is
    // written with the MSDU's size and then zero inside the function that puts an MSDU on the
    // higher-layer queue - so one sample pair per accepted MSDU, per BSS.
    // (wireless_lan/wlan_mac.pr.m, the Oms_Dim_Stat_Reg call among the statistic registrations
    // and the pair of Oms_Dim_Stat_Write calls at the end of the enqueue function.)
    Scenario s;
    StationOptions a_opt = station(0.0, 1, 2);
    a_opt.bss_id = 7;
    a_opt.interarrival = "constant (0.01)";
    StationOptions b_opt = silent(5.0, 2, 1);
    b_opt.bss_id = 7;
    auto a = s.b().add_station("a", a_opt);
    (void)s.b().add_station("b", b_opt);
    REQUIRE(s.n().run_until(SimTime::from_seconds(1.0)).has_value());

    WlanMac* ma = s.mac_of(a);
    REQUIRE(ma != nullptr);

    // The series exists at all, under the BSS id as its dimension key.
    const auto per_bss = s.n().global_stat(stat::kGlobalNetworkLoad, 7);
    REQUIRE(!per_bss.empty());
    // One value/zero pair per MSDU the station accepted, and every non-zero sample is an MSDU
    // size. The undimensioned Load statistic is written for the SAME MSDUs, so the two agree.
    const auto load = s.n().global_stat(stat::kGlobalLoad);
    REQUIRE(!load.empty());
    CHECK(per_bss.size() == load.size());
    double net_sum = 0.0;
    std::size_t nonzero = 0;
    for (const auto& sm : per_bss) {
        if (sm.value == 0.0) continue;
        ++nonzero;
        CHECK(sm.value == 8184.0);
        net_sum += sm.value;
    }
    CHECK(nonzero == per_bss.size() / 2);
    double load_sum = 0.0;
    for (const auto& sm : load) load_sum += sm.value;
    CHECK(net_sum == load_sum);

    // And it really is keyed on the BSS: nothing was written under another BSS's key.
    CHECK(s.n().global_stat(stat::kGlobalNetworkLoad, 9).empty());
    // The run is deterministic, so the counts are exact: 91 MSDUs offered in the 0.9 s the
    // source is running, 182 samples, 91 * 8184 = 744 744 bits. Before the fix the series did
    // not exist at all and every one of these read zero.
    CHECK(nonzero == 91);
    CHECK(per_bss.size() == 182);
    CHECK(net_sum == 744'744.0);
}
