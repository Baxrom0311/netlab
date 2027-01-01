#!/usr/bin/env bash
# K154 case 2, visit V3: B (Atlanta Access) of a three-router MPLS chain fails at 45 s and recovers
# at 70 s; one run of 200 s, seed 11, with instrumented copies of two installed MPLS process models
# shadowing the installation's in op_models for the length of the visit. It answers, in one build:
# how many hellos B sends (and when), whether A keeps or drops its hello adjacency to B, and whether
# the LSP through B comes back (re-signalled after 70 s) or not.
# PROVENANCE: ours (2027-01-01). The listing, bounded-run and clean steps are nlnf_capture.sh's
# (../node-link-fail/, ours; run in the VM 2026-12-30/31), with the prefix NLMP, with two changes the
# shadowing conditions (coordinator, 2027-01-01) require: the clean of the shadow's files is the last
# step of the same batch as the run and runs on every path through it (a refused or timed-out run,
# a failed build, all go to :NLMP_CLEAN), and it deletes exact names only.
#
#   nlmp_v3.sh check                   the poller answers, and no op_runsim* is running
#   nlmp_v3.sh base <tag>              read-only listings: op_models with names, sizes and times
#                                      (modlong), op_models names, its directories, op_admin, the
#                                      installation (name, size, write time)
#   nlmp_v3.sh show                    print the batch `run` would submit; touches nothing
#   nlmp_v3.sh run                     the one batch: build, write the two shadows and the network,
#                                      one bounded run, listings after the run, copy the generated
#                                      shadow .pr.c out, then the in-batch clean, then a listing
#   nlmp_v3.sh clean <base> <tag>      anything still new since the base, deleted by exact name
#                                      (NLMP* and the shadow's own names in op_models, \tmp\ in
#                                      op_admin), then op_models (names, sizes, times), op_admin,
#                                      the directories and the installation compared with the base
#
# Conditions (coordinator, 2027-01-01, verbatim in created.txt): only op_models; a base listing
# with names, sizes and times that the post-clean listing must equal exactly; every file the shadow
# produces deleted by exact name, never by wildcard; the clean in the same visit, including when
# the run fails or times out; proof that the shadow ran (an NLMP line in the run's output); the only
# change printf lines with provenance, and the diff against the installed .pr.c in the b-file.
set -u
# DO NOT RUN `run` (added 2027-01-01, after the visit; the only change from the script that ran).
# The visit this script made WROTE INTO THE INSTALLATION: Ema_Model_Write of a process model read with
# Ema_Model_Read, written under the same name, went back to std\mpls, not to op_models, and the
# function block it wrote was empty (Ema_Model_Attr_Set with the pointer Attr_Get had returned).
# ../created.txt has the account; nlmp_restore.sh is the repair. `run` is refused below.
if [ "${1:-}" = run ]; then echo "nlmp_v3.sh run is refused: see the header and ../created.txt"; exit 70; fi
BIN='C:\Program Files\OPNET\14.5.A\sys\pc_intel_win32\bin'
INST='C:\Program Files\OPNET\14.5.A\models'
MOD='C:\Users\Docker\op_models'
ADM='C:\Users\Docker\op_admin'
SUB=${NLMP_SUB:-nlmp3}
SRC="\\\\172.30.0.1\\Data\\export\\$SUB"
HOSTDIR="$HOME/windows_share/export/$SUB"
HERE=$(cd "$(dirname "$0")" && pwd)
DEADLINE=${NLMP_DEADLINE:-600}
NET=NLMP3
DURATION=200
SEED=11
# LDP discovery is off unless its start time is set (mpls_support.ex.c: default -1, "Do not start");
# the end time is the reference's default, written out. CR-LDP is the example's own setting.
SIM_ATTRS='-"LDP Discovery Start Time" 1 -"LDP Discovery End Time" 250 -"LSP Signaling Protocol" CR-LDP -"IP Dynamic Routing Protocol" OSPF'
SHADOWS=(mpls_discovery_mgr mpls_ldp_mgr)
# Every name the shadow can produce in op_models, spelled out (condition 3: exact names, never a
# wildcard). The post-run listing shows which of them appeared; anything it shows beyond them is
# deleted by `clean`, by exact name, in the same visit.
shadow_names() {
  local m
  for m in "${SHADOWS[@]}"; do
    printf '%s\n' "$m.pr.m" "$m.pr.c" "$m.pr.o" "$m.pr.i" "$m.pr.lib" "$m.pr.obj" \
      "$m.dev32.i0.pr.obj" "$m.dev32.i0.pr.o" "$m.dev32.i0.pr.i" "$m.dev32.i0.pr.lib" \
      "$m.dev32.i0.pr.pdb" "$m.dev32.i0.pr.dll" "$m.opt32.i0.pr.obj" "$m.opt32.i0.pr.pdb"
  done
}
# The compiler's copies under op_admin\tmp, as earlier probes named them (<model>.pr.tmp.c).
admin_names() { local m; for m in "${SHADOWS[@]}"; do printf '%s\n' "$m.pr.tmp.c"; done; printf '%s\n' NLMPmk.em.tmp.c; }
# The probe's own names, as NLNF's build and run produced them (created.txt of node-link-fail).
own_names() {
  printf '%s\n' NLMPmk.em.c NLMPmk.dev32.i0.em.obj NLMPmk.dev32.i0.em.pdb NLMPmk.dev32.i0.em.x \
    NLMPmk.dev32.i0.em.x.manifest "$NET.nt.m" "$NET.dev32.i0.nt.dll" "$NET.dev32.i0.nt.dll.manifest" \
    "$NET.dev32.i0.nt.exp" "$NET.dev32.i0.nt.lib" "$NET.dev32.i0.nt.pdb" "$NET.run.out" "$NET.ov" "$NET.ot" \
    "$NET.log" "$NET-DES-1.ov" "$NET-DES-1.ot"
}
submit() { local cmd; cmd=$(printf '%s\r\n' "$@"); /home/user/bin/winrun "$cmd" "${TMO:-1800}"; }

