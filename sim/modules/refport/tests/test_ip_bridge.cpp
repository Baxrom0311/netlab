// The bridge between this product's IP and the reference's IP support layer (src/ip_rte_bridge.c,
// sim/docs/node-models.md "The IP support layer"). PROVENANCE: ours.
#include <catch2/catch_test_macros.hpp>

#include <cstdlib>
#include <format>
#include <map>
#include <functional>
#include <memory>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "../src/ip_rte_bridge.h"
#include "ip_bridge_c_probe.h"
#include "netlab/ip/module_data.hpp"
#include "netlab/refport/ip_bridge.hpp"
#include "ripnet.hpp"

namespace {
constexpr unsigned int kAddr = (192u << 24) | (0u << 16) | (2u << 8) | 7u;  // 192.0.2.7
constexpr long long kInvalidObjid = -2147483647;  // OPC_OBJID_INVALID, include/opnet.h
}  // namespace

// ip/ip_support.ex.c answers from the network-wide NATO table `ip_table_handle`, which the bridge
// builds only for a network that holds a client model of it (src/ip_rte_bridge.c). The reference's
// lookup hands the handle to nato.ex.c with no check, so with no table it would read through a null
// pointer: the wrapper refuses by name instead. Until 2026-12-30 it answered "absent".
TEST_CASE("with no address table, a node lookup by address is refused by name", "[.ip_table_absent_abort]") {
    ipb_probe_table_remove();
    long long objid = 0;
    ipb_probe_lookup(kAddr, 0, &objid, nullptr);
    FAIL("the lookup answered " << objid);
}

TEST_CASE("with an address table, the reference's own lookup answers from it",
          "[refport][ip_bridge]") {
    ipb_probe_table_install(kAddr, 42);
    long long objid = 0;
    ipb_probe_lookup(kAddr, 0, &objid, nullptr);
    CHECK(objid == 42);
    ipb_probe_lookup(kAddr + 1, 0, &objid, nullptr);
    CHECK(objid == kInvalidObjid);
    ipb_probe_table_remove();
}

// ---- The mirror, on this product's IP with native RIP ------------------------------------------
//
// rip/tests/ripnet.hpp builds real routers: rip_v3 over udp over ip_encap over ip_dispatch. A node
// that also holds the driver below -- a client of the bridge, as a reference routing model of the
// layer will be -- gets the reference's module data and a mirror of its ip::Fib.

