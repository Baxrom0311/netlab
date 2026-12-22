#!/usr/bin/env python3
"""Attributes read and written on transceiver, channel and link objects, ranked (finding K43).

Reads the reference installation's 555 model sources (383 .ex.c, 172 .pr.c) under
~/opnet_std/std (override with NETLAB_OPNET_STD). Comments are stripped and each call's argument
list is taken by balanced parentheses, so a call split over lines counts once. A type or an
attribute type passed through a VARIABLE is not seen: every count here is a lower bound.
Run:  python3 sim/tools/opnet/census/topo_attrs.py
"""
import re,sys,os,collections
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from _sources import ROOT as root, sources, INDEX
srcs = sources()
def strip(t):
    t=re.sub(r'/\*.*?\*/',' ',t,flags=re.S); return re.sub(r'//[^\n]*',' ',t)
pat=re.compile(r'\b(op_ima_obj_attr_(?:get|get_\w+|set|set_\w+|exists))\s*\(\s*([^,]+?)\s*,\s*("(?:[^"\\]|\\.)*"|[A-Za-z_]\w*)')
OBJ=re.compile(r'(tx|rx|xmit|xmt|recv|rcv|link|lnk|\blk|_lk|chan|\bch_|_ch\b|ptp|trans|line)',re.I)
tot=collections.Counter(); files=collections.defaultdict(set); args=collections.defaultdict(collections.Counter); allc=0
for s in srcs:
    t=strip(open(os.path.join(root,s),errors='replace').read())
    for m in pat.finditer(t):
        allc+=1
        fn,obj,attr=m.groups()
        if OBJ.search(obj) and attr.startswith('"'):
            k=(attr, 'set' if '_set' in fn else ('exists' if 'exists' in fn else 'get'))
            tot[k]+=1; files[k].add(s); args[k][obj]+=1
print('all op_ima_obj_attr_* sites with parsed first two args:',allc)
for k,v in tot.most_common(45):
    print('%4d %3d files %-6s %-34s %s'%(v,len(files[k]),k[1],k[0],', '.join(a for a,_ in args[k].most_common(4))))
