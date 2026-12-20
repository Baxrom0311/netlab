// Registrations the CLI always has: three small reference process models (enough to run and
// validate a model end to end without any protocol module in the build) and the distribution
// table of netlab::rng, which `netlab info` prints.
#include <cmath>
#include <memory>
#include <string>

#include "netlab/cli/registry.hpp"
#include "netlab/netmodel/behaviours.hpp"
#include "netlab/rng/pdf_spec.hpp"

namespace netlab::cli {
namespace {

model::AttrDef attr_double(std::string name, double def, std::string units, std::string description) {
    auto d = model::AttrDef::make(std::move(name), model::ValueKind::Double, model::Value::real(def));
    d.units = std::move(units);
    d.description = std::move(description);
    d.promoted = true;
    return d;
}

model::AttrDef attr_int_def(std::string name, std::int64_t def, std::string units, std::string description) {
    auto d = model::AttrDef::make(std::move(name), model::ValueKind::Int, model::Value::integer(def));
    d.units = std::move(units);
    d.description = std::move(description);
    d.promoted = true;
    return d;
}

SimTime seconds_or(const netmodel::ProcessSpec& spec, std::string_view name, double def) {
    const double v = attr_number(spec, name).value_or(def);
    return SimTime::from_seconds(v < 0 || !std::isfinite(v) ? def : v);
}

std::uint64_t count_or(const netmodel::ProcessSpec& spec, std::string_view name, std::int64_t def) {
    const std::int64_t v = attr_int(spec, name).value_or(def);
    return v < 0 ? 0u : static_cast<std::uint64_t>(v);
}

void register_builtin_processes(Registry& r) {
    {
        ProcessModelInfo p;
        p.name = "builtin.source";
        p.provider = "cli";
        p.description = "Periodic packet source on output stream 0 (reference model, no protocol).";
        // The attribute interface is netlab's own on purpose: plain scalars with lowercase names,
        // not the reference tool's `Start Time` / `Packet Interarrival Time` / `Packet Size` /
        // `Packet Format` / `Stop Time`, whose values are distribution strings ("constant (1.0)")
        // and whose Start Time defaults to 10 s. The faithful counterpart lives in
        // netlab::process as the FSM model `simple_source`; using those names here for a double
        // would claim a compatibility this model does not have. The statistic name below, in
        // contrast, is the reference name character for character - statistic names are the join
        // key of the planned comparison against the real tool. See sim/docs/cli.md, PLUGINS.
        p.attributes = {
            attr_double("start time", 0.0, "s", "simulation time of the first packet"),
            attr_double("interarrival time", 1.0, "s", "constant gap between packets"),
            attr_int_def("packet size", 1024, "bits", "total size of every generated packet"),
            attr_int_def("packet count", 0, "packets", "0 = until the end of the run"),
        };
        p.statistics = {{"Traffic Source.Traffic Sent (packets/sec)", "packets/sec", "packets handed to stream 0"}};
        p.factory = [](const netmodel::ProcessSpec& spec) -> std::unique_ptr<netmodel::ProcessBehaviour> {
            const SimTime start = seconds_or(spec, "start time", 0.0);
            SimTime interval = seconds_or(spec, "interarrival time", 1.0);
            if (interval.ps() <= 0) interval = SimTime::from_seconds(1.0);
            const std::uint64_t size = count_or(spec, "packet size", 1024);
            const std::uint64_t count = count_or(spec, "packet count", 0);
            return std::make_unique<netmodel::behaviours::PeriodicSource>(start, interval, size, count);
        };
        r.add_process_model(std::move(p));
    }
    {
        ProcessModelInfo p;
        p.name = "builtin.forwarder";
        p.provider = "cli";
        p.description = "Forwards every packet of any input stream to one output stream.";
        p.attributes = {attr_int_def("out stream", 0, "", "output stream index packets leave on")};
        p.factory = [](const netmodel::ProcessSpec& spec) -> std::unique_ptr<netmodel::ProcessBehaviour> {
            const std::int64_t out = attr_int(spec, "out stream").value_or(0);
            const auto idx = out < 0 || out > 0xFFFF ? 0u : static_cast<unsigned>(out);
            return std::make_unique<netmodel::behaviours::Forwarder>(idx);
        };
        r.add_process_model(std::move(p));
    }
    {
        ProcessModelInfo p;
        p.name = "builtin.sink";
        p.provider = "cli";
        p.description = "Destroys every packet and records throughput and end-to-end delay.";
        p.statistics = {
            {"Traffic Sink.Traffic Received (packets/sec)", "packets/sec", "accepted packets per second"},
            {"Traffic Sink.End-to-End Delay (seconds)", "s", "arrival time minus creation time"},
        };
        p.factory = [](const netmodel::ProcessSpec&) -> std::unique_ptr<netmodel::ProcessBehaviour> {
            return std::make_unique<netmodel::behaviours::Sink>();
        };
        r.add_process_model(std::move(p));
    }
}

// The distributions netlab::rng accepts, with their parameter order. Checked against
// rng::PdfSpec::parse by netlab_cli_tests (every row must parse, and parsing must reject a name
// that is not in this table), so the table cannot silently drift from the rng module.
void register_distributions(Registry& r) {
    // The fourth column says where the reference tool's op_dist_load table parameterises the
    // same distribution differently, so a value copied out of an OPNET model is not pasted into a
    // netlab model unnoticed: it would sample a different distribution without any error. The
    // semantics themselves are netlab::rng's decision (sim/docs/rng.md); this table only has to
    // say so. Finding N9 (2026-12-20) closed most of the gap this comment used to describe: of the
    // OPNET names netlab had no equivalent for - chi_square, extreme, laplace, logistic,
    // power function, rayleigh, scripted, fast_normal, plus the custom oms_pareto and
    // smoothed pareto - only fast_normal is still absent from this table, and only because
    // op_dist_load aliases it to normal rather than needing a distinct shape (oms_pareto needs no
    // row either: it IS `pareto`, under another name). sim/docs/cli.md keeps the full comparison.
    static constexpr struct {
        const char* name;
        const char* signature;
        const char* description;
        const char* opnet;
    } kDists[] = {
        {"constant", "constant(v)", "always v", ""},
        {"uniform", "uniform(lo,hi)", "continuous uniform on [lo,hi)", ""},
        {"uniform_int", "uniform_int(lo,hi)", "integers lo..hi, inclusive", ""},
        {"exponential", "exponential(mean)", "memoryless interarrival times", ""},
        {"normal", "normal(mean,stddev)", "Gaussian", "op_dist_load takes (mean, variance)"},
        {"lognormal", "lognormal(mu,sigma)", "exp of a normal with those parameters",
         "op_dist_load takes (mean outcome, outcome variance)"},
        {"gamma", "gamma(shape,scale)", "Marsaglia-Tsang", "op_dist_load order: (scale, shape)"},
        {"erlang", "erlang(k,scale)", "sum of k exponentials of mean scale",
         "op_dist_load takes (shape, mean): k = arg0, scale = arg1/arg0 (finding N8)"},
        {"weibull", "weibull(shape,scale)", "Weibull", ""},
        {"pareto", "pareto(shape,scale)", "heavy tail, support [scale,inf)",
         "op_dist_load order: (location, shape)"},
        {"triangular", "triangular(lo,mode,hi)", "triangular",
         "op_dist_load is the symmetrical (min, max)"},
        {"poisson", "poisson(mean)", "counts", ""},
        {"binomial", "binomial(n,p)", "successes in n trials", ""},
        {"geometric", "geometric(p)", "failures before the first success", ""},
        {"bernoulli", "bernoulli(p)", "0 or 1", ""},
        {"discrete", "discrete(w0,w1,...) | discrete(v0:w0,...)", "weighted index or weighted values",
         "no equivalent predefined distribution"},
        {"empirical", "empirical(v0:w0,...)", "alias of discrete with explicit values",
         "OPNET reads tabular PDFs built with the PDF Editor instead"},
        // Added 2026-12-20, finding N9.
        {"chi_square", "chi_square(dof)", "chi-square; Gamma(dof/2, 2), mean dof", ""},
        {"extreme", "extreme(location,scale)", "Gumbel, the type-I extreme value of a maximum", ""},
        {"laplace", "laplace(location,scale)", "double exponential", ""},
        {"logistic", "logistic(location,scale)", "logistic", ""},
        {"power_function", "power_function(shape,scale)", "(x/scale)^shape on [0,scale); pareto's inverse",
         "op_dist_load spells it `power function`, with a blank"},
        {"rayleigh", "rayleigh(sigma)", "x/sigma^2 * exp(-x^2/2sigma^2), mean sigma*sqrt(pi/2)",
         "op_dist_load's one argument is the MEAN, not sigma"},
        {"smoothed_pareto", "smoothed_pareto(shape,scale)",
         "exponential of mean scale/shape up to scale, pareto tail above it",
         "op_dist_load spells it `smoothed pareto`, with a blank, and its order is (location, shape)"},
        {"scripted", "scripted(v0,v1,...)", "plays the table back cyclically, consuming no draw",
         "op_dist_load takes a csv/gdf FILE NAME; reading it needs op_prg_gdf_read, still absent"},
    };
    for (const auto& d : kDists)
        r.add_distribution(DistributionInfo{d.name, d.signature, d.description, d.opnet});
}

}  // namespace

void register_builtins(Registry& r) {
    register_builtin_processes(r);
    register_distributions(r);
}

}  // namespace netlab::cli
