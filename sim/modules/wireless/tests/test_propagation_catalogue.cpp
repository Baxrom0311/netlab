// PROVENANCE: ports of ns-3's own tests for the models of ns-3's propagation catalogue imported on
// the branch sim/ns3-propagation-catalogue (2026-12-24), from https://gitlab.com/nsnam/ns-3-dev
// commit 8e24dcabcfe202dd00184eb362b56cfc3064fcd9 (GPL-2.0-only):
//   src/propagation/test/three-gpp-propagation-loss-model-test-suite.cc
//   src/propagation/test/probabilistic-v2v-channel-condition-model-test.cc
//     Copyright (c) 2019, 2020 SIGNET Lab, Department of Information Engineering, University of Padova
//   src/propagation/test/propagation-loss-model-test-suite.cc   Copyright (c) 2009 The Boeing Company
//   src/propagation/test/itu-r-1411-los-test-suite.cc, itu-r-1411-nlos-over-rooftop-test-suite.cc,
//   kun-2600-mhz-test-suite.cc, okumura-hata-test-suite.cc
//     Copyright (c) 2011,2012 Centre Tecnologic de Telecomunicacions de Catalunya (CTTC), Marco Miozzo
//   src/buildings/test/buildings-pathloss-test.cc (its ITU-R P.1238 vector)
//     Copyright (c) 2011 CTTC, Marco Miozzo
//   src/buildings/test/buildings-channel-condition-model-test.cc
//     Copyright (c) 2019 SIGNET Lab, Department of Information Engineering, University of Padova
//   src/buildings/test/three-gpp-v2v-channel-condition-model-test.cc
//     Copyright (c) 2020 SIGNET Lab, University of Padova; 2020 CTTC
// Each case names the ns-3 test case and lines it ports; vectors and tolerances are ns-3's,
// unchanged, and NS_TEST_EXPECT_MSG_EQ_TOL(a, b, tol) is written CHECK(|a - b| <= tol). What
// changed is what test_propagation_ns3.cpp says: explicit times for Simulator::Schedule, keyed
// streams for RngSeedManager, and positions passed as values. Cases that are ours say so; the
// "[oracle]" cases are ours and compare with ns-3.46's numbers in
// sim/validation/reference/wireless-catalogue/ns3.ref.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <map>
#include <set>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "netlab/netmodel/pipeline.hpp"
#include "netlab/wireless/medium.hpp"
#include "netlab/wireless/ns3_propagation.hpp"
#include "netlab/wireless/ns3_propagation_catalogue.hpp"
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
using wireless::ns3::VehicleDensity;

namespace {
bool within(double a, double b, double tol) { return std::abs(a - b) <= tol; }

std::map<std::string, double> read_oracle() {
    std::map<std::string, double> out;
    std::ifstream in(NETLAB_WIRELESS_NS3_CATALOGUE_ORACLE);
    std::string line;
    while (std::getline(in, line)) {
        if (line.rfind("value \"", 0) != 0) continue;
        const auto q = line.find('"', 7);
        out[line.substr(7, q - 7)] = std::stod(line.substr(q + 1));
    }
    return out;
}

double at(const std::map<std::string, double>& ref, const std::string& key) {
    const auto it = ref.find(key);
    INFO("oracle key " << key);
    REQUIRE(it != ref.end());
    return it->second;
}

struct Moments {
    double n = 0, mean = 0, var = 0, m4 = 0;
    std::vector<double> sorted;
};

Moments moments(std::vector<double> x) {
    Moments m;
    m.n = static_cast<double>(x.size());
    for (const double v : x) m.mean += v;
    m.mean /= m.n;
    for (const double v : x) {
        m.var += (v - m.mean) * (v - m.mean);
        m.m4 += std::pow(v - m.mean, 4);
    }
    m.var /= m.n - 1;
    m.m4 /= m.n;
    std::sort(x.begin(), x.end());
    m.sorted = std::move(x);
    return m;
}

// Our sample against an oracle distribution "<prefix>|": the mean and the variance within 4
// standard errors of the difference, and at each of the oracle's nine quantiles x_p: our share of
// samples at or below x_p is at least p, and our share strictly below it at most p, each within 4
// binomial standard errors of the difference (so a point mass, e.g. at 0, is handled).
void check_distribution(const std::map<std::string, double>& ref, const std::string& k, const Moments& m) {
    const double n = at(ref, k + "n");
    INFO(k << " mean " << m.mean << " against " << at(ref, k + "mean") << ", var " << m.var << " against "
           << at(ref, k + "var"));
    CHECK(within(m.mean, at(ref, k + "mean"), 4 * std::sqrt(m.var / m.n + at(ref, k + "var") / n)));
    const double se_var = std::sqrt((m.m4 - m.var * m.var) / m.n + (at(ref, k + "m4") - std::pow(at(ref, k + "var"), 2)) / n);
    CHECK(within(m.var, at(ref, k + "var"), 4 * se_var));
    for (int q = 1; q <= 9; ++q) {
        const double x = at(ref, k + "q" + std::to_string(q * 10));
        const double at_or_below =
            static_cast<double>(std::upper_bound(m.sorted.begin(), m.sorted.end(), x) - m.sorted.begin()) / m.n;
        const double below =
            static_cast<double>(std::lower_bound(m.sorted.begin(), m.sorted.end(), x) - m.sorted.begin()) / m.n;
        const double p = q / 10.0;
        const double tol = 4 * std::sqrt(2 * p * (1 - p) / n) + 1.0 / n;  // + ns-3's index q n / 10
        INFO("q" << q * 10 << " at " << x << ": our share below " << below << ", at or below " << at_or_below);
        CHECK(at_or_below >= p - tol);
        CHECK(below <= p + tol);
    }
}

struct V2vVector {
    double distance;
    bool los;
    double pr;
};

void check_v2v_vectors(ThreeGppScenario sc, const std::vector<V2vVector>& v) {
    for (const V2vVector& t : v) {
        ThreeGpp cfg;
        cfg.scenario = sc;
        cfg.shadowing = false;
        cfg.condition = t.los ? ConditionMode::AlwaysLos : ConditionMode::NeverLos;
        const ThreeGppModel m(cfg);
        RunContext ctx;
        const double pr = m.rx_dbm(ctx, 0.0, 0, 1, SimTime{}, {0, 0, 1.6}, {t.distance, 0, 1.6}, 5.0e9);
        INFO("d = " << t.distance << (t.los ? " LOS" : " NLOS") << ": " << pr << ", expected " << t.pr);
        CHECK(within(pr, t.pr, 5e-2));
    }
}
}  // namespace

// ---- three-gpp-propagation-loss-model-test-suite.cc -----------------------------------------------

TEST_CASE("ns-3 ThreeGppV2vUrbanPropagationLossModelTestCase: LOS/NLOSv and NLOS at 10, 100, 1000 m",
          "[wireless][propagation][ns3][3gpp][v2v]") {
    // :704-861: 5 GHz, both nodes at 1.6 m, shadowing off, tolerance 5e-2 dB.
    check_v2v_vectors(ThreeGppScenario::V2vUrban, {{10.0, true, -68.1913},
                                                   {100.0, true, -84.8913},
                                                   {1000.0, true, -101.5913},
                                                   {10.0, false, -80.0605},
                                                   {100.0, false, -110.0605},
                                                   {1000.0, false, -140.0605}});
}

TEST_CASE("ns-3 ThreeGppV2vHighwayPropagationLossModelTestCase: LOS/NLOSv and NLOS at 10, 100, 1000 m",
          "[wireless][propagation][ns3][3gpp][v2v]") {
    // :863-1008: the same set-up; the highway overrides the LOS loss only.
    check_v2v_vectors(ThreeGppScenario::V2vHighway, {{10.0, true, -66.3794},
                                                     {100.0, true, -86.3794},
                                                     {1000.0, true, -106.3794},
                                                     {10.0, false, -80.0605},
                                                     {100.0, false, -110.0605},
                                                     {1000.0, false, -140.0605}});
}

