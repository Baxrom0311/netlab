// The propagation seam of the power stage (propagation.hpp): the default is the reference's stage
// bit for bit, the keyed draws are pure functions of (seed, link, epoch), the imported Friis is
// compared with ours, Nakagami is checked against its own moments and against an ns-3.46 oracle.
// ns-3's own known-answer tests are ported in test_propagation_ns3.cpp.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "netlab/netmodel/pipeline.hpp"
#include "netlab/wireless/medium.hpp"
#include "netlab/wireless/ns3_propagation.hpp"
#include "netlab/wireless/pipeline.hpp"
#include "netlab/wireless/propagation.hpp"

using namespace netlab;
using namespace netlab::wireless;
using netmodel::Position;
namespace prop = netlab::wireless::propagation;

namespace {

std::uint64_t bits_of(double v) {
    std::uint64_t b = 0;
    std::memcpy(&b, &v, sizeof b);
    return b;
}

// One radio record as the medium builds it, for a stage called on its own.
struct Link {
    TxChannelAttrs tx;
    RxChannelAttrs rx;
    TransmissionData td;
    Link(double distance, std::uint32_t tx_node = 0, std::uint32_t rx_node = 1, SimTime start = SimTime::from_ms(1)) {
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
    Link(const Link& o) : tx(o.tx), rx(o.rx), td(o.td) {
        td.tx_attrs = &tx;
        td.rx_attrs = &rx;
    }
    Link& operator=(const Link&) = delete;
};

double power_of(const netmodel::Stage& s, Link l) {
    s(l.td, StageContext{});
    return l.td.rcvd_power_w;
}

}  // namespace

// ---- the default is the reference's stage ------------------------------------------------------------

TEST_CASE("a default propagation config is netmodel's radio_power, bit for bit",
          "[wireless][propagation][defaults]") {
    REQUIRE(prop::Config{}.is_reference());
    const netmodel::Stage reference = netmodel::stages::radio_power();
    const netmodel::Stage from_seam = prop::power_stage(prop::Config{});
    const RadioPipeline standard = RadioPipeline::standard();
    PipelineDefaults explicit_cfg;
    explicit_cfg.propagation = prop::Config{};
    const RadioPipeline explicit_default = RadioPipeline::standard(explicit_cfg);
    std::size_t compared = 0;
    for (const double d : {0.0, 0.5, 1.0, 10.0, 99.9, 100.0, 300.0, 1234.5, 1e5}) {
        for (const double gain : {0.0, -3.0, 7.5}) {
            Link l(d);
            l.td.tx_gain_db = gain;
            l.td.rx_gain_db = -gain / 2;
            const double want = power_of(reference, l);
            CHECK(bits_of(power_of(from_seam, l)) == bits_of(want));
            CHECK(bits_of(power_of(standard.stage(StageId::Power), l)) == bits_of(want));
            CHECK(bits_of(power_of(explicit_default.stage(StageId::Power), l)) == bits_of(want));
            ++compared;
        }
    }
    CHECK(compared == 27);
}

TEST_CASE("an invalid propagation config is refused and the pipeline is left as it was",
          "[wireless][propagation]") {
    WirelessShared s;
    PipelineDefaults d;
    prop::ThreeGpp t;
    t.frequency_hz = 200e9;
    d.propagation.loss = t;
    CHECK_FALSE(s.install_standard_pipeline(d).has_value());
    Link l(100.0);
    CHECK(bits_of(power_of(s.pipeline().stage(StageId::Power), l)) ==
          bits_of(power_of(netmodel::stages::radio_power(), l)));
    prop::Config c;
    c.fading = prop::Fading{};
    c.fading->nakagami.m1 = 0.0;
    CHECK_FALSE(prop::validate(c).has_value());
    prop::Config f;
    prop::Friis lossy;
    lossy.params.system_loss = 0.5;
    f.loss = lossy;
    CHECK_FALSE(prop::validate(f).has_value());
    prop::ThreeGpp z;
    z.shadowing_update_period = SimTime{};
    prop::Config zc;
    zc.loss = z;
    CHECK_FALSE(prop::validate(zc).has_value());
    prop::Config ok;
    ok.loss = prop::ThreeGpp{};
    ok.fading = prop::Fading{};
    CHECK(prop::validate(ok).has_value());
}

// ---- Friis: ns-3's against the reference's (finding W26) -------------------------------------------

TEST_CASE("ns-3's Friis and the reference's differ by exactly the propagation constant",
          "[wireless][propagation][friis][finding]") {
    // ns-3 computes lambda with 299 792 458 m/s (propagation-loss-model.cc:201), the reference
    // with 3.0e8 (dra_power.ps.c:25, finding W21). Over ns-3's own Friis vectors the ratio of the
    // two received powers is (3.0e8 / 299 792 458)^2 to 1e-12 relative, i.e. 0.0060110 dB, and
    // ours therefore FAILS ns-3's known answers by about 1.385e-3 relative where ns-3's tolerance
    // is 1e-6 to 4e-6 relative. Finding W26.
    const double tx_w = 0.05035702;
    const double f = 2398339664.0;
    ns3::FriisParams p;
    p.frequency_hz = f;
    const double ratio = (3.0e8 / 299792458.0) * (3.0e8 / 299792458.0);
    // ns-3's vectors and absolute tolerances (propagation-loss-model-test-suite.cc:96-118).
    struct V {
        double d, pr, tol;
    };
    const std::vector<V> v = {
        {100, 4.98265e-10, 5e-16}, {500, 1.99306e-11, 5e-17}, {1000, 4.98265e-12, 5e-18}, {2000, 1.24566e-12, 5e-18}};
    for (const auto& [d, pr, tol] : v) {
        const double ns3_w = std::pow(10.0, ns3::friis_rx_dbm(p, 10 * std::log10(tx_w) + 30, d) / 10.0) / 1000;
        const double ours_w = netmodel::stages::friis_power_w(tx_w, 0.0, 0.0, f, d);
        INFO("d " << d << ": ns-3 " << ns3_w << " W, ours " << ours_w << " W");
        CHECK(std::abs(ours_w / ns3_w / ratio - 1.0) < 1e-12);
        CHECK(std::abs(10 * std::log10(ours_w / ns3_w) - 0.006011035834703193) < 1e-9);
        CHECK(std::abs(ours_w - pr) > 100 * tol);  // ours is far outside ns-3's known answer ...
        CHECK(std::abs(ns3_w - pr) <= tol);        // ... which the imported model meets
    }
    // At zero distance both return the transmit power unattenuated (ns-3: tx - MinLoss, MinLoss 0).
    CHECK(ns3::friis_rx_dbm(p, 17.0, 0.0) == 17.0);
    CHECK(netmodel::stages::friis_power_w(tx_w, 0.0, 0.0, f, 0.0) == tx_w);
}

TEST_CASE("the imported Friis in the pipeline differs from the reference's stage by the constant only",
          "[wireless][propagation][friis]") {
    prop::Config fc;
    fc.loss = prop::Friis{};
    const netmodel::Stage ns3_friis = prop::power_stage(fc);
    const netmodel::Stage reference = netmodel::stages::radio_power();
    for (const double d : {1.0, 10.0, 100.0, 1000.0}) {
        const double a = power_of(ns3_friis, Link(d));
        const double b = power_of(reference, Link(d));
        CHECK(std::abs(10 * std::log10(b / a) - 0.006011035834703193) < 1e-9);
    }
}

// ---- keyed draws ------------------------------------------------------------------------------------

TEST_CASE("a keyed stream is a pure function of (seed, salt, link, epoch)", "[wireless][propagation][determinism]") {
    auto first = [](std::uint64_t seed, prop::Salt s, std::uint64_t a, std::uint64_t b, std::uint64_t e) {
        rng::Rng r = prop::keyed_stream(seed, s, a, b, e);
        return r.next_u64();
    };
    const std::uint64_t x = first(1, prop::Salt::Fading, 3, 4, 5);
    CHECK(first(1, prop::Salt::Fading, 3, 4, 5) == x);
    CHECK(first(2, prop::Salt::Fading, 3, 4, 5) != x);
    CHECK(first(1, prop::Salt::Shadowing, 3, 4, 5) != x);
    CHECK(first(1, prop::Salt::Fading, 4, 3, 5) != x);  // the fading key is ordered
    CHECK(first(1, prop::Salt::Fading, 3, 4, 6) != x);
    CHECK(prop::epoch_of(SimTime::from_ms(250), SimTime::from_ms(100)) == 2);
    CHECK(prop::epoch_of(SimTime::from_ms(250), SimTime{}) == 0);
    CHECK(prop::epoch_of(SimTime::from_ps(-5), SimTime::from_ms(1)) == 0);
}

TEST_CASE("fading and shadowing values do not depend on the order links are asked in",
          "[wireless][propagation][determinism]") {
    // The property ns-3's lazy draws do not have, and the one a call-order generator fails: the
    // same set of (link, time) queries, asked forwards, backwards and interleaved, through the
    // same stage, gives the same bits for every query.
    prop::Config c;
    prop::ThreeGpp t;
    t.scenario = prop::ThreeGppScenario::UMiStreetCanyon;
    t.condition_update_period = SimTime::from_ms(50);
    t.shadowing_update_period = SimTime::from_ms(20);
    c.loss = t;
    c.fading = prop::Fading{};
    struct Q {
        std::uint32_t tx, rx;
        double d;
        SimTime start;
    };
    std::vector<Q> qs;
    for (std::uint32_t a = 0; a < 4; ++a)
        for (std::uint32_t b = 0; b < 4; ++b)
            if (a != b)
                for (int k = 0; k < 5; ++k)
                    qs.push_back({a, b, 20.0 + 15.0 * a + 7.0 * b, SimTime::from_ms(3 + 31 * k)});
    // Twice: with no position function (each query's own positions, no memo), and with one (the
    // medium's case: the shadowing history follows the nodes and the memo is used).
    auto run = [&](std::vector<std::size_t> order, bool positions) {
        prop::RunContext ctx;
        ctx.seed = 99;
        if (positions)
            ctx.position = [](std::uint64_t node, SimTime at) {
                const double n = static_cast<double>(node);
                return Position{12.0 * n + 3.0 * at.seconds(), 5.0 * n - 2.0 * at.seconds(), node == 0 ? 10.0 : 1.5};
            };
        const netmodel::Stage s = prop::power_stage(c, [&ctx] { return &ctx; });
        std::map<std::size_t, std::uint64_t> out;
        for (const std::size_t i : order) {
            Link l(qs[i].d, qs[i].tx, qs[i].rx, qs[i].start);
            out[i] = bits_of(power_of(s, l));
        }
        return out;
    };
    std::vector<std::size_t> fwd(qs.size());
    for (std::size_t i = 0; i < fwd.size(); ++i) fwd[i] = i;
    std::vector<std::size_t> back(fwd.rbegin(), fwd.rend());
    std::vector<std::size_t> mixed;
    for (std::size_t i = 0; i < fwd.size(); i += 2) mixed.push_back(i);
    for (std::size_t i = 1; i < fwd.size(); i += 2) mixed.push_back(fwd.size() - i);
    std::sort(mixed.begin(), mixed.end(), [](std::size_t a, std::size_t b) { return (a * 7919) % 101 < (b * 7919) % 101; });
    for (const bool positions : {false, true}) {
        INFO("position function " << positions);
        const auto a = run(fwd, positions);
        REQUIRE(a.size() == qs.size());
        CHECK(run(back, positions) == a);
        CHECK(run(mixed, positions) == a);
    }
    // And a query asked twice gives the same answer the second time.
    prop::RunContext ctx;
    ctx.seed = 99;
    const netmodel::Stage s = prop::power_stage(c, [&ctx] { return &ctx; });
    const double once = power_of(s, Link(qs[7].d, qs[7].tx, qs[7].rx, qs[7].start));
    CHECK(bits_of(power_of(s, Link(qs[7].d, qs[7].tx, qs[7].rx, qs[7].start))) == bits_of(once));
}

TEST_CASE("the shadowing memo never changes a value", "[wireless][propagation][determinism][shadowing]") {
    // A moving link, re-correlated on a 10 ms grid: every grid point computed with a warm memo, a
    // cleared memo, and a memo that is AHEAD of the query (which restarts the recursion) agrees.
    prop::ThreeGpp t;
    t.scenario = prop::ThreeGppScenario::UMa;
    t.shadowing_update_period = SimTime::from_ms(10);
    // Never updated, so the steps below are the autocorrelation alone and not condition changes.
    t.condition_update_period = SimTime{};
    const prop::ThreeGppModel m(t);
    prop::RunContext warm;
    warm.seed = 5;
    warm.position = [](std::uint64_t node, SimTime at) {
        return node == 0 ? Position{0, 0, 25} : Position{30.0 + 20.0 * at.seconds(), 10, 1.5};
    };
    std::vector<double> seq;
    for (int k = 0; k < 120; ++k) {
        const SimTime at = SimTime::from_ms(10 * k + 3);
        seq.push_back(m.shadowing_db(warm, 0, 1, at, warm.position(0, at), warm.position(1, at), 3.5e9));
    }
    for (const int k : {0, 1, 17, 64, 119}) {
        const SimTime at = SimTime::from_ms(10 * k + 3);
        prop::RunContext cold = warm;
        cold.shadow_memo.clear();
        CHECK(bits_of(m.shadowing_db(cold, 1, 0, at, warm.position(1, at), warm.position(0, at), 3.5e9)) ==
              bits_of(seq[static_cast<std::size_t>(k)]));
        // `warm`'s memo is at k = 119, ahead of every query but the last.
        CHECK(bits_of(m.shadowing_db(warm, 0, 1, at, warm.position(0, at), warm.position(1, at), 3.5e9)) ==
              bits_of(seq[static_cast<std::size_t>(k)]));
    }
    // It really moves (the link is not static) and really is correlated (successive grid points
    // are closer than independent draws would be).
    double jumps = 0;
    for (std::size_t i = 1; i < seq.size(); ++i) jumps += std::abs(seq[i] - seq[i - 1]);
    CHECK(jumps > 0.0);
    CHECK(jumps / static_cast<double>(seq.size() - 1) < 2.0);
}

// ---- Nakagami: its own moments ------------------------------------------------------------------------

TEST_CASE("Nakagami draws have mean P and variance P^2 / m", "[wireless][propagation][nakagami]") {
    // Gamma(m, P/m): mean P, variance P^2/m, fourth central moment 3 P^4 (m + 2) / m^3. Erlang is
    // used for integral m, as ns-3 does (propagation-loss-model.cc:713-722).
    const double p = 2e-9;
    const std::uint64_t n = 100000;
    for (const double m : {0.75, 1.0, 1.5, 3.0}) {
        ns3::NakagamiParams np;
        np.m0 = np.m1 = np.m2 = m;
        double sum = 0, sq = 0;
        for (std::uint64_t i = 0; i < n; ++i) {
            rng::Rng r = prop::keyed_stream(3, prop::Salt::Fading, 1, 2, i);
            const double x = ns3::nakagami_rx_w(np, p, 10.0, r);
            sum += x;
            sq += x * x;
        }
        const double nn = static_cast<double>(n);
        const double mean = sum / nn;
        const double var = (sq - nn * mean * mean) / (nn - 1);
        const double se_mean = std::sqrt(p * p / m / nn);
        const double m4 = 3 * std::pow(p, 4) * (m + 2) / (m * m * m);
        const double se_var = std::sqrt((m4 - std::pow(p * p / m, 2)) / nn);
        INFO("m " << m << ": mean " << mean << " var " << var << " expected var " << p * p / m);
        CHECK(std::abs(mean - p) < 4 * se_mean);
        CHECK(std::abs(var - p * p / m) < 4 * se_var);
    }
    ns3::NakagamiParams d;
    CHECK(ns3::nakagami_m(d, 79.9) == 1.5);
    CHECK(ns3::nakagami_m(d, 80.0) == 0.75);
    CHECK(ns3::nakagami_m(d, 200.0) == 0.75);
}

TEST_CASE("fading in the pipeline: a fresh draw per transmission, or one per coherence interval",
          "[wireless][propagation][nakagami]") {
    prop::RunContext ctx;
    prop::Config per_tx;
    per_tx.loss = prop::LogDistance{};
    per_tx.fading = prop::Fading{};
    prop::Config block = per_tx;
    block.fading->coherence_time = SimTime::from_ms(10);
    const netmodel::Stage a = prop::power_stage(per_tx, [&ctx] { return &ctx; });
    const netmodel::Stage b = prop::power_stage(block, [&ctx] { return &ctx; });
    const double a1 = power_of(a, Link(50, 0, 1, SimTime::from_ms(1)));
    const double a2 = power_of(a, Link(50, 0, 1, SimTime::from_ms(2)));
    CHECK(a1 != a2);
    const double b1 = power_of(b, Link(50, 0, 1, SimTime::from_ms(1)));
    const double b2 = power_of(b, Link(50, 0, 1, SimTime::from_ms(9)));
    const double b3 = power_of(b, Link(50, 0, 1, SimTime::from_ms(11)));
    CHECK(bits_of(b1) == bits_of(b2));
    CHECK(b1 != b3);
    // The reverse direction of a link is a different fading key.
    CHECK(power_of(a, Link(50, 1, 0, SimTime::from_ms(1))) != a1);
}

// ---- the ns-3.46 oracle -------------------------------------------------------------------------------

namespace {

std::map<std::string, double> read_oracle() {
    std::map<std::string, double> out;
    std::ifstream in(NETLAB_WIRELESS_NS3_ORACLE);
    std::string line;
    while (std::getline(in, line)) {
        if (line.rfind("value \"", 0) != 0) continue;
        const auto q = line.find('"', 7);
        out[line.substr(7, q - 7)] = std::stod(line.substr(q + 1));
    }
    return out;
}

}  // namespace

TEST_CASE("log-distance + Nakagami agree with ns-3.46 over a distance sweep", "[wireless][propagation][oracle]") {
    // sim/validation/reference/wireless-propagation/ns3.ref, produced by
    // ~/netlab-oracles/ns3/propagation/logdistance_nakagami_probe.cc against the installed ns-3.46.
    // The deterministic log-distance power must agree to 1e-9 dB; each moment of the faded power
    // (mean and variance in W, mean in dBm) to within 4 standard errors of the difference of two
    // independent 200 000-draw estimates, each side's standard error taken from its own sample.
    const auto ref = read_oracle();
    REQUIRE(ref.size() == 8 * 7);
    const double tx_dbm = 20.0;
    const ns3::LogDistanceParams lp{};
    const ns3::NakagamiParams np{};
    for (const double d : {10.0, 50.0, 79.0, 100.0, 150.0, 199.0, 250.0, 400.0}) {
        std::ostringstream k;
        k << "d=" << d << "|";
        const auto at = [&](const char* name) {
            const auto it = ref.find(k.str() + name);
            REQUIRE(it != ref.end());
            return it->second;
        };
        const double det = ns3::log_distance_rx_dbm(lp, tx_dbm, d);
        CHECK(std::abs(det - at("logdistance_dbm")) < 1e-9);
        const auto n = static_cast<std::uint64_t>(at("n"));
        const double nn = static_cast<double>(n);
        const double mean_w = std::pow(10.0, (det - 30) / 10);
        std::vector<double> w(n);
        double sum = 0, sumdbm = 0;
        for (std::uint64_t i = 0; i < n; ++i) {
            rng::Rng r = prop::keyed_stream(1, prop::Salt::Fading, 0, 1, i);
            w[i] = ns3::nakagami_rx_w(np, mean_w, d, r);
            sum += w[i];
            sumdbm += 10 * std::log10(w[i]) + 30;
        }
        const double mean = sum / nn, mean_dbm = sumdbm / nn;
        double v = 0, m4 = 0, vdbm = 0;
        for (const double x : w) {
            v += (x - mean) * (x - mean);
            m4 += std::pow(x - mean, 4);
            vdbm += std::pow(10 * std::log10(x) + 30 - mean_dbm, 2);
        }
        v /= nn - 1;
        m4 /= nn;
        vdbm /= nn - 1;
        const double se_mean = std::sqrt(v / nn + at("var_w") / nn);
        const double se_var = std::sqrt((m4 - v * v) / nn + (at("m4_w") - at("var_w") * at("var_w")) / nn);
        const double se_dbm = std::sqrt(vdbm / nn + at("var_dbm") / nn);
        INFO("d " << d << " m: mean " << mean << " vs " << at("mean_w") << " (" << (mean - at("mean_w")) / se_mean
                  << " se), var " << v << " vs " << at("var_w") << " (" << (v - at("var_w")) / se_var
                  << " se), mean dBm " << mean_dbm << " vs " << at("mean_dbm") << " ("
                  << (mean_dbm - at("mean_dbm")) / se_dbm << " se)");
        CHECK(std::abs(mean - at("mean_w")) < 4 * se_mean);
        CHECK(std::abs(v - at("var_w")) < 4 * se_var);
        CHECK(std::abs(mean_dbm - at("mean_dbm")) < 4 * se_dbm);
    }
}

TEST_CASE("[.][measure][oracle] print our side of the ns-3.46 propagation comparison", "[.][measure][oracle]") {
    // The numbers sim/docs/wireless.md section 12.6 quotes for our side; same draws as the case
    // above. Run: netlab_wireless_tests "[measure][oracle]" -s
    const auto ref = read_oracle();
    const ns3::NakagamiParams np{};
    for (const double d : {10.0, 50.0, 79.0, 100.0, 150.0, 199.0, 250.0, 400.0}) {
        std::ostringstream k;
        k << "d=" << d << "|";
        const double det = ns3::log_distance_rx_dbm(ns3::LogDistanceParams{}, 20.0, d);
        const double mean_w = std::pow(10.0, (det - 30) / 10);
        const std::uint64_t n = 200000;
        double sum = 0, sq = 0, sumdbm = 0;
        for (std::uint64_t i = 0; i < n; ++i) {
            rng::Rng r = prop::keyed_stream(1, prop::Salt::Fading, 0, 1, i);
            const double x = ns3::nakagami_rx_w(np, mean_w, d, r);
            sum += x;
            sq += x * x;
            sumdbm += 10 * std::log10(x) + 30;
        }
        const double nn = static_cast<double>(n);
        const double mean = sum / nn;
        char buf[400];
        std::snprintf(buf, sizeof buf,
                      "d %5.0f m  logdistance %.6f dBm (ns-3 %.6f)  mean %.6e W (ns-3 %.6e)  var %.6e (ns-3 %.6e)  "
                      "mean %.4f dBm (ns-3 %.4f)",
                      d, det, ref.at(k.str() + "logdistance_dbm"), mean, ref.at(k.str() + "mean_w"),
                      (sq - nn * mean * mean) / (nn - 1), ref.at(k.str() + "var_w"), sumdbm / nn,
                      ref.at(k.str() + "mean_dbm"));
        WARN(buf);
    }
}

// ---- name keys (rng.md, "A stream is keyed by a name") ---------------------------------------------

TEST_CASE("propagation with name keys: the custom condition is still told the caller's node ids",
          "[wireless][propagation][stream_key]") {
    // A key that reverses the order of the ids, as a hash of names may: node 3 has the HIGHER key.
    const auto key_of = [](std::uint64_t node) { return 0xFFFF'0000'0000'0000ULL - node * 0x1111ULL; };
    std::vector<std::pair<std::uint64_t, std::uint64_t>> seen;
    prop::ThreeGpp t;
    t.scenario = prop::ThreeGppScenario::UMa;
    t.frequency_hz = 2e9;
    t.condition = prop::ConditionMode::Custom;
    t.custom_condition = [&seen](std::uint64_t a, std::uint64_t b, SimTime) {
        seen.emplace_back(a, b);
        return prop::LosCondition::Nlos;
    };
    prop::Config c;
    c.loss = t;
    REQUIRE(prop::validate(c).has_value());

    const auto power = [&](bool keyed, std::uint32_t tx, std::uint32_t rx) {
        prop::RunContext ctx;
        ctx.seed = 4;
        if (keyed) {
            ctx.node_key = key_of;
            ctx.node_of_key = [](std::uint64_t key) { return (0xFFFF'0000'0000'0000ULL - key) / 0x1111ULL; };
        }
        const netmodel::Stage s = prop::power_stage(c, [&ctx] { return &ctx; });
        return bits_of(power_of(s, Link(150.0, tx, rx)));
    };

    // Keyed, in both directions: the function is asked about nodes 3 and 9, lower id first, and
    // never about a key.
    const std::uint64_t fwd = power(true, 3, 9);
    const std::uint64_t back = power(true, 9, 3);
    REQUIRE_FALSE(seen.empty());
    for (const auto& [a, b] : seen) {
        CHECK(a == 3);
        CHECK(b == 9);
    }
    // The link is one link whichever end transmits: the shadowing draw is the unordered pair's.
    CHECK(fwd == back);
    // Without keys the function is asked the same question, and the draws are another stream's.
    seen.clear();
    const std::uint64_t unkeyed = power(false, 3, 9);
    REQUIRE_FALSE(seen.empty());
    for (const auto& [a, b] : seen) {
        CHECK(a == 3);
        CHECK(b == 9);
    }
    CHECK(unkeyed != fwd);
}
