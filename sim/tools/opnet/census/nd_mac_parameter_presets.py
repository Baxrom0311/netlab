#!/usr/bin/env python3
"""Which preset each token-ring, FDDI or coax MAC of each reference node model is given for `MAC Parameters`.

WHY: tr/tr_mac_op_v2.pr.m declares `MAC Parameters` with two symbols, "Default (Host)" (the
model's own default) and "Default (Switch)" (the same row with Promiscuous Mode enabled), and
which of the two a MAC gets is the node model's choice. The device library under
sim/modules/model/library/devices carries structure and no attribute values, so that choice is
read here from the reference's own .nd.m files and committed as
sim/modules/model/library/devices/module_attr_presets.tsv.

HOW, and what it rests on. A .nd.m is binary; its strings are length-prefixed and appear in a
fixed order that `strings -n 1` preserves. A node model PROMOTES a module attribute as
        <node attribute name>  <module>.MAC Parameters
(tr2_switch_adv: "Token Ring Parameters (P0)" then "mac_0.MAC Parameters"), and later ASSIGNS the
node attribute as
        <node attribute name>  <symbol>
(there: "Token Ring Parameters (P0)" then "Default (Switch)"). This script pairs the two by the
node attribute's name. It REFUSES, rather than guesses, when a promotion has no assignment, when
the assigned string is not one of the two symbols the process model declares, or when a module
running one of MODELS in our library document has no promotion in the .nd.m. It reads only
strings; it does not decode the file's structure, and says so.

    python3 sim/tools/opnet/census/nd_mac_parameter_presets.py            # print the table
    python3 sim/tools/opnet/census/nd_mac_parameter_presets.py --write    # rewrite the committed file
    python3 sim/tools/opnet/census/nd_mac_parameter_presets.py --check    # exit 1 unless it matches

Needs the reference library at ~/opnet_std/std (or $NETLAB_OPNET_STD); without it --check exits 77.
"""
import glob, json, os, re, sys

here = os.path.dirname(os.path.abspath(__file__))
root = os.path.normpath(os.path.join(here, "..", "..", ".."))
LIB = os.path.join(root, "modules", "model", "library", "devices")
OUT = os.path.join(LIB, "module_attr_presets.tsv")
STD = os.environ.get("NETLAB_OPNET_STD", os.path.expanduser("~/opnet_std/std"))
SYMBOLS = ("Default (Host)", "Default (Switch)")
# fddi/fddi_mac_v4.pr.m declares the same attribute with the same two symbols and the same single
# difference between them (2026-12-22; its row has other fields, which is the model's business).
# ethcoax/eth_mac_v2.pr.m carries the same pair ("Default (Switch)" = Promiscuous Mode Enabled),
# added 2026-12-23 when the coax bridges became buildable.
# ethernet/ethernet_mac_v2.pr.m, the point-to-point and hub Ethernet MAC, carries the same pair
# ("Default (Switch)" = Promiscuous Mode Enabled), added 2026-12-25 for finding K117: without it
# every library switch's and bridge's port MAC kept the host row and dropped unicast for others.
MODELS, ATTR = ("eth_mac_v2", "ethernet_mac_v2", "fddi_mac_v4", "tr_mac_op_v2"), "MAC Parameters"
# Two ethernet_mac_v2 node models (ethernet_pkt_analyzer_adv, ethernet_cache_server_adv) assign
# the attribute no symbol but a value spelled out field by field, "count, list, TAB, Promiscuous
# Mode, Enabled" -- the very tokens with which ethernet_mac_v2.pr.m DEFINES "Default (Switch)".
# For the models named here, a spelled-out value whose (field, value) pairs equal one symbol's
# definition in the model's own .pr.m is recorded as that symbol; anything else still refuses.
# Only ethernet_mac_v2 for now: tr_pkt_analyzer_adv spells tr_mac_op_v2's out the same way and
# stays refused until someone takes that model's turn.
SPELLED_OUT = {"ethernet_mac_v2": "ethernet_mac_v2.pr.m"}


def fields_and_symbols(prm_strings):
    """The compound's field names and each symbol's (field, value) pairs, read from a .pr.m's strings.

    After the attribute's name come its default symbol's name, then each symbol as its name,
    "count", "list", TAB and its non-default (field, value) pairs; then the attribute's description
    and the row's own declaration, in which each field's name follows TAB TAB (the first) or "Z"
    (the others) and "Z Z" ends the row."""
    s = prm_strings
    a = s.index(ATTR)
    fields, i = [], None
    for j in range(a, len(s) - 1):
        if s[j] == "\t" and s[j + 1] == "\t":
            i = j + 2
            break
    if i is None:
        raise ValueError("no row declaration after the attribute")
    fields.append(s[i])
    for j in range(i, len(s) - 1):
        if s[j] == "Z":
            if s[j + 1] == "Z":
                break
            fields.append(s[j + 1])
    symbols = {}
    for j in range(a, i):
        if s[j] in SYMBOLS and s[j + 1 : j + 4] == ["count", "list", "\t"]:
            symbols[s[j]] = spelled_pairs(s, j + 4, fields)
    return fields, symbols


