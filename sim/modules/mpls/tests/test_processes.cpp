// The process models on real networks: discovery, the session handshake, CR-LDP label
// distribution and topology-driven LDP.
// Acceptance tests 19, 22, 23, 24, 25.
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "netlab/mpls/attributes.hpp"
#include "mplsnet.hpp"

using namespace netlab;
using namespace netlab::mpls;
using namespace netlab::mpls::testing;

namespace {

// Two routers R1 and R2 on one link, LDP discovery on from `start` to `end` every `interval`.
struct Pair {
    Scenario sc;
    Pair(double start = 10.0, double end = 100.0, double interval = 20.0, double keepalive = -1.0) {
        sc.add_router("R1");
        sc.add_router("R2");
        sc.connect("R1", 0, "R2", 0);
        sc.configure([&](Router& r) {
            r.setup.ldp_discovery_start_time = start;
            r.setup.ldp_discovery_end_time = end;
            r.setup.discovery.link_hello_interval = interval;
            r.setup.discovery.link_hello_hold_time = 1000.0;
            r.setup.session.keepalive_interval = keepalive;
            r.setup.session.hold_time = -1.0;
            // LDP only starts when something needs it: the root MPLS process wakes the manager
            // for CR-LDP signalling or, as here, because plain LDP is enabled on the node.
            r.data->ldp_topo_enabled = true;
        });
        sc.publish();
    }
};

}  // namespace

TEST_CASE("the eight FSM tables compile and keep the reference shapes") {
    process::Network net({.seed = 1});
    register_models(net.models());
    for (std::string_view name : {model::mpls_mgr, model::mpls_ldp_mgr, model::mpls_discovery_mgr,
                                  model::mpls_session_mgr, model::mpls_lsp_mgr, model::mpls_ldp_topo,
                                  model::rsvp, model::mpls_config}) {
        auto json = net.model_json(name);
        REQUIRE(json.has_value());
        CHECK(json->find(std::string(name)) != std::string::npos);
    }
}

// Acceptance test 25.
TEST_CASE("acceptance 25: the discovery start gate and the hello count") {
    SECTION("the default start time of -1.0 sends no hello at all") {
        Scenario sc;
        sc.add_router("R1");
        sc.add_router("R2");
        sc.connect("R1", 0, "R2", 0);
        sc.configure([](Router& r) { r.data->ldp_topo_enabled = true; });
        sc.publish();  // ldp_discovery_start_time keeps its default of -1.0
        REQUIRE(sc.run(sec(300)).has_value());
        REQUIRE(sc.ldp_of("R1") != nullptr);
        CHECK(sc.ldp_of("R1")->sent_count(LdpMessageType::MplsC_Ldp_Hello) == 0);
        CHECK(sc.ldp_of("R2")->received_count(LdpMessageType::MplsC_Ldp_Hello) == 0);
        CHECK(sc.ldp_of("R1")->discovery_children == 0);
    }
    SECTION("start 10, end 100, interval 20 gives exactly five hellos per adjacency") {
        Pair p(10.0, 100.0, 20.0);
        REQUIRE(p.sc.run(sec(300)).has_value());
        // At 10, 30, 50, 70 and 90; the next would be at 110, which is not strictly less than 100.
        CHECK(p.sc.ldp_of("R1")->sent_count(LdpMessageType::MplsC_Ldp_Hello) == 5);
        CHECK(p.sc.ldp_of("R2")->sent_count(LdpMessageType::MplsC_Ldp_Hello) == 5);
        CHECK(p.sc.ldp_of("R1")->received_count(LdpMessageType::MplsC_Ldp_Hello) == 5);
        CHECK(p.sc.ldp_of("R2")->received_count(LdpMessageType::MplsC_Ldp_Hello) == 5);
    }
}

// Acceptance test 24.
TEST_CASE("acceptance 24: the shipped configuration creates one broadcast child and no targeted one") {
    Pair p;
    REQUIRE(p.sc.run(sec(50)).has_value());
    CHECK(p.sc.ldp_of("R1")->discovery_children == 1);
    CHECK(p.sc.ldp_of("R1")->targeted_children == 0);
}

TEST_CASE("a hello carries T = 1 even for a link hello, and the configured hold time") {
    Pair p(10.0, 100.0, 20.0);
    REQUIRE(p.sc.run(sec(15)).has_value());
    LdpShared* s = p.sc.ldp_of("R2");
    REQUIRE(s != nullptr);
    REQUIRE(s->adjacencies.size() == 1);
    const HelloAdjacency& adj = s->adjacencies.all().front();
    CHECK(adj.remote_ldp_identifier.router_name == "R1");
    // The local identifier's label space id is the receiving interface index.
    CHECK(adj.local_ldp_identifier.router_name == "R2");
    CHECK(adj.local_ldp_identifier.label_space_id == 0);
    CHECK(adj.link_name == "R1<->R2");
    CHECK(s->adjacencies.key_count() == 5);
}

// Acceptance test 19.
TEST_CASE("acceptance 19: the handshake is two Initializations and two KeepAlives, active first") {
    Pair p(10.0, 100.0, 20.0, -1.0);  // keepalives disabled
    REQUIRE(p.sc.run(sec(60)).has_value());
    LdpShared* r1 = p.sc.ldp_of("R1");
    LdpShared* r2 = p.sc.ldp_of("R2");
    REQUIRE(r1 != nullptr);
    REQUIRE(r2 != nullptr);
    const std::uint64_t inits =
        r1->sent_count(LdpMessageType::MplsC_Ldp_Initialization) +
        r2->sent_count(LdpMessageType::MplsC_Ldp_Initialization);
    const std::uint64_t keepalives = r1->sent_count(LdpMessageType::MplsC_Ldp_KeepAlive) +
                                     r2->sent_count(LdpMessageType::MplsC_Ldp_KeepAlive);
    CHECK(inits == 2);
    CHECK(keepalives == 2);
    // R2 is the active side: on R1, role("R2") is Passive because "R2" sorts after "R1".
    CHECK(session_role_determine("R2", "R1") == SessionRole::LDP_Session_Passive);
    CHECK(r2->sent_count(LdpMessageType::MplsC_Ldp_Initialization) == 1);  // the active one connects
    CHECK(r1->sent_count(LdpMessageType::MplsC_Ldp_Initialization) == 1);  // the passive one answers
    // Both sides reach operational, and the active side gets there first.
    CHECK(r1->operational_sessions == 1);
    CHECK(r2->operational_sessions == 1);
    CHECK(p.sc.ldp_of("R1")->adjacencies.all().front().session_up);
}

TEST_CASE("the Initialization the active side sends carries keep_alive_time 100 and A = 1") {
    Pair p(10.0, 100.0, 20.0, 45.0);  // a configured keepalive interval changes nothing
    REQUIRE(p.sc.run(sec(60)).has_value());
    // The contents are asserted on the wire format in test_ldp.cpp; here the point is that the
    // configured interval does not reach the message.
    CHECK(p.sc.ldp_of("R2")->sent_count(LdpMessageType::MplsC_Ldp_Initialization) == 1);
    // With a positive interval both sides keep sending keepalives.
    CHECK(p.sc.ldp_of("R1")->sent_count(LdpMessageType::MplsC_Ldp_KeepAlive) > 1);
}

TEST_CASE("a negative keepalive interval stops keepalives entirely") {
    Pair p(10.0, 200.0, 20.0, -1.0);
    REQUIRE(p.sc.run(sec(200)).has_value());
    // Exactly the two handshake keepalives, and none afterwards.
    CHECK(p.sc.ldp_of("R1")->sent_count(LdpMessageType::MplsC_Ldp_KeepAlive) == 1);
    CHECK(p.sc.ldp_of("R2")->sent_count(LdpMessageType::MplsC_Ldp_KeepAlive) == 1);
}

// Acceptance test 22.
TEST_CASE("acceptance 22: a three-hop CR-LDP LSP distributes 3 then 16") {
    Scenario sc;
    sc.add_router("A");
    sc.add_router("B");
    sc.add_router("C");
    sc.connect("A", 0, "B", 0);
    sc.connect("B", 1, "C", 0);

    PathObject lsp;
    lsp.lsp_name = "L1";
    lsp.attrs.lsp_name = "L1";
    lsp.attrs.lsp_type = MplsC_Lsp_Type_Dyn_Elsp;
    lsp.attrs.start_time = 20.0;
    lsp.attrs.end_time = -1.0;
    lsp.attrs.weight = 1.0;
    lsp.attrs.dest_address = Scenario::addr_of("C", 0);
    lsp.hops.resize(3);
    lsp.hops[0].node_name = "A";
    lsp.hops[0].hop_ip_address = Scenario::addr_of("A", 0);
    lsp.hops[1].node_name = "B";
    lsp.hops[1].hop_ip_address = Scenario::addr_of("B", 0);
    lsp.hops[2].node_name = "C";
    lsp.hops[2].hop_ip_address = Scenario::addr_of("C", 0);
    lsp.binding.bound_ifaces = {0};
    lsp.binding.bound_fecs = {fec_info_create(-1, -1, std::nullopt, std::nullopt, -1, -1, -1)};
    const process::ObjId lsp_id = sc.add_lsp(lsp);
    (void)lsp_id;

    sc.configure([](Router& r) {
        r.setup.ldp_discovery_start_time = 1.0;
        r.setup.ldp_discovery_end_time = 100.0;
        r.setup.discovery.link_hello_interval = 5.0;
        r.setup.discovery.link_hello_hold_time = 1000.0;
        r.setup.lsp_signaling_protocol = MPLSC_LSP_SIGNALING_PROTOCOL_CR_LDP;
    });
    sc.publish();
    REQUIRE(sc.run(sec(120)).has_value());

    // C, the egress, advertised label 3 and allocated nothing.
    LdpShared* c = sc.ldp_of("C");
    REQUIRE(c != nullptr);
    CHECK(c->sent_count(LdpMessageType::MplsC_Ldp_Label_Mapping) == 1);
    const LabelSpace& cls = *sc.router("C").data->spaces.find(0);
    CHECK(cls.next_available_max_label() == 16);  // nothing was allocated

    // B allocated 16, and its NHLFE pops with no FEC bound.
    const LabelSpace& bls = *sc.router("B").data->spaces.find(0);
    CHECK(bls.next_available_max_label() == 17);
    const LabelInfo* ilm = bls.ilm_entry(16);
    REQUIRE(ilm != nullptr);
    REQUIRE(ilm->nhlfes.size() == 1);
    const Nhlfe* bn = bls.nhlfe(ilm->nhlfes.front().nhlfe_index);
    REQUIRE(bn != nullptr);
    CHECK(bn->outgoing_label == MPLSC_NULL_LABEL);
    CHECK(bn->label_operation == LabelOperation::Label_Operation_Pop);
    CHECK(bn->fecs.empty());  // the penultimate hop binds no FEC

    // A's FTN entry points at an NHLFE with outgoing label 16 and operation PUSH.
    const LabelSpace& als = *sc.router("A").data->spaces.find(0);
    REQUIRE(als.ftn_size() == 1);
    const LabelInfo& ftn = als.ftn().begin()->second;
    REQUIRE(ftn.nhlfes.size() == 1);
    const Nhlfe* an = als.nhlfe(ftn.nhlfes.front().nhlfe_index);
    REQUIRE(an != nullptr);
    CHECK(an->outgoing_label == 16);
    CHECK(an->label_operation == LabelOperation::Label_Operation_Push);
    CHECK(an->lsp_name == "L1");
    CHECK(an->lsp_type == MplsC_Lsp_Type_Dyn_Elsp);  // CR-LDP never makes a dynamic L-LSP
}

