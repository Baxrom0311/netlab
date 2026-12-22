// utilities/oms/oms_ptree.ex.c -- the reference's path-compressed PATRICIA tree, the structure its
// IP routing tables do longest-prefix matching in. One of the twelve support files that sit in
// every remaining model's link closure (sim/docs/node-models.md section 2a).
//
// PROVENANCE: ours. Nothing here is copied from the reference. The expected values are not read
// off the implementation: longest-prefix matching has one right answer for a given set of
// prefixes, and that answer is what each line states. Line numbers cite ref/src/oms_ptree.ex.c
// (a few more than the reference's own -- four in this file -- for the provenance header).
//
// What is NOT driven here: oms_ptree_print and oms_ptree_values_print, which write to standard
// output and whose one finding is recorded rather than tested (K61: :2753 prints half of a
// pointer on this host); and oms_ptree_verify, which the file compiles out under its own
// `#define NDEBUG` (:22, :200).

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <set>
#include <string>
#include <utility>
#include <vector>

extern "C" {
#include "opnet.h"
#include "oms_ptree.h"
}

TEST_CASE("prg_mem_copy copies from its first argument to its second", "[refport][ex][ptree][memcopy]") {
    // Kernel prg_mem_funcs.h:71: prg_mem_copy (void * from_ptr, void * to_ptr, size_t size). The
    // shim had it the other way round until this file's tree showed it (finding K65).
    char from[4] = {'a', 'b', 'c', 0};
    char to[4] = {'x', 'y', 'z', 0};
    prg_mem_copy(from, to, 4);
    CHECK(std::string(to) == "abc");
    CHECK(std::string(from) == "abc");
}

namespace {

// An address is an array of 32-bit values compared most significant bit first (:160,
// oms_ptree_addr_bit_get), so an IPv4 address is one host-order word.
constexpr std::uint32_t ip(unsigned a, unsigned b, unsigned c, unsigned d) {
    return (a << 24) | (b << 16) | (c << 8) | d;
}

int tag[8] = {0, 1, 2, 3, 4, 5, 6, 7};  // source objects: the tree stores the pointer, nothing else

OmsT_Ptree_Entry* add(OmsT_Ptree* t, std::uint32_t addr, int len, int which, int options = 0,
                      OmsT_Ptree_Entry** old = nullptr) {
    OmsT_Ptree_Entry* scratch = nullptr;
    return oms_ptree_entry_add(t, &addr, len, &tag[which], options, old ? old : &scratch);
}

int lookup(OmsT_Ptree* t, std::uint32_t addr) {
    OmsT_Ptree_Entry* e = oms_ptree_address_lookup(t, &addr);
    return e == nullptr ? -1 : *static_cast<int*>(oms_ptree_entry_src_obj_get(e));
}

int freed = 0;
void count_free(void* /*src*/, void* state) { ++*static_cast<int*>(state); }

OmsT_Ptree* five_prefixes() {
    OmsT_Ptree* t = oms_ptree_create(32);
    // Deliberately not in order of length: the tree has to split and re-hang nodes.
    add(t, ip(10, 1, 2, 0), 24, 3);
    add(t, ip(10, 0, 0, 0), 8, 1);
    add(t, ip(192, 168, 0, 0), 16, 4);
    add(t, ip(10, 1, 0, 0), 16, 2);
    add(t, ip(0, 0, 0, 0), 0, 0);
    return t;
}

}  // namespace

TEST_CASE("oms_ptree: a lookup returns the longest prefix that covers the address", "[refport][ex][ptree]") {
    OmsT_Ptree* t = five_prefixes();
    CHECK(oms_ptree_size(t) == 5);

    CHECK(lookup(t, ip(10, 1, 2, 3)) == 3);       // /24 beats /16, /8 and the default
    CHECK(lookup(t, ip(10, 1, 2, 255)) == 3);
    CHECK(lookup(t, ip(10, 1, 3, 3)) == 2);       // leaves the /24: the /16
    CHECK(lookup(t, ip(10, 2, 0, 0)) == 1);       // leaves the /16: the /8
    CHECK(lookup(t, ip(11, 0, 0, 0)) == 0);       // nothing but the default
    CHECK(lookup(t, ip(192, 168, 5, 5)) == 4);
    CHECK(lookup(t, ip(192, 169, 0, 0)) == 0);    // one bit past the /16
    CHECK(lookup(t, ip(255, 255, 255, 255)) == 0);

    oms_ptree_destroy(t, count_free, &freed);
}

TEST_CASE("oms_ptree: without a default route an uncovered address finds nothing", "[refport][ex][ptree]") {
    OmsT_Ptree* t = oms_ptree_create(32);
    add(t, ip(10, 0, 0, 0), 8, 1);
    add(t, ip(10, 1, 0, 0), 16, 2);
    CHECK(lookup(t, ip(10, 1, 9, 9)) == 2);
    CHECK(lookup(t, ip(10, 9, 9, 9)) == 1);
    CHECK(lookup(t, ip(11, 0, 0, 0)) == -1);
    CHECK(lookup(t, ip(9, 255, 255, 255)) == -1);
    oms_ptree_destroy(t, count_free, &freed);
}

