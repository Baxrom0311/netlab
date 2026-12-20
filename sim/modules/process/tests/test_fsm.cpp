// FsmEngine semantics in isolation: forced/unforced states, executive order, default and
// first-true transitions, errors, forced loops, compile diagnostics.
#include <catch2/catch_test_macros.hpp>
#include <string>
#include <vector>

#include "netlab/process/fsm.hpp"
#include "netlab/process/process.hpp"

using namespace netlab;
using namespace netlab::process;

namespace {

// A process whose executives append their names to a trace and whose conditions are flags.
class Probe final : public Process {
public:
    explicit Probe(FsmDef def) : def_(std::move(def)) {}
    const FsmDef& fsm() const override { return def_; }
    void bind(Binder& b) override {
        for (const char* n : {"e_init", "e_a", "x_a", "e_b", "x_b", "e_c", "x_c", "t_ab", "t_bc", "t_bb", "t_ca"})
            b.exec(n, [this, s = std::string(n)] { trace.push_back(s); });
        b.cond("c1", [this] { return c1; });
        b.cond("c2", [this] { return c2; });
    }
    std::vector<std::string> trace;
    bool c1 = false, c2 = false;
    FsmDef def_;
};

FsmDef chain_def() {
    FsmDef d;
    d.model = "chain";
    d.initial = "init";
    d.states = {{"init", true, "e_init", "", ""}, {"a", true, "e_a", "x_a", ""}, {"b", false, "e_b", "x_b", ""},
                {"c", false, "e_c", "x_c", ""}};
    d.transitions = {{"init", "a", "default", "", "tr_i"},
                     {"a", "b", "", "t_ab", "tr_ab"},
                     {"b", "c", "c1", "t_bc", "tr_bc"},
                     {"b", "b", "default", "t_bb", "tr_bb"},
                     {"c", "a", "", "t_ca", "tr_ca"}};
    return d;
}

struct Compiled {
    Probe p;
    Binder b{&p};
    FsmEngine e;
    explicit Compiled(FsmDef d) : p(std::move(d)) {
        p.bind(b);
        auto r = FsmEngine::compile(p.fsm(), b);
        REQUIRE(r);
        e = std::move(*r);
    }
};

}  // namespace

TEST_CASE("first invocation runs the initial enter executive and falls through forced states") {
    Compiled c(chain_def());
    CHECK(!c.e.started());
    REQUIRE(c.e.invoke());
    CHECK(c.e.started());
    CHECK(c.e.state_name() == "b");
    CHECK(c.p.trace == std::vector<std::string>{"e_init", "e_a", "x_a", "t_ab", "e_b"});
    CHECK(c.e.invocations() == 1);
}

TEST_CASE("an unforced state resumes with its exit executive, then condition, transition, enter") {
    Compiled c(chain_def());
    REQUIRE(c.e.invoke());
    c.p.trace.clear();
    // no condition true: default self-loop
    REQUIRE(c.e.invoke());
    CHECK(c.p.trace == std::vector<std::string>{"x_b", "t_bb", "e_b"});
    CHECK(c.e.state_name() == "b");
    c.p.trace.clear();
    c.p.c1 = true;
    REQUIRE(c.e.invoke());
    CHECK(c.p.trace == std::vector<std::string>{"x_b", "t_bc", "e_c"});
    CHECK(c.e.state_name() == "c");
    c.p.trace.clear();
    // c -> a (forced) -> b: unconditional transition then forced fall-through
    REQUIRE(c.e.invoke());
    CHECK(c.p.trace == std::vector<std::string>{"x_c", "t_ca", "e_a", "x_a", "t_ab", "e_b"});
    CHECK(c.e.state_name() == "b");
    CHECK(c.e.invocations() == 4);
}

TEST_CASE("trace callback reports enter/exit/trans/block in executive order") {
    Compiled c(chain_def());
    std::vector<std::string> t;
    c.e.trace = [&](std::string_view what, std::string_view name) { t.push_back(std::string(what) + ":" + std::string(name)); };
    REQUIRE(c.e.invoke());
    CHECK(t == std::vector<std::string>{"enter:init", "exit:init", "trans:tr_i", "enter:a", "exit:a", "trans:tr_ab",
                                        "enter:b", "block:b"});
}

