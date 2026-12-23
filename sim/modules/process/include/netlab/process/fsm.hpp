#pragma once
// The FSM is data: a table of states and transitions whose executives and conditions are
// member functions bound by name. FsmEngine compiles the table once and runs invocations with
// the OPNET observable semantics (see sim/docs/process.md section 2).
#include <cstdint>
#include <expected>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "netlab/core/time.hpp"
#include "netlab/process/types.hpp"

namespace netlab::process {

struct AttrDef {
    std::string name;
    AttrValue default_value;
    std::string units;
    std::string doc;
    // Symbolic values of a numeric attribute: the display string and the number a model reads
    // through op_ima_obj_attr_get. The real simple_source pairs "Infinity" with -1.0, and its
    // code branches on exactly that value, so the mapping is per attribute, not global.
    std::vector<std::pair<std::string, double>> symbols;
};

// A statistic a process model DECLARES, which is not the same thing as one a model registers.
// The declaration carries the DIMENSION: how many indices `op_stat_reg` may use for the name, and
// what `op_stat_dim_size_get` hands a model that wants to size its own table from it.
//
// Provenance: taken from the reference's process model. A `.pr.m` statistic record was decoded on
// 2026-12-20 and reads
//     <name:len32+bytes> <max_dim_size:int32> <unknown:int32> <description strings> <group>
//     <capture mode> <draw style>
// so `ip/ip_dispatch.pr.m` declares "End-to-end Delay (sec)" in group "IP" with 101 and
// "Number of Hops -->" with 0, `tcp/tcp_conn_v3.pr.m` declares every "TCP Connection.*" with 32,
// `applications/gna_ftp_cli.pr.m` 100 and `applications/gna_clsvr_mgr.pr.m` 200. That int32 is
// the number `utilities/oms/oms_dim_stat_support.ex.c:144` and `:146` read into
// `OmsT_Dim_Stat_Desc::max_dim_size` through `op_stat_obj_dim_size_get` / `op_stat_dim_size_get`.
struct StatDef {
    std::string group;  // the part before the dot: "IP", "TCP Connection", "Server Jobs"
    std::string name;   // the part after it: "End-to-end Delay (sec)"
    StatScope scope = StatScope::Local;
    // 0 is the reference's undimensioned statistic, and 0 is also what `oms_dim_stat_register`
    // compares `next_dim_index` against at `oms_dim_stat_support.ex.c:350`, so an undimensioned
    // or undeclared statistic admits NO dimensioned registration at all through that layer.
    int dimension = 0;
    std::string doc;
    // What `op_stat_reg` is called with and what the results file keys on: "Group.Name", or the
    // bare name when the model declares no group. `oms_dim_stat_support.ex.c:135` and `:354`
    // build exactly this string with the same sprintf.
    std::string full_name() const { return group.empty() ? name : group + "." + name; }
};

struct StateDef {
    std::string name;
    bool forced = false;
    // The NAME of the executive the engine binds: `Bindings::find_exec` looks this up, and a name
    // it does not hold fails the model with `FsmErrc::UnboundExecutive`. "" = none.
    std::string enter_exec;
    std::string exit_exec;
    std::string doc;
    // The BODY the user wrote, if this model is authored rather than compiled in. Nothing in the
    // engine reads these: a generator turns them into the methods that `enter_exec`/`exit_exec`
    // then name, which is why the name stays the engine's wiring and the body is only cargo here.
    // Empty on every model this build compiles in, and on every document written before
    // state-table version 2. See sim/docs/model-authoring.md.
    //
    // AT THE END, AND WITH INITIALISERS, ON PURPOSE. Every model compiled into this build fills
    // a `StateDef` positionally, so a field inserted in the MIDDLE silently shifts a model's
    // `doc` string into its `enter_code`. The first draft of this change did exactly that and
    // only `-Werror=missing-field-initializers` caught it. The initialiser is what keeps that
    // warning useful rather than noisy: without it, every one of those call sites would have to
    // be edited to say "no code" in a product where almost no model has any.
    std::string enter_code{};
    std::string exit_code{};
    // WHERE THE EDITOR DRAWS IT: the centre of the state's circle, in the process editor's layout
    // units. Nothing in the engine reads these either - a position is presentation, and it is in
    // the model for the reason `sim/docs/model-authoring.md` 4a gives, which is that an author's
    // arrangement of a machine of any size is knowledge no layout algorithm has.
    //
    // `has_position` false means "nobody has placed this state", and that is a state with a
    // meaning rather than a missing value: `ui::layout_fsm` places such a state itself, so a
    // state added to a machine somebody arranged by hand is laid out by the engine while its
    // neighbours keep what they were given. Every model compiled into this build leaves all
    // three alone, and so does every document written before state-table version 3.
    //
    // AT THE END, for the reason the code blocks above are at the end: positional aggregate
    // initialisation.
    double x{};
    double y{};
    bool has_position{};
};

struct TransitionDef {
    std::string from;
    std::string to;
    std::string condition;  // bound condition name, "default", or "" = unconditional
    std::string executive;  // bound executive name or ""
    std::string name;       // optional label (tr_N)
    // The bodies behind those two names, on an authored model. Same rule as `StateDef`: the
    // engine binds by name and never reads these, they go last, and they carry initialisers.
    std::string condition_code{};
    std::string executive_code{};
};

// Module-level interrupt settings carried by every process model (node editor attributes).
// The defaults are the inherited defaults of the real `.pr.m` attributes: `begsim intrpt` and
// `endsim intrpt` disabled, `failure/recovery intrpts` "disabled", `intrpt interval` disabled,
// priority 0, super priority off (sim/docs/process.md section 1).
struct InterruptSettings {
    bool begsim = false;
    bool endsim = false;
    FailMode failure = FailMode::Disabled;
    FailMode recovery = FailMode::Disabled;
    SimTime interval{};         // 0 = no regular interrupts
    std::int32_t priority = 0;  // higher runs first among simultaneous interrupts
    bool super_priority = false;
};

struct FsmDef {
    std::string model;
    std::string initial;  // state name ("" = first state)
    std::vector<StateDef> states;
    std::vector<TransitionDef> transitions;  // declaration order == evaluation order
    std::vector<AttrDef> attributes;
    // The statistics this model declares, with their dimensions. Empty on a model that declares
    // none, which is every model this build compiles in except the ones whose tests need a
    // ceiling; a statistic absent from the list is undimensioned as far as `op_stat_dim_size_get`
    // is concerned. It is a DECLARATION list, like `attributes` above and unlike `state_vars`:
    // nothing here is generated into code.
    std::vector<StatDef> statistics;
    // Declarations, one per entry, in the form a C++ declaration takes ("int server_busy").
    // They were documentation when nothing could be generated from them; they are now what the
    // generator emits as the members that live for one process (`state_vars`) and the ones that
    // do not (`temp_vars`). Models compiled into this build still only document themselves with
    // them, which is why nothing here validates them as declarations.
    std::vector<std::string> state_vars;
    std::vector<std::string> temp_vars;
    // Model-wide code on an authored model. Four blocks, and they are four because the reference
    // has six places code can live and two of them are already lists above (`state_vars`,
    // `temp_vars`). All empty on a model compiled into this build.
    //
    //   header_block       what the generated unit begins with: includes, types, constants
    //   function_block     the helpers the states call
    //   diagnostic_block   an entry point the KERNEL calls, not the state machine, to print
    //                      whatever this model wants to say about itself when asked
    //   termination_block  an entry point the kernel calls once at the end of the run, for a
    //                      model that has something to free or something final to record
    //
    // The last two are a different kind of thing from the first two: they are called from
    // outside the machine, so the generator emits them as overrides rather than as helpers, and
    // a model may have them with no states at all.
    std::string header_block{};
    std::string function_block{};
    std::string diagnostic_block{};
    std::string termination_block{};
    InterruptSettings intrpts;
    std::uint32_t subqueue_count = 0;  // queue modules
    // Commands a transmitter running this model takes through op_ima_obj_command, each with the
    // remote-interrupt code it arrives as. The reference's `abort` on a transmitter channel
    // (ethcoax/eth_mac_v2.pr.m, TX_ABORT) is the one this tree declares.
    std::vector<std::pair<std::string, int>> commands;
    std::string doc;
};

enum class FsmErrc {
    UnknownState,
    UnknownInitial,
    DuplicateState,
    DuplicateDefault,
    UnboundExecutive,
    UnboundCondition,
    NoStates,
    NoTransition,
    ForcedLoop,
    NotCompiled,
    Failed,  // invoked after an earlier error
    // Chain mode only (see FsmEngine's chain section): the model ran a phase of the machine the
    // engine was not at, or left an invocation without blocking in an unforced state. The table
    // and the model's own control flow have disagreed, which is the one thing chain mode's
    // checks exist to catch.
    ChainBroken,
};
std::string_view to_string(FsmErrc e);

struct FsmError {
    FsmErrc code;
    std::string message;
};

class Process;

// Collects executives (void()) and conditions (bool()) under names. Methods of the derived
// process class are bound with their `this`; the Binder never outlives the process.
class Binder {
public:
    explicit Binder(Process* self) : self_(self) {}

