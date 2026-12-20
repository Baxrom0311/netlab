#include <catch2/catch_test_macros.hpp>
#include <cmath>

#include "netlab/rng/pdf_spec.hpp"

using namespace netlab::rng;

TEST_CASE("PdfSpec parses and round-trips") {
    auto s = PdfSpec::parse("  Exponential( 0.5 ) ");
    REQUIRE(s);
    REQUIRE(s->name == "exponential");
    REQUIRE(s->params == std::vector<double>{0.5});
    REQUIRE(s->to_string() == "exponential(0.5)");
    for (const char* t : {"constant(3)", "uniform(0,1)", "normal(-1.5,2)", "triangular(0,1,4)",
                          "discrete(1:0.25,5:0.75)", "discrete(1,2,3)", "pareto(1.5,100)"}) {
        auto p = PdfSpec::parse(t);
        REQUIRE(p);
        auto q = PdfSpec::parse(p->to_string());
        REQUIRE(q);
        REQUIRE(*p == *q);
    }
    REQUIRE(PdfSpec::parse("empirical(1:1,2:1)")->name == "discrete");
}

TEST_CASE("N9: the added names parse, round-trip and fold OPNET's spelling") {
    for (const char* t : {"chi_square(4)", "extreme(0,1)", "laplace(-2,3)", "logistic(1,0.5)",
                          "power_function(2,10)", "rayleigh(1.5)", "smoothed_pareto(3,2)",
                          "scripted(1,2,3)", "scripted(7)"}) {
        auto p = PdfSpec::parse(t);
        REQUIRE(p);
        REQUIRE(p->to_string() == t);              // canonical already
        auto q = PdfSpec::parse(p->to_string());
        REQUIRE(q);
        REQUIRE(*p == *q);
        REQUIRE(Distribution::create(*p));
    }
    // OPNET spells it with a blank: `power function (shape, scale)`. Internal blanks fold to '_',
    // so the two spellings name one shape and the canonical text is the folded one.
    auto sp = PdfSpec::parse("Power Function (2, 10)");
    REQUIRE(sp);
    REQUIRE(sp->name == "power_function");
    REQUIRE(sp->to_string() == "power_function(2,10)");
    REQUIRE(*sp == *PdfSpec::parse("power_function(2,10)"));
    // `smoothed pareto` is the other two-word name, and the only other one in either table.
    auto smp = PdfSpec::parse("Smoothed Pareto (3, 2)");
    REQUIRE(smp);
    REQUIRE(smp->name == "smoothed_pareto");
    REQUIRE(smp->to_string() == "smoothed_pareto(3,2)");
    REQUIRE(*smp == *PdfSpec::parse("smoothed_pareto(3,2)"));
    // Case folding reaches the new names too.
    REQUIRE(PdfSpec::parse("CHI_SQUARE(3)")->name == "chi_square");
}

TEST_CASE("N9: the added names validate their parameters") {
    for (const char* t : {"chi_square(0)", "chi_square(-1)", "chi_square(1,2)", "chi_square()",
                          "extreme(0,0)", "extreme(0,-1)", "extreme(1)", "laplace(1,-1)",
                          "logistic(0,0)", "power_function(0,1)", "power_function(1,0)",
                          "power_function(-1,1)", "rayleigh(0)", "rayleigh(-2)", "rayleigh(1,2)",
                          "scripted()", "scripted(1:2)", "power function(0,1)",
                          "smoothed_pareto(0,1)", "smoothed_pareto(1,0)", "smoothed_pareto(-1,1)",
                          "smoothed_pareto(3)", "smoothed pareto(2,0)"}) {
        INFO(t);
        REQUIRE_FALSE(Distribution::parse(t).has_value());
    }
    // A location may be zero or negative for all three location-scale forms; only the scale may not.
    REQUIRE(Distribution::parse("extreme(-5,0.25)"));
    REQUIRE(Distribution::parse("laplace(0,1e9)"));
    REQUIRE(Distribution::parse("logistic(-1e6,1e-6)"));
    // scripted's table may hold negatives, zeroes and repeats; it is a table, not a weight list.
    REQUIRE(Distribution::parse("scripted(0,0,-3,2,2)"));
}

