#!/usr/bin/env python3
"""Hold the attributes a case builder sets on its nodes against the node records of the reference's .nt.m.

    ntm_attr_check.py paths <ref_prm_defaults.inc>                     > paths.tsv
    NL_ATTR_PATHS=paths.tsv <test binary> "[.attr-dump]"               > dump.txt
    ntm_attr_check.py check <network.nt.m> <dump.txt> <ref_prm_defaults.inc>

`paths` lists every field of wlan_dispatch's `Wireless LAN Parameters` as sim/modules/refport/src/
ref_prm_defaults.inc declares it (a compound's fields through its first row), for the module
`wireless_lan_mac`, and the traffic attributes the WLAN case builders set on `source` and
`wlan_mac_intf`. The hidden `[.attr-dump]` cases of netlab_wlan_11e_tests and netlab_wlan_pcf_tests
print what the builder set at each (sim/modules/validate/tests/attr_dump.hpp).

`check` cuts the .nt.m into one byte span per node (from the first occurrence of the node's name to
the next node's) and, for each value ours holds, looks for its encoding in that span: an integer as
a big-endian 32-bit word or double, a double as a big-endian double, a string as its bytes. A node
record of the .nt.m carries the attributes its user set away from the node model's default, so:

  RECORD   the value is in the node's record: the .nt.m sets it (a small integer is found almost
           everywhere, so RECORD on one is weak; the count of records holding it is printed)
  DEFAULT  not in the record, and it is the declared default: nothing to set
  SUSPECT  not in the record and not the declared default: ours sets what the .nt.m may not

SUSPECT is what a case builder has to answer for: the value came from somewhere else, or the
.nt.m encodes it in a way this does not search for. It is a byte-level check, not a decoder of the
format: a value the record sets DIFFERENTLY from ours while ours equals the default reads DEFAULT.

PROVENANCE: ours (2027-01-01), written after finding W64 (WLAN-11e_study's stations had the access
points' 2 024 000-bit buffer).
"""
import re
import struct
import sys

EXTRA = [  # attributes the WLAN builders set outside the MAC, with the station node model's defaults
    ("source", "Start Time", "Never"),
    ("source", "ON State Time", "exponential (10)"),
    ("source", "OFF State Time", "exponential (90)"),
    ("source", "Interarrival Time", "exponential (1.0)"),
    ("source", "Packet Size", "exponential (1024)"),
    ("wlan_mac_intf", "Destination Address", None),
]


def dispatch_fields(inc):
    """(path, kind, default) of every scalar field of wlan_dispatch, first rows only."""
    text = open(inc, encoding="utf-8").read()
    m = re.search(r'NETLAB_PRM_MODEL\("wlan_dispatch".*?\n\)', text, re.S)
    out, stack = [], []
    row_seen = {}
    for op in re.finditer(r'\{Op::(\w+), (\d+), (?:"([^"]*)"|nullptr), (?:"([^"]*)"|nullptr), (-?\d+), ([-0-9.e+]+)', m.group(0)):
        kind, depth, name, s, i, d = op.group(1), int(op.group(2)), op.group(3), op.group(4), int(op.group(5)), float(op.group(6))
        while stack and stack[-1][0] >= depth:
            stack.pop()
        if kind == "Row":
            key = tuple(n for _, n, _ in stack)
            row_seen[key] = row_seen.get(key, 0) + 1
            stack.append((depth, None, row_seen[key] == 1))
            continue
        if any(first is False for _, _, first in stack):
            continue  # a second or later default row
        if kind == "Compound":
            stack.append((depth, name, True))
            continue
        path = "/".join([n for _, n, _ in stack if n] + [name])
        default = i if kind == "Int" else d if kind == "Dbl" else (s or "")
        out.append((path, kind, default))
    return out


def defaults(inc):
    d = {("wireless_lan_mac", p): v for p, _, v in dispatch_fields(inc)}
    d.update({(m, p): v for m, p, v in EXTRA})
    return d


def encodings(kind, value):
    if kind == "int":
        v = int(value)
        encs = [struct.pack(">d", float(v))]
        if -2**31 <= v < 2**31:
            encs.append(struct.pack(">i", v))
        return encs
    if kind == "dbl":
        v = float(value)
        encs = [struct.pack(">d", v)]
        if v.is_integer() and -2**31 <= v < 2**31:
            encs.append(struct.pack(">i", int(v)))
        return encs
    if not value:
        return []
    encs = [value.encode("latin1")]
    d = dist_form(value)
    if d:  # a distribution string: its other spellings, e.g. "exponential (10)" for "exponential (10.0)"
        name, args = d
        for fmt in ("{:g}", "{!r}"):
            s = f"{name} ({', '.join(fmt.format(a) for a in args)})".encode("latin1")
            if s not in encs:
                encs.append(s)
    return encs


