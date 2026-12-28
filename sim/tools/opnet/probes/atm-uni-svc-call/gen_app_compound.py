#!/usr/bin/env python3
"""Writes the C function NLACmk.em.c uses to build the `ATM Application Parameters` compound.

PROVENANCE: ours (2026-12-24). The tree is ams_traf_gen_v3's declared default, as
sim/modules/refport/src/ref_prm_defaults.inc decodes it from atm/ams_traf_gen_v3.pr.m: every
compound, row and leaf in the file's order, every leaf at its declared default. The only
values that are not the default are the ones a case sets (Call Start Time, Packet Interarrival
Time, Packet Size, Transmission Size and the traffic contract's Category), which the C function
takes as arguments. Each case's own side declares the same defaults and sets the same leaves
(sim/modules/validate/src/case_atm_svc_call.cpp, case_atm_cbr_ubr.cpp), so the two runs are
given one compound. atm-uni-svc-call passes the defaults of the last two, "constant (1)" and
"UBR" (2026-12-25, when atm-cbr-ubr-priority made them arguments).

usage: gen_app_compound.py <ref_prm_defaults.inc>   (C on stdout, pasted between the markers)
"""
import re
import sys

ARGS = {"Call Start Time": "call_start", "Packet Interarrival Time": "interarrival", "Packet Size": "pksize",
        "Transmission Size": "transmission", "Category": "category"}
ROW = re.compile(r'\{Op::(\w+), (\d+), (nullptr|"[^"]*"), (nullptr|"[^"]*"), (-?\d+), (-?[0-9.e+-]+), nullptr\}')


def entries(text):
    m = re.search(r'NETLAB_PRM_MODEL\("ams_traf_gen_v3".*?\n\)', text, re.S)
    if not m:
        sys.exit("ams_traf_gen_v3 not in the file")
    out = []
    for g in ROW.finditer(m.group(0)):
        op, depth, name, sval, ival, dval = g.groups()
        out.append((op, int(depth), None if name == "nullptr" else name[1:-1],
                    None if sval == "nullptr" else sval[1:-1], int(ival), float(dval)))
    return out


def main():
    es = entries(open(sys.argv[1]).read())
    lines, counter = [], [0]

    def fresh(kind):
        counter[0] += 1
        return "%s%d" % (kind, counter[0])

    # Recursive descent over the flat (depth-ordered) list: a Compound at depth d holds Rows at d+1,
    # a Row holds leaves and Compounds at d+2.
    def compound(i):
        _, d, name, _, count, _ = es[i]
        val = fresh("v")
        lines.append("\t%s = Ema_Object_Create (M, OBJ_ATTR_COMP_VALUE);" % val)
        i += 1
        rows = []
        while i < len(es) and es[i][0] == "Row" and es[i][1] == d + 1:
            row, i = row_at(i)
            rows.append(row)
        if len(rows) != count:
            sys.exit("compound %s: %d rows, declared %d" % (name, len(rows), count))
        lines.append("\tEma_Object_Attr_Set (M, %s, \"count\", COMP_CONTENTS, %d, EMAC_EOL);" % (val, len(rows)))
        for k, r in enumerate(rows):
            lines.append("\tEma_Object_Attr_Set (M, %s, \"list\", COMP_ARRAY_CONTENTS (%d), %s, EMAC_EOL);" % (val, k, r))
        lines.append("\tcheck (\"compound %s\");" % name)
        return val, i

    def row_at(i):
        d = es[i][1]
        obj = fresh("r")
        lines.append("\t%s = Ema_Object_Create (M, OBJ_ATTR_COMP_OBJ);" % obj)
        i += 1
        while i < len(es) and es[i][1] == d + 1:
            op, _, name, sval, ival, dval = es[i]
            if op == "Compound":
                val, i = compound(i)
                leaf(obj, name, "props_compound ()", val)
                continue
            if op == "Str":
                value = ARGS.get(name) or '"%s"' % sval
                leaf(obj, name, "props_string ()", "(char *) " + value if name in ARGS else value)
            elif op == "Int":
                leaf(obj, name, "props_int ()", "(int) %d" % ival)
            elif op == "Dbl":
                leaf(obj, name, "props_double ()", "(double) %r" % dval)
            else:
                sys.exit("unexpected %s %s" % (op, name))
            i += 1
        return obj, i

    def leaf(obj, name, props, value):
        lines.append("\tEma_Object_Prom_Attr_Set (M, %s, \"%s\", %s);" % (obj, name, props))
        lines.append("\tEma_Object_Attr_Set (M, %s, \"%s\", COMP_PROMOTE, EMAC_DISABLED, \"%s\", COMP_CONTENTS, %s, EMAC_EOL);"
                     % (obj, name, name, value))
        lines.append("\tcheck (\"%s\");" % name)
        leaves[0] += 1

    leaves = [0]
    if es[0][0] != "Compound" or es[0][2] != "ATM Application Parameters":
        sys.exit("the first entry is not the compound")
    top, end = compound(0)
    if end != len(es):
        sys.exit("entries left over: %d" % (len(es) - end))
    decls = ", ".join("v%d" % k for k in range(1, counter[0] + 1))
    print("/* ===== begin: written by gen_app_compound.py from ref_prm_defaults.inc - do not edit ===== */")
    print("/* `ATM Application Parameters` of ams_traf_gen_v3: its declared default, %d leaves, with the"
          % leaves[0])
    print("   five arguments in place of their defaults. */")
    print("static EmaT_Object_Id")
    print("app_params (const char* call_start, const char* interarrival, const char* pksize, const char* transmission,")
    print("\tconst char* category)")
    print("\t{")
    names = ["v%d" % k for k in range(1, counter[0] + 1)] + ["r%d" % k for k in range(1, counter[0] + 1)]
    used = [n for n in names if any(re.search(r"\b%s\b" % n, l) for l in lines)]
    print("\tEmaT_Object_Id\t%s;" % ", ".join(used))
    print()
    for l in lines:
        print(l)
    print("\treturn %s;" % top)
    print("\t}")
    print("/* ===== end: gen_app_compound.py ===== */")


if __name__ == "__main__":
    main()
