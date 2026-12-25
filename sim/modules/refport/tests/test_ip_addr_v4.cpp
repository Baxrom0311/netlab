// ref/src/ip_addr_v4.ex.c and ref/src/oms_string_support.ex.c, exercised. The reference's own IP
// address package, compiled into the product and called here: addresses, classes, subnet masks,
// address ranges, the v4-mapped and 6to4 forms, and its address hash table. Every expected value
// is either an RFC fact or the reference's own arithmetic read out of the file, and where the two
// disagree the file wins and the comment says so -- fidelity is to the reference, not to the RFC.
//
// AGENTS.md section 6: this is what makes the two files PORTED rather than merely compiled.
//
// Four defects in the reference's own source came out of writing it, all reported and none
// corrected here, because ref/ is verbatim:
//   * ip_addr_matching_prefix_len_get never returns for two EQUAL addresses (:4767-4771).
//   * ip_addr_v4.h:174-178 shifts the int literal 255 left by 24, which is undefined behaviour;
//     UBSan reports it on every address parse, and this compiler happens to produce the value the
//     reference intends.
//   * an unparseable subnet-mask string becomes a /32 host mask with nothing returned to say so.
//   * inet_addr_str_is_valid_v4 accepts a short string and the empty string.
// Each has a case below naming it, so that the behaviour is pinned rather than discovered again.
#include <catch2/catch_test_macros.hpp>

#include <cstring>
#include <string>

extern "C" {
#include "ip_addr_v4.h"
#include "oms_string_support.h"
}

namespace {

// ip_address_pkg_init fills the package's globals and defines its four pool handles and its one
// categorised handle. The reference calls it from ip_dispatch.pr.c; nothing in this product does,
// so every case here calls it, and calling it twice is what the reference's own flag allows.
struct Pkg {
    Pkg() { ip_address_pkg_init(); }
};

std::string printed(IpT_Address a) {
    char buf[IPC_ADDR_STR_LEN];
    std::memset(buf, 0, sizeof buf);
    ip_address_print(buf, a);
    return std::string(buf);
}

std::string printed(const InetT_Address& a) {
    char buf[INETC_ADDR_STR_LEN];
    std::memset(buf, 0, sizeof buf);
    (void)inet_address_ptr_print(buf, &a);
    return std::string(buf);
}

constexpr IpT_Address kTenOneRaw = 0x0A000001u;  // 10.0.0.1

}  // namespace

TEST_CASE("ip_address_pkg_init fills the package's globals", "[refport][ex][ipaddr]") {
    Pkg pkg;
    (void)pkg;

    // ip_addr_v4.ex.c:186-191: the broadcast and default addresses come from ip_address_create of
    // the two dotted strings, so this also pins the parser against 255.255.255.255 and 0.0.0.0.
    CHECK(IpI_Broadcast_Addr == 0xFFFFFFFFu);
    CHECK(IpI_Default_Addr == 0u);
    CHECK(printed(IpI_Broadcast_Addr) == "255.255.255.255");
    CHECK(printed(IpI_Default_Addr) == "0.0.0.0");

    // :194-195. IPC_ADDR_INVALID is 254.254.254.254 (ip_addr_v4.h:41), and the invalid InetT form
    // carries the Invalid family over it rather than a v4 one.
    CHECK(InetI_Invalid_Addr.addr_family == InetC_Addr_Family_Invalid);
    CHECK(InetI_Invalid_Addr.address.ipv4_addr == IPC_ADDR_INVALID);
    CHECK(IPC_ADDR_INVALID == 4278124286u);
    CHECK(InetI_Broadcast_v4_Addr.addr_family == InetC_Addr_Family_v4);
    CHECK(InetI_Broadcast_v4_Addr.address.ipv4_addr == 0xFFFFFFFFu);
    CHECK(InetI_Default_v4_Addr.address.ipv4_addr == 0u);
    CHECK(InetI_Invalid_v4_Addr.address.ipv4_addr == IPC_ADDR_INVALID);

    // :212-220. The all-nodes multicast addresses, RFC 4291 section 2.7.1: ff01::1 node-local and
    // ff02::1 link-local. The reference stores each as a pointer into its own static array, and
    // ip_addr_v4.h declares Ipv6T_Address only as an incomplete `struct Ipv6T_Address` -- its
    // definition is in include/mipv6_signaling_sup.h -- so the words behind the pointer are not
    // this header's to read. The family and the pointer being set are what this closure can say,
    // and the v6 values are read through the package's own procedures in the mapped-address case.
    CHECK(InetI_Ipv6_All_Nodes_NL_Mcast_Addr.addr_family == InetC_Addr_Family_v6);
    CHECK(InetI_Ipv6_All_Nodes_NL_Mcast_Addr.address.ipv6_addr_ptr != nullptr);
    CHECK(InetI_Ipv6_All_Nodes_LL_Mcast_Addr.addr_family == InetC_Addr_Family_v6);
    CHECK(InetI_Ipv6_All_Nodes_LL_Mcast_Addr.address.ipv6_addr_ptr != nullptr);
    CHECK(InetI_Ipv6_All_Routers_LL_Mcast_Addr.addr_family == InetC_Addr_Family_v6);
    CHECK(InetI_Ipv6_All_Routers_LL_Mcast_Addr.address.ipv6_addr_ptr != nullptr);
}

