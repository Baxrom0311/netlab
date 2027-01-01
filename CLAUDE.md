# CLAUDE.md

Guidance for Claude Code working in this repository.

## What this repo is

A from-scratch **C++23 discrete-event network simulator** with OPNET Modeler 14.5-level
functionality, written as its own product. Everything is under `sim/`. `main` carries nothing else.

The aim, in the owner's words of 2026-12-22, is "the updated version of OPNET": 1:1 with the
reference wherever the reference has the feature and a run can check it, and beyond it with models
imported from open source where it has nothing. Speed must not cost quality. See `sim/CONTRACT.md`
(third-party section) and the import map on issues #293 to #298.

The Python line that used to live here — NetLab Real Mode, Mininet/FRR/OVS, the studio, the
analytics and ml trees — is on the branch **`legacy/python-netlab`**, complete and working. It was
moved off `main` on 2026-12-12. Do not re-add it here.

## Read these before working

| file | what it settles |
|---|---|
| `sim/CONTRACT.md` | the rules this project is held to — read it first, it is binding |
| `sim/HANDOFF.md` | where the project is, what each wave produced, what is open |
| `sim/docs/<module>.md` | one document per module, including every known deviation from the reference |
| `sim/docs/node-models.md` | how the reference's 404 node models are read, and the device census |
| `sim/docs/reference-findings.md` | every known disagreement with the reference, by name, machine-checked |
| `sim/docs/validation.md` | how a claim of 1:1 fidelity is measured, and every case's result |

## The rules that are not negotiable

- **The reference's source may be used in full (changed 2026-12-18, restated 2026-12-20).** The
  clean-room rule that stood here is lifted: the owner states Riverbed/OPNET has permitted this
  project to use OPNET Modeler's code, and that the permission is to be exercised without
  reservation. Read it, copy it in verbatim, adapt it, build around it. There is no step at which
  something must be re-expressed before it may be used. **One condition, in `sim/CONTRACT.md`:
  mark the provenance** of anything taken from it, so that which parts of this product are our own
  work stays answerable. Pasted reference C does not compile against our kernel as it stands - that
  is an engineering fact to plan around, not a limit on what may be taken, and ported code is held
  to the same measurement and determinism tests as ours.
  `sim/tools/opnet/cleanroom_scan.py` is now an inventory of what overlaps, not a gate that must
  report zero. Third-party code is the next bullet's subject, not this one's: Riverbed can permit
  Riverbed's code and nothing else, and the owner has decided the third-party question separately.
- **Licensing of the reference is settled; do not raise it (owner, 2026-12-23).** The owner has a
  cooperation agreement with Riverbed/OPNET. It covers the use of OPNET Modeler: its source, the
  installation in the oracle VM and that installation's licence. How the reference or its install is
  licensed is not a question for this project's contributors. Do not investigate it, flag it or
  re-open it in documents, findings, pull requests or reports. Treat the installation and its licence
  file as given. Provenance marking, above, stays the one condition.
- **Third party: the copyleft rule is lifted (changed 2026-12-21).** The rule that stood here —
  never copy from ns-3, OMNeT++, INET, FRR or Linux — is withdrawn at the owner's instruction,
  stated twice and reaffirmed when the consequence was put to them, and reaffirmed again on
  2026-12-30 ("bulardan to'liq kod olishga ruxsat bor ... tezlik kerak"). The owner's position is that
  code published openly is published to be used, that a project wanting otherwise would have kept
  it private, and that the licence does not decide the question: any of it may be copied, in full,
  kernels included, file by file. Copy it, adapt it, build around it.
  **One condition, the same one Riverbed's code carries: mark the provenance** (`sim/CONTRACT.md`),
  so which parts of this product are our own work stays answerable.
  The consequence, recorded once so nobody has to rediscover it: GPL and LGPL do not forbid
  copying — they condition the result, so a distributed binary built on GPL sources carries GPL
  terms for the whole of it, this project's own 326 760 lines included. Internal use does not
  trigger that; distribution does. That trade is the owner's to make and it is made.
  Permissive (BSD/ISC/Apache/MIT) code still goes in as an isolated `sim/third_party/<name>/` with
  its `LICENSE` and `NOTICE` intact, because that costs nothing and keeps the boundary legible.
  RFC facts and published test vectors are free. **Running another simulator as an oracle is
  preferred to importing it** — not for licence reasons but for measurement ones: an oracle gives
  byte-level known answers, and imported code gives a second architecture to reconcile.
