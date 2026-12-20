// FIB tests: longest-prefix match against a brute-force reference, administrative distance and
// backup promotion, multipath next-hop choice, default-route preference, the recursion limit and
// the Route Table statistics. Spec sections 13 and acceptance tests 7, 8, 20, 21, 22, 23, 39.
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <map>
#include <random>
#include <vector>

#include "netlab/ip/fib.hpp"

using namespace netlab::ip;
using netlab::SimTime;
using netlab::netaddr::Ipv4Address;
using netlab::netaddr::Ipv4Prefix;

namespace {

Ipv4Prefix p(const char* s) { return Ipv4Prefix::parse(s).value(); }
Ipv4Address a(const char* s) { return Ipv4Address::parse(s).value(); }

// A lookup that always takes the first next hop.
Uniform01 first_hop() {
    return Uniform01{[] { return 0.0; }};
}

NextHop hop(const char* address, std::int32_t iface, double metric = 0) {
    NextHop h;
    h.addr = a(address);
    h.port = PortInfo{iface, 0};
    h.metric = metric;
    return h;
}

Fib make_fib(std::int32_t threshold = -1) {
    Fib f;
    f.set_usage_threshold(threshold);
    // Packet-based load balancing, so every lookup draws again; the destination-based cache has
    // a test of its own at the end of this file.
    f.set_load_type(0);
    // Every address is "on a local network" so that port verification never gets in the way;
    // the interface is taken from the hop the caller supplies.
    f.set_port_resolver([](Ipv4Address) { return PortInfo{}; });
    return f;
}

}  // namespace

TEST_CASE("longest prefix match agrees with a brute-force reference") {
    Fib fib = make_fib();
    std::mt19937_64 rng(20261209);
    std::vector<std::pair<Ipv4Prefix, std::int32_t>> reference;
    for (int k = 0; k < 400; ++k) {
        const auto raw = static_cast<std::uint32_t>(rng());
        const auto len = static_cast<unsigned>(rng() % 32) + 1;  // keep /0 out of the tree
        const Ipv4Prefix prefix{Ipv4Address{raw}, len};
        const auto iface = static_cast<std::int32_t>(k % 7);
        AddOptions opt;
        opt.indirect_next_hop = true;
        NextHop h;
        h.addr = prefix.network();
        h.port = PortInfo{iface, 0};
        if (fib.add(prefix, h, RouteProto::Static, 1, 0, opt).outcome == AddOutcome::Created) {
            reference.emplace_back(prefix, iface);
        } else {
            // The prefix already existed: the reference keeps the first owner.
        }
    }
    REQUIRE(reference.size() > 300);

    for (int k = 0; k < 5000; ++k) {
        const Ipv4Address target{static_cast<std::uint32_t>(rng())};
        // Brute force: the longest prefix that contains the address.
        const Ipv4Prefix* best = nullptr;
        std::int32_t best_iface = kIfaceInvalid;
        for (const auto& [prefix, iface] : reference) {
            if (!prefix.contains(target)) continue;
            if (best == nullptr || prefix.length() > best->length()) {
                best = &prefix;
                best_iface = iface;
            }
        }
        const LookupResult r = fib.lookup(target, first_hop());
        if (best == nullptr) {
            CHECK_FALSE(r.found);
        } else {
            REQUIRE(r.found);
            CHECK(r.matched == *best);
            CHECK(r.port.iface == best_iface);
        }
    }
}

TEST_CASE("administrative distance decides the owner and keeps the loser as a backup") {
    Fib fib = make_fib();
    AddOptions opt;
    opt.indirect_next_hop = true;
    // Acceptance test 20: OSPF (110) then RIP (120).
    CHECK(fib.add(p("10.0.0.0/8"), hop("192.168.0.2", 1, 5), RouteProto::Ospf, 110, 0, opt).outcome ==
          AddOutcome::Created);
    CHECK(fib.add(p("10.0.0.0/8"), hop("192.168.1.2", 2, 3), RouteProto::Rip, 120, 0, opt).outcome ==
          AddOutcome::Backed);
    const RouteEntry* e = fib.find(p("10.0.0.0/8"));
    REQUIRE(e != nullptr);
    CHECK(e->proto == RouteProto::Ospf);
    REQUIRE(e->backups.size() == 1);
    CHECK(e->backups.front().proto == RouteProto::Rip);

    // A better distance replaces the owner and pushes it onto the backup list.
    CHECK(fib.add(p("10.0.0.0/8"), hop("192.168.2.2", 3), RouteProto::Eigrp, 90, 0, opt).outcome ==
          AddOutcome::Replaced);
    e = fib.find(p("10.0.0.0/8"));
    REQUIRE(e != nullptr);
    CHECK(e->proto == RouteProto::Eigrp);
    REQUIRE(e->backups.size() == 2);
    CHECK(e->backups[0].proto == RouteProto::Ospf);
    CHECK(e->backups[1].proto == RouteProto::Rip);

    // When the owner withdraws, the head backup's install hook is called.
    int ospf_installs = 0;
    fib.register_install_hook(RouteProto::Ospf, 0, [&](Ipv4Prefix prefix) {
        ++ospf_installs;
        AddOptions o;
        o.indirect_next_hop = true;
        return fib.add(prefix, hop("192.168.0.2", 1, 5), RouteProto::Ospf, 110, 0, o).outcome !=
               AddOutcome::Rejected;
    });
    CHECK(fib.route_delete(p("10.0.0.0/8"), RouteProto::Eigrp, 0));
    CHECK(ospf_installs == 1);
    e = fib.find(p("10.0.0.0/8"));
    REQUIRE(e != nullptr);
    CHECK(e->proto == RouteProto::Ospf);
    // The remaining backup survived the promotion.
    REQUIRE(e->backups.size() == 1);
    CHECK(e->backups.front().proto == RouteProto::Rip);
}

TEST_CASE("equal distance from the same protocol is multipath, from another protocol a backup") {
    Fib fib = make_fib();
    AddOptions opt;
    opt.indirect_next_hop = true;
    CHECK(fib.add(p("10.0.0.0/8"), hop("1.1.1.1", 1), RouteProto::Ospf, 110, 0, opt).outcome == AddOutcome::Created);
    CHECK(fib.add(p("10.0.0.0/8"), hop("2.2.2.2", 2), RouteProto::Ospf, 110, 0, opt).outcome == AddOutcome::HopAdded);
    CHECK(fib.find(p("10.0.0.0/8"))->hops.size() == 2);
    // Spec 20.13: the same distance from a different protocol is not multipath.
    CHECK(fib.add(p("10.0.0.0/8"), hop("3.3.3.3", 3), RouteProto::Rip, 110, 0, opt).outcome == AddOutcome::Backed);
    CHECK(fib.find(p("10.0.0.0/8"))->hops.size() == 2);
}

