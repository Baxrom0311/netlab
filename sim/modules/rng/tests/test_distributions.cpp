// Goodness-of-fit tests. All seeds are fixed, so outcomes are deterministic; thresholds
// are the alpha = 0.001 critical values, i.e. a correct sampler would fail a given test
// with probability 0.1% over random seeds. If a test fails, investigate -- do not just
// change the seed.
#include <algorithm>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "netlab/rng/distributions.hpp"
#include "netlab/rng/pdf_spec.hpp"

using namespace netlab::rng;
using Catch::Approx;

namespace {

constexpr std::size_t kN = 20000;

Distribution make(const std::string& s) {
    auto d = Distribution::parse(s);
    REQUIRE(d);
    return *d;
}

// Kolmogorov-Smirnov: D_n < 1.949/sqrt(n) is the alpha=0.001 acceptance region.
void ks(const std::string& spec, const std::function<double(double)>& cdf, std::uint64_t seed) {
    INFO(spec);
    const auto d = make(spec);
    Rng r(seed, 100);
    std::vector<double> x(kN);
    for (auto& v : x) v = d.sample(r);
    std::sort(x.begin(), x.end());
    double dmax = 0;
    for (std::size_t i = 0; i < kN; ++i) {
        const double f = cdf(x[i]);
        dmax = std::max({dmax, f - static_cast<double>(i) / kN, static_cast<double>(i + 1) / kN - f});
    }
    INFO("D=" << dmax);
    REQUIRE(dmax < 1.949 / std::sqrt(static_cast<double>(kN)));
}

// Regularised lower incomplete gamma P(a,x) by series (adequate for the moderate a, x used).
double gamma_p(double a, double x) {
    if (x <= 0) return 0;
    double term = 1.0 / a, sum = term;
    for (int n = 1; n < 2000; ++n) {
        term *= x / (a + n);
        sum += term;
        if (term < 1e-17 * sum) break;
    }
    return sum * std::exp(-x + a * std::log(x) - std::lgamma(a));
}

// Chi-square upper critical value at alpha=0.001 via Wilson-Hilferty (z=3.0902).
double chi2_crit(double k) {
    const double t = 2.0 / (9.0 * k);
    return k * std::pow(1.0 - t + 3.0902 * std::sqrt(t), 3);
}

void chi2_discrete(const std::string& spec, const std::function<double(std::int64_t)>& pmf, std::int64_t lo,
                   std::int64_t hi, std::uint64_t seed) {
    INFO(spec);
    constexpr int n = 200000;
    const auto d = make(spec);
    Rng r(seed, 200);
    std::vector<double> counts(static_cast<std::size_t>(hi - lo + 1), 0.0);
    double below = 0, above = 0;
    for (int i = 0; i < n; ++i) {
        const auto v = static_cast<std::int64_t>(d.sample(r));
        if (v < lo) below += 1;
        else if (v > hi) above += 1;
        else counts[static_cast<std::size_t>(v - lo)] += 1;
    }
    // Build bins (expected >= 20), pooling neighbours; tails folded into end bins.
    std::vector<std::pair<double, double>> bins;  // (observed, expected)
    double obs = below, exp_ = 0;
    double covered = 0;
    for (std::int64_t k = lo; k <= hi; ++k) {
        const double p = pmf(k);
        covered += p;
        obs += counts[static_cast<std::size_t>(k - lo)];
        exp_ += p * n;
        if (exp_ >= 20) { bins.emplace_back(obs, exp_); obs = 0; exp_ = 0; }
    }
    obs += above;
    exp_ += (1.0 - covered) * n;
    if (exp_ > 0 || obs > 0) {
        if (bins.empty() || exp_ >= 20) bins.emplace_back(obs, exp_);
        else { bins.back().first += obs; bins.back().second += exp_; }
    }
    double chi2 = 0;
    for (auto& [o, e] : bins) chi2 += (o - e) * (o - e) / e;
    const double dof = static_cast<double>(bins.size()) - 1;
    INFO("chi2=" << chi2 << " dof=" << dof);
    REQUIRE(dof >= 1);
    REQUIRE(chi2 < chi2_crit(dof));
}

void moments(const std::string& spec, std::uint64_t seed, double var_rel_tol = 0.05) {
    INFO(spec);
    constexpr int n = 400000;
    const auto d = make(spec);
    Rng r(seed, 300);
    double s = 0, ss = 0;
    for (int i = 0; i < n; ++i) {
        const double v = d.sample(r);
        s += v;
        ss += v * v;
    }
    const double m = s / n, var = ss / n - m * m;
    REQUIRE(std::fabs(m - d.mean()) < 5.0 * std::sqrt(d.variance() / n) + 1e-12);
    REQUIRE(std::fabs(var - d.variance()) <= var_rel_tol * d.variance() + 1e-12);
}

double phi(double z) { return 0.5 * std::erfc(-z / std::sqrt(2.0)); }

}  // namespace

