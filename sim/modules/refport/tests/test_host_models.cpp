// dhcp_mgr and server_mgr, the reference's host-side managers, compiled into this product and run
// through its kernel (src/refport_host_models.cpp).
//
// PROVENANCE: ours. Nothing here is copied from the reference. What each case asserts is what the
// reference's file says must hold, and the line numbers name where in OUR copy (ref/src/<model>,
// four lines on from the installation's own numbering).
//
// Both are configuration-shaped in every device of the library: the .pr.m's defaults, which no
// device overrides, make dhcp_mgr spawn nothing and server_mgr run its `Simple` mode, in which the
// module's CPU is the oms_simple_cpu child (tests/test_oms_resource.cpp runs that child's
// arithmetic). The cases run each model alone on a node and read back what it did.
#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "netlab/process/kp.hpp"
#include "netlab/process/module.hpp"
#include "netlab/refport/ref_process.hpp"

using namespace netlab;
using namespace netlab::process;

namespace {

// Sends the module under test one remote interrupt per planned time, as another module of the
// node would.
std::vector<double> g_kicks;
ObjId g_target = kInvalidObjId;

class Kicker final : public Process {
public:
    const FsmDef& fsm() const override {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "test_host_kicker";
            d.initial = "init";
            d.states = {{"init", true, "init", "", "schedule the kicks"}, {"idle", false, "", "", ""}};
            d.transitions = {{"init", "idle", "", "", "tr_0"}, {"idle", "idle", "", "", "tr_1"}};
            d.intrpts.begsim = true;
            return d;
        }();
        return def;
    }
    void bind(Binder& b) override { b.exec("init", &Kicker::init); }

private:
    void init() {
        for (std::size_t i = 0; i < g_kicks.size(); ++i)
            (void)kp::op_intrpt_schedule_remote(g_kicks[i], 100 + static_cast<int>(i), g_target);
    }
};

struct Run {
    std::string state;
    std::uint64_t invocations = 0;
    std::size_t live = 0;  // live processes in the module under test, the root included
    std::vector<std::string> errors;
    std::vector<std::string> driver_errors;
    std::vector<ProcessRegistry::Entry> registry;  // of the node, sorted by handle
    ObjId module = kInvalidObjId;
};

struct Plan {
    const char* model = "";
    double seconds = 10.0;
    std::vector<double> kicks{};
    std::uint32_t partitions = 1;
    std::uint32_t threads = 1;
    int nodes = 1;  // one module under test per node, node i in partition i % partitions
    std::function<void(Network&, ObjId module)> setup{};
};

Run run(const Plan& plan) {
    Run r;
    g_kicks = plan.kicks;
    Network net({.seed = 1, .partitions = plan.partitions, .threads = plan.threads});
    REQUIRE(refport::register_ref_models(net.models()).has_value());
    REQUIRE(net.models()
                .add("test_host_kicker", [] { return std::unique_ptr<Process>(std::make_unique<Kicker>()); })
                .has_value());
    std::vector<ObjId> nodes, modules;
    for (int i = 0; i < plan.nodes; ++i) {
        const ObjId n = *net.add_node("host_" + std::to_string(i), static_cast<std::uint32_t>(i) % plan.partitions);
        ModuleAttrs a;
        a.process_model = plan.model;
        const auto added = net.add_module(n, "proc", ModuleKind::Processor, a);
        INFO("add_module: " << (added ? 0 : static_cast<int>(added.error())));
        REQUIRE(added.has_value());
        const ObjId m = *added;
        if (plan.setup) plan.setup(net, m);
        nodes.push_back(n);
        modules.push_back(m);
    }
    r.module = modules[0];
    g_target = r.module;
    if (!plan.kicks.empty()) {
        ModuleAttrs a;
        a.process_model = "test_host_kicker";
        REQUIRE(net.add_module(nodes[0], "kicker", ModuleKind::Processor, a).has_value());
    }
    ProcessorModule* m = net.module(r.module);
    REQUIRE(m != nullptr);
    Process* p = m->process(m->root());
    REQUIRE(p != nullptr);
    auto* rp = dynamic_cast<refport::RefProcess*>(p);
    REQUIRE(rp != nullptr);
    (void)net.run_until(SimTime::from_seconds(plan.seconds));
    r.state = std::string(p->engine().state_name());
    r.invocations = p->engine().invocations();
    r.live = m->live_processes();
    r.driver_errors = rp->driver_errors();
    for (const auto& e : net.errors()) r.errors.push_back(e.message);
    for (ObjId n : nodes)
        for (auto& e : net.registry().entries_of(n)) r.registry.push_back(std::move(e));
    g_target = kInvalidObjId;
    return r;
}

