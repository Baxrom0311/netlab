// The RSVP-TE process on real networks: the refresh jitter, the state lifetimes, the label
// distribution of a three-hop LSP, the retry policy and admission control.
// Acceptance tests 26, 27, 29, 30, 31, 36.
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <array>

#include "mplsnet.hpp"

using namespace netlab;
using namespace netlab::mpls;
using namespace netlab::mpls::testing;
using Catch::Approx;
namespace r = netlab::mpls::rsvp;

namespace {

// A chain of `n` routers, A, B, C ... each link using the interface indices 0 (towards the
// previous router) and 1 (towards the next one), and one dynamic LSP from the first to the last.
struct Chain {
    Scenario sc;
    std::vector<std::string> names;
    process::ObjId lsp_objid = process::kInvalidObjId;

    explicit Chain(std::size_t n, double bandwidth = 0, double start_time = 20.0, bool jitter = false,
                   double end_time = -1.0) {
        for (std::size_t i = 0; i < n; ++i) {
            names.push_back(std::string(1, static_cast<char>('A' + i)));
            sc.add_router(names.back());
        }
        for (std::size_t i = 0; i + 1 < n; ++i) sc.connect(names[i], 1, names[i + 1], 0);

        PathObject lsp;
        lsp.lsp_name = "L1";
        lsp.attrs.lsp_name = "L1";
        lsp.attrs.lsp_type = MplsC_Lsp_Type_Dyn_Elsp;
        lsp.attrs.start_time = start_time;
        lsp.attrs.end_time = end_time;
        lsp.attrs.weight = 1.0;
        lsp.attrs.retry_timer = 45.0;
        lsp.attrs.max_attempts = 0;
        lsp.attrs.constraints.bandwidth = bandwidth;
        lsp.attrs.dest_address = Scenario::addr_of(names.back(), 0);
        lsp.attrs.source_address = Scenario::addr_of(names.front(), 1);
        lsp.hops.resize(n);
        for (std::size_t i = 0; i < n; ++i) {
            lsp.hops[i].node_name = names[i];
            lsp.hops[i].hop_ip_address = Scenario::addr_of(names[i], i == 0 ? 1 : 0);
        }
        lsp.binding.bound_ifaces = {0};
        lsp.binding.bound_fecs = {fec_info_create(-1, -1, std::nullopt, std::nullopt, -1, -1, -1)};
        lsp_objid = sc.add_lsp(lsp);

        sc.configure([&](Router& rt) {
            rt.setup.lsp_signaling_protocol = MPLSC_LSP_SIGNALING_PROTOCOL_RSVP;
            rt.setup.rsvp_refresh_interval = 30.0;
            rt.setup.rsvp_lifetime_multiplier = 3.0;
            rt.setup.rsvp_blockade_multiplier = 1.0;
            rt.setup.rsvp_jitter = jitter;
            rt.data->gateway = true;
        });
        sc.publish();
    }
};

// 7.5 Mbit/s reservable on both interfaces of every node of the chain, i.e. 75 % of a 10 Mbit/s
// link, so a 3 Mbit/s LSP fits twice and the reserved figure can be read back.
void reservable_everywhere(Chain& c) {
    for (const std::string& name : c.names) {
        TeIfaceInfo te;
        te.link_bandwidth = 10e6;
        te.max_reservable = rsvp_max_reservable_bw_get("75%", 10e6, &te.max_reservable_pct);
        te.rsvp_enabled = true;
        te.mpls_enabled = true;
        c.sc.router(name).data->te.configure(0, te);
        c.sc.router(name).data->te.configure(1, te);
    }
}

// A one-event process that builds a packet inside its own event and delivers it to another
// module's input stream. A test cannot do that itself: a delivery needs an execution context, so
// the replay of a message has to happen from inside the simulation like any other send.
class Injector final : public process::Process {
public:
    struct Shared {
        SimTime at{};
        process::ObjId target = process::kInvalidObjId;
        int instrm = 0;
        // Builds the packet at `at`, with the network to read live state from.
        std::function<packet::Packet(process::Network&, SimTime, packet::PacketIdGenerator&)> build;
        std::size_t delivered = 0;
    };
    static Shared& shared() {
        static Shared s;
        return s;
    }

    const process::FsmDef& fsm() const override {
        static const process::FsmDef def = [] {
            process::FsmDef d;
            d.model = "rsvp_injector";
            d.initial = "init";
            d.states = {{"init", true, "init", "", ""}, {"wait", false, "", "wait", ""}};
            d.transitions = {{"init", "wait", "default", "", "tr_0"}, {"wait", "wait", "", "", "tr_1"}};
            d.intrpts.begsim = true;
            return d;
        }();
        return def;
    }
    void bind(process::Binder& b) override {
        b.exec("init", &Injector::init_enter);
        b.exec("wait", &Injector::wait_exit);
    }

private:
    void init_enter() { (void)process::kp::op_intrpt_schedule_self(shared().at, 1); }
    void wait_exit() {
        Shared& s = shared();
        if (intrpt().type != process::IntrptType::Self || !s.build) return;
        packet::Packet pk = s.build(module().network(), module().now(),
                                    module().network().packet_ids(module().partition()));
        if (!pk.valid()) return;
        const auto r = process::kp::op_pk_deliver(std::move(pk), s.target, s.instrm);
        if (r.has_value()) ++s.delivered;
    }
};

// The Rsvp process of one router, read from the live module.
Rsvp* live_rsvp(process::Network& net, process::ObjId module) {
    process::ProcessorModule* m = net.module(module);
    if (m == nullptr) return nullptr;
    return dynamic_cast<Rsvp*>(m->process(m->root()));
}

}  // namespace

// Acceptance test 26.
TEST_CASE("acceptance 26: the refresh interval is jittered once per node into [15, 45)") {
    Scenario sc;
    constexpr int kNodes = 64;
    for (int i = 0; i < kNodes; ++i) sc.add_router("R" + std::to_string(i));
    sc.connect("R0", 1, "R1", 0);
    PathObject lsp;
    lsp.lsp_name = "L1";
    lsp.attrs.lsp_name = "L1";
    lsp.attrs.lsp_type = MplsC_Lsp_Type_Dyn_Elsp;
    lsp.attrs.start_time = 1000.0;  // never actually signalled in this test
    lsp.hops.resize(2);
    lsp.hops[0].node_name = "R0";
    lsp.hops[1].node_name = "R1";
    sc.add_lsp(lsp);
    sc.configure([](Router& rt) {
        rt.setup.lsp_signaling_protocol = MPLSC_LSP_SIGNALING_PROTOCOL_RSVP;
        rt.setup.rsvp_refresh_interval = 30.0;
        rt.setup.rsvp_jitter = true;
    });
    sc.publish();
    REQUIRE(sc.run(sec(5)).has_value());

    double sum = 0;
    int seen = 0;
    for (int i = 0; i < kNodes; ++i) {
        Rsvp* p = sc.rsvp_of("R" + std::to_string(i));
        REQUIRE(p != nullptr);
        const double t = p->refresh_timer();
        CHECK(t >= 15.0);
        CHECK(t < 45.0);
        sum += t;
        ++seen;
    }
    CHECK(seen == kNodes);
    CHECK(sum / seen == Approx(30.0).margin(2.0));
}

TEST_CASE("the refresh interval is drawn exactly once and stays constant for the run") {
    Chain c(2, 0, 20.0, true);
    REQUIRE(c.sc.run(sec(5), false).has_value());
    const double first = c.sc.rsvp_of("A")->refresh_timer();
    REQUIRE(c.sc.run(sec(200)).has_value());
    CHECK(c.sc.rsvp_of("A")->refresh_timer() == first);
}

// Acceptance test 29.
TEST_CASE("acceptance 29: a three-hop RSVP-TE LSP distributes 3 then 16") {
    Chain c(3);
    REQUIRE(c.sc.run(sec(60)).has_value());

    // C, the egress, sent a Resv carrying label 3 and built no ILM entry.
    Rsvp* cp = c.sc.rsvp_of("C");
    REQUIRE(cp != nullptr);
    REQUIRE(cp->resv_states().size() == 1);
    CHECK(cp->resv_states().front().lsp_label == static_cast<std::uint32_t>(MPLSC_NULL_LABEL));
    const LabelSpace& cls = *c.sc.router("C").data->spaces.find(0);
    CHECK(cls.next_available_max_label() == 16);  // nothing allocated
    CHECK(cls.ilm_entry(16) == nullptr);

    // B allocated 16, built one ILM entry whose operation is POP, and sent 16 upstream.
    const LabelSpace& bls = *c.sc.router("B").data->spaces.find(0);
    CHECK(bls.next_available_max_label() == 17);
    const LabelInfo* ilm = bls.ilm_entry(16);
    REQUIRE(ilm != nullptr);
    REQUIRE(ilm->nhlfes.size() == 1);
    const Nhlfe* bn = bls.nhlfe(ilm->nhlfes.front().nhlfe_index);
    REQUIRE(bn != nullptr);
    CHECK(bn->outgoing_label == MPLSC_NULL_LABEL);
    CHECK(bn->label_operation == LabelOperation::Label_Operation_Pop);
    CHECK(bn->outgoing_interface == 1);
    CHECK(bn->lsp_type == MplsC_Lsp_Type_Dyn_Elsp);

    // A built one push NHLFE with outgoing label 16 and exactly one FTN entry per bound
    // interface (one, because the node uses a global label space).
    const LabelSpace& als = *c.sc.router("A").data->spaces.find(0);
    REQUIRE(als.ftn_size() == 1);
    const LabelInfo& ftn = als.ftn().begin()->second;
    REQUIRE(ftn.nhlfes.size() == 1);
    const Nhlfe* an = als.nhlfe(ftn.nhlfes.front().nhlfe_index);
    REQUIRE(an != nullptr);
    CHECK(an->outgoing_label == 16);
    CHECK(an->label_operation == LabelOperation::Label_Operation_Push);
    CHECK(an->outgoing_interface == 1);

    // One Path per hop and one Resv per hop.
    CHECK(c.sc.rsvp_of("A")->path_sent() >= 1);
    CHECK(c.sc.rsvp_of("B")->path_sent() >= 1);
    CHECK(c.sc.rsvp_of("C")->resv_sent() == 1);
    CHECK(c.sc.rsvp_of("B")->resv_sent() == 1);
    // The LSP is active at the head end, in the head end's own runtime record.
    CHECK(c.sc.router("A").data->lsp_is_active(c.lsp_objid));
}

