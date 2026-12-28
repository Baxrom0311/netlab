#!/usr/bin/env bash
# Builds and captures the reference side of the netlab case atm-uni-svc-call in the OPNET VM, and
# runs the K121/K2 ICI probe beside it. NOT RUN YET: written 2026-12-24, to be sequenced by the
# coordinator (the VM is one queue for everybody). sim/validation/cases/atm-uni-svc-call.md
# section 4 is the plan this script implements, step by step.
# PROVENANCE: ours (2026-12-24). The gen/try/seeds/stage shape and the series export are
# nlwd_capture.sh's (sim/tools/opnet/probes/wlan-dcf-two-station/, ours); `bounded` is
# ~/netlab-oracles/opnet/ema/src/nlvc/bound.sh's (ours, the README's rule 12 recipe); `clean` is
# nlvc/clean.sh's listing-diff discipline (rule 13) with the NLAC and NLAK prefixes.
#
#   nlac_capture.sh check                    rule 14: the poller answers, and no op_runsim is running
#   nlac_capture.sh base <tag>               read-only listings: op_models, its directories, op_admin,
#                                            the installation (name, size, write time)
#   nlac_capture.sh gen                      ex copies (fc /b), op_mkema, 27 process copies, 3 node
#                                            copies, the link model, NLAC1 and its probe list.
#                                            NO simulation
#   nlac_capture.sh try <seed>               one bounded run; installation listed before and after;
#                                            the vector header (what was recorded, under which names)
#   nlac_capture.sh seeds <seed>...          per seed: one bounded run, the header, one series per
#                                            pattern, written locally and copied to the share
#   nlac_capture.sh stage <seed>...          one staging file per seed for `netlab-validate parse-export`
#   nlac_capture.sh k121                     the NLAK probe: build, two bounded runs ('s' and 'i')
#   nlac_capture.sh clean <baseline tag> <tag>   delete by exact name what is new since the baseline
#
# Everything is created in C:\Users\Docker\op_models, every name starts NLAC or NLAK, and nothing
# the run names is compiled from the installation (the closure is section 4.1 of the case notes).
set -u
BIN='C:\Program Files\OPNET\14.5.A\sys\pc_intel_win32\bin'
INST='C:\Program Files\OPNET\14.5.A\models'
MOD='C:\Users\Docker\op_models'
ADM='C:\Users\Docker\op_admin'
# NLAC_CASE=cbr (2026-12-25) builds and captures atm-cbr-ubr-priority instead: the same copies,
# the network NLAC2 and its probe list (NLACmk net2/probe2), its own patterns, share directory
# and staging. Unset, everything below is what captured atm-uni-svc-call.
CASE=${NLAC_CASE:-svc}
case "$CASE" in svc|cbr) ;; *) echo "NLAC_CASE must be svc or cbr"; exit 64 ;; esac
if [ "$CASE" = cbr ]; then SUB=${NLAC_SUB:-nlac2}; else SUB=${NLAC_SUB:-nlac}; fi
SRC="\\\\172.30.0.1\\Data\\export\\$SUB"
HOSTDIR="$HOME/windows_share/export/$SUB"
HERE=$(cd "$(dirname "$0")" && pwd)
NET=NLAC1
DURATION=10.005
[ "$CASE" = cbr ] && { NET=NLAC2; DURATION=1.005; }
DEADLINE=${NLAC_DEADLINE:-900}     # s per run; the reference's speed on this network is unmeasured
LOCAL='C:\Users\Docker\nlac_stage'
mkdir -p "$HOSTDIR"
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