TEST_CASE("multipath next-hop choice is proportional to 1/metric") {
    AddOptions opt;
    opt.indirect_next_hop = true;
    SECTION("equal metrics spread uniformly") {
        Fib fib = make_fib(-1);
        (void)fib.add(p("10.0.0.0/8"), hop("1.1.1.1", 1), RouteProto::Ospf, 110, 0, opt);
        (void)fib.add(p("10.0.0.0/8"), hop("2.2.2.2", 2), RouteProto::Ospf, 110, 0, opt);
        // u < 0.5 -> hop 0, u >= 0.5 -> hop 1 (weights 1 and 1, total 2, draw = u*2).
        double u = 0;
        Uniform01 draw{[&u] { return u; }};
        u = 0.25;
        CHECK(fib.lookup(a("10.1.2.3"), draw).port.iface == 1);
        u = 0.75;
        CHECK(fib.lookup(a("10.1.2.3"), draw).port.iface == 2);
    }
    SECTION("metrics 10 and 20 give 2/3 and 1/3") {
        Fib fib = make_fib(-1);
        (void)fib.add(p("10.0.0.0/8"), hop("1.1.1.1", 1, 10), RouteProto::Ospf, 110, 0, opt);
        (void)fib.add(p("10.0.0.0/8"), hop("2.2.2.2", 2, 20), RouteProto::Ospf, 110, 0, opt);
        // total = 1/10 + 1/20 = 0.15; hop 0 wins while u*0.15 < 0.1, i.e. u < 2/3.
        double u = 0;
        Uniform01 draw{[&u] { return u; }};
        u = 0.66;
        CHECK(fib.lookup(a("10.1.2.3"), draw).port.iface == 1);
        u = 0.67;
        CHECK(fib.lookup(a("10.1.2.3"), draw).port.iface == 2);
    }
    SECTION("Multipath Routes Threshold 1 always uses the first hop") {
        Fib fib = make_fib(1);
        (void)fib.add(p("10.0.0.0/8"), hop("1.1.1.1", 1), RouteProto::Ospf, 110, 0, opt);
        (void)fib.add(p("10.0.0.0/8"), hop("2.2.2.2", 2), RouteProto::Ospf, 110, 0, opt);
        double u = 0.99;
        Uniform01 draw{[&u] { return u; }};
        CHECK(fib.lookup(a("10.1.2.3"), draw).port.iface == 1);
    }
}

TEST_CASE("the gateway of last resort follows the default-route preference rules") {
    Fib fib = make_fib();
    // Resolution needs the next hop to be reachable: make 192.168.x.y directly connected.
    fib.set_port_resolver([](Ipv4Address address) {
        if (Ipv4Prefix::parse("192.168.0.0/16")->contains(address)) return PortInfo{1, 0};
        return PortInfo{};
    });
    AddOptions opt;
    CHECK(fib.add(Ipv4Prefix::default_route(), hop("192.168.0.1", kIfaceInvalid, 5), RouteProto::Rip, 120, 0, opt)
              .outcome == AddOutcome::DefaultStored);
    REQUIRE(fib.gateway_of_last_resort().has_value());
    CHECK(fib.gateway_of_last_resort()->addr == a("192.168.0.1"));
    // Rule (1): the lower administrative distance wins.
    (void)fib.add(Ipv4Prefix::default_route(), hop("192.168.0.2", kIfaceInvalid, 50), RouteProto::Ospf, 110, 0, opt);
    CHECK(fib.gateway_of_last_resort()->addr == a("192.168.0.2"));
    // An unresolvable candidate is ignored.
    (void)fib.add(Ipv4Prefix::default_route(), hop("172.16.0.1", kIfaceInvalid), RouteProto::Static, 1, 0, opt);
    CHECK(fib.gateway_of_last_resort()->addr == a("192.168.0.2"));
    // A lookup with no matching prefix falls back on it; "ignore defaults" does not.
    CHECK(fib.lookup(a("8.8.8.8"), first_hop()).via_default);
    CHECK_FALSE(fib.lookup(a("8.8.8.8"), first_hop(), /*ignore_defaults=*/true).found);
    // Withdrawing the best candidate promotes the next one.
    CHECK(fib.route_delete(Ipv4Prefix::default_route(), RouteProto::Ospf, 0));
    CHECK(fib.gateway_of_last_resort()->addr == a("192.168.0.1"));
}

TEST_CASE("a static route stays unresolved until a non-default route to its next hop appears") {
    Fib fib;
    fib.set_usage_threshold(-1);
    fib.set_port_resolver([](Ipv4Address address) {
        if (Ipv4Prefix::parse("192.168.0.0/24")->contains(address)) return PortInfo{1, 0};
        return PortInfo{};
    });
    AddOptions opt;
    // 10.0.0.0/8 via 172.16.5.5, which is reachable through nothing yet.
    CHECK(fib.add(p("10.0.0.0/8"), hop("172.16.5.5", kIfaceInvalid), RouteProto::Static, 1, 0, opt).outcome ==
          AddOutcome::Rejected);
    CHECK(fib.find(p("10.0.0.0/8")) == nullptr);
    CHECK(fib.unresolved_count() == 1);
    // A default route does not resolve it.
    (void)fib.add(Ipv4Prefix::default_route(), hop("192.168.0.1", kIfaceInvalid), RouteProto::Static, 1, 0, opt);
    CHECK(fib.find(p("10.0.0.0/8")) == nullptr);
    // A specific route to the next hop does.
    (void)fib.add(p("172.16.0.0/16"), hop("192.168.0.1", 1), RouteProto::Ospf, 110, 0, opt);
    REQUIRE(fib.find(p("10.0.0.0/8")) != nullptr);
    CHECK(fib.find(p("10.0.0.0/8"))->proto == RouteProto::Static);
    // The resolving route is flagged.
    CHECK(fib.find(p("172.16.0.0/16"))->resolves_static);
}

TEST_CASE("Null0 next hop and an invalid output interface are reported to the caller") {
    Fib fib = make_fib();
    AddOptions opt;
    opt.indirect_next_hop = true;
    NextHop null0;
    null0.port = PortInfo{kIfaceNull0, 0};
    (void)fib.add(p("10.0.0.0/8"), null0, RouteProto::Static, 1, 0, opt);
    const LookupResult r = fib.lookup(a("10.1.1.1"), first_hop());
    REQUIRE(r.found);
    CHECK(r.port.iface == kIfaceNull0);
}

