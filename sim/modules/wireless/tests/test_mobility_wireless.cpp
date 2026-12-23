// WLAN stations moving under ns-3's mobility models (sim/docs/netmodel.md section 2.4): the
// trajectories come from netmodel::mobility, keyed by station name, and a run with them is
// bit-identical over 1/2/4 partitions and 1/2/4/8 threads. The medium keeps every radio node in
// one partition, so the other partitions carry the filler load of propagation_scenarios.hpp; the
// test with moving nodes on BOTH sides of a partition boundary is netmodel's ("moving nodes in
// different partitions"), because only a fixed-delay link allows it.
#include <cstdint>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "netlab/netmodel/mobility.hpp"
#include "propagation_scenarios.hpp"

using namespace netlab;
using namespace netlab::wireless;
using namespace netlab::wireless::test;
using namespace netlab::wireless::test::prop_scenarios;
namespace mob = netlab::netmodel::mobility;
namespace ns3m = netlab::netmodel::ns3;

namespace {

constexpr double kRun = 0.6;

mob::Model model_for(int i) {
    switch (i % 3) {
    case 0: {
        mob::RandomWaypoint r;
        r.params.speed = ns3m::Variable::uniform(20, 60);
        r.params.pause = ns3m::Variable::constant(0.02);
        r.params.x = ns3m::Variable::uniform(-30, 30);
        r.params.y = ns3m::Variable::uniform(-30, 30);
        r.params.z = 1.5;
        return r;
    }
    case 1: {
        mob::RandomWalk2d w;
        w.params.bounds = {-30, 30, -30, 30};
        w.params.mode = ns3m::RandomWalk2dParams::Mode::Time;
        w.params.time = SimTime::from_ms(30);
        w.params.speed = ns3m::Variable::uniform(20, 40);
        return w;
    }
    default: {
        mob::GaussMarkov g;
        g.params.bounds = {-30, 30, -30, 30, 1, 2};
        g.params.time_step = SimTime::from_ms(50);
        g.params.alpha = 0.75;
        g.params.mean_velocity = ns3m::Variable::uniform(20, 40);
        return g;
    }
    }
}

std::size_t legs = 0;

std::string run_mobile(std::uint32_t partitions, std::uint32_t threads, std::uint64_t seed = 1) {
    Scenario s(seed, partitions, threads);
    add_cross_partition_load(s, partitions);
    std::vector<StationNode> nodes;
    const int n = 6;
    legs = 0;
    for (int i = 0; i < n; ++i) {
        const std::string name = "st" + std::to_string(i);
        StationOptions o;
        o.address = i + 1;
        o.data_rate_bps = 11'000'000.0;
        o.transmit_power_w = 0.1;
        o.traffic_destination = (i + 1) % n + 1;
        o.packet_size = "exponential (4000.0)";
        o.interarrival = "exponential (0.004)";
        o.start_time = 0.05;
        auto placed = mob::place(model_for(i), Position{-20.0 + 8.0 * i, 5.0 - 2.0 * i, 1.5}, seed, mob::key_of(name),
                                 SimTime::from_seconds(kRun + 0.1));
        REQUIRE(placed.has_value());
        o.position = placed->initial;
        legs += placed->trajectory.waypoints().size();
        o.trajectory = std::move(placed->trajectory);
        nodes.push_back(s.b().add_station(name, o));
    }
    if (partitions > 1) REQUIRE(s.n().sim().min_cross_lookahead() == kFillerDelay);
    REQUIRE(s.n().run_until(SimTime::from_seconds(kRun)).has_value());
    CHECK(s.n().errors().empty());
    if (partitions > 1) CHECK(s.n().sim().windows_executed() > 1);
    CHECK(s.n().late_cancels() == 0);
    return fingerprint(s, nodes);
}

}  // namespace

TEST_CASE("stations moving under ns-3's mobility models: a run is bit-identical over 1/2/4 partitions "
          "and 1/2/4/8 threads",
          "[wireless][mobility][determinism]") {
    const std::string reference = run_mobile(1, 1);
    REQUIRE(reference.size() > 10'000);
    // Many course changes in the run, not a handful.
    CHECK(legs > 60);
    // The motion is really there and really keyed by the seed: another seed, another run.
    REQUIRE(run_mobile(1, 1, 2) != reference);
    for (const std::uint32_t p : {1u, 2u, 4u})
        for (const std::uint32_t t : {1u, 2u, 4u, 8u}) {
            INFO("partitions " << p << " threads " << t);
            CHECK(run_mobile(p, t) == reference);
        }
}
