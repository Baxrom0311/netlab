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
        [--table FILE] [--emit-asserts FILE] [--emit-kp-asserts FILE] [--strict]

Prints one line per differing name and a summary; `--all` prints the agreeing ones too.
Exit status is 0 whatever it finds: it is an inventory, not a gate -- unless `--strict` is given,
which exits 1 when a name our C headers define has another value than the kernel's.

`--table FILE` writes one tab-separated row per name our C headers OR the process module's KP
layer define and the kernel also defines: the name, where the kernel defines it (header:line),
the kernel's value, the C headers' value, the KP layer's value (netlab::process::kp, the same
name in C++), who names it on our side, and a class:

    same                   every value we have for the name is the kernel's
    wrong-and-reachable    a value differs, and a reference source we compile or the shim itself
                           names it, so the wrong number is in an object file that runs
    wrong-and-unreachable  a value differs and nothing compiled names it but the header
    intentionally-ours     the KP layer's own value differs ON PURPOSE; INTENTIONAL below gives
                           the reason and the place the two are translated

"Who names it" is five counts of whole-word occurrences: `ref` the reference sources and headers
under sim/modules/refport/ref (verbatim, compiled), `shim` sim/modules/refport/src, `kp` the
process module outside the defining line, `native` every other module's sources, `tests` every
tests/ directory.

`--emit-asserts FILE` writes the block sim/modules/refport/tests/kernel_constants.inc is: one
static assertion per comparable name with the kernel's value as a literal, so a header edit that
moves a constant off the kernel's value fails to compile on a machine with no reference at all.
`--emit-kp-asserts FILE` writes sim/modules/process/tests/kernel_constants_kp.inc, the same for
the KP layer's constants that are not in the INTENTIONAL list.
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


# The KP layer's values that are not the kernel's ON PURPOSE. Each is a C++ enumeration or a
# sentinel of this product's own; the reason is why it stays, the place is where the reference's
# number is turned into it and back. A name here whose value comes to EQUAL the kernel's is
# reported, so the list cannot outlive its reasons.
INTENTIONAL = {}


def intentional(pattern, reason):
    INTENTIONAL[pattern] = reason


intentional(r"OPC_QSTAT_", "QStat is a dense enum class indexing the subqueue's statistic array; "
            "opnet_c_shim.cpp qstat_of() maps the kernel's numbers to it")
intentional(r"OPC_PROINV_", "InvokeMode is an enum class with no C caller: op_pro_invmode is not "
            "wired through the C boundary")
intentional(r"OPC_SAR_BUF_TYPE_", "SarBufType is an enum class; opnet_c_shim.cpp op_sar_buf_create "
            "maps the kernel's numbers to it (K52)")
intentional(r"OPC_OBJID_INVALID$", "ObjId is uint32_t and Objid is int: the same 32 bits, asserted "
            "in opnet_c_shim.cpp (K46)")
intentional(r"OPC_O?BJM?TYPE_", "ObjType is a dense uint8_t enum class with a member the kernel has "
            "no name for; opnet_c_shim.cpp objtype_of()/objtype_c() are the only crossing (K57)")
intentional(r"OPC_SIM_ERROR_", "SimErrorKind is an enum class; opnet_c_shim.cpp error_kind() maps the "
            "kernel's four numbers to it")
intentional(r"OPC_INTRPT_", "IntrptType is an enum class; opnet_c_shim.cpp intrpt_type_of() and "
            "its inverse translate all fourteen (K57, first round)")
intentional(r"OPC_COMPCODE_", "KpStatus is a std::expected; the C boundary's ok_fail() produces "
            "the kernel's two numbers (K55)")
intentional(r"OPC_(TRUE|FALSE)$", "bool in C++; the C boundary converts")


def kernel_locations(kernel, wanted):
    """name -> 'header:line' of the first #define or enumerator of that name."""
    out = {}
    pat = re.compile(r"\b(" + "|".join(sorted(map(re.escape, wanted), key=len, reverse=True)) + r")\b")
    for path in sorted(glob.glob(os.path.join(kernel, "*.h"))):
        in_enum = False
        for i, line in enumerate(open(path, errors="replace"), 1):
            if re.search(r"\benum\b", line):
                in_enum = True
            m = re.match(r"\s*#\s*define\s+([A-Za-z_][A-Za-z0-9_]*)\b", line)
            if m and m.group(1) in wanted:
                out.setdefault(m.group(1), "%s:%d" % (os.path.basename(path), i))
            elif in_enum and not line.lstrip().startswith("#"):
                code = re.sub(r"/\*.*?\*/", "", line)
                for mm in re.finditer(r"(?:^|[,{])\s*([A-Za-z_][A-Za-z0-9_]*)\s*(?==|,|$|\})", code):
                    if mm.group(1) in wanted:
                        out.setdefault(mm.group(1), "%s:%d" % (os.path.basename(path), i))
            if "}" in line:
                in_enum = False
    return out


