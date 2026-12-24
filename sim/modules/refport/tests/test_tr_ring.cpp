// The reference's token-ring MAC on a network that HAS a transmitter, a receiver and a link
// (finding K43). PROVENANCE: ours; what is asserted is what ref/src/tr_mac_op_v2.pr.c does, cited
// by line: OUR COPY's lines, which run four later than the extraction's.
#include <catch2/catch_test_macros.hpp>

#include <sys/wait.h>
#include <unistd.h>

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "netlab/process/kp.hpp"
#include "netlab/process/module.hpp"
#include "netlab/refport/ref_process.hpp"
#include "netlab/refport/ref_state.hpp"

extern "C" {
#include "opnet.h"
#include "oms_pr.h"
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
    // What the model wrote back onto its own "MAC Parameters" row, which outlives the process.
    std::int64_t row_mode = -99, ring_id = -99, address = -99;
};

// What the layer above one MAC saw.
struct UpperSeen {
    std::int64_t sent = 0, received = 0;
    std::int64_t from = -1, bits = -1;
    std::int64_t at_ns = -1;  // arrival, in whole nanoseconds, so that it compares and prints exactly
};

struct Ran {
    std::vector<StationState> st;
    std::vector<UpperSeen> upper;  // one per station when Cfg::upper, else empty
    std::vector<std::string> net_errors;
    std::vector<std::string> logs;
    std::string end_message;
    bool ended = false;
    double end_time = -1;
};

// The layers above the MACs, by station index over the whole network. Filled while the network is
// built and only read during a run, except g_upper_seen, where each station writes its own
// element. Every station of a ring network is in one partition (the model is refused otherwise),
// so no lock.
std::vector<ObjId> g_upper_rows;        // "MAC Parameters" row of station i
std::vector<UpperSeen> g_upper_seen;
std::map<Objid, int> g_upper_index;     // upper module -> station index
int g_upper_per_ring = 0;

// The layer above a MAC: it registers itself in the process registry the way the reference's MAC
// looks for it, and the first station of each ring sends one 1000-bit packet to the second's
// address at t = 0.1 with
// the two ICI attributes the LLC child reads (ref/src/tr_llc_interface_v2.pr.c:149, :156).
class Upper final : public Process {
public:
    const FsmDef& fsm() const override {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "test_tr_upper";
            d.initial = "init";
            d.states = {{"init", true, "init", "", "register"}, {"idle", false, "", "act", "send or receive"}};
            d.transitions = {{"init", "idle", "default", "", "tr_0"}, {"idle", "idle", "default", "", "tr_1"}};
            d.intrpts.begsim = true;
            return d;
        }();
        return def;
    }
    void bind(Binder& b) override {
        b.exec("init", &Upper::init);
        b.exec("act", &Upper::act);
    }

private:
    void init() {
        const Objid self = ::op_id_self();
        OmsT_Pr_Handle h = ::oms_pr_process_register(::op_topo_parent(self), self, ::op_pro_self(), "test_tr_upper");
        (void)::oms_pr_attr_set(h, "location", OMSC_PR_STRING, "mac_if", OPC_NIL);
        if (g_upper_index.at(self) % g_upper_per_ring == 0) ::op_intrpt_schedule_self(0.1, 0);
    }
    void act() {
        const int me = g_upper_index.at(::op_id_self());
        if (::op_intrpt_type() == OPC_INTRPT_SELF) {
            OpT_Int64 dest = -1;
            (void)::op_ima_obj_attr_get_int64(static_cast<Objid>(g_upper_rows.at(static_cast<std::size_t>(me) + 1)), "Address",
                                              &dest);
            ::Packet* pk = ::op_pk_create(1000);
            ::Ici* ici = ::op_ici_create("test_tr_req");
            (void)::op_ici_attr_set_int64(ici, "dest_addr", dest);
            (void)::op_ici_attr_set(ici, "protocol_type", 2048);
            ::op_ici_install(ici);
            ::op_pk_send(pk, 0);
            ::op_ici_install(OPC_NIL);
            // The ICI stays its creator's (finding K58): the kernel took the value at the install.
            ::op_ici_destroy(ici);
            ++g_upper_seen.at(static_cast<std::size_t>(me)).sent;
        } else if (::op_intrpt_type() == OPC_INTRPT_STRM) {
            UpperSeen& s = g_upper_seen.at(static_cast<std::size_t>(me));
            ::Packet* pk = ::op_pk_get(::op_intrpt_strm());
            ++s.received;
            s.at_ns = std::llround(::op_sim_time() * 1e9);
            s.bits = static_cast<std::int64_t>(::op_pk_total_size_get(pk));
            if (::Ici* ici = ::op_intrpt_ici(); ici != OPC_NIL) {
                OpT_Int64 from = -1;
                (void)::op_ici_attr_get_int64(ici, "src_addr", &from);
                s.from = from;
            }
            ::op_pk_destroy(pk);
        }
    }
};

