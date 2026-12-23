#pragma once
// PROVENANCE: imported from ns-3, https://gitlab.com/nsnam/ns-3-dev, commit
// 8e24dcabcfe202dd00184eb362b56cfc3064fcd9 (2026-12-22), licence GPL-2.0-only, used under the
// owner's third-party decision of 2026-12-21 (sim/docs/wireless.md section 12.2). Files:
//   src/mobility/model/random-waypoint-mobility-model.cc               (c) 2007 INRIA
//   src/mobility/model/steady-state-random-waypoint-mobility-model.cc  (c) 2009 IITP RAS
//   src/mobility/model/random-walk-2d-mobility-model.cc                (c) 2006,2007 INRIA
//   src/mobility/model/gauss-markov-mobility-model.cc                  (c) 2009 Dan Broyles
//   src/mobility/model/constant-velocity-mobility-model.cc             (c) 2006,2007 INRIA
//   src/mobility/model/constant-velocity-helper.cc                     (c) 2006,2007 INRIA
//   src/mobility/model/waypoint-mobility-model.cc                      (c) 2009 Phillip Sitbon
//   src/mobility/model/rectangle.cc, box.cc                            (c) 2007 INRIA, 2009 Dan Broyles
//   src/mobility/model/position-allocator.cc (RandomRectanglePositionAllocator::GetNext) (c) 2007 INRIA
// Each function cites the ns-3 lines it came from.
//
// WHAT CHANGED. ns-3's models are objects that SCHEDULE EVENTS (Simulator::Schedule of the next
// course change) and keep a ConstantVelocityHelper that is advanced lazily by Simulator::Now().
// Here each model is run ONCE, at build time, as a plain loop over the same sequence of course
// changes, and returns the breakpoints of the piecewise-linear motion up to a horizon; this
// simulator then answers a position as a function of time from those breakpoints
// (netmodel::Trajectory), with no event anywhere. The arithmetic of each course change is ns-3's;
// what is gone: Object/TypeId/attributes (plain parameter structs with ns-3's defaults),
// NotifyCourseChange and its trace sources, Simulator::Now()/Schedule (a local time in
// picoseconds), Ptr<RandomVariableStream> (a caller-supplied rng::Rng per variable, consumed in
// ns-3's order), NS_ASSERT (validated by the caller), and SetPosition after start (a position is
// set once, at time 0). Times are this simulator's picoseconds where ns-3's are nanoseconds.
#include <cstdint>
#include <deque>
#include <optional>
#include <vector>

#include "netlab/core/time.hpp"
#include "netlab/netmodel/geometry.hpp"
#include "netlab/rng/generator.hpp"

