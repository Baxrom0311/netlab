// The 802.11ax access point and station of sim/modules/ns3dev (sim/docs/ns3dev.md): process models
// on the KP layer whose radio is one ns-3.46 BSS (src/bss.hpp), hosted by sim/modules/ns3host in a
// world whose events the access point's own module runs (an ns3host::EventPort).
//
// Provenance: our own code.
#include "netlab/ns3dev/models.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "bss.hpp"
#include "netlab/ns3host/world.hpp"
#include "netlab/packet/format.hpp"
#include "netlab/process/kp.hpp"
#include "netlab/process/process.hpp"

namespace netlab::ns3dev {
namespace {

using namespace netlab::process;
using namespace netlab::process::kp;

constexpr std::uint32_t kNoContext = 0xffffffffu;  // ns3::Simulator::NO_CONTEXT
constexpr std::uint16_t kEtherTypeIpv4 = 0x0800;
constexpr int kCodeNs3 = 1;      // a procedure interrupt that runs one ns-3 event
constexpr int kCodeDeferred = 2;  // one that hands a packet held for ns-3's next time step

std::string sv(std::string_view s) { return std::string(s); }

std::string attr_str(ObjId obj, std::string_view name, std::string fallback) {
    std::string v;
    return op_ima_obj_attr_get(obj, name, v) ? v : fallback;
}
double attr_dbl(ObjId obj, std::string_view name, double fallback) {
    double v = fallback;
    return op_ima_obj_attr_get(obj, name, v) ? v : fallback;
}
std::int64_t attr_int(ObjId obj, std::string_view name, std::int64_t fallback) {
    std::int64_t v = fallback;
    return op_ima_obj_attr_get(obj, name, v) ? v : fallback;
}

Stathandle reg(std::string_view name) {
    return op_stat_reg(sv(kStatGroup) + "." + std::string(name), OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL)
        .value_or(Stathandle{});
}
StatDef stat(std::string_view name, std::string doc) {
    StatDef d;
    d.group = sv(kStatGroup);
    d.name = std::string(name);
    d.doc = std::move(doc);
    return d;
}

// The attributes both models read for a device's place in the BSS.
void position_attrs(std::vector<AttrDef>& a) {
    a.push_back({"Position X (m)", AttrValue{0.0}, "m", "the device's x coordinate in the BSS's frame", {}});
    a.push_back({"Position Y (m)", AttrValue{0.0}, "m", "the device's y coordinate", {}});
    a.push_back({"Position Z (m)", AttrValue{0.0}, "m", "the device's height", {}});
}
ns3dev_bss::Position position_of(ObjId module) {
    return {attr_dbl(module, "Position X (m)", 0), attr_dbl(module, "Position Y (m)", 0),
            attr_dbl(module, "Position Z (m)", 0)};
}

// The access point's module runs its world's events as its own procedure interrupts.
class ProcessPort final : public ns3host::EventPort {
public:
    SimTime now() const override { return op_sim_time().value_or(SimTime{}); }
    void schedule(std::uint32_t slot, SimTime at) override {
        if (closing_) return;
        if (slot >= h_.size()) h_.resize(slot + 1);
        auto h = op_intrpt_schedule_call(
            at, kCodeNs3, [this](void* arg) { fire(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(arg))); },
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(slot)));
        if (!h) {
            (void)op_sim_error(OPC_SIM_ERROR_ABORT, sv(kApModel) + ": an ns-3 event could not be scheduled");
            return;
        }
        h_[slot] = *h;
    }
    bool cancel(std::uint32_t slot) override {
        if (closing_ || slot >= h_.size()) return false;
        if (!op_ev_pending(h_[slot]).value_or(false)) return false;
        return op_ev_cancel(h_[slot]).has_value();
    }
    void attach(ns3host::World* w) { w_ = w; }
    void close() { closing_ = true; }

private:
    void fire(std::uint32_t slot) {
        if (w_ != nullptr && !closing_) w_->fire(slot);
    }
    ns3host::World* w_ = nullptr;
    std::vector<Evhandle> h_;
    bool closing_ = false;
};

