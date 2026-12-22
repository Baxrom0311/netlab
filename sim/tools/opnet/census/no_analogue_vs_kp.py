#!/usr/bin/env python3
"""Procedures the refport shim refuses by name, against what the KP layer implements (finding K52).

PROVENANCE: ours.

A procedure declared NETLAB_NO_ANALOGUE in sim/modules/refport/src/ aborts naming itself when the
reference's code calls it. That is right when this product has nothing behind the name and wrong
when sim/modules/process/src/kp.cpp has a procedure of the same name whose body does something:
the refusal then stands in front of an implementation. Findings K35, K49 and K52 each met one by
running into it. This lists all of them.

"Does something" is read from the text, not proved: a body that is a single statement returning
KpError::Unimplemented counts as not implemented, any other body as implemented. Whether a KP's
signature can carry what the reference's call passes is NOT checked -- several of these stand
refused for that reason and correctly -- so the list is of names to look at, not of defects.

Reads this tree only. Run:  python3 sim/tools/opnet/census/no_analogue_vs_kp.py
"""
import glob
import os
import re

HERE = os.path.dirname(os.path.abspath(__file__))
MODULES = os.path.normpath(os.path.join(HERE, "..", "..", "..", "modules"))


def refused():
    names = set()
    src = os.path.join(MODULES, "refport", "src")
    for f in sorted(glob.glob(os.path.join(src, "*.cpp")) + glob.glob(os.path.join(src, "*.c"))):
        text = open(f).read()
        for m in re.finditer(r"NETLAB_NO_ANALOGUE\(", text):
            # the name is the last identifier before the parameter list's opening parenthesis
            depth, i = 1, m.end()
            args = [""]
            while depth and i < len(text):
                c = text[i]
                if c in "(<":
                    depth += 1
                elif c in ")>":
                    depth -= 1
                if c == "," and depth == 1:
                    args.append("")
                elif depth:
                    args[-1] += c
                i += 1
            if len(args) >= 2 and re.fullmatch(r"\s*[A-Za-z_0-9]+\s*", args[1]):
                names.add(args[1].strip())
    return sorted(names)


def bodies(kp, name):
    out = []
    for m in re.finditer(r"^(?:[A-Za-z_][A-Za-z_:<>\*&0-9, ]*?)\b" + re.escape(name) + r"\s*\(", kp, re.M):
        i, depth = m.end(), 1
        while depth and i < len(kp):
            depth += kp[i] == "("
            depth -= kp[i] == ")"
            i += 1
        j = i
        while j < len(kp) and kp[j] in " \n":
            j += 1
        if j >= len(kp) or kp[j] != "{":
            continue
        k, depth = j + 1, 1
        while depth:
            depth += kp[k] == "{"
            depth -= kp[k] == "}"
            k += 1
        out.append((kp.count("\n", 0, m.start()) + 1, kp[j:k]))
    return out


def main():
    kp = open(os.path.join(MODULES, "process", "src", "kp.cpp")).read()
    names = refused()
    implemented, unimplemented, absent = [], [], []
    for n in names:
        b = bodies(kp, n)
        if not b:
            absent.append(n)
        elif all("Unimplemented" in text and text.count(";") <= 1 for _, text in b):
            unimplemented.append(n)
        else:
            implemented.append((n, b[0][0]))
    print("refused by name in the shim (NETLAB_NO_ANALOGUE): %d" % len(names))
    print("  kp.cpp has a procedure of that name whose body does something: %d" % len(implemented))
    print("  kp.cpp answers KpError::Unimplemented for it:                  %d" % len(unimplemented))
    print("  kp.cpp has no procedure of that name:                          %d" % len(absent))
    print()
    for n, line in implemented:
        print("  %-44s kp.cpp:%d" % (n, line))


if __name__ == "__main__":
    main()
