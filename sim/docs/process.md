# process module (netlab::process) — behaviour spec

Library `netlab_process`. Depends on `core`, `kernel`, `packet`, `rng`, `results`.
This document records, in our own words, how the OPNET Modeler 14.5 process-model layer behaves
(learned by inspecting the standard model library with `strings`/`xxd`/python, and from the public
Kernel-Procedure API vocabulary) and how this module reproduces it. No OPNET text, code or file is
reproduced here; model, attribute, statistic and procedure names are public vocabulary.

Studied (read-only): `~/opnet_std/std/base/{acb_fifo,pc_fifo,pc_prio,pc_lifo,sink,dist_source}.pr.m`,
`base/sink.pr.c` (generated C), `traf_gen/{simple_source,bursty_source}.pr.m`,
`ethcoax/{eth_defer_v2,eth_mac_v2}.pr.m`, `ethernet/ethernet_mac_v2.pr.m`,
`wireless_lan/wlan_mac.pr.m`, `ethcoax/{ethcoax2_bridge_adv,ethcoax_station_adv}.nd.m`,
`include/oms_pr.h`, `utilities/oms/oms_pr.ex.c`, the module interrupt-setting attributes of all
353 shipped `.pr.m` files, the transition records of the queue models, a token inventory of every
`op_*`, `oms_*` and `OPC_*` name across `.pr.c/.ps.c/.ex.c/.h` and the printable strings of every
model file (405 `op_*`, 266 `OPC_*`), and the name list the simulation kernel itself carries
(704 `op_*`, 315 `OPC_*`), which is what `sim/docs/process-kp-coverage.md` records per procedure.
Items marked **UNVERIFIED** were not confirmed in those files.

Clean-room check used while editing this module: a 6-gram comparison of every source, test and
doc file of the module against every file under the reference install. The only overlaps that may
remain are intentional 1:1 vocabulary (procedure, constant, attribute and statistic names) and
short C declaration fragments; prose overlap is a defect. No OPNET text, code or file is in the
repository.

## 1. What a process model file contains (observed `.pr.m` layout)

A `.pr.m` is a tagged binary container (`MIL_3_Tfile_Hdr_` header). Values are `int32 tag` +
payload (`2` = 32-bit integer, `10` = length-prefixed string/blob, `0xFFFFFFFF` = separator); the
reader knows the schema, so the same tag carries different types. Each state/transition record is
terminated by its type name (`pr_state`, `pr_transition`). Observed content, in file order:

1. Model attributes: name, units, default (e.g. the queue model's `service_rate`, `bits/sec`,
   `9,600` — note the thousands separator; the display string and the number are both stored),
   description, optional symbol list (display string + number, e.g. the source's `Start Time`
   symbol `Infinity` paired with **-1.0**), and the module-level interrupt settings every process
   model carries. Each setting is stored as `<type> <B> <C> <value> 0xFFFFFFFF`, where `C == 2`
   means "inherited default, value as stored" and `C == 0x0A` "explicitly set"; decoding all 353
   shipped models gives these **verified defaults**:
   `begsim intrpt` **disabled** (default 0 in 158 models, explicitly 1 in 184 — the autonomous
   models: sources, queues like `acb_fifo`, sinks, MACs; the purely reactive ones such as
   `pc_fifo`, `eth_defer_v2` or `csma_ca` leave it off), `endsim intrpt` **disabled** (0 in 340),
   `failure intrpts` / `recovery intrpts` the string **"disabled"** (318 models at the default,
   the others "network wide" (21) or "local only" (7)), `intrpt interval` the double **-1e100**
   ("disabled", 352 of 353), `priority` **0**, `super priority` **0**. Then `subqueue`
   (`count`/`list`, with `pk capacity` / `bit capacity` defaulting to **+1e100** = unlimited) and
   `doc file`.
2. State variables (process lifetime) and temporary variables (per invocation).
3. Header block (macros used as transition conditions: the queue defines `ARRIVAL` = interrupt type
   is stream, `SVC_COMPLETION` = type is self, `QUEUE_EMPTY` = `op_q_empty ()`), function block.
4. One record per state: name, enter-executive lines, exit-executive lines, flags. The flag region
   differs between the single unforced state (`idle`) and the forced states (`init`, `arrival`,
   `svc_start`, `svc_compl`) of the FIFO queue; the exact bit is **UNVERIFIED**.
5. One record per transition: source/destination state ids, name (`tr_N`), **condition text**
   (`default`, a macro, an expression, or empty), executive text. The first record's header also
   carries the transition count, and the last state record names the initial state. Transitions
   are stored in file order, which is *not* the `tr_N` numbering: of the 426 condition blocks in
   the 172 generated `.pr.c` files, 138 emit their transitions in an order whose `tr_N` numbers
   do not increase, and the `default` transition is emitted **last** in all 184 blocks that have
   one, whatever order it was created in (e.g. `h323/h323_terminal_ras.pr.c` evaluates tr_2, then
   tr_28, then the default tr_14). Our engine reproduces that: the per-state list is evaluated in
   its stored order and the default is consulted only when nothing else is true.
6. Documentation: "General Process Description", "ICI Interfaces", "Packet Formats", "Statistic
   Wires", "Process Registry" (published/expected attributes), "Restrictions".

Statistics are declared with group, name, description, collection mode (`bucket/default total/sum`,
`.../sum_time`, `.../sample mean`) and draw style (`linear`). The sink registers
`Traffic Sink.Traffic Received (bits | bits/sec | packets | packets/sec)` and
`Traffic Sink.End-to-End Delay (seconds)`, each local and global.

**A statistic declaration also carries its DIMENSION, decoded 2026-12-20 (finding U5).** Each
record in the statistic list begins with the 8-byte marker `d4 b2 49 ad 25 94 c3 7d` and then reads

```
<name: len32 + bytes> <max_dim_size: int32> <int32> <description strings> <group> <capture mode> <draw style>
```

so the number is in plain sight and `strings` alone misses it. Measured over the shipped models:
`ip/ip_dispatch.pr.m` declares `IP.End-to-end Delay (sec)` and its Variation with **101** and
`IP.Number of Hops -->` with **0**; `IP Interface.Traffic Sent (bits/sec)` and its siblings with
**32** and the four `IP.CAR * Traffic Dropped` with **100**; `tcp/tcp_conn_v3.pr.m` declares every
`TCP Connection.*` with **32**; `applications/gna_ftp_cli.pr.m` every `Client Ftp.*` with **100**;
`applications/gna_clsvr_mgr.pr.m` every `Client * .*` with **200**; and
`applications/gna_http_cli.pr.m` every `Client Http.*` with **32** *except*
`Client Http.Object Response Time (seconds)`, which is **150**. A model's GLOBAL statistics are a
second list in the same file with the same layout and the field is **0** in all of them -- the
`HTTP` group's copy of `Object Response Time (seconds)` reads 0 where the `Client Http` group's
reads 150 -- which is why `op_stat_obj_dim_size_get` can answer 0 for a global statistic and why
`oms_dim_stat_support.ex.c:139-142` calls that a workaround rather than a bug.

This is what `FsmDef::statistics` holds, and it is a declaration list like `attributes`: nothing is
generated from it, and a statistic absent from it is undimensioned.

## 2. FSM execution semantics (reproduced exactly)

From the generated code shape of `sink.pr.c` (`FSM_ENTER` → block switch → per state
`ENTER_(UN)FORCED` / `EXIT` / `INIT_COND`+`TEST_COND`+`TEST_LOGIC` / `TRANSIT_SWITCH`) and the
`.pr.m` tables:

* A process is **invoked** only because of an interrupt (or a direct parent invocation) and runs
  until the FSM blocks in an unforced state.
* **First invocation**: the initial state's enter executives run (`FSM_STATE_ENTER_FORCED_NOLABEL`
  for a forced initial state). If the initial state is forced, the chain continues.
* **Unforced state**: after its enter executives the process returns to the kernel. The next
  invocation resumes with that state's **exit executives**, evaluates the outgoing conditions, runs
  the chosen transition's executive, then the target's enter executives.
* **Forced state**: enter executives, then immediately exit executives, conditions, transition
  executive and the next state's enter executives — no blocking.
* **Conditions** are evaluated in declaration order; an empty condition is always true;
  `default` is taken only when no other condition holds.
* **Several true conditions: THE REFERENCE HALTS THE RUN, and we do not** -- finding K11.
  `FSM_TEST_LOGIC` is `if (_op_num_true_cond != 1) sim_pro_err_transit (st_name_str,
  _op_num_true_cond);` (`kernel_include/p_fsm_dec.h:292-294`, no debug guard), and it stands between
  the condition tests and `FSM_TRANSIT_SWITCH`. Ours takes the first in declaration order and counts
  the clash in `FsmEngine::ambiguous_transitions()`.
  **Corrected 2026-12-20, by running the reference.** This bullet used to claim first-true-wins as
  the kernel's behaviour, with the shipped `sink` model as evidence: it has two leftover states
  (`st_12`, `st_13`) and two *unconditional* transitions out of `DISCARD`
  (`DISCARD -> DISCARD` first, `DISCARD -> st_12` second), it is used by every tutorial, "and works,
  so the kernel takes the first". **It does not work.** `op_runsim` over the shipped
  `models/std/tutorial_req/modeler/ethcoax_net-scenario1.nt.m`, whose `ethcoax_station_adv` stations
  each contain a `sink` module, exits -1 on the first packet that reaches a sink:
  `Program Abort: Multiple true transitions from state (DISCARD), T (5.00109), EV (911),
  MOD (top.ethcoax_net.stn_1.sink)`. The model is genuinely defective and that tutorial scenario
  cannot be run to completion; `LANs-coaxial_ethernet` completes only because no packet ever reaches
  a sink in it. Were the switch reached, `FSM_TEST_COND` overwrites `_op_true_cond_index`
  (`:248-254`), so the LAST true condition would win and `sink` would ping-pong through its two dead
  states instead of discarding -- first-true-wins is not the reference's rule in either reading.
  We keep the lenient behaviour on a measurement: the clash fires in ten of our models and 353,373
  times in one pass of the test suites, so each of those condition sets has to be made mutually
  exclusive before this can become fatal. The per-model counts are in finding K11.
* **Conditions** are evaluated in the stored order; the default is always evaluated last.
* **No true condition and no default** (unforced state woken by an interrupt it has no transition
  for, or a forced state without transitions): our choice is an FSM error — the process fails
  (further invocations are refused), the error is recorded in `Network::errors()`, nothing throws,
  and the module keeps running its other processes. **VERIFIED 2026-12-20, and it is a deliberate
  divergence**: `FSM_TRANSIT_MISSING (st_name_str)` is `sim_pro_err_transit (st_name_str, 0)`
  (`kernel_include/p_fsm_dec.h:296-297`) -- the same call `FSM_TEST_LOGIC` makes, with a count of
  zero -- so the reference ABORTS THE RUN here too. `sys/pc_intel_win32/bin/opsim.dll` carries
  `No true transitions from state (%s)` beside `Multiple true transitions from state (%s)`, and
  `doc/modeler/ModelingConcepts/ModelingConcepts-19-4.html` documents both as Program Aborts. The
  46 occurrences are the deliberate dead-end "END" states of the H.323 models, which are reached
  only on paths those models do not take. Failing the one process instead of the whole run is our
  choice and is kept: it is strictly more informative, and a run that ends at the first defective
  model cannot report which other models are also defective. Recorded with the same-shaped
  divergence in finding K11.
* An **unforced initial state** consumes the first invocation: the generated code enters the
  state and returns (`FSM_EXIT` saves the state's exit block), so the interrupt that caused it is
  not processed. A model that must act on its first interrupt either enables `begsim intrpt` or
  makes its initial state forced with an outgoing condition for that interrupt — which is exactly
  what `acb_fifo`'s `tr_1` (`init -> arrival` on ARRIVAL) is for. `pc_fifo`, whose initial state
  is unforced and which has no begsim interrupt, is permanently one arrival behind; its packets
  wait in the input stream, as they do in OPNET.
* Order of code inside one invocation:
  `exit(current) -> cond(trans...) -> exec(trans) -> enter(next) [-> exit(next) ... while forced]`.
* A forced-state loop is bounded (1,000,000 steps per invocation) and reported as `ForcedLoop`.
* The interrupt attributes (`op_intrpt_type/code/strm/stat/source/ici`) describe the **current
  event** for the whole invocation, including child processes invoked directly by the parent and
  modules entered through forced sends. A callback scheduled with `op_intrpt_schedule_call` also
  sees them (type `procedure`).
* **Nested delivery before begsim**: a module whose first invocation is a forced stream/remote/stat
  interrupt (because another module's begsim executive reached it) runs its initial state with that
  interrupt — OPNET's behaviour as well, and a known model-design pitfall. Models that need a
  nested exchange at time 0 schedule it with a self interrupt after the begsim phase.

## 3. Interrupts

Types used in the library (constants are public vocabulary): `OPC_INTRPT_BEGSIM`, `ENDSIM`,
`STRM`, `SELF`, `REMOTE`, `PROCESS`, `STAT`, `ACCESS`, `FAIL`, `RECOVER`, `REGULAR`, `PROCEDURE`
(`op_intrpt_schedule_call`), `MCAST` (**UNVERIFIED**: declared, never produced by this module),
`NETWORK_WIDE` (not reproduced).

| interrupt | produced by | observed usage |
|---|---|---|
| begsim | module attribute `begsim intrpt` at t=0, before any other event | `init`: attribute reads, `op_stat_reg` |
| endsim | module attribute `endsim intrpt` at the end time, after every other event of that time; after `op_sim_end` at the time the simulation ended | final statistic flush |
| stream | packet arrival on an input stream (`op_pk_send*`, `op_pk_deliver*`) | `op_pk_get(op_intrpt_strm())` |
| self | `op_intrpt_schedule_self(time, code)`; delivered to the **process** that scheduled it (a TCP connection child uses it for TIME-WAIT) | service completion, timers |
| remote | `op_intrpt_schedule_remote(time, code, objid)` / `op_intrpt_force_remote` to a module's root | commands between modules, carries the installed ICI |
| process | `op_intrpt_schedule_process(prohandle, time, code)` | wake a child; `op_pro_invoker` reports `OPC_PROINV_INDIRECT` |
| stat | statistic wire trigger | `op_intrpt_stat()` index, `op_stat_local_read(index)` |
| access | `op_strm_access(instrm)` by the downstream module, delivered at once to the stream's source with `op_intrpt_strm()` = the source's output index | passive queues (`pc_fifo`: forward one packet with `op_pk_send_quiet`) |
| fail / recover | failure/recovery of a node or module, if the module's `failure intrpts` / `recovery intrpts` is `local only` (own node/module only) or `network wide` (every failing object); `op_intrpt_source()` is the failing object's node. Failure/recovery of a point-to-point LINK goes to `network wide` modules only, with the link as `op_intrpt_source()` (8.1c) | routing protocols use `network wide` and compare the source with their own node; the bridge compares it with each port's link |
| regular | module attribute `intrpt interval` | periodic wake-up |
| procedure | `op_intrpt_schedule_call(time, code, fn, arg)` | TCP/OSPF timers (no FSM involvement) |
| procedure, at the end | `schedule_call_at_endsim(code, fn, arg)` | the reference's `op_intrpt_schedule_call (OPC_INTRPT_SCHED_CALL_ENDSIM, ...)`: a last statistic update, closing a report (52 call sites) |

**End-of-simulation procedures (finding K54, 2026-12-22).** The reference passes a marker, `-1`
(`kernel_include/p_irpt_const.h:52`), where `op_intrpt_schedule_call` takes its time. Here that is
a procedure of its own, `kp::schedule_call_at_endsim`, so that a time and the marker cannot be
taken for each other; the C shim maps the one onto the other. `Network::run_until(end, final)`
runs such procedures in its end phase, at the end time, as the process that scheduled them, with
`op_intrpt_type()` = procedure and `op_sim_at_end()` true; one that is never reached because the
run is not final stays scheduled. **The order is the reference kernel's, measured** (2026-12-22,
OPNET Modeler 14.5.A, the probe `~/netlab-oracles/opnet/ema/src/NLENDmk.em.c`; finding K54 has
the captures): the procedures first, one at a time, in the order they were scheduled over the
whole run and not grouped by module; one scheduled from inside a procedure behind all of those;
then every module's endsim interrupt; and one scheduled from inside an endsim interrupt is
refused with the kernel's own sentence and never runs. Until that measurement the interrupts ran
first here. One thing remains ours and is named: two modules scheduling at the same instant are
ordered by module creation. The end executes a FIXED number of things -- the procedures already
scheduled when it begins plus one endsim interrupt per module that enabled it -- and a procedure
scheduled during it takes the place of whatever is last in line, so a module can lose its endsim
interrupt to another module's late procedure. That is the reference kernel's behaviour, measured
in five probe modes and reproduced since 2026-12-22 (K59); it replaced a 64-round limit of our
own. **An event scheduled for exactly the duration is never executed** (K60, same date, same
probe): the last step of `run_until(end)` runs events before `end` and then the end phase, where
until then it ran the events at `end` too. A step that is not final still includes its bound, and
a run of no duration executes everything at its starting instant, which is also measured. No
event handle is returned, because none of the 52 sites keeps one.

`op_intrpt_disable(type, index, ...)` / `op_intrpt_enable` / `op_intrpt_enable_all` (the Ethernet
deference model disables its statistic-wire interrupts during the interframe gap): a disabled
(type, index) pair is dropped on delivery; index `-1` means every index of that type. A **packet**
whose stream interrupt is disabled is still deposited in the input stream — only the invocation is
suppressed — so the destination can read it later with `op_pk_get`. The third argument of
`op_intrpt_disable` is ignored (**UNVERIFIED** meaning). `op_intrpt_clear_self()` cancels the
pending self interrupts of the current process.

**Re-entrancy.** A process that is already on the invocation stack cannot be entered again (an
FSM has one current state): `op_pro_invoke` of itself or of an ancestor, and a forced send or
access interrupt that loops back into a running module, are refused with `KpError::Reentrant` and
reported in `Network::errors()`. A refused forced send leaves the packet with the caller.

**End of the run.** `op_sim_end(lines...)` records the simulation time of the earliest call
(ties broken by module objid, so the value does not depend on which partition's thread got there
first) in `Network::end_time()`. The reference simulator stops at the current simulation time and
delivers the end-of-simulation interrupts at that time; we reproduce that as a *simulation-time
fact*: an interrupt is delivered unless its event time is later than `Network::end_cutoff()` =
`end_time() + NetworkConfig::end_lookahead`. Interrupts *at* the cutoff are still delivered (the
end is a time, not a latch), and scheduling is never refused because of the end — a refusal would
depend on when the announcement became visible; the event is simply not delivered. The endsim
interrupt runs at `end_time()`, and `op_sim_time()` reports that time during it.

Both quantities are model constants, so **the delivered interrupt set is identical for every
partition count and every thread count** — the hard determinism rule. What makes the cutoff
enforceable is the kernel's run-ahead cap (`kernel::Config::max_run_ahead`, set from
`end_lookahead`): a conservative window otherwise lets a partition that nothing can reach execute
the whole run in the first window, so it would still be delivering interrupts far past an end time
another partition declares later. With the cap, no partition has executed an event later than
`Tmin + end_lookahead <= end_cutoff()` when the end time becomes known, so the cutoff is a fact and
not a race. `end_lookahead` therefore trades fidelity for window parallelism, exactly like the
reference simulator's parallel event-execution time window:

