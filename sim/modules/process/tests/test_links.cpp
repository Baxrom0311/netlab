// Finding K43: point transmitters and receivers, their channels, and the simplex and duplex
// point-to-point links that join them, as objects -- and what op_topo_assoc, op_topo_child and the
// reference's op_topo_connect answer between them. Every association asserted here names the
// reference call site it was read from, in the numbering of the extraction at ~/opnet_std/std/
// (our verbatim copies under refport/ref/src carry a header and run four lines later);
// sim/docs/process.md 8.1 has the table.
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
    ObjId to_tx = kInvalidObjId, from_rx = kInvalidObjId;
};

// A queue `mac` feeding a point transmitter and fed by a point receiver, which is the shape of
// every point-to-point port in the reference's node models.
Station add_station(Network& net, const std::string& name, const std::string& mac_model, const std::string& trx_model,
                    kernel::PartitionId part = 0) {
    Station s;
    s.node = *net.add_node(name, part);
    ModuleAttrs a;
    a.process_model = mac_model;
    s.mac = *net.add_module(s.node, "mac", ModuleKind::Queue, a);
    a.process_model = trx_model;
    s.tx = *net.add_module(s.node, "pt_0", ModuleKind::PtTx, a);
    s.rx = *net.add_module(s.node, "pr_0", ModuleKind::PtRx, a);
    s.to_tx = *net.add_stream(s.mac, s.tx, StreamAttrs{.src_index = 0, .dest_index = 0});
    s.from_rx = *net.add_stream(s.rx, s.mac, StreamAttrs{.src_index = 1, .dest_index = 0});
    return s;
}

using V = std::vector<ObjId>;

}  // namespace

TEST_CASE("K43 a point transceiver is its own object type with channel children", "[links]") {
    Network net({.seed = 1});
    add_scripted(net, "m");
    const ObjId node = *net.add_node("n");
    ModuleAttrs a;
    a.process_model = "m";
    a.channels = 3;
    const ObjId tx = *net.add_module(node, "pt_0", ModuleKind::PtTx, a);
    a.channels = 1;
    const ObjId rx = *net.add_module(node, "pr_0", ModuleKind::PtRx, a);

    CHECK(net.object(tx).type == ObjType::PtTx);
    CHECK(net.object(rx).type == ObjType::PtRx);
    CHECK(net.object(tx).parent == node);
    CHECK(net.module(tx) != nullptr);  // still a module that runs a process
    CHECK(net.find_child(node, ObjType::PtTx, "pt_0") == tx);
    CHECK(net.find_child(node, ObjType::Processor, "pt_0") == std::nullopt);

    // tx --"channel"--> compound --children--> channels, and back up by parent twice:
    // utilities/oms/oms_pipeline.ex.c:180-182.
    const auto comp_attr = net.attr(tx, "channel");
    REQUIRE(comp_attr.has_value());
    const ObjId comp = std::get<ObjId>(*comp_attr);
    CHECK(net.object(comp).parent == tx);
    REQUIRE(net.object(comp).children.size() == 3);
    for (ObjId ch : net.object(comp).children) {
        CHECK(net.object(ch).type == ObjType::PtTxCh);
        CHECK(net.object(ch).parent == comp);
    }
    const ObjId rcomp = std::get<ObjId>(*net.attr(rx, "channel"));
    REQUIRE(net.object(rcomp).children.size() == 1);
    CHECK(net.object(net.object(rcomp).children[0]).type == ObjType::PtRxCh);
    CHECK(std::get<std::int64_t>(*net.attr(tx, "channel count")) == 3);  // atm/ams_atm_sw_v3.pr.c:1184

    // `data rate` is channel 0's and the module's at once, whichever is written.
    const ObjId ch0 = net.object(comp).children[0];
    const ObjId ch1 = net.object(comp).children[1];
    CHECK(!net.attr(ch0, "data rate").has_value());  // the scripted model declares none
    net.set_attr(tx, "data rate", AttrValue{1.6e7});
    CHECK(std::get<double>(*net.attr(ch0, "data rate")) == 1.6e7);
    CHECK(!net.attr(ch1, "data rate").has_value());
    net.set_attr(ch0, "data rate", AttrValue{4e6});
    CHECK(std::get<double>(*net.attr(tx, "data rate")) == 4e6);
    net.set_attr(ch1, "data rate", AttrValue{1.0});  // not channel 0: the module's is untouched
    CHECK(std::get<double>(*net.attr(tx, "data rate")) == 4e6);

    // A second module of the same name is refused whatever its kind.
    CHECK(net.add_module(node, "pt_0", ModuleKind::Processor, a).error() == KpError::Duplicate);
    a.channels = 0;
    CHECK(net.add_module(node, "pt_1", ModuleKind::PtTx, a).error() == KpError::InvalidArgument);
}

