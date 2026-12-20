// refport_models.cpp -- the netlab table for each reference .pr.c compiled into this product.
//
// PROVENANCE: ours, but READ OFF the reference. Every state name, forced flag, transition,
// evaluation order and initial state below was extracted from the generated file's own FSM_*
// macros by sim/tools/opnet/pr_fsm_table.py, and the statistic declarations, the state-variable
// declarations and the begsim setting from the matching .pr.m. Nothing here is a design decision; a mismatch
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

// The entry points ref/src/ip_encap_v4.pr.c defines.
void ip_encap_v4(void);
void* _op_ip_encap_v4_init(int* init_block_ptr);
void* _op_ip_encap_v4_alloc(void* obtype, int init_block);
void _op_ip_encap_v4_terminate(void);
void _op_ip_encap_v4_diag(void);
void _op_ip_encap_v4_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);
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

// ip/ip_encap_v4.pr.c, the protocol multiplexer between IP and the transports and the routing
// protocols. Five states; sim/tools/opnet/pr_fsm_table.py reads the table below straight out of
// the file. ip/ip_encap_v4.pr.m declares no statistics, five state variables and `begsim intrpt`
// (the same 16 bytes after the attribute name as base/sink.pr.m, which this project already reads
// as set). The generated model declares no temporary variables at all.
//
// Our own hand-written analogue of this machine is netlab::ip::IpEncap, and it carries the same
// five state names, the same forced flags and the same transition conditions -- the test in
// tests/test_ip_encap_v4.cpp drives a packet through both and compares the datagrams.
const FsmDef& ip_encap_v4_table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = "ip_encap_v4";
        d.initial = "INIT";
        d.states = {
            {"ENCAP", true, "e0", "x0", "build the datagram from a transport PDU and its request ICI"},
            {"INIT", false, "e1", "x1", "register in the process registry; set the ICI print procs"},
            {"DECAP", true, "e2", "x2", "strip the datagram and deliver the payload upward"},
            {"WAIT", false, "e3", "x3", "idle"},
            {"STRM_DEMUX", true, "e4", "x4", "discover every neighbour protocol and its stream pair"},
        };
        // In the order the generated condition chains evaluate them.
        d.transitions = {
            {"ENCAP", "WAIT", "default", "", ""},
            {"INIT", "STRM_DEMUX", "default", "", "tr_26"},
            {"DECAP", "WAIT", "default", "", ""},
            {"WAIT", "ENCAP", "FROM_TRANSPORT", "", ""},
            {"WAIT", "DECAP", "FROM_NETWORK", "", ""},
            {"STRM_DEMUX", "DECAP", "FROM_NETWORK", "", "tr_27"},
            {"STRM_DEMUX", "ENCAP", "FROM_TRANSPORT", "", "tr_28"},
        };
        d.state_vars = {"IpT_Encap_Interface** interface_table", "int interface_table_size",
                        "int instrm_from_network",               "int outstrm_to_network",
                        "Boolean gateway"};
        d.intrpts.begsim = true;
        d.doc = "The reference's own ip_encap_v4, generated from ip/ip_encap_v4.pr.m, driven by this engine.";
        return d;
    }();
    return def;
}

const RefModel kIpEncapV4{"ip_encap_v4",
                          &ip_encap_v4_table(),
                          &ip_encap_v4,
                          &_op_ip_encap_v4_init,
                          &_op_ip_encap_v4_alloc,
                          &_op_ip_encap_v4_terminate,
                          &_op_ip_encap_v4_diag,
                          &_op_ip_encap_v4_svar};

const RefModel kSink{"sink",          &sink_table(),  &sink,         &_op_sink_init,
                     &_op_sink_alloc, &_op_sink_terminate, &_op_sink_diag, &_op_sink_svar};

}  // namespace

const RefModel& sink_model() { return kSink; }
const RefModel& ip_encap_v4_model() { return kIpEncapV4; }

process::KpStatus register_ref_models(process::ProcessModelRegistry& reg) {
    // Every model's status is reported. ProcessModelRegistry::add REFUSES a duplicate rather than
    // replacing it, so discarding one is how a device comes to look unblocked when it is not.
    auto add = [&reg](const RefModel& m) {
        return reg.add(m.name, [&m] {
            return std::unique_ptr<process::Process>(std::make_unique<RefProcess>(m));
        });
    };
    // EVERY model is attempted, and the FIRST refusal is returned only after all of them have
    // been. Returning on the first one was a defect with a silent consequence: `sink` is also
    // published by process::models::register_std_models, so whenever refport registered after a
    // module that calls it, add(kSink) refused, this function returned, and `ip_encap_v4` was
    // NEVER REGISTERED -- leaving the 213 devices that name it blocked while the registry looked
    // as though it held the model. A duplicate of one model must not be able to hide the rest.
    process::KpStatus first_failure{};
    for (const RefModel* m : {&kSink, &kIpEncapV4}) {
        if (auto r = add(*m); !r && first_failure) first_failure = r;
    }
    return first_failure;
}

}  // namespace netlab::refport
