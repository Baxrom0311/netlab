#!/usr/bin/env python3
"""Every constant our reconstructed kernel headers define, against the value the reference's own
kernel headers give the same name (findings K54, K55, K57).

PROVENANCE: ours. Reads sim/modules/refport/include/*.h for the names and compiles two one-line
programs per name -- one against our include directory, one against the reference's
kernel_include -- so the VALUE is the compiler's, not a reading of the text. An enumerator, a
macro that expands to another macro and a parenthesised expression all come out as the number
the model source would actually be compiled with.

Why it exists: sim/modules/refport/include/opnet.h was reconstructed from how the reference's
models USE the kernel, and a symbolic constant's value cannot be read off a use. K54 (the
end-of-simulation marker) and K55 (both completion-code families) were each found by running
into one. This lists all of them at once.

A difference is not automatically a defect. A model that only ever writes the symbol and hands
it back to our shim behaves the same whatever the number is. It IS a defect where the reference
relies on the value: tests it as a truth value (K55), compares two of them for order, does
arithmetic on it, uses it as an array index, prints it, or where the shim casts it to an
enumeration of ours. Which of those holds for a given name is a reading this tool does not do.

Usage:
    python3 -I sim/tools/opnet/census/constants_vs_kernel.py ~/opnet_std/kernel_include [--all]

Prints one line per differing name and a summary; `--all` prints the agreeing ones too.
Exit status is 0 whatever it finds: it is an inventory, not a gate.
"""
import concurrent.futures
import glob
import os
import re
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
OURS = os.path.normpath(os.path.join(HERE, "..", "..", "..", "modules", "refport", "include"))
sys.path.insert(0, os.path.normpath(os.path.join(HERE, "..")))
REF_INCLUDE = os.path.normpath(os.path.join(OURS, "..", "ref", "include"))
import port_gap  # noqa: E402  (HOST_DEFINES: the configuration the product is compiled in)

PROGRAM = r'''
#include <stdio.h>
#include "opnet.h"
%s
#if defined (OPNETC_COMPILATION_UNIT_RELEASE)
/* The reference's opnet.h makes every unit refer to a release marker its kernel library defines. */
void OPNETC_COMPILATION_UNIT_RELEASE (void) {}
#endif
#define SHOW(x) _Generic((x), \
    float: show_d, double: show_d, long double: show_d, \
    char*: show_s, const char*: show_s, default: show_i)(x)
static void show_d (double v) { printf ("double %%.17g\n", v); }
static void show_s (const char* v) { printf ("string %%s\n", v); }
static void show_i (long long v) { printf ("int %%lld\n", v); }
int main (void) { SHOW (%s); return 0; }
'''


def names():
    out = {}
    for path in sorted(glob.glob(os.path.join(OURS, "*.h"))):
        text = open(path, errors="replace").read()
        for m in re.finditer(r"(?m)^[ \t]*#[ \t]*define[ \t]+([A-Za-z_][A-Za-z0-9_]*)[ \t]+\S", text):
            n = m.group(1)
            if re.match(r"(OPC|PRGC|PrgC|VOSC|OMSC|SIMC|OpC|SimC)_", n):
                out.setdefault(n, os.path.basename(path))
        for e in re.finditer(r"enum[^{;]*\{([^}]*)\}", text):
            body = re.sub(r"/\*.*?\*/", "", e.group(1), flags=re.S)
            for item in body.split(","):
                mm = re.match(r"\s*([A-Za-z_][A-Za-z0-9_]*)", item)
                if mm:
                    out.setdefault(mm.group(1), os.path.basename(path))
    return out


def value(args):
    name, header, include, tmp, tag = args
    extra = "" if header == "opnet.h" else '#include "%s"' % header
    src = os.path.join(tmp, "%s_%s.c" % (tag, name))
    exe = src[:-2]
    open(src, "w").write(PROGRAM % (extra, name))
    cmd = ["gcc", "-std=gnu11", "-w", *port_gap.HOST_DEFINES]
    for d in include:
        cmd += ["-I", d]
    cmd += [src, "-o", exe]
    if subprocess.run(cmd, capture_output=True).returncode != 0:
        if extra:  # the reference may declare it in opnet.h's own closure under another file name
            open(src, "w").write(PROGRAM % ("", name))
            if subprocess.run(cmd, capture_output=True).returncode != 0:
                return name, None
        else:
            return name, None
    r = subprocess.run([exe], capture_output=True, text=True)
    return name, r.stdout.strip() if r.returncode == 0 else None


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 2
    kernel = os.path.abspath(os.path.expanduser(argv[1]))
    show_all = "--all" in argv
    found = names()
    with tempfile.TemporaryDirectory() as tmp, concurrent.futures.ThreadPoolExecutor(8) as pool:
        ours = dict(pool.map(value, [(n, h, (OURS, REF_INCLUDE), tmp, "o") for n, h in found.items()]))
        ref = dict(pool.map(value, [(n, h, (kernel,), tmp, "r") for n, h in found.items()]))
    same = differ = absent = opaque = 0
    for n in sorted(found):
        o, r = ours[n], ref[n]
        if o is None:
            opaque += 1
            continue
        if r is None:
            absent += 1
            if show_all:
                print("ABSENT %-44s ours %-26s (%s)" % (n, o, found[n]))
            continue
        if o == r:
            same += 1
            if show_all:
                print("SAME   %-44s %s" % (n, o))
        else:
            differ += 1
            print("DIFFER %-44s ours %-26s reference %-26s (%s)" % (n, o, r, found[n]))
    print("constants our headers define: %d" % len(found))
    print("  same value as the reference's kernel headers:      %d" % same)
    print("  DIFFERENT value:                                   %d" % differ)
    print("  no such name in the reference's kernel headers:    %d" % absent)
    print("  not a scalar (a handle initialiser, a type name):  %d" % opaque)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