TEST_CASE("ns-3 ThreeGppV2vNlosvBlockageTestCase: the NLOSv blockage loss of a static link is kept",
          "[wireless][propagation][ns3][3gpp][v2v]") {
    // :1624-1694: NLOSv, 5.9 GHz, shadowing off, 50 links between (0, 0, 1.5) and (100, 0, 1.5);
    // each link's loss is the same on a second evaluation and in reverse (1e-9), and more than
    // half the links have distinct losses. ns-3 makes 50 node pairs; here they are pairs (0, i).
    for (const ThreeGppScenario sc : {ThreeGppScenario::V2vUrban, ThreeGppScenario::V2vHighway}) {
        ThreeGpp cfg;
        cfg.scenario = sc;
        cfg.shadowing = false;
        cfg.condition = ConditionMode::NeverLosVehicle;
        const ThreeGppModel m(cfg);
        RunContext ctx;
        std::set<double> losses;
        const std::uint32_t num_links = 50;
        for (std::uint64_t i = 1; i <= num_links; i++) {
            const Position a{0, 0, 1.5}, b{100, 0, 1.5};
            const double first = m.rx_dbm(ctx, 0, 0, i, SimTime{}, a, b, 5.9e9);
            const double second = m.rx_dbm(ctx, 0, 0, i, SimTime::from_ms(5), a, b, 5.9e9);
            const double reverse = m.rx_dbm(ctx, 0, i, 0, SimTime{}, b, a, 5.9e9);
            CHECK(within(second, first, 1e-9));
            CHECK(within(reverse, first, 1e-9));
            losses.insert(first);
        }
        // both antennas below the blocker: a N(9, 4.5) dB-like loss per link
        CHECK(losses.size() > num_links / 2);
    }
}

TEST_CASE("ns-3 ThreeGppV2vVehicularLossTestCase: V2V links have no car penetration loss",
          "[wireless][propagation][ns3][3gpp][v2v]") {
    // :2225-2291: LOS at 5.9 GHz and 50 m is exactly TR 37.885's LOS loss (1e-6) at 0, 60, 100 and
    // 140 km/h. This simulator imports no vehicular O2I loss for any scenario, so the speed is
    // passed through the position function only, and the check is that nothing else is added.
    const double frequency = 5.9e9, distance = 50, fc_ghz = frequency / 1e9;
    const std::vector<std::pair<ThreeGppScenario, double>> expected = {
        {ThreeGppScenario::V2vUrban, 38.77 + 16.7 * std::log10(distance) + 18.2 * std::log10(fc_ghz)},
        {ThreeGppScenario::V2vHighway, 32.4 + 20 * std::log10(distance) + 20 * std::log10(fc_ghz)},
    };
    for (const auto& [sc, loss] : expected) {
        ThreeGpp cfg;
        cfg.scenario = sc;
        cfg.shadowing = false;
        cfg.condition = ConditionMode::AlwaysLos;
        const ThreeGppModel m(cfg);
        for (const double speed_kmh : {0.0, 60.0, 100.0, 140.0}) {
            RunContext ctx;
            ctx.position = [speed_kmh, distance](std::uint64_t n, SimTime t) {
                const double x = speed_kmh / 3.6 * static_cast<double>(t.ps()) / 1e12;
                return Position{x + (n == 0 ? 0.0 : distance), 0, 1.6};
            };
            const SimTime t = SimTime::from_ms(250);
            CHECK(within(-m.rx_dbm(ctx, 0, 0, 1, t, ctx.position(0, t), ctx.position(1, t), frequency), loss, 1e-6));
        }
    }
}

// ---- probabilistic-v2v-channel-condition-model-test.cc ------------------------------------------

TEST_CASE("ns-3 V2vUrbanProbChCondModelTestCase: the LOS and NLOSv shares at each density",
          "[wireless][propagation][ns3][3gpp][v2v][condition]") {
    // :39-269: nodes at (0, 0, 1.6) and (d, 0, 1.6), d = 10 and 100 m; UpdatePeriod 9 ms, one
    // evaluation every 10 ms, 500 000 evaluations; tolerance 5e-3 on both shares.
    struct Cv {
        double d;
        VehicleDensity density;
        double plos, pnlosv;
    };
    std::vector<Cv> v;
    const double low[] = {0.8548, 0.0064, 0.0396, 5.2718, 3.4827};
    const double med[] = {0.8372, 0.0114, 0.0312, 5.0063, 2.4544};
    const double high[] = {0.8962, 0.017, 0.0242, 5.0115, 2.2092};
    const std::pair<VehicleDensity, const double*> dens[] = {
        {VehicleDensity::Low, low}, {VehicleDensity::Medium, med}, {VehicleDensity::High, high}};
    for (const auto& [density, k] : dens)
        for (const double d : {10.0, 100.0})
            v.push_back(Cv{d, density, std::min(1.0, std::max(0.0, k[0] * std::exp(-k[1] * d))),
                           std::min(1.0, std::max(0.0, 1 / (k[2] * d) *
                                                           std::exp(-(std::log(d) - k[3]) * (std::log(d) - k[3]) / k[4])))});
    const std::uint32_t number_of_reps = 500000;
    for (const Cv& t : v) {
        ThreeGpp cfg;
        cfg.scenario = ThreeGppScenario::V2vUrban;
        cfg.vehicle_density = t.density;
        cfg.condition_update_period = SimTime::from_ms(9);
        const ThreeGppModel m(cfg);
        RunContext ctx;
        std::uint64_t num_los = 0, num_nlosv = 0;
        for (std::uint32_t j = 0; j < number_of_reps; j++) {
            const LosCondition c = m.condition(ctx, 0, 1, SimTime::from_ms(10 * static_cast<std::int64_t>(j)),
                                               {0, 0, 1.6}, {t.d, 0, 1.6});
            if (c == LosCondition::Los) ++num_los;
            if (c == LosCondition::Nlosv) ++num_nlosv;
        }
        const double result_plos = static_cast<double>(num_los) / number_of_reps;
        const double result_pnlosv = static_cast<double>(num_nlosv) / number_of_reps;
        INFO("density " << static_cast<int>(t.density) << " d " << t.d << ": LOS " << result_plos << " (" << t.plos
                        << "), NLOSv " << result_pnlosv << " (" << t.pnlosv << ")");
        CHECK(within(result_plos, t.plos, 5e-3));
        CHECK(within(result_pnlosv, t.pnlosv, 5e-3));
    }
}

TEST_CASE("ns-3 V2vHighwayProbChCondModelTestCase: the LOS and NLOS shares at each density",
          "[wireless][propagation][ns3][3gpp][v2v][condition]") {
    // :271-503: the same set-up; the highway test checks the LOS and NLOS shares.
    struct K {
        VehicleDensity density;
        double a_los, b_los, c_los, a_nlos, b_nlos, c_nlos;
    };
    const K ks[] = {{VehicleDensity::Low, 1.5e-6, -0.0015, 1.0, -2.9e-7, 0.00059, 0.0017},
                    {VehicleDensity::Medium, 2.7e-6, -0.0025, 1.0, -3.7e-7, 0.00061, 0.015},
                    {VehicleDensity::High, 3.2e-6, -0.003, 1.0, -4.1e-7, 0.00067, 0.0}};
    const std::uint32_t number_of_reps = 500000;
    for (const K& k : ks)
        for (const double d : {10.0, 100.0}) {
            const double plos = std::min(1.0, std::max(0.0, k.a_los * d * d + k.b_los * d + k.c_los));
            const double pnlos = std::min(1.0, std::max(0.0, k.a_nlos * d * d + k.b_nlos * d + k.c_nlos));
            ThreeGpp cfg;
            cfg.scenario = ThreeGppScenario::V2vHighway;
            cfg.vehicle_density = k.density;
            cfg.condition_update_period = SimTime::from_ms(9);
            const ThreeGppModel m(cfg);
            RunContext ctx;
            std::uint64_t num_los = 0, num_nlos = 0;
            for (std::uint32_t j = 0; j < number_of_reps; j++) {
                const LosCondition c = m.condition(ctx, 0, 1, SimTime::from_ms(10 * static_cast<std::int64_t>(j)),
                                                   {0, 0, 1.6}, {d, 0, 1.6});
                if (c == LosCondition::Los) ++num_los;
                if (c == LosCondition::Nlos) ++num_nlos;
            }
            const double result_plos = static_cast<double>(num_los) / number_of_reps;
            const double result_pnlos = static_cast<double>(num_nlos) / number_of_reps;
            INFO("density " << static_cast<int>(k.density) << " d " << d << ": LOS " << result_plos << " (" << plos
                            << "), NLOS " << result_pnlos << " (" << pnlos << ")");
            CHECK(within(result_plos, plos, 5e-3));
            CHECK(within(result_pnlos, pnlos, 5e-3));
        }
}

// ---- ours -------------------------------------------------------------------------------------

