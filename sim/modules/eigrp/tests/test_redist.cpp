// Redistribution and the external route fields (sim/docs/spec-eigrp.md section 12; acceptance
// tests 21.27-21.29).
#include <catch2/catch_test_macros.hpp>

#include "eigrpfix.hpp"

using namespace netlab::eigrp;
using namespace netlab::eigrp::testing;

namespace {

AsConfig with_static_redistribution() {
    AsConfig cfg;
    cfg.auto_summary = false;
    cfg.redist.enabled = true;
    RedistSource s;
    s.protocol = "static";
    s.enabled = true;
    cfg.redist.sources.push_back(s);
    return cfg;
}

RedistRoute static_route(std::string_view p, std::int32_t out_iface = 0) {
    RedistRoute r;
    r.action = RedistAction::Add;
    r.prefix = prefix(p);
    r.source_protocol = "static";
    r.ext_prot_id = ExtProtocolId::StaticRoute;
    r.out_iface = out_iface;
    r.configured = MetricComponents{kStaticRedistMetric, kStaticRedistMetric, kStaticRedistMetric,
                                    kStaticRedistMetric, kStaticRedistMetric};
    r.have_configured = true;
    return r;
}

}  // namespace

TEST_CASE("a redistributed route is created with the configured metric", "[eigrp][redist]") {
    Fixture f{{iface(0, "10.0.0.1", 24, 10'000'000.0)}, with_static_redistribution()};
    f.cfg.router_id = addr("1.1.1.1");
    f.start();
    f.eng->set_router_id(addr("1.1.1.1"));
    f.discover(0, "10.0.0.2");
    f.host.clear_sent();

    f.eng->redistribute(static_route("192.168.7.0/24"));
    const Destination* d = f.dest("192.168.7.0/24");
    REQUIRE(d != nullptr);
    REQUIRE(d->routes.size() == 1);
    // The static-route case: all five components are 256, which the formula is skipped for.
    CHECK(d->routes.front().cost == kStaticRedistMetric);
    CHECK(d->fd == kStaticRedistMetric);
    CHECK(d->best_cost == kStaticRedistMetric);
    REQUIRE(d->routes.front().ext.has_value());
    CHECK(d->routes.front().ext->ext_prot_id == ExtProtocolId::StaticRoute);
    CHECK(d->routes.front().ext->orig_router == addr("1.1.1.1"));
    // It is advertised to every neighbour, with no interface excluded.
    REQUIRE(f.host.count(Opcode::Update) == 1);
    const OutMessage& m = f.host.sent.front();
    REQUIRE(m.tlvs.size() == 1);
    CHECK(m.tlvs.front().destination == addr("192.168.7.0"));
    CHECK(m.tlvs.front().external());
    // 19.16: the external route travels as the internal TLV type with the internal length.
    CHECK(m.tlvs.front().type == kTypeIpInternalRoute);
    CHECK(tlv_bits(m.tlvs.front(), false) == 224);
}

TEST_CASE("21.29 a redistributed route is recognised by its next hop",
          "[eigrp][redist][acceptance]") {
    Fixture f{{iface(0, "10.0.0.1", 24, 10'000'000.0), iface(1, "10.0.1.1", 24, 10'000'000.0)},
              with_static_redistribution()};
    f.start();
    f.discover(0, "10.0.0.2");
    f.discover(1, "10.0.1.2");
    f.eng->redistribute(static_route("192.168.7.0/24"));
    const Destination* d = f.dest("192.168.7.0/24");
    REQUIRE(d != nullptr);
    CHECK(d->routes.front().successor_addr == Ipv4Address{});
    CHECK(d->routes.front().successor_addr.is_unspecified());
    CHECK(d->routes.front().redistributed());
    // EIGRP never installed it, because the other protocol owns the FIB entry.
    CHECK(f.host.table.find(prefix("192.168.7.0/24")) == f.host.table.end());

    // A later DUAL on that destination makes no FIB call at all.
    f.host.fib_calls.clear();
    // An update for it from a neighbour creates a second, EIGRP-learned route, which then dies.
    f.receive(Opcode::Update, 0, "10.0.0.2", {Fixture::tlv("192.168.7.0", 24, "10.0.0.2", 10.0, 0.0)});
    f.host.fib_calls.clear();
    f.expire_neighbour(0, "10.0.0.2");
    for (const FibCall& c : f.host.fib_calls) {
        if (c.prefix != prefix("192.168.7.0/24")) continue;
        // Only the EIGRP-learned next hop may be touched, never the redistributed one.
        CHECK_FALSE(c.next_hop.is_unspecified());
    }
}

