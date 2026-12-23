// ethcoax/eth_mac_v2 -- the reference's own coax Ethernet MAC, ported from the C the reference's
// op_mko generated (ref/src/eth_mac_v2.pr.c) -- run on this product's bus, and the same scenarios
// run with this product's own `ethernet_mac_v2` beside it.
//
// It is here, with the device census, because this is the one test target that links both the
// Ethernet module (the bus medium, the bus transceivers, the deference process) and the reference
// port. Each case asserts what the model's SOURCE says must hold and cites the line; where the
// two MACs differ the difference is asserted too, so that it cannot change unnoticed, and
// sim/docs/ethernet.md section 9 lists every one.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <format>
#include <fstream>
#include <functional>
#include <iostream>
#include <memory>
#include <optional>
#include <sstream>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "netlab/ethernet/builder.hpp"
#include "netlab/ethernet/bus.hpp"
#include "netlab/ethernet/formats.hpp"
#include "netlab/ethernet/transceiver.hpp"
#include "netlab/kernel/event.hpp"
#include "netlab/process/kp.hpp"
#include "netlab/process/module.hpp"
#include "netlab/refport/ref_process.hpp"

using namespace netlab;
using process::ObjId;
using process::ObjType;
using process::TopoAssoc;

namespace {

// The layer above the MAC. A remote interrupt with code N hands N packets to the MAC, each with
// an `eth_mac_request` ICI naming the destination; whatever the MAC sends up is recorded with the
// ICI it came with. Stream 0 both ways (EthBuilder wires it to the MAC's stream 1).
class CoaxLlc final : public process::Process {
public:
    struct Rx {
        SimTime time;
        std::uint64_t bits = 0;
        std::int64_t src = 0, dst = 0, type = 0;
        bool operator==(const Rx&) const = default;
    };
    static const process::FsmDef& table() {
        static const process::FsmDef def = [] {
            process::FsmDef d;
            d.model = "coax_test_llc";
            d.initial = "idle";
            d.states = {{"idle", false, "", "handle", "inject on a remote interrupt, record receptions"}};
            d.transitions = {{"idle", "idle", "", "", "tr_0"}};
            d.attributes = {
                {"packet size", process::AttrValue{std::int64_t{1000}}, "bits", "size of an injected packet", {}},
                {"dest addr", process::AttrValue{std::int64_t{-1}}, "", "destination address", {}},
            };
            d.intrpts.begsim = true;  // so that the first injection is handled and not spent entering `idle`
            d.doc = "Test higher layer for the coax MACs.";
            return d;
        }();
        return def;
    }
    const process::FsmDef& fsm() const override { return table(); }
    void bind(process::Binder& b) override { b.exec("handle", &CoaxLlc::handle); }
    const std::vector<Rx>& received() const { return rx_; }

private:
    void handle() {
        using namespace process::kp;
        const process::Interrupt& in = intrpt();
        if (in.type == process::IntrptType::Stream) {
            auto pk = op_pk_get(in.strm);
            if (!pk) return;
            Rx r;
            r.time = op_sim_time().value_or(SimTime{});
            r.bits = pk->size_bits();
            if (in.ici) {
                r.src = op_ici_attr_get_int64(*in.ici, "src_addr").value_or(-99);
                r.dst = op_ici_attr_get_int64(*in.ici, "dest_addr").value_or(-99);
                r.type = op_ici_attr_get_int64(*in.ici, "protocol_type").value_or(-99);
            }
            rx_.push_back(r);
            (void)op_pk_destroy(*pk);
            return;
        }
        if (in.type != process::IntrptType::Remote) return;
        const ObjId self = op_id_self().value_or(process::kInvalidObjId);
        std::int64_t size = 1000, dest = -1;
        (void)op_ima_obj_attr_get(self, "packet size", size);
        (void)op_ima_obj_attr_get(self, "dest addr", dest);
        for (int i = 0; i < std::max(in.code, 1); ++i) {
            auto pk = op_pk_create(static_cast<std::uint64_t>(size));
            if (!pk) return;
            auto ici = ethernet::create_ici(ethernet::fmt_name::kMacRequest);
            if (!ici) return;
            (void)op_ici_attr_set_int64(*ici, "dest_addr", dest);
            (void)op_ici_attr_set_int64(*ici, "protocol_type", 0x800);
            (void)op_ici_install(*ici);
            (void)op_pk_send(std::move(*pk), 0);
            (void)op_ici_install(std::nullopt);
        }
    }
    std::vector<Rx> rx_;
};

constexpr const char* kRef = "eth_mac_v2";       // the reference's, ported
constexpr const char* kOurs = "ethernet_mac_v2"; // this product's

SimTime us(double v) { return SimTime::from_ps(static_cast<std::int64_t>(std::llround(v * 1e6))); }
SimTime at(double us_after_one_second) { return SimTime::from_seconds(1.0) + us(us_after_one_second); }

// `segments` coax segments of `n` stations at 10 Mbit/s, segment s in partition s % partitions,
// station i of a segment at `offsets[i]` (or i * spacing) from the origin, segments after the
// first running `other_mac` when it is given, address
// 100 * (s + 1) + i: the reference's address pool is the network's, and a static address used
// twice ends the run (ref/src/oms_auto_addr_support.ex.c:322-332).
struct Coax {
    process::NetworkConfig cfg;
    std::unique_ptr<process::Network> net;
    std::unique_ptr<ethernet::EthShared> shared;
    std::unique_ptr<ethernet::EthBuilder> build;
    std::vector<ethernet::BusNode> bus;
    std::vector<ethernet::CoaxStation> st;  // segment-major