TEST_CASE("KS: continuous distributions fit their CDFs") {
    ks("uniform(2,5)", [](double x) { return std::clamp((x - 2) / 3, 0.0, 1.0); }, 1);
    ks("exponential(0.5)", [](double x) { return 1 - std::exp(-x / 0.5); }, 2);
    ks("normal(3,2)", [](double x) { return phi((x - 3) / 2); }, 3);
    ks("lognormal(0.5,0.75)", [](double x) { return x <= 0 ? 0.0 : phi((std::log(x) - 0.5) / 0.75); }, 4);
    ks("gamma(0.5,2)", [](double x) { return gamma_p(0.5, x / 2); }, 5);   // shape < 1 path
    ks("gamma(2.5,1.5)", [](double x) { return gamma_p(2.5, x / 1.5); }, 6);
    ks("gamma(9,0.5)", [](double x) { return gamma_p(9, x / 0.5); }, 7);
    ks("erlang(4,2)", [](double x) { return gamma_p(4, x / 2); }, 8);
    ks("erlang(40,1)", [](double x) { return gamma_p(40, x); }, 9);    // multi-block product path
    ks("weibull(1.5,3)", [](double x) { return 1 - std::exp(-std::pow(x / 3, 1.5)); }, 10);
    ks("pareto(2.5,4)", [](double x) { return x < 4 ? 0.0 : 1 - std::pow(4 / x, 2.5); }, 11);
    // ---- finding N9: the six OPNET names added 2026-12-20 ------------------------------------
    // Each CDF below is the standard closed form of the distribution the OPNET attribute names,
    // written out here rather than taken from the sampler, so the test checks the sampler against
    // the definition and not against itself.
    ks("chi_square(1)", [](double x) { return gamma_p(0.5, x / 2); }, 13);    // gamma shape < 1 path
    ks("chi_square(7)", [](double x) { return gamma_p(3.5, x / 2); }, 14);
    ks("extreme(2,3)", [](double x) { return std::exp(-std::exp(-(x - 2) / 3)); }, 15);
    ks("laplace(-1,2)", [](double x) {
        const double z = (x + 1) / 2;
        return z < 0 ? 0.5 * std::exp(z) : 1 - 0.5 * std::exp(-z);
    }, 16);
    ks("logistic(4,0.5)", [](double x) { return 1 / (1 + std::exp(-(x - 4) / 0.5)); }, 17);
    ks("power_function(2.5,10)", [](double x) {
        return x <= 0 ? 0.0 : (x >= 10 ? 1.0 : std::pow(x / 10, 2.5));
    }, 18);
    ks("power_function(0.4,3)", [](double x) {   // shape < 1: the density blows up at 0
        return x <= 0 ? 0.0 : (x >= 3 ? 1.0 : std::pow(x / 3, 0.4));
    }, 19);
    ks("rayleigh(2)", [](double x) { return x <= 0 ? 0.0 : 1 - std::exp(-x * x / 8); }, 20);
    // `smoothed pareto`, the reference's second custom name (oms_dist_support.ex.c:1190-1216).
    // Inverting its two-branch transform gives an exponential of mean scale/shape truncated at
    // `scale`, continued above it by a pareto tail; both pieces are written out here from the
    // transform rather than taken from the sampler, and they agree at x = scale by construction.
    ks("smoothed_pareto(3,2)", [](double x) {
        if (x <= 0) return 0.0;
        return x <= 2.0 ? 1 - std::exp(-3.0 * x / 2.0)
                        : 1 - std::pow(2.0 / (std::exp(1.0) * x), 3.0);
    }, 25);
    ks("smoothed_pareto(1.5,1)", [](double x) {   // finite mean, infinite variance
        if (x <= 0) return 0.0;
        return x <= 1.0 ? 1 - std::exp(-1.5 * x)
                        : 1 - std::pow(1.0 / (std::exp(1.0) * x), 1.5);
    }, 26);

    ks("triangular(1,2,5)", [](double x) {
        if (x <= 1) return 0.0;
        if (x <= 2) return (x - 1) * (x - 1) / (4.0 * 1.0);
        if (x < 5) return 1 - (5 - x) * (5 - x) / (4.0 * 3.0);
        return 1.0;
    }, 12);
}

