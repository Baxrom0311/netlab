#!/bin/bash
# test_scratch_cost.sh <test binary> <scratch parent dir> <label> [test arguments...]
#
# What one test program costs with its temporary directory in a given place: wall, user and system
# time, the largest size the directory reached, and what the program left in it. Written 2026-12-23
# to answer whether netlab_validate_tests was slow because of what it computes or because of where
# it writes (sim/docs/validation.md section 10). Run it twice, once with a parent on the disk and
# once with /dev/shm, back to back, and compare the wall-to-CPU ratio of the two lines.
#
#   sim/tools/audit/test_scratch_cost.sh build/modules/validate/netlab_validate_tests /dev/shm shm '[collisions]~[e2e]'
#   sim/tools/audit/test_scratch_cost.sh build/modules/validate/netlab_validate_tests "$TMPDIR" disk '[collisions]~[e2e]'
#
# The directory is created under the parent with a name of its own and removed at the end, by that
# exact path. The size is sampled every 0.5 s with du, so a peak shorter than that can be missed;
# the load average and the I/O pressure are single samples taken at the start.
set -u
bin=$1; parent=$2; label=$3; shift 3
dir=$(mktemp -d "$parent/netlab-scratch-cost-XXXXXXXX") || exit 2
peakfile=$(mktemp); timefile=$(mktemp); outfile=$(mktemp)
( peak=0
  while :; do
    k=$(du -sk "$dir" 2>/dev/null | cut -f1)
    if [ "${k:-0}" -gt "$peak" ]; then peak=$k; echo "$peak" > "$peakfile"; fi
    sleep 0.5
  done ) &
sampler=$!
start="load $(cut -d' ' -f1-3 /proc/loadavg)"
[ -r /proc/pressure/io ] && start="$start, io pressure some avg10 $(head -1 /proc/pressure/io | cut -d' ' -f2 | cut -d= -f2) %"
TMPDIR=$dir /usr/bin/time -f "wall %e s, user %U s, system %S s" -o "$timefile" "$bin" "$@" > "$outfile" 2>&1
rc=$?
kill "$sampler" 2>/dev/null; wait "$sampler" 2>/dev/null
echo "$label | $* | exit $rc | $(tail -n 1 "$timefile") | peak $(cat "$peakfile" 2>/dev/null || echo 0) kB | left behind $(du -sk "$dir" | cut -f1) kB in $(find "$dir" -mindepth 1 | wc -l) entries | $start | $(grep -o 'All tests passed.*\|test cases:.*' "$outfile" | tail -n 1)"
rm -rf -- "$dir"
rm -f -- "$peakfile" "$timefile" "$outfile"
exit $rc