KP_INCLUDE = os.path.normpath(os.path.join(OURS, "..", "..", "process", "include"))
MODULES = os.path.normpath(os.path.join(OURS, "..", ".."))

KP_PROGRAM = r"""
#include <cstdio>
#include <type_traits>
#include <utility>
#include "netlab/process/kp.hpp"
#include "netlab/process/sar.hpp"
template <class T> void show (const char* n, T v) {
    if constexpr (std::is_enum_v<T>) std::printf ("%%s\tint %%lld\n", n, static_cast<long long> (std::to_underlying (v)));
    else if constexpr (std::is_floating_point_v<T>) std::printf ("%%s\tdouble %%.17g\n", n, static_cast<double> (v));
    else if constexpr (std::is_integral_v<T>) std::printf ("%%s\tint %%lld\n", n, static_cast<long long> (v));
}
int main () {
    using namespace netlab::process;
    using namespace netlab::process::kp;
%s
    return 0;
}
"""


def kp_values(tmp):
    """The KP layer's constants that carry a kernel name: name -> 'int N' / 'double X'."""
    found = set()
    for path in sorted(glob.glob(os.path.join(KP_INCLUDE, "netlab", "process", "*.hpp"))):
        for m in re.finditer(r"(?m)^\s*inline\s+constexpr\s+[A-Za-z_:0-9<> ]+?\s+((?:OPC|PRGC|OPC[A-Z])_?[A-Za-z0-9_]*)\s*=",
                             open(path, errors="replace").read()):
            found.add(m.group(1))
    src = os.path.join(tmp, "kp_values.cpp")
    open(src, "w").write(KP_PROGRAM % "\n".join('    show ("%s", %s);' % (n, n) for n in sorted(found)))
    cmd = ["g++", "-std=c++23", "-w"]
    for d in sorted(glob.glob(os.path.join(MODULES, "*", "include"))):
        cmd += ["-I", d]
    exe = src[:-4]
    r = subprocess.run(cmd + [src, "-o", exe], capture_output=True, text=True)
    if r.returncode != 0:
        sys.stderr.write("the KP layer's headers did not compile standalone:\n" + r.stderr[:2000])
        return {}
    out = {}
    for line in subprocess.run([exe], capture_output=True, text=True).stdout.splitlines():
        n, v = line.split("\t")
        out[n] = v
    return out


def users(wanted):
    """name -> [ref, shim, kp, native, tests] whole-word counts on our side."""
    counts = {n: [0, 0, 0, 0, 0] for n in wanted}
    pat = re.compile(r"\b(?:OPC|PRGC|PrgC|VOSC|OMSC|SIMC|OpC|SimC)_[A-Za-z0-9_]+\b")
    define = re.compile(r"^\s*(?:#\s*define\s+|inline\s+constexpr\s+[A-Za-z_:0-9<> ]+?\s+)([A-Za-z_][A-Za-z0-9_]*)")
    for root, dirs, files in os.walk(MODULES):
        dirs.sort()
        rel = os.path.relpath(root, MODULES).split(os.sep)
        if rel[0] == "refport" and len(rel) > 1 and rel[1] == "include":
            continue  # the defining headers themselves
        if "tests" in rel:
            col = 4
        elif rel[0] == "refport":
            col = 0 if len(rel) > 1 and rel[1] == "ref" else 1
        elif rel[0] == "process":
            col = 2
        else:
            col = 3
        for f in sorted(files):
            if not f.endswith((".c", ".h", ".cpp", ".hpp", ".inc")) or f == "kernel_constants.inc":
                continue
            for line in open(os.path.join(root, f), errors="replace"):
                d = define.match(line) if col == 2 else None
                for m in pat.finditer(line):
                    n = m.group(0)
                    if n in counts and not (d and d.group(1) == n):
                        counts[n][col] += 1
    return counts


