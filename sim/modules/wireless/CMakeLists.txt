# netlab_wireless: the radio transceiver pipeline (named, replaceable stages), antenna patterns,
# the radio medium with propagation-delayed carrier sense, and the IEEE 802.11b/g DCF MAC
# written as a process model. See sim/docs/wireless.md.
add_library(netlab_wireless
  src/constants.cpp
  src/antenna.cpp
  src/ns3_propagation.cpp
  src/propagation.cpp
  src/ns3_error_rate.cpp
  src/ns3_error_rate_tables.cpp
  src/error_rate.cpp
  src/pipeline.cpp
  src/medium.cpp
  src/frames.cpp
  src/mac.cpp
  src/builder.cpp)
target_include_directories(netlab_wireless PUBLIC include)
target_link_libraries(netlab_wireless PUBLIC
  netlab_core netlab_kernel netlab_packet netlab_rng netlab_results
  netlab_netaddr netlab_netmodel netlab_process netlab_warnings)

# A device document's radios on the radio medium (include/netlab/wireless/device_radio.hpp): the
# radio analogue of model::attach_to_bus. Its own target so that netlab_wireless does not link the
# device library and netlab_model / netlab_devices do not link the wireless module.
add_library(netlab_wireless_devices src/device_radio.cpp)
target_link_libraries(netlab_wireless_devices PUBLIC netlab_wireless netlab_devices netlab_warnings)

add_executable(netlab_wireless_tests
  tests/test_helpers.cpp
  tests/test_antenna.cpp
  tests/test_pipeline.cpp
  tests/test_medium.cpp
  tests/test_phy.cpp
  tests/test_dcf.cpp
  tests/test_cost.cpp
  tests/test_hidden_terminal.cpp
  tests/test_bss.cpp
  tests/test_mobility.cpp
  tests/test_determinism.cpp
  tests/test_review_fidelity.cpp
  tests/test_determinism_review.cpp
  tests/test_wireless_findings.cpp
  tests/test_wlan_dcf_findings.cpp
  tests/test_propagation.cpp
  tests/test_propagation_ns3.cpp
  tests/test_propagation_jakes_o2i.cpp
  tests/test_propagation_network.cpp
  tests/test_propagation_defaults.cpp
  tests/test_mobility_wireless.cpp
  tests/test_error_rate_ns3.cpp
  tests/test_error_rate.cpp
  tests/test_radio_objects.cpp
  tests/test_random_destination.cpp)
target_include_directories(netlab_wireless_tests PRIVATE tests)
# The ns-3.46 oracle numbers the "[oracle]" cases compare against (sim/docs/wireless.md 12.6,
# 12.11 and 13.5).
target_compile_definitions(netlab_wireless_tests PRIVATE
  NETLAB_WIRELESS_NS3_ORACLE="${CMAKE_CURRENT_SOURCE_DIR}/../../validation/reference/wireless-propagation/ns3.ref"
  NETLAB_WIRELESS_NS3_ERROR_RATE_ORACLE="${CMAKE_CURRENT_SOURCE_DIR}/../../validation/reference/wireless-error-rate/ns3.ref"
  NETLAB_WIRELESS_NS3_FADING_O2I_ORACLE="${CMAKE_CURRENT_SOURCE_DIR}/../../validation/reference/wireless-fading-o2i/ns3.ref")
target_link_libraries(netlab_wireless_tests PRIVATE netlab_wireless Catch2::Catch2WithMain)
add_test(NAME netlab_wireless_tests COMMAND netlab_wireless_tests)
# MEASURED on the shared build machine at -O0 (the project sets no CMAKE_BUILD_TYPE): 247 s under
# GCC + ASan/UBSan, 179 s under Clang, 547 s under TSAN on a quiet machine - and 453 s, 396 s and
# 681 s for the same tests while three sibling agents were building, against ctest's 1500 s
# default. `validate` already sets its own TIMEOUT for the same reason; this follows it, so a
# loaded machine reports a slow suite rather than a failing one.
set_tests_properties(netlab_wireless_tests PROPERTIES TIMEOUT 2400)
