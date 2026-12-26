# Rules for an agent working on this project

Read this before `sim/CONTRACT.md`. It is the short list of things that have actually gone wrong
here, each written as the rule it implies. Every line was paid for.

## 1. Where the reference is, and what is readable

- Extracted model source: `~/opnet_std/std/` — **383 `.ex.c`, 172 `.pr.c`, 525 headers.**
- **The installed product's own headers**: `~/opnet_std/kernel_include/` — 199 files copied from
  `C:\Program Files\OPNET\14.5.A\sys\include`, including the real `opnet.h`, `vos.h`, `prg_*`,
  `atc.h`, `oma_ot.h`, `p_fsm_dec.h`, every `*_prim_prototypes.h`.
- `vos.h:31` refuses to compile without a host macro. **`-DHOST_PC_INTEL_LINUX` is enough.**
- `utilities/oms/` **is readable.** Three findings were wrongly parked on the assumption it was not.
- Binary model files: `.ip.m` via `strings -n 1`; `.pk.m`/`.ic.m`/`.pr.m`/`.nd.m` via a regex split
  on non-printables. A `.pr.m` statistic record is `<name> <max_dim_size:int32>` after the marker
  `d4 b2 49 ad 25 94 c3 7d` — `strings` misses it.
- Watch for `#if 0` and for `#if defined (OPD_PARALLEL)`: code under them is real but unreached.

## 2. Measuring beats reading, every time

**Where the reference can be run, running it outranks reading it.** This was learned twice in one
day, both times by being wrong first:

- **N8**: decided by reading two helper functions, then **reversed** by measurement. The helpers had
  one caller between them in the whole library; the attribute string is what every model carries.
- **N2**: same shape. The truncated constant was a defect in a two-caller helper.
- **M37**: refuted by running the reference and getting `Program Abort: Multiple true transitions`.

The OPNET VM runs: `~/bin/winrun '<cmd>'`. Probes are archived under `~/netlab-oracles/opnet/ema/`.
ns-3.46 is a second oracle, driver at `~/netlab-oracles/ns3/`. If `winrun` stops returning, **take a
read-only screendump before concluding anything** — a modal crash dialog looks exactly like a hang,
and it blocks every agent's queue. Do not reset the VM; report it.

## 3. The register is evidence, not truth

`sim/docs/reference-findings.md` is written by agents reading reference code, and reading is
error-prone. Measured against reality so far: **30+ wrong citations**, entries wrong about their own
blockers, and **two entries that would have damaged the module if applied verbatim**.

- **Open the whole function every citation names.** Correct the entry when it does not say what the
  entry claims. A line number that lands in a different function 400 lines away has happened.
- **An entry's stated blocker is a claim, not a fact.** Four of the last five findings closed were
  closed by discovering the blocker did not exist — a probe that was ours, a variable that is
  write-only, a condition that is node-wide and not per-interface.
- **Refuting a finding is a result.** Eleven have been refuted outright.
- Schema is enforced by `netlab_reference_findings_tests` against the **live** file: `- **Status:**`
  starts lowercase `open`/`closed` and names VERIFIED/PLAUSIBLE/unverified; `- **Ours:**` exactly,
  containing a `sim/` path; `- **Observable:**` exactly; `- **Reference:**` names a reference file
  **on its own first line**; `open findings: N` must match. Run that suite after every edit.
- **Recount after every merge that touches the register.** Two branches that each open a finding
  each raise `open findings: N` to N+1; git sees the same change twice and keeps it without a
  conflict, one short. `python3 sim/tools/audit/findings_count.py --write` recounts; its docstring
  has a merge driver that does it during the merge.

## 4. Falsify every fix

Revert **only** that finding's production change, rebuild, confirm the new test fails on the
expected assertions with the expected numbers, restore. Report the numbers both ways. A fix with no
falsification is not finished.

**An existing test that asserts the defect gets rewritten, and you say so** — 23 have been. Measure
the real behaviour first, so you know the test is wrong rather than the code.

## 5. Never publish a number from a tree that is not the tree under test

This has gone wrong **four times in two days** and is the single most common failure here:

- a figure from a build directory not reconfigured after a merge;
- a green suite from a worktree whose fix was never committed — `main` did not build for an hour;
- `git add -A` sweeping a build directory into a commit;
- a probe silently reading another agent's stub files out of a shared scratch directory.

So: build in a **dedicated** directory, from a tree whose `git status` you have read, and quote only
that run. Never `git add -A`. Never `git add -u` on a merge you have not re-read — a conflict
marker has been committed that way. **Build and run the merge, not just your branch**: four times
across two waves a defect appeared only on the merged tree while both branches passed.

**A figure's producer is committed, or the figure is labelled** (`CONTRACT.md`, "Figures in
documents"). The sweep for #267 on 2026-12-22 found 87 figure blocks across 29 documents with no
producer in the tree - two cost harnesses kept outside the repository, "throwaway" programs, a
1000-seed sweep, scratch copies - and one published MD5 that 17 later commits to the module had
made stale without anything noticing. The repair round committed producers for the widest of them
(`netlab-validate sweep`, and `[.][measure]` cases in the wireless and framerelay suites); the
ledger held 73 such rows in 29 documents after that round and 76 in 32 after the next (three
uncommitted tokenizers found by reading the rows nobody had read), every one labelled in place
(`python3 sim/tools/audit/figure_provenance.py` prints the current count). Put the harness in a `[.][measure]` case or `bench/`, record
the command, and never publish a hash that no test asserts and no committed program prints.

