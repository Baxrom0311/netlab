// A link that fails and recovers during the run (process::Network::fail on a link object; findings
// K150 and K151), seen from Ethernet: a bridge maps the failing link to its own port, takes it down
// and brings it back BLOCKING (bridges/bridge_dispatch_v2.pr.c:1049-1072); a hub does nothing about
// it -- the reference's ethernet_hub_v2 declares failure and recovery interrupts disabled and has
// no failure code -- and stops repeating into the link only because the link carries nothing; and
// a ring whose failing link crosses a partition boundary gives the same run at every partition and
// thread count.
#include <catch2/catch_test_macros.hpp>

#include <format>
#include <string>
#include <utility>
#include <vector>

#include "netlab/ethernet/bridge.hpp"
#include "netlab/ethernet/stp.hpp"
#include "test_helpers.hpp"

using namespace netlab;
using namespace netlab::ethernet;
using namespace netlab::ethernet::testing;

namespace {

// Every sample of every statistic, the scalars, the global statistics and the log (the digest of
// test_determinism.cpp).
std::string digest(process::Network& net) {
    std::string out;
    for (const auto& m : net.modules()) {
        out += std::format("module {}\n", m->hname());
        for (const auto& st : m->stats()) {
            out += std::format("  stat {} [{}] {}\n", st.name, st.dim_index,
                               st.scope == process::StatScope::Local ? "local" : "global");
            for (const auto& sm : st.samples) out += std::format("    {} {}\n", sm.time.ps(), sm.value);
        }
        for (const auto& sc : m->scalars()) out += std::format("  scalar {} {}\n", sc.name, sc.value);
    }
    for (const std::string& name : net.global_stat_names()) {
        out += std::format("global {}\n", name);
        for (const auto& sm : net.global_stat(name)) out += std::format("  {} {}\n", sm.time.ps(), sm.value);
    }
    for (const std::string& line : net.logs()) out += std::format("log {}\n", line);
    return out;
}

// Three switches in a triangle, joined by link objects, each with a host on its third port; SW0 is
// the root. Switch i and its host are in partition i % partitions, so every inter-switch link
// crosses a partition boundary once there are three. `Switch Sim Efficiency` is DISABLED, as in
// the case's scenarios: with it enabled the hello and max-age timers never expire and the tree, by
// design, does not re-converge after a failure (bridge.cpp, "Switch Sim Efficiency"; the
// reference logs that the bridged network will not react, bridge_dispatch_v2.pr.c:1098-1100).
struct Ring {
    Scenario s;
    std::vector<SwitchNode> sw;
    std::vector<StationNode> host;
    ObjId l01 = process::kInvalidObjId, l02 = process::kInvalidObjId, l12 = process::kInvalidObjId;

