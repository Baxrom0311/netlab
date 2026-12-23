// The reference's own Raw Packet Generator: traf_gen/rpg_dispatcher.pr.m and the children it
// spawns, rpg_mgr and rpg_source (C forms by op_mko), above a stand-in for IP.
//
// PROVENANCE: ours. Every expected figure is computed here from the reference's source:
//   - rpg_dispatcher.pr.c:357-640: registers, waits two zero-delay waves, discovers the one
//     "ip_encap" of its node (so it runs over IP), and spawns one rpg_mgr per row of
//     `Traffic Generation Parameters`;
//   - rpg_mgr.pr.c:1173-1240: the row's `Start Time` is when the arrival process starts; for
//     "Sup-FRP" (:1240-1248, :147-246) the shape is 3 - 2H, the location A and the number of
//     sources M follow from the average rate, H and the fractal onset time scale, M rounded to
//     the nearest integer; a destination row's `IP Address` other than "Not Used" is taken as
//     written (:940-947); M rpg_source children are spawned (:1381-1404);
//   - rpg_source.pr.c:139-222: each sends through rpg_pk_send with an ip_encap_req_v4 ICI
//     carrying the destination and the row's ToS;
//   - rpg_dispatcher.pr.c:170-256: the size is the packet-size outcome's ceiling, less its
//     remainder modulo 8 -- 1001 bits go out as 1000 -- and each send writes the four Traffic Sent
//     statistics, the size then 0, one then 0;
//   - rpg_dispatcher.pr.c:450-490: what comes back from below is destroyed with its ICI, its size
//     and its delay written.

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "netlab/ip/formats.hpp"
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

struct Seen {
    SimTime at;
    std::uint64_t bits = 0;
    std::int64_t dest = 0;
    std::int64_t tos = -1;
};
std::vector<Seen> g_seen;
constexpr double kUpDelay = 0.01;
std::size_t g_echo = 0;  // how many of the first packets the stand-in hands back up

// IP's stand-in. It registers itself as rpg_dispatcher's discovery looks for it (protocol
// "ip_encap" in the same node, rpg_dispatcher.pr.c:540-544), records what comes down, and hands the
// first g_echo packets back up kUpDelay later with an ip_encap_ind_v4 ICI.
class IpStandIn final : public Process {
public:
    const FsmDef& fsm() const override {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "test_rpg_ip";
            d.initial = "init";
            d.states = {{"init", true, "init", "", ""}, {"run", false, "", "run", ""}};
            d.transitions = {{"init", "run", "default", "", "tr_0"}, {"run", "run", "default", "", "tr_1"}};
            d.intrpts.begsim = true;
            return d;
        }();
        return def;
    }
    void bind(Binder& b) override {
        b.exec("init", &IpStandIn::init);
        b.exec("run", &IpStandIn::run);
    }

private:
    void init() {
        const Objid self = ::op_id_self();
        OmsT_Pr_Handle h = ::oms_pr_process_register(::op_topo_parent(self), self, ::op_pro_self(), "test_rpg_ip");
        (void)::oms_pr_attr_set(h, "protocol", OMSC_PR_STRING, "ip_encap", OPC_NIL);
    }
    void run() {
        if (kp::op_intrpt_type().value_or(IntrptType::BeginSim) != IntrptType::Stream) return;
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
        if (g_seen.size() > g_echo) return;
        auto ind = kp::op_ici_create(ip::fmt_name::encap_ind_v4);
        if (!ind) return;
        (void)kp::op_ici_install(std::move(*ind));
        (void)kp::op_pk_send_delayed(std::move(*got), 0, kUpDelay);
        (void)kp::op_ici_install(std::nullopt);
    }
};

// One Sup-FRP arrival process, as rpg_mgr.pr.c:1218-1232 reads it.
struct SupFrp {
    double start = 1.0, rate = 100.0, hurst = 0.7, onset = 0.01;
    std::string size = "constant (1001)";
    std::int64_t tos = 32;
    std::string ip = "10.0.0.9";
};

struct Run {
    bool ok = false;
    std::vector<std::string> errors;
    std::size_t processes = 0;
    std::vector<Sample> sent_bps, sent_pps, rcvd_bps, delay;
    std::string state;
};

