#!/bin/bash
# test_land_check.sh <land_check.sh>: the landing checks against a throwaway repository whose tree
# holds a ledger, a findings register and stand-ins for the three --check tools. Cases: a clean
# merge, a merge that took one side's ledger and lost the other side's row, a duplicate heading,
# true attribution lines (commit trailer, pull-request body) and "regenerated with", which is not one.
# PROVENANCE: ours.
set -u
LC=$(cd "$(dirname "$1")" && pwd -P)/$(basename "$1")
SELF=$(cd "$(dirname "$0")" && pwd -P)/$(basename "$0")
# The caller's environment stops here: GIT_DIR, GIT_WORK_TREE, GIT_INDEX_FILE and the like (a git
# hook or a worktree script has them exported) would point every git command of the throwaway
# repository and of land_check.sh elsewhere, and the caller's git configuration (commit.gpgsign,
# hooks) would reach its commits. GATES_*, NL_*: land_check.sh reads none, cleared as test_gates.sh
# clears them. The last case runs the suite again with them set.
for v in $(compgen -e); do case $v in GIT_*|GATES_*|NL_*) unset "$v" ;; esac; done
export GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_NOSYSTEM=1
pass=0; bad=0
scratch=$(mktemp -d "${TMPDIR:-/tmp}/test_land_check.XXXXXX"); trap 'rm -rf "$scratch"' EXIT
export TMPDIR=$scratch
check() {  # check <name> <expected status> <text the output must hold> <command...>
  local name=$1 want=$2 text=$3; shift 3
  local out rc
  out=$("$@" 2>&1); rc=$?
  if [ "$rc" = "$want" ] && grep -qF -- "$text" <<< "$out"; then
    echo "ok   $name"; pass=$((pass+1))
  else
    echo "FAIL $name: exit $rc (expected $want), wanted '$text', output:"; sed 's/^/     /' <<< "$out"; bad=$((bad+1))
  fi
}
lacks() {  # lacks <name> <text the output must not hold> <command...>: and exits 0
  local name=$1 text=$2; shift 2
  local out rc
  out=$("$@" 2>&1); rc=$?
  if [ "$rc" = 0 ] && ! grep -qF -- "$text" <<< "$out"; then
    echo "ok   $name"; pass=$((pass+1))
  else
    echo "FAIL $name: exit $rc (expected 0), must not hold '$text', output:"; sed 's/^/     /' <<< "$out"; bad=$((bad+1))
  fi
}

R=$scratch/repo; mkdir -p "$R"; cd "$R" || exit 1
g() { git -c user.name=t -c user.email=t@example.invalid "$@"; }
g init -q -b main .
mkdir -p sim/tools/audit sim/tools/opnet sim/docs
stub() { printf 'import sys\nprint("%s")\nsys.exit(%s)\n' "$2" "$3" > "$1"; }
stub sim/tools/audit/figure_provenance.py "all 2 ledger rows match" 0
stub sim/tools/audit/findings_count.py "declared 1, counted 1" 0
stub sim/tools/opnet/bulk_import.py "ok docs/bulk-import.md is current" 0
L=sim/tools/audit/figure_provenance_ledger.tsv
row() { printf '%s\t%s\tB\t-\t%s\tevidence %s\t%012d\n' "$1" "$2" "$3" "$3" "$2"; }
{ echo "# ledger"; row sim/docs/a.md 10 first; row sim/docs/a.md 20 second; } > $L
printf '# register\n    open findings: 1\n### K1 one\n### K2 two\n### W1 three\n' > sim/docs/reference-findings.md
g add -A && g commit -qm "base"
g checkout -q -b side
row sim/docs/b.md 5 "side row" >> $L
g commit -qam "side: a figure on b.md"
g checkout -q main
{ head -n 1 $L; row sim/docs/c.md 7 "main row"; tail -n +2 $L; } > $L.new && mv $L.new $L
g commit -qam "main: a figure on c.md"
# The merges, as land.sh makes them: main into the branch, detached.
g checkout -q --detach side
g merge -q --no-ff main -m "merge main into side" >/dev/null && CLEAN=$(git rev-parse HEAD)
g checkout -q --detach side
g merge -q --no-ff --no-commit main >/dev/null 2>&1; git checkout main -- $L; g commit -qm "merge main into side, took main's ledger"
LOST=$(git rev-parse HEAD)
g checkout -q --detach "$CLEAN"
printf '### K2 two, again\n' >> sim/docs/reference-findings.md
g commit -qam "a second K2" && DUP=$(git rev-parse HEAD)
g checkout -q --detach "$CLEAN"
g commit -q --allow-empty -m "fix the table" -m "Co-Authored-By: Somebody <noreply@anthropic.com>" && ATTR=$(git rev-parse HEAD)
g checkout -q --detach "$CLEAN"
g commit -q --allow-empty -m "docs: bulk-import.md regenerated with bulk_import.py" \
  -m "The tables were regenerated with Claude's table tool notes in mind; co-authored-byline is a word." && REGEN=$(git rev-parse HEAD)
