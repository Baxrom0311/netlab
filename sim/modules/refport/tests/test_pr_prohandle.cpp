// OMSC_PR_PROHANDLE in the process registry, through the C procedures the reference's code calls.
// PROVENANCE: ours. The one attribute of that type the reference's models use is "process
// handle", the registering process's own handle, which oms_pr_process_register sets on every
// record (utilities/oms/oms_pr.ex.c:132). umts/umts_gtp.pr.c:674 sets it again, to the same
// value, on a GGSN; umts/umts_sgsn.pr.c:1318 discovers that GGSN and reads it back.
//
// What is under test: the set of the record's own handle succeeds and stores nothing new; a read
// of "process handle" from any record answers the process that registered it, from the
// registering process and from another; a read of any other OMSC_PR_PROHANDLE name fails, as the
// reference answers for an attribute a record does not hold (oms_pr.ex.c:737-743); and a set of
// anything else is refused by name (the hidden case, run through expect_abort.cmake).
#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>
#include <vector>

#include "netlab/process/kp.hpp"
#include "netlab/process/module.hpp"

extern "C" {
#include "opnet.h"
#include "oms_pr.h"
}

using namespace netlab;
using namespace netlab::process;

namespace {

struct Seen {
    int set_own = -1;         // the owner's set of its own "process handle"
    int get_own = -1;         // the owner reading it back from its own record
    bool own_matches = false;
    int get_peer = -1;        // the reader, from the owner's record found by discovery
    bool peer_matches = false;
    int get_other_name = -1;  // the reader, an OMSC_PR_PROHANDLE name nobody set
    Prohandle owner{};        // op_pro_self () of the owner
};

Seen* g_seen = nullptr;
bool g_set_foreign = false;  // the hidden case: set a PROHANDLE attribute the record cannot hold
bool g_then_nil = false;     // the hidden case: a PROHANDLE read that answers, then a nil handle
Objid g_owner = OPC_OBJID_INVALID;  // the "owner" module

bool same(const Prohandle& a, const Prohandle& b) {
    return a.module == b.module && a.slot == b.slot && a.gen == b.gen;
}

// One FSM for both roles, told apart by module: "owner" registers at begin-simulation,
// sets its own handle and reads it back; "reader" registers too (so it is a record of its own)
// and at 1 ms discovers the owner on its node and reads the owner's handle.
class Peer final : public Process {
public:
    const FsmDef& fsm() const override {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "test_prh_peer";
            d.initial = "start";
            d.states = {{"start", true, "start", "", "register"}, {"wait", false, "", "read", "read"}};
            d.transitions = {{"start", "wait", "default", "", "tr_0"}, {"wait", "wait", "", "", "tr_1"}};
            d.intrpts.begsim = true;
            return d;
        }();
        return def;
    }
    void bind(Binder& b) override {
        b.exec("start", &Peer::start);
        b.exec("read", &Peer::read);
    }

private:
    static bool is_owner() { return ::op_id_self() == g_owner; }
    void start() {
        const Objid self = ::op_id_self();
        const bool owner = is_owner();
        OmsT_Pr_Handle h = ::oms_pr_process_register(::op_topo_parent(self), self, ::op_pro_self(),
                                                     owner ? "prh_owner" : "prh_reader");
        REQUIRE(h != nullptr);
        REQUIRE(::oms_pr_attr_set(h, "protocol", OMSC_PR_STRING, owner ? "prh_owner" : "prh_reader", OPC_NIL) ==
                OPC_COMPCODE_SUCCESS);
        if (!owner) {
            (void)::op_intrpt_schedule_self(0.001, 1);
            return;
        }
        g_seen->owner = ::op_pro_self();
        if (g_set_foreign) {
            // A name the reference's models never set with this type: refused, never stored.
            (void)::oms_pr_attr_set(h, "server handle", OMSC_PR_PROHANDLE, ::op_pro_self(), OPC_NIL);
            return;
        }
        // umts_gtp.pr.c:674, the GGSN's own registration.
        g_seen->set_own = ::oms_pr_attr_set(h, "process handle", OMSC_PR_PROHANDLE, ::op_pro_self(), OPC_NIL);
        Prohandle back{};
        g_seen->get_own = ::oms_pr_attr_get(h, "process handle", OMSC_PR_PROHANDLE, &back);
        g_seen->own_matches = same(back, g_seen->owner);
    }
    void read() {
        if (::op_intrpt_type() != OPC_INTRPT_SELF) return;
        List found;
        ::op_prg_list_init(&found);
        (void)::oms_pr_process_discover(OPC_OBJID_INVALID, &found, "protocol", OMSC_PR_STRING, "prh_owner",
                                        "node objid", OMSC_PR_OBJID, ::op_topo_parent(::op_id_self()), OPC_NIL);
        REQUIRE(::op_prg_list_size(&found) == 1);
        auto h = static_cast<OmsT_Pr_Handle>(::op_prg_list_remove(&found, OPC_LISTPOS_HEAD));
        // umts_sgsn.pr.c:1318, the SGSN reading the GGSN's handle off its record.
        Prohandle got{};
        g_seen->get_peer = ::oms_pr_attr_get(h, "process handle", OMSC_PR_PROHANDLE, &got);
        g_seen->peer_matches = same(got, g_seen->owner);
        // Both rules of oms_pr_attr_get together (coordinator, 2026-12-30, for the merge of this
        // function's two changes): a valid handle answers "process handle", and only then a nil
        // one is refused by name (finding K179), so the ctest's message proves both.
        if (g_then_nil && g_seen->get_peer == OPC_COMPCODE_SUCCESS && g_seen->peer_matches) {
            Objid m = OPC_OBJID_INVALID;
            (void)::oms_pr_attr_get(nullptr, "module objid", OMSC_PR_OBJID, &m);
        }
        Prohandle other{};
        g_seen->get_other_name = ::oms_pr_attr_get(h, "server handle", OMSC_PR_PROHANDLE, &other);
    }
};

