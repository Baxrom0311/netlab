#!/usr/bin/env python3
"""Every generated entry point our C++ names must be declared with the type `vos.h` gives it.

Calling a function through a pointer of a different function type is undefined behaviour even
when the two have the same width, and equal widths are exactly why it works until it does not.
GCC has no check for it; clang's -fsanitize=function reports it only at run time, and only if a
test happens to call the pointer.  That asymmetry let one mistake -- `VosT_Obtype` written as
`void*` -- live in four places at once (finding K46, issue #261), through every green GCC round
this project has had.  `vos.h` is the layout authority (e4d5059c); this makes that checkable.

The authority is read, not restated.  `VosT_Obtype` and `VosT_Address` come out of
`ref/include/vos.h` itself, and each entry point's signature comes out of the generated `.pr.c`
that defines it.  Our C++ is then required to agree with both.  Nothing here is a copy of a type
this file decided was right.

Run: python3 -I entry_point_types.py <refport-module-dir>
"""

import os
import re
import sys

ENTRY_POINTS = ("init", "alloc", "svar", "terminate", "diag")

# `.pr.c` writes `_op_<model>_<entry>`; `RefModel` holds a pointer per entry point. The names
# agree except for `diag`, whose member is spelled `diagnostic`, so the mapping is written out
# rather than assumed -- a member this file failed to find would be a pointer it never checked.
MEMBER_OF = {"init": "init", "alloc": "alloc", "svar": "svar",
             "terminate": "terminate", "diag": "diagnostic"}


class Problem(Exception):
    pass


def read(path):
    # A file that will not open is "the check could not run" (exit 3), never "a declaration
    # disagrees" (exit 1). Letting the OSError out gave exit 1 and a traceback, which reads to an
    # operator as a real finding -- the same confusion between "nothing wrong" and "did not run"
    # that AGENTS.md section 7a's third rule exists for.
    try:
        with open(path, "r", errors="replace") as fh:
            return fh.read()
    except OSError as exc:
        raise Problem("could not read %s: %s" % (path, exc))


def listdir(path):
    try:
        return os.listdir(path)
    except OSError as exc:
        raise Problem("could not list %s: %s" % (path, exc))


def strip_comments(text):
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.S)
    return re.sub(r"//[^\n]*", " ", text)


def vos_typedefs(vos_h):
    """The two typedefs this whole check turns on, read from the reference's own header."""
    text = strip_comments(read(vos_h))
    out = {}
    m = re.search(r"typedef\s+void\s*\*\s+VosT_Address\s*;", text)
    if m:
        out["VosT_Address"] = "void*"
    m = re.search(r"typedef\s+(\w+)\s*\*\s+VosT_Obtype\s*;", text)
    if m:
        out["VosT_Obtype"] = m.group(1) + "*"
    missing = [n for n in ("VosT_Address", "VosT_Obtype") if n not in out]
    if missing:
        raise Problem(
            "could not read %s out of %s. The gate's whole authority is that header, so a "
            "spelling it does not recognise must stop the run rather than be assumed."
            % (" and ".join(missing), vos_h))
    return out


def canon(type_text, typedefs):
    """One spelling for one type, so that two ways of writing it compare equal.

    `VosT_Obtype` and `VosT_Poolmem_Class_Desc*` ARE the same type -- vos.h says so -- and our C++
    has to spell the second because vos.h will not compile as C++ at all. Resolving both through
    the typedefs is what lets the gate accept that and still reject `void*`.
    """
    t = type_text.strip()
    t = re.sub(r"\bstruct\b", " ", t)
    t = re.sub(r"^\s*::", "", t)
    t = re.sub(r"\s*::\s*", " ", t)
    t = re.sub(r"\bOP_SIM_CONTEXT_ARG_OPT\b", "void", t)
    for name, real in typedefs.items():
        t = re.sub(r"\b%s\b" % name, real, t)
    # A trailing parameter name is not part of the type.
    t = re.sub(r"(\*|\bvoid\b|\bint\b|\bchar\b|\w)\s+[A-Za-z_]\w*\s*$", r"\1", t)
    t = re.sub(r"\s*\*\s*", "*", t)
    t = re.sub(r"\s+", " ", t).strip()
    return t