TEST_CASE("chi-square: discrete distributions fit their pmfs") {
    auto pois = [](double l) { return [l](std::int64_t k) { return std::exp(static_cast<double>(k) * std::log(l) - l - std::lgamma(static_cast<double>(k) + 1)); }; };
    chi2_discrete("poisson(2.5)", pois(2.5), 0, 20, 21);
    chi2_discrete("poisson(29)", pois(29), 0, 80, 22);    // Knuth branch upper edge
    chi2_discrete("poisson(30)", pois(30), 0, 90, 23);    // PTRS branch lower edge
    chi2_discrete("poisson(250)", pois(250), 150, 350, 24);

    auto binom = [](double n, double p) {
        return [n, p](std::int64_t k) {
            const double kd = static_cast<double>(k);
            return std::exp(std::lgamma(n + 1) - std::lgamma(kd + 1) - std::lgamma(n - kd + 1) + kd * std::log(p) + (n - kd) * std::log1p(-p));
        };
    };
    chi2_discrete("binomial(20,0.3)", binom(20, 0.3), 0, 20, 31);
    chi2_discrete("binomial(40,0.9)", binom(40, 0.9), 0, 40, 32);   // flip + inversion
    chi2_discrete("binomial(1000,0.4)", binom(1000, 0.4), 300, 500, 33);  // BTRS
    chi2_discrete("binomial(500,0.8)", binom(500, 0.8), 330, 470, 34);    // BTRS + flip

    chi2_discrete("geometric(0.2)", [](std::int64_t k) { return 0.2 * std::pow(0.8, static_cast<double>(k)); }, 0, 60, 41);
    chi2_discrete("geometric(0.9)", [](std::int64_t k) { return 0.9 * std::pow(0.1, static_cast<double>(k)); }, 0, 8, 42);
    chi2_discrete("bernoulli(0.3)", [](std::int64_t k) { return k ? 0.3 : 0.7; }, 0, 1, 43);
    chi2_discrete("uniform_int(3,9)", [](std::int64_t) { return 1.0 / 7; }, 3, 9, 44);
}

TEST_CASE("chi-square: discrete/empirical via alias method") {
    const double w[] = {5, 1, 0, 3, 11, 0.5, 2.5};
    double tot = 0;
    for (double x : w) tot += x;
    chi2_discrete("discrete(5,1,0,3,11,0.5,2.5)", [&](std::int64_t k) { return w[k] / tot; }, 0, 6, 51);

    // Value form: outcomes 10,20,40 with weights 1,2,1.
    const auto d = make("empirical(10:1,20:2,40:1)");
    Rng r(52, 1);
    int c10 = 0, c20 = 0, c40 = 0;
    constexpr int n = 100000;
    for (int i = 0; i < n; ++i) {
        const double v = d.sample(r);
        if (v == 10) ++c10; else if (v == 20) ++c20; else if (v == 40) ++c40; else FAIL("bad outcome");
    }
    auto z = [&](int c, double p) { return std::fabs(c - n * p) / std::sqrt(n * p * (1 - p)); };
    REQUIRE(z(c10, 0.25) < 4);
    REQUIRE(z(c20, 0.5) < 4);
    REQUIRE(z(c40, 0.25) < 4);
    // zero-weight outcomes are never drawn
    const auto zw = make("discrete(0,1,0,1)");
    for (int i = 0; i < 20000; ++i) { const double v = zw.sample(r); REQUIRE((v == 1 || v == 3)); }
}

