// KP layer: context rules, distributions, utilities, attributes, topology, packet fields, ICIs,
// subqueue KPs, results output.
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "netlab/results/reader.hpp"
#include "testnet.hpp"

using namespace netlab;
using namespace netlab::process;
using namespace netlab::process::kp;
using namespace netlab::process::testing;
using Catch::Approx;

TEST_CASE("KPs outside an invocation report NoContext; unimplemented ones say so") {
    CHECK(!op_kp_in_context());
    CHECK(op_kp_module() == nullptr);
    CHECK(op_sim_time().error() == KpError::NoContext);
    CHECK(op_id_self().error() == KpError::NoContext);
    CHECK(op_pk_create(8).error() == KpError::NoContext);
    CHECK(op_intrpt_type().error() == KpError::NoContext);
    CHECK(op_stat_reg("A.B", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL).error() == KpError::NoContext);
    CHECK(op_pro_self().error() == KpError::NoContext);
    CHECK(op_apptrack_create().error() == KpError::Unimplemented);
    CHECK(op_stat_obj_reg(0, "A.B", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL).error() == KpError::NoContext);
    CHECK(op_ima_obj_command(0, "abort").error() == KpError::NoContext);
    // The External System Interface is refused by name (issue #249): all seven, the interrupt-side
    // accessor included, and the same answer with or without a context -- there is no state in
    // which one of them does something.
    CHECK(op_esys_interface_value_get().error() == KpError::Unimplemented);
    CHECK(op_esys_interface_value_set().error() == KpError::Unimplemented);
    CHECK(op_esys_interface_array_get().error() == KpError::Unimplemented);
    CHECK(op_esys_interface_array_set().error() == KpError::Unimplemented);
    CHECK(op_esys_interface_vector_get().error() == KpError::Unimplemented);
    CHECK(op_esys_interface_vector_set().error() == KpError::Unimplemented);
    CHECK(op_intrpt_esys_interface().error() == KpError::Unimplemented);
    // op_prg_gdf_read and the op_dist_qwait_* family are no longer unimplemented, and neither
    // needs a KP context: the kernel's prim_dist_qwait_estimate takes no OP_SIM_CONTEXT argument
    // (dist_prim_prototypes.h:44-51) and the gdf read is a file read. They are exercised below.
    CHECK(op_prg_gdf_read("/nonexistent/no.gdf").error() == KpError::NotFound);
    CHECK(!op_sim_debug());
}

TEST_CASE("op_dist_load maps OPNET names and argument order onto rng distributions") {
    auto n = *op_dist_load("normal", 3.0, 4.0);  // variance 4 -> stddev 2
    CHECK(n.spec().name == "normal");
    CHECK(n.spec().params == std::vector<double>{3.0, 2.0});
    CHECK(n.mean() == Approx(3.0));
    CHECK(n.variance() == Approx(4.0));
    // OPNET's lognormal arguments are the mean and variance OF THE OUTCOME, and
    // oms_dist_support.ex.c:1087-1103 converts them into the underlying normal's parameters. These
    // assertions are on mean() and variance(), which `rng` computes for the outcome -- so they
    // check the thing the reference's arguments name, not an arithmetic restatement of the
    // conversion. Until 2026-12-18 the pair was passed through unconverted (finding N1) and
    // lognormal(1, 1) had an outcome mean of 4.48169.
    auto ln = *op_dist_load("lognormal", 1.0, 1.0);
    CHECK(ln.spec().name == "lognormal");
    CHECK(ln.mean() == Approx(1.0));
    CHECK(ln.variance() == Approx(1.0));
    auto ln2 = *op_dist_load("lognormal", 0.01, 0.0001);  // the 101x case
    CHECK(ln2.mean() == Approx(0.01));
    CHECK(ln2.variance() == Approx(0.0001));
    auto ln3 = *op_dist_load("lognormal", 2.0, 0.5);
    CHECK(ln3.mean() == Approx(2.0));
    CHECK(ln3.variance() == Approx(0.5));
    // A variance of zero is a degenerate lognormal: sigma 0, mu log(mean), every outcome the mean.
    auto ln4 = *op_dist_load("lognormal", 5.0, 0.0);
    CHECK(ln4.mean() == Approx(5.0));
    CHECK(ln4.variance() == Approx(0.0));
    // A mean of exactly zero takes the reference's own special case
    // (oms_dist_support.ex.c:1088-1092): both parameters are 0, so every outcome is exp(0) = 1.
    // Reproduced rather than corrected.
    auto ln5 = *op_dist_load("lognormal", 0.0, 4.0);
    CHECK(ln5.spec().params == std::vector<double>{0.0, 0.0});
    CHECK(ln5.mean() == Approx(1.0));
    // A negative mean would make log(mean) a NaN. The reference does not guard it; we refuse,
    // consistently with the negative-variance test the reference also lacks.
    CHECK_FALSE(op_dist_load("lognormal", -1.0, 1.0));
    CHECK_FALSE(op_dist_load("lognormal", 1.0, -1.0));
    // And the same thing measured rather than computed, so the whole path is covered and not only
    // the analytic moment. 50k draws is far more than enough to tell 1.0 from the 4.48169 the
    // unconverted pair produced: that is a 348 % error against a 5 % tolerance. Measured at 4M
    // draws in an optimised build the mean is 1.00041.
    {
        netlab::rng::Rng r(12345);
        double sum = 0;
        constexpr int kDraws = 50000;
        for (int i = 0; i < kDraws; ++i) sum += ln.sample(r);
        CHECK(sum / kDraws == Approx(1.0).epsilon(0.05));
    }

    // Finding N8, MEASURED 2026-12-20 against the reference's own generator: arg0 is the SCALE
    // and arg1 the SHAPE, exactly as `base/dist_source.pr.m` says, and the two moment helpers
    // (oms_dist_support.ex.c:919-922, :989-995) that imply (shape, mean) are WRONG. The decision
    // taken earlier the same day followed those helpers and was reverted by the measurement; the
    // numbers are in the N8 entry and are pinned by the test case below.
    auto e = *op_dist_load("erlang", 0.5, 3.0);  // scale 0.5, shape 3 -> mean 1.5
    CHECK(e.mean() == Approx(1.5));
    CHECK(e.spec().params == std::vector<double>{3.0, 0.5});
    // arg0 may be fractional -- it is a scale. arg1 may not: it is the number of stages.
    CHECK(op_dist_load("erlang", 0.25, 2.0));
    CHECK(!op_dist_load("erlang", 2.0, 2.5));
    auto g = *op_dist_load("gamma", 2.0, 5.0);  // scale 2, shape 5 -> mean 10
    CHECK(g.mean() == Approx(10.0));
    auto p = *op_dist_load("pareto", 1.0, 3.0);  // location 1, shape 3 -> mean 1.5
    CHECK(p.mean() == Approx(1.5));
    auto t = *op_dist_load("triangular", 0.0, 6.0);  // symmetric -> mean 3
    CHECK(t.mean() == Approx(3.0));
    auto u = *op_dist_load_from_string("uniform (10, 100)");
    CHECK(u.mean() == Approx(55.0));
    auto c = *op_dist_load_from_string("constant (1024)");
    CHECK(c.mean() == Approx(1024.0));
    auto x = *op_dist_load_from_string("  Exponential(0.25)  ");
    CHECK(x.mean() == Approx(0.25));
    // REWRITTEN 2026-12-20, finding N7: these two asserted our own divergence. An unrecognised
    // NAME is not an error in the reference -- `oms_dist_load` falls back to `constant (arg0)`,
    // says so with `op_sim_message`, and the run continues (oms_dist_support.ex.c:584-612) -- and
    // a bare name with no parentheses decomposes to that name with both arguments zero
    // (:140-230), so it becomes `constant (0)` rather than a parse failure.
    // REWRITTEN AGAIN 2026-12-20, finding N9: the example used to be `chi_square`, which is one
    // of OPNET's own 23 predefined names and is now implemented. The fallback still exists and
    // still needs a probe, so the probe is now a name OPNET does not have either, plus the two
    // custom names `oms_dist_load:588-598` registers by hand (`oms_pareto`, `smoothed pareto`),
    // which this tree does not carry.
    for (const char* unknown : {"gauss", "oms_pareto", "smoothed pareto"}) {
        INFO(unknown);
        auto fb = op_dist_load(unknown, 1, 0);
        REQUIRE(fb);
        CHECK(fb->spec().name == "constant");
        CHECK(fb->spec().params == std::vector<double>{1.0});
    }
    // Finding N9: the six names that were missing until 2026-12-20 now load, with OPNET's own
    // arguments, and their analytic means are the moments of the distribution OPNET's attribute
    // string names.
    {
        const double pi = std::acos(-1.0);
        auto chi = op_dist_load("chi_square", 7, 0);  // `chi_square (mean)`; mean == dof
        REQUIRE(chi);
        CHECK(chi->spec().name == "chi_square");
        CHECK(chi->mean() == Approx(7.0));
        CHECK(chi->variance() == Approx(14.0));
        auto ex = op_dist_load("extreme", 2, 3);  // (location, scale)
        REQUIRE(ex);
        CHECK(ex->mean() == Approx(2 + 3 * 0.57721566490153286));
        auto lp = op_dist_load("laplace", -1, 2);  // (mean, scale)
        REQUIRE(lp);
        CHECK(lp->mean() == Approx(-1.0));
        CHECK(lp->variance() == Approx(8.0));
        auto lg = op_dist_load("logistic", 4, 0.5);  // (mean, scale)
        REQUIRE(lg);
        CHECK(lg->mean() == Approx(4.0));
        auto pf = op_dist_load_from_string("power function (2.5, 10)");  // OPNET's two-word name
        REQUIRE(pf);
        CHECK(pf->spec().name == "power_function");
        CHECK(pf->mean() == Approx(10 * 2.5 / 3.5));
        // `rayleigh (mean)`: OPNET's one argument is the MEAN, so our sigma is mean*sqrt(2/pi)
        // and the loaded distribution's mean comes back out as the argument.
        auto ry = op_dist_load("rayleigh", 5, 0);
        REQUIRE(ry);
        CHECK(ry->spec().params.at(0) == Approx(5 * std::sqrt(2 / pi)));
        CHECK(ry->mean() == Approx(5.0));
        CHECK(!op_dist_load("rayleigh", 0, 0));
        CHECK(!op_dist_load("chi_square", 0, 0));
        CHECK(!op_dist_load("extreme", 0, 0));
        // `scripted` is refused by op_dist_load rather than absorbed by the constant fallback, and
        // the file form fails here only because no sizes.csv exists (op_prg_gdf_read: NotFound).
        CHECK(!op_dist_load("scripted", 0, 0));
        CHECK(!op_dist_load_from_string("scripted (sizes.csv)"));
    }
    // REWRITTEN 2026-12-20, finding N7 item 3: this asserted that a string with no parentheses is
    // a parse failure, which was our divergence. `prg_str_decomp (dist_string, "(,)")`
    // (oms_dist_support.ex.c:142) requires no parentheses, so the string decomposes to one token --
    // the name -- with `dist_arg0_string` and `dist_arg1_string` left at "", which the placeholder
    // test at `:215-219` passes and `oms_string_to_double_unlocalize ("")` reads as 0. "NONE" is
    // therefore `constant (0)` through the unknown-name fallback. Measured first: it came back as a
    // parse failure, so the test was wrong and not the code.
    {
        auto none = op_dist_load_from_string("NONE");
        REQUIRE(none);
        CHECK(none->spec().name == "constant");
        CHECK(none->spec().params == std::vector<double>{0.0});
        // And a missing ')' decomposes the same way a complete string does.
        auto open_paren = op_dist_load_from_string("uniform (10, 100");
        REQUIRE(open_paren);
        CHECK(open_paren->spec().params == std::vector<double>{10.0, 100.0});
        // The empty string is the one input that decomposes to NOTHING: `input_arg_count == 0`
        // takes the nil-handle arm at `:164-167`, which `:239-246` makes fatal.
        CHECK(!op_dist_load_from_string(""));
        CHECK(!op_dist_load_from_string("   "));
    }
    // `unset` is the one name the fallback does not absorb: the reference tests for it before
    // loading and yields a nil handle, which its callers make fatal (:176-181, :236-246).
    CHECK(!op_dist_load("unset", 1, 0));
    CHECK(!op_dist_load_from_string("unset (1)"));
    // A non-numeric argument still fails, which is how the reference's literal placeholders
    // (`mean`, `variance`, `shape`, ...) are refused (:325-333).
    CHECK(!op_dist_load_from_string("exponential (abc)"));
    CHECK(!op_dist_load_from_string("exponential (mean)"));
    CHECK(!op_dist_load_from_string("normal (mean, variance)"));
    CHECK(!op_dist_load("normal", 0, -1));
    CHECK(!op_dist_load("uniform", 5, 1));
}

TEST_CASE("N8: erlang's argument order against the reference's own generator") {
    // Finding N8, settled by MEASUREMENT on 2026-12-20 rather than by the code-over-documentation
    // precedent, which pointed the other way and was wrong here.
    //
    // The reference says erlang's arguments twice and contradicts itself:
    // `base/dist_source.pr.m` enumerates `erlang (scale, shape)`, while
    // `oms_dist_support.ex.c:919-922` returns arg1 as the mean and `:989-995` returns
    // arg1*arg1/arg0 as the variance, an identity that holds only for (shape, mean).
    //
    // Measured in the reference simulator (OPNET Modeler 14.5, optimized kernel, one
    // `simple_source` whose `Packet Interarrival Time` carries the string below, duration 100000
    // s, seed 7182; the observable is that model's own
    // `Generator.Packet Interarrival Time (secs)` statistic, which records the OUTCOME of the
    // loaded distribution, exported with op_cvov -vector_data). The reference-side driver is
    // outside this repository, at ~/netlab-oracles/opnet/ema/src/NLN8mk.em.c.
    //
    //   attribute string   n       sample mean    sample variance
    //   exponential (7)    14452      6.920839          49.540309   <- control: expect 7 and 49
    //   erlang (4, 3)       8269     12.093035          47.810791
    //   erlang (2, 10)      4992     20.035053          39.696239
    //   erlang (1, 5)      20052      4.987184           4.987176
    //
    // The control fixes the whole chain (attribute -> oms_dist_load_from_string -> op_dist_load ->
    // op_dist_outcome -> statistic -> export -> parser) to 1.4 standard errors. `erlang (1, 5)` is
    // the decisive one: the two readings predict the SAME mean of 5, and the measured variance of
    // 4.9872 is the (scale 1, shape 5) value of 5, not the (shape 1, mean 5) value of 25.
    //
    // This test asserts that our loaded distribution's ANALYTIC moments agree with those measured
    // samples, so a future change that follows the helpers again fails here.
    struct Case { double arg0, arg1; int n; double mean, var; };
    const Case kMeasured[] = {
        {4.0, 3.0, 8269, 12.093035, 47.810791},
        {2.0, 10.0, 4992, 20.035053, 39.696239},
        {1.0, 5.0, 20052, 4.987184, 4.987176},
    };
    for (const Case& c : kMeasured) {
        INFO("erlang (" << c.arg0 << ", " << c.arg1 << ")");
        auto d = op_dist_load("erlang", c.arg0, c.arg1);
        REQUIRE(d.has_value());
        // Ours is erlang(k, scale) with k = arg1 and scale = arg0.
        CHECK(d->spec().params == std::vector<double>{c.arg1, c.arg0});
        // The reference's sample mean is within 4 standard errors of our analytic mean, and its
        // sample variance within 10 % of our analytic variance. Both bounds come from the sample
        // size, not from the gap being tested: the rejected reading is off by a factor of 4 on the
        // mean or of 5 on the variance, which is hundreds of standard errors away.
        const double se = std::sqrt(d->variance() / c.n);
        CHECK(std::fabs(c.mean - d->mean()) < 4 * se);
        CHECK(std::fabs(c.var - d->variance()) < 0.10 * d->variance());
        // ... and the helpers' reading is refuted by the same numbers, on one moment or the other.
        const double helper_mean = c.arg1;
        const double helper_var = c.arg1 * c.arg1 / c.arg0;
        const bool mean_separates = std::fabs(c.mean - helper_mean) > 20 * se;
        const bool var_separates = std::fabs(c.var - helper_var) > 0.5 * helper_var;
        CHECK((mean_separates || var_separates));
    }
    // The control, against the one distribution whose single argument nobody disputes.
    {
        auto x = op_dist_load("exponential", 7.0, 0.0);
        REQUIRE(x.has_value());
        CHECK(std::fabs(6.920839 - x->mean()) < 4 * std::sqrt(x->variance() / 14452));
        CHECK(std::fabs(49.540309 - x->variance()) < 0.10 * x->variance());
    }
}

