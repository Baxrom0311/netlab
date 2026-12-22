#!/bin/sh
# Compiler launcher for the C sources of netlab_refport (finding K50).
#
# Runs the compile it is given, then moves that object's .data and .bss into two sections of their
# own, netlab_ref_data and netlab_ref_bss. Every mutable object with static storage in a reference
# file -- file-scope variables and function statics alike -- is then inside
# [__start_netlab_ref_data, __stop_netlab_ref_data) or the same for _bss, which the linker defines
# for any section whose name is a C identifier, and src/ref_state.cpp can save the two ranges at
# load and put them back when a new Network begins. No reference source is edited, and nothing
# has to know the name of a single variable.
#
set -e
"$@"
out=
prev=
for a in "$@"; do
  if [ "$prev" = "-o" ]; then out=$a; fi
  prev=$a
done
case "$out" in
  *.o) ;;
  *) exit 0 ;;
esac
# Which sections. GCC puts all of a file's objects in `.data` and `.bss`, and those two are moved.
# Clang with AddressSanitizer gives every global a section of its own, `.data.<name>` or
# `.bss.<name>`, and those are moved -- and then the two PLAIN sections are left where they are,
# because what Clang keeps in them in such a build is the sanitizers' own: UBSan's record of which
# source locations it has already reported lives in `.data`. Measured, with the plain sections
# moved as well: every Network that began rewound that record, the same shift at
# ref/src/ip_addr_v4.ex.c:1561 was reported once per network instead of once per process, and
# netlab_refport_tests took 125 s under ctest instead of 9.
#
# That is an assumption about a compiler, so it is checked on every object and not trusted: when
# an object has per-object sections, any named data object still sitting in plain `.data` or
# `.bss` that is not the sanitizer's fails the compile, by name.
#
# Left alone always: `.data.rel*`, where a position-independent GCC build puts initialised data
# that holds a pointer, and the sanitizer its descriptors of every global. The audit
# (sim/tools/opnet/ref_state_audit.py) fails if an object that holds state is in there.
#
# The flags are given with the new name, which also gives a NOBITS section contents (zeros);
# without them a renamed .bss would stay NOBITS and the linker would take it for ordinary bss.
names=$("${NETLAB_READELF:-readelf}" -SW "$out" | sed -n 's/^ *\[ *[0-9]*\] \([^ ]*\) .*/\1/p')
per_object=no
for s in $names; do
  case "$s" in
    .data.rel|.data.rel.*) ;;
    .data.*|.bss.*) per_object=yes ;;
  esac
done
if [ "$per_object" = yes ]; then
  stray=$("${NETLAB_OBJDUMP:-objdump}" -t "$out" |
    awk 'NF >= 5 && ($(NF-2) == ".data" || $(NF-2) == ".bss") && / O / && $NF !~ /^(__odr_asan_gen_|__asan_|__ubsan_|__sancov_|\.L)/ { print $NF }')
  if [ -n "$stray" ]; then
    echo "cc_ref_state_sections.sh: $out has per-object data sections AND these objects in plain .data/.bss," >&2
    echo "  which would not be put back when a Network begins: $stray" >&2
    rm -f "$out"
    exit 1
  fi
fi
args=
for s in $names; do
  case "$s" in
    .data.rel|.data.rel.*) ;;
    .data|.bss)
      if [ "$per_object" = no ]; then
        args="$args --rename-section $s=netlab_ref_${s#.},alloc,load,data,contents"
      fi ;;
    .data.*) args="$args --rename-section $s=netlab_ref_data,alloc,load,data,contents" ;;
    .bss.*) args="$args --rename-section $s=netlab_ref_bss,alloc,load,data,contents" ;;
  esac
done
if [ -n "$args" ]; then
  # shellcheck disable=SC2086  # one word per option, on purpose
  "${NETLAB_OBJCOPY:-objcopy}" $args "$out"
fi
