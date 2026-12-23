// PROVENANCE: see ns3_mobility.hpp. Imported from ns-3-dev commit
// 8e24dcabcfe202dd00184eb362b56cfc3064fcd9, GPL-2.0-only; each function cites its ns-3 lines.
#include "netlab/netmodel/ns3_mobility.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numbers>

#include "netlab/rng/distributions.hpp"

namespace netlab::netmodel::ns3 {

namespace {

Position add(const Position& a, const Position& b) { return {a.x + b.x, a.y + b.y, a.altitude + b.altitude}; }
Position sub(const Position& a, const Position& b) { return {a.x - b.x, a.y - b.y, a.altitude - b.altitude}; }
Position scale(double k, const Position& a) { return {k * a.x, k * a.y, k * a.altitude}; }
double length(const Position& a) { return std::sqrt(a.x * a.x + a.y * a.y + a.altitude * a.altitude); }

// ns-3's Seconds(x) in this simulator's resolution.
SimTime seconds(double s) { return SimTime::from_seconds(s); }

// ConstantVelocityHelper (constant-velocity-helper.cc:21-127): a position, a velocity, a pause
// flag and the time of the last update; Update() advances the position by velocity * elapsed.
struct Helper {
    Position position{};
    Position velocity_{};
    bool paused = true;  // :21-25
    SimTime last_update{};

