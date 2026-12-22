#!/usr/bin/env python3
"""For each OMSC_PR_POINTER get, the oms_pr_process_discover that precedes it and its node filter (finding K49).

Reads the reference installation's 555 model sources (383 .ex.c, 172 .pr.c) under
~/opnet_std/std (override with NETLAB_OPNET_STD). Comments are stripped and each call's argument
list is taken by balanced parentheses, so a call split over lines counts once. A type or an
attribute type passed through a VARIABLE is not seen: every count here is a lower bound.
Run:  python3 sim/tools/opnet/census/pr_pointer_scope.py
"""
import re,os,sys,collections
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from _sources import ROOT as root, sources, INDEX
srcs = sources()
def strip(t): return re.sub(r'/\*.*?\*/',lambda m:re.sub(r'[^\n]',' ',m.group(0)),t,flags=re.S)
def call(t,m):
    i=m.end(); d=1
    while d and i<len(t):
        d+=(t[i]=='(')-(t[i]==')'); i+=1
    return re.sub(r'\s+',' ',t[m.end():i-1])
for s in srcs:
    t=strip(open(os.path.join(root,s),errors='replace').read())
    discs=[(m.start(),call(t,m)) for m in re.finditer(r'\boms_pr_process_discover\s*\(',t)]
    for m in re.finditer(r'\boms_pr_attr_get\s*\(',t):
        a=call(t,m)
        if not re.search(r'OMSC_PR_(POINTER|ADDRESS)\b',a): continue
        line=t.count('\n',0,m.start())+1
        prev=[d for d in discs if d[0]<m.start()]
        h=a.split(',')[0].strip(); nm=a.split(',')[1].strip()
        if prev:
            d=prev[-1]; dl=t.count('\n',0,d[0])+1
            node='node objid' in d[1]; 
            mnode=re.search(r'"node objid"\s*,\s*OMSC_PR_OBJID\s*,\s*([^,]+)',d[1])
            first=d[1].split(',')[0].strip()
            print('%s:%d\t%s\t%s\t<- disc@%d first=%s node=%s  %s'%(s[2:],line,nm,h[:28],dl,first,mnode.group(1).strip() if mnode else '-', 'subnet' if 'subnet objid' in d[1] else ''))
        else: print('%s:%d\t%s\t%s\t<- NO DISCOVER IN FILE'%(s[2:],line,nm,h[:28]))
