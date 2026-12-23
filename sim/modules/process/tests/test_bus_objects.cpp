// Finding K88: bus transmitters and receivers, their channels, the bus link and its taps, as
// objects -- and what op_topo_assoc, op_topo_child and the reference's op_topo_connect answer
// between them. Every association asserted here names the reference call site it was read from, in
// the numbering of the extraction at ~/opnet_std/std/ (or of the op_mko output staged at
// ~/netlab-oracles/opnet/generated-pr/, where it says "generated"); sim/docs/process.md 8.1a has
// the table, and says which rows are a reading no source settles.
#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <string>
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
    ObjId to_tx = kInvalidObjId, from_rx = kInvalidObjId, tap = kInvalidObjId;
};

// A queue `mac` feeding a bus transmitter and fed by a bus receiver: the shape of every coax port
// in the reference's node models (ethcoax/ethcoax_station_adv.nd.m: mac -> bus_tx0, bus_rx0 -> mac).
Station add_station(Network& net, const std::string& name, kernel::PartitionId part = 0, bool with_tx = true,
                    bool with_rx = true) {
    Station s;
    s.node = *net.add_node(name, part);
    ModuleAttrs a;
    a.process_model = "mac";
    s.mac = *net.add_module(s.node, "mac", ModuleKind::Queue, a);
    a.process_model = "trx";
    if (with_tx) {
        s.tx = *net.add_module(s.node, "bus_tx0", ModuleKind::BuTx, a);
        s.to_tx = *net.add_stream(s.mac, s.tx, StreamAttrs{.src_index = 0, .dest_index = 0});
    }
    if (with_rx) {
        s.rx = *net.add_module(s.node, "bus_rx0", ModuleKind::BuRx, a);
        s.from_rx = *net.add_stream(s.rx, s.mac, StreamAttrs{.src_index = 0, .dest_index = 0});
    }
    return s;
}

using V = std::vector<ObjId>;

BusAttrs with_rate(double rate) {
    BusAttrs a;
    a.data_rate = rate;
    return a;
}
BusAttrs carried_by(ObjId medium) {
    BusAttrs a;
    a.medium = medium;
    return a;
}

}  // namespace

TEST_CASE("K88 a bus transceiver is its own object type with channel children", "[bus]") {
    Network net({.seed = 1});
    add_scripted(net, "m");
    const ObjId node = *net.add_node("n");
    ModuleAttrs a;
    a.process_model = "m";
    const ObjId tx = *net.add_module(node, "bus_tx0", ModuleKind::BuTx, a);
    const ObjId rx = *net.add_module(node, "bus_rx0", ModuleKind::BuRx, a);

    CHECK(net.object(tx).type == ObjType::BusTx);
    CHECK(net.object(rx).type == ObjType::BusRx);
    // The parent is the node: ip/ip_auto_addr_sup_v4.ex.c:1868-1889 and tpal/tpal_v3.pr.c:905
    // count and take them as the node's children.
    CHECK(net.object(tx).parent == node);
    CHECK(net.objects_of(ObjType::BusTx) == V{tx});
    CHECK(net.module(tx) != nullptr);
    CHECK(net.find_child(node, ObjType::Processor, "bus_tx0") == std::nullopt);
    CHECK(!net.add_module(node, "bus_tx0", ModuleKind::Processor, a));  // one name per node

    // tx --"channel"--> compound --child--> channel: ethcoax/eth_mac_v2.pr.c:768-776 (generated).
    const ObjId comp = std::get<ObjId>(*net.attr(tx, "channel"));
    CHECK(net.object(comp).parent == tx);
    REQUIRE(net.object(comp).children.size() == 1);
    const ObjId ch = net.object(comp).children[0];
    CHECK(net.object(ch).type == ObjType::BusTxCh);
    CHECK(net.object(net.object(std::get<ObjId>(*net.attr(rx, "channel"))).children[0]).type == ObjType::BusRxCh);
    // ...and `data rate` is read off the channel (:784).
    net.set_attr(tx, "data rate", AttrValue{1e7});
    CHECK(std::get<double>(*net.attr(ch, "data rate")) == 1e7);

    a.channels = 0;
    CHECK(net.add_module(node, "bus_tx1", ModuleKind::BuTx, a).error() == KpError::InvalidArgument);
}