# nlnf_capture.sh's bounded(), with every `exit /b 1` turned into `goto NLMP_CLEAN` so that no path
# leaves the shadow in place.
bounded() {
  local tag=$1 dl=$3; shift 3
  printf '%s\n' \
    "set NLB_$tag=0" \
    "set NLBn_$tag=0" \
    "for /f %%c in ('tasklist ^| find /i /c \"op_runsim\"') do set NLBn_$tag=%%c" \
    "if not \"%NLBn_$tag%\"==\"0\" (echo === $tag: REFUSED: %NLBn_$tag% op_runsim* image^(s^) alive before the run & tasklist | find /i \"op_runsim\" & goto NLMP_CLEAN)" \
    "echo === $tag: start %time% deadline $dl s" \
    "start \"\" /b $*" \
    ":NLBw_$tag" \
    "timeout /t 5 /nobreak >nul" \
    "tasklist 2>nul | find /i \"op_runsim\" >nul" \
    "if errorlevel 1 goto NLBd_$tag" \
    "set /a NLB_$tag+=5" \
    "if %NLB_$tag% geq $dl goto NLBk_$tag" \
    "goto NLBw_$tag" \
    ":NLBk_$tag" \
    "taskkill /f /t /im op_runsim.exe /im op_runsim_dev.exe /im op_runsim_opt.exe" \
    "echo === $tag: OVERSHOOT killed after %NLB_$tag% s at %time%" \
    "set NLBk_$tag=0" \
    ":NLBg_$tag" \
    "timeout /t 5 /nobreak >nul" \
    "tasklist 2>nul | find /i \"op_runsim\" >nul" \
    "if errorlevel 1 goto NLBx_$tag" \
    "set /a NLBk_$tag+=5" \
    "if %NLBk_$tag% geq 60 (echo === $tag: STILL ALIVE 60 s after the kill & tasklist | find /i \"op_runsim\" & goto NLMP_CLEAN)" \
    "taskkill /f /t /im op_runsim.exe /im op_runsim_dev.exe /im op_runsim_opt.exe >nul 2>&1" \
    "goto NLBg_$tag" \
    ":NLBx_$tag" \
    "echo === $tag: no op_runsim* image left at %time%" \
    "goto NLBe_$tag" \
    ":NLBd_$tag" \
    "echo === $tag: ENDED by itself, no op_runsim* image left, polled %NLB_$tag% s, at %time%" \
    ":NLBe_$tag"
}

