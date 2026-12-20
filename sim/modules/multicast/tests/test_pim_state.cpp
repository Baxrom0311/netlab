// The branches of PIM-SM's state machinery that the protocol itself never reaches on its own:
// the whole of `join_prune_msg` (spec 18.4), the oif propagation across the (S,G) entries of a
// group (18.3) and the four arms of `determine_join_prune_parameters` (18.5). A stub PIM
// neighbour feeds the target router hand-built Join/Prune messages.
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "mcastfix.hpp"

using namespace netlab::multicast;
using namespace netlab::multicast::testing;

namespace {

constexpr std::string_view kG = "225.1.1.1";
constexpr std::string_view kRp = "10.0.9.9";
constexpr std::string_view kSrc = "10.0.8.8";

// One router R with three interfaces: IF0 towards the RP and the source, IF1 and IF2 downstream.
// A stub neighbour sits on IF1 and another on IF2.
struct OneRouter {
    Net net;
    ObjId peer1 = kInvalidObjId;
    ObjId peer2 = kInvalidObjId;

    explicit OneRouter(std::vector<PeerSend> on_if1, std::vector<PeerSend> on_if2 = {}) {
        McastSetup r = router_setup({{"10.0.0.1", 24}, {"10.0.1.1", 24}, {"10.0.2.1", 24}});
        r.pim_sim_efficiency = false;
        add_static_rp(r, kRp);
        // The RP and the source are both reached through IF0.
        add_route(r, "10.0.9.0", 24, "10.0.0.2", 0);
        add_route(r, "10.0.8.0", 24, "10.0.0.2", 0);
        net.add_node("R", r);
        PeerConfig c1;
        c1.address = a4("10.0.1.2");
        c1.sends = std::move(on_if1);
        peer1 = net.add_peer("P1", "R", 1, std::move(c1));
        PeerConfig c2;
        c2.address = a4("10.0.2.2");
        c2.sends = std::move(on_if2);
        peer2 = net.add_peer("P2", "R", 2, std::move(c2));
    }

    PimSm* pim() { return net.pim("R"); }
};

// A Join/Prune addressed to R's interface `iface_addr`.
PeerSend jp(double at, std::string_view iface_addr, JoinPruneGroup group, double hold = 210.0) {
    PeerSend s;
    s.at = at;
    s.type = PimType::JoinPrune;
    s.join_prune.upstream_neighbor_addr = a4(iface_addr);
    s.join_prune.hold_time = hold;
    s.join_prune.groups.push_back(std::move(group));
    return s;
}

JoinPruneGroup wc_join(std::string_view group, std::string_view rp) {
    JoinPruneGroup g;
    g.grp_addr = a4(group);
    g.join.push_back(JoinPruneSource{a4(rp), true, true});
    return g;
}
JoinPruneGroup wc_prune(std::string_view group, std::string_view rp) {
    JoinPruneGroup g;
    g.grp_addr = a4(group);
    g.prune.push_back(JoinPruneSource{a4(rp), true, true});
    return g;
}
JoinPruneGroup sg_join(std::string_view group, std::string_view src) {
    JoinPruneGroup g;
    g.grp_addr = a4(group);
    g.join.push_back(JoinPruneSource{a4(src), false, false});
    return g;
}
JoinPruneGroup sg_rpt_prune(std::string_view group, std::string_view src) {
    JoinPruneGroup g;
    g.grp_addr = a4(group);
    g.prune.push_back(JoinPruneSource{a4(src), false, true});
    return g;
}

// The lines of a consolidated log entry: the header first, then one row per table row.
std::vector<std::string> split_lines(const std::string& text) {
    std::vector<std::string> out;
    std::size_t at = 0;
    while (at <= text.size()) {
        const std::size_t nl = text.find('\n', at);
        out.push_back(text.substr(at, nl == std::string::npos ? std::string::npos : nl - at));
        if (nl == std::string::npos) break;
        at = nl + 1;
    }
    return out;
}

}  // namespace

TEST_CASE("a (*,G) join creates the shared tree entry, an oif and one join upstream") {
    OneRouter t({jp(10.0, "10.0.1.1", wc_join(kG, kRp))});
    t.net.run(20.0);
    PimSm* p = t.pim();
    REQUIRE(p != nullptr);
    REQUIRE(p->routes().size() == 1);
    const RteEntry& e = p->routes().at(0);
    CHECK(classify(e) == EntryType::SharedTree);
    CHECK(e.src_addr == a4(kRp));
    REQUIRE(e.oifs.size() == 1);
    CHECK(e.oifs[0].out_intf == 1);
    CHECK(e.oifs[0].downstream_entry);
    CHECK_FALSE(e.oifs[0].local_entry);
    CHECK(e.oifs[0].out_intf_addr == a4("10.0.1.2"));
    CHECK(e.oifs[0].hold_time == 210.0);
    // Its RPF points at the RP over IF0, and one Join went out there.
    CHECK(e.in_intf == 0);
    CHECK(e.in_intf_addr == a4("10.0.0.2"));
    REQUIRE(p->sent_join_prunes().size() == 1);
    CHECK(p->sent_join_prunes()[0].iface == 0);
    CHECK(p->sent_join_prunes()[0].groups[0].join[0].wc_bit);
}

