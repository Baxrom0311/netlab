// The engine's step is a whole invocation, not a block: what that buys and what checks it costs.
//
// PROVENANCE: ours. The model under test is tests/chain_probe_fsm.c, also ours, written in the
// reference generator's form for the reason its header gives -- ref/src/sink.pr.c cannot test
// this, because the sink never writes a temporary in one state and reads it in another, and 75 of
// the reference's 172 generated models do.
//
// Three things are asserted, and they are the three parts of the trade:
//
//   1. a temporary written while LEAVING one state is still there while ENTERING the next, which
//      is the whole purpose of handing the within-invocation sequencing back to the generated
//      code's `goto`s;
//   2. the engine is still the one choosing -- a table that disagrees with the generated code
//      about where a transition goes fails the process instead of being averaged out, and a table
//      that disagrees about which states block fails it too;
//   3. none of it moves an event: the figures are bit-identical across thread counts and
//      partitionings, as the contract requires.

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstring>
#include <initializer_list>
#include <memory>
#include <string>
#include <vector>

#include "netlab/process/module.hpp"
#include "netlab/refport/ref_process.hpp"

using namespace netlab;
using namespace netlab::process;

extern "C" {
void chain_probe(void);
::VosT_Poolmem_Class_Desc* _op_chain_probe_init(int* init_block_ptr);
void* _op_chain_probe_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_chain_probe_terminate(void);
void _op_chain_probe_diag(void);
void _op_chain_probe_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);
// The codes the model schedules for itself, read from the model rather than repeated here.
extern const int chain_probe_codes[];
extern const int chain_probe_code_count;

// The second machine in the same fixture file: the one whose states can fail to find a transition.
void dead_end(void);
::VosT_Poolmem_Class_Desc* _op_dead_end_init(int* init_block_ptr);
void* _op_dead_end_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_dead_end_terminate(void);
void _op_dead_end_diag(void);
void _op_dead_end_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);
extern const int dead_end_code_only;
extern const int dead_end_code_dead;
extern const int dead_end_code_park;
extern const int dead_end_code_none;
extern const double dead_end_reached_only;
extern const double dead_end_reached_dead;
extern const double dead_end_reached_park;
}

