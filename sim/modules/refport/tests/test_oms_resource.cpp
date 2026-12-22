// The reference's CPU resource, end to end: utilities/oms/oms_resource_manager.pr.c spawning
// utilities/oms/oms_simple_cpu.pr.c, which creates the resource through
// utilities/oms/oms_resource_support.ex.c and reads its background load through
// utilities/oms/oms_bgutil.ex.c -- all four compiled into this product and driven through the kernel.
//
// PROVENANCE: ours. Nothing here is copied from the reference. What the cases assert is what the
// reference's files DO, read out of their own text, and the line numbers name where.
//
// WHAT RUNS. A node with one module, `CPU`, running oms_resource_manager with the attributes its
// node models give it, and one client process. At t=0 the manager's `Spawn` state reads `Resource
// Type`, creates the oms_simple_cpu child and invokes it (oms_resource_manager.pr.c:146-154); the
// child's `Init` parses `Resource Parameters`, builds the background-utilisation state, creates the
// resource and publishes its handle in the process registry (oms_simple_cpu.pr.c:340-366). The
// client then finds the resource with Oms_Resource_Handle_Get, submits jobs with
// Oms_Resource_Job_Insert and waits for the OMSC_JOB_COMPLETE process interrupt, which
// oms_resource_job_completed raises from INSIDE the CPU process: the resource package schedules a
// process interrupt on oms_simple_cpu carrying the procedure to call as the event state
// (oms_resource_support.ex.c:1071-1078) and the child's `call_func` state calls it
// (oms_simple_cpu.pr.c:434-436).
//
// WHAT IS ASSERTED is the reference's processor-sharing arithmetic, oms_resource_support.ex.c:
//   * :480-493  work done on a job since it was last visited is elapsed time x the fraction of
//               the processor each job had x the speed multiplier -- or, when contention is
//               "already modeled", elapsed time x the speed multiplier with no sharing at all;
//   * :555-575  the next completion is now + least remaining work / fraction / multiplier;
//   * :956-960  with no multi-tasking table the fraction is 1/jobs.
// So two jobs of 2 s and 4 s submitted together finish at +4 s and +6 s when the CPU models the
// contention and at +2 s and +4 s when it does not, and a speed multiplier of 2 halves both.
#include <catch2/catch_test_macros.hpp>

#include <unistd.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "netlab/process/module.hpp"
#include "netlab/refport/ref_process.hpp"

extern "C" {
#include "opnet.h"
}

// ref/include/oms_resource_defs.h cannot be included from C++ (it reaches the reference's own
// vos.h). The handles are opaque here, and the three constants are restated from that header:
// OMSC_JOB_COMPLETE at :32, and OmsT_Resource_Contention_Modeling's two enumerators at :67-68. The
// first case below checks the two enumerators against what the reference's own code does with
// them, so a wrong order here cannot pass.
extern "C" {
void*  Oms_Resource_Handle_Get(Objid node_id, Objid module_id, const char* resource_type);
void*  Oms_Resource_Job_Insert(void* rsrc_hndl, Prohandle calling_proc, void* job_data, double job_size);
double Oms_Resource_Utilization_Get(void* rsrc_hndl);
Compcode Oms_Resource_Job_Terminate(void* job_id, void** job_data_pptr);
List*  Oms_Resource_Self_Job_List_Get(void* rsrc_hndl, Prohandle calling_proc);
}

using namespace netlab;
using namespace netlab::process;