    Coax(const std::string& mac, int n, SimTime spacing, std::uint64_t seed = 1, std::uint32_t partitions = 1,
         std::uint32_t threads = 1, int segments = 1, std::vector<SimTime> offsets = {},
         const std::string& other_mac = "",
         const std::function<void(int, ethernet::StationOptions&)>& tweak = {}) {
        cfg.seed = seed;
        cfg.partitions = partitions;
        cfg.threads = threads;
        net = std::make_unique<process::Network>(cfg);
        shared = std::make_unique<ethernet::EthShared>();
        build = std::make_unique<ethernet::EthBuilder>(*net, *shared);
        // After the Ethernet module: `sink` is already in the registry, and that one refusal is
        // expected (register_ref_models attempts every model and reports the first failure).
        (void)refport::register_ref_models(net->models());
        REQUIRE(net->models().find("eth_mac_v2"));
        REQUIRE(refport::register_ethcoax_formats(net->formats()).has_value());
        REQUIRE(net->models().add<CoaxLlc>("coax_test_llc").has_value());
        for (int s = 0; s < segments; ++s) {
            const auto where = static_cast<kernel::PartitionId>(static_cast<std::uint32_t>(s) % partitions);
            bus.push_back(build->add_bus("coax" + std::to_string(s), n, ethernet::kRate10M, where));
            for (int i = 0; i < n; ++i) {
                const SimTime off = offsets.empty() ? SimTime::from_ps(static_cast<std::int64_t>(i) * spacing.ps())
                                                    : offsets[static_cast<std::size_t>(i)];
                build->set_tap_offset(bus.back(), i, off);
                ethernet::StationOptions opt;
                opt.mac_model = s > 0 && !other_mac.empty() ? other_mac : mac;
                opt.with_traffic_stack = false;
                opt.higher_model = "coax_test_llc";
                opt.address = 100 * (s + 1) + i;
                if (tweak) tweak(i, opt);
                st.push_back(build->add_coax_station("S" + std::to_string(s) + "_" + std::to_string(i), bus.back(), i,
                                                     opt, where));
            }
        }
    }
    const ethernet::CoaxStation& at_(int i) const { return st[static_cast<std::size_t>(i)]; }
    void inject(int station, SimTime when, std::int64_t dest, std::int64_t bits = 1000, int count = 1) {
        // The attributes are read when the interrupt is delivered, so one setting per station.
        net->set_attr(at_(station).mac_if, "packet size", process::AttrValue{bits});
        net->set_attr(at_(station).mac_if, "dest addr", process::AttrValue{dest});
        REQUIRE(net->post_remote(at_(station).mac_if, when, count).has_value());
    }
    void run(double seconds = 2.0) {
        REQUIRE(net->run_until(SimTime::from_seconds(seconds)).has_value());
        REQUIRE(net->errors().empty());
        REQUIRE(!net->sim_ended());
    }
    std::vector<process::Sample> stat(ObjId m, std::string_view name) const {
        const auto* s = net->local_stat(m, name);
        return s ? *s : std::vector<process::Sample>{};
    }
    // Times the transmitter of station i went busy (level 1), and idle again (level 0; the 0 the
    // transmitter writes at the start of the run is left out).
    std::vector<SimTime> edges(int i, double level) const {
        std::vector<SimTime> out;
        for (const auto& s : stat(at_(i).tx, ethernet::stat_name::kBusTxBusy))
            if (s.value == level && s.time > SimTime{}) out.push_back(s.time);
        return out;
    }
    std::vector<SimTime> times(int i, std::string_view name, std::optional<double> value = std::nullopt) const {
        std::vector<SimTime> out;
        for (const auto& s : stat(at_(i).mac, name))
            if (!value || s.value == *value) out.push_back(s.time);
        return out;
    }
    std::vector<double> values(int i, std::string_view name) const {
        std::vector<double> out;
        for (const auto& s : stat(at_(i).mac, name)) out.push_back(s.value);
        return out;
    }
    const std::vector<CoaxLlc::Rx>& rx(int i) const {
        auto* m = net->module(at_(i).mac_if);
        return dynamic_cast<CoaxLlc&>(*m->process(m->root())).received();
    }
    std::string state(int i) const {
        auto* m = net->module(at_(i).mac);
        return std::string(m->process(m->root())->engine().state_name());
    }
    // Everything a run produced that a second run must reproduce.
    std::string digest() const {
        std::ostringstream os;
        for (std::size_t i = 0; i < st.size(); ++i) {
            const int k = static_cast<int>(i);
            os << "S" << i << " up";
            for (const SimTime t : edges(k, 1.0)) os << ' ' << t.ps();
            os << " down";
            for (const SimTime t : edges(k, 0.0)) os << ' ' << t.ps();
            // Every local statistic ethcoax/eth_mac_v2 registers (ref/src/eth_mac_v2.pr.c:689-711).
            for (const char* n : {"Ethcoax.Load (packets)", "Ethcoax.Load (bits)", "Ethcoax.Load (packets/sec)",
                                  "Ethcoax.Load (bits/sec)", "Ethcoax.Collision Count",
                                  "Ethcoax.Traffic Received (packets)", "Ethcoax.Traffic Received (bits)",
                                  "Ethcoax.Traffic Received (packets/sec)", "Ethcoax.Traffic Received (bits/sec)",
                                  "Ethcoax.Delay (sec)", "Ethcoax.Transmission Attempts", "Ethcoax.Frame Waiting"}) {
                os << " | " << n;
                for (const auto& s : stat(at_(k).mac, n)) os << ' ' << s.time.ps() << '=' << s.value;
            }
            os << " | rx";
            for (const auto& r : rx(k)) os << ' ' << r.time.ps() << ':' << r.bits << ':' << r.src << ':' << r.type;
            os << '\n';
        }
        os << "global Delay";
        for (const auto& s : net->global_stat("Ethcoax.Delay (sec)")) os << ' ' << s.time.ps() << '=' << s.value;
        os << '\n';
        return os.str();
    }
};

constexpr double kBit = 0.1;          // us at 10 Mbit/s
constexpr double kJam = 32 * kBit;    // JAM_SIZE (ref/src/eth_mac_v2.pr.c:71), 3.2 us
constexpr double kSlot = 512 * kBit;  // SLOT_TIME (:62), 51.2 us
constexpr double kGap = 9.6;          // the deference process's interframe spacing
// A 1000-bit payload in the reference's `ethernet` frame: 1000 + 208 header bits (:557-559
// pads a frame below 576 bits; this one is above it).
constexpr double kFrame = 1208 * kBit;

// The reference's MAC runs under the reference's order of one instant only: under this kernel's
// default it is refused by name (finding K83, refport/src/refport_models.cpp,
// eth_mac_v2_order_refusal). Every case that runs it skips under the default order, and
// netlab_eth_mac_v2_lineage_tests (model/CMakeLists.txt) runs them under NETLAB_EVENT_ORDER=lineage.
bool reference_order() { return kernel::default_event_order() != kernel::EventOrder::Source; }
#define NEEDS_REFERENCE_ORDER()                                                                    \
    do {                                                                                           \
        if (!reference_order())                                                                    \
            SKIP("eth_mac_v2 is refused under the default order of one instant (finding K83); "    \
                 "netlab_eth_mac_v2_lineage_tests runs this case");                               \
    } while (false)

}  // namespace

