#!/usr/bin/env bash
# Builds and runs the netlab processing-gain probe (finding W29) in the OPNET VM, in ONE submission.
# PROVENANCE: ours (2026-12-23); derived from ../k88-k89-bus/nlbu_capture.sh; kept in
# sim/tools/opnet/probes/w29-proc-gain/ and in ~/netlab-oracles/opnet/ema/src/.
#   nlpg_capture.sh run     copy NLPGmk.em.c in, op_mkema it, write NLPG0 (one process model, six
#                           node models, one network), op_runsim it, then delete by exact name
#                           every file the run is known to create
# Everything is created in C:\Users\Docker\op_models (and the compilers' copies in
# C:\Users\Docker\op_admin\tmp) and every name starts NLPG; nothing is written under
# C:\Program Files\OPNET.  To show that, the run lists, before and after, (a) the model directory,
# (b) the user's op_admin tree, and (c) the count of files under the installation's models\ tree,
# into \\172.30.0.1\Data\export\nlpg\ (host: ~/windows_share/export/nlpg/).
# Output goes to stdout; the captured copy is run.txt beside this script, the listings' summary
# created.txt.
set -u
BIN='C:\Program Files\OPNET\14.5.A\sys\pc_intel_win32\bin'
INST='C:\Program Files\OPNET\14.5.A\models'
MOD='C:\Users\Docker\op_models'
ADM='C:\Users\Docker\op_admin'
SRC='\\172.30.0.1\Data\export'
OUT='\\172.30.0.1\Data\export\nlpg'
case "${1:-}" in
run)
  mkdir -p "$HOME/windows_share/export/nlpg"
  rm -f "$HOME/windows_share/export/nlpg/"*
  cp "$(dirname "$0")/NLPGmk.em.c" "$HOME/windows_share/export/NLPGmk.em.c"
  L=(
    "cd /d \"$MOD\""
    "dir /b /a-d \"$MOD\" >\"$OUT\\mod_before.txt\""
    "dir /s /b /a-d \"$ADM\" >\"$OUT\\admin_before.txt\" 2>nul"
    "dir /s /b /a-d \"$INST\" | find /c /v \"\" >\"$OUT\\inst_count_before.txt\""
    "echo === existing NLPG files: & dir /b NLPG* 2>nul"
    "copy /y \"$SRC\\NLPGmk.em.c\" . >nul"
    "echo === op_mkema: & \"$BIN\\op_mkema.exe\" -m NLPGmk -num_err 30"
    "echo === write: & NLPGmk.dev32.i0.em.x NLPG0"
    "echo === op_runsim: & \"$BIN\\op_runsim.exe\" -net_name NLPG0 -duration 20 -seed 11 -noprompt"
    "dir /b /a-d \"$MOD\" >\"$OUT\\mod_after.txt\""
    "dir /s /b /a-d \"$ADM\" >\"$OUT\\admin_after.txt\" 2>nul"
    "dir /s /b /a-d \"$INST\" | find /c /v \"\" >\"$OUT\\inst_count_after.txt\""
    "dir /s /b \"$INST\\NLPG*\" >\"$OUT\\inst_nlpg.txt\" 2>nul"
    "echo === created (NLPG*): & dir /b NLPG*"
    # NOT a wildcard delete: cmd matches a wildcard against 8.3 short names too (K81's run lost an
    # unrelated file that way).  These are the names K81's and K88's runs made, with the prefix
    # changed and six node models; anything else the run makes is in mod_after.txt.
    "for %%f in (NLPG0.dev32.i0.nt.dll NLPG0.dev32.i0.nt.dll.manifest NLPG0.dev32.i0.nt.exp NLPG0.dev32.i0.nt.lib NLPG0.dev32.i0.nt.pdb NLPG0.nt.m NLPG01N.nd.m NLPG02N.nd.m NLPG03N.nd.m NLPG04N.nd.m NLPG05N.nd.m NLPG06N.nd.m NLPG0P.dev32.i0.pr.obj NLPG0P.pr.c NLPG0P.pr.m NLPGmk.dev32.i0.em.obj NLPGmk.dev32.i0.em.pdb NLPGmk.dev32.i0.em.x NLPGmk.dev32.i0.em.x.manifest NLPGmk.em.c) do if exist \"%%f\" del /q \"%%f\""
    "echo === after delete: & dir /b NLPG* 2>nul"
    "for %%f in (NLPG0P.pr.tmp.c NLPGmk.em.tmp.c) do if exist \"$ADM\\tmp\\%%f\" del /q \"$ADM\\tmp\\%%f\""
    "dir /b /a-d \"$MOD\" >\"$OUT\\mod_cleaned.txt\""
    "dir /s /b /a-d \"$ADM\" >\"$OUT\\admin_cleaned.txt\" 2>nul"
    "echo NLPG_CAPTURE_END"
  )
  cmd=$(printf '%s\r\n' "${L[@]}")
  /home/user/bin/winrun "$cmd" 1800
  ;;
*) echo "usage: $0 run"; exit 1 ;;
esac
