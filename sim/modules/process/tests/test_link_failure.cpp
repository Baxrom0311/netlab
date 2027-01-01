// A point-to-point link that fails and recovers during a run (Network::fail / Network::recover on
// a link; findings K150 and K151). What is pinned here: the interrupt goes to `network wide`
// modules with the LINK as its source; a failed link carries nothing in either direction, by the
// rule "delivered when the link is up at the send", the reference's (K150, measured); a link's
// `condition` read during the run follows the timeline; what is refused; and that every one of
// those answers is the same at every partition and thread count, with the failing link's two ends
// in different partitions.
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "testnet.hpp"

using namespace netlab;
using namespace netlab::process;
using namespace netlab::process::kp;
using namespace netlab::process::testing;

namespace {

struct Station {
    ObjId node = kInvalidObjId, mac = kInvalidObjId, tx = kInvalidObjId, rx = kInvalidObjId;
};

Station add_station(Network& net, const std::string& name, const std::string& mac_model, kernel::PartitionId part) {
    Station s;
    s.node = *net.add_node(name, part);
    ModuleAttrs a;
    a.process_model = mac_model;
    s.mac = *net.add_module(s.node, "mac", ModuleKind::Queue, a);
    a.process_model = "trx";
    s.tx = *net.add_module(s.node, "pt_0", ModuleKind::PtTx, a);
    s.rx = *net.add_module(s.node, "pr_0", ModuleKind::PtRx, a);
    (void)*net.add_stream(s.mac, s.tx, StreamAttrs{.src_index = 0, .dest_index = 0});
    (void)*net.add_stream(s.rx, s.mac, StreamAttrs{.src_index = 1, .dest_index = 0});
    return s;
}

// Transceivers pass what they get on: the transmitter onto the link (its output 0, the carrier),
// the receiver to its MAC (output 1).
void passthrough(Network& net, Hooks& trx) {
    trx.take_packets = false;
    trx.on_intrpt = [&net](Process& p, const Interrupt& in) {
        if (in.type != IntrptType::Stream) return;
        const bool is_rx = net.object(p.module().objid()).type == ObjType::PtRx;
        if (auto pk = op_pk_get(in.strm)) (void)op_pk_send(std::move(*pk), is_rx ? 1 : 0);
    };
}

// The send instants, in ms, against a 10 ms link that fails at 100 ms and recovers at 200 ms; the
// packet sent at instant k is 1000 + k bits from the first station and 2000 + k from the second,
// so a delivery names its sender and its instant. Which are delivered is the rule of K150, the
// link's state at the send, as the reference's kernel has it (the node-link-fail probe, run `l`):
//   50 -> 60 delivered; 89 -> 99 delivered; 90 -> 100 arrives at the failure, delivered;
//   95 -> 105 in flight at the failure, delivered; 100 sent at the failure, lost; 150 lost;
//   199 -> 209 sent while down, lost; 200 sent at the recovery, delivered; 250 delivered.
const std::vector<int> kSends = {50, 89, 90, 95, 100, 150, 199, 200, 250};
const std::vector<int> kDelivered = {50, 89, 90, 95, 200, 250};

struct Run {
    std::vector<Event> log;
    std::uint64_t drops_ab = 0, drops_cd = 0;
    std::size_t errors = 0;
};

// Two links, a-b (fails 100 ms, recovers 200 ms) and c-d (fails 94 ms, recovers 97 ms). With two
// partitions b and d are in the second; with three, d is in the third. Every MAC hears failures
// network wide and sends the schedule above.
Run run_two_links(std::uint32_t parts, std::uint32_t threads) {
    Run r;
    Network net({.seed = 5, .partitions = parts, .threads = threads});
    auto mac = add_scripted(net, "mac", &r.log);
    mac->failure = FailMode::NetworkWide;
    mac->recovery = FailMode::NetworkWide;
    auto trx = add_scripted(net, "trx");
    passthrough(net, *trx);
    const Station a = add_station(net, "a", "mac", 0);
    const Station b = add_station(net, "b", "mac", parts > 1 ? 1 : 0);
    const Station c = add_station(net, "c", "mac", 0);
    const Station d = add_station(net, "d", "mac", parts > 2 ? 2 : parts > 1 ? 1 : 0);
    LinkAttrs la;
    la.delay = ms(10);
    const ObjId ab = *net.add_link("a_b", LinkEnds{a.tx, a.rx, b.tx, b.rx}, la);
    const ObjId cd = *net.add_link("c_d", LinkEnds{c.tx, c.rx, d.tx, d.rx}, la);
    mac->on_init = [](Process&) {
        for (int t : kSends) (void)op_intrpt_schedule_self(ms(t), t);
    };
    const ObjId a_mac = a.mac, c_mac = c.mac;
    mac->on_intrpt = [a_mac, c_mac](Process& p, const Interrupt& in) {
        if (in.type != IntrptType::Self) return;
        const ObjId self = p.module().objid();
        const std::uint64_t base = self == a_mac || self == c_mac ? 1000 : 2000;
        if (auto pk = op_pk_create(base + static_cast<std::uint64_t>(in.code))) (void)op_pk_send(std::move(*pk), 0);
    };
    REQUIRE(net.fail(ab, ms(100)));
    REQUIRE(net.recover(ab, ms(200)));
    REQUIRE(net.fail(cd, ms(94)));
    REQUIRE(net.recover(cd, ms(97)));
    (void)net.run_until(sec(1));
    r.drops_ab = net.link_drops(ab);
    r.drops_cd = net.link_drops(cd);
    r.errors = net.errors().size();
    canonicalise(r.log);
    return r;
}

std::vector<int> delivered_to(const Run& r, const std::string& module, std::uint64_t base) {
    std::vector<int> got;
    for (const Event& e : r.log)
        if (e.module == module && e.type == IntrptType::Stream && e.pk_bits > base && e.pk_bits < base + 1000)
            got.push_back(static_cast<int>(e.pk_bits - base));
    return got;
}

bool same(const Run& x, const Run& y) {
    if (x.drops_ab != y.drops_ab || x.drops_cd != y.drops_cd || x.errors != y.errors || x.log.size() != y.log.size())
        return false;
    for (std::size_t i = 0; i < x.log.size(); ++i) {
        const Event& p = x.log[i];
        const Event& q = y.log[i];
        if (std::tie(p.module, p.type, p.code, p.strm, p.time, p.pk_bits, p.source) !=
            std::tie(q.module, q.type, q.code, q.strm, q.time, q.pk_bits, q.source))
            return false;
    }
    return true;
}

}  // namespace