    template <class D>
    void exec(std::string name, void (D::*fn)()) {
        auto* d = static_cast<D*>(self_);
        execs_[std::move(name)] = [d, fn] { (d->*fn)(); };
    }
    template <class D>
    void cond(std::string name, bool (D::*fn)()) {
        auto* d = static_cast<D*>(self_);
        conds_[std::move(name)] = [d, fn] { return (d->*fn)(); };
    }
    template <class D>
    void cond(std::string name, bool (D::*fn)() const) {
        auto* d = static_cast<D*>(self_);
        conds_[std::move(name)] = [d, fn] { return (d->*fn)(); };
    }
    void exec(std::string name, std::function<void()> fn) { execs_[std::move(name)] = std::move(fn); }
    void cond(std::string name, std::function<bool()> fn) { conds_[std::move(name)] = std::move(fn); }

    const std::function<void()>* find_exec(std::string_view name) const;
    const std::function<bool()>* find_cond(std::string_view name) const;

private:
    Process* self_;
    std::map<std::string, std::function<void()>, std::less<>> execs_;
    std::map<std::string, std::function<bool()>, std::less<>> conds_;
};

// What the engine's table says a transition out of one state is, answered to a chain runner.
// `ordinal` numbers the state's outgoing transitions in the order their conditions are
// evaluated, with the default one past the last of them -- which is the numbering a model whose
// control flow is its own machine already switches on.
struct ChainStep {
    std::size_t ordinal = 0;
    std::size_t to = 0;  // the state the engine entered as a result
};

// Compiled FSM instance (one per process). `def` must outlive the engine (static tables).
class FsmEngine {
public:
    FsmEngine() = default;
    static std::expected<FsmEngine, FsmError> compile(const FsmDef& def, const Binder& b);

