#!/usr/bin/env python3
"""Hold every build type to the same validation numbers: the cheap guard behind running the long
gates from an optimised build.

PROVENANCE: ours (2026-12-30). The long validation gates (the ten `netlab_validate_suite_<case>`,
`netlab_validate_case_eth_coax_collisions` and the 21 `netlab_validate_suite_long_wlan_pcf_vs_dcf*`)
run from a Release tree since 2026-12-30, on the measured fact that a Release build and the Debug
ASan/UBSan build produce byte-identical reports for every validate case and gate
(`sim/docs/validation.md`, section 7.3). This test is what keeps that fact true: it runs one seed of
a few short cases with `netlab-validate run-seed` and compares the kept `measured.tsv` -- every
compared statistic of that seed at 17 significant digits, which round-trips a double -- byte for
byte against the copy committed under `sim/validation/build-agreement/`. The same test runs in the
Debug suite and in the Release gate run (label `agreement`), so a change that makes the two builds
disagree fails in at least one of them, whichever build the committed copy was taken from.

    python3 -I sim/tools/audit/build_agreement.py --validate <netlab-validate> \\
        --golden sim/validation/build-agreement --work <dir> [--update]

The runs are named by the committed files: `<case>.seed<N>.tsv` is case <case>, seed <N>.
`--update` rewrites them from this build instead of comparing; a change that moves one of these
cases' numbers on purpose re-takes them that way, from either build, and the other build's run of
this test is then the check that it agrees. Exit status: 0 identical, 1 a difference or a failed
run, 64 a usage error.
"""
import argparse
import os
import re
import subprocess
import sys

NAME = re.compile(r"^(?P<case>[a-z0-9-]+)\.seed(?P<seed>[0-9]+)\.tsv$")


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--validate", required=True, help="the netlab-validate executable")
    ap.add_argument("--golden", required=True, help="directory of <case>.seed<N>.tsv files")
    ap.add_argument("--work", required=True, help="scratch directory for the runs")
    ap.add_argument("--update", action="store_true", help="rewrite the committed files from this build")
    try:
        a = ap.parse_args()
    except SystemExit:
        return 64
    runs = []
    for f in sorted(os.listdir(a.golden)):
        m = NAME.match(f)
        if m:
            runs.append((m["case"], m["seed"], os.path.join(a.golden, f)))
        elif f.endswith(".tsv"):
            print(f"build_agreement: {f}: not named <case>.seed<N>.tsv", file=sys.stderr)
            return 1
    if not runs:
        print(f"build_agreement: no <case>.seed<N>.tsv in {a.golden}", file=sys.stderr)
        return 1
    bad = 0
    for case, seed, golden in runs:
        work = os.path.join(a.work, f"{case}.seed{seed}")
        p = subprocess.run([a.validate, "run-seed", case, "--seed", seed, "--work-dir", work],
                           capture_output=True, text=True)
        measured = os.path.join(work, case, f"seed-{seed}", "measured.tsv")
        if p.returncode != 0 or not os.path.exists(measured):
            print(f"FAIL {case} seed {seed}: run-seed exited {p.returncode}\n{p.stdout}{p.stderr}")
            bad += 1
            continue
        got = open(measured, "rb").read()
        if a.update:
            with open(golden, "wb") as out:
                out.write(got)
            print(f"updated {case} seed {seed}: {len(got.splitlines()) - 1} values")
            continue
        want = open(golden, "rb").read()
        if got == want:
            print(f"same {case} seed {seed}: {len(got.splitlines()) - 1} values, byte-identical")
            continue
        bad += 1
        print(f"DIFFER {case} seed {seed}: this build's {measured} against {golden}")
        g, w = got.decode().splitlines(), want.decode().splitlines()
        for i in range(max(len(g), len(w))):
            x = g[i] if i < len(g) else "<missing>"
            y = w[i] if i < len(w) else "<missing>"
            if x != y:
                print(f"  line {i + 1}\n    this build: {x}\n    committed:  {y}")
    if bad and not a.update:
        print("\nThis build's numbers are not the committed ones. If the change meant to move them, "
              "re-take the files with --update (the command is in this script's docstring) and run "
              "this test in BOTH a Debug and a Release tree: the long gates run from Release on the "
              "condition that the two agree (sim/docs/validation.md, section 7.3).")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