DIST = re.compile(r"^\s*([A-Za-z_][A-Za-z_ ]*?)\s*\(\s*([-0-9.eE+]+(?:\s*,\s*[-0-9.eE+]+)*)?\s*\)\s*$")


def dist_form(s):
    """A distribution string as (name, numeric args), or None: "exponential (10.0)" and
    "exponential (10)" are one distribution."""
    m = DIST.match(str(s))
    if not m:
        return None
    try:
        args = tuple(float(a) for a in m.group(2).split(",")) if m.group(2) else ()
    except ValueError:
        return None
    return m.group(1).lower(), args


def same(kind, value, default):
    if default is None:
        return False
    try:
        return float(value) == float(default)
    except (TypeError, ValueError):
        a, b = dist_form(value), dist_form(default)
        if a and b:
            return a == b
        return str(value) == str(default)


# ---- sweep: every case, both directions ---------------------------------------------------------

sys.path.insert(0, __import__("os").path.join(__import__("os").path.dirname(__import__("os").path.abspath(__file__)), ".."))


def nd_records(b):
    """[(module, attribute, value, label)] of a node model (.nd.m): every literal attribute value of
    its modules. Layout as measured on NLMM1nd.nd.m (written by nlmm1.em.c): an attribute is
    <name as a length-prefixed string> <type u32> 7fffffff 0000004a <value> (0000000a where the value
    is a symbol, "Infinity" in NLPTP-link1dst.nd.m), with <type> and <value>
    as ntm_attrs.py reads a network record; a module's record starts with 0000004a, its name, and
    0000004a 00000000 0000004a, then the process model's name."""
    out, module = [], None
    marks = [(m.start(), "mod") for m in re.finditer(rb"\x00\x00\x00\x4a\x00\x00\x00\x00\x00\x00\x00\x4a", b)]
    marks += [(m.start(), "attr") for m in re.finditer(rb"\x7f\xff\xff\xff\x00\x00\x00[\x0a\x4a]", b)]
    for pos, what in sorted(marks):
        if what == "mod":
            # the name just before: 0000004a <len> <name> at pos
            for n in range(1, 64):
                q = pos - n
                if q >= 4 and struct.unpack(">I", b[q - 4:q])[0] == n and all(32 <= c < 127 for c in b[q:pos]):
                    module = b[q:pos].decode("latin1")
                    break
            continue
        typ = struct.unpack(">I", b[pos - 4:pos])[0]
        name = None
        for n in range(1, 80):
            q = pos - 4 - n
            if q >= 4 and struct.unpack(">I", b[q - 4:q])[0] == n and all(32 <= c < 127 for c in b[q:pos - 4]):
                name = b[q:pos - 4].decode("latin1")
                break
        if name is None or typ > 20:
            continue
        q = pos + 8

        def label(q):
            n = struct.unpack(">i", b[q:q + 4])[0]
            return None if n < 0 or n > 4096 else b[q + 4:q + 4 + n].decode("latin1")
        if typ in (0, 2, 3, 13, 14):
            v, lab = struct.unpack(">i", b[q:q + 4])[0], label(q + 4)
        elif typ == 1:
            v, lab = struct.unpack(">d", b[q:q + 8])[0], label(q + 8)
        else:
            v, lab = None, label(q)
        if b[pos + 7] == 0x0a:
            v = None  # a symbol: its label is the value
        out.append((module, name, v, lab))
    return out


NT_SKIP = {"name", "count", "list", "model", "x position", "y position", "Extended Attrs.", "icon name", "doc file", "tooltip",
           "a module", "b module", "a node", "b node", "a port", "b port", "transmitter a", "transmitter b",
           "receiver a", "receiver b", "view positions", "grid unit", "grid resolution", "priority", "ui status",
           "user id", "begsim intrpt", "endsim intrpt", "failure intrpts", "recovery intrpts", "intrpt interval",
           "super priority", "subnet", "altitude", "altitude modeling", "condition", "financial cost", "phase",
           "thickness", "arrowheads", "line style", "location", "kernel", "opnet model", "process model",
           "trajectory", "ecc threshold", "image", "background image", "minimized icon", "right-angled",
           "label rotation", "bundle display", "Redefine Path", "transmitter", "receiver", "begsim intrpt",
           "Node A Interface Aliases", "Node B Interface Aliases", "site a", "site b", "path", "x span", "y span"}


def norm_values(v, lab):
    """The comparable forms of one reference value: its number, its label, its distribution form."""
    out = set()
    if isinstance(v, (int, float)):
        out.add(("n", round(float(v), 9)))
    if lab is not None:
        out.add(("s", lab.strip()))
        d = dist_form(lab)
        if d:
            out.add(("d", d))
        try:
            out.add(("n", round(float(lab), 9)))
        except ValueError:
            pass
    return out


