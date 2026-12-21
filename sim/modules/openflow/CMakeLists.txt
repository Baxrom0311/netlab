# OpenFlow 1.3: our own codec and flow table, measured against the vector corpus in
# sim/tools/openflow/vectors/. Nothing third-party is linked or vendored here, so
# sim/third_party/ is still unoccupied and this module sets no precedent for it.
# The codec and the flow table need nothing but the warning bar: they are pure byte and container
# work, and keeping them that way is what lets the corpus test run with no kernel at all.
add_library(netlab_openflow
    src/wire.cpp
    src/oxm.cpp
    src/decode.cpp
    src/encode.cpp
    src/flow_table.cpp
    src/pipeline.cpp
    src/channel.cpp
    src/switch.cpp)
target_include_directories(netlab_openflow PUBLIC include)
# netlab_packet, for the pipeline's field extraction. NOT netlab_ethernet or netlab_ip: the field
# names those layers use are matched as strings (see pipeline.cpp), so a node carrying some other
# layer-2 format is a node whose fields are absent rather than a build dependency.
target_link_libraries(netlab_openflow PUBLIC netlab_warnings netlab_packet)

# The datapath process model, which is the only part that needs the kernel and TCP. Separate so
# that everything above stays linkable without them.
add_library(netlab_openflow_model src/datapath.cpp)
target_link_libraries(netlab_openflow_model PUBLIC netlab_openflow netlab_process netlab_tcp)

add_executable(netlab_openflow_tests
    tests/test_decode.cpp
    tests/test_encode.cpp
    tests/test_corpus.cpp
    tests/test_flow_table.cpp
    tests/test_pipeline.cpp
    tests/test_channel.cpp
    tests/test_datapath.cpp)
# netlab_ethernet is a TEST dependency only: test_datapath.cpp pushes real ethernet_v2 frames
# through the pipeline, and that format is ethernet's. The module itself must not depend on it.
target_link_libraries(netlab_openflow_tests PRIVATE netlab_openflow netlab_openflow_model
    netlab_ethernet Catch2::Catch2WithMain)
# The corpus is data, not code: the test reads the checked-in vectors rather than carrying a
# hand-written table, so a vector added upstream is picked up by regenerating, not by editing C++.
target_compile_definitions(netlab_openflow_tests PRIVATE
  NETLAB_OF_VECTOR_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../../tools/openflow/vectors")
add_test(NAME netlab_openflow_tests COMMAND netlab_openflow_tests)
