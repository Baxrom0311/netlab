#pragma once
// PdfSpec: a distribution name plus parameters, parsed from / printed to text such as
// "exponential(0.5)" or "discrete(1:0.2, 5:0.8)". Distribution: a validated, ready to
// sample instance built from a spec.
//
// Grammar:  name '(' [ arg { ',' arg } ] ')'     arg := number | number ':' number
// Names are case-insensitive. Parameter order and meaning:
//   constant(v)              uniform(lo,hi)          uniform_int(lo,hi)  [inclusive]
//   exponential(mean)        normal(mean,stddev)     lognormal(mu,sigma) [of ln X]
//   gamma(shape,scale)       erlang(k,scale)         weibull(shape,scale)
//   pareto(shape,scale)      triangular(lo,mode,hi)  poisson(mean)
//   binomial(n,p)            geometric(p)  [failures before 1st success, from 0]
//   bernoulli(p)  [returns 0 or 1]
//   discrete(w0,w1,...)      -> index i with probability proportional to w_i
//   discrete(v0:w0,v1:w1,..) / empirical(...) -> value v_i with probability ~ w_i
// Added for finding N9, in OPNET's own argument order except where noted (see sim/docs/rng.md):
//   chi_square(dof)          extreme(location,scale)  [Gumbel]
//   laplace(location,scale)  logistic(location,scale)
//   power_function(shape,scale)  [also spelled `power function`, as OPNET spells it]
//   rayleigh(sigma)          [OPNET's single argument is the MEAN; op_dist_load converts]
//   smoothed_pareto(shape,scale)  [also `smoothed pareto`, as OPNET spells it; OPNET's order is
//                            (location, shape) -- location is the scale, as for `pareto`]
//   scripted(v0,v1,...)      -> the table played back cyclically, consuming NO draw
#include <expected>
#include <string>
#include <string_view>
#include <vector>

#include "netlab/rng/distributions.hpp"
#include "netlab/rng/generator.hpp"

namespace netlab::rng {

struct Error {
    std::string message;
};

struct PdfSpec {
    std::string name;                // canonical lower case
    std::vector<double> params;      // for discrete: the weights
    std::vector<double> values;      // for discrete: the outcome values (empty => indices)

    [[nodiscard]] static std::expected<PdfSpec, Error> parse(std::string_view text);
    // Canonical text; parse(to_string()) round-trips exactly.
    [[nodiscard]] std::string to_string() const;
    friend bool operator==(const PdfSpec&, const PdfSpec&) = default;
};

class Distribution {
public:
    // Validates parameter counts and ranges.
    [[nodiscard]] static std::expected<Distribution, Error> create(const PdfSpec& spec);
    [[nodiscard]] static std::expected<Distribution, Error> parse(std::string_view text);

    // Draw one value (integer distributions return it as double).
    [[nodiscard]] double sample(Rng& r) const;
    // Analytic moments (may be +infinity, e.g. Pareto with shape <= 1).
    [[nodiscard]] double mean() const;
    [[nodiscard]] double variance() const;

    [[nodiscard]] const PdfSpec& spec() const noexcept { return spec_; }
    [[nodiscard]] std::string to_string() const { return spec_.to_string(); }

    // `scripted` only: the playback position, and a rewind to the start of the table. Every other
    // kind reports 0 and ignores the rewind.
    [[nodiscard]] std::size_t cursor() const noexcept { return cursor_; }
    void restart() noexcept { cursor_ = 0; }

private:
    enum class Kind {
        Constant, Uniform, UniformInt, Exponential, Normal, Lognormal, Gamma, Erlang,
        Weibull, Pareto, Triangular, Poisson, Binomial, Geometric, Bernoulli, Discrete,
        ChiSquare, Extreme, Laplace, Logistic, PowerFunction, Rayleigh, SmoothedPareto, Scripted
    };
    Distribution(PdfSpec spec, Kind kind) : spec_(std::move(spec)), kind_(kind) {}
    PdfSpec spec_;
    Kind kind_;
    AliasTable alias_;
    // `scripted`'s playback position. It is the only state a Distribution carries across samples,
    // and it is mutable because the position belongs to the distribution rather than to the
    // generator -- the reference keeps `current_index` in the distribution handle too
    // (oms_dist_support.ex.c:458, :674-678) and `oms_dist_outcome` advances it through a const-looking
    // call as well. Determinism: a Distribution is owned by one caller, a copy carries the
    // position with it, and `sample` consumes no draw for this kind, so the sequence a scripted
    // attribute yields depends only on its table and on how many times its OWN owner has sampled
    // it -- never on any other stream, on thread count or on partitioning.
    mutable std::size_t cursor_ = 0;
};

}  // namespace netlab::rng
