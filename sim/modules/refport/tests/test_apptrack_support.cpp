// applications/apptrack_support.ex.c -- the reference's application-tracking wrapper, component 2
// of the 56-source closure in sim/tools/opnet/README.md.
//
// PROVENANCE: ours. Nothing here is copied from the reference. Every expected value was read off
// the reference's own control flow in ref/src/apptrack_support.ex.c and is cited by line.
//
// What this file IS. All twelve op_apptrack_* kernel procedures are refused by name in
// src/opnet_c_shim.cpp: application tracking writes a trace file in a format nothing on this
// machine describes, so there is no analogue and a stub would be a guess. That is not a reason to
// leave the wrapper undriven, because the wrapper's whole job is to decide WHETHER to call them:
// eleven of its procedures test `apptrack_hndl != OPC_NIL` first and degrade to a defined failure
// when application tracking was never initialised, which is the common case in any simulation that
// does not ask for it. That decision is what this test drives, and it is what a reimplementation
// would get wrong.

#include <catch2/catch_test_macros.hpp>

#include <cstring>
#include <memory>
#include <string>

#include "netlab/process/models.hpp"
#include "netlab/process/module.hpp"

extern "C" {
#include "opnet.h"
}

// apptrack.h pulls in nine further model headers, of which asm_server_api.h and gna_ace_api.h are
// not in this product; the declarations the test needs are the ones the reference's own header
// gives, transcribed here rather than the header being included. ApptrackT_Profile_Info is a
// plain aggregate (apptrack.h:83-94) and is restated for the same reason.
extern "C" {
struct ApptrackTestProfileInfo {
    double start_time;
    double end_time;
    int    track_every_nth;
    int    max_applications;
    int    current_application_count;
    int    num_applications_instrumented;
};

void      apptrack_init_core(Boolean self_destruct);
OpT_Int32 apptrack_app_type_id_get(const char* app_type);
OpT_Int32 apptrack_instance_create(const char* app_type, const char* app_name);
char*     apptrack_type_name_get(OpT_uInt32 type_code);
Compcode  apptrack_pk_type_info_get(Packet* pkptr, int* num_types, OpT_uInt32** type_array);
void      apptrack_instance_complete(OpT_uInt32 app_instance_id);
void      apptrack_destroy(void* dummy_ptr, int dummy_value);
void*     apptrack_profile_attr_parse(Objid app_dly_tracking_objid);
Compcode  apptrack_profile_info_insert(const char* profile_name, Objid node_objid,
                                       void* profile_info_ptr);
void*     apptrack_profile_info_access(const char* profile_name, Objid node_objid);
}

using namespace netlab;           // NOLINT(google-build-using-namespace)
using namespace netlab::process;  // NOLINT(google-build-using-namespace)

namespace {

struct FromRun {
    bool      ran = false;
    OpT_Int32 instance_id = -1;
    OpT_Int32 type_id = -1;
    void*     parsed = reinterpret_cast<void*>(1);
    bool      parsed_called = false;
};

FromRun g_run;

// The two procedures that need a process context: apptrack_instance_create reaches
// op_topo_parent (op_id_self ()) at :331, and apptrack_profile_attr_parse reaches
// op_topo_child_count at :671.
class Driver final : public Process {
public:
    static const FsmDef& table() {
        static const FsmDef def = [] {
            FsmDef d;
            d.model = "test_apptrack_driver";
            d.initial = "init";
            d.states = {{"init", false, "init", "", "calls the wrapper with no apptrack core"}};
            d.transitions = {{"init", "init", "", "", "tr_0"}};
            d.intrpts.begsim = true;
            return d;
        }();
        return def;
    }
    const FsmDef& fsm() const override { return table(); }
    void bind(Binder& b) override { b.exec("init", &Driver::init_enter); }

private:
    void init_enter() {
        g_run.ran = true;
        g_run.type_id = apptrack_app_type_id_get("Ftp");
        g_run.instance_id = apptrack_instance_create("Ftp", "Ftp Download");
        // :671 -- a compound object with no OPC_OBJTYPE_GENERIC children is how the feature is
        // switched off, and the node this process sits in has none.
        const ObjId node = kp::op_id_parent(kp::op_id_self().value_or(kInvalidObjId))
                               .value_or(kInvalidObjId);
        g_run.parsed = apptrack_profile_attr_parse(static_cast<Objid>(node));
        g_run.parsed_called = true;
    }
};

FromRun drive() {
    g_run = FromRun{};
    Network net({.seed = 1});
    (void)net.models().add("test_apptrack_driver",
                           [] { return std::unique_ptr<Process>(std::make_unique<Driver>()); });
    const ObjId node = *net.add_node("n");
    ModuleAttrs a;
    a.process_model = "test_apptrack_driver";
    (void)net.add_module(node, "driver", ModuleKind::Processor, a);
    (void)net.run_until(SimTime::from_seconds(1.0));
    return g_run;
}

}  // namespace