TEST_CASE("W34: an exponential with a mean of zero loads, as the reference's does") {
    // Finding W34. The reference's own example network WLAN/PCF_vs_DCF gives its access point an
    // `OFF State Time` of "exponential (0)"; bursty_source loads it at initialisation
    // (traf_gen/bursty_source.pr.c:193) through oms_dist_load_from_string, which ends the run on a
    // nil handle (oms_dist_support.ex.c:239-246, finding N7) -- and all twenty runs of the
    // reference's capture of that network ran their minute (wlan-pcf-vs-dcf, 2026-12-24). So the
    // reference's op_dist_load accepts a zero mean. Ours refused it and ended the run at t = 0.
    auto x = op_dist_load("exponential", 0.0, 0.0);
    REQUIRE(x.has_value());
    CHECK(x->mean() == 0.0);
    CHECK(x->variance() == 0.0);
    auto y = op_dist_load_from_string("exponential (0)");
    REQUIRE(y.has_value());
    CHECK(y->mean() == 0.0);
    // A negative mean is still refused: nothing of the reference's shows it accepted.
    CHECK_FALSE(op_dist_load("exponential", -1.0, 0.0).has_value());
}

TEST_CASE("op_dist_scaled_load_from_string scales the first argument, not the outcome") {
    // Finding N5. `oms_dist_scaled_load_from_string` (oms_dist_support.ex.c:336-358) multiplies
    // arg0 by the factor and reloads; arg1 is multiplied only for `uniform` and `uniform_int`.
    // Every call site passes 1/scaling_factor on an interarrival attribute, so the factor below
    // is 0.5, i.e. twice the traffic.
    //
    // Where arg0 is a pure scale the reference's result and "multiply the outcome" coincide, and
    // these are the forms that made the old implementation look right:
    CHECK(op_dist_scaled_load_from_string("exponential (4)", 0.5)->spec().params ==
          std::vector<double>{2.0});
    CHECK(op_dist_scaled_load_from_string("constant (8)", 0.5)->spec().params == std::vector<double>{4.0});
    CHECK(op_dist_scaled_load_from_string("poisson (6)", 0.5)->spec().params == std::vector<double>{3.0});
    // gamma and erlang take (scale, shape): arg0 is the scale, so scaling it scales the outcome.
    CHECK(op_dist_scaled_load_from_string("gamma (4, 3)", 0.5)->spec().params == std::vector<double>{3.0, 2.0});
    CHECK(op_dist_scaled_load_from_string("erlang (4, 3)", 0.5)->spec().params == std::vector<double>{3.0, 2.0});
    // pareto takes (location, shape): the location is the scale of the outcome.
    CHECK(op_dist_scaled_load_from_string("pareto (4, 3)", 0.5)->spec().params == std::vector<double>{3.0, 2.0});
    // uniform and uniform_int are the special case: BOTH arguments are scaled.
    CHECK(op_dist_scaled_load_from_string("uniform (10, 100)", 0.5)->spec().params ==
          std::vector<double>{5.0, 50.0});
    CHECK(op_dist_scaled_load_from_string("uniform_int (10, 100)", 0.5)->spec().params ==
          std::vector<double>{5.0, 50.0});

    // ... and these are the forms where the two part, which is the finding.
    // normal (mean, variance): the mean is halved, the variance is NOT, so the sd stays 0.5.
    // Multiplying the outcome would have halved the sd to 0.25 as well.
    {
        auto d = *op_dist_scaled_load_from_string("normal (1, 0.25)", 0.5);
        CHECK(d.spec().params == std::vector<double>{0.5, 0.5});
        CHECK(d.mean() == Approx(0.5));
        CHECK(d.variance() == Approx(0.25));
    }
    // lognormal (mean, variance) of the OUTCOME: the same, after N1's conversion.
    {
        auto d = *op_dist_scaled_load_from_string("lognormal (1, 1)", 0.5);
        CHECK(d.mean() == Approx(0.5));
        CHECK(d.variance() == Approx(1.0));  // not 0.25: the variance argument is not scaled
    }
    // triangular (min, max): only min is scaled, so the mode and the width both move.
    CHECK(op_dist_scaled_load_from_string("triangular (2, 10)", 0.5)->spec().params ==
          std::vector<double>{1.0, 5.5, 10.0});
    // weibull (shape, scale): the SHAPE is scaled, which changes the form of the distribution.
    // weibull(2, 1) has mean tgamma(1.5) = 0.8862; the reference's scaled load makes it
    // weibull(1, 1), whose mean is 1 -- the mean RISES. Multiplying the outcome gave 0.4431.
    {
        auto d = *op_dist_scaled_load_from_string("weibull (2, 1)", 0.5);
        CHECK(d.spec().params == std::vector<double>{1.0, 1.0});
        CHECK(d.mean() == Approx(1.0));
    }
    // binomial (num_samples, success_prob): n is scaled, p is not.
    CHECK(op_dist_scaled_load_from_string("binomial (10, 0.5)", 0.5)->spec().params ==
          std::vector<double>{5.0, 0.5});

    // A factor of exactly 1 is the identity on every argument, so an unscaled scenario loads
    // bit-identically to the unscaled path.
    for (const char* s : {"normal (1, 0.25)", "weibull (2, 1)", "triangular (2, 10)", "uniform (10, 100)",
                          "exponential (4)"}) {
        INFO(s);
        CHECK(op_dist_scaled_load_from_string(s, 1.0)->spec().params == op_dist_load_from_string(s)->spec().params);
    }
    // REWRITTEN 2026-12-20, finding N7 item 3: the scaled form decomposes the same way, so a bare
    // name is that name with both arguments zero here too, and the scaling multiplies a zero.
    {
        auto none = op_dist_scaled_load_from_string("NONE", 0.5);
        REQUIRE(none);
        CHECK(none->spec().name == "constant");
        CHECK(none->spec().params == std::vector<double>{0.0});
    }
    CHECK(!op_dist_scaled_load_from_string("", 0.5));
    CHECK(!op_dist_scaled_load_from_string("unset (1)", 0.5));
    CHECK(!op_dist_scaled_load_from_string("exponential (mean)", 0.5));
}

TEST_CASE("op_prg lists, memory and string utilities") {
    auto l = op_prg_list_create();
    int a = 1, b = 2, c = 3, d = 4;
    REQUIRE(op_prg_list_insert(*l, &a, OPC_LISTPOS_TAIL));
    REQUIRE(op_prg_list_insert(*l, &b, OPC_LISTPOS_HEAD));
    REQUIRE(op_prg_list_insert(*l, &c, 1));
    CHECK(op_prg_list_size(*l) == 3);
    CHECK(*op_prg_list_access(*l, OPC_LISTPOS_HEAD) == &b);
    CHECK(*op_prg_list_access(*l, 1) == &c);
    CHECK(*op_prg_list_access(*l, OPC_LISTPOS_TAIL) == &a);
    CHECK(!op_prg_list_access(*l, 3));
    CHECK(!op_prg_list_insert(*l, &d, 9));
    CHECK(*op_prg_list_elem_find(*l, &c) == 1);
    CHECK(op_prg_list_elem_find(*l, &d).error() == KpError::NotFound);
    CHECK(*op_prg_list_remove(*l, 1) == &c);
    CHECK(op_prg_list_size(*l) == 2);
    auto cmp = [](const void* x, const void* y) {
        return *static_cast<const int*>(x) - *static_cast<const int*>(y);
    };
    REQUIRE(op_prg_list_insert_sorted(*l, &d, cmp));  // b(2) a(1) -> insert 4 before nothing: tail
    REQUIRE(op_prg_list_insert_sorted(*l, &c, cmp));  // 3 goes before 4
    REQUIRE(op_prg_list_sort(*l, cmp));
    std::vector<int> vals;
    for (int i = 0; i < op_prg_list_size(*l); ++i) vals.push_back(*static_cast<int*>(*op_prg_list_access(*l, i)));
    CHECK(vals == std::vector<int>{1, 2, 3, 4});
    auto l2 = op_prg_list_create();
    REQUIRE(op_prg_list_elems_copy(*l, *l2));
    CHECK(op_prg_list_size(*l2) == 4);
    op_prg_list_free(*l);
    CHECK(op_prg_list_size(*l) == 0);
    CHECK(a == 1);  // elements untouched

    void* m = op_prg_mem_alloc(16);
    REQUIRE(m != nullptr);
    CHECK(static_cast<unsigned char*>(m)[15] == 0);
    const char src[16] = "hello";
    op_prg_mem_copy(m, src, 16);
    void* copy = op_prg_mem_copy_create(m, 16);
    CHECK(std::string(static_cast<char*>(copy)) == "hello");
    op_prg_mem_free(copy);
    op_prg_mem_free(m);
    CHECK(op_prg_str_decomp("  a bb\tccc\n") == std::vector<std::string>{"a", "bb", "ccc"});
    CHECK(op_prg_str_decomp("1,2,,3", ",") == std::vector<std::string>{"1", "2", "3"});
    auto r = *op_prg_random_gen_create(5);
    for (int i = 0; i < 100; ++i) {
        const auto v = op_prg_random_integer_gen(r, 10);
        CHECK((v >= 0 && v < 10));
    }
    CHECK(op_prg_random_integer_gen(r, 0) == 0);
}

TEST_CASE("attribute value conversions") {
    CHECK(*attr_as_double(AttrValue{std::string("9,600")}) == 9600.0);
    CHECK(*attr_as_int(AttrValue{std::string(" 42 ")}) == 42);
    // symbolic values do not parse generically: they resolve through the attribute's own symbols
    CHECK(!attr_as_double(AttrValue{std::string("Infinity")}).has_value());
    CHECK(!attr_as_double(AttrValue{std::string("abc")}));
    CHECK(*attr_as_int(AttrValue{2.9}) == 2);
    CHECK(*attr_as_objid(AttrValue{std::int64_t{7}}) == 7u);
    CHECK(!attr_as_objid(AttrValue{std::int64_t{-1}}));
    CHECK(!attr_as_objid(AttrValue{1.5}));
    CHECK(attr_to_string(AttrValue{std::int64_t{3}}) == "3");
    CHECK(attr_to_string(AttrValue{ObjId{4}}) == "objid:4");
    MapAttrStore s;
    s.set(1, "x", AttrValue{1.5});
    CHECK(s.exists(1, "x"));
    CHECK(!s.exists(2, "x"));
    CHECK(std::get<double>(*s.get(1, "x")) == 1.5);
}

