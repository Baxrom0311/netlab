// The two gate models on a world whose events an EventPort runs (sim/docs/ns3host.md, "A world on
// a port"): the same traces, MCS and goodput as native ns-3.46, as for a world that is a kernel
// module of its own.
#include <catch2/catch_test_macros.hpp>

#include "hosted_runs.hpp"
#include "kernel_port.hpp"

using namespace ns3host_test;
namespace sc = ns3host_scenario;

TEST_CASE("ns3host port: p2p on a port equals native ns-3.46 trace for trace", "[ns3host][port][p2p]") {
    for (const sc::P2pParams p : {sc::P2pParams{}, sc::P2pParams{.seed = 3, .run = 7}}) {
        const Digests native = native_p2p(p);
        TraceRecorder ev, model;
        netlab::kernel::Simulation sim(netlab::kernel::Config{});
        KernelPort port(sim);
        sc::P2pParams params = p;
        netlab::ns3host::World w(port, {netlab::ns3host::Uniform::mrg32k3a, event_hook(ev)});
        port.attach(&w);
        w.run_in([&] { sc::BuildP2p(params, model); });
        REQUIRE(sim.run_to_completion());
        w.destroy();
        CHECK(digests(ev, w.event_count(), model) == native);
    }
}

TEST_CASE("ns3host port: 802.11ax on a port equals the world that is its own module", "[ns3host][port][wifi]") {
    sc::WifiHeParams p;
    p.distance_m = 5.0;
    const WifiRun own = hosted_wifi(p);
    TraceRecorder ev, model;
    sc::WifiHeResult res;
    sc::WifiHeCtx ctx{};
    netlab::kernel::Simulation sim(netlab::kernel::Config{});
    KernelPort port(sim);
    netlab::ns3host::World w(port, {netlab::ns3host::Uniform::mrg32k3a, event_hook(ev)});
    port.attach(&w);
    w.run_in([&] { sc::BuildWifiHe(p, model, res, ctx); });
    REQUIRE(sim.run_to_completion());
    w.destroy();
    CHECK(digests(ev, w.event_count(), model) == own.d);
    CHECK(res.rx_bytes == own.res.rx_bytes);
    CHECK(res.dominant_mcs() == own.res.dominant_mcs());
}