namespace {

bool same_bits(double a, double b) { return std::memcmp(&a, &b, sizeof a) == 0; }

constexpr std::string_view kCarried = "Chain Probe.Carried";
// chain_probe_fsm.c's TPROBEC_UNSET: what its temporaries hold before anything writes them, and
// therefore what `carry` would record if the invocation were not one C frame.
constexpr double kUnset = -7.0;

// The table chain_probe_fsm.c's own FSM_* macros describe, in the form
// sim/tools/opnet/pr_fsm_table.py emits for a generated file.
FsmDef probe_table_base() {
    FsmDef d;
    d.model = "chain_probe";
    d.initial = "init";
    d.states = {
        {"wait", false, "e0", "x0", "blocks for the next self interrupt"},
        {"init", true, "e1", "", "registers the statistic and schedules the codes"},
        {"carry", true, "e2", "", "reads the temporary `wait` wrote while leaving"},
        {"drop", true, "e3", "", "the default branch"},
    };
    d.transitions = {
        {"wait", "carry", "c0_0", "", "tr_0"},
        {"wait", "drop", "default", "", "tr_1"},
        {"init", "wait", "default", "", "tr_2"},
        {"carry", "wait", "default", "", "tr_3"},
        {"drop", "wait", "default", "", "tr_4"},
    };
    d.state_vars = {"Stathandle carried_stathandle", "int carries", "int drops"};
    d.temp_vars = {"int code", "int doubled"};
    d.statistics.push_back(StatDef{"Chain Probe", "Carried", StatScope::Local, 0, ""});
    d.intrpts.begsim = true;
    return d;
}

const FsmDef& probe_table() {
    static const FsmDef d = probe_table_base();
    return d;
}

// The same generated code with a table that sends `wait`'s first transition to the wrong state.
// Nothing about the C changes; only our reading of its machine does, which is exactly the mistake
// the transit check exists to catch.
const FsmDef& wrong_target_table() {
    static const FsmDef d = [] {
        FsmDef t = probe_table_base();
        t.model = "chain_probe_wrong_target";
        t.transitions[0].to = "drop";
        return t;
    }();
    return d;
}

// ... and a table that calls the forced `carry` unforced, so the engine would have the invocation
// end there while the generated code walks straight on.
const FsmDef& wrong_forced_table() {
    static const FsmDef d = [] {
        FsmDef t = probe_table_base();
        t.model = "chain_probe_wrong_forced";
        t.states[2].forced = false;
        t.states[2].exit_exec = "x2";
        return t;
    }();
    return d;
}

refport::RefModel probe_model(const FsmDef& def) {
    refport::RefModel m;
    m.name = def.model.c_str();
    m.def = &def;
    m.invoke = &chain_probe;
    m.init = &_op_chain_probe_init;
    m.alloc = &_op_chain_probe_alloc;
    m.terminate = &_op_chain_probe_terminate;
    m.diagnostic = &_op_chain_probe_diag;
    m.svar = &_op_chain_probe_svar;
    return m;
}

const refport::RefModel& good_model() {
    static const refport::RefModel m = probe_model(probe_table());
    return m;
}
const refport::RefModel& wrong_target_model() {
    static const refport::RefModel m = probe_model(wrong_target_table());
    return m;
}
const refport::RefModel& wrong_forced_model() {
    static const refport::RefModel m = probe_model(wrong_forced_table());
    return m;
}

// One node, one module running `model`. The probe needs no traffic: its own INIT schedules every
// interrupt it will ever see.
ObjId build(Network& net, const refport::RefModel& model) {
    (void)net.models().add("probe", [m = &model] {
        return std::unique_ptr<Process>(std::make_unique<refport::RefProcess>(*m));
    });
    const ObjId node = *net.add_node("n");
    ModuleAttrs a;
    a.process_model = "probe";
    return *net.add_module(node, "probe", ModuleKind::Processor, a);
}

std::vector<double> carried(const Network& net, ObjId module) {
    std::vector<double> out;
    const std::vector<Sample>* s = net.local_stat(module, kCarried);
    if (s)
        for (const Sample& sample : *s) out.push_back(sample.value);
    return out;
}

refport::RefProcess* ref_of(Network& net, ObjId module) {
    ProcessorModule* m = net.module(module);
    if (!m) return nullptr;
    return dynamic_cast<refport::RefProcess*>(m->process(m->root()));
}

bool mentions(const std::vector<std::string>& lines, std::string_view needle) {
    for (const std::string& line : lines)
        if (line.find(needle) != std::string::npos) return true;
    return false;
}

bool reported(const Network& net, std::string_view needle) {
    for (const RunError& e : net.errors())
        if (e.message.find(needle) != std::string::npos) return true;
    return false;
}

// ---- the second machine: a state with no transition to take -----------------------------------
//
// dead_end's table, read off its own FSM_* macros exactly as probe_table() is read off
// chain_probe's. `gate` has three tested conditions and NO default, `only` has one and no default,
// and `dead` has no transition in the table at all -- so this table is the assertion that the
// three dead ends really are dead ends and not an omission in our reading.
FsmDef dead_end_table_base() {
    FsmDef d;
    d.model = "dead_end";
    d.initial = "init";
    d.states = {
        {"gate", false, "e0", "x0", "blocks; the interrupt code picks the branch, and there is no default"},
        {"init", true, "e1", "", "registers the statistic"},
        {"only", false, "e2", "x2", "one conditional transition, through FSM_TRANSIT_ONLY, and no default"},
        {"dead", true, "e3", "", "no transition at all, through FSM_TRANSIT_MISSING"},
        {"park", false, "e4", "x4", "the branch that goes on working"},
    };
    d.transitions = {
        {"gate", "only", "c0_0", "", "tr_0"},
        {"gate", "dead", "c0_1", "", "tr_1"},
        {"gate", "park", "c0_2", "", "tr_2"},
        {"init", "gate", "default", "", "tr_3"},
        {"only", "park", "c2_0", "", "tr_4"},
        {"park", "gate", "default", "", "tr_5"},
    };
    d.state_vars = {"Stathandle reached_stathandle", "int arrivals"};
    d.temp_vars = {"int code"};
    d.statistics.push_back(StatDef{"Dead End", "Reached", StatScope::Local, 0, ""});
    d.intrpts.begsim = true;
    return d;
}

const FsmDef& dead_end_table() {
    static const FsmDef d = dead_end_table_base();
    return d;
}

const refport::RefModel& dead_end_model() {
    static const refport::RefModel m = [] {
        refport::RefModel r;
        r.name = dead_end_table().model.c_str();
        r.def = &dead_end_table();
        r.invoke = &dead_end;
        r.init = &_op_dead_end_init;
        r.alloc = &_op_dead_end_alloc;
        r.terminate = &_op_dead_end_terminate;
        r.diagnostic = &_op_dead_end_diag;
        r.svar = &_op_dead_end_svar;
        return r;
    }();
    return m;
}

constexpr std::string_view kReached = "Dead End.Reached";

std::vector<double> reached(const Network& net, ObjId module) {
    std::vector<double> out;
    const std::vector<Sample>* s = net.local_stat(module, kReached);
    if (s)
        for (const Sample& sample : *s) out.push_back(sample.value);
    return out;
}

}  // namespace