// REWRITTEN 2026-12-20, finding K11. The title and the body are unchanged in what they assert --
// the behaviour has not changed -- but what they MEAN has. This used to read as the reference's
// rule; it is not. `FSM_TEST_LOGIC` calls `sim_pro_err_transit` whenever the number of true
// conditions is not exactly one (`kernel_include/p_fsm_dec.h:292-294`), and OPNET's own
// troubleshooting page says that halts the simulation with "Program Abort: multiple true
// transitions from state <state_name>". So this test pins a DIVERGENCE we keep on purpose, for the
// reason K11 records: the clash fires in ten of our models and 353,373 times in one pass of the
// suites, and failing the process here would stop every one of them.
TEST_CASE("several true conditions: the first in declaration order wins and is counted (K11)") {
    FsmDef d;
    d.model = "amb";
    d.states = {{"b", false, "e_b", "x_b", ""}, {"c", false, "e_c", "", ""}, {"a", false, "e_a", "", ""}};
    d.transitions = {{"b", "c", "c2", "t_bc", "tr_1"}, {"b", "a", "c1", "t_ab", "tr_2"}, {"b", "b", "default", "", "tr_3"}};
    Compiled c(d);
    REQUIRE(c.e.invoke());  // initial defaults to the first state
    CHECK(c.e.state_name() == "b");
    c.p.c1 = c.p.c2 = true;
    c.p.trace.clear();
    REQUIRE(c.e.invoke());
    CHECK(c.e.state_name() == "c");
    CHECK(c.p.trace == std::vector<std::string>{"x_b", "t_bc", "e_c"});
    CHECK(c.e.ambiguous_transitions() == 1);
}

TEST_CASE("no true condition and no default is an error that fails the process") {
    FsmDef d;
    d.model = "dead";
    d.states = {{"b", false, "e_b", "x_b", ""}, {"c", false, "", "", ""}};
    d.transitions = {{"b", "c", "c1", "", "tr_1"}};
    Compiled c(d);
    REQUIRE(c.e.invoke());
    auto r = c.e.invoke();
    REQUIRE(!r);
    CHECK(r.error().code == FsmErrc::NoTransition);
    CHECK(c.e.failed());
    auto again = c.e.invoke();
    REQUIRE(!again);
    CHECK(again.error().code == FsmErrc::Failed);
}

TEST_CASE("an endless forced cycle is detected") {
    FsmDef d;
    d.model = "loop";
    d.states = {{"a", true, "", "", ""}, {"b", true, "", "", ""}};
    d.transitions = {{"a", "b", "", "", ""}, {"b", "a", "", "", ""}};
    Compiled c(d);
    auto r = c.e.invoke();
    REQUIRE(!r);
    CHECK(r.error().code == FsmErrc::ForcedLoop);
}

TEST_CASE("a forced state without transitions cannot be left") {
    FsmDef d;
    d.model = "stuck";
    d.states = {{"a", true, "e_a", "", ""}};
    Compiled c(d);
    auto r = c.e.invoke();
    REQUIRE(!r);
    CHECK(r.error().code == FsmErrc::NoTransition);
}

TEST_CASE("compile diagnostics") {
    auto compile = [](FsmDef d) {
        Probe p(std::move(d));
        Binder b(&p);
        p.bind(b);
        return FsmEngine::compile(p.fsm(), b);
    };
    FsmDef base = chain_def();

    FsmDef d1 = base;
    d1.transitions.push_back({"a", "nowhere", "", "", "bad"});
    auto r1 = compile(d1);
    REQUIRE(!r1);
    CHECK(r1.error().code == FsmErrc::UnknownState);

    FsmDef d2 = base;
    d2.states[1].enter_exec = "missing";
    auto r2 = compile(d2);
    REQUIRE(!r2);
    CHECK(r2.error().code == FsmErrc::UnboundExecutive);

    FsmDef d3 = base;
    d3.transitions[2].condition = "nope";
    auto r3 = compile(d3);
    REQUIRE(!r3);
    CHECK(r3.error().code == FsmErrc::UnboundCondition);

    FsmDef d4 = base;
    d4.transitions.push_back({"b", "a", "default", "", "dup"});
    auto r4 = compile(d4);
    REQUIRE(!r4);
    CHECK(r4.error().code == FsmErrc::DuplicateDefault);

    FsmDef d5 = base;
    d5.states.push_back({"a", false, "", "", ""});
    auto r5 = compile(d5);
    REQUIRE(!r5);
    CHECK(r5.error().code == FsmErrc::DuplicateState);

    FsmDef d6 = base;
    d6.initial = "zzz";
    auto r6 = compile(d6);
    REQUIRE(!r6);
    CHECK(r6.error().code == FsmErrc::UnknownInitial);

    FsmDef d7;
    d7.model = "empty";
    auto r7 = compile(d7);
    REQUIRE(!r7);
    CHECK(r7.error().code == FsmErrc::NoStates);

    FsmEngine none;
    auto r8 = none.invoke();
    REQUIRE(!r8);
    CHECK(r8.error().code == FsmErrc::NotCompiled);
}

// ---- chain mode -----------------------------------------------------------------------------
//
// The engine's step widens from one block to one whole invocation, and between the blocks of that
// invocation it checks rather than drives. These cases test the API in isolation; what it was
// built for -- a generated reference .pr.c, whose temporaries are C locals of the one call -- is
// tested against a model of that shape in sim/modules/refport/tests.