**The ledger's rows are anchored by text.** Each row of `sim/tools/audit/figure_provenance_ledger.tsv`
stores the hash of the line it points at, and `netlab_figure_provenance_anchors` fails when that line
moved. Editing a document with rows owes `python3 sim/tools/audit/figure_provenance.py --reanchor` in
the same commit; in a merge that took the other side's ledger, `--reanchor --base MERGE_HEAD`. Read the
rows it lists: their line was edited, and only a reader can say where they belong now.

## 6. What a number means

- **preprocesses** → every header was found. Nothing about declarations.
- **compiles** → names and types resolve. Nothing about linking or behaviour.
- **ported** → compiled into the product **and exercised by a test**. Only this one counts.

Report the three separately. A table that blurs them reads as progress that has not happened.

## 7. Porting the reference's own code

The clean-room rule was lifted on 2026-12-18 and restated on 2026-12-20: **the reference's source
may be used in full. The one condition is marking the provenance.**

- **A real header beats a reconstruction on every axis.** Look for the file before writing one. A
  reconstruction can be right about everything the compiler checks and wrong about what the program
  does — `AtcT_Action_Handle` as a pointer instead of a 16-byte by-value struct compiles the entire
  corpus and allocates half a packet field.
- **Do not bend a header to fit a defect in the reference's own source.** Report it. Three such
  defects are already recorded: `docsis_msg_support.ex.c:771`, `tpal.h:58`, `isakmp_support.ex.c:80`.
- **Anything with no analogue aborts by name.** Never a silent no-op, never a plausible zero. A green
  build must not be readable as working behaviour.
- **Do not port a model that cannot work.** `tpal_v3` clears every bar and is refused while the
  interfaces it dispatches to do not build; porting it publishes something that looks like it
  unblocks 214 devices and does nothing. **And measure "cannot work" before writing it down.**
  This rule named `oms_resource_manager` as its example until 2026-12-22, on the grounds that the
  model it spawns "does not compile". `oms_simple_cpu.pr.c` compiles under both compilers with no
  diagnostic; what it needed was five more files in its link closure, which
  `sim/tools/opnet/port_rank.py` reports for any model. Both are ported now (finding K52).

## 7a. Both compilers, or the bar is not the bar (added 2026-12-21)

`sim/CONTRACT.md:203` requires Clang 21 and GCC 15. On 2026-12-21 the tree **would not configure
under Clang at all** -- a `-Wno-stringop-overread` suppression, correct for GCC and written for two
files, is an unknown warning option to Clang, and `-Werror` makes that fatal for the whole build
rather than for the two files it was meant to relax. It had been merged and nobody noticed, because
the round that added it did not re-run Clang -- and that round said so itself.

Three rules out of that:

- **Never spell a compiler-specific flag unconditionally.** Guard it:
  `$<$<C_COMPILER_ID:GNU>:-Wno-...>`. One unguarded flag takes the whole tree down for the other
  compiler, not just the file it was aimed at. **A GCC-only spelling is the dangerous direction**:
  measured over all twenty `-Wno-*` flags `refport` passes, `-Wno-stringop-overread` is the only one
  Clang rejects, and Clang's own `-Wno-sometimes-uninitialized` and the rest are accepted silently by
  both. Check rather than assume, with `clang -Werror -Wno-<name> -c` on a trivial file.
