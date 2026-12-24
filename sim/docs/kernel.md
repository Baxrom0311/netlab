# kernel: DES kernel design note

Library `netlab_kernel`, namespace `netlab::kernel`. Public headers: `event.hpp`, `function.hpp`, `scheduler.hpp`,
`simulation.hpp`, `trace.hpp`. Depends only on `core` (SimTime).

## What the reference simulator does (behaviour study, own words)

Studied on the real OPNET Modeler 14.5 install: strings of the simulation kernel binary (preference names and
their descriptions, debugger help, error texts), the standard model library sources, and earlier runner `-help`
captures recorded in the (untracked) study notes. Only behaviour was taken; nothing was copied, and the
observations below are written in our own words. Claims that rest only on the study notes rather than on the
install are marked "(study notes)".

* **Event record.** Every event carries a time, an *execution id*, a *schedule id* (serial number in
  insertion order), a type, the destination module and the source object. Execution ids are *not* globally
  serial by default: the current scheme numbers them per module (module + index), and the runner preference
  `fully_serialized_event_execution_ids` switches back to the globally serial numbering used up to
  OPNET 9.0 (there are sibling preferences for ici and packet ids). The debugger addresses events by
  execution id or `#schedule id` (`evprint`, `evstop`, `evaction`) and can print pending events. The
  interrupt-type list the debugger prints has 14 names: access, begsim, endsim, failure, interface,
  multicast, procedure, process, recovery, regular, remote, self, statwire, stream (`interface` belongs to
  external-system modules; `self`, `process` and `remote` additionally carry an interrupt code).
* **Same-time ordering.** The runner preference `event_order_method` takes `strict` (recommended) or
  `partial` (default `strict` per study notes). In strict mode simultaneous events are ordered
  deterministically. Three mechanisms feed that order, in decreasing scope:
  1. a *node* attribute `priority`: of several events at the same simulation time, those of the
     higher-priority node go first (our paraphrase of its attribute description);
  2. a *module* attribute `priority` on processor and esys modules, described as determining the execution
     order of events scheduled for the same simulation time (same idea, one level down);
  3. per-interrupt priorities set from code per interrupt type/code (`op_intrpt_priority_set`,
     `..._set_next`, `..._get`). A grep over the whole standard model library finds **no** use of this API,
     while `op_ev_valid`/`op_ev_cancel`/`op_ev_pending`/`op_ev_cancel_if_pending` appear hundreds of times:
     in practice models rely on the two attributes, not on the call.

  Our key `(time, priority, source, seq)` covers all three: `priority` is the explicit tie-break (the
  process module maps node and module priority onto it), `source`/`seq` are the
  strict deterministic rest.
* **Cancellation.** Any pending event may be cancelled through its handle, no matter which module it is
  addressed to (self, remote, process and procedure-call interrupts alike); the model library does this
  constantly for timers (`cancel`, `cancel_if_pending`, `valid`, `pending`, and `time`/`type`/`code`/
  `src_id`/`dst_id` queries on a handle). Error texts in the kernel show the limits: the *current* event and
  an event *in progress* cannot be cancelled, and an "unlocated" (stale) handle fails. A stale handle is
  therefore a normal, non-fatal condition. We mirror this: cancel returns `false` for stale, running or
  foreign handles, and cross-partition events are cancellable too (section "Cross-partition cancellation").
* **End of run.** Two exits: the duration expires, or the event list becomes empty ("endsim mode": the
  kernel then delivers end-of-simulation interrupts and procedure calls scheduled "at endsim" so processes
  write final statistics; a run with no begin-simulation events is refused). `run_until(t)` and
  `run_to_completion()` are the two exits; the end-sim interrupt layer belongs to the process module.
* **Execution trace.** `-etrace_dump <file>` records an execution trace; `-etrace_diff <file>` replays
  another run against it and stops at the first divergence; `etrace_start_time`/`etrace_end_time` restrict
  it. It refuses to run unless `fully_serialized_event_execution_ids` is set, i.e. tracing needs the
  pre-9.0 globally serial numbering, and the kernel says so in an error message. The
  multithreaded runners leave that preference off (study notes), so OPNET's parallel runs are not
  trace-comparable with sequential ones. Our trace facility is the same idea (record, diff, first
  divergence, time window) with the stronger guarantee that the trace is identical for any thread count.
* **Parallel kernel.** The multithreaded kernels (`mt`) run events whose times fall into one
  `parallel_sim.event_execution_time_window` concurrently - the preference is described as the width of the
  simulation-time window within which events may be run concurrently; its default is 0, i.e. only
  simultaneous events (study notes: the binary carries the description but not the default) - serialise
  per node or per module, and need models to be declared parallel-safe. Our design is a conservative
  partitioned scheme with lookahead instead: no time window to tune, bit-identical results.

## Ordering
**Since 2026-12-23 events run by time, then priority, then in the order they were scheduled** -- the
reference's order, `EventOrder::Lineage`; the next section has the measurement, how the order is kept
identical for every partitioning and thread count, and what it costs. Every event still carries the key
`(time, priority, source, seq)`: `source` is the module that scheduled the event (`kExternalSource` for
`Simulation::post`), and `seq` comes from a per-source counter that only the source's partition touches, so
`(source, seq)` is unique. Until 2026-12-23 that key WAS the order (`EventOrder::Source`): total and
independent of insertion order, with a zero-delay event scheduled from a handler able to run before
already-queued events of the same instant if its key was smaller. It is still what the trace is sorted by and
the last tie-break of the comparison.

### The reference's order of one instant, measured (2026-12-22, finding K72)

The study above read three priority mechanisms out of the documentation. They were then measured
in the reference (`~/netlab-oracles/opnet/ema/src/NLTRmk.em.c` mode 5, eleven shapes; the table of
what was scheduled and what ran is in `~/netlab-oracles/opnet/ema/README.md`, the raw output in
`~/netlab-oracles/opnet/ema/refroot/tr-k43-k72/o-mode5.txt`). The rule the measurements support:

> one queue, ordered by **(time, node priority, module priority, interrupt priority, order of
> insertion)** -- the priorities are the *destination's*, higher first, and "order of insertion"
> is the order in which the scheduling calls were made over the whole simulation.

