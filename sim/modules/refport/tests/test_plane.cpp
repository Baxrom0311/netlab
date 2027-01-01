// The reference's own `Plane` (tutorial_req/module/hla/Plane.pr.m, C form by op_mko), the one
// process of the library's `Plane` node, and op_ima_obj_pos_get, the one KP its regular interrupt
// calls.
//
// PROVENANCE: ours. What is asserted of Plane is what ref/src/Plane.pr.c says: the forced `init`
// state keeps the parent node's object id and the process blocks in `wait` (:121-139); the
// model's .pr.m asks for a begin-simulation interrupt and a regular interrupt every 1.0 s
// (src/refport_models.cpp, Plane_table), and the regular interrupt asks for the node's position
// and discards it (:149-155). Until 2026-12-23 that call was refused by name, so the model
// stopped at 1 s; it now runs.
//
// What is asserted of op_ima_obj_pos_get is what the reference answered when measured
// (sim/tools/opnet/probes/geo-pdf/run.txt, one run of NLGQmk.em.c on 2026-12-23): node g1 of a
// degree grid at x 10, y 20, altitude 100 is latitude 20, longitude 10, altitude 100 and geocentric
// (5902526.26075, 1040774.63411, 2181485.53291); a module is refused with a recoverable error,
// OPC_COMPCODE_FAILURE, and nothing written. A node of OUR metre grid is placed by the one rule
// that is ours (src/opnet_c_shim.cpp says it), and a moving node is where its trajectory puts it.

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <memory>
#include <numbers>
#include <string>
#include <vector>

#include "netlab/process/kp.hpp"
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
    std::vector<std::string> errors;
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
    for (const auto& e : net.errors()) out.errors.push_back(e.message);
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

// One answer of op_ima_obj_pos_get.
struct Pos {
    ::Compcode rc = -99;
    double v[6] = {-999, -999, -999, -999, -999, -999};
};
std::vector<std::pair<ObjId, double>> g_ask;  // (object, time) to ask about
std::vector<Pos> g_got;

// Asks op_ima_obj_pos_get about each object of g_ask at its time, through the reference's C
// prototype, from a self interrupt.
class Asker final : public Process {
public:
    const FsmDef& fsm() const override {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "test_pos_asker";
            d.initial = "init";
            d.states = {{"init", true, "init", "", ""}, {"idle", false, "", "ask", ""}};
            d.transitions = {{"init", "idle", "default", "", "tr_0"}, {"idle", "idle", "default", "", "tr_1"}};
            d.intrpts.begsim = true;
            return d;
        }();
        return def;
    }
    void bind(Binder& b) override {
        b.exec("init", &Asker::init);
        b.exec("ask", &Asker::ask);
    }

private:
    void init() {
        for (std::size_t i = 0; i < g_ask.size(); ++i) ::op_intrpt_schedule_self(g_ask[i].second, static_cast<int>(i));
    }
    void ask() {
        if (::op_intrpt_type() != OPC_INTRPT_SELF) return;
        const auto i = static_cast<std::size_t>(::op_intrpt_code());
        Pos p;
        p.rc = ::op_ima_obj_pos_get(static_cast<::Objid>(g_ask[i].first), &p.v[0], &p.v[1], &p.v[2], &p.v[3], &p.v[4],
                                    &p.v[5]);
        g_got[i] = p;
    }
};

struct PosNet {
    std::unique_ptr<Network> net;
    ObjId asker_node = kInvalidObjId, asker = kInvalidObjId;
};
PosNet pos_net() {
    PosNet out;
    out.net = std::make_unique<Network>(NetworkConfig{.seed = 1});
    REQUIRE(refport::register_ref_models(out.net->models()).has_value());
    REQUIRE(out.net->models().add("test_pos_asker", [] { return std::unique_ptr<Process>(std::make_unique<Asker>()); }));
    out.asker_node = *out.net->add_node("asker", 0);
    ModuleAttrs a;
    a.process_model = "test_pos_asker";
    out.asker = *out.net->add_module(out.asker_node, "q", ModuleKind::Processor, a);
    return out;
}
std::vector<Pos> ask(PosNet& n, std::vector<std::pair<ObjId, double>> what, std::vector<std::string>* errors = nullptr) {
    g_ask = std::move(what);
    g_got.assign(g_ask.size(), Pos{});
    REQUIRE(n.net->run_until(SimTime::from_seconds(10.0)).has_value());
    if (errors)
        for (const auto& e : n.net->errors()) errors->push_back(e.message);
    return g_got;
}
bool near(double a, double b, double tol) { return std::abs(a - b) <= tol; }

}  // namespace

TEST_CASE("Plane keeps its node and waits for the regular interrupt it asks for", "[refport][plane]") {
    const PlaneRun r = run_plane(0.999);
    CHECK(r.ok);
    CHECK(r.state == "wait");
    CHECK(r.invocations == 1);  // begsim; the first regular interrupt is due at 1.0 s
    CHECK(r.parent == static_cast<Objid>(r.node));
}

TEST_CASE("Plane takes a regular interrupt every second and asks for its position each time", "[refport][plane]") {
    // Due at 1, 2 and 3 s; run_until(3.5) runs all three. Each asks op_ima_obj_pos_get about the
    // node (:153), which is a node, so nothing is reported.
    const PlaneRun r = run_plane(3.5);
    CHECK(r.ok);
    CHECK(r.errors.empty());
    CHECK(r.state == "wait");
    CHECK(r.invocations == 4);
}

