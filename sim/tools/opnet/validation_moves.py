#!/usr/bin/env python3
"""Say which validation statistics moved between two reports, and whether toward the reference.

PROVENANCE: ours. Reads two `--json` reports of `netlab-validate run` (the suite's are
build/modules/validate/validation-report-<case>.json, one per case since 2026-12-23 - pass the
directory and every `validation-report-*.json` in it is read; the loaded coax case's collisions-report.json) and
compares, statistic by statistic, the per-seed values this simulator produced. A statistic "moved"
when any seed's value differs at all -- the reports are produced by a deterministic simulator, so
an unchanged kernel gives identical values, not merely close ones.

    python3 -I sim/tools/opnet/validation_moves.py before.json after.json [--all]

For each moved statistic: its mean before and after, the reference's mean, the distance of each
from the reference, and `toward`, `away` or `same distance`; the verdict before and after when it
changed. `--all` also lists the unmoved ones by count per case. Exit status is 0 always: this
describes a change, it does not judge one.
"""
import glob
import json
import os
import sys


def load(path):
    """A report file, or a directory whose `validation-report-*.json` files are read together."""
    paths = sorted(glob.glob(os.path.join(path, "validation-report-*.json"))) if os.path.isdir(path) else [path]
    if not paths:
        sys.exit(f"validation_moves: no validation-report-*.json in {path}")
    out = {}
    for p in paths:
        for case in json.load(open(p))["cases"]:
            for c in case.get("comparisons", []):
                out[(case["id"], c["statistic"])] = c
    return out


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    if len(args) != 2:
        sys.exit(__doc__)
    before, after = load(args[0]), load(args[1])
    moved = toward = away = same = 0
    per_case = {}
    for key in sorted(before.keys() | after.keys()):
        case, stat = key
        b, a = before.get(key), after.get(key)
        tally = per_case.setdefault(case, [0, 0])
        tally[1] += 1
        if b is None or a is None:
            print(f"{case} | {stat}: only in {'after' if b is None else 'before'}")
            continue
        bv, av = b["ours"].get("values"), a["ours"].get("values")
        if bv == av and b["ours"]["mean"] == a["ours"]["mean"]:
            continue
        moved += 1
        tally[0] += 1
        ref = a.get("reference", {}).get("mean", a.get("reference_value"))
        bm, am = b["ours"]["mean"], a["ours"]["mean"]
        line = f"{case} | {stat}\n    ours {bm:.9g} -> {am:.9g}"
        if ref is not None:
            db, da = abs(bm - ref), abs(am - ref)
            if da < db:
                word = "toward"
                toward += 1
            elif da > db:
                word = "away"
                away += 1
            else:
                word = "same distance"
                same += 1
            line += f"   reference {ref:.9g}   |ours-ref| {db:.6g} -> {da:.6g}   {word}"
        if b["verdict"] != a["verdict"]:
            line += f"   VERDICT {b['verdict']} -> {a['verdict']}"
        differing = sum(1 for x, y in zip(bv or [], av or []) if x != y)
        line += f"   ({differing} of {len(av or [])} seeds differ)"
        print(line)
    print(f"\n{moved} statistics moved of {len(before.keys() | after.keys())}: "
          f"{toward} toward the reference, {away} away, {same} at the same distance")
    for case, (m, n) in sorted(per_case.items()):
        if m or "--all" in sys.argv:
            print(f"  {case}: {m} of {n}")


if __name__ == "__main__":
    main()
