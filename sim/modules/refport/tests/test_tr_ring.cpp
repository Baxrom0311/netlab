// The reference's token-ring MAC on a network that HAS a transmitter, a receiver and a link
// (finding K43). PROVENANCE: ours; what is asserted is what ref/src/tr_mac_op_v2.pr.c does, cited
// by line: OUR COPY's lines, which run four later than the extraction's.
#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "netlab/process/kp.hpp"
#include "netlab/process/module.hpp"
#include "netlab/refport/ref_process.hpp"

extern "C" {
#include "opnet.h"
}

using namespace netlab;
using namespace netlab::process;

namespace {

// tr_support.h:36-42, restated for the reason test_tr_mac_op_v2.cpp gives.
enum MacOperMode : int { kShared = 0, kSwitched = 1, kConnectedToHub = 2, kNotConnected = 3 };

// A transceiver that passes what arrives on its input 0 to its output: output 0 for a
// transmitter (the link's carrier), `out` for a receiver (its stream to the MAC).
class Relay final : public Process {
public:
    const FsmDef& fsm() const override {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "test_relay";
            d.initial = "idle";
            d.states = {{"idle", false, "", "pass", "pass a packet on"}};
            d.transitions = {{"idle", "idle", "", "", "tr_0"}};
            return d;
        }();
        return def;
    }
    void bind(Binder& b) override { b.exec("pass", &Relay::pass); }

private:
    void pass() {
        const Interrupt& in = intrpt();
        if (in.type != IntrptType::Stream) return;
        if (auto pk = kp::op_pk_get(in.strm)) (void)kp::op_pk_send(std::move(*pk), 0);
    }
};

struct Station {
    ObjId node = kInvalidObjId, mac = kInvalidObjId, tx = kInvalidObjId, rx = kInvalidObjId, row = kInvalidObjId;
};

struct StationState {
    std::string state;
    int mode = -1;
    std::uint64_t invocations = 0, ends = 0;
    std::vector<std::string> driver_errors;
};

struct Ran {
    std::vector<StationState> st;
    std::vector<std::string> net_errors;
    std::vector<std::string> logs;
    std::string end_message;
    bool ended = false;
    double end_time = -1;
};

struct Cfg {
    int stations = 2;
    bool link = true;
    bool mac_parameters = true;
    int mode = kShared;
    std::string mac_model = "tr_mac_op_v2";
    std::uint32_t partitions = 1, threads = 1;
    double until = 1.0;
};

Station add_station(Network& net, const std::string& name, const Cfg& c, kernel::PartitionId part) {
    Station s;
    s.node = *net.add_node(name, part);
    ModuleAttrs a;
    a.process_model = c.mac_model;
    // A queue, because the reference tells a directly connected MAC from a hub port by asking the
    // far receiver for a QUEUE (ref/src/tr_mac_op_v2.pr.c:1636-1641).
    s.mac = *net.add_module(s.node, "mac", ModuleKind::Queue, a);
    a.process_model = "test_relay";
    s.tx = *net.add_module(s.node, "pt_0", ModuleKind::PtTx, a);
    s.rx = *net.add_module(s.node, "pr_0", ModuleKind::PtRx, a);
    net.set_attr(s.tx, "data rate", AttrValue{1.6e7});
    net.set_attr(s.rx, "data rate", AttrValue{1.6e7});
    // PHY_OUT_STRM and PHY_IN_STRM are both 0 (:91, :88).
    REQUIRE(net.add_stream(s.mac, s.tx, StreamAttrs{.src_index = 0, .dest_index = 0}).has_value());
    REQUIRE(net.add_stream(s.rx, s.mac, StreamAttrs{.src_index = 0, .dest_index = 0}).has_value());
    if (c.mac_parameters) {
        const ObjId comp = *net.add_compound(s.mac, "MAC Parameters");
        s.row = *net.add_row(comp);
        net.set_attr(s.row, "Operational Mode", AttrValue{std::int64_t{c.mode == kSwitched ? 1 : 0}});
    }
    return s;
}