TEST_CASE("K43 a duplex link's associations, each as a reference call site reads it", "[links]") {
    Network net({.seed = 1});
    auto mac = add_scripted(net, "mac");
    add_scripted(net, "trx");
    const Station a = add_station(net, "a", "mac", "trx");
    const Station b = add_station(net, "b", "mac", "trx");
    const Station c = add_station(net, "c", "mac", "trx");  // no link: the unconnected control
    LinkAttrs la;
    la.data_rate = 1.6e7;
    la.delay = SimTime::from_us(5);
    const ObjId lk = *net.add_link("a_b", LinkEnds{a.tx, a.rx, b.tx, b.rx}, la);

    CHECK(net.object(lk).type == ObjType::LinkDuplex);
    CHECK(net.object(lk).parent == 0);
    CHECK(net.link_of(a.tx) == lk);
    CHECK(net.link_of(b.rx) == lk);
    CHECK(net.link_of(c.tx) == std::nullopt);

    const auto in = TopoAssoc::In, out = TopoAssoc::Out, thru = TopoAssoc::Through;
    // tr/tr_mac_op_v2.pr.c:3074 and :3077 -- the MAC finds its transmitter, the transmitter its link.
    CHECK(net.associations(a.mac, out, ObjType::PtTx) == V{a.tx});
    CHECK(net.associations(a.tx, out, ObjType::MetaLink) == V{lk});
    CHECK(net.associations(a.tx, out, ObjType::LinkDuplex) == V{lk});  // ethernet/ethernet_mac_v2.pr.c:503
    CHECK(net.associations(a.tx, out, ObjType::LinkSimplex).empty());
    CHECK(net.associations(c.mac, out, ObjType::PtTx) == V{c.tx});
    CHECK(net.associations(c.tx, out, ObjType::MetaLink).empty());     // :3082, the unconnected branch
    // bridges/bridge_gw.ex.c:156-164 -- the module finds its receivers, a receiver its link by IN.
    CHECK(net.associations(a.mac, in, ObjType::PtRx) == V{a.rx});
    CHECK(net.associations(a.rx, in, ObjType::MetaLink) == V{lk});
    CHECK(net.associations(a.rx, out, ObjType::MetaLink).empty());
    CHECK(net.associations(a.tx, in, ObjType::MetaLink).empty());
    // fc/fc_supp.ex.c:2350-2357 -- transmitter to the FAR receiver, receiver to its MAC.
    CHECK(net.associations(a.tx, out, ObjType::PtRx) == V{b.rx});
    CHECK(net.associations(b.tx, out, ObjType::MetaRecv) == V{a.rx});
    CHECK(net.associations(b.rx, out, ObjType::MetaQps) == V{b.mac});
    CHECK(net.associations(b.rx, out, ObjType::Queue) == V{b.mac});    // tr_mac_op_v2.pr.c:1637
    CHECK(net.associations(b.rx, out, ObjType::Processor).empty());    // :1632
    CHECK(net.associations(b.rx, out, ObjType::MetaModule) == V{b.mac});  // ethernet_mac_v2.pr.c:3319
    CHECK(net.associations(a.tx, in, ObjType::MetaModule) == V{a.mac});   // oms_pipeline.ex.c:183
    // utilities/oms/oms_tan.ex.c:108-135 -- link to its receivers (two on a duplex link), receiver
    // to its output stream, the stream to the module at its end.
    CHECK(net.associations(lk, out, ObjType::PtRx) == V{a.rx, b.rx});
    CHECK(net.associations(lk, out, ObjType::MetaRecv) == V{a.rx, b.rx});  // atm/ams_atm_sw_v3.pr.c:923
    CHECK(net.associations(b.rx, out, ObjType::Stream) == V{b.from_rx});
    CHECK(net.associations(b.from_rx, out, ObjType::MetaModule) == V{b.mac});
    CHECK(net.associations(b.from_rx, in, ObjType::MetaModule) == V{b.rx});  // atm/ams_support_v2.ex.c:243
    // oms_tan.ex.c:190 -- a STREAM's far end, asked for as a transmitter.
    CHECK(net.associations(a.to_tx, out, ObjType::PtTx) == V{a.tx});
    // tr_mac_op_v2.pr.c:1684-1686 and frelay/frms_frad_mgr_v2.pr.c:465 -- link to its transmitters.
    CHECK(net.associations(lk, in, ObjType::PtTx) == V{a.tx, b.tx});
    CHECK(net.associations(lk, in, ObjType::MetaXmit) == V{a.tx, b.tx});
    // tr_mac_op_v2.pr.c:2493-2498 ("two possible outbound associations for duplex links"),
    // ethernet/ethernet_notif_log_support.ex.c:775-776 (IN) and rsvp/rsvp.pr.c:4805-4806 (THROUGH).
    CHECK(net.associations(lk, out, ObjType::Node) == V{a.node, b.node});
    CHECK(net.associations(lk, in, ObjType::Node) == V{a.node, b.node});
    CHECK(net.associations(lk, thru, ObjType::Node) == V{a.node, b.node});
    // isis/isis_gw.ex.c:141 and fc/fc_supp.ex.c:63, :80 -- a node's links.
    CHECK(net.associations(a.node, out, ObjType::LinkDuplex) == V{lk});
    CHECK(net.associations(b.node, in, ObjType::MetaLink) == V{lk});
    CHECK(net.associations(c.node, out, ObjType::MetaLink).empty());
    // tr_mac_op_v2.pr.c:1617, :1785-1791 -- the reference's op_topo_connect between two NODES.
    CHECK(net.connections(a.node, b.node, ObjType::MetaLink) == V{lk});
    CHECK(net.connections(b.node, a.node, ObjType::MetaLink) == V{lk});
    CHECK(net.connections(a.node, c.node, ObjType::MetaLink).empty());
    // and between two modules, which is what it answered before (finding K26).
    CHECK(net.connections(a.mac, a.tx, ObjType::Stream) == V{a.to_tx});
    CHECK(net.connections(a.tx, a.mac, ObjType::Stream).empty());

    // The link's own carrier is not a stream of either transceiver: the reference's transmitter
    // has no output stream and its receiver no input stream.
    REQUIRE(net.link(lk) != nullptr);
    CHECK(net.link(lk)->carrier_ab != kInvalidObjId);
    CHECK(net.object(net.link(lk)->carrier_ab).parent == lk);
    CHECK(net.associations(a.tx, out, ObjType::Stream).empty());
    CHECK(net.associations(a.tx, in, ObjType::Stream) == V{a.to_tx});  // frms_frad_mgr_v2.pr.c:484
    CHECK(net.associations(b.rx, in, ObjType::Stream).empty());
    // The far receiver IS an out-association of the transmitter (fc_supp.ex.c:2350 again), so a
    // caller asking for modules gets it, and nothing else.
    CHECK(net.associations(a.tx, out, ObjType::MetaModule) == V{b.rx});

    // The attributes the reference's models read off a link, by its own names.
    CHECK(std::get<std::string>(*net.attr(lk, "name")) == "a_b");
    CHECK(std::get<double>(*net.attr(lk, "data rate")) == 1.6e7);
    CHECK(std::get<std::int64_t>(*net.attr(lk, "condition")) == 1);
    CHECK(std::get<double>(*net.attr(lk, "delay")) == SimTime::from_us(5).seconds());
    CHECK(std::get<std::int64_t>(*net.attr(lk, "channel count")) == 1);
    CHECK(std::get<std::string>(*net.attr(lk, "transmitter a")) == "a.pt_0");
    CHECK(std::get<std::string>(*net.attr(lk, "receiver a")) == "a.pr_0");
    CHECK(std::get<std::string>(*net.attr(lk, "transmitter b")) == "b.pt_0");  // ams_atm_signaling.pr.c:412
    CHECK(std::get<std::string>(*net.attr(lk, "receiver b")) == "b.pr_0");
    CHECK(!net.attr(lk, "packet formats").has_value());  // not stated, so not answered

    // The same walk through the KP layer, from inside a process: oms_tan_destination_info_obtain's
    // whole chain (oms_tan.ex.c:169-197, then :108-134), meta types included.
    struct Seen {
        ObjId tx = kInvalidObjId, link = kInvalidObjId, rx = kInvalidObjId, dest = kInvalidObjId;
        ObjId ch = kInvalidObjId, node_link = kInvalidObjId, obj_link = kInvalidObjId;
        int links = -1, dup = -1, chans = -1, all_links = -1, nodes = -1, modules_in_node = -1;
        bool type_ok = false;
    };
    std::vector<Seen> seen(3);
    mac->on_init = [&](Process& p) {
        const ObjId self = p.module().objid();
        Seen& s = seen[self == a.mac ? 0 : self == b.mac ? 1 : 2];
        const ObjId strm = *op_topo_assoc(self, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_STRM, 0);
        s.tx = op_topo_assoc(strm, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTTX, 0).value_or(kInvalidObjId);
        s.links = *op_topo_assoc_count(s.tx, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_LINK);
        s.dup = *op_topo_assoc_count(s.tx, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_LKDUP);
        s.type_ok = *op_id_to_type(s.tx) == OPC_OBJTYPE_PTTX;
        const ObjId comp = *op_ima_obj_attr_get_objid(s.tx, "channel");
        s.chans = *op_topo_child_count(comp, OPC_OBJTYPE_PTTXCH);
        s.ch = *op_topo_child(comp, OPC_OBJTYPE_PTTXCH, 0);
        s.all_links = *op_topo_object_count(OPC_OBJMTYPE_LINK);
        s.nodes = *op_topo_object_count(OPC_OBJMTYPE_NODE);
        s.modules_in_node = *op_topo_child_count(*op_topo_parent(self), OPC_OBJMTYPE_MODULE);
        if (s.links == 0) return;
        s.link = *op_topo_assoc(s.tx, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_LINK, 0);
        s.rx = *op_topo_assoc(s.link, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTRX, 0);
        if (*op_topo_parent(s.rx) == *op_topo_parent(self))
            s.rx = *op_topo_assoc(s.link, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTRX, 1);
        const ObjId dstrm = *op_topo_assoc(s.rx, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_STRM, 0);
        s.dest = *op_topo_assoc(dstrm, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_MODULE, 0);
        s.obj_link = *op_topo_object(OPC_OBJTYPE_LKDUP, 0);
        const ObjId far_node = *op_topo_parent(s.dest);
        auto between = topo_connecting(*op_topo_parent(self), far_node, OPC_OBJMTYPE_LINK);
        s.node_link = between && between->size() == 1 ? between->front() : kInvalidObjId;
    };
    REQUIRE(net.run_until(sec(1)));
    CHECK(net.errors().empty());
    CHECK(seen[0].tx == a.tx);
    CHECK(seen[0].links == 1);
    CHECK(seen[0].dup == 1);
    CHECK(seen[0].type_ok);
    CHECK(seen[0].chans == 1);
    CHECK(net.object(seen[0].ch).type == ObjType::PtTxCh);
    CHECK(seen[0].link == lk);
    CHECK(seen[0].rx == b.rx);
    CHECK(seen[0].dest == b.mac);
    CHECK(seen[0].obj_link == lk);
    CHECK(seen[0].node_link == lk);
    CHECK(seen[0].all_links == 1);
    CHECK(seen[0].nodes == 3);
    CHECK(seen[0].modules_in_node == 3);
    CHECK(seen[1].rx == a.rx);
    CHECK(seen[1].dest == a.mac);
    // The unconnected station finds its transmitter and counts no link from it.
    CHECK(seen[2].tx == c.tx);
    CHECK(seen[2].links == 0);
    CHECK(seen[2].link == kInvalidObjId);
}

