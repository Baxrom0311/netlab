// The reference's own `Plane` (tutorial_req/module/hla/Plane.pr.m, C form by op_mko), the one
// process of the library's `Plane` node.
//
// PROVENANCE: ours. What is asserted is what ref/src/Plane.pr.c says: the forced `init` state keeps
// the parent node's object id and the process blocks in `wait` (:121-139); the model's .pr.m asks
// for a begin-simulation interrupt and a regular interrupt every 1.0 s (src/refport_models.cpp,
// Plane_table), and the regular interrupt's one action, op_ima_obj_pos_get (:153), is refused by
// name in this product. So the model runs, and stops, by name, at 1 s.

#include <catch2/catch_test_macros.hpp>

#include <memory>

#include "netlab/process/module.hpp"
#include "netlab/refport/ref_process.hpp"
#include "opnet.h"

using namespace netlab;
using namespace netlab::process;

namespace {

struct PlaneRun {
    ObjId node = kInvalidObjId;
    ::Objid parent = OPC_OBJID_INVALID;
    std::string state;
    std::uint64_t invocations = 0;
    bool ok = false;
};

PlaneRun run_plane(double seconds) {
    PlaneRun out;
    Network net({.seed = 1});
    REQUIRE(refport::register_ref_models(net.models()).has_value());
    out.node = *net.add_node("plane_node", 0);
    ModuleAttrs a;
    a.process_model = "Plane";
    const ObjId m = *net.add_module(out.node, "plane", ModuleKind::Processor, a);
    out.ok = net.run_until(SimTime::from_seconds(seconds), false).has_value();
    auto* mod = net.module(m);
    REQUIRE(mod != nullptr);
    auto* p = dynamic_cast<refport::RefProcess*>(mod->process(mod->root()));
    REQUIRE(p != nullptr);
    out.state = std::string(p->engine().state_name());
    out.invocations = p->engine().invocations();
    // The state block is freed by the model's termination block at the end of a run that reached
    // it; a run cut short by run_until's bound has not ended, so the block is still there.
    if (void* v = p->svar("parent_id")) out.parent = *static_cast<const ::Objid*>(v);
    return out;
}

}  // namespace

TEST_CASE("Plane keeps its node and waits, until the regular interrupt it asks for", "[refport][plane]") {
    const PlaneRun r = run_plane(0.999);
    CHECK(r.ok);
    CHECK(r.state == "wait");
    CHECK(r.invocations == 1);  // begsim; the first regular interrupt is due at 1.0 s
    CHECK(r.parent == static_cast<Objid>(r.node));
}

// Hidden: run by the ctest entry netlab_refport_refuses_plane_position, which expects the abort.
TEST_CASE("Plane's regular interrupt reaches the refused op_ima_obj_pos_get", "[.plane_abort]") {
    (void)run_plane(1.5);
}
