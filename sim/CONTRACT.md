# NetLab sim — contract for all contributors (humans and agents)

Goal: a from-scratch C++23 discrete-event network simulator with OPNET-class functionality.

## Using the reference's source (changed 2026-12-18)
Until 2026-12-18 this section was a clean-room rule: no OPNET file could enter the repository, and
behaviour had to be re-implemented from observation alone. The owner has lifted it, stating that
Riverbed/OPNET has permitted this project to use OPNET Modeler's code and asking for that
permission to be exercised in full. The provenance of the permission is recorded here rather than
assumed, so that a later reader knows exactly what the basis is.

**The basis, stated by the owner on 2026-12-23:** a cooperation agreement between the owner and
Riverbed/OPNET. It covers OPNET Modeler's source, the installation used as the oracle and that
installation's licence. The licensing of the reference and its install is therefore settled and is
not to be raised again by any contributor, human or agent: not in findings, documents, pull requests
or reports.

**What is now allowed.**
- Read the reference's source without restriction and use it as the basis for our code. The old
  list of "what may be learnt" (state names, transitions, attributes, defaults, statistic names,
  packet field layouts, pipeline-stage ordering - "that list is exhaustive on purpose") is
  withdrawn. It was a clean-room boundary and there is no longer one.
- Copy reference files into the repository, adapt them, and modify them freely.
- Quote reference code in commit messages, pull requests and comments.

**What does NOT change, and must not be assumed to.**
- ~~**The third-party section below stands exactly as written.**~~ **Superseded 2026-12-21** --
  this clause said the copyleft rule could not be relaxed alongside the OPNET one, and the owner
  has since relaxed it directly. See the third-party section below, which now records the current
  instruction. This line is kept rather than deleted because it was the explicit guard against
  exactly the change that was later made, and a reader should see that the change was made
  knowingly and not by drift.
- Qt 6 Widgets stays LGPL, dynamically linked and confined to `sim/ui/app`. Qt Charts is refused.
- `sim/docs/validation.md` is untouched: a figure still has to come from a run on this machine and
  say which build, and determinism is still bit-identical across thread counts and partitionings.
  Ported code is held to the same tests as our own, and much of it will not pass them unchanged -
  the reference's kernel is not ours (see the porting note below).

**What this requires of every contributor.**
- **Mark the provenance of anything taken from the reference.** A file copied in keeps a header
  saying where it came from; a function adapted from reference code says so in a comment above it.
  This is not a licence formality. It is the only way to answer, later, which parts of this product
  are our own work, and what would have to be rewritten if the permission's scope turns out
  narrower than understood. Once the two are mixed without marks, that information is not
  recoverable.
- `sim/tools/opnet/cleanroom_scan.py` is kept, and its meaning changes: it is no longer a gate that
  must report zero, it is an **inventory**. Run it to see what overlaps the reference and to check
  that the overlap is declared, not to prove there is none.

**The reference's code may be used in full (restated 2026-12-20).** The owner has said twice that
the permission is to be exercised without reservation, and this paragraph used to read as a
restriction on it. It is not one. Taking a reference function or file into this tree verbatim and
then editing it is allowed, and so is building a module around reference code rather than around
ours. There is no step at which something must be "re-expressed" before it may be used.

What follows is an engineering fact about doing that, not a permission boundary. The reference's C
is written against the reference's kernel - its KPs, its `Objid`, `Packet*` and `List*`, its memory
model and its FSM macros - so a pasted file does not compile here as it stands, and making it
compile means supplying or adapting those. Whoever brings reference code in therefore decides where
the seam goes: adapt the code to our kernel, or bring enough of the kernel's shape with it. Both are
allowed; the second is more work and more of it is then reference-derived, which is exactly what the
provenance marks are for.