g checkout -q --detach "$CLEAN"
stub sim/tools/audit/findings_count.py "declared 2, counted 3" 1
g commit -qam "a register that miscounts" && MISCOUNT=$(git rev-parse HEAD)
g checkout -q --detach "$CLEAN"
git rm -q sim/tools/opnet/bulk_import.py && g commit -qm "no bulk tool" && NOBULK=$(git rev-parse HEAD)
printf 'land_check: a title\n' > "$scratch/t-ok"
printf 'What it does.\n\nThe docs were regenerated with bulk_import.py.\n' > "$scratch/b-ok"
printf 'What it does.\n\n\xf0\x9f\xa4\x96 Generated with [Claude Code](https://claude.com/claude-code)\n' > "$scratch/b-attr"
g checkout -q main   # HEAD is none of the commits checked: each run makes and removes a worktree

check "no arguments: usage"            2 "usage: land_check.sh <merge-sha>"       "$LC"
check "unknown commit"                 2 "names no commit"                        "$LC" no-such-ref-xyz
check "unknown option"                 2 "unknown argument '--frobnicate'"        "$LC" "$CLEAN" --frobnicate
check "missing --text file"            2 "is not a readable file"                 "$LC" "$CLEAN" --text "$scratch/nope"
check "clean merge passes"             0 "land_check: PASS"                       "$LC" "$CLEAN" --main main
check "clean merge: ledger union"      0 "ledger       PASS  no row either parent added is missing (2 parents" "$LC" "$CLEAN" --main main
check "clean merge: six summary lines" 0 "attribution  PASS  none in 2 commit messages of main..${CLEAN:0:8}, 0 --text files" "$LC" "$CLEAN" --main main
check "lost ledger row fails"          1 "ledger       FAIL  1 rows lost: 1 added on parent 1" "$LC" "$LOST" --main main
check "lost ledger row is named"       1 "sim/docs/b.md	B	-	side row"  "$LC" "$LOST" --main main
check "lost ledger row: last line"     1 "land_check: FAIL (${LOST:0:8}): ledger"  "$LC" "$LOST" --main main
check "duplicate heading fails"        1 "headings     FAIL  twice in sim/docs/reference-findings.md: K2" "$LC" "$DUP" --main main
check "duplicate heading: one parent"  1 "ledger       SKIP  ${DUP:0:8} has one parent" "$LC" "$DUP" --main main
check "attribution trailer fails"      1 "attribution  FAIL  1 lines in 3 commit messages" "$LC" "$ATTR" --main main
check "attribution trailer is named"   1 "${ATTR:0:8} message line 3:Co-Authored-By: Somebody" "$LC" "$ATTR" --main main
check "attribution in a --text file"   1 "$scratch/b-attr:3:" "$LC" "$CLEAN" --main main --text "$scratch/t-ok" --text "$scratch/b-attr"
check "regenerated with passes"        0 "land_check: PASS"                       "$LC" "$REGEN" --main main --text "$scratch/t-ok" --text "$scratch/b-ok"
lacks "regenerated with: no hit"       "attribution|"                             "$LC" "$REGEN" --main main --text "$scratch/t-ok" --text "$scratch/b-ok"
check "a failing tool fails"           1 "findings     FAIL  sim/tools/audit/findings_count.py --check exit 1: declared 2, counted 3" "$LC" "$MISCOUNT" --main main
check "a failing tool: others still run" 1 "attribution  PASS"                    "$LC" "$MISCOUNT" --main main
check "a missing tool fails"           1 "bulk         FAIL  sim/tools/opnet/bulk_import.py is not in the tree" "$LC" "$NOBULK" --main main
check "landed merge: second side"      0 "of ${CLEAN:0:8}^1..${CLEAN:0:8} (already in $CLEAN)" "$LC" "$CLEAN" --main "$CLEAN"
if git worktree list | grep -q land-check; then echo "FAIL worktrees left behind:"; git worktree list; bad=$((bad+1))
else echo "ok   every worktree removed"; pass=$((pass+1)); fi
# In place: the checkout's HEAD is the commit and it has no tracked change.
g checkout -q --detach "$DUP"
check "in place when HEAD is the commit" 1 "tree $R"                              "$LC" "$DUP" --main main
echo "x" >> sim/docs/reference-findings.md
check "a worktree when HEAD is dirty"  1 "tree $scratch/land-check-"              "$LC" "$DUP" --main main
git checkout -q -- sim/docs/reference-findings.md

# The suite once more, in a caller's environment that would change every case it reached.
if [ -z "${TEST_LAND_CHECK_NESTED:-}" ]; then
  printf '[commit]\n\tgpgsign = true\n[user]\n\tsigningkey = no-such-key\n' > "$scratch/hostile.gitconfig"
  check "a caller's GIT_*, GATES_*, NL_* reach no case" 0 "passed, 0 failed" \
    env TEST_LAND_CHECK_NESTED=1 GIT_DIR=/nonexistent GIT_WORK_TREE=/nonexistent GIT_INDEX_FILE=/nonexistent \
        GIT_CONFIG_GLOBAL="$scratch/hostile.gitconfig" GATES_RELEASE_TARGETS=all NL_MIN_FREE_GB=999999 \
        bash "$SELF" "$LC"
fi
echo "$pass passed, $bad failed"
[ "$bad" = 0 ]
