// The reference's own server manager and DHCP manager: servers/server_mgr.pr.c and
// dhcp/dhcp_mgr.pr.c, both SHIPPED as C and copied verbatim, with their support packages
// (servers/server_support.ex.c, servers/server_log_support.ex.c, dhcp/dhcp_pk_support.ex.c,
// utilities/oms/oms_tps_ia_support.ex.c), driven through the kernel.
//
// PROVENANCE: ours. Nothing here is copied from the reference. What the cases assert is what the
// reference's files say, and the line numbers (our copies') name where.
//
// WHAT server_mgr DOES IN ITS DEFAULT MODE, `Compatibility Mode` = Simple CPU (0, server_data.h:89):
//   * its initial state is the SECOND, `server_config` (`*init_block_ptr = 2`, :2979), entered at
//     begsim: it initialises the server and logging packages, creates and invokes an
//     `oms_simple_cpu` child -- "This module acts as the simple cpu (always)" -- and schedules
//     itself a self interrupt at the same time (:2809-2842);
//   * on that interrupt (REGISTERED, :38) it goes to `register`, which registers the process
//     under its module's `process model` (server_mgr_sv_init, :309-338), reads `Compatibility
//     Mode` and parses nothing more in this mode (server_mgr_specs_parse), publishes "server
//     process function" = "manager" (server_mgr_register, :281-304) and spawns nothing more
//     (server_mgr_process_spawn, :342-441);
//   * `register` has no way out (FSM_TRANSIT_MISSING, :2803).
// The child is a CPU like any other: oms_simple_cpu creates the "CPU" resource on the node and
// registers it (oms_simple_cpu.pr.c), so a job submitted to it completes after its size.
// The Detailed Server and Mainframe modes' children are not ported and are refused by name.
//
// WHAT dhcp_mgr DOES: the forced `Init` reads the `Status` of `DHCPv6 Client Parameters` and
// `DHCPv6 Server Parameters` (:177-186) and spawns a child only when exactly one is enabled
// (:188-204, Spawn() at :80-110 on the transition, :213); `Idle` takes every interrupt back to
// itself (:230). With both disabled, the declared default, it spawns nothing; the two children
// are not ported and their creation is refused by name.
#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "netlab/process/kp.hpp"
#include "netlab/process/module.hpp"
#include "netlab/refport/ref_process.hpp"

extern "C" {
#include "opnet.h"
}

// ref/include/oms_resource_defs.h cannot be included from C++ (test_oms_resource.cpp says why).
extern "C" {
void* Oms_Resource_Handle_Get(Objid node_id, Objid module_id, const char* resource_type);
void* Oms_Resource_Job_Insert(void* rsrc_hndl, Prohandle calling_proc, void* job_data, double job_size);
}

using namespace netlab;
using namespace netlab::process;
namespace oms = netlab::process::oms;