TEST_CASE("K43 a simplex link runs one way, and its associations say which", "[links]") {
    Network net({.seed = 1});
    add_scripted(net, "mac");
    add_scripted(net, "trx");
    const Station a = add_station(net, "a", "mac", "trx");
    const Station b = add_station(net, "b", "mac", "trx");
    const ObjId ab = *net.add_link("ab", LinkEnds{.tx_a = a.tx, .rx_b = b.rx});
    const auto in = TopoAssoc::In, out = TopoAssoc::Out;

    CHECK(net.object(ab).type == ObjType::LinkSimplex);
    CHECK(net.associations(a.tx, out, ObjType::LinkSimplex) == V{ab});  // frelay/frms_topo_support.ex.c:310
    CHECK(net.associations(a.tx, out, ObjType::LinkDuplex).empty());
    CHECK(net.associations(ab, in, ObjType::PtTx) == V{a.tx});
    CHECK(net.associations(ab, out, ObjType::PtRx) == V{b.rx});
    CHECK(net.associations(ab, out, ObjType::Node) == V{b.node});
    CHECK(net.associations(ab, in, ObjType::Node) == V{a.node});
    CHECK(net.associations(ab, TopoAssoc::Through, ObjType::Node) == V{a.node, b.node});
    CHECK(net.associations(a.node, out, ObjType::LinkSimplex) == V{ab});  // atm/ams_atm_sw_v3.pr.c:1116
    CHECK(net.associations(a.node, in, ObjType::MetaLink).empty());
    CHECK(net.associations(b.node, in, ObjType::MetaLink) == V{ab});
    CHECK(net.associations(b.node, out, ObjType::MetaLink).empty());
    // tr_mac_op_v2.pr.c:1785-1791 asks one direction and then the other for exactly this reason.
    CHECK(net.connections(a.node, b.node, ObjType::MetaLink) == V{ab});
    CHECK(net.connections(b.node, a.node, ObjType::MetaLink).empty());
    CHECK(net.attr(ab, "transmitter b") == std::nullopt);
    CHECK(net.attr(ab, "data rate") == std::nullopt);  // not stated

    // The return direction is its own link, and the two together join the nodes both ways.
    const ObjId ba = *net.add_link("ba", LinkEnds{.tx_a = b.tx, .rx_b = a.rx});
    CHECK(net.connections(b.node, a.node, ObjType::MetaLink) == V{ba});
    CHECK(net.associations(a.node, TopoAssoc::Through, ObjType::MetaLink) == V{ab, ba});
    CHECK(net.objects_of(ObjType::MetaLink) == V{ab, ba});
}

