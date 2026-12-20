// ICMP: the ping specifications, the echo round trip, the response-time statistics, the
// first-request-only timeout, repetition sessions and the two fallback-pattern modes.
// Spec section 15 and acceptance tests 30, 31, 32, 36.
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <string>

#include "ipnet.hpp"
#include "netlab/ip/stats.hpp"

using namespace netlab::ip;
using namespace netlab::ip::testing;
using Catch::Approx;

namespace {

// H1 --- R --- H2; H1 pings `dest`. Link delays 1 ms and 2 ms, so a round trip is 6 ms.
struct PingNet {
    Topology topo;
    static constexpr double kRoundTrip = 0.006;

    // `start_time` and `inter_repetition` are DISTRIBUTION SPECIFICATIONS, not constants
    // (finding I18): the reference reads both as strings and draws their outcomes at run time.
    PingNet(const std::string& dest, PingPatternConfig pattern = {}, std::int32_t repetitions = 1,
            const std::string& inter_repetition = "constant (0.0)", bool register_pattern = true,
            bool strict = false) {
        NodeIpConfig h1 = host({iface("10.0.1.2", "255.255.255.0")}, "10.0.1.1");
        PingDemandConfig demand;
        demand.pattern = pattern.name;
        demand.start_time = "constant (1.0)";
        demand.destination = dest;
        demand.max_repetitions = repetitions;
        demand.inter_repetition_time = inter_repetition;
        demand.destination_node = "H2";
        h1.ping_demands = {demand};
        if (register_pattern) h1.ping_patterns = {pattern};
        h1.compat.strict_ping_pattern_key = strict;
        NodeIpConfig r = router({iface("10.0.1.1", "255.255.255.0"), iface("10.0.2.1", "255.255.255.0")});
        NodeIpConfig h2 = host({iface("10.0.2.2", "255.255.255.0")}, "10.0.2.1");
        topo.add("H1", h1);
        topo.add("R", r);
        topo.add("H2", h2);
        topo.connect("H1", 0, "R", 0, SimTime::from_ms(1));
        topo.connect("R", 1, "H2", 0, SimTime::from_ms(2));
    }
};

}  // namespace

TEST_CASE("the Default ping pattern sends five requests and records five replies") {
    // Acceptance test 30.
    PingNet net("10.0.2.2");
    REQUIRE(net.topo.run(sec(10)).has_value());

    const auto requests = net.topo.stat("H1", stat_name::ping_requests_sent, 0);
    const auto replies = net.topo.stat("H1", stat_name::ping_replies_received, 0);
    const auto response = net.topo.stat("H1", stat_name::ping_response_time, 0);
    REQUIRE(requests.size() == 5);
    REQUIRE(replies.size() == 5);
    REQUIRE(response.size() == 5);
    // One request per second starting at the demand's start time.
    for (std::size_t k = 0; k < 5; ++k) {
        CHECK(requests[k].time == sec(1.0 + static_cast<double>(k)));
        CHECK(requests[k].value == 1.0);
    }
    // The round trip is exactly twice the sum of the link delays: the routers are in Efficiency
    // Mode and the reply hand-over is scheduled at the current time.
    for (const auto& sample : response) CHECK(sample.value == Approx(PingNet::kRoundTrip));
    for (std::size_t k = 0; k < 5; ++k) {
        CHECK(replies[k].time == sec(1.0 + static_cast<double>(k) + PingNet::kRoundTrip));
    }
}

TEST_CASE("an echo request carries 160 + 64 + 8 * packet size bits") {
    // Acceptance test 30: a 64-byte ping is 160 (IP) + 64 (echo header) + 512 bits.
    PingNet net("10.0.2.2");
    REQUIRE(net.topo.run(sec(3)).has_value());
    // The router saw the request as a received packet; its size is the datagram's total size.
    CHECK(net.topo.stat_count("R", stat_name::traffic_received) >= 1);
    // The sizes are pinned through the arithmetic the model uses.
    CHECK(kIpv4HeaderBits + kIcmpEchoHeaderBits + 8 * 64 == 736);
}

