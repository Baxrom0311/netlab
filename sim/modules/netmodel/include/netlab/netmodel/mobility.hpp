#pragma once
// Mobility models as pure functions of time (our own code; the models themselves are ns-3's,
// imported in ns3_mobility.hpp with their provenance).
//
// THE RULE THIS KEEPS. A node's position in this simulator is a function of time, not of
// scheduled events (`Trajectory::at`): the radio stages, the partition constraints and every
// process ask "where is node n at t" and get the same answer from any partition, thread or order.
// ns-3's mobility models instead schedule their course changes as events. So each model is run
// once, when the network is built, as a loop over its course changes up to a horizon, and the
// result is a piecewise-linear `Trajectory` -- after which nothing about mobility happens at run
// time at all. Past the horizon the node stays where its last leg ended.
//
// THE DRAWS. Every random variable of a model draws from its own stream,
// `rng::Rng(seed, H(kMobilitySalt, node_key), variable)`, consumed in ns-3's order. A node's
// motion is therefore a function of (seed, node key, model, initial position, horizon) and of
// nothing else: adding, removing or reordering other nodes cannot move it.
#include <cstdint>
#include <expected>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "netlab/core/time.hpp"
#include "netlab/netmodel/geometry.hpp"
#include "netlab/netmodel/ns3_mobility.hpp"
#include "netlab/rng/generator.hpp"

namespace netlab::netmodel::mobility {

struct ConstantVelocity {
    Position velocity{};  // m/s
};
struct RandomWaypoint {
    ns3::RandomWaypointParams params{};
};
// Starts in the random waypoint model's stationary distribution: replaces the initial position.
struct SteadyStateRandomWaypoint {
    ns3::SteadyStateRandomWaypointParams params{};
};
struct RandomWalk2d {
    ns3::RandomWalk2dParams params{};
};
struct GaussMarkov {
    ns3::GaussMarkovParams params{};
};
using Model = std::variant<ConstantVelocity, RandomWaypoint, SteadyStateRandomWaypoint, RandomWalk2d, GaussMarkov>;

// A model with the horizon to build it to (the end of the run, or later).
struct Spec {
    Model model = ConstantVelocity{};
    SimTime horizon = SimTime::from_seconds(1.0);
};

// Where a node starts and how it moves. `initial` equals the caller's except for the steady-state
// random waypoint model, which draws its own.
struct Placed {
    Position initial{};
    Trajectory trajectory{};
};

// Refuses parameters ns-3 asserts on (a non-positive speed, an empty area, ...).
std::expected<void, std::string> validate(const Model& m);

// The stream of one variable of one node's model.
inline constexpr std::uint64_t kMobilitySalt = 0x4d4f42494c495459ULL;  // "MOBILITY"
rng::Rng stream(std::uint64_t seed, std::uint64_t node_key, std::uint32_t variable);
// A stable 64-bit key for a node name (FNV-1a), for callers whose node ids depend on build order.
std::uint64_t key_of(std::string_view name);

std::expected<Placed, std::string> place(const Model& m, Position initial, std::uint64_t seed,
                                         std::uint64_t node_key, SimTime horizon);
inline std::expected<Placed, std::string> place(const Spec& s, Position initial, std::uint64_t seed,
                                                std::uint64_t node_key) {
    return place(s.model, initial, seed, node_key, s.horizon);
}

// The breakpoints of an imported model as a Trajectory. Two breakpoints at the same time (an
// instantaneous jump in ns-3) become a one-picosecond leg; repeated breakpoints are dropped.
std::expected<Placed, std::string> from_breakpoints(const std::vector<ns3::Breakpoint>& bps);

// The velocity of the leg a trajectory is on at t (right-continuous; zero before its first move
// and after its last waypoint). What ns-3's GetVelocity() returns between course changes.
Position velocity_at(const Trajectory& tr, const Position& initial, SimTime t);

}  // namespace netlab::netmodel::mobility
