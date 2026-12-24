# netlab_ns3dev: ns-3.46 devices as process models a network document can place (sim/docs/ns3dev.md).
add_library(netlab_ns3dev src/wifi_ax.cpp)
target_include_directories(netlab_ns3dev PUBLIC include PRIVATE src)
target_link_libraries(netlab_ns3dev
  PUBLIC netlab_process netlab_warnings
  PRIVATE netlab_ns3host netlab_packet)

add_executable(netlab_ns3dev_tests tests/test_wifi_ax_doc.cpp)
target_include_directories(netlab_ns3dev_tests PRIVATE src tests)
target_link_libraries(netlab_ns3dev_tests PRIVATE netlab_ns3dev netlab_ns3host netlab_registry netlab_model
  Catch2::Catch2WithMain)
add_test(NAME netlab_ns3dev_tests COMMAND netlab_ns3dev_tests)

# The timings of sim/docs/ns3dev.md, "Cost" (built optimised for the figures).
add_executable(netlab_ns3dev_bench bench/ns3dev_bench.cpp)
target_include_directories(netlab_ns3dev_bench PRIVATE src tests)
target_link_libraries(netlab_ns3dev_bench PRIVATE netlab_ns3dev netlab_ns3host netlab_registry netlab_model)
