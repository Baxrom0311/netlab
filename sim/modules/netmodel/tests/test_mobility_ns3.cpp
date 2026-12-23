// PROVENANCE: ports of ns-3's own mobility tests, from https://gitlab.com/nsnam/ns-3-dev commit
// 8e24dcabcfe202dd00184eb362b56cfc3064fcd9 (GPL-2.0-only):
//   src/mobility/test/rectangle-closest-border-test.cc                (c) 2023 Universidade Federal do Pará
//   src/mobility/test/mobility-test-suite.cc                          (c) 2010 Phillip Sitbon / University of Washington
//   src/mobility/test/steady-state-random-waypoint-mobility-model-test.cc  (c) 2009 IITP RAS
// Each case names the ns-3 test case and lines it ports; vectors and tolerances are ns-3's.
// NS_TEST_EXPECT_MSG_EQ_TOL(a, b, tol) is written CHECK(|a - b| <= tol). What changed: ns-3 asks
// its models for positions from scheduled events; here the same questions are asked of the
// model replayed as a function of time (WaypointModel::position_at) AND of the Trajectory built
// from it (what the simulator actually uses), and both must answer. The course-change counts of
// the LazyNotify cases are not ported: a trajectory has no course-change events to count.
#include <cmath>
#include <cstdint>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "netlab/netmodel/mobility.hpp"
#include "netlab/netmodel/ns3_mobility.hpp"

using namespace netlab;
using namespace netlab::netmodel;
using netmodel::ns3::Rectangle;
using netmodel::ns3::WaypointModel;

namespace {
bool within(double a, double b, double tol) { return std::abs(a - b) <= tol; }
SimTime sec(double s) { return SimTime::from_seconds(s); }

// Both answers of a waypoint model at t: its own replay, and the Trajectory built from it.
void check_x(const WaypointModel& m, double t, double expected) {
    auto placed = mobility::from_breakpoints(m.breakpoints());
    REQUIRE(placed.has_value());
    INFO("t = " << t << " s");
    CHECK(within(m.position_at(sec(t)).x, expected, 0.001));
    CHECK(within(placed->trajectory.at(sec(t), placed->initial).x, expected, 0.001));
}
}  // namespace

TEST_CASE("ns-3 RectangleClosestBorderTestSuite: all 25 cases", "[netmodel][mobility][ns3]") {
    // rectangle-closest-border-test.cc:86-176, rectangle (0, 10, 0, 10). The suite's diagram numbers
    // positions 1 to 26, but position 6 has no case: 25 AddTestCase calls, all ported.
    const Rectangle r{0.0, 10.0, 0.0, 10.0};
    using S = Rectangle::Side;
    struct V {
        double x, y;
        S side;
    };
    const std::vector<V> v = {
        {-5, 5, S::Left},          {2, 5, S::Left},            // :115-118
        {17, 5, S::Right},         {7, 5, S::Right},           // :120-123
        {5, -7, S::Bottom},        {5, 1, S::Bottom},          // :125-128
        {5, 15, S::Top},           {5, 7, S::Top},             // :130-133
        {-1, -1, S::BottomLeft},   {0, 0, S::BottomLeft},      // :135-138
        {11, -1, S::BottomRight},  {9, 1, S::BottomRight},     // :140-143
        {-1, 11, S::TopLeft},      {1, 9, S::TopLeft},         // :145-148
        {11, 11, S::TopRight},     {9, 9, S::TopRight},        // :150-153
        {5, 5, S::Top},                                         // :155-156
        {-30, 5, S::Left},         {5, 30, S::Top},            // :158-161
        {30, 5, S::Right},         {5, -30, S::Bottom},        // :162-165
        {-30, 40, S::TopLeft},     {40, 40, S::TopRight},      // :167-170
        {40, -30, S::BottomRight}, {-30, -30, S::BottomLeft},  // :171-176
    };
    REQUIRE(v.size() == 25);
    for (const auto& t : v) {
        INFO("(" << t.x << ", " << t.y << ")");
        CHECK(r.closest_side_or_corner({t.x, t.y, 0}) == t.side);
    }
}