TEST_CASE("recursive resolution resolves a chain of 15 and fails on 16 or on a loop") {
    AddOptions opt;
    opt.indirect_next_hop = true;
    auto build_chain = [&opt](int length) {
        Fib fib;
        fib.set_usage_threshold(-1);
        fib.set_port_resolver([](Ipv4Address) { return PortInfo{}; });
        // 10.k.0.0/16 -> next hop 10.(k+1).0.1, the last one directly connected.
        for (int k = 0; k < length; ++k) {
            NextHop h;
            h.addr = Ipv4Address{static_cast<std::uint8_t>(10), static_cast<std::uint8_t>(k + 1), 0, 1};
            if (k == length - 1) h.port = PortInfo{1, 0};
            const Ipv4Prefix prefix{Ipv4Address{static_cast<std::uint8_t>(10), static_cast<std::uint8_t>(k), 0, 0},
                                    16};
            (void)fib.add(prefix, h, RouteProto::Static, 1, 0, opt);
        }
        return fib;
    };
    SECTION("15 steps resolve") {
        Fib fib = build_chain(15);
        const LookupResult r = fib.lookup(a("10.0.5.5"), first_hop());
        CHECK(r.found);
        CHECK(r.port.iface == 1);
        CHECK(r.steps == 15);
    }
    SECTION("16 steps fail") {
        Fib fib = build_chain(16);
        const LookupResult r = fib.lookup(a("10.0.5.5"), first_hop());
        CHECK_FALSE(r.found);
        CHECK(r.loop);
    }
    SECTION("a two-route loop is detected, not walked to the limit") {
        Fib fib;
        fib.set_usage_threshold(-1);
        fib.set_port_resolver([](Ipv4Address) { return PortInfo{}; });
        (void)fib.add(p("10.0.0.0/16"), hop("10.1.0.1", kIfaceInvalid), RouteProto::Static, 1, 0, opt);
        (void)fib.add(p("10.1.0.0/16"), hop("10.0.0.1", kIfaceInvalid), RouteProto::Static, 1, 0, opt);
        const LookupResult r = fib.lookup(a("10.0.5.5"), first_hop());
        CHECK_FALSE(r.found);
        CHECK(r.loop);
        CHECK(r.steps <= 3);
    }
}

TEST_CASE("Route Table statistics count additions, deletions and the table size") {
    Fib fib = make_fib();
    std::map<FibStat, std::vector<double>> samples;
    fib.set_stat_sink([&samples](FibStat which, double value) { samples[which].push_back(value); });
    AddOptions opt;
    opt.indirect_next_hop = true;
    // Acceptance test 23: three additions give three samples and sizes 1, 2, 3.
    (void)fib.add(p("10.0.0.0/8"), hop("1.1.1.1", 1), RouteProto::Static, 1, 0, opt);
    (void)fib.add(p("11.0.0.0/8"), hop("1.1.1.1", 1), RouteProto::Static, 1, 0, opt);
    (void)fib.add(p("12.0.0.0/8"), hop("1.1.1.1", 1), RouteProto::Static, 1, 0, opt);
    CHECK(samples[FibStat::RouteAdditions].size() == 3);
    CHECK(samples[FibStat::Size] == std::vector<double>{1, 2, 3});
    // A `Local` /32 route writes no sample, but it does count as a table entry: only the
    // statistic write is suppressed, not the entry count (spec 13.8, correction 20.34).
    (void)fib.add(p("192.168.1.1/32"), hop("192.168.1.1", 1), RouteProto::Local, 0, 0, opt);
    CHECK(samples[FibStat::Size].size() == 3);
    CHECK(fib.size() == 4);
    // Deleting one writes a deletion and the new size (10.0.0.0/8, 12.0.0.0/8 and the Local /32).
    CHECK(fib.route_delete(p("11.0.0.0/8"), RouteProto::Static, 0));
    CHECK(samples[FibStat::RouteDeletions].size() == 1);
    CHECK(samples[FibStat::Size].back() == 3.0);
    // Deleting the hidden `Local` route writes too, and the count comes back down.
    CHECK(fib.route_delete(p("192.168.1.1/32"), RouteProto::Local, 0));
    CHECK(samples[FibStat::RouteDeletions].size() == 2);
    CHECK(samples[FibStat::Size].back() == 2.0);
    CHECK(fib.size() == 2);
    // Removing one next hop of a two-hop entry writes a next-hop update and keeps the entry.
    (void)fib.add(p("10.0.0.0/8"), hop("2.2.2.2", 2), RouteProto::Static, 1, 0, opt);
    CHECK(fib.entry_delete(p("10.0.0.0/8"), a("2.2.2.2"), RouteProto::Static, 0));
    CHECK(samples[FibStat::NextHopUpdates].size() == 1);
    CHECK(fib.find(p("10.0.0.0/8")) != nullptr);
}

// Finding I17. `Fib::add`'s same-owner branch is `Entry_Add` case 2 and
// `Inet_Cmn_Rte_Table_Entry_Update` at once; this pins the half of that conflation whose answer is
// the same under either eventual split. Matching an existing hop and rewriting its metric is what
// `ip_cmn_rte_next_hop_update` (ip_cmn_rte_table.ex.c:5983-6043) does, and
// `Inet_Cmn_Rte_Table_Entry_Update:3908-3913` writes `Next_Hop_Update` and `Any_Update` whenever it
// reports a change -- which a matched hop always does, `changed` being incremented unconditionally
// at `:6039`. Appending a hop writes neither (case 2, finding I13).
TEST_CASE("re-announcing an existing next hop writes a next-hop update; a new hop writes none") {
    Fib fib = make_fib();
    std::map<FibStat, std::vector<double>> samples;
    fib.set_stat_sink([&samples](FibStat which, double value) { samples[which].push_back(value); });
    AddOptions opt;
    opt.indirect_next_hop = true;
    (void)fib.add(p("10.0.0.0/8"), hop("1.1.1.1", 1), RouteProto::Rip, 120, 0, opt);
    const std::size_t after_create = samples[FibStat::TotalUpdates].size();
    CHECK(samples[FibStat::NextHopUpdates].empty());

    // Same owner, same distance, a hop already in the list with a new metric: an update.
    NextHop again = hop("1.1.1.1", 1);
    again.metric = 7;
    (void)fib.add(p("10.0.0.0/8"), again, RouteProto::Rip, 120, 0, opt);
    const RouteEntry* e = fib.find(p("10.0.0.0/8"));
    REQUIRE(e != nullptr);
    REQUIRE(e->hops.size() == 1);
    CHECK(e->hops[0].metric == 7);
    CHECK(samples[FibStat::NextHopUpdates].size() == 1);
    CHECK(samples[FibStat::TotalUpdates].size() == after_create + 1);

    // Same owner, same distance, a hop that is NOT in the list: case 2, an append, no statistic.
    (void)fib.add(p("10.0.0.0/8"), hop("2.2.2.2", 2), RouteProto::Rip, 120, 0, opt);
    e = fib.find(p("10.0.0.0/8"));
    REQUIRE(e != nullptr);
    CHECK(e->hops.size() == 2);
    CHECK(samples[FibStat::NextHopUpdates].size() == 1);
    CHECK(samples[FibStat::TotalUpdates].size() == after_create + 1);
}

TEST_CASE("a non-owner's withdrawal only touches the backup list") {
    Fib fib = make_fib();
    AddOptions opt;
    opt.indirect_next_hop = true;
    (void)fib.add(p("10.0.0.0/8"), hop("1.1.1.1", 1), RouteProto::Ospf, 110, 0, opt);
    (void)fib.add(p("10.0.0.0/8"), hop("2.2.2.2", 2), RouteProto::Rip, 120, 0, opt);
    CHECK(fib.route_delete(p("10.0.0.0/8"), RouteProto::Rip, 0));
    const RouteEntry* e = fib.find(p("10.0.0.0/8"));
    REQUIRE(e != nullptr);
    CHECK(e->proto == RouteProto::Ospf);
    CHECK(e->backups.empty());
    // `entry_delete` from a non-owner is a silent success.
    CHECK(fib.entry_delete(p("10.0.0.0/8"), a("2.2.2.2"), RouteProto::Rip, 0));
    CHECK(fib.find(p("10.0.0.0/8"))->hops.size() == 1);
}

