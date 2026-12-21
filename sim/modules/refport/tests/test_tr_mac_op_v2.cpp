// The reference's own generated token-ring MAC, tr/tr_mac_op_v2.pr.c, compiled into this product,
// registered under its own name and driven by netlab::process::FsmEngine.
//
// PROVENANCE: ours. Nothing here is copied from the reference. What the cases assert is what the
// reference's file DOES, read out of its own text, and the line numbers name where.
//
// WHAT THIS IS FOR. Of the twelve states, six evaluate conditions and FOUR OF THOSE SIX CARRY NO
// DEFAULT: `strip`, `await MA`, `ring_reg` and `init`. A state with no default can be reached with
// nothing true, and the two ways a port gets that wrong are opposite -- fall to ordinal 0, which
// silently sends a station down the first branch, or crash. The reference does neither: it stops
// the run, because kernel_include/p_fsm_dec.h:292-294 makes FSM_TEST_LOGIC call
// sim_pro_err_transit for ZERO true conditions exactly as for more than one, and :297-298 gives a
// dedicated FSM_TRANSIT_MISSING for the same purpose. The engine-level case for that is in
// sim/modules/process; this is the MODEL-level one.
//
// WHAT IT FOUND, and it is not what was expected. `init`'s pair is exhaustive by construction and
// the last case drives both of its branches through the real generated code. `ring_reg` and `strip`
// COULD NOT BE DRIVEN, and the reason is neither of the two blockers that were named for this model
// and neither is the missing default: this product creates no link, no point transmitter and no
// point receiver -- netlab::process::ObjType names all of them and
// process/include/netlab/process/types.hpp:38 says "Nothing creates them yet" -- so
// `op_topo_assoc_count (tx_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_LINK)` is zero for every module
// this harness can build. Findings K42 and K43 in sim/docs/reference-findings.md state the measured
// consequence; the case named for it below records it where a reader of this model will look.
#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "netlab/process/module.hpp"
#include "netlab/refport/ref_process.hpp"

using namespace netlab;
using namespace netlab::process;

namespace {

// ref/include/tr_support.h cannot be included from C++: it includes tr_addr_resolve_sup.h, which
// includes the reference's own vos.h, which this product cannot compile as C++ at all (vos.h:1771
// and :1779 carry dynamic exception specifications, removed in C++17). So the one type this file
// needs is restated here, from tr_support.h:36-42 -- four enumerators, the first given the value 0
// explicitly and the rest following. Restating an enum is exactly how a wrong order gets in
// unnoticed, so the first case below checks the value the REFERENCE'S OWN code wrote into the
// variable against kNotConnected rather than trusting the order.
enum MacOperMode : int {
    kShared = 0,
    kSwitched = 1,
    kConnectedToHub = 2,
    kNotConnected = 3,
};

// The indices the table in src/refport_models.cpp gives the states this file names.
constexpr std::size_t kStrip = 2;
constexpr std::size_t kAwaitMa = 5;
constexpr std::size_t kRingReg = 7;
constexpr std::size_t kInit = 9;
constexpr std::size_t kMacNotUsed = 10;

struct Ran {
    std::string state;
    std::vector<std::string> driver_errors;
    std::vector<std::string> net_errors;
    int mode = -1;
    int mode_before_conditions = -1;
    std::uint64_t invocations = 0;
    std::uint64_t ends = 0;        // invocations that left through op_sim_end
    std::uint64_t calls = 0;
};

refport::RefProcess* g_mac = nullptr;
int g_override = -1;
int g_seen_before = -1;

// Writes the MAC's operational mode from INSIDE the run. It has to be done from inside, because
// both of `init`'s invocations happen at simulation time 0: tr_mac_op_v2.pr.c:3128 schedules the
// self interrupt at op_sim_time(), so one run_until(0.0) delivers the begsim interrupt and that
// self interrupt without returning in between. A module added AFTER the MAC has its own begsim
// interrupt already in the queue ahead of the self interrupt the MAC's begsim inserts, so this
// enter block runs between the two -- the only point at which a state variable of `init` can be
// changed before `init`'s conditions read it.
class Poker final : public Process {
public:
    const FsmDef& fsm() const override {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "test_poker";
            d.initial = "poke";
            d.states = {{"poke", true, "poke", "", "write the MAC's operational mode"},
                        {"idle", false, "", "", "nothing more"}};
            d.transitions = {{"poke", "idle", "default", "", "tr_0"},
                             {"idle", "idle", "", "", "tr_1"}};
            d.intrpts.begsim = true;
            return d;
        }();
        return def;
    }
    void bind(Binder& b) override { b.exec("poke", &Poker::poke); }

private:
    void poke() {
        if (g_mac == nullptr) return;
        // Read and written through the generated file's OWN _op_tr_mac_op_v2_svar (:3614-3616),
        // which is how the reference's debugger reaches a state variable, and not by casting the
        // state block to a layout restated here.
        void* v = g_mac->svar("mac_operational_mode");
        if (v == nullptr) return;
        g_seen_before = *static_cast<int*>(v);
        if (g_override >= 0) *static_cast<int*>(v) = g_override;
    }
};

