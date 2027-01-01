// `DistAttr`, the application layer's distribution attribute: the outcome retry loops of
// `oms_dist_positive_outcome` / `oms_dist_nonnegative_outcome`, scaled loading, and what happens
// to a distribution string that will not load.
//
// These need a process context, because an outcome is drawn from the calling process's RNG
// stream, so each case runs inside a one-state process that does nothing else. That keeps the
// draw sequence under the test's control: a model such as `bursty_source` draws an ON time and an
// interarrival around every packet size, and the retry limit applies to those too.
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "netlab/apps/dist.hpp"
#include "netlab/process/kp.hpp"
#include "netlab/process/module.hpp"
#include "netlab/process/process.hpp"

using namespace netlab;
using namespace netlab::apps;
using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;

namespace {

// A process whose whole job is to run one lambda, once, inside a process invocation.
class Driver final : public process::Process {
public:
    using Body = std::function<void()>;
    explicit Driver(std::shared_ptr<Body> body) : body_(std::move(body)) {
        def_.model = "dist_driver";
        def_.initial = "run";
        def_.states = {process::StateDef{"run", true, "run", "", ""},
                       process::StateDef{"idle", false, "", "", ""}};
        def_.transitions = {process::TransitionDef{"run", "idle", "default", "", "tr_0"}};
        def_.intrpts.begsim = true;
    }
    const process::FsmDef& fsm() const override { return def_; }
    void bind(process::Binder& b) override { b.exec("run", &Driver::run_enter); }

private:
    void run_enter() {
        if (*body_) (*body_)();
    }
    std::shared_ptr<Body> body_;
    process::FsmDef def_;
};

// Runs `body` inside a process at t = 0 and reports whether the run was ended by op_sim_end.
struct Run {
    bool sim_ended = false;
    std::string end_message;
    std::vector<std::string> logs;
    std::size_t errors = 0;
};

Run in_process(const std::function<void()>& body, std::uint64_t seed = 1,
               const std::function<void(process::Network&)>& setup = {}) {
    auto held = std::make_shared<Driver::Body>(body);
    process::Network net(process::NetworkConfig{.seed = seed});
    (void)net.models().add("dist_driver",
                           [held] { return std::unique_ptr<process::Process>(std::make_unique<Driver>(held)); });
    if (setup) setup(net);
    const auto node = *net.add_node("n", 0);
    process::ModuleAttrs a;
    a.process_model = "dist_driver";
    (void)net.add_module(node, "m", process::ModuleKind::Processor, a);
    (void)net.run_until(SimTime::from_seconds(1));
    Run r;
    r.sim_ended = net.sim_ended();
    r.end_message = net.end_message();
    r.logs = net.logs();
    r.errors = net.errors().size();
    return r;
}

}  // namespace

// ---- N4: the outcome retry loop --------------------------------------------------------------

TEST_CASE("a distribution that can never be positive ends the run", "[dist][n4]") {
    // `oms_dist_try_positive_outcome_max_count_times` writes a Results-category log entry and
    // calls `op_sim_end` on exhaustion (oms_dist_support.ex.c:723-752, :1281-1333). Until
    // 2026-12-20 this emitted a warning and returned the last, negative outcome, which the
    // callers then turned into a packet size or a schedule time: `constant (-5)` yielded -5.0
    // here and ended the reference's run.
    double got = 0;
    bool ok = false;
    const Run r = in_process([&] {
        const DistAttr d = DistAttr::load("constant (-5)");
        REQUIRE(d.present());
        auto v = d.positive();
        ok = v.has_value();
        got = v.value_or(0);
    });
    CHECK(ok);
    CHECK_THAT(got, WithinAbs(-5.0, 1e-12));  // the reference returns the last outcome too
    CHECK(r.sim_ended);                       // ... and ends the run, which is the finding
}

TEST_CASE("a distribution that can never be non-negative ends the run", "[dist][n4]") {
    const Run r = in_process([&] {
        const DistAttr d = DistAttr::load("constant (-1)");
        REQUIRE(d.present());
        CHECK_THAT(d.nonnegative().value_or(0), WithinAbs(-1.0, 1e-12));
    });
    CHECK(r.sim_ended);
}

