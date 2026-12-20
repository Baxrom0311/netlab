// Topology-driven LDP driven by a REAL IP forwarding table: the node carries an `ip_dispatch`
// module, a route installed into its FIB is announced to LDP as a redistribution interrupt with
// code `ip::kCodeRedistribute`, and `MplsLdpTopo::act_label_refresh` runs on it.
//
// Until this file existed nothing in `sim/modules/mpls/tests/` could reach that executive at all:
// `Scenario` built no `ip` module, so `ip::RouteApi::attach` never attached and the node had no
// table to announce from. Findings M4, M5 and M20 all live behind it.
#include <catch2/catch_test_macros.hpp>

#include "mplsnet.hpp"

using namespace netlab;
using namespace netlab::mpls;
using namespace netlab::mpls::testing;

namespace {

using Hop = MplsIpDriver::Hop;

// A chain of routers with a real IP module, LDP discovery from t=1 and plain LDP on. Link k joins
// router k to router k+1 on interface index k+1 at BOTH ends, so that the two addresses
// `addr_of` gives share a /24 and each is a local next hop on the other.
struct Chain {
    Scenario sc;
    explicit Chain(const std::vector<std::string>& names, double hello = 2.0) {
        sc.enable_ip();
        for (const std::string& n : names) sc.add_router(n, 0, /*with_rsvp=*/false);
        for (std::size_t i = 0; i + 1 < names.size(); ++i) {
            const auto k = static_cast<std::int32_t>(i) + 1;
            sc.connect(names[i], k, names[i + 1], k);
        }
        sc.configure([&](Router& r) {
            r.setup.ldp_discovery_start_time = 1.0;
            r.setup.ldp_discovery_end_time = 1000.0;
            r.setup.discovery.link_hello_interval = hello;
            r.setup.discovery.link_hello_hold_time = 1000.0;
            r.data->ldp_topo_enabled = true;
        });
    }
};

}  // namespace

TEST_CASE("the harness: a real ip module attaches and the FIB reaches topology LDP") {
    Chain c({"R1", "R2"});
    // R1 learns a prefix two hops away, reachable through R2.
    c.sc.add_route("R1", sec(20), "10.9.9.0/24", {Hop{Scenario::addr_of("R2", 1), 1}});
    c.sc.publish();

    REQUIRE(c.sc.run(sec(40)).has_value());

    // The IP module really is there and really holds the route.
    const ip::Fib* fib = c.sc.fib_of("R1");
    REQUIRE(fib != nullptr);
    const ip::RouteEntry* e = fib->find(*netaddr::Ipv4Prefix::parse("10.9.9.0/24"));
    REQUIRE(e != nullptr);
    CHECK(e->proto == ip::RouteProto::Ospf);
    // `act_label_refresh` ran: the only thing that sends a Label Request for a topology FEC is
    // the redistribution interrupt, and R2 answered it.
    LdpShared* s1 = c.sc.ldp_of("R1");
    LdpShared* s2 = c.sc.ldp_of("R2");
    REQUIRE(s1 != nullptr);
    REQUIRE(s2 != nullptr);
    CHECK(s1->sent_count(LdpMessageType::MplsC_Ldp_Label_Request) >= 1);
    CHECK(s2->received_count(LdpMessageType::MplsC_Ldp_Label_Request) >= 1);
    CHECK(s1->received_count(LdpMessageType::MplsC_Ldp_Label_Mapping) >= 1);
    CHECK(c.sc.net().errors().empty());
}