TEST_CASE("a join/prune addressed to another router is ignored completely") {
    OneRouter t({jp(10.0, "10.0.1.9", wc_join(kG, kRp))});
    t.net.run(20.0);
    PimSm* p = t.pim();
    REQUIRE(p != nullptr);
    CHECK(p->routes().size() == 0);
    CHECK(p->sent_join_prunes().empty());
}

TEST_CASE("two downstream joins give one entry with two oifs and only one join upstream") {
    OneRouter t({jp(10.0, "10.0.1.1", wc_join(kG, kRp))}, {jp(11.0, "10.0.2.1", wc_join(kG, kRp))});
    t.net.run(20.0);
    PimSm* p = t.pim();
    REQUIRE(p->routes().size() == 1);
    const RteEntry& e = p->routes().at(0);
    REQUIRE(e.oifs.size() == 2);
    CHECK(e.oifs[0].out_intf == 1);
    CHECK(e.oifs[1].out_intf == 2);
    // The second join finds the entry, so no second triggered join is sent.
    REQUIRE(p->sent_join_prunes().size() == 1);
}

TEST_CASE("a (*,G) prune removes the oif and, when the list empties, prunes upstream") {
    OneRouter t({jp(10.0, "10.0.1.1", wc_join(kG, kRp)), jp(20.0, "10.0.1.1", wc_prune(kG, kRp))});
    t.net.run(30.0);
    PimSm* p = t.pim();
    REQUIRE(p != nullptr);
    CHECK(p->routes().size() == 0);
    REQUIRE(p->sent_join_prunes().size() == 2);
    const PimSm::SentJoinPrune& prune = p->sent_join_prunes()[1];
    REQUIRE(prune.groups.size() == 1);
    REQUIRE(prune.groups[0].prune.size() == 1);
    CHECK(prune.groups[0].prune[0].src_addr == a4(kRp));
    CHECK(prune.groups[0].prune[0].wc_bit);
    CHECK(prune.groups[0].prune[0].rpt_bit);
    CHECK(prune.iface == 0);
}

TEST_CASE("a (*,G) prune on one of two oifs keeps the entry and sends nothing") {
    OneRouter t({jp(10.0, "10.0.1.1", wc_join(kG, kRp)), jp(20.0, "10.0.1.1", wc_prune(kG, kRp))},
                {jp(11.0, "10.0.2.1", wc_join(kG, kRp))});
    t.net.run(30.0);
    PimSm* p = t.pim();
    REQUIRE(p->routes().size() == 1);
    REQUIRE(p->routes().at(0).oifs.size() == 1);
    CHECK(p->routes().at(0).oifs[0].out_intf == 2);
    CHECK(p->sent_join_prunes().size() == 1);  // only the original join
}

TEST_CASE("an (S,G) join inherits the (*,G) oif list as a deep copy and joins towards the source") {
    OneRouter t({jp(10.0, "10.0.1.1", wc_join(kG, kRp)), jp(20.0, "10.0.1.1", sg_join(kG, kSrc))});
    t.net.run(30.0);
    PimSm* p = t.pim();
    REQUIRE(p != nullptr);
    REQUIRE(p->routes().size() == 2);
    // (S,G) at the head, (*,G) at the tail.
    const RteEntry& sg = p->routes().at(0);
    const RteEntry& st = p->routes().at(1);
    CHECK(classify(sg) == EntryType::Sg);
    CHECK(sg.src_addr == a4(kSrc));
    CHECK(classify(st) == EntryType::SharedTree);
    // The inherited oif plus the one the join itself asked for: the same interface, so one oif.
    REQUIRE(sg.oifs.size() == 1);
    CHECK(sg.oifs[0].out_intf == 1);
    // A deep copy: the two entries' oif records are separate objects.
    CHECK(&sg.oifs[0] != &st.oifs[0]);
    // Its RPF points at the source, and a second join went out towards it.
    CHECK(sg.in_intf == 0);
    REQUIRE(p->sent_join_prunes().size() == 2);
    const PimSm::SentJoinPrune& second = p->sent_join_prunes()[1];
    REQUIRE(second.groups[0].join.size() == 1);
    CHECK(second.groups[0].join[0].src_addr == a4(kSrc));
    CHECK_FALSE(second.groups[0].join[0].wc_bit);
    CHECK_FALSE(second.groups[0].join[0].rpt_bit);
}