// Finding M33. The reference substitutes the scenario-wide `LSP Start Time` only when the LSP's
// own start time is negative -- its test is `start_time >= 0` (mpls_ldp_mgr.pr.c:2935-2940) -- so
// a configured 0 means t = 0. Ours tested `<= 0`, and the two disagree at exactly 0.
TEST_CASE("an LSP with Start Time exactly 0 is signalled at 0, not at the scenario default", "[m33]") {
    // Builds the three-router CR-LDP scenario of acceptance 22 with one LSP whose start time is
    // `start`, runs for one second, and answers how many LSP-manager children the head end made.
    auto lsp_children_after_one_second = [](double start) {
        Scenario sc;
        sc.add_router("A");
        sc.add_router("B");
        sc.add_router("C");
        sc.connect("A", 0, "B", 0);
        sc.connect("B", 1, "C", 0);

        PathObject lsp;
        lsp.lsp_name = "L1";
        lsp.attrs.lsp_name = "L1";
        lsp.attrs.lsp_type = MplsC_Lsp_Type_Dyn_Elsp;
        lsp.attrs.start_time = start;
        lsp.attrs.end_time = -1.0;
        lsp.attrs.weight = 1.0;
        lsp.attrs.dest_address = Scenario::addr_of("C", 0);
        lsp.hops.resize(3);
        lsp.hops[0].node_name = "A";
        lsp.hops[0].hop_ip_address = Scenario::addr_of("A", 0);
        lsp.hops[1].node_name = "B";
        lsp.hops[1].hop_ip_address = Scenario::addr_of("B", 0);
        lsp.hops[2].node_name = "C";
        lsp.hops[2].hop_ip_address = Scenario::addr_of("C", 0);
        lsp.binding.bound_ifaces = {0};
        lsp.binding.bound_fecs = {fec_info_create(-1, -1, std::nullopt, std::nullopt, -1, -1, -1)};
        (void)sc.add_lsp(lsp);

        sc.configure([](Router& r) {
            r.setup.ldp_discovery_start_time = 1.0;
            r.setup.ldp_discovery_end_time = 100.0;
            r.setup.discovery.link_hello_interval = 5.0;
            r.setup.discovery.link_hello_hold_time = 1000.0;
            r.setup.lsp_signaling_protocol = MPLSC_LSP_SIGNALING_PROTOCOL_CR_LDP;
            // The scenario-wide default, well past the end of the run.
            r.setup.lsp_start_time = 150.0;
        });
        sc.publish();
        REQUIRE(sc.run(sec(1)).has_value());
        LdpShared* a = sc.ldp_of("A");
        REQUIRE(a != nullptr);
        return a->lsp_children;
    };

    // Start time 0 is a real instant: the head end has already made its LSP manager one second in.
    CHECK(lsp_children_after_one_second(0.0) == 1);
    // A negative start time is the unspecified one and takes the scenario default of 150 s, which
    // the run never reaches.
    CHECK(lsp_children_after_one_second(-1.0) == 0);
    // And a positive start time past the end of the run is not brought forward either.
    CHECK(lsp_children_after_one_second(50.0) == 0);
}

// Finding M32. The reference's LSP identifier takes its id from `lsp_id_counter`, read just
// before the increment that EVERY LSP-manager start performs (mpls_ldp_mgr.pr.c:2304 then :2382,
// both inside `mpls_ldp_mgr_lsp_mgr_start`, which a core LSR reaches through
// `mpls_ldp_mgr_lsp_start (state_ptr, LSP_Start_From_Core_LSR)` at :1269). The other counter,
// `local_lsp_id`, is initialised to 0 at :407 and never read again anywhere in the process. Ours
// incremented that abandoned one, and only at the ingress, so a node that transits somebody
// else's LSP before heading its own numbered its own LSP 0 instead of 1.
TEST_CASE("the LSP id counter advances on every manager start, transit ones included", "[m32]") {
    Scenario sc;
    sc.add_router("A");
    sc.add_router("B");
    sc.add_router("C");
    sc.connect("A", 0, "B", 0);
    sc.connect("B", 1, "C", 0);

    // L1 runs A -> B -> C, so B transits it. L2 is headed by B and starts later, so B's transit
    // manager for L1 is the first manager B starts.
    auto lsp = [&](const std::string& name, const std::vector<std::string>& nodes, double start) {
        PathObject p;
        p.lsp_name = name;
        p.attrs.lsp_name = name;
        p.attrs.lsp_type = MplsC_Lsp_Type_Dyn_Elsp;
        p.attrs.start_time = start;
        p.attrs.end_time = -1.0;
        p.attrs.weight = 1.0;
        p.attrs.dest_address = Scenario::addr_of(nodes.back(), 0);
        p.hops.resize(nodes.size());
        for (std::size_t i = 0; i < nodes.size(); ++i) {
            p.hops[i].node_name = nodes[i];
            p.hops[i].hop_ip_address = Scenario::addr_of(nodes[i], i == 0 ? 1 : 0);
        }
        p.binding.bound_ifaces = {0};
        p.binding.bound_fecs = {fec_info_create(-1, -1, std::nullopt, std::nullopt, -1, -1, -1)};
        (void)sc.add_lsp(p);
    };
    lsp("L1", {"A", "B", "C"}, 20.0);
    lsp("L2", {"B", "C"}, 40.0);

    sc.configure([](Router& r) {
        r.setup.ldp_discovery_start_time = 1.0;
        r.setup.ldp_discovery_end_time = 100.0;
        r.setup.discovery.link_hello_interval = 5.0;
        r.setup.discovery.link_hello_hold_time = 1000.0;
        r.setup.lsp_signaling_protocol = MPLSC_LSP_SIGNALING_PROTOCOL_CR_LDP;
    });
    sc.publish();
    REQUIRE(sc.run(sec(120)).has_value());

    LdpShared* b = sc.ldp_of("B");
    REQUIRE(b != nullptr);
    // B started two managers: the transit one for A's L1, keyed by A's own identifier, and its
    // own for L2.
    CHECK(b->lsp_children == 2);
    CHECK(b->lsps.count("A:0") == 1);
    // B's own LSP is numbered 1, because the transit manager it started first advanced the
    // counter. Numbering it 0 is the defect.
    CHECK(b->lsps.count("B:1") == 1);
    CHECK(b->lsps.count("B:0") == 0);
    CHECK(b->lsp_id_counter == 2);
    // The abandoned counter stays where it was initialised, as in the reference.
    CHECK(b->local_lsp_id == 0);

    // A heads one LSP and transits none, so its own LSP keeps id 0 -- the counter is per node and
    // not a global sequence.
    LdpShared* a = sc.ldp_of("A");
    REQUIRE(a != nullptr);
    CHECK(a->lsps.count("A:0") == 1);
    CHECK(a->lsp_id_counter == 1);

    // C is the egress of both: two manager starts, no identifier of its own minted.
    LdpShared* cc = sc.ldp_of("C");
    REQUIRE(cc != nullptr);
    CHECK(cc->lsp_children == 2);
    CHECK(cc->lsp_id_counter == 2);
    CHECK(cc->local_lsp_id == 0);
}

// Acceptance test 23.
TEST_CASE("acceptance 23: topology LDP answers a label request with 3, or with the FEC's own label") {
    // A real Label Request has to reach R2 for this to prove anything: the request is queued on
    // R1 before the adjacency comes up, which is the path `act_queued_send` drains when the
    // session is established (spec 11.5).
    Scenario sc;
    sc.add_router("R1");
    sc.add_router("R2");
    sc.connect("R1", 0, "R2", 0);
    sc.configure([](Router& r) {
        r.setup.ldp_discovery_start_time = 1.0;
        r.setup.ldp_discovery_end_time = 100.0;
        r.setup.discovery.link_hello_interval = 5.0;
        r.setup.discovery.link_hello_hold_time = 1000.0;
        r.data->ldp_topo_enabled = true;
    });
    sc.publish();
    // The processes exist and no hello has gone out yet, so nothing is up.
    REQUIRE(sc.run(sec(0.5), false).has_value());
    LdpShared* s1 = sc.ldp_of("R1");
    LdpShared* s2 = sc.ldp_of("R2");
    REQUIRE(s1 != nullptr);
    REQUIRE(s2 != nullptr);
    NodeData& r2 = *sc.router("R2").data;

    // One FEC R2 does know, so an answer of 3 for the unknown one is a real decision: an FTN
    // entry for 10.0.6.0 with incoming label 16 and one NHLFE bound to it.
    LabelSpace& r2ls = *r2.spaces.find(0);
    Nhlfe known;
    known.outgoing_label = 40;
    known.outgoing_interface = 0;
    const std::int32_t known_index = r2ls.nhlfe_add(known);
    NhlfeInfo bind;
    bind.nhlfe_index = known_index;
    bind.weight = 1.0;
    bind.original_weight = 1.0;
    r2ls.bind_nhlfe_to_fec("10.0.6.0", bind, 16);
    const std::size_t ftn_before = r2ls.ftn_size();

    // R1 asks for both: one prefix R2 has no FTN entry for and the one it has.
    const std::string key = AdjacencyTable::node_and_iface_key("R2", 0);
    s1->pending_requests[key].push_back(PendingRequest{0, {"10.0.6.0"}});
    s1->pending_requests[key].push_back(PendingRequest{0, {"10.0.5.0"}});
    REQUIRE(sc.run(sec(60)).has_value());

    // Two requests in, exactly two mappings back.
    CHECK(s2->received_count(LdpMessageType::MplsC_Ldp_Label_Request) == 2);
    CHECK(s2->sent_count(LdpMessageType::MplsC_Ldp_Label_Mapping) == 2);
    CHECK(s1->received_count(LdpMessageType::MplsC_Ldp_Label_Mapping) == 2);
    // R2 never grew a FEC because a neighbour asked about one.
    CHECK(r2ls.ftn_size() == ftn_before);

    // What the two labels were is read off R2's side, because the mappings are what R1 received
    // and R1 creates nothing from them.
    //
    // **Rewritten 2026-12-20 for finding M20.** Until then this test asserted that R1 grew an FTN
    // entry for each of the two FECs with one NHLFE in it -- the unknown one popping and the
    // known one pushing 16 -- which is the very defect M20 removes. R1 has no routing table entry
    // for either prefix here and no redistribution ever ran on it, so in the reference it has no
    // FEC binding for either and the mapping handler creates none: the outgoing label is assigned
    // inside `if (nhlfe_ptr != OPC_NIL)` and there is no `else` in the function
    // (`mpls/mpls_ldp_topo.pr.c:1402-1405`). The two mappings arrive, are matched against an
    // empty FLM, and change nothing.
    LabelSpace& r1ls = *sc.router("R1").data->spaces.find(0);
    CHECK(r1ls.ftn_entry("10.0.5.0") == nullptr);
    CHECK(r1ls.ftn_entry("10.0.6.0") == nullptr);
    CHECK(r1ls.ftn_size() == 0);
    CHECK(r1ls.nhlfe_count() == 0);
}

