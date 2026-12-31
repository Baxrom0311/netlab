#!/usr/bin/env bash
# Builds and runs the node and link failure probe (NLNF; findings K150, K152, K153, K154) in the
# OPNET VM: five two-node networks, one question set each, six seconds of simulated time. Run in
# the VM on 2026-12-30, twice (created.txt: the first visit's link did not bind; run.txt is the second).
# A third visit (2026-12-31, K154's follow-up) ran the letters d and r alone: run-dr.txt.
# PROVENANCE: ours (2026-12-28). ../unset-attrs/nlua_capture.sh (ours; run in the VM on 2026-12-28)
# with the prefix NLNF, five networks for its seven, a duration of 6 s, a deadline of 300 s, and the
# letters k e l m c.
#
#   nlnf_capture.sh check                    rule 14: the poller answers, and no op_runsim is running
#   nlnf_capture.sh base <tag>               read-only listings: op_models, its directories, op_admin,
#                                            the installation (name, size, write time)
#   nlnf_capture.sh show                     print the batch `run` would submit; touches nothing
#   nlnf_capture.sh run                      op_mkema of NLNFmk, five networks written, five bounded
#                                            runs; the installation listed before and after and compared
#   nlnf_capture.sh clean <baseline tag> <tag>   delete by exact name what is new since the baseline
#
# Everything is created in C:\Users\Docker\op_models and every name starts NLNF. The closure
# (rule 1): the node model NLNF<n>N is the installation's ethernet_station_adv read with
# Ema_Model_Read, every processor and queue given NLNF<n>P (ours, compiled where it is written; no
# child process, no external file) and its failure and recovery interrupts set network wide; its
# transmitter and receiver are the node model's own. The link model NLNF<n>L is ours, made from
# scratch, because the installed 100BaseT does not bind without an IP node (first visit,
# 2026-12-30, run1.txt: 82 unresolved externals from its package list); its four stages, fixed in
# the model, are each compiled in the installation for dev32 (std\links, listing
# ~/windows_share/export/nlnf/inst_b0.txt): dpt_txdel, dpt_propdel, error_zero_err and
# ecc_zero_err. The network's ext fileset names link_delay (compiled, std\links), which
# dpt_propdel calls. The one packet format, ethernet_v2, is a data file. No pipeline stage is copied.
set -u
BIN='C:\Program Files\OPNET\14.5.A\sys\pc_intel_win32\bin'
INST='C:\Program Files\OPNET\14.5.A\models'
MOD='C:\Users\Docker\op_models'
ADM='C:\Users\Docker\op_admin'
SUB=${NLNF_SUB:-nlnf}
SRC="\\\\172.30.0.1\\Data\\export\\$SUB"
HOSTDIR="$HOME/windows_share/export/$SUB"
HERE=$(cd "$(dirname "$0")" && pwd)
DEADLINE=${NLNF_DEADLINE:-300}     # s per run; NLUA's one-node runs ended inside the first 5 s poll,
                                   # these have two stations and a link and print a few hundred lines
MODES=${NLNF_MODES:-k e l m c}   # the third visit (2026-12-31): NLNF_SUB=nlnfd NLNF_MODES="d r"
submit() { local cmd; cmd=$(printf '%s\r\n' "$@"); /home/user/bin/winrun "$cmd" "${TMO:-1800}"; }

