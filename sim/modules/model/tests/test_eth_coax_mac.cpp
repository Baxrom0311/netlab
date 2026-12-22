// ethcoax/eth_mac_v2 -- the reference's own coax Ethernet MAC, ported from the C the reference's
// op_mko generated (ref/src/eth_mac_v2.pr.c) -- run on this product's bus, and the same scenarios
// run with this product's own `ethernet_mac_v2` beside it.
//
// It is here, with the device census, because this is the one test target that links both the
// Ethernet module (the bus medium, the bus transceivers, the deference process) and the reference
// port. Each case asserts what the model's SOURCE says must hold and cites the line; where the
// two MACs differ the difference is asserted too, so that it cannot change unnoticed, and
// sim/docs/ethernet.md section 12 lists every one.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "netlab/ethernet/builder.hpp"
#include "netlab/ethernet/bus.hpp"
#include "netlab/ethernet/formats.hpp"
#include "netlab/ethernet/transceiver.hpp"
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

// `n` stations on one 10 Mbit/s coax segment, station i at `i * spacing` from the origin, address
// 100 + i unless `auto_address`.
struct Coax {
    process::NetworkConfig cfg;
    std::unique_ptr<process::Network> net;
    std::unique_ptr<ethernet::EthShared> shared;
    std::unique_ptr<ethernet::EthBuilder> build;
    ethernet::BusNode bus;
    std::vector<ethernet::CoaxStation> st;

    Coax(const std::string& mac, int n, SimTime spacing, bool auto_address = false, std::uint64_t seed = 1,
         std::uint32_t partitions = 1, std::uint32_t threads = 1, kernel::PartitionId where = 0) {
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
        bus = build->add_bus("coax", n, ethernet::kRate10M, where);
        for (int i = 0; i < n; ++i) {
            build->set_tap_offset(bus, i, SimTime::from_ps(static_cast<std::int64_t>(i) * spacing.ps()));
            ethernet::StationOptions opt;
            opt.mac_model = mac;
            opt.with_traffic_stack = false;
            opt.higher_model = "coax_test_llc";
            opt.address = auto_address ? ethernet::kAutoAssignAddr : 100 + i;
            st.push_back(build->add_coax_station("S" + std::to_string(i), bus, i, opt, where));
        }
    }
    void inject(int station, SimTime at, std::int64_t dest, std::int64_t bits = 1000, int count = 1) {
        // The attributes are read when the interrupt is delivered, so one setting per station.
        net->set_attr(st[static_cast<std::size_t>(station)].mac_if, "packet size", process::AttrValue{bits});
        net->set_attr(st[static_cast<std::size_t>(station)].mac_if, "dest addr", process::AttrValue{dest});
        REQUIRE(net->post_remote(st[static_cast<std::size_t>(station)].mac_if, at, count).has_value());
    }
    std::vector<process::Sample> stat(ObjId m, std::string_view name) const {
        const auto* s = net->local_stat(m, name);
        return s ? *s : std::vector<process::Sample>{};
    }
    // Times the transmitter of station i went busy, and idle again.
    std::vector<SimTime> edges(int i, double level) const {
        std::vector<SimTime> out;
        for (const auto& s : stat(st[static_cast<std::size_t>(i)].tx, ethernet::stat_name::kTxBusy))
            if (s.value == level) out.push_back(s.time);
        return out;
    }
    std::vector<SimTime> times(int i, std::string_view name) const {
        std::vector<SimTime> out;
        for (const auto& s : stat(st[static_cast<std::size_t>(i)].mac, name)) out.push_back(s.time);
        return out;
    }
    const std::vector<CoaxLlc::Rx>& rx(int i) const {
        auto* m = net->module(st[static_cast<std::size_t>(i)].mac_if);
        return dynamic_cast<CoaxLlc&>(*m->process(m->root())).received();
    }
    refport::RefProcess* ref(int i) const {
        auto* m = net->module(st[static_cast<std::size_t>(i)].mac);
        return dynamic_cast<refport::RefProcess*>(m->process(m->root()));
    }
    template <class T>
    T sv(int i, const char* name) const {
        auto* rp = ref(i);
        REQUIRE(rp != nullptr);
        void* p = rp->svar(name);
        REQUIRE(p != nullptr);
        return *static_cast<T*>(p);
    }
    std::string state(int i) const {
        auto* m = net->module(st[static_cast<std::size_t>(i)].mac);
        return std::string(m->process(m->root())->engine().state_name());
    }
    // Everything a run produced that a second run must reproduce.
    std::string digest() const {
        std::ostringstream os;
        for (std::size_t i = 0; i < st.size(); ++i) {
            os << "S" << i << " up";
            for (const SimTime t : edges(static_cast<int>(i), 1.0)) os << ' ' << t.ps();
            os << " down";
            for (const SimTime t : edges(static_cast<int>(i), 0.0)) os << ' ' << t.ps();
            os << " coll";
            for (const SimTime t : times(static_cast<int>(i), "Ethcoax.Collision Count")) os << ' ' << t.ps();
            os << " rx";
            for (const auto& r : rx(static_cast<int>(i))) os << ' ' << r.time.ps() << ':' << r.bits << ':' << r.src;
            os << '\n';
        }
        return os.str();
    }
};

}  // namespace

TEST_CASE("explore", "[.explore]") {
    for (const char* mac : {kRef, kOurs}) {
        Coax c(mac, 3, us(2));
        c.inject(0, SimTime::from_seconds(1.0), 101, 1000);
        c.inject(1, SimTime::from_seconds(1.0), 100, 1000);
        const bool ok = static_cast<bool>(c.net->run_until(SimTime::from_seconds(2.0)));
        std::cout << mac << " ok=" << ok << " ended=" << c.net->sim_ended() << " msg=" << c.net->end_message() << '\n'
                  << c.digest();
        for (int i = 0; i < 3; ++i) {
            std::cout << " state " << c.state(i);
            for (const char* n : {"Ethcoax.Transmission Attempts", "Ethcoax.Frame Waiting", "Ethcoax.Load (bits)",
                                  "Ethcoax.Traffic Received (bits)", "Ethcoax.Delay (sec)"}) {
                std::cout << " | " << n << ':';
                for (const auto& s : c.stat(c.st[static_cast<std::size_t>(i)].mac, n))
                    std::cout << ' ' << s.time.ps() << '=' << s.value;
            }
            std::cout << '\n';
        }
        for (const auto& e : c.net->errors()) std::cout << " error: " << e.message << '\n';
    }
}