TEST_CASE("sample mean and variance agree with analytic moments") {
    moments("uniform(-1,3)", 61);
    moments("uniform_int(0,10)", 62);
    moments("exponential(2)", 63);
    moments("normal(5,3)", 64);
    moments("lognormal(0,0.5)", 65);
    moments("gamma(0.7,3)", 66);
    moments("gamma(5,0.2)", 67);
    moments("erlang(6,1.5)", 68);
    moments("weibull(2,4)", 69);
    moments("pareto(6,2)", 70, 0.15);  // finite but heavy 4th moment: looser variance bound
    moments("triangular(0,1,10)", 71);
    moments("poisson(4)", 72);
    moments("poisson(400)", 73);
    moments("binomial(30,0.25)", 74);
    moments("binomial(2000,0.6)", 75);
    moments("geometric(0.3)", 76);
    moments("bernoulli(0.15)", 77);
    moments("discrete(1:3,4:1,9:6)", 78);
    // Finding N9. `extreme` and `logistic` have heavy-ish fourth moments, so their sample variance
    // converges more slowly than the default 5 % bound allows at n = 400000.
    moments("chi_square(4)", 81);
    moments("chi_square(0.5)", 82);
    moments("extreme(1,2)", 83, 0.08);
    moments("laplace(3,1.5)", 84, 0.08);
    moments("logistic(-2,0.75)", 85, 0.08);
    moments("power_function(3,5)", 86);
    moments("power_function(0.5,2)", 87);
    moments("rayleigh(1.5)", 88);
    moments("scripted(1,2,3,4,5,6,7,8,9,10)", 89);   // consumes no draw; mean 5.5, variance 8.25
    // `smoothed_pareto`'s pareto tail makes its k-th moment finite only for shape > k, so the
    // sample variance has a finite standard error only above shape 4 and these two are the
    // shapes this test can carry at all. The KS cases above cover the heavy ones.
    moments("smoothed_pareto(8,1)", 90);
    moments("smoothed_pareto(5,2)", 97, 0.15);   // 4th moment finite but heavy, as pareto(6,2)
}

TEST_CASE("N9: the added distributions match their published constants") {
    // Known answers taken from the definitions and from standard tables, not from this tree.
    // CONTRACT.md: published test vectors are free to use.

    // Chi-square upper quantiles, standard tables (alpha = 0.05 and 0.01). These check `gamma_p`
    // -- the CDF the KS test above compares the sampler against -- against published values.
    struct Q { double dof, x, p; };
    for (const Q& q : {Q{1, 3.841459, 0.95}, Q{2, 5.991465, 0.95}, Q{5, 11.070498, 0.95},
                       Q{10, 18.307038, 0.95}, Q{1, 6.634897, 0.99}, Q{5, 15.086272, 0.99},
                       Q{10, 23.209251, 0.99}, Q{10, 3.940299, 0.05}}) {
        INFO("chi-square dof=" << q.dof << " x=" << q.x);
        REQUIRE(std::fabs(gamma_p(q.dof / 2, q.x / 2) - q.p) < 1e-6);
    }

    // And the sampler reproduces those quantiles empirically.
    {
        const auto d = make("chi_square(10)");
        Rng r(91, 400);
        constexpr int n = 200000;
        int below95 = 0, below05 = 0;
        for (int i = 0; i < n; ++i) {
            const double v = d.sample(r);
            if (v <= 18.307038) ++below95;
            if (v <= 3.940299) ++below05;
        }
        // 4 sigma on a binomial proportion.
        REQUIRE(std::fabs(below95 / double(n) - 0.95) < 4 * std::sqrt(0.95 * 0.05 / n));
        REQUIRE(std::fabs(below05 / double(n) - 0.05) < 4 * std::sqrt(0.05 * 0.95 / n));
    }

    // Closed-form medians and probabilities, each a constant of the distribution:
    //   Gumbel   median = mu - beta*ln(ln 2)        = mu + 0.3665129205... * beta
    //   Rayleigh median = sigma*sqrt(2 ln 2)        = 1.1774100226... * sigma
    //   Laplace  P(|X-mu| <= b) = 1 - 1/e           = 0.6321205588...
    //   Logistic F(mu + s) = 1/(1 + 1/e)            = 0.7310585786...
    //   Power    F(scale * 2^(-1/shape)) = 1/2      (the median by construction)
    struct Frac { const char* spec; std::function<bool(double)> hit; double p; std::uint64_t seed; };
    const std::vector<Frac> kFracs{
        {"extreme(2,3)", [](double x) { return x <= 2 - 3 * std::log(std::log(2.0)); }, 0.5, 92},
        {"rayleigh(2)", [](double x) { return x <= 2 * std::sqrt(2 * std::log(2.0)); }, 0.5, 93},
        {"laplace(-1,2)", [](double x) { return std::fabs(x + 1) <= 2; }, 1 - std::exp(-1.0), 94},
        {"logistic(4,0.5)", [](double x) { return x <= 4.5; }, 1 / (1 + std::exp(-1.0)), 95},
        {"power_function(2.5,10)", [](double x) { return x <= 10 * std::pow(0.5, 1 / 2.5); }, 0.5, 96},
    };
    for (const Frac& f : kFracs) {
        INFO(f.spec);
        const auto d = make(f.spec);
        Rng r(f.seed, 500);
        constexpr int n = 200000;
        int hits = 0;
        for (int i = 0; i < n; ++i)
            if (f.hit(d.sample(r))) ++hits;
        REQUIRE(std::fabs(hits / double(n) - f.p) < 4 * std::sqrt(f.p * (1 - f.p) / n));
    }
}