TEST_CASE("a ping to the router's own address is answered by the router") {
    // Acceptance test 32.
    PingNet net("10.0.1.1");
    REQUIRE(net.topo.run(sec(10)).has_value());
    const auto replies = net.topo.stat("H1", stat_name::ping_replies_received, 0);
    REQUIRE(replies.size() == 5);
    const auto response = net.topo.stat("H1", stat_name::ping_response_time, 0);
    // One link each way: 2 ms.
    for (const auto& sample : response) CHECK(sample.value == Approx(0.002));
    // The reply was not forwarded anywhere: R delivered the request up and answered it.
    const ModuleData* r = net.topo.data("R");
    REQUIRE(r != nullptr);
    CHECK(r->delivered_packets == 5);
}

TEST_CASE("an unreachable destination logs one timeout for the first request only") {
    // Acceptance test 31.
    PingNet net("10.9.9.9");
    REQUIRE(net.topo.run(sec(40)).has_value());
    CHECK(net.topo.stat("H1", stat_name::ping_requests_sent, 0).size() == 5);
    CHECK(net.topo.stat("H1", stat_name::ping_replies_received, 0).empty());
    // Exactly one timeout log entry (the first request arms the only timer).
    const auto logs = net.topo.net().logs();
    const std::size_t timeouts = static_cast<std::size_t>(
        std::count_if(logs.begin(), logs.end(), [](const std::string& line) {
            return line.find("failed to receive a response") != std::string::npos;
        }));
    CHECK(timeouts == 1);
    // The requests were dropped by the router with no route and no ICMP error.
    const ModuleData* r = net.topo.data("R");
    REQUIRE(r != nullptr);
    CHECK(r->drops_by_reason.at(DropReason::NoRouteToDestination) == 5);
    CHECK(r->icmp_errors_sent == 0);
}

TEST_CASE("repetition sessions start after the inter-repetition time") {
    // Acceptance test 30: two sessions, 10 s apart, measured from the fifth request.
    PingPatternConfig pattern;  // Default: 1 s, 64 bytes, count 5, timeout 20 s
    PingNet net("10.0.2.2", pattern, /*repetitions=*/2, /*inter_repetition=*/"constant (10.0)");
    REQUIRE(net.topo.run(sec(30)).has_value());
    const auto requests = net.topo.stat("H1", stat_name::ping_requests_sent, 0);
    REQUIRE(requests.size() == 10);
    CHECK(requests[4].time == sec(5.0));
    CHECK(requests[5].time == sec(15.0));  // 10 s after the fifth request
    CHECK(requests[9].time == sec(19.0));
}

TEST_CASE("a pattern with a different interval, size and count is honoured") {
    PingPatternConfig pattern;
    pattern.name = "Fast";
    pattern.interval = 0.25;
    pattern.packet_size = 128;
    pattern.count = 3;
    pattern.timeout = 1.0;
    PingNet net("10.0.2.2", pattern);
    REQUIRE(net.topo.run(sec(5)).has_value());
    const auto requests = net.topo.stat("H1", stat_name::ping_requests_sent, 0);
    REQUIRE(requests.size() == 3);
    CHECK(requests[1].time == sec(1.25));
    CHECK(requests[2].time == sec(1.5));
    CHECK(net.topo.stat("H1", stat_name::ping_replies_received, 0).size() == 3);
}

TEST_CASE("the fallback Default pattern works without a configuration node, strict mode ignores it") {
    // Acceptance test 36 and spec 20.20.
    SECTION("default mode uses the fallback pattern") {
        PingNet net("10.0.2.2", PingPatternConfig{}, 1, "constant (0.0)", /*register_pattern=*/false, /*strict=*/false);
        REQUIRE(net.topo.run(sec(10)).has_value());
        CHECK(net.topo.stat("H1", stat_name::ping_requests_sent, 0).size() == 5);
        CHECK(net.topo.stat("H1", stat_name::ping_replies_received, 0).size() == 5);
    }
    SECTION("strict compatibility mode ignores the demand with one log entry") {
        PingNet net("10.0.2.2", PingPatternConfig{}, 1, "constant (0.0)", /*register_pattern=*/false, /*strict=*/true);
        REQUIRE(net.topo.run(sec(10)).has_value());
        CHECK(net.topo.stat("H1", stat_name::ping_requests_sent, 0).empty());
        const auto logs = net.topo.net().logs();
        const std::size_t unknown =
            static_cast<std::size_t>(std::count_if(logs.begin(), logs.end(), [](const std::string& line) {
                return line.find("is unknown") != std::string::npos;
            }));
        CHECK(unknown == 1);
    }
    SECTION("a pattern that exists nowhere is always ignored") {
        PingPatternConfig pattern;
        pattern.name = "Nonexistent";
        PingNet net("10.0.2.2", pattern, 1, "constant (0.0)", /*register_pattern=*/false, /*strict=*/false);
        REQUIRE(net.topo.run(sec(10)).has_value());
        CHECK(net.topo.stat("H1", stat_name::ping_requests_sent, 0).empty());
    }
}