// ethcoax/eth_mac_v2's FRM_START goes to TX_START only on DEFERENCE_OFF (ref/src/eth_mac_v2.pr.c
// :1103) and otherwise waits in DEF_WAIT for DEFERENCE_LOW (:1169); TX_START records the start
// time and sends (:1189-1222). So a station handed a frame while another's carrier is at its tap
// starts one interframe gap after that carrier has passed, and nobody collides.
TEST_CASE("eth_mac_v2 on a bus defers to a carrier and starts one gap after it", "[eth_mac_v2][bus]") {
    NEEDS_REFERENCE_ORDER();
    for (const char* mac : {kRef, kOurs}) {
        INFO(mac);
        Coax c(mac, 3, us(2));
        c.inject(0, at(0), 102);
        c.inject(2, at(50), 100);  // S0's carrier is at S2's tap from 4 us to 124.8 us
        c.run();
        CHECK(c.edges(0, 1.0) == std::vector<SimTime>{at(0)});
        CHECK(c.edges(0, 0.0) == std::vector<SimTime>{at(kFrame)});
        const double start = 4 + kFrame + kGap;
        CHECK(c.edges(2, 1.0) == std::vector<SimTime>{at(start)});
        CHECK(c.edges(2, 0.0) == std::vector<SimTime>{at(start + kFrame)});
        // Frame Waiting rises when FRM_START takes the frame (:1088) and falls at TX_START (:1202).
        CHECK(c.times(2, "Ethcoax.Frame Waiting", 1.0) == std::vector<SimTime>{at(50)});
        CHECK(c.times(2, "Ethcoax.Frame Waiting", 0.0).back() == at(start));
        for (int i : {0, 2}) {
            CHECK(c.times(i, "Ethcoax.Collision Count").empty());
            CHECK(c.values(i, "Ethcoax.Transmission Attempts") == std::vector<double>{1.0});
        }
        // Each frame reaches the station it was for when its last bit passes that tap, with the
        // ICI the MAC builds (:349-369): the sender's address and the type the layer above gave.
        REQUIRE(c.rx(2).size() == 1);
        CHECK(c.rx(2)[0] == CoaxLlc::Rx{at(4 + kFrame), 1000, 100, 102, 0x800});
        REQUIRE(c.rx(0).size() == 1);
        CHECK(c.rx(0)[0] == CoaxLlc::Rx{at(start + kFrame + 4), 1000, 102, 100, 0x800});
        CHECK(c.rx(1).empty());  // addressed to neither, and the MAC is not promiscuous (:321)
        CHECK(c.state(0) == "TX_WAIT");
        CHECK(c.state(2) == "TX_WAIT");
    }
}