Ran run_ring(const Cfg& c) {
    Ran r;
    Network net({.seed = 1, .partitions = c.partitions, .threads = c.threads});
    REQUIRE(refport::register_ref_models(net.models()).has_value());
    REQUIRE(net.models().add("test_relay", [] { return std::unique_ptr<Process>(std::make_unique<Relay>()); }).has_value());
    std::vector<Station> st;
    for (int i = 0; i < c.stations; ++i)
        st.push_back(add_station(net, "s" + std::to_string(i), c,
                                 static_cast<kernel::PartitionId>(static_cast<std::uint32_t>(i) % c.partitions)));
    if (c.link) {
        LinkAttrs la;
        la.data_rate = 1.6e7;
        la.delay = SimTime::from_us(1);
        if (c.stations == 2) {
            REQUIRE(net.add_link("l0", LinkEnds{st[0].tx, st[0].rx, st[1].tx, st[1].rx}, la).has_value());
        } else {
            for (std::size_t i = 0; i < st.size(); ++i) {
                const Station& a = st[i];
                const Station& b = st[(i + 1) % st.size()];
                REQUIRE(net.add_link("l" + std::to_string(i), LinkEnds{.tx_a = a.tx, .rx_b = b.rx}, la).has_value());
            }
        }
    }
    (void)net.run_until(SimTime::from_seconds(c.until), false);
    for (const Station& s : st) {
        StationState x;
        ProcessorModule* m = net.module(s.mac);
        Process* p = m->process(m->root());
        auto* rp = dynamic_cast<refport::RefProcess*>(p);
        REQUIRE(rp != nullptr);
        if (void* v = rp->svar("mac_operational_mode"); v != nullptr) x.mode = *static_cast<int*>(v);
        x.state = std::string(p->engine().state_name());
        x.invocations = p->engine().invocations();
        x.ends = rp->generated_ends();
        x.driver_errors = rp->driver_errors();
        r.st.push_back(std::move(x));
    }
    for (const auto& e : net.errors()) r.net_errors.push_back(e.message);
    r.logs = net.logs();
    r.ended = net.sim_ended();
    r.end_message = net.end_message();
    if (r.ended) r.end_time = net.end_time().seconds();
    return r;
}

// What the reference's own walk reads, through the C procedures its code calls, from inside an
// invocation. One per station, in a module of its own so that the MAC need not be the reference's
// (whose `init` cannot finish yet -- see the last case).
struct Walk {
    Objid tx = OPC_OBJID_INVALID, link = OPC_OBJID_INVALID, next_node = OPC_OBJID_INVALID;
    Objid rx = OPC_OBJID_INVALID, far_mac = OPC_OBJID_INVALID, tx_channel = OPC_OBJID_INVALID;
    Objid node_link = OPC_OBJID_INVALID;
    int links = -1, queues = -1, procs = -1, nodes = -1, in_modules = -1, txs = -1;
    double bps = 0;
    bool bps_ok = false;
};
std::vector<Walk>* g_walks = nullptr;
std::vector<Station>* g_stations = nullptr;

class Walker final : public Process {
public:
    const FsmDef& fsm() const override {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "test_walker";
            d.initial = "walk";
            d.states = {{"walk", true, "walk", "", "the reference's walk"}, {"idle", false, "", "", ""}};
            d.transitions = {{"walk", "idle", "default", "", "tr_0"}, {"idle", "idle", "", "", "tr_1"}};
            d.intrpts.begsim = true;
            return d;
        }();
        return def;
    }
    void bind(Binder& b) override { b.exec("walk", &Walker::walk); }