TEST_CASE("a temporary written leaving one state is still there entering the next",
          "[refport][pr][chain]") {
    Network net({.seed = 1});
    const ObjId probe = build(net, good_model());
    refport::RefProcess* ref = ref_of(net, probe);
    REQUIRE(ref != nullptr);
    // Chain mode is what makes the invocation one C frame. If this were false the rest of the
    // case would be testing the old seam and passing by luck.
    REQUIRE(ref->engine().chain_mode());

    std::vector<std::string> trace;
    net.module(probe)->process(net.module(probe)->root())->engine().trace =
        [&trace](std::string_view what, std::string_view name) {
            trace.emplace_back(std::string(what) + ":" + std::string(name));
        };

    REQUIRE(net.run_until(SimTime::from_seconds(20)));
    CHECK(net.errors().empty());
    CHECK(ref->driver_errors().empty());

    // `carry` writes 2*code, read out of a temporary the PREVIOUS state wrote; `drop` writes -1.
    // A seam that gave `carry` its own frame would write TPROBEC_UNSET instead, so this is an
    // assertion about the frame rather than about the arithmetic.
    std::vector<double> expected;
    for (int i = 0; i < chain_probe_code_count; ++i)
        expected.push_back(chain_probe_codes[i] > 0 ? 2.0 * chain_probe_codes[i] : -1.0);
    const std::vector<double> got = carried(net, probe);
    REQUIRE(got.size() == expected.size());
    for (std::size_t i = 0; i < got.size(); ++i) {
        INFO("sample " << i);
        CHECK(same_bits(got[i], expected[i]));
    }

    // The state variables the generated code kept while doing it are NOT read back here: the end
    // of the run calls the model's termination block, whose one statement frees the state block,
    // so `svar` after a run is nullptr by design (ref/src/sink.pr.c ends the same way). What the
    // counts would have said the series above already says.
    int want_carries = 0;
    for (int i = 0; i < chain_probe_code_count; ++i)
        if (chain_probe_codes[i] > 0) ++want_carries;
    CHECK(std::count_if(got.begin(), got.end(), [](double v) { return v > 0; }) == want_carries);
    CHECK(std::none_of(got.begin(), got.end(), [](double v) { return same_bits(v, kUnset); }));
    CHECK(ref->state_block() == nullptr);

    // One invocation per interrupt, begsim included -- the forced chain inside each of them is
    // not an invocation of its own, which is the point.
    CHECK(ref->engine().invocations() == 1 + static_cast<std::uint64_t>(chain_probe_code_count));
    // ONE call into the generated function per invocation, chain and all. This is the
    // measurement the change was made for: under the block dispatch it replaced, the begsim
    // invocation alone took three calls (init enter, init exit, wait enter) and every interrupt
    // took three more.
    CHECK(ref->generated_calls() == ref->engine().invocations());
    CHECK(ref->engine().state_name() == "wait");
    CHECK(ref->engine().ambiguous_transitions() == 0);
    // The engine's own trace still reports every phase of the chain, because the generated code
    // reports each one as it starts: begsim runs init, leaves it, transitions and blocks in wait.
    REQUIRE(trace.size() >= 5);
    CHECK(trace[0] == "enter:init");
    CHECK(trace[1] == "exit:init");
    CHECK(trace[2] == "trans:tr_2");
    CHECK(trace[3] == "enter:wait");
    CHECK(trace[4] == "block:wait");
    // The first self interrupt carries code 3, so the chain is wait -> carry -> wait.
    REQUIRE(trace.size() >= 11);
    CHECK(trace[5] == "exit:wait");
    CHECK(trace[6] == "trans:tr_0");
    CHECK(trace[7] == "enter:carry");
    CHECK(trace[8] == "exit:carry");
    CHECK(trace[9] == "trans:tr_3");
    CHECK(trace[10] == "enter:wait");
}

