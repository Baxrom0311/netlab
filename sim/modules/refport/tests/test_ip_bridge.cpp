// The bridge between this product's IP and the reference's IP support layer (src/ip_rte_bridge.c,
// sim/docs/node-models.md "The IP support layer"). PROVENANCE: ours.
#include <catch2/catch_test_macros.hpp>

#include <string>

#include "ip_bridge_c_probe.h"

namespace {
constexpr unsigned int kAddr = (192u << 24) | (0u << 16) | (2u << 8) | 7u;  // 192.0.2.7
constexpr long long kInvalidObjid = -2147483647;  // OPC_OBJID_INVALID, include/opnet.h
}  // namespace

// ip/ip_support.ex.c answers from the network-wide NATO table `ip_table_handle`, which the
// reference's ip_dispatch builds and this product's IP does not. The reference's lookup hands the
// handle to nato.ex.c with no check, so with no table it reads through a null pointer; the retired
// stand-ins answered "absent", and so must the wrappers that replaced them.
TEST_CASE("with no address table, a node lookup by address answers absent, as the reference does for an absent address",
          "[refport][ip_bridge]") {
    ipb_probe_table_remove();
    long long objid = 0;
    char name[256] = {};
    ipb_probe_lookup(kAddr, 1, &objid, name);
    CHECK(objid == kInvalidObjid);
    CHECK(std::string(name) == "Unknown");  // ip_support.ex.c:95
}

TEST_CASE("with an address table, the reference's own lookup answers from it",
          "[refport][ip_bridge]") {
    ipb_probe_table_install(kAddr, 42);
    long long objid = 0;
    ipb_probe_lookup(kAddr, 0, &objid, nullptr);
    CHECK(objid == 42);
    ipb_probe_lookup(kAddr + 1, 0, &objid, nullptr);
    CHECK(objid == kInvalidObjid);
    ipb_probe_table_remove();
}
