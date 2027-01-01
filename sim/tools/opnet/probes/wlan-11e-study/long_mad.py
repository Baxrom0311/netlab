#!/usr/bin/env python3
"""The global media access delay of one seed over [180, 720), split at 1 s, ours and the reference's (W64).

    long_mad.py <capture dir of NLVC11s<seed>.ser<i>.txt> <dir of seed-<seed>/ser<i>.txt> <seed>

Series 4 is `Wireless Lan.Media Access Delay (sec)`, global (reduce11e.py's LABELS). It prints, for
each side, the number of samples, their mean, the number over 1 s and their sum, the mean of the
rest, the longest sample and the 10 s bins the samples over 1 s fall in.

PROVENANCE: ours (2027-01-01).
"""
import collections, os, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import reduce11e as R  # noqa: E402

cap, ours, seed = sys.argv[1], sys.argv[2], sys.argv[3]
for name, path in [("reference", os.path.join(cap, f"NLVC11s{seed}.ser4.txt")),
                   ("ours", os.path.join(ours, f"seed-{seed}", "ser4.txt"))]:
    rows = [(t, v) for t, v in R.read_series(path) if 180.0 <= t < 720.0]
    big = [(t, v) for t, v in rows if v > 1.0]
    rest = [v for _, v in rows if v <= 1.0]
    t_max, v_max = max(rows, key=lambda r: r[1])
    bins = sorted(collections.Counter(int(t // 10) * 10 for t, _ in big).items())
    print(f"{name}: {len(rows)} samples, mean {sum(v for _, v in rows) / len(rows):.5f} s; "
          f"{len(big)} over 1 s summing to {sum(v for _, v in big):.0f} s; the rest average "
          f"{sum(rest) / len(rest):.5f} s; longest {v_max:.2f} s at {t_max:.3f} s; over 1 s by 10 s bin {bins}")