Self, remote, stream (`op_pk_send`, `op_pk_send_delayed` with 0) and procedure
(`op_intrpt_schedule_call`) interrupts are all entries in that one queue. An event scheduled for
the current instant goes behind everything already pending for it at the same priorities, and in
front of everything at a lower priority. A link's delivery takes its place when the packet is
*sent*; the receiving module's stream interrupt is inserted when that delivery runs.

**This kernel's key was `(time, priority, source, seq)` and it differed in three ways.**
1. *Insertion order is replaced by `(source, seq)`.* The smallest measured example (shape E5):
   F and A each have an event pending for t = 5, F's scheduled first. Each, when it runs,
   schedules a self interrupt for now. The reference runs F, A, F', A'. This kernel runs A, A',
   F, F' if A's id is the lower -- A' is F's *sibling in time* and jumps it.
2. *`priority` was one number*, the destination module's. **Closed 2026-12-22 for every
   order:** `ProcessorModule::kernel_priority` packs the destination's node priority, module
   priority and interrupt priority in that order, and `op_intrpt_priority_set` exists for self
   interrupts. No source under `~/opnet_std/std` calls the latter
   (`grep -rl op_intrpt_priority_set`: 0 files); 4 of the 402 node models decompiled under
   `~/netlab-oracles/opnet/ema/nodes/` carry a non-zero `priority` on some object
   (`tdma_station_adv`, `wlan_station_adv` and two utility nodes).
3. *A link's delivery is keyed by the sender*, so where it falls among the receiver's other
   events of the arrival instant is the sender's id against theirs, not the time of the send.

**What the rule means for a partitioned run.** "Order of insertion" is a property of the whole
simulation's execution order. It is nevertheless a function of each event's causal history and
of nothing else, so it does not depend on the partitioning *in principle*: event `e` was inserted
before `f` exactly when `e`'s scheduling event ran before `f`'s, or they are the same event and
`e`'s call came first. Unfolded, the reference's key is

    K(e) = (time, priorities, K(parent(e)), index of the call within the parent)

with begsim interrupts as the roots (measured root order: node priority, module priority,
processors before queues, object id). In one partition `K` collapses to a single counter. In
several it does not: **`K` has no fixed size.** Comparing two events of one instant in different
partitions means comparing their parents, and if those ran at the same instant too, *their*
parents, as far back as the ties go -- which for two modules running timers of the same period
from the same start is to the first event of the run.

So the two can both hold, but not behind a key of fixed width. Three rules are built, behind
`Config::order` (`sim/modules/kernel/include/netlab/kernel/event.hpp`, `EventOrder`). **The
default is `Lineage`, the reference's order, since 2026-12-23** (branch
`sim/k72-lineage-default`; "The default changed" below says what moved). Until then it was
`Source`, and an environment variable, `NETLAB_EVENT_ORDER`, selected another for a whole
process: the measuring switch one build ran every suite under each rule with. The variable is
gone. `Source` and `Bounded` remain values of `Config::order` for this module's own tests and
benchmark (`netlab_kernel_bench -o`); nothing above the kernel sets them.

| `EventOrder` | key after (time, priority) | the reference's order | same at every partitioning |
|---|---|---|---|
| `Source` | (source, seq) | no: 3 of the 15 measured shapes | yes |
| `Bounded` | (time scheduled at, round within the instant, source, seq) | no: 13 of 15 -- it gets events scheduled at different instants, and the rounds of one instant, right, and orders one round by source (shapes E5 and E9) | yes |
| `Lineage` | (rank of the scheduling event, index of the call) | 15 of 15 | yes |

(`sim/modules/process/tests/test_instant_order.cpp` runs the measured script; the counts are
what `sim/tools/opnet/k72_pin_order.py` prints for the `[k72-print]` output under each value of
the variable, GCC 15.2.0 Debug, commit `e8be34f9`.)

**`Lineage` with one queue is a counter.** The executing event takes the next rank the first
time it schedules something; its children carry (that rank, 0), (that rank, 1), ...

**`Lineage` with several partitions: ranks are given at the barrier, below a frontier.** A rank
is the event's place in the order one queue would have run everything in, and that is not known
while another partition may still run an earlier event. So:

* An entry does not carry its scheduling event's rank but a reference to a *record* of it
  (`Scheduler::Rec`), which holds the order of execution inside its own partition until it is
  ranked. Two entries of one time and priority compare by: ranked before unranked (an unranked
  scheduling event ran later than every ranked one -- see the frontier below), rank against
  rank, local sequence against local sequence, then the call index. One indirection, and only
  on a tie of time and priority.
