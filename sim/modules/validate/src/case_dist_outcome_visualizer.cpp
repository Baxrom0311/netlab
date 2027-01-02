#include "case_dist_outcome_visualizer.hpp"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "netlab/process/module.hpp"
#include "netlab/refport/ref_process.hpp"
#include "run_support.hpp"

namespace netlab::validate {
namespace {

// The two nodes and the processor inside them carry the reference's own names: the node names are
// the scenario's, `dist_source` is the one module of the `Dist Outcome Visualizer` node model.
constexpr const char* kNodeA = "gamma_vs_exponential";
constexpr const char* kNodeB = "normal_positive_outcomes_vs_all";
constexpr const char* kModule = "dist_source";
constexpr const char* kStat = "Distribution.Distribution Outcomes";

// `Restriction on Outcome Values`, as dist_source.pr.m enumerates it: 0 is "Only Positive
// Outcomes" (the default), 1 is "None (i.e., Allow Negative Outcomes)".
constexpr std::int64_t kOnlyPositive = 0;
constexpr std::int64_t kAllowNegative = 1;

struct Row {
    std::string dist;
    std::int64_t restriction;
};

// The distribution strings exactly as the reference scenario's attributes hold them (read from
// the attribute dump of 2026-12-24); the numbers come from the case parameters so the closed
// forms in tests/test_cases.cpp are computed from the same source.
std::string normal_string(const Params& p) {
    char b[96];
    std::snprintf(b, sizeof b, "normal (%.9g, %.9g)", param_or(p, "normal_mean", 0.0132162747),
                  param_or(p, "normal_variance", 0.00609651861));
    return b;
}
std::string gamma_string(const Params& p) {
    char b[96];
    std::snprintf(b, sizeof b, "gamma (%.9g, %.9g)", param_or(p, "gamma_scale", 1.0), param_or(p, "gamma_shape", 1.0));
    return b;
}
std::string exponential_string(const Params& p) {
    char b[96];
    std::snprintf(b, sizeof b, "exponential (%.9g)", param_or(p, "exponential_mean", 1.0));
    return b;
}

Result<process::ObjId> add_visualizer(process::Network& net, const char* node_name, std::int64_t samples,
                                      const std::vector<Row>& rows) {
    using process::AttrValue;
    auto node = net.add_node(node_name);
    if (!node) return fail(Errc::Run, std::string("adding node ") + node_name + " was refused");
    process::ModuleAttrs a;
    a.process_model = "dist_source";
    auto mod = net.add_module(*node, kModule, process::ModuleKind::Processor, a);
    if (!mod) return fail(Errc::Run, std::string("adding the dist_source module of ") + node_name + " was refused");
    net.set_attr(*mod, "Number of Samples/Distribution", AttrValue{samples});
    auto spec = net.add_compound(*mod, "Distribution Specification");
    if (!spec) return fail(Errc::Run, "adding `Distribution Specification` was refused");
    for (const Row& r : rows) {
        auto row = net.add_row(*spec);
        if (!row) return fail(Errc::Run, "adding a row of `Distribution Specification` was refused");
        net.set_attr(*row, "Distribution Parameters", AttrValue{r.dist});
        net.set_attr(*row, "Restriction on Outcome Values", AttrValue{r.restriction});
    }
    return *mod;
}

StatTarget stat(const char* node, int index, Reduction red, std::string title, std::string unit,
                EquivalenceBand band, const std::string& annotation, std::string comment) {
    StatTarget t;
    t.key = StatKey{std::string(node) + "." + kModule, std::string(kStat) + " [" + std::to_string(index) + "]", red};
    t.title = std::move(title);
    t.unit = std::move(unit);
    t.band = band;
    // The reference names one vector per row by the row's annotation (dist_source.pr.c:155-163:
    // `op_stat_annotate` with the distribution string, plus " [Only Positive Outcomes]" when the
    // row is restricted), and its probe names no module, so the vector is <node>.<group>.<name>
    // <annotation>. Our results file names the same vector by its dimension index.
    t.opnet_pattern = std::string("...") + node + "." + kStat + " <" + annotation + ">";
    t.comment = std::move(comment);
    return t;
}

}  // namespace

// ---- the builder -----------------------------------------------------------------------------
Result<RunOutcome> run_dist_outcome_visualizer(const RunRequest& rq) {
    const ValidationCase& c = *rq.kase;
    const Params& p = c.model.params;
    const double na = param_or(p, "samples_a", 10000.0);
    const double nb = param_or(p, "samples_b", 100000.0);
    if (!(na >= 1 && nb >= 1 && na == std::floor(na) && nb == std::floor(nb)))
        return fail(Errc::InvalidArgument, "dist-outcome-visualizer needs whole, positive samples_a and samples_b");

    process::Network net({.seed = rq.seed, .partitions = rq.partitions == 0 ? 1u : rq.partitions,
                          .threads = rq.threads});
    observe_network(net);
    if (auto r = refport::register_ref_models(net.models()); !r)
        return fail(Errc::Run, "registering the reference's process models was refused");

    const std::string normal = normal_string(p);
    if (auto m = add_visualizer(net, kNodeA, static_cast<std::int64_t>(na),
                                {{gamma_string(p), kOnlyPositive}, {exponential_string(p), kOnlyPositive}});
        !m)
        return std::unexpected(m.error());
    if (auto m = add_visualizer(net, kNodeB, static_cast<std::int64_t>(nb),
                                {{normal, kOnlyPositive}, {normal, kAllowNegative}});
        !m)
        return std::unexpected(m.error());

    if (auto r = net.run_until(SimTime::from_seconds(c.duration_s)); !r)
        return fail(Errc::Run, "the dist-outcome-visualizer run was refused by the engine");
    const auto errors = net.errors();
    if (!errors.empty())
        return fail(Errc::Run, "the dist-outcome-visualizer run reported an error: " + errors.front().message);

    auto w = make_run_writer(rq);
    if (!w) return std::unexpected(w.error());
    if (auto r = net.write_results(*w); !r) return fail(Errc::Io, "writing results failed: " + r.error().message);
    if (auto r = w->close(); !r) return fail(Errc::Io, "closing the run directory failed: " + r.error().message);
    RunOutcome out;
    out.seed = rq.seed;
    out.dir = rq.out_dir;
    out.events = net.sim().events_executed();
    out.partitions = rq.partitions == 0 ? 1u : rq.partitions;
    out.threads = rq.threads == 0 ? 1u : rq.threads;
    return out;
}

// ---- the case --------------------------------------------------------------------------------
ValidationCase dist_outcome_visualizer() {
    ValidationCase c;
    c.id = "dist-outcome-visualizer";
    c.title = "Distribution outcomes: gamma, exponential and normal under the reference's own caller";
    c.description =
        "The reference's own example scenario Distributions/dist_outcome_visualizer, unchanged: two "
        "nodes of the `Dist Outcome Visualizer` node model. `gamma_vs_exponential` draws ten "
        "thousand outcomes each of `gamma (1, 1)` and `exponential (1)`; "
        "`normal_positive_outcomes_vs_all` draws a hundred thousand each of `normal (0.0132162747, "
        "0.00609651861)` restricted to non-negative outcomes and unrestricted. Every outcome is "
        "written at time 0 to one vector per distribution. On our side the process is the "
        "reference's own dist_source.pr.c compiled by the refport module, so the caller is the same "
        "code on both sides and what is compared is the layer under it: the parsing of the "
        "distribution string, `op_dist_load`, `op_dist_outcome` and the redraw loop of "
        "`oms_dist_nonnegative_outcome`. The two random-number generators are different, so the "
        "comparison is statistical: the mean of each vector, over twenty seeds a side, and its "
        "sample count, which is exact.";
    c.model.kind = ModelKind::Builtin;
    c.model.builder = "dist-outcome-visualizer";
    c.model.params = {{"samples_a", 10000.0},          {"samples_b", 100000.0},
                      {"gamma_scale", 1.0},            {"gamma_shape", 1.0},
                      {"exponential_mean", 1.0},       {"normal_mean", 0.0132162747},
                      {"normal_variance", 0.00609651861}};
    // Twenty four-digit blocks of the decimals of pi, in order - the list `rip-convergence` and
    // `ptp-link-throughput-delay` start with (sim/docs/validation.md section 12.3). The
    // seventeenth and twentieth blocks are 0781 and 0899. DECLARED 2026-12-24, before any run of
    // the reference over this list; the one reference run that existed then used the scenario's
    // own seed, 128, which is not in it.
    c.seeds = {1415, 9265, 3589, 7932, 3846, 2643, 3832, 7950, 2884, 1971,
               6939, 9375, 1058, 2097, 4944, 5923, 781,  6406, 2862, 899};
    // The scenario's own length. Nothing happens after time 0 on either side (the reference
    // executes 2 events), so the window is the whole run and holds every sample: the window is
    // half-open at the top and every sample sits at its bottom.
    c.warmup_s = 0.0;
    c.duration_s = 3600.0;
    c.partitions = 1;
    c.threads = 1;

    // The bands, by the rule of sim/validation/cases/mm1-queue.md, declared before the capture:
    // four times the standard error of the difference of the two twenty-run means, rounded UP to
    // one significant figure. A per-run number here is the mean of n independent draws, so its
    // standard deviation is the distribution's own divided by sqrt(n) - known in closed form, with
    // nothing measured - and the standard error of the difference is that times sqrt(2 / 20).
    const std::string g = gamma_string(c.model.params);
    const std::string e = exponential_string(c.model.params);
    const std::string n = normal_string(c.model.params);
    const std::string pos = " [Only Positive Outcomes]";
    const EquivalenceBand exact{.absolute = 0.5};
    c.stats = {
        stat(kNodeA, 0, Reduction::Mean, "gamma (1, 1), mean outcome", "outcome", EquivalenceBand{.relative = 0.02}, g + pos,
             "scale * shape = 1. The reference states gamma's arguments as (scale, shape) "
             "(base/dist_source.pr.m), and at (1, 1) both readings give the exponential of mean 1, so this row "
             "does not test the order - it tests the sampler. Per-run sd 1 / sqrt(10000) = 0.01, standard error "
             "of the difference of two twenty-run means 0.00316, four of them 1.26 %: band 2 % relative. The "
             "equivalence test can conclude while the observed difference stays below 0.02 - 1.686 * 0.00316 = "
             "0.0147."),
        stat(kNodeA, 0, Reduction::Count, "gamma (1, 1), outcomes written", "samples", exact, g + pos,
             "`Number of Samples/Distribution` exactly: one write per draw, and a redrawn outcome is not "
             "written. No spread on either side."),
        stat(kNodeA, 1, Reduction::Mean, "exponential (1), mean outcome", "outcome", EquivalenceBand{.relative = 0.02},
             e + pos,
             "the mean, 1. Same arithmetic as the gamma row: per-run sd 0.01, band 2 % relative, decidable up "
             "to a difference of 0.0147."),
        stat(kNodeA, 1, Reduction::Count, "exponential (1), outcomes written", "samples", exact, e + pos,
             "`Number of Samples/Distribution` exactly."),
        stat(kNodeB, 0, Reduction::Mean, "normal, non-negative outcomes only, mean", "outcome",
             EquivalenceBand{.relative = 0.003}, n + pos,
             "the mean of the normal conditioned on a non-negative outcome, mu + sigma * phi(mu / sigma) / "
             "Phi(mu / sigma) = 0.0673525953 for mu = 0.0132162747 and sigma^2 = 0.00609651861 (the second "
             "argument is the VARIANCE on both sides). This is what `oms_dist_nonnegative_outcome` produces by "
             "redrawing until the outcome is not negative (oms_dist_support.ex.c:808-843); 43.3 % of the draws "
             "are redrawn. Variance of the conditioned outcome 0.00245030, per-run sd 0.0495 / sqrt(100000) = "
             "1.565e-4, standard error of the difference 4.95e-5, four of them 0.294 % of the mean: band 0.3 % "
             "relative, decidable up to a difference of 1.19e-4 (0.18 %)."),
        stat(kNodeB, 0, Reduction::Count, "normal, non-negative outcomes only, outcomes written", "samples", exact,
             n + pos, "`Number of Samples/Distribution` exactly: the redrawn 43.3 % are not written."),
        stat(kNodeB, 1, Reduction::Mean, "normal, every outcome, mean", "outcome", EquivalenceBand{.relative = 0.03}, n,
             "mu = 0.0132162747. Per-run sd sigma / sqrt(100000) = 2.469e-4, which is 1.87 % of a mean this "
             "close to zero; standard error of the difference 7.81e-5, four of them 2.36 % of the mean: band 3 % "
             "relative, decidable up to a difference of 2.65e-4 (2.0 %)."),
        stat(kNodeB, 1, Reduction::Count, "normal, every outcome, outcomes written", "samples", exact, n,
             "`Number of Samples/Distribution` exactly."),
    };
    c.opnet_scenario = "NLVC3";
    c.opnet_probe = "NLVC3";
    c.opnet_note =
        "Reference scenario NLVC3: the installed network model Distributions-dist_outcome_visualizer and "
        "its probe list, copied by program under a private name with nothing changed but the node model's "
        "name, which is a private copy of `Dist Outcome Visualizer` running a private copy of `dist_source` "
        "(the installation has no compiled object of that process model, and nothing may be compiled into "
        "it). The copies were proven equal to the originals attribute by attribute before the first run. "
        "Seed per run from the list above, duration 3600 s, the probe list's four probes. The recipe and "
        "the proof are in sim/validation/cases/dist-outcome-visualizer.md.";
    return c;
}

}  // namespace netlab::validate
