#!/usr/bin/env python3
"""What the reference sources ask of the object above a node (finding K70).

    python3 -I sim/tools/opnet/census/subnet_asks.py [--sites]

Counted over the 555 sources, comments and strings blanked:

  names-type   a line that names OPC_OBJTYPE_SUBNET_FIX/_MOB/_SAT or OPC_OBJMTYPE_SUBNET
               (a type handed to op_id_from_name / op_topo_object / op_topo_child, or a case label)
  node-parent  op_topo_parent applied to a variable whose name says it is a node, or the result
               assigned to a variable whose name says it is a subnet
  twice        op_topo_parent (op_topo_parent (...)): from a module, the object above its node
  reads-name   a function that takes a parent as above and then reads its "name" attribute --
               applications/gna_sup_lib.ex.c:696-716 climbs until the name is "top"

The name-based rows are lower bounds: a parent kept in a variable called `parent_id` is missed.
"""
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from _sources import ROOT, sources  # noqa: E402

COMMENT = re.compile(r'/\*.*?\*/', re.S)
TYPE = re.compile(r'OPC_OBJM?TYPE_SUBNET(?:_FIX|_MOB|_SAT)?\b')
NODE_PARENT = re.compile(r'op_topo_parent\s*\(\s*[A-Za-z_>.\-]*(?:node|nd)_?(?:obj)?_?id[A-Za-z_]*\s*\)'
                         r'|[A-Za-z_>.\-]*subnet[A-Za-z_]*\s*=\s*op_topo_parent\s*\(')
TWICE = re.compile(r'op_topo_parent\s*\(\s*op_topo_parent\s*\(')
NAME_READ = re.compile(r'op_ima_obj_attr_get(?:_str)?\s*\(\s*([A-Za-z_>.\-]*subnet[A-Za-z_]*)\s*,\s*"name"'
                       r'|op_ima_obj_attr_get(?:_str)?\s*\(\s*op_topo_parent\s*\(\s*op_topo_parent\s*\([^"]*"name"')


def main(argv):
    show = "--sites" in argv
    rows = {"names-type": [], "node-parent": [], "twice": [], "reads-name": []}
    for src in sources():
        with open(os.path.join(ROOT, src), errors="replace") as f:
            text = COMMENT.sub(lambda m: re.sub(r'[^\n]', ' ', m.group(0)), f.read())
        for n, line in enumerate(text.split("\n"), 1):
            if TYPE.search(line):
                rows["names-type"].append((src, n))
            if NODE_PARENT.search(line):
                rows["node-parent"].append((src, n))
            if TWICE.search(line):
                rows["twice"].append((src, n))
            if NAME_READ.search(line):
                rows["reads-name"].append((src, n))
    print("reference sources read: %d" % len(sources()))
    for k, v in rows.items():
        print("  %-12s %3d sites in %2d files" % (k, len(v), len({s for s, _ in v})))
    every = {s for v in rows.values() for s, _ in v}
    print("files with at least one: %d" % len(every))
    if show:
        for k, v in rows.items():
            print("\n-- %s --" % k)
            for s, n in v:
                print("  %s:%d" % (s[2:], n))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
