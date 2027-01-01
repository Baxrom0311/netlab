#!/usr/bin/env bash
# Restore of what K154 case 2 visit V3 (2027-01-01) changed outside op_models. NOT RUN until the
# owner's go, relayed by the coordinator.
# PROVENANCE: ours (2027-01-01). The kit is the coordinator's: eight files extracted read-only, with
# their timestamps, from the stopped VM image of 2026-12-21, at
# /home/user/netlab-oracles/opnet/restore-mpls-v3/ (std_mpls/, op_admin_tmp/, SHA256SUMS).
# The listing and submission helpers are nlmp_v3.sh's (ours).
#
#   nlmp_restore.sh show      print the batch `run` submits; touches nothing
#   nlmp_restore.sh run       stage the 8 files on the share (mtimes kept), check their SHA-256 there,
#                             then ONE batch: copy the 6 std\mpls files and the 2 op_admin\tmp files
#                             back by exact name, set each one's LastWriteTimeUtc to the kit's, delete
#                             mpls_config.dev32.i0.pr.obj and mpls_config.pr.c from std\mpls by exact
#                             name, read back the SHA-256 and the UTC write time of the 8; nothing else
#   nlmp_restore.sh verify    fresh listings (tag r1), compared with the pre-V3 base v3b: the
#                             installation (name, size, write time), op_models (names, and names,
#                             sizes and times), its directories and op_admin; the 8 hashes compared
#                             with SHA256SUMS; every count must be 0. Also reads (never writes)
#                             op_admin\tmp\mpls_config.pr.tmp.c: size, UTC write time, SHA-256 - it is
#                             not in the 2026-12-21 image, so its bytes cannot be restored
set -u
KIT=/home/user/netlab-oracles/opnet/restore-mpls-v3
INSTM='C:\Program Files\OPNET\14.5.A\models\std\mpls'
ADMT='C:\Users\Docker\op_admin\tmp'
SUB=nlmp3r
SRC="\\\\172.30.0.1\\Data\\export\\$SUB"
HOSTDIR="$HOME/windows_share/export/$SUB"
V3DIR="$HOME/windows_share/export/nlmp3"      # where the base v3b listings are
HERE=$(cd "$(dirname "$0")" && pwd)
STD=(mpls_discovery_mgr.pr.m mpls_discovery_mgr.pr.c mpls_discovery_mgr.dev32.i0.pr.obj
     mpls_ldp_mgr.pr.m mpls_ldp_mgr.pr.c mpls_ldp_mgr.dev32.i0.pr.obj)
TMPF=(mpls_discovery_mgr.pr.tmp.c mpls_ldp_mgr.pr.tmp.c)
DEL=(mpls_config.dev32.i0.pr.obj mpls_config.pr.c)
submit() { local cmd; cmd=$(printf '%s\r\n' "$@"); /home/user/bin/winrun "$cmd" "${TMO:-1800}"; }
utc() { date -u -d "@$(stat -c %.7Y "$1")" +%Y-%m-%dT%H:%M:%S.%7NZ; }   # the kit's mtime, UTC, 100 ns

# One PowerShell line per file: set LastWriteTimeUtc from the kit, then print it back with the hash.
ps_set() {   # <windows path> <utc iso>
  printf '%s\n' "powershell -NoProfile -Command \"\$f='$1'; (Get-Item -LiteralPath \$f).LastWriteTimeUtc=[DateTime]::Parse('$2',[Globalization.CultureInfo]::InvariantCulture,[Globalization.DateTimeStyles]::RoundtripKind); \$i=Get-Item -LiteralPath \$f; 'NLMPR '+\$i.Name+' '+\$i.Length+' '+\$i.LastWriteTimeUtc.ToString('o')+' '+(Get-FileHash -Algorithm SHA256 -LiteralPath \$f).Hash.ToLower()\""
}

ps_read() {   # <windows path>: name, size, UTC write time; reads only
  printf '%s' "powershell -NoProfile -Command \"\$i=Get-Item -LiteralPath '$1'; 'NLMPRB '+\$i.Name+' '+\$i.Length+' '+\$i.LastWriteTimeUtc.ToString('o')\""
}

