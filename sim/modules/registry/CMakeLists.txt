# netlab_registry: the product-wide assembly of this build's process models, and the CLI plugin
# that publishes them to `netlab info`.
#
# It is the one target that links every protocol module, which is the whole point: before it, the
# only place every registration entry point was called together was a TEST
# (model/tests/test_device_coverage.cpp), so "the registry holds 90 process models" was a property
# of that test rather than of the product. It is deliberately a leaf: nothing under modules/ may
# depend on it, and it depends on everything, so a module that starts publishing models has to be
# added here and nowhere else.
add_library(netlab_registry
  src/all_models.cpp
  src/cli_plugin.cpp
  src/instantiate.cpp)
target_include_directories(netlab_registry PUBLIC include)
target_link_libraries(netlab_registry PUBLIC
  netlab_process netlab_model netlab_devices netlab_netmodel netlab_cli_registry netlab_warnings
  netlab_apps netlab_arp netlab_atm netlab_bgp netlab_eigrp netlab_ethernet netlab_framerelay
  netlab_ip netlab_isis netlab_mpls netlab_multicast netlab_openflow_model netlab_ospf
  netlab_refport netlab_rip
  netlab_rtesupport netlab_tcp netlab_udp netlab_wireless netlab_ns3dev)

# ORDER AMONG CLI PLUGINS IS LOAD-BEARING and is pinned by a test rather than by hope.
# netlab_cli_finalize() sorts the plugin list as "<target>:<function>" strings, so
# `netlab_framerelay` sorts before `netlab_registry` and framerelay's own plugin runs first. This
# one then SKIPS the two names framerelay already published, so that `fr_access` and `fr_switch`
# keep their own provider and attribute interface rather than this module's generic reading of
# them, and so that cli::Registry records no duplicate problem. tests/test_cli_plugin.cpp asserts
# the names that were skipped, so if the ordering ever changes the test says so.
set_property(GLOBAL APPEND PROPERTY NETLAB_CLI_PLUGINS
             "netlab_registry:netlab_register_registry")

add_executable(netlab_registry_tests
  tests/test_all_models.cpp
  tests/test_cli_plugin.cpp
  tests/test_instantiate.cpp)
target_link_libraries(netlab_registry_tests PRIVATE netlab_registry Catch2::Catch2WithMain)
add_test(NAME netlab_registry_tests COMMAND netlab_registry_tests)