// Finding M12. The egress names the session destination as the node a reservation confirmation
// would be sent to (rsvp.pr.c:4223) and copies it into every Resv it builds (:4295); a transit
// node stores what arrived (:3315) so its own refreshes keep carrying it. Carrying the object
// makes a one-sender Resv 100 bytes rather than 92, because RESV_CONFIRM is 8 of them and the
// size function adds it only when the address is set (rsvp_msg_support.ex.c:493). Nothing in our
// `src/` set it, so every Resv in this tree was 8 bytes short.
TEST_CASE("the egress's Resv carries the confirm address and it rides the chain", "[m12]") {
    Chain c(3);
    REQUIRE(c.sc.run(sec(60)).has_value());

    const netaddr::Ipv4Address egress = Scenario::addr_of("C", 0);

    // The egress sets it from the session's destination, which is the egress itself.
    Rsvp* cp = c.sc.rsvp_of("C");
    REQUIRE(cp != nullptr);
    REQUIRE(cp->resv_states().size() == 1);
    REQUIRE(cp->resv_states().front().nd_to_confirm.has_value());
    CHECK(*cp->resv_states().front().nd_to_confirm == egress);

    // It can only reach B and A by riding the Resv: encoded into the packet at C, decoded at B,
    // re-encoded there and decoded again at A.
    Rsvp* bp = c.sc.rsvp_of("B");
    REQUIRE(bp != nullptr);
    REQUIRE(bp->resv_states().size() == 1);
    REQUIRE(bp->resv_states().front().nd_to_confirm.has_value());
    CHECK(*bp->resv_states().front().nd_to_confirm == egress);

    Rsvp* ap = c.sc.rsvp_of("A");
    REQUIRE(ap != nullptr);
    REQUIRE(ap->resv_states().size() == 1);
    REQUIRE(ap->resv_states().front().nd_to_confirm.has_value());
    CHECK(*ap->resv_states().front().nd_to_confirm == egress);

    // And the size that follows from it, on the fields the egress actually builds: one sender,
    // no scope, confirm address set.
    r::MessageFields f;
    f.session = cp->resv_states().front().session;
    r::SenderDescr d;
    d.traff_spec = cp->resv_states().front().flowspec;
    d.senders = {cp->resv_states().front().sender};
    f.sender_descrs = {d};
    CHECK(r::msg_size_bytes(r::MessageType::RsvpC_Resv, f) == 92);
    f.nd_to_confirm = *cp->resv_states().front().nd_to_confirm;
    f.nd_to_confirm_valid = true;
    CHECK(r::msg_size_bytes(r::MessageType::RsvpC_Resv, f) == 100);
}

// Finding M24. The egress's reservation state is given OPC_DBL_INFINITY, because it goes away
// only when the connection is torn down (rsvp.pr.c:4183-4186), and the Resv builder stamps
// RsvpC_Style_Undef (0) on every message unconditionally (:4289). Ours gave the state one
// lifetime like any other and stamped Fixed Filter (2).
TEST_CASE("the egress's reservation state never expires and its Resv style is undefined", "[m24]") {
    Chain c(3);
    // Well past three refresh intervals, so the refresh pass has run several times.
    REQUIRE(c.sc.run(sec(200)).has_value());

    Rsvp* cp = c.sc.rsvp_of("C");
    REQUIRE(cp != nullptr);
    REQUIRE(cp->resv_states().size() == 1);
    const ResvState& egress = cp->resv_states().front();
    // Infinity, and the refresh pass has not shortened it back to one interval.
    CHECK(egress.exp_time == SimTime::max());
    CHECK(egress.style == r::Style::RsvpC_Style_Undef);

    // The style on the wire: B and A can only know it from the Resv they received, and the
    // reference's own ResvTear match compares the field, so it is not merely a wire byte.
    Rsvp* bp = c.sc.rsvp_of("B");
    REQUIRE(bp != nullptr);
    REQUIRE(bp->resv_states().size() == 1);
    CHECK(bp->resv_states().front().style == r::Style::RsvpC_Style_Undef);
    CHECK(static_cast<int>(bp->resv_states().front().style) == 0);
    Rsvp* ap = c.sc.rsvp_of("A");
    REQUIRE(ap != nullptr);
    REQUIRE(ap->resv_states().size() == 1);
    CHECK(ap->resv_states().front().style == r::Style::RsvpC_Style_Undef);

    // A transit hop's own state keeps an ordinary finite lifetime: only the egress is permanent.
    CHECK(bp->resv_states().front().exp_time != SimTime::max());
    CHECK(ap->resv_states().front().exp_time != SimTime::max());
}

// Finding M28. On a route-query failure the reference removes and deallocates a path state it
// has just created from a RECEIVED Path (rsvp.pr.c:8085-8092, guarded on its own
// `new_path_flag`), while a LOCALLY originated setup leaves its state behind -- spec 15.2 records
// the second rule correctly and ours applied it in both places.
//
// The topology: A-B are linked, C is a router with no link to B, and the LSP's strict hops are
// A, B, C. A forwards the Path to B; B strips itself from the ERO, finds no link towards C, logs
// "route not found" -- and must not keep the state.
//
// The run stops at 25 s, five seconds after the LSP's start time. Later than that the head end
// abandons the setup and tears it down, and the PathTear clears B's state whether or not this
// finding is fixed, which hides the difference entirely.
TEST_CASE("a received Path that cannot be routed leaves no path state behind", "[m28]") {
    Scenario sc;
    sc.add_router("A");
    sc.add_router("B");
    sc.add_router("C");
    sc.connect("A", 1, "B", 0);  // and deliberately no B-C link

    PathObject lsp;
    lsp.lsp_name = "L1";
    lsp.attrs.lsp_name = "L1";
    lsp.attrs.lsp_type = MplsC_Lsp_Type_Dyn_Elsp;
    lsp.attrs.start_time = 20.0;
    lsp.attrs.end_time = -1.0;
    lsp.attrs.weight = 1.0;
    lsp.attrs.retry_timer = 45.0;
    lsp.attrs.max_attempts = 0;
    lsp.attrs.dest_address = Scenario::addr_of("C", 0);
    lsp.attrs.source_address = Scenario::addr_of("A", 1);
    lsp.hops.resize(3);
    const char* names[3] = {"A", "B", "C"};
    for (std::size_t i = 0; i < 3; ++i) {
        lsp.hops[i].node_name = names[i];
        lsp.hops[i].hop_ip_address = Scenario::addr_of(names[i], i == 0 ? 1 : 0);
    }
    lsp.binding.bound_ifaces = {0};
    lsp.binding.bound_fecs = {fec_info_create(-1, -1, std::nullopt, std::nullopt, -1, -1, -1)};
    (void)sc.add_lsp(lsp);

    sc.configure([&](Router& rt) {
        rt.setup.lsp_signaling_protocol = MPLSC_LSP_SIGNALING_PROTOCOL_RSVP;
        rt.setup.rsvp_refresh_interval = 30.0;
        rt.setup.rsvp_lifetime_multiplier = 3.0;
        rt.setup.rsvp_jitter = false;
        rt.data->gateway = true;
    });
    sc.publish();
    REQUIRE(sc.run(sec(25)).has_value());

    // A sent the Path, so B really did receive one and really did fail to route it. A's own
    // state stays, which is the other rule and the one spec 15.2 already had right.
    Rsvp* ap = sc.rsvp_of("A");
    REQUIRE(ap != nullptr);
    CHECK(ap->path_sent() >= 1);
    CHECK(ap->path_states().size() == 1);

    // B keeps nothing.
    Rsvp* bp = sc.rsvp_of("B");
    REQUIRE(bp != nullptr);
    CHECK(bp->path_states().empty());
    // And B forwarded nothing onward and reserved nothing, so no other mechanism removed it.
    CHECK(bp->path_sent() == 0);
    CHECK(bp->resv_sent() == 0);
    CHECK(bp->resv_states().empty());
}

// Finding M19. Each hop puts its OWN address in the record-route object -- the reference passes
// its `my_ip_address` state variable (rsvp.pr.c:9641) -- and it does so only when no matching
// path state was found, because the append sits inside
// `rsvp_process_matching_path_state_not_found` (:9636-9642). Ours wrote `fields_.hop`, the
// address the Path arrived from, so every entry paired one node's name with the PREVIOUS node's
// address.
TEST_CASE("each record-route entry carries the recording node's own address", "[m19]") {
    Chain c(4);
    // Stop five seconds after the LSP's start time, before the first refresh tick. A refresh
    // Path carries no record-route object in this port, and the refresh branch overwrites the
    // state wholesale, so past the first tick there is no object left to inspect at all -- a
    // separate gap from this finding, recorded in the register entry.
    REQUIRE(c.sc.run(sec(25)).has_value());

    // The ingress builds an empty record-route object; B, C and D each add themselves as the
    // Path passes, so the egress holds three entries.
    Rsvp* dp = c.sc.rsvp_of("D");
    REQUIRE(dp != nullptr);
    REQUIRE(dp->path_states().size() == 1);
    const auto& rro = dp->path_states().front().record_route;
    REQUIRE(rro.has_value());
    REQUIRE(rro->hops.size() == 3);

    // Name and address agree on every entry. Without the fix each address would be the previous
    // router's: B's entry would carry A's, C's would carry B's, D's would carry C's.
    // Compared as strings so that a failure prints the two addresses rather than "{?}".
    CHECK(rro->hops[0].node_name == "B");
    CHECK(rro->hops[0].hop_address.to_string() == Scenario::addr_of("B", 0).to_string());
    CHECK(rro->hops[1].node_name == "C");
    CHECK(rro->hops[1].hop_address.to_string() == Scenario::addr_of("C", 0).to_string());
    CHECK(rro->hops[2].node_name == "D");
    CHECK(rro->hops[2].hop_address.to_string() == Scenario::addr_of("D", 0).to_string());

    // No entry carries the address of the node before it, which is the exact shape of the defect.
    CHECK(rro->hops[0].hop_address.to_string() != Scenario::addr_of("A", 1).to_string());
    CHECK(rro->hops[1].hop_address.to_string() != Scenario::addr_of("B", 1).to_string());
    CHECK(rro->hops[2].hop_address.to_string() != Scenario::addr_of("C", 1).to_string());

    // The egress's Resv echoes the same object, so the wire content agrees too.
    REQUIRE(dp->resv_states().size() == 1);
    // And the transit hop holds its own prefix of the list: B alone, C with B and itself.
    Rsvp* bp = c.sc.rsvp_of("B");
    REQUIRE(bp != nullptr);
    REQUIRE(bp->path_states().size() == 1);
    REQUIRE(bp->path_states().front().record_route.has_value());
    REQUIRE(bp->path_states().front().record_route->hops.size() == 1);
    CHECK(bp->path_states().front().record_route->hops[0].hop_address.to_string() ==
          Scenario::addr_of("B", 0).to_string());
}