// ---- the station ------------------------------------------------------------------------------

class WifiAxSta final : public Process {
public:
    static const FsmDef& table() {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = sv(kStaModel);
            d.initial = "init";
            d.states = {{"init", true, "init", "", "registers the statistics"},
                        {"run", false, "", "run", "relays the upper side to the access point and back"}};
            d.transitions = {{"init", "run", "default", "", "tr_init"}, {"run", "run", "", "", "tr_run"}};
            d.attributes.push_back({"SSID", AttrValue{std::string("netlab")}, "",
                                    "the BSS to join: must be the access point's", {}});
            position_attrs(d.attributes);
            d.statistics = {
                stat("Data Received (bits/sec)", "MSDUs this station's MAC handed up, in bits, then 0"),
                stat("Data Sent (bits/sec)", "packets handed to this station's MAC from its upper side"),
                stat("Rx MCS", "the HE MCS of the PPDU that carried each MSDU received (-1: not HE SU)"),
                stat("Rx Signal (dBm)", "the most recent RSSI from the access point when each MSDU was received"),
            };
            d.state_vars = {"Stathandle rx_bps_, tx_bps_, rx_mcs_, rx_rssi_"};
            d.intrpts.begsim = true;
            d.doc = "An 802.11ax station of ns-3.46: its MAC and PHY run in the access point's BSS "
                    "(sim/docs/ns3dev.md). Stream 0 is its upper side, stream pair 1 the association.";
            return d;
        }();
        return def;
    }
    const FsmDef& fsm() const override { return table(); }
    void bind(Binder& b) override {
        b.exec("init", &WifiAxSta::init_enter);
        b.exec("run", &WifiAxSta::run_exit);
    }

private:
    void init_enter() {
        rx_bps_ = reg("Data Received (bits/sec)");
        tx_bps_ = reg("Data Sent (bits/sec)");
        rx_mcs_ = reg("Rx MCS");
        rx_rssi_ = reg("Rx Signal (dBm)");
    }
    void run_exit() {
        if (op_intrpt_type().value_or(IntrptType::Invalid) != IntrptType::Stream) return;
        const int strm = op_intrpt_strm().value_or(-1);
        auto pk = op_pk_get(strm);
        if (!pk) return;
        const double bits = static_cast<double>(op_pk_total_size_get(*pk).value_or(0));
        if (strm == 0) {  // from above: to the access point
            (void)op_stat_write(tx_bps_, bits);
            (void)op_stat_write(tx_bps_, 0.0);
            (void)op_pk_send(std::move(*pk), 1);
            return;
        }
        // From the access point: what the PHY saw rides in the ICI.
        if (const packet::Ici* ici = op_intrpt_ici().value_or(nullptr); ici != nullptr) {
            (void)op_stat_write(rx_mcs_, static_cast<double>(op_ici_attr_get_int32(*ici, "mcs").value_or(-1)));
            if (op_ici_attr_get_int32(*ici, "has_rssi").value_or(0) != 0)
                (void)op_stat_write(rx_rssi_, op_ici_attr_get_dbl(*ici, "rssi_dbm").value_or(0));
        }
        (void)op_stat_write(rx_bps_, bits);
        (void)op_stat_write(rx_bps_, 0.0);
        (void)op_pk_send(std::move(*pk), 0);
    }

    Stathandle rx_bps_, tx_bps_, rx_mcs_, rx_rssi_;
};

// ---- the access point -------------------------------------------------------------------------

