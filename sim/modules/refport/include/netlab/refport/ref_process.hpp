#pragma once
// A reference process model -- one of the 172 generated .pr.c files -- compiled into this
// product and driven by netlab::process::FsmEngine.
//
// PROVENANCE: ours. The reference's contribution is the .pr.c under ref/src and the entry-point
// names below, which are its generator's. Everything here is this product's.
//
// The seam is described at length in include/opnet_fsm.h. In short: the FSM_* macros turn the
// generated function into a dispatcher that runs ONE phase of the machine per call, and
// RefProcess binds those phases to the engine's enter/exit executives and conditions, so the
// engine - not the generated code's own `goto`s - is what decides where the machine goes.
#include <cstddef>
#include <string>
#include <vector>

#include "netlab/process/fsm.hpp"
#include "netlab/process/process.hpp"

namespace netlab::refport {

// The six entry points a .pr.c defines, in the reference generator's own spelling, plus the
// state table read out of its FSM_* macros (sim/tools/opnet/pr_fsm_table.py).
//
//   invoke      <model> (OP_SIM_CONTEXT_ARG_OPT)          the block dispatcher
//   init        _op_<model>_init (int* init_block_ptr)    once per model: state-block obtype
//                                                         and the block the machine starts at
//   alloc       _op_<model>_alloc (VosT_Obtype, int)      once per process: the state block
//   terminate   _op_<model>_terminate ()                  termination block; frees the block
//   diagnostic  _op_<model>_diag ()                       diagnostic block
//   svar        _op_<model>_svar (void*, const char*, void**)  a state variable by name
struct RefModel {
    const char* name = nullptr;
    const process::FsmDef* def = nullptr;
    void (*invoke)() = nullptr;
    void* (*init)(int* init_block_ptr) = nullptr;
    void* (*alloc)(void* obtype, int init_block) = nullptr;
    void (*terminate)() = nullptr;
    void (*diagnostic)() = nullptr;
    void (*svar)(void* state, const char* name, void** out) = nullptr;
};

class RefProcess final : public process::Process {
public:
    explicit RefProcess(const RefModel& model);
    ~RefProcess() override;

    RefProcess(const RefProcess&) = delete;
    RefProcess& operator=(const RefProcess&) = delete;

    const process::FsmDef& fsm() const override { return *model_.def; }
    void bind(process::Binder& b) override;
    void diagnostic() override;
    void terminate() override;
    void* svar(std::string_view name) override;

    // The generated model's state-variable block, as _op_<model>_alloc returned it. The engine
    // hands it to the generated code through op_sim_context_ptr()->_op_mod_state_ptr.
    void* state_block() const { return sv_; }

    // Everything the driver found wrong while running this model: a block the generated code
    // does not handle, a transition target the engine and the generated code disagree on, a
    // condition read before the block that computes it ran. Empty is the only acceptable value
    // and the tests assert it; each entry is also reported through op_sim_error (recoverable),
    // so it lands in Network::errors() with the module and the time.
    const std::vector<std::string>& driver_errors() const { return errors_; }

    // ---- called by the extern "C" driver in src/refport_fsm.cpp; not a public API ----
    int driver_block() const { return block_; }
    void driver_phase(int state_index, bool entering, const char* state_name);
    void driver_cond(bool first, bool truth);
    void driver_dflt();
    void driver_logic(const char* state_name);
    int driver_select();
    void driver_transit(int to_state_index);
    void driver_missing(const char* state_name);
    void driver_check_sv(void* sv);
    void driver_release_sv(void* sv);

private:
    void run_block(int block, std::size_t state_index, bool entering);
    bool cond_at(std::size_t k);
    void fail(std::string message);

    const RefModel& model_;
    void* sv_ = nullptr;
    int block_ = -1;             // the block the driver wants the generated code to run
    bool phase_started_ = false;  // did the generated code recognise it?
    std::vector<int> conds_;      // truth values of the chain the last exit block evaluated
    bool conds_valid_ = false;
    int dflt_index_ = -1;
    int pending_to_ = -1;         // the state the generated code says it is going to
    std::string cond_state_;
    std::vector<std::string> errors_;
};

// Registers every reference process model this build compiles in, under the reference's own
// model name, so that a node model naming it finds it.
// Publishes every ported reference model under the reference's own model name, which is what a
// node model from the device library asks for. Returns the registry's answer, because
// ProcessModelRegistry::add REFUSES a duplicate rather than replacing it: if
// netlab::process::models::register_std_models has already published a hand-written model of the
// same name, this would otherwise do nothing at all and say nothing.
process::KpStatus register_ref_models(process::ProcessModelRegistry& reg);

// The models themselves, for tests that want the table without a network.
const RefModel& sink_model();

}  // namespace netlab::refport
