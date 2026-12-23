# netlab_ns3host: ns-3.46 models (sim/third_party/ns3) run by netlab's kernel. See sim/docs/ns3host.md.
add_library(netlab_ns3host src/world.cpp)
target_include_directories(netlab_ns3host PUBLIC include PRIVATE src)
target_link_libraries(netlab_ns3host
  PUBLIC netlab_core netlab_kernel netlab_warnings netlab_ns3 netlab_ns3_shared
  PRIVATE netlab_rng)

add_executable(netlab_ns3host_tests
  tests/test_rng.cpp
  tests/test_seam.cpp
  tests/test_port.cpp
  tests/test_p2p.cpp
  tests/test_wifi.cpp
  tests/test_nr.cpp)
target_include_directories(netlab_ns3host_tests PRIVATE tests tests/scenarios)
target_link_libraries(netlab_ns3host_tests PRIVATE netlab_ns3host netlab_rng Catch2::Catch2WithMain)
add_test(NAME netlab_ns3host_tests COMMAND netlab_ns3host_tests)

# Timing of the gate scenarios, hosted and native in one binary (sim/docs/ns3host.md, "Cost").
add_executable(netlab_ns3host_bench bench/ns3host_bench.cpp)
target_include_directories(netlab_ns3host_bench PRIVATE tests tests/scenarios)
target_link_libraries(netlab_ns3host_bench PRIVATE netlab_ns3host)