TEST_CASE("V2V: the NLOSv loss is the LOS loss plus TR 37.885's blockage term, and the refusals",
          "[wireless][propagation][3gpp][v2v]") {
    // Ours. Both antennas above a 1.6 m blocker: no blockage at all, so NLOSv is exactly LOS.
    ThreeGpp cfg;
    cfg.scenario = ThreeGppScenario::V2vUrban;
    cfg.shadowing = false;
    cfg.condition = ConditionMode::NeverLosVehicle;
    const ThreeGppModel m(cfg);
    RunContext ctx;
    CHECK(-m.rx_dbm(ctx, 0, 0, 1, SimTime{}, {0, 0, 2.0}, {100, 0, 2.0}, 5.9e9) ==
          ns3::v2v_urban_loss_los(5.9e9, 100.0));
    // Every truck (3 m) blocks two 2 m antennas: case 2, a positive loss.
    ThreeGpp trucks = cfg;
    trucks.perc_type3_vehicles = 100.0;
    const ThreeGppModel mt(trucks);
    CHECK(-mt.rx_dbm(ctx, 0, 0, 1, SimTime{}, {0, 0, 2.0}, {100, 0, 2.0}, 5.9e9) >
          ns3::v2v_urban_loss_los(5.9e9, 100.0));
    // The log-normal of case 2 at 100 m: mean 9 dB, sd 4.5 dB over many links (4 standard errors).
    double sum = 0, sum2 = 0;
    const int n = 20000;
    for (int i = 1; i <= n; ++i) {
        const double extra = -mt.rx_dbm(ctx, 0, 0, static_cast<std::uint64_t>(i), SimTime{}, {0, 0, 1.5}, {100, 0, 1.5}, 5.9e9) -
                             ns3::v2v_urban_loss_los(5.9e9, 100.0);
        sum += extra;
        sum2 += extra * extra;
    }
    const double mean = sum / n, sd = std::sqrt(sum2 / n - mean * mean);
    CHECK(within(mean, 9.0, 4 * 4.5 / std::sqrt(n)));
    CHECK(within(sd, 4.5, 4 * 4.5 / std::sqrt(2.0 * n)));
    // ns-3 aborts on NLOSv in a loss model without an NLOSv form; it is refused here.
    propagation::Config bad;
    ThreeGpp uma;
    uma.scenario = ThreeGppScenario::UMa;
    uma.condition = ConditionMode::NeverLosVehicle;
    bad.loss = uma;
    CHECK_FALSE(propagation::validate(bad).has_value());
    ThreeGpp share = cfg;
    share.perc_type3_vehicles = 100.5;
    bad.loss = share;
    CHECK_FALSE(propagation::validate(bad).has_value());
    bad.loss = cfg;
    CHECK(propagation::validate(bad).has_value());
}

// ---- the deterministic models: ns-3's own vectors -------------------------------------------------

namespace {
using ns3::CitySize;
using ns3::EnvironmentType;
// The ns-3 tests place the BS at (0, 0, hb) and the UT at (dist, 0, hm) and call GetLoss.
struct Geo {
    Position a, b;
    double d;
};
Geo geo(double dist, double hb, double hm) {
    const Position a{0, 0, hb}, b{dist, 0, hm};
    return {a, b, netmodel::distance(a, b)};
}
}  // namespace

TEST_CASE("ns-3 ItuR1411LosPropagationLossModelTestCase: two vectors at 0.1 dB",
          "[wireless][propagation][ns3][itu]") {
    // itu-r-1411-los-test-suite.cc:120-140 (vectors), :86-108 (the check, tolerance 0.1).
    struct V {
        double f, dist, hb, hm, loss;
    };
    for (const V& v : {V{2.1140e9, 100, 30, 1, 81.005}, V{1999e6, 200, 30, 1, 87.060}}) {
        const Geo g = geo(v.dist, v.hb, v.hm);
        const double loss = ns3::itu_r1411_los_loss(v.f, g.a, g.b, g.d);
        INFO(v.f << " Hz, " << v.dist << " m: " << loss << ", expected " << v.loss);
        CHECK(within(loss, v.loss, 0.1));
    }
}

TEST_CASE("ns-3 ItuR1411NlosOverRooftopPropagationLossModelTestCase: five vectors at 0.1 dB",
          "[wireless][propagation][ns3][itu]") {
    // itu-r-1411-nlos-over-rooftop-test-suite.cc:146-219 (vectors), :108-134 (the check).
    struct V {
        double f, dist, hb, hm;
        EnvironmentType env;
        CitySize city;
        double orientation, rooftop, loss;
    };
    const V vs[] = {{2.1140e9, 900, 30, 1, EnvironmentType::Urban, CitySize::Large, 45.0, 20.0, 143.68},
                    {1.865e9, 500, 30, 1, EnvironmentType::Urban, CitySize::Large, 45.0, 20.0, 132.84},
                    {2.1140e9, 900, 30, 1, EnvironmentType::Urban, CitySize::Large, 80.0, 20.0, 141.59},
                    {2.1140e9, 500, 15, 1, EnvironmentType::Urban, CitySize::Large, 45.0, 40.0, 163.87},
                    {1.865e9, 100, 30, 1, EnvironmentType::Urban, CitySize::Large, 45.0, 20.0, 112.67}};
    for (const V& v : vs) {
        ns3::ItuR1411NlosParams p;
        p.environment = v.env;
        p.city_size = v.city;
        p.streets_orientation_deg = v.orientation;
        p.rooftop_height_m = v.rooftop;
        const Geo g = geo(v.dist, v.hb, v.hm);
        const double loss = ns3::itu_r1411_nlos_loss(p, v.f, g.a, g.b, g.d);
        INFO(v.f << " Hz, " << v.dist << " m, orientation " << v.orientation << ", rooftop " << v.rooftop << ": "
                 << loss << ", expected " << v.loss);
        CHECK(within(loss, v.loss, 0.1));
    }
}

TEST_CASE("ns-3 Kun2600MhzPropagationLossModelTestCase: 2000 m at 0.1 dB", "[wireless][propagation][ns3][kun]") {
    // kun-2600-mhz-test-suite.cc:114-121 (vector), :80-102 (the check).
    const Geo g = geo(2000, 30, 1);
    CHECK(within(ns3::kun_2600_loss(g.d), 121.83, 0.1));
}

TEST_CASE("ns-3 OkumuraHataPropagationLossModelTestCase: six vectors at 0.1 dB",
          "[wireless][propagation][ns3][okumura]") {
    // okumura-hata-test-suite.cc:137-201 (vectors), :104-128 (the check).
    struct V {
        double f;
        EnvironmentType env;
        CitySize city;
        double loss;
    };
    const V vs[] = {{869e6, EnvironmentType::Urban, CitySize::Large, 137.93},
                    {869e6, EnvironmentType::Urban, CitySize::Small, 137.88},
                    {869e6, EnvironmentType::SubUrban, CitySize::Large, 128.03},
                    {869e6, EnvironmentType::OpenAreas, CitySize::Large, 109.66},
                    {2.1140e9, EnvironmentType::Urban, CitySize::Large, 148.55},
                    {2.1140e9, EnvironmentType::Urban, CitySize::Small, 150.64}};
    for (const V& v : vs) {
        const Geo g = geo(2000, 30, 1);
        const double loss = ns3::okumura_hata_loss(v.env, v.city, v.f, g.a, g.b, g.d);
        INFO(v.f << " Hz, env " << static_cast<int>(v.env) << ", city " << static_cast<int>(v.city) << ": " << loss
                 << ", expected " << v.loss);
        CHECK(within(loss, v.loss, 0.1));
    }
}

TEST_CASE("ns-3 BuildingsPathlossTestCase #6, ITU-R P.1238: two nodes two floors apart in a residential building",
          "[wireless][propagation][ns3][itu]") {
    // buildings-pathloss-test.cc:135-140 (the vector, 88.3855 dB at 0.1), :225-260 (the building:
    // Box(-3000, -1, -4000, 4000, 0, 12), Residential, 3 floors), :304-312 (nodes 5 and 6:
    // (-5, 0, 1) and (-5, 30, 10)). ns-3 reaches P.1238 through HybridBuildingsPropagationLossModel,
    // which for two indoor nodes in one building returns it unchanged.
    ns3::Building b;
    b.type = ns3::BuildingType::Residential;
    b.floors = 3;
    b.bounds.z_min = 0;
    b.bounds.z_max = 12;
    const Position p5{-5, 0, 1}, p6{-5, 30, 10};
    CHECK(ns3::building_floor(b, 1) == 1);
    CHECK(ns3::building_floor(b, 10) == 3);
    CHECK(within(ns3::itu_r1238_loss(b, 2.1140e9, p5, p6, netmodel::distance(p5, p6)), 88.3855, 0.1));
}