namespace {

constexpr int kJobComplete = 23;          // OMSC_JOB_COMPLETE
constexpr int kContentionAlreadyModeled = 0;
constexpr int kContentionToBeModeled = 1;

struct Job {
    double submit_at = 0.0;
    double size = 0.0;
    double terminate_at = -1.0;  // >= 0: the client terminates the job itself at this time
};

struct Script {
    std::vector<Job> jobs;
    std::string resource_type = "CPU";
};

struct Observed {
    std::map<int, double> completed_at;  // job index -> simulation time of OMSC_JOB_COMPLETE
    std::vector<int> completion_order;
    bool handle_found = false;
    std::vector<double> utilization_at_submit;  // Oms_Resource_Utilization_Get before each insert
    std::map<int, bool> terminate_ok;
    std::map<int, std::intptr_t> terminate_data;
    int own_jobs_at_last_submit = -1;
    int broken = 0;  // expectations a handler found broken (see Client::act)
};

// One script and one record per client MODULE, keyed by the module's objid, so that several
// clients in one network (the determinism case) do not share state across partitions.
std::map<std::uint64_t, Script>& scripts() {
    static std::map<std::uint64_t, Script> s;
    return s;
}
std::map<std::uint64_t, Observed>& observed() {
    static std::map<std::uint64_t, Observed> o;
    return o;
}

class Client final : public Process {
public:
    const FsmDef& fsm() const override {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "test_resource_client";
            d.initial = "init";
            d.states = {{"init", true, "init", "", "schedule one self interrupt per scripted action"},
                        {"wait", false, "", "act", "submit, terminate, or record a completion"}};
            d.transitions = {{"init", "wait", "default", "", "tr_0"}, {"wait", "wait", "default", "", "tr_1"}};
            d.intrpts.begsim = true;
            return d;
        }();
        return def;
    }
    void bind(Binder& b) override {
        b.exec("init", &Client::init);
        b.exec("act", &Client::act);
    }

private:
    static constexpr int kTerminateBase = 1000;

    void init() {
        self_ = static_cast<std::uint64_t>(op_id_self());
        script_ = &scripts().at(self_);
        seen_ = &observed().at(self_);
        job_ids_.assign(script_->jobs.size(), nullptr);
        for (std::size_t i = 0; i < script_->jobs.size(); ++i) {
            const Job& j = script_->jobs[i];
            op_intrpt_schedule_self(j.submit_at, static_cast<int>(i));
            if (j.terminate_at >= 0.0)
                op_intrpt_schedule_self(j.terminate_at, kTerminateBase + static_cast<int>(i));
        }
    }

    void act() {
        const int type = op_intrpt_type();
        const int code = op_intrpt_code();
        if (type == OPC_INTRPT_SELF && code < kTerminateBase) {
            if (handle_ == nullptr) {
                handle_ = Oms_Resource_Handle_Get(op_topo_parent(op_id_self()), op_id_self(),
                                                  script_->resource_type.c_str());
                seen_->handle_found = handle_ != nullptr;
            }
            if (handle_ == nullptr) return;
            seen_->utilization_at_submit.push_back(Oms_Resource_Utilization_Get(handle_));
            // The job data is the job's index + 1, so that it is never OPC_NIL: a NIL job data
            // makes oms_resource_job_completed install no ICI at all (:737-748).
            job_ids_[static_cast<std::size_t>(code)] =
                Oms_Resource_Job_Insert(handle_, op_pro_self(),
                                        reinterpret_cast<void*>(static_cast<std::intptr_t>(code + 1)),
                                        script_->jobs[static_cast<std::size_t>(code)].size);
            List* mine = Oms_Resource_Self_Job_List_Get(handle_, op_pro_self());
            seen_->own_jobs_at_last_submit = op_prg_list_size(mine);
            while (op_prg_list_size(mine) > 0) op_prg_list_remove(mine, OPC_LISTPOS_HEAD);
            op_prg_mem_free(mine);
        } else if (type == OPC_INTRPT_SELF) {
            const int index = code - kTerminateBase;
            void* data = nullptr;
            const ::Compcode rc = Oms_Resource_Job_Terminate(job_ids_[static_cast<std::size_t>(index)], &data);
            seen_->terminate_ok[index] = rc == OPC_COMPCODE_SUCCESS;
            seen_->terminate_data[index] = reinterpret_cast<std::intptr_t>(data);
        } else if (type == OPC_INTRPT_PROCESS && code == kJobComplete) {
            // No Catch2 macro in here: a handler of a partitioned run executes on a worker
            // thread and the macros are not thread safe. A broken expectation is counted and the
            // case asserts the count after the run.
            Ici* ici = op_intrpt_ici();
            if (ici == nullptr) {
                ++seen_->broken;
                return;
            }
            void* data = nullptr;
            // The untyped read, as the reference's own clients spell it
            // (applications/gna_phase_mcast_cli.pr.c:368).
            if (op_ici_attr_get(ici, "job data", &data) != OPC_COMPCODE_SUCCESS) ++seen_->broken;
            const int index = static_cast<int>(reinterpret_cast<std::intptr_t>(data)) - 1;
            seen_->completed_at[index] = op_sim_time();
            seen_->completion_order.push_back(index);
            // "It is now upon the calling process to free the job ID" (:757-759).
            void* id = nullptr;
            if (op_ici_attr_get(ici, "job id", &id) != OPC_COMPCODE_SUCCESS) ++seen_->broken;
            if (index < 0 || static_cast<std::size_t>(index) >= job_ids_.size() ||
                id != job_ids_[static_cast<std::size_t>(index)]) {
                ++seen_->broken;
                return;
            }
            op_prg_mem_free(id);
            op_ici_destroy(ici);
        }
    }

