#!/usr/bin/env bash
# Builds and captures the reference side of the netlab case wlan-dcf-two-station in the OPNET VM.
# PROVENANCE: ours (2026-12-23); the listing and exact-name-delete discipline is nlpg_capture.sh's.
#
#   make_copies.sh .                    FIRST, once: write the ten private copies next to this script
#   nlwd_capture.sh gen                 copy the sources in, op_mkema, write the models. NO simulation.
#   nlwd_capture.sh try <seed> <dur>    one run; list the installation before and after; export the
#                                       vector header (what was recorded, under which names)
#   nlwd_capture.sh diag <seed> <dur>   one run with three stages printing what they see; needs
#                                       diag/NLWD{rxgroup,chanmatch,power}.ps.c = the copies + diag.patch
#   nlwd_capture.sh seeds <dur> s1 s2.. one submission: per seed run + header + one series per pattern
#   nlwd_capture.sh stage <dur> s1 s2.. assemble one staging file per seed for `netlab-validate parse-export`
#   nlwd_capture.sh clean               list every NLWD name, then delete each by exact name
#                                       (NLWD_BASELINE = a listing of the model directory from before gen)
#
# NLWD_NET, NLWD_ARGS and NLWD_SUB select another network name, other parameters ("<distance m>
# <interarrival s> <payload bits> <first start s>") and another export directory on the share; the
# 800 us probe of finding W40 was NLWD_NET=NLWD3 NLWD_ARGS="10 0.0008 1000 0.1" NLWD_SUB=nlwd-cw.
#
# Everything is created in C:\Users\Docker\op_models, every name starts NLWD, and NOTHING the run
# names is compiled from the installation: see NLWDmk.em.c.  `try` and `seeds` prove it by listing
# C:\Program Files\OPNET\14.5.A\models (name, size, write time) before and after.
set -u
BIN='C:\Program Files\OPNET\14.5.A\sys\pc_intel_win32\bin'
INST='C:\Program Files\OPNET\14.5.A\models'
MOD='C:\Users\Docker\op_models'
ADM='C:\Users\Docker\op_admin'
SUB=${NLWD_SUB:-nlwd}
SRC="\\\\172.30.0.1\\Data\\export\\$SUB"
HOSTDIR="$HOME/windows_share/export/$SUB"
HERE=$(cd "$(dirname "$0")" && pwd)
NET=${NLWD_NET:-NLWD2}
STAGES="rxgroup txdel chanmatch propdel power inoise ber error ecc"
ARGS="${NLWD_ARGS:-10 0.01 1000 0.1}"      # distance m, interarrival s, payload bits, first start s
# The model's four simulation attributes do not EXIST in a batch run unless they are given (the
# closure stage then falls back to earth line-of-sight, which two stations at altitude 0 fail:
# measured, no transmission reached the channel-match stage).  These are the model's own defaults,
# by symbol, i.e. what a run started from the editor has.
SIMATTRS='-"Closure Method (non-TMM)" "No Occlusion" -"WLAN Transmission Candidacy" "Objects Across Entire Network" -"WLAN Beacon Transmission Count" "Periodic"'
SIMATTRS_HDR='Closure Method (non-TMM)=No Occlusion;WLAN Transmission Candidacy=Objects Across Entire Network;WLAN Beacon Transmission Count=Periodic'
mkdir -p "$HOSTDIR"
submit() { local cmd; cmd=$(printf '%s\r\n' "$@"); /home/user/bin/winrun "$cmd" "${TMO:-1800}"; }
case "${1:-}" in
gen)
  cp "$HERE"/NLWDmk.em.c "$HERE"/NLWDsup.ex.c "$HOSTDIR"/
  for s in $STAGES; do cp "$HERE/NLWD$s.ps.c" "$HOSTDIR"/; done
  L=( "cd /d \"$MOD\""
      "dir /b /a-d \"$MOD\" >\"$SRC\\mod_before_gen.txt\""
      "echo === existing NLWD files: & dir /b NLWD* 2>nul"
      "copy /y \"$SRC\\NLWDmk.em.c\" . >nul"
      "copy /y \"$SRC\\NLWDsup.ex.c\" . >nul" )
  for s in $STAGES; do L+=( "copy /y \"$SRC\\NLWD$s.ps.c\" . >nul" ); done
  L+=( "echo === identity of the support file: & fc /b NLWDsup.ex.c \"$INST\\std\\wireless_lan\\wlan_support.ex.c\""
       "echo === op_mkema: & \"$BIN\\op_mkema.exe\" -m NLWDmk -num_err 30"
       "echo === write: & NLWDmk.dev32.i0.em.x $NET $ARGS"
       "echo === NLWD files now: & dir /a-d NLWD*"
       "dir /b /a-d \"$MOD\" >\"$SRC\\mod_after_gen.txt\""
       "echo NLWD_GEN_END" )
  submit "${L[@]}"
  ;;