def ours_forms(kind, value):
    if kind in ("int", "dbl"):
        return {("n", round(float(value), 9))}
    out = {("s", value.strip())}
    d = dist_form(value)
    if d:
        out.add(("d", d))
    try:
        out.add(("n", round(float(value), 9)))
    except ValueError:
        pass
    return out


def load_reference(files, root):
    """{node: [(path, forms, shown)]} over every network and node model of a case. A node of a
    network whose `model` is one of the case's node models gets that node model's values too."""
    import glob
    import os
    import ntm_attrs
    nets, nds, dumps = [], {}, []
    for f in files:
        f = os.path.expanduser(f.replace("$ROOT", root))
        for g in sorted(glob.glob(f)) or [f]:
            if g.endswith(".nd.m"):
                nds[os.path.basename(g)[:-5]] = nd_records(open(g, "rb").read())
            elif g.endswith(".attrs.txt"):
                dumps.append(ntm_attrs.parse_dump(g))
            else:
                nets.append(g)
    ref, explicit = {}, {}
    for g in nets:
        names, recs = ntm_attrs.decode(open(g, "rb").read())
        for obj, attrs in ntm_attrs.objects(recs).items():
            model = next((lab for key, v, lab in attrs if key[0][0] == "model"), None)
            for key, v, lab in attrs:
                if key[0][0] in NT_SKIP or key[-1][0] == "count":
                    continue
                path = "/".join(n if i == 0 else f"{n}[{r}]" for i, (n, r) in enumerate(key))
                item = (path, norm_values(v, lab), lab if lab is not None else v)
                ref.setdefault(obj, []).append(item)
                explicit.setdefault(obj, []).append(item)
            if model in nds:
                for module, name, v, lab in nds[model]:
                    if name in NT_SKIP:
                        continue
                    item = (f"{model}:{module}/{name}", norm_values(v, lab), lab if lab is not None else v)
                    ref.setdefault(obj, []).append(item)
                    explicit.setdefault(obj, []).append(item)
    for d in dumps:
        for obj, attrs in d.items():
            for key, v in attrs.items():
                if key[-1] == "count":
                    continue
                path = "dump:" + "/".join(n if i == 0 else f"{n}[{r}]" for i, (n, r) in enumerate(key))
                forms = norm_values(v if not isinstance(v, str) else None, v if isinstance(v, str) else None)
                ref.setdefault(obj, []).append((path, forms, v))
    return ref, explicit


def load_classified(path):
    import fnmatch
    rows = []
    if path:
        for line in open(path, encoding="utf-8"):
            if line.startswith("#") or not line.strip():
                continue
            f = line.rstrip("\n").split("\t")
            rows.append(f + [""] * (6 - len(f)))

    def find(case, direction, node, attr, value):
        for c, d, n, a, v, cls, *why in rows:
            if (fnmatch.fnmatchcase(case, c) and d == direction and fnmatch.fnmatchcase(node, n)
                    and fnmatch.fnmatchcase(attr, a) and fnmatch.fnmatchcase(str(value), v)):
                return cls
        return None
    return find