struct Cfg {
    int stations = 2;
    bool link = true;
    bool mac_parameters = true;
    int mode = kShared;
    std::string mac_model = "tr_mac_op_v2";
    std::uint32_t partitions = 1, threads = 1;
    double until = 1.0;
    // Whole rings of `stations` each. A ring is never split: ring r goes to partition
    // r % partitions when `split` is false, and station i to partition i % partitions when true.
    int rings = 1;
    bool split = false;
    bool one_partition = false;  // every station in partition 0, however many are declared
    bool ring_row = true;        // false leaves "Ring ID" off the MAC's row
    // A layer above every MAC, registered as the reference expects to find one ("location" =
    // "mac_if", ref/src/tr_mac_op_v2.pr.c:2833-2836); the first station of each ring sends one
    // packet to the second.
    bool upper = false;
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
        // "pkt_capture_mode", with no rows: no capture. The model reads it unconditionally
        // (ref/src/tr_mac_op_v2.pr.c:3252 -> ref/src/oms_pkt_analyzer.ex.c:54) into an Objid it
        // does not initialise, so WITHOUT the attribute the row count at :57 is taken of whatever
        // the stack held. Found when these cases stopped running in a process each (finding K50):
        // after enough other cases the garbage named an object with children, and the model went
        // on to open a capture file through prg_env_attr_value_get.
        REQUIRE(net.add_compound(s.mac, "pkt_capture_mode").has_value());
        const ObjId comp = *net.add_compound(s.mac, "MAC Parameters");
        s.row = *net.add_row(comp);
        net.set_attr(s.row, "Operational Mode", AttrValue{std::int64_t{c.mode == kSwitched ? 1 : 0}});
        // The rest of the row the reference's ring-operating half reads (its own
        // op_ima_obj_attr_get calls at ref/src/tr_mac_op_v2.pr.c:2207-2245, :2456, :2618, :2729,
        // :3224-3225). The reference's defaults for these live in tr_mac_op_v2.pr.m, which this
        // project cannot read; the values here are THIS TEST'S, chosen to be legal: both -2 are
        // the reference's own "assign it for me" (RING_NUMBER_DYNAMIC, tr_addr_resolve_sup.h:24;
        // OMSC_AA_AUTO_ASSIGN, oms_auto_addr_support.h:24).
        if (c.ring_row) net.set_attr(s.row, "Ring ID", AttrValue{std::int64_t{-2}});
        net.set_attr(s.row, "Address", AttrValue{std::int64_t{-2}});
        net.set_attr(s.row, "Promiscuous Mode", AttrValue{std::int64_t{0}});
        net.set_attr(s.row, "Station Latency", AttrValue{std::int64_t{0}});  // read into an int, :1909
        net.set_attr(s.row, "Hop Propagation Delay", AttrValue{3.3e-6});
        net.set_attr(s.row, "Spawn Station Offset", AttrValue{std::int64_t{0}});
        net.set_attr(s.row, "THT Duration", AttrValue{0.01});
        net.set_attr(s.row, "Stack Modification Time", AttrValue{1.0e-5});
    }
    if (c.upper) {
        a.process_model = "test_tr_upper";
        const ObjId up = *net.add_module(s.node, "upper", ModuleKind::Processor, a);
        REQUIRE(net.add_stream(up, s.mac, StreamAttrs{.src_index = 0, .dest_index = 1}).has_value());
        REQUIRE(net.add_stream(s.mac, up, StreamAttrs{.src_index = 1, .dest_index = 0}).has_value());
        g_upper_index[static_cast<Objid>(up)] = static_cast<int>(g_upper_rows.size());
        g_upper_rows.push_back(s.row);
        g_upper_seen.emplace_back();
    }
    return s;
}

