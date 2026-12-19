// Redistribution into RIP: sim/docs/spec-rip.md section 12 and acceptance tests 52 to 55 and 66.
#include <catch2/catch_test_macros.hpp>

#include <algorithm>

#include "ripnet.hpp"

using namespace netlab;
using namespace netlab::rip;
using namespace netlab::rip::testing;

namespace {

// A RIP configuration that redistributes static routes with a default metric.
RipConfig redistributing(int default_metric, int row_metric = kDefaultMetricNotConfigured,
                         bool enabled = true) {
    RipConfig c = rip_cfg(2);
    c.processes.front().redistribution.default_metric = default_metric;
    RedistRowConfig r;
    r.protocol = "Static";
    r.enabled = enabled;
    r.metric = row_metric;
    c.processes.front().redistribution.rows.push_back(r);
    return c;
}

// R1 with a host, a scripted neighbour and a route injector.
struct RedistFixture {
    Topology t;
    std::shared_ptr<PeerHooks> peer = std::make_shared<PeerHooks>();
    std::shared_ptr<InjectorHooks> inj = std::make_shared<InjectorHooks>();

    explicit RedistFixture(const RipConfig& cfg, bool efficiency = false) {
        if (!efficiency) disable_sim_efficiency(t.net());
        peer->iface = 0;
        peer->src = "10.0.2.2";
        t.add("R1", rip_router({"10.0.1.1/24", "10.0.2.1/24"}), cfg);
        t.add_host("H1", plain_host({"10.0.1.2/24"}));
    }
    void finish() {
        (void)t.add_injector("R1", inj);
        t.add_peer("P", rip_router({"10.0.2.2/24"}), peer);
        t.connect("R1", 0, "H1", 0, SimTime{});
        t.connect("R1", 1, "P", 0, SimTime{});
    }
    void inject(double at, std::string_view prefix, std::string_view hop, bool withdraw = false,
                double ip_metric = 1) {
        Injection i;
        i.at = at;
        i.prefix = std::string(prefix);
        i.next_hop = std::string(hop);
        i.withdraw = withdraw;
        i.metric = ip_metric;
        inj->injections.push_back(i);
    }
    // Every metric the prefix was advertised with after `from`, in send order.
    std::vector<int> advertised(std::string_view net, double from) {
        std::vector<int> out;
        for (const SentRecord& rec : t.state("R1")->sent) {
            if (rec.time < sec(from)) continue;
            for (const RteUpdate& u : rec.updates) {
                if (u.dest_net_addr == a4(net)) out.push_back(u.metric);
            }
        }
        return out;
    }
    void announce(double at, std::string_view net, std::string_view mask, int metric) {
        PeerSend p;
        p.at = at;
        p.dest = "10.0.2.255";
        RteUpdate u;
        u.dest_net_addr = a4(net);
        u.dest_net_smask = a4(mask);
        u.metric = metric;
        p.updates = {u};
        peer->sends.push_back(p);
    }
};

}  // namespace

TEST_CASE("acceptance 52: a redistributed static route is advertised and never poisoned") {
    RedistFixture f{redistributing(5)};
    f.inject(40.0, "192.168.7.0/24", "10.0.2.2");
    f.finish();
    REQUIRE(f.t.run(sec(39.9), false).has_value());
    const std::uint64_t trig_before = f.t.state("R1")->triggered_updates_scheduled;
    REQUIRE(f.t.run(sec(41), false).has_value());
    const RteEntry* e = f.t.route("R1", "192.168.7.0/24");
    REQUIRE(e != nullptr);
    CHECK(e->metric == 5);
    CHECK(e->next_addr == ipc_addr_invalid());
    CHECK(e->intf_rcvd == -1);
    CHECK_FALSE(e->timer.valid());  // a redistributed route is never aged
    // The tag argument `ExtRoute` passes is ignored, exactly as spec 8.6 says: the tag is
    // derived from the update version, and this router runs Version 1, so it is 0.
    CHECK(e->route_tag == RIPC_INVAL_TAG);
    CHECK(rte_entry_is_redistributed(*e));
    CHECK(f.t.state("R1")->triggered_updates_scheduled == trig_before + 1);
    // RIP does not install it in the FIB: IP already owns it under the originating protocol.
    const ip::RouteEntry* r = f.t.ip_data("R1")->fib.find(*netaddr::Ipv4Prefix::parse("192.168.7.0/24"));
    REQUIRE(r != nullptr);
    CHECK(r->proto == ip::RouteProto::Static);
    CHECK(r->backups.empty());

    // It is advertised with metric 5 on every Active interface, and split horizon never touches
    // it, because no interface index can equal -1.
    REQUIRE(f.t.run(sec(100)).has_value());
    const RipState* s = f.t.state("R1");
    std::size_t seen = 0;
    for (const SentRecord& rec : s->sent) {
        if (rec.time < sec(41)) continue;
        for (const RteUpdate& u : rec.updates) {
            if (u.dest_net_addr != a4("192.168.7.0")) continue;
            ++seen;
            CHECK(u.metric == 5);
        }
    }
    CHECK(seen >= 2);  // at least once on each of the two Active interfaces
}