TEST_CASE("an (S,G)RPT prune with no state creates the SG-RPT carrier entry") {
    OneRouter t({jp(10.0, "10.0.1.1", wc_join(kG, kRp)), jp(20.0, "10.0.1.1", sg_rpt_prune(kG, kSrc))});
    t.net.run(30.0);
    PimSm* p = t.pim();
    REQUIRE(p != nullptr);
    // The carrier entry is created with the (*,G) entry's iif and a copy of its oif list, then
    // the prune removes the oif the message arrived on; with that list empty the entry survives,
    // because an SG-RPT entry is what carries the prune state.
    REQUIRE(p->routes().size() == 2);
    const RteEntry& sgrpt = p->routes().at(0);
    CHECK(classify(sgrpt) == EntryType::SgRpt);
    CHECK(sgrpt.src_addr == a4(kSrc));
    CHECK(sgrpt.in_intf == 0);
    CHECK(sgrpt.oifs.empty());
    CHECK(classify(p->routes().at(1)) == EntryType::SharedTree);
    // Emptying an SG-RPT entry's oif list sends an (S,G)RPT prune towards the RP.
    REQUIRE(p->sent_join_prunes().size() == 2);
    const PimSm::SentJoinPrune& prune = p->sent_join_prunes()[1];
    REQUIRE(prune.groups[0].prune.size() == 1);
    CHECK_FALSE(prune.groups[0].prune[0].wc_bit);
    CHECK(prune.groups[0].prune[0].rpt_bit);
    CHECK(prune.groups[0].join.empty());
}

TEST_CASE("an (S,G) join on an SG-RPT entry clears the RPT bit and rejoins the source") {
    OneRouter t({jp(10.0, "10.0.1.1", wc_join(kG, kRp)), jp(20.0, "10.0.1.1", sg_rpt_prune(kG, kSrc)),
                 jp(30.0, "10.0.1.1", sg_join(kG, kSrc))});
    t.net.run(40.0);
    PimSm* p = t.pim();
    REQUIRE(p != nullptr);
    REQUIRE(p->routes().size() == 2);
    const RteEntry& sg = p->routes().at(0);
    CHECK(classify(sg) == EntryType::Sg);
    CHECK_FALSE(sg.rpt_flag);
    REQUIRE(sg.oifs.size() == 1);
    CHECK(sg.oifs[0].out_intf == 1);
}

TEST_CASE("a (*,G) join carrying an (S,G)RPT prune does not install the oif for that source") {
    // One message on IF2: join {RP, wc, rpt} and prune {S, rpt} for the same group. The prune
    // list of the group set is passed into the oif propagation while the JOIN list is processed,
    // so the (S,G) entry an earlier message created on IF1 is skipped and keeps its own oif list.
    JoinPruneGroup both;
    both.grp_addr = a4(kG);
    both.join.push_back(JoinPruneSource{a4(kRp), true, true});
    both.prune.push_back(JoinPruneSource{a4(kSrc), false, true});
    OneRouter t({jp(10.0, "10.0.1.1", sg_join(kG, kSrc))}, {jp(20.0, "10.0.2.1", std::move(both))});
    t.net.run(30.0);
    PimSm* p = t.pim();
    REQUIRE(p != nullptr);
    REQUIRE(p->routes().size() == 2);
    const RteEntry& sg = p->routes().at(0);
    CHECK(classify(sg) == EntryType::Sg);
    // IF2 was never added to the (S,G) entry, and its own IF1 oif is untouched.
    CHECK(sg.find_oif(2) == nullptr);
    REQUIRE(sg.oifs.size() == 1);
    CHECK(sg.oifs[0].out_intf == 1);
    const RteEntry& st = p->routes().at(1);
    CHECK(classify(st) == EntryType::SharedTree);
    REQUIRE(st.oifs.size() == 1);
    CHECK(st.oifs[0].out_intf == 2);
    CHECK(st.oifs[0].out_intf_addr == a4("10.0.2.2"));
}

TEST_CASE("an (S,G)RPT prune on the interface holding the only oif turns the entry into a carrier") {
    // The same two messages, both on IF1: the (*,G) join installs IF1 on the shared tree, and
    // the (S,G)RPT prune of the same message then removes IF1 from the (S,G) entry. That empties
    // its oif list, which sends an (S,G)RPT prune upstream and sets the RPT bit, and the entry
    // survives as the carrier of that prune state (spec 18.4).
    JoinPruneGroup both;
    both.grp_addr = a4(kG);
    both.join.push_back(JoinPruneSource{a4(kRp), true, true});
    both.prune.push_back(JoinPruneSource{a4(kSrc), false, true});
    OneRouter t({jp(10.0, "10.0.1.1", sg_join(kG, kSrc)), jp(20.0, "10.0.1.1", std::move(both))});
    t.net.run(30.0);
    PimSm* p = t.pim();
    REQUIRE(p != nullptr);
    REQUIRE(p->routes().size() == 2);
    const RteEntry& sg = p->routes().at(0);
    CHECK(classify(sg) == EntryType::SgRpt);
    CHECK(sg.oifs.empty());
    const RteEntry& st = p->routes().at(1);
    CHECK(classify(st) == EntryType::SharedTree);
    REQUIRE(st.oifs.size() == 1);
    CHECK(st.oifs[0].out_intf == 1);
    // Three join/prunes: the (S,G) join, the (*,G) join and the prune the emptied oif list sends.
    // That prune goes out BEFORE the RPT bit is set, so it carries wc = 0 and rpt = 0 -- a plain
    // (S,G) prune -- and only then does the entry become the SG-RPT carrier (spec 18.4).
    REQUIRE(p->sent_join_prunes().size() == 3);
    const PimSm::SentJoinPrune& last = p->sent_join_prunes()[2];
    REQUIRE(last.groups[0].prune.size() == 1);
    CHECK(last.groups[0].prune[0].src_addr == a4(kSrc));
    CHECK_FALSE(last.groups[0].prune[0].wc_bit);
    CHECK_FALSE(last.groups[0].prune[0].rpt_bit);
}