* At each barrier **every executed event whose time is below the earliest event still pending
  anywhere** is ranked (`Simulation::Impl::rank_before`): a k-way merge of the partitions' logs
  of executed events, each already in its partition's order, by (time, priority, rank of the
  scheduling event, call index). A head's scheduling event always has its rank by then: it ran
  at an earlier instant, or earlier in the same partition. Since 2026-12-23 the merge is cut
  into independent pieces that run in parallel and produce the same numbers ("Making it
  affordable" below).
* An event handed to another partition whose scheduling event has no rank yet cannot be compared
  with what is in the destination's queue. It **waits outside the queue**
  (`Partition::held`), and the destination's window bound is capped at the earliest such event.
  The partition with the earliest event of all is never stopped by this -- an event held for it
  was scheduled at least a lookahead before its time -- so there is always progress.
* An event posted from outside (`Simulation::post`) has no scheduling event and nothing in the
  reference corresponds to it. It keeps the place it had under `Source`: behind every scheduled
  event of its time and priority, among its own kind in the order posted.

*The ranking cannot be "everything executed in the window".* That was the first design proposed
for it, and it rests on "an event born in an earlier window sorts before every event born in
this one", which is false as soon as one partition has run ahead of another: a child of an event
another partition executed at t = 10 in an earlier window, against a child of a local event at
t = 5 in this one, both for the same later instant -- one queue runs the second first. Measured:
with `rank_before` given no frontier, 33 assertions of `sim/modules/kernel/tests/test_order.cpp`
fail (results differ between partitionings).

**What it costs, and where.** Per event: 12 more bytes in a heap entry and, with several
partitions, a record for each event that schedules something, freed when ranked and
unreferenced. Per barrier: a sequential pass over the events ranked and over the events handed
across. And one structural cost: **a partition that receives cannot run past the frontier plus
its lookahead**, where under `Source` it could run as far as its sender had got. On the ring
benchmark, where every partition sends and receives, that is nothing; on a feed-forward model it
is the difference between 2 windows and 401 (`sim/modules/kernel/tests/test_lookahead.cpp`, the
feed-forward case, which pins the 401).

*Before the ranking ran in parallel (round 1, kept as the starting point).* Measured with
`sim/tools/opnet/k72_order_bench.sh build-k72-rel/modules/kernel/netlab_kernel_bench 5`
(`netlab_kernel_bench`, Release, `-DNETLAB_SANITIZE=OFF`, GCC 15.2.0, commit `e8be34f9`, five
rounds with the three orders interleaved). **The machine was not quiet and only part of this is
usable**: the load average was 3.7 at the start of round 1, 12 at round 2 and 36 to 43 for
rounds 3 to 5 (other agents' suites), CPU package 61 to 70 C. Events per second, round 1 and the
median of the five, ratio to `Source` in brackets:

| scenario | partitions | order | 1 thread, round 1 | 8 threads, round 1 | 1 thread, median | 8 threads, median |
|---|---|---|---|---|---|---|
| raw (empty handlers) | 1 | source | 5.36 M | 5.21 M | 2.93 M | 4.81 M |
| | 1 | bounded | 4.58 M (0.85) | 4.21 M (0.81) | 4.58 M (1.56) | 3.51 M (0.73) |
| | 1 | lineage | 4.65 M (0.87) | 4.78 M (0.92) | 3.63 M (1.24) | 3.66 M (0.76) |
| raw | 64 | source | 7.03 M | 36.96 M | 4.49 M | 29.85 M |
| | 64 | bounded | 6.33 M (0.90) | 33.59 M (0.91) | 4.31 M (0.96) | 26.89 M (0.90) |
| | 64 | lineage | 4.56 M (0.65) | 14.71 M (0.40) | 3.95 M (0.88) | 7.71 M (0.26) |
| work (200 hash steps an event) | 1 | source | 3.06 M | 2.77 M | 1.41 M | 2.00 M |
| | 1 | bounded | 2.48 M (0.81) | 2.30 M (0.83) | 1.61 M (1.14) | 1.72 M (0.86) |
| | 1 | lineage | 2.42 M (0.79) | 2.13 M (0.77) | 1.12 M (0.80) | 2.01 M (1.00) |
| work | 64 | source | 2.98 M | 14.33 M | 2.87 M | 14.50 M |
| | 64 | bounded | 2.94 M (0.99) | 14.97 M (1.04) | 2.94 M (1.02) | 14.73 M (1.02) |
| | 64 | lineage | 2.50 M (0.84) | 7.42 M (0.52) | 2.50 M (0.87) | 7.42 M (0.51) |

A one-partition run is one thread whatever the thread count, so its "8 threads" column is a
second sample of the same thing, and a median in which `Bounded` is 1.56 times `Source` says the
load moved more than the orders differ: **the one-partition medians measure the machine.** What
does stand, because it is the same in round 1 and in the medians and far outside the scatter:
with 64 partitions `Lineage` runs at 0.26 to 0.51 of `Source` on eight threads. The ranking pass
is sequential and touches every event that schedules another, so it is the part of the run that
does not get faster with threads. `Bounded` costs about a tenth on empty handlers and nothing
measurable on busy ones. All 60 runs printed one hash per order at every thread count.

**What was run under each rule.** `sim/modules/kernel/tests/test_order.cpp`: every rule gives one
result (per-module hashes and the trace hash) for 1, 2, 3, 5 and 12 partitions at 1, 2, 4 and 8
threads, with equal and unequal lookaheads and with posts from outside colliding with scheduled
events; `Lineage` again with windows cut to 1, 7 and 64 events, and with remote cancellation.
Four mutations of the ranking each fail it (no frontier; no cap at a held event; no waiting;
an outside post sorted ahead of unranked entries). ThreadSanitizer (GCC 15.2.0, Debug, one run):
no report on those cases, nor on the whole of `netlab_kernel_tests` under `Lineage` (then
selected by the environment switch).

**Making it affordable (issue #295, 2026-12-23, branch `sim/k72-lineage-default`).** First the
count the issue asks for: how often the rank is really needed. `Simulation::lineage_stats()`
counts, per run, the events ranked, the (time, priority) classes they fall in, and how many of
those classes hold events of more than one partition -- the only ones in which a rank decides
anything; `NETLAB_LINEAGE_STATS=1` prints it when a simulation ends, and
`netlab_kernel_bench` prints it for 1 and 8 threads. GCC 15.2.0 RelWithDebInfo, commit
`ece2b244`, one seed each, `netlab-validate run <case>` for the scenarios:

| run | partitions | events | ranked | in a class shared by partitions | classes shared | handed across |
|---|---|---|---|---|---|---|
| ring benchmark, `work` | 64 | 11.09 M | 10.09 M | 10.09 M | 5989 of 5989 | 2.68 M |
| `eth-coax-collisions` | 2 | 3.37 M | 2.17 M | 347 | 22 of 683,219 | 0 |
| `ospf-convergence` | 2 | 2374 | 2229 | 202 | 17 of 886 | 263 |
| `tcp-transfer` | 2 | -- | 1259 | 4 | -- | -- |

(`rip-convergence` runs in one partition and has no records at all; the two cells of
`tcp-transfer` marked -- were not written down.) So the two kinds of run are opposites. A real
scenario almost never has a tie across partitions, and its whole barrier cost is small already:
86 ms of a 3.37 M-event run for the loaded coax case, where `Lineage` was not slower than
`Source` in three interleaved pairs. The ring benchmark is built so that every instant is
shared by all 64 partitions, and there the sequential merge was the cost: 0.70 to 1.09 s of
barrier per run.

*What "rank lazily" can and cannot mean.* A rank can be skipped only for an event none of whose
children will ever be compared with a child of an event in another partition, and that is not
known when the event runs: the children are compared later, at their own instant, against
whatever else has arrived by then. What is known at the barrier is the event's own (time,
priority) class, so laziness is exact at the granularity of a class and no finer; anything
finer is the unbounded lineage the section above starts from. And the class is where the work
already was: the merge within a class nobody shares is a copy.

*What was done instead: the merge is cut into pieces that do not depend on each other, and the
pieces run in parallel* (`Simulation::Impl::rank_before`, `Scheduler::log_scan`). Each
partition scans its own log into segments, one per (time, priority) run, in parallel. The
segments are grouped into tasks -- one per instant, or one per (time, priority) when every
partition's log is monotone in priority within that instant -- and each task's first rank is a
prefix sum over the tasks before it, so the ranks are **the same numbers** the single merge
gave. A task all of whose scheduling events were ranked before this barrier is free and runs on
the worker pool; a task that needs a rank given earlier in the same barrier (a zero-delay
chain) runs after them, in order. Two mutations of that rule -- cutting by priority without the
monotone check, and running a dependent task among the free ones -- each abort on the kernel's
"scheduling event without its rank" guard. The heap is the kernel's own now (`sift_up`,
`sift_down`), so that a comparison may replace an entry's reference to a ranked record with the
rank itself; `std::push_heap` forbids a comparison that writes. On the ring benchmark the
barrier fell from 0.70-1.09 s to 0.19-0.20 s at eight threads, with the same hashes.

Measured after it with `sim/tools/opnet/k72_order_bench.sh
build-k72-rel/modules/kernel/netlab_kernel_bench 3` (Release, `-DNETLAB_SANITIZE=OFF`, GCC
15.2.0, the kernel of merge `21e5d1ea`; three rounds, orders interleaved). **The machine was
not quiet**: load average 30.8, 38.2 and 28.0 at the start of the three rounds (other agents'
suites), CPU package 64 to 66 C. Events per second on eight threads, each round, and the ratio
to `Source` of the same round:

| scenario | partitions | round | source | lineage | ratio |
|---|---|---|---|---|---|
| work | 64 | 1 | 16.36 M | 13.70 M | 0.84 |
| | | 2 | 12.81 M | 11.80 M | 0.92 |
| | | 3 | 13.70 M | 9.65 M | 0.70 |
| raw (empty handlers) | 64 | 1 | 29.07 M | 17.11 M | 0.59 |
| | | 2 | 39.01 M | 24.07 M | 0.62 |
| | | 3 | 27.65 M | 14.90 M | 0.54 |

With one partition the script's medians put `Lineage` at 0.72 to 1.47 of `Source`, which is the
load and not the order. All 36 runs printed one hash per order at both thread counts. Against
round 1's 0.51 (work) and 0.26 to 0.40 (raw): **`work` at 64 x 8 is at 0.84 and 0.92 of
`Source` in two rounds and 0.70 in the third, so "within about 15 %" is met at the median and
not in every round under this load; it has not been measured on a quiet machine.** `raw` is at
about 0.6 and that is near what this design can give: with empty handlers every event
schedules another, every one of them is ranked, and a rank costs a log entry, a record and a
pass at the barrier, against an event that does nothing else.

*Not done, by name, from issue #295:* FIFO for events at "now" (a circular buffer beside the
heap); a 4-ary heap, a two-tier queue or a binned map in place of the binary heap; a randomized
differential test against a one-partition `Lineage` run (the determinism cases compare every
partitioning with one partition on the ring workload, which is that comparison on one family
of workloads only); a "permute ties" mode. And the structural cost above stands: a receiving
partition advances one lookahead a window behind a feed-forward sender, 401 windows where
`Source` took 2. Removing it would mean ranking a class as soon as that class is complete
rather than when everything before it is, and so a rank that is not one counter; that is a
reading of the design, not something built or measured.

