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
  src/ref_ip_support.cpp
  ref/src/oms_stat_support.ex.c
  ref/src/oms_gw.ex.c
  ref/src/isakmp_support.ex.c
  ref/src/sink.pr.c
  ref/src/ip_encap_v4.pr.c)

target_include_directories(netlab_refport PUBLIC include ref/include)
# vos.h:31 is `#error ** Missing host type definition **` unless one host macro is set; of the
# ones it accepts this is the one that matches this machine. Without it 255 of the 555 reference
# sources stop at the preprocessor.
target_compile_definitions(netlab_refport PUBLIC HOST_PC_INTEL_LINUX)
target_link_libraries(netlab_refport PUBLIC netlab_process netlab_packet netlab_rng netlab_core)
# netlab_ip: ref/src/ip_encap_v4.pr.c is an IP model, and src/ref_ip_support.cpp satisfies the
# reference's own ip support library over this module's formats and protocol table rather than
# over a second copy of them. netlab_ip does not link netlab_refport, so there is no cycle.
target_link_libraries(netlab_refport PUBLIC netlab_ip)

# ---- the warning bar, and the one exception to it -----------------------------------------------
#
# netlab_warnings is -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Werror plus ASan and UBSan,
# and it applies to every file in this module, ours and the reference's alike.
target_link_libraries(netlab_refport PUBLIC netlab_warnings)

# THE EXCEPTION, and the whole of it. Three classes of diagnostic are switched off for the
# reference's own C -- the files under ref/src/ and the ref/include/ headers they pull in -- and
# for nothing else. The owner authorised it on 2026-12-20 after the measurement below; sim/AGENTS.md
# section 10 carries the rule it creates.
#
# WHY these three and not a lower bar generally: each is a mechanical consequence of 2008 C that
# cannot be fixed without editing code that ref/ marks as verbatim, and CONTRACT.md's one condition
# on using the reference's source at all is that its provenance stays answerable. A category that
# is NOT such a consequence is a category where the reference may be telling us something, so
# -Wpedantic as a whole, -Wformat=, -Wswitch and the pointer-cast classes are deliberately NOT
# here -- they would have taken the count to 356 and 456, and that extra 100 is refused.
#
# Measured on this machine, 2026-12-20, by running the bar over all 555 reference sources against
# this module's headers (sim/tools/opnet/port_gap.py --mode warn for the first row; the same scan
# with each flag set added for the rest). "clears" means would survive the build's flags; it still
# says nothing about linking or behaviour.
#
#   full bar, as it stood                                                  130 of 555
#   + strict-prototypes + the conversion family                            184 of 555   (+54)
#   + the unused family as well                                            314 of 555   (+184)
#
set(NETLAB_REFPORT_VERBATIM_C_RELAXATION
    # A non-prototype declaration -- `typedef void (*vproc) ();` at ref/include/oms_gw.h:47 is the
    # one this module hits today. Clang's -Wpedantic implies -Wstrict-prototypes and GCC's does
    # not, so without this the tree builds under GCC 15 and not under Clang 21. Compiling ref/src
    # as C23 was measured as the alternative that costs no relaxation, and REGRESSES: C23 makes
    # `()` mean `(void)`, which turns the reference's own forward declarations into conflicts with
    # its own definitions and takes 421 of 555 compiling down to 414, in seven files with the
    # identical cause (gna_http_mgr.pr.c, gna_phase_cli.pr.c, traffic_engine.pr.c,
    # frms_fr_ipif_v3.pr.c, frms_frad_mgr_v2.pr.c, lane_auto_addr.ex.c, sip_UAS.pr.c).
    -Wno-strict-prototypes
    # The conversion family: the reference's own signed/unsigned and double/int mixing, inside its
    # own macros. ip/ip_addr_v4.ex.c -- the natural next port, whose header puts prg_ip_address.h
    # on 444 of the 555 sources' include paths -- raises exactly 17 and all 17 are these, inside
    # IP_ADDRESS_COMPONENT_GET/SET, its own IpT_Address typedef, and size_t from strlen/memcpy.
    # The control says the reconstruction is not the cause: against the reference's OWN kernel
    # headers only 80 of 476 clear the same bar, and that file raises 19 there against 17 here.
    -Wno-conversion
    -Wno-sign-conversion
    -Wno-float-conversion
    -Wno-sign-compare
    -Wno-type-limits
    # The unused family: a macro artefact, established by #204. -Wunused-but-set-variable fires on
    # the generated `op_sv_ptr` in a function-block helper that touches no state variable, because
    # FSM_ENTER covers a model's own FSM procedure and nothing covers its helpers;
    # -Wunused-parameter fires on the generated _op_<model>_svar of a model with no state
    # variables, whose body is `*var_p_ptr = OPC_NIL;`. Neither is reachable from a header change
    # that does not also change what FIN means.
    -Wno-unused-but-set-variable
    -Wno-unused-but-set-parameter
    -Wno-unused-parameter
    -Wno-unused-variable
    -Wno-unused-function)

