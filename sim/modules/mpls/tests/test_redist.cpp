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

// ---- finding M4 -------------------------------------------------------------------------------
TEST_CASE("M4: a redistributed prefix gets this node's own incoming label and an ILM entry") {
    // The reference's `mpls_ldp_redist_dest_add` ordinary arm, `mpls/mpls_ldp_topo.pr.c:562-586`:
    // the FLM entry, then `mpls_new_label_allocate` (:568, whose side effect is the ILM entry),
    // then `mpls_label_to_fec_bind` (:574), then one NHLFE per next hop bound into BOTH tables
    // (:371, :374), and only then the Label Requests. Ours did only the last step, so a plain-LDP
    // transit LSR had an empty ILM for every IGP prefix.
    Chain c({"R1", "R2"});
    c.sc.add_route("R1", sec(20), "10.9.9.0/24", {Hop{Scenario::addr_of("R2", 1), 1}});
    c.sc.publish();
    REQUIRE(c.sc.run(sec(40)).has_value());

    LabelSpace* ls = c.sc.router("R1").data->spaces.find(0);
    REQUIRE(ls != nullptr);

    // The FEC exists and carries an incoming label of this node's own: 16, the first dynamically
    // allocated label of any label space (spec 4.2).
    const LabelInfo* ftn = ls->ftn_entry("10.9.9.0");
    REQUIRE(ftn != nullptr);
    CHECK(ftn->label == 16);
    REQUIRE(ftn->nhlfes.size() == 1);

    // The ILM entry the allocation created, bound to the same NHLFE. This is what makes a
    // labelled packet for an LDP-learned FEC swappable instead of popped.
    const LabelInfo* ilm = ls->ilm_entry(16);
    REQUIRE(ilm != nullptr);
    REQUIRE(ilm->nhlfes.size() == 1);
    CHECK(ilm->nhlfes.front().nhlfe_index == ftn->nhlfes.front().nhlfe_index);
    CHECK(ilm->fec == "10.9.9.0");
    const LookupResult found = ls->nhlfe_from_label_find(16);
    CHECK(found.found());

    // The NHLFE the reference populates, field for field (:309-351).
    const Nhlfe* n = ls->nhlfe(ftn->nhlfes.front().nhlfe_index);
    REQUIRE(n != nullptr);
    CHECK(n->next_hop_address == Scenario::addr_of("R2", 1));
    CHECK(n->outgoing_interface == 1);
    CHECK(n->lsp_dest_address == netaddr::Ipv4Address{10, 9, 9, 0});
    CHECK(n->lsp_status);
    // R2 answered with the null label, because it has no FEC of its own for this prefix, so the
    // mapping handler has already turned Swap into Pop. What matters here is that the record
    // exists and is bound into both tables; the operation itself is M20's territory.
    CHECK(n->outgoing_label == MPLSC_NULL_LABEL);
    CHECK(c.sc.net().errors().empty());
}

TEST_CASE("M4: ECMP over LDP gets one NHLFE per equal-cost next hop, not one in all") {
    // `mpls_ldp_nhlfes_for_next_hops_create` walks the route's whole next-hop list
    // (`mpls/mpls_ldp_topo.pr.c:456-475`). Ours sent one Label Request per hop and built no
    // NHLFE at all, so ECMP over LDP collapsed to whatever a later Label Mapping happened to
    // create.
    //
    // R3 is the hub, and it is named so that it sorts AFTER both neighbours: the larger name is
    // the ACTIVE side of an LDP session (`session_role_determine`), and this harness's manager
    // keeps one spare passive session manager per node, so a node that is passive towards two
    // peers at once establishes neither session. That is a property of the scenario, not of this
    // finding.
    Scenario sc;
    sc.enable_ip();
    sc.add_router("R1", 0, /*with_rsvp=*/false);
    sc.add_router("R2", 0, /*with_rsvp=*/false);
    sc.add_router("R3", 0, /*with_rsvp=*/false);
    sc.connect("R3", 1, "R1", 1);
    sc.connect("R3", 2, "R2", 2);
    sc.configure([](Router& r) {
        r.setup.ldp_discovery_start_time = 1.0;
        r.setup.ldp_discovery_end_time = 1000.0;
        r.setup.discovery.link_hello_interval = 2.0;
        r.setup.discovery.link_hello_hold_time = 1000.0;
        r.data->ldp_topo_enabled = true;
    });
    sc.add_route("R3", sec(20), "10.9.9.0/24",
                 {Hop{Scenario::addr_of("R1", 1), 1}, Hop{Scenario::addr_of("R2", 2), 2}});
    sc.publish();
    REQUIRE(sc.run(sec(40)).has_value());

    LabelSpace* ls = sc.router("R3").data->spaces.find(0);
    REQUIRE(ls != nullptr);
    const LabelInfo* ftn = ls->ftn_entry("10.9.9.0");
    REQUIRE(ftn != nullptr);
    REQUIRE(ftn->nhlfes.size() == 2);
    // One per next hop, each facing its own neighbour, and both under the one incoming label.
    const Nhlfe* a = ls->nhlfe(ftn->nhlfes[0].nhlfe_index);
    const Nhlfe* b = ls->nhlfe(ftn->nhlfes[1].nhlfe_index);
    REQUIRE(a != nullptr);
    REQUIRE(b != nullptr);
    CHECK(a->outgoing_interface == 1);
    CHECK(a->next_hop_address == Scenario::addr_of("R1", 1));
    CHECK(b->outgoing_interface == 2);
    CHECK(b->next_hop_address == Scenario::addr_of("R2", 2));
    const LabelInfo* ilm = ls->ilm_entry(ftn->label);
    REQUIRE(ilm != nullptr);
    CHECK(ilm->nhlfes.size() == 2);
    // The FIB learns the two hops as two separate installs, as a real IGP's do, so LDP sees an
    // ADD carrying one hop and then an UPDATE carrying both. The ADD asks R1; the UPDATE throws
    // away what the ADD built and asks both again. Three requests, two of them to R1.
    CHECK(sc.ldp_of("R1")->received_count(LdpMessageType::MplsC_Ldp_Label_Request) == 2);
    CHECK(sc.ldp_of("R2")->received_count(LdpMessageType::MplsC_Ldp_Label_Request) == 1);
    CHECK(sc.net().errors().empty());
}

