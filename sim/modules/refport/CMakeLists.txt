# netlab_refport -- compiles reference C into this product.
#
# Two kinds of file live here and they are kept apart on purpose:
#   include/, src/   ours: the reconstructed <opnet.h> and the extern "C" shim over
#                    netlab::process::kp. See sim/CONTRACT.md on provenance marks.
#   ref/             the reference's own sources, byte-for-byte, each with a provenance header
#                    naming the file it came from.
#
# ref/include/ also holds the reference's own kernel-side headers -- atc.h, oma_ot.h, vos.h and
# their closure -- copied from the reference VM's sys\include. include/opnet.h now includes vos.h
# from there in place of nine hand-written lines, so every translation unit in this module reaches
# it, and vos.h:31 is an #error without a host macro.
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
  src/refport_fsm.cpp
  src/refport_models.cpp
  ref/src/oms_stat_support.ex.c
  ref/src/oms_gw.ex.c
  ref/src/isakmp_support.ex.c
  ref/src/sink.pr.c)

target_include_directories(netlab_refport PUBLIC include ref/include)
# vos.h:31 is `#error ** Missing host type definition **` unless one host macro is set; of the
# ones it accepts this is the one that matches this machine. Without it 255 of the 555 reference
# sources stop at the preprocessor.
target_compile_definitions(netlab_refport PUBLIC HOST_PC_INTEL_LINUX)
target_link_libraries(netlab_refport PUBLIC netlab_process netlab_packet netlab_rng netlab_core)

# Warnings and sanitizers: reference C is held to exactly what the rest of the product is held
# to. netlab_warnings is -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Werror plus ASan and
# UBSan, and all four reference files under ref/src/ compile under all of it unmodified -- which
# was not expected and is worth knowing, because the usual assumption is that 2008 C needs the bar
# lowered. No per-file relaxation is configured here, deliberately: the moment one is added it
# stops being visible which reference files meet the bar and which were waved through. A file
# that does not meet it is a decision to take then, on that file, in its own commit.
#
# It is not free, and the measurement says how much it costs: of the reference sources that clear
# `gcc -fsyntax-only` against this module's headers, roughly half also clear the project's full
# warning set. The exact figures and how they moved are in sim/tools/opnet/README.md, because they
# move with every change to opnet.h; what belongs here is which files were taken and why.
#
# ip/ip_addr_v4.ex.c -- the file whose header pulls prg_ip_address.h onto 444 of the 555 sources'
# include paths, and the natural next port -- is one of the files that does not clear the set: it
# raises 17 -Wsign-conversion and -Wconversion errors. The control measurement that settles what
# to do about that is new, and it is not a per-file relaxation. The reference's OWN kernel include
# tree turns out to be readable, on the Windows VM at
# C:\Program Files\OPNET\14.5.A\sys\include, so the same sources can now be compiled against the
# headers they were written for. Against those, 476 of 555 compile and only 80 clear the warning
# set -- 17 per cent, against about half of a much smaller set here -- and ip_addr_v4.ex.c raises
# 19 diagnostics there against the 17 it raises here. The warning set is therefore not rejecting
# this module's reconstruction; it is rejecting the reference's own signed/unsigned and double/int
# mixing, in the reference's own macros (IP_ADDRESS_COMPONENT_GET/SET in the installation's
# ip_addr_v4.h, and size_t from the C library). No header change can fix that. Porting the file
# needs either the per-file relaxation this CMakeLists refuses or edits to C that ref/ marks as
# verbatim, and that is a decision for the owner, not one to take quietly here.
#
# The generated .pr.c files are in the same position, measured over all 172 with
# include/opnet_fsm.h in place: 61 preprocess, 51 of those compile, and of those 51 exactly TWO
# clear the full warning set -- ref/src/sink.pr.c, which is here, and
# utilities/oms/oms_resource_manager.pr.c, which is not (its only job is to spawn
# `oms_simple_cpu`, and that model does not compile, so porting it would register a model that
# looks like it unblocks 158 devices and does nothing).
#
# One of the classes that stop the other 49 cannot be reached from a macro:
#   -Wunused-parameter   a model with no state variables has a generated _op_<model>_svar whose
#                        body is `*var_p_ptr = OPC_NIL;`, so two of its three parameters are
#                        named only inside FIN_MT's argument. That is a real parameter list in
#                        generated text (ip/nhrp, ip/legacy_protocols, ip/router_security,
#                        ip/ip_system_management).
#
# The second one RECORDED HERE AS UNREACHABLE IS REACHABLE, and the correction belongs next to the
# claim it corrects. -Wunused-but-set-variable fires on `op_sv_ptr` in a function-block helper or
# a diagnostic block that touches no state variable; FSM_ENTER covers the model's own FSM
# procedure and nothing covers the helpers. What was tried and measured before was making opnet.h's
# default FIN_PREAMBLE_DEC declare a dummy op_sv_ptr and FIN discard it, and that does take the
# clean count from 2 to 0, because a .pr.c redefines FIN_PREAMBLE_DEC to EMPTY again for
# _op_<model>_init, _alloc and _svar. That is a fact about THAT MECHANISM, not about the class. A
# `_Pragma ("GCC diagnostic ignored ...")` pair around FIN's two preamble macros does work, on
# GCC 15 and Clang 21 both, and the region it covers holds exactly one declaration, op_sv_ptr's.
# Measured on this machine, 2026-12-20, by wrapping FIN and re-running the scan below:
# it takes the count that clears the full warning set from 2 to 5, adding gna/gna_conn_cli,
# tpal/tpal_intf_aal5_v2 and tpal/tpal_intf_ncp_v2.
#
# It is NOT adopted here, and the reason is not caution about the pragma. None of those three is a
# self-contained machine: all three are reached only through infrastructure this product does not
# yet have (the tpal service registry and the gna application framework), so adopting it would
# raise a count without making a model runnable, and relaxing a -Wall diagnostic for the whole
# reconstructed header is a decision worth taking against a port that it unblocks.
#
# The rest are the reference's own arithmetic (-Wconversion in 30 of them), which is the same
# decision ip_addr_v4.ex.c raised above.
target_link_libraries(netlab_refport PUBLIC netlab_warnings)

# tests/chain_probe_fsm.c is OURS, in the generated form, and is a TEST fixture rather than part
# of the library: it exists because the one generated file the product ships -- sink.pr.c -- has
# no temporary that crosses a state, so it cannot test the engine's chain mode. Its header says
# what was taken from the reference (the form) and what was not (any line of it). It is compiled
# as C, under the same warning set and sanitizers as ref/src, with no relaxation.
add_executable(netlab_refport_tests
  tests/test_oms_stat_support.cpp
  tests/test_oms_gw.cpp
  tests/test_isakmp_support.cpp
  tests/test_sink_pr.cpp
  tests/chain_probe_fsm.c
  tests/test_chain_mode.cpp)
target_link_libraries(netlab_refport_tests PRIVATE netlab_refport Catch2::Catch2WithMain)
add_test(NAME netlab_refport_tests COMMAND netlab_refport_tests)
