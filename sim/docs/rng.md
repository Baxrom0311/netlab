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

### A stream is keyed by a name, not by an object id (adopted 2026-12-31)

Adopted by the coordinator on 2026-12-31 and in the code since. It was written first as a
proposal; the measurements it rested on are kept below.

**What it replaced.** Where a module creates a process, the stream was
`Rng(seed, (node object id << 32) | module object id, n)`, `n` being the count of processes
that module has created. An object id is the object's position in ONE list of everything the
network holds (`Network::new_object` in `sim/modules/process/src/network.cpp`: nodes, modules,
packet streams, statistic wires, links, buses and taps all take the next index).

**The finding that decided it: any object created earlier shifted every later stream.** Not
only reordering the modules of a node. One more node, stream, statistic wire or link created
before a module gave that module, and every module after it, another object id and so another
stream. Measured 2026-12-31 on main `4f55ce41` (GCC 15.2, unoptimised with ASan and UBSan, a
throwaway case in `netlab_process_tests`, not committed): three modules, seed 1, each taking
one draw. The streams are named here by the letter of the first row.

| network built as | `n.a` | `n.b` | `m.a` |
|---|---|---|---|
| `n.a`, `n.b`, `m.a` | id 2, stream A | id 3, stream B | id 5, stream C |
| `n.b`, `n.a`, `m.a` (two modules of one node swapped) | id 3, stream B | id 2, stream A | id 5, stream C |
| `m.a`, `n.a`, `n.b` (the nodes in the other order) | id 4, a fourth stream | id 5, a fifth | id 2, stream A |
| one unrelated node `zz` created first, then as the first row | id 3, a sixth | id 4, a seventh | id 6, an eighth |

In the second row the two modules exchanged streams. In the third, two processes draw from
streams nobody had and the third from the one `n.a` had. In the fourth all three draw from
streams nobody had, and nothing about the three modules changed at all. The same build of the same network twice gives the first row twice.
`sim/modules/process/tests/test_stream_keys.cpp` holds the fourth row as a test: it failed
before the switch (7 of its 28 assertions, at `5a6e227b`) and passes since.

This is order-independence and nothing else. The determinism contract (`CONTRACT.md`: the same
seed gives bit-identical results whatever the thread count, the partitioning and the platform)
was met by the object id too, and is met by the name. What is added is that two descriptions
of the same network, differing in the order they create things or in what else they create,
draw the same.

**Neither key is the reference's.** The reference has one generator for the whole simulation
(the section above, finding N6), so there draw order is event order and no per-process key
exists to copy. Keying by name moves nothing toward it or away from it.

**The key.** `rng::name_key` (`sim/modules/rng/include/netlab/rng/name_key.hpp`): the name's
bytes in 8-byte little-endian words through the splitmix64 finalizer, then its length. Our own
code, fixed and platform-independent; never `std::hash`. `rng::sub_key(key, salt)` derives a
second key from a first, for a second stream of the same owner. Six streams were keyed by a
creation index and all six are keyed by a name now:

| stream | where | name |
|---|---|---|
| a process's | `sim/modules/process/src/module.cpp` | `node.module`; the substream is still the count of processes the module has created |
| a node's own generator | `sim/modules/netmodel/src/network.cpp` | the node's name, sub-key "NODE_GEN" |
| a receiver channel's | the same file | `node.module`, sub-key "RX_CHAN_", substream the channel |
| propagation: shadowing, fading, Jakes, the line-of-sight condition | `sim/modules/wireless/src/propagation.cpp` through `RunContext::node_key` and `channel_key` | the two nodes' names, or the two channels' `node.module` with a sub-key per channel |
| a wireless receiver's error draws | `WirelessShared::rx_rng` in `sim/modules/wireless/src/medium.cpp` | `node.module`, sub-key "RX_ERR__", substream the channel |
| PIM's register-suppression interval | `sim/modules/multicast/src/pim.cpp` | the PIM module's `node.module`, sub-key "PIM_REGS" |

