#!/bin/bash
# test_gates.sh <gates.sh> <worktree>: what gates.sh refuses before building anything, and the plan
# it prints for a dry run. No build, no tree: the refusals all come before the first configure.
# PROVENANCE: ours.
set -u
G=$1; WT=$2
# The caller's environment stops here. gates.sh reads GATES_*, NL_MIN_FREE_GB and NETLAB_DEPS, and
# the precheck PRECHECK_*; whoever runs this may have any of them exported - a gates.sh run of a
# reference-file branch has GATES_RELEASE_TARGETS=all, and its ctest runs this. Each case sets what
# it means to and nothing else reaches gates.sh. The last case runs the suite again with them set.
for v in $(compgen -e); do case $v in GATES_*|NL_*|NETLAB_DEPS|PRECHECK_*) unset "$v" ;; esac; done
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
# Only this run's trees: TMPDIR may hold other runs' (a live gates.sh of another checkout).
if ls -d "$T/gates-$(git -C "$F" rev-parse --short=8 HEAD)-debug-"* >/dev/null 2>&1; then echo "FAIL precheck exit 3 made a tree"; bad=$((bad+1)); else echo "ok   precheck exit 3 made no tree"; pass=$((pass+1)); fi
# Leftovers of an interrupted run. In $T, beside the test: a marked tree of a run in another boot
# (removed), one of a pid that is no gates.sh process (removed), one of a live gates.sh process
# (kept), a directory named like a tree with no marker (kept), one whose marker is not ours (kept),
# and a symbolic link named like a tree to a marked directory outside $T (neither followed nor
# removed). The real run below (precheck exit 3) removes at its start, before the precheck.
mk() {  # mk <dir> <pid> <boot id> [first line]
  mkdir -p "$1" && printf '%s\npid=%s\nboot_id=%s\nworktree=%s\nkind=tree\n' "${4:-gates.sh build tree}" "$2" "$3" "$F" > "$1/.gates-sh-tree" && : > "$1/CMakeCache.txt"
}
boot=$(cat /proc/sys/kernel/random/boot_id)
# A process named gates.sh: bash with $0 gates.sh, waiting on a sleep whose pid it writes down, so
# both can be ended by pid when the case is done.
bash -c 'sleep 120 & echo $! > "$1"; wait' gates.sh "$scratch/sleep.pid" & live=$!
for _ in 1 2 3 4 5 6 7 8 9 10; do [ -s "$scratch/sleep.pid" ] && break; sleep 0.2; done
stale_boot=$T/gates-test-$$-otherboot; stale_pid=$T/gates-test-$$-deadpid; alive=$T/gates-test-$$-alive
unmarked=$T/gates-test-$$-unmarked; foreign=$T/gates-test-$$-foreign; link=$T/gates-test-$$-link; outside=$scratch/outside
mk "$stale_boot" "$live" 00000000-0000-0000-0000-000000000000
mk "$stale_pid" 999999999 "$boot"
mk "$alive" "$live" "$boot"
mkdir -p "$unmarked"; : > "$unmarked/CMakeCache.txt"
mk "$foreign" 999999999 00000000-0000-0000-0000-000000000000 "somebody else's tree"
mk "$outside" 999999999 00000000-0000-0000-0000-000000000000; ln -s "$outside" "$link"
check "dry run lists a leftover"       0 "leftover: would remove $stale_boot"    env TMPDIR="$T" NL_MIN_FREE_GB=0 GATES_DRY_RUN=1 GATES_CXX=sh GATES_CC=sh "$G" "$F" HEAD debug
[ -d "$stale_boot" ] && { echo "ok   dry run removes nothing"; pass=$((pass+1)); } || { echo "FAIL dry run removed $stale_boot"; bad=$((bad+1)); }
check "a run removes its leftovers"    3 "leftover: removed $stale_pid"          env TMPDIR="$T" NL_MIN_FREE_GB=0 GATES_OUT="$scratch/out2" GATES_CXX=sh GATES_CC=sh "$G" "$F" HEAD debug
gone() { if [ ! -e "$2" ]; then echo "ok   $1"; pass=$((pass+1)); else echo "FAIL $1: $2 is still there"; bad=$((bad+1)); fi; }
kept() { if [ -e "$2" ]; then echo "ok   $1"; pass=$((pass+1)); else echo "FAIL $1: $2 was removed"; bad=$((bad+1)); fi; }
gone "removed: marked, another boot"   "$stale_boot"
gone "removed: marked, pid gone"       "$stale_pid"
kept "kept: marked, gates.sh alive"    "$alive"
kept "kept: no marker"                 "$unmarked"
kept "kept: a marker not ours"         "$foreign"
kept "kept: a symbolic link"           "$link"
kept "kept: the link's target"         "$outside/.gates-sh-tree"
kill "$(cat "$scratch/sleep.pid")" "$live" 2>/dev/null; wait "$live" 2>/dev/null
rm -rf "$alive" "$unmarked" "$foreign" "$link"
# A checkout older than precheck.sh (#420): the same throwaway checkout with the file removed. The
# dry run says it has none to run, and a real run goes on to its legs (here it stops at the debug
# leg's configure, where `false` as the compiler fails CMake's compiler check at once; `sh` there
# took 40 s), exit 3 - not at the precheck.
rm "$F/sim/tools/dev/precheck.sh"
check "dry run of a pre-#420 checkout" 0 "precheck: none, this checkout predates sim/tools/dev/precheck.sh (#420)" env TMPDIR="$T" NL_MIN_FREE_GB=0 GATES_DRY_RUN=1 GATES_CXX=sh GATES_CC=sh "$G" "$F" HEAD debug
check "a pre-#420 checkout runs its legs" 3 "== debug  started" env TMPDIR="$T" NL_MIN_FREE_GB=0 GATES_OUT="$scratch/out3" GATES_CCACHE=0 GATES_CXX=false GATES_CC=false "$G" "$F" HEAD debug
grep -q "== precheck  none: this checkout predates" "$scratch/out3/summary.txt" && { echo "ok   its summary says it has no precheck"; pass=$((pass+1)); } || { echo "FAIL its summary does not say it has no precheck"; bad=$((bad+1)); }
# The release comparison (GATES_TEST_REPORTS: collect and compare two existing trees, no build).
# Each tree's modules/validate holds the suite, coax and PCF reports in validation_moves.py's shape,
# a .ci, and a file that is not a report. Every *-report.json and *.ci is collected, whatever its name.
rep() {  # rep <file> <value>: one case, one statistic, one seed
  printf '{"cases":[{"id":"c","comparisons":[{"statistic":"s","ours":{"values":[%s],"mean":%s},"verdict":"pass"}]}]}\n' "$2" "$2" > "$1"
}
tree() {  # tree <dir>
  mkdir -p "$1/modules/validate"
  rep "$1/modules/validate/validation-report-c.json" 1.5; echo "ci 1" > "$1/modules/validate/validation-report-c.ci"
  rep "$1/modules/validate/collisions-report.json" 2.5; rep "$1/modules/validate/wlan-pcf-report.json" 3.5
  echo "not a report" > "$1/modules/validate/notes.txt"
}
cmpr() { env TMPDIR="$T" NL_MIN_FREE_GB=0 GATES_OUT="$scratch/$1" GATES_TEST_REPORTS="$2:$3" GATES_CXX=sh GATES_CC=sh "$G" "$WT" HEAD release; }
RB=$scratch/rb; RT=$scratch/rt; tree "$RB"; tree "$RT"
check "reports: identical trees pass"  0 "reports: 4 byte-identical, 0 differ, 0 on one side only" cmpr c1 "$RB" "$RT"
echo '{"x": 1}' > "$RT/modules/validate/foo-report.json"
check "reports: an extra tip report"   4 "one side only: tip only: foo-report.json" cmpr c2 "$RB" "$RT"
grep -q "foo-report.json" "$scratch/c2/release-bytes.txt" && { echo "ok   reports: it is in release-bytes.txt"; pass=$((pass+1)); } || { echo "FAIL reports: foo-report.json not in release-bytes.txt"; bad=$((bad+1)); }
mv "$RT/modules/validate/foo-report.json" "$RB/modules/validate/foo-report.json"
check "reports: a base-only report"    4 "one side only: base only: foo-report.json" cmpr c3 "$RB" "$RT"
rm "$RB/modules/validate/foo-report.json"
printf '{"a": 1, "b": [2, 3], "c": "x"}\n' > "$RB/modules/validate/rpg-self-similar-report.json"
printf '{"a": 1, "b": [2, 3.5], "c": "x"}\n' > "$RT/modules/validate/rpg-self-similar-report.json"
check "reports: another report moved"  4 "other report rpg-self-similar-report.json: 4 leaves, 1 differ, 0 base only, 0 tip only" cmpr c4 "$RB" "$RT"
check "reports: not folded in the 141" 4 "moved (suite): 0 statistics moved of 1" cmpr c4b "$RB" "$RT"
cp "$RB/modules/validate/rpg-self-similar-report.json" "$RT/modules/validate/"
check "reports: another report same"   0 "other report rpg-self-similar-report.json: 4 leaves, 0 differ, 0 base only, 0 tip only" cmpr c5 "$RB" "$RT"
grep -q "notes.txt" "$scratch/c5/release-bytes.txt" && { echo "FAIL reports: a non-report file was collected"; bad=$((bad+1)); } || { echo "ok   reports: a non-report file is not collected"; pass=$((pass+1)); }
# The suite once more, in a caller's environment that would change every case it reached.
if [ -z "${TEST_GATES_NESTED:-}" ]; then
  check "a caller's GATES_*, NL_* reach no case" 0 "passed, 0 failed" \
    env TEST_GATES_NESTED=1 GATES_RELEASE_TARGETS=all GATES_DRY_RUN=1 GATES_CXX=no-such-g++ GATES_CC=no-such-gcc \
        GATES_CLANG_CXX=no-such-clang++ GATES_CLANG_CC=no-such-clang GATES_OUT="$scratch/elsewhere" \
        GATES_TEST_REPORTS=/nonexistent:/nonexistent GATES_CTEST_JOBS=99 GATES_CCACHE=no-such-ccache \
        NL_MIN_FREE_GB=999999 NETLAB_DEPS=/nonexistent PRECHECK_COMPDB=/nonexistent bash "$0" "$G" "$WT"
fi
echo "$pass passed, $bad failed"
[ $bad = 0 ]