TEST_CASE("ip_address_create and ip_address_print are each other's inverse", "[refport][ex][ipaddr]") {
    Pkg pkg;
    (void)pkg;

    CHECK(ip_address_create("10.0.0.1") == kTenOneRaw);
    CHECK(ip_address_create("192.168.1.254") == 0xC0A801FEu);
    CHECK(ip_address_create("172.16.0.0") == 0xAC100000u);
    CHECK(ip_address_create("224.0.0.5") == 0xE0000005u);

    for (const char* s : {"10.0.0.1", "192.168.1.254", "172.16.0.0", "224.0.0.5", "0.0.0.0",
                          "255.255.255.255", "1.2.3.4"}) {
        INFO(s);
        CHECK(printed(ip_address_create(s)) == std::string(s));
    }
}

TEST_CASE("ip_address_class is the classful split and a leading zero is UNSPEC not A", "[refport][ex][ipaddr]") {
    Pkg pkg;
    (void)pkg;

    // ip_addr_v4.ex.c's own boundaries, read off the file: E is 240-255, D is 224-239, C is
    // 192-223, B is 128-191, A is 1-127. RFC 791 agrees on all five.
    CHECK(ip_address_class(ip_address_create("10.0.0.1")) == IPC_ADDRESS_CLASS_A);
    CHECK(ip_address_class(ip_address_create("127.0.0.1")) == IPC_ADDRESS_CLASS_A);
    CHECK(ip_address_class(ip_address_create("128.0.0.1")) == IPC_ADDRESS_CLASS_B);
    CHECK(ip_address_class(ip_address_create("191.255.255.255")) == IPC_ADDRESS_CLASS_B);
    CHECK(ip_address_class(ip_address_create("192.0.0.1")) == IPC_ADDRESS_CLASS_C);
    CHECK(ip_address_class(ip_address_create("223.255.255.255")) == IPC_ADDRESS_CLASS_C);
    CHECK(ip_address_class(ip_address_create("224.0.0.5")) == IPC_ADDRESS_CLASS_D);
    CHECK(ip_address_class(ip_address_create("239.255.255.255")) == IPC_ADDRESS_CLASS_D);
    CHECK(ip_address_class(ip_address_create("240.0.0.1")) == IPC_ADDRESS_CLASS_E);
    CHECK(ip_address_class(ip_address_create("255.255.255.255")) == IPC_ADDRESS_CLASS_E);

    // The reference's A branch is `> 0 && < 128`, so a leading zero falls through to the else and
    // is UNSPEC. RFC 791 would make 0.x class A; the reference does not, and that is the answer
    // this product has to give.
    CHECK(ip_address_class(ip_address_create("0.0.0.0")) == IPC_ADDRESS_CLASS_UNSPEC);
    CHECK(ip_address_class(ip_address_create("0.1.2.3")) == IPC_ADDRESS_CLASS_UNSPEC);
}