    Ring(std::uint32_t partitions, std::uint32_t threads, StpVersion stp) : s(7, partitions, threads) {
        s.build->set_link_objects(true);
        const auto part = [partitions](int i) { return kernel::PartitionId{static_cast<std::uint32_t>(i) % partitions}; };
        for (int i = 0; i < 3; ++i) {
            host.push_back(add_test_station(s, std::format("H{}", i), true, 20 + i, part(i)));
            sw.push_back(s.build->add_switch(std::format("SW{}", i), 3, part(i)));
            s.n().set_attr(sw.back().dispatch, "Bridge Configuration.Spanning Tree Protocol",
                           process::AttrValue{static_cast<std::int64_t>(stp)});
        }
        s.n().set_sim_attr("Switch Sim Efficiency", process::AttrValue{std::int64_t{0}});
        s.n().set_attr(sw[0].dispatch, "Bridge Configuration.Priority", process::AttrValue{std::int64_t{4096}});
        const auto join = [&](const Port& a, const Port& b, SimTime delay) {
            LinkSpec spec;
            spec.rate = kRate100M;
            spec.delay = delay;
            return s.build->connect(a, b, spec);
        };
        l01 = join(sw[0].ports[0], sw[1].ports[0], us(2));
        l02 = join(sw[0].ports[1], sw[2].ports[0], us(2));
        l12 = join(sw[1].ports[1], sw[2].ports[1], us(2));
        for (int i = 0; i < 3; ++i) join(host[static_cast<std::size_t>(i)].port, sw[static_cast<std::size_t>(i)].ports[2], us(1));
    }
    BridgeProtocolEntity* bpe(int i) {
        auto* d = proc_of<BridgeDispatch>(s.n(), sw[static_cast<std::size_t>(i)].dispatch);
        if (d == nullptr) return nullptr;
        auto* m = s.n().module(sw[static_cast<std::size_t>(i)].dispatch);
        return dynamic_cast<BridgeProtocolEntity*>(m->process(d->bpe()));
    }
    std::size_t received(int i) { return llc_of(s.n(), host[static_cast<std::size_t>(i)].mac_if)->received().size(); }
};

// The failure at 60 s, after the tree has converged, and the recovery at 140 s, under the default timers
// (802.1D: max age 20 s, forward delay 15 s, hello 2 s).
void failover(StpVersion stp) {
    Ring t(1, 1, stp);
    REQUIRE(t.l01 != process::kInvalidObjId);
    REQUIRE(t.s.n().run_until(SimTime::from_seconds(55.0), false));
    REQUIRE(t.bpe(1) != nullptr);
    CHECK(t.bpe(1)->root_port() == 1);
    CHECK(t.bpe(1)->state_of(1) == PortState::Forwarding);
    // SW0 - SW1 fails: both of its ports go down, and SW1 reaches the root through SW2.
    REQUIRE(t.s.n().fail(t.l01, SimTime::from_seconds(60.0)));
    REQUIRE(t.s.n().recover(t.l01, SimTime::from_seconds(140.0)));
    REQUIRE(t.s.n().run_until(SimTime::from_seconds(60.5), false));
    CHECK(t.bpe(0)->state_of(1) == PortState::Disabled);
    CHECK(t.bpe(1)->state_of(1) == PortState::Disabled);
    // The ports of the links that did not fail are not taken down by it.
    CHECK(t.bpe(0)->state_of(2) == PortState::Forwarding);
    CHECK(t.bpe(0)->state_of(3) == PortState::Forwarding);
    REQUIRE(t.s.n().run_until(SimTime::from_seconds(120.0), false));
    CHECK(t.bpe(1)->root_port() == 2);
    CHECK(t.bpe(1)->state_of(2) == PortState::Forwarding);
    // A broadcast from H0 reaches H1 and H2 once each, around the other side of the ring.
    set_injector(t.s.n(), t.host[0].mac_if, 368, kBroadcastAddr, kProtoIp);
    inject(t.s.n(), t.host[0].mac_if, SimTime::from_seconds(121.0), 1);
    REQUIRE(t.s.n().run_until(SimTime::from_seconds(122.0), false));
    CHECK(t.received(1) == 1);
    CHECK(t.received(2) == 1);
    // The recovery brings the ports back BLOCKING, not straight to forwarding ...
    REQUIRE(t.s.n().run_until(SimTime::from_seconds(140.0), false));
    CHECK(t.bpe(1)->state_of(1) != PortState::Disabled);
    CHECK(t.bpe(1)->state_of(1) != PortState::Forwarding);
    // ... and the tree returns to the direct link.
    REQUIRE(t.s.n().run_until(SimTime::from_seconds(200.0)));
    CHECK(t.bpe(1)->root_port() == 1);
    CHECK(t.bpe(1)->state_of(1) == PortState::Forwarding);
}

}  // namespace

TEST_CASE("RSTP: a failed link takes down its two bridge ports and the ring re-converges", "[link-failure][stp]") {
    failover(StpVersion::Rstp);
}

TEST_CASE("802.1D: a failed link takes down its two bridge ports and the ring re-converges",
          "[link-failure][stp]") {
    failover(StpVersion::Stp);
}