// One bare module running the reference's MAC, with no transmitter and no link. That is the only
// configuration of this model this product can build (K43), and it is a real one:
// tr_mac_op_v2.pr.c:3084-3088 is the branch `init` takes when op_topo_assoc_count finds no link,
// and it is how an unused port on a multi-port device comes up.
Ran run_unconnected(int mode_override) {
    Ran r;
    g_mac = nullptr;
    g_override = mode_override;
    g_seen_before = -1;
    Network net({.seed = 1});
    REQUIRE(refport::register_ref_models(net.models()).has_value());
    REQUIRE(net.models()
                .add("test_poker", [] { return std::unique_ptr<Process>(std::make_unique<Poker>()); })
                .has_value());
    const ObjId node = *net.add_node("station");
    ModuleAttrs a;
    a.process_model = "tr_mac_op_v2";
    const ObjId mac = *net.add_module(node, "tr_mac", ModuleKind::Processor, a);
    a.process_model = "test_poker";
    (void)net.add_module(node, "poker", ModuleKind::Processor, a);

    ProcessorModule* m = net.module(mac);
    REQUIRE(m != nullptr);
    Process* p = m->process(m->root());
    REQUIRE(p != nullptr);
    auto* rp = dynamic_cast<refport::RefProcess*>(p);
    REQUIRE(rp != nullptr);
    g_mac = rp;

    // `final` is false because the end-of-run termination block frees the state block with
    // Vos_Poolmem_Dealloc, and every read below would then be through a freed pointer -- which is
    // how the first attempt at this case read nullptr out of svar and concluded the name was wrong.
    (void)net.run_until(SimTime::from_seconds(1.0), false);

    if (void* v = rp->svar("mac_operational_mode"); v != nullptr) r.mode = *static_cast<int*>(v);
    r.mode_before_conditions = g_seen_before;
    r.state = std::string(p->engine().state_name());
    r.driver_errors = rp->driver_errors();
    r.invocations = p->engine().invocations();
    r.ends = rp->generated_ends();
    r.calls = rp->generated_calls();
    for (const auto& e : net.errors()) r.net_errors.push_back(e.message);
    g_mac = nullptr;
    return r;
}

}  // namespace

TEST_CASE("the table read out of tr_mac_op_v2.pr.c is the reference's own machine",
          "[refport][pr][tr]") {
    const FsmDef& d = *refport::tr_mac_op_v2_model().def;
    REQUIRE(d.model == "tr_mac_op_v2");
    REQUIRE(d.initial == "init");
    REQUIRE(d.states.size() == 12);
    CHECK(d.states[kStrip].name == "strip");
    CHECK(d.states[kAwaitMa].name == "await MA");
    CHECK(d.states[kRingReg].name == "ring_reg");
    CHECK(d.states[kInit].name == "init");
    CHECK(d.states[kMacNotUsed].name == "mac_not_used");
    // `restack` is the only forced state in the whole machine (:3019).
    std::size_t forced = 0;
    for (const auto& s : d.states)
        if (s.forced) ++forced;
    CHECK(forced == 1);
    CHECK(d.states[3].name == "restack");
    CHECK(d.states[3].forced);

    // THE SHAPE THIS FILE EXISTS FOR, asserted rather than described: six states evaluate
    // conditions, and only two of those carry a default.
    std::vector<std::string> with_conditions, with_default;
    for (const auto& t : d.transitions) {
        if (t.condition == "default") {
            with_default.push_back(t.from);
        } else if (!t.condition.empty()) {
            if (with_conditions.empty() || with_conditions.back() != t.from)
                with_conditions.push_back(t.from);
        }
    }
    CHECK(with_conditions ==
          std::vector<std::string>{"repeat", "tx frs", "strip", "await MA", "ring_reg", "init"});
    // `restack`, `mstacks`, `shared`, `switched`, `mac_not_used` and `shared_init` evaluate no
    // conditions at all, so they are not at risk; `repeat` and `tx frs` have both.
    CHECK(with_default == std::vector<std::string>{"repeat", "tx frs", "restack", "mstacks", "shared",
                                                   "switched", "mac_not_used", "shared_init"});
}