    std::uint64_t self_ = 0;
    Script* script_ = nullptr;
    Observed* seen_ = nullptr;
    void* handle_ = nullptr;
    std::vector<void*> job_ids_;
};

struct CpuConfig {
    int resources = 1;
    double speed = 1.0;
    int contention = kContentionToBeModeled;
    // (number of tasks, performance fraction) rows of the multi-tasking table; interpolation Hold.
    std::vector<std::pair<int, double>> multi_tasking;
    // (time, percent) rows of the module's `background utilization`, in the order given.
    std::vector<std::pair<double, double>> background;
    // Give the CPU module NO attributes at all, as a module built from a device document has
    // none: what it runs with is then what the model's attribute declarer builds.
    bool bare = false;
};

// One server node: the `CPU` module with the attributes oms_resource_manager and oms_simple_cpu
// read, and one client.
struct Server {
    ObjId cpu = kInvalidObjId;
    ObjId client = kInvalidObjId;
};
Server add_server(Network& net, const std::string& name, const CpuConfig& cfg, Script script,
                  kernel::PartitionId partition = 0) {
    const ObjId node = *net.add_node(name, partition);
    ModuleAttrs a;
    a.process_model = "oms_resource_manager";
    const ObjId cpu = *net.add_module(node, "CPU", ModuleKind::Processor, a);
    if (!cfg.bare) {
        net.set_attr(cpu, "Resource Type", AttrValue{std::string("CPU")});           // oms_resource_manager.pr.c:130
        const ObjId params = *net.add_compound(cpu, "Resource Parameters");          // oms_simple_cpu.pr.c:146
        const ObjId row = *net.add_row(params);
        net.set_attr(row, "Number of Resources", AttrValue{std::int64_t{cfg.resources}});
        net.set_attr(row, "Processing Speed Multiplier", AttrValue{cfg.speed});
        net.set_attr(row, "Task Contention Mode", AttrValue{std::int64_t{cfg.contention}});
        const ObjId table = *net.add_compound(row, "Multi-tasking Performance Table");  // :199
        for (const auto& [tasks, fraction] : cfg.multi_tasking) {
            const ObjId r = *net.add_row(table);
            net.set_attr(r, "Number of Tasks", AttrValue{std::int64_t{tasks}});
            net.set_attr(r, "Performance Fraction", AttrValue{fraction});
            net.set_attr(r, "Interpolation Mode", AttrValue{std::int64_t{0}});
        }
        const ObjId bg = *net.add_compound(cpu, "background utilization");           // oms_bgutil.ex.c:4367
        for (const auto& [time, percent] : cfg.background) {
            const ObjId r = *net.add_row(bg);
            net.set_attr(r, "time", AttrValue{time});
            net.set_attr(r, "background utilization", AttrValue{percent});
        }
    }
    a.process_model = "test_resource_client";
    const ObjId client = *net.add_module(node, "client", ModuleKind::Processor, a);
    scripts()[static_cast<std::uint64_t>(client)] = std::move(script);
    observed()[static_cast<std::uint64_t>(client)] = Observed{};
    return Server{cpu, client};
}

void prepare(Network& net) {
    REQUIRE(refport::register_ref_models(net.models()).has_value());
    REQUIRE(refport::register_ref_formats(net.formats()).has_value());
    REQUIRE(net.models()
                .add("test_resource_client", [] { return std::unique_ptr<Process>(std::make_unique<Client>()); })
                .has_value());
}

