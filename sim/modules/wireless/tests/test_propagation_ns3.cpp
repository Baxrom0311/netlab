// PROVENANCE: ports of ns-3's own known-answer tests for the propagation models imported in
// ns3_propagation.hpp, from https://gitlab.com/nsnam/ns-3-dev commit
// 8e24dcabcfe202dd00184eb362b56cfc3064fcd9 (GPL-2.0-only):
//   src/propagation/test/propagation-loss-model-test-suite.cc        Copyright (c) 2009 The Boeing Company
//   src/propagation/test/three-gpp-propagation-loss-model-test-suite.cc  SIGNET Lab, University of Padova
//   src/propagation/test/channel-condition-model-test-suite.cc         SIGNET Lab, University of Padova
// Each case names the ns-3 test case and lines it ports. The vectors and the tolerances are
// ns-3's, unchanged; NS_TEST_EXPECT_MSG_EQ_TOL(a, b, tol) is written CHECK(|a - b| <= tol). What
// changed: ns-3's Simulator scheduling and RngSeedManager are replaced by explicit times and by
// the keyed streams of propagation.hpp (a sample index becomes a seed). The O2I cases are ported
// in test_propagation_jakes_o2i.cpp, with the O2I model; the spatial-consistency variants are not
// ported, because that model is not imported.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "netlab/wireless/ns3_propagation.hpp"
#include "netlab/wireless/pipeline.hpp"
#include "netlab/wireless/propagation.hpp"

using namespace netlab;
using namespace netlab::wireless;
using netmodel::Position;
using propagation::ConditionMode;
using propagation::LosCondition;
using propagation::RunContext;
using propagation::ThreeGpp;
using propagation::ThreeGppModel;
using propagation::ThreeGppScenario;

namespace {

bool within(double a, double b, double tol) { return std::abs(a - b) <= tol; }
double dbm_to_w(double dbm) { return std::pow(10.0, dbm / 10.0) / 1000; }  // as the ns-3 tests do

struct PowerVector {
    Position pos;
    double pr_w;
    double tol;
};

// propagation-loss-model-test-suite.cc:82-83: "Pt = 10^(17.0206/10)/10^3 = .05035702 W".
const double kTxPowerW = 0.05035702;
const double kTxPowerDbm = 10 * std::log10(kTxPowerW) + 30;

}  // namespace

// ---- propagation-loss-model-test-suite.cc ---------------------------------------------------------

TEST_CASE("ns-3 FriisPropagationLossModelTestCase: received power at 100, 500, 1000, 2000 m",
          "[wireless][propagation][ns3][friis]") {
    // :74-136. "the test vectors have been determined for a wavelength of 0.125 m which
    // corresponds to a frequency of 2398339664.0 Hz in the vacuum" (:76-77).
    ns3::FriisParams p;
    p.frequency_hz = 2398339664.0;
    p.system_loss = 1.0;
    const std::vector<PowerVector> v = {
        {{100, 0, 0}, 4.98265e-10, 5e-16},  // :96-100
        {{500, 0, 0}, 1.99306e-11, 5e-17},  // :102-106
        {{1000, 0, 0}, 4.98265e-12, 5e-18}, // :108-112
        {{2000, 0, 0}, 1.24566e-12, 5e-18}, // :114-118
    };
    for (const auto& t : v) {
        const double result_w = dbm_to_w(ns3::friis_rx_dbm(p, kTxPowerDbm, ns3::distance_3d({0, 0, 0}, t.pos)));
        INFO("distance " << t.pos.x << " m: " << result_w << " W, expected " << t.pr_w);
        CHECK(within(result_w, t.pr_w, t.tol));
    }
}

