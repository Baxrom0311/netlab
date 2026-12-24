// Structure fields (finding K6): a block a model owns through the copy and deallocation procedures
// it hands the setter. What the reference's kernel does with them, kernel_include/pk_prim_prototypes.h
// :188-191 and :291-294, and what this asserts: op_pk_copy calls the copy procedure and the copy
// holds its own block; destroying a packet calls the deallocation procedure once for the block it
// alone holds; a write through op_pk_fd_access_ptr reaches only the packet it was made on; a get
// hands the block to the caller and strips the field.
#include <catch2/catch_test_macros.hpp>
#include <compare>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#include "testnet.hpp"

using namespace netlab;
using namespace netlab::process;
using namespace netlab::process::kp;
using namespace netlab::process::testing;

namespace {

struct Header {
    int retry = 0;
    int seq = 0;
};
int g_copies = 0;
int g_frees = 0;
void* copy_header(void* org, std::size_t size) {
    ++g_copies;
    void* p = std::malloc(size);
    std::memcpy(p, org, size);
    return p;
}
void free_header(void* p) {
    ++g_frees;
    std::free(p);
}
packet::StructRef header(int seq) {
    auto* h = static_cast<Header*>(std::malloc(sizeof(Header)));
    h->retry = 0;
    h->seq = seq;
    packet::StructRef r;
    r.copy = &copy_header;
    r.dealloc = &free_header;
    r.alloc_size = sizeof(Header);
    r.block = packet::StructRef::adopt(h, &free_header);
    return r;
}

}  // namespace

TEST_CASE("K6 a structure field is copied by op_pk_copy, written privately and freed once", "[k6][kp]") {
    g_copies = g_frees = 0;
    Network net({.seed = 1});
    auto a = add_scripted(net, "a");
    packet::FormatDef fd;
    fd.name = "wlan_like";
    fd.fields = {packet::FieldDef::structure("Data Header", 240), packet::FieldDef::int_("Accept", 1)};
    REQUIRE(net.formats().add(fd));
    (void)add_proc(net, "n", "a", "a");
    bool ran = false;
    a->on_init = [&](Process&) {
        ran = true;
        auto pk = op_pk_create_fmt("wlan_like");
        REQUIRE(pk);
        CHECK(pk->size_bits() == 241);  // charged its declared size
        REQUIRE(op_pk_nfd_set_struct(*pk, "Data Header", header(7)).has_value());
        CHECK(*op_pk_nfd_is_set(*pk, "Data Header"));
        // A scalar setter on it is refused; the field is a structure.
        CHECK(!op_pk_nfd_set_int32(*pk, "Data Header", 1).has_value());
        auto* h = static_cast<Header*>(*op_pk_nfd_access_struct(*pk, "Data Header", false));
        CHECK(h->seq == 7);

        // op_pk_copy: the copy procedure runs once and the copy's block is its own.
        auto cp = op_pk_copy(*pk);
        REQUIRE(cp);
        CHECK(g_copies == 1);
        auto* hc = static_cast<Header*>(*op_pk_fd_access_struct(*cp, 0, true));
        CHECK(hc != h);
        hc->retry = 1;
        CHECK(h->retry == 0);

        // A copy-on-write copy of the handle shares the block; a write access gives the written
        // packet its own first, so the other never sees it.
        packet::Packet same = *pk;
        auto* hw = static_cast<Header*>(*op_pk_fd_access_struct(same, 0, true));
        CHECK(g_copies == 2);
        hw->retry = 5;
        CHECK(static_cast<const Header*>(*op_pk_fd_access_struct(*pk, 0, false))->retry == 0);

        // A get hands the block over: the field is stripped, and freeing is the caller's.
        auto got = op_pk_fd_get_struct(*cp, 0);
        REQUIRE(got);
        CHECK(static_cast<Header*>(*got)->retry == 1);
        CHECK(!*op_pk_nfd_is_set(*cp, "Data Header"));
        CHECK(op_pk_fd_access_struct(*cp, 0, false).error() == KpError::NotFound);
        const int frees_before = g_frees;
        (void)op_pk_destroy(*cp);
        CHECK(g_frees == frees_before);  // the handed-over block is not the packet's to free
        free_header(*got);

        // A numbered structure field, charged the size the setter gives it.
        auto bare = op_pk_create(0);
        REQUIRE(bare);
        REQUIRE(op_pk_fd_set_struct(*bare, 500, header(9), 0).has_value());
        CHECK(bare->size_bits() == 0);
        CHECK(static_cast<Header*>(*op_pk_fd_access_struct(*bare, 500, false))->seq == 9);
        // Not serializable, as a nested packet is not.
        CHECK(!pk->to_bytes().has_value());
        (void)op_pk_destroy(*bare);
        (void)op_pk_destroy(same);
        (void)op_pk_destroy(*pk);
    };
    REQUIRE(net.run_until(SimTime::from_seconds(1)).has_value());
    CHECK(ran);
    CHECK(net.errors().empty());
    // Every block made was freed exactly once: three headers set (7, the copy of 7 made at the
    // write, 9) plus the op_pk_copy one handed over and freed by hand.
    CHECK(g_copies == 2);
    CHECK(g_frees == 4);
}