namespace {

// A runner in the shape a model whose control flow IS its machine has: it starts at the block the
// engine names, reports each phase as it begins, asks the engine for every transition and goes
// where it is told. A generated .pr.c does this with a block switch and `goto`s.
struct ChainRunner {
    FsmEngine* engine = nullptr;
    const FsmDef* def = nullptr;
    std::vector<std::string> phases;
    std::uint64_t calls = 0;
    int enter_offset = 0;     // make the runner claim a state it is not at
    bool never_block = false;  // make the runner return without reaching an unforced state

    void run(std::size_t state, bool entering) {
        ++calls;
        for (;;) {
            if (entering) {
                const std::size_t claim = state + static_cast<std::size_t>(enter_offset);
                if (!engine->chain_enter(claim)) return;
                phases.push_back("enter:" + def->states[state].name);
                if (!def->states[state].forced) return;
                if (never_block) return;
            }
            if (!engine->chain_exit(state)) return;
            phases.push_back("exit:" + def->states[state].name);
            auto step = engine->chain_transit(state);
            if (!step) return;
            phases.push_back("trans:" + std::to_string(step->ordinal));
            state = step->to;
            entering = true;
        }
    }
};

// `e` with `r` installed as its runner. The runner outlives the engine in every case below.
void attach(FsmEngine& e, ChainRunner& r, const FsmDef& def) {
    r.engine = &e;
    r.def = &def;
    e.set_chain_runner([&r](std::size_t state, bool entering) { r.run(state, entering); });
}

}  // namespace

TEST_CASE("chain mode reports the same machine the engine drives, one call per invocation") {
    // The same table twice: once driven block by block, once with the sequencing handed to a
    // runner. The engine's own trace has to be identical, which is what says chain mode changed
    // who calls the blocks and nothing else.
    auto collect = [](bool chained, bool c1) {
        Compiled c(chain_def());
        c.p.c1 = c1;
        std::vector<std::string> seen;
        c.e.trace = [&seen](std::string_view what, std::string_view name) {
            seen.emplace_back(std::string(what) + ":" + std::string(name));
        };
        ChainRunner r;
        if (chained) attach(c.e, r, c.p.fsm());
        for (int i = 0; i < 4; ++i) REQUIRE(c.e.invoke());
        if (chained) CHECK(r.calls == 4);  // four invocations, four calls, chains and all
        CHECK(c.e.ambiguous_transitions() == 0);
        return seen;
    };
    CHECK(collect(true, false) == collect(false, false));
    CHECK(collect(true, true) == collect(false, true));
    CHECK_FALSE(collect(true, false).empty());
}

TEST_CASE("chain mode refuses a runner that runs a phase the engine is not at") {
    Compiled c(chain_def());
    ChainRunner r;
    attach(c.e, r, c.p.fsm());
    r.enter_offset = 1;
    auto first = c.e.invoke();
    REQUIRE(!first);
    CHECK(first.error().code == FsmErrc::ChainBroken);
    CHECK(c.e.failed());
}

TEST_CASE("chain mode refuses an invocation that returns without blocking") {
    Compiled c(chain_def());
    ChainRunner r;
    attach(c.e, r, c.p.fsm());
    r.never_block = true;
    auto first = c.e.invoke();
    REQUIRE(!first);
    CHECK(first.error().code == FsmErrc::ChainBroken);
}

TEST_CASE("the forced-step limit still bites a chain the runner is walking by itself") {
    // Nothing stops a model's own `goto`s but the answer `chain_transit` gives, which is why a
    // runner has to stop when it fails. The limit is what makes that answer eventually come.
    FsmDef d;
    d.model = "loop";
    d.states = {{"a", true, "", "", ""}, {"b", true, "", "", ""}};
    d.transitions = {{"a", "b", "", "", "tr_ab"}, {"b", "a", "", "", "tr_ba"}};
    Compiled c(d);
    ChainRunner r;
    attach(c.e, r, c.p.fsm());
    auto first = c.e.invoke();
    REQUIRE(!first);
    CHECK(first.error().code == FsmErrc::ForcedLoop);
}

TEST_CASE("chain mode hands back the ordinal of the transition its own table chose") {
    // The ordinal numbers a state's outgoing transitions in evaluation order, with the default one
    // past the last tested condition -- which is the numbering a generated model switches on.
    Compiled c(chain_def());
    ChainRunner r;
    attach(c.e, r, c.p.fsm());
    REQUIRE(c.e.invoke());               // init -> a -> b, blocks in b
    c.p.c1 = false;                      // b's only condition false: the default, ordinal 1
    REQUIRE(c.e.invoke());
    CHECK(r.phases.back() == "enter:b");
    CHECK(r.phases[r.phases.size() - 2] == "trans:1");
    c.p.c1 = true;                       // b -> c on condition c1, ordinal 0
    REQUIRE(c.e.invoke());
    CHECK(r.phases[r.phases.size() - 2] == "trans:0");
    CHECK(c.e.state_name() == "c");
}