| `NetworkConfig::end_lookahead` | `op_sim_end` | parallel windows |
|---|---|---|
| `0` (default) | exact: nothing later than the call is delivered | partitions only execute simultaneous events together |
| `L > 0` | interrupts up to `L` after the call are still delivered | partitions may run `L` of simulation time apart (set `L` to the model's smallest cross-partition stream delay and windows are as large as the old global `Tmin + Lmin` rule gave) |
| `SimTime::max()` | records the end time and message, drops nothing | unbounded run-ahead |

In the reference model library `op_sim_end` is only ever a *fatal configuration error* exit (RIP
with zero or several UDP processes attached, an unknown H.323 device role, a missing packet info),
never a normal stop condition - a normal run ends at the configured duration.

**It returns here and it does not return in the reference, and since 2026-12-21 that difference
lives at one boundary instead of everywhere.** `kp::op_sim_end` returns, because everything above
depends on it: the end is the *minimum* over every call, so the procedure has to be callable more
than once, and `op_sim_end does not refuse interrupts of its own time`
(`tests/test_streams.cpp:483`) is the test of exactly that. The reference's does not come back at
all, and its own library is written on the assumption - measured over all 555 sources, 741 direct
call sites in 235 files plus 159 of its own error procedures that reach it on every path, called
1774 times, and **80.9% of those 2515 sites have ordinary code after the call**. So
`sim/modules/refport`'s C shim, which is the only place the reference's C reaches this procedure,
records the end through `kp::op_sim_end` and then throws `netlab::refport::SimEnded`, caught where a
generated model is entered. Nothing in `sim/modules/process` changed and no model of ours is
affected. Finding K42 has the measurement and the three sites it still does not cover. The exact default
therefore costs nothing where it matters, and a model that is known to end at a fixed horizon can
set `end_lookahead = SimTime::max()` to get the kernel's unbounded run-ahead back.

UNREPRODUCIBLE (2026-12-21, `617b6544`): a census taken by a method that has no tool in the tree;
finding K42 in `sim/docs/reference-findings.md` says so.

The earlier design derived the grace from `Simulation::min_cross_lookahead()`, i.e. from a property
of the *partitioning* (and zero for a single partition), and never capped the run-ahead; the
delivered set then differed between one and several partitions. Regression tests:
`op_sim_end delivers the same interrupts for every partition and thread count` and `a positive end
lookahead widens the cutoff by the same amount for every partitioning` run a four-module chain for
1/2/4 partitions x 1/2/4/8 threads, built so that the upstream partitions would overrun without the
cap.

Simultaneous interrupts: time, then priority, then the order they were scheduled in (the kernel's
`EventOrder::Lineage` since 2026-12-23; `(time, priority, source, seq)` before). The module attribute
`priority` (higher runs first) maps to the kernel priority `-priority`; `super priority` subtracts
another 1,000,000. Begsim is posted with the minimum priority, endsim with the maximum, both from the
kernel's external source, so at the end time every model event runs before endsim.

## 4. Streams, forced delivery, statistic wires

* **Packet streams** (`nd_packet_stream` records in `.nd.m`: `src stream [i]`, `dest stream [j]`)
  connect `src module / src index -> dest module / dest index` with a `delay` and an interrupt
  method. **The `delay` is ours and not theirs** - see issue P-V1 in section 14: a stream object of
  the reference carries no delay attribute at all, and a delay there is a property of the sending
  call. `op_pk_send` schedules a stream interrupt at `now + delay`; `op_pk_send_delayed` adds an
  extra delay; `op_pk_send_forced` (or a stream whose method is *forced*) invokes the destination
  **immediately, nested inside the current event**, ignoring the delay; `op_pk_send_quiet` places
  the packet in the destination's input stream without an interrupt — with a zero total delay the
  packet is there when the call returns (the pull idiom: `op_strm_access`, then `op_pk_get`).
  Each input stream is a FIFO: `op_pk_get` pops the oldest packet (which may be a quietly deposited
  one, not the one whose interrupt is being handled), `op_strm_empty/flush` inspect/clear it.
  `op_pk_deliver*` target any module's input stream without a connection.
  Across partitions the stream delay is the kernel lookahead (must be > 0); forced delivery, access
  interrupts and other nested invocations are refused with `CrossPartition`.
* **Statistic wires** (`nd_statistic_wire` records: source statistic name such as
  `Ethcoax.Deference Variable` or a transceiver channel statistic, destination `instat [i]`)
  connect a source module's local statistic to a destination input statistic index. The wire's
  settings are **attributes of the wire object**, read and written at run time with the ordinary
  attribute KPs — `op_ima_obj_attr_get/set (wire, "high threshold trigger", ...)` in the WLAN MAC,
  `"rising edge trigger"` / `"falling edge trigger"` in the Ethernet MAC — so this module
  publishes `rising edge trigger`, `falling edge trigger`, `repeated value trigger`,
  `zero crossing trigger`, `low threshold trigger`, `high threshold trigger`, `delay`,
  `interrupt method`, `src stat` and `dest stat` on every wire, and a write takes effect on the
  next `op_stat_write`. Decoding the five wire records of the shipped Ethernet station node model
  confirms that each wire carries exactly **two threshold doubles whose unset value is -1e100**
  (the collision wire differs from the other four only in holding `1.0` where they hold -1e100,
  and its documentation asks for that trigger to be switched on at the value 1.0), so a
  threshold is enabled by not being -1e100 rather than by a separate flag.
  On `op_stat_write` the wire compares the new value with the previous one (initially 0.0) and
  delivers a stat interrupt carrying the value when an enabled trigger fires: *rising edge*
  (new > old), *falling edge* (new < old), *repeated value* (new == old), *zero crossing*
  (old < 0 ≤ new or old > 0 ≥ new), *low threshold* (old > low ≥ new), *high threshold*
  (old < high ≤ new). The boundary belongs to the far side: the Ethernet MAC's collision input is
  a boolean statistic whose only transition is 0 → 1 against a high threshold of 1.0, so a strict
  comparison would never fire. Trigger defaults: rising and falling on, the others off
  (**UNVERIFIED** — the model documentation asks for exactly those two on the wires that use
  them, and the node-model records store the edge triggers explicitly, so the stored files do not
  settle the default). Delivery is scheduled after the wire delay or forced (nested).
  `op_stat_local_read(index)` returns the last delivered value, `OPC_DBL_INVALID` = **-1e100**
  before the first delivery (the deference model tests for exactly that value). A write that none
  of the wire's triggers fires on delivers nothing and still moves that value, at once on a wire
  without delay and after the delay otherwise (finding K89 (c), measured on the reference,
  2026-12-24 here); each value carries the wire's count of changes, so an interrupt still in
  flight never sets an older one over it. A wire with both edges on -- the default, and every
  wire this product's own builders make -- interrupts on every change, so this never arises there. **Except under
  the reference's own code (finding K89, 2026-12-22):** a module whose root process is a ported
  reference model reads **0.0** from a wire nothing has written, and a statistic interrupt it
  has disabled still updates the level it reads (`Process::unwritten_instat_reads_zero`,
  `Process::polls_masked_stat_wires`). `ethcoax/eth_mac_v2` needs both; this product's own
  models are built around the other answer and keep it.
  **Sentinels:** OPNET's doubles for "disabled"/"no value" and "unlimited"/"infinite" are the
  exact numbers -1e100 and +1e100 (`OPC_DBL_INVALID`, `OPC_DBL_INFINITY` — 235 call sites,
  against one `OPC_INFINITY` inside a comment), not the IEEE infinities; routing models define
  their own infinity as the literal `1E100`.

## 5. Process hierarchy

* A processor/queue module hosts one **root process** created from its `process model` attribute.
  Root processes create **child processes** with `op_pro_create(model, parent_memory)` and run them
  with `op_pro_invoke(handle, argument_memory)` (synchronous, nested) or wake them later with
  `op_intrpt_schedule_process`. Children end with `op_pro_destroy(op_pro_self())`: a process that
  destroys itself (or an ancestor on the invocation stack) is reclaimed when the invocation unwinds;
  an idle process is destroyed at once. The root cannot be destroyed. Handles carry a generation, so
  a stale handle is invalid even after its slot is reused.
* `op_pro_self/id/parent/root/valid/equal/invoker/argmem_access/parmem_access/modmem_install/
  modmem_access/mod_objid/tag_set` behave as their names say; `op_pro_invoker(h, &mode)` returns the
  invoking process and `OPC_PROINV_DIRECT` (op_pro_invoke) or `OPC_PROINV_INDIRECT` (scheduled).
* **Process registry.** The registry is model-support library code, not a KP: `oms_pr.h` declares
  `oms_pr_process_register (node_objid, module_objid, prohandle, name)`,
  `oms_pr_process_discover (neighbor_objid, list, attr0_name, ...)`, `oms_pr_attr_set`,
  `oms_pr_attr_get (handle, name, type, ...)` and `oms_pr_print_registry (node_id)`, with the
  attribute kinds `OMSC_PR_OBJID/STRING/NUMBER/STRINGLIST/PROHANDLE/POINTER/INT32/INT64/INVALID`;
  `oms_pr_process_discover` alone has 442 call sites in the shipped models. Discovery is
  **scoped to one node** (that is the point of the neighbour objid: a per-node protocol stack
  binds to its own processes). Reproduced as `ProcessRegistry` (entries carry node and module) and
  the `netlab::process::oms` namespace with those five names; `kInvalidObjId` as the node searches
  the whole network. `STRINGLIST` is vocabulary only — our `AttrValue` cannot hold one, so
  `oms_pr_attr_get` refuses it. The four `op_pro_registry_*` names are **our** shorthand (no such
  KP exists) and are marked as such in the coverage table. Discovery results are ordered by
  handle, never by registration order (registration from several partitions is concurrent).
* **Per-process random stream**: `rng::Rng(seed, stream_id, substream)` with
  `stream_id = rng::name_key("node.module")`, the hash of the module's full name (since
  2026-12-31; until then `(node objid << 32) | module objid`, which any object created earlier
  shifted -- `rng.md`, "A stream is keyed by a name"), `substream = per-module process counter`
  (root 0, then 1, 2, ... never reused). It does not depend on what else the network holds, on the
  order anything was created in, on partitions or on threads.
* **A reference name this product also uses (2026-12-24).** The reference's `wlan_dispatch` creates
  its MAC by name (`refport/ref/src/wlan_dispatch.pr.c:157-158`). `wlan_mac` and
  `wlan_mac_interface` are names of the wireless module's own models, so the reference's two are
  registered as `ref:wlan_mac` and `ref:wlan_mac_interface`. The rule is in the C shim's
  `op_pro_create` (`sim/modules/refport/src/opnet_c_shim.cpp`): a name given by reference code
  resolves to `ref:<name>` when the registry holds one, and to `<name>` when it does not. Code of
  ours calls `kp::op_pro_create` and never takes the prefix. `netlab_refport_tests "[wlan]"`
  asserts the child's model is the reference's, and fails if the rule is removed.
* **The same rule for a device document (2026-12-24).** A library device document is the
  reference's node model, so a module it builds runs `ref:<name>` wherever the registry holds one
  (`model::document_process_model`, `sim/modules/model/src/device_instance.cpp`). Until then a
  `wlan_station_adv` built from its document got our `wlan_mac_interface`, and the reference's MAC,
  which finds its interface by the `arp` process record the reference's registers
  (`refport/ref/src/wlan_mac.pr.c:7416-7418`, `wlan_mac_interface.pr.c:160-166`), ended the run at
  t = 0. The names the rule moves are pinned by `tests/test_wlan_devices.cpp` ("a device document
  runs the reference's model where ours shares its name"): `wlan_mac_interface` (both WLAN
  devices) and `wlan_mac` (the one document that runs the MAC as a module of its own rather than
  through `wlan_dispatch`, `a4_eth4_f2_fr4_slip4_tr4_w4_discovery_server_adv`, whose four
  `wlan_mac_<n>_0`), and nothing else.
  A model registered as `ref:<name>` beside one of ours is a decision about every document that
  names it, and that test is where it is made. The census does not move: both names are
  registered.

## 6. Subqueues (queue modules)

Queue modules carry a `subqueue` list whose rows have `pk capacity` and `bit capacity`
(observed in the Ethernet station node model). `op_subq_pk_insert(subq, pk, pos)` with
`OPC_QPOS_HEAD`, `OPC_QPOS_TAIL`, `OPC_QPOS_PRIO` (before the first packet with a strictly lower
priority — FIFO among equals; the priority is the packet's `op_pk_priority_set` value) or an
explicit index. Returns `OPC_QINS_OK` / `OPC_QINS_FAIL` (over a capacity, or a bad index; a failed
insertion counts as an overflow and the packet is not taken). `op_subq_pk_remove/access(subq, pos)`
(removal from an empty subqueue counts as an underflow); `op_subq_empty`; `op_subq_flush`;
`op_subq_stat(subq, OPC_QSTAT_*)`: `PKSIZE`, `BITSIZE` and `DELAY` (mean time in queue of removed
packets) are confirmed names; `PKSIZE_MAX`, `BITSIZE_MAX`, `PKSIZE_AVG` (time average),
`BITSIZE_AVG`, `OVERFLOWS`, `UNDERFLOWS`, `DELAY_MAX`, `FREE_PKSIZE`, `FREE_BITSIZE`, `UTIL`
(time-average bit occupancy over the bit capacity; 0 for an infinite capacity) are
**UNVERIFIED** — the quantities are real, the spellings were not found in the kernel's name list
or in the model library. `op_q_*` aggregate over all subqueues (sums; maxima for `*_MAX`; for
`DELAY` the mean weighted by the number of delay samples, which excludes flushed packets because a
flush is a removal but not a delay sample). A capacity attribute of `+1e100` means unlimited
(`capacity_from_attr`), and the free-size statistics of an unlimited subqueue read `+1e100`.
`op_q_insert_time(pk)` / `op_q_wait_time(pk)` report when a subqueue last took the packet in; the
time travels in the packet, as the priority, stamp and creating module do.

### 6.1 The statistics the kernel writes for a queue module (finding W51, 2026-12-30)

A queue module carries two statistics no process model registers, because the reference's kernel
writes them and so does this one:

| statistic | opens with | a row is written | value |
|---|---|---|---|
| `queue.queue size (packets)` | `0` at the run's start | at every insertion a subqueue took and at every removal | the packets the module holds after it |
| `queue.queuing delay (sec)` | no value (`Undefined`) | at each removal, after the size's row | the removal's instant less the instant that packet was inserted |

Measured on 40 pairs of reference series (the `mac` queue of two stations over twenty seeds;
the finding has the figures): every size row differs from the one before by exactly one packet, a
packet inserted and removed in one instant writes two rows at that instant, and the delay rows sit
exactly at the instants the size went down. `ProcessorModule::queue_stats_register` registers both
for every queue module when the run starts - in module creation order, before any model runs, so a
queue nothing ever enters still has its two opening rows - and through `stat_reg`, so
`suppress_statistic` and an exhaustive selection apply to them as to any other statistic. A
refused insertion and a removal from an empty subqueue write nothing.

INFERRED, not measured (every queue captured has one subqueue and is never flushed): the size is
the count over all the module's subqueues; a flush of a non-empty queue writes the size once and
no delay; a processor module carries neither. NOT written: the reference's six other `queue.*`
statistics and its `subqueue [i].*` set (finding W52, open).

## 7. Statistics

`op_stat_reg("Group.Name", index, OPC_STAT_LOCAL|OPC_STAT_GLOBAL)` creates a statistic owned by
the module (local) or shared by every registrant (global); registering the same name/index/scope
twice returns the same handle. `op_stat_write(h, v)` records `(now, v)`, `op_stat_write_t(h, v, t)`
records at an explicit time, `op_stat_scalar_write(name, v)` writes a scalar, `op_stat_annotate`
attaches text. Samples are buffered per module; `Network::write_results` writes local statistics as
vectors owned by the module's hierarchical name (`node.module`, dimensioned statistics as
`Name [index]`), globals as vectors owned by `(global)` merged by `(time, module objid, order)`,
and scalars in module order. Bucketing and the OPNET collection modes (`sum`, `sum_time`,
`sample mean`) are the reader's job (`results::BucketCollector`). The paired writes of the sink
(`v` then `0.0` for the `/sec` statistics) are reproduced as written.

**Registration is a lookup, not a walk** (2026-12-22). `ProcessorModule::stat_reg`,
`stat_obj_reg`, `find_stat` and `find_obj_stat` used to find an existing registration by walking
the module's statistics and comparing owner, name, index and scope, which made registering n
statistics on one module cost n^2 / 2 string comparisons: 454 ms for the 16 864 a 992-PVC Frame
Relay access module registers, against 16.0 ms now (Release, GCC 15.2.0, medians of five, load
average 37 and 23; `sim/docs/framerelay.md` section 7.1 has the whole table and the command).
The index is an `unordered_map` from those four to the record's position. It is only ever looked
up, never iterated: the vector is still the one order there is, a handle's index is still the
position of the first registration (`a statistic's handle is its first registration's position,
whatever else is registered` in `tests/test_processes.cpp`), and the results file and every determinism digest came out byte-identical before and
after.