private:
    void walk() {
        const Objid own_node = ::op_topo_parent(::op_id_self());
        std::size_t i = 0;
        for (; i < g_stations->size(); ++i)
            if (static_cast<Objid>((*g_stations)[i].node) == own_node) break;
        Walk& w = (*g_walks)[i];
        const Objid mac = static_cast<Objid>((*g_stations)[i].mac);
        // `init`, ref/src/tr_mac_op_v2.pr.c:3078 and :3081.
        w.txs = ::op_topo_assoc_count(mac, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTTX);
        w.tx = ::op_topo_assoc(mac, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTTX, 0);
        w.links = ::op_topo_assoc_count(w.tx, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_LINK);
        // Finding K48's two: a node count that was the count of network objects, and a module
        // neighbourhood that was asked for as queues.
        w.nodes = ::op_topo_object_count(OPC_OBJMTYPE_NODE);
        w.in_modules = ::op_topo_assoc_count(mac, OPC_TOPO_ASSOC_IN, OPC_OBJMTYPE_MODULE);
        // `shared_init`, :2714-2721: the transmitter's channel and its data rate.
        Objid comp = OPC_OBJID_INVALID;
        (void)::op_ima_obj_attr_get(w.tx, "channel", &comp);
        w.tx_channel = ::op_topo_child(comp, OPC_OBJTYPE_PTTXCH, 0);
        w.bps_ok = ::op_ima_obj_attr_get(w.tx_channel, "data rate", &w.bps) == OPC_COMPCODE_SUCCESS;
        if (w.links == 0) return;
        // `ring_reg`, :2496-2502, then get_next_node_id's :1621-1641 and the loop's :2538-2544.
        w.link = ::op_topo_assoc(w.tx, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_LINK, 0);
        w.next_node = ::op_topo_assoc(w.link, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_NDFIX, 0);
        if (w.next_node == own_node) w.next_node = ::op_topo_assoc(w.link, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_NDFIX, 1);
        w.node_link = ::op_topo_connect(own_node, w.next_node, OPC_OBJMTYPE_LINK, 0);
        w.rx = ::op_topo_assoc(w.link, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTRX, 0);
        if (::op_topo_parent(w.rx) != w.next_node) w.rx = ::op_topo_assoc(w.link, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTRX, 1);
        w.procs = ::op_topo_assoc_count(w.rx, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PROC);
        w.queues = ::op_topo_assoc_count(w.rx, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_QUEUE);
        w.far_mac = ::op_topo_assoc(w.rx, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_QPS, 0);
    }
};

struct Walked {
    std::vector<Walk> walks;
    std::vector<Station> st;
    std::vector<std::string> net_errors;
};

Walked run_walk(Cfg c) {
    Walked r;
    c.mac_model = "test_relay";  // the topology is what is under test, not the MAC
    c.mac_parameters = false;
    Network net({.seed = 1, .partitions = c.partitions, .threads = c.threads});
    REQUIRE(net.models().add("test_relay", [] { return std::unique_ptr<Process>(std::make_unique<Relay>()); }).has_value());
    REQUIRE(net.models().add("test_walker", [] { return std::unique_ptr<Process>(std::make_unique<Walker>()); }).has_value());
    for (int i = 0; i < c.stations; ++i) {
        const auto part = static_cast<kernel::PartitionId>(static_cast<std::uint32_t>(i) % c.partitions);
        r.st.push_back(add_station(net, "s" + std::to_string(i), c, part));
        ModuleAttrs a;
        a.process_model = "test_walker";
        REQUIRE(net.add_module(r.st.back().node, "walker", ModuleKind::Processor, a).has_value());
    }
    if (c.link) {
        LinkAttrs la;
        la.data_rate = 1.6e7;
        la.delay = SimTime::from_us(1);
        REQUIRE(net.add_link("l0", LinkEnds{r.st[0].tx, r.st[0].rx, r.st[1].tx, r.st[1].rx}, la).has_value());
    }
    r.walks.assign(r.st.size(), Walk{});
    g_walks = &r.walks;
    g_stations = &r.st;
    (void)net.run_until(SimTime::from_seconds(1.0), false);
    g_walks = nullptr;
    g_stations = nullptr;
    for (const auto& e : net.errors()) r.net_errors.push_back(e.message);
    return r;
}

bool same(const Walk& a, const Walk& b) {
    return a.tx == b.tx && a.link == b.link && a.next_node == b.next_node && a.rx == b.rx && a.far_mac == b.far_mac &&
           a.tx_channel == b.tx_channel && a.node_link == b.node_link && a.links == b.links && a.queues == b.queues &&
           a.procs == b.procs && a.nodes == b.nodes && a.in_modules == b.in_modules && a.txs == b.txs && a.bps == b.bps &&
           a.bps_ok == b.bps_ok;
}

}  // namespace