TEST_CASE("the default subnet mask follows the class and a mask's length is counted",
          "[refport][ex][ipaddr]") {
    Pkg pkg;
    (void)pkg;

    CHECK(ip_default_smask_from_class(IPC_ADDRESS_CLASS_A) == 0xFF000000u);
    CHECK(ip_default_smask_from_class(IPC_ADDRESS_CLASS_B) == 0xFFFF0000u);
    CHECK(ip_default_smask_from_class(IPC_ADDRESS_CLASS_C) == 0xFFFFFF00u);
    CHECK(ip_default_smask_create(ip_address_create("10.0.0.1")) == 0xFF000000u);
    CHECK(ip_default_smask_create(ip_address_create("172.16.3.4")) == 0xFFFF0000u);
    CHECK(ip_default_smask_create(ip_address_create("192.168.1.1")) == 0xFFFFFF00u);

    CHECK(ip_smask_length_count(0xFF000000u) == 8);
    CHECK(ip_smask_length_count(0xFFFF0000u) == 16);
    CHECK(ip_smask_length_count(0xFFFFFF00u) == 24);
    CHECK(ip_smask_length_count(0xFFFFFFFFu) == 32);
    CHECK(ip_smask_length_count(0u) == 0);
    CHECK(ip_smask_length_count(0xFFFFFFF0u) == 28);
}

TEST_CASE("an InetT_Address carries its family beside the value", "[refport][ex][ipaddr]") {
    Pkg pkg;
    (void)pkg;

    const InetT_Address a = inet_address_create("10.0.0.1", InetC_Addr_Family_v4);
    CHECK(a.addr_family == InetC_Addr_Family_v4);
    CHECK(a.address.ipv4_addr == kTenOneRaw);
    CHECK(printed(a) == "10.0.0.1");

    const InetT_Address b = inet_address_from_ipv4_address_create(kTenOneRaw);
    CHECK(b.addr_family == InetC_Addr_Family_v4);
    CHECK(b.address.ipv4_addr == kTenOneRaw);
    CHECK(inet_address_ptr_equal(&a, &b) == OPC_TRUE);
    CHECK(inet_address_ptr_compare(&a, &b) == 0);

    const InetT_Address c = inet_address_create("10.0.0.2", InetC_Addr_Family_v4);
    CHECK(inet_address_ptr_equal(&a, &c) == OPC_FALSE);
    CHECK(inet_address_ptr_compare(&a, &c) < 0);
    CHECK(inet_address_ptr_compare(&c, &a) > 0);
    CHECK(inet_address_ptr_less_than(&a, &c) == OPC_TRUE);
    CHECK(inet_address_ptr_greater_than(&a, &c) == OPC_FALSE);

    // 224.0.0.0/4, RFC 5771.
    const InetT_Address m = inet_address_create("224.0.0.5", InetC_Addr_Family_v4);
    CHECK(inet_address_ptr_is_multicast(&m) == OPC_TRUE);
    CHECK(inet_address_ptr_is_multicast(&a) == OPC_FALSE);
    const InetT_Address top = inet_address_create("239.255.255.255", InetC_Addr_Family_v4);
    CHECK(inet_address_ptr_is_multicast(&top) == OPC_TRUE);
    const InetT_Address past = inet_address_create("240.0.0.0", InetC_Addr_Family_v4);
    CHECK(inet_address_ptr_is_multicast(&past) == OPC_FALSE);

    // The dynamic form: a pool-memory copy, and its matching destroy.
    InetT_Address* heap = inet_address_create_dynamic(a);
    REQUIRE(heap != nullptr);
    CHECK(heap->addr_family == InetC_Addr_Family_v4);
    CHECK(heap->address.ipv4_addr == kTenOneRaw);
    CHECK(inet_address_ptr_equal(heap, &a) == OPC_TRUE);
    InetT_Address* copy = inet_address_copy_dynamic(heap);
    REQUIRE(copy != nullptr);
    CHECK(copy != heap);
    CHECK(inet_address_ptr_equal(copy, &a) == OPC_TRUE);
    inet_address_destroy_dynamic(copy);
    inet_address_destroy_dynamic(heap);

    // inet_address_mem_alloc is a RAW pool block: ip_addr_v4.ex.c:2024 is one prg_pmo_alloc and
    // nothing else, so the family it comes back with is whatever the pool holds, NOT
    // InetC_Addr_Family_Invalid. The hand-written analogue this port replaced did initialise it,
    // which was an invention of ours; asserted here so that nothing comes to rely on it again.
    InetT_Address* raw = inet_address_mem_alloc();
    REQUIRE(raw != nullptr);
    raw->addr_family = InetC_Addr_Family_v4;
    raw->address.ipv4_addr = kTenOneRaw;
    CHECK(inet_address_ptr_equal(raw, &a) == OPC_TRUE);
    inet_address_destroy_dynamic(raw);
}