TEST_CASE("entries() is ordered by (network, length), never by insertion order") {
    Fib fib = make_fib();
    AddOptions opt;
    opt.indirect_next_hop = true;
    const char* prefixes[] = {"10.1.0.0/16", "10.0.0.0/8", "10.1.2.0/24", "9.0.0.0/8"};
    for (const char* s : prefixes) (void)fib.add(p(s), hop("1.1.1.1", 1), RouteProto::Static, 1, 0, opt);
    std::vector<std::string> got;
    for (const RouteEntry& e : fib.entries()) got.push_back(e.prefix.to_string());
    const std::vector<std::string> want = {"9.0.0.0/8", "10.0.0.0/8", "10.1.0.0/16", "10.1.2.0/24"};
    CHECK(got == want);
}

TEST_CASE("destination-based load balancing keeps a flow on one hop until ITS entry changes") {
    // Acceptance test 20, last clause. The default `Load Balancing Options` is
    // Destination-Based, so a given (source, destination) pair always takes the same next hop.
    //
    // Rewritten for finding I9. This case used to assert that ANY table change moved the flow,
    // which is what our `touch()` did by clearing the whole cache. The reference does not: its
    // dest-src entries survive a table change and are re-validated lazily on use
    // (`ip_cmn_rte_table.ex.c:4129-4162`). It re-looks-up only when `last_update_time` has passed
    // the entry's stamp, and re-picks only when the entry the lookup now matches is a DIFFERENT
    // entry; a next hop that goes away purges precisely its own keys (`:4435-4457`). So an
    // unrelated routing update leaves every live flow on the path it had.
    Fib fib = make_fib(-1);
    fib.set_load_type(1);
    SimTime now_value{};
    fib.set_clock([&now_value] { return now_value; });
    AddOptions opt;
    opt.indirect_next_hop = true;
    (void)fib.add(p("10.0.0.0/8"), hop("1.1.1.1", 1), RouteProto::Ospf, 110, 0, opt);
    (void)fib.add(p("10.0.0.0/8"), hop("2.2.2.2", 2), RouteProto::Ospf, 110, 0, opt);

    double u = 0.9;  // the draw that selects the second hop
    Uniform01 draw{[&u] { return u; }};
    const Ipv4Address src = a("192.168.0.1");
    const std::int32_t first = fib.lookup(a("10.1.2.3"), draw, false, src).port.iface;
    CHECK(first == 2);
    // A draw that would pick the other hop changes nothing: the flow is cached.
    u = 0.1;
    for (int k = 0; k < 10; ++k) {
        CHECK(fib.lookup(a("10.1.2.3"), draw, false, src).port.iface == first);
    }
    // Another source is a different flow and draws for itself.
    CHECK(fib.lookup(a("10.1.2.3"), draw, false, a("192.168.0.2")).port.iface == 1);
    // An UNRELATED table change does not move the flow: the entry it matches is still the same
    // entry and still has the hop, so no draw is taken.
    now_value = now_value + SimTime::from_seconds(1);
    (void)fib.add(p("11.0.0.0/8"), hop("1.1.1.1", 1), RouteProto::Ospf, 110, 0, opt);
    CHECK(fib.lookup(a("10.1.2.3"), draw, false, src).port.iface == first);
    CHECK(fib.hop_cache_size() == 2);

    SECTION("a different entry winning the destination does move it") {
        // A more specific prefix now matches 10.1.2.3, so the matched entry is not the one the
        // hop was chosen out of and the flow draws again.
        now_value = now_value + SimTime::from_seconds(1);
        (void)fib.add(p("10.1.0.0/16"), hop("3.3.3.3", 3), RouteProto::Ospf, 110, 0, opt);
        (void)fib.add(p("10.1.0.0/16"), hop("4.4.4.4", 4), RouteProto::Ospf, 110, 0, opt);
        CHECK(fib.lookup(a("10.1.2.3"), draw, false, src).port.iface == 3);
    }

    SECTION("a different entry that happens to carry the same hop moves it too") {
        // The reference compares the matched ENTRY (`best_entry_ptr !=
        // dest_src_entry_ptr->route_entry_ptr`, `ip_cmn_rte_table.ex.c:4140`), not the hop, so a
        // new entry winning the destination re-picks even when the cached hop is one of its own.
        // Without that comparison the cached 2.2.2.2 would simply be found again.
        now_value = now_value + SimTime::from_seconds(1);
        (void)fib.add(p("10.1.0.0/16"), hop("2.2.2.2", 2), RouteProto::Ospf, 110, 0, opt);
        (void)fib.add(p("10.1.0.0/16"), hop("5.5.5.5", 5), RouteProto::Ospf, 110, 0, opt);
        u = 0.9;  // the draw that selects the second hop of the new entry
        CHECK(fib.lookup(a("10.1.2.3"), draw, false, src).port.iface == 5);
    }

    SECTION("losing the cached hop from the same entry also moves it") {
        now_value = now_value + SimTime::from_seconds(1);
        CHECK(fib.entry_delete(p("10.0.0.0/8"), a("2.2.2.2"), RouteProto::Ospf, 0));
        CHECK(fib.lookup(a("10.1.2.3"), draw, false, src).port.iface == 1);
    }

    SECTION("packet-based balancing draws for every packet") {
        Fib per_packet = make_fib(-1);
        per_packet.set_load_type(0);
        (void)per_packet.add(p("10.0.0.0/8"), hop("1.1.1.1", 1), RouteProto::Ospf, 110, 0, opt);
        (void)per_packet.add(p("10.0.0.0/8"), hop("2.2.2.2", 2), RouteProto::Ospf, 110, 0, opt);
        double v = 0.9;
        Uniform01 d2{[&v] { return v; }};
        CHECK(per_packet.lookup(a("10.1.2.3"), d2, false, src).port.iface == 2);
        v = 0.1;
        CHECK(per_packet.lookup(a("10.1.2.3"), d2, false, src).port.iface == 1);
    }
}

