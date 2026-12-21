# CLAUDE.md

Guidance for Claude Code working in this repository.

## What this repo is

A from-scratch **C++23 discrete-event network simulator** with OPNET Modeler 14.5-level
functionality, written as its own product. Everything is under `sim/`. `main` carries nothing else.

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
  report zero. The third-party copyleft rule is untouched: Riverbed can permit Riverbed's code and
  nothing else.
- **Third party.** Never copy from ns-3, OMNeT++, INET, FRR or Linux — they are copyleft. Permissive
  (BSD/ISC/Apache) code only as an isolated `sim/third_party/<name>/`. RFC facts and published test
  vectors are free. Running another simulator as an oracle is encouraged.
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
cmake -S sim -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug \
      -DFETCHCONTENT_BASE_DIR=/home/user/.cache/netlab-deps   # share one dependency clone
ninja -C build && ctest --test-dir build
```

Both flags are about **this machine**, not the project. `TMPDIR` is set because `/tmp` here is a RAM
disk. `FETCHCONTENT_BASE_DIR` is set because without it every build tree clones Catch2,
flatbuffers and nlohmann_json for itself -- measured 2026-12-21: 29 build trees, 29 copies,
**9577 MB**, where one copy is 56 MB. Neither is baked into the CMake files, and neither is needed
on a machine whose `/tmp` is on disk and which has the three packages installed: with them present
`find_package` satisfies all three and **the configure never reaches the network**.

Add `-DNETLAB_BUILD_UI=ON` for the Qt interface and its four suites; the default is OFF, and then
the configure never calls `find_package(Qt6)`, so the simulator still builds on a machine with no
Qt at all. UI tests run headless under `QT_QPA_PLATFORM=offscreen`.

Two ctest suites are long (`netlab_validate_suite` ~756 s, `netlab_validate_case_eth_coax_collisions`
~1158 s; a whole run is ~3150 s). Exclude them with `-E "collisions|validate_suite"` while
iterating, and run them before merging anything that touches a module or a reference file.
**There is no `ospf_convergence` test** -- `ctest -N` lists 40 names and none matches it, so the
regex that stood here until 2026-12-19 excluded only the collisions gate and left the 756 s suite
in every "quick" run. `ospf-convergence` is a *case inside* `netlab_validate_suite`, and the only
way to skip it is to skip that whole suite.

## Two things worth knowing before you debug

- **A GCC internal compiler error on this machine is most likely the machine.** It has logged
  hardware machine-check events. Retry once before investigating.
- **A branch's own green suite is not evidence.** Four times across two waves, a defect appeared
  only on the *merged* tree while both branches passed — twice from git merging plausibly and
  wrongly, once from one review's optimisation undoing another's fix, once from a resolution of
  mine. Build and run the merge, every time.
