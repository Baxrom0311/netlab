// The SPF calculation, its schedule, and the inter-area and external passes, driven on
// hand-built databases (spec-ospf.md sections 9.6 - 9.8, 10.5, 10.6; acceptance tests 41-43,
// 47-52).
#include <memory>

#include <catch2/catch_test_macros.hpp>

#include "netlab/ospf/processes.hpp"
#include "ospffix.hpp"

using namespace netlab::ospf;
using namespace netlab::ospf::testing;

namespace {

// Our router, one point-to-point interface to 2.2.2.2, and whatever LSAs a test installs.
struct SpfFixture {
    OspfModuleData md;
    OspfRouter router;
    OspfInterface* intf = nullptr;
    OspfNeighbor* nbr = nullptr;

    explicit SpfFixture(int cost = 10) {
        router.module_data = &md;
        router.router_id = a4("1.1.1.1");
        router.ospf_active = true;
        router.spf_calc_delay = 5.0;
        router.spf_hold_time = 10.0;
        (void)router.ensure_area(Ipv4Address{}, AreaType::Normal, 1);
        auto i = std::make_unique<OspfInterface>();
        i->router = &router;
        i->parent_area = router.areas.front().get();
        i->interface_address = a4("10.0.1.1");
        i->interface_mask = a4("255.255.255.0");
        i->interface_type = InterfaceType::PtToPt;
        i->oper_state = InterfaceState::PtToPt;
        i->cost = cost;
        i->interface_num = 0;
        intf = i.get();
        router.interfaces.push_back(std::move(i));
        router.areas.front()->interfaces.push_back(intf);
        auto n = std::make_unique<OspfNeighbor>();
        n->interface = intf;
        n->nbr_id = a4("2.2.2.2");
        n->ip_address = a4("10.0.1.2");
        n->state = NeighborState::Full;
        nbr = n.get();
        intf->neighbors.push_back(std::move(n));
    }

    OspfArea& area() { return *router.areas.front(); }

    // The peer's router-LSA: a point-to-point link back to us plus the shared stub, and
    // optionally one more stub network at `far_cost`.
    void install_peer_lsa(bool abr, bool asbr, int cost, const char* far_net = nullptr, int far_cost = 10) {
        auto lsa = std::make_shared<Lsa>();
        lsa->header = lsa_header_create(LsaType::RouterLinks, a4("2.2.2.2"), a4("2.2.2.2"),
                                        router.next_lsa_seq());
        if (abr) lsa->router.router_options |= router_lsa_flag::kAbr;
        if (asbr) lsa->router.router_options |= router_lsa_flag::kAsbr;
        RouterLink back;
        back.link_id = a4("1.1.1.1");
        back.link_data = a4("10.0.1.2");
        back.link_type = RouterLinkType::PointToPoint;
        back.link_cost = cost;
        lsa->router.links.push_back(back);
        if (far_net != nullptr) {
            RouterLink stub;
            stub.link_id = a4(far_net);
            stub.link_data = a4("255.255.255.0");
            stub.link_type = RouterLinkType::StubNet;
            stub.link_cost = far_cost;
            lsa->router.links.push_back(stub);
        }
        lsa_install(area(), lsa);
    }

    void install_summary(LsaType t, const char* lsid, const char* mask, int cost,
                         const char* adv = "2.2.2.2") {
        auto lsa = std::make_shared<Lsa>();
        lsa->header = lsa_header_create(t, a4(adv), a4(lsid), router.next_lsa_seq());
        lsa->summary.network_mask = a4(mask);
        lsa->summary.network_cost = cost;
        lsa_install(area(), lsa);
    }

    void install_external(const char* lsid, const char* mask, int cost, ExternalMetricType type,
                          const char* fwd = "0.0.0.0", const char* adv = "2.2.2.2") {
        auto lsa = std::make_shared<Lsa>();
        lsa->header = lsa_header_create(LsaType::AsExternalLinks, a4(adv), a4(lsid), router.next_lsa_seq());
        lsa->external.network_mask = a4(mask);
        lsa->external.network_cost = cost;
        lsa->external.type = type;
        lsa->external.forwarding_address = a4(fwd);
        lsa_install(area(), lsa);
    }

    void originate_own() {
        std::vector<LsaRef> flood;
        (void)area_router_links_lsa_originate(area(), flood, true);
    }

    const RteEntry* entry(const char* net, unsigned len, RouteDestType t = RouteDestType::Network) const {
        return router.table.find(netlab::netaddr::Ipv4Prefix{a4(net), len}, t);
    }
};

}  // namespace