def spelled_pairs(s, k, fields):
    pairs = []
    while k + 1 < len(s) and s[k] in fields:
        pairs.append((s[k], s[k + 1]))
        k += 2
    return tuple(sorted(pairs))


def strings(path):
    data = open(path, "rb").read()
    return [m.group().decode("latin-1") for m in re.finditer(rb"[\x20-\x7e\t]+", data)]


def main():
    if not os.path.isdir(STD):
        print(f"nd_mac_parameter_presets: no reference library at {STD}", file=sys.stderr)
        sys.exit(77)
    want = {}  # device -> [module]
    model_of = {}  # (device, module) -> process model
    for doc in sorted(glob.glob(os.path.join(LIB, "*.json"))):
        for nm in json.load(open(doc)).get("node_models", []):
            # by name: the documents list modules in object order since finding K192, and the table
            # is a lookup, not an order
            mods = sorted(m["name"] for m in nm["modules"] if m.get("process_model") in MODELS)
            for m in nm["modules"]:
                if m.get("process_model") in MODELS:
                    model_of[(nm["name"], m["name"])] = m["process_model"]
            if mods:
                want[nm["name"]] = mods
    nd = {os.path.basename(p)[:-5]: p for p in sorted(glob.glob(os.path.join(STD, "**", "*.nd.m"), recursive=True))}
    spelled = {}  # process model -> (fields, {symbol: pairs})
    for model, prm in SPELLED_OUT.items():
        found = sorted(glob.glob(os.path.join(STD, "**", prm), recursive=True))
        if len(found) != 1:
            print(f"nd_mac_parameter_presets: {prm} found {len(found)} times in {STD}", file=sys.stderr)
            sys.exit(1)
        spelled[model] = fields_and_symbols(strings(found[0]))
    rows, problems = [], []
    for dev in sorted(want):
        if dev not in nd:
            problems.append(f"{dev}: no .nd.m in the reference library")
            continue
        s = strings(nd[dev])
        promoted = {}  # module -> node attribute name
        for i, x in enumerate(s):
            if x.endswith("." + ATTR) and i > 0:
                promoted.setdefault(x[: -len(ATTR) - 1], s[i - 1])
        for mod in want[dev]:
            if mod not in promoted:
                problems.append(f"{dev} {mod}: runs one of {MODELS} and the .nd.m promotes no `{mod}.{ATTR}`")
                continue
            name = promoted[mod]
            hits = [s[i + 1] for i, x in enumerate(s[:-1]) if x == name and s[i + 1] in SYMBOLS]
            model = model_of[(dev, mod)]
            if not hits and model in spelled:
                fields, symbols = spelled[model]
                for i, x in enumerate(s[:-4]):
                    if x == name and s[i + 1 : i + 4] == ["count", "list", "\t"]:
                        pairs = spelled_pairs(s, i + 4, fields)
                        hits += [sym for sym, p in symbols.items() if p == pairs]
            if len(set(hits)) != 1:
                problems.append(f"{dev} {mod}: `{name}` is assigned {sorted(set(hits)) or 'nothing recognised'}")
                continue
            rows.append((dev, mod, ATTR, hits[0]))
    text = ("# device\tmodule\tattribute\tpreset  -- written by sim/tools/opnet/census/nd_mac_parameter_presets.py\n"
            "# from the reference's .nd.m files; do not edit by hand.\n"
            + "".join("\t".join(r) + "\n" for r in rows))
    for p in problems:
        print("REFUSED: " + p, file=sys.stderr)
    if "--write" in sys.argv:
        open(OUT, "w").write(text)
    elif "--check" in sys.argv:
        if not os.path.exists(OUT) or open(OUT).read() != text:
            print("nd_mac_parameter_presets: the committed table is not what this run produces", file=sys.stderr)
            sys.exit(1)
    else:
        sys.stdout.write(text)
    by = {}
    for r in rows:
        by[r[3]] = by.get(r[3], 0) + 1
    print(f"nd_mac_parameter_presets: {len(rows)} MACs in {len({r[0] for r in rows})} devices; "
          + ", ".join(f"{v} {k}" for k, v in sorted(by.items())) + f"; {len(problems)} refused", file=sys.stderr)


main()