try)
  seed=${2:?seed}; dur=${3:?duration}
  rm -f "$HOSTDIR"/inst_before.txt "$HOSTDIR"/inst_after.txt "$HOSTDIR"/hdr_try.txt
  L=( "cd /d \"$MOD\""
      "dir /b /a-d \"$MOD\" >\"$SRC\\mod_before_try.txt\""
      "dir /s /b /a-d \"$ADM\" >\"$SRC\\admin_before_try.txt\" 2>nul"
      "dir /s /a-d /t:w \"$INST\" >\"$SRC\\inst_before.txt\""
      "echo === op_runsim: & \"$BIN\\op_runsim.exe\" -net_name $NET -duration $dur -seed $seed -kernel_type development -probe $NET -ov_file NLWDt -log_file NLWDt -noprompt $SIMATTRS"
      "dir /s /a-d /t:w \"$INST\" >\"$SRC\\inst_after.txt\""
      "dir /b /a-d \"$MOD\" >\"$SRC\\mod_after_try.txt\""
      "dir /s /b /a-d \"$ADM\" >\"$SRC\\admin_after_try.txt\" 2>nul"
      "echo === header export: & \"$BIN\\op_cvov.exe\" -m NLWDt -vector_header -vector_header_format HOSF#tT-vsmM -output_file_path \"$SRC\\hdr_try.txt\""
      "echo === NLWD files now: & dir /a-d NLWD*"
      "echo NLWD_TRY_END" )
  submit "${L[@]}"
  if cmp -s <(grep -v 'bytes free' "$HOSTDIR/inst_before.txt") <(grep -v 'bytes free' "$HOSTDIR/inst_after.txt"); then
    echo "INSTALLATION UNCHANGED: $(grep -c . "$HOSTDIR/inst_before.txt") listing lines identical before and after"
  else
    echo "INSTALLATION LISTING DIFFERS:"; diff <(tr -d '\r' <"$HOSTDIR/inst_before.txt") <(tr -d '\r' <"$HOSTDIR/inst_after.txt") | head -60
  fi
  ;;
diag)
  # One run with three stages replaced by copies that print what they see; the clean sources are
  # copied back afterwards (copy sets a new write time, so the next run recompiles them).
  seed=${2:?seed}; dur=${3:?duration}
  mkdir -p "$HOSTDIR/diag"; cp "$HERE"/diag/NLWD*.ps.c "$HOSTDIR/diag/"
  # copy keeps the source's own write time, which is older than the object: the object has to go
  # (by exact name) or the stage is not recompiled.
  L=( "cd /d \"$MOD\"" )
  for s in rxgroup chanmatch power; do L+=( "copy /y \"$SRC\\diag\\NLWD$s.ps.c\" . >nul" "if exist NLWD$s.dev32.i0.ps.obj del /q NLWD$s.dev32.i0.ps.obj" ); done
  L+=( "echo === op_runsim: & \"$BIN\\op_runsim.exe\" -net_name $NET -duration $dur -seed $seed -kernel_type development -probe $NET -ov_file NLWDt -log_file NLWDt -noprompt $SIMATTRS" )
  for s in rxgroup chanmatch power; do L+=( "copy /y \"$SRC\\NLWD$s.ps.c\" . >nul" "if exist NLWD$s.dev32.i0.ps.obj del /q NLWD$s.dev32.i0.ps.obj" ); done
  L+=( "echo NLWD_DIAG_END" )
  submit "${L[@]}"
  ;;