TEST_CASE("K88 a bus, its taps and what each is associated with", "[bus]") {
    Network net({.seed = 1});
    add_scripted(net, "mac");
    add_scripted(net, "trx");
    const Station a = add_station(net, "a");
    const Station b = add_station(net, "b");
    const Station mon = add_station(net, "mon", 0, false, true);  // a receive-only tap
    const Station lone = add_station(net, "lone");                // bus transceivers and no tap
    const ObjId bus = *net.add_bus("coax", with_rate(1e7));
    const ObjId ta = *net.add_tap("tap_a", bus, TapEnds{a.tx, a.rx});
    const ObjId tb = *net.add_tap("tap_b", bus, TapEnds{b.tx, b.rx});
    const ObjId tm = *net.add_tap("tap_mon", bus, TapEnds{kInvalidObjId, mon.rx});

    CHECK(net.object(bus).type == ObjType::LinkBus);
    CHECK(net.object(ta).type == ObjType::LinkTap);
    CHECK(net.object(bus).parent == 0);  // a READING: the subnet, as a point link's is
    CHECK(net.object(ta).parent == 0);   // a READING
    CHECK(std::get<std::string>(*net.attr(bus, "name")) == "coax");
    CHECK(std::get<double>(*net.attr(bus, "data rate")) == 1e7);
    CHECK(std::get<std::int64_t>(*net.attr(bus, "condition")) == 1);
    CHECK(net.tap_of(a.tx) == ta);
    CHECK(net.tap_of(mon.rx) == tm);
    CHECK(net.tap_of(lone.tx) == std::nullopt);

    const auto out = [&](ObjId o, ObjType t) { return net.associations(o, TopoAssoc::Out, t); };
    const auto in = [&](ObjId o, ObjType t) { return net.associations(o, TopoAssoc::In, t); };

    // ethcoax/eth_mac_v2.pr.c:758 (generated), bridges/bridge_dispatch_v2.pr.c:1906 and :1918,
    // docsis/docsis_cm.pr.c:215 (generated): the MAC's bus transmitter.
    CHECK(out(a.mac, ObjType::BusTx) == V{a.tx});
    CHECK(out(a.mac, ObjType::MetaXmit) == V{a.tx});
    CHECK(out(a.mac, ObjType::PtTx).empty());
    CHECK(in(a.mac, ObjType::BusRx) == V{a.rx});
    // docsis/docsis_support.ex.c:329-334: from the stream to the bus transmitter it feeds.
    CHECK(out(a.to_tx, ObjType::BusTx) == V{a.tx});
    // bridges/bridge_dispatch_v2.pr.c:1933 and bridges/bridge_gw.ex.c:145: tx OUT LKTAP, where 1
    // means the port is connected and 0 means it is not.
    CHECK(out(a.tx, ObjType::LinkTap) == V{ta});
    CHECK(out(lone.tx, ObjType::LinkTap).empty());
    // bridges/bridge_gw.ex.c:170: IN LKTAP of what an IN association returned (a receiver).
    CHECK(in(a.rx, ObjType::LinkTap) == V{ta});
    CHECK(in(mon.rx, ObjType::LinkTap) == V{tm});
    // docsis/docsis_support.ex.c:338-342, docsis/docsis_cm.pr.c:225 (generated): tx OUT LKBUS.
    CHECK(out(a.tx, ObjType::LinkBus) == V{bus});
    CHECK(out(lone.tx, ObjType::LinkBus).empty());
    CHECK(in(a.rx, ObjType::LinkBus) == V{bus});  // a READING: the mirror of the line above
    // The directions that cannot exist answer nothing.
    CHECK(in(a.tx, ObjType::LinkTap).empty());
    CHECK(out(a.rx, ObjType::LinkTap).empty());
    // ip/ip_auto_addr_sup_v4.ex.c:4067-4075: "Transmitters never support outgoing associations
    // with streams" -- and a receiver no incoming one.
    CHECK(out(a.tx, ObjType::Stream).empty());
    CHECK(in(a.rx, ObjType::Stream).empty());
    CHECK(in(a.tx, ObjType::Stream) == V{a.to_tx});

    // ip/ip_auto_addr_sup_v4.ex.c:1877 and :1892: op_topo_connect_count (tx, bus, LKTAP) and
    // (bus, rx, LKTAP), the reference's test for "this transceiver is tapped onto this bus".
    CHECK(net.connections(a.tx, bus, ObjType::LinkTap) == V{ta});
    CHECK(net.connections(bus, a.rx, ObjType::LinkTap) == V{ta});
    CHECK(net.connections(bus, mon.rx, ObjType::LinkTap) == V{tm});
    CHECK(net.connections(lone.tx, bus, ObjType::LinkTap).empty());
    CHECK(net.connections(b.tx, bus, ObjType::LinkTap) == V{tb});

    // ip/ip_auto_addr_sup_v4.ex.c:4877-4899 walks a node's links both ways, says the walk "finds
    // all types of links except taps", and :1971 expects a bus among them.
    CHECK(out(a.node, ObjType::MetaLink) == V{bus});
    CHECK(in(a.node, ObjType::MetaLink) == V{bus});
    CHECK(out(mon.node, ObjType::MetaLink).empty());  // it only listens
    CHECK(in(mon.node, ObjType::MetaLink) == V{bus});
    CHECK(out(lone.node, ObjType::MetaLink).empty());
    CHECK(out(a.node, ObjType::LinkTap).empty());
    // :4323, op_topo_connect (src_node, dest_node, LINK): the bus runs from every node that
    // transmits onto it to every node that listens.
    CHECK(net.connections(a.node, b.node, ObjType::MetaLink) == V{bus});
    CHECK(net.connections(a.node, mon.node, ObjType::MetaLink) == V{bus});
    CHECK(net.connections(mon.node, a.node, ObjType::MetaLink).empty());

    // READINGS, by analogy with what was measured for a point link (object-id order, transmitters
    // IN and receivers OUT): no source asks a bus or a tap for its ends.
    CHECK(in(bus, ObjType::BusTx) == V{a.tx, b.tx});
    CHECK(out(bus, ObjType::BusRx) == V{a.rx, b.rx, mon.rx});
    CHECK(in(bus, ObjType::Node) == V{a.node, b.node});
    CHECK(out(bus, ObjType::Node) == V{a.node, b.node, mon.node});
    CHECK(in(bus, ObjType::LinkTap) == V{ta, tb});
    CHECK(out(bus, ObjType::LinkTap) == V{ta, tb, tm});
    CHECK(in(ta, ObjType::BusTx) == V{a.tx});
    CHECK(out(tm, ObjType::BusRx) == V{mon.rx});
    CHECK(out(ta, ObjType::LinkBus) == V{bus});

    CHECK(net.objects_of(ObjType::LinkBus) == V{bus});
    CHECK(net.objects_of(ObjType::LinkTap) == V{ta, tb, tm});
    CHECK(net.objects_of(ObjType::MetaLink) == V{bus, ta, tb, tm});
}