// Finding M38, first half. The reference writes the setup-failed notification BEFORE it
// recomputes `lsp_attrs_ptr->start_time` (rsvp.pr.c:4871-4872 against :4885-4903), so the time
// that goes into the message is the instant the attempt that just failed was begun at, and the
// attempts-left figure is likewise the one before the decrement. Ours computed the NEXT attempt's
// time first and passed that.
//
// Note that the reference's message TEXT says "Next attempt at time" and its parameter is named
// `next_attempt_t`, while the value its caller passes is the previous attempt's -- the two
// disagree in the reference itself. 1:1 fidelity is to the value, so our wording stays as the
// reference words it and the number is the one the reference actually passes.
TEST_CASE("the setup-failed notification carries the failed attempt's time", "[m38]") {
    // A-B linked, C a router with no link to B: the head end's Path reaches B, goes no further,
    // and no Resv comes back, so the setup timer fires one retry timer after the attempt began.
    Scenario sc;
    sc.add_router("A");
    sc.add_router("B");
    sc.add_router("C");
    sc.connect("A", 1, "B", 0);

    PathObject lsp;
    lsp.lsp_name = "L1";
    lsp.attrs.lsp_name = "L1";
    lsp.attrs.lsp_type = MplsC_Lsp_Type_Dyn_Elsp;
    lsp.attrs.start_time = 20.0;
    lsp.attrs.end_time = -1.0;
    lsp.attrs.weight = 1.0;
    lsp.attrs.retry_timer = 45.0;
    lsp.attrs.max_attempts = 2;  // so the message carries a time at all
    lsp.attrs.dest_address = Scenario::addr_of("C", 0);
    lsp.attrs.source_address = Scenario::addr_of("A", 1);
    lsp.hops.resize(3);
    const char* names[3] = {"A", "B", "C"};
    for (std::size_t i = 0; i < 3; ++i) {
        lsp.hops[i].node_name = names[i];
        lsp.hops[i].hop_ip_address = Scenario::addr_of(names[i], i == 0 ? 1 : 0);
    }
    lsp.binding.bound_ifaces = {0};
    lsp.binding.bound_fecs = {fec_info_create(-1, -1, std::nullopt, std::nullopt, -1, -1, -1)};
    (void)sc.add_lsp(lsp);

    sc.configure([&](Router& rt) {
        rt.setup.lsp_signaling_protocol = MPLSC_LSP_SIGNALING_PROTOCOL_RSVP;
        rt.setup.rsvp_refresh_interval = 30.0;
        rt.setup.rsvp_jitter = false;
        rt.data->gateway = true;
    });
    sc.publish();
    // Past 20 + 45 = 65 s, so the first failure has been written, and short of the second.
    REQUIRE(sc.run(sec(70)).has_value());

    // The head end really did give up once.
    REQUIRE(sc.rsvp_of("A") != nullptr);
    CHECK(sc.rsvp_of("A")->switchover_log().size() == 1);

    std::string failed;
    for (const std::string& line : sc.net().logs()) {
        if (line.find("could not be set up") != std::string::npos) failed = line;
    }
    REQUIRE_FALSE(failed.empty());
    // 20 is when the attempt that failed began. 65 is when it was abandoned and when the next
    // attempt is scheduled for, which is what ours used to write.
    CHECK(failed.find("at 20 s") != std::string::npos);
    CHECK(failed.find("at 65 s") == std::string::npos);
    // The retries-remaining figure is the one before the decrement.
    CHECK(failed.find("2 retries remain") != std::string::npos);
}

// Acceptance test 27.
TEST_CASE("acceptance 27: the state lifetimes follow the refresh interval and the multipliers") {
    Chain c(3, 0, 20.0, false);  // unjittered: the refresh interval is exactly 30
    // Stop just after the LSP came up and before the first refresh tick of the ingress.
    REQUIRE(c.sc.run(sec(21), false).has_value());
    Rsvp* a = c.sc.rsvp_of("A");
    REQUIRE(a != nullptr);
    CHECK(a->refresh_timer() == 30.0);
    REQUIRE(a->path_states().size() == 1);
    // A path state created to signal an LSP is given one refresh interval and no multiplier
    // (`rsvp/rsvp.pr.c:5926`) -- but by t = 21 the Resv has already come back, and a Resv at the
    // head end EXTENDS the path state to the message's own time value times the multiplier
    // (`:10961`). So 20.004 + 90, not 20 + 30. This assertion read `Approx(20.0 + 30.0)` until
    // finding M13, i.e. it asserted the missing extension.
    CHECK(a->path_states().front().exp_time.seconds() == Approx(110.0).margin(0.01));

    // A transit node's path state came from a received Path whose time_values was 30, so it
    // lives for time_values * lifetime_multiplier.
    Rsvp* b = c.sc.rsvp_of("B");
    REQUIRE(b != nullptr);
    REQUIRE(b->path_states().size() == 1);
    CHECK(b->path_states().front().exp_time.seconds() == Approx(20.0 + 90.0).margin(0.01));

    // At the first refresh tick the ingress state is extended to refresh * lifetime_multiplier.
    REQUIRE(c.sc.run(sec(31)).has_value());
    REQUIRE(a->path_states().size() == 1);
    CHECK(a->path_states().front().exp_time.seconds() == Approx(30.0 + 90.0).margin(0.01));
}

// Acceptance test 36.
TEST_CASE("acceptance 36: the three state counters read what the state lists hold") {
    Chain c(3, 0, 20.0, false);
    REQUIRE(c.sc.run(sec(100)).has_value());
    Rsvp* b = c.sc.rsvp_of("B");
    REQUIRE(b != nullptr);
    const std::vector<process::Sample>* paths =
        c.sc.net().local_stat(c.sc.router("B").rsvp, stat::rsvp_path_states);
    const std::vector<process::Sample>* resvs =
        c.sc.net().local_stat(c.sc.router("B").rsvp, stat::rsvp_resv_states);
    const std::vector<process::Sample>* blocks =
        c.sc.net().local_stat(c.sc.router("B").rsvp, stat::rsvp_blockade_states);
    REQUIRE(paths != nullptr);
    REQUIRE(resvs != nullptr);
    // The path and resv counters are written to 0 at initialisation; the blockade counter is not,
    // so its first sample only appears at the first refresh.
    CHECK(paths->front().value == 0.0);
    CHECK(resvs->front().value == 0.0);
    CHECK(paths->back().value == static_cast<double>(b->path_states().size()));
    CHECK(resvs->back().value == static_cast<double>(b->resv_states().size()));
    CHECK(b->path_states().size() == 1);
    CHECK(b->resv_states().size() == 1);
    REQUIRE(blocks != nullptr);
    CHECK(blocks->front().value == 0.0);  // the first sample is the refresh pass's own count
    CHECK(blocks->size() < paths->size());
}

// Acceptance test 31.
TEST_CASE("acceptance 31: admission control accepts two 3 Mbit/s LSPs on a 7.5 Mbit/s limit") {
    Scenario sc;
    sc.add_router("A");
    sc.add_router("B");
    sc.connect("A", 1, "B", 0);
    for (int i = 0; i < 3; ++i) {
        PathObject lsp;
        lsp.lsp_name = "L" + std::to_string(i + 1);
        lsp.attrs.lsp_name = lsp.lsp_name;
        lsp.attrs.lsp_type = MplsC_Lsp_Type_Dyn_Elsp;
        lsp.attrs.start_time = 10.0 + i;  // one per second, so the order is fixed
        lsp.attrs.end_time = -1.0;
        lsp.attrs.constraints.bandwidth = 3e6;
        lsp.attrs.dest_address = Scenario::addr_of("B", 0);
        lsp.attrs.source_address = Scenario::addr_of("A", 1);
        lsp.hops.resize(2);
        lsp.hops[0].node_name = "A";
        lsp.hops[0].hop_ip_address = Scenario::addr_of("A", 1);
        lsp.hops[1].node_name = "B";
        lsp.hops[1].hop_ip_address = Scenario::addr_of("B", 0);
        lsp.binding.bound_ifaces = {0};
        lsp.binding.bound_fecs = {
            fec_info_create(-1, -1, std::nullopt, std::nullopt, -1, 1000 + i, -1)};
        sc.add_lsp(lsp);
    }
    sc.configure([](Router& rt) {
        rt.setup.lsp_signaling_protocol = MPLSC_LSP_SIGNALING_PROTOCOL_RSVP;
        rt.setup.rsvp_jitter = false;
        // `Maximum Reservable BW` of 75 % of a 10 Mbit/s link.
        TeIfaceInfo te;
        te.link_bandwidth = 10e6;
        te.max_reservable = rsvp_max_reservable_bw_get("75%", 10e6, &te.max_reservable_pct);
        te.rsvp_enabled = true;
        te.mpls_enabled = true;
        rt.data->te.configure(0, te);
        rt.data->te.configure(1, te);
    });
    sc.publish();
    REQUIRE(sc.run(sec(80)).has_value());

    Rsvp* a = sc.rsvp_of("A");
    REQUIRE(a != nullptr);
    CHECK(a->successful_resv() == 2);
    CHECK(a->rejected_resv() == 1);
    CHECK(a->resv_err_sent() == 1);
    const TeIfaceInfo* te = sc.router("A").data->te.iface(1);
    REQUIRE(te != nullptr);
    CHECK(te->max_reservable == Approx(7.5e6));
    CHECK(te->max_reservable_pct == Approx(75.0));
    CHECK(te->reserved == Approx(6e6));
    // The rejection is reported through the statistics as a running total.
    const std::vector<process::Sample>* rejected =
        sc.net().local_stat(sc.router("A").rsvp, stat::rsvp_rejected);
    REQUIRE(rejected != nullptr);
    CHECK(rejected->back().value == 1.0);
}