# ---- the closure (case notes, section 4.1): 27 process models and 15 external files with no
# dev32 object, each copied under NLAC<name>. <dir>/<name> <want>, want = the renames the copy
# must make (child processes + external files + op_pro_create strings, counted from the .pr.m and
# the .pr.c); NLACmk writes nothing when the count differs.
PROCS="atm/ams_aal1_conn_v3 1
atm/ams_aal2_conn_v3 1
atm/ams_aal34_conn_v3 1
atm/ams_aal5_conn_v3 0
atm/ams_aal_disp_v3 11
atm/ams_aal_sscop 1
atm/ams_atm_call_control 5
atm/ams_atm_call_dst_v3 0
atm/ams_atm_call_net_v3 6
atm/ams_atm_call_src_v3 6
atm/ams_atm_dr_v3 4
atm/ams_atm_layer_v3 1
atm/ams_atm_rte 6 drop=pnni_node_mgr drop=pnni_rte
atm/ams_atm_signaling 7
atm/ams_atm_sw_v3 1
atm/ams_atm_trans_v3 1
atm/ams_basetraf 0
atm/ams_traf_gen_v3 0
atm/ams_traf_sink_v3 0
atm/atm_spvx_conf 2"
# The seven PNNI process models are PROTECTED: Ema_Model_Read refuses them ("This model is a
# protected model, and it cannot be read", measured 2026-12-24), so they cannot be copied. They
# stay in the rename list, so every op_pro_create of one names an NLAC copy that does not exist,
# and the two that ams_atm_rte declares are dropped from its child list (the README's rule-2
# allowance of 2026-12-24; case notes, section 4.5): routing is distance vector here, which the
# drp probe node shows in the run's own output.
PNNI_RENAME_ONLY="pnni/pnni_hello_fsm pnni/pnni_level_mgr pnni/pnni_lgnhello_fsm pnni/pnni_nbr_fsm
pnni/pnni_node_mgr pnni/pnni_pgle_fsm pnni/pnni_rte"
EXS="atm/ams_arp_sup_v2 atm/ams_atm_address_support atm/ams_atm_ima_support atm/ams_atm_rte_support
atm/ams_sscop_support ip/ipv6_dest_cache utilities/oms/oms_atm_pvc_notif_log_support pnni/pnni_gbl_support
pnni/pnni_rte_djk pnni/pnni_rte_notif_log_support pnni/pnni_rte_support pnni/pnni_sig_support pnni/pnni_support
pnni/pnni_tdb_api pnni/pnni_tdb_translate"
NODES="atm_uni_src_adv NLACsrc
atm4_crossconn_adv NLACsw
atm_uni_dest_adv NLACdst"
# Two copies get a SHORTER private name, because the model copies its own "process model" attribute
# into a fixed buffer with no length check (case notes, section 4.2): ams_traf_gen_v3.pr.c:209
# `char proc_model_name[15]` (the installed name already fills it, its NUL in the padding) and
# ams_atm_signaling.pr.c:135 `char proc_model_name[20]` (copy lines of sim/modules/refport/ref/src).
# "NLAC" + the full name would run 4 and 2 bytes into the next member.
target() { case $1 in ams_traf_gen_v3) echo NLACtrafgen ;; ams_atm_signaling) echo NLACatmsig ;; *) echo "NLAC$1" ;; esac; }
renames() { local n; for n in $(echo "$PROCS" | awk '{print $1}') $PNNI_RENAME_ONLY $EXS; do n=${n##*/}; printf ' %s=%s' "$n" "$(target "$n")"; done; }

# The case's sixteen. op_cvov exports nothing for a pattern that is not the EXACT hierarchical
# name after the leading `...` (oracle README, "Two facts that file carries"), and says nothing:
# batch 3 (2026-12-24) wrote the three ATM VC series empty with a trailing `...`. Their names are
# copied from that batch's own vector header (NLAChdr-try.txt), annotation and all; cmd.exe does
# not read `<` and `>` inside double quotes as redirection.
VCSRC='<[SVC (UBR / VPI : 0 / VCI : 0 / Call# : 0)] net_src --> net_dst>'
VCDST='<[SVC (UBR / VPI : 0 / VCI : 0 / Call# : 0)] net_dst <-- net_src>'
PATTERNS=(
  "...src.ATM_call_control.ATM.Call Setup Time (sec)"
  "...src.ATM_call_control.ATM.Call Blocking Ratio (%)"
  "...src.traf_src.ATM.Load (bits)"
  "...dst.traf_sink.ATM.Throughput (pkts)"
  "...dst.traf_sink.ATM.Throughput (bits)"
  "...dst.AAL.ATM.AAL5 Delay (sec)"
  "...dst.ATM_layer.ATM.UBR Cell Delay (sec)"
  "...src.ATM_layer.ATM VC.Load (cells) $VCSRC"
  "...dst.ATM_layer.ATM VC.Throughput (cells) $VCDST"
  "...dst.ATM_layer.ATM VC.Throughput (bits) $VCDST"
)
TRY_IDX=(0 3 9)   # try's three quick exports: the setup time, the packets, a VC series
# atm-cbr-ubr-priority (sim/validation/cases/atm-cbr-ubr-priority.md): none of its patterns names an
# annotated vector, so none waits on a header.
if [ "$CASE" = cbr ]; then
  PATTERNS=(
    "...ubr.ATM_call_control.ATM.Call Setup Time (sec)"
    "...cbr.ATM_call_control.ATM.Call Setup Time (sec)"
    "...ubr.ATM_call_control.ATM.Call Blocking Ratio (%)"
    "...cbr.ATM_call_control.ATM.Call Blocking Ratio (%)"
    "...ubr.traf_src.ATM.Load (bits)"
    "...cbr.traf_src.ATM.Load (bits)"
    "...ubr.traf_src.ATM.Delay (secs) -->"
    "...cbr.traf_src.ATM.Delay (secs) -->"
    "...dst.traf_sink.ATM.Throughput (pkts)"
    "...dst.traf_sink.ATM.Throughput (bits)"
    "...dst.ATM_layer.ATM.CBR Cell Delay (sec)"
    "...dst.ATM_layer.ATM.UBR Cell Delay (sec)"
  )
  TRY_IDX=(1 8 10)
fi
FORMAT='HOS#'; HDRFORMAT='HOSF#tT-vsmM'

run_lines() {   # <seed>: one bounded run of $NET (run.sh's form of the command), its output shown
  local s=$1
  bounded "R$s" op_runsim.exe "$DEADLINE" "\"$BIN\\op_runsim.exe\" -net_name $NET -duration $DURATION -seed $s -kernel_type development -probe $NET -ov_file NLACs$s -log_file NLACs$s -noprompt >\"$MOD\\NLACs$s.run.out\" 2>&1"
  printf '%s\n' "echo === run output: & type \"$MOD\\NLACs$s.run.out\""
}

same_inst() {   # <before> <after>: the installation listing, "bytes free" aside, byte-identical
  local b="$HOSTDIR/$1" a="$HOSTDIR/$2"
  if [ ! -s "$b" ] || [ ! -s "$a" ]; then echo "INSTALLATION LISTING MISSING: $1 or $2 - nothing is proven"; return 1; fi
  if cmp -s <(grep -v 'bytes free' "$b") <(grep -v 'bytes free' "$a"); then
    echo "INSTALLATION UNCHANGED: $(grep -c . "$b") listing lines identical"
  else echo "INSTALLATION LISTING DIFFERS:"; diff <(tr -d '\r' <"$b") <(tr -d '\r' <"$a") | head -40; return 1; fi
}

case "${1:-}" in
check)
  /home/user/bin/winrun "echo NL_POLLER_OK" 30 | tr -d '\r'
  submit 'echo === running op_runsim: & tasklist | find /i /c "op_runsim"' 'echo NLAC_CHECK_END' | tr -d '\r'
  ;;
base)
  t=${2:?tag}
  submit "cd /d \"$MOD\"" \
    "dir /b /a-d \"$MOD\" >\"$SRC\\mod_$t.txt\"" \
    "dir /b /ad \"$MOD\" >\"$SRC\\moddirs_$t.txt\"" \
    "dir /s /b /a-d \"$ADM\" >\"$SRC\\admin_$t.txt\" 2>nul" \
    "dir /s /a-d /t:w \"$INST\" >\"$SRC\\inst_$t.txt\"" \
    "(for /d %%d in (NLAC* NLAK*) do (echo [%%d] & dir /b /a-d \"%%d\")) >\"$SRC\\tree_$t.txt\" 2>nul" \
    "echo === NLAC/NLAK names: & dir /b NLAC* NLAK* 2>nul" \
    "echo NLAC_BASE_END" | tr -d '\r'
  ;;