// The reference's own answers, MEASURED 2026-12-23 with one VM run of
// sim/tools/opnet/probes/k88-k89-bus/NLBUmk.em.c (output: run.txt beside it): three
// ethcoax_station_adv nodes s0, s1, s2 on one eth_coax bus, the taps made s1's first, then s0's,
// then s2's with a receiver only; bus_tx0 wired to the MAC (`[0].bus transmitter.busy`). Every
// CHECK below is a line of run.txt, by name in place of object id. What the reference answered as
// "not supported" (-2147483645) is not asserted, and nor is what THROUGH answers for a module.
TEST_CASE("K88 the bus objects answer what the reference answered", "[bus][k88-probe]") {
    Network net({.seed = 1});
    add_scripted(net, "mac");
    add_scripted(net, "trx");
    const Station s0 = add_station(net, "s0");
    const Station s1 = add_station(net, "s1");
    const Station s2 = add_station(net, "s2");
    for (const Station* s : {&s0, &s1, &s2})
        REQUIRE(net.add_statwire(s->tx, s->mac, StatwireAttrs{"bus transmitter.busy", 2}).has_value());
    const ObjId bus = *net.add_bus("coax", with_rate(1e7));
    const ObjId t1 = *net.add_tap("tap1", bus, TapEnds{s1.tx, s1.rx});
    const ObjId t0 = *net.add_tap("tap0", bus, TapEnds{s0.tx, s0.rx});
    const ObjId t2 = *net.add_tap("tap2", bus, TapEnds{kInvalidObjId, s2.rx});
    const auto out = [&](ObjId o, ObjType t) { return net.associations(o, TopoAssoc::Out, t); };
    const auto in = [&](ObjId o, ObjType t) { return net.associations(o, TopoAssoc::In, t); };
    const auto thr = [&](ObjId o, ObjType t) { return net.associations(o, TopoAssoc::Through, t); };

    // "NLBU TRX", "NLBU CHAN": each transceiver's parent is its node, each channel's the `channel`
    // compound whose parent is the transceiver -- the receiver's too, which was a reading.
    for (const Station* s : {&s0, &s1, &s2})
        for (const ObjId trx : {s->tx, s->rx}) {
            CHECK(net.object(trx).parent == s->node);
            const ObjId comp = std::get<ObjId>(*net.attr(trx, "channel"));
            CHECK(net.object(comp).parent == trx);
            REQUIRE(net.object(comp).children.size() == 1);
            CHECK(net.object(net.object(comp).children[0]).type ==
                  (trx == s->tx ? ObjType::BusTxCh : ObjType::BusRxCh));
        }
    // "NLBU BUS", "NLBU TAP": the parent of a bus and of a tap is the subnet that holds them --
    // there `seg`, here the one top-level subnet this product has.
    CHECK(net.object(bus).parent == net.object(s0.node).parent);
    CHECK(net.object(t0).parent == net.object(s0.node).parent);

    // from=mac
    CHECK(out(s0.mac, ObjType::BusTx) == V{s0.tx});
    CHECK(in(s0.mac, ObjType::BusTx) == V{s0.tx});  // over the wire
    CHECK(in(s0.mac, ObjType::BusRx) == V{s0.rx});
    // from=tx: every receiver on the bus, its own included; the bus, its tap; no wire it sources.
    CHECK(out(s0.tx, ObjType::BusRx) == V{s0.rx, s1.rx, s2.rx});
    CHECK(out(s0.tx, ObjType::MetaRecv) == V{s0.rx, s1.rx, s2.rx});
    CHECK(out(s0.tx, ObjType::MetaModule) == V{s0.rx, s1.rx, s2.rx});
    CHECK(out(s0.tx, ObjType::LinkBus) == V{bus});
    CHECK(out(s0.tx, ObjType::LinkTap) == V{t0});
    CHECK(out(s0.tx, ObjType::MetaLink) == V{bus});
    CHECK(out(s0.tx, ObjType::Statwire).empty());
    CHECK(in(s0.tx, ObjType::MetaModule) == V{s0.mac});
    CHECK(thr(s0.tx, ObjType::BusRx).empty());
    CHECK(thr(s0.tx, ObjType::LinkBus).empty());
    // from=rx: every transmitter on the bus.
    for (const Station* s : {&s0, &s2}) {
        CHECK(in(s->rx, ObjType::BusTx) == V{s0.tx, s1.tx});
        CHECK(in(s->rx, ObjType::MetaXmit) == V{s0.tx, s1.tx});
        CHECK(in(s->rx, ObjType::MetaModule) == V{s0.tx, s1.tx});
        CHECK(in(s->rx, ObjType::LinkBus) == V{bus});
        CHECK(in(s->rx, ObjType::MetaLink) == V{bus});
        CHECK(out(s->rx, ObjType::MetaModule) == V{s->mac});
        CHECK(thr(s->rx, ObjType::LinkBus).empty());
    }
    CHECK(in(s0.rx, ObjType::LinkTap) == V{t0});
    CHECK(in(s2.rx, ObjType::LinkTap) == V{t2});
    // from=node: the bus both ways, and the nodes it reaches over it.
    CHECK(out(s0.node, ObjType::LinkBus) == V{bus});
    CHECK(out(s0.node, ObjType::MetaLink) == V{bus});
    CHECK(in(s0.node, ObjType::LinkBus) == V{bus});
    CHECK(out(s0.node, ObjType::Node) == V{s1.node, s2.node});
    CHECK(in(s0.node, ObjType::Node) == V{s1.node});
    CHECK(out(s1.node, ObjType::Node) == V{s0.node, s2.node});
    CHECK(in(s1.node, ObjType::Node) == V{s0.node});
    CHECK(out(s2.node, ObjType::Node).empty());
    CHECK(out(s2.node, ObjType::LinkBus).empty());
    CHECK(in(s2.node, ObjType::Node) == V{s0.node, s1.node});
    CHECK(in(s2.node, ObjType::LinkBus) == V{bus});
    CHECK(thr(s0.node, ObjType::Node).empty());
    CHECK(thr(s0.node, ObjType::LinkBus).empty());
    // from=bus
    CHECK(out(bus, ObjType::BusRx) == V{s0.rx, s1.rx, s2.rx});
    CHECK(out(bus, ObjType::MetaRecv) == V{s0.rx, s1.rx, s2.rx});
    CHECK(out(bus, ObjType::LinkTap) == V{t1, t0, t2});  // object-id order: creation order
    CHECK(out(bus, ObjType::Node) == V{s0.node, s1.node, s2.node});
    CHECK(in(bus, ObjType::BusTx) == V{s0.tx, s1.tx});
    CHECK(in(bus, ObjType::LinkTap) == V{t1, t0});
    CHECK(in(bus, ObjType::Node) == V{s0.node, s1.node});
    CHECK(thr(bus, ObjType::LinkTap) == V{t1, t0, t2});
    CHECK(thr(bus, ObjType::Node) == V{s1.node, s0.node, s2.node});  // in the order of their taps
    CHECK(thr(bus, ObjType::BusTx).empty());
    CHECK(thr(bus, ObjType::BusRx).empty());
    // from=tap
    CHECK(out(t1, ObjType::BusRx) == V{s1.rx});
    CHECK(out(t1, ObjType::LinkBus) == V{bus});
    CHECK(out(t1, ObjType::MetaModule) == V{s1.rx});
    CHECK(in(t1, ObjType::BusTx) == V{s1.tx});
    CHECK(in(t1, ObjType::LinkBus) == V{bus});
    CHECK(out(t2, ObjType::BusRx) == V{s2.rx});
    CHECK(out(t2, ObjType::LinkBus).empty());  // a receive-only tap: nothing goes from it to the bus
    CHECK(in(t2, ObjType::LinkBus) == V{bus});
    CHECK(in(t2, ObjType::BusTx).empty());
    // "NLBU CONNECT"
    CHECK(net.connections(s0.node, s1.node, ObjType::MetaLink) == V{bus});
    CHECK(net.connections(s0.node, s2.node, ObjType::MetaLink) == V{bus});
    CHECK(net.connections(s1.node, s0.node, ObjType::MetaLink) == V{bus});
    CHECK(net.connections(s2.node, s0.node, ObjType::MetaLink).empty());
    CHECK(net.connections(s2.node, s1.node, ObjType::MetaLink).empty());
    CHECK(net.connections(s0.node, s1.node, ObjType::LinkBus) == V{bus});
    CHECK(net.connections(s0.tx, bus, ObjType::LinkTap) == V{t0});
    CHECK(net.connections(bus, s0.rx, ObjType::LinkTap) == V{t0});
}

