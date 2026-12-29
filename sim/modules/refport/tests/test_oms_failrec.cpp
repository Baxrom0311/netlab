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
// parse that schedules a call for each named object (support :363-447) -- and each call, which
// writes the named object's `condition` (support :549-591, :656-695). Before the run the same
// schedules are read into process::Network::fail / recover (src/refport_failrec.cpp,
// src/failrec_prerun.c), so each of those writes agrees with the timeline and is accepted. A
// `condition` write that does not agree is refused by name (src/opnet_c_shim.cpp,
// condition_write_agrees; netlab_refport_refuses_failrec_condition), and a schedule the timeline
// cannot hold is refused before the run (netlab_refport_refuses_failrec_same_instant).

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <format>
#include <memory>
#include <string>
#include <tuple>
#include <variant>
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
int op_ima_obj_attr_set_int32(int objid, const char* attr_name, int value);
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
    // Each configuration compound's rows after the run; -1 where the module holds no compound.
    int node_rows = -1;
    int link_rows = -1;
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
    const auto rows_of = [&](const char* compound) {
        const auto v = net.attr(fr, compound);
        const ObjId* id = v ? std::get_if<ObjId>(&*v) : nullptr;
        return id && net.valid(*id) ? static_cast<int>(net.object(*id).children.size()) : -1;
    };
    out.node_rows = rows_of("Node Failure/Recovery Configuration");
    out.link_rows = rows_of("Link Failure/Recovery Configuration");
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

TEST_CASE("oms_failrec's two compounds exist, empty, when the network gives neither or only one",
          "[refport][pr][oms_failrec]") {
    // oms_failrec.pr.c:148-152 read both compounds into temporaries it never initialises
    // (:114-115): the reference always resolves a compound attribute to an object, and so must
    // this product, or an absent one hands stack contents to oms_failrec_info_record_init. Until
    // 2026-12-28 an absent compound stayed absent; in one ASLR layout the stale value named the
    // module itself and its children were read as rows (refport_tail_models.cpp, kDeclarers).
    const Run none = run(1.0, 1, {});
    CHECK(none.ok);
    CHECK(none.node_rows == 0);
    CHECK(none.link_rows == 0);
    const Run node_only = run(1.0, 1, {{"target", 3.0, 0}});
    CHECK(node_only.ok);
    CHECK(node_only.node_rows == 1);
    CHECK(node_only.link_rows == 0);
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

// ---- the schedules read before the run into fail / recover --------------------------------------

namespace {

// What the listener heard: time, 'F' or 'R', and the source's name.
using Heard = std::tuple<double, char, std::string>;

// A `condition` the probe writes at `at`, from inside the run, as reference code would.
struct ProbeWrite {
    double at;
    ObjId obj;
    int value;
};

Network* g_net = nullptr;
std::vector<Heard> g_heard;
std::vector<ProbeWrite> g_writes;
std::vector<int> g_write_rc;

// A network-wide listener in the Failure Recovery node: logs every failure and recovery interrupt,
// and makes the probe's writes at their times.
class Listener final : public Process {
public:
    const FsmDef& fsm() const override {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "test_failrec_listener";
            d.initial = "init";
            d.states = {{"init", true, "init", "", "schedule the probe's writes"}, {"idle", false, "", "heard", ""}};
            d.transitions = {{"init", "idle", "default", "", "tr_0"}, {"idle", "idle", "default", "", "tr_1"}};
            d.intrpts.begsim = true;
            d.intrpts.failure = FailMode::NetworkWide;
            d.intrpts.recovery = FailMode::NetworkWide;
            return d;
        }();
        return def;
    }
    void bind(Binder& b) override {
        b.exec("init", &Listener::init);
        b.exec("heard", &Listener::heard);
    }

private:
    void init() {
        for (std::size_t k = 0; k < g_writes.size(); ++k)
            (void)kp::op_intrpt_schedule_self(SimTime::from_seconds(g_writes[k].at), static_cast<int>(k));
    }
    void heard() {
        const Interrupt& in = intrpt();
        if (in.type == IntrptType::Fail || in.type == IntrptType::Recover) {
            g_heard.emplace_back(kp::op_sim_time_sec().value_or(-1.0), in.type == IntrptType::Fail ? 'F' : 'R', g_net->hname(in.source));
        } else if (in.type == IntrptType::Self) {
            const ProbeWrite& w = g_writes.at(static_cast<std::size_t>(in.code));
            g_write_rc.push_back(op_ima_obj_attr_set_int32(static_cast<int>(w.obj), "condition", w.value));
        }
    }
};

// A transceiver that does nothing: a link needs one at each end.
class Quiet final : public Process {
public:
    const FsmDef& fsm() const override {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "test_failrec_quiet";
            d.initial = "idle";
            d.states = {{"idle", false, "", "", ""}};
            d.transitions = {{"idle", "idle", "default", "", "tr_0"}};
            return d;
        }();
        return def;
    }
    void bind(Binder&) override {}
};

