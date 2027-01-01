#!/bin/bash
# gates.sh <worktree> <base-ref> <legs>
#
# The merge gates, the same way for every agent: each leg in a fresh build tree under $TMPDIR, one
# tree at a time, deleted when its leg ends, and one summary file for the whole run.
# PROVENANCE: ours.
#
#   <worktree>  the checkout to test, as it is on disk (uncommitted changes included; the summary
#               says whether there were any)
#   <base-ref>  what the release leg compares against (any commit git can name in <worktree>); read
#               only by the release leg, but always checked, so a typo fails before any build
#   <legs>      debug, release and clang, comma-separated, or `all`. They run in the order
#               debug, release, clang whatever order they are given in.
#
#   debug    GCC, CMAKE_BUILD_TYPE=Debug (so ASan+UBSan), the whole tree, then
#            ctest -LE "long|extended"
#   release  GCC, CMAKE_BUILD_TYPE=Release, no extra flags. `ninja netlab-gates`, then
#            ctest -L "long|agreement|extended", in a tree of <worktree> AND in a tree of
#            <base-ref>; then the reports the long gates write are compared byte for byte and with
#            sim/tools/opnet/validation_moves.py: the suite (141 statistics on 2027-01-01), the
#            loaded coax case (10) and the PCF gate (21)
#   clang    Clang, CMAKE_BUILD_TYPE=Release, the whole tree (so the optimised build under -Werror,
#            which the tree sets), then ctest -LE "long|extended"
#
# Before the first leg it runs <worktree>'s own sim/tools/dev/precheck.sh <worktree> <base-ref>: a
# syntax-only compile of every C/C++ file changed since <base-ref>, under both compilers, in seconds
# and with no build tree. Its exit status 3 (a file fails) stops the run before any build; its 2
# (usage or environment) is recorded and the legs run. A checkout older than precheck.sh (#420, main
# 32db37f3, 2027-01-01) has none to run; the summary says so and the legs run.
#
# LEFTOVERS OF AN INTERRUPTED RUN. Every tree it makes (and the base's checkout) gets a marker file,
# .gates-sh-tree, written before anything else goes in: its first line is "gates.sh build tree",
# then the pid and the boot id of the run that made it, and the checkout it belongs to. On start
# it removes, from the direct children of $TMPDIR named gates-*, every directory (not a symbolic
# link) holding that marker (a regular file) whose run is gone: made in an earlier boot, or by a pid
# that is no longer a gates.sh process. A directory without the marker is never removed, whatever
# its name. A power cut (2027-01-01, 12:30) left a 14 GB tree that way.
#
# Submit it as a heavy job, never directly:
#   systemd-run --user --quiet --collect --unit=nl-<tag> --setenv=TMPDIR=$TMPDIR \
#     --property=WorkingDirectory=<worktree> \
#     /home/user/.local/bin/nl-heavy /bin/bash sim/tools/dev/gates.sh <worktree> <base-ref> <legs>
# It holds its nl-heavy slot for every leg in turn: a tree exists only while its leg runs.
#
# Exit status:
#   0  every leg asked for passed, and the release leg (if asked for) moved nothing
#   2  refused to start: usage, or the environment (no TMPDIR, TMPDIR on a RAM disk, less free disk
#      than NL_MIN_FREE_GB, <base-ref> unknown, no compiler for a leg asked for)
#   3  a leg failed: a configure or build error, a test failed, or a leg was not run because the
#      disk fell below NL_MIN_FREE_GB before it; or precheck.sh failed and no leg was run
#   4  every leg passed, and the release comparison found a statistic that moved, a report whose
#      bytes differ, or a report one side did not write. That is not a failure by itself - a change
#      meant to move results moves them - but it has to be read: the summary lists each.
#
# Environment (all optional but TMPDIR):
#   TMPDIR             where the trees go. Required, and refused when it is a tmpfs: a full build
#                      does not fit in a RAM disk (CLAUDE.md, Building).
#   NL_MIN_FREE_GB     the free space (GB, on TMPDIR's filesystem) below which it will not start a
#                      leg; default 30, the same default as nl-heavy.
#   GATES_OUT          the directory for the summary and the logs; default
#                      $TMPDIR/gates/<short sha>-<time>. The summary is $GATES_OUT/summary.txt.
#   GATES_CTEST_JOBS   ctest -j; default 4.
#   GATES_RELEASE_TARGETS  what the release leg builds before its ctest; default netlab-gates.
#                      `all` builds the whole tree, which is what CLAUDE.md asks for before merging
#                      a change to compile flags, a widely included header or a reference file.
#   GATES_CC, GATES_CXX              the GCC leg's compilers; default the system's cc and c++.
#   GATES_CLANG_CC, GATES_CLANG_CXX  the clang leg's; default clang-21 and clang++-21.
#   NETLAB_DEPS        a directory holding catch2-src, flatbuffers-src and nlohmann_json-src; each
#                      one present is passed as FETCHCONTENT_SOURCE_DIR_*. Default
#                      $HOME/.cache/netlab-deps.
#   GATES_CCACHE       0 to build without ccache; by default ccache is used when it is installed.
#   GATES_DRY_RUN      1 to check the arguments and the environment, print the plan and exit 0
#                      without building anything (its ctest uses this).
set -u