struct Result {
    Observed seen;
    std::vector<std::string> errors;
    std::string manager_state;
    std::uint64_t manager_invocations = 0;
};

Result run_one(const CpuConfig& cfg, Script script, double until = 100.0) {
    scripts().clear();
    observed().clear();
    Network net({.seed = 7});
    prepare(net);
    const Server server = add_server(net, "server", cfg, std::move(script));
    const ObjId client = server.client;
    const ObjId cpu = server.cpu;
    // To the END of the run, so that the procedure oms_resource_support.ex.c:132 schedules for
    // OPC_INTRPT_SCHED_CALL_ENDSIM runs too.
    (void)net.run_until(SimTime::from_seconds(until), true);
    Result r;
    r.seen = observed()[static_cast<std::uint64_t>(client)];
    CHECK(r.seen.broken == 0);
    for (const auto& e : net.errors()) {
        r.errors.push_back(e.message);
        UNSCOPED_INFO("network error: " << e.message);
    }
    ProcessorModule* m = net.module(cpu);
    REQUIRE(m != nullptr);
    Process* p = m->process(m->root());
    REQUIRE(p != nullptr);
    r.manager_state = std::string(p->engine().state_name());
    r.manager_invocations = p->engine().invocations();
    return r;
}

}  // namespace

TEST_CASE("the two resource tables are the reference's own machines", "[refport][pr][resource]") {
    const FsmDef& mgr = *refport::oms_resource_manager_model().def;
    REQUIRE(mgr.states.size() == 2);
    CHECK(mgr.initial == "Spawn");
    CHECK(mgr.states[0].forced);
    CHECK(mgr.states[1].name == "Wait");
    CHECK_FALSE(mgr.states[1].forced);
    // `Wait` has no way out: FSM_TRANSIT_MISSING ("Wait"), oms_resource_manager.pr.c:182.
    for (const auto& t : mgr.transitions) CHECK(t.from != "Wait");
    CHECK(mgr.intrpts.begsim);

    const FsmDef& cpu = *refport::oms_simple_cpu_model().def;
    REQUIRE(cpu.states.size() == 3);
    CHECK(cpu.initial == "Init");
    // `EndInit` has ONE conditional transition and no default (FSM_TRANSIT_ONLY, :402).
    std::vector<std::string> out_of_endinit;
    for (const auto& t : cpu.transitions)
        if (t.from == "EndInit") out_of_endinit.push_back(t.condition);
    CHECK(out_of_endinit == std::vector<std::string>{"SCHEDULE_CALL"});
}

TEST_CASE("oms_resource_manager spawns a CPU that a client on the node can find",
          "[refport][pr][resource]") {
    const Result r = run_one({}, Script{{{1.0, 3.0}}, "CPU"});
    CHECK(r.errors.empty());
    // One invocation, at t=0: Spawn (forced) runs, the child is created and invoked, and the
    // manager blocks in Wait and is never entered again.
    CHECK(r.manager_state == "Wait");
    CHECK(r.manager_invocations == 1);
    CHECK(r.seen.handle_found);
    // A lone job of 3 s on one CPU at speed 1 completes 3 s after it was submitted (:565-575 with
    // one job: fraction 1/1).
    REQUIRE(r.seen.completed_at.count(0) == 1);
    CHECK(r.seen.completed_at.at(0) == 4.0);
    // Idle before the submit: utilization starts at 0 (:95), and the job list holds this
    // process's one job after it.
    REQUIRE(r.seen.utilization_at_submit.size() == 1);
    CHECK(r.seen.utilization_at_submit[0] == 0.0);
    CHECK(r.seen.own_jobs_at_last_submit == 1);
}

TEST_CASE("a resource type nobody registered is not found", "[refport][ex][resource]") {
    // Oms_Resource_Handle_Get discovers on protocol "resource" AND the type (:207-211); the CPU
    // registers "CPU" (oms_simple_cpu.pr.c:362), so "Memory" finds nothing, a message is written
    // (:231-233) and the handle is NIL -- which Oms_Resource_Job_Insert answers with
    // OMSC_JOB_ID_INVALID rather than a crash (:266-269). The client stops at the NIL handle.
    const Result r = run_one({}, Script{{{1.0, 3.0}}, "Memory"});
    CHECK_FALSE(r.seen.handle_found);
    CHECK(r.seen.completed_at.empty());
}