// Acceptance test 30, with the correction of the attempt count recorded in spec-mpls.md 25.
TEST_CASE("acceptance 30: the retry policy walks the routes, then waits one retry timer") {
    Scenario sc;
    sc.add_router("A");
    sc.add_router("B");
    sc.connect("A", 1, "B", 0);
    PathObject lsp;
    lsp.lsp_name = "L1";
    lsp.attrs.lsp_name = "L1";
    lsp.attrs.lsp_type = MplsC_Lsp_Type_Dyn_Elsp;
    lsp.attrs.start_time = 10.0;
    lsp.attrs.end_time = -1.0;
    lsp.attrs.retry_timer = 45.0;
    lsp.attrs.max_attempts = 2;
    lsp.attrs.dest_address = Scenario::addr_of("B", 0);
    lsp.hops.resize(2);
    lsp.hops[0].node_name = "A";
    lsp.hops[1].node_name = "B";
    // Three configured routes, every one of them unroutable: each names only this node, so the
    // explicit route comes out empty and the setup fails before any Path is sent.
    for (int i = 0; i < 3; ++i) {
        RouteInfo route;
        route.route_name = "r" + std::to_string(i);
        route.priority = i;
        route.path_details.resize(1);
        route.path_details[0].node_name = "A";
        lsp.routes.push_back(route);
    }
    sc.add_lsp(lsp);
    sc.configure([](Router& rt) {
        rt.setup.lsp_signaling_protocol = MPLSC_LSP_SIGNALING_PROTOCOL_RSVP;
        rt.setup.rsvp_jitter = false;
    });
    sc.publish();
    REQUIRE(sc.run(sec(200)).has_value());

    Rsvp* a = sc.rsvp_of("A");
    REQUIRE(a != nullptr);
    // Three attempts immediately at t0 (the three routes in priority order), three more one
    // retry timer later, and one further attempt that the sixth scheduled before the attempt
    // count reached zero. Section 15.9's own arithmetic gives seven, not the six the first draft
    // of acceptance test 30 stated; the correction is recorded in the specification.
    CHECK(a->setup_attempts() == 7);
    CHECK(a->switchover_log().size() == 7);
    // The retry budget is spent in the node's own runtime record; the configured value stays.
    CHECK(sc.paths().by_name("L1")->attrs.max_attempts == 2);
    const LspRuntime* rt = sc.router("A").data->lsp_rt_find(sc.paths().by_name("L1")->objid);
    REQUIRE(rt != nullptr);
    CHECK(rt->attempts_left == 0);
    CHECK(a->path_sent() == 0);  // no Path ever went out
    // The three immediate attempts happen at the start time, the next three one timer later.
    CHECK(a->switchover_log()[0] == "L1@10");
    CHECK(a->switchover_log()[1] == "L1@10");
    CHECK(a->switchover_log()[2] == "L1@10");
    CHECK(a->switchover_log()[3] == "L1@55");
    CHECK(a->switchover_log()[6] == "L1@100");
}

TEST_CASE("an LSP with no attempts left is never retried again") {
    Scenario sc;
    sc.add_router("A");
    sc.add_router("B");
    sc.connect("A", 1, "B", 0);
    PathObject lsp;
    lsp.lsp_name = "L1";
    lsp.attrs.lsp_name = "L1";
    lsp.attrs.lsp_type = MplsC_Lsp_Type_Dyn_Elsp;
    lsp.attrs.start_time = 10.0;
    lsp.attrs.retry_timer = 45.0;
    lsp.attrs.max_attempts = 0;  // no retry at all
    lsp.hops.resize(1);
    lsp.hops[0].node_name = "A";
    sc.add_lsp(lsp);
    sc.configure([](Router& rt) {
        rt.setup.lsp_signaling_protocol = MPLSC_LSP_SIGNALING_PROTOCOL_RSVP;
        rt.setup.rsvp_jitter = false;
    });
    sc.publish();
    REQUIRE(sc.run(sec(200)).has_value());
    CHECK(sc.rsvp_of("A")->setup_attempts() == 1);
}


// The release path of spec 15.8/15.9: without it a torn or failed LSP left permanent state and
// permanently consumed bandwidth on every node it had reached, so after `max_reservable/bw`
// teardowns admission control rejected every further request on that interface and the old
// path's ILM kept label-switching packets into a dead LSP.
TEST_CASE("a torn-down LSP leaves no state, no label binding and no reserved bandwidth anywhere") {
    Chain c(3, 3e6, 20.0, false, 60.0);  // up at 20, torn down at its own end time of 60
    reservable_everywhere(c);
    REQUIRE(c.sc.run(sec(50), false).has_value());

    // Established: every node holds its state, and the two nodes that answered a Resv hold the
    // bandwidth on the interface the Resv arrived on.
    for (const std::string& name : c.names) {
        INFO("node " << name);
        CHECK(c.sc.rsvp_of(name)->path_states().size() == 1);
        CHECK(c.sc.rsvp_of(name)->resv_states().size() == 1);
    }
    CHECK(c.sc.router("A").data->te.iface(1)->reserved == Approx(3e6));
    CHECK(c.sc.router("B").data->te.iface(1)->reserved == Approx(3e6));
    const LabelSpace& bls = *c.sc.router("B").data->spaces.find(0);
    REQUIRE(bls.ilm_entry(16) != nullptr);
    CHECK(bls.ilm_entry(16)->nhlfes.size() == 1);

    // Eleven refresh intervals past the teardown: a transit node's state is kept alive by the
    // refresh pass for as long as it exists, so only a real PathTear can remove it.
    REQUIRE(c.sc.run(sec(400)).has_value());
    for (const std::string& name : c.names) {
        INFO("node " << name);
        CHECK(c.sc.rsvp_of(name)->path_states().empty());
        CHECK(c.sc.rsvp_of(name)->resv_states().empty());
        CHECK(c.sc.router(name).data->te.iface(0)->reserved == Approx(0.0));
        CHECK(c.sc.router(name).data->te.iface(1)->reserved == Approx(0.0));
        CHECK_FALSE(c.sc.router(name).data->lsp_is_active(c.lsp_objid));
    }
    // The head end's own forwarding state is down too, so nothing is pushed into the LSP that
    // no longer exists: every mapping of it is failed and the selector skips it.
    const LabelSpace& head_ls = *c.sc.router("A").data->spaces.find(0);
    REQUIRE(head_ls.ftn_size() == 1);
    const LabelInfo& head_ftn = head_ls.ftn().begin()->second;
    REQUIRE(head_ftn.nhlfes.size() == 1);
    CHECK(head_ftn.nhlfes.front().weight == Failed_LSP_Weight);
    const Nhlfe* head_nhlfe = head_ls.nhlfe(head_ftn.nhlfes.front().nhlfe_index);
    REQUIRE(head_nhlfe != nullptr);
    CHECK_FALSE(head_nhlfe->lsp_status);

    // The tear really travelled: the head end sent one and so did the transit node.
    CHECK(c.sc.rsvp_of("A")->path_tear_sent() == 1);
    CHECK(c.sc.rsvp_of("B")->path_tear_sent() == 1);
    // And the label the transit node had allocated is free again, with nothing bound to it: the
    // next allocation in that space hands 16 back out.
    CHECK(bls.ilm_entry(16)->nhlfes.empty());
    CHECK(c.sc.router("B").data->spaces.handle_get(0).allocate_new_label() == 16);
}

// A head end's reservation state carries the label its DOWNSTREAM hop allocated, out of that
// node's label space. Releasing that state must not hand the number back in the local space: on a
// node that is a head end for one LSP and a transit LSR for another, the first LSP's teardown
// would otherwise free the second LSP's incoming label and clear its ILM binding.
TEST_CASE("tearing an LSP down frees only the labels this node allocated itself") {
    Scenario sc;
    for (const char* n : {"A", "B", "C", "D"}) sc.add_router(n);
    sc.connect("A", 1, "B", 0);
    sc.connect("B", 1, "C", 0);
    sc.connect("A", 2, "D", 0);

    // L1: A -> B -> C, head end A, torn down at its own end time of 60.
    // L2: C -> B -> A -> D, head end C, so A is a transit LSR and allocates a label of its own.
    auto lsp_of = [](const std::string& name, const std::vector<std::string>& hops, double end_time) {
        PathObject p;
        p.lsp_name = name;
        p.attrs.lsp_name = name;
        p.attrs.lsp_type = MplsC_Lsp_Type_Dyn_Elsp;
        p.attrs.start_time = 20.0;
        p.attrs.end_time = end_time;
        p.attrs.weight = 1.0;
        p.attrs.retry_timer = 45.0;
        p.hops.resize(hops.size());
        for (std::size_t i = 0; i < hops.size(); ++i) {
            p.hops[i].node_name = hops[i];
            p.hops[i].hop_ip_address = Scenario::addr_of(hops[i], 0);
        }
        p.attrs.dest_address = Scenario::addr_of(hops.back(), 0);
        p.attrs.source_address = Scenario::addr_of(hops.front(), 0);
        p.binding.bound_ifaces = {0};
        p.binding.bound_fecs = {fec_info_create(-1, -1, std::nullopt, std::nullopt, -1, -1, -1)};
        return p;
    };
    const process::ObjId l1 = sc.add_lsp(lsp_of("L1", {"A", "B", "C"}, 60.0));
    (void)sc.add_lsp(lsp_of("L2", {"C", "B", "A", "D"}, -1.0));
    sc.configure([](Router& rt) {
        rt.setup.lsp_signaling_protocol = MPLSC_LSP_SIGNALING_PROTOCOL_RSVP;
        rt.setup.rsvp_jitter = false;
        rt.data->gateway = true;
    });
    sc.publish();

    REQUIRE(sc.run(sec(50), false).has_value());
    // A is the transit LSR of L2 and allocated one label for it.
    LabelSpace& als = *sc.router("A").data->spaces.find(0);
    REQUIRE(als.next_available_max_label() == 17);
    const LabelInfo* a_ilm = als.ilm_entry(16);
    REQUIRE(a_ilm != nullptr);
    REQUIRE(a_ilm->nhlfes.size() == 1);
    // And it is the head end of L1, whose reservation state carries B's label -- also 16, but in
    // B's label space.
    Rsvp* a = sc.rsvp_of("A");
    REQUIRE(a != nullptr);
    const ResvState* head = nullptr;
    for (const ResvState& rs : a->resv_states()) {
        if (rs.lsp_name == "L1") head = &rs;
    }
    REQUIRE(head != nullptr);
    CHECK(head->lsp_label == 16u);

    // L1 reaches its end time and is torn down.
    REQUIRE(sc.run(sec(200)).has_value());
    for (const ResvState& rs : a->resv_states()) CHECK(rs.lsp_name != "L1");
    CHECK_FALSE(sc.router("A").data->lsp_is_active(l1));
    // L2 is untouched: A's own incoming label is still bound and still allocated.
    REQUIRE(als.ilm_entry(16) != nullptr);
    CHECK(als.ilm_entry(16)->nhlfes.size() == 1);
    CHECK(als.allocate_new_label() == 17);  // 16 did not go back on the free list
}