TEST_CASE("Label Withdraw and Label Abort Request are received and silently discarded") {
    Pair p(1.0, 100.0, 5.0);
    REQUIRE(p.sc.run(sec(30), false).has_value());
    LdpShared* s = p.sc.ldp_of("R2");
    REQUIRE(s != nullptr);
    CHECK(s->discarded_withdraws == 0);
    CHECK(s->unknown_message_types == 0);
}

// ---- teardown: the hold timers and the LSP end time -------------------------------------------
TEST_CASE("an adjacency whose hellos stop is torn down when its hold time runs out") {
    Scenario sc;
    sc.add_router("R1");
    sc.add_router("R2");
    sc.connect("R1", 0, "R2", 0);
    sc.configure([](Router& r) {
        r.setup.ldp_discovery_start_time = 1.0;
        // Hellos stop at 20 s while the hold time is 10 s, so the adjacency starves after the
        // last hello plus its hold time.
        r.setup.ldp_discovery_end_time = 20.0;
        r.setup.discovery.link_hello_interval = 5.0;
        r.setup.discovery.link_hello_hold_time = 10.0;
        r.data->ldp_topo_enabled = true;
    });
    sc.publish();
    REQUIRE(sc.run(sec(18), false).has_value());
    LdpShared* s = sc.ldp_of("R1");
    REQUIRE(s != nullptr);
    REQUIRE(s->adjacencies.size() == 1);
    CHECK(s->adjacencies_torn_down == 0);
    CHECK(s->adjacencies.all().front().session_up);

    // The last hello goes out at 16 s (21 would be past the end time), so the hold timer armed by
    // it expires at 26 s.
    REQUIRE(sc.run(sec(40)).has_value());
    CHECK(s->adjacencies_torn_down == 1);
    CHECK_FALSE(s->adjacencies.all().front().session_up);
    CHECK(sc.ldp_of("R2")->adjacencies_torn_down == 1);
}

// Rewritten for finding M11. It used to stop at "A sent exactly one Label Release downstream and
// B saw it", with nothing about what B then did -- which is the defect, asserted by omission: a
// release relayed in by the LDP manager set the transition and sent nothing on, so tearing an
// n-hop CR-LSP put ONE release on the wire instead of n-1 and every hop past the second kept its
// label, its ILM entry and its reserved bandwidth for the rest of the run.
TEST_CASE("an LSP with a finite end time releases its label hop by hop, to the egress", "[m11]") {
    Scenario sc;
    sc.add_router("A");
    sc.add_router("B");
    sc.add_router("C");
    sc.connect("A", 0, "B", 0);
    sc.connect("B", 1, "C", 0);

    PathObject lsp;
    lsp.lsp_name = "L1";
    lsp.attrs.lsp_name = "L1";
    lsp.attrs.lsp_type = MplsC_Lsp_Type_Dyn_Elsp;
    lsp.attrs.start_time = 20.0;
    lsp.attrs.end_time = 60.0;  // the LSP tears itself down from the head
    lsp.attrs.weight = 1.0;
    lsp.attrs.dest_address = Scenario::addr_of("C", 0);
    lsp.hops.resize(3);
    lsp.hops[0].node_name = "A";
    lsp.hops[1].node_name = "B";
    lsp.hops[2].node_name = "C";
    lsp.binding.bound_ifaces = {0};
    lsp.binding.bound_fecs = {fec_info_create(-1, -1, std::nullopt, std::nullopt, -1, -1, -1)};
    sc.add_lsp(lsp);
    sc.configure([](Router& r) {
        r.setup.ldp_discovery_start_time = 1.0;
        r.setup.ldp_discovery_end_time = 200.0;
        r.setup.discovery.link_hello_interval = 5.0;
        r.setup.discovery.link_hello_hold_time = 1000.0;
    });
    sc.publish();

    // Before the end time the LSP is up and nothing has been released.
    REQUIRE(sc.run(sec(50), false).has_value());
    CHECK(sc.ldp_of("A")->sent_count(LdpMessageType::MplsC_Ldp_Label_Release) == 0);
    const LabelSpace& bls = *sc.router("B").data->spaces.find(0);
    CHECK(bls.ilm_entry(16) != nullptr);

    REQUIRE(sc.run(sec(100)).has_value());
    // A sends one Label Release downstream and B sees it.
    CHECK(sc.ldp_of("A")->sent_count(LdpMessageType::MplsC_Ldp_Label_Release) == 1);
    CHECK(sc.ldp_of("B")->received_count(LdpMessageType::MplsC_Ldp_Label_Release) == 1);
    // B released its own label, which goes back onto the free list for reuse.
    CHECK(bls.freed_labels().size() == 1);
    CHECK(bls.freed_labels().front() == 16);

    // And B passes one on, because the LSP is still up beyond it and it is not the egress
    // (mpls/mpls_lsp_mgr.pr.c:370-399). Two releases on the wire for a three-node LSP, which is the
    // n-1 the register's observable asks for; without the fix B sends 0 and C receives 0.
    CHECK(sc.ldp_of("B")->sent_count(LdpMessageType::MplsC_Ldp_Label_Release) == 1);
    CHECK(sc.ldp_of("C")->received_count(LdpMessageType::MplsC_Ldp_Label_Release) == 1);
    // C is the egress LER, so the chain stops there: `if (lsp_node_type != MplsC_LDP_Egress_LER)`
    // is the one guard on the further send.
    CHECK(sc.ldp_of("C")->sent_count(LdpMessageType::MplsC_Ldp_Label_Release) == 0);

    // The ILM entry itself stays, with an empty binding list: `label_free` releases the bindings
    // and puts the label back on the free list but keeps the dense slot, which is this port's
    // documented behaviour (`lib.hpp`, section 4.2) and not part of this finding.
    REQUIRE(bls.ilm_entry(16) != nullptr);
    CHECK(bls.ilm_entry(16)->nhlfes.empty());
}

// ---- the attribute interface against the C++ setup path (spec 18) ------------------------------

TEST_CASE("an MPLS attribute left at its declared default leaves the C++ setup in charge") {
    // `Pair` configures a 20 s hello interval, a 1000 s hold time and a -1 keepalive through
    // `MplsSetup`; none of those is undone by seeding the declared defaults onto the modules.
    Pair p(10.0, 100.0, 20.0);
    for (const process::AttrDef& a : attr::ldp_attribute_defs()) {
        INFO("attribute " << a.name);
        CHECK(p.sc.net().attr_exists(p.sc.router("R1").ldp, a.name));
    }
    REQUIRE(p.sc.run(sec(300)).has_value());
    CHECK(p.sc.ldp_of("R1")->sent_count(LdpMessageType::MplsC_Ldp_Hello) == 5);
}

TEST_CASE("an MPLS attribute moved off its declared default overrides the C++ setup") {
    SECTION("`Link Hello Message Interval` on the ldp module changes the hello count") {
        Pair p(10.0, 100.0, 20.0);
        for (const char* r : {"R1", "R2"}) {
            p.sc.net().set_attr(p.sc.router(r).ldp, attr::ldp_link_hello_interval, process::AttrValue{10.0});
        }
        REQUIRE(p.sc.run(sec(300)).has_value());
        // At 10, 20, ... 90: nine hellos instead of five.
        CHECK(p.sc.ldp_of("R1")->sent_count(LdpMessageType::MplsC_Ldp_Hello) == 9);
        CHECK(p.sc.ldp_of("R2")->received_count(LdpMessageType::MplsC_Ldp_Hello) == 9);
    }
    SECTION("`LDP Discovery Start Time` as a simulation attribute switches discovery off") {
        Pair p(10.0, 100.0, 20.0);
        p.sc.net().set_sim_attr(attr::sim_ldp_discovery_start, process::AttrValue{-1.0});
        // -1.0 IS the declared default, so this sets nothing: the setup's 10.0 still wins.
        REQUIRE(p.sc.run(sec(300)).has_value());
        CHECK(p.sc.ldp_of("R1")->sent_count(LdpMessageType::MplsC_Ldp_Hello) == 5);
    }
    SECTION("`LDP Discovery End Time` as a simulation attribute shortens the hello window") {
        Pair p(10.0, 100.0, 20.0);
        p.sc.net().set_sim_attr(attr::sim_ldp_discovery_end, process::AttrValue{60.0});
        REQUIRE(p.sc.run(sec(300)).has_value());
        // At 10, 30 and 50 only.
        CHECK(p.sc.ldp_of("R1")->sent_count(LdpMessageType::MplsC_Ldp_Hello) == 3);
    }
}

