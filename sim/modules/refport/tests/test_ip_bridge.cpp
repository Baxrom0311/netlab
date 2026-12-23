// The bridge between this product's IP and the reference's IP support layer (src/ip_rte_bridge.c,
// sim/docs/node-models.md "The IP support layer"). PROVENANCE: ours.
#include <catch2/catch_test_macros.hpp>

#include <format>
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

// ip/ip_support.ex.c answers from the network-wide NATO table `ip_table_handle`, which the
// reference's ip_dispatch builds and this product's IP does not. The reference's lookup hands the
// handle to nato.ex.c with no check, so with no table it reads through a null pointer; the retired
// stand-ins answered "absent", and so must the wrappers that replaced them.
TEST_CASE("with no address table, a node lookup by address answers absent, as the reference does for an absent address",
          "[refport][ip_bridge]") {
    ipb_probe_table_remove();
    long long objid = 0;
    char name[256] = {};
    ipb_probe_lookup(kAddr, 1, &objid, name);
    CHECK(objid == kInvalidObjid);
    CHECK(std::string(name) == "Unknown");  // ip_support.ex.c:95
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
    netlab::refport::ip_bridge_install();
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