namespace {

namespace np = netlab::process;
using namespace netlab::rip::testing;  // NOLINT(google-build-using-namespace)
using netlab::SimTime;

constexpr const char* kDriverModel = "ipb_test_driver";

unsigned int v4(std::string_view s) { return a4(s).value(); }

struct DriverStep {
    double at = 0;
    std::function<void(long long node)> act;
};
struct DriverHooks {
    std::vector<DriverStep> steps;
};

// What a reference routing model of the layer is to the bridge: a process on the node, run inside
// an event, calling the reference's route-table procedures (tests/ip_bridge_c_probe.c).
class BridgeDriver final : public np::Process {
public:
    explicit BridgeDriver(std::shared_ptr<DriverHooks> h) : hooks_(std::move(h)) {}
    static const np::FsmDef& table() {
        static const np::FsmDef def = [] {
            np::FsmDef d;
            d.model = kDriverModel;
            d.initial = "init";
            d.states = {{"init", true, "init_enter", "", "schedules the script"},
                        {"wait", false, "", "wait_exit", "runs one step"}};
            d.transitions = {{"init", "wait", "default", "", "tr_0"}, {"wait", "wait", "default", "", "tr_1"}};
            d.intrpts.begsim = true;
            return d;
        }();
        return def;
    }
    const np::FsmDef& fsm() const override { return table(); }
    void bind(np::Binder& b) override {
        b.exec("init_enter", &BridgeDriver::init_enter);
        b.exec("wait_exit", &BridgeDriver::wait_exit);
    }

private:
    void init_enter() {
        using namespace np::kp;  // NOLINT(google-build-using-namespace)
        node_ = op_topo_parent(op_id_self().value_or(np::kInvalidObjId)).value_or(np::kInvalidObjId);
        for (std::size_t k = 0; k < hooks_->steps.size(); ++k) {
            (void)op_intrpt_schedule_self(SimTime::from_seconds(hooks_->steps[k].at), static_cast<int>(k));
        }
    }
    void wait_exit() {
        using namespace np::kp;  // NOLINT(google-build-using-namespace)
        if (op_intrpt_type().value_or(np::IntrptType::Invalid) != np::IntrptType::Self) return;
        const auto k = static_cast<std::size_t>(op_intrpt_code().value_or(0));
        if (k < hooks_->steps.size()) hooks_->steps[k].act(static_cast<long long>(node_));
    }
    std::shared_ptr<DriverHooks> hooks_;
    np::ObjId node_ = np::kInvalidObjId;
};

void add_driver(Topology& t, const std::string& node, std::shared_ptr<DriverHooks> hooks) {
    REQUIRE(netlab::refport::ip_bridge_register(t.net().models()));
    netlab::refport::ip_bridge_client(kDriverModel);
    if (t.net().models().find(kDriverModel) == nullptr) {
        (void)t.net().models().add(kDriverModel, [hooks] {
            return std::unique_ptr<np::Process>(std::make_unique<BridgeDriver>(hooks));
        });
    }
    np::ModuleAttrs a;
    a.process_model = kDriverModel;
    (void)t.net().add_module(t.node(node).node, "ipb_driver", np::ModuleKind::Processor, a);
}

// S1 of the RIP suite with a one-millisecond link delay, so that its nodes may sit in different
// partitions: R1 and H1 in `p0`, R2 and H2 in `p1`.
void build_s1_split(Topology& t, netlab::kernel::PartitionId p0, netlab::kernel::PartitionId p1) {
    t.add("R1", rip_router({"10.0.1.1/24", "10.0.2.1/24"}), rip_cfg(2), p0);
    t.add("R2", rip_router({"10.0.2.2/24", "10.0.3.1/24"}), rip_cfg(2), p1);
    t.add_host("H1", plain_host({"10.0.1.2/24"}), p0);
    t.add_host("H2", plain_host({"10.0.3.2/24"}), p1);
    const SimTime d = SimTime::from_ms(1);
    t.connect("R1", 1, "R2", 0, d);
    t.connect("R1", 0, "H1", 0, d);
    t.connect("R2", 1, "H2", 0, d);
}

const netlab::ip::RouteEntry* fib_entry(const netlab::ip::ModuleData* md, std::string_view prefix) {
    return md == nullptr ? nullptr : md->fib.find(*netlab::netaddr::Ipv4Prefix::parse(prefix));
}

struct Mirrored {
    bool present = false;
    int proto = -1;
    long long source_id = -1;
    int admin = -1;
    int hops = 0;
    unsigned int first_hop = 0;
};

Mirrored mirror_of(void* iprmd, const netlab::netaddr::Ipv4Prefix& p) {
    Mirrored m;
    m.present = netlab_ipb_mirror_entry(iprmd, p.network().value(), static_cast<int>(p.length()), &m.proto,
                                        &m.source_id, &m.admin, &m.hops, &m.first_hop) != 0;
    return m;
}

// Every node's ip::Fib, its route-table statistics, and -- where the bridge built one -- its
// mirror, entry by entry, as text.
std::string dump(Topology& t, const std::vector<std::string>& names) {
    std::string out;
    for (const std::string& name : names) {
        out += name + "\n";
        const netlab::ip::ModuleData* md = t.ip_data(name);
        if (md == nullptr) continue;
        for (const netlab::ip::RouteEntry& e : md->fib.entries()) {
            out += std::format("  fib {} proto={}/{} d={}", e.prefix.to_string(), static_cast<int>(e.proto),
                               e.source_id, e.admin_distance);
            for (const netlab::ip::NextHop& h : e.hops) {
                out += std::format(" {}@{}/{}", h.addr.to_string(), h.port.iface, h.metric);
            }
            out += std::format(" backups={}\n", e.backups.size());
        }
        for (const std::string_view stat :
             {"Route Table.Total Number of Updates", "Route Table.Number of Route Additions",
              "Route Table.Number of Route Deletions", "Route Table.Number of Next Hop Updates",
              "Route Table.Number of Route Table Entries", "Route Table.Time of Last Update"}) {
            const auto* s = t.net().local_stat(t.node(name).ip, stat);
            double sum = 0;
            std::size_t n = 0;
            if (s != nullptr) {
                n = s->size();
                for (const np::Sample& x : *s) sum += x.value;
            }
            out += std::format("  stat {} n={} sum={}\n", stat, n, sum);
        }
        if (void* iprmd = netlab::refport::ip_bridge_module_data(static_cast<long long>(t.node(name).node))) {
            out += std::format("  mirror size={}\n", netlab_ipb_mirror_size(iprmd));
            for (const netlab::ip::RouteEntry& e : md->fib.entries()) {
                const Mirrored m = mirror_of(iprmd, e.prefix);
                out += std::format("  mirror {} {} proto={}/{} d={} hops={} first={}\n", e.prefix.to_string(),
                                   m.present ? "present" : "ABSENT", m.proto, m.source_id, m.admin, m.hops,
                                   netlab::netaddr::Ipv4Address{m.first_hop}.to_string());
            }
        }
    }
    return out;
}

const std::vector<std::string> kS1 = {"R1", "R2", "H1", "H2"};

// The script of a reference protocol on R1: an IGRP route (process 7, distance 100) added through
// R2, moved to H1 by an update, given back R2 as a second hop, losing H1, and withdrawn. Each step
// records what the two halves passed each other during it.
struct Script {
    std::shared_ptr<DriverHooks> hooks = std::make_shared<DriverHooks>();
    std::vector<std::pair<long long, long long>> passed;  // (pushes, native calls) per step
    std::vector<int> rc;
};

constexpr int kIgrp = 3;  // IpC_Rte_Igrp; RouteProto::Igrp
constexpr int kAs = 7;
const char* const kRefPrefix = "192.168.50.0/24";

std::shared_ptr<Script> igrp_script() {
    auto s = std::make_shared<Script>();
    // The steps hold the script by plain pointer: it outlives the run, and a shared one would be a
    // cycle through its own hooks.
    Script* const raw = s.get();
    const auto step = [raw](double at, std::function<int(long long)> f) {
        raw->hooks->steps.push_back({at, [s = raw, f](long long node) {
                                       const long long p0 = netlab_ipb_push_calls();
                                       const long long n0 = netlab_ipb_native_calls();
                                       s->rc.push_back(f(node));
                                       s->passed.emplace_back(netlab_ipb_push_calls() - p0,
                                                              netlab_ipb_native_calls() - n0);
                                   }});
    };
    const unsigned int dest = v4("192.168.50.0");
    step(30.0, [=](long long n) { return ipb_probe_ref_add(n, dest, 24, v4("10.0.2.2"), 1, 5, kIgrp, kAs, 100); });
    step(35.0, [=](long long n) {
        return ipb_probe_ref_update(n, dest, 24, v4("10.0.2.2"), kIgrp, kAs, v4("10.0.1.2"), 0, 9);
    });
    step(40.0, [=](long long n) { return ipb_probe_ref_add(n, dest, 24, v4("10.0.2.2"), 1, 9, kIgrp, kAs, 100); });
    step(45.0, [=](long long n) { return ipb_probe_ref_entry_delete(n, dest, 24, v4("10.0.1.2"), kIgrp, kAs); });
    step(50.0, [=](long long n) { return ipb_probe_ref_route_delete(n, dest, 24, kIgrp, kAs); });
    return s;
}

}  // namespace