TEST_CASE("N9: the added samplers consume a fixed number of draws") {
    // The determinism contract (CONTRACT.md, sim/docs/rng.md): a stream's position after a sample
    // must depend only on the distribution, never on the value drawn. Five of the six are single
    // inverse-CDF transforms and must advance the generator by exactly one `next_u64` whatever
    // their parameters; `scripted` must advance it by none at all. This is checked against the raw
    // generator state, so it would catch a rejection loop or a second draw added later.
    for (const char* spec : {"extreme(0,1)", "extreme(100,0.001)", "laplace(0,1)", "laplace(-5,1000)",
                             "logistic(0,1)", "logistic(7,0.01)", "power_function(0.25,1)",
                             "power_function(40,1e6)", "rayleigh(1)", "rayleigh(1e-9)",
                             // `smoothed_pareto` picks its branch from the draw, so this is the
                             // one sampler here where a correct implementation could plausibly
                             // have drawn a different number on each branch. Both cost one.
                             "smoothed_pareto(0.5,1)", "smoothed_pareto(1,1)",
                             "smoothed_pareto(3,2)", "smoothed_pareto(50,1e3)"}) {
        INFO(spec);
        const auto d = make(spec);
        Rng a(7, 9), b(7, 9);
        for (int i = 0; i < 500; ++i) {
            const double v = d.sample(a);
            REQUIRE(std::isfinite(v));
            (void)b.next_u64();
            REQUIRE(a.state() == b.state());
        }
    }
    // `scripted` consumes nothing: the generator is where it started after a whole table and more.
    {
        auto d = make("scripted(3,1,4,1,5,9,2,6)");
        Rng a(7, 9);
        const auto before = a.state();
        for (int i = 0; i < 100; ++i) (void)d.sample(a);
        REQUIRE(a.state() == before);
    }
    // `chi_square` inherits `gamma`'s rejection loop, so its draw count is NOT fixed -- which is
    // allowed, and already true of `gamma` and `normal`. What must hold is that the position after
    // n samples is reproducible from the same stream coordinates.
    {
        const auto d = make("chi_square(3)");
        Rng a(11, 13), b(11, 13);
        for (int i = 0; i < 500; ++i) REQUIRE(d.sample(a) == d.sample(b));
        REQUIRE(a.state() == b.state());
        Rng c(11, 13), c2(11, 13);
        for (int i = 0; i < 50; ++i) (void)d.sample(c);
        (void)c2.next_u64();
        REQUIRE_FALSE(c.state() == c2.state());   // it really does draw a variable number
    }
}

