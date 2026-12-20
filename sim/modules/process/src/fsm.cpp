#include "netlab/process/fsm.hpp"

#include <map>

namespace netlab::process {

std::string_view to_string(FsmErrc e) {
    switch (e) {
        case FsmErrc::UnknownState: return "unknown state";
        case FsmErrc::UnknownInitial: return "unknown initial state";
        case FsmErrc::DuplicateState: return "duplicate state";
        case FsmErrc::DuplicateDefault: return "duplicate default transition";
        case FsmErrc::UnboundExecutive: return "unbound executive";
        case FsmErrc::UnboundCondition: return "unbound condition";
        case FsmErrc::NoStates: return "no states";
        case FsmErrc::NoTransition: return "no transition condition true";
        case FsmErrc::ForcedLoop: return "endless forced-state loop";
        case FsmErrc::NotCompiled: return "fsm not compiled";
        case FsmErrc::Failed: return "fsm failed earlier";
        case FsmErrc::ChainBroken: return "the model's own control flow left the table";
    }
    return "?";
}

const std::function<void()>* Binder::find_exec(std::string_view name) const {
    auto it = execs_.find(name);
    return it == execs_.end() ? nullptr : &it->second;
}

const std::function<bool()>* Binder::find_cond(std::string_view name) const {
    auto it = conds_.find(name);
    return it == conds_.end() ? nullptr : &it->second;
}

namespace {
std::unexpected<FsmError> fsm_fail(FsmErrc c, std::string msg) {
    return std::unexpected(FsmError{c, std::move(msg)});
}
}  // namespace

std::expected<FsmEngine, FsmError> FsmEngine::compile(const FsmDef& def, const Binder& b) {
    FsmEngine e;
    e.def_ = &def;
    if (def.states.empty()) return fsm_fail(FsmErrc::NoStates, def.model + ": no states");
    std::map<std::string_view, std::size_t> index;
    for (std::size_t i = 0; i < def.states.size(); ++i) {
        const StateDef& s = def.states[i];
        if (!index.emplace(s.name, i).second)
            return fsm_fail(FsmErrc::DuplicateState, def.model + ": duplicate state '" + s.name + "'");
        CState cs;
        cs.forced = s.forced;
        if (!s.enter_exec.empty()) {
            const auto* f = b.find_exec(s.enter_exec);
            if (!f) return fsm_fail(FsmErrc::UnboundExecutive, def.model + ": enter executive '" + s.enter_exec + "'");
            cs.enter = *f;
        }
        if (!s.exit_exec.empty()) {
            const auto* f = b.find_exec(s.exit_exec);
            if (!f) return fsm_fail(FsmErrc::UnboundExecutive, def.model + ": exit executive '" + s.exit_exec + "'");
            cs.exit = *f;
        }
        e.states_.push_back(std::move(cs));
    }
    if (def.initial.empty()) {
        e.initial_ = 0;
    } else {
        auto it = index.find(def.initial);
        if (it == index.end())
            return fsm_fail(FsmErrc::UnknownInitial, def.model + ": initial state '" + def.initial + "'");
        e.initial_ = it->second;
    }
    for (std::size_t i = 0; i < def.transitions.size(); ++i) {
        const TransitionDef& t = def.transitions[i];
        auto from = index.find(t.from);
        auto to = index.find(t.to);
        if (from == index.end() || to == index.end())
            return fsm_fail(FsmErrc::UnknownState,
                            def.model + ": transition '" + t.name + "' " + t.from + " -> " + t.to);
        CTrans ct;
        ct.from = from->second;
        ct.to = to->second;
        ct.def_index = i;
        if (t.condition == "default") {
            ct.is_default = true;
            CState& cs = e.states_[ct.from];
            if (cs.default_trans >= 0)
                return fsm_fail(FsmErrc::DuplicateDefault, def.model + ": state '" + t.from + "' has two defaults");
            cs.default_trans = static_cast<int>(e.trans_.size());
        } else if (!t.condition.empty()) {
            const auto* c = b.find_cond(t.condition);
            if (!c) return fsm_fail(FsmErrc::UnboundCondition, def.model + ": condition '" + t.condition + "'");
            ct.cond = *c;
        }
        if (!t.executive.empty()) {
            const auto* f = b.find_exec(t.executive);
            if (!f)
                return fsm_fail(FsmErrc::UnboundExecutive, def.model + ": transition executive '" + t.executive + "'");
            ct.exec = *f;
        }
        if (!ct.is_default) e.states_[ct.from].trans.push_back(e.trans_.size());
        e.trans_.push_back(std::move(ct));
    }
    e.cur_ = e.initial_;
    return e;
}

std::string_view FsmEngine::state_name() const {
    if (!def_ || cur_ >= def_->states.size()) return {};
    return def_->states[cur_].name;
}

std::expected<std::size_t, FsmError> FsmEngine::choose(std::size_t st) {
    const CState& cs = states_[st];
    std::size_t chosen = trans_.size();
    unsigned true_count = 0;
    for (std::size_t ti : cs.trans) {
        const CTrans& t = trans_[ti];
        const bool ok = !t.cond || t.cond();
        if (ok) {
            if (true_count == 0) chosen = ti;
            ++true_count;
        }
    }
    // More than one true non-default condition. We take the first in declaration order and count
    // the clash. **That is NOT the reference's behaviour**, and the comment that used to stand here
    // claimed it was -- corrected 2026-12-20 while refuting finding M37, and recorded as finding
    // K11. The reference's generated code evaluates the conditions into a counter and an index
    // (`kernel_include/p_fsm_dec.h:203-213`, `:248-254`), then runs
    // `if (_op_num_true_cond != 1) sim_pro_err_transit (st_name_str, _op_num_true_cond);`
    // (`:292-294`) BEFORE `switch (_op_true_cond_index)` (`:301`), and OPNET's own troubleshooting
    // page says what that call does: "the simulation halts and the following error message is
    // issued: Program Abort: multiple true transitions from state <state_name>"
    // (`doc/modeler/ModelingConcepts/ModelingConcepts-19-4.html`). Were it to reach the switch,
    // `FSM_TEST_COND` overwrites the index, so the LAST true condition would win rather than the
    // first. Making this fatal here is not a one-line change: it fires in ten of our models and
    // 353,373 times in one pass of the test suites (the per-model counts are in K11), so each of
    // those condition sets has to be made exclusive first.
    if (true_count > 1) ++ambiguous_;
    if (true_count > 0) return chosen;
    if (cs.default_trans >= 0) return static_cast<std::size_t>(cs.default_trans);
    return fsm_fail(FsmErrc::NoTransition,
                    def_->model + ": state '" + def_->states[st].name + "' has no transition for this interrupt");
}

std::expected<void, FsmError> FsmEngine::run_from(std::size_t st, bool entering) {
    std::uint64_t steps = 0;
    for (;;) {
        if (entering) {
            const CState& cs = states_[st];
            if (trace) trace("enter", def_->states[st].name);
            if (cs.enter) cs.enter();
            if (!cs.forced) {
                cur_ = st;
                if (trace) trace("block", def_->states[st].name);
                return {};
            }
        }
        if (trace) trace("exit", def_->states[st].name);
        if (states_[st].exit) states_[st].exit();
        auto t = choose(st);
        if (!t) {
            failed_ = true;
            return std::unexpected(t.error());
        }
        const CTrans& tr = trans_[*t];
        if (trace) trace("trans", def_->transitions[tr.def_index].name);
        if (tr.exec) tr.exec();
        st = tr.to;
        cur_ = st;
        entering = true;
        if (++steps > kForcedStepLimit) {
            failed_ = true;
            return fsm_fail(FsmErrc::ForcedLoop, def_->model + ": forced states loop without blocking");
        }
    }
}

// ---- chain mode -----------------------------------------------------------------------------
//
// The engine's step widens from one block to one whole invocation. `run_chain` makes the single
// call; the three callbacks below are what the runner reports back from inside it, and together
// they are the check that the model's own control flow and this table agree. See the chain
// section of fsm.hpp for what the engine still owns and what it has given up.

std::unexpected<FsmError> FsmEngine::chain_fail(FsmErrc c, std::string msg) {
    if (!chain_error_) chain_error_ = FsmError{c, std::move(msg)};
    return std::unexpected(*chain_error_);
}

std::expected<void, FsmError> FsmEngine::chain_enter(std::size_t state) {
    if (chain_error_) return std::unexpected(*chain_error_);
    if (state >= states_.size())
        return chain_fail(FsmErrc::ChainBroken, def_->model + ": entered state " + std::to_string(state) +
                                                    ", which the table does not have");
    if (chain_blocked_)
        return chain_fail(FsmErrc::ChainBroken, def_->model + ": entered '" + def_->states[state].name +
                                                    "' after the invocation had already blocked in '" +
                                                    def_->states[cur_].name + "'");
    if (state != cur_)
        return chain_fail(FsmErrc::ChainBroken, def_->model + ": ran the enter executives of '" +
                                                    def_->states[state].name + "', the engine is at '" +
                                                    def_->states[cur_].name + "'");
    if (trace) trace("enter", def_->states[state].name);
    // An unforced state is where an invocation ends. Nothing else may follow it, and an
    // invocation that does not reach one has not run the machine to a resting point.
    if (!states_[state].forced) {
        chain_blocked_ = true;
        if (trace) trace("block", def_->states[state].name);
    }
    return {};
}

std::expected<void, FsmError> FsmEngine::chain_exit(std::size_t state) {
    if (chain_error_) return std::unexpected(*chain_error_);
    if (state >= states_.size())
        return chain_fail(FsmErrc::ChainBroken, def_->model + ": left state " + std::to_string(state) +
                                                    ", which the table does not have");
    if (chain_blocked_)
        return chain_fail(FsmErrc::ChainBroken, def_->model + ": ran the exit executives of '" +
                                                    def_->states[state].name +
                                                    "' in the invocation that blocked in it");
    if (state != cur_)
        return chain_fail(FsmErrc::ChainBroken, def_->model + ": ran the exit executives of '" +
                                                    def_->states[state].name + "', the engine is at '" +
                                                    def_->states[cur_].name + "'");
    if (trace) trace("exit", def_->states[state].name);
    return {};
}

std::expected<ChainStep, FsmError> FsmEngine::chain_transit(std::size_t state) {
    if (chain_error_) return std::unexpected(*chain_error_);
    if (state >= states_.size())
        return chain_fail(FsmErrc::ChainBroken, def_->model + ": transitions of state " + std::to_string(state) +
                                                    ", which the table does not have");
    if (chain_blocked_)
        return chain_fail(FsmErrc::ChainBroken, def_->model + ": left '" + def_->states[state].name +
                                                    "' in the invocation that blocked in it");
    if (state != cur_)
        return chain_fail(FsmErrc::ChainBroken, def_->model + ": evaluated the transitions of '" +
                                                    def_->states[state].name + "', the engine is at '" +
                                                    def_->states[cur_].name + "'");
    // The choice is the engine's, from this table and the model's own condition values: the same
    // `choose` the driving loop calls, so declaration order, `default` last, first-true-wins and
    // the ambiguity count are unchanged by chain mode.
    auto chosen = choose(state);
    if (!chosen) {
        if (!chain_error_) chain_error_ = chosen.error();
        return std::unexpected(*chain_error_);
    }
    const CState& cs = states_[state];
    ChainStep step;
    step.ordinal = cs.trans.size();  // the default's ordinal: one past the last tested condition
    for (std::size_t k = 0; k < cs.trans.size(); ++k)
        if (cs.trans[k] == *chosen) step.ordinal = k;
    const CTrans& tr = trans_[*chosen];
    step.to = tr.to;
    if (trace) trace("trans", def_->transitions[tr.def_index].name);
    // The transition executive is NOT called here. In chain mode the model runs all three kinds
    // of executive itself, at this point for a transition's; a table that names one the model
    // does not bind is refused by `compile`, which is what keeps the two from both running it.
    cur_ = tr.to;
    if (++chain_steps_ > kForcedStepLimit)
        return chain_fail(FsmErrc::ForcedLoop, def_->model + ": forced states loop without blocking");
    return step;
}

std::expected<void, FsmError> FsmEngine::run_chain(std::size_t st, bool entering) {
    chain_error_.reset();
    chain_blocked_ = false;
    chain_steps_ = 0;
    chain_run_(st, entering);
    if (chain_error_) {
        failed_ = true;
        return std::unexpected(*chain_error_);
    }
    if (!chain_blocked_) {
        failed_ = true;
        return fsm_fail(FsmErrc::ChainBroken,
                        def_->model + ": the invocation that started at the " + (entering ? "enter" : "exit") +
                            " executives of '" + def_->states[st].name +
                            "' returned without blocking in an unforced state");
    }
    return {};
}

std::expected<void, FsmError> FsmEngine::invoke() {
    if (!def_) return fsm_fail(FsmErrc::NotCompiled, "fsm not compiled");
    if (failed_) return fsm_fail(FsmErrc::Failed, def_->model + ": process failed earlier");
    ++invocations_;
    const bool entering = !started_;
    if (entering) {
        started_ = true;
        cur_ = initial_;
    }
    if (chain_run_) return run_chain(cur_, entering);
    return run_from(cur_, entering);
}

}  // namespace netlab::process
