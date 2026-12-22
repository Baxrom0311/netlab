#!/usr/bin/env python3
"""(object, direction, type) patterns of op_topo_assoc on transceivers and links (finding K43).

Reads the reference installation's 555 model sources (383 .ex.c, 172 .pr.c) under
~/opnet_std/std (override with NETLAB_OPNET_STD). Comments are stripped and each call's argument
list is taken by balanced parentheses, so a call split over lines counts once. A type or an
attribute type passed through a VARIABLE is not seen: every count here is a lower bound.
Run:  python3 sim/tools/opnet/census/topo_patterns.py
"""
import re,sys,os,collections
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from _sources import ROOT as root, sources, INDEX
srcs = sources()
def strip(t):
    t=re.sub(r'/\*.*?\*/',' ',t,flags=re.S); return re.sub(r'//[^\n]*',' ',t)
def cls(a):
    a=a.lower()
    for k,p in [('LINK',r'link|lnk|line|\blk'),('RXCH',r'rx_?ch|rxch'),('TXCH',r'tx_?ch|txch'),('RX',r'rx|recv|rcv|receiver'),('TX',r'tx|xmit|xmt|trans'),('NODE',r'node'),('MOD',r'mod|mac|self|my_objid|own|proc|objid')]:
        if re.search(p,a): return k
    return '?'
c=collections.Counter(); ex={}
for s in srcs:
    t=strip(open(os.path.join(root,s),errors='replace').read())
    for m in re.finditer(r'\bop_topo_assoc(_count)?\s*\(\s*([^,]+),\s*(OPC_TOPO_ASSOC_\w+)\s*,\s*(OPC_OBJM?TYPE_\w+)',t):
        k=(cls(m.group(2)),m.group(3)[15:],m.group(4)[4:])
        c[k]+=1; ex.setdefault(k,(s,t.count('\n',0,m.start())+1,m.group(2).strip()))
for k,v in sorted(c.items(),key=lambda kv:(kv[0][0],-kv[1])):
    if k[0] in('LINK','RX','TX','RXCH','TXCH') or re.search('PTTX|PTRX|LINK|LK|XMIT|RECV',k[2]):
        print('%3d %-5s %-8s %-22s e.g. %s:%d (%s)'%(v,k[0],k[1],k[2],ex[k][0],ex[k][1],ex[k][2]))
