// tr/tr_hub_proc, the reference's token-ring hub, run as the one process of a hub node with four
// ports of which three are connected, between three stations.
//
// PROVENANCE: ours. Nothing here is copied from the reference. The model under test is
// ref/src/tr_hub_proc.pr.c, which the reference's own op_mko generated from tr/tr_hub_proc.pr.m
// (the installation ships no .pr.c for it; that file's header names the manifest row). Line
// numbers cite that copy. Each expected value is what the cited lines say, worked out by hand.
//
// WHAT IS NOT RUN: the `op_pk_send` branch at :603. Which branch the hub takes is
// tr_sim_eff_mode_determine's answer (ref/src/tr_support.ex.c:36-84), a C static decided once per
// PROCESS from the simulation attribute "TR Transmission Efficiency", and with no such attribute
// -- as in every case of this binary -- it is TrC_Trans_Efficiency: the hub hands a frame to the
// far module with op_pk_deliver (:597) and the link is not travelled on the way out.

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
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

// A transceiver: what arrives on a stream leaves on output 0.
class HubRelay final : public Process {
public:
    const FsmDef& fsm() const override {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "test_hub_relay";
            d.initial = "idle";
            d.states = {{"idle", false, "", "pass", "pass a packet on"}};
            d.transitions = {{"idle", "idle", "", "", "tr_0"}};
            // Begun at the start of the run, so that the first packet finds the process waiting in
            // `idle`: without this the first interrupt a relay ever sees is the one that ENTERS
            // the state, and the packet behind it is never taken.
            d.intrpts.begsim = true;
            return d;
        }();
        return def;
    }
    void bind(Binder& b) override { b.exec("pass", &HubRelay::pass); }

private:
    void pass() {
        const Interrupt& in = intrpt();
        if (in.type != IntrptType::Stream) return;
        if (auto pk = kp::op_pk_get(in.strm)) (void)kp::op_pk_send(std::move(*pk), 0);
    }
};

struct Arrival {
    int station = -1;
    std::int64_t at_ns = -1, src = -1, bits = -1;
    bool operator==(const Arrival&) const = default;
};
struct Send {
    double at;
    int station;
    std::int64_t src;
};
std::map<Objid, int> g_station_of;
std::vector<Send> g_plan;
std::vector<Arrival> g_arrivals;

// A station's MAC, reduced to what the hub needs of one: it sends the frames the plan gives it
// and records every frame it is handed.
class Station final : public Process {
public:
    const FsmDef& fsm() const override {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "test_hub_station";
            d.initial = "init";
            d.states = {{"init", true, "init", "", "schedule the sends"}, {"idle", false, "", "act", "send or record"}};
            d.transitions = {{"init", "idle", "default", "", "tr_0"}, {"idle", "idle", "default", "", "tr_1"}};
            d.intrpts.begsim = true;
            return d;
        }();
        return def;
    }
    void bind(Binder& b) override {
        b.exec("init", &Station::init);
        b.exec("act", &Station::act);
    }

private:
    void init() {
        const int me = g_station_of.at(::op_id_self());
        for (std::size_t i = 0; i < g_plan.size(); ++i)
            if (g_plan[i].station == me) ::op_intrpt_schedule_self(g_plan[i].at, static_cast<int>(i));
    }
    void act() {
        const int me = g_station_of.at(::op_id_self());
        if (::op_intrpt_type() == OPC_INTRPT_SELF) {
            ::Packet* pk = ::op_pk_create_fmt("tr_mac_fr");
            (void)::op_pk_nfd_set_int64(pk, "src_addr", g_plan.at(static_cast<std::size_t>(::op_intrpt_code())).src);
            ::op_pk_total_size_set(pk, 16000);
            ::op_pk_send(pk, 0);
        } else if (::op_intrpt_type() == OPC_INTRPT_STRM) {
            ::Packet* pk = ::op_pk_get(::op_intrpt_strm());
            OpT_Int64 src = -1;
            (void)::op_pk_nfd_get_int64(pk, "src_addr", &src);
            g_arrivals.push_back({me, std::llround(::op_sim_time() * 1e9), src,
                                  static_cast<std::int64_t>(::op_pk_total_size_get(pk))});
            ::op_pk_destroy(pk);
        }
    }
};

struct Hub {
    std::vector<Sample> bps, pps, util;
    std::vector<std::string> errors;
    bool ran = false;
};