gen)
  # The prune's external files (case notes 4.5): what the pruned PNNI models declare, and what of
  # it no kept model declares, which NLAC1's own list then carries. Read from the installed .pr.m.
  KEPT=$(echo "$PROCS" | awk '{n=$1; sub(/.*\//,"",n); print n}' | paste -sd,)
  PRUNED=$(for n in $PNNI_RENAME_ONLY; do echo "${n##*/}"; done | paste -sd,)
  COPIED=$(for n in $EXS; do echo "${n##*/}"; done | paste -sd,)
  SETS=$(python3 -I "$HERE/ext_sets.py" "${NLAC_STD:-$HOME/opnet_std/std-full-2026-12-24}" --pruned "$PRUNED" --kept "$KEPT" --copied "$COPIED") || exit 1
  REQUIRED=$(sed -n 's/^required //p' <<< "$SETS"); NETEXT=$(sed -n 's/^network //p' <<< "$SETS")
  echo "pruned models require: $REQUIRED"; echo "$NET adds: $NETEXT"
  NETARGS=""; for n in $NETEXT; do NETARGS="$NETARGS ext=$n"; done
  if [ "$CASE" = cbr ]; then
    # The values of sim/modules/validate/src/case_atm_cbr_ubr.cpp's c.model.params, in net2's order.
    NETLINE="NLACmk.dev32.i0.em.x net2 $NET NLACsrc NLACsw NLACdst NLAClk 155520000 77760000 1e-06 \"constant (0.01)\" \"constant (1000)\" \"constant (0.1)\" \"constant (9180)\" \"constant (0.1005)\" \"constant (40)\" NLAK3N$NETARGS"; PROBECMD=probe2
  else
    NETLINE="NLACmk.dev32.i0.em.x net $NET NLACsrc NLACsw NLACdst NLAClk 155520000 1e-06 \"constant (0.1)\" \"constant (0.01)\" \"constant (125)\" NLAK3N$NETARGS"; PROBECMD=probe
  fi
  COPIES=$(echo "$PROCS" | awk '{n=$1; sub(/.*\//,"",n); print n}' | while read -r n; do target "$n"; done | paste -sd' ')
  # One .bat on the share, called in one submission: 27 process lines each carry all 42 renames.
  cp "$HERE/NLACmk.em.c" "$HERE/../k121-ici-struct/NLAKmk.em.c" "$HOSTDIR/"
  R=$(renames)
  bat="$HOSTDIR/NLACgen.bat"
  { printf '%s\n' "@echo off" "cd /d \"$MOD\"" "echo === existing NLAC files: & dir /b NLAC* 2>nul" \
      "copy /y \"$SRC\\NLACmk.em.c\" . >nul"
    # External files byte for byte under the private name, and the proof (rule 2).
    for e in $EXS; do n=${e##*/}; w=${e//\//\\}
      printf '%s\n' "copy /y \"$INST\\std\\$w.ex.c\" NLAC$n.ex.c >nul" \
        "fc /b \"$INST\\std\\$w.ex.c\" NLAC$n.ex.c >nul && echo IDENTICAL NLAC$n.ex.c || echo DIFFERENT NLAC$n.ex.c"; done
    printf '%s\n' "echo === op_mkema: & \"$BIN\\op_mkema.exe\" -m NLACmk -num_err 30" \
      "copy /y \"$SRC\\NLAKmk.em.c\" . >nul" \
      "echo === op_mkema NLAK: & \"$BIN\\op_mkema.exe\" -m NLAKmk -num_err 30" \
      "echo === drp probe node: & NLAKmk.dev32.i0.em.x NLAK3 d"
    while read -r p w d; do n=${p##*/}; printf '%s\n' "echo === proc $n: & NLACmk.dev32.i0.em.x proc $n $(target "$n") $w$R${d:+ $d}"; done <<< "$PROCS"
    while read -r nd out; do printf '%s\n' "echo === node $nd: & NLACmk.dev32.i0.em.x node $nd $out 7$R"; done <<< "$NODES"
    printf '%s\n' "echo === link: & NLACmk.dev32.i0.em.x link NLAClk" \
      "echo === net: & $NETLINE" \
      "echo === probe: & NLACmk.dev32.i0.em.x $PROBECMD $NET" \
      "echo === extcheck: & NLACmk.dev32.i0.em.x extcheck $NET $COPIES -- $REQUIRED -- link_delay" \
      "echo === NLAC files now: & dir /a-d NLAC*" "echo NLAC_GEN_END"; } | sed 's/$/\r/' > "$bat"
  TMO=3600 submit "copy /y \"$SRC\\NLACgen.bat\" \"$MOD\\NLACgen.bat\" >nul & cd /d \"$MOD\" & call NLACgen.bat" | tr -d '\r' | tee "$HOSTDIR/gen.txt"
  printf 'IDENTICAL: %s of 15; NLACmk DONE: %s of 26 (20 proc, 3 node, link, net, probe)\n' \
    "$(grep -c '^IDENTICAL' "$HOSTDIR/gen.txt")" "$(grep -c 'NLACmk: DONE' "$HOSTDIR/gen.txt")"
  grep -a "NLACmk: extcheck\|EXTCHECK" "$HOSTDIR/gen.txt"
  grep -aq "^EXTCHECK PASS" "$HOSTDIR/gen.txt" || { echo "GEN REFUSED: the external-file check did not pass; do not run try"; exit 1; }
  ;;
try)
  s=${2:?seed}
  grep -aq "^EXTCHECK PASS" "$HOSTDIR/gen.txt" 2>/dev/null || { echo "refused: the last gen has no EXTCHECK PASS"; exit 1; }
  bat="$HOSTDIR/NLACtry.bat"
  { printf '%s\n' "@echo off" "cd /d \"$MOD\"" 'echo === running before: & tasklist | find /i /c "op_runsim"' \
      "dir /s /a-d /t:w \"$INST\" >\"$SRC\\inst_before_try.txt\""
    run_lines "$s"
    printf '%s\n' "dir /s /a-d /t:w \"$INST\" >\"$SRC\\inst_after_try.txt\"" \
      "echo === header: & \"$BIN\\op_cvov.exe\" -m NLACs$s -vector_header -vector_header_format $HDRFORMAT -output_file_path \"$SRC\\NLAChdr-try.txt\" -time_precision 17 -data_precision 17" \
      "echo === setup: & \"$BIN\\op_cvov.exe\" -m NLACs$s -vector_data -vector_data_format $FORMAT -output_file_path \"$SRC\\NLACtry-setup.txt\" -time_precision 17 -data_precision 17 -vector_patterns \"${PATTERNS[${TRY_IDX[0]}]}\"" \
      "echo === packets: & \"$BIN\\op_cvov.exe\" -m NLACs$s -vector_data -vector_data_format $FORMAT -output_file_path \"$SRC\\NLACtry-pkts.txt\" -time_precision 17 -data_precision 17 -vector_patterns \"${PATTERNS[${TRY_IDX[1]}]}\"" \
      "echo === vc: & \"$BIN\\op_cvov.exe\" -m NLACs$s -vector_data -vector_data_format $FORMAT -output_file_path \"$SRC\\NLACtry-vc.txt\" -time_precision 17 -data_precision 17 -vector_patterns \"${PATTERNS[${TRY_IDX[2]}]}\"" \
      "echo NLAC_TRY_END"; } | sed 's/$/\r/' > "$bat"
  TMO=$((DEADLINE + 600)) submit "copy /y \"$SRC\\NLACtry.bat\" \"$MOD\\NLACtry.bat\" >nul & cd /d \"$MOD\" & call NLACtry.bat" | tr -d '\r' | tee "$HOSTDIR/try.txt"
  same_inst inst_before_try.txt inst_after_try.txt
  echo "=== the gate (case notes 4.4, step 7):"; grep -a "NLAK D[12]" "$HOSTDIR/try.txt" | head -2
  for f in NLACtry-setup.txt NLACtry-pkts.txt NLACtry-vc.txt; do echo "--- $f: $(tr -d '\r' < "$HOSTDIR/$f" 2>/dev/null | grep -c .) lines"; tr -d '\r' < "$HOSTDIR/$f" 2>/dev/null | head -4; done
  ;;
seeds|stage)
  phase=$1; shift; SEEDS="$*"; [ -n "$SEEDS" ] || { echo "no seeds"; exit 64; }
  ser_cmd_for() { printf '"%s\\op_cvov.exe" -m NLACs%s -vector_data -vector_data_format %s -output_file_path "%s\\NLACser-s%s.%s.txt" -time_precision 17 -data_precision 17 -vector_patterns "%s"' "$BIN" "$1" "$FORMAT" "$LOCAL" "$1" "$2" "$3"; }
  if [ "$phase" = seeds ]; then
    grep -aq "^EXTCHECK PASS" "$HOSTDIR/gen.txt" 2>/dev/null || { echo "refused: the last gen has no EXTCHECK PASS"; exit 1; }
    bat="$HOSTDIR/NLACcap.bat"
    { printf '%s\n' "@echo off" "cd /d \"$MOD\"" 'echo === running before: & tasklist | find /i /c "op_runsim"' \
        "dir /s /a-d /t:w \"$INST\" >\"$SRC\\inst_before_seeds.txt\"" "if not exist \"$LOCAL\" mkdir \"$LOCAL\""
      for s in $SEEDS; do
        printf 'echo ===SEED %s===\n' "$s"
        run_lines "$s"
        printf '"%s\\op_cvov.exe" -m NLACs%s -vector_header -vector_header_format %s -output_file_path "%s\\NLAChdr-s%s.txt" -time_precision 17 -data_precision 17\n' "$BIN" "$s" "$HDRFORMAT" "$SRC" "$s"
        # a batch file reads `%` as the start of a variable: "Call Blocking Ratio (%)" is written %%
        i=1; for p in "${PATTERNS[@]}"; do printf '%s\n' "$(ser_cmd_for "$s" "$i" "${p//%/%%}")"; i=$((i + 1)); done
        nums=$(seq -s ' ' 1 "${#PATTERNS[@]}")
        printf 'for %%%%i in (%s) do if exist "%s\\NLACser-s%s.%%%%i.txt" copy /y "%s\\NLACser-s%s.%%%%i.txt" "%s\\" >nul\n' "$nums" "$LOCAL" "$s" "$LOCAL" "$s" "$SRC"
        printf 'for %%%%i in (%s) do if exist "%s\\NLACser-s%s.%%%%i.txt" del /q "%s\\NLACser-s%s.%%%%i.txt"\n' "$nums" "$LOCAL" "$s" "$LOCAL" "$s"
        printf 'echo ===SEED %s DONE %%time%%===\n' "$s"
      done
      printf '%s\n' "echo === left locally: & dir /b \"$LOCAL\"" "rmdir \"$LOCAL\"" \
        "dir /s /a-d /t:w \"$INST\" >\"$SRC\\inst_after_seeds.txt\"" "echo ===ALLDONE==="; } | sed 's/$/\r/' > "$bat"
    n=$(echo "$SEEDS" | wc -w)
    TMO=$(( n * (DEADLINE + 300) + 600 )) submit "copy /y \"$SRC\\NLACcap.bat\" \"$MOD\\NLACcap.bat\" >nul & cd /d \"$MOD\" & (call NLACcap.bat) > \"$SRC\\NLAClog_capture.txt\" 2>&1 & echo CAPTURE_SUBMITTED_DONE"
    same_inst inst_before_seeds.txt inst_after_seeds.txt
  else
    stage_case=atm-uni-svc-call; [ "$CASE" = cbr ] && stage_case=atm-cbr-ubr-priority
    STAGE="${NLAC_STAGE:-$HOME/netlab-oracles/opnet/ema/refroot/$stage_case/staging}"; mkdir -p "$STAGE"
    for s in $SEEDS; do
      out="$STAGE/seed-$s.txt"
      { printf '#!netlab-opnet-export 1\n#@tool     op_cvov\n#@mode     vector_data\n#@format   %s\n' "$FORMAT"
        printf '#@net_name %s\n#@seed     %s\n#@date     %s\n' "$NET" "$s" "$(date -u +%Y-%m-%dT%H:%M:%SZ)"
        printf '#@duration %s\n#@selection probe=%s\n#@sim-attrs none (every ATM simulation attribute takes its compiled-in fallback)\n' "$DURATION" "$NET"
        printf '#@command  op_runsim -net_name %s -duration %s -seed %s -kernel_type development -probe %s -ov_file NLACs%s -log_file NLACs%s -noprompt (bounded at %s s, rule 12); then one op_cvov -vector_data -vector_data_format %s -time_precision 17 -data_precision 17 per pattern, %d patterns\n' "$NET" "$DURATION" "$s" "$NET" "$s" "$s" "$DEADLINE" "$FORMAT" "${#PATTERNS[@]}"
        printf "# Everything below this line is the converter's own output, unmodified.\n"
        i=1; for p in "${PATTERNS[@]}"; do f="$HOSTDIR/NLACser-s$s.$i.txt"
          if [ ! -s "$f" ]; then printf 'MISSING OR EMPTY: %s (%s)\n' "$f" "$p" >&2; else tr -d '\r' < "$f"; fi; i=$((i + 1)); done
      } > "$out" || exit 1
      printf 'wrote %s\n' "$out"
    done
  fi
  ;;
k121)
  cp "$HERE/../k121-ici-struct/NLAKmk.em.c" "$HOSTDIR/"
  bat="$HOSTDIR/NLAKrun.bat"
  { printf '%s\n' "@echo off" "cd /d \"$MOD\"" "copy /y \"$SRC\\NLAKmk.em.c\" . >nul" \
      "echo === op_mkema: & \"$BIN\\op_mkema.exe\" -m NLAKmk -num_err 30" \
      "echo === write s: & NLAKmk.dev32.i0.em.x NLAK0 s" "echo === write i: & NLAKmk.dev32.i0.em.x NLAK1 i" \
      "echo === write k: & NLAKmk.dev32.i0.em.x NLAK2 k"
    for k in 0 1 2; do
      bounded "K$k" op_runsim.exe 300 "\"$BIN\\op_runsim.exe\" -net_name NLAK$k -duration 1 -seed 11 -noprompt >\"$MOD\\NLAK$k.run.out\" 2>&1"
      printf '%s\n' "echo === NLAK$k output: & type \"$MOD\\NLAK$k.run.out\""
    done
    printf '%s\n' "echo NLAK_END"; } | sed 's/$/\r/' > "$bat"
  TMO=1200 submit "copy /y \"$SRC\\NLAKrun.bat\" \"$MOD\\NLAKrun.bat\" >nul & cd /d \"$MOD\" & call NLAKrun.bat" | tr -d '\r' | tee "$HOSTDIR/k121.txt"
  grep '^NLAK ' "$HOSTDIR/k121.txt"
  ;;