    void set_position(const Position& p, SimTime now) {  // :43-49
        position = p;
        velocity_ = Position{};
        last_update = now;
    }
    Position velocity() const { return paused ? Position{} : velocity_; }  // :59-63
    void set_velocity(const Position& v, SimTime now) {  // :66-71
        velocity_ = v;
        last_update = now;
    }
    void update(SimTime now) {  // :74-89
        const SimTime delta = now - last_update;
        last_update = now;
        if (paused) return;
        const double ds = delta.seconds();
        position.x += velocity_.x * ds;
        position.y += velocity_.y * ds;
        position.altitude += velocity_.altitude * ds;
    }
    void update_with_bounds(const Rectangle& b, SimTime now) {  // :92-100
        update(now);
        position.x = std::max(b.x_min, std::min(b.x_max, position.x));
        position.y = std::max(b.y_min, std::min(b.y_max, position.y));
    }
    void update_with_bounds(const Box& b, SimTime now) {  // :103-113
        update(now);
        position.x = std::max(b.x_min, std::min(b.x_max, position.x));
        position.y = std::max(b.y_min, std::min(b.y_max, position.y));
        position.altitude = std::max(b.z_min, std::min(b.z_max, position.altitude));
    }
};

// NormalRandomVariable with a Bound, as gauss-markov-mobility-model.cc's three normals use it
// (core/model/random-variable-stream.cc NormalRandomVariable::GetValue): a value further than
// `bound` from the mean is drawn again.
double bounded_normal(rng::Rng& r, double mean, double variance, double bound) {
    const double sd = std::sqrt(variance);
    for (;;) {
        const double x = rng::normal(r, mean, sd);
        if (std::abs(x - mean) <= bound) return x;
    }
}

}  // namespace

double Variable::value(rng::Rng& r) const {
    if (kind == Kind::Constant) return a;
    return a + (b - a) * r.uniform01();  // UniformRandomVariable::GetValue(min, max)
}

// ---- rectangle.cc and box.cc --------------------------------------------------------------------

bool Rectangle::is_inside(const Position& p) const {  // rectangle.cc:39-44
    return p.x <= x_max && p.x >= x_min && p.y <= y_max && p.y >= y_min;
}

bool Rectangle::is_on_the_border(const Position& p) const {  // rectangle.cc:46-51
    return p.x == x_max || p.x == x_min || p.y == y_max || p.y == y_min;
}

Rectangle::Side Rectangle::closest_side_or_corner(const Position& p) const {  // rectangle.cc:53-136
    std::array<double, 4> d{};
    if (is_inside(p)) {
        d = {std::abs(p.x - x_min), std::abs(x_max - p.x), std::abs(p.y - y_min), std::abs(y_max - p.y)};
    } else {
        const double y_mid = (y_max + y_min) / 2;
        const double x_mid = (x_max + x_min) / 2;
        auto dist = [&](double x, double y) { return std::hypot(p.x - x, p.y - y); };
        d = {dist(x_min, y_mid), dist(x_max, y_mid), dist(x_mid, y_min), dist(x_mid, y_max)};
    }
    unsigned flags = 0;
    double min_dist = std::numeric_limits<double>::max();
    for (unsigned i = 0; i < 4; ++i) {
        if (d[i] > min_dist) continue;
        if (d[i] < min_dist) {
            min_dist = d[i];
            flags = 0;
        }
        flags |= (0b1000u >> i);
    }
    switch (flags) {  //     LRBT
    case 0b1111:
    case 0b1101:
    case 0b0011:
    case 0b0001: return Side::Top;
    case 0b0010:
    case 0b1110: return Side::Bottom;
    case 0b1100:
    case 0b0100:
    case 0b0111: return Side::Right;
    case 0b0101: return Side::TopRight;
    case 0b0110: return Side::BottomRight;
    case 0b1000:
    case 0b1011: return Side::Left;
    case 0b1001: return Side::TopLeft;
    case 0b1010: return Side::BottomLeft;
    default: return Side::Top;  // ns-3: NS_FATAL_ERROR("Impossible case")
    }
}

Position Rectangle::calculate_intersection(const Position& c, const Position& v) const {  // rectangle.cc:138-180
    const double x_max_y = c.y + (x_max - c.x) / v.x * v.y;
    const double x_min_y = c.y + (x_min - c.x) / v.x * v.y;
    const double y_max_x = c.x + (y_max - c.y) / v.y * v.x;
    const double y_min_x = c.x + (y_min - c.y) / v.y * v.x;
    const bool x_max_y_ok = (x_max_y <= y_max && x_max_y >= y_min);
    const bool x_min_y_ok = (x_min_y <= y_max && x_min_y >= y_min);
    const bool y_max_x_ok = (y_max_x <= x_max && y_max_x >= x_min);
    const bool y_min_x_ok = (y_min_x <= x_max && y_min_x >= x_min);
    if (x_max_y_ok && v.x >= 0) return {x_max, x_max_y, 0.0};
    if (x_min_y_ok && v.x <= 0) return {x_min, x_min_y, 0.0};
    if (y_max_x_ok && v.y >= 0) return {y_max_x, y_max, 0.0};
    if (y_min_x_ok && v.y <= 0) return {y_min_x, y_min, 0.0};
    return {0.0, 0.0, 0.0};  // ns-3: NS_ASSERT(false)
}

bool Box::is_inside(const Position& p) const {  // box.cc:43-48
    return p.x <= x_max && p.x >= x_min && p.y <= y_max && p.y >= y_min && p.altitude <= z_max &&
           p.altitude >= z_min;
}

// ---- random waypoint ----------------------------------------------------------------------------

std::vector<Breakpoint> random_waypoint(const RandomWaypointParams& p, Position start, RandomWaypointStreams s,
                                        SimTime horizon) {
    std::vector<Breakpoint> out{{SimTime{}, start}};
    Helper h;
    h.position = start;
    SimTime t{};
    for (;;) {
        // DoInitializePrivate (:90-98): pause where it stands.
        h.update(t);
        h.paused = true;
        t = t + seconds(p.pause.value(s.pause));
        out.push_back({t, h.position});
        if (t >= horizon) break;
        // BeginWalk (:57-81).
        h.update(t);
        const Position current = h.position;
        const Position destination{p.x.value(s.x), p.y.value(s.y), p.z};  // position-allocator.cc:347-352
        const Position delta = sub(destination, current);
        const double distance = length(delta);
        const double speed = p.speed.value(s.speed);
        const double k = distance != 0.0 ? speed / distance : 0.0;
        const SimTime travel = distance != 0.0 ? seconds(distance / speed) : SimTime{};
        h.set_velocity(scale(k, delta), t);
        h.paused = false;
        t = t + travel;
        h.update(t);
        out.push_back({t, h.position});
        if (t >= horizon) break;
    }
    return out;
}

// ---- steady-state random waypoint ---------------------------------------------------------------

double steady_state_probability_paused(const SteadyStateRandomWaypointParams& p) {  // :136-162
    const double expected_pause = (p.min_pause + p.max_pause) / 2;
    const double a = p.max_x - p.min_x;
    const double b = p.max_y - p.min_y;
    const double v0 = p.min_speed;
    const double v1 = p.max_speed;
    const double log1 = b * b / a * std::log(std::sqrt((a * a) / (b * b) + 1) + a / b);
    const double log2 = a * a / b * std::log(std::sqrt((b * b) / (a * a) + 1) + b / a);
    double expected_travel = 1.0 / 6.0 * (log1 + log2);
    expected_travel += 1.0 / 15.0 * ((a * a * a) / (b * b) + (b * b * b) / (a * a)) -
                       1.0 / 15.0 * std::hypot(a, b) * ((a * a) / (b * b) + (b * b) / (a * a) - 3);
    if (v0 == v1) expected_travel /= v0;
    else expected_travel *= std::log(v1 / v0) / (v1 - v0);
    return expected_pause / (expected_pause + expected_travel);
}

std::vector<Breakpoint> steady_state_random_waypoint(const SteadyStateRandomWaypointParams& p,
                                                     SteadyStateRandomWaypointStreams s, SimTime horizon) {
    const Variable speed = Variable::uniform(p.min_speed, p.max_speed);  // :113-114
    const Variable pause_v = Variable::uniform(p.min_pause, p.max_pause);  // :129-130
    const Variable x = Variable::uniform(p.min_x, p.max_x);              // :117-118
    const Variable y = Variable::uniform(p.min_y, p.max_y);              // :119-120
    auto unit = [](rng::Rng& r) { return r.uniform01(); };               // m_u_r->GetValue(0, 1)
    auto uniform = [](rng::Rng& r, double hi) { return hi * r.uniform01(); };
    Helper h;
    SimTime t{};
    std::vector<Breakpoint> out;
    // Walk from the helper's position to `destination` at `spd` (SteadyStateBeginWalk :222-241 and
    // BeginWalk :243-260 share this tail), then Start (:262-270): pause.
    auto walk = [&](const Position& destination, double spd) {
        h.update(t);
        const Position current = h.position;
        const Position delta = sub(destination, current);
        const double len = length(delta);
        const double rate = len != 0.0 ? spd / len : 0.0;  // ns-3 divides by zero at len == 0
        h.set_velocity(scale(rate, delta), t);
        h.paused = false;
        t = t + seconds(len / spd);
        h.update(t);
        out.push_back({t, h.position});
        // Start: pause.
        h.paused = true;
        t = t + seconds(pause_v.value(s.pause));
        out.push_back({t, h.position});
    };
    // DoInitializePrivate (:107-220).
    h.paused = true;
    const double expected_pause = (p.min_pause + p.max_pause) / 2;
    const double probability_paused = steady_state_probability_paused(p);
    double u = unit(s.u);
    if (u < probability_paused) {  // node initially paused (:164-190)
        h.set_position({x.value(s.x), y.value(s.y), p.z}, t);
        out.push_back({t, h.position});
        u = unit(s.u);
        double pause = 0.0;
        if (p.min_pause != p.max_pause) {
            if (u < (2 * p.min_pause / (p.min_pause + p.max_pause))) pause = u * (p.min_pause + p.max_pause) / 2;
            else pause = p.max_pause - std::sqrt((1 - u) * (p.max_pause * p.max_pause - p.min_pause * p.min_pause));
        } else {
            pause = u * expected_pause;
        }
        t = t + seconds(pause);
        out.push_back({t, h.position});
    } else {  // node initially moving (:191-218)
        const double a = p.max_x - p.min_x;
        const double b = p.max_y - p.min_y;
        double x1 = 0, x2 = 0, y1 = 0, y2 = 0, r = 0, u1 = 1;
        while (u1 >= r) {
            x1 = uniform(s.x1, a);
            y1 = uniform(s.y1, b);
            x2 = uniform(s.x2, a);
            y2 = uniform(s.y2, b);
            u1 = unit(s.u);
            r = std::hypot((x2 - x1), (y2 - y1)) / std::hypot(a, b);
        }
        const double u2 = unit(s.u);
        h.set_position({p.min_x + u2 * x1 + (1 - u2) * x2, p.min_y + u2 * y1 + (1 - u2) * y2, p.z}, t);
        out.push_back({t, h.position});
        // SteadyStateBeginWalk: speed from the stationary speed distribution.
        const double uu = unit(s.u);
        const double spd = std::pow(p.max_speed, uu) / std::pow(p.min_speed, uu - 1);
        walk({p.min_x + x2, p.min_y + y2, p.z}, spd);
    }
    while (t < horizon) {
        // BeginWalk: a fresh destination and speed.
        const Position destination{x.value(s.x), y.value(s.y), p.z};
        walk(destination, speed.value(s.speed));
    }
    return out;
}

// ---- random walk 2-D ----------------------------------------------------------------------------

std::vector<Breakpoint> random_walk_2d(const RandomWalk2dParams& p, Position start, RandomWalk2dStreams s,
                                       SimTime horizon) {
    std::vector<Breakpoint> out{{SimTime{}, start}};
    Helper h;
    h.position = start;
    SimTime t{};
    // What is scheduled next: a new velocity (DrawRandomVelocityAndDistance :87-147) or a rebound
    // (Rebound :196-225) with the walk time left.
    enum class Next { Draw, Rebound } next = Next::Draw;
    SimTime left{};
    // DoWalk (:149-194): from the current position, either the whole delay fits inside the bounds
    // or the node meets a wall first.
    auto do_walk = [&](SimTime delay_left) {
        const Position position = h.position;
        const Position velocity = h.velocity();
        Position next_position = position;
        next_position.x += velocity.x * delay_left.seconds();
        next_position.y += velocity.y * delay_left.seconds();
        if (p.bounds.is_inside(next_position)) {
            t = t + delay_left;
            next = Next::Draw;
            return;
        }
        next_position = p.bounds.calculate_intersection(position, velocity);
        double delay_seconds = std::numeric_limits<double>::max();
        if (velocity.x != 0) delay_seconds = std::min(delay_seconds, std::abs((next_position.x - position.x) / velocity.x));
        else if (velocity.y != 0) delay_seconds = std::min(delay_seconds, std::abs((next_position.y - position.y) / velocity.y));
        else delay_seconds = 0.0;  // ns-3: NS_ABORT_MSG (a stationary node)
        const SimTime delay = seconds(delay_seconds);
        t = t + delay;
        next = Next::Rebound;
        left = delay_left - delay;
        if (left < SimTime{}) left = SimTime{};  // ns-3 would schedule into the past
    };
    while (t < horizon) {
        if (next == Next::Draw) {
            h.update(t);  // :89
            out.push_back({t, h.position});
            const Position position = h.position;
            const double speed = p.speed.value(s.speed);
            const double direction = p.direction.value(s.direction);
            Position velocity{std::cos(direction) * speed, std::sin(direction) * speed, 0.0};
            if (p.bounds.is_on_the_border(position)) {
                switch (p.bounds.closest_side_or_corner(position)) {
                case Rectangle::Side::Right: velocity.x = -std::abs(velocity.x); break;
                case Rectangle::Side::Left: velocity.x = std::abs(velocity.x); break;
                case Rectangle::Side::Top: velocity.y = -std::abs(velocity.y); break;
                case Rectangle::Side::Bottom: velocity.y = std::abs(velocity.y); break;
                case Rectangle::Side::TopRight:
                    velocity.x = -std::abs(velocity.x);
                    velocity.y = -std::abs(velocity.y);
                    break;
                case Rectangle::Side::TopLeft:
                    velocity.x = std::abs(velocity.x);
                    velocity.y = -std::abs(velocity.y);
                    break;
                case Rectangle::Side::BottomRight:
                    velocity.x = -std::abs(velocity.x);
                    velocity.y = std::abs(velocity.y);
                    break;
                case Rectangle::Side::BottomLeft:
                    velocity.x = std::abs(velocity.x);
                    velocity.y = std::abs(velocity.y);
                    break;
                }
            }
            h.set_velocity(velocity, t);
            h.paused = false;
            const SimTime delay_left = p.mode == RandomWalk2dParams::Mode::Time ? p.time : seconds(p.distance / speed);
            do_walk(delay_left);
        } else {
            h.update_with_bounds(p.bounds, t);
            out.push_back({t, h.position});
            Position velocity = h.velocity();
            switch (p.bounds.closest_side_or_corner(h.position)) {
            case Rectangle::Side::Right:
            case Rectangle::Side::Left: velocity.x = -velocity.x; break;
            case Rectangle::Side::Top:
            case Rectangle::Side::Bottom: velocity.y = -velocity.y; break;
            case Rectangle::Side::TopRight:
            case Rectangle::Side::BottomRight:
            case Rectangle::Side::TopLeft:
            case Rectangle::Side::BottomLeft:
                velocity.x = -velocity.x;
                velocity.y = -velocity.y;
                break;
            }
            h.set_velocity(velocity, t);
            h.paused = false;
            do_walk(left);
        }
    }
    h.update_with_bounds(p.bounds, t);
    out.push_back({t, h.position});
    return out;
}

// ---- Gauss-Markov -------------------------------------------------------------------------------

std::vector<Breakpoint> gauss_markov(const GaussMarkovParams& p, Position start, GaussMarkovStreams s,
                                     SimTime horizon) {
    std::vector<Breakpoint> out{{SimTime{}, start}};
    Helper h;
    h.position = start;
    h.paused = false;  // the constructor's m_helper.Unpause() (:86-93)
    double mean_velocity = 0.0, mean_direction = 0.0, mean_pitch = 0.0;
    double velocity = 0.0, direction = 0.0, pitch = 0.0;
    SimTime t{};
    while (t < horizon) {
        // Start (:101-151).
        if (mean_velocity == 0.0) {
            mean_velocity = p.mean_velocity.value(s.mean_velocity);
            mean_direction = p.mean_direction.value(s.mean_direction);
            mean_pitch = p.mean_pitch.value(s.mean_pitch);
            velocity = mean_velocity;
            direction = mean_direction;
            pitch = mean_pitch;
            h.set_velocity({velocity * std::cos(mean_direction) * std::cos(mean_pitch),
                            velocity * std::sin(mean_direction) * std::cos(mean_pitch), velocity * std::sin(mean_pitch)},
                           t);
        }
        h.update(t);
        out.push_back({t, h.position});     // where the step ended, unclamped
        h.update_with_bounds(p.bounds, t);  // DoWalk's clamp (:155): a jump if it bites
        out.push_back({t, h.position});
        const double rv = bounded_normal(s.normal_velocity, p.normal_mean, p.normal_variance, p.normal_bound);
        const double rd = bounded_normal(s.normal_direction, p.normal_mean, p.normal_variance, p.normal_bound);
        const double rp = bounded_normal(s.normal_pitch, p.normal_mean, p.normal_variance, p.normal_bound);
        const double one_minus_alpha = 1 - p.alpha;
        const double sqrt_alpha = std::sqrt(1 - p.alpha * p.alpha);
        velocity = p.alpha * velocity + one_minus_alpha * mean_velocity + sqrt_alpha * rv;
        direction = p.alpha * direction + one_minus_alpha * mean_direction + sqrt_alpha * rd;
        pitch = p.alpha * pitch + one_minus_alpha * mean_pitch + sqrt_alpha * rp;
        h.set_velocity({velocity * std::cos(direction) * std::cos(pitch), velocity * std::sin(direction) * std::cos(pitch),
                        velocity * std::sin(pitch)},
                       t);
        h.paused = false;
        // DoWalk (:153-202).
        h.update_with_bounds(p.bounds, t);
        const Position position = h.position;
        Position speed = h.velocity();
        const double dt = p.time_step.seconds();
        const Position next_position = add(position, scale(dt, speed));
        if (!p.bounds.is_inside(next_position)) {
            if (next_position.x > p.bounds.x_max || next_position.x < p.bounds.x_min) {
                speed.x = -speed.x;
                mean_direction = std::numbers::pi - mean_direction;
            }
            if (next_position.y > p.bounds.y_max || next_position.y < p.bounds.y_min) {
                speed.y = -speed.y;
                mean_direction = -mean_direction;
            }
            if (next_position.altitude > p.bounds.z_max || next_position.altitude < p.bounds.z_min) {
                speed.altitude = -speed.altitude;
                mean_pitch = -mean_pitch;
            }
            direction = mean_direction;
            pitch = mean_pitch;
            h.set_velocity(speed, t);
            h.paused = false;
        }
        t = t + p.time_step;
    }
    h.update(t);
    out.push_back({t, h.position});
    return out;
}

// ---- constant velocity --------------------------------------------------------------------------

std::vector<Breakpoint> constant_velocity(Position start, Position velocity, SimTime horizon) {
    // constant-velocity-mobility-model.cc:36-62: SetVelocity at time 0, then the helper's Update.
    Helper h;
    h.position = start;
    h.set_velocity(velocity, SimTime{});
    h.paused = false;
    h.update(horizon);
    return {{SimTime{}, start}, {horizon, h.position}};
}

// ---- waypoint -----------------------------------------------------------------------------------

namespace {
const SimTime kMinusOneSecond = SimTime::from_seconds(-1.0);  // ns-3's m_next.time = Seconds(-1.0)
}

bool WaypointModel::add_waypoint(SimTime time, Position pos) {  // :79-99
    if (time < SimTime{}) return false;
    if (first_) {
        first_ = false;
        state_.current = state_.next = Wp{time, pos};
        return true;
    }
    // ns-3 checks only against the queue's back; the first queued waypoint against m_next is
    // checked here too, because a zero span is a division by zero in Update (its NS_ASSERT, :151).
    const SimTime last = state_.waypoints.empty() ? state_.next.time : state_.waypoints.back().time;
    if (last >= time) return false;
    state_.waypoints.push_back(Wp{time, pos});
    return true;
}

void WaypointModel::set_position(Position pos) {  // :186-207, at time 0
    const SimTime now{};
    if (first_ && initial_position_is_waypoint_) {
        (void)add_waypoint(now, pos);
        return;
    }
    update(state_, now);
    state_.current.time = std::max(now, state_.next.time);
    state_.current.pos = pos;
    state_.velocity = Position{};
}

void WaypointModel::update(State& s, SimTime now) const {  // :116-177
    if (now < s.current.time) return;
    while (now >= s.next.time) {
        if (s.waypoints.empty()) {
            if (s.current.time <= s.next.time) {
                s.next.time = kMinusOneSecond;
                s.current.pos = s.next.pos;
                s.current.time = now;
                s.velocity = Position{};
            } else {
                s.current.time = now;
            }
            return;
        }
        s.current = s.next;
        s.next = s.waypoints.front();
        s.waypoints.pop_front();
        const double t_span = (s.next.time - s.current.time).seconds();
        s.velocity.x = (s.next.pos.x - s.current.pos.x) / t_span;
        s.velocity.y = (s.next.pos.y - s.current.pos.y) / t_span;
        s.velocity.altitude = (s.next.pos.altitude - s.current.pos.altitude) / t_span;
    }
    if (now > s.current.time) {
        const double t_diff = (now - s.current.time).seconds();
        s.current.pos.x += s.velocity.x * t_diff;
        s.current.pos.y += s.velocity.y * t_diff;
        s.current.pos.altitude += s.velocity.altitude * t_diff;
        s.current.time = now;
    }
}

Position WaypointModel::position_at(SimTime t) const {
    State s = state_;
    update(s, t);
    return s.current.pos;
}

Position WaypointModel::velocity_at(SimTime t) const {
    State s = state_;
    update(s, t);
    return s.velocity;
}

std::uint32_t WaypointModel::waypoints_left(SimTime t) const {
    State s = state_;
    update(s, t);
    return static_cast<std::uint32_t>(s.waypoints.size());
}

std::vector<Breakpoint> WaypointModel::breakpoints() const {
    std::vector<SimTime> times{state_.current.time, state_.next.time};
    for (const Wp& w : state_.waypoints) times.push_back(w.time);
    std::sort(times.begin(), times.end());
    times.erase(std::unique(times.begin(), times.end()), times.end());
    std::vector<Breakpoint> out{{SimTime{}, position_at(SimTime{})}};
    const SimTime one_ps = SimTime::from_ps(1);
    for (const SimTime tt : times) {
        if (tt <= SimTime{}) continue;
        if (tt - one_ps > out.back().time) out.push_back({tt - one_ps, position_at(tt - one_ps)});
        out.push_back({tt, position_at(tt)});
    }
    return out;
}

}  // namespace netlab::netmodel::ns3