std::string joined(const std::vector<std::string>& v) {
    std::string s;
    for (const auto& x : v) s += x + " | ";
    return s;
}

// One of dhcp_mgr's two parameter compounds, one row, with its `Status` as given.
void dhcp_status(Network& net, ObjId mod, const char* compound, std::int64_t on) {
    const ObjId c = *net.add_compound(mod, compound);
    const ObjId row = *net.add_row(c);
    net.set_attr(row, "Status", AttrValue{on});
}

const ProcessRegistry::Entry* entry_of(const Run& r, ObjId module, std::string_view name) {
    for (const auto& e : r.registry)
        if (e.module == module && e.name == name) return &e;
    return nullptr;
}

}  // namespace

// ---- dhcp_mgr -----------------------------------------------------------------------------------

TEST_CASE("dhcp_mgr with both statuses off, every library device's default, spawns nothing and idles",
          "[refport][host][dhcp_mgr]") {
    // dhcp_mgr.pr.c:201-205: neither client nor server, so Spawn() (:84) does nothing; Idle
    // (:219) absorbs every interrupt through its default transition (:230).
    const Run r = run({.model = "dhcp_mgr", .kicks = {1.0, 2.0}});
    INFO(joined(r.errors));
    CHECK(r.errors.empty());
    CHECK(r.driver_errors.empty());
    CHECK(r.state == "Idle");
    CHECK(r.invocations == 3);  // begsim, and the two kicks
    CHECK(r.live == 1);         // the manager alone
    CHECK(r.registry.empty());  // it registers nothing
}

TEST_CASE("dhcp_mgr with both statuses on refuses to be both and spawns nothing", "[refport][host][dhcp_mgr]") {
    // dhcp_mgr.pr.c:191-197: "the user has mistakenly configured the node to act as both client
    // and server", and spawn_child is cleared.
    const Run r = run({.model = "dhcp_mgr", .setup = [](Network& net, ObjId mod) {
                           dhcp_status(net, mod, "DHCPv6 Client Parameters", 1);
                           dhcp_status(net, mod, "DHCPv6 Server Parameters", 1);
                       }});
    INFO(joined(r.errors));
    CHECK(r.errors.empty());
    CHECK(r.state == "Idle");
    CHECK(r.live == 1);
}

// dhcp_mgr.pr.c:84-97: the client when its status is on, else the server. Neither model is in this
// product's registry, and op_pro_create refuses a model it does not hold in that model's name
// (src/opnet_c_shim.cpp), so each of these aborts: netlab_refport_refuses_dhcp_client and
// netlab_refport_refuses_dhcp_server require the abort to name the child.
TEST_CASE("dhcp_mgr with the client's status on creates dhcp_client", "[.dhcp_client_abort]") {
    (void)run({.model = "dhcp_mgr", .setup = [](Network& net, ObjId mod) {
                   dhcp_status(net, mod, "DHCPv6 Client Parameters", 1);
               }});
    FAIL("dhcp_mgr ran with its client's status on");
}

TEST_CASE("dhcp_mgr with the server's status on creates dhcp_server", "[.dhcp_server_abort]") {
    (void)run({.model = "dhcp_mgr", .setup = [](Network& net, ObjId mod) {
                   dhcp_status(net, mod, "DHCPv6 Server Parameters", 1);
               }});
    FAIL("dhcp_mgr ran with its server's status on");
}

TEST_CASE("dhcp_mgr runs the same in every partitioning and at every thread count", "[refport][host][dhcp_mgr][determinism]") {
    for (std::uint32_t parts : {1u, 2u, 4u})
        for (std::uint32_t threads : {1u, 4u}) {
            INFO(parts << " partitions, " << threads << " threads");
            const Run r = run({.model = "dhcp_mgr", .partitions = parts, .threads = threads, .nodes = 4});
            CHECK(r.errors.empty());
            CHECK(r.state == "Idle");
            CHECK(r.invocations == 1);
            CHECK(r.registry.empty());
        }
}

