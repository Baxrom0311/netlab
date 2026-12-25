#!/usr/bin/env python3
"""The machine check behind sim/docs/ns3host.md, "Shared state".

Lists every writable static object (and every thread-local one) the vendored ns-3 objects
define, and requires each to match a rule in static-inventory.tsv that says what it is:

  world   moved into ns3::host::World; the upstream definition that remains is unused
  thread  per thread (thread_local)
  setup   shared, written only before any world runs: at static initialisation, by a
          thread-safe one-time initialisation of a function-local static, or by a write that
          calls host::AssertSetup
  const   written once at initialisation and never again (tables, constants)
  refused written only by a class that refuses to be made while a world is selected
          (ns3::host::HasWorld), so never by a hosted simulation
  tool    compiler, sanitizer or standard-library bookkeeping

A writable static that no rule matches fails the check: it is ns-3 state nobody has decided
about, and it may be shared by worlds running at once.

usage: static_inventory.py <rules.tsv> <object>...   (exit 1 on any unclassified symbol)"""
import re, subprocess, sys

WRITABLE = re.compile(r"^\.(data|bss|tdata|tbss)(?!\.rel\.ro)\b")


def symbols(obj):
    sec = {}
    for line in subprocess.run(["readelf", "-SW", obj], capture_output=True, text=True, check=True).stdout.splitlines():
        m = re.match(r"\s*\[\s*(\d+)\]\s+(\S+)", line)
        if m:
            sec[m.group(1)] = m.group(2)
    out = []
    for line in subprocess.run(["readelf", "-sW", "-C", obj], capture_output=True, text=True, check=True).stdout.splitlines():
        f = line.split(None, 7)
        if len(f) < 8 or not f[0].endswith(":"):
            continue
        typ, ndx, name = f[3], f[6], f[7]
        if typ not in ("OBJECT", "TLS") or not ndx.isdigit():
            continue
        s = sec.get(ndx, "")
        if typ == "TLS" or WRITABLE.match(s):
            out.append((typ, s, name))
    return out


# An optimising compiler may split one static into pieces and name each by suffixing the
# variable's mangled name (Clang 21 at -O3: `_ZZN3ns35HePhy9GetHeMcs0EvE3mcs.0`, one piece of the
# function-local static `mcs`). readelf leaves such a name mangled, so no rule written against the
# demangled one matched it (measured 2026-12-24, Clang 21 Release at a8947cdf: 113 of 2161
# writable statics).
# A piece is the variable it was cut from and is classified as that variable.
PIECE = re.compile(r"^(_Z\S+?)(?:\.\d+)+$")


def unpiece(name):
    m = PIECE.match(name)
    if not m:
        return name
    return subprocess.run(["c++filt", m.group(1)], capture_output=True, text=True,
                          check=True).stdout.strip()


def main():
    rules = []
    for line in open(sys.argv[1]):
        if not line.strip() or line.startswith("#"):
            continue
        cls, rx, *why = line.rstrip("\n").split("\t")
        rules.append((cls, re.compile(rx), why[0] if why else ""))
    counts, bad = {}, []
    for obj in sys.argv[2:]:
        # src/<module>/... is spelled <module>/...; contrib/nr/... keeps its contrib/ (5G-LENA).
        short = re.sub(r".*/netlab_ns3_objects\.dir/(\./)?(src/)?", "", obj)
        for typ, s, name in symbols(obj):
            # GCC and Clang spell the same symbol differently: Clang tags variables too.
            key = f"{short}: {unpiece(name).replace('[abi:cxx11]', '')}"
            for cls, rx, _ in rules:
                if rx.search(key):
                    if cls == "thread" and typ != "TLS":
                        bad.append(f"{key}  (rule says thread, but it is not thread-local)")
                    counts[cls] = counts.get(cls, 0) + 1
                    break
            else:
                bad.append(key)
    for cls in sorted(counts):
        print(f"{cls:7s} {counts[cls]}")
    for b in bad:
        print("UNCLASSIFIED", b)
    print(f"{sum(counts.values())} classified, {len(bad)} not")
    return 1 if bad else 0


sys.exit(main())
