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
