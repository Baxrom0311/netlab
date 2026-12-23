// The reference's FDDI MAC on rings that have transmitters, receivers and links.
// PROVENANCE: ours; what is asserted is what ref/src/fddi_mac_v4.pr.c does, cited by OUR COPY's
// lines (ten on from the generated file's own, the provenance header's length). The harness is
// tests/test_tr_ring.cpp's, cut down: the two MACs were written from one outline and are driven
// the same way.
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstdio>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "netlab/process/kp.hpp"
#include "netlab/process/module.hpp"
#include "netlab/refport/ref_process.hpp"

extern "C" {
#include "opnet.h"
#include "oms_pr.h"
}

using namespace netlab;
using namespace netlab::process;

namespace {

// ref/src/fddi_mac_v4.pr.c:45-51.
enum MacOperMode : int { kShared = 0, kSwitched = 1, kConnectedToHub = 2, kNotConnected = 3 };

// A transceiver that passes what arrives on its input 0 to its output 0, taking no time: the
// MAC charges transmission and propagation itself (op_pk_send_delayed / op_pk_deliver_delayed),
// so what these cases pin is the MAC's arithmetic and not a channel's.
class Relay final : public Process {
public:
    const FsmDef& fsm() const override {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "test_fddi_relay";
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
struct UpperSeen {
    std::int64_t sent = 0, received = 0, from = -1, bits = -1, at_ns = -1;
};
struct StationState {
    std::string state;
    int mode = -1, spawn = -1;
    std::int64_t row_mode = -99, ring_id = -99, address = -99;
    std::vector<std::string> driver_errors;
};
struct Ran {
    std::vector<StationState> st;
    std::vector<UpperSeen> upper;
    std::vector<std::string> net_errors;
    bool ended = false;
    std::string end_message;
};

std::vector<ObjId> g_rows;
std::vector<UpperSeen> g_seen;
std::map<Objid, int> g_index;
int g_per_ring = 0, g_sends = 1;

// The layer above a MAC. It registers itself the way the MAC looks for it ("location" =
// "mac_if", ref/src/fddi_mac_v4.pr.c:4241-4243), and the first station of each ring sends
// `g_sends` packets of 1000 bits to the second's address, the first at t = 0.1 and one every
// 10 ms after, each with the ICI the MAC's ENCAP reads (`dest_addr` at :3056; `svc_class`,
// `pri` and `tk_class` are optional there and left out).
class Upper final : public Process {
public:
    const FsmDef& fsm() const override {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "test_fddi_upper";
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
        OmsT_Pr_Handle h = ::oms_pr_process_register(::op_topo_parent(self), self, ::op_pro_self(), "test_fddi_upper");
        (void)::oms_pr_attr_set(h, "location", OMSC_PR_STRING, "mac_if", OPC_NIL);
        if (g_index.at(self) % g_per_ring == 0)
            for (int k = 0; k < g_sends; ++k) ::op_intrpt_schedule_self(0.1 + 0.01 * k, 0);
    }
    void act() {
        const auto me = static_cast<std::size_t>(g_index.at(::op_id_self()));
        if (::op_intrpt_type() == OPC_INTRPT_SELF) {
            OpT_Int64 dest = -1;
            (void)::op_ima_obj_attr_get_int64(static_cast<Objid>(g_rows.at(me + 1)), "Address", &dest);
            ::Packet* pk = ::op_pk_create(1000);
            ::Ici* ici = ::op_ici_create("test_fddi_req");
            (void)::op_ici_attr_set_int64(ici, "dest_addr", dest);
            (void)::op_ici_attr_set(ici, "protocol_type", 2048);
            ::op_ici_install(ici);
            ::op_pk_send(pk, 0);
            ::op_ici_install(OPC_NIL);
            ::op_ici_destroy(ici);
            ++g_seen.at(me).sent;
        } else if (::op_intrpt_type() == OPC_INTRPT_STRM) {
            UpperSeen& s = g_seen.at(me);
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
    int stations = 3;
    bool link = true;
    int mode = kShared;
    std::vector<int> modes = {};  // per station of each ring, overriding `mode` where given
    bool own_row = true;  // false: the row is the declarer's, i.e. the .pr.m's defaults
    int rings = 1;
    int sends = 1;
    std::uint32_t partitions = 1, threads = 1;
    bool split = false;  // station i in partition i % partitions
    bool hub = false;    // every station on its own duplex link to a port of fddi_hub_proc
    double until = 1.0;
};

Station add_station(Network& net, const std::string& name, const Cfg& c, int mode, kernel::PartitionId part) {
    Station s;
    s.node = *net.add_node(name, part);
    ModuleAttrs a;
    a.process_model = "fddi_mac_v4";
    // A queue: the MAC keeps its frames in its own subqueues (op_subq_pk_insert, :3238) and the
    // ring registration asks the far receiver for a QUEUE (:3905).
    s.mac = *net.add_module(s.node, "mac", ModuleKind::Queue, a);
    a.process_model = "test_fddi_relay";
    s.tx = *net.add_module(s.node, "pt_0", ModuleKind::PtTx, a);
    s.rx = *net.add_module(s.node, "pr_0", ModuleKind::PtRx, a);
    // FDDI_PHY_STRM_OUT and FDDI_PHY_STRM_IN are both 0 (:73, :70).
    REQUIRE(net.add_stream(s.mac, s.tx, StreamAttrs{.src_index = 0, .dest_index = 0}).has_value());
    REQUIRE(net.add_stream(s.rx, s.mac, StreamAttrs{.src_index = 0, .dest_index = 0}).has_value());
    if (c.own_row) {
        const ObjId comp = *net.add_compound(s.mac, "MAC Parameters");
        s.row = *net.add_row(comp);
        net.set_attr(s.row, "Address", AttrValue{std::int64_t{-2}});
        net.set_attr(s.row, "Operational Mode", AttrValue{std::int64_t{mode == kSwitched ? 1 : 0}});
        net.set_attr(s.row, "Promiscuous Mode", AttrValue{std::int64_t{0}});
        net.set_attr(s.row, "Requested TTRT", AttrValue{0.004});
        net.set_attr(s.row, "Ring ID", AttrValue{std::int64_t{-2}});
        net.set_attr(s.row, "Separate Synchronous Queuing", AttrValue{std::int64_t{0}});
        net.set_attr(s.row, "Synchronous Bandwidth", AttrValue{-1.0});
    }
    a.process_model = "test_fddi_upper";
    const ObjId up = *net.add_module(s.node, "upper", ModuleKind::Processor, a);
    REQUIRE(net.add_stream(up, s.mac, StreamAttrs{.src_index = 0, .dest_index = 1}).has_value());
    REQUIRE(net.add_stream(s.mac, up, StreamAttrs{.src_index = 1, .dest_index = 0}).has_value());
    g_index[static_cast<Objid>(up)] = static_cast<int>(g_rows.size());
    g_rows.push_back(s.row);
    g_seen.emplace_back();
    return s;
}

Ran run_ring(const Cfg& c) {
    Ran r;
    Network net({.seed = 1, .partitions = c.partitions, .threads = c.threads});
    REQUIRE(refport::register_ref_models(net.models()).has_value());
    REQUIRE(refport::register_fddi_formats(net.formats()).has_value());
    REQUIRE(net.models().add("test_fddi_relay", [] { return std::unique_ptr<Process>(std::make_unique<Relay>()); }).has_value());
    REQUIRE(net.models().add("test_fddi_upper", [] { return std::unique_ptr<Process>(std::make_unique<Upper>()); }).has_value());
    packet::FormatDef req;
    req.name = "test_fddi_req";
    req.fields = {packet::FieldDef::int_("dest_addr", 0, 0), packet::FieldDef::int_("protocol_type", 0, 0)};
    REQUIRE(net.formats().add(std::move(req)).has_value());
    g_rows.clear();
    g_seen.clear();
    g_index.clear();
    g_per_ring = c.stations;
    g_sends = c.sends;
    std::vector<Station> st;
    for (int ring = 0; ring < c.rings; ++ring) {
        const std::size_t base = st.size();
        for (int i = 0; i < c.stations; ++i) {
            const auto idx = static_cast<std::uint32_t>(c.split ? i : ring);
            const auto at = static_cast<std::size_t>(i);
            const int mode = at < c.modes.size() ? c.modes[at] : c.mode;
            st.push_back(add_station(net, "r" + std::to_string(ring) + "s" + std::to_string(i), c, mode,
                                     static_cast<kernel::PartitionId>(idx % c.partitions)));
        }
        if (!c.link) continue;
        LinkAttrs la;
        la.data_rate = 1.0e8;
        la.delay = SimTime::from_us(1);
        const std::string ln = "r" + std::to_string(ring) + "l";
        if (c.hub) {
            // The reference's FDDI hub (ref/src/fddi_hub_proc.pr.c, generated by op_mko), one
            // port per station, as tests/test_tr_hub.cpp builds it. The hub module has no
            // `MAC Parameters`, which is how a MAC knows it faces a hub (fddi_mac_v4.pr.c:3797-3817).
            const ObjId hub_node = *net.add_node("r" + std::to_string(ring) + "hub", 0);
            ModuleAttrs ha;
            ha.process_model = "fddi_hub_proc";
            const ObjId hub = *net.add_module(hub_node, "hub", ModuleKind::Processor, ha);
            for (const char* sn : {"Utilization", "Traffic Forwarded (bits/sec)", "Traffic Forwarded (packets/sec)"}) {
                StatDef d;
                d.group = "FDDI";
                d.name = sn;
                d.scope = StatScope::Local;
                net.module(hub)->declare_statistic(d);
            }
            ha.process_model = "test_fddi_relay";
            for (int i = 0; i < c.stations; ++i) {
                const ObjId ptx = *net.add_module(hub_node, "pt_" + std::to_string(i), ModuleKind::PtTx, ha);
                const ObjId prx = *net.add_module(hub_node, "pr_" + std::to_string(i), ModuleKind::PtRx, ha);
                REQUIRE(net.add_stream(hub, ptx, StreamAttrs{.src_index = i, .dest_index = 0}).has_value());
                REQUIRE(net.add_stream(prx, hub, StreamAttrs{.src_index = 0, .dest_index = i}).has_value());
                const Station& a = st[base + static_cast<std::size_t>(i)];
                REQUIRE(net.add_link(ln + std::to_string(i), LinkEnds{a.tx, a.rx, ptx, prx}, la).has_value());
            }
            continue;
        }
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
    // The rows the declarer made are only there once the modules exist; they are found by asking.
    (void)net.run_until(SimTime::from_seconds(c.until), false);
    for (std::size_t i = 0; i < st.size(); ++i) {
        const Station& s = st[i];
        StationState x;
        ProcessorModule* m = net.module(s.mac);
        Process* p = m->process(m->root());
        auto* rp = dynamic_cast<refport::RefProcess*>(p);
        REQUIRE(rp != nullptr);
        if (void* v = rp->svar("mac_operational_mode"); v != nullptr) x.mode = *static_cast<int*>(v);
        if (void* v = rp->svar("spawn_token"); v != nullptr) x.spawn = *static_cast<int*>(v);
        x.state = std::string(p->engine().state_name());
        x.driver_errors = rp->driver_errors();
        ObjId row = s.row;
        if (row == kInvalidObjId)
            if (auto comp = net.attr(s.mac, "MAC Parameters"); comp && std::holds_alternative<ObjId>(*comp))
                if (const auto& rows = net.object(std::get<ObjId>(*comp)).children; !rows.empty()) row = rows.front();
        if (row != kInvalidObjId) {
            auto rd = [&](const char* n) {
                auto v = net.attr(row, n);
                if (!v) return std::int64_t{-99};
                if (const auto* k = std::get_if<std::int64_t>(&*v)) return *k;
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
    r.ended = net.sim_ended();
    r.end_message = net.end_message();
    r.upper = g_seen;
    return r;
}

void print(const Ran& r) {
    for (std::size_t i = 0; i < r.st.size(); ++i) {
        const auto& x = r.st[i];
        std::printf("  st %zu state %s mode %d spawn %d row_mode %lld ring %lld addr %lld", i, x.state.c_str(), x.mode,
                    x.spawn, static_cast<long long>(x.row_mode), static_cast<long long>(x.ring_id),
                    static_cast<long long>(x.address));
        if (i < r.upper.size())
            std::printf(" | sent %lld rcvd %lld from %lld bits %lld at %lld ns", static_cast<long long>(r.upper[i].sent),
                        static_cast<long long>(r.upper[i].received), static_cast<long long>(r.upper[i].from),
                        static_cast<long long>(r.upper[i].bits), static_cast<long long>(r.upper[i].at_ns));
        std::printf("\n");
        for (const auto& e : x.driver_errors) std::printf("    driver: %s\n", e.c_str());
    }
    for (const auto& e : r.net_errors) std::printf("  net: %s\n", e.c_str());
    if (r.ended) std::printf("  ENDED: %s\n", r.end_message.c_str());
}

bool same(const UpperSeen& a, const UpperSeen& b) {
    return a.sent == b.sent && a.received == b.received && a.from == b.from && a.bits == b.bits && a.at_ns == b.at_ns;
}

void no_trouble(const Ran& r) {
    for (const auto& e : r.net_errors) UNSCOPED_INFO("net error: " << e);
    for (const auto& x : r.st)
        for (const auto& e : x.driver_errors) UNSCOPED_INFO("driver error: " << e);
    CHECK(r.net_errors.empty());
    CHECK_FALSE(r.ended);
    for (const auto& x : r.st) CHECK(x.driver_errors.empty());
}

// The frame the layer above hands down is 1000 bits; on the ring it carries the set fields of
// fddi_mac_fr as well (src/fddi_formats.cpp): sfs 72 + fc 8 + src_addr 16 + dest_addr 16 +
// fcs_efs 48 = 160 bits of overhead.
constexpr double kFrameBits = 1000.0 + 160.0;
// The model's own defaults, used when the simulation attributes are absent (:4095, :4111).
constexpr double kPropDelay = 3.3e-06;

}  // namespace

// ---- registration and delivery on a shared ring --------------------------------------------------

TEST_CASE("fddi_mac_v4 numbers the stations of a shared ring, lets one of them spawn the token, "
          "and delivers a frame only to the station it is addressed to",
          "[refport][pr][generated][fddi]") {
    for (int n : {3, 5}) {
        INFO(n << " stations");
        const Ran r = run_ring({.stations = n});
        no_trouble(r);
        REQUIRE(r.st.size() == static_cast<std::size_t>(n));
        for (int i = 0; i < n; ++i) {
            const StationState& x = r.st[static_cast<std::size_t>(i)];
            INFO("station " << i);
            // REG -> CLAIM -> INIT -> ... -> IDLE: the shared branch of REG (:3743-3952), whose
            // rows asked for "Shared" and whose neighbours are MACs that also say Shared (:3764).
            CHECK(x.state == "IDLE");
            CHECK(x.mode == kShared);
            // "Auto Assigned" ring and address (-2) are replaced in the row by what
            // fddi_addr_resolve_sup_v4 hands out: one ring, the stations in the order the ring
            // was walked from the first to register, from 0.
            CHECK(x.ring_id == 0);
            CHECK(x.address == i);
            // :2227 the station whose normalised address is "FDDI Spawn Station Offset" (0 when
            // the attribute is absent, :1953-1957) creates the token; no other does.
            CHECK(x.spawn == (i == 0 ? 1 : 0));
        }
        // Station 0 sends one 1000-bit packet to station 1's address at t = 0.1. Station 1 hands
        // it up once, with the source address in the fddi_mac_ind ICI (:4127, :2870-2916) and the
        // MAC's own fields stripped; nobody else receives anything.
        CHECK(r.upper[0].sent == 1);
        CHECK(r.upper[1].received == 1);
        CHECK(r.upper[1].from == 0);
        CHECK(r.upper[1].bits == 1000);
        for (int i = 0; i < n; ++i)
            if (i != 1) CHECK(r.upper[static_cast<std::size_t>(i)].received == 0);
        // Not before the frame could have crossed one hop: transmission at the model's 100
        // Mbit/s plus the propagation it charges.
        CHECK(r.upper[1].at_ns >= std::llround((0.1 + kFrameBits / 1e8 + kPropDelay) * 1e9));
        // REGRESSION PIN, ours, NOT measured on the reference: the instant this build delivers
        // it, which includes where the blocked token is re-injected (fddi_tk_unblock, :806-1000)
        // and so depends on the ring's size only up to the destination.
        CHECK(r.upper[1].at_ns == 100023180);
    }
}

TEST_CASE("fddi_mac_v4 in switched mode sends a frame after its transmission and one propagation delay",
          "[refport][pr][generated][fddi]") {
    const Ran r = run_ring({.stations = 2, .mode = kSwitched});
    no_trouble(r);
    REQUIRE(r.st.size() == 2);
    for (const StationState& x : r.st) {
        // REG's SWITCHED_MODE branch: no token, no claim.
        CHECK(x.state == "SWITCHED");
        CHECK(x.mode == kSwitched);
        CHECK(x.spawn == 0);
        CHECK(x.ring_id == 0);
    }
    REQUIRE(r.upper[1].received == 1);
    CHECK(r.upper[1].from == 0);
    CHECK(r.upper[1].bits == 1000);
    CHECK(r.upper[0].received == 0);
    // fddi_mac_switched_mode_pkt_send (:1560-1590): tx_time = size / 1e8 + Fddi_Prop_Delay, and
    // the frame is handed to the far MAC that much later, which passes it up on arrival.
    CHECK(r.upper[1].at_ns == std::llround((0.1 + kFrameBits / 1e8 + kPropDelay) * 1e9));
}

TEST_CASE("fddi_mac_v4 makes two MACs that disagree about their mode both switched, "
          "and a MAC left to the model's defaults is switched",
          "[refport][pr][generated][fddi]") {
    SECTION("a shared MAC whose neighbour is switched becomes switched (:3764-3790)") {
        const Ran r = run_ring({.stations = 2, .modes = {kShared, kSwitched}});
        no_trouble(r);
        REQUIRE(r.st.size() == 2);
        for (const StationState& x : r.st) {
            CHECK(x.state == "SWITCHED");
            CHECK(x.mode == kSwitched);
            // :3789 writes the decision back into the MAC's own row.
            CHECK(x.row_mode == 1);
        }
        CHECK(r.upper[1].received == 1);
    }
    SECTION("the .pr.m's own default row says Switched") {
        // No row of the test's: the one declare_fddi_mac_attributes builds from the .pr.m's
        // "Default (Host)" symbol, whose Operational Mode is "Switched".
        const Ran r = run_ring({.stations = 2, .own_row = false});
        no_trouble(r);
        REQUIRE(r.st.size() == 2);
        for (const StationState& x : r.st) {
            CHECK(x.state == "SWITCHED");
            CHECK(x.row_mode == 1);
        }
        CHECK(r.upper[1].received == 1);
        CHECK(r.upper[1].from == 0);
    }
}

TEST_CASE("fddi_mac_v4 with no link behind its transmitter does nothing", "[refport][pr][generated][fddi]") {
    const Ran r = run_ring({.stations = 2, .link = false});
    no_trouble(r);
    REQUIRE(r.st.size() == 2);
    for (const StationState& x : r.st) {
        // START's UNCONNECTED transition, and UNCONN keeps it there (:4450-4454).
        CHECK(x.state == "UNCONN");
        CHECK(x.mode == kNotConnected);
        // Nothing was registered: the row still says "Auto Assigned".
        CHECK(x.ring_id == -2);
        CHECK(x.address == -2);
    }
    CHECK(r.upper[0].sent == 1);
    CHECK(r.upper[1].received == 0);
}

TEST_CASE("fddi_mac_v4 gives two rings their own ids, continues the addresses, and runs each ring",
          "[refport][pr][generated][fddi]") {
    const Ran r = run_ring({.stations = 3, .rings = 2});
    no_trouble(r);
    REQUIRE(r.st.size() == 6);
    for (int i = 0; i < 6; ++i) {
        const StationState& x = r.st[static_cast<std::size_t>(i)];
        INFO("station " << i);
        CHECK(x.state == "IDLE");
        CHECK(x.ring_id == i / 3);
        CHECK(x.address == i);
        // The spawner is the first of EACH ring: FDDI_ADDR_NORM subtracts the ring's own lowest
        // address (Fddi_Min_Station, one per ring in FddiT_Ring_Attrs, :186-196).
        CHECK(x.spawn == (i % 3 == 0 ? 1 : 0));
    }
    CHECK(r.upper[1].received == 1);
    CHECK(r.upper[1].from == 0);
    CHECK(r.upper[4].received == 1);
    CHECK(r.upper[4].from == 3);
    for (int i : {0, 2, 3, 5}) CHECK(r.upper[static_cast<std::size_t>(i)].received == 0);
}

// The FDDI hub as a ring: every station on its own duplex link to a port of the reference's
// fddi_hub_proc, every MAC's row asking for "Switched" (the .pr.m's default). This is the case
// that makes the library FDDI hubs evidence about FDDI and not about a test's stand-in.
TEST_CASE("fddi_mac_v4 behind the reference's FDDI hub turns shared and forms one ring through it",
          "[refport][pr][generated][fddi][fddi_hub]") {
    for (int n : {2, 4}) {
        INFO(n << " stations");
        const Ran r = run_ring({.stations = n, .mode = kSwitched, .sends = 2, .hub = true});
        no_trouble(r);
        REQUIRE(r.st.size() == static_cast<std::size_t>(n));
        for (int i = 0; i < n; ++i) {
            const StationState& x = r.st[static_cast<std::size_t>(i)];
            INFO("station " << i);
            // :3797-3817: the far end of the link has no `MAC Parameters`, so the MAC takes it
            // for a hub, changes to Shared and writes that back into its row.
            CHECK(x.state == "IDLE");
            CHECK(x.mode == kShared);
            CHECK(x.row_mode == 0);
            // One ring through the hub, numbered in the order the hub passes a frame on
            // (fddi_hub_proc.pr.c:536-568), and one token.
            CHECK(x.ring_id == 0);
            CHECK(x.address == i);
            CHECK(x.spawn == (i == 0 ? 1 : 0));
        }
        CHECK(r.upper[0].sent == 2);
        CHECK(r.upper[1].received == 2);
        CHECK(r.upper[1].from == 0);
        CHECK(r.upper[1].bits == 1000);
        for (int i = 2; i < n; ++i) CHECK(r.upper[static_cast<std::size_t>(i)].received == 0);
        // REGRESSION PIN, ours, NOT measured on the reference: the second frame, sent at 0.11.
        CHECK(r.upper[1].at_ns == 110018740);
    }
}

// Under token acceleration (Fddi_Tk_Accelerate, 1 at :172) an idle ring's token is BLOCKED:
// fddi_tk_block (:751-804) records where it was and cancels every station's TRT timer, asking
// op_ev_time for each first and ending the simulation if the answer is OPC_TIME_INVALID; the
// next packet from above re-injects it (fddi_tk_unblock). Three packets 10 ms apart are three
// block-and-unblock rounds. That none of them ends the run is the valid side of finding K80 (d).
TEST_CASE("fddi_mac_v4 blocks the token of an idle ring and re-injects it for each packet",
          "[refport][pr][generated][fddi]") {
    const Ran r = run_ring({.stations = 3, .sends = 3});
    no_trouble(r);
    CHECK(r.upper[0].sent == 3);
    CHECK(r.upper[1].received == 3);
    CHECK(r.upper[1].from == 0);
    CHECK(r.upper[2].received == 0);
    // REGRESSION PIN, ours, NOT measured on the reference: the last of the three, sent at 0.12.
    CHECK(r.upper[1].at_ns == 120024500);
}

// The ring lives in one partition. Under transmission efficiency the MAC hands a frame or the
// token straight to the far MAC (op_pk_deliver_delayed, e.g. :735, :1583, :3388), and the model
// keeps network-wide state in file-scope variables (finding K80 (a); src/ref_network_wide_models.inc),
// so it is refused by name in a second partition. What is claimed is therefore the same result at
// every thread count and partition count with the ring in partition 0, and the refusal (below).
TEST_CASE("fddi_mac_v4 gives the same result at every thread count and partition count",
          "[refport][pr][generated][fddi][determinism]") {
    const Cfg base_cfg{.stations = 3, .sends = 3};
    const Ran base = run_ring(base_cfg);
    no_trouble(base);
    for (std::uint32_t partitions : {1u, 2u, 4u}) {
        for (std::uint32_t threads : {1u, 2u, 4u}) {
            INFO("partitions " << partitions << ", threads " << threads);
            Cfg c = base_cfg;
            c.partitions = partitions;
            c.threads = threads;
            const Ran r = run_ring(c);
            no_trouble(r);
            REQUIRE(r.upper.size() == base.upper.size());
            for (std::size_t i = 0; i < r.upper.size(); ++i) CHECK(same(r.upper[i], base.upper[i]));
            for (std::size_t i = 0; i < r.st.size(); ++i) {
                CHECK(r.st[i].state == base.st[i].state);
                CHECK(r.st[i].address == base.st[i].address);
            }
        }
    }
}

// Two rings, one per partition: refused in the model's name, not run wrong. The refusal ends the
// process, so this case is hidden and the ctest entry netlab_refport_refuses_fddi_ring_two_partitions
// runs it and expects that message (tests/expect_abort.cmake).
TEST_CASE("fddi_mac_v4 in two partitions aborts in the model's name", "[.fddi_two_abort]") {
    (void)run_ring({.stations = 3, .rings = 2, .partitions = 2, .threads = 2});
    FAIL("the run returned; it should have been refused");
}

// What the harness prints, for looking at a ring by hand: ./netlab_refport_tests "[.fddi_probe]".
TEST_CASE("fddi probe", "[.fddi_probe]") {
    for (int mode : {kShared, kSwitched})
        for (int n : {2, 3, 5}) {
            std::printf("mode %d stations %d\n", mode, n);
            print(run_ring({.stations = n, .mode = mode}));
        }
    std::printf("declarer row, 2 stations\n");
    print(run_ring({.stations = 2, .own_row = false}));
    std::printf("no link\n");
    print(run_ring({.stations = 2, .link = false}));
    std::printf("two rings of 3\n");
    print(run_ring({.stations = 3, .rings = 2}));
    std::printf("3 sends\n");
    print(run_ring({.stations = 3, .sends = 3}));
    for (int n : {2, 3, 4}) {
        std::printf("hub, %d stations, row Switched (the .pr.m default)\n", n);
        print(run_ring({.stations = n, .mode = kSwitched, .sends = 2, .hub = true}));
    }
}