TEST_CASE("ns-3 MatrixPropagationLossModelTestCase and RangePropagationLossModelTestCase",
          "[wireless][propagation][ns3]") {
    // propagation-loss-model-test-suite.cc:389-440: default 0, (0,1) 10 symmetric, (0,2) 30 and
    // (2,0) 100 one-way, with the lookup written out; the power-stage case below repeats it
    // through the stage.
    propagation::Matrix m;
    m.default_loss_db = 0;
    m.loss_db[{0, 1}] = 10;
    m.loss_db[{1, 0}] = 10;  // SetLoss(..., symmetric = true)
    m.loss_db[{0, 2}] = 30;
    m.loss_db[{2, 0}] = 100;
    auto rx = [&](std::uint64_t a, std::uint64_t b) {
        auto it = m.loss_db.find({a, b});
        return ns3::matrix_rx_dbm(0, it != m.loss_db.end() ? it->second : m.default_loss_db);
    };
    CHECK(rx(0, 1) == -10);
    CHECK(rx(1, 0) == -10);
    CHECK(rx(0, 2) == -30);
    CHECK(rx(2, 0) == -100);
    CHECK(rx(1, 2) == 0);
    CHECK(rx(2, 1) == 0);
    // :444-495: MaxRange 127.2, tx -80 dBm: -80 at 127.1 m, -1000 at 127.25 m (1e-6).
    CHECK(within(ns3::range_rx_dbm(127.2, -80.0, 127.1), -80.0, 1e-6));
    CHECK(within(ns3::range_rx_dbm(127.2, -80.0, 127.25), -1000.0, 1e-6));
}

// ---- the ns-3.46 oracle -------------------------------------------------------------------------

TEST_CASE("V2V agrees with ns-3.46: the losses, the NLOSv blockage, the condition shares and the shadowing",
          "[wireless][propagation][3gpp][v2v][oracle]") {
    const auto ref = read_oracle();
    const char* names[] = {"urban", "highway"};
    const ThreeGppScenario scs[] = {ThreeGppScenario::V2vUrban, ThreeGppScenario::V2vHighway};
    // The deterministic losses: the same arithmetic, so the same doubles up to libm.
    for (int s = 0; s < 2; ++s)
        for (const bool los : {true, false})
            for (const double d : {5.0, 20.0, 75.0, 250.0, 900.0}) {
                ThreeGpp cfg;
                cfg.scenario = scs[s];
                cfg.shadowing = false;
                cfg.condition = los ? ConditionMode::AlwaysLos : ConditionMode::NeverLos;
                const ThreeGppModel m(cfg);
                RunContext ctx;
                const double ours = -m.rx_dbm(ctx, 0, 0, 1, SimTime{}, {0, 0, 1.6}, {d, 0, 1.6}, 5.9e9);
                char key[64];
                std::snprintf(key, sizeof key, "v2v-loss|%s-%s-d%g|loss", names[s], los ? "los" : "nlos", d);
                const double theirs = at(ref, key);
                INFO(key << ": " << ours << " against " << theirs);
                CHECK(within(ours, theirs, 1e-12 * theirs));
            }
    // The blockage loss over 20 000 links, each its own node pair as in the probe.
    struct B {
        const char* name;
        ThreeGppScenario sc;
        double ha, hb, perc, d;
    };
    const B bs[] = {{"urban-case2", ThreeGppScenario::V2vUrban, 1.5, 1.5, 0, 100},
                    {"urban-case3", ThreeGppScenario::V2vUrban, 1.5, 2.0, 0, 100},
                    {"urban-trucks50", ThreeGppScenario::V2vUrban, 2.0, 2.0, 50, 300},
                    {"highway-case2-far", ThreeGppScenario::V2vHighway, 1.5, 1.5, 0, 600}};
    for (const B& b : bs) {
        ThreeGpp cfg;
        cfg.scenario = b.sc;
        cfg.shadowing = false;
        cfg.perc_type3_vehicles = b.perc;
        cfg.condition = ConditionMode::NeverLosVehicle;
        ThreeGpp los_cfg = cfg;
        los_cfg.condition = ConditionMode::AlwaysLos;
        const ThreeGppModel m(cfg), ml(los_cfg);
        RunContext ctx;
        ctx.seed = 11;
        std::vector<double> x;
        for (std::uint64_t i = 0; i < 20000; ++i) {
            const Position pa{0, 0, b.ha}, pb{b.d, 0, b.hb};
            x.push_back(-m.rx_dbm(ctx, 0, 2 * i, 2 * i + 1, SimTime{}, pa, pb, 5.9e9) +
                        ml.rx_dbm(ctx, 0, 2 * i, 2 * i + 1, SimTime{}, pa, pb, 5.9e9));
        }
        check_distribution(ref, std::string("v2v-nlosv|") + b.name + "|", moments(std::move(x)));
    }
    // The condition shares over 100 000 links, 4 binomial standard errors of the difference.
    const char* dens_names[] = {"Low", "Medium", "High"};
    const VehicleDensity dens[] = {VehicleDensity::Low, VehicleDensity::Medium, VehicleDensity::High};
    for (int s = 0; s < 2; ++s)
        for (int di = 0; di < 3; ++di)
            for (const double d : {10.0, 50.0, 100.0, 300.0}) {
                ThreeGpp cfg;
                cfg.scenario = scs[s];
                cfg.vehicle_density = dens[di];
                const ThreeGppModel m(cfg);
                RunContext ctx;
                ctx.seed = 13;
                const int links = 100000;
                double count[3] = {0, 0, 0};
                for (std::uint64_t i = 0; i < links; ++i)
                    count[static_cast<int>(m.condition(ctx, 2 * i, 2 * i + 1, SimTime{}, {0, 0, 1.6}, {d, 0, 1.6}))] += 1;
                char key[64];
                std::snprintf(key, sizeof key, "v2v-cond|%s-%s-d%g|", names[s], dens_names[di], d);
                const char* states[] = {"los", "nlos", "nlosv"};
                for (int c = 0; c < 3; ++c) {
                    const double p = at(ref, std::string(key) + states[c]) / at(ref, std::string(key) + "links");
                    const double ours = count[c] / links;
                    INFO(key << states[c] << ": " << ours << " against " << p);
                    CHECK(within(ours, p, 4 * std::sqrt(2 * std::max(p * (1 - p), 1.0 / links) / links)));
                }
            }
    // The shadowing per state: zero mean, sigma 3 and 4 dB.
    for (const bool los : {true, false}) {
        ThreeGpp cfg;
        cfg.scenario = ThreeGppScenario::V2vUrban;
        cfg.condition = los ? ConditionMode::AlwaysLos : ConditionMode::NeverLos;
        ThreeGpp flat = cfg;
        flat.shadowing = false;
        const ThreeGppModel m(cfg), mf(flat);
        RunContext ctx;
        ctx.seed = 17;
        std::vector<double> x;
        for (std::uint64_t i = 0; i < 20000; ++i)
            x.push_back(m.rx_dbm(ctx, 0, 2 * i, 2 * i + 1, SimTime{}, {0, 0, 1.6}, {100, 0, 1.6}, 5.9e9) -
                        mf.rx_dbm(ctx, 0, 2 * i, 2 * i + 1, SimTime{}, {0, 0, 1.6}, {100, 0, 1.6}, 5.9e9));
        check_distribution(ref, los ? "v2v-shadow|urban-los|" : "v2v-shadow|urban-nlos|", moments(std::move(x)));
    }
}

// ---- the deterministic models against ns-3.46 ------------------------------------------------------

