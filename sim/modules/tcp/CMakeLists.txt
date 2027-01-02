# netlab_tcp: OPNET-style TCP as process models (tcp_manager_v3 / tcp_conn_v3).
add_library(netlab_tcp
  src/params.cpp
  src/formats.cpp
  src/api.cpp
  src/manager.cpp
  src/conn.cpp
  src/cc.cpp
  src/cc_cubic.cpp
  src/cc_prr.cpp
  src/cc_dctcp.cpp
  src/cc_rate.cpp
  src/cc_bbr.cpp
  src/tcp.cpp)
target_include_directories(netlab_tcp PUBLIC include)
target_link_libraries(netlab_tcp PUBLIC
  netlab_core netlab_kernel netlab_packet netlab_netaddr netlab_process netlab_results netlab_warnings)

add_executable(netlab_tcp_tests
  tests/test_helpers.cpp
  tests/test_params.cpp
  tests/test_segments.cpp
  tests/test_handshake.cpp
  tests/test_rtt.cpp
  tests/test_cc.cpp
  tests/test_cc_lifecycle.cpp
  tests/test_sack.cpp
  tests/test_throughput.cpp
  tests/test_stats.cpp
  tests/test_determinism.cpp
  tests/test_regress.cpp
  tests/test_cc_neutrality.cpp
  tests/dumbbell.cpp
  tests/test_cubic.cpp
  tests/test_prr.cpp
  tests/test_dctcp.cpp
  tests/test_cc_oracle.cpp
  tests/test_rate.cpp
  tests/test_bbr.cpp
  tests/test_bbr_oracle.cpp
  tests/test_dctcp_oracle.cpp)
target_include_directories(netlab_tcp_tests PRIVATE tests)
target_link_libraries(netlab_tcp_tests PRIVATE netlab_tcp netlab_testing Catch2::Catch2WithMain)
target_compile_definitions(netlab_tcp_tests PRIVATE
  NETLAB_TCP_REFERENCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../../validation/reference")
add_test(NAME netlab_tcp_tests COMMAND netlab_tcp_tests)
# The congestion-control oracle comparison and determinism runs (hidden from the default run).
add_test(NAME netlab_tcp_cc_oracle COMMAND netlab_tcp_tests "[oracle]")
# The DCTCP determinism matrix, 1/2/4 partitions x 1/2/4/8 threads (tests/test_dctcp_oracle.cpp).
# Label `extended`: under ASan it took 290 s of netlab_tcp_cc_oracle, the smoke case that replaces it
# 41 s (MEASURED 2027-01-02, GCC 15.2 Debug, one process, load 10-62), so it runs in the Release leg, `ctest -L "long|agreement|extended"` in a tree of `netlab-gates`;
# netlab_tcp_cc_oracle keeps a two-run smoke case of it.
add_test(NAME netlab_tcp_dctcp_determinism_extended COMMAND netlab_tcp_tests "[.dctcp-determinism-full]")
set_tests_properties(netlab_tcp_dctcp_determinism_extended PROPERTIES LABELS extended TIMEOUT 3600)

# The fairness of two BBR flows over eight seeds and six starts, 48 runs of 60 s
# (tests/test_bbr_oracle.cpp). A LONG GATE: 57 s optimised (measured 2026-12-31, GCC 15.2 Release)
# and not measured under ASan, where a build is about thirty times slower, so it is not part of
# netlab_tcp_cc_oracle, which keeps one seed of it. Run from a Release tree with the other long gates: build the target `netlab-gates`
# (sim/CMakeLists.txt), then `ctest -L "long|agreement"`.
add_test(NAME netlab_tcp_bbr_fairness_sweep COMMAND netlab_tcp_tests "[bbr-fairness-sweep]")
set_tests_properties(netlab_tcp_bbr_fairness_sweep PROPERTIES LABELS long TIMEOUT 7200)
