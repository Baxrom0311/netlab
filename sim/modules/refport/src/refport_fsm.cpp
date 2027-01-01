// refport_fsm.cpp -- the driver behind include/opnet_fsm.h.
//
// PROVENANCE: ours. Nothing here is copied from the reference. It implements the op_netlab_fsm_*
// names opnet_fsm.h declares and the three Vos_* names opnet.h declares, over
// netlab::process::FsmEngine.
//
// What it is for: a generated .pr.c is one function whose control flow is the state machine. The
// macros in opnet_fsm.h cut that function into blocks - 2*i for state i's enter executives,
// 2*i+1 for its exit executives - and this file is what starts an invocation at the right block
// and answers the generated code's questions while it runs.
//
// The engine runs this process in CHAIN MODE (see the chain section of netlab/process/fsm.hpp).
// One call into the generated function is one whole invocation: the generated `goto`s walk the
// forced chain from block to block, so the invocation is a single C frame and the model's
// temporary variables live for it, as they do under the reference's own kernel. What the engine
// keeps is the deciding: `chain_transit` runs its `choose` over its own table and the generated
// chain's condition values, and this file hands the generated switch the ordinal it answered.
// What the engine gives up is driving the blocks, and the checks below are the price of that -
// every phase is reported as it starts and refused if the engine is not at that state, and the
// state the generated code is about to `goto` is checked against the one the table sends it to.

#include "netlab/refport/ref_process.hpp"
#include "struct_fields.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <map>
#include <mutex>
#include <string>

#include "netlab/process/kp.hpp"
#include "netlab/process/module.hpp"
#include "netlab/refport/ref_state.hpp"
#include "netlab/refport/unimplemented.hpp"

extern "C" {
#include "opnet.h"
}

namespace np = netlab::process;
namespace kp = netlab::process::kp;

