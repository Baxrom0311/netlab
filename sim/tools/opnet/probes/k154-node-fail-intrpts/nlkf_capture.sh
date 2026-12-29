#!/usr/bin/env bash
# Builds and runs the netlab node-failure interrupt probe (findings K154 and K152) in the OPNET VM,
# in ONE submission.  NOT YET RUN (written 2026-12-28, to be batched with the K150, K153 and K2
# probes).
# PROVENANCE: ours (written for netlab finding K154), a copy of
# sim/tools/opnet/probes/k88-k89-bus/nlbu_capture.sh with its prefix changed and the run's
# duration set to 3 s; kept in sim/tools/opnet/probes/k154-node-fail-intrpts/.
#   nlkf_capture.sh run     copy NLKFmk.em.c in, op_mkema it, write NLKF0 (process NLKF0P, node
#                           NLKF0N, network NLKF0), op_runsim it for 3 s, then list the model
#                           directory and delete, by exact name, the files the run makes
# Everything is created in C:\Users\Docker\op_models and every name starts NLKF; nothing is written
# under C:\Program Files\OPNET.  To show that, the run lists, before and after, (a) the model
# directory, (b) the user's op_admin tree, and (c) the count of files under the installation's
# models\ tree, into \\172.30.0.1\Data\export\nlkf\ (host: ~/windows_share/export/nlkf/).
# Output goes to stdout; keep the captured copy as run.txt beside this script and the listings'
# summary as created.txt, as the K88 probe does.
set -u
BIN='C:\Program Files\OPNET\14.5.A\sys\pc_intel_win32\bin'
INST='C:\Program Files\OPNET\14.5.A\models'
MOD='C:\Users\Docker\op_models'
ADM='C:\Users\Docker\op_admin'
SRC='\\172.30.0.1\Data\export'
OUT='\\172.30.0.1\Data\export\nlkf'
case "${1:-}" in
run)
  mkdir -p "$HOME/windows_share/export/nlkf"
  rm -f "$HOME/windows_share/export/nlkf/"*
  cp "$(dirname "$0")/NLKFmk.em.c" "$HOME/windows_share/export/NLKFmk.em.c"
  L=(
    "cd /d \"$MOD\""
    "dir /b /a-d \"$MOD\" >\"$OUT\\mod_before.txt\""
    "dir /s /b /a-d \"$ADM\" >\"$OUT\\admin_before.txt\" 2>nul"
    "dir /s /b /a-d \"$INST\" | find /c /v \"\" >\"$OUT\\inst_count_before.txt\""
    "echo === existing NLKF files: & dir /b NLKF* 2>nul"
    "copy /y \"$SRC\\NLKFmk.em.c\" . >nul"
    "echo === op_mkema: & \"$BIN\\op_mkema.exe\" -m NLKFmk -num_err 30"
    "echo === write: & NLKFmk.dev32.i0.em.x NLKF0"
    "echo === op_runsim: & \"$BIN\\op_runsim.exe\" -net_name NLKF0 -duration 3 -seed 11 -noprompt"
    "dir /b /a-d \"$MOD\" >\"$OUT\\mod_after.txt\""
    "dir /s /b /a-d \"$ADM\" >\"$OUT\\admin_after.txt\" 2>nul"
    "dir /s /b /a-d \"$INST\" | find /c /v \"\" >\"$OUT\\inst_count_after.txt\""
    "dir /s /b \"$INST\\NLKF*\" >\"$OUT\\inst_nlkf.txt\" 2>nul"
    "echo === created (NLKF*): & dir /b NLKF*"
    # NOT a wildcard delete: cmd matches a wildcard against 8.3 short names too (K81's run lost an
    # unrelated file that way).  These are the names K81's run made, with its prefix changed; any
    # other file the run makes is in mod_after.txt and is removed by name afterwards.
    "for %%f in (NLKF0.dev32.i0.nt.dll NLKF0.dev32.i0.nt.dll.manifest NLKF0.dev32.i0.nt.exp NLKF0.dev32.i0.nt.lib NLKF0.dev32.i0.nt.pdb NLKF0.nt.m NLKF0N.nd.m NLKF0P.dev32.i0.pr.obj NLKF0P.pr.c NLKF0P.pr.m NLKFmk.dev32.i0.em.obj NLKFmk.dev32.i0.em.pdb NLKFmk.dev32.i0.em.x NLKFmk.dev32.i0.em.x.manifest NLKFmk.em.c) do if exist \"%%f\" del /q \"%%f\""
    "echo === after delete: & dir /b NLKF* 2>nul"
    "dir /b /a-d \"$MOD\" >\"$OUT\\mod_cleaned.txt\""
    "echo NLKF_CAPTURE_END"
  )
  cmd=$(printf '%s\r\n' "${L[@]}")
  /home/user/bin/winrun "$cmd" 1800
  ;;
*) echo "usage: $0 run"; exit 1 ;;
esac
