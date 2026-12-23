// Jakes fading and the O2I building penetration loss imported from ns-3 (ns3_propagation.hpp,
// propagation.hpp; sim/docs/wireless.md section 12.11). Our own tests except where a case says
// "ns-3 ...":
// PROVENANCE: those cases port ns-3's own tests from https://gitlab.com/nsnam/ns-3-dev commit
// 8e24dcabcfe202dd00184eb362b56cfc3064fcd9 (GPL-2.0-only),
//   src/propagation/test/three-gpp-propagation-loss-model-test-suite.cc  SIGNET Lab, University of Padova
// naming the ns-3 test case and lines. Their vectors and tolerances are ns-3's, unchanged; what
// changed: RngSeedManager and the ns-3 streams are replaced by the keyed streams of propagation.hpp,
// ns-3's FixedConditionModel by a LinkCondition handed to ThreeGppModel::o2i_loss_db, and
// InterUeSpatialConsistency (not imported) by the per-link draws.
// The "[oracle]" cases compare with ns-3.46's numbers in
// sim/validation/reference/wireless-fading-o2i/ns3.ref.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <tuple>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "netlab/netmodel/pipeline.hpp"
#include "netlab/wireless/ns3_propagation.hpp"
#include "netlab/wireless/pipeline.hpp"
#include "netlab/wireless/propagation.hpp"

using namespace netlab;
using namespace netlab::wireless;
using netmodel::Position;
namespace prop = netlab::wireless::propagation;
using prop::LinkCondition;
using prop::LosCondition;
using prop::RunContext;
using prop::ThreeGpp;
using prop::ThreeGppModel;
using prop::ThreeGppScenario;