namespace {
const double kProbeDists[] = {10, 50, 100, 300, 500, 900, 2000, 5000};
const char* env_name(ns3::EnvironmentType e) {
    return e == ns3::EnvironmentType::Urban ? "urban" : e == ns3::EnvironmentType::SubUrban ? "suburban" : "open";
}
const char* city_name(ns3::CitySize c) {
    return c == ns3::CitySize::Small ? "small" : c == ns3::CitySize::Medium ? "medium" : "large";
}
// The same arithmetic in the same order, so the same doubles up to libm: 1e-12 relative.
void check_same(double ours, double theirs, const std::string& key) {
    INFO(key << ": " << ours << " against ns-3.46's " << theirs);
    CHECK(within(ours, theirs, 1e-12 * std::max(1.0, std::abs(theirs))));
}

// What ns-3.46's ItuR1411NlosOverRooftopPropagationLossModel::GetLoss computes, given the import's
// value: the three terms @issueid{1164} corrected after 3.46, applied as differences. Valid only
// where both take the `Lrts + Lmsd > 0` branch, which the caller checks.
double itu1411_nlos_as_ns346(double ours, const ns3::ItuR1411NlosParams& p, double f, const Position& a,
                             const Position& b, double d) {
    const double phi = p.streets_orientation_deg;
    double delta = 0.0;  // ours minus ns-3.46's
    if (phi >= 55) delta += (4.0 - 0.114 * (phi - 55)) - (2.5 + 0.075 * (phi - 55));
    const double hb = std::max(a.altitude, b.altitude);
    const double dhb = hb - p.rooftop_height_m;
    const double lambda = 299792458.0 / f;
    const double ds = (lambda * d * d) / (dhb * dhb);
    if (ds < p.buildings_extend_m) {
        const double fmhz = f / 1e6;
        if (!(hb > p.rooftop_height_m))  // kd: 3.46 divided by the first node's altitude
            delta += (-15 * dhb / p.rooftop_height_m + 15 * dhb / a.altitude) * std::log10(d / 1000.0);
        if (!(fmhz > 2000)) {  // kf: 3.46 had 0.7 for large cities and 1.5 for the others
            const double large = (p.environment == ns3::EnvironmentType::Urban && p.city_size == ns3::CitySize::Large);
            delta += (large ? 0.8 : -0.8) * (fmhz / 925.0 - 1) * std::log10(fmhz);
        }
    }
    return ours - delta;
}
}  // namespace

TEST_CASE("the deterministic catalogue agrees with ns-3.46 term for term",
          "[wireless][propagation][oracle][itu][kun][okumura]") {
    const auto ref = read_oracle();
    char cfg[160];
    std::size_t compared = 0, through_1164 = 0;
    for (const double f : {150e6, 869e6, 1.865e9, 2.114e9, 2.6e9, 5.9e9})
        for (const auto& h : {std::pair{30.0, 1.0}, std::pair{10.0, 1.5}, std::pair{1.5, 25.0}}) {
            std::snprintf(cfg, sizeof cfg, "itu1411-los|f%g-ha%g-hb%g|", f, h.first, h.second);
            for (const double d : kProbeDists) {
                const Position a{0, 0, h.first}, b{d, 0, h.second};
                check_same(ns3::itu_r1411_los_loss(f, a, b, netmodel::distance(a, b)),
                           at(ref, cfg + std::string("d") + std::to_string(static_cast<int>(d))), cfg);
                ++compared;
            }
        }
    using ns3::CitySize;
    using ns3::EnvironmentType;
    for (const double f : {869e6, 1.865e9, 2.114e9})
        for (const auto& ec : {std::pair{EnvironmentType::Urban, CitySize::Large}, std::pair{EnvironmentType::Urban, CitySize::Small},
                               std::pair{EnvironmentType::SubUrban, CitySize::Medium},
                               std::pair{EnvironmentType::OpenAreas, CitySize::Large}})
            for (const double phi : {20.0, 45.0, 80.0})
                for (const double ha : {30.0, 20.5, 15.0}) {
                    ns3::ItuR1411NlosParams p;
                    p.environment = ec.first;
                    p.city_size = ec.second;
                    p.streets_orientation_deg = phi;
                    std::snprintf(cfg, sizeof cfg, "itu1411-nlos|f%g-%s-%s-phi%g-ha%g|", f, env_name(ec.first),
                                  city_name(ec.second), phi, ha);
                    for (const double d : kProbeDists) {
                        const Position a{0, 0, ha}, b{d, 0, 1.5};
                        const double dist = netmodel::distance(a, b);
                        const double ours = ns3::itu_r1411_nlos_loss(p, f, a, b, dist);
                        const double theirs = at(ref, cfg + std::string("d") + std::to_string(static_cast<int>(d)));
                        const double lbf = 32.4 + 20 * std::log10(dist / 1000) + 20 * std::log10(f / 1e6);
                        const double as346 = itu1411_nlos_as_ns346(ours, p, f, a, b, dist);
                        if (as346 != ours) {
                            // The 1164 terms are in play: both must be on the Lrts + Lmsd > 0 branch.
                            REQUIRE(std::abs(ours - lbf) > 1e-9);
                            REQUIRE(std::abs(theirs - lbf) > 1e-9);
                            ++through_1164;
                        }
                        INFO(cfg << "d" << d << ": ours " << ours << ", as ns-3.46 " << as346);
                        CHECK(within(as346, theirs, 1e-9 * theirs));
                        ++compared;
                    }
                }
    for (const double d : kProbeDists) {
        const Position a{0, 0, 30}, b{d, 0, 1};
        check_same(ns3::kun_2600_loss(netmodel::distance(a, b)),
                   at(ref, "kun|default|d" + std::to_string(static_cast<int>(d))), "kun");
        ++compared;
    }
    for (const double f : {150e6, 869e6, 1.4e9, 1.865e9, 2.114e9})
        for (const auto& ec : {std::pair{EnvironmentType::Urban, CitySize::Large}, std::pair{EnvironmentType::Urban, CitySize::Small},
                               std::pair{EnvironmentType::Urban, CitySize::Medium},
                               std::pair{EnvironmentType::SubUrban, CitySize::Large},
                               std::pair{EnvironmentType::OpenAreas, CitySize::Small}})
            for (const bool bs_first : {true, false}) {
                std::snprintf(cfg, sizeof cfg, "okumura|f%g-%s-%s-%s|", f, env_name(ec.first), city_name(ec.second),
                              bs_first ? "bsfirst" : "msfirst");
                for (const double d : kProbeDists) {
                    const Position a{0, 0, bs_first ? 30.0 : 1.5}, b{d, 0, bs_first ? 1.5 : 30.0};
                    check_same(ns3::okumura_hata_loss(ec.first, ec.second, f, a, b, netmodel::distance(a, b)),
                               at(ref, cfg + std::string("d") + std::to_string(static_cast<int>(d))), cfg);
                    ++compared;
                }
            }
    for (const double f : {900e6, 2.3e9, 3.5e9}) {
        ns3::Cost231Params p;
        p.frequency_hz = f;
        std::snprintf(cfg, sizeof cfg, "cost231|f%g|", f);
        for (const double d : {0.25, 0.5, 0.75, 10.0, 100.0, 1000.0, 5000.0}) {
            char k[32];
            std::snprintf(k, sizeof k, "d%g", d);
            check_same(ns3::cost231_get_loss(p, d), at(ref, cfg + std::string(k)), cfg);
            ++compared;
        }
    }
    for (const double d : {0.5, 1.0, 10.0, 199.0, 200.0, 350.0, 500.0, 2000.0}) {
        char k[48];
        std::snprintf(k, sizeof k, "threelog|default|d%g", d);
        check_same(-ns3::three_log_distance_rx_dbm({}, 0, d), at(ref, k), k);
        ++compared;
    }
    check_same(ns3::range_rx_dbm(ns3::kRangeDefaultM, 17, 249), at(ref, "range|default|d249"), "range 249");
    check_same(ns3::range_rx_dbm(ns3::kRangeDefaultM, 17, 250), at(ref, "range|default|d250"), "range 250");
    check_same(ns3::range_rx_dbm(ns3::kRangeDefaultM, 17, 251), at(ref, "range|default|d251"), "range 251");
    check_same(ns3::kFixedRssDefaultDbm, at(ref, "fixedrss|default|rx"), "fixed rss");
    check_same(ns3::matrix_rx_dbm(17, propagation::Matrix{}.default_loss_db), at(ref, "matrix|default|rx"), "matrix");
    compared += 5;
    // ITU-R P.1238: the floors come from Building::GetFloor on both sides.
    const char* tnames[] = {"residential", "office", "commercial"};
    const ns3::BuildingType types[] = {ns3::BuildingType::Residential, ns3::BuildingType::Office,
                                       ns3::BuildingType::Commercial};
    for (int t = 0; t < 3; ++t) {
        ns3::Building bd;
        bd.type = types[t];
        bd.floors = 10;
        bd.bounds.z_min = 0;
        bd.bounds.z_max = 30;
        for (const double f : {900e6, 2.4e9, 5.2e9})
            for (const double za : {1.0, 3.0, 30.0}) {
                std::snprintf(cfg, sizeof cfg, "itu1238|%s-f%g-za%g|", tnames[t], f, za);
                for (const double xb : {2.0, 10.0, 40.0})
                    for (const double zb : {0.0, 1.5, 4.5, 14.9, 29.0, 30.0}) {
                        const Position a{1, 10, za}, b{xb, 10, zb};
                        char k[32];
                        std::snprintf(k, sizeof k, "x%g-z%g", xb, zb);
                        check_same(ns3::itu_r1238_loss(bd, f, a, b, netmodel::distance(a, b)),
                                   at(ref, cfg + std::string(k)), cfg + std::string(k));
                        ++compared;
                    }
            }
    }
    CHECK(compared == 144 + 864 + 8 + 400 + 21 + 8 + 5 + 486);
    // A third of the NLOS grid is orientation 80 degrees, so the 1164 terms are exercised.
    CHECK(through_1164 >= 288);
    WARN("catalogue oracle: " << compared << " values compared, " << through_1164
                              << " of them through the ns-3.46-to-dev @issueid{1164} differences");
}