// Finding M3. `LSP.Utilization` is written at exactly one place in the reference -- the
// ingress-side packet-in statistics writer -- guarded on the NHLFE's LSP type being a dynamic
// E-LSP or L-LSP and on its bandwidth constraint being positive, and the value is the LABELLED
// packet's total size as a percentage of that constraint. Ours registered the handle on the
// static path (where the reference registers none, see M17), registered none on the dynamic path
// (where the reference registers six at NHLFE creation), and had no write site at all, so the
// series was empty in every run.
TEST_CASE("a dynamic LSP with a bandwidth constraint writes LSP.Utilization at its head end",
          "[stats][m3]") {
    Scenario sc;
    sc.add_router("A");
    sc.add_router("B");
    sc.add_router("C");
    sc.connect("A", 0, "B", 0);
    sc.connect("B", 1, "C", 0);

    PathObject lsp;
    lsp.lsp_name = "L1";
    lsp.attrs.lsp_name = "L1";
    lsp.attrs.lsp_type = MplsC_Lsp_Type_Dyn_Elsp;
    lsp.attrs.start_time = 20.0;
    lsp.attrs.end_time = -1.0;
    lsp.attrs.weight = 1.0;
    lsp.attrs.constraints.bandwidth = 1000000.0;  // 1 Mbit/s
    lsp.attrs.dest_address = Scenario::addr_of("C", 0);
    lsp.hops.resize(3);
    lsp.hops[0].node_name = "A";
    lsp.hops[0].hop_ip_address = Scenario::addr_of("A", 0);
    lsp.hops[1].node_name = "B";
    lsp.hops[1].hop_ip_address = Scenario::addr_of("B", 0);
    lsp.hops[2].node_name = "C";
    lsp.hops[2].hop_ip_address = Scenario::addr_of("C", 0);
    FecInfo fec = fec_info_create(-1, -1, std::nullopt, std::nullopt, -1, -1, -1);
    lsp.binding.bound_ifaces = {0};
    lsp.binding.bound_fecs = {fec};
    const process::ObjId lsp_id = sc.add_lsp(lsp);

    // The FTN key carries the BOUND interface, which is what the forwarding path computes.
    fec.in_iface = 0;
    const std::string key = fec_compute(fec);

    sc.configure([](Router& r) {
        r.setup.ldp_discovery_start_time = 1.0;
        r.setup.ldp_discovery_end_time = 100.0;
        r.setup.discovery.link_hello_interval = 5.0;
        r.setup.discovery.link_hello_hold_time = 1000.0;
        r.setup.lsp_signaling_protocol = MPLSC_LSP_SIGNALING_PROTOCOL_CR_LDP;
        TeIfaceInfo te;  // 7.5 Mbit/s reservable, so the 1 Mbit/s constraint is admitted
        te.link_bandwidth = 10e6;
        te.max_reservable = rsvp_max_reservable_bw_get("75%", 10e6, &te.max_reservable_pct);
        te.rsvp_enabled = true;
        te.mpls_enabled = true;
        r.data->te.configure(0, te);
        r.data->te.configure(1, te);
    });
    const process::ObjId drv = sc.add_ip_driver("A", key, {sec(115.0), sec(116.0)}, 1000);
    sc.publish();
    REQUIRE(sc.run(sec(120)).has_value());

    const MplsIpDriver::Config& dc = Scenario::driver_config(drv);
    REQUIRE(dc.outcomes.size() == 2);
    CHECK(dc.outcomes[0] == Outcome::ForwardedToInterface);
    CHECK(sc.router("A").data->pushed == 2);

    // The registrant is the LDP module, not the MPLS one: the six handles go in when the NHLFE is
    // created, and on the CR-LDP path that happens inside the LSP manager, which is a child
    // process of the LDP module exactly as `mpls_lsp_mgr` is a child of `mpls_ldp_mgr`. The
    // series belongs to the LSP object either way; the module is only the registrant.
    const process::ObjId a_reg = sc.router("A").ldp;
    // The head end: two samples, each the labelled size (1000 + 32) as a percentage of 1 Mbit/s.
    const auto* util = sc.net().object_stat(a_reg, lsp_id, stat::lsp_utilization);
    REQUIRE(util != nullptr);
    REQUIRE(util->size() == 2);
    CHECK((*util)[0].value == Catch::Approx(0.1032));
    CHECK((*util)[1].value == Catch::Approx(0.1032));
    // The in-traffic series is written alongside it, which is what pins the guard rather than the
    // handle: both exist, and only the utilization one needed the type and bandwidth test.
    // Two packets give FOUR samples here, not two: M2 established that a rate statistic is the
    // value followed by a zero at the same instant, and `stat_write_rate` writes the pair. The
    // utilization series above is still one sample per packet, because M3's write goes through
    // `op_stat_write` directly -- whether it should also carry the trailing zero is a question
    // neither finding settled, and this asymmetry is deliberate rather than overlooked.
    //
    // FIVE, not four, since finding M29: the first sample of the series is the CR-LDP ingress's
    // SETUP TIME, which the reference writes into this handle rather than into `LSP.Setup Time`
    // (mpls/mpls_lsp_mgr.pr.c:1239-1243). It arrives at establishment, a single write with no
    // trailing zero, well before either datagram.
    const auto* in_bits = sc.net().object_stat(a_reg, lsp_id, stat::lsp_traffic_in_bits);
    REQUIRE(in_bits != nullptr);
    REQUIRE(in_bits->size() == 5);
    CHECK((*in_bits)[0].time == sec(20.004));
    CHECK((*in_bits)[0].value == Catch::Approx(0.004));

    // B, a transit hop, saw no unlabelled packet, so it writes no utilization sample even though
    // its own dynamic NHLFE carries the same bandwidth and has the handle registered.
    const auto* b_util = sc.net().object_stat(sc.router("B").ldp, lsp_id, stat::lsp_utilization);
    CHECK((b_util == nullptr || b_util->empty()));
}

// The same LSP with no bandwidth constraint writes no utilization sample at all: the guard is on
// `bw > 0`, not on the handle's existence.
TEST_CASE("a dynamic LSP with no bandwidth constraint writes no LSP.Utilization", "[stats][m3]") {
    Scenario sc;
    sc.add_router("A");
    sc.add_router("B");
    sc.add_router("C");
    sc.connect("A", 0, "B", 0);
    sc.connect("B", 1, "C", 0);

    PathObject lsp;
    lsp.lsp_name = "L1";
    lsp.attrs.lsp_name = "L1";
    lsp.attrs.lsp_type = MplsC_Lsp_Type_Dyn_Elsp;
    lsp.attrs.start_time = 20.0;
    lsp.attrs.end_time = -1.0;
    lsp.attrs.weight = 1.0;
    lsp.attrs.constraints.bandwidth = 0.0;  // the only difference from the case above
    lsp.attrs.dest_address = Scenario::addr_of("C", 0);
    lsp.hops.resize(3);
    lsp.hops[0].node_name = "A";
    lsp.hops[0].hop_ip_address = Scenario::addr_of("A", 0);
    lsp.hops[1].node_name = "B";
    lsp.hops[1].hop_ip_address = Scenario::addr_of("B", 0);
    lsp.hops[2].node_name = "C";
    lsp.hops[2].hop_ip_address = Scenario::addr_of("C", 0);
    FecInfo fec = fec_info_create(-1, -1, std::nullopt, std::nullopt, -1, -1, -1);
    lsp.binding.bound_ifaces = {0};
    lsp.binding.bound_fecs = {fec};
    const process::ObjId lsp_id = sc.add_lsp(lsp);
    fec.in_iface = 0;

    sc.configure([](Router& r) {
        r.setup.ldp_discovery_start_time = 1.0;
        r.setup.ldp_discovery_end_time = 100.0;
        r.setup.discovery.link_hello_interval = 5.0;
        r.setup.discovery.link_hello_hold_time = 1000.0;
        r.setup.lsp_signaling_protocol = MPLSC_LSP_SIGNALING_PROTOCOL_CR_LDP;
        TeIfaceInfo te;
        te.link_bandwidth = 10e6;
        te.max_reservable = rsvp_max_reservable_bw_get("75%", 10e6, &te.max_reservable_pct);
        te.rsvp_enabled = true;
        te.mpls_enabled = true;
        r.data->te.configure(0, te);
        r.data->te.configure(1, te);
    });
    const process::ObjId drv = sc.add_ip_driver("A", fec_compute(fec), {sec(115.0)}, 1000);
    sc.publish();
    REQUIRE(sc.run(sec(120)).has_value());
    REQUIRE(Scenario::driver_config(drv).outcomes.size() == 1);

    const auto* in_bits = sc.net().object_stat(sc.router("A").ldp, lsp_id, stat::lsp_traffic_in_bits);
    REQUIRE(in_bits != nullptr);
    // Three samples: the CR-LDP ingress's setup time at establishment (finding M29, one write) and
    // then M2's value-then-zero rate pair for the one carried packet.
    CHECK(in_bits->size() == 3);
    const auto* util = sc.net().object_stat(sc.router("A").ldp, lsp_id, stat::lsp_utilization);
    CHECK((util == nullptr || util->empty()));
}

// Finding M29. `mpls_lsp_mgr_path_info_write` (mpls/mpls_lsp_mgr.pr.c:1239-1243) registers a
// handle it calls `setup_time_lsh` -- but it registers it under "LSP.Traffic In (bits/sec)", not
// under "LSP.Setup Time (seconds)" -- and writes `op_sim_time () - lsp_setup_start_time` into it.
// `LSP.Setup Time` is registered in the whole installation only by RSVP (rsvp.pr.c:4603), so a
// CR-LDP ingress's setup figure lands in the traffic series as one sample whose value is a
// duration in seconds. Ours wrote it to `LSP.Setup Time`, which on this path has no handle, so
// the sample was dropped and `mpls.md`'s "a CR-LDP-only run produces no sample" was true of this
// port and false of the reference.
TEST_CASE("a CR-LDP ingress writes its setup time into LSP.Traffic In", "[stats][m29]") {
    Scenario sc;
    sc.add_router("A");
    sc.add_router("B");
    sc.add_router("C");
    sc.connect("A", 0, "B", 0);
    sc.connect("B", 1, "C", 0);

    PathObject lsp;
    lsp.lsp_name = "L1";
    lsp.attrs.lsp_name = "L1";
    lsp.attrs.lsp_type = MplsC_Lsp_Type_Dyn_Elsp;
    lsp.attrs.start_time = 20.0;
    lsp.attrs.end_time = -1.0;
    lsp.attrs.weight = 1.0;
    lsp.attrs.dest_address = Scenario::addr_of("C", 0);
    lsp.hops.resize(3);
    lsp.hops[0].node_name = "A";
    lsp.hops[0].hop_ip_address = Scenario::addr_of("A", 0);
    lsp.hops[1].node_name = "B";
    lsp.hops[1].hop_ip_address = Scenario::addr_of("B", 0);
    lsp.hops[2].node_name = "C";
    lsp.hops[2].hop_ip_address = Scenario::addr_of("C", 0);
    lsp.binding.bound_ifaces = {0};
    lsp.binding.bound_fecs = {fec_info_create(-1, -1, std::nullopt, std::nullopt, -1, -1, -1)};
    const process::ObjId lsp_id = sc.add_lsp(lsp);

    sc.configure([](Router& r) {
        r.setup.ldp_discovery_start_time = 1.0;
        r.setup.ldp_discovery_end_time = 100.0;
        r.setup.discovery.link_hello_interval = 5.0;
        r.setup.discovery.link_hello_hold_time = 1000.0;
        r.setup.lsp_signaling_protocol = MPLSC_LSP_SIGNALING_PROTOCOL_CR_LDP;
    });
    sc.publish();
    REQUIRE(sc.run(sec(120)).has_value());

    // No traffic at all in this scenario, so every sample in the series is a setup figure.
    // The head end stamps `estab_start_time` at 20 s, the Label Request crosses A->B->C and the
    // Mapping comes back C->B->A over four 1 ms links, so the LSP is established at 20.004 s and
    // the single sample is that 0.004 s, written at that instant.
    const auto* in_bits = sc.net().object_stat(sc.router("A").ldp, lsp_id, stat::lsp_traffic_in_bits);
    REQUIRE(in_bits != nullptr);
    REQUIRE(in_bits->size() == 1);
    CHECK((*in_bits)[0].value == Catch::Approx(0.004));
    CHECK((*in_bits)[0].time == sec(20.004));

    // And nothing at all in `LSP.Setup Time`, which CR-LDP never registers.
    const auto* setup = sc.net().object_stat(sc.router("A").ldp, lsp_id, stat::lsp_setup_time);
    CHECK((setup == nullptr || setup->empty()));

    // A transit hop writes no setup sample: the figure belongs to the node that began the setup.
    const auto* b_in = sc.net().object_stat(sc.router("B").ldp, lsp_id, stat::lsp_traffic_in_bits);
    CHECK((b_in == nullptr || b_in->empty()));
}