TEST_CASE("a node holding a client of the bridge gets module data whose route table mirrors ip::Fib",
          "[refport][ip_bridge]") {
    Topology t;
    build_s1(t);
    add_driver(t, "R1", std::make_shared<DriverHooks>());
    REQUIRE(t.run(sec(60)));

    void* iprmd = netlab::refport::ip_bridge_module_data(static_cast<long long>(t.node("R1").node));
    REQUIRE(iprmd != nullptr);
    // Only the client's node: R2 runs the same IP and RIP and holds no client.
    CHECK(netlab::refport::ip_bridge_module_data(static_cast<long long>(t.node("R2").node)) == nullptr);
    CHECK_FALSE(t.ip_data("R2")->fib.has_call_observer());

    const auto entries = t.ip_data("R1")->fib.entries();
    // RIP has converged: R1 holds R2's far network, learned by RIP.
    const netlab::ip::RouteEntry* rip = fib_entry(t.ip_data("R1"), "10.0.3.0/24");
    REQUIRE(rip != nullptr);
    CHECK(rip->proto == netlab::ip::RouteProto::Rip);
    CHECK(netlab_ipb_mirror_size(iprmd) == static_cast<int>(entries.size()));
    for (const netlab::ip::RouteEntry& e : entries) {
        INFO(e.prefix.to_string());
        const Mirrored m = mirror_of(iprmd, e.prefix);
        REQUIRE(m.present);
        CHECK(m.proto == static_cast<int>(e.proto));
        CHECK(m.source_id == (e.source_id & 0xFFFFFFFFLL));
        CHECK(m.admin == static_cast<int>(e.admin_distance));
        CHECK(m.hops == static_cast<int>(e.hops.size()));
        if (!e.hops.empty()) CHECK(m.first_hop == e.hops.front().addr.value());
    }
    // ip::Fib writes the six "Route Table.*" statistics; the mirror must not write them again.
    CHECK(netlab_ipb_mirror_stats_disabled(iprmd) == 1);
}

