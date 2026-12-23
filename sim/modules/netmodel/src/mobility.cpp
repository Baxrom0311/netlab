// Mobility models as pure functions of time. See mobility.hpp; the models are ns-3's
// (ns3_mobility.hpp), this file is the seam and is our own.
#include "netlab/netmodel/mobility.hpp"

#include <algorithm>
#include <cmath>

namespace netlab::netmodel::mobility {

namespace {

bool finite(const Position& p) { return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.altitude); }

std::expected<void, std::string> check_variable(const ns3::Variable& v, const char* what, bool positive) {
    if (!std::isfinite(v.a) || !std::isfinite(v.b)) return std::unexpected(std::string(what) + " must be finite");
    if (v.kind == ns3::Variable::Kind::Uniform && v.b < v.a)
        return std::unexpected(std::string(what) + ": Max must not be below Min");
    if (positive && v.a <= 0.0) return std::unexpected(std::string(what) + " must be strictly positive");
    if (!positive && v.a < 0.0) return std::unexpected(std::string(what) + " must not be negative");
    return {};
}

}  // namespace

std::expected<void, std::string> validate(const Model& m) {
    struct V {
        std::expected<void, std::string> operator()(const ConstantVelocity& c) const {
            if (!finite(c.velocity)) return std::unexpected("constant velocity: the velocity must be finite");
            return {};
        }
        std::expected<void, std::string> operator()(const RandomWaypoint& r) const {
            // random-waypoint-mobility-model.cc:68 asserts speed > 0.
            if (auto e = check_variable(r.params.speed, "random waypoint: Speed", true); !e) return e;
            if (auto e = check_variable(r.params.pause, "random waypoint: Pause", false); !e) return e;
            if (!std::isfinite(r.params.x.a) || !std::isfinite(r.params.x.b) || !std::isfinite(r.params.y.a) ||
                !std::isfinite(r.params.y.b) || !std::isfinite(r.params.z) ||
                (r.params.x.kind == ns3::Variable::Kind::Uniform && r.params.x.b < r.params.x.a) ||
                (r.params.y.kind == ns3::Variable::Kind::Uniform && r.params.y.b < r.params.y.a))
                return std::unexpected("random waypoint: the destination area must be finite and Max >= Min");
            return {};
        }
        std::expected<void, std::string> operator()(const SteadyStateRandomWaypoint& s) const {
            const auto& p = s.params;  // steady-state-random-waypoint-mobility-model.cc:111-128
            if (!(p.min_speed >= 1e-6)) return std::unexpected("steady-state random waypoint: MinSpeed must be >= 1e-6");
            if (!(p.min_speed <= p.max_speed)) return std::unexpected("steady-state random waypoint: MinSpeed > MaxSpeed");
            if (!(p.min_x < p.max_x) || !(p.min_y < p.max_y))
                return std::unexpected("steady-state random waypoint: the area must have MinX < MaxX and MinY < MaxY");
            if (!(p.min_pause >= 0.0) || !(p.min_pause <= p.max_pause))
                return std::unexpected("steady-state random waypoint: need 0 <= MinPause <= MaxPause");
            if (!std::isfinite(p.max_speed) || !std::isfinite(p.max_x) || !std::isfinite(p.max_y) ||
                !std::isfinite(p.max_pause) || !std::isfinite(p.z))
                return std::unexpected("steady-state random waypoint: parameters must be finite");
            return {};
        }
        std::expected<void, std::string> operator()(const RandomWalk2d& w) const {
            const auto& p = w.params;
            if (!(p.bounds.x_min < p.bounds.x_max) || !(p.bounds.y_min < p.bounds.y_max))
                return std::unexpected("random walk: the bounds must have xMin < xMax and yMin < yMax");
            if (auto e = check_variable(p.speed, "random walk: Speed", true); !e) return e;
            if (!std::isfinite(p.direction.a) || !std::isfinite(p.direction.b))
                return std::unexpected("random walk: Direction must be finite");
            if (p.mode == ns3::RandomWalk2dParams::Mode::Time && p.time <= SimTime{})
                return std::unexpected("random walk: Time must be positive");
            if (p.mode == ns3::RandomWalk2dParams::Mode::Distance && !(p.distance > 0.0))
                return std::unexpected("random walk: Distance must be positive");
            return {};
        }
        std::expected<void, std::string> operator()(const GaussMarkov& g) const {
            const auto& p = g.params;
            if (p.time_step <= SimTime{}) return std::unexpected("Gauss-Markov: TimeStep must be positive");
            if (!(p.alpha >= 0.0 && p.alpha <= 1.0)) return std::unexpected("Gauss-Markov: Alpha must be in [0, 1]");
            if (!(p.normal_variance > 0.0) || !(p.normal_bound > 0.0))
                return std::unexpected("Gauss-Markov: the normals need a positive variance and bound");
            if (!(p.bounds.x_min <= p.bounds.x_max) || !(p.bounds.y_min <= p.bounds.y_max) ||
                !(p.bounds.z_min <= p.bounds.z_max))
                return std::unexpected("Gauss-Markov: the bounds must not be empty");
            return {};
        }
    };
    return std::visit(V{}, m);
}

