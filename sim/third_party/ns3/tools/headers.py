#!/usr/bin/env python3
"""Header closure of a set of ns-3 sources: every header g++ -MM reaches, as upstream src/ paths.
usage: headers.py <closure-file> <extra source>... > headers.txt"""
import subprocess, sys, pathlib, re
SRC = pathlib.Path("/home/user/.cache/import-survey/ns-3.46-src")
INC = SRC / "build/include"
files = [str(SRC / "src" / l.strip()) for l in open(sys.argv[1]) if l.strip()] + sys.argv[2:]
out = set()
for f in files:
    r = subprocess.run(["g++", "-std=c++23", "-MM", f"-I{INC}", "-I/home/user/wt-ns3/sim/modules/ns3host/tests/scenarios",
                        "-I/home/user/netlab-oracles/ns3/host-common", f], capture_output=True, text=True, check=True)
    for d in r.stdout.replace("\\\n", " ").split()[1:]:
        p = pathlib.Path(d).resolve()
        if str(p).startswith(str(INC)):
            stub = p.read_text()
            m = re.search(r'#include "([^"]+)"', stub)
            if m and m.group(1).startswith(str(SRC / "src")):
                p = pathlib.Path(m.group(1))
            else:
                out.add("GENERATED " + p.name); continue
        if str(p).startswith(str(SRC / "src")):
            out.add(str(p.relative_to(SRC / "src")))
for o in sorted(out): print(o)
