// Mobility as a pure function of time (mobility.hpp): the trajectory search is the old one to the
// bit, the draws are keyed per node and per variable, the imported models keep their bounds and
// their known statistics, and a run with moving nodes in different partitions is bit-identical
// over 1/2/4 partitions and 1/2/4/8 threads. sim/docs/wireless.md section 13.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "netlab/netmodel/geometry.hpp"
#include "netlab/netmodel/mobility.hpp"
#include "netlab/netmodel/pipeline.hpp"
#include "test_helpers.hpp"

using namespace nmtest;
namespace mob = netlab::netmodel::mobility;

namespace {

SimTime sec(double s) { return SimTime::from_seconds(s); }
std::uint64_t bits(double v) {
    std::uint64_t b = 0;
    std::memcpy(&b, &v, sizeof b);
    return b;
}
bool same_bits(const Position& a, const Position& b) {
    return bits(a.x) == bits(b.x) && bits(a.y) == bits(b.y) && bits(a.altitude) == bits(b.altitude);
}

// The linear scan Trajectory::at was before the binary search, verbatim.
Position linear_at(const Trajectory& tr, SimTime t, const Position& initial) {
    const auto& wps = tr.waypoints();
    if (wps.empty() || t.ps() <= 0) return initial;
    Position from = initial;
    SimTime t_from;
    for (const auto& w : wps) {
        if (t <= w.time) {
            const double span = static_cast<double>((w.time - t_from).ps());
            const double f = span > 0.0 ? static_cast<double>((t - t_from).ps()) / span : 1.0;
            return Position{from.x + (w.pos.x - from.x) * f, from.y + (w.pos.y - from.y) * f,
                            from.altitude + (w.pos.altitude - from.altitude) * f};
        }
        from = w.pos;
        t_from = w.time;
    }
    return wps.back().pos;
}

double speed_of(const Position& v) { return std::sqrt(v.x * v.x + v.y * v.y + v.altitude * v.altitude); }

mob::RandomWaypoint rwp_square(double side, double vmin, double vmax, double pause) {
    mob::RandomWaypoint r;
    r.params.speed = ns3::Variable::uniform(vmin, vmax);
    r.params.pause = ns3::Variable::constant(pause);
    r.params.x = ns3::Variable::uniform(0, side);
    r.params.y = ns3::Variable::uniform(0, side);
    return r;
}

}  // namespace