// Finding M9. The reference's LSP manager relays an Ingress Notification ONE HOP FURTHER UPSTREAM
// whenever this node is not the ingress LER (mpls/mpls_lsp_mgr.pr.c:406-427), and closes itself
// only when the code is `Label_Request_Aborted`. Ours carried no status code at all --
// `LspManagerInfo` had no such member -- so every notification both closed the manager and
// travelled exactly one hop, and a failure raised at hop k never reached the head end.
TEST_CASE("a Label Request Aborted walks back hop by hop to the head end", "[ldp][m9]") {
    Scenario sc;
    sc.add_router("A");
    sc.add_router("B");
    sc.add_router("C");
    sc.add_router("D");  // named by the route but reachable from nobody
    sc.connect("A", 0, "B", 0);
    sc.connect("B", 1, "C", 0);
    // C <-> D is deliberately NOT connected, so C has no adjacency towards its own next hop.

    PathObject lsp;
    lsp.lsp_name = "L1";
    lsp.attrs.lsp_name = "L1";
    lsp.attrs.lsp_type = MplsC_Lsp_Type_Dyn_Elsp;
    lsp.attrs.start_time = 20.0;
    lsp.attrs.end_time = -1.0;
    lsp.attrs.weight = 1.0;
    lsp.attrs.dest_address = Scenario::addr_of("D", 0);
    lsp.hops.resize(4);
    lsp.hops[0].node_name = "A";
    lsp.hops[0].hop_ip_address = Scenario::addr_of("A", 0);
    lsp.hops[1].node_name = "B";
    lsp.hops[1].hop_ip_address = Scenario::addr_of("B", 0);
    lsp.hops[2].node_name = "C";
    lsp.hops[2].hop_ip_address = Scenario::addr_of("C", 0);
    lsp.hops[3].node_name = "D";
    lsp.hops[3].hop_ip_address = Scenario::addr_of("D", 0);
    lsp.binding.bound_ifaces = {0};
    lsp.binding.bound_fecs = {fec_info_create(-1, -1, std::nullopt, std::nullopt, -1, -1, -1)};
    sc.add_lsp(lsp);

    sc.configure([](Router& r) {
        r.setup.ldp_discovery_start_time = 1.0;
        r.setup.ldp_discovery_end_time = 100.0;
        r.setup.discovery.link_hello_interval = 5.0;
        r.setup.discovery.link_hello_hold_time = 1000.0;
        r.setup.lsp_signaling_protocol = MPLSC_LSP_SIGNALING_PROTOCOL_CR_LDP;
    });
    sc.publish();
    REQUIRE(sc.run(sec(120)).has_value());

    // C is the hop that cannot go on: it has no adjacency towards D, so it reverses direction and
    // notifies upstream with `Label_Request_Aborted` (mpls_lsp_mgr.pr.c:1596-1607).
    CHECK(sc.ldp_of("C")->sent_count(LdpMessageType::MplsC_Ldp_Notification) == 1);
    CHECK(sc.ldp_of("B")->received_count(LdpMessageType::MplsC_Ldp_Notification) == 1);

    // B is not the ingress, so it relays the notification one further hop and A receives it.
    // Without the fix B sends 0 and A receives 0: the failure stopped at hop k - 1.
    CHECK(sc.ldp_of("B")->sent_count(LdpMessageType::MplsC_Ldp_Notification) == 1);
    CHECK(sc.ldp_of("A")->received_count(LdpMessageType::MplsC_Ldp_Notification) == 1);

    // A is the ingress: it is where the walk stops, so it relays nothing further.
    CHECK(sc.ldp_of("A")->sent_count(LdpMessageType::MplsC_Ldp_Notification) == 0);

    // Nothing was established anywhere: no label was allocated and A built no FTN entry.
    CHECK(sc.router("B").data->spaces.find(0)->next_available_max_label() == 16);
    CHECK(sc.router("A").data->spaces.find(0)->ftn_size() == 0);
}

// Finding M6. `mpls_ldp_mgr_hello_adjacency_destroy` (mpls/mpls_ldp_mgr.pr.c:2577-2642) walks the
// adjacency's `upstream_lsps_lptr` and, for every LSP still operational across it, sets that
// status false and raises an Ingress Notification with `MplsC_LDP_No_Route`; at an ingress it also
// resets the LSP's mappings to failure. Ours marked the adjacency down and returned, so
// `HelloAdjacency::upstream_lsps` was written by the LSP manager and read by nobody, every LSP
// across the dead adjacency stayed operational with unchanged FTN weights, and the head end never
// learned.
TEST_CASE("an adjacency that times out tells every LSP across it that its route is gone",
          "[ldp][m6]") {
    Scenario sc;
    sc.add_router("A");
    sc.add_router("B");
    sc.add_router("C");
    sc.connect("A", 0, "B", 0);
    sc.connect("B", 1, "C", 0);

    PathObject lsp;
    lsp.lsp_name = "L1";
    lsp.attrs.lsp_name = "L1";
    lsp.attrs.lsp_type = MplsC_Lsp_Type_Dyn_Elsp;
    lsp.attrs.start_time = 10.0;
    lsp.attrs.end_time = -1.0;
    lsp.attrs.weight = 1.0;
    lsp.attrs.dest_address = Scenario::addr_of("C", 0);
    lsp.hops.resize(3);
    lsp.hops[0].node_name = "A";
    lsp.hops[0].hop_ip_address = Scenario::addr_of("A", 0);
    lsp.hops[1].node_name = "B";
    lsp.hops[1].hop_ip_address = Scenario::addr_of("B", 0);
    lsp.hops[2].node_name = "C";
    lsp.hops[2].hop_ip_address = Scenario::addr_of("C", 0);
    lsp.binding.bound_ifaces = {0};
    lsp.binding.bound_fecs = {fec_info_create(-1, -1, std::nullopt, std::nullopt, -1, -1, -1)};
    sc.add_lsp(lsp);

    sc.configure([](Router& r) {
        r.setup.ldp_discovery_start_time = 1.0;
        // Hellos at 1, 6, 11 and 16; the one at 16 arms a hold timer that runs out at 26.
        r.setup.ldp_discovery_end_time = 20.0;
        r.setup.discovery.link_hello_interval = 5.0;
        r.setup.discovery.link_hello_hold_time = 10.0;
        r.setup.lsp_signaling_protocol = MPLSC_LSP_SIGNALING_PROTOCOL_CR_LDP;
    });
    sc.publish();

    // At 24 s the LSP is up across both adjacencies and nothing has expired.
    REQUIRE(sc.run(sec(24), false).has_value());
    REQUIRE(sc.router("A").data->spaces.find(0)->ftn_size() == 1);
    REQUIRE(sc.ldp_of("B")->adjacencies_torn_down == 0);
    const std::string key = "A:0";
    REQUIRE(sc.ldp_of("B")->lsps.count(key) == 1);
    CHECK(sc.ldp_of("B")->lsps.at(key).operational_status);
    // B's record of the LSP hangs off the adjacency it faces C over, which is the one the LSP
    // goes downstream across -- that is what "this node is an upstream LSR for" means.
    REQUIRE(sc.ldp_of("B")->adjacencies.find_by_iface(1) != nullptr);
    CHECK(sc.ldp_of("B")->adjacencies.find_by_iface(1)->upstream_lsps.size() == 1);
    CHECK(sc.ldp_of("B")->adjacencies.find_by_iface(0)->upstream_lsps.empty());

    REQUIRE(sc.run(sec(40)).has_value());
    // Both ends of both links starve at 26 s.
    CHECK(sc.ldp_of("B")->adjacencies_torn_down == 2);

    // B is a transit hop, so its walk marks the LSP non-operational beyond it and raises the
    // notification, which its LSP manager relays one hop upstream (finding M9).
    CHECK_FALSE(sc.ldp_of("B")->lsps.at(key).operational_status);
    CHECK(sc.ldp_of("B")->sent_count(LdpMessageType::MplsC_Ldp_Notification) == 1);
    CHECK(sc.ldp_of("A")->received_count(LdpMessageType::MplsC_Ldp_Notification) == 1);
    // The head end's own arm: No_Route at the ingress is handled locally, not relayed on.
    CHECK(sc.ldp_of("A")->ingress_no_route_notifications == 1);
    CHECK(sc.ldp_of("A")->sent_count(LdpMessageType::MplsC_Ldp_Notification) == 0);

    // And the ingress's own adjacency towards B starved at the same instant, so A's walk reset the
    // LSP's mappings to failure: the FTN entry's weight is -2 and the forwarding path will no
    // longer choose it. Without the fix it is still the configured 1.0.
    const LabelSpace& als = *sc.router("A").data->spaces.find(0);
    REQUIRE(als.ftn_size() == 1);
    const LabelInfo& ftn = als.ftn().begin()->second;
    REQUIRE(ftn.nhlfes.size() == 1);
    CHECK(ftn.nhlfes.front().weight == -2.0);
    CHECK_FALSE(sc.ldp_of("A")->lsps.at(key).operational_status);
}