// The FIB entry for a prefix, or nullptr. A redistributed prefix must never have a RIP-owned
// one: IP owns it under the originating protocol (spec 8.5).
const ip::RouteEntry* fib_entry(Topology& t, std::string_view name, std::string_view prefix) {
    const ip::ModuleData* md = t.ip_data(std::string(name));
    if (md == nullptr) return nullptr;
    const auto p = netaddr::Ipv4Prefix::parse(prefix);
    return p ? md->fib.find(*p) : nullptr;
}

TEST_CASE("acceptance 53: withdrawing the redistribution poisons and then flushes the entry") {
    SECTION("our fixed behaviour: the flush timer runs and the entry disappears") {
        RedistFixture f{redistributing(5)};
        f.inject(40.0, "192.168.7.0/24", "10.0.2.2");
        f.inject(60.0, "192.168.7.0/24", "10.0.2.2", true);
        f.finish();
        REQUIRE(f.t.run(sec(50), false).has_value());
        // Before the withdrawal the prefix is the static route's, at its own distance.
        {
            const ip::RouteEntry* r = fib_entry(f.t, "R1", "192.168.7.0/24");
            REQUIRE(r != nullptr);
            CHECK(r->proto == ip::RouteProto::Static);
        }
        const std::uint64_t conv_before = f.t.state("R1")->convergence_events;
        REQUIRE(f.t.run(sec(61), false).has_value());
        // note 18.14.4: the withdrawal is one convergence-activity event, not two.
        CHECK(f.t.state("R1")->convergence_events == conv_before + 1);
        // note 18.14.2: poisoning a redistributed entry creates no RIP-owned FIB entry - least of
        // all one pointing at the invalid-address sentinel. The static owner withdrew the
        // prefix, so IP has no entry for it at all.
        CHECK(fib_entry(f.t, "R1", "192.168.7.0/24") == nullptr);
        const RteEntry* e = f.t.route("R1", "192.168.7.0/24");
        REQUIRE(e != nullptr);
        CHECK(e->metric == RIPC_METRIC_INFINITY);
        CHECK(e->garbage_collection_started);
        CHECK(e->route_change_flag);
        CHECK(e->timer.valid());
        CHECK(process::kp::op_ev_time(e->timer) == sec(120.0));  // now + 60
        REQUIRE(f.t.run(sec(121), false).has_value());
        CHECK(f.t.route("R1", "192.168.7.0/24") == nullptr);
        // and the flush adds no FIB entry either (note 18.14.2)
        CHECK(fib_entry(f.t, "R1", "192.168.7.0/24") == nullptr);
        REQUIRE(f.t.run(sec(125)).has_value());
    }
    SECTION("with the fidelity switch the poisoned entry persists for the whole run") {
        RipConfig c = redistributing(5);
        c.deviations.opnet_rip_redist_withdraw = true;
        RedistFixture f{c};
        f.inject(40.0, "192.168.7.0/24", "10.0.2.2");
        f.inject(60.0, "192.168.7.0/24", "10.0.2.2", true);
        f.finish();
        REQUIRE(f.t.run(sec(55), false).has_value());
        const std::uint64_t conv_before = f.t.state("R1")->convergence_events;
        REQUIRE(f.t.run(sec(65), false).has_value());
        // The fidelity branch owns its own single convergence event (note 18.14.4).
        CHECK(f.t.state("R1")->convergence_events == conv_before + 1);
        // and it too leaves IP's table alone (note 18.14.2)
        CHECK(fib_entry(f.t, "R1", "192.168.7.0/24") == nullptr);
        REQUIRE(f.t.run(sec(300)).has_value());
        const RteEntry* e = f.t.route("R1", "192.168.7.0/24");
        REQUIRE(e != nullptr);
        CHECK(e->metric == RIPC_METRIC_INFINITY);
        CHECK(e->garbage_collection_started);
        CHECK_FALSE(e->timer.valid());  // no flush timer was ever scheduled
        // ... and it is advertised with metric 16 in every later update.
        const RipState* s = f.t.state("R1");
        bool advertised = false;
        for (const SentRecord& rec : s->sent) {
            if (rec.time < sec(200)) continue;
            for (const RteUpdate& u : rec.updates) {
                if (u.dest_net_addr == a4("192.168.7.0")) {
                    advertised = true;
                    CHECK(u.metric == 16);
                }
            }
        }
        CHECK(advertised);
    }
}