// The Failure Recovery node, a listener beside it, and three nodes in a line, a - b - c, joined by
// the duplex links `ab` and `bc`.
struct World {
    Network net{NetworkConfig{.seed = 1}};
    ObjId fr = kInvalidObjId, a = kInvalidObjId, b = kInvalidObjId, c = kInvalidObjId;
    ObjId ab = kInvalidObjId, bc = kInvalidObjId;

    explicit World(std::int64_t node_failure_mode = 0) {
        (void)refport::register_ref_models(net.models());
        REQUIRE(net.models().add("test_failrec_listener", [] { return std::unique_ptr<Process>(std::make_unique<Listener>()); }).has_value());
        REQUIRE(net.models().add("test_failrec_quiet", [] { return std::unique_ptr<Process>(std::make_unique<Quiet>()); }).has_value());
        const ObjId node = *net.add_node("failrec_node");
        ModuleAttrs m;
        m.process_model = "oms_failrec";
        fr = *net.add_module(node, "failrec", ModuleKind::Processor, m);
        net.set_attr(fr, "Node Failure Mode", AttrValue{node_failure_mode});
        m.process_model = "test_failrec_listener";
        (void)*net.add_module(node, "listener", ModuleKind::Processor, m);
        a = *net.add_node("a");
        b = *net.add_node("b");
        c = *net.add_node("c");
        ab = join("ab", a, b, 0);
        bc = join("bc", b, c, 1);
        g_net = &net;
        g_heard.clear();
        g_writes.clear();
        g_write_rc.clear();
    }
    ~World() { g_net = nullptr; }
    World(const World&) = delete;
    World& operator=(const World&) = delete;

    ObjId join(const std::string& name, ObjId x, ObjId y, int k) {
        ModuleAttrs q;
        q.process_model = "test_failrec_quiet";
        const auto trx = [&](ObjId node, const char* what, ModuleKind kind) {
            return *net.add_module(node, std::format("{}_{}", what, k), kind, q);
        };
        LinkAttrs la;
        la.delay = SimTime::from_us(1);
        la.carry = false;
        auto lk = net.add_link(name, LinkEnds{trx(x, "tx", ModuleKind::PtTx), trx(x, "rx", ModuleKind::PtRx),
                                              trx(y, "tx", ModuleKind::PtTx), trx(y, "rx", ModuleKind::PtRx)}, la);
        REQUIRE(lk.has_value());
        return *lk;
    }
    void rows(const char* compound, const std::vector<Row>& rs) {
        auto comp = net.add_compound(fr, compound);
        REQUIRE(comp.has_value());
        for (const Row& r : rs) {
            auto row = net.add_row(*comp);
            REQUIRE(row.has_value());
            net.set_attr(*row, "Name", AttrValue{r.name});
            net.set_attr(*row, "Time", AttrValue{r.time});
            net.set_attr(*row, "Status", AttrValue{r.status});
        }
    }
    void run(double until) {
        const auto r = net.run_until(SimTime::from_seconds(until));
        INFO((net.errors().empty() ? std::string() : net.errors().front().message));
        REQUIRE(r.has_value());
        REQUIRE(net.errors().empty());
    }
    // `condition` at `t`, as the run reads it (Network::condition_at).
    bool up(ObjId obj, double t) const { return net.condition_at(obj, SimTime::from_seconds(t)); }
};

}  // namespace

