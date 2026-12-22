#!/usr/bin/env python3
"""Every OMSC_PR_POINTER / OMSC_PR_ADDRESS triple in oms_pr_attr_set / _get / _process_discover (finding K49).

Reads the reference installation's 555 model sources (383 .ex.c, 172 .pr.c) under
~/opnet_std/std (override with NETLAB_OPNET_STD). Comments are stripped and each call's argument
list is taken by balanced parentheses, so a call split over lines counts once. A type or an
attribute type passed through a VARIABLE is not seen: every count here is a lower bound.
Run:  python3 sim/tools/opnet/census/pr_pointer_triples.py
"""
import re,os,collections,sys
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from _sources import ROOT as root, sources, INDEX
srcs = sources()
def strip(t):
    t=re.sub(r'/\*.*?\*/',lambda m:re.sub(r'[^\n]',' ',m.group(0)),t,flags=re.S); return t
def split(a):
    out=[];d=0;cur='';q=False
    for c in a:
        if c=='"' : q=not q
        if not q:
            if c in '([': d+=1
            if c in ')]': d-=1
            if c==',' and d==0: out.append(cur.strip()); cur=''; continue
        cur+=c
    out.append(cur.strip()); return out
rows=[]; other=collections.Counter()
for s in srcs:
    raw=open(os.path.join(root,s),errors='replace').read(); t=strip(raw)
    n_occ=len(re.findall(r'OMSC_PR_(POINTER|ADDRESS)\b',t))
    seen=0
    for m in re.finditer(r'\b(oms_pr_attr_set|oms_pr_attr_get|oms_pr_process_discover)\s*\(',t):
        i=m.end(); d=1
        while d and i<len(t):
            d+=(t[i]=='(')-(t[i]==')'); i+=1
        a=t[m.end():i-1]
        if not re.search(r'OMSC_PR_(POINTER|ADDRESS)\b',a): continue
        args=split(a); line=t.count('\n',0,m.start())+1; f=m.group(1)
        for k,x in enumerate(args):
            if re.fullmatch(r'OMSC_PR_(POINTER|ADDRESS)',x):
                seen+=1
                rows.append((s,line,f,args[k-1],args[k+1] if k+1<len(args) else '?',args[0]))
    if n_occ!=seen: other[s]=n_occ-seen
kind=collections.Counter(r[2] for r in rows)
print('triples',len(rows),dict(kind),'files',len(set(r[0] for r in rows)))
print('unparsed occurrences (not in a call):',dict(other))
names=collections.defaultdict(lambda:collections.Counter())
for r in rows: names[r[3]][r[2]]+=1
for n,c in sorted(names.items(),key=lambda kv:-sum(kv[1].values())): print('  %-34s set %d get %d disc %d'%(n,c['oms_pr_attr_set'],c['oms_pr_attr_get'],c['oms_pr_process_discover']))
print('---')
for r in rows: print('%s:%d\t%s\t%s\t%s\t[%s]'%(r[0],r[1],r[2][7:],r[3],r[4][:50],r[5][:30]))
