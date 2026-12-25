#!/usr/bin/env python3
"""The external files a pruned set of process models leaves for the network to declare.

PROVENANCE: ours (2026-12-24). Reads the installed `.pr.m` files and nothing else.

A pruned child takes its own `ext fileset` out of the link along with itself, and a support file
that a kept model calls into can then go unresolved: measured 2026-12-24, NLACpnni_support's five
calls into pnni_tdb_api. The seven pnni_* models are protected, so Ema_Model_Read cannot list
their files; the printable strings of a `.pr.m` that name an installed `.ex.c` can. On
ams_atm_rte that reading gives exactly the four names Ema_Model_Read printed.

    ext_sets.py <std root> --pruned m1,m2,... --kept m3,m4,... --copied e1,e2,...

prints two lines, the names already as the copies call them (an external file in --copied is
NLAC<name>):
    required <names>   every file a pruned model declares: what `NLACmk extcheck` demands is linked
    network  <names>   those no kept model declares: what NLAC1's own list must add
"""
import glob
import os
import re
import sys


def main():
    args = sys.argv[1:]
    if len(args) != 7 or args[1] != "--pruned" or args[3] != "--kept" or args[5] != "--copied":
        sys.exit(__doc__)
    root = args[0]
    pruned, kept, copied = (set(a.split(",")) - {""} for a in (args[2], args[4], args[6]))
    ex = {os.path.basename(p)[:-5] for p in glob.glob(os.path.join(root, "**", "*.ex.c"), recursive=True)}
    prm = {os.path.basename(p)[:-5]: p for p in glob.glob(os.path.join(root, "**", "*.pr.m"), recursive=True)}

    def files_of(model):
        if model not in prm:
            sys.exit(f"ext_sets: no {model}.pr.m under {root}")
        raw = open(prm[model], "rb").read()
        return {t.decode("latin1") for t in re.findall(rb"[\x20-\x7e]{3,}", raw)} & ex

    need = set().union(*(files_of(m) for m in pruned)) if pruned else set()
    have = set().union(*(files_of(m) for m in kept)) if kept else set()
    named = lambda s: " ".join(sorted(("NLAC" + n) if n in copied else n for n in s))
    print("required", named(need))
    print("network", named(need - have))


if __name__ == "__main__":
    main()
