# OpenFlow 1.3: our own codec and flow table, measured against the vector corpus in
# sim/tools/openflow/vectors/. Nothing third-party is linked or vendored here, so
# sim/third_party/ is still unoccupied and this module sets no precedent for it.
add_library(netlab_openflow
    src/wire.cpp
    src/oxm.cpp
    src/decode.cpp
    src/encode.cpp
    src/flow_table.cpp)
target_include_directories(netlab_openflow PUBLIC include)
target_link_libraries(netlab_openflow PUBLIC netlab_warnings)

add_executable(netlab_openflow_tests
    tests/test_decode.cpp
    tests/test_encode.cpp
    tests/test_corpus.cpp
    tests/test_flow_table.cpp)
target_link_libraries(netlab_openflow_tests PRIVATE netlab_openflow Catch2::Catch2WithMain)
# The corpus is data, not code: the test reads the checked-in vectors rather than carrying a
# hand-written table, so a vector added upstream is picked up by regenerating, not by editing C++.
target_compile_definitions(netlab_openflow_tests PRIVATE
  NETLAB_OF_VECTOR_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../../tools/openflow/vectors")
add_test(NAME netlab_openflow_tests COMMAND netlab_openflow_tests)
