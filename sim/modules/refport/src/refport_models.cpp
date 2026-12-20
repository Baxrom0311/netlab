// refport_models.cpp -- the netlab table for each reference .pr.c compiled into this product.
//
// PROVENANCE: ours, but READ OFF the reference. Every state name, forced flag, transition,
// evaluation order and initial state below was extracted from ref/src/sink.pr.c's own FSM_*
// macros by sim/tools/opnet/pr_fsm_table.py, and the statistic declarations and the begsim
// setting from ~/opnet_std/std/base/sink.pr.m. Nothing here is a design decision; a mismatch
// between this table and the generated file is a defect in the extraction, and RefProcess checks
// the two against each other at run time (the initial block, the transition targets and the
// address of the state block).

#include <memory>

#include "netlab/refport/ref_process.hpp"

extern "C" {
// The entry points ref/src/sink.pr.c defines. VosT_Obtype and VosT_Address are both void* in
// include/opnet.h, so these signatures are the generated ones exactly.
void sink(void);
void* _op_sink_init(int* init_block_ptr);
void* _op_sink_alloc(void* obtype, int init_block);
void _op_sink_terminate(void);
void _op_sink_diag(void);
void _op_sink_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);
}

namespace netlab::refport {
namespace {

using process::FsmDef;
using process::StatDef;
using process::StatScope;

// The five statistics the sink declares, each once local and once global. The group, the names
// and the dimension come from base/sink.pr.m: its statistic records decode (see
// sim/docs/process.md section 1) with max_dim_size 0 in both the local and the global list, so
// every one of them is undimensioned.
void add_statistics(FsmDef& d) {
    static const char* const kNames[] = {
        "Traffic Received (bits)",    "Traffic Received (bits/sec)", "Traffic Received (packets)",
        "Traffic Received (packets/sec)", "End-to-End Delay (seconds)",
    };
    for (StatScope scope : {StatScope::Local, StatScope::Global})
        for (const char* name : kNames) d.statistics.push_back(StatDef{"Traffic Sink", name, scope, 0, ""});
}

const FsmDef& sink_table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = "sink";
        d.initial = "INIT";
        // Four states, not two. The shipped model carries st_12 and st_13, which nothing can
        // reach: DISCARD's two outgoing transitions are both unconditional, so the first
        // (DISCARD -> DISCARD) is always the one taken. They are in the table because they are in
        // the file, and because the engine's ambiguity count is only meaningful if the second
        // transition is really there to lose.
        d.states = {
            {"DISCARD", false, "e0", "x0", "take the packet, record the five statistics, destroy it"},
            {"INIT", true, "e1", "", "register the five statistics, local and global"},
            {"st_12", false, "e2", "x2", "unreachable in the shipped model"},
            {"st_13", false, "e3", "x3", "unreachable in the shipped model"},
        };
        // In the order the generated condition chains evaluate them. Both of DISCARD's and both
        // of st_13's conditions are the literal (1).
        d.transitions = {
            {"DISCARD", "DISCARD", "c0_0", "", ""},
            {"DISCARD", "st_12", "c0_1", "", "tr_2"},
            {"INIT", "DISCARD", "default", "", "tr_12"},
            {"st_12", "st_13", "default", "", "tr_3"},
            {"st_13", "DISCARD", "c3_0", "", "tr_4"},
            {"st_13", "st_12", "c3_1", "", "tr_5"},
        };
        // What the PROCESS holds, which for a ported model is the generated <model>_state block:
        // these are its own declarations, and Stathandle is a type this repository has on both
        // sides of the C boundary (see the layout assertions in src/opnet_c_shim.cpp).
        d.state_vars = {
            "Stathandle bits_rcvd_stathandle",      "Stathandle bitssec_rcvd_stathandle",
            "Stathandle pkts_rcvd_stathandle",      "Stathandle pktssec_rcvd_stathandle",
            "Stathandle ete_delay_stathandle",      "Stathandle bits_rcvd_gstathandle",
            "Stathandle bitssec_rcvd_gstathandle",  "Stathandle pkts_rcvd_gstathandle",
            "Stathandle pktssec_rcvd_gstathandle",  "Stathandle ete_delay_gstathandle",
        };
        d.temp_vars = {"Packet* pkptr", "double pk_size", "double ete_delay"};
        // base/sink.pr.m sets `begsim intrpt` explicitly: the sink is one of the 184 autonomous
        // models that need their INIT state at t=0 rather than on the first arrival.
        d.intrpts.begsim = true;
        d.doc = "The reference's own traffic sink, generated from base/sink.pr.m, driven by this engine.";
        add_statistics(d);
        return d;
    }();
    return def;
}

const RefModel kSink{"sink",          &sink_table(),  &sink,         &_op_sink_init,
                     &_op_sink_alloc, &_op_sink_terminate, &_op_sink_diag, &_op_sink_svar};

}  // namespace

const RefModel& sink_model() { return kSink; }

void register_ref_models(process::ProcessModelRegistry& reg) {
    // Under the reference's own model name, which is what a node model from the device library
    // asks for. NOTE: netlab::process::models::register_std_models publishes a hand-written
    // "sink" under the same name, and ProcessModelRegistry::add refuses a duplicate rather than
    // replacing it, so a network that wants this one must not register that one first.
    (void)reg.add("sink", [] { return std::unique_ptr<process::Process>(std::make_unique<RefProcess>(sink_model())); });
}

}  // namespace netlab::refport
