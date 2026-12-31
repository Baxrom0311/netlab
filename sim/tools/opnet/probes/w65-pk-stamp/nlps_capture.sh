#!/usr/bin/env bash
# Builds and runs the netlab packet-stamp probe (finding W65) in the OPNET VM, in ONE submission.
# PROVENANCE: ours (written for netlab finding W65); kept in sim/tools/opnet/probes/w65-pk-stamp/
# and in ~/netlab-oracles/opnet/ema/src/.
#   nlps_capture.sh run     copy NLPSmk.em.c in, op_mkema it, write NLPS0, op_runsim it, then list
#                           every file named NLPS* in the model directory and delete them all
# Everything is created in C:\Users\Docker\op_models and every name starts NLPS; nothing is written
# under C:\Program Files\OPNET.  To show that, the run lists, before and after, (a) the model
# directory, (b) the user's op_admin tree, and (c) the count of files under the installation's
# models\ tree, into \\172.30.0.1\Data\export\nlps\ (host: ~/windows_share/export/nlps/).
# Output goes to stdout; the captured copy lives in sim/tools/opnet/probes/w65-pk-stamp/run.txt
# (and ~/netlab-oracles/opnet/ema/refroot/pk-stamp-w65/ with the listings).
set -u
BIN='C:\Program Files\OPNET\14.5.A\sys\pc_intel_win32\bin'
INST='C:\Program Files\OPNET\14.5.A\models'
MOD='C:\Users\Docker\op_models'
ADM='C:\Users\Docker\op_admin'
SRC='\\172.30.0.1\Data\export'
OUT='\\172.30.0.1\Data\export\nlps'
case "${1:-}" in
run)
  mkdir -p "$HOME/windows_share/export/nlps"
  rm -f "$HOME/windows_share/export/nlps/"*
  cp "$(dirname "$0")/NLPSmk.em.c" "$HOME/windows_share/export/NLPSmk.em.c"
  L=(
    "cd /d \"$MOD\""
    "dir /b /a-d \"$MOD\" >\"$OUT\\mod_before.txt\""
    "dir /s /b /a-d \"$ADM\" >\"$OUT\\admin_before.txt\" 2>nul"
    "dir /s /b /a-d \"$INST\" | find /c /v \"\" >\"$OUT\\inst_count_before.txt\""
    "echo === existing NLPS files: & dir /b NLPS* 2>nul"
    "copy /y \"$SRC\\NLPSmk.em.c\" . >nul"
    "echo === op_mkema: & \"$BIN\\op_mkema.exe\" -m NLPSmk -num_err 30"
    "echo === write: & NLPSmk.dev32.i0.em.x NLPS0"
    "echo === op_runsim: & \"$BIN\\op_runsim.exe\" -net_name NLPS0 -duration 5 -seed 11 -noprompt"
    "dir /b /a-d \"$MOD\" >\"$OUT\\mod_after.txt\""
    "dir /s /b /a-d \"$ADM\" >\"$OUT\\admin_after.txt\" 2>nul"
    "dir /s /b /a-d \"$INST\" | find /c /v \"\" >\"$OUT\\inst_count_after.txt\""
    "dir /s /b \"$INST\\NLPS*\" >\"$OUT\\inst_nlps.txt\" 2>nul"
    "echo === created (NLPS*): & dir /b NLPS*"
    # NOT `del /q NLPS*`: cmd matches a wildcard against 8.3 short names too (on 2026-12-23 the K81
    # probe's `del /q NLFD*` deleted NLENDm10P.pr.m that way); the names below are exact.

    # The K6 probe's (NLSX) exact names with this prefix; mod_after.txt shows whether the run made others.
    "for %%f in (NLPS0.dev32.i0.nt.dll NLPS0.dev32.i0.nt.dll.manifest NLPS0.dev32.i0.nt.exp NLPS0.dev32.i0.nt.lib NLPS0.dev32.i0.nt.pdb NLPS0.nt.m NLPS0N.nd.m NLPS0P.dev32.i0.pr.obj NLPS0P.pr.c NLPS0P.pr.m NLPSmk.dev32.i0.em.obj NLPSmk.dev32.i0.em.pdb NLPSmk.dev32.i0.em.x NLPSmk.dev32.i0.em.x.manifest NLPSmk.em.c) do del /q \"%%f\""
    # The two temporaries op_mkema and op_runsim leave in op_admin\tmp under this probe's names, by
    # exact name (the tools' other temporaries there, bind_err_*, so_objs.*, so_syms.*, are left
    # where the tools leave them, as for the earlier probes).
    "del /q \"$ADM\\tmp\\NLPS0P.pr.tmp.c\" 2>nul"
    "del /q \"$ADM\\tmp\\NLPSmk.em.tmp.c\" 2>nul"
    "dir /s /b /a-d \"$ADM\" >\"$OUT\\admin_cleaned.txt\" 2>nul"
    "echo === after delete: & dir /b NLPS* 2>nul"
    "dir /b /a-d \"$MOD\" >\"$OUT\\mod_cleaned.txt\""
    "echo NLPS_CAPTURE_END"
  )
  cmd=$(printf '%s\r\n' "${L[@]}")
  /home/user/bin/winrun "$cmd" 1800
  ;;
*) echo "usage: $0 run"; exit 1 ;;
esac