TEST_CASE("oms_failrec's node rows fail and recover the node at their times, in Node Only mode",
          "[refport][pr][oms_failrec][failrec_tables]") {
    // `Node Failure Mode` 0 (`Node Only`, the default): the node's own `condition` and nothing else
    // (support :547-550). The reference's process writes it at 3 s and 5 s, which agrees with the
    // timeline read before the run, so the run goes on.
    World w(0);
    w.rows("Node Failure/Recovery Configuration", {{"b", 3.0, 0}, {"b", 5.0, 1}});
    w.run(10.0);
    CHECK(g_heard == std::vector<Heard>{{3.0, 'F', "b"}, {5.0, 'R', "b"}});
    CHECK(w.up(w.b, 2.999));
    CHECK_FALSE(w.up(w.b, 3.0));
    CHECK_FALSE(w.up(w.b, 4.999));
    CHECK(w.up(w.b, 5.0));
    // The node's links are not touched.
    for (double t : {3.0, 4.0, 5.0}) {
        CHECK(w.up(w.ab, t));
        CHECK(w.up(w.bc, t));
    }
}

TEST_CASE("oms_failrec's Node Failure Mode decides whether a node's links fail with it",
          "[refport][pr][oms_failrec][failrec_tables]") {
    SECTION("Node and attached Links (1): the node, then each of its links (support :558-579)") {
        World w(1);
        w.rows("Node Failure/Recovery Configuration", {{"b", 3.0, 0}, {"b", 6.0, 1}});
        w.run(10.0);
        CHECK(g_heard == std::vector<Heard>{{3.0, 'F', "b"}, {3.0, 'F', "ab"}, {3.0, 'F', "bc"},
                                            {6.0, 'R', "b"}, {6.0, 'R', "ab"}, {6.0, 'R', "bc"}});
        CHECK_FALSE(w.up(w.b, 4.0));
        CHECK_FALSE(w.up(w.ab, 4.0));
        CHECK_FALSE(w.up(w.bc, 4.0));
        CHECK(w.up(w.a, 4.0));
        CHECK(w.up(w.ab, 6.0));
    }
    SECTION("Attached Links Only (2): the links, and the node stays up (support :563-578)") {
        World w(2);
        w.rows("Node Failure/Recovery Configuration", {{"b", 3.0, 0}, {"b", 6.0, 1}});
        w.run(10.0);
        CHECK(g_heard == std::vector<Heard>{{3.0, 'F', "ab"}, {3.0, 'F', "bc"}, {6.0, 'R', "ab"}, {6.0, 'R', "bc"}});
        CHECK(w.up(w.b, 4.0));
        CHECK_FALSE(w.net.condition_has_timeline(w.b));
        CHECK_FALSE(w.up(w.ab, 4.0));
    }
}

TEST_CASE("oms_failrec's link rows fail and recover a link, and a link down by node and row comes back with both",
          "[refport][pr][oms_failrec][failrec_tables]") {
    SECTION("a link row: the link alone (support :582-586)") {
        World w(0);
        w.rows("Link Failure/Recovery Configuration", {{"ab", 2.0, 0}, {"ab", 4.0, 1}});
        w.run(10.0);
        CHECK(g_heard == std::vector<Heard>{{2.0, 'F', "ab"}, {4.0, 'R', "ab"}});
        CHECK_FALSE(w.up(w.ab, 3.0));
        CHECK(w.up(w.bc, 3.0));
    }
    SECTION("the link counters (support :599-707)") {
        // b fails with its links at 3 s; ab's own row fails it again at 4 s, a write that changes
        // nothing and is not posted again (finding K153); b recovers at 5 s, which brings bc back
        // but not ab, still failed by its row; ab's row recovers it at 7 s.
        World w(1);
        w.rows("Node Failure/Recovery Configuration", {{"b", 3.0, 0}, {"b", 5.0, 1}});
        w.rows("Link Failure/Recovery Configuration", {{"ab", 4.0, 0}, {"ab", 7.0, 1}});
        w.run(10.0);
        CHECK(g_heard == std::vector<Heard>{{3.0, 'F', "b"}, {3.0, 'F', "ab"}, {3.0, 'F', "bc"},
                                            {5.0, 'R', "b"}, {5.0, 'R', "bc"}, {7.0, 'R', "ab"}});
        CHECK_FALSE(w.up(w.ab, 6.0));
        CHECK(w.up(w.bc, 6.0));
        CHECK(w.up(w.ab, 7.0));
    }
}

