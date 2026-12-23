#!/usr/bin/env bash
# Builds and runs the netlab bus-object and input-statistic probe (findings K88, K89) in the OPNET
# VM, in ONE submission.
# PROVENANCE: ours (written for netlab findings K88 and K89), modelled on
# sim/tools/opnet/probes/k81-field-width/nlfd_capture.sh; kept in
# sim/tools/opnet/probes/k88-k89-bus/.
#   nlbu_capture.sh run     copy NLBUmk.em.c in, op_mkema it, write NLBU0 (process NLBU0P, node
#                           NLBU0N, network NLBU0), op_runsim it for 7 s, then list the model
#                           directory and delete, by exact name, the files the run makes
# Everything is created in C:\Users\Docker\op_models and every name starts NLBU; nothing is written
# under C:\Program Files\OPNET.  To show that, the run lists, before and after, (a) the model
# directory, (b) the user's op_admin tree, and (c) the count of files under the installation's
# models\ tree, into \\172.30.0.1\Data\export\nlbu\ (host: ~/windows_share/export/nlbu/).
# Output goes to stdout; the captured copy is run.txt beside this script, the listings' summary
# created.txt.
set -u
BIN='C:\Program Files\OPNET\14.5.A\sys\pc_intel_win32\bin'
INST='C:\Program Files\OPNET\14.5.A\models'
MOD='C:\Users\Docker\op_models'
ADM='C:\Users\Docker\op_admin'
SRC='\\172.30.0.1\Data\export'
OUT='\\172.30.0.1\Data\export\nlbu'
case "${1:-}" in
run)
  mkdir -p "$HOME/windows_share/export/nlbu"
  rm -f "$HOME/windows_share/export/nlbu/"*
  cp "$(dirname "$0")/NLBUmk.em.c" "$HOME/windows_share/export/NLBUmk.em.c"
  L=(
    "cd /d \"$MOD\""
    "dir /b /a-d \"$MOD\" >\"$OUT\\mod_before.txt\""
    "dir /s /b /a-d \"$ADM\" >\"$OUT\\admin_before.txt\" 2>nul"
    "dir /s /b /a-d \"$INST\" | find /c /v \"\" >\"$OUT\\inst_count_before.txt\""
    "echo === existing NLBU files: & dir /b NLBU* 2>nul"
    "copy /y \"$SRC\\NLBUmk.em.c\" . >nul"
    "echo === op_mkema: & \"$BIN\\op_mkema.exe\" -m NLBUmk -num_err 30"
    "echo === write: & NLBUmk.dev32.i0.em.x NLBU0"
    "echo === op_runsim: & \"$BIN\\op_runsim.exe\" -net_name NLBU0 -duration 7 -seed 11 -noprompt"
    "dir /b /a-d \"$MOD\" >\"$OUT\\mod_after.txt\""
    "dir /s /b /a-d \"$ADM\" >\"$OUT\\admin_after.txt\" 2>nul"
    "dir /s /b /a-d \"$INST\" | find /c /v \"\" >\"$OUT\\inst_count_after.txt\""
    "dir /s /b \"$INST\\NLBU*\" >\"$OUT\\inst_nlbu.txt\" 2>nul"
    "echo === created (NLBU*): & dir /b NLBU*"
    # NOT a wildcard delete: cmd matches a wildcard against 8.3 short names too (K81's run lost an
    # unrelated file that way).  These are the names K81's run made, with its prefix changed; any
    # other file the run makes is in mod_after.txt and is removed by name afterwards.
    "for %%f in (NLBU0.dev32.i0.nt.dll NLBU0.dev32.i0.nt.dll.manifest NLBU0.dev32.i0.nt.exp NLBU0.dev32.i0.nt.lib NLBU0.dev32.i0.nt.pdb NLBU0.nt.m NLBU0N.nd.m NLBU0P.dev32.i0.pr.obj NLBU0P.pr.c NLBU0P.pr.m NLBUmk.dev32.i0.em.obj NLBUmk.dev32.i0.em.pdb NLBUmk.dev32.i0.em.x NLBUmk.dev32.i0.em.x.manifest NLBUmk.em.c) do if exist \"%%f\" del /q \"%%f\""
    "echo === after delete: & dir /b NLBU* 2>nul"
    "dir /b /a-d \"$MOD\" >\"$OUT\\mod_cleaned.txt\""
    "echo NLBU_CAPTURE_END"
  )
  cmd=$(printf '%s\r\n' "${L[@]}")
  /home/user/bin/winrun "$cmd" 1800
  ;;
*) echo "usage: $0 run"; exit 1 ;;
esac
