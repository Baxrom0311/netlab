// A hub client that is not a MAC. See sim/docs/ethernet.md section 6a. Routed from #219: the hub discovers its clients
// behind its ports at initialisation and accepts whatever it finds, then writes that module's
// deference cells and schedules kDeferenceOff / kCollisionOn at it. Nothing in a non-MAC module
// consumes those.
//
// Each case asserts that frames actually crossed the hub. A hub case that passes because the
// scenario did no work proves nothing, and `set_injector` only CONFIGURES -- `inject` is what
// posts frames.
#include <catch2/catch_test_macros.hpp>

#include "netlab/ethernet/builder.hpp"
#include "netlab/ethernet/hub.hpp"
#include "netlab/ethernet/transceiver.hpp"
#include "test_helpers.hpp"

using namespace netlab;
using namespace netlab::ethernet;
using namespace netlab::ethernet::testing;

namespace {

// A node holding only transceivers and an eth_sink_v2 behind them -- no MAC.
Port add_drain(Scenario& s, const std::string& name) {
    Port p;
    p.node = *s.n().add_node(name, 0);
    process::ModuleAttrs tx_attrs;   tx_attrs.process_model = "eth_pt_tx";
    process::ModuleAttrs rx_attrs;   rx_attrs.process_model = "eth_pt_rx";
    process::ModuleAttrs sink_attrs; sink_attrs.process_model = "eth_sink_v2";
    p.tx = *s.n().add_module(p.node, "hub_tx_0", process::ModuleKind::Processor, tx_attrs);
    p.rx = *s.n().add_module(p.node, "hub_rx_0", process::ModuleKind::Processor, rx_attrs);
    const ObjId sink = *s.n().add_module(p.node, "sink", process::ModuleKind::Processor, sink_attrs);
    p.mac = sink;
    (void)s.n().add_stream(sink, p.tx, process::StreamAttrs{2, 0, SimTime{}, process::IntrptMethod::Scheduled});
    (void)s.n().add_stream(p.rx, sink, process::StreamAttrs{0, 2, SimTime{}, process::IntrptMethod::Scheduled});
    return p;
}

std::size_t busy_highs(process::Network& net, ObjId xcvr, std::string_view name) {
    std::size_t n = 0;
    for (const auto& sm : stat(net, xcvr, std::string(name)))
        if (sm.value == 1.0) ++n;
    return n;
}

}  // namespace

TEST_CASE("control: a hub with a MAC on both ports repeats a burst", "[hub][nonmac]") {
    Scenario s(1);
    HubNode hub = s.build->add_hub("hub", 2);
    StationNode feeder = add_test_station(s, "feeder", false);
    StationNode peer = add_test_station(s, "peer", false);
    LinkSpec spec;
    spec.rate = kRate10M;
    spec.delay = us(1);
    s.build->connect(hub.ports[0], feeder.port, spec);
    s.build->connect(hub.ports[1], peer.port, spec);

    set_injector(s.n(), feeder.mac_if, 1000, kBroadcastAddr, kProtoIp, 0);
    inject(s.n(), feeder.mac_if, SimTime::from_seconds(1.0), 20);
    REQUIRE(s.n().run_until(SimTime::from_seconds(2.0)));

    const std::size_t sent = busy_highs(s.n(), feeder.port.tx, stat_name::kTxBusy);
    const std::size_t got = busy_highs(s.n(), peer.port.rx, stat_name::kRxBusy);
    INFO("control: feeder transmitted " << sent << ", peer received " << got);
    CHECK(sent == 20);
    CHECK(got == 20);
}

TEST_CASE("a hub port whose peer is not a MAC", "[hub][nonmac]") {
    Scenario s(1);
    HubNode hub = s.build->add_hub("hub", 2);
    StationNode feeder = add_test_station(s, "feeder", false);
    Port drain = add_drain(s, "drain");
    LinkSpec spec;
    spec.rate = kRate10M;
    spec.delay = us(1);
    s.build->connect(hub.ports[0], feeder.port, spec);
    s.build->connect(hub.ports[1], drain, spec);

    set_injector(s.n(), feeder.mac_if, 1000, kBroadcastAddr, kProtoIp, 0);
    inject(s.n(), feeder.mac_if, SimTime::from_seconds(1.0), 20);
    REQUIRE(s.n().run_until(SimTime::from_seconds(2.0)));

    const std::size_t sent = busy_highs(s.n(), feeder.port.tx, stat_name::kTxBusy);
    const std::size_t got = busy_highs(s.n(), drain.rx, stat_name::kRxBusy);
    INFO("non-MAC drain: feeder transmitted " << sent << ", drain received " << got);
    CHECK(sent == 20);
    CHECK(got == 20);
}

// The collision path, which is the one that schedules kCollisionOn at every client's `mac`.
// Two stations start together so the hub collides, with a non-MAC drain on the third port.
TEST_CASE("a non-MAC client on a hub that collides", "[hub][nonmac]") {
    Scenario s(1);
    HubNode hub = s.build->add_hub("hub", 3);
    StationNode a = add_test_station(s, "A", false);
    StationNode b = add_test_station(s, "B", false);
    Port drain = add_drain(s, "drain");
    LinkSpec spec;
    spec.rate = kRate10M;
    spec.delay = us(1);
    s.build->connect(hub.ports[0], a.port, spec);
    s.build->connect(hub.ports[1], b.port, spec);
    s.build->connect(hub.ports[2], drain, spec);

    set_injector(s.n(), a.mac_if, 1000, kBroadcastAddr, kProtoIp, 0);
    set_injector(s.n(), b.mac_if, 1000, kBroadcastAddr, kProtoIp, 0);
    // Same instant on both: the hub must see a collision and tell every client.
    inject(s.n(), a.mac_if, SimTime::from_seconds(1.0), 20);
    inject(s.n(), b.mac_if, SimTime::from_seconds(1.0), 20);
    REQUIRE(s.n().run_until(SimTime::from_seconds(3.0)));

    const double colls = stat_sum(s.n(), a.mac, "Ethernet.Collision Count") +
                         stat_sum(s.n(), b.mac, "Ethernet.Collision Count");
    const std::size_t got = busy_highs(s.n(), drain.rx, stat_name::kRxBusy);
    INFO("collisions " << colls << ", drain received " << got);
    CHECK(colls > 0.0);   // the collision path must actually have run
    CHECK(got > 0);
}