seeds|stage)
  phase=$1; DURATION=${2:?duration}; shift 2
  SEEDS="$*"; [ -n "$SEEDS" ] || { echo "no seeds"; exit 64; }
  STAGE="${NLWD_STAGE:-$HOME/netlab-oracles/opnet/ema/refroot/wlan-dcf-two-station/staging}"
  FORMAT='HOS#'; HDRFORMAT='HOSF#tT-vsmM'
  LSTAT=( "Backoff Slots (slots)"
    "Control Traffic Rcvd (bits/sec)" "Control Traffic Rcvd (packets/sec)"
    "Control Traffic Sent (bits/sec)" "Control Traffic Sent (packets/sec)"
    "Data Dropped (Buffer Overflow) (bits/sec)" "Data Dropped (Buffer Overflow) (packets/sec)"
    "Data Dropped (Retry Threshold Exceeded) (bits/sec)" "Data Dropped (Retry Threshold Exceeded) (packets/sec)"
    "Data Traffic Rcvd (bits/sec)" "Data Traffic Rcvd (packets/sec)"
    "Data Traffic Sent (bits/sec)" "Data Traffic Sent (packets/sec)"
    "Delay (sec)" "Load (bits/sec)" "Load (packets/sec)" "Media Access Delay (sec)"
    "Queue Size (packets)" "Retransmission Attempts (packets)" "Throughput (bits/sec)"
    "Management Traffic Rcvd (bits/sec)" "Management Traffic Rcvd (packets/sec)"
    "Management Traffic Sent (bits/sec)" "Management Traffic Sent (packets/sec)" "AP Connectivity" )
  GSTAT=( "Data Dropped (Buffer Overflow) (bits/sec)" "Data Dropped (Retry Threshold Exceeded) (bits/sec)"
    "Delay (sec)" "Load (bits/sec)" "Media Access Delay (sec)" "Network Load (bits/sec) <lan>"
    "Retransmission Attempts (packets)" "Throughput (bits/sec)" )
  RXSTAT=( "received power (W)" "signal/noise ratio (dB)" "bit error rate" "bit errors per packet"
    "busy" "throughput (bits/sec)" "throughput (packets/sec)" "packet loss ratio" "collision status" )
  TXSTAT=( "busy" "throughput (bits/sec)" "throughput (packets/sec)" "utilization" )
  PATTERNS=()
  for g in "${GSTAT[@]}"; do PATTERNS+=( "Wireless LAN.$g" ); done
  for n in a b; do
    for l in "${LSTAT[@]}";  do PATTERNS+=( "...$n.wireless_lan_mac.Wireless Lan.$l" ); done
    for r in "${RXSTAT[@]}"; do PATTERNS+=( "...$n.wlan_port_rx0.channel [0].radio receiver.$r" ); done
    for t in "${TXSTAT[@]}"; do PATTERNS+=( "...$n.wlan_port_tx0.channel [0].radio transmitter.$t" ); done
  done
  run_cmd_for() { printf 'cd /d "%s" & "%s\\op_runsim.exe" -net_name %s -duration %s -seed %s -kernel_type development -probe %s -ov_file NLWDs%s -log_file NLWDs%s -noprompt %s' "$MOD" "$BIN" "$NET" "$DURATION" "$1" "$NET" "$1" "$1" "$SIMATTRS"; }
  # The converter writes to a LOCAL private directory and the files are copied to the share
  # afterwards: writing a series straight to the share took about 1.5 ms a row (measured: a
  # 20 000-row series in 30 s, i.e. 35 minutes a seed), and the VM is one queue for everybody.
  LOCAL='C:\Users\Docker\nlwd_stage'
  ser_cmd_for() { printf '"%s\\op_cvov.exe" -m NLWDs%s -vector_data -vector_data_format %s -output_file_path "%s\\NLWDser-s%s.%s.txt" -time_precision 17 -data_precision 17 -vector_patterns "%s"' "$BIN" "$1" "$FORMAT" "$LOCAL" "$1" "$2" "$3"; }
  if [ "$phase" = seeds ]; then
    for s in $SEEDS; do rm -f "$HOSTDIR"/NLWDser-s"$s".*.txt "$HOSTDIR"/NLWDhdr-s"$s".txt; done
    bat="$HOSTDIR/NLWDcap.bat"
    {
      printf '@echo off\n'
      printf 'cd /d %s\n' "$MOD"
      printf 'dir /s /a-d /t:w "%s" >"%s\\inst_before_seeds.txt"\n' "$INST" "$SRC"
      printf 'if not exist "%s" mkdir "%s"\n' "$LOCAL" "$LOCAL"
      for s in $SEEDS; do
        printf 'echo ===SEED %s===\n' "$s"
        printf '"%s\\op_runsim.exe" -net_name %s -duration %s -seed %s -kernel_type development -probe %s -ov_file NLWDs%s -log_file NLWDs%s -noprompt %s\n' "$BIN" "$NET" "$DURATION" "$s" "$NET" "$s" "$s" "$SIMATTRS"
        printf '"%s\\op_cvov.exe" -m NLWDs%s -vector_header -vector_header_format %s -output_file_path "%s\\NLWDhdr-s%s.txt" -time_precision 17 -data_precision 17\n' "$BIN" "$s" "$HDRFORMAT" "$SRC" "$s"
        i=1
        for p in "${PATTERNS[@]}"; do printf '%s\n' "$(ser_cmd_for "$s" "$i" "$p")"; i=$((i + 1)); done
        # every name spelled out: no wildcard reaches copy or del
        nums=$(seq -s ' ' 1 "${#PATTERNS[@]}")
        printf 'for %%%%i in (%s) do if exist "%s\\NLWDser-s%s.%%%%i.txt" copy /y "%s\\NLWDser-s%s.%%%%i.txt" "%s\\" >nul\n' "$nums" "$LOCAL" "$s" "$LOCAL" "$s" "$SRC"
        printf 'for %%%%i in (%s) do if exist "%s\\NLWDser-s%s.%%%%i.txt" del /q "%s\\NLWDser-s%s.%%%%i.txt"\n' "$nums" "$LOCAL" "$s" "$LOCAL" "$s"
        # the result container is deleted by exact name as soon as it is exported
        printf 'if exist NLWDs%s.ov del /q NLWDs%s.ov\n' "$s" "$s"
        printf 'echo ===SEED %s DONE %%time%%===\n' "$s"
      done
      printf 'echo === left in the local staging directory: & dir /b "%s"\n' "$LOCAL"
      printf 'rmdir "%s"\n' "$LOCAL"
      printf 'dir /s /a-d /t:w "%s" >"%s\\inst_after_seeds.txt"\n' "$INST" "$SRC"
      printf 'echo ===ALLDONE===\n'
      printf 'dir /b NLWD*\n'
    } | sed 's/$/\r/' > "$bat"
    printf 'wrote %s (%d lines, %d patterns)\n' "$bat" "$(wc -l < "$bat")" "${#PATTERNS[@]}"
    TMO=${TMO:-7200} submit "copy /y \"$SRC\\NLWDcap.bat\" \"$MOD\\NLWDcap.bat\" >nul & cd /d \"$MOD\" & (call NLWDcap.bat) > \"$SRC\\NLWDlog_capture.txt\" 2>&1 & echo CAPTURE_SUBMITTED_DONE"
  else
    mkdir -p "$STAGE"
    for s in $SEEDS; do
      out="$STAGE/seed-$s.txt"
      {
        printf '#!netlab-opnet-export 1\n#@tool     op_cvov\n#@mode     vector_data\n#@format   %s\n' "$FORMAT"
        printf '#@net_name %s\n#@seed     %s\n' "$NET" "$s"
        printf '#@date     %s\n' "$(date -u +%Y-%m-%dT%H:%M:%SZ)"
        printf '#@duration %s\n#@selection probe=%s\n#@sim-attrs %s\n' "$DURATION" "$NET" "$SIMATTRS_HDR"
        printf '#@command  %s ; (then one op_cvov per pattern, %d patterns, of the form) %s\n' "$(run_cmd_for "$s")" "${#PATTERNS[@]}" "$(ser_cmd_for "$s" "<i>" "<pattern i>")"
        printf "# Everything below this line is the converter's own output, unmodified.\n"
        i=1
        for p in "${PATTERNS[@]}"; do
          f="$HOSTDIR/NLWDser-s$s.$i.txt"
          if [ ! -s "$f" ]; then printf 'MISSING OR EMPTY: %s (%s)\n' "$f" "$p" >&2; else tr -d '\r' < "$f"; fi
          i=$((i + 1))
        done
      } > "$out" || exit 1
      printf 'wrote %s\n' "$out"
    done
  fi
  ;;