TEST_CASE("which of the four defaultless states can be reached with nothing true",
          "[refport][pr][tr]") {
    // Not a run: this is the reading of the reference's own text that says WHERE to drive, and it
    // is asserted here so that a later change to the table has to disagree with it out loud.
    const FsmDef& d = *refport::tr_mac_op_v2_model().def;

    // `init`: `!UNCONNECTED` then `UNCONNECTED` (:3146-3147) -- a condition and its exact negation,
    // so one of the two is always true and the missing default can never be reached. SAFE.
    CHECK(d.transitions[18].from == "init");
    CHECK(d.transitions[18].condition == "!UNCONNECTED");
    CHECK(d.transitions[19].condition == "UNCONNECTED");

    // `await MA`: one condition, `(RCV_FRAME)` (:5's chain). One condition and no default is
    // reachable with nothing true by inspection, and it is the same kind of gap as `strip`'s.
    CHECK(d.transitions[13].from == "await MA");
    CHECK(d.transitions[13].condition == "(RCV_FRAME)");

    // `ring_reg`: `SWITCHED_MODE` then `SHARED_MODE` (:2911-2912), which are
    // `mac_operational_mode == TrC_Mac_Switched` and `== TrC_Mac_Shared` (:76-77). Those are NOT
    // complements: tr_support.h:36-42 declares FOUR values, and `init` lets three of them through,
    // because `!UNCONNECTED` is true for Shared, Switched AND Connected_To_Hub. What makes the pair
    // exhaustive in practice is neither the type nor `init` but an invariant `ring_reg`'s own enter
    // block establishes three hundred lines earlier: :2379 assigns
    // `mac_operational_mode = (mode == OPC_TRUE) ? TrC_Mac_Switched : TrC_Mac_Shared`
    // unconditionally from a boolean attribute, and the only other writes in the file are :2421
    // (Switched), :2450 (Shared) and :3088 (Not_Connected, in `init`, on the branch that goes to
    // `mac_not_used` instead). TrC_Mac_Connected_To_Hub is assigned NOWHERE in any of the
    // reference's 555 sources -- it exists only in the enum. So a port that reorders, short-circuits
    // or early-returns out of that enter block makes a defaultless state reachable, and nothing
    // about the transition table says so.
    CHECK(d.transitions[15].from == "ring_reg");
    CHECK(d.transitions[15].condition == "SWITCHED_MODE");
    CHECK(d.transitions[16].condition == "SHARED_MODE");

    // `strip`: `GO_REPEAT`, `RCV_FRAME`, `FORWARD_TOKEN` (:2's chain), which are
    // `op_intrpt_type () == OPC_INTRPT_SELF && op_intrpt_code () == TRC_I_SET` (:848-862),
    // `== OPC_INTRPT_STRM && op_intrpt_strm () == PHY_IN_STRM` (:900-915) and
    // `== OPC_INTRPT_REMOTE && op_intrpt_code () == TRC_FORWARD_TOKEN` (:1412-1426). Three tests on
    // the current interrupt, with no invariant anywhere that makes one of them hold: the model
    // itself schedules self interrupts with codes TRC_PDU_END (0, :1508) and TRC_STACKS_MOD
    // (2, :2158), and `strip` accepts neither. Unlike `ring_reg` this one has no enter-block
    // invariant behind it at all, so whether it is ever reached with nothing true is a question
    // about event ordering on a running ring and not about this file.
    CHECK(d.transitions[8].from == "strip");
    CHECK(d.transitions[8].condition == "GO_REPEAT");
    CHECK(d.transitions[9].condition == "RCV_FRAME");
    CHECK(d.transitions[10].condition == "FORWARD_TOKEN");
}