run_bat() {
  local f
  printf '%s\n' "@echo off"
  # refuse, writing nothing, unless the two V3 leftovers are there and the share holds all 8
  for f in "${DEL[@]}"; do printf '%s\n' "if not exist \"$INSTM\\$f\" (echo === REFUSED: $f not in std\\mpls; nothing written & goto NLMPR_END)"; done
  for f in "${STD[@]}" "${TMPF[@]}"; do printf '%s\n' "if not exist \"$SRC\\$f\" (echo === REFUSED: $f not staged; nothing written & goto NLMPR_END)"; done
  printf '%s\n' "powershell -NoProfile -Command \"'NLMPR_PS '+\$PSVersionTable.PSVersion\" || (echo === REFUSED: no PowerShell; nothing written & goto NLMPR_END)"
  for f in "${STD[@]}"; do printf '%s\n' "copy /y \"$SRC\\$f\" \"$INSTM\\$f\" >nul && echo copied std\\mpls\\$f"; done
  for f in "${TMPF[@]}"; do printf '%s\n' "copy /y \"$SRC\\$f\" \"$ADMT\\$f\" >nul && echo copied op_admin\\tmp\\$f"; done
  for f in "${STD[@]}"; do ps_set "$INSTM\\$f" "$(utc "$KIT/std_mpls/$f")"; done
  for f in "${TMPF[@]}"; do ps_set "$ADMT\\$f" "$(utc "$KIT/op_admin_tmp/$f")"; done
  # a second reading of each hash, independent of PowerShell's Get-FileHash (PowerShell 4 and later)
  for f in "${STD[@]}"; do printf '%s\n' "echo NLMPR_CERTUTIL $f & certutil -hashfile \"$INSTM\\$f\" SHA256 | find /v \":\""; done
  for f in "${TMPF[@]}"; do printf '%s\n' "echo NLMPR_CERTUTIL $f & certutil -hashfile \"$ADMT\\$f\" SHA256 | find /v \":\""; done
  for f in "${DEL[@]}"; do printf '%s\n' "if exist \"$INSTM\\$f\" (del /q \"$INSTM\\$f\" & echo deleted std\\mpls\\$f)"; done
  printf '%s\n' ":NLMPR_END" "echo NLMPR_END"
}

case "${1:-}" in
show) run_bat ;;
run)
  (cd "$KIT" && sha256sum -c --quiet SHA256SUMS) || { echo "the kit does not match its SHA256SUMS"; exit 1; }
  mkdir -p "$HOSTDIR"; chmod 0777 "$HOSTDIR"
  for f in "${STD[@]}"; do cp -p "$KIT/std_mpls/$f" "$HOSTDIR/$f"; done
  for f in "${TMPF[@]}"; do cp -p "$KIT/op_admin_tmp/$f" "$HOSTDIR/$f"; done
  for f in "${STD[@]}"; do echo "$(sha256sum < "$HOSTDIR/$f" | cut -d' ' -f1)  std_mpls/$f"; done > "$HOSTDIR/staged.sums"
  for f in "${TMPF[@]}"; do echo "$(sha256sum < "$HOSTDIR/$f" | cut -d' ' -f1)  op_admin_tmp/$f"; done >> "$HOSTDIR/staged.sums"
  cmp -s <(sort -k2 "$HOSTDIR/staged.sums") <(sort -k2 "$KIT/SHA256SUMS") || { echo "staged copies differ from the kit"; exit 1; }
  run_bat | sed 's/$/\r/' > "$HOSTDIR/NLMPrestore.bat"
  TMO=900 submit "call \"$SRC\\NLMPrestore.bat\"" | tr -d '\r' | tee "$HOSTDIR/restore.txt" ;;