TEST_CASE("a reference protocol's route calls reach ip::Fib, and nothing comes back", "[refport][ip_bridge]") {
    Topology t;
    build_s1(t);
    auto script = igrp_script();
    // What ip::Fib holds for the reference's prefix after each step, read inside the next one.
    std::vector<std::string> seen;
    const auto look = [&t, &seen](long long) {
        const netlab::ip::RouteEntry* e = fib_entry(t.ip_data("R1"), kRefPrefix);
        std::string s = e == nullptr ? "absent" : std::format("proto={}/{} d={}", static_cast<int>(e->proto),
                                                                e->source_id, e->admin_distance);
        if (e != nullptr) {
            for (const netlab::ip::NextHop& h : e->hops)
                s += std::format(" {}@{}/{}", h.addr.to_string(), h.port.iface, h.metric);
        }
        seen.push_back(s);
    };
    for (double at : {32.0, 37.0, 42.0, 47.0, 52.0}) script->hooks->steps.push_back({at, look});
    add_driver(t, "R1", script->hooks);
    REQUIRE(t.run(sec(60)));

    REQUIRE(script->rc.size() == 5);
    for (int rc : script->rc) CHECK(rc == -1);  // OPC_COMPCODE_SUCCESS (include/opnet.h), the reference's own
    REQUIRE(seen.size() == 5);
    CHECK(seen[0] == "proto=3/7 d=100 10.0.2.2@1/5");
    CHECK(seen[1] == "proto=3/7 d=100 10.0.1.2@0/9");
    CHECK(seen[2] == "proto=3/7 d=100 10.0.1.2@0/9 10.0.2.2@1/9");
    CHECK(seen[3] == "proto=3/7 d=100 10.0.2.2@1/9");
    CHECK(seen[4] == "absent");
    // Each reference call made its native calls (two for the update that moved the hop: the new
    // hop's add, then the old one's delete) and no push back into the mirror.
    REQUIRE(script->passed.size() == 5);
    const std::vector<std::pair<long long, long long>> want = {{0, 1}, {0, 2}, {0, 1}, {0, 1}, {0, 1}};
    CHECK(script->passed == want);
    void* iprmd = netlab::refport::ip_bridge_module_data(static_cast<long long>(t.node("R1").node));
    REQUIRE(iprmd != nullptr);
    CHECK_FALSE(mirror_of(iprmd, *netlab::netaddr::Ipv4Prefix::parse(kRefPrefix)).present);
    CHECK(netlab_ipb_mirror_size(iprmd) == static_cast<int>(t.ip_data("R1")->fib.entries().size()));
}

TEST_CASE("a client of the bridge changes nothing this product's IP and RIP do", "[refport][ip_bridge]") {
    const auto run = [](bool client) {
        Topology t;
        build_s1(t);
        if (client) add_driver(t, "R1", std::make_shared<DriverHooks>());
        REQUIRE(t.run(sec(120)));
        // Everything but the mirror's own lines, which only a client's node has.
        std::string out;
        std::istringstream in(dump(t, kS1));
        for (std::string line; std::getline(in, line);) {
            if (!line.starts_with("  mirror")) out += line + "\n";
        }
        return out;
    };
    const std::string without = run(false);
    const std::string with = run(true);
    CHECK(with == without);
}

TEST_CASE("the bridge's tables and ip::Fib are the same at one thread and two, partitioned",
          "[refport][ip_bridge]") {
    const auto run = [](std::uint32_t partitions, std::uint32_t threads) {
        np::NetworkConfig cfg;
        cfg.seed = 20261223;
        cfg.partitions = partitions;
        cfg.threads = threads;
        Topology t{cfg};
        build_s1_split(t, 0, partitions > 1 ? 1 : 0);
        auto script = igrp_script();
        // A dump of the mirror and ip::Fib inside the event after every step.
        auto trace = std::make_shared<std::string>();
        Topology* tp = &t;
        for (double at : {32.0, 37.0, 42.0, 47.0, 52.0}) {
            script->hooks->steps.push_back({at, [tp, trace](long long) { *trace += dump(*tp, {"R1"}); }});
        }
        add_driver(t, "R1", script->hooks);
        REQUIRE(t.run(sec(90)));
        return *trace + dump(t, kS1);
    };
    const std::string one = run(1, 1);
    CHECK(one.find("ABSENT") == std::string::npos);
    CHECK(one.find("192.168.50.0/24") != std::string::npos);
    CHECK(run(2, 2) == one);
    CHECK(run(2, 1) == one);
}

// Clients in two partitions are refused before anything is built (src/ip_rte_bridge.cpp); the
// case aborts, so it runs from CMakeLists.txt, netlab_refport_refuses_ip_bridge_split.
TEST_CASE("the bridge with clients in two partitions is refused by name", "[.ip_bridge_split_abort]") {
    np::NetworkConfig cfg;
    cfg.partitions = 2;
    cfg.threads = 2;
    Topology t{cfg};
    build_s1_split(t, 0, 1);
    add_driver(t, "R1", std::make_shared<DriverHooks>());
    add_driver(t, "R2", std::make_shared<DriverHooks>());
    (void)t.run(sec(10));
    FAIL("clients of the bridge in two partitions ran");
}