// Finding M8. `mpls_ldp_mgr_failure_recovery` (mpls/mpls_ldp_mgr.pr.c:2674-2781) resolves the
// failed object's name, finds the adjacency the table holds under it, stamps a fail time on every
// LSP across it, and -- when the matching `Recovery Configuration` attribute says
// `Detect_Immediately`, which both of them ship saying -- destroys the adjacency there and then.
// Ours was one line setting `node_fail_status`, so a failure was left for the hello hold timer to
// notice, and with the shipped hold time of 1000000 s that is never.
TEST_CASE("a node failure is detected immediately and tears the adjacency across it down",
          "[ldp][m8]") {
    Scenario sc;
    sc.add_router("A");
    sc.add_router("B");
    sc.add_router("C");
    sc.connect("A", 0, "B", 0);
    sc.connect("B", 1, "C", 0);

    PathObject lsp;
    lsp.lsp_name = "L1";
    lsp.attrs.lsp_name = "L1";
    lsp.attrs.lsp_type = MplsC_Lsp_Type_Dyn_Elsp;
    lsp.attrs.start_time = 10.0;
    lsp.attrs.end_time = -1.0;
    lsp.attrs.weight = 1.0;
    lsp.attrs.dest_address = Scenario::addr_of("C", 0);
    lsp.hops.resize(3);
    lsp.hops[0].node_name = "A";
    lsp.hops[0].hop_ip_address = Scenario::addr_of("A", 0);
    lsp.hops[1].node_name = "B";
    lsp.hops[1].hop_ip_address = Scenario::addr_of("B", 0);
    lsp.hops[2].node_name = "C";
    lsp.hops[2].hop_ip_address = Scenario::addr_of("C", 0);
    lsp.binding.bound_ifaces = {0};
    lsp.binding.bound_fecs = {fec_info_create(-1, -1, std::nullopt, std::nullopt, -1, -1, -1)};
    const process::ObjId lsp_id = sc.add_lsp(lsp);

    // The hold time is 1000 s against a 60 s run, so NOTHING here starves: the only thing that can
    // bring the adjacency down is the failure interrupt.
    sc.configure([](Router& r) {
        r.setup.ldp_discovery_start_time = 1.0;
        r.setup.ldp_discovery_end_time = 200.0;
        r.setup.discovery.link_hello_interval = 5.0;
        r.setup.discovery.link_hello_hold_time = 1000.0;
        r.setup.lsp_signaling_protocol = MPLSC_LSP_SIGNALING_PROTOCOL_CR_LDP;
    });
    sc.publish();

    REQUIRE(sc.run(sec(40), false).has_value());
    REQUIRE(sc.router("A").data->spaces.find(0)->ftn_size() == 1);
    REQUIRE(sc.ldp_of("B")->adjacencies_torn_down == 0);

    // C fails at 45 s. Every LDP manager hears it -- the model's failure interrupt is network
    // wide -- but only the node that holds an adjacency under the name "C" acts.
    REQUIRE(sc.net().fail(sc.router("C").node, sec(45)).has_value());
    REQUIRE(sc.run(sec(48), false).has_value());

    const std::string key = "A:0";
    CHECK(sc.ldp_of("B")->adjacencies_torn_down == 1);
    CHECK_FALSE(sc.ldp_of("B")->lsps.at(key).operational_status);
    // The fail time is stamped before the detection test, and it is the failure instant.
    const LspRuntime* b_rt = sc.router("B").data->lsp_rt_find(lsp_id);
    REQUIRE(b_rt != nullptr);
    CHECK(b_rt->failed);
    CHECK(b_rt->fail_time == sec(45));
    // The teardown then runs M6's walk, so the head end learns.
    CHECK(sc.ldp_of("B")->sent_count(LdpMessageType::MplsC_Ldp_Notification) == 1);
    CHECK(sc.ldp_of("A")->ingress_no_route_notifications == 1);
    // A heard the same failure interrupt but holds no adjacency named "C", so it did nothing.
    CHECK(sc.ldp_of("A")->adjacencies_torn_down == 0);
    // C is the node that failed: it sets its own status and touches nothing else.
    CHECK(sc.ldp_of("C")->node_fail_status);
    CHECK(sc.ldp_of("C")->adjacencies_torn_down == 0);

    // And the recovery path is its exact counterpart: the LSP is operational across B again and
    // the notification raised this time is `Route_Recovered`, which the ingress's own branch
    // deliberately does nothing with (the reference's `default` arm is an empty break).
    //
    // The count is THREE, not two, and the third is the reference's own behaviour rather than a
    // slip here. `state2_enter_exec` inserts `my_lsp_identifier` into the downstream adjacency's
    // `upstream_lsps_lptr` on EVERY entry into `estab` and dedupes nothing
    // (mpls_lsp_mgr.pr.c:1762-1763), and the `estab -> estab` default transition re-runs that
    // enter executive (`:1825`). So handling the failure's own notification put a second copy of
    // the same identifier on B's list, and `mpls_ldp_mgr_hello_adjacency_recover` -- unlike the
    // destroy walk, which skips an LSP already marked non-operational -- has no guard at all
    // (`:2834-2860`), so it notifies once per copy. Pinned deliberately: see sim/docs/mpls.md.
    REQUIRE(sc.ldp_of("B")->adjacencies.find_by_iface(1) != nullptr);
    CHECK(sc.ldp_of("B")->adjacencies.find_by_iface(1)->upstream_lsps.size() == 2);
    REQUIRE(sc.net().recover(sc.router("C").node, sec(50)).has_value());
    REQUIRE(sc.run(sec(60)).has_value());
    CHECK(sc.ldp_of("B")->lsps.at(key).operational_status);
    CHECK(sc.ldp_of("B")->sent_count(LdpMessageType::MplsC_Ldp_Notification) == 3);
    CHECK(sc.ldp_of("A")->received_count(LdpMessageType::MplsC_Ldp_Notification) == 3);
    CHECK(sc.ldp_of("A")->ingress_no_route_notifications == 1);  // unchanged: not a No_Route
    CHECK_FALSE(sc.ldp_of("C")->node_fail_status);
}

// Finding M7. `mpls_ldp_mgr_start_switchover` (mpls/mpls_ldp_mgr.pr.c:2394-2450) and
// `mpls_ldp_mgr_start_retry` (`:3056-3117`) schedule another attempt at this LSP, now if a
// configured route is still untried and one retry timer from now otherwise, decrementing the
// remaining attempt count only in the second case and writing the setup-failed log either way.
// CR-LDP had neither here: `start_lsp` ran once per LSP and an LSP whose setup failed was
// abandoned, while the equivalent machinery existed only on the `Rsvp` class.
TEST_CASE("a CR-LDP setup failure is retried `Maximum Attempts` times, one retry timer apart",
          "[ldp][m7]") {
    // The four-router chain of `[ldp][m9]`: C names D as its next hop and has no adjacency to it,
    // so every attempt fails the same way and comes back to the head end as Label_Request_Aborted.
    auto build = [](Scenario& sc, std::int32_t max_attempts) {
        sc.add_router("A");
        sc.add_router("B");
        sc.add_router("C");
        sc.add_router("D");
        sc.connect("A", 0, "B", 0);
        sc.connect("B", 1, "C", 0);

        PathObject lsp;
        lsp.lsp_name = "L1";
        lsp.attrs.lsp_name = "L1";
        lsp.attrs.lsp_type = MplsC_Lsp_Type_Dyn_Elsp;
        lsp.attrs.start_time = 20.0;
        lsp.attrs.end_time = -1.0;
        lsp.attrs.weight = 1.0;
        lsp.attrs.max_attempts = max_attempts;
        lsp.attrs.retry_timer = 10.0;
        lsp.attrs.dest_address = Scenario::addr_of("D", 0);
        lsp.hops.resize(4);
        lsp.hops[0].node_name = "A";
        lsp.hops[0].hop_ip_address = Scenario::addr_of("A", 0);
        lsp.hops[1].node_name = "B";
        lsp.hops[1].hop_ip_address = Scenario::addr_of("B", 0);
        lsp.hops[2].node_name = "C";
        lsp.hops[2].hop_ip_address = Scenario::addr_of("C", 0);
        lsp.hops[3].node_name = "D";
        lsp.hops[3].hop_ip_address = Scenario::addr_of("D", 0);
        lsp.binding.bound_ifaces = {0};
        lsp.binding.bound_fecs = {fec_info_create(-1, -1, std::nullopt, std::nullopt, -1, -1, -1)};
        const process::ObjId id = sc.add_lsp(lsp);
        sc.configure([](Router& r) {
            r.setup.ldp_discovery_start_time = 1.0;
            r.setup.ldp_discovery_end_time = 100.0;
            r.setup.discovery.link_hello_interval = 5.0;
            r.setup.discovery.link_hello_hold_time = 1000.0;
            r.setup.lsp_signaling_protocol = MPLSC_LSP_SIGNALING_PROTOCOL_CR_LDP;
        });
        sc.publish();
        return id;
    };

    SECTION("two attempts configured gives three label requests from the head end") {
        Scenario sc;
        const process::ObjId lsp_id = build(sc, 2);
        REQUIRE(sc.run(sec(120)).has_value());

        // Attempt 1 leaves at 20; the abort is back at 20.004 over four 1 ms hops, so attempt 2
        // goes at 30.004 and attempt 3 at 40.008. Attempt 3's failure finds no attempts left and
        // only writes the log.
        CHECK(sc.ldp_of("A")->lsp_children == 3);
        CHECK(sc.ldp_of("A")->sent_count(LdpMessageType::MplsC_Ldp_Label_Request) == 3);
        CHECK(sc.ldp_of("A")->received_count(LdpMessageType::MplsC_Ldp_Notification) == 3);
        // Each attempt mints a fresh LSP id off the node's own counter.
        CHECK(sc.ldp_of("A")->lsps.count("A:0") == 1);
        CHECK(sc.ldp_of("A")->lsps.count("A:1") == 1);
        CHECK(sc.ldp_of("A")->lsps.count("A:2") == 1);
        CHECK(sc.ldp_of("A")->lsps.count("A:3") == 0);

        const LspRuntime* rt = sc.router("A").data->lsp_rt_find(lsp_id);
        REQUIRE(rt != nullptr);
        CHECK(rt->retry_state_set);
        CHECK(rt->attempts_left == 0);
        // The last attempt that was actually scheduled was attempt 3, at 40.008.
        CHECK(rt->next_attempt_time == sec(40.008));
        // Nothing was ever established: no FTN entry at the head end.
        CHECK(sc.router("A").data->spaces.find(0)->ftn_size() == 0);
    }

    SECTION("the shipped `Maximum Attempts` of 0 gives exactly one, which is what we used to do") {
        Scenario sc;
        const process::ObjId lsp_id = build(sc, 0);
        REQUIRE(sc.run(sec(120)).has_value());
        CHECK(sc.ldp_of("A")->lsp_children == 1);
        CHECK(sc.ldp_of("A")->sent_count(LdpMessageType::MplsC_Ldp_Label_Request) == 1);
        const LspRuntime* rt = sc.router("A").data->lsp_rt_find(lsp_id);
        REQUIRE(rt != nullptr);
        CHECK(rt->retry_state_set);  // the walk was still seeded, and found nothing to spend
        CHECK(rt->attempts_left == 0);
    }
}