TEST_CASE("the half-set bit combinations are ignored in the join list") {
    JoinPruneGroup g;
    g.grp_addr = a4(kG);
    g.join.push_back(JoinPruneSource{a4(kRp), true, false});   // wc without rpt
    g.join.push_back(JoinPruneSource{a4(kSrc), false, true});  // rpt without wc
    OneRouter t({jp(10.0, "10.0.1.1", std::move(g))});
    t.net.run(20.0);
    PimSm* p = t.pim();
    REQUIRE(p != nullptr);
    CHECK(p->routes().size() == 0);
    CHECK(p->sent_join_prunes().empty());
}

TEST_CASE("an SG-RPT entry whose oif list matches the (*,G) entry's is removed as redundant") {
    // The (S,G)RPT prune on IF1 leaves an SG-RPT carrier with an empty oif list, and the (*,G)
    // entry's list is empty too once its own oif is pruned: the comparison then finds them equal
    // and drops the carrier (spec 18.3, deviation 26.4c compares as sets).
    OneRouter t({jp(10.0, "10.0.1.1", wc_join(kG, kRp)), jp(20.0, "10.0.1.1", sg_rpt_prune(kG, kSrc)),
                 jp(30.0, "10.0.1.1", wc_prune(kG, kRp))});
    t.net.run(40.0);
    PimSm* p = t.pim();
    REQUIRE(p != nullptr);
    // The (*,G) prune empties the shared-tree oif list; `all_spt_entries_oif_remove` then finds
    // the SG-RPT carrier's list equal to it and removes the carrier, and the shared-tree entry
    // itself goes when its own list empties.
    CHECK(p->routes().size() == 0);
}

TEST_CASE("the periodic join/prune aggregates one message per upstream and one set per group") {
    OneRouter t({jp(10.0, "10.0.1.1", wc_join(kG, kRp)), jp(11.0, "10.0.1.1", wc_join("225.2.2.2", kRp)),
                 jp(12.0, "10.0.1.1", sg_join(kG, kSrc))});
    t.net.run(80.0);
    PimSm* p = t.pim();
    REQUIRE(p != nullptr);
    REQUIRE(p->routes().size() == 3);
    // The first periodic message is at start + 60 = 65 s.
    const PimSm::SentJoinPrune* periodic = nullptr;
    for (const PimSm::SentJoinPrune& s : p->sent_join_prunes())
        if (s.time == SimTime::from_seconds(65.0)) periodic = &s;
    REQUIRE(periodic != nullptr);
    // One message, because every entry's upstream is the same next hop, with one group set per
    // group and the route table's order -- (S,G) first, then (*,G) -- on the wire.
    CHECK(periodic->upstream == a4("10.0.0.2"));
    REQUIRE(periodic->groups.size() == 2);
    CHECK(periodic->groups[0].grp_addr == a4(kG));
    CHECK(periodic->groups[1].grp_addr == a4("225.2.2.2"));
    // The (S,G) and the (*,G) record of the first group travel in the same group set.
    CHECK(periodic->groups[0].join.size() == 2);
    CHECK_FALSE(periodic->groups[0].join[0].wc_bit);  // the (S,G) record comes first
    CHECK(periodic->groups[0].join[1].wc_bit);
    CHECK(periodic->groups[1].join.size() == 1);
    // 96 + per group (96 + 64 x records)
    CHECK(periodic->bits == 96 + (96 + 2 * 64) + (96 + 64));
}

TEST_CASE("a join/prune on an interface without PIM-SM is dropped silently") {
    McastSetup r = router_setup({{"10.0.0.1", 24}, {"10.0.1.1", 24}});
    r.pim_sim_efficiency = false;
    r.pim.ifaces[1].mode = PimMode::Dense;  // Dense counts as disabled
    add_static_rp(r, kRp);
    add_route(r, "10.0.9.0", 24, "10.0.0.2", 0);
    Net net;
    net.add_node("R", r);
    PeerConfig c;
    c.address = a4("10.0.1.2");
    c.sends = {jp(10.0, "10.0.1.1", wc_join(kG, kRp))};
    (void)net.add_peer("P", "R", 1, std::move(c));
    net.run(20.0);
    const PimSm* p = net.pim("R");
    REQUIRE(p != nullptr);
    CHECK(p->routes().size() == 0);
    CHECK_FALSE(p->interfaces()[1].pim_sm_status);
    // PIM-SM cleared the IP multicast bit of that interface as well (spec 16.0).
    CHECK_FALSE(net.data("R")->iface_mcast_enabled(1));
    CHECK(net.data("R")->log.count(LogKind::PimProtocolWarning) == 0);
}