TEST_CASE("N9: analytic moments of the added distributions") {
    auto mean_of = [](const char* t) { return Distribution::parse(t)->mean(); };
    auto var_of = [](const char* t) { return Distribution::parse(t)->variance(); };
    const double pi = std::acos(-1.0);
    const double egamma = 0.57721566490153286;   // Euler-Mascheroni, published constant

    REQUIRE(mean_of("chi_square(7)") == 7.0);            // mean = dof
    REQUIRE(var_of("chi_square(7)") == 14.0);            // variance = 2*dof
    REQUIRE(std::fabs(mean_of("extreme(2,3)") - (2 + 3 * egamma)) < 1e-12);
    REQUIRE(std::fabs(var_of("extreme(2,3)") - pi * pi * 9 / 6) < 1e-12);
    REQUIRE(mean_of("laplace(-1,2)") == -1.0);
    REQUIRE(var_of("laplace(-1,2)") == 8.0);             // 2*b^2
    REQUIRE(mean_of("logistic(4,0.5)") == 4.0);
    REQUIRE(std::fabs(var_of("logistic(4,0.5)") - pi * pi * 0.25 / 3) < 1e-12);
    // power function(shape a, scale b): mean = a*b/(a+1), variance = a*b^2/((a+2)(a+1)^2)
    REQUIRE(std::fabs(mean_of("power_function(2.5,10)") - 10 * 2.5 / 3.5) < 1e-12);
    REQUIRE(std::fabs(var_of("power_function(2.5,10)") - 100 * 2.5 / (4.5 * 3.5 * 3.5)) < 1e-12);
    // rayleigh(sigma): mean = sigma*sqrt(pi/2), variance = (2 - pi/2)*sigma^2
    REQUIRE(std::fabs(mean_of("rayleigh(2)") - 2 * std::sqrt(pi / 2)) < 1e-12);
    REQUIRE(std::fabs(var_of("rayleigh(2)") - (2 - pi / 2) * 4) < 1e-12);
    // smoothed pareto(shape s, scale L), t = exp(-s): mean = (L/s)(1 - t) + L*t/(s-1) for s > 1,
    // E[X^2] = 2(L/s)^2(1 - t - s*t) + 2*L^2*t/(s-2) for s > 2; both infinite below. Derived from
    // the reference's transform for finding N9 and recorded in the entry; the equality of the
    // two algebraic forms of the mean is asserted in netlab_rng_tests' own case.
    {
        const double s = 3.0, L = 2.0, tt = std::exp(-s);
        const double m = (L / s) * (1 - tt) + L * tt / (s - 1);
        const double m2 = 2 * (L / s) * (L / s) * (1 - tt - s * tt) + 2 * L * L * tt / (s - 2);
        REQUIRE(std::fabs(mean_of("smoothed_pareto(3,2)") - m) < 1e-12);
        REQUIRE(std::fabs(var_of("smoothed_pareto(3,2)") - (m2 - m * m)) < 1e-12);
    }
    REQUIRE(std::isinf(mean_of("smoothed_pareto(1,5)")));
    REQUIRE(std::isinf(var_of("smoothed_pareto(2,5)")));
}

TEST_CASE("PdfSpec rejects malformed text") {
    for (const char* t : {"", "exponential", "exponential(", "exponential 0.5)", "normal(1,)", "normal(a,1)",
                          "normal(1 2)", "uniform(1:2,3:4)", "discrete(1:2,3)", "constant(nan)"})
        REQUIRE_FALSE(PdfSpec::parse(t));
}

TEST_CASE("Distribution validates parameters") {
    for (const char* t : {"bogus(1)", "exponential(0)", "exponential(1,2)", "exponential()", "uniform(2,1)",
                          "normal(0,-1)", "gamma(0,1)", "erlang(1.5,1)", "erlang(0,1)", "triangular(0,5,4)",
                          "poisson(-1)", "binomial(10,1.5)", "binomial(2.5,0.5)", "geometric(0)", "bernoulli(2)",
                          "discrete(0,0)", "discrete(1,-1)", "discrete()", "uniform_int(1.5,3)"})
        REQUIRE_FALSE(Distribution::parse(t));
    REQUIRE(Distribution::parse("exponential(0.5)"));
    REQUIRE(Distribution::parse("geometric(1)"));
}

TEST_CASE("Distribution sampling is reproducible and matches analytic moments") {
    auto d = Distribution::parse("erlang(3,2)");
    REQUIRE(d);
    REQUIRE(d->mean() == 6.0);
    REQUIRE(d->variance() == 12.0);
    Rng a(1, 2), b(1, 2);
    for (int i = 0; i < 100; ++i) REQUIRE(d->sample(a) == d->sample(b));

    auto c = Distribution::parse("constant(7)");
    REQUIRE(c->sample(a) == 7.0);
    REQUIRE(c->variance() == 0.0);

    auto disc = Distribution::parse("discrete(10:1,20:3)");
    REQUIRE(disc->mean() == 17.5);
    REQUIRE(std::fabs(disc->variance() - 18.75) < 1e-12);

    REQUIRE(std::isinf(Distribution::parse("pareto(1,1)")->mean()));
    REQUIRE(std::isinf(Distribution::parse("pareto(2,1)")->variance()));
}