TEST_CASE("acceptance 54: a redistribution displaces a route learned from a neighbour") {
    RedistFixture f{redistributing(5)};
    f.announce(20.0, "192.168.7.0", "255.255.255.0", 1);  // learned with metric 2
    f.inject(40.0, "192.168.7.0/24", "10.0.2.2");
    f.finish();
    REQUIRE(f.t.run(sec(39.9), false).has_value());
    const RteEntry* learned = f.t.route("R1", "192.168.7.0/24");
    REQUIRE(learned != nullptr);
    CHECK(learned->metric == 2);
    CHECK(learned->timer.valid());
    REQUIRE(f.t.run(sec(41), false).has_value());
    const RteEntry* e = f.t.route("R1", "192.168.7.0/24");
    REQUIRE(e != nullptr);
    CHECK(e->next_addr == ipc_addr_invalid());
    CHECK(e->metric == 5);
    CHECK_FALSE(e->timer.valid());  // the route-invalid timer of the old entry was cancelled
    REQUIRE(f.t.run(sec(45)).has_value());
}

TEST_CASE("acceptance 55: the reverse direction is not symmetric") {
    SECTION("the neighbour's advertisement is discarded while IP's distance is better") {
        RedistFixture f{redistributing(5)};
        // The static route is installed with IP's default distance for Static (1), which is
        // better than RIP's 120, so case B of the response loop refuses the advertisement.
        f.inject(20.0, "192.168.7.0/24", "10.0.2.2");
        f.announce(40.0, "192.168.7.0", "255.255.255.0", 1);
        f.finish();
        REQUIRE(f.t.run(sec(39.9), false).has_value());
        const std::uint64_t trig_before = f.t.state("R1")->triggered_updates_scheduled;
        REQUIRE(f.t.run(sec(41), false).has_value());
        const RteEntry* e = f.t.route("R1", "192.168.7.0/24");
        REQUIRE(e != nullptr);
        CHECK(e->next_addr == ipc_addr_invalid());  // still the redistributed route
        CHECK(e->metric == 5);
        CHECK(f.t.state("R1")->triggered_updates_scheduled == trig_before);
        REQUIRE(f.t.run(sec(45)).has_value());
    }
    SECTION("a stored metric below the raw advertised one keeps the redistributed route") {
        RedistFixture f{redistributing(2)};
        f.inject(20.0, "192.168.7.0/24", "10.0.2.2");
        f.announce(40.0, "192.168.7.0", "255.255.255.0", 3);  // raw 3 is above the stored 2
        f.finish();
        REQUIRE(f.t.run(sec(45)).has_value());
        const RteEntry* e = f.t.route("R1", "192.168.7.0/24");
        REQUIRE(e != nullptr);
        CHECK(e->next_addr == ipc_addr_invalid());
        CHECK(e->metric == 2);
    }
}

