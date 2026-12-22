#!/usr/bin/env python3
"""Library devices that name a process model making such an op_topo_* call (finding K43).

Reads the reference installation's 555 model sources (383 .ex.c, 172 .pr.c) under
~/opnet_std/std (override with NETLAB_OPNET_STD). Comments are stripped and each call's argument
list is taken by balanced parentheses, so a call split over lines counts once. A type or an
attribute type passed through a VARIABLE is not seen: every count here is a lower bound.
Run:  python3 sim/tools/opnet/census/topo_devices.py
"""
import re,sys,os,collections,csv
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from _sources import ROOT as root, sources, INDEX
srcs = sources()
idx=INDEX
FUN='op_topo_assoc|op_topo_assoc_count|op_topo_connect|op_topo_connect_count|op_topo_child|op_topo_child_count|op_topo_object|op_topo_object_count'
TY=re.compile(r'OPC_OBJTYPE_(PTTX|PTRX|PTTXCH|PTRXCH|LKSIMP|LKDUP)\b|OPC_OBJMTYPE_(XMIT|RECV|LINK)\b')
KW={'if','while','for','switch','return','sizeof','else','do'}
def strip(t):
    t=re.sub(r'/\*.*?\*/',' ',t,flags=re.S); t=re.sub(r'//[^\n]*',' ',t)
    return re.sub(r'"(\\.|[^"\\\n])*"','""',t)
defs=collections.defaultdict(list)   # fname -> [(file, direct, callees)]
filefuncs=collections.defaultdict(list)
def direct(body):
    for m in re.finditer(r'\b('+FUN+r')\s*\(',body):
        i=m.end(); d=1
        while d and i<len(body):
            d+=(body[i]=='(')-(body[i]==')'); i+=1
        if TY.search(body[m.end():i-1]): return True
    return False
for s in srcs:
    t=strip(open(os.path.join(root,s),errors='replace').read())
    # top-level function bodies: track brace depth
    depth=0; i=0; n=len(t); start=None; last_top=0
    while i<n:
        c=t[i]
        if c=='{':
            if depth==0:
                start=i; head=t[last_top:i]
            depth+=1
        elif c=='}':
            depth-=1
            if depth==0 and start is not None:
                body=t[start:i+1]
                m=re.search(r'([A-Za-z_]\w*)\s*\([^;{}]*\)\s*(?:[A-Za-z_][^;{}]*;\s*)*$',head)  # K&R tolerant
                if m and m.group(1) not in KW:
                    name=m.group(1)
                    callees=set(re.findall(r'\b([A-Za-z_]\w*)\s*\(',body))-KW
                    rec=(s,direct(body),callees); defs[name].append(rec); filefuncs[s].append((name,rec))
                last_top=i+1; start=None
        elif c==';' and depth==0: last_top=i+1
        i+=1
# closure
reach={}
def reaches(name,seen):
    if name in reach: return reach[name]
    if name in seen or name not in defs: return False
    seen.add(name)
    r=any(d for _,d,_ in defs[name]) or any(reaches(c,seen) for _,_,cs in defs[name] for c in cs)
    reach[name]=r; return r
sys.setrecursionlimit(100000)
# iterate to fixpoint (cycle-safe)
R={n for n,v in defs.items() if any(d for _,d,_ in v)}
ch=True
while ch:
    ch=False
    for n,v in defs.items():
        if n in R: continue
        if any(c in R for _,_,cs in v for c in cs): R.add(n); ch=True
prc={os.path.basename(s)[:-5]:s for s in srcs if s.endswith('.pr.c')}
direct_models={m for m,s in prc.items() if any(rec[1] for _,rec in filefuncs[s])}
trans_models={m for m,s in prc.items() if any(rec[1] or any(c in R for c in rec[2]) for _,rec in filefuncs[s])}
print('functions parsed',sum(len(v) for v in defs.values()),'direct-call functions',sum(1 for n,v in defs.items() if any(d for _,d,_ in v)),'reaching functions',len(R))
print('.pr.c models: total',len(prc),'direct',len(direct_models),'transitive',len(trans_models))
rows=list(csv.reader(open(idx),delimiter='\t'))[1:]
tot=len(rows); named=set(); 
dd=dt=0; nosrc=0; has_tr=0; cnt=collections.Counter(); cntd=collections.Counter()
for r in rows:
    pms=[p for p in r[13].split(',') if p] if len(r)>13 else []
    named|=set(pms)
    tx=int(r[5])+int(r[6])
    if tx: has_tr+=1
    a=[p for p in pms if p in direct_models]; b=[p for p in pms if p in trans_models]
    dd+=bool(a); dt+=bool(b)
    for p in b: cnt[p]+=1
    for p in a: cntd[p]+=1
print('devices',tot,'with >=1 transceiver',has_tr)
print('distinct models named',len(named),'with a .pr.c',len(named&set(prc)),'without',len(named-set(prc)))
print('devices naming a DIRECT-calling model',dd)
print('devices naming a model that statically REACHES such a call',dt)
print('direct models by device count:',sorted(cntd.items(),key=lambda x:-x[1]))
print('transitive models by device count:',sorted(cnt.items(),key=lambda x:-x[1]))
print('direct models not named by any device:',sorted(direct_models-named))