rng::Rng stream(std::uint64_t seed, std::uint64_t node_key, std::uint32_t variable) {
    const std::uint64_t h = rng::mix64(rng::mix64(kMobilitySalt) ^ rng::mix64(node_key + 0x9E3779B97F4A7C15ULL));
    return rng::Rng(seed, h, variable);
}

std::uint64_t key_of(std::string_view name) {
    std::uint64_t h = 0xcbf29ce484222325ULL;
    for (const char c : name) {
        h ^= static_cast<unsigned char>(c);
        h *= 0x100000001b3ULL;
    }
    return h;
}

std::expected<Placed, std::string> from_breakpoints(const std::vector<ns3::Breakpoint>& bps) {
    if (bps.empty()) return std::unexpected("no breakpoints");
    Placed out;
    out.initial = bps.front().pos;
    std::vector<Waypoint> wps;
    SimTime last_t{};
    Position last_p = out.initial;
    const SimTime one_ps = SimTime::from_ps(1);
    for (std::size_t i = 1; i < bps.size(); ++i) {
        const auto& b = bps[i];
        if (b.pos == last_p && b.time <= last_t) continue;  // a repeat, or nothing happened
        SimTime t = b.time;
        if (t <= last_t) t = last_t + one_ps;               // a jump: a one-picosecond leg
        wps.push_back(Waypoint{t, b.pos});
        last_t = t;
        last_p = b.pos;
    }
    auto tr = Trajectory::make(std::move(wps));
    if (!tr) return std::unexpected(tr.error());
    out.trajectory = std::move(*tr);
    return out;
}

std::expected<Placed, std::string> place(const Model& m, Position initial, std::uint64_t seed, std::uint64_t node_key,
                                         SimTime horizon) {
    if (auto v = validate(m); !v) return std::unexpected(v.error());
    if (horizon <= SimTime{}) return std::unexpected("the mobility horizon must be positive");
    if (!finite(initial)) return std::unexpected("the initial position must be finite");
    auto s = [&](std::uint32_t variable) { return stream(seed, node_key, variable); };
    std::vector<ns3::Breakpoint> bps;
    if (const auto* c = std::get_if<ConstantVelocity>(&m)) {
        bps = ns3::constant_velocity(initial, c->velocity, horizon);
    } else if (const auto* r = std::get_if<RandomWaypoint>(&m)) {
        // ns-3's AssignStreams order (random-waypoint-mobility-model.cc:121-130): speed, pause, then
        // the allocator's x and y.
        rng::Rng speed = s(0), pause = s(1), x = s(2), y = s(3);
        bps = ns3::random_waypoint(r->params, initial, {speed, pause, x, y}, horizon);
    } else if (const auto* st = std::get_if<SteadyStateRandomWaypoint>(&m)) {
        // steady-state-random-waypoint-mobility-model.cc:296-310.
        rng::Rng speed = s(0), pause = s(1), x1 = s(2), y1 = s(3), x2 = s(4), y2 = s(5), u = s(6), x = s(7), y = s(8);
        bps = ns3::steady_state_random_waypoint(st->params, {speed, pause, x1, y1, x2, y2, u, x, y}, horizon);
    } else if (const auto* w = std::get_if<RandomWalk2d>(&m)) {
        // random-walk-2d-mobility-model.cc:242-251 asserts the position is inside the bounds.
        if (!w->params.bounds.is_inside(initial)) return std::unexpected("random walk: the initial position is outside the bounds");
        rng::Rng speed = s(0), direction = s(1);
        bps = ns3::random_walk_2d(w->params, initial, {speed, direction}, horizon);
    } else if (const auto* g = std::get_if<GaussMarkov>(&m)) {
        // gauss-markov-mobility-model.cc:232-241.
        rng::Rng mv = s(0), nv = s(1), md = s(2), nd = s(3), mp = s(4), np = s(5);
        bps = ns3::gauss_markov(g->params, initial, {mv, nv, md, nd, mp, np}, horizon);
    }
    return from_breakpoints(bps);
}

Position velocity_at(const Trajectory& tr, const Position& initial, SimTime t) {
    const auto& w = tr.waypoints();
    if (w.empty() || t < SimTime{}) return {};
    const auto it = std::upper_bound(w.begin(), w.end(), t, [](SimTime a, const Waypoint& b) { return a < b.time; });
    if (it == w.end()) return {};
    const Position from = it == w.begin() ? initial : std::prev(it)->pos;
    const SimTime t_from = it == w.begin() ? SimTime{} : std::prev(it)->time;
    const double span = (it->time - t_from).seconds();
    return {(it->pos.x - from.x) / span, (it->pos.y - from.y) / span, (it->pos.altitude - from.altitude) / span};
}

}  // namespace netlab::netmodel::mobility
