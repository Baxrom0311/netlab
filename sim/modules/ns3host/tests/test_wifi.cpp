// The first import target of #297: 802.11ax (HeMac/HePhy), one AP and one station, hosted,
// against native ns-3.46: goodput, MCS and the whole trace (sim/docs/ns3host.md, "802.11ax").
#include <catch2/catch_test_macros.hpp>

#include <vector>

#include "hosted_runs.hpp"

using namespace ns3host_test;

namespace {

// Native ns-3.46 (Release, GCC 15.2, shared libraries), ~/netlab-oracles/ns3/host-wifi/wifi_native
// --distance=<d>, seed 1 run 1, stop 2 s, run on this machine 2026-12-23.
struct Native {
    double distance_m;
    Digests d;
    unsigned long long rx_packets, rx_bytes;
    double goodput_mbps;
    int mcs;
};
const Native kNative[] = {
    {5, {110028, 110028, 0x5b3323282eeb5087ull, 14693, 0xc015a7e9cb6d1bc0ull}, 9334, 14001000, 112.008, 11},
    {20, {97688, 97688, 0x3db52bff7fdabadbull, 9072, 0xaa2ba0fe92684aeaull}, 5675, 8512500, 68.1, 7},
    {40, {90909, 90909, 0xaca84cf273944976ull, 5663, 0xffa3dc140e467d92ull}, 3399, 5098500, 40.788, 4},
};

ns3host_scenario::WifiHeParams params(double d) {
    ns3host_scenario::WifiHeParams p;
    p.distance_m = d;
    return p;
}

}  // namespace

TEST_CASE("ns3host wifi: 802.11ax hosted equals native ns-3.46 in goodput and MCS and trace", "[ns3host][wifi]") {
    for (const Native& n : kNative) {
        INFO("distance " << n.distance_m << " m");
        const ns3host_scenario::WifiHeParams p = params(n.distance_m);
        const WifiRun r = hosted_wifi(p);
        CHECK(r.res.rx_packets == n.rx_packets);
        CHECK(r.res.rx_bytes == n.rx_bytes);
        CHECK(r.res.goodput_mbps(p) == n.goodput_mbps);
        CHECK(r.res.dominant_mcs() == n.mcs);
        CHECK(r.d == n.d);
    }
}

TEST_CASE("ns3host wifi: two worlds on two threads equal each alone", "[ns3host][wifi]") {
    const WifiRun a = hosted_wifi(params(5)), b = hosted_wifi(params(40));
    netlab::kernel::Config cfg;
    cfg.partitions = 2;
    cfg.threads = 2;
    netlab::kernel::Simulation sim(cfg);
    HostedWifi x(sim, 0, params(5)), y(sim, 1, params(40));
    REQUIRE(sim.run_to_completion());
    CHECK(x.finish().d == a.d);
    CHECK(y.finish().d == b.d);
}