TEST_CASE("op_ima_obj_pos_get answers a degree-grid node as the reference did", "[refport][plane][pos]") {
    PosNet n = pos_net();
    // g1 of the probe: the top subnet's grid unit is degrees (OPC_GRID_UNIT_DEG = 5).
    n.net->set_attr(0, "grid unit", AttrValue{std::int64_t{5}});
    const ObjId g1 = *n.net->add_node("g1", 0);
    n.net->set_attr(g1, "x position", AttrValue{10.0});
    n.net->set_attr(g1, "y position", AttrValue{20.0});
    n.net->set_attr(g1, "altitude", AttrValue{100.0});
    const auto got = ask(n, {{g1, 1.0}});
    CHECK(got[0].rc == OPC_COMPCODE_SUCCESS);
    CHECK(got[0].v[0] == 20.0);
    CHECK(got[0].v[1] == 10.0);
    CHECK(got[0].v[2] == 100.0);
    // The reference printed %.12g; these are its figures to the last digit it printed.
    CHECK(near(got[0].v[3], 5902526.26075, 1e-5));
    CHECK(near(got[0].v[4], 1040774.63411, 1e-5));
    CHECK(near(got[0].v[5], 2181485.53291, 1e-5));
}

TEST_CASE("op_ima_obj_pos_get refuses a module as the reference does", "[refport][plane][pos]") {
    PosNet n = pos_net();
    std::vector<std::string> errors;
    const auto got = ask(n, {{n.asker, 1.0}}, &errors);
    CHECK(got[0].rc == OPC_COMPCODE_FAILURE);
    for (double v : got[0].v) CHECK(v == -999.0);  // nothing written
    REQUIRE(errors.size() == 1);
    const std::string want = "Object (" + std::to_string(n.asker) +
                             ") has incorrect type (processor); node objects are expected.";
    INFO(errors[0]);
    CHECK(errors[0].find(want) != std::string::npos);
}

TEST_CASE("op_ima_obj_pos_get places our metre grid with its corner at 0, 0", "[refport][plane][pos]") {
    PosNet n = pos_net();
    const ObjId a = *n.net->add_node("a", 0);
    const ObjId b = *n.net->add_node("b", 0);
    const ObjId c = *n.net->add_node("c", 0);
    n.net->set_attr(b, "x position", AttrValue{100.0});
    n.net->set_attr(c, "y position", AttrValue{100.0});
    const auto got = ask(n, {{a, 1.0}, {b, 1.0}, {c, 1.0}});
    for (const Pos& p : got) CHECK(p.rc == OPC_COMPCODE_SUCCESS);
    CHECK(got[0].v[0] == 0.0);
    CHECK(got[0].v[1] == 0.0);
    CHECK(got[0].v[3] == 6378137.0);
    // y grows southward, as the reference's metre grid's does: 100 m is 100 / (R pi / 180) degrees.
    CHECK(near(got[2].v[0], -100.0 / (6378137.0 * std::numbers::pi / 180.0), 1e-15));
    CHECK(got[1].v[0] == 0.0);
    CHECK(got[1].v[1] > 0.0);
    // Either way, the two points are 100 m from the first in geocentric x, y, z, to the curvature.
    for (std::size_t k : {std::size_t{1}, std::size_t{2}}) {
        const double d = std::hypot(got[k].v[3] - got[0].v[3], got[k].v[4] - got[0].v[4], got[k].v[5] - got[0].v[5]);
        INFO("node " << k);
        CHECK(near(d, 100.0, 1e-3));
    }
}

// Finding W63: a network that declares where its metre grid's corner is on the earth is answered
// from there, and from the same attributes the radio medium measures its distances with. The
// corner is WLAN-11e_study's (case_wlan_11e.cpp); the figures are netmodel::metre_grid_lat_long's
// rule computed independently (Python, 2026-12-31).
TEST_CASE("op_ima_obj_pos_get places a metre grid at the corner the network declares", "[refport][plane][pos]") {
    PosNet n = pos_net();
    n.net->set_attr(0, "corner latitude", AttrValue{25.11876379690947});
    n.net->set_attr(0, "corner longitude", AttrValue{-53.55189845474614});
    const ObjId a = *n.net->add_node("a", 0);
    n.net->set_attr(a, "x position", AttrValue{100.0});
    n.net->set_attr(a, "y position", AttrValue{100.0});
    const auto got = ask(n, {{a, 1.0}});
    CHECK(got[0].rc == OPC_COMPCODE_SUCCESS);
    CHECK(near(got[0].v[0], 25.11786548162535, 1e-12));
    CHECK(near(got[0].v[1], -53.55090631968282, 1e-12));
}

TEST_CASE("op_ima_obj_pos_get follows a node's trajectory", "[refport][plane][pos]") {
    PosNet n = pos_net();
    const ObjId m = *n.net->add_node("m", 0);
    n.net->set_attr(m, "grid unit", AttrValue{std::string("degrees")});  // a node's own: not its grid
    n.net->set_attr(0, "grid unit", AttrValue{std::string("degrees")});
    auto traj = *n.net->add_compound(m, "trajectory");
    auto row = *n.net->add_row(traj);
    n.net->set_attr(row, "time", AttrValue{4.0});
    n.net->set_attr(row, "x", AttrValue{8.0});
    n.net->set_attr(row, "y", AttrValue{-4.0});
    n.net->set_attr(row, "altitude", AttrValue{40.0});
    // From its own position (0, 0, 0) at t = 0 to (8, -4, 40) at t = 4, then there.
    const auto got = ask(n, {{m, 1.0}, {m, 2.0}, {m, 6.0}});
    CHECK(got[0].v[1] == 2.0);
    CHECK(got[0].v[0] == -1.0);
    CHECK(got[0].v[2] == 10.0);
    CHECK(got[1].v[1] == 4.0);
    CHECK(got[2].v[1] == 8.0);
    CHECK(got[2].v[0] == -4.0);
    CHECK(got[2].v[2] == 40.0);
}