The same shape elsewhere in this module, counted on `b87c9b6c` and **left alone** because none of
them shows in that measurement (start-up is linear in the statistic count after the fix) - nine
sites in `sim/modules/process/src` find something by walking a container and comparing a name:

| where | walks | once per |
|---|---|---|
| `ProcessorModule::stat_reg`, binding waiting statistic wires | the module's outgoing statwires | registration |
| `ProcessorModule::add_out_statwire` | the module's statistics, for the first of that name | statwire added |
| `ProcessorModule::declared_stat_dim` (two loops) | the module's declarations, then each running model's | `op_stat_dim_size_get` / dimensioned registration |
| `Network::declared_stat_dim` | the network's declarations, then every module | the same, when the module has none |
| `Network::statistic_collected` (`listed`, twice) | the suppressed and the requested selections | registration |
| `Network::find_child` | the parent's children | topology lookup by name |
| `op_prg_pmo_define` and `op_prg_cmo_define` (`kp.cpp`, two) | the pooled / categorised memory definitions, process-wide | definition |

Six of the nine are on a statistic path. **Attribute lookup by name is not among them**: the
attribute store is a `std::map` keyed by (object, name) and the simulation attributes are a
`std::map` by name, so both are logarithmic. Across all of `sim/modules/*/src` and `include` a
grep for the same shape (`if (x.name == name)` inside a loop) finds 55 lines in 15 modules - model
11, process 8, netmodel 7, apps 5, ip and multicast 4 each - which is a count of candidates and
not an audit: most are over a handful of interfaces or table rows.

**What a series opens with (the E-V8 family, 2026-12-12).** A model's statistic is attached to an
object - the module that registered it, or the topology object of an `op_stat_obj_reg` - and such a
statistic's vector opens with exactly one row at the run's start carrying **no value**, which the
reference's converter prints as `Undefined`; a `OPC_STAT_GLOBAL` statistic's vector opens with
nothing. That holds whatever the statistic measures (a counter, a rate, a level and a per-packet
value all behave the same here) and whether or not the model ever writes to it, so a statistic that
is registered and never written is a vector of exactly one row. MEASURED on the reference install
and verified over the 840 vectors of every series export this project has staged:
`sim/docs/validation.md` section 22 has the rule and the evidence,
`results::SeriesBounds` / `series_bounds_for(scope)` the mechanism. The row is **not a sample**: it
is not in `StatRec::samples`, `op_stat_read` does not see it, no statistic wire fires for it, and
`validate::reduce` drops it, so nothing a model or a comparison can observe changed when it landed.

### 7.1 Dimensioned statistics (ported: `Oms_Dim_Stat_*`)

One statistic NAME, many series -- one per conversation, per connection, per VLAN, per job -- where
the model does not know how many until the run is under way. `netlab/process/dim_stat.hpp` and
`src/dim_stat.cpp` are a port of the reference's `utilities/oms/oms_dim_stat_support.ex.c`
(provenance and the full name mapping are in the header; sim/CONTRACT.md is the permission and the
marking obligation). Finding U5.

- `ProcessorModule::dim_stats().reg(module, module_id, group, stat, key, scope)` is
  `Oms_Dim_Stat_Reg`. `key` is the ANNOTATION string, and the reference's own usage note
  (`:31-33`) makes it the deduplication key: the same key returns the same handle and consumes no
  second dimension. LOCAL registers through `op_stat_obj_reg` against `module_id` and GLOBAL
  through `op_stat_reg`, both with the same `next_dim_index` -- the split is the reference's
  workaround for `op_stat_obj_reg` not taking a scope (`:356-362`), not a statement about the index
  (finding U4).
- **The ceiling.** `:350` admits a registration only while `next_dim_index < max_dim_size`, and
  `max_dim_size` is read once per descriptor from the declaration above, through
  `op_stat_dim_size_get` / `op_stat_obj_dim_size_get`. Past it the call returns the nil handle and
  every `dim_stat_write` through that handle is DISCARDED IN SILENCE (`:196-200`, in the
  reference's own words "otherwise, does nothing"). A statistic declared with dimension 0, or not
  declared at all, therefore admits no dimensioned registration at all -- which is why this layer
  is additional to `op_stat_reg` and not a replacement for it.
- **The slot accounting.** `:377` increments the index BEFORE the probe test at `:381`, so a
  registration the run does not collect still consumes a slot, and `:395-400` then frees the
  handle. But `:156-165` inserts a brand-new descriptor only when its first registration produced a
  handle, so a statistic nothing probes fails its first registration and its descriptor is thrown
  away with the slot it burnt. Since probing is per statistic and not per index, both in the
  reference and here (`Network::statistic_collected` takes a name), **the burn never accumulates in
  a real run**: it is reproduced exactly and has no observable. The test that pins it has to
  suppress the statistic between two registrations, which no probe file can do.
- **One deliberate deviation: the GLOBAL descriptor's key.** `:110-122` keys a local descriptor on
  (module id, group, name) and a global one on (group, name) alone, so two modules writing one
  global dimensioned statistic share a descriptor and allocate indices from one counter in the
  order they reach it. Ours keeps the module id in both. Two reasons, and the second is the
  binding one: our `Stathandle` names the module that registered it, so one handle cannot be shared
  the way the reference shares it; and a descriptor reachable from two partition threads would
  assign indices in an order that depends on the thread count and the partitioning, which
  CONTRACT.md forbids without qualification. Every `Oms_Dim_Stat_Reg` call site in the reference
  passes `OPC_STAT_LOCAL` except `bridges/bridge_mac_relay_entity_v2.pr.c:932`, so the deviation
  is confined to the VLAN statistics; it is recorded as the open part of U5.

## 8. Attributes and topology

`op_ima_obj_attr_get(objid, name, &value)` reads model attributes of any object through the
`AttrStore` interface (default map-backed; the model module can supply an `.nlm`-backed store).
A module is created with its process model's attribute defaults already published, together with
its interrupt settings (`begsim intrpt`, `endsim intrpt`, `failure intrpts`, `recovery intrpts`,
`intrpt interval`, `priority`, `super priority`), and streams and statistic wires with their own
attributes (above). Numbers in strings parse (`"9,600"` — OPNET stores the display string next to
the number), toggles accept `enabled/disabled`, `true/false`, `yes/no` or integers. **Symbolic**
values are *per attribute*: an `AttrDef` carries a symbol list pairing the display string with the
number a model reads, and the source's `Start Time` / `Stop Time` pair `"Infinity"` with **-1.0**,
which is the value the real model compares against. There is no global `"Infinity"` convention,
and the generic parser deliberately refuses symbolic text (it would otherwise turn `"Infinity"`
into an IEEE infinity). Compound attributes are `OPC_OBJTYPE_GENERIC` objects whose rows are generic
children (`op_topo_child_count(comp, OPC_OBJTYPE_GENERIC)` / `op_topo_child(comp, ..., i)` — the
`dist_source` model walks its "Distribution Specification" that way). `op_ima_sim_attr_get` reads
simulation attributes. Object types: the model library writes `OPC_OBJTYPE_NDFIX` (197 call sites) where the kernel's
own name list has `OPC_OBJTYPE_NODE_FIX`; both are offered, together with the mobile/satellite
node and subnet types, `LKSIMP/LKDUP/LKBUS/LKTAP`, `PTTX/PTRX/PTTXCH/PTRXCH`,
`RATX/RARX/RATXCH/RARXCH`, `BUTX/BURX/BUTXCH/BURXCH`, `ANT`, `COMP`, `PATH`,
`DEMAND_FLOW/DEMAND_CONN` and `WDOMAIN`, so a ported model can name them. Of those, the
point-to-point, bus and radio families are created (sections 8.1, 8.1a, 8.1b); nothing creates the rest.
The top object is a fixed subnet named `top` (`OPC_OBJTYPE_SUBNET_FIX`), as the reference's is --
measured on the reference kernel, finding K70; the `OPC_OBJTYPE_NETWORK` of our own that stood
here until 2026-12-22 is gone.
Topology: `op_id_self` (module), `op_topo_parent` (node), `op_topo_child(_count)`
by type or meta type, `op_topo_assoc(_count)` with `OPC_TOPO_ASSOC_IN/OUT/THROUGH` from any
object (section 8.1 has the table), `op_topo_connect(stream, module)` (far end - **not** the
reference's meaning, which is `topo_connecting(from, to, type)`; finding K26), `op_id_from_name`,
`op_id_to_type`, `op_topo_object(_count)`, `op_ima_obj_hname_get` (`node.module`).

### 8.1 Point transceivers, links and topology associations (finding K43, 2026-12-22)

Until this section, `Network` created nodes, modules, streams, statistic wires and compound
attributes, and every inter-node object the reference's models walk was a name with nothing behind
it. It now creates the point-to-point family, since 8.1a the bus family and since 8.1b the radio
transceivers and their channels. Antennas (`ANT`), subnets, paths and demands are **not**
created; a walk that asks for one gets the empty answer.

**The object model, as the reference's own code reads it.** Line numbers are the extraction's
(`~/opnet_std/std/`); our verbatim copies under `refport/ref/src/` carry a header and run a few
lines later.

| object | type | parent | how reference code reaches it |
|---|---|---|---|
| point transmitter | `OPC_OBJTYPE_PTTX` (17 in `kernel_include/p_objtype_const.h:54`) | the node | `op_topo_assoc (mac, OUT, PTTX, 0)`, `tr/tr_mac_op_v2.pr.c:3074`; `op_topo_parent (tx)` is the node, `utilities/oms/oms_pipeline.ex.c:182` |
| point receiver | `OPC_OBJTYPE_PTRX` (18) | the node | `op_topo_assoc (mac, IN, PTRX, i)`, `bridges/bridge_gw.ex.c:161` |
| the `channel` compound | compound attribute object | the transceiver | `op_ima_obj_attr_get (tx, "channel", &comp)`, 16 call sites in 8 files; `op_topo_parent (comp)` is the transmitter, `oms_pipeline.ex.c:181` |
| transmitter / receiver channel | `OPC_OBJTYPE_PTTXCH` (28) / `PTRXCH` (27) | **the compound**, not the transceiver | `op_topo_child (comp, PTTXCH, i)`: all nine `PTTXCH` child calls in the 555 sources pass the compound; `oms_pipeline.ex.c:180` walks back up |
| simplex / duplex link | `OPC_OBJTYPE_LKSIMP` (6) / `LKDUP` (7) | the subnet (here the top-level object) | `op_topo_assoc (tx, OUT, OPC_OBJMTYPE_LINK, 0)`, `tr_mac_op_v2.pr.c:2492` |

`ModuleKind::PtTx` / `PtRx` create the first two (still a module that runs a process, because this
product's transceiver pipeline is one), with `ModuleAttrs::channels` children under a `channel`
compound. `Network::add_link (name, LinkEnds, LinkAttrs)` creates the last: `LinkEnds{tx_a, rx_b}`
is simplex, all four is duplex. A link also carries packets unless `LinkAttrs::carry` is off: one
stream per direction from the transmitter's output 0 to the far receiver's input 0 with the link's
delay, owned by the link and **not** reported as a stream of either transceiver.

**Object meta types.** `OPC_OBJMTYPE_SITE/NODE/LINK/MODULE/QPS/XMIT/RECV/CONN/SUBNET/DEMAND/ALL`
(`kernel_include/p_obj_mtype_const.h:29-39`) are `ObjType::Meta*`, accepted wherever a type is
(`matches (actual, wanted)` in `types.hpp`). `MODULE` is every node-domain module -- processors,
queues and transceivers -- and `QPS` the processor and the queue. The header gives the names and
not the membership; both were a reading until 2026-12-22 and are **measured** now (below).

**What `op_topo_assoc (obj, direction, type)` answers** (`Network::associations`). Each row is one
the reference's code asks, with the site it was read from; each is asserted in
`process/tests/test_links.cpp`.

| from | direction | asked for | answer | read from |
|---|---|---|---|---|
| module | OUT / IN | `STRM`, `STATWIRE` | its streams / wires, objid order | as before |
| module | OUT | `PTTX`, `XMIT`, `QPS`, `MODULE`, `PROC`, `QUEUE` | the modules of that type at the far end of its out streams and wires, each once | `tr_mac_op_v2.pr.c:3074`, `:1694-1703` ("the built-in association ordering") |
| module | IN | `PTRX`, `RECV`, `MODULE`, ... | the same, inbound | `bridge_gw.ex.c:156`, `atm/ams_support_v2.ex.c:83-102` (which says a neighbour may be joined by statistic wires alone) |
| stream | OUT / IN | a module type | the module at its destination / source | `oms_tan.ex.c:134`, `:190`, `ams_support_v2.ex.c:243` |
| transmitter | OUT | `LINK`, `LKDUP`, `LKSIMP` | the link it feeds | `tr_mac_op_v2.pr.c:3077`, `ethernet/ethernet_mac_v2.pr.c:503`, `frelay/frms_topo_support.ex.c:310` |
| transmitter | OUT | `PTRX`, `RECV` | the receiver at the **far** end of its link | `fc/fc_supp.ex.c:2350-2355`, `tr_mac_op_v2.pr.c:1734` |
| receiver | IN | `LINK` | the link that feeds it | `bridge_gw.ex.c:164` |
| receiver | OUT | `QPS`, `PROC`, `QUEUE`, `MODULE`, `STRM` | its module, its stream | `tr_mac_op_v2.pr.c:1632`, `:1637`, `:2540`; `oms_tan.ex.c:121-130` |
| link | IN | `PTTX`, `XMIT` | its transmitters: one, or two on a duplex link | `atm/ams_atm_sw_v3.pr.c:922` (`!= 2`), `tr_mac_op_v2.pr.c:1684-1686` |
| link | OUT | `PTRX`, `RECV` | its receivers: one, or two | `ams_atm_sw_v3.pr.c:923`, `oms_tan.ex.c:108-117` |
| link | OUT / IN / THROUGH | `NDFIX` | duplex: both nodes in every direction; simplex: source IN, destination OUT | `tr_mac_op_v2.pr.c:2493-2498` ("two possible outbound associations for duplex links"), `ethernet/ethernet_notif_log_support.ex.c:775-776`, `rsvp/rsvp.pr.c:4805-4806` |
| node | OUT / IN | `LINK`, `LKDUP`, `LKSIMP` | its links; a simplex link only in its own direction | `isis/isis_gw.ex.c:141`, `fc_supp.ex.c:63`, `:80`, `ams_atm_sw_v3.pr.c:1116` |

`op_topo_connect (a, b, type, i)` in the reference's meaning (finding K26) is
`Network::connections`: the objects that are an OUT association of `a` and an IN association of
`b` - streams between two modules, and links between two **nodes**
(`tr_mac_op_v2.pr.c:1617`, `:1785-1791`, which asks one direction and then the other).

**Measured on the reference, 2026-12-22.** The rows above were read from what reference code
*expects*. A probe process was then run in the reference installation
(`~/netlab-oracles/opnet/ema/src/NLTRmk.em.c`, mode 0; its output is
`~/netlab-oracles/opnet/ema/refroot/tr-k43-k72/q-mode0.txt`): six nodes of one model -- a
processor `pa`, a queue `q`, a point transmitter and a point receiver, **two** streams from `pa`
to `q` and one back -- with a duplex link whose `a` end is the node created first, a duplex link
whose `a` end is the node created **later**, and a simplex link. Every module printed
`op_topo_assoc_count` and each `op_topo_assoc` for a list of directions and types.
`netlab_process_tests "[k43]"` rebuilds the same shape and asserts the printed lines.

| question | it was | measured | so |
|---|---|---|---|
| a duplex link's two transmitters (receivers, nodes): which is index 0 | a choice: the `a` end | **object-id order.** The link whose `a` end is `n3` answers `n2.pt_tx` then `n3.pt_tx` | changed |
| a neighbour joined by two streams | a choice: reported once | **once**: `pa OUT MODULE` is 1 with `pa OUT STRM` 2 | kept |
| a receiver asked `IN, PTTX` | a choice: nothing | **the transmitter at the far end of its link**, and the same object for `XMIT` and `MODULE` | changed |
| what `MODULE` takes in | a reading | processors, queues **and transceivers**: `q IN MODULE` is `pa` and `pt_rx` | kept |
| what `QPS` takes in | a reading | processors and queues, **no transceiver**: `q IN QPS` is `pa` alone | kept |
| a transmitter asked `OUT, MODULE` | read from `fc_supp.ex.c:2350` | the far receiver, and nothing else | kept |

**One difference is left.** For a pairing that cannot exist for the object -- a transmitter's
`IN` link, a transmitter's `OUT` transmitter or `OUT` QPS, a receiver's `IN` receiver or `IN`
QPS, a receiver's `OUT` link -- the reference's `op_topo_assoc_count` returns -2147483645 and
logs the recoverable error "Assoc. type (...) is not supported by ref. object". Ours returns 0.
No reference source read so far tests for that value.

**Attributes.** Counted over the 555 sources by `python3 sim/tools/opnet/census/topo_attrs.py`
(the association rows above by `topo_patterns.py` beside it): `op_ima_obj_attr_*` calls whose
object argument is named for a transceiver, channel or link (the classification is by variable name, so it is a
ranking and not a census).

| attribute | read (sites / files) | written | on | here |
|---|---|---|---|---|
| `name` | 19 / 9 | 0 | link, receiver, node | answered for every object (`Network::attr`) |
| `channel` | 16 / 8 | 0 | transmitter, receiver | the compound's objid |
| `data rate` | 13 / 10 | 3 | channel, link | the channel's and its module's are one value (`set_attr` keeps them in step, because this product's transceiver models read channel 0's rate off the module); the link's is `LinkAttrs::data_rate`, unwritten when 0 |
| `condition` | 12 / 10 | 2 | link, node | 1 unless `LinkAttrs::condition` is false. A link created with 0 carries nothing until recovered, and a link or node with a failure timeline answers a read during the run from the timeline at the reader's time (8.1c), and a node with none answers its own `condition`, 1 when it was given none (until 2026-12-29 that read failed, NotFound: found by the `node-link-fail` probe's twin); a write during the run that agrees with the object's state at that time is accepted and stores nothing, and any other is refused by name (the C shim's `condition_write_agrees`) |
| `channel count` | 3 / 2 | 0 | transmitter, receiver, link | written |
| `delay` | 3 / 2 | 3 | link | seconds. **A write after creation does not move the carrier's delay** |
| `Propagation Speed` | 3 / 2 | 0 | link model | not written |
| `transmitter b` (and `a`, `receiver a/b`) | 2 / 1 | 0 | link | `<node>.<module>`, which is what `atm/ams_atm_signaling.pr.c:412-415` searches for `pt_` |
| `txdel model` | 2 / 1 | 0 | link | not written |
| `packet formats` | 1 / 1 | 0 | link | `LinkAttrs::packet_formats`, unwritten when empty |
| `min frequency`, `bandwidth` | 6 / 2 each | 2 (`min frequency`) | radio channel | out of scope |

An attribute that is not written answers `KpError::NotFound`, which the reference's callers treat
as the error it is; none answers a default nobody stated.

**Not done, by name.**

* A link fails and recovers only through `Network::fail` / `recover` between runs (8.1c); a bus or
  a tap cannot be failed. What `rip.md`, `spec-eigrp.md` and `spec-ip-icmp.md` 25 say about link
  failure is about their own builders, which create no link object.
* A link registers no statistics (`point-to-point.throughput (bits/sec) -->` and the rest live on
  the link in the reference, `validation.md`).
* Nothing checks a link's `data rate` or `channel count` against its transceivers' (the reference's
  "link consistency"); only channel 0 has a rate at all.
* The wireless and frame-relay builders still join their transceivers with streams of their own
  and create no link object; `ethernet::EthBuilder` does so only when asked
  (`set_link_objects(true)`, 2026-12-25, for link failure, 8.1c). It is opt-in because it moves
  every object id after the first transceiver, and a module's random stream is keyed by its object
  id (`process/src/module.cpp`), so making it the default would move every stochastic Ethernet
  figure. The first attempt (2026-12-22, reverted, UNREPRODUCIBLE at 8f43e919) made it the default
  and failed two assertions of `tests/test_hub_nonmac.cpp`, a hub repeating 0 of 20 frames: that
  test's `add_drain` builds its transceivers as `Processor` modules, which `add_link` refuses as
  link ends, so those ports were never joined. Read from the code on 2026-12-25, not re-run; the
  opt-in mode leaves that test as it was. Also, and `registry::instantiate` - the graph
  `netlab run` uses - still refuses a node model that carries a transmitter or a receiver. The
  objects are reachable from `process::Network` and from `model::instantiate_device`, which no
  product code calls yet (`node-models.md` 2a, "What these figures measure").

### 8.1c A point-to-point link that fails and recovers (findings K150-K153; 2026-12-25)

`Network::fail(link, t)` and `Network::recover(link, t)` take a simplex or duplex link (a bus and a
tap are refused, `InvalidObject`). Three things follow.

* **The interrupt.** Every module whose `failure intrpts` / `recovery intrpts` is `network wide`
  gets `OPC_INTRPT_FAIL` / `RECOVER` at `t`, with the LINK as `op_intrpt_source()`: the reference's
  bridge compares the source with each port's `connected_link_objid` and ignores anything else
  (`bridges/bridge_dispatch_v2.pr.c:1049-1056`), and declares both modes `network wide`
  (`bridge_dispatch_v2.pr.m`). A `local only` module does not hear a link -- a link is no module's
  own object and no node's; that is our reading, the kernel being binary. The interrupts take
  priority 0, as a node's do.
* **The link holds the state, as a timeline fixed before the run.** The calls for one link must
  alternate starting from its `condition`, at strictly increasing times not before now, and are
  refused during a run (`KpError::Running`). Because the whole timeline exists before the run
  reads it, "is this link up at t" is a function of t alone: no partition or thread can see it
  change under it, and a link whose two ends are in different partitions needs nothing more.
* **A failed link carries nothing.** A packet sent on one of the link's carriers
  (`ProcessorModule::pk_send`, the stream `add_link` made) is delivered when the link is up at its
  send, a failure covering [t_fail, t_recover), whatever happens to the link while the packet is on
  it. Sent at the failure instant, or while down: lost. In flight at the failure, or arriving
  exactly at it: delivered. Sent at the recovery instant: delivered. The send still succeeds; the
  sender is not told. Finding K150, closed 2026-12-30: this is the reference's rule, measured by
  runs `l` and `m` of `sim/tools/opnet/probes/node-link-fail/` (until then ours wanted the link up
  for the whole of [send, send + delay] and lost a frame in flight). `eth_pt_tx` does not transmit
  a frame whose transmission would start on a down link (no busy statistic, no transmission time),
  as the reference's does not (`sim/docs/ethernet.md` 6c). `Network::link_drops(link)` counts what
  was lost, both directions, each counted by its sending module.

A link's `condition` read during the run answers the timeline at the reader's time
(`kp::op_ima_obj_attr_get`), and at the instant of a change as a node's does (below, K190 (3));
the reference's ATM models read it then (`atm/ams_atm_call_src_v3.pr.c:512`). `link_up` answers
the timeline from outside.

**A node** failed or recovered with `Network::fail(node, t)` keeps a `condition` timeline under
the same rules as a link's (alternating from its `condition`, strictly increasing, before the run),
and a read of its `condition` answers from it. **At the instant of a change the read answers what the reference's answers** (finding K190 (3), closed 2027-01-01, measured on every run of the `node-link-fail` probe): the reference runs the change's failure or recovery interrupts inside the writer's `op_ima_obj_attr_set`, interrupting before it disables and after it enables, so every FAILURE and RECOVERY line of the probe prints the object enabled, and the writer's read just before its write prints the old value. Ours answers a module the change's interrupt goes to from its own progress through the instant (`ProcessorModule::condition_seen`): the old value before its interrupt, enabled inside it, the new value after it; and the writer the old value before its write and the new one after. A module the change's interrupt does not go to reads the timeline -- in the reference it would read the old value before the write and the new one after it, an order ours does not have (K190 (1)). Every answer depends only on the reading module's own state and the fixed timeline, so it is the same in every partition and thread. **The writer takes no interrupt for its own write** (K190 (2), closed the same day): the reference cannot run the writer's own interrupt inside the writer's invocation and reports "Process is already within an invocation" in its place, once per write that changed the object (run.txt :362-372); ours drops the writer's own interrupt when it comes and reports "`<module>`: fail interrupt not executed: the process is already within an invocation (its own write of the condition)" (or `recover`). Its interrupts are otherwise what they were: every module of
the node with `local only` or `network wide`, and every `network wide` module elsewhere, with the
node as the source. It fails none of its links, as the reference's kernel does not: a node's
`condition` alone is the node's.

**A failed node takes no packet** (finding K152, the part the reference's source settles). Each of
this product's receiver models asks `Network::node_outage_within(node, first bit, last bit)` of its
own node: the first instant of the reception at which the node is disabled, and the instant it is
enabled again if that is within the reception too, from the same timeline and the same half-open rule as a link's
([t_fail, t_recover); a reception ending at the failure instant overlaps it, one starting at the
recovery instant does not). `node_up_throughout` is its negation. The reference's kernel puts the
answer on the packet as `OPC_TDA_*_ND_FAIL` and its pipeline stages act on it: `dpt_ecc` and
`dbu_ecc` refuse the packet (`pipeline_stages/dpt_ecc.ps.c:31-33`, "received when the node was
disabled"; `dbu_ecc.ps.c:31-34`, "disabled during reception"), and the radio power stages make a
valid packet noise so the receiver never locks on to it (`dra_power.ps.c:49-58`,
`wlan_power.ps.c:144-149`). Ours does the same in each receiver: `eth_pt_rx`, the coax bus medium
and the radio receiver (`sim/docs/ethernet.md` 6d, `sim/docs/wireless.md` 3.1). The kernel's own
carrier does not ask: a process model of a test's or a user's that receives off a link decides for
itself, as a reference model's pipeline stage would. The error stages
do not read the flag in the reference and do not here: a refused frame's bit errors are still
drawn, so no random stream moves. A node whose `condition` is disabled when the run starts and
which has no timeline is given a constant one then, so that no receiver reads the attribute store
during the run; a node's timeline, like a link's, cannot change during a run, so every answer is
the same in every partition and thread.

**A disabled node's modules take no interrupt** (finding K154, closed 2026-12-30, measured by run
`k` of `sim/tools/opnet/probes/node-link-fail/`; a node disabled from the start by runs `d` and
`r`, 2026-12-31). While a node is disabled -- its `condition` timeline turned it off at an instant
of the run, or it was 0 before the run -- an interrupt for one of its modules is consumed and not
delivered, and none is deferred
to the recovery: self, remote and forced remote interrupts, statistic wires, regular interrupts,
another object's failure or recovery (a link's included), and stream arrivals. A stream arrival
waits in its input stream with no interrupt, so after the recovery the module finds it there --
the next arrival's `op_pk_get` takes it first, and `ip/ip_dispatch.pr.c:8961-8969` flushes such
streams at a recovery. A statistic wire's level is kept as a masked one's is; the regular sequence
goes on. Two interrupts are delivered: the node's own failure interrupt at the failure instant,
which the reference delivers before it disables the node (finding K190), and its recovery
interrupt, when it is enabled again. For the same reason what the node's modules deliver to each
other synchronously from inside their own failure interrupt -- a forced remote interrupt or a
forced stream, and what that delivery delivers in turn -- is delivered: IP relays the node's
failure to its clients that way (`IpDispatch::handle_fail_rec`). The check is
`ProcessorModule::node_withholds`, made in the module's event handler and in every synchronous
delivery (`deliver_now`), and only for a module whose node has a timeline; `failing_node_` carries
"inside this node's failure interrupt" down a chain of synchronous deliveries. **A node disabled
from the start** -- its `condition` 0 before the run, no failure posted -- takes nothing either,
its begin-simulation interrupt included (`Network::node_down_at`). Measured by run `d`
(`run-dr.txt`): no module of s1 is invoked once in 6 s, not for begsim, not for a remote or a
forced remote interrupt, not for three frames, and the reference reports nothing. When it is
enabled (run `r`, at 2 s), its recovery interrupt is its modules' FIRST invocation, so it runs
their initial state then; what follows from that follows from the clock, not from a special case:
a self interrupt INIT schedules for an earlier time is refused as a time in the past (the reference
raises "Cannot schedule event for past time" for each, ours reports "interrupt scheduled in the
past"), and `op_pk_send_delayed` counts from the enable. That is a module that takes recovery
interrupts, as every module of the probe's process did (failure and recovery interrupts network
wide); a module that takes none is first invoked by its next interrupt after the enable and runs its
initial state then: `ethernet_mac_v2` (`recovery intrpts` "disabled" in the settings of
`ethernet/ethernet_mac_v2.pr.m`, and in ours, `sim/modules/ethernet/src/mac.cpp`) runs INIT at the
next frame or statistic wire that reaches it (the reference's setting read, not run; ours pinned by
`netlab_device_coverage_tests "[w53]"`, a station enabled at 2 s whose MAC first runs when a frame's
first bit reaches it at 2.001001 s). A withheld begsim still starts the regular
sequence it would have started (not measured, ours). Until 2026-12-31 such a node kept its
interrupts, a choice made unmeasured because IS-IS's "node failed at the IS-IS start time" reads as
the kernel interrupting one: it does not, and that IS-IS path is not reached on the reference's
kernel. Nothing in this product creates an object during the run (`Network::add_node` and the
others refuse once it has started), so "created disabled mid-run" does not arise. **A transceiver is
exempt**, by its kind or by its process model (`ProcessModelRegistry::mark_kernel_transceiver`:
`eth_pt_tx`, `eth_pt_rx`, `eth_bus_tx`, `eth_bus_rx`, `wlan_radio_tx`, `wlan_radio_rx`, which
stand for kernel transceivers and may run in a processor module; which modules are exempt is
settled at the start of the run, after the start hooks that make radio and bus transceivers):
the reference's has no process -- its pipeline is the kernel's -- and ours refuses what arrives
during an outage itself (K152), so withholding its interrupts would leave in its stream a
frame the reference never holds. **Not measured, and ours:** end-simulation interrupts and
scheduled procedure calls (`op_intrpt_schedule_call`) are delivered to a disabled node's modules;
the probe has no node disabled at the end, and no procedure call during an outage. At the failure instant itself everything but the node's own failure interrupt is
withheld, also an interrupt scheduled for that instant before the write in the reference's order;
the reference, which disables the node inside the write (K190), would still deliver one that runs
before the write.

For a node or a link, a call that changes nothing (recovering what is up, failing what is down) is
refused, `InvalidArgument` -- a choice of this API's. From a table the same write is taken as
changing nothing and posts nothing, which is what the reference's kernel does (finding K153, closed
2026-12-30 by run `c` of the `node-link-fail` probe); it is not refused.

