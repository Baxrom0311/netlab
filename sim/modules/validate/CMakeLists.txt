# netlab_validate: the OPNET comparison harness (validation cases, statistics, reports).
add_library(netlab_validate
  src/reduction.cpp
  src/stats.cpp
  src/reference.cpp
  src/opnet_export.cpp
  src/opnet_rtable.cpp
  src/case.cpp
  src/cases.cpp
  src/case_tcp_transfer.cpp
  src/case_aloha_bus_collisions.cpp
  src/case_dist_outcome_visualizer.cpp
  src/case_eth_coax_collisions.cpp
  src/case_eth_switched_lan.cpp
  src/case_stb_root_and_path_cost.cpp
  src/case_rpg_self_similar.cpp
  src/case_wlan_dcf.cpp
  src/case_wlan_pcf.cpp
  src/case_wlan_11e.cpp
  src/case_atm_svc_call.cpp
  src/case_atm_cbr_ubr.cpp
  src/case_ip_forward_chain.cpp
  src/case_udp_app_throughput.cpp
  src/udp_app_bridge.cpp
  src/case_rip_convergence.cpp
  src/case_ospf_convergence.cpp
  src/run_support.cpp
  src/runner.cpp
  src/sweep.cpp
  src/report.cpp
  src/vm.cpp)
target_include_directories(netlab_validate PUBLIC include)
target_link_libraries(netlab_validate PUBLIC
  netlab_core netlab_kernel netlab_rng netlab_results netlab_model netlab_packet netlab_netmodel netlab_process
  netlab_ethernet netlab_ip netlab_tcp netlab_udp netlab_apps netlab_rip netlab_ospf netlab_netaddr
  netlab_wireless
  # the reference's own WLAN MAC, for wlan-dcf-two-station-refmac (src/case_wlan_dcf.cpp)
  netlab_refport
  # the device library's ATM documents, instantiated for atm-uni-svc-call (src/case_atm_svc_call.cpp)
  netlab_devices netlab_model_json
  # a device document's radios on the radio medium, for wlan-pcf-vs-dcf (src/case_wlan_pcf.cpp)
  netlab_wireless_devices
  netlab_warnings)
# netlab_refport: `dist-outcome-visualizer` runs the reference's own dist_source.pr.c, which that
# module compiles and registers under the reference's model name. netlab_refport does not link
# netlab_validate, so there is no cycle.
target_link_libraries(netlab_validate PUBLIC netlab_refport)
# The case files sit next to the sources and are included by name (case_ospf_convergence.hpp).
target_include_directories(netlab_validate PRIVATE src)