TEST_CASE("spec 12.1: a disabled or unconfigured row redistributes nothing") {
    SECTION("the row is disabled") {
        RedistFixture f{redistributing(5, kDefaultMetricNotConfigured, false)};
        f.inject(40.0, "192.168.7.0/24", "10.0.2.2");
        f.finish();
        REQUIRE(f.t.run(sec(60)).has_value());
        CHECK(f.t.route("R1", "192.168.7.0/24") == nullptr);
    }
    SECTION("neither the row nor the default metric is configured") {
        RedistFixture f{redistributing(kDefaultMetricNotConfigured)};
        f.inject(40.0, "192.168.7.0/24", "10.0.2.2");
        f.finish();
        REQUIRE(f.t.run(sec(60)).has_value());
        // The vendor default-metric matrix is empty in our port, so the row is skipped.
        CHECK(f.t.route("R1", "192.168.7.0/24") == nullptr);
    }
    SECTION("the row's own Metric wins over the default metric") {
        RedistFixture f{redistributing(5, 3)};
        f.inject(40.0, "192.168.7.0/24", "10.0.2.2");
        f.finish();
        REQUIRE(f.t.run(sec(60)).has_value());
        const RteEntry* e = f.t.route("R1", "192.168.7.0/24");
        REQUIRE(e != nullptr);
        CHECK(e->metric == 3);
    }
}

TEST_CASE("acceptance 66: a redistribution after the stop time is reported and propagates nothing") {
    RipConfig c = redistributing(5);
    RedistFixture f{c, /*efficiency=*/true};  // the shipped default: enabled, stop time 65
    f.inject(80.0, "192.168.7.0/24", "10.0.2.2");
    f.finish();
    REQUIRE(f.t.run(sec(79.9), false).has_value());
    const RipState* s = f.t.state("R1");
    const std::size_t logs_before = s->count_logs(LogSite::Performance);
    const std::uint64_t trig_before = s->triggered_updates_scheduled;
    REQUIRE(f.t.run(sec(100)).has_value());
    CHECK(s->count_logs(LogSite::Performance) == logs_before + 1);
    CHECK(s->triggered_updates_scheduled == trig_before);
}

// note 18.14.10 (findings R4 and R5): the metric a redistribution row carries is stored raw, and
// the negative values are the sentinels of spec 12.1/12.2, not "not configured".
TEST_CASE("note 18.14.10: a redistribution Metric above infinity is stored and advertised raw") {
    RedistFixture f{redistributing(5, 20)};  // Default Metric 5, the row's own Metric 20
    f.inject(40.0, "192.168.7.0/24", "10.0.2.2");
    f.finish();
    REQUIRE(f.t.run(sec(100), false).has_value());
    const RteEntry* e = f.t.route("R1", "192.168.7.0/24");
    REQUIRE(e != nullptr);
    // 20, not the RIPC_MAX_METRIC 16 a route-map `set metric` would have been clamped to.
    CHECK(e->metric == 20);
    CHECK(e->next_addr == ipc_addr_invalid());
    CHECK(e->intf_rcvd == -1);
    CHECK_FALSE(e->timer.valid());  // still never aged
    // Above infinity the entry is no longer a *redistributed* one (spec 8.5 tests `metric < 16`),
    // which is exactly what the reference's own classification does.
    CHECK_FALSE(rte_entry_is_redistributed(*e));
    // It goes on the wire raw: the only clamp in the reference belongs to a route map.
    const std::vector<int> metrics = f.advertised("192.168.7.0", 41.0);
    REQUIRE(metrics.size() >= 2);  // at least once on each of the two Active interfaces
    for (int m : metrics) CHECK(m == 20);
    // and RIP still owns no FIB entry for a prefix it redistributes (note 18.14.2).
    const ip::RouteEntry* r = fib_entry(f.t, "R1", "192.168.7.0/24");
    REQUIRE(r != nullptr);
    CHECK(r->proto == ip::RouteProto::Static);
    REQUIRE(f.t.run(sec(105)).has_value());
}

