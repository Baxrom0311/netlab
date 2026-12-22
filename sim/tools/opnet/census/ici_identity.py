#!/usr/bin/env python3
"""How many reference call sites depend on an installed ICI being the SENDER'S OBJECT (finding K58).

    python3 -I sim/tools/opnet/census/ici_identity.py [--sites] [--compiled DIR]

In the reference an installed ICI reaches the receiver as the object the sender created: the
receiver's op_intrpt_ici () is that pointer. Four things a model can do depend on it, and each is
counted here over the 555 sources:

  destroy   the receiver passes what op_intrpt_ici () / op_ev_ici () answered to op_ici_destroy
  write     the receiver sets an attribute of it (the sender, or a later receiver, reads it)
  readback  a function reads an attribute of an ICI the same function created and installed
            (the sender reading what a receiver wrote during a forced interrupt or a send)
  compare   the pointer is compared with something other than OPC_NIL

HOW IT READS, and what that is worth. Comments and strings are blanked. A name is "from the
interrupt" in a FUNCTION when that function assigns op_intrpt_ici () or op_ev_ici (...) to it
(or a state variable macro of that name is assigned so anywhere in the file, for the .pr.c
shape, where the assignment and the use are in different state executives). Names are followed
within a file and not through calls, so an ICI handed to a helper in another file and destroyed
there is NOT counted: the figures are lower bounds on the sites, and the per-file list is the
thing to read. `readback` is the weakest: it cannot tell a read after an install from a read
before one, so it is printed apart and not added to the total.

--sites prints every site. --compiled DIR marks the files that exist under DIR (our ref/src),
so the count of sites this product already compiles is separate from the library's.
"""
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from _sources import ROOT, sources  # noqa: E402

COMMENT = re.compile(r'/\*.*?\*/|"(?:\\.|[^"\\])*"', re.S)
FROM_INTRPT = re.compile(r'\b([A-Za-z_][A-Za-z_0-9]*(?:\s*->\s*[A-Za-z_][A-Za-z_0-9]*)*)\s*=\s*(?:\([^()]*\)\s*)?op_(?:intrpt_ici\s*\(\s*\)|ev_ici\s*\()')
CREATED = re.compile(r'\b([A-Za-z_][A-Za-z_0-9]*(?:\s*->\s*[A-Za-z_][A-Za-z_0-9]*)*)\s*=\s*(?:\([^()]*\)\s*)?op_ici_create\s*\(')
DESTROY = re.compile(r'\bop_ici_destroy\s*\(\s*([^()]*(?:\([^()]*\))?[^()]*)\)')
SET = re.compile(r'\bop_ici_attr_set(?:_[a-z0-9]+)?\s*\(\s*([^,()]*(?:\([^()]*\))?[^,()]*),')
GET = re.compile(r'\bop_ici_attr_get(?:_[a-z0-9]+)?\s*\(\s*([^,()]*(?:\([^()]*\))?[^,()]*),')
INSTALL = re.compile(r'\bop_ici_install\s*\(\s*([^()]*)\)')
DIRECT = re.compile(r'op_(?:intrpt_ici\s*\(\s*\)|ev_ici\s*\()')
COMPARE = re.compile(r'(?:[!=]=\s*op_intrpt_ici\s*\(\s*\)|op_intrpt_ici\s*\(\s*\)\s*[!=]=\s*(?!OPC_NIL\b)[A-Za-z_(])')


def blank(text):
    return COMMENT.sub(lambda m: re.sub(r'[^\n]', ' ', m.group(0)), text)


def norm(name):
    return re.sub(r'\s+', '', name)


def functions(text):
    """(start, end) spans of top-level brace blocks: one per function body."""
    spans, depth, start = [], 0, 0
    for i, ch in enumerate(text):
        if ch == '{':
            if depth == 0:
                start = i
            depth += 1
        elif ch == '}':
            depth -= 1
            if depth == 0:
                spans.append((start, i + 1))
            depth = max(depth, 0)
    return spans


def line_of(text, pos):
    return text.count('\n', 0, pos) + 1


def main(argv):
    show = "--sites" in argv
    compiled_dir = argv[argv.index("--compiled") + 1] if "--compiled" in argv else None
    compiled = set(os.listdir(compiled_dir)) if compiled_dir else set()
    kinds = ("destroy", "write", "compare", "readback")
    sites = {k: [] for k in kinds}
    for src in sources():
        with open(os.path.join(ROOT, src), errors="replace") as f:
            text = blank(f.read())
        is_pr = src.endswith(".pr.c")
        # In a process model the state executives are cases of one function, and a state variable
        # assigned in one is used in another: file scope is the function scope there anyway.
        file_from = {norm(m.group(1)) for m in FROM_INTRPT.finditer(text)} if is_pr else set()
        for a, b in functions(text):
            body = text[a:b]
            from_intrpt = {norm(m.group(1)) for m in FROM_INTRPT.finditer(body)} | file_from
            created = {norm(m.group(1)) for m in CREATED.finditer(body)}
            installed = {norm(m.group(1)) for m in INSTALL.finditer(body)}

            def is_from(arg):
                return bool(DIRECT.search(arg)) or norm(arg) in from_intrpt

            for m in DESTROY.finditer(body):
                if is_from(m.group(1)):
                    sites["destroy"].append((src, line_of(text, a + m.start()), norm(m.group(1))))
            for m in SET.finditer(body):
                if is_from(m.group(1)):
                    sites["write"].append((src, line_of(text, a + m.start()), norm(m.group(1))))
            for m in COMPARE.finditer(body):
                sites["compare"].append((src, line_of(text, a + m.start()), "op_intrpt_ici()"))
            for m in GET.finditer(body):
                n = norm(m.group(1))
                if n in created and n in installed and n not in from_intrpt:
                    sites["readback"].append((src, line_of(text, a + m.start()), n))
    print("reference sources read: %d" % len(sources()))
    for k in kinds:
        files = sorted({s[0] for s in sites[k]})
        ours = [s for s in sites[k] if os.path.basename(s[0]) in compiled]
        extra = ("   of them in files compiled here: %d sites in %d files"
                 % (len(ours), len({s[0] for s in ours}))) if compiled_dir else ""
        print("  %-9s %4d sites in %3d files%s" % (k, len(sites[k]), len(files), extra))
    dep = {s[0] for k in ("destroy", "write", "compare") for s in sites[k]}
    print("files with at least one destroy, write or compare site: %d" % len(dep))
    if show:
        for k in kinds:
            print("\n-- %s --" % k)
            for src, line, name in sites[k]:
                mark = " [compiled]" if os.path.basename(src) in compiled else ""
                print("  %s:%d  %s%s" % (src[2:], line, name, mark))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
