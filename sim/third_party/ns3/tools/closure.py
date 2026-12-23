#!/usr/bin/env python3
"""Link closure of an ns-3 driver over the ns-3.46 build's object files.

Fixpoint of two rules: (1) the archive members the linker pulls to resolve symbols (from the
link map); (2) the object defining any TypeId whose name appears as a "ns3::X" string literal
in a source already in the closure (or in the driver's own sources) -- ns-3 creates many objects
by name only (ObjectFactory, attribute defaults), which the linker cannot see.
(3) the object defining any TypeId the program looks up by name at run time and does not find
(tools/wrap.cc wraps TypeId::LookupByName); the runs are given by NS3_CLOSURE_RUNS, a ';'
separated list of argument strings.
usage: closure.py <modules,comma> <out-prefix> <driver.cc> [extra -I dirs...]
"""
import re, subprocess, sys, os, pathlib
# The tree and build to measure. The defaults are the first import's (plain ns-3.46); the 5G-LENA
# import set NS3_CLOSURE_SRC to ns-3.46 with nr v4.1.1 in contrib/nr, NS3_CLOSURE_BLD to its
# build, and NS3_CLOSURE_CONTRIB=nr (sim/third_party/ns3/PROVENANCE.md, "5G-LENA").
SRC = pathlib.Path(os.environ.get("NS3_CLOSURE_SRC", "/home/user/.cache/import-survey/ns-3.46-src"))
BLD = pathlib.Path(os.environ.get("NS3_CLOSURE_BLD", "/home/user/netlab-oracles/ns3/ns-3.46-build"))
CONTRIB = set(filter(None, os.environ.get("NS3_CLOSURE_CONTRIB", "").split(",")))
def mdir(m): return ("contrib/" if m in CONTRIB else "src/") + m
mods = sys.argv[1].split(","); out = sys.argv[2]; driver = sys.argv[3]; incs = sys.argv[4:]
objs = {}  # "mod/rel.cc" -> object path
for m in mods:
    for o in (BLD / mdir(m)).rglob("*.o"):
        rel = str(o).split("/CMakeFiles/")[1].split("/", 1)[1][:-2]  # model/x.cc
        objs[f"{m}/{rel}"] = o
# TypeId name -> source
tid = {}
pat = re.compile(r'(?<![A-Za-z_])TypeId\s*\(\s*"(ns3::[A-Za-z0-9_:<>, ]+)"|NS_OBJECT_TEMPLATE_CLASS(?:_TWO)?_DEFINE\s*\(\s*([A-Za-z0-9_]+)\s*,\s*([A-Za-z0-9_:, ]+)\)')
for k in objs:
    txt = (SRC / mdir(k.split("/")[0]) / k.split("/", 1)[1]).read_text(errors="ignore")
    for a, b, c in pat.findall(txt):
        if a: tid.setdefault(a, k)
        else: tid.setdefault(f"ns3::{b}<{c.strip()}>", k); tid.setdefault(f"ns3::{b}", k)
strlit = re.compile(r'"(ns3::[A-Za-z0-9_:]+(?:<[A-Za-z0-9_:, ]+>)?)')
def names_in(path):
    return set(strlit.findall(pathlib.Path(path).read_text(errors="ignore")))
forced = set()
seen_src = set()
srcs = [driver] + [str(p) for d in incs for p in pathlib.Path(d).glob("*.h*")]
names = set().union(*[names_in(s) for s in srcs])
for it in range(20):
    for n in sorted(names):
        base = n.split("<")[0]
        k = tid.get(n) or tid.get(base)
        if k: forced.add(k)
    libs = []
    for m in mods:
        a = f"{out}-{m}.a"
        if not os.path.exists(a):
            subprocess.check_call(["ar", "rcs", a] + [str(objs[k]) for k in objs if k.startswith(m + "/")])
    cmd = ["g++", "-std=c++23", "-O2", f"-I{SRC}/build/include"] + [f"-I{d}" for d in incs] + [driver, str(pathlib.Path(__file__).parent / "wrap.cc"), "-Wl,--wrap=_ZN3ns36TypeId12LookupByNameENSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEEE", "-o", f"{out}.bin",
           f"-Wl,-Map={out}.map"] + [str(objs[k]) for k in sorted(forced)] + ["-Wl,--start-group"] + [f"{out}-{m}.a" for m in mods] + ["-Wl,--end-group", "-lstdc++exp"]
    subprocess.check_call(cmd)
    mm = open(f"{out}.map").read()
    closure = set(forced)
    for a, o in re.findall(r"-([a-z0-9-]+)\.a\(([A-Za-z0-9_.-]+)\.o\)", mm):
        for k in objs:
            if k.startswith(a + "/") and os.path.basename(k) == o: closure.add(k)
    missing = set()
    for args in os.environ.get("NS3_CLOSURE_RUNS", "").split(";"):
        r = subprocess.run([f"./{out}.bin"] + args.split(), capture_output=True, text=True)
        for l in r.stderr.splitlines():
            if l.startswith("MISSING-TYPEID "):
                missing.add(l.split(" ", 1)[1])
    added = False
    for n in missing:
        k = tid.get(n) or tid.get(n.split("<")[0])
        if not k: sys.exit(f"no source registers {n}")
        if k not in forced: forced.add(k); added = True
        print("runtime by-name:", n, "->", k)
    new = closure - seen_src
    if not new and not added: break
    for k in new:
        names |= names_in(SRC / mdir(k.split("/")[0]) / k.split("/", 1)[1])
        seen_src.add(k)
with open(f"{out}.closure", "w") as f:
    for k in sorted(closure): f.write(k + "\n")
print(f"iterations {it+1} objects {len(closure)}", {m: sum(k.startswith(m + '/') for k in closure) for m in mods})