usage() {
  sed -n '2,/^set -u$/{/^set -u$/d;s/^# \{0,1\}//;p}' "$0" >&2
  exit 2
}
refuse() { echo "gates.sh: $*" >&2; exit 2; }

[ $# -eq 3 ] || usage
WT=$1; BASE=$2; LEGSPEC=$3

# ---- arguments ------------------------------------------------------------------------------------
[ -f "$WT/sim/CMakeLists.txt" ] || refuse "'$WT' is not a checkout of this project (no sim/CMakeLists.txt)"
WT=$(cd "$WT" && pwd -P)
git -C "$WT" rev-parse --git-dir >/dev/null 2>&1 || refuse "'$WT' is not a git checkout"
BASE_SHA=$(git -C "$WT" rev-parse --verify --quiet "$BASE^{commit}") || refuse "base-ref '$BASE' names no commit in $WT"
TIP_SHA=$(git -C "$WT" rev-parse HEAD)

want_debug=0; want_release=0; want_clang=0
[ "$LEGSPEC" = all ] && LEGSPEC=debug,release,clang
IFS=',' read -r -a _legs <<< "$LEGSPEC"
[ ${#_legs[@]} -gt 0 ] || refuse "no legs given (debug, release, clang or all)"
for l in "${_legs[@]}"; do
  case "$l" in
    debug) want_debug=1 ;;
    release) want_release=1 ;;
    clang) want_clang=1 ;;
    *) refuse "unknown leg '$l' (debug, release, clang or all)" ;;
  esac
done
LEGS=""
[ $want_debug = 1 ] && LEGS="$LEGS debug"
[ $want_release = 1 ] && LEGS="$LEGS release"
[ $want_clang = 1 ] && LEGS="$LEGS clang"
LEGS=${LEGS# }

# ---- environment ----------------------------------------------------------------------------------
[ -n "${TMPDIR:-}" ] || refuse "TMPDIR is not set; the build trees go under it"
[ -d "$TMPDIR" ] || refuse "TMPDIR '$TMPDIR' is not a directory"
TMPDIR=$(cd "$TMPDIR" && pwd -P)
[ "$(stat -f -c %T "$TMPDIR")" != tmpfs ] || refuse "TMPDIR '$TMPDIR' is a tmpfs (a RAM disk); a full build does not fit there"
MIN_GB=${NL_MIN_FREE_GB:-30}
case "$MIN_GB" in ''|*[!0-9]*) refuse "NL_MIN_FREE_GB '$MIN_GB' is not a whole number of GB" ;; esac
free_gb() { df --output=avail -BG "$TMPDIR" | tail -1 | tr -dc 0-9; }
[ "$(free_gb)" -ge "$MIN_GB" ] || refuse "$(free_gb) GB free on $TMPDIR's filesystem, below NL_MIN_FREE_GB=$MIN_GB"