def canon_params(param_text, typedefs, cxx):
    """`()` is not the same thing in the two languages, and this gate spans both.

    In C++ an empty list IS `(void)`: `void (*terminate)()` has exactly the type the generated
    `void _op_X_terminate (OP_SIM_CONTEXT_ARG_OPT)` has, once that macro expands to `void`. In C
    an empty list declares a function whose parameters are unspecified, which is a different type
    and cannot be compared, so it is refused there rather than quietly read as `(void)`.
    """
    inner = param_text.strip()
    if not inner:
        if cxx:
            return ("void",)
        raise Problem("a C declaration with an empty parameter list leaves its parameters "
                      "unspecified; there is no type here to compare")
    return tuple(canon(p, typedefs) for p in inner.split(","))


def reference_signatures(src_dirs, typedefs):
    """What the generated files say each entry point is. Keyed by entry point, not by model:
    the gate also checks that every model agrees, because our C++ calls them all through one type.
    """
    seen = {}
    for d in src_dirs:
        if not os.path.isdir(d):
            continue
        for name in sorted(os.listdir(d)):
            if not (name.endswith(".pr.c") or name.endswith(".c")):
                continue
            text = strip_comments(read(os.path.join(d, name)))
            for ep in ENTRY_POINTS:
                pat = r"\b(VosT_Obtype|VosT_Address|void)\s+_op_([a-z_0-9]+)_%s\s*\(([^)]*)\)" % ep
                for m in re.finditer(pat, text):
                    sig = (canon(m.group(1), typedefs),
                           canon_params(m.group(3), typedefs, cxx=False))
                    seen.setdefault(ep, {}).setdefault(sig, set()).add(
                        "%s/%s" % (os.path.basename(d), name))
    return seen


def our_declarations(paths, typedefs):
    """Every `_op_<model>_<entry>` our own C++ declares, with the type it declares it as."""
    found = []
    for path in paths:
        if not os.path.isfile(path):
            continue
        text = strip_comments(read(path))
        for ep in ENTRY_POINTS:
            pat = (r"([A-Za-z_][\w:]*(?:\s*\*)*)\s+_op_([a-z_0-9]+)_%s\s*\(([^)]*)\)\s*;" % ep)
            for m in re.finditer(pat, text):
                line = text[:m.start()].count("\n") + 1
                found.append({
                    "where": "%s:%d" % (path, line),
                    "entry": ep,
                    "model": m.group(2),
                    "ret": canon(m.group(1), typedefs),
                    "params": canon_params(m.group(3), typedefs, cxx=True),
                })
    return found


def our_members(path, typedefs):
    """The function-pointer members reference C is actually called through."""
    if not os.path.isfile(path):
        return []
    text = strip_comments(read(path))
    found = []
    for entry, member in sorted(MEMBER_OF.items()):
        pat = (r"([A-Za-z_][\w:]*(?:\s*\*)*)\s*\(\s*\*\s*%s\s*\)\s*\(([^)]*)\)" % member)
        hits = list(re.finditer(pat, text))
        if not hits:
            raise Problem(
                "no `%s` function-pointer member was found in %s. Every entry point reference C "
                "is called through has to be checked, and one this file cannot see is one it is "
                "silently not checking." % (member, path))
        for m in hits:
            line = text[:m.start()].count("\n") + 1
            found.append({
                "where": "%s:%d" % (path, line),
                "entry": entry,
                "model": "RefModel::" + member,
                "ret": canon(m.group(1), typedefs),
                "params": canon_params(m.group(2), typedefs, cxx=True),
            })
    return found