// ---- the models through the power stage -----------------------------------------------------------

namespace {
struct Link {
    TxChannelAttrs tx;
    RxChannelAttrs rx;
    TransmissionData td;
    Link(double distance, std::uint32_t tx_node = 0, std::uint32_t rx_node = 1, SimTime start = SimTime::from_ms(1),
         double ha = 30.0, double hb = 1.5) {
        tx.power_w = 0.005;
        tx.min_frequency_hz = 2.401e9;
        tx.bandwidth_hz = 22e6;
        rx.min_frequency_hz = 2.401e9;
        rx.bandwidth_hz = 22e6;
        td.kind = netmodel::LinkKind::Radio;
        td.tx = ChannelRef{tx_node, 10, 0};
        td.rx = ChannelRef{rx_node, 20, 0};
        td.tx_attrs = &tx;
        td.rx_attrs = &rx;
        td.tx_pos = Position{0, 0, ha};
        td.rx_pos = Position{distance, 0, hb};
        td.distance_m = netmodel::distance(td.tx_pos, td.rx_pos);
        td.start_tx = start;
    }
    Link(const Link& o) : tx(o.tx), rx(o.rx), td(o.td) {
        td.tx_attrs = &tx;
        td.rx_attrs = &rx;
    }
    Link& operator=(const Link&) = delete;
};

double rx_dbm_of(const netmodel::Stage& s, Link l) {
    s(l.td, StageContext{});
    return 10 * std::log10(l.td.rcvd_power_w * 1000.0);
}

netmodel::Stage stage_of(propagation::PathLoss loss) {
    propagation::Config c;
    c.loss = std::move(loss);
    REQUIRE(propagation::validate(c).has_value());
    return propagation::power_stage(c);
}
}  // namespace

TEST_CASE("the catalogue models in the power stage: tx power less the model's loss, at the channel's frequency",
          "[wireless][propagation][itu][kun][okumura]") {
    const double tx_dbm = 10 * std::log10(0.005 * 1000.0);
    const double centre = 2.401e9 + 22e6 / 2;
    for (const double d : {5.0, 120.0, 800.0, 3000.0}) {
        const Link l(d);
        const Position a = l.td.tx_pos, b = l.td.rx_pos;
        const double dist = l.td.distance_m;
        INFO("distance " << d);
        CHECK(within(rx_dbm_of(stage_of(propagation::ItuR1411Los{}), l), tx_dbm - ns3::itu_r1411_los_loss(centre, a, b, dist), 1e-9));
        propagation::ItuR1411Los own;
        own.frequency_from_channel = false;
        CHECK(within(rx_dbm_of(stage_of(own), l), tx_dbm - ns3::itu_r1411_los_loss(2160e6, a, b, dist), 1e-9));
        CHECK(within(rx_dbm_of(stage_of(propagation::ItuR1411NlosOverRooftop{}), l),
                     tx_dbm - ns3::itu_r1411_nlos_loss({}, centre, a, b, dist), 1e-9));
        CHECK(within(rx_dbm_of(stage_of(propagation::Kun2600{}), l), tx_dbm - ns3::kun_2600_loss(dist), 1e-9));
        CHECK(within(rx_dbm_of(stage_of(propagation::OkumuraHata{}), l),
                     tx_dbm - ns3::okumura_hata_loss(ns3::EnvironmentType::Urban, ns3::CitySize::Large, centre, a, b, dist),
                     1e-9));
        ns3::Cost231Params cp;
        cp.frequency_hz = centre;
        CHECK(within(rx_dbm_of(stage_of(propagation::Cost231{}), l), tx_dbm + ns3::cost231_get_loss(cp, dist), 1e-9));
        CHECK(within(rx_dbm_of(stage_of(propagation::ThreeLogDistance{}), l),
                     ns3::three_log_distance_rx_dbm({}, tx_dbm, dist), 1e-9));
        CHECK(within(rx_dbm_of(stage_of(propagation::FixedRss{}), l), -150.0, 1e-9));
        CHECK(within(rx_dbm_of(stage_of(propagation::Range{}), l), dist <= 250 ? tx_dbm : -1000.0, 1e-9));
        propagation::ItuR1238 indoor;
        indoor.building.floors = 12;
        indoor.building.bounds.z_max = 36;
        CHECK(within(rx_dbm_of(stage_of(indoor), l), tx_dbm - ns3::itu_r1238_loss(indoor.building, centre, a, b, dist), 1e-9));
    }
    // MatrixPropagationLossModelTestCase's matrix through the stage: the lookup is by the ORDERED
    // node pair (transmitter, receiver), the default for a pair it does not hold.
    propagation::Matrix m;
    m.default_loss_db = 0;
    m.loss_db[{0, 1}] = 10;
    m.loss_db[{1, 0}] = 10;
    m.loss_db[{0, 2}] = 30;
    m.loss_db[{2, 0}] = 100;
    const netmodel::Stage ms = stage_of(m);
    const std::pair<std::pair<std::uint32_t, std::uint32_t>, double> want[] = {
        {{0, 1}, -10}, {{1, 0}, -10}, {{0, 2}, -30}, {{2, 0}, -100}, {{1, 2}, 0}, {{2, 1}, 0}};
    for (const auto& [pair, loss] : want)
        CHECK(within(rx_dbm_of(ms, Link(50, pair.first, pair.second)), tx_dbm + loss, 1e-9));
}

TEST_CASE("RandomPropagationLossModel: ns-3.46's distribution, a draw per transmission keyed by link and time",
          "[wireless][propagation][oracle][determinism]") {
    const auto ref = read_oracle();
    const double tx_dbm = 10 * std::log10(0.005 * 1000.0);
    // The default variable is ns-3's ConstantRandomVariable 1.0.
    CHECK(within(rx_dbm_of(stage_of(propagation::RandomLoss{}), Link(10)), tx_dbm - 1.0, 1e-9));
    struct C {
        const char* key;
        propagation::RandomLoss r;
    };
    const C cs[] = {{"random|uniform-2-8|", {propagation::RandomLoss::Kind::Uniform, 2.0, 8.0}},
                    {"random|normal-5-var9|", {propagation::RandomLoss::Kind::Normal, 5.0, 9.0}}};
    for (const C& c : cs) {
        propagation::Config cfg;
        cfg.loss = c.r;
        RunContext ctx;
        ctx.seed = 23;
        const netmodel::Stage s = propagation::power_stage(cfg, [&ctx] { return &ctx; });
        // 200 000 transmissions of one link, as the probe draws them, 1 us apart.
        std::vector<double> x;
        for (int i = 0; i < 200000; ++i) x.push_back(tx_dbm - rx_dbm_of(s, Link(10, 0, 1, SimTime::from_us(1 + i))));
        check_distribution(ref, c.key, moments(std::move(x)));
        // Keyed: the same (seed, ordered link, time) gives the same bits whatever came before; the
        // reverse direction, another time and another seed give other draws.
        const double first = rx_dbm_of(s, Link(10, 0, 1, SimTime::from_us(77)));
        CHECK(rx_dbm_of(s, Link(10, 3, 4, SimTime::from_us(5))) != first);
        CHECK(rx_dbm_of(s, Link(10, 0, 1, SimTime::from_us(77))) == first);
        CHECK(rx_dbm_of(s, Link(10, 1, 0, SimTime::from_us(77))) != first);
        CHECK(rx_dbm_of(s, Link(10, 0, 1, SimTime::from_us(78))) != first);
        RunContext other;
        other.seed = 24;
        const netmodel::Stage s2 = propagation::power_stage(cfg, [&other] { return &other; });
        CHECK(rx_dbm_of(s2, Link(10, 0, 1, SimTime::from_us(77))) != first);
    }
}