# WHAT THIS DOES NOT COVER, and this is the justification rather than a caveat:
#   * ASan and UBSan are untouched. A ported file is still exercised by a test under both, which is
#     what catches the conversion defects that bite at runtime -- a truncating assignment, a
#     negative index, a signed overflow. The relaxation silences the compiler, not the sanitizers.
#   * OUR code keeps the full bar, with no exception: src/opnet_c_shim.cpp, src/prg_c_shim.cpp,
#     src/refport_fsm.cpp, src/refport_models.cpp, include/, and tests/chain_probe_fsm.c, which is
#     ours in the reference's generated FORM but not one line of its text.
#   * A ref/include/ header included by one of OUR files is compiled under the full bar there,
#     because this is a property of the reference's translation units and not of the headers.
#   * It is not a licence to port a file that merely compiles. "Ported" still means compiled in AND
#     exercised by a test (sim/AGENTS.md section 6).
#
# TO REVERT: delete the set(NETLAB_REFPORT_VERBATIM_C_RELAXATION ...) block above and the
# set_source_files_properties call below. Nothing else depends on either.
set_source_files_properties(
  ref/src/oms_stat_support.ex.c
  ref/src/oms_gw.ex.c
  ref/src/isakmp_support.ex.c
  ref/src/sink.pr.c
  ref/src/ip_encap_v4.pr.c
  TARGET_DIRECTORY netlab_refport
  PROPERTIES COMPILE_OPTIONS "${NETLAB_REFPORT_VERBATIM_C_RELAXATION}")

# ref/src/ip_encap_v4.pr.c is in the list above, and the exception covers it exactly. Measured on
# this machine 2026-12-20, so that what was waved through for this file is on the record:
#   * -Wsign-conversion fires ONCE, at :985, on
#       op_prg_mem_alloc (record_handle_list_size * sizeof (IpT_Encap_Interface *))
#     where record_handle_list_size is `int`. The conversion happens at the multiplication, inside
#     the reference's own expression, so no declaration in include/opnet.h can reach it.
#   * -Wunused-but-set-variable fires on exactly three sites, all in this model's own function
#     block -- ip_encap_proto_get, ip_encap_pk_destory and ip_encap_error -- because the model
#     redefines FIN_PREAMBLE_DEC/CODE at :103-104 to declare and assign op_sv_ptr, and since #206
#     vos.h owns FIN (ref/include/vos.h:782), so no macro of ours is in the expansion.
#   * -Wno-strict-prototypes is Clang's alone: 23 sites across nine ref/include headers declare
#     procedures as `foo ()`, valid C89 and not ours to rewrite. None is in the .pr.c itself.

# Which reference files were taken and why belongs here; the figures move with every change to
# opnet.h and live in sim/tools/opnet/README.md.
#
# ip/ip_addr_v4.ex.c is now reachable and is NOT taken in this commit: the relaxation makes it
# compile, and porting it still means a test that exercises it, which is its own change.
#
# utilities/oms/oms_resource_manager.pr.c clears every bar and is still refused: its only job is to
# spawn `oms_simple_cpu`, and that model does not compile, so porting it would register a model
# that looks like it unblocks 158 devices and does nothing.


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
  tests/test_chain_mode.cpp
  tests/test_ip_encap_v4.cpp)
target_link_libraries(netlab_refport_tests PRIVATE netlab_refport Catch2::Catch2WithMain)
add_test(NAME netlab_refport_tests COMMAND netlab_refport_tests)
