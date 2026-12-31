#!/usr/bin/env python3
"""Every station's AP connectivity, ours against the reference's capture, run by run (W63).

    roamcmp.py <capture dir of NLVC11s<seed>.ser<i>.txt> <dir of seed-<seed>/ser<i>.txt>

For each seed and station it takes the series' changes of value (the BSS joined, -1 while scanning)
on both sides. Where the two sequences of values are the same it bins the time difference of each
change after the first association (exact to 1e-9 s, under 5, 10 and 20.5 ms -- one beacon interval
is 20 ms -- or more), and it lists the station-runs whose sequences differ and the changes more than
one beacon apart. The first loss of BSS 1 is counted on its own.

PROVENANCE: ours (2026-12-31).
"""
import collections, glob, os, re, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import reduce11e as R  # noqa: E402


def runs_ref(d):
    out = {}
    for f in glob.glob(os.path.join(d, "NLVC11s*.ser*.txt")):
        m = re.search(r"NLVC11s(\d+)\.ser(\d+)\.txt$", f)
        out.setdefault(int(m[1]), {})[int(m[2])] = f
    return out


def runs_ours(d):
    return {int(re.search(r"seed-(\d+)$", x)[1]):
            {int(re.search(r"ser(\d+)\.txt$", f)[1]): f for f in glob.glob(os.path.join(x, "ser*.txt"))}
            for x in glob.glob(os.path.join(d, "seed-*"))}


def changes(path):
    seq, last = [], None
    for t, v in R.read_series(path):
        if v != last:
            seq.append((v, t))
            last = v
    return seq


def main(argv):
    ref, ours = runs_ref(argv[1]), runs_ours(argv[2])
    bins, differ, far = collections.Counter(), [], []
    first_exact = first_beacon = first_n = runs = 0
    for seed in sorted(ours):
        for i in sorted(ours[seed]):
            node, stat = R.LABELS[i]
            if stat != "AP connectivity" or "QAP" in node:
                continue
            runs += 1
            a, b = changes(ref[seed][i]), changes(ours[seed][i])
            if [v for v, _ in a] != [v for v, _ in b]:
                differ.append((seed, node, [(v, round(t, 3)) for v, t in a], [(v, round(t, 3)) for v, t in b]))
                continue
            for (va, ta), (vb, tb) in zip(a[1:], b[1:]):
                d = abs(ta - tb)
                bins["exact" if d < 1e-9 else "<5 ms" if d < 0.005 else "<10 ms" if d < 0.01
                     else "<20.5 ms" if d < 0.0205 else ">=20.5 ms"] += 1
                if d >= 0.0205:
                    far.append((seed, node, va, round(ta, 5), round(tb, 5)))
            fa = next(t for v, t in a if v == -1)
            fb = next(t for v, t in b if v == -1)
            first_n += 1
            first_exact += abs(fa - fb) < 1e-9
            first_beacon += abs(fa - fb) < 0.0205
    print(f"station-runs {runs}, the same sequence of values {runs - len(differ)}")
    print("changes, |ours - reference|: " + ", ".join(f"{k} {bins[k]}" for k in
          ["exact", "<5 ms", "<10 ms", "<20.5 ms", ">=20.5 ms"]))
    print(f"first loss of BSS 1: exact {first_exact}, within one beacon {first_beacon}, of {first_n}")
    for f in far:
        print("more than a beacon apart: seed %d %s value %g reference %.5f ours %.5f" % f)
    for d in differ:
        print("different sequence: seed %d %s\n  reference %s\n  ours      %s" % d)


if __name__ == "__main__":
    main(sys.argv)