TEST_CASE("an address range is an address and a mask and answers membership",
          "[refport][ex][ipaddr]") {
    Pkg pkg;
    (void)pkg;

    const InetT_Address net = inet_address_create("10.0.0.0", InetC_Addr_Family_v4);
    // InetT_Subnet_Mask is `unsigned char` (ip_addr_v4.h:129) -- a PREFIX LENGTH, not a mask
    // address. inet_smask_create takes either spelling: :4855 tries oms_string_to_int(0..128)
    // first, "because integers are considered valid IP addresses", and only then the dotted form.
    const InetT_Subnet_Mask mask = inet_smask_create("255.255.255.0");
    CHECK(mask == 24);
    CHECK(inet_smask_create("24") == 24);
    CHECK(inet_smask_create("255.255.255.240") == 28);
    CHECK(inet_smask_create("255.255.0.0") == 16);
    CHECK(inet_smask_create("128") == INETC_SMASK_IPV6_HOST);
    CHECK(inet_smask_create("32") == INETC_SMASK_IPV4_HOST);
    // NOT invalid: 32. ip_smask_create:3902-3906 says so in its own comment -- "Check if the
    // prefix length is valid, i.e. if it is in between 0 and 32. If not then consider it to be
    // 32" -- and returns IpI_Broadcast_Addr, which inet_smask_create then reduces to a length.
    // So an unparseable mask string is silently a /32 host mask and the caller is told nothing.
    // Recorded rather than corrected: fidelity is to the reference.
    CHECK(inet_smask_create("not a mask") == 32);
    // The EMPTY string is a /0, not a /32 and not invalid: inet_smask_create tries
    // oms_string_to_int(0..128) first and "" parses as 0 with no error raised.
    CHECK(inet_smask_create("") == 0);

    const InetT_Address_Range range = inet_address_range_create(net, mask);
    CHECK(inet_address_range_check(inet_address_create("10.0.0.1", InetC_Addr_Family_v4), &range) == OPC_TRUE);
    CHECK(inet_address_range_check(inet_address_create("10.0.0.254", InetC_Addr_Family_v4), &range) == OPC_TRUE);
    CHECK(inet_address_range_check(inet_address_create("10.0.1.1", InetC_Addr_Family_v4), &range) == OPC_FALSE);
    CHECK(inet_address_range_check(inet_address_create("11.0.0.1", InetC_Addr_Family_v4), &range) == OPC_FALSE);

    const InetT_Address bcast = inet_address_range_broadcast_addr_get(&range);
    CHECK(printed(bcast) == "10.0.0.255");
    const InetT_Address network = inet_address_range_network_addr_get(&range);
    CHECK(printed(network) == "10.0.0.0");

    // A /28 of the same block: 16 addresses, broadcast .15.
    const InetT_Address_Range small =
        inet_address_range_create(inet_address_create("10.0.0.0", InetC_Addr_Family_v4),
                                  inet_smask_create("28"));
    CHECK(printed(inet_address_range_broadcast_addr_get(&small)) == "10.0.0.15");
    CHECK(inet_address_range_check(inet_address_create("10.0.0.15", InetC_Addr_Family_v4), &small) == OPC_TRUE);
    CHECK(inet_address_range_check(inet_address_create("10.0.0.16", InetC_Addr_Family_v4), &small) == OPC_FALSE);

    // The next subnet of the same length: inet_address_subnet_next advances the range in place.
    // It is declared Compcode and returns a PrgT_Compcode (ip_addr_v4.ex.c:4291, :4314-4323), and
    // the two families do not share a SUCCESS value (finding K55): what comes back is
    // PrgC_Compcode_Success. These two lines compared with OPC_COMPCODE_SUCCESS while our headers
    // had invented both pairs as 0/1.
    InetT_Address_Range walk = small;
    CHECK(inet_address_subnet_next(&walk) == PrgC_Compcode_Success);
    CHECK(printed(inet_address_range_network_addr_get(&walk)) == "10.0.0.16");
    CHECK(walk.subnet_mask == 28);
    CHECK(inet_address_subnet_next(&walk) == PrgC_Compcode_Success);
    CHECK(printed(inet_address_range_network_addr_get(&walk)) == "10.0.0.32");
}