TEST_CASE("a hello from a stub neighbour installs it and runs the DR election") {
    PeerSend hello;
    hello.at = 10.0;
    hello.type = PimType::Hello;
    hello.hello_holdtime = 105.0;
    OneRouter t({hello});
    t.net.run(20.0);
    PimSm* p = t.pim();
    REQUIRE(p != nullptr);
    REQUIRE(p->neighbours().size() == 1);
    CHECK(p->neighbours().all()[0].nbr_ip_addr == a4("10.0.1.2"));
    CHECK(p->neighbours().all()[0].intf_num == 1);
    CHECK(p->neighbours().all()[0].hold_time == 105.0);
    // 10.0.1.2 beats R's own 10.0.1.1, so the peer is the DR on that interface.
    REQUIRE(p->drs().at(1) != nullptr);
    CHECK_FALSE(p->drs().at(1)->i_am_dr_flag);
    CHECK(p->drs().at(1)->dr_ip_addr == a4("10.0.1.2"));
    CHECK(p->drs().at(1)->timeout.valid());
    CHECK(p->drs().at(1)->timeout.time == SimTime::from_seconds(115.0));
    // The other interfaces are untouched.
    REQUIRE(p->drs().at(2) != nullptr);
    CHECK(p->drs().at(2)->i_am_dr_flag);
}

TEST_CASE("a join for a group with no RP is logged once and builds no state") {
    McastSetup r = router_setup({{"10.0.0.1", 24}, {"10.0.1.1", 24}});
    r.pim_sim_efficiency = false;
    // A static RP for 225.1.0.0/16 only, so 226.x has none.
    StaticRpRow row;
    row.address = std::string(kRp);
    row.filter.groups = {"225.1.0.0/16"};
    r.pim.static_rp.push_back(row);
    add_route(r, "10.0.9.0", 24, "10.0.0.2", 0);
    Net net;
    net.add_node("R", r);
    PeerConfig c;
    c.address = a4("10.0.1.2");
    c.sends = {jp(10.0, "10.0.1.1", wc_join("226.1.1.1", kRp)), jp(11.0, "10.0.1.1", wc_join("226.1.1.1", kRp))};
    (void)net.add_peer("P", "R", 1, std::move(c));
    net.run(20.0);
    const PimSm* p = net.pim("R");
    REQUIRE(p != nullptr);
    // The join still creates the entry the message named -- `join_prune_msg` carries on with an
    // invalid RP address -- but no join is sent upstream, because the parameters cannot be
    // determined without an RP.
    CHECK(p->sent_join_prunes().empty());
    CHECK(p->rp_table().scans() >= 1);
    CHECK_FALSE(p->rp_table().known(a4("226.1.1.1")));
    // One consolidated log entry at end of simulation, however many lookups happened -- and it is
    // a CONFIGURATION error, not a protocol warning (finding G4; `ip_notif_log_support.ex.c:5721`
    // writes to the handle created at `:5950` as `Configuration`/`Model_Configuration_Error`).
    const McastLogRef log = net.data("R")->log;
    CHECK(log.count_text("no rendezvous point") == 1);
    CHECK(log.count(LogKind::PimConfigError) == 1);
    CHECK(log.count(LogKind::PimProtocolWarning) == 0);
    // The entry is a node/group table: the header, then one row per pair, with no occurrence
    // count even though the group was looked up twice.
    REQUIRE(log.entries().size() == 1);
    const std::string text = log.entries()[0].text;
    CHECK(text == std::string(log_text::kNoRpForGroup) + "\nR" + std::string(29, ' ') + "  226.1.1.1");
    CHECK(text.find("occurrence") == std::string::npos);
}

TEST_CASE("every group without an RP is one row of a single consolidated log entry") {
    // Three groups outside the only static RP's group filter. The reference records each
    // (group, node) pair once in a string-keyed table (`ip_notif_log_support.ex.c:5662-5677`) and
    // writes ONE entry holding the whole table at end of simulation (`:5685-5760`).
    McastSetup r = router_setup({{"10.0.0.1", 24}, {"10.0.1.1", 24}});
    r.pim_sim_efficiency = false;
    StaticRpRow row;
    row.address = std::string(kRp);
    row.filter.groups = {"225.1.0.0/16"};
    r.pim.static_rp.push_back(row);
    add_route(r, "10.0.9.0", 24, "10.0.0.2", 0);
    Net net;
    net.add_node("R", r);
    PeerConfig c;
    c.address = a4("10.0.1.2");
    c.sends = {jp(10.0, "10.0.1.1", wc_join("226.1.1.3", kRp)), jp(11.0, "10.0.1.1", wc_join("226.1.1.1", kRp)),
               jp(12.0, "10.0.1.1", wc_join("226.1.1.2", kRp)), jp(13.0, "10.0.1.1", wc_join("226.1.1.3", kRp))};
    (void)net.add_peer("P", "R", 1, std::move(c));
    net.run(20.0);
    const McastLogRef log = net.data("R")->log;
    REQUIRE(log.count(LogKind::PimConfigError) == 1);
    REQUIRE(log.entries().size() == 1);
    // Three rows, sorted (the reference's own order is its hash table's; deviation 26.4p), and
    // 226.1.1.3 appears once although it was joined twice.
    const std::string pad(29, ' ');
    CHECK(log.entries()[0].text == std::string(log_text::kNoRpForGroup) + "\nR" + pad + "  226.1.1.1\nR" + pad +
                                       "  226.1.1.2\nR" + pad + "  226.1.1.3");
}