**The Failure Recovery node drives both** (finding K151, closed for such runs). The reference's
`oms_failrec` fails a node's attached links with it by its `Node Failure Mode`
(`oms_failrec_support.ex.c:547-594`), counting node and link failures of a link apart
(`:599-707`). Its schedules are attribute values known before the run (`:410`), so a network
initialisation (`refport/src/refport_failrec.cpp`) reads them before the run by the reference's
own procedures and carries them out on paper (`refport/src/failrec_prerun.c`), posting each change
of state with `fail` / `recover`; a write that changes nothing is not posted (finding K153). The
reference's process then runs as it always has and writes each `condition` at its time. That
write agrees with the timeline, so `kp::condition_write_agrees` answers yes and the C shim accepts
it without storing anything; a write that does not agree is refused by name, so the translation
and the reference's own execution are checked against each other on every run. Refused by name
before the run: one object changed twice at one instant (the timeline's times strictly increase),
and an object the timeline cannot hold (a bus, a tap, a mobile or satellite node).

**A table the network does not give: no deviation (since 2026-12-28).** In the reference both of
the node's configuration compounds always exist, empty by default, and `oms_failrec.pr.c:148-152`
relies on it: it reads them into temporaries it never initialises (`:114-115`). Until 2026-12-28 a
compound the network did not give was absent here, the read failed, and stack contents went to
`oms_failrec_info_record_init`; in about one address layout in ten they named a live object whose
children were read as rows (`sim/docs/node-models.md`, "Both compounds always exist"). Its
compound declarer now creates both, empty, before the first begin-simulation interrupt, which is
what the reference does. Test: `netlab_refport_tests "[oms_failrec]"`, "oms_failrec's two compounds
exist".

Measured: `netlab_process_tests "[links][failure]"` and `netlab_ethernet_tests "[link-failure]"`;
the figures are in `sim/docs/ethernet.md`, section 6c. A node's outage at its receivers:
`netlab_process_tests "[k152]"`, `netlab_ethernet_tests "[k152]"`, `netlab_wireless_tests "[k152]"`,
`netlab_netmodel_tests "[k152]"` and `netlab_device_coverage_tests "[k152]"`.

### 8.1a Bus links, taps and bus transceivers (finding K88, 2026-12-22; measured 2026-12-23)

Section 8.1 refused these by name; they are created now, beside the point-to-point family and
in the same shape. `ModuleKind::BuTx` / `BuRx` make `OPC_OBJTYPE_BUTX` (19) / `BURX` (20) modules
with `BUTXCH` (30) / `BURXCH` (29) channels under a `channel` compound;
`Network::add_bus (name, BusAttrs)` makes an `LKBUS` (8) and `Network::add_tap (name, bus,
TapEnds{tx, rx})` an `LKTAP` (9), either end of a tap optional (a receive-only tap is a
listener). `Network::make_bus_transceiver` turns an existing processor into a bus transceiver,
for a builder that must not move object ids: `ethernet::EthBuilder` registers a bus per
`add_bus` and a tap per `add_coax_station` from a `Network::before_start` hook, so the new
objects take ids after every module and no module's random stream (keyed by its object id)
moves. A stream between a tapped transceiver and its bus's `BusAttrs::medium` is the bus's
carrier and, like a point link's, is not reported as a stream association of either end.
`op_ima_obj_command (channel or transceiver, "abort")` reaches the transceiver whose process
model declares the command in `FsmDef::commands`; `eth_bus_tx` declares `abort`.

**How much reference code names them.** `python3 sim/tools/opnet/census/bus_calls.py
[--generated ~/netlab-oracles/opnet/generated-pr] [--sites]`, run 2026-12-22 on this branch:

| over | `op_topo_*` calls naming a bus type | other uses (comparisons, case labels) | attribute and command calls on a bus-typed variable | devices naming a model that names one |
|---|---|---|---|---|
| the 555 sources | **16** in 5 files | 13 in 6 files | 0 | 269 of 401 (`tpal_v3` 214, `ospf_v2` 148, `isis` 145, `bridge_dispatch_v2` 57) |
| the 175 generated models | **16** in 8 files | 0 | 3, all in `eth_mac_v2` (`channel`, `data rate`, `abort`) | 276 with those added (`eth_mac_v2` 24, `docsis_cmts` 4, `docsis_cm` 3, five `ovis_anim_*` 1 each) |

A type passed through a variable is not seen, so every figure is a lower bound.

**The object model.** Extraction line numbers (`~/opnet_std/std/`), or the op_mko output
(`~/netlab-oracles/opnet/generated-pr/`) where it says "generated".

| object | parent | reached by | read from |
|---|---|---|---|
| bus transmitter `BUTX` | the node | `op_topo_assoc (mac, OUT, BUTX, 0)`; `op_topo_child (node, BUTX, i)` | `ethcoax/eth_mac_v2.pr.c:758` (generated), `bridges/bridge_dispatch_v2.pr.c:1906-1918`, `ip/ip_auto_addr_sup_v4.ex.c:1868-1874` |
| bus receiver `BURX` | the node | `op_topo_child (node, BURX, i)` | `ip/ip_auto_addr_sup_v4.ex.c:1883-1889` |
| transmitter channel `BUTXCH` | the `channel` compound | `op_ima_obj_attr_get (tx, "channel", &comp)`, `op_topo_child (comp, BUTXCH, 0)`, then its `data rate` | `ethcoax/eth_mac_v2.pr.c:768-784` (generated) |
| receiver channel `BURXCH` | the `channel` compound | nothing in the sources asks | **measured** (`NLBU CHAN`) |
| bus `LKBUS` | the subnet that holds it (here the one top-level subnet) | `op_topo_assoc (tx, OUT, LKBUS, 0)` | `docsis/docsis_support.ex.c:338-342`; `docsis_cm.pr.c:225` (generated). The parent **measured**: `seg`, the subnet the probe built it in |
| tap `LKTAP` | the subnet that holds it | `op_topo_assoc_count (tx, OUT, LKTAP)`; `(rx, IN, LKTAP)` | `bridges/bridge_dispatch_v2.pr.c:1933`, `bridges/bridge_gw.ex.c:145`, `:170`. The parent **measured**, as the bus's |

| question | answer here | from |
|---|---|---|
| a MAC's bus transmitter | its out stream's far end, `BUTX`, `XMIT` | `eth_mac_v2.pr.c:758` (generated) |
| a stream's bus transmitter | its destination | `docsis/docsis_support.ex.c:329-334` |
| a transmitter's tap / bus (OUT) | its tap / the tap's bus; for `LINK`, the bus alone | `bridge_dispatch_v2.pr.c:1933`, `docsis_support.ex.c:338`; `LINK` measured |
| a transmitter's receivers (OUT, `BURX` / `RECV` / `MODULE`) | every receiver tapped onto its bus, its own included, object order; none of the statistic wires it sources | **measured** |
| a receiver's transmitters (IN, `BUTX` / `XMIT` / `MODULE`) | every transmitter tapped onto its bus, object order | **measured** |
| a receiver's tap (IN) | its tap | `bridge_gw.ex.c:170` |
| a receiver's bus (IN) | the tap's bus | **measured** |
| `op_topo_connect (tx, bus, LKTAP)` / `(bus, rx, LKTAP)` | the tap | `ip/ip_auto_addr_sup_v4.ex.c:1877`, `:1892` |
| a node's links (OUT / IN, `LINK` meta type) | its buses and **not** its taps: OUT if it transmits onto one, IN if it listens | `ip_auto_addr_sup_v4.ex.c:4876-4899` ("finds all types of links except taps"), `:1971`; measured |
| a node's nodes (OUT / IN, `NDFIX`) | the other nodes with a receiver on a bus it transmits onto (OUT) / with a transmitter on a bus it listens to (IN), object order | **measured** |
| anything a node answers THROUGH | nothing | **measured** |
| `op_topo_connect (node_a, node_b, LINK)` | the bus, from a node that transmits onto it to one that listens | `ip_auto_addr_sup_v4.ex.c:4323` |
| a bus's own ends (transceivers, nodes, taps) | transmitting ends IN, receiving ends OUT, object order | **measured** |
| a bus THROUGH | its taps in object order, then their nodes in tap order; no transceiver | **measured** |
| a tap's ends | its receiver OUT and its transmitter IN; the bus IN always and OUT only if the tap has a transmitter | **measured** |

`process/tests/test_bus_objects.cpp` asserts every row. `bridges/bridge_gw.ex.c:139-145` deserves
a note: for a tap-connected port it asks a transmitter found as `OUT, PTTX` -- a point
transmitter -- for `OUT, LKTAP`, so read as written it finds no bus transmitter at all; that walk
is the fallback after `bridge_dispatch_v2.pr.c:1906` found none directly, and no ported model
reaches it.

**One partition per bus.** A bus and every transceiver tapped onto it are in one partition:
`add_tap` answers `KpError::CrossPartition` for a node in another. The product's bus medium
exchanges zero-delay events with its taps, which `Network::add_stream` already refuses across
partitions; until this section a coax station built in another partition from its bus was
silently left with no stream to the medium, because `EthBuilder` ignored that refusal and the
medium's own check never saw the stream. The tap refusal now ends `run_until` before anything
runs. Asserted by `model/tests/test_eth_coax_mac.cpp`; determinism of the walk and the carriage
at 1 and 2 partitions, 1/2/4/8 threads, by `test_bus_objects.cpp` `[determinism]`.

**The probe, run once (2026-12-23).** `sim/tools/opnet/probes/k88-k89-bus/NLBUmk.em.c` built
three `ethcoax_station_adv` nodes in a subnet `seg`, every module given the probe's process, on
one `eth_coax` bus: s1's tap made first, then s0's, then s2's with a receiver only. Each module
printed `op_topo_parent` of itself, its channels and the link objects; `op_topo_assoc_count`
and every `op_topo_assoc` for OUT, IN and THROUGH against fifteen object types; and
`op_topo_connect` for the ordered pairs. Its output is `run.txt` beside it, and what it created
in `C:\Users\Docker\op_models` and the compiler's temporary directory, all removed by name, is
`created.txt`; the installation's file count was the same before and after. Every row above
marked "measured" is a line of that output, and `test_bus_objects.cpp` `[k88-probe]` builds the
same network here and asserts each answer -- 26 of its 99 assertions failed on the associations
as they stood, which were the readings this section published on 2026-12-22. The run also
answered finding K89 (`reference-findings.md`).

**Not done, by name.** A bus registers no statistics of its own, cannot be failed, and its
`condition` is stored and not acted on, as for point links. `op_topo_object
(OPC_OBJTYPE_BUTXCH, i)`, which five generated `ovis_anim_*` models call, is not tested here.
Unlike the reference, measured and not followed, none reached by a ported model: (1) an
association type an object does not support -- a bus asked for `MODULE` or `STRM`, a tap for
`NDFIX` or `LKTAP`, `op_topo_connect (tx, bus, LINK)` -- is a recoverable error answering
-2147483645 there and an empty answer here; (2) a module's THROUGH there is its OUT set in reverse
(the MAC: `bus_tx0`, `eth_mac_intf`, `defer`), here the union of IN and OUT; (3) the statistic
wires a bus receiver feeds come, here, from the bus medium (`eth_bus_medium`, which computes the
carrier per tap), so a MAC's or a deference process's IN set holds the medium where the
reference's holds `bus_rx0`. A device document's bus transceivers are built since 2026-12-23
(`model/src/coverage.cpp`, `transceiver_model`; `sim/docs/node-models.md`).

### 8.1b Radio transceivers, their channels, receiver groups and transmission data (finding K110, 2026-12-23)

`ModuleKind::RaTx` / `RaRx` make `OPC_OBJTYPE_RATX` (21) / `RARX` (22) modules with `RATXCH` /
`RARXCH` channels under a `channel` compound -- the same shape as the point and bus families,
read off the reference's own WLAN MAC as op_mko generates it (`wireless_lan/wlan_mac.pr.c:1487`
`op_topo_assoc (my_objid, OUT, RATX, 0)`, `:1496-1509` the `channel` compound and
`op_topo_child (comp, RATXCH, 0)`, `:1521-1547` the receiver's). `Network::make_radio_transceiver`
turns an existing processor into one, as `make_bus_transceiver` does for a bus. The radio medium
(`wireless::WirelessShared`) does that for every radio it has registered from a `before_start`
hook it adds when it is installed, so the channel objects take ids after every module and no
module's random stream moves; it then writes the registration's `power` (W), `bandwidth` (kHz),
`min frequency` (MHz) and `data rate` (bit/s) onto each channel -- the reference's units, which
its MAC writes as `bandwidth_mhz * 1000.0` and a frequency in MHz (`:1760-1765`).

**A write reaches the pipeline.** `Network::on_attr_set` tells the medium of every attribute
write; one of those four on a channel it owns rewrites the registration the pipeline stages read,
so a model that sets its transmitter's power at its initialisation, as the reference's MAC does
(`:1510`), transmits with it. `wireless/tests/test_radio_objects.cpp` asserts twice the power is
twice the received power.

**Receiver groups.** `kp::op_radio_txch_rxgroup_get (txch)` / `_set (txch, rxchs)` answer through
`Network::radio_service()`, an interface process declares and the medium installs (process does
not depend on any medium). The group is the one the `rxgroup` stage computed, cached per
transmitter channel until the medium recomputes its groups; `_set` replaces it until then. The
reference's caller reads it, prunes it and sets it back (`wireless_lan/wlan_support.ex.c:695-804`);
the C shim's array is the caller's, freed with `op_prg_mem_free`, as there.

**Transmission data.** `packet::Attrs::tda` holds the reference's transmission data attributes by
their `OPC_TDA_RA_*` index (`kernel_include/p_td_const.h:83-155`), and the radio receiver fills it
when it hands a reception up -- what the reference's kernel leaves on a delivered packet.
`kp::op_td_get_dbl` / `_int` read it (`wlan_support.ex.c:1153` reads `OPC_TDA_RA_TX_CH_OBJID` off a
beacon), `op_td_set_*` write it. Not set, because this medium has no value for them: latitude and
longitude, geocentric positions, antenna patterns and pointing, modulation and spreading-code
objects, node failure times; a read of one answers `NotFound`, and the C shim aborts naming the
index.

**How much reference code names them.** `python3 sim/tools/opnet/census/radio_calls.py
--generated ~/netlab-oracles/opnet/generated-pr`, run 2026-12-23:

| over | `op_topo_*` calls naming a radio type | other uses | radio KP calls | 
|---|---|---|---|
| the 555 sources | **17** in 4 files (`umts_support.ex.c` 9, `wimax_phy_support.ex.c` 6, `bridge_dispatch_v2.pr.c` 1, `tpal_v3.pr.c` 1) | 15 in 4 files | 17 in 5 files: `op_td_get_int` 12 (`oms_bgutil.ex.c` 4, `wimax_phy*_support.ex.c` 8), `op_td_get_dbl` 1, `op_radio_antenna_point_info_get` 2, `op_radio_txch_rxgroup_get` / `_set` 1 each (`wlan_support.ex.c`) |
| the 175 generated models | **98** in 19 files (`umts_node_b` 32, `umts_gmm` 21, `receiver_group_config` 12, `tdma_mac` 8, `wlan_mac` 6, `wlan_mac_hcf` 6, ...) | 8 in 5 files | 10 in 5 files: `op_radio_txch_rxch_add` 3, `op_radio_txch_rxgroup_compute` 1, `_get` 1, `_set` 1 (`receiver_group_config`), `op_radio_antenna_point_info_get` 2, `op_td_get_dbl` 2 |

Devices naming a model that names one: 281 of 401 (`tpal_v3` 214 and `bridge_dispatch_v2` 57 for
a single `RATX` count or walk each; then `umts_node_b` 11, `tdma_mac` 8, `wimax_mac` 8, `wlan_mac`
1). Still refused by name: `op_radio_antenna_point_info_get`. `op_radio_txch_rxch_add` and
`op_radio_txch_rxgroup_compute` are not declared in this product's `opnet.h` at all; their one
caller, `receiver_group_config`, is not ported.

### 8.1d Demand objects (2026-12-28)

`Network::add_demand (name, kind, src, dst, DemandAttrs)` makes a traffic demand from node `src`
to node `dst`. `kind` is `ObjType::DemandConn` or `DemandFlow`, which are `OPC_OBJTYPE_DEMAND_CONN`
(11) and `_FLOW` (12). A demand is an object under the top-level object, as a link is. It has no
module, no kernel object and no partition. It is topology that every partition reads, so it joins
nodes of different partitions freely. `DemandAttrs::technology` becomes the `technology`
attribute ("ATM SPVx", "ATM PVx"; `atm/atm_spvx_conf.pr.c:5619-5626` tells the two apart by it),
and `DemandAttrs::attrs` are written as given. Compounds go on with `add_compound`, as on any
object, and the SPVx demand's `Ingress Parameters` is one (`:4114-4120`).
`Network::demand (id)` answers the two ends.

What the reference's sources ask of one, and what this answers. Every row is a reading of the
cited sites, and none is a measurement on the reference's kernel:

| asked | answer | read from |
|---|---|---|
| `op_topo_object (DEMAND_CONN / _FLOW, i)`, `_count` | the demands of that kind, in creation order | `atm/atm_spvx_conf.pr.c:5618`, `atm/ams_atm_global_support.ex.c:382`, `frelay/fr_pvc_conf.pr.c:351` |
| demand `OUT NDFIX` | its source node | `atm/atm_spvx_conf.pr.c:4061`, `ip/ip_support.ex.c:1542`, `applications/app_demand.pr.c:222` |
| demand `IN NDFIX` | its destination node | `atm/atm_spvx_conf.pr.c:4070`, `ip/ip_support.ex.c:1543`, `applications/app_demand.pr.c:223` |
| node `OUT DEMAND_*` | the demands of that kind it is the source of | `applications/app_demand.pr.c:114-120`, `ip/ip_icmp.pr.c:346-366` |
| node `IN DEMAND_*` | the demands of that kind it is the destination of | `applications/app_demand.pr.c:169-174`, `ip/ip_dispatch.pr.c:2708` |
| `THROUGH` either way | the union, source side first | no source asks it |

Not settled by any source: the order among several demands of one node. Here it is object-id
order. No source depends on it, since each walks them all. A node's demands are not links:
`MTYPE_LINK` from a node still answers its links alone.

Refused: a kind that is not a demand, an end that is not a node, `src == dst`, an empty name, a
name a demand of the same kind already has, and anything once the run has started. A refusal
leaves nothing behind.

**How much reference code names them.** `grep -rl` over the 2026-12-24 extraction finds
`OPC_OBJTYPE_DEMAND_CONN` in 8 files (19 uses) and `OPC_OBJTYPE_DEMAND_FLOW` in 7 (18 uses).
`OPC_OBJMTYPE_DEMAND` is in none. Their first users here are the ATM SPVC models
(`atm_spvx_conf`, `oms_atm_spvx_conf`), whose port is on its own branch. The call control's spawn
of `ams_basetraf` (`atm/ams_atm_call_control.pr.c:376-379`) turns on as soon as a node has a
demand.

`sim/modules/process/tests/test_demand_objects.cpp` asserts every row of the table, the refusals, and reads of
attributes and compounds through the KP. It also runs a determinism walk: every node of eight walks
its demands from its own invocation, and the walk and the event log are identical at
(partitions, threads) (1,1), (1,2), (2,4) and (4,8).

### 8.2 Pointer attributes in the process registry, and what one partition may touch of another (findings K49, K50; 2026-12-22)

The reference's registry (`utilities/oms/oms_pr.ex.c`) carries `OMSC_PR_POINTER`: a process
publishes an address and another reads it and dereferences it. Counted by
`python3 sim/tools/opnet/census/pr_pointer_triples.py`, `pr_pointer_scope.py` and
`pr_pointer_devices.py` over the 555 sources:

| | |
|---|---|
| `OMSC_PR_POINTER` / `OMSC_PR_ADDRESS` triples in calls | **116** in 50 files; 7 further occurrences are `oms_pr.ex.c`'s own implementation |
| sets | **48**, in 26 files, every one a `.pr.c` |
| gets | **68**, in 37 files (24 `.pr.c`, 13 `.ex.c`) |
| as an `oms_pr_process_discover` filter | **0** |
| what a set stores | 30 pointers to a heap structure, list or table; 9 addresses of a variable or field the publisher owns (`&module_data`, `ip/ip_dispatch.pr.c:766`); 8 opaque handles from a support package (`oms_aa_handle`); 1 function pointer (`cspf_rte_compute`, `ospf/ospf_v2.pr.c:2968`) |
| most read | `"module data"` 16 gets of 1 set, `"routing information"` 8 of 7, `"ip route table"` 6 of 1 |
| devices | 37 process models carry a triple; **289 of the 401** library devices name at least one (`ip_dispatch` 213, `tcp_manager_v3` 203, `rsvp` 180, `ip_arp_v4` 173, `rip_v3` 171) |

**Who reads whose.** Of the 68 gets, read from the discovery that precedes each:

* **49** follow a discovery filtered on a node, which is the caller's own in every one read
  (`rip/rip_v3.pr.c:3534-3553`, `"node objid", own_node_objid`). The variable's name was read, not
  every caller of every function, so this is "own node unless shown otherwise".
* **11** take a handle the file did not discover (`ip/ip_cmn_rte_table.ex.c:3328-3386` reads the
  routing protocols' records IP found on its own node).
* **8 cross nodes by construction**, in 6 files: `ip/ip_auto_addr_sup_v4.ex.c:1142` and `:2223`
  (every IP module in the network, no node filter), `wimax/wimax_mobility_support.ex.c:359` (every
  base station), `atm/ams_atm_sw_v3.pr.c:4059` and `pnni/pnni_rte_support.ex.c:460` (a
  neighbour's `atm_state`), `atm/ams_atm_support_v3.ex.c:1361` and `:1390` (the node of an arbitrary
  module), `utilities/oms/oms_load_balancer.ex.c:969` (the node an IP address resolves to).

**The rule.** A pointer attribute is stored as the address and nothing else
(`ProcessRegistry::Entry::pointers`), apart from the scalar attributes: it is never compared,
ordered, matched by `discover` or printed, because its value differs from run to run and nothing
that reaches a result may depend on it. `oms::oms_pr_pointer_set` and `oms_pr_pointer_get` require
**the caller and the record's node to be in the same partition**, and answer
`KpError::CrossPartition` otherwise; the C procedures abort naming themselves. A node's modules
are always in one partition, so the 60 same-node uses work under every partitioning. The 8
cross-node ones work when the two nodes are placed together - where the kernel already runs them
one after the other in a fixed order - and are refused when they are not, because two threads
reading and writing one object with nothing ordering them have no deterministic answer to give.
A refusal is an abort, never a different result.

**Two more refusals on the same ground (K50).** The registry is not the only way reference code
reaches another node's memory:

* `op_ima_obj_attr_set` on an object whose node is in another partition is refused
  (`tr/tr_addr_resolve_sup.ex.c:304` writes `"Ring ID"` on every MAC of a ring from whichever
  station registers first). An object under no node - a link - is not covered.
* A **read** of another partition's object is allowed exactly when nothing writes that object
  during the run. The value was then fixed when the network was built, every partition reads the
  same one in whatever order, and the reference's topology discovery depends on it on every
  device. A read and a run-time write of one object exclude each other for the whole run, in
  whichever order they come (`Network::note_foreign_read`, `Network::note_runtime_write`): the
  read aborts with `op_ima_obj_attr_get (object of another partition, written during the run)`,
  the write with `op_ima_obj_attr_set (object another partition has read during the run)`, and a
  native process's `kp::op_ima_obj_attr_set` answers `KpError::CrossPartition`. Refusing by
  order instead - "a read after a write" only - would have let the read win a race against a
  write the other thread had not yet made, which is the partition-dependent answer this rule
  exists to prevent. Under one partition both orders are allowed, as in the reference.
* `RefModel::network_wide_state` marks a ported model that keeps network-wide state in file-scope
  C variables. Such a model may be placed in one partition of a network; with modules of it in two,
  the first to run refuses in the model's name, decided from the network as built. The mark is
  not written by hand: it is what the audit of section 8.3 finds, a model with no row in the
  generated table does not compile, and a model is charged with what the children it creates by
  name reach. Four models are marked today: `tr_mac_op_v2`, its child `tr_llc_interface_v2`,
  `oms_resource_manager` and `oms_simple_cpu`.

**A pointer this product's own MAC does not publish (finding W53, 2026-12-31).** The reference's
Ethernet MAC publishes `"auto address handle"`, the pool every MAC resolves its address in, and a
reference model above a MAC reads it (`rpg_dispatcher.pr.c:593`). Our MAC keeps its addresses in
its own table, so the shim's `oms_pr_attr_get` answers that one name on a `mac` record that lacks
it with a pool built from the registry at the instant it is asked: every `mac` record's published
`"address"`, in order, switch ports marked invalid destinations
(`sim/modules/refport/src/ref_ip_support.cpp`, `native_mac_address_pool`). It is not refreshed,
and it is read across the whole network - allowed only because its one reader, the RPG, is
refused in a second partition; the rule above is what a second reader would need.

**The restriction is lifted: the pool is frozen before the run (2027-01-01, branch
`sim/mac-pool-frozen`).** Reading the registry at the instant of the question was not the
reference's answer, only ours, and it was the reason for the restriction: the RPG asks in its
third wave, a MAC of another partition publishes `"address"` in its second, and nothing orders two
partitions within one instant. Measured before the change: an RPG station in partition 0 sending to
a library station in partition 1 sent nothing and ended its run in rpg_mgr's words ("Error:
Non-existing MAC address is provided as the destination address, ..."), at 1, 2 and 4 threads, in
3 of 3 runs (GCC 15.2 Release, `3b5fc09a`), where in the one-partition run 467 frames reach the station in 1 s (`netlab_device_coverage_tests
"[w53][determinism]"`). The pool is now the network's "MAC Addresses" table
(`MacAddressTable`, `sim/modules/process/include/netlab/process/process.hpp`):
network initialisations fill it (`register_mac_addresses` in
`sim/modules/ethernet/src/mac.cpp`, which registers every `ethernet_mac_v2` with the address pool
from the network as built, resolves it and enters what it resolved, and since 2027-01-02
`register_wlan_mac_addresses` in `sim/modules/wireless/src/builder.cpp`, which enters every
native `wlan_mac`, finding K221), `Network::run_until` freezes
it after the last network initialisation and before the first begin-simulation interrupt, and the
shim builds the reference's descriptor from it. Every partition reads one content in any order,
so a reader in one partition may ask about a MAC of another. The RPG models stay confined to one
partition for their own C state (section 8.3), not for the pool. What the table does not hold is
the reference's own MACs' addresses, which they resolve in the reference's package during the run:
finding K227.

### 8.3 The reference's static state: the audit, and what happens to it between networks (finding K50; 2026-12-22)

**The audit.** `python3 sim/tools/opnet/ref_state_audit.py` compiles every file under
`sim/modules/refport/ref/src` and reads the objects rather than the C: `nm` lists every object in
a writable data section - file-scope variables and function statics alike - and the relocations
of each function say which functions and objects it names, so which ported model reaches which
object is the closure of that over all the files. What an object *holds* is a judgement and is
declared, one row per object, in `sim/tools/opnet/ref_state_kinds.tsv`; the script fails for an
object with no row, so a newly ported file cannot join the build unclassified. The full table,
one row per object with file, line, declaration, section, size, kind, the two observability
answers and the models that reach it, is the committed `sim/tools/opnet/ref_state_audit.tsv`, and
the ctest entry `netlab_refport_state_audit` fails when it is not what the script prints.

Counted by that script on 2026-12-22 (host `cc`, GCC 15.2.0, no optimiser, no sanitizer), after
both component tiers' files and the token-ring LLC interface joined the build: **287 objects in 37
of the 50 files**, 145 at file scope and 142 function statics. (The first count, over 26 files,
was 137 objects, 82 and 55.)

| kind | objects | what it is | a second `Network` in the process saw it | a second partition sees it |
|---|---|---|---|---|
| `network` | 51 | state about the simulated network: a table of rings, an address pool, a counter that hands out identifiers | yes | **yes** - unordered reads and writes |
| `config` | 50 | a value read once from the scenario and kept: a simulation attribute, a model name, a parsed file | yes - the first network's value | no - one value |
| `handle` | 135 | a once-flag, or a handle to a pool, category or log the kernel shim hands out | yes - stale | only as a race on the flag |
| `constant` | 46 | written while a package initialises, with values that do not depend on the network | no | no |
| `lock` | 3 | the reference's own spinlock | no | yes, on purpose |
| `guarded` | 2 | `network` state reached only through procedures of ours that refuse it | yes | **refused by name** once it has been written during the run and used from two partitions |

`guarded` exists for one table today: the higher-layer protocol table of
`ip_higher_layer_proto_reg_sup.ex.c` and the counter beside it. As `network` it would have marked
`ip_encap_v4`, and so refused every partitioned run with an IP node, for a table nothing in this
product writes yet. Its three procedures are renamed in that one translation unit and reached
through `sim/modules/refport/src/ref_ip_support.cpp`, which asks
`Network::note_shared_state_use`: a table nobody registers in may be read from every partition;
once a process registers, the table belongs to that partition, and a use from another aborts in
the procedure's name, whichever came first. A `guarded` row does not mark a model, and the script
fails unless the row names a guard file that exists and mentions the object.

**A kind is a judgement, and the judgements were read, not ruled.** The first 137 rows were
assigned by a rule over the declaration and the name; the 55 of them that came out `network` or
`config` were then read use by use, and 6 changed: three `config` and one `network` that are the
once-flag guarding a value rather than the value (`handle`), and two `network` in `oms_tan.ex.c`
that are a name prefix worked out once from the scenario (`config`). The tier's 101 objects were
classified by reading from the start, and so were the second tier's 47. Every row's reason cites
the lines it rests on.

By file, `network` objects: `oms_bgutil.ex.c` 11, `oms_basetraf.ex.c` 7, `oms_ot_support.ex.c` 6,
3 each in `tr_addr_resolve_sup.ex.c`, `tr_notif_log_support.ex.c` and `tr_support.ex.c`, 2 each in
`apptrack_support.ex.c`, `nato.ex.c` and `oms_pr.ex.c` (which is in `ref/src` and not compiled
in), and one each in twelve more. By model: `tr_mac_op_v2` reaches 53 objects, 9 of them
`network`; `tr_llc_interface_v2` 10 and 3; `oms_resource_manager` and `oms_simple_cpu` 13 and 3
each; `ip_encap_v4` 5, none `network` and one `guarded`; the other four models none. The reachability is static and errs in both
directions, and the script says how: a function whose address is taken counts as reached; a
procedure reached only through a pointer held in data, or an object reached only through a
pointer another function stored, is not seen.

**The lifetime half, and the mechanism.** A reset procedure per ported file was the obvious
design and the audit rules it out: 142 of the 287 objects are function statics, which no code
outside their function can name, so such a procedure could not be written without editing the
reference files. What is done instead names nothing. Every C object of `netlab_refport` has its
`.data` and `.bss` moved into two sections of its own after it is compiled
(`sim/modules/refport/cmake/cc_ref_state_sections.sh`, a compiler launcher running `objcopy`);
the linker defines the bounds of both; `sim/modules/refport/src/ref_state.cpp` copies the two
ranges aside before `main` and copies them back when a `Network` begins while no other is alive
(`Network::observe_lifetimes`, which the process module offers and knows nothing more about).
The audit fails if an object that holds state sits in any other section; 14 objects do sit
elsewhere (`.data.rel.local`, `.data.rel.ro.local`), every one a constant table of addresses.
One thing of ours had to follow: `ip_addr_pkg_ready` remembered "initialised" once per process and
now remembers it per image.

**What it costs.** Measured by `netlab_refport_tests "K50 measure*"` (the hidden case in
`refport/tests/test_tr_ring.cpp`), Debug with ASan and UBSan, one run each, 2026-12-22, on the tree that carries both component tiers (commit `2353710b`):

| | GCC 15.2.0 | Clang 21.1.8 |
|---|---|---|
| initialised statics saved at load, bytes | 31 456 | 75 072 |
| zero-initialised statics saved at load, bytes | 17 312 | 10 624 |
| an empty `Network`, built and destroyed, microseconds (bounds the reset from above) | 13.7 | 31.0 |
| kept after ten three-station rings, bytes (nine copies of the two ranges) | 438 912 | 771 264 |

The sizes are the sanitizers' as much as the reference's: the 287 objects themselves are 7 209
bytes by the audit's size column, the rest is redzone and padding. A range nothing has written since the last image is compared and
left alone, so a `Network` that runs no reference code pays one comparison.
**And memory that is never given back:** for every network that ran reference code, a copy of the
ranges as it left them and every block its reference code allocated and did not free. The copies
are kept so that those blocks stay reachable; the reference frees none of them either, its
process ends. One run costs what it always did; a sweep of N runs in one process holds N runs'
worth. Reclaiming it needs the kernel shim to track every block and handle it gives reference
code, which it does not.

**The two compilers lay the objects out differently, and the launcher follows both.** GCC puts a
file's objects in `.data` and `.bss`. Clang with ASan gives each global a section of its own and
keeps in the plain `.data` what is the sanitizers' - UBSan's record of which source locations it
has reported. Measured on the way: with the plain sections moved under Clang as well, every
network rewound that record, one shift at `ip_addr_v4.ex.c:1561` was reported once per network,
and `netlab_refport_tests` took 125 s under ctest. So when an object has per-object sections the
plain two are left, and the launcher fails the compile, by name, for any data object found in
them that is not a sanitizer's.

**What it does not do.** There is one set of statics in the address space, so two networks that
are alive *at the same time* cannot have one each. The first to begin while none was alive owns
them; a reference process in any other refuses in its model's name, before its first executive
(`netlab_refport_refuses_second_live_network`). An interface that keeps one network open while it
runs another meets that refusal.

**Proof.** `netlab_refport_tests "[k50]"`: three ring configurations are each run in a process
that has built nothing else (the binary executed again), then six networks are built one after
another in one process, every configuration after a different one and one after itself, and each
equals its own process's result; the ring identifiers of a second network equal the first's. The
determinism case of the same file (1 partition at 4 threads; 2 partitions at 1, 2, 4 and 8) now
builds its twelve networks in one process as well. Without the two `restore` calls, 5 of the 6
comparisons fail.

**The CPU resource is marked too, for a different reason (2026-12-22).** `oms_resource_manager`
carries the same mark on behalf of the `oms_simple_cpu` it spawns. What those files share is not a
table but four first-call caches in function-scope statics (`oms_bgutil.ex.c:8099-8102` and
`:4338-4339`, `oms_resource_support.ex.c:1186-1187`, `oms_simple_cpu.pr.c:247`), written by
whichever CPU initialises first. The values do not depend on who writes them, so results would not
differ; two partitions initialising at t=0 on two threads would be an unsynchronised write to one
C object, which is undefined, and that is what is refused.
`netlab_refport_refuses_cpu_two_partitions` runs the refusal, and
`netlab_refport_tests "[determinism]"` runs two CPUs together in either partition of two at
1, 2, 4 and 8 threads against the single-partition result. The second half of "what is not solved"
applies as well: `traffic_growth_factor` is read from the `Traffic Scaling Factor` simulation
attribute by the FIRST network in the process to build a CPU, and every later network in that
process gets the same value whatever its own attribute says (finding K53).

### 8.3a Compound attribute defaults: a model's attribute declarer (2026-12-22)

`FsmDef::attributes` carries a model's scalar attribute defaults and `Network::add_module` applies
them. A compound default is not a value - it is a compound object with rows - and the reference's
models read theirs unchecked. `ProcessModelRegistry::add_declarer(model, fn)` registers one
procedure per model; `Network::run_until` calls it for every module of that model at the start of
the run, in module creation order, before the first begsim interrupt. It runs that late on
purpose: whoever built the network has by then set what they meant to set, and the procedure
creates only what is still missing. A second declarer for the same model is refused.

The one user so far is `oms_resource_manager` (`refport::declare_model_attributes`), whose
`.pr.m` declares `Resource Parameters` with the default symbol "Single Processor" - one row: one
resource, "Simulate Contention", speed multiplier 1.0, an empty multi-tasking table - and
`background utilization` with the default "None". A device document carries no attributes at all,
so without this the reference's CPU would be created with zero elements and the first job
submitted to it would index an empty array (measured; finding K53). The defaults were decoded from
the `.pr.m` and are stated at the procedure.

### 8.3b Objects two models share: the refusal across models (finding K50; 2026-12-30)

**What the mark per model left open.** The refusal above is per model: a `network` object's
model in two partitions is refused at its first invocation. Two DIFFERENT models that reach one
object were not covered. Each could sit in one partition, but not the same one, and the object
was read and written from both, unordered. The case that showed it is ATM's: the configuration
node's `atm_spvx_conf` writes `spvx_setup_mode` and five flags beside it in
`ams_atm_global_support.ex.c` during its Init executive at its begsim (`atm_spvx_conf.pr.c:785-788`,
`:5928`, `:5929`), and every switch's `ams_atm_call_control` reads them
(`ams_atm_call_control.pr.c:779`, `:2643-2645`). The six rows were `config`, as if read once from
the scenario. They are written during the run, so they are now `network`
(`sim/tools/opnet/ref_state_kinds.tsv`). `atm_spvx_conf` is not ported yet. When it joins the
build, the audit puts it beside the call control on all six with no further row.

**The list is derived, not written.** `sim/tools/opnet/ref_state_audit.py` uses the same compiled
objects and reachability as the mark per model. It lists every `network` object that more than one
model reaches, function statics and file-scope objects alike, in the generated
`sim/modules/refport/src/ref_shared_state.inc`. Each object is given with its models and its
group: the connected set of models that shared objects join. `--check` (the ctest entry
`netlab_refport_state_audit`) fails when the file is not what the script prints. Counted by the
script on 2027-01-01 (GCC 15.2.0, no optimiser, no sanitizer), on this branch merged with main
`2079bf19`: **63 shared objects, 17 of them function statics, joining 57 of the 97 audited models
into one group.** It was 57 objects and 44 of 67 models before the bulk import, 58 and 52 of 87
after it, 63 and 53 of 88 once `umts_gtp` brought five UMTS objects, and 55 of 90 with
`ip_attribute_definer` and `qos_attribute_definer`, which joined through `oms_data_def.ex.c`'s
category table. Each time it was one group: no model added since made a new one. The last two to
join were `docsis_cmts` and `random_mobility_mgr`. The single group is the support
packages': `oms_dist_support.ex.c`'s cache of distribution handles alone is reached by 27 models,
`oms_data_def.ex.c`'s category table by 20 and `oms_auto_addr_support.ex.c`'s address table by
13. On `sim/atm-spvc` (2027-01-02, the same kind of build), the four SPVC models
(`sim/docs/atm.md`, section 20) bring it to 83 objects joining 61 of the 101 audited models, still
one group. The distribution-handle cache is then reached by 30 models and the category table by 24.

**The refusal is per object, not per group.** One group of 57 would confine every network that
holds any two of them, for example a WLAN station and an `ip_traf_gen` that share nothing but a
third model the network does not hold. So the check, a network-wide initialisation that refport
registers (section 8.4, `sim/modules/refport/src/ref_shared_state.cpp`), reads the network before
any begsim. For each shared object, it takes the models of that object the network holds, and it
refuses when two of them are in two partitions. The refusal aborts in the same form as the others,
naming both models, the object, a module of each with its partition, and the group:
`dist_source and simple_jammer_source share oms_dist_support.ex.c:known_dist_handle_mapping in two
partitions: source.proc in partition 0, jammer.proc in partition 1 (shared-state group 1 of 57
models; ...)`. One model in two partitions is left to its own refusal, at its first invocation and
in its own words, so the gates that expect those words are unchanged. A model is placed by the
module that runs it. A child process is charged to the model that creates it, as the audit
charges it.

**What it does not change.** The registry's mark per model (`confine_to_one_partition`) is as it
was. Every model of a shared object is already marked on its own, so `confined_to_one_partition`
answers as before. What the constraints per object add is read through `confinement_groups`
(section 8.3c): the partitioners, and ARP's time-0 check of finding K177, which now also joins the
nodes of two models that share an object. A network the new refusal allows runs as it did. A network it refuses was a data race on a C object and
gave no result to compare. Three tests prove it: the refusal itself
(`netlab_refport_refuses_shared_state_two_partitions`); the same two models in one partition of
four at 1, 2 and 4 threads against the single-partition, single-thread result
(`netlab_refport_tests "[K50]"`, `tests/test_shared_state.cpp`); and the generated list read back
against the per-model list.

**Laid out, not only refused (finding K126, closed).** This section first recorded that neither
partitioner read either mark, so a model file holding a confined model was refused under
`--partitions N` where it could have run. Section 8.3c closed that on main the same day. This
section meets it by registering one constraint per shared object
(`reg.confine_together(row.models, row.object)`, in `shared_state_register`). A network built from
a document therefore puts the nodes of the models of each object in one partition, and the refusal
above is what a layout given by hand meets. Nodes of one confined model are joined by two
constraints: the model's own, and each object it shares. So the note `netlab run` prints names
single-model constraints first, and skips any constraint that joined nothing not already joined.
A network of one such model reads as it did. An object is named only where it joined two
different models:
`netlab: note: --partitions 4 gives 3 partitions (4 without confinement):
oms_dist_support.ex.c:known_dist_handle_mapping is one C object shared by 30 models, so dA and jB
share one partition` (`netlab_cli_tests "two models that share an object*"`).

### 8.3c Confinement is a layout, not a refusal (2026-12-31)

Our own design; the reference has no partitions and so nothing to compare with, and there is no
finding. Until this date a model marked by 8.3 (`confine_to_one_partition`) was confined only in
the sense that a network holding its modules in two partitions aborted at the model's first
invocation, and the partitioners did not know the mark existed: two unbridged coax segments of
the reference's `eth_mac_v2`, or two `dist_source` nodes a round-robin happened to deal apart,
were unrunnable at `--partitions 2`.

**The constraint.** `ProcessModelRegistry::confine_together(models, what)` records that every
module of any of `models` must share one partition with every other, because they reach one
object nothing of ours orders the accesses to; `what` names the object and is what a user is
shown. `confine_to_one_partition(m)` is the constraint `{m}` with the reason "m keeps network-wide
state in file-scope variables". The constraints are kept in a `std::set` ordered by (sorted models,
reason), so neither registration order nor static-initialisation order can reach a layout.

**The grouping.** `process::confinement_groups(registry, models_of_node)` takes, per node, the
process models its modules run, and joins - per constraint - every node holding any model the
constraint names. It does not join through a model no node holds: if `a` and `b` share one object
and `b` and `c` another, a network with `a` and `c` and no `b` keeps them apart, because they share
nothing. The union keeps the lower node index as the root, so the result is the same whichever
order the joins arrive in. A pure function of the network: no hashing, no addresses, no thread
count.

**The two partitioners of a network built from a document honour it.** `registry::instantiate`
(the process graph) now builds the `process::Network` and fills its registry *before* it lays the
nodes out, joins the confinement groups with the groups its zero-delay and forced streams already
made, and deals the groups round-robin in file order as before. `model::instantiate_network` (a
network of library devices) does the same with its bus-segment groups, reading each node's models
the way `instantiate_device` will (`document_process_model` for processors and queues,
`transceiver_model` for transceivers). A network with nothing confined gets the layout it always
had. In one that holds a confined model the other nodes are still dealt round-robin in file order,
so a node after the confined group can land in a different partition than before - one group
takes one turn of the deal where its nodes took several - which changes no result, because results
do not depend on the layout (the determinism contract). Measured by
`netlab_registry_tests "[confinement]"` (two `dist_source` nodes among two source-to-sink pairs:
the layout at 2, 4 and 6 partitions, and every sample of every statistic identical to the
unpartitioned run at 1, 2 and 4 partitions times 1, 2 and 4 threads), by
`netlab_device_coverage_tests "two unbridged segments*"` and by the CLI case below.

**When it costs partitions, the run says so.** Asking for four partitions and silently getting one
is a surprise, so each partitioner computes the layout once without the constraints and once with
them, and when the second uses fewer partitions `process::confinement_note` writes one line naming
each constraint that joined groups the other rules had left apart, with up to four of its nodes.
`netlab run` prints it on stderr before the run:

```
netlab: note: --partitions 4 gives 3 partitions (4 without confinement): dist_source keeps network-wide state in file-scope variables, so dA and dB share one partition
```

(`netlab_cli_tests "a confined model runs partitioned*"` runs the binary and checks the line.)
`registry::Instance::confinement_note` and `model::NetworkInstance::confinement_note` carry the
same line for other callers; empty when nothing collapsed.

**A layout given by hand is still refused.** The document format has no partition field, so a
layout that breaks a constraint can come only from code that calls `add_node(name, partition)` or
`instantiate_device(..., partition)` itself. It is refused where it was, at the confined model's
first invocation, and the message now names both modules and their partitions. Measured
2026-12-31 on b7611cfd (GCC 15.2 Debug) from the hidden case `[.eth_mac_v2_split_abort]`: "eth_mac_v2
in more than one partition (it keeps network-wide state in file-scope variables): S0_0.mac in
partition 0, S1_0.mac in partition 1". `netlab_device_refuses_eth_mac_v2_split` requires that whole
text; the refport `expect_abort` tests of the same message match its prefix.

**ARP's time-0 check (finding K177) asks the same question.** `bind_address_table_at_start` allowed
a time-0 lookup without a race only when every node holding an ARP also held one *same* confined
model; it now asks whether `confinement_groups` puts all those nodes in one group, which is the same
answer for that case and also covers nodes joined through a shared object.

**What is left as it was.** `netmodel::partition_network` (Kruskal by link delay, the netmodel
graph) is unchanged: that graph runs only `netmodel::ProcessBehaviour` factories, never a process
model of the registry, so it cannot hold a confined model. The table of objects the reference's
models share across models (`ref_shared_state.inc`, section 8.3b) meets this by registering one
constraint per object, `reg.confine_together(row.models, row.object)`, in `shared_state_register`.

### 8.4 Network-wide initialisation before the run, and reading as a module (2026-12-24)

The reference's models do their network-wide initialisation in their first invocation, at an
instant every module of the network shares and only one partition sees.
`ProcessModelRegistry::add_network_init(name, fn)` is that work as this kernel does it:
`Network::run_until` calls every one once per network, in the order they were added. It runs
after every attribute declarer (8.3a) and before the first begsim interrupt, on one thread, while
nothing has run. A second init of the same name is refused. A failure ends the start of the run
with it.

`Network::read_as(module, fn)` is how such an init reads a module's configuration the way the
module itself will. It runs `fn` with `module` current for the KP layer, and with no kernel
context, no interrupt and no process:
- attribute, topology and registry reads answer as they do in the module's own invocation;
- what would schedule, send, invoke or cancel answers `KpError::NoContext`. Every such path
  already answered that way without a kernel context; the one statistic-wire send that read the
  clock first now checks it.
- `read_as` answers `KpError::Running` once the run has started.

`Network::begsim_order()` is the order the begin-simulation interrupts are delivered in (finding
K72). `run_until` posts them in exactly this order, so an init can reproduce the order in which
the modules will start. The order is node priority, then module priority, higher first; then
processors, then queues, then transceivers running a model; then object id.

The one user so far is refport's bridge, which builds the reference's network-wide IP networks
table from each IP module's configuration (`sim/docs/node-models.md`, "The IP networks table").
Tests: `netlab_process_tests` "a network init runs once, after the declarers and before any
begsim, and read_as reads as the module will", and "begsim_order is the order the
begin-simulation interrupts are delivered in".

## 9. Distributions and utilities

OPNET distribution strings use OPNET's argument order (`simple_source` offers `exponential (mean)`,
`normal (mean, variance)`, `erlang (scale, shape)`, `gamma (scale, shape)`, `pareto (location, shape)`,
`triangular (min, max)`, `uniform (min, max)`, `uniform_int (min, max)`, `weibull (shape, scale)`,
`constant (mean)`, `lognormal (mean, variance)`, `poisson`, `binomial`, `bernoulli`, `geometric`,
`fast_normal`, plus `chi_square`, `extreme`, `laplace`, `logistic`, `power function` and
`rayleigh`, all six added 2026-12-20 by finding N9, and `scripted (filename)`, whose playback
exists in `netlab::rng`; `op_dist_load` refuses the name, and `op_dist_load_from_string` loads the
file form through `op_prg_gdf_read`). `op_dist_load(name, a, b)` /
`op_dist_load_from_string` map them onto `rng::Distribution`: variance becomes a standard deviation,
`gamma/erlang (scale, shape)` become `(shape, scale)` -- the reference's own
`oms_dist_mean_compute` / `oms_dist_variance_compute` contradict the `erlang` attribute string on
both arguments, and a measurement of the reference's own generator settles it in the attribute
string's favour, so those two helpers are a reference defect (finding N8) --,
`pareto (location, shape)` becomes
`(shape, scale=location)`, the two-argument triangular is symmetric. `op_dist_outcome` draws from the
current process's stream; `op_dist_uniform(limit)` and `op_dist_exponential(mean)` are shortcuts.
`op_prg_list_*` is a list of element pointers with head/tail/index positions, `op_prg_mem_*` wrap
zero-initialised allocation, `op_prg_str_decomp` splits on delimiters, `op_prg_log_*` /
`op_prg_odb_*` / `op_sim_message` go to the network log (unordered across partitions; not a result).