TEST_CASE("K150 a failed link carries nothing, in either direction, by its state at the send",
          "[links][failure]") {
    const Run r = run_two_links(1, 1);
    REQUIRE(r.errors == 0);
    CHECK(delivered_to(r, "b.mac", 1000) == kDelivered);
    CHECK(delivered_to(r, "a.mac", 2000) == kDelivered);
    // Three lost each way on a-b: 100, 150 and 199.
    CHECK(r.drops_ab == 6);
    // c-d is down for [94, 97): 89 -> 99 and 90 -> 100 were sent before it and are in flight
    // across it, so they are delivered; 95 is sent in it and lost; 100, sent after the recovery,
    // is delivered. One lost each way.
    const std::vector<int> cd_delivered = {50, 89, 90, 100, 150, 199, 200, 250};
    CHECK(delivered_to(r, "d.mac", 1000) == cd_delivered);
    CHECK(delivered_to(r, "c.mac", 2000) == cd_delivered);
    CHECK(r.drops_cd == 2);
    // Each delivery arrives one link delay after its send.
    for (const Event& e : r.log)
        if (e.module == "b.mac" && e.type == IntrptType::Stream)
            CHECK(e.time == ms(static_cast<std::int64_t>(e.pk_bits - 1000) + 10));
}

TEST_CASE("K150 a link failure interrupts network-wide modules with the link as its source",
          "[links][failure]") {
    const Run r = run_two_links(1, 1);
    std::vector<std::tuple<std::string, IntrptType, SimTime>> seen;
    ObjId ab_source = kInvalidObjId;
    for (const Event& e : r.log) {
        if (e.type != IntrptType::Fail && e.type != IntrptType::Recover) continue;
        if (e.module == "a.mac" && e.time == ms(100)) ab_source = e.source;
        seen.emplace_back(e.module, e.type, e.time);
    }
    // Every MAC hears both links' failures and recoveries: 4 MACs x 4 events.
    CHECK(seen.size() == 16);
    // The source is the link object, not a node: the same object for every module, and not a's
    // node or b's (a failure of a node reports the node).
    REQUIRE(ab_source != kInvalidObjId);
    for (const Event& e : r.log)
        if ((e.type == IntrptType::Fail || e.type == IntrptType::Recover) && (e.time == ms(100) || e.time == ms(200)))
            CHECK(e.source == ab_source);
}