TEST_CASE("K43 what add_link refuses, and that a refusal leaves nothing behind", "[links]") {
    Network net({.seed = 1, .partitions = 2});
    add_scripted(net, "mac");
    add_scripted(net, "trx");
    const Station a = add_station(net, "a", "mac", "trx", 0);
    const Station b = add_station(net, "b", "mac", "trx", 1);
    const Station c = add_station(net, "c", "mac", "trx", 0);
    const std::size_t before = net.object_count();
    LinkAttrs la;
    la.delay = SimTime::from_us(1);

    CHECK(net.add_link("", LinkEnds{a.tx, a.rx, b.tx, b.rx}, la).error() == KpError::InvalidArgument);
    // A module that is not a point transmitter / receiver is not a link end.
    CHECK(net.add_link("x", LinkEnds{a.mac, a.rx, b.tx, b.rx}, la).error() == KpError::InvalidObject);
    CHECK(net.add_link("x", LinkEnds{a.rx, a.tx, b.tx, b.rx}, la).error() == KpError::InvalidObject);
    CHECK(net.add_link("x", LinkEnds{.tx_a = a.tx}, la).error() == KpError::InvalidObject);
    // A duplex link's two ends are two nodes: a's transmitter with c's receiver is not one end.
    CHECK(net.add_link("x", LinkEnds{a.tx, c.rx, b.tx, b.rx}, la).error() == KpError::InvalidArgument);
    // Across partitions the carrier needs a delay, exactly as a stream does.
    CHECK(net.add_link("x", LinkEnds{a.tx, a.rx, b.tx, b.rx}, LinkAttrs{}).error() == KpError::CrossPartition);
    CHECK(net.object_count() == before);
    CHECK(net.objects_of(ObjType::MetaLink).empty());

    const ObjId lk = *net.add_link("x", LinkEnds{a.tx, a.rx, b.tx, b.rx}, la);
    // One link per transceiver, one name per link.
    CHECK(net.add_link("y", LinkEnds{.tx_a = a.tx, .rx_b = c.rx}, la).error() == KpError::Duplicate);
    CHECK(net.add_link("x", LinkEnds{.tx_a = c.tx, .rx_b = c.rx}, la).error() == KpError::Duplicate);
    CHECK(net.objects_of(ObjType::MetaLink) == V{lk});
    // Without a carrier a zero delay is no obstacle, and no stream is made.
    LinkAttrs dry;
    dry.carry = false;
    const std::size_t n = net.object_count();
    const ObjId own = *net.add_link("loop", LinkEnds{.tx_a = c.tx, .rx_b = c.rx}, dry);
    CHECK(net.object_count() == n + 1);
    CHECK(net.link(own)->carrier_ab == kInvalidObjId);
}

