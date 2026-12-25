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

### Why per-process streams, and what they cost against the reference (measured 2026-12-20)

The reference has **one generator for a whole simulation**. Measured by running it: in a two-module
probe node, module `pa` alternating draws between a `uniform (0,1)` handle and an
`exponential (1.0)` handle consumed the same contiguous sequence as `pa` drawing from one handle,
and module `pb`'s first eight draws were `pa`'s draws 8..15. Distribution handles are shared
process-wide (two modules were handed the same `Distribution*`) but hold no draw state of their
own; the stream lives in the generator object, which `op_dist_outcome` takes from the simulation
context. So there, draw order *is* event order.

Two consequences, both deliberate here:

* Our `(seed, stream_id)` coordinates make a draw depend on who is drawing and not on when, which
  is what keeps results bit-identical across thread counts and partitionings -- `CONTRACT.md`
  makes that binding and it is not negotiable against fidelity.
* Per-draw parity with the reference on any scenario with more than one stochastic source is
  therefore unattainable, and not for want of a seeding convention: it would mean reproducing
  every interleaving of every module's events exactly. Aggregate parity (means, variances,
  distributions, closed forms) is what validation compares, and that is why.

See `reference-findings.md` N6 for the measurement and
`~/netlab-oracles/opnet/ema/refroot/rng-n2-n3-n6/` for the vectors.

## Distributions
Own implementations, no `std::*_distribution`: uniform, exponential (inversion), normal (Box-Muller,
stateless: 2 uniforms per sample, the sine branch is discarded so a sample never depends on
hidden state), lognormal, gamma (Marsaglia-Tsang, shape<1 boost), erlang, weibull, pareto,
triangular, poisson (Knuth <30, PTRS above), binomial (inversion when n*min(p,1-p)<30, BTRS above),
geometric, bernoulli, discrete/empirical (Vose alias table).

**Added 2026-12-20, finding N9** -- the OPNET predefined names this table was missing:
chi_square (= Gamma(dof/2, 2), so it reuses the gamma sampler), extreme (Gumbel, the type-I
extreme value of a maximum), laplace, logistic, power_function (pareto's inverse) and rayleigh,
each a single inverse-CDF transform consuming **exactly one draw** whatever its parameters, plus
`scripted`, which plays a table back cyclically and consumes **no draw at all**
(`oms_dist_support.ex.c:664-681`). `extreme`, `laplace` and `logistic` are the first samplers here
whose transform diverges at both ends of the unit interval, so they draw from an open (0,1): the
one draw in 2^53 that `uniform_open` puts exactly on 1 is read as the adjacent grid point instead,
because redrawing would make the number of draws per sample depend on the draw. `scripted`'s
playback position is the one piece of state a `Distribution` carries between samples; it belongs
to the distribution, as `current_index` does in the reference's handle, and a copy carries it.
Still absent from OPNET's 23: `fast_normal`, which `op_dist_load` aliases to `normal` rather than
giving a shape of its own. The FILE form of `scripted` -- `scripted (sizes.csv)` -- loads through
`op_dist_load_from_string`, which reads the file with `op_prg_gdf_read` (`process`, `kp.hpp`);
`op_dist_load` itself refuses the name, as the reference never routes it there, instead of
letting the `constant` fallback read a file name as a number.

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
which `op_dist_load` converts -- and scripted(v0,v1,..) -> the table, cyclically. A name's
internal blanks fold to `_`, so OPNET's `power function (shape, scale)` parses to
`power_function`, which is also what `to_string` prints. `Distribution::create` validates and exposes `sample`, analytic `mean()` and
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