TEST_CASE("the SPF tree becomes routes: our own subnet and the network behind the peer") {
    auto fx = std::make_shared<SpfFixture>();
    ScheduledProcess::Script script;
    script.emplace_back(1.0, [fx] {
        fx->originate_own();
        fx->install_peer_lsa(false, false, 10, "10.0.2.0", 10);
        routing_table_calc(fx->router);
        CHECK(fx->router.spf_runs == 1);
        const RteEntry* own = fx->entry("10.0.1.0", 24);
        REQUIRE(own != nullptr);
        CHECK(own->cost == 10);
        CHECK(own->path_type == PathType::IntraArea);
        const RteEntry* far = fx->entry("10.0.2.0", 24);
        REQUIRE(far != nullptr);
        CHECK(far->cost == 20);
        REQUIRE(far->path_list.size() == 1);
        CHECK(far->path_list.front().next_hop == a4("10.0.1.2"));
        CHECK(far->path_list.front().out_intf_index == 0);
        // Acceptance 46: a plain router is no destination, so there is no 2.2.2.2/32 entry.
        CHECK(fx->entry("2.2.2.2", 32, RouteDestType::Abr) == nullptr);
        CHECK(fx->entry("2.2.2.2", 32, RouteDestType::Asbr) == nullptr);
    });
    (void)in_process_at(std::move(script), 3.0);
}

TEST_CASE("acceptance 47: an ABR gets one host entry, and the same entry carries ASBR too") {
    auto fx = std::make_shared<SpfFixture>();
    ScheduledProcess::Script script;
    script.emplace_back(1.0, [fx] {
        fx->originate_own();
        fx->install_peer_lsa(true, false, 10, "10.0.2.0", 10);
        routing_table_calc(fx->router);
        const RteEntry* abr = fx->entry("2.2.2.2", 32, RouteDestType::Abr);
        REQUIRE(abr != nullptr);
        CHECK(abr->route_dest_type == RouteDestType::Abr);
        CHECK(abr->additional_route_dest_type == RouteDestType::Invalid);
        CHECK(abr->cost == 10);
        std::size_t host_entries = 0;
        for (const RteEntry& e : fx->router.table.current) {
            if (e.dest_prefix.length() == 32) ++host_entries;
        }
        CHECK(host_entries == 1);
    });
    script.emplace_back(20.0, [fx] {
        // Both bits: still one entry, now carrying the additional destination type.
        fx->install_peer_lsa(true, true, 10, "10.0.2.0", 10);
        fx->router.table.dirty_flag = true;
        routing_table_calc(fx->router);
        const RteEntry* abr = fx->entry("2.2.2.2", 32, RouteDestType::Abr);
        REQUIRE(abr != nullptr);
        CHECK(abr->route_dest_type == RouteDestType::Abr);
        CHECK(abr->additional_route_dest_type == RouteDestType::Asbr);
        std::size_t host_entries = 0;
        for (const RteEntry& e : fx->router.table.current) {
            if (e.dest_prefix.length() == 32) ++host_entries;
        }
        CHECK(host_entries == 1);
    });
    (void)in_process_at(std::move(script), 30.0);
}

TEST_CASE("acceptance 48: a destination with no usable next hop is not installed") {
    auto fx = std::make_shared<SpfFixture>();
    ScheduledProcess::Script script;
    script.emplace_back(1.0, [fx] {
        fx->install_peer_lsa(false, false, 10, "10.0.2.0", 10);
        // Our own router-LSA names an interface address we do not own, so the first-hop edge of
        // everything behind the peer yields no next hop: those entries are created at infinity
        // (spec 9.8) and the "clear invalid entries" pass then drops them.
        auto own = std::make_shared<Lsa>();
        own->header = lsa_header_create(LsaType::RouterLinks, a4("1.1.1.1"), a4("1.1.1.1"),
                                        fx->router.next_lsa_seq());
        RouterLink p2p;
        p2p.link_id = a4("2.2.2.2");
        p2p.link_data = a4("192.168.99.9");  // not one of our addresses
        p2p.link_type = RouterLinkType::PointToPoint;
        p2p.link_cost = 10;
        own->router.links.push_back(p2p);
        RouterLink stub;
        stub.link_id = a4("10.0.1.0");
        stub.link_data = a4("255.255.255.0");
        stub.link_type = RouterLinkType::StubNet;
        stub.link_cost = 10;
        own->router.links.push_back(stub);
        lsa_install(fx->area(), own);
        routing_table_calc(fx->router);
        CHECK(fx->entry("10.0.2.0", 24) == nullptr);
        // Our own connected subnet is unaffected.
        CHECK(fx->entry("10.0.1.0", 24) != nullptr);
    });
    (void)in_process_at(std::move(script), 3.0);
}