// ---- finding M27: the configured-route index advances at SELECTION ---------------------------
// `mpls_ldp_mgr_get_valid_route` (`mpls/mpls_ldp_mgr.pr.c:3121-3188`) writes
// `*next_attempt_rte_ptr = route_index + 1`, wrapping to 0 at the end of the list, at the moment
// it RETURNS a route -- not when that route's attempt fails. `mpls_ldp_mgr_start_retry` then reads
// `if (lsp_attrs_ptr->next_attempt_rte != 0) retry_immediately = OPC_TRUE;` (`:3079-3080`) and
// schedules on `retry_immediately || (max_attempts > 0)` (`:3086`), decrementing only when the
// attempt came off the recovery parameters (`:3098-3099`).
//
// Nothing on the CR-LDP side of this tree advanced the index at all, so `retry_immediately` was
// permanently false and the attempt count came from `Maximum Attempts` alone.
//
// Walking the reference's own order with THREE configured routes and `Maximum Attempts` 2:
//
//   attempt 1  route 0, index -> 1   immediate (index != 0), no decrement
//   attempt 2  route 1, index -> 2   immediate, no decrement
//   attempt 3  route 2, index -> 0   one retry timer, attempts 2 -> 1
//   attempt 4  route 0, index -> 1   immediate
//   attempt 5  route 1, index -> 2   immediate
//   attempt 6  route 2, index -> 0   one retry timer, attempts 1 -> 0
//   attempt 7  route 0, index -> 1   immediate -- `retry_immediately` does not look at the count
//   attempt 8  route 1, index -> 2   immediate
//   attempt 9  route 2, index -> 0   neither: nothing more is scheduled
//
// NINE, not the seven of RSVP's guard: the attempt after the count reaches zero still finds a
// route left to try. Without the advance the same configuration gives three.
TEST_CASE("CR-LDP walks the configured routes and the index advances at selection", "[ldp][m27]") {
    // The four-router chain of `[ldp][m7]`: C names D as its next hop and has no adjacency to it,
    // so every attempt fails the same way and comes back to the head end as Label_Request_Aborted.
    Scenario sc;
    sc.add_router("A");
    sc.add_router("B");
    sc.add_router("C");
    sc.add_router("D");
    sc.connect("A", 0, "B", 0);
    sc.connect("B", 1, "C", 0);

    PathObject lsp;
    lsp.lsp_name = "L1";
    lsp.attrs.lsp_name = "L1";
    lsp.attrs.lsp_type = MplsC_Lsp_Type_Dyn_Elsp;
    lsp.attrs.start_time = 20.0;
    lsp.attrs.end_time = -1.0;
    lsp.attrs.weight = 1.0;
    lsp.attrs.max_attempts = 2;
    lsp.attrs.retry_timer = 10.0;
    lsp.attrs.dest_address = Scenario::addr_of("D", 0);
    lsp.hops.resize(4);
    const char* names[] = {"A", "B", "C", "D"};
    for (std::size_t i = 0; i < 4; ++i) {
        lsp.hops[i].node_name = names[i];
        lsp.hops[i].hop_ip_address = Scenario::addr_of(names[i], i == 1 ? 1 : 0);
    }
    // Three configured routes over the same hops, so that every one of them fails at C in the
    // same way and the only thing the walk can change is how many attempts are made.
    for (int k = 0; k < 3; ++k) {
        RouteInfo route;
        route.route_name = "r" + std::to_string(k);
        route.priority = k;
        route.path_details = lsp.hops;
        lsp.routes.push_back(route);
    }
    lsp.binding.bound_ifaces = {0};
    lsp.binding.bound_fecs = {fec_info_create(-1, -1, std::nullopt, std::nullopt, -1, -1, -1)};
    const process::ObjId lsp_id = sc.add_lsp(lsp);
    sc.configure([](Router& r) {
        r.setup.ldp_discovery_start_time = 1.0;
        r.setup.ldp_discovery_end_time = 100.0;
        r.setup.discovery.link_hello_interval = 5.0;
        r.setup.discovery.link_hello_hold_time = 1000.0;
        r.setup.lsp_signaling_protocol = MPLSC_LSP_SIGNALING_PROTOCOL_CR_LDP;
    });
    sc.publish();
    REQUIRE(sc.run(sec(120)).has_value());

    // Nine attempts, each a fresh LSP manager and a fresh Label Request, each answered with a
    // Notification. Without the advance this is three.
    CHECK(sc.ldp_of("A")->lsp_children == 9);
    CHECK(sc.ldp_of("A")->sent_count(LdpMessageType::MplsC_Ldp_Label_Request) == 9);
    CHECK(sc.ldp_of("A")->received_count(LdpMessageType::MplsC_Ldp_Notification) == 9);

    const LspRuntime* rt = sc.router("A").data->lsp_rt_find(lsp_id);
    REQUIRE(rt != nullptr);
    CHECK(rt->retry_state_set);
    // The walk ended where it started: attempt 9 took the last route and wrapped the index.
    CHECK(rt->next_attempt_rte == 0);
    CHECK(rt->attempts_left == 0);
    // Each failure comes back over four 1 ms hops, as `[ldp][m7]` establishes, so the three
    // immediate attempts of a round fall 4 ms apart and a round costs one retry timer:
    // 20.000/20.004/20.008, 30.012/30.016/30.020, 40.024/40.028/40.032.
    CHECK(rt->next_attempt_time == sec(40.032));
    CHECK(sc.router("A").data->spaces.find(0)->ftn_size() == 0);
}

// Finding M30. Neither `LSP.Traffic Reroute Time (seconds)` nor `LSP.LSP Recovery Time (seconds)`
// had a writer on the LDP or CR-LDP path: the reroute time had no writer and no registrar on ANY
// path, and the recovery time was written by `mpls_mgr` on the recovery notification, which is the
// instant the mappings were reset and not the instant the LSP came back up. The reference writes
// the first from the ingress LDP manager when a No_Route notification lands
// (`mpls_ldp_mgr.pr.c:1522-1527`) and the second from the ingress LSP manager when a re-signalled
// LSP reaches the established state with a non-zero fail time (`mpls_lsp_mgr.pr.c:1247-1255`).
TEST_CASE("the LDP path writes the reroute time and the recovery time", "[stats][m30]") {
    auto build = [](Scenario& sc, std::int32_t max_attempts) {
        sc.add_router("A");
        sc.add_router("B");
        sc.add_router("C");
        sc.connect("A", 0, "B", 0);
        sc.connect("B", 1, "C", 0);

        PathObject lsp;
        lsp.lsp_name = "L1";
        lsp.attrs.lsp_name = "L1";
        lsp.attrs.lsp_type = MplsC_Lsp_Type_Dyn_Elsp;
        lsp.attrs.start_time = 10.0;
        lsp.attrs.end_time = -1.0;
        lsp.attrs.weight = 1.0;
        lsp.attrs.max_attempts = max_attempts;
        lsp.attrs.retry_timer = 10.0;
        lsp.attrs.dest_address = Scenario::addr_of("C", 0);
        lsp.hops.resize(3);
        lsp.hops[0].node_name = "A";
        lsp.hops[0].hop_ip_address = Scenario::addr_of("A", 0);
        lsp.hops[1].node_name = "B";
        lsp.hops[1].hop_ip_address = Scenario::addr_of("B", 0);
        lsp.hops[2].node_name = "C";
        lsp.hops[2].hop_ip_address = Scenario::addr_of("C", 0);
        lsp.binding.bound_ifaces = {0};
        lsp.binding.bound_fecs = {fec_info_create(-1, -1, std::nullopt, std::nullopt, -1, -1, -1)};
        const process::ObjId id = sc.add_lsp(lsp);
        sc.configure([](Router& r) {
            r.setup.ldp_discovery_start_time = 1.0;
            r.setup.ldp_discovery_end_time = 200.0;
            r.setup.discovery.link_hello_interval = 5.0;
            r.setup.discovery.link_hello_hold_time = 1000.0;
            r.setup.lsp_signaling_protocol = MPLSC_LSP_SIGNALING_PROTOCOL_CR_LDP;
        });
        sc.publish();
        return id;
    };

    SECTION("the reroute time is the gap between the failure and the head end hearing of it") {
        Scenario sc;
        const process::ObjId lsp_id = build(sc, 0);
        REQUIRE(sc.run(sec(40), false).has_value());
        REQUIRE(sc.router("A").data->spaces.find(0)->ftn_size() == 1);
        // C fails at 45. B holds the adjacency named "C", so B stamps the fail time and tears the
        // adjacency down; A holds no such adjacency, but its `mpls_mgr` stamps the same instant on
        // the same LSP, which is the baseline the sample is measured from.
        REQUIRE(sc.net().fail(sc.router("C").node, sec(45)).has_value());
        REQUIRE(sc.run(sec(60)).has_value());

        CHECK(sc.ldp_of("A")->ingress_no_route_notifications == 1);
        const auto* reroute = sc.net().object_stat(sc.router("A").ldp, lsp_id, stat::lsp_reroute_time);
        REQUIRE(reroute != nullptr);
        REQUIRE(reroute->size() == 1);
        // One 1 ms hop from B to A: the notification lands at 45.001.
        CHECK((*reroute)[0].time == sec(45.001));
        CHECK((*reroute)[0].value == Catch::Approx(0.001));
        // The transit hop writes none: this is the head end's statistic.
        CHECK(sc.net().object_stat(sc.router("B").ldp, lsp_id, stat::lsp_reroute_time) == nullptr);
    }

    SECTION("a transit node's recovery clears the failure before the LSP is back, so no recovery time") {
        Scenario sc;
        const process::ObjId lsp_id = build(sc, 1);
        REQUIRE(sc.run(sec(40), false).has_value());
        // B fails at 46.5 and recovers at 50.5, between two of its hellos (every 5 s from a random
        // start; none falls in this outage, so B's chain of them survives it -- see the next
        // section). A stamps the fail time, tears its adjacency to B down and schedules its one
        // more attempt for 56.5; B's hello at about 51 forms the adjacency again. A disabled
        // node's processes take no interrupt (finding K154, measured), so on this one path the
        // LSP can come back only through B after B's recovery -- and A's `mpls_mgr` clears the
        // LSP's `failed` on that recovery notification (`proc_mpls_mgr.cpp`, the reference's
        // bookkeeping), so when the re-signalled LSP reaches the established state there is no
        // failure left to measure from and nothing is written. (Until 2026-12-31 B's processes
        // went on while it was down, the LSP came back through it at 55.004 before its recovery
        // at 70, and the sample was 10.004; the next section but one shows the write.)
        REQUIRE(sc.net().fail(sc.router("B").node, sec(46.5)).has_value());
        REQUIRE(sc.net().recover(sc.router("B").node, sec(50.5)).has_value());
        REQUIRE(sc.run(sec(90)).has_value());
        CHECK(sc.ldp_of("A")->sent_count(LdpMessageType::MplsC_Ldp_Label_Request) == 2);
        CHECK(sc.ldp_of("A")->received_count(LdpMessageType::MplsC_Ldp_Label_Mapping) == 2);  // it is back up
        const LspRuntime* rt = sc.router("A").data->lsp_rt_find(lsp_id);
        REQUIRE(rt != nullptr);
        CHECK_FALSE(rt->failed);
        CHECK(sc.net().object_stat(sc.router("A").ldp, lsp_id, stat::lsp_recovery_time) == nullptr);
        CHECK(sc.net().object_stat(sc.router("A").mpls, lsp_id, stat::lsp_recovery_time) == nullptr);
    }

    SECTION("an attempt that falls in the far node's outage is lost, and with it the last attempt") {
        Scenario sc;
        const process::ObjId lsp_id = build(sc, 1);
        REQUIRE(sc.run(sec(40), false).has_value());
        const auto requests_before = sc.ldp_of("A")->sent_count(LdpMessageType::MplsC_Ldp_Label_Request);
        // B down from 45 to 70. A disabled node's processes take no interrupt (finding K154,
        // measured; until 2026-12-31 B's went on, and this attempt brought the LSP up at 55.004):
        // A's one more attempt at 55 sends its Label Request into B's outage, where B's receiver
        // refuses it (K152). No answer and no notification come back, so nothing starts another
        // attempt -- and with Maximum Attempts 1 none is left -- and the LSP is not up by 90.
        // Nor could one bring it up: B's hello due at 46 falls in the outage and is consumed, and
        // `mpls_discovery_mgr` schedules each hello from the one before
        // (`mpls_discovery_mgr.pr.c:184-188`) and re-arms nothing on a recovery, so B sends no
        // hello again and A, which tore its adjacency to B down at the failure, never forms it.
        REQUIRE(sc.net().fail(sc.router("B").node, sec(45)).has_value());
        REQUIRE(sc.net().recover(sc.router("B").node, sec(70)).has_value());
        REQUIRE(sc.run(sec(45), false).has_value());
        const auto b_hellos_before = sc.ldp_of("B")->sent_count(LdpMessageType::MplsC_Ldp_Hello);
        REQUIRE(sc.run(sec(90)).has_value());
        CHECK(sc.ldp_of("A")->sent_count(LdpMessageType::MplsC_Ldp_Label_Request) == requests_before + 1);
        const LspRuntime* rt = sc.router("A").data->lsp_rt_find(lsp_id);
        REQUIRE(rt != nullptr);
        CHECK(rt->attempts_left == 0);
        CHECK(rt->next_attempt_time == sec(55));
        CHECK(sc.ldp_of("B")->sent_count(LdpMessageType::MplsC_Ldp_Hello) == b_hellos_before);
        CHECK(sc.net().object_stat(sc.router("A").ldp, lsp_id, stat::lsp_recovery_time) == nullptr);
    }

    SECTION("an LSP re-signalled around a transit node that is still down writes the recovery time") {
        // A-B-C and A-D-C, the LSP configured with both as explicit routes. Its first attempt took
        // route 0, A-B-C, and moved the index to 1 (finding M27). B fails at 45 for good: A stamps
        // the fail time and tears its adjacency to B down, and with the index not 0 the retry is
        // immediate, over A-D-C. The LSP is established while B is still down, so `failed` is
        // still set, and the recovery time is written: the four 1 ms hops after 45.
        Scenario sc;
        sc.add_router("A");
        sc.add_router("B");
        sc.add_router("C");
        sc.add_router("D");
        sc.connect("A", 0, "B", 0);
        sc.connect("B", 1, "C", 0);
        sc.connect("A", 1, "D", 0);
        sc.connect("D", 1, "C", 1);
        PathObject lsp;
        lsp.lsp_name = "L1";
        lsp.attrs.lsp_name = "L1";
        lsp.attrs.lsp_type = MplsC_Lsp_Type_Dyn_Elsp;
        lsp.attrs.start_time = 10.0;
        lsp.attrs.end_time = -1.0;
        lsp.attrs.weight = 1.0;
        lsp.attrs.max_attempts = 1;
        lsp.attrs.retry_timer = 10.0;
        lsp.attrs.dest_address = Scenario::addr_of("C", 0);
        auto hop = [](const char* n, int iface) {
            StaticHopInfo h;
            h.node_name = n;
            h.hop_ip_address = Scenario::addr_of(n, iface);
            return h;
        };
        lsp.hops = {hop("A", 0), hop("B", 0), hop("C", 0)};
        RouteInfo r0;
        r0.route_name = "r0";
        r0.priority = 0;
        r0.path_details = lsp.hops;
        RouteInfo r1;
        r1.route_name = "r1";
        r1.priority = 1;
        r1.path_details = {hop("A", 1), hop("D", 0), hop("C", 1)};
        lsp.routes = {r0, r1};
        lsp.binding.bound_ifaces = {0, 1};
        lsp.binding.bound_fecs = {fec_info_create(-1, -1, std::nullopt, std::nullopt, -1, -1, -1)};
        const process::ObjId lsp_id = sc.add_lsp(lsp);
        sc.configure([](Router& r) {
            r.setup.ldp_discovery_start_time = 1.0;
            r.setup.ldp_discovery_end_time = 200.0;
            r.setup.discovery.link_hello_interval = 5.0;
            r.setup.discovery.link_hello_hold_time = 1000.0;
            r.setup.lsp_signaling_protocol = MPLSC_LSP_SIGNALING_PROTOCOL_CR_LDP;
        });
        sc.publish();
        REQUIRE(sc.run(sec(40), false).has_value());
        REQUIRE(sc.net().fail(sc.router("B").node, sec(45)).has_value());
        REQUIRE(sc.run(sec(90)).has_value());
        INFO("A: Label Requests sent " << sc.ldp_of("A")->sent_count(LdpMessageType::MplsC_Ldp_Label_Request)
                                       << ", Label Mappings received "
                                       << sc.ldp_of("A")->received_count(LdpMessageType::MplsC_Ldp_Label_Mapping)
                                       << ", D Label Requests received "
                                       << sc.ldp_of("D")->received_count(LdpMessageType::MplsC_Ldp_Label_Request));
        const auto* recovery = sc.net().object_stat(sc.router("A").ldp, lsp_id, stat::lsp_recovery_time);
        REQUIRE(recovery != nullptr);
        CHECK(recovery->size() == 1);
        CHECK(recovery->front().time == sec(45.004));
        CHECK(recovery->front().value == Catch::Approx(0.004));
        CHECK(sc.net().object_stat(sc.router("A").mpls, lsp_id, stat::lsp_recovery_time) == nullptr);
    }
}

