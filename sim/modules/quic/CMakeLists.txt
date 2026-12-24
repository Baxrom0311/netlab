# netlab_quic: QUIC on picoquic (sim/third_party/picoquic), over the udp module, on the kernel's
# time. See sim/docs/quic.md.
add_library(netlab_quic
  src/cert.cpp
  src/endpoint.cpp
  src/quic.cpp
  src/api.cpp
  src/tpal_quic.cpp)
target_include_directories(netlab_quic PUBLIC include PRIVATE src)
target_link_libraries(netlab_quic
  PUBLIC netlab_core netlab_kernel netlab_packet netlab_netaddr netlab_process netlab_rng netlab_udp netlab_apps netlab_warnings
  PRIVATE netlab_picoquic)

add_executable(netlab_quic_tests
  tests/harness.cpp
  tests/test_handshake.cpp
  tests/test_determinism.cpp
  tests/test_oracle.cpp
  tests/test_tpal.cpp)
# The apps module's TPAL test application and scenario scaffolding (header-only) drive the
# TPAL transport test.
target_include_directories(netlab_quic_tests PRIVATE tests src ${CMAKE_CURRENT_SOURCE_DIR}/../apps/tests)
target_link_libraries(netlab_quic_tests PRIVATE netlab_quic netlab_picoquic netlab_testing Catch2::Catch2WithMain)
target_compile_definitions(netlab_quic_tests PRIVATE
  NETLAB_QUIC_REFERENCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../../validation/reference")
add_test(NAME netlab_quic_tests COMMAND netlab_quic_tests)
# The comparison with picoquic run natively (sim/validation/reference/quic-dumbbell) and the
# minute-long transfers (hidden from the default run).
add_test(NAME netlab_quic_oracle COMMAND netlab_quic_tests "[oracle]")
