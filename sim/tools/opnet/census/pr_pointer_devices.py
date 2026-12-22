#!/usr/bin/env python3
"""What the 48 OMSC_PR_POINTER sets store, and which library devices name a model with a triple
(finding K49). The classification of the stored value is by the spelling of the expression:
`&x` is the address of something the publisher owns, a name containing "handle" is an opaque
handle from a support package, the one function name is a function pointer, the rest are pointers
to heap structures, lists and tables. A lower bound for the reason pr_pointer_triples.py gives.
Run:  python3 sim/tools/opnet/census/pr_pointer_devices.py
"""
import collections, csv, os, subprocess, sys

here = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, here)
from _sources import INDEX

out = subprocess.check_output([sys.executable, os.path.join(here, "pr_pointer_triples.py")], text=True)
rows = [l.rstrip("\n").split("\t") for l in out.splitlines() if "\tattr_" in l]
sets = [r for r in rows if r[1] == "attr_set"]
gets = [r for r in rows if r[1] == "attr_get"]
HANDLES = ("ip_table_handle", "ip_networks_table_handle", "oms_addr_handle", "my_resource_handle", "tcp_dt_handle")


def kind(v):
    if v.startswith("&"):
        return "address of a variable or field the publisher owns"
    if v == "cspf_rte_compute":
        return "function pointer"
    if "handle" in v or v in HANDLES:
        return "handle (opaque pointer from a support package)"
    return "pointer to a heap structure, list or table"


print("sets", len(sets), "gets", len(gets))
for k, v in collections.Counter(kind(r[3]) for r in sets).most_common():
    print("  ", v, k)
base = lambda r: r[0].split(":")[0].split("/")[-1]
fs, fg = collections.Counter(map(base, sets)), collections.Counter(map(base, gets))
print("files with sets", len(fs), "(.pr.c", sum(x.endswith(".pr.c") for x in fs), ")  files with gets", len(fg),
      "(.pr.c", sum(x.endswith(".pr.c") for x in fg), ", .ex.c", sum(x.endswith(".ex.c") for x in fg), ")")
models = collections.Counter(base(r)[:-5] for r in rows if base(r).endswith(".pr.c"))
idx = list(csv.reader(open(INDEX), delimiter="\t"))[1:]
dev, hit_any = collections.Counter(), 0
for r in idx:
    pms = set(p for p in r[13].split(",") if p) if len(r) > 13 else set()
    hit = [m for m in models if m in pms]
    hit_any += bool(hit)
    for m in hit:
        dev[m] += 1
print("process models with a pointer triple:", len(models), "; devices naming at least one:", hit_any, "of", len(idx))
print(sorted(dev.items(), key=lambda x: -x[1]))
print("named by no device:", sorted(m for m in models if m not in dev))