TEST_CASE("ns-3 TwoRayGroundPropagationLossModelTestCase: Friis inside the crossover, d^-4 beyond",
          "[wireless][propagation][ns3][tworay]") {
    // :180-275, HeightAboveZ 1.5 m (:190).
    ns3::TwoRayGroundParams p;
    p.frequency_hz = 2398339664.0;
    p.system_loss = 1.0;
    p.height_above_z_m = 1.5;
    const std::vector<PowerVector> v = {
        {{100, 0, 0}, 4.98265e-10, 5e-16},        // :209-213, below the 226.1946 m crossover
        {{500, 0, 0}, 4.07891862e-12, 5e-16},     // :217-221
        {{1000, 0, 0}, 2.5493241375e-13, 5e-16},  // :223-227
        {{2000, 0, 0}, 1.593327585938e-14, 5e-16},// :229-233
        {{500, 0, 1}, 1.13303295e-11, 5e-16},     // :239-243, non-zero z
        {{1000, 0, 4}, 3.42742467375e-12, 5e-16}, // :247-251
        {{2000, 0, 10}, 9.36522547734e-13, 5e-16},// :255-259
    };
    for (const auto& t : v) {
        const double result_w = dbm_to_w(ns3::two_ray_ground_rx_dbm(p, kTxPowerDbm, {0, 0, 0}, t.pos));
        INFO("position (" << t.pos.x << ", 0, " << t.pos.altitude << "): " << result_w << " W, expected " << t.pr_w);
        CHECK(within(result_w, t.pr_w, t.tol));
    }
}

TEST_CASE("ns-3 LogDistancePropagationLossModelTestCase: exponent 3 from 40.045997 dB at 1 m",
          "[wireless][propagation][ns3][logdistance]") {
    // :318-380. "reference loss at 2.4 GHz is 40.045997" (:323-325), Exponent 3 (:326).
    ns3::LogDistanceParams p;
    p.reference_loss_db = 40.045997;
    p.exponent = 3;
    const std::vector<PowerVector> v = {
        {{10, 0, 0}, 4.98265e-9, 5e-15},   // :341-345
        {{20, 0, 0}, 6.22831e-10, 5e-16},  // :347-351
        {{40, 0, 0}, 7.78539e-11, 5e-17},  // :353-357
        {{80, 0, 0}, 9.73173e-12, 5e-17},  // :359-363
    };
    for (const auto& t : v) {
        const double result_w = dbm_to_w(ns3::log_distance_rx_dbm(p, kTxPowerDbm, t.pos.x));
        INFO("distance " << t.pos.x << " m: " << result_w << " W, expected " << t.pr_w);
        CHECK(within(result_w, t.pr_w, t.tol));
    }
}

// ---- three-gpp-propagation-loss-model-test-suite.cc -----------------------------------------------

namespace {

struct LossVector {
    double distance;
    bool los;
    double pr_dbm;
};

// The common body of the four deterministic 3GPP cases: BS at (0, 0, hBs), UT at (d, 0, 1.5),
// shadowing off, Always/NeverLos, 5 GHz, tolerance 5e-2 dB.
void check_3gpp_vectors(ThreeGppScenario sc, double h_bs, const std::vector<LossVector>& v) {
    for (const auto& t : v) {
        ThreeGpp cfg;
        cfg.scenario = sc;
        cfg.shadowing = false;
        cfg.condition = t.los ? ConditionMode::AlwaysLos : ConditionMode::NeverLos;
        const ThreeGppModel m(cfg);
        RunContext ctx;
        const Position bs{0.0, 0.0, h_bs};
        const Position ut{t.distance, 0.0, 1.5};
        const double rx = m.rx_dbm(ctx, 0.0, 0, 1, SimTime{}, bs, ut, 5.0e9);
        INFO("d = " << t.distance << " m, " << (t.los ? "LOS" : "NLOS") << ": " << rx << " dBm, expected "
                    << t.pr_dbm);
        CHECK(within(rx, t.pr_dbm, 5e-2));
    }
}

}  // namespace

TEST_CASE("ns-3 ThreeGppRmaPropagationLossModelTestCase", "[wireless][propagation][ns3][3gpp]") {
    // :84-202, hBS 35 m (:166).
    check_3gpp_vectors(ThreeGppScenario::RMa, 35.0,
                       {{10.0, true, -77.3784},      // :99-104
                        {100.0, true, -87.2965},     // :106-111
                        {1000.0, true, -108.5577},   // :113-118
                        {10000.0, true, -140.3896},  // :120-125
                        {10.0, false, -77.3784},     // :127-132
                        {100.0, false, -95.7718},    // :134-139
                        {1000.0, false, -133.5223},  // :141-146
                        {5000.0, false, -160.5169}});// :148-153
}

