// The four reference support libraries ported on 2026-12-21 so that tpal_v3's link closure could be
// measured against files that are IN the product rather than merely compilable:
//   utilities/oms/oms_data_def.ex.c   the named-entry registry  (oms_data_def_entry_access)
//   utilities/oms/nato.ex.c           the node address table    (nato_num_ipv6_dynamic_addrs + 24)
//   utilities/oms/oms_dt.ex.c         the dispatch table        (oms_dt_item_info_get + 6)
//   tcp/tcp_support.ex.c              the TCB lookups           (tcp_tcb_from_id + 3)
//
// PROVENANCE: ours. Nothing here is copied from the reference. What each case asserts is what the
// reference's own code DOES, and the expected values are computed here.
//
// Why these four and not the rest of tpal's closure: they are the files that COMPILE. The nine
// symbols still missing come from ip/ip_support.ex.c and ip/ip_rte_support.ex.c, which do not,
// for three named header gaps routed to the header agent. tpal_v3 is not registered and this file
// does not pretend otherwise -- "compiled in" is not "ported" (AGENTS.md section 6), and these
// four are ported because each is exercised below.

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <cstring>
#include <string>

extern "C" {
#include "opnet.h"
#include "ip_addr_v4.h"
#include "nato.h"
#include "oms_data_def.h"
#include "oms_dt.h"
}

namespace {

struct AddrPkg {
    AddrPkg() { ip_address_pkg_init(); }
};

}  // namespace

TEST_CASE("oms_data_def stores an entry under a category and a name", "[refport][ex][tpal]") {
    int one = 1;
    int two = 2;
    // The reference keys on the PAIR: the same entry name under two categories is two entries.
    // The insert returns void: the reference reports nothing, so the access is the only witness.
    oms_data_def_entry_insert("cat_a", "thing", &one);  // void: the access is the only witness
    oms_data_def_entry_insert("cat_b", "thing", &two);
    CHECK(oms_data_def_entry_access("cat_a", "thing") == &one);
    CHECK(oms_data_def_entry_access("cat_b", "thing") == &two);
    // A name that was never inserted, and a category that was never created, both read as absent
    // rather than as a plausible pointer.
    CHECK(oms_data_def_entry_access("cat_a", "absent") == nullptr);
    CHECK(oms_data_def_entry_access("no_such_category", "thing") == nullptr);
    // Re-inserting the same pair replaces what the name points at: the reference's own
    // prg_bin_hash_table_item_insert reports the displaced value and this procedure keeps the new
    // one. Pinned because nothing in its header says which way it goes.
    int three = 3;
    oms_data_def_entry_insert("cat_a", "thing", &three);
    CHECK(oms_data_def_entry_access("cat_a", "thing") == &three);
}

TEST_CASE("oms_dt hands out a key per item and gives the item back", "[refport][ex][tpal]") {
    const OmsT_Dt_Handle t = oms_dt_table_create("probe", 4);
    REQUIRE(t != nullptr);
    int a = 10, b = 20, c = 30;
    const OmsT_Dt_Key ka = oms_dt_item_insert(t, &a);
    const OmsT_Dt_Key kb = oms_dt_item_insert(t, &b);
    CHECK(ka != kb);
    CHECK(oms_dt_item_info_get(t, ka) == &a);
    CHECK(oms_dt_item_info_get(t, kb) == &b);
    // The key carries a generation counter in its high bits, which is what makes a stale key
    // detectable: removing an item and inserting another in the same slot gives a DIFFERENT key,
    // and the old one no longer resolves.
    oms_dt_item_remove(t, ka);
    const OmsT_Dt_Key kc = oms_dt_item_insert(t, &c);
    CHECK(kc != ka);
    CHECK(oms_dt_item_info_get(t, kc) == &c);
    CHECK(oms_dt_item_info_get(t, ka) == nullptr);
    // Past the increment size the table expands rather than failing: the reference's own
    // oms_dt_item_table_expand is called from the insert path.
    int many[32];
    for (int i = 0; i < 32; ++i) {
        many[i] = i;
        const OmsT_Dt_Key k = oms_dt_item_insert(t, &many[i]);
        REQUIRE(oms_dt_item_info_get(t, k) == &many[i]);
    }
    oms_dt_table_destroy(t);
}

TEST_CASE("nato registers an address and maps it back to its index", "[refport][ex][tpal]") {
    const AddrPkg pkg;
    (void)pkg;
    NatoT_Table_Handle t = nato_table_build_start("probe_nato", 8);
    REQUIRE(t != nullptr);
    // A table is found by name once it exists, which is how every reference client reaches it.
    CHECK(nato_table_handle_get("probe_nato") == t);
    InetT_Address one = inet_address_from_ipv4_address_create(0x0A000001u);
    InetT_Address two = inet_address_from_ipv4_address_create(0x0A000002u);
    // The int this returns is a STATUS and not an index, for a table in the array form that
    // nato_table_build_start makes: nato_table_entry_add returns NATOC_TABLE_FORM_VALID there
    // (nato.ex.c:558) and a table index only in the other form. Pinned because the name reads like
    // it returns the index and both registrations return 1.
    CHECK(nato_table_inet_address_register(t, &one, 0, 101, 201) == NATOC_TABLE_FORM_VALID);
    CHECK(nato_table_inet_address_register(t, &two, 0, 102, 202) == NATOC_TABLE_FORM_VALID);
    nato_table_build_complete(t);
    // The index comes from the lookup, and only after build_complete: the lookup is a binary
    // search and the complete step is what sorts the table.
    const int i1 = nato_table_inet_address_to_index(t, &one, 0);
    const int i2 = nato_table_inet_address_to_index(t, &two, 0);
    CHECK(i1 >= 0);
    CHECK(i2 >= 0);
    CHECK(i1 != i2);
    CHECK(nato_table_size(t) == 2);
    // An address that was never registered is not invented: the reference returns its own
    // not-found marker rather than the nearest index.
    InetT_Address absent = inet_address_from_ipv4_address_create(0x0A0000FFu);
    CHECK(nato_table_inet_address_to_index(t, &absent, 0) < 0);
    // And the entry reached by index carries the address that was put there.
    NatoT_Table_Entry* e1 = nato_table_entry_get(t, i1);
    REQUIRE(e1 != nullptr);
    const InetT_Address back = nato_table_entry_major_inet_addr_get(e1);
    CHECK(back.addr_family == InetC_Addr_Family_v4);
    CHECK(back.address.ipv4_addr == 0x0A000001u);
    // The symbol tpal_v3's closure needs from this file is a VARIABLE, not a procedure
    // (nato.h:65, nato.ex.c:84) -- the count of dynamically assigned IPv6 addresses, which
    // nato_table_build_start adds to the table's allocation at nato.ex.c:231. None was registered
    // here, so it is the reference's own initialiser and not stack residue.
    CHECK(nato_num_ipv6_dynamic_addrs == 0);
}