    // One invocation: first call enters the initial state; later calls resume the blocked
    // unforced state. Runs until an unforced state blocks or an error occurs.
    std::expected<void, FsmError> invoke();

    bool compiled() const { return def_ != nullptr; }
    bool started() const { return started_; }
    bool failed() const { return failed_; }
    std::size_t state() const { return cur_; }
    std::string_view state_name() const;
    const FsmDef& def() const { return *def_; }
    std::uint64_t invocations() const { return invocations_; }
    // Number of times several non-default conditions were true at once (the first was taken).
    // The reference does not take any of them: it halts the simulation. See `choose` in fsm.cpp
    // and finding K11 in sim/docs/reference-findings.md.
    std::uint64_t ambiguous_transitions() const { return ambiguous_; }

    // Optional trace callback (tests, debugger): what = "enter"/"exit"/"trans"/"block".
    std::function<void(std::string_view what, std::string_view name)> trace;

    static constexpr std::uint64_t kForcedStepLimit = 1'000'000;

    // ---- chain mode ---------------------------------------------------------------------
    //
    // By default the engine DRIVES: it calls one executive, then the next, and a forced chain
    // crossing five states is five calls into the model. A model written as a C++ class does
    // not mind, because what it carries between those calls are its own members.
    //
    // A model whose single function IS its state machine does mind, and the reference's
    // generated process models are all of that shape: their temporary variables are C locals
    // of that one function, so cutting one invocation into a call per block destroys every
    // temporary written while leaving one state and read while entering the next. Measured over
    // the reference's 172 generated models, that is 474 reads in 75 of them
    // (sim/tools/opnet/pr_temp_scope.py).
    //
    // Chain mode is the answer to that, and it is a real trade. `invoke()` makes ONE call to the
    // runner, naming the state and phase to start at; the model sequences the rest of the
    // invocation itself and returns when it blocks. **Between blocks within one invocation the
    // engine stops being the driver and becomes a checker.** What it still owns, and what the
    // checks are for, is everything that decides where the machine goes:
    //
    //   * which transition is taken -- `chain_transit` runs `choose`, so declaration order,
    //     `default` last, first-true-wins and the ambiguity count are the engine's as before,
    //     computed from the model's own condition values through the bound conditions;
    //   * where the machine IS -- `cur_`, and so which block the next invocation starts at;
    //   * the forced-step limit, enforced at every transition, which is why a runner must stop
    //     when `chain_transit` fails rather than continuing on its own;
    //   * that the phase the model ran is the phase the engine is at (`chain_enter`,
    //     `chain_exit`), and that the invocation ended blocked in an unforced state.
    //
    // ACROSS invocations nothing changes: control returns to the caller exactly when an
    // unforced state blocks, so no event moves.
    //
    // The engine never calls an executive in chain mode -- not enter, not exit, not a
    // transition's. A model in chain mode runs all three itself, at the points the non-chain
    // `run_from` loop would have.
    void set_chain_runner(std::function<void(std::size_t state, bool entering)> run) {
        chain_run_ = std::move(run);
    }
    bool chain_mode() const { return static_cast<bool>(chain_run_); }