// TXEV_WAIT -> COLLISION on the collision-detect wire going to 1 (:1291); COLLISION counts it and
// jams for JAM_SIZE bits (:1316-1317); TX_ABORT sends `abort` to the transmitter's channel
// (:1397) and, the fragment being shorter than a slot and the attempts under the limit, goes to
// BACKOFF (:1405-1410), which draws (int) uniform(0, 2) slots on the first collision (:1452-1469)
// and, on the backoff's end, sends at once if deference is off or raises Frame Waiting and waits
// for it otherwise (:1518-1519).
TEST_CASE("eth_mac_v2 on a bus detects a collision, jams, aborts and backs off in slots", "[eth_mac_v2][bus]") {
    NEEDS_REFERENCE_ORDER();
    std::set<int> slots_seen;
    int repeats = 0;
    for (std::uint64_t seed = 1; seed <= 12; ++seed) {
        INFO("seed " << seed);
        Coax c(kRef, 2, us(2), seed);
        c.inject(0, at(0), 101);
        c.inject(1, at(0), 100);
        c.run();
        const double abort_at = 2 + kJam;  // the other's carrier arrives after 2 us; 32 bits of jam
        for (int i : {0, 1}) {
            INFO("station " << i);
            const auto up = c.edges(i, 1.0);
            const auto down = c.edges(i, 0.0);
            const auto coll = c.times(i, "Ethcoax.Collision Count");
            REQUIRE(up.size() >= 2);
            REQUIRE(down.size() == up.size());
            CHECK(up[0] == at(0));
            CHECK(coll[0] == at(2));
            CHECK(down[0] == at(abort_at));  // the abort, not the frame's end
            // A second collision when both drew the same slot count; every transmission but the
            // last ended in one, and the attempts are the transmissions.
            CHECK(coll.size() == up.size() - 1);
            CHECK(c.values(i, "Ethcoax.Transmission Attempts").back() == static_cast<double>(up.size()));
            repeats += up.size() > 2 ? 1 : 0;
            // The first backoff ended on a whole slot after the abort -- either straight to
            // TX_START, or through DEF_WAIT, raising Frame Waiting at that instant.
            const auto waiting = c.times(i, "Ethcoax.Frame Waiting", 1.0);
            REQUIRE(waiting.size() >= 1);
            const SimTime backoff_end = waiting.size() >= 2 ? std::min(waiting[1], up[1]) : up[1];
            const double slots = (backoff_end - at(abort_at)).seconds() * 1e6 / kSlot;
            CHECK(std::abs(slots - std::round(slots)) < 1e-9);
            CHECK((std::lround(slots) == 0 || std::lround(slots) == 1));
            slots_seen.insert(static_cast<int>(std::lround(slots)));
            CHECK(c.state(i) == "TX_WAIT");
        }
        // Whoever went second heard the first and received it; the first received the second.
        CHECK(c.rx(0).size() == 1);
        CHECK(c.rx(1).size() == 1);
    }
    CHECK(slots_seen == std::set<int>{0, 1});  // both draws of uniform(0, 2) occur over 12 seeds
    CHECK(repeats > 0);                        // and so does the same draw at both stations
}