class WifiAxAp final : public Process {
public:
    static const FsmDef& table() {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = sv(kApModel);
            d.initial = "init";
            d.states = {{"init", true, "init", "", "finds the stations and builds the BSS"},
                        {"run", false, "", "run", "hands packets to ns-3's devices"}};
            d.transitions = {{"init", "run", "default", "", "tr_init"}, {"run", "run", "", "", "tr_run"}};
            d.attributes = {
                {"SSID", AttrValue{std::string("netlab")}, "", "the BSS's name, in its beacons", {}},
                {"Channel Settings", AttrValue{std::string("{36, 20, BAND_5GHZ, 0}")}, "",
                 "ns-3's WifiPhy ChannelSettings: {channel number, width in MHz, band, primary 20 index}", {}},
                {"Rate Control", AttrValue{std::string("ns3::IdealWifiManager")}, "",
                 "ns-3's remote station manager, one of ns3::IdealWifiManager, ns3::ConstantRateWifiManager, "
                 "ns3::MinstrelHtWifiManager",
                 {}},
                {"Data Mode", AttrValue{std::string("HeMcs7")}, "",
                 "the mode ns3::ConstantRateWifiManager sends data and control frames at", {}},
                {"RNG Seed", AttrValue{std::int64_t{1}}, "", "ns-3's RngSeedManager seed", {}},
                {"RNG Run", AttrValue{std::int64_t{1}}, "", "ns-3's RngSeedManager run", {}},
                {"ns-3 Trace File", AttrValue{std::string("")}, "",
                 "if set, every PSDU put on the air and every MSDU handed up, one line each "
                 "(sim/docs/ns3dev.md, \"The native comparison\")",
                 {}},
            };
            position_attrs(d.attributes);
            d.statistics = {
                stat("Data Sent (bits/sec)", "packets from the wired side handed to the access point's MAC"),
                stat("Data Received (bits/sec)", "MSDUs from stations the MAC handed up to the wired side"),
                stat("Data Dropped (packets)", "MSDUs the access point's MAC or a station's dropped, one per drop"),
                stat("Tx MCS", "the HE MCS of every data PSDU the access point puts on the air"),
            };
            d.state_vars = {"std::unique_ptr<ns3host::World> world_", "ProcessPort port_", "ns3dev_bss::Bss bss_",
                            "std::map<std::uint64_t, packet::Packet> in_flight_",
                            "std::deque<Held> held_", "std::vector<Station> stations_"};
            d.intrpts.begsim = true;
            d.doc = "An 802.11ax access point of ns-3.46 and the BSS it owns (sim/docs/ns3dev.md): stream 0 "
                    "is its wired side, each stream pair k >= 1 the association of one ns3_wifi_ax_sta.";
            return d;
        }();
        return def;
    }
    const FsmDef& fsm() const override { return table(); }
    void bind(Binder& b) override {
        b.exec("init", &WifiAxAp::init_enter);
        b.exec("run", &WifiAxAp::run_exit);
    }

    ~WifiAxAp() override {
        port_.close();
        if (world_) world_->destroy();
        if (trace_ != nullptr) std::fclose(trace_);
    }