TEST_CASE("K150 a link's source, mode filtering and condition, read from inside the run", "[links][failure]") {
    Network net({.seed = 1});
    std::vector<Event> log;
    auto wide = add_scripted(net, "wide", &log);
    wide->failure = FailMode::NetworkWide;
    wide->recovery = FailMode::NetworkWide;
    auto local = add_scripted(net, "local", &log);
    local->failure = FailMode::LocalOnly;
    local->recovery = FailMode::LocalOnly;
    auto trx = add_scripted(net, "trx");
    passthrough(net, *trx);
    const Station a = add_station(net, "a", "wide", 0);
    const Station b = add_station(net, "b", "local", 0);
    LinkAttrs la;
    la.delay = ms(1);
    const ObjId lk = *net.add_link("a_b", LinkEnds{a.tx, a.rx, b.tx, b.rx}, la);
    std::vector<std::pair<int, std::int64_t>> cond;
    wide->on_init = [](Process&) {
        for (int t : {50, 100, 150, 200, 250}) (void)op_intrpt_schedule_self(ms(t), t);
    };
    wide->on_intrpt = [&cond, lk](Process&, const Interrupt& in) {
        if (in.type != IntrptType::Self) return;
        std::int64_t c = -1;
        (void)op_ima_obj_attr_get(lk, "condition", c);
        cond.emplace_back(in.code, c);
    };
    REQUIRE(net.fail(lk, ms(100)));
    REQUIRE(net.recover(lk, ms(200)));
    REQUIRE(net.run_until(sec(1)));
    // Up before the failure and from the recovery on, down in [100, 200) - except at the two
    // instants, where the reader has not yet taken the interrupt of the change (K190 (3)).
    //
    // A module that takes a change's interrupt reads the condition as it was until it has taken
    // that interrupt, and as it is after. The self interrupts at 100 and 200 ms run before the
    // Fail and Recover interrupts of their instant (checked below), so they read the link as it
    // was: 1 at the failure, 0 at the recovery. The reference never lets a module run between a
    // change and its interrupts - it delivers them inside the write - so what decides the value is
    // what it answers at the change's instant before the change and after it
    // (sim/tools/opnet/probes/node-link-fail/run.txt, run l, the link s0 <-> s1):
    //   :705 "NLNF SELF node=s0 module=mac t=1 type=3 code=101 ... link=1"    before the failure written at :706
    //   :715 "NLNF STRM node=s1 module=mac t=1 type=4 ... link=0"             after s1.mac's FAILURE, :713
    //   :719 "NLNF SELF node=s0 module=mac t=1.5 type=3 code=201 ... link=0"  before the recovery written at :720
    //   :729 "NLNF SELF node=s0 module=mac t=1.5 type=3 code=1011 ... link=1" after the recovery's WROTE, :728
    const std::vector<std::pair<int, std::int64_t>> want{{50, 1}, {100, 1}, {150, 0}, {200, 0}, {250, 1}};
    REQUIRE(cond.size() == want.size());
    for (std::size_t i = 0; i < want.size(); ++i) {
        INFO("self interrupt " << want[i].first << " ms");
        CHECK(cond[i].first == want[i].first);
        CHECK(cond[i].second == want[i].second);
    }
    const auto at = [&](IntrptType type, SimTime t, int code) {
        for (std::size_t i = 0; i < log.size(); ++i)
            if (log[i].module == "a.mac" && log[i].type == type && log[i].time == t &&
                (type != IntrptType::Self || log[i].code == code))
                return i;
        return log.size();
    };
    CHECK(at(IntrptType::Self, ms(100), 100) < at(IntrptType::Fail, ms(100), 0));
    CHECK(at(IntrptType::Self, ms(200), 200) < at(IntrptType::Recover, ms(200), 0));
    std::vector<std::tuple<std::string, IntrptType, SimTime, ObjId>> fr;
    for (const Event& e : log)
        if (e.type == IntrptType::Fail || e.type == IntrptType::Recover)
            fr.emplace_back(e.module, e.type, e.time, e.source);
    // Only the network-wide module hears a link: a link is no module's own object.
    CHECK(fr == std::vector<std::tuple<std::string, IntrptType, SimTime, ObjId>>{
                    {"a.mac", IntrptType::Fail, ms(100), lk}, {"a.mac", IntrptType::Recover, ms(200), lk}});
    // The stored attribute is the link's starting condition; the timeline answers the reader.
    CHECK(net.link_up(lk, ms(99)));
    CHECK_FALSE(net.link_up(lk, ms(100)));
    CHECK(net.link_up(lk, ms(200)));
    CHECK_FALSE(net.link_up(lk, ms(199)));
    CHECK(net.link_up(lk, ms(300)));
}

TEST_CASE("a node's condition read from inside the run: enabled when it was never given one", "[links][failure]") {
    // The reference's every node has `condition`, ENABLED by default. A node of ours with no
    // timeline and no attribute answered the read with NotFound until 2026-12-29.
    Network net({.seed = 1});
    auto mac = add_scripted(net, "mac");
    auto trx = add_scripted(net, "trx");
    passthrough(net, *trx);
    const Station a = add_station(net, "a", "mac", 0);
    const Station b = add_station(net, "b", "mac", 0);
    const Station c = add_station(net, "c", "mac", 0);
    net.set_attr(c.node, "condition", AttrValue{std::int64_t{1}});
    std::vector<std::int64_t> got;
    bool asked = false;
    mac->on_init = [&](Process&) {
        if (asked) return;
        asked = true;
        for (const ObjId n : {a.node, b.node, c.node}) {
            std::int64_t v = -1;
            got.push_back(op_ima_obj_attr_get(n, "condition", v).has_value() ? v : -9);
        }
    };
    REQUIRE(net.fail(b.node, ms(0)));
    REQUIRE(net.run_until(ms(10)));
    // a: no timeline, no attribute; b: a timeline, failed at 0; c: the attribute, enabled.
    CHECK(got == std::vector<std::int64_t>{1, 0, 1});
}

TEST_CASE("K150 a link created disabled carries nothing until it is recovered", "[links][failure]") {
    Network net({.seed = 1});
    std::vector<Event> log;
    auto mac = add_scripted(net, "mac", &log);
    auto trx = add_scripted(net, "trx");
    passthrough(net, *trx);
    const Station a = add_station(net, "a", "mac", 0);
    const Station b = add_station(net, "b", "mac", 0);
    LinkAttrs la;
    la.delay = ms(1);
    la.condition = false;
    const ObjId lk = *net.add_link("a_b", LinkEnds{.tx_a = a.tx, .rx_b = b.rx}, la);
    const ObjId a_mac = a.mac;
    mac->on_init = [a_mac](Process& p) {
        if (p.module().objid() != a_mac) return;
        for (int t : {10, 30}) (void)op_intrpt_schedule_self(ms(t), t);
    };
    mac->on_intrpt = [](Process&, const Interrupt& in) {
        if (in.type != IntrptType::Self) return;
        if (auto pk = op_pk_create(static_cast<std::uint64_t>(in.code))) (void)op_pk_send(std::move(*pk), 0);
    };
    CHECK(net.fail(lk, ms(5)).error() == KpError::InvalidArgument);  // already down
    REQUIRE(net.recover(lk, ms(20)));
    REQUIRE(net.run_until(sec(1)));
    std::vector<std::uint64_t> got;
    for (const Event& e : log)
        if (e.module == "b.mac" && e.type == IntrptType::Stream) got.push_back(e.pk_bits);
    CHECK(got == std::vector<std::uint64_t>{30});
    CHECK(net.link_drops(lk) == 1);
}