TEST_CASE("a valid outcome drawn on the limit-th try still ends the run", "[dist][n4]") {
    // The reference's `num_tries == max_count` test sits AFTER the do/while, so a positive
    // outcome found on the max_count-th try terminates the run all the same
    // (oms_dist_support.ex.c:741-750). That is a reference defect, and it is reproduced.
    //
    // `normal (0, 1)` is positive about half the time. Which draw of a process's stream is its
    // first positive one is a matter of the stream, so the case measures it for each of a fixed
    // set of sixteen seeds instead of pinning it for one (until 2026-12-31: "the SECOND draw of
    // seed 7", which stopped being true when the stream was keyed by the module's name,
    // sim/docs/rng.md). For every seed: a limit equal to that index finds a valid outcome on its
    // last try and must still end the run, and one more must not. That holds when the index is 1
    // too, and the set must also show an index above 1, where the last try is not the only one.
    auto with_limit = [](double limit, std::uint64_t seed) {
        return in_process(
            [&] {
                const DistAttr d = DistAttr::load("normal (0, 1)");
                REQUIRE(d.present());
                CHECK(d.positive().value_or(-1) > 0);  // a positive outcome WAS found
            },
            seed, [limit](process::Network& net) {
                net.set_sim_attr("Distribution Outcome Loop Limit", process::AttrValue{limit});
            });
    };
    int later = 0;
    for (std::uint64_t seed = 1; seed <= 16; ++seed) {
        int first_positive = 0;
        const Run probe = in_process([&] {
            const DistAttr d = DistAttr::load("normal (0, 1)");
            REQUIRE(d.present());
            for (int i = 1; i <= 64 && first_positive == 0; ++i)
                if (d.outcome().value_or(-1) > 0) first_positive = i;
        }, seed);
        INFO("seed " << seed << ": the first positive outcome is draw " << first_positive);
        CHECK_FALSE(probe.sim_ended);
        REQUIRE(first_positive >= 1);
        if (first_positive >= 2) ++later;
        CHECK(with_limit(first_positive, seed).sim_ended);            // valid on the last try: the off-by-one
        CHECK_FALSE(with_limit(first_positive + 1, seed).sim_ended);  // one try in hand: the run continues
    }
    REQUIRE(later > 0);  // some seed found its outcome on a try that was not the first
}

TEST_CASE("a distribution that is positive at once ends nothing and draws once", "[dist][n4]") {
    // The retry loop must not change the draw count of the ordinary case: one outcome, one draw.
    const Run r = in_process([&] {
        const DistAttr d = DistAttr::load("constant (3)");
        REQUIRE(d.present());
        CHECK_THAT(d.positive().value_or(0), WithinAbs(3.0, 1e-12));
        CHECK_THAT(d.nonnegative().value_or(0), WithinAbs(3.0, 1e-12));
    });
    CHECK_FALSE(r.sim_ended);
    CHECK(r.errors == 0);
}

TEST_CASE("the retry loop consumes exactly the draws the reference's does", "[dist][n4]") {
    // A `positive()` call must leave the stream exactly where (first positive index) raw draws
    // would: the loop stops at the first valid outcome, as the reference's does, and consumes no
    // draw beyond it. Checked against raw `outcome()` draws from a second process on the same
    // stream.
    // The raw process stops at its own first positive outcome, whichever draw that is, and counts
    // the draws. Over a fixed set of sixteen seeds, which must include one whose first positive
    // outcome is not its first draw: there the loop has consumed draws it threw away.
    int later = 0;
    for (std::uint64_t seed = 1; seed <= 16; ++seed) {
        INFO("seed " << seed);
        std::vector<double> via_loop, via_raw;
        int raw_draws = 0;
        (void)in_process([&] {
            const DistAttr d = DistAttr::load("normal (0, 1)");
            via_loop.push_back(d.positive().value_or(0));
            via_loop.push_back(d.outcome().value_or(0));
        }, seed);
        (void)in_process([&] {
            const DistAttr d = DistAttr::load("normal (0, 1)");
            double v = 0;
            do {
                v = d.outcome().value_or(0);
                ++raw_draws;
            } while (v <= 0 && raw_draws < 64);
            via_raw.push_back(v);
            via_raw.push_back(d.outcome().value_or(0));
        }, seed);
        REQUIRE(via_loop.size() == 2);
        REQUIRE(via_raw.size() == 2);
        if (raw_draws >= 2) ++later;
        CHECK(via_loop[0] == via_raw[0]);
        CHECK(via_loop[1] == via_raw[1]);  // the stream is in the same place afterwards
    }
    REQUIRE(later > 0);
}

// ---- N5: traffic scaling ----------------------------------------------------------------------