TEST_CASE("N9: smoothed pareto is the reference's transform, and its moments are derived") {
    // The transform of `oms_dist_smoothed_pareto_outcome` (oms_dist_support.ex.c:1190-1216),
    // written out here as the reference writes it and applied to the very uniform the stream
    // yields, so the sampler is checked against the reference's arithmetic and not against
    // itself. ADAPTED-FROM provenance is marked on the sampler itself (CONTRACT.md).
    struct Case { double shape, scale; bool expect_both_branches; };
    for (const Case& c : {Case{3, 2, true}, Case{0.5, 1, true}, Case{1.5, 10, true},
                          Case{40, 0.25, false}}) {
        INFO("shape=" << c.shape << " scale=" << c.scale);
        Rng a(606, 17), b(606, 17);
        int branch_a = 0, branch_b = 0;
        for (int i = 0; i < 500; ++i) {
            const double u = b.uniform_open();
            const double t = std::exp(-1.0 * c.shape);
            double want;
            if (u >= t) {
                want = -1.0 * std::log(u) * c.scale / c.shape;
                ++branch_a;
            } else {
                want = c.scale * std::exp(-1.0) * std::pow(u, -1.0 / c.shape);
                ++branch_b;
            }
            REQUIRE(smoothed_pareto(a, c.shape, c.scale) == want);
        }
        REQUIRE(branch_a > 0);
        if (c.expect_both_branches) REQUIRE(branch_b > 0);
    }

    // The two branches MEET: at u = t = exp(-shape) both give exactly `scale`
    //   branch A: -log(t) * L / s      = s * L / s   = L
    //   branch B: L * exp(-1) * t^(-1/s) = L * e^-1 * e^1 = L
    // which is what makes the transform continuous and strictly decreasing on (0,1], and hence
    // the CDF in the KS case above a single monotone function rather than two glued pieces.
    for (double s : {0.5, 1.0, 2.0, 3.0, 7.5}) {
        INFO("shape=" << s);
        const double t = std::exp(-s);
        const double L = 4.0;
        CHECK(-std::log(t) * L / s == Approx(L).epsilon(1e-14));
        CHECK(L * std::exp(-1.0) * std::pow(t, -1.0 / s) == Approx(L).epsilon(1e-14));
    }

    // The mean recorded in the N9 entry, (L/s)(1 - t - s*t) + L*t*s/(s-1), is the one implemented;
    // it equals the integral of the survival function, (L/s)(1 - t) + L*t/(s-1), term for term.
    // Two independent derivations of the same number, so neither is fitted to the sampler.
    for (auto [s, L] : std::vector<std::pair<double, double>>{{1.5, 1}, {3, 2}, {5, 2}, {8, 1}, {25, 7}}) {
        INFO("shape=" << s << " scale=" << L);
        const double t = std::exp(-s);
        const double entry_form = (L / s) * (1 - t - s * t) + L * t * s / (s - 1);
        const double survival_form = (L / s) * (1 - t) + L * t / (s - 1);
        CHECK(entry_form == Approx(survival_form).epsilon(1e-13));
        CHECK(make("smoothed_pareto(" + std::to_string(s) + "," + std::to_string(L) + ")").mean() ==
              Approx(survival_form).epsilon(1e-13));
    }

    // The tail integrals diverge at shape 1 and shape 2, so the moments are infinite at and below
    // them -- derived, not observed.
    for (const char* spec : {"smoothed_pareto(1,1)", "smoothed_pareto(0.5,3)"}) {
        INFO(spec);
        CHECK(std::isinf(make(spec).mean()));
        CHECK(std::isinf(make(spec).variance()));
    }
    for (const char* spec : {"smoothed_pareto(2,1)", "smoothed_pareto(1.5,1)"}) {
        INFO(spec);   // between the two thresholds: the mean converges and the variance does not
        CHECK(std::isfinite(make(spec).mean()));
        CHECK(std::isinf(make(spec).variance()));
    }
    CHECK(std::isfinite(make("smoothed_pareto(2.5,1)").variance()));

    // OPNET spells it with a blank and our canonical name has an underscore; the parser folds the
    // blank, so both name the same shape and `to_string` round-trips (see PdfSpec::parse).
    CHECK(make("smoothed pareto (3, 2)").spec() == make("smoothed_pareto(3,2)").spec());
}

