// 5G NR through 5G-LENA v4.1.1 (CTTC's nr module, the release for ns-3.46), the second import
// target of #297: one gNB and one UE, hosted, against native ns-3.46 + 5G-LENA: goodput, MCS and
// the whole trace (sim/docs/ns3host.md, "5G NR").
#include <catch2/catch_test_macros.hpp>

#include "hosted_runs.hpp"

using namespace ns3host_test;

namespace {

// Native ns-3.46 + 5G-LENA v4.1.1 (Release, GCC 15.2, shared libraries),
// ~/netlab-oracles/ns3/nr/minimal/nr_native --distance=<d>, seed 1 run 1, stop 1 s, run on this
// machine 2026-12-23. At 20 m the link carries the offered 40 Mbit/s; at 300 m the scheduler
// falls to MCS 6; at 600 m half the transport blocks are lost and the retransmissions carry the
// rest.
struct Native {
    double distance_m;
    Digests d;
    unsigned long long sent, tbs, corrupt, rx_packets, rx_bytes;
    double goodput_mbps;
    int mcs;
};
const Native kNative[] = {
    {20, {53318, 53318, 0xfc43c695a9a5a283ull, 8386, 0x891ef234132c3ed7ull}, 3000, 1198, 0, 2500, 2500000, 40.0, 28},
    {300, {53314, 53314, 0x87afb3921d5f0c4aull, 6010, 0xa9911eb639a0cfcaull}, 3000, 1198, 0, 514, 514000, 8.224, 6},
    {600, {52139, 52139, 0x00be5384b100a52bull, 4875, 0xa2a72e4756af4f9full}, 3000, 1198, 600, 65, 65000, 1.04, 0},
};

ns3host_scenario::NrParams params(double d) {
    ns3host_scenario::NrParams p;
    p.distance_m = d;
    return p;
}

}  // namespace

TEST_CASE("ns3host nr: a 5G-LENA gNB and UE hosted equal native ns-3.46 + 5G-LENA, trace for trace",
          "[ns3host][nr]") {
    for (const Native& n : kNative) {
        INFO("distance " << n.distance_m << " m");
        const ns3host_scenario::NrParams p = params(n.distance_m);
        const NrRun r = hosted_nr(p);
        CHECK(r.res.sent == n.sent);
        CHECK(r.res.tbs == n.tbs);
        CHECK(r.res.corrupt_tbs == n.corrupt);
        CHECK(r.res.rx_packets == n.rx_packets);
        CHECK(r.res.rx_bytes == n.rx_bytes);
        CHECK(r.res.goodput_mbps(p) == n.goodput_mbps);
        CHECK(r.res.dominant_mcs() == n.mcs);
        CHECK(r.d == n.d);
    }
}

TEST_CASE("ns3host nr: two worlds on two threads equal each alone", "[ns3host][nr]") {
    const NrRun a = hosted_nr(params(20)), b = hosted_nr(params(600));
    netlab::kernel::Config cfg;
    cfg.partitions = 2;
    cfg.threads = 2;
    netlab::kernel::Simulation sim(cfg);
    HostedNr x(sim, 0, params(20)), y(sim, 1, params(600));
    REQUIRE(sim.run_to_completion());
    CHECK(x.finish().d == a.d);
    CHECK(y.finish().d == b.d);
}

TEST_CASE("ns3host nr: a 5G-LENA world beside an 802.11ax world, on two threads", "[ns3host][nr]") {
    ns3host_scenario::WifiHeParams wp;
    wp.distance_m = 20;
    const NrRun a = hosted_nr(params(300));
    const WifiRun b = hosted_wifi(wp);
    netlab::kernel::Config cfg;
    cfg.partitions = 2;
    cfg.threads = 2;
    netlab::kernel::Simulation sim(cfg);
    HostedNr x(sim, 0, params(300));
    HostedWifi y(sim, 1, wp);
    REQUIRE(sim.run_to_completion());
    CHECK(x.finish().d == a.d);
    CHECK(y.finish().d == b.d);
}