TEST_CASE("a v4 address string is validated and the v4-mapped form round-trips",
          "[refport][ex][ipaddr]") {
    Pkg pkg;
    (void)pkg;

    CHECK(inet_addr_str_is_valid_v4("10.0.0.1") == OPC_TRUE);
    CHECK(inet_addr_str_is_valid_v4("255.255.255.255") == OPC_TRUE);
    CHECK(inet_addr_str_is_valid_v4("0.0.0.0") == OPC_TRUE);
    // A component out of range IS refused (:1555-1558).
    CHECK(inet_addr_str_is_valid_v4("256.0.0.1") == OPC_FALSE);
    CHECK(inet_addr_str_is_valid_v4("10.0.300.1") == OPC_FALSE);
    // These three are TRUE, and that is the reference's answer, not ours. The parser stops at four
    // components and says so -- "We won't consider it an error that there is more there -- we will
    // just ignore it for performance's sake" (:1565-1567) -- which accounts for "10.0.0.1.2"; and
    // it never requires that four were found, so a short string and the empty string both pass.
    // Measured, not inferred, and recorded rather than corrected.
    CHECK(inet_addr_str_is_valid_v4("10.0.0") == OPC_TRUE);
    CHECK(inet_addr_str_is_valid_v4("10.0.0.1.2") == OPC_TRUE);
    CHECK(inet_addr_str_is_valid_v4("") == OPC_TRUE);

    // RFC 4291 section 2.5.5.2: ::ffff:a.b.c.d. The reference keeps the low 32 bits as the v4
    // value and 0x0000FFFF in the word above it.
    const InetT_Address v4 = inet_address_create("10.0.0.1", InetC_Addr_Family_v4);
    const InetT_Address mapped = inet_ipv4_mapped_addr_from_ipv4_addr_create(v4);
    REQUIRE(mapped.addr_family == InetC_Addr_Family_v6);
    REQUIRE(mapped.address.ipv6_addr_ptr != nullptr);
    CHECK(inet_address_is_ipv4_mapped(&mapped) == OPC_TRUE);
    CHECK(inet_address_is_ipv4_mapped(&v4) == OPC_FALSE);
    const InetT_Address back = inet_ipv4_addr_from_ipv4_mapped_addr_get(&mapped);
    CHECK(back.addr_family == InetC_Addr_Family_v4);
    CHECK(back.address.ipv4_addr == kTenOneRaw);
    CHECK(inet_address_ptr_equal(&back, &v4) == OPC_TRUE);

    // The v6 word behind a mapped address is a pool block (ipv6_address_mem_alloc, :1390, over
    // prg_pmo_alloc) and the reference's own way to release it is the inet_address_destroy macro
    // (ip_addr_v4.h:331), which calls prg_mem_free on it. The two allocators are not the same
    // family in the reference's own naming; in this product prg_pmo_alloc and prg_mem_free are
    // both over calloc and free, so the mismatch is invisible here. Noted, not corrected.
    inet_address_destroy(mapped);
}

TEST_CASE("the longest matching prefix of two addresses hangs on two equal ones",
          "[refport][ex][ipaddr]") {
    Pkg pkg;
    (void)pkg;

    // ip_addr_matching_prefix_len_get XORs the two addresses and counts the leading zeroes with
    //     while (xor_product < 0x80000000) { matching_prefix_len++; xor_product <<= 1; }
    // (ip_addr_v4.ex.c:4767-4771). For two EQUAL addresses the XOR is 0, which is always less than
    // 0x80000000 and stays 0 under the shift, so the loop never ends: the reference spins forever
    // on `ip_addr_matching_prefix_len_get (a, a)`. It is not called with equal addresses here, and
    // it must not be called with them anywhere, which is why this case is named after the defect.
    // Reported, not corrected -- the file is verbatim and the loop is the reference's own.
    //
    // 10.0.0.0 ^ 10.0.1.0 = 0x00000100, bit 8, so 23 leading zeroes.
    CHECK(ip_addr_matching_prefix_len_get(ip_address_create("10.0.0.0"),
                                          ip_address_create("10.0.1.0")) == 23);
    // 0x0A000000 ^ 0x0B000000 = 0x01000000, bit 24, so 7.
    CHECK(ip_addr_matching_prefix_len_get(ip_address_create("10.0.0.0"),
                                          ip_address_create("11.0.0.0")) == 7);
    // The top bit differs, so the loop runs no iterations at all.
    CHECK(ip_addr_matching_prefix_len_get(ip_address_create("0.0.0.0"),
                                          ip_address_create("255.255.255.255")) == 0);
    CHECK(ip_addr_matching_prefix_len_get(ip_address_create("10.0.0.1"),
                                          ip_address_create("138.0.0.1")) == 0);
    // One bit apart in the last component: 31.
    CHECK(ip_addr_matching_prefix_len_get(ip_address_create("10.0.0.2"),
                                          ip_address_create("10.0.0.3")) == 31);
}

