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

### Proposal, not adopted: key a process's stream by its name and not by its object id (2026-12-31)

A design note for the owner to decide. Nothing in the code is changed by it.

**What a process's stream is keyed by today.** `sim/modules/process/src/module.cpp`, where a
module creates a process: `Rng(seed, (node object id << 32) | module object id, n)`, with `n`
the count of processes that module has created so far. An object id is the object's position
in ONE list of everything the network holds (`Network::new_object` in
`sim/modules/process/src/network.cpp`: nodes, modules, packet streams, statistic wires, links,
buses and taps all take the next index).

**The finding: any object created earlier shifts every later key.** Not only reordering the
modules of a node. One more node, stream, statistic wire or link created before a module gives
that module, and every module after it, another object id and so another stream. Measured
2026-12-31 on main `4f55ce41` (GCC 15.2, unoptimised with ASan and UBSan, a throwaway case in
`netlab_process_tests`, not committed): three modules, seed 1, each printing its first draw.

| network built as | `n.a` | `n.b` | `m.a` |
|---|---|---|---|
| `n.a`, `n.b`, `m.a` | id 2, `71d4321aa576d7cd` | id 3, `18e5038d6fa0ff3e` | id 5, `842ad1018f346d27` |
| `n.b`, `n.a`, `m.a` (two modules of one node swapped) | id 3, `18e5038d6fa0ff3e` | id 2, `71d4321aa576d7cd` | id 5, unchanged |
| `m.a`, `n.a`, `n.b` (the nodes in the other order) | id 4, `61beac6406942914` | id 5, `24eb4593376ee68b` | id 2, `71d4321aa576d7cd` |
| one unrelated node `zz` created first, then as the first row | id 3, `357b97158a66b80d` | id 4, `27dd8e595e92f565` | id 6, `f092ea37f8305b8b` |

In the second row the two modules exchanged streams. In the third and fourth, every process
draws from a stream it did not have before; in the fourth nothing about the three modules
changed at all. The same build of the same network twice gives the first row twice.

Why it matters now: finding K192 (`reference-findings.md`) is that a library device creates its
modules in name order where the reference's node model has another order. Putting that right
re-keys every process of every library device, and so re-draws every stochastic result in the
tree, for a change that is about the order of begsim interrupts and nothing else. The same
holds for any later change to what a device document creates and when.

**What the determinism contract requires, and what it does not.** `CONTRACT.md`: the same seed
gives bit-identical results, whatever the thread count, the partitioning and the platform. The
key in use meets that: an object id depends on none of the three. So does every key below. The
contract does not ask that two descriptions of the same network, differing in the order they
create things, give the same results. That is the property this proposal would add; it is a
choice, not a repair of a contract violation.

**The reference offers no key to copy.** It has one generator for the whole simulation (the
section above, finding N6), so there draw order is event order and no per-process key exists.

**The keys that exist, and what each costs.**

| key | unchanged when | changes when | cost |
|---|---|---|---|
| object id (today) | threads, partitions, platform | anything at all is created earlier | none: it is what is there |
| creation index of the module within its node, with the node's name | another node changes | modules of one node are reordered, which is exactly K192's case | does not solve the case that raised the question |
| the reference's own object id, from the node model file | the file is unchanged | the model is built by hand or from a device document, which carries no such id today | exists only for imported models |
| hash of the hierarchical name, `node.module` | creation order of anything; objects added or removed elsewhere | the node or the module is renamed | below |

The name is already unique where it has to be: `add_node` refuses a second node of a name, and
`add_module` refuses a second module of a name in a node whatever its kind. The third
coordinate, the count of processes the module has created, stays: child processes are created
by one module's own execution, which is serial, so that count does not depend on threads.

There is a precedent in the tree. Mobility keys its streams by a hash of the node's NAME
(`key_of` in `sim/modules/netmodel/src/mobility.cpp`, FNV-1a), so a node's trajectory already
survives reordering. Three other keys are creation indices like the process's and have the
same property: a node's own generator and a receiver channel's
(`sim/modules/netmodel/src/network.cpp`, by node index and module index), and propagation
(`sim/modules/wireless/src/propagation.cpp`, by two keys its caller supplies). A decision here
should say whether it covers those too.

Costs of the name key:

* **Time: nothing that shows.** A stream is built once per process. Measured 2026-12-31, GCC
  15.2 at `-O2`, one thread, machine load 12, two runs: building a stream and taking one draw
  costs 8.6-9.7 ns from an object id, 37.0-37.9 ns from a splitmix chain over a 47-byte name
  and 39.0-52.1 ns from FNV-1a over it. Thirty nanoseconds a process, once.
* **Collisions: none found, and the bound is small.** Two names hashing to one 64-bit key
  would share a stream silently. 4 000 000 distinct three-part names gave 0 collisions with
  the splitmix chain; the expected number for n names is about n squared over 2 to the 65th,
  4e-7 for those four million. A network could also check its keys for a duplicate when it
  starts and refuse to run, which makes the failure loud; that check is not written.
* **A rename becomes a re-seed.** Today a rename changes nothing and a reorder changes
  everything; with the name key it is the other way round. Results would be tied to names in
  documents and tests, which are stable, and not to construction order, which K192 shows is not.
* **Every stochastic result is drawn again, once.** The switch itself re-keys every process.
  How many tests pin a value that depends on a draw, and would need their figure measured
  again: **unmeasured** (it takes one full run with the key changed). A static estimate only,
  by grep at `4f55ce41`: of 499 test sources outside the reference's copies, 188 mention a seed
  and 71 of those also mention a distribution or another random source. A file can match
  without pinning a drawn value and pin one without matching. The validation cases compare
  aggregates within tolerances over fixed seed lists, so they would be re-measured, not
  expected to fail; that too is unmeasured.

**Recommendation.** Adopt the name key, and do it BEFORE finding K192 is fixed, so that the
tree's stochastic figures are drawn again once and not twice: once for the key, after which
reordering a device's modules moves no stream. If it is not adopted, K192's fix and every later
change to creation order has to carry the 141-statistic comparison and a re-pinning of whatever
it moves. What the owner has to decide: whether order-independence is wanted at the price of
one re-draw of everything, and whether the three index-keyed streams of `netmodel` and
`wireless` go with it.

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