// The ordering of spec 15.6: a repeated Resv for a session this node already answered is a
// refresh and must be absorbed BEFORE admission control, or every re-signalling event takes the
// bandwidth a second time and counts a second success, until the node rejects its own LSP.
TEST_CASE("a repeated Resv for an established session reserves nothing a second time") {
    Chain c(3, 3e6);
    reservable_everywhere(c);
    (void)c.sc.net().models().add<Injector>("rsvp_injector");
    process::ModuleAttrs ia;
    ia.process_model = "rsvp_injector";
    REQUIRE(c.sc.net().add_module(c.sc.router("C").node, "inject", process::ModuleKind::Processor, ia).has_value());

    // At t = 40 the LSP is long up. The injected message is exactly the Resv the egress sent:
    // same session, same sender, same flowspec, the null label, onto the interface it arrived on.
    const process::ObjId b_rsvp = c.sc.router("B").rsvp;
    Injector::Shared& inj = Injector::shared();
    inj = Injector::Shared{};
    inj.at = sec(40);
    inj.target = b_rsvp;
    inj.instrm = 1;  // B's interface towards C
    inj.build = [b_rsvp](process::Network& net, SimTime now, packet::PacketIdGenerator& ids) {
        Rsvp* b = live_rsvp(net, b_rsvp);
        REQUIRE(b != nullptr);
        REQUIRE(b->path_states().size() == 1);
        const PathState& ps = b->path_states().front();
        r::MessageFields f;
        f.session = ps.session;
        f.hop = Scenario::addr_of("C", 0);
        f.style = r::Style::RsvpC_Fixed_Filter;
        f.time_values = 30.0;
        r::SenderDescr d;
        d.traff_spec = ps.tspec;
        d.traff_spec->lsp_label = static_cast<std::uint32_t>(MPLSC_NULL_LABEL);
        d.senders = {ps.sender};
        f.sender_descrs = {d};
        return r::msg_packet_create(ids, now, net.formats().find(r::kRsvpFormat), r::MessageType::RsvpC_Resv, f);
    };

    REQUIRE(c.sc.run(sec(35), false).has_value());
    Rsvp* b = c.sc.rsvp_of("B");
    REQUIRE(b != nullptr);
    REQUIRE(b->resv_states().size() == 1);
    const double reserved_before = c.sc.router("B").data->te.iface(1)->reserved;
    const std::uint64_t ok_before = b->successful_resv();
    const std::uint32_t label_before = b->resv_states().front().lsp_label;
    const std::uint64_t resv_sent_before = b->resv_sent();
    REQUIRE(reserved_before == Approx(3e6));

    REQUIRE(c.sc.run(sec(120)).has_value());
    CHECK(inj.delivered == 1);
    CHECK(b->successful_resv() == ok_before);
    CHECK(b->rejected_resv() == 0);
    CHECK(c.sc.router("B").data->te.iface(1)->reserved == Approx(reserved_before));
    REQUIRE(b->resv_states().size() == 1);
    // The state was refreshed, not rebuilt: the same label still goes upstream, and the node
    // re-sent that label rather than allocating a second one.
    CHECK(b->resv_states().front().lsp_label == label_before);
    CHECK(b->resv_sent() == resv_sent_before + 1);
    CHECK(c.sc.router("B").data->spaces.handle_get(0).next_available_max_label() == 17);
}

// The hop object of a refreshed Path: it names the node that sends it, which is what the
// receiver stores as its previous hop and answers its Resv to. Sending the state's own previous
// hop instead made every node's upstream neighbour drift one hop back on the first refresh, and
// a head end's refresh left a transit node with no previous hop at all -- which the Resv handler
// reads as "this node is the ingress" (spec 15.7).
TEST_CASE("a refreshed Path still names the refreshing node as the previous hop") {
    Chain c(3, 0, 20.0, false);  // unjittered: refresh ticks every 30 s
    REQUIRE(c.sc.run(sec(21), false).has_value());
    REQUIRE(c.sc.rsvp_of("B")->path_states().size() == 1);
    CHECK(c.sc.rsvp_of("B")->path_states().front().previous_hop == Scenario::addr_of("A", 1));
    CHECK(c.sc.rsvp_of("C")->path_states().front().previous_hop == Scenario::addr_of("B", 1));

    // Three refresh intervals later, still the same two neighbours.
    REQUIRE(c.sc.run(sec(120)).has_value());
    REQUIRE(c.sc.rsvp_of("B")->path_states().size() == 1);
    CHECK(c.sc.rsvp_of("B")->path_states().front().previous_hop == Scenario::addr_of("A", 1));
    CHECK_FALSE(c.sc.rsvp_of("B")->path_states().front().previous_hop.is_unspecified());
    REQUIRE(c.sc.rsvp_of("C")->path_states().size() == 1);
    CHECK(c.sc.rsvp_of("C")->path_states().front().previous_hop == Scenario::addr_of("B", 1));
}

// A session with no LSP identifier is a plain RSVP reservation. Nothing in this module can start
// one (spec 13.4's application interface is not modelled), and every state here is keyed by the
// session and its LSP name, so such a Path is dropped at the entry instead of being folded into
// the first LSP's state (sim/docs/mpls.md, open items).
TEST_CASE("a Path whose session names no LSP is counted and dropped, not folded into LSP state") {
    Chain c(3, 0);
    (void)c.sc.net().models().add<Injector>("rsvp_injector");
    process::ModuleAttrs ia;
    ia.process_model = "rsvp_injector";
    REQUIRE(c.sc.net().add_module(c.sc.router("A").node, "inject", process::ModuleKind::Processor, ia).has_value());

    Injector::Shared& inj = Injector::shared();
    inj = Injector::Shared{};
    inj.at = sec(40);
    inj.target = c.sc.router("B").rsvp;
    inj.instrm = 0;  // B's interface towards A
    inj.build = [](process::Network& net, SimTime now, packet::PacketIdGenerator& ids) {
        r::MessageFields f;
        r::Session plain;
        plain.dest_address = Scenario::addr_of("C", 0);
        plain.dest_port = 99;
        plain.protocol_id = 17;
        f.session = plain;  // no lsp_id at all
        f.hop = Scenario::addr_of("A", 1);
        f.time_values = 30.0;
        r::SenderDescr d;
        d.traff_spec = r::Tspec{};
        d.senders = {r::Sender{}};
        f.sender_descrs = {d};
        return r::msg_packet_create(ids, now, net.formats().find(r::kRsvpFormat), r::MessageType::RsvpC_Path, f);
    };

    REQUIRE(c.sc.run(sec(35), false).has_value());
    Rsvp* b = c.sc.rsvp_of("B");
    REQUIRE(b != nullptr);
    REQUIRE(b->path_states().size() == 1);
    const std::string lsp_before = b->path_states().front().lsp_name;

    REQUIRE(c.sc.run(sec(80)).has_value());
    CHECK(inj.delivered == 1);
    CHECK(b->non_te_sessions_ignored() == 1);
    REQUIRE(b->path_states().size() == 1);  // the LSP's own state, untouched
    CHECK(b->path_states().front().lsp_name == lsp_before);
    CHECK(b->path_states().front().session.lsp_id.has_value());
}

// Finding M2. Every RATE write in the reference is a pair, the value then a zero at the same
// instant (rsvp.pr.c:1120-1146, :8550-8604 for the RSVP counters; mpls_mgr.pr.c:2267-2270 and
// :2440-2443 for the LSP traffic handles). Ours wrote only the value, so about twenty series
// carried half the sample count they should and any sample-mean or time-average collection over
// them read about double the reference's figure.
TEST_CASE("every RSVP rate series is written as value-then-zero", "[m2]") {
    Chain c(3);
    REQUIRE(c.sc.run(sec(60)).has_value());

    // Each of the nine rate handles the RSVP process writes: the value sample and a zero beside
    // it, so the series length is even and every odd-indexed sample is 0.
    const std::array<std::pair<process::ObjId, std::string_view>, 6> sent{{
        {c.sc.router("A").rsvp, stat::rsvp_path_sent},
        {c.sc.router("A").rsvp, stat::rsvp_total_sent},
        {c.sc.router("B").rsvp, stat::rsvp_path_sent},
        {c.sc.router("B").rsvp, stat::rsvp_resv_sent},
        {c.sc.router("C").rsvp, stat::rsvp_resv_sent},
        {c.sc.router("C").rsvp, stat::rsvp_total_received},
    }};
    for (const auto& [mod, name] : sent) {
        INFO("series " << name);
        const std::vector<process::Sample>* ss = c.sc.net().local_stat(mod, name);
        REQUIRE(ss != nullptr);
        REQUIRE(ss->size() >= 2);
        CHECK(ss->size() % 2 == 0);
        for (std::size_t i = 0; i + 1 < ss->size(); i += 2) {
            CHECK(ss->at(i).value == 1.0);
            CHECK(ss->at(i + 1).value == 0.0);
            // The zero shares the instant of the value it follows.
            CHECK(ss->at(i + 1).time == ss->at(i).time);
        }
    }

    // Tied to the message counts the process reports, so the series length is a real figure and
    // not just an even number: C sends exactly one Resv and its series holds two samples.
    CHECK(c.sc.rsvp_of("C")->resv_sent() == 1);
    const std::vector<process::Sample>* c_resv =
        c.sc.net().local_stat(c.sc.router("C").rsvp, stat::rsvp_resv_sent);
    REQUIRE(c_resv != nullptr);
    CHECK(c_resv->size() == 2);
    const std::vector<process::Sample>* b_path =
        c.sc.net().local_stat(c.sc.router("B").rsvp, stat::rsvp_path_sent);
    REQUIRE(b_path != nullptr);
    CHECK(b_path->size() == 2 * c.sc.rsvp_of("B")->path_sent());

    // A level statistic is NOT paired: the state counters keep one sample per write, which is
    // what makes the sample count of a rate series meaningful at all.
    const std::vector<process::Sample>* states =
        c.sc.net().local_stat(c.sc.router("A").rsvp, stat::rsvp_path_states);
    REQUIRE(states != nullptr);
    REQUIRE(!states->empty());
    CHECK(states->front().value == 0.0);  // the initialisation write
    bool any_nonzero = false;
    for (const process::Sample& x : *states) any_nonzero = any_nonzero || x.value != 0.0;
    CHECK(any_nonzero);  // not a value-then-zero series
}

TEST_CASE("the RSVP process registers exactly the fifteen statistic names") {
    Chain c(2);
    REQUIRE(c.sc.run(sec(60)).has_value());
    const process::ProcessorModule* m = c.sc.net().module(c.sc.router("A").rsvp);
    REQUIRE(m != nullptr);
    std::size_t local = 0, global = 0;
    for (const auto& rec : m->stats()) {
        if (rec.owner != process::kInvalidObjId) continue;  // object statistics are not module ones
        if (rec.scope == process::StatScope::Local) {
            ++local;
            bool known = false;
            for (std::string_view name : stat::rsvp_local_statistics) known = known || rec.name == name;
            CHECK(known);
        } else {
            ++global;
            bool known = false;
            for (std::string_view name : stat::rsvp_global_statistics) known = known || rec.name == name;
            CHECK(known);
        }
    }
    CHECK(local == 13);
    CHECK(global == 2);
}