TEST_CASE("acceptance 43: a clean table is not recalculated") {
    auto fx = std::make_shared<SpfFixture>();
    ScheduledProcess::Script script;
    script.emplace_back(1.0, [fx] {
        fx->originate_own();
        fx->install_peer_lsa(false, false, 10, "10.0.2.0", 10);
        routing_table_calc(fx->router);
        CHECK(fx->router.spf_runs == 1);
        const std::size_t entries = fx->router.table.current.size();
        CHECK(!fx->router.table.dirty_flag);
        routing_table_calc(fx->router);
        CHECK(fx->router.spf_runs == 1);  // nothing happened
        CHECK(fx->router.table.current.size() == entries);
    });
    (void)in_process_at(std::move(script), 3.0);
}

TEST_CASE("acceptance 49: an inter-area route costs the ABR's cost plus the summary's") {
    auto fx = std::make_shared<SpfFixture>();
    ScheduledProcess::Script script;
    script.emplace_back(1.0, [fx] {
        fx->originate_own();
        fx->install_peer_lsa(true, false, 10, "10.0.2.0", 10);
        fx->install_summary(LsaType::NetworkSummaryLinks, "172.16.0.0", "255.255.0.0", 25);
        routing_table_calc(fx->router);
        const RteEntry* inter = fx->entry("172.16.0.0", 16);
        REQUIRE(inter != nullptr);
        CHECK(inter->cost == 35);
        CHECK(inter->path_type == PathType::InterArea);
        CHECK(fx->router.table.admin_for(PathType::InterArea) == 110);
        REQUIRE(inter->path_list.size() == 1);
        CHECK(inter->path_list.front().next_hop == a4("10.0.1.2"));
    });
    (void)in_process_at(std::move(script), 3.0);
}

TEST_CASE("a summary this router originated itself is never used") {
    auto fx = std::make_shared<SpfFixture>();
    ScheduledProcess::Script script;
    script.emplace_back(1.0, [fx] {
        fx->originate_own();
        fx->install_peer_lsa(true, false, 10, "10.0.2.0", 10);
        fx->install_summary(LsaType::NetworkSummaryLinks, "172.17.0.0", "255.255.0.0", 25, "1.1.1.1");
        routing_table_calc(fx->router);
        CHECK(fx->entry("172.17.0.0", 16) == nullptr);
    });
    (void)in_process_at(std::move(script), 3.0);
}

TEST_CASE("acceptance 57: an ABR with no backbone attachment computes no inter-area routes") {
    auto fx = std::make_shared<SpfFixture>();
    ScheduledProcess::Script script;
    script.emplace_back(1.0, [fx] {
        // Move the only interface into area 1 and add a second area, so the router is an ABR
        // with no area 0 at all.
        OspfArea* a1 = fx->router.ensure_area(a4("0.0.0.1"), AreaType::Normal, 1);
        OspfArea* a2 = fx->router.ensure_area(a4("0.0.0.2"), AreaType::Normal, 1);
        fx->router.areas.erase(fx->router.areas.begin());  // drop the backbone
        fx->router.backbone_area = nullptr;
        fx->intf->parent_area = a1;
        a1->interfaces.push_back(fx->intf);
        auto second = std::make_unique<OspfInterface>();
        second->router = &fx->router;
        second->parent_area = a2;
        second->interface_address = a4("10.0.9.1");
        second->interface_mask = a4("255.255.255.0");
        second->oper_state = InterfaceState::Waiting;
        second->cost = 10;
        second->interface_num = 1;
        a2->interfaces.push_back(second.get());
        fx->router.interfaces.push_back(std::move(second));
        CHECK(fx->router.is_abr());
        std::vector<LsaRef> flood;
        (void)area_router_links_lsa_originate(*a1, flood, true);
        auto peer = std::make_shared<Lsa>();
        peer->header = lsa_header_create(LsaType::RouterLinks, a4("2.2.2.2"), a4("2.2.2.2"),
                                         fx->router.next_lsa_seq());
        peer->router.router_options |= router_lsa_flag::kAbr;
        RouterLink back;
        back.link_id = a4("1.1.1.1");
        back.link_data = a4("10.0.1.2");
        back.link_type = RouterLinkType::PointToPoint;
        back.link_cost = 10;
        peer->router.links.push_back(back);
        lsa_install(*a1, peer);
        auto summary = std::make_shared<Lsa>();
        summary->header = lsa_header_create(LsaType::NetworkSummaryLinks, a4("2.2.2.2"), a4("172.16.0.0"),
                                            fx->router.next_lsa_seq());
        summary->summary.network_mask = a4("255.255.0.0");
        summary->summary.network_cost = 25;
        lsa_install(*a1, summary);
        fx->router.table.dirty_flag = true;
        routing_table_calc(fx->router);
        CHECK(fx->entry("172.16.0.0", 16) == nullptr);
    });
    (void)in_process_at(std::move(script), 3.0);
}

