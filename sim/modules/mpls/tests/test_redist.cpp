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
    explicit Chain(const std::vector<std::string>& names, double hello = 2.0, double start = 1.0) {
        sc.enable_ip();
        for (const std::string& n : names) sc.add_router(n, 0, /*with_rsvp=*/false);
        for (std::size_t i = 0; i + 1 < names.size(); ++i) {
            const auto k = static_cast<std::int32_t>(i) + 1;
            sc.connect(names[i], k, names[i + 1], k);
        }
        sc.configure([&](Router& r) {
            r.setup.ldp_discovery_start_time = start;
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
    // R0 is the hub, and it sorts BEFORE both neighbours, so it is the PASSIVE side of both
    // sessions (`session_role_determine`). Until finding M40 closed, that was unbuildable -- the
    // manager re-armed no listener, so a node passive towards two peers established neither
    // session -- and this test had to name its hub last to avoid it.
    Scenario sc;
    sc.enable_ip();
    sc.add_router("R0", 0, /*with_rsvp=*/false);
    sc.add_router("R1", 0, /*with_rsvp=*/false);
    sc.add_router("R2", 0, /*with_rsvp=*/false);
    sc.connect("R0", 1, "R1", 1);
    sc.connect("R0", 2, "R2", 2);
    sc.configure([](Router& r) {
        r.setup.ldp_discovery_start_time = 1.0;
        r.setup.ldp_discovery_end_time = 1000.0;
        r.setup.discovery.link_hello_interval = 2.0;
        r.setup.discovery.link_hello_hold_time = 1000.0;
        r.data->ldp_topo_enabled = true;
    });
    sc.add_route("R0", sec(20), "10.9.9.0/24",
                 {Hop{Scenario::addr_of("R1", 1), 1}, Hop{Scenario::addr_of("R2", 2), 2}});
    sc.publish();
    REQUIRE(sc.run(sec(40)).has_value());

    LabelSpace* ls = sc.router("R0").data->spaces.find(0);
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

// ---- finding M20 ------------------------------------------------------------------------------
TEST_CASE("M20: a Label Mapping updates the NHLFE facing the neighbour it came from") {
    // `mpls_nhlfe_from_intf_fec_find` (`mpls/mpls_lib_support.ex.c:450-495`, called at
    // `mpls/mpls_ldp_topo.pr.c:1398`) walks the FEC's NHLFE list and breaks on the first record
    // whose outgoing interface is the one the mapping arrived on. Ours took `nhlfes.back()`
    // irrespective of interface, so with two equal-cost next hops both downstream labels landed
    // in the last-added record and one LSP carried the other's outgoing label.
    //
    // R0 is the hub and sorts BEFORE both spokes, so it is the passive side of both sessions --
    // which only works since finding M40 closed; this test used to have to name its hub last.
    // R1 and R2 each hold a FEC for the prefix with a label of their own, and the labels are made
    // to DIFFER by giving R2 an earlier prefix so that its next dynamic label is 17 where R1's
    // is 16.
    Scenario sc;
    sc.enable_ip();
    sc.add_router("R0", 0, /*with_rsvp=*/false);
    sc.add_router("R1", 0, /*with_rsvp=*/false);
    sc.add_router("R2", 0, /*with_rsvp=*/false);
    sc.connect("R0", 1, "R1", 1);
    sc.connect("R0", 2, "R2", 2);
    sc.configure([](Router& r) {
        r.setup.ldp_discovery_start_time = 1.0;
        r.setup.ldp_discovery_end_time = 1000.0;
        r.setup.discovery.link_hello_interval = 2.0;
        r.setup.discovery.link_hello_hold_time = 1000.0;
        r.data->ldp_topo_enabled = true;
    });
    sc.add_route("R1", sec(15), "10.9.9.0/24", {Hop{Scenario::addr_of("R0", 1), 1}});
    sc.add_route("R2", sec(10), "10.8.8.0/24", {Hop{Scenario::addr_of("R0", 2), 2}});
    sc.add_route("R2", sec(15), "10.9.9.0/24", {Hop{Scenario::addr_of("R0", 2), 2}});
    sc.add_route("R0", sec(25), "10.9.9.0/24",
                 {Hop{Scenario::addr_of("R1", 1), 1}, Hop{Scenario::addr_of("R2", 2), 2}});
    sc.publish();
    REQUIRE(sc.run(sec(60)).has_value());

    // The two neighbours really did allocate different labels.
    CHECK(sc.router("R1").data->spaces.find(0)->ftn_entry("10.9.9.0")->label == 16);
    CHECK(sc.router("R2").data->spaces.find(0)->ftn_entry("10.9.9.0")->label == 17);

    LabelSpace* ls = sc.router("R0").data->spaces.find(0);
    REQUIRE(ls != nullptr);
    const LabelInfo* ftn = ls->ftn_entry("10.9.9.0");
    REQUIRE(ftn != nullptr);
    REQUIRE(ftn->nhlfes.size() == 2);
    // Each downstream label is in the NHLFE facing the neighbour that sent it. Before the fix
    // both were in whichever record was added last, so one of these two was the other's label.
    const Nhlfe* via_r1 = ls->nhlfe_from_intf_fec_find(1, "10.9.9.0");
    const Nhlfe* via_r2 = ls->nhlfe_from_intf_fec_find(2, "10.9.9.0");
    REQUIRE(via_r1 != nullptr);
    REQUIRE(via_r2 != nullptr);
    CHECK(via_r1->outgoing_label == 16);
    CHECK(via_r2->outgoing_label == 17);
    CHECK(via_r1->next_hop_address == Scenario::addr_of("R1", 1));
    CHECK(via_r2->next_hop_address == Scenario::addr_of("R2", 2));
    CHECK(sc.net().errors().empty());
}

TEST_CASE("M20: a mapping for a FEC with no NHLFE on the arrival interface creates nothing") {
    // The reference never creates an NHLFE in response to a Label Mapping: the only channel
    // through which a FEC is created on a node is a redistribution interrupt from the forwarding
    // table (`mpls/mpls_ldp_topo.pr.c:1402-1405`, and :1338-1344 for the request side). Ours
    // built a fresh NHLFE and FTN binding, with `bind_nhlfe_to_fec`'s default label of -1 in it.
    //
    // R1 has no route for the prefix at all. It asks R2 anyway -- the queued-request path -- and
    // R2, which does hold the prefix, answers with its own label. R1 must change nothing.
    // Discovery is held off until t=30, so that R2's prefix is redistributed (t=10) and R1's
    // request is queued (t=15) before any session exists; the queue is drained when the adjacency
    // comes up, which is `act_queued_send`, and R2 answers from a FEC it already holds.
    Chain c({"R1", "R2"}, 2.0, 30.0);
    c.sc.add_route("R2", sec(10), "10.9.9.0/24", {Hop{Scenario::addr_of("R1", 1), 1}});
    c.sc.publish();
    REQUIRE(c.sc.run(sec(15), false).has_value());

    LdpShared* s1 = c.sc.ldp_of("R1");
    REQUIRE(s1 != nullptr);
    const std::string key = AdjacencyTable::node_and_iface_key("R2", 1);
    s1->pending_requests[key].push_back(PendingRequest{0, {"10.9.9.0"}});
    REQUIRE(c.sc.run(sec(60)).has_value());

    // R2 answered with its own label, so this is a real mapping and not a null one.
    CHECK(s1->received_count(LdpMessageType::MplsC_Ldp_Label_Mapping) >= 1);
    CHECK(c.sc.router("R2").data->spaces.find(0)->ftn_entry("10.9.9.0")->label == 16);

    // And R1's label space is untouched: no FTN entry, no NHLFE, no -1 anywhere.
    LabelSpace* r1 = c.sc.router("R1").data->spaces.find(0);
    REQUIRE(r1 != nullptr);
    CHECK(r1->ftn_entry("10.9.9.0") == nullptr);
    CHECK(r1->ftn_size() == 0);
    CHECK(r1->nhlfe_count() == 0);
    CHECK(c.sc.net().errors().empty());
}

TEST_CASE("M20: a null-label mapping for a FEC with no matching NHLFE does not dereference nil") {
    // The reference defect this port deliberately does NOT reproduce: at
    // `mpls/mpls_ldp_topo.pr.c:1407-1412` the null-label arm assigns `nhlfe_ptr->label_operation`
    // OUTSIDE the `nhlfe_ptr != OPC_NIL` guard above it, so exactly this case dereferences nil
    // there. Ours keeps its own guard. ASan and UBSan are on in this build, so a regression that
    // dropped the guard would abort here rather than pass quietly.
    Chain c({"R1", "R2"}, 2.0, 30.0);
    c.sc.publish();
    REQUIRE(c.sc.run(sec(15), false).has_value());
    LdpShared* s1 = c.sc.ldp_of("R1");
    REQUIRE(s1 != nullptr);
    // Neither node holds the prefix, so R2 answers with the null label 3 and R1 has no NHLFE for
    // the FEC on the arrival interface -- or on any other.
    s1->pending_requests[AdjacencyTable::node_and_iface_key("R2", 1)].push_back(
        PendingRequest{0, {"10.7.7.0"}});
    REQUIRE(c.sc.run(sec(60)).has_value());
    CHECK(s1->received_count(LdpMessageType::MplsC_Ldp_Label_Mapping) >= 1);
    LabelSpace* r1 = c.sc.router("R1").data->spaces.find(0);
    REQUIRE(r1 != nullptr);
    CHECK(r1->ftn_size() == 0);
    CHECK(c.sc.net().errors().empty());
}

TEST_CASE("M4: an Update rebuilds under the same label and does not recycle it") {
    // The reference's `mpls_ldp_redist_dest_update` frees each NHLFE and the FLM binding's NHLFE
    // list but KEEPS the binding and its label, and rebuilds under the same one
    // (`mpls/mpls_ldp_topo.pr.c:708`, `:712-713`). Releasing the label as well would hand it to the next
    // FEC that asks: two FECs with one incoming label, and the second allocation would clear the
    // first's ILM bindings on its reuse path.
    Chain c({"R1", "R2"});
    // One prefix added then updated with a second hop -- the UPDATE arm -- and then a second,
    // unrelated prefix, which must get the NEXT label and not the first one's.
    c.sc.add_route("R1", sec(20), "10.9.9.0/24", {Hop{Scenario::addr_of("R2", 1), 1}});
    c.sc.add_route("R1", sec(25), "10.9.9.0/24", {Hop{Scenario::addr_of("R2", 1), 1}});
    c.sc.add_route("R1", sec(30), "10.8.8.0/24", {Hop{Scenario::addr_of("R2", 1), 1}});
    c.sc.publish();
    REQUIRE(c.sc.run(sec(60)).has_value());

    LabelSpace* ls = c.sc.router("R1").data->spaces.find(0);
    REQUIRE(ls != nullptr);
    const LabelInfo* first = ls->ftn_entry("10.9.9.0");
    const LabelInfo* second = ls->ftn_entry("10.8.8.0");
    REQUIRE(first != nullptr);
    REQUIRE(second != nullptr);
    CHECK(first->label == 16);
    CHECK(second->label == 17);
    CHECK(ls->freed_labels().empty());
    // The first FEC's ILM entry survived the update with exactly one binding in it, which is what
    // a recycled label would have cleared.
    const LabelInfo* ilm = ls->ilm_entry(16);
    REQUIRE(ilm != nullptr);
    CHECK(ilm->nhlfes.size() == 1);
    REQUIRE(first->nhlfes.size() == 1);
    CHECK(c.sc.net().errors().empty());
}

TEST_CASE("M4: a Withdraw does recycle the label, and a later prefix reuses it") {
    // The other half of `ftn_entry_release`'s `recycle_label`: a WITHDRAW really does put the
    // FEC's own label back on the free list, which is spec 11.8 and was already true before M4.
    // Keeping that working is the point of the flag being a flag.
    Chain c({"R1", "R2"});
    c.sc.add_route("R1", sec(20), "10.9.9.0/24", {Hop{Scenario::addr_of("R2", 1), 1}});
    c.sc.add_route("R1", sec(30), "10.9.9.0/24", {}, 1.0, ip::RedistAction::Withdraw);
    c.sc.add_route("R1", sec(40), "10.8.8.0/24", {Hop{Scenario::addr_of("R2", 1), 1}});
    c.sc.publish();
    REQUIRE(c.sc.run(sec(60)).has_value());

    LabelSpace* ls = c.sc.router("R1").data->spaces.find(0);
    REQUIRE(ls != nullptr);
    CHECK(ls->ftn_entry("10.9.9.0") == nullptr);
    const LabelInfo* second = ls->ftn_entry("10.8.8.0");
    REQUIRE(second != nullptr);
    // 16 came back off the free list, so the second prefix gets it rather than 17.
    CHECK(second->label == 16);
    CHECK(ls->freed_labels().empty());
    CHECK(c.sc.net().errors().empty());
}

// ---- finding M40 ------------------------------------------------------------------------------
TEST_CASE("M40: a node passive towards two peers establishes both sessions") {
    // `mpls_ldp_mgr.pr.c:3514` is `wait -> wait : OPEN_IND / OPEN_PASSIVE` (tr_15): on EVERY
    // accepted passive open the manager re-arms a fresh listener, so the reference holds one spare
    // at all times rather than only the one it opened at initialisation (`:3590`). `cond_open_ind`
    // was hardwired `false` here -- TPAL has no analogue in this port -- so `act_open_passive`, the
    // re-arm, was written, correct and unreachable, and a node could accept exactly ONE passive
    // session for the whole run.
    //
    // The hub is named so that it sorts BEFORE both spokes, which makes it the passive side to
    // both (`session_role_determine`: the peer sorting after us means we are passive). That is the
    // natural hub-and-spoke and it is exactly what used to be unbuildable; `M4` and `M20` above
    // used to have to name their hub last to avoid it.
    Scenario sc;
    sc.enable_ip();
    sc.add_router("A", 0, /*with_rsvp=*/false);
    sc.add_router("B", 0, /*with_rsvp=*/false);
    sc.add_router("C", 0, /*with_rsvp=*/false);
    sc.connect("A", 1, "B", 1);
    sc.connect("A", 2, "C", 2);
    sc.configure([](Router& r) {
        r.setup.ldp_discovery_start_time = 1.0;
        r.setup.ldp_discovery_end_time = 1000.0;
        r.setup.discovery.link_hello_interval = 2.0;
        r.setup.discovery.link_hello_hold_time = 1000.0;
        r.data->ldp_topo_enabled = true;
    });
    sc.add_route("A", sec(20), "10.9.9.0/24",
                 {Hop{Scenario::addr_of("B", 1), 1}, Hop{Scenario::addr_of("C", 2), 2}});
    sc.publish();
    REQUIRE(sc.run(sec(40)).has_value());

    LdpShared* a = sc.ldp_of("A");
    REQUIRE(a != nullptr);
    // Two adjacencies, and -- the whole finding -- a session on BOTH. Without the re-arm the
    // second one never gets a listener and `session_up` is false on both, because the first
    // listener is the only one that ever exists.
    REQUIRE(a->adjacencies.size() == 2);
    CHECK(a->adjacencies.all()[0].session_up);
    CHECK(a->adjacencies.all()[1].session_up);
    CHECK(a->operational_sessions == 2);
    CHECK(a->operational_order == std::vector<std::string>{"A:passive", "A:passive"});
    // Three listeners in all: the one opened at initialisation and one re-armed per accepted
    // open, so there is always exactly one spare.
    CHECK(a->session_children == 3);
    // The label exchange really happened in both directions, which is what the sessions are for:
    // nothing is left queued and the FTN carries one NHLFE per equal-cost next hop.
    CHECK(a->pending_requests.empty());
    LabelSpace* ls = sc.router("A").data->spaces.find(0);
    REQUIRE(ls != nullptr);
    const LabelInfo* ftn = ls->ftn_entry("10.9.9.0");
    REQUIRE(ftn != nullptr);
    REQUIRE(ftn->nhlfes.size() == 2);
    const Nhlfe* nb = ls->nhlfe(ftn->nhlfes[0].nhlfe_index);
    const Nhlfe* nc = ls->nhlfe(ftn->nhlfes[1].nhlfe_index);
    REQUIRE(nb != nullptr);
    REQUIRE(nc != nullptr);
    CHECK(nb->next_hop_address == Scenario::addr_of("B", 1));
    CHECK(nc->next_hop_address == Scenario::addr_of("C", 2));
    // Each spoke is the active side of its own session and has one of its own.
    CHECK(sc.ldp_of("B")->operational_sessions == 1);
    CHECK(sc.ldp_of("C")->operational_sessions == 1);
    CHECK(sc.net().errors().empty());
}
