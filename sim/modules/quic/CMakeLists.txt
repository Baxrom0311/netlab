# netlab_quic: QUIC on picoquic (sim/third_party/picoquic), over the udp module, on the kernel's
# time. See sim/docs/quic.md.
add_library(netlab_quic
  src/cert.cpp
  src/endpoint.cpp
  src/quic.cpp
  src/api.cpp)
target_include_directories(netlab_quic PUBLIC include PRIVATE src)
target_link_libraries(netlab_quic
  PUBLIC netlab_core netlab_kernel netlab_packet netlab_netaddr netlab_process netlab_rng netlab_udp netlab_warnings
  PRIVATE netlab_picoquic)

add_executable(netlab_quic_tests
  tests/harness.cpp
  tests/test_handshake.cpp
  tests/test_determinism.cpp)
target_include_directories(netlab_quic_tests PRIVATE tests src)
target_link_libraries(netlab_quic_tests PRIVATE netlab_quic netlab_picoquic netlab_testing Catch2::Catch2WithMain)
add_test(NAME netlab_quic_tests COMMAND netlab_quic_tests)
