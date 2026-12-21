// utilities/oms/oms_ot_support.ex.c -- the reference's output-table file wrapper, component 4 of
// the 56-source closure in sim/tools/opnet/README.md.
//
// PROVENANCE: ours. Nothing here is copied from the reference. Every expected value was read off
// the reference's own control flow in ref/src/oms_ot_support.ex.c and is cited by line.
//
// What this file IS. It wraps the Oma_Ot_* output-table writer, which is refused by name -- the
// `.ot` format is described nowhere on this machine, so src/oma_ot_shim.c gives the five
// procedures this file reaches a body that aborts in its own name. So the wrapper's file
// operations cannot run, and the last case here is the evidence that they stop loudly instead of
// quietly: it is tagged [.ot_abort], hidden from a normal run, and the ctest entry
// netlab_refport_oma_ot_refusal runs it on purpose and requires the abort to name the procedure.
// Everything above that is the bookkeeping the wrapper does on its own -- the open/close counter
// and the export-time list -- which is what decides WHEN the writer is called.

#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>
#include <vector>

#include "netlab/process/models.hpp"
#include "netlab/process/module.hpp"

extern "C" {
#include "opnet.h"
}

extern "C" {
void*    Oms_Ot_File_Get(void);
void     Oms_Ot_File_Open(void);
void     Oms_Ot_File_Open_Count_Increment(void);
Boolean  Oms_Ot_File_Open_Count_Decrement(void);
void     Oms_Ot_EndSim_Close(void);
void     Oms_Ot_Table_Export_Time_Eos_Add(List* export_time_lptr);
}

namespace {

// A comparator in the reference's own convention: POSITIVE when the first argument belongs nearer
// the head. Every comparator in the reference is written this way -- see finding K37 -- and this
// one stands in for oms_ot_support's own oms_sim_time_compare_proc, which is static and so cannot
// be called from here.
int reference_time_compare(const void* a, const void* b) {
    const double x = *static_cast<const double*>(a);
    const double y = *static_cast<const double*>(b);
    if (x < y) return 1;
    if (x > y) return -1;
    return 0;
}

// Oms_Ot_File_Open gives up at :88 unless Oms_Sim_Attr_Net_Name_Get answers, and at :91 unless
// Oms_Sim_Attr_Run_Name_Get does, so reaching the refused writer at :93 takes a running simulation
// with both of those set. That is the whole of this process.
class OpenDriver final : public netlab::process::Process {
public:
    static const netlab::process::FsmDef& table() {
        static const netlab::process::FsmDef def = [] {
            netlab::process::FsmDef d;
            d.model = "test_ot_open_driver";
            d.initial = "init";
            d.states = {{"init", false, "init", "", "opens the OT file, which is refused"}};
            d.transitions = {{"init", "init", "", "", "tr_0"}};
            d.intrpts.begsim = true;
            return d;
        }();
        return def;
    }
    const netlab::process::FsmDef& fsm() const override { return table(); }
    void bind(netlab::process::Binder& b) override { b.exec("init", &OpenDriver::init_enter); }

private:
    void init_enter() { Oms_Ot_File_Open(); }
};

}  // namespace

TEST_CASE("Oms_Ot_File_Get answers nil until a writer is opened", "[refport][ex][omsot]") {
    // :148 -- it returns the file's own static ot_writer_ptr, which starts OPC_NIL (:34). Nothing
    // in this binary can open one, so it stays nil, and that is what makes every other case here
    // safe to run.
    CHECK(Oms_Ot_File_Get() == nullptr);
}

TEST_CASE("the open counter reaches zero from below as well as at it", "[refport][ex][omsot]") {
    // :591 increments; :610 decrements and answers OPC_TRUE when the counter is `<= 0`, not when
    // it is exactly 0. So an unmatched decrement answers TRUE and leaves the counter negative,
    // and the next increment brings it back to zero rather than to one -- which is the behaviour a
    // reimplementation testing `== 0` would lose. The counter is static and shared, so this case
    // restores it to where it found it.
    Oms_Ot_File_Open_Count_Increment();
    Oms_Ot_File_Open_Count_Increment();
    CHECK(Oms_Ot_File_Open_Count_Decrement() == OPC_FALSE);  // 2 -> 1
    CHECK(Oms_Ot_File_Open_Count_Decrement() == OPC_TRUE);   // 1 -> 0
    CHECK(Oms_Ot_File_Open_Count_Decrement() == OPC_TRUE);   // 0 -> -1, still TRUE
    Oms_Ot_File_Open_Count_Increment();                      // back to 0
}