CC_GCC=${GATES_CC:-cc}; CXX_GCC=${GATES_CXX:-c++}
CC_CLANG=${GATES_CLANG_CC:-clang-21}; CXX_CLANG=${GATES_CLANG_CXX:-clang++-21}
if [ $want_debug = 1 ] || [ $want_release = 1 ]; then
  command -v "$CXX_GCC" >/dev/null || refuse "no compiler '$CXX_GCC' for the debug and release legs (GATES_CXX)"
  command -v "$CC_GCC" >/dev/null || refuse "no compiler '$CC_GCC' for the debug and release legs (GATES_CC)"
fi
if [ $want_clang = 1 ]; then
  command -v "$CXX_CLANG" >/dev/null || refuse "no compiler '$CXX_CLANG' for the clang leg (GATES_CLANG_CXX)"
  command -v "$CC_CLANG" >/dev/null || refuse "no compiler '$CC_CLANG' for the clang leg (GATES_CLANG_CC)"
fi
for t in cmake ninja ctest python3; do command -v $t >/dev/null || refuse "'$t' is not on PATH"; done

JOBS=${GATES_CTEST_JOBS:-4}
REL_TARGETS=${GATES_RELEASE_TARGETS:-netlab-gates}
[ "$REL_TARGETS" = all ] && REL_TARGETS=""
DEPS=${NETLAB_DEPS:-$HOME/.cache/netlab-deps}
COMMON=(-G Ninja)
for d in catch2:CATCH2 flatbuffers:FLATBUFFERS nlohmann_json:NLOHMANN_JSON; do
  [ -d "$DEPS/${d%%:*}-src" ] && COMMON+=("-DFETCHCONTENT_SOURCE_DIR_${d##*:}=$DEPS/${d%%:*}-src")
done
if [ "${GATES_CCACHE:-1}" != 0 ] && command -v ccache >/dev/null; then
  COMMON+=(-DCMAKE_C_COMPILER_LAUNCHER=ccache -DCMAKE_CXX_COMPILER_LAUNCHER=ccache)
fi

# ---- own leftovers ---------------------------------------------------------------------------------
MARK=.gates-sh-tree
BOOT_ID=$(cat /proc/sys/kernel/random/boot_id 2>/dev/null || echo unknown)
mark_tree() {  # mark_tree <dir> <kind>: the marker, before anything else is written into <dir>
  printf 'gates.sh build tree\npid=%s\nboot_id=%s\nstarted=%s\nworktree=%s\nkind=%s\n' \
    "$$" "$BOOT_ID" "$(date -Is)" "$WT" "$2" > "$1/$MARK"
}
# The directories under $TMPDIR this script made in a run that is gone. Only direct children named
# gates-*, only real directories, only with a regular-file marker whose first line is ours.
stale_trees() {
  local d m pid boot
  for d in "$TMPDIR"/gates-*; do
    [ -d "$d" ] && [ ! -L "$d" ] || continue
    m=$d/$MARK
    [ -f "$m" ] && [ ! -L "$m" ] || continue
    [ "$(head -1 "$m")" = "gates.sh build tree" ] || continue
    pid=$(sed -n 's/^pid=//p' "$m"); boot=$(sed -n 's/^boot_id=//p' "$m")
    if [ "$boot" = "$BOOT_ID" ] && [ -n "$pid" ] && kill -0 "$pid" 2>/dev/null &&
       tr '\0' ' ' < "/proc/$pid/cmdline" 2>/dev/null | grep -q 'gates\.sh'; then
      continue  # a run that is still going
    fi
    echo "$d"
  done
}
remove_stale() {  # remove_stale: each leftover, with its git worktree registration if it was a base
  local d wt
  while IFS= read -r d; do
    wt=$(sed -n 's/^worktree=//p' "$d/$MARK")
    if grep -qx 'kind=base-worktree' "$d/$MARK" && [ -n "$wt" ] && [ -d "$wt" ]; then
      git -C "$wt" worktree remove --force "$d" >/dev/null 2>&1
    fi
    rm -rf "$d"
    [ -n "$wt" ] && [ -d "$wt" ] && git -C "$wt" worktree prune >/dev/null 2>&1
    echo "$d"
  done < <(stale_trees)
}