// ---- The IP networks table ---------------------------------------------------------------------
//
// The bridge builds the reference's network-wide IP networks table before the run, for a network
// that holds a client model (src/ip_rte_bridge.cpp, networks_init). Five nodes:
//   R1  IF0 10.0.1.1/24 to H1, IF1 10.0.2.1/24 to R2, IF2 172.16.9.1/24 with no link (no output
//       stream: Unconnected in this product's table, not in the reference's), loopback
//       192.168.50.1/32, static routes to 10.9.0.0/16 and 40.1.2.3 "Class Based";
//   R2  IF0 10.0.2.2/24, IF1 10.0.3.1/24, node priority 5, so its begsim -- and phase 2 -- run first;
//   R3  IF0 10.0.3.2/24, IF1 150.10.4.1/24 with no link, IF2 10.0.7.1/24 Shutdown and IF3
//       10.0.8.1/24, both linked to H3;
//   H1  10.0.1.2/24; H3 10.0.7.2/24, 10.0.8.2/24.
namespace {

void build_nets(Topology& t, netlab::kernel::PartitionId p0, netlab::kernel::PartitionId p1) {
    netlab::ip::NodeIpConfig r1 = rip_router({"10.0.1.1/24", "10.0.2.1/24", "172.16.9.1/24"});
    r1.loopbacks.front().address = "192.168.50.1";
    r1.loopbacks.front().subnet_mask = "255.255.255.255";
    r1.static_routes = {{"10.9.0.0", "255.255.0.0", "10.0.2.2", 1}, {"40.1.2.3", "Class Based", "10.0.2.2", 1}};
    netlab::ip::NodeIpConfig r3 = rip_router({"10.0.3.2/24", "150.10.4.1/24", "10.0.7.1/24", "10.0.8.1/24"});
    r3.interfaces[2].status = "Shutdown";
    t.add("R1", r1, rip_cfg(3), p0);
    t.add("R2", rip_router({"10.0.2.2/24", "10.0.3.1/24"}), rip_cfg(2), p1);
    t.add("R3", r3, rip_cfg(4), p1);
    t.add_host("H1", plain_host({"10.0.1.2/24"}), p0);
    t.add_host("H3", plain_host({"10.0.7.2/24", "10.0.8.2/24"}), p1);
    const SimTime d = SimTime::from_ms(1);
    t.connect("R1", 1, "R2", 0, d);
    t.connect("R1", 0, "H1", 0, d);
    t.connect("R2", 1, "R3", 0, d);
    t.connect("R3", 2, "H3", 0, d);
    t.connect("R3", 3, "H3", 1, d);
    t.net().set_attr(t.node("R2").node, "priority", np::AttrValue{std::int64_t{5}});
}

using NetEntry = std::pair<unsigned int, long long>;  // network, the node that registered it

std::vector<NetEntry> networks_table() {
    std::vector<NetEntry> out;
    const int n = netlab_ipb_networks_table_size();
    for (int k = 0; k < n; ++k) {
        long long node = 0;
        const unsigned int net = netlab_ipb_networks_table_at(k, &node);
        out.emplace_back(net, node);
    }
    return out;
}

std::string text(const std::vector<NetEntry>& v) {
    std::string s;
    for (const auto& [n, node] : v) s += std::format("{}@{} ", netlab::netaddr::Ipv4Address{n}.to_string(), node);
    return s;
}

// What the reference registers, at the time it does: each IP module's interface networks, in the
// order this product's IP reached the end of its phase 2 (ip_bridge_ready_log), then its static
// routes' destinations; the first registration of a network wins (ip_dispatch.pr.c:5449-5450);
// then nato_table_build_complete appends, in table order, the classful network of every entry
// that is not one, unless present, under that entry's node (nato.ex.c, build_complete).
std::vector<NetEntry> registered_by_phase_2(Topology& t, const std::map<long long, std::vector<unsigned int>>& statics) {
    std::vector<NetEntry> out;
    const auto add = [&out](unsigned int n, long long node) {
        for (const auto& e : out)
            if (e.first == n) return;
        out.emplace_back(n, node);
    };
    for (const netlab::refport::IpBridgeReady& r : netlab::refport::ip_bridge_ready_log()) {
        for (unsigned int n : r.networks) add(n, r.node);
        if (auto it = statics.find(r.node); it != statics.end())
            for (unsigned int n : it->second) add(n, r.node);
    }
    for (std::size_t j = 0; j < out.size(); ++j) {
        const netlab::netaddr::Ipv4Address a{out[j].first};
        const unsigned int c = netlab::netaddr::Ipv4Prefix{a, a.classful_prefix_length()}.network().value();
        if (c != out[j].first) add(c, out[j].second);
    }
    (void)t;
    return out;
}

}  // namespace