// ---- server_mgr ---------------------------------------------------------------------------------

TEST_CASE("server_mgr in Simple mode creates its CPU and publishes itself as the manager",
          "[refport][host][server_mgr]") {
    const Run r = run({.model = "server_mgr"});
    INFO(joined(r.errors));
    CHECK(r.errors.empty());
    CHECK(r.driver_errors.empty());
    // server_config (:2809) at begsim, then REGISTERED -- its own self interrupt of :2842 -- into
    // register (:2762), which has no way out.
    CHECK(r.invocations == 2);
    CHECK(r.state == "register");
    // The oms_simple_cpu child (:2837-2838) is the module's CPU, alive beside the manager.
    CHECK(r.live == 2);
    // register publishes "server process function" = "manager" (:289-291) under the process
    // model's name (:320-332). The child publishes the CPU as protocol "resource" under the same
    // name: oms_simple_cpu names itself by its MODULE's `process model` attribute
    // (ref/src/oms_simple_cpu.pr.c:125), and its module is server_mgr's.
    const auto* mgr = entry_of(r, r.module, "server_mgr");
    REQUIRE(mgr != nullptr);
    const auto f = mgr->attrs.find("server process function");
    REQUIRE(f != mgr->attrs.end());
    CHECK(f->second == AttrValue{std::string("manager")});
    bool cpu = false;
    std::string seen;
    for (const auto& e : r.registry) {
        seen += e.name + " {";
        for (const auto& [k, v] : e.attrs) seen += k + " ";
        seen += "} ";
    }
    INFO("registry: " << seen);
    for (const auto& e : r.registry)
        if (e.module == r.module && e.name == "server_mgr" && e.attrs.count("protocol")) {
            const auto p = e.attrs.find("protocol");
            cpu = p != e.attrs.end() && p->second == AttrValue{std::string("resource")};
        }
    CHECK(cpu);
}

TEST_CASE("server_mgr has no way out of register: a later interrupt stops it by the state's name",
          "[refport][host][server_mgr]") {
    // :2803 is FSM_TRANSIT_MISSING ("register").
    const Run r = run({.model = "server_mgr", .kicks = {1.0}});
    CHECK(r.invocations == 3);
    bool named = false;
    for (const auto& e : r.errors)
        if (e.find("register") != std::string::npos) named = true;
    INFO(joined(r.errors));
    CHECK(named);
}

// :423-433: ServerC_Mode_Mainframe (2, include/server_data.h) creates mframe_base, which is not in
// the registry: netlab_refport_refuses_server_mgr_mainframe requires the abort to name it.
TEST_CASE("server_mgr in Mainframe mode creates the mainframe", "[.server_mgr_mainframe_abort]") {
    (void)run({.model = "server_mgr", .setup = [](Network& net, ObjId mod) {
                   net.set_attr(mod, "Compatibility Mode", AttrValue{std::int64_t{2}});
               }});
    FAIL("server_mgr ran in Mainframe mode");
}

TEST_CASE("server_mgr runs the same at every thread count", "[refport][host][server_mgr][determinism]") {
    // Its oms_simple_cpu child keeps network-wide state (ref_network_wide_models.inc), so
    // server_mgr in two partitions is refused ([.server_mgr_two_abort]); one partition, any threads.
    std::optional<std::vector<ProcessRegistry::Entry>> first;
    for (std::uint32_t threads : {1u, 2u, 4u}) {
        INFO(threads << " threads");
        const Run r = run({.model = "server_mgr", .threads = threads, .nodes = 3});
        CHECK(r.errors.empty());
        CHECK(r.state == "register");
        REQUIRE(r.registry.size() == 6);  // a manager and a CPU on each of the three nodes
        if (!first) {
            first = r.registry;
            continue;
        }
        for (std::size_t i = 0; i < r.registry.size(); ++i) {
            CHECK(r.registry[i].name == (*first)[i].name);
            CHECK(r.registry[i].module == (*first)[i].module);
            CHECK(r.registry[i].attrs == (*first)[i].attrs);
        }
    }
}

TEST_CASE("server_mgr in each of two partitions is refused by the model's name", "[.server_mgr_two_abort]") {
    (void)run({.model = "server_mgr", .partitions = 2, .threads = 2, .nodes = 2});
    FAIL("a server_mgr ran in each of two partitions");
}
