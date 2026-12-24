#!/usr/bin/env python3
"""Header closure of a set of ns-3 sources: every header g++ -MM reaches, as upstream paths
(src/<module>/... and, for contrib modules, contrib/<module>/...).
The tree is NS3_CLOSURE_SRC (default: the first import's plain ns-3.46); NS3_CLOSURE_CONTRIB
names its contrib modules (the 5G-LENA import: nr). Extra -I directories: NS3_CLOSURE_INC,
':' separated (default: the hosted scenarios and the native drivers' common headers).
usage: headers.py <closure-file> <extra source>... > headers.txt"""
import os, subprocess, sys, pathlib, re
SRC = pathlib.Path(os.environ.get("NS3_CLOSURE_SRC", "/home/user/.cache/import-survey/ns-3.46-src"))
CONTRIB = set(filter(None, os.environ.get("NS3_CLOSURE_CONTRIB", "").split(",")))
INCS = os.environ.get("NS3_CLOSURE_INC", "/home/user/wt-ns3/sim/modules/ns3host/tests/scenarios:"
                      "/home/user/netlab-oracles/ns3/host-common").split(":")
INC = SRC / "build/include"
def mdir(m): return ("contrib/" if m in CONTRIB else "src/") + m
files = [str(SRC / mdir(l.strip().split("/")[0]) / l.strip().split("/", 1)[1]) for l in open(sys.argv[1]) if l.strip()] + sys.argv[2:]
roots = [SRC / "src"] + [SRC / "contrib" / c for c in CONTRIB]
out = set()
for f in files:
    r = subprocess.run(["g++", "-std=c++23", "-MM", f"-I{INC}"] + [f"-I{d}" for d in INCS if d] + [f],
                       capture_output=True, text=True, check=True)
    for d in r.stdout.replace("\\\n", " ").split()[1:]:
        p = pathlib.Path(d).resolve()
        if str(p).startswith(str(INC)):
            stub = p.read_text()
            m = re.search(r'#include "([^"]+)"', stub)
            if m and any(m.group(1).startswith(str(r)) for r in roots):
                p = pathlib.Path(m.group(1))
            else:
                out.add("GENERATED " + p.name); continue
        for r in roots:
            if str(p).startswith(str(r) + "/"):
                rel = p.relative_to(SRC)
                # The first import's list has no "src/" prefix: keep that form for src/.
                out.add(str(rel.relative_to("src")) if rel.parts[0] == "src" else str(rel))
for o in sorted(out): print(o)