TEST_CASE("two jobs share the processor when the CPU models the contention", "[refport][ex][resource]") {
    // Submitted together at t=1, sizes 2 and 4, fraction 1/2 each (:956-960).
    //   job 0: 2 / 0.5 = 4 s          -> t=5
    //   job 1: by t=5 it has done (5 x 0.5 - 1 x 0.5) = 2 of its 4 (:487-491); alone from then,
    //          2 / 1 = 2 s            -> t=7
    CpuConfig cfg;
    cfg.contention = kContentionToBeModeled;
    const Result r = run_one(cfg, Script{{{1.0, 2.0}, {1.0, 4.0}}, "CPU"});
    CHECK(r.errors.empty());
    REQUIRE(r.seen.completed_at.size() == 2);
    CHECK(r.seen.completed_at.at(0) == 5.0);
    CHECK(r.seen.completed_at.at(1) == 7.0);
    CHECK(r.seen.completion_order == std::vector<int>{0, 1});
    // Busy at the second submit: :639-644 writes 100% and adds 1.0 when the first job arrives.
    REQUIRE(r.seen.utilization_at_submit.size() == 2);
    CHECK(r.seen.utilization_at_submit[0] == 0.0);
    CHECK(r.seen.utilization_at_submit[1] == 1.0);
    CHECK(r.seen.own_jobs_at_last_submit == 2);
}

TEST_CASE("two jobs do not share it when contention is already modeled", "[refport][ex][resource]") {
    // The same two jobs. :480-484 and :555-559 ignore the load entirely in this mode: each job
    // progresses at the full speed whatever else is running.
    CpuConfig cfg;
    cfg.contention = kContentionAlreadyModeled;
    const Result r = run_one(cfg, Script{{{1.0, 2.0}, {1.0, 4.0}}, "CPU"});
    CHECK(r.errors.empty());
    REQUIRE(r.seen.completed_at.size() == 2);
    CHECK(r.seen.completed_at.at(0) == 3.0);
    CHECK(r.seen.completed_at.at(1) == 5.0);
}

TEST_CASE("the processing speed multiplier scales the work done", "[refport][ex][resource]") {
    CpuConfig cfg;
    cfg.speed = 2.0;
    const Result r = run_one(cfg, Script{{{1.0, 2.0}, {1.0, 4.0}}, "CPU"});
    CHECK(r.errors.empty());
    REQUIRE(r.seen.completed_at.size() == 2);
    // job 0: 2 / 0.5 / 2 = 2 s -> t=3. job 1: done (3 x 0.5 - 1 x 0.5) x 2 = 2, 2 left alone at
    // speed 2 = 1 s -> t=4.
    CHECK(r.seen.completed_at.at(0) == 3.0);
    CHECK(r.seen.completed_at.at(1) == 4.0);
}

TEST_CASE("a job that arrives later slows the one already running", "[refport][ex][resource]") {
    // job 0 (size 4) alone from t=1; job 1 (size 1) arrives at t=2.
    //   at t=2: job 0 has done (2-1) x 1 = 1, 3 left; job 1 has 1 left and is the least, so the
    //           next completion is 2 + 1 / 0.5 = 4 (job 1).
    //   at t=4: job 0 has done a further (4-2) x 0.5 = 1, 2 left, alone -> t=6.
    const Result r = run_one({}, Script{{{1.0, 4.0}, {2.0, 1.0}}, "CPU"});
    CHECK(r.errors.empty());
    REQUIRE(r.seen.completed_at.size() == 2);
    CHECK(r.seen.completed_at.at(1) == 4.0);
    CHECK(r.seen.completed_at.at(0) == 6.0);
    CHECK(r.seen.completion_order == std::vector<int>{1, 0});
}

