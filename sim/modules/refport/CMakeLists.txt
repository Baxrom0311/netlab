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
  ref/src/oms_gw.ex.c
  ref/src/isakmp_support.ex.c)

target_include_directories(netlab_refport PUBLIC include ref/include)
target_link_libraries(netlab_refport PUBLIC netlab_process netlab_packet netlab_rng netlab_core)

# Warnings and sanitizers: reference C is held to exactly what the rest of the product is held
# to. netlab_warnings is -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Werror plus ASan and
# UBSan, and all three reference files under ref/src/ compile under all of it unmodified -- which
# was not expected and is worth knowing, because the usual assumption is that 2008 C needs the bar
# lowered. No per-file relaxation is configured here, deliberately: the moment one is added it
# stops being visible which reference files meet the bar and which were waved through. A file
# that does not meet it is a decision to take then, on that file, in its own commit.
#
# It is not free, and the measurement now says both how much it costs AND whose fault it is. Of
# the 159 reference sources that clear `gcc -fsyntax-only` against this module's headers, 78 also
# clear the project's full warning set (GCC 15.2.0, Debug, this machine, 2026-12-20). The control
# that settles the question is new: the reference's OWN kernel include tree is readable on the
# Windows VM at C:\Program Files\OPNET\14.5.A\sys\include, so the same sources can be compiled
# against the headers they were written for. Against those, 476 of 555 compile and only 80 clear
# the warning set -- 17 per cent, against our 49 per cent of a smaller set -- and
# ip/ip_addr_v4.ex.c raises 19 diagnostics there against the 17 it raises here. The warning set is
# therefore not rejecting our reconstruction; it is rejecting the reference's own signed/unsigned
# and double/int mixing, inside the reference's own macros. No header change can fix that, so
# porting ip_addr_v4.ex.c still needs either the per-file relaxation this file refuses or edits to
# the C it marks as verbatim, and that remains a decision for the owner rather than one to take
# quietly here.
target_link_libraries(netlab_refport PUBLIC netlab_warnings)

add_executable(netlab_refport_tests
  tests/test_oms_stat_support.cpp
  tests/test_oms_gw.cpp
  tests/test_isakmp_support.cpp)
target_link_libraries(netlab_refport_tests PRIVATE netlab_refport Catch2::Catch2WithMain)
add_test(NAME netlab_refport_tests COMMAND netlab_refport_tests)
