#!/usr/bin/env python3
"""Rewrite the `ours` column of sim/modules/process/tests/test_instant_order.cpp.

PROVENANCE: ours. The test compares what this kernel runs at each instant of the K72 probe script
with what the reference ran, and pins this kernel's order wherever the two differ. This reads the
output of the hidden case that prints the former and rewrites the pins, so that a change to the
kernel's order is made visible by one command and a diff instead of by hand:

    build/modules/process/netlab_process_tests "[k72-print]" > printed.txt
    python3 -I sim/tools/opnet/k72_pin_order.py sim/modules/process/tests/test_instant_order.cpp printed.txt

It never touches the `reference` column.
"""
import re,sys
src,printed=sys.argv[1],sys.argv[2]
L=open(printed).read().splitlines()
got={}
i=0
while i<len(L):
    if L[i].startswith('E') and i+1<len(L) and L[i+1].startswith('  '):
        got[L[i]]=L[i+1].strip(); i+=2
    else:
        m=re.match(r'begsim (\w+),',L[i])
        if m: got['begsim']=m.group(1)
        i+=1
t=open(src).read()
n=0; same=0
def sub(m):
    global n,same
    name,at,ref=m.group(1),m.group(2),m.group(3)
    g=got[name]; n+=1
    if g==ref: same+=1; o='nullptr'
    else: o='"%s"'%g
    return '    {"%s", %s,\n     "%s", %s},'%(name,at,ref,o)
t=re.sub(r'    \{"([^"]+)", ([0-9.]+),\n     "([^"]*)", (?:nullptr|"[^"]*")\},',sub,t)
t=re.sub(r'const char\* const kBegsimOurs = "[A-J]*";','const char* const kBegsimOurs = "%s";'%got['begsim'],t)
open(src,'w').write(t)
print(n,'shapes,',same,'equal to the reference; begsim',got['begsim'])
