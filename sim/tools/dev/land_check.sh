#!/bin/bash
# land_check.sh <merge-sha> [--main <ref>] [--text <file>]...
#
# The checks a merge has to pass before it is pushed to main, run on the tree of <merge-sha>:
#
#   figures      sim/tools/audit/figure_provenance.py --check   (every ledger row on its anchored line)
#   findings     sim/tools/audit/findings_count.py --check      (declared "open findings: N" = the count)
#   bulk         sim/tools/opnet/bulk_import.py --check         (docs/bulk-import.md is current)
#   headings     no `### K<n>` / `### W<n>` heading twice in sim/docs/reference-findings.md
#   ledger       the ledger union: a row (doc and columns 3-6, so line number and anchor aside) that
#                a parent added relative to the merge base and the merge lost. Git merges the
#                ledger line by line, so a resolution that took one side's file drops the other
#                side's new rows without a conflict. A commit with one parent has no union to check.
#   attribution  no attribution line in the commit messages of <main>..<merge-sha> or in the
#                --text files (a pull request's title and body). The pattern, case ignored:
#                  \bco-authored-by\b | \bgenerated with \[?claude | anthropic\.com
#                The word boundary is what keeps "regenerated with" out.
#
# Every check runs whatever the others found; each prints one summary line, and the last line
# says which failed. The tools are the tree's own copies, so the check is of that tree.
# <main> defaults to origin/main; when <merge-sha> is already in it (a merge that has landed),
# the range is the merge's second side, <merge-sha>^1..<merge-sha>.
#
# The tree: the checkout this is run in, when its HEAD is <merge-sha> and it has no tracked
# change; otherwise a detached worktree under $TMPDIR, removed on exit.
#
# Exit status: 0 every check passed, 1 a check failed, 2 the arguments name nothing to check.
# PROVENANCE: ours (from the coordinator's land.sh and ledgercheck.sh, outside the repository).
set -u
export LC_ALL=C