TEST_CASE("the catalogue models: what ns-3 refuses is refused", "[wireless][propagation][itu]") {
    auto refused = [](propagation::PathLoss loss) {
        propagation::Config c;
        c.loss = std::move(loss);
        return !propagation::validate(c).has_value();
    };
    propagation::ThreeLogDistance t;
    t.params.distance1_m = 600;  // beyond distance2
    CHECK(refused(t));
    CHECK(refused(propagation::RandomLoss{propagation::RandomLoss::Kind::Uniform, 5.0, 4.0}));
    CHECK(refused(propagation::RandomLoss{propagation::RandomLoss::Kind::Normal, 5.0, -1.0}));
    propagation::ItuR1411NlosOverRooftop n;
    n.params.streets_orientation_deg = 95;
    CHECK(refused(n));
    n.params.streets_orientation_deg = 45;
    n.params.rooftop_height_m = 91;
    CHECK(refused(n));
    n.params.rooftop_height_m = 20;
    n.params.streets_width_m = 1001;
    CHECK(refused(n));
    propagation::ItuR1238 b;
    b.building.floors = 0;
    CHECK(refused(b));
    propagation::OkumuraHata o;
    o.frequency_from_channel = false;
    o.frequency_hz = 0;
    CHECK(refused(o));
    // and the defaults are accepted
    for (const propagation::PathLoss& ok :
         {propagation::PathLoss{propagation::ThreeLogDistance{}}, propagation::PathLoss{propagation::FixedRss{}},
          propagation::PathLoss{propagation::Range{}}, propagation::PathLoss{propagation::RandomLoss{}},
          propagation::PathLoss{propagation::Matrix{}}, propagation::PathLoss{propagation::ItuR1411Los{}},
          propagation::PathLoss{propagation::ItuR1411NlosOverRooftop{}}, propagation::PathLoss{propagation::ItuR1238{}},
          propagation::PathLoss{propagation::Kun2600{}}, propagation::PathLoss{propagation::OkumuraHata{}},
          propagation::PathLoss{propagation::Cost231{}}})
        CHECK_FALSE(refused(ok));
}

// ---- buildings: the condition models ----------------------------------------------------------------

namespace {
ns3::Building building(ns3::Box b, ns3::ExtWallsType w = ns3::ExtWallsType::ConcreteWithWindows) {
    ns3::Building x;
    x.bounds = b;
    x.ext_walls = w;
    return x;
}
// The probe's four buildings and 18 points (catalogue_probe.cc, MakeBuildings and kPoints).
std::vector<ns3::Building> probe_buildings() {
    return {building({0, 10, 0, 10, 0, 5}, ns3::ExtWallsType::Wood),
            building({30, 50, -10, 10, 0, 20}, ns3::ExtWallsType::ConcreteWithoutWindows),
            building({70, 80, 20, 40, 0, 30}, ns3::ExtWallsType::StoneBlocks),
            building({-40, -20, -40, -20, 0, 10}, ns3::ExtWallsType::ConcreteWithWindows)};
}
const Position kPoints[] = {{-5, 5, 1.5},   {20, 5, 1.5},   {0, 11, 1.5},   {4, 11, 1.5},   {5, 5, 1.5},
                            {4, 5, 1.5},    {40, 0, 10},    {40, 0, 25},    {60, 0, 1.5},   {75, 30, 1.5},
                            {75, 30, 29},   {-30, -30, 5},  {-30, -30, 12}, {100, 100, 2},  {-60, 0, 1.5},
                            {10, 10, 5},    {25, -15, 1.5}, {90, 35, 40}};
}  // namespace

TEST_CASE("ns-3 BuildingsChannelConditionModelTestCase: four vectors around one building",
          "[wireless][propagation][3gpp][buildings]") {
    // buildings-channel-condition-model-test.cc:56-121: Box(0, 10, 0, 10, 0, 5), Wood.
    const std::vector<ns3::Building> bs = {building({0, 10, 0, 10, 0, 5}, ns3::ExtWallsType::Wood)};
    struct V {
        Position a, b;
        LosCondition los;
    };
    const V vs[] = {{{0, 5, 1.5}, {20, 5, 1.5}, LosCondition::Nlos},
                    {{0, 11, 1.5}, {20, 11, 1.5}, LosCondition::Los},
                    {{5, 5, 1.5}, {20, 5, 1.5}, LosCondition::Nlos},
                    {{4, 5, 1.5}, {5, 5, 1.5}, LosCondition::Los}};
    ThreeGpp cfg;
    cfg.condition = ConditionMode::Buildings;
    cfg.buildings = bs;
    REQUIRE(propagation::validate(propagation::Config{cfg, {}, {}}).has_value());
    const ThreeGppModel m(cfg);
    for (const V& v : vs) {
        INFO("(" << v.a.x << ", " << v.a.y << ") to (" << v.b.x << ", " << v.b.y << ")");
        CHECK(ns3::buildings_condition(bs, v.a, v.b).los == v.los);
        RunContext ctx;
        CHECK(m.condition(ctx, 0, 1, SimTime::from_ms(5), v.a, v.b) == v.los);
    }
}

TEST_CASE("ns-3 ThreeGppV2vBuildingsChCondModelTestCase: blocked, clear and far links, urban and highway",
          "[wireless][propagation][3gpp][v2v][buildings]") {
    // three-gpp-v2v-channel-condition-model-test.cc:88-176: Box(0, 10, 0, 10, 0, 5). The far
    // vector is NLOSv by a draw: its LOS probability is 1.2e-5 (urban) and 0.015 (highway), so
    // ns-3's one draw (seed 1, run 1) and ours (seed 1, link 0-1) agree on it.
    for (const ThreeGppScenario sc : {ThreeGppScenario::V2vUrban, ThreeGppScenario::V2vHighway}) {
        ThreeGpp cfg;
        cfg.scenario = sc;
        cfg.condition = ConditionMode::Buildings;
        cfg.buildings = {building({0, 10, 0, 10, 0, 5})};
        const ThreeGppModel m(cfg);
        RunContext ctx;
        INFO((sc == ThreeGppScenario::V2vUrban ? "urban" : "highway"));
        CHECK(m.condition(ctx, 0, 1, SimTime{}, {-5, 5, 1.5}, {20, 5, 1.5}) == LosCondition::Nlos);
        CHECK(m.condition(ctx, 0, 1, SimTime{}, {0, 11, 1.5}, {4, 11, 1.5}) == LosCondition::Los);
        CHECK(m.condition(ctx, 0, 1, SimTime{}, {0, 11, 1.5}, {1000, 11, 1.5}) == LosCondition::Nlosv);
    }
}

TEST_CASE("ns-3 ThreeGppV2v{Urban,Highway}LosNlosvChCondModelTestCase: the LOS share with no buildings",
          "[wireless][propagation][3gpp][v2v][buildings]") {
    // three-gpp-v2v-channel-condition-model-test.cc:255-340 and :420-505: 500 000 evaluations,
    // each a new channel condition, LOS share within 2e-3 of TR 37.885's buildings-model pLOS.
    for (const ThreeGppScenario sc : {ThreeGppScenario::V2vUrban, ThreeGppScenario::V2vHighway})
        for (const double d : {10.0, 100.0, 1000.0}) {
            const bool urban = sc == ThreeGppScenario::V2vUrban;
            const double p = urban ? std::min(1.0, 1.05 * std::exp(-0.0114 * d))
                                   : d <= 475 ? std::min(1.0, 0.0000021013 * d * d - 0.002 * d + 1.0193)
                                              : std::max(0.0, 0.54 - 0.001 * (d - 475));
            ThreeGpp cfg;
            cfg.scenario = sc;
            cfg.condition = ConditionMode::Buildings;
            const ThreeGppModel m(cfg);
            RunContext ctx;
            const int reps = 500000;
            int los = 0, nlos = 0;
            for (std::uint64_t i = 0; i < reps; ++i) {
                const LosCondition c = m.condition(ctx, 2 * i, 2 * i + 1, SimTime{}, {0, 0, 1.6}, {d, 0, 1.6});
                los += c == LosCondition::Los;
                nlos += c == LosCondition::Nlos;
            }
            INFO((urban ? "urban " : "highway ") << d << " m: LOS share " << los / double(reps) << " against " << p);
            CHECK(within(los / double(reps), p, 2e-3));
            CHECK(nlos == 0);  // with nothing in the way, only LOS and NLOSv
        }
}