**The default changed (2026-12-23).** `kDefaultEventOrder` is `Lineage` and the environment
switch is deleted. No validation statistic moved (`sim/tools/opnet/validation_moves.py` over
the ten suite cases and the loaded coax case, each order on the tree at `990c357f`, GCC 15.2.0
RelWithDebInfo: 0 of 141 and 0 of 10). What moved, pin by pin, and the two refusals that went,
are in finding K72 (`sim/docs/reference-findings.md`). This module's own cases that pinned
`(source, seq)` now set `EventOrder::Source` explicitly and have a twin in insertion order
(`sim/modules/kernel/tests/test_scheduler.cpp`); "cross-partition delivery ... ordering by
insertion" in `sim/modules/kernel/tests/test_simulation.cpp` is the smallest picture of the
rule across partitions: two senders in two partitions, posted in the order s1, s0, and their
messages for one instant arrive in that order, where `Source` gave s0 first.

Two things did move outside this module's validation against the reference, and both are
recorded where they belong. The reference's coax MAC on this product's bus stopped losing frames
(finding K83, closed). And two figures compared with ns-3 moved, one of them away from it: the
share between two BBR flows, which `sim/docs/tcp.md` shows to be one draw from a wide spread
(finding BBR-4 there).

The change also costs wall time outside the benchmark. UNREPRODUCIBLE (2026-12-23, `990c357f`): the loaded coax case
(`netlab-validate run eth-coax-collisions`) took 836 s under `Source` and 1387 s under `Lineage`,
1.66 times, GCC 15.2.0 RelWithDebInfo, one run of each side by side on a machine at load 30 to
60 -- taken from the timestamps of the two runs' output files, with the environment switch that
no longer exists.