TEST_CASE("acceptance 50: E1 adds the intra-AS cost and E2 does not") {
    auto fx = std::make_shared<SpfFixture>(30);  // the ASBR is 30 away
    ScheduledProcess::Script script;
    script.emplace_back(1.0, [fx] {
        fx->originate_own();
        fx->install_peer_lsa(false, true, 30, "10.0.2.0", 10);
        fx->install_external("192.168.0.0", "255.255.255.0", 100, ExternalMetricType::Type1);
        routing_table_calc(fx->router);
        const RteEntry* asbr = fx->entry("2.2.2.2", 32, RouteDestType::Asbr);
        REQUIRE(asbr != nullptr);
        CHECK(asbr->cost == 30);
        const RteEntry* e = fx->entry("192.168.0.0", 24);
        REQUIRE(e != nullptr);
        CHECK(e->cost == 130);
        CHECK(e->path_type == PathType::Type1External);
        CHECK(fx->router.table.admin_for(PathType::Type1External) == 110);
    });
    (void)in_process_at(std::move(script), 3.0);

    auto fx2 = std::make_shared<SpfFixture>(30);
    ScheduledProcess::Script s2;
    s2.emplace_back(1.0, [fx2] {
        fx2->originate_own();
        fx2->install_peer_lsa(false, true, 30, "10.0.2.0", 10);
        fx2->install_external("192.168.0.0", "255.255.255.0", 100, ExternalMetricType::Type2);
        routing_table_calc(fx2->router);
        const RteEntry* e = fx2->entry("192.168.0.0", 24);
        REQUIRE(e != nullptr);
        CHECK(e->cost == 100);  // the intra-AS cost is NOT added
        CHECK(e->path_type == PathType::Type2External);
    });
    (void)in_process_at(std::move(s2), 3.0);
}

TEST_CASE("acceptance 51: a non-zero forwarding address is costed instead of the ASBR") {
    // The interface costs 3 and the peer's far stub 4, so the route to the forwarding address
    // costs 7 while the ASBR itself is 3 away.
    auto fx = std::make_shared<SpfFixture>(3);
    ScheduledProcess::Script script;
    script.emplace_back(1.0, [fx] {
        fx->originate_own();
        fx->install_peer_lsa(false, true, 3, "10.0.2.0", 4);
        fx->install_external("192.168.0.0", "255.255.255.0", 100, ExternalMetricType::Type1,
                             "10.0.2.5");
        routing_table_calc(fx->router);
        REQUIRE(fx->entry("10.0.2.0", 24) != nullptr);
        CHECK(fx->entry("10.0.2.0", 24)->cost == 7);
        const RteEntry* e = fx->entry("192.168.0.0", 24);
        REQUIRE(e != nullptr);
        CHECK(e->cost == 107);
    });
    (void)in_process_at(std::move(script), 3.0);

    auto fx2 = std::make_shared<SpfFixture>(3);
    ScheduledProcess::Script s2;
    s2.emplace_back(1.0, [fx2] {
        fx2->originate_own();
        fx2->install_peer_lsa(false, true, 3, "10.0.2.0", 4);
        fx2->install_external("192.168.0.0", "255.255.255.0", 100, ExternalMetricType::Type2,
                              "10.0.2.5");
        routing_table_calc(fx2->router);
        const RteEntry* e = fx2->entry("192.168.0.0", 24);
        REQUIRE(e != nullptr);
        CHECK(e->cost == 100);
    });
    (void)in_process_at(std::move(s2), 3.0);
}

TEST_CASE("acceptance 52: an AS-external LSA this router advertised contributes nothing") {
    auto fx = std::make_shared<SpfFixture>();
    ScheduledProcess::Script script;
    script.emplace_back(1.0, [fx] {
        fx->originate_own();
        fx->install_peer_lsa(false, true, 10, "10.0.2.0", 10);
        fx->install_external("192.168.0.0", "255.255.255.0", 100, ExternalMetricType::Type2, "0.0.0.0",
                             "1.1.1.1");
        routing_table_calc(fx->router);
        CHECK(fx->entry("192.168.0.0", 24) == nullptr);
    });
    (void)in_process_at(std::move(script), 3.0);
}