TEST_CASE("the entry count survives a visibility change for the same prefix") {
    // Regression: `Fib::add`'s replace branch used to leave the counter alone, so a hidden
    // `Local` route replacing a visible route (or the other way round) made `Route Table.Size`
    // drift for the rest of the run.
    AddOptions opt;
    opt.indirect_next_hop = true;
    SECTION("a hidden Local route replaces a visible protocol route") {
        Fib fib = make_fib();
        (void)fib.add(p("192.168.1.1/32"), hop("10.0.0.1", 1), RouteProto::Ospf, 110, 0, opt);
        CHECK(fib.size() == 1);
        (void)fib.add(p("192.168.1.1/32"), hop("192.168.1.1", 1), RouteProto::Local, 0, 0, opt);
        REQUIRE(fib.find(p("192.168.1.1/32")) != nullptr);
        CHECK(fib.find(p("192.168.1.1/32"))->hidden);
        CHECK(fib.size() == 1);          // one entry, whatever its visibility
        CHECK(fib.entry_count() == 1);
    }
    SECTION("a visible protocol route replaces a hidden Local route") {
        Fib fib = make_fib();
        (void)fib.add(p("192.168.1.1/32"), hop("192.168.1.1", 1), RouteProto::Local, 10, 0, opt);
        CHECK(fib.size() == 1);
        (void)fib.add(p("192.168.1.1/32"), hop("10.0.0.1", 1), RouteProto::Ospf, 5, 0, opt);
        REQUIRE(fib.find(p("192.168.1.1/32")) != nullptr);
        CHECK_FALSE(fib.find(p("192.168.1.1/32"))->hidden);
        CHECK(fib.size() == 1);
        CHECK(fib.entry_count() == 1);
    }
}

TEST_CASE("a protocol can install and withdraw equal-cost default routes one hop at a time") {
    // Regression: a second /0 next hop used to overwrite the first, and withdrawing one hop
    // erased the whole gateway of last resort (spec 13.5).
    Fib fib = make_fib();
    fib.set_usage_threshold(-1);
    AddOptions opt;
    opt.indirect_next_hop = true;
    const Ipv4Prefix dflt = Ipv4Prefix::default_route();
    (void)fib.add(dflt, hop("10.0.0.1", 1), RouteProto::Ospf, 110, 7, opt);
    (void)fib.add(dflt, hop("10.0.0.2", 2), RouteProto::Ospf, 110, 7, opt);
    REQUIRE(fib.default_candidates().size() == 1);
    CHECK(fib.default_candidates()[0].hops.size() == 2);
    REQUIRE(fib.gateway_of_last_resort().has_value());
    // Withdrawing one next hop leaves the other one as the gateway of last resort.
    CHECK(fib.entry_delete(dflt, a("10.0.0.2"), RouteProto::Ospf, 7));
    REQUIRE(fib.default_candidates().size() == 1);
    REQUIRE(fib.default_candidates()[0].hops.size() == 1);
    REQUIRE(fib.gateway_of_last_resort().has_value());
    CHECK(fib.gateway_of_last_resort()->addr == a("10.0.0.1"));
    // Withdrawing the last one removes the candidate and the gateway.
    CHECK(fib.entry_delete(dflt, a("10.0.0.1"), RouteProto::Ospf, 7));
    CHECK(fib.default_candidates().empty());
    CHECK_FALSE(fib.gateway_of_last_resort().has_value());
    // `route_delete` still erases the whole candidate in one step.
    (void)fib.add(dflt, hop("10.0.0.1", 1), RouteProto::Ospf, 110, 7, opt);
    (void)fib.add(dflt, hop("10.0.0.2", 2), RouteProto::Ospf, 110, 7, opt);
    CHECK(fib.route_delete(dflt, RouteProto::Ospf, 7));
    CHECK(fib.default_candidates().empty());
}

TEST_CASE("a long chain of recursive static routes resolves without recursion") {
    // Regression: `Fib::add` and `recheck_unresolved` called each other, one stack frame per
    // link of the chain, and re-walked the whole pending list on every resolution. 50k links
    // used to overflow the stack; now it is one flat loop (20.35).
    Fib fib = make_fib();
    AddOptions opt;
    constexpr std::uint32_t kLinks = 50000;
    auto addr_of = [](std::uint32_t k) {
        return Ipv4Address{0x0A000001u + (k << 8)};  // 10.0.k.1 and onwards
    };
    auto prefix_of = [](std::uint32_t k) { return Ipv4Prefix{Ipv4Address{0x0A000000u + (k << 8)}, 24}; };
    // Listed in reverse: route k's next hop lives in route (k-1)'s prefix, so every route stays
    // pending until the head arrives.
    for (std::uint32_t k = kLinks; k >= 1; --k) {
        NextHop h;
        h.addr = addr_of(k - 1);
        (void)fib.add(prefix_of(k), h, RouteProto::Static, 1, 0, opt);
    }
    CHECK(fib.unresolved_count() == kLinks);
    // The head carries its own port info, so it is accepted at once, and the whole chain
    // unwinds inside this single call.
    NextHop head;
    head.addr = addr_of(0);
    head.port = PortInfo{0, 0};
    (void)fib.add(prefix_of(0), head, RouteProto::Static, 1, 0, opt);
    CHECK(fib.unresolved_count() == 0);
    CHECK(fib.entry_count() == kLinks + 1);
}

TEST_CASE("a default route is a gateway candidate, not a counted table entry") {
    // Finding I12. `ip_cmn_rte_default_route_add` (ip/ip_cmn_rte_table.ex.c:1216) writes
    // `IpC_Rte_Table_Any_Update` and nothing else -- no `Entry_Add`, no `Size` -- and the table's
    // `num_entries` moves in exactly two places in that file, the creation of a real entry (:987)
    // and its deletion (:3535). A /0 route reaches neither. Ours counted the candidate, which
    // offset `Route Table.Size (number of entries)` for the rest of the run.
    Fib fib = make_fib();
    std::map<FibStat, std::vector<double>> samples;
    fib.set_stat_sink([&samples](FibStat which, double value) { samples[which].push_back(value); });
    AddOptions opt;
    opt.indirect_next_hop = true;

    (void)fib.add(p("10.0.0.0/8"), hop("1.1.1.1", 1), RouteProto::Static, 1, 0, opt);
    REQUIRE(fib.size() == 1);
    REQUIRE(samples[FibStat::Size] == std::vector<double>{1});
    const std::size_t additions = samples[FibStat::RouteAdditions].size();
    const std::size_t updates = samples[FibStat::TotalUpdates].size();

    // A /0 route: the gateway of last resort moves, the entry count does not.
    (void)fib.add(p("0.0.0.0/0"), hop("192.168.0.1", 2), RouteProto::Static, 1, 0, opt);
    REQUIRE(fib.default_candidates().size() == 1);
    REQUIRE(fib.gateway_of_last_resort().has_value());
    CHECK(fib.size() == 1);
    CHECK(samples[FibStat::Size] == std::vector<double>{1});
    CHECK(samples[FibStat::RouteAdditions].size() == additions);
    // It is still an update of the table.
    CHECK(samples[FibStat::TotalUpdates].size() == updates + 1);

    // And withdrawing it writes no deletion and no size either.
    CHECK(fib.route_delete(p("0.0.0.0/0"), RouteProto::Static, 0));
    CHECK_FALSE(fib.gateway_of_last_resort().has_value());
    CHECK(fib.size() == 1);
    CHECK(samples[FibStat::Size] == std::vector<double>{1});
    CHECK(samples[FibStat::RouteDeletions].empty());
    CHECK(samples[FibStat::TotalUpdates].size() == updates + 2);

    // A real route added afterwards still reports the right size: the count never drifted.
    (void)fib.add(p("11.0.0.0/8"), hop("1.1.1.1", 1), RouteProto::Static, 1, 0, opt);
    CHECK(fib.size() == 2);
    CHECK(samples[FibStat::Size] == std::vector<double>{1, 2});
}