# The pre-submit syntax check, the worktree's own copy so it matches the tree it checks. Every
# checkout from #420 (main 32db37f3) on has it; only an older one does not.
PRECHECK=$WT/sim/tools/dev/precheck.sh
F_DEBUG='-LE long|extended'
F_RELEASE='-L long|agreement|extended'
F_CLANG='-LE long|extended'

if [ "${GATES_DRY_RUN:-0}" = 1 ]; then
  echo "gates.sh plan (dry run, nothing built)"
  echo "worktree: $WT at $TIP_SHA"
  echo "base:     $BASE = $BASE_SHA"
  echo "legs:     $LEGS"
  echo "trees under $TMPDIR, one at a time; $(free_gb) GB free, NL_MIN_FREE_GB=$MIN_GB"
  if [ -f "$PRECHECK" ]; then echo "precheck: $PRECHECK $WT $BASE_SHA (stops the run on exit 3)"
  else echo "precheck: none, this checkout predates sim/tools/dev/precheck.sh (#420)"; fi
  while IFS= read -r d; do echo "leftover: would remove $d (its run is gone)"; done < <(stale_trees)
  echo "configure: cmake ${COMMON[*]}"
  [ $want_debug = 1 ] && echo "debug:   CC=$CC_GCC CXX=$CXX_GCC Debug; ninja (all); ctest -j$JOBS $F_DEBUG"
  [ $want_release = 1 ] && echo "release: CC=$CC_GCC CXX=$CXX_GCC Release; ninja ${REL_TARGETS:-(all)}; ctest -j$JOBS $F_RELEASE; the same for $BASE_SHA; reports compared (bytes, validation_moves.py)"
  [ $want_clang = 1 ] && echo "clang:   CC=$CC_CLANG CXX=$CXX_CLANG Release; ninja (all); ctest -j$JOBS $F_CLANG"
  exit 0
fi

# ---- the run --------------------------------------------------------------------------------------
SHORT=$(git -C "$WT" rev-parse --short=8 HEAD)
OUT=${GATES_OUT:-$TMPDIR/gates/$SHORT-$(date +%Y%m%dT%H%M%S)}
mkdir -p "$OUT" || refuse "cannot create GATES_OUT '$OUT'"
OUT=$(cd "$OUT" && pwd -P)
S=$OUT/summary.txt
: > "$S"
TREE=""; BASE_WT=""
cleanup() {
  [ -n "$TREE" ] && rm -rf "$TREE"
  if [ -n "$BASE_WT" ]; then git -C "$WT" worktree remove --force "$BASE_WT" >/dev/null 2>&1; rm -rf "$BASE_WT"; fi
  git -C "$WT" worktree prune >/dev/null 2>&1
}
trap cleanup EXIT
trap 'echo "interrupted" >> "$S"; exit 3' INT TERM

say() { echo "$*" >> "$S"; }
now() { date +%s; }
load() { cut -d' ' -f1-3 /proc/loadavg; }
DIRTY=$(git -C "$WT" status --short --untracked-files=no | wc -l)
say "gates.sh summary"
say "started:  $(date -Is), load $(load)"
say "worktree: $WT"
say "tip:      $TIP_SHA ($(git -C "$WT" log -1 --format=%s | cut -c1-100))"
[ "$DIRTY" -gt 0 ] && say "          with $DIRTY uncommitted change(s) to tracked files: the trees build what is on disk"
say "base:     $BASE = $BASE_SHA"
say "legs:     $LEGS"
say "compilers: gcc leg $($CXX_GCC --version 2>/dev/null | head -1); clang leg $($CXX_CLANG --version 2>/dev/null | head -1)"
say "logs:     $OUT"
while IFS= read -r d; do say "leftover: removed $d, a tree of an earlier run of gates.sh that is gone"; done < <(remove_stale)

