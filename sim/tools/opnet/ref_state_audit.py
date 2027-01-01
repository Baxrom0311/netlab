#!/usr/bin/env python3
"""Every mutable object with static storage in the reference files this product compiles
(sim/modules/refport/ref/src), and which ported process models can reach which (finding K50).

It does not read the C. It compiles each file (-ffunction-sections -fdata-sections, no optimiser,
no sanitizer) and reads the objects: `nm -S` gives every object in .data / .bss -- file-scope
variables and function statics alike, the latter as `name.N` -- with its size, and the relocations
of each function's section (`readelf -rW`) give exactly which functions and objects that function
names. Reachability from a model's entry point is the closure of that relation over all the files.
It is static reachability, and errs on one side in each direction. A function whose ADDRESS a
reached function takes counts as reached, called or not. A function reached only through a pointer
held in data (a table of procedures), and an object reached only through a pointer some other
function stored, are not seen. A model is also charged with what the child models it creates reach
(`op_pro_create ("name", ...)`, read from the source text).

It answers for the sources as THIS script compiles them (the host cc, position independent as the
host defaults, no sanitizer). The product's own objects differ in padding and in the sanitizer's
bookkeeping, not in which objects exist or which kind of section each is in.

    python3 sim/tools/opnet/ref_state_audit.py            # the table, tab separated
    python3 sim/tools/opnet/ref_state_audit.py --models   # per model: the network-wide objects it reaches
    python3 sim/tools/opnet/ref_state_audit.py --groups   # the shared objects, and the models each joins
    python3 sim/tools/opnet/ref_state_audit.py --check    # exit 1 unless ref_state_audit.tsv,
                                                          # ref_network_wide_models.inc and
                                                          # ref_shared_state.inc match this run

`kind` is a judgement and is declared, not inferred: ref_state_kinds.tsv beside this file gives it
for every object, and the run fails for an object with no row there, so a newly ported file cannot
join the build unclassified. The kinds:
  lock      a spinlock or mutex of the reference's own (OPD_PARALLEL); shared on purpose
  constant  written only while the package initialises, with values that do not depend on the
            network (a mask table, a well-known address, a symbol table)
  handle    a once-flag, or a handle to a pool / category / log the kernel shim hands out; holds
            nothing about any network, but is stale if the thing it names was the previous run's
  config    a value read once from the scenario -- a simulation attribute, a model or network
            name, a parsed data file -- and kept; the same for every partition of one network,
            and the FIRST network's for every later one
  network   state ABOUT the simulated network: a table of rings, an address pool, a counter that
            hands out identifiers, a cache keyed by object id
  guarded   `network` state that reference code cannot reach except through procedures of OURS
            that refuse, by name, a second partition's use of it once it has been written during
            the run. The row's reason must name the guard as `guard: <sim/ path>`, and the script
            fails if that file does not exist or does not mention the object's name. A model that
            reaches only guarded objects is not marked network-wide: the refusal is made when the
            hazard arises instead of for every placement.

What each kind means for the two questions of finding K50, which the table spells out per row:
                 a second Network in the process sees it?     a second partition sees it?
  lock           no                                           yes, on purpose
  constant       no (rewritten with the same values)          no (every partition reads the same)
  handle         yes unless the state is reset per network    only as a race on the once-flag
  config         YES -- the first network's value             no (one value)
  network        YES                                          YES -- unordered reads and writes
  guarded        YES                                          refused by name once written

Shared objects (sim/docs/process.md 8.3b). A `network` object that MORE THAN ONE model reaches is
shared between those models: two modules running two of them in two partitions read and write it
unordered, though each model on its own is confined to one partition. ref_shared_state.inc lists
every such object with the models that reach it, file-scope and function statics alike, and the
group each belongs to -- the connected sets of models joined by shared objects. refport refuses a
network, by name and before the run, in which two DIFFERENT models that share an object run in
two partitions (src/ref_shared_state.cpp). The check is per shared object, not per group: two
models of one group that share nothing (joined only through a third model the network does not
hold) are not a hazard and are not refused.

A file that is in ref/src and not in the product's build (the add_library list of
sim/modules/refport/CMakeLists.txt) is audited all the same and marked `no` under `in build`; it
takes no part in reachability.
"""
import collections, os, re, subprocess, sys, tempfile

here = os.path.dirname(os.path.abspath(__file__))
refport = os.path.normpath(os.path.join(here, "..", "..", "modules", "refport"))
src = os.path.join(refport, "ref", "src")
KINDS = os.path.join(here, "ref_state_kinds.tsv")
TABLE = os.path.join(here, "ref_state_audit.tsv")
RESTORED = (".data", ".bss")
OBSERVES = {"lock": ("no", "yes, on purpose"), "constant": ("no", "no"),
            "handle": ("unless reset", "once-flag race only"), "config": ("YES", "no"), "network": ("YES", "YES"),
            "guarded": ("YES", "refused by name once written")}