def sweep(argv):
    """sweep <cases.tsv> <sweep.tsv> [<classified.tsv>] [--root DIR] [--case ID] [-v]"""
    import os
    args = list(argv)
    root = os.path.expanduser("~/netlab-oracles/opnet/ema/refroot/guard-sweep-2027-01-02")
    only, verbose = None, False
    if "--root" in args:
        i = args.index("--root"); root = args[i + 1]; del args[i:i + 2]
    if "--case" in args:
        i = args.index("--case"); only = args[i + 1]; del args[i:i + 2]
    if "-v" in args:
        args.remove("-v"); verbose = True
    cases_tsv, dump = args[0], args[1]
    classified = load_classified(args[2] if len(args) > 2 else None)
    cases = []
    for line in open(cases_tsv, encoding="utf-8"):
        if line.startswith("#") or not line.strip():
            continue
        f = line.rstrip("\n").split("\t")
        cases.append((f[0], f[1].split(), dict(p.split("=", 1) for p in (f[2].split(";") if len(f) > 2 and f[2] else []))))
    ours = {}
    status = {}
    for line in open(dump, encoding="latin1"):
        f = line.rstrip("\n").split("\t")
        if f[0] == "CASE":
            status[f[1]] = f[2:]
        elif f[0] == "SET" and len(f) >= 7:
            ours.setdefault(f[1], []).append(f[2:7])
    rc = 0
    print("case\tours\tref explicit\tmatched\tclassified\tSUSPECT")
    details = []
    for case, files, nodemap in cases:
        if only and case != only:
            continue
        if case not in status:
            print(f"{case}\tnot in the dump")
            rc = 1
            continue
        missing = [f for f in files if "*" not in f and not os.path.exists(os.path.expanduser(f.replace("$ROOT", root)))]
        if missing:
            print(f"{case}\tskipped: no {', '.join(missing)}")
            continue
        ref, explicit = load_reference(files, root)
        allforms = {}
        for obj, items in ref.items():
            for path, forms, shown in items:
                for fm in forms:
                    allforms.setdefault(fm, set()).add(obj)
        rows = [r for r in ours.get(case, []) if r[3] != "obj"]
        n_match = n_class = 0
        sus = []
        ours_by_ref = {}
        for node, path, attr, kind, value in rows:
            rnode = nodemap.get(node, node)
            forms = ours_forms(kind, value)
            ours_by_ref.setdefault(rnode, set()).update(forms)
            have = set().union(*(fm for _, fm, _ in ref.get(rnode, []))) if ref.get(rnode) else set()
            key = f"{path}/{attr}" if path else attr
            if forms & have:
                n_match += 1
                continue
            cls = classified(case, "ours", node, key, value)
            if cls:
                n_class += 1
                continue
            holders = sorted(set().union(*(allforms.get(fm, set()) for fm in forms)))[:6]
            sus.append(f"SUSPECT ours {case} {node}: {key} = {value!r} ({kind}); in the reference's records of: "
                       f"{', '.join(holders) if holders else 'none'}")
        n_ref = 0
        for obj, items in explicit.items():
            onode = {v: k for k, v in nodemap.items()}.get(obj, obj)
            mine = ours_by_ref.get(obj, set())
            for path, forms, shown in items:
                n_ref += 1
                if forms & mine:
                    n_match += 1
                    continue
                cls = classified(case, "ref", obj, path, shown)
                if cls:
                    n_class += 1
                    continue
                sus.append(f"SUSPECT ref {case} {obj}: {path} = {shown!r}; ours sets "
                           f"{'nothing on this node' if not mine else 'no equal value on this node'}")
        print(f"{case}\t{len(rows)}\t{n_ref}\t{n_match}\t{n_class}\t{len(sus)}")
        details += sus
        rc |= 1 if sus else 0
    for d in details:
        print(d)
    return rc


def main(argv):
    if argv[1] == "sweep":
        return sweep(argv[2:])
    if argv[1] == "paths":
        for p, _, _ in dispatch_fields(argv[2]):
            print(f"wireless_lan_mac\t{p}")
        for m, p, _ in EXTRA:
            print(f"{m}\t{p}")
        return 0
    ntm, dump, inc = argv[2], argv[3], argv[4]
    data = open(ntm, "rb").read()
    rows = [l.rstrip("\n").split("\t")[1:] for l in open(dump, encoding="latin1") if l.startswith("ATTR\t")]
    nodes = list(dict.fromkeys(r[0] for r in rows))
    starts = {}
    for n in nodes:
        # A node's name stands in the file as a string with its big-endian length in front of it;
        # a bare search would also find it inside longer strings ("AP" in "AP Beacon ...").
        b = n.encode("latin1")
        i = data.find(struct.pack(">i", len(b)) + b)
        starts[n] = i + 4 if i >= 0 else None
    order = sorted((s, n) for n, s in starts.items() if s is not None)
    tail = data.find(b"wlan_network_attr_conv", order[-1][0]) if order else -1
    span = {}
    for k, (s, n) in enumerate(order):
        e = order[k + 1][0] if k + 1 < len(order) else (tail if tail > s else s + 2000)
        span[n] = data[s:e]
    dflt = defaults(inc)
    counts = {"RECORD": 0, "DEFAULT": 0, "SUSPECT": 0, "absent": 0}
    suspects = []
    for node, module, path, kind, value in rows:
        if kind in ("absent", "obj"):
            counts["absent"] += 1
            continue
        rec = span.get(node, b"")
        encs = encodings(kind, value)
        in_rec = any(e in rec for e in encs)
        if in_rec:
            verdict = "RECORD"
        elif same(kind, value, dflt.get((module, path))):
            verdict = "DEFAULT"
        else:
            verdict = "SUSPECT"
            holders = [n for n in span if any(e in span[n] for e in encs)]
            suspects.append((node, module, path, kind, value, dflt.get((module, path)), holders))
        counts[verdict] += 1
    print(f"{len(nodes)} nodes, {len(rows)} values: " + ", ".join(f"{k} {v}" for k, v in counts.items()))
    for node, module, path, kind, value, d, holders in suspects:
        print(f"SUSPECT {node}: {module} {path} = {value} ({kind}); declared default {d}; "
              f"the value is in the records of: {', '.join(holders) if holders else 'none'}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