RESULT=0   # 0 pass, 3 a leg failed, 4 passed but the comparison needs reading
fail() { RESULT=3; }

# configure + build one tree. Sets BUILD_OK, BUILD_LINE.
build_tree() {  # build_tree <tag> <source> <tree> <cc> <cxx> <type> <targets...>
  local tag=$1 src=$2 tree=$3 cc=$4 cxx=$5 type=$6; shift 6
  local t0; t0=$(now)
  BUILD_OK=0; CTEST_OK=0
  rm -rf "$tree"; TREE=$tree
  mkdir -p "$tree" && mark_tree "$tree" tree
  if ! CC=$cc CXX=$cxx cmake -S "$src/sim" -B "$tree" "${COMMON[@]}" -DCMAKE_BUILD_TYPE="$type" \
      -DCMAKE_C_COMPILER="$cc" -DCMAKE_CXX_COMPILER="$cxx" > "$OUT/$tag-configure.log" 2>&1; then
    BUILD_LINE="configure FAILED (see $tag-configure.log)"; return
  fi
  local san; san=$(sed -n 's/^NETLAB_SANITIZE:BOOL=//p' "$tree/CMakeCache.txt")
  ninja -C "$tree" -k 0 "$@" > "$OUT/$tag-ninja.log" 2>&1
  local rc=$?
  local failed warn; failed=$(grep -c '^FAILED:' "$OUT/$tag-ninja.log"); warn=$(grep -c 'warning:' "$OUT/$tag-ninja.log")
  BUILD_LINE="$type, NETLAB_SANITIZE=$san, ninja ${*:-(all)}: exit $rc, $failed FAILED, $warn warnings, $(( $(now) - t0 )) s"
  [ $rc = 0 ] && BUILD_OK=1
}

# ctest in one tree. Sets CTEST_OK, CTEST_LINE. A test whose executable the targets did not build
# ("Not Run") makes it build the whole tree and run the failed tests again, and says so.
run_ctest() {  # run_ctest <tag> <tree> <filter args...>
  local tag=$1 tree=$2; shift 2
  local t0; t0=$(now)
  local sel; sel=$(ctest --test-dir "$tree" -N "$@" | sed -n 's/^Total Tests: //p')
  ctest --test-dir "$tree" -j "$JOBS" --output-on-failure "$@" > "$OUT/$tag-ctest.log" 2>&1
  local rc=$? extra=""
  if [ $rc != 0 ] && grep -q 'Not Run' "$OUT/$tag-ctest.log"; then
    local nr; nr=$(grep -c '(Not Run)' "$OUT/$tag-ctest.log")
    ninja -C "$tree" -k 0 > "$OUT/$tag-ninja-all.log" 2>&1
    ctest --test-dir "$tree" -j "$JOBS" --output-on-failure --rerun-failed > "$OUT/$tag-ctest-rerun.log" 2>&1
    rc=$?
    extra="; $nr test(s) Not Run because the targets did not build their executable: built the whole tree and re-ran the failed ones, exit $rc"
  fi
  local sum; sum=$(grep -E 'tests passed, [0-9]+ tests? failed out of' "$OUT/$tag-ctest.log" | tail -1)
  CTEST_LINE="ctest -j$JOBS $*: $sel selected; ${sum:-no summary line}; $(( $(now) - t0 )) s$extra"
  CTEST_OK=0; [ $rc = 0 ] && CTEST_OK=1
  if [ $rc != 0 ]; then
    local lf=$OUT/$tag-ctest.log; [ -n "$extra" ] && lf=$OUT/$tag-ctest-rerun.log
    CTEST_LINE="$CTEST_LINE"$'\n'"    failed: $(sed -n '/tests FAILED:/,$p' "$lf" | grep -E '^\s+[0-9]+ - ' | sed 's/^\s*//' | tr '\n' ';')"
  fi
}