TEST_CASE("LSP.Setup Time (seconds) is registered and written when an RSVP-TE LSP comes up") {
    // The statistic is registered only by the RSVP process (spec-mpls.md 19.1), on the node that
    // begins the setup, and written when the LSP reaches the established state. Until 2026-12-17
    // `LspStatTable::ensure_setup_time` was called from this test file alone and from nowhere in
    // `src/`, so both write sites sat behind a validity check that could never be true.
    Chain c(3, 0, 20.0, false);
    REQUIRE(c.sc.run(sec(60)).has_value());

    const auto* samples =
        c.sc.net().object_stat(c.sc.router("A").rsvp, c.lsp_objid, stat::lsp_setup_time);
    REQUIRE(samples != nullptr);
    REQUIRE(samples->size() == 1);
    // The sample is `now - estab_start_time`: positive, and no longer than the run.
    CHECK(samples->front().value > 0.0);
    CHECK(samples->front().value < 60.0);
    // The LSP really did come up, so the sample is a setup time and not an artefact.
    CHECK(c.sc.router("A").data->lsp_is_active(c.lsp_objid));

    // A transit hop begins no setup of its own, so it registers nothing against this LSP.
    CHECK(c.sc.net().object_stat(c.sc.router("B").rsvp, c.lsp_objid, stat::lsp_setup_time) == nullptr);
}

TEST_CASE("U1 a node that does not collect the setup time still leaves the LSP's protocol state right") {
    // `rt.establishing` is protocol state: `proc_rsvp.cpp:418` reads it on every setup attempt and
    // clears `fail_time`/`failed` only when it is false, so an LSP stuck `establishing` carries a
    // stale failure into every later attempt -- and the ingress's recovery-time write, which
    // finding M30 moved out of `proc_mpls_mgr` and into `proc_rsvp.cpp` beside the setup-time
    // write, reads exactly that `fail_time`. It used to be cleared INSIDE the
    // `op_stat_valid(h->setup_time)` guard, so a node not collecting the setup time never cleared
    // it. That was unreachable while `op_stat_valid` answered true for every handle; the selection
    // mechanism of findings U1/K5 is what makes it reachable, and what makes it testable.
    //
    // Its sibling in `proc_mpls_mgr` already cleared `rt.failed` outside any guard, which is the
    // shape both should have.
    SECTION("with the statistic collected") {
        Chain c(3, 0, 20.0, false);
        REQUIRE(c.sc.run(sec(60)).has_value());
        REQUIRE(c.sc.router("A").data->lsp_is_active(c.lsp_objid));
        const auto* rt = c.sc.router("A").data->lsp_rt_find(c.lsp_objid);
        REQUIRE(rt != nullptr);
        CHECK_FALSE(rt->establishing);
        CHECK_FALSE(rt->failed);
    }
    SECTION("and with it not collected, which is what U1/K5 made reachable") {
        Chain c(3, 0, 20.0, false);
        c.sc.net().suppress_statistic("*", std::string(stat::lsp_setup_time));
        REQUIRE(c.sc.run(sec(60)).has_value());
        // The suppression took: nothing is collected against the object that registers it.
        CHECK(c.sc.net().object_stat(c.sc.router("A").rsvp, c.lsp_objid, stat::lsp_setup_time) == nullptr);
        // And not collecting a statistic changed neither the protocol nor its state.
        CHECK(c.sc.router("A").data->lsp_is_active(c.lsp_objid));
        const auto* rt = c.sc.router("A").data->lsp_rt_find(c.lsp_objid);
        REQUIRE(rt != nullptr);
        CHECK_FALSE(rt->establishing);
        CHECK_FALSE(rt->failed);
    }
}

// ---- CSPF actually computes the explicit route (finding M1) -------------------------------------
//
// rsvp.pr.c:3900-4050 walks the configured hops: a STRICT hop is taken as given, a LOOSE hop is the
// destination of a cspf_rte_compute from the hop reached so far, and every node that computation
// returns becomes an ERO entry. Until 2026-12-18 this module emitted one entry per configured hop
// and never called CSPF at all, so a loose hop that was not a direct neighbour produced a one-entry
// ERO, found no link for it, logged "route not found" and switched over -- and the bandwidth, delay
// and resource-class constraints influenced path selection in no way whatsoever.

namespace {

// Give a chain's nodes the TE link database an IGP would have flooded: one duplex link per hop.
void te_graph_for_chain(Chain& c, double bandwidth = 10e6, double delay = 0.0) {
    for (const std::string& name : c.names) {
        for (std::size_t i = 0; i + 1 < c.names.size(); ++i) {
            TeLink l;
            l.from_node = c.names[i];
            l.to_node = c.names[i + 1];
            l.from_addr = Scenario::addr_of(c.names[i], 1);
            l.to_addr = Scenario::addr_of(c.names[i + 1], 0);
            l.bandwidth = bandwidth;
            l.reservable = bandwidth;
            l.delay = delay;
            c.sc.router(name).data->cspf_graph.add_duplex(l);
        }
    }
}

// Replace the LSP's configured hops with "me, then this one node, loosely".
void loose_route_to(Chain& c, const std::string& dest) {
    PathObject* lsp = c.sc.paths().by_objid(c.lsp_objid);
    REQUIRE(lsp != nullptr);
    lsp->hops.clear();
    StaticHopInfo me;
    me.node_name = c.names.front();
    me.hop_ip_address = Scenario::addr_of(c.names.front(), 1);
    StaticHopInfo far;
    far.node_name = dest;
    far.hop_ip_address = Scenario::addr_of(dest, 0);
    far.hop_type = MPLSC_Node_Specification_Loose;
    lsp->hops = {me, far};
}

}  // namespace

TEST_CASE("a loose hop that is not a neighbour is filled in by CSPF", "[rsvp][cspf][m1]") {
    Chain c(4);
    loose_route_to(c, "D");
    te_graph_for_chain(c);
    REQUIRE(c.sc.run(sec(60)).has_value());

    Rsvp* a = c.sc.rsvp_of("A");
    REQUIRE(a != nullptr);
    REQUIRE(a->path_states().size() == 1);
    const auto& hops = a->path_states().front().explicit_route.hops;
    // B and C are not configured anywhere: CSPF put them there.
    REQUIRE(hops.size() == 3);
    CHECK(hops[0].node_name == "B");
    CHECK(hops[1].node_name == "C");
    CHECK(hops[2].node_name == "D");
    // Every entry CSPF produces is loose (rsvp.pr.c:4030-4033).
    for (const auto& h : hops) CHECK(h.L == r::LOOSE_HOP);
    // The configured hop keeps the address the user gave it, not a loopback the graph knows.
    CHECK(hops[2].hop_address == Scenario::addr_of("D", 0));
    // And the LSP came up end to end, which the one-entry ERO could never do.
    CHECK(c.sc.router("A").data->lsp_is_active(c.lsp_objid));
}

TEST_CASE("a node with no TE graph takes the configured hop, as it did before", "[rsvp][cspf][m1]") {
    // The reference's `cspf_graph_ptr == OPC_NIL` arm. Every scenario that predates CSPF being
    // wired in relies on this, which is why the 128 other cases in this module are unchanged.
    Chain c(3);
    REQUIRE(c.sc.run(sec(60)).has_value());
    Rsvp* a = c.sc.rsvp_of("A");
    REQUIRE(a != nullptr);
    REQUIRE(a->path_states().size() == 1);
    CHECK(a->path_states().front().explicit_route.hops.size() == 2);
    CHECK(c.sc.router("A").data->cspf_graph.empty());
}

TEST_CASE("a bandwidth constraint no route satisfies is a failed setup", "[rsvp][cspf][m1]") {
    // The reference's `if (num_hops <= 0) break;` followed by a nil return: a hop that cannot be
    // reached under the constraints is not a shorter route, it is no route. Before CSPF was wired
    // in, a constraint larger than every link could satisfy still produced an ERO.
    Chain c(4, 100e6);  // the LSP wants 100 Mbit/s
    loose_route_to(c, "D");
    te_graph_for_chain(c, 10e6);  // the links offer 10
    REQUIRE(c.sc.run(sec(60)).has_value());

    Rsvp* a = c.sc.rsvp_of("A");
    REQUIRE(a != nullptr);
    CHECK_FALSE(c.sc.router("A").data->lsp_is_active(c.lsp_objid));
    for (const auto& ps : a->path_states()) CHECK(ps.explicit_route.hops.empty());
}

TEST_CASE("a strict configured hop still gets a loose L bit", "[rsvp][m18]") {
    // The strict arm of `rsvp_explicit_route_to_dest_get` does not call CSPF -- it builds a
    // one-element path vector holding the configured address (rsvp.pr.c:3929-3945) -- but it then
    // falls into the SAME insertion loop as the CSPF arms, and that loop ends in an unconditional
    // `next_er_hop->L = LOOSE_HOP` (:4034), "so that subsequent hops look up the routing table in
    // order to determine the outgoing interface, even if the next hop address is known"
    // (:4031-4033). The only other writer of `L` from a hop type, `rsvp_next_igp_hop_get`, sits
    // inside `#if 0` (:4336-:4470) and never runs. Finding M18.
    //
    // The fixtures configure strict hops by default (`MPLSC_Node_Specification_Strict`), so this
    // is the ordinary path, not a contrived one.
    Chain c(3);
    REQUIRE(c.sc.run(sec(60)).has_value());
    Rsvp* a = c.sc.rsvp_of("A");
    REQUIRE(a != nullptr);
    REQUIRE(a->path_states().size() == 1);
    const auto& hops = a->path_states().front().explicit_route.hops;
    REQUIRE_FALSE(hops.empty());
    for (const auto& h : hops) CHECK(h.L == r::LOOSE_HOP);
    // Not vacuous: this scenario takes the strict arm, which is the one that used to write 0.
    CHECK(c.sc.router("A").data->cspf_graph.empty());
}