Mobility already keyed its streams by a hash of the node's name (`key_of` in
`sim/modules/netmodel/src/mobility.cpp`, FNV-1a) and is unchanged. The receiver's sub-key also
ends the collision `wireless.md` listed between `rx_rng` and a root process's coordinate in a
network of 257 nodes or more.

Two things about propagation that are not obvious. A pair of nodes is ordered "lower key
first" where it was "lower node id first"; only the magnitude of the displacement is used
there (base station and terminal are told apart by altitude, the breakpoint distance is a
product, Jakes is on the unordered pair, Nakagami is keyed transmitter to receiver by design),
so the sign of the vector decides nothing. And the 3GPP custom-condition callback is a user's
hook that has to know which nodes it is judging: it is still called with the caller's node
ids, lower id first, never with keys (`RunContext::node_of_key`;
`sim/modules/wireless/tests/test_propagation.cpp` checks it).

**A collision is refused, by name.** Two distinct names hashing to one 64-bit key would share a
stream silently. `rng::NameKeys` holds every key a network has handed out, and `add_node` and
`add_module` fail with both names when a second name arrives at a key already held
(`sim/modules/process/tests/test_stream_keys.cpp` forces one through the test seam
`NetworkConfig::stream_key_hash`). `netmodel` holds its own registry and refuses the same way;
that refusal is covered at the registry (`sim/modules/rng/tests/test_name_key.cpp`), not by a
forced collision through `netmodel` itself. The names are already unique where they have to
be: `add_node` refuses a second node of a name, and `add_module` a second module of a name in
a node whatever its kind.

**What it costs.**

* **Time: nothing that shows.** A stream is built once per process. Measured 2026-12-31, GCC
  15.2 at `-O2`, one thread, machine load 12, two runs: building a stream and taking one draw
  costs 8.6-9.7 ns from an object id, 37.0-37.9 ns from the splitmix chain over a 47-byte name
  and 39.0-52.1 ns from FNV-1a over it. Thirty nanoseconds a process, once.
* **Collisions: none found.** 4 000 000 distinct three-part names gave 0 collisions; the
  expected number for n names is about n squared over 2 to the 65th, 4e-7 for those.
* **A rename is a re-seed.** Before, a rename changed nothing and a reorder changed
  everything; now it is the other way round.
* **Every stochastic result was drawn again, once.** Below.

**The streams are independent.** Measured 2026-12-31, GCC 15.2 Release at `962e0e2b`, on the
65 names of the `wlan-pcf-vs-dcf` case (every node and every `node.module`), the first 1000
draws of each, seeds 1415 and 9265. Pairwise correlation over the 2080 pairs: root mean square
0.0310 to 0.0325 where independent streams give 1/sqrt(1000) = 0.0316; largest 0.105 to
0.129; the same for substream 1 and for the receiver sub-key; all 195 streams together, 18 915
pairs, 0.0319 and 0.0317 with a largest of 0.134. The object-id key measured the same way:
0.0317 and 0.0319, largest 0.123. Shifted by one to four draws: largest 0.127. The keys of
two names differ in 31.89 bits of 64 on average (20 to 45); the 242 pairs of names one
character apart (`PCF_wkstn 7.source` and `PCF_wkstn 8.source`, and so on) differ in 26 to 44
bits and their first draws are unrelated.

**What the re-draw moved, and how it was told from a change of behaviour.** The method is the
part worth keeping: a salt mixed into the key (an environment variable in a measurement
patch, never committed) gives as many re-draws of the whole tree as wanted, under the new key
and, mixed into every keyed stream of `cae27278`, under the old one. A figure that moved with
the switch is a re-draw if the old key under salts moves the same way.

* **The 141 statistics of the validation suite** (GCC 15.2 Release, main `e2ace695` against
  `24784f33`, the merge of this change with it, so that nothing but the key differs): 26 moved,
  13 toward the reference and 13 away; aloha 12 of 12, mm1 6 of 6, rip 5 of 72, ospf 3 of 8, the
  other six cases none. (Cumulative, `cae27278` against `962e0e2b`, before main's #392 to #407
  were merged: the same counts.) Every case passes on both sides. `stb-initial` went from 17 of 21 passing to 21,
  `stb-new-root` from 19 to 21, `dist-outcome-visualizer` from 7 of 8 to 8.