# Rule 12: start detached, poll every 5 s, kill at the deadline. op_runsim.exe is only a
# wrapper: the simulation runs in a child, op_runsim_dev.exe or op_runsim_opt.exe, which a kill
# of the wrapper's image leaves running (the figures agent's finding, 2026-12-25: 5.68 GB written
# and a network DLL held for 10 minutes after the wrapper died). So the run must start with no
# op_runsim* image alive, or the batch refuses it and stops; the poll waits for every op_runsim*
# image, not only the wrapper; the kill names all three and their trees, then waits for all to go.
# `find /i "op_runsim"` matches all three names. The second argument is kept for the callers'
# readability and is not used: the images polled and killed are always the three.
bounded() {
  local tag=$1 dl=$3; shift 3
  printf '%s\n' \
    "set NLB_$tag=0" \
    "set NLBn_$tag=0" \
    "for /f %%c in ('tasklist ^| find /i /c \"op_runsim\"') do set NLBn_$tag=%%c" \
    "if not \"%NLBn_$tag%\"==\"0\" (echo === $tag: REFUSED: %NLBn_$tag% op_runsim* image^(s^) alive before the run & tasklist | find /i \"op_runsim\" & exit /b 1)" \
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
    "if %NLBk_$tag% geq 60 (echo === $tag: STILL ALIVE 60 s after the kill & tasklist | find /i \"op_runsim\" & exit /b 1)" \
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

run_bat() {   # the one batch of `run`: build, write five networks, five bounded runs
  local k m extra
  printf '%s\n' "@echo off" "cd /d \"$MOD\"" \
    "dir /s /a-d /t:w \"$INST\" >\"$SRC\\inst_before_run.txt\"" \
    "copy /y \"$SRC\\NLNFmk.em.c\" . >nul" \
    "echo === op_mkema: & \"$BIN\\op_mkema.exe\" -m NLNFmk -num_err 30"
  k=0; for m in $MODES; do printf '%s\n' "echo === write $m: & NLNFmk.dev32.i0.em.x NLNF$k $m"; k=$((k+1)); done
  k=0; for m in $MODES; do
    bounded "F$k" op_runsim.exe "$DEADLINE" "\"$BIN\\op_runsim.exe\" -net_name NLNF$k -duration 6 -seed 11 -noprompt >\"$MOD\\NLNF$k.run.out\" 2>&1"
    printf '%s\n' "echo === NLNF$k $m output: & type \"$MOD\\NLNF$k.run.out\""
    k=$((k+1))
  done
  printf '%s\n' "dir /s /a-d /t:w \"$INST\" >\"$SRC\\inst_after_run.txt\"" "echo NLNF_END"
}

case "${1:-}" in
check)
  /home/user/bin/winrun "echo NL_POLLER_OK" 30 | tr -d '\r'
  submit 'echo === running op_runsim: & tasklist | find /i /c "op_runsim"' 'echo NLNF_CHECK_END' | tr -d '\r'
  ;;
base)
  t=${2:?tag}
  mkdir -p "$HOSTDIR"
  submit "cd /d \"$MOD\"" \
    "dir /b /a-d \"$MOD\" >\"$SRC\\mod_$t.txt\"" \
    "dir /b /ad \"$MOD\" >\"$SRC\\moddirs_$t.txt\"" \
    "dir /s /b /a-d \"$ADM\" >\"$SRC\\admin_$t.txt\" 2>nul" \
    "dir /s /a-d /t:w \"$INST\" >\"$SRC\\inst_$t.txt\"" \
    "(for /d %%d in (NLNF*) do (echo [%%d] & dir /b /a-d \"%%d\")) >\"$SRC\\tree_$t.txt\" 2>nul" \
    "echo === NLNF names: & dir /b NLNF* 2>nul" \
    "echo NLNF_BASE_END" | tr -d '\r'
  ;;
show)
  # The batch `run` would submit, on stdout. Touches nothing: not the share, not the VM.
  run_bat
  ;;
run)
  python3 -I "$HERE/mk_em.py" --check || exit 1
  mkdir -p "$HOSTDIR"
  cp "$HERE/NLNFmk.em.c" "$HOSTDIR/"
  run_bat | sed 's/$/\r/' > "$HOSTDIR/NLNFrun.bat"
  TMO=${NLNF_TMO:-2400} submit "copy /y \"$SRC\\NLNFrun.bat\" \"$MOD\\NLNFrun.bat\" >nul & cd /d \"$MOD\" & call NLNFrun.bat" | tr -d '\r' | tee "$HOSTDIR/run.txt"
  echo "=== the probe's lines:"; grep -a '^NLNF ' "$HOSTDIR/run.txt"
  same_inst inst_before_run.txt inst_after_run.txt
  ;;
