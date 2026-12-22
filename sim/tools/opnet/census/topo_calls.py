#!/usr/bin/env python3
"""op_topo_* calls that name a point transceiver, a channel or a point-to-point link type (finding K43).

Reads the reference installation's 555 model sources (383 .ex.c, 172 .pr.c) under
~/opnet_std/std (override with NETLAB_OPNET_STD). Comments are stripped and each call's argument
list is taken by balanced parentheses, so a call split over lines counts once. A type or an
attribute type passed through a VARIABLE is not seen: every count here is a lower bound.
Run:  python3 sim/tools/opnet/census/topo_calls.py
"""
import re,sys,os,collections
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from _sources import ROOT as root, sources, INDEX
srcs = sources()
FUN=['op_topo_assoc','op_topo_assoc_count','op_topo_connect','op_topo_connect_count','op_topo_child','op_topo_child_count','op_topo_object','op_topo_object_count']
TX=re.compile(r'OPC_OBJTYPE_(PTTX|PTRX|PTTXCH|PTRXCH)\b|OPC_OBJMTYPE_(XMIT|RECV)\b')
LK=re.compile(r'OPC_OBJTYPE_(LKSIMP|LKDUP)\b|OPC_OBJMTYPE_LINK\b')
BR=re.compile(r'OPC_OBJTYPE_(RATX|RARX|RATXCH|RARXCH|BUTX|BURX|BUTXCH|BURXCH|LKBUS|LKTAP|ANT)\b')
def strip(t):
    t=re.sub(r'/\*.*?\*/',' ',t,flags=re.S); return re.sub(r'//[^\n]*',' ',t)
sites=collections.Counter(); files=collections.defaultdict(set); perfile=collections.Counter(); kinds=collections.Counter()
for s in srcs:
    t=strip(open(os.path.join(root,s),errors='replace').read())
    for f in FUN:
        for m in re.finditer(r'\b'+f+r'\s*\(',t):
            i=m.end(); d=1
            while d and i<len(t):
                d+= (t[i]=='(') - (t[i]==')'); i+=1
            a=t[m.end():i-1]
            p2p=bool(TX.search(a) or LK.search(a)); br=bool(BR.search(a))
            sites[(f,'all')]+=1; files[(f,'all')].add(s)
            if p2p:
                sites[(f,'p2p')]+=1; files[(f,'p2p')].add(s); perfile[s]+=1
                for x in set(re.findall(r'OPC_OBJM?TYPE_[A-Z_]+',a)): kinds[(f,x)]+=1
            if br: sites[(f,'busradio')]+=1; files[(f,'busradio')].add(s)
print('%-24s %5s %5s | %5s %5s | %5s %5s'%('function','all','files','p2p','files','bus/ra','files'))
for f in FUN:
    print('%-24s %5d %5d | %5d %5d | %5d %5d'%(f,sites[(f,'all')],len(files[(f,'all')]),sites[(f,'p2p')],len(files[(f,'p2p')]),sites[(f,'busradio')],len(files[(f,'busradio')])))
allp=set().union(*[files[(f,'p2p')] for f in FUN]); allb=set().union(*[files[(f,'busradio')] for f in FUN])
print('total p2p sites',sum(perfile.values()),'in',len(allp),'files; ex.c',sum(x.endswith('.ex.c') for x in allp),'pr.c',sum(x.endswith('.pr.c') for x in allp))
print('bus/radio-only files',len(allb-allp))
for k,v in sorted(kinds.items(),key=lambda kv:-kv[1]): print('  ',v,k[0],k[1])
print('--- files')
for s,n in perfile.most_common(): print('%4d %s'%(n,s))