TEST_CASE("K150 what fail and recover refuse on a link", "[links][failure]") {
    Network net({.seed = 1});
    auto mac = add_scripted(net, "mac");
    auto trx = add_scripted(net, "trx");
    passthrough(net, *trx);
    const Station a = add_station(net, "a", "mac", 0);
    const Station b = add_station(net, "b", "mac", 0);
    LinkAttrs la;
    la.delay = ms(1);
    const ObjId lk = *net.add_link("a_b", LinkEnds{a.tx, a.rx, b.tx, b.rx}, la);
    // Alternating, from the link's condition (enabled): a recovery first is refused.
    CHECK(net.recover(lk, ms(10)).error() == KpError::InvalidArgument);
    REQUIRE(net.fail(lk, ms(10)));
    CHECK(net.fail(lk, ms(20)).error() == KpError::InvalidArgument);     // already down
    CHECK(net.recover(lk, ms(10)).error() == KpError::InvalidArgument);  // not after the failure
    CHECK(net.recover(lk, ms(5)).error() == KpError::InvalidArgument);
    REQUIRE(net.recover(lk, ms(20)));
    // A bus is not a point-to-point link.
    const ObjId bus = *net.add_bus("bus", BusAttrs{});
    CHECK(net.fail(bus, ms(30)).error() == KpError::InvalidObject);
    // From inside the run: refused, the run is reading the timeline.
    KpStatus inside;
    const ObjId a_mac = a.mac;
    mac->on_init = [&](Process& p) {
        if (p.module().objid() == a_mac) inside = net.fail(lk, ms(40));
    };
    REQUIRE(net.run_until(ms(30), false));
    CHECK(inside.error() == KpError::Running);
    // Between runs, not before now.
    CHECK(net.fail(lk, ms(25)).error() == KpError::InvalidArgument);
    CHECK(net.fail(lk, ms(30)));
}

TEST_CASE("K150 link failure and carriage are identical across partitions and threads",
          "[links][failure][determinism]") {
    const Run base = run_two_links(1, 1);
    REQUIRE(base.errors == 0);
    REQUIRE(base.drops_ab == 6);
    for (auto [parts, threads] : {std::pair{2u, 1u}, std::pair{2u, 2u}, std::pair{2u, 4u}, std::pair{3u, 1u},
                                  std::pair{3u, 2u}, std::pair{3u, 4u}}) {
        const Run r = run_two_links(parts, threads);
        INFO("partitions " << parts << " threads " << threads);
        CHECK(same(base, r));
    }
}

// Finding K152: a node's outage within a reception, which every receiver asks of its own node.
// The rule is a link's (K150): a failure covers [t_fail, t_recover), and the interval asked about
// is closed, so a reception ending at the failure instant overlaps it and one starting at the
// recovery instant does not.
TEST_CASE("K152 node_outage_within at every edge of a node's failure", "[links][failure][k152]") {
    Network net({.seed = 1});
    auto mac = add_scripted(net, "mac");
    auto trx = add_scripted(net, "trx");
    passthrough(net, *trx);
    const Station a = add_station(net, "a", "mac", 0);
    const Station b = add_station(net, "b", "mac", 0);
    const Station c = add_station(net, "c", "mac", 0);
    net.set_attr(c.node, "condition", AttrValue{std::int64_t{0}});  // disabled from the start
    REQUIRE(net.fail(a.node, ms(100)));
    REQUIRE(net.recover(a.node, ms(200)));
    REQUIRE(net.fail(a.node, ms(300)));

    using O = std::optional<Network::NodeOutage>;
    auto outage = [&](ObjId n, int from, int to) { return net.node_outage_within(n, ms(from), ms(to)); };
    auto down_up = [](const O& o) {
        return o ? std::pair{o->down.ps(), o->up ? o->up->ps() : std::int64_t{-1}} : std::pair{std::int64_t{-2}, std::int64_t{-2}};
    };
    auto p = [](int down, int up) { return std::pair{ms(down).ps(), up < 0 ? std::int64_t{-1} : ms(up).ps()}; };
    // Before the failure, and ending one picosecond short of it.
    CHECK_FALSE(outage(a.node, 10, 99).has_value());
    CHECK_FALSE(net.node_outage_within(a.node, ms(10), ms(100) - SimTime::from_ps(1)).has_value());
    // Ending exactly at the failure instant: down from it.
    CHECK(down_up(outage(a.node, 10, 100)) == p(100, -1));
    // Starting at the failure, inside it, and ending at the recovery instant: down, and the
    // recovery is within (from, to] only when `to` reaches it.
    CHECK(down_up(outage(a.node, 100, 150)) == p(100, -1));
    CHECK(down_up(outage(a.node, 120, 199)) == p(120, -1));
    CHECK(down_up(outage(a.node, 120, 200)) == p(120, 200));
    // Spanning the whole failure.
    CHECK(down_up(outage(a.node, 50, 250)) == p(100, 200));
    // Starting at the recovery instant: up throughout.
    CHECK_FALSE(outage(a.node, 200, 299).has_value());
    CHECK(net.node_up_throughout(a.node, ms(200), ms(299)));
    // The second failure, never recovered.
    CHECK(down_up(outage(a.node, 250, 400)) == p(300, -1));
    // A node that never fails, and one disabled from the start (before the run: its attribute).
    CHECK(net.node_up_throughout(b.node, ms(0), sec(10)));
    CHECK(down_up(outage(c.node, 0, 10)) == p(0, -1));
    // Once the run has started, the disabled node holds a constant timeline and still reads down,
    // its `condition` the same.
    REQUIRE(net.run_until(ms(1), false));
    CHECK(net.condition_has_timeline(c.node));
    CHECK_FALSE(net.condition_at(c.node, ms(5)));
    CHECK(down_up(outage(c.node, 5, 10)) == p(5, -1));
    CHECK_FALSE(net.condition_has_timeline(b.node));
    CHECK(net.node_up_throughout(b.node, ms(0), sec(10)));
    (void)mac;
}