TEST_CASE("K6 a structure in an encapsulated packet is deep-copied with its outer packet", "[k6][kp]") {
    g_copies = g_frees = 0;
    Network net({.seed = 1});
    auto a = add_scripted(net, "a");
    packet::FormatDef fd;
    fd.name = "inner_s";
    fd.fields = {packet::FieldDef::structure("hdr", 0)};
    REQUIRE(net.formats().add(fd));
    (void)add_proc(net, "n", "a", "a");
    a->on_init = [&](Process&) {
        auto in = op_pk_create_fmt("inner_s");
        REQUIRE(in);
        REQUIRE(op_pk_nfd_set_struct(*in, "hdr", header(3)).has_value());
        auto out = op_pk_create(64);
        REQUIRE(out);
        REQUIRE(op_pk_encap(*out, std::move(*in)).has_value());
        auto cp = op_pk_copy(*out);
        REQUIRE(cp);
        CHECK(g_copies == 1);
        (void)op_pk_destroy(*cp);
        (void)op_pk_destroy(*out);
    };
    REQUIRE(net.run_until(SimTime::from_seconds(1)).has_value());
    CHECK(net.errors().empty());
    CHECK(g_frees == 2);
}

namespace {
// The shape of SSCOP's STAT and USTAT parameters (ref/include/ams_sscop_defs.h:171-236): a block
// that holds a list of its own, copied and freed by the model's procedures, which copy and free
// the list too (ams_sscop_sup_pdu_params_copy / _destroy).
struct WithList {
    int n = 0;
    int* elems = nullptr;
};
int g_list_allocs = 0;
int g_list_frees = 0;
int g_block_frees = 0;
int* list_of(int n) {
    ++g_list_allocs;
    auto* e = static_cast<int*>(std::malloc(sizeof(int) * static_cast<std::size_t>(n)));
    for (int i = 0; i < n; ++i) e[i] = 100 + i;
    return e;
}
void* copy_with_list(void* org, std::size_t size) {
    ++g_copies;
    auto* from = static_cast<WithList*>(org);
    auto* to = static_cast<WithList*>(std::malloc(size));
    to->n = from->n;
    to->elems = list_of(from->n);
    std::memcpy(to->elems, from->elems, sizeof(int) * static_cast<std::size_t>(from->n));
    return to;
}
void free_with_list(void* p) {
    auto* b = static_cast<WithList*>(p);
    ++g_list_frees;
    std::free(b->elems);
    ++g_block_frees;
    std::free(b);
}
packet::StructRef with_list(int n) {
    auto* b = static_cast<WithList*>(std::malloc(sizeof(WithList)));
    b->n = n;
    b->elems = list_of(n);
    packet::StructRef r;
    r.copy = &copy_with_list;
    r.dealloc = &free_with_list;
    r.alloc_size = sizeof(WithList);
    r.block = packet::StructRef::adopt(b, &free_with_list);
    return r;
}
packet::FormatDef sscop_like() {
    // atm/ams_sscop_pdu.pk.m: `Information` packet, inherited, unset; `PDU Parameters` structure,
    // 56 bits, unset; `PDU Type` integer, 8 bits, 0, set.
    packet::FormatDef fd;
    fd.name = "sscop_like";
    fd.fields = {packet::FieldDef::packet("Information"), packet::FieldDef::structure("PDU Parameters", 56),
                 packet::FieldDef::int_("PDU Type", 8, 0)};
    fd.unset_fields_are_free = true;
    return fd;
}
}  // namespace