TEST_CASE("the multi-tasking table replaces 1/jobs", "[refport][ex][resource]") {
    // oms_simple_cpu_multi_tasking_table_read (oms_simple_cpu.pr.c:171-233) reads the rows, and
    // oms_resource_proc_fraction_get returns the row's fraction on an exact match (:982-985). A
    // two-processor machine is the table {1 task: 1.0, 2 tasks: 1.0}: two jobs do not slow each
    // other at all.
    CpuConfig cfg;
    cfg.multi_tasking = {{1, 1.0}, {2, 1.0}};
    const Result r = run_one(cfg, Script{{{1.0, 2.0}, {1.0, 4.0}}, "CPU"});
    CHECK(r.errors.empty());
    REQUIRE(r.seen.completed_at.size() == 2);
    CHECK(r.seen.completed_at.at(0) == 3.0);
    CHECK(r.seen.completed_at.at(1) == 5.0);
}

TEST_CASE("terminating a job gives its data back and speeds up the other", "[refport][ex][resource]") {
    // Two jobs of 4 at t=1, fraction 1/2. The client terminates job 1 at t=3
    // (Oms_Resource_Job_Terminate, :770-829): by then job 0 has done (3-1) x 0.5 = 1, has 3 left
    // and runs alone -> t=6. Job 1 never completes, and its data comes back through the second
    // argument (:814-815).
    const Result r = run_one({}, Script{{{1.0, 4.0}, {1.0, 4.0, 3.0}}, "CPU"});
    CHECK(r.errors.empty());
    REQUIRE(r.seen.terminate_ok.count(1) == 1);
    CHECK(r.seen.terminate_ok.at(1));
    CHECK(r.seen.terminate_data.at(1) == 2);  // the job data the client submitted: index + 1
    REQUIRE(r.seen.completed_at.count(0) == 1);
    CHECK(r.seen.completed_at.at(0) == 6.0);
    CHECK(r.seen.completed_at.count(1) == 0);
}

TEST_CASE("a CPU module with no attributes runs with the defaults the .pr.m declares",
          "[refport][pr][resource]") {
    // What a library device gives its CPU module: a process model and nothing else. The model's
    // attribute declarer (refport::declare_model_attributes, run by Network::run_until) builds
    // `Resource Parameters` as the .pr.m's default symbol "Single Processor" -- one resource,
    // "Simulate Contention", speed multiplier 1.0, no multi-tasking entries -- and an empty
    // `background utilization`. So two jobs of 2 s and 4 s submitted together at t=1 share one
    // processor: 5.0 and 7.0. Without the declarer oms_simple_cpu reads `Resource Parameters`
    // unchecked (oms_simple_cpu.pr.c:146), creates a resource of ZERO elements and no job ever
    // completes.
    CpuConfig cfg;
    cfg.bare = true;
    const Result r = run_one(cfg, Script{{{1.0, 2.0}, {1.0, 4.0}}, "CPU"});
    CHECK(r.errors.empty());
    REQUIRE(r.seen.completed_at.size() == 2);
    CHECK(r.seen.completed_at.at(0) == 5.0);
    CHECK(r.seen.completed_at.at(1) == 7.0);
}

TEST_CASE("background utilization stretches a job by the reference's stochastic multiplier",
          "[refport][ex][resource][bgutil]") {
    // The CPU module's `background utilization` rows, given OUT OF ORDER: 0% from t=10 first,
    // 50% from t=0 second. oms_bgutil_static_cpu_attr_get (oms_bgutil.ex.c:4209-4262) reads each
    // row's `time` and percent, divides by 100 and inserts into a list sorted by
    // oms_bgutil_static_info_comp_proc (:4392-4416), which answers 1 when a is EARLIER -- the
    // reference's comparator convention (finding K37). Sorted the other way the head would be
    // t=10, the procedure would add a zero element for t=0 (:4275-4292), the CPU would be idle at
    // t=1 and job 0 would complete at exactly 3.0.
    CpuConfig cfg;
    cfg.background = {{10.0, 0.0}, {0.0, 50.0}};
    // Job 0: 2 s of work at t=1 under 50%. oms_bgutil_dist_utilization (:7290-7340) turns 0.5
    // into the multiplier 1/(1-0.5) = 2, takes OMSC_BGUTIL_DIST_FACTOR = 0.2 of it and draws
    // uniformly in [2 - 0.4, 2 + 0.4]; oms_resource_support.ex.c:595-597 gives the job
    // (1 - utilization) of the processor. So it takes between 3.2 s and 4.8 s.
    // Job 1: 2 s at t=20, after the change to 0% at t=10: exactly 2 s.
    const Result r = run_one(cfg, Script{{{1.0, 2.0}, {20.0, 2.0}}, "CPU"});
    CHECK(r.errors.empty());
    REQUIRE(r.seen.completed_at.size() == 2);
    CHECK(r.seen.completed_at.at(0) >= 1.0 + 3.2);
    CHECK(r.seen.completed_at.at(0) <= 1.0 + 4.8);
    CHECK(r.seen.completed_at.at(0) != 5.0);  // the multiplier is drawn, not the bare 1/(1-u)
    CHECK(r.seen.completed_at.at(1) == 22.0);
    // The same seed draws the same multiplier.
    const Result again = run_one(cfg, Script{{{1.0, 2.0}, {20.0, 2.0}}, "CPU"});
    CHECK(again.seen.completed_at == r.seen.completed_at);
}