def check(module_dir):
    vos_h = os.path.join(module_dir, "ref", "include", "vos.h")
    typedefs = vos_typedefs(vos_h)

    refs = reference_signatures(
        [os.path.join(module_dir, "ref", "src"), os.path.join(module_dir, "tests")], typedefs)
    if not refs:
        raise Problem(
            "no generated entry point was found at all under %s. Nothing was compared, and a "
            "check that measured nothing must not read as a clean one." % module_dir)

    errors = []

    # The reference must agree with itself first: our C++ calls every model's entry point through
    # one function-pointer type, so two models disagreeing would make that type wrong for one of
    # them whatever we wrote.
    for ep, sigs in sorted(refs.items()):
        if len(sigs) > 1:
            detail = "; ".join(
                "%s %s in %s" % (r, p, ", ".join(sorted(f)))
                for (r, p), f in sorted(sigs.items()))
            errors.append(
                "the generated files do not agree on _op_<model>_%s: %s. Our C++ calls them all "
                "through one type, so this has to be settled in the reference before the type "
                "can be right." % (ep, detail))

    ours = our_declarations([
        os.path.join(module_dir, "src", "refport_models.cpp"),
        os.path.join(module_dir, "src", "refport_tail_models.cpp"),
        os.path.join(module_dir, "src", "refport_bulk_models.cpp"),
        os.path.join(module_dir, "include", "netlab", "refport", "ref_process.hpp"),
    ] + [
        os.path.join(module_dir, "tests", n)
        for n in sorted(listdir(os.path.join(module_dir, "tests")))
        if n.endswith(".cpp")
    ], typedefs)
    ours += our_members(
        os.path.join(module_dir, "include", "netlab", "refport", "ref_process.hpp"), typedefs)

    if not ours:
        raise Problem(
            "our C++ declares none of these entry points, which cannot be true while the module "
            "runs generated models. The extraction is broken, not the code.")

    for decl in ours:
        sigs = refs.get(decl["entry"])
        if not sigs:
            errors.append("%s declares _op_%s_%s, which no generated file defines"
                          % (decl["where"], decl["model"], decl["entry"]))
            continue
        want_ret, want_params = next(iter(sigs))
        if decl["ret"] != want_ret or decl["params"] != want_params:
            errors.append(
                "%s declares %s as `%s (%s)`; vos.h and the generated file make it "
                "`%s (%s)`. Calling through the wrong function-pointer type is undefined "
                "behaviour even at equal width -- see finding K46."
                % (decl["where"], decl["entry"], decl["ret"], ", ".join(decl["params"]),
                   want_ret, ", ".join(want_params)))

    return errors, len(ours), refs


def self_test(module_dir):
    """A gate that cannot fail is not a gate. Prove each verdict fires before trusting a pass."""
    typedefs = vos_typedefs(os.path.join(module_dir, "ref", "include", "vos.h"))
    if typedefs["VosT_Obtype"] == "void*":
        raise Problem("vos.h was read as making VosT_Obtype void*, which is the very mistake "
                      "this gate exists to catch; the reader is wrong")
    cases = [
        ("VosT_Obtype", "VosT_Poolmem_Class_Desc*"),
        ("::VosT_Poolmem_Class_Desc *", "VosT_Poolmem_Class_Desc*"),
        ("struct VosT_Poolmem_Class_Desc*", "VosT_Poolmem_Class_Desc*"),
        ("VosT_Address", "void*"),
        ("void *", "void*"),
        ("int * init_block_ptr", "int*"),
        ("OP_SIM_CONTEXT_ARG_OPT", "void"),
        ("const char *", "const char*"),
    ]
    for text, want in cases:
        got = canon(text, typedefs)
        if got != want:
            raise Problem("canon(%r) gave %r, not %r" % (text, got, want))
    # And the comparison must actually reject the defect, not just accept the fix.
    if canon("void*", typedefs) == canon("VosT_Obtype", typedefs):
        raise Problem("void* and VosT_Obtype compared equal; the gate would accept K46")


def main(argv):
    if len(argv) != 2:
        print("usage: entry_point_types.py <refport-module-dir>", file=sys.stderr)
        return 2
    module_dir = os.path.abspath(argv[1])
    try:
        self_test(module_dir)
        errors, n, refs = check(module_dir)
    except Problem as exc:
        print("entry_point_types: the check could not run: %s" % exc, file=sys.stderr)
        return 3
    if errors:
        print("entry_point_types: %d declaration(s) disagree with vos.h:" % len(errors),
              file=sys.stderr)
        for e in errors:
            print("  - %s" % e, file=sys.stderr)
        return 1
    print("entry_point_types: %d of our declarations agree with vos.h and the generated files, "
          "across %d entry points" % (n, len(refs)))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