The only hard constraint on ported code is the one every other line of this project is under:
`sim/docs/validation.md`'s measurement rule and bit-identical determinism across thread counts and
partitionings. Reference code is not exempt, and much of it will not pass unchanged, because the
reference's kernel makes guarantees ours does not and ours makes guarantees the reference's does
not. A port that fails those tests is unfinished, not excused.

Two decisions made under the old rule are NOT reverted by this one:
- `FsmDef::state_vars` and `temp_vars` describe what OUR class holds, in our names and our types
  (2026-12-17, `sim/docs/model-authoring.md`). It was argued as a clean-room consequence but
  stands on its own: 47 of those entries once named types this repository does not contain.
- Our own naming of layers we implement differently (`atm_switch`/`atm_uni` against the reference's
  twenty `ams_*`; `fr_access`/`fr_switch` against its five `frms_*`) is a design decision. Revisit
  it on its merits if the reference's split turns out to be better, not because copying is allowed.

## Third-party and open-source code (non-negotiable)
**Changed 2026-12-21: copying is permitted.** The owner instructs that any openly published
source may be copied in full -- kernels included, file by file -- on the stated reasoning that code
published openly is published to be used, that a project wanting otherwise would have kept it
private, and that the licence does not decide the question. The instruction was given, the
consequence below was put to the owner, and the instruction was reaffirmed. It therefore stands as
a decision and not as an oversight, and no agent is to re-raise it.

- **ns-3, OMNeT++, INET, FRR/BIRD/Quagga and the Linux kernel may be used as sources.** Mark the
  provenance, as Riverbed's code is marked. That is the only condition.
- **The consequence, recorded once.** GPL and LGPL do not forbid copying; they condition the
  result. A binary distributed from sources that include GPL code carries GPL terms for the whole
  work, this project's own 326 760 lines included, and the copyright holders of those sources are
  not parties the owner can release. Internal use does not trigger it; distribution does. The
  owner has accepted that trade. It is written here so that a future reader finds the decision and
  its price together, not so that it is argued again.
- **The aim is the updated OPNET, not only the 1:1 one (owner, 2026-12-22).** The owner's words:
  speed must not cost quality; use any open repository and existing tools, and import models from
  them as needed; the kernel need not be 1:1 with OPNET; the aim is a very strong tool, "the updated
  version of OPNET". Read with the rest of this contract, that means: **1:1 with the reference stays
  the measure wherever the reference has the feature and a reference run can check it**, and every
  figure, determinism and provenance rule binds imported code exactly as it binds ours. Where the
  reference has nothing (802.11n onward, LTE and NR, CUBIC/BBR, QUIC, VXLAN, segment routing,
  fading models) import is the expected route, not a last resort. The import map, ranked by value
  per unit of work, is on issues #293 to #298.
- **Prefer an oracle to an import, for measurement reasons rather than licence ones.** This bullet
  governs features the reference has; for those beyond it see the bullet above. Running
  another simulator yields byte-level known answers; importing its code yields a second
  architecture to reconcile with OPNET's, which is what this product is held to. Where both are
  available, the oracle is the better engineering, and 2026-12-21 produced the worked example:
  `ovs-ofctl -mmmmm parse-flow` emits deterministic OpenFlow 1.3 wire bytes with no root and no
  daemon, and `tests/ofp-print.at` ships 234 ready-made vector cases -- against a codec whose link
  closure is 143 of Open vSwitch's 204 `lib` objects.
- **Measure the link closure before planning around any library.** Size on disk is not the cost of
  an import. See `sim/docs/node-models.md` and the Open vSwitch figures above.

The clean-room paragraph that stood here is withdrawn with the rule it served. For the record, it
read: reading for understanding carried a facts-yes-expression-no discipline unique to copyleft
sources, and the permission the owner obtained covers Riverbed's code; it cannot
  cover anyone else's, whatever the repository it sits in and whoever can read it.