TEST_CASE("ns-3 WaypointLazyNotifyFalse and WaypointLazyNotifyTrue: positions", "[netmodel][mobility][ns3]") {
    // mobility-test-suite.cc:86-104 and :160-178: waypoints at 0, 10 and 20 s on the diagonal;
    // x is 5 at 5 s and 15 at 15 s.
    for (const bool lazy : {false, true}) {
        (void)lazy;  // LazyNotify changes only when course changes are notified
        WaypointModel m;
        REQUIRE(m.add_waypoint(sec(0), {0, 0, 0}));
        REQUIRE(m.add_waypoint(sec(10), {10, 10, 10}));
        REQUIRE(m.add_waypoint(sec(20), {20, 20, 20}));
        check_x(m, 5, 5);
        check_x(m, 15, 15);
    }
}

TEST_CASE("ns-3 WaypointInitialPositionIsWaypoint: the five cases", "[netmodel][mobility][ns3]") {
    // mobility-test-suite.cc:233-371.
    {  // Case 1 (:236-253): false, SetPosition and no waypoints.
        WaypointModel m(false);
        m.set_position({10, 10, 10});
        CHECK(m.waypoints_left(sec(1)) == 0);
        check_x(m, 15, 10);
    }
    {  // Case 2 (:255-289): false, SetPosition after two waypoints.
        WaypointModel m(false);
        REQUIRE(m.add_waypoint(sec(5), {15, 15, 15}));
        REQUIRE(m.add_waypoint(sec(10), {20, 20, 20}));
        m.set_position({10, 10, 10});
        check_x(m, 3, 10);
        CHECK(m.waypoints_left(sec(3)) == 1);
        check_x(m, 8, 18);
        CHECK(m.waypoints_left(sec(8)) == 0);
    }
    {  // Case 3 (:291-306): true, SetPosition and no waypoints.
        WaypointModel m(true);
        m.set_position({10, 10, 10});
        CHECK(m.waypoints_left(sec(1)) == 0);
        check_x(m, 15, 10);
    }
    {  // Case 4 (:308-343): true, SetPosition after two waypoints: held at 10 until 5 s, then
       // jumps to the first waypoint and moves on.
        WaypointModel m(true);
        REQUIRE(m.add_waypoint(sec(5), {15, 15, 15}));
        REQUIRE(m.add_waypoint(sec(10), {20, 20, 20}));
        m.set_position({10, 10, 10});
        check_x(m, 3, 10);
        CHECK(m.waypoints_left(sec(3)) == 1);
        check_x(m, 6, 16);
        check_x(m, 15, 20);
    }
    {  // Case 5 (:345-365): a waypoint at 0 and SetPosition at 0: SetPosition wins.
        WaypointModel m(true);
        REQUIRE(m.add_waypoint(sec(0), {200, 200, 200}));
        REQUIRE(m.add_waypoint(sec(5), {15, 15, 15}));
        REQUIRE(m.add_waypoint(sec(10), {20, 20, 20}));
        m.set_position({10, 10, 10});
        check_x(m, 3, 10);
    }
}

TEST_CASE("ns-3 WaypointMobilityModelViaHelper: the allocator's position and the first waypoint",
          "[netmodel][mobility][ns3]") {
    // mobility-test-suite.cc:408-466. MobilityHelper::Install calls SetPosition with the
    // allocator's (0, 0, 0) before the waypoints are added.
    {
        WaypointModel m(false);
        m.set_position({0, 0, 0});
        REQUIRE(m.add_waypoint(sec(5), {20, 20, 20}));
        REQUIRE(m.add_waypoint(sec(10), {10, 10, 10}));
        check_x(m, 3, 20);
        check_x(m, 7.5, 15);
    }
    {
        WaypointModel m(true);
        m.set_position({0, 0, 0});
        REQUIRE(m.add_waypoint(sec(5), {20, 20, 20}));
        check_x(m, 3, 12);
    }
}