namespace {

// Two servers, each with a background load and contending jobs, both in partition `where` of
// `partitions`; a third node elsewhere so that the other partition is not empty.
std::map<std::string, std::map<int, double>> run_pair(std::uint32_t partitions, unsigned threads,
                                                      kernel::PartitionId where, kernel::PartitionId second) {
    scripts().clear();
    observed().clear();
    Network net({.seed = 7, .partitions = partitions, .threads = threads});
    prepare(net);
    CpuConfig loaded;
    loaded.background = {{0.0, 30.0}, {6.0, 60.0}};
    CpuConfig fast;
    fast.speed = 2.0;
    fast.background = {{0.0, 10.0}};
    const Server a = add_server(net, "a", loaded, Script{{{1.0, 2.0}, {1.5, 1.0}, {7.0, 1.0}}, "CPU"}, where);
    const Server b = add_server(net, "b", fast, Script{{{1.0, 4.0}, {2.0, 4.0}, {2.0, 1.0}}, "CPU"}, second);
    // A node of the reference's placeholder model in the other partition.
    const ObjId idle = *net.add_node("idle", partitions > 1 ? (where == 0 ? 1 : 0) : 0);
    ModuleAttrs attrs;
    attrs.process_model = "ip_system_management";
    REQUIRE(net.add_module(idle, "mgmt", ModuleKind::Processor, attrs).has_value());
    (void)net.run_until(SimTime::from_seconds(100.0), true);
    for (const auto& e : net.errors()) FAIL_CHECK("network error: " << e.message);
    std::map<std::string, std::map<int, double>> out;
    CHECK(observed()[static_cast<std::uint64_t>(a.client)].broken == 0);
    CHECK(observed()[static_cast<std::uint64_t>(b.client)].broken == 0);
    out["a"] = observed()[static_cast<std::uint64_t>(a.client)].completed_at;
    out["b"] = observed()[static_cast<std::uint64_t>(b.client)].completed_at;
    return out;
}

}  // namespace

TEST_CASE("the CPU's completion times do not depend on partitions or threads",
          "[refport][pr][resource][determinism]") {
    const auto base = run_pair(1, 1, 0, 0);
    REQUIRE(base.at("a").size() == 3);
    REQUIRE(base.at("b").size() == 3);
    for (std::uint32_t partitions : {1u, 2u}) {
        for (kernel::PartitionId where = 0; where < partitions; ++where) {
            for (unsigned threads : {1u, 2u, 4u, 8u}) {
                INFO("partitions " << partitions << " servers in " << where << " threads " << threads);
                CHECK(run_pair(partitions, threads, where, where) == base);
            }
        }
    }
}

