// A point-to-point link that fails and recovers during a run (Network::fail / Network::recover on
// a link; findings K150 and K151). What is pinned here: the interrupt goes to `network wide`
// modules with the LINK as its source; a failed link carries nothing in either direction, by the
// rule "delivered when the link is up at the send", the reference's (K150, measured); a link's
// `condition` read during the run follows the timeline; what is refused; and that every one of
// those answers is the same at every partition and thread count, with the failing link's two ends
// in different partitions.
#include <catch2/catch_test_macros.hpp>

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
    // Up before the failure and from the recovery on, down in [100, 200).
    CHECK(cond == std::vector<std::pair<int, std::int64_t>>{{50, 1}, {100, 0}, {150, 0}, {200, 1}, {250, 1}});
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
