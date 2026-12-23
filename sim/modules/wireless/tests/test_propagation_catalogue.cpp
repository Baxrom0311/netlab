// PROVENANCE: ports of ns-3's own tests for the models of ns-3's propagation catalogue imported on
// the branch sim/ns3-propagation-catalogue (2026-12-24), from https://gitlab.com/nsnam/ns-3-dev
// commit 8e24dcabcfe202dd00184eb362b56cfc3064fcd9 (GPL-2.0-only):
//   src/propagation/test/three-gpp-propagation-loss-model-test-suite.cc
//   src/propagation/test/probabilistic-v2v-channel-condition-model-test.cc
//     Copyright (c) 2019, 2020 SIGNET Lab, Department of Information Engineering, University of Padova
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

#include "netlab/wireless/ns3_propagation.hpp"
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
