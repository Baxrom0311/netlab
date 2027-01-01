#!/usr/bin/env bash
# visit7.sh - the one approved VM visit for K212 (2027-01-01): base, gen, 20 fresh seeds, clean, post.
# The clean runs whatever happens after gen has started (trap), and the post listing is compared with
# the base. PROVENANCE: ours (2027-01-01).
set -u
HERE=$(cd "$(dirname "$0")" && pwd); C="$HERE/cap7.sh"; H="$HOME/windows_share/export/nlvc7"
SEEDS="7182 8182 8459 452 3536 287 4713 5266 2497 7572 4709 3699 9595 7496 6967 6277 2407 6630 3535 4759"
log() { echo "$(date +%T) $*"; }
log "VISIT START seeds: $SEEDS"
"$C" base b0; log "BASE RC=$?"
for f in mod_b0 moddirs_b0; do
  if tr -d '\r' <"$H/$f.txt" | grep -qi '^NLVC7\|^NLWD'; then log "REFUSED: $f already holds NLVC7/NLWD names"; tr -d '\r' <"$H/$f.txt" | grep -i '^NLVC7\|^NLWD'; exit 3; fi
done
log "base: $(wc -l <"$H/mod_b0.txt") op_models files, $(wc -l <"$H/moddirs_b0.txt") dirs, $(wc -l <"$H/admin_b0.txt") op_admin files, $(wc -l <"$H/inst_b0.txt") installation listing lines"
cleaned=0
do_clean() { [ $cleaned = 1 ] && return; cleaned=1; log "CLEAN"; "$C" clean b0; log "CLEAN RC=$?"; }
trap 'do_clean; log "VISIT END (trap)"' EXIT
"$C" gen > "$H/gen.txt" 2>&1; log "GEN RC=$? end=$(grep -c NLVC7_GEN_END "$H/gen.txt") NLWDMK_OK=$(grep -c NLWDMK_OK "$H/gen.txt") errors=$(grep -c 'DONE, 0 error' "$H/gen.txt")"
if ! grep -q 'NLVCmk: wrote NLVC7.nt.m' "$H/gen.txt" || ! grep -q 'NLVCmk: wrote NLVC7.pb.m' "$H/gen.txt"; then log "GEN FAILED: no NLVC7 network or probe list; no run"; exit 4; fi
"$C" run 60 $SEEDS; log "RUNS RC=$?"
do_clean
log "VISIT END"