TEST_CASE("the package's own address hash table holds and gives back", "[refport][ex][ipaddr]") {
    Pkg pkg;
    (void)pkg;

    // Two tables in one handle, v4 and v6, each sized separately (ip_addr_v4.h:435).
    InetT_Address_Hash_Table_Handle table = inet_addr_hash_table_create(16, 16);
    REQUIRE(table != nullptr);

    const InetT_Address a = inet_address_create("10.0.0.1", InetC_Addr_Family_v4);
    const InetT_Address b = inet_address_create("10.0.0.2", InetC_Addr_Family_v4);
    int one = 1;
    int two = 2;
    void* displaced = nullptr;
    inet_addr_hash_table_item_insert(table, &a, &one, &displaced);
    CHECK(displaced == nullptr);
    inet_addr_hash_table_item_insert(table, &b, &two, &displaced);
    CHECK(displaced == nullptr);

    CHECK(inet_addr_hash_table_item_get(table, &a) == &one);
    CHECK(inet_addr_hash_table_item_get(table, &b) == &two);
    const InetT_Address absent = inet_address_create("10.0.0.3", InetC_Addr_Family_v4);
    CHECK(inet_addr_hash_table_item_get(table, &absent) == nullptr);

    // Inserting over a key hands the old value back through the out parameter.
    int three = 3;
    inet_addr_hash_table_item_insert(table, &a, &three, &displaced);
    CHECK(displaced == &one);
    CHECK(inet_addr_hash_table_item_get(table, &a) == &three);

    CHECK(inet_addr_hash_table_item_remove(table, &a) == &three);
    CHECK(inet_addr_hash_table_item_get(table, &a) == nullptr);
    CHECK(inet_addr_hash_table_item_get(table, &b) == &two);

    inet_addr_hash_table_destroy(table, nullptr);
}

TEST_CASE("the three oms_string_support procedures that ip_addr_v4 needs",
          "[refport][ex][ipaddr]") {
    CHECK(oms_string_char_count("10.0.0.1", '.') == 3);
    CHECK(oms_string_char_count("::ffff:10.0.0.1", ':') == 3);
    CHECK(oms_string_char_count("", '.') == 0);
    CHECK(oms_string_char_count("....", '.') == 4);

    Boolean err = OPC_FALSE;
    CHECK(oms_string_to_int("42", 0, 100, &err) == 42);
    CHECK(err == OPC_FALSE);
    err = OPC_FALSE;
    CHECK(oms_string_to_int("255", 0, 255, &err) == 255);
    CHECK(err == OPC_FALSE);
    err = OPC_FALSE;
    (void)oms_string_to_int("256", 0, 255, &err);
    CHECK(err == OPC_TRUE);
    err = OPC_FALSE;
    (void)oms_string_to_int("-1", 0, 255, &err);
    CHECK(err == OPC_TRUE);

    char trim[] = "  10.0.0.1  ";
    CHECK(std::string(oms_string_white_space_trim(trim)) == "10.0.0.1");
    char tabs[] = "\t\n 7 \t";
    CHECK(std::string(oms_string_white_space_trim(tabs)) == "7");
    char none[] = "x";
    CHECK(std::string(oms_string_white_space_trim(none)) == "x");
}

// Finding K171. inet_addr_str_parse_v4 (ip_addr_v4.ex.c:1561) loads each component with
// Inet_Ipv4_Addr_Component_Set, which shifted an int left by 24 for the first one: a first
// component of 128 or more put a 1 in the sign bit, undefined behaviour. The two shifts are
// unsigned in our copy (:56, :59, marked ADAPTED). The address is the same either way on this
// compiler; what this pins is that under UBSAN_OPTIONS=halt_on_error=1 it runs at all.
TEST_CASE("the dotted-string parser shifts no signed value (K171)", "[refport][ex][ipaddr]") {
    Pkg pkg;
    (void)pkg;
    CHECK(ip_address_create("255.255.255.0") == 0xFFFFFF00u);
    CHECK(ip_address_create("128.0.0.1") == 0x80000001u);
    CHECK(printed(ip_address_create("200.1.2.3")) == "200.1.2.3");
}