// Finding K154, measured in the reference (run `k` of sim/tools/opnet/probes/node-link-fail/):
// while a node is disabled its modules take no interrupt -- not their self interrupts, not a
// remote one, not a forced remote one, not a stream arrival, not a statistic wire, not a link's
// failure -- and none is deferred to the recovery. A stream arrival stays queued in its stream
// with no interrupt, so the next arrival's op_pk_get takes it first. The node's own failure
// interrupt (at the failure instant) and its recovery interrupt are delivered. A transceiver has
// no process in the reference (its pipeline is the kernel's), so ours keeps running: here one
// writes a statistic during the outage, whose wire into the disabled node's module is withheld.
namespace {

struct K154Run {
    std::vector<Event> log;
    std::size_t errors = 0;
    std::string messages;  // the run's errors, for INFO
};

K154Run run_k154(std::uint32_t parts, std::uint32_t threads) {
    K154Run r;
    Network net({.seed = 3, .partitions = parts, .threads = threads});
    const kernel::PartitionId pb = parts > 1 ? 1 : 0;
    auto m = add_scripted(net, "m", &r.log);
    m->failure = FailMode::NetworkWide;
    m->recovery = FailMode::NetworkWide;
    auto a = add_scripted(net, "a", &r.log);
    a->failure = FailMode::NetworkWide;
    a->recovery = FailMode::NetworkWide;
    auto gen = add_scripted(net, "gen");
    auto rx = add_scripted(net, "rx");
    auto f = add_scripted(net, "f");
    auto tx = add_scripted(net, "tx");
    auto rr = add_scripted(net, "r");
    rr->failure = FailMode::LocalOnly;
    auto q = add_scripted(net, "q");
    const ObjId bm = add_proc(net, "nb", "m", "m", pb);
    const ObjId bgen = add_proc(net, "nb", "gen", "gen", pb);
    const ObjId brx = add_proc(net, "nb", "rx", "rx", pb, ModuleKind::PtRx);
    (void)add_proc(net, "na", "a", "a", 0);
    const ObjId atx = add_proc(net, "na", "tx", "tx", 0, ModuleKind::PtTx);
    (void)add_proc(net, "nc", "f", "f", pb);  // in b's partition: a remote interrupt cannot cross one
    const ObjId br = add_proc(net, "nb", "r", "r", pb);
    const ObjId bq = add_proc(net, "nb", "q", "q", pb);
    (void)br;
    const ObjId nb = net.object(bm).parent;
    // Inside the node's own failure interrupt the node still takes what its modules deliver to
    // each other, and so does a delivery made from that delivery (the reference interrupts
    // before it disables, finding K190): r forces 11 to q, which forces 12 to m, all at 1.0.
    rr->on_intrpt = [nb, bq](Process&, const Interrupt& in) {
        if (in.type == IntrptType::Fail && in.source == nb) (void)op_intrpt_force_remote(11, bq);
    };
    q->on_intrpt = [bm](Process&, const Interrupt& in) {
        if (in.type == IntrptType::Remote && in.code == 11) (void)op_intrpt_force_remote(12, bm);
    };
    REQUIRE(net.add_stream(bgen, bm, StreamAttrs{.src_index = 0, .dest_index = 0}));
    REQUIRE(net.add_statwire(brx, bm, StatwireAttrs{.src_stat = "Test.Busy", .dest_index = 0}));
    LinkAttrs la;
    la.delay = ms(1);
    const ObjId lk = *net.add_link("na_nb", LinkEnds{.tx_a = atx, .rx_b = brx}, la);
    // The packets the node's own generator sent before it failed, arriving during the outage
    // (1.375) and after it (2.375).
    gen->on_init = [](Process&) {
        (void)op_pk_send_delayed(*op_pk_create(100), 0, sec(1.375));
        (void)op_pk_send_delayed(*op_pk_create(200), 0, sec(2.375));
    };
    m->on_init = [](Process&) {
        for (auto [t, code] : {std::pair{0.5, 1}, std::pair{1.25, 2}, std::pair{2.5, 3}})
            (void)op_intrpt_schedule_self(sec(t), code);
    };
    Stathandle busy;
    rx->on_init = [&busy](Process&) {
        busy = *op_stat_reg("Test.Busy", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
        (void)op_intrpt_schedule_self(sec(1.46875), 1);
        (void)op_intrpt_schedule_self(sec(2.75), 0);
    };
    rx->on_intrpt = [&busy](Process&, const Interrupt& in) {
        if (in.type == IntrptType::Self) (void)op_stat_write(busy, in.code == 1 ? 1.0 : 0.0);
    };
    f->on_init = [bm](Process&) {
        (void)op_intrpt_schedule_remote(sec(1.3125), 7, bm);
        (void)op_intrpt_schedule_remote(sec(2.25), 8, bm);
        (void)op_intrpt_schedule_self(sec(1.625), 9);
        (void)op_intrpt_schedule_self(sec(2.625), 10);
    };
    f->on_intrpt = [bm](Process&, const Interrupt& in) {
        if (in.type == IntrptType::Self) (void)op_intrpt_force_remote(in.code, bm);
    };
    (void)tx;
    REQUIRE(net.fail(nb, sec(1.0)));
    REQUIRE(net.recover(nb, sec(2.0)));
    REQUIRE(net.fail(lk, sec(1.5)));
    REQUIRE(net.recover(lk, sec(1.75)));
    (void)net.run_until(sec(3));
    r.errors = net.errors().size();
    for (const auto& e : net.errors()) r.messages += e.message + "\n";
    canonicalise(r.log);
    return r;
}

// K154's mark, failing_node_, in two partitions at once: in each, node a<p> fails at 1.0 and its
// r forces, from inside that failure interrupt, 11 to q (which forces 12 to m, both on a<p>), 21 to
// x on c<p> (a node of the same partition disabled since 0.5) and 31 to y on d<p> (up). The mark
// exempts only the failing node's own modules: 12 and 31 arrive, 21 does not.
std::vector<Event> run_k154_mark(std::uint32_t parts, std::uint32_t threads, std::size_t* errors) {
    std::vector<Event> log;
    Network net({.seed = 5, .partitions = parts, .threads = threads});
    for (int p = 0; p < 2; ++p) {
        const kernel::PartitionId pid = parts > 1 ? static_cast<kernel::PartitionId>(p) : 0;
        const std::string sfx = std::to_string(p);
        auto r = add_scripted(net, "r" + sfx, &log);
        r->failure = FailMode::LocalOnly;
        auto q = add_scripted(net, "q" + sfx, &log);
        (void)add_scripted(net, "m" + sfx, &log);
        (void)add_scripted(net, "x" + sfx, &log);
        (void)add_scripted(net, "y" + sfx, &log);
        (void)add_proc(net, "a" + sfx, "r", "r" + sfx, pid);
        const ObjId aq = add_proc(net, "a" + sfx, "q", "q" + sfx, pid);
        const ObjId am = add_proc(net, "a" + sfx, "m", "m" + sfx, pid);
        const ObjId cx = add_proc(net, "c" + sfx, "x", "x" + sfx, pid);
        const ObjId dy = add_proc(net, "d" + sfx, "y", "y" + sfx, pid);
        const ObjId na = net.object(am).parent;
        const ObjId nc = net.object(cx).parent;
        r->on_intrpt = [na, aq, cx, dy](Process&, const Interrupt& in) {
            if (in.type != IntrptType::Fail || in.source != na) return;
            (void)op_intrpt_force_remote(11, aq);
            (void)op_intrpt_force_remote(21, cx);
            (void)op_intrpt_force_remote(31, dy);
        };
        q->on_intrpt = [am](Process&, const Interrupt& in) {
            if (in.type == IntrptType::Remote && in.code == 11) (void)op_intrpt_force_remote(12, am);
        };
        REQUIRE(net.fail(nc, sec(0.5)));
        REQUIRE(net.fail(na, sec(1.0)));
    }
    (void)net.run_until(sec(2));
    *errors = net.errors().size();
    canonicalise(log);
    return log;
}

std::vector<std::tuple<std::string, IntrptType, double, int>> k154_mark_seen(const std::vector<Event>& log) {
    std::vector<std::tuple<std::string, IntrptType, double, int>> got;
    for (const Event& e : log)
        if (e.type != IntrptType::BeginSim) got.emplace_back(e.module, e.type, e.time.seconds(), e.code);
    return got;
}

std::vector<std::tuple<IntrptType, double, int, std::uint64_t>> k154_seen(const K154Run& r, const std::string& module) {
    std::vector<std::tuple<IntrptType, double, int, std::uint64_t>> got;
    for (const Event& e : r.log)
        if (e.module == module) got.emplace_back(e.type, e.time.seconds(), e.code, e.pk_bits);
    return got;
}

}  // namespace

TEST_CASE("K154 a disabled node's modules take no interrupt but their own failure and recovery",
          "[links][failure][k154]") {
    const K154Run r = run_k154(1, 1);
    INFO(r.messages);
    REQUIRE(r.errors == 0);
    using T = IntrptType;
    // Delivered at 1.0: the remote interrupt 12, forced from inside the node's own failure
    // interrupt by way of q. Withheld, none deferred: self 1.25, remote 1.3125, the stream arrival 1.375, the statistic
    // wire 1.46875, the link's failure 1.5 and recovery 1.75, the forced remote 1.625. The stream
    // arrival of 2.375 is the first stream interrupt, and its op_pk_get takes the packet that
    // waited since 1.375 (100 bits), not its own (200).
    const std::vector<std::tuple<IntrptType, double, int, std::uint64_t>> want = {
        {T::Self, 0.5, 1, 0},    {T::Remote, 1.0, 12, 0}, {T::Fail, 1.0, 0, 0},  {T::Recover, 2.0, 0, 0},
        {T::Remote, 2.25, 8, 0},
        {T::Stream, 2.375, 0, 100}, {T::Self, 2.5, 3, 0}, {T::Remote, 2.625, 10, 0}, {T::Stat, 2.75, 0, 0},
    };
    CHECK(k154_seen(r, "nb.m") == want);
    // A module elsewhere hears everything: the node's failure and recovery, the link's.
    std::vector<std::pair<IntrptType, double>> heard;
    for (const Event& e : r.log)
        if (e.module == "na.a") heard.emplace_back(e.type, e.time.seconds());
    CHECK(heard == std::vector<std::pair<IntrptType, double>>{
                       {T::Fail, 1.0}, {T::Fail, 1.5}, {T::Recover, 1.75}, {T::Recover, 2.0}});
}

TEST_CASE("K154 what a disabled node's modules take is the same at every partition and thread count",
          "[links][failure][k154][determinism]") {
    const K154Run base = run_k154(1, 1);
    REQUIRE(base.errors == 0);
    for (auto [parts, threads] : {std::pair{2u, 1u}, std::pair{2u, 2u}, std::pair{2u, 4u}}) {
        const K154Run r = run_k154(parts, threads);
        INFO("partitions " << parts << " threads " << threads);
        INFO(r.messages);
        CHECK(r.errors == 0);
        CHECK(k154_seen(r, "nb.m") == k154_seen(base, "nb.m"));
        CHECK(k154_seen(r, "na.a") == k154_seen(base, "na.a"));
    }
}

TEST_CASE("K154 the failure interrupt's mark exempts only the failing node's modules, per partition",
          "[links][failure][k154][determinism]") {
    std::size_t errors = 0;
    const auto base = k154_mark_seen(run_k154_mark(1, 1, &errors));
    REQUIRE(errors == 0);
    using T = IntrptType;
    std::vector<std::tuple<std::string, IntrptType, double, int>> want;
    for (const std::string p : {"0", "1"}) {
        want.emplace_back("a" + p + ".m", T::Remote, 1.0, 12);  // the failing node's own: delivered
        want.emplace_back("a" + p + ".q", T::Remote, 1.0, 11);
        want.emplace_back("a" + p + ".r", T::Fail, 1.0, 0);
        want.emplace_back("d" + p + ".y", T::Remote, 1.0, 31);  // a node that is up: delivered
        // c<p>.x, on a disabled node of the same partition, takes nothing: 21 is withheld.
    }
    std::sort(want.begin(), want.end());
    auto sorted = base;
    std::sort(sorted.begin(), sorted.end());
    CHECK(sorted == want);
    for (auto [parts, threads] : {std::pair{2u, 1u}, std::pair{2u, 2u}, std::pair{2u, 4u}}) {
        std::size_t e = 0;
        const auto got = k154_mark_seen(run_k154_mark(parts, threads, &e));
        INFO("partitions " << parts << " threads " << threads);
        CHECK(e == 0);
        CHECK(got == base);
    }
}

TEST_CASE("K154 a module a start hook makes a transceiver after its node was failed is exempt",
          "[links][failure][k154]") {
    // The wireless medium turns its radio modules into transceivers in a before_start hook
    // (Network::make_radio_transceiver), after a test or a scenario has already failed the node.
    // The exemption is decided once every kind is final, so the radio keeps its interrupts.
    std::vector<Event> log;
    Network net({.seed = 7});
    auto rad = add_scripted(net, "rad", &log);
    auto m = add_scripted(net, "m", &log);
    rad->on_init = [](Process&) { (void)op_intrpt_schedule_self(sec(1.5), 1); };
    m->on_init = [](Process&) { (void)op_intrpt_schedule_self(sec(1.5), 2); };
    const ObjId r = add_proc(net, "n", "rad", "rad");
    const ObjId mm = add_proc(net, "n", "m", "m");
    REQUIRE(net.fail(net.object(r).parent, sec(1.0)));
    net.before_start([r](Network& n) { return n.make_radio_transceiver(r, ModuleKind::RaRx, 1); });
    REQUIRE(net.run_until(sec(2)));
    CHECK(net.errors().empty());
    std::size_t rad_self = 0, m_self = 0;
    for (const Event& e : log) {
        if (e.type != IntrptType::Self) continue;
        if (e.module == "n.rad") ++rad_self;
        if (e.module == "n.m") ++m_self;
    }
    (void)mm;
    CHECK(rad_self == 1);  // a transceiver: not withheld
    CHECK(m_self == 0);    // a processor of the same node: withheld
}

TEST_CASE("K154 a node disabled from the start takes no interrupt, begsim included; its recovery runs the initial state",
          "[links][failure][k154]") {
    // MEASURED, runs `d` and `r` of node-link-fail (sim/tools/opnet/probes/node-link-fail/run-dr.txt):
    // s1 disabled from the start by its node's `condition`, with no failure. In `d` no module of s1
    // is invoked once: no begsim, no remote or forced remote interrupt. In `r` it is enabled at 2 s;
    // its modules' first invocation is the recovery interrupt, which runs the INIT state, and
    // INIT's self interrupts for earlier times are refused as times in the past.
    struct Out {
        std::vector<double> inits, self, remote;
        std::vector<std::string> errors;
    };
    const auto run = [](bool recover) {
        Out out;
        std::vector<Event> log;
        Network net({.seed = 9});
        auto m = add_scripted(net, "m", &log);
        auto o = add_scripted(net, "o", &log);
        m->recovery = FailMode::LocalOnly;
        m->failure = FailMode::LocalOnly;
        m->on_init = [&out](Process&) {
            out.inits.push_back(op_sim_time()->seconds());
            for (double t : {0.5, 1.5, 2.5}) (void)op_intrpt_schedule_self(sec(t), static_cast<int>(t * 10));
        };
        const ObjId mm = add_proc(net, "n", "m", "m");
        (void)add_proc(net, "up", "o", "o");
        // From a node that is up: a remote interrupt during the outage and one after, and a forced
        // one during it.
        o->on_init = [mm](Process&) {
            (void)op_intrpt_schedule_remote(sec(0.75), 7, mm);
            (void)op_intrpt_schedule_remote(sec(1.75), 8, mm);
            (void)op_intrpt_schedule_self(sec(0.875), 9);
        };
        o->on_intrpt = [mm](Process&, const Interrupt& in) {
            if (in.type == IntrptType::Self && in.code == 9) (void)op_intrpt_force_remote(10, mm);
        };
        const ObjId n = net.object(mm).parent;
        net.set_attr(n, "condition", AttrValue{std::int64_t{0}});  // disabled from the start
        if (recover) {
            REQUIRE(net.recover(n, sec(1.0)));
            REQUIRE(net.fail(n, sec(2.0)));
        }
        REQUIRE(net.run_until(sec(3)));
        for (const auto& e : net.errors()) out.errors.push_back(e.message);
        for (const Event& e : log) {
            if (e.module != "n.m") continue;
            if (e.type == IntrptType::Self) out.self.push_back(e.time.seconds());
            if (e.type == IntrptType::Remote) out.remote.push_back(e.time.seconds());
        }
        return out;
    };
    SECTION("never enabled: no module of the node is invoked once (run d)") {
        const Out out = run(false);
        CHECK(out.inits.empty());
        CHECK(out.self.empty());
        CHECK(out.remote.empty());
        CHECK(out.errors.empty());
    }
    SECTION("enabled at 1 s and failed at 2 s: the recovery runs INIT, whose earlier times are refused (run r)") {
        const Out out = run(true);
        CHECK(out.inits == std::vector<double>{1.0});  // the recovery interrupt is the first invocation
        CHECK(out.self == std::vector<double>{1.5});   // 0.5 is in the past at 1.0; 2.5 is in the outage
        CHECK(out.remote == std::vector<double>{1.75});  // 0.75 and the forced one at 0.875 were withheld
        CHECK(out.errors == std::vector<std::string>{"n.m: interrupt scheduled in the past"});
    }
}

TEST_CASE("K154 a node enabled late draws the same random numbers as one up from the start",
          "[links][failure][k154][rng]") {
    // A process's stream is keyed by the seed, its module's full name and the module's process
    // count (rng.md), never by when it first runs. A node disabled from the start and enabled at
    // 1 s takes its first invocation (the recovery, which runs INIT) at 1 s; its first draw must
    // be the one it makes at 0 s when it is up throughout, and the node that is up in both runs
    // must draw the same either way.
    struct Out {
        std::vector<std::uint64_t> late, up;
        std::vector<double> late_init_at;
    };
    const auto run = [](bool enabled_late) {
        Out out;
        std::vector<Event> log;
        Network net({.seed = 23});
        auto m = add_scripted(net, "k154_late", &log);
        auto o = add_scripted(net, "k154_up", &log);
        m->recovery = FailMode::LocalOnly;
        m->on_init = [&out](Process& p) {
            out.late_init_at.push_back(op_sim_time()->seconds());
            out.late = {p.rng().next_u64(), p.rng().next_u64(), p.rng().next_u64()};
        };
        o->on_init = [&out](Process& p) { out.up = {p.rng().next_u64(), p.rng().next_u64(), p.rng().next_u64()}; };
        const ObjId mm = add_proc(net, "late", "m", "k154_late");
        (void)add_proc(net, "up", "o", "k154_up");
        if (enabled_late) {
            const ObjId n = net.object(mm).parent;
            net.set_attr(n, "condition", AttrValue{std::int64_t{0}});  // disabled from the start
            REQUIRE(net.recover(n, sec(1.0)));
        }
        REQUIRE(net.run_until(sec(2)));
        CHECK(net.errors().empty());
        return out;
    };
    const Out from_start = run(false);
    const Out late = run(true);
    CHECK(from_start.late_init_at == std::vector<double>{0.0});
    CHECK(late.late_init_at == std::vector<double>{1.0});
    REQUIRE(from_start.late.size() == 3);
    CHECK(late.late == from_start.late);  // the late node's first draws: the same stream, unshifted
    CHECK(late.up == from_start.up);
    CHECK(late.late != late.up);
}

TEST_CASE("K154 a processor running a model marked as a kernel transceiver is exempt", "[links][failure][k154]") {
    std::vector<Event> log;
    Network net({.seed = 11});
    auto trx = add_scripted(net, "k154_trx", &log);
    auto m = add_scripted(net, "k154_proc", &log);
    net.models().mark_kernel_transceiver("k154_trx");
    trx->on_init = [](Process&) { (void)op_intrpt_schedule_self(sec(1.5), 1); };
    m->on_init = [](Process&) { (void)op_intrpt_schedule_self(sec(1.5), 2); };
    (void)add_proc(net, "n", "t", "k154_trx");
    const ObjId mm = add_proc(net, "n", "m", "k154_proc");
    REQUIRE(net.fail(net.object(mm).parent, sec(1.0)));
    REQUIRE(net.run_until(sec(2)));
    CHECK(net.errors().empty());
    std::size_t trx_self = 0, m_self = 0;
    for (const Event& e : log) {
        if (e.type != IntrptType::Self) continue;
        if (e.module == "n.t") ++trx_self;
        if (e.module == "n.m") ++m_self;
    }
    CHECK(trx_self == 1);
    CHECK(m_self == 0);
}