**The string form's grammar, settled by finding N7 (2026-12-20).** `oms_dist_load_from_string`
decomposes with `prg_str_decomp (dist_string, "(,)")`, which needs no parentheses at all, so

* a bare name is that name with BOTH arguments zero (`NONE` is `constant (0)`), and a string with no
  closing parenthesis decomposes exactly as a complete one does;
* the empty string decomposes to nothing, which is the nil handle, which the callers make fatal;
* an unrecognised NAME falls back to `constant (arg0)` with an `op_sim_message`, and the run goes on;
* `unset` is the one name the fallback does not absorb: it yields the nil handle;
* a nil handle ENDS THE RUN -- `op_sim_end ("Error loading distribution \"<string>\"",
  "Please check the input string .....")`. `netlab::apps::DistAttr::load` does this now; a typo in a
  distribution attribute used to leave the attribute absent and silently disable its traffic source.

**One deviation left here, deliberate.** The reference refuses a non-numeric argument only against a
POSITIONAL list of literal placeholder names -- arg0 against `mean`, `order`, `min`, `location`,
`shape`, arg1 against `variance`, `shape`, `max`, `scale` (+ `success_prob` in the scaled form). Any
OTHER non-numeric argument goes through `oms_string_to_double_unlocalize`, which is `atof` in the
POSIX locale, so `exponential (abc)` is `exponential (0)` there and a parse failure here. Not
matched: no case writes a non-numeric argument. It used not to matter for that name either, while
both sides refused a zero mean; since finding W34 (2026-12-28) neither does -- `op_dist_load` loads
`exponential` with a mean of 0 as `constant (0)`, because the reference's `WLAN/PCF_vs_DCF` loads
`exponential (0)` and runs -- so `exponential (abc)` now differs in outcome as well. Recorded in the
N7 entry.