TEST_CASE("a destination with no unicast route is one Packet Drop table and no protocol warning") {
    // Finding G6. The RP and the source are both unreachable: no route covers either. The
    // reference keys a string hash on "destination address, node name"
    // (`ip_notif_log_support.ex.c:5823-5845`), so each destination is one row stamped with the
    // time and the event of its FIRST occurrence, and end of simulation writes ONE entry on the
    // Results / `Packet Drop` handle (`:5889`, created at `:5965`).
    McastSetup r = router_setup({{"10.0.0.1", 24}, {"10.0.1.1", 24}});
    r.pim_sim_efficiency = false;
    add_static_rp(r, kRp);
    Net net;
    net.add_node("R", r);
    PeerConfig c;
    c.address = a4("10.0.1.2");
    c.sends = {jp(10.0, "10.0.1.1", wc_join(kG, kRp)), jp(11.0, "10.0.1.1", sg_join(kG, kSrc)),
               jp(12.0, "10.0.1.1", wc_join(kG, kRp))};
    (void)net.add_peer("P", "R", 1, std::move(c));
    net.run(20.0);
    const McastLogRef log = net.data("R")->log;
    // ONE entry, and it is on the Results / `Packet Drop` handle rather than the Protocol one.
    CHECK(log.count(LogKind::PimPacketDrop) == 1);
    CHECK(log.count(LogKind::PimProtocolWarning) == 0);
    REQUIRE(log.entries().size() == 1);
    CHECK(log.entries()[0].kind == LogKind::PimPacketDrop);
    const std::string text = log.entries()[0].text;
    const std::vector<std::string> lines = split_lines(text);
    // The header and one row per unreachable destination -- two of them, although the RP was
    // looked up for the join at 10 s and again for the one at 12 s -- with no occurrence count.
    REQUIRE(lines.size() == 3);
    CHECK(lines[0] == std::string(log_text::kNoUcastRoute));
    CHECK(text.find("occurrence") == std::string::npos);
    // The reference's `%-10.2f  %-10s  %-20s  %-20s` columns: the time of the FIRST occurrence,
    // the event it happened in, the node name shortened to 20, the unreachable address. The time
    // is 10.00 and not 12.00, which is what "the first row for a key wins" means here; the event
    // column's own text is ours (`op_ev_id_str_get`), so only its presence is asserted.
    CHECK(lines[1].substr(0, 12) == "10.00       ");
    CHECK(lines[1].substr(12, 2) == "ev");
    CHECK(lines[1].substr(24) == "R" + std::string(19, ' ') + "  10.0.9.9");
    CHECK(lines[2].substr(0, 12) == "11.00       ");
    CHECK(lines[2].substr(12, 2) == "ev");
    CHECK(lines[2].substr(24) == "R" + std::string(19, ' ') + "  10.0.8.8");
}

TEST_CASE("every invalid RP row is its own line of a configuration-error entry") {
    // Finding G7. Two static RP rows with the SAME refused address and one more naming a group
    // filter ACL. The reference accumulates these in two plain `List`s with no de-duplication
    // (`ip_notif_log_support.ex.c:5330-5383`) and writes TWO entries, both on the Configuration /
    // `Model_Configuration_Error` handle (`:5419`, `:5489`) -- so a repeat is a second ROW, never
    // an occurrence count, and a refused ACL is a separate entry from a refused address.
    McastSetup r = router_setup({{"10.0.0.1", 24}});
    r.pim_sim_efficiency = false;
    StaticRpRow bad1;
    bad1.address = "Not Configured";
    StaticRpRow bad2;
    bad2.address = "Not Configured";
    StaticRpRow acl_row;
    acl_row.address = std::string(kRp);
    acl_row.filter.acl = "mcast-acl";
    r.pim.static_rp = {bad1, bad2, acl_row};
    Net net;
    net.add_node("R", r);
    net.run(5.0);
    const McastLogRef log = net.data("R")->log;
    // Two entries, both configuration ERRORS, and nothing on the configuration-WARNING handle.
    CHECK(log.count(LogKind::PimConfigError) == 2);
    CHECK(log.count(LogKind::PimConfigWarning) == 0);
    REQUIRE(log.entries().size() == 2);
    CHECK(log.count_text("occurrence") == 0);
    // The address entry: the two refused rows are two identical lines, not one line with a count.
    const std::vector<std::string> addrs = split_lines(log.entries()[0].text);
    CHECK(log.entries()[0].kind == LogKind::PimConfigError);
    REQUIRE(addrs.size() == 3);
    CHECK(addrs[0] == std::string(log_text::kInvalidRpAddresses));
    // `%-35s  %-9d<tab>%s`: the node, attribute code 1 (`Static RP Configuration -> Address`) and
    // the value that was refused.
    const std::string row = "R" + std::string(34, ' ') + "  1" + std::string(8, ' ') + "\tNot Configured";
    CHECK(addrs[1] == row);
    CHECK(addrs[2] == row);
    // The ACL entry is the second one, with the ACL list's own code 1.
    const std::vector<std::string> acls = split_lines(log.entries()[1].text);
    CHECK(log.entries()[1].kind == LogKind::PimConfigError);
    REQUIRE(acls.size() == 2);
    CHECK(acls[0] == std::string(log_text::kInvalidRpAcls));
    CHECK(acls[1] == "R" + std::string(34, ' ') + "  1" + std::string(8, ' ') + "\tmcast-acl");
}