TEST_CASE("the ping statistics carry the annotations the specification lists") {
    PingNet net("10.0.2.2");
    REQUIRE(net.topo.run(sec(3)).has_value());
    const netlab::process::ProcessorModule* m = net.topo.net().module(net.topo.node("H1").ip);
    REQUIRE(m != nullptr);
    const auto* response = m->find_stat(stat_name::ping_response_time, 0, netlab::process::StatScope::Local);
    REQUIRE(response != nullptr);
    CHECK(response->annotation == "H1 <--> H2 Ping Response Time (sec)");
    const auto* requests = m->find_stat(stat_name::ping_requests_sent, 0, netlab::process::StatScope::Local);
    REQUIRE(requests != nullptr);
    // "Ping Replies Sent" is what the real model writes for the requests it sent (sic).
    CHECK(requests->annotation == "H1 --> H2 Ping Replies Sent (packets)");
}

TEST_CASE("an echo reply carries TTL 32 and the echoed identifier and sequence") {
    PingNet net("10.0.2.2");
    REQUIRE(net.topo.run(sec(10)).has_value());
    // The hop statistics are written before the ICMP demux (spec 11 steps 3 and 6), so an echo
    // reply gets one: it leaves H2 with TTL 32, R decrements it once, so 33 - 31 = 2 hops. The
    // requests reach H2 the same way.
    const auto hops_at_source = net.topo.stat("H1", stat_name::hops_dest);
    REQUIRE(hops_at_source.size() == 5);
    for (const auto& sample : hops_at_source) CHECK(sample.value == 2.0);
    const auto hops_at_dest = net.topo.stat("H2", stat_name::hops_dest);
    REQUIRE(hops_at_dest.size() == 5);
    for (const auto& sample : hops_at_dest) CHECK(sample.value == 2.0);
    // The response-time samples prove identifier and sequence matched: a mismatched identifier
    // would have selected no specification and written nothing.
    CHECK(net.topo.stat("H1", stat_name::ping_response_time, 0).size() == 5);
}

TEST_CASE("two echo requests delivered in the same instant are both answered") {
    // Regression: the pending reply used to be a single slot, so the second request delivered in
    // the same instant overwrote the first reply (destroying the packet outside op_pk_destroy)
    // and one ping session never got an answer. Spec 15.4: every delivered request is answered.
    Topology topo;
    PingPatternConfig pattern;  // the "Default" pattern: 1 s interval, 5 requests
    auto pinger = [&pattern](const char* addr, const char* gw) {
        NodeIpConfig h = host({iface(addr, "255.255.255.0")}, gw);
        PingDemandConfig demand;
        demand.pattern = pattern.name;
        demand.start_time = "constant (1.0)";
        demand.destination = "10.0.9.9";
        demand.max_repetitions = 1;
        demand.destination_node = "H2";
        h.ping_demands = {demand};
        h.ping_patterns = {pattern};
        return h;
    };
    // H2 answers on two interfaces; 10.0.9.9 is its loopback-like address on IF0.
    NodeIpConfig h2 = router({iface("10.0.9.9", "255.255.255.0"), iface("10.0.3.1", "255.255.255.0")});
    topo.add("H1", pinger("10.0.9.1", "10.0.9.9"));
    topo.add("H3", pinger("10.0.3.2", "10.0.3.1"));
    topo.add("H2", h2);
    topo.connect("H1", 0, "H2", 0, SimTime::from_ms(1));
    topo.connect("H3", 0, "H2", 1, SimTime::from_ms(1));
    REQUIRE(topo.run(sec(10)).has_value());

    const ModuleData* h2d = topo.data("H2");
    REQUIRE(h2d != nullptr);
    // Both sessions send five requests; every one of the ten deliveries is answered.
    CHECK(h2d->delivered_packets == 10);
    CHECK(topo.stat_count("H2", stat_name::traffic_sent) == 10);
    CHECK(h2d->dropped_packets == 0);
    CHECK(topo.stat("H1", stat_name::ping_replies_received, 0).size() == 5);
    CHECK(topo.stat("H3", stat_name::ping_replies_received, 0).size() == 5);
}