namespace {

struct Carried {
    std::vector<Event> log;
    std::vector<std::vector<ObjId>> walks;  // what each MAC's begsim walk answered, by station
    std::size_t errors = 0;
};

// Two stations in two nodes joined by a duplex link; each MAC sends a packet at begsim and every
// transceiver passes what it gets to its output 0. Records every delivery and every association
// answer a MAC reads from inside its own invocation.
Carried run_carried(std::uint32_t parts, std::uint32_t threads) {
    Carried r;
    Network net({.seed = 7, .partitions = parts, .threads = threads});
    auto mac = add_scripted(net, "mac", &r.log);
    auto trx = add_scripted(net, "trx");
    trx->take_packets = false;
    const Station a = add_station(net, "a", "mac", "trx", 0);
    const Station b = add_station(net, "b", "mac", "trx", parts > 1 ? 1 : 0);
    // The receiver hands what the link delivers (its input 0) to the MAC on its output 1.
    trx->on_intrpt = [&net](Process& p, const Interrupt& in) {
        if (in.type != IntrptType::Stream) return;
        const bool is_rx = net.object(p.module().objid()).type == ObjType::PtRx;
        if (auto pk = op_pk_get(in.strm)) (void)op_pk_send(std::move(*pk), is_rx ? 1 : 0);
    };
    LinkAttrs la;
    la.data_rate = 1e6;
    la.delay = SimTime::from_us(250);
    (void)*net.add_link("a_b", LinkEnds{a.tx, a.rx, b.tx, b.rx}, la);
    r.walks.resize(2);
    mac->on_init = [&, a_mac = a.mac](Process& p) {
        const ObjId self = p.module().objid();
        std::vector<ObjId>& w = r.walks[self == a_mac ? 0 : 1];
        const ObjId tx = *op_topo_assoc(self, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTTX, 0);
        const ObjId lk = *op_topo_assoc(tx, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_LINK, 0);
        w = {tx, lk};
        for (int i = 0; i < 2; ++i) {
            w.push_back(*op_topo_assoc(lk, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTRX, i));
            w.push_back(*op_topo_assoc(lk, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_PTTX, i));
            w.push_back(*op_topo_assoc(lk, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_NDFIX, i));
        }
        w.push_back(*op_topo_assoc(tx, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTRX, 0));
        auto pk = op_pk_create(self == a_mac ? 800 : 1600);
        if (pk) (void)op_pk_send(std::move(*pk), 0);
    };
    (void)net.run_until(sec(1));
    r.errors = net.errors().size();
    canonicalise(r.log);
    return r;
}

bool same(const Carried& x, const Carried& y) {
    if (x.walks != y.walks || x.errors != y.errors || x.log.size() != y.log.size()) return false;
    for (std::size_t i = 0; i < x.log.size(); ++i) {
        const Event& p = x.log[i];
        const Event& q = y.log[i];
        if (p.module != q.module || p.type != q.type || p.strm != q.strm || p.time != q.time ||
            p.pk_bits != q.pk_bits || p.source != q.source)
            return false;
    }
    return true;
}

}  // namespace