TEST_CASE("K88 what add_bus and add_tap refuse, and that a refusal leaves nothing behind", "[bus]") {
    Network net({.seed = 1, .partitions = 2, .threads = 1});
    add_scripted(net, "mac");
    add_scripted(net, "trx");
    const Station a = add_station(net, "a", 0);
    const Station far = add_station(net, "far", 1);
    ModuleAttrs pa;
    pa.process_model = "trx";
    const ObjId pt = *net.add_module(a.node, "pt_0", ModuleKind::PtTx, pa);
    const ObjId bus = *net.add_bus("coax");
    const std::size_t before = net.object_count();

    CHECK(net.add_bus("").error() == KpError::InvalidArgument);
    CHECK(net.add_bus("coax").error() == KpError::Duplicate);
    CHECK(net.add_bus("x", carried_by(a.node)).error() == KpError::InvalidObject);  // not a module
    CHECK(net.add_tap("t", a.node, TapEnds{a.tx, a.rx}).error() == KpError::InvalidObject);  // not a bus
    CHECK(net.add_tap("t", bus, TapEnds{}).error() == KpError::InvalidArgument);
    CHECK(net.add_tap("t", bus, TapEnds{pt, a.rx}).error() == KpError::InvalidObject);  // a point transmitter
    CHECK(net.add_tap("t", bus, TapEnds{a.rx, a.tx}).error() == KpError::InvalidObject);  // the wrong way round
    CHECK(net.add_tap("t", bus, TapEnds{a.tx, far.rx}).error() == KpError::InvalidArgument);  // two nodes
    CHECK(net.object_count() == before);

    const ObjId ta = *net.add_tap("t", bus, TapEnds{a.tx, a.rx});
    CHECK(net.add_tap("t2", bus, TapEnds{a.tx, kInvalidObjId}).error() == KpError::Duplicate);  // one tap each
    // A bus and everything tapped onto it share one partition; the first tap fixed it.
    CHECK(net.add_tap("t3", bus, TapEnds{far.tx, far.rx}).error() == KpError::CrossPartition);
    CHECK(net.object_count() == before + 1);
    CHECK(net.bus(bus)->taps == V{ta});
    // A bus that names its medium takes the medium's partition before any tap.
    const ObjId bus1 = *net.add_bus("coax1", carried_by(far.mac));
    CHECK(net.add_bus("coax2", carried_by(far.mac)).error() == KpError::Duplicate);
    const Station c = add_station(net, "c", 0);
    CHECK(net.add_tap("t4", bus1, TapEnds{c.tx, c.rx}).error() == KpError::CrossPartition);
    CHECK(net.add_tap("t4", bus1, TapEnds{far.tx, far.rx}).has_value());
}