### 9.1 A segment's bit ranges (`op_sar_seg_bitrange_list_get`, 2026-12-24)

A segment taken from a segmentation buffer says which bits of which inserted packets it carries.
The reference's kernel calls one such range a `Sar_Bitrange`; its headers name the type and four
properties and nothing else (`p_sr_type.h:33`, `:45-54`; `sar_prim_prototypes.h:39-54`). The model
library asks for them in one model, `wimax/wimax_mac.pr.m`, twice, both times to print them in a
trace.

- **KP layer** (`sim/modules/process/include/netlab/process/sar.hpp`, `SarBitrange`):
  `kp::op_sar_seg_bitrange_list_get(segment)` returns one `{label, start_bit, count, pk_size}` per
  packet the segment took bits from, in the order it was filled; `kp::op_sar_bitrange_print`
  writes one to the module's log as one line.
- **C side** (`sim/modules/refport/include/opnet.h`, `sim/modules/refport/src/opnet_c_shim.cpp`):
  `op_sar_seg_bitrange_list_get` returns a list the caller owns, `op_sar_bitrange_print`,
  `op_sar_bitrange_destroy`, and `op_sar_bitrange_info_get` for the four `*_INT64` properties.
- **What the values are is our reading of the kernel's names, not a measurement of the kernel.**
  `label` is the label `op_sar_segbuf_pk_insert` was given (0 when the caller gave 0; reassembly
  goes on matching by the packet's own id in that case, and the label is carried beside it),
  `start_bit` counts from 0 at the packet's first bit, `count` is the bits of that packet in this
  segment, `pk_size` the packet's whole size. Whether the reference counts the start from 0, and
  what its print looks like, would take a probe in the reference to settle; none has been run
  (finding K141, open, which says what the probe is).
- **Refused by name:** a packet that is not a segment; and the four properties without the
  `_INT64` suffix, whose destination width no header states. **Not declared:**
  `op_sar_bitrange_create` and `op_sar_seg_create_vvec`, which nothing in the model library calls.

The known-answer case: 1000 bits inserted under label 7 and 600 under label 0, taken 400 at a
time, give `{7,0,400,1000}`, `{7,400,400,1000}`, `{7,800,200,1000}` with `{0,0,200,600}` in one
segment, then `{0,200,400,600}`; with `PK_BNDRY` the third segment stops at 200 bits and there
are five. Asserted through the KP layer by `netlab_process_tests` (`tests/test_kp_more.cpp`) and
through the C entry points by `netlab_refport_tests "[bitrange]"`
(`sim/modules/refport/tests/test_kp_wired.cpp`).

## 10. Textbook models rebuilt in C++ (`netlab::process::models`)

| model | states (F = forced) | transitions, in stored order (OPNET's labels) |
|---|---|---|
| `acb_fifo` (one server, service = size / `service_rate`; `begsim intrpt` on) | init F, arrival F, idle, svc_start F, svc_compl F | tr_1 init→arrival ARRIVAL; tr_2 init→idle default; tr_3 arrival→svc_start !server_busy && insert_ok; tr_4 arrival→idle default; tr_5 idle→arrival ARRIVAL; tr_6 idle→svc_compl SVC_COMPLETION; tr_7 svc_start→idle; tr_8 svc_compl→svc_start !QUEUE_EMPTY; tr_9 svc_compl→idle default |
| `pc_fifo` (passive, pull; no begsim interrupt) | BRANCH, INS_TAIL F, SEND_HEAD F | INS_TAIL→BRANCH; SEND_HEAD→BRANCH; BRANCH→SEND_HEAD SERVICE (access); BRANCH→INS_TAIL ARRIVAL |
| `sink` (`begsim intrpt` on) | INIT F, DISCARD | INIT→DISCARD default (tr_12); DISCARD→DISCARD |
| `simple_source` (`begsim intrpt` on) | init F, generate, stop | init→generate default; generate→stop STOP; generate→generate |

State ids rise by two in record order (`acb_fifo`: init 9, arrival 11, idle 13, svc_start 15,
svc_compl 17), the first transition record's header carries the transition count (9 for
`acb_fifo`, 4 for `pc_fifo`, 6 for `sink`, which matches the six `FSM_CASE_TRANSIT`/
`FSM_TRANSIT_FORCE` entries of the generated `sink.pr.c`), and the last state record names the
initial state.

The source's and the queue's **state structure** is ours; their attributes, defaults, units,
statistics and arithmetic are the models':

* `simple_source`: `Packet Interarrival Time` = `constant (1.0)` (seconds), `Packet Size` =
  `constant (1024)` (bits), `Packet Format` = `NONE`, `Start Time` = 10.0 (secs),
  `Stop Time` = `Infinity` (secs), both times with the symbol `Infinity` = -1.0. The packet size
  is rounded **up**. Four local statistics of the group `Generator`: `Traffic Sent (bits/sec)`,
  `Traffic Sent (packets/sec)` (both written as the value then 0.0), `Packet Size (bits)` and
  `Packet Interarrival Time (secs)` (the outcome that scheduled this packet). No global
  statistics — `Traffic Source.Traffic Sent (bits|packets)` local+global is a *different* model's
  set (`traf_gen/bursty_source`).
* `acb_fifo`: `service_rate` 9,600 bits/sec, one subqueue, forwards with `op_pk_send_forced`, no
  endsim interrupt (the real model has none either: `idle` has no transition for it).
* `sink`: `Traffic Sink.Traffic Received (bits | bits/sec | packets | packets/sec)` and
  `Traffic Sink.End-to-End Delay (seconds)`, each local and global.

## 11. Module API summary

* `FsmDef` (states, transitions, attributes, SV/TV names, interrupt settings, subqueue count) is
  plain data; `Process` subclasses return it from `fsm()` and bind executives/conditions **by name**
  in `bind(Binder&)`. `fsm_to_json` / `Network::model_json` export the table for a diagram UI.
* `Network` owns the kernel `Simulation`, objects (dense `ObjId`s in creation order), attributes,
  packet formats, modules: `add_node(name, partition)`, `add_module`, `add_stream`, `add_statwire`,
  `add_compound/add_row`, `set_attr` (writes through to a stream's or wire's live settings),
  `attr_symbol`, `fail/recover/post_remote` (between runs), `run_until(end, final)`,
  `end_time/end_cutoff/after_end/end_module/end_message`, statistics accessors, `write_results`.
  `errors()` and `logs()` are sorted by `(time, module, order)`, so diagnostics are reproducible.
* Per-packet simulator state (priority, stamp, creating module, queue insertion time) lives in the
  packet itself (`packet::Attrs`, `Packet::attrs()/attrs_mut()`): it is freed with the packet,
  copies share it until a mutation detaches the body, `clone()` carries it over, and no lock is
  taken on the packet path.
* `kp` namespace: the `op_*` procedures operate on the thread-local current process context (set
  by the module handler for the duration of an invocation, including nested ones); outside an
  invocation they return `KpError::NoContext`; every KP either works or returns an explicit error.
  Coverage: `process-kp-coverage.md` (generated by `netlab_process_kpcov`, checked by a test).
* The authoring path (`sim/docs/model-authoring.md`) adds three entry points the MODULE calls
  rather than the state machine, each a virtual on `Process` that does nothing by default, so no
  model compiled into this build is affected: `reset_temporaries()` before every invocation (the
  generated class puts the model's temporary variables in a base and assigns it a fresh value
  there), `terminate()` once per live process at the end of the run (`Network::run_until`, in
  module creation order then slot order, after the last endsim interrupt), and `diagnostic()` when
  something asks (`Network::diagnose(module)` / `diagnose_all()`; nothing in a run does). Neither
  of the last two is an invocation: the FSM does not advance, no interrupt is current, and a KP
  that needs one answers `NoContext` while logging, statistics and scalars work.
* `generate` (model to C++ text) and `compile_model` / `load_model` / `load_models` (text to a
  cached shared object to a registered model) are the authoring pipeline. **A compiler is a
  runtime requirement of that path only**: the library builds and its whole suite runs on a machine
  with no toolchain, and a document whose models carry no code never reaches any of it.
* Threading: a module's state is touched only by its own partition; shared structures (attribute
  store, process registry, packet attribute table, error/log lists) are mutex-guarded; the results
  are merged in deterministic orders, so the same seed gives bit-identical statistics for any
  partition count and thread count (tested with 1/2 partitions and 1/2/4 threads; the end-of-run
  tests of section 3 cover 1/2/4 partitions x 1/2/4/8 threads).

