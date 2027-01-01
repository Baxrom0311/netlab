#!/usr/bin/env python3
"""What porting one reference source would need that this product does not have yet.

Compiles the file, as it stands in the reference, against the headers netlab_refport compiles
reference code with, and lists (1) every header it took from the reference tree rather than ours,
(2) every symbol it leaves undefined that libnetlab_refport.a does not define, and (3) every one
of its undefined symbols that the shim declares with NETLAB_NO_ANALOGUE, which links and then
aborts when called. An empty answer to all three says the file would compile and link as it is;
it does not say it would run -- a model also needs its state table (src/refport_models.cpp).

Run:  python3 sim/tools/opnet/census/port_needs.py tr/tr_llc_interface_v2.pr.c <build>/modules/refport/libnetlab_refport.a
"""
import os, re, subprocess, sys, tempfile

if len(sys.argv) != 3:
    sys.exit(__doc__)
root = os.path.expanduser(os.environ.get("NETLAB_OPNET_STD", "~/opnet_std/std"))
here = os.path.dirname(os.path.abspath(__file__))
refport = os.path.normpath(os.path.join(here, "..", "..", "..", "modules", "refport"))
src, archive = os.path.join(root, sys.argv[1]), sys.argv[2]
flags = ["-std=gnu17", "-w", "-DHOST_PC_INTEL_LINUX", "-DOPD_PARALLEL", "-DOPD_DES", "-DVOSD_NO_FIN=",
         "-I" + os.path.join(refport, "include"), "-I" + os.path.join(refport, "ref", "include"),
         "-I" + os.path.join(root, "include")]
cc = os.environ.get("CC", "cc")
deps = subprocess.check_output([cc] + flags + ["-MM", src], text=True).replace("\\\n", " ").split()[1:]
foreign = sorted(os.path.relpath(d, root) for d in deps if d.startswith(root) and d != src)
with tempfile.TemporaryDirectory() as tmp:
    o = os.path.join(tmp, "x.o")
    subprocess.check_call([cc] + flags + ["-c", src, "-o", o])
    undefined = [l.split()[-1] for l in subprocess.check_output(["nm", "-u", o], text=True).splitlines()]
defined = set()
for l in subprocess.check_output(["nm", "--defined-only", archive], text=True, stderr=subprocess.DEVNULL).splitlines():
    p = l.split()
    if len(p) == 3 and p[1] in "TDBRWV":
        defined.add(p[2])
libc = re.compile(r"^(_|str|mem|sprintf$|printf$|fprintf$|sscanf$|atoi$|atof$|fopen$|fclose$|fgets$|qsort$|abs$|floor$|ceil$|pow$|sqrt$|log)")
missing = sorted(u for u in undefined if u not in defined and not libc.match(u))
noana = set()
for f in os.listdir(os.path.join(refport, "src")):
    if f.endswith(".cpp"):
        noana |= set(re.findall(r"NETLAB_NO_ANALOGUE\([^,]*,\s*([A-Za-z_0-9]+)", open(os.path.join(refport, "src", f)).read()))
lines = sum(1 for _ in open(src, errors="replace"))
print("%s: %d lines, %d undefined symbols" % (sys.argv[1], lines, len(undefined)))
print("headers taken from the reference tree, not ours (%d): %s" % (len(foreign), " ".join(foreign) or "-"))
print("undefined and not defined by the archive (%d): %s" % (len(missing), " ".join(missing) or "-"))
aborts = sorted(u for u in undefined if u in noana)
print("undefined and declared NO_ANALOGUE, would abort when called (%d): %s" % (len(aborts), " ".join(aborts) or "-"))