TEST_CASE("K88 a processor becomes a bus transceiver at the start of the run without moving an id", "[bus]") {
    // What a builder that predates these objects does (ethernet::EthBuilder): its transceivers are
    // processors, and the bus objects are added by a hook when the run starts, so that every
    // module keeps the object id -- and with it the random stream -- it has always had.
    const auto build = [](Network& net, bool with_objects, Station& a, Station& b) {
        add_scripted(net, "mac");
        add_scripted(net, "trx");
        const auto station = [&net](const std::string& name) {
            Station s;
            s.node = *net.add_node(name);
            ModuleAttrs m;
            m.process_model = "mac";
            s.mac = *net.add_module(s.node, "mac", ModuleKind::Queue, m);
            m.process_model = "trx";
            s.tx = *net.add_module(s.node, "bus_tx", ModuleKind::Processor, m);
            s.rx = *net.add_module(s.node, "bus_rx", ModuleKind::Processor, m);
            s.to_tx = *net.add_stream(s.mac, s.tx, StreamAttrs{.src_index = 0, .dest_index = 0});
            return s;
        };
        a = station("a");
        if (with_objects)
            net.before_start([&a, &b](Network& n) -> KpStatus {
                const ObjId bus = *n.add_bus("coax");
                for (Station* s : {&a, &b}) {
                    if (auto r = n.make_bus_transceiver(s->tx, ModuleKind::BuTx); !r) return r;
                    if (auto r = n.make_bus_transceiver(s->rx, ModuleKind::BuRx); !r) return r;
                    s->tap = *n.add_tap(n.object(s->node).name + "_tap", bus, TapEnds{s->tx, s->rx});
                }
                return {};
            });
        b = station("b");
    };
    Network plain({.seed = 1}), with({.seed = 1});
    Station pa, pb, wa, wb;
    build(plain, false, pa, pb);
    build(with, true, wa, wb);
    CHECK(wa.tx == pa.tx);
    CHECK(wb.mac == pb.mac);
    CHECK(wb.to_tx == pb.to_tx);
    const std::size_t before = with.object_count();
    CHECK(before == plain.object_count());
    CHECK(with.object(wa.tx).type == ObjType::Processor);

    REQUIRE(with.run_until(sec(1)).has_value());
    CHECK(with.object(wa.tx).type == ObjType::BusTx);
    CHECK(with.object(wb.rx).type == ObjType::BusRx);
    CHECK(with.module(wa.tx)->kind() == ModuleKind::BuTx);
    // One bus, and per station two compounds, two channels and a tap -- all after everything else.
    CHECK(with.object_count() == before + 1 + 2 * 5);
    CHECK(with.associations(wa.mac, TopoAssoc::Out, ObjType::BusTx) == V{wa.tx});
    CHECK(with.associations(wa.tx, TopoAssoc::Out, ObjType::LinkTap) == V{wa.tap});
    CHECK(wa.tap > wb.to_tx);
    // Once the run has started nothing more can be made.
    CHECK(with.make_bus_transceiver(wa.mac, ModuleKind::BuTx).error() == KpError::Running);
    CHECK(with.add_bus("late").error() == KpError::Running);
}

