#include "netlab/rng/pdf_spec.hpp"

#include <charconv>
#include <cmath>
#include <iterator>
#include <limits>
#include <numbers>

namespace netlab::rng {

namespace {

constexpr double kInf = std::numeric_limits<double>::infinity();

std::string_view trim(std::string_view s) {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\n')) s.remove_prefix(1);
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\n')) s.remove_suffix(1);
    return s;
}

std::expected<double, Error> parse_number(std::string_view s) {
    s = trim(s);
    if (!s.empty() && s.front() == '+') s.remove_prefix(1);
    double v = 0;
    const auto [p, ec] = std::from_chars(s.data(), s.data() + s.size(), v);
    if (s.empty() || ec != std::errc{} || p != s.data() + s.size() || !std::isfinite(v))
        return std::unexpected(Error{"invalid number: '" + std::string(s) + "'"});
    return v;
}

std::string fmt(double v) {
    char buf[64];
    const auto [p, ec] = std::to_chars(buf, buf + sizeof buf, v);
    return ec == std::errc{} ? std::string(buf, p) : std::string("nan");
}

struct Shape {
    const char* name;
    std::size_t nparams;
};
constexpr Shape kShapes[] = {
    {"constant", 1}, {"uniform", 2}, {"uniform_int", 2}, {"exponential", 1}, {"normal", 2},
    {"lognormal", 2}, {"gamma", 2}, {"erlang", 2}, {"weibull", 2}, {"pareto", 2},
    {"triangular", 3}, {"poisson", 1}, {"binomial", 2}, {"geometric", 1}, {"bernoulli", 1},
    // Finding N9: the OPNET names this table was missing. `scripted` is not here because its
    // argument count is variable, like `discrete`'s.
    {"chi_square", 1}, {"extreme", 2}, {"laplace", 2}, {"logistic", 2}, {"power_function", 2},
    {"rayleigh", 1}, {"smoothed_pareto", 2},
};

}  // namespace

std::expected<PdfSpec, Error> PdfSpec::parse(std::string_view text) {
    text = trim(text);
    const auto open = text.find('(');
    if (open == std::string_view::npos || text.empty() || text.back() != ')')
        return std::unexpected(Error{"expected name(args): '" + std::string(text) + "'"});
    PdfSpec spec;
    for (char c : trim(text.substr(0, open))) {
        // Internal blanks fold to '_' so that OPNET's two-word names -- `power function (shape,
        // scale)` and the custom `smoothed pareto` -- name the same shapes as our canonical
        // `power_function` and `smoothed_pareto` (finding N9). Those are the only two names in
        // either table that contain a blank, so nothing else is affected, and `to_string` prints
        // the folded form, which keeps the round trip exact.
        const char l = static_cast<char>((c >= 'A' && c <= 'Z') ? c - 'A' + 'a' : c);
        spec.name += (l == ' ' || l == '\t') ? '_' : l;
    }
    if (spec.name == "empirical") spec.name = "discrete";
    std::string_view args = trim(text.substr(open + 1, text.size() - open - 2));

    bool any_pair = false, any_plain = false;
    while (!args.empty()) {
        const auto comma = args.find(',');
        const std::string_view tok = trim(args.substr(0, comma));
        args = comma == std::string_view::npos ? std::string_view{} : args.substr(comma + 1);
        if (comma != std::string_view::npos && trim(args).empty())
            return std::unexpected(Error{"trailing comma"});
        const auto colon = tok.find(':');
        if (colon == std::string_view::npos) {
            auto v = parse_number(tok);
            if (!v) return std::unexpected(v.error());
            spec.params.push_back(*v);
            any_plain = true;
        } else {
            auto v = parse_number(tok.substr(0, colon));
            auto w = parse_number(tok.substr(colon + 1));
            if (!v) return std::unexpected(v.error());
            if (!w) return std::unexpected(w.error());
            spec.values.push_back(*v);
            spec.params.push_back(*w);
            any_pair = true;
        }
    }
    if (any_pair && any_plain) return std::unexpected(Error{"mixed 'v:w' and plain arguments"});
    if (any_pair && spec.name != "discrete")
        return std::unexpected(Error{"'v:w' arguments only valid for discrete"});
    return spec;
}

std::string PdfSpec::to_string() const {
    std::string out = name + "(";
    for (std::size_t i = 0; i < params.size(); ++i) {
        if (i) out += ",";
        if (!values.empty()) out += fmt(values[i]) + ":";
        out += fmt(params[i]);
    }
    return out + ")";
}

std::expected<Distribution, Error> Distribution::parse(std::string_view text) {
    auto spec = PdfSpec::parse(text);
    if (!spec) return std::unexpected(spec.error());
    return create(*spec);
}

std::expected<Distribution, Error> Distribution::create(const PdfSpec& spec) {
    auto fail = [&](const std::string& m) -> std::expected<Distribution, Error> {
        return std::unexpected(Error{spec.name + ": " + m});
    };
    const auto& p = spec.params;
    Kind kind{};
    if (spec.name == "scripted") {
        // `scripted` carries a TABLE, not parameters: `oms_dist_load_from_file` reads a csv or gdf
        // into `file_outcome_ptr [0 .. num_outcomes)` and plays it back cyclically
        // (oms_dist_support.ex.c:420-484, :664-681). Here the table is the argument list, so that
        // `netlab::rng` stays free of file access and the spec still round-trips through text; the
        // file is read one layer up, by the caller that holds the file name.
        if (p.empty()) return fail("needs at least one outcome");
        for (double v : p)
            if (!std::isfinite(v)) return fail("outcomes must be finite");
        if (!spec.values.empty()) return fail("unexpected 'v:w' arguments");
        return Distribution(spec, Kind::Scripted);
    }
    if (spec.name == "discrete") {
        if (p.empty()) return fail("needs at least one weight");
        if (!spec.values.empty() && spec.values.size() != p.size()) return fail("value/weight mismatch");
        double total = 0;
        for (double w : p) {
            if (!(w >= 0)) return fail("weights must be >= 0");
            total += w;
        }
        if (!(total > 0) || !std::isfinite(total)) return fail("weights must have a positive finite sum");
        Distribution d(spec, Kind::Discrete);
        d.alias_ = AliasTable(p);
        return d;
    }
    // Index-aligned with kShapes above; a mismatch is caught by the static_assert that follows.
    static constexpr Kind kKinds[] = {Kind::Constant, Kind::Uniform, Kind::UniformInt, Kind::Exponential,
                                      Kind::Normal, Kind::Lognormal, Kind::Gamma, Kind::Erlang,
                                      Kind::Weibull, Kind::Pareto, Kind::Triangular, Kind::Poisson,
                                      Kind::Binomial, Kind::Geometric, Kind::Bernoulli,
                                      Kind::ChiSquare, Kind::Extreme, Kind::Laplace, Kind::Logistic,
                                      Kind::PowerFunction, Kind::Rayleigh, Kind::SmoothedPareto};
    static_assert(std::size(kKinds) == std::size(kShapes));
    bool found = false;
    for (std::size_t i = 0; i < std::size(kShapes); ++i) {
        if (spec.name != kShapes[i].name) continue;
        if (!spec.values.empty()) return fail("unexpected 'v:w' arguments");
        if (p.size() != kShapes[i].nparams)
            return fail("expects " + std::to_string(kShapes[i].nparams) + " parameter(s), got " +
                        std::to_string(p.size()));
        kind = kKinds[i];
        found = true;
        break;
    }
    if (!found) return fail("unknown distribution");

    switch (kind) {
        case Kind::Constant: break;
        case Kind::Uniform:
            if (!(p[0] <= p[1])) return fail("requires lo <= hi");
            break;
        case Kind::UniformInt:
            if (!(p[0] <= p[1]) || p[0] != std::floor(p[0]) || p[1] != std::floor(p[1]) ||
                std::fabs(p[0]) > 9e15 || std::fabs(p[1]) > 9e15)
                return fail("requires integers lo <= hi (|x| <= 9e15)");
            break;
        case Kind::Exponential:
            if (!(p[0] > 0)) return fail("mean must be > 0");
            break;
        case Kind::Normal:
        case Kind::Lognormal:
            if (!(p[1] >= 0)) return fail("sigma must be >= 0");
            break;
        case Kind::Gamma:
        case Kind::Weibull:
        case Kind::Pareto:
            if (!(p[0] > 0) || !(p[1] > 0)) return fail("shape and scale must be > 0");
            break;
        case Kind::Erlang:
            if (!(p[0] >= 1) || p[0] != std::floor(p[0]) || p[0] > 4e9 || !(p[1] > 0))
                return fail("requires integer k >= 1 and scale > 0");
            break;
        case Kind::Triangular:
            if (!(p[0] <= p[1] && p[1] <= p[2])) return fail("requires lo <= mode <= hi");
            break;
        case Kind::Poisson:
            if (!(p[0] >= 0) || p[0] > 1e9) return fail("mean must be in [0, 1e9]");
            break;
        case Kind::Binomial:
            if (!(p[0] >= 0) || p[0] != std::floor(p[0]) || p[0] > 9e15 || !(p[1] >= 0 && p[1] <= 1))
                return fail("requires integer n >= 0 and p in [0,1]");
            break;
        case Kind::Geometric:
            if (!(p[0] > 0 && p[0] <= 1)) return fail("p must be in (0,1]");
            break;
        case Kind::Bernoulli:
            if (!(p[0] >= 0 && p[0] <= 1)) return fail("p must be in [0,1]");
            break;
        case Kind::ChiSquare:
            if (!(p[0] > 0)) return fail("degrees of freedom must be > 0");
            break;
        case Kind::Extreme:
        case Kind::Laplace:
        case Kind::Logistic:
            if (!(p[1] > 0)) return fail("scale must be > 0");
            break;
        case Kind::PowerFunction:
        case Kind::SmoothedPareto:
            if (!(p[0] > 0) || !(p[1] > 0)) return fail("shape and scale must be > 0");
            break;
        case Kind::Rayleigh:
            if (!(p[0] > 0)) return fail("sigma must be > 0");
            break;
        case Kind::Discrete:
        case Kind::Scripted: break;
    }
    return Distribution(spec, kind);
}

double Distribution::sample(Rng& r) const {
    const auto& p = spec_.params;
    switch (kind_) {
        case Kind::Constant: return p[0];
        case Kind::Uniform: return uniform_real(r, p[0], p[1]);
        case Kind::UniformInt:
            return static_cast<double>(r.uniform_int(static_cast<std::int64_t>(p[0]), static_cast<std::int64_t>(p[1])));
        case Kind::Exponential: return exponential(r, p[0]);
        case Kind::Normal: return normal(r, p[0], p[1]);
        case Kind::Lognormal: return lognormal(r, p[0], p[1]);
        case Kind::Gamma: return gamma(r, p[0], p[1]);
        case Kind::Erlang: return erlang(r, static_cast<unsigned>(p[0]), p[1]);
        case Kind::Weibull: return weibull(r, p[0], p[1]);
        case Kind::Pareto: return pareto(r, p[0], p[1]);
        case Kind::Triangular: return triangular(r, p[0], p[1], p[2]);
        case Kind::Poisson: return static_cast<double>(poisson(r, p[0]));
        case Kind::Binomial: return static_cast<double>(binomial(r, static_cast<std::int64_t>(p[0]), p[1]));
        case Kind::Geometric: return static_cast<double>(geometric(r, p[0]));
        case Kind::Bernoulli: return bernoulli(r, p[0]) ? 1.0 : 0.0;
        case Kind::ChiSquare: return chi_square(r, p[0]);
        case Kind::Extreme: return extreme(r, p[0], p[1]);
        case Kind::Laplace: return laplace(r, p[0], p[1]);
        case Kind::Logistic: return logistic(r, p[0], p[1]);
        case Kind::PowerFunction: return power_function(r, p[0], p[1]);
        case Kind::Rayleigh: return rayleigh(r, p[0]);
        case Kind::SmoothedPareto: return smoothed_pareto(r, p[0], p[1]);
        case Kind::Scripted: {
            // `oms_dist_scripted_file_outcome` (oms_dist_support.ex.c:664-681):
            //     outcome = file_outcome_ptr [*current_index];
            //     *current_index = (*current_index + 1) % num_outcomes;
            // The position is state of the distribution handle, not of the generator, and NO
            // draw is consumed -- a scripted attribute leaves every other stream exactly where it
            // was. See the note on `cursor_` in pdf_spec.hpp.
            const double v = p[cursor_];
            cursor_ = (cursor_ + 1) % p.size();
            return v;
        }
        case Kind::Discrete: {
            const std::size_t i = alias_.sample(r);
            return spec_.values.empty() ? static_cast<double>(i) : spec_.values[i];
        }
    }
    return 0.0;
}

double Distribution::mean() const {
    const auto& p = spec_.params;
    switch (kind_) {
        case Kind::Constant: return p[0];
        case Kind::Uniform:
        case Kind::UniformInt: return 0.5 * (p[0] + p[1]);
        case Kind::Exponential: return p[0];
        case Kind::Normal: return p[0];
        case Kind::Lognormal: return std::exp(p[0] + 0.5 * p[1] * p[1]);
        case Kind::Gamma: return p[0] * p[1];
        case Kind::Erlang: return p[0] * p[1];
        case Kind::Weibull: return p[1] * std::tgamma(1.0 + 1.0 / p[0]);
        case Kind::Pareto: return p[0] > 1 ? p[0] * p[1] / (p[0] - 1) : kInf;
        case Kind::Triangular: return (p[0] + p[1] + p[2]) / 3.0;
        case Kind::Poisson: return p[0];
        case Kind::Binomial: return p[0] * p[1];
        case Kind::Geometric: return (1 - p[0]) / p[0];
        case Kind::Bernoulli: return p[0];
        case Kind::ChiSquare: return p[0];
        case Kind::Extreme: return p[0] + p[1] * std::numbers::egamma;
        case Kind::Laplace: return p[0];
        case Kind::Logistic: return p[0];
        case Kind::PowerFunction: return p[1] * p[0] / (p[0] + 1.0);
        case Kind::Rayleigh: return p[0] * std::sqrt(0.5 * std::numbers::pi);
        case Kind::SmoothedPareto: {
            // Derived for finding N9 from the reference's own transform
            // (oms_dist_support.ex.c:1190-1216) and recorded in the entry; the reference has no
            // moment helper for either custom distribution, so nothing in `std/` states it.
            // With s = shape, L = scale and t = exp(-s),
            //     E[X] = (L/s)(1 - t - s*t) + L*t*s/(s - 1)
            // which is identically (L/s)(1 - t) + L*t/(s - 1) -- the integral of the survival
            // function, the two pieces being the truncated exponential and the pareto tail. The
            // tail integral converges only for s > 1.
            if (!(p[0] > 1.0)) return kInf;
            const double t = std::exp(-p[0]);
            return (p[1] / p[0]) * (1.0 - t - p[0] * t) + p[1] * t * p[0] / (p[0] - 1.0);
        }
        case Kind::Scripted: {
            // The exact mean of a cyclic playback over a whole number of cycles. OURS: the
            // reference has no moment helper for `scripted` at all (oms_dist_mean_compute has no
            // branch for it and would return arg0, which a file-loaded handle never sets).
            double m = 0;
            for (double v : p) m += v;
            return m / static_cast<double>(p.size());
        }
        case Kind::Discrete: {
            double t = 0, m = 0;
            for (std::size_t i = 0; i < p.size(); ++i) {
                t += p[i];
                m += p[i] * (spec_.values.empty() ? static_cast<double>(i) : spec_.values[i]);
            }
            return m / t;
        }
    }
    return 0.0;
}

double Distribution::variance() const {
    const auto& p = spec_.params;
    switch (kind_) {
        case Kind::Constant: return 0.0;
        case Kind::Uniform: return (p[1] - p[0]) * (p[1] - p[0]) / 12.0;
        case Kind::UniformInt: return ((p[1] - p[0] + 1) * (p[1] - p[0] + 1) - 1) / 12.0;
        case Kind::Exponential: return p[0] * p[0];
        case Kind::Normal: return p[1] * p[1];
        case Kind::Lognormal: return (std::exp(p[1] * p[1]) - 1.0) * std::exp(2 * p[0] + p[1] * p[1]);
        case Kind::Gamma: return p[0] * p[1] * p[1];
        case Kind::Erlang: return p[0] * p[1] * p[1];
        case Kind::Weibull: {
            const double g1 = std::tgamma(1.0 + 1.0 / p[0]);
            return p[1] * p[1] * (std::tgamma(1.0 + 2.0 / p[0]) - g1 * g1);
        }
        case Kind::Pareto:
            return p[0] > 2 ? p[1] * p[1] * p[0] / ((p[0] - 1) * (p[0] - 1) * (p[0] - 2)) : kInf;
        case Kind::Triangular: {
            const double a = p[0], b = p[2], c = p[1];
            return (a * a + b * b + c * c - a * b - a * c - b * c) / 18.0;
        }
        case Kind::Poisson: return p[0];
        case Kind::Binomial: return p[0] * p[1] * (1 - p[1]);
        case Kind::Geometric: return (1 - p[0]) / (p[0] * p[0]);
        case Kind::Bernoulli: return p[0] * (1 - p[0]);
        case Kind::ChiSquare: return 2.0 * p[0];
        case Kind::Extreme: return std::numbers::pi * std::numbers::pi * p[1] * p[1] / 6.0;
        case Kind::Laplace: return 2.0 * p[1] * p[1];
        case Kind::Logistic: return std::numbers::pi * std::numbers::pi * p[1] * p[1] / 3.0;
        case Kind::PowerFunction:
            return p[1] * p[1] * p[0] / ((p[0] + 2.0) * (p[0] + 1.0) * (p[0] + 1.0));
        case Kind::Rayleigh: return (2.0 - 0.5 * std::numbers::pi) * p[0] * p[0];
        case Kind::SmoothedPareto: {
            // E[X^2] = 2*(L/s)^2*(1 - t - s*t) + 2*L^2*t/(s - 2), by the same survival integral;
            // the tail term converges only for s > 2, so the variance is infinite below that even
            // where the mean is finite.
            if (!(p[0] > 2.0)) return kInf;
            const double t = std::exp(-p[0]);
            const double ls = p[1] / p[0];
            const double m = mean();
            return 2.0 * ls * ls * (1.0 - t - p[0] * t) + 2.0 * p[1] * p[1] * t / (p[0] - 2.0) - m * m;
        }
        case Kind::Scripted: {
            const double m = mean();
            double v = 0;
            for (double x : p) v += (x - m) * (x - m);
            return v / static_cast<double>(p.size());
        }
        case Kind::Discrete: {
            const double m = mean();
            double t = 0, v = 0;
            for (std::size_t i = 0; i < p.size(); ++i) {
                const double x = spec_.values.empty() ? static_cast<double>(i) : spec_.values[i];
                t += p[i];
                v += p[i] * (x - m) * (x - m);
            }
            return v / t;
        }
    }
    return 0.0;
}

}  // namespace netlab::rng