TEST_CASE("an external route whose ASBR is unreachable is not installed") {
    auto fx = std::make_shared<SpfFixture>();
    ScheduledProcess::Script script;
    script.emplace_back(1.0, [fx] {
        fx->originate_own();
        fx->install_peer_lsa(false, false, 10, "10.0.2.0", 10);  // no ASBR bit anywhere
        fx->install_external("192.168.0.0", "255.255.255.0", 100, ExternalMetricType::Type2, "0.0.0.0",
                             "9.9.9.9");
        routing_table_calc(fx->router);
        CHECK(fx->entry("192.168.0.0", 24) == nullptr);
    });
    (void)in_process_at(std::move(script), 3.0);
}

TEST_CASE("acceptance 41: the LSA-driven SPF schedule obeys Delay and Hold Time") {
    auto fx = std::make_shared<SpfFixture>();
    ScheduledProcess::Script script;
    script.emplace_back(1.0, [fx] {
        // A child process gives the router a handle the scheduler can post to.
        auto h = kp::op_pro_create("ospf_test_scheduled", nullptr);
        REQUIRE(h.has_value());
        fx->router.proc_handle = *h;
    });
    script.emplace_back(100.0, [fx] {
        fx->router.table.last_calc_time = netlab::SimTime{};
        fx->router.table.next_sched_time = netlab::SimTime{};
        lsa_spf_calc_schedule(fx->router);
        CHECK(fx->router.table.next_sched_time.seconds() == 105.0);
    });
    script.emplace_back(106.0, [fx] {
        // The 105 calculation has run: last_calc 105, nothing pending. Hold Time dominates the
        // Delay, so the next one is at 115 and not at 111.
        fx->router.table.last_calc_time = netlab::SimTime::from_seconds(105.0);
        fx->router.table.next_sched_time = netlab::SimTime{};
        lsa_spf_calc_schedule(fx->router);
        CHECK(fx->router.table.next_sched_time.seconds() == 115.0);
    });
    script.emplace_back(120.0, [fx] {
        fx->router.table.last_calc_time = netlab::SimTime::from_seconds(115.0);
        fx->router.table.next_sched_time = netlab::SimTime{};
        lsa_spf_calc_schedule(fx->router);
        CHECK(fx->router.table.next_sched_time.seconds() == 125.0);
    });
    script.emplace_back(140.0, [fx] {
        // Well past the hold time: the plain Delay applies.
        fx->router.table.last_calc_time = netlab::SimTime::from_seconds(125.0);
        fx->router.table.next_sched_time = netlab::SimTime{};
        lsa_spf_calc_schedule(fx->router);
        CHECK(fx->router.table.next_sched_time.seconds() == 145.0);
    });
    script.emplace_back(150.0, [fx] {
        // A pending calculation is never rescheduled.
        fx->router.table.next_sched_time = netlab::SimTime::from_seconds(160.0);
        lsa_spf_calc_schedule(fx->router);
        CHECK(fx->router.table.next_sched_time.seconds() == 160.0);
    });
    (void)in_process_at(std::move(script), 200.0);
}

// Finding V1. The table that `acceptance 41` drives has had `last_calc_time` written by hand at
// every step, so it says nothing about the value a table carries before its FIRST calculation --
// and that value is the whole question, because the first calculation of a run happens inside the
// hold interval measured from t = 0. The reference creates the table with a large negative
// `last_calc_time` for exactly this reason (`ospf_rte_table_v2.ex.c:2713`, and the comment above
// it): with a zero there, `elapsed` during the bring-up IS "now", the hold time of 10 s exceeds it,
// and the branch at `ospf_lsa_v2.ex.c:2665` puts the first run at `0 + hold` -- a grid anchored at
// absolute zero rather than at the installation that asked for the calculation.
TEST_CASE("9.6: the first SPF of a run is anchored on the installation, not on absolute zero") {
    auto fx = std::make_shared<SpfFixture>();
    ScheduledProcess::Script script;
    script.emplace_back(1.0, [fx] {
        auto h = kp::op_pro_create("ospf_test_scheduled", nullptr);
        REQUIRE(h.has_value());
        fx->router.proc_handle = *h;
        // Untouched since construction: this is the state a real process starts in.
        CHECK(fx->router.table.last_calc_time.seconds() == kSpfLastCalcTimeInit);
        CHECK(fx->router.table.next_sched_time == netlab::SimTime{});
    });
    script.emplace_back(7.0, [fx] {
        // An installation at 7 s, which is inside the 10 s hold interval measured from t = 0 and
        // is where a bring-up actually lands (the process start is a uniform (5, 10) s draw).
        lsa_spf_calc_schedule(fx->router);
        // now + Delay. NOT 10.0, which is what a zero anchor gives.
        CHECK(fx->router.table.next_sched_time.seconds() == 12.0);
    });
    script.emplace_back(12.5, [fx] {
        // The run happened, so the anchor is now real and the hold time governs from here: the
        // next installation is held to last_calc + Hold, not to another absolute grid point.
        fx->router.table.last_calc_time = netlab::SimTime::from_seconds(12.0);
        fx->router.table.next_sched_time = netlab::SimTime{};
        lsa_spf_calc_schedule(fx->router);
        CHECK(fx->router.table.next_sched_time.seconds() == 22.0);
    });
    (void)in_process_at(std::move(script), 30.0);
}