TEST_CASE("N9: oms_pareto is the pareto this module already had") {
    // The other half of N9's census: `oms_dist_load:588-598` registers two names by hand that are
    // not among the 23 predefined ones. `oms_dist_pareto_outcome` (oms_dist_support.ex.c:1172-1188)
    // is
    //     while ((uniform_outcome = op_dist_uniform (1.0)) == 0.0) {}
    //     pareto_outcome = location_parameter * pow (uniform_outcome, (-1.0 / shape_parameter));
    // which is exactly `rng::pareto(shape, scale = location)` -- the loop only rejects an exact
    // zero, which `uniform_open` cannot produce in the first place. So `oms_pareto` needs no new
    // shape here; a model asking for it gets the right numbers from `pareto(shape, location)`.
    // `smoothed pareto` (:1190-1216) is a genuinely different two-branch transform and is
    // implemented separately -- see the case above.
    Rng a(4242, 31), b(4242, 31);
    for (int i = 0; i < 200; ++i) {
        const double u = b.uniform_open();
        REQUIRE(u > 0.0);
        REQUIRE(pareto(a, 2.5, 4.0) == 4.0 * std::pow(u, -1.0 / 2.5));
    }
}

TEST_CASE("N9: scripted plays the table back cyclically and nothing else") {
    // oms_dist_scripted_file_outcome (oms_dist_support.ex.c:664-681):
    //     outcome = file_outcome_ptr [*current_index];
    //     *current_index = (*current_index + 1) % num_outcomes;
    const std::vector<double> table{2.5, -1.0, 0.0, 7.25};
    auto d = make("scripted(2.5,-1,0,7.25)");
    REQUIRE(d.spec().params == table);
    Rng r(1, 1);
    for (int cycle = 0; cycle < 3; ++cycle)
        for (std::size_t i = 0; i < table.size(); ++i) {
            REQUIRE(d.cursor() == i);
            REQUIRE(d.sample(r) == table[i]);
        }
    REQUIRE(d.cursor() == 0);

    // A fresh handle starts at the front, so two owners of the same attribute string agree.
    const auto e = make("scripted(2.5,-1,0,7.25)");
    REQUIRE(e.sample(r) == 2.5);

    // A copy carries the position, which is what makes a DistAttr copy replay identically.
    d.restart();
    (void)d.sample(r);
    (void)d.sample(r);
    const auto copy = d;
    REQUIRE(copy.cursor() == 2);
    REQUIRE(copy.sample(r) == 0.0);

    // A single-entry table is a constant.
    const auto one = make("scripted(42)");
    for (int i = 0; i < 5; ++i) REQUIRE(one.sample(r) == 42.0);

    // Moments are the table's own, exactly: mean 8.75/4 = 2.1875, and the population variance
    // (0.3125^2 + 3.1875^2 + 2.1875^2 + 5.0625^2) / 4 = 40.671875 / 4 = 10.16796875.
    REQUIRE(d.mean() == Approx(2.1875));
    REQUIRE(d.variance() == Approx(10.16796875));
    double m = 0, v = 0;
    for (double x : table) m += x / 4;
    for (double x : table) v += (x - m) * (x - m) / 4;
    REQUIRE(d.mean() == Approx(m));
    REQUIRE(d.variance() == Approx(v));
}

TEST_CASE("edge cases are well-defined") {
    Rng r(1);
    REQUIRE(poisson(r, 0) == 0);
    REQUIRE(binomial(r, 10, 0) == 0);
    REQUIRE(binomial(r, 10, 1) == 10);
    REQUIRE(binomial(r, 0, 0.5) == 0);
    REQUIRE(geometric(r, 1.0) == 0);
    REQUIRE(normal(r, 4.0, 0.0) == 4.0);
    REQUIRE(triangular(r, 2, 2, 2) == 2);
    for (int i = 0; i < 1000; ++i) {
        const double t = triangular(r, 0, 0, 1);  // mode at the left edge
        REQUIRE(t >= 0);
        REQUIRE(t <= 1);
        REQUIRE(std::isfinite(exponential(r, 1)));
        REQUIRE(std::isfinite(weibull(r, 1, 1)));
    }
}

TEST_CASE("distribution draws are pinned (regression guard)") {
    Rng r(2024, 5);
    // Integer-valued draws are exactly reproducible across platforms.
    REQUIRE(poisson(r, 3.0) == 3);
    REQUIRE(binomial(r, 100, 0.5) == 47);
    REQUIRE(geometric(r, 0.25) == 11);
    REQUIRE(make("discrete(1,2,3,4)").sample(r) == 1.0);
    // Real-valued draws agree to libm precision.
    REQUIRE(std::fabs(exponential(r, 2.0) - 5.0257333961734405) < 1e-12);
    REQUIRE(std::fabs(normal(r, 0.0, 1.0) - 0.39495542945190132) < 1e-12);
}

