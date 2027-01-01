# netlab_model: model/scenario file format (.nlm, FlatBuffers), builder, validator, loader, writer.
include(FetchContent)
# Default ON when a system flatbuffers AND flatc are both present, so an offline machine with the
# package installed configures without being told to set anything. Explicitly set it either way to
# override. The two must agree: a system library with no flatc (or the reverse) cannot build the
# generated header, so the probe requires both before defaulting the option ON.
find_package(Flatbuffers QUIET)
find_program(NETLAB_FLATC_PROBE flatc)
if(Flatbuffers_FOUND AND NETLAB_FLATC_PROBE)
  set(NETLAB_SYSTEM_FB_DEFAULT ON)
else()
  set(NETLAB_SYSTEM_FB_DEFAULT OFF)
endif()
option(NETLAB_USE_SYSTEM_FLATBUFFERS "Use find_package(Flatbuffers)+flatc from PATH instead of FetchContent" ${NETLAB_SYSTEM_FB_DEFAULT})

if(NETLAB_USE_SYSTEM_FLATBUFFERS)
  find_package(Flatbuffers REQUIRED)
  find_program(NETLAB_FLATC flatc REQUIRED)
  set(NLM_FLATC ${NETLAB_FLATC})
  set(NLM_FLATC_DEP "")
  set(NLM_FB_INCLUDE ${Flatbuffers_INCLUDE_DIR})
  set(NLM_FB_LIB flatbuffers::flatbuffers)