TEST_CASE("the buildings conditions agree with ns-3.46: every point pair, the V2V shares and the penetration loss",
          "[wireless][propagation][3gpp][buildings][oracle]") {
    const auto ref = read_oracle();
    const std::vector<ns3::Building> bs = probe_buildings();
    constexpr int n = sizeof(kPoints) / sizeof(kPoints[0]);
    int o2i = 0, i2i = 0, blocked = 0;
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) {
            const ns3::BuildingsCondition c = ns3::buildings_condition(bs, kPoints[i], kPoints[j]);
            const int code = 100 * static_cast<int>(c.los) + 10 * static_cast<int>(c.o2i) +
                             (c.low_loss ? (*c.low_loss ? 0 : 1) : 2);
            const std::string k = "bcond|p" + std::to_string(i) + "|p" + std::to_string(j);
            INFO(k << ": " << code);
            CHECK(code == static_cast<int>(at(ref, k)));
            o2i += c.o2i == ns3::O2iCondition::O2I;
            i2i += c.o2i == ns3::O2iCondition::I2I;
            blocked += c.o2i == ns3::O2iCondition::O2O && c.los == LosCondition::Nlos;
            // reciprocal
            const ns3::BuildingsCondition r = ns3::buildings_condition(bs, kPoints[j], kPoints[i]);
            CHECK((r.los == c.los && r.o2i == c.o2i && r.low_loss == c.low_loss));
        }
    // The grid reaches every branch.
    CHECK(o2i > 0);
    CHECK(i2i > 0);
    CHECK(blocked > 0);
    // V2V with buildings: 100 000 links per pair.
    const std::pair<int, int> pairs[] = {{0, 1}, {2, 3}, {2, 13}, {14, 8}, {13, 17}, {8, 13}};
    for (const ThreeGppScenario sc : {ThreeGppScenario::V2vUrban, ThreeGppScenario::V2vHighway})
        for (const auto& [i, j] : pairs) {
            ThreeGpp cfg;
            cfg.scenario = sc;
            cfg.condition = ConditionMode::Buildings;
            cfg.buildings = bs;
            const ThreeGppModel m(cfg);
            RunContext ctx;
            ctx.seed = 29;
            const int links = 100000;
            double count[3] = {0, 0, 0};
            for (std::uint64_t k = 0; k < links; ++k)
                count[static_cast<int>(m.condition(ctx, 2 * k, 2 * k + 1, SimTime{}, kPoints[i], kPoints[j]))] += 1;
            char key[64];
            std::snprintf(key, sizeof key, "v2vb-cond|%s-p%d-p%d|", sc == ThreeGppScenario::V2vUrban ? "urban" : "highway",
                          i, j);
            const char* states[] = {"los", "nlos", "nlosv"};
            for (int c = 0; c < 3; ++c) {
                const double p = at(ref, std::string(key) + states[c]) / at(ref, std::string(key) + "links");
                INFO(key << states[c] << ": " << count[c] / links << " against " << p);
                CHECK(within(count[c] / links, p, 4 * std::sqrt(2 * std::max(p * (1 - p), 1.0 / links) / links)));
            }
        }
    // The UMa penetration loss at 28 GHz under the buildings' condition, as the probe takes it.
    struct L {
        const char* name;
        int a, b;
        double sigma;  // the deviation's (low 4.4, high 6.5; 0 when nothing is paid)
    };
    const L ls[] = {{"o2i-wood", 13, 4, 4.4},
                    {"o2i-cwow", 13, 6, 6.5},
                    {"i2i-stone-cww", 10, 11, 6.5},
                    {"i2i-same", 4, 5, 0},
                    {"o2o-blocked", 0, 1, 0}};
    for (const L& l : ls) {
        ThreeGpp cfg;
        cfg.scenario = ThreeGppScenario::UMa;
        cfg.frequency_hz = 28e9;
        cfg.shadowing = false;
        cfg.condition = ConditionMode::Buildings;
        cfg.buildings = bs;
        ThreeGpp base = cfg;
        base.condition = std::string(l.name) == "i2i-same" ? ConditionMode::AlwaysLos : ConditionMode::NeverLos;
        const ThreeGppModel m(cfg), mb(base);
        RunContext ctx;
        ctx.seed = 31;
        std::vector<double> x;
        for (std::uint64_t k = 0; k < 20000; ++k)
            x.push_back(mb.rx_dbm(ctx, 0, 2 * k, 2 * k + 1, SimTime{}, kPoints[l.a], kPoints[l.b], 28e9) -
                        m.rx_dbm(ctx, 0, 2 * k, 2 * k + 1, SimTime{}, kPoints[l.a], kPoints[l.b], 28e9));
        const Moments mo = moments(x);
        const std::string k = std::string("bloss|") + l.name + "|";
        INFO(l.name << ": mean " << mo.mean << " against " << at(ref, k + "mean") << ", var " << mo.var << " against "
                    << at(ref, k + "var"));
        if (l.sigma == 0) {
            CHECK(mo.mean == 0.0);
            CHECK(at(ref, k + "mean") == 0.0);
            continue;
        }
        const double nn = at(ref, k + "n");
        CHECK(within(mo.mean, at(ref, k + "mean"), 4 * std::sqrt(mo.var / mo.n + at(ref, k + "var") / nn)));
        // ns-3.46's deviation had variance sigma where TR 38.901's has sigma^2 (section 12.11).
        const double shift = l.sigma * l.sigma - l.sigma;
        const double se = std::sqrt((mo.m4 - mo.var * mo.var) / mo.n + (at(ref, k + "m4") - std::pow(at(ref, k + "var"), 2)) / nn);
        CHECK(within(mo.var - shift, at(ref, k + "var"), 4 * se));
    }
}

TEST_CASE("the buildings condition: O2I shadowing only for O2I, I2I NLOS pays the penetration loss, and the refusals",
          "[wireless][propagation][3gpp][buildings]") {
    const std::vector<ns3::Building> bs = probe_buildings();
    ThreeGpp cfg;
    cfg.scenario = ThreeGppScenario::UMa;
    cfg.frequency_hz = 28e9;
    cfg.condition = ConditionMode::Buildings;
    cfg.buildings = bs;
    const ThreeGppModel m(cfg);
    RunContext ctx;
    // p10 (stone building) to p11 (concrete-with-windows building): I2I, NLOS, high loss
    const propagation::LinkCondition c = m.link_condition(ctx, 0, 1, SimTime{}, kPoints[10], kPoints[11], 28e9);
    CHECK(c.i2i);
    CHECK_FALSE(c.o2i);
    CHECK(c.los == LosCondition::Nlos);
    CHECK_FALSE(c.low_loss);
    CHECK(m.o2i_loss_db(ctx, 0, 1, SimTime{}, kPoints[10], kPoints[11], 28e9, c) > 0.0);
    // its shadowing is the O2O NLOS sigma, not the O2I one (ns-3's isO2i is O2I only)
    CHECK(m.shadowing_std(LosCondition::Nlos, 28e9, kPoints[10], kPoints[11]) !=
          m.o2i_shadowing_std(LosCondition::Nlos, 28e9, kPoints[10], kPoints[11]));
    // the same building: I2I LOS, no penetration
    const propagation::LinkCondition same = m.link_condition(ctx, 0, 1, SimTime{}, kPoints[4], kPoints[5], 28e9);
    CHECK(same.i2i);
    CHECK(same.los == LosCondition::Los);
    CHECK(m.o2i_loss_db(ctx, 0, 1, SimTime{}, kPoints[4], kPoints[5], 28e9, same) == 0.0);
    // the condition follows the nodes at the query's time, with no update period
    RunContext moving;
    moving.position = [](std::uint64_t node, SimTime t) {
        return node == 0 ? Position{-5, 12, 1.5} : Position{20, 5 + 10 * t.seconds(), 1.5};
    };
    CHECK(m.condition(moving, 0, 1, SimTime{}, {}, {}) == LosCondition::Nlos);  // (-5, 12) to (20, 5) crosses building 0
    CHECK(m.condition(moving, 0, 1, SimTime::from_seconds(1.0), {}, {}) == LosCondition::Los);  // to (20, 15): above it
    auto refused = [](ThreeGpp t) { return !propagation::validate(propagation::Config{t, {}, {}}).has_value(); };
    ThreeGpp bad = cfg;
    bad.o2i_threshold = 0.5;
    CHECK(refused(bad));
    bad = cfg;
    bad.o2i_from_antenna_height = true;
    CHECK(refused(bad));
    bad = cfg;
    bad.buildings.push_back(building({5, 1, 0, 1, 0, 1}));
    CHECK(refused(bad));
    CHECK_FALSE(refused(cfg));
}