// TX_ABORT: `if (frag_time > SLOT_TIME) tx_comp_status = STATUS_ERR_LATE_COLL` (:1405-1406), and
// a late collision goes to FRM_END (:1423), which destroys the frame (:1542) -- no backoff, no
// second attempt, and nothing written to Transmission Attempts, which only XMITTING_LOW writes
// (:1283).
// Stations 60 us apart: S1 starts 55 us after S0, before S0's carrier reaches it; S1 hears S0 at
// 60 us (a 5 us fragment, retried) and S0 hears S1 at 115 us (a 115 us fragment, late).
TEST_CASE("eth_mac_v2 on a bus gives up a frame after a late collision", "[eth_mac_v2][bus]") {
    NEEDS_REFERENCE_ORDER();
    Coax c(kRef, 2, us(60));
    c.inject(0, at(0), 101);
    c.inject(1, at(55), 100);
    c.run();
    CHECK(c.times(0, "Ethcoax.Collision Count") == std::vector<SimTime>{at(115)});
    CHECK(c.times(1, "Ethcoax.Collision Count") == std::vector<SimTime>{at(60)});
    CHECK(c.edges(0, 1.0) == std::vector<SimTime>{at(0)});
    CHECK(c.edges(0, 0.0) == std::vector<SimTime>{at(115 + kJam)});
    CHECK(c.values(0, "Ethcoax.Transmission Attempts").empty());
    CHECK(c.rx(1).empty());  // S0's frame is gone
    REQUIRE(c.edges(1, 1.0).size() == 2);
    CHECK(c.values(1, "Ethcoax.Transmission Attempts") == std::vector<double>{2.0});
    REQUIRE(c.rx(0).size() == 1);
    CHECK(c.rx(0)[0].src == 101);
}

// The comparison. Each scenario is run with the reference's MAC and with this product's on the
// same bus, deference process and transceivers; sim/docs/ethernet.md section 9 lists each result.
TEST_CASE("eth_mac_v2 and ethernet_mac_v2 on the same bus", "[eth_mac_v2][bus][compare]") {
    NEEDS_REFERENCE_ORDER();
    struct Scenario {
        const char* name;
        int n;
        double spacing;
        std::vector<std::tuple<int, double, std::int64_t, std::int64_t>> frames;  // station, us, dest, bits
    };
    const std::vector<Scenario> scenarios = {
        {"deference", 3, 2, {{0, 0, 102, 1000}, {2, 50, 100, 1000}}},
        {"collision", 2, 2, {{0, 0, 101, 1000}, {1, 0, 100, 1000}}},
        {"three-way", 3, 1, {{0, 0, 101, 400}, {1, 0, 102, 1000}, {2, 0, 100, 12000}}},
        {"late collision", 2, 60, {{0, 0, 101, 1000}, {1, 55, 100, 1000}}},
        {"short frame padded", 2, 2, {{0, 0, 101, 8}}},
        {"broadcast", 3, 2, {{1, 0, -1, 1000}}},
        {"backlog", 4, 3, {{0, 0, 101, 1000}, {0, 0, 102, 1000}, {1, 0, 103, 1000}, {2, 0, 100, 1000}, {3, 1, 101, 1000}}},
    };
    for (const Scenario& sc : scenarios)
        for (std::uint64_t seed : {1u, 2u, 3u}) {
            std::string d[2];
            for (int k = 0; k < 2; ++k) {
                Coax c(k == 0 ? kRef : kOurs, sc.n, us(sc.spacing), seed);
                for (const auto& [s, t, dest, bits] : sc.frames) c.inject(s, at(t), dest, bits);
                c.run();
                d[k] = c.digest();
            }
            INFO(sc.name << " seed " << seed << "\neth_mac_v2:\n" << d[0] << "ethernet_mac_v2:\n" << d[1]);
            CHECK(d[0] == d[1]);
        }
}

