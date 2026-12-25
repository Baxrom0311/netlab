#!/usr/bin/env python3
"""Counts for the figure-provenance sweep (issue #267), and the check that holds its rows to the
documents they point into.

    python3 sim/tools/audit/figure_provenance.py            # per-document table, totals, coverage
    python3 sim/tools/audit/figure_provenance.py --class D  # the rows of one class
    python3 sim/tools/audit/figure_provenance.py --check    # every row's line still carries the text
                                                            # it was anchored to (a ctest; no git)
    python3 sim/tools/audit/figure_provenance.py --reanchor [--base <commit>]
                                                            # move every row whose line no longer
                                                            # matches; rewrites the ledger

Reads figure_provenance_ledger.tsv beside it (or --ledger PATH, with --root the tree the documents
are in; both exist for the tool's own tests). Coverage is the highest line a reader recorded against
the document's length: a lower bound on how far the reader got, not proof it read it all.

Anchors. A row is doc, line, class, flags, summary, evidence, ANCHOR. The anchor is the first 12 hex
digits of the SHA-1 of the anchored line, trailing whitespace stripped, and the line must not be
blank. --check holds every row to it: the line number has to name a line whose hash is the anchor,
against the working tree. Until 2026-12-25 the ledger stored no anchor and the counts did not look
at the documents at all, so a row could point anywhere and nothing failed. On main 8913dc99, measured
by --check with the anchors of the commit that added them, 267 of 1008 rows pointed elsewhere, 127
of them by 100 to 631 lines. A hash was chosen over a copy of the text so a row stays one line and
a long table row's text is not stored twice; --check prints the line's text, and where the anchored
text went if it is still in the document.

Re-anchoring. Editing a document that has rows owes a --reanchor in the same commit, and --check
fails until it is run. A row whose line still matches is left alone, so running it twice moves
nothing. A row whose anchored text is still in the document moves to it: to the copy nearest where
a diff of the document predicts, if there are several. A row whose text is gone - its line was
itself edited - moves to where the diff predicts (the line after the nearest surviving line above
it, or the next non-blank line after that), is re-hashed there, and is listed, because only a reader
can say whether the row belongs there now.

The diff is of the document at --base against the working tree. --base defaults to HEAD, which is
right whenever the ledger in HEAD passed --check, which ctest makes the normal case. Pass --base
explicitly when the rows are anchored against some other tree than HEAD's:

  * in a merge whose ledger you took from the other side (`git checkout --theirs` on the ledger,
    or a merge helper that keeps the other side's rows): `--base MERGE_HEAD`, because the rows are
    anchored to the other side's documents and HEAD is your side;
  * after a rebase or cherry-pick that carried the ledger from elsewhere: the commit it came from.

The base decides only the rows whose anchored text is gone and the choice between several copies of
a line; every other row is found by its text whatever the base. A wrong base therefore misplaces
only the rows --reanchor lists, and those are the ones to read.
"""
import argparse, collections, difflib, hashlib, pathlib, subprocess, sys

here = pathlib.Path(__file__).resolve().parent
ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
ap.add_argument("--class", dest="klass")
ap.add_argument("--check", action="store_true")
ap.add_argument("--reanchor", action="store_true")
ap.add_argument("--base", default="HEAD", help="the commit the rows are anchored against (--reanchor)")
ap.add_argument("--ledger", type=pathlib.Path, default=here / "figure_provenance_ledger.tsv")
ap.add_argument("--root", type=pathlib.Path, default=here.parents[2])
args = ap.parse_args()
root, ledger = args.root.resolve(), args.ledger.resolve()
NFIELDS = 7


def anchor(line):
    return hashlib.sha1(line.rstrip().encode()).hexdigest()[:12]


def is_row(l):
    return l.strip() and not l.startswith("#")


docs_cache = {}


def doc_lines(doc):
    if doc not in docs_cache:
        p = root / doc
        docs_cache[doc] = p.read_text().split("\n") if p.is_file() else None
    return docs_cache[doc]