namespace {

struct Walked {
    std::vector<std::vector<ObjId>> walks;
    std::vector<Event> log;
    std::size_t errors = 0;
};

// Two buses, each with a medium in a node of its own and three stations, the second bus in the
// second partition when there is one. Every MAC walks to its bus the way the reference's sources
// do, from inside its own invocation, and sends a packet that the medium repeats to the others.
Walked run_walk(std::uint32_t parts, std::uint32_t threads) {
    Walked r;
    Network net({.seed = 7, .partitions = parts, .threads = threads});
    auto mac = add_scripted(net, "mac", &r.log);
    auto trx = add_scripted(net, "trx");
    auto med = add_scripted(net, "medium");
    trx->take_packets = false;
    med->take_packets = false;
    std::vector<Station> st;
    std::vector<ObjId> buses;
    for (std::uint32_t s = 0; s < 2; ++s) {
        const kernel::PartitionId part = parts > 1 ? s : 0;
        const ObjId mnode = *net.add_node("coax" + std::to_string(s), part);
        ModuleAttrs ma;
        ma.process_model = "medium";
        const ObjId medium = *net.add_module(mnode, "medium", ModuleKind::Processor, ma);
        const ObjId bus = *net.add_bus("bus" + std::to_string(s), carried_by(medium));
        buses.push_back(bus);
        for (int i = 0; i < 3; ++i) {
            Station x = add_station(net, "s" + std::to_string(s) + std::to_string(i), part);
            (void)*net.add_stream(x.tx, medium, StreamAttrs{.src_index = 0, .dest_index = i});
            (void)*net.add_stream(medium, x.rx, StreamAttrs{.src_index = i, .dest_index = 0});
            x.tap = *net.add_tap("tap" + std::to_string(s) + std::to_string(i), bus, TapEnds{x.tx, x.rx});
            st.push_back(x);
        }
    }
    trx->on_intrpt = [](Process&, const Interrupt& in) {
        if (in.type != IntrptType::Stream) return;
        if (auto pk = op_pk_get(in.strm)) (void)op_pk_send(std::move(*pk), 0);
    };
    med->on_intrpt = [](Process&, const Interrupt& in) {
        if (in.type != IntrptType::Stream) return;
        auto pk = op_pk_get(in.strm);
        if (!pk) return;
        for (int i = 0; i < 3; ++i)
            if (i != in.strm)
                if (auto copy = op_pk_copy(*pk)) (void)op_pk_send_delayed(std::move(*copy), i, 1e-6 * (1 + i));
        (void)op_pk_destroy(*pk);
    };
    r.walks.resize(st.size());
    mac->on_init = [&](Process& p) {
        const ObjId self = p.module().objid();
        std::size_t k = 0;
        while (st[k].mac != self) ++k;
        std::vector<ObjId>& w = r.walks[k];
        const ObjId tx = *op_topo_assoc(self, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_BUTX, 0);
        const ObjId comp = *op_ima_obj_attr_get_objid(tx, "channel");
        w = {tx, *op_topo_child(comp, OPC_OBJTYPE_BUTXCH, 0),
             *op_topo_assoc(tx, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_LKTAP, 0),
             *op_topo_assoc(tx, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_LKBUS, 0),
             static_cast<ObjId>(*op_topo_assoc_count(tx, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_STRM)),
             static_cast<ObjId>(*op_topo_child_count(*op_topo_parent(self), OPC_OBJTYPE_BUTX))};
        auto pk = op_pk_create(800 + 8 * static_cast<std::uint64_t>(k));
        if (pk) (void)op_pk_send(std::move(*pk), 0);
    };
    (void)net.run_until(sec(1));
    r.errors = net.errors().size();
    canonicalise(r.log);
    for (std::size_t k = 0; k < st.size(); ++k) {
        r.walks[k].push_back(st[k].tap);
        r.walks[k].push_back(buses[k / 3]);
    }
    return r;
}

}  // namespace