// Under the reference's order of one instant, the kernel's since finding K72 closed, in one
// partition, this product's IP runs its phase 2 in the order the reference's ip_dispatch runs its
// own: the table the bridge built before the run, from configuration, must be what registering at
// each phase 2 gives.
TEST_CASE("the networks table built before the run is what each phase 2 registers, in the order phase 2 runs",
          "[refport][ip_bridge]") {
    Topology t;
    build_nets(t, 0, 0);
    add_driver(t, "R1", std::make_shared<DriverHooks>());
    REQUIRE(t.run(sec(1)));
    std::vector<long long> ran;
    for (const auto& r : netlab::refport::ip_bridge_ready_log()) ran.push_back(r.node);
    const auto id = [&t](const char* n) { return static_cast<long long>(t.node(n).node); };
    // R2 by its node priority, then the rest by object id.
    CHECK(ran == std::vector<long long>{id("R2"), id("R1"), id("R3"), id("H1"), id("H3")});
    const std::map<long long, std::vector<unsigned int>> statics{{id("R1"), {v4("10.9.0.0"), v4("40.0.0.0")}}};
    const auto expected = registered_by_phase_2(t, statics);
    const auto built = networks_table();
    INFO("built    " << text(built));
    INFO("expected " << text(expected));
    CHECK(built == expected);
}

TEST_CASE("the networks table holds the reference's networks in the reference's order, at one thread and two, "
          "partitioned",
          "[refport][ip_bridge]") {
    const auto run = [](std::uint32_t partitions, std::uint32_t threads) {
        np::NetworkConfig cfg;
        cfg.seed = 20261224;
        cfg.partitions = partitions;
        cfg.threads = threads;
        Topology t{cfg};
        build_nets(t, 0, partitions > 1 ? 1 : 0);
        add_driver(t, "R1", std::make_shared<DriverHooks>());
        REQUIRE(t.run(sec(1)));
        std::vector<std::pair<std::string, std::string>> out;  // network, node name
        std::map<long long, std::string> names;
        for (const char* n : {"R1", "R2", "R3", "H1", "H3"}) names[static_cast<long long>(t.node(n).node)] = n;
        for (const auto& [net, node] : networks_table())
            out.emplace_back(netlab::netaddr::Ipv4Address{net}.to_string(), names[node]);
        return out;
    };
    const auto one = run(1, 1);
    // R2's networks first (its node priority); R1's 172.16.9.0 and R3's 150.10.4.0 absent (no
    // output stream, ip_dispatch.pr.c:1585-1592); R3's Shutdown 10.0.7.0 present (it has a
    // stream); R1's loopback and static destinations after its interfaces; then the classful
    // networks of the subnetted ones.
    CHECK(one == std::vector<std::pair<std::string, std::string>>{{"10.0.2.0", "R2"},
                                                                  {"10.0.3.0", "R2"},
                                                                  {"10.0.1.0", "R1"},
                                                                  {"192.168.50.1", "R1"},
                                                                  {"10.9.0.0", "R1"},
                                                                  {"40.0.0.0", "R1"},
                                                                  {"10.0.7.0", "R3"},
                                                                  {"10.0.8.0", "R3"},
                                                                  {"10.0.0.0", "R2"},
                                                                  {"192.168.50.0", "R1"}});
    // igrp's lookup (igrp.pr.c:1140) answers the index.
    CHECK(ipb_probe_network_convert(v4("10.0.7.0")) == 6);
    CHECK(run(2, 2) == one);
    CHECK(run(2, 1) == one);
}

// ---- The address table -----------------------------------------------------------------------
//
// The bridge builds the reference's network-wide address table `ip_table` before the run, beside
// the networks table (src/ip_rte_bridge.cpp, "The address table, before the run"; finding K106):
// every numbered interface's address that the reference's interface table holds, under its node,
// IP modules in begsim order and interfaces in table order (ip/ip_dispatch.pr.c:2177-2181). The
// virtual addresses of HSRP, which precede them, are tested with the models (tests/test_rrp_models.cpp).