TEST_CASE("oms_failrec acts on its rows in time order, whatever order the table has them in",
          "[refport][pr][oms_failrec][failrec_tables]") {
    // The list is sorted after each table (support :458-464), and each call schedules the next
    // head (:516-523): a row's place in the table does not matter.
    World w(0);
    w.rows("Node Failure/Recovery Configuration", {{"a", 5.0, 0}, {"a", 8.0, 1}, {"c", 2.0, 0}, {"c", 4.0, 1}});
    w.run(10.0);
    CHECK(g_heard == std::vector<Heard>{{2.0, 'F', "c"}, {4.0, 'R', "c"}, {5.0, 'F', "a"}, {8.0, 'R', "a"}});
}

TEST_CASE("oms_failrec's rows that change nothing: no object of the name, modeling off, a recovery of an up node",
          "[refport][pr][oms_failrec][failrec_tables]") {
    SECTION("a row naming no object is skipped (support :395-399)") {
        World w(0);
        w.rows("Node Failure/Recovery Configuration", {{"no_such_node", 1.0, 0}});
        w.run(5.0);
        CHECK(g_heard.empty());
    }
    SECTION("modeling disabled: no row is read (oms_failrec.pr.c:138)") {
        World w(0);
        w.net.set_attr(w.fr, "Failure/Recovery Modeling", AttrValue{std::int64_t{0}});
        w.rows("Node Failure/Recovery Configuration", {{"b", 1.0, 0}});
        w.run(5.0);
        CHECK(g_heard.empty());
        CHECK(w.up(w.b, 2.0));
    }
    SECTION("a recovery of a node that never failed: the reference writes ENABLED on an enabled node") {
        // Nothing changes, so nothing is posted; the reference's write at 2 s agrees with the
        // node's state and is accepted.
        World w(0);
        w.rows("Node Failure/Recovery Configuration", {{"b", 2.0, 1}});
        w.run(5.0);
        CHECK(g_heard.empty());
        CHECK(w.up(w.b, 3.0));
    }
}

TEST_CASE("a condition write from inside the run that agrees with the timeline is accepted, storing nothing",
          "[refport][pr][oms_failrec][failrec_tables]") {
    World w(0);
    w.rows("Node Failure/Recovery Configuration", {{"b", 3.0, 0}, {"b", 5.0, 1}});
    g_writes = {{1.0, w.a, 1}, {4.0, w.b, 0}, {6.0, w.b, 1}};
    w.run(10.0);
    CHECK(g_write_rc == std::vector<int>{-1, -1, -1});  // OPC_COMPCODE_SUCCESS
    CHECK(g_heard == std::vector<Heard>{{3.0, 'F', "b"}, {5.0, 'R', "b"}});
    CHECK_FALSE(w.net.condition_has_timeline(w.a));
}

// Hidden: run by netlab_refport_refuses_failrec_condition. A `condition` write the timeline does
// not hold -- failing `a`, which nothing scheduled -- is refused in its own name at 2 s.
TEST_CASE("a condition write the timeline does not hold is refused by name", "[.failrec_condition_abort]") {
    World w(0);
    g_writes = {{2.0, w.a, 0}};
    (void)w.net.run_until(SimTime::from_seconds(5.0));
    FAIL("the write was not refused");
}

// Hidden: run by netlab_refport_refuses_failrec_same_instant. A node failed and recovered at one
// instant: the timeline's times strictly increase, so the schedule is refused BEFORE the run. The
// probe's write at 0 s, which nothing scheduled, would abort in the runtime refusal's name
// (netlab_refport_refuses_failrec_condition's message) if any event of the run were executed
// first; the ctest requires the pre-run refusal's message, so it passes only if the schedule is
// refused before the run starts.
TEST_CASE("a schedule that fails and recovers one object at one instant is refused before the run",
          "[.failrec_same_instant_abort]") {
    World w(0);
    w.rows("Node Failure/Recovery Configuration", {{"b", 3.0, 0}, {"b", 3.0, 1}});
    g_writes = {{0.0, w.a, 0}};
    (void)w.net.run_until(SimTime::from_seconds(5.0));
    FAIL("the schedule was not refused");
}