* **`wlan-pcf-vs-dcf`** went from 21 passing to 20 with one inconclusive, and that is where
  the control was needed: under 16 salts of each key no statistic of the 21 differs between
  the two keys by two standard errors (largest 1.77), and the old key itself reads 19 or 20 in
  4 of its 16. Main's 21 was one favourable draw. The gate now states the measured spread
  (`sim/validation/cases/wlan-pcf-vs-dcf.md`, section 6), and what the 32 runs showed besides
  -- ours reading low under both keys -- was finding K212, closed 2027-01-01: the reference's
  capture had drawn large packets (`sim/validation/cases/wlan-pcf-vs-dcf.md`, section 5.2).
* **Tests.** Seventeen cases in ten test binaries failed on the first run with the new key.
  Each was run under 20 salts before anything was touched. None was a change of behaviour and
  none was simply given a new number where a statement could be made instead:

  | test | what it said | what it says now |
  |---|---|---|
  | `process/tests/test_processes.cpp`, per-process streams | expected streams computed from the object id | computed from `rng::name_key("node.module")` through the same public function |
  | `apps/tests/test_dist.cpp`, two N4 cases | the first positive draw of one seed is the second | the rule for whichever draw is first positive, over seeds 1 to 16 |
  | `apps/tests/test_std_apps.cpp` (rlogin), `test_media.cpp` (video) | pinned draws | the draw order itself, against runs with constant distributions; no pin |
  | `ethernet/tests/test_csmacd.cpp`, collision | one pinned backoff outcome | the four outcomes of the first backoff, each with its exact start times, 32 seeds; at least two collisions when both draw the same slot |
  | `model/tests/test_eth_coax_mac.cpp`, K72 | the outcome of one draw | both outcomes, read from the run, seeds 1 to 16 |
  | `multicast/tests/test_pim.cpp`, register-stop | a flag read after a drawn timer could have cleared it | the flag read before the earliest the timer can fire |
  | `tcp/tests/test_bbr.cpp`, dumbbell | bound above the rate as a real number | bound at the rate as Linux's fixed point holds it |
  | `wireless/tests/test_medium.cpp`, 1 Mbit/s | no rejection in one run | 8 seeds: every MSDU delivered, rejections under 5 % of receptions begun |
  | `ethernet/tests/test_hub.cpp`, efficiency | within the formula's bound, one run | the same as `CHECK_NOFAIL`, and the measured band over 8 seeds: finding K213 |
  | `wireless/tests/test_hidden_terminal.cpp`, light load | success above 0.9, one run | the same as `CHECK_NOFAIL`, and the measured band over 8 seeds: finding K214; the heavy-load ratio as a mean over the 8 seeds |
  | `wireless/tests/test_wireless_findings.cpp` W7, `test_wlan_dcf_findings.cpp` W40 and W32 | pinned counts | re-pinned, each with its range over 20 salts in the comment |
  | `model/tests/test_atm_devices.cpp`, the UNI call | pinned packets of a run cut at a drawn boundary | run to 1 s and re-pinned |
  | `ospf/tests/test_lsadb.cpp`, acceptance 38 | one TransmitDelay per hop, unconditionally, every router starting at once | two cases, flooding and database exchange, in absolute ages; a Hello interval of 1 s takes the draw out (the comment says which two guards decide R1's own copy) |
  | `tcp/tests/test_bbr_oracle.cpp`, fairness | index of six starts at one seed: mean 0.90, each 0.75 | the same two thresholds over 8 seeds times six starts: mean at least 0.90, fewer than 10 % of starts under 0.75. It is its own test, `netlab_tcp_bbr_fairness_sweep`, label `long`; `netlab_tcp_cc_oracle` keeps six starts at one seed |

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