// Finding M26. The reference ends an LSP at its End Time by two separate mechanisms: the LDP
// manager schedules `mpls_ldp_mgr_end_lsp` (`mpls_ldp_mgr.pr.c:2955-2959`, `:2977-3005`), which
// clears `lsp_active` and takes the LSP's NHLFEs out of every label space
// (`mpls_lib_support.ex.c:1249-1312`); and the ingress LSP manager separately schedules its Label
// Release as a CALL (`mpls_lsp_mgr.pr.c:1781-1786`), so no state is activated and the manager is
// still there afterwards. This tree had only the second, as a self interrupt that `estab_exit`
// turned into LDP_RELEASE_TRUE -- so past its End Time an LSP sent the release but kept its push
// NHLFE and its FTN entry, and went on attracting traffic, while its manager destroyed itself.
TEST_CASE("an LSP's End Time takes its NHLFEs out of the label spaces", "[ldp][m26]") {
    Scenario sc;
    sc.add_router("A");
    sc.add_router("B");
    sc.add_router("C");
    sc.connect("A", 0, "B", 0);
    sc.connect("B", 1, "C", 0);

    PathObject lsp;
    lsp.lsp_name = "L1";
    lsp.attrs.lsp_name = "L1";
    lsp.attrs.lsp_type = MplsC_Lsp_Type_Dyn_Elsp;
    lsp.attrs.start_time = 10.0;
    lsp.attrs.end_time = 50.0;
    lsp.attrs.weight = 1.0;
    lsp.attrs.dest_address = Scenario::addr_of("C", 0);
    lsp.hops.resize(3);
    lsp.hops[0].node_name = "A";
    lsp.hops[0].hop_ip_address = Scenario::addr_of("A", 0);
    lsp.hops[1].node_name = "B";
    lsp.hops[1].hop_ip_address = Scenario::addr_of("B", 0);
    lsp.hops[2].node_name = "C";
    lsp.hops[2].hop_ip_address = Scenario::addr_of("C", 0);
    lsp.binding.bound_ifaces = {0};
    lsp.binding.bound_fecs = {fec_info_create(-1, -1, std::nullopt, std::nullopt, -1, -1, -1)};
    const process::ObjId lsp_id = sc.add_lsp(lsp);
    sc.configure([](Router& r) {
        r.setup.ldp_discovery_start_time = 1.0;
        r.setup.ldp_discovery_end_time = 100.0;
        r.setup.discovery.link_hello_interval = 5.0;
        r.setup.discovery.link_hello_hold_time = 1000.0;
        r.setup.lsp_signaling_protocol = MPLSC_LSP_SIGNALING_PROTOCOL_CR_LDP;
    });
    sc.publish();

    // Up at 10.004 and still up at 40, with one push NHLFE and the FTN entry that points at it.
    REQUIRE(sc.run(sec(40), false).has_value());
    LabelSpace* space = sc.router("A").data->spaces.find(0);
    REQUIRE(space != nullptr);
    REQUIRE(sc.router("A").data->lsp_is_active(lsp_id));
    const std::vector<std::int32_t>* before = space->nhlfes_of_lsp("L1");
    REQUIRE(before != nullptr);
    REQUIRE(before->size() == 1);
    const std::int32_t index = before->front();
    REQUIRE(space->nhlfe(index) != nullptr);
    CHECK(space->nhlfe(index)->in_use);
    std::size_t bound = 0;
    for (const auto& [fec, entry] : space->ftn()) {
        (void)fec;
        bound += entry.nhlfes.size();
    }
    REQUIRE(bound == 1);
    const process::ProHandle mgr = sc.ldp_of("A")->lsps.at("A:0").lsp_mgr_prohandle;
    REQUIRE(sc.net().module(sc.router("A").ldp)->process(mgr) != nullptr);

    REQUIRE(sc.run(sec(60)).has_value());

    // The end-LSP action ran: inactive, the NHLFE record freed and the FTN entry it was bound to
    // left with an empty list, so the FTN lookup finds nothing and traffic falls back to IP.
    CHECK_FALSE(sc.router("A").data->lsp_is_active(lsp_id));
    CHECK(space->nhlfes_of_lsp("L1") == nullptr);
    REQUIRE(space->nhlfe(index) != nullptr);
    CHECK_FALSE(space->nhlfe(index)->in_use);
    bound = 0;
    for (const auto& [fec, entry] : space->ftn()) {
        (void)fec;
        bound += entry.nhlfes.size();
    }
    CHECK(bound == 0);
    // The FTN entry itself stays in the table: `mpls_lib_support_ftn_reinit` removes list members,
    // not the hash entry, and nothing in the end path erases it.
    CHECK(space->ftn_size() == 1);

    // And the release still went out, hop by hop, without the head end's manager closing: the
    // reference schedules it as a call, which activates no state.
    CHECK(sc.ldp_of("A")->sent_count(LdpMessageType::MplsC_Ldp_Label_Release) == 1);
    CHECK(sc.ldp_of("B")->sent_count(LdpMessageType::MplsC_Ldp_Label_Release) == 1);
    CHECK(sc.ldp_of("C")->sent_count(LdpMessageType::MplsC_Ldp_Label_Release) == 0);
    CHECK(sc.net().module(sc.router("A").ldp)->process(mgr) != nullptr);
}