verify)
  t=r1
  # Read-only readbacks. The VM's PowerShell is 2.0 (restore.txt: NLMPR_PS 2.0), which has no
  # Get-FileHash: times and sizes come from PowerShell, hashes from certutil.
  RB=( )
  for f in "${STD[@]}"; do RB+=( "$(ps_read "$INSTM\\$f")" "echo NLMPR_CERTUTIL $f & certutil -hashfile \"$INSTM\\$f\" SHA256 | find /v \":\"" ); done
  for f in "${TMPF[@]}"; do RB+=( "$(ps_read "$ADMT\\$f")" "echo NLMPR_CERTUTIL $f & certutil -hashfile \"$ADMT\\$f\" SHA256 | find /v \":\"" ); done
  RB+=( "$(ps_read "$ADMT\\mpls_config.pr.tmp.c")" "echo NLMPR_CERTUTIL mpls_config.pr.tmp.c & certutil -hashfile \"$ADMT\\mpls_config.pr.tmp.c\" SHA256 | find /v \":\"" )
  submit "dir /a-d /t:w \"C:\\Users\\Docker\\op_models\" >\"$SRC\\modlong_$t.txt\"" \
    "dir /b /a-d \"C:\\Users\\Docker\\op_models\" >\"$SRC\\mod_$t.txt\"" \
    "dir /b /ad \"C:\\Users\\Docker\\op_models\" >\"$SRC\\moddirs_$t.txt\"" \
    "dir /s /b /a-d \"C:\\Users\\Docker\\op_admin\" >\"$SRC\\admin_$t.txt\" 2>nul" \
    "dir /s /a-d /t:w \"C:\\Program Files\\OPNET\\14.5.A\\models\" >\"$SRC\\inst_$t.txt\"" \
    "${RB[@]}" \
    "echo NLMPR_VERIFY_END" | tr -d '\r' | tee "$HOSTDIR/verify.txt"
  for k in mod admin moddirs; do echo "$k: $(diff <(tr -d '\r' <"$V3DIR/${k}_v3b.txt" | LC_ALL=C sort) <(tr -d '\r' <"$HOSTDIR/${k}_$t.txt" | LC_ALL=C sort) | grep -c '^[<>]') differing from the pre-V3 base"; done
  echo "modlong: $(diff <(tr -d '\r' <"$V3DIR/modlong_v3b.txt" | grep -v 'bytes free\|File(s)') <(tr -d '\r' <"$HOSTDIR/modlong_$t.txt" | grep -v 'bytes free\|File(s)') | grep -c '^[<>]') differing lines (names, sizes, times)"
  echo "inst: $(diff <(tr -d '\r' <"$V3DIR/inst_v3b.txt" | grep -v 'bytes free') <(tr -d '\r' <"$HOSTDIR/inst_$t.txt" | grep -v 'bytes free') | grep -c '^[<>]') differing lines (names, sizes, write times)"
  # the 8 files read back by verify: size and UTC time (PowerShell), SHA-256 (certutil), against the kit
  bad=0
  while read -r h rel; do
    f=${rel#*/}
    line=$(grep -a "^NLMPRB $f " "$HOSTDIR/verify.txt" | tail -1)
    got_n=$(awk '{print $3}' <<<"$line"); got_t=$(awk '{print $4}' <<<"$line")
    got_h=$(tr -d '\r' < "$HOSTDIR/verify.txt" | awk -v f="$f" '$0=="NLMPR_CERTUTIL "f" "{getline; gsub(/ /,""); print; exit}')
    want_t=$(utc "$KIT/$rel"); want_n=$(stat -c %s "$KIT/$rel")
    if [ "$got_h" = "$h" ] && [ "${got_t%Z}" = "${want_t%Z}" ] && [ "$got_n" = "$want_n" ]; then echo "ok  $rel $got_n $got_t"; else echo "BAD $rel: got n=$got_n t=$got_t h=$got_h; want $want_n $want_t $h"; bad=1; fi
  done < "$KIT/SHA256SUMS"
  echo "mpls_config.pr.tmp.c (read only): $(grep -a '^NLMPRB mpls_config.pr.tmp.c ' "$HOSTDIR/verify.txt" | tail -1) sha256 $(tr -d '\r' < "$HOSTDIR/verify.txt" | awk '$0=="NLMPR_CERTUTIL mpls_config.pr.tmp.c "{getline; gsub(/ /,""); print; exit}')"
  echo "restored files: $([ $bad = 0 ] && echo 'all 8 match the kit (size, UTC write time, SHA-256)' || echo 'MISMATCH')" ;;
*) echo "usage: see the header of $0"; exit 64 ;;
esac