TEST_CASE("the engine still chooses: a table that disagrees with the generated code fails",
          "[refport][pr][chain]") {
    SECTION("a transition target the table reads differently") {
        Network net({.seed = 1});
        const ObjId probe = build(net, wrong_target_model());
        refport::RefProcess* ref = ref_of(net, probe);
        REQUIRE(ref != nullptr);
        REQUIRE(net.run_until(SimTime::from_seconds(20)));
        // The generated code is about to `goto` state2_enter_exec; the table says the engine's
        // chosen transition goes to `drop`. That is reported, not resolved.
        CHECK_FALSE(ref->driver_errors().empty());
        CHECK(mentions(ref->driver_errors(), "the engine's table sends it to"));
        CHECK_FALSE(net.errors().empty());
    }
    SECTION("a forced state the table calls unforced") {
        Network net({.seed = 1});
        const ObjId probe = build(net, wrong_forced_model());
        refport::RefProcess* ref = ref_of(net, probe);
        REQUIRE(ref != nullptr);
        REQUIRE(net.run_until(SimTime::from_seconds(20)));
        // The engine ends the invocation at `carry`; the generated code runs its exit executives
        // and transitions on, in the same call. The engine refuses the phase that follows the
        // blocking state rather than quietly accepting a second resting point.
        CHECK_FALSE(net.errors().empty());
        CHECK(reported(net, "in the invocation that blocked in it"));
    }
}

TEST_CASE("the chained model is bit-identical across thread counts", "[refport][pr][determinism]") {
    // Widening the step changes how many times control crosses the C boundary inside one
    // invocation; it must not change when control returns to the kernel. Two partitions, each
    // with its own probe, over 1/2/4/8 worker threads.
    auto run = [](unsigned threads) {
        NetworkConfig cfg;
        cfg.seed = 1;
        cfg.partitions = 2;
        cfg.threads = threads;
        Network net(cfg);
        (void)net.models().add("probe", [] {
            return std::unique_ptr<Process>(std::make_unique<refport::RefProcess>(good_model()));
        });
        std::vector<ObjId> modules;
        for (int p = 0; p < 2; ++p) {
            const ObjId node = *net.add_node("n" + std::to_string(p), static_cast<kernel::PartitionId>(p));
            ModuleAttrs a;
            a.process_model = "probe";
            modules.push_back(*net.add_module(node, "probe", ModuleKind::Processor, a));
        }
        REQUIRE(net.run_until(SimTime::from_seconds(20)));
        CHECK(net.errors().empty());
        std::vector<Sample> all;
        for (ObjId m : modules) {
            const std::vector<Sample>* s = net.local_stat(m, kCarried);
            if (s) all.insert(all.end(), s->begin(), s->end());
        }
        return all;
    };

    const auto expected = run(1);
    REQUIRE_FALSE(expected.empty());
    for (unsigned threads : {2u, 4u, 8u}) {
        const auto got = run(threads);
        INFO("threads " << threads);
        REQUIRE(got.size() == expected.size());
        for (std::size_t i = 0; i < got.size(); ++i) {
            CHECK(got[i].time == expected[i].time);
            CHECK(same_bits(got[i].value, expected[i].value));
        }
    }
}


