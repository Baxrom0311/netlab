#!/usr/bin/env python3
"""findings_count.py's own tests, each in a throwaway git repository under $TMPDIR: two branches that
each open a finding merge silently to a wrong count without the driver and to the right one with
it; a conflict that is only the count is resolved; any other conflict is left; without the driver
configured the attribute changes nothing."""
import os, pathlib, subprocess, sys, tempfile

TOOL = pathlib.Path(__file__).resolve().parent / "findings_count.py"
ENV = dict(os.environ, GIT_CONFIG_GLOBAL="/dev/null", GIT_CONFIG_NOSYSTEM="1",
           GIT_AUTHOR_NAME="t", GIT_AUTHOR_EMAIL="t@t", GIT_COMMITTER_NAME="t", GIT_COMMITTER_EMAIL="t@t")
REG = "reference-findings.md"
failures = []


def entry(i, status):
    return [f"### Z{i} — finding {i}", "", "- **Module:** z", f"- **Status:** {status}", ""]


def register(n_declared, entries):
    lines = ["# register", "", "## Declared count", "", f"    open findings: {n_declared}", ""]
    for i, s in entries:
        lines += entry(i, s)
    return "\n".join(lines)


class Repo:
    def __init__(self, d, driver):
        self.d = pathlib.Path(d)
        self.git("init", "-q", "-b", "main")
        (self.d / ".gitattributes").write_text(f"{REG} merge=findings-count\n")
        if driver:
            self.git("config", "merge.findings-count.driver",
                     f"{sys.executable} -I {TOOL} --merge %O %A %B")

    def git(self, *a, ok=True):
        r = subprocess.run(["git", "-C", str(self.d), *a], env=ENV, capture_output=True, text=True)
        if ok and r.returncode:
            raise RuntimeError(f"git {a}: {r.stdout}{r.stderr}")
        return r

    def put(self, text, msg):
        (self.d / REG).write_text(text)
        self.git("add", "-A")
        self.git("commit", "-q", "-m", msg)

    def declared(self):
        for l in (self.d / REG).read_text().split("\n"):
            if l.startswith("    open findings: "):
                return int(l.split(": ")[1])

    def branches(self, base, a, b):
        """Commit base, then a on branch `a` and b on main; merge a into main. Returns git's rc."""
        self.put(base, "base")
        self.git("checkout", "-q", "-b", "a")
        self.put(a, "a")
        self.git("checkout", "-q", "main")
        self.put(b, "b")
        return self.git("merge", "-q", "-m", "merge", "a", ok=False).returncode


def expect(name, cond, detail=""):
    if not cond:
        failures.append(f"{name}: {detail}")


# Five entries, two open. Branch a appends Z6; main inserts Z0 between Z2 and Z3, far enough from
# a's hunk and from the count line that git merges them; both raise the count from 2 to 3.
base = [(1, "open, VERIFIED"), (2, "closed, VERIFIED"), (3, "open, PLAUSIBLE"), (4, "closed, REFUTED"),
        (5, "closed, VERIFIED")]
both_open = (register(2, base),
             register(3, base + [(6, "open, unverified")]),
             register(3, base[:2] + [(0, "open, PLAUSIBLE")] + base[2:]))


def case_silent_without_driver(d):
    r = Repo(d, driver=False)
    rc = r.branches(*both_open)
    expect("the same raise on both sides merges without a conflict", rc == 0, rc)
    expect("and is wrong: 3 declared with 4 open", r.declared() == 3, r.declared())
    c = subprocess.run([sys.executable, "-I", str(TOOL), str(r.d / REG)], capture_output=True, text=True)
    expect("the check says recount", c.returncode == 1 and "recount" in c.stdout, c.stdout)
    w = subprocess.run([sys.executable, "-I", str(TOOL), "--write", str(r.d / REG)],
                       capture_output=True, text=True)
    expect("--write recounts", r.declared() == 4 and "3 -> 4" in w.stdout, (r.declared(), w.stdout))


def case_driver_recounts(d):
    r = Repo(d, driver=True)
    rc = r.branches(*both_open)
    expect("with the driver the merge is clean", rc == 0, rc)
    expect("and the count is 4", r.declared() == 4, r.declared())


def case_count_only_conflict(d):
    # One side opens a finding (2 -> 3), the other closes one (2 -> 1): the count line conflicts.
    r = Repo(d, driver=True)
    closed = [(1, "closed 2026-12-25, VERIFIED")] + base[1:]
    rc = r.branches(register(2, base), register(3, base + [(6, "open, unverified")]),
                    register(1, closed))
    text = (r.d / REG).read_text()
    expect("a count-only conflict is resolved", rc == 0 and "<<<<<<<" not in text, (rc, text))
    expect("to the recount, 2", r.declared() == 2, r.declared())


def case_real_conflict_left(d):
    r = Repo(d, driver=True)
    a = register(3, base[:1] + [(2, "open, VERIFIED")] + base[2:])
    b = register(2, base[:1] + [(2, "closed, REFUTED")] + base[2:])
    rc = r.branches(register(2, base), a, b)
    text = (r.d / REG).read_text()
    expect("a real conflict is left marked", rc != 0 and "<<<<<<<" in text, (rc, text))


for case in (case_silent_without_driver, case_driver_recounts, case_count_only_conflict,
             case_real_conflict_left):
    with tempfile.TemporaryDirectory() as d:
        try:
            case(d)
        except Exception as e:  # a git or tool failure is a test failure, with its message
            failures.append(f"{case.__name__}: {e!r}")

real = subprocess.run([sys.executable, "-I", str(TOOL)], capture_output=True, text=True)
expect("the committed register's count agrees with this tool's count", real.returncode == 0, real.stdout)
if failures:
    print("\n".join(failures))
    sys.exit(1)
print("findings_count: all cases pass")
