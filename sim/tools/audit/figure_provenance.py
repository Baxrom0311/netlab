#!/usr/bin/env python3
"""Counts for the figure-provenance sweep (issue #267).

    python3 sim/tools/audit/figure_provenance.py            # per-document table, totals, coverage
    python3 sim/tools/audit/figure_provenance.py --class D  # the rows of one class

Reads figure_provenance_ledger.tsv beside it. Coverage is the highest line a reader recorded
against the document's length: a lower bound on how far the reader got, not proof it read it all.
"""
import collections, pathlib, subprocess, sys

here = pathlib.Path(__file__).resolve().parent
root = here.parents[2]
rows = [l.rstrip("\n").split("\t") for l in open(here / "figure_provenance_ledger.tsv")
        if l.strip() and not l.startswith("#")]
assert all(len(r) == 6 and r[2] in "ABCDU" for r in rows)

if "--class" in sys.argv:
    want = sys.argv[sys.argv.index("--class") + 1]
    for r in rows:
        if r[2] == want:
            print(f"{r[0]}:{r[1]} [{r[3]}] {r[4]} || {r[5]}")
    sys.exit(0)

docs = subprocess.check_output(["git", "-C", str(root), "ls-files", "sim/*.md", "sim/**/*.md"],
                               text=True).split()
per = collections.defaultdict(collections.Counter)
top = collections.defaultdict(int)
for r in rows:
    per[r[0]][r[2]] += 1
    top[r[0]] = max(top[r[0]], int(r[1]))
print(f"{'document':56} {'A':>4} {'B':>4} {'C':>4} {'D':>4} {'U':>4} {'all':>5}  read-to/lines")
tot = collections.Counter()
for d in sorted(per):
    c = per[d]
    tot.update(c)
    n = sum(1 for _ in open(root / d))
    print(f"{d:56} {c['A']:4} {c['B']:4} {c['C']:4} {c['D']:4} {c['U']:4} {sum(c.values()):5}  {top[d]}/{n}")
print(f"{'TOTAL (' + str(len(per)) + ' documents)':56} {tot['A']:4} {tot['B']:4} {tot['C']:4} "
      f"{tot['D']:4} {tot['U']:4} {sum(tot.values()):5}")
print("U = machine-recorded, not read in context; it is not a provenance class")
flags = collections.Counter(f for r in rows for f in r[3].split(",") if f != "-")
print("flags:", ", ".join(f"{k}={v}" for k, v in sorted(flags.items())))
print("documents with a D row:", sum(1 for d in per if per[d]["D"]))
missing = [d for d in docs if d not in per]
print(f"no row at all ({len(missing)} of {len(docs)} documents, unswept or figure-free):")
for d in missing:
    print("  " + d)