TEST_CASE("oms_ptree: an entry exists for its exact prefix and length only", "[refport][ex][ptree]") {
    OmsT_Ptree* t = five_prefixes();
    const auto exists = [&](std::uint32_t a, int len) {
        OmsT_Ptree_Entry_Index i = oms_ptree_entry_exists(t, &a, len);
        if (i == OMSC_PTREE_ENTRY_INDEX_INVALID) return -1;
        OmsT_Ptree_Entry* e = oms_ptree_entry_access_by_index(t, i);
        const int which = *static_cast<int*>(oms_ptree_entry_src_obj_get(e));
        // The index is the caller's to release (:2316-2372 allocates one per successful call).
        oms_ptree_entry_index_destroy(i);
        return which;
    };
    CHECK(exists(ip(10, 1, 0, 0), 16) == 2);
    CHECK(exists(ip(10, 1, 0, 0), 17) == -1);   // same bits, another length
    CHECK(exists(ip(10, 1, 0, 0), 15) == -1);
    CHECK(exists(ip(10, 0, 0, 0), 8) == 1);
    CHECK(exists(ip(0, 0, 0, 0), 0) == 0);
    CHECK(exists(ip(10, 1, 2, 0), 24) == 3);
    CHECK(exists(ip(10, 1, 3, 0), 24) == -1);   // covered by the /16, but not an entry
    oms_ptree_destroy(t, count_free, &freed);
}

TEST_CASE("oms_ptree: an entry reports the address, length and source object it was added with",
          "[refport][ex][ptree]") {
    OmsT_Ptree* t = oms_ptree_create(32);
    OmsT_Ptree_Entry* e = add(t, ip(172, 16, 0, 0), 12, 5);
    REQUIRE(e != nullptr);
    CHECK(*static_cast<const std::uint32_t*>(oms_ptree_entry_address_get(e)) == ip(172, 16, 0, 0));
    CHECK(oms_ptree_entry_prefix_len_get(e) == 12);
    CHECK(oms_ptree_entry_src_obj_get(e) == &tag[5]);
    oms_ptree_entry_src_obj_set(e, &tag[6]);
    CHECK(lookup(t, ip(172, 31, 255, 255)) == 6);   // the last address of the /12
    CHECK(lookup(t, ip(172, 32, 0, 0)) == -1);      // the first one past it
    oms_ptree_destroy(t, count_free, &freed);
}

TEST_CASE("oms_ptree: adding a prefix twice replaces it, or keeps it when asked to", "[refport][ex][ptree]") {
    OmsT_Ptree* t = five_prefixes();

    // :588-600 -- a prefix that is already there is not added a second time. The entry that is
    // in the tree comes back through the last argument, STILL IN THE TREE (it is not the
    // caller's to free), and unless KEEP_ROUTE was asked for its source object is replaced in
    // place (:595-598).
    OmsT_Ptree_Entry* old = nullptr;
    OmsT_Ptree_Entry* again = add(t, ip(10, 1, 0, 0), 16, 6, 0, &old);
    REQUIRE(old != nullptr);
    CHECK(again == old);
    CHECK(oms_ptree_entry_src_obj_get(old) == &tag[6]);
    CHECK(lookup(t, ip(10, 1, 3, 3)) == 6);
    CHECK(oms_ptree_size(t) == 5);                  // :1922 -- counted only when nothing was there

    old = nullptr;
    again = add(t, ip(10, 1, 0, 0), 16, 7, OMSC_PTREE_ADD_KEEP_ROUTE, &old);
    REQUIRE(old != nullptr);
    CHECK(again == old);
    CHECK(oms_ptree_entry_src_obj_get(old) == &tag[6]);   // kept
    CHECK(lookup(t, ip(10, 1, 3, 3)) == 6);
    CHECK(oms_ptree_size(t) == 5);

    oms_ptree_destroy(t, count_free, &freed);
}

