// llm/llm_mac, the reference's LAN model, run as the one process of hand-built LAN nodes, each
// with one port linked to an endpoint of this test's own.
//
// PROVENANCE: ours. Nothing here is copied from the reference. The model under test is
// ref/src/llm_mac.pr.c, which the reference's own op_mko generated from llm/llm_mac.pr.m; line
// numbers cite that copy.
//
// The library's nine LAN devices hold this product's IP and ARP as well, and those end every run
// at t = 0 on finding I23 before a frame can cross the LAN (sim/modules/model/tests/
// test_llm_devices.cpp runs them). A LAN node here holds llm_mac and its port and nothing else: no
// ARP, which the model warns about and runs without (:5438). An endpoint is this test's MAC: it
// sends ethernet_v2 frames of a fixed size with the reference's `fields` set (through our flat
// fields, src/ref_ethernet_support.cpp), and records each frame that comes back to it. A shared LAN
// sends every frame it serves to every linked member, the sender included (:4376-4385), so the
// sender sees its own frame come back after the LAN's service time and two link delays.
//
// What is measured is finding K131: in "Load Based" mode -- the .pr.m's default -- the contention
// delay of a frame is looked up at the load of the LAN's previous statistics bin, and that load is
// a function static of llm_mac_previous_bin_stats_get (:4070), so one per run and not one per LAN.

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "netlab/ethernet/formats.hpp"
#include "netlab/process/kp.hpp"
#include "netlab/process/module.hpp"
#include "netlab/refport/ref_process.hpp"

using namespace netlab;
using namespace netlab::process;

