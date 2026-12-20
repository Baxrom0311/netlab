// refport_fsm.cpp -- the driver behind include/opnet_fsm.h.
//
// PROVENANCE: ours. Nothing here is copied from the reference. It implements the op_netlab_fsm_*
// names opnet_fsm.h declares and the three Vos_* names opnet.h declares, over
// netlab::process::FsmEngine.
//
// What it is for: a generated .pr.c is one function whose control flow is the state machine. The
// macros in opnet_fsm.h cut that function into blocks - 2*i for state i's enter executives,
// 2*i+1 for its exit executives - and this file is what decides which block runs when, by
// binding each block to the engine's enter/exit executive of that state and each transition
// condition to the truth value the block recorded.
//
// The engine therefore keeps every guarantee it already had: the per-state ordering
// (enter, block if unforced, exit, conditions in stored order with `default` last, transition
// executive, enter the target), the forced-chain step limit, the ambiguity count and the error
// reporting. The generated code supplies the executives, the conditions and nothing else - its
// own `goto`s are not emitted, and the state it says it would have jumped to is checked against
// the state the engine enters, so a disagreement is caught rather than averaged out.

#include "netlab/refport/ref_process.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <map>
#include <mutex>
#include <string>

#include "netlab/process/kp.hpp"
#include "netlab/process/module.hpp"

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
    unsigned size = 0;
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
    void* obtype = nullptr;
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
    void* const obtype = loaded.obtype;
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
        const int block = static_cast<int>(2 * i);
        if (!s.enter_exec.empty()) b.exec(s.enter_exec, [this, block, i] { run_block(block, i, true); });
        // A forced state has no exit executive of its own here: the engine asks for its enter and
        // exit executives back to back with nothing in between, so the generated code runs both
        // in the one call that block 2*i makes -- in one C frame, exactly as the generated text
        // falls from the first into the second. An unforced state's are in different invocations
        // in the reference too, so they are two calls here as well.
        if (!s.exit_exec.empty()) b.exec(s.exit_exec, [this, block, i] { run_block(block + 1, i, false); });
    }
    // Condition k of a state is the k'th entry of the chain its exit block evaluates, counted in
    // the order the generated FSM_INIT_COND / FSM_TEST_COND sequence tests them -- which is the
    // order the table stores the state's non-default transitions in.
    std::vector<std::size_t> next(def.states.size(), 0);
    for (const np::TransitionDef& t : def.transitions) {
        if (t.condition.empty() || t.condition == "default") continue;
        std::size_t from = def.states.size();
        for (std::size_t i = 0; i < def.states.size(); ++i)
            if (def.states[i].name == t.from) from = i;
        if (from == def.states.size()) continue;  // FsmEngine::compile reports the unknown state
        const std::size_t k = next[from]++;
        b.cond(t.condition, [this, k] { return cond_at(k); });
    }
}

void RefProcess::run_block(int block, std::size_t state_index, bool entering) {
    if (!sv_) {
        fail("no state block: the model never allocated one");
        return;
    }
    // The generated code just told us, through FSM_CASE_TRANSIT or FSM_TRANSIT_FORCE, which state
    // it would have jumped to. The engine has now chosen one independently, from the table and
    // the same condition values. They have to be the same state.
    if (entering && pending_to_ >= 0 && static_cast<std::size_t>(pending_to_) != state_index) {
        fail("the generated code transitioned to state " + std::to_string(pending_to_) + " ('" +
             model_.def->states[static_cast<std::size_t>(pending_to_)].name + "'), the engine entered '" +
             model_.def->states[state_index].name + "'");
    }
    pending_to_ = -1;
    if (entering) {
        conds_valid_ = false;
        conds_.clear();
        dflt_index_ = -1;
    }

    Frame saved = g_frame;
    g_frame.proc = this;
    block_ = block;
    phase_started_ = false;
    model_.invoke();
    const bool started = phase_started_;
    g_frame = saved;
    block_ = -1;

    if (!started)
        fail("block " + std::to_string(block) + " ('" + model_.def->states[state_index].name + "' " +
             (entering ? "enter" : "exit") + " executives) is not a case of the generated block switch");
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
    // The first marker of a block says which phase started. A forced state's block reports its
    // enter executives and then, further down, its exit executives; only the first is the phase
    // the engine asked for.
    if (phase_started_) return;
    phase_started_ = true;
    const int expected = 2 * state_index + (entering ? 0 : 1);
    if (expected != block_)
        fail(std::string("block ") + std::to_string(block_) + " ran '" + (state_name ? state_name : "?") + "' " +
             (entering ? "enter" : "exit") + " executives, which are block " + std::to_string(expected));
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

int RefProcess::driver_select() {
    for (std::size_t i = 0; i < conds_.size(); ++i)
        if (conds_[i] != 0) return static_cast<int>(i);
    // Nothing true and no default. The generated switch then matches no case and falls out of the
    // block switch; the engine reaches the same conclusion from the same values and fails the
    // process with FsmErrc::NoTransition, which is where the diagnostic belongs.
    return -1;
}

void RefProcess::driver_transit(int to_state_index) { pending_to_ = to_state_index; }

void RefProcess::driver_missing(const char* state_name) {
    // FSM_TRANSIT_MISSING: a state the model gives no way out of. The engine will fail the
    // process on the next invocation with NoTransition; nothing is reported here, because
    // reaching the state is legitimate and only leaving it is not.
    (void)state_name;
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

void op_netlab_fsm_transit(int to_state_index) {
    netlab::refport::frame("op_netlab_fsm_transit").driver_transit(to_state_index);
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

VosT_Obtype Vos_Define_Object_Prstate(const char* name, unsigned size) {
    // One per model, leaked on purpose: the reference's kernel defines an object type once and
    // never destroys it, and nothing here is allowed to depend on the order two of them are
    // freed in.
    std::lock_guard lock(netlab::refport::obtype_mutex());
    netlab::refport::obtypes().push_back(netlab::refport::Obtype{size, name ? name : ""});
    return static_cast<VosT_Obtype>(&netlab::refport::obtypes().back());
}

void* Vos_Alloc_Object(VosT_Obtype obtype) {
    auto* t = static_cast<netlab::refport::Obtype*>(obtype);
    if (!t || t->size == 0) return OPC_NIL;
    // Zeroed, because the generated _op_<model>_alloc sets only _op_current_block and leaves
    // every state variable for the model's own INIT state to fill. A model that reads one before
    // then would otherwise read whatever the allocator last held, which is not deterministic.
    return std::calloc(1, t->size);
}

void Vos_Poolmem_Dealloc(void* ptr) {
    if (!ptr) return;
    netlab::refport::RefProcess* p = netlab::refport::g_frame.proc;
    if (p) {
        p->driver_release_sv(ptr);
        return;
    }
    std::free(ptr);
}

}  // extern "C"