TEST_CASE("attributes, topology and ids seen from inside a process") {
    Network net({.seed = 1});
    auto a = add_scripted(net, "a");
    add_scripted(net, "b");
    const ObjId node = *net.add_node("router");
    ModuleAttrs ma;
    ma.process_model = "a";
    const ObjId am = *net.add_module(node, "ip", ModuleKind::Processor, ma);
    ModuleAttrs mb;
    mb.process_model = "b";
    mb.subqueues = 3;
    const ObjId bm = *net.add_module(node, "q", ModuleKind::Queue, mb);
    const ObjId cm = *net.add_module(node, "x", ModuleKind::Processor, mb);
    const ObjId s1 = *net.add_stream(am, bm, StreamAttrs{.src_index = 0, .dest_index = 0});
    const ObjId s2 = *net.add_stream(bm, am, StreamAttrs{.src_index = 0, .dest_index = 0});
    const ObjId s3 = *net.add_stream(cm, am, StreamAttrs{.src_index = 0, .dest_index = 1});
    const ObjId w1 = *net.add_statwire(bm, am, StatwireAttrs{.src_stat = "Q.Len", .dest_index = 0});
    const ObjId comp = *net.add_compound(am, "Timers");
    const ObjId row0 = *net.add_row(comp);
    const ObjId row1 = *net.add_row(comp);
    net.set_attr(am, "Hello Interval", AttrValue{10.0});
    net.set_attr(am, "Mode", AttrValue{std::string("enabled")});
    net.set_attr(am, "Count", AttrValue{std::string("9,600")});
    net.set_attr(row1, "Dead", AttrValue{std::int64_t{40}});
    net.set_sim_attr("duration", AttrValue{100.0});
    struct Seen {
        ObjId self = kInvalidObjId, parent = kInvalidObjId, timers = kInvalidObjId, row1 = kInvalidObjId;
        int rows = -1, out_streams = -1, in_streams = -1, through = -1, in_wires = -1;
        ObjId out0 = kInvalidObjId, far = kInvalidObjId, by_name = kInvalidObjId, by_meta = kInvalidObjId, q_obj = kInvalidObjId;
        int subq_children = -1, nodes = -1, dead = -1;
        double hello = 0, count = 0, duration = 0;
        bool mode = false, exists = false, missing = false, hname_ok = false, type_ok = false, set_ok = false;
        bool bad_obj = false, dim_int = false;
    } seen;
    a->on_init = [&](Process&) {
        seen.self = *op_id_self();
        seen.parent = *op_topo_parent(seen.self);
        seen.timers = *op_ima_obj_attr_get_objid(seen.self, "Timers");
        seen.rows = *op_topo_child_count(seen.timers, OPC_OBJTYPE_GENERIC);
        seen.row1 = *op_topo_child(seen.timers, OPC_OBJTYPE_GENERIC, 1);
        REQUIRE(op_ima_obj_attr_get(seen.row1, "Dead", seen.dead));
        REQUIRE(op_ima_obj_attr_get(seen.self, "Hello Interval", seen.hello));
        REQUIRE(op_ima_obj_attr_get(seen.self, "Mode", seen.mode));
        REQUIRE(op_ima_obj_attr_get(seen.self, "Count", seen.count));
        REQUIRE(op_ima_sim_attr_get("duration", seen.duration));
        seen.exists = *op_ima_obj_attr_exists(seen.self, "Mode");
        seen.missing = op_ima_obj_attr_get_dbl(seen.self, "nope").error() == KpError::NotFound;
        seen.set_ok = op_ima_obj_attr_set_dbl(seen.self, "Hello Interval", 11.0).has_value() &&
                      *op_ima_obj_attr_get_dbl(seen.self, "Hello Interval") == 11.0;
        seen.out_streams = *op_topo_assoc_count(seen.self, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_STRM);
        seen.in_streams = *op_topo_assoc_count(seen.self, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_STRM);
        seen.through = *op_topo_assoc_count(seen.self, OPC_TOPO_ASSOC_THROUGH, OPC_OBJTYPE_STRM);
        seen.in_wires = *op_topo_assoc_count(seen.self, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_STATWIRE);
        seen.out0 = *op_topo_assoc(seen.self, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_STRM, 0);
        seen.far = *op_topo_connect(seen.out0, seen.self);
        seen.by_name = *op_id_from_name(seen.parent, OPC_OBJTYPE_QUEUE, "q");
        // by a metatype, as oms_failrec_support.ex.c:1026 looks a node up
        seen.by_meta = op_id_from_name(seen.parent, OPC_OBJMTYPE_QPS, "q").value_or(kInvalidObjId);
        seen.q_obj = *op_topo_object(OPC_OBJTYPE_QUEUE, 0);
        seen.subq_children = *op_topo_child_count(seen.by_name, OPC_OBJTYPE_SUBQ);
        seen.nodes = *op_topo_object_count(OPC_OBJTYPE_NODE_FIX);
        seen.hname_ok = *op_ima_obj_hname_get(seen.self) == "router.ip";
        seen.type_ok = *op_id_to_type(seen.self) == ObjType::Processor && *op_id_to_type(seen.by_name) == ObjType::Queue;
        seen.bad_obj = op_id_to_type(9999).error() == KpError::InvalidObject && !*op_id_check(9999) && *op_id_check(seen.self);
        seen.dim_int = op_ima_obj_attr_get_int32(seen.self, "Mode").error() == KpError::TypeMismatch;
    };
    REQUIRE(net.run_until(sec(1)));
    CHECK(net.errors().empty());
    CHECK(seen.self == am);
    CHECK(seen.parent == node);
    CHECK(seen.timers == comp);
    CHECK(seen.rows == 2);
    CHECK(seen.row1 == row1);
    CHECK(seen.dead == 40);
    CHECK(seen.hello == 10.0);
    CHECK(seen.mode);
    CHECK(seen.count == 9600.0);
    CHECK(seen.duration == 100.0);
    CHECK(seen.exists);
    CHECK(seen.missing);
    CHECK(seen.set_ok);
    CHECK(seen.out_streams == 1);
    CHECK(seen.in_streams == 2);
    CHECK(seen.through == 3);
    CHECK(seen.in_wires == 1);
    CHECK(seen.out0 == s1);
    CHECK(seen.far == bm);
    CHECK(seen.by_name == bm);
    CHECK(seen.by_meta == bm);
    CHECK(seen.q_obj == bm);
    CHECK(seen.subq_children == 3);
    CHECK(seen.nodes == 1);
    CHECK(seen.hname_ok);
    CHECK(seen.type_ok);
    CHECK(seen.bad_obj);
    CHECK(seen.dim_int);
    CHECK(net.hname(row0) == "router.ip.Timers.row_0");
    CHECK(net.stream(s2)->from == bm);
    CHECK(net.stream(s3)->attrs.dest_index == 1);
    CHECK(net.statwire(w1)->attrs.src_stat == "Q.Len");
    CHECK(net.model_json("a").has_value());
    CHECK(net.model_json("zz").error() == KpError::NotFound);
}

TEST_CASE("K145 the get of an integer or floating point field nobody set fails", "[kp][k145]") {
    // The reference's kernel, measured (probe NLUA, lines P4, Q5, P2, Q2): FAILURE for a numeric
    // field nobody set, SUCCESS once it is written or where the format marks it set at creation.
    Network net({.seed = 1});
    REQUIRE(net.formats().add(packet::with_set_at_creation(
        packet::FormatDef{"k145",
                          {packet::FieldDef::uint_("u", 16), packet::FieldDef::int_("i", 8),
                           packet::FieldDef::real("d"), packet::FieldDef::int_("born set", 8),
                           packet::FieldDef::int_("with default", 8, 5), packet::FieldDef::string("name")}},
        {"born set"})));
    auto a = add_scripted(net, "a");
    const ObjId am = add_proc(net, "n", "a", "a");
    (void)am;
    std::vector<int> failed;
    auto check = [&](bool c, int line) {
        if (!c) failed.push_back(line);
    };
#define check(c) check((c), __LINE__)
    // A failure with NotFound; written so that a get that wrongly succeeds is a failed check
    // and not an abort in std::expected.
    const auto not_found = [](const auto& r) { return !r.has_value() && r.error() == KpError::NotFound; };
    a->on_init = [&](Process&) {
        auto pk = *op_pk_create_fmt("k145");
        // Unset: every typed get of the three numeric kinds fails, and the field stays unset.
        check(not_found(op_pk_nfd_get_int32(pk, "u")));
        check(not_found(op_pk_nfd_get_int64(pk, "i")));
        check(not_found(op_pk_nfd_get_dbl(pk, "d")));
        check(not_found(op_pk_nfd_get(pk, "i")));
        check(!*op_pk_nfd_is_set(pk, "i") && !*op_pk_nfd_is_set(pk, "d"));
        // Set at creation, by the token alone or by a declared default: the get succeeds.
        check(*op_pk_nfd_get_int32(pk, "born set") == 0);
        check(*op_pk_nfd_get_int32(pk, "with default") == 5);
        // Written, a zero included: the get succeeds (finding K3).
        check(op_pk_nfd_set_int32(pk, "i", 0).has_value());
        check(*op_pk_nfd_get_int32(pk, "i") == 0);
        check(op_pk_nfd_set_dbl(pk, "d", 0.0).has_value());
        check(*op_pk_nfd_get_dbl(pk, "d") == 0.0);
        // Stripped: unset again, and the get fails again.
        check(op_pk_nfd_strip(pk, "i").has_value());
        check(not_found(op_pk_nfd_get_int32(pk, "i")));
        // A field the format does not have is a different failure, as before.
        check(not_found(op_pk_nfd_get_int32(pk, "nope")));
        // What the change leaves alone: a string field, a kind of ours. (op_pk_nfd_access was
        // left alone too until it was measured: finding K149, the next case.)
        check(op_pk_nfd_get(pk, "name").has_value());
        (void)op_pk_destroy(pk);
    };
#undef check
    REQUIRE(net.run_until(sec(1)));
    INFO("failed check lines: " << [&] { std::string t; for (int l : failed) t += std::to_string(l) + " "; return t; }());
    CHECK(failed.empty());
    CHECK(net.errors().empty());
}

TEST_CASE("K149 an unset numeric field read by index, or by op_pk_nfd_access, fails as the named get does",
          "[kp][k149]") {
    // The reference's kernel, measured 2026-12-30 (probe NLUA, second visit, run2.txt): FAILURE,
    // destination untouched, for op_pk_fd_get (C3), op_pk_fd_get_int32 (D3), op_pk_fd_get_dbl (E2)
    // and op_pk_nfd_access (I1) of a field nobody set; SUCCESS by index once it is written (C1, D1).
    Network net({.seed = 1});
    REQUIRE(net.formats().add(packet::with_set_at_creation(
        packet::FormatDef{"k149",
                          {packet::FieldDef::uint_("u", 16), packet::FieldDef::int_("i", 8),
                           packet::FieldDef::real("d"), packet::FieldDef::int_("born set", 8),
                           packet::FieldDef::int_("with default", 8, 5), packet::FieldDef::string("name")}},
        {"born set"})));
    auto a = add_scripted(net, "a");
    const ObjId am = add_proc(net, "n", "a", "a");
    (void)am;
    std::vector<int> failed;
    auto check = [&](bool c, int line) {
        if (!c) failed.push_back(line);
    };
#define check(c) check((c), __LINE__)
    const auto not_found = [](const auto& r) { return !r.has_value() && r.error() == KpError::NotFound; };
    const auto is = [](const auto& r, auto v) { return r.has_value() && *r == v; };
    a->on_init = [&](Process&) {
        auto pk = *op_pk_create_fmt("k149");
        // Fields 0, 1, 2 are u, i, d: unset, so every by-index get fails and leaves them unset.
        check(not_found(op_pk_fd_get(pk, 0)));
        check(not_found(op_pk_fd_get_int32(pk, 0)));
        check(not_found(op_pk_fd_get_int64(pk, 1)));
        check(not_found(op_pk_fd_get_dbl(pk, 2)));
        check(not_found(op_pk_fd_get_objid(pk, 0)));
        check(not_found(op_pk_fd_get_pkid(pk, 0)));
        check(is(op_pk_fd_is_set(pk, 0), false) && is(op_pk_fd_is_set(pk, 2), false));
        // The access form, by name.
        check(not_found(op_pk_nfd_access(pk, "u")));
        check(not_found(op_pk_nfd_access(pk, "d")));
        // Set at creation, by the token alone or by a declared default: by index it succeeds.
        check(is(op_pk_fd_get_int32(pk, 3), 0));
        check(is(op_pk_fd_get_int32(pk, 4), 5));
        check(op_pk_nfd_access(pk, "born set").has_value());
        // Written, a zero included: it succeeds.
        check(op_pk_fd_set_int32(pk, 1, 0).has_value());
        check(is(op_pk_fd_get_int32(pk, 1), 0));
        check(op_pk_nfd_access(pk, "i").has_value());
        check(op_pk_nfd_set_dbl(pk, "d", 0.0).has_value());
        check(is(op_pk_fd_get_dbl(pk, 2), 0.0));
        // Stripped: unset again, and both forms fail again.
        check(op_pk_nfd_strip(pk, "i").has_value());
        check(not_found(op_pk_fd_get_int32(pk, 1)));
        check(not_found(op_pk_nfd_access(pk, "i")));
        // A numbered field exists only once it is set, so its get by index is unchanged.
        check(op_pk_fd_set_int32(pk, 40, 9, 8).has_value());
        check(is(op_pk_fd_get_int32(pk, 40), 9));
        // An index nothing is at fails as before, and a string field, a kind of ours, is left alone.
        check(not_found(op_pk_fd_get_int32(pk, 41)));
        check(op_pk_fd_get(pk, 5).has_value());
        check(op_pk_nfd_access(pk, "name").has_value());
        (void)op_pk_destroy(pk);
    };
#undef check
    REQUIRE(net.run_until(sec(1)));
    INFO("failed check lines: " << [&] { std::string t; for (int l : failed) t += std::to_string(l) + " "; return t; }());
    CHECK(failed.empty());
    CHECK(net.errors().empty());
}

TEST_CASE("packet field KPs, encapsulation, priority and stamps") {
    Network net({.seed = 1});
    REQUIRE(net.formats().add(packet::FormatDef{
        "hdr", {packet::FieldDef::uint_("src", 16), packet::FieldDef::int_("ttl", 8), packet::FieldDef::real("w"),
                packet::FieldDef::string("name"), packet::FieldDef::packet("data")}}));
    auto a = add_scripted(net, "a");
    const ObjId am = add_proc(net, "n", "a", "a");
    std::vector<int> failed;
    auto check = [&](bool c, int line) {
        if (!c) failed.push_back(line);
    };
#define check(c) check((c), __LINE__)
    a->on_init = [&](Process&) {
        auto pk = *op_pk_create_fmt("hdr");
        check(*op_pk_format(pk) == "hdr");
        check(*op_pk_total_size_get(pk) == 16 + 8 + 64);
        check(op_pk_nfd_set_int32(pk, "src", 500).has_value());
        check(op_pk_nfd_set_int32(pk, "ttl", -3).has_value());
        check(op_pk_nfd_set_dbl(pk, "w", 1.25).has_value());
        check(op_pk_nfd_set(pk, "name", packet::Value{std::in_place_index<3>, std::string("ab")}).has_value());
        check(!op_pk_nfd_set_int32(pk, "src", -1).has_value());        // unsigned field
        check(!op_pk_nfd_set_dbl(pk, "src", 1.0).has_value());         // type mismatch
        check(op_pk_nfd_set_int32(pk, "zzz", 1).error() == KpError::NotFound);
        check(*op_pk_nfd_get_int32(pk, "src") == 500);
        check(*op_pk_nfd_get_int64(pk, "ttl") == -3);
        check(*op_pk_nfd_get_dbl(pk, "w") == 1.25);
        check(*op_pk_nfd_get_dbl(pk, "src") == 500.0);
        check(*op_pk_nfd_is_set(pk, "name") && !*op_pk_nfd_is_set(pk, "data"));
        check(*op_pk_nfd_exists(pk, "ttl") && !*op_pk_nfd_exists(pk, "nope"));
        check(*op_pk_nfd_size(pk, "name") == 16 && *op_pk_nfd_size(pk, "src") == 16);
        check(*op_pk_nfd_type(pk, "w") == packet::FieldKind::Double);
        check(*op_pk_nfd_name_to_index(pk, "ttl") == 1);
        check(*op_pk_fd_max_index(pk) == 4);
        check(*op_pk_fd_size(pk, 2) == 64);
        auto inner = *op_pk_create(100);
        const auto inner_id = inner.id();
        check(op_pk_nfd_set_pkt(pk, "data", inner).has_value());
        check(*op_pk_nfd_size(pk, "data") == 100);
        check((*op_pk_nfd_access_pkt(pk, "data")).id() == inner_id);
        auto taken = *op_pk_nfd_get_pkt(pk, "data");
        check(taken.id() == inner_id && !*op_pk_nfd_is_set(pk, "data"));
        check(op_pk_nfd_strip(pk, "name").has_value() && !*op_pk_nfd_is_set(pk, "name"));
        // payload encapsulation
        auto outer = *op_pk_create(40);
        check(op_pk_encap(outer, std::move(taken)).has_value());
        check(*op_pk_total_size_get(outer) == 140);
        check((*op_pk_encap_pk_access(outer))->id() == inner_id);
        // K4/K10: the bulk size is its own slot, and op_pk_total_size_set solves for THE BULK,
        // leaving the declared field sizes alone as the reference's does. This packet is
        // formatless and carries a 100-bit payload, so a requested total of 150 leaves a bulk of
        // 50. Rewritten 2026-12-20: it asserted `bulk == 0`, which was the defect K10 names --
        // ours solved for the structural override and cleared the bulk instead.
        check(op_pk_total_size_set(outer, 150).has_value() && *op_pk_total_size_get(outer) == 150);
        check(*op_pk_bulk_size_get(outer) == 50);
        // The same call on a formatted packet ADDS bulk to the fields rather than replacing them.
        auto bulky = *op_pk_create(0);
        check(op_pk_bulk_size_set(bulky, 320).has_value() && *op_pk_bulk_size_get(bulky) == 320 &&
              *op_pk_total_size_get(bulky) == 320);
        check(!op_pk_total_size_set(outer, 10).has_value());
        auto back = *op_pk_decap(outer);
        check(back.id() == inner_id && *op_pk_total_size_get(outer) == 50 && !op_pk_decap(outer).has_value());
        // copies, ids, priority, stamp
        check(op_pk_priority_set(outer, 7.5).has_value() && *op_pk_priority_get(outer) == 7.5);
        check(op_pk_stamp(outer).has_value() && *op_pk_stamp_mod_get(outer) == am && *op_pk_stamp_time_get(outer) == SimTime{});
        check(*op_pk_creation_mod_get(outer) == am);
        auto cp = *op_pk_copy(outer);
        check(cp.id() != outer.id() && *op_pk_priority_get(cp) == 7.5 && *op_pk_tree_id(cp) == outer.id());
        // W65: every packet is stamped at its creation (time and module), as the reference's
        // kernel does (sim/tools/opnet/probes/w65-pk-stamp/run.txt, A1); this one was made at t = 0.
        check(*op_pk_stamp_time_get(back) == SimTime{} && *op_pk_stamp_mod_get(back) == am);
        // ICI on a packet
        auto ici = packet::Ici{};
        check(op_pk_ici_set(outer, ici).has_value() && *op_pk_ici_get(outer) != nullptr && *op_pk_ici_get(back) == nullptr);
        check(op_pk_print(outer).has_value());
        check(op_pk_destroy(outer).has_value() && !outer.valid() && !op_pk_destroy(outer).has_value());
        // attributes belong to the packet body, so destroying a packet takes them with it and a
        // new packet starts from the defaults (no network-wide table that could keep them alive)
        auto fresh = *op_pk_create(8);
        check(*op_pk_priority_get(fresh) == 0.0 && *op_pk_stamp_mod_get(fresh) == am &&
              *op_pk_creation_mod_get(fresh) == am);
        (void)op_pk_destroy(fresh);
        check(op_pk_create_fmt("missing").error() == KpError::InvalidFormat);
        (void)op_pk_destroy(pk);
        (void)op_pk_destroy(cp);
        (void)op_pk_destroy(back);
    };
#undef check
    REQUIRE(net.run_until(sec(1)));
    INFO("failed check lines: " << [&] { std::string t; for (int l : failed) t += std::to_string(l) + " "; return t; }());
    CHECK(failed.empty());
    CHECK(net.errors().empty());
}