void set_row(Network& net, ObjId row, const SupFrp& f) {
    net.set_attr(row, "Start Time", AttrValue{f.start});
    net.set_attr(row, "Packet Size", AttrValue{f.size});
    net.set_attr(row, "Type of Service", AttrValue{f.tos});
    const ObjId ap = *net.add_compound(row, "Arrival Process");
    const ObjId a = *net.add_row(ap);
    net.set_attr(a, "Name", AttrValue{std::string("Sup-FRP")});
    net.set_attr(a, "Average Arrival Rate", AttrValue{f.rate});
    net.set_attr(a, "Hurst Parameter", AttrValue{f.hurst});
    net.set_attr(a, "Fractal Onset Time Scale", AttrValue{f.onset});
    // Read by rpg_mgr.pr.c:1224-1227 for every kind and used by others than Sup-FRP; the .pr.m's
    // Sup-FRP symbol sets them to "N/A".
    net.set_attr(a, "Source Activity Ratio", AttrValue{0.0});
    net.set_attr(a, "Peak-to-Mean Ratio", AttrValue{0.0});
    net.set_attr(a, "Average Flow Duration", AttrValue{0.0});
    net.set_attr(a, "Filter Window Height", AttrValue{std::string("N/A")});
    const ObjId di = *net.add_compound(row, "Destination Information");
    const ObjId d = *net.add_row(di);
    net.set_attr(d, "% Traffic", AttrValue{100.0});
    const ObjId dn = *net.add_compound(d, "Destination Name");
    const ObjId n = *net.add_row(dn);
    net.set_attr(n, "Node Name", AttrValue{std::string("Not Used")});
    net.set_attr(n, "IP Address", AttrValue{f.ip});
    net.set_attr(n, "MAC Address", AttrValue{std::int64_t{-1}});
}

// One node holding the dispatcher and the IP stand-in, in partition 0; with `second`, another
// such node in the last partition, with no traffic of its own.
Run run(const std::vector<SupFrp>& rows, double until, std::uint32_t threads = 1,
        std::uint32_t partitions = 1, bool second = false) {
    Run out;
    g_seen.clear();
    Network net({.seed = 7, .partitions = partitions, .threads = threads});
    ip::register_formats(net.formats());
    REQUIRE(refport::register_ref_models(net.models()).has_value());
    REQUIRE(net.models().add("test_rpg_ip", [] { return std::unique_ptr<Process>(std::make_unique<IpStandIn>()); }));
    auto add = [&](std::string name, kernel::PartitionId part) {
        const ObjId node = *net.add_node(std::move(name), part);
        ModuleAttrs a;
        a.process_model = "rpg_dispatcher";
        const ObjId rpg = *net.add_module(node, "rpg", ModuleKind::Processor, a);
        a.process_model = "test_rpg_ip";
        const ObjId ip = *net.add_module(node, "ip", ModuleKind::Processor, a);
        REQUIRE(net.add_stream(rpg, ip, StreamAttrs{.src_index = 0, .dest_index = 0}).has_value());
        REQUIRE(net.add_stream(ip, rpg, StreamAttrs{.src_index = 0, .dest_index = 0}).has_value());
        return rpg;
    };
    const ObjId rpg = add("n", 0);
    if (second) (void)add("m", static_cast<kernel::PartitionId>(partitions - 1));
    if (!rows.empty()) {
        const ObjId params = *net.add_compound(rpg, "Traffic Generation Parameters");
        for (const SupFrp& f : rows) set_row(net, *net.add_row(params), f);
    }
    out.ok = net.run_until(SimTime::from_seconds(until), false).has_value();
    for (const auto& e : net.errors()) out.errors.push_back(e.message);
    out.processes = net.module(rpg)->live_processes();
    if (auto* p = dynamic_cast<refport::RefProcess*>(net.module(rpg)->process(net.module(rpg)->root())))
        out.state = std::string(p->engine().state_name());
    const std::string g = "RPG.";
    if (const auto* v = net.local_stat(rpg, g + "Traffic Sent (bits/sec)")) out.sent_bps = *v;
    if (const auto* v = net.local_stat(rpg, g + "Traffic Sent (packets/sec)")) out.sent_pps = *v;
    if (const auto* v = net.local_stat(rpg, g + "Traffic Received (bits/sec)")) out.rcvd_bps = *v;
    if (const auto* v = net.local_stat(rpg, g + "Delay (secs)")) out.delay = *v;
    return out;
}

// rpg_mgr.pr.c:147-196: M for a Sup-FRP process, in the source's own arithmetic.
int sup_frp_sources(double rate, double hurst, double onset) {
    const double shape = 3.0 - 2.0 * hurst;
    double t1 = 2.0 * std::pow(shape, 2.0) * (shape - 1.0) * std::exp(shape);
    t1 *= 1 / ((2.0 - shape) * (3.0 - shape));
    const double t2 = 1.0 + (shape - 1.0) * std::exp(shape);
    t1 *= std::pow(t2, -2.0);
    const double location = std::pow(t1, 1.0 / (2.0 - shape)) * onset;
    const double m = rate * (1.0 + 1.0 / ((shape - 1.0) * std::exp(shape))) * location / shape;
    return static_cast<int>(m + 0.5);
}

}  // namespace