**Profiled, and most of it taken back (2026-12-23).** That case runs two partitions on two
threads, stations alternating between them, and its windows are short: 13.9 million barriers for
70 million events (gprof call counts). `perf record -F 199 -g` of
`netlab-validate run eth-coax-collisions` at `1a69013e` (GCC 15.2.0 RelWithDebInfo built with
`-pg`, so 18 % of the samples are the profiler's own `mcount`): 56.6 % of the samples in the
operating system's kernel, 28.1 % in libc -- `mcount`, then `pthread_cond_wait`,
`pthread_mutex_lock`/`unlock`, `pthread_cond_broadcast`/`signal` -- and 12.7 % in the simulator.
The time was going into handing jobs to the worker pool: under `Lineage` a barrier made four
hand-overs (three in `rank_before`, one in `settle_handed`) besides the window's own, where
`Source` made one, each for a few events. A pass over fewer than 1024 events
(`kInlineBarrierEvents`, `sim/modules/kernel/src/simulation.cpp`) now runs on the calling thread.
It decides only who does the work: the same build before and after, the case run side by side at
load 39 to 51, took 531 s and 314 s, the two `--json` reports are byte-identical, and
`sim/tools/opnet/validation_moves.py` says 0 of 10 moved. The threshold was chosen, not tuned;
the window's own hand-over, which `Source` pays too, is untouched.

**What is left open by name.** Not measured in the reference and so not modelled: whether node,
module and interrupt priority combine lexicographically (every probe had at most one of them
non-zero per pair); `op_intrpt_priority_set_next`; "super priority" (accepted by
`ProcessorModule::kernel_priority` and ordered above everything, on the documentation's word
alone); the `partial` ordering mode. The trace file (`trace.hpp`) is still written sorted by
`(time, priority, source, seq)`: it is the set of events, canonically ordered, and under
`Bounded` and `Lineage` that is no longer the order they ran in -- the per-module hash chain is
what carries the order.

## Queue
`Scheduler` = array binary min-heap (`std::push_heap`) over `Entry{key, slot, gen}` plus a slot table that
holds the callable. Chosen over a pairing heap for contiguous memory and no per-event allocation; since keys are
unique the pop order is the key order, not an artefact of heap shape. Cancellation is lazy: the handle
`{slot, gen, owner}` is checked, the callable is dropped immediately, and the heap entry is discarded when it
surfaces (or at a compaction when cancelled entries dominate); generations make stale handles harmless after
slot reuse. Handles go stale as soon as the event starts running. `current_key()` exposes the key of the
running event (used by the trace).

## Callbacks: `Function<R(Args...)>`
`Callable = Function<void()>` and `Handler = Function<void(Context&, const Message&)>` are a small move-only
type-erased function (`function.hpp`): targets up to 64 bytes with nothrow moves live inline, larger ones are
boxed; copy is deleted, so move-only captures (`unique_ptr`, moved `Message`s) work. Lambdas and
`std::function` convert implicitly, so existing code compiles unchanged; the only incompatible pattern is
copying a `Handler` *variable* (move it, or keep the lambda and copy that). Two `std::function` behaviours are
kept deliberately, because dropping them breaks callers silently at compile time: a target whose result type
is not the signature's is accepted and its result discarded (`Function<void()> f = []{ return n; };`), and the
call operator is `const`, so `const Function&` dispatch tables work (constness of the wrapper is not
propagated to the target, exactly as for `std::function`). It is deliberately independent of
`std::move_only_function` so libstdc++ and libc++ behave identically.

## Parallel execution (conservative, null-message free, one barrier per window)
* `Simulation({partitions, threads})`; modules are added to a partition and registered with a `Handler`.
* `connect(from, to, lookahead)` declares a directed link. Across partitions the lookahead must be > 0
  (`Error::ZeroLookahead` otherwise: such modules must share a partition); `reassign` re-validates. A
  module's links are kept sorted by destination; `send` finds the link by binary search.
* `Context::send` across partitions requires a declared link and `delay >= lookahead`; the event goes into the
  sender partition's outbox buffer for the destination partition and the call returns a *remote handle*.
* **Window bound.** Let `T(q)` be the earliest event partition `q` will execute (its queue plus messages
  handed over in the previous window and not yet merged) and `D(q,p)` the smallest total lookahead of any
  non-empty chain of cross-partition links `q -> ... -> p` (`D(p,p)` = shortest cycle through `p`; computed
  once per structural change by Floyd-Warshall over the partition graph with an infinite diagonal, falling
  back to the global minimum lookahead for every pair above 512 partitions, where no matrix is built at
  all). Nothing can reach `p` before
  `B(p) = min_q T(q) + D(q,p)`, so each partition runs all its events in `[T(p), B(p))` independently. The
  partition holding the global minimum always makes progress (`B >= Tmin + Lmin > Tmin`). The former
  rule, every partition in `[Tmin, Tmin + Lmin)`, is the special case `T = Tmin`, `D = Lmin`; the new windows
  are never smaller, and an idle partition no longer throttles the others (tested: 4000 events behind a 1 us
  link in <= 3 windows).
* **Window event budget.** Nothing can reach a partition that no chain of cross-partition links leads into:
  `B(p)` is then the end of the run. That is safe but pathological for the source stage of a feed-forward
  pipeline (source -> network -> sink, the shape of most traffic models): the source would execute the whole
  simulation in the first window, buffer every message it will ever send - memory linear in the *simulated
  time*, 583 MB for a 2 s / 4 M event probe - and leave the downstream partitions nothing to do until
  window 2, so a 2-thread run came out *slower* than a 1-thread one. `Config::max_events_per_window`
  (default 8192, 0 = off) therefore caps how many events a partition **that has an outgoing cross-partition
  link** runs per window. Cutting a window short never changes results (the merged order is the total event
  key, and a smaller window is always conservative), the partition holding the earliest event always runs at
  least one event, so progress is guaranteed, and the cap is a function of the model only, so windows - and
  hence the trace file - stay identical for every thread count. On the probe above: peak outbox 8192 instead
  of 2 000 000 entries, 6.6 MB instead of 583 MB and constant in the run length, and 2 threads 1.4x
  (budget 8192) to 1.9x (budget 128) faster than 1 thread instead of slower. The ring benchmark is
  unaffected (433 events per partition and window, so the budget never binds; trace hashes unchanged).
  `max_outbox_events()` reports the high-water mark, so a model can check its own fan-out.
* **Run-ahead cap.** `Config::max_run_ahead` (default `SimTime::max()` = off) additionally caps
  every window at `Tmin + max_run_ahead` (inclusive), so no partition executes an event more than
  that much simulation time ahead of the earliest event still unexecuted anywhere
  (`observed_run_ahead()` reports the high-water mark actually used). The lookahead bound alone is
  not enough for a higher layer that takes a *global* decision at a simulation time: a partition no
  chain of cross-partition links leads into has `B(p)` = end of run, so it can execute the whole
  simulation in the first window, and a decision another partition takes at time E later can no
  longer be applied to what it already ran. With the cap, nothing later than `E + max_run_ahead` has
  been executed when E becomes known, which is what makes the process module's `op_sim_end` a
  simulation-time fact with the same outcome for every partition count (sim/docs/process.md,
  section 3). Cutting a window short never changes results - verified by one trace hash for caps
  off/0/5us/10us/100us x 1/2/6 partitions x 1/2/4/8 threads on the ring workload - and progress is
  guaranteed because the partition holding `Tmin` always gets to run its events at `Tmin`. The cap
  is ignored for a single partition (nothing to run ahead of) and a negative value is clamped to 0.
  With `0` only simultaneous events of different partitions run concurrently - the same shape as
  the reference simulator's parallel kernels, whose `parallel_sim.event_execution_time_window` is
  described as the simulation-time window inside which events may run concurrently and is 0 by
  default (study notes); a value near the model's smallest cross-partition lookahead gives windows
  the size of the old global `Tmin + Lmin` rule.
* **One barrier per window.** Outboxes are double-buffered by window parity. Window task of partition `p`:
  (1) clear and re-stamp the buffers it will fill now; (2) merge the previous-parity buffer of every sender
  that has a link to `p` into its own queue; (3) expire stale remote-handle records; (4) `run_before(B(p))`,
  bounded by the window event budget. The caller thread then recomputes `T` and `B` and starts the next
  window. After the loop a final merge drains the last buffers so `post`/`cancel` between runs see every
  event.
* **Everything is indexed by partition *pairs that have a link*, not by `P`.** A partition holds one
  double-buffered outbox per destination partition it links to (`Link::out_slot` caches the index, so
  `send` needs no lookup beyond the link it already found), an incoming-edge list `{sender, slot}`, and a
  map of batch tables created on demand per sender that actually sends. Per-window loops are therefore
  O(cross-partition links): the `T` gather walks incoming edges instead of all `P` senders, and the
  prologue walks outgoing edges. Only the distance matrix is `P^2` (and only up to 512 partitions), and
  the `B` sweep is `q`-outer so each row is read contiguously and rows of idle partitions are skipped.
  Measured (ring of one module per partition, 1001 windows, Release, 8 threads): 36 us/window at P=128,
  69 at P=256, 189 at P=512, 112 at P=1024 (the uniform fallback), and an empty `Simulation({P,1})` costs
  about 0.5 kB per partition (P=4096: 2 MB). The earlier P-per-partition layout cost 803 MB to construct
  at P=1024 and 2.5 ms per window at P=512.
* `WorkerPool`: persistent threads + caller, dynamic claiming of partition indices, mutex/condvar barrier.
  Results never depend on the task-to-thread mapping. With no cross links the whole run is a single window.

## Cross-partition cancellation
A cancellation is a message from the sender's partition to the destination's and is bound by the same
lookahead as the event itself: a remote handle can be cancelled while `now + D(sender, dest) <= event time`,
where `D` is the partition distance used by the window bound (so `D <= L` of the link the event took - a
shorter chain of links makes an event cancellable *later* than its own link would allow). This is exact, not
a heuristic. During a window the destination executes only events
`< B(dest) <= T(sender) + D <= now_sender + D <= event time`, so when the anti-message is merged at the start
of the next window the event is still pending. The rule is evaluated at *cancel* time against the current
distances, never frozen at send time: `connect()` may raise a lookahead between runs, which widens the
destination's window, and a frozen deadline would then report a successful cancellation for an event the
destination had already been allowed to execute. If the rule is violated `cancel`/`pending` return `false`
deterministically, from any thread count, and `late_cancels()` counts the refusal; the destination is never
consulted, so a *late* cancel cannot produce a result that depends on the window structure. Within one partition the old rule stays (any
pending event, any time), so a model that cancels remote timers "late" sees different results only when the
two modules are split across partitions; a model that respects the rule (cancel at least `L` ahead) is
partition-invariant, which the ring workload with held-and-cancelled tokens verifies for 1..12 partitions.

`Config::strict_link_cancel` removes that last partition dependence by construction. With it, a send between
two *different* modules obeys the declared link even when both ends share a partition: the link is required
(`Error::NoLink`), `delay >= lookahead` is enforced (`Error::LookaheadViolation`), and the handle is
cancellable only while `now + L <= event time` - `L`, not `D`, so the answer does not depend on which other
links exist either. Sends to oneself (`schedule_self`) are never restricted. The cost is one record per link
send, so it is opt-in; `late_cancels()` is the cheap alternative (assert it stays 0). Tested: the same model
cancels at 1 partition and is refused at 2 without the flag (and `late_cancels()` reports it), answers
identically with it, and the ring workload with cancellations produces one single trace hash for 1, 2, 6 and
12 partitions in strict mode - the same hash as the unpartitioned non-strict reference.

Mechanics: the sender keeps a record per outstanding remote event (`{dest, event time, batch, index}`; the handle is `{record slot, generation, sender | kRemoteHandleBit}`). Each (sender, destination)
pair numbers its non-empty outbox buffers consecutively (*batches*); the destination keeps, per sender, the
live batches with the queue handles it obtained at merge time, in a map keyed by batch id plus a min-heap by
the batch's largest event time. A batch is released as soon as **its own** events all lie in the past, in
`max_time` order and independently of the other batches: releasing only the oldest batch (a queue pruned from
the front) lets one far-future event - a long remote timer, or the documented "never" event at
`SimTime::max()` - pin every batch behind it, which grows the table with the length of the run instead of
with the events in flight (regression test: 2000 windows behind one never-event keep <= 8 batches alive,
2000 before the fix). Cancelling an event that is still in the open buffer marks it dead; otherwise an
`AntiMessage{batch, index}` travels in the next buffer and resolves at the destination by one map lookup to
a local `Scheduler::cancel`; a batch that has already been released answers "not pending", which is correct
because all of its events are in the past. `remote_batches_live()`/`remote_records_live()` expose both
tables' occupancy so tests can assert the bound.
Records expire (a min-heap by event time) once the owning partition's time has passed the event time, so
memory is bounded by the number of events in flight; expired or released handles fail by generation.
Batch ids are window numbers, so neither side keeps a per-pair counter that would have to survive a
structural change. `Simulation::cancel`/`Simulation::pending` work between runs for remote handles too (outboxes are drained, so
they act on the destination directly under the same rule - the rule is uniform, so `pending(h)` means one
thing inside and outside a handler). `remote_cancels()` counts successful ones; `remote_cancel_failures()`
must stay 0 (an anti-message that finds nothing would be a kernel bug), and `late_cancels()` counts
cancellations refused for being late - a model that needs partition-independent results can assert it is 0,
since each one would have succeeded had the two modules shared a partition.

## Run control
* `run_until(t)` runs every event with `time <= t`, then `now() == t`. `t == SimTime::max()` runs everything
  with time `< max`; an event whose time saturates to `SimTime::max()` (e.g. `schedule_self(SimTime::max())`)
  means "never" and is unreachable by any run (it is still accepted and cancellable).
* `run_to_completion()` runs until no reachable event is left anywhere and returns the time of the last
  executed event (`now()` is left there, not advanced to infinity; unchanged if nothing ran). A model that
  keeps rearming timers never completes; use `run_until`.
* Structural calls (`add_module`, `connect`, `reassign`, `post`, `set_trace`) are refused with
  `Error::Running` from inside handlers.

## Event trace (`trace.hpp`)
`set_trace({file, start, end})` between runs. Every executed event with `start <= time < end` is reduced to
`TraceRecord{time, priority, source, seq, dest}` (32 bytes). Two outputs:
* **Hash**: one FNV-1a chain per destination module (written only by the module's partition), combined in
  module-id order by `trace_hash()`. Identical for any thread count and, since per-module order is fixed by
  the total key, for any partitioning; 0 while disabled. `trace_events()` counts traced events.
* **File** (`NLETRC`): 32-byte header (magic, version 1, record size, count), fixed records, 16-byte footer
  (magic, CRC-32 of the record bytes). Records are appended once per window by the caller thread, sorted by
  key inside the window, so the file is byte-identical for any thread count. `read_trace()` validates magic,
  version, size and CRC; `trace_diff(a, b)` sorts both traces by key (canonical order, so different
  partitionings compare equal when the model is partition-invariant) and reports `identical` or the index of
  the first divergence, the kernel counterpart of the reference tool's execution-trace diff.
Higher layers prove thread-count independence of their own models with one `trace_hash()` comparison.

## Determinism guarantees / caveats
* Same model + same inputs => bit-identical traces for any thread count. Additionally, because the key is
  global and per-source sequence numbers do not depend on partitioning, per-module event order is also
  independent of the partition assignment (tested 1/2/3/5/12 partitions, with and without heterogeneous
  lookaheads and remote cancellations) provided the model itself does not depend on partition placement
  (link lookaheads not changed by placement, remote cancels at least `L` ahead).
* Handlers run on arbitrary pool threads but never concurrently within one partition; modules of different
  partitions must interact only through messages. Handlers must not throw.
* The trace *file* order is window-major, hence partitioning-dependent; compare with `trace_diff`, not bytes,
  across partitionings (bytes are identical across thread counts).
* **Floating-point contraction is off on every target** (`-ffp-contract=off`, `sim/CMakeLists.txt`;
  `CONTRACT.md`, Engineering rules). **Finding T23** (2026-12-24, closed; kept here and not in
  `reference-findings.md`, which registers disagreements with the reference: this one has no
  reference side). Clang contracts `a * b + c` within an expression by default, and where it can
  evaluate the operands at compile time it folds the contraction *fused*, one rounding, even for an
  x86-64 target with no FMA; at run time the same expression is a multiply and a subtract, two
  roundings. So one expression had two answers in one binary. `refport/tests/test_oms_stat_support.cpp`
  computes the population variance `(sq / n) - (avg * avg)` of five constant samples in the test,
  which Clang folded, and compares it bit for bit with `oms_stat_variance_obtain`, which computes it
  at run time: `0x1.528f5c28f5c27p+0` against `0x1.528f5c28f5c28p+0`, and `:75` and `:76`
  ("unweighted average and variance") failed in the Clang 21.1.8 Release build and in no other
  (`sim/release-build` at `a8947cdf`, 2026-12-24; GCC Debug, GCC Release and Clang Debug passed).
  `sim/tools/audit/fp_contract_fold.cpp` is the five lines that show it and says how to run them:
  `clang++-21 -O3` prints `DIFFER`, and `-O0`, `-O3 -ffp-contract=off`, `g++ -O0` and `g++ -O3`
  print `same` (run 2026-12-24 on this machine). It was a defect in what our build asked of the
  compiler, not in the reference's arithmetic or ours, and a result that differs between an
  optimised and an unoptimised build of the same source is the platform dependence the contract
  rules out. With the flag, the Clang 21.1.8 Release build of `093433ce` passes
  `netlab_refport_tests` and its whole ctest, 86 of 86, and so does GCC 15.2's (2026-12-24); every
  one of either tree's 1364 compile commands carries the flag.

## Benchmark (`netlab_kernel_bench`, Release, `-DNETLAB_SANITIZE=OFF`)
Scenarios on the ring workload, 2048 modules, 64 partitions, 16 tokens/module, 4 ms, 10 us lookahead:
`work` (200 hash steps per event), `raw` (empty handlers), `hetero` (per-link lookahead 1x..5x, 50 steps),
`cancel` (held remote handles cancelled and replaced, 50 steps). Measured on the shared 32-core server
(other agents active, so single runs vary by 10-20%); "before" is commit 59b1179, "after" this branch.

| scenario | threads | before: events/s | speed-up | after: events/s | speed-up | after/before |
|---|---|---|---|---|---|---|
| work | 1 | 3.87 M | 1.00 | 4.03 M | 1.00 | 1.04 |
| work | 2 | 6.94 M | 1.79 | 7.65 M | 1.90 | 1.10 |
| work | 4 | 12.37 M | 3.19 | 14.48 M | 3.60 | 1.17 |
| work | 6 | 17.35 M | 4.48 | 20.84 M | 5.18 | 1.20 |
| work | 8 | 22.32 M | 5.76 | 26.71 M | 6.63 | 1.20 |
| raw | 1 | 8.35 M | 1.00 | 9.07 M | 1.00 | 1.09 |
| raw | 2 | 13.66 M | 1.64 | 16.58 M | 1.83 | 1.21 |
| raw | 4 | 21.95 M | 2.63 | 31.25 M | 3.44 | 1.42 |
| raw | 6 | 29.66 M | 3.55 | 43.66 M | 4.81 | 1.47 |
| raw | 8 | 36.46 M | 4.36 | 56.98 M | 6.28 | 1.56 |
| hetero | 1 | n/a | | 7.19 M | 1.00 | |
| hetero | 4 | n/a | | 24.22 M | 3.37 | |
| hetero | 8 | n/a | | 38.96 M | 5.42 | |
| cancel | 1 | n/a | | 6.87 M | 1.00 | |
| cancel | 4 | n/a | | 24.03 M | 3.50 | |
| cancel | 8 | n/a | | 45.64 M | 6.64 | |

Trace hashes are identical before/after for the two scenarios the old kernel can run (`work`
b852c8364c769527, `raw` 24225f5c72838f87) and have stayed identical through every later change (window
budget, edge-indexed outboxes, new cancellation rule): the window rule changes only *when* a partition runs
an event, never the order. `netlab_kernel_bench -b N` overrides `max_events_per_window` (the budget never
binds in these scenarios: 433 events per partition and window).
400 windows in all homogeneous scenarios (4 ms / 10 us), 199 with the larger heterogeneous lookaheads.
Gains: single barrier per window and no second parallel merge pass (most visible in `raw`, +9% at 1 thread,
+56% at 8), streamlined heap top handling in `Scheduler::run_before`. The
`hetero` row shows the window-imbalance limitation (below). `hetero`/`cancel` need the new workload options
and have no "before" number.

Profile (gprof, `raw`, main thread): heap sift (`Scheduler::later` comparisons, ~11 per event) plus
`insert`/`run_before` account for about half of the kernel time, the handler lambda and `Context::send` for
most of the rest; nothing per-event takes a lock or allocates (`Function` targets of `send`/`merge` are
inline, 56 bytes). Hardware `perf` is not permitted on the server (`perf_event_paranoid = 4`), so the
profile comes from a `-pg` build in a scratch directory.

UNREPRODUCIBLE (2026-12-08, `82360e4a`): a `-pg` build in a scratch directory; neither its flags nor
a profiling script are in the tree.

## Tests (`netlab_kernel_tests`)
Ordering/tie-break, cancellation, stale handles, randomized scheduler-vs-reference, lookahead/zero-lookahead
validation, cross-partition delivery, ring workload hash equality for 1/2/4/8 threads and 50 repeats, partition
invariance, the run-ahead cap (feed-forward overrun bounded, one trace hash for every cap and
partition/thread count, progress with idle and far-apart partitions, negative value clamped), 512-module stress, `Function` semantics (move-only captures, inline/boxed storage, exactly one
destruction, `std::function` interop, non-void targets in a void signature, calls through a const reference),
remote cancellation (same window, anti-message, exactly-`L` boundary, between runs, foreign/stale handles,
expiry, the rule evaluated at cancel time after `connect` raised a lookahead, a shorter chain of links making
a late cancel legitimate, batch release behind a "never" event, bounded records/batches/outbox sampled across
twenty run slices, strict-link-cancel discipline incl. one trace hash for 1/2/6/12 partitions, parallel ring
with cancellations for 1..8 threads and 1..12 partitions), per-partition lookahead (distance matrix incl.
cycles, idle partition not throttling, asymmetric ping-pong, heterogeneous ring for threads and partitions,
30 repeated parallel runs, a feed-forward source paced by the window budget with the unbudgeted behaviour
pinned as a contrast), trace (hash/file identity, canonical diff, record contents, time window, format/i/o
errors), completion and `SimTime::max()` edge cases, and M/M/1 (below). Wall time: ASan+UBSan ~30 s,
TSAN ~40 s (GCC 15, Clang 21; all clean).

### M/M/1 tolerance audit
`test_mm1.cpp` runs an M/M/1 queue (lambda = 0.5 or 0.8, mu = 1) and compares L, W, utilisation and throughput
with theory, R independent replications with fixed seeds, warm-up discarded, tolerance `4 * SE` where SE is the
standard error estimated from the replication means, plus an absolute backstop.

* **Why replications.** A single run's time average is autocorrelated; the spread of independent replication
  means is an unbiased SE estimate without batch-size guesswork. With R = 20 (10, 16) the SE estimate has 19
  (9, 15) degrees of freedom; `P(|t| > 4)` is 7.6e-4 (3.1e-3, 1.2e-3) two-sided, so even a fresh seed set
  fails a given check with probability below 0.3%, and seeds are fixed, so the suite is deterministic.
* **Expected SE** (asymptotic variance of the time average of the number in system, mu = 1:
  `2 rho (1 + rho) / (1 - rho)^4` per unit time): rho = 0.5, horizon 40000 s: var = 24 / 40000, sd = 0.0245,
  SE over 20 replications = 0.0055 (measured 0.0060) on L = 1, i.e. 4 SE = 2.4% of L; the 5% backstop is
  ~9 SE and can only trip on a real bias. rho = 0.8, horizon 60000 s: var = 1800 / 60000, sd = 0.173, SE
  over 16 replications = 0.043 (measured 0.045) on L = 4 (1.1%); 4 SE = 4.5%, backstop 10% ~ 9 SE.
* **Warm-up.** The initial-transient bias decays like `exp(-(sqrt(mu) - sqrt(lambda))^2 t)`: relaxation time
  11.7 s at rho = 0.5 and 89 s at rho = 0.8. Warm-ups of 200 s (17 relaxation times) and 500 s (5.6)
  leave a residual bias of order `L * tau * exp(-warmup/tau) / horizon` < 1e-4 relative, far below SE.
* **Measured deviations** (GCC, this branch): rho = 0.5 single partition: L 0.0025 vs 4SE 0.024, W 0.0049 vs
  0.044, util 3.2e-4 vs 4.3e-3, throughput 1.8e-5 vs 2.9e-3, Little's law 3.6e-5 vs 0.03. Two partitions
  (10 replications): L 0.0050 vs 0.036, W 0.0058 vs 0.069, util 2.4e-3 vs 4.8e-3, throughput 1.0e-3 vs 3.0e-3.
  rho = 0.8: L 0.0074 vs 0.179. All within 1 SE except the two-partition utilisation (2 SE), consistent
  with pure sampling noise. The 1-vs-2-thread bit-identity check guards the parallel path separately.
* Verdict: tolerances are neither loose (a 5% systematic bias in L would be 9 SE and fail) nor brittle;
  no change needed. Runtime ~10 s of the ASan suite.

## Known limitations
* Load imbalance inside a window is paid at the barrier: with heterogeneous lookaheads some partitions get
  5x longer windows than others, so speed-up saturates earlier (see `hetero` row). An asynchronous scheme
  (per-partition progress without a global barrier) would be the next step.
* `Message::payload` is a `shared_ptr<const void>` (immutable, shared); large payloads should be pooled by the
  packet layer.
* Above 512 partitions the exact distance matrix is replaced by the global minimum lookahead (no `P^2`
  matrix is built; the window bound is then the old global `Tmin + Lmin` rule, computed in O(P)).
* `Config::max_run_ahead` is a global cap (`Tmin + cap`), not a per-partition one. A tighter rule
  would cap `p` only against the partitions that can actually take the global decision; that needs
  the higher layer to declare which modules those are, which no model does yet.
* Exact per-partition bounds cost one `(min,+)` sweep of the distance matrix per window, i.e. O(P x active
  partitions). At P = 512 that is about 40 us of the 189 us window; it is the price of windows that are not
  throttled by the globally tightest link.
