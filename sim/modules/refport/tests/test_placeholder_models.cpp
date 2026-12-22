// The reference's three one-state placeholder process models -- ip/ip_system_management.pr.c,
// ip/router_security.pr.c and ip/legacy_protocols.pr.c -- compiled into this product, registered
// under their own names and driven by netlab::process::FsmEngine.
//
// PROVENANCE: ours. Nothing here is copied from the reference. What the cases assert is what the
// reference's files DO, read out of their own text, and the line numbers name where.
//
// WHY THREE 200-LINE FILES WITH NO CODE IN THEM ARE WORTH A TEST. Between them 145, 134 and 18 of
// the library's 401 devices carry a module under one of these names, so every one of those devices
// is blocked on a model that does nothing. "Does nothing" is nevertheless two different machines:
//
//   * `st_0` with a `default` transition back to itself (ip_system_management.pr.c:109 and
//     router_security.pr.c:109, FSM_TRANSIT_FORCE (0, ..., "default", "", "st_0", "st_0", ...)).
//     It absorbs every interrupt it is ever sent.
//   * `n/a` with NO transition (legacy_protocols.pr.c:109, FSM_TRANSIT_MISSING ("n/a")). The first
//     interrupt runs the (empty) enter executives and blocks. The second has nowhere to go, and
//     kernel_include/p_fsm_dec.h:297-298 makes that `sim_pro_err_transit (st_name_str, 0)` -- the
//     reference stops the run.
//
// A hand-written stand-in would most naturally be one idle state that swallows everything, which
// is right for two of the three and silently wrong for the third. The cases below drive the real
// generated code both ways.
#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "netlab/process/kp.hpp"
#include "netlab/process/module.hpp"
#include "netlab/refport/ref_process.hpp"

using namespace netlab;
using namespace netlab::process;

namespace {

ObjId g_target = kInvalidObjId;
int g_kicks = 0;

// Sends `g_kicks` remote interrupts to `g_target`, one per simulated second starting at t=1. The
// placeholders have `begsim intrpt` off and no stream or statistic wire reaches them in any device,
// so in the library they are never entered; something has to kick one for it to run at all.
class Kicker final : public Process {
public:
    const FsmDef& fsm() const override {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "test_kicker";
            d.initial = "kick";
            d.states = {{"kick", true, "kick", "", "schedule the remote interrupts"},
                        {"idle", false, "", "", "nothing more"}};
            d.transitions = {{"kick", "idle", "default", "", "tr_0"}, {"idle", "idle", "", "", "tr_1"}};
            d.intrpts.begsim = true;
            return d;
        }();
        return def;
    }
    void bind(Binder& b) override { b.exec("kick", &Kicker::kick); }

private:
    void kick() {
        for (int i = 0; i < g_kicks; ++i)
            REQUIRE(kp::op_intrpt_schedule_remote(1.0 + i, 100 + i, g_target).has_value());
    }
};

struct Ran {
    std::string state;
    std::uint64_t invocations = 0;
    std::uint64_t calls = 0;
    std::vector<std::string> driver_errors;
    std::vector<std::string> net_errors;
};

Ran run(const char* model, int kicks) {
    Ran r;
    Network net({.seed = 1});
    REQUIRE(refport::register_ref_models(net.models()).has_value());
    REQUIRE(net.models()
                .add("test_kicker", [] { return std::unique_ptr<Process>(std::make_unique<Kicker>()); })
                .has_value());
    const ObjId node = *net.add_node("router");
    ModuleAttrs a;
    a.process_model = model;
    const ObjId mod = *net.add_module(node, model, ModuleKind::Processor, a);
    a.process_model = "test_kicker";
    (void)net.add_module(node, "kicker", ModuleKind::Processor, a);
    g_target = mod;
    g_kicks = kicks;

    ProcessorModule* m = net.module(mod);
    REQUIRE(m != nullptr);
    Process* p = m->process(m->root());
    REQUIRE(p != nullptr);
    auto* rp = dynamic_cast<refport::RefProcess*>(p);
    REQUIRE(rp != nullptr);

    // `final` false: the termination block frees the state block (the generated
    // _op_<model>_terminate is `Vos_Poolmem_Dealloc (op_sv_ptr)` and nothing else).
    (void)net.run_until(SimTime::from_seconds(10.0), false);
    r.state = std::string(p->engine().state_name());
    r.invocations = p->engine().invocations();
    r.calls = rp->generated_calls();
    r.driver_errors = rp->driver_errors();
    for (const auto& e : net.errors()) r.net_errors.push_back(e.message);
    g_target = kInvalidObjId;
    return r;
}

}  // namespace

