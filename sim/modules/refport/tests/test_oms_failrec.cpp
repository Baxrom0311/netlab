// The reference's own oms_failrec (utilities/oms/oms_failrec.pr.m, C form by op_mko) with its
// support package utilities/oms/oms_failrec_support.ex.c, the one process of the `Failure
// Recovery` utility node; and the animation entry points it reaches, which answer as the
// reference's kernel built without animation does (op_kp_cover.h:172-226).
//
// PROVENANCE: ours. What is asserted is what ref/src/oms_failrec.pr.c and
// ref/src/oms_failrec_support.ex.c say.
//
// What runs: the model's whole init -- the `Failure/Recovery Modeling` test (:109-112), both
// configuration compounds handed to oms_failrec_info_record_init (:131-132), whose first call
// creates the run's schedule and asks for the animation probe (support :80-95), and the per-row
// parse that schedules a call for each named object (support :363-447). What is REFUSED, by
// name: the call itself, which writes the named object's `condition` (support :549-591) -- the
// way the reference fails a node or link. This product's links carry on whatever that attribute
// says, so the write is refused (src/opnet_c_shim.cpp, refuse_condition_write), and
// netlab_refport_refuses_failrec_condition pins that the run stops there in its own name.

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

// The C entry points, declared here as opnet.h declares them (opnet.h cannot be included from C++
// beside the process headers).
extern "C" {
int op_anim_lprobe_anvid(const char* label);
int op_anim_macro_create(const char* name);
void op_anim_macro_close(int macro_id);
void op_anim_ime_nobj_update(int anvid, ...);
int op_anim_igp_line_draw(int anvid, int props, int x1, int y1, int x2, int y2);
int op_anim_igp_text_draw(int anvid, int props, int x, int y, const char* text);
int op_anim_igp_macro_draw(int anvid, ...);
void op_anim_igp_macro_redraw(int anvid, int andid, int mode, ...);
void op_anim_ime_gen_pos(int anvid, double mod_x, double mod_y, int* view_x_ptr, int* view_y_ptr);
}

namespace {

constexpr int kAnvidNone = -4;  // OPC_ANIM_ANVID_NONE, p_an_const.h:447
constexpr int kIdNil = -2;      // OPC_ANIM_ID_NIL = ADPC_ID_NIL, adp_pub.h:27

struct Row {
    std::string name;
    double time;
    std::int64_t status;  // OPC_BOOLINT_DISABLED (0) fails, OPC_BOOLINT_ENABLED (1) recovers
};

struct Run {
    bool ok = false;
    std::vector<std::string> errors;
    std::string state;
    std::uint64_t invocations = 0;
};

// One node holding the Failure Recovery process, and a second node, `target`, for a row to name.
Run run(double until, std::int64_t modeling, const std::vector<Row>& node_rows) {
    Run out;
    Network net({.seed = 1});
    (void)refport::register_ref_models(net.models());
    REQUIRE(net.models().find("oms_failrec") != nullptr);
    const ObjId node = *net.add_node("failrec_node");
    REQUIRE(net.add_node("target").has_value());
    ModuleAttrs a;
    a.process_model = "oms_failrec";
    const ObjId fr = *net.add_module(node, "failrec", ModuleKind::Processor, a);
    net.set_attr(fr, "Failure/Recovery Modeling", AttrValue{modeling});
    if (!node_rows.empty()) {
        auto comp = net.add_compound(fr, "Node Failure/Recovery Configuration");
        REQUIRE(comp.has_value());
        for (const Row& r : node_rows) {
            auto row = net.add_row(*comp);
            REQUIRE(row.has_value());
            net.set_attr(*row, "Name", AttrValue{r.name});
            net.set_attr(*row, "Time", AttrValue{r.time});
            net.set_attr(*row, "Status", AttrValue{r.status});
        }
    }
    out.ok = net.run_until(SimTime::from_seconds(until)).has_value();
    for (const auto& e : net.errors()) out.errors.push_back(e.message);
    ProcessorModule* m = net.module(fr);
    REQUIRE(m != nullptr);
    Process* root = m->process(m->root());
    REQUIRE(root != nullptr);
    out.state = std::string(root->engine().state_name());
    out.invocations = root->engine().invocations();
    return out;
}

}  // namespace

