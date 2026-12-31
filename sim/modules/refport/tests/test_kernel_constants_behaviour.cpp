// Kernel constants and prototypes the bulk census found missing (sim/docs/bulk-import.md), where
// the constant selects a behaviour: what the shim does with it, or that it refuses by name.
//
// PROVENANCE: ours. The values themselves are asserted against the reference's own kernel headers
// by tests/kernel_constants.inc; this file is about what happens when a model passes them.

#include <catch2/catch_test_macros.hpp>

extern "C" {
#include "opnet.h"
}

TEST_CASE("PRGC_VECTOR_INSERT_POS_HEAD inserts before the first element, and TAIL still appends",
          "[refport][prg][vector]") {
    // tdma/tdma_config.pr.c:551 and tdma/tdma_vnc_child.pr.c:218 put an element first with it.
    int a = 1, b = 2, c = 3, d = 4;
    PrgT_Vector* v = prg_vector_create(0, nullptr, nullptr);
    REQUIRE(v != nullptr);
    CHECK(prg_vector_insert(v, &a, PRGC_VECTOR_INSERT_POS_HEAD) == PrgC_Compcode_Success);  // into an empty vector
    CHECK(prg_vector_append(v, &b) == PrgC_Compcode_Success);
    CHECK(prg_vector_insert(v, &c, PRGC_VECTOR_INSERT_POS_HEAD) == PrgC_Compcode_Success);
    CHECK(prg_vector_insert(v, &d, PRGC_VECTOR_INSERT_POS_TAIL) == PrgC_Compcode_Success);
    REQUIRE(prg_vector_size(v) == 4);
    CHECK(prg_vector_access(v, 0) == &c);
    CHECK(prg_vector_access(v, 1) == &a);
    CHECK(prg_vector_access(v, 2) == &b);
    CHECK(prg_vector_access(v, 3) == &d);
    prg_vector_destroy(v, PRGC_FALSE);
}

TEST_CASE("prg_vector_find_and_remove takes out the element that is the pointer and keeps the order",
          "[refport][prg][vector]") {
    // tdma/tdma_mac.pr.c:2594 takes a node's vertex out of a network's graph with it.
    int a = 1, b = 2, c = 3, twin = 2;
    PrgT_Vector* v = prg_vector_create(0, nullptr, nullptr);
    REQUIRE(v != nullptr);
    for (int* p : {&a, &b, &c, &b}) REQUIRE(prg_vector_append(v, p) == PrgC_Compcode_Success);
    // An equal value at another address is not the element: identity, not equivalence.
    CHECK(prg_vector_find_and_remove(v, &twin) == PrgC_Compcode_Failure);
    CHECK(prg_vector_size(v) == 4);
    // The first occurrence goes, and what followed it moves up one.
    CHECK(prg_vector_find_and_remove(v, &b) == PrgC_Compcode_Success);
    REQUIRE(prg_vector_size(v) == 3);
    CHECK(prg_vector_access(v, 0) == &a);
    CHECK(prg_vector_access(v, 1) == &c);
    CHECK(prg_vector_access(v, 2) == &b);
    CHECK(prg_vector_find_and_remove(nullptr, &a) == PrgC_Compcode_Failure);
    prg_vector_destroy(v, PRGC_FALSE);
}

TEST_CASE("the 2.3-era object type names are the kernel's own numbers", "[refport][objtype]") {
    // jammers/jam_sweep_proc.pr.c:183 compares an object's type with OPC_OBJTYPE_RA_TX_CH.
    STATIC_CHECK(OPC_OBJTYPE_RA_TX_CH == OPC_OBJTYPE_RATXCH);
    STATIC_CHECK(OPC_OBJTYPE_RA_RX_CH == OPC_OBJTYPE_RARXCH);
    STATIC_CHECK(OPC_OBJTYPE_PT_TX == OPC_OBJTYPE_PTTX);
    STATIC_CHECK(OPC_OBJTYPE_NODE_MOBILE == OPC_OBJTYPE_NODE_MOB);
}

// Each of these aborts and the ctest that runs it requires the abort to name what was refused
// (tests/expect_abort.cmake; the netlab_refport_refuses_* tests in CMakeLists.txt).

TEST_CASE("op_sim_info_get (OPC_SIM_INFO_NETWORK_DIR) is refused by name", "[.sim_info_network_dir_abort]") {
    // utilities/oms/oms_sim_stat_collect.pr.c:105 asks for it into an uninitialised buffer and
    // tests nothing: an answer of FAILURE would hand it garbage for a file name.
    char dir[256] = {0};
    (void)op_sim_info_get(OPC_STRING, OPC_SIM_INFO_NETWORK_DIR, dir);
}

TEST_CASE("prg_mem_stats_print (PRGC_MEMSTATS_SHORT) is refused by name", "[.prg_mem_stats_short_abort]") {
    // utilities/oms/oms_memory_usage_print.pr.c:137-145 with its attributes at their defaults.
    prg_mem_stats_print(100, PRGC_MEMSTATS_SHORT);
}

TEST_CASE("op_pk_bcast_unique takes a node and is refused by name", "[.pk_bcast_unique_abort]") {
    // jammers/comm_station.pr.c:265 and docsis/docsis_cm_mac.pr.c:1845, both two arguments.
    op_pk_bcast_unique(nullptr, 7);
}
