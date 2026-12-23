// Structure fields (finding K6): a block a model owns through the copy and deallocation procedures
// it hands the setter. What the reference's kernel does with them, kernel_include/pk_prim_prototypes.h
// :188-191 and :291-294, and what this asserts: op_pk_copy calls the copy procedure and the copy
// holds its own block; destroying a packet calls the deallocation procedure once for the block it
// alone holds; a write through op_pk_fd_access_ptr reaches only the packet it was made on; a get
// hands the block to the caller and strips the field.
#include <catch2/catch_test_macros.hpp>
#include <cstdlib>
#include <cstring>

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