TEST_CASE("Total Number of Updates is written only where the reference writes it") {
    // Finding I13. In `Inet_Cmn_Rte_Table_Entry_Add_Options` the only `IpC_Rte_Table_Any_Update`
    // write is at ip/ip_cmn_rte_table.ex.c:1021, in the branch that creates an entry. The owning
    // protocol offering another next hop (case 2, :755-786) and a better protocol taking the prefix
    // over (case 3, :841-878 through `ip_cmn_rte_entry_replace`) both only set the last-update time.
    // A promotion writes nothing at all: the deletion statistics at :3557-3559 are in the branch
    // taken when the backup list is empty (:3503), and the promoted protocol's re-add lands on the
    // better-distance branch rather than the creation branch.
    Fib fib = make_fib();
    std::map<FibStat, std::vector<double>> samples;
    fib.set_stat_sink([&samples](FibStat which, double value) { samples[which].push_back(value); });
    AddOptions opt;
    opt.indirect_next_hop = true;

    REQUIRE(fib.add(p("10.0.0.0/8"), hop("1.1.1.1", 1), RouteProto::Ospf, 110, 0, opt).outcome ==
            AddOutcome::Created);
    // A route's creation does write one, with the addition and the size.
    CHECK(samples[FibStat::TotalUpdates].size() == 1);

    SECTION("the owning protocol offering a second next hop writes none") {
        REQUIRE(fib.add(p("10.0.0.0/8"), hop("2.2.2.2", 2), RouteProto::Ospf, 110, 0, opt).outcome ==
                AddOutcome::HopAdded);
        CHECK(fib.find(p("10.0.0.0/8"))->hops.size() == 2);
        CHECK(samples[FibStat::TotalUpdates].size() == 1);
    }

    SECTION("a better protocol taking the prefix over writes none") {
        REQUIRE(fib.add(p("10.0.0.0/8"), hop("3.3.3.3", 3), RouteProto::Eigrp, 90, 0, opt).outcome ==
                AddOutcome::Replaced);
        CHECK(fib.find(p("10.0.0.0/8"))->proto == RouteProto::Eigrp);
        CHECK(samples[FibStat::TotalUpdates].size() == 1);
    }

    SECTION("a backup promotion writes none, and no addition and no size either") {
        REQUIRE(fib.add(p("10.0.0.0/8"), hop("2.2.2.2", 2), RouteProto::Rip, 120, 0, opt).outcome ==
                AddOutcome::Backed);
        CHECK(samples[FibStat::TotalUpdates].size() == 1);
        fib.register_install_hook(RouteProto::Rip, 0, [&](Ipv4Prefix prefix) {
            AddOptions o;
            o.indirect_next_hop = true;
            return fib.add(prefix, hop("2.2.2.2", 2), RouteProto::Rip, 120, 0, o).outcome !=
                   AddOutcome::Rejected;
        });
        REQUIRE(fib.route_delete(p("10.0.0.0/8"), RouteProto::Ospf, 0));
        REQUIRE(fib.find(p("10.0.0.0/8")) != nullptr);
        CHECK(fib.find(p("10.0.0.0/8"))->proto == RouteProto::Rip);
        // The prefix never left the table, so nothing was added, nothing deleted, and the size
        // never moved off the one sample the creation wrote.
        CHECK(samples[FibStat::TotalUpdates].size() == 1);
        CHECK(samples[FibStat::RouteAdditions].size() == 1);
        CHECK(samples[FibStat::RouteDeletions].empty());
        CHECK(samples[FibStat::Size] == std::vector<double>{1});
        CHECK(fib.size() == 1);
    }
}

TEST_CASE("the backup list puts an equal distance first and ignores a second offer") {
    // Finding I3. `ip_cmn_rte_enter_backup` (ip/ip_cmn_rte_table.ex.c:5672-5754) walks the list
    // once: it returns false at the first entry from the same protocol (:5734-5738), so a second
    // offer changes nothing, and it counts into the insert position only the entries whose distance
    // is STRICTLY lower (:5742-5745), so an equal distance lands in front of the incumbent and
    // :5753 reports it as the new best backup.
    AddOptions opt;
    opt.indirect_next_hop = true;

    SECTION("an equal distance goes in front of the incumbent") {
        Fib fib = make_fib();
        REQUIRE(fib.add(p("10.0.0.0/8"), hop("1.1.1.1", 1), RouteProto::Static, 1, 0, opt).outcome ==
                AddOutcome::Created);
        REQUIRE(fib.add(p("10.0.0.0/8"), hop("2.2.2.2", 2), RouteProto::Ospf, 110, 0, opt).outcome ==
                AddOutcome::Backed);
        REQUIRE(fib.add(p("10.0.0.0/8"), hop("3.3.3.3", 3), RouteProto::Rip, 110, 0, opt).outcome ==
                AddOutcome::Backed);
        const RouteEntry* e = fib.find(p("10.0.0.0/8"));
        REQUIRE(e != nullptr);
        REQUIRE(e->backups.size() == 2);
        CHECK(e->backups[0].proto == RouteProto::Rip);
        CHECK(e->backups[1].proto == RouteProto::Ospf);

        // And so the withdrawal hands the prefix to RIP, not to OSPF.
        std::vector<RouteProto> promoted;
        for (RouteProto which : {RouteProto::Ospf, RouteProto::Rip}) {
            fib.register_install_hook(which, 0, [&fib, &promoted, which](Ipv4Prefix prefix) {
                promoted.push_back(which);
                AddOptions o;
                o.indirect_next_hop = true;
                return fib.add(prefix, hop("9.9.9.9", 9), which, 110, 0, o).outcome != AddOutcome::Rejected;
            });
        }
        REQUIRE(fib.route_delete(p("10.0.0.0/8"), RouteProto::Static, 0));
        CHECK(promoted == std::vector<RouteProto>{RouteProto::Rip});
        CHECK(fib.find(p("10.0.0.0/8"))->proto == RouteProto::Rip);
    }

    SECTION("a second offer from a protocol that already has a slot changes nothing") {
        Fib fib = make_fib();
        REQUIRE(fib.add(p("10.0.0.0/8"), hop("1.1.1.1", 1), RouteProto::Static, 1, 0, opt).outcome ==
                AddOutcome::Created);
        REQUIRE(fib.add(p("10.0.0.0/8"), hop("2.2.2.2", 2), RouteProto::Ospf, 110, 0, opt).outcome ==
                AddOutcome::Backed);
        // OSPF comes back with a much better distance. The list keeps the 110 it stored.
        REQUIRE(fib.add(p("10.0.0.0/8"), hop("2.2.2.2", 2), RouteProto::Ospf, 50, 0, opt).outcome ==
                AddOutcome::Backed);
        const RouteEntry* e = fib.find(p("10.0.0.0/8"));
        REQUIRE(e != nullptr);
        REQUIRE(e->backups.size() == 1);
        CHECK(e->backups[0].admin_distance == 110);

        // Which decides where the next protocol lands: RIP at 100 beats the stored 110.
        REQUIRE(fib.add(p("10.0.0.0/8"), hop("3.3.3.3", 3), RouteProto::Rip, 100, 0, opt).outcome ==
                AddOutcome::Backed);
        e = fib.find(p("10.0.0.0/8"));
        REQUIRE(e->backups.size() == 2);
        CHECK(e->backups[0].proto == RouteProto::Rip);
        CHECK(e->backups[1].proto == RouteProto::Ospf);
    }

    SECTION("a strictly better distance still goes in front") {
        Fib fib = make_fib();
        REQUIRE(fib.add(p("10.0.0.0/8"), hop("1.1.1.1", 1), RouteProto::Static, 1, 0, opt).outcome ==
                AddOutcome::Created);
        (void)fib.add(p("10.0.0.0/8"), hop("2.2.2.2", 2), RouteProto::Rip, 120, 0, opt);
        (void)fib.add(p("10.0.0.0/8"), hop("3.3.3.3", 3), RouteProto::Ospf, 110, 0, opt);
        const RouteEntry* e = fib.find(p("10.0.0.0/8"));
        REQUIRE(e->backups.size() == 2);
        CHECK(e->backups[0].proto == RouteProto::Ospf);
        CHECK(e->backups[1].proto == RouteProto::Rip);
    }
}

