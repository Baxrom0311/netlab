#!/usr/bin/env bash
# fetch_nets.sh - the guard sweep's VM visit (approved 2027-01-02): read-only copies of the network
# and node models the case generators wrote into op_models, for ntm_attr_check.py. Nothing is written
# to op_models; nothing runs Ema, op_mko or a simulation; nothing is deleted.
#
#   fetch_nets.sh base <tag>   listings with sizes and write times: op_models (files, dirs),
#                              op_admin (recursive) and the installation (recursive)
#   fetch_nets.sh copy         every NL*.nt.m and NL*.nd.m of op_models, its SHA-256 on the VM
#                              (certutil), copied straight to the share
#   fetch_nets.sh copyone <f>  the same for one named file (the coax case's NETLAB-ethcoax4.nt.m)
#   fetch_nets.sh diff <a> <b> the listings of two tags compared
#
# PROVENANCE: ours (2027-01-02), the listing lines of cap7.sh (probes/wlan-pcf-vs-dcf/).
set -u
export LC_ALL=C
INST='C:\Program Files\OPNET\14.5.A\models'
MOD='C:\Users\Docker\op_models'
ADM='C:\Users\Docker\op_admin'
SUB=guardnets
SRC="\\\\172.30.0.1\\Data\\export\\$SUB"
H="$HOME/windows_share/export/$SUB"
mkdir -p "$H"
submit() { local t=$1; shift; /home/user/bin/winrun "$(printf '%s\r\n' "$@")" "$t" | tr -d '\r'; }
case "${1:-}" in
base)
  t=${2:?tag}
  submit 600 "cd /d \"$MOD\"" \
    "dir /a-d /t:w \"$MOD\" >\"$SRC\\mod_$t.txt\"" "dir /ad /t:w \"$MOD\" >\"$SRC\\moddirs_$t.txt\"" \
    "dir /s /a-d /t:w \"$ADM\" >\"$SRC\\admin_$t.txt\" 2>nul" "dir /s /a-d /t:w \"$INST\" >\"$SRC\\inst_$t.txt\"" \
    "echo GUARD_BASE_END"
  ;;
copy)
  L=( "cd /d \"$MOD\"" "dir /b /a-d NL*.nt.m NL*.nd.m >\"$SRC\\files.txt\""
      "for %%f in (NL*.nt.m NL*.nd.m) do certutil -hashfile \"%%f\" SHA256 >>\"$SRC\\sha_vm.txt\""
      "for %%f in (NL*.nt.m NL*.nd.m) do copy /y \"%%f\" \"$SRC\\%%f\" >nul"
      "echo GUARD_COPY_END" )
  : > "$H/sha_vm.txt"
  submit 1200 "${L[@]}"
  ;;
copyone)
  f=${2:?file name in op_models}
  submit 300 "cd /d \"$MOD\"" "certutil -hashfile \"$f\" SHA256 >>\"$SRC\\sha_vm.txt\"" \
    "copy /y \"$f\" \"$SRC\\$f\" >nul" "echo $f>>\"$SRC\\files.txt\"" "echo GUARD_COPYONE_END"
  ;;
diff)
  a=${2:?}; b=${3:?}
  for k in mod moddirs admin inst; do
    echo "$k: $(diff <(tr -d '\r' <"$H/${k}_$a.txt" | grep -v 'bytes free') <(tr -d '\r' <"$H/${k}_$b.txt" | grep -v 'bytes free') | grep -c '^[<>]') differing lines"
  done
  ;;
*) sed -n '2,12p' "$0"; exit 64 ;;
esac