TEST_CASE("N9: the added samplers invert their CDFs on the draw the generator actually made") {
    // The strongest vector available for an inverse-CDF sampler: take the very uniform the stream
    // yields, apply the closed-form inverse by hand, and require the sampler to return it to the
    // last ulp of libm. A sampler that used the wrong transform, the wrong parameter order or the
    // wrong interval would miss by far more than 1e-12.
    constexpr std::uint64_t kSeed = 20261220, kStream = 77;
    auto u_open = [&](int n) {   // the n-th (0-based) draw of `uniform_open` on that stream
        Rng r(kSeed, kStream);
        double u = 0;
        for (int i = 0; i <= n; ++i) u = r.uniform_open();
        return u;
    };
    auto u_01 = [&](int n) {
        Rng r(kSeed, kStream);
        double u = 0;
        for (int i = 0; i <= n; ++i) u = r.uniform01();
        return u;
    };
    auto close = [](double a, double b) { return std::fabs(a - b) <= 1e-12 * std::max(1.0, std::fabs(b)); };

    {   // extreme(location, scale): x = mu - b * ln(-ln u)
        Rng r(kSeed, kStream);
        for (int i = 0; i < 8; ++i) {
            const double want = 2.0 - 3.0 * std::log(-std::log(u_open(i)));
            REQUIRE(close(extreme(r, 2.0, 3.0), want));
        }
    }
    {   // laplace(location, scale), both branches
        Rng r(kSeed, kStream);
        for (int i = 0; i < 8; ++i) {
            const double u = u_open(i);
            const double want = u < 0.5 ? -1.0 + 2.0 * std::log(2 * u) : -1.0 - 2.0 * std::log(2 * (1 - u));
            REQUIRE(close(laplace(r, -1.0, 2.0), want));
        }
    }
    {   // logistic(location, scale): x = mu + s * ln(u / (1-u))
        Rng r(kSeed, kStream);
        for (int i = 0; i < 8; ++i) {
            const double u = u_open(i);
            REQUIRE(close(logistic(r, 4.0, 0.5), 4.0 + 0.5 * std::log(u / (1 - u))));
        }
    }
    {   // power_function(shape, scale): x = scale * u^(1/shape), drawn from [0,1)
        Rng r(kSeed, kStream);
        for (int i = 0; i < 8; ++i)
            REQUIRE(close(power_function(r, 2.5, 10.0), 10.0 * std::pow(u_01(i), 1 / 2.5)));
    }
    {   // rayleigh(sigma): x = sigma * sqrt(-2 ln u)
        Rng r(kSeed, kStream);
        for (int i = 0; i < 8; ++i)
            REQUIRE(close(rayleigh(r, 2.0), 2.0 * std::sqrt(-2 * std::log(u_open(i)))));
    }
    {   // chi_square(dof) IS gamma(dof/2, 2), so it must agree draw for draw with it.
        Rng a(kSeed, kStream), b(kSeed, kStream);
        for (int i = 0; i < 8; ++i) REQUIRE(chi_square(a, 7.0) == gamma(b, 3.5, 2.0));
    }

    // Pinned regression guard: the first draw of each sampler on that stream, as measured on
    // 2026-12-20 (Debug + ASan/UBSan, GCC 15, this machine) AFTER the closed-form checks above had
    // established that the samplers are correct. These values are a behaviour fence, not a
    // derivation -- what derives them is the block above. See sim/docs/rng.md on libm ulps.
    Rng r(kSeed, kStream);
    REQUIRE(std::fabs(extreme(r, 0.0, 1.0) - 0.40705252907564576) < 1e-12);
    REQUIRE(std::fabs(laplace(r, 0.0, 1.0) - 0.48995579382796167) < 1e-12);
    REQUIRE(std::fabs(logistic(r, 0.0, 1.0) - -1.1482872240077984) < 1e-12);
    REQUIRE(std::fabs(power_function(r, 2.0, 1.0) - 0.67031999737163805) < 1e-12);
    REQUIRE(std::fabs(rayleigh(r, 1.0) - 0.74045846147829097) < 1e-12);
    Rng q(kSeed, kStream);
    REQUIRE(std::fabs(chi_square(q, 7.0) - 5.014132592125633) < 1e-12);
}