TEST_CASE("ns-3 SteadyStateRandomWaypointTest: speed and position distributions at 0.001 s and 1000 s",
          "[netmodel][mobility][ns3][steady-state]") {
    // steady-state-random-waypoint-mobility-model-test.cc:57-133. 10 000 nodes, MinSpeed 0.01,
    // MaxSpeed 20, no pause, X in [0, 1000], Y in [0, 600]; SeedManager::SetSeed(123) and
    // AssignStreams(100 * (i + 1)) become seed 123 and node key i + 1. Both instants must show the
    // stationary distribution: x mean 500 +- 25 and standard deviation 230 +- 10 -- not the
    // 288.7 of a uniform -- y 300 +- 15 and 140 +- 7, speed 2.6 +- 0.13 and 4.4 +- 0.22.
    //
    // ONE DEPARTURE, on the mean speed only. Its stationary value is (20 - 0.01) / ln(2000) =
    // 2.6300 with a standard error of 0.044 over 10 000 nodes, so ns-3's window [2.47, 2.73] sits
    // 0.03 below it and a correct model leaves it upwards about 1.4 % of the time per instant. Seed
    // 123 at 1000 s is such a draw here: 2.740, 2.5 standard errors high (eight seeds at three
    // instants average 2.632; sim/docs/netmodel.md, mobility). Rather than choose a seed that
    // passes, the test runs ns-3's seed and three more: every other statistic is held to ns-3's
    // tolerance on every seed and instant, and the mean speed POOLED over the four (40 000 nodes) to
    // ns-3's window and to 4 standard errors of the analytic value -- tighter than ns-3's window.
    mobility::SteadyStateRandomWaypoint m;
    m.params.min_speed = 0.01;
    m.params.max_speed = 20.0;
    m.params.min_pause = 0.0;
    m.params.max_pause = 0.0;
    m.params.min_x = 0;
    m.params.max_x = 1000;
    m.params.min_y = 0;
    m.params.max_y = 600;
    const std::uint32_t count = 10000;
    const double analytic_v = (20.0 - 0.01) / std::log(20.0 / 0.01);
    for (const double at : {0.001, 1000.0}) {
        double pooled_v = 0, pooled_v2 = 0;
        for (const std::uint64_t seed : {123ULL, 124ULL, 125ULL, 126ULL}) {
            double sum_x = 0, sum_y = 0, sum_v = 0;
            std::vector<double> xs, ys, vs;
            for (std::uint32_t i = 0; i < count; ++i) {
                auto n = mobility::place(m, {}, seed, i + 1, sec(at + 1));
                REQUIRE(n.has_value());
                const Position pos = n->trajectory.at(sec(at), n->initial);
                const Position v = mobility::velocity_at(n->trajectory, n->initial, sec(at));
                const double speed = std::sqrt(v.x * v.x + v.y * v.y + v.altitude * v.altitude);
                xs.push_back(pos.x);
                ys.push_back(pos.y);
                vs.push_back(speed);
                sum_x += pos.x;
                sum_y += pos.y;
                sum_v += speed;
                pooled_v += speed;
                pooled_v2 += speed * speed;
            }
            const double mean_x = sum_x / count, mean_y = sum_y / count, mean_v = sum_v / count;
            double dx = 0, dy = 0, dv = 0;
            for (std::size_t i = 0; i < count; ++i) {
                dx += (xs[i] - mean_x) * (xs[i] - mean_x);
                dy += (ys[i] - mean_y) * (ys[i] - mean_y);
                dv += (vs[i] - mean_v) * (vs[i] - mean_v);
            }
            const double dev_x = std::sqrt(dx / (count - 1)), dev_y = std::sqrt(dy / (count - 1)),
                         dev_v = std::sqrt(dv / (count - 1));
            INFO("seed " << seed << ", t = " << at << " s: mean x " << mean_x << ", y " << mean_y << ", speed "
                         << mean_v << "; sd x " << dev_x << ", y " << dev_y << ", speed " << dev_v);
            CHECK(within(mean_x, 500, 25.0));
            CHECK(within(mean_y, 300, 15.0));
            CHECK(within(dev_x, 230, 10.0));
            CHECK(within(dev_y, 140, 7.0));
            CHECK(within(dev_v, 4.4, 0.22));
        }
        const double n = 4.0 * count;
        const double mean_v = pooled_v / n;
        const double se = std::sqrt((pooled_v2 / n - mean_v * mean_v) / n);
        INFO("t = " << at << " s: pooled mean speed " << mean_v << " (analytic " << analytic_v << ", se " << se << ")");
        CHECK(within(mean_v, 2.6, 0.13));
        CHECK(within(mean_v, analytic_v, 4 * se));
    }
}
