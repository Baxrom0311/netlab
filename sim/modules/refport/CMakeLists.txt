# netlab_refport -- compiles reference C into this product.
#
# Two kinds of file live here and they are kept apart on purpose:
#   include/, src/   ours: the reconstructed <opnet.h> and the extern "C" shim over
#                    netlab::process::kp. See sim/CONTRACT.md on provenance marks.
#   ref/             the reference's own sources, byte-for-byte, each with a provenance header
#                    naming the file it came from.
#
# The root CMakeLists declares LANGUAGES CXX only, because until now nothing in this tree was C.
# Reference model code is plain C and must be compiled as C: compiling it as C++ would change
# what `ref/` means (it would stop being the reference's file and start being a C++ reading of
# it) and would reject valid C that the reference relies on.
enable_language(C)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

add_library(netlab_refport
  src/opnet_c_shim.cpp
  src/prg_c_shim.cpp
  ref/src/oms_stat_support.ex.c
  ref/src/oms_gw.ex.c)

target_include_directories(netlab_refport PUBLIC include ref/include)
target_link_libraries(netlab_refport PUBLIC netlab_process netlab_packet netlab_rng netlab_core)

# Warnings and sanitizers: reference C is held to exactly what the rest of the product is held
# to. netlab_warnings is -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Werror plus ASan and
# UBSan, and both reference files under ref/src/ compile under all of it unmodified -- which was
# not expected and is worth knowing, because the usual assumption is that 2008 C needs the bar
# lowered. No per-file relaxation is configured here, deliberately: the moment one is added it
# stops being visible which reference files meet the bar and which were waved through. A file
# that does not meet it is a decision to take then, on that file, in its own commit.
#
# It is not free, and the measurement says how much it costs: of the 150 reference sources that
# clear `gcc -fsyntax-only` against this module's headers, only 74 also clear the project's full
# warning set. ip/ip_addr_v4.ex.c -- the file whose header pulls prg_ip_address.h onto 444 of the
# 555 sources' include paths, and the natural second port -- is one of the 76 that do not: it
# raises 17 -Wsign-conversion and -Wconversion errors. Porting it therefore needs either the
# relaxation this file refuses or edits to the reference's own C, and both are decisions to take
# on their own. ref/src/oms_gw.ex.c was chosen instead: a 1-header closure, five kernel calls, all
# of them the List, and clean under the full set. A file
# that does not meet it is a decision to take then, on that file, in its own commit.
target_link_libraries(netlab_refport PUBLIC netlab_warnings)

add_executable(netlab_refport_tests
  tests/test_oms_stat_support.cpp
  tests/test_oms_gw.cpp)
target_link_libraries(netlab_refport_tests PRIVATE netlab_refport Catch2::Catch2WithMain)
add_test(NAME netlab_refport_tests COMMAND netlab_refport_tests)