TEST_CASE("K88 a model's walk to its bus, and the bus's carriage, across partitions and threads",
          "[bus][determinism]") {
    const Walked base = run_walk(1, 1);
    REQUIRE(base.errors == 0);
    REQUIRE(base.walks.size() == 6);
    for (const auto& w : base.walks) {
        REQUIRE(w.size() == 8);
        CHECK(w[2] == w[6]);  // the tap the walk found is the station's own
        CHECK(w[3] == w[7]);  // and the bus is its segment's
        CHECK(w[4] == 0);     // the stream to the medium is the bus's carrier, not an association
        CHECK(w[5] == 1);
    }
    // Each MAC hears the two other stations of its own bus and nothing of the other bus.
    std::size_t deliveries = 0;
    for (const Event& e : base.log)
        if (e.type == IntrptType::Stream) ++deliveries;
    CHECK(deliveries == 12);
    for (auto [parts, threads] : {std::pair{2u, 1u}, std::pair{2u, 2u}, std::pair{2u, 4u}, std::pair{2u, 8u}}) {
        const Walked r = run_walk(parts, threads);
        INFO("partitions " << parts << " threads " << threads);
        CHECK(r.errors == base.errors);
        CHECK(r.walks == base.walks);
        REQUIRE(r.log.size() == base.log.size());
        bool same = true;
        for (std::size_t i = 0; i < r.log.size(); ++i)
            same = same && r.log[i].module == base.log[i].module && r.log[i].type == base.log[i].type &&
                   r.log[i].time == base.log[i].time && r.log[i].pk_bits == base.log[i].pk_bits;
        CHECK(same);
    }
}