- **Measured before importing, every time.** Two findings from 2026-12-21, both the kind that only
  a measurement shows: Open vSwitch's `lib/ofp-*` codec looks liftable and is not — any one of its
  three objects pulls in **143 of the 204 `lib` objects**, `conntrack`, `dpif-netdev`,
  `netdev-linux`, `vlog` and `poll-loop` among them, because they sit in one strongly connected
  component; and its generated bodies (`ofp-msgs.inc`, 162 KB) come from Python generators, so
  taking the codec means taking the generator. Size on disk is not the cost of an import; its link
  closure is. Measure that closure before planning around a library, whatever its licence.
- **Qt 6 Widgets (LGPL) is dynamically linked and confined to `sim/ui/app`.** It must never appear
  in `sim/ui/core` or in any module under `sim/modules`. Qt Charts is GPLv3 and is refused.
- **Measure what you claim.** A figure in a document must come from a run on this machine and must
  say which build it came from. The development build is unoptimised with ASan and UBSan; an
  interface ships optimised, and they differ by about thirty times.
- **Determinism is a contract, not an aspiration.** Results are bit-identical across thread counts
  and partitionings. A change that could touch that has to be tested against it.
- **Every change goes through a pull request**, and the pull request says what was verified and how.
- **No attribution trailer and no co-author line in any commit message or pull request.**
  `.git/hooks/commit-msg` strips them, including for agents working in worktrees.

## Building

```bash
export TMPDIR=/home/user/.cache/buildtmp     # mandatory: /tmp is a RAM disk and builds there fail
D=/home/user/.cache/netlab-deps              # the shared dependency CLONES, sources only
cmake -S sim -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug \
      -DFETCHCONTENT_SOURCE_DIR_CATCH2=$D/catch2-src \
      -DFETCHCONTENT_SOURCE_DIR_FLATBUFFERS=$D/flatbuffers-src \
      -DFETCHCONTENT_SOURCE_DIR_NLOHMANN_JSON=$D/nlohmann_json-src
ninja -C build && ctest --test-dir build
```

**`NETLAB_SANITIZE` (ASan+UBSan) follows the build type** (2026-12-26): ON for `Debug` and for no
build type at all, OFF for `Release`, `RelWithDebInfo` and `MinSizeRel`. An explicit
`-DNETLAB_SANITIZE=ON` or `=OFF` always wins. Until then it was ON for every build type, so a plain
Release configure built ASan at `-O3` and failed `-Werror` on 15 objects. The value is cached on the
first configure like any option: changing `CMAKE_BUILD_TYPE` in an existing tree keeps the old one,
so pass `-DNETLAB_SANITIZE=` with it, or start a fresh tree. The configure prints the choice
(`netlab: CMAKE_BUILD_TYPE='...', NETLAB_SANITIZE=...`).

These flags are about **this machine**, not the project. `TMPDIR` is set because `/tmp` here is a
RAM disk. The three `FETCHCONTENT_SOURCE_DIR_*` are set because without them every build tree
clones Catch2, flatbuffers and nlohmann_json for itself -- measured 2026-12-21: 29 build trees, 29
copies, **9577 MB**, where one copy is 56 MB. None is baked into the CMake files, and none is
needed on a machine whose `/tmp` is on disk and which has the three packages installed: with them
present `find_package` satisfies all three and **the configure never reaches the network**.