namespace {

using AddrEntry = std::pair<std::string, std::string>;  // address, node name

struct AddressRun {
    std::vector<AddrEntry> table;
    std::vector<std::string> lookups;  // "<address> <node name or Unknown> <objid is the node's>"
    int size_at_start = -1;
};

AddressRun run_addresses(std::uint32_t partitions, std::uint32_t threads) {
    np::NetworkConfig cfg;
    cfg.seed = 20261230;
    cfg.partitions = partitions;
    cfg.threads = threads;
    Topology t{cfg};
    build_nets(t, 0, partitions > 1 ? partitions - 1 : 0);
    auto hooks = std::make_shared<DriverHooks>();
    AddressRun out;
    std::map<long long, std::string> names;
    // Every address of the network, the two the reference's table leaves out (R1's IF2 and R3's
    // IF1: no output stream), and one nobody holds -- each looked up from R1 during the run, by the
    // reference's own procedures (ip/ip_support.ex.c:754, :82).
    const std::vector<std::string> asked = {"10.0.2.2",  "10.0.3.1", "10.0.1.1",  "10.0.2.1",   "192.168.50.1",
                                            "10.0.3.2",  "10.0.7.1", "10.0.8.1",  "10.0.1.2",   "10.0.7.2",
                                            "10.0.8.2",  "172.16.9.1", "150.10.4.1", "10.0.99.99"};
    hooks->steps.push_back({1.0, [&out, &names, asked](long long) {
                                out.size_at_start = netlab_ipb_address_table_size();
                                for (const std::string& a : asked) {
                                    long long objid = 0;
                                    char name[256] = {};
                                    ipb_probe_lookup(v4(a), 1, &objid, name);
                                    const auto it = names.find(objid);
                                    const bool same = objid == kInvalidObjid
                                                          ? std::string(name) == "Unknown"
                                                          : it != names.end() && it->second == name;
                                    out.lookups.push_back(a + " " + name + (same ? "" : " MISMATCH"));
                                }
                            }});
    add_driver(t, "R1", hooks);
    for (const char* n : {"R1", "R2", "R3", "H1", "H3"}) names[static_cast<long long>(t.node(n).node)] = n;
    REQUIRE(t.run(sec(2)));
    const int n = netlab_ipb_address_table_size();
    for (int k = 0; k < n; ++k) {
        long long node = 0;
        const unsigned int a = netlab_ipb_address_table_at(k, &node, nullptr);
        out.table.emplace_back(netlab::netaddr::Ipv4Address{a}.to_string(), names[node]);
    }
    return out;
}

}  // namespace

TEST_CASE("the address table holds every interface address the reference's would, under its node, in the "
          "reference's order, and the reference's lookups answer from it",
          "[refport][ip_bridge]") {
    const AddressRun one = run_addresses(1, 1);
    // R2 first (its node priority), then R1, R3, H1, H3 by object id; R1's 172.16.9.1 and R3's
    // 150.10.4.1 absent (no output stream, ip_dispatch.pr.c:1585-1592), R3's Shutdown 10.0.7.1
    // present (it has a stream), R1's loopback after its interfaces.
    CHECK(one.table == std::vector<AddrEntry>{{"10.0.2.2", "R2"},
                                              {"10.0.3.1", "R2"},
                                              {"10.0.1.1", "R1"},
                                              {"10.0.2.1", "R1"},
                                              {"192.168.50.1", "R1"},
                                              {"10.0.3.2", "R3"},
                                              {"10.0.7.1", "R3"},
                                              {"10.0.8.1", "R3"},
                                              {"10.0.1.2", "H1"},
                                              {"10.0.7.2", "H3"},
                                              {"10.0.8.2", "H3"}});
    // Complete before the run and the same during it: no reader grew it.
    CHECK(one.size_at_start == 11);
    // The node's object id and its name, or OPC_OBJID_INVALID and "Unknown" (ip_support.ex.c:95).
    CHECK(one.lookups == std::vector<std::string>{"10.0.2.2 R2",   "10.0.3.1 R2",      "10.0.1.1 R1",
                                                  "10.0.2.1 R1",   "192.168.50.1 R1",  "10.0.3.2 R3",
                                                  "10.0.7.1 R3",   "10.0.8.1 R3",      "10.0.1.2 H1",
                                                  "10.0.7.2 H3",   "10.0.8.2 H3",      "172.16.9.1 Unknown",
                                                  "150.10.4.1 Unknown", "10.0.99.99 Unknown"});
    const std::vector<std::pair<std::uint32_t, std::uint32_t>> splits{{2, 2}, {2, 1}, {4, 4}};
    for (const auto& [partitions, threads] : splits) {
        const AddressRun other = run_addresses(partitions, threads);
        INFO("partitions " << partitions << " threads " << threads);
        CHECK(other.table == one.table);
        CHECK(other.lookups == one.lookups);
        CHECK(other.size_at_start == one.size_at_start);
    }
}