TEST_CASE("rpg_dispatcher with its default spawns nothing and sinks what comes up", "[refport][pr][rpg]") {
    const Run r = run({}, 3.0);
    CHECK(r.ok);
    CHECK(r.errors.empty());
    CHECK(r.state == "sink");  // init -> wait -> discover -> dispatch -> sink, all at t = 0
    CHECK(r.processes == 1);   // no row, no rpg_mgr
    CHECK(g_seen.empty());
}

TEST_CASE("rpg_dispatcher's Sup-FRP row spawns M sources that send from the start time", "[refport][pr][rpg][dist]") {
    const SupFrp f;
    const int m = sup_frp_sources(f.rate, f.hurst, f.onset);
    REQUIRE(m == 3);  // rate 100, H 0.7, T 0.01: M = 3.25 before rounding
    g_echo = 5;
    const Run r = run({f}, 3.0);
    CHECK(r.ok);
    CHECK(r.errors.empty());
    CHECK(r.state == "sink");
    // The dispatcher, one rpg_mgr (it blocks in spawn_sources and is not destroyed), M sources.
    CHECK(r.processes == static_cast<std::size_t>(2 + m));
    REQUIRE(!g_seen.empty());
    for (std::size_t i = 0; i < g_seen.size(); ++i) {
        INFO("packet " << i);
        CHECK(g_seen[i].at > SimTime::from_seconds(f.start));  // the first arrival is an outcome after it
        CHECK(g_seen[i].bits == 1000);                         // ceil(1001) - fmod(1001, 8)
        CHECK(g_seen[i].dest == 0x0A000009);
        CHECK(g_seen[i].tos == f.tos);
    }
    // A Sup-FRP source of M sources at rate 100 per second for 2 s: the count is a random
    // variable, so the bound is wide; what it rules out is no traffic and traffic at M times the
    // rate.
    CHECK(g_seen.size() > 100);
    CHECK(g_seen.size() < 400);
    // Four writes a packet over two local statistics: the size then 0, one then 0.
    REQUIRE(r.sent_bps.size() == 2 * g_seen.size());
    for (std::size_t i = 0; i < r.sent_bps.size(); ++i) CHECK(r.sent_bps[i].value == (i % 2 == 0 ? 1000.0 : 0.0));
    CHECK(r.sent_pps.size() == 2 * g_seen.size());
    // The first five came back up kUpDelay later and were sunk.
    REQUIRE(r.delay.size() == g_echo);
    for (const Sample& d : r.delay) CHECK(std::abs(d.value - kUpDelay) < 1e-12);
    CHECK(r.rcvd_bps.size() == 2 * g_echo);
    g_echo = 0;
}

// The dispatcher and its children keep network-wide state in file-scope variables
// (ref_state_kinds.tsv: rpg_sim_attrs_read, rpg_start_time, the flow file), so the node lives in
// one partition; what is claimed is the same traffic at every thread count and partition count
// with it in partition 0, and the refusal of a second partition (below).
TEST_CASE("rpg_dispatcher's traffic is the same at every thread count and partition count",
          "[refport][pr][rpg][determinism]") {
    const SupFrp f;
    g_echo = 3;
    const Run one = run({f}, 2.0);
    const std::vector<Seen> seen_one = g_seen;
    REQUIRE(!seen_one.empty());
    for (std::uint32_t partitions : {1u, 2u, 4u})
        for (std::uint32_t threads : {1u, 2u, 4u}) {
            if (partitions == 1 && threads == 1) continue;
            INFO("partitions " << partitions << ", threads " << threads);
            const Run r = run({f}, 2.0, threads, partitions);
            REQUIRE(g_seen.size() == seen_one.size());
            for (std::size_t i = 0; i < g_seen.size(); ++i) {
                CHECK(g_seen[i].at == seen_one[i].at);
                CHECK(g_seen[i].bits == seen_one[i].bits);
            }
            CHECK(r.sent_bps == one.sent_bps);
            CHECK(r.delay == one.delay);
        }
    g_echo = 0;
}

// Two dispatchers, one per partition: refused in the model's name, not run wrong. The refusal ends
// the process, so this case is hidden and the ctest entry netlab_refport_refuses_rpg_two_partitions
// runs it and expects that message (tests/expect_abort.cmake).
TEST_CASE("rpg_dispatcher in two partitions aborts in the model's name", "[.rpg_two_abort]") {
    (void)run({}, 1.0, 2, 2, true);
    FAIL("the run returned; it should have been refused");
}