namespace netlab::netmodel::ns3 {

// One breakpoint of piecewise-linear motion: the node is at `pos` at `time`, and moves linearly
// to the next breakpoint. Two consecutive breakpoints may share a time when ns-3 jumps.
struct Breakpoint {
    SimTime time;
    Position pos;
};

// ns-3's RandomVariableStream as these models use it: ConstantRandomVariable (draws nothing) or
// UniformRandomVariable (min + (max - min) * u, one draw even when min == max).
struct Variable {
    enum class Kind { Constant, Uniform } kind = Kind::Constant;
    double a = 0.0;  // Constant: the value. Uniform: Min.
    double b = 0.0;  // Uniform: Max.
    static Variable constant(double v) { return {Kind::Constant, v, v}; }
    static Variable uniform(double lo, double hi) { return {Kind::Uniform, lo, hi}; }
    double value(rng::Rng& r) const;
};

// ---- rectangle.cc and box.cc --------------------------------------------------------------------

struct Rectangle {
    double x_min = 0.0, x_max = 0.0, y_min = 0.0, y_max = 0.0;
    enum class Side { Right, Left, Top, Bottom, TopRight, TopLeft, BottomRight, BottomLeft };
    bool is_inside(const Position& p) const;
    bool is_on_the_border(const Position& p) const;
    Side closest_side_or_corner(const Position& p) const;
    // Where a node at `current` (inside) moving with `velocity` leaves the rectangle.
    Position calculate_intersection(const Position& current, const Position& velocity) const;
};

struct Box {
    double x_min = 0.0, x_max = 0.0, y_min = 0.0, y_max = 0.0, z_min = 0.0, z_max = 0.0;
    bool is_inside(const Position& p) const;
};

// ---- the models ---------------------------------------------------------------------------------
// Each takes the node's position at time 0, its variables' streams, and a horizon; it returns the
// breakpoints from time 0 (the first is always (0, start)) to the first course change at or after
// the horizon.

// RandomWaypointMobilityModel (random-waypoint-mobility-model.cc:24-56 defaults, :63-110 motion)
// with a RandomRectanglePositionAllocator for its "PositionAllocator" (position-allocator.cc:347-352).
struct RandomWaypointParams {
    Variable speed = Variable::uniform(0.3, 0.7);  // "Speed"
    Variable pause = Variable::constant(2.0);      // "Pause"
    // The allocator's X and Y (ns-3's default for each is Uniform[0, 1]) and its constant Z.
    Variable x = Variable::uniform(0.0, 1.0);
    Variable y = Variable::uniform(0.0, 1.0);
    double z = 0.0;
};
struct RandomWaypointStreams {
    rng::Rng& speed;
    rng::Rng& pause;
    rng::Rng& x;
    rng::Rng& y;
};
std::vector<Breakpoint> random_waypoint(const RandomWaypointParams& p, Position start, RandomWaypointStreams s,
                                        SimTime horizon);

// SteadyStateRandomWaypointMobilityModel (steady-state-random-waypoint-mobility-model.cc). Its
// starting position is drawn from the stationary distribution, so it replaces the caller's.
struct SteadyStateRandomWaypointParams {
    double min_speed = 0.3, max_speed = 0.7;  // "MinSpeed", "MaxSpeed"
    double min_pause = 0.0, max_pause = 0.0;  // "MinPause", "MaxPause"
    double min_x = 1.0, max_x = 1.0;          // "MinX", "MaxX" (ns-3's defaults, which it then refuses)
    double min_y = 1.0, max_y = 1.0;          // "MinY", "MaxY"
    double z = 0.0;                           // "Z"
};
struct SteadyStateRandomWaypointStreams {
    rng::Rng& speed;
    rng::Rng& pause;
    rng::Rng& x1;
    rng::Rng& y1;
    rng::Rng& x2;
    rng::Rng& y2;
    rng::Rng& u;
    rng::Rng& x;
    rng::Rng& y;
};
// The steady-state probability that a node starts paused (:136-162).
double steady_state_probability_paused(const SteadyStateRandomWaypointParams& p);
std::vector<Breakpoint> steady_state_random_waypoint(const SteadyStateRandomWaypointParams& p,
                                                     SteadyStateRandomWaypointStreams s, SimTime horizon);

// RandomWalk2dMobilityModel (random-walk-2d-mobility-model.cc).
struct RandomWalk2dParams {
    Rectangle bounds{0.0, 100.0, 0.0, 100.0};                // "Bounds"
    SimTime time = SimTime::from_seconds(1.0);               // "Time"
    double distance = 1.0;                                   // "Distance"
    enum class Mode { Distance, Time } mode = Mode::Distance;  // "Mode"
    Variable direction = Variable::uniform(0.0, 6.283184);   // "Direction"
    Variable speed = Variable::uniform(2.0, 4.0);            // "Speed"
};
struct RandomWalk2dStreams {
    rng::Rng& speed;
    rng::Rng& direction;
};
std::vector<Breakpoint> random_walk_2d(const RandomWalk2dParams& p, Position start, RandomWalk2dStreams s,
                                       SimTime horizon);

// GaussMarkovMobilityModel (gauss-markov-mobility-model.cc).
struct GaussMarkovParams {
    Box bounds{-100.0, 100.0, -100.0, 100.0, 0.0, 100.0};       // "Bounds"
    SimTime time_step = SimTime::from_seconds(1.0);             // "TimeStep"
    double alpha = 1.0;                                         // "Alpha"
    Variable mean_velocity = Variable::uniform(0.0, 1.0);       // "MeanVelocity"
    Variable mean_direction = Variable::uniform(0.0, 6.283185307);  // "MeanDirection"
    Variable mean_pitch = Variable::constant(0.0);              // "MeanPitch"
    // "NormalVelocity", "NormalDirection", "NormalPitch": Normal(mean, variance) bounded to
    // |x - mean| <= bound; ns-3's defaults are Mean 0, Variance 1, Bound 10 for all three.
    double normal_mean = 0.0, normal_variance = 1.0, normal_bound = 10.0;
};
struct GaussMarkovStreams {
    rng::Rng& mean_velocity;
    rng::Rng& normal_velocity;
    rng::Rng& mean_direction;
    rng::Rng& normal_direction;
    rng::Rng& mean_pitch;
    rng::Rng& normal_pitch;
};
std::vector<Breakpoint> gauss_markov(const GaussMarkovParams& p, Position start, GaussMarkovStreams s,
                                     SimTime horizon);

// ConstantVelocityMobilityModel (constant-velocity-mobility-model.cc): a velocity set at time 0.
std::vector<Breakpoint> constant_velocity(Position start, Position velocity, SimTime horizon);

// WaypointMobilityModel (waypoint-mobility-model.cc:59-213), set up by a sequence of
// add_waypoint / set_position calls made at time 0, exactly as ns-3 processes them, and then
// asked for positions. position_at() is ns-3's Update() replayed on a copy of the state, so it is
// a pure function of time.
class WaypointModel {
public:
    explicit WaypointModel(bool initial_position_is_waypoint = false)
        : initial_position_is_waypoint_(initial_position_is_waypoint) {}
    // AddWaypoint (:79-99). Refuses a time not after the previous one, as ns-3 aborts.
    bool add_waypoint(SimTime time, Position pos);
    // SetPosition at time 0 (:180-200).
    void set_position(Position pos);
    Position position_at(SimTime t) const;
    Position velocity_at(SimTime t) const;
    std::uint32_t waypoints_left(SimTime t) const;  // WaypointsLeft (:108-113)
    // Breakpoints at every waypoint time T: (T - 1 ps, position just before) and (T, position at
    // T), so the trajectory equals position_at() everywhere except inside the picosecond before
    // a jump, which ns-3 makes instantaneously and a continuous trajectory cannot.
    std::vector<Breakpoint> breakpoints() const;

private:
    struct Wp {
        SimTime time;
        Position pos;
        bool unset = false;  // ns-3's m_next.time = Seconds(-1): below every time
    };
    struct State {
        Wp current{}, next{};
        std::deque<Wp> waypoints;
        Position velocity{};
    };
    void update(State& s, SimTime now) const;  // Update (:115-175)

    bool initial_position_is_waypoint_ = false;
    bool first_ = true;
    State state_{};
};

}  // namespace netlab::netmodel::ns3