disk_ok() {  # disk_ok <leg>
  local f; f=$(free_gb)
  if [ "$f" -lt "$MIN_GB" ]; then say "== $1  NOT RUN: $f GB free, below NL_MIN_FREE_GB=$MIN_GB"; fail; return 1; fi
}

keep_reports() {  # keep_reports <tree> <dir>
  mkdir -p "$2"
  local v=$1/modules/validate f
  for f in "$v"/validation-report-*.json "$v"/validation-report-*.ci "$v/collisions-report.json" "$v/wlan-pcf-report.json"; do
    [ -f "$f" ] && cp -a "$f" "$2/"
  done
}

simple_leg() {  # simple_leg <leg> <cc> <cxx> <type> <filter...>
  local leg=$1 cc=$2 cxx=$3 type=$4; shift 4
  disk_ok "$leg" || return
  local tree=$TMPDIR/gates-$SHORT-$leg-$$
  say "== $leg  started $(date -Is), load $(load)"
  build_tree "$leg" "$WT" "$tree" "$cc" "$cxx" "$type"
  say "   build: $BUILD_LINE"
  if [ $BUILD_OK = 1 ]; then
    run_ctest "$leg" "$tree" "$@"
    say "   $CTEST_LINE"
  fi
  rm -rf "$tree"; TREE=""
  if [ $BUILD_OK = 1 ] && [ $CTEST_OK = 1 ]; then say "   $leg: PASS"; else say "   $leg: FAIL"; fail; fi
}