TEST_CASE("K43 the reference's walk from a MAC to its transmitter, link and neighbour finds them",
          "[refport][pr][tr][k43]") {
    const Walked r = run_walk(Cfg{});
    REQUIRE(r.net_errors.empty());
    REQUIRE(r.walks.size() == 2);
    for (std::size_t i = 0; i < 2; ++i) {
        INFO("station " << i);
        const Walk& w = r.walks[i];
        const Station& own = r.st[i];
        const Station& far = r.st[1 - i];
        // :3078 finds the transmitter and :3081 counts ONE link, so :3086's `== 0` is false.
        CHECK(w.txs == 1);
        CHECK(w.tx == static_cast<Objid>(own.tx));
        CHECK(w.links == 1);
        CHECK(w.next_node == static_cast<Objid>(far.node));
        CHECK(w.node_link == w.link);
        CHECK(w.rx == static_cast<Objid>(far.rx));
        // :1636-1641: no processor behind the far receiver and one queue -- a directly connected MAC.
        CHECK(w.procs == 0);
        CHECK(w.queues == 1);
        CHECK(w.far_mac == static_cast<Objid>(far.mac));
        // :2721 reads the ring's bit rate off the transmitter's channel.
        CHECK(w.bps_ok);
        CHECK(w.bps == 1.6e7);
        // K48: two nodes, not one network; one module feeds the MAC, its receiver.
        CHECK(w.nodes == 2);
        CHECK(w.in_modules == 1);
    }
    CHECK(r.walks[0].link == r.walks[1].link);
}

TEST_CASE("K43 the same stations without a link are the unconnected case, in the walk and in the model",
          "[refport][pr][tr][k43]") {
    Cfg c;
    c.link = false;
    const Walked w = run_walk(c);
    REQUIRE(w.walks.size() == 2);
    for (const Walk& x : w.walks) {
        CHECK(x.txs == 1);    // the transmitter is found either way
        CHECK(x.links == 0);  // and nothing is attached to it
        CHECK(x.link == OPC_OBJID_INVALID);
    }
    // The reference's own `init` on those stations: :3086 is true, :3088 writes Not_Connected and
    // the machine leaves by its second transition. The control for the last case in this file.
    const Ran r = run_ring(c);
    REQUIRE(r.st.size() == 2);
    for (const StationState& s : r.st) {
        CHECK(s.state == "mac_not_used");
        CHECK(s.mode == kNotConnected);
        CHECK(s.invocations == 2);
        CHECK(s.driver_errors.empty());
    }
    CHECK(r.net_errors.empty());
    CHECK(!r.ended);
}

TEST_CASE("K43 the walk answers the same in every partitioning and thread count",
          "[refport][pr][tr][k43][determinism]") {
    const Walked base = run_walk(Cfg{});
    REQUIRE(base.net_errors.empty());
    for (auto [parts, threads] : {std::pair{2u, 1u}, std::pair{2u, 2u}, std::pair{2u, 4u}, std::pair{2u, 8u}}) {
        Cfg c;
        c.partitions = parts;
        c.threads = threads;
        const Walked r = run_walk(c);
        INFO("partitions " << parts << " threads " << threads);
        REQUIRE(r.walks.size() == base.walks.size());
        CHECK(r.net_errors.empty());
        for (std::size_t i = 0; i < r.walks.size(); ++i) CHECK(same(base.walks[i], r.walks[i]));
    }
}

// Hidden: it ends in an abort, on purpose. `init` on a CONNECTED station takes the branch K43 made
// unreachable -- ref/src/tr_mac_op_v2.pr.c:3091-3128 -- and runs it as far as the registration at
// :3123-3127, whose third triple is `"auto address handle", OMSC_PR_POINTER, oms_aa_handle`. Our
// process registry has no pointer attribute (src/ref_ip_support.cpp, oms_pr_attr_set), and refuses
// by name -- finding K49. Run by the ctest entry netlab_refport_tr_ring_next_blocker, which requires that message
// and no other: op_sar_buf_create (:3102) and op_pro_root (:3111) are on the way and each aborted
// in its own name before this change answered it.
TEST_CASE("K43 init on a connected station runs its connected branch up to the pointer attribute",
          "[.tr_ring_abort]") {
    (void)run_ring(Cfg{});
    FAIL("init returned; the registry now takes a pointer attribute and this case has to be rewritten");
}