def check():
    bad = []
    for n, l in enumerate(ledger.read_text().split("\n"), 1):
        if not is_row(l):
            continue
        f = l.split("\t")
        where = f"{f[0]}:{f[1] if len(f) > 1 else '?'}"
        what = f[4][:70] if len(f) > 4 else ""
        if len(f) != NFIELDS:
            bad.append(f"ledger line {n}: {len(f)} fields, not {NFIELDS} (no anchor?)  {where}")
            continue
        text = doc_lines(f[0])
        if text is None:
            bad.append(f"{where}: no such document  [{what}]")
            continue
        i = int(f[1]) - 1
        if not 0 <= i < len(text):
            bad.append(f"{where}: past the end of the document ({len(text)} lines)  [{what}]")
            continue
        if not text[i].strip():
            bad.append(f"{where}: the anchored line is blank  [{what}]")
            continue
        if anchor(text[i]) != f[6]:
            at = [str(k + 1) for k, t in enumerate(text) if t.strip() and anchor(t) == f[6]]
            gone = (f"the anchored text is at line {', '.join(at[:5])}" if at else
                    "the anchored text is in no line of the document: that line was edited")
            bad.append(f"{where}: line does not match its anchor; {gone}  [{what}]\n"
                       f"      line {f[1]} is now: {text[i].strip()[:100]}")
    rows = sum(1 for l in ledger.read_text().split("\n") if is_row(l))
    if bad:
        print(f"{len(bad)} of {rows} ledger rows are not anchored where they say:")
        for b in bad:
            print("  " + b)
        print("fix: python3 sim/tools/audit/figure_provenance.py --reanchor  (in a merge that took the "
              "other side's ledger, add --base MERGE_HEAD; see the tool's docstring)")
        sys.exit(1)
    print(f"all {rows} ledger rows match the line they are anchored to")


def reanchor():
    maps = {}

    def predicted(doc, i):
        """Where the document at --base's line i is in the working tree, and whether it survived."""
        if doc not in maps:
            r = subprocess.run(["git", "-C", str(root), "show", f"{args.base}:{doc}"],
                               capture_output=True, text=True)
            m = None
            if r.returncode == 0:
                m = {}
                sm = difflib.SequenceMatcher(None, r.stdout.split("\n"), doc_lines(doc), autojunk=False)
                for a, b, size in sm.get_matching_blocks():
                    for k in range(size):
                        m[a + k] = b + k
            maps[doc] = m
        m = maps[doc]
        if m is None:       # not in the base: keep the number as the best guess
            return i, False
        if i in m:
            return m[i], True
        k = i
        while k >= 0 and k not in m:
            k -= 1
        return (m[k] + 1) if k >= 0 else 0, False

    kept = by_text = 0
    orphans = []
    out = []
    for l in ledger.read_text().split("\n"):
        if not is_row(l):
            out.append(l)
            continue
        f = l.split("\t")
        if len(f) == NFIELDS - 1:
            f.append("")
        text = doc_lines(f[0])
        if text is None:
            sys.exit(f"{f[0]}: no such document; a row for a deleted document has to be removed by hand")
        i = int(f[1]) - 1
        if 0 <= i < len(text) and text[i].strip() and anchor(text[i]) == f[6]:
            kept += 1
            out.append("\t".join(f))
            continue
        j, survived = predicted(f[0], i)
        hits = [k for k, t in enumerate(text) if f[6] and t.strip() and anchor(t) == f[6]]
        if hits:
            j = min(hits, key=lambda k: (abs(k - j), k))
            by_text += 1
        else:
            j = min(max(j, 0), len(text) - 1)
            while j < len(text) - 1 and not text[j].strip():
                j += 1
            orphans.append(f"{f[0]}:{f[1]} -> {j + 1}  {f[4][:70]}")
        f[1], f[6] = str(j + 1), anchor(text[j])
        out.append("\t".join(f))
    ledger.write_text("\n".join(out))
    print(f"re-anchored against {args.base}: {kept} rows unchanged, {by_text} moved to their anchored "
          f"text, {len(orphans)} whose anchored text is gone, moved to where the diff puts them and "
          f"re-hashed there (read these):")
    for o in orphans:
        print("  " + o)


if args.check:
    check()
    sys.exit(0)
if args.reanchor:
    reanchor()
    sys.exit(0)

rows = [l.split("\t") for l in ledger.read_text().split("\n") if is_row(l)]
assert all(len(r) == NFIELDS and r[2] in "ABCDU" for r in rows)

if args.klass:
    for r in rows:
        if r[2] == args.klass:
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