TEST_CASE("oms_ptree: removing a prefix uncovers the next longest", "[refport][ex][ptree]") {
    OmsT_Ptree* t = five_prefixes();
    std::uint32_t a = ip(10, 1, 2, 0);
    OmsT_Ptree_Entry* gone = oms_ptree_entry_remove(t, &a, 24);
    REQUIRE(gone != nullptr);
    CHECK(oms_ptree_entry_src_obj_get(gone) == &tag[3]);
    int n = 0;
    oms_ptree_entry_destroy(gone, count_free, &n);   // :2381-2382: the caller frees it
    CHECK(oms_ptree_size(t) == 4);
    CHECK(lookup(t, ip(10, 1, 2, 3)) == 2);

    // Removing what is not there returns NIL and changes nothing (:2380).
    CHECK(oms_ptree_entry_remove(t, &a, 24) == nullptr);
    a = ip(10, 1, 0, 0);
    CHECK(oms_ptree_entry_remove(t, &a, 17) == nullptr);
    CHECK(oms_ptree_size(t) == 4);

    // An interior prefix: its more specific neighbours are gone already, the /8 takes over.
    gone = oms_ptree_entry_remove(t, &a, 16);
    REQUIRE(gone != nullptr);
    oms_ptree_entry_destroy(gone, count_free, &n);
    CHECK(lookup(t, ip(10, 1, 2, 3)) == 1);
    CHECK(oms_ptree_size(t) == 3);

    a = ip(0, 0, 0, 0);
    gone = oms_ptree_entry_remove(t, &a, 0);
    REQUIRE(gone != nullptr);
    oms_ptree_entry_destroy(gone, count_free, &n);
    CHECK(lookup(t, ip(11, 0, 0, 0)) == -1);
    CHECK(lookup(t, ip(10, 200, 0, 0)) == 1);
    CHECK(n == 3);
    oms_ptree_destroy(t, count_free, &freed);
}

TEST_CASE("oms_ptree: positional access visits every entry exactly once", "[refport][ex][ptree]") {
    OmsT_Ptree* t = five_prefixes();
    std::multiset<std::pair<std::uint32_t, int>> seen;
    for (int i = 0; i < oms_ptree_size(t); ++i) {
        OmsT_Ptree_Entry* e = oms_ptree_entry_access(t, i);
        REQUIRE(e != nullptr);
        seen.emplace(*static_cast<const std::uint32_t*>(oms_ptree_entry_address_get(e)),
                     oms_ptree_entry_prefix_len_get(e));
    }
    // :2488-2500 -- position -1 releases the cursor the walk kept.
    (void)oms_ptree_entry_access(t, -1);
    const std::multiset<std::pair<std::uint32_t, int>> want{
        {ip(0, 0, 0, 0), 0}, {ip(10, 0, 0, 0), 8}, {ip(10, 1, 0, 0), 16}, {ip(10, 1, 2, 0), 24}, {ip(192, 168, 0, 0), 16}};
    CHECK(seen == want);
    oms_ptree_destroy(t, count_free, &freed);
}

TEST_CASE("oms_ptree: clear and destroy hand every source object to the caller's procedure once",
          "[refport][ex][ptree]") {
    OmsT_Ptree* t = five_prefixes();
    int n = 0;
    oms_ptree_clear(t, count_free, &n);
    CHECK(n == 5);
    CHECK(oms_ptree_size(t) == 0);
    CHECK(lookup(t, ip(10, 1, 2, 3)) == -1);

    // The tree is usable after a clear.
    add(t, ip(10, 0, 0, 0), 8, 1);
    CHECK(lookup(t, ip(10, 1, 2, 3)) == 1);
    n = 0;
    oms_ptree_destroy(t, count_free, &n);
    CHECK(n == 1);
}

TEST_CASE("oms_ptree: 128-bit addresses match across the 32-bit words they are made of", "[refport][ex][ptree]") {
    OmsT_Ptree* t = oms_ptree_create(128);
    std::uint32_t p48[4] = {0x20010db8u, 0x00010000u, 0, 0};    // 2001:db8:1::/48
    std::uint32_t p32[4] = {0x20010db8u, 0, 0, 0};              // 2001:db8::/32
    std::uint32_t p64[4] = {0x20010db8u, 0x00010002u, 0, 0};    // 2001:db8:1:2::/64
    OmsT_Ptree_Entry* scratch = nullptr;
    oms_ptree_entry_add(t, p48, 48, &tag[2], 0, &scratch);
    oms_ptree_entry_add(t, p32, 32, &tag[1], 0, &scratch);
    oms_ptree_entry_add(t, p64, 64, &tag[3], 0, &scratch);
    CHECK(oms_ptree_size(t) == 3);

    const auto find = [&](std::uint32_t w0, std::uint32_t w1, std::uint32_t w2, std::uint32_t w3) {
        std::uint32_t a[4] = {w0, w1, w2, w3};
        OmsT_Ptree_Entry* e = oms_ptree_address_lookup(t, a);
        return e == nullptr ? -1 : *static_cast<int*>(oms_ptree_entry_src_obj_get(e));
    };
    CHECK(find(0x20010db8u, 0x00010002u, 0xdeadbeefu, 1) == 3);   // inside the /64
    CHECK(find(0x20010db8u, 0x00010003u, 0, 1) == 2);             // the /48, not the /64
    CHECK(find(0x20010db8u, 0x00020000u, 0, 1) == 1);             // the /32 only
    CHECK(find(0x20010db9u, 0, 0, 1) == -1);                      // differs in the first word's last bit
    int n = 0;
    oms_ptree_destroy(t, count_free, &n);
    CHECK(n == 3);
}