TEST_CASE("Trajectory::at by binary search is the linear scan it replaced, bit for bit", "[netmodel][mobility]") {
    std::uint64_t compared = 0;
    for (std::uint64_t key = 1; key <= 20; ++key) {
        auto p = mob::place(rwp_square(300, 0.5, 9, key % 3 == 0 ? 0.0 : 1.5), {7, 11, 0}, 99, key, sec(4000));
        REQUIRE(p.has_value());
        REQUIRE(p->trajectory.waypoints().size() > 20);
        rng::Rng r(5, key);
        for (int i = 0; i < 500; ++i) {
            const SimTime t = SimTime::from_ps(static_cast<std::int64_t>(r.below(4'500'000'000'000'000ULL)));
            CHECK(same_bits(p->trajectory.at(t, p->initial), linear_at(p->trajectory, t, p->initial)));
            ++compared;
        }
        // Exactly at every waypoint time, and one picosecond either side.
        for (const auto& w : p->trajectory.waypoints())
            for (const std::int64_t d : {-1, 0, 1}) {
                const SimTime t = w.time + SimTime::from_ps(d);
                CHECK(same_bits(p->trajectory.at(t, p->initial), linear_at(p->trajectory, t, p->initial)));
                ++compared;
            }
    }
    CHECK(compared > 10000);
}

TEST_CASE("a node's motion depends on (seed, node key) and on nothing else", "[netmodel][mobility][determinism]") {
    const mob::Model models[] = {rwp_square(200, 1, 5, 2), mob::RandomWalk2d{}, mob::GaussMarkov{},
                                 mob::SteadyStateRandomWaypoint{{0.3, 0.7, 0, 1, 0, 100, 0, 100, 0}}};
    for (const auto& m : models) {
        auto a1 = mob::place(m, {50, 50, 0}, 7, 1001, sec(300));
        // Other nodes placed in between, in any order, change nothing about node 1001.
        for (std::uint64_t k = 1; k < 50; ++k) REQUIRE(mob::place(m, {50, 50, 0}, 7, k, sec(300)).has_value());
        auto a2 = mob::place(m, {50, 50, 0}, 7, 1001, sec(300));
        auto other_key = mob::place(m, {50, 50, 0}, 7, 1002, sec(300));
        auto other_seed = mob::place(m, {50, 50, 0}, 8, 1001, sec(300));
        REQUIRE(a1.has_value());
        REQUIRE(a2.has_value());
        REQUIRE(other_key.has_value());
        REQUIRE(other_seed.has_value());
        const auto& w1 = a1->trajectory.waypoints();
        const auto& w2 = a2->trajectory.waypoints();
        REQUIRE(w1.size() == w2.size());
        for (std::size_t i = 0; i < w1.size(); ++i) {
            CHECK(w1[i].time == w2[i].time);
            CHECK(same_bits(w1[i].pos, w2[i].pos));
        }
        CHECK(other_key->trajectory.at(sec(100), other_key->initial) != a1->trajectory.at(sec(100), a1->initial));
        CHECK(other_seed->trajectory.at(sec(100), other_seed->initial) != a1->trajectory.at(sec(100), a1->initial));
    }
    CHECK(mob::key_of("st0") != mob::key_of("st1"));
    CHECK(mob::key_of("st0") == mob::key_of("st0"));
}

TEST_CASE("random waypoint: pauses, destinations in the area, leg speeds in the speed range",
          "[netmodel][mobility]") {
    const auto m = rwp_square(100, 1, 5, 2);
    auto p = mob::place(m, {10, 20, 0}, 3, 1, sec(2000));
    REQUIRE(p.has_value());
    const auto& w = p->trajectory.waypoints();
    // The first course change: a 2 s pause where it stands (random-waypoint-mobility-model.cc:90-98).
    REQUIRE(w.size() > 100);
    CHECK(w[0].time == sec(2));
    CHECK(w[0].pos == p->initial);
    Position from = w[0].pos;
    SimTime t_from = w[0].time;
    std::size_t legs = 0, pauses = 0;
    for (std::size_t i = 1; i < w.size(); ++i) {
        const double dt = (w[i].time - t_from).seconds();
        const double d = distance(from, w[i].pos);
        CHECK(w[i].pos.x >= 0.0);
        CHECK(w[i].pos.x <= 100.0);
        CHECK(w[i].pos.y >= 0.0);
        CHECK(w[i].pos.y <= 100.0);
        if (d == 0.0) {
            CHECK(std::abs(dt - 2.0) < 1e-9);
            ++pauses;
        } else {
            const double v = d / dt;
            CHECK(v >= 1.0 - 1e-6);
            CHECK(v <= 5.0 + 1e-6);
            ++legs;
        }
        from = w[i].pos;
        t_from = w[i].time;
    }
    CHECK(legs > 50);
    CHECK(pauses + 1 >= legs);
}

TEST_CASE("random waypoint's speed decay: the time-average speed is (vmax - vmin) / ln(vmax / vmin)",
          "[netmodel][mobility][statistics]") {
    // With no pause and the leg length independent of the speed, the fraction of time spent at
    // speed v is proportional to L / v, so the time-average speed is 1 / E[1/v] = (b - a) / ln(b/a)
    // for v ~ U[a, b] -- 2.4853 m/s for U[1, 5], below the 3 m/s mean of the speed drawn. This is
    // the known bias of the model that the steady-state variant exists to remove.
    const double a = 1, b = 5;
    const double expected = (b - a) / std::log(b / a);
    double total_distance = 0, total_time = 0;
    for (std::uint64_t key = 1; key <= 200; ++key) {
        auto p = mob::place(rwp_square(100, a, b, 0.0), {50, 50, 0}, 17, key, sec(2000));
        REQUIRE(p.has_value());
        Position from = p->initial;
        SimTime t_from{};
        for (const auto& w : p->trajectory.waypoints()) {
            total_distance += distance(from, w.pos);
            total_time += (w.time - t_from).seconds();
            from = w.pos;
            t_from = w.time;
        }
    }
    const double average = total_distance / total_time;
    INFO("time-average speed " << average << " m/s, expected " << expected);
    CHECK(std::abs(average - expected) / expected < 0.01);
}

TEST_CASE("plain random waypoint converges to the steady-state model's distribution", "[netmodel][mobility][statistics]") {
    // The same area and speeds: the plain model after 1500 s, and the steady-state model at time
    // 0, must show the same non-uniform spatial distribution -- standard deviation of x well below
    // a uniform's side / sqrt(12) -- and the same mean speed, within 4 standard errors.
    const double side = 100, vmin = 1, vmax = 5;
    mob::SteadyStateRandomWaypoint ss;
    ss.params = {vmin, vmax, 0.0, 0.0, 0.0, side, 0.0, side, 0.0};
    const std::uint32_t n = 4000;
    std::vector<double> x_plain, x_steady, v_plain, v_steady;
    for (std::uint32_t i = 0; i < n; ++i) {
        auto pl = mob::place(rwp_square(side, vmin, vmax, 0.0), {side / 2, side / 2, 0}, 21, i + 1, sec(1600));
        auto st = mob::place(ss, {}, 22, i + 1, sec(10));
        REQUIRE(pl.has_value());
        REQUIRE(st.has_value());
        const SimTime at = sec(1500), at0 = sec(0.001);
        x_plain.push_back(pl->trajectory.at(at, pl->initial).x);
        x_steady.push_back(st->trajectory.at(at0, st->initial).x);
        v_plain.push_back(speed_of(mob::velocity_at(pl->trajectory, pl->initial, at)));
        v_steady.push_back(speed_of(mob::velocity_at(st->trajectory, st->initial, at0)));
    }
    auto mean = [](const std::vector<double>& v) {
        double s = 0;
        for (const double x : v) s += x;
        return s / static_cast<double>(v.size());
    };
    auto sd = [&](const std::vector<double>& v) {
        const double m = mean(v);
        double s = 0;
        for (const double x : v) s += (x - m) * (x - m);
        return std::sqrt(s / static_cast<double>(v.size() - 1));
    };
    const double nn = static_cast<double>(n);
    INFO("sd x plain " << sd(x_plain) << ", steady " << sd(x_steady) << "; mean speed plain " << mean(v_plain)
                       << ", steady " << mean(v_steady) << " (uniform would be " << side / std::sqrt(12.0) << ")");
    CHECK(sd(x_steady) < 0.93 * side / std::sqrt(12.0));
    CHECK(std::abs(sd(x_plain) - sd(x_steady)) < 4 * sd(x_steady) / std::sqrt(2 * nn) * std::sqrt(2.0));
    CHECK(std::abs(mean(v_plain) - mean(v_steady)) <
          4 * std::sqrt(sd(v_plain) * sd(v_plain) / nn + sd(v_steady) * sd(v_steady) / nn));
    CHECK(std::abs(mean(v_steady) - (vmax - vmin) / std::log(vmax / vmin)) < 4 * sd(v_steady) / std::sqrt(nn));
}

TEST_CASE("random walk 2-D: inside the bounds, speeds in range, both modes", "[netmodel][mobility]") {
    for (const auto mode : {ns3::RandomWalk2dParams::Mode::Distance, ns3::RandomWalk2dParams::Mode::Time}) {
        mob::RandomWalk2d w;
        w.params.mode = mode;
        w.params.bounds = {0, 30, 0, 20};
        w.params.time = sec(2.5);
        w.params.distance = 7;
        for (std::uint64_t key = 1; key <= 10; ++key) {
            auto p = mob::place(w, {15, 10, 0}, 31, key, sec(400));
            REQUIRE(p.has_value());
            REQUIRE(p->trajectory.waypoints().size() > 40);
            for (int i = 0; i <= 4000; ++i) {
                const Position q = p->trajectory.at(sec(0.1 * i), p->initial);
                CHECK(q.x >= -1e-9);
                CHECK(q.x <= 30 + 1e-9);
                CHECK(q.y >= -1e-9);
                CHECK(q.y <= 20 + 1e-9);
                const double v = speed_of(mob::velocity_at(p->trajectory, p->initial, sec(0.1 * i + 0.05)));
                if (v > 0) {
                    CHECK(v >= 2.0 - 1e-6);
                    CHECK(v <= 4.0 + 1e-6);
                }
            }
        }
    }
    mob::RandomWalk2d outside;
    CHECK_FALSE(mob::place(outside, {150, 50, 0}, 1, 1, sec(10)).has_value());
}

TEST_CASE("Gauss-Markov: alpha 1 keeps the mean velocity; any alpha stays in the box", "[netmodel][mobility]") {
    mob::GaussMarkov g;  // ns-3's defaults: alpha 1, so the velocity is the drawn mean forever
    auto p = mob::place(g, {0, 0, 50}, 41, 1, sec(20));
    REQUIRE(p.has_value());
    const double v0 = speed_of(mob::velocity_at(p->trajectory, p->initial, sec(0.5)));
    CHECK(v0 > 0.0);
    CHECK(v0 <= 1.0);
    for (int k = 1; k < 20; ++k)
        CHECK(std::abs(speed_of(mob::velocity_at(p->trajectory, p->initial, sec(k + 0.5))) - v0) < 1e-9);
    g.params.alpha = 0.85;
    g.params.bounds = {-20, 20, -20, 20, 0, 10};
    g.params.mean_velocity = ns3::Variable::uniform(2, 4);
    for (std::uint64_t key = 1; key <= 20; ++key) {
        auto q = mob::place(g, {0, 0, 5}, 43, key, sec(300));
        REQUIRE(q.has_value());
        for (int i = 0; i <= 3000; ++i) {
            const Position r = q->trajectory.at(sec(0.1 * i), q->initial);
            // Reflection keeps the next step inside whenever |v| dt is below the box's width; the
            // clamp at each step's start catches what it does not (gauss-markov-mobility-model.cc:155).
            CHECK(r.x >= -20 - 25);
            CHECK(r.x <= 20 + 25);
            CHECK(r.altitude >= 0 - 25);
            CHECK(r.altitude <= 10 + 25);
        }
        for (int k = 0; k <= 300; ++k) {
            const Position r = q->trajectory.at(sec(k) + SimTime::from_ps(2), q->initial);  // just after a step's clamp
            CHECK(r.x >= -20 - 1e-6);
            CHECK(r.x <= 20 + 1e-6);
            CHECK(r.y >= -20 - 1e-6);
            CHECK(r.y <= 20 + 1e-6);
        }
    }
}

TEST_CASE("constant velocity, and an instantaneous jump becomes a one-picosecond leg", "[netmodel][mobility]") {
    auto p = mob::place(mob::ConstantVelocity{{1.5, -2, 0.25}}, {1, 2, 3}, 1, 1, sec(100));
    REQUIRE(p.has_value());
    const Position at40 = p->trajectory.at(sec(40), p->initial);
    CHECK(std::abs(at40.x - 61) < 1e-9);
    CHECK(std::abs(at40.y - (-78)) < 1e-9);
    CHECK(std::abs(at40.altitude - 13) < 1e-9);
    auto j = mob::from_breakpoints({{SimTime{}, {0, 0, 0}}, {sec(5), {0, 0, 0}}, {sec(5), {10, 0, 0}}, {sec(10), {20, 0, 0}}});
    REQUIRE(j.has_value());
    CHECK(j->trajectory.at(sec(5), j->initial).x == 0.0);
    CHECK(j->trajectory.at(sec(5) + SimTime::from_ps(1), j->initial).x == 10.0);
    CHECK(std::abs(j->trajectory.at(sec(7.5), j->initial).x - 15.0) < 1e-6);
}

TEST_CASE("mobility parameters ns-3 asserts on are refused", "[netmodel][mobility]") {
    CHECK_FALSE(mob::validate(rwp_square(10, 0.0, 1, 0)).has_value());
    CHECK_FALSE(mob::validate(rwp_square(10, 1, 1, -1)).has_value());
    mob::SteadyStateRandomWaypoint s;  // ns-3's own defaults: an empty area
    CHECK_FALSE(mob::validate(s).has_value());
    mob::GaussMarkov g;
    g.params.alpha = 1.5;
    CHECK_FALSE(mob::validate(g).has_value());
    CHECK_FALSE(mob::place(mob::ConstantVelocity{}, {}, 1, 1, SimTime{}).has_value());
    CHECK(mob::validate(mob::RandomWalk2d{}).has_value());
}

// ---- the ns-3.46 oracle ------------------------------------------------------------------------

namespace {

std::map<std::string, double> read_oracle() {
    std::map<std::string, double> out;
    std::ifstream in(NETLAB_NETMODEL_NS3_MOBILITY_ORACLE);
    std::string line;
    while (std::getline(in, line)) {
        if (line.rfind("value \"", 0) != 0) continue;
        const auto q = line.find('"', 7);
        out[line.substr(7, q - 7)] = std::stod(line.substr(q + 1));
    }
    return out;
}

struct Moments {
    double n = 0, mean_speed = 0, var_speed = 0, mean_x = 0, var_x = 0, m4_x = 0, mean_r = 0, var_r = 0;
};

// The probe's statistics, computed the probe's way (two passes, the same divisors).
Moments moments_at(const std::vector<mob::Placed>& nodes, SimTime t, double side) {
    std::vector<double> xs, vs, rs;
    for (const auto& n : nodes) {
        const Position p = n.trajectory.at(t, n.initial);
        vs.push_back(speed_of(mob::velocity_at(n.trajectory, n.initial, t)));
        xs.push_back(p.x);
        rs.push_back(std::hypot(p.x - side / 2, p.y - side / 2));
    }
    Moments m;
    m.n = static_cast<double>(xs.size());
    for (std::size_t i = 0; i < xs.size(); ++i) {
        m.mean_speed += vs[i];
        m.mean_x += xs[i];
        m.mean_r += rs[i];
    }
    m.mean_speed /= m.n;
    m.mean_x /= m.n;
    m.mean_r /= m.n;
    for (std::size_t i = 0; i < xs.size(); ++i) {
        m.var_speed += (vs[i] - m.mean_speed) * (vs[i] - m.mean_speed);
        const double dx = xs[i] - m.mean_x;
        m.var_x += dx * dx;
        m.m4_x += dx * dx * dx * dx;
        m.var_r += (rs[i] - m.mean_r) * (rs[i] - m.mean_r);
    }
    m.var_speed /= m.n - 1;
    m.var_x /= m.n - 1;
    m.m4_x /= m.n;
    m.var_r /= m.n - 1;
    return m;
}

}  // namespace

TEST_CASE("random waypoint over time agrees with ns-3.46: the transient, the speed decay, the stationary state",
          "[netmodel][mobility][oracle]") {
    // sim/validation/reference/netmodel-mobility/ns3.ref, produced by
    // ~/netlab-oracles/ns3/mobility/rwp_probe.cc against the installed ns-3.46: 20 000 nodes per
    // configuration start at the centre of a 100 m square and move by random waypoint (speed
    // U[1, 5] m/s, pause 0 or 2 s), and 20 000 by the steady-state variant; ten sample times from
    // 0.5 s to 1280 s. The same ensembles here, from this simulator's streams, so the two agree in
    // distribution, not draw for draw: each statistic must lie within 4 standard errors of the
    // difference of the two independent estimates, each side's error from its own sample (the
    // variance's from its fourth moment). 120 comparisons; the run is deterministic.
    const auto ref = read_oracle();
    REQUIRE(ref.size() == 240);
    const double side = 100;
    const std::vector<double> times = {0.5, 5, 10, 20, 40, 80, 160, 320, 640, 1280};
    const std::uint32_t n = 20000;
    struct Config {
        std::string tag;
        mob::Model model;
    };
    mob::SteadyStateRandomWaypoint ss;
    ss.params = {1.0, 5.0, 0.0, 0.0, 0.0, side, 0.0, side, 0.0};
    const std::vector<Config> configs = {{"rwp|pause=0", rwp_square(side, 1, 5, 0.0)},
                                         {"rwp|pause=2", rwp_square(side, 1, 5, 2.0)},
                                         {"ssrwp", ss}};
    std::uint64_t key = 1;
    std::size_t compared = 0;
    for (const auto& c : configs) {
        std::vector<mob::Placed> nodes;
        nodes.reserve(n);
        for (std::uint32_t i = 0; i < n; ++i) {
            auto p = mob::place(c.model, {side / 2, side / 2, 0}, 1, key++, sec(times.back() + 1));
            REQUIRE(p.has_value());
            nodes.push_back(std::move(*p));
        }
        for (const double t : times) {
            const Moments ours = moments_at(nodes, sec(t), side);
            auto get = [&](const char* what) {
                std::ostringstream k;
                k << c.tag << "|t=" << t << '|' << what;
                const auto it = ref.find(k.str());
                REQUIRE(it != ref.end());
                return it->second;
            };
            const double rn = get("n");
            auto agree = [&](const char* what, double a, double b, double se_a2, double se_b2) {
                const double tol = 4 * std::sqrt(se_a2 + se_b2);
                INFO(c.tag << " t=" << t << " " << what << ": netlab " << a << ", ns-3 " << b << ", tolerance " << tol);
                CHECK(std::abs(a - b) <= tol);
                ++compared;
            };
            agree("mean_speed", ours.mean_speed, get("mean_speed"), ours.var_speed / ours.n, get("var_speed") / rn);
            agree("mean_x", ours.mean_x, get("mean_x"), ours.var_x / ours.n, get("var_x") / rn);
            agree("mean_r", ours.mean_r, get("mean_r"), ours.var_r / ours.n, get("var_r") / rn);
            const double rv = get("var_x");
            agree("var_x", ours.var_x, rv, std::max(0.0, ours.m4_x - ours.var_x * ours.var_x) / ours.n,
                  std::max(0.0, get("m4_x") - rv * rv) / rn);
        }
    }
    CHECK(compared == 120);
}

// ---- moving nodes in different partitions -----------------------------------------------------

namespace {

// Every 7 ms (+ a per-node offset) records its distance to every node of the network, read from
// the trajectories at that instant -- nodes in other partitions included -- and forwards a packet
// along the chain so that the partitions really exchange events.
class Watcher : public ProcessBehaviour {
public:
    Watcher(const std::vector<NodeIndex>* all, bool right, SimTime period) : all_(all), right_(right), period_(period) {}
    void setup(ModuleSetup& s) override {
        dist_ = &s.stat("Watcher.Distance (m)", StatKind::Sample);
        dist_->enable_vector(true);
        got_ = &s.stat("Watcher.Received (packets)", StatKind::Sample);
        got_->enable_vector(true);
    }
    void begin(ModuleContext& c) override { c.schedule_self(period_, 0); }
    void on_self(ModuleContext& c, std::uint32_t, std::uint64_t) override {
        const Position me = c.network().position(c.node(), c.now());
        for (const NodeIndex n : *all_) dist_->record(c.now(), distance(me, c.network().position(n, c.now())));
        if (right_) (void)c.send(0, packet::Packet::abstract(c.ids(), c.now(), 800));
        c.schedule_self(period_, 0);
    }
    void on_packet(ModuleContext& c, unsigned, packet::Packet p) override {
        got_->record(c.now(), distance(c.network().position(c.node(), c.now()), Position{}));
        (void)p;
    }

private:
    const std::vector<NodeIndex>* all_;
    bool right_;
    SimTime period_;
    Statistic* dist_ = nullptr;
    Statistic* got_ = nullptr;
};

std::string run_moving_chain(std::uint32_t partitions, std::uint32_t threads) {
    Network net(2026);
    std::vector<NodeIndex> nodes;
    const std::size_t n_nodes = 8;
    const mob::Model models[] = {rwp_square(500, 2, 12, 0.5), mob::RandomWalk2d{{{0, 500, 0, 500}}},
                                 mob::GaussMarkov{}, mob::ConstantVelocity{{3, -1, 0}}};
    std::vector<ModuleIndex> tx, rx;
    for (std::size_t i = 0; i < n_nodes; ++i) {
        const std::string name = "m" + std::to_string(i);
        auto g = mob::GaussMarkov{};
        g.params.alpha = 0.7;
        g.params.bounds = {0, 500, 0, 500, 0, 50};
        const mob::Model m = i % 4 == 2 ? mob::Model{g} : models[i % 4];
        auto placed = mob::place(m, {50.0 + 40.0 * static_cast<double>(i), 60, 0}, net.seed(), mob::key_of(name), sec(2));
        REQUIRE(placed.has_value());
        auto node = net.add_node(name, placed->initial, placed->trajectory);
        REQUIRE(node.has_value());
        auto w = net.add_processor(*node, "watch",
                                   std::make_unique<Watcher>(&nodes, i + 1 < n_nodes, SimTime::from_us(7000 + 113 * static_cast<std::int64_t>(i))));
        REQUIRE(w.has_value());
        TxChannelAttrs ta;
        ta.data_rate_bps = 1e7;
        auto t = net.add_transmitter(*node, "tx", LinkKind::PointToPoint, {ta});
        auto r = net.add_receiver(*node, "rx", LinkKind::PointToPoint, {RxChannelAttrs{}});
        REQUIRE(t.has_value());
        REQUIRE(r.has_value());
        REQUIRE(net.add_stream(*node, StreamSpec{*w, 0, *t, 0}));
        REQUIRE(net.add_stream(*node, StreamSpec{*r, 0, *w, 0}));
        nodes.push_back(*node);
        tx.push_back(*t);
        rx.push_back(*r);
    }
    for (std::size_t i = 0; i + 1 < n_nodes; ++i) {
        LinkAttrs la;
        la.delay = SimTime::from_us(300 + 11 * static_cast<std::int64_t>(i));  // fixed: partitions may split here
        REQUIRE(net.add_ptp_link("l" + std::to_string(i), Endpoint{nodes[i], tx[i], kNone},
                                 Endpoint{nodes[i + 1], kNone, rx[i + 1]}, la, false));
    }
    auto part = partition_network(net, partitions);
    std::uint32_t used = 0;
    for (auto p : part) used = std::max(used, p + 1);
    REQUIRE(used == partitions);
    kernel::Simulation sim(kernel::Config{used, threads});
    REQUIRE(net.attach(sim, part));
    REQUIRE(net.run(sim, sec(1.5)));
    std::ostringstream out;
    for (const auto& s : net.stats().all()) {
        out << s->owner() << '|' << s->name() << '|' << s->series().size() << '\n';
        for (const auto& [t, v] : s->series()) out << t.ps() << ':' << bits(v) << ' ';
        out << '\n';
    }
    out << "events " << sim.events_executed() << '\n';
    return out.str();
}

}  // namespace

TEST_CASE("moving nodes in different partitions: bit-identical over 1/2/4 partitions and 1/2/4/8 threads",
          "[netmodel][mobility][determinism]") {
    // Eight nodes on a chain of fixed-delay links -- the one kind of link netmodel lets a moving
    // node have across a partition boundary (docs/netmodel.md, partition constraints) -- each
    // moving under one of the imported models, each sampling every node's position, its own
    // partition's and the others', from the trajectories.
    const std::string reference = run_moving_chain(1, 1);
    REQUIRE(reference.size() > 20'000);
    for (const std::uint32_t p : {1u, 2u, 4u})
        for (const std::uint32_t t : {1u, 2u, 4u, 8u}) {
            INFO("partitions " << p << " threads " << t);
            CHECK(run_moving_chain(p, t) == reference);
        }
}

// ---- a network placed on the earth (geometry.hpp; findings K84 and W63) ------------------------

TEST_CASE("metre_grid_lat_long and geocentric give the reference's figures (K84's probe)") {
    using netlab::netmodel::geocentric;
    using netlab::netmodel::metre_grid_lat_long;
    // sim/tools/opnet/probes/geo-pdf/run.txt, printed with %.12g: m2 and m3 of the metre subnet
    // `lab`, whose upper-left corner the probe put at latitude 90, longitude -20, and g1 of the
    // degree grid.
    const auto m2 = metre_grid_lat_long(90.0, -20.0, 0.0, 100.0);
    CHECK(std::abs(m2.lat_deg - 89.9991016847) < 1e-10);
    CHECK(m2.lon_deg == -20.0);
    const auto m3 = metre_grid_lat_long(90.0, -20.0, 100.0, 100.0);
    CHECK(std::abs(m3.lat_deg - 89.9991016847) < 1e-10);
    CHECK(std::abs(m3.lon_deg - 37.2957795157) < 1e-9);  // the cosine of the point's own latitude
    const auto g3 = geocentric(m3.lat_deg, m3.lon_deg, 500.0);
    CHECK(std::abs(g3.x - 79.5580479473) < 1e-6);
    CHECK(std::abs(g3.y - 60.5977303478) < 1e-6);
    CHECK(std::abs(g3.z - 6378636.99922) < 1e-5);
    const auto g1 = geocentric(20.0, 10.0, 100.0);
    CHECK(std::abs(g1.x - 5902526.26075) < 1e-5);
    CHECK(std::abs(g1.y - 1040774.63411) < 1e-5);
    CHECK(std::abs(g1.z - 2181485.53291) < 1e-5);
}

TEST_CASE("earth_distance is the geocentric chord, and longer than the grid's where latitudes differ (W63)") {
    using netlab::netmodel::EarthAnchor;
    using netlab::netmodel::Position;
    // WLAN-11e_study's metre subnet: its corner (case_wlan_11e.cpp). The two points are nQAP and a
    // station 654 m north of it: on the grid 889.056 m apart, on the earth 0.98 m more, because
    // each point's longitude is divided by the cosine of its own latitude 30 km from the corner.
    // The figure is the same formula in sim/tools/opnet/probes/wlan-11e-study/w63_earth.py.
    const EarthAnchor a{false, 24.87070640176599 + 0.4961147902869619 / 2.0, -53.21227373068434 - 0.679249448123602 / 2.0};
    const Position ap{30000.0, 21000.0, 0.0}, sta{30602.25, 20346.0, 0.0};
    CHECK(std::abs(netlab::netmodel::distance(ap, sta) - 889.056276340) < 1e-6);
    CHECK(std::abs(netlab::netmodel::earth_distance(a, ap, sta) - 890.035355789) < 1e-6);
    CHECK(netlab::netmodel::distance(ap, sta, &a) == netlab::netmodel::earth_distance(a, ap, sta));
    CHECK(netlab::netmodel::distance(ap, sta, nullptr) == netlab::netmodel::distance(ap, sta));
    // Along one latitude, the chord of a short east-west step is the step, to the curvature.
    CHECK(std::abs(netlab::netmodel::earth_distance(a, ap, Position{31600.0, 21000.0, 0.0}) - 1600.0) < 1e-4);
    // A degree grid: x is the longitude, y the latitude.
    const EarthAnchor deg{true, 0.0, 0.0};
    const auto ll = netlab::netmodel::lat_long(deg, Position{10.0, 20.0, 0.0});
    CHECK(ll.lat_deg == 20.0);
    CHECK(ll.lon_deg == 10.0);
}

TEST_CASE("radio_closure and radio_propdel measure through the network's placement when it has one (W63)") {
    using namespace netlab::netmodel;
    const EarthAnchor a{false, 24.87070640176599 + 0.4961147902869619 / 2.0, -53.21227373068434 - 0.679249448123602 / 2.0};
    TransmissionData td;
    td.kind = LinkKind::Radio;
    td.tx_pos = td.tx_pos_end = Position{30000.0, 21000.0, 0.0};
    td.rx_pos = td.rx_pos_end = Position{30602.25, 20346.0, 0.0};
    StageContext c;
    stages::radio_propdel()(td, c);
    CHECK(td.distance_m == distance(td.tx_pos, td.rx_pos));
    td.earth = &a;
    stages::radio_propdel()(td, c);
    CHECK(td.distance_m == earth_distance(a, td.tx_pos, td.rx_pos));
    CHECK(td.end_distance_m == earth_distance(a, td.tx_pos_end, td.rx_pos_end));
    CHECK(td.prop_delay == netlab::SimTime::from_seconds(td.distance_m / kReferencePropagationVelocity));
    td.distance_m = 0.0;
    stages::radio_closure(890.0, false)(td, c);  // 889.06 m on the grid, 890.04 m on the earth
    CHECK(td.distance_m == earth_distance(a, td.tx_pos, td.rx_pos));
    CHECK_FALSE(td.closure);
}
