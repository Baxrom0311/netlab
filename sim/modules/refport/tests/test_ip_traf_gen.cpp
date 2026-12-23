// The reference's own ip_traf_gen (ip/ip_traf_gen.pr.m, C form by op_mko), the raw-IP source and
// sink above ip_encap_v4 in ethernet_ip_station_adv and ppp_ip_station_adv.
//
// PROVENANCE: ours. What is asserted is what ref/src/ip_traf_gen.pr.c says, and every expected
// number is computed here from its source:
//   - one self interrupt per flow at the flow's Start Time, the row number as the code (:203-224);
//   - each packet is an unformatted packet of 8 * Packet Size bits, sent on stream 0 with the
//     ip_encap_req_v4 ICI carrying the flow's destination and ToS, and the next one scheduled one
//     inter-arrival time later (:252-314);
//   - a packet arriving from IP is destroyed, its delay, creation to arrival, written to
//     "IP Traffic Generator.Delay (secs)" and its size to "Traffic Received (bits/sec)", then 0
//     (:320-363).
// A flow's two distributions are loaded through the reference's own oms_dist_load_from_string
// (:222-226), which since 2026-12-23 finds the kernel's distribution names where the reference
// does (src/prg_c_shim.cpp, prg_tfile_name_list_get); until then a flow stopped the run there.
//
// The stand-in for IP below takes each packet, records the request ICI, and hands the same packet
// back kUpDelay later with an ip_encap_ind_v4 ICI, as ip_encap_v4's DECAP does; with no flows it
// makes three packets of its own and hands them up the same way. (sim/tail-models answered the
// same KP the same way from the library's model files, finding K85; the merge keeps this branch's
// list, which a probe of the reference measured.)

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "netlab/ip/formats.hpp"
#include "netlab/process/kp.hpp"
#include "netlab/process/models.hpp"
#include "netlab/process/module.hpp"
#include "netlab/refport/ref_process.hpp"

using namespace netlab;
using namespace netlab::process;

namespace {

struct Seen {
    SimTime at;
    std::uint64_t bits = 0;
    std::int64_t dest = 0;
    std::int64_t tos = -1;
};
std::vector<Seen> g_seen;

constexpr double kUpDelay = 0.01;    // how long the stand-in holds a packet before handing it up
constexpr std::uint64_t kBits = 800;
const double kSendAt[] = {1.0, 1.5, 2.0};
bool g_make_own = true;  // the stand-in makes packets of its own only in the no-flow runs

// IP's stand-in: at each of kSendAt creates an 800-bit packet and hands it up on stream 0,
// kUpDelay later, with an ip_encap_ind_v4 ICI as ip_encap_v4's DECAP does.
class IpStandIn final : public Process {
public:
    static const FsmDef& table() {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "test_ip_stand_in";
            d.initial = "init";
            d.states = {{"init", true, "init", "", ""}, {"run", false, "", "run", ""}};
            d.transitions = {{"init", "run", "default", "", "tr_0"}, {"run", "run", "", "", "tr_1"}};
            d.intrpts.begsim = true;
            return d;
        }();
        return def;
    }
    const FsmDef& fsm() const override { return table(); }
    void bind(Binder& b) override {
        b.exec("init", &IpStandIn::init_enter);
        b.exec("run", &IpStandIn::run_exit);
    }

private:
    void init_enter() {
        if (g_make_own)
            for (double at : kSendAt) (void)kp::op_intrpt_schedule_self(at, 0);
    }
    void run_exit() {
        const IntrptType type = kp::op_intrpt_type().value_or(IntrptType::BeginSim);
        std::optional<packet::Packet> pk;
        if (type == IntrptType::Stream) {
            auto got = kp::op_pk_get(kp::op_intrpt_strm().value_or(0));
            if (!got) return;
            Seen s;
            s.at = kp::op_sim_time().value_or(SimTime{});
            s.bits = got->size_bits();
            if (const packet::Ici* ici = kp::op_intrpt_ici().value_or(nullptr)) {
                if (auto v = ici->get_int("dest_addr")) s.dest = *v;
                if (auto v = ici->get_int("Type of Service")) s.tos = *v;
            }
            g_seen.push_back(s);
            pk = std::move(*got);
        } else if (type == IntrptType::Self) {
            auto made = kp::op_pk_create(kBits);
            if (!made) return;
            pk = std::move(*made);
        } else {
            return;
        }
        auto ind = kp::op_ici_create(ip::fmt_name::encap_ind_v4);
        if (!ind) return;
        (void)kp::op_ici_install(std::move(*ind));
        (void)kp::op_pk_send_delayed(std::move(*pk), 0, kUpDelay);
        (void)kp::op_ici_install(std::nullopt);
    }
};