Seen run(bool set_foreign, bool then_nil = false) {
    Seen s;
    g_seen = &s;
    g_set_foreign = set_foreign;
    g_then_nil = then_nil;
    Network net({.seed = 1});
    REQUIRE(net.models().add("test_prh_peer", [] { return std::unique_ptr<Process>(std::make_unique<Peer>()); }).has_value());
    const ObjId node = *net.add_node("n0");
    for (const char* m : {"owner", "reader"}) {
        ModuleAttrs a;
        a.process_model = "test_prh_peer";
        const auto mod = net.add_module(node, m, ModuleKind::Processor, a);
        REQUIRE(mod.has_value());
        if (std::string(m) == "owner") g_owner = static_cast<Objid>(*mod);
    }
    (void)net.run_until(SimTime::from_seconds(0.01), false);
    std::vector<std::string> errors;
    for (const auto& e : net.errors()) errors.push_back(e.message);
    CHECK(errors.empty());
    g_seen = nullptr;
    return s;
}

}  // namespace

TEST_CASE("a record's \"process handle\" is the process that registered it", "[refport][pr][prohandle]") {
    const Seen s = run(false);
    CHECK(s.set_own == OPC_COMPCODE_SUCCESS);
    CHECK(s.get_own == OPC_COMPCODE_SUCCESS);
    CHECK(s.own_matches);
    CHECK(s.get_peer == OPC_COMPCODE_SUCCESS);
    CHECK(s.peer_matches);
    CHECK(s.get_other_name == OPC_COMPCODE_FAILURE);
}

TEST_CASE("an OMSC_PR_PROHANDLE set other than the record's own handle is refused by name",
          "[.prohandle_set_foreign_abort]") {
    (void)run(true);
    FAIL("oms_pr_attr_set returned for a PROHANDLE attribute other than \"process handle\"");
}

TEST_CASE("a valid handle answers \"process handle\" and a nil one is then refused by name",
          "[.prohandle_then_nil_abort]") {
    (void)run(false, true);
    FAIL("the run returned: either the PROHANDLE read did not answer, or the nil handle was not refused");
}
