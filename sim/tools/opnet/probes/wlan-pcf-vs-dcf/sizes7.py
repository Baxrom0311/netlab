#!/usr/bin/env python3
# sizes7.py <directory of NLVC7s<seed>.ser<N>.txt> - the packet sizes of cap7.sh's capture, window
# [10 s, 60 s): per seed and per node, from each node's `Wireless Lan.Load (bits/sec)` (a packet's
# bits, then a zero), against the declared mean E[floor X] of `exponential (92)`; and the sources'
# global `Traffic Source.Traffic Sent (bits)` against the MAC's global load. Finding K212.
# PROVENANCE: ours (2027-01-01).
import sys,glob,math,re,statistics as st
H=sys.argv[1]
NODES=["PCF_wkstn 1","PCF_wkstn 2","DCF_wkstn 3","DCF_wkstn 4","PCF_wkstn 5","PCF_wkstn 6","PCF_wkstn 7","PCF_wkstn 8","AP"]
def series(f):
    out=[]; on=False
    for l in open(f,encoding='latin1'):
        if l.startswith('Sim time'): on=True; continue
        if on:
            p=l.rstrip('\n').split('\t')
            if len(p)<2 or p[1]=='Vector end': break
            try: out.append((float(p[0]),float(p[1])))
            except ValueError: pass
    return out
def pk(ser):  # value-then-0 vectors: packets = nonzero + extra zeros/2
    v=[x for t,x in ser if 10<=t<60]; nz=sum(1 for x in v if x>0); z=len(v)-nz
    return nz+(z-nz)/2, sum(v)
seeds=sorted({int(re.search(r'NLVC7s(\d+)\.ser',f)[1]) for f in glob.glob(H+'/NLVC7s*.ser32.txt')})
NOM=1/(math.exp(1/92)-1)
G=[];N={n:[] for n in NODES};S=[]
for s in seeds:
    n_,b=pk(series(f'{H}/NLVC7s{s}.ser1.txt')); G.append((n_,b))
    for i,n in enumerate(NODES): N[n].append(pk(series(f'{H}/NLVC7s{s}.ser{22+i}.txt')))
    bits=[x for t,x in series(f'{H}/NLVC7s{s}.ser31.txt') if 10<=t<60]; S.append((len(bits),sum(bits),sum(1 for x in bits if x==0)))
def rep(name,L):
    m=[b/n/8 for n,b in L]; r=[n/50 for n,b in L]
    tot_n=sum(n for n,b in L); tot_b=sum(b for n,b in L)
    se=st.stdev(m)/len(m)**.5
    print(f'{name:12s} mean size {tot_b/tot_n/8:8.4f} B ({(tot_b/tot_n/8/NOM-1)*100:+.2f} %, {(st.mean(m)-NOM)/se:+.2f} SE, {sum(x>NOM for x in m)}/{len(m)} above)  rate {st.mean(r):.3f}/s')
print('seeds',len(seeds),seeds)
rep('global/9',[(n/9,b/9) for n,b in G])
for n in NODES: rep(n,N[n])
ns=sum(x[0] for x in S); bs=sum(x[1] for x in S)
print(f'sources (Traffic Sent bits): packets {ns} mean {bs/ns/8:.4f} B zero-size {sum(x[2] for x in S)/ns:.5f};  MAC global load packets {sum(n for n,b in G):.0f} bits {sum(b for n,b in G):.0f} vs source bits {bs:.0f}')
print(f'global load bit/s {sum(b for n,b in G)/len(G)/50:.1f}  nominal {9*50*8*NOM:.1f}')
