#!/usr/bin/env python3
"""reduce11e.py - one reduction for both sides of the WLAN-11e_study comparison.

    reduce11e.py ref  <dir> <out.samples>   the reference's exports, <dir>/NLVC11s<seed>.ser<i>.txt
    reduce11e.py ours <dir>                 ours, <dir>/seed-<seed>/ser<i>.txt (netlab_wlan_11e_tests
                                            "[.w11e-seed]"); writes <dir>/seed-<seed>/measured.tsv
    reduce11e.py roam <dir> ref|ours        each station's AP connectivity, run by run

The series are numbered as cap11e.sh's PAT: 1-4 the global Wireless LAN load, throughput, delay and
media access delay; then for each of the eleven nodes, in NODES order, its Wireless Lan load,
throughput, delay and AP connectivity. A series is labelled by its number, not by its hierarchical
name, so the two sides' names cannot make them differ.

The reductions (declared in sim/validation/cases/wlan-11e-study.md, section 6, before the capture):
over each window [10 s, 180 s) and [180 s, 720 s), a load or throughput is the sum of the values in
the window over its length (bits/sec); a delay is the mean of the defined values in the window; for
a station, the AP connectivity gives the time of its first value other than its first defined one
(the first roam) and its last value (the BSS it ends in). "Undefined" values are skipped.

The `ref` mode writes `sample "<key>" <seed> <value>` lines and `ours` writes `<key>\\t<value>`
lines, which are the two inputs of sim/tools/opnet/band_rule.py.

PROVENANCE: ours (2026-12-31).
"""
import glob, math, os, re, sys

NODES = ["QAP with Reversed AC Config", "QAP with Default AC Config", "nQAP", "Voice-1", "Voice-2", "Video-1",
         "Video-2", "Background-1", "Best Effort-1", "Best Effort-2", "Background-2"]
WINDOWS = [(10.0, 180.0), (180.0, 720.0)]
LABELS = {1: ("global", "load"), 2: ("global", "throughput"), 3: ("global", "delay"), 4: ("global", "media access delay")}
for k, n in enumerate(NODES):
    for j, s in enumerate(["load", "throughput", "delay", "AP connectivity"]):
        LABELS[5 + 4 * k + j] = (n, s)


def read_series(path):
    rows, on = [], False
    for line in open(path, encoding="latin1"):
        line = line.rstrip("\r\n")
        if line.startswith("Sim time\t"):
            on = True
            continue
        if not on:
            continue
        t, v = line.split("\t", 1)
        if v == "Vector end":
            break
        if v == "Undefined":
            continue
        rows.append((float(t), float(v)))
    return rows


def reduce_one(i, rows):
    node, stat = LABELS[i]
    out = {}
    if stat == "AP connectivity":
        if node.find("QAP") >= 0 or not rows:
            return out
        first = rows[0][1]
        roam = next((t for t, v in rows if v != first), None)
        if roam is not None:
            out[f"{node} first roam (s)"] = roam
        out[f"{node} last BSS"] = rows[-1][1]
        return out
    for w0, w1 in WINDOWS:
        vs = [v for t, v in rows if w0 <= t < w1]
        key = f"{node} {stat} [{w0:g}, {w1:g})"
        if stat in ("load", "throughput"):
            out[key] = sum(vs) / (w1 - w0)
        elif vs:
            out[key] = sum(vs) / len(vs)
    return out


def reduce_run(files):
    out = {}
    for i, path in files.items():
        out.update(reduce_one(i, read_series(path)))
    return out


def main(argv):
    mode = argv[1]
    if mode == "ref":
        runs = {}
        for f in glob.glob(os.path.join(argv[2], "NLVC11s*.ser*.txt")):
            m = re.search(r"NLVC11s(\d+)\.ser(\d+)\.txt$", f)
            runs.setdefault(int(m[1]), {})[int(m[2])] = f
        with open(argv[3], "w") as o:
            for seed in sorted(runs):
                for k, v in reduce_run(runs[seed]).items():
                    if "last BSS" not in k:
                        o.write(f'sample "{k}" {seed} {v!r}\n')
        print(f"{len(runs)} runs reduced")
    elif mode == "ours":
        n = 0
        for d in sorted(glob.glob(os.path.join(argv[2], "seed-*"))):
            files = {int(re.search(r"ser(\d+)\.txt$", f)[1]): f for f in glob.glob(os.path.join(d, "ser*.txt"))}
            with open(os.path.join(d, "measured.tsv"), "w") as o:
                for k, v in reduce_run(files).items():
                    if "last BSS" not in k:
                        o.write(f"{k}\t{v!r}\n")
            n += 1
        print(f"{n} runs reduced")
    elif mode == "roam":
        side = argv[3]
        if side == "ref":
            runs = {}
            for f in glob.glob(os.path.join(argv[2], "NLVC11s*.ser*.txt")):
                m = re.search(r"NLVC11s(\d+)\.ser(\d+)\.txt$", f)
                runs.setdefault(int(m[1]), {})[int(m[2])] = f
        else:
            runs = {int(re.search(r"seed-(\d+)$", d)[1]):
                    {int(re.search(r"ser(\d+)\.txt$", f)[1]): f for f in glob.glob(os.path.join(d, "ser*.txt"))}
                    for d in glob.glob(os.path.join(argv[2], "seed-*"))}
        for seed in sorted(runs):
            parts = []
            for i, path in sorted(runs[seed].items()):
                node, stat = LABELS[i]
                if stat != "AP connectivity" or node.find("QAP") >= 0:
                    continue
                rows = read_series(path)
                seq, last = [], None
                for t, v in rows:
                    if v != last:
                        seq.append(f"{v:g}@{t:.1f}")
                        last = v
                parts.append(f"{node}: {' '.join(seq)}")
            print(f"seed {seed}: " + " | ".join(parts))
    else:
        print(__doc__)
        return 64
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