same_inst() {   # <before> <after>: the installation listing, "bytes free" aside, byte-identical
  local b="$HOSTDIR/$1" a="$HOSTDIR/$2"
  if [ ! -s "$b" ] || [ ! -s "$a" ]; then echo "INSTALLATION LISTING MISSING: $1 or $2 - nothing is proven"; return 1; fi
  if cmp -s <(grep -v 'bytes free' "$b") <(grep -v 'bytes free' "$a"); then
    echo "INSTALLATION UNCHANGED: $(grep -c . "$b") listing lines identical"
  else echo "INSTALLATION LISTING DIFFERS:"; diff <(tr -d '\r' <"$b") <(tr -d '\r' <"$a") | head -40; return 1; fi
}

run_bat() {
  local f m
  printf '%s\n' "@echo off" "cd /d \"$MOD\""
  # refuse, touching nothing, if any shadow name is already in op_models
  while IFS= read -r f; do
    printf '%s\n' "if exist \"$MOD\\$f\" (echo === REFUSED: $f is already in op_models, nothing written & goto NLMP_END)"
  done < <(shadow_names)
  printf '%s\n' \
    "dir /s /a-d /t:w \"$INST\" >\"$SRC\\inst_before_run.txt\"" \
    "copy /y \"$SRC\\NLMPmk.em.c\" . >nul" \
    "echo === op_mkema: & \"$BIN\\op_mkema.exe\" -m NLMPmk -num_err 30" \
    "if not exist NLMPmk.dev32.i0.em.x (echo === BUILD FAILED & goto NLMP_CLEAN)" \
    "echo === shadow: & NLMPmk.dev32.i0.em.x shadow" \
    "echo === net: & NLMPmk.dev32.i0.em.x net $NET" \
    "if not exist $NET.nt.m (echo === NO NETWORK & goto NLMP_CLEAN)"
  bounded R op_runsim.exe "$DEADLINE" "\"$BIN\\op_runsim.exe\" -net_name $NET -duration $DURATION -seed $SEED -noprompt $SIM_ATTRS >\"$MOD\\$NET.run.out\" 2>&1"
  printf '%s\n' "echo === $NET output: & type \"$MOD\\$NET.run.out\"" \
    ":NLMP_CLEAN" \
    "echo === listings after the run, before the clean:" \
    "dir /a-d /t:w \"$MOD\" >\"$SRC\\modlong_postrun.txt\"" \
    "dir /b /a-d \"$MOD\" >\"$SRC\\mod_postrun.txt\"" \
    "dir /s /b /a-d \"$ADM\" >\"$SRC\\admin_postrun.txt\" 2>nul" \
    "dir /s /a-d /t:w \"$INST\" >\"$SRC\\inst_after_run.txt\""
  for m in "${SHADOWS[@]}"; do
    printf '%s\n' "if exist \"$MOD\\$m.pr.c\" copy /y \"$MOD\\$m.pr.c\" \"$SRC\\generated_$m.pr.c\" >nul"
  done
  printf '%s\n' "if exist \"$MOD\\$NET.run.out\" copy /y \"$MOD\\$NET.run.out\" \"$SRC\\$NET.run.out\" >nul" \
    "echo === clean, exact names:"
  while IFS= read -r f; do printf '%s\n' "if exist \"$MOD\\$f\" (del /q \"$MOD\\$f\" & echo deleted $f)"; done < <(shadow_names; own_names)
  while IFS= read -r f; do printf '%s\n' "if exist \"$ADM\\tmp\\$f\" (del /q \"$ADM\\tmp\\$f\" & echo deleted tmp\\$f)"; done < <(admin_names)
  printf '%s\n' "dir /a-d /t:w \"$MOD\" >\"$SRC\\modlong_postclean.txt\"" \
    "echo === shadow names left in op_models:"
  for m in "${SHADOWS[@]}"; do printf '%s\n' "dir /b \"$MOD\\$m.*\" 2>nul"; done
  printf '%s\n' ":NLMP_END" "echo NLMP_END"
}