TEST_CASE("21.28 the external fields survive one hop", "[eigrp][redist][acceptance]") {
    // R1 redistributes a static route and advertises it; R2 reads the TLV back.
    Fixture r1{{iface(0, "10.0.0.1", 24, 10'000'000.0)}, with_static_redistribution()};
    r1.start();
    r1.eng->set_router_id(addr("1.1.1.1"));
    r1.discover(0, "10.0.0.2");
    r1.host.clear_sent();
    r1.eng->redistribute(static_route("192.168.7.0/24"));
    REQUIRE(r1.host.count(Opcode::Update) == 1);
    const RouteTlv advertised = r1.host.sent.front().tlvs.front();
    REQUIRE(advertised.ext.has_value());

    AsConfig cfg;
    cfg.auto_summary = false;
    Fixture r2{{iface(0, "10.0.0.2", 24, 10'000'000.0)}, cfg};
    r2.start();
    r2.discover(0, "10.0.0.1");
    r2.receive(Opcode::Update, 0, "10.0.0.1", {advertised});
    const Destination* d = r2.dest("192.168.7.0/24");
    REQUIRE(d != nullptr);
    REQUIRE(d->routes.size() == 1);
    REQUIRE(d->routes.front().ext.has_value());
    CHECK(d->routes.front().ext->ext_prot_id == ExtProtocolId::StaticRoute);
    CHECK(d->routes.front().ext->orig_router == addr("1.1.1.1"));
    CHECK(d->routes.front().ext->ext_prot_metric == advertised.ext->ext_prot_metric);
    // R2 installed it as an external EIGRP route, at the external administrative distance.
    REQUIRE(r2.host.fib_count(prefix("192.168.7.0/24")) == 1);
    const FibCall& c = r2.host.table.at(prefix("192.168.7.0/24")).front();
    CHECK(c.external);
    CHECK(c.admin == kDefaultAdminExternal);
}

TEST_CASE("21.27 an internal route beats an external one unconditionally",
          "[eigrp][redist][acceptance]") {
    AsConfig cfg;
    cfg.auto_summary = false;
    Fixture f{{iface(0, "10.0.0.1", 24, 10'000'000.0), iface(1, "10.0.1.1", 24, 10'000'000.0)}, cfg};
    f.start();
    f.discover(0, "10.0.0.2");
    f.discover(1, "10.0.1.2");
    // Learned as external with a good cost.
    RouteTlv ext = Fixture::tlv("10.5.0.0", 16, "10.0.0.2", 1000.0, 0.0);
    ext.ext = ExternalData{addr("1.1.1.1"), 5.0, ExtProtocolId::StaticRoute, 0, 0, 0};
    f.receive(Opcode::Update, 0, "10.0.0.2", {ext});
    const Destination* before = f.dest("10.5.0.0/16");
    REQUIRE(before != nullptr);
    const double c_ext = before->routes.front().cost;
    REQUIRE(f.host.fib_count(prefix("10.5.0.0/16")) == 1);
    CHECK(f.host.table.at(prefix("10.5.0.0/16")).front().admin == kDefaultAdminExternal);

    // Then learned as internal with a WORSE cost: the whole destination is replaced.
    f.receive(Opcode::Update, 1, "10.0.1.2", {Fixture::tlv("10.5.0.0", 16, "10.0.1.2", 2000.0, 500.0)});
    const Destination* after = f.dest("10.5.0.0/16");
    REQUIRE(after != nullptr);
    REQUIRE(after->routes.size() == 1);
    CHECK_FALSE(after->routes.front().ext.has_value());
    CHECK(after->routes.front().cost > c_ext);
    CHECK(after->routes.front().successor_addr == addr("10.0.1.2"));
    // The FIB entry moved from the external distance to the internal one.
    REQUIRE(f.host.fib_count(prefix("10.5.0.0/16")) == 1);
    const FibCall& c = f.host.table.at(prefix("10.5.0.0/16")).front();
    CHECK_FALSE(c.external);
    CHECK(c.admin == kDefaultAdminInternal);
    // An internal TLV with an infinite cost is the one exception: it is discarded instead.
    RouteTlv ext2 = ext;
    f.receive(Opcode::Update, 0, "10.0.0.2", {ext2});  // external again, for a fresh state
    RouteTlv dead = Fixture::tlv("10.5.0.0", 16, "10.0.1.2", kInfiniteMetric, 0.0);
    dead.m.load = kLoadInfinite;
    const std::size_t count = f.eng->topology().num_destinations();
    f.receive(Opcode::Update, 1, "10.0.1.2", {dead});
    CHECK(f.eng->topology().num_destinations() == count);
}