clean)
  # Rule 13: everything new since the baseline listings is deleted by exact name - in op_models
  # only NLAC*/NLAK* names, under op_admin only \tmp\ (pid-named leftovers); anything else is
  # refused and nothing is deleted. Then list again and compare with the baseline.
  b=${2:?baseline tag}; t=${3:?tag}
  "$0" base "$t-pre" >/dev/null
  L=( ); bad=0
  while IFS= read -r f; do [ -z "$f" ] && continue
    # NLAC_ALSO: names without the prefix that a listing showed to be a run's own leftovers (rule 13:
    # a failed run leaves <pid>_<date>.ot), each spelled out after its size and time were checked.
    also=0; for x in ${NLAC_ALSO:-}; do [ "$f" = "$x" ] && also=1; done
    case "$f" in NLAC*|NLAK*) also=1 ;; esac
    if [ $also = 1 ]; then L+=( "if exist \"$MOD\\$f\" del /q \"$MOD\\$f\"" ); else echo "REFUSED (op_models, no prefix): $f"; bad=1; fi
  done < <(LC_ALL=C comm -13 <(tr -d '\r' <"$HOSTDIR/mod_$b.txt" | LC_ALL=C sort) <(tr -d '\r' <"$HOSTDIR/mod_$t-pre.txt" | LC_ALL=C sort))
  while IFS= read -r f; do [ -z "$f" ] && continue
    case "$f" in 'C:\Users\Docker\op_admin\tmp\'*) L+=( "if exist \"$f\" del /q \"$f\"" );; *) echo "REFUSED (op_admin, not in tmp): $f"; bad=1;; esac
  done < <(LC_ALL=C comm -13 <(tr -d '\r' <"$HOSTDIR/admin_$b.txt" | LC_ALL=C sort) <(tr -d '\r' <"$HOSTDIR/admin_$t-pre.txt" | LC_ALL=C sort))
  # New directories (the runs' <tag>.olf.dir): each listed file by name, then the directory.
  while IFS= read -r d; do [ -z "$d" ] && continue
    case "$d" in NLAC*|NLAK*) ;; *) echo "REFUSED (op_models directory, no prefix): $d"; bad=1; continue ;; esac
    while IFS= read -r f; do
      [[ "$f" =~ ^[A-Za-z0-9_.-]+$ ]] || { echo "REFUSED (inside $d): $f"; bad=1; continue; }
      L+=( "if exist \"$MOD\\$d\\$f\" del /q \"$MOD\\$d\\$f\"" )
    done < <(tr -d '\r' <"$HOSTDIR/tree_$t-pre.txt" | awk -v d="[$d]" '{sub(/[ \t]+$/, "")} /^\[/{on=($0==d); next} on && NF')
    L+=( "if exist \"$MOD\\$d\" rmdir \"$MOD\\$d\"" )
  done < <(LC_ALL=C comm -13 <(tr -d '\r' <"$HOSTDIR/moddirs_$b.txt" | LC_ALL=C sort) <(tr -d '\r' <"$HOSTDIR/moddirs_$t-pre.txt" | LC_ALL=C sort))
  [ $bad = 1 ] && { echo "nothing deleted"; exit 1; }
  L+=( "echo NLAC_CLEAN_END" ); printf '%s\r\n' "${L[@]}" > "$HOSTDIR/clean_$t.bat"
  printf 'deleting %d names, each spelled out (%s)\n' "$(grep -c '^if exist' "$HOSTDIR/clean_$t.bat")" "$HOSTDIR/clean_$t.bat"
  submit "${L[@]}" | tr -d '\r'
  "$0" base "$t-post" >/dev/null
  for k in mod admin moddirs; do echo "$k: $(diff <(tr -d '\r' <"$HOSTDIR/${k}_$b.txt" | LC_ALL=C sort) <(tr -d '\r' <"$HOSTDIR/${k}_$t-post.txt" | LC_ALL=C sort) | grep -c '^[<>]') differing from baseline"; done
  echo "inst: $(diff <(tr -d '\r' <"$HOSTDIR/inst_$b.txt" | grep -v 'bytes free') <(tr -d '\r' <"$HOSTDIR/inst_$t-post.txt" | grep -v 'bytes free') | wc -l) differing lines"
  ;;
*) echo "usage: see the header of $0"; exit 64 ;;
esac
