#!/usr/bin/env python3
# sizes5.py <staging directory of the capture of 2026-12-24> - the packet sizes of that capture, read
# off the global `Wireless LAN.Load (bits/sec)` vector (a packet's bits, then a zero), window
# [10 s, 60 s), against the declared mean E[floor X] of `exponential (92)`. Finding K212.
# PROVENANCE: ours (2027-01-01).
import sys,glob,math
R=[]
for f in sorted(glob.glob(sys.argv[1]+'/seed-*.txt')):
    on=False; nz=0; z=0; bits=0.0
    for l in open(f,encoding='latin1'):
        if l.startswith('Statistic\tWireless LAN.Load (bits/sec)'): on='hdr'; continue
        if on=='hdr' and l.startswith('Sim time'): on=True; continue
        if on is True:
            p=l.rstrip('\n').split('\t')
            if len(p)<2 or p[1]=='Vector end': break
            try: t=float(p[0]); x=float(p[1])
            except ValueError: continue
            if not (10<=t<60): continue
            if x>0: nz+=1; bits+=x
            else: z+=1
    pk=nz+(z-nz)/2; R.append((f.split('-')[-1][:-4],nz,z,pk,bits))
T=lambda i: sum(r[i] for r in R)
nz,z,pk,bits=T(1),T(2),T(3),T(4)
print('window [10,60) 20 runs: nonzero %d zeros %d -> packets %.0f, zero-size fraction %.5f (expected %.5f)'%(nz,z,pk,(pk-nz)/pk,1-math.exp(-1/92)))
print('packets per node per s %.4f (nominal 50)'%(pk/20/50/9))
print('mean bits per packet incl zero-size %.3f, bytes %.4f (nominal E[floor X] %.4f)'%(bits/pk,bits/pk/8,1/(math.exp(1/92)-1)))
print('load bit/s %.1f (nominal %.1f) -> %+.3f%%'%(bits/20/50,9*50*8/(math.exp(1/92)-1),(bits/20/50/(9*50*8/(math.exp(1/92)-1))-1)*100))
rb=[r[4]/r[3]/8 for r in R]; rr=[r[3]/50/9 for r in R]
import statistics as st
print('per-run mean bytes sd %.3f se %.3f; per-run rate sd %.4f se %.4f'%(st.stdev(rb),st.stdev(rb)/20**.5,st.stdev(rr),st.stdev(rr)/20**.5))
print('size: (%.4f-91.5009)/se = %.2f ; rate: (%.4f-50)/se = %.2f'%(st.mean(rb),(st.mean(rb)-91.5009)/(st.stdev(rb)/20**.5),st.mean(rr),(st.mean(rr)-50)/(st.stdev(rr)/20**.5)))