struct Run {
    bool ok = false;
    std::vector<std::string> errors;
    std::vector<Sample> delay, rcvd_bps, rcvd_pps, sent_pps;
};

// One node: traf_gen <-> the stand-in, stream 0 each way. `flows` rows of Traffic Generation
// Parameters (0 = the model's default).
Run run(int flows, std::uint32_t threads = 1, double until = 3.0) {
    Run out;
    g_seen.clear();
    g_make_own = flows == 0;
    Network net({.seed = 1, .threads = threads});
    ip::register_formats(net.formats());
    REQUIRE(refport::register_ref_models(net.models()).has_value());
    REQUIRE(net.models().add("test_ip_stand_in", [] { return std::unique_ptr<Process>(std::make_unique<IpStandIn>()); }));
    const ObjId node = *net.add_node("n");
    ModuleAttrs a;
    a.process_model = "ip_traf_gen";
    const ObjId tg = *net.add_module(node, "traf_gen", ModuleKind::Processor, a);
    a.process_model = "test_ip_stand_in";
    const ObjId ip = *net.add_module(node, "ip", ModuleKind::Processor, a);
    REQUIRE(net.add_stream(tg, ip, StreamAttrs{.src_index = 0, .dest_index = 0}).has_value());
    REQUIRE(net.add_stream(ip, tg, StreamAttrs{.src_index = 0, .dest_index = 0}).has_value());
    if (flows > 0) {
        auto params = net.add_compound(tg, "Traffic Generation Parameters");
        REQUIRE(params.has_value());
        for (int i = 0; i < flows; ++i) {
            auto row = net.add_row(*params);
            REQUIRE(row.has_value());
            net.set_attr(*row, "Start Time", AttrValue{1.0 + i});
            net.set_attr(*row, "Packet Inter-Arrival Time", AttrValue{std::string("constant (0.5)")});
            net.set_attr(*row, "Packet Size", AttrValue{std::string("constant (100)")});
            net.set_attr(*row, "Destination IP Address", AttrValue{"10.0.0." + std::to_string(2 + i)});
            net.set_attr(*row, "Type of Service", AttrValue{std::int64_t{32 * i}});
        }
    }
    out.ok = net.run_until(SimTime::from_seconds(until)).has_value();
    for (const auto& e : net.errors()) out.errors.push_back(e.message);
    const std::string g = "IP Traffic Generator.";
    if (const auto* v = net.local_stat(tg, g + "Delay (secs)")) out.delay = *v;
    if (const auto* v = net.local_stat(tg, g + "Traffic Received (bits/sec)")) out.rcvd_bps = *v;
    if (const auto* v = net.local_stat(tg, g + "Traffic Received (packets/sec)")) out.rcvd_pps = *v;
    if (const auto* v = net.local_stat(tg, g + "Traffic Sent (packets/sec)")) out.sent_pps = *v;
    return out;
}

}  // namespace

TEST_CASE("ip_traf_gen with its default sends nothing and sinks what IP hands up", "[refport][pr][ip][ip_traf_gen]") {
    const Run r = run(0);
    CHECK(r.ok);
    CHECK(r.errors.empty());
    CHECK(r.sent_pps.empty());  // no flows: no self interrupt, nothing sent (:203-211)
    // Each of the three packets arrives kUpDelay after it was created: one delay sample each,
    // written at the arrival, of exactly that delay (:353).
    REQUIRE(r.delay.size() == 3);
    for (std::size_t i = 0; i < 3; ++i) {
        INFO("packet " << i);
        CHECK(r.delay[i].time == SimTime::from_seconds(kSendAt[i] + kUpDelay));
        CHECK(std::abs(r.delay[i].value - kUpDelay) < 1e-12);
    }
    // The size, then 0; one, then 0 (:347-350).
    REQUIRE(r.rcvd_bps.size() == 6);
    REQUIRE(r.rcvd_pps.size() == 6);
    for (std::size_t i = 0; i < 6; ++i) {
        CHECK(r.rcvd_bps[i].value == (i % 2 == 0 ? static_cast<double>(kBits) : 0.0));
        CHECK(r.rcvd_pps[i].value == (i % 2 == 0 ? 1.0 : 0.0));
    }
}