private:
    struct Station {
        ObjId module = kInvalidObjId;
        int in = -1, out = -1;  // this module's stream indices for it
    };
    struct Held {
        packet::Packet pk;
        std::size_t from, to;
    };

    [[noreturn]] void refuse(const std::string& why) {
        (void)op_sim_error(OPC_SIM_ERROR_ABORT, sv(kApModel) + ": " + why);
        throw Refused{};
    }
    struct Refused {};

    void init_enter() {
        try {
            init();
        } catch (const Refused&) {
            refused_ = true;
        }
    }

    void init() {
        self_ = op_id_self().value_or(kInvalidObjId);
        sent_bps_ = reg("Data Sent (bits/sec)");
        rcvd_bps_ = reg("Data Received (bits/sec)");
        dropped_ = reg("Data Dropped (packets)");
        tx_mcs_ = reg("Tx MCS");

        // Every station is a module whose stream pair reaches this one: in on k, out on k.
        std::map<ObjId, Station> by_module;
        const int n_in = op_topo_assoc_count(self_, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_STRM).value_or(0);
        for (int i = 0; i < n_in; ++i) {
            auto strm = op_topo_assoc(self_, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_STRM, i);
            if (!strm) continue;
            const int idx = op_ima_obj_attr_get_int32(*strm, "dest stream").value_or(-1);
            if (idx == 0) continue;
            auto far = op_topo_connect(*strm, self_);
            if (!far) continue;
            if (attr_str(*far, "process model", "") != kStaModel)
                refuse("input stream " + std::to_string(idx) + " comes from a module that is not an " + sv(kStaModel) +
                       "; streams 1 and up of an access point are station associations");
            by_module[*far].module = *far;
            by_module[*far].in = idx;
        }
        const int n_out = op_topo_assoc_count(self_, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_STRM).value_or(0);
        for (int i = 0; i < n_out; ++i) {
            auto strm = op_topo_assoc(self_, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_STRM, i);
            if (!strm) continue;
            const int idx = op_ima_obj_attr_get_int32(*strm, "src stream").value_or(-1);
            if (idx == 0) continue;
            auto far = op_topo_connect(*strm, self_);
            if (!far) continue;
            auto it = by_module.find(*far);
            if (it == by_module.end())
                refuse("output stream " + std::to_string(idx) + " reaches a module with no stream back to this access point");
            it->second.out = idx;
        }
        for (const auto& [m, s] : by_module) {
            if (s.out < 0)
                refuse("station " + hname(m) + " sends to this access point on stream " + std::to_string(s.in) +
                       " but nothing goes back to it: an association is a pair of streams");
            stations_.push_back(s);
        }
        // Stations in the order of the stream index that reaches them, which is the document's.
        std::sort(stations_.begin(), stations_.end(), [](const Station& a, const Station& b) { return a.in < b.in; });
        if (stations_.empty()) refuse("no station is associated (no stream pair 1 and up)");
        if (stations_.size() > 1)
            refuse(std::to_string(stations_.size()) +
                   " stations are associated; this build hands a datagram from the wired side to the one station "
                   "and has no address resolution to choose among several (sim/docs/ns3dev.md, \"Not supported\")");

        ns3dev_bss::BssConfig c;
        c.ssid = attr_str(self_, "SSID", "netlab");
        c.channel = attr_str(self_, "Channel Settings", c.channel);
        c.rate_manager = attr_str(self_, "Rate Control", c.rate_manager);
        c.data_mode = attr_str(self_, "Data Mode", c.data_mode);
        bool known = false;
        for (const char* r : ns3dev_bss::kRateManagers) known = known || c.rate_manager == r;
        if (!known) refuse("Rate Control '" + c.rate_manager + "' is not one this build links and has tested");
        const std::int64_t seed = attr_int(self_, "RNG Seed", 1), run = attr_int(self_, "RNG Run", 1);
        if (seed < 1 || seed > 0xffffffffLL) refuse("RNG Seed must be 1 to 4294967295 (ns-3's RngSeedManager)");
        if (run < 0) refuse("RNG Run must not be negative");
        c.seed = static_cast<std::uint32_t>(seed);
        c.run = static_cast<std::uint64_t>(run);
        c.ap = position_of(self_);
        for (const Station& s : stations_) {
            const std::string ssid = attr_str(s.module, "SSID", "netlab");
            if (ssid != c.ssid)
                refuse("station " + hname(s.module) + " looks for SSID '" + ssid + "' and this access point's is '" +
                       c.ssid + "'");
            c.stations.push_back(position_of(s.module));
        }
        const std::string trace_path = attr_str(self_, "ns-3 Trace File", "");
        if (!trace_path.empty()) {
            trace_ = std::fopen(trace_path.c_str(), "wb");
            if (trace_ == nullptr) refuse("ns-3 Trace File '" + trace_path + "' cannot be written");
        }

        world_ = std::make_unique<ns3host::World>(port_);
        port_.attach(world_.get());
        // Built as ns-3 code at time 0 (inside a dispatch, so that a write to state every world
        // shares is refused here, deterministically, rather than raced: sim/docs/ns3dev.md).
        world_->call(kNoContext, [&] {
            bss_.Build(
                c,
                [this](std::size_t who, ns3::Ptr<const ns3::Packet> p, std::uint16_t, const ns3dev_bss::RxInfo& rx) {
                    deliver(who, p, rx);
                },
                [this](const char* line) {
                    if (trace_ == nullptr) return;
                    std::fputs(line, trace_);
                    std::fputc('\n', trace_);
                });
            for (std::size_t who = 0; who < bss_.Devices(); ++who) {
                ns3::Ptr<ns3::WifiMac> mac = bss_.Device(who)->GetMac();
                mac->TraceConnectWithoutContext(
                    "DroppedMpdu", ns3::MakeCallback(&WifiAxAp::dropped_mpdu, this));
                mac->TraceConnectWithoutContext("MacTxDrop", ns3::MakeCallback(&WifiAxAp::dropped_msdu, this));
            }
            bss_.Device(0)->GetPhy()->TraceConnectWithoutContext("PhyTxPsduBegin",
                                                                  ns3::MakeCallback(&WifiAxAp::ap_tx_psdu, this));
        });
    }

    void run_exit() {
        if (refused_) return;
        if (op_intrpt_type().value_or(IntrptType::Invalid) != IntrptType::Stream) return;
        const int strm = op_intrpt_strm().value_or(-1);
        auto pk = op_pk_get(strm);
        if (!pk) return;
        std::size_t from = 0, to = 1;  // the wired side: to the one station
        if (strm != 0) {
            from = 0;
            for (std::size_t k = 0; k < stations_.size(); ++k)
                if (stations_[k].in == strm) from = k + 1;
            if (from == 0) {
                (void)op_pk_destroy(*pk);
                return;
            }
            to = 0;
        }
        // ns-3's clock has a step (1 ns); a packet that arrives between two steps waits for the next.
        const SimTime now = op_sim_time().value_or(SimTime{});
        if (!world_->on_grid(now)) {
            held_.push_back(Held{std::move(*pk), from, to});
            (void)op_intrpt_schedule_call(world_->next_step(now), kCodeDeferred, [this](void*) { release(); }, nullptr);
            return;
        }
        hand(std::move(*pk), from, to);
    }

    void release() {
        if (held_.empty()) return;
        Held h = std::move(held_.front());
        held_.pop_front();
        hand(std::move(h.pk), h.from, h.to);
    }

    // One packet to ns-3: an MSDU of the packet's size, which the packet itself waits for at the
    // far end (in_flight_, keyed by the MSDU's ns-3 uid).
    void hand(packet::Packet pk, std::size_t from, std::size_t to) {
        const std::uint64_t bits = op_pk_total_size_get(pk).value_or(0);
        const std::uint32_t bytes = static_cast<std::uint32_t>((bits + 7) / 8);
        if (from == 0) {
            (void)op_stat_write(sent_bps_, static_cast<double>(bits));
            (void)op_stat_write(sent_bps_, 0.0);
        }
        std::uint64_t uid = 0;
        const bool ok = world_->call(bss_.NodeId(from), [&] {
            ns3::Ptr<ns3::Packet> p = ns3::Create<ns3::Packet>(bytes);
            uid = p->GetUid();
            return bss_.Send(from, to, p, kEtherTypeIpv4);
        });
        if (!ok) {
            (void)op_stat_write(dropped_, 1.0);
            (void)op_pk_destroy(pk);
            return;
        }
        in_flight_.emplace(uid, std::move(pk));
    }

    // Inside an ns-3 event: an MSDU handed up by device `who`.
    void deliver(std::size_t who, ns3::Ptr<const ns3::Packet> p, const ns3dev_bss::RxInfo& rx) {
        if (trace_ != nullptr)
            std::fprintf(trace_, "%lld %s uid=%llu len=%u\n", (long long)ns3::Simulator::Now().GetNanoSeconds(),
                         who == 0 ? "rx-ap" : "rx-app", (unsigned long long)p->GetUid(), p->GetSize());
        auto it = in_flight_.find(p->GetUid());
        if (it == in_flight_.end()) {
            (void)op_sim_error(OPC_SIM_ERROR_WARNING, sv(kApModel) + ": ns-3 handed up an MSDU no device was given");
            return;
        }
        packet::Packet pk = std::move(it->second);
        in_flight_.erase(it);
        if (who == 0) {
            (void)op_stat_write(rcvd_bps_, static_cast<double>(op_pk_total_size_get(pk).value_or(0)));
            (void)op_stat_write(rcvd_bps_, 0.0);
            (void)op_pk_send(std::move(pk), 0);
            return;
        }
        if (auto ici = op_ici_create(kRxIndFormat)) {
            (void)op_ici_attr_set_int32(*ici, "mcs", rx.mcs);
            (void)op_ici_attr_set_int32(*ici, "width_mhz", static_cast<std::int32_t>(rx.width_mhz));
            (void)op_ici_attr_set_int32(*ici, "has_rssi", rx.has_rssi ? 1 : 0);
            (void)op_ici_attr_set_dbl(*ici, "rssi_dbm", rx.rssi_dbm);
            (void)op_ici_install(std::move(*ici));
        }
        (void)op_pk_send(std::move(pk), stations_[who - 1].out);
        (void)op_ici_install(std::nullopt);
    }

    void forget(std::uint64_t uid) {
        if (in_flight_.erase(uid) != 0) (void)op_stat_write(dropped_, 1.0);
    }
    void dropped_mpdu(ns3::WifiMacDropReason, ns3::Ptr<const ns3::WifiMpdu> mpdu) {
        if (mpdu->GetHeader().IsData()) forget(mpdu->GetPacket()->GetUid());
    }
    void dropped_msdu(ns3::Ptr<const ns3::Packet> p) { forget(p->GetUid()); }
    void ap_tx_psdu(ns3::WifiConstPsduMap map, ns3::WifiTxVector tv, double) {
        for (const auto& [staId, ps] : map) {
            const ns3::WifiMode m = tv.GetMode(staId);
            if (ps->GetNMpdus() == 0 || !(*ps->begin())->GetHeader().IsQosData()) continue;
            const double mcs = m.GetModulationClass() == ns3::WIFI_MOD_CLASS_HE ? double(m.GetMcsValue()) : -1.0;
            (void)op_stat_write(tx_mcs_, mcs);
        }
    }

    static std::string hname(ObjId module) { return op_ima_obj_hname_get(module).value_or("?"); }

    ObjId self_ = kInvalidObjId;
    bool refused_ = false;
    ProcessPort port_;
    std::unique_ptr<ns3host::World> world_;
    ns3dev_bss::Bss bss_;
    std::vector<Station> stations_;
    std::map<std::uint64_t, packet::Packet> in_flight_;
    std::deque<Held> held_;
    std::FILE* trace_ = nullptr;
    Stathandle sent_bps_, rcvd_bps_, dropped_, tx_mcs_;
};

