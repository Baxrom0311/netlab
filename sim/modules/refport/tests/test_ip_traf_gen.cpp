// The reference's own ip_traf_gen (ip/ip_traf_gen.pr.m, C form by op_mko), the raw-IP source and
// sink above ip_encap_v4 in ethernet_ip_station_adv and ppp_ip_station_adv.
//
// PROVENANCE: ours. What is asserted is what ref/src/ip_traf_gen.pr.c says, and every expected
// number is computed here from its source.
//
// What runs: the model with its own default, no flows -- it registers, schedules nothing, and
// SINKS what IP hands up: each packet's delay, creation to arrival, goes to "IP Traffic
// Generator.Delay (secs)" and its size to "Traffic Received (bits/sec)", then 0 (:320-363).
//
// A flow runs too. Reading one loads its inter-arrival and size distributions through
// oms_dist_load_from_string (:222-226), whose first call asks the kernel for the names of its PDF
// files, prg_tfile_name_list_get (PrgC_Tfile_Type_Pdf_Sim), at ref/src/oms_dist_support.ex.c:525.
// On sim/fddi-stp that KP was refused, and a flow stopped there by name; sim/tail-models answers it
// with the 22 distribution names the library's model files enumerate (finding K85), and on the
// merge of the two the flow below loads `constant` and sends.

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstdint>
#include <memory>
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

constexpr double kUpDelay = 0.01;    // how long the stand-in holds a packet before handing it up
constexpr std::uint64_t kBits = 800;
const double kSendAt[] = {1.0, 1.5, 2.0};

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
        for (double at : kSendAt) (void)kp::op_intrpt_schedule_self(at, 0);
    }
    void run_exit() {
        if (kp::op_intrpt_type().value_or(IntrptType::BeginSim) != IntrptType::Self) return;
        auto pk = kp::op_pk_create(kBits);
        if (!pk) return;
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
    // The stand-in's three packets are still sunk, as with no flow.
    CHECK(r.delay.size() == 3);
}