case "${1:-}" in
check)
  /home/user/bin/winrun "echo NL_POLLER_OK" 30 | tr -d '\r'
  submit 'echo === running op_runsim: & tasklist | find /i /c "op_runsim"' 'echo NLMP_CHECK_END' | tr -d '\r' ;;
base)
  t=${2:?tag}; mkdir -p "$HOSTDIR"; chmod 0777 "$HOSTDIR"
  submit "cd /d \"$MOD\"" \
    "dir /a-d /t:w \"$MOD\" >\"$SRC\\modlong_$t.txt\"" \
    "dir /b /a-d \"$MOD\" >\"$SRC\\mod_$t.txt\"" \
    "dir /b /ad \"$MOD\" >\"$SRC\\moddirs_$t.txt\"" \
    "dir /s /b /a-d \"$ADM\" >\"$SRC\\admin_$t.txt\" 2>nul" \
    "dir /s /a-d /t:w \"$INST\" >\"$SRC\\inst_$t.txt\"" \
    "(for /d %%d in (NLMP*) do (echo [%%d] & dir /b /a-d \"%%d\")) >\"$SRC\\tree_$t.txt\" 2>nul" \
    "echo === NLMP and shadow names: & dir /b NLMP* mpls_discovery_mgr.* mpls_ldp_mgr.* 2>nul" \
    "echo NLMP_BASE_END" | tr -d '\r' ;;
show)
  run_bat ;;
run)
  python3 -I "$HERE/nlmp_shadow_spec.py" em-check || exit 1
  mkdir -p "$HOSTDIR"; chmod 0777 "$HOSTDIR"
  cp "$HERE/NLMPmk.em.c" "$HOSTDIR/"
  run_bat | sed 's/$/\r/' > "$HOSTDIR/NLMPrun.bat"
  TMO=${NLMP_TMO:-2400} submit "copy /y \"$SRC\\NLMPrun.bat\" \"$MOD\\NLMPrun.bat\" >nul & cd /d \"$MOD\" & call NLMPrun.bat" | tr -d '\r' | tee "$HOSTDIR/run.txt"
  echo "=== the probe's lines: $(grep -a -c '^NLMP t=' "$HOSTDIR/run.txt")"
  same_inst inst_before_run.txt inst_after_run.txt
  for m in "${SHADOWS[@]}"; do
    if [ -f "$HOSTDIR/generated_$m.pr.c" ]; then
      diff <(tr -d '\r' < "$HERE/expected/$m.pr.c") <(tr -d '\r' < "$HOSTDIR/generated_$m.pr.c") > "$HOSTDIR/generated_vs_expected_$m.diff"
      echo "generated $m.pr.c vs the spec's: $(grep -c '^[<>]' "$HOSTDIR/generated_vs_expected_$m.diff") differing lines"
    else echo "no generated $m.pr.c was copied out"; fi
  done ;;