TEST_CASE("note 18.14.10: a metric at or above infinity is not poisoned when the row is withdrawn") {
    // The withdrawal arm needs the entry to classify as redistributed, and at 20 it does not, so
    // the prefix takes the "withdrawal of a route RIP owns internally" arm and nothing happens.
    // The clamped 16 behaved the same way, so this is not what separates the two behaviours;
    // only the stored and advertised number is.
    RedistFixture f{redistributing(5, 20)};
    f.inject(40.0, "192.168.7.0/24", "10.0.2.2");
    f.inject(60.0, "192.168.7.0/24", "10.0.2.2", true);
    f.finish();
    REQUIRE(f.t.run(sec(55), false).has_value());
    const std::uint64_t conv_before = f.t.state("R1")->convergence_events;
    REQUIRE(f.t.run(sec(70), false).has_value());
    const RteEntry* e = f.t.route("R1", "192.168.7.0/24");
    REQUIRE(e != nullptr);
    CHECK(e->metric == 20);  // not poisoned to 16
    CHECK_FALSE(e->garbage_collection_started);
    CHECK_FALSE(e->timer.valid());
    CHECK(f.t.state("R1")->convergence_events == conv_before);
    REQUIRE(f.t.run(sec(75)).has_value());
}

TEST_CASE("note 18.14.10: the redistribution-metric sentinels") {
    SECTION("-2 (use the IGP metric) takes the IP route's own metric") {
        RedistFixture f{redistributing(5, kRteMetricUseIgp)};
        f.inject(40.0, "192.168.7.0/24", "10.0.2.2", false, 7.0);
        f.finish();
        REQUIRE(f.t.run(sec(100), false).has_value());
        const RteEntry* e = f.t.route("R1", "192.168.7.0/24");
        REQUIRE(e != nullptr);
        CHECK(e->metric == 7);  // the IP route's metric, not the Default Metric 5
        CHECK(rte_entry_is_redistributed(*e));
        const std::vector<int> metrics = f.advertised("192.168.7.0", 41.0);
        REQUIRE(metrics.size() >= 2);
        for (int m : metrics) CHECK(m == 7);
        REQUIRE(f.t.run(sec(105)).has_value());
    }
    SECTION("-3 (use the redistributed protocol's metric) does the same") {
        RedistFixture f{redistributing(5, kRteMetricUseRedistProto)};
        f.inject(40.0, "192.168.7.0/24", "10.0.2.2", false, 9.0);
        f.finish();
        REQUIRE(f.t.run(sec(60)).has_value());
        const RteEntry* e = f.t.route("R1", "192.168.7.0/24");
        REQUIRE(e != nullptr);
        CHECK(e->metric == 9);
    }
    SECTION("the sentinel's result is itself unbounded") {
        // The two fixes meet here: -2 resolves to an IP metric above RIP's infinity, and the
        // clamp that used to follow would have turned it into 16.
        RedistFixture f{redistributing(5, kRteMetricUseIgp)};
        f.inject(40.0, "192.168.7.0/24", "10.0.2.2", false, 20.0);
        f.finish();
        REQUIRE(f.t.run(sec(60)).has_value());
        const RteEntry* e = f.t.route("R1", "192.168.7.0/24");
        REQUIRE(e != nullptr);
        CHECK(e->metric == 20);
        CHECK_FALSE(rte_entry_is_redistributed(*e));
    }
    SECTION("-7 (invalid metric) redistributes nothing, Default Metric or not") {
        RedistFixture f{redistributing(5, kRteMetricInvalid)};
        f.inject(40.0, "192.168.7.0/24", "10.0.2.2");
        f.finish();
        REQUIRE(f.t.run(sec(60)).has_value());
        CHECK(f.t.route("R1", "192.168.7.0/24") == nullptr);
        CHECK(f.advertised("192.168.7.0", 0.0).empty());
    }
    SECTION("-4, -5 and -6 reach RIP only with redistribution disabled, so they redistribute nothing") {
        for (int code : {-4, -5, -6}) {
            CAPTURE(code);
            RedistFixture f{redistributing(5, code)};
            f.inject(40.0, "192.168.7.0/24", "10.0.2.2");
            f.finish();
            REQUIRE(f.t.run(sec(60)).has_value());
            CHECK(f.t.route("R1", "192.168.7.0/24") == nullptr);
        }
    }
    SECTION("the row's own Metric of -1 still means 'use the Default Metric'") {
        RedistFixture f{redistributing(5, kDefaultMetricNotConfigured)};
        f.inject(40.0, "192.168.7.0/24", "10.0.2.2", false, 7.0);
        f.finish();
        REQUIRE(f.t.run(sec(60)).has_value());
        const RteEntry* e = f.t.route("R1", "192.168.7.0/24");
        REQUIRE(e != nullptr);
        CHECK(e->metric == 5);  // the Default Metric, not the IP route's 7
    }
}
