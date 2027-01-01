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


def main(argv):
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
