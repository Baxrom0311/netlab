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
# .bss carries no bytes in an object file, so it is first given contents (zeros); otherwise the
# renamed section would stay NOBITS and be merged back with the ordinary .bss.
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
"${NETLAB_OBJCOPY:-objcopy}" \
  --set-section-flags .bss=alloc,load,contents,data \
  --rename-section .bss=netlab_ref_bss \
  --rename-section .data=netlab_ref_data \
  "$out"