TEST_CASE("acceptance 42: in periodic style the period is Hold Time and Delay is ignored") {
    auto fx = std::make_shared<SpfFixture>();
    ScheduledProcess::Script script;
    script.emplace_back(1.0, [fx] {
        auto h = kp::op_pro_create("ospf_test_scheduled", nullptr);
        REQUIRE(h.has_value());
        fx->router.proc_handle = *h;
        fx->router.spf_calc_delay = -1.0;  // the periodic marker
        fx->router.spf_hold_time = 10.0;
    });
    script.emplace_back(50.0, [fx] {
        // The LSA-driven scheduler does nothing at all in periodic style.
        fx->router.table.next_sched_time = netlab::SimTime{};
        lsa_spf_calc_schedule(fx->router);
        CHECK(fx->router.table.next_sched_time == netlab::SimTime{});
        // The calculation itself schedules the next one at now + Hold Time.
        routing_table_calc(fx->router);
        CHECK(fx->router.table.next_sched_time.seconds() == 60.0);
    });
    (void)in_process_at(std::move(script), 70.0);
}

// O2: two ABRs, one prefix, equal cost. Adds a second point-to-point interface and peer to the
// fixture so the two ABRs are reached through two different next hops.
namespace {
void add_second_abr(SpfFixture& fx, int link_cost) {
    auto i = std::make_unique<OspfInterface>();
    i->router = &fx.router;
    i->parent_area = fx.router.areas.front().get();
    i->interface_address = a4("10.0.2.1");
    i->interface_mask = a4("255.255.255.0");
    i->interface_type = InterfaceType::PtToPt;
    i->oper_state = InterfaceState::PtToPt;
    i->cost = link_cost;
    i->interface_num = 1;
    OspfInterface* raw = i.get();
    fx.router.interfaces.push_back(std::move(i));
    fx.router.areas.front()->interfaces.push_back(raw);
    auto n = std::make_unique<OspfNeighbor>();
    n->interface = raw;
    n->nbr_id = a4("3.3.3.3");
    n->ip_address = a4("10.0.2.2");
    n->state = NeighborState::Full;
    raw->neighbors.push_back(std::move(n));

    auto lsa = std::make_shared<Lsa>();
    lsa->header = lsa_header_create(LsaType::RouterLinks, a4("3.3.3.3"), a4("3.3.3.3"),
                                    fx.router.next_lsa_seq());
    lsa->router.router_options |= router_lsa_flag::kAbr;
    RouterLink back;
    back.link_id = a4("1.1.1.1");
    back.link_data = a4("10.0.2.2");
    back.link_type = RouterLinkType::PointToPoint;
    back.link_cost = link_cost;
    lsa->router.links.push_back(back);
    lsa_install(fx.area(), lsa);
}
}  // namespace

TEST_CASE("O2 two ABRs advertising one prefix at equal cost give two next hops") {
    auto fx = std::make_shared<SpfFixture>();
    ScheduledProcess::Script script;
    script.emplace_back(1.0, [fx] {
        add_second_abr(*fx, 10);
        fx->originate_own();
        fx->install_peer_lsa(true, false, 10);
        // Installed in this order, so the path the first summary contributes leads the list.
        fx->install_summary(LsaType::NetworkSummaryLinks, "172.16.0.0", "255.255.0.0", 25);
        fx->install_summary(LsaType::NetworkSummaryLinks, "172.16.0.0", "255.255.0.0", 25,
                            "3.3.3.3");
        routing_table_calc(fx->router);
        const RteEntry* inter = fx->entry("172.16.0.0", 16);
        REQUIRE(inter != nullptr);
        CHECK(inter->cost == 35);
        CHECK(inter->path_type == PathType::InterArea);
        // Both ABRs cost 10 and both summaries cost 25, so both are equal-cost and both
        // next hopss belong in the entry. Dropping the second on `<=` left exactly one.
        auto carries = [&](const char* nh, std::int32_t idx) {
            for (const RtePath& p : inter->path_list) {
                if (p.next_hop == a4(nh) && p.out_intf_index == idx) return true;
            }
            return false;
        };
        CHECK(inter->path_list.size() == 2);
        CHECK(carries("10.0.1.2", 0));
        CHECK(carries("10.0.2.2", 1));
        // Deterministic order: the summary installed first contributes the leading path.
        if (inter->path_list.size() == 2) {
            CHECK(inter->path_list[0].next_hop == a4("10.0.1.2"));
            CHECK(inter->path_list[1].next_hop == a4("10.0.2.2"));
        }
    });
    (void)in_process_at(std::move(script), 3.0);
}