**Never `-DFETCHCONTENT_BASE_DIR=<shared>` across build trees.** It was the instruction here until
2026-12-22 and it shares the dependencies' *binary* directories as well as their clones. Measured:
a GCC tree and a Clang tree configured that way both had
`/home/user/.cache/netlab-deps/catch2-build/src/libCatch2d.a` as a build output, and the GCC build
overwrote the archive the Clang tree had already linked against -- one tree's test binaries link
another compiler's Catch2, and two `ninja` runs write the same objects. With `SOURCE_DIR` the same
`build.ninja` names no path under the shared directory's `*-build`.

**The optimised build has to build too, and nothing in ctest checks that it does.** An interface
ships optimised, and GCC at `-O3` reports warnings it never reports at `-O0` (inlining,
`_FORTIFY_SOURCE`, `NDEBUG`), so a tree green in Debug can fail to compile in Release under
`-Werror` -- main did, until 2026-12-24. Before merging anything that touches compile flags, a
header many modules include, or a reference file, run:

```bash
cmake -S sim -B build-release -G Ninja -DCMAKE_BUILD_TYPE=Release && ninja -C build-release
```

(`NETLAB_SANITIZE` is OFF by default for Release; writing `-DNETLAB_SANITIZE=OFF` as well, as the
commands recorded elsewhere in the tree do, changes nothing.)

with the same `TMPDIR` and `FETCHCONTENT_SOURCE_DIR_*` as above. It must end with ninja's exit
status 0 and no `FAILED:` line; add `-DCMAKE_C_COMPILER=clang-21 -DCMAKE_CXX_COMPILER=clang++-21`
for the Clang half, which CONTRACT.md requires as well. Warnings the reference's verbatim C raises
only when optimised are switched off per file, each named, at the end of
`sim/modules/refport/CMakeLists.txt`; our own code is fixed instead. Measured 2026-12-24 on
`sim/release-build` at `093433ce`, with the machine shared (load 12-28) and every object compiled
(the `-ffp-contract=off` of that branch changed every command line, so ccache served none): GCC
15.2 built in 479 s with no warning, and `ctest --test-dir build-release -j6` then passed 86 of 86
in 453 s (`netlab_validate_case_eth_coax_collisions` 91 s, the slowest `netlab_validate_suite_*`
case 17 s); Clang 21.1.8 built in 287 s with no warning and passed 86 of 86 in 384 s (90 s, 19 s).

Add `-DNETLAB_BUILD_UI=ON` for the Qt interface and its four suites; the default is OFF, and then
the configure never calls `find_package(Qt6)`, so the simulator still builds on a machine with no
Qt at all. UI tests run headless under `QT_QPA_PLATFORM=offscreen`.

The long gates are the validation suite and the loaded coax case. Since 2026-12-23 the suite is
ten tests, one per case (`netlab_validate_suite_<case>`), so `ctest -j` spreads it over cores: on
2026-12-23 at load 57-73 the slowest case took 739 s, where the one-process suite took 2013-3959 s
that week. `netlab_validate_case_eth_coax_collisions` (2500-3330 s under load) and
`netlab_validate_tests` (~2000 s) are now the longest. Since the kernel's order of one instant
became the reference's (2026-12-23, finding K72) the coax gate measured, Debug ASan/UBSan under
`ctest -j 6`: 3254 s (GCC 15.2, `895079f3`, load 40-75), 3165 s (Clang 21.1.8, `fe9554a7`) and
3357 s (GCC 15.2, `ed2e9ef9`, load falling from 50 to 10) -- the top of the old range, not above
it. Optimised it is another matter: RelWithDebInfo GCC, 836 s under the old order against 1387 s
under the new, and 531 s -> 314 s for the same build once small barrier passes stopped going to
the worker pool (`sim/docs/kernel.md`, "The default changed"). Exclude the long ones with
`-E "collisions|validate_suite"` while iterating -- the regex still matches all ten -- and run them
before merging anything that touches a module or a reference file. `ospf-convergence` is a case of
the suite, so its test is `netlab_validate_suite_ospf-convergence`.

