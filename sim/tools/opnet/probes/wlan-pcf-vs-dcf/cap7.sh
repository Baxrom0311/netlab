#!/usr/bin/env bash
# cap7.sh - a second, independent reference capture of WLAN-PCF_vs_DCF on twenty FRESH seeds, for
# finding K212 (sim/docs/reference-findings.md): is the reference's mean packet size (91.86 bytes in
# the capture of 2026-12-24, nominal 91.50) a draw, or systematic, and in which node does it sit?
#
# PROVENANCE: ours (2027-01-01). cap11e.sh (sim/tools/opnet/probes/wlan-11e-study/) with the network,
# node list, simulation attributes and series changed: the network is NLVC7, a copy of
# WLAN-PCF_vs_DCF whose nine nodes run NLWDsta instead of wlan_station_adv (NLVCmk.em.c `net`), the
# simulation attributes are cap5.sh's (the capture of 2026-12-24), and the series are the 21 of that
# capture plus every node's `Wireless Lan.Load (bits/sec)` and the global `Traffic Source` pair,
# all of which the scenario's own probe list already holds. Nothing else changed.
# NLVCmk.em.c is wlan-11e-study's, unchanged. Run as visit7.sh does: base, gen, run, clean.
# MEASURED 2027-01-01 (one visit, 10:56-11:07 server time): sim/validation/cases/wlan-pcf-vs-dcf.md,
# section 5.2.
#
#   cap7.sh base <tag>          read-only listings of the installation, op_models and op_admin
#   cap7.sh gen                 private copies, op_mkema, NLVC7 and its probe list. NO simulation
#   cap7.sh run <dur> <seed>..  per seed: one bounded run, header, the series, the .ov deleted
#   cap7.sh clean <baseline>    delete by exact name what is not in the <baseline> listings
#
# DRY=1 prints each batch instead of submitting it.
set -u
export LC_ALL=C   # sort and comm must collate alike (2026-12-31: comm warned on the default locale)
BIN='C:\Program Files\OPNET\14.5.A\sys\pc_intel_win32\bin'
INST='C:\Program Files\OPNET\14.5.A\models'
MOD='C:\Users\Docker\op_models'
ADM='C:\Users\Docker\op_admin'
ST='C:\Users\Docker\nlvc7_stage'
SUB=nlvc7
SRC="\\\\172.30.0.1\\Data\\export\\$SUB"
H="$HOME/windows_share/export/$SUB"
HERE=$(cd "$(dirname "$0")" && pwd)
TOOLS=${NL_PROBES:-$HERE/..}
NET=NLVC7
STAGES="rxgroup txdel chanmatch propdel power inoise ber error ecc"
# cap5.sh's simulation attributes (the capture of 2026-12-24), unchanged.
SIMATTRS='-"Closure Method (non-TMM)" "No Occlusion" -"WLAN Transmission Candidacy" "Objects Across Entire Network" -"WLAN Beacon Transmission Count" "Periodic" -"WLAN AP Connectivity Check Interval" 10'
# Series 1-21 are cap5.sh's, in its order; 22-30 every node's MAC load; 31-32 the sources' global pair.
PAT=( "...Wireless LAN.Load (bits/sec)" "...Wireless LAN.Throughput (bits/sec)" "...Wireless LAN.Delay (sec)" "...Wireless LAN.Media Access Delay (sec)" )
for n in "PCF_wkstn 1" "PCF_wkstn 2" "DCF_wkstn 3" "DCF_wkstn 4" "PCF_wkstn 5" "PCF_wkstn 6" "PCF_wkstn 7" "PCF_wkstn 8"; do
  PAT+=( "...Independent BSS.$n.Wireless Lan.Delay (sec)" "...Independent BSS.$n.Wireless Lan.Media Access Delay (sec)" ); done
PAT+=( "...Independent BSS.AP.Wireless Lan.Media Access Delay (sec)" )
for n in "PCF_wkstn 1" "PCF_wkstn 2" "DCF_wkstn 3" "DCF_wkstn 4" "PCF_wkstn 5" "PCF_wkstn 6" "PCF_wkstn 7" "PCF_wkstn 8" "AP"; do
  PAT+=( "...Independent BSS.$n.Wireless Lan.Load (bits/sec)" ); done