TEST_CASE("a withdrawal removes the redistributed route", "[eigrp][redist]") {
    Fixture f{{iface(0, "10.0.0.1", 24, 10'000'000.0)}, with_static_redistribution()};
    f.start();
    f.discover(0, "10.0.0.2");
    f.eng->redistribute(static_route("192.168.7.0/24"));
    REQUIRE(f.dest("192.168.7.0/24") != nullptr);
    f.host.clear_sent();
    RedistRoute w = static_route("192.168.7.0/24");
    w.action = RedistAction::Withdraw;
    f.eng->redistribute(w);
    CHECK(f.dest("192.168.7.0/24") == nullptr);
    // The withdrawal is advertised as an unreachable TLV.
    bool announced = false;
    for (const OutMessage& m : f.host.sent) {
        for (const RouteTlv& t : m.tlvs) {
            if (t.destination == addr("192.168.7.0")) {
                announced = true;
                CHECK(t.cost == kInfiniteMetric);
            }
        }
    }
    CHECK(announced);
}

TEST_CASE("redistribution is skipped when it is not configured for that protocol",
          "[eigrp][redist]") {
    SECTION("the whole feature is off") {
        AsConfig cfg;
        cfg.auto_summary = false;
        Fixture f{{iface(0, "10.0.0.1", 24, 10'000'000.0)}, cfg};
        f.start();
        f.eng->redistribute(static_route("192.168.7.0/24"));
        CHECK(f.dest("192.168.7.0/24") == nullptr);
    }
    SECTION("the source protocol's own row is disabled") {
        AsConfig cfg = with_static_redistribution();
        cfg.redist.sources.front().enabled = false;
        Fixture f{{iface(0, "10.0.0.1", 24, 10'000'000.0)}, cfg};
        f.start();
        f.eng->redistribute(static_route("192.168.7.0/24"));
        CHECK(f.dest("192.168.7.0/24") == nullptr);
    }
    SECTION("the route filter rejects the prefix") {
        AsConfig cfg = with_static_redistribution();
        RouteFilter deny;
        deny.name = "deny";
        deny.rules.push_back(RouteFilterRule{prefix("192.168.7.0/24"), false, false});
        deny.implicit_permit = true;
        cfg.filters.push_back(deny);
        cfg.redist.sources.front().route_filter = "deny";
        Fixture f{{iface(0, "10.0.0.1", 24, 10'000'000.0)}, cfg};
        f.start();
        f.eng->redistribute(static_route("192.168.7.0/24"));
        CHECK(f.dest("192.168.7.0/24") == nullptr);
        f.eng->redistribute(static_route("192.168.8.0/24"));
        CHECK(f.dest("192.168.8.0/24") != nullptr);
    }
    SECTION("no metric is configured anywhere, so the protocol is not redistributed") {
        AsConfig cfg;
        cfg.auto_summary = false;
        cfg.redist.enabled = true;
        RedistSource s;
        s.protocol = "rip";
        s.enabled = true;
        cfg.redist.sources.push_back(s);
        Fixture f{{iface(0, "10.0.0.1", 24, 10'000'000.0)}, cfg};
        f.start();
        RedistRoute r;
        r.prefix = prefix("192.168.9.0/24");
        r.source_protocol = "rip";
        r.ext_prot_id = ExtProtocolId::Rip;
        r.out_iface = 0;
        f.eng->redistribute(r);
        CHECK(f.dest("192.168.9.0/24") == nullptr);
    }
}

