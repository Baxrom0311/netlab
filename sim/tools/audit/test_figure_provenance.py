#!/usr/bin/env python3
"""The figure-provenance tool's own tests: --check fails on a mis-anchored row, --reanchor repairs
it and is idempotent, an edited line is listed, and --base is what makes a merge that took the other
side's ledger come out right. Each case builds a throwaway git repository under $TMPDIR."""
import hashlib, os, pathlib, subprocess, sys, tempfile

TOOL = pathlib.Path(__file__).resolve().parent / "figure_provenance.py"
ENV = dict(os.environ, GIT_CONFIG_GLOBAL="/dev/null", GIT_CONFIG_NOSYSTEM="1",
           GIT_AUTHOR_NAME="t", GIT_AUTHOR_EMAIL="t@t", GIT_COMMITTER_NAME="t", GIT_COMMITTER_EMAIL="t@t")
failures = []


def anchor(s):
    return hashlib.sha1(s.rstrip().encode()).hexdigest()[:12]


class Repo:
    def __init__(self, d):
        self.d = pathlib.Path(d)
        self.git("init", "-q", "-b", "main")

    def git(self, *a, ok=True):
        r = subprocess.run(["git", "-C", str(self.d), *a], env=ENV, capture_output=True, text=True)
        if ok and r.returncode:
            raise RuntimeError(f"git {a}: {r.stderr}")
        return r

    def write(self, name, lines):
        (self.d / name).write_text("\n".join(lines) + "\n")

    def row(self, line, text, summary="fig"):
        return "\t".join(["doc.md", str(line), "B", "-", summary, "evidence", anchor(text)])

    def ledger(self, *rows):
        (self.d / "ledger.tsv").write_text("# header\n" + "\n".join(rows))

    def rows(self):
        return [l.split("\t") for l in (self.d / "ledger.tsv").read_text().split("\n")
                if l.strip() and not l.startswith("#")]

    def tool(self, *a):
        return subprocess.run([sys.executable, "-I", str(TOOL), "--root", str(self.d),
                               "--ledger", str(self.d / "ledger.tsv"), *a],
                              env=ENV, capture_output=True, text=True)

    def commit(self, msg):
        self.git("add", "-A")
        self.git("commit", "-q", "-m", msg)


def expect(name, cond, detail=""):
    if not cond:
        failures.append(f"{name}: {detail}")


def case_check_and_reanchor(d):
    r = Repo(d)
    r.write("doc.md", ["# t", "intro", "| fig | 1 |", "tail"])
    r.ledger(r.row(3, "| fig | 1 |"))
    r.commit("c")
    expect("green on a matching row", r.tool("--check").returncode == 0, r.tool("--check").stdout)

    r.write("doc.md", ["# t", "new a", "new b", "intro", "| fig | 1 |", "tail"])
    c = r.tool("--check")
    expect("red after lines are inserted above", c.returncode == 1, c.stdout)
    expect("names where the text went", "anchored text is at line 5" in c.stdout, c.stdout)

    r.ledger(r.row(4, "| fig | 1 |"))   # a blank-free line that is not the anchored one
    expect("red on a row pointing at the wrong line", r.tool("--check").returncode == 1)

    a = r.tool("--reanchor")
    expect("reanchor exits 0", a.returncode == 0, a.stderr)
    expect("row moved to its text", r.rows()[0][1] == "5", r.rows())
    expect("green after reanchor", r.tool("--check").returncode == 0, r.tool("--check").stdout)
    before = (r.d / "ledger.tsv").read_bytes()
    r.tool("--reanchor")
    expect("a second reanchor moves nothing", (r.d / "ledger.tsv").read_bytes() == before)


def case_edited_line(d):
    r = Repo(d)
    r.write("doc.md", ["# t", "", "| fig | 1 |", "tail"])
    r.ledger(r.row(3, "| fig | 1 |"))
    r.commit("c")
    r.write("doc.md", ["# t", "more", "", "| fig | 2 |", "tail"])
    expect("red after the anchored line is edited", r.tool("--check").returncode == 1)
    a = r.tool("--reanchor")
    expect("edited line is listed", "doc.md:3 -> 4" in a.stdout, a.stdout)
    expect("edited line re-hashed in place", r.rows()[0][1:7:5] == ["4", anchor("| fig | 2 |")], r.rows())
    expect("green after reanchor of an edit", r.tool("--check").returncode == 0)


def case_blank_and_missing(d):
    r = Repo(d)
    r.write("doc.md", ["# t", "", "x"])
    r.ledger(r.row(2, ""))
    expect("a blank anchored line is refused", "blank" in r.tool("--check").stdout)
    r.ledger(r.row(9, "x"))
    expect("a line past the end is refused", "past the end" in r.tool("--check").stdout)
    (r.d / "ledger.tsv").write_text("doc.md\t3\tB\t-\tfig\tevidence\n")
    expect("a row without an anchor is refused", "no anchor" in r.tool("--check").stdout)


def case_merge_base(d):
    # The common ancestor anchors the row at the figure. Main inserts four lines at the top; the
    # side branch inserts two lines above the figure and edits the figure itself. The merge takes
    # main's ledger, so the row is anchored against main's document and its text is gone.
    r = Repo(d)
    common = ["h", "p1", "p2", "p3", "p4", "intro", "| fig | 1 |", "t1", "t2", "t3"]
    r.write("doc.md", common)
    r.ledger(r.row(7, "| fig | 1 |"))
    r.commit("common")
    r.git("checkout", "-q", "-b", "side")
    side = common[:3] + ["s1", "s2"] + common[3:6] + ["| fig | 2 |"] + common[7:]
    r.write("doc.md", side)
    r.tool("--reanchor")
    r.commit("side")
    r.git("checkout", "-q", "main")
    r.write("doc.md", ["m1", "m2", "m3", "m4"] + common)
    r.tool("--reanchor")
    expect("main's reanchor", r.rows()[0][1] == "11", r.rows())
    r.commit("main")
    r.git("checkout", "-q", "side")
    r.git("merge", "-q", "main", ok=False)           # the ledger conflicts; the document does not
    r.git("checkout", "--theirs", "ledger.tsv")
    merged = (r.d / "doc.md").read_text().split("\n")
    expect("document merged cleanly", merged[12] == "| fig | 2 |", merged)
    saved = (r.d / "ledger.tsv").read_text()

    r.tool("--reanchor")                              # base HEAD: the side's document, wrongly
    expect("default base misplaces the edited row", r.rows()[0][1] == "15", r.rows())
    (r.d / "ledger.tsv").write_text(saved)
    a = r.tool("--reanchor", "--base", "MERGE_HEAD")  # the side the ledger came from
    expect("--base MERGE_HEAD places it on the figure", r.rows()[0][1] == "13", (r.rows(), a.stdout))
    expect("and lists it", "doc.md:11 -> 13" in a.stdout, a.stdout)


for case in (case_check_and_reanchor, case_edited_line, case_blank_and_missing, case_merge_base):
    with tempfile.TemporaryDirectory() as d:
        try:
            case(d)
        except Exception as e:  # a git or tool failure is a test failure, with its message
            failures.append(f"{case.__name__}: {e!r}")
if failures:
    print("\n".join(failures))
    sys.exit(1)
print("figure_provenance: all cases pass")