TEST_CASE("K43 a link carries a packet from a transmitter to the far receiver after its delay", "[links]") {
    const Carried r = run_carried(1, 1);
    REQUIRE(r.errors == 0);
    // One delivery per MAC: the other station's packet, on the stream from its own receiver, at
    // the link's propagation delay and not before.
    std::vector<const Event*> got;
    for (const Event& e : r.log)
        if (e.type == IntrptType::Stream) got.push_back(&e);
    REQUIRE(got.size() == 2);
    CHECK(got[0]->module == "a.mac");
    CHECK(got[0]->pk_bits == 1600);
    CHECK(got[0]->time == SimTime::from_us(250));
    CHECK(got[1]->module == "b.mac");
    CHECK(got[1]->pk_bits == 800);
    CHECK(got[1]->time == SimTime::from_us(250));
    // Each MAC's walk found its own transmitter, the one link, and the far receiver.
    REQUIRE(r.walks[0].size() == 9);
    CHECK(r.walks[0][1] == r.walks[1][1]);
    CHECK(r.walks[0][0] != r.walks[1][0]);
    CHECK(r.walks[0][8] != r.walks[1][8]);
}

TEST_CASE("K43 link associations and carriage are identical across partitions and threads",
          "[links][determinism]") {
    const Carried base = run_carried(1, 1);
    REQUIRE(base.errors == 0);
    REQUIRE(base.log.size() >= 2);
    for (auto [parts, threads] : {std::pair{2u, 1u}, std::pair{2u, 2u}, std::pair{2u, 4u}, std::pair{2u, 8u}}) {
        const Carried r = run_carried(parts, threads);
        INFO("partitions " << parts << " threads " << threads);
        CHECK(same(base, r));
    }
}

