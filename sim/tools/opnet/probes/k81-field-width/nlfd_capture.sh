#!/usr/bin/env bash
# Builds and runs the netlab field-width probe (finding K81) in the OPNET VM, in ONE submission.
# PROVENANCE: ours (written for netlab finding K81); kept in sim/tools/opnet/probes/k81-field-width/
# and in ~/netlab-oracles/opnet/ema/src/.
#   nlfd_capture.sh run     copy NLFDmk.em.c in, op_mkema it, write NLFD0, op_runsim it, then list
#                           every file named NLFD* in the model directory and delete them all
# Everything is created in C:\Users\Docker\op_models and every name starts NLFD; nothing is written
# under C:\Program Files\OPNET.  To show that, the run lists, before and after, (a) the model
# directory, (b) the user's op_admin tree, and (c) the count of files under the installation's
# models\ tree, into \\172.30.0.1\Data\export\nlfd\ (host: ~/windows_share/export/nlfd/).
# Output goes to stdout; the captured copy lives in sim/tools/opnet/probes/k81-field-width/run.txt
# (and ~/netlab-oracles/opnet/ema/refroot/field-width-k81/ with the listings).
set -u
BIN='C:\Program Files\OPNET\14.5.A\sys\pc_intel_win32\bin'
INST='C:\Program Files\OPNET\14.5.A\models'
MOD='C:\Users\Docker\op_models'
ADM='C:\Users\Docker\op_admin'
SRC='\\172.30.0.1\Data\export'
OUT='\\172.30.0.1\Data\export\nlfd'
case "${1:-}" in
run)
  mkdir -p "$HOME/windows_share/export/nlfd"
  rm -f "$HOME/windows_share/export/nlfd/"*
  cp "$(dirname "$0")/NLFDmk.em.c" "$HOME/windows_share/export/NLFDmk.em.c"
  L=(
    "cd /d \"$MOD\""
    "dir /b /a-d \"$MOD\" >\"$OUT\\mod_before.txt\""
    "dir /s /b /a-d \"$ADM\" >\"$OUT\\admin_before.txt\" 2>nul"
    "dir /s /b /a-d \"$INST\" | find /c /v \"\" >\"$OUT\\inst_count_before.txt\""
    "echo === existing NLFD files: & dir /b NLFD* 2>nul"
    "copy /y \"$SRC\\NLFDmk.em.c\" . >nul"
    "echo === op_mkema: & \"$BIN\\op_mkema.exe\" -m NLFDmk -num_err 30"
    "echo === write: & NLFDmk.dev32.i0.em.x NLFD0"
    "echo === op_runsim: & \"$BIN\\op_runsim.exe\" -net_name NLFD0 -duration 1 -seed 11 -noprompt"
    "dir /b /a-d \"$MOD\" >\"$OUT\\mod_after.txt\""
    "dir /s /b /a-d \"$ADM\" >\"$OUT\\admin_after.txt\" 2>nul"
    "dir /s /b /a-d \"$INST\" | find /c /v \"\" >\"$OUT\\inst_count_after.txt\""
    "dir /s /b \"$INST\\NLFD*\" >\"$OUT\\inst_nlfd.txt\" 2>nul"
    "echo === created (NLFD*): & dir /b NLFD*"
    # NOT `del /q NLFD*`: cmd matches a wildcard against 8.3 short names too, and on 2026-12-23 that
    # pattern also deleted NLENDm10P.pr.m (an earlier probe's file whose short name begins NLFD).
    # The names below are exactly what the one run created (refroot/field-width-k81/mod_after.txt).
    "for %%f in (NLFD0.dev32.i0.nt.dll NLFD0.dev32.i0.nt.dll.manifest NLFD0.dev32.i0.nt.exp NLFD0.dev32.i0.nt.lib NLFD0.dev32.i0.nt.pdb NLFD0.nt.m NLFD0N.nd.m NLFD0P.dev32.i0.pr.obj NLFD0P.pr.c NLFD0P.pr.m NLFDmk.dev32.i0.em.obj NLFDmk.dev32.i0.em.pdb NLFDmk.dev32.i0.em.x NLFDmk.dev32.i0.em.x.manifest NLFDmk.em.c) do del /q \"%%f\""
    "echo === after delete: & dir /b NLFD* 2>nul"
    "dir /b /a-d \"$MOD\" >\"$OUT\\mod_cleaned.txt\""
    "echo NLFD_CAPTURE_END"
  )
  cmd=$(printf '%s\r\n' "${L[@]}")
  /home/user/bin/winrun "$cmd" 1800
  ;;
*) echo "usage: $0 run"; exit 1 ;;
esac