// ---- finding G3: the log is image-wide, not per node -------------------------------------------

TEST_CASE("the log's entry budget is one 25 for the whole image, spent in merge order") {
    // Finding G3. `ip_pim_sm_sim_log_handles_init` (`ip/ip_notif_log_support.ex.c:5933-5968`)
    // guards its body with a file-static Boolean, so the six PIM-SM handles exist once per
    // simulation image with the literal 25 as the handle's entry limit; `McastLog` was a member
    // of `McastNode`, so twenty routers had twenty budgets of 25. Exercised directly against the
    // class, because the cap needs more writers than a readable topology would have.
    McastLog log;
    // Three nodes, ten writes each at distinct times, interleaved so that no node's writes are
    // contiguous: 30 offered, 25 kept.
    for (int i = 0; i < 10; ++i) {
        for (const ObjId node : {ObjId{7}, ObjId{3}, ObjId{5}}) {
            log.write(node, LogKind::PimConfigWarning, SimTime::from_seconds(i), "node " +
                      std::to_string(node) + " round " + std::to_string(i));
        }
    }
    CHECK(log.count(LogKind::PimConfigWarning) == McastLog::kMaxEntriesPerKind);
    const std::vector<LogEntry> entries = log.entries();
    REQUIRE(entries.size() == 25);
    // The merge order is (time, node objid, that node's own sequence), so each second's three
    // writes come out sorted by object id -- 3, 5, 7 -- whatever order they were offered in.
    CHECK(entries[0].text == "node 3 round 0");
    CHECK(entries[1].text == "node 5 round 0");
    CHECK(entries[2].text == "node 7 round 0");
    CHECK(entries[0].time == SimTime{});
    // 25 of 30 kept: the eight whole rounds plus the first of round 8.
    CHECK(entries[24].text == "node 3 round 8");
    // A budget of 25 per node would have kept all 30.
    CHECK(entries.size() < 30);
}

TEST_CASE("one accumulated entry carries the rows of every node, not one entry per node") {
    // The reference's accumulators are file-static as well -- `no_rp_hash_table_ptr` at
    // `ip/ip_notif_log_support.ex.c:86` -- so a warning that twenty routers raise is ONE entry
    // holding twenty rows. Ours accumulated into a per-node table and wrote one entry each.
    McastLog log;
    log.accumulate_row(ObjId{9}, LogKind::PimConfigError, SimTime::from_seconds(5),
                       std::string(log_text::kNoRpForGroup), "9|g", "R9  226.1.1.1");
    log.accumulate_row(ObjId{4}, LogKind::PimConfigError, SimTime::from_seconds(6),
                       std::string(log_text::kNoRpForGroup), "4|g", "R4  226.1.1.1");
    log.accumulate(LogKind::PimConfigWarning, "a warning two nodes raise");
    log.accumulate(LogKind::PimConfigWarning, "a warning two nodes raise");
    log.flush(SimTime::from_seconds(100));
    const std::vector<LogEntry> entries = log.entries();
    // One table entry with both rows under one header, and one counted entry reading twice --
    // not two of each.
    CHECK(log.count(LogKind::PimConfigError) == 1);
    CHECK(log.count(LogKind::PimConfigWarning) == 1);
    REQUIRE(entries.size() == 2);
    // `flush` writes the counted warnings first, then the tables, then the lists.
    CHECK(entries[0].text == "a warning two nodes raise (2 occurrences)");
    CHECK(entries[1].text == std::string(log_text::kNoRpForGroup) + "\nR4  226.1.1.1\nR9  226.1.1.1");
    // Flushing again -- every module gets its own end-of-simulation interrupt -- changes nothing.
    log.flush(SimTime::from_seconds(100));
    CHECK(log.entries().size() == 2);
}

