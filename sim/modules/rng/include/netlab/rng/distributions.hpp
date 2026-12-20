#pragma once
// Distribution samplers implemented from scratch (the std:: distribution classes are
// not portable across standard libraries). Each function consumes a deterministic
// number of draws from the Rng given the parameters and the stream state, so results
// depend only on (stream, parameters).
//
// Real-valued samplers use std::log/exp/sqrt/cos/lgamma; sqrt is exactly rounded by
// IEEE-754, the others may differ in the last ulp between libm implementations.
// Integer-valued samplers inherit that only through their rejection tests, so they
// agree across platforms except with vanishing probability. See sim/docs/rng.md.
//
// Parameters are NOT validated here (hot path); PdfSpec/Distribution validate.
#include <cstdint>
#include <vector>

#include "netlab/rng/generator.hpp"

namespace netlab::rng {

[[nodiscard]] double uniform_real(Rng& r, double lo, double hi) noexcept;   // [lo, hi)
[[nodiscard]] double exponential(Rng& r, double mean) noexcept;
// Box-Muller (stateless variant: one cos branch per call, two uniforms consumed).
[[nodiscard]] double normal(Rng& r, double mean, double stddev) noexcept;
[[nodiscard]] double lognormal(Rng& r, double mu, double sigma) noexcept;   // exp(N(mu,sigma))
// Marsaglia-Tsang; shape > 0, scale > 0.
[[nodiscard]] double gamma(Rng& r, double shape, double scale) noexcept;
// Sum of k exponentials, each with the given mean (scale).
[[nodiscard]] double erlang(Rng& r, unsigned k, double scale) noexcept;
[[nodiscard]] double weibull(Rng& r, double shape, double scale) noexcept;
[[nodiscard]] double pareto(Rng& r, double shape, double scale) noexcept;   // support [scale, inf)
[[nodiscard]] double triangular(Rng& r, double lo, double mode, double hi) noexcept;
// Knuth multiplication for mean < 30, PTRS (Hoermann 1993) otherwise.
[[nodiscard]] std::int64_t poisson(Rng& r, double mean) noexcept;
// Inversion when n*min(p,1-p) < 30, BTRS (Hoermann 1993) otherwise.
[[nodiscard]] std::int64_t binomial(Rng& r, std::int64_t n, double p) noexcept;
// Number of failures before the first success, support {0,1,2,...}; p in (0,1].
[[nodiscard]] std::int64_t geometric(Rng& r, double p) noexcept;
[[nodiscard]] bool bernoulli(Rng& r, double p) noexcept;

// ---- the OPNET names this table was missing (finding N9) --------------------------------------
// Parameterised the way the rest of this header is: in the distribution's own natural parameters,
// with `op_dist_load` converting OPNET's arguments (`rayleigh` is the only one whose OPNET
// argument is not a natural parameter -- it is the mean). Each of the six inverse-CDF samplers
// consumes EXACTLY ONE draw whatever its parameters, which is what keeps a stream replayable when
// several distributions share it; `chi_square` inherits `gamma`'s rejection loop and so consumes a
// variable number, as `gamma` and `erlang` already do.
//
// `extreme`, `laplace` and `logistic` are the first samplers here whose transform diverges at
// BOTH ends of the unit interval, so they draw from the open interval (see `uniform_unit_open` in
// the .cpp) rather than from `uniform_open`'s (0,1].

// Chi-square with `dof` degrees of freedom; Gamma(dof/2, 2). Mean dof, variance 2*dof.
[[nodiscard]] double chi_square(Rng& r, double dof) noexcept;
// Gumbel, the type-I extreme-value distribution of a maximum:
// F(x) = exp(-exp(-(x - location) / scale)). Mean location + scale*egamma.
[[nodiscard]] double extreme(Rng& r, double location, double scale) noexcept;
// Laplace (double exponential): f(x) = exp(-|x - location| / scale) / (2*scale).
[[nodiscard]] double laplace(Rng& r, double location, double scale) noexcept;
// Logistic: F(x) = 1 / (1 + exp(-(x - location) / scale)). Variance (scale*pi)^2 / 3.
[[nodiscard]] double logistic(Rng& r, double location, double scale) noexcept;
// Power function: F(x) = (x/scale)^shape on [0, scale) -- pareto's inverse. Mean
// scale*shape/(shape+1).
[[nodiscard]] double power_function(Rng& r, double shape, double scale) noexcept;
// Rayleigh: F(x) = 1 - exp(-x^2 / (2*sigma^2)), support [0, inf). Mean sigma*sqrt(pi/2).
[[nodiscard]] double rayleigh(Rng& r, double sigma) noexcept;
// Smoothed pareto, OPNET's second custom distribution (`oms_dist_load:594-598`, finding N9).
// Arguments are `pareto`'s, in `pareto`'s order: OPNET's `location_parameter` is the scale.
// An exponential of mean scale/shape below `scale`, continued by a pareto tail above it:
//   F(x) = 1 - exp(-shape*x/scale)   on (0, scale]
//   F(x) = 1 - (scale / (e*x))^shape on (scale, inf)
// Mean finite only for shape > 1, variance only for shape > 2. One draw, whatever the parameters.
[[nodiscard]] double smoothed_pareto(Rng& r, double shape, double scale) noexcept;

// Walker/Vose alias table: O(1) sampling of an index from non-negative weights.
class AliasTable {
public:
    AliasTable() = default;
    // Requires at least one weight, all finite and >= 0, with positive sum.
    explicit AliasTable(const std::vector<double>& weights);
    [[nodiscard]] std::size_t sample(Rng& r) const noexcept;  // consumes 2 draws
    [[nodiscard]] std::size_t size() const noexcept { return prob_.size(); }

private:
    std::vector<double> prob_;
    std::vector<std::uint32_t> alias_;
};

}  // namespace netlab::rng
