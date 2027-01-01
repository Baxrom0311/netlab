# Case notes: `dist-outcome-visualizer`

The case is `dist_outcome_visualizer()` in `sim/modules/validate/src/case_dist_outcome_visualizer.cpp`,
and its model is built by `run_dist_outcome_visualizer()` in the same file. Nothing here is read by
any program.

## 1. What the case is

The reference ships an example project `Distributions` with one scenario,
`dist_outcome_visualizer`: two nodes of the node model `Dist Outcome Visualizer`, whose one
processor runs the process model `dist_source`. At the begin-simulation interrupt that process
loads every row of its `Distribution Specification`, draws `Number of Samples/Distribution`
outcomes of each, and writes every outcome at time 0 to the local statistic
`Distribution.Distribution Outcomes`, one dimension index per row, annotated with the row's
distribution string. Nothing else happens in the run.

On our side the process is the same source: `sim/modules/refport/ref/src/dist_source.pr.c`, the
reference's own file, compiled against our kernel by the refport module. So the caller is identical
and the case compares what lies under it - the parsing of the distribution string, `op_dist_load`,
`op_dist_outcome`, and the redraw loop of `oms_dist_nonnegative_outcome`. The two random-number
generators are different, so no outcome is expected to be equal; the comparison is of means.

It is the first case that takes a scenario the reference ships and runs it unchanged, rather than a
scenario we wrote for both sides.

## 2. The operating point, as the reference's attributes hold it

Read from the attribute dump of the installed network model, taken through the reference's model
library on 2026-12-24 (producer: `nlgen net`, the dump kept outside this repository):

| node | row | `Distribution Parameters` | `Restriction on Outcome Values` | samples |
|---|---|---|---|---|
| `gamma_vs_exponential` | 0 | `gamma (1, 1)` | Only Positive Outcomes | Ten Thousand |
| `gamma_vs_exponential` | 1 | `exponential (1)` | Only Positive Outcomes | Ten Thousand |
| `normal_positive_outcomes_vs_all` | 0 | `normal (0.0132162747, 0.00609651861)` | Only Positive Outcomes | Hundred Thousand |
| `normal_positive_outcomes_vs_all` | 1 | `normal (0.0132162747, 0.00609651861)` | None (i.e., Allow Negative Outcomes) | Hundred Thousand |

Duration 1 hour; the scenario's own seed is 128. The case keeps the duration and replaces the seed
by the list of section 3.

## 3. Declared before the capture (2026-12-24)

This section was committed before any run of the reference over the seed list below, so that the
history shows the order (`sim/docs/validation.md` section 8, step 5).