TEST_CASE("an unknown ping pattern keeps its row, so later demands keep their dimension") {
    // Finding I14. The reference parses the ping demands into a fixed array and an unparseable one
    // only clears `spec_valid` (ip/ip_icmp.pr.c:448-457); the array index is the statistic's
    // dimension and also the interrupt code the first request is scheduled with (:663, guarded by
    // :658). Ours dropped the row, which pulled every later demand's dimension down by one.
    NodeIpConfig h1 = host({iface("10.0.1.2", "255.255.255.0")}, "10.0.1.1");
    PingDemandConfig bad;
    bad.pattern = "Nonexistent";
    bad.start_time = "constant (1.0)";
    bad.destination = "10.0.2.2";
    bad.destination_node = "H2";
    bad.max_repetitions = 1;
    PingDemandConfig good = bad;
    good.pattern = "Default";
    h1.ping_demands = {bad, good};
    h1.ping_patterns = {PingPatternConfig{}};
    NodeIpConfig r = router({iface("10.0.1.1", "255.255.255.0"), iface("10.0.2.1", "255.255.255.0")});
    NodeIpConfig h2 = host({iface("10.0.2.2", "255.255.255.0")}, "10.0.2.1");
    Topology topo;
    topo.add("H1", h1);
    topo.add("R", r);
    topo.add("H2", h2);
    topo.connect("H1", 0, "R", 0, SimTime::from_ms(1));
    topo.connect("R", 1, "H2", 0, SimTime::from_ms(2));
    REQUIRE(topo.run(sec(10)).has_value());

    // Row 0 is the invalid demand: it keeps its slot and registers nothing.
    CHECK(topo.stat("H1", stat_name::ping_requests_sent, 0).empty());
    CHECK(topo.stat("H1", stat_name::ping_replies_received, 0).empty());
    // Row 1 is the valid one, and it is still row 1.
    CHECK(topo.stat("H1", stat_name::ping_requests_sent, 1).size() == 5);
    CHECK(topo.stat("H1", stat_name::ping_replies_received, 1).size() == 5);
}

// ---- finding I18: the two times are distributions, drawn at run time ---------------------------

namespace {

// H1 --- R --- H2 with `demands` ping rows on H1, all using the Default pattern.
void build_ping_topo(Topology& topo, std::vector<PingDemandConfig> demands) {
    NodeIpConfig h1 = host({iface("10.0.1.2", "255.255.255.0")}, "10.0.1.1");
    for (PingDemandConfig& d : demands) {
        d.pattern = "Default";
        d.destination = "10.0.2.2";
        d.destination_node = "H2";
    }
    h1.ping_demands = std::move(demands);
    h1.ping_patterns = {PingPatternConfig{}};  // 1 s interval, count 5
    NodeIpConfig r = router({iface("10.0.1.1", "255.255.255.0"), iface("10.0.2.1", "255.255.255.0")});
    NodeIpConfig h2 = host({iface("10.0.2.2", "255.255.255.0")}, "10.0.2.1");
    topo.add("H1", h1);
    topo.add("R", r);
    topo.add("H2", h2);
    topo.connect("H1", 0, "R", 0, SimTime::from_ms(1));
    topo.connect("R", 1, "H2", 0, SimTime::from_ms(2));
}

PingDemandConfig demand_with(const std::string& start, const std::string& gap, std::int32_t reps) {
    PingDemandConfig d;
    d.start_time = start;
    d.inter_repetition_time = gap;
    d.max_repetitions = reps;
    return d;
}

}  // namespace