// Four ports on the hub; ports 0, 1 and 3 each lead to a station whose address is 10 + port.
Hub run_hub(const std::vector<Send>& plan, std::uint32_t partitions = 1, std::uint32_t threads = 1,
            bool spread = false) {
    g_plan = plan;
    g_arrivals.clear();
    g_station_of.clear();
    Hub out;
    Network net({.seed = 1, .partitions = partitions, .threads = threads});
    REQUIRE(refport::register_ref_models(net.models()).has_value());
    REQUIRE(refport::register_tr_formats(net.formats()).has_value());
    REQUIRE(net.models().add("test_hub_relay", [] { return std::unique_ptr<Process>(std::make_unique<HubRelay>()); }));
    REQUIRE(net.models().add("test_hub_station", [] { return std::unique_ptr<Process>(std::make_unique<Station>()); }));

    const ObjId hub_node = *net.add_node("hub", 0);
    ModuleAttrs a;
    a.process_model = "tr_hub_proc";
    const ObjId hub = *net.add_module(hub_node, "hub", ModuleKind::Processor, a);
    for (const char* name : {"Utilization", "Traffic Forwarded (bits/sec)", "Traffic Forwarded (packets/sec)"}) {
        StatDef d;
        d.group = "Token Ring";
        d.name = name;
        d.scope = StatScope::Local;
        net.module(hub)->declare_statistic(d);
    }
    std::vector<ObjId> hub_tx, hub_rx;
    a.process_model = "test_hub_relay";
    for (int p = 0; p < 4; ++p) {
        hub_tx.push_back(*net.add_module(hub_node, "pt_" + std::to_string(p), ModuleKind::PtTx, a));
        hub_rx.push_back(*net.add_module(hub_node, "pr_" + std::to_string(p), ModuleKind::PtRx, a));
        REQUIRE(net.add_stream(hub, hub_tx.back(), StreamAttrs{.src_index = p, .dest_index = 0}).has_value());
        REQUIRE(net.add_stream(hub_rx.back(), hub, StreamAttrs{.src_index = 0, .dest_index = p}).has_value());
    }
    LinkAttrs la;
    la.data_rate = 1.6e7;
    la.delay = SimTime::from_us(1);
    for (int p : {0, 1, 3}) {
        const ObjId node = *net.add_node(
            "s" + std::to_string(p), spread ? static_cast<kernel::PartitionId>(static_cast<std::uint32_t>(p) % partitions) : 0);
        a.process_model = "test_hub_station";
        const ObjId mac = *net.add_module(node, "mac", ModuleKind::Processor, a);
        g_station_of[static_cast<Objid>(mac)] = p;
        // :146-153 the hub reads the far module's address from the first row of "MAC Parameters".
        const ObjId comp = *net.add_compound(mac, "MAC Parameters");
        const ObjId row = *net.add_row(comp);
        net.set_attr(row, "Address", AttrValue{std::int64_t{10 + p}});
        a.process_model = "test_hub_relay";
        const ObjId tx = *net.add_module(node, "pt_0", ModuleKind::PtTx, a);
        const ObjId rx = *net.add_module(node, "pr_0", ModuleKind::PtRx, a);
        REQUIRE(net.add_stream(mac, tx, StreamAttrs{.src_index = 0, .dest_index = 0}).has_value());
        REQUIRE(net.add_stream(rx, mac, StreamAttrs{.src_index = 0, .dest_index = 0}).has_value());
        const auto at = static_cast<std::size_t>(p);
        REQUIRE(net.add_link("l" + std::to_string(p), LinkEnds{tx, rx, hub_tx[at], hub_rx[at]}, la).has_value());
    }
    out.ran = static_cast<bool>(net.run_until(SimTime::from_seconds(1.0)));
    for (const auto& e : net.errors()) out.errors.push_back(e.message);
    if (const auto* v = net.local_stat(hub, "Token Ring.Traffic Forwarded (bits/sec)")) out.bps = *v;
    if (const auto* v = net.local_stat(hub, "Token Ring.Traffic Forwarded (packets/sec)")) out.pps = *v;
    if (const auto* v = net.local_stat(hub, "Token Ring.Utilization")) out.util = *v;
    return out;
}

std::string joined(const std::vector<std::string>& lines) {
    std::string out;
    for (const std::string& l : lines) out += "[" + l + "] ";
    return out;
}
constexpr std::int64_t kUs = 1000;  // a link is 1 us long

}  // namespace