TEST_CASE("a hub repeats nothing into a failed link, and a bridge on it sees the link, not the hub",
          "[link-failure][hub]") {
    Scenario s(1);
    s.build->set_link_objects(true);
    auto a = add_test_station(s, "A", /*full_duplex=*/false, 10);
    auto hub = s.build->add_hub("HUB", 2);
    auto sw = s.build->add_switch("SW", 2);
    auto b = add_test_station(s, "B", true, 11);
    LinkSpec spec;
    spec.rate = kRate10M;
    spec.delay = us(1);
    REQUIRE(s.build->connect(hub.ports[0], a.port, spec) != process::kInvalidObjId);
    const ObjId hub_sw = s.build->connect(hub.ports[1], sw.ports[0], spec);
    REQUIRE(hub_sw != process::kInvalidObjId);
    REQUIRE(s.build->connect(b.port, sw.ports[1], spec) != process::kInvalidObjId);
    CHECK(s.n().object(hub_sw).name == "HUB <-> SW");
    set_injector(s.n(), a.mac_if, 800, 11, kProtoIp);
    inject(s.n(), a.mac_if, SimTime::from_seconds(5.0), 1);
    inject(s.n(), a.mac_if, SimTime::from_seconds(12.0), 1);
    inject(s.n(), a.mac_if, SimTime::from_seconds(28.0), 1);
    REQUIRE(s.n().fail(hub_sw, SimTime::from_seconds(10.0)));
    REQUIRE(s.n().recover(hub_sw, SimTime::from_seconds(20.0)));
    REQUIRE(s.n().run_until(SimTime::from_seconds(11.0), false));
    CHECK(llc_of(s.n(), b.mac_if)->received().size() == 1);
    auto* d = proc_of<BridgeDispatch>(s.n(), sw.dispatch);
    auto* bpe = dynamic_cast<BridgeProtocolEntity*>(s.n().module(sw.dispatch)->process(d->bpe()));
    REQUIRE(bpe != nullptr);
    CHECK(bpe->state_of(1) == PortState::Disabled);
    CHECK(bpe->state_of(2) != PortState::Disabled);  // the port to B is another link
    REQUIRE(s.n().run_until(SimTime::from_seconds(19.0), false));
    // The hub repeated the frame of 12 s into the failed link, and the link lost it.
    CHECK(llc_of(s.n(), b.mac_if)->received().size() == 1);
    CHECK(s.n().link_drops(hub_sw) >= 1);
    REQUIRE(s.n().run_until(SimTime::from_seconds(30.0)));
    CHECK(llc_of(s.n(), b.mac_if)->received().size() == 2);
}

TEST_CASE("a ring whose failing link crosses partitions runs identically at every partition and thread count",
          "[link-failure][determinism]") {
    const auto run = [](std::uint32_t parts, std::uint32_t threads) {
        Ring t(parts, threads, StpVersion::Rstp);
        for (std::size_t i = 0; i < t.host.size(); ++i) {
            set_injector(t.s.n(), t.host[i].mac_if, 800, 20 + static_cast<std::int64_t>((i + 1) % t.host.size()),
                         kProtoIp);
            for (double at : {40.0, 60.0, 65.0, 100.0, 130.0, 140.0, 150.0, 180.0})
                inject(t.s.n(), t.host[i].mac_if, SimTime::from_seconds(at), 2);
        }
        REQUIRE(t.s.n().fail(t.l01, SimTime::from_seconds(60.0)));
        REQUIRE(t.s.n().recover(t.l01, SimTime::from_seconds(140.0)));
        REQUIRE(t.s.n().run_until(SimTime::from_seconds(200.0)));
        std::string d = digest(t.s.n());
        d += std::format("drops {} {} {}\n", t.s.n().link_drops(t.l01), t.s.n().link_drops(t.l02),
                         t.s.n().link_drops(t.l12));
        d += std::format("errors {}\n", t.s.n().errors().size());
        return d;
    };
    const std::string base = run(1, 1);
    REQUIRE(base.find("errors 0") != std::string::npos);
    for (auto [parts, threads] : {std::pair{2u, 1u}, std::pair{2u, 2u}, std::pair{3u, 1u}, std::pair{3u, 2u},
                                  std::pair{3u, 4u}}) {
        INFO("partitions " << parts << " threads " << threads);
        CHECK(run(parts, threads) == base);
    }
}