TEST_CASE("ns-3 ThreeGppUmaPropagationLossModelTestCase", "[wireless][propagation][ns3][3gpp]") {
    // :245-365, hBS 25 m.
    check_3gpp_vectors(ThreeGppScenario::UMa, 25.0,
                       {{10.0, true, -72.9380},
                        {100.0, true, -86.2362},
                        {1000.0, true, -109.7252},
                        {5000.0, true, -137.6794},
                        {10.0, false, -82.5131},
                        {100.0, false, -106.1356},
                        {1000.0, false, -144.7641},
                        {5000.0, false, -172.0753}});  // :260-315
}

TEST_CASE("ns-3 ThreeGppUmiPropagationLossModelTestCase, all eight vectors",
          "[wireless][propagation][ns3][3gpp]") {
    // :408-522, hBS 10 m. ns-3's own case adds only the first two of these eight vectors to
    // m_testVectors (:429, :436); the other six are assigned and never added, so upstream checks
    // two (sim/docs/wireless.md section 12.9). All eight are checked here.
    check_3gpp_vectors(ThreeGppScenario::UMiStreetCanyon, 10.0,
                       {{10.0, true, -69.8591},     // :424-429
                        {100.0, true, -88.4122},    // :431-436
                        {1000.0, true, -119.3114},  // :438-442, never added upstream
                        {5000.0, true, -147.2696},  // :444-448, never added upstream
                        {10.0, false, -76.7563},    // :450-454, never added upstream
                        {100.0, false, -107.9432},  // :456-460, never added upstream
                        {1000.0, false, -143.1886}, // :462-466, never added upstream
                        {5000.0, false, -167.8617}});// :468-472, never added upstream
}

TEST_CASE("ns-3 ThreeGppIndoorOfficePropagationLossModelTestCase", "[wireless][propagation][ns3][3gpp]") {
    // :565-686, hBS 3 m.
    check_3gpp_vectors(ThreeGppScenario::InHOfficeOpen, 3.0,
                       {{1.0, true, -50.8072},
                        {10.0, true, -63.7630},
                        {50.0, true, -75.7750},
                        {100.0, true, -80.9802},
                        {1.0, false, -50.8072},
                        {10.0, false, -73.1894},
                        {50.0, false, -99.7824},
                        {100.0, false, -111.3062}});  // :581-636
}