// The reference's interface table leaves out a physical interface with no output stream
// (ip_dispatch.pr.c:1585-1592); this product's keeps it as Unconnected. The mirror holds the
// reference's view, and indices map across (src/ip_rte_bridge.cpp, IndexMap).
TEST_CASE("the mirrored interface table leaves out what the reference's would, and indices map across",
          "[refport][ip_bridge]") {
    Topology t;
    build_nets(t, 0, 0);
    auto hooks = std::make_shared<DriverHooks>();
    std::vector<int> rc;
    // R3's IF1 has no output stream: this product's index 1, absent from the reference's table,
    // where IF2 is index 1, IF3 index 2 and the loopback index 3. A reference route out of
    // reference index 2 reaches ip::Fib out of this product's 3.
    hooks->steps.push_back({30.0, [&rc](long long n) {
                                rc.push_back(ipb_probe_ref_add(n, v4("192.168.60.0"), 24, v4("10.0.8.2"), 2, 5,
                                                               kIgrp, kAs, 100));
                            }});
    add_driver(t, "R3", hooks);
    REQUIRE(t.run(sec(40)));
    const netlab::ip::ModuleData* md = t.ip_data("R3");
    REQUIRE(md != nullptr);
    REQUIRE(md->ifaces.size() == 5);
    CHECK(md->ifaces.at(1).status == netlab::ip::IfaceStatus::Unconnected);
    CHECK(md->ifaces.at(2).status == netlab::ip::IfaceStatus::Shutdown);
    void* iprmd = netlab::refport::ip_bridge_module_data(static_cast<long long>(t.node("R3").node));
    REQUIRE(iprmd != nullptr);
    CHECK(ipb_probe_num_interfaces(iprmd) == 4);
    REQUIRE(rc == std::vector<int>{-1});  // OPC_COMPCODE_SUCCESS
    const auto* e = fib_entry(md, "192.168.60.0/24");
    REQUIRE(e != nullptr);
    CHECK(e->hops.front().port.iface == 3);
    CHECK(ipb_probe_mirror_iface(iprmd, v4("192.168.60.0"), 24) == 2);
    // This product's connected route on IF3 is mirrored out of the reference's 2.
    CHECK(ipb_probe_mirror_iface(iprmd, v4("10.0.8.0"), 24) == 2);
    // And this product's connected route on IF0 (index 0 on both sides) is mirrored out of 0.
    CHECK(ipb_probe_mirror_iface(iprmd, v4("10.0.3.0"), 24) == 0);
}

// ip_dispatch's first loopback is the first loopback with an address, past one before it that has
// none (ip_dispatch.pr.c:8542-8558); a row with no address has the mask 255.255.255.255
// (:1816-1822). R1: IF0 10.0.1.1/24 to H1, IF1 "No IP Address" to H2, loopback 0 "No IP Address",
// loopback 1 192.168.51.1/32 -- the reference's indices 0 to 3.
TEST_CASE("the mirror's first loopback is the first with an address, and a row without one has mask 255.255.255.255",
          "[refport][ip_bridge]") {
    Topology t;
    netlab::ip::NodeIpConfig r1 = rip_router({"10.0.1.1/24", "10.0.2.1/24"});
    r1.interfaces[1].address = "No IP Address";
    r1.loopbacks.front().address = "No IP Address";
    netlab::ip::IfaceConfig lo1 = r1.loopbacks.front();
    lo1.name = "Loopback1";
    lo1.address = "192.168.51.1";
    lo1.subnet_mask = "255.255.255.255";
    r1.loopbacks.push_back(lo1);
    t.add("R1", r1, rip_cfg(2), 0);
    t.add_host("H1", plain_host({"10.0.1.2/24"}), 0);
    t.add_host("H2", plain_host({"10.0.2.2/24"}), 0);
    const SimTime d = SimTime::from_ms(1);
    t.connect("R1", 0, "H1", 0, d);
    t.connect("R1", 1, "H2", 0, d);
    add_driver(t, "R1", std::make_shared<DriverHooks>());
    REQUIRE(t.run(sec(5)));
    const netlab::ip::ModuleData* md = t.ip_data("R1");
    REQUIRE(md != nullptr);
    REQUIRE(md->ifaces.size() == 4);
    void* iprmd = netlab::refport::ip_bridge_module_data(static_cast<long long>(t.node("R1").node));
    REQUIRE(iprmd != nullptr);
    REQUIRE(ipb_probe_num_interfaces(iprmd) == 4);
    CHECK(ipb_probe_first_loopback(iprmd) == 3);
    CHECK(ipb_probe_iface_mask(iprmd, 0) == v4("255.255.255.0"));
    CHECK(ipb_probe_iface_mask(iprmd, 1) == v4("255.255.255.255"));
    CHECK(ipb_probe_iface_mask(iprmd, 2) == v4("255.255.255.255"));
    CHECK(ipb_probe_iface_mask(iprmd, 3) == v4("255.255.255.255"));
}
