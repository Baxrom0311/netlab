# ns-3.46, reduced to the link closure of netlab's hosted models (a point-to-point link, an
# 802.11ax AP/station pair, and 5G-LENA v4.1.1's NR gNB and UE): 290 of ns-3's source files and
# 127 of 5G-LENA's (contrib/nr/), and the 520 headers they reach, with the changes that give
# every simulation its own copy of ns-3's global state. PROVENANCE.md lists the
# repository, the commit, how the closure was measured, and every change; LICENSE is ns-3's.
#
# Upstream's paths are kept (src/<module>/...). ns-3 code includes its headers as "ns3/<name>.h";
# as ns-3's own build does, a forwarding header per source header is generated under
# include/ns3/, plus the four headers upstream's configure writes (generated/ns3/).
include(sources.cmake)

file(GLOB_RECURSE NETLAB_NS3_HEADERS RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} CONFIGURE_DEPENDS src/*.h contrib/*.h)
set(NETLAB_NS3_FWD ${CMAKE_CURRENT_BINARY_DIR}/include)
foreach(h ${NETLAB_NS3_HEADERS})
  get_filename_component(n ${h} NAME)
  file(CONFIGURE OUTPUT ${NETLAB_NS3_FWD}/ns3/${n}
       CONTENT "#include \"${CMAKE_CURRENT_SOURCE_DIR}/${h}\"\n" @ONLY)
endforeach()

add_library(netlab_ns3_objects OBJECT ${NETLAB_NS3_SOURCES} src/core/model/netlab-world.cc)
target_include_directories(netlab_ns3_objects SYSTEM PUBLIC ${NETLAB_NS3_FWD} ${CMAKE_CURRENT_SOURCE_DIR}/generated)
# Upstream's release profile, which the native oracle build used: no NS_LOG, no NS_ASSERT.
target_compile_definitions(netlab_ns3_objects PUBLIC NS3_BUILD_PROFILE_RELEASE)
# netlab_third_party_flags' sanitizers, except UBSan's vptr check: it makes every object that
# names a polymorphic class refer to its typeinfo, which lives with the class's key function, and
# for QueueLimits, SpectrumChannel and EnergySource that is in a file the closure does not need.
target_compile_options(netlab_ns3_objects PRIVATE -w)
if(NETLAB_TSAN)
  target_compile_options(netlab_ns3_objects PRIVATE -fsanitize=thread -g)
elseif(NETLAB_SANITIZE)
  target_compile_options(netlab_ns3_objects PRIVATE
    -fsanitize=address,undefined -fno-sanitize=vptr -fno-omit-frame-pointer -g)
endif()

# One shared library of all of them, as upstream ships ns-3: most of ns-3 is reached only through
# static registrars (TypeIds looked up by name), so every object has to be in, and since the
# product's process-model registry (sim/modules/registry) reaches the hosted devices
# (sim/modules/ns3dev), every executable that links the registry would otherwise carry its own
# static copy of all of ns-3 (sim/docs/ns3dev.md, "Build").
set_target_properties(netlab_ns3_objects PROPERTIES POSITION_INDEPENDENT_CODE ON)
add_library(netlab_ns3_shared SHARED $<TARGET_OBJECTS:netlab_ns3_objects>)
set_target_properties(netlab_ns3_shared PROPERTIES OUTPUT_NAME netlab_ns3)
if(NETLAB_TSAN)
  target_link_options(netlab_ns3_shared PRIVATE -fsanitize=thread)
elseif(NETLAB_SANITIZE)
  target_link_options(netlab_ns3_shared PRIVATE -fsanitize=address,undefined)
endif()

# What a library built on ns-3 compiles against: the headers and definitions.
add_library(netlab_ns3 INTERFACE)
target_include_directories(netlab_ns3 SYSTEM INTERFACE ${NETLAB_NS3_FWD} ${CMAKE_CURRENT_SOURCE_DIR}/generated)
target_compile_definitions(netlab_ns3 INTERFACE NS3_BUILD_PROFILE_RELEASE)

# Every writable or thread-local static of the objects above is classified in
# tools/static-inventory.tsv (sim/docs/ns3host.md, "Shared state"); one that is not fails this.
add_test(NAME netlab_ns3_static_inventory
  COMMAND python3 -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/static_inventory.py
          ${CMAKE_CURRENT_SOURCE_DIR}/tools/static-inventory.tsv $<TARGET_OBJECTS:netlab_ns3_objects>
  COMMAND_EXPAND_LISTS)
