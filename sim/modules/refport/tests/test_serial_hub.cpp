// ip/serial_hub, the reference's IP-aware serial switch, run as the one process of a hub node
// with four ports, three of them linked to IP routers of THIS product (sim/modules/ip).
//
// PROVENANCE: ours. Nothing here is copied from the reference. The model under test is
// ref/src/serial_hub.pr.c, which the reference's own op_mko generated from ip/serial_hub.pr.m;
// line numbers cite that copy. What it reads of each router comes through
// ip_support_module_data_get, which here is a view of our IP's interface table
// (src/ref_ip_support.cpp, src/ref_ip_rte_view.c).
//
// The routers come from sim/modules/ip/tests/ipnet.hpp, the IP module's own harness: each is a
// scripted transport over `ip_encap` over `ip_dispatch`. What the harness does not do -- a link --
// is added here: each router's interface 0 is a point-to-point transmitter and receiver, joined by
// a duplex link to one port of the hub.

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstdint>
#include <map>
#include <memory>
#include <utility>
#include <string>
#include <vector>

#include "netlab/process/kp.hpp"
#include "netlab/process/module.hpp"
#include "netlab/refport/ref_process.hpp"

#include "../../ip/tests/ipnet.hpp"

using namespace netlab;
using namespace netlab::process;
namespace it = netlab::ip::testing;