TEST_CASE("DistAttr::load scales the distribution's first argument, not its outcome", "[dist][n5]") {
    // The application managers load an interarrival attribute with `1 / scaling_factor`, so a
    // scaling factor of 2 is the factor 0.5 below (std_apps.cpp, http.cpp, media.cpp). Until
    // 2026-12-20 the factor multiplied every outcome instead -- finding N5.
    const DistAttr n = DistAttr::load("normal (1, 0.25)", 0.5);
    REQUIRE(n.present());
    // mean halved, variance untouched: sd stays 0.5. Outcome scaling gave mean 0.5, sd 0.25.
    CHECK(n.distribution()->spec().params == std::vector<double>{0.5, 0.5});
    CHECK_THAT(n.mean(), WithinRel(0.5, 1e-12));
    CHECK_THAT(n.distribution()->variance(), WithinRel(0.25, 1e-12));

    // weibull (shape, scale): the shape is scaled, and the mean RISES from tgamma(1.5) = 0.8862
    // to 1. Outcome scaling halved it to 0.4431.
    const DistAttr w = DistAttr::load("weibull (2, 1)", 0.5);
    REQUIRE(w.present());
    CHECK(w.distribution()->spec().params == std::vector<double>{1.0, 1.0});
    CHECK_THAT(w.mean(), WithinRel(1.0, 1e-12));

    // triangular (min, max): only min scales.
    const DistAttr t = DistAttr::load("triangular (2, 10)", 0.5);
    REQUIRE(t.present());
    CHECK(t.distribution()->spec().params == std::vector<double>{1.0, 5.5, 10.0});
    CHECK_THAT(t.mean(), WithinRel(5.5, 1e-12));

    // The forms where arg0 is a pure scale are unchanged by the fix, and uniform scales both.
    CHECK(DistAttr::load("exponential (4)", 0.5).distribution()->spec().params == std::vector<double>{2.0});
    CHECK(DistAttr::load("uniform (10, 100)", 0.5).distribution()->spec().params ==
          std::vector<double>{5.0, 50.0});
}

TEST_CASE("an unscaled DistAttr loads exactly as the unscaled path does", "[dist][n5]") {
    // Determinism guard: scaling_factor 1 must change nothing, so no existing scenario moves.
    for (const char* s : {"normal (1, 0.25)", "weibull (2, 1)", "triangular (2, 10)", "exponential (4)",
                          "uniform (10, 100)", "lognormal (1, 1)", "constant (512)"}) {
        INFO(s);
        const DistAttr a = DistAttr::load(s);
        const DistAttr b = DistAttr::load(s, 1.0);
        REQUIRE(a.present());
        REQUIRE(b.present());
        CHECK(a.distribution()->spec().params == b.distribution()->spec().params);
        CHECK(a.mean() == b.mean());
    }
}

TEST_CASE("a scaled outcome is drawn from the scaled distribution, not rescaled after", "[dist][n5]") {
    // The outcome must come back as drawn: the scaling is already in the parameters. A scaled
    // `normal` therefore has the SAME spread as the unscaled one, which is the visible half of
    // the finding, and the old code's outcome multiplication is what this rules out.
    std::vector<double> scaled, unscaled;
    (void)in_process([&] {
        const DistAttr d = DistAttr::load("normal (1, 0.25)", 0.5);
        for (int i = 0; i < 400; ++i) scaled.push_back(d.outcome().value_or(0));
    }, 11);
    (void)in_process([&] {
        const DistAttr d = DistAttr::load("normal (0.5, 0.25)");
        for (int i = 0; i < 400; ++i) unscaled.push_back(d.outcome().value_or(0));
    }, 11);
    REQUIRE(scaled.size() == unscaled.size());
    // Same stream, same parameters after scaling: every draw is bit-identical.
    for (std::size_t i = 0; i < scaled.size(); ++i) CHECK(scaled[i] == unscaled[i]);
}

// ---- N7: a distribution string that will not load ---------------------------------------------

TEST_CASE("an unknown distribution name becomes constant(arg0) and the run goes on", "[dist][n7]") {
    // `oms_dist_load` falls back to `constant (arg0)` for an unrecognised name, writes an
    // `op_sim_message` saying so, and the run continues (oms_dist_support.ex.c:584-612). Until
    // 2026-12-20 the load failed and the attribute came back Absent, which every caller reads as
    // "no distribution": the traffic source was silently disabled and the run finished with zero
    // load and no error at all.
    double drawn = -1;
    const Run r = in_process([&] {
        const DistAttr d = DistAttr::load("gauss (7, 1)");
        REQUIRE(d.present());
        CHECK(d.distribution()->spec().name == "constant");
        CHECK(d.distribution()->spec().params == std::vector<double>{7.0});
        drawn = d.outcome().value_or(-1);
    });
    CHECK_THAT(drawn, WithinAbs(7.0, 1e-12));
    CHECK_FALSE(r.sim_ended);
    CHECK(r.errors == 0);
    // and it says so rather than passing in silence
    bool said = false;
    for (const std::string& l : r.logs)
        if (l.find("unable to load distribution") != std::string::npos) said = true;
    CHECK(said);
}