TEST_CASE("an explicitly configured redistribution metric is used component by component",
          "[eigrp][redist]") {
    AsConfig cfg;
    cfg.auto_summary = false;
    cfg.redist.enabled = true;
    RedistSource s;
    s.protocol = "rip";
    s.enabled = true;
    s.bandwidth = 10'000.0;  // kbit/s -> an inverse bandwidth of 1000
    s.delay = 100.0;
    s.reliability = 200.0;
    s.load = 0.0;
    s.mtu = 1500.0;
    cfg.redist.sources.push_back(s);
    Fixture f{{iface(0, "10.0.0.1", 24, 10'000'000.0)}, cfg};
    f.start();
    RedistRoute r;
    r.prefix = prefix("192.168.9.0/24");
    r.source_protocol = "rip";
    r.ext_prot_id = ExtProtocolId::Rip;
    r.out_iface = 0;
    f.eng->redistribute(r);
    const Destination* d = f.dest("192.168.9.0/24");
    REQUIRE(d != nullptr);
    CHECK(d->routes.front().m.bandwidth == 1000.0);
    CHECK(d->routes.front().m.delay == 100.0);
    // 19.17: the configured reliability is honoured here, unlike in the reference.
    CHECK(d->routes.front().m.reliability == 200.0);
    CHECK(d->routes.front().cost == (1000.0 + 100.0) * 256.0);

    // With the reference's behaviour the reliability is forced to 255.
    Deviations dev;
    dev.opnet_redist_reliability_255 = true;
    Fixture g{{iface(0, "10.0.0.1", 24, 10'000'000.0)}, cfg, dev};
    g.start();
    g.eng->redistribute(r);
    REQUIRE(g.dest("192.168.9.0/24") != nullptr);
    CHECK(g.dest("192.168.9.0/24")->routes.front().m.reliability == kMaxReliability);
}

TEST_CASE("the interface branch of the metric resolution takes every component from the link",
          "[eigrp][redist]") {
    AsConfig cfg;
    cfg.auto_summary = false;
    cfg.redist.enabled = true;
    RedistSource s;
    s.protocol = "ospf";
    s.enabled = true;
    s.delay = kUseInterfaceInfoMetric;  // one sentinel sends every component to the interface
    cfg.redist.sources.push_back(s);
    Fixture f{{iface(0, "10.0.0.1", 24, 10'000'000.0)}, cfg};
    f.start();
    RedistRoute r;
    r.prefix = prefix("192.168.9.0/24");
    r.source_protocol = "ospf";
    r.ext_prot_id = ExtProtocolId::Ospf;
    r.out_iface = 0;
    f.eng->redistribute(r);
    const Destination* d = f.dest("192.168.9.0/24");
    REQUIRE(d != nullptr);
    CHECK(d->routes.front().m.bandwidth == 1000.0);  // 1e7 / (10 Mbit/s in kbit/s)
    CHECK(d->routes.front().m.delay == 100.0);       // the delay table's 10 Mbit/s row
    CHECK(d->routes.front().m.reliability == kMaxReliability);
    CHECK(d->routes.front().m.load == kMaxLoad);
    CHECK(d->routes.front().m.mtu == 1500.0);
}