TEST_CASE("ip_traf_gen's run is the same at every thread count", "[refport][pr][ip][ip_traf_gen][determinism]") {
    // One node, so one partition holds it; the thread count varies.
    const Run one = run(0);
    for (std::uint32_t threads : {2u, 4u}) {
        INFO("threads " << threads);
        const Run r = run(0, threads);
        CHECK(r.errors.empty());
        CHECK(r.delay == one.delay);
        CHECK(r.rcvd_bps == one.rcvd_bps);
        CHECK(r.rcvd_pps == one.rcvd_pps);
    }
}

TEST_CASE("ip_traf_gen sends each flow's packets from its start time, and sinks what comes back",
          "[refport][pr][ip][ip_traf_gen][dist]") {
    const Run r = run(2);
    CHECK(r.ok);
    CHECK(r.errors.empty());
    // Flow i from 1 + i s, every 0.5 s (constant (0.5)), 100 bytes (constant (100)), to
    // 10.0.0.(2 + i), ToS 32 i; run_until(3.0) does not run 3.0 itself (finding K60). At 2.0 flow 1
    // goes first: its interrupt was scheduled at t = 0, flow 0's at 1.5, and one module's self
    // interrupts of one instant run in the order they were scheduled, here as in the reference
    // (finding K72's rule). At 2.5 the order of 2.0 carries over.
    const std::vector<std::pair<double, int>> want = {{1.0, 0}, {1.5, 0}, {2.0, 1}, {2.0, 0}, {2.5, 1}, {2.5, 0}};
    REQUIRE(g_seen.size() == want.size());
    for (std::size_t i = 0; i < want.size(); ++i) {
        INFO("packet " << i);
        CHECK(g_seen[i].at == SimTime::from_seconds(want[i].first));
        CHECK(g_seen[i].bits == 800);  // 8 * 100 bytes, :280-281
        CHECK(g_seen[i].dest == 0x0A000002 + want[i].second);
        CHECK(g_seen[i].tos == 32 * want[i].second);
    }
    // Sent: one, then 0, per packet (:285-286). Each came back kUpDelay later and was sunk.
    CHECK(r.sent_pps.size() == 2 * want.size());
    REQUIRE(r.delay.size() == want.size());
    for (const Sample& d : r.delay) CHECK(std::abs(d.value - kUpDelay) < 1e-12);
    REQUIRE(r.rcvd_bps.size() == 2 * want.size());
    for (std::size_t i = 0; i < r.rcvd_bps.size(); ++i) CHECK(r.rcvd_bps[i].value == (i % 2 == 0 ? 800.0 : 0.0));
}

TEST_CASE("ip_traf_gen's flows are the same at every thread count", "[refport][pr][ip][ip_traf_gen][dist][determinism]") {
    const Run one = run(2);
    const std::vector<Seen> seen_one = g_seen;
    for (std::uint32_t threads : {2u, 4u}) {
        INFO("threads " << threads);
        const Run r = run(2, threads);
        REQUIRE(g_seen.size() == seen_one.size());
        for (std::size_t i = 0; i < g_seen.size(); ++i) {
            CHECK(g_seen[i].at == seen_one[i].at);
            CHECK(g_seen[i].dest == seen_one[i].dest);
            CHECK(g_seen[i].tos == seen_one[i].tos);
        }
        CHECK(r.delay == one.delay);
    }
}

TEST_CASE("a flow of ip_traf_gen sends at its start time and at every inter-arrival after it",
          "[refport][pr][ip][ip_traf_gen]") {
    // One row: Start Time 1.0, `constant (0.5)` between packets, `constant (100)` bytes.
    const Run r = run(1, 1, 2.75);
    CHECK(r.ok);
    CHECK(r.errors.empty());
    // :222 the start time is the first self interrupt; :270-272 each one schedules the next 0.5 s
    // on; :276-282 a packet of 8 x 100 bits, written as its size then 0 and as one then 0. Before
    // 2.75 s that is 1.0, 1.5, 2.0 and 2.5.
    REQUIRE(r.sent_pps.size() == 8);
    for (std::size_t i = 0; i < 8; ++i) {
        INFO("sample " << i);
        CHECK(r.sent_pps[i].time == SimTime::from_seconds(1.0 + 0.5 * static_cast<double>(i / 2)));
        CHECK(r.sent_pps[i].value == (i % 2 == 0 ? 1.0 : 0.0));
    }
    // With a flow the stand-in makes no packets of its own; it hands each of the four back, and
    // each is sunk.
    CHECK(r.delay.size() == 4);
}