// Built once, natively, before any world runs: whatever ns-3 fills on first use while a BSS is
// made is filled then (sim/docs/ns3dev.md, "Shared state"). Called from the access point's factory,
// which process::Network::add_module calls (its interrupt probe) while the network is set up, so a
// program that places no access point does not pay for it.
void warm_up() {
    static std::once_flag once;
    std::call_once(once, [] {
        ns3host::NativeWorld w;
        w.run_in([] {
            ns3dev_bss::Bss b;
            ns3dev_bss::BssConfig c;
            c.stations.push_back({5, 0, 0});
            b.Build(c, {}, {});
        });
        w.destroy();
    });
}

}  // namespace

void register_models(process::Network& net) {
    (void)net.models().add(sv(kApModel), [] {
        warm_up();
        return std::unique_ptr<Process>(std::make_unique<WifiAxAp>());
    });
    (void)net.models().add(sv(kStaModel), [] { return std::unique_ptr<Process>(std::make_unique<WifiAxSta>()); });
    if (net.formats().find(kRxIndFormat) == nullptr) {
        packet::FormatDef d;
        d.name = sv(kRxIndFormat);
        d.fields = {packet::FieldDef::int_("mcs", 0, -1), packet::FieldDef::int_("width_mhz", 0, 0),
                    packet::FieldDef::int_("has_rssi", 0, 0), packet::FieldDef::real("rssi_dbm", 0.0)};
        (void)net.formats().add(std::move(d));
    }
}

}  // namespace netlab::ns3dev