// Finding M13. A state's lifetime comes from the SENDER's advertised refresh period, which rides
// in the message, not from the receiver's own. The two are indistinguishable in the `Chain`
// fixture, where every node is configured with 30 s and jitter is off, so this scenario gives the
// egress a different refresh interval from the transit hop and reads the transit hop's reservation
// state back.
TEST_CASE("a resv state's lifetime is the sender's advertised refresh period", "[rsvp][m13]") {
    Scenario sc;
    sc.add_router("A");
    sc.add_router("B");
    sc.add_router("C");
    sc.connect("A", 1, "B", 0);
    sc.connect("B", 1, "C", 0);

    PathObject lsp;
    lsp.lsp_name = "L1";
    lsp.attrs.lsp_name = "L1";
    lsp.attrs.lsp_type = MplsC_Lsp_Type_Dyn_Elsp;
    lsp.attrs.start_time = 20.0;
    lsp.attrs.end_time = -1.0;
    lsp.attrs.weight = 1.0;
    lsp.attrs.retry_timer = 45.0;
    lsp.attrs.max_attempts = 0;
    lsp.attrs.dest_address = Scenario::addr_of("C", 0);
    lsp.attrs.source_address = Scenario::addr_of("A", 1);
    lsp.hops.resize(3);
    lsp.hops[0].node_name = "A";
    lsp.hops[0].hop_ip_address = Scenario::addr_of("A", 1);
    lsp.hops[1].node_name = "B";
    lsp.hops[1].hop_ip_address = Scenario::addr_of("B", 0);
    lsp.hops[2].node_name = "C";
    lsp.hops[2].hop_ip_address = Scenario::addr_of("C", 0);
    lsp.binding.bound_ifaces = {0};
    lsp.binding.bound_fecs = {fec_info_create(-1, -1, std::nullopt, std::nullopt, -1, -1, -1)};
    (void)sc.add_lsp(lsp);

    sc.configure([](Router& rt) {
        rt.setup.lsp_signaling_protocol = MPLSC_LSP_SIGNALING_PROTOCOL_RSVP;
        // 12 s at the egress, 30 s everywhere else: the Resv C sends carries 12.
        rt.setup.rsvp_refresh_interval = rt.name == "C" ? 12.0 : 30.0;
        rt.setup.rsvp_lifetime_multiplier = 3.0;
        rt.setup.rsvp_blockade_multiplier = 1.0;
        rt.setup.rsvp_jitter = false;
        rt.data->gateway = true;
    });
    sc.publish();
    // Just after the LSP came up and before anybody's first refresh tick.
    REQUIRE(sc.run(sec(21), false).has_value());

    Rsvp* b = sc.rsvp_of("B");
    REQUIRE(b != nullptr);
    CHECK(b->refresh_timer() == 30.0);
    REQUIRE(b->resv_states().size() == 1);
    // 12 * 3 past the instant C's Resv arrived, not B's own 30 * 3. The arrival is a few
    // microseconds after 20 s, so the margin covers the propagation only.
    CHECK(b->resv_states().front().exp_time.seconds() == Approx(20.0 + 36.0).margin(0.01));

    // The head end's own reservation state is created from B's Resv, which carries B's 30.
    Rsvp* a = sc.rsvp_of("A");
    REQUIRE(a != nullptr);
    REQUIRE(a->resv_states().size() == 1);
    CHECK(a->resv_states().front().exp_time.seconds() == Approx(20.0 + 90.0).margin(0.01));
    // And the head end's PATH state is extended by the same arrival, to the same instant.
    REQUIRE(a->path_states().size() == 1);
    CHECK(a->path_states().front().exp_time.seconds() == Approx(20.0 + 90.0).margin(0.01));
}

// Finding M23. The three state counters are sampled at every handler that changes a list, not
// only at the refresh tick: a Path arrival writes the path count, a Resv arrival writes the resv
// and blockade counts, a tear writes the path and resv counts and a ResvErr writes the blockade
// count. The window below closes at t = 21 s, after the LSP has come up and BEFORE the first
// refresh tick at t = 30 s, so the refresh pass cannot supply the samples: with the fix the
// counters move inside the window and without it they do not move at all.
TEST_CASE("the state counters are sampled on arrivals, not only at the refresh tick", "[rsvp][m23]") {
    Chain c(3, 0, 20.0, false);
    REQUIRE(c.sc.run(sec(21), false).has_value());
    const process::ObjId b = c.sc.router("B").rsvp;
    const auto* paths = c.sc.net().local_stat(b, stat::rsvp_path_states);
    const auto* resvs = c.sc.net().local_stat(b, stat::rsvp_resv_states);
    const auto* blocks = c.sc.net().local_stat(b, stat::rsvp_blockade_states);
    REQUIRE(paths != nullptr);
    REQUIRE(resvs != nullptr);
    REQUIRE(blocks != nullptr);
    // The initialisation sample of 0 for the path and resv counters, and none for blockade
    // (`rsvp/rsvp.pr.c:711-712` writes two, not three).
    CHECK(paths->front().value == 0.0);
    CHECK(resvs->front().value == 0.0);
    // Then the Path arrival and the Resv arrival, each inside the window.
    CHECK(paths->size() == 2);
    CHECK(paths->back().value == 1.0);
    CHECK(resvs->size() == 2);
    CHECK(resvs->back().value == 1.0);
    // The Resv arrival writes the blockade count too, even though no blockade state exists.
    CHECK(blocks->size() == 1);
    CHECK(blocks->front().value == 0.0);
    // No refresh tick has happened yet, so every sample above came from an arrival.
    CHECK(c.sc.rsvp_of("B")->refresh_timer() == 30.0);
}

// Finding M27, the priority half. The configured routes are held in priority order, which is what
// makes the index walk in both protocols' `get_valid_route` a priority walk -- neither of them
// looks at `priority` at all. Ours left the rows in configuration order and computed the
// highest-priority one only to discard the answer with `(void)best;`, so a route list written out
// of priority order was tried in configuration order.
TEST_CASE("configured routes are tried in priority order, not configuration order", "[rsvp][m27]") {
    Scenario sc;
    sc.add_router("A");
    sc.add_router("B");
    sc.add_router("C");
    sc.connect("A", 1, "B", 0);
    sc.connect("B", 1, "C", 0);

    PathObject lsp;
    lsp.lsp_name = "L1";
    lsp.attrs.lsp_name = "L1";
    lsp.attrs.lsp_type = MplsC_Lsp_Type_Dyn_Elsp;
    lsp.attrs.start_time = 10.0;
    lsp.attrs.end_time = -1.0;
    lsp.attrs.retry_timer = 45.0;
    lsp.attrs.max_attempts = 1;
    lsp.attrs.dest_address = Scenario::addr_of("C", 0);
    lsp.attrs.source_address = Scenario::addr_of("A", 1);
    lsp.hops.resize(3);
    lsp.hops[0].node_name = "A";
    lsp.hops[1].node_name = "B";
    lsp.hops[2].node_name = "C";

    // Written out of priority order on purpose: the LOWER priority number is the better route,
    // and here it is the second row.
    RouteInfo bad;  // names C directly, which is not a neighbour of A
    bad.route_name = "bad";
    bad.priority = 5;
    bad.path_details.resize(2);
    bad.path_details[0].node_name = "A";
    bad.path_details[0].hop_ip_address = Scenario::addr_of("A", 1);
    bad.path_details[1].node_name = "C";
    bad.path_details[1].hop_ip_address = Scenario::addr_of("C", 0);
    RouteInfo good;
    good.route_name = "good";
    good.priority = 1;
    good.path_details.resize(3);
    good.path_details[0].node_name = "A";
    good.path_details[0].hop_ip_address = Scenario::addr_of("A", 1);
    good.path_details[1].node_name = "B";
    good.path_details[1].hop_ip_address = Scenario::addr_of("B", 0);
    good.path_details[2].node_name = "C";
    good.path_details[2].hop_ip_address = Scenario::addr_of("C", 0);
    lsp.routes = {bad, good};
    sc.add_lsp(lsp);
    sc.configure([](Router& rt) {
        rt.setup.lsp_signaling_protocol = MPLSC_LSP_SIGNALING_PROTOCOL_RSVP;
        rt.setup.rsvp_jitter = false;
    });
    sc.publish();

    // The list itself is in priority order the moment it is added, before anything runs.
    const PathObject* stored = sc.paths().by_name("L1");
    REQUIRE(stored != nullptr);
    REQUIRE(stored->routes.size() == 2);
    CHECK(stored->routes[0].route_name == "good");
    CHECK(stored->routes[0].priority == 1);
    CHECK(stored->routes[1].route_name == "bad");

    // Stops before the first refresh tick at t = 30, so the Path count is the setup's alone.
    REQUIRE(sc.run(sec(25)).has_value());
    Rsvp* a = sc.rsvp_of("A");
    REQUIRE(a != nullptr);
    // So the FIRST attempt takes the priority-1 route, whose next hop is a neighbour, and the
    // Path goes out. On the configuration-order walk the first attempt took the priority-5 route,
    // whose only hop is not reachable, and no Path was ever sent.
    CHECK(a->setup_attempts() == 1);
    CHECK(a->path_sent() == 1);
    REQUIRE(a->path_states().size() == 1);
    const auto& ero = a->path_states().front().explicit_route.hops;
    REQUIRE(ero.size() == 2);
    CHECK(ero[0].node_name == "B");
    CHECK(ero[1].node_name == "C");
}

// ---- finding M18: the explicit route is read, never consumed ----------------------------------
// Two separate rules, both in `rsvp_process_path_msg`:
//
//  * the next hop is found by scanning the WHOLE explicit route for an entry that names this node
//    and is not the last one, and taking the entry AFTER it (rsvp/rsvp.pr.c:9832-9849). The list is
//    not modified, so the object on the wire is full length at every hop. Ours erased the front
//    entry when its NAME matched, so the route shrank by one per hop;
//  * whether the Path has arrived is `rsvp_ucast_dest_addr_is_local (ip_module_data_ptr,
//    session_ptr->dest_address)` (:7954-7956), computed before the route is looked at at all. Ours
//    treated an empty route as the egress condition, which is only the same test while each hop
//    erases itself.
TEST_CASE("the explicit route is full length at every hop of the LSP", "[rsvp][m18]") {
    Chain c(4);  // A -> B -> C -> D; the ingress skips its own hop, so the object is B, C, D
    REQUIRE(c.sc.run(sec(25)).has_value());

    // Every node that holds state for the session holds the same three entries, in the same order.
    // Without the fix B reads 2, C reads 1 and D reads 0 -- D's being empty was the old egress
    // condition.
    for (const char* name : {"B", "C", "D"}) {
        INFO("at " << name);
        Rsvp* p = c.sc.rsvp_of(name);
        REQUIRE(p != nullptr);
        REQUIRE(p->path_states().size() == 1);
        const auto& er = p->path_states().front().explicit_route;
        REQUIRE(er.hops.size() == 3);
        CHECK(er.hops[0].node_name == "B");
        CHECK(er.hops[1].node_name == "C");
        CHECK(er.hops[2].node_name == "D");
    }

    // The LSP still comes up, so reading the route instead of eating it did not change where the
    // Path goes: D is the egress because the session's destination is D's own address.
    Rsvp* ap = c.sc.rsvp_of("A");
    REQUIRE(ap != nullptr);
    CHECK(ap->resv_states().size() == 1);
    Rsvp* dp = c.sc.rsvp_of("D");
    REQUIRE(dp != nullptr);
    CHECK(dp->resv_states().size() == 1);
    CHECK(dp->path_sent() == 0);  // the egress forwards nothing onward
}

