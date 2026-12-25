// plan_interfaces: the part of ip_dispatch's phase 2 that decides a module's interfaces
// (include/netlab/ip/iface_plan.hpp). PROVENANCE: ours.
#include <catch2/catch_test_macros.hpp>

#include <vector>

#include "netlab/ip/iface_plan.hpp"

using namespace netlab;
using namespace netlab::ip;

TEST_CASE("plan_interfaces decides rows, streams, statuses and addresses as phase 2 does", "[ip][iface_plan]") {
    NodeIpConfig cfg;
    IfaceConfig a;
    a.name = "IF0";
    a.address = "10.1.2.3";
    a.subnet_mask = "255.255.255.0";
    IfaceConfig b;  // no stream discovered and none configured
    b.name = "IF1";
    b.address = "172.16.5.1";  // Class Based: a class B network
    IfaceConfig c;
    c.name = "IF2";
    c.address = "not an address";
    IfaceConfig d;
    d.name = "IF3";
    d.address = "No IP Address";
    d.status = "Shutdown";
    d.out_stream = 9;  // configured wins over discovered
    cfg.interfaces = {a, b, c, d};
    IfaceConfig lb;
    lb.name = "Loopback";
    lb.address = "192.168.0.1";
    lb.subnet_mask = "/32";
    cfg.loopbacks = {lb};
    const std::vector<IfaceStreamPair> streams{{0, 0}, {kPortNumInvalid, kPortNumInvalid}, {2, 2}, {3, 3}};
    const auto plan = plan_interfaces(cfg, streams);
    REQUIRE(plan.size() == 5);
    CHECK(plan[0].status == IfaceStatus::Active);
    CHECK(plan[0].out_strm == 0);
    CHECK(plan[0].primary.prefix.network() == *netaddr::Ipv4Address::parse("10.1.2.0"));
    CHECK(plan[0].primary.prefix.length() == 24);
    CHECK(plan[1].status == IfaceStatus::Unconnected);  // spec 6.3
    CHECK(plan[1].primary.prefix.length() == 16);
    CHECK(plan[2].invalid_address);
    CHECK(plan[2].addr_index == 2);  // a dropped row still takes its index
    CHECK(plan[3].status == IfaceStatus::Shutdown);
    CHECK_FALSE(plan[3].has_address);
    CHECK(plan[3].out_strm == 9);
    CHECK(plan[3].in_strm == 3);
    CHECK(plan[4].logical);
    CHECK(plan[4].status == IfaceStatus::Loopback);
    CHECK(plan[4].config_row == -1);
    CHECK(plan[4].addr_index == 4);
    CHECK(plan[4].primary.prefix.length() == 32);
}