namespace {

constexpr double kRate = 1e6;           // bits/s on every link
constexpr double kDelay = 0.001;        // s, each way
constexpr std::uint64_t kPayload = 8000;

// A transceiver, as tests/test_tr_hub.cpp has it: what arrives on a stream leaves on output 0.
class Relay final : public Process {
public:
    const FsmDef& fsm() const override {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "test_serial_relay";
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

// One scripted transmission from a router's transport.
it::SendSpec send(double at, std::string dest, int count = 1, double interval = 0) {
    it::SendSpec s;
    s.at = at;
    s.dest = std::move(dest);
    s.payload_bits = kPayload;
    s.count = count;
    s.interval = interval;
    return s;
}

struct Router {
    std::string name;
    std::string addr;
    int port;
    kernel::PartitionId partition = 0;
    std::vector<ip::StaticRouteConfig> routes = {};
    std::vector<it::SendSpec> sends = {};
};

// A node linked to a hub port that holds no IP: a transmitter and a receiver and nothing else.
struct Bare {
    std::string name;
    int port;
    kernel::PartitionId partition = 0;
};

struct HubRun {
    bool ran = false;
    std::vector<std::string> errors;
    std::vector<std::string> logs;
    std::string hub_state;
    std::map<std::string, std::vector<it::Rx>> rx;
};

// The hub's node as the library's serial switches have it: the hub process between a receiver and
// a transmitter per port, receiver p on the hub's input stream p and the hub's output stream p on
// transmitter p (sim/modules/model/library/devices/ip.json, serial_switch).
//
// `hub_first` creates the hub's node before the routers'. Under the kernel's old order of one
// instant (EventOrder::Source: same-time events by the id of the module that scheduled them) that
// decided whether the hub's four zero-time waits came before or after IP's own five; under the
// reference's order, the default since finding K72 closed, it decides nothing.
HubRun run_hub(const std::vector<Router>& routers, std::uint32_t partitions = 1, std::uint32_t threads = 1,
               kernel::PartitionId hub_partition = 0, bool hub_first = false,
               const std::vector<Bare>& bare = {}) {
    it::Topology topo(NetworkConfig{.seed = 1, .partitions = partitions, .threads = threads});
    Network& net = topo.net();
    // The harness has registered this product's IP, whose `ip_encap_v4` the reference's of the same
    // name cannot replace: register_ref_models reports that one refusal and adds everything else.
    (void)refport::register_ref_models(net.models());
    REQUIRE(net.models().find("serial_hub") != nullptr);
    REQUIRE(net.models().add("test_serial_relay", [] { return std::unique_ptr<Process>(std::make_unique<Relay>()); }));

    ModuleAttrs t;
    t.process_model = "test_serial_relay";
    ObjId hub = kInvalidObjId;
    std::vector<ObjId> hub_tx, hub_rx;
    const auto add_hub = [&] {
        const ObjId hub_node = *net.add_node("switch", hub_partition);
        ModuleAttrs a;
        a.process_model = "serial_hub";
        hub = *net.add_module(hub_node, "hub", ModuleKind::Processor, a);
        for (int p = 0; p < 4; ++p) {
            hub_tx.push_back(*net.add_module(hub_node, "pt_" + std::to_string(p), ModuleKind::PtTx, t));
            hub_rx.push_back(*net.add_module(hub_node, "pr_" + std::to_string(p), ModuleKind::PtRx, t));
            REQUIRE(net.add_stream(hub, hub_tx.back(), StreamAttrs{.src_index = p, .dest_index = 0}).has_value());
            REQUIRE(net.add_stream(hub_rx.back(), hub, StreamAttrs{.src_index = 0, .dest_index = p}).has_value());
        }
    };
    if (hub_first) add_hub();
    struct Ends {
        ObjId tx, rx;
        int port;
        std::string name;
    };
    std::vector<Ends> ends;
    LinkAttrs la;
    la.data_rate = kRate;
    la.delay = SimTime::from_seconds(kDelay);
    for (const Router& r : routers) {
        ip::NodeIpConfig cfg = it::router({it::iface(r.addr, "255.255.255.0")});
        cfg.static_routes = r.routes;
        it::Node& n = topo.add(r.name, cfg, r.partition);
        n.hooks->sends = r.sends;
        const ObjId tx = *net.add_module(n.node, "pt_0", ModuleKind::PtTx, t);
        const ObjId rx = *net.add_module(n.node, "pr_0", ModuleKind::PtRx, t);
        // Interface 0 of the router is IP's stream 1 each way (stream 0 is ip_encap), and both
        // ends name the interface's row (ip/src/dispatch.cpp, discover_streams).
        auto out = net.add_stream(n.ip, tx, StreamAttrs{.src_index = 1, .dest_index = 0});
        auto in = net.add_stream(rx, n.ip, StreamAttrs{.src_index = 0, .dest_index = 1});
        REQUIRE(out.has_value());
        REQUIRE(in.has_value());
        net.set_attr(*out, "ip addr index", AttrValue{std::int64_t{0}});
        net.set_attr(*in, "ip addr index dest", AttrValue{std::int64_t{0}});
        ends.push_back({tx, rx, r.port, r.name});
    }
    for (const Bare& b : bare) {
        const ObjId node = *net.add_node(b.name, b.partition);
        const ObjId tx = *net.add_module(node, "pt_0", ModuleKind::PtTx, t);
        const ObjId rx = *net.add_module(node, "pr_0", ModuleKind::PtRx, t);
        ends.push_back({tx, rx, b.port, b.name});
    }
    if (!hub_first) add_hub();
    for (const Ends& e : ends) {
        const auto at = static_cast<std::size_t>(e.port);
        REQUIRE(net.add_link("l_" + e.name, LinkEnds{e.tx, e.rx, hub_tx[at], hub_rx[at]}, la).has_value());
    }
    HubRun out;
    out.ran = static_cast<bool>(topo.run(SimTime::from_seconds(5.0)));
    for (const auto& e : net.errors()) out.errors.push_back(e.message);
    out.logs = net.logs();
    if (ProcessorModule* m = net.module(hub))
        if (Process* p = m->process(m->root())) out.hub_state = std::string(p->engine().state_name());
    for (const Router& r : routers) out.rx[r.name] = topo.node(r.name).hooks->rx;
    return out;
}

std::string joined(const std::vector<std::string>& lines) {
    std::string s;
    for (const std::string& l : lines) s += "[" + l + "] ";
    return s;
}

std::vector<Router> three_routers() {
    return {
        {"r1", "10.0.0.1", 0},
        {"r2", "10.0.0.2", 1},
        {"r3", "10.0.0.3", 3},
    };
}

// One hop is the link's delay and nothing else. This product's link carries a packet with its
// propagation delay only (process/tests/test_links.cpp, "a duplex link carries..."); the time a
// transmitter takes is its process model's, and the transceivers here are Relay, which takes none.
// The serial hub itself spends no time either: it sends at once (:305-326).
constexpr double kHop = kDelay;

}  // namespace

TEST_CASE("serial_hub sends a datagram to the one linked router whose interface address is its next hop",
          "[refport][pr][generated][serial_hub]") {
    auto routers = three_routers();
    routers[0].sends = {send(1.0, "10.0.0.2")};
    routers[2].sends = {send(2.0, "10.0.0.1")};
    const HubRun r = run_hub(routers);
    INFO("errors: " << joined(r.errors));
    REQUIRE(r.ran);
    CHECK(r.errors.empty());
    // :806-836 four zero-time waits, then init_start reads the routers' tables (ip_hub_initialize,
    // :146-234) and moves to pkt_fwd.
    CHECK(r.hub_state == "pkt_fwd");
    // :256-281 the next hop is the destination's own address (each is on the hub's /24), whose
    // table has ONE stream, the port of the router that owns it; the datagram leaves on it alone.
    REQUIRE(r.rx.at("r2").size() == 1);
    CHECK(r.rx.at("r2")[0].src.to_string() == "10.0.0.1");
    CHECK(r.rx.at("r2")[0].time.seconds() == Catch::Approx(1.0 + 2 * kHop));
    REQUIRE(r.rx.at("r1").size() == 1);
    CHECK(r.rx.at("r1")[0].src.to_string() == "10.0.0.3");
    CHECK(r.rx.at("r1")[0].time.seconds() == Catch::Approx(2.0 + 2 * kHop));
    CHECK(r.rx.at("r3").empty());
}

TEST_CASE("serial_hub copies a subnet broadcast to every linked router but the sender",
          "[refport][pr][generated][serial_hub]") {
    auto routers = three_routers();
    routers[1].sends = {send(1.0, "10.0.0.255")};
    const HubRun r = run_hub(routers);
    INFO("errors: " << joined(r.errors));
    REQUIRE(r.ran);
    CHECK(r.errors.empty());
    // :429-450 every interface adds its port to its subnet's broadcast entry; :302-326 a copy goes
    // to each entry that is not the input stream, so r1 and r3 each get one and r2 none back.
    CHECK(r.rx.at("r1").size() == 1);
    CHECK(r.rx.at("r3").size() == 1);
    CHECK(r.rx.at("r2").empty());
}

TEST_CASE("serial_hub destroys a datagram whose next hop no linked router owns, and logs it",
          "[refport][pr][generated][serial_hub]") {
    auto routers = three_routers();
    // r1 reaches 20/8 through 10.0.0.9, an address on the hub's subnet that nothing owns.
    ip::StaticRouteConfig via_nobody;
    via_nobody.destination = "20.0.0.0";
    via_nobody.subnet_mask = "255.0.0.0";
    via_nobody.next_hop = "10.0.0.9";
    routers[0].routes = {via_nobody};
    routers[0].sends = {send(1.0, "20.0.0.1")};
    const HubRun r = run_hub(routers);
    INFO("errors: " << joined(r.errors) << " | logs: " << joined(r.logs));
    REQUIRE(r.ran);
    CHECK(r.errors.empty());
    for (const char* n : {"r1", "r2", "r3"}) CHECK(r.rx.at(n).empty());
    // :283-291 no table for the next hop: ip_hub_no_route_log_write (:493-526), then destroyed.
    const auto logged = std::count_if(r.logs.begin(), r.logs.end(), [](const std::string& l) {
        return l.find("destined to (20.0.0.1)") != std::string::npos &&
               l.find("next hop address of (10.0.0.9)") != std::string::npos;
    });
    CHECK(logged == 1);
}

TEST_CASE("serial_hub forwards the same way at every thread count and partitioning that keeps it with its routers",
          "[refport][pr][generated][serial_hub][determinism]") {
    auto routers = three_routers();
    routers[0].sends = {send(1.0, "10.0.0.2", 5, 0.01)};
    routers[1].sends = {send(1.0, "10.0.0.255", 3, 0.02)};
    routers[2].sends = {send(1.005, "10.0.0.1", 4, 0.01)};
    const auto key = [](const HubRun& r) {
        std::vector<std::string> out;
        for (const auto& [name, rx] : r.rx)
            for (const it::Rx& x : rx)
                out.push_back(name + " " + x.src.to_string() + " " + std::to_string(x.time.ps()));
        return out;
    };
    const HubRun base = run_hub(routers);
    REQUIRE(base.ran);
    REQUIRE(base.errors.empty());
    CHECK(key(base).size() == 5 + 2 * 3 + 4);
    for (std::uint32_t threads : {1u, 2u, 4u}) {
        // A second partition with nothing of the hub's in it, so the hub runs beside it.
        const HubRun r = run_hub(routers, 2, threads, 0);
        INFO("threads " << threads << ": " << joined(r.errors));
        REQUIRE(r.ran);
        CHECK(key(r) == key(base));
    }
}

TEST_CASE("serial_hub created before its routers delivers as one created after them (K72)",
          "[refport][pr][generated][serial_hub][K72]") {
    auto routers = three_routers();
    routers[0].sends = {send(1.0, "10.0.0.2")};
    const HubRun r = run_hub(routers, 1, 1, 0, /*hub_first=*/true);
    INFO("errors: " << joined(r.errors));
    REQUIRE(r.ran);
    CHECK(r.errors.empty());
    CHECK(r.hub_state == "pkt_fwd");
    // The fifth observable of finding K72, closed 2026-12-23. Until then this case pinned a known
    // wrong: with the hub's module the lower id, EventOrder::Source ran every one of its zero-time
    // self interrupts before any of IP's, ip_support_module_data_get found three empty interface
    // tables and answered OPC_NIL (src/ref_ip_support.cpp), the hub knew no address, and the
    // datagram was destroyed at :283-291 with the no-route log line (r2 received nothing; one
    // such line). In the reference's order the waits interleave with IP's and the hub reads full
    // tables whichever was created first: the result is the hub-last run's.
    const HubRun last = run_hub(routers);
    REQUIRE(last.ran);
    REQUIRE(last.rx.at("r2").size() == 1);
    REQUIRE(r.rx.at("r2").size() == 1);
    CHECK(r.rx.at("r2")[0].src.to_string() == "10.0.0.1");
    CHECK(r.rx.at("r2")[0].time == last.rx.at("r2")[0].time);
    const auto logged = std::count_if(r.logs.begin(), r.logs.end(), [](const std::string& l) {
        return l.find("destined to (10.0.0.2)") != std::string::npos;
    });
    CHECK(logged == 0);
}

// The other half of finding K172. The refusal of a router in another partition is decided from
// what is fixed before the run -- the node's partition, and whether one of its modules runs
// ip_dispatch -- so a linked node of another partition that holds no IP is not refused, whatever
// the threads do: ip_support_module_data_get answers OPC_NIL for it, as the reference's does for a
// node without IP, and the hub forwards among the routers it knows. Before the fix the same node
// was not refused either, but only because it never registers; a node with IP was refused or not
// by the race (src/ref_ip_support.cpp, netlab_ref_ip_rte_view_get).
TEST_CASE("serial_hub takes a linked node of another partition that holds no IP as no router (K172)",
          "[refport][pr][generated][serial_hub][K172]") {
    auto routers = three_routers();
    routers[0].sends = {send(1.0, "10.0.0.2")};
    for (int k = 0; k < 5; ++k) {
        INFO("run " << k);
        const HubRun r = run_hub(routers, 2, 2, 0, false, {Bare{"bare", 2, 1}});
        INFO("errors: " << joined(r.errors));
        REQUIRE(r.ran);
        CHECK(r.errors.empty());
        CHECK(r.hub_state == "pkt_fwd");
        REQUIRE(r.rx.at("r2").size() == 1);
        CHECK(r.rx.at("r2")[0].src.to_string() == "10.0.0.1");
        CHECK(r.rx.at("r2")[0].time.seconds() == Catch::Approx(1.0 + 2 * kHop));
    }
}

// Run by ctest through tests/expect_abort.cmake (netlab_refport_refuses_serial_hub_cross_partition).
// Refused whichever thread runs first since finding K172 closed; it was refused 29 times in 30
// under Clang before, when the refusal waited for the other partition's IP to register.
TEST_CASE("serial_hub refuses a router in another partition", "[.serial_hub_cross_partition_abort]") {
    auto routers = three_routers();
    routers[2].partition = 1;
    (void)run_hub(routers, 2, 2, 0);
}