TEST_CASE("K6 a declared structure field is charged the size its packet sets, and a copy keeps it",
          "[k6][kp][size]") {
    g_copies = g_list_allocs = g_list_frees = g_block_frees = 0;
    Network net({.seed = 1});
    auto a = add_scripted(net, "a");
    REQUIRE(net.formats().add(sscop_like()));
    packet::FormatDef plain;
    plain.name = "plain_two";
    plain.fields = {packet::FieldDef::int_("a", 8, 0), packet::FieldDef::int_("b", 8, 0)};
    REQUIRE(net.formats().add(plain));
    (void)add_proc(net, "n", "a", "a");
    bool ran = false;
    a->on_init = [&](Process&) {
        ran = true;
        auto pk = op_pk_create_fmt("sscop_like");
        REQUIRE(pk);
        CHECK(pk->size_bits() == 8);  // only `PDU Type` is set
        REQUIRE(op_pk_nfd_set_struct(*pk, "PDU Parameters", with_list(3)).has_value());
        CHECK(pk->size_bits() == 64);  // and now the structure, at its declared 56
        // SSCOP's BGAK: N(MR) and four bytes, so 8 bytes = 64 bits (AMSC_SSCOP_BGAK_PDU_PARAMS_FD_SIZE).
        REQUIRE(op_pk_nfd_size_set(*pk, "PDU Parameters", 64).has_value());
        CHECK(*op_pk_nfd_size(*pk, "PDU Parameters") == 64);
        CHECK(*op_pk_fd_size(*pk, 1) == 64);
        CHECK(pk->size_bits() == 72);

        // op_pk_copy: the model's copy procedure runs once, the copy holds its own block and its
        // own list, and it weighs what the original weighs.
        auto cp = op_pk_copy(*pk);
        REQUIRE(cp);
        CHECK(g_copies == 1);
        CHECK(g_list_allocs == 2);
        CHECK(cp->size_bits() == 72);
        auto* orig = static_cast<WithList*>(*op_pk_nfd_access_struct(*pk, "PDU Parameters", false));
        auto* copy = static_cast<WithList*>(*op_pk_nfd_access_struct(*cp, "PDU Parameters", false));
        CHECK(orig != copy);
        CHECK(orig->elems != copy->elems);
        CHECK(copy->elems[2] == 102);

        // Each packet's size is its own: resizing the copy leaves the original as it was.
        REQUIRE(op_pk_fd_size_set(*cp, 1, 136).has_value());
        CHECK(cp->size_bits() == 144);
        CHECK(pk->size_bits() == 72);

        // The resized width is the one a value is held to, for an integer as for any field.
        auto two = op_pk_create_fmt("plain_two");
        REQUIRE(two);
        CHECK(two->to_bytes().has_value());
        CHECK(!op_pk_nfd_set_int32(*two, "b", 300).has_value());  // 300 is not an 8-bit value
        REQUIRE(op_pk_nfd_size_set(*two, "b", 16).has_value());
        CHECK(op_pk_nfd_set_int32(*two, "b", 300).has_value());
        CHECK(two->size_bits() == 24);
        // and the format's bit layout is no longer the packet's, so it is not serialized.
        CHECK(!two->to_bytes().has_value());
        // A field the format does not declare and the packet does not carry has no size to set.
        CHECK(op_pk_fd_size_set(*two, 7, 8).error() == KpError::NotFound);
        CHECK(op_pk_nfd_size_set(*two, "c", 8).error() == KpError::NotFound);

        (void)op_pk_destroy(*two);
        (void)op_pk_destroy(*cp);
        (void)op_pk_destroy(*pk);
    };
    REQUIRE(net.run_until(SimTime::from_seconds(1)).has_value());
    CHECK(ran);
    CHECK(net.errors().empty());
    // Every block and every list is freed exactly once, by the model's procedure: under
    // AddressSanitizer a second free or a lost one ends this binary.
    CHECK(g_block_frees == 2);
    CHECK(g_list_frees == 2);
    CHECK(g_list_allocs == 2);
}

TEST_CASE("K6 a structure field's block decides no order and appears in no output", "[k6][kp][determinism]") {
    // Nothing can sort by it: a StructRef has equality by the block's identity and no ordering.
    static_assert(std::equality_comparable<packet::StructRef>);
    static_assert(!std::totally_ordered<packet::StructRef>);
    static_assert(!std::three_way_comparable<packet::StructRef>);

    // And nothing prints it: the same run with its blocks at other addresses logs the same lines,
    // none of which holds a block's address.
    const auto run = [](std::size_t pad) {
        std::vector<std::string> logs;
        std::vector<std::uintptr_t> blocks;
        Network net({.seed = 1});
        auto a = add_scripted(net, "a");
        REQUIRE(net.formats().add(sscop_like()));
        (void)add_proc(net, "n", "a", "a");
        a->on_init = [&](Process&) {
            void* shift = std::malloc(pad);  // moves every later block
            for (int i = 0; i < 3; ++i) {
                auto pk = op_pk_create_fmt("sscop_like");
                REQUIRE(pk);
                REQUIRE(op_pk_nfd_set_struct(*pk, "PDU Parameters", with_list(i + 1)).has_value());
                REQUIRE(op_pk_nfd_size_set(*pk, "PDU Parameters", static_cast<unsigned>(32 * (i + 1))).has_value());
                blocks.push_back(reinterpret_cast<std::uintptr_t>(*op_pk_nfd_access_struct(*pk, "PDU Parameters", false)));
                auto cp = op_pk_copy(*pk);
                REQUIRE(cp);
                REQUIRE(op_pk_print(*pk).has_value());
                REQUIRE(op_pk_print(*cp).has_value());
                (void)op_pk_destroy(*cp);
                (void)op_pk_destroy(*pk);
            }
            std::free(shift);
        };
        REQUIRE(net.run_until(SimTime::from_seconds(1)).has_value());
        CHECK(net.errors().empty());
        logs = net.logs();
        return std::pair{logs, blocks};
    };
    const auto [logs_a, blocks_a] = run(16);
    const auto [logs_b, blocks_b] = run(4096);
    REQUIRE(logs_a.size() == 6);
    CHECK(logs_a == logs_b);
    CHECK(blocks_a != blocks_b);
    for (const auto& line : logs_a) {
        INFO(line);
        CHECK(line.find("size=") != std::string::npos);
        for (const std::uintptr_t b : blocks_a) {
            char hex[32];
            std::snprintf(hex, sizeof hex, "%zx", static_cast<std::size_t>(b));
            CHECK(line.find(hex) == std::string::npos);
            CHECK(line.find(std::to_string(b)) == std::string::npos);
        }
    }
}