namespace netlab::refport {
namespace {

// The process whose generated code is running on THIS thread. One per thread because partitions
// run on different threads and a model's state block must never be another partition's.
struct Frame {
    RefProcess* proc = nullptr;
};
thread_local Frame g_frame;

[[noreturn]] void no_frame(const char* name) {
    std::fprintf(stderr,
                 "netlab: %s was called with no reference process running. A generated .pr.c\n"
                 "        reaches the FSM driver only through RefProcess::run_block; reaching it\n"
                 "        any other way means the model was entered outside the engine.\n",
                 name);
    std::abort();
}

RefProcess& frame(const char* name) {
    if (!g_frame.proc) no_frame(name);
    return *g_frame.proc;
}

// One obtype per model: what _op_<model>_init hands back and _op_<model>_alloc is called with.
// The reference's Vos object type is opaque to model code -- it only ever passes it straight
// back -- so it holds the one thing the allocator needs.
struct Obtype {
    std::size_t size = 0;
    std::string name;
};

// Obtypes are never destroyed, as the reference's are not: a model defines its state-block type
// once and the type outlives every process of it. They live in a deque rather than on the raw
// heap so that "never destroyed" does not mean "leaked" -- a deque keeps its elements' addresses
// stable across growth, which is what lets the C side hold a pointer into it.
std::mutex& obtype_mutex() {
    static std::mutex m;
    return m;
}
std::deque<Obtype>& obtypes() {
    static std::deque<Obtype> d;
    return d;
}

// What _op_<model>_init answered, once per model. The reference's kernel calls that entry point
// once when it loads the model, not once per process; calling it per process would define the
// same object type again for every module in the network.
struct ModelInit {
    ::VosT_Poolmem_Class_Desc* obtype = nullptr;
    int init_block = -1;
};
const ModelInit& model_init(const RefModel& model) {
    static std::mutex mu;
    static std::map<const RefModel*, ModelInit> cache;
    std::lock_guard lock(mu);
    auto it = cache.find(&model);
    if (it != cache.end()) return it->second;
    ModelInit entry;
    entry.obtype = model.init(&entry.init_block);
    return cache.emplace(&model, entry).first->second;
}

}  // namespace

// ---- RefProcess ---------------------------------------------------------------------------

RefProcess::RefProcess(const RefModel& model) : model_(model) {
    // _op_<model>_init once per model, as the reference's kernel does: it defines the state-block
    // object type and names the block the machine starts at. The block is checked against the
    // table rather than trusted, because the two come from different parts of the same generated
    // file and a mismatch would mean the table was read wrong.
    const ModelInit& loaded = model_init(model_);
    const int init_block = loaded.init_block;
    ::VosT_Poolmem_Class_Desc* const obtype = loaded.obtype;
    if (!obtype) {
        fail("_op_" + std::string(model_.name) + "_init returned no object type");
        return;
    }
    if (init_block < 0 || init_block % 2 != 0) {
        fail("initial block " + std::to_string(init_block) + " is not a state's enter block");
        return;
    }
    const std::size_t initial = static_cast<std::size_t>(init_block / 2);
    if (initial >= model_.def->states.size() ||
        model_.def->states[initial].name != model_.def->initial) {
        fail("initial block " + std::to_string(init_block) + " names state '" +
             (initial < model_.def->states.size() ? model_.def->states[initial].name : std::string("?")) +
             "', the table says '" + model_.def->initial + "'");
        return;
    }
    sv_ = model_.alloc(obtype, init_block);
    if (!sv_) fail("_op_" + std::string(model_.name) + "_alloc returned nothing");
}

RefProcess::~RefProcess() {
    // The generated termination block frees the block with Vos_Poolmem_Dealloc, which calls back
    // into driver_release_sv and clears sv_. If terminate() never ran -- a process destroyed
    // before the end of the run -- the block is still ours to free.
    if (sv_) {
        std::free(sv_);
        sv_ = nullptr;
    }
}

void RefProcess::bind(np::Binder& b) {
    const np::FsmDef& def = *model_.def;
    for (std::size_t i = 0; i < def.states.size(); ++i) {
        const np::StateDef& s = def.states[i];
        // TRIPWIRES, not executives. In chain mode the engine calls no executive at all: the
        // generated code runs every one of them itself, inside the single call an invocation
        // makes. The names are still bound because FsmEngine::compile refuses a table naming an
        // executive nothing bound, and binding them to this is what says, at run time rather
        // than by assertion, that chain mode really is in force.
        if (!s.enter_exec.empty()) b.exec(s.enter_exec, [this, i] { exec_called(i, true); });
        if (!s.exit_exec.empty()) b.exec(s.exit_exec, [this, i] { exec_called(i, false); });
    }
    // Condition k of a state is the k'th entry of the chain its exit block evaluates, counted in
    // the order the generated FSM_INIT_COND / FSM_TEST_COND sequence tests them -- which is the
    // order the table stores the state's non-default transitions in.
    // A condition is bound by NAME, and one name can be a condition of more than one state with a
    // different ordinal in each: ip_encap_v4 tests FROM_TRANSPORT then FROM_NETWORK out of WAIT
    // (ip_encap_v4.pr.c:923-924) and FROM_NETWORK then FROM_TRANSPORT out of STRM_DEMUX
    // (:1058-1059), so the two states number the same two names the opposite way round. Binding a
    // fixed ordinal per name therefore has to be wrong in one of them -- which, measured on this
    // machine 2026-12-20, sent the second transport PDU of a run to DECAP and crashed in the
    // reference's own `op_pk_nfd_access (ip_pkptr, "fields", ...)`. The ordinal is resolved from
    // the state the generated chain is in, at the moment the engine reads the condition.
    std::vector<std::size_t> next(def.states.size(), 0);
    std::map<std::string, std::map<std::size_t, std::size_t>> ordinals;
    for (const np::TransitionDef& t : def.transitions) {
        if (t.condition.empty() || t.condition == "default") continue;
        std::size_t from = def.states.size();
        for (std::size_t i = 0; i < def.states.size(); ++i)
            if (def.states[i].name == t.from) from = i;
        if (from == def.states.size()) continue;  // FsmEngine::compile reports the unknown state
        ordinals[t.condition][from] = next[from]++;
    }
    for (const auto& entry : ordinals) {
        b.cond(entry.first, [this, cond_name = entry.first, per_state = entry.second] {
            const auto it = per_state.find(cur_state_);
            if (it == per_state.end()) {
                fail("condition '" + cond_name + "' is not one of state '" +
                     model_.def->states[cur_state_].name + "' in the table");
                return false;
            }
            return cond_at(it->second);
        });
    }
}

std::function<void(std::size_t, bool)> RefProcess::chain_runner() {
    return [this](std::size_t state, bool entering) { run_invocation(state, entering); };
}

void RefProcess::run_invocation(std::size_t state_index, bool entering) {
    if (!sv_) {
        fail("no state block: the model never allocated one");
        return;
    }
    const int block = static_cast<int>(2 * state_index) + (entering ? 0 : 1);

    Frame saved = g_frame;
    g_frame.proc = this;
    block_ = block;
    phase_started_ = false;
    step_.reset();
    conds_valid_ = false;
    conds_.clear();
    dflt_index_ = -1;
    // Finding K50: decided from the network as built, not from who ran first, so the refusal is
    // the same in every partitioning that would have needed it and at every thread count.
    // Finding K50, the lifetime half: the reference's statics are one set per process and belong
    // to the Network that began while no other was alive (src/ref_state.cpp).
    if (calls_ == 0 && !owns_reference_state(module().network())) {
        static thread_local std::string what;
        what = std::string(model_.name) +
               " in a second Network while another is alive (the reference library's state is one per process)";
        unimplemented(what.c_str());
    }
    if (calls_ == 0 && model_.network_wide_state) {
        const process::ProcessorModule& self = module();
        for (const auto& other : self.network().modules()) {
            if (other->attrs().process_model == model_.name && other->partition() != self.partition()) {
                // Only a layout given by hand gets here: the partitioners of a network built from a
                // document keep a confined model's modules in one partition (process.md 8.3c).
                // Named with both modules, so the user can see which placement broke it.
                static thread_local std::string what;
                what = std::string(model_.name) +
                       " in more than one partition (it keeps network-wide state in file-scope variables): " +
                       self.hname() + " in partition " + std::to_string(self.partition()) + ", " + other->hname() +
                       " in partition " + std::to_string(other->partition());
                unimplemented(what.c_str());
            }
        }
    }
    // One call, one whole invocation: the generated code enters at `block` and its own `goto`s
    // walk the rest of the chain, so every temporary it declares lives until this returns.
    ++calls_;
    // op_sim_end does not return at the C boundary (finding K42), so an invocation can leave
    // through an exception. The frame has to be put back either way: it is thread-local and the
    // next invocation on this thread would otherwise run against this one's. The end is already
    // recorded in Network::end_simulation, so nothing here reports it a second time.
    bool ended = false;
    try {
        model_.invoke();
    } catch (const SimEnded&) {
        ended = true;
    }
    const bool started = phase_started_;
    g_frame = saved;
    block_ = -1;
    if (ended) {
        ++ends_;
        return;
    }

    if (!started)
        fail("block " + std::to_string(block) + " ('" + model_.def->states[state_index].name + "' " +
             (entering ? "enter" : "exit") + " executives) is not a case of the generated block switch");
}

void RefProcess::exec_called(std::size_t state_index, bool entering) {
    fail(std::string("the engine called the ") + (entering ? "enter" : "exit") + " executive of '" +
         model_.def->states[state_index].name +
         "' directly; a generated model is run one invocation at a time and this process is not in "
         "chain mode");
}

bool RefProcess::cond_at(std::size_t k) {
    if (!conds_valid_) {
        fail("condition " + std::to_string(k) + " of '" + cond_state_ +
             "' was read before any block evaluated the chain");
        return false;
    }
    if (k >= conds_.size()) {
        fail("condition " + std::to_string(k) + " of '" + cond_state_ + "' is past the " +
             std::to_string(conds_.size()) + " the generated code evaluated");
        return false;
    }
    return conds_[k] != 0;
}

void RefProcess::fail(std::string message) {
    const std::string text = std::string(model_.name) + ": " + message;
    errors_.push_back(text);
    // Recoverable rather than fatal: the run keeps going and Network::errors() carries the text
    // with the module and the time, which is what a test asserts on.
    (void)kp::op_sim_error(np::SimErrorKind::Recover, text);
}

// ---- what the generated code calls ----------------------------------------------------------

void RefProcess::driver_phase(int state_index, bool entering, const char* state_name) {
    // The FIRST marker of an invocation says which phase the generated code actually started at,
    // and that has to be the block the engine asked for. Every later marker is the chain walking
    // on by itself, and the engine checks each of those against where it thinks the machine is.
    if (!phase_started_) {
        phase_started_ = true;
        const int expected = 2 * state_index + (entering ? 0 : 1);
        if (expected != block_)
            fail(std::string("block ") + std::to_string(block_) + " ran '" + (state_name ? state_name : "?") + "' " +
                 (entering ? "enter" : "exit") + " executives, which are block " + std::to_string(expected));
    }
    // A new phase, so nothing of the last state's condition chain carries over. The conditions of
    // a state are always evaluated after its exit marker, so clearing here is clearing before
    // they are written and never after.
    conds_.clear();
    conds_valid_ = false;
    dflt_index_ = -1;
    step_.reset();
    if (state_index < 0) {
        fail("the generated code reported a negative state index");
        return;
    }
    cur_state_ = static_cast<std::size_t>(state_index);
    const auto r = entering ? engine().chain_enter(cur_state_) : engine().chain_exit(cur_state_);
    // The engine has recorded the error and will report it from invoke(); nothing is added here,
    // because this is the engine's finding about the model rather than the driver's own.
    (void)r;
}

void RefProcess::driver_cond(bool first, bool truth) {
    if (first) {
        conds_.clear();
        dflt_index_ = -1;
    }
    conds_.push_back(truth ? 1 : 0);
    conds_valid_ = true;
}

void RefProcess::driver_dflt() {
    // The default is always true and its ordinal is the one after the last tested condition,
    // which is how the generated chain numbers its FSM_CASE_TRANSIT cases.
    dflt_index_ = static_cast<int>(conds_.size());
    conds_.push_back(1);
    conds_valid_ = true;
}

void RefProcess::driver_logic(const char* state_name) { cond_state_ = state_name ? state_name : ""; }

const np::ChainStep* RefProcess::chain_step() {
    if (step_) return &*step_;
    // The ENGINE chooses, from its own table and the condition values the generated chain just
    // recorded: declaration order, `default` last, first-true-wins and the ambiguity count are
    // all its, exactly as for a model it drives. Nothing here reproduces that logic.
    auto chosen = engine().chain_transit(cur_state_);
    if (!chosen) return nullptr;  // reported by the engine from invoke()
    step_ = *chosen;
    return &*step_;
}

int RefProcess::driver_select() {
    const np::ChainStep* step = chain_step();
    // Nothing true and no default: the generated switch matches no case, falls out of the block
    // switch and returns without blocking, which the engine refuses.
    if (!step) return -1;
    // The ordinal has to be one the generated chain actually has a case for. It cannot be past
    // the conditions the chain evaluated, and it cannot be past the chain's own default, because
    // the generator emits the default last and numbers nothing after it. Either would mean the
    // table carries a transition the generated text does not.
    if (step->ordinal >= conds_.size()) {
        fail("the engine chose transition " + std::to_string(step->ordinal) + " of '" + cond_state_ +
             "', the generated chain evaluated " + std::to_string(conds_.size()) + " conditions");
        return -1;
    }
    if (dflt_index_ >= 0 && step->ordinal > static_cast<std::size_t>(dflt_index_)) {
        fail("the engine chose transition " + std::to_string(step->ordinal) + " of '" + cond_state_ +
             "', past the default the generated chain put at " + std::to_string(dflt_index_));
        return -1;
    }
    return static_cast<int>(step->ordinal);
}

int RefProcess::driver_transit(int to_state_index) {
    const np::ChainStep* step = chain_step();
    if (!step) return 0;
    // THE CHECK THAT KEEPS THE ENGINE HONEST once it is no longer driving the blocks: the state
    // the generated code is about to `goto` and the state the engine's table sends it to are
    // computed from different things -- the generator's own transition argument and our reading
    // of the FSM table -- and they have to be the same state.
    if (to_state_index < 0 || static_cast<std::size_t>(to_state_index) != step->to) {
        fail("the generated code transitions out of '" + model_.def->states[cur_state_].name + "' to state " +
             std::to_string(to_state_index) + ", the engine's table sends it to " + std::to_string(step->to) +
             " ('" + model_.def->states[step->to].name + "')");
        return 0;
    }
    step_.reset();
    return 1;
}

void RefProcess::driver_missing(const char* state_name) {
    // FSM_TRANSIT_MISSING: a state the model gives no way out of. Asking the engine for a
    // transition it has not got is what reports it, with FsmErrc::NoTransition and the state's
    // name, at the moment the generated code reaches the dead end.
    (void)state_name;
    (void)chain_step();
}

void RefProcess::driver_check_sv(void* sv) {
    if (sv != sv_)
        fail("the generated code read a state block at a different address than the one allocated "
             "for this process: op_sim_context_ptr()->_op_mod_state_ptr is wrong");
}

void RefProcess::driver_release_sv(void* sv) {
    if (sv == sv_) sv_ = nullptr;
    std::free(sv);
}

void RefProcess::diagnostic() {
    if (!model_.diagnostic || !sv_) return;
    Frame saved = g_frame;
    g_frame.proc = this;
    model_.diagnostic();
    g_frame = saved;
}

void RefProcess::terminate() {
    if (!model_.terminate || !sv_) return;
    Frame saved = g_frame;
    g_frame.proc = this;
    model_.terminate();
    g_frame = saved;
}

void run_as_current_process(void (*fn)(void*, int), void* arg, int code) {
    // A procedure interrupt runs as the process that scheduled it (finding K8): the process layer
    // makes that process current, and a reference model's procedure then reads its state block
    // through op_sv_ptr, as ams_traf_gen_v3's ams_traf_gen_call_start does
    // (ref/src/ams_traf_gen_v3.pr.c:617). Not an invocation, so the FSM does not advance.
    struct Restore {
        Frame saved;
        ~Restore() { g_frame = saved; }
    } restore{g_frame};
    if (g_frame.proc == nullptr)
        if (process::ProcessorModule* m = process::kp::op_kp_module())
            g_frame.proc = dynamic_cast<RefProcess*>(m->current());
    fn(arg, code);
}

void* RefProcess::svar(std::string_view name) {
    if (!model_.svar || !sv_) return nullptr;
    const std::string key(name);
    void* out = nullptr;
    model_.svar(sv_, key.c_str(), &out);
    return out;
}

}  // namespace netlab::refport

