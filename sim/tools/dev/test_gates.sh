#!/bin/bash
# test_gates.sh <gates.sh> <worktree>: what gates.sh refuses before building anything, and the plan
# it prints for a dry run. No build, no tree: the refusals all come before the first configure.
# PROVENANCE: ours.
set -u
G=$1; WT=$2
pass=0; bad=0
scratch=$(mktemp -d "${TMPDIR:-/tmp}/test_gates.XXXXXX"); trap 'rm -rf "$scratch"' EXIT
# A TMPDIR for gates.sh that is never a tmpfs: the directory the test runs in (the build tree).
T=$(pwd -P)
check() {  # check <name> <expected status> <text the output must hold> <command...>
  local name=$1 want=$2 text=$3; shift 3
  local out rc
  out=$("$@" 2>&1); rc=$?
  if [ "$rc" = "$want" ] && grep -qF -- "$text" <<< "$out"; then
    echo "ok   $name"; pass=$((pass+1))
  else
    echo "FAIL $name: exit $rc (expected $want), output:"; sed 's/^/     /' <<< "$out"; bad=$((bad+1))
  fi
}
check "no arguments: usage"            2 "gates.sh <worktree> <base-ref> <legs>" env TMPDIR="$T" "$G"
check "not a checkout"                 2 "is not a checkout"                     env TMPDIR="$T" "$G" "$scratch" HEAD debug
check "unknown base-ref"               2 "names no commit"                       env TMPDIR="$T" "$G" "$WT" no-such-ref-xyz debug
check "unknown leg"                    2 "unknown leg 'asan'"                    env TMPDIR="$T" "$G" "$WT" HEAD debug,asan
check "no TMPDIR"                      2 "TMPDIR is not set"                     env -u TMPDIR "$G" "$WT" HEAD debug
check "not enough disk"                2 "below NL_MIN_FREE_GB=999999"           env TMPDIR="$T" NL_MIN_FREE_GB=999999 "$G" "$WT" HEAD debug
check "bad NL_MIN_FREE_GB"             2 "is not a whole number"                 env TMPDIR="$T" NL_MIN_FREE_GB=lots "$G" "$WT" HEAD debug
check "no compiler for the clang leg"  2 "no compiler 'no-such-clang++'"         env TMPDIR="$T" GATES_CLANG_CXX=no-such-clang++ "$G" "$WT" HEAD clang
if [ "$(stat -f -c %T /dev/shm 2>/dev/null)" = tmpfs ]; then
  check "TMPDIR on a tmpfs"            2 "is a tmpfs"                            env TMPDIR=/dev/shm "$G" "$WT" HEAD debug
else
  echo "skip TMPDIR on a tmpfs: /dev/shm is not one here"
fi
# The dry run: the canonical filters and targets, in the fixed order, whatever order was asked.
plan() { env TMPDIR="$T" NL_MIN_FREE_GB=0 GATES_DRY_RUN=1 GATES_CLANG_CXX=sh GATES_CLANG_CC=sh GATES_CXX=sh GATES_CC=sh "$G" "$WT" HEAD "$1"; }
check "dry run: debug filter"          0 "ctest -j4 -LE long|extended"           plan clang,debug
check "dry run: release targets"       0 "ninja netlab-gates; ctest -j4 -L long|agreement|extended" plan release
check "dry run: release compares"      0 "reports compared (bytes, validation_moves.py)" plan release
check "dry run: clang Release"         0 "clang:   CC=sh CXX=sh Release; ninja (all); ctest -j4 -LE long|extended" plan all
check "dry run: legs in fixed order"   0 "legs:     debug clang"                 plan clang,debug
check "dry run: all is three legs"     0 "legs:     debug release clang"         plan all
check "dry run: whole tree on request" 0 "ninja (all); ctest -j4 -L long|agreement|extended" env GATES_RELEASE_TARGETS=all TMPDIR="$T" NL_MIN_FREE_GB=0 GATES_DRY_RUN=1 GATES_CXX=sh GATES_CC=sh "$G" "$WT" HEAD release
# precheck.sh: a checkout of nothing but the files gates.sh reads before its first leg, whose
# precheck.sh exits 3. The run must stop there, exit 3, and have made no tree.
F=$scratch/fake; mkdir -p "$F/sim/tools/dev"; : > "$F/sim/CMakeLists.txt"
printf '#!/bin/bash\necho "FAIL x.cpp (g++)"\nexit 3\n' > "$F/sim/tools/dev/precheck.sh"
git -C "$F" init -q && git -C "$F" -c user.name=t -c user.email=t@t add -A && git -C "$F" -c user.name=t -c user.email=t@t commit -qm fake
check "dry run names the precheck"     0 "precheck: $F/sim/tools/dev/precheck.sh" env TMPDIR="$T" NL_MIN_FREE_GB=0 GATES_DRY_RUN=1 GATES_CXX=sh GATES_CC=sh "$G" "$F" HEAD debug
check "precheck exit 3 stops the run"  3 "a changed file does not compile: no leg run" env TMPDIR="$T" NL_MIN_FREE_GB=0 GATES_OUT="$scratch/out" GATES_CXX=sh GATES_CC=sh "$G" "$F" HEAD debug
if ls -d "$T"/gates-*-debug-* >/dev/null 2>&1; then echo "FAIL precheck exit 3 made a tree"; bad=$((bad+1)); else echo "ok   precheck exit 3 made no tree"; pass=$((pass+1)); fi
rm "$F/sim/tools/dev/precheck.sh"
check "dry run without a precheck"     0 "precheck: none in this worktree"       env TMPDIR="$T" NL_MIN_FREE_GB=0 GATES_DRY_RUN=1 GATES_CXX=sh GATES_CC=sh "$G" "$F" HEAD debug
echo "$pass passed, $bad failed"
[ $bad = 0 ]