    // Called by the runner, from inside that one call, as it reaches each point. Every one of
    // them returns the error the runner must stop on; the first error of an invocation is the
    // one `invoke()` reports.
    std::expected<void, FsmError> chain_enter(std::size_t state);
    std::expected<void, FsmError> chain_exit(std::size_t state);
    std::expected<ChainStep, FsmError> chain_transit(std::size_t state);

private:
    struct CTrans {
        std::size_t from = 0, to = 0, def_index = 0;
        std::function<bool()> cond;  // empty = unconditional
        std::function<void()> exec;
        bool is_default = false;
    };
    struct CState {
        std::function<void()> enter, exit;
        bool forced = false;
        std::vector<std::size_t> trans;  // indices into trans_, declaration order
        int default_trans = -1;
    };
    std::expected<std::size_t, FsmError> choose(std::size_t st);
    std::expected<void, FsmError> run_from(std::size_t st, bool entering);
    std::expected<void, FsmError> run_chain(std::size_t st, bool entering);
    // Records the first error of a chain and hands it back, so that every later callback of the
    // same invocation reports the same one and the runner unwinds on whichever it sees first.
    std::unexpected<FsmError> chain_fail(FsmErrc c, std::string msg);

    const FsmDef* def_ = nullptr;
    std::vector<CState> states_;
    std::vector<CTrans> trans_;
    std::size_t initial_ = 0;
    std::size_t cur_ = 0;
    bool started_ = false;
    bool failed_ = false;
    std::uint64_t invocations_ = 0;
    std::uint64_t ambiguous_ = 0;
    // Chain mode. `chain_run_` empty = the engine drives, which is every model but a ported one.
    std::function<void(std::size_t state, bool entering)> chain_run_;
    std::optional<FsmError> chain_error_;
    bool chain_blocked_ = false;
    std::uint64_t chain_steps_ = 0;
};

}  // namespace netlab::process
