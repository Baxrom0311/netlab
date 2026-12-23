#!/usr/bin/env bash
# Builds and runs the netlab structure-field and model-mutex probe (findings K6, K110) in the OPNET VM, in ONE submission.
# PROVENANCE: ours (written for netlab findings K6 and K110); kept in sim/tools/opnet/probes/k6-struct-fields/
# and in ~/netlab-oracles/opnet/ema/src/.
#   nlsx_capture.sh run     copy NLSXmk.em.c in, op_mkema it, write NLSX0, op_runsim it, then list
#                           every file named NLSX* in the model directory and delete them all
# Everything is created in C:\Users\Docker\op_models and every name starts NLSX; nothing is written
# under C:\Program Files\OPNET.  To show that, the run lists, before and after, (a) the model
# directory, (b) the user's op_admin tree, and (c) the count of files under the installation's
# models\ tree, into \\172.30.0.1\Data\export\nlsx\ (host: ~/windows_share/export/nlsx/).
# Output goes to stdout; the captured copy lives in sim/tools/opnet/probes/k6-struct-fields/run.txt
# (and ~/netlab-oracles/opnet/ema/refroot/struct-fields-k6/ with the listings).
set -u
BIN='C:\Program Files\OPNET\14.5.A\sys\pc_intel_win32\bin'
INST='C:\Program Files\OPNET\14.5.A\models'
MOD='C:\Users\Docker\op_models'
ADM='C:\Users\Docker\op_admin'
SRC='\\172.30.0.1\Data\export'
OUT='\\172.30.0.1\Data\export\nlsx'
case "${1:-}" in
run)
  mkdir -p "$HOME/windows_share/export/nlsx"
  rm -f "$HOME/windows_share/export/nlsx/"*
  cp "$(dirname "$0")/NLSXmk.em.c" "$HOME/windows_share/export/NLSXmk.em.c"
  L=(
    "cd /d \"$MOD\""
    "dir /b /a-d \"$MOD\" >\"$OUT\\mod_before.txt\""
    "dir /s /b /a-d \"$ADM\" >\"$OUT\\admin_before.txt\" 2>nul"
    "dir /s /b /a-d \"$INST\" | find /c /v \"\" >\"$OUT\\inst_count_before.txt\""
    "echo === existing NLSX files: & dir /b NLSX* 2>nul"
    "copy /y \"$SRC\\NLSXmk.em.c\" . >nul"
    "echo === op_mkema: & \"$BIN\\op_mkema.exe\" -m NLSXmk -num_err 30"
    "echo === write: & NLSXmk.dev32.i0.em.x NLSX0"
    "echo === op_runsim: & \"$BIN\\op_runsim.exe\" -net_name NLSX0 -duration 1 -seed 11 -noprompt"
    "dir /b /a-d \"$MOD\" >\"$OUT\\mod_after.txt\""
    "dir /s /b /a-d \"$ADM\" >\"$OUT\\admin_after.txt\" 2>nul"
    "dir /s /b /a-d \"$INST\" | find /c /v \"\" >\"$OUT\\inst_count_after.txt\""
    "dir /s /b \"$INST\\NLSX*\" >\"$OUT\\inst_nlsx.txt\" 2>nul"
    "echo === created (NLSX*): & dir /b NLSX*"
    # NOT `del /q NLSX*`: cmd matches a wildcard against 8.3 short names too (on 2026-12-23 the K81
    # probe's `del /q NLFD*` deleted NLENDm10P.pr.m that way); the names below are exact.

    # The K81 run's exact names with this prefix; mod_after.txt shows whether the run made others.
    "for %%f in (NLSX0.dev32.i0.nt.dll NLSX0.dev32.i0.nt.dll.manifest NLSX0.dev32.i0.nt.exp NLSX0.dev32.i0.nt.lib NLSX0.dev32.i0.nt.pdb NLSX0.nt.m NLSX0N.nd.m NLSX0P.dev32.i0.pr.obj NLSX0P.pr.c NLSX0P.pr.m NLSXmk.dev32.i0.em.obj NLSXmk.dev32.i0.em.pdb NLSXmk.dev32.i0.em.x NLSXmk.dev32.i0.em.x.manifest NLSXmk.em.c) do del /q \"%%f\""
    "echo === after delete: & dir /b NLSX* 2>nul"
    "dir /b /a-d \"$MOD\" >\"$OUT\\mod_cleaned.txt\""
    "echo NLSX_CAPTURE_END"
  )
  cmd=$(printf '%s\r\n' "${L[@]}")
  /home/user/bin/winrun "$cmd" 1800
  ;;
*) echo "usage: $0 run"; exit 1 ;;
esac