release_leg() {
  disk_ok release || return
  say "== release  started $(date -Is), load $(load)"
  local ok=1 side tree src
  for side in base tip; do
    if [ $side = base ]; then
      BASE_WT=$TMPDIR/gates-base-$SHORT-$$
      git -C "$WT" worktree add --detach "$BASE_WT" "$BASE_SHA" > "$OUT/base-worktree.log" 2>&1 || { say "   base: cannot check out $BASE_SHA"; ok=0; BASE_WT=""; continue; }
      mark_tree "$BASE_WT" base-worktree
      src=$BASE_WT
    else
      src=$WT
    fi
    disk_ok "release ($side)" || { ok=0; continue; }
    tree=$TMPDIR/gates-$SHORT-release-$side-$$
    local targets=$REL_TARGETS
    # A base older than the netlab-gates target (2026-12-31) has no such target: the whole tree.
    if [ -n "$targets" ] && ! grep -rq "netlab-gates" "$src/sim/CMakeLists.txt"; then targets=""; fi
    # shellcheck disable=SC2086
    build_tree "release-$side" "$src" "$tree" "$CC_GCC" "$CXX_GCC" Release $targets
    say "   $side ($(git -C "$src" rev-parse --short=8 HEAD)) build: $BUILD_LINE"
    if [ $BUILD_OK = 1 ]; then
      # shellcheck disable=SC2086
      run_ctest "release-$side" "$tree" $F_RELEASE
      say "   $side $CTEST_LINE"
      keep_reports "$tree" "$OUT/$side-reports"
      [ $side = tip ] && [ $CTEST_OK = 0 ] && ok=0
      [ $side = base ] && [ $CTEST_OK = 0 ] && say "   (the base's own failures do not fail the leg; they leave its comparison incomplete)"
    else
      ok=0
    fi
    rm -rf "$tree"; TREE=""
    if [ $side = base ] && [ -n "$BASE_WT" ]; then
      git -C "$WT" worktree remove --force "$BASE_WT" >/dev/null 2>&1; rm -rf "$BASE_WT"; BASE_WT=""
    fi
  done
  # The comparison: bytes, then what moved.
  local B=$OUT/base-reports T=$OUT/tip-reports cmpok=1
  if [ -d "$B" ] && [ -d "$T" ]; then
    local same=0 differ=0 only=0 f
    for f in $( (cd "$B" && ls; cd "$T" && ls) | sort -u); do
      if [ ! -f "$B/$f" ] || [ ! -f "$T/$f" ]; then echo "ONLY_ONE_SIDE $f"; only=$((only+1))
      elif cmp -s "$B/$f" "$T/$f"; then echo "same $f"; same=$((same+1))
      else echo "DIFFER $f"; differ=$((differ+1)); fi
    done > "$OUT/release-bytes.txt"
    say "   reports: $same byte-identical, $differ differ, $only on one side only (release-bytes.txt)"
    [ $((differ + only)) -gt 0 ] && cmpok=0
    local mv=$WT/sim/tools/opnet/validation_moves.py
    if ls "$B"/validation-report-*.json >/dev/null 2>&1 && ls "$T"/validation-report-*.json >/dev/null 2>&1; then
      python3 -I "$mv" "$B" "$T" --all > "$OUT/release-moves-suite.txt" 2>&1
    fi
    [ -f "$B/collisions-report.json" ] && [ -f "$T/collisions-report.json" ] &&
      python3 -I "$mv" "$B/collisions-report.json" "$T/collisions-report.json" --all > "$OUT/release-moves-collisions.txt" 2>&1
    [ -f "$B/wlan-pcf-report.json" ] && [ -f "$T/wlan-pcf-report.json" ] &&
      python3 -I "$mv" "$B/wlan-pcf-report.json" "$T/wlan-pcf-report.json" --all > "$OUT/release-moves-pcf.txt" 2>&1
    local what line n
    for what in suite collisions pcf; do
      if [ -f "$OUT/release-moves-$what.txt" ]; then
        line=$(grep -m1 'statistics moved of' "$OUT/release-moves-$what.txt")
        say "   moved ($what): ${line:-no count line, see release-moves-$what.txt}"
        n=$(sed -n 's/^\([0-9]*\) statistics moved of.*/\1/p' <<< "$line")
        { [ -z "$n" ] || [ "$n" != 0 ]; } && cmpok=0
      else
        say "   moved ($what): not compared, a side wrote no report"; cmpok=0
      fi
    done
  else
    say "   reports: not compared, a side has none"; cmpok=0
  fi
  if [ $ok = 1 ]; then
    if [ $cmpok = 1 ]; then say "   release: PASS, nothing moved"
    else say "   release: PASS, and the comparison needs reading (above)"; [ $RESULT = 0 ] && RESULT=4; fi
  else
    say "   release: FAIL"; fail
  fi
}

if [ -f "$PRECHECK" ]; then
  t0=$(now)
  nice bash "$PRECHECK" "$WT" "$BASE_SHA" > "$OUT/precheck.log" 2>&1
  prc=$?
  say "== precheck  $PRECHECK $WT $BASE_SHA: exit $prc, $(( $(now) - t0 )) s (precheck.log)"
  if [ $prc = 3 ]; then
    say "   a changed file does not compile: no leg run"
    grep -E 'FAIL' "$OUT/precheck.log" | head -20 | sed 's/^/   /' >> "$S"
    say "result: FAIL (exit 3)"; say "finished: $(date -Is), load $(load)"; cat "$S"; exit 3
  fi
  [ $prc = 2 ] && say "   precheck refused (usage or environment, see precheck.log); the legs run"
else
  say "== precheck  none: this checkout predates sim/tools/dev/precheck.sh (#420, main 32db37f3)"
fi
[ $want_debug = 1 ] && simple_leg debug "$CC_GCC" "$CXX_GCC" Debug $F_DEBUG
[ $want_release = 1 ] && release_leg
[ $want_clang = 1 ] && simple_leg clang "$CC_CLANG" "$CXX_CLANG" Release $F_CLANG
case $RESULT in
  0) say "result: PASS (exit 0)" ;;
  3) say "result: FAIL (exit 3)" ;;
  4) say "result: PASS, release comparison to read (exit 4)" ;;
esac
say "finished: $(date -Is), load $(load)"
cat "$S"
exit $RESULT