Ran run_ring_here(const Cfg& c) {
    Ran r;
    Network net({.seed = 1, .partitions = c.partitions, .threads = c.threads});
    REQUIRE(refport::register_ref_models(net.models()).has_value());
    REQUIRE(net.models().add("test_relay", [] { return std::unique_ptr<Process>(std::make_unique<Relay>()); }).has_value());
    // tr_mac_tk, tr_mac_fr, tr_mac_ind: declared by the product now (src/tr_formats.cpp).
    REQUIRE(refport::register_tr_formats(net.formats()).has_value());
    g_upper_rows.clear();
    g_upper_seen.clear();
    g_upper_index.clear();
    g_upper_per_ring = c.stations;
    if (c.upper) {
        REQUIRE(net.models().add("test_tr_upper", [] { return std::unique_ptr<Process>(std::make_unique<Upper>()); }).has_value());
        packet::FormatDef req;
        req.name = "test_tr_req";
        req.fields = {packet::FieldDef::int_("dest_addr", 0, 0), packet::FieldDef::int_("protocol_type", 0, 0)};
        REQUIRE(net.formats().add(std::move(req)).has_value());
    }
    std::vector<Station> st;
    for (int ring = 0; ring < c.rings; ++ring) {
        const std::size_t base = st.size();
        for (int i = 0; i < c.stations; ++i) {
            const auto idx = c.one_partition ? 0u : static_cast<std::uint32_t>(c.split ? i : ring);
            st.push_back(add_station(net, "r" + std::to_string(ring) + "s" + std::to_string(i), c,
                                     static_cast<kernel::PartitionId>(idx % c.partitions)));
        }
        if (!c.link) continue;
        LinkAttrs la;
        la.data_rate = 1.6e7;
        la.delay = SimTime::from_us(1);
        const std::string ln = "r" + std::to_string(ring) + "l";
        if (c.stations == 2) {
            REQUIRE(net.add_link(ln + "0", LinkEnds{st[base].tx, st[base].rx, st[base + 1].tx, st[base + 1].rx}, la)
                        .has_value());
        } else {
            for (int i = 0; i < c.stations; ++i) {
                const Station& a = st[base + static_cast<std::size_t>(i)];
                const Station& b = st[base + static_cast<std::size_t>((i + 1) % c.stations)];
                REQUIRE(net.add_link(ln + std::to_string(i), LinkEnds{.tx_a = a.tx, .rx_b = b.rx}, la).has_value());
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
        if (s.row != kInvalidObjId) {
            auto rd = [&](const char* n) {
                auto v = net.attr(s.row, n);
                if (!v) return std::int64_t{-99};
                if (const auto* i = std::get_if<std::int64_t>(&*v)) return *i;
                if (const auto* d = std::get_if<double>(&*v)) return static_cast<std::int64_t>(*d);
                return std::int64_t{-98};
            };
            x.row_mode = rd("Operational Mode");
            x.ring_id = rd("Ring ID");
            x.address = rd("Address");
        }
        r.st.push_back(std::move(x));
    }
    for (const auto& e : net.errors()) r.net_errors.push_back(e.message);
    r.logs = net.logs();
    r.ended = net.sim_ended();
    r.upper = g_upper_seen;
    r.end_message = net.end_message();
    if (r.ended) r.end_time = net.end_time().seconds();
    return r;
}

// A RING NETWORK IN A PROCESS OF ITS OWN: what every case here had to use until finding K50's
// lifetime half was fixed, and now only the ORACLE for that fix. The reference keeps its address
// pools at file scope (ref/src/oms_auto_addr_support.ex.c) and they outlive the network that
// filled them: measured then, the second ring network built in one process ended in `init` with
// "Error reported by the OMS Auto-Addressing Support (oms_aa) package", because the first one's
// addresses were still registered. The statics are now put back when a Network begins
// (src/ref_state.cpp), the cases below build their networks in this process, and run_ring -- this
// binary executed again with the hidden case [.tr_ring_child], the configuration in the
// environment, the result read back through a pipe -- is what "the same as two processes" is
// measured against. A fork alone would not do for that: a forked child inherits this process's
// statics, and the oracle has to be a process that has built nothing else.
void put(std::string& o, const std::string& s) { o += std::to_string(s.size()) + ":" + s; }
void put(std::string& o, std::int64_t v) { put(o, std::to_string(v)); }
struct Reader {
    const std::string& s;
    std::size_t at = 0;
    std::string str() {
        const std::size_t colon = s.find(':', at);
        REQUIRE(colon != std::string::npos);
        const std::size_t n = static_cast<std::size_t>(std::stoull(s.substr(at, colon - at)));
        std::string v = s.substr(colon + 1, n);
        at = colon + 1 + n;
        return v;
    }
    std::int64_t num() { return std::stoll(str()); }
    std::vector<std::string> list() {
        std::vector<std::string> v(static_cast<std::size_t>(num()));
        for (auto& x : v) x = str();
        return v;
    }
};
void put(std::string& o, const std::vector<std::string>& v) {
    put(o, static_cast<std::int64_t>(v.size()));
    for (const auto& x : v) put(o, x);
}

std::string cfg_text(const Cfg& c) {
    std::string o;
    for (std::int64_t v : {std::int64_t{c.stations}, std::int64_t{c.link}, std::int64_t{c.mac_parameters},
                           std::int64_t{c.mode}, std::int64_t{c.partitions}, std::int64_t{c.threads},
                           std::int64_t{c.rings}, std::int64_t{c.split}, std::int64_t{c.one_partition},
                           std::int64_t{c.ring_row}, std::int64_t{c.upper}})
        put(o, v);
    put(o, c.mac_model);
    return o;
}
Cfg cfg_from(const std::string& s) {
    Reader rd{s};
    Cfg c;
    c.stations = static_cast<int>(rd.num());
    c.link = rd.num() != 0;
    c.mac_parameters = rd.num() != 0;
    c.mode = static_cast<int>(rd.num());
    c.partitions = static_cast<std::uint32_t>(rd.num());
    c.threads = static_cast<std::uint32_t>(rd.num());
    c.rings = static_cast<int>(rd.num());
    c.split = rd.num() != 0;
    c.one_partition = rd.num() != 0;
    c.ring_row = rd.num() != 0;
    c.upper = rd.num() != 0;
    c.mac_model = rd.str();
    return c;
}

std::string ran_text(const Ran& r) {
    std::string o;
    put(o, static_cast<std::int64_t>(r.st.size()));
    for (const StationState& s : r.st) {
        put(o, s.state);
        put(o, static_cast<std::int64_t>(s.mode));
        put(o, static_cast<std::int64_t>(s.invocations));
        put(o, static_cast<std::int64_t>(s.ends));
        put(o, s.driver_errors);
        put(o, s.row_mode);
        put(o, s.ring_id);
        put(o, s.address);
    }
    put(o, r.net_errors);
    put(o, r.logs);
    put(o, static_cast<std::int64_t>(r.ended ? 1 : 0));
    put(o, r.end_message);
    put(o, static_cast<std::int64_t>(r.upper.size()));
    for (const UpperSeen& u : r.upper)
        for (std::int64_t v : {u.sent, u.received, u.from, u.bits, u.at_ns}) put(o, v);
    return o;
}

Ran run_ring(const Cfg& c) {
    int fd[2];
    REQUIRE(::pipe(fd) == 0);
    const std::string cfg = cfg_text(c);
    const std::string out_fd = std::to_string(fd[1]);
    const ::pid_t pid = ::fork();
    REQUIRE(pid >= 0);
    if (pid == 0) {
        ::close(fd[0]);
        ::setenv("NETLAB_TR_RING_CFG", cfg.c_str(), 1);
        ::setenv("NETLAB_TR_RING_FD", out_fd.c_str(), 1);
        char self[] = "/proc/self/exe";
        char tag[] = "[.tr_ring_child]";
        char* const argv[] = {self, tag, nullptr};
        ::execv(self, argv);
        ::_exit(5);
    }
    ::close(fd[1]);
    std::string in;
    char buf[4096];
    for (;;) {
        const ::ssize_t n = ::read(fd[0], buf, sizeof buf);
        if (n <= 0) break;
        in.append(buf, static_cast<std::size_t>(n));
    }
    ::close(fd[0]);
    int status = 0;
    REQUIRE(::waitpid(pid, &status, 0) == pid);
    INFO("child status " << status);
    REQUIRE(WIFEXITED(status));
    REQUIRE(WEXITSTATUS(status) == 0);
    Ran r;
    Reader rd{in};
    r.st.resize(static_cast<std::size_t>(rd.num()));
    for (StationState& s : r.st) {
        s.state = rd.str();
        s.mode = static_cast<int>(rd.num());
        s.invocations = static_cast<std::uint64_t>(rd.num());
        s.ends = static_cast<std::uint64_t>(rd.num());
        s.driver_errors = rd.list();
        s.row_mode = rd.num();
        s.ring_id = rd.num();
        s.address = rd.num();
    }
    r.net_errors = rd.list();
    r.logs = rd.list();
    r.ended = rd.num() != 0;
    r.end_message = rd.str();
    r.upper.resize(static_cast<std::size_t>(rd.num()));
    for (UpperSeen& u : r.upper) {
        u.sent = rd.num();
        u.received = rd.num();
        u.from = rd.num();
        u.bits = rd.num();
        u.at_ns = rd.num();
    }
    return r;
}

// What the reference's own walk reads, through the C procedures its code calls, from inside an
// invocation. One per station, in a module of its own so that the MAC need not be the reference's
// (which keeps the ring to itself -- see the K49 cases).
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
    const Ran r = run_ring_here(c);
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

// ---- finding K49: with a pointer attribute in the registry, `init` finishes ----------------------
//
// How far the reference's MAC gets on a ring, asserted state by state. Lines are OUR COPY's.
//   init         :3091-3128 the connected branch, whose registration at :3123-3127 publishes
//                "auto address handle" as OMSC_PR_POINTER -- where K43's proof stopped
//   ring_reg     enter :2345-2908: the walk round the ring, tr_ring_id_resolve (:2578, which
//                writes "Ring ID" on EVERY station's row), the address pool, the second
//                registration with "mc_address" as a pointer (:2673)
//   ring_reg     exit, and the transition: SHARED_MODE to shared_init, SWITCHED_MODE to switched
//   shared_init  :3218-3270, forced on to
//   shared       enter :2202-2231, which blocks on a self interrupt, then its exit executives
//   shared       enter :2202-2231, which blocks on a self interrupt, then its exit executives,
//                where tr_child_process_create (:427) creates the LLC interface
//                tr_llc_interface_v2 -- ported since finding K50's fourth round, and where the
//                run ENDED before that ("Unable to create child tr_llc_interface_v2 process.")
//   repeat       the station that spawns the token issues it (:2256-2287); with no frame queued
//                anywhere the reference PARKS the token rather than circulate it
//                (Tk_Block_Base_Station, :682-687), so a quiet ring is five invocations a station
//                and then silence until a higher layer hands one of them a packet.
// Switched mode: ring_reg's transition action creates the child and the machine waits in
// `switched`. Nothing ends the run in either mode any more.

TEST_CASE("K49 a shared-mode ring registers, creates its LLC child and waits in repeat with the token parked",
          "[refport][pr][tr][k49]") {
    for (int n : {2, 3}) {
        Cfg c;
        c.stations = n;
        const Ran r = run_ring_here(c);
        INFO("stations " << n);
        REQUIRE(r.st.size() == static_cast<std::size_t>(n));
        for (const StationState& s : r.st) {
            CHECK(s.state == "repeat");
            CHECK(s.ends == 0);
            CHECK(s.invocations == 5);
            CHECK(s.row_mode == kShared);
            // One ring: tr_ring_id_resolve gave every station the id the first one drew. The
            // VALUE is not asserted -- `max_ring_id` is a function-static of the reference's
            // (ref/src/tr_addr_resolve_sup.ex.c:86) and keeps counting across the networks of one
            // test binary, which is finding K50's subject.
            CHECK(s.ring_id == r.st[0].ring_id);
            CHECK(s.ring_id >= 0);
            CHECK(s.driver_errors.empty());
        }
        // Auto-assigned (-2 on the way in), distinct on the way out.
        for (std::size_t i = 0; i < r.st.size(); ++i) {
            CHECK(r.st[i].address >= 0);
            for (std::size_t j = i + 1; j < r.st.size(); ++j) CHECK(r.st[i].address != r.st[j].address);
        }
        CHECK_FALSE(r.ended);
        CHECK(r.end_message.empty());
        CHECK(r.net_errors.empty());
    }
}

TEST_CASE("K49 a switched-mode pair takes SWITCHED_MODE, creates its LLC child and waits", "[refport][pr][tr][k49]") {
    Cfg c;
    c.mode = kSwitched;
    const Ran r = run_ring_here(c);
    REQUIRE(r.st.size() == 2);
    for (const StationState& s : r.st) {
        // ring_reg's transition action SW_MODE_INIT creates the child, so the machine is in
        // `switched` after three invocations and never reaches `shared`.
        CHECK(s.state == "switched");
        CHECK(s.invocations == 3);
        CHECK(s.row_mode == kSwitched);
        CHECK(s.ring_id == r.st[0].ring_id);
    }
    CHECK(r.st[0].address != r.st[1].address);
    CHECK_FALSE(r.ended);
    CHECK(r.end_message.empty());
    CHECK(r.net_errors.empty());
}

// HOW FAR THE RING GETS WITH ITS LLC CHILD: a packet handed to station 0's MAC by the layer above
// it comes out of station 1's MAC to the layer above that, decapsulated, with the sender's address
// in the indication -- in both modes. The path, in OUR COPY's lines:
//   ref/src/tr_llc_interface_v2.pr.c:562-613 the child takes the stream interrupt the MAC
//       registered for it (ref/src/tr_mac_op_v2.pr.c:447, op_intrpt_port_register), reads
//       dest_addr and protocol_type off the ICI (:149, :156), builds a tr_mac_fr round the packet
//       and queues it in subqueue 0
//   :640-646 shared mode only: the token is parked, so it asks the station holding it to release
//       it (op_intrpt_schedule_remote, TRC_FORWARD_TOKEN)
//   ref/src/tr_mac_op_v2.pr.c:1466 the token is delivered onward; :1545 the sender, on getting it,
//       transmits the frame; :801-809 the addressed station copies it; :1092-1198 the copy goes up
//       the higher layer's stream with tr_mac_ind installed.
// Two defects of OURS stood in the way and are fixed, both in how the shim's untyped
// op_pk_nfd_get/set chose between four bytes and eight (finding K69): `type`, an `integer` of 168
// bits, was written as eight into an `int` (ASan stopped the first frame a station received), and
// `dest_addr`, an `integer (64 bit)` of 0 bits, was written as four into an OpT_Int64 whose upper
// half stayed stack garbage, so no station recognised its own address and the frame went round
// uncopied.
// THE ARRIVAL TIMES AGAINST THE REFERENCE'S, measured 2026-12-22 with
// ~/netlab-oracles/opnet/ema/src/NLTRmk.em.c modes 1, 2 and 3 (tr_station_adv with the process
// above its MAC replaced by one that sends 1000 bits at t = 0.1 s and prints the arrival; the row
// values are this test's; output in ~/netlab-oracles/opnet/ema/refroot/tr-k43-k72/tr-mode*.txt):
//
//   switched, two stations     reference 0.100073000 s     here 0.100073000 s    EQUAL
//   shared, two stations       reference 0.100017899375 s  here 0.100021799 s    3.9 us late
//   shared, three stations     reference 0.100016099375 s  here 0.100025099 s    9.0 us late
//
// The switched figure is 1168 bits at 16 Mbit/s: tr_llc_interface_v2.pr.c:301 delivers the frame
// straight to the far MAC (the transmission-efficiency mode is on by default,
// tr_support.ex.c:36-86) after Tr_Share->prop_delay, which nothing assigns and which reads 0, and
// the receiving MAC waits the frame's own transmission time (tr_mac_op_v2.pr.c:3018). It was
// 0.100078000 here until finding K73: the frame weighed 248 bits, not 168, because its unset
// 80-bit `tag` was charged.
//
// The two shared figures are the reference's to the nanosecond since finding K72 closed
// (2026-12-23): 0.100016099375 s for three stations and 0.100017899375 s for two, measured there.
// Round_Trip_Time is the sum of every station's Tk_Hop_Delay (tr_mac_op_v2.pr.c:1478-1497); the
// token-spawning station computes it in one zero-delay step of its initialisation, after every
// station has stored its own delay in the step before. The reference runs the events of one
// instant in the order they were scheduled, so that holds there, and now here: 8.1 us for two
// stations (3.3 + 3.3 + the token's 24 bits), 11.4 us for three -- and with those the token walk
// of tr_forward_token (:1436-1466) puts the frame at station 1 at these figures (worked through
// in sim/docs/reference-findings.md, K72). Until then this kernel ordered one instant by source
// module, the spawning station ran all its steps before the others had run their first, the sum
// was 4.8 us, and the pins here were the known-wrong 100025099 and 100021799.
TEST_CASE("K69 a frame from the layer above one station reaches the layer above the next, in both modes",
          "[refport][pr][tr][k69]") {
    struct Want {
        int mode, stations;
        std::int64_t at_ns;
    };
    for (const Want w : {Want{kShared, 3, 100016099}, Want{kShared, 2, 100017899}, Want{kSwitched, 2, 100073000}}) {
        Cfg c;
        c.mode = w.mode;
        c.stations = w.stations;
        c.upper = true;
        const Ran r = run_ring_here(c);
        INFO("mode " << w.mode << " stations " << w.stations);
        REQUIRE(r.upper.size() == static_cast<std::size_t>(w.stations));
        CHECK_FALSE(r.ended);
        CHECK(r.net_errors.empty());
        for (const StationState& s : r.st) {
            CHECK(s.state == (w.mode == kShared ? "repeat" : "switched"));
            CHECK(s.driver_errors.empty());
        }
        CHECK(r.upper[0].sent == 1);
        CHECK(r.upper[0].received == 0);
        CHECK(r.upper[1].sent == 0);
        CHECK(r.upper[1].received == 1);
        CHECK(r.upper[1].bits == 1000);
        CHECK(r.upper[1].from == r.st[0].address);
        CHECK(r.upper[1].at_ns > 100000000);
        CHECK(r.upper[1].at_ns == w.at_ns);
        // A third station on the ring repeats the frame and hands nothing up.
        for (std::size_t i = 2; i < r.upper.size(); ++i) CHECK(r.upper[i].received == 0);
    }
}

// K43's note, now live: ring_reg evaluates SWITCHED_MODE then SHARED_MODE and has no default,
// tr_support.h declares FOUR modes, and what makes the pair exhaustive is that ring_reg's own enter
// block assigns one of the two unconditionally (:2383) -- TrC_Mac_Connected_To_Hub is assigned
// nowhere in the 555 sources. The danger named there was a port that leaves that enter block early.
// This port can: op_sim_end does not return (K42), so an error inside ring_reg's enter executives
// unwinds out of them. Checked here with a station whose row has no "Ring ID": tr_ring_id_resolve
// ends the run from inside the enter block (ref/src/tr_addr_resolve_sup.ex.c:309), and the machine
// must then be left IN ring_reg with no transition evaluated -- not reported as a missing
// transition, and not sent down ordinal 0, which is the switched-mode path.
TEST_CASE("K49 leaving ring_reg's enter block early does not reach its defaultless transition",
          "[refport][pr][tr][k49]") {
    Cfg c;
    c.ring_row = false;
    const Ran r = run_ring_here(c);
    REQUIRE(r.st.size() == 2);
    for (const StationState& s : r.st) {
        CHECK(s.state == "ring_reg");
        CHECK(s.invocations == 2);
        CHECK(s.driver_errors.empty());
    }
    for (const std::string& e : r.net_errors) {
        INFO(e);
        CHECK(e.find("transition") == std::string::npos);
    }
    CHECK(r.ended);
    CHECK(r.end_message == "Unable to update ring ID attribute.");
}

namespace {
bool same_ring(const Ran& a, const Ran& b) {
    if (a.st.size() != b.st.size() || a.ended != b.ended || a.end_message != b.end_message) return false;
    if (a.net_errors != b.net_errors || a.logs != b.logs) return false;
    if (a.upper.size() != b.upper.size()) return false;
    for (std::size_t i = 0; i < a.upper.size(); ++i) {
        const UpperSeen& x = a.upper[i];
        const UpperSeen& y = b.upper[i];
        if (x.sent != y.sent || x.received != y.received || x.bits != y.bits || x.at_ns != y.at_ns) return false;
        if ((x.from < 0) != (y.from < 0)) return false;
        if (x.from >= 0 && x.from - a.st[0].address != y.from - b.st[0].address) return false;
    }
    for (std::size_t i = 0; i < a.st.size(); ++i) {
        const StationState& x = a.st[i];
        const StationState& y = b.st[i];
        // Ring ids and addresses relative to the first station's, for the reason given above.
        if (x.state != y.state || x.invocations != y.invocations || x.row_mode != y.row_mode) return false;
        if (x.ring_id - a.st[0].ring_id != y.ring_id - b.st[0].ring_id) return false;
        if (x.address - a.st[0].address != y.address - b.st[0].address) return false;
    }
    return true;
}
}  // namespace

// The placement this model is allowed: every station of every ring in ONE partition. Then the
// answer may not depend on how many partitions the network declares or how many threads run them.
TEST_CASE("K49 rings kept in one partition answer the same in every partitioning and thread count",
          "[refport][pr][tr][k49][determinism]") {
    for (int mode : {static_cast<int>(kShared), static_cast<int>(kSwitched)}) {
        Cfg c;
        c.mode = mode;
        c.rings = 2;
        // Three stations on simplex links in shared mode; a duplex pair in switched mode, which is
        // what switched mode is for. Three SWITCHED stations in a simplex ring are not asserted on:
        // measured, the reference overruns `addr_ptr_array` there
        // (ref/src/oms_auto_addr_support.ex.c:499, sized at :631), and whether its own editor
        // would let that topology be built is not known.
        c.stations = mode == kShared ? 3 : 2;
        c.one_partition = true;
        // With traffic: each ring's first station sends its second one frame, so what is compared
        // includes when each frame arrived, to the nanosecond.
        c.upper = true;
        const Ran base = run_ring_here(c);
        REQUIRE(base.st.size() == static_cast<std::size_t>(2 * c.stations));
        REQUIRE(base.upper.size() == base.st.size());
        CHECK_FALSE(base.ended);
        CHECK(base.upper[1].received == 1);
        CHECK(base.upper[static_cast<std::size_t>(c.stations) + 1].received == 1);
        for (auto [parts, threads] :
             {std::pair{1u, 4u}, std::pair{2u, 1u}, std::pair{2u, 2u}, std::pair{2u, 4u}, std::pair{2u, 8u}}) {
            c.partitions = parts;
            c.threads = threads;
            INFO("mode " << mode << " partitions " << parts << " threads " << threads);
            CHECK(same_ring(base, run_ring_here(c)));
        }
    }
}

// FINDING K50, the lifetime half. Before src/ref_state.cpp the second of these networks died in
// `init`; and every case above ran each of its networks in a process of its own to hide that.
TEST_CASE("K50 a second, third and fourth ring network in one process each give what a process of its own gives",
          "[refport][pr][tr][k50]") {
    // All three with a frame crossing each ring, so "the same" covers a run that carries traffic.
    Cfg shared3;
    shared3.stations = 3;
    shared3.upper = true;
    Cfg switched2;
    switched2.mode = kSwitched;
    switched2.stations = 2;
    switched2.upper = true;
    Cfg two_rings;
    two_rings.upper = true;
    two_rings.rings = 2;
    two_rings.stations = 3;
    two_rings.one_partition = true;
    two_rings.partitions = 2;
    two_rings.threads = 4;

    // The oracle: each configuration in a process that has built nothing else.
    const Ran alone_shared = run_ring(shared3);
    const Ran alone_switched = run_ring(switched2);
    const Ran alone_two = run_ring(two_rings);
    REQUIRE(alone_shared.st.size() == 3);
    REQUIRE(alone_switched.st.size() == 2);
    REQUIRE(alone_two.st.size() == 6);
    CHECK_FALSE(alone_shared.ended);
    CHECK(alone_shared.upper.at(1).received == 1);
    CHECK(alone_switched.upper.at(1).received == 1);
    CHECK(alone_two.upper.at(4).received == 1);
    // Not vacuous: the three differ from each other, so "the same" below cannot be an accident of
    // every run giving one answer.
    CHECK_FALSE(same_ring(alone_shared, alone_switched));
    CHECK_FALSE(same_ring(alone_shared, alone_two));

    // The same six networks here, one after another in this process, in an order that puts every
    // configuration after a DIFFERENT one and one of them after itself.
    const std::uint64_t before = refport::reference_state_info().resets;
    CHECK(same_ring(alone_shared, run_ring_here(shared3)));
    CHECK(same_ring(alone_switched, run_ring_here(switched2)));
    CHECK(same_ring(alone_two, run_ring_here(two_rings)));
    CHECK(same_ring(alone_shared, run_ring_here(shared3)));
    CHECK(same_ring(alone_shared, run_ring_here(shared3)));
    CHECK(same_ring(alone_switched, run_ring_here(switched2)));
    CHECK(refport::reference_state_info().resets == before + 6);
    CHECK(refport::reference_state_info().live == 0);
}

TEST_CASE("K50 the ring identifiers a network hands out start again for the next network",
          "[refport][pr][tr][k50]") {
    // The sharpest single symptom: `max_ring_id` is a function static in
    // ref/src/tr_addr_resolve_sup.ex.c (:86 there), which nothing outside that function can name.
    // If it survived, the second network's rings would be numbered on from the first's.
    Cfg c;
    c.rings = 2;
    c.stations = 3;
    c.one_partition = true;
    const Ran first = run_ring_here(c);
    const Ran second = run_ring_here(c);
    REQUIRE(first.st.size() == 6);
    REQUIRE(second.st.size() == 6);
    for (std::size_t i = 0; i < 6; ++i) {
        INFO("station " << i);
        CHECK(first.st[i].ring_id >= 0);
        CHECK(second.st[i].ring_id == first.st[i].ring_id);
        CHECK(second.st[i].address == first.st[i].address);
    }
    CHECK(first.st[0].ring_id != first.st[3].ring_id);  // two rings, two identifiers
}

// What the reset costs in memory, printed and not asserted. The first two are fixed by the build;
// `kept` grows by at most the two together for every network that ran reference code.
TEST_CASE("K50 measure: bytes of reference statics saved, and kept per finished network", "[.][measure][k50]") {
    const refport::RefStateInfo a = refport::reference_state_info();
    Cfg c;
    c.stations = 3;
    for (int i = 0; i < 10; ++i) (void)run_ring_here(c);
    const refport::RefStateInfo b = refport::reference_state_info();
    std::printf("K50 statics: data %zu bytes, bss %zu bytes; kept before %zu, after 10 networks %zu; resets %llu\n",
                a.data_bytes, a.bss_bytes, a.kept_bytes, b.kept_bytes,
                static_cast<unsigned long long>(b.resets - a.resets));
    // An upper bound on the time of one reset: a Network with nothing in it, built and destroyed,
    // which is the reset and whatever else an empty Network costs.
    constexpr int kEmpty = 2000;
    const auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < kEmpty; ++i) {
        const Network n{NetworkConfig{}};
    }
    const double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count();
    std::printf("K50 an empty Network, built and destroyed: %.1f us each over %d\n", us / kEmpty, kEmpty);
    SUCCEED();
}

// Hidden: each ends in an abort, on purpose, and each has a ctest entry that requires its message.
//
// Two Networks alive AT ONCE cannot each have the reference's statics, there being one set in the
// address space; the one that began second is refused in its model's name before its first
// executive.
TEST_CASE("K50 reference processes in a second Network while another is alive are refused",
          "[.second_network_abort]") {
    const Network first{NetworkConfig{}};
    Cfg c;
    (void)run_ring_here(c);
    FAIL("a reference process ran in a second live Network");
}

// The partition half.
// A ring split over two partitions, and two WHOLE rings in a partition each, are both refused
// before the model's first executive (RefModel::network_wide_state, finding K50). Measured before
// the refusal existed, at this tip: the split three-station ring ended in `init` on one station
// with "Error reported by the OMS Auto-Addressing" where the unsplit ring reached `shared` on all
// three; switched, it overran a heap block in oms_aa_address_verify_ring
// (ref/src/oms_auto_addr_support.ex.c:499); and two whole rings in two partitions ended three
// different ways in six runs at 2 and 8 threads.
TEST_CASE("K50 a ring split over two partitions is refused by the model's name", "[.tr_ring_split_abort]") {
    Cfg c;
    c.stations = 3;
    c.partitions = 2;
    c.split = true;
    (void)run_ring_here(c);
    FAIL("the split ring ran");
}

TEST_CASE("K50 two whole rings in two partitions are refused by the model's name", "[.tr_ring_two_abort]") {
    Cfg c;
    c.rings = 2;
    c.partitions = 2;
    c.threads = 2;
    (void)run_ring_here(c);
    FAIL("two rings in two partitions ran");
}

// The child half of run_ring: one ring network in a process that has built nothing else.
TEST_CASE("one ring network, run for run_ring in a process of its own", "[.tr_ring_child]") {
    const char* cfg = std::getenv("NETLAB_TR_RING_CFG");
    const char* fd_text = std::getenv("NETLAB_TR_RING_FD");
    REQUIRE(cfg != nullptr);
    REQUIRE(fd_text != nullptr);
    const std::string o = ran_text(run_ring_here(cfg_from(cfg)));
    const int fd = std::atoi(fd_text);
    std::size_t done = 0;
    while (done < o.size()) {
        const ::ssize_t n = ::write(fd, o.data() + done, o.size() - done);
        REQUIRE(n > 0);
        done += static_cast<std::size_t>(n);
    }
    ::close(fd);
}