// THE MEASURED ANSWERS (finding K43, 2026-12-22). The probe
// ~/netlab-oracles/opnet/ema/src/NLTRmk.em.c, mode 0, was run in the reference: six nodes of one
// model (processor `pa`, queue `q`, a point transmitter and a point receiver; TWO streams pa -> q
// and one back), duplex link l0 with a = n0, duplex link l1 with a = n3 and b = n2 -- its `a' end
// is the node created LATER -- and a simplex link n4 -> n5. Its output is
// ~/netlab-oracles/opnet/ema/refroot/tr-k43-k72/q-mode0.txt; every assertion below is one line of
// it, rebuilt here with the same shape. Three of them were choices of ours until the measurement,
// and two of the three were wrong: a link's ends come in object-id order and not `a' first, and a
// receiver's IN associations include the transmitter at the far end.
TEST_CASE("K43 the association answers measured on the reference", "[links][k43]") {
    Network net({.seed = 1});
    add_scripted(net, "mac");
    add_scripted(net, "trx");
    struct N {
        ObjId node, pa, q, tx, rx;
    };
    std::vector<N> n;
    for (int i = 0; i < 6; ++i) {
        N x{};
        x.node = *net.add_node("n" + std::to_string(i));
        ModuleAttrs a;
        a.process_model = "mac";
        x.pa = *net.add_module(x.node, "pa", ModuleKind::Processor, a);
        x.q = *net.add_module(x.node, "q", ModuleKind::Queue, a);
        a.process_model = "trx";
        x.rx = *net.add_module(x.node, "pt_rx", ModuleKind::PtRx, a);
        x.tx = *net.add_module(x.node, "pt_tx", ModuleKind::PtTx, a);
        REQUIRE(net.add_stream(x.pa, x.q, StreamAttrs{.src_index = 0, .dest_index = 0}).has_value());
        REQUIRE(net.add_stream(x.pa, x.q, StreamAttrs{.src_index = 1, .dest_index = 1}).has_value());
        REQUIRE(net.add_stream(x.q, x.pa, StreamAttrs{.src_index = 0, .dest_index = 0}).has_value());
        REQUIRE(net.add_stream(x.q, x.tx, StreamAttrs{.src_index = 1, .dest_index = 0}).has_value());
        REQUIRE(net.add_stream(x.rx, x.q, StreamAttrs{.src_index = 0, .dest_index = 2}).has_value());
        n.push_back(x);
    }
    const ObjId l0 = *net.add_link("l0", LinkEnds{n[0].tx, n[0].rx, n[1].tx, n[1].rx});
    const ObjId l1 = *net.add_link("l1", LinkEnds{n[3].tx, n[3].rx, n[2].tx, n[2].rx});  // a = n3
    const ObjId l2 = *net.add_link("l2", LinkEnds{.tx_a = n[4].tx, .rx_b = n[5].rx});
    const auto in = TopoAssoc::In, out = TopoAssoc::Out;

    // "link(10:net.l1) dir=IN type=PTTX count=2 : [0]=48:n2.pt_tx [1]=63:n3.pt_tx": object-id order,
    // and n2 is the `b' end.
    CHECK(net.associations(l1, in, ObjType::PtTx) == V{n[2].tx, n[3].tx});
    CHECK(net.associations(l1, in, ObjType::MetaXmit) == V{n[2].tx, n[3].tx});
    CHECK(net.associations(l1, out, ObjType::PtRx) == V{n[2].rx, n[3].rx});
    CHECK(net.associations(l1, out, ObjType::MetaRecv) == V{n[2].rx, n[3].rx});
    CHECK(net.associations(l1, in, ObjType::Node) == V{n[2].node, n[3].node});
    CHECK(net.associations(l1, out, ObjType::MetaNode) == V{n[2].node, n[3].node});
    CHECK(net.associations(l0, in, ObjType::PtTx) == V{n[0].tx, n[1].tx});
    CHECK(net.associations(l1, in, ObjType::PtRx).empty());   // "dir=IN type=PTRX count=0"
    CHECK(net.associations(l1, out, ObjType::PtTx).empty());  // "dir=OUT type=PTTX count=0"
    // the simplex link: "dir=IN type=NDFIX count=1 : [0]=6:net.n4", "dir=OUT ... [0]=7:net.n5"
    CHECK(net.associations(l2, in, ObjType::Node) == V{n[4].node});
    CHECK(net.associations(l2, out, ObjType::Node) == V{n[5].node});
    CHECK(net.associations(l2, in, ObjType::PtTx) == V{n[4].tx});
    CHECK(net.associations(l2, out, ObjType::PtRx) == V{n[5].rx});

    // "rx(15:n0.pt_rx) dir=IN type=PTTX count=1 : [0]=33:n1.pt_tx", and the same object for
    // MTYPE_XMIT and MTYPE_MODULE; the link for MTYPE_LINK.
    CHECK(net.associations(n[0].rx, in, ObjType::PtTx) == V{n[1].tx});
    CHECK(net.associations(n[0].rx, in, ObjType::MetaXmit) == V{n[1].tx});
    CHECK(net.associations(n[0].rx, in, ObjType::MetaModule) == V{n[1].tx});
    CHECK(net.associations(n[0].rx, in, ObjType::MetaLink) == V{l0});
    CHECK(net.associations(n[5].rx, in, ObjType::PtTx) == V{n[4].tx});  // across the simplex link
    CHECK(net.associations(n[4].rx, in, ObjType::PtTx).empty());        // no link feeds it
    // "tx(18:n0.pt_tx) dir=OUT type=MTYPE_MODULE count=1 : [0]=30:n1.pt_rx"
    CHECK(net.associations(n[0].tx, out, ObjType::MetaModule) == V{n[1].rx});
    CHECK(net.associations(n[0].tx, out, ObjType::MetaRecv) == V{n[1].rx});
    CHECK(net.associations(n[0].tx, out, ObjType::LinkDuplex) == V{l0});
    CHECK(net.associations(n[4].tx, out, ObjType::LinkSimplex) == V{l2});
    CHECK(net.associations(n[4].tx, out, ObjType::LinkDuplex).empty());

    // A NEIGHBOUR IS REPORTED ONCE: "pa(11:n0.pa) dir=OUT type=MTYPE_MODULE count=1 : [0]=12:n0.q"
    // with "dir=OUT type=STRM count=2".
    CHECK(net.associations(n[0].pa, out, ObjType::MetaModule) == V{n[0].q});
    CHECK(net.associations(n[0].pa, out, ObjType::Stream).size() == 2);
    CHECK(net.associations(n[0].pa, in, ObjType::Stream).size() == 1);
    CHECK(net.associations(n[0].q, in, ObjType::Stream).size() == 3);

    // WHAT THE META TYPES TAKE IN. MODULE: processors, queues AND transceivers --
    // "q(12:n0.q) dir=IN type=MTYPE_MODULE count=2 : [0]=11:n0.pa [1]=15:n0.pt_rx".
    CHECK(net.associations(n[0].q, in, ObjType::MetaModule) == V{n[0].pa, n[0].rx});
    CHECK(net.associations(n[0].q, out, ObjType::MetaModule) == V{n[0].pa, n[0].tx});
    // QPS: the processor and the queue, and no transceiver --
    // "q(12:n0.q) dir=IN type=MTYPE_QPS count=1 : [0]=11:n0.pa", "pa ... MTYPE_QPS count=1 : [0]=12:n0.q".
    CHECK(net.associations(n[0].q, in, ObjType::MetaQps) == V{n[0].pa});
    CHECK(net.associations(n[0].q, out, ObjType::MetaQps) == V{n[0].pa});
    CHECK(net.associations(n[0].pa, in, ObjType::MetaQps) == V{n[0].q});
    CHECK(net.associations(n[0].tx, in, ObjType::MetaQps) == V{n[0].q});
    CHECK(net.associations(n[0].rx, out, ObjType::MetaQps) == V{n[0].q});
    // a queue is a QUEUE and not a PROC, a processor the reverse
    CHECK(net.associations(n[0].pa, out, ObjType::Queue) == V{n[0].q});
    CHECK(net.associations(n[0].pa, out, ObjType::Processor).empty());
    CHECK(net.associations(n[0].q, in, ObjType::Processor) == V{n[0].pa});
    CHECK(net.associations(n[0].q, in, ObjType::Queue).empty());
    CHECK(net.associations(n[0].q, in, ObjType::MetaRecv) == V{n[0].rx});
    CHECK(net.associations(n[0].q, out, ObjType::MetaXmit) == V{n[0].tx});
}