TEST_CASE("the reference's token-ring MAC runs its unconnected branch in this product",
          "[refport][pr][tr]") {
    const Ran r = run_unconnected(-1);
    // Two invocations: `init`'s enter block, then the self interrupt it scheduled at :3128, which
    // runs `init`'s exit block and its condition chain.
    CHECK(r.invocations == 2);
    // THE GENERATED CODE'S OWN WRITE, which is what checks the enum restated at the top of this
    // file: :3088 assigns TrC_Mac_Not_Connected, and the value that lands in the state block is 3.
    // If tr_support.h ever numbered them differently this is what fails.
    CHECK(r.mode_before_conditions == kNotConnected);
    CHECK(r.mode == kNotConnected);
    // The defaultless chain of `init` took its SECOND transition, not its first and not a fall to
    // ordinal 0: `!UNCONNECTED` was false and `UNCONNECTED` was true.
    CHECK(r.state == "mac_not_used");
    // Nothing the driver found wrong: every block the engine asked for is a case of the generated
    // switch, every transition target agrees with the table, and no condition was read before the
    // block that computes it ran.
    CHECK(r.driver_errors.empty());
    CHECK(r.net_errors.empty());
}

TEST_CASE("the same defaultless chain takes its FIRST transition, and ring_reg ends the run",
          "[refport][pr][tr]") {
    // The negative half of the case above, and the one that shows the chain is evaluated rather
    // than fixed: with TrC_Mac_Shared written into the state variable between `init`'s enter block
    // and its conditions, `!UNCONNECTED` is true and the machine leaves by ordinal 0 into
    // `ring_reg`.
    //
    // THIS CASE DID NOT RUN UNTIL 2026-12-21 and the reason was finding K42, not the model.
    // `ring_reg`'s enter block reaches :2550,
    //     if (op_topo_assoc_count (tx_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_LINK) == 0)
    //         tr_mac_error ("Error in ring registration.", ...);
    // which is correct reference code resting on op_sim_end not returning. While ours returned,
    // execution carried on into get_next_node_id, whose `Objid next_node_id;` (:1598) is
    // uninitialised and whose own error branch (:1646) returns nothing after tr_mac_error, and the
    // traversal at :2566 never terminated -- measured under gdb as
    // get_next_node_id -> tr_mac_error -> op_sim_end -> Network::end_simulation, forever.
    // op_sim_end does not return at the C boundary any more, so the reference's error path stops
    // where the reference stops it and this is an ordinary case.
    const Ran r = run_unconnected(kShared);

    // The override landed: `init`'s enter block wrote Not_Connected (:3088) and the poker put
    // Shared back before the conditions were read.
    CHECK(r.mode_before_conditions == kNotConnected);
    // Ordinal 0 was taken -- `!UNCONNECTED` was true -- so the machine entered `ring_reg`. It is
    // still there because the invocation that entered it did not finish.
    CHECK(r.state == "ring_reg");
    // Exactly one invocation left through op_sim_end, and it is not the only invocation: `init`
    // ran twice first (begsim, then the self interrupt its enter block schedules).
    CHECK(r.ends == 1);
    CHECK(r.calls > r.ends);
    // The run ended with the reference's own message rather than with a hang or a crash.
    REQUIRE(r.net_errors.empty());
    // Nothing the driver found wrong on the way: every block the engine asked for is a case of
    // the generated switch and every transition target agrees with the table.
    CHECK(r.driver_errors.empty());

    // What made it unreachable is still true and is still the reason the ring half of this
    // machine cannot be driven past its first step: no link type can be created, so the MAC's
    // transmitter cannot be found and no link can be counted from it (finding K43, and
    // process/include/netlab/process/types.hpp:38 in its own words, "Nothing creates them yet").
    // Both answers below are the reference's own "nothing there" answers, and they are what
    // op_topo_assoc_count at :2550 is reporting.
    Network net({.seed = 1});
    const ObjId node = *net.add_node("station");
    ModuleAttrs a;
    a.process_model = "tr_mac_op_v2";
    REQUIRE(refport::register_ref_models(net.models()).has_value());
    const ObjId mac = *net.add_module(node, "tr_mac", ModuleKind::Processor, a);
    CHECK(net.find_child(node, ObjType::PtTx, "tx") == std::nullopt);
    CHECK(net.find_child(node, ObjType::LinkDuplex, "link") == std::nullopt);
    CHECK(net.module(mac) != nullptr);
}