clean)
  # Rule 13: everything new since the baseline listings is deleted by exact name - in op_models
  # only NLNF* names, under op_admin only \tmp\ (pid-named leftovers); anything else is
  # refused and nothing is deleted. Then list again and compare with the baseline.
  b=${2:?baseline tag}; t=${3:?tag}
  mkdir -p "$HOSTDIR"
  "$0" base "$t-pre" >/dev/null
  L=( ); bad=0
  while IFS= read -r f; do [ -z "$f" ] && continue
    # NLNF_ALSO: names without the prefix that a listing showed to be a run's own leftovers (rule 13:
    # a failed run leaves <pid>_<date>.ot), each spelled out after its size and time were checked.
    also=0; for x in ${NLNF_ALSO:-}; do [ "$f" = "$x" ] && also=1; done
    case "$f" in NLNF*) also=1 ;; esac
    if [ $also = 1 ]; then L+=( "if exist \"$MOD\\$f\" del /q \"$MOD\\$f\"" ); else echo "REFUSED (op_models, no prefix): $f"; bad=1; fi
  done < <(LC_ALL=C comm -13 <(tr -d '\r' <"$HOSTDIR/mod_$b.txt" | LC_ALL=C sort) <(tr -d '\r' <"$HOSTDIR/mod_$t-pre.txt" | LC_ALL=C sort))
  while IFS= read -r f; do [ -z "$f" ] && continue
    case "$f" in 'C:\Users\Docker\op_admin\tmp\'*) L+=( "if exist \"$f\" del /q \"$f\"" );; *) echo "REFUSED (op_admin, not in tmp): $f"; bad=1;; esac
  done < <(LC_ALL=C comm -13 <(tr -d '\r' <"$HOSTDIR/admin_$b.txt" | LC_ALL=C sort) <(tr -d '\r' <"$HOSTDIR/admin_$t-pre.txt" | LC_ALL=C sort))
  # New directories (the runs' <tag>.olf.dir): each listed file by name, then the directory.
  while IFS= read -r d; do [ -z "$d" ] && continue
    case "$d" in NLNF*) ;; *) echo "REFUSED (op_models directory, no prefix): $d"; bad=1; continue ;; esac
    while IFS= read -r f; do
      [[ "$f" =~ ^[A-Za-z0-9_.-]+$ ]] || { echo "REFUSED (inside $d): $f"; bad=1; continue; }
      L+=( "if exist \"$MOD\\$d\\$f\" del /q \"$MOD\\$d\\$f\"" )
    done < <(tr -d '\r' <"$HOSTDIR/tree_$t-pre.txt" | awk -v d="[$d]" '{sub(/[ \t]+$/, "")} /^\[/{on=($0==d); next} on && NF')
    L+=( "if exist \"$MOD\\$d\" rmdir \"$MOD\\$d\"" )
  done < <(LC_ALL=C comm -13 <(tr -d '\r' <"$HOSTDIR/moddirs_$b.txt" | LC_ALL=C sort) <(tr -d '\r' <"$HOSTDIR/moddirs_$t-pre.txt" | LC_ALL=C sort))
  [ $bad = 1 ] && { echo "nothing deleted"; exit 1; }
  L+=( "echo NLNF_CLEAN_END" ); printf '%s\r\n' "${L[@]}" > "$HOSTDIR/clean_$t.bat"
  printf 'deleting %d names, each spelled out (%s)\n' "$(grep -c '^if exist' "$HOSTDIR/clean_$t.bat")" "$HOSTDIR/clean_$t.bat"
  submit "${L[@]}" | tr -d '\r'
  "$0" base "$t-post" >/dev/null
  for k in mod admin moddirs; do echo "$k: $(diff <(tr -d '\r' <"$HOSTDIR/${k}_$b.txt" | LC_ALL=C sort) <(tr -d '\r' <"$HOSTDIR/${k}_$t-post.txt" | LC_ALL=C sort) | grep -c '^[<>]') differing from baseline"; done
  echo "inst: $(diff <(tr -d '\r' <"$HOSTDIR/inst_$b.txt" | grep -v 'bytes free') <(tr -d '\r' <"$HOSTDIR/inst_$t-post.txt" | grep -v 'bytes free') | wc -l) differing lines"
  ;;
*) echo "usage: see the header of $0"; exit 64 ;;
esac
