#!/bin/bash
# make_copies.sh - writes the ten private copies the capture compiles, next to this script's
# caller, from the recovered reference sources.
#
# PROVENANCE: this script is ours (2026-12-23). What it WRITES is the reference's: nine WLAN
# pipeline stages and the WLAN support file of OPNET Modeler 14.5.A, each with a four-line header
# saying so. They are not kept in this repository; this script is how to get them again.
#
# Why copies at all: no WLAN model of the installation had ever been compiled, and compiling one
# where it lies writes its object file into the installation. A pipeline stage's entry point is
# named after its file, so a stage under a private name needs that one identifier renamed and
# nothing else; the support file needs nothing renamed and is copied byte for byte.
#
# usage: make_copies.sh <output directory>
set -eu
OUT=${1:?output directory}
STAGES_DIR=${NLWD_STAGE_SOURCES:-$HOME/opnet_std/pipeline_stages}
SUPPORT=${NLWD_SUPPORT_SOURCE:-$HOME/opnet_std/std/wireless_lan/wlan_support.ex.c}
mkdir -p "$OUT"
for s in rxgroup txdel chanmatch propdel power inoise ber error ecc; do
  src="$STAGES_DIR/wlan_$s.ps.c"
  n=$(grep -o "wlan_$s" "$src" | wc -l)
  {
    printf '/* NLWD%s.ps.c - PROVENANCE: OPNET Modeler 14.5.A models\\std\\wireless_lan\\wlan_%s.ps.c, copied\n' "$s" "$s"
    printf '   for the netlab case wlan-dcf-two-station with ONE change: every occurrence of the identifier\n'
    printf '   prefix wlan_%s is NLWD%s (%d occurrences), because a pipeline stage'"'"'s entry point is named\n' "$s" "$s" "$n"
    printf '   after its file and a private file name keeps the compiler'"'"'s output out of the installation. */\n'
    sed "s/wlan_$s/NLWD$s/g" "$src"
  } > "$OUT/NLWD$s.ps.c"
  printf 'NLWD%s.ps.c  %d occurrence(s) renamed\n' "$s" "$n"
done
cp "$SUPPORT" "$OUT/NLWDsup.ex.c"
printf 'NLWDsup.ex.c  byte for byte\n'