TEST_CASE("K88 op_ima_obj_command reaches the transceiver whose model declares the command", "[bus]") {
    Network net({.seed = 1});
    std::vector<Event> log;
    Tally tally;
    auto mac = add_scripted(net, "mac");
    add_scripted(net, "plain", &log);
    // A transceiver model that takes `abort` as remote interrupt 103 (FsmDef::commands).
    auto aborting = std::make_shared<Hooks>();
    aborting->log = &log;
    aborting->commands = {{"abort", 103}};
    (void)net.models().add("aborting", [aborting] { return std::make_unique<Scripted>(aborting); });
    const ObjId node = *net.add_node("n");
    ModuleAttrs a;
    a.process_model = "mac";
    const ObjId mac_id = *net.add_module(node, "mac", ModuleKind::Queue, a);
    a.process_model = "aborting";
    const ObjId tx = *net.add_module(node, "bus_tx0", ModuleKind::BuTx, a);
    a.process_model = "plain";
    const ObjId tx1 = *net.add_module(node, "bus_tx1", ModuleKind::BuTx, a);
    const ObjId ch = net.object(std::get<ObjId>(*net.attr(tx, "channel"))).children[0];
    const ObjId ch1 = net.object(std::get<ObjId>(*net.attr(tx1, "channel"))).children[0];
    CHECK(net.command(ch, "abort") == std::pair{tx, 103});
    CHECK(net.command(tx, "abort") == std::pair{tx, 103});
    CHECK(net.command(ch, "pause") == std::nullopt);
    CHECK(net.command(ch1, "abort") == std::nullopt);
    CHECK(net.command(mac_id, "abort") == std::nullopt);

    // ethcoax/eth_mac_v2.pr.c:1387 (generated): op_ima_obj_command (tx_channel_objid, "abort").
    mac->on_init = [](Process&) { (void)op_intrpt_schedule_self(SimTime::from_us(5), 0); };
    mac->on_intrpt = [&](Process&, const Interrupt& in) {
        if (in.type != IntrptType::Self) return;
        tally.expect(op_ima_obj_command(ch, "abort").has_value());
        tally.expect(op_ima_obj_command(ch, "pause").error() == KpError::NotFound);
        tally.expect(op_ima_obj_command(ch1, "abort").error() == KpError::NotFound);
    };
    REQUIRE(net.run_until(sec(1)).has_value());
    CHECK(tally.fails() == 0);
    std::vector<const Event*> remote;
    for (const Event& e : log)
        if (e.type == IntrptType::Remote) remote.push_back(&e);
    REQUIRE(remote.size() == 1);
    CHECK(remote[0]->module == "n.bus_tx0");
    CHECK(remote[0]->code == 103);
    CHECK(remote[0]->time == SimTime::from_us(5));  // forced: within the caller's own event
}