// Two of the comparisons section 9 of sim/docs/ethernet.md listed as not made (2026-12-23), the
// same way: every statistic sample, every transmitter edge and every delivery, seeds 1-3.
//  * Auto-assigned addresses: every station's `Address` is Auto Assigned (-2), so the reference's
//    MAC takes its address from oms_aa (ref/src/eth_mac_v2.pr.c:740) and ours from this
//    module's pool; two broadcasts, whose deliveries carry the source address each pool gave.
//  * Promiscuous mode: a third station with `Promiscuous Mode` enabled hears a unicast exchange
//    between the other two (ref/src/eth_mac_v2.pr.c:319-321 accepts a frame not sent by itself).
TEST_CASE("eth_mac_v2 and ethernet_mac_v2: auto-assigned addresses and promiscuous mode", "[eth_mac_v2][bus][compare]") {
    NEEDS_REFERENCE_ORDER();
    struct Scenario {
        const char* name;
        std::function<void(int, ethernet::StationOptions&)> tweak;
        std::vector<std::tuple<int, double, std::int64_t>> frames;  // station, us, dest
        int listener;     // the station whose deliveries are asserted besides the digest
        std::size_t heard;
    };
    const std::vector<Scenario> scenarios = {
        {"auto-assigned addresses", [](int, ethernet::StationOptions& o) { o.address = -2; },
         {{1, 0, -1}, {0, 500, -1}}, 2, 2},
        {"promiscuous", [](int i, ethernet::StationOptions& o) { o.promiscuous = (i == 2); },
         {{0, 0, 101}, {1, 500, 100}}, 2, 2},
    };
    for (const Scenario& sc : scenarios)
        for (std::uint64_t seed : {1u, 2u, 3u}) {
            std::string d[2];
            for (int k = 0; k < 2; ++k) {
                Coax c(k == 0 ? kRef : kOurs, 3, us(2), seed, 1, 1, 1, {}, "", sc.tweak);
                for (const auto& [s, t, dest] : sc.frames) c.inject(s, at(t), dest);
                c.run();
                CHECK(c.rx(sc.listener).size() == sc.heard);
                d[k] = c.digest();
            }
            INFO(sc.name << " seed " << seed << "\neth_mac_v2:\n" << d[0] << "ethernet_mac_v2:\n" << d[1]);
            CHECK(d[0] == d[1]);
        }
}

// Finding K83. Six stations 1 us apart, each handed 8 frames to the next at one instant: a load
// that releases stations at the end of their interframe gaps at instants where other stations'
// carriers reach their taps (the deference process lowers deference with a frame waiting whatever
// the carrier: the reference's eth_defer_v2, DEF_OFF -> FRM_WAIT on FRAME_WAITING, in the C its
// op_mko generates, and this product's DeferProcess, ethernet/src/bus.cpp, alike). What the
// reference's MAC must do there is what its source says: it knows a collision by
// COLL_DET_HIGH in TXEV_WAIT (ref/src/eth_mac_v2.pr.c:1290-1300), so a frame it finishes as
// sent (`Transmission Attempts` written on XMITTING_LOW, :1281-1284) is one no other carrier
// overlapped -- and every such frame must arrive. Under the reference's order of one instant
// all 48 do, at seeds 1-3, as with ethernet_mac_v2, and under sixteen attempts. Under this
// kernel's default order they did not (15, 3 and 4 of 48): the MAC was refused there for it.
TEST_CASE("eth_mac_v2 under a burst on six stations: every frame finished as sent arrives (K83)", "[eth_mac_v2][bus][compare][k83]") {
    NEEDS_REFERENCE_ORDER();
    for (std::uint64_t seed : {1u, 2u, 3u})
        for (int k = 0; k < 2; ++k) {
            INFO((k == 0 ? kRef : kOurs) << " seed " << seed);
            Coax c(k == 0 ? kRef : kOurs, 6, us(1), seed);
            for (int i = 0; i < 6; ++i) c.inject(i, at(0), 100 + (i + 1) % 6, 1000, 8);
            c.run(4.0);
            std::size_t got = 0, sent = 0, collisions = 0;
            for (int i = 0; i < 6; ++i) {
                got += c.rx(i).size();
                CHECK(c.rx((i + 5) % 6).size() == 8);  // all 8 of station i-1's, to station i
                const auto attempts = c.values(i, "Ethcoax.Transmission Attempts");
                sent += attempts.size();  // one sample per frame finished without an error
                for (double a : attempts) CHECK(a < 16.0);
                collisions += c.values(i, "Ethcoax.Collision Count").size();
                CHECK(c.state(i) == "TX_WAIT");
            }
            CHECK(sent == 48);
            CHECK(got == 48);
            CHECK(collisions > 0);  // the load does contend
        }
}

// Under the default order the reference's coax MAC is refused by name, before the run starts, in
// a lone station as in a bridge (refport/src/refport_models.cpp, eth_mac_v2_order_refusal).
TEST_CASE("eth_mac_v2 is refused by name under the default order of one instant (K83)", "[eth_mac_v2][bus][k83]") {
    Coax c(kRef, 2, us(1), 1);
    c.inject(0, at(0), 101);
    const auto r = c.net->run_until(SimTime::from_seconds(1.01));
    if (reference_order()) {
        REQUIRE(r.has_value());
        CHECK(c.net->errors().empty());
        CHECK(c.rx(1).size() == 1);
        return;
    }
    bool named = false;
    for (const auto& e : c.net->errors())
        named = named || (e.message.find("eth_mac_v2: refused under this kernel's default order") != std::string::npos &&
                          e.message.find("finding K83") != std::string::npos);
    CHECK(named);
    CHECK(c.rx(1).empty());
}