- **Run Clang before calling a round verified, and if you did not, say which compiler the figures
  came from.** Clang has now caught three things GCC accepted: `ip_addr_pkg_ready` (#209), a
  `std::vector` returned from inside an `extern "C"` block (#230), and a genuine uninitialised read
  in reference code that GCC does not report at any optimisation level (**K34**, `oms_dist_support`)
  -- which sat in the tree from the moment the file landed.
- **The same trap is in any ad-hoc diagnostic sweep you write.** A build or a compile that FAILED
  must never read as zero diagnostics. `tests/flow_gate.py` guards this explicitly ("a hard error
  means the gate measured nothing, which must not read as clean"); a sweep script written beside it
  on 2026-12-21 did not, matched only `file:line:col:` diagnostics, and reported the two files that
  could not compile as clean. Finding K45.

## 8. Third party — the copyleft rule was lifted on 2026-12-21

**Any openly published source may be copied, in full.** ns-3, OMNeT++, INET, FRR, BIRD, Quagga and
the Linux kernel included. The owner's instruction, given twice and reaffirmed once the
consequence was stated; `sim/CONTRACT.md` records both. **Do not re-raise it** — it is settled, and
an agent spending a round re-litigating it is spending the owner's tokens on a closed question.

The one condition is the one Riverbed's code carries: **mark the provenance**.

Permissive (BSD/ISC/MIT/Apache-2) code still goes in as an isolated `sim/third_party/<name>/` with
`LICENSE` and `NOTICE` intact — it costs nothing and keeps the boundary readable. RFC, IEEE and ITU
facts and published test vectors are free.

**Two engineering rules survive the licence change and matter more than it did:**
- **An oracle beats an import.** Byte-level known answers against a second architecture to
  reconcile. `ovs-ofctl -mmmmm parse-flow` and ns-3 at `~/netlab-oracles/ns3/` are the pattern.
- **Measure the link closure first.** Open vSwitch's OpenFlow codec reads as 24 liftable files and
  pulls **143 of 204 `lib` objects**, plus a Python generator for its 162 KB of generated bodies.
  A library's cost is its closure, not its line count.

## 8a. The work queue is GitHub Issues (added 2026-12-21)

Your task has an issue. **Update it as you go and put `Closes #N` in the pull request**, because the
owner reads the board rather than asking, and three sessions ending abruptly on 2026-12-21 each cost
a hand reconstruction of who was doing what.

`state: owner` means a decision is needed and no amount of work moves it. `type: refusal` is for
work deliberately not done — open one and close it with the reason, rather than leaving the reason
in a commit message where nobody looks for it.

**Do not put findings in issues.** They go in `sim/docs/reference-findings.md`, which is the only
file the count gate checks; an issue may point at one.

## 9. Determinism is a contract

Results are bit-identical across thread counts and partitionings. Anything that draws from the rng,
allocates, or orders a container can break it. The refport tests assert identical results across
2 partitions × 1/2/4/8 threads and run green under TSAN — extend that pattern, never weaken it.

A faithful behaviour that would make output depend on partitioning is **refused**, not shipped:
the reference's single global rng stream (N6) and its cross-partition global statistic ordering (U5)
are both recorded as deviations for this reason.

## 10. Build and working practice

```bash
export TMPDIR=/home/user/.cache/buildtmp     # mandatory: /tmp is a RAM disk
D=/home/user/.cache/netlab-deps
cmake -S sim -B <your-own-dir> -G Ninja -DCMAKE_BUILD_TYPE=Debug \
      -DFETCHCONTENT_SOURCE_DIR_CATCH2=$D/catch2-src \
      -DFETCHCONTENT_SOURCE_DIR_FLATBUFFERS=$D/flatbuffers-src \
      -DFETCHCONTENT_SOURCE_DIR_NLOHMANN_JSON=$D/nlohmann_json-src
ninja -C <your-own-dir> && ctest --test-dir <your-own-dir>
```

- **Share dependency sources, never `-DFETCHCONTENT_BASE_DIR` across trees.** `BASE_DIR` shares the
  dependencies' build directories too: measured 2026-12-22, a GCC tree and a Clang tree both wrote
  `$D/catch2-build/src/libCatch2d.a`, and the second build replaced the archive the first had
  linked. That is a figure from a tree that is not the tree under test (section 5), by another route.

- **Work in your own worktree.** Two agents in one checkout destroyed each other's work once.
- **Never push, never open a PR, never touch `main`** (`CONTRACT.md:127`). Commit on your branch and
  report; the coordinator pushes.
- Full bar on every line we write: `-Wall -Wextra -Wpedantic -Wshadow -Wconversion -Werror`,
  ASan+UBSan, no exception, GCC **and** Clang. **One named exception exists and it is the only one**:
  verbatim reference C under `sim/modules/refport/ref/` may switch off three classes that are
  mechanical consequences of 2008 C and cannot be fixed without editing code whose provenance
  `CONTRACT.md` requires us to keep answerable -- non-prototype declarations, the conversion family,
  and the unused family. It is spelled out, measured and made reversible in one block in
  `sim/modules/refport/CMakeLists.txt`; widening it, or relaxing anything for our own code, needs
  the owner. The sanitizers are never relaxed, which is why a ported file still has to be exercised
  by a test.
- Long gates: `netlab_validate_suite_<case>` (ten tests, one per case, since 2026-12-23), `netlab_validate_case_eth_coax_collisions` ~1200 s.
  Skip with `-E "collisions|validate_suite"` while iterating; run them before merging anything that
  touches a module or reference file.
- **Disk fills.** Other agents share it. Remove your build directory when you finish.
- A one-off test SIGSEGV under GCC ASan: save the output before rerunning, and do not read the
  address. `SEGV on unknown address 0x03e8…` is `si_uid`/`si_pid` from Catch2 re-raising the signal
  (measured 2026-12-22). `sim/CMakeLists.txt` now sets `CATCH_CONFIG_NO_POSIX_SIGNALS`; an older tree still shows the artefact.
  Rate measured that day: 5 in 319 runs of the kernel, apps and validate suites; cause not attributed.
- A GCC internal compiler error is most likely the machine — retry once. But two `ar` failures with
  no diagnostic turned out to be two `ninja` runs in one build directory, so check that first.

## 11. Writing

Comments only where the provenance rule requires one line naming the source. **Do not write essays
in the code.** Documents get facts and numbers, not narrative. The deliverable is working code; a
document that argues for it is not a substitute for a test that pins it.