def compiled_in():
    # Comments first: a comment inside the list may name a file that is not in it, or close a
    # parenthesis, and until 2026-12-25 one did both -- the list was read as ending inside the
    # comment above llm_support.ex.c, so the three files after it read as not compiled and
    # ref/src/llm_mac.pr.c, which the comment named, as compiled.
    text = re.sub(r"#[^\n]*", "", open(os.path.join(refport, "CMakeLists.txt")).read())
    block = text[text.index("add_library(netlab_refport"):]
    block = block[:block.index(")")]
    names = set(re.findall(r"ref/src/(\S+\.c)", block))
    # The models and support files sim/tools/opnet/bulk_import.py landed are compiled in through
    # cmake/bulk_models.cmake (target_sources), not through the list above.
    bulk = os.path.join(refport, "cmake", "bulk_models.cmake")
    if os.path.exists(bulk):
        names |= set(re.findall(r"ref/src/(\S+\.c)", open(bulk).read()))
    return names
INC = os.path.join(refport, "src", "ref_network_wide_models.inc")
SHARED = os.path.join(refport, "src", "ref_shared_state.inc")
# The compiler is pinned, not taken from $CC: the object names this audit keys on are the
# compiler's. GCC names a function-local static `name.N`; Clang names it `function.name`. The kinds
# table (ref_state_kinds.tsv) was made with GCC, so under CC=clang every local static read as an
# undeclared one, and ctest under a Clang tree failed for a reason that had nothing to do with the
# tree. The gate means the same thing whichever compiler built the tree around it.
CC = "gcc"


def build(tmp):
    objs = {}
    for f in sorted(os.listdir(src)):
        if not f.endswith(".c"):
            continue
        o = os.path.join(tmp, f[:-2] + ".o")
        subprocess.check_call([CC, "-pipe", "-std=gnu17", "-g", "-O0", "-w", "-ffunction-sections", "-fdata-sections",
                               "-fno-common", "-DHOST_PC_INTEL_LINUX", "-DOPD_PARALLEL", "-DOPD_DES", "-DVOSD_NO_FIN=",
                               "-I" + os.path.join(refport, "include"), "-I" + os.path.join(refport, "ref", "include"),
                               "-c", os.path.join(src, f), "-o", o])
        objs[f] = o
    return objs


def objects(o):
    """(name, section, size, line) of every object in a writable data section."""
    section = {}
    for l in subprocess.check_output(["objdump", "-t", o], text=True).splitlines():
        m = re.match(r"^[0-9a-f]+ .{7} (\.\S+)\t[0-9a-f]+ (\S+)$", l)
        if m:
            # -fdata-sections names a section after its object; what is left is the kind of section
            sec = m.group(1)
            if sec.endswith("." + m.group(2)):
                sec = sec[:-len(m.group(2)) - 1]
            section[m.group(2)] = sec
    out = []
    for l in subprocess.check_output(["nm", "-S", "-l", "--defined-only", o], text=True).splitlines():
        m = re.match(r"^[0-9a-f]+ ([0-9a-f]+) ([dDbB]) (\S+)(?:\t(\S+):(\d+))?", l)
        if m:
            out.append((m.group(3), section[m.group(3)], int(m.group(1), 16), int(m.group(5) or 0)))
    return sorted(out)


def relations(o):
    """function -> names its code relocates against (functions and objects)."""
    rel, cur = collections.defaultdict(set), None
    for l in subprocess.check_output(["readelf", "-rW", o], text=True).splitlines():
        m = re.match(r"Relocation section '\.rela\.text\.(\S+)'", l)
        if m:
            cur = m.group(1)
            continue
        if l.startswith("Relocation section"):
            cur = None
            continue
        if cur and re.match(r"^[0-9a-f]{16}", l):
            p = l.split()
            if len(p) >= 5:
                s = p[4]
                # a LOCAL object or function is relocated through its own section, which
                # -fdata-sections / -ffunction-sections name after it: .bss.x, .data.rel.local.x, .text.f
                s = re.sub(r"^\.(?:bss|text|data\.rel\.ro\.local|data\.rel\.ro|data\.rel\.local|data\.rel|data)\.", "", s)
                rel[cur].add(s)
    return rel


def defined_functions(o):
    return {l.split()[-1] for l in subprocess.check_output(["nm", "--defined-only", o], text=True).splitlines()
            if re.search(r" [tT] ", l)}