PAT+=( "...Traffic Source.Traffic Sent (bits)" "...Traffic Source.Traffic Sent (packets)" )
mkdir -p "$H"
submit() {  # <timeout s> <batch lines...>
  local t=$1; shift
  if [ "${DRY:-0}" = 1 ]; then printf '%s\n' "$@"; return 0; fi
  /home/user/bin/winrun "$(printf '%s\r\n' "$@")" "$t" | tr -d '\r'
}
bounded() {  # <tag> <image> <deadline s> <command line...>: batch lines (rule 12)
  local tag=$1 img=$2 dl=$3; shift 3
  printf '%s\n' \
    "set NLB_$tag=0" "echo === $tag: start %time% deadline $dl s" "start \"\" /b $*" \
    ":NLBw_$tag" "timeout /t 5 /nobreak >nul" \
    "tasklist /fi \"imagename eq $img\" 2>nul | find /i \"$img\" >nul" \
    "if errorlevel 1 goto NLBd_$tag" "set /a NLB_$tag+=5" "if %NLB_$tag% geq $dl goto NLBk_$tag" \
    "goto NLBw_$tag" ":NLBk_$tag" "taskkill /f /im $img" \
    "if /i \"$img\"==\"op_runsim.exe\" taskkill /f /im op_runsim_dev.exe" \
    "if /i \"$img\"==\"op_runsim.exe\" taskkill /f /im op_runsim_opt.exe" \
    "echo === $tag: OVERSHOOT killed after %NLB_$tag% s at %time%" "goto NLBe_$tag" \
    ":NLBd_$tag" "echo === $tag: ENDED by itself, polled %NLB_$tag% s, at %time%" ":NLBe_$tag"
}
case "${1:-}" in
base)
  t=${2:?tag}
  submit 600 "cd /d \"$MOD\"" \
    "dir /b /a-d \"$MOD\" >\"$SRC\\mod_$t.txt\"" "dir /b /ad \"$MOD\" >\"$SRC\\moddirs_$t.txt\"" \
    "dir /s /b /a-d \"$ADM\" >\"$SRC\\admin_$t.txt\" 2>nul" "dir /s /a-d /t:w \"$INST\" >\"$SRC\\inst_$t.txt\"" \
    "echo === NLVC and NLWD names: & dir /b NLVC* NLWD* 2>nul" \
    "echo === simulations running: & tasklist | findstr /i \"op_runsim op_mk NLVC NLWD\"" "echo NLVC7_BASE_END"
  ;;
gen)
  "$TOOLS/wlan-dcf-two-station/make_copies.sh" "$H" >/dev/null
  cp "$TOOLS/wlan-dcf-two-station/NLWDmk.em.c" "$TOOLS/wlan-11e-study/NLVCmk.em.c" "$H"/
  L=( "cd /d \"$MOD\"" "echo === existing NLVC and NLWD files: & dir /b NLVC* NLWD* 2>nul"
      "copy /y \"$SRC\\NLWDmk.em.c\" . >nul" "copy /y \"$SRC\\NLWDsup.ex.c\" . >nul" "copy /y \"$SRC\\NLVCmk.em.c\" . >nul" )
  for s in $STAGES; do L+=( "copy /y \"$SRC\\NLWD$s.ps.c\" . >nul" ); done
  L+=( "echo === identity of the support file: & fc /b NLWDsup.ex.c \"$INST\\std\\wireless_lan\\wlan_support.ex.c\""
       "echo === op_mkema NLWDmk: & \"$BIN\\op_mkema.exe\" -m NLWDmk -num_err 30"
       "echo === NLWD models: & NLWDmk.dev32.i0.em.x NLWD2 10 0.01 1000 0.1"
       "echo === op_mkema NLVCmk: & \"$BIN\\op_mkema.exe\" -m NLVCmk -num_err 30"
       "echo === net: & NLVCmk.dev32.i0.em.x net \"WLAN-PCF_vs_DCF\" $NET 9 wlan_station_adv=NLWDsta"
       "echo === probe: & NLVCmk.dev32.i0.em.x probe \"WLAN-PCF_vs_DCF\" $NET $NET normal"
       "echo === NLVC and NLWD files now: & dir /a-d NLVC* NLWD*" "echo NLVC7_GEN_END" )
  submit 1200 "${L[@]}"
  ;;