- Permissively licensed sources (BSD, ISC, MIT, Apache-2: FreeBSD's stack, lwIP, OpenBGPD,
  Open vSwitch) may be used ONLY as isolated files under `sim/third_party/<name>/` with the
  upstream licence text kept verbatim, listed in the module's docs, and never merged into our own
  model code. Even then, prefer our own implementation wherever OPNET parity constrains the
  behaviour: their code is correct for the real world, not identical to OPNET's model.
- What IS free to take from anywhere: protocol facts from RFCs and IEEE/ITU standards, known-answer
  test vectors, and the *knowledge* of edge cases their bug trackers document. Turn those into our
  own tests.
- Open simulators are valuable as an independent oracle: running ns-3 or OMNeT++/INET on the server
  and comparing aggregate numbers is allowed and encouraged (see sim/docs/validation.md). Running
  them is not copying them.

### Dependencies outside the standard library
Until the desktop interface, this product depended on nothing but C++23 and Catch2 (tests only).
It now depends on one more thing, and the decision is recorded here rather than left to be
inferred from a CMake line:

- **Qt 6 Widgets**, for `sim/ui/app` only, under **LGPL v3**, **dynamically linked against the
  system Qt**. Not vendored, not statically linked, and no file of Qt's source is copied into
  this tree. LGPL v3's reciprocity attaches to Qt itself: because we link dynamically and modify
  nothing, this product's own source is unaffected, and a user who wants to replace the Qt it
  runs against can.
- Nothing from Qt may cross into `sim/ui/core` or into any module under `sim/modules/`. The
  engine, the model and every protocol must build and pass their whole test suite with Qt absent,
  which is also the state of the build server at the time of writing. `-DNETLAB_BUILD_UI=ON`,
  default OFF, is what adds it.
- The next dependency proposed gets the same treatment: named here, with its licence, with why
  the standard library will not do, and with the boundary it is not allowed to cross.

## Layout
`sim/modules/<name>/{CMakeLists.txt, include/netlab/<name>/, src/, tests/}`.
Root CMake auto-adds every module. Each module defines library `netlab_<name>` and tests
`netlab_<name>_tests` (Catch2). Touch only your own module (plus a new `docs/<name>.md`).
Depend on other modules only through their public headers. `core` is shared (SimTime).

**Two directories are not modules and are added by name**, before the module glob: `sim/ui/`, which
holds the Qt interface and is governed by the Qt clauses above, and `sim/testing/` (added
2026-12-21), which holds headers the test suites share and defines no tests of its own. A third is
not to be invented casually — if work needs a place that is neither a module nor one of these two,
say so in the pull request rather than widening this line quietly. `sim/testing/` exists because the
fix for the `catch2 -s` aborts had to be used by four suites in four different modules, and
"touch only your own module" gave it nowhere to live.

## Engineering rules
- C++23, no modules, no exceptions across module APIs (use std::expected), no raw owning pointers.
- Builds with -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Werror, and with ASan+UBSan by default
  for a Debug build or one with no build type (NETLAB_SANITIZE; OFF by default for the optimised
  build types, and an explicit -DNETLAB_SANITIZE always wins).
  Also must pass with -DNETLAB_SANITIZE=OFF -DNETLAB_TSAN=ON where threads are involved.
- Determinism: same seed => bit-identical results, independent of thread count and platform.
  No wall-clock, no unordered_* iteration in anything that affects results, no std::random_device,
  no std::hash-dependent ordering, no floating-point-order dependence across threads.
  Floating-point contraction is off on every target (`-ffp-contract=off`, `sim/CMakeLists.txt`).
- Time is `netlab::SimTime` (int64 picoseconds). Doubles only at the API edge.
- Event ordering key: (time, priority, source_id, sequence_no) — total order.
- Every feature ships with tests (theory/analytic where possible). No feature is "done" untested.
- Commit on your own branch with small, descriptive commits. Never push. Never touch main.