namespace {

constexpr int kJobComplete = 23;  // OMSC_JOB_COMPLETE, oms_resource_defs.h:32

// What a probe on the server's node saw. Keyed by the probe's module, so that several servers in
// one network (the determinism case) do not share a record.
struct Seen {
    int managers = 0;                 // records with "server process function" = "manager"
    ObjId manager_module = kInvalidObjId;
    std::string manager_name;         // the record's "process name"
    int resources = 0;                // records with "protocol" = "resource"
    bool cpu_found = false;           // Oms_Resource_Handle_Get answered
    double completed_at = -1.0;       // when the 3 s job came back
    int broken = 0;
};
std::map<std::uint64_t, Seen>& seen() {
    static std::map<std::uint64_t, Seen> s;
    return s;
}

// A process beside the server's `CPU` module. At 1 s it reads the node's process registry and
// submits one job of `kJob` seconds to the node's CPU; it records when the job completes. No
// Catch2 macro in a handler: a partitioned run executes it on a worker thread.
constexpr double kJob = 3.0;
class Probe final : public Process {
public:
    const FsmDef& fsm() const override {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "test_server_probe";
            d.initial = "init";
            d.states = {{"init", true, "init", "", "wake at 1 s"}, {"wait", false, "", "act", "read, submit, record"}};
            d.transitions = {{"init", "wait", "default", "", "tr_0"}, {"wait", "wait", "default", "", "tr_1"}};
            d.intrpts.begsim = true;
            return d;
        }();
        return def;
    }
    void bind(Binder& b) override {
        b.exec("init", &Probe::init);
        b.exec("act", &Probe::act);
    }

private:
    void init() {
        self_ = static_cast<std::uint64_t>(op_id_self());
        op_intrpt_schedule_self(1.0, 0);
    }
    void act() {
        Seen& s = seen()[self_];
        const int type = op_intrpt_type();
        if (type == OPC_INTRPT_SELF) {
            const ObjId module = *kp::op_id_self();
            const ObjId node = *kp::op_id_parent(module);
            auto mgr = oms::oms_pr_process_discover(
                node, "", {{"server process function", AttrValue{std::string("manager")}}});
            if (!mgr) {
                ++s.broken;
                return;
            }
            s.managers = static_cast<int>(mgr->size());
            if (!mgr->empty()) {
                if (auto m = oms::oms_pr_attr_get(mgr->front(), "module objid")) {
                    if (const auto* o = std::get_if<ObjId>(&*m)) s.manager_module = *o;
                    else if (const auto* i = std::get_if<std::int64_t>(&*m)) s.manager_module = static_cast<ObjId>(*i);
                }
                if (auto n = oms::oms_pr_attr_get(mgr->front(), "process name"))
                    if (const auto* t = std::get_if<std::string>(&*n)) s.manager_name = *t;
            }
            auto res = oms::oms_pr_process_discover(node, "", {{"protocol", AttrValue{std::string("resource")}}});
            s.resources = res ? static_cast<int>(res->size()) : -1;
            void* cpu = Oms_Resource_Handle_Get(op_topo_parent(op_id_self()), op_id_self(), "CPU");
            s.cpu_found = cpu != nullptr;
            if (cpu != nullptr)
                (void)Oms_Resource_Job_Insert(cpu, op_pro_self(), reinterpret_cast<void*>(std::intptr_t{1}), kJob);
        } else if (type == OPC_INTRPT_PROCESS && op_intrpt_code() == kJobComplete) {
            s.completed_at = op_sim_time();
            Ici* ici = op_intrpt_ici();
            void* id = nullptr;
            if (ici == nullptr || op_ici_attr_get(ici, "job id", &id) != OPC_COMPCODE_SUCCESS) {
                ++s.broken;
                return;
            }
            op_prg_mem_free(id);
            op_ici_destroy(ici);
        }
    }
    std::uint64_t self_ = 0;
};

void prepare(Network& net) {
    REQUIRE(refport::register_ref_models(net.models()).has_value());
    REQUIRE(refport::register_ref_formats(net.formats()).has_value());
    REQUIRE(net.models()
                .add("test_server_probe", [] { return std::unique_ptr<Process>(std::make_unique<Probe>()); })
                .has_value());
}

struct Server {
    ObjId cpu = kInvalidObjId;
    ObjId dhcp = kInvalidObjId;
    ObjId probe = kInvalidObjId;
};

// A host as the library's servers and workstations hold these two: a `CPU` module running
// server_mgr and a `dhcp` module running dhcp_mgr, each with NO attributes of its own -- as a
// module built from a device document has none -- so that what they run with is what the models'
// declarers build from the .pr.m (ref_prm_defaults.inc). `mode` is written only when >= 0.
Server add_server(Network& net, const std::string& name, kernel::PartitionId partition = 0, std::int64_t mode = -1,
                  bool probe = true) {
    const ObjId node = *net.add_node(name, partition);
    ModuleAttrs a;
    a.process_model = "server_mgr";
    Server s;
    s.cpu = *net.add_module(node, "CPU", ModuleKind::Processor, a);
    if (mode >= 0) net.set_attr(s.cpu, "Compatibility Mode", AttrValue{mode});
    a.process_model = "dhcp_mgr";
    s.dhcp = *net.add_module(node, "dhcp", ModuleKind::Processor, a);
    if (probe) {
        a.process_model = "test_server_probe";
        s.probe = *net.add_module(node, "probe", ModuleKind::Processor, a);
        seen()[static_cast<std::uint64_t>(s.probe)] = Seen{};
    }
    return s;
}