else()
  set(FLATBUFFERS_BUILD_TESTS OFF CACHE BOOL "" FORCE)
  set(FLATBUFFERS_BUILD_FLATC ON CACHE BOOL "" FORCE)
  set(FLATBUFFERS_BUILD_FLATLIB ON CACHE BOOL "" FORCE)
  set(FLATBUFFERS_BUILD_FLATHASH OFF CACHE BOOL "" FORCE)
  set(FLATBUFFERS_BUILD_SHAREDLIB OFF CACHE BOOL "" FORCE)
  set(FLATBUFFERS_INSTALL OFF CACHE BOOL "" FORCE)
  set(FLATBUFFERS_STRICT_MODE OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(flatbuffers
    GIT_REPOSITORY https://github.com/google/flatbuffers.git
    GIT_TAG v24.3.25
    GIT_SHALLOW ON)
  FetchContent_MakeAvailable(flatbuffers)
  set(NLM_FLATC $<TARGET_FILE:flatc>)
  set(NLM_FLATC_DEP flatc)
  set(NLM_FB_INCLUDE ${flatbuffers_SOURCE_DIR}/include)
  set(NLM_FB_LIB flatbuffers)
endif()

set(NLM_GEN_DIR ${CMAKE_CURRENT_BINARY_DIR}/generated)
file(MAKE_DIRECTORY ${NLM_GEN_DIR})
add_custom_command(
  OUTPUT ${NLM_GEN_DIR}/nlm_generated.h
  COMMAND ${NLM_FLATC} --cpp --scoped-enums --filename-suffix _generated -o ${NLM_GEN_DIR}
          ${CMAKE_CURRENT_SOURCE_DIR}/schema/nlm.fbs
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/schema/nlm.fbs ${NLM_FLATC_DEP}
  COMMENT "flatc: nlm.fbs")
add_custom_target(netlab_model_schema DEPENDS ${NLM_GEN_DIR}/nlm_generated.h)

add_library(netlab_model
  src/model.cpp src/validate.cpp src/loader.cpp src/writer.cpp src/builder.cpp src/coverage.cpp)
add_dependencies(netlab_model netlab_model_schema)
target_include_directories(netlab_model PUBLIC include)
target_include_directories(netlab_model SYSTEM PRIVATE ${NLM_GEN_DIR} ${NLM_FB_INCLUDE})
# The loader is on the critical path for large topologies: keep it optimised even in the default
# (no CMAKE_BUILD_TYPE, sanitizers on) configuration so load-time budgets are meaningful.
target_compile_options(netlab_model PRIVATE $<$<NOT:$<CONFIG:Debug>>:-O2>)
target_link_libraries(netlab_model PUBLIC netlab_core netlab_warnings PRIVATE ${NLM_FB_LIB})

# --- CLI tools: the only place nlohmann/json is used (never linked into netlab_model) ----
set(JSON_BuildTests OFF CACHE INTERNAL "")
set(JSON_Install OFF CACHE INTERNAL "")
# FIND_PACKAGE_ARGS: prefer an installed nlohmann_json, clone only if there is none. See the note
# beside Catch2 in sim/CMakeLists.txt for why the configure must not require github.com.
FetchContent_Declare(nlohmann_json
  GIT_REPOSITORY https://github.com/nlohmann/json.git
  GIT_TAG v3.11.3
  GIT_SHALLOW ON
  FIND_PACKAGE_ARGS 3.11 NAMES nlohmann_json)
FetchContent_MakeAvailable(nlohmann_json)

add_library(netlab_model_json STATIC tools/json_codec.cpp)
target_include_directories(netlab_model_json PUBLIC tools)
target_link_libraries(netlab_model_json PUBLIC netlab_model PRIVATE nlohmann_json::nlohmann_json)
add_executable(nlmdump tools/nlmdump.cpp)
target_link_libraries(nlmdump PRIVATE netlab_model_json)
add_executable(nlmpack tools/nlmpack.cpp)
target_link_libraries(nlmpack PRIVATE netlab_model_json)

# --- tests ---------------------------------------------------------------------------------
add_executable(netlab_model_tests
  tests/test_helpers.cpp tests/test_roundtrip.cpp tests/test_validate.cpp
  tests/test_hostile.cpp tests/test_scale.cpp tests/test_json.cpp tests/test_adversarial.cpp
  tests/test_device_library.cpp)
target_include_directories(netlab_model_tests PRIVATE tests)
target_compile_definitions(netlab_model_tests PRIVATE NLM_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/data"
  NLM_DEVICE_LIB_DIR="${CMAKE_CURRENT_SOURCE_DIR}/library/devices")
target_include_directories(netlab_model_tests SYSTEM PRIVATE ${NLM_GEN_DIR} ${NLM_FB_INCLUDE})  # hostile tests craft buffers
target_link_libraries(netlab_model_tests PRIVATE netlab_model_json Catch2::Catch2WithMain netlab_testing)
add_test(NAME netlab_model_tests COMMAND netlab_model_tests)

# The device library's importer refuses a node model that holds an External System module, in that
# kind's name (issue #249). It is a Python tool with no C++ behind it, so the test is one too.
add_test(NAME netlab_nodelib_import_refuses_esys
  COMMAND python3 -I ${CMAKE_CURRENT_SOURCE_DIR}/../../tools/opnet/test_nodelib_import.py)

add_test(NAME netlab_model_cli_roundtrip
  COMMAND ${CMAKE_COMMAND}
    -DNLMPACK=$<TARGET_FILE:nlmpack> -DNLMDUMP=$<TARGET_FILE:nlmdump>
    -DSAMPLE=${CMAKE_CURRENT_SOURCE_DIR}/tests/data/sample.json
    -DWORK=${CMAKE_CURRENT_BINARY_DIR}/cli_rt
    -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cli_roundtrip.cmake)

# --- netlab_devices: the device library -> process::Network bridge -----------------------------
# Separate from netlab_model on purpose. netlab_model is the file format and knows nothing of a
# kernel; this target is the only thing in the tree that links the format and `netlab_process`
# together, which is what instantiating a library device needs. Keeping it apart means the loader,
# the validator and the writer stay runnable without a simulation kernel.
add_library(netlab_devices src/device_instance.cpp src/attr_write.cpp)
target_link_libraries(netlab_devices PUBLIC netlab_model netlab_process netlab_warnings)

# --- the device coverage census ------------------------------------------------------------
# The one target in the tree that links EVERY module that registers a process model AND reads the
# device library, so it is the only place the census can be measured rather than asserted from
# memory. It is deliberately separate from netlab_model_tests, which must stay a test of the file
# format and the library documents and must not acquire a dependency on every protocol module.
# Its counterpart is netlab_format_agreement_tests, which exists for the same reason.
add_executable(netlab_device_coverage_tests tests/test_device_coverage.cpp tests/test_eth_coax_mac.cpp
  tests/test_atm_devices.cpp
  tests/test_coax_devices.cpp tests/test_wlan_devices.cpp tests/test_ptp_multichannel_devices.cpp
  tests/test_llm_devices.cpp
  tests/test_umts_devices.cpp
  tests/test_ip_arp_devices.cpp
  tests/census_figures.cpp)
target_compile_definitions(netlab_device_coverage_tests PRIVATE
  NLM_DEVICE_LIB_DIR="${CMAKE_CURRENT_SOURCE_DIR}/library/devices"
  NLM_CENSUS_EXPECTED="${CMAKE_CURRENT_SOURCE_DIR}/tests/census.expected")
# The eighteen protocol modules that used to be listed here come in through netlab_registry, which
# is the product's own assembly of them: the test calls register_all_process_models rather than
# keeping its own list, so the two cannot drift. netlab_registry is a leaf above every module, and
# nothing under modules/ may depend on it -- a TEST may, which is what this is.
target_link_libraries(netlab_device_coverage_tests PRIVATE
  netlab_devices netlab_model_json netlab_registry netlab_wireless_devices
  Catch2::Catch2WithMain)
add_test(NAME netlab_device_coverage_tests COMMAND netlab_device_coverage_tests)
# The bulk import's in-node stage (sim/tools/opnet/bulk/harness_node.hpp, header-only, which the
# tool's harness includes): a model of the test's own, red alone and green in a small device. It
# links what the census case links, because the stage builds devices the way that case does.
add_executable(netlab_bulk_node_stage_tests tests/test_bulk_node_stage.cpp)
target_include_directories(netlab_bulk_node_stage_tests PRIVATE ${CMAKE_SOURCE_DIR}/tools/opnet/bulk)
target_link_libraries(netlab_bulk_node_stage_tests PRIVATE
  netlab_devices netlab_model_json netlab_registry netlab_wireless_devices
  Catch2::Catch2WithMain)
add_test(NAME netlab_bulk_node_stage_tests COMMAND netlab_bulk_node_stage_tests)
add_test(NAME netlab_bulk_import_node_tests
  COMMAND python3 -I ${CMAKE_SOURCE_DIR}/tools/opnet/test_bulk_import_node.py)
# --- the node and link failure probe, on our kernel --------------------------------------------
# sim/tools/opnet/probes/node-link-fail/: two library ethernet_station_adv nodes whose processors run
# the probe's own process text (tests/nlnf_probe.c INCLUDES nlnf_fb.c, nlnf_init.c and nlnf_exit.c
# from the probe's directory, the files NLNFmk.em.c carries into the reference), so the text the
# reference runs and the text run here are one. Its own executable: the device coverage one takes
# twenty minutes under the sanitizers, and this is the dry run of rule 10 before a VM visit.
# The project enables only C++; refport enables C in its own directory, which this one precedes
# (modules are added in name order), so it is enabled here for the one C file.
enable_language(C)
add_executable(netlab_nlnf_probe_tests tests/test_nlnf_probe.cpp tests/nlnf_probe.c)
set_source_files_properties(tests/nlnf_probe.c
  PROPERTIES INCLUDE_DIRECTORIES "${CMAKE_SOURCE_DIR}/tools/opnet/probes/node-link-fail")
target_compile_definitions(netlab_nlnf_probe_tests PRIVATE
  NLM_DEVICE_LIB_DIR="${CMAKE_CURRENT_SOURCE_DIR}/library/devices")
target_link_libraries(netlab_nlnf_probe_tests PRIVATE
  netlab_devices netlab_model_json netlab_registry netlab_refport Catch2::Catch2WithMain)
add_test(NAME netlab_nlnf_probe_tests COMMAND netlab_nlnf_probe_tests)

# The census figures are generated, not typed: `netlab_census --write` measures this tree's registry
# against the library and writes tests/census.expected and the block between the census markers
# in sim/docs/node-models.md 2a. netlab_device_coverage_tests compares its own measurement with
# that file exactly, and this gate fails when either file is not what the tree measures. A merge
# conflict in either: take either side, run `netlab_census --write`, review the diff, commit.
add_executable(netlab_census tests/census_tool.cpp tests/census_figures.cpp)
target_compile_definitions(netlab_census PRIVATE
  NLM_DEVICE_LIB_DIR="${CMAKE_CURRENT_SOURCE_DIR}/library/devices"
  NLM_CENSUS_EXPECTED="${CMAKE_CURRENT_SOURCE_DIR}/tests/census.expected"
  NLM_NODE_MODELS_MD="${CMAKE_SOURCE_DIR}/docs/node-models.md")
target_link_libraries(netlab_census PRIVATE netlab_devices netlab_model_json netlab_registry)
add_test(NAME netlab_census_current COMMAND netlab_census --check)

# The attribute store of every library device as its run will read it, for a before/after
# comparison of a change to how devices are built (not a gate: its output is compared by hand).
add_executable(netlab_device_store tests/device_store_tool.cpp)
target_compile_definitions(netlab_device_store PRIVATE
  NLM_DEVICE_LIB_DIR="${CMAKE_CURRENT_SOURCE_DIR}/library/devices")
target_link_libraries(netlab_device_store PRIVATE netlab_devices netlab_model_json netlab_registry)
# The reference's eth_mac_v2 keeps the network's address pool in a file-scope variable (finding
# K50), so modules of it in two partitions are refused in its name (tests/test_eth_coax_mac.cpp).
# Only a layout given by hand can do that: instantiate_network keeps them in one partition
# (sim/docs/process.md 8.3c). The whole message, so this is also the test that the refusal names
# both modules and their partitions (the refport tests of the same message match its prefix).
add_test(NAME netlab_device_refuses_eth_mac_v2_split
  COMMAND ${CMAKE_COMMAND} -DNETLAB_REFPORT_TESTS=$<TARGET_FILE:netlab_device_coverage_tests>
          -DNETLAB_CASE=[.eth_mac_v2_split_abort]
          "-DNETLAB_MESSAGE=eth_mac_v2 in more than one partition (it keeps network-wide state in file-scope variables): S0_0.mac in partition 0, S1_0.mac in partition 1"
          -P ${CMAKE_SOURCE_DIR}/modules/refport/tests/expect_abort.cmake)
set_tests_properties(netlab_device_refuses_eth_mac_v2_split PROPERTIES TIMEOUT 120)
# A library GGSN under its document runs as an SGSN (finding K181) and its GTP reads the nil process
# handle its search for the node's SGSN process left (finding K179), refused by name
# (tests/test_umts_devices.cpp).
add_test(NAME netlab_device_umts_ggsn_as_sgsn_nil_handle
  COMMAND ${CMAKE_COMMAND} -DNETLAB_REFPORT_TESTS=$<TARGET_FILE:netlab_device_coverage_tests>
          -DNETLAB_CASE=[.umts_ggsn_as_sgsn_abort]
          "-DNETLAB_MESSAGE=oms_pr_attr_get (a nil process handle, which the reference dereferences at utilities/oms/oms_pr.ex.c:731, finding K179)"
          -P ${CMAKE_SOURCE_DIR}/modules/refport/tests/expect_abort.cmake)
set_tests_properties(netlab_device_umts_ggsn_as_sgsn_nil_handle PROPERTIES TIMEOUT 300)
