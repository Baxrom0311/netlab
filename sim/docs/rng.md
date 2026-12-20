# rng module design note

Library `netlab_rng`, namespace `netlab::rng`. Headers: `generator.hpp`, `distributions.hpp`, `pdf_spec.hpp`.

## Generator
xoshiro256** (256-bit state, period 2^256-1, passes BigCrush), seeded with splitmix64.
Chosen over PCG64 because it needs only 64-bit integer ops (no 128-bit multiply) and has a
published jump function. All integer output is bit-exact on every platform.

`Rng(seed, stream_id, substream)` hashes the three coordinates through the splitmix64 finalizer
(distinct additive constants so coordinate permutations differ), then expands the 64-bit hash into
the 256-bit state with splitmix64. A stream depends only on its coordinates, never on creation order,
event interleaving or thread count: give every process/module its own `(seed, stream_id)`.
`jump()` (2^128 steps) is available for explicit partitioning.

`uniform01` uses 53 bits ([0,1)); `uniform_open` gives (0,1] for `log`. `below`/`uniform_int` use
Lemire's unbiased method with a portable 64x64->128 high-multiply.

## Distributions
Own implementations, no `std::*_distribution`: uniform, exponential (inversion), normal (Box-Muller,
stateless: 2 uniforms per sample, the sine branch is discarded so a sample never depends on
hidden state), lognormal, gamma (Marsaglia-Tsang, shape<1 boost), erlang, weibull, pareto,
triangular, poisson (Knuth <30, PTRS above), binomial (inversion when n*min(p,1-p)<30, BTRS above),
geometric, bernoulli, discrete/empirical (Vose alias table).

**Added 2026-12-20, finding N9** -- the OPNET predefined names this table was missing:
chi_square (= Gamma(dof/2, 2), so it reuses the gamma sampler), extreme (Gumbel, the type-I
extreme value of a maximum), laplace, logistic, power_function (pareto's inverse) and rayleigh,
plus the custom `smoothed pareto` (`oms_dist_support.ex.c:1190-1216`, adapted from the reference's
own transform and marked as such) -- an exponential of mean scale/shape truncated at `scale` and
continued by a pareto tail above it, the two branches meeting exactly at `scale`; its k-th moment
is finite only for shape > k, so the mean is infinite at and below shape 1 and the variance at and
below shape 2. Each is a single inverse-CDF transform consuming **exactly one draw** whatever its
parameters -- `smoothed pareto` picks its branch from the draw and both branches cost the same one
-- plus
`scripted`, which plays a table back cyclically and consumes **no draw at all**
(`oms_dist_support.ex.c:664-681`). `extreme`, `laplace` and `logistic` are the first samplers here
whose transform diverges at both ends of the unit interval, so they draw from an open (0,1): the
one draw in 2^53 that `uniform_open` puts exactly on 1 is read as the adjacent grid point instead,
because redrawing would make the number of draws per sample depend on the draw. `scripted`'s
playback position is the one piece of state a `Distribution` carries between samples; it belongs
to the distribution, as `current_index` does in the reference's handle, and a copy carries it.
Still absent from OPNET's 23: `fast_normal` alone, which `op_dist_load` aliases to `normal` rather
than giving a shape of its own (the reference's own moment helpers return the same thing for the
two, `:914-917`/`:984-987` against `:898-901`/`:965-968`). The FILE form of `scripted` is implemented as well (2026-12-20): `op_dist_load_from_string`
intercepts the name before it reads either argument as a number, exactly where
`oms_dist_load_from_string:184-196` intercepts it, and hands the file name to
`op_dist_load_from_file`, which reads it with the new `op_prg_gdf_read` and builds the table.
`op_dist_load` itself still refuses the name -- its arguments are doubles, and the reference never
routes `scripted` to `oms_dist_load` either. See `sim/docs/process.md` §9 for what the GDF format
turned out to require.

`smoothed pareto` is reachable here from an attribute string and in the reference is not: both of
the reference's string front ends destroy the blank in the name before the `strcmp` that would
match it -- `oms_dist_load_from_string` runs `oms_string_white_space_trim` over the name
(`:151-154`), which deletes every space, and `oms_dist_scaled_load_from_string` decomposes the
string on `" (,)"` (`:274`), which splits the name in two -- so only a direct C call to
`oms_dist_load` reaches it there and no model in `std/` makes one. Accepting `smoothed pareto`,
`smoothed_pareto` and `smoothedpareto` here is a deliberate deviation (finding N9): refusing the
spellings the reference's own front ends produce would leave the shape as dead here as it is
there. The other custom name, `oms_pareto`, needs no shape of its own -- `oms_dist_pareto_outcome`
(`:1172-1187`) IS `pareto(shape, scale = location)` -- and `op_dist_load` maps it onto `pareto`.

Portability caveat: real-valued samplers call libm (`log`, `exp`, `cos`, `pow`, `lgamma`), which may
differ in the last ulp across platforms. Generator output and integer-valued results are exact except for
vanishingly rare rejection-boundary cases; real-valued pinned tests use a 1e-12 tolerance. Same
binary + same platform is always bit-identical.

## PdfSpec / Distribution
`PdfSpec::parse("exponential(0.5)")` -> name + params. Parameter conventions: exponential(mean),
normal(mean,sd), lognormal(mu,sigma of ln X), gamma/weibull/erlang/pareto(shape-or-k, scale),
geometric(p) = failures before first success, discrete(w0,..) -> index, discrete(v:w,..) /
empirical(..) -> value, chi_square(dof), extreme/laplace/logistic(location, scale),
power_function(shape, scale), rayleigh(sigma) -- note that OPNET's single argument is the MEAN,
which `op_dist_load` converts -- smoothed_pareto(shape, scale), whose arguments are `pareto`'s in
`pareto`'s order where OPNET's are `(location, shape)` -- and scripted(v0,v1,..) -> the table,
cyclically. A name's internal blanks fold to `_`, so OPNET's `power function (shape, scale)` and
`smoothed pareto (location, shape)` -- the only two names with a blank in either table -- parse to
`power_function` and `smoothed_pareto`, which is also what `to_string` prints. `Distribution::create` validates and exposes `sample`, analytic `mean()` and
`variance()`. Errors are `std::expected<_, Error>`; no exceptions.

## Tests
Pinned known-answer vectors (splitmix64 reference, xoshiro reference state, seeded/stream/jump
outputs), stream independence (distinct coordinates, correlation), KS tests (alpha=0.001) for
continuous distributions, chi-square (alpha=0.001, Wilson-Hilferty critical values) for discrete ones,
mean/variance checks, reproducibility. The N9 distributions add three kinds of check on top: the
sampler is applied to the very uniform the stream yields and required to equal the closed-form
inverse CDF computed by hand (1e-12); published chi-square quantiles (3.841459 at dof 1,
18.307038 at dof 10, ... for alpha 0.05, and the 0.01 column) are checked against the CDF the KS
test uses and then reproduced empirically; and the draw count per sample is asserted against the
raw generator state, so a rejection loop or a second draw cannot be added without the test
noticing. Seeds are fixed; a failure means a behaviour change.