// The `Status` of a DHCPv6 compound's one row, written before the run so that the declarer, which
// fills only a compound the module does not already carry, leaves it.
void set_dhcp_status(Network& net, ObjId dhcp, const char* compound, std::int64_t status) {
    const ObjId c = *net.add_compound(dhcp, compound);
    const ObjId row = *net.add_row(c);
    net.set_attr(row, "Status", AttrValue{status});
}

struct Root {
    std::string state;
    std::uint64_t invocations = 0;
};
Root root_of(Network& net, ObjId module) {
    ProcessorModule* m = net.module(module);
    REQUIRE(m != nullptr);
    Process* p = m->process(m->root());
    REQUIRE(p != nullptr);
    return Root{std::string(p->engine().state_name()), p->engine().invocations()};
}

}  // namespace

TEST_CASE("the two manager tables are the reference's own machines", "[refport][pr][server]") {
    Network net({.seed = 1});
    prepare(net);
    // server_mgr: two unforced states, the initial one `server_config`, and `register` with no way
    // out (FSM_TRANSIT_MISSING, :2803).
    const auto* sm = net.models().find("server_mgr");
    REQUIRE(sm != nullptr);
    const auto* dm = net.models().find("dhcp_mgr");
    REQUIRE(dm != nullptr);
    const std::unique_ptr<Process> s = (*sm)();
    const FsmDef& sd = s->fsm();
    CHECK(sd.initial == "server_config");
    REQUIRE(sd.states.size() == 2);
    CHECK_FALSE(sd.states[0].forced);
    CHECK_FALSE(sd.states[1].forced);
    for (const auto& t : sd.transitions) CHECK(t.from != "register");
    CHECK(sd.intrpts.begsim);
    // dhcp_mgr: forced `Init`, then `Idle` to itself.
    const std::unique_ptr<Process> d = (*dm)();
    const FsmDef& dd = d->fsm();
    CHECK(dd.initial == "Init");
    REQUIRE(dd.states.size() == 2);
    CHECK(dd.states[0].forced);
    CHECK(dd.intrpts.begsim);
}

TEST_CASE("server_mgr in its default mode registers as the manager and is the node's CPU", "[refport][pr][server]") {
    seen().clear();
    Network net({.seed = 1});
    prepare(net);
    const Server s = add_server(net, "server");
    const bool ok = net.run_until(SimTime::from_seconds(10), false).has_value();
    for (const auto& e : net.errors()) UNSCOPED_INFO("error: " << e.message);
    REQUIRE(ok);
    CHECK(net.errors().empty());
    CHECK_FALSE(net.sim_ended());
    // Two invocations, both at t=0: begsim into `server_config`, then its own self interrupt
    // into `register`, where it stays.
    const Root r = root_of(net, s.cpu);
    CHECK(r.state == "register");
    CHECK(r.invocations == 2);
    const Seen& v = seen()[static_cast<std::uint64_t>(s.probe)];
    CHECK(v.broken == 0);
    // One record publishes "server process function" = "manager" (:281-304), registered from the
    // CPU module under that module's process model, "server_mgr" (:309-338).
    CHECK(v.managers == 1);
    CHECK(v.manager_module == s.cpu);
    CHECK(v.manager_name == "server_mgr");
    // The oms_simple_cpu child server_config created (:2837) made the node's CPU resource and
    // registered it with protocol "resource"; a 3 s job submitted at 1 s comes back at 4 s.
    CHECK(v.resources == 1);
    CHECK(v.cpu_found);
    CHECK(v.completed_at == 1.0 + kJob);
    // dhcp_mgr, with both DHCPv6 roles disabled: Init ran once at begsim and spawned nothing.
    const Root d = root_of(net, s.dhcp);
    CHECK(d.state == "Idle");
    CHECK(d.invocations == 1);
}