## 12. Tests

FSM semantics (forced chains, default, first-true rule, enter/exit/transition order, errors, forced
loops, compile diagnostics), JSON export validity, subqueue disciplines/capacities/statistics,
stream delays / quiet / forced / access / deliver, statistic-wire triggers and disabling, self
interrupts with codes and cancellation, remote interrupts with ICIs and installed state, procedure
interrupts, begsim/regular/endsim/fail/recover, module priorities, `op_sim_end`, FSM errors through
the module, partitions, child processes (create/invoke/destroy, argmem/parmem/modmem, invoker mode,
registry, slot reuse), per-process RNG derivation, KP behaviour (attributes, topology, packet
fields, ICIs, subqueues, results output), `simple_source -> acb_fifo -> sink` M/M/1 against
`L = rho/(1-rho)`, `W = 1/(mu-lambda)`, utilisation and throughput over 12 replications, bit-identical
results across partitions/threads, and the checked-in KP coverage table (including a check that
every procedure name the reference kernel does not export is marked as ours).

Added 2026-12-20 with the dimensioned-statistic layer (section 7.1): the declared dimension read
back through both KPs including the object form's 0 for a global statistic, a module-level
declaration overriding its model's, a network-wide declaration answering for a global name, the
ceiling refusing the fourth of five flows with the two writes past it lost in silence, an
undimensioned and an undeclared statistic admitting nothing, the annotation key deduplicating
registrations, the slot increment standing before the probe test, a fresh descriptor being
forgotten when its first registration is unprobed, the global arm keeping its index, the four nil
handle no-ops, and identical index assignment across 1/2 partitions x 1/2/4 threads.