TEST_CASE("ICI attribute KPs") {
    Network net({.seed = 1});
    REQUIRE(net.formats().add(packet::FormatDef{"ic", {packet::FieldDef::int_("n", 32), packet::FieldDef::real("v"),
                                                        packet::FieldDef::string("s"), packet::FieldDef::uint_("p", 64)}}));
    auto a = add_scripted(net, "a");
    add_proc(net, "n", "a", "a");
    std::vector<int> failed;
    auto check = [&](bool c, int line) {
        if (!c) failed.push_back(line);
    };
#define check(c) check((c), __LINE__)
    int target = 0;
    a->on_init = [&](Process&) {
        auto ici = *op_ici_create("ic");
        check(*op_ici_format(ici) == "ic");
        check(op_ici_attr_set_int32(ici, "n", -9).has_value() && *op_ici_attr_get_int32(ici, "n") == -9);
        check(op_ici_attr_set_int64(ici, "n", 12).has_value() && *op_ici_attr_get_int64(ici, "n") == 12);
        check(op_ici_attr_set_dbl(ici, "v", 0.5).has_value() && *op_ici_attr_get_dbl(ici, "v") == 0.5);
        check(op_ici_attr_set_str(ici, "s", "hi").has_value() && *op_ici_attr_get_str(ici, "s") == "hi");
        check(op_ici_attr_set_ptr(ici, "p", &target).has_value() && *op_ici_attr_get_ptr(ici, "p") == &target);
        check(*op_ici_attr_exists(ici, "v") && !*op_ici_attr_exists(ici, "q"));
        check(op_ici_attr_get_str(ici, "n").error() == KpError::TypeMismatch);
        check(op_ici_attr_get_dbl(ici, "q").error() == KpError::NotFound);
        check(op_ici_create("nope").error() == KpError::InvalidFormat);
        check(op_ici_print(ici).has_value());
        packet::Ici bare;
        check(op_ici_attr_set_dbl(bare, "v", 1.0).error() == KpError::InvalidFormat);
        check(!*op_ici_attr_exists(bare, "v"));
        check(op_ici_destroy(ici).has_value());
    };
#undef check
    REQUIRE(net.run_until(sec(1)));
    INFO("failed check lines: " << [&] { std::string t; for (int l : failed) t += std::to_string(l) + " "; return t; }());
    CHECK(failed.empty());
}

TEST_CASE("subqueue KPs on a queue module, priority insertion by packet priority, op_q_*") {
    Network net({.seed = 1});
    auto a = add_scripted(net, "a");
    ModuleAttrs ma;
    ma.process_model = "a";
    ma.subqueues = 2;
    ma.pk_capacity = 3;
    const ObjId n = *net.add_node("n");
    const ObjId qm = *net.add_module(n, "q", ModuleKind::Queue, ma);
    std::vector<int> failed;
    auto check = [&](bool c, int line) {
        if (!c) failed.push_back(line);
    };
#define check(c) check((c), __LINE__)
    a->on_init = [&](Process&) {
        auto p1 = *op_pk_create(10), p2 = *op_pk_create(20), p3 = *op_pk_create(30), p4 = *op_pk_create(40);
        const auto i1 = p1.id(), i2 = p2.id(), i3 = p3.id();
        (void)op_pk_priority_set(p1, 1);
        (void)op_pk_priority_set(p2, 5);
        (void)op_pk_priority_set(p3, 5);
        check(*op_subq_pk_insert(0, std::move(p1), OPC_QPOS_PRIO) == OPC_QINS_OK);
        check(*op_subq_pk_insert(0, std::move(p2), OPC_QPOS_PRIO) == OPC_QINS_OK);
        check(*op_subq_pk_insert(0, std::move(p3), OPC_QPOS_PRIO) == OPC_QINS_OK);  // p2 p3 p1
        check(*op_subq_pk_insert(0, std::move(p4), OPC_QPOS_TAIL) == OPC_QINS_FAIL);  // capacity 3
        check(*op_subq_stat(0, OPC_QSTAT_OVERFLOWS) == 1.0);
        check((*op_subq_pk_access(0, OPC_QPOS_HEAD))->id() == i2);
        check((*op_subq_pk_access(0, 1))->id() == i3);
        check((*op_subq_pk_access(0, OPC_QPOS_TAIL))->id() == i1);
        check(*op_subq_stat(0, OPC_QSTAT_PKSIZE) == 3.0 && *op_subq_stat(0, OPC_QSTAT_BITSIZE) == 60.0);
        check(!*op_subq_empty(0) && *op_subq_empty(1) && !*op_q_empty());
        check(op_subq_empty(2).error() == KpError::InvalidSubqueue);
        check(op_subq_pk_remove(1, OPC_QPOS_HEAD).error() == KpError::EmptyStream);
        check(*op_subq_stat(1, OPC_QSTAT_UNDERFLOWS) == 1.0);
        check(*op_q_stat(OPC_QSTAT_PKSIZE) == 3.0 && *op_q_stat(OPC_QSTAT_UNDERFLOWS) == 1.0);
        check(*op_q_stat(OPC_QSTAT_PKSIZE_MAX) == 3.0);
        auto r = *op_subq_pk_remove(0, OPC_QPOS_HEAD);
        check(r.id() == i2);
        (void)op_pk_destroy(r);
        check(op_subq_flush(0).has_value() && *op_subq_empty(0) && *op_q_empty());
        check(op_q_flush().has_value());
        check(*op_q_stat(OPC_QSTAT_PKSIZE) == 0.0);
        check(op_tbl_pat_gain().error() == KpError::Unimplemented);
    };
#undef check
    REQUIRE(net.run_until(sec(1)));
    INFO("failed check lines: " << [&] { std::string t; for (int l : failed) t += std::to_string(l) + " "; return t; }());
    CHECK(failed.empty());
    CHECK(net.module(qm)->subqueues().size() == 2);
    CHECK(net.object_count() > qm + 2);  // two subqueue objects were created
}