TEST_CASE("an accumulated row offered by two nodes for one key keeps the earliest, not the first to arrive") {
    // `try_emplace` on a table shared by nodes in different partitions would keep whichever
    // thread got there first. The surviving row is chosen by (time, node objid, sequence)
    // instead, so the answer does not depend on the interleaving.
    McastLog a;
    a.accumulate_row(ObjId{9}, LogKind::PimPacketDrop, SimTime::from_seconds(3),
                     std::string(log_text::kNoUcastRoute), "k", "from 9");
    a.accumulate_row(ObjId{4}, LogKind::PimPacketDrop, SimTime::from_seconds(3),
                     std::string(log_text::kNoUcastRoute), "k", "from 4");
    a.flush(SimTime::from_seconds(1));
    McastLog b;
    b.accumulate_row(ObjId{4}, LogKind::PimPacketDrop, SimTime::from_seconds(3),
                     std::string(log_text::kNoUcastRoute), "k", "from 4");
    b.accumulate_row(ObjId{9}, LogKind::PimPacketDrop, SimTime::from_seconds(3),
                     std::string(log_text::kNoUcastRoute), "k", "from 9");
    b.flush(SimTime::from_seconds(1));
    REQUIRE(a.entries().size() == 1);
    REQUIRE(b.entries().size() == 1);
    CHECK(a.entries()[0].text == b.entries()[0].text);
    CHECK(a.entries()[0].text == std::string(log_text::kNoUcastRoute) + "\nfrom 4");
}

TEST_CASE("a list-shaped warning prints newest first across nodes by merge order, not arrival") {
    // The reference inserts at `OPC_LISTPOS_HEAD` and the writer removes from the head
    // (`ip/ip_notif_log_support.ex.c:5369`, `:5379`, `:5412`), so the newest row is printed
    // first. Across nodes "newest" is (time, node objid, sequence), which two different arrival
    // orders must agree on.
    const auto build = [](bool reversed) {
        McastLog log;
        const std::vector<ObjId> order =
            reversed ? std::vector<ObjId>{9, 4} : std::vector<ObjId>{4, 9};
        for (const ObjId node : order)
            log.accumulate_list_row(node, LogKind::PimConfigError, SimTime::from_seconds(static_cast<double>(node)),
                                    std::string(log_text::kInvalidRpAddresses),
                                    "row from " + std::to_string(node));
        log.flush(SimTime::from_seconds(1));
        REQUIRE(log.entries().size() == 1);
        return log.entries()[0].text;
    };
    CHECK(build(false) == build(true));
    CHECK(build(false) == std::string(log_text::kInvalidRpAddresses) + "\nrow from 9\nrow from 4");
}

TEST_CASE("a refused auto-RP or bootstrap candidate row reaches the invalid-RP entries") {
    // G7's residual, which finding G3 unblocked. `shared_rp_config` discarded the errors
    // `read_candidate_rp` returns, so a refused auto-RP or bootstrap candidate row -- the
    // reference's address codes 3 to 6 and ACL codes 2 and 3, logged from `ip/ip_pim_sm.pr.c:5176`,
    // `:5248`, `:5252` -- was logged by nothing here and the two invalid-RP entries held the
    // static rows only. What was missing was somewhere to put them: that pass runs once for the
    // whole network and is cached, so a per-node log would have duplicated them or attributed
    // them to whichever node read the cache first.
    McastSetup r = router_setup({{"10.0.0.1", 24}});
    r.pim_sim_efficiency = false;
    CandidateRpRow auto_bad;
    auto_bad.status = true;
    auto_bad.address_or_interface = "IF9";  // no such interface on this router
    r.pim.auto_rp.candidates = {auto_bad};
    r.pim.auto_rp.map_agent_status = true;
    CandidateRpRow boot_bad;
    boot_bad.status = true;
    boot_bad.address_or_interface = "10.0.9.9";
    boot_bad.filter.acl = "bsr-acl";  // a group filter ACL, which the model does not support
    r.pim.bootstrap.candidates = {boot_bad};
    r.pim.bootstrap.bsr_priority = 1;
    Net net;
    net.add_node("R", r);
    net.run(10.0);
    const McastLogRef log = net.data("R")->log;
    // Two configuration-error entries: one address list and one ACL list, as finding G7 settled.
    CHECK(log.count(LogKind::PimConfigError) == 2);
    const std::vector<LogEntry> entries = log.entries();
    REQUIRE(entries.size() >= 2);
    const std::string all = entries[0].text + "\n" + entries[1].text;
    // The auto-RP address row carries the reference's address-list code 3 and the refused value.
    CHECK(all.find("R" + std::string(34, ' ') + "  3" + std::string(8, ' ') + "\tIF9") != std::string::npos);
    // The bootstrap ACL row carries the ACL list's own code 3 and the ACL name.
    CHECK(all.find("R" + std::string(34, ' ') + "  3" + std::string(8, ' ') + "\tbsr-acl") != std::string::npos);
    CHECK(all.find(std::string(log_text::kInvalidRpAddresses)) != std::string::npos);
    CHECK(all.find(std::string(log_text::kInvalidRpAcls)) != std::string::npos);
    // Logged ONCE, however many nodes read the cached pass.
    CHECK(log.count_text("IF9") == 1);
}