TEST_CASE("19.13 the reference inserts a redistributed destination at the head",
          "[eigrp][redist]") {
    Deviations dev;
    dev.opnet_head_insert_redistributed = true;
    Fixture f{{iface(0, "10.9.9.1", 24, 10'000'000.0)}, with_static_redistribution(), dev};
    f.start();
    f.eng->redistribute(static_route("192.168.7.0/24"));
    // 192.168.7.0/24 sorts after 10.9.9.0/24, but it landed at the head, which breaks the
    // sorted invariant until the next full sort.
    REQUIRE(f.eng->topology().num_destinations() == 2);
    CHECK(f.eng->topology().at(0).prefix == prefix("192.168.7.0/24"));

    // The default inserts it in sorted position.
    Fixture g{{iface(0, "10.9.9.1", 24, 10'000'000.0)}, with_static_redistribution()};
    g.start();
    g.eng->redistribute(static_route("192.168.7.0/24"));
    REQUIRE(g.eng->topology().num_destinations() == 2);
    CHECK(g.eng->topology().at(0).prefix == prefix("10.9.9.0/24"));
    CHECK(g.eng->topology().at(1).prefix == prefix("192.168.7.0/24"));
}

// ---- E8: 19.36's switch on the redistribution path --------------------------------------------
// The reference's redistribution handler merges `eigrp_summary_dest_update`'s result itself
// (`eigrp_as.pr.c:6660`, `:6781`, `:6827`) and never calls the `eigrp_summary_update` wrapper,
// whose own header comment (`:5493-5497`) lists the only five states that do. The wrapper reaches
// the upward re-selection in `eigrp_summary_dest_route_update_entry_updated`
// (`eigrp_summary_support.ex.c:728-760`); the redistribution path reaches only the strictly
// downward test in `eigrp_summary_dest_route_insert` (`:126`). Ours used to call the wrapper here,
// which re-selected upward even with the 19.36 flag set, two lines after honouring it.
namespace {

AsConfig with_summarised_redistribution() {
    AsConfig cfg = with_static_redistribution();
    cfg.auto_summary = true;
    return cfg;
}

// A redistributed route whose cost comes from the formula rather than from the five-256 static
// shortcut, so a second redistribution of the same prefix can be made more expensive.
RedistRoute costed_route(std::string_view p, double bandwidth_kbps, double delay) {
    RedistRoute r = static_route(p);
    r.configured = MetricComponents{delay, bandwidth_kbps, kMaxReliability, 0.0, 1500.0};
    return r;
}

// 10 Mbit/s connected: inverse bandwidth 1000, the delay table's 100.
constexpr double kConnCost = (1000.0 + 100.0) * 256.0;
// 1 Mbit/s redistributed: inverse bandwidth 10000, delay 100.
constexpr double kDearCost = (10000.0 + 100.0) * 256.0;

}  // namespace