TEST_CASE("the three placeholder tables are the reference's own machines", "[refport][pr][placeholder]") {
    for (const refport::RefModel* m : {&refport::ip_system_management_model(), &refport::router_security_model()}) {
        const FsmDef& d = *m->def;
        INFO(d.model);
        REQUIRE(d.states.size() == 1);
        CHECK(d.states[0].name == "st_0");
        CHECK_FALSE(d.states[0].forced);
        REQUIRE(d.transitions.size() == 1);
        CHECK(d.transitions[0].from == "st_0");
        CHECK(d.transitions[0].to == "st_0");
        CHECK(d.transitions[0].condition == "default");
        CHECK(d.state_vars.empty());
        CHECK_FALSE(d.intrpts.begsim);
    }
    const FsmDef& l = *refport::legacy_protocols_model().def;
    REQUIRE(l.states.size() == 1);
    CHECK(l.states[0].name == "n/a");
    CHECK_FALSE(l.states[0].forced);
    CHECK(l.transitions.empty());  // FSM_TRANSIT_MISSING ("n/a"), legacy_protocols.pr.c:109
    CHECK_FALSE(l.intrpts.begsim);
}

TEST_CASE("with begsim off and nothing wired in, a placeholder is never entered",
          "[refport][pr][placeholder]") {
    // This is the whole of what these three do inside any device in the library.
    for (const char* model : {"ip_system_management", "router_security", "legacy_protocols"}) {
        INFO(model);
        const Ran r = run(model, 0);
        CHECK(r.invocations == 0);
        CHECK(r.calls == 0);
        CHECK(r.driver_errors.empty());
        CHECK(r.net_errors.empty());
    }
}

TEST_CASE("ip_system_management and router_security absorb every interrupt", "[refport][pr][placeholder]") {
    for (const char* model : {"ip_system_management", "router_security"}) {
        INFO(model);
        const Ran r = run(model, 5);
        // The first interrupt enters st_0 and blocks; each of the other four leaves through the
        // exit executives, takes `default` back to st_0 and blocks again (:98-109).
        CHECK(r.invocations == 5);
        CHECK(r.calls == 5);  // one call of the generated function per invocation
        CHECK(r.state == "st_0");
        CHECK(r.driver_errors.empty());
        CHECK(r.net_errors.empty());
    }
}

TEST_CASE("legacy_protocols takes one interrupt and has no way out for a second",
          "[refport][pr][placeholder]") {
    {
        const Ran r = run("legacy_protocols", 1);
        CHECK(r.invocations == 1);
        CHECK(r.state == "n/a");
        CHECK(r.driver_errors.empty());
        CHECK(r.net_errors.empty());
    }
    {
        // legacy_protocols.pr.c:109 is FSM_TRANSIT_MISSING ("n/a"), which the reference's kernel
        // turns into sim_pro_err_transit ("n/a", 0) and a stopped run. Here the engine reports it
        // by name; what must NOT happen is that the interrupt is swallowed.
        const Ran r = run("legacy_protocols", 2);
        CHECK(r.calls == 2);
        REQUIRE_FALSE(r.net_errors.empty());
        bool named = false;
        for (const std::string& e : r.net_errors)
            if (e.find("n/a") != std::string::npos) named = true;
        CHECK(named);
    }
}