TEST_CASE("O2 a cheaper second ABR replaces the entry and a dearer one is ignored") {
    SECTION("cheaper replaces") {
        auto fx = std::make_shared<SpfFixture>();
        ScheduledProcess::Script script;
        script.emplace_back(1.0, [fx] {
            // The second ABR's summary costs 15 against the first's 25, so 25 wins outright and
            // the first ABR's next hop must not survive beside it.
            add_second_abr(*fx, 10);
            fx->originate_own();
            fx->install_peer_lsa(true, false, 10);
            fx->install_summary(LsaType::NetworkSummaryLinks, "172.16.0.0", "255.255.0.0", 25);
            fx->install_summary(LsaType::NetworkSummaryLinks, "172.16.0.0", "255.255.0.0", 15,
                                "3.3.3.3");
            routing_table_calc(fx->router);
            const RteEntry* inter = fx->entry("172.16.0.0", 16);
            REQUIRE(inter != nullptr);
            CHECK(inter->cost == 25);
            REQUIRE(inter->path_list.size() == 1);
            CHECK(inter->path_list[0].next_hop == a4("10.0.2.2"));
        });
        (void)in_process_at(std::move(script), 3.0);
    }
    SECTION("dearer is ignored") {
        auto fx = std::make_shared<SpfFixture>();
        ScheduledProcess::Script script;
        script.emplace_back(1.0, [fx] {
            add_second_abr(*fx, 10);
            fx->originate_own();
            fx->install_peer_lsa(true, false, 10);
            fx->install_summary(LsaType::NetworkSummaryLinks, "172.16.0.0", "255.255.0.0", 25);
            fx->install_summary(LsaType::NetworkSummaryLinks, "172.16.0.0", "255.255.0.0", 40,
                                "3.3.3.3");
            routing_table_calc(fx->router);
            const RteEntry* inter = fx->entry("172.16.0.0", 16);
            REQUIRE(inter != nullptr);
            CHECK(inter->cost == 35);
            REQUIRE(inter->path_list.size() == 1);
            CHECK(inter->path_list[0].next_hop == a4("10.0.1.2"));
        });
        (void)in_process_at(std::move(script), 3.0);
    }
}

// O5: a transit network with an attached router this router has never exchanged hellos with,
// which is the NBMA case the reference's own comment describes.
namespace {
// Adds a broadcast interface in DrOther state whose DR is 3.3.3.3 at 10.0.3.3, with the DR as its
// only adjacency. `attach_far` puts 2.2.2.2 in the DR's network LSA; `far_transit_link` gives
// 2.2.2.2 a transit link back to that DR.
struct TransitNet {
    OspfInterface* intf = nullptr;
};
TransitNet add_transit_net(SpfFixture& fx, bool attach_self, bool attach_far,
                           bool far_transit_link, bool far_is_neighbour) {
    TransitNet t;
    auto i = std::make_unique<OspfInterface>();
    i->router = &fx.router;
    i->parent_area = fx.router.areas.front().get();
    i->interface_address = a4("10.0.3.1");
    i->interface_mask = a4("255.255.255.0");
    i->interface_type = InterfaceType::Broadcast;
    i->oper_state = InterfaceState::DrOther;
    i->dr_id = a4("3.3.3.3");
    i->dr_intf_addr = a4("10.0.3.3");
    i->cost = 10;
    i->interface_num = 1;
    t.intf = i.get();
    fx.router.interfaces.push_back(std::move(i));
    fx.router.areas.front()->interfaces.push_back(t.intf);

    auto dr = std::make_unique<OspfNeighbor>();
    dr->interface = t.intf;
    dr->nbr_id = a4("3.3.3.3");
    dr->ip_address = a4("10.0.3.3");
    dr->state = NeighborState::Full;
    t.intf->neighbors.push_back(std::move(dr));
    if (far_is_neighbour) {
        auto n = std::make_unique<OspfNeighbor>();
        n->interface = t.intf;
        n->nbr_id = a4("4.4.4.4");
        n->ip_address = a4("10.0.3.9");  // deliberately NOT the address the LSDB advertises
        n->state = NeighborState::Full;
        t.intf->neighbors.push_back(std::move(n));
    }

    // The DR's network LSA for 10.0.3.0/24.
    auto net = std::make_shared<Lsa>();
    net->header = lsa_header_create(LsaType::NetworkLinks, a4("3.3.3.3"), a4("10.0.3.3"),
                                    fx.router.next_lsa_seq());
    net->network.network_mask = a4("255.255.255.0");
    if (attach_self) net->network.router_list.push_back(a4("1.1.1.1"));
    if (attach_far) net->network.router_list.push_back(a4("4.4.4.4"));
    net->network.router_list.push_back(a4("3.3.3.3"));
    lsa_install(fx.area(), net);

    // The DR's own router LSA.
    auto drlsa = std::make_shared<Lsa>();
    drlsa->header = lsa_header_create(LsaType::RouterLinks, a4("3.3.3.3"), a4("3.3.3.3"),
                                      fx.router.next_lsa_seq());
    RouterLink dl;
    dl.link_id = a4("10.0.3.3");
    dl.link_data = a4("10.0.3.3");
    dl.link_type = RouterLinkType::TransitNet;
    dl.link_cost = 10;
    drlsa->router.links.push_back(dl);
    lsa_install(fx.area(), drlsa);

    // The far router 4.4.4.4: a transit link to the same DR and a stub network behind it.
    auto far = std::make_shared<Lsa>();
    far->header = lsa_header_create(LsaType::RouterLinks, a4("4.4.4.4"), a4("4.4.4.4"),
                                    fx.router.next_lsa_seq());
    if (far_transit_link) {
        RouterLink fl;
        fl.link_id = a4("10.0.3.3");
        fl.link_data = a4("10.0.3.4");
        fl.link_type = RouterLinkType::TransitNet;
        fl.link_cost = 10;
        far->router.links.push_back(fl);
    }
    RouterLink stub;
    stub.link_id = a4("10.0.9.0");
    stub.link_data = a4("255.255.255.0");
    stub.link_type = RouterLinkType::StubNet;
    stub.link_cost = 10;
    far->router.links.push_back(stub);
    lsa_install(fx.area(), far);
    return t;
}
}  // namespace