Added with the review fixes: the end of the run (`op_sim_end` time, interrupts of the end's own
time, an earlier event of another partition surviving another partition's end, identical results
for 1/2 partitions and 1/2/4 threads), refused re-entrant invocations, packet attributes across
copy/clone/encapsulation, a queue with `begsim intrpt` disabled serving its first arrival, the
three failure modes, the interrupt-setting attributes, statistic-wire triggers as attributes and
the boolean threshold crossing, node-scoped `oms_pr_*` discovery, the typed indexed-field KPs with
queue timestamps and stream indices, the source's statistics/defaults/rounding, per-attribute
symbols, a packet deposited although its stream interrupt is disabled, and the delay-sample
weighting of flushed subqueues.

Added when the wave-2 kernel hardening and this module were merged: `op_sim_end` delivering the
same interrupt set for 1/2/4 partitions x 1/2/4/8 threads (and the same with a positive
`end_lookahead`), a cross-partition remote interrupt cancelled through `op_ev_cancel` that never
fires (compared against the one-partition run), and a cross-partition cancellation that comes later
than the lookahead being refused deterministically while the event still fires.

## 13. Known limits

* 17 declared KPs return `KpError::Unimplemented` (the count is the `unimplemented` line of
  `process-kp-coverage.md`, which `netlab_process_tests` holds to `coverage.cpp`): two
  `op_apptrack_*`, two `op_tbl_*`, `op_rte_topo_print`, `op_pk_bcast_unique`, `op_ici_id`, three
  `op_ima_obj_*`, and the seven of the External System Interface, which are a refusal rather than
  a backlog (section 13.1). It said 22 on main and 19 on `sim/atm-devices` until their merge on
  2026-12-24. Main's 22 still listed two `op_radio_*` and two `op_td_*`, which the table no
  longer holds, and `op_pk_nfd_size_set`, implemented that day on the branch (finding K6). The
  branch's 19 still counted the two `op_anim_*`, which main had made the reference's no-animation
  answers (adapted) on 2026-12-23. It said 25 until 2026-12-23, and 22 until 2026-12-22, when it
  still listed the three `op_dist_qwait_*` and `op_prg_gdf_read`, which had been implemented; it
  was 18 before the seven were declared. Each row of
  `process-kp-coverage.md` carries its own reason; most want a subsystem this module may not
  depend on (netmodel's radios and tables, a packet's transmission data attributes, the ACE
  application tracker) or a slot in `packet::Record` / `packet::Ici` that only the packet module
  can add. Dimensioned statistics left this list on 2026-12-20 (section 7.1), and `op_sar_*`,
  `op_prg_*`, interrupt routing, the event record, encapsulation flags, format print procedures,
  subqueue reordering and the object state / state-variable lookups on 2026-12-21.
* `op_dist_load` has no `chi_square`, `extreme`, `laplace`, `logistic`, `power function`,
  `rayleigh` or `scripted` (missing in the `rng` module).
* **The ODB trace labels can be switched on, but only through the API** (#256, 2026-12-22).
  `Network::set_debug_mode`, `enable_trace_label` and `set_global_trace` drive
  `op_sim_debug`, `op_prg_odb_ltrace_active` and `op_prg_odb_trace_active`; nothing wires them to a
  scenario key or a `netlab run` option yet, so a label is reachable from a test and from embedding
  code and not from the command line. All three default to off, which is the reference's shipped
  build (`op_kp_cover.h:1543-1547` defines the gate as the literal `(OPC_FALSE)` without
  `OPD_ALLOW_ODB`), so nothing changes for a run that does not ask.

  Until #256 the two trace predicates were an unconditional `return false`, and so was
  `op_sim_debug()`. **A KP that silently answers `false` is worse than one that aborts**: a caller
  cannot tell "this label is not traced" from "this gate is not implemented", so 33 emission sites
  across five modules (eigrp 17, rip 6, mpls 6, arp 3, multicast 1) read as working code and emitted
  nothing, and two of those modules had carried a comment saying the gate was dead for long enough
  that the comment was quoted as the reason not to look. That is the argument for wiring the gate
  rather than refusing it, and it is also why the remaining limit above is written as a limit rather
  than left implied. `op_prg_odb_pktrace_active` was never in this class -- it has always answered
  from the packet (`pk.tracing()`).

  **Set the labels before the run, not during it.** The three setters take `mu_`, so concurrent use
  is not a data race, but *when* a label changes relative to events is a model-level question and
  the answer is not partition-independent: a label flipped mid-run would be read by different
  partitions at different points in their own progress, so which trace lines exist -- and therefore
  `Network::logs()` -- could differ by thread count, which the determinism contract forbids. Set
  before `run_until` and the output is a pure function of the configuration, which is what the
  tests do and what the reference's own `-debug`/`SimE_Debug` is (a flag fixed for the run). Nothing
  enforces this yet; it is a rule, not a guard.
* A cross-partition `Evhandle` is cancellable (`op_ev_cancel` hands the kernel an anti-message),
  but only while the cancellation can overtake the event: `now + D(sender partition, destination
  partition) <= event time`, `D` being the kernel's partition distance (see sim/docs/kernel.md).
  Later, `op_ev_cancel` fails and `op_ev_pending` reports `false` although the event has not fired
  yet - deterministically, for any thread count, and counted in `Network::late_cancels()`. A model
  that cancels remote timers at least one link lookahead ahead of their time behaves identically
  for any partitioning; one that does not keeps `late_cancels() > 0` as the warning sign.
  Forced and nested deliveries (`op_pk_send_forced`, `op_strm_access`, `op_intrpt_force_remote`,
  `op_pro_invoke` across modules) require one partition by design.
* Statistic samples are buffered in memory per module until `Network::write_results`; long runs
  will need streaming into `results::VectorWriter`.
* An interrupt envelope is one heap allocation (the kernel message payload is a type-erased
  `shared_ptr`), and priority insertion into a subqueue is a linear scan plus a middle insert:
  both are accepted, the second because OPNET's positional semantics (FIFO among equals, explicit
  indices) are what a heap would lose.
* Event ordering within one time is the reference's since 2026-12-23: the events of one instant
  run in the order they were scheduled, whichever module owns them (finding K72, closed; the
  kernel's `EventOrder::Lineage`, `sim/docs/kernel.md`, "The reference's order of one instant,
  measured"). Until then it was the kernel key `(time, priority, source, seq)`, FIFO per source
  rather than globally, which was measured on 2026-12-22 to differ from the reference with
  consequences: the reference's token-ring MAC is written to its own kernel's order, a shared
  ring's timing was wrong here, and a network of token-ring bridges on more than one ring had to
  be refused by name. What this module has done since 2026-12-22, under either order: an interrupt carries its destination's node, module and interrupt priority, in
  that order (`ProcessorModule::kernel_priority`; `op_intrpt_priority_set` for self interrupts
  only), and begin-simulation interrupts go out by node priority, module priority, processors
  before queues, then object id -- the measured order. A transceiver that runs a model starts
  after the queues, which is ours: the reference's has no process. `Network::post_remote` and
  the failure and recovery interrupts are posted from outside and take priority 0.
* `StateDef::x`, `::y` and `::has_position` (added 2026-12-17, `sim/docs/model-authoring.md` 4a)
  are **where the process editor draws the state**, and nothing in this module reads them. They
  live on `StateDef` rather than beside it because the editor's commands, the state-table encoding
  and `FsmEngine::compile` all address a state the same way and a side-car keyed by name would be
  the only one of the three that a rename could get wrong. `FsmEngine` ignores them, and a machine
  that differs from another only in them compiles to the same program.

### 13.1 The External System Interface is refused by name (issue #249, 2026-12-22)

OPNET's External System Interface lets a process exchange values with co-simulated software
through an `esys` module: six `op_esys_interface_*` procedures (`value`, `array` and `vector`,
each `_get` and `_set`), the interrupt-side accessor `op_intrpt_esys_interface()` that tells a
process which interface an event arrived from, three interrupt types, and a node-model object
kind. It is what SITL is built on. **This product does not implement it and says so at every door
it could come in by.** It was a choice between implementing and refusing, and the counts decided
it.

**Nothing in the studied installation uses it.** All figures below are from 2026-12-22, on the
extracted installation at `~/opnet_std` and the node-model extraction at
`~/netlab-oracles/opnet/ema` (both outside the tree; `sim/tools/opnet/README.md` and `sim/docs/node-models.md` say how they
were made), with the command that produced each:

| what was counted | result | command |
|---|---|---|
| shipped sources that name any part of the family | **0 of 555** | `grep -rlaE 'op_esys\|OPC_ESYS\|OPC_INTRPT_ESYS\|op_intrpt_esys\|Esys_\|esys_interface' std pipeline_stages \| wc -l` in `~/opnet_std`; the 555 is `find std -type f \( -name '*.pr.c' -o -name '*.ex.c' -o -name '*.ps.c' \) \| wc -l` |
| files of any kind under `std` and `pipeline_stages` (2180 and 105, binary models included) containing `esys` in any case | 3, and **none of them is the word**: all three are the letter `E` followed by the attribute name `System Management` (`ip/ip_system_management.pr.m` and the two `umts/umts_node_b_6sector_*_adv.nd.m`) | `grep -rlai esys std pipeline_stages`, then `grep -rlaiP 'esys(?!tem)' std pipeline_stages \| wc -l`, which prints 0 |
| node models holding an esys module (`OBJ_ND_ESYS`, `opnet_emadefs.h:91`) | **0 of the 402** that the reference's own extractor can read | `grep -l OBJ_ND_ESYS nodes/*.em.c \| wc -l` in `~/netlab-oracles/opnet/ema` |
| the two of the 404 it cannot read (`pstn_switch_adv`, `pstn_traffic_region`; `node-models.md`) | 0 occurrences in either binary | `grep -caiP 'esys(?!tem)'` on each `.nd.m` |
| kernel headers that declare it | 13 of 200 | `grep -rli esys kernel_include \| wc -l` |

So the interface exists in the kernel's headers and nowhere else: no process model calls it, no
node model holds the module it needs, and no scenario this project validates against can reach
it. The count of module objects in the 402 extracted models, for scale, is 6374 processors, 1862
queues, 9991 transceivers and 50 antennas, and no object of any other module kind (the tally of
`modules[].kind` over the 402 files of `nd-json/`, which is what `nodelib_import.py` reads).

**Why that means refuse, not implement.** This project's method is to read what the reference's
own models do with a procedure and match it, then measure the match. Here there is no caller to
read and no run to measure against: whoever implemented it would write the first caller and the
only test, and both would be this project's guess at the behaviour. The far side of the interface
is a co-simulator that is not on this machine. An implementation nobody can check against the
reference is exactly what `sim/CONTRACT.md` forbids presenting as fidelity, and a stub that
answered a default would be worse - the ODB trace predicates in section 13 are the worked example
of what a silent default costs.

**Where the refusal stands.** Each is a named answer, and each is run by a test:

| door | what it answers | test |
|---|---|---|
| the KP layer, `kp.hpp` | the seven are declared and return `KpError::Unimplemented`; seven `esys` rows in `process-kp-coverage.md` | `netlab_process_tests` ("KPs outside an invocation report NoContext; unimplemented ones say so", and the coverage bijection) |
| reference C, `sim/modules/refport/include/opnet.h` | the seven, their two types and their constants are declared with the reference's own signatures, so a file that mentions them compiles; each definition aborts naming itself. It does not return a failure code: a C caller that ignored one would carry on with an invalid `Evhandle` or an unwritten value | `netlab_refport_tests` ("each of the seven External System Interface procedures aborts in its own name"): seven child processes, one per procedure |
| the three interrupt types | `OPC_INTRPT_ESYS_DIRECT`, `_ESYS_INTERFACE` and `_ESYS_INTERFACE_EXT` are defined, with the kernel's own numbers 10, 14 and 15 (finding K57 gave the whole list its reference values), so that code testing for them compiles. `op_intrpt_type()` never returns one: an interrupt of those types comes from an esys module and none can be loaded, and in the other direction a procedure handed one (`op_intrpt_enable`, `op_intrpt_disable`, `op_intrpt_type_register`) aborts in its own name with "an interrupt type this product never raises" | the same suite ("the External System Interface names compile with the reference's values") |
| a model document, `sim/modules/model/tools/json_codec.cpp` | a module of kind `esys` is refused as "an External System (esys) module needs the External System Interface, which this product refuses by name", at the path of its `kind` field, not as one more unknown string | `netlab_model_tests` ("json refuses an External System module in its own name") |
| the device library importer, `sim/tools/opnet/nodelib_import.py` | a node model holding one is left out and `skipped.tsv` gives that reason. Before this it would have stopped on a Python `KeyError` | `netlab_nodelib_import_refuses_esys` (`sim/tools/opnet/test_nodelib_import.py`) |

Three places need nothing, and are listed so that nobody looks for a refusal in them:
`process::ModuleKind` is `{Processor, Queue}` and `model::ModuleKind` has no esys member, so no
esys module can be constructed through the API; the binary `.nlm` reader takes the kind as an
enumeration with the same members; and the node editor offers only the kinds that enumeration
has.

**What implementing it would take**, for whoever reopens this with a caller in hand: an esys
module kind in both `ModuleKind` enumerations and the `.nlm` schema, with its interface
declarations (direction, type and dimension - the `OPC_ESYS_DIR_*` and `OPC_ESYS_TYPE_*` constants
are already in `opnet.h`); the three interrupt types in `IntrptType` and in the kernel's ordering
key; the value-vector type behind `SimT_Vvec_Vector`, of which only the handle is declared; a
co-simulation boundary that is deterministic under partitioning, which is the hard part, since an
external value arriving at a wall-clock moment is precisely what the determinism contract does
not allow; and a reference run to measure it against, which means a co-simulation on the VM.

## 14. Open items from the validation captures

**P-V1. A packet stream of ours has a `delay` attribute; a packet stream of the reference has
none.** Found 2026-12-10 while building the reference scenario for the validation case `mm1-queue`
(`sim/validation/cases/mm1-queue.md`, `sim/docs/validation.md` section 18), and it is a difference
in the *model format*, not in a number.

MEASURED, by having the reference simulator write out the code that recreates an installed node
model and reading the stream objects in it: the complete attribute set of a packet stream there is

    name, src stream, dest stream, color, intrpt method, src module, dest module, path

There is no `delay`, in that generated code or anywhere in the node-domain attribute documentation
of the installation. A delay on a transfer is a property of the **sending call**
(`op_pk_send_delayed` takes one) and of nothing else, so no scenario can put a delay on a stream and
no process model can read one back. Our `process::StreamAttrs::delay`, the `"delay"` attribute
`Network::add_stream` writes onto the stream object, and the "with a `delay`" in section 4 above are
therefore an extension of ours.

Why it exists: the conservative parallel kernel needs a positive lookahead on any stream whose
endpoints are in different partitions (`Simulation::connect` returns `ZeroLookahead` otherwise), and
a module graph is cut along streams. So the attribute is doing a partitioning job, not a modelling
one.

Why it is not simply deleted: a cross-partition stream has to declare *some* lookahead, and the
delay attribute is where our builders put it. What this issue records is that the quantity must
never be used as a model parameter, because a scenario on the reference side cannot carry it - the
`mm1-queue` case had a 1 ms stream delay that was 0.23 % of its compared sojourn time and had no
counterpart at all on the other side, and it is now 1 ps, the smallest positive value `SimTime`
holds, which is all the kernel needs. Two directions a fix could take, neither done here:

* express the lookahead as what it is - a per-stream (or per-partition-edge) lookahead field that is
  not an attribute of the modelled stream, and keep `op_pk_send_delayed` as the only way a model
  delays a transfer; or
* keep the attribute and have `Network::add_stream` refuse a cross-partition stream whose delay was
  not declared as a lookahead, so that a model parameter can never be read as one.

Until one of them lands, the rule for a case author is the one this case now follows: a stream delay
is a partitioning device, it is set to the smallest positive value that works, and it is carried
explicitly in the case's closed form so that it cannot hide inside a band.
