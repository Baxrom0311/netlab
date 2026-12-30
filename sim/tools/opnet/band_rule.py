#!/usr/bin/env python3
"""band_rule.py <opnet.ref> <dir of seed-<n>/measured.tsv>

The band rule of sim/validation/cases/mm1-queue.md, applied to a captured reference file and to
the per-seed files the long gates' `netlab-validate run-seed` tests keep (for wlan-pcf-vs-dcf:
<build>/modules/validate/wlan-pcf-work/wlan-pcf-vs-dcf). For every statistic in the reference file:
the two twenty-run means, each side's per-run sample standard deviation relative to its own mean,
four standard errors of the difference (sd/sqrt(n) per side, added in quadrature) relative to the
reference's mean, that rounded UP to one significant figure (the band), and z, the difference over
one standard error. The reference's per-run values are its `sample` lines.

PROVENANCE: ours (2026-12-30).
"""
import sys, re, math, glob, statistics as st
ref, wd = sys.argv[1], sys.argv[2]
R = {}
for line in open(ref):
    m = re.match(r'sample "([^"]+)" (\d+) (\S+)', line)
    if m: R.setdefault(m[1], {})[int(m[2])] = float(m[3])
O = {}
for f in glob.glob(wd + '/seed-*/measured.tsv'):
    seed = int(re.search(r'seed-(\d+)', f)[1])
    for line in open(f):
        if line.startswith('#'): continue
        k, v = line.rstrip('\n').split('\t')[:2]
        O.setdefault(k, {})[seed] = float(v)
def up1(x):
    e = math.floor(math.log10(x)); m = x / 10**e
    return math.ceil(m - 1e-12) * 10**e
print(f"{'statistic':<64} {'n':>2} {'ours':>11} {'ref':>11} {'diff%':>7} {'sd_o%':>6} {'sd_r%':>6} {'4SE%':>6} {'band':>6} {'z':>6}")
for k in R:
    r = list(R[k].values()); o = list(O.get(k, {}).values())
    mr, mo = st.mean(r), (st.mean(o) if o else float('nan'))
    sr = st.stdev(r); so = st.stdev(o) if len(o) > 1 else float('nan')
    se = math.sqrt(sr**2/len(r) + so**2/max(len(o),1))
    four = 4*se/abs(mr); band = up1(four)
    z = (mo-mr)/se
    print(f"{k:<64} {len(o):>2} {mo:>11.6g} {mr:>11.6g} {100*(mo-mr)/mr:>7.2f} {100*so/mo:>6.2f} {100*sr/mr:>6.2f} {100*four:>6.2f} {band:>6.3g} {z:>6.2f}")