# Default locations of the checked-in reference tree and of the OPNET-side scripts, so the CLI
# works from any working directory inside a checkout.
set(NETLAB_VALIDATE_REFERENCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../validation/reference")
set(NETLAB_VALIDATE_TOOLS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/opnet")
target_compile_definitions(netlab_validate PRIVATE
  NETLAB_VALIDATE_REFERENCE_DIR="${NETLAB_VALIDATE_REFERENCE_DIR}"
  NETLAB_VALIDATE_TOOLS_DIR="${NETLAB_VALIDATE_TOOLS_DIR}"
  NETLAB_VALIDATE_DEVICE_LIB_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../model/library/devices")

add_executable(netlab-validate src/main.cpp)
target_link_libraries(netlab-validate PRIVATE netlab_validate)
target_compile_definitions(netlab-validate PRIVATE
  NETLAB_VALIDATE_REFERENCE_DIR="${NETLAB_VALIDATE_REFERENCE_DIR}"
  NETLAB_VALIDATE_TOOLS_DIR="${NETLAB_VALIDATE_TOOLS_DIR}")

add_executable(netlab_validate_tests
  tests/test_stats.cpp
  tests/test_sweep.cpp
  tests/test_reference.cpp
  tests/test_opnet_export.cpp
  tests/test_opnet_rtable.cpp
  tests/test_cases.cpp
  tests/test_case_aloha_bus_collisions.cpp
  tests/test_case_eth_coax_collisions.cpp
  tests/test_case_atm_svc_call.cpp
  tests/test_case_atm_cbr_ubr.cpp
  tests/test_case_ip_forward_chain.cpp
  tests/test_udp_app_case.cpp
  tests/test_case_ospf_convergence.cpp
  tests/test_report.cpp
  tests/test_endtoend.cpp
  tests/test_vm.cpp)
target_include_directories(netlab_validate_tests PRIVATE tests src)
target_compile_definitions(netlab_validate_tests PRIVATE
  NETLAB_VALIDATE_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
  NETLAB_VALIDATE_REFERENCE_DIR="${NETLAB_VALIDATE_REFERENCE_DIR}"
  NETLAB_VALIDATE_TOOLS_DIR="${NETLAB_VALIDATE_TOOLS_DIR}")
target_link_libraries(netlab_validate_tests PRIVATE netlab_validate Catch2::Catch2WithMain)
# FOUR CTEST ENTRIES FOR ONE BINARY since 2026-12-23, so that `ctest -j` can spread it. As a single
# test it was 770 s alone (measured that day: GCC 15.2 Debug + ASan/UBSan, load 25-51) and 970 to
# 2160 s inside a full run, one of the three longest tests of every run. Where the time went, per
# source file, from `--durations yes` in that same run: test_endtoend.cpp 474 s of 757,
# test_case_eth_coax_collisions.cpp 161 s, everything else 122 s. The four together under
# `ctest -j 4` took 125 s (load 30). sim/docs/validation.md section 10 has the measurements.
#
# The split is by Catch2 tag and changes nothing a case runs or asserts. Each row is a name and the
# test specification that selects its cases:
#   netlab_validate_tests                  everything that is neither [e2e] nor [collisions]
#   netlab_validate_tests_e2e              [e2e] but not [determinism]
#   netlab_validate_tests_e2e_determinism  [e2e][determinism], the partition/thread matrix
#   netlab_validate_tests_collisions       [collisions], with its own determinism matrix
# The first keeps the old name, so `-R netlab_validate_tests` selects all four and a command in a
# document that names the binary still means what it meant.
#
# netlab_validate_tests_partition is what makes the split safe: it lists the cases each of the four
# specifications selects and the cases of the whole binary, and fails unless every case is selected
# by exactly one. A case tagged so that it falls in none, or in two, cannot go unnoticed, and a new
# tag needs no change here because the first specification is "the rest".
#
# Each entry runs through tests/run_in_scratch.cmake, which puts the program's temporary directory
# in memory when the machine offers it and removes it afterwards. That file says why: on a busy
# disk these tests spent more wall time waiting for their small run directories than computing.
set(NETLAB_VALIDATE_TESTS_PARTS
    netlab_validate_tests                 "~[e2e]~[collisions]"
    netlab_validate_tests_e2e             "[e2e]~[determinism]"
    netlab_validate_tests_e2e_determinism "[e2e][determinism]"
    netlab_validate_tests_collisions      "[collisions]~[e2e]")
set(_netlab_vt_specs)
list(LENGTH NETLAB_VALIDATE_TESTS_PARTS _netlab_vt_len)
math(EXPR _netlab_vt_last "${_netlab_vt_len} - 1")
foreach(_i RANGE 0 ${_netlab_vt_last} 2)
  math(EXPR _j "${_i} + 1")
  list(GET NETLAB_VALIDATE_TESTS_PARTS ${_i} _name)
  list(GET NETLAB_VALIDATE_TESTS_PARTS ${_j} _spec)
  add_test(NAME ${_name}
    COMMAND ${CMAKE_COMMAND}
            -DNETLAB_PROGRAM=$<TARGET_FILE:netlab_validate_tests>
            "-DNETLAB_ARGS=${_spec}"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/run_in_scratch.cmake)
  list(APPEND _netlab_vt_specs "${_spec}")
endforeach()
list(JOIN _netlab_vt_specs "|" _netlab_vt_specs_joined)
add_test(NAME netlab_validate_tests_partition
  COMMAND ${CMAKE_COMMAND}
          -DNETLAB_VALIDATE_TESTS=$<TARGET_FILE:netlab_validate_tests>
          "-DNETLAB_SPECS=${_netlab_vt_specs_joined}"
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/partition.cmake)

# The wireless module's MAC beside the reference's own, in six scenarios the one capture of
# wlan-dcf-two-station never reaches (tests/test_wlan_refmac_grid.cpp). Its own binary, and one
# ctest entry per row so that `ctest -j` spreads them; the names do not begin with
# netlab_validate_tests, so `-R netlab_validate_tests` does not select them.
add_executable(netlab_wlan_refmac_grid_tests tests/test_wlan_refmac_grid.cpp)
target_include_directories(netlab_wlan_refmac_grid_tests PRIVATE src)
target_link_libraries(netlab_wlan_refmac_grid_tests PRIVATE netlab_validate Catch2::Catch2WithMain)
foreach(_row 0 1 2 3 4 5 6)
  add_test(NAME netlab_wlan_refmac_grid_${_row} COMMAND netlab_wlan_refmac_grid_tests "[grid${_row}]")
  set_tests_properties(netlab_wlan_refmac_grid_${_row} PROPERTIES TIMEOUT 1800)
endforeach()

# The `wlan-pcf-vs-dcf` builder run on its own (tests/test_wlan_pcf.cpp): a two-second smoke run in
# ctest; the timed whole minute is the hidden tag [.pcf60].
add_executable(netlab_wlan_pcf_tests tests/test_wlan_pcf.cpp)
target_include_directories(netlab_wlan_pcf_tests PRIVATE src)
target_link_libraries(netlab_wlan_pcf_tests PRIVATE netlab_validate Catch2::Catch2WithMain)
add_test(NAME netlab_wlan_pcf_smoke COMMAND netlab_wlan_pcf_tests "[pcf][smoke]")
add_test(NAME netlab_wlan_pcf_determinism COMMAND netlab_wlan_pcf_tests "[pcf][determinism]")

# The reference's WLAN-11e_study on its own 802.11e MAC (src/case_wlan_11e.cpp, tests/test_wlan_11e.cpp):
# a builder with no validation case yet, run for two seconds and at 1, 2 and 4 threads.
add_executable(netlab_wlan_11e_tests tests/test_wlan_11e.cpp)
target_include_directories(netlab_wlan_11e_tests PRIVATE src)
target_link_libraries(netlab_wlan_11e_tests PRIVATE netlab_validate Catch2::Catch2WithMain)
# The builder guard's dump (tests/test_attr_sweep.cpp): every attribute each case's builder sets,
# printed for sim/tools/opnet/probes/ntm_attr_check.py `sweep`. Hidden tag; the ctest that runs it
# is netlab_validate_builder_guard below.
add_executable(netlab_attr_sweep_tests tests/test_attr_sweep.cpp)
target_include_directories(netlab_attr_sweep_tests PRIVATE tests src)
target_link_libraries(netlab_attr_sweep_tests PRIVATE netlab_validate Catch2::Catch2WithMain)
# The builder guard: every attribute each case builder sets, held against the reference's network
# and node models (sim/tools/opnet/probes/guard-sweep/run_guard.py). A value the two-way search
# leaves unmatched and guard-sweep/classified.tsv does not account for fails it. It needs the
# guard visit's copy of the op_models networks and the installation's example networks and process
# models, and skips (77) on a machine without them. Label `extended`, so the Release gate runs it.
add_test(NAME netlab_validate_builder_guard
  COMMAND python3 -I ${CMAKE_CURRENT_SOURCE_DIR}/../../tools/opnet/probes/guard-sweep/run_guard.py
          $<TARGET_FILE:netlab_attr_sweep_tests>)
set_tests_properties(netlab_validate_builder_guard PROPERTIES LABELS extended SKIP_RETURN_CODE 77)
# The built network against the reference's, one pinned attribute set per finding (W67 on).
add_executable(netlab_builder_fidelity_tests tests/test_builder_fidelity.cpp)
target_include_directories(netlab_builder_fidelity_tests PRIVATE tests src)
target_link_libraries(netlab_builder_fidelity_tests PRIVATE netlab_validate Catch2::Catch2WithMain)
add_test(NAME netlab_builder_fidelity_tests COMMAND netlab_builder_fidelity_tests)
add_test(NAME netlab_wlan_11e_smoke COMMAND netlab_wlan_11e_tests "[w11e][smoke]")
add_test(NAME netlab_wlan_11e_determinism COMMAND netlab_wlan_11e_tests "[w11e][determinism]")
add_test(NAME netlab_wlan_11e_moving COMMAND netlab_wlan_11e_tests "[w11e][moving]")
# The moving test (300 s, the roaming regression guard: every station leaves BSS 1 and joins BSS 2)
# has no label, so every ordinary `ctest` runs it. It is not `long` although it is short enough
# (156 s under Clang 21.1.8 Debug with ASan and UBSan, 2026-12-31): the long gate is run as
# `ninja netlab-validate && ctest -L "long|agreement"`, and that target does not build
# netlab_wlan_11e_tests, so a `long` label would make the gate report it as not run.
# The scenario's whole 720 s, once and at 1, 2 and 4 threads. Label `extended`, NOT `long`: `long`
# is the gate every wlan/refport change runs, and these would triple it. The label must not CONTAIN
# `long` either, because ctest's -L is a regular expression: `xlong`, the first name, was picked up
# by `ctest -L "long|agreement"` (measured 2026-12-31, the Release tree of 86ef6c5e). Their names
# carry `validate_suite`, so that the usual `-E "collisions|validate_suite"` leaves them out as
# well; `-LE extended` leaves out exactly these, `-L extended` runs exactly these.
add_test(NAME netlab_validate_suite_extended_wlan_11e_full COMMAND netlab_wlan_11e_tests "[.w11e-full]")
add_test(NAME netlab_validate_suite_extended_wlan_11e_determinism COMMAND netlab_wlan_11e_tests "[.w11e-full-determinism]")
set_tests_properties(netlab_wlan_11e_moving PROPERTIES TIMEOUT 2400)
set_tests_properties(netlab_validate_suite_extended_wlan_11e_full PROPERTIES LABELS extended TIMEOUT 3600)
set_tests_properties(netlab_validate_suite_extended_wlan_11e_determinism PROPERTIES LABELS extended TIMEOUT 10800)

# Every format name that more than one module declares must be declared identically. This is the
# only check in the tree that looks at all of them at once, so it is the only target that links
# every module that registers a format; it is deliberately separate from netlab_validate_tests,
# which must stay a test of the reference cases.
#
# The second file holds every ICI format that carries a reference file's name to the defaults
# that file declares (sim/tools/opnet/ici_reference_defaults.tsv, generated from the installation
# by sim/tools/opnet/ici_default_check.py). It also walks `rip` and the formats the ported
# reference models register, which is why netlab_rip and netlab_refport are linked.
#
# The third does the same for packet formats and the set-at-creation flag of each field
# (sim/tools/opnet/pk_reference_fields.tsv, generated by sim/tools/opnet/pk_field_check.py;
# finding K146).
add_executable(netlab_format_agreement_tests
  tests/test_format_agreement.cpp
  tests/test_ici_reference_defaults.cpp
  tests/test_pk_reference_fields.cpp)
target_compile_definitions(netlab_format_agreement_tests PRIVATE
  NETLAB_ICI_REFERENCE_DEFAULTS="${CMAKE_CURRENT_SOURCE_DIR}/../../tools/opnet/ici_reference_defaults.tsv"
  NETLAB_PK_REFERENCE_FIELDS="${CMAKE_CURRENT_SOURCE_DIR}/../../tools/opnet/pk_reference_fields.tsv")
target_link_libraries(netlab_format_agreement_tests PRIVATE
  netlab_apps netlab_arp netlab_atm netlab_bgp netlab_eigrp netlab_ethernet netlab_framerelay
  netlab_ip netlab_isis netlab_mpls netlab_multicast netlab_netaddr netlab_ospf netlab_packet
  netlab_process netlab_refport netlab_rip netlab_rtesupport netlab_tcp netlab_udp netlab_wireless
  Catch2::Catch2WithMain)
add_test(NAME netlab_format_agreement_tests COMMAND netlab_format_agreement_tests)

# The reference disagreement register, machine-checked so that it can only shrink. No module is
# linked: the test reads sim/docs/reference-findings.md and holds it to its own declared count and
# to the citation rule sim/CONTRACT.md asks for. It lives here because the register spans every
# module and belongs to no one of them.
add_executable(netlab_reference_findings_tests tests/test_reference_findings.cpp)
target_compile_definitions(netlab_reference_findings_tests PRIVATE
  NETLAB_DOCS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../../docs")
target_link_libraries(netlab_reference_findings_tests PRIVATE Catch2::Catch2WithMain)
add_test(NAME netlab_reference_findings_tests COMMAND netlab_reference_findings_tests)

# What the documents cite, held to the tree: a named file or target exists, and every published
# digest has a committed producer or an open finding (sim/CONTRACT.md, "Figures in documents").
add_executable(netlab_doc_citation_tests tests/test_doc_citations.cpp)
target_compile_definitions(netlab_doc_citation_tests PRIVATE
  NETLAB_DOCS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../../docs")
target_link_libraries(netlab_doc_citation_tests PRIVATE Catch2::Catch2WithMain)
add_test(NAME netlab_doc_citation_tests COMMAND netlab_doc_citation_tests)

# The figure-provenance ledger, held to the documents it points into: every row's line must still be
# the line whose text it was anchored to (sim/tools/audit/figure_provenance.py --check; no git).
# Editing a document with rows and not running --reanchor fails here. The second test is the tool's
# own: check, re-anchor, an edited line, and --base in a merge, each in a throwaway repository.
add_test(NAME netlab_figure_provenance_anchors
  COMMAND ${CMAKE_COMMAND} -E env python3 -I
          ${CMAKE_CURRENT_SOURCE_DIR}/../../tools/audit/figure_provenance.py --check)
add_test(NAME netlab_figure_provenance_tool_tests
  COMMAND ${CMAKE_COMMAND} -E env python3 -I
          ${CMAKE_CURRENT_SOURCE_DIR}/../../tools/audit/test_figure_provenance.py)

# The pre-submit syntax check (sim/tools/dev/precheck.sh): no build tree, every new or changed C/C++
# file, syntax only. Held to fixtures it is never built from and to one real test file:
#  - the opnet.h-before-kp.hpp include order that cost a 97-minute queue on 2026-12-31 must exit 3;
#  - the same headers in the working order, and a model test whose include path (model/tools, through
#    netlab_model_json) and definitions (NLM_DEVICE_LIB_DIR, NLM_CENSUS_EXPECTED) come only from the
#    CMake files, must exit 0 with the CMake files read (PRECHECK_COMPDB=none), and say so;
#  - the same model test must exit 0 with this tree's own compile_commands.json, and say it used it.
# The compiler is this tree's own, so the GCC tree checks with GCC and the Clang tree with Clang. File
# mode reads no git, so the base-ref argument is not used.
set(NETLAB_PRECHECK ${CMAKE_SOURCE_DIR}/tools/dev/precheck.sh)
set(NETLAB_PRECHECK_FIXTURES ${CMAKE_SOURCE_DIR}/tools/dev/precheck-fixtures)
set(NETLAB_PRECHECK_MODEL_TEST ${CMAKE_SOURCE_DIR}/modules/model/tests/test_atm_devices.cpp)
add_test(NAME netlab_precheck_rejects_bad_include_order
  COMMAND ${CMAKE_COMMAND} -E env CXX=${CMAKE_CXX_COMPILER} CC=${CMAKE_C_COMPILER} PRECHECK_COMPDB=none
          bash -c "\"$0\" \"$1\" HEAD \"$2\"; rc=$?; echo \"exit status $rc, expected 3\"; test $rc -eq 3"
          ${NETLAB_PRECHECK} ${CMAKE_SOURCE_DIR}/.. ${NETLAB_PRECHECK_FIXTURES}/bad_include_order.cpp)
add_test(NAME netlab_precheck_accepts_good_files
  COMMAND ${CMAKE_COMMAND} -E env CXX=${CMAKE_CXX_COMPILER} CC=${CMAKE_C_COMPILER} PRECHECK_COMPDB=none
          bash -c "out=$(\"$0\" \"$1\" HEAD \"$2\" \"$3\"); rc=$?; echo \"$out\"; test $rc -eq 0 && grep -q \"test_atm_devices.cpp .*(cmake target \" <<< \"$out\""
          ${NETLAB_PRECHECK} ${CMAKE_SOURCE_DIR}/..
          ${NETLAB_PRECHECK_FIXTURES}/good_include_order.cpp ${NETLAB_PRECHECK_MODEL_TEST})
add_test(NAME netlab_precheck_accepts_with_compile_commands
  COMMAND ${CMAKE_COMMAND} -E env CXX=${CMAKE_CXX_COMPILER} CC=${CMAKE_C_COMPILER}
          PRECHECK_COMPDB=${CMAKE_BINARY_DIR}/compile_commands.json
          bash -c "out=$(\"$0\" \"$1\" HEAD \"$2\"); rc=$?; echo \"$out\"; test $rc -eq 0 && grep -q \"(compile_commands \" <<< \"$out\""
          ${NETLAB_PRECHECK} ${CMAKE_SOURCE_DIR}/.. ${NETLAB_PRECHECK_MODEL_TEST})

# The gate runner (sim/tools/dev/gates.sh): every refusal it makes before building anything, and the
# plan its dry run prints - the canonical ctest filters and targets of each leg. No build tree is
# made; the legs themselves are exercised by running the script (its header says how to submit it).
add_test(NAME netlab_gates_script_tests
  COMMAND bash ${CMAKE_SOURCE_DIR}/tools/dev/test_gates.sh ${CMAKE_SOURCE_DIR}/tools/dev/gates.sh ${CMAKE_SOURCE_DIR}/..)

# The landing checks (sim/tools/dev/land_check.sh), in a throwaway repository: a merge that lost a
# ledger row, a duplicate finding heading, attribution lines, and "regenerated with", which passes.
add_test(NAME netlab_land_check_script_tests
  COMMAND bash ${CMAKE_SOURCE_DIR}/tools/dev/test_land_check.sh ${CMAKE_SOURCE_DIR}/tools/dev/land_check.sh)

# The register's declared count: the recount tool and its merge driver, in throwaway repositories,
# and the committed register against the tool's count (the same rule as netlab_reference_findings_tests).
add_test(NAME netlab_findings_count_tool_tests
  COMMAND ${CMAKE_COMMAND} -E env python3 -I
          ${CMAKE_CURRENT_SOURCE_DIR}/../../tools/audit/test_findings_count.py)

# The validation suite itself, as a test: every ready case over its full seed list against the
# checked-in reference numbers. This is the one that would notice a protocol regression, so it runs
# in ctest and not only by hand. Exit status 0 = every compared statistic passed.
#
# --require-pass pins how much evidence the run must produce. Without it the test could not fail
# when its own reference data goes missing: a renamed or deleted file under
# sim/validation/reference/, or a stale NETLAB_VALIDATE_REFERENCE in the environment, turns every
# comparison into 'no-reference', which is not a failure, and the suite would exit 0 having
# compared nothing at all. The number is the total of the ready cases' statistics:
#   ptp-link-throughput-delay 9 + mm1-queue 6 + aloha-bus-collisions 12 + eth-coax-bus-csmacd 4
#   + tcp-transfer 8 + eth-switched-lan 6 + ip-forward-chain 7 + udp-app-throughput 9
#   + rip-convergence 72 + ospf-convergence 8 = 141.
# Every term is RECOMPUTED FROM A RUN rather than trusted: the per-case pass counts are read back
# out of --json for exactly this command line, and no comparison may sit in any other verdict -
# no fail, no inconclusive, no no-reference and no error. The arithmetic above and the number
# passed to --require-pass are the same number the run produces, which is the only way this gate
# is worth anything.
# Three captures of 2026-12-10 and -11 raised their own terms and took the total from 122 to 139:
# ptp-link-throughput-delay from 2 to 7, aloha-bus-collisions from 2 to 12, mm1-queue from 4 to 6.
# 2026-12-12 took it from 139 to 141: issue N-V2 was settled, so `ptp-link-throughput-delay`
# compares the link's `queuing delay (sec) -->` under two reductions where it used to collect the
# statistic on the reference side and reduce neither. That is a definition decision reaching the
# gate, which is exactly the kind of change this number exists to make visible.
# With mm1-queue captured, EVERY case in the catalogue is now compared against real runs of the
# reference simulator and not only against theory.
# aloha-bus-collisions is in this gate and not in a gate of its own, which is the decision the
# eth-coax-collisions gate below documents the other side of: a case belongs here when it agrees,
# and there when it does not. It also does NOT reproduce E-V6, which is why the ethernet gate
# below can stay a gate on a defect confined to deference.
# ospf-convergence contributes all 8 since its reference simulator capture of 2026-12-10: its
# three control-traffic numbers have no closed form (StatTarget::no_closed_form) and were
# no-reference - 5 of 8 - until opnet.ref existed.
# Adding a ready case (or a statistic to one) means raising it, which is the point.
# tcp-transfer contributes all 8 of its statistics since 2026-12-10: three of them have a closed
# form and five do not, and the five that do not are compared against the reference simulator's
# own captured numbers (`opnet.ref`), which is also why the case went from 3 to 8 rather than to 4.
#
# This number counts COMPARISONS, not independent evidence, and for tcp-transfer the two differ:
# `client.tcp|TCP.Traffic Received (bytes/sec)|sum-per-time` is reduced from the same samples as
# `client.tcp|TCP.Traffic Received (bytes)|sum` on both sides (both models write the byte count
# and then a 0.0 into the rate statistic), so it is identically the byte sum divided by the
# window length and cannot disagree unless the byte sum already does. Its eight comparisons are
# therefore six independent quantities: the 584008-byte stream (counted at both ends, which is
# the case's losslessness statement), the 405-segment count, the highest sequence number of that
# same series, the peak congestion window, the TCP-level duration and the response time. Raise
# the number when a statistic is added; do not read it as a count of independent agreements.
#
# THE CASES ARE NAMED on the command line rather than left implicit (which would run the whole
# catalogue): the cases listed there are the ones that AGREE with their reference. The list and
# the number are checked against each other by the gate itself - during the 2026-12-10 integration
# a case was raised in the number and left out of the list twice, and both times the run came back
# with the arithmetic short by exactly that case's statistics.
# `eth-coax-collisions` is deliberately not among them, because it does not agree and must not -
# it has a gate of its own below, on its exact disagreement. Naming the cases also means no case
# can join or leave this gate silently: adding one is a reviewer deciding what its expected
# outcome is, and raising the number by the statistics it contributes.
# ONE TEST PER CASE since 2026-12-23. The ten cases used to run in one `netlab-validate run`
# process, one after another, so ctest could not spread them over cores: under `ctest -j 6` this
# single test was the last to finish in every full run (2013-3959 s that week). Each case is now its
# own test, named `netlab_validate_suite_<case>` so that `-E "collisions|validate_suite"` still
# excludes all of them, and each passes its own count to --require-pass. `run` demands AT LEAST
# that many passes, and test_cases.cpp pins each case's number of statistics to the same figure
# against the case documents ("each case compares the number of statistics the documents say it
# does"), so together each test demands that every statistic of its case passes. That is a stronger
# gate than the total it replaces: a statistic moved from one case to another used to leave 141
# where it was, and now fails the case it left. The counts still sum to 141; configure stops if
# they do not, and test_cases.cpp asserts the same sum. Each case keeps
# its own work directory and report (`validation-report-<case>.json`, read by
# sim/tools/opnet/validation_moves.py, which accepts the directory). What is run, with which seeds,
# partitions and threads, is unchanged: the same command, once per case.
#
# Of the 141, rip-convergence contributes 72 - the first case compared against the reference
# simulator through two channels (probes and the OT routing-table report), and 60 of its 72 are
# metrics in a forwarding table, read at three instants: converged, mid-break with the poisoned
# routes still held, and final.
set(NETLAB_VALIDATE_SUITE_CASES
    ptp-link-throughput-delay 9
    mm1-queue 6
    aloha-bus-collisions 12
    eth-coax-bus-csmacd 4
    eth-switched-lan 6
    ip-forward-chain 7
    tcp-transfer 8
    udp-app-throughput 9
    rip-convergence 72
    ospf-convergence 8)
set(NETLAB_VALIDATE_SUITE_TESTS)
set(_netlab_suite_total 0)
list(LENGTH NETLAB_VALIDATE_SUITE_CASES _netlab_suite_len)
math(EXPR _netlab_suite_last "${_netlab_suite_len} - 1")
foreach(_i RANGE 0 ${_netlab_suite_last} 2)
  math(EXPR _j "${_i} + 1")
  list(GET NETLAB_VALIDATE_SUITE_CASES ${_i} _case)
  list(GET NETLAB_VALIDATE_SUITE_CASES ${_j} _count)
  math(EXPR _netlab_suite_total "${_netlab_suite_total} + ${_count}")
  add_test(NAME netlab_validate_suite_${_case}
    COMMAND netlab-validate run ${_case}
            --reference-root "${NETLAB_VALIDATE_REFERENCE_DIR}"
            --work-dir "${CMAKE_CURRENT_BINARY_DIR}/suite-work/${_case}"
            --json "${CMAKE_CURRENT_BINARY_DIR}/validation-report-${_case}.json"
            --ci "${CMAKE_CURRENT_BINARY_DIR}/validation-report-${_case}.ci"
            --require-pass ${_count})
  list(APPEND NETLAB_VALIDATE_SUITE_TESTS netlab_validate_suite_${_case})
endforeach()
if(NOT _netlab_suite_total EQUAL 141)
  message(FATAL_ERROR "validate suite: the per-case counts sum to ${_netlab_suite_total}, not 141")
endif()

# `eth-coax-collisions` has its own gate, and it is still not a gate on success. The loaded coaxial
# case compares ten numbers against twenty runs of the reference simulator. Until 2026-12-10 four
# passed, one was inconclusive and five failed, because our stations collided 6.5 times less often
# than the reference's at the same offered load; that disagreement was the finding, it was
# independently audited (section 10 of sim/validation/cases/eth-coax-collisions.md), and it was
# then traced to a rule our deference process got wrong and FIXED in the ethernet module against
# IEEE 802.3 clause 4.2.3.2.1 rather than against the numbers below (issue E-V6 in
# sim/docs/ethernet.md). Six of the ten now pass and four are inconclusive: no comparison fails,
# and the four that remain are differences the case cannot resolve either way at twenty seeds -
# the two collision counts (-2.1 % and -1.9 %, both inside their bands), the loaded attempts per
# frame (-1.0 %) and the loaded frame delay (-10.3 %, the one real residual). They are written up
# in section 11 of the case notes as a narrowed open item.
#
# So this test does not demand success; it demands THAT EXACT OUTCOME, through the report's own
# summary line, which is byte-stable for a given result. Any movement - a fix that makes the four
# inconclusives pass, a regression that breaks one of the six passes, a band quietly widened -
# changes that line and fails the test, which is exactly what a gate on a known difference has to
# do. The case stays OUT of the suite gate above while any of its comparisons is unresolved: `run`
# exits 2 on an inconclusive verdict, so it could not join that gate even if someone wanted it to.
# The expected line is updated by hand, with the case notes, by whoever changes the behaviour.
#
# PASS_REGULAR_EXPRESSION is what makes the exit status (1, because comparisons failed) irrelevant
# here: ctest judges the output instead.
add_test(NAME netlab_validate_case_eth_coax_collisions
  COMMAND netlab-validate run eth-coax-collisions
          --reference-root "${NETLAB_VALIDATE_REFERENCE_DIR}"
          --work-dir "${CMAKE_CURRENT_BINARY_DIR}/collisions-work"
          --json "${CMAKE_CURRENT_BINARY_DIR}/collisions-report.json")
set_tests_properties(netlab_validate_case_eth_coax_collisions PROPERTIES
  # Moved from "6 pass, 0 fail, 4 inconclusive" on 2026-12-17 with the seven-state deference
  # model: two light-point lines slipped from pass to inconclusive INSIDE their bands, which
  # section 13 of sim/validation/cases/eth-coax-collisions.md measures and explains.
  PASS_REGULAR_EXPRESSION "summary: 4 pass, 0 fail, 6 inconclusive, 0 without reference, 0 error"
  # Raised from 2400 s to 7200 s on 2026-12-11, for two reasons that compound.
  # First the E-V6 fix made this case INTRINSICALLY more expensive: our stations now collide at
  # the reference's rate, and every collision adds a jam, a backoff and a retransmission to
  # simulate. Second, ctest does not run this test alone - under `-j4` it starts beside the suite
  # and shares the machine with whatever else is running. MEASURED the same day, 20 seeds x 30 s,
  # on a machine carrying six other agents (load average 16 to 50), this test run through ctest:
  #
  #   GCC 15 + ASan/UBSan    2364 s        Clang 21 + ASan/UBSan    1706 s
  #
  # and 3200 s for one standalone run at the top of that load range, against the 768 s this case
  # measured ALONE before the fix. It timed out at 2400 s under both compilers on the day of the
  # fix. 7200 s is about 3x the measured loaded figure; if it is ever raised again, measure it
  # rather than doubling it.
  TIMEOUT 7200
  # A long gate: `ctest -L long` selects it with the ten suite cases and wlan-pcf-vs-dcf, to be run
  # from a Release tree (CLAUDE.md, Building; sim/docs/validation.md, section 7.3).
  LABELS long)

# `dist-outcome-visualizer` has a gate of its own, and its expected line holds one INCONCLUSIVE:
# the reference's own example scenario, run on our side by the reference's own dist_source.pr.c,
# compared with twenty runs of the reference simulator (captured 2026-12-24). Seven of its eight
# numbers agree. The eighth is the mean of `gamma (1, 1)`: the reference's sampler has a finite
# support and a mean 1.5 % below the distribution's, ours has neither, and the 2 % band declared
# before the capture cannot call a 1.58 % difference either way at twenty seeds. That is finding
# N10 of sim/docs/reference-findings.md, open.
#
# Until 2026-12-31 this test demanded exactly "7 pass, 1 inconclusive". That was one draw's
# verdict. MEASURED 2026-12-31, GCC 15.2 Release, the case's twenty seeds under 16 re-draws of
# every stream (the name key with a salt, sim/docs/rng.md): our mean of `gamma (1, 1)` is 0.91
# to 1.93 % above the reference's, 1.49 % on average, in 16 of 16; the 2 % band called it
# INCONCLUSIVE in 8 and a pass in 8, and nothing else in the case moved its verdict. The test
# now demands what holds in all 16: no fail, no error, and at most that one inconclusive. A
# change to our gamma sampler that closes N10 leaves it green; one that moves the mean out of
# the band fails it.
#
# MEASURED 2026-12-24, GCC 15.2 Debug with ASan and UBSan, `netlab-validate run
# dist-outcome-visualizer` alone: 13.0 s wall, 12.5 s of user CPU, twenty runs of 220 000 draws.
add_test(NAME netlab_validate_case_dist_outcome_visualizer
  COMMAND netlab-validate run dist-outcome-visualizer
          --reference-root "${NETLAB_VALIDATE_REFERENCE_DIR}"
          --work-dir "${CMAKE_CURRENT_BINARY_DIR}/dist-outcome-work"
          --json "${CMAKE_CURRENT_BINARY_DIR}/dist-outcome-report.json")
set_tests_properties(netlab_validate_case_dist_outcome_visualizer PROPERTIES
  PASS_REGULAR_EXPRESSION "summary: (8 pass, 0 fail, 0|7 pass, 0 fail, 1) inconclusive, 0 without reference, 0 error"
  TIMEOUT 600)

# `wlan-dcf-two-station` has a gate of its own, made for the same reason: its expected line held
# FAILURES at the capture. It is the first comparison of the wireless module against runs of the
# reference simulator's own WLAN models (captured 2026-12-23), and since the fixes of 2026-12-24
# all 29 of its numbers agree; whether it now joins the suite's gate is left to the merge. Section 5 of sim/validation/cases/wlan-dcf-two-station.md lists the seven
# lines that did not at the capture and the findings behind them, all closed:
#
# (W47, which made `b` Control Traffic Sent (packets/sec) and Data Traffic Rcvd (bits/sec)
# inconclusive, was closed on sim/wlan-dcf-fixes: 22 pass, 5 fail, 2 inconclusive became 24, 5, 0.
# W40, which failed `a` Backoff Slots (slots) count per second, was closed next: 25, 4, 0.
# W41 and W42, which failed `a` Data Traffic Sent (bits/sec), `b` Control Traffic Sent (bits/sec)
# and `a` Control Traffic Rcvd (bits/sec), were closed together: 28, 1, 0. W43, `a` AP
# Connectivity, last: 29, 0, 0.)
#
# So this test demands THAT EXACT OUTCOME: a regression in any of the 29 fails it.
#
# MEASURED 2026-12-23, GCC 15.2 Debug with ASan and UBSan, `netlab-validate run
# wlan-dcf-two-station` alone with its work directory in memory: 198.68 s wall, 192.42 s of user
# CPU, 770 352 kB peak resident, at a load average of 43 falling to 38. Twenty runs of 100 s and
# about 250 000 events each. The budget is nine times that.
add_test(NAME netlab_validate_case_wlan_dcf_two_station
  COMMAND netlab-validate run wlan-dcf-two-station
          --reference-root "${NETLAB_VALIDATE_REFERENCE_DIR}"
          --work-dir "${CMAKE_CURRENT_BINARY_DIR}/wlan-dcf-work"
          --json "${CMAKE_CURRENT_BINARY_DIR}/wlan-dcf-report.json")
set_tests_properties(netlab_validate_case_wlan_dcf_two_station PROPERTIES
  PASS_REGULAR_EXPRESSION "summary: 29 pass, 0 fail, 0 inconclusive, 0 without reference, 0 error"
  TIMEOUT 1800)

# `wlan-dcf-two-station-refmac`: the same scenario and the same capture, with the reference's OWN
# wlan_dispatch, wlan_mac and wlan_mac_interface (sim/modules/refport) in place of the wireless
# module's MAC, over this product's radio medium. All 29 agree, the seven the line above fails
# among them: those seven are therefore the wireless module's MAC (W40-W43, W47), and nothing of
# the kernel's or the medium's. Two differences of ours had to be answered first, each a finding:
# the reference's MAC sends its ACK at 1 Mbit/s and says so only in the frame, which the kernel's
# txdel does not read (K113; the reference's wlan_txdel and wlan_ber stages are installed), and
# this product names a statistic's dimension by its index, not its annotation (K114). It needs
# the reference's order of one instant, which is the kernel's since finding K72 closed.
#
# MEASURED 2026-12-24, GCC 15.2 Debug with ASan and UBSan, `netlab-validate run
# wlan-dcf-two-station-refmac` alone under the environment switch for the reference's order that
# existed until finding K72 closed (NETLAB_EVENT_ORDER=lineage), three runs in a row at
# adf99bab (after K115): 299.56, 322.07 and 368.76 s wall, 853 376 to 857 580 kB peak resident,
# 1-minute load averages of 14 to 26 from other work while they ran (the first measurement, at
# 9cb17b23 before K115, was 389.90 s and 872 568 kB at a load of 27). Twenty runs of 100 s; the
# one counted (seed 1415) was 259 789 events at 9cb17b23, not counted again after K115, which
# takes the rising-edge interrupts off the transmitter wire. The budget is nearly ten times the slowest run.
add_test(NAME netlab_validate_case_wlan_dcf_two_station_refmac
  COMMAND netlab-validate run wlan-dcf-two-station-refmac
          --reference-root "${NETLAB_VALIDATE_REFERENCE_DIR}"
          --work-dir "${CMAKE_CURRENT_BINARY_DIR}/wlan-dcf-refmac-work"
          --json "${CMAKE_CURRENT_BINARY_DIR}/wlan-dcf-refmac-report.json")
set_tests_properties(netlab_validate_case_wlan_dcf_two_station_refmac PROPERTIES
  PASS_REGULAR_EXPRESSION "summary: 29 pass, 0 fail, 0 inconclusive, 0 without reference, 0 error"
  TIMEOUT 3600)

# `wlan-pcf-vs-dcf`: the reference's own PCF_vs_DCF, nine wlan_station_adv with the reference's MAC,
# against twenty runs of the reference captured 2026-12-24 (sim/validation/cases/wlan-pcf-vs-dcf.md).
# A LONG GATE, spread over one test per seed and one comparison. One seed is 5.1 million events:
# MEASURED 2026-12-28 at 39710b93, GCC 15.2 Debug with ASan and UBSan, seed 1415 alone
# (netlab_wlan_pcf_tests "[.pcf60]"): 255.6 s of user CPU, 4:17 wall, 1 043 288 kB peak resident.
# Twenty in one process would be 85 minutes on one core; as twenty tests ctest spreads them, and
# each seed's test keeps what it measured (`run-seed`) for the comparison (`run --measured-from`),
# which reads them back exactly and runs nothing. The comparison requires every seed's test through
# the fixture, so asking ctest for it alone runs the twenty first.
#
# Named `netlab_validate_suite_long_*` so that the quick-run exclusion `-E "collisions|validate_suite"`
# leaves the whole gate out without anyone's command changing, and labelled `long`. It is run
# before merging anything that touches a module or a reference file (CLAUDE.md, Building), from a
# Release tree like the other long gates: until 2026-12-30 this said it ran "the same ASan binary as
# every other test", and it may still - but the Release build was measured that day to give
# byte-identical reports for every validate case and gate, and netlab_validate_build_agreement
# (below) keeps that true (sim/docs/validation.md, section 7.3).
set(NETLAB_WLAN_PCF_SEEDS 1415 9265 3589 7932 3846 2643 3832 7950 2884 1971
                          6939 9375 1058 2097 4944 5923 781 6406 2862 899)
foreach(_seed ${NETLAB_WLAN_PCF_SEEDS})
  add_test(NAME netlab_validate_suite_long_wlan_pcf_vs_dcf_seed_${_seed}
    COMMAND netlab-validate run-seed wlan-pcf-vs-dcf --seed ${_seed}
            --work-dir "${CMAKE_CURRENT_BINARY_DIR}/wlan-pcf-work")
  set_tests_properties(netlab_validate_suite_long_wlan_pcf_vs_dcf_seed_${_seed} PROPERTIES
    LABELS long FIXTURES_SETUP wlan_pcf_seeds TIMEOUT 2400)
endforeach()
add_test(NAME netlab_validate_suite_long_wlan_pcf_vs_dcf
  COMMAND netlab-validate run wlan-pcf-vs-dcf
          --reference-root "${NETLAB_VALIDATE_REFERENCE_DIR}"
          --measured-from "${CMAKE_CURRENT_BINARY_DIR}/wlan-pcf-work"
          --json "${CMAKE_CURRENT_BINARY_DIR}/wlan-pcf-report.json")
# What the comparison must read: no fail, no error, and AT MOST TWO of the 21 inconclusive. That is
# the measured spread of this case at twenty seeds, not one draw's count (2026-12-31, GCC 15.2
# Release, sim/validation/cases/wlan-pcf-vs-dcf.md section 6): the twenty seeds were run under 33
# different assignments of random streams to modules -- 17 of the object-id stream key main had
# until that day (cae27278, unsalted and 16 salts) and 16 of the name key (962e0e2b, unsalted and
# 15 salts). Every one of the 33 read 0 fail and 0 error; 27 read 21 pass, 4 read 20 and 2 read 19
# (old key: 13 / 2 / 2, name key: 14 / 2 / 0). The eight inconclusives were all media access
# delays: PCF_wkstn 6 four times, PCF_wkstn 2 twice, PCF_wkstn 8 and DCF_wkstn 3 once each. The
# "21 pass" this line required until then was the unsalted object-id draw. A fail, an error or a
# third inconclusive is outside everything measured and fails the gate.
set_tests_properties(netlab_validate_suite_long_wlan_pcf_vs_dcf PROPERTIES
  LABELS long FIXTURES_REQUIRED wlan_pcf_seeds
  PASS_REGULAR_EXPRESSION "summary: (21 pass, 0 fail, 0|20 pass, 0 fail, 1|19 pass, 0 fail, 2) inconclusive, 0 without reference, 0 error"
  TIMEOUT 300)

# `atm-uni-svc-call`: one ATM switched virtual circuit through one switch, the reference's own ATM
# process models (sim/modules/refport) in the library's atm_uni_src_adv, atm4_crossconn_adv and
# atm_uni_dest_adv. The reference was captured 2026-12-25 (opnet.ref; section 4 of
# sim/validation/cases/atm-uni-svc-call.md), and all 16 numbers pass against it once finding K124
# made a cell 424 bits; eight also have closed forms. This test demands exactly that line, and
# tests/test_case_atm_svc_call.cpp pins what each number is on our side.
#
# MEASURED 2026-12-24, GCC 15.2 Debug with ASan and UBSan, `netlab-validate run atm-uni-svc-call`
# alone: 23.8 s wall, 18.7 s user, four runs of 10 s and 52 905 events each. Again 2026-12-25 with
# finding K124 in and the capture to compare against: 27.9 s wall, 14.5 s user on a machine at load
# 34, the same 52 905 events. The budget is over twenty times either.
add_test(NAME netlab_validate_case_atm_uni_svc_call
  COMMAND netlab-validate run atm-uni-svc-call
          --reference-root "${NETLAB_VALIDATE_REFERENCE_DIR}"
          --work-dir "${CMAKE_CURRENT_BINARY_DIR}/atm-call-work"
          --json "${CMAKE_CURRENT_BINARY_DIR}/atm-call-report.json")
set_tests_properties(netlab_validate_case_atm_uni_svc_call PROPERTIES
  PASS_REGULAR_EXPRESSION "summary: 16 pass, 0 fail, 0 inconclusive, 0 without reference, 0 error"
  TIMEOUT 600)

# `atm-cbr-ubr-priority`: a CBR and a UBR call into one ATM switch port, the same reference models
# as atm-uni-svc-call (sim/validation/cases/atm-cbr-ubr-priority.md). Declared 2026-12-25 before any
# capture, captured the same day (opnet.ref; section 4 of the case document): all 22 numbers pass
# against it, eight also against their closed forms (analytic.ref). This test demands exactly that
# line, and tests/test_case_atm_cbr_ubr.cpp pins what each number is on our side.
#
# MEASURED 2026-12-25, GCC 15.2 Debug with ASan and UBSan, `netlab-validate run atm-cbr-ubr-priority`
# alone: 90.3 s wall, 85.4 s user at load 28, four runs of 1.005 s and 279 282 events each. The
# budget is twenty times that.
add_test(NAME netlab_validate_case_atm_cbr_ubr_priority
  COMMAND netlab-validate run atm-cbr-ubr-priority
          --reference-root "${NETLAB_VALIDATE_REFERENCE_DIR}"
          --work-dir "${CMAKE_CURRENT_BINARY_DIR}/atm-cbr-work"
          --json "${CMAKE_CURRENT_BINARY_DIR}/atm-cbr-report.json")
set_tests_properties(netlab_validate_case_atm_cbr_ubr_priority PROPERTIES
  PASS_REGULAR_EXPRESSION "summary: 22 pass, 0 fail, 0 inconclusive, 0 without reference, 0 error"
  TIMEOUT 1800)

# The three `stb-*` cases: the reference's own `STB/initial`, `new_root` and `new_port_path_cost`, a
# ring of four switches and two hubs whose spanning tree is moved by a bridge priority and then by
# a port cost (sim/validation/cases/stb-root-and-path-cost.md). Declared 2026-12-25 before the
# capture, twenty seeds, bands by the declared rule from both sides' spread. The tree, the hubs,
# the ten stations and the delay pass in all three; the switches' frame rates on the carrying side
# sit 2 to 3 % under the reference's and six of them are INCONCLUSIVE inside their band, which is
# open finding W50.
#
# Until 2026-12-31 each test demanded exactly its line: 17 pass and 4 inconclusive, 19 and 2, 21
# and 0. Those were one draw's verdicts. MEASURED 2026-12-31, GCC 15.2 Release, each case's twenty
# seeds under 16 re-draws of every stream (the name key with a salt, sim/docs/rng.md), no fail
# and no error in any of the 48 runs:
#   stb-initial             14 read 21 pass, 1 read 19 with 2 inconclusive, 1 read 14 with 7
#   stb-new-root            15 read 21 pass, 1 read 19 with 2
#   stb-new-port-path-cost  14 read 21 pass, 1 read 19 with 2, 1 read 17 with 4
# The inconclusives are the switches' frame rates of W50 (and once the bit rate of one hub),
# which sit under the reference's in 16 of 16 re-draws and inside or outside the equivalence
# band by the draw. Each test now demands no fail, no error, and no more inconclusives than the
# most measured for it: 7, 2 and 4. The old object-id key's draw (4, 2, 0) is inside that.
# stb-initial's 7 is ONE re-draw's tail: its 16 counts are 14 times 0, once 2 and once 7 (the same
# re-draw gives stb-new-port-path-cost its 4 and stb-new-root its 2). The cap is as wide as that
# one run, not as the typical one.
#
# MEASURED 2026-12-30, GCC 15.2 Debug with ASan and UBSan, `netlab-validate run <case>` one after
# the other with other agents on the machine: 109 s, 146 s and 85 s wall, twenty runs of 120 s
# each. The budget is over ten times the longest.
add_test(NAME netlab_validate_case_stb_initial
  COMMAND netlab-validate run stb-initial
          --reference-root "${NETLAB_VALIDATE_REFERENCE_DIR}"
          --work-dir "${CMAKE_CURRENT_BINARY_DIR}/stb-initial-work"
          --json "${CMAKE_CURRENT_BINARY_DIR}/stb-initial-report.json")
set_tests_properties(netlab_validate_case_stb_initial PROPERTIES
  PASS_REGULAR_EXPRESSION "summary: (21 pass, 0 fail, 0|20 pass, 0 fail, 1|19 pass, 0 fail, 2|18 pass, 0 fail, 3|17 pass, 0 fail, 4|16 pass, 0 fail, 5|15 pass, 0 fail, 6|14 pass, 0 fail, 7) inconclusive, 0 without reference, 0 error"
  TIMEOUT 1800)
add_test(NAME netlab_validate_case_stb_new_root
  COMMAND netlab-validate run stb-new-root
          --reference-root "${NETLAB_VALIDATE_REFERENCE_DIR}"
          --work-dir "${CMAKE_CURRENT_BINARY_DIR}/stb-new-root-work"
          --json "${CMAKE_CURRENT_BINARY_DIR}/stb-new-root-report.json")
set_tests_properties(netlab_validate_case_stb_new_root PROPERTIES
  PASS_REGULAR_EXPRESSION "summary: (21 pass, 0 fail, 0|20 pass, 0 fail, 1|19 pass, 0 fail, 2) inconclusive, 0 without reference, 0 error"
  TIMEOUT 1800)
add_test(NAME netlab_validate_case_stb_new_port_path_cost
  COMMAND netlab-validate run stb-new-port-path-cost
          --reference-root "${NETLAB_VALIDATE_REFERENCE_DIR}"
          --work-dir "${CMAKE_CURRENT_BINARY_DIR}/stb-new-port-path-cost-work"
          --json "${CMAKE_CURRENT_BINARY_DIR}/stb-new-port-path-cost-report.json")
set_tests_properties(netlab_validate_case_stb_new_port_path_cost PROPERTIES
  PASS_REGULAR_EXPRESSION "summary: (21 pass, 0 fail, 0|20 pass, 0 fail, 1|19 pass, 0 fail, 2|18 pass, 0 fail, 3|17 pass, 0 fail, 4) inconclusive, 0 without reference, 0 error"
  TIMEOUT 1800)

# rpg-self-similar-vs-exponential: the reference's own RPG_Traf_Gen/self_similar_vs_exponential,
# two stations with the reference's Raw Packet Generator (self-similar, Hurst 0.8) and two with an
# exponential source, across one switch and two hubs, on the device library's node models
# (sim/validation/cases/rpg-self-similar-vs-exponential.md). Eighty seeds of 100 s a side, the
# first twenty declared 2026-12-25 and sixty more 2027-01-01, each before its capture; bands by
# the declared rule from both sides' spread.
#
# What the comparison must read: no fail, no error, and AT MOST FOUR of the 17 inconclusive.
# MEASURED 2027-01-01 at c6bdc53f, GCC 15.2 Release: the eighty declared seeds read 17 pass; three
# further draws of our side, eighty seeds each (pi blocks 81-160, 161-240, 241-320), read 13 pass
# with 4 inconclusive, 17 pass, and 16 pass with 1 inconclusive, every inconclusive a delay or
# the queue of the self-similar pair (self_similar_1's RPG.Delay, queue size and queuing delay,
# self_similar_2's RPG.Delay). The four is that observed maximum over four draws and not a rule
# declared before the capture. A fail, an error or a fifth inconclusive is outside everything
# measured and fails the gate. The line matched carries the count and not the names: an
# inconclusive statistic of the exponential pair would pass here and is a change to be read.
#
# A LONG gate, label `long`, and named so that `-E "collisions|validate_suite"` leaves it out. Run
# it from a Release tree with the other long gates (`ninja netlab-gates && ctest -L long`):
# MEASURED there, `netlab-validate run` alone in an nl-heavy slot, 206 s (70d91427), 733 s
# (c6bdc53f) and 1324 s (a5367182), by the machine's load, for the eighty runs. A Debug build with ASan and UBSan took
# 3299 s for twenty runs (63822c86), so eighty there are hours, which is what the timeout allows
# a Release run many times over and a Debug run not at all. It is required before merging
# anything that touches ethernet, refport's rpg_* models or the device library's Ethernet documents.
add_test(NAME netlab_validate_suite_long_rpg_self_similar_vs_exponential
  COMMAND netlab-validate run rpg-self-similar-vs-exponential
          --reference-root "${NETLAB_VALIDATE_REFERENCE_DIR}"
          --work-dir "${CMAKE_CURRENT_BINARY_DIR}/rpg-self-similar-work"
          --json "${CMAKE_CURRENT_BINARY_DIR}/rpg-self-similar-report.json")
set_tests_properties(netlab_validate_suite_long_rpg_self_similar_vs_exponential PROPERTIES
  PASS_REGULAR_EXPRESSION "summary: (17 pass, 0 fail, 0|16 pass, 0 fail, 1|15 pass, 0 fail, 2|14 pass, 0 fail, 3|13 pass, 0 fail, 4) inconclusive, 0 without reference, 0 error"
  LABELS long TIMEOUT 7200)

# The server is shared by many agents, so the wall-clock budget is generous - but the figure has to
# be the measured one, because the next person adding a case needs to know how much of it is left.
# MEASURED 2026-12-10 after the ten cases were integrated, GCC 15 + ASan/UBSan, each run alone:
#
#   netlab_validate_suite, the ten agreeing cases over their full seed lists   572 s
#   netlab_validate_case_eth_coax_collisions, 20 seeds x 30 s of contention    768 s
#
# and MEASURED 2026-12-10 when aloha-bus-collisions grew from 2 statistics to 12: that case alone,
# 24 seeds x 45 s over three buses of 120 transmit-only stations each, is 148 s with other agents
# on the machine and 193 s re-measured the same day with a dozen of them building and running
# validation at once - it was 2 statistics on one bus before. 407092 events per run of it, which
# is where the time goes.
#
# RE-MEASURED 2026-12-11, and the budget had to go up, because the figures above were all taken
# with the test run ALONE and ctest does not run them alone. Under `ctest -j4` these two tests
# start together and then share the machine with whatever the other agents are doing - about 30
# concurrent `netlab-validate` processes while this was measured:
#
#                                             alone (GCC)   concurrent under ctest -j4
#   netlab_validate_suite                        1219 s        1925 s Clang / 1526 s GCC
#   netlab_validate_case_eth_coax_collisions     1256 s        2276 s Clang / 1709 s GCC
#
# The Clang pair passed - 2276 s is 95 % of a 2400 s budget - while on the same tree under GCC
# both were first KILLED at 2400 s, then both passed when re-run one at a time, and then both
# passed concurrently again at 1526/1709 s once the budget was 5400 s. That spread, 1526 s to over
# 2400 s for the same test on the same tree, IS the measurement: it is set by what the other
# agents happen to be doing, and a contention case is exactly the test whose runtime moves most
# with the load. So the old claim here, "about 4x of headroom ... and about 3x", was wrong:
# measured concurrently the worst case left 1.05x. The budget is now 5400 s, which is 2.4x that
# worst case and about 4.3x a quiet-machine run. Nothing about either test's assertions changed -
# this is the wall-clock allowance only, and the pass criteria are untouched.
#
# The earlier comment here recorded 469 s for a suite of five cases, of which
# `netlab-validate run eth-switched-lan` alone was 185 s - which is the rate to estimate a new
# ten-seed, 100 s case by. The comment that one replaced said "about 90 s", which was ~5x wrong
# even before any of these cases existed.
#
# RE-MEASURED ONCE MORE 2026-12-11 with the E-V6 fix in and six other agents on the machine: the
# suite took 2285 s under GCC and 1674 s under Clang on the worst run, and 1456 s under GCC later
# the same night as the load fell - 2.5x to 4x the 572 s it once measured alone. The 5400 s here
# still covers that, and nothing in the Ethernet fix makes the SUITE slower; if it starts timing
# out, that is the shared machine and not a regression. The collisions gate above is the one the
# fix made intrinsically more expensive, and it has its own figure.
# RE-MEASURED 2026-12-12 after N-V2 raised the gate to 141, with three other agents running the
# suite at the same time: 731 s under GCC + ASan/UBSan through ctest. The two statistics the gate
# gained are two reductions of a series the case already recorded, so they cost no simulation at
# all; the spread between 572 s, 731 s and 2285 s is this machine's load and nothing else.
# The 5400 s budget below was set for all ten cases in one process; it is kept per case, which is
# generous for every case but measured, after the split, in sim/docs/validation.md.
set_tests_properties(${NETLAB_VALIDATE_SUITE_TESTS} PROPERTIES TIMEOUT 5400 LABELS long)

# A runner may publish a DERIVED value that its case deliberately does not compare -
# rip-convergence publishes the install time of the poisoned snapshot, which is the evidence for
# issue R-V2 in sim/docs/rip.md. For six weeks the case's own comment said that value could be
# read with `run-stats` and no CLI path printed it: cmd_run_stats walked the results directory,
# where a derived value by definition is not. This test is that claim, as a test.
add_test(NAME netlab_validate_run_stats_derived
  COMMAND netlab-validate run-stats rip-convergence --seed 1415
          --work-dir "${CMAKE_CURRENT_BINARY_DIR}/run-stats-work")
set_tests_properties(netlab_validate_run_stats_derived PROPERTIES
  # One line of the output, so no newline has to be matched: the key, its value and the marker
  # that says the case does not compare it all sit on the same line.
  PASS_REGULAR_EXPRESSION "RIP convergence time \\(poisoned\\).*not compared by this case"
  TIMEOUT 300)

# Debug and Release agree, kept true cheaply (added 2026-12-30). The long gates above run from a
# Release tree on the condition, measured that day over every validate case and gate, that a
# Release build and the Debug ASan/UBSan build write byte-identical reports (sim/docs/validation.md,
# section 7.3). This test runs one seed of each case named by a file in sim/validation/build-agreement/
# and compares every compared statistic at 17 digits, byte for byte, against that file. It is in the
# ordinary Debug run (the quick-run exclusion leaves it in) and, through its label, in the Release
# gate run `ctest -L "long|agreement"`, so a change that makes the two builds disagree fails in one
# of them whichever build the files were taken from. A change that moves these numbers on purpose
# re-takes the files with the script's --update.
add_test(NAME netlab_validate_build_agreement
  COMMAND ${CMAKE_COMMAND} -E env python3 -I
          ${CMAKE_CURRENT_SOURCE_DIR}/../../tools/audit/build_agreement.py
          --validate $<TARGET_FILE:netlab-validate>
          --golden ${CMAKE_CURRENT_SOURCE_DIR}/../../validation/build-agreement
          --work ${CMAKE_CURRENT_BINARY_DIR}/build-agreement-work)
set_tests_properties(netlab_validate_build_agreement PROPERTIES LABELS agreement TIMEOUT 600)
