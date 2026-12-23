// The determinism gate of #297: ns-3.46's point-to-point model, hosted, against native ns-3.46
// (sim/docs/ns3host.md, "The gate").
#include <catch2/catch_test_macros.hpp>

#include <vector>

#include "hosted_runs.hpp"

using namespace ns3host_test;
using netlab::kernel::Config;
using netlab::kernel::EventOrder;
using netlab::ns3host::Uniform;

namespace {

// Native ns-3.46 (Release, GCC 15.2, shared libraries), ~/netlab-oracles/ns3/host-p2p/p2p_native,
// run on this machine 2026-12-23: seed/run -> events, event_count, event digest, model lines,
// model digest.
struct Native {
    unsigned seed;
    unsigned long long run;
    Digests d;
};
const Native kNative[] = {
    {1, 1, {7393, 7393, 0x827dd3a073c49aacull, 9197, 0x1fbbbb9dc12abc90ull}},
    {3, 7, {7393, 7393, 0x827dd3a073c49aacull, 9187, 0x758b2875bc8f7878ull}},
    {1, 2, {7393, 7393, 0x827dd3a073c49aacull, 9199, 0x16dbe4a344125ec0ull}},
};

ns3host_scenario::P2pParams params(unsigned seed, unsigned long long run) {
    ns3host_scenario::P2pParams p;
    p.seed = seed;
    p.run = run;
    return p;
}

}  // namespace

TEST_CASE("ns3host p2p: hosted equals native ns-3.46 trace for trace", "[ns3host][p2p]") {
    for (const Native& n : kNative) {
        INFO("seed " << n.seed << " run " << n.run);
        CHECK(hosted_p2p(params(n.seed, n.run)) == n.d);
        CHECK(hosted_p2p(params(n.seed, n.run), {}, Uniform::ns3) == n.d);
        CHECK(native_p2p(params(n.seed, n.run)) == n.d);  // the vendored subset run natively
    }
}

TEST_CASE("ns3host p2p: two runs are identical", "[ns3host][p2p]") {
    const Digests a = hosted_p2p(params(1, 1));
    const Digests b = hosted_p2p(params(1, 1));
    REQUIRE(a == b);
    const Digests x1 = hosted_p2p(params(5, 3), {}, Uniform::xoshiro);
    const Digests x2 = hosted_p2p(params(5, 3), {}, Uniform::xoshiro);
    REQUIRE(x1 == x2);
    REQUIRE(x1.model_digest != hosted_p2p(params(5, 3)).model_digest);  // a different generator
}

TEST_CASE("ns3host p2p: independent of partitions and threads and event order", "[ns3host][p2p]") {
    // Eight worlds, each with its own seed and run, spread over the partitions; each must give
    // what it gives alone, whatever the partitioning, the thread count and the event order.
    std::vector<Digests> alone;
    for (unsigned i = 0; i < 8; ++i) alone.push_back(hosted_p2p(params(1 + i % 3, 1 + i)));
    for (EventOrder order : {EventOrder::Source, EventOrder::Bounded, EventOrder::Lineage}) {
        for (auto [parts, threads] : {std::pair{1u, 1u}, {2u, 2u}, {4u, 4u}, {8u, 3u}, {8u, 8u}}) {
            INFO("order " << static_cast<int>(order) << " partitions " << parts << " threads " << threads);
            Config cfg;
            cfg.partitions = parts;
            cfg.threads = threads;
            cfg.order = order;
            netlab::kernel::Simulation sim(cfg);
            std::vector<std::unique_ptr<HostedP2p>> w;
            for (unsigned i = 0; i < 8; ++i)
                w.push_back(std::make_unique<HostedP2p>(sim, i % parts, params(1 + i % 3, 1 + i)));
            REQUIRE(sim.run_to_completion());
            for (unsigned i = 0; i < 8; ++i) CHECK(w[i]->finish() == alone[i]);
        }
    }
}