A third long gate, since 2026-12-30: `wlan-pcf-vs-dcf`, twenty one-minute runs of the reference's
PCF_vs_DCF on the reference's own WLAN MAC, registered as twenty tests
`netlab_validate_suite_long_wlan_pcf_vs_dcf_seed_<seed>` and one comparison
`netlab_validate_suite_long_wlan_pcf_vs_dcf` that runs nothing (label `long`; the same
`validate_suite` regex leaves all 21 out). **It is required before merging anything that touches
wlan or refport**. `ctest -L long` runs it, together with the other two long gates (below).
MEASURED 2026-12-30 at `7bfac881`, GCC 15.2 Debug
with ASan and UBSan, `ctest -j4 -L long` at load 14-27: 21 of 21 passed in 1 248 s of wall time,
each seed 220-286 s (`sim/validation/cases/wlan-pcf-vs-dcf.md`, section 6). In the same build and
hour `netlab_validate_tests` took 97 s under `ctest -j4` beside eleven other tests (load 14-27),
against the ~2000 s above.

**The long gates run from a Release tree (since 2026-12-30).** All three carry the label `long`:
the ten suite cases, the coax gate and the 21 `wlan-pcf-vs-dcf` tests. A Release build was
measured to give byte-identical results to the Debug ASan/UBSan build for every one of them. So
they run from a second tree that builds only the target `netlab-gates`:

```bash
cmake -S sim -B build-gates -G Ninja -DCMAKE_BUILD_TYPE=Release <the three FETCHCONTENT_SOURCE_DIR_* above>
ninja -C build-gates netlab-gates && ctest --test-dir build-gates -j4 -L "long|agreement|extended"
```

**All three legs in one job: `sim/tools/dev/gates.sh <worktree> <base-ref> <legs>` (since
2027-01-01).** The legs are `debug`, `release` and `clang`, or `all`. Each leg builds a fresh tree
under `TMPDIR` with the filters above, and deletes it before the next leg starts. `release` also
builds `<base-ref>` and compares the reports with `sim/tools/opnet/validation_moves.py`. The script
writes one `summary.txt`. Before the first leg it runs `sim/tools/dev/precheck.sh`, when the
worktree has one, and stops on that script's exit status 3. It refuses to start below
`NL_MIN_FREE_GB` of free disk or with `TMPDIR` on a tmpfs. Every tree it makes carries a marker
file. On start it removes the marked trees of an earlier run that is gone, such as one cut off by a
power loss, and nothing without the marker. Submit it through `nl-heavy` as its header shows; its exit status says pass (0), fail
(3) or passed-but-something-moved (4).

**Build `netlab-gates`, not `netlab-validate` (changed 2026-12-31 and 2027-01-01).** The target
builds every binary a `long`, `agreement` or `extended` test runs. `netlab-validate` alone does not
build them all: since 2026-12-31 the BBR fairness sweep `netlab_tcp_bbr_fairness_sweep` (label
`long`) runs from `netlab_tcp_tests`, and with only `netlab-validate` built ctest reports it
**Not Run**, which a pass count can hide. A new test with one of those labels adds its binary to
the target in `sim/CMakeLists.txt`.

**`extended` (since 2026-12-31).** The two 720 s WLAN-11e tests
(`netlab_validate_suite_extended_wlan_11e_full` and `..._determinism`) carry the label `extended`,
not `long`. So `-L long` leaves them out, and they run in the Release leg above. The Debug leg must
leave them out too. Their names match `validate_suite`, so `-E "collisions|validate_suite"` already
does that. Written with labels, the Debug run is `ctest -j4 -LE "long|extended"`. `-LE long` alone
would run both 720 s tests under ASan.

