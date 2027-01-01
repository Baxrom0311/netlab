#!/usr/bin/env bash
# K154 case 2, visit V2 (2027-01-01): read-only exports of the installed MPLS example network and
# the router node model it uses, so that the EMA forms of the router's `MPLS Parameters` and `LDP
# Parameters` compounds, the dynamic LSP path object and the traffic mapping are copied, not guessed.
# Nothing is run. PROVENANCE: ours; the listing and clean steps are nlnf_capture.sh's
# (../node-link-fail/, ours), with the prefix NLMP. nlgen.dev32.i0.em.x is the oracle tooling's
# compiled reader (~/netlab-oracles/opnet/ema/src/nlgen.em.c, ours: Ema_Model_Read + Ema_Model_Code_Gen),
# already present in op_models.
#
#   nlmp_v2.sh check | base <tag> | gen | clean <baseline tag> <tag>
set -u
MOD='C:\Users\Docker\op_models'
ADM='C:\Users\Docker\op_admin'
INST='C:\Program Files\OPNET\14.5.A\models'
SRC='\\172.30.0.1\Data\export\nlmp2'
HOSTDIR="$HOME/windows_share/export/nlmp2"
STAGE="$HOME/netlab-oracles/opnet/ema/refroot/mpls-ldp-node-fail/v2"
submit() { local cmd; cmd=$(printf '%s\r\n' "$@"); /home/user/bin/winrun "$cmd" "${TMO:-1800}"; }
# what V2 exports: <type> <installed model> <output base>
EXPORTS=("net MPLS-LDP_with_CSPF NLMPexnet" "node ethernet2_slip8_gtwy NLMPexrtr")
case "${1:-}" in
check)
  /home/user/bin/winrun "echo NL_POLLER_OK" 30 | tr -d '\r'
  submit 'echo === running op_runsim: & tasklist | find /i /c "op_runsim"' 'echo NLMP_CHECK_END' | tr -d '\r' ;;
base)
  t=${2:?tag}; mkdir -p "$HOSTDIR"
  submit "cd /d \"$MOD\"" \
    "dir /a-d /t:w \"$MOD\" >\"$SRC\\modlong_$t.txt\"" \
    "dir /b /a-d \"$MOD\" >\"$SRC\\mod_$t.txt\"" \
    "dir /b /ad \"$MOD\" >\"$SRC\\moddirs_$t.txt\"" \
    "dir /s /b /a-d \"$ADM\" >\"$SRC\\admin_$t.txt\" 2>nul" \
    "dir /s /a-d /t:w \"$INST\" >\"$SRC\\inst_$t.txt\"" \
    "echo === NLMP names: & dir /b NLMP* 2>nul" "echo NLMP_BASE_END" | tr -d '\r' ;;
gen)
  mkdir -p "$HOSTDIR" "$STAGE"
  L=( "cd /d \"$MOD\"" )
  for e in "${EXPORTS[@]}"; do set -- $e
    L+=( "echo === nlgen $1 $2: & nlgen.dev32.i0.em.x $1 $2 $3" "if exist $3.em.c copy /y $3.em.c \"$SRC\\$3.em.c\" >nul" )
  done
  L+=( "echo NLMP_GEN_END" )
  TMO=900 submit "${L[@]}" | tr -d '\r' | tee "$HOSTDIR/gen.txt"
  for e in "${EXPORTS[@]}"; do set -- $e; [ -f "$HOSTDIR/$3.em.c" ] && cp "$HOSTDIR/$3.em.c" "$STAGE/" && echo "staged $3.em.c $(wc -l < "$STAGE/$3.em.c") lines"; done ;;
clean)
  b=${2:?baseline}; t=${3:?tag}
  "$0" base "$t-pre" >/dev/null
  L=( ); bad=0
  while IFS= read -r f; do [ -z "$f" ] && continue
    case "$f" in NLMP*) L+=( "if exist \"$MOD\\$f\" del /q \"$MOD\\$f\"" );; *) echo "REFUSED (no prefix): $f"; bad=1;; esac
  done < <(LC_ALL=C comm -13 <(tr -d '\r' <"$HOSTDIR/mod_$b.txt" | LC_ALL=C sort) <(tr -d '\r' <"$HOSTDIR/mod_$t-pre.txt" | LC_ALL=C sort))
  while IFS= read -r f; do [ -z "$f" ] && continue
    case "$f" in 'C:\Users\Docker\op_admin\tmp\'*) L+=( "if exist \"$f\" del /q \"$f\"" );; *) echo "REFUSED (op_admin): $f"; bad=1;; esac
  done < <(LC_ALL=C comm -13 <(tr -d '\r' <"$HOSTDIR/admin_$b.txt" | LC_ALL=C sort) <(tr -d '\r' <"$HOSTDIR/admin_$t-pre.txt" | LC_ALL=C sort))
  [ $bad = 1 ] && { echo "nothing deleted"; exit 1; }
  L+=( "echo NLMP_CLEAN_END" ); printf '%s\r\n' "${L[@]}" > "$HOSTDIR/clean_$t.bat"
  echo "deleting $(grep -c '^if exist' "$HOSTDIR/clean_$t.bat") names"; submit "${L[@]}" | tr -d '\r'
  "$0" base "$t-post" >/dev/null
  for k in mod admin moddirs; do echo "$k: $(diff <(tr -d '\r' <"$HOSTDIR/${k}_$b.txt" | LC_ALL=C sort) <(tr -d '\r' <"$HOSTDIR/${k}_$t-post.txt" | LC_ALL=C sort) | grep -c '^[<>]') differing from baseline"; done
  echo "modlong: $(diff <(tr -d '\r' <"$HOSTDIR/modlong_$b.txt" | grep -v 'bytes free\|File(s)') <(tr -d '\r' <"$HOSTDIR/modlong_$t-post.txt" | grep -v 'bytes free\|File(s)') | grep -c '^[<>]') differing lines (names, sizes, times)"
  echo "inst: $(diff <(tr -d '\r' <"$HOSTDIR/inst_$b.txt" | grep -v 'bytes free') <(tr -d '\r' <"$HOSTDIR/inst_$t-post.txt" | grep -v 'bytes free') | wc -l) differing lines" ;;
*) echo "usage: see the header"; exit 64 ;;
esac