TEST_CASE("19.36/E8 the redistribution path honours the no-upward switch", "[eigrp][redist]") {
    Deviations dev;
    dev.opnet_summary_replace_no_upward = true;
    Fixture f{{iface(0, "10.1.1.1", 24, 10'000'000.0), iface(1, "172.16.1.1", 24, 100'000'000.0)},
              with_summarised_redistribution(), dev};
    f.start();
    // The auto summary starts with the connected component only.
    const Destination* s0 = f.summary("10.0.0.0/8");
    REQUIRE(s0 != nullptr);
    REQUIRE(s0->components.size() == 1);
    REQUIRE(f.dest("10.1.1.0/24")->best_cost == kConnCost);

    // A redistributed static route inside the summary, cheaper than the connected component, so
    // the aggregate advertises it.
    f.eng->redistribute(static_route("10.9.9.0/24", 0));
    const Destination* s1 = f.summary("10.0.0.0/8");
    REQUIRE(s1 != nullptr);
    REQUIRE(s1->components.size() == 2);
    REQUIRE(s1->summary_best.prefix == prefix("10.9.9.0/24"));
    REQUIRE(s1->best_cost == kStaticRedistMetric);

    // The same prefix is redistributed again, far more expensively: the component the aggregate
    // advertises is no longer the cheapest one.
    f.eng->redistribute(costed_route("10.9.9.0/24", 1'000.0, 100.0));
    REQUIRE(f.dest("10.9.9.0/24")->best_cost == kDearCost);
    const Destination* s2 = f.summary("10.0.0.0/8");
    REQUIRE(s2 != nullptr);
    // With the switch set the reference leaves the aggregate on its stale, too-good metric.
    CHECK(s2->summary_best.prefix == prefix("10.9.9.0/24"));
    CHECK(s2->best_cost == kStaticRedistMetric);
    CHECK(s2->fd == kStaticRedistMetric);
    CHECK(s2->routes.front().cost == kStaticRedistMetric);
}

TEST_CASE("19.36/E8 by default the redistribution path re-selects the aggregate upward",
          "[eigrp][redist]") {
    // The same sequence with the switch at its default: the aggregate follows its component
    // upward, which is what `engine_redist.cpp`'s own `summary_dest_update` call asks for.
    Fixture f{{iface(0, "10.1.1.1", 24, 10'000'000.0), iface(1, "172.16.1.1", 24, 100'000'000.0)},
              with_summarised_redistribution()};
    f.start();
    f.eng->redistribute(static_route("10.9.9.0/24", 0));
    REQUIRE(f.summary("10.0.0.0/8")->best_cost == kStaticRedistMetric);
    f.eng->redistribute(costed_route("10.9.9.0/24", 1'000.0, 100.0));
    const Destination* s = f.summary("10.0.0.0/8");
    REQUIRE(s != nullptr);
    CHECK(s->summary_best.prefix == prefix("10.1.1.0/24"));
    CHECK(s->best_cost == kConnCost);
    CHECK(s->fd == kConnCost);
}

TEST_CASE("19.36/E8 a redistributed route added beside an EIGRP route still updates the summary",
          "[eigrp][redist]") {
    // The branch that had no `summary_dest_update` call of its own and depended entirely on the
    // wrapper: a redistributed route arriving at a destination that already carries an
    // EIGRP-learned one. The reference updates the summary from the handler (`:6827`).
    Fixture f{{iface(0, "10.1.1.1", 24, 10'000'000.0), iface(1, "172.16.1.1", 24, 100'000'000.0)},
              with_summarised_redistribution()};
    f.rows[1].split_horizon = false;
    f.start();
    f.discover(1, "172.16.1.2");
    // An EIGRP-learned component inside the summary, more expensive than the connected one.
    f.receive(Opcode::Update, 1, "172.16.1.2",
              {Fixture::tlv("10.9.9.0", 24, "172.16.1.2", 1000.0, 1'000'000.0)});
    const Destination* learned = f.dest("10.9.9.0/24");
    REQUIRE(learned != nullptr);
    REQUIRE(learned->best_cost > kConnCost);
    REQUIRE(f.summary("10.0.0.0/8")->summary_best.prefix == prefix("10.1.1.0/24"));

    // A redistributed route to the same destination, cheaper than everything: the aggregate has
    // to follow it down.
    f.eng->redistribute(static_route("10.9.9.0/24", 0));
    REQUIRE(f.dest("10.9.9.0/24")->best_cost == kStaticRedistMetric);
    const Destination* s = f.summary("10.0.0.0/8");
    REQUIRE(s != nullptr);
    CHECK(s->summary_best.prefix == prefix("10.9.9.0/24"));
    CHECK(s->best_cost == kStaticRedistMetric);
}

TEST_CASE("10.3 a per-prefix administrative weight covers the prefixes inside its row",
          "[eigrp][config]") {
    // The row applies to every prefix inside it and the rows are taken in configured order, so a
    // later, more specific row overrides an earlier one -- the rule the attribute's own
    // documentation describes, and why it asks for the rows to be ordered by increasing
    // specificity (spec 10.3, 16.1). Matching the row's prefix exactly meant a /8 row never
    // applied to anything at all.
    AsConfig cfg;
    cfg.auto_summary = false;
    cfg.prefix_admin_weights.emplace_back(prefix("10.0.0.0/8"), 120u);
    cfg.prefix_admin_weights.emplace_back(prefix("10.1.0.0/16"), 95u);

    CHECK(cfg.admin_for(prefix("10.1.2.0/24"), false) == 95u);   // the later, more specific row
    CHECK(cfg.admin_for(prefix("10.2.0.0/24"), false) == 120u);  // only the /8 covers it
    CHECK(cfg.admin_for(prefix("10.0.0.0/8"), false) == 120u);   // a row covers itself
    CHECK(cfg.admin_for(prefix("10.1.0.0/16"), false) == 95u);
    CHECK(cfg.admin_for(prefix("172.16.0.0/24"), false) == kDefaultAdminInternal);
    CHECK(cfg.admin_for(prefix("172.16.0.0/24"), true) == kDefaultAdminExternal);
    // A row overrides the external default too, not only the internal one.
    CHECK(cfg.admin_for(prefix("10.1.2.0/24"), true) == 95u);

    // And it reaches the forwarding entry the engine installs.
    Fixture f{{iface(0, "192.168.0.1", 24, 10'000'000.0)}, cfg};
    f.start();
    f.discover(0, "192.168.0.2");
    f.receive(Opcode::Update, 0, "192.168.0.2",
              {Fixture::tlv("10.1.2.0", 24, "192.168.0.2", 0, 300, 1000, 1),
               Fixture::tlv("10.2.0.0", 24, "192.168.0.2", 0, 300, 1000, 1),
               Fixture::tlv("172.16.3.0", 24, "192.168.0.2", 0, 300, 1000, 1)});
    REQUIRE(f.host.table.count(prefix("10.1.2.0/24")) == 1);
    CHECK(f.host.table.at(prefix("10.1.2.0/24")).front().admin == 95u);
    CHECK(f.host.table.at(prefix("10.2.0.0/24")).front().admin == 120u);
    CHECK(f.host.table.at(prefix("172.16.3.0/24")).front().admin == kDefaultAdminInternal);
}

TEST_CASE("16.2 the three per-AS interface attributes resolve independently", "[eigrp][config]") {
    // `Hello Interval`, `Hold Time` and `Split Horizon` are three tables indexed by AS number, so
    // one interface can serve several ASes with different timers, and each attribute falls back
    // and logs on its own. They used to be one triple per interface whose fallback was driven by
    // `AS(es)`, a different attribute, so two ASes on one node necessarily shared all three.
    IfaceConfig row;
    row.name = "IF0";
    row.runs_eigrp = true;
    row.hello_interval_rows = {{100, 5.0}, {200, 20.0}};
    row.hold_time_rows = {{100, 15.0}};  // AS 200 has no row of its own
    row.split_horizon_rows = {{200, false}};

    std::vector<std::pair<ConfigLog, AttrKind>> log100;
    const ResolvedIface a = resolve_iface(&row, 100, false, log100);
    CHECK(a.hello_period == 5.0);
    CHECK(a.hold_time == 15.0);
    CHECK(a.split_horizon);  // no row for AS 100: the default, with its own log entry
    CHECK(log100 == std::vector<std::pair<ConfigLog, AttrKind>>{
                        {ConfigLog::NoConfForAs, AttrKind::SplitHor}});

    std::vector<std::pair<ConfigLog, AttrKind>> log200;
    const ResolvedIface b = resolve_iface(&row, 200, false, log200);
    CHECK(b.hello_period == 20.0);
    CHECK(b.hold_time == 60.0);  // three times its own hello interval, not AS 100's
    CHECK_FALSE(b.split_horizon);
    CHECK(log200 == std::vector<std::pair<ConfigLog, AttrKind>>{
                        {ConfigLog::NoConfForAs, AttrKind::HoldTime}});

    // An AS with no row in any of the three tables falls back three times and reports it three
    // times, and the hello-against-hold comparison is still made afterwards.
    std::vector<std::pair<ConfigLog, AttrKind>> log300;
    const ResolvedIface c = resolve_iface(&row, 300, false, log300);
    CHECK(c.hello_period == kDefaultHelloInterval);
    CHECK(c.hold_time == kDefaultHoldTimeFactor * kDefaultHelloInterval);
    CHECK(c.split_horizon);
    CHECK(log300.size() == 3);

    // A fallback that does violate the hello-against-hold rule is reported, which it was not
    // while the comparison sat after an early return.
    IfaceConfig slow;
    slow.name = "IF1";
    slow.runs_eigrp = true;
    slow.hello_interval_rows = {{100, 30.0}};
    slow.hold_time_rows = {{100, 10.0}};
    std::vector<std::pair<ConfigLog, AttrKind>> slow_log;
    const ResolvedIface d = resolve_iface(&slow, 100, false, slow_log);
    CHECK(d.hello_period == 30.0);
    CHECK(d.hold_time == 10.0);
    CHECK(slow_log == std::vector<std::pair<ConfigLog, AttrKind>>{
                          {ConfigLog::HelloGreaterThanHold, AttrKind::HelloInt}});

    // A row with no per-AS tables keeps the single-value behaviour, for every AS it serves.
    IfaceConfig plain;
    plain.name = "IF2";
    plain.runs_eigrp = true;
    plain.hello_interval = 7.0;
    plain.split_horizon = false;
    std::vector<std::pair<ConfigLog, AttrKind>> plain_log;
    const ResolvedIface e = resolve_iface(&plain, 100, false, plain_log);
    CHECK(e.hello_period == 7.0);
    CHECK(e.hold_time == kDefaultHoldTimeFactor * 7.0);  // "3 Hello Times"
    CHECK_FALSE(e.split_horizon);
    CHECK(plain_log.empty());
}

TEST_CASE("E9 a re-redistributed component is replaced, not appended a second time",
          "[eigrp][redist][summary]") {
    // All three of the reference's redistribution sites pass `OPC_TRUE` for
    // `eigrp_summary_dest_update`'s `new_dest` argument (eigrp_as.pr.c:6660, :6781, :6827),
    // including the two that run for a destination already in the table, and
    // eigrp_summary_support.ex.c:596-607 branches on it: `OPC_TRUE` reaches
    // `eigrp_summary_dest_route_insert`, which appends a fresh summary-route record at the tail
    // and increments `route_count` (:146-150) with no test for a prefix that is already a
    // component. Every other caller distinguishes the two cases (`OPC_FALSE` at :1087 for an
    // existing destination, `OPC_TRUE` at :2605 for a new one). Ours passes `false` for an
    // existing destination, so the component record is replaced. Finding E9.
    //
    // This test records the measurement that kept it that way: the duplicates change NOTHING
    // else. Reproducing the reference here leaves the whole suite passing, and across four
    // redistributions of one prefix the summary's own route, its best cost and its selected
    // component are identical either way - only the component list grows. So the duplicate is
    // unbounded growth with no observable, and `route_count` is read in only two places, both of
    // which test for ZERO components and so cannot be reached by a duplicate.
    AsConfig cfg = with_static_redistribution();
    cfg.auto_summary = false;
    Fixture f{{iface(0, "192.168.1.1", 24, 10'000'000.0)}, cfg};
    f.rows[0].summary_addresses.push_back(SummaryAddressRow{kInvalidAs, prefix("10.0.0.0/8")});
    f.start();
    f.discover(0, "192.168.1.2");
    const Destination* s = f.summary("10.0.0.0/8");
    REQUIRE(s != nullptr);
    CHECK(s->route_count() == 1);  // nothing summarised yet
    CHECK(s->components.empty());

    // Four redistributions of the SAME prefix, each with a worse delay, so each one reaches the
    // existing-destination branch with a changed cost.
    const std::vector<double> expect{2'585'600.0, 2'598'400.0, 2'611'200.0, 2'624'000.0};
    for (int i = 0; i < 4; ++i) {
        RedistRoute r = static_route("10.1.2.0/24");
        r.configured = MetricComponents{static_cast<double>(100 + 50 * i), 1000, kMaxReliability, 0, 1500};
        r.have_configured = true;
        f.eng->redistribute(r);
        s = f.summary("10.0.0.0/8");
        REQUIRE(s != nullptr);
        // One component, however many times the same prefix is redistributed.
        CHECK(s->components.size() == 1);
        CHECK(s->route_count() == 2);
        CHECK(s->components.front().prefix == prefix("10.1.2.0/24"));
        // And the summary follows the component's cost, which is the part that is observable --
        // it is the same sequence with the reference's append, measured on 2026-12-20.
        CHECK(s->best_cost == expect[static_cast<std::size_t>(i)]);
        CHECK(s->summary_best.cost == expect[static_cast<std::size_t>(i)]);
    }
}