clean)
  # Two submissions. The first only lists; the second deletes, by exact name, what the first
  # listed - and nothing whose name does not start with NLWD or that was in the model directory
  # before the first `gen` (NLWD_BASELINE, a `dir /b /a-d` listing taken then). No wildcard ever
  # reaches del or rmdir: a wildcard also matches 8.3 short names.
  REF="${NLWD_REFROOT:-$HOME/netlab-oracles/opnet/ema/refroot/wlan-dcf-two-station}"
  BASE="${NLWD_BASELINE:?a dir /b /a-d listing of the model directory from before the first gen}"
  LST="$REF/listing_before_clean.txt"
  submit "cd /d \"$MOD\"" 'echo ===FILES' 'dir /b /a-d NLWD*' 'echo ===DIRS' 'dir /b /ad NLWD*' \
         'echo ===TREE' 'for /d %%d in (NLWD*) do (echo [%%d] & dir /b /a "%%d")' \
         'echo ===ADMINALL' "dir /s /b \"$ADM\" | findstr /i NLWD" 'echo ===END' | tr -d '\r' > "$LST"
  grep -q '^===END' "$LST" || { echo "the listing did not complete: $LST"; exit 1; }
  bat="$REF/clean.bat"
  python3 - "$LST" "$BASE" "$MOD" "$ADM" > "$bat" <<'PY' || exit 1