usage() { echo "usage: land_check.sh <merge-sha> [--main <ref>] [--text <file>]..." >&2; exit 2; }
[ $# -ge 1 ] || usage
ARG=$1; shift
MAIN_REF=origin/main
TEXTS=()
while [ $# -gt 0 ]; do
  case $1 in
    --main) [ $# -ge 2 ] || usage; MAIN_REF=$2; shift 2 ;;
    --text) [ $# -ge 2 ] || usage; TEXTS+=("$2"); shift 2 ;;
    *) echo "land_check.sh: unknown argument '$1'" >&2; usage ;;
  esac
done

git rev-parse --git-dir >/dev/null 2>&1 || { echo "land_check.sh: $(pwd) is not in a git repository" >&2; exit 2; }
SHA=$(git rev-parse -q --verify "$ARG^{commit}") || { echo "land_check.sh: '$ARG' names no commit" >&2; exit 2; }
SHORT=$(git rev-parse --short=8 "$SHA")
for f in ${TEXTS[@]+"${TEXTS[@]}"}; do
  [ -f "$f" ] && [ -r "$f" ] || { echo "land_check.sh: --text $f is not a readable file" >&2; exit 2; }
done

# The tree to check.
TREE=
TOP=$(git rev-parse --show-toplevel 2>/dev/null)
if [ -n "$TOP" ] && [ "$(git rev-parse HEAD)" = "$SHA" ] && [ -z "$(git status --porcelain --untracked-files=no)" ]; then
  TREE=$TOP
else
  TREE=$(mktemp -d "${TMPDIR:-/tmp}/land-check-$SHORT.XXXXXX") || exit 2
  trap 'git worktree remove --force "$TREE" >/dev/null 2>&1; rm -rf "$TREE"; git worktree prune >/dev/null 2>&1' EXIT
  git worktree add -q --detach "$TREE" "$SHA" 2>/dev/null || { echo "land_check.sh: cannot check out $SHORT in $TREE" >&2; exit 2; }
fi
echo "land_check.sh $SHORT, tree $TREE"

SUMMARY=()
FAILED=()
result() {  # result <check> <PASS|FAIL|SKIP> <one line>
  SUMMARY+=("$(printf '%-12s %s  %s' "$1" "$2" "$3")")
  [ "$2" = FAIL ] && FAILED+=("$1")
}
detail() { sed "s/^/  $1| /"; }  # detail <check>: the lines behind a summary, marked with it

# 1-3: the tree's own tools.
tool() {  # tool <check> <path in the tree>
  local name=$1 path=$2 out rc
  if [ ! -f "$TREE/$path" ]; then result "$name" FAIL "$path is not in the tree"; return; fi
  out=$(cd "$TREE" && python3 -I "$path" --check 2>&1); rc=$?
  if [ $rc = 0 ]; then
    result "$name" PASS "$(tail -n 1 <<< "$out")"
  else
    detail "$name" <<< "$out"
    result "$name" FAIL "$path --check exit $rc: $(tail -n 1 <<< "$out")"
  fi
}
tool figures  sim/tools/audit/figure_provenance.py
tool findings sim/tools/audit/findings_count.py
tool bulk     sim/tools/opnet/bulk_import.py

# 4: duplicate finding headings.
REG=sim/docs/reference-findings.md
if [ ! -f "$TREE/$REG" ]; then
  result headings FAIL "$REG is not in the tree"
else
  dups=$(grep -oE '^### [KW][0-9]+' "$TREE/$REG" | sort | uniq -d | sed 's/^### //' | tr '\n' ' ' | sed 's/ $//')
  n=$(grep -cE '^### [KW][0-9]+' "$TREE/$REG")
  if [ -z "$dups" ]; then result headings PASS "$n K/W headings, none twice"
  else result headings FAIL "twice in $REG: $dups"; fi
fi

# 5: the ledger union.
L=sim/tools/audit/figure_provenance_ledger.tsv
read -r -a PARENTS <<< "$(git rev-list --parents -n 1 "$SHA" | cut -d' ' -f2-)"
if [ ${#PARENTS[@]} -lt 2 ]; then
  result ledger SKIP "$SHORT has one parent: no union to check"
else
  BASE=$(git merge-base --octopus "${PARENTS[@]}")
  key() { git show "$1:$L" 2>/dev/null | grep -v '^#' | grep -v '^[[:space:]]*$' | cut -f1,3-6 | sort -u; }
  kb=$(key "$BASE"); km=$(key "$SHA")
  lost=0 i=0 where=()
  for p in "${PARENTS[@]}"; do
    i=$((i+1))
    out=$(comm -23 <(comm -13 <(printf '%s\n' "$kb") <(key "$p")) <(printf '%s\n' "$km") | grep -v '^$')
    if [ -n "$out" ]; then
      c=$(wc -l <<< "$out")
      lost=$((lost+c)); where+=("$c added on parent $i ($(git rev-parse --short=8 "$p"))")
      detail ledger <<< "rows added on parent $i ($(git rev-parse --short=8 "$p")) and missing from the merge:"
      cut -c1-200 <<< "$out" | detail ledger
    fi
  done
  if [ $lost = 0 ]; then
    result ledger PASS "no row either parent added is missing (${#PARENTS[@]} parents, base $(git rev-parse --short=8 "$BASE"))"
  else
    result ledger FAIL "$lost rows lost: $(IFS=';'; echo "${where[*]}" | sed 's/;/; /g')"
  fi
fi

# 6: attribution.
PAT='\bco-authored-by\b|\bgenerated with \[?claude|anthropic\.com'
if MAIN=$(git rev-parse -q --verify "$MAIN_REF^{commit}"); then
  if git merge-base --is-ancestor "$SHA" "$MAIN"; then RANGE="$SHA^1..$SHA"; SHOW="$SHORT^1..$SHORT (already in $MAIN_REF)"
  else RANGE="$MAIN..$SHA"; SHOW="$MAIN_REF..$SHORT"; fi
  ncommits=$(git rev-list --count "$RANGE")
  hits=$(for c in $(git rev-list "$RANGE"); do
           git log -1 --format=%B "$c" | grep -inE "$PAT" | sed "s/^/$(git rev-parse --short=8 "$c") message line /"
         done)
  nhits=0; [ -n "$hits" ] && nhits=$(wc -l <<< "$hits")
  [ -n "$hits" ] && detail attribution <<< "$hits"
  thits=0
  for f in ${TEXTS[@]+"${TEXTS[@]}"}; do
    h=$(grep -inE "$PAT" "$f")
    if [ -n "$h" ]; then thits=$((thits+$(wc -l <<< "$h"))); sed "s|^|$f:|" <<< "$h" | detail attribution; fi
  done
  what="$ncommits commit messages of $SHOW, ${#TEXTS[@]} --text files"
  if [ $((nhits+thits)) = 0 ]; then result attribution PASS "none in $what"
  else result attribution FAIL "$((nhits+thits)) lines in $what"; fi
else
  result attribution FAIL "--main '$MAIN_REF' names no commit"
fi

printf '%s\n' "${SUMMARY[@]}"
if [ ${#FAILED[@]} = 0 ]; then echo "land_check: PASS ($SHORT)"; exit 0; fi
echo "land_check: FAIL ($SHORT): ${FAILED[*]}"
exit 1