TEST_CASE("a directly-connected or custom protocol gets no backup slot") {
    // Finding I17. `ip_cmn_rte_enter_backup` refuses before it allocates anything
    // (ip/ip_cmn_rte_table.ex.c:5689-5697): a protocol whose type is at or above
    // `IPC_INITIAL_CUSTOM_RTE_PROTOCOL_ID` (100, include/ip_cmn_rte_table.h:154) or is
    // `IpC_Dyn_Rte_Directly_Connected` (0, :58) is turned away. `IpC_Dyn_Rte_Local` is 18 (:76) --
    // the same number our own enum gives it -- and satisfies neither half, so it is not refused.
    AddOptions opt;
    opt.indirect_next_hop = true;
    Fib fib = make_fib();
    REQUIRE(fib.add(p("10.0.0.0/8"), hop("1.1.1.1", 1), RouteProto::Static, 1, 0, opt).outcome ==
            AddOutcome::Created);

    SECTION("directly connected") {
        CHECK(fib.add(p("10.0.0.0/8"), hop("2.2.2.2", 2), RouteProto::DirectlyConnected, 200, 0, opt).outcome ==
              AddOutcome::Backed);
        CHECK(fib.find(p("10.0.0.0/8"))->backups.empty());
    }
    SECTION("a custom routing protocol") {
        CHECK(fib.add(p("10.0.0.0/8"), hop("2.2.2.2", 2), RouteProto::Custom, 200, 0, opt).outcome ==
              AddOutcome::Backed);
        CHECK(fib.find(p("10.0.0.0/8"))->backups.empty());
    }
    SECTION("a standard dynamic protocol still gets one") {
        CHECK(fib.add(p("10.0.0.0/8"), hop("2.2.2.2", 2), RouteProto::Rip, 200, 0, opt).outcome ==
              AddOutcome::Backed);
        REQUIRE(fib.find(p("10.0.0.0/8"))->backups.size() == 1);
        CHECK(fib.find(p("10.0.0.0/8"))->backups[0].proto == RouteProto::Rip);
    }
    SECTION("and so does a Local route, which the reference does not refuse") {
        CHECK(fib.add(p("10.0.0.0/8"), hop("2.2.2.2", 2), RouteProto::Local, 200, 0, opt).outcome ==
              AddOutcome::Backed);
        REQUIRE(fib.find(p("10.0.0.0/8"))->backups.size() == 1);
        CHECK(fib.find(p("10.0.0.0/8"))->backups[0].proto == RouteProto::Local);
    }
}

TEST_CASE("the first Time Between Updates sample is written, not suppressed") {
    // Finding I17. `ip_cmn_rte_table_last_update_time_set` (ip/ip_cmn_rte_table.ex.c:3996-3998)
    // writes `current_time - last_update_time` with no first-time guard, and the table is created
    // with `last_update_time = op_sim_time ()` (:410), so the first sample is the interval from
    // the table's creation. Ours skipped it.
    Fib fib = make_fib();
    std::map<FibStat, std::vector<double>> samples;
    fib.set_stat_sink([&samples](FibStat which, double value) { samples[which].push_back(value); });
    SimTime clock{};
    fib.set_clock([&clock] { return clock; });
    AddOptions opt;
    opt.indirect_next_hop = true;

    clock = SimTime::from_seconds(2.5);
    (void)fib.add(p("10.0.0.0/8"), hop("1.1.1.1", 1), RouteProto::Static, 1, 0, opt);
    REQUIRE(samples[FibStat::TimeBetweenUpdates].size() == 1);
    CHECK(samples[FibStat::TimeBetweenUpdates][0] == Catch::Approx(2.5));

    clock = SimTime::from_seconds(4.0);
    (void)fib.add(p("11.0.0.0/8"), hop("1.1.1.1", 1), RouteProto::Static, 1, 0, opt);
    REQUIRE(samples[FibStat::TimeBetweenUpdates].size() == 2);
    CHECK(samples[FibStat::TimeBetweenUpdates][1] == Catch::Approx(1.5));
}

TEST_CASE("a route whose next hop is not on a local network is inserted and resolved per packet") {
    // Finding I2. `ip_cmn_rte_table_port_info_verify` (`ip_cmn_rte_table.ex.c:469-575`) writes a
    // log entry and, when the next hop turns out to be directly connected after all, corrects the
    // port info. It returns void, it has no refusal path, and its one caller (`:658-664`) ignores
    // it and inserts the route; the per-packet recursive lookup
    // (`inet_cmn_rte_table_recursive_lookup_cache`, `:4521-4560`) resolves the next hop. Only
    // static routes are held back, in their own unresolved list (`:2346-2406`).
    Fib fib;
    fib.set_usage_threshold(-1);
    fib.set_load_type(0);
    // One local network: 192.168.0.0/24 on interface 1. Nothing else is directly connected.
    fib.set_port_resolver([](Ipv4Address address) {
        if (Ipv4Prefix::parse("192.168.0.0/24")->contains(address)) return PortInfo{1, 0};
        return PortInfo{};
    });
    // The IGP route that covers the BGP next hop, itself reached over the local network.
    REQUIRE(fib.add(p("203.0.113.0/24"), hop("192.168.0.2", kIfaceInvalid), RouteProto::Ospf, 110).outcome ==
            AddOutcome::Created);
    // The ordinary eBGP case: a next hop inside that prefix, not on any local network, offered
    // without the `indirect_next_hop` option -- which is what a routing protocol does.
    const AddResult r = fib.add(p("10.0.0.0/8"), hop("203.0.113.5", kIfaceInvalid), RouteProto::Bgp, 20);
    CHECK(r.outcome == AddOutcome::Created);
    CHECK(r.changed_forwarding);
    REQUIRE(fib.find(p("10.0.0.0/8")) != nullptr);
    // It keeps the port info it came with: undefined, to be resolved per packet.
    CHECK_FALSE(fib.find(p("10.0.0.0/8"))->hops.front().port.defined());

    const LookupResult lr = fib.lookup(a("10.1.2.3"), first_hop());
    REQUIRE(lr.found);
    CHECK(lr.steps == 2);
    CHECK(lr.port.iface == 1);
    CHECK(lr.next_hop == a("192.168.0.2"));
    CHECK(lr.matched == p("10.0.0.0/8"));
    CHECK(lr.proto == RouteProto::Bgp);
    CHECK(fib.size() == 2);
}

