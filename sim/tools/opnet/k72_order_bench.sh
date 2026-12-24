#!/usr/bin/env bash
# The cost of each event order (finding K72), on the kernel benchmark.
#
# PROVENANCE: ours.
#   cmake -S sim -B build-rel -G Ninja -DCMAKE_BUILD_TYPE=Release -DNETLAB_SANITIZE=OFF
#   ninja -C build-rel netlab_kernel_bench
#   sim/tools/opnet/k72_order_bench.sh build-rel/modules/kernel/netlab_kernel_bench [runs=5]
#
# For each of the scenarios `raw` (empty handlers: nothing but the kernel) and `work`, with one
# queue (-p 1) and with the benchmark's 64 partitions, runs source, bounded and lineage in turn,
# `runs` times over, interleaved so that drift in load falls on all three alike. Prints every
# run's events/sec at 1 and at 8 threads, then the median per cell and its ratio to source.
# The load average and the CPU package temperature are printed before each round: a figure from
# this script means nothing without them.
set -euo pipefail
bench=${1:?path to netlab_kernel_bench}
runs=${2:-5}
tmp=$(mktemp -d "${TMPDIR:-/tmp}/k72bench.XXXXXX")
trap 'rm -rf "$tmp"' EXIT
temp() {  # the CPU package, in degrees C
    for d in /sys/class/hwmon/hwmon*; do
        [ "$(cat "$d/name" 2>/dev/null)" = coretemp ] && echo $(($(cat "$d/temp1_input") / 1000)) && return
    done
    echo unknown
}
for r in $(seq 1 "$runs"); do
    echo "# round $r: load $(cut -d' ' -f1-3 /proc/loadavg), CPU package $(temp) C"
    for sc in raw work; do
        for p in 1 64; do
            for o in source bounded lineage; do
                "$bench" -p "$p" -o "$o" "$sc" > "$tmp/out"
                e1=$(awk '$1==1 && NF>=8 {print $4}' "$tmp/out")
                e8=$(awk '$1==8 && NF>=8 {print $4}' "$tmp/out")
                h=$(awk '$1==1 && NF>=8 {print $8}' "$tmp/out")
                bad=$(grep -c 'MISMATCH\|ERRORS' "$tmp/out" || true)
                echo "run $sc p=$p $o t1=$e1 t8=$e8 hash=$h mismatches=$bad"
                echo "$sc $p $o $e1 $e8" >> "$tmp/all"
            done
        done
    done
done
python3 -I - "$tmp/all" <<'PY'
import statistics, sys
cells = {}
for line in open(sys.argv[1]):
    sc, p, o, e1, e8 = line.split()
    cells.setdefault((sc, p, o), []).append((float(e1), float(e8)))
print("\nmedian events/sec (ratio to source)")
for (sc, p, o), v in sorted(cells.items(), key=lambda kv: (kv[0][0], int(kv[0][1]), ["source", "bounded", "lineage"].index(kv[0][2]))):
    m1 = statistics.median(x[0] for x in v)
    m8 = statistics.median(x[1] for x in v)
    b = cells[(sc, p, "source")]
    b1 = statistics.median(x[0] for x in b)
    b8 = statistics.median(x[1] for x in b)
    print(f"{sc:5} p={p:>2} {o:8} 1 thread {m1:12.0f} ({m1 / b1:.3f})   8 threads {m8:12.0f} ({m8 / b8:.3f})   n={len(v)}")
PY