// Four runs of the same machine, told apart by the interrupt codes the test posts. The first is the
// control; the other three are the three spellings a state with no transition to take has in the
// generated form. The engine's own refusal is already tested in process/tests/test_fsm.cpp; what
// was never executed is the path THROUGH the generated code, where `op_netlab_fsm_select` hands
// back -1 and the switch the generator emitted has case labels 0..n and no `default:`.
TEST_CASE("a generated state that finds no transition fails the process, in all three forms",
          "[refport][pr][chain]") {
    // One node, one dead_end module, and the codes the test chooses to post.
    struct Run {
        Network net{NetworkConfig{.seed = 1}};
        ObjId module = kInvalidObjId;
        refport::RefProcess* ref = nullptr;
    };
    auto start = [](Run& r, std::initializer_list<int> codes) {
        (void)r.net.models().add("de", [] {
            return std::unique_ptr<Process>(std::make_unique<refport::RefProcess>(dead_end_model()));
        });
        const ObjId node = *r.net.add_node("n");
        ModuleAttrs a;
        a.process_model = "de";
        r.module = *r.net.add_module(node, "de", ModuleKind::Processor, a);
        r.ref = ref_of(r.net, r.module);
        REQUIRE(r.ref != nullptr);
        REQUIRE(r.ref->engine().chain_mode());
        double at = 1.0;
        for (int code : codes) {
            REQUIRE(r.net.post_remote(r.module, SimTime::from_seconds(at), code));
            at += 1.0;
        }
        REQUIRE(r.net.run_until(SimTime::from_seconds(10)));
    };

    SECTION("the control: a code the switch has a case for goes on working") {
        Run r;
        start(r, {dead_end_code_park});
        CHECK(r.net.errors().empty());
        CHECK(r.ref->driver_errors().empty());
        CHECK_FALSE(r.ref->engine().failed());
        CHECK(r.ref->engine().state_name() == "park");
        CHECK(reached(r.net, r.module) == std::vector<double>{dead_end_reached_park});
    }

    SECTION("FSM_TRANSIT_SWITCH with no FSM_DFLT_COND: -1 matches no case") {
        Run r;
        start(r, {dead_end_code_none});
        // `gate` evaluated three conditions and all three were false. The engine has no default to
        // fall back on, so it refuses, and the state it names is the one the generated code was in.
        CHECK(r.ref->engine().failed());
        CHECK_FALSE(r.net.errors().empty());
        CHECK(reported(r.net, "state 'gate' has no transition for this interrupt"));
        // Nothing was entered after `gate`, so the statistic carries no sample at all.
        CHECK(reached(r.net, r.module).empty());
        // Not the ambiguity count's business: zero true conditions is a different failure from more
        // than one, and finding K11 keeps the second non-fatal. This must not be counted as one.
        CHECK(r.ref->engine().ambiguous_transitions() == 0);
    }

    SECTION("FSM_TRANSIT_ONLY with a false condition returns without blocking") {
        Run r;
        // Into `only` first, then a code its one condition is false for.
        start(r, {dead_end_code_only, dead_end_code_none});
        CHECK(r.ref->engine().failed());
        CHECK_FALSE(r.net.errors().empty());
        CHECK(reported(r.net, "state 'only' has no transition for this interrupt"));
        // It did reach `only` and record it: the failure is on the way OUT, one interrupt later.
        CHECK(reached(r.net, r.module) == std::vector<double>{dead_end_reached_only});
    }

    SECTION("FSM_TRANSIT_MISSING: a state the table gives no way out of") {
        Run r;
        start(r, {dead_end_code_dead});
        CHECK(r.ref->engine().failed());
        CHECK_FALSE(r.net.errors().empty());
        CHECK(reported(r.net, "state 'dead' has no transition for this interrupt"));
        // `dead` is forced: its enter executives ran, and the dead end is reached in the same
        // invocation, so the sample it wrote is there and the one `park` would have written is not.
        CHECK(reached(r.net, r.module) == std::vector<double>{dead_end_reached_dead});
    }
}

// The reference does the same thing, and this records where it says so. `FSM_TEST_LOGIC(st)` calls
// `sim_pro_err_transit (st, _op_num_true_cond)` whenever the count is not exactly one
// (kernel_include/p_fsm_dec.h:292-294) -- zero included, not only "more than one", which is the
// half finding K11's quote covered -- and the generator emits FSM_TRANSIT_MISSING(st), which is
// `sim_pro_err_transit (st, 0)`, for a state with no way out at all. So failing the process on
// zero is agreement with the reference, where failing it on more than one would be the divergence
// K11 records that we keep on purpose. The four sections above are what executes that agreement.