import re, sys
lst, base, mod, adm = sys.argv[1:5]
before = {l.strip().lower() for l in open(base, encoding='latin-1') if l.strip()}
sec, files, dirs, tree, admin, cur = None, [], [], {}, [], None
for l in open(lst):
    l = l.rstrip('\n').rstrip()
    if l.startswith('==='): sec = l; continue
    if not l or l == 'File Not Found': continue
    if sec == '===FILES': files.append(l)
    elif sec == '===DIRS': dirs.append(l)
    elif sec == '===TREE':
        m = re.fullmatch(r'\[(.+)\]', l)
        if m: cur = m.group(1); tree[cur] = []
        else: tree[cur].append(l)
    elif sec == '===ADMINALL': admin.append(l)
ok = re.compile(r'NLWD[A-Za-z0-9_.\-]*')
for n in files + dirs:
    if not ok.fullmatch(n): sys.exit('refusing a name that is not plainly ours: %r' % n)
    if n.lower() in before: sys.exit('refusing a name that was there before gen: %r' % n)
for d, inner in tree.items():
    if d not in dirs: sys.exit('a directory that was not listed: %r' % d)
    for n in inner:
        if not re.fullmatch(r'[A-Za-z0-9_.\-]+', n): sys.exit('refusing %r in %r' % (n, d))
pre = adm.lower() + '\\tmp\\'
for a in admin:
    if not (a.lower().startswith(pre) and ok.fullmatch(a[len(pre):])): sys.exit('refusing %r' % a)
out = ['cd /d "%s"' % mod]
out += ['del /q "%s"' % n for n in files]
for d in dirs:
    out += ['del /q "%s\\%s"' % (d, n) for n in tree.get(d, [])]
    out.append('rmdir "%s"' % d)
out += ['del /q "%s"' % a for a in admin]
out += ['echo ===LEFT in the model directory:', 'dir /b /a NLWD*', 'echo ===LEFT under op_admin:',
        'dir /s /b "%s" | findstr /i NLWD' % adm, 'echo ===CLEAN_END']
sys.stdout.write('\n'.join(out) + '\n')
PY
  printf 'deleting %d names, each spelled out (%s)\n' "$(grep -c '^del \|^rmdir ' "$bat")" "$bat"
  mapfile -t L < "$bat"
  submit "${L[@]}" | tr -d '\r' | tee "$REF/clean_result.txt" | sed -n '/===LEFT in/,$p'
  ;;
*) echo "usage: $0 gen | try <seed> <dur> | diag <seed> <dur> | seeds <dur> <seed>... | stage <dur> <seed>... | clean"; exit 1 ;;
esac