// ---- the C surface opnet_fsm.h declares -----------------------------------------------------

extern "C" {

int op_netlab_fsm_block(void) { return netlab::refport::frame("op_netlab_fsm_block").driver_block(); }

void op_netlab_fsm_enter(int state_index, const char* state_name) {
    netlab::refport::frame("op_netlab_fsm_enter").driver_phase(state_index, true, state_name);
}

void op_netlab_fsm_exit(int state_index, const char* state_name) {
    netlab::refport::frame("op_netlab_fsm_exit").driver_phase(state_index, false, state_name);
}

void op_netlab_fsm_cond(int first, int truth) {
    netlab::refport::frame("op_netlab_fsm_cond").driver_cond(first != 0, truth != 0);
}

void op_netlab_fsm_dflt(void) { netlab::refport::frame("op_netlab_fsm_dflt").driver_dflt(); }

void op_netlab_fsm_logic(const char* state_name) {
    netlab::refport::frame("op_netlab_fsm_logic").driver_logic(state_name);
}

int op_netlab_fsm_select(void) { return netlab::refport::frame("op_netlab_fsm_select").driver_select(); }

int op_netlab_fsm_transit(int to_state_index) {
    return netlab::refport::frame("op_netlab_fsm_transit").driver_transit(to_state_index);
}

void op_netlab_fsm_missing(const char* state_name) {
    netlab::refport::frame("op_netlab_fsm_missing").driver_missing(state_name);
}

void op_netlab_fsm_sv(void* sv) { netlab::refport::frame("op_netlab_fsm_sv").driver_check_sv(sv); }

void* op_netlab_sv_current(void) {
    netlab::refport::RefProcess* p = netlab::refport::g_frame.proc;
    return p ? p->state_block() : nullptr;
}

// ---- Vos_*: the reference's allocator for process state blocks -------------------------------

VosT_Obtype Vos_Define_Object_Prstate(const char* name, std::size_t size) {
    // One per model, leaked on purpose: the reference's kernel defines an object type once and
    // never destroys it, and nothing here is allowed to depend on the order two of them are
    // freed in.
    std::lock_guard lock(netlab::refport::obtype_mutex());
    netlab::refport::obtypes().push_back(netlab::refport::Obtype{size, name ? name : ""});
    return reinterpret_cast<VosT_Obtype>(&netlab::refport::obtypes().back());
}

void* Vos_Alloc_Object(VosT_Obtype obtype) {
    auto* t = reinterpret_cast<netlab::refport::Obtype*>(obtype);
    if (!t || t->size == 0) return OPC_NIL;
    // Zeroed, because the generated _op_<model>_alloc sets only _op_current_block and leaves
    // every state variable for the model's own INIT state to fill. A model that reads one before
    // then would otherwise read whatever the allocator last held, which is not deterministic.
    return std::calloc(1, t->size);
}

void Vos_Poolmem_Dealloc(VosT_Address ptr) {
    if (!ptr) return;
    netlab::refport::RefProcess* p = netlab::refport::g_frame.proc;
    if (p) {
        p->driver_release_sv(ptr);
        return;
    }
    std::free(ptr);
}

}  // extern "C"