// K83, the trace: every edge of both MACs' burst, as one timeline per run, written to the file
// NETLAB_K83_TRACE names (one file per MAC: <name>.ref, <name>.ours; NETLAB_K83_SEED picks the
// seed). Hidden; run by hand, under NETLAB_EVENT_ORDER=lineage since the reference's MAC is
// refused under the default order. Taken under the default order before that refusal (tree
// 4ba7a8dc), it is what found K83's cause: at seed 1, of the 48 transmissions the reference's MAC
// finished as sent, the 15 that arrived were the 15 during which its tap never went into
// collision, and the 33 that did not were the 33 it began with its tap's collision status
// already at 1.
TEST_CASE("K83 trace: the burst on six stations, every edge of both MACs", "[.k83_trace]") {
    const char* out = std::getenv("NETLAB_K83_TRACE");
    REQUIRE(out != nullptr);
    const std::uint64_t seed = std::getenv("NETLAB_K83_SEED") ? std::strtoull(std::getenv("NETLAB_K83_SEED"), nullptr, 10) : 1;
    for (int k = 0; k < 2; ++k) {
        Coax c(k == 0 ? kRef : kOurs, 6, us(1), seed);
        for (int i = 0; i < 6; ++i) c.inject(i, at(0), 100 + (i + 1) % 6, 1000, 8);
        c.run(4.0);
        std::vector<std::pair<std::int64_t, std::string>> ev;
        const auto add = [&](SimTime t, std::string s) { ev.emplace_back(t.ps(), std::move(s)); };
        for (int i = 0; i < 6; ++i) {
            for (const auto& s : c.stat(c.at_(i).tx, ethernet::stat_name::kBusTxBusy))
                if (s.time > SimTime{}) add(s.time, std::format("S{} tx {}", i, s.value));
            for (const char* n : {"Ethcoax.Collision Count", "Ethcoax.Transmission Attempts", "Ethcoax.Frame Waiting",
                                  "Ethcoax.Deference Variable"})
                for (const auto& s : c.stat(c.at_(i).mac, n)) add(s.time, std::format("S{} mac {} {}", i, n, s.value));
            for (const auto& s : c.stat(c.at_(i).defer, "Ethcoax.Deference Variable"))
                add(s.time, std::format("S{} defer {}", i, s.value));
            for (const char* n : {"bus receiver.busy", "bus receiver.collision status"})
                for (const auto& s : c.stat(c.bus[0].medium, std::format("{} {}", n, i)))
                    if (s.time > SimTime{}) add(s.time, std::format("S{} tap {} {}", i, n, s.value));
            for (const auto& r : c.rx(i)) add(r.time, std::format("S{} RX from {} bits {}", i, r.src, r.bits));
        }
        std::stable_sort(ev.begin(), ev.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
        std::ofstream f(std::string(out) + (k == 0 ? ".ref" : ".ours"));
        for (const auto& [t, s] : ev) f << std::format("{:.3f} ", (static_cast<double>(t) / 1e6) - 1e6) << s << '\n';
    }
}

// Two segments, one per partition: the reference's MAC on one, this product's on the other, which
// is as far as the reference's MAC may be spread -- it keeps the network's address pool in a
// file-scope variable (ref/src/oms_auto_addr_support.ex.c:92, finding K50), so modules of it in
// two partitions are refused (the case after this one). Every statistic sample and every delivery
// is the same under 1 partition and under 2 at 1, 2, 4 and 8 threads.
TEST_CASE("eth_mac_v2 on a bus: identical across partitions and threads", "[eth_mac_v2][bus][determinism]") {
    NEEDS_REFERENCE_ORDER();
    const auto run = [](std::uint32_t parts, std::uint32_t threads) {
        Coax c(kRef, 3, us(2), 7, parts, threads, 2, {}, kOurs);
        for (int s = 0; s < 2; ++s) {
            const std::int64_t base = 100 * (s + 1);
            c.inject(3 * s + 0, at(0), base + 1, 1000, 3);
            c.inject(3 * s + 1, at(0), base + 2, 600, 2);
            c.inject(3 * s + 2, at(1), -1, 1500, 2);
        }
        c.run();
        return c.digest();
    };
    const std::string base = run(1, 1);
    CHECK(base.find("rx ") != std::string::npos);
    for (std::uint32_t threads : {1u, 2u, 4u, 8u}) {
        INFO("2 partitions, " << threads << " threads");
        CHECK(run(2, threads) == base);
    }
}

// Hidden: it aborts, by design, naming the model. ctest's netlab_device_refuses_eth_mac_v2_split
// runs it and requires the message (sim/modules/model/CMakeLists.txt).
TEST_CASE("eth_mac_v2 on two buses in two partitions is refused by name", "[.eth_mac_v2_split_abort]") {
    Coax c(kRef, 2, us(2), 1, 2, 1, 2);
    c.inject(0, at(0), 101);
    (void)c.net->run_until(SimTime::from_seconds(2.0));
}

// A bus and everything on it share a partition (sim/docs/process.md 8.1a); a station placed in
// another is refused when the run starts. Until 2026-12-22 it was silently cut off instead: the
// builder ignored the refusal of its streams, and the medium's partition check never fired.
TEST_CASE("eth_mac_v2 on a bus: a station in another partition is refused", "[eth_mac_v2][bus]") {
    process::NetworkConfig cfg;
    cfg.partitions = 2;
    process::Network net(cfg);
    ethernet::EthShared shared;
    ethernet::EthBuilder build(net, shared);
    (void)refport::register_ref_models(net.models());
    REQUIRE(refport::register_ethcoax_formats(net.formats()).has_value());
    REQUIRE(net.models().add<CoaxLlc>("coax_test_llc").has_value());
    const auto bus = build.add_bus("coax", 2, ethernet::kRate10M, 0);
    for (int i = 0; i < 2; ++i) {
        ethernet::StationOptions opt;
        // The reference's MAC with the bus, this product's in the other partition: two modules of
        // eth_mac_v2 in two partitions would be refused before the bus is (the case below).
        opt.mac_model = i == 0 ? kRef : kOurs;
        opt.with_traffic_stack = false;
        opt.higher_model = "coax_test_llc";
        opt.address = 100 + i;
        (void)build.add_coax_station("S" + std::to_string(i), bus, i, opt, static_cast<kernel::PartitionId>(i));
    }
    // Its zero-delay streams to the medium are refused when they are made, so the tap is what says
    // so: the run does not start.
    const auto r = net.run_until(SimTime::from_seconds(0.01));
    REQUIRE(!r.has_value());
    CHECK(r.error() == process::KpError::CrossPartition);
    CHECK(net.objects_of(process::ObjType::LinkTap).size() == 1);  // the station in partition 0 has one
}

// Finding K72 (the order of one instant's events), PROVISIONAL: the reference runs the events of
// one instant in the order they were scheduled, this kernel by source module, and that ordering is
// being changed on another branch. Two stations 41.6 us apart both start at once; the collision
// is seen at 41.6 us, both abort at 44.8 us, and the other's carrier has left each tap at 86.4 us,
// so the deference process lowers deference one gap later, at 96.0 us -- which is exactly
// 44.8 + one slot. A station that drew one slot (seed 1: S1) therefore meets, at one instant, its
// own backoff's end (scheduled at 44.8 us) and the deference wire falling (written at 96.0 us by
// the deference process's spacing interrupt, scheduled at 86.4 us). Here the MAC goes first in
// both orders: it was scheduled first, and it was created before the deference process. It reads
// deference 1, goes to DEF_WAIT raising Frame Waiting (ref/src/eth_mac_v2.pr.c:1519), and the
// falling edge sends it in the same instant: Frame Waiting 1 then 0 at 96.0 us. In the other order
// it would read 0 and go straight to TX_START: the same transmission instant, without that pair of
// samples. What this pins is what this kernel does today, for both MACs.
TEST_CASE("eth_mac_v2 on a bus: a backoff ending as deference falls (K72, provisional)", "[eth_mac_v2][bus][k72]") {
    NEEDS_REFERENCE_ORDER();
    for (const char* mac : {kRef, kOurs}) {
        INFO(mac);
        Coax c(mac, 2, us(41.6), 1);
        c.inject(0, at(0), 101);
        c.inject(1, at(0), 100);
        c.run();
        const auto up = c.edges(1, 1.0);
        REQUIRE(up.size() >= 2);
        CHECK(c.times(1, "Ethcoax.Collision Count").front() == at(41.6));
        CHECK(c.edges(1, 0.0).front() == at(41.6 + kJam));
        CHECK(up[1] == at(41.6 + kJam + kSlot));
        CHECK(at(41.6 + kJam + kSlot) == at(2 * 41.6 + kJam + kGap));  // the coincidence itself
        const auto fw = c.stat(c.at_(1).mac, "Ethcoax.Frame Waiting");
        std::vector<double> at_96;
        for (const auto& smp : fw)
            if (smp.time == up[1]) at_96.push_back(smp.value);
        CHECK(at_96 == std::vector<double>{1.0, 0.0});
    }
}