// ---- finding M5 -------------------------------------------------------------------------------
TEST_CASE("M5: a Label Request is answered with the FEC's own label, not with -1") {
    // `mpls_ldp_topo_label_request_packet_process` (`mpls/mpls_ldp_topo.pr.c:1270`) starts
    // `reply_label` at `MPLSC_NULL_LABEL` and takes `binding_ptr->label` only when the binding
    // exists AND its NHLFE list is non-empty (`:1318-1337`). That label is the one allocated at
    // redistribution time, which is finding M4; with M4 open the only FTN entry a topology FEC
    // ever got here came from the Label Mapping handler's lazy creation, whose `label` parameter
    // defaults to `MPLSC_Label_Invalid`, so the reply carried -1 and the upstream LSR installed a
    // PUSH NHLFE with outgoing label -1.
    //
    // R1 -- R2 -- R3. R2 learns the prefix from the IGP first, which is what gives it a FEC with
    // a label of its own; R1 learns it five seconds later and asks R2 for a label.
    Chain c({"R1", "R2", "R3"});
    c.sc.add_route("R2", sec(20), "10.9.9.0/24", {Hop{Scenario::addr_of("R3", 2), 2}});
    c.sc.add_route("R1", sec(25), "10.9.9.0/24", {Hop{Scenario::addr_of("R2", 1), 1}});
    c.sc.publish();
    REQUIRE(c.sc.run(sec(60)).has_value());

    // R2's own binding: the first dynamic label of its label space.
    LabelSpace* r2 = c.sc.router("R2").data->spaces.find(0);
    REQUIRE(r2 != nullptr);
    const LabelInfo* r2ftn = r2->ftn_entry("10.9.9.0");
    REQUIRE(r2ftn != nullptr);
    CHECK(r2ftn->label == 16);

    // And that is what came back on the wire: R1 pushes 16 towards R2, not -1.
    LabelSpace* r1 = c.sc.router("R1").data->spaces.find(0);
    REQUIRE(r1 != nullptr);
    const LabelInfo* r1ftn = r1->ftn_entry("10.9.9.0");
    REQUIRE(r1ftn != nullptr);
    REQUIRE(r1ftn->nhlfes.size() == 1);
    const Nhlfe* n = r1->nhlfe(r1ftn->nhlfes.front().nhlfe_index);
    REQUIRE(n != nullptr);
    CHECK(n->outgoing_label == 16);
    CHECK(n->label_operation == LabelOperation::Label_Operation_Push);
    CHECK(n->outgoing_interface == 1);

    // The hand-off to the data plane followed, which it cannot when the label is -1 or null: the
    // IP next hop facing R2 is now marked as carried by an LSP and knows its FEC.
    const ip::Fib* fib = c.sc.fib_of("R1");
    REQUIRE(fib != nullptr);
    const ip::RouteEntry* e = fib->find(*netaddr::Ipv4Prefix::parse("10.9.9.0/24"));
    REQUIRE(e != nullptr);
    REQUIRE(e->hops.size() == 1);
    CHECK(e->hops.front().is_ldp_bound());
    CHECK(e->hops.front().ldp_fec_name == "10.9.9.0");
    CHECK(c.sc.net().errors().empty());
}