namespace {

constexpr double kDelay = 0.001;            // s, each way on every link
constexpr std::uint64_t kFrameBits = 12000;  // every frame's total size
constexpr std::int64_t kNowhere = 9999;      // a destination address nobody has

// A transceiver, as tests/test_serial_hub.cpp has it: what arrives on a stream leaves on output 0.
class Relay final : public Process {
public:
    const FsmDef& fsm() const override {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "test_llm_relay";
            d.initial = "idle";
            d.states = {{"idle", false, "", "pass", "pass a packet on"}};
            d.transitions = {{"idle", "idle", "", "", "tr_0"}};
            d.intrpts.begsim = true;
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

// What every endpoint does, by its module's object id: the times it sends at, and what came back.
// The run is one partition; with more threads than one the kernel still runs one partition's
// events on one thread at a time, so the table is written by one thread at a time.
struct Echo {
    double sent;     // the frame's submit_time, which is when the endpoint sent it
    double arrived;  // when it came back
};
struct EndpointPlan {
    std::vector<double> sends;
    std::int64_t address = 0;
    std::vector<Echo> echoes;
};
std::map<ObjId, EndpointPlan>& plans() {
    static std::map<ObjId, EndpointPlan> p;
    return p;
}

class Endpoint final : public Process {
public:
    const FsmDef& fsm() const override {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "test_llm_endpoint";
            d.initial = "init";
            // `init` is forced: the begsim invocation runs its enter executive, which schedules
            // the sends, and goes on to block in `idle`, whose exit executive takes every later
            // interrupt.
            d.states = {{"init", true, "start", "", "schedule the sends"},
                        {"idle", false, "", "handle", "send on a self interrupt, record on a stream one"}};
            d.transitions = {{"init", "idle", "", "", "tr_0"}, {"idle", "idle", "", "", "tr_1"}};
            d.intrpts.begsim = true;
            return d;
        }();
        return def;
    }
    void bind(Binder& b) override {
        b.exec("start", &Endpoint::start);
        b.exec("handle", &Endpoint::handle);
    }

private:
    void start() {
        const EndpointPlan& plan = plans()[module().objid()];
        for (std::size_t k = 0; k < plan.sends.size(); ++k)
            (void)kp::op_intrpt_schedule_self(plan.sends[k], static_cast<int>(k));
    }
    void handle() {
        const Interrupt& in = intrpt();
        EndpointPlan& plan = plans()[module().objid()];
        if (in.type == IntrptType::Self) {
            auto pk = kp::op_pk_create_fmt(ethernet::fmt_name::kEthernetV2);
            if (!pk) return;
            namespace fd = ethernet::eth_fd;
            const double now = kp::op_sim_time().value_or(SimTime{}).seconds();
            (void)pk->set_int(fd::kDstAddr, kNowhere);
            (void)pk->set_int(fd::kSrcAddr, plan.address);
            (void)pk->set_int(fd::kType, 0x0800);
            (void)pk->set_int(fd::kLastSentMacId, -1);
            (void)pk->set_double(fd::kSubmitTime, now);
            (void)pk->set_uint(fd::kFieldsSet, 1);
            pk->set_abstract_size(kFrameBits);
            (void)kp::op_pk_send(std::move(*pk), 0);
            return;
        }
        if (in.type == IntrptType::Stream) {
            auto pk = kp::op_pk_get(in.strm);
            if (!pk) return;
            const double sent = pk->get_double(ethernet::eth_fd::kSubmitTime).value_or(-1.0);
            plan.echoes.push_back({sent, kp::op_sim_time().value_or(SimTime{}).seconds()});
            (void)kp::op_pk_destroy(*pk);
        }
    }
};

struct Lan {
    std::vector<double> sends;  // what its one endpoint sends, and when
    kernel::PartitionId partition = 0;
};

struct LanRun {
    bool ran = false;
    std::vector<std::string> errors;
    std::vector<std::vector<Echo>> echoes;  // per LAN, in the order they came back
};

// Each LAN is a node of its own: llm_mac between port 0's receiver and transmitter, LAN_technology
// "Shared" (the .pr.m's default is "Switched"), every other attribute the .pr.m's default --
// 10BaseT, ten workstations, `eth_lan_performance` "Load Based" (src/ref_prm_defaults.inc). Its
// endpoint is another node, its MAC carrying the `MAC Parameters` row llm_mac reads of a linked
// member (:1048-1056), on a duplex link of kDelay.
LanRun run_lans(const std::vector<Lan>& lans, double until, std::uint32_t partitions = 1, std::uint32_t threads = 1) {
    plans().clear();
    Network net({.seed = 1, .partitions = partitions, .threads = threads});
    REQUIRE(refport::register_ref_models(net.models()).has_value());
    REQUIRE(net.models().find("llm_mac") != nullptr);
    ethernet::register_formats(net.formats());
    REQUIRE(net.models().add("test_llm_relay", [] { return std::unique_ptr<Process>(std::make_unique<Relay>()); }));
    REQUIRE(net.models().add("test_llm_endpoint",
                             [] { return std::unique_ptr<Process>(std::make_unique<Endpoint>()); }));
    ModuleAttrs relay;
    relay.process_model = "test_llm_relay";
    LinkAttrs la;
    la.data_rate = 1e8;
    la.delay = SimTime::from_seconds(kDelay);
    std::vector<ObjId> endpoints;
    for (std::size_t i = 0; i < lans.size(); ++i) {
        const std::string n = std::to_string(i);
        const ObjId lan_node = *net.add_node("lan_" + n, lans[i].partition);
        ModuleAttrs a;
        a.process_model = "llm_mac";
        const ObjId mac = *net.add_module(lan_node, "llm_mac", ModuleKind::Processor, a);
        net.set_attr(mac, "LAN_technology", AttrValue{std::int64_t{0}});  // "Shared"
        const ObjId lan_tx = *net.add_module(lan_node, "tx_0", ModuleKind::PtTx, relay);
        const ObjId lan_rx = *net.add_module(lan_node, "rx_0", ModuleKind::PtRx, relay);
        REQUIRE(net.add_stream(lan_rx, mac, StreamAttrs{.src_index = 0, .dest_index = 0}).has_value());
        REQUIRE(net.add_stream(mac, lan_tx, StreamAttrs{.src_index = 0, .dest_index = 0}).has_value());

        const ObjId ep_node = *net.add_node("ep_" + n, lans[i].partition);
        ModuleAttrs e;
        e.process_model = "test_llm_endpoint";
        const ObjId ep = *net.add_module(ep_node, "mac", ModuleKind::Processor, e);
        const ObjId comp = *net.add_compound(ep, "MAC Parameters");
        const ObjId row = *net.add_row(comp);
        const std::int64_t address = 5001 + static_cast<std::int64_t>(i);
        net.set_attr(row, "Address", AttrValue{address});
        const ObjId ep_tx = *net.add_module(ep_node, "tx_0", ModuleKind::PtTx, relay);
        const ObjId ep_rx = *net.add_module(ep_node, "rx_0", ModuleKind::PtRx, relay);
        REQUIRE(net.add_stream(ep, ep_tx, StreamAttrs{.src_index = 0, .dest_index = 0}).has_value());
        REQUIRE(net.add_stream(ep_rx, ep, StreamAttrs{.src_index = 0, .dest_index = 0}).has_value());
        REQUIRE(net.add_link("l_" + n, LinkEnds{ep_tx, ep_rx, lan_tx, lan_rx}, la).has_value());
        plans()[ep] = EndpointPlan{lans[i].sends, address, {}};
        endpoints.push_back(ep);
    }
    LanRun out;
    out.ran = static_cast<bool>(net.run_until(SimTime::from_seconds(until)));
    for (const auto& e : net.errors()) out.errors.push_back(e.message);
    if (net.sim_ended()) out.errors.push_back("ended: " + net.end_message());
    for (const ObjId ep : endpoints) out.echoes.push_back(plans()[ep].echoes);
    return out;
}

std::string joined(const std::vector<std::string>& lines) {
    std::string s;
    for (const std::string& l : lines) s += "[" + l + "] ";
    return s;
}

// LAN A: 250 frames 2 ms apart from 0.1 s, all in the first one-second bin (`bin_size`, :84) --
// 250 x 12000 bits = 3,000,000 bits, a load of exactly 3 Mbit/s for that bin -- and one more at
// 1.5 s, the first of A's second bin, which writes A's first-bin load into the static (:4104).
// LAN B: one frame at 1.2 s, the first of B's second bin, which writes B's own first-bin load,
// zero, into the same static; and one at 1.6 s, in the same bin as its first, which reads the
// static back (:4147) -- by then A's 3 Mbit/s.
std::vector<double> lan_a_sends(bool first_bin_load) {
    std::vector<double> s;
    if (first_bin_load)
        for (int k = 0; k < 250; ++k) s.push_back(0.1 + 0.002 * k);
    s.push_back(1.5);
    return s;
}
const std::vector<double> kLanBSends = {1.2, 1.6};

double delay_of(const std::vector<Echo>& echoes, double sent) {
    for (const Echo& e : echoes)
        if (std::abs(e.sent - sent) < 1e-12) return e.arrived - e.sent;
    FAIL("no echo of the frame sent at " << sent);
    return 0.0;
}

}  // namespace

TEST_CASE("llm_mac: a shared LAN serves a frame and sends it back to every linked member",
          "[refport][pr][generated][llm]") {
    const LanRun r = run_lans({{kLanBSends}}, 3.0);
    INFO("errors: " << joined(r.errors));
    REQUIRE(r.ran);
    CHECK(r.errors.empty());
    REQUIRE(r.echoes.size() == 1);
    REQUIRE(r.echoes[0].size() == 2);
    // Its own load in its previous bin is zero for both frames, and so is the contention delay
    // (:4175-4179): what is left is the two link delays and the LAN's service with no contention.
    const double d1 = delay_of(r.echoes[0], 1.2), d2 = delay_of(r.echoes[0], 1.6);
    CHECK(d1 >= 2 * kDelay);
    CHECK(std::abs(d1 - d2) < 1e-9);
}

// Finding K131, measured: LAN B's second frame waits for a contention delay drawn at LAN A's load.
// With A's first bin empty the two frames of B take the same time; with A's first bin at 3 Mbit/s
// B's second frame takes longer, though nothing of A's ever reaches B. 3 Mbit/s is a row of the
// 10BaseT table exactly (ref/data/eth10T_perf_params.csv, granularity 1 Mbit/s), so the delay is
// one lognormal draw (:4198-4203), which is positive, and not an interpolation between two draws,
// which need not be; the row's packet loss ratio is 0, so the frame is not dropped either.
TEST_CASE("llm_mac: one LAN's contention delay is drawn at another LAN's last-bin load (K131)",
          "[refport][pr][generated][llm][k131]") {
    const LanRun leak = run_lans({{lan_a_sends(true)}, {kLanBSends}}, 3.0);
    INFO("errors: " << joined(leak.errors));
    REQUIRE(leak.ran);
    CHECK(leak.errors.empty());
    REQUIRE(leak.echoes.size() == 2);
    REQUIRE(leak.echoes[0].size() == 251);
    REQUIRE(leak.echoes[1].size() == 2);
    const double leak_first = delay_of(leak.echoes[1], 1.2), leak_second = delay_of(leak.echoes[1], 1.6);
    CHECK(leak_second > leak_first + 1e-7);

    // The same network with A's first bin empty. It runs after the first in the same process, so
    // it is also the check that the static is put back between runs (src/ref_state.cpp): left as
    // the first run left it, B's second frame would be drawn at 3 Mbit/s here too.
    const LanRun quiet = run_lans({{lan_a_sends(false)}, {kLanBSends}}, 3.0);
    INFO("errors: " << joined(quiet.errors));
    REQUIRE(quiet.ran);
    REQUIRE(quiet.echoes.size() == 2);
    REQUIRE(quiet.echoes[1].size() == 2);
    const double quiet_first = delay_of(quiet.echoes[1], 1.2), quiet_second = delay_of(quiet.echoes[1], 1.6);
    CHECK(std::abs(quiet_second - quiet_first) < 1e-9);
    // B's first frame does not depend on A at all: its own bin wrote the static before it read it.
    CHECK(std::abs(quiet_first - leak_first) < 1e-9);
}

// One partition, any thread count: the same echoes, to the bit. llm_mac is refused in more than
// one partition (the next case), so this is the determinism it has.
TEST_CASE("llm_mac: two LANs give the same echoes at every thread count", "[refport][pr][generated][llm]") {
    const LanRun one = run_lans({{lan_a_sends(true)}, {kLanBSends}}, 3.0, 1, 1);
    REQUIRE(one.ran);
    for (const std::uint32_t t : {2u, 4u}) {
        INFO("threads " << t);
        const LanRun r = run_lans({{lan_a_sends(true)}, {kLanBSends}}, 3.0, 1, t);
        REQUIRE(r.ran);
        REQUIRE(r.echoes.size() == one.echoes.size());
        for (std::size_t i = 0; i < r.echoes.size(); ++i) {
            REQUIRE(r.echoes[i].size() == one.echoes[i].size());
            for (std::size_t k = 0; k < r.echoes[i].size(); ++k) {
                CHECK(r.echoes[i][k].sent == one.echoes[i][k].sent);
                CHECK(r.echoes[i][k].arrived == one.echoes[i][k].arrived);
            }
        }
    }
}

// Two LANs, one per partition: refused in the model's name, not run wrong (K131: the previous-bin
// statics are one per run, src/ref_network_wide_models.inc). The refusal ends the process, so this
// case is hidden and the ctest entry netlab_refport_refuses_llm_mac_two_partitions runs it and
// expects that message (tests/expect_abort.cmake).
TEST_CASE("llm_mac in two partitions aborts in the model's name", "[.llm_two_abort]") {
    Lan a{lan_a_sends(true)}, b{kLanBSends};
    b.partition = 1;
    (void)run_lans({a, b}, 3.0, 2, 2);
    FAIL("the run returned; it should have been refused");
}
