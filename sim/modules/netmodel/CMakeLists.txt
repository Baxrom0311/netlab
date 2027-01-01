# netlab_netmodel: nodes, links, transceivers and the OPNET-style transceiver pipeline.
add_library(netlab_netmodel
  src/geometry.cpp src/ns3_mobility.cpp src/mobility.cpp src/pipeline.cpp src/modulation_reference_tables.cpp src/statistics.cpp src/partition.cpp
  src/network.cpp src/instantiate.cpp src/behaviours.cpp)
target_include_directories(netlab_netmodel PUBLIC include)
target_link_libraries(netlab_netmodel PUBLIC
  netlab_core netlab_kernel netlab_packet netlab_rng netlab_results netlab_model netlab_warnings)

add_executable(netlab_netmodel_tests
  tests/test_helpers.cpp
  tests/test_pipeline.cpp
  tests/test_partition.cpp
  tests/test_ptp.cpp
  tests/test_bus.cpp
  tests/test_radio.cpp
  tests/test_determinism.cpp
  tests/test_stream_keys.cpp
  tests/test_progress.cpp
  tests/test_instantiate.cpp
  tests/test_statistics.cpp
  tests/test_series_bounds.cpp
  tests/test_mobility_ns3.cpp
  tests/test_mobility.cpp
  tests/test_modulation_reference.cpp)
target_include_directories(netlab_netmodel_tests PRIVATE tests)
# The ns-3.46 oracle numbers the mobility "[oracle]" case compares against (sim/docs/netmodel.md),
# the reference kernel's own modulation-table lookups (sim/docs/netmodel.md section 1.4), and the
# processing gain and BER its radio pipeline wrote (section 1.5, finding W29).
target_compile_definitions(netlab_netmodel_tests PRIVATE
  NETLAB_NETMODEL_NS3_MOBILITY_ORACLE="${CMAKE_CURRENT_SOURCE_DIR}/../../validation/reference/netmodel-mobility/ns3.ref"
  NETLAB_NETMODEL_OPNET_MODULATION_REF="${CMAKE_CURRENT_SOURCE_DIR}/../../validation/reference/netmodel-modulation/opnet.ref"
  NETLAB_NETMODEL_OPNET_PROC_GAIN_REF="${CMAKE_CURRENT_SOURCE_DIR}/../../validation/reference/netmodel-processing-gain/opnet.ref")
target_link_libraries(netlab_netmodel_tests PRIVATE netlab_netmodel Catch2::Catch2WithMain)
add_test(NAME netlab_netmodel_tests COMMAND netlab_netmodel_tests)