TEST_CASE("an explicit route that stops short of the session destination establishes nothing",
          "[rsvp][m18]") {
    // A -> B -> C -> D, but the configured route names only A, B and C while the session's
    // destination is D. The explicit route is therefore B, C, and C is its last entry.
    //
    // The reference finds no entry after C's own, leaves `next_dest_address` at IPC_ADDR_INVALID
    // (:9809), and the routing query on that address fails: the Path dies at C. Ours erased C and
    // read the resulting empty route as "I am the egress", so C answered with a label and an LSP
    // that was configured wrong came up anyway, one hop short of where it was asked to end.
    Scenario sc;
    for (const char* n : {"A", "B", "C", "D"}) sc.add_router(n);
    sc.connect("A", 1, "B", 0);
    sc.connect("B", 1, "C", 0);
    sc.connect("C", 1, "D", 0);

    PathObject lsp;
    lsp.lsp_name = "L1";
    lsp.attrs.lsp_name = "L1";
    lsp.attrs.lsp_type = MplsC_Lsp_Type_Dyn_Elsp;
    lsp.attrs.start_time = 20.0;
    lsp.attrs.end_time = -1.0;
    lsp.attrs.weight = 1.0;
    lsp.attrs.retry_timer = 45.0;
    lsp.attrs.max_attempts = 0;
    lsp.attrs.dest_address = Scenario::addr_of("D", 0);  // the session ends at D
    lsp.attrs.source_address = Scenario::addr_of("A", 1);
    lsp.hops.resize(3);  // but the route stops at C
    const char* route[3] = {"A", "B", "C"};
    for (std::size_t i = 0; i < 3; ++i) {
        lsp.hops[i].node_name = route[i];
        lsp.hops[i].hop_ip_address = Scenario::addr_of(route[i], i == 0 ? 1 : 0);
    }
    lsp.binding.bound_ifaces = {0};
    lsp.binding.bound_fecs = {fec_info_create(-1, -1, std::nullopt, std::nullopt, -1, -1, -1)};
    (void)sc.add_lsp(lsp);
    sc.configure([&](Router& rt) {
        rt.setup.lsp_signaling_protocol = MPLSC_LSP_SIGNALING_PROTOCOL_RSVP;
        rt.setup.rsvp_refresh_interval = 30.0;
        rt.setup.rsvp_lifetime_multiplier = 3.0;
        rt.setup.rsvp_jitter = false;
        rt.data->gateway = true;
    });
    sc.publish();
    // Before the first refresh tick, so nothing can be explained by a re-send.
    REQUIRE(sc.run(sec(25)).has_value());

    // B routed the Path onward normally: C is the entry after B's own.
    Rsvp* bp = sc.rsvp_of("B");
    REQUIRE(bp != nullptr);
    CHECK(bp->path_states().size() == 1);
    CHECK(bp->path_sent() == 1);

    // C is the last entry of the route and is not the destination, so it keeps nothing, forwards
    // nothing and answers nothing. Without the fix C holds one path state, sends one Resv and one
    // reservation state, and D is never reached either way.
    Rsvp* cp = sc.rsvp_of("C");
    REQUIRE(cp != nullptr);
    CHECK(cp->path_states().empty());
    CHECK(cp->path_sent() == 0);
    CHECK(cp->resv_sent() == 0);
    CHECK(cp->resv_states().empty());

    // So no reservation ever reaches the head end: the LSP does not come up.
    Rsvp* ap = sc.rsvp_of("A");
    REQUIRE(ap != nullptr);
    CHECK(ap->resv_states().empty());

    // D, the node the session actually names, was never signalled by either model.
    Rsvp* dp = sc.rsvp_of("D");
    REQUIRE(dp != nullptr);
    CHECK(dp->path_states().empty());
}

// ---- finding M10: a reservation failure at a transit LSR -------------------------------------
// The reference's failure arm (rsvp/rsvp.pr.c:10488-10515) calls `rsvp_retry_lsp_setup`, sends
// `rsvp_mpls_error_msg_send (packet_fields_ptr, my_ip_address, RsvpC_Err_LSP_Res_Not_Avail)` and
// writes the reject counter. We had only the counter and a ResvErr whose error object differed in
// every field: code 1 instead of 7 (include/rsvp.h:265, :270), in_place_flag set instead of clear
// (:4530), the previous hop named as the detecting node instead of this one (:4529), and the hop
// object left as the address the Resv came from instead of the session's destination (:4503-4506).
// Nothing stamped `fail_time` and nothing asked the ingress to retry.
TEST_CASE("a transit LSR that cannot reserve sends error 7 and tears the reservation upstream",
          "[rsvp][m10]") {
    Chain c(3, 6e6);  // A -> B -> C, one 6 Mbit/s LSP
    // 7.5 Mbit/s everywhere, except B's downstream interface, where 5 Mbit/s cannot hold the LSP.
    // The Resv travels C -> B -> A and each node reserves on the interface it arrived by, so B is
    // the first node to be asked and the only one to refuse.
    c.sc.configure([](Router& rt) {
        for (std::int32_t i : {0, 1}) {
            TeIfaceInfo te;
            te.link_bandwidth = 10e6;
            te.max_reservable = rsvp_max_reservable_bw_get("75%", 10e6, &te.max_reservable_pct);
            te.rsvp_enabled = true;
            te.mpls_enabled = true;
            if (rt.name == "B" && i == 1) te.max_reservable = 5e6;
            rt.data->te.configure(i, te);
        }
    });
    REQUIRE(c.sc.run(sec(25)).has_value());

    Rsvp* a = c.sc.rsvp_of("A");
    Rsvp* b = c.sc.rsvp_of("B");
    Rsvp* cc = c.sc.rsvp_of("C");
    REQUIRE(a != nullptr);
    REQUIRE(b != nullptr);
    REQUIRE(cc != nullptr);

    // B refused once and said so once.
    CHECK(b->rejected_resv() == 1);
    CHECK(b->resv_err_sent() == 1);

    // The ResvErr goes downstream, towards the session's destination, so C is what reads it. The
    // interface was already the downstream one, because `msg_send` resolves the link from the
    // interface index and ignores its next-hop argument -- so this entry's claim that ours sent
    // the message "to the previous hop" was wrong. What was wrong is the four fields below.
    REQUIRE(cc->last_error_spec().has_value());
    const rsvp::ErrorSpec& e = *cc->last_error_spec();
    CHECK(static_cast<int>(e.error_code) == 7);                      // was 1
    CHECK(e.in_place_flag == false);                                 // was true
    CHECK(e.node_address.to_string() == Scenario::addr_of("B", 0).to_string());  // was A's address
    CHECK(cc->last_error_hop().to_string() == Scenario::addr_of("C", 0).to_string());

    // `fail_time` is stamped at B, which is what gives LSP.LSP Recovery Time a baseline. Without
    // it the runtime record reports no failure at all.
    const LspRuntime& rt = c.sc.router("B").data->lsp_rt(c.lsp_objid);
    CHECK(rt.failed);
    CHECK(rt.fail_time > SimTime{});

    // And B tore the reservation upstream, so the head end hears at once instead of waiting out
    // its 45 s retry timer -- the run stops at 25 s, five seconds after the 20 s start time, so a
    // timer-driven retry cannot be what moved anything here.
    CHECK(b->resv_tear_sent() == 1);
    CHECK_FALSE(a->switchover_log().empty());

    // Nothing came up: no reservation state survives anywhere on the LSP.
    CHECK(a->resv_states().empty());
    CHECK(b->resv_states().empty());
}

// ---- finding M21: a ResvErr is forwarded, and the destination makes no blockade state ---------
// `rsvp_process_resv_error_msg` (rsvp/rsvp.pr.c:6540-6700) gates its work on three things, not on
// the error code alone: a matching path state must exist (:6546-6552), the node must not be the
// session's destination (:6566, :6574), and the blockade state is found-or-refreshed rather than
// appended (:6568-6570). Past those gates it forwards the ResvErr to every matching reservation
// state whose interface is not the one the message arrived on (:6577-6638). Ours tested the error
// code, pushed a blockade state unconditionally and forwarded nothing.
TEST_CASE("a ResvErr is passed on to the reservation states on this node's other interfaces",
          "[rsvp][m21]") {
    Chain c(4, 6e6);  // A -> B -> C -> D
    // B cannot hold the LSP on its downstream interface, so B is the node that refuses. The Resv
    // travels D -> C -> B -> A, so C has already reserved on its own interface 1 by the time B's
    // ResvErr comes back to it on interface 0.
    c.sc.configure([](Router& rt) {
        for (std::int32_t i : {0, 1}) {
            TeIfaceInfo te;
            te.link_bandwidth = 10e6;
            te.max_reservable = rsvp_max_reservable_bw_get("75%", 10e6, &te.max_reservable_pct);
            te.rsvp_enabled = true;
            te.mpls_enabled = true;
            if (rt.name == "B" && i == 1) te.max_reservable = 5e6;
            rt.data->te.configure(i, te);
        }
    });
    REQUIRE(c.sc.run(sec(25)).has_value());

    Rsvp* b = c.sc.rsvp_of("B");
    Rsvp* cc = c.sc.rsvp_of("C");
    Rsvp* d = c.sc.rsvp_of("D");
    REQUIRE(b != nullptr);
    REQUIRE(cc != nullptr);
    REQUIRE(d != nullptr);

    // B refused and sent one ResvErr downstream, to C.
    CHECK(b->rejected_resv() == 1);
    CHECK(b->resv_err_sent() == 1);
    REQUIRE(cc->last_error_spec().has_value());

    // C is not the session's destination and holds a reservation state on interface 1, which is
    // not the interface the message arrived on, so it passes the error on. Without the fix C
    // sends nothing and the ResvErr stops dead at the first node past the failure.
    CHECK(cc->resv_err_sent() == 1);

    // D therefore sees it, with the error object unchanged.
    REQUIRE(d->last_error_spec().has_value());
    CHECK(static_cast<int>(d->last_error_spec()->error_code) == 7);
    CHECK(d->last_error_spec()->node_address.to_string() == Scenario::addr_of("B", 0).to_string());

    // D IS the session's destination, so it makes no blockade state and forwards nothing further.
    CHECK(d->blockade_states().empty());
    CHECK(d->resv_err_sent() == 0);

    // No node makes a blockade state here: that branch wants error code 1, and the LSP failure arm
    // sends 7 (finding M10). See the register entry -- the blockade conditions themselves are not
    // demonstrable in this module for exactly that reason.
    CHECK(cc->blockade_states().empty());
    CHECK(b->blockade_states().empty());
}