// REWRITTEN 2026-12-20, finding N7. This used to assert that a distribution string which will not
// load leaves the attribute absent and the run going, which is the defect; it now asserts the
// reference's behaviour. `oms_dist_load_from_string:239-246` and
// `oms_dist_scaled_load_from_string:369-376` both end the run on a nil handle, with the message
// below. The real behaviour was measured before the test was changed: all five strings came back
// `present() == false, error() == true` and the run completed.
//
// What unblocked it was reading the reference's server manager rather than splitting
// `DistAttr::load` into two roles as the entry proposed. The probing role -- reading the server's
// `Overhead` as a distribution string in case a scenario wrote one -- was OURS:
// `gna_clsvr_mgr.pr.c:2986` declares `overhead` a double, `:3090` reads it with
// `op_ima_obj_attr_get`, `:3977-3981` builds `normal (overhead, overhead^2/100)` from the number.
// Removing that one call site left `DistAttr::load` with nothing but real distribution attributes,
// and the strict form then ends the run in exactly the five cases below and nowhere else in
// `netlab_apps_tests`.
TEST_CASE("a distribution string that will not load ends the run", "[dist][n7]") {
    for (const char* bad : {"unset (1)", "exponential (mean)", "normal (mean, variance)",
                            "uniform (min, max)", "weibull (shape, scale)"}) {
        INFO(bad);
        const Run r = in_process([&] {
            const DistAttr d = DistAttr::load(bad);
            CHECK_FALSE(d.present());
            CHECK(d.error());
        });
        CHECK(r.sim_ended);
    }
    // The reference's message, both lines, verbatim from `:244-245`.
    const Run r = in_process([&] { (void)DistAttr::load("exponential (mean)"); });
    REQUIRE(r.sim_ended);
    CHECK(r.end_message.find("Error loading distribution \"exponential (mean)\"") != std::string::npos);
    CHECK(r.end_message.find("Please check the input string .....") != std::string::npos);
}

// Finding N7 item 3. `prg_str_decomp (dist_string, "(,)")` needs no parentheses at all, so a bare
// name decomposes to one token with both arguments left at "" -- which the placeholder test lets
// through and `oms_string_to_double_unlocalize ("")` reads as 0. A bare name is therefore that name
// with both arguments zero, and an unknown one reaches `oms_dist_load`'s `constant (arg0)` fallback.
// Until 2026-12-20 our parser demanded a '(' and a ')' and failed without them.
TEST_CASE("a bare distribution name loads with both arguments zero", "[dist][n7]") {
    const Run r = in_process([&] {
        // `constant` is the one bare name whose zero-argument form is a usable distribution.
        const DistAttr c = DistAttr::load("constant");
        REQUIRE(c.present());
        CHECK(c.distribution()->spec().name == "constant");
        CHECK(c.distribution()->spec().params == std::vector<double>{0.0});
        // An unrecognised bare name reaches the same place through the fallback.
        const DistAttr g = DistAttr::load("gauss");
        REQUIRE(g.present());
        CHECK(g.distribution()->spec().name == "constant");
        CHECK(g.distribution()->spec().params == std::vector<double>{0.0});
        // A missing closing parenthesis is not an error there either: the decomposition is the same.
        const DistAttr u = DistAttr::load("uniform (10, 100");
        REQUIRE(u.present());
        CHECK(u.distribution()->spec().name == "uniform");
        CHECK(u.distribution()->spec().params == std::vector<double>{10.0, 100.0});
    });
    CHECK_FALSE(r.sim_ended);
}

TEST_CASE("the symbolic no-distribution values stay absent and benign", "[dist][n7]") {
    // These are not distribution strings at all: the reference's managers test for them before
    // calling `oms_dist_load_from_string`, so they must NOT become fatal now that a failed load
    // is. `Never` keeps its own symbol.
    for (const char* sym : {"None", "Unlimited", "End of Profile", "End of Simulation", "No Stream",
                            "constant (No Stream)", "Not Used", "Not Applicable", ""}) {
        INFO(sym);
        const Run r = in_process([&] {
            const DistAttr d = DistAttr::load(sym);
            CHECK_FALSE(d.present());
            CHECK(d.symbol() == DistSymbol::Absent);
            CHECK_FALSE(d.error());
        });
        CHECK_FALSE(r.sim_ended);
    }
    const Run r = in_process([&] {
        const DistAttr d = DistAttr::load("Never");
        CHECK(d.never());
        CHECK_FALSE(d.error());
    });
    CHECK_FALSE(r.sim_ended);
}