// Hidden: it must abort, and netlab_refport_refuses_cpu_two_partitions requires the abort to be
// in this name. Why a CPU in each of two partitions is refused is at kOmsResourceManager in
// src/refport_models.cpp.
// ---- finding K50, the lifetime half, for the CPU ---------------------------------------------
//
// What a CPU network leaves in the reference's statics that the NEXT network would read:
// oms_resource_support.ex.c:1186-1187 caches `duration / num_collect_values` the first time any
// CPU backdates its utilization statistic and never again, and :1268 cuts every later idle period
// into `50 * period / that` samples. So a second network with a different duration would write its
// utilization statistic with the FIRST network's sample spacing. The digest below is the
// completion times and every sample of "resource.Utilization (%)".
namespace {
std::string cpu_digest(double duration) {
    scripts().clear();
    observed().clear();
    Network net({.seed = 7});
    prepare(net);
    net.set_sim_attr("duration", AttrValue{duration});
    net.set_sim_attr("num_collect_values", AttrValue{std::int64_t{100}});
    CpuConfig cfg;
    cfg.background = {{0.0, 30.0}};
    const Server s = add_server(net, "server", cfg, Script{{{1.0, 2.0}, {1.5, 1.0}, {9.0, 1.0}}, "CPU"});
    (void)net.run_until(SimTime::from_seconds(duration), true);
    std::string o;
    char buf[96];
    for (const auto& [job, at] : observed()[static_cast<std::uint64_t>(s.client)].completed_at) {
        std::snprintf(buf, sizeof buf, "j%d@%a;", job, at);
        o += buf;
    }
    const std::vector<Sample>* util = net.local_stat(s.cpu, "resource.Utilization (%)", 0);
    o += "u" + std::to_string(util ? util->size() : 0) + ":";
    // FNV-1a over the printed samples: the digest stays one short line and still names every bit.
    std::uint64_t h = 1469598103934665603ull;
    if (util)
        for (const Sample& x : *util) {
            const int n = std::snprintf(buf, sizeof buf, "%a=%a,", x.time.seconds(), x.value);
            for (int i = 0; i < n; ++i) h = (h ^ static_cast<unsigned char>(buf[i])) * 1099511628211ull;
        }
    std::snprintf(buf, sizeof buf, "%016llx;", static_cast<unsigned long long>(h));
    o += buf;
    o += "e" + std::to_string(net.errors().size());
    return o;
}

// The same network in a process that has built nothing else: this binary again, hidden case.
std::string cpu_digest_alone(double duration) {
    char self[4096];
    const ::ssize_t len = ::readlink("/proc/self/exe", self, sizeof self - 1);  // the shell's own is not ours
    REQUIRE(len > 0);
    self[len] = '\0';
    char cmd[4400];
    std::snprintf(cmd, sizeof cmd, "NETLAB_CPU_DURATION=%a '%s' '[.cpu_child]' 2>/dev/null", duration, self);
    std::FILE* f = ::popen(cmd, "r");
    REQUIRE(f != nullptr);
    std::string out, line;
    char buf[4096];
    while (std::fgets(buf, sizeof buf, f)) out += buf;
    REQUIRE(::pclose(f) == 0);
    const std::string tag = "CPU_DIGEST ";
    const std::size_t at = out.find(tag);
    REQUIRE(at != std::string::npos);
    const std::size_t end = out.find('\n', at);
    return out.substr(at + tag.size(), end - at - tag.size());
}
}  // namespace

TEST_CASE("one CPU network, run for cpu_digest_alone in a process of its own", "[.cpu_child]") {
    const char* d = std::getenv("NETLAB_CPU_DURATION");
    REQUIRE(d != nullptr);
    std::printf("CPU_DIGEST %s\n", cpu_digest(std::strtod(d, nullptr)).c_str());
    std::fflush(stdout);
}

TEST_CASE("K50 a CPU network after another of a different duration gives what a process of its own gives",
          "[refport][ex][resource][k50]") {
    const std::string alone_short = cpu_digest_alone(20.0);
    const std::string alone_long = cpu_digest_alone(2000.0);
    REQUIRE(alone_short.find("u0:") == std::string::npos);  // the statistic was written
    CHECK(alone_short != alone_long);
    // long after short, short after long, and each after itself
    CHECK(cpu_digest(20.0) == alone_short);
    CHECK(cpu_digest(2000.0) == alone_long);
    CHECK(cpu_digest(2000.0) == alone_long);
    CHECK(cpu_digest(20.0) == alone_short);
    CHECK(cpu_digest(20.0) == alone_short);
}

TEST_CASE("K50 a CPU in each of two partitions is refused by the model's name", "[.cpu_two_abort]") {
    (void)run_pair(2, 2, 0, 1);
    FAIL("a CPU ran in each of two partitions");
}
