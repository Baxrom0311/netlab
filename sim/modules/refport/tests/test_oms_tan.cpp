// utilities/oms/oms_tan.ex.c -- the reference's topology-analysis helpers, component 1 of the
// 56-source closure in sim/tools/opnet/README.md. It depends on nothing else in that closure, which
// is why it is first.
//
// PROVENANCE: ours. Nothing here is copied from the reference. Every expected value below was read
// off the reference's own control flow in ref/src/oms_tan.ex.c and is cited by line.
//
// Three of its fifteen procedures need a topology to say anything (oms_tan_neighbor_streams_find,
// oms_tan_destination_info_obtain, oms_tan_connected_link_objid_obtain) and are not driven here;
// what IS driven is every procedure that answers from its argument alone, plus the two that read
// the topology through op_topo_* and have a defined answer when there is none.

#include <catch2/catch_test_macros.hpp>

#include <cstring>
#include <string>

extern "C" {
#include "opnet.h"
#include "oms_tan.h"
}

TEST_CASE("oms_tan_name_is_hierarchical is exactly 'contains a dot'", "[refport][ex][tan]") {
    // :strchr (object_name_value, '.') -- nothing else is consulted.
    CHECK(oms_tan_name_is_hierarchical("top.office.router") == OPC_TRUE);
    CHECK(oms_tan_name_is_hierarchical("a.b") == OPC_TRUE);
    CHECK(oms_tan_name_is_hierarchical(".") == OPC_TRUE);
    CHECK(oms_tan_name_is_hierarchical("router") == OPC_FALSE);
    CHECK(oms_tan_name_is_hierarchical("") == OPC_FALSE);
    CHECK(oms_tan_name_is_hierarchical("office_net_router") == OPC_FALSE);
    // The reference keeps the old misspelling as a macro for the same procedure.
    CHECK(oms_tan_name_is_heirachical("a.b") == OPC_TRUE);
}

TEST_CASE("the two hname-to-underscore passes differ only in which separator they take",
          "[refport][ex][tan]") {
    // Both also take a space; neither takes the other's separator.
    char dotted[64] = "top.office net.router 1";
    oms_tan_dotted_hname_to_underscores(dotted);
    CHECK(std::string(dotted) == "top_office_net_router_1");

    char dashed[64] = "top-office net-router 1";
    oms_tan_dashed_hname_to_underscores(dashed);
    CHECK(std::string(dashed) == "top_office_net_router_1");

    char dots_only[32] = "a-b.c";
    oms_tan_dotted_hname_to_underscores(dots_only);
    CHECK(std::string(dots_only) == "a-b_c");   // the dash survives the dotted pass

    char dashes_only[32] = "a-b.c";
    oms_tan_dashed_hname_to_underscores(dashes_only);
    CHECK(std::string(dashes_only) == "a_b.c"); // and the dot survives the dashed pass

    char empty[2] = "";
    oms_tan_dotted_hname_to_underscores(empty);
    CHECK(std::string(empty).empty());
}

TEST_CASE("oms_tan_name_is_ip_mcast_addr accepts 224-239 in the first octet and three dots",
          "[refport][ex][tan]") {
    CHECK(oms_tan_name_is_ip_mcast_addr("224.0.0.1") == OPC_TRUE);
    CHECK(oms_tan_name_is_ip_mcast_addr("239.255.255.250") == OPC_TRUE);
    CHECK(oms_tan_name_is_ip_mcast_addr("232.1.2.3") == OPC_TRUE);

    // Outside the multicast range in the first octet.
    CHECK(oms_tan_name_is_ip_mcast_addr("223.0.0.1") == OPC_FALSE);
    CHECK(oms_tan_name_is_ip_mcast_addr("240.0.0.1") == OPC_FALSE);
    CHECK(oms_tan_name_is_ip_mcast_addr("10.0.0.1") == OPC_FALSE);
    // A middle octet out of range.
    CHECK(oms_tan_name_is_ip_mcast_addr("224.300.0.1") == OPC_FALSE);
    // Not three separators: the count is of dots, so these fail on `component != 3`.
    CHECK(oms_tan_name_is_ip_mcast_addr("224.0.0") == OPC_FALSE);
    CHECK(oms_tan_name_is_ip_mcast_addr("224.0.0.1.5") == OPC_FALSE);
    // Not hierarchical at all -- the early exit.
    CHECK(oms_tan_name_is_ip_mcast_addr("router") == OPC_FALSE);
    CHECK(oms_tan_name_is_ip_mcast_addr("") == OPC_FALSE);
}

TEST_CASE("FINDING K25: the LAST octet of a multicast name is never checked",
          "[refport][ex][tan][finding]") {
    // The loop checks a component only when it meets the '.' that ENDS it, so the fourth component
    // -- which is ended by the terminator, not by a separator -- is never converted and never
    // range-checked. Anything at all may follow the third dot. This is the reference's behaviour
    // and is not patched here (sim/AGENTS.md section 7); finding K25 records it.
    CHECK(oms_tan_name_is_ip_mcast_addr("224.0.0.999") == OPC_TRUE);
    CHECK(oms_tan_name_is_ip_mcast_addr("224.0.0.-7") == OPC_TRUE);
    CHECK(oms_tan_name_is_ip_mcast_addr("224.0.0.not_a_number") == OPC_TRUE);
    CHECK(oms_tan_name_is_ip_mcast_addr("224.0.0.") == OPC_TRUE);
}

TEST_CASE("FINDING K22: with no common subnet the length comes back 1, not 0",
          "[refport][ex][tan][finding]") {
    // ref/src/oms_tan.ex.c:687 reads `else if (subnet_name != OPC_NIL)`, and subnet_name is the
    // `char [OMSC_HNAME_MAX_LEN]` declared at :647, so the test is always true and the `else` that
    // would set 0 is unreachable. With no topology op_ima_obj_attr_get fails and leaves the buffer
    // as the "\0" it was initialised to, so the procedure returns strlen ("") + 1 == 1 for a
    // network that has no common subnet name at all.
    //
    // Both of these procedures cache in a function-static, so the first call in the process fixes
    // the answer; this case is the only caller in the test binary.
    const int length = oms_tan_common_subnet_name_length_get();
    CHECK(length == 1);                     // 0 is what "no common subnet name" should give

    // And that is not cosmetic: the length is what _remove skips, so every name it is handed loses
    // its first character.
    char shortened[64] = "UNSET";
    char name[64] = "router_a";
    oms_tan_common_subnet_name_remove(name, shortened);
    CHECK(std::string(shortened) == "outer_a");
    CHECK(std::string(name) == "router_a");  // the input itself is not touched

    // The name form agrees with the length form: a lone "." rather than an empty string (:720).
    CHECK(std::string(oms_tan_common_subnet_name_get()) == ".");
    CHECK(oms_tan_common_subnet_name_length_get() == length);  // and the cache is stable
}