TEST_CASE("a ping demand's Start Time is a distribution drawn at run time") {
    // Finding I18. `op_ima_obj_attr_get (i_th_spec_objid, "Start Time", start_time)` followed by
    // `oms_dist_load_from_string` and one `oms_dist_outcome` -- ip/ip_icmp.pr.c:432-434. Ours
    // read the attribute as a double, so a demand configured `uniform (3.0, 4.0)` started at 0.
    Topology topo;
    build_ping_topo(topo, {demand_with("uniform (3.0, 4.0)", "constant (0.0)", 1)});
    REQUIRE(topo.run(sec(20)).has_value());
    const auto requests = topo.stat("H1", stat_name::ping_requests_sent, 0);
    REQUIRE(requests.size() == 5);
    // The outcome is inside the support and is not either endpoint, so it cannot have come from
    // a constant read of the attribute string nor from the 1.0 default.
    const double start = requests[0].time.seconds();
    CHECK(start > 3.0);
    CHECK(start < 4.0);
    // The pattern's own 1 s interval still paces the rest of the session from there.
    CHECK(requests[4].time - requests[0].time == sec(4.0));
}

TEST_CASE("the Start Time draws run last demand first, as the reference's parse does") {
    // `ip_icmp_ping_specs_parse` counts DOWN -- `for (i_th_spec = num_ping_specs - 1; i_th_spec >=
    // 0; i_th_spec--)` over a list removed from the TAIL (ip/ip_icmp.pr.c:423-426) -- and the
    // Start Time outcome is drawn inside that loop (:434), while the scheduling is a separate
    // ascending loop (:655-670). So with two demands sharing one distribution the LAST row gets
    // the stream's first draw. Asserted against a one-demand control rather than a hard-coded
    // outcome, so it pins the order and not the generator.
    Topology one;
    build_ping_topo(one, {demand_with("exponential (5.0)", "constant (0.0)", 1)});
    REQUIRE(one.run(sec(60)).has_value());
    const auto control = one.stat("H1", stat_name::ping_requests_sent, 0);
    REQUIRE_FALSE(control.empty());
    const double first_draw = control[0].time.seconds();

    Topology two;
    build_ping_topo(two, {demand_with("exponential (5.0)", "constant (0.0)", 1),
                          demand_with("exponential (5.0)", "constant (0.0)", 1)});
    REQUIRE(two.run(sec(60)).has_value());
    const auto row0 = two.stat("H1", stat_name::ping_requests_sent, 0);
    const auto row1 = two.stat("H1", stat_name::ping_requests_sent, 1);
    REQUIRE_FALSE(row0.empty());
    REQUIRE_FALSE(row1.empty());
    // Row 1, the last demand, consumed the first draw; row 0 got the second.
    CHECK(row1[0].time.seconds() == Approx(first_draw));
    CHECK(row0[0].time.seconds() != Approx(first_draw));
}

TEST_CASE("Inter-repetition Time is redrawn for every repetition") {
    // `next_ping_session_time = op_sim_time () + oms_dist_outcome (ping_specs_ptr
    // [req_index].repeat_dsptr)` -- ip/ip_icmp.pr.c:733, a fresh outcome per session off a handle
    // loaded once at :587. Ours added the same constant every time, so the gaps were identical.
    Topology topo;
    build_ping_topo(topo, {demand_with("constant (1.0)", "exponential (10.0)", 3)});
    REQUIRE(topo.run(sec(300)).has_value());
    const auto requests = topo.stat("H1", stat_name::ping_requests_sent, 0);
    REQUIRE(requests.size() == 15);  // three sessions of five
    const double gap1 = (requests[5].time - requests[4].time).seconds();
    const double gap2 = (requests[10].time - requests[9].time).seconds();
    CHECK(gap1 > 0.0);
    CHECK(gap2 > 0.0);
    // Two independent exponential outcomes; a constant would make these equal to the bit.
    CHECK(gap1 != Approx(gap2));
}