TEST_CASE("dhcp_mgr enabled as both client and server spawns neither", "[refport][pr][server]") {
    seen().clear();
    Network net({.seed = 1});
    prepare(net);
    const Server s = add_server(net, "host", 0, -1, false);
    set_dhcp_status(net, s.dhcp, "DHCPv6 Client Parameters", 1);
    set_dhcp_status(net, s.dhcp, "DHCPv6 Server Parameters", 1);
    REQUIRE(net.run_until(SimTime::from_seconds(1), false).has_value());
    CHECK(net.errors().empty());
    // "the user has mistakenly configured the node to act as both": spawn_child = FALSE (:194-198).
    const Root d = root_of(net, s.dhcp);
    CHECK(d.state == "Idle");
    CHECK(d.invocations == 1);
}

namespace {
// Two servers, both in partition `where` of `partitions`, and a third node with no CPU in the
// other partition so that it is not empty. server_mgr keeps network-wide state (its oms_simple_cpu
// child's, ref_network_wide_models.inc), so CPUs in two partitions are refused; together, in either
// partition, the run must not depend on the partitioning or the thread count.
std::map<std::string, double> run_pair(std::uint32_t partitions, unsigned threads, kernel::PartitionId where) {
    seen().clear();
    Network net({.seed = 7, .partitions = partitions, .threads = threads});
    prepare(net);
    const Server a = add_server(net, "a", where);
    const Server b = add_server(net, "b", where);
    const ObjId other = *net.add_node("other", partitions > 1 ? (where == 0 ? 1 : 0) : 0);
    ModuleAttrs m;
    m.process_model = "dhcp_mgr";
    REQUIRE(net.add_module(other, "dhcp", ModuleKind::Processor, m).has_value());
    REQUIRE(net.run_until(SimTime::from_seconds(10), false).has_value());
    CHECK(net.errors().empty());
    std::map<std::string, double> out;
    for (const auto& [name, s] : {std::pair{"a", a}, std::pair{"b", b}}) {
        const Seen& v = seen()[static_cast<std::uint64_t>(s.probe)];
        out[std::string(name) + ".completed"] = v.completed_at;
        out[std::string(name) + ".managers"] = v.managers;
        out[std::string(name) + ".resources"] = v.resources;
        out[std::string(name) + ".invocations"] = static_cast<double>(root_of(net, s.cpu).invocations);
    }
    return out;
}
}  // namespace

TEST_CASE("the server manager's run does not depend on partitions or threads", "[refport][pr][server]") {
    const auto base = run_pair(1, 1, 0);
    CHECK(base.at("a.completed") == 1.0 + kJob);
    CHECK(base.at("b.completed") == 1.0 + kJob);
    for (std::uint32_t partitions : {1u, 2u}) {
        for (kernel::PartitionId where = 0; where < partitions; ++where) {
            for (unsigned threads : {1u, 2u, 4u}) {
                INFO("partitions " << partitions << " servers in " << where << " threads " << threads);
                CHECK(run_pair(partitions, threads, where) == base);
            }
        }
    }
}

// Hidden: each is run by a ctest entry that expects the abort to name the child (CMakeLists.txt,
// netlab_refport_refuses_server_detailed / _mainframe / _dhcp_client).
TEST_CASE("server_mgr's Detailed Server mode is refused at its first child", "[.server_detailed_abort]") {
    seen().clear();
    Network net({.seed = 1});
    prepare(net);
    (void)add_server(net, "server", 0, 1, false);
    (void)net.run_until(SimTime::from_seconds(1), false);
    for (const auto& e : net.errors()) UNSCOPED_INFO("error: " << e.message);
    FAIL("the Detailed Server mode ran without its children");
}
TEST_CASE("server_mgr's Mainframe mode is refused at its child", "[.server_mainframe_abort]") {
    seen().clear();
    Network net({.seed = 1});
    prepare(net);
    (void)add_server(net, "server", 0, 2, false);
    (void)net.run_until(SimTime::from_seconds(1), false);
    FAIL("the Mainframe mode ran without its child");
}
TEST_CASE("dhcp_mgr as a DHCPv6 client is refused at its child", "[.dhcp_client_abort]") {
    seen().clear();
    Network net({.seed = 1});
    prepare(net);
    const Server s = add_server(net, "host", 0, -1, false);
    set_dhcp_status(net, s.dhcp, "DHCPv6 Client Parameters", 1);
    (void)net.run_until(SimTime::from_seconds(1), false);
    FAIL("the DHCPv6 client ran without its process");
}