TEST_CASE("O5 a transit-network hop to a router with no adjacency comes from the database") {
    auto fx = std::make_shared<SpfFixture>();
    ScheduledProcess::Script script;
    script.emplace_back(1.0, [fx] {
        // 4.4.4.4 is attached to the transit network and has a transit link back to the DR, but
        // this router has never exchanged a hello with it -- the NBMA case the reference's own
        // comment describes. Reading the neighbour table finds nothing and loses the route.
        add_transit_net(*fx, true, true, true, false);
        fx->originate_own();
        routing_table_calc(fx->router);
        // 10 across the transit network plus 10 for the stub behind 4.4.4.4.
        const RteEntry* behind = fx->entry("10.0.9.0", 24);
        CHECK(behind != nullptr);
        if (behind != nullptr) {
            CHECK(behind->cost == 20);
            REQUIRE(behind->path_list.size() == 1);
            // The hop is the far router's own Link Data for that transit link, which only the
            // database knows.
            CHECK(behind->path_list[0].next_hop.to_string() == std::string("10.0.3.4"));
            CHECK(behind->path_list[0].out_intf_index == 1);
        }
    });
    (void)in_process_at(std::move(script), 3.0);
}

TEST_CASE("O5 the database wins over an adjacency that records a different address") {
    auto fx = std::make_shared<SpfFixture>();
    ScheduledProcess::Script script;
    script.emplace_back(1.0, [fx] {
        // 4.4.4.4 is a Full neighbour whose recorded address is 10.0.3.9, while its own router
        // LSA advertises 10.0.3.4 as the Link Data of its transit link to this DR. The reference
        // sends to the advertised address; reading the neighbour table sends to 10.0.3.9.
        add_transit_net(*fx, true, true, true, true);
        fx->originate_own();
        routing_table_calc(fx->router);
        const RteEntry* behind = fx->entry("10.0.9.0", 24);
        REQUIRE(behind != nullptr);
        CHECK(behind->cost == 20);
        REQUIRE(behind->path_list.size() == 1);
        CHECK(behind->path_list[0].next_hop.to_string() == std::string("10.0.3.4"));
        CHECK(behind->path_list[0].out_intf_index == 1);
    });
    (void)in_process_at(std::move(script), 3.0);
}

// The reference's other two refusals -- the DR's network LSA not listing both ends, and the far
// router having no transit link back to that DR -- are already structural here: the graph build
// makes a transit network a mesh out of that same attached-router list and the shortest-path walk
// needs the edge in both directions, so a router missing from the list, or one with no transit
// link back, is unreachable before any next hop is asked for. Both were checked by hand against
// the reverted build and neither distinguishes it, so neither is pinned as a test for O5.
