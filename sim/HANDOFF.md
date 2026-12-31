# NetLab sim — session handoff (2026-12-10)

Read this first when continuing the project in a new Claude Code session (the work moved
from the owner's Mac to the server `user@100.73.187.66`, repo clone `~/netlab`).

## Goal (owner's words, Uzbek speaker)
Build **OPNET Modeler 14.5 1:1** as our own product: a from-scratch C++23 discrete-event
network simulator with OPNET-class functionality, studied against a real OPNET install but
never copied ("to'g'ridan to'g'ri ko'chirib olmaysan, ko'rib chiqib o'zimizga o'tkazamiz").
Everything is decided; do not re-open design questions. Decisions (all confirmed by owner):

- C++23 everywhere (kernel, models, CLI, UI). No Python in the new product. Old Python NetLab
  (`lab/`) stays as a separate "real mode" (Mininet/FRR) service and is not touched.
- Partitioned conservative parallel DES from the start; same seed ⇒ bit-identical results for
  any thread count. Time = int64 picoseconds. Event order (time, priority, order of scheduling): the reference's, since 2026-12-23 (finding K72; `sim/docs/kernel.md`).
- Model format: FlatBuffers binary `.nlm` (JSON only for `nlmdump`). Results: binary
  `scalars.bin` + columnar `vectors/*.bin`, mmap readers. No OPNET `.ov/.os`.
- Process models: C++ class + FSM data table, JSON export for diagrams. `op_*` KP layer with
  OPNET names/semantics implemented from scratch.
- Validation: analytic theory, determinism (1/2/4/8 threads), then 4–5 small scenarios vs real
  OPNET with 20–30 seeds, aggregate statistics only (single-run comparison is meaningless).
- Protocol order: Ethernet/IP/UDP/TCP → OSPF/RIP/BGP → IS-IS/EIGRP/MPLS/multicast → ATM/FR/
  wireless. Each gated by tests. Then SDN: S1 OpenFlow switch model + own controllers,
  S2 real Ryu/os_ken bridge (real-time pacing), S3 ONOS, S4 virtual-time lockstep.
- UI: Qt 6 desktop (owner chose it; web only if ever needed). Later waves.
- **Repo is PUBLIC.** This line said PRIVATE until 2026-12-21 and was wrong: GitHub reports
  `visibility: public`. Corrected rather than deleted, because the project planned around the wrong
  value. The root `LICENSE` declares Apache-2.0, the tree carries 54 reference headers and 7
  reference sources verbatim, and every pull-request body quotes more — so whether it stays public
  is a decision, tracked as issue #235. GitHub Actions removed; one workflow at the very end.
- Use the strongest models for all agents (owner: "hamma modellarni yaxshilaridan foydalan").
- Never push/merge/PR without the owner's explicit ok. Never install AI models on the server.

## Where things are

**`main` is the trunk and every change reaches it through a pull request.** 213 are merged as of
2026-12-21. There is no integration branch: `sim/foundation` is history, and the Mac-side workflow
and bundle transfer this section used to describe are over -- all work is on the server, in
worktrees under `/home/user/wt-*`, one branch each.

- `sim/CONTRACT.md` -- the rules this project is held to. Binding. Give it to every agent.
- `sim/AGENTS.md` -- eleven sections, every line derived from something that actually went wrong.
  Read it before working; it is shorter than the cost of rediscovering what it says.
- Real OPNET: a Windows 7 VM in docker `opnet_win`. `~/bin/winrun '<cmd>' [timeout]` runs cmd.exe
  in it through `~/windows_share`. **If winrun stops answering, take a read-only screendump first**
  -- a modal crash dialog looks exactly like a hang.
- What has been recovered from the product, read-only, and what each holds:
  | path | contents |
  |---|---|
  | `~/opnet_std/std/` | the 555-file model corpus: 383 `.ex.c` + 172 `.pr.c` |
  | `~/opnet_std/kernel_include/` | 199 of the product's OWN headers from `sys/include` |
  | `~/opnet_std/pipeline_stages/` | **105 `.ps.c` pipeline stages**, all fourteen `dra_*` included |
  | `~/netlab-oracles/opnet/ema/` | the node-model extractor and its archived probes |
  | `~/netlab-oracles/ns3/` | the ns-3.46 oracle driver |
- Server toolchain: GCC 15.2, Clang 21.1.8, cmake 4.2, ninja, 32 cores, 61 GB. **Both compilers are
  required by CONTRACT.md and they disagree**: four times now Clang has reported errors GCC reports
  as zero, on the same tree. Build under one and you have verified under one.
- **`export TMPDIR=/home/user/.cache/buildtmp` before any build.** `/tmp` is a RAM disk and builds
  there fail.
- **The machine is faulty.** Six non-reproducing toolchain faults across three components --
  cc1plus (four), the AddressSanitizer runtime, and `as` -- every one in a translation unit or test
  case unrelated to the change in flight, two of them on 2026-12-21 within six hours on an idle
  machine. Retry once before investigating, and say that the green came from two runs. A memory
  test is overdue; the decision is the owner's.

## The reference-findings wave (2026-12-20)

One day's work took the register of known disagreements with the reference from **145 open
findings to 54**. It is written up here because what it found out about the register is worth
more than the fixes.

**Ninety-one findings closed.** Sixty-eight by a fix; the rest without changing a line of
production code:

- **Nine closed by refutation** -- the finding's own claim did not survive verification. B4's
  categorical claim (`bgp.pr.c:4233` *does* call `bgp_update_ip_tables`), G4's generalisation
  (four accumulated warnings go to three different handles), W14 (the NAV is zeroed in the same
  block and is the tighter idle term, so the negative idle clock can never bind -- the "fix"
  moves the first frame by zero picoseconds), N2, N3, N6, O7, E5 and F9.
- **Six measured and found to have no observable** -- the reference's behaviour was applied here
  and compared. E9 is the model: components go 1 -> 4 and `route_count` 2 -> 5 with an
  **identical** cost sequence, because the component scans stop at the first match. Also M14(a),
  M21's blockade conditions, T15, W15 and U3.
- **Eight declined on contract or regression grounds.** O6 would add FIB rows `push_into_ip`
  guarantees nothing reads; U6 and R2 need a counter shared across partition threads, which would
  make output depend on thread count; M20 removed alone would leave plain LDP with no NHLFE
  anywhere, ever; M34 needs a simulation-ending error on the hot forwarding path; M37, I17 and
  T13 each have their own reason, recorded in the entry.

**Twenty-five register claims were corrected**, and two of them would have damaged the module if
applied verbatim:

- **I3 named the wrong side on both halves.** `ip_cmn_rte_table.ex.c:5742-5745` counts only
  strictly lower distances into the insert position, so the reference puts the **newcomer first**;
  ours kept the incumbent. The entry said the opposite.
- **W1 named two of the reference's three parts.** The missing third -- cancel the frame-timeout
  the moment the receiver goes busy -- is what makes the other two work. Applied as written,
  hidden-terminal success falls from 0.9+ to **0.1436** and RTS/CTS delivers nothing at all,
  because `SIFS + T(ACK)` is the round trip at **zero** propagation: at 400 m the ACK is 2.67 us
  late and every exchange fails. The reference never reaches that, because the ACK's reception
  begins ~12.7 us after the data frame ends and kills the timer there.

Two citations were off by a thousand lines or more (**M11** lands inside
`mpls_lsp_mgr_trace_print`), four cited files without a directory, and one entry
(**M20**) turned up a genuine defect **in the reference**: the null-label arm assigns
`label_operation` outside the `!= OPC_NIL` guard, so our port must keep its own guard. That is the
one case so far where fidelity means *not* reproducing the reference.

**Nineteen existing tests asserted the defect and were rewritten.** That is the number that says
most: our own suite had pinned the wrong behaviour as correct nineteen times, so a green module
suite was never evidence of fidelity -- only of agreement with what we believed about our code.

Our documents were wrong in both directions. `spec-ip-icmp.md` step 19 stated the reference
backwards and deviation 24.3.6 claimed an absent cache; but **eight times a specification was
right while the code was wrong**, and twice a specification caught a *fix* that was wrong --
`spec-ip-icmp.md` 10.2 held I19's IGRP gate and refused an agent's first, unconditional version.

**One published figure does not reproduce and the cause predates this wave.** `validation.md` S30
and `wireless.md` S6.1 record the DCF curve as 0.859557 / 0.841732 / 0.808063; measured at four
points on this machine it is **0.859557 / 0.839751 / 0.804101**, with the ten-station start count
256 -> 273. Re-measured on the merged tree it is bit-identical, so it is from neither wireless
batch. Both documents now carry the re-measurement, the build, and that fact. A warning goes with
it: at ten stations the model sits **0.039899** below the analysis against the test's **0.040**
margin, so the next change that makes a collision costlier breaks that test, and the band must not
be widened.

### What the wave cost, and the two operational lessons

**Batching.** One pull request per module, one commit per finding. It is roughly four times
cheaper than a branch per finding and it keeps each falsification separate -- which mattered: in
the IP batch the DWRR charge guard was **masked by another fix in the same branch** and only a
per-finding revert exposed it.

**A merged tree is still the only evidence.** Three merges this wave failed on the merged tree
while both branches passed, bringing the running count to eight across three waves. The IP one was
a real semantic conflict in one function -- I17 removing a first-sample suppression against I9
removing a cache clear -- and keeping only one side would have silently undone the other. The
resolution was confirmed by **exact additivity**: ip 16735 + 150 = 16885 and 125 + 7 = 132, so
neither side's tests were swallowed. That arithmetic is now the check to run after any merge of
two batches that touch one module.

**Three coordination failures, all the coordinator's, all worth a rule.** They cost more than any
single finding this wave.

1. A merge-verification `git checkout -b` failed silently in the primary checkout, so a merge
   landed on a *running agent's* branch and sat there about fifteen minutes. Undone with `--soft`
   and a selective restore of only the files the merge brought; the agent's uncommitted files were
   verified unchanged by md5, and the agent independently confirmed no foreign file reached any of
   its commits. **Rule: merge verification happens in a dedicated worktree, never in the primary
   checkout, and a failed `checkout -b` is an error to stop on, not a line to pipe past.**

2. Two agents were briefed without worktree isolation being made explicit and ended up editing the
   same checkout. One ran a whole-file `git checkout -- sim/docs/reference-findings.md`, having
   inferred from `git status` that the whole diff was its own -- a wrong inference, because the
   other agent wrote its entry after that read. It **silently destroyed an already-written K10
   entry**, recoverable only because that agent still had the script that produced it. **Rule: the
   register is one file every agent edits and it has no reflog protection for uncommitted work.
   Never revert it whole; commit an entry as soon as it parses.**

3. A rebase-and-merge one-liner of mine ran `git add -A && git commit -m "merge main (N open)"` in
   an agent's worktree **while that agent had eight files uncommitted**, sweeping its in-flight N8
   work into a commit whose message describes a merge it is not. `bcf5ac58` has a single parent and
   carries `kp.cpp`, `test_kp.cpp`, three documents and the register. The *content* is correct and
   is in `main`; the message is false about what it contains, and since history is not rewritten
   here, it stays false -- which is why it is recorded here and in PR #185's body. **Rule: never run
   `git add -A` in a tree an agent may be working in; stage explicit paths, as the agents
   themselves were doing.**

**Parallelism has a measurable cost.** Two suite runs reported `Subprocess terminated`, both
`SIGTERM` with 76 of 77 and 47 of 48 cases already passed, both while three agent builds ran
concurrently; a userspace OOM supervisor sends `SIGTERM` and leaves no `dmesg` entry. Each re-ran
clean alone (161.75 s and 412.83 s). Do not schedule a full suite against three concurrent builds,
and do not read such a log as a defect without re-running the test alone.

**Five times an agent was handed a baseline that was true of the stack and not of its own tree**,
because worktrees branch from `main` and the stack had moved. Every one of the five checked and
corrected it rather than trusting the brief. State the base commit, not the expected numbers.

### What the register looks like now

Of the 54 still open, **27 are VERIFIED** (reference side confirmed, fix pending or declined),
**5 PLAUSIBLE**, and the rest unverified. The largest clusters are mpls 11, ip 4 and wireless 7.
The remaining MPLS work is no longer finding-by-finding: M4, M5 and M20 are **one unit of work**
blocked on `mplsnet.hpp`'s `Scenario` building no `ip` module at all, so no MPLS test node has a
FIB to announce from.

## The work queue (added 2026-12-21)

**GitHub Issues is the task board. `sim/docs/reference-findings.md` is not, and was once described
here as if it were.** That register tracks *defects* and machine-checks exactly one property — that
its declared `open findings:` count matches the number of `- **Status:** open` lines — which is
valuable and narrow. It checks nothing about whether a finding is real, correctly described, or
genuinely closed, and at 8537 lines **no human can audit it by eye**. Saying it was "stronger than
Jira" overstated one count gate into a whole system; it is corrected here so nobody inherits that.

What Issues adds is the thing neither the register nor this document had: **what is being worked on
right now, by whom, and what is next.** Three sessions ended abruptly on 2026-12-21 and that state
was reconstructed by hand each time.

Labels, and the one that matters most is `state:`

| label | meaning |
|---|---|
| `state: owner` | **needs a decision, not work.** Nobody but the owner can move it. Read these first. |
| `state: in flight` | an agent is on it now |
| `state: queued` | next, nobody on it |
| `state: blocked` | waiting on something the issue names |

`type:` is port / finding / feature / measurement / infra / **refusal** — the last for work recorded
as deliberately not-to-be-done, with its reason, so a later reader does not mistake it for an
oversight. `area:` names the module. Three labels exist because losing them is expensive:
**`machine`** (the hardware's own faults, so the real ten stay separable from the false four),
**`determinism`** (anything touching the bit-identical contract), **`provenance`** (reference code
that must be marked).

Rules, so the board stays worth reading:
- **An agent given work updates its issue, and the PR that closes it says `Closes #N`.** An issue
  nobody updates is worse than no issue.
- **A refusal gets an issue too**, labelled `type: refusal`, closed with the reasoning in it. All
  three current refusals (`Oma_Ot_*`, `Prohandle`, `MissingTransceiverSupport`) predate the board.
- **Do not duplicate the register.** A finding belongs in `reference-findings.md`; an issue points
  at it. The count gate only works against one file.

## How waves are run

**Agents are resumed, not replaced.** The owner's instruction, 2026-12-20: re-teaching a fresh
agent costs more context than the task does, so when an agent finishes, send the SAME agent an
adjacent task with `SendMessage`. Three or four long-lived agents, each owning a disjoint set of
paths, is the shape that works -- state whose paths are whose in the brief, because two agents
copying the same headers is a collision this project has already paid for.

A brief says what was already ruled out and what the acceptance measurement is, not how to do the
work. **Make the measurement the acceptance criterion and have the agent reproduce the baseline
first** -- the owner's instruction after a wave where an agent answered from memory rather than
measuring.

The wave-1-to-6 shape is below as history: one builder per module in an isolated worktree plus
independent adversarial reviewers (lenses: correctness, determinism, OPNET fidelity). It is still
right for a module built from nothing; it is the wrong shape for the port, where the work is one
long measured sequence rather than many independent pieces. Server cap is
min(16, cores-2) = 16 concurrent agents.

## Repository layout and trunk (2026-12-10)

`main` is now this project's trunk and holds both products: `sim/` (the C++23 simulator) and
`lab/` with the Python tooling around it (the real-mode service that drives Mininet, FRR and OVS).
Everything `main` carried before is preserved, unchanged, on the branch `legacy/python-netlab`,
and the Python line's later work was merged in rather than dropped, so moving the trunk cost the
running service nothing. `origin` is the private repository `Baxrom0311/mininet_test`; the move
was a fast-forward, so no published history was rewritten.

Commit messages in this repository carry no attribution trailer and no co-author line. The
unpushed history was rewritten once to remove them, and `.git/hooks/commit-msg` strips them from
every future commit, including those made by agents in worktrees of this repository.

## The resource tier (2026-12-22): five reference models, and four things our headers had invented

Branch `sim/tier-components-3`. Figures are from this machine, GCC 15.2.0, Debug with ASan and
UBSan, tree `3e82bf15`, produced by `netlab_device_coverage_tests` and
`sim/tools/opnet/port_rank.py`.

**What landed.** The reference's `oms_resource_manager`, the `oms_simple_cpu` it spawns, and
`ip_system_management`, `legacy_protocols` and `router_security`, with `oms_resource_support` and
`oms_bgutil` behind the CPU. Registry 92 -> 97, **D1 47 -> 50, D2 44 -> 46, D3 44 -> 46**, one
short 87 -> 91; the transceiver-free one-short figure is the control and stayed at 36.
`sim/docs/node-models.md` section 2a has the devices by name.

**How it was chosen.** `port_rank.py` is new: it compiles all 555 reference sources to objects,
takes each missing model's LINK closure from `nm` against the product's own archives, and ranks by
devices completed and brought to one short. Of 136 missing models only 18 shipped as `.pr.c`; one
completed any device and three more linked with nothing added. That was the tier. The tool's own
blind spot is a model created by name: `oms_resource_manager` read "+0 files" and needed six.

**What it cost, which is the part worth reading.** The first run of the CPU found four values or
declarations in OUR headers that were never the reference's, each of which every file ported
before had compiled against without noticing:

- `OPC_COMPCODE_SUCCESS`/`FAILURE` were 0/1 and `PrgC_Compcode_*` likewise. The kernel has -1/0 and
  1/0: failure is zero, success is not, and the reference tests a code as a condition. K55.
- `OPC_INTRPT_SCHED_CALL_ENDSIM` was infinity and nothing looked for it, so every procedure a
  ported model scheduled for the end of the run logged an error and never ran. K54. The process
  module has `schedule_call_at_endsim` now. The order was ours and wrong; it has since been
  measured on the reference and adopted (procedures first, as scheduled; then the interrupts).
- `op_ev_valid` answered true for an event that had already executed. The reference's CPU frees a
  block twice if that is so, and under ASan it did. K56, first fixed at the C boundary only and
  then in `kp::op_ev_valid` itself, to the meaning measured on the reference.
- Three declarations disagreed with the kernel's prototypes, and 52 procedures the shim refuses
  "for want of an analogue" have one in `kp.cpp`. K52;
  `sim/tools/opnet/census/no_analogue_vs_kp.py` lists them. They have since been read one by
  one: 33 wired, 17 refused each with its reason, 2 never the reference's.

**What is refused, by name.** A CPU in each of two partitions
(`netlab_refport_refuses_cpu_two_partitions`): four first-call caches in function statics, K50's
subject. Eight more `Oma_Ot_*` procedures, reached by `oms_bgutil.ex.c`'s report code. And
`oms_basetraf`, `oms_pipeline` and `ams_basetraf_supp` are compiled in for the link and are not
counted as ported: nothing runs them, and what they model needs a link or a demand object.

**What the CPU is not yet worth.** No client of it is ported. In the reference the jobs come from
`server_mgr`, the `gna_*` clients and `ip_dispatch`'s own CPU path; here they come from a test.

**Next by the same ranking**, re-measured after this tier: every remaining `.pr.c` model needs 40
or more files and the same 8 `Oma_Ot_*` names (`igrp` 43 files, completes 1 and brings 10 to one
short; `dhcp_mgr` 41, brings 35 to one short). 24 support files link against the product as it
stands with nothing added, twelve of them inside every one of those closures
(`oms_log_support`, `oms_rr`, `oms_dl`, `oms_buffer`, `oms_ptree`, `ip_rte_slot`, ...). Those
twelve are the next tier, and each needs a test that runs it before it counts. (They landed the
same day; the next section.)

## The support tier (2026-12-22, second round): twelve files, and three more things our shim had wrong

Branch `sim/tier-components-4`. Figures are from this machine, Debug with ASan and UBSan,
produced by `netlab_device_coverage_tests`, `netlab_refport_tests` and
`sim/tools/opnet/port_rank.py`; the pull request names the compiler and the tree for each.

**What landed.** The twelve support files that sat in every remaining model's link closure,
verbatim, each run by a test through a process (`sim/modules/refport/tests/test_tier4_support.cpp`,
`test_oms_ptree.cpp`, and `script_process.hpp`, a harness whose process runs a test's closures).
**No census figure moves** -- D1 50, D2 46, D3 46, one short 91, control 36 -- because none of the
twelve is a process model. `igrp`'s closure went from 43 files to 33 and is not within reach
(`sim/docs/node-models.md` section 2a has what is left).

**What the first callers found in OUR shim**, each a defect every earlier port had linked against:

- `prg_mem_copy` had the destination first. The kernel has the source first (K65; K33 fixed the
  `op_` spelling and left this one). `ip_addr_v4.ex.c` and `oms_dt.ex.c` were already calling it.
- `prg_string_hash_table_keys_get` handed out the table's own strings. The kernel's header says
  copies, and the callers free them (K66).
- `op_pk_encap_pk_access` took its second argument for a field name. It is a format name (K62;
  the points only the reference's kernel could answer were measured on 2026-12-22 and matched,
  and what is left is that copies of an outer packet share the nested one here).

**What is kept on purpose.** `ip_higher_layer_proto_id_find` asks the reference's table first and
this product's own for a label nobody registered, because the native transports do not register
(K63). `oms_dl` loads a vendor library that ships as a binary; `prg_dl_shobj_load` is refused by
name and a test checks that this is what a caller gets.

**The end of a run is now the reference's, measured** (K54, closed): end-of-simulation procedures
first, in the order they were scheduled across the whole network, then the endsim interrupts;
scheduling one from inside an endsim interrupt is the reference's recoverable error. The two
things the same probe measured and the first round left alone are reproduced since 2026-12-22:
the end executes a fixed number of things, so a procedure scheduled during it costs some module
its endsim interrupt (K59, closed), and **an event scheduled for exactly the duration is never
executed** (K60, closed) -- `kernel::Simulation::run_before` is the exclusive bound both front
ends use for their last step. K60 changes what every run executes: anything periodic whose
period divides the duration fires once less than it did, and nineteen assertions in seven suites that
had counted that last firing were changed, each with its reason beside it. `kp::op_ev_valid`
means pending or executing (K56, closed); a test that asks from outside a process asks the
module instead.

**K52 is closed by reading**: of the 52 procedures the shim refused although a KP of that name
existed, 33 are wired, 17 are refused each with its reason, 2 were never the reference's.
`sim/tools/opnet/census/no_analogue_vs_kp.py` prints all of them.

**The reference's constants are the kernel's since 2026-12-22** (K57, closed): 157 of the 338
names `opnet.h` and the `prg_*.h` headers share with the kernel's headers carried a number of
ours, and now none does. `sim/tools/opnet/census/constants_vs_kernel.py --table` prints every
name with its kernel header and line, both values, who names it and a class; `--emit-asserts`
and `--emit-kp-asserts` generate the two blocks of static assertions that hold the values. The
KP layer keeps `enum class` numbering of its own for seven families and the shim translates
each by name; nothing crosses by cast any more. Do not add a constant to those headers by
writing a number: run the tool. The object above a node is a fixed subnet named "top", as the
reference's is (K70, closed the same day after a count and a measurement; `ObjType::Network` is
gone).

**An installed ICI is the sender's object** (K58, closed 2026-12-22): 149 reference sites in
63 files destroy what `op_intrpt_ici ()` answered and 173 in 23 write to it, and inside a
partition both now reach the block the sender created. Across partitions the copy is a snapshot,
and a destroy or a write through it -- or a sender's write while the copy is in flight -- is
refused by name. A native C++ receiver under a ported sender still cannot destroy the sender's
block, and a `Packet*` handed over inside an ICI is still a copy (K77, open).

**Six files of `igrp`'s closure, and how far the rest is** (2026-12-22, branch
`sim/k58-and-igrp`): `oms_qm`, `oms_buffer_pk`, `oms_micro_sim`, `oms_routing_convergence`,
`igrp_notif_log_support` and `mpls_notif_log_support` are in `ref/src`, verbatim. Five are run by
`netlab_refport_tests [igrp_tier]` through a process -- a queuing system built the way the
reference's client builds one, FIFO and priority, with a pool that fills and drops; a
convergence that a second trigger extends; the two notification logs. `oms_micro_sim` is linked
because `oms_qm` calls it and is NOT counted as ported: all of it is behind background traffic
on a queue. No census figure moves. `igrp` now needs 27 files and 7 `Oma_Ot_*` names, and those
27 were compiled and linked outside the tree to find out what they cost
(`sim/docs/node-models.md` section 2a): they compile, and the link wants seven refusals and the
retirement of nine stand-ins of ours in `ref_ip_support.cpp`. Finding K78 holds what the six
files' own code gets wrong. Nothing in their tests leaned on the end-of-run order or a constant
that K60 and K57 changed: the one end-of-run dependence is the MPLS summary entry, written from
an `OPC_INTRPT_SCHED_CALL_ENDSIM` call, and it is asserted as it runs today.

**The 181 models that ship without C can be ported now** (2026-12-22, same branch). The
reference's own `op_mko -type pr` turns a `.pr.m` into its C form; 175 of the 181 were generated
in the VM (six have no states and the tool refuses them), and eight models that do ship a
`.pr.c` came out identical but for the stamp line. The files and their manifest are OUTSIDE the
repository, at `~/netlab-oracles/opnet/generated-pr/`, pending the owner's decision on the probe
sources; `port_rank.py --generated` reads them, and 125 of the 132 missing models now have C to
port (`sim/docs/node-models.md` section 2a has the top fifteen). Three are in: `tr_hub_proc`,
`fddi_hub_proc` (with `fddi_notif_log_support` and `fddi_support`) and `telecom_switch`.
D1 50 -> 64, D2 46 -> 60, one short 91 -> 77, transceiver-free one short still 36, registry 101.
Of the fourteen devices, the eight hubs are D3 on frames a test follows from one client through
the library hub to the next; the six telecom devices run and take a frame in and do nothing
with it, because their one process is empty in the reference.
On the merge with the token-ring devices' work (`tr_mac_interface`, one device) the census was
measured again, not added: registry 102, D1 65, D2 61, one short 76, control 36. The hub cases'
arrival pin went from 160 us to the link's 1 ms on that merge, because `Network::add_link` now
gives the link's rate to a transceiver that states none (finding K79, closed; the branch had
numbered it K73, which is main's); and the generator's driver now refuses
a batch the VM did not finish instead of recording its models as having no output, which is how
its first run lost 36.

`fddi_mac_v4`, the FDDI MAC, followed (generated the same way; it wanted `OPC_TIME_INVALID`,
added through the constants tool): registry 103, D1 77, D2 73, one short 65, control 36 --
the eight FDDI bridges and switches and the four `eth*_fddi*_tr*_switch_adv`. The MAC is run on
rings of its own and behind the reference's FDDI hub (`refport/tests/test_fddi_ring.cpp`); the
twelve devices joined to their twins bring their linked MACs up. Eight complete a spanning
tree since 2026-12-23 (finding K81, closed: one VM probe, `sim/tools/opnet/probes/k81-field-width/`,
measured that the reference stores an integer wider than its field whole, and the six reference
formats of the refport now do); the four FDDI switches stopped earlier in our bridge at a duplicate
address -3 until finding K72 closed on 2026-12-23 (the bridge module precedes the MACs in those
node models, and the kernel now runs one instant in the reference's order), and complete it too.
Findings K80 (what the MAC keeps at file scope, and `op_ev_time` now answering `OPC_TIME_INVALID`
for a handle `op_ev_valid` rejects -- read, not measured) and K82 (a 32-bit read of a 64-bit field,
found by the same probe) are open.

Four more on 2026-12-23, generated the same way: `fddi_mac_interface` completes `fddi_station_adv`
(registry 104, D1 78, D2 74, control 36; two stations on a link deliver each other's packets
after 14.9 us, the source's arithmetic), and `Plane` completes the HLA tutorial's `Plane` node
(registry 105, D1 79, D2 75, uncovered 81, **control 35** -- the first move of that figure: the
device has no transceiver). `Plane` runs until its first regular interrupt at 1 s, whose one
action, `op_ima_obj_pos_get`, is refused by name (`docs/node-models.md` 2a). Then
`ip_traf_gen` completes `ethernet_ip_station_adv` and `ppp_ip_station_adv` (registry 106, D1 81,
D2 77, control 35); with its default of no flows it registers and sinks what IP hands up, and a
configured flow is refused by name at `prg_tfile_name_list_get`, the first call of the
reference's `oms_dist_load` (`refport/ref/src/oms_dist_support.ex.c:525`).
And `ip_vpn_config` completes the two VPN configuration objects (registry 107, D1 83, D2 79,
uncovered 79, control 33); with no tunnel it publishes the per-router tunnel maximum and stops in
`parse`. `rpg_dispatcher` and `wlan_dispatch` were not reached this round: each needs a child
model as well (`rpg_mgr`; `wlan_mac_hcf`, and `wlan_mac`, of which this product has its own
and not the reference's).

Then, on `sim/dist-and-dispatch` (2026-12-23): **the distribution loader runs.** The
installation's 22 `.pd.s` files are not in our extraction (the VM image holds them), so
`prg_tfile_name_list_get` for the simulation PDFs answers their 22 names, the
list and order a probe of the reference returned (`tools/opnet/probes/geo-pdf/run.txt`); every
reference model that loads an `oms_dist` distribution gets past `oms_dist_support.ex.c:525`
(callers: 3 ported files, 26 of 183 generated and 31 of 172 shipped `.pr.c`, 5 of 383 shipped
`.ex.c`). `ip_traf_gen`'s configured flows run. **The Raw Packet Generator** -- `rpg_dispatcher`,
`rpg_mgr`, `rpg_flow`, `rpg_source`, `rpg_onoff_source` -- completes three devices (on the
branch: registry 112, D1 86, D2 81, one short 56, partial 236, control 33, `ran` 70 and 1853;
measured on its merge with main at `1b2e0c4f`: registry 126, D1 104, D2 92, one short 38, partial
230, uncovered 67, control 23, refused 12, `ran` 71 and 1855; and on its merge with main at
`eb39edd2`, after #312 mapped the coax bus transceivers: D2 97, refused 7, `ran` 76, the rest
unchanged). And
**`op_ima_obj_pos_get` is no longer refused** in the C shim: it answers the reference's six
results, measured on the reference by the same probe, from the position the registry now copies
from the document onto each node (finding K84). `wlan_dispatch` stays blocked: the reference's
`wlan_mac` and `wlan_mac_hcf` call `op_prg_mt_mutex_create` (`wlan_mac.pr.c:1622`,
`wlan_mac_hcf.pr.c:1834`) and `op_pk_fd_set_ptr` (K6), both refused, so the comparison with ours
was not made.
**Since 2026-12-24 (branch `sim/wlan-mac`) it is not.** The reference's `wlan_dispatch`,
`wlan_mac`, `wlan_mac_hcf` and `wlan_mac_interface` are ported; reference code that creates a
model by name gets `ref:<name>` first (`sim/docs/process.md` section 5). The validation case
`wlan-dcf-two-station-refmac` runs the reference's MAC in this kernel against the reference's
capture, and all 29 statistics agree. The wireless module's MAC agrees on 22 of the same 29, so
the other seven are that MAC's (W40-W43, W47). It needs the reference's order of one instant,
the kernel's since K72 closed. Findings K111-K115 cover it; K115 is wider than WLAN: 1285 of the library's 3039
statistic wires have their rising edge disabled in the reference, and the device library builds
every wire with both edges. The census: `wlan_station_adv` and `wlan_eth_bridge_adv` are
D1 and refused at their radio statistic wires.

**Open, and worth knowing before the next tier.** The twelve files add file-scope state of their own -- the protocol
table, the route-record callback table, the path tables, the first-call caches in
`ip_sim_attr_cache` -- which is K50's subject and was left to the change that owns it.

**The flow gate caught what a `-Werror` compile line does not.** Three
`-Wconditional-uninitialized` sites in the twelve files, found by `netlab_refport_flow_gate` on
its first run and not by the build. Each was read: `oms_buffer_dequeue` writes a delay deviation
it never computed to a pool that collects the statistic over a buffer that does not (K68, the
reference's own, open); the two in `oms_ptree.ex.c` cannot be reached, and
`tests/flow_gate_baseline.txt` says why. The same first Clang build refused `opnet.h`'s open
parameter list for the packet-field copy procedure under `-Wstrict-prototypes`, which GCC does
not enable; the list is open on purpose and the diagnostic is silenced at that one typedef.

**Each test was turned red before it counted.** Thirty-one edits in five batches -- one per
tier case, one per wired procedure's case, and the end-order, `op_ev_valid`, `prg_mem_copy`,
keys and encapsulation-search fixes undone one at a time -- each run in its own process. Two
cases stayed green on the first pass and were strengthened rather than excused: `oms_buffer`'s
only case never reached the insertion search (a buffer made with the pool's criteria procedure
has none), so a second case now drives it with a criteria procedure of its own; and the
segmentation-buffer case's mutation was replaced by one that changes the unit its size argument
is read in.

## Status (2026-12-21, after 213 merged pull requests)

**The simulator.** 28 modules on `main`: core, kernel, rng, results, model, packet, netaddr,
netmodel, process (waves 1-2), ethernet, arp, ip, udp, tcp, apps, cli, validate (wave 3),
rtesupport, rip, ospf, bgp, eigrp, isis, mpls, multicast (wave 4), atm, framerelay, wireless
(wave 5), plus `sim/ui` (waves 6a-6c): `sim/ui/core`, Qt-free, and under `sim/ui/app` the frame,
canvas, run dialog, node editor and process editor.

**Measured on 2026-12-21, on this machine:** 326 760 lines of our own C++ and headers, and
28 650 lines of the reference's own C and headers carried verbatim under
`sim/modules/refport/ref/`. 44 ctest suites. The whole suite is about 3150 s; two cases dominate
it (`netlab_validate_suite` ~756 s, `netlab_validate_case_eth_coax_collisions` ~1158 s) and are
excluded with `-E "collisions|validate_suite"` while iterating. **There is no `ospf_convergence`
test.** Those figures are of that date. Since 2026-12-23 there is no single `netlab_validate_suite`
either: the suite is ten tests, one per case, `netlab_validate_suite_<case>`, so `ospf-convergence`
is `netlab_validate_suite_ospf-convergence` and can be run or skipped by itself. The ten, the coax
gate and the 21 `netlab_validate_suite_long_wlan_pcf_vs_dcf*` tests carry the label `long`. Since
2026-12-30 they run from a Release tree with `ctest -L "long|agreement"` (`CLAUDE.md`, Building;
`sim/docs/validation.md`, section 7.3).

**The port of the reference's own code** (`sim/modules/refport/`, opened after the clean-room rule
was lifted on 2026-12-18):

| measure | value | what it means |
|---|---|---|
| preprocesses (`cpp`) | 484 / 555 | the file's includes resolve |
| **compiles (`syntax`)** | **473 / 555** | and it type-checks. The ceiling under the build's flags is also 473. |
| &nbsp;&nbsp;of which `.pr.c` | 158 / 172 | process models, the ones that become behaviour |
| **ported** | **11** | compiled INTO the product and exercised by a test |
| registered models | 2 | `sink`, `ip_encap_v4` -- running inside the simulator |
| reference headers verbatim | 55 | in `ref/include/` |

**Only the third row counts as work delivered.** `AGENTS.md` §6 exists because the first two are
easy to mistake for it. `sim/tools/opnet/port_gap.py` measures all of them and **its defines must
match `CMakeLists.txt`** -- they are defaults in the tool, not `--cflags`, precisely so the tool
and the build cannot describe different trees; that invariant has broken twice.

**The KP layer:** 246 implemented, 79 adapted, 4 partial, 20 unimplemented of 349
(`sim/docs/process-kp-coverage.md`, regenerated 2026-12-23 on `sim/radio-objects`: the receiver
group and transmission data KPs, finding K110, the structure-field KPs, K6, and `op_pk_fd_type`).
Seven of the 20 are the External System Interface, which is
**refused by name, not pending** (#249, 2026-12-22): 0 of the 555 reference sources call it and 0
of the 404 node models hold an esys module. `sim/docs/process.md` section 13.1 has the counts, the
five places the refusal stands and what implementing it would take.

**The device library:** 404 node models read; `have.size()==90` process models, **D1 33**
model-complete, **D2 30** buildable, **D3 30** exercised. 95 devices are exactly one model short
and 80 of those reach D2 the moment it lands. `tr_mac_op_v2` is the single best port: +14 devices,
all 14 buildable. `dhcp_mgr` blocks 187 and completes none.

**The register:** `sim/docs/reference-findings.md`, **16 open**, held to its own declared count by
`netlab_reference_findings_tests` against the live file.

All suites pass under GCC 15 + ASan/UBSan on the merged trunk. The UI suites need
`-DNETLAB_BUILD_UI=ON` and run headless under `QT_QPA_PLATFORM=offscreen`; the default is OFF and
then the configure never calls `find_package(Qt6)`, so the simulator builds on a machine with no Qt
at all.

### Wave 6b (2026-12-12): the first two editors, and a merge that created a defect
Six agents, same shape as 6a: a builder and two independent adversarial reviewers for each of two
pieces - the project canvas (`sim/ui/app/canvas`, `sim/docs/ui-canvas.md`) and the run dialog with
the results viewer (`sim/ui/app/run`, `sim/docs/ui-run.md`). 29 defects found, 27 fixed. Merged as
six pull requests, #77 to #82. Every agent took its own worktree, which is the 6a lesson held.

This is the wave that made the interface usable end to end, and that was checked by hand rather
than only by a test: `netlab pack sim/modules/model/tests/data/sample.json --out studio-check.nlm`
produced a 6160-byte file, `QT_QPA_PLATFORM=offscreen netlab-studio studio-check.nlm` opened it
with no diagnostic, and the negative control - 19 bytes of text named `.nlm` - was refused by name
("not an .nlm file (missing identifier)") and exited at once. The control is what makes the first
result mean anything.

The figures the cost lens produced, each measured on this machine and each a thing no test failed
on:

| | before | after |
|---|---|---|
| `Select all` + `Delete` on 5908 objects | 337 624 ms, 5908 undo entries | 6189 ms, 1 entry |
| a placement click into a 4000-node scope | 575 ms | 52 ms |
| one edit in a document 4000 subnets deep | 1631 ms | 39 ms |
| one edit in the run dialog | 875 ms | rebuilds only what changed |
| 100 open/edit/undo/redo/reload sessions | 2.57 GB, 80 000 leaked combo boxes | flat |

Two more the lens found that are not about speed at all: a destructor that ran against a
controller which had already gone - a segmentation fault in an optimised build and invisible to
ASan in the development one - and **Return in any text field of the run dialog saved the document
and started a simulation**, because the dialog's default button ate the keystroke.

**What is new this wave, and the reason the method is written down rather than just used: the
merge itself created a defect.** The cost review's "do not rebuild a widget that would come out
the same" put back the correctness review's "a refused edit must put the dialog back". Both
branches' suites passed; the correctness review's own case - `a refused edit puts the dialog back
from the model` - failed on the merged tree, `CHECK(after->checkState() == Qt::Checked)` reading
`0 == 2`. The fix was to name the invariant the optimisation had broken: each cache is a claim
about what the WIDGETS are showing, and that claim is false at exactly one moment, a refusal - so
`report_refusal` forgets every cache before it rebuilds. The same merge also restored an int64
overflow in the series plot that the correctness review had fixed, while renaming the variables
around it; the resolution took the cost review's names and the correctness review's arithmetic.
That is three merges in two waves where only a build and a run of the MERGED tree found the
defect, and it is why no branch's own green suite is accepted as evidence here.

One finding of this wave is about the reviews themselves: the canvas cost reviewer found the
frame's attribute sheet quadratic in the size of the model SCHEMA *and* found that the frame's own
cost test could not have seen it, because it grew the wrong dimension. A review that finds a
previous review's test inadequate is the only thing that catches a test which measures the wrong
axis.

### Wave 6a (2026-12-11): the interface's first two layers
Six agents: a builder and two independent adversarial reviewers for each of two pieces, one
reading for correctness and the editor contract, one for cost, scale, hostile input and lifetime.
38 defects found, 34 fixed on the branches; the remaining four are listed in the pieces'
documents. Merged as six pull requests, #68 to #73.

The layering is the decision everything else follows from. `sim/ui/core` is **Qt-free**: the
document, the command stack, every editing rule, hit-testing as geometry over the model, the
palette, the FSM <-> state-table codec, and the run driver. `sim/ui/app/frame` is the Qt 6 window,
and an editor's whole access to the document is three functions - `model()`, `validity()`,
`submit(command)`. There is no non-const `model::Model` anywhere an editor can reach, so "an
editor must not mutate the model" is not a rule an author has to remember; it is a thing the
types do not let them write. An edit the command set cannot express is a new command in
`sim/ui/core`, with its own tests, never a back door in the app layer.

What this wave's method produced that a single pass would not have:

- the two reviewers of a piece reached the **same defect independently** three times - a cyclic
  subnet parent chain hanging the editor (`QTreeWidgetItem::addChild` never returns once the item
  graph closes a cycle, verified against Qt 6.10.2 with two bare items and no NetLab code),
  `nan` typed into a double attribute making the document unsaveable, and the inspector's
  row-set check;
- **twice the two fixes corrected each other**, and in the row-set check either side alone
  reintroduced the other's defect;
- once git merged the two sides **silently and wrongly**: both suites passed on their branches
  and the merge did not compile, because one review added a caller of a helper while the other
  changed that helper's signature for speed. Only a build of the merged tree caught it;
- one review's test, written to PIN a defect it had left open because the fix belonged in the
  other layer, FAILED on the merge - because the other layer's reviewer had found the same defect
  from the inside and fixed it. The test now asserts the fix.

Nothing was measured in this layer before this wave, and the figures are the reason the
robustness lens exists: one click on an ordinary 2000-node project cost **35 ms**, a long list
attribute took **430 s** to show, and the attribute inspector was quadratic in the SIZE OF THE
MODEL SCHEMA - a cost that arrives with the model library rather than with anything the user did.
None of those failed a test.

### Wave 5 (2026-12-11): atm, framerelay, wireless
Nine agents: one builder and two independent adversarial reviewers per module, one reading for
reference fidelity and one for determinism, concurrency and cost. The reviewers found 86 defects
between them and fixed 57. Each module is self-contained - its own directory under sim/modules
and one document - so the three builders made no shared-file edits at all.

The method's result worth recording: **the two reviewers of a module arrived at the same defect,
independently, six times** - once in framerelay, four times in atm, twice in wireless - and
twice their fixes corrected each other when merged:

- framerelay: both found the Tc measurement interval being closed twice when a frame and the Tc
  timer land on the same picosecond. The determinism review's fix was taken (it adds a one-shot
  guard on the boundary), but its OTHER branch was wrong, and the fidelity review's own test
  caught it on the merged tree: an early, off-lattice timer moved the anchor into the future and
  skipped the real boundary ahead. Neither review alone would have found that.
- atm: both found that the connection lookup delay was never charged to a cell - `lookup_delay`
  had been a tested getter since the module was written while a switch configured
  `vc_lookup=6us` behaved exactly like one configured with zero. The determinism review's fix was
  taken because it saw that a cheap VP lookup started later can finish BEFORE an expensive VC
  lookup started earlier, so the n-th lookup interrupt need not belong to the n-th cell. Its
  `[[nodiscard]]` on `AtmBuilder::connect` then broke five setup calls in the fidelity review's
  own tests, which now assert the result rather than discard it.
- wireless: both found `wrap_azimuth` subtracting 360 in a loop - about 2.8 million iterations
  for a boresight of 1e9 degrees and non-terminating at 1e300, with nothing anywhere validating
  an orientation. And both found the same RNG key-space collision, from different directions.

The wireless fidelity reviewer's sentence about what it found is the one to keep in mind for
every module here: five of its six behavioural defects "were invisible precisely because the
module's own tests measured its own counters rather than what the reference reports".

Two pieces of the wave-5 task are NOT delivered, and both are one gap rather than three:
`netlab` CLI integration and `netmodel` node/link types for the new modules. The CLI instantiates
`netmodel::ProcessBehaviour` models while every protocol module in this tree is a
`process::Process` FSM, and no protocol module registers with the CLI today. It is an
architectural seam, not an ATM, Frame Relay or wireless omission, and it is the first thing to
settle before a scenario can be built from the command line. `sim/docs/atm.md` section 16 states
it as items 8 and 9.

Wave 4 ran 56 agents: 8 spec writers, 8 independent fact-checkers (201 corrections to the specs
before a line of code was written), then builder + 3 adversarial reviewers + fixer per module
(185 findings, 180 fixed).

Merge notes (tag `pre-wave4` is the base):
- `ip`: two branches solved "a routing protocol must receive its own control packets" differently.
  Resolved toward per-interface group membership, which is what the real model does
  (`ip_rte_default_mcast_addr_register` registers 224.0.0.1 on every multicast-enabled interface
  and 224.0.0.2 / 224.0.0.13 in addition on a multicast router). EIGRP now registers 224.0.0.10
  itself instead of relying on a blanket link-local delivery rule.
- `sim/docs/process-kp-coverage.md` is generated; each branch regenerated it against its own
  subset, so the union needed one more regeneration.

### Validation status (2026-12-10, after the six validation cases were integrated)
**Eleven validation cases, nine of them compared against the reference simulator.** Six case
branches were integrated into `sim/foundation` in this order: `eth-coax-collisions`,
`eth-switched-lan`, `ip-forward-chain`, `udp-app-throughput`, `rip-convergence`,
`ospf-convergence`; the `mm1-queue` capture is the seventh and is on branch
`sim/case-mm1-queue`, waiting to be merged with the two other case branches in flight. With
`eth-coax-bus-csmacd` and `tcp-transfer`, which were already here, the catalogue is:

| case | reference | verdict |
|---|---|---|
| `eth-coax-bus-csmacd` | reference simulator, 10 seeds | 4 pass |
| `eth-coax-collisions` | reference simulator, 20 seeds | **6 pass, 0 fail, 4 inconclusive** |
| `eth-switched-lan` | reference simulator, 10 seeds | 6 pass |
| `ip-forward-chain` | reference simulator, 10 seeds | 7 pass |
| `udp-app-throughput` | reference simulator, 10 seeds | 9 pass |
| `tcp-transfer` | reference simulator, 10 seeds | 8 pass |
| `rip-convergence` | reference simulator, 60 seeds, two channels | 72 pass |
| `ospf-convergence` | reference simulator, 10 seeds | 8 pass |
| `ptp-link-throughput-delay` | reference simulator, 10 seeds | 9 pass (7 until issue N-V2 closed on 2026-12-12) |
| `aloha-bus-collisions` | reference simulator, 24 seeds, three offered loads | 12 pass |
| `mm1-queue` | reference simulator, 60 seeds, and the M/G/1 closed form under all six | 6 pass |

Nothing is pending any more: every shipped case has a runner and an analytic reference.

**The one case that does not fully AGREE is `eth-coax-collisions`, and what is left of it is one
number.** Until 2026-12-10 our stations collided about 6.5x less often than the reference's at the
same offered load, the attempts per frame were 11 % and 44 % lower and the loaded-point frame delay
2.6x smaller, while the offered and carried traffic agreed to 0.3 %. The cause was isolated by the
audit (case notes section 10) and **fixed on 2026-12-11** in the ethernet module, against IEEE
802.3 clause 4.2.3.2.1 rather than against the reference's numbers: a station whose interframe gap
expires at the instant a carrier reaches its tap must transmit, because that instant is the end of
the gap's Part 2. Issue **E-V6** in `sim/docs/ethernet.md` has the clause, the rule and the tests;
case notes **section 11** has the before-and-after.

The collision counts went from -85 % to -2 %, the attempts per frame to -0.1 % and -1.0 %, the
light-load frame delay from the case's one `inconclusive` to a pass, and no band, seed, window,
reduction or reference file moved. **One residual is open**: the loaded-point frame delay is about
a tenth low - we now collide at the reference's rate and still deliver a frame sooner, so what
differs is how long a frame WAITS. Three candidates are ranked in case notes section 11, and
`Ethcoax.Deference Time (sec)` is the statistic that would separate them; adding it to the case is
the next piece of work.

**The deference model's own shape was tried against that residual on 2026-12-17 and did not close
it.** `eth_defer_v2` had two states where the reference's has seven, and it could not see the MAC's
frame-waiting wire, so its release at the end of an interframe gap was unconditional where the
reference's is a decision; it now has the seven states, both wires, the reference's meaning for
`Ethcoax.Frame Waiting` and the reference's running-total `Ethcoax.Deference Time (sec)` (section 2
of `sim/docs/ethernet.md`, "The coax deference process"). The loaded delay read -12.13 % against
-10.33 %, which at twenty seeds the case cannot distinguish from no change at all (the two 95 %
confidence intervals each contain the other's point estimate), and the summary moved from
`6 pass, 0 fail, 4 inconclusive` to `4 pass, 0 fail, 6 inconclusive` because two light-point lines
slipped inside their bands when a new statistic wire shifted same-time event ordering. **So the
next step on that residual is NOT another model change: it is more seeds, or a statistic that is
not the delay** - case notes section 13 has both measurements and the argument.

Two ctest gates, and the second one is a gate on that disagreement:
- `netlab_validate_suite` runs the ten agreeing cases over their full seed lists with
  `--require-pass 141` (= 9 + 6 + 12 + 4 + 6 + 7 + 8 + 9 + 72 + 8; it was 139 until N-V2 closed
  on 2026-12-12 and took `ptp-link-throughput-delay` from 7 statistics to 9). The cases are NAMED on the
  command line so that none can join or leave the gate silently. MEASURED: 572 s alone.
- `netlab_validate_case_eth_coax_collisions` runs the loaded coax case and asserts its exact
  summary line - `4 pass, 0 fail, 6 inconclusive, 0 without reference, 0 error` since 2026-12-17,
  `6 pass, 0 fail, 4 inconclusive` before it - through
  `PASS_REGULAR_EXPRESSION`, so any movement in either direction fails the test until someone
  updates the line with the case notes. It stays out of the suite gate while any comparison is
  unresolved: `run` exits 2 on an inconclusive verdict. MEASURED: 768 s alone before the E-V6 fix;
  after it, through ctest on a machine carrying six other agents, **2364 s under GCC and 1706 s
  under Clang** (3200 s for a standalone run at the top of that load). The case is intrinsically
  more expensive now that our stations collide, and its TIMEOUT is 7200 s because 2400 s was not
  enough under either compiler.

Other open disagreements the captures produced: **I-V2** (`sim/docs/ip.md`), **A-V1** (`sim/docs/apps.md`), **issues 14-16**
(`sim/docs/tcp.md`), **R-V2** (`sim/docs/rip.md`, R-V1 closed as not reproducible) and **O-V2**
(`sim/docs/ospf.md`). `sim/docs/validation.md` is the index: section 6 holds the four comparisons
written up inline, sections 14-17 the four that also established something about the capture route
(`ip-forward-chain`, `udp-app-throughput`, the OT routing-table channel with `rip-convergence`,
and `ospf-convergence`), and section 11 is the honest list of what is still not compared.

Two cross-branch constraints to know about:
- `ValidationCase::validate()` (from the RIP branch) refuses a case that has a reference scenario
  and an arithmetic seed list, because the reference's first random draw is affine in the seed
  (validation.md 12.1), unless the case fills in `seeds_arithmetic_ok` with the reason it cannot
  matter. Five integrated cases use the 1, 9001, 17001, ... list and now carry that reason; four
  of them can say "every compared statistic has zero spread on both sides", `tcp-transfer`
  bounds the one random term it has, and `eth-coax-collisions` and `ospf-convergence` cannot say
  it at all - they bound the effect instead and record the re-capture over a sampled seed list as
  an open item. `CaseCatalogue::add` drops an invalid case SILENTLY, so the catalogue test's id
  list is what catches this; it is worth knowing before debugging a vanished case.
- "no closed form" is declared in two places that have to agree: the reference file's
  `meta no-closed-form` line (which names the keys, so a statistic cannot go missing silently)
  and `StatTarget::no_closed_form` in the case. The flag cannot be set on a derived statistic -
  `validate()` refuses it - so rip-convergence's four convergence times are declared in the file
  only; the test asserts flag => declared, and not the converse.

### The reference simulator now runs, and the first comparison passes
Its VM had no C compiler, so no simulation had ever run. Visual C++ 2005 (VC8) was installed into
`C:\Visual8` and the Windows SDK headers/libraries into `C:\Visual8\VC\PlatformSDK`; the
repository builds and `op_runsim` works. Scenarios are created BY PROGRAM through External Model
Access (`op_mkema`), not in the GUI: the generators live in `~/netlab-oracles/opnet/ema/`, never
in this repo. `sim/validation/reference/eth-coax-bus-csmacd/opnet.ref` holds the first real
reference numbers (10 seeds), and `netlab-validate run eth-coax-bus-csmacd` reports 4 pass,
0 fail against them. `sim/docs/validation.md` sections 6 and 13 record what was measured.
**E-V5, E-V7 and E-V8 are FIXED (2026-12-10, branch `sim/ethernet-fidelity-fixes`)**: the three
shape differences the captures found inside statistics that no reduction compares - the coax `Load`
level, the station MAC's third `Traffic Received` row, and the end-of-run flush of the rate
statistics. All three are pinned by row, value and instant in
`sim/modules/ethernet/tests/test_stat_shape.cpp`, and no case's reduction had to change (every
reader in the tree uses `sum` or `sum-per-time`, both invariant under all three). The lesson they
share is still the standing one: **read a capture as a series before reducing it.**
ns-3 3.46 is installed on the server as a second, independent oracle; its probes also live
outside the repo (GPL), only numbers come in.

## Wave 6c (2026-12-17): authoring, and one defect the suite could not see

What this wave set out to do was close the author's side of the reference's workflow: in OPNET a
person sits down, makes a model, places its parts, writes the code inside a state, compiles it and
is shown the error on the state it belongs to. None of that existed here. All four changes were
built in parallel, each in its own worktree, and each was re-verified on the merged tree rather
than only on its branch.

**#105 - the code editor and where a compiler error lands.** One window per block, with its own
File and Edit menus, a line-number gutter, lexer colouring and a caret-line status bar, several
blocks open at once behind the diagram. The buffer has its own undo stack, so typing never reaches
the document's: an FSM command carries the whole previous state table, 334 KiB at 200 states, so
400 keystrokes on the document's stack would be 130 MB for one block. A test types ten characters
with real key events and requires `Document::can_undo()` to still be false; one Apply later it is
true, and one undo takes the whole block back. Open item 7 was decided: *all three* gestures commit
- Apply, focus loss, closing - and a refused commit never completes the gesture that asked for it,
so the buffer is never discarded in silence. A diagnostic is placed through the
`#line 1 "<origin>/<owner>.<kind>"` tags `generate()` already emits, so nothing is recomputed: the
quoted line *is* the author's line.

**#106 - creating, deleting and renaming models.** Nine commands in `sim/ui/core`. Each `Add`
checks only the name and hands the definition to the loader: `sim/modules/model` grew
`validate_process_model`/`validate_node_model`/`validate_packet_format`, implemented by the very
functions `model::validate` runs over a whole document, so there is no second copy of a rule to
drift. Deleting a referenced definition is **refused, not cascaded** - a cascade could not leave a
valid document in two of the three cases, a processor having to name a process model.

The find: **a process model's name also sits inside its own state table.** A rename that left it
behind produced a document that validates, saves and loads, and whose module finds no model at run
time - and `model::validate` cannot catch it, a state table being an opaque `Value` tree to it.

**#107 - module and state positions stored in the model.** `Module::{x,y,has_position}` (.nlm
format minor 1) and `StateDef::{x,y,has_position}` (fsm_version 3), moved by `MoveModule`/
`MoveState`, one undo entry per drag. The computed layouts are kept as the *starting* arrangement,
not a fallback, so there is never a model being drawn whose geometry is unknown. Open item 6 was
decided: the layout unit and the object's centre, clamped on write and only guarded on read
(clamping on read would change the bytes of a document nobody touched), optional per object so a
module added to an arranged 64-port switch is placed by the engine while its 192 neighbours keep
their places, and `Arrange automatically` kept because it is one undo entry that restores every
previous position including which objects had none. Measured: that 193-module switch is over
10 000 layout units wide under the band layout and under 1000 placed by hand.

**#108 - one declaration per shared format.** This one was not planned; it came out of checking an
open item. A format is found by name, several modules of one stack declare the same one, and each
of them yielded to whatever was registered first *without looking at it*. Where two declarations
disagreed the module that registered second wrote fields the registered format did not have,
`set_*` returned an error the call site discarded, and the reader read a field that had never been
set. A census of all of it: **21 names are declared by more than one module, 12 agreed and 9 did
not.** The `inet_*` pair was fixed, because that one lost a destination address in *both*
registration orders - which is the real reason BGP could not ride the real `ip` module, and not the
reason `sim/docs/bgp.md` gave. `FormatRegistry::add_shared` now refuses a disagreeing declaration,
and `netlab_format_agreement_tests` pins the remaining 7 by name, exactly in both directions.
See sim/docs/validation.md section 23.

Two things this wave is worth remembering for:

- **The open item was wrong about its own defect.** `bgp.md` said "`tcp` writes a string,
  `ip_encap` reads an integer". `ip_encap` had read either form all along; the fault was two
  different field *lists* under one name. An open item is a hypothesis, and this is the second time
  in two waves that reading the reference file settled one that a grep had mis-stated (the first
  was `atm.md` item 35).
- **A branch's own green suite is still not evidence, and this time it was the full suite that
  mattered.** #108 passed every fast suite and broke three slow ones: the same stand-in for
  `ip_encap` is copied in `tcp/tests`, `bgp/tests` and `validate/src`, all three read the address as
  an integer, and all three broke at once. One relay pattern, three copies.

## Next steps (2026-12-21)

The lists this section carried before -- "0a. the disagreement register ... 42 open", "0b. the rest
of the modules", waves 4 and 5 -- described the project before the clean-room rule was lifted and
are kept below as history under **Superseded**. 42 of those findings are closed; 16 are open. Waves
4 and 5 shipped.

**What the work is now, worst first.**

1. **W21 -- the propagation velocity, and it needs its own wave.** Every reference pipeline stage
   uses `3.0E+08` (`dra_propdel.ps.c:19` `PROP_VELOCITY`, `dra_power.ps.c:25` `C`); we use
   299 792 458 in one line, `netmodel/include/netlab/netmodel/geometry.hpp:11`, read at
   `netmodel/src/pipeline.cpp:153,188,292,293` and `wireless/src/pipeline.cpp:138`. c differs by
   **0.0692 %**: propagation delay by 2.3 ps at 1 m, **230.8 ps at 100 m**, 2307.6 ps at 1 km,
   11 538 ps at 5 km; lambda at 2.4 GHz 0.124913524 m against 0.125, so received power by
   **+0.0060 dB**. For scale, **W15 was refused over 1 ps**. It is one line that every radio figure
   in this repository rests on -- the DCF curve, `validation.md` §30, `wireless.md` §6.1 -- and the
   DCF point sits at 0.039899 against a 0.040 band, so changing it may push that out of band. Its
   wave changes the line and **re-measures every published radio figure on this machine**. Do not
   fold it into another change.

2. **The next ported model is `tr_mac_op_v2`:** +14 devices, all 14 buildable (D1 33 → 47,
   D2 30 → 44). All 18 reachable models together: D1 → 125, D2 → 122. **Not one of the 36
   one-model-short transceiver-free devices' models is reachable** -- all are `.pr.m`-only, so that
   queue is closed until the `.pr.m` path exists. `dhcp_mgr` blocks 187 and completes none; do not
   port it expecting devices.

3. **Two figures published the same day disagree and nothing downstream is safe until they do
   not.** `syntax` is 473/555 by #216 and 469/555 by the device wave, with `.pr.c` 158/172 agreeing
   exactly on both sides. One of the two measures something different -- most likely an include
   path or a stale header set.

4. **A hang in `sim/modules/ethernet/`.** `ethernet_hub_v2::pk_send_enter` repeats only to
   `clients_`, discovered behind its ports at initialisation; attach a non-MAC module
   (`eth_sink_v2`) behind a transmitter and the hub treats it as a client and **the run spins at a
   fixed simulation time**. Bisected: feeder-only passes, drain-only passes, both together hang.

5. **Multi-channel `ptp`, `bus` and `radio` transceivers**, each refused by name with its reason:
   the bus and radio media live on a *link* object that a device document cannot carry.
   `ethernet_station_adv`'s four channels is the open question from §3.

6. **Carried, smaller:** wire the BGP harness to the real `ip` module; record in `framerelay.md`
   what `atm.md` §15a records; re-make `eth-coax-collisions` and `ospf-convergence` over a sampled
   seed list rather than an arithmetic one (item 3 under Superseded has the recipe); take a clean
   copy of the OPNET VM; run a memory test on an idle machine.

7. **Keep `sim/docs/*.md` and `process-kp-coverage.md` in step with the code.** Each module's own
   open items are at the end of its document.

### What keeps going wrong, and what to do about it

These are not aspirations. Each one has cost this project a defect or a wrong published number.

- **A branch's own green suite is not evidence.** **Seven** defects have now appeared only on the
  *merged* tree while both branches passed. The seventh is the sharpest: #216 and another branch
  each found the same missing `-DOPD_PARALLEL` and each fixed it its own way, git kept **both**
  halves, and the harness could not run at all -- **both branches were right and the merge was
  wrong anyway**. Build and run the merge, every time, under both compilers.
- **"The merged tree builds" means under every compiler the contract names.** Four times Clang has
  reported errors -- 7, 54, and two smaller sets -- that GCC reports as zero on the same tree.
- **A check that cannot fail is not a check.** `ninja ... | grep ... | head` returned exit 0 while
  the build had failed, because `head` closed the pipe. K14 was the same shape: a green ASan+UBSan
  run that was never *able* to go red on uninitialised reads of live automatic objects. A `git add
  -A` committed 1305 files of CMake output and was caught only by a human reading `git show
  --stat`. `sim/tools/hooks/pre-commit` now refuses build output by its CMake contents rather than
  by directory name, in every worktree; install it with `sh sim/tools/hooks/install.sh`.
- **Never publish a number from a tree that is not the tree under test.** It has happened through a
  stale branch, through a shared scratch directory holding another agent's stub headers, and
  through a harness whose defines did not match the build's.
- **Any non-reproducing toolchain or sanitizer crash is probably this machine.** Retry once, and
  say the green came from two runs.

## Superseded (kept as history)

### The next steps as they stood before 2026-12-21

**0a. The disagreement register (2026-12-18).** [As it stood then. 42 of these are now closed and
16 are open; five of the five named "worst first" below are among the closed.]
`sim/docs/reference-findings.md` holds 42 open
disagreements with the reference, found by five readings of its C the day the clean-room rule was
lifted, and `netlab_reference_findings_tests` holds the file to its own count so the list can only
shrink. Three entries are verified by hand; the rest are one reading's claim, and two claims made
the same day with equal confidence were wrong -- so **verify before acting**. Worst first: I1 (LLQ
drops everything past the congestion threshold), A2 (the CLP thresholds are nested percentages and
our defaults invert the ordering), A1 (strict priority where the reference's default is round
robin), I2 (recursive next hops rejected outright), B3 (a withdrawn redistributed route is never
withdrawn from peers). Closing one means deleting its entry, lowering the count and landing the
behaviour test, in one change.

**0b. The rest of the modules.** Five of twenty-eight were read. `tcp`, `rip`, `eigrp`, `mpls`,
`arp`, `apps`, `framerelay`, `multicast`, `wireless`, `udp`, `rtesupport` and the `process`/`kernel`
KP layer have not been. Five modules produced 43 findings; the register is not the measure of how
far this project is from 1:1, only of how far the part that has been read is.
0. **The devices (2026-12-18).** The reference's 404 node models can now be read mechanically --
   `Ema_Model_Code_Gen` emits a program that recreates any model, and the extractor under
   `~/netlab-oracles/opnet/ema/` turns that into the module list, each module's process model, the
   stream wiring with both indices, the statistic wires and the transceiver channel counts.
   Thirty-one devices are read and recorded in `sim/docs/node-models.md`. They confirmed
   `spec-ethernet-arp.md`'s ethernet node structure except for one line that was wrong -- the
   MAC's transceiver streams are index 2, not 0, now fixed in the builder and pinned by a test --
   found a second and bigger disagreement in Frame Relay, and left one question open
   (`ethernet_station_adv`'s four transceiver channels). Four pieces of work follow, in this order:
   - **The FRAD's stream layout.** `fr_access` reads `op_intrpt_strm()` with the higher layer on
     stream 0 and port *p* on stream *p*+1; `fr4_station_adv` has port *p* on stream *p* and the
     application on stream N, the port count. The index is load-bearing here -- the process model
     reads the number rather than discovering what is at the far end -- so the model and the
     builder change together. See `node-models.md` section 4a, and do not trust `framerelay.md`
     section 2 on this point until it is done.
   - **The thirteen missing process models**, worst first: `dhcp_mgr` (needed by eleven of the
     thirty-one), `server_mgr` (six), `oms_resource_manager` (six), `igrp` (five),
     `ip_system_management` (five), `legacy_protocols` (four), `rrp_mgr` (three), then the four
     media models `fddi_mac_v4`, `tr_mac_op_v2`, `fddi_hub_proc` and `tr_hub_proc`, and
     `ip_vpn_config`. Note that `fddi16_switch_adv` and `tr16_switch_adv` run our own
     `bridge_dispatch_v2` as their switch module and differ only in the per-port MAC, so those two
     devices want a MAC from us and not a switch. The `ams_*` and `frms_*` names in the census are
     our own naming of layers we do implement, not absences.
   - **Extend the node agreement test.** It exists: the `[node]` cases of `netlab_ethernet_tests`
     (`tests/test_node_agreement.cpp`) pin `ethernet4_hub_adv`, `ethernet4_switch_adv` and
     `ethernet_station_adv` module for module, stream for stream and wire for wire, in both
     directions, and a fourth case holds `ethcoax_station_adv`'s fixed numbering apart. Every
     further device wants the same treatment; `process::Network` already exposes all of it
     (`objects_of`, `module(id)->attrs().process_model`, `stream(id)->attrs`).
   - **The remaining 373 node models**, and the promoted attributes field by field: a device's
     configuration surface is 84 attributes on the ethernet gateway and 87 on the layer-3 switch,
     and those are counted but not yet extracted.
1. ~~**The loaded coax operating point.**~~ **DONE 2026-12-10, it disagreed, and the disagreement
   was FIXED on 2026-12-11 - see the E-V6 paragraph above; what follows is why the case was built
   and what it found, which is still the record.**
   `eth-coax-collisions` compares two loaded operating points (about 30 % and 69 % of the channel)
   over 20 paired seeds against the scenario `NLCOL-load2`, built by `NLCOLgen.em.c`. The traffic
   offered and the traffic carried agree to within 0.3 %; the collision count is 6.5x lower on our
   side at both loads, the attempts per frame are 11 % and 44 % lower, and the loaded-point frame
   delay is 2.6x smaller. Isolated to a three-station scenario and written up as issue **E-V6** in
   `sim/docs/ethernet.md`: two stations that defer to the same frame collided in our model only
   when they were equidistant from the transmitter, because a carrier arriving at a tap at the
   exact instant that station's deference expired won the same-timestamp tie and suppressed its
   transmission. (The medium was NOT at fault: it does carry the per-tap propagation delay, which
   the audit established by measurement after an earlier wording of the issue said otherwise.)
   **FIXED 2026-12-11 against IEEE 802.3 clause 4.2.3.2.1**, which decides that instant outright:
   a carrier arriving inside the first part of the interframe gap is deferred to, one arriving in
   the second part is not, and at the gap's expiry transmission begins independent of carrier
   sense. The collision count went from 85 % low to 2.05 % and 1.90 % low, and the case from
   4 pass / 5 fail / 1 inconclusive to **6 pass / 0 fail / 4 inconclusive**. What is left is the
   loaded-point frame delay, about a tenth low and inside its band: we now collide at the
   reference's rate, so what differs is how long a frame WAITS, not how often it fails. The
   statistic that separates the three candidates is still `Ethcoax.Deference Time (sec)`, which
   both sides register and which our deference process now writes the way the reference writes it.
   **Taking the deference model to the reference's seven states (2026-12-17) did not close this**,
   and the case at twenty seeds cannot tell that attempt's result from no change - see the
   paragraph above.
2. **Every case now has a reference scenario.** The three that were open closed on 2026-12-10
   and -11, and each left something behind that the next scenario builder needs:
   - `ptp-link-throughput-delay` settled the naming question for link statistics: a duplex
     point-to-point link's statistic is `<subnet>.<link> [<channel>].<group>.<statistic> -->`,
     with the arrow (one space, two hyphens, '>') appended after the statistic and the channel
     index on the link component. `-> ` is rejected outright. It also found N-V1 and N-V2 in
     netmodel. **Both are now closed** - N-V1 on 2026-12-11, N-V2 on 2026-12-12 - and N-V2 is the
     one that was a DECISION rather than a defect: `queuing delay (sec)` is the wait plus the
     transmitted packet's own transmission time, written at that packet's last bit, which was
     measured on the reference at a loaded operating point with a random packet size (1.8e-15 s
     over 30 406 packets, against 1.24e-3 s for the nearest alternative definition) and which this
     project adopted. The statistic is now the same quantity on both sides and the case compares
     it under `mean` and `max`.
   - `aloha-bus-collisions` agrees on all twelve of its comparisons and is the case that
     BOUNDED E-V6: on transmit-only stations, which never defer, our destroyed receptions per
     offered packet match the reference's to 0.07 % at all three loads, against the 0.149/0.155
     ratio the coax case reported. That is what located the defect in deference, and the fix
     landed there. It also completed E-V9.
   - `mm1-queue` is the first scenario of the project to BUILD a node model rather than
     instantiate one, because no installed node model has an autonomous-service FIFO. It also
     corrected its own closed form: both sides round the drawn packet size up, so the queue is
     M/G/1 and Pollaczek-Khinchine applies, 0.159 % above the M/M/1 idealisation. And it found
     P-V1 in process.
   What remains is not capture but re-capture: see item 3.
3. **Two captures should be re-made over a sampled seed list**, not an arithmetic one:
   `eth-coax-collisions` and `ospf-convergence` are the two cases whose compared numbers have a
   real spread AND whose seeds sit on a ladder, which is a lattice of the reference's first draw
   (validation.md 12.1). Each one bounds the effect in its `seeds_arithmetic_ok` and neither can
   exclude it. `rip-convergence` already did this once - its 60-seed non-lattice list is the
   recipe - and `seed_order_check` now flags a sweep at capture time.
4. Wave 4: routing protocols (OSPF, RIP, BGP, then IS-IS, EIGRP, MPLS, multicast) through the
   route-installation interface the ip module exposes.
5. Wave 5: ATM/Frame Relay/wireless, Qt 6 desktop UI, then SDN (S1 OpenFlow switch model,
   S2 real Ryu/os_ken bridge in real time, S3 ONOS, S4 virtual-time lockstep).
6. Keep the `sim/docs/*.md` specs and `process-kp-coverage.md` in step with the code.
   Each module's own open items are listed at the end of its doc; the wave-3 reviewers left 54
   of them (documented limits, not defects).
