# Third-party code, each library isolated in its own directory with its licence and a
# PROVENANCE.md that names the upstream repository, commit, the files taken and every change
# (sim/CONTRACT.md, "Third-party and open-source code"). Never merged into model code: a module
# links the library and talks to it through its public API, as sim/modules/quic does.
#
# C, not C++: the libraries are built with the compiler's C front end and none of
# netlab_warnings' -Werror set (their warnings are upstream's to fix, not ours to mask in a fork).
# They do get the sanitizers, so that a fault on either side of the boundary is reported.
enable_language(C)

add_library(netlab_third_party_flags INTERFACE)
target_compile_options(netlab_third_party_flags INTERFACE $<$<COMPILE_LANGUAGE:C>:-std=gnu11 -w>)
if(NETLAB_TSAN)
  target_compile_options(netlab_third_party_flags INTERFACE -fsanitize=thread -g)
elseif(NETLAB_SANITIZE)
  target_compile_options(netlab_third_party_flags INTERFACE -fsanitize=address,undefined -fno-omit-frame-pointer -g)
endif()

add_subdirectory(picotls)
add_subdirectory(picoquic)
add_subdirectory(ns3)