TEST_CASE("Oms_Ot_Table_Export_Time_Eos_Add appends end-of-simulation once",
          "[refport][ex][omsot]") {
    List* times = op_prg_list_create();
    REQUIRE(times != nullptr);

    // :396-:401 -- it looks only at the TAIL. An empty list has no tail to look at, so the first
    // call always appends.
    Oms_Ot_Table_Export_Time_Eos_Add(times);
    REQUIRE(op_prg_list_size(times) == 1);
    const double* tail = static_cast<const double*>(op_prg_list_access(times, OPC_LISTPOS_TAIL));
    REQUIRE(tail != nullptr);
    // :408 -- the value appended is OPC_DBL_INFINITY, which :441 later turns into
    // OPC_INTRPT_SCHED_CALL_ENDSIM.
    CHECK(*tail == OPC_DBL_INFINITY);

    // :399 -- a tail that is already infinity means end-of-simulation is already in the list, so
    // a second call adds nothing.
    Oms_Ot_Table_Export_Time_Eos_Add(times);
    CHECK(op_prg_list_size(times) == 1);

    // But the check is the TAIL alone, not a search: with a finite time after the infinity, the
    // procedure appends a second one. That is not reachable through the reference's own
    // Oms_Ot_Table_Export_Time_Get, which keeps the list sorted, and it is pinned because it is
    // what the wrapper does rather than what its caller arranges.
    double* later = static_cast<double*>(op_prg_mem_alloc(sizeof(double)));
    REQUIRE(later != nullptr);
    *later = 5.0;
    op_prg_list_insert(times, later, OPC_LISTPOS_TAIL);
    Oms_Ot_Table_Export_Time_Eos_Add(times);
    CHECK(op_prg_list_size(times) == 3);

    for (int i = op_prg_list_size(times); i > 0; --i)
        op_prg_mem_free(op_prg_list_remove(times, OPC_LISTPOS_HEAD));
    op_prg_mem_free(times);
}

TEST_CASE("K37: a reference comparator sorts a list ascending", "[refport][ex][omsot]") {
    // oms_ot_support.ex.c:375 inserts each export time with oms_sim_time_compare_proc, whose
    // comment at :484 says a POSITIVE answer puts the first argument "closer to the head of the
    // list". Our prg shim tested `< 0`, qsort's convention, so every such list came out reversed
    // and the OT writer would have been scheduled from the last export time backwards. This drives
    // the fix through the same procedure the reference calls.
    List* l = op_prg_list_create();
    REQUIRE(l != nullptr);
    const std::vector<double> input{5.0, 1.0, 9.0, 3.0, 7.0};
    for (double v : input) {
        double* p = static_cast<double*>(op_prg_mem_alloc(sizeof(double)));
        REQUIRE(p != nullptr);
        *p = v;
        REQUIRE(op_prg_list_insert_sorted(l, p, reference_time_compare) == OPC_COMPCODE_SUCCESS);
    }
    REQUIRE(op_prg_list_size(l) == 5);
    std::vector<double> got;
    for (int i = 0; i < op_prg_list_size(l); ++i)
        got.push_back(*static_cast<const double*>(op_prg_list_access(l, i)));
    CHECK(got == std::vector<double>{1.0, 3.0, 5.0, 7.0, 9.0});

    // op_prg_list_sort takes the same comparator and must agree with it.
    REQUIRE(op_prg_list_sort(l, reference_time_compare) == OPC_COMPCODE_SUCCESS);
    std::vector<double> sorted;
    for (int i = 0; i < op_prg_list_size(l); ++i)
        sorted.push_back(*static_cast<const double*>(op_prg_list_access(l, i)));
    CHECK(sorted == got);

    // op_prg_list_free frees the ELEMENTS as well as the cells -- kernel_include/op_kp_cover.h:1438
    // is `Vos_Ll_Dealloc_Proc (lptr, Vos_Unimem_Free)` and prg_list_funcs.h:31-32 says the same of
    // prg_list_free -- so `owned` must not be freed again here. That is finding K20's subject, and
    // writing this cleanup the other way is what AddressSanitizer caught while this test was
    // being written.
    op_prg_list_free(l);
    op_prg_mem_free(l);
}

TEST_CASE("Oms_Ot_EndSim_Close only records that a close is scheduled", "[refport][ex][omsot]") {
    // :635 sets the file's static eos_scheduled flag and does nothing else; it is read at :212 by
    // Oms_Ot_File_Close_Eos. Calling it must not reach the writer -- if it did, this case would
    // abort rather than fail. Setting the flag is also what keeps THIS binary away from the
    // defect recorded as K38: Oms_Ot_File_Close_Eos calls Oma_Ot_Writer_Close at :218 on the
    // forced-end path, ABOVE the `if (ot_writer_ptr == OPC_NIL) FOUT` guard at :224, so with no
    // file ever opened it closes a null writer.
    Oms_Ot_EndSim_Close();
    CHECK(Oms_Ot_File_Get() == nullptr);
}

TEST_CASE("the refused writer aborts in its own name", "[.ot_abort]") {
    // Run by the ctest entry netlab_refport_oma_ot_refusal, which requires the abort message to
    // name Oma_Ot_Writer_Open. This is the only test in this module that is MEANT to abort, which
    // is why it is hidden from an ordinary run by the leading dot in its tag.
    using namespace netlab;           // NOLINT(google-build-using-namespace)
    using namespace netlab::process;  // NOLINT(google-build-using-namespace)
    Network net({.seed = 1});
    REQUIRE(net.models()
                .add("test_ot_open_driver",
                     [] { return std::unique_ptr<Process>(std::make_unique<OpenDriver>()); })
                .has_value());
    net.set_sim_attr("net_name", AttrValue{std::string("ot_probe")});
    net.set_sim_attr("output file name", AttrValue{std::string("ot_probe-base-DES-1")});
    const ObjId node = *net.add_node("n");
    ModuleAttrs a;
    a.process_model = "test_ot_open_driver";
    (void)net.add_module(node, "driver", ModuleKind::Processor, a);
    (void)net.run_until(SimTime::from_seconds(1.0));
    FAIL("Oms_Ot_File_Open returned; the Oma_Ot_* refusal did not fire");
}