namespace {

std::uint64_t bits_of(double v) {
    std::uint64_t b = 0;
    std::memcpy(&b, &v, sizeof b);
    return b;
}

bool within(double a, double b, double tol) { return std::abs(a - b) <= tol; }

std::map<std::string, double> read_oracle() {
    std::map<std::string, double> out;
    std::ifstream in(NETLAB_WIRELESS_NS3_FADING_O2I_ORACLE);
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

// The share of `m`'s samples at or below x.
double cdf(const Moments& m, double x) {
    return static_cast<double>(std::upper_bound(m.sorted.begin(), m.sorted.end(), x) - m.sorted.begin()) / m.n;
}

// One radio record as the medium builds it, for the power stage called on its own.
struct Link {
    TxChannelAttrs tx;
    RxChannelAttrs rx;
    TransmissionData td;
    Link(double distance, std::uint32_t tx_node, std::uint32_t rx_node, SimTime start) {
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
        td.tx_pos = Position{0, 0, 1.5};
        td.rx_pos = Position{distance, 0, 1.5};
        td.distance_m = netmodel::distance(td.tx_pos, td.rx_pos);
        td.start_tx = start;
    }
};

double power_of(const netmodel::Stage& s, Link& l) {
    s(l.td, StageContext{});
    return l.td.rcvd_power_w;
}

// The Jakes oscillators of the unordered link (a, b), drawn as the power stage draws them.
std::vector<ns3::JakesOscillator> stage_oscillators(std::uint64_t seed, std::uint64_t a, std::uint64_t b,
                                                    const prop::Jakes& j) {
    constexpr double kPi = 3.14159265358979323846;
    rng::Rng r = prop::keyed_stream(seed, prop::Salt::Jakes, std::min(a, b), std::max(a, b), 0);
    auto u = [&r] { return -1.0 * kPi + r.uniform01() * (kPi - -1.0 * kPi); };
    const double phi = u();
    const double theta = u();
    std::vector<double> psi(j.oscillators);
    for (double& x : psi) x = u();
    return ns3::jakes_oscillators(j.doppler_hz, phi, theta, psi);
}

}  // namespace

// ---- Jakes ---------------------------------------------------------------------------------------------

TEST_CASE("Jakes: from ns-3.46's own draws the port reproduces ns-3.46's gain at every instant",
          "[wireless][propagation][jakes][oracle]") {
    // Four configurations of NumberOfOscillators / DopplerFrequencyHz, 40 instants each, among them
    // 30 at 0.37 ms steps and ten seconds out. The draws are the ones ns-3 consumed; the times are
    // the ones ns-3 evaluated at (Simulator::Now().GetSeconds()).
    const auto ref = read_oracle();
    int exact = 0, total = 0;
    double worst = 0;
    for (const unsigned m : {20u, 8u, 4u, 64u}) {
        const std::string k = "jakes|m=" + std::to_string(m) + "|";
        std::vector<double> psi(m);
        for (unsigned i = 0; i < m; ++i) psi[i] = at(ref, k + "psi" + std::to_string(i));
        const auto osc = ns3::jakes_oscillators(at(ref, k + "fd"), at(ref, k + "phi"), at(ref, k + "theta"), psi);
        REQUIRE(osc.size() == m);
        for (int i = 0; i < 40; ++i) {
            const double t = at(ref, k + "t" + std::to_string(i));
            const double want = at(ref, k + "g" + std::to_string(i));
            const double got = ns3::jakes_gain_db(osc, t);
            ++total;
            exact += bits_of(got) == bits_of(want);
            worst = std::max(worst, std::abs(got - want));
            INFO("m " << m << " t " << t << ": " << got << " against ns-3.46's " << want);
            CHECK(within(got, want, 1e-9));
        }
        // ns-3 keeps one process per path whichever end asks.
        CHECK(at(ref, k + "sym_fwd") == at(ref, k + "sym_rev"));
    }
    WARN("Jakes against ns-3.46: " << exact << " of " << total << " gains bit-identical, worst difference " << worst
                                   << " dB");
    // The values are printed with 17 significant digits, which round-trip a double exactly.
    CHECK(exact == total);
}

TEST_CASE("Jakes in the power stage: one process per unordered node pair, read at the transmission's start",
          "[wireless][propagation][jakes]") {
    prop::Config c;
    c.loss = prop::Friis{};
    c.jakes = prop::Jakes{};
    REQUIRE(!c.is_reference());
    REQUIRE(prop::validate(c).has_value());
    const netmodel::Stage with = prop::power_stage(c);
    prop::Config plain;
    plain.loss = prop::Friis{};
    const netmodel::Stage without = prop::power_stage(plain);
    for (const std::int64_t us : {0, 370, 1000, 123457, 1000000}) {
        const SimTime t = SimTime::from_us(us);
        Link ab(50, 3, 7, t), ba(50, 7, 3, t), plain_ab(50, 3, 7, t);
        const double p = power_of(with, ab);
        // The reverse direction is the same path (ns-3's PropagationCache key is symmetric).
        CHECK(bits_of(p) == bits_of(power_of(with, ba)));
        // The gain is the process at start_tx, on top of the loss model's power in dBm.
        const auto osc = stage_oscillators(1, 3, 7, *c.jakes);
        const double base = power_of(without, plain_ab);
        const double want = std::pow(10.0, ((10.0 * std::log10(base) + 30.0) +
                                            ns3::jakes_gain_db(osc, static_cast<double>(t.ps()) / 1e12) - 30.0) /
                                               10.0);
        CHECK(bits_of(p) == bits_of(want));
    }
    // The process is keyed by node, not by channel: another channel of the same nodes reads it.
    Link a(50, 3, 7, SimTime::from_ms(2)), b(50, 3, 7, SimTime::from_ms(2));
    b.td.tx.channel = 1;
    b.td.rx.module = 99;
    CHECK(bits_of(power_of(with, a)) == bits_of(power_of(with, b)));
    // A different pair has a different process.
    Link other(50, 3, 8, SimTime::from_ms(2));
    CHECK(power_of(with, other) != power_of(with, a));
}

TEST_CASE("Jakes: the gain over 20 000 links agrees with ns-3.46's in distribution",
          "[wireless][propagation][jakes][oracle]") {
    // ns-3.46: 20 oscillators at 80 Hz, 20 000 links read once at t = 1 s. Ours: the same over the
    // keyed streams of 20 000 pairs. The mean and variance must agree within 4 standard errors of
    // the difference of the two estimates; at nine quantiles the share of our gains below ns-3's
    // quantile must be within 4 standard errors, sqrt(2 q (1 - q) / n), of q.
    const auto ref = read_oracle();
    const prop::Jakes j{};
    std::vector<double> g;
    for (std::uint64_t i = 1; i <= 20000; ++i)
        g.push_back(std::pow(10.0, ns3::jakes_gain_db(stage_oscillators(1, 0, i, j), 1.0) / 10));
    const Moments m = moments(g);
    const double n = at(ref, "jakes-links|n");
    REQUIRE(n == m.n);
    const double se_mean = std::sqrt(m.var / n + at(ref, "jakes-links|var") / n);
    const double se_var = std::sqrt((m.m4 - m.var * m.var) / n +
                                    (at(ref, "jakes-links|m4") - std::pow(at(ref, "jakes-links|var"), 2)) / n);
    INFO("mean " << m.mean << " against " << at(ref, "jakes-links|mean") << ", var " << m.var << " against "
                 << at(ref, "jakes-links|var"));
    CHECK(within(m.mean, at(ref, "jakes-links|mean"), 4 * se_mean));
    CHECK(within(m.var, at(ref, "jakes-links|var"), 4 * se_var));
    for (const double q : {0.01, 0.05, 0.1, 0.25, 0.5, 0.75, 0.9, 0.95, 0.99}) {
        char key[32];
        std::snprintf(key, sizeof key, "jakes-links|q%.2f", q);
        const double share = cdf(m, at(ref, key));
        INFO("q " << q << ": " << share << " of ours at or below ns-3.46's quantile");
        CHECK(within(share, q, 4 * std::sqrt(2 * q * (1 - q) / n)));
    }
}

TEST_CASE("Jakes: a configuration ns-3 refuses is refused", "[wireless][propagation][jakes]") {
    for (const prop::Jakes bad : {prop::Jakes{3, 80}, prop::Jakes{1001, 80}, prop::Jakes{20, 0}, prop::Jakes{20, -1},
                                  prop::Jakes{20, 1e4 + 1}, prop::Jakes{20, std::nan("")}}) {
        prop::Config c;
        c.jakes = bad;
        CHECK(!prop::validate(c).has_value());
    }
    for (const prop::Jakes good : {prop::Jakes{4, 1e-3}, prop::Jakes{1000, 1e4}}) {
        prop::Config c;
        c.jakes = good;
        CHECK(prop::validate(c).has_value());
    }
}

// ---- O2I -----------------------------------------------------------------------------------------------

namespace {

// The penetration loss of `links` links from node 0 at `bs` to nodes 1..links at `ut`, as the
// probe takes it: the received power with BuildingPenetrationLossesEnabled false minus with it true.
struct O2iRun {
    std::vector<double> loss;
    double o2i_fraction = 0;
};

O2iRun o2i_run(ThreeGpp cfg, int links, Position bs, Position ut) {
    cfg.shadowing = false;
    ThreeGpp off = cfg;
    off.building_penetration_losses = false;
    const ThreeGppModel on_m(cfg), off_m(off);
    RunContext ctx;
    O2iRun r;
    int o2i = 0;
    for (int i = 1; i <= links; ++i) {
        const auto n = static_cast<std::uint64_t>(i);
        const double on = on_m.rx_dbm(ctx, 0, 0, n, SimTime{}, bs, ut, cfg.frequency_hz);
        const double again = on_m.rx_dbm(ctx, 0, n, 0, SimTime{}, ut, bs, cfg.frequency_hz);
        REQUIRE(bits_of(on) == bits_of(again));  // reciprocal, and the same value when asked again
        r.loss.push_back(off_m.rx_dbm(ctx, 0, 0, n, SimTime{}, bs, ut, cfg.frequency_hz) - on);
        o2i += on_m.link_condition(ctx, 0, n, SimTime{}, bs, ut, cfg.frequency_hz).o2i ? 1 : 0;
    }
    r.o2i_fraction = o2i / static_cast<double>(links);
    return r;
}

struct O2iCase {
    const char* name;
    ThreeGppScenario sc;
    double f, o2i_threshold, low_threshold;
    Position bs, ut;
    // The standard deviation of the loss's normal deviation in this configuration (0 for a mixture),
    // and the one ns-3.46 drew with, which passed it as a variance (ns-3 !2593, fixed in ns-3.47).
    double sigma, sigma_346;
};

const std::vector<O2iCase>& o2i_cases() {
    static const std::vector<O2iCase> v = {
        {"uma-28-low", ThreeGppScenario::UMa, 28e9, 1, 1, {0, 0, 25}, {10, 0, 1.5}, 4.4, std::sqrt(4.4)},
        {"uma-28-high", ThreeGppScenario::UMa, 28e9, 1, 0, {0, 0, 25}, {10, 0, 1.5}, 6.5, std::sqrt(6.5)},
        {"umi-28-low", ThreeGppScenario::UMiStreetCanyon, 28e9, 1, 1, {0, 0, 10}, {10, 0, 1.5}, 4.4, std::sqrt(4.4)},
        {"umi-28-high", ThreeGppScenario::UMiStreetCanyon, 28e9, 1, 0, {0, 0, 10}, {10, 0, 1.5}, 6.5, std::sqrt(6.5)},
        // RMa is always low loss, whatever the building type says.
        {"rma-28-high", ThreeGppScenario::RMa, 28e9, 1, 0, {0, 0, 35}, {5, 0, 1.5}, 4.4, std::sqrt(4.4)},
        {"inh-28-low", ThreeGppScenario::InHOfficeOpen, 28e9, 1, 1, {0, 0, 3}, {3, 0, 1.5}, 4.4, std::sqrt(4.4)},
        {"uma-28-mixed", ThreeGppScenario::UMa, 28e9, 0.3, 0.5, {0, 0, 25}, {10, 0, 1.5}, 0, 0},
    };
    return v;
}

}  // namespace

TEST_CASE("O2I above 6 GHz agrees with ns-3.46: the O2I share, the mean loss, and the variance once "
          "ns-3.46's variance-for-deviation slip is undone",
          "[wireless][propagation][o2i][oracle]") {
    // 20 000 links per configuration at a geometry whose LOS probability is 1 (so ns-3.46, which
    // takes the LOS probability over the whole 2D distance, and the import, which takes it over the
    // outdoor part, agree on every link's state). The share of O2I links must be within 4 binomial
    // standard errors of the difference; the mean within 4 standard errors of the difference. The
    // variance is Var(deviation) + Var(0.5 d_in), and ns-3.46's deviation had variance sigma where
    // the import's (and TR 38.901 Table 7.4.3-2's) has sigma^2, so ours must exceed ns-3.46's by
    // sigma^2 - sigma within 4 standard errors.
    const auto ref = read_oracle();
    for (const O2iCase& c : o2i_cases()) {
        ThreeGpp cfg;
        cfg.scenario = c.sc;
        cfg.frequency_hz = c.f;
        cfg.o2i_threshold = c.o2i_threshold;
        cfg.o2i_low_loss_threshold = c.low_threshold;
        const O2iRun r = o2i_run(cfg, 20000, c.bs, c.ut);
        const Moments m = moments(r.loss);
        const std::string k = std::string("o2i|") + c.name + "|";
        const double n = m.n;
        const double p = at(ref, k + "o2i_fraction");
        INFO(c.name << ": O2I share " << r.o2i_fraction << " against " << p << ", mean " << m.mean << " against "
                    << at(ref, k + "mean") << ", var " << m.var << " against " << at(ref, k + "var"));
        if (p == 1.0)
            CHECK(r.o2i_fraction == 1.0);
        else
            CHECK(within(r.o2i_fraction, p, 4 * std::sqrt(2 * p * (1 - p) / n)));
        CHECK(within(m.mean, at(ref, k + "mean"), 4 * std::sqrt(m.var / n + at(ref, k + "var") / n)));
        if (c.sigma > 0) {
            const double shift = c.sigma * c.sigma - c.sigma_346 * c.sigma_346;
            const double se = std::sqrt((m.m4 - m.var * m.var) / n +
                                        (at(ref, k + "m4") - std::pow(at(ref, k + "var"), 2)) / n);
            CHECK(within(m.var - shift, at(ref, k + "var"), 4 * se));
        }
    }
}

TEST_CASE("O2I below 6 GHz is the import commit's Table 7.4.3-3 form, which ns-3.46 did not have",
          "[wireless][propagation][o2i][oracle]") {
    // UMa and UMi below 6 GHz: 20 dB plus 0.5 dB/m over ONE uniform indoor distance on [0, 25] m,
    // no deviation: mean 26.25 dB, variance 12.5^2 / 12. The indoor office has no indoor distance:
    // exactly 20 dB. ns-3.46 used the Table 7.4.3-2 form at every frequency; its means are kept in
    // the reference file to show the difference (ns-3 !2626, ns-3.47).
    const auto ref = read_oracle();
    ThreeGpp uma;
    uma.scenario = ThreeGppScenario::UMa;
    uma.frequency_hz = 3.5e9;
    uma.o2i_threshold = 1;
    const Moments m = moments(o2i_run(uma, 20000, {0, 0, 25}, {10, 0, 1.5}).loss);
    const double var = 12.5 * 12.5 / 12;
    CHECK(within(m.mean, 26.25, 4 * std::sqrt(var / m.n)));
    CHECK(within(m.var, var, 4 * std::sqrt((12.5 * 12.5 * 12.5 * 12.5 / 80 - var * var) / m.n)));
    CHECK(m.sorted.front() >= 20.0);
    CHECK(m.sorted.back() <= 32.5);
    CHECK(m.mean - at(ref, "o2i|uma-3.5-low|mean") > 8);
    ThreeGpp inh;
    inh.scenario = ThreeGppScenario::InHOfficeOpen;
    inh.frequency_hz = 3.5e9;
    inh.o2i_threshold = 1;
    // The loss itself is 20 dB to the bit; taken as a difference of two received powers in dBm
    // it carries their rounding (20.000000000000007 here).
    for (const double l : o2i_run(inh, 2000, {0, 0, 3}, {3, 0, 1.5}).loss) CHECK(within(l, 20.0, 1e-9));
    {
        const ThreeGppModel model(inh);
        RunContext ctx;
        for (std::uint64_t i = 1; i <= 100; ++i) {
            const LinkCondition lc = model.link_condition(ctx, 0, i, SimTime{}, {0, 0, 3}, {3, 0, 1.5}, 3.5e9);
            REQUIRE(lc.o2i);
            CHECK(!lc.d_in);
            CHECK(model.o2i_loss_db(ctx, 0, i, SimTime{}, {0, 0, 3}, {3, 0, 1.5}, 3.5e9, lc) == 20.0);
        }
    }
    CHECK(20.0 - at(ref, "o2i|inh-3.5-low|mean") > 7);
}

TEST_CASE("ns-3 ThreeGppShadowingStdTestCase, the O2I half: O2I links have the O2I column's sigma",
          "[wireless][propagation][o2i][ns3][shadowing]") {
    // three-gpp-propagation-loss-model-test-suite.cc:1359-1495 with O2iThreshold 1 (:1442), per link
    // instead of InterUeSpatialConsistency: 3000 sites, one terminal, the shadowing split by the
    // link's LOS state, >= 300 samples each, sigma within 4 standard errors of 7 dB (UMa, UMi) and
    // 8 dB (RMa), TR 38.901 Table 7.5-6. The penetration loss is on in both models and cancels.
    struct Sc {
        ThreeGppScenario sc;
        double h_bs, distance, std_o2i;
    };
    const std::vector<Sc> scenarios = {
        {ThreeGppScenario::UMa, 25, 80, 7},
        {ThreeGppScenario::UMiStreetCanyon, 10, 60, 7},
        {ThreeGppScenario::RMa, 35, 1000, 8},
    };
    const std::uint64_t num_sites = 3000;
    const std::uint64_t terminal = num_sites;
    for (const Sc& sc : scenarios) {
        for (const double fc : {3.5e9, 28e9}) {
            if (sc.sc == ThreeGppScenario::RMa && fc > 7e9) continue;
            ThreeGpp on;
            on.scenario = sc.sc;
            on.frequency_hz = fc;
            on.o2i_threshold = 1.0;
            ThreeGpp off = on;
            off.shadowing = false;
            const ThreeGppModel loss_on(on), loss_off(off);
            RunContext ctx;
            const Position term{sc.distance, 0, 1.5};
            const Position site{0, 0, sc.h_bs};
            std::array<std::vector<double>, 2> sf;
            for (std::uint64_t i = 0; i < num_sites; ++i) {
                const LinkCondition lc = loss_on.link_condition(ctx, i, terminal, SimTime{}, site, term, fc);
                REQUIRE(lc.o2i);
                sf[lc.los == LosCondition::Los ? 0 : 1].push_back(
                    loss_on.rx_dbm(ctx, 0, i, terminal, SimTime{}, site, term, fc) -
                    loss_off.rx_dbm(ctx, 0, i, terminal, SimTime{}, site, term, fc));
            }
            for (const bool los : {true, false}) {
                const auto& x = sf[los ? 0 : 1];
                REQUIRE(x.size() >= 300);
                const double n = static_cast<double>(x.size());
                double mean = 0, var = 0;
                for (const double v : x) mean += v / n;
                for (const double v : x) var += (v - mean) * (v - mean) / (n - 1);
                INFO("scenario " << static_cast<int>(sc.sc) << " at " << fc / 1e9 << " GHz, O2I, "
                                 << (los ? "LOS" : "NLOS") << ": sigma " << std::sqrt(var) << " over " << x.size());
                CHECK(within(std::sqrt(var), sc.std_o2i, 4 * sc.std_o2i / std::sqrt(2.0 * n)));
            }
        }
    }
}

TEST_CASE("ns-3 ThreeGppO2iBuildingTypeChangeTestCase: a link whose building type changes takes the new type's loss",
          "[wireless][propagation][o2i][ns3]") {
    // :1524-1620. UMa at 28 GHz, NLOS, O2I, 1000 links (2i, 2i + 1), BS (0, 0, 25), UT (200, 0, 1.5);
    // the mean loss of new links of one type, then of the same links after the type changed.
    ThreeGpp cfg;
    cfg.scenario = ThreeGppScenario::UMa;
    cfg.frequency_hz = 28e9;
    cfg.shadowing = false;
    const ThreeGppModel m(cfg);
    const Position bs{0, 0, 25}, ut{200, 0, 1.5};
    auto means = [&](bool first_low, bool second_low) {
        RunContext ctx;
        double first = 0, second = 0;
        for (std::uint64_t i = 0; i < 1000; ++i) {
            const LinkCondition a{LosCondition::Nlos, true, first_low, std::nullopt};
            const LinkCondition b{LosCondition::Nlos, true, second_low, std::nullopt};
            first += m.o2i_loss_db(ctx, 2 * i, 2 * i + 1, SimTime{}, bs, ut, 28e9, a) / 1000;
            second += m.o2i_loss_db(ctx, 2 * i, 2 * i + 1, SimTime{}, bs, ut, 28e9, b) / 1000;
        }
        return std::pair{first, second};
    };
    const auto [low_fresh, low_to_high] = means(true, false);
    const auto [high_fresh, high_to_low] = means(false, true);
    REQUIRE(high_fresh - low_fresh > 15);           // :1606
    CHECK(within(low_to_high, high_fresh, 1.5));  // :1607
    CHECK(within(high_to_low, low_fresh, 1.5));   // :1608
}

TEST_CASE("ns-3 ThreeGppRmaO2iSub6GhzTestCase: RMa below 6 GHz uses the low-loss form",
          "[wireless][propagation][o2i][ns3]") {
    // :1696-1790. RMa, NLOS, O2I, low loss, 4000 links, BS (0, 0, 35), UT (200, 0, 1.5), at 0.7, 3.5
    // and 7 GHz: mean Tw + 0.5 * 10 / 3 and std hypot(4.4, 0.5 * 10 / sqrt(18)), each within 4
    // standard errors. The condition carries no indoor distance, so the loss model draws its own.
    ThreeGpp cfg;
    cfg.scenario = ThreeGppScenario::RMa;
    cfg.shadowing = false;
    const ThreeGppModel m(cfg);
    const Position bs{0, 0, 35}, ut{200, 0, 1.5};
    const double n = 4000, max_d = 10, sigma = 4.4;
    for (const double f : {0.7e9, 3.5e9, 7e9}) {
        RunContext ctx;
        double sum = 0, sum2 = 0;
        for (std::uint64_t i = 1; i <= 4000; ++i) {
            const double l = m.o2i_loss_db(ctx, 0, i, SimTime{}, bs, ut, f,
                                           LinkCondition{LosCondition::Nlos, true, true, std::nullopt});
            sum += l;
            sum2 += l * l;
        }
        const double mean = sum / n;
        const double fc = f / 1e9;
        const double glass = 2 + 0.2 * fc, concrete = 5 + 4 * fc;
        const double wall = 5 - 10 * std::log10(0.3 * std::pow(10, -glass / 10) + 0.7 * std::pow(10, -concrete / 10));
        const double expected_mean = wall + 0.5 * max_d / 3;
        const double expected_std = std::hypot(sigma, 0.5 * max_d / std::sqrt(18.0));
        INFO(fc << " GHz: mean " << mean << " against " << expected_mean);
        CHECK(within(mean, expected_mean, 4 * expected_std / std::sqrt(n)));
        CHECK(within(std::sqrt(sum2 / n - mean * mean), expected_std, 4 * expected_std / std::sqrt(2.0 * n)));
    }
}

TEST_CASE("O2I: the LOS probability is taken over the outdoor part of the distance",
          "[wireless][propagation][o2i]") {
    // ComputePlosO2i (channel-condition-model.cc:973-998, :1036-1100, :1126-1158).
    const Position bs{0, 0, 25}, ut{30, 0, 1.5};
    CHECK(ns3::uma_plos(bs, ut) < 1.0);
    CHECK(ns3::uma_plos(bs, ut, 15) == 1.0);
    CHECK(bits_of(ns3::uma_plos(bs, ut, 10)) == bits_of(ns3::uma_plos(bs, Position{20, 0, 1.5})));
    CHECK(ns3::umi_plos(bs, ut, 12) == 1.0);
    CHECK(bits_of(ns3::rma_plos(bs, Position{500, 0, 1.5}, 8)) == bits_of(ns3::rma_plos(bs, Position{492, 0, 1.5})));
    CHECK(ns3::uma_plos(bs, ut, 100) == 1.0);  // floored at 0 m
    // So an O2I link at that distance is LOS more often than the same link outdoors.
    ThreeGpp out;
    out.scenario = ThreeGppScenario::UMa;
    out.frequency_hz = 28e9;
    ThreeGpp in = out;
    in.o2i_threshold = 1;
    const ThreeGppModel mo(out), mi(in);
    RunContext ctx;
    const Position far{30, 0, 1.5};
    int los_out = 0, los_in = 0;
    for (std::uint64_t i = 1; i <= 4000; ++i) {
        los_out += mo.condition(ctx, 0, i, SimTime{}, bs, far) == LosCondition::Los;
        los_in += mi.link_condition(ctx, 0, i, SimTime{}, bs, far, 28e9).los == LosCondition::Los;
    }
    CHECK(los_in > los_out + 200);
}

TEST_CASE("O2I off is the model as it was: no link is O2I and the power is loss plus shadowing",
          "[wireless][propagation][o2i][defaults]") {
    for (const ThreeGppScenario sc : {ThreeGppScenario::RMa, ThreeGppScenario::UMa, ThreeGppScenario::UMiStreetCanyon,
                                      ThreeGppScenario::InHOfficeOpen, ThreeGppScenario::InHOfficeMixed}) {
        ThreeGpp cfg;
        cfg.scenario = sc;
        cfg.frequency_hz = 3.5e9;
        cfg.condition_update_period = SimTime::from_ms(100);
        REQUIRE(cfg.o2i_threshold == 0.0);
        REQUIRE(!cfg.o2i_from_antenna_height);
        const ThreeGppModel m(cfg);
        RunContext ctx;
        for (std::uint64_t i = 1; i <= 200; ++i) {
            const Position a{0, 0, 20}, b{static_cast<double>(10 * i), 3, 1.5};
            const SimTime t = SimTime::from_ms(static_cast<std::int64_t>(37 * i));
            const LinkCondition lc = m.link_condition(ctx, 0, i, t, a, b, 3.5e9);
            REQUIRE(!lc.o2i);
            REQUIRE(!lc.d_in);
            // pLos over the whole distance, and the LOS draw of the Condition stream alone.
            const double p_ref = prop::keyed_stream(1, prop::Salt::Condition, 0, i,
                                                    prop::epoch_of(t, cfg.condition_update_period))
                                     .uniform01();
            CHECK((lc.los == LosCondition::Los) == (p_ref <= m.plos(a, b)));
            const double want = 10 - m.path_loss_db(ctx, 0, i, a, b, lc.los, 3.5e9) - m.shadowing_db(ctx, 0, i, t, a, b, 3.5e9);
            CHECK(bits_of(m.rx_dbm(ctx, 10, 0, i, t, a, b, 3.5e9)) == bits_of(want));
            CHECK(m.o2i_loss_db(ctx, 0, i, t, a, b, 3.5e9, lc) == 0.0);
        }
    }
}

TEST_CASE("O2I: the antenna-height rule, the thresholds and the refusals",
          "[wireless][propagation][o2i]") {
    ThreeGpp cfg;
    cfg.scenario = ThreeGppScenario::UMa;
    cfg.frequency_hz = 28e9;
    cfg.o2i_from_antenna_height = true;
    const ThreeGppModel m(cfg);
    RunContext ctx;
    // channel-condition-model.cc:683-693: O2O exactly when the lower end is at 1.5 m.
    CHECK(!m.link_condition(ctx, 0, 1, SimTime{}, {0, 0, 25}, {50, 0, 1.5}, 28e9).o2i);
    CHECK(m.link_condition(ctx, 0, 1, SimTime{}, {0, 0, 25}, {50, 0, 4.5}, 28e9).o2i);
    CHECK(m.link_condition(ctx, 0, 1, SimTime{}, {0, 0, 25}, {50, 0, 1.4}, 28e9).o2i);
    // The building type's share follows its threshold.
    ThreeGpp mixed;
    mixed.scenario = ThreeGppScenario::UMa;
    mixed.o2i_threshold = 1;
    mixed.o2i_low_loss_threshold = 0.25;
    const ThreeGppModel mm(mixed);
    int low = 0;
    for (std::uint64_t i = 1; i <= 20000; ++i)
        low += mm.link_condition(ctx, 0, i, SimTime{}, {0, 0, 25}, {10, 0, 1.5}, 28e9).low_loss;
    CHECK(within(low / 20000.0, 0.25, 4 * std::sqrt(0.25 * 0.75 / 20000)));
    for (const double bad : {-0.1, 1.1, std::nan("")}) {
        prop::Config c;
        ThreeGpp t;
        t.o2i_threshold = bad;
        c.loss = t;
        CHECK(!prop::validate(c).has_value());
        t.o2i_threshold = 0;
        t.o2i_low_loss_threshold = bad;
        c.loss = t;
        CHECK(!prop::validate(c).has_value());
    }
}

TEST_CASE("O2I with moving nodes and condition updates: values do not depend on query order or on the memo",
          "[wireless][propagation][o2i][determinism]") {
    ThreeGpp cfg;
    cfg.scenario = ThreeGppScenario::UMiStreetCanyon;
    cfg.frequency_hz = 28e9;
    cfg.o2i_threshold = 0.6;
    cfg.o2i_low_loss_threshold = 0.5;
    cfg.condition_update_period = SimTime::from_ms(50);
    const ThreeGppModel m(cfg);
    auto position = [](std::uint64_t node, SimTime t) {
        const double s = static_cast<double>(t.ps()) / 1e12;
        return node == 0 ? Position{0, 0, 10} : Position{20.0 * static_cast<double>(node) + 3 * s, 2 * s, 1.5};
    };
    struct Q {
        std::uint64_t a, b;
        SimTime t;
    };
    std::vector<Q> qs;
    for (std::uint64_t node = 1; node <= 6; ++node)
        for (std::int64_t ms = 0; ms <= 2000; ms += 77) qs.push_back(Q{0, node, SimTime::from_ms(ms)});
    auto eval = [&](RunContext& ctx, const Q& q) {
        const Position pa = position(q.a, q.t), pb = position(q.b, q.t);
        return m.rx_dbm(ctx, 0, q.a, q.b, q.t, pa, pb, 28e9);
    };
    std::map<std::tuple<std::uint64_t, std::uint64_t, std::int64_t>, std::uint64_t> forward;
    RunContext ctx;
    ctx.position = position;
    for (const Q& q : qs) forward[{q.a, q.b, q.t.ps()}] = bits_of(eval(ctx, q));
    RunContext back;
    back.position = position;
    std::vector<Q> rev(qs.rbegin(), qs.rend());
    int checked = 0;
    for (const Q& q : rev) {
        CHECK(forward[{q.a, q.b, q.t.ps()}] == bits_of(eval(back, q)));
        RunContext cold;
        cold.position = position;
        CHECK(forward[{q.a, q.b, q.t.ps()}] == bits_of(eval(cold, q)));
        ++checked;
    }
    CHECK(checked == static_cast<int>(qs.size()));
    // And the scenario exercises what it claims: links go in and out of O2I and change type.
    int o2i = 0, changes = 0;
    for (std::uint64_t node = 1; node <= 6; ++node) {
        bool prev_low = true, prev_seen = false;
        for (std::int64_t e = 0; e < 40; ++e) {
            const SimTime t = SimTime::from_ms(50 * e);
            const LinkCondition lc = m.link_condition(ctx, 0, node, t, position(0, t), position(node, t), 28e9);
            o2i += lc.o2i;
            if (lc.o2i && prev_seen && lc.low_loss != prev_low) ++changes;
            if (lc.o2i) {
                prev_low = lc.low_loss;
                prev_seen = true;
            }
        }
    }
    CHECK(o2i > 60);
    CHECK(changes > 10);
}

TEST_CASE("O2I: a static link keeps its loss across condition updates while its state holds",
          "[wireless][propagation][o2i]") {
    // ns-3 keeps a link's m_o2iLossMap entry until its LOS state or building type changes
    // (three-gpp-propagation-loss-model.cc:700-712, :783-795). Every link here is O2I, low loss
    // and LOS (10 m, UMa), so each keeps one value over 20 updates; links differ from each other.
    ThreeGpp cfg;
    cfg.scenario = ThreeGppScenario::UMa;
    cfg.frequency_hz = 28e9;
    cfg.shadowing = false;
    cfg.o2i_threshold = 1;
    cfg.condition_update_period = SimTime::from_ms(10);
    const ThreeGppModel m(cfg);
    RunContext ctx;
    std::vector<double> first;
    for (std::uint64_t i = 1; i <= 50; ++i) {
        double v0 = 0;
        for (std::int64_t e = 0; e < 20; ++e) {
            const double v = m.rx_dbm(ctx, 0, 0, i, SimTime::from_ms(10 * e + 3), {0, 0, 25}, {10, 0, 1.5}, 28e9);
            if (e == 0) v0 = v;
            CHECK(bits_of(v) == bits_of(v0));
        }
        first.push_back(v0);
    }
    std::sort(first.begin(), first.end());
    CHECK(std::adjacent_find(first.begin(), first.end()) == first.end());
}

TEST_CASE("[.][measure][oracle] print our side of the ns-3.46 Jakes and O2I comparisons", "[.][measure][oracle]") {
    // The figures of sim/docs/wireless.md section 12.11. Run:
    // netlab_wireless_tests "[measure][oracle]" -s | grep MEASURE
    const auto ref = read_oracle();
    std::vector<double> g;
    for (std::uint64_t i = 1; i <= 20000; ++i)
        g.push_back(std::pow(10.0, ns3::jakes_gain_db(stage_oscillators(1, 0, i, prop::Jakes{}), 1.0) / 10));
    const Moments j = moments(g);
    std::printf("MEASURE jakes links 20000: mean %.6f (ns-3.46 %.6f) var %.6f (ns-3.46 %.6f) median %.6f (ns-3.46 %.6f)\n",
                j.mean, at(ref, "jakes-links|mean"), j.var, at(ref, "jakes-links|var"), j.sorted[10000],
                at(ref, "jakes-links|q0.50"));
    for (const O2iCase& c : o2i_cases()) {
        ThreeGpp cfg;
        cfg.scenario = c.sc;
        cfg.frequency_hz = c.f;
        cfg.o2i_threshold = c.o2i_threshold;
        cfg.o2i_low_loss_threshold = c.low_threshold;
        const O2iRun r = o2i_run(cfg, 20000, c.bs, c.ut);
        const Moments m = moments(r.loss);
        const std::string k = std::string("o2i|") + c.name + "|";
        const double shift = c.sigma * c.sigma - c.sigma_346 * c.sigma_346;
        std::printf("MEASURE o2i %s: share %.4f (ns-3.46 %.4f) mean %.4f (ns-3.46 %.4f) var %.4f, less %.4f = %.4f "
                    "(ns-3.46 %.4f)\n",
                    c.name, r.o2i_fraction, at(ref, k + "o2i_fraction"), m.mean, at(ref, k + "mean"), m.var, shift,
                    m.var - shift, at(ref, k + "var"));
    }
    ThreeGpp uma;
    uma.scenario = ThreeGppScenario::UMa;
    uma.frequency_hz = 3.5e9;
    uma.o2i_threshold = 1;
    const Moments s = moments(o2i_run(uma, 20000, {0, 0, 25}, {10, 0, 1.5}).loss);
    std::printf("MEASURE o2i uma-3.5-low: mean %.4f var %.4f (ns-3.46 mean %.4f var %.4f)\n", s.mean, s.var,
                at(ref, "o2i|uma-3.5-low|mean"), at(ref, "o2i|uma-3.5-low|var"));
}