def decl(f, name, line):
    if not line:
        return ""
    try:
        text = open(os.path.join(src, f), errors="replace").read().split("\n")[line - 1]
    except IndexError:
        return ""
    return re.sub(r"\s+", " ", re.sub(r"/\*.*?\*/", "", text)).strip()


def main():
    kinds = {}
    if os.path.exists(KINDS):
        for l in open(KINDS):
            if l.strip() and not l.startswith("#"):
                p = l.rstrip("\n").split("\t")
                kinds[(p[0], p[1])] = (p[2], p[3] if len(p) > 3 else "")
                if p[2] == "guarded":
                    g = re.search(r"guard: (sim/\S+)", p[3] if len(p) > 3 else "")
                    root = os.path.normpath(os.path.join(here, "..", "..", ".."))
                    name = re.sub(r"\.\d+$", "", p[1])
                    if not g or not os.path.exists(os.path.join(root, g.group(1))) \
                            or name not in open(os.path.join(root, g.group(1)), errors="replace").read():
                        sys.exit(f"ref_state_audit: {p[0]} {p[1]} is `guarded` and its reason names no "
                                 f"`guard: sim/...` file that exists and mentions {name}")
    built = compiled_in()
    # The objects are 4 MB of scratch read back at once, so they are kept in memory whatever
    # TMPDIR says. Under ctest TMPDIR is the build's own (CLAUDE.md), on a disk that several builds
    # share, and there the same run took 3 min 27 s against 7.6 s, all of it waiting on writes
    # (6 s of user time either way, measured 2026-12-23); the 300 s gate timed out twice.
    # -pipe keeps the compiler's own assembler temporaries off that disk too.
    with tempfile.TemporaryDirectory(dir="/dev/shm" if os.path.isdir("/dev/shm") else None) as tmp:
        objs = build(tmp)
        rows, where, rel, fn_file = [], {}, {}, {}
        for f, o in objs.items():
            for name, sec, size, line in objects(o):
                base = re.sub(r"\.\d+$", "", name)
                rows.append([f, name, "function static" if base != name else "file scope",
                             sec, size, line, decl(f, base, line)])
                where[(f, name)] = True
            if f not in built:
                continue
            for fn in defined_functions(o):
                fn_file.setdefault(fn, f)
            for fn, names in relations(o).items():
                rel[(f, fn)] = names
    missing = [(r[0], r[1]) for r in rows if (r[0], r[1]) not in kinds]
    if missing and "--propose" not in sys.argv:
        sys.exit("no kind declared in ref_state_kinds.tsv for: " + ", ".join("%s:%s" % m for m in missing))
    # The lifetime half of the fix (sim/modules/refport/cmake/cc_ref_state_sections.sh) puts back
    # .data and .bss and nothing else. An object anywhere else -- .data.rel.local is where a
    # position-independent build puts initialised data that holds a pointer -- is NOT put back, so
    # it may only be something that needs no putting back.
    unrestored = [(r[0], r[1], r[3]) for r in rows
                  if r[3] not in RESTORED and (r[0], r[1]) in kinds and kinds[(r[0], r[1])][0] not in ("constant", "lock")]
    if unrestored:
        sys.exit("holds state and is in a section that is not put back when a Network begins: "
                 + ", ".join("%s:%s (%s)" % u for u in unrestored))
    stale = sorted(k for k in kinds if k not in where)
    if stale:
        sys.exit("ref_state_kinds.tsv names objects that are not in the build: " + ", ".join("%s:%s" % m for m in stale))

    # reachability, per process model (a .pr.c's entry point is the function named like the file)
    def reach(f0, fn0):
        seen, objs_hit, todo = set(), set(), [(f0, fn0)]
        while todo:
            f, fn = todo.pop()
            if (f, fn) in seen:
                continue
            seen.add((f, fn))
            for n in rel.get((f, fn), ()):
                if (f, n) in where:
                    objs_hit.add((f, n))
                elif (f, n) in rel or fn_file.get(n) == f:
                    todo.append((f, n))
                elif n in fn_file:
                    todo.append((fn_file[n], n))
                else:
                    for g in built:  # a global object defined in another file
                        if (g, n) in where:
                            objs_hit.add((g, n))
        return objs_hit

    models = {}
    for f in sorted(built):
        if f.endswith(".pr.c"):
            models[f[:-5]] = reach(f, f[:-5])
    # A model also answers for the child models it creates: RefProcess checks the mark of a
    # module's ROOT model, and a child is never a root. The one thing here that is read from the C
    # text rather than from the object: the model name in `op_pro_create ("name", ...)`, which the
    # object holds only as a string. A name built at run time is not seen.
    children = {}
    for m in models:
        text = open(os.path.join(src, m + ".pr.c"), errors="replace").read()
        children[m] = sorted(set(re.findall(r'op_pro_create\s*\(\s*"([^"]+)"', text)) & set(models))
    changed = True
    while changed:
        changed = False
        for m in models:
            for c in children[m]:
                if not models[c] <= models[m]:
                    models[m] |= models[c]
                    changed = True
    reached_by = collections.defaultdict(list)
    for m, hit in models.items():
        for k in hit:
            reached_by[k].append(m)

    if "--propose" in sys.argv:
        for r in rows:
            if (r[0], r[1]) not in kinds:
                print("%s\t%s\t?\t%s\t%s" % (r[0], r[1], r[6], r[5]))
        return
    table = ("#file\tin build\tobject\tscope\tsection\tbytes\tline\tkind\tsecond Network sees it (before the reset)\t"
             "second partition sees it\treached by models\tdeclaration\twhy\n")
    for r in rows:
        k, why = kinds[(r[0], r[1])]
        table += "\t".join(map(str, [r[0], "yes" if r[0] in built else "no", r[1], r[2], r[3], r[4], r[5], k,
                                     OBSERVES[k][0], OBSERVES[k][1],
                                     ",".join(sorted(reached_by.get((r[0], r[1]), []))) or "-", r[6], why])) + "\n"
    wide = {m: sorted(k for k in hit if kinds[k][0] == "network") for m, hit in models.items()}
    inc = ("// GENERATED by sim/tools/opnet/ref_state_audit.py; do not edit. The ported process models\n"
           "// that reach an object of kind `network` (ref_state_kinds.tsv), with how many. The ctest\n"
           "// entry netlab_refport_state_audit fails when this file is not what the script prints.\n")
    for m in sorted(wide):
        inc += 'NETLAB_REF_MODEL_STATE("%s", %d)\n' % (m, len(wide[m]))
    # Shared objects, and the groups they join models into (union-find over the models of each).
    shared = sorted((k, sorted(reached_by[k])) for k in reached_by if kinds[k][0] == "network" and len(reached_by[k]) > 1)
    parent = {}

    def root(m):
        parent.setdefault(m, m)
        while parent[m] != m:
            parent[m] = parent[parent[m]]
            m = parent[m]
        return m
    for k, ms in shared:
        for m in ms[1:]:
            parent[root(m)] = root(ms[0])
    members = collections.defaultdict(list)
    for m in sorted(parent):
        members[root(m)].append(m)
    # Numbered by size, largest first, then by first member: stable for an unchanged audit.
    groups = sorted(members.values(), key=lambda g: (-len(g), g[0]))
    group_of = {m: i + 1 for i, g in enumerate(groups) for m in g}
    sinc = ("// GENERATED by sim/tools/opnet/ref_state_audit.py; do not edit. Every object of kind `network`\n"
            "// (ref_state_kinds.tsv) that more than one ported process model reaches, with its group and\n"
            "// the models, space separated; then each group's members. sim/docs/process.md 8.3b. The ctest\n"
            "// entry netlab_refport_state_audit fails when this file is not what the script prints.\n"
            "// NETLAB_REF_SHARED_STATE(object, group, models)\n")
    for (f, n), ms in shared:
        sinc += 'NETLAB_REF_SHARED_STATE("%s:%s", %d, "%s")\n' % (f, n, group_of[ms[0]], " ".join(ms))
    sinc += "// NETLAB_REF_STATE_GROUP(group, models)\n"
    for i, g in enumerate(groups):
        sinc += 'NETLAB_REF_STATE_GROUP(%d, "%s")\n' % (i + 1, " ".join(g))
    if "--groups" in sys.argv:
        print("%d shared objects, %d groups" % (len(shared), len(groups)))
        for i, g in enumerate(groups):
            print("group %d: %d models: %s" % (i + 1, len(g), " ".join(g)))
        for (f, n), ms in shared:
            print("    %s:%s  %s" % (f, n, " ".join(ms)))
        return
    if "--models" in sys.argv:
        for m in sorted(wide):
            print(m, len(models[m]), "objects reached,", len(wide[m]), "network-wide")
            for f, n in wide[m]:
                print("    %s:%s" % (f, n))
        return
    if "--check" in sys.argv:
        bad = [p for p, want in ((TABLE, table), (INC, inc), (SHARED, sinc))
               if not os.path.exists(p) or open(p).read() != want]
        if bad:
            sys.exit("out of date, regenerate with --write: " + ", ".join(bad))
        print("ref_state_audit: %d objects in %d files, %d models, %d shared objects in %d groups; "
              "committed table and includes are current" % (len(rows), len(objs), len(models), len(shared), len(groups)))
        return
    if "--write" in sys.argv:
        open(TABLE, "w").write(table)
        open(INC, "w").write(inc)
        open(SHARED, "w").write(sinc)
        return
    sys.stdout.write(table)


main()