TEST_CASE("tr_hub_proc passes a frame to the next connected port, skipping the one with no link, and wraps",
          "[refport][pr][generated][tr_hub]") {
    // Station at port 0 sends at 0.1, port 1 at 0.2, port 3 at 0.3, each its own address.
    const Hub hub = run_hub({{0.1, 0, 10}, {0.2, 1, 11}, {0.3, 3, 13}});
    INFO("errors: " << joined(hub.errors));
    REQUIRE(hub.ran);
    CHECK(hub.errors.empty());
    // :576-606 the hub starts at the port after the one the frame came in on and takes the first
    // that is connected: 0 -> 1; 1 -> (2 has no link, :519) -> 3; 3 -> wraps at :583 -> 0. The
    // frame reaches the hub one link delay after it was sent and is delivered in the same instant
    // (op_pk_deliver, :597), unchanged.
    CHECK(g_arrivals == std::vector<Arrival>{{1, 100'000'000 + kUs, 10, 16000},
                                             {3, 200'000'000 + kUs, 11, 16000},
                                             {0, 300'000'000 + kUs, 13, 16000}});
}

TEST_CASE("tr_hub_proc counts a frame where it enters the ring and not when it comes round again",
          "[refport][pr][generated][tr_hub]") {
    // The station at port 0 sends its own frame at 0.1, and at 0.2 one whose source is the
    // station at port 3 -- a frame on its way round the ring.
    const Hub hub = run_hub({{0.1, 0, 10}, {0.2, 0, 13}});
    INFO("errors: " << joined(hub.errors));
    REQUIRE(hub.ran);
    CHECK(hub.errors.empty());
    // Both are passed on.
    CHECK(g_arrivals ==
          std::vector<Arrival>{{1, 100'000'000 + kUs, 10, 16000}, {1, 200'000'000 + kUs, 13, 16000}});
    // :183-186 only the first is counted: its source is the address of the port it came in on.
    // :234-243 the size at arrival and a zero when the frame would have left a medium of the
    // links' rate (:240): 16000 bits at 16 Mbit/s is 1 ms after 0.100001.
    const SimTime in = SimTime::from_seconds(0.1) + SimTime::from_us(1);
    const SimTime done = SimTime::from_seconds(0.100001 + 16000.0 / 1.6e7);
    CHECK(hub.bps == std::vector<Sample>{{in, 16000.0}, {done, 0.0}});
    CHECK(hub.pps == std::vector<Sample>{{in, 1.0}, {done, 0.0}});
    CHECK(hub.util == std::vector<Sample>{{in, 16000.0 / 1.6e7}, {done, 0.0}});
}

// A hub and its clients are one partition's worth, and that is the limit of what is shown here.
// Under transmission efficiency the hub hands a frame straight to the far MODULE (:597), with no
// stream and no delay between them, and the kernel has no lookahead to offer for that: a client
// in another partition is refused, by name, and the frame is not delivered. Two hubs in two
// partitions are refused before that, in the model's name, because it keeps network-wide state
// (src/ref_network_wide_models.inc). So the determinism this case can claim is across thread
// counts and partition counts with the ring in one partition, and the second case pins the
// refusal so that nobody reads the first as more.
TEST_CASE("tr_hub_proc gives the same arrivals at every thread count and partition count",
          "[refport][pr][generated][tr_hub][determinism]") {
    const std::vector<Send> plan{{0.1, 0, 10}, {0.2, 1, 11}, {0.3, 3, 13}, {0.3, 0, 10}};
    const Hub first = run_hub(plan);
    const std::vector<Arrival> base = g_arrivals;
    REQUIRE(base.size() == 4);
    for (std::uint32_t partitions : {1u, 2u, 4u}) {
        for (std::uint32_t threads : {1u, 2u, 4u}) {
            const Hub hub = run_hub(plan, partitions, threads);
            INFO("partitions " << partitions << ", threads " << threads << "; errors: " << joined(hub.errors));
            REQUIRE(hub.ran);
            CHECK(hub.errors.empty());
            CHECK(g_arrivals == base);
            CHECK(hub.bps == first.bps);
            CHECK(hub.pps == first.pps);
            CHECK(hub.util == first.util);
        }
    }
}

TEST_CASE("tr_hub_proc with a client in another partition is refused by name and delivers nothing there",
          "[refport][pr][generated][tr_hub][determinism]") {
    // Clients at ports 0 and 3 land in partitions 0 and 1 of two; the hub is in 0. The frame from
    // port 0 is for port 1's client (partition 1), the one from port 3 for port 0's (partition 0).
    const Hub hub = run_hub({{0.1, 0, 10}, {0.3, 3, 13}}, 2, 2, true);
    REQUIRE(hub.ran);
    REQUIRE(hub.errors.size() == 1);
    CHECK(hub.errors.front() == "hub.hub: kernel refused to schedule: no link declared between partitions");
    CHECK(g_arrivals == std::vector<Arrival>{{0, 300'000'000 + kUs, 13, 16000}});
}