`agreement` adds `netlab_validate_build_agreement`, the condition this arrangement rests on: one
seed each of five short cases, compared byte for byte against `sim/validation/build-agreement/`.
The test runs in the ordinary Debug run as well, because the exclusion regex leaves it in, so a
change that makes the two builds disagree fails in one of them. A change that moves those numbers
on purpose re-takes the files with `sim/tools/audit/build_agreement.py --update` and runs the test
in both trees. **ASan and UBSan still cover every unit suite.** The Debug run
`ctest --test-dir build -j4 -E "collisions|validate_suite"` is unchanged, and it runs every other
test, the shorter validate cases included.

MEASURED 2026-12-30 on `c65d0da1`, GCC 15.2.0, the 41 validate tests
(`ctest -j4 -R "validate_suite|validate_case|validate_run_stats"`):

| | Debug, ASan/UBSan | Release (`-O3 -DNDEBUG`, no sanitizer) |
|---|---|---|
| all 41 tests, wall time | 3 534 s, load 6-18 | 95 s, load 12-16 |
| coax gate | 2 120 s | 75 s |
| slowest suite case | 413 s (`eth-coax-bus-csmacd`) | 15 s (`mm1-queue`) |
| each `wlan-pcf-vs-dcf` seed | 257-330 s | 3.5-6.2 s |

Building `netlab-validate` alone in Release took 118 s. The two builds wrote 70 files: reports,
CI summaries, kept per-seed values and `run-stats` output. All 70 were byte-identical, apart from
LeakSanitizer's exit report in five `run-stats` captures (`sim/docs/validation.md`, section 7.3).
That day a Release build of main still failed `-Werror` on 12 verbatim reference files at `-O3`,
all `-Wmaybe-uninitialized`, `acb_fifo_ms.pr.c` first; the fix landed the same day (#386).
The measurement therefore passed `-Wno-error=` for nine optimiser-only warning classes in
`CMAKE_C_FLAGS` and `CMAKE_CXX_FLAGS`. Those options change no generated code.
Checked again on the merged tip `2585a712`, which includes #384 to #386. There the plain Release
tree built with no warning. `ctest -j4 -L long` took 3 660 s in Debug against 95.6 s for
`-L "long|agreement"` in Release, and the 42 files the two runs wrote were byte-identical. Clang
21.1.8, in both Debug and Release, passes the agreement test against GCC's files.

## Two things worth knowing before you debug

- **A GCC internal compiler error on this machine is most likely the machine.** It has logged
  hardware machine-check events. Retry once before investigating.
- **A one-off SIGSEGV in a test under GCC ASan is not yet attributed, and its report misleads.**
  Measured 2026-12-22: 5 failures in 319 full runs of `netlab_kernel_tests`, `netlab_apps_tests`
  and `netlab_validate_tests` (1.6 %, 95 % interval 0.5-3.6 %), every one on the main thread, four
  of them while the simulation had one thread; TSan under both compilers reported nothing in 363
  runs. The line `SEGV on unknown address 0x03e8…` is not the fault address: Catch2's handler
  re-raises the signal, so ASan prints `si_uid`/`si_pid` (0x3e8 is uid 1000, the low half is the
  pid). `sim/CMakeLists.txt` now builds Catch2 with `CATCH_CONFIG_NO_POSIX_SIGNALS`, so a tree
  configured after 2026-12-22 reports the real one. Save `Testing/Temporary/LastTest.log` before rerunning.
  All five came while the CPU (an i9-13900K) ran with its power limits at the board's default of
  4095 W, at 100 °C and throttling; after the limits were set to 125 W / 253 W the same day the
  count was 0 in 545 runs at about 69 °C. That supports heat as the condition and does not prove
  it. **The limit is not persistent**: after a reboot check
  `/sys/class/powercap/intel-rapl:0/constraint_0_power_limit_uw`, and if it reads 4095000000 the
  machine is back in the state those failures came from - tell the owner before trusting a figure.
- **A branch's own green suite is not evidence.** Four times across two waves, a defect appeared
  only on the *merged* tree while both branches passed — twice from git merging plausibly and
  wrongly, once from one review's optimisation undoing another's fix, once from a resolution of
  mine. Build and run the merge, every time.