TEST_CASE("a static route resolved through another route follows it instead of freezing its hop") {
    // Finding I15. `ip_cmn_rte_static_route_add` (`ip_cmn_rte_table.ex.c:2346-2406`) uses the
    // lookup only to decide resolved-or-not; on success it hands
    // `Inet_Cmn_Rte_Table_Entry_Add` the port_info the configuration came with and flags the
    // resolving route with `ip_cmn_rte_table_entry_static_flag_set`. The resolving route's own
    // next hop is never copied in, so the recursive lookup re-resolves the static route's hop
    // per packet.
    Fib fib;
    fib.set_usage_threshold(-1);
    fib.set_load_type(0);
    fib.set_port_resolver([](Ipv4Address address) {
        if (Ipv4Prefix::parse("192.168.0.0/24")->contains(address)) return PortInfo{1, 0};
        if (Ipv4Prefix::parse("192.168.9.0/24")->contains(address)) return PortInfo{2, 0};
        return PortInfo{};
    });
    // The static route parks: its next hop is on no local network and no route covers it yet.
    CHECK(fib.add(p("10.0.0.0/8"), hop("172.16.5.5", kIfaceInvalid), RouteProto::Static, 1).outcome ==
          AddOutcome::Rejected);
    CHECK(fib.unresolved_count() == 1);
    // The IGP route that releases it, out of interface 1.
    REQUIRE(fib.add(p("172.16.0.0/16"), hop("192.168.0.1", kIfaceInvalid), RouteProto::Ospf, 110).outcome ==
            AddOutcome::Created);
    REQUIRE(fib.find(p("10.0.0.0/8")) != nullptr);
    CHECK(fib.find(p("172.16.0.0/16"))->resolves_static);
    // It carries the next hop it was configured with and no port info of its own.
    CHECK(fib.find(p("10.0.0.0/8"))->hops.front().addr == a("172.16.5.5"));
    CHECK_FALSE(fib.find(p("10.0.0.0/8"))->hops.front().port.defined());

    SECTION("a more specific route to the next hop moves the static route with it") {
        REQUIRE(fib.add(p("172.16.5.0/24"), hop("192.168.9.1", kIfaceInvalid), RouteProto::Ospf, 110)
                    .outcome == AddOutcome::Created);
        const LookupResult lr = fib.lookup(a("10.1.2.3"), first_hop());
        REQUIRE(lr.found);
        CHECK(lr.steps == 2);
        CHECK(lr.port.iface == 2);
        CHECK(lr.next_hop == a("192.168.9.1"));
        CHECK(lr.matched == p("10.0.0.0/8"));
    }

    SECTION("without a more specific route it resolves through the one that released it") {
        const LookupResult lr = fib.lookup(a("10.1.2.3"), first_hop());
        REQUIRE(lr.found);
        CHECK(lr.steps == 2);
        CHECK(lr.port.iface == 1);
        CHECK(lr.next_hop == a("192.168.0.1"));
    }
}

TEST_CASE("I22: a static route offered after its resolving route is added at once") {
    // Finding I22. `ip_cmn_rte_static_route_add` (`ip_cmn_rte_table.ex.c:2308-2420`) looks the
    // next hop up BEFORE it files the route: `:2367-2369` is the
    // `inet_cmn_rte_table_lookup || ip_cmn_rte_table_entry_is_default` test whose false arm adds
    // the route straight away (`:2396`) and flags the resolving route (`:2399`). Ours parked every
    // static route whose next hop was not directly connected and left it parked until an unrelated
    // insert happened to trigger a re-check, which is the OPPOSITE order of arrival from the test
    // above: there the resolving route came second, here it comes FIRST.
    Fib fib;
    fib.set_usage_threshold(-1);
    fib.set_port_resolver([](Ipv4Address address) {
        if (Ipv4Prefix::parse("192.168.0.0/24")->contains(address)) return PortInfo{1, 0};
        return PortInfo{};
    });
    AddOptions opt;
    // The route that resolves the next hop is already in the table.
    (void)fib.add(p("172.16.0.0/16"), hop("192.168.0.1", 1), RouteProto::Ospf, 110, 0, opt);
    REQUIRE(fib.find(p("172.16.0.0/16")) != nullptr);
    CHECK_FALSE(fib.find(p("172.16.0.0/16"))->resolves_static);

    // Now the static route. It must go in immediately, not onto the unresolved list.
    const AddResult r = fib.add(p("10.0.0.0/8"), hop("172.16.5.5", kIfaceInvalid), RouteProto::Static, 1, 0, opt);
    CHECK(r.outcome == AddOutcome::Created);
    CHECK(fib.unresolved_count() == 0);
    REQUIRE(fib.find(p("10.0.0.0/8")) != nullptr);
    CHECK(fib.find(p("10.0.0.0/8"))->proto == RouteProto::Static);
    // And the resolving route is flagged, exactly as it is on the deferred path.
    CHECK(fib.find(p("172.16.0.0/16"))->resolves_static);
    // Forwarding works through the recursive lookup without any further insert.
    const LookupResult look = fib.lookup(a("10.1.2.3"), first_hop());
    CHECK(look.found);

    // A default route still does not resolve one: 13.4's "a default route cannot be used to
    // resolve the next hop" holds on the add-time path too.
    Fib f2;
    f2.set_usage_threshold(-1);
    f2.set_port_resolver([](Ipv4Address address) {
        if (Ipv4Prefix::parse("192.168.0.0/24")->contains(address)) return PortInfo{1, 0};
        return PortInfo{};
    });
    (void)f2.add(Ipv4Prefix::default_route(), hop("192.168.0.1", kIfaceInvalid), RouteProto::Static, 1, 0, opt);
    CHECK(f2.add(p("10.0.0.0/8"), hop("172.16.5.5", kIfaceInvalid), RouteProto::Static, 1, 0, opt).outcome ==
          AddOutcome::Rejected);
    CHECK(f2.unresolved_count() == 1);
}