def literal(v):
    kind, text = v.split(" ", 1)
    if kind == "double":
        return text
    n = int(text)
    if n == -2**63:
        return "(-9223372036854775807LL - 1)"
    if n == -2**31:
        return "(-2147483647 - 1)"
    return "%dLL" % n if abs(n) > 2**31 - 1 else "%d" % n


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 2
    kernel = os.path.abspath(os.path.expanduser(argv[1]))
    show_all = "--all" in argv
    table = argv[argv.index("--table") + 1] if "--table" in argv else None
    asserts = argv[argv.index("--emit-asserts") + 1] if "--emit-asserts" in argv else None
    kp_asserts = argv[argv.index("--emit-kp-asserts") + 1] if "--emit-kp-asserts" in argv else None
    found = names()
    with tempfile.TemporaryDirectory() as tmp, concurrent.futures.ThreadPoolExecutor(8) as pool:
        ours = dict(pool.map(value, [(n, h, (OURS, REF_INCLUDE), tmp, "o") for n, h in found.items()]))
        ref = dict(pool.map(value, [(n, h, (kernel,), tmp, "r") for n, h in found.items()]))
        kp = kp_values(tmp) if (table or asserts or kp_asserts) else {}
        kp_only = {n: "opnet.h" for n in kp if n not in found}
        ref.update(dict(pool.map(value, [(n, h, (kernel,), tmp, "r") for n, h in kp_only.items()])))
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

    if table or asserts or kp_asserts:
        comparable = sorted(n for n in set(found) | set(kp) if ref.get(n) is not None
                            and (ours.get(n) is not None or n in kp))
        where = kernel_locations(kernel, set(comparable))
        used = users(set(comparable))
        tally = {}
        rows = []
        stale = []
        for n in comparable:
            r, o, k = ref[n], ours.get(n), kp.get(n)
            c_wrong = o is not None and o != r
            reason = next((why for pat, why in INTENTIONAL.items() if re.match(pat, n)), None)
            kp_wrong = k is not None and k != r
            if reason and k is not None and not kp_wrong:
                stale.append(n)
            u = used[n]
            if c_wrong or (kp_wrong and not reason):
                # The KP layer's own value is reached by every native model that names it.
                reached = (c_wrong and (u[0] or u[1])) or (kp_wrong and not reason and (u[1] or u[2] or u[3]))
                cls = "wrong-and-reachable" if reached else "wrong-and-unreachable"
            elif kp_wrong:
                cls = "intentionally-ours"
            else:
                cls = "same"
            tally[cls] = tally.get(cls, 0) + 1
            rows.append((n, where.get(n, "?"), r, o or "-", k or "-",
                         "ref %d shim %d kp %d native %d tests %d" % tuple(u), cls,
                         reason if cls == "intentionally-ours" else ""))
        print("names with a kernel value, in our C headers or the KP layer: %d" % len(comparable))
        for cls in ("same", "wrong-and-reachable", "wrong-and-unreachable", "intentionally-ours"):
            print("  %-22s %d" % (cls, tally.get(cls, 0)))
        if stale:
            print("  (in an intentionally-ours family and equal to the kernel's by coincidence: " + " ".join(stale) + ")")
        if table:
            with open(table, "w") as f:
                f.write("name\tkernel header:line\tkernel value\tC headers\tKP layer\tnamed by\tclass\treason\n")
                for row in rows:
                    f.write("\t".join(row) + "\n")
        banner = ("/* GENERATED by sim/tools/opnet/census/constants_vs_kernel.py %s from the\n"
                  " * reference's kernel_include. Do not edit: regenerate. Each line is the kernel's value\n"
                  " * for a name %s (finding K57).\n"
                  " * %s is defined by the including file. */\n")
        if asserts:
            with open(asserts, "w") as f:
                f.write(banner % ("--emit-asserts", "this product's C headers define", "KERNEL_CONSTANT"))
                for n in comparable:
                    if ours.get(n) is not None and not ref[n].startswith("string "):
                        f.write("KERNEL_CONSTANT (%s, %s)\n" % (n, literal(ref[n])))
        if kp_asserts:
            with open(kp_asserts, "w") as f:
                f.write(banner % ("--emit-kp-asserts", "the KP layer (netlab::process::kp) defines", "KERNEL_KP_CONSTANT"))
                f.write("/* The names whose KP value differs on purpose are in the tool's INTENTIONAL list and\n"
                        " * are not asserted here; each of those is an enum class translated at the C boundary. */\n")
                for n in comparable:
                    if n in kp and not ref[n].startswith("string ") and not any(re.match(p, n) for p in INTENTIONAL):
                        f.write("KERNEL_KP_CONSTANT (%s, %s)\n" % (n, literal(ref[n])))
    return 1 if ("--strict" in argv and differ) else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