TEST_CASE("U4 a dimensioned global statistic is one series per index, and each is reachable") {
    // The reference registers a global with a dimension index exactly as it registers a local one
    // -- oms_dim_stat_support.ex.c:366 is `op_stat_reg (name, next_dim_index, stat_type)` in the
    // `else` arm whose `if` is the LOCAL case with the same index. We stored `dim_index` on every
    // record and ignored it on lookup, so a model registering one name across several indices got
    // one interleaved mixture and no way to ask for a single index. OSPF writes four names across
    // sixteen areas (ospf/src/stats.cpp:87-93), so sixty-four series were kept and unreachable.
    Network net({.seed = 1});
    auto a = add_scripted(net, "a");
    const ObjId m1 = add_proc(net, "n1", "a", "a");
    const ObjId m2 = add_proc(net, "n2", "a", "a");
    REQUIRE(m1 != m2);  // two distinct modules, so each series below really is a cross-module merge
    a->on_init = [&](Process& p) {
        // Two indices of one name, plus the undimensioned series of the SAME name, which is the
        // case that forces `kAnyStatIndex` to differ from `kStatIndexNone`.
        auto g0 = *op_stat_reg("G.Area", 0, OPC_STAT_GLOBAL);
        auto g1 = *op_stat_reg("G.Area", 1, OPC_STAT_GLOBAL);
        auto gn = *op_stat_reg("G.Area", OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
        REQUIRE(op_stat_valid(g0));
        REQUIRE(op_stat_valid(g1));
        // Registration is per (name, index), so asking again for index 0 is the same handle and
        // index 1 is a different one.
        REQUIRE(*op_stat_reg("G.Area", 0, OPC_STAT_GLOBAL) == g0);
        REQUIRE_FALSE(g0 == g1);
        REQUIRE_FALSE(g0 == gn);
        const double who = p.module().objid() == m1 ? 1.0 : 2.0;
        REQUIRE(op_stat_write(g0, who));
        REQUIRE(op_stat_write(g1, who + 10.0));
        REQUIRE(op_stat_write(gn, who + 100.0));
    };
    REQUIRE(net.run_until(sec(1)));
    REQUIRE(net.errors().empty());

    // Unchanged: a bare lookup still merges every index, which is what every caller before this
    // meant and what the determinism digests hash. Six samples, two modules times three series,
    // ordered by (time, module objid, write order).
    CHECK(net.global_stat("G.Area") ==
          std::vector<Sample>{{SimTime{}, 1.0},  {SimTime{}, 11.0},  {SimTime{}, 101.0},
                              {SimTime{}, 2.0},  {SimTime{}, 12.0},  {SimTime{}, 102.0}});

    // New: each index is its own series, and each still merges across the two modules.
    CHECK(net.global_stat("G.Area", 0) ==
          std::vector<Sample>{{SimTime{}, 1.0}, {SimTime{}, 2.0}});
    CHECK(net.global_stat("G.Area", 1) ==
          std::vector<Sample>{{SimTime{}, 11.0}, {SimTime{}, 12.0}});
    // And the undimensioned series of the same name is reachable without picking up the other two.
    CHECK(net.global_stat("G.Area", kStatIndexNone) ==
          std::vector<Sample>{{SimTime{}, 101.0}, {SimTime{}, 102.0}});
    // An index nobody registered is empty rather than a merge.
    CHECK(net.global_stat("G.Area", 7).empty());

    // The name list is unchanged -- one name. The key list is what a harness walking every SERIES
    // needs, and the two now say different things on purpose.
    CHECK(net.global_stat_names() == std::vector<std::string>{"G.Area"});
    CHECK(net.global_stat_keys() ==
          std::vector<std::pair<std::string, int>>{{"G.Area", kStatIndexNone},
                                                   {"G.Area", 0},
                                                   {"G.Area", 1}});

    // And the written results carry one vector per series, with the same `" [i]"` suffix a
    // dimensioned LOCAL statistic already got ("G.Dim [3]" in the case below). This is the half of
    // U4 that was real data loss rather than an awkward API: a reduction per area could not be
    // recovered from a run directory at all, because the samples arrived interleaved in one vector
    // with nothing marking which area each came from.
    const auto dir = std::filesystem::temp_directory_path() / ("netlab_u4_" + std::to_string(::getpid()));
    std::filesystem::remove_all(dir);
    auto w = results::RunWriter::create(dir, results::RunMeta{.run_id = 1, .seed = 1});
    REQUIRE(w);
    REQUIRE(net.write_results(*w));
    REQUIRE(w->close());
    auto run = results::RunReader::open(dir);
    REQUIRE(run);
    auto v0 = run->open_vector(std::string(Network::kGlobalOwner), "G.Area [0]");
    auto v1 = run->open_vector(std::string(Network::kGlobalOwner), "G.Area [1]");
    auto vn = run->open_vector(std::string(Network::kGlobalOwner), "G.Area");
    REQUIRE(v0);
    REQUIRE(v1);
    REQUIRE(vn);
    // Two rows each, one per module, and no opening row -- a global statistic is attached to no
    // object, so there is nothing whose value at the run's start a row could carry.
    CHECK(v0->size() == 2);
    CHECK(v1->size() == 2);
    CHECK(vn->size() == 2);
    CHECK(v0->at(0).second == 1.0);
    CHECK(v1->at(0).second == 11.0);
    CHECK(vn->at(0).second == 101.0);
    std::filesystem::remove_all(dir);
}

TEST_CASE("statistics: local/global merge, scalars, annotation, results written to a run directory") {
    Network net({.seed = 1});
    std::vector<Event> log;
    auto a = add_scripted(net, "a");
    const ObjId m1 = add_proc(net, "n1", "a", "a");
    const ObjId m2 = add_proc(net, "n2", "a", "a");
    a->on_init = [&](Process& p) {
        auto l = *op_stat_reg("G.Local", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
        auto g = *op_stat_reg("G.Shared", OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
        auto d = *op_stat_reg("G.Dim", 3, OPC_STAT_LOCAL);
        REQUIRE(*op_stat_reg("G.Local", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL) == l);  // idempotent
        REQUIRE(op_stat_valid(l));
        REQUIRE(op_stat_annotate(l, "note"));
        const double who = p.module().objid() == m1 ? 1.0 : 2.0;
        REQUIRE(op_stat_write(l, who));
        REQUIRE(op_stat_write_t(g, who, sec(0.5)));
        REQUIRE(op_stat_write(g, who * 10));
        REQUIRE(op_stat_write(d, 3.0));
        REQUIRE(op_stat_scalar_write("Final", who));
        REQUIRE(!op_stat_write(Stathandle{}, 1.0));
        REQUIRE(!op_stat_reg("", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL));
    };
    REQUIRE(net.run_until(sec(1)));
    REQUIRE(net.errors().empty());
    REQUIRE(net.local_stat(m1, "G.Local"));
    CHECK(*net.local_stat(m1, "G.Local") == std::vector<Sample>{{SimTime{}, 1.0}});
    CHECK(*net.local_stat(m2, "G.Local") == std::vector<Sample>{{SimTime{}, 2.0}});
    CHECK(net.local_stat(m2, "G.Dim", 3)->size() == 1);
    CHECK(net.local_stat(m2, "G.Dim") == nullptr);
    CHECK(net.module(m1)->find_stat("G.Local")->annotation == "note");
    // merged by (time, module objid, order): t=0 writes first (m1 then m2), then the t=0.5 ones
    CHECK(net.global_stat("G.Shared") ==
          std::vector<Sample>{{SimTime{}, 10.0}, {SimTime{}, 20.0}, {sec(0.5), 1.0}, {sec(0.5), 2.0}});
    CHECK(net.global_stat_names() == std::vector<std::string>{"G.Shared"});
    REQUIRE(net.scalars().size() == 2);
    CHECK(net.scalars()[0].owner == "n1.a");
    CHECK(net.scalars()[1].value == 2.0);

    const auto dir = std::filesystem::temp_directory_path() / ("netlab_process_kp_" + std::to_string(::getpid()));
    std::filesystem::remove_all(dir);
    auto w = results::RunWriter::create(dir, results::RunMeta{.run_id = 1, .seed = 1});
    REQUIRE(w);
    REQUIRE(net.write_results(*w));
    REQUIRE(w->close());
    auto run = results::RunReader::open(dir);
    REQUIRE(run);
    auto v = run->open_vector("n1.a", "G.Local");
    REQUIRE(v);
    // Two rows, not one: a local statistic's series opens with the row at t = 0 carrying no value,
    // which is not a sample (tests/test_series_bounds.cpp has the rule and the measurement).
    CHECK(v->size() == 2);
    CHECK(std::isnan(v->at(0).second));
    CHECK(v->at(1) == std::pair<std::int64_t, double>{0, 1.0});
    auto gv = run->open_vector(std::string(Network::kGlobalOwner), "G.Shared");
    REQUIRE(gv);
    CHECK(gv->size() == 4);  // a global statistic has no opening row
    auto dv = run->open_vector("n2.a", "G.Dim [3]");
    REQUIRE(dv);
    CHECK(dv->size() == 2);
    CHECK(run->scalars().records().size() == 2);
    CHECK(run->scalars().find("n2.a", "Final")->value == 2.0);
    std::filesystem::remove_all(dir);
}

TEST_CASE("op_stat_rename gives a display name without changing the series key") {
    // The pattern BGP needs (sim/docs/spec-bgp.md 16.1): one registered name with several
    // indices, each index renamed to its own display name.
    Network net({.seed = 1});
    auto a = add_scripted(net, "a");
    const ObjId m = add_proc(net, "n1", "a", "a");
    std::vector<int> failed;
    a->on_init = [&](Process&) {
        auto total = *op_stat_reg("BGP.Traffic Sent (packets/sec)", 0, OPC_STAT_LOCAL);
        auto updates = *op_stat_reg("BGP.Traffic Sent (packets/sec)", 1, OPC_STAT_LOCAL);
        if (!op_stat_rename(total, "Traffic Sent (packets/sec)")) failed.push_back(__LINE__);
        if (!op_stat_rename(updates, "Updates Sent (packets/sec)")) failed.push_back(__LINE__);
        if (!op_stat_write(updates, 1.0)) failed.push_back(__LINE__);
        if (!op_stat_write(updates, 0.0)) failed.push_back(__LINE__);
        // An invalid handle and an empty name are refused.
        if (op_stat_rename(Stathandle{}, "x")) failed.push_back(__LINE__);
        if (op_stat_rename(total, "")) failed.push_back(__LINE__);
    };
    REQUIRE(net.run_until(sec(1)));
    INFO("failed check lines: " << [&] { std::string t; for (int l : failed) t += std::to_string(l) + " "; return t; }());
    CHECK(failed.empty());
    const ProcessorModule* mod = net.module(m);
    REQUIRE(mod != nullptr);
    const auto* t0 = mod->find_stat("BGP.Traffic Sent (packets/sec)", 0);
    const auto* t1 = mod->find_stat("BGP.Traffic Sent (packets/sec)", 1);
    REQUIRE(t0 != nullptr);
    REQUIRE(t1 != nullptr);
    CHECK(t0->display_name == "Traffic Sent (packets/sec)");
    CHECK(t0->shown_name() == "Traffic Sent (packets/sec)");
    CHECK(t1->shown_name() == "Updates Sent (packets/sec)");
    // The registration name is still the key, so the already-written series is not orphaned.
    CHECK(t1->name == "BGP.Traffic Sent (packets/sec)");
    REQUIRE(net.local_stat(m, "BGP.Traffic Sent (packets/sec)", 1));
    CHECK(net.local_stat(m, "BGP.Traffic Sent (packets/sec)", 1)->size() == 2);
    // A statistic that was never renamed shows its registration name.
    const auto* plain = mod->find_stat("BGP.Traffic Sent (packets/sec)", 0);
    CHECK(plain->name == "BGP.Traffic Sent (packets/sec)");
}

TEST_CASE("typed indexed-field KPs, queue timestamps, stream indices and the new scalars") {
    Network net({.seed = 1});
    auto a = add_scripted(net, "a");
    auto b = add_scripted(net, "b");
    packet::FormatDef fd;
    fd.name = "typed";
    fd.fields = {packet::FieldDef::uint_("u", 64), packet::FieldDef::int_("i", 32),
                 packet::FieldDef::real("d"), packet::FieldDef::packet("inner"),
                 packet::FieldDef::uint_("narrow", 8)};
    REQUIRE(net.formats().add(fd));
    const ObjId am = add_proc(net, "n", "a", "a", 0, ModuleKind::Queue);
    const ObjId bm = add_proc(net, "n", "b", "b");
    REQUIRE(net.add_stream(am, bm, StreamAttrs{.src_index = 0, .dest_index = 3}));
    REQUIRE(net.add_stream(bm, am, StreamAttrs{.src_index = 2, .dest_index = 1}));
    bool ok = true;
    int nth = 0, first_bad = -1;
    auto check = [&](bool c) {
        ++nth;
        if (!c && first_bad < 0) first_bad = nth;
        ok = ok && c;
    };
    int cleared = -1;
    std::uint64_t ev_seen = 1234;
    a->on_init = [&](Process&) {
        auto pk = op_pk_create_fmt("typed");
        REQUIRE(pk);
        check(*op_pk_name_to_index("typed", "d") == 2 && !op_pk_name_to_index("typed", "nope").has_value());
        check(!op_pk_name_to_index("nosuch", "d").has_value());
        check(op_pk_fd_set_int32(*pk, 0, 7).has_value() && *op_pk_fd_get_int32(*pk, 0) == 7);
        check(op_pk_fd_set_int64(*pk, 1, -9).has_value() && *op_pk_fd_get_int64(*pk, 1) == -9);
        check(op_pk_fd_set_dbl(*pk, 2, 1.5).has_value() && *op_pk_fd_get_dbl(*pk, 2) == 1.5);
        check(op_pk_fd_set_objid(*pk, 0, 12).has_value() && *op_pk_fd_get_objid(*pk, 0) == 12);
        check(op_pk_fd_set_pkid(*pk, 0, 34).has_value() && *op_pk_fd_get_pkid(*pk, 0) == 34);
        int local = 5;
        check(op_pk_fd_set_ptr(*pk, 0, &local).has_value() && *op_pk_fd_get_ptr(*pk, 0) == &local);
        check(*op_pk_fd_access_ptr(*pk, 0) == &local && *op_pk_fd_access_read_only_ptr(*pk, 0) == &local);
        check(op_pk_fd_set_info(*pk, 0, nullptr).has_value());
        check(op_pk_fd_set_ptr(*pk, 2, &local).error() == KpError::TypeMismatch);
        check(!op_pk_fd_set_ptr(*pk, 4, &local).has_value());  // an 8-bit field cannot hold it
        check(op_pk_fd_set_int32(*pk, 9, 1).error() == KpError::NotFound);
        // nested packet through the typed field family
        auto inner = op_pk_create(80);
        REQUIRE(inner);
        const packet::PacketId inner_id = inner->id();
        check(op_pk_fd_set_pkt(*pk, 3, std::move(*inner)).has_value());
        auto got = op_pk_fd_get_pkt(*pk, 3);
        check(got && got->id() == inner_id && !op_pk_fd_get_pkt(*pk, 3).has_value());
        (void)op_pk_destroy(*got);

        // queue timestamps live with the packet
        check(!op_q_insert_time(*pk).has_value());
        check(*op_subq_pk_insert(0, *op_pk_copy(*pk), OPC_QPOS_TAIL) == OPC_QINS_OK);
        auto head = op_subq_pk_access(0, OPC_QPOS_HEAD);
        REQUIRE(head);
        check(*op_q_insert_time(**head) == SimTime{} && *op_q_wait_time(**head) == SimTime{});
        (void)op_subq_flush(0);

        check(*op_strm_max_index_in() == 1 && *op_strm_max_index_out() == 0);
        ev_seen = op_ev_count();
        auto h = op_stat_reg("G.S", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
        REQUIRE(h);
        check(*op_stat_read(*h) == OPC_DBL_INVALID);
        check(op_stat_write(*h, 4.0).has_value() && *op_stat_read(*h) == 4.0);
        void* mem = op_prg_mem_alloc(8);
        mem = op_prg_mem_realloc(mem, 64);
        check(mem != nullptr);
        check(op_prg_mem_realloc(mem, 0) == nullptr);
        check(op_ima_obj_attr_get_color().error() == KpError::Unimplemented);
        // as the reference's no-animation kernel answers (op_kp_cover.h:182-184)
        check(op_anim_macro_create().value() == OPC_ANIM_ID_NIL && op_anim_macro_close().has_value());
        check(op_pk_bcast_unique().error() == KpError::Unimplemented);
        net.set_sim_attr("duration", AttrValue{std::string("2.5")});
        check(*op_ima_sim_attr_get_dbl("duration") == 2.5 && !op_ima_sim_attr_get_dbl("x").has_value());
        (void)op_pk_destroy(*pk);

        // three self interrupts, then clear them all again
        for (int i = 1; i <= 3; ++i) REQUIRE(op_intrpt_schedule_self(sec(i), i));
        cleared = static_cast<int>(*op_intrpt_clear_self());
    };
    REQUIRE(net.run_until(sec(4)));
    INFO("first failing check: " << first_bad);
    CHECK(ok);
    CHECK(cleared == 3);
    CHECK(ev_seen <= net.sim().events_executed());  // op_ev_count reports the kernel's counter
    CHECK(net.sim().events_executed() > 0);
    CHECK(net.module(am)->interrupts_handled() == 1);  // begsim only: the self interrupts were cleared
}

TEST_CASE("attribute defaults and symbolic values come from the process model") {
    Network net({.seed = 1});
    models::register_std_models(net.models());
    ModuleAttrs sa;
    sa.process_model = "simple_source";
    const ObjId n = *net.add_node("n", 0);
    const ObjId src = *net.add_module(n, "gen", ModuleKind::Processor, sa);
    // the model's defaults are published, with the real values and units
    CHECK(*net.attr(src, "Packet Interarrival Time") == AttrValue{std::string("constant (1.0)")});
    CHECK(*net.attr(src, "Packet Size") == AttrValue{std::string("constant (1024)")});
    CHECK(*net.attr(src, "Start Time") == AttrValue{10.0});
    CHECK(*net.attr(src, "Stop Time") == AttrValue{std::string("Infinity")});
    // "Infinity" is this attribute's symbol for -1.0, which is what a model compares against
    CHECK(net.attr_symbol(src, "Stop Time", "Infinity") == -1.0);
    CHECK(net.attr_symbol(src, "Start Time", "Infinity") == -1.0);
    CHECK(!net.attr_symbol(src, "Packet Size", "Infinity").has_value());
    CHECK(!net.attr_symbol(src, "Stop Time", "Nope").has_value());

    double stop = 0, start = 0;
    bool thousands = false;
    auto probe = add_scripted(net, "probe");
    const ObjId pm = add_proc(net, "n", "probe", "probe");
    net.set_attr(pm, "rate", AttrValue{std::string("9,600")});
    probe->on_init = [&](Process&) {
        REQUIRE(op_ima_obj_attr_get(src, "Stop Time", stop));
        REQUIRE(op_ima_obj_attr_get(src, "Start Time", start));
        double rate = 0;
        thousands = op_ima_obj_attr_get(pm, "rate", rate).has_value() && rate == 9600.0;
    };
    REQUIRE(net.run_until(sec(1)));
    CHECK(stop == -1.0);
    CHECK(start == 10.0);
    CHECK(thousands);  // OPNET stores "9,600" next to the number; the separator still parses
}

TEST_CASE("every object answers its own `name`, which is the attribute the reference reads most") {
    // 177 of the single-line `op_ima_obj_attr_get (<obj>, "<attr>", ...)` call sites in the 555
    // reference sources read "name" -- more than three times the next attribute -- and every one of
    // them answered KpError::NotFound until this was added, because `name` was the one intrinsic
    // attribute Network did not publish. `ip/ip_arp_v4.pr.c:3178` is the idiom checked below.
    Network net({.seed = 1});
    auto probe = add_scripted(net, "probe");
    const ObjId pm = add_proc(net, "station", "mac", "probe");
    const ObjId node = *net.find_child(0, ObjType::Node, "station");

    // Outside a process, through the Network itself: node, module and the root. REQUIRE on the
    // first, so that a regression reports a missing attribute rather than aborting on an empty
    // optional -- which is what it did when this was negative-tested against the old behaviour.
    REQUIRE(net.attr(node, "name").has_value());
    CHECK(*net.attr(node, "name") == AttrValue{std::string("station")});
    CHECK(*net.attr(pm, "name") == AttrValue{std::string("mac")});
    CHECK(*net.attr(0, "name") == AttrValue{std::string("top")});
    CHECK(net.attr_exists(pm, "name"));
    // An object id the network does not have falls through to the store, which does not have it
    // either: a non-existent object must not acquire a name.
    CHECK_FALSE(net.attr(static_cast<ObjId>(1u << 20), "name").has_value());
    CHECK_FALSE(net.attr_exists(static_cast<ObjId>(1u << 20), "name"));
    // Nothing is shadowed: the other intrinsics still read from the store.
    CHECK(*net.attr(pm, "process model") == AttrValue{std::string("probe")});

    std::string own, parent, from_str;
    bool exists = false, is_str = false;
    probe->on_init = [&](Process&) {
        const ObjId self = *op_id_self();
        is_str = op_ima_obj_attr_get(self, "name", own).has_value();
        // The reference's own idiom: the containing node's name through op_topo_parent.
        (void)op_ima_obj_attr_get(*op_topo_parent(self), "name", parent);
        exists = *op_ima_obj_attr_exists(self, "name");
        from_str = op_ima_obj_attr_get_str(self, "name").value_or("<none>");
    };
    REQUIRE(net.run_until(sec(1)));
    CHECK(is_str);
    CHECK(own == "mac");
    CHECK(parent == "station");
    CHECK(exists);
    CHECK(from_str == "mac");
}

TEST_CASE("simple_source statistics, interarrival default and size rounding") {
    Network net({.seed = 4});
    models::register_std_models(net.models());
    ModuleAttrs sa;
    sa.process_model = "simple_source";
    const ObjId n = *net.add_node("n", 0);
    const ObjId src = *net.add_module(n, "gen", ModuleKind::Processor, sa);
    std::vector<Event> log;
    auto consumer = add_scripted(net, "consumer", &log);
    const ObjId dst = add_proc(net, "n", "consumer", "consumer");
    (void)consumer;
    REQUIRE(net.add_stream(src, dst, StreamAttrs{.src_index = 0, .dest_index = 0}));
    net.set_attr(src, "Start Time", AttrValue{0.0});
    net.set_attr(src, "Packet Size", AttrValue{std::string("uniform (100.5, 100.5)")});
    REQUIRE(net.run_until(sec(4.5)));
    REQUIRE(net.errors().empty());
    // default interarrival is constant (1.0): packets at 0, 1, 2, 3, 4 s
    std::vector<double> times;
    for (const Event& e : log) times.push_back(e.time.seconds());
    CHECK(times == std::vector<double>{0, 1, 2, 3, 4});
    for (const Event& e : log) CHECK(e.pk_bits == 101);  // ceil(100.5), not llround

    const auto* bits = net.local_stat(src, "Generator.Traffic Sent (bits/sec)");
    const auto* pkts = net.local_stat(src, "Generator.Traffic Sent (packets/sec)");
    const auto* size = net.local_stat(src, "Generator.Packet Size (bits)");
    const auto* gap = net.local_stat(src, "Generator.Packet Interarrival Time (secs)");
    REQUIRE((bits && pkts && size && gap));
    CHECK(bits->size() == 10);  // value then 0.0 per packet
    CHECK(pkts->size() == 10);
    CHECK(size->size() == 5);
    CHECK((*size)[0].value == 101.0);
    CHECK(gap->size() == 5);
    CHECK((*gap)[0].value == 1.0);
    // and none of bursty_source's statistic names
    CHECK(net.local_stat(src, "Traffic Source.Traffic Sent (packets)") == nullptr);
    CHECK(net.global_stat_names().empty());
}

// ---- which statistics a run collects (findings U1 and K5) -------------------------------------

TEST_CASE("U1 the statistic selection is additive by default and exhaustive only behind the switch") {
    // The reference's probe file is an EXHAUSTIVE request list: a statistic it does not name is not
    // collected, and a model finds that out by registering the statistic and testing the handle it
    // gets back. `ip_dispatch.pr.c:11939-11942` says so outright -- "Check if this stat has been
    // requested for this node. The only way to do that is to register the statistic and check the
    // validity of the returned stathandle" -- and then at `:11948` returns without building its
    // table at all when neither of its two statistics was asked for.
    //
    // Ours answered "is this handle well-formed?", which is true for every handle, so the question
    // had no answer to give. Decided 2026-12-19: the selection stays ADDITIVE by default, so no
    // scenario written before this goes quiet, and the reference's behaviour is a switch.
    SECTION("additive: a statistic nobody named is still collected") {
        Network net({.seed = 1});
        auto a = add_scripted(net, "a");
        const ObjId m = add_proc(net, "n1", "a", "a");
        a->on_init = [](Process& p) {
            auto h = *op_stat_reg("G.Nobody asked", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
            CHECK(op_stat_valid(h));
            CHECK(op_stat_write(h, 1.0));
            (void)p;
        };
        REQUIRE(net.run_until(sec(1)));
        CHECK(net.local_stat(m, "G.Nobody asked", OPC_STAT_INDEX_NONE) != nullptr);
    }
    SECTION("exhaustive: only what the selection names is collected") {
        Network net({.seed = 1});
        net.set_statistics_exhaustive(true);
        net.request_statistic("n1.a", "G.Wanted");
        auto a = add_scripted(net, "a");
        const ObjId m = add_proc(net, "n1", "a", "a");
        int work_done = 0;
        a->on_init = [&](Process& p) {
            auto want = *op_stat_reg("G.Wanted", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
            auto skip = *op_stat_reg("G.Unwanted", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
            CHECK(op_stat_valid(want));
            // The nil handle, which is what the reference hands back for a statistic that is not
            // being probed (`oms_dim_stat_support.ex.c:395-400` frees and nulls it).
            CHECK_FALSE(op_stat_valid(skip));
            // And this is what the answer is FOR: a model skips the work behind an uncollected
            // statistic instead of computing a number nobody will read.
            if (op_stat_valid(skip)) ++work_done;
            CHECK(op_stat_write(want, 1.0));
            (void)p;
        };
        REQUIRE(net.run_until(sec(1)));
        CHECK(work_done == 0);
        CHECK(net.local_stat(m, "G.Wanted", OPC_STAT_INDEX_NONE) != nullptr);
        // Not merely unwritten: never registered, so it is absent from the results too.
        CHECK(net.local_stat(m, "G.Unwanted", OPC_STAT_INDEX_NONE) == nullptr);
    }
    SECTION("the owner a selection matches is the one the results file prints") {
        // A global statistic belongs to no object, so it is named by `kGlobalOwner` -- the same
        // string `write_results` opens its vectors under, so a selection reads like the output.
        Network net({.seed = 1});
        net.set_statistics_exhaustive(true);
        net.request_statistic(std::string(Network::kGlobalOwner), "G.Shared");
        net.request_statistic("n2.a", "G.Mine");
        auto a = add_scripted(net, "a");
        const ObjId m1 = add_proc(net, "n1", "a", "a");
        const ObjId m2 = add_proc(net, "n2", "a", "a");
        REQUIRE(m1 != m2);
        a->on_init = [&](Process& p) {
            CHECK(op_stat_valid(*op_stat_reg("G.Shared", OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL)));
            // "n2.a" names one module, so the other one does not get the statistic -- the selection
            // is per owner, not per name.
            const bool mine = p.module().objid() == m2;
            CHECK(op_stat_valid(*op_stat_reg("G.Mine", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL)) == mine);
        };
        REQUIRE(net.run_until(sec(1)));
    }
}

TEST_CASE("U1 a suppressed statistic is not collected even when the selection is additive") {
    // The third selection state. `StatMode::Disabled` keeps the scalar and drops the vector, which
    // is a weaker thing and had to keep its meaning so that an already-written scenario file still
    // means what it said; "not collected at all" is this.
    Network net({.seed = 1});
    net.suppress_statistic("*", "G.Hidden");  // "*" owner: every module in the run
    auto a = add_scripted(net, "a");
    const ObjId m = add_proc(net, "n1", "a", "a");
    a->on_init = [](Process& p) {
        CHECK_FALSE(op_stat_valid(*op_stat_reg("G.Hidden", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL)));
        // Additive otherwise: suppression names one statistic and says nothing about the rest.
        CHECK(op_stat_valid(*op_stat_reg("G.Visible", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL)));
        (void)p;
    };
    REQUIRE(net.run_until(sec(1)));
    CHECK(net.local_stat(m, "G.Hidden", OPC_STAT_INDEX_NONE) == nullptr);
    CHECK(net.local_stat(m, "G.Visible", OPC_STAT_INDEX_NONE) != nullptr);
}

TEST_CASE("op_pk_tree_id names the root of the copy tree at every depth") {
    // Finding K9. Ours agreed for an original and for one copy and diverged from the second copy
    // on, because it answered with the immediate parent's id. What settles it is
    // `umts/umts_support.ex.c:4213-4223` together with `:4134`: a tree id stored from an earlier
    // packet is compared against an arriving one to recognise duplicates that, in that file's own
    // words at `:4242-4243`, "occur when repeaters are in the network, copying and transmitting
    // downlink packets". A repeater's copy is itself a copy, so under an immediate-parent reading
    // two duplicates that reached one receiver through different repeaters could never match and
    // the mechanism those lines exist for would never fire.
    Network net({.seed = 1});
    auto a = add_scripted(net, "a");
    (void)add_proc(net, "n", "a", "a");
    packet::PacketId root = 0, t1 = 0, t2 = 0, t3 = 0, sibling_tree = 0, fresh_tree = 0, fresh_id = 0;
    a->on_init = [&](Process&) {
        auto p0 = *op_pk_create(8);
        root = p0.id();
        auto p1 = *op_pk_copy(p0);
        auto p2 = *op_pk_copy(p1);
        auto p3 = *op_pk_copy(p2);
        auto sib = *op_pk_copy(p1);  // a second child of the first copy
        t1 = *op_pk_tree_id(p1);
        t2 = *op_pk_tree_id(p2);
        t3 = *op_pk_tree_id(p3);
        sibling_tree = *op_pk_tree_id(sib);
        auto fresh = *op_pk_create(8);
        fresh_id = fresh.id();
        fresh_tree = *op_pk_tree_id(fresh);
        // the immediate parent is still available and still the immediate parent
        CHECK(p2.parent_id() == p1.id());
        CHECK(p1.parent_id() == root);
        for (auto* q : {&p0, &p1, &p2, &p3, &sib, &fresh}) (void)op_pk_destroy(*q);
    };
    REQUIRE(net.run_until(SimTime::from_seconds(1)));
    CHECK(t1 == root);
    CHECK(t2 == root);  // the first copy's id without the fix
    CHECK(t3 == root);  // the second copy's id without the fix
    // Two packets several copies apart, through different branches, still match -- which is the
    // whole point of the UMTS duplicate test.
    CHECK(sibling_tree == t3);
    // A packet that was never copied is its own root.
    CHECK(fresh_tree == fresh_id);
}

TEST_CASE("R2: a log handle's entry budget is image-wide and spent on the sorted order") {
    // Finding R2. `op_prg_log_handle_create`'s last argument used to be discarded here, so a
    // model that wanted the reference's per-handle budget had to count its own entries -- and
    // counted them per module, where the reference's handle is a file-level global created once
    // per simulation image (`rip/rip_notif_log_support.ex.c:60`, `:69-72`, `:94-125`) whose
    // budget the whole network shares.
    //
    // Two modules, one handle identity, a budget of three: three lines survive out of the six
    // offered, and they are the first three in (time, module objid, sequence) order -- the key
    // `logs()` sorts on -- not the first three to arrive.
    Network net({.seed = 1});
    auto a = add_scripted(net, "a");
    const ObjId m1 = add_proc(net, "n1", "p", "a");
    const ObjId m2 = add_proc(net, "n2", "p", "a");
    int limit = 0;
    a->on_init = [&](Process&) {
        auto h = op_prg_log_handle_create(0, "Protocol", "Test/Timeouts", 3);
        REQUIRE(h.has_value());
        limit = h->max_entries;
        for (int i = 0; i < 3; ++i) {
            (void)op_prg_log_entry_write(*h, "entry " + std::to_string(i));
        }
        // A second handle with the same identity is the same budget, not another one.
        auto h2 = op_prg_log_handle_create(0, "Protocol", "Test/Timeouts", 3);
        REQUIRE(h2.has_value());
        (void)op_prg_log_entry_write(*h2, "extra");
    };
    REQUIRE(net.run_until(SimTime::from_seconds(1)));
    CHECK(limit == 3);
    std::vector<std::string> kept;
    for (const std::string& l : net.logs()) {
        if (l.find("[Protocol/Test/Timeouts]") != std::string::npos) kept.push_back(l);
    }
    CHECK(kept.size() == 3);
    CHECK(net.logs_capped() == 5);
    // The survivors are the lower-objid module's, because that is what the sort puts first.
    const std::string lower = net.hname(m1 < m2 ? m1 : m2);
    for (const std::string& l : kept) CHECK(l.starts_with(lower));
}

TEST_CASE("R2: a handle created without a budget is still unlimited") {
    // Every handle in the tree that does not ask for a budget gets 0, which must keep meaning
    // "no limit" -- otherwise this change would silently truncate every other module's log.
    Network net({.seed = 1});
    auto a = add_scripted(net, "a");
    (void)add_proc(net, "n", "p", "a");
    a->on_init = [&](Process&) {
        auto h = op_prg_log_handle_create(0, "Protocol", "Test/Unlimited");
        REQUIRE(h.has_value());
        CHECK(h->max_entries == 0);
        for (int i = 0; i < 200; ++i) (void)op_prg_log_entry_write(*h, "entry " + std::to_string(i));
    };
    REQUIRE(net.run_until(SimTime::from_seconds(1)));
    std::size_t kept = 0;
    for (const std::string& l : net.logs()) {
        if (l.find("[Protocol/Test/Unlimited]") != std::string::npos) ++kept;
    }
    CHECK(kept == 200);
    CHECK(net.logs_capped() == 0);
}

TEST_CASE("K7 numbered fields outside the format: the three reference idioms, end to end") {
    // Finding K7. The reference's indexed-field API addresses a sparse map, not the format's array.
    // `include/ip_dgram_sup.h:35-38` reserves three indices under the comment "Numbered fields of
    // zero length used for special purposes" -- `IPC_DGRAM_FD_INDEX_VRF_INDEX 1000`,
    // `IPC_DGRAM_FD_INDEX_ROUTE_RECORD 500`, `IPC_DGRAM_FD_INDEX_6PE 501` -- and
    // `include/oms_rr.h:51` pins 500 again for the route recorder, warning at `:48-50` that "care
    // must be taken to ensure that this field is not overwritten with other information".
    // Ours was a dense array bounded by the registered format, so all three were unportable.
    constexpr std::size_t kVrfIndex = 1000;
    constexpr std::size_t kRouteRecord = 500;
    constexpr std::size_t k6Pe = 501;

    Network net({.seed = 1});
    auto a = add_scripted(net, "a");
    packet::FormatDef fd;
    fd.name = "ip_dgram_v4_k7";
    // Two fields, as `ip/ip_dgram_v4.pk.m` reduced to the idiom: a 160-bit header and a
    // zero-charged `data`. Every index from 2 up is therefore outside the format.
    fd.fields = {packet::FieldDef::bytes("fields", 160), packet::FieldDef::packet_sized("data", 0)};
    REQUIRE(net.formats().add(fd));
    (void)add_proc(net, "n", "a", "a");

    bool set_ok = false, read_back = false, size_unmoved = false, is_set_before = true, is_set_after = false;
    bool strip_ok = false, gone_after_strip = true, strip_twice = true, three_at_once = false;
    bool max_index_is_vrf = false, ptr_round_trip = false, three_arg_still_refused = false;
    std::uint64_t size_with_fields = 0;

    a->on_init = [&](Process&) {
        auto pk = *op_pk_create_fmt("ip_dgram_v4_k7");
        const std::uint64_t base = op_pk_total_size_get(pk).value_or(0);

        // `ip/ip_rte_support.ex.c:12202` asks before reading, on a packet that may carry none.
        is_set_before = op_pk_fd_is_set(pk, kVrfIndex).value_or(false);

        // `ip/ip_encap_v4.pr.c:509` and `mpls/mpls_mgr.pr.c:4203-4204`:
        //   op_pk_fd_set_int32 (pkptr, IPC_DGRAM_FD_INDEX_VRF_INDEX, v, 0 /* pseudo-field, no size */)
        set_ok = op_pk_fd_set_int32(pk, kVrfIndex, 7, 0).has_value();
        is_set_after = op_pk_fd_is_set(pk, kVrfIndex).value_or(false);
        // value_or rather than a bare dereference: this test has to stay well defined when the
        // production change is reverted for the falsification run, where every read fails.
        read_back = op_pk_fd_get_int32(pk, kVrfIndex).value_or(0) == 7;
        // "Of zero length": the datagram's size does not move.
        size_unmoved = op_pk_total_size_get(pk).value_or(0) == base;

        // `ip/ip_rte_support.ex.c:12214`: once the table is chosen the field is stripped, so the
        // next node does not read a locally significant value.
        strip_ok = op_pk_fd_strip(pk, kVrfIndex).has_value();
        gone_after_strip = op_pk_fd_is_set(pk, kVrfIndex).value_or(false);
        strip_twice = op_pk_fd_strip(pk, kVrfIndex).has_value();

        // All three reserved indices at once, plus the route record's pointer field:
        // `utilities/oms/oms_rr.ex.c:348` sets index 500 with op_pk_fd_set_ptr and size 0, and
        // `:363` reads it straight back with op_pk_fd_access_ptr.
        int rr_info = 11;
        three_at_once = op_pk_fd_set_int32(pk, kVrfIndex, 3, 0).has_value() &&
                        op_pk_fd_set_ptr(pk, kRouteRecord, &rr_info, 0).has_value() &&
                        op_pk_fd_set_int32(pk, k6Pe, 1, 0).has_value();
        ptr_round_trip = op_pk_fd_access_ptr(pk, kRouteRecord).value_or(nullptr) == &rr_info &&
                         op_pk_fd_access_read_only_ptr(pk, kRouteRecord).value_or(nullptr) == &rr_info;
        size_with_fields = op_pk_total_size_get(pk).value_or(0);
        // The largest index the packet carries is now the VRF index, not the format's last field.
        max_index_is_vrf = op_pk_fd_max_index(pk).value_or(0) == kVrfIndex;

        // The three-argument form is OURS, not the reference's, and still refuses an index past
        // the format: creating a field without saying its size would turn a model's off-by-one
        // into a silent new field.
        const auto three_arg = op_pk_fd_set_int32(pk, kVrfIndex, 1);
        three_arg_still_refused = !three_arg.has_value() && three_arg.error() == KpError::NotFound;

        (void)op_pk_destroy(pk);
    };
    REQUIRE(net.run_until(SimTime::from_seconds(1)));

    CHECK_FALSE(is_set_before);
    CHECK(set_ok);
    CHECK(is_set_after);
    CHECK(read_back);
    CHECK(size_unmoved);
    CHECK(strip_ok);
    CHECK_FALSE(gone_after_strip);
    CHECK_FALSE(strip_twice);  // nothing left to strip
    CHECK(three_at_once);
    CHECK(ptr_round_trip);
    CHECK(size_with_fields == 160);  // three numbered fields, all of zero length
    CHECK(max_index_is_vrf);
    CHECK(three_arg_still_refused);
}

TEST_CASE("K7 a numbered field of a declared size is charged it, and rides a copy") {
    Network net({.seed = 1});
    auto a = add_scripted(net, "a");
    (void)add_proc(net, "n", "a", "a");
    std::uint64_t sized = 0, after_strip = 0, on_copy = 0;
    bool copy_has_it = false, original_kept_it = false;
    a->on_init = [&](Process&) {
        auto pk = *op_pk_create(80);  // formatless: every index is a numbered field
        // `rsvp/rsvp_msg_support.ex.c:331-332` is this shape, a structure field with an explicit
        // width; the size argument is the field's contribution.
        (void)op_pk_fd_set_int64(pk, 0, 5, 48);
        sized = op_pk_total_size_get(pk).value_or(0);
        auto cp = *op_pk_copy(pk);
        on_copy = op_pk_total_size_get(cp).value_or(0);
        copy_has_it = op_pk_fd_is_set(cp, 0).value_or(false);
        (void)op_pk_fd_strip(cp, 0);
        original_kept_it = op_pk_fd_is_set(pk, 0).value_or(false);
        (void)op_pk_fd_strip(pk, 0);
        after_strip = op_pk_total_size_get(pk).value_or(0);
        (void)op_pk_destroy(pk);
        (void)op_pk_destroy(cp);
    };
    REQUIRE(net.run_until(SimTime::from_seconds(1)));
    CHECK(sized == 80 + 48);  // the bulk of a formatless packet plus the numbered field
    CHECK(on_copy == 80 + 48);
    CHECK(copy_has_it);
    CHECK(original_kept_it);  // stripping the copy left the original alone
    CHECK(after_strip == 80);
}


TEST_CASE("K10 op_pk_total_size_set solves for the bulk and refuses a total below the structure") {
    // Finding K10. The reference installs a total by adjusting the unstructured bulk and leaving
    // every declared field size alone, so a total smaller than the structure already occupies
    // cannot be expressed and the call FAILS. Five of its six cited call sites test the return
    // value for exactly that: `ethernet/ethernet_mac_v2.pr.c:1391` warns ("Unable to set total
    // size of outgoing frame"), `ip/ip_rte_support.ex.c:5077` and `:5139` call `error_proc`
    // ("Unable to set size of fragment." / "... of final fragment."),
    // `applications/tpal_app_support.ex.c:307` prints and `:459` calls `op_sim_end`; only
    // `rsvp/rsvp_msg_support.ex.c:332` ignores it. Ours solved for this layer's structural
    // override and cleared the bulk, so it failed only when the total was below the payload.
    Network net({.seed = 1});
    auto a = add_scripted(net, "a");
    packet::FormatDef fd;
    fd.name = "k10_hdr";
    // 160 declared bits plus a pseudo string -- the shape of `applications/gna.pk.m`'s
    // `app name`: it holds a value and the packet is charged nothing for it.
    fd.fields = {packet::FieldDef::bytes("header", 160), packet::FieldDef::string_pseudo("app name")};
    REQUIRE(net.formats().add(fd));
    (void)add_proc(net, "n", "a", "a");

    bool set_ok = false, below_structure_refused = false, at_structure_ok = false;
    bool write_does_not_move_total = false, payload_counted = false, with_payload_refused = false;
    std::uint64_t total = 0, bulk = 0, after_write = 0;

    a->on_init = [&](Process&) {
        auto pk = *op_pk_create_fmt("k10_hdr");
        // The structural size is the 160 declared bits; the pseudo field adds nothing.
        set_ok = op_pk_total_size_set(pk, 800).has_value();
        total = op_pk_total_size_get(pk).value_or(0);
        // Solved for the bulk, not for the structural size: the 160 declared bits still count.
        bulk = op_pk_bulk_size_get(pk).value_or(0);

        // A later write to the value-carrying field does not move the total, which is the whole
        // point of the reference declaring it with size 0.
        (void)op_pk_nfd_set(pk, "app name", packet::Value{std::string(400, 'x')});
        after_write = op_pk_total_size_get(pk).value_or(0);
        write_does_not_move_total = after_write == total;

        // Below the structure: refused, where ours used to obey.
        below_structure_refused = !op_pk_total_size_set(pk, 159).has_value();
        // Exactly the structure: accepted, with no bulk left.
        at_structure_ok = op_pk_total_size_set(pk, 160).has_value() &&
                          op_pk_bulk_size_get(pk).value_or(1) == 0 &&
                          op_pk_total_size_get(pk).value_or(0) == 160;

        // The encapsulated payload counts towards what the total must cover, as it always did.
        auto inner = *op_pk_create(240);
        (void)op_pk_encap(pk, std::move(inner));
        payload_counted = op_pk_total_size_set(pk, 160 + 240 + 8).has_value() &&
                          op_pk_bulk_size_get(pk).value_or(0) == 8;
        with_payload_refused = !op_pk_total_size_set(pk, 160 + 239).has_value();
        (void)op_pk_destroy(pk);
    };
    REQUIRE(net.run_until(SimTime::from_seconds(1)));

    CHECK(set_ok);
    CHECK(total == 800);
    CHECK(bulk == 640);  // 800 - 160: the declared fields are kept, not replaced
    CHECK(after_write == 800);
    CHECK(write_does_not_move_total);
    CHECK(below_structure_refused);
    CHECK(at_structure_ok);
    CHECK(payload_counted);
    CHECK(with_payload_refused);
}

// ---- op_prg_gdf_read and the scripted distribution ---------------------------------------------

namespace {
std::filesystem::path write_gdf(const std::string& name, const std::string& body) {
    // Per process, as test_kp_wired.cpp's: TMPDIR is shared by every tree and run on the machine.
    const auto p = std::filesystem::temp_directory_path() / (std::to_string(::getpid()) + "_" + name);
    std::ofstream(p) << body;
    return p;
}
}  // namespace

TEST_CASE("op_prg_gdf_read drops comment and blank lines and keeps records verbatim") {
    // The body is the shape of the one .gdf the installation ships,
    // models/std/eigrp/eigrp_metric_compute_support.gdf: a '#' header, then records separated by
    // blank lines, with the fields run together by tabs.
    const auto f = write_gdf("netlab_kp_gdf_a.gdf",
                             "# eigrp_metric_compute_support.gdf\n"
                             "#\n"
                             "# Data Rate\t\t\tDelay\n"
                             "\n"
                             "100000000,\t\t\t\t10\n"
                             "\n"
                             "  # an indented comment is still a comment\n"
                             "16000000,\t\t\t\t63\n"
                             "   \t \n"
                             "10000000,\t\t\t\t100\n");
    auto lines = op_prg_gdf_read(f.string());
    REQUIRE(lines.has_value());
    REQUIRE(lines->size() == 3);
    CHECK((*lines)[0] == "100000000,\t\t\t\t10");
    CHECK((*lines)[1] == "16000000,\t\t\t\t63");
    CHECK((*lines)[2] == "10000000,\t\t\t\t100");
    // eigrp_metric_component_table_create:199 tokenises each element with " ,/\t" and reads
    // fields 0 and 1 as numbers; that is what the verbatim line is for.
    const auto f0 = op_prg_str_decomp((*lines)[0], " ,/\t");
    REQUIRE(f0.size() == 2);
    CHECK(f0[0] == "100000000");
    CHECK(f0[1] == "10");
    std::filesystem::remove(f);
}

TEST_CASE("op_prg_gdf_read: a file of only comments is an empty list, a missing file is NotFound") {
    const auto f = write_gdf("netlab_kp_gdf_b.gdf", "# nothing but a header\n\n#\n");
    auto lines = op_prg_gdf_read(f.string());
    REQUIRE(lines.has_value());
    CHECK(lines->empty());  // the reference's callers test op_prg_list_size == 0, not nil
    CHECK(op_prg_gdf_read(f.string() + ".absent").error() == KpError::NotFound);
    // A file with no trailing newline still yields its last record.
    const auto g = write_gdf("netlab_kp_gdf_c.gdf", "#h\n1.5");
    auto l2 = op_prg_gdf_read(g.string());
    REQUIRE(l2.has_value());
    REQUIRE(l2->size() == 1);
    CHECK((*l2)[0] == "1.5");
    std::filesystem::remove(f);
    std::filesystem::remove(g);
}

TEST_CASE("op_prg_gdf_read with a search path: directory order, then .gdf before .csv, and a path as given") {
    namespace fs = std::filesystem;
    const fs::path root = fs::temp_directory_path() / (std::to_string(::getpid()) + "_netlab_kp_gdf_dirs");
    fs::remove_all(root);
    const fs::path first = root / "first", second = root / "second";
    fs::create_directories(first);
    fs::create_directories(second);
    std::ofstream(first / "both.csv") << "first csv\n";
    std::ofstream(first / "only_csv.csv") << "#h\nfirst only csv\n";
    std::ofstream(second / "both.gdf") << "second gdf\n";
    std::ofstream(second / "both.csv") << "second csv\n";
    std::ofstream(second / "deep.gdf") << "second deep\n";
    std::ofstream(second / "named.txt") << "second named\n";
    std::ofstream(second / "bare") << "a file with no suffix\n";
    const std::vector<std::string> dirs{first.string(), second.string()};
    const auto one = [&dirs](std::string_view name) {
        auto r = op_prg_gdf_read(name, dirs);
        return r && r->size() == 1 ? (*r)[0] : std::string(r ? "<size>" : "<none>");
    };
    // The first directory that holds the name wins, whatever the later ones hold.
    CHECK(one("both") == "first csv");
    CHECK(one("only_csv") == "first only csv");
    // Within one directory, .gdf before .csv.
    const std::vector<std::string> second_only{second.string()};
    auto both2 = op_prg_gdf_read("both", second_only);
    REQUIRE(both2.has_value());
    CHECK((*both2)[0] == "second gdf");
    // Not in the first directory, so the second.
    CHECK(one("deep") == "second deep");
    // A name with a suffix is looked for as given, and only as given.
    CHECK(one("named.txt") == "second named");
    CHECK(one("deep.gdf") == "second deep");
    CHECK(op_prg_gdf_read("deep.csv", dirs).error() == KpError::NotFound);
    // A bare name is a generic data file's name: a file of exactly that name is not one.
    CHECK(op_prg_gdf_read("bare", dirs).error() == KpError::NotFound);
    CHECK(op_prg_gdf_read("absent", dirs).error() == KpError::NotFound);
    // A path is opened as given and the search path is not consulted.
    CHECK(one((second / "named.txt").string()) == "second named");
    CHECK(op_prg_gdf_read((first / "deep").string(), dirs).error() == KpError::NotFound);
    // An empty search path is the one-argument form.
    CHECK(op_prg_gdf_read((second / "deep.gdf").string(), {}).has_value());
    fs::remove_all(root);
}

TEST_CASE("scripted (file) loads the table through op_prg_gdf_read and plays it back cyclically") {
    const auto f = write_gdf("netlab_kp_gdf_d.gdf", "# outcomes\n0.25\n\n0.5\n1.25\n");
    auto d = op_dist_load_from_string("scripted (" + f.string() + ")");
    REQUIRE(d.has_value());
    CHECK(d->spec().name == "scripted");
    CHECK(d->spec().params == std::vector<double>{0.25, 0.5, 1.25});
    // oms_dist_scripted_file_outcome:664-681 -- cyclic, and consuming no draw from the stream.
    rng::Rng r(1);
    const auto before = r.state();
    CHECK(d->sample(r) == Approx(0.25));
    CHECK(d->sample(r) == Approx(0.5));
    CHECK(d->sample(r) == Approx(1.25));
    CHECK(d->sample(r) == Approx(0.25));
    CHECK(r.state() == before);
    // oms_dist_scaled_load_from_string:308 routes `scripted` to the same file read with NO
    // factor, so a traffic-scaling factor does not touch it.
    auto s = op_dist_scaled_load_from_string("scripted (" + f.string() + ")", 0.5);
    REQUIRE(s.has_value());
    CHECK(s->spec().params == std::vector<double>{0.25, 0.5, 1.25});
    // A name with two arguments is not the file form; it falls through to op_dist_load, whose
    // `scripted` arm refuses it rather than building a one-entry table.
    CHECK(op_dist_load_from_string("scripted (1, 2)").error() == KpError::Unimplemented);
    CHECK(op_dist_load_from_string("scripted (" + f.string() + ".absent)").error() ==
          KpError::NotFound);
    std::filesystem::remove(f);
}

// ---- op_dist_qwait_* ---------------------------------------------------------------------------

namespace {
struct QwState {
    double job_work = 0;      // every job is this much work (oms_bkg_util_return_constant)
    double interarrival = 0;  // a deterministic G/G/1 arrival process
    int work_calls = 0;
    int ia_calls = 0;
    int long_calls = 0;
    double long_work = 0;
};
double qw_work(void* st, double) {
    auto* s = static_cast<QwState*>(st);
    ++s->work_calls;
    return s->job_work;
}
double qw_ia(void* st, double rate, double) {
    auto* s = static_cast<QwState*>(st);
    ++s->ia_calls;
    return s->interarrival > 0 ? s->interarrival : 1.0 / rate;
}
double qw_long(void* st, double, double, double) {
    auto* s = static_cast<QwState*>(st);
    ++s->long_calls;
    return s->long_work;
}
}  // namespace

TEST_CASE("op_dist_qwait_gg1_handle_create refuses a handle the mini-sim could not run") {
    CHECK(op_dist_qwait_gg1_handle_create(0.0, nullptr, qw_ia, qw_long, 0.0, 10, 2).error() ==
          KpError::InvalidArgument);
    CHECK(op_dist_qwait_gg1_handle_create(0.0, qw_work, nullptr, qw_long, 0.0, 10, 2).error() ==
          KpError::InvalidArgument);
    CHECK(op_dist_qwait_gg1_handle_create(0.0, qw_work, qw_ia, nullptr, 0.0, 10, 2).error() ==
          KpError::InvalidArgument);
    CHECK(op_dist_qwait_gg1_handle_create(0.0, qw_work, qw_ia, qw_long, -1.0, 10, 2).error() ==
          KpError::InvalidArgument);
    // p_dist_type.h:48-49: INVALID is the status that says the handle was not created properly,
    // and a default-constructed one is refused by the estimator.
    Qwhandle bad;
    CHECK(bad.status == QwaitStatus::Invalid);
    QwState st;
    CHECK(op_dist_qwait_estimate(1.0, 1.0, &st, 0.0, true, 0.0, bad).error() ==
          KpError::InvalidArgument);
    CHECK(st.work_calls == 0);

    auto h = op_dist_qwait_gg1_handle_create(2.5, qw_work, qw_ia, qw_long, 0.75, 10, 2);
    REQUIRE(h.has_value());
    CHECK(h->status == QwaitStatus::New);
    CHECK(h->est_start_time == 2.5);
    CHECK(h->prev_est_end_time == 2.5);
    CHECK(h->residual_work_in_q == 0.75);
    CHECK(h->long_interval_ia_num == 10);
    CHECK(h->long_interval_single_job_num == 2);
}

TEST_CASE("op_dist_qwait_estimate runs the reference's mini-sim") {
    QwState st{.job_work = 0.1, .interarrival = 0.25};
    auto hr = op_dist_qwait_gg1_handle_create(0.0, qw_work, qw_ia, qw_long, 0.0, 1000, 2);
    REQUIRE(hr.has_value());
    Qwhandle h = *hr;

    // Arrivals every 0.25 s, each bringing 0.1 s of work, serviced at 1 s per second: the queue
    // drains faster than it fills, so at most one job is ever in it. The mini-sim walks
    // [est_start_time, 0.8): the handle is New, so the first arrival is generated at 0 + 0.25, and
    // jobs arrive at 0.25, 0.5 and 0.75 before the fourth at 1.0 ends the loop. The final
    // SERVICE_Q over [0.75, 0.8) leaves 0.1 - 0.05 of the last job, which is the whole estimate
    // because there is no residual work to subtract.
    auto e = op_dist_qwait_estimate(0.8, 4.0, &st, 0.0, true, 0.0, h);
    REQUIRE(e.has_value());
    CHECK(*e == Approx(0.05));
    CHECK(st.work_calls == 3);          // 0.25, 0.5, 0.75
    CHECK(st.ia_calls == 4);            // the first arrival, then one per job
    CHECK(st.long_calls == 0);          // long_interval_ia_num 1000 * 0.25 > 0.8
    CHECK(h.status == QwaitStatus::Used);
    CHECK(h.prev_est_end_time == Approx(0.8));
    CHECK(h.est_start_time == Approx(1.0));  // the arrival that ended the mini-sim

    // The handle carries state: a second interval continues from the arrival that ended the first,
    // so the mini-sim resumes at 1.0 rather than regenerating a first arrival. Here est_end_time
    // falls exactly on an arrival, so the last job is serviced away completely and nothing is
    // waiting at 2.0.
    const int calls_before = st.work_calls;
    auto e2 = op_dist_qwait_estimate(2.0, 4.0, &st, 0.0, true, 0.0, h);
    REQUIRE(e2.has_value());
    CHECK(*e2 == 0.0);
    CHECK(st.work_calls == calls_before + 4);  // 1.0, 1.25, 1.5, 1.75
    CHECK(st.ia_calls == 8);                   // no new first arrival: the handle was Used
    CHECK(h.prev_est_end_time == Approx(2.0));

    // A saturated queue builds: 0.5 s of work every 0.25 s is twice the service rate, so the
    // backlog grows by 0.25 s per arrival and the estimate is no longer the single job's work.
    QwState sat{.job_work = 0.5, .interarrival = 0.25};
    auto h2 = op_dist_qwait_gg1_handle_create(0.0, qw_work, qw_ia, qw_long, 0.0, 1000, 2);
    REQUIRE(h2.has_value());
    auto es = op_dist_qwait_estimate(1.0, 4.0, &sat, 0.0, true, 0.0, *h2);
    REQUIRE(es.has_value());
    CHECK(*es > 0.5);
}

TEST_CASE("op_dist_qwait_estimate: rate 0, the no-arrival-in-interval arm, and the long interval") {
    QwState st{.job_work = 0.1, .interarrival = 0.25};
    auto hr = op_dist_qwait_gg1_handle_create(0.0, qw_work, qw_ia, qw_long, 2.0, 1000, 2);
    REQUIRE(hr.has_value());
    Qwhandle h = *hr;

    // Rate 0 adds no estimation jobs at all: it services the residual work for the interval,
    // absorbs the new external work, and resets the handle so the next non-zero call generates a
    // fresh first arrival (oms_bgutil.ex.c:9428-9456).
    auto e = op_dist_qwait_estimate(0.5, 0.0, &st, 0.25, true, 0.0, h);
    REQUIRE(e.has_value());
    CHECK(*e == 0.0);
    CHECK(st.work_calls == 0);
    CHECK(st.ia_calls == 0);
    CHECK(h.residual_work_in_q == Approx(2.0 - 0.5 + 0.25));
    CHECK(h.status == QwaitStatus::New);
    CHECK(h.est_start_time == Approx(0.5));

    // `processed_work` is removed from the pending amount before anything else, and never takes
    // it below zero (oms_bgutil.ex.c:9422-9426).
    auto e0 = op_dist_qwait_estimate(0.5, 0.0, &st, 0.0, true, 1000.0, h);
    REQUIRE(e0.has_value());
    CHECK(h.residual_work_in_q == 0.0);

    // An interval shorter than the first interarrival takes the no-mini-sim arm: one ia call to
    // generate the arrival, no work call, and the estimate is the long-interval work (0 here).
    auto h2 = op_dist_qwait_gg1_handle_create(0.0, qw_work, qw_ia, qw_long, 0.0, 1000, 2);
    REQUIRE(h2.has_value());
    QwState sh{.job_work = 0.1, .interarrival = 5.0};
    auto e2 = op_dist_qwait_estimate(1.0, 4.0, &sh, 0.0, true, 0.0, *h2);
    REQUIRE(e2.has_value());
    CHECK(*e2 == 0.0);
    CHECK(sh.ia_calls == 1);
    CHECK(sh.work_calls == 0);
    CHECK(h2->est_start_time == Approx(5.0));

    // The long-interval callback fires when the interval is longer than long_interval_ia_num
    // mean interarrivals, and its return is estimation work that is NOT serviced away.
    QwState li{.job_work = 0.0, .interarrival = 0.25, .long_work = 0.4};
    auto h3 = op_dist_qwait_gg1_handle_create(0.0, qw_work, qw_ia, qw_long, 0.0, 2, 2);
    REQUIRE(h3.has_value());
    auto e3 = op_dist_qwait_estimate(10.0, 4.0, &li, 0.0, true, 0.0, *h3);
    REQUIRE(e3.has_value());
    CHECK(li.long_calls == 1);
    CHECK(*e3 > 0.0);
}

TEST_CASE("op_dist_qwait_est is op_dist_qwait_estimate with the kernel macro's two defaults") {
    // op_kp_cover.h:312-315 -- outgoing_traffic = OPC_TRUE, processed_work = 0.0.
    QwState a{.job_work = 0.1, .interarrival = 0.25};
    QwState b{.job_work = 0.1, .interarrival = 0.25};
    auto ha = op_dist_qwait_gg1_handle_create(0.0, qw_work, qw_ia, qw_long, 1.0, 1000, 2);
    auto hb = op_dist_qwait_gg1_handle_create(0.0, qw_work, qw_ia, qw_long, 1.0, 1000, 2);
    REQUIRE(ha.has_value());
    REQUIRE(hb.has_value());
    auto ea = op_dist_qwait_est(1.0, 4.0, &a, 0.3, *ha);
    auto eb = op_dist_qwait_estimate(1.0, 4.0, &b, 0.3, true, 0.0, *hb);
    REQUIRE(ea.has_value());
    REQUIRE(eb.has_value());
    CHECK(*ea == *eb);
    CHECK(ha->residual_work_in_q == hb->residual_work_in_q);
    CHECK(ha->est_start_time == hb->est_start_time);
    CHECK(a.work_calls == b.work_calls);

    // outgoing_traffic = false stops the queue being serviced at all, so the backlog only grows.
    QwState c{.job_work = 0.1, .interarrival = 0.25};
    auto hc = op_dist_qwait_gg1_handle_create(0.0, qw_work, qw_ia, qw_long, 1.0, 1000, 2);
    REQUIRE(hc.has_value());
    auto ec = op_dist_qwait_estimate(1.0, 4.0, &c, 0.0, false, 0.0, *hc);
    REQUIRE(ec.has_value());
    CHECK(*ec > *ea);
}

TEST_CASE("op_dist_qwait_estimate refuses a non-advancing mini-sim instead of spinning") {
    // DEVIATION, stated in kp.cpp: the reference's loop has no guard, so an inter-arrival
    // procedure returning 0 spins forever inside the kernel.
    QwState st{.job_work = 0.1, .interarrival = 0.0};
    struct Zero {
        static double ia(void*, double, double) { return 0.0; }
    };
    auto h = op_dist_qwait_gg1_handle_create(0.0, qw_work, &Zero::ia, qw_long, 0.0, 1000, 2);
    REQUIRE(h.has_value());
    CHECK(op_dist_qwait_estimate(1.0, 4.0, &st, 0.0, true, 0.0, *h).error() ==
          KpError::InvalidArgument);
    // A callback returning a non-finite work or interarrival is refused the same way.
    struct Nan {
        static double work(void*, double) { return std::nan(""); }
    };
    auto h2 = op_dist_qwait_gg1_handle_create(0.0, &Nan::work, qw_ia, qw_long, 0.0, 1000, 2);
    REQUIRE(h2.has_value());
    QwState st2{.job_work = 0.1, .interarrival = 0.25};
    CHECK(op_dist_qwait_estimate(1.0, 4.0, &st2, 0.0, true, 0.0, *h2).error() ==
          KpError::InvalidArgument);
    // And so is a negative arrival rate or a non-finite end time.
    auto h3 = op_dist_qwait_gg1_handle_create(0.0, qw_work, qw_ia, qw_long, 0.0, 1000, 2);
    REQUIRE(h3.has_value());
    CHECK(op_dist_qwait_estimate(1.0, -1.0, &st2, 0.0, true, 0.0, *h3).error() ==
          KpError::InvalidArgument);
    CHECK(op_dist_qwait_estimate(std::nan(""), 1.0, &st2, 0.0, true, 0.0, *h3).error() ==
          KpError::InvalidArgument);
}

// ---- the ODB trace gate (#256) ----------------------------------------------------------------
// Falsification, not assertion: each section first shows that NOTHING is emitted, then switches one
// flag and shows the SAME model emitting. Before the gate was wired these sections' second halves
// failed -- `op_prg_odb_ltrace_active` was `return false` unconditionally
// (`kp.cpp:1457` as it stood), so no scenario could make a trace appear.
TEST_CASE("the ODB trace gate answers from the network's label registry") {
    const auto run_with = [](bool debug, bool label, bool global) {
        Network net({.seed = 1});
        auto h = add_scripted(net, "m");
        h->on_init = [](Process&) {
            // Exactly the shape the reference's models use: gate, then print.
            if (kp::op_prg_odb_ltrace_active("mytag")) (void)kp::op_prg_odb_print_minor("tagged line");
            if (kp::op_prg_odb_trace_active()) (void)kp::op_prg_odb_print_minor("global line");
            if (kp::op_sim_debug()) (void)kp::op_prg_odb_print_minor("debug line");
        };
        const ObjId node = *net.add_node("r");
        ModuleAttrs ma;
        ma.process_model = "m";
        (void)net.add_module(node, "p", ModuleKind::Processor, ma);
        if (debug) net.set_debug_mode(true);
        if (label) net.enable_trace_label("mytag");
        if (global) net.set_global_trace(true);
        (void)net.run_until(sec(1));
        std::vector<std::string> hits;
        for (const std::string& l : net.logs()) {
            if (l.find("tagged line") != std::string::npos) hits.emplace_back("tagged");
            if (l.find("global line") != std::string::npos) hits.emplace_back("global");
            if (l.find("debug line") != std::string::npos) hits.emplace_back("debug");
        }
        std::sort(hits.begin(), hits.end());
        return hits;
    };

    SECTION("nothing is emitted by default, which is the reference's !OPD_ALLOW_ODB build") {
        CHECK(run_with(false, false, false).empty());
    }
    SECTION("a label alone is not enough: debug mode gates it, as SimE_Debug does") {
        // op_kp_cover.h:1564-1565 tests SimE_Debug BEFORE the registry, so a registry hit with the
        // debug flag off must still answer false. This is the half that keeps the two levels apart.
        CHECK(run_with(false, true, true).empty());
    }
    SECTION("debug mode alone is not enough either: the label must be registered") {
        CHECK(run_with(true, false, false) == std::vector<std::string>{"debug"});
    }
    SECTION("debug mode and the label together emit, where nothing did before") {
        CHECK(run_with(true, true, false) == std::vector<std::string>{"debug", "tagged"});
    }
    SECTION("the global event-trace flag is separate from any label") {
        CHECK(run_with(true, false, true) == std::vector<std::string>{"debug", "global"});
    }
    SECTION("all three") {
        CHECK(run_with(true, true, true) == std::vector<std::string>{"debug", "global", "tagged"});
    }
}

TEST_CASE("the trace-label registry is ordered, and disabling is exact") {
    Network net({.seed = 1});
    net.enable_trace_label("zeta");
    net.enable_trace_label("alpha");
    net.enable_trace_label("mu");
    // Sorted, never hashed: a trace's output must not depend on iteration order.
    CHECK(net.trace_labels() == std::vector<std::string>{"alpha", "mu", "zeta"});
    net.disable_trace_label("mu");
    CHECK(net.trace_labels() == std::vector<std::string>{"alpha", "zeta"});
    net.disable_trace_label("not-there");  // a no-op, not an error
    CHECK(net.trace_labels() == std::vector<std::string>{"alpha", "zeta"});
    // Enabling twice is idempotent.
    net.enable_trace_label("alpha");
    CHECK(net.trace_labels() == std::vector<std::string>{"alpha", "zeta"});
    // The gate still needs debug mode.
    CHECK(!net.trace_label_active("alpha"));
    net.set_debug_mode(true);
    CHECK(net.trace_label_active("alpha"));
    CHECK(!net.trace_label_active("mu"));
    CHECK(net.debug_mode());
}