## Figures in documents (added 2026-12-22, issue #267)
**Measure what you claim.** A figure in a document must come from a run on this machine and must
say which build it came from. Until this section that sentence lived in `CLAUDE.md` and was only
alluded to here, and it constrained the figure while saying nothing about the program. So:

- **The producer is in the tree, and the figure says how to run it.** A measured figure - a timing,
  a count out of a run, a memory peak, a statistic, a digest - names a program that is committed
  (a test, a `[.][measure]` Catch2 case, a `bench/` target, a script under `sim/tools/`) and records
  the command, the build type and the compiler. "Measured by a standalone harness" is not a
  provenance; neither is a scratch copy, a throwaway program or an edit that was reverted.
- **A measuring program belongs in the tree even though it reads the wall clock.** The no-wall-clock
  rule above governs what affects results. A hidden `[.][measure]` case or a `bench/` executable
  affects none, `ctest` never runs it, and `kernel`, `netaddr`, `packet` and `process` already keep
  theirs that way. Keeping one outside the repository "because it reads the clock" is how
  `wireless.md` section 11 and `framerelay.md` section 7.1 became uncheckable.
- **A figure whose producer cannot be committed is labelled, not deleted.** A pre-fix measurement,
  a figure read off the reference in its VM, a tally made by hand: write
  `UNREPRODUCIBLE (YYYY-MM-DD, <commit>): <why>` beside it. A dated figure honestly labelled is
  evidence of what was once seen; an unlabelled one reads as a present-tense fact. A producer that
  exists only outside the tree (`~/netlab-oracles/`, the VM's model directory) is named by its full
  path and counts as archived, not as committed.
- **A published hash is asserted by a test or printed by a committed program, or it is not
  published.** A digest is the one figure nobody can sanity-check by eye, so a stale one is
  indistinguishable from a correct one. Every digest-shaped value in a document is declared in
  `sim/modules/validate/tests/test_doc_citations.cpp` with its producer, or with the open finding
  in `sim/docs/reference-findings.md` that records it as unreproducible.
  When a hash is re-taken, the old value stays where it was, declared `Superseded` there and
  labelled `superseded` or `UNREPRODUCIBLE` within four lines of every place that prints it; the
  same test fails if it is printed as if current (added 2026-12-22 with the closing of F12).
- **A suite's case and assertion count is a dated record, never a present-tense fact.** "76
  cases" is true on the day it is written and wrong after the next test is added, and the count a
  suite prints cannot be derived from its sources (hidden cases, sections, templates; the
  assertion count is a property of the run). So a document that states one states the date or the
  commit it was recorded on in the same paragraph, bullet or table row, and the command for the
  current figure is the suite itself. `netlab_doc_citation_tests` fails on a total with neither;
  it checks the form and not the value. A `grep -c TEST_CASE` is a *source* count, a different
  number, and is called that wherever it is quoted (added 2026-12-22, issue #267).
- **A module document does not publish a tree-wide figure in the present tense.** "30 of 30
  suites", a whole-suite wall time, a target count: each goes stale when any other module adds a
  test, which the document cannot observe. A module document states its own suite's cases and
  assertions; a whole-tree run is recorded as `N of N on <commit>, <compiler>, <date>`, which stays
  true. The current total is `ctest -N` and is written down nowhere.
- **A cited file exists.** `netlab_doc_citation_tests` fails when a document names a `sim/` file, a
  module-relative `tests/`, `src/` or `bench/` file, or a `netlab_*` target that is not in the tree.

## The reference installation: what is actually in it
A real OPNET Modeler 14.5 installation is on the server. Everything in it may be read and used
(see the section above). Measured 2026-12-18, the extraction at `~/opnet_std/std/` holds:

| extension | files | size | what it is |
|---|---|---|---|
| `.ex.c` | 383 | 15 MB | hand-written C: the algorithms, the pipeline stages, the utilities |
| `.pr.c` | 172 | 16 MB | generated process-model C - FSM tables, enter/exit executives, `#define NAME op_sv_ptr->NAME` |
| `.h` | 525 | 3 MB | headers: types, constants, inter-module interfaces |
| `.pr.m` | 353 | 32 MB | the editable process models (172 of them also present as `.pr.c`) |
| `.nd.m` | 404 | 37 MB | node models, binary - read with `Ema_Model_Code_Gen`, see `sim/docs/node-models.md` |
| `.pk.m` | 205 | 1 MB | packet formats |
| `.ic.m` | 138 | - | ICI formats |

Read the `.ex.c` files first: they are hand-written rather than generated, and they hold the
arithmetic.

**The format files are readable too (found 2026-12-18).** `strings -n 1 <file>.ic.m`, and the same
on a `.pk.m`, render one record per attribute or field — an ICI attribute as
`@@@<name>@<type>@<default>@<flag>@`. That settles two things the C alone only hints at, and both
turned out to be defects on our side (findings K1 to K4 in `sim/docs/reference-findings.md`): an ICI
attribute carries a **declared default**, so `op_ici_create` does not hand the model zeroes, and an
*empty* default is a third state meaning "no value until written"; and a packet field carries a
**declared initial set/unset state and a declared size**, which may be `0` or `inherited`, so
`op_pk_nfd_is_set` is a flag rather than a test against zero and `op_pk_bulk_size_set` adds to the
field sizes instead of replacing them. `sim/docs/process.md` §1 records that the `.pr.m` layout was
decoded; these two were not read until a defect sent somebody looking, and one of them was already
sending every TCP datagram in this tree with a TTL of zero out of interface 0. Read the format file
before porting a model that creates an ICI or writes a packet field.

**Do not assume a library is unreadable.** Two of this project's own open items were recorded as
unsettleable "because the reference computes them inside a library that ships as a header and a
binary" (`sim/docs/atm.md`, the queue-delay jitter and the EFCI threshold). That is false:
`~/opnet_std/std/utilities/oms/` holds **48 `.ex.c` files, 1.9 MB of source**, `oms_qm.ex.c` among
them at 185 KB with the round-robin queue-select table in plain sight - and the EFCI threshold is
not even there, it is in `ams_tm_support.ex.c`. Check before concluding something cannot be known.
Earlier waves lost work to this assumption.

Access details:
- Server (flaky SSH, retry up to 5x with `sleep 4`): `sshpass -p 0 ssh -o StrictHostKeyChecking=no user@100.73.187.66`.
  Standard model library extracted at `~/opnet_std/std/<protocol>/` (.pr.m process models, .nd.m node
  models, .lk.m link models, .pk.m packet formats, .ps.c pipeline stages, .ex.c external code, include/*.h).
  `strings`, `grep` and `xxd` still work on the binary `.m` files. The `state_vars` / `temp_vars`
  convention stays as decided on 2026-12-17 (see the section above and sim/docs/model-authoring.md).
- Windows VM with OPNET GUI/CLI: `~/bin/winrun '<cmd.exe command>' [timeout_s]` on the server, e.g.
  `winrun 'dir "C:\Program Files\OPNET\14.5.A\sys\pc_intel_win32\bin"'`.
- Study notes: /Users/baxrom/ish_full/mininet_test/docs/opnet-study/*.md (local, untracked).
Record what you learned in sim/docs/<module>.md (state machine tables, attribute lists, formulas),
and cite the reference file and line you took it from, so the next reader can check it rather than
trust it. The first reading found two of this project's own recorded "facts" to be wrong
(`atm.md` F12, `spec-ethernet-arp.md` section 2); a citation is what makes that findable.

## Building on the server (32 cores shared by many agents)
Use Ninja and at most `-j8` per agent: `cmake -S sim -B sim/build -G Ninja && cmake --build sim/build -j8 && ctest --test-dir sim/build -j4 --output-on-failure`.
Both GCC 15 (default) and Clang 21 (`CC=clang CXX=clang++`, separate build dir) must pass.
