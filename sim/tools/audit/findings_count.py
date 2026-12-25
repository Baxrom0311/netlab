#!/usr/bin/env python3
"""The register's declared count, recounted: `    open findings: N` in sim/docs/reference-findings.md
must equal the number of entries whose `- **Status:**` starts with `open`
(netlab_reference_findings_tests holds it to that).

    python3 sim/tools/audit/findings_count.py           # print declared and counted; exit 1 if they differ
    python3 sim/tools/audit/findings_count.py --write   # set the declared line to the count

Why a merge needs it. Two branches that each open one finding each raise 80 to 81. Git sees the
same change on both sides and merges it without a conflict, so the merged register says 81 with 82
open, and nothing but the findings test notices; merges of this repository have landed that way
more than once (a merge of main into sim/release-build, #335, said 79 with 80 open). After any merge that
touches the register, run this with --write, or install the merge driver once per
clone (every worktree of the clone shares it):

    git config merge.findings-count.name "reference-findings.md, then recount open findings"
    git config merge.findings-count.driver "python3 sim/tools/audit/findings_count.py --merge %O %A %B"

With `.gitattributes` naming that driver for the register, git runs it whenever both sides changed
the file: it does git's own three-way merge (`git merge-file`), then sets the declared line to the
count. A conflict that is nothing but the declared line on both sides is resolved the same way;
every other conflict is left marked, as git would leave it. In a clone that has not configured
the driver, git ignores the attribute and merges as it always has.

The count mirrors the C++ parser in sim/modules/validate/tests/test_reference_findings.cpp: an
entry starts at a line beginning `### `, its status is the last `- **Status:**` line before the
next one, and it is open when that status starts with `open`.
"""
import pathlib, re, subprocess, sys

DECL = "    open findings: "
DEFAULT = pathlib.Path(__file__).resolve().parents[2] / "docs" / "reference-findings.md"


def count_open(lines):
    statuses = []
    for line in lines:
        if line.startswith("### "):
            statuses.append("")
        elif statuses and line.startswith("- **Status:**"):
            statuses[-1] = line[len("- **Status:**"):].lstrip(" ")
    return sum(1 for s in statuses if s.startswith("open"))


def recount(text):
    """The text with its declared line set to the count, and (declared, counted)."""
    lines = text.split("\n")
    n = count_open(lines)
    declared = None
    for i, line in enumerate(lines):
        if line.startswith(DECL):
            declared = int(line[len(DECL):])
            lines[i] = f"{DECL}{n}"
    return "\n".join(lines), declared, n


CONFLICT = re.compile(r"^<<<<<<< [^\n]*\n(.*?)^=======\n(.*?)^>>>>>>> [^\n]*\n", re.M | re.S)


def only_the_count(side):
    return all(l.startswith(DECL) for l in side.split("\n") if l) and side.strip()


def merge(base, ours, theirs):
    # %A is ours and receives the result; exit 0 = merged clean, non-zero = conflicts left.
    r = subprocess.run(["git", "merge-file", "-L", "ours", "-L", "base", "-L", "theirs", ours, base, theirs])
    text = pathlib.Path(ours).read_text()
    if r.returncode < 0 or r.returncode > 127:
        return 2
    text = CONFLICT.sub(lambda m: m.group(1) if only_the_count(m.group(1)) and only_the_count(m.group(2))
                        else m.group(0), text)
    left = len(CONFLICT.findall(text))
    new, declared, n = recount(text)
    pathlib.Path(ours).write_text(new)
    if declared is not None and declared != n:
        print(f"findings_count: merged register declared {declared} open findings, {n} are open; "
              f"recounted to {n}", file=sys.stderr)
    return 1 if left else 0


if len(sys.argv) >= 2 and sys.argv[1] == "--merge":
    sys.exit(merge(*sys.argv[2:5]))
path = pathlib.Path(next((a for a in sys.argv[1:] if not a.startswith("--")), DEFAULT))
new, declared, n = recount(path.read_text())
if declared is None:
    sys.exit(f"{path}: no '{DECL.strip()} N' line")
if "--write" in sys.argv:
    path.write_text(new)
    print(f"open findings: {declared} -> {n}" if declared != n else f"open findings: {n}, unchanged")
    sys.exit(0)
print(f"declared {declared}, counted {n}" + ("" if declared == n else
      "; recount: python3 sim/tools/audit/findings_count.py --write"))
sys.exit(0 if declared == n else 1)