clean)
  b=${2:?baseline}; t=${3:?tag}
  "$0" base "$t-pre" >/dev/null
  allowed=$( (shadow_names; printf '%s\n' NLMPrun.bat) | sort -u)
  L=( ); bad=0
  while IFS= read -r f; do [ -z "$f" ] && continue
    ok=0; case "$f" in NLMP*) ok=1 ;; esac
    grep -qxF "$f" <<<"$allowed" && ok=1
    if [ $ok = 1 ]; then L+=( "if exist \"$MOD\\$f\" del /q \"$MOD\\$f\"" ); else echo "REFUSED (op_models, not ours): $f"; bad=1; fi
  done < <(LC_ALL=C comm -13 <(tr -d '\r' <"$HOSTDIR/mod_$b.txt" | LC_ALL=C sort) <(tr -d '\r' <"$HOSTDIR/mod_$t-pre.txt" | LC_ALL=C sort))
  while IFS= read -r f; do [ -z "$f" ] && continue
    case "$f" in 'C:\Users\Docker\op_admin\tmp\'*) L+=( "if exist \"$f\" del /q \"$f\"" );; *) echo "REFUSED (op_admin, not in tmp): $f"; bad=1;; esac
  done < <(LC_ALL=C comm -13 <(tr -d '\r' <"$HOSTDIR/admin_$b.txt" | LC_ALL=C sort) <(tr -d '\r' <"$HOSTDIR/admin_$t-pre.txt" | LC_ALL=C sort))
  while IFS= read -r d; do [ -z "$d" ] && continue
    case "$d" in NLMP*) ;; *) echo "REFUSED (op_models directory, not ours): $d"; bad=1; continue ;; esac
    while IFS= read -r f; do
      [[ "$f" =~ ^[A-Za-z0-9_.-]+$ ]] || { echo "REFUSED (inside $d): $f"; bad=1; continue; }
      L+=( "if exist \"$MOD\\$d\\$f\" del /q \"$MOD\\$d\\$f\"" )
    done < <(tr -d '\r' <"$HOSTDIR/tree_$t-pre.txt" | awk -v d="[$d]" '{sub(/[ \t]+$/, "")} /^\[/{on=($0==d); next} on && NF')
    L+=( "if exist \"$MOD\\$d\" rmdir \"$MOD\\$d\"" )
  done < <(LC_ALL=C comm -13 <(tr -d '\r' <"$HOSTDIR/moddirs_$b.txt" | LC_ALL=C sort) <(tr -d '\r' <"$HOSTDIR/moddirs_$t-pre.txt" | LC_ALL=C sort))
  [ $bad = 1 ] && { echo "nothing deleted"; exit 1; }
  L+=( "echo NLMP_CLEAN_END" ); printf '%s\r\n' "${L[@]}" > "$HOSTDIR/clean_$t.bat"
  echo "deleting $(grep -c '^if exist' "$HOSTDIR/clean_$t.bat") names, each spelled out ($HOSTDIR/clean_$t.bat)"
  submit "${L[@]}" | tr -d '\r'
  "$0" base "$t-post" >/dev/null
  for k in mod admin moddirs; do echo "$k: $(diff <(tr -d '\r' <"$HOSTDIR/${k}_$b.txt" | LC_ALL=C sort) <(tr -d '\r' <"$HOSTDIR/${k}_$t-post.txt" | LC_ALL=C sort) | grep -c '^[<>]') differing from baseline"; done
  echo "modlong: $(diff <(tr -d '\r' <"$HOSTDIR/modlong_$b.txt" | grep -v 'bytes free\|File(s)') <(tr -d '\r' <"$HOSTDIR/modlong_$t-post.txt" | grep -v 'bytes free\|File(s)') | grep -c '^[<>]') differing lines (names, sizes, times)"
  echo "inst: $(diff <(tr -d '\r' <"$HOSTDIR/inst_$b.txt" | grep -v 'bytes free') <(tr -d '\r' <"$HOSTDIR/inst_$t-post.txt" | grep -v 'bytes free') | wc -l) differing lines" ;;
*) echo "usage: see the header of $0"; exit 64 ;;
esac