TEST_CASE("the animation entry points answer as the reference's kernel built without animation",
          "[refport][anim]") {
    // A probe or viewer is OPC_ANIM_ANVID_NONE (op_kp_cover.h:185), a macro and a drawing
    // OPC_ANIM_ID_NIL (:182, :187-202); the rest do nothing (:179-224).
    CHECK(op_anim_lprobe_anvid("failure_recovery") == kAnvidNone);
    CHECK(op_anim_macro_create("m") == kIdNil);
    op_anim_macro_close(kIdNil);
    op_anim_ime_nobj_update(kAnvidNone, 3, "link", 0, 768, 0);
    CHECK(op_anim_igp_line_draw(kAnvidNone, 0, 0, 0, 1, 1) == kIdNil);
    CHECK(op_anim_igp_text_draw(kAnvidNone, 0, 0, 0, "x") == kIdNil);
    const int did = op_anim_igp_macro_draw(kAnvidNone, 0, 1, 2);
    CHECK(did == kIdNil);
    op_anim_igp_macro_redraw(kAnvidNone, did, 0, 1);
    // op_anim_ime_gen_pos expands to nothing (:223): the positions it is handed stay as they were.
    int vx = 17, vy = 23;
    op_anim_ime_gen_pos(kAnvidNone, 1.5, 2.5, &vx, &vy);
    CHECK(vx == 17);
    CHECK(vy == 23);
}

TEST_CASE("oms_failrec with its defaults reads two empty schedules and waits", "[refport][pr][oms_failrec]") {
    // Modeling is Enabled by default and both compounds have no row: the init runs both record
    // inits (the first creates the schedule and asks for the probe, which is NONE), schedules
    // nothing, and blocks in `init` for the rest of the run (FSM_TRANSIT_MISSING).
    const Run r = run(10.0, 1, {});
    CHECK(r.ok);
    CHECK(r.errors.empty());
    CHECK(r.state == "init");
    CHECK(r.invocations == 1);
}

TEST_CASE("oms_failrec with modeling disabled reads no row", "[refport][pr][oms_failrec]") {
    // :112 -- everything is inside `if (failrec_modeling == OPC_TRUE)`: a row failing `target` at
    // 1 s is never read, so nothing happens at 1 s.
    const Run r = run(5.0, 0, {{"target", 1.0, 0}});
    CHECK(r.ok);
    CHECK(r.errors.empty());
    CHECK(r.invocations == 1);
}

TEST_CASE("oms_failrec ignores a row that names no object, and acts on one only at its time",
          "[refport][pr][oms_failrec]") {
    SECTION("no object of that name: the record is freed and the row skipped (support :395-399)") {
        const Run r = run(5.0, 1, {{"no_such_node", 1.0, 0}});
        CHECK(r.ok);
        CHECK(r.errors.empty());
    }
    SECTION("a node named at 3 s: before 3 s nothing has been written") {
        const Run r = run(2.5, 1, {{"target", 3.0, 0}});
        CHECK(r.ok);
        CHECK(r.errors.empty());
        CHECK(r.invocations == 1);  // the call at 3 s is the kernel's, not an invocation of the process
    }
}

// Hidden: run by the ctest entry netlab_refport_refuses_failrec_condition, which expects the abort
// at 3 s, when oms_failrec_schedule_action writes the node's `condition` (support :549).
TEST_CASE("oms_failrec fails a node at its time, which is refused by name", "[.failrec_condition_abort]") {
    (void)run(5.0, 1, {{"target", 3.0, 0}});
}