**What had been seen when it was written.** One run of the reference, with the scenario's own seed
128, which is not in the list: it ended in 2 events and wrote 10 000, 10 000, 100 000 and 100 000
outcomes with sample means 0.970498066168, 1.001085491486, 0.06718561874 and 0.013230403753 in the
order of the table above (producer: `op_cvov -vector_header` on that run's output, 2026-12-24). No
band below was sized from those four numbers; each comes from a closed form.

**Seeds.** The first twenty four-digit blocks of the decimals of pi, in order:
1415 9265 3589 7932 3846 2643 3832 7950 2884 1971 6939 9375 1058 2097 4944 5923 0781 6406 2862 0899.
It is the list `rip-convergence` begins with, fixed by something outside the project, and no four
of its members are in arithmetic progression (`ValidationCase::validate()` checks that).

**Statistics.** Eight: for each of the four vectors, its mean and its count over the window
[0 s, 3600 s), which holds every sample.

**Bands.** The rule is the one `sim/validation/cases/mm1-queue.md` declares - four times the
standard error of the difference of the two means - with two things stated differently because this
case allows it:

* the per-run standard deviation is not measured but derived. A per-run number is the mean of n
  independent draws, so its standard deviation is the distribution's own divided by sqrt(n), and the
  standard error of the difference of two twenty-run means is that times sqrt(2 / 20);
* the result is rounded up to one significant figure rather than to a whole per cent, because a
  whole per cent would be three and a half times the rule's own figure for the restricted normal.

| vector | sd of one outcome | n | per-run sd | se of the difference | four of them, relative | band | decidable up to |
|---|---|---|---|---|---|---|---|
| gamma (1, 1) | 1 | 10 000 | 0.01 | 0.003162 | 1.265 % | 2 % | 0.0147 |
| exponential (1) | 1 | 10 000 | 0.01 | 0.003162 | 1.265 % | 2 % | 0.0147 |
| normal, non-negative only | 0.0495005 | 100 000 | 1.565e-4 | 4.95e-5 | 0.294 % | 0.3 % | 1.19e-4 |
| normal, every outcome | 0.0780802 | 100 000 | 2.469e-4 | 7.81e-5 | 2.363 % | 3 % | 2.65e-4 |

"Decidable up to" is the band less t(0.95, 38) = 1.686 standard errors of the difference: the
largest observed difference at which the equivalence test can still conclude. The four counts are
exact on both sides and carry a band of 0.5.

**The closed forms.** gamma (1, 1): scale times shape, 1. exponential (1): 1. The unrestricted
normal: its first argument. The restricted normal: the second argument is the variance, so
sigma = 0.0780802063, and redrawing until the outcome is not negative gives the normal conditioned
on a non-negative outcome, mu + sigma phi(mu/sigma) / Phi(mu/sigma) = 0.0673525953, with 56.72 % of
the draws accepted. `sim/modules/validate/tests/test_cases.cpp` recomputes all of them from the
case parameters.

**What a failure would mean.** A mean outside its band is a difference in the variate layer under an
identical caller: the sampler, the reading of an argument, or the redraw rule. It goes to
`sim/docs/reference-findings.md` under its own name and the gate pins the verdict until it is
settled.

## 4. The reference side, as it was run (2026-12-24)

The installation holds no compiled object of `dist_source`, and nothing may be compiled into it. So
the scenario was copied by program under private names: `dist_source` as `NLVCdist`, the node model
as `NLVCdvis` with its one processor's `process model` renamed, the network model and its probe
list as `NLVC3` with the two nodes' `model` renamed. Nothing else is changed, and that was checked
rather than assumed: a dump of the copy through the reference's model library differs from the
dump of the installed scenario only in those names, the subnet view's origin, and defaults written
out explicitly; node positions and every attribute of section 2 are the same. The process model
copy has the length of the original. The programs and the dumps are outside this repository
(`~/netlab-oracles/opnet/ema/src/nlvc/`, `.../refroot/validation-candidates/`).

Twenty runs, one per seed, `op_runsim -net_name NLVC3 -duration 3600 -seed <seed> -kernel_type
development -probe NLVC3`, each bounded from inside its batch and each ended by itself: 2 events a
run. The four vectors of every run were exported with `op_cvov -vector_data` at 17 digits and
reduced by `netlab-validate parse-export --case dist-outcome-visualizer` into
`sim/validation/reference/dist-outcome-visualizer/opnet.ref` (8 statistics, 20 runs). The
installation's file listing was compared before and after every run and did not change.

## 5. The result

`netlab-validate run dist-outcome-visualizer`, 2026-12-24, GCC 15.2 Debug with ASan and UBSan, on
the merge of this branch with main `bbf9565e`:

| statistic | reference (20 runs) | ours (20 runs) | difference | band | verdict |
|---|---|---|---|---|---|
| gamma (1, 1), mean | 0.985342 | 1.0009 | +1.579 % | 2 % | **inconclusive** |
| gamma (1, 1), count | 10000 | 10000 | 0 | 0.5 | pass |
| exponential (1), mean | 1.00356 | 1.00469 | +0.112 % | 2 % | pass |
| exponential (1), count | 10000 | 10000 | 0 | 0.5 | pass |
| normal, non-negative only, mean | 0.0673383 | 0.0673252 | -0.020 % | 0.3 % | pass |
| normal, non-negative only, count | 100000 | 100000 | 0 | 0.5 | pass |
| normal, every outcome, mean | 0.0132644 | 0.0132329 | -0.238 % | 3 % | pass |
| normal, every outcome, count | 100000 | 100000 | 0 | 0.5 | pass |

`summary: 7 pass, 0 fail, 1 inconclusive`, and that line is what the ctest gate
`netlab_validate_case_dist_outcome_visualizer` demands. `netlab-validate determinism
dist-outcome-visualizer` reports identical numbers over 7 configurations of partitions and threads.

**Under the name key (2026-12-31).** A module's random stream is keyed by its name since that
day (`sim/docs/rng.md`), so the declared seeds are another draw on our side: at `8ec794b9` (GCC
15.2 Release, one run) our mean of `gamma (1, 1)` is 0.998345, 1.32 % above the reference's, and
the case reads `8 pass, 0 fail, 0 inconclusive`. Over 16 re-draws of every stream the mean is
0.91 to 1.93 % above in 16 of 16 and the 2 % band calls it inconclusive in 8 and a pass in 8;
nothing else in the case changes verdict. The gate therefore demands no fail, no error and at
most one inconclusive, and the table above is the old key's draw. N10 stands as it was: the
difference is the sampler's.

**The gamma row is a finding, N10 of `sim/docs/reference-findings.md`.** The difference of the two
means is real - p = 1.2e-5 for "no difference" - and it is on the reference's side of the closed
form: its twenty-run mean is 0.985342, 8.1 standard errors below 1, where ours is 1.0009. Its
200 000 outcomes have a largest value of 6.1894, which an exponential of mean 1 exceeds 410 times
in 200 000, and 222 of them are exactly 0. The reference's gamma sampler has a finite support; ours
draws the distribution. The declared band, 2 %, was decidable up to a difference of 1.47 %
(section 3), and the difference is 1.58 %, so the test says neither "equivalent" nor "outside the
band", which is the honest reading at twenty seeds. The band is not widened and the seed list is
not extended to move the verdict: the finding is the result.

The other three means agree with the reference and with the closed forms. The restricted normal is
the sharpest of them: a 0.3 % band on a quantity that depends on the redraw rule, the reading of
the second argument as a variance, and the normal sampler together.

**The analytic reference for the gamma row is the distribution's mean, 1**, and the reference
simulator does not meet it. `opnet.ref` takes precedence, so the case compares against what the
reference does.

## 6. What this case does not establish

* Nothing about any other argument pair of any of the three distributions, and nothing about the
  other twenty names `dist_source` offers.
* Nothing about the shape of a distribution beyond its mean: the variance, and the reference
  gamma's bounded tail, are in N10 as measurements and are not compared by the harness, which has
  no reduction for them.
* The run-to-run spread: the closed-form per-run standard deviations of section 3 are 0.01, 0.01,
  1.565e-4 and 2.469e-4; measured over the twenty runs they are 0.0081, 0.0100, 1.82e-4 and
  1.94e-4 on the reference's side and 0.0110, 0.0087, 1.20e-4 and 2.66e-4 on ours. Twenty runs
  estimate a standard deviation to about 16 %, so only the reference's gamma, whose outcomes have
  variance 0.925 and not 1, is clearly off its closed form.
