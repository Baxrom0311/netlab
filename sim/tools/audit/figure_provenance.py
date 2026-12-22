#!/usr/bin/env python3
"""Counts for the figure-provenance sweep (issue #267).

    python3 sim/tools/audit/figure_provenance.py            # per-document table, totals, coverage
    python3 sim/tools/audit/figure_provenance.py --class D  # the rows of one class

    python3 sim/tools/audit/figure_provenance.py --reanchor # move every row's line number to the
                                                            # working tree; rewrites the ledger

Reads figure_provenance_ledger.tsv beside it. Coverage is the highest line a reader recorded
against the document's length: a lower bound on how far the reader got, not proof it read it all.

Line numbers. A row points at a line of its document AS OF THE COMMIT THAT LAST CHANGED THE LEDGER
(the `# anchored:` header line says so). Editing a document therefore owes a `--reanchor` in the
same commit: it diffs each document at that commit against the working tree and moves every row
whose line survived; a row whose line was itself changed is moved with the nearest surviving line
above it and listed, because only a reader can say where it belongs now. Run it once per commit
and before editing any row; it refuses when the ledger already has uncommitted changes.
"""
import collections, difflib, pathlib, re, subprocess, sys

here = pathlib.Path(__file__).resolve().parent
root = here.parents[2]
ledger = here / "figure_provenance_ledger.tsv"
MARK = "# anchored: every line number is against the commit that last changed this file"


def reanchor():
    # Rows are against the ledger's last commit only while the ledger itself is unchanged since
    # then. Run twice between commits and every row would move twice, so refuse.
    dirty = subprocess.run(["git", "-C", str(root), "diff", "--quiet", "HEAD", "--", str(ledger)]).returncode
    if dirty and "--force" not in sys.argv:
        sys.exit("the ledger has uncommitted changes, so its rows may already be re-anchored: run "
                 "--reanchor FIRST, before editing rows, once per commit (or pass --force)")
    text = ledger.read_text().split("\n")
    marked = any(l.startswith(MARK) for l in text)
    last = subprocess.check_output(["git", "-C", str(root), "log", "-1", "--format=%H", "--", str(ledger)],
                                   text=True).strip()
    # Before the marker existed each document's header named the commit its rows were taken on.
    legacy = {}
    for l in text:
        if l.startswith("# sim/"):
            found = re.findall(r"(?:on|against) ([0-9a-f]{8})", l)
            if found:
                legacy[l[2:].split(":")[0]] = found[-1]
    maps = {}

    def mapping(doc):
        if doc not in maps:
            base = last if marked else legacy.get(doc, "1181571f")
            old = subprocess.check_output(["git", "-C", str(root), "show", f"{base}:{doc}"], text=True).split("\n")
            new = (root / doc).read_text().split("\n")
            m = {}
            for a, b, size in difflib.SequenceMatcher(None, old, new, autojunk=False).get_matching_blocks():
                for k in range(size):
                    m[a + k] = b + k
            maps[doc] = m
        return maps[doc]

    same = moved = 0
    orphans = []
    out = []
    for l in text:
        if not l.strip() or l.startswith("#"):
            out.append(l)
            continue
        f = l.split("\t")
        m = mapping(f[0])
        i = int(f[1]) - 1
        if i in m:
            j = m[i]
        else:
            k = i
            while k >= 0 and k not in m:
                k -= 1
            j = (m[k] + 1) if k >= 0 else 0
            orphans.append(f"{f[0]}:{f[1]} -> {j + 1}  {f[4][:70]}")
        same += j == i
        moved += j != i
        f[1] = str(j + 1)
        out.append("\t".join(f))
    if not marked:
        out.insert(1, MARK + " (see figure_provenance.py --reanchor).")
    ledger.write_text("\n".join(out))
    print(f"re-anchored: {same} rows unchanged, {moved} moved, of which {len(orphans)} sat on a line that "
          f"was itself changed and were moved with the line above:")
    for o in orphans:
        print("  " + o)


if "--reanchor" in sys.argv:
    reanchor()
    sys.exit(0)

rows = [l.rstrip("\n").split("\t") for l in open(ledger)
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
