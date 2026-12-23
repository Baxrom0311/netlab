#!/usr/bin/env bash
# Builds and runs the netlab position and distribution-name probe in the OPNET VM, in ONE submission.
# PROVENANCE: ours (2026-12-23, op_ima_obj_pos_get and prg_tfile_name_list_get); derived from
# ../k81-field-width/nlfd_capture.sh; kept in sim/tools/opnet/probes/geo-pdf/.
#   nlgq_capture.sh run     copy NLGQmk.em.c in, op_mkema it, write NLGQ0, op_runsim it, then list
#                           the model directory and delete, BY EXACT NAME, what such a run creates
# Everything is created in C:\Users\Docker\op_models and every name starts NLGQ; nothing is written
# under C:\Program Files\OPNET.  To show that, the run lists, before and after, (a) the model
# directory, (b) the user's op_admin tree, and (c) the count of files under the installation's
# models\ tree, into \\172.30.0.1\Data\export\nlgq\ (host: ~/windows_share/export/nlgq/).
# Output goes to stdout; the captured copy lives in sim/tools/opnet/probes/geo-pdf/run.txt
# (and ~/netlab-oracles/opnet/ema/refroot/geo-pdf/ with the listings).
set -u
BIN='C:\Program Files\OPNET\14.5.A\sys\pc_intel_win32\bin'
INST='C:\Program Files\OPNET\14.5.A\models'
MOD='C:\Users\Docker\op_models'
ADM='C:\Users\Docker\op_admin'
SRC='\\172.30.0.1\Data\export'
OUT='\\172.30.0.1\Data\export\nlgq'
case "${1:-}" in
run)
  mkdir -p "$HOME/windows_share/export/nlgq"
  rm -f "$HOME/windows_share/export/nlgq/"*
  cp "$(dirname "$0")/NLGQmk.em.c" "$HOME/windows_share/export/NLGQmk.em.c"
  L=(
    "cd /d \"$MOD\""
    "dir /b /a-d \"$MOD\" >\"$OUT\\mod_before.txt\""
    "dir /s /b /a-d \"$ADM\" >\"$OUT\\admin_before.txt\" 2>nul"
    "dir /s /b /a-d \"$INST\" | find /c /v \"\" >\"$OUT\\inst_count_before.txt\""
    "echo === existing NLGQ files: & dir /b NLGQ* 2>nul"
    "copy /y \"$SRC\\NLGQmk.em.c\" . >nul"
    "echo === op_mkema: & \"$BIN\\op_mkema.exe\" -m NLGQmk -num_err 30"
    "echo === write: & NLGQmk.dev32.i0.em.x NLGQ0"
    "echo === op_runsim: & \"$BIN\\op_runsim.exe\" -net_name NLGQ0 -duration 1 -seed 11 -noprompt"
    "dir /b /a-d \"$MOD\" >\"$OUT\\mod_after.txt\""
    "dir /s /b /a-d \"$ADM\" >\"$OUT\\admin_after.txt\" 2>nul"
    "dir /s /b /a-d \"$INST\" | find /c /v \"\" >\"$OUT\\inst_count_after.txt\""
    "dir /s /b \"$INST\\NLGQ*\" >\"$OUT\\inst_nlgq.txt\" 2>nul"
    "echo === created (NLGQ*): & dir /b NLGQ*"
    # NOT a wildcard delete: cmd matches a wildcard against 8.3 short names too, and on 2026-12-23
    # `del /q NLFD*` also deleted NLENDm10P.pr.m. The names below are what the K81 run of the same
    # shape created (refroot/field-width-k81/mod_after.txt), renamed; anything else is left and listed.
    "for %%f in (NLGQ0.dev32.i0.nt.dll NLGQ0.dev32.i0.nt.dll.manifest NLGQ0.dev32.i0.nt.exp NLGQ0.dev32.i0.nt.lib NLGQ0.dev32.i0.nt.pdb NLGQ0.nt.m NLGQ0N.nd.m NLGQ0P.dev32.i0.pr.obj NLGQ0P.pr.c NLGQ0P.pr.m NLGQmk.dev32.i0.em.obj NLGQmk.dev32.i0.em.pdb NLGQmk.dev32.i0.em.x NLGQmk.dev32.i0.em.x.manifest NLGQmk.em.c) do del /q \"%%f\""
    "echo === after delete: & dir /b NLGQ* 2>nul"
    "dir /b /a-d \"$MOD\" >\"$OUT\\mod_cleaned.txt\""
    "echo NLGQ_CAPTURE_END"
  )
  cmd=$(printf '%s\r\n' "${L[@]}")
  /home/user/bin/winrun "$cmd" 1800
  ;;
*) echo "usage: $0 run"; exit 1 ;;
esac