TEST_CASE("ns-3 ThreeGppShadowingTestCase: the shadowing has zero mean in LOS and in NLOS",
          "[wireless][propagation][ns3][3gpp][shadowing]") {
    // :1010-1356. A node moves at 1 m/s from (0, d, hUT) past a BS at (0, 0, hBS); the loss is
    // evaluated every second for 200 s, alternately as (a, b) and (b, a); the condition is LOS
    // until 99.5 s and NLOS after it. 400 independent runs; per position, the null hypothesis
    // that the mean loss equals the shadowing-free loss is tested at z = 1.96, as ns-3 does
    // (including its divisor sqrt(positions / 2), :1336 and :1347). A run's ns-3 stream index
    // (AssignStreams(testNum), :1121) becomes its seed. The two V2V vectors are not ported (the
    // V2V models are not imported); the five TR 38.901 vectors are (:1183-1260).
    struct Tv {
        ThreeGppScenario sc;
        double h_bs, h_ut, distance, std_los, std_nlos, f;
    };
    const std::vector<Tv> tvs = {
        {ThreeGppScenario::RMa, 25, 1.6, 100, 4, 8, 6e9},
        {ThreeGppScenario::RMa, 25, 1.6, 4000, 6, 8, 6e9},  // beyond the breakpoint distance
        {ThreeGppScenario::UMa, 25, 1.6, 100, 4, 6, 6e9},
        {ThreeGppScenario::UMiStreetCanyon, 10, 1.6, 100, 4, 7.82, 6e9},
        {ThreeGppScenario::InHOfficeOpen, 3, 1, 50, 3, 8.03, 6e9},
        {ThreeGppScenario::UMa, 25, 1.6, 100, 4, 6, 3.5e9},
        {ThreeGppScenario::UMiStreetCanyon, 10, 1.6, 100, 4, 7.82, 3.5e9},
    };
    const int num_samples = 400;
    const int num_positions = 200;
    for (const Tv& tv : tvs) {
        auto run = [&](std::uint64_t seed, bool shadowing) {
            ThreeGpp cfg;
            cfg.scenario = tv.sc;
            cfg.shadowing = shadowing;
            cfg.condition = ConditionMode::Custom;
            cfg.custom_condition = [](std::uint64_t, std::uint64_t, SimTime t) {
                return t < SimTime::from_ms(99'500) ? LosCondition::Los : LosCondition::Nlos;
            };
            cfg.shadowing_update_period = SimTime::from_ms(1000);
            const ThreeGppModel m(cfg);
            RunContext ctx;
            ctx.seed = seed;
            ctx.position = [&](std::uint64_t node, SimTime t) {
                return node == 0 ? Position{0.0, 0.0, tv.h_bs} : Position{t.seconds(), tv.distance, tv.h_ut};
            };
            std::vector<double> out;
            for (int i = 0; i < num_positions; ++i) {
                const SimTime t = SimTime::from_ms(1000 * i);
                const Position a = ctx.position(0, t);
                const Position b = ctx.position(1, t);
                out.push_back(i % 2 == 0 ? m.rx_dbm(ctx, 0, 0, 1, t, a, b, tv.f)
                                         : m.rx_dbm(ctx, 0, 1, 0, t, b, a, tv.f));
            }
            return out;
        };
        std::vector<double> mean(num_positions, 0.0);
        for (int s = 0; s < num_samples; ++s) {
            const auto r = run(static_cast<std::uint64_t>(s) + 1, true);
            for (int k = 0; k < num_positions; ++k) mean[static_cast<std::size_t>(k)] += r[static_cast<std::size_t>(k)];
        }
        for (double& m : mean) m /= num_samples;
        const auto true_mean = run(static_cast<std::uint64_t>(num_samples) + 1, false);
        int rejected = 0;
        for (int i = 0; i < num_positions; ++i) {
            const double sd = i < num_positions / 2 ? tv.std_los : tv.std_nlos;
            const double z = (mean[static_cast<std::size_t>(i)] - true_mean[static_cast<std::size_t>(i)]) /
                             (sd / std::sqrt(num_positions / 2));
            if (!within(z, 0.0, 1.96)) ++rejected;
            CHECK(within(z, 0.0, 1.96));
        }
        INFO("scenario " << static_cast<int>(tv.sc) << " at " << tv.f << " Hz: " << rejected << " of 200 rejected");
        CHECK(rejected == 0);
    }
}

TEST_CASE("ns-3 ThreeGppShadowingStdTestCase, per-link variant: sigma per LOS state",
          "[wireless][propagation][ns3][3gpp][shadowing]") {
    // :1359-1495, without the O2I half (in test_propagation_jakes_o2i.cpp) and without
    // InterUeSpatialConsistency (not imported): 3000 sites, one terminal, the shadow fading is the difference of the losses with
    // and without shadowing, split by the link's LOS state; each state needs at least 300 samples
    // (:1466) and its sample standard deviation must be within 4 standard errors, sigma/sqrt(2n),
    // of TR 38.901 Table 7.4.1-1 (:1476-1484).
    struct Sc {
        ThreeGppScenario sc;
        double h_bs, distance, std_los, std_nlos;
    };
    const std::vector<Sc> scenarios = {
        {ThreeGppScenario::UMa, 25, 80, 4, 6},
        {ThreeGppScenario::UMiStreetCanyon, 10, 60, 4, 7.82},
        {ThreeGppScenario::RMa, 35, 1000, 4, 8},
    };
    const std::uint64_t num_sites = 3000;
    const std::uint64_t terminal = num_sites;
    for (const Sc& sc : scenarios) {
        for (const double fc : {3.5e9, 28e9}) {
            if (sc.sc == ThreeGppScenario::RMa && fc > 7e9) continue;
            ThreeGpp on;
            on.scenario = sc.sc;
            ThreeGpp off = on;
            off.shadowing = false;
            const ThreeGppModel loss_on(on), loss_off(off);
            RunContext ctx;
            const Position term{sc.distance, 0, 1.5};
            const Position site{0, 0, sc.h_bs};
            std::array<std::vector<double>, 2> sf;
            for (std::uint64_t i = 0; i < num_sites; ++i) {
                const bool los = loss_on.condition(ctx, i, terminal, SimTime{}, site, term) == LosCondition::Los;
                sf[los ? 0 : 1].push_back(loss_on.rx_dbm(ctx, 0, i, terminal, SimTime{}, site, term, fc) -
                                          loss_off.rx_dbm(ctx, 0, i, terminal, SimTime{}, site, term, fc));
            }
            for (const bool los : {true, false}) {
                const auto& x = sf[los ? 0 : 1];
                REQUIRE(x.size() >= 300);
                const double n = static_cast<double>(x.size());
                double mean = 0, var = 0;
                for (const double v : x) mean += v / n;
                for (const double v : x) var += (v - mean) * (v - mean) / (n - 1);
                const double expected = los ? sc.std_los : sc.std_nlos;
                INFO("scenario " << static_cast<int>(sc.sc) << " at " << fc / 1e9 << " GHz, " << (los ? "LOS" : "NLOS")
                                 << ": sigma " << std::sqrt(var) << " over " << x.size() << ", expected " << expected);
                CHECK(within(std::sqrt(var), expected, 4 * expected / std::sqrt(2.0 * n)));
            }
        }
    }
}

TEST_CASE("ns-3 ThreeGppUmaEnvironmentHeightTestCase: the share of each effective height",
          "[wireless][propagation][ns3][3gpp]") {
    // :1801-1914. 10 000 static LOS links at 0.7 GHz, d2D 1400 m, hBS 25 m, hUT 22.5 m. A static
    // link's loss must not change between evaluations and must be reciprocal (1e-9), and the
    // shares of hE in {1, 12, 15, 18, 21} m must be within 4 standard deviations of TR 38.901
    // Table 7.4.1-1 note 1.
    const double f = 0.7e9, d2 = 1400, h_bs = 25, h_ut = 22.5;
    auto path_loss = [&](double h_e) {  // GetPathLoss, :1826-1840
        const double speed_of_light = 299792458.0;
        const double breakpoint = 4 * (h_bs - h_e) * (h_ut - h_e) * f / speed_of_light;
        const double distance3d = std::hypot(d2, h_bs - h_ut);
        const double fc_ghz = f / 1e9;
        if (d2 <= breakpoint) return 28.0 + 22 * std::log10(distance3d) + 20 * std::log10(fc_ghz);
        return 28.0 + 40 * std::log10(distance3d) + 20 * std::log10(fc_ghz) -
               9 * std::log10(std::pow(breakpoint, 2) + std::pow(h_bs - h_ut, 2));
    };
    const double g = 5.0 / 4 * std::pow(d2 / 100, 3) * std::exp(-d2 / 150);
    const double c = std::pow((h_ut - 13) / 10, 1.5) * g;
    const double ground_prob = 1 / (1 + c);
    const std::vector<double> other_heights{12, 15, 18, 21};
    std::map<double, double> expected_prob{{1.0, ground_prob}};
    for (const double h : other_heights) expected_prob[h] = (1 - ground_prob) / static_cast<double>(other_heights.size());

    ThreeGpp cfg;
    cfg.scenario = ThreeGppScenario::UMa;
    cfg.shadowing = false;
    cfg.condition = ConditionMode::AlwaysLos;
    const ThreeGppModel m(cfg);
    RunContext ctx;
    const Position bs{0, 0, h_bs};
    const Position ut{d2, 0, h_ut};
    const std::uint32_t num_links = 10000;
    std::vector<double> losses;
    int unstable = 0, unreciprocal = 0;
    for (std::uint64_t i = 1; losses.size() < num_links; ++i) {
        const double loss = -m.rx_dbm(ctx, 0, 0, i, SimTime{}, bs, ut, f);
        if (!within(-m.rx_dbm(ctx, 0, 0, i, SimTime{}, bs, ut, f), loss, 1e-9)) ++unstable;
        if (!within(-m.rx_dbm(ctx, 0, i, 0, SimTime{}, ut, bs, f), loss, 1e-9)) ++unreciprocal;
        losses.push_back(loss);
    }
    CHECK(unstable == 0);
    CHECK(unreciprocal == 0);
    std::sort(losses.begin(), losses.end());
    for (const auto& [height, prob] : expected_prob) {
        const double loss = path_loss(height);
        const auto first = std::lower_bound(losses.begin(), losses.end(), loss - 1e-6);
        const auto last = std::upper_bound(losses.begin(), losses.end(), loss + 1e-6);
        const double share = static_cast<double>(std::distance(first, last)) / num_links;
        INFO("hE " << height << " m: share " << share << ", expected " << prob);
        CHECK(within(share, prob, 4 * std::sqrt(prob * (1 - prob) / num_links)));
    }
}

TEST_CASE("ns-3 ThreeGppShadowingFirstEvaluationTestCase: a static link keeps its shadowing",
          "[wireless][propagation][ns3][3gpp][shadowing]") {
    // :2461-2520: UMa at 3.5 GHz, NLOS, 50 static links; the second evaluation equals the first.
    ThreeGpp cfg;
    cfg.scenario = ThreeGppScenario::UMa;
    cfg.condition = ConditionMode::NeverLos;
    const ThreeGppModel m(cfg);
    RunContext ctx;
    for (std::uint64_t i = 0; i < 50; ++i) {
        const Position site{0, 0, 25};
        const Position term{30.0 + 5.0 * static_cast<double>(i), 20, 1.5};
        const double first = m.rx_dbm(ctx, 0, 2 * i, 2 * i + 1, SimTime{}, site, term, 3.5e9);
        const double second = m.rx_dbm(ctx, 0, 2 * i, 2 * i + 1, SimTime{}, site, term, 3.5e9);
        CHECK(within(second, first, 1e-9));
    }
}

// ---- channel-condition-model-test-suite.cc -------------------------------------------------------

TEST_CASE("ns-3 ThreeGppChannelConditionModelTestCase: the LOS probability of every scenario",
          "[wireless][propagation][ns3][3gpp][condition]") {
    // :83-276. UpdatePeriod 9 ms, one evaluation every 10 ms, 500 000 evaluations per vector,
    // tolerance 2.5e-3 on the LOS share (:90, :242, :257-270). ns-3's list adds its 50 m UMi
    // vector twice (:179 and :181); it is ported once.
    struct Cv {
        Position a, b;
        double plos;
        ThreeGppScenario sc;
    };
    const std::vector<Cv> v = {
        {{0, 0, 35.0}, {10, 0, 1.5}, 1, ThreeGppScenario::RMa},
        {{0, 0, 35.0}, {100, 0, 1.5}, std::exp(-(100.0 - 10.0) / 1000.0), ThreeGppScenario::RMa},
        {{0, 0, 35.0}, {1000, 0, 1.5}, std::exp(-(1000.0 - 10.0) / 1000.0), ThreeGppScenario::RMa},
        {{0, 0, 25.0}, {18, 0, 1.5}, 1, ThreeGppScenario::UMa},
        {{0, 0, 25.0}, {50, 0, 1.5}, (18.0 / 50.0 + std::exp(-50.0 / 63.0) * (1.0 - 18.0 / 50.0)) * (1.0 + 0),
         ThreeGppScenario::UMa},
        {{0, 0, 25.0}, {50, 0, 15}, (18.0 / 50.0 + std::exp(-50.0 / 63.0) * (1.0 - 18.0 / 50.0)) *
                                        (1.0 + std::pow(2.0 / 10.0, 1.5) * 5.0 / 4.0 * std::pow(50.0 / 100.0, 3) *
                                                   std::exp(-50.0 / 150.0)),
         ThreeGppScenario::UMa},
        {{0, 0, 25.0}, {100, 0, 1.5}, (18.0 / 100.0 + std::exp(-100.0 / 63.0) * (1.0 - 18.0 / 100.0)) * (1.0 + 0),
         ThreeGppScenario::UMa},
        {{0, 0, 25.0}, {100, 0, 15}, (18.0 / 100.0 + std::exp(-100.0 / 63.0) * (1.0 - 18.0 / 100.0)) *
                                         (1.0 + std::pow(2.0 / 10.0, 1.5) * 5.0 / 4.0 * 1.0 * std::exp(-100.0 / 150.0)),
         ThreeGppScenario::UMa},
        {{0, 0, 10.0}, {18, 0, 1.5}, 1, ThreeGppScenario::UMiStreetCanyon},
        {{0, 0, 10.0}, {50, 0, 1.5}, (18.0 / 50.0 + std::exp(-50.0 / 36.0) * (1.0 - 18.0 / 50.0)),
         ThreeGppScenario::UMiStreetCanyon},
        {{0, 0, 10.0}, {100, 0, 15}, (18.0 / 100.0 + std::exp(-100.0 / 36.0) * (1.0 - 18.0 / 100.0)),
         ThreeGppScenario::UMiStreetCanyon},
        {{0, 0, 2.0}, {1.2, 0, 1.5}, 1, ThreeGppScenario::InHOfficeMixed},
        {{0, 0, 2.0}, {5, 0, 1.5}, std::exp(-(5.0 - 1.2) / 4.7), ThreeGppScenario::InHOfficeMixed},
        {{0, 0, 2.0}, {10, 0, 1.5}, std::exp(-(10.0 - 6.5) / 32.6) * 0.32, ThreeGppScenario::InHOfficeMixed},
        {{0, 0, 3.0}, {5, 0, 1.5}, 1, ThreeGppScenario::InHOfficeOpen},
        {{0, 0, 3.0}, {30, 0, 1.5}, std::exp(-(30.0 - 5.0) / 70.8), ThreeGppScenario::InHOfficeOpen},
        {{0, 0, 3.0}, {100, 0, 1.5}, std::exp(-(100.0 - 49.0) / 211.7) * 0.54, ThreeGppScenario::InHOfficeOpen},
    };
    const std::uint32_t number_of_reps = 500000;
    for (const Cv& t : v) {
        ThreeGpp cfg;
        cfg.scenario = t.sc;
        cfg.condition_update_period = SimTime::from_ms(9);
        const ThreeGppModel m(cfg);
        RunContext ctx;
        std::uint64_t num_los = 0;
        for (std::uint32_t j = 0; j < number_of_reps; ++j)
            if (m.condition(ctx, 0, 1, SimTime::from_ms(10 * static_cast<std::int64_t>(j)), t.a, t.b) == LosCondition::Los)
                ++num_los;
        const double result_plos = static_cast<double>(num_los) / number_of_reps;
        INFO("scenario " << static_cast<int>(t.sc) << " b = (" << t.b.x << ", " << t.b.altitude << "): " << result_plos
                         << ", expected " << t.plos);
        CHECK(within(result_plos, t.plos, 2.5e-3));
    }
}

TEST_CASE("ns-3 ThreeGppChannelConditionReuseTestCase: conditions are per run",
          "[wireless][propagation][ns3][3gpp][condition]") {
    // :488-530. UMi, 100 links; at 15 m every link is LOS, at 5 km the LOS share is under 0.1 --
    // which fails if the first run's conditions were reused. Here a run is a RunContext, and the
    // model keeps no condition cache at all.
    ThreeGpp cfg;
    cfg.scenario = ThreeGppScenario::UMiStreetCanyon;
    const ThreeGppModel m(cfg);
    auto run = [&](double distance) {
        RunContext ctx;
        double los_share = 0;
        for (std::uint64_t i = 1; i <= 100; ++i)
            los_share += (m.condition(ctx, 0, i, SimTime{}, {0, 0, 10}, {distance, 0, 1.5}) == LosCondition::Los ? 1.0 : 0.0) / 100;
        return los_share;
    };
    CHECK(within(run(15), 1, 1e-9));
    CHECK(run(5000) < 0.1);
}