TEST_CASE("with no apptrack core the wrapper degrades instead of calling a KP",
          "[refport][ex][apptrack]") {
    // Every one of these would abort by name if the wrapper let the call through, because all
    // twelve op_apptrack_* are refusals -- so the test passing IS the evidence that the guard
    // holds. The values are the ones the reference's own else-branches write.

    // :300 -- zero, not a failure code and not an error.
    CHECK(apptrack_app_type_id_get("Ftp") == 0);
    // :217 -- OPC_NIL for any type code at all.
    CHECK(apptrack_type_name_get(0) == nullptr);   // OPC_NIL
    CHECK(apptrack_type_name_get(41) == nullptr);  // OPC_NIL
    // :155 -- FAILURE, and neither out-parameter is touched.
    int         num_types = -7;
    OpT_uInt32* types = reinterpret_cast<OpT_uInt32*>(1);
    CHECK(apptrack_pk_type_info_get(nullptr, &num_types, &types) == OPC_COMPCODE_FAILURE);
    CHECK(num_types == -7);
    CHECK(types == reinterpret_cast<OpT_uInt32*>(1));
    // :480 -- returns nothing and must not reach the KP.
    apptrack_instance_complete(3);
}

TEST_CASE("apptrack_init_core without self_destruct only counts, and apptrack_destroy unwinds it",
          "[refport][ex][apptrack]") {
    // :73 -- OPC_FALSE means the caller promises to call apptrack_destroy itself, so the procedure
    // increments a count and leaves. It must not reach op_apptrack_create, which is a refusal: if
    // the early FOUT were missing this would abort.
    apptrack_init_core(OPC_FALSE);
    apptrack_init_core(OPC_FALSE);
    // :243 -- destroy decrements and only destroys on the last call. With no handle it never
    // reaches op_apptrack_destroy whatever the count, which is why calling it twice is safe here.
    apptrack_destroy(nullptr, 0);
    apptrack_destroy(nullptr, 0);
}

TEST_CASE("K36: apptrack_profile_info_insert reports FAILURE after inserting successfully",
          "[refport][ex][apptrack]") {
    // :857 is `FRET (OPC_COMPCODE_FAILURE)` on the path where the insert HAS happened -- the
    // procedure has exactly one other return, the FAILURE at :852 for a hash table that could not
    // be created, so there is no path on which it says SUCCESS. The access below proves the item
    // went in, so the return value is simply wrong.
    static ApptrackTestProfileInfo info{};
    info.start_time = 1.5;
    info.end_time = 99.0;
    info.track_every_nth = 2;
    info.max_applications = 10;

    CHECK(apptrack_profile_info_insert("Engineer", 42, &info) == OPC_COMPCODE_FAILURE);

    void* got = apptrack_profile_info_access("Engineer", 42);
    REQUIRE(got == &info);

    // The key is "<node_objid>/<profile_name>" (:855), so the same profile under another node and
    // the same node under another profile are both misses.
    CHECK(apptrack_profile_info_access("Engineer", 43) == nullptr);
    CHECK(apptrack_profile_info_access("Manager", 42) == nullptr);
}

TEST_CASE("the two procedures that need a process still degrade", "[refport][ex][apptrack]") {
    const FromRun r = drive();
    REQUIRE(r.ran);
    CHECK(r.type_id == 0);
    // :377 -- with no core the instance id is 0, which the reference's comment at :365 calls
    // "returning 0 (FAILURE)".
    CHECK(r.instance_id == 0);
    // :676 -- no rows means the feature is off and the answer is OPC_NIL, before any attribute of
    // the compound object is read.
    REQUIRE(r.parsed_called);
    CHECK(r.parsed == nullptr);  // OPC_NIL
}