run)
  dur=${2:?duration}; shift 2
  for s in "$@"; do
    ov="${NET}s$s"
    L=( "cd /d \"$MOD\"" "tasklist | find /i \"op_runsim\""
        "if not errorlevel 1 echo === REFUSED: an op_runsim image is alive, nothing started& goto NLVC7_SKIP"
        "dir /s /a-d /t:w \"$INST\" >\"$SRC\\inst_before_$ov.txt\"" )
    mapfile -t B < <(bounded R op_runsim.exe 900 "\"$BIN\\op_runsim.exe\" -net_name $NET -duration $dur -seed $s -kernel_type development -probe $NET -ov_file $ov -log_file $ov -noprompt $SIMATTRS >\"$MOD\\$ov.run.out\" 2>&1")
    L+=( "${B[@]}" "echo === run output: & type \"$MOD\\$ov.run.out\""
         "dir /s /a-d /t:w \"$INST\" >\"$SRC\\inst_after_$ov.txt\""
         "\"$BIN\\op_cvov.exe\" -m $ov -vector_header -vector_header_format HOSF#tT-vsmM -output_file_path \"$SRC\\$ov.hdr.txt\""
         "if not exist \"$ST\" mkdir \"$ST\"" )
    i=1
    for p in "${PAT[@]}"; do f="$ov.ser$i.txt"
      L+=( "\"$BIN\\op_cvov.exe\" -m $ov -vector_data -vector_data_format HOS# -output_file_path \"$ST\\$f\" -time_precision 17 -data_precision 17 -vector_patterns \"$p\""
           "if exist \"$ST\\$f\" copy /y \"$ST\\$f\" \"$SRC\\$f\" >nul" "if exist \"$SRC\\$f\" del /q \"$ST\\$f\"" )
      i=$((i+1)); done
    L+=( "dir /b \"$ST\"" "rmdir \"$ST\"" "if exist \"$ST\" echo STAGE DIR STILL THERE"
         "if exist \"$MOD\\$ov.ov\" del /q \"$MOD\\$ov.ov\"" ":NLVC7_SKIP" "echo NLVC7_RUN_END" )
    printf '%s\r\n' "${L[@]}" > "$H/$ov.run.bat"
    submit 1800 "${L[@]}" > "$H/$ov.run.txt"
    if [ "${DRY:-0}" = 1 ]; then cat "$H/$ov.run.txt"; continue; fi
    u=$(cmp -s <(grep -v 'bytes free' "$H/inst_before_$ov.txt") <(grep -v 'bytes free' "$H/inst_after_$ov.txt") && echo UNCHANGED || echo DIFFERS)
    echo "seed $s: $(grep -h '=== R:\|Events\|REFUSED' "$H/$ov.run.txt" | tr -d '\r' | tr '\n' ' ' | cut -c1-200) | installation $u | series files $(ls "$H"/$ov.ser*.txt 2>/dev/null | wc -l) | end $(grep -c NLVC7_RUN_END "$H/$ov.run.txt")"
  done
  ;;
clean)
  b=${2:?baseline tag}; t=clean
  "$0" base "$t-pre" >/dev/null
  newdirs=$(comm -13 <(tr -d '\r' <"$H/moddirs_$b.txt" | sort) <(tr -d '\r' <"$H/moddirs_$t-pre.txt" | sort))
  # First submission (rule 8): only lists, here the contents of each new directory (the runs' log
  # directories, NLVC11s<seed>.olf.dir).
  L=( "cd /d \"$MOD\"" ); bad=0
  while IFS= read -r d; do [ -z "$d" ] && continue
    case "$d" in NLVC*.olf.dir) L+=( "dir /b /a-d \"$MOD\\$d\" >\"$SRC\\olf_$d.txt\"" ) ;; *) echo "REFUSED (directory, no prefix): $d"; bad=1;; esac
  done <<< "$newdirs"
  [ $bad = 1 ] && { echo "nothing deleted"; exit 1; }
  submit 300 "${L[@]}" "echo NLVC7_LIST_END" >/dev/null
  # Second submission: every name, spelled out.
  L=( "cd /d \"$MOD\"" )
  while IFS= read -r f; do [ -z "$f" ] && continue
    case "$f" in NLVC*|NLWD*) L+=( "if exist \"$MOD\\$f\" del /q \"$MOD\\$f\"" );; *) echo "REFUSED (op_models, no prefix): $f"; bad=1;; esac
  done < <(comm -13 <(tr -d '\r' <"$H/mod_$b.txt" | sort) <(tr -d '\r' <"$H/mod_$t-pre.txt" | sort))
  while IFS= read -r f; do [ -z "$f" ] && continue
    case "$f" in 'C:\Users\Docker\op_admin\tmp\'*) L+=( "if exist \"$f\" del /q \"$f\"" );; *) echo "REFUSED (op_admin, not in tmp): $f"; bad=1;; esac
  done < <(comm -13 <(tr -d '\r' <"$H/admin_$b.txt" | sort) <(tr -d '\r' <"$H/admin_$t-pre.txt" | sort))
  while IFS= read -r d; do [ -z "$d" ] && continue
    while IFS= read -r f; do [ -z "$f" ] && continue
      L+=( "if exist \"$MOD\\$d\\$f\" del /q \"$MOD\\$d\\$f\"" ); done < <(tr -d '\r' <"$H/olf_$d.txt")
    L+=( "rmdir \"$MOD\\$d\"" "if exist \"$MOD\\$d\" echo DIRECTORY STILL THERE: $d" )
  done <<< "$newdirs"
  [ $bad = 1 ] && { echo "nothing deleted"; exit 1; }
  L+=( "echo NLVC7_CLEAN_END" ); printf '%s\r\n' "${L[@]}" > "$H/clean.bat"; tr -d '\r' <"$H/clean.bat"
  submit 600 "${L[@]}"
  "$0" base "$t-post" >/dev/null
  for k in mod admin moddirs; do echo "$k: $(diff <(tr -d '\r' <"$H/${k}_$b.txt" | sort) <(tr -d '\r' <"$H/${k}_$t-post.txt" | sort) | grep -c '^[<>]') differing from baseline"; done
  echo "inst: $(diff <(tr -d '\r' <"$H/inst_$b.txt" | grep -v 'bytes free') <(tr -d '\r' <"$H/inst_$t-post.txt" | grep -v 'bytes free') | wc -l) differing lines"
  ;;
*) sed -n '2,20p' "$0"; exit 64 ;;
esac
