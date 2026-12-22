// refport_tail_models.cpp -- the netlab table for each reference process model that is the only
// model one or two devices of the library name and lacked (sim/docs/node-models.md, "The tail").
//
// PROVENANCE: ours, but READ OFF the reference, exactly as refport_models.cpp is: every state,
// forced flag, transition and evaluation order was extracted from the generated file's FSM_*
// macros by sim/tools/opnet/pr_fsm_table.py, and every attribute default and interrupt setting
// from the matching .pr.m. Each ref/src file is what the reference's own op_mko wrote from a
// .pr.m the installation ships without a .pr.c; its header names the manifest row.
//
// They are in a file of their own, and not in refport_models.cpp, because several branches add
// models there at once and a second file does not collide with them.

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <variant>

#include "netlab/process/kp.hpp"
#include "netlab/process/module.hpp"
#include "netlab/refport/ref_process.hpp"
#include "ref_tail_models.hpp"

extern "C" {
// The entry points ref/src/test_flow_parameters.pr.c defines.
void test_flow_parameters(void);
::VosT_Poolmem_Class_Desc* _op_test_flow_parameters_init(int* init_block_ptr);
void* _op_test_flow_parameters_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_test_flow_parameters_terminate(void);
void _op_test_flow_parameters_diag(void);
void _op_test_flow_parameters_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);

// The entry points ref/src/no_attributes.pr.c defines.
void no_attributes(void);
::VosT_Poolmem_Class_Desc* _op_no_attributes_init(int* init_block_ptr);
void* _op_no_attributes_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_no_attributes_terminate(void);
void _op_no_attributes_diag(void);
void _op_no_attributes_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);

// The entry points ref/src/at_attribute_definer.pr.c defines.
void at_attribute_definer(void);
::VosT_Poolmem_Class_Desc* _op_at_attribute_definer_init(int* init_block_ptr);
void* _op_at_attribute_definer_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_at_attribute_definer_terminate(void);
void _op_at_attribute_definer_diag(void);
void _op_at_attribute_definer_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);

// The entry points ref/src/dist_source.pr.c defines.
void dist_source(void);
::VosT_Poolmem_Class_Desc* _op_dist_source_init(int* init_block_ptr);
void* _op_dist_source_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_dist_source_terminate(void);
void _op_dist_source_diag(void);
void _op_dist_source_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);

// The entry points ref/src/jam_pulse_proc.pr.c defines.
void jam_pulse_proc(void);
::VosT_Poolmem_Class_Desc* _op_jam_pulse_proc_init(int* init_block_ptr);
void* _op_jam_pulse_proc_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_jam_pulse_proc_terminate(void);
void _op_jam_pulse_proc_diag(void);
void _op_jam_pulse_proc_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);

// The entry points ref/src/simple_jammer_source.pr.c defines.
void simple_jammer_source(void);
::VosT_Poolmem_Class_Desc* _op_simple_jammer_source_init(int* init_block_ptr);
void* _op_simple_jammer_source_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_simple_jammer_source_terminate(void);
void _op_simple_jammer_source_diag(void);
void _op_simple_jammer_source_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);
// The entry points ref/src/oms_packet_discarder.pr.c defines.
void oms_packet_discarder(void);
::VosT_Poolmem_Class_Desc* _op_oms_packet_discarder_init(int* init_block_ptr);
void* _op_oms_packet_discarder_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_oms_packet_discarder_terminate(void);
void _op_oms_packet_discarder_diag(void);
void _op_oms_packet_discarder_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);

// The entry points ref/src/pnni_overload_proc.pr.c defines.
void pnni_overload_proc(void);
::VosT_Poolmem_Class_Desc* _op_pnni_overload_proc_init(int* init_block_ptr);
void* _op_pnni_overload_proc_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_pnni_overload_proc_terminate(void);
void _op_pnni_overload_proc_diag(void);
void _op_pnni_overload_proc_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);
}  // extern "C"

namespace netlab::refport {
namespace {

using process::AttrValue;
using process::FsmDef;

// The audit's mark, as in refport_models.cpp: a model with no row in the generated list does not
// compile, so a model cannot be added here without ref_state_audit.py having seen it.
consteval bool keeps_network_wide_state(std::string_view model) {
#define NETLAB_REF_MODEL_STATE(name, objects) \
    if (model == name) return (objects) > 0;
#include "ref_network_wide_models.inc"
#undef NETLAB_REF_MODEL_STATE
    throw "this model has no row in ref_network_wide_models.inc: run ref_state_audit.py --write";
}

// base/test_flow_parameters: the one process of the `test_flow_parameters` node, and a model with
// nothing in it -- one unforced state `st_1`, no executives, NO transition
// (ref/src/test_flow_parameters.pr.c:109-120, FSM_TRANSIT_MISSING), no state variables. Its
// `begsim intrpt` is off and the node has no stream, so in the device it is never entered.
const FsmDef& test_flow_parameters_table() {
    static const FsmDef def = [] {
        // Read from ref/src/test_flow_parameters.pr.c by sim/tools/opnet/pr_fsm_table.py.
        FsmDef d;
        d.model = "test_flow_parameters";
        d.initial = "st_1";
        d.states = {
            {"st_1", false, "e0", "x0", ""},
        };
        d.transitions = {
        };
        // base/test_flow_parameters.pr.m: `begsim intrpt` off, `endsim intrpt` off.
        d.doc = "The reference's own test_flow_parameters, generated from base/test_flow_parameters.pr.m by "
                "the reference's op_mko: one state with no way out, never entered.";
        return d;
    }();
    return def;
}

// utilities/import/vnes/no_attributes: the one process of `lightweight_node`. Its only state ENDS
// THE SIMULATION from its enter executives (ref/src/no_attributes.pr.c:112-114): "This network
// contains special nodes that do not support discrete event simulations." `begsim intrpt` is on,
// so a network holding one such node ends at time zero. That is what the model is for.
const FsmDef& no_attributes_table() {
    static const FsmDef def = [] {
        // Read from ref/src/no_attributes.pr.c by sim/tools/opnet/pr_fsm_table.py.
        FsmDef d;
        d.model = "no_attributes";
        d.initial = "start";
        d.states = {
            {"start", false, "e0", "x0", ""},
        };
        d.transitions = {
        };
        // utilities/import/vnes/no_attributes.pr.m: `begsim intrpt` on, `endsim intrpt` off.
        d.intrpts.begsim = true;
        d.doc = "The reference's own no_attributes, generated from utilities/import/vnes/no_attributes.pr.m by "
                "the reference's op_mko: it ends the simulation at the start of the run.";
        return d;
    }();
    return def;
}

// atv/at_attribute_definer: the one process of `Reachability_Info_Config`. One state, entered
// once: it reads its own `Reachability Info Export` and, if the read succeeds, registers under
// the name "Reachability Analysis" and publishes the value as the number `RA Export Status`
// (ref/src/at_attribute_definer.pr.c:127-136). No transition; nothing else is read. The .pr.m
// declares fourteen more attributes for the reference's reachability-analysis views -- none is
// read by this model or, by `grep`, by any source of the library -- and they are not declared here.
const FsmDef& at_attribute_definer_table() {
    static const FsmDef def = [] {
        // Read from ref/src/at_attribute_definer.pr.c by sim/tools/opnet/pr_fsm_table.py.
        FsmDef d;
        d.model = "at_attribute_definer";
        d.initial = "Init";
        d.states = {
            {"Init", false, "e0", "x0", ""},
        };
        d.transitions = {
        };
        // atv/at_attribute_definer.pr.m: `begsim intrpt` on, `endsim intrpt` off.
        d.intrpts.begsim = true;
        // `Reachability Info Export`: a toggle, default 0 (atv/at_attribute_definer.pr.m).
        d.attributes = {{"Reachability Info Export", AttrValue{std::int64_t{0}}, "", "toggle; off", {}}};
        d.doc = "The reference's own at_attribute_definer, generated from atv/at_attribute_definer.pr.m by the "
                "reference's op_mko: publishes `RA Export Status` in the process registry.";
        return d;
    }();
    return def;
}

// base/dist_source: the one process of the `Dist Outcome Visualizer` node. One state, entered
// once: for every row of `Distribution Specification` it loads the row's distribution, registers
// "Distribution.Distribution Outcomes" with the row's index, and writes `Number of
// Samples/Distribution` outcomes to it, all at the time of the begsim interrupt
// (ref/src/dist_source.pr.c:118-185 and :225-254). No transition.
const FsmDef& dist_source_table() {
    static const FsmDef def = [] {
        // Read from ref/src/dist_source.pr.c by sim/tools/opnet/pr_fsm_table.py.
        FsmDef d;
        d.model = "dist_source";
        d.initial = "init";
        d.states = {
            {"init", false, "e0", "x0", ""},
        };
        d.transitions = {
        };
        d.state_vars = {"char pid_string [64]", "Boolean debug_mode", "int sample_count", "int dist_count", "Dist_Source_Params* dist_source_params", "int dist_outcome_type"};
        d.temp_vars = {"int i_th_sample", "int i_th_dist", "double dist_outcome"};
        // base/dist_source.pr.m: `begsim intrpt` on, `endsim intrpt` off.
        d.intrpts.begsim = true;
        // `Number of Samples/Distribution`: integer, default the symbol "Ten Thousand" (10000);
        // the map is One Thousand, Ten Thousand, Hundred Thousand, One/Ten/Hundred Million.
        // `Distribution Specification` is compound: see declare_dist_source.
        d.attributes = {{"Number of Samples/Distribution", AttrValue{std::int64_t{10000}}, "", "Ten Thousand", {}}};
        // The .pr.m declares the statistic with a dimension of 100 (the int32 after its name).
        d.statistics = {{"Distribution", "Distribution Outcomes", process::StatScope::Local, 100, ""}};
        d.doc = "The reference's own dist_source, generated from base/dist_source.pr.m by the reference's "
                "op_mko: writes the outcomes of each configured distribution to a statistic.";
        return d;
    }();
    return def;
}

// jammers/jam_pulse_proc: the one process of `jam_pulsed_adv`. INIT (forced) reads `pulse on
// time` and `pulse off time`, schedules the end of the first silence and sizes a packet for a
// 1 Mbit/s channel (ref/src/jam_pulse_proc.pr.c:165-183); TX_ON sends one unformatted packet of
// that size, marked with the jammer encapsulation flag (:212-221), and waits for the
// transmitter's statistic interrupt; TX_OFF schedules the next pulse a silence later (:246).
// No state has a default: each waits for exactly one kind of interrupt (FSM_TRANSIT_ONLY at
// :199, :235, :260 and :287), and any other is the reference's "no true transition".
const FsmDef& jam_pulse_proc_table() {
    static const FsmDef def = [] {
        // Read from ref/src/jam_pulse_proc.pr.c by sim/tools/opnet/pr_fsm_table.py.
        FsmDef d;
        d.model = "jam_pulse_proc";
        d.initial = "INIT";
        d.states = {
            {"INIT", true, "e0", "", ""},
            {"TX_ON", false, "e1", "x1", ""},
            {"TX_OFF", false, "e2", "x2", ""},
            {"wait for first pulse", false, "e3", "x3", ""},
        };
        d.transitions = {
            {"INIT", "wait for first pulse", "BEGSIM", "", "tr_21"},
            {"TX_ON", "TX_OFF", "END_TX", "", " "},
            {"TX_OFF", "TX_ON", "START_TX", "", " "},
            {"wait for first pulse", "TX_ON", "START_TX", "", "tr_23"},
        };
        d.state_vars = {"double pulse_dur", "double silence_dur", "int pk_len"};
        d.temp_vars = {"Packet* pkptr", "Evhandle evh"};
        // jammers/jam_pulse_proc.pr.m: `begsim intrpt` on, `endsim intrpt` off.
        d.intrpts.begsim = true;
        // jammers/jam_pulse_proc.pr.m: `pulse on time` 1.0 s and `pulse off time` 2.0 s.
        d.attributes = {{"pulse on time", AttrValue{1.0}, "sec", "", {}}, {"pulse off time", AttrValue{2.0}, "sec", "", {}}};
        d.doc = "The reference's own jam_pulse_proc, generated from jammers/jam_pulse_proc.pr.m by the "
                "reference's op_mko: a pulsed jammer's packet source.";
        return d;
    }();
    return def;
}

// jammers/simple_jammer_source: the one process of `jam_sb_adv`, the single-band jammer. It is
// simple_source with the jammer flag: `init` reads four attributes, loads the two distributions
// and schedules a self interrupt at `Start Time` (SSC_START) and, unless `Stop Time` is the
// "Infinity" of -1.0, another at the stop (ref/src/simple_jammer_source.pr.c:227-268);
// `generate` draws the next interarrival and schedules it (:314-323); each START or
// PACKET_GENERATE transition runs ss_packet_generate (:121-156), which sends one unformatted
// packet of ceil(size outcome) bits on stream 0 with OMSC_JAMMER_ENCAP_FLAG_INDEX set and writes
// the four "Generator" statistics; `stop` cancels the pending packet and has no way out.
const FsmDef& simple_jammer_source_table() {
    static const FsmDef def = [] {
        // Read from ref/src/simple_jammer_source.pr.c by sim/tools/opnet/pr_fsm_table.py.
        FsmDef d;
        d.model = "simple_jammer_source";
        d.initial = "init";
        d.states = {
            {"init", false, "e0", "x0", ""},
            {"generate", false, "e1", "x1", ""},
            {"stop", false, "e2", "x2", ""},
        };
        d.transitions = {
            {"init", "generate", "START", "", "tr_0"},
            {"init", "stop", "DISABLED", "", "tr_1"},
            {"generate", "stop", "STOP", "", "tr_2"},
            {"generate", "generate", "PACKET_GENERATE", "", "tr_3"},
        };
        d.state_vars = {"Objid own_id", "double start_time", "double stop_time", "OmsT_Dist_Handle interarrival_dist_ptr", "OmsT_Dist_Handle pksize_dist_ptr", "Evhandle next_pk_evh", "double next_intarr_time", "Stathandle bits_sent_hndl", "Stathandle packets_sent_hndl", "Stathandle packet_size_hndl", "Stathandle interarrivals_hndl"};
        d.temp_vars = {"char interarrival_str [128]", "char size_str [128]", "int intrpt_code"};
        // jammers/simple_jammer_source.pr.m: `begsim intrpt` on, `endsim intrpt` off.
        d.intrpts.begsim = true;
        // jammers/simple_jammer_source.pr.m; "Infinity" is -1.0 on both times (SSC_INFINITE_TIME).
        d.attributes = {
            {"Packet Interarrival Time", AttrValue{std::string("constant (1.0)")}, "seconds", "", {}},
            {"Packet Size", AttrValue{std::string("constant (1024)")}, "bits", "", {}},
            {"Start Time", AttrValue{10.0}, "secs", "", {{"Infinity", -1.0}}},
            {"Stop Time", AttrValue{-1.0}, "secs", "Infinity", {{"Infinity", -1.0}}},
        };
        d.doc = "The reference's own simple_jammer_source, generated from jammers/simple_jammer_source.pr.m by "
                "the reference's op_mko: a single-band jammer's packet source.";
        return d;
    }();
    return def;
}

// utilities/oms/oms_packet_discarder: the one process of the `Packet Discarder` node, which sits
// between two point-to-point links and passes every packet from one to the other -- stream 0 to
// stream 1 and stream 1 to stream 0 (ref/src/oms_packet_discarder.pr.c:488-496) -- except the
// ones a row of `Packet Discard Configuration` tells it to destroy (:522-535). INIT (forced)
// also sets the data rate of every connected transmitter channel to infinity (:139-150), so the
// node adds no transmission delay of its own. A window is one row: self interrupts at its two
// ends raise and lower the flag WAIT's two conditions read (:346-349, :449, :454), and the next
// row is scheduled only when a window closes (:457), which is why the rows are sorted first.
const FsmDef& oms_packet_discarder_table() {
    static const FsmDef def = [] {
        // Read from ref/src/oms_packet_discarder.pr.c by sim/tools/opnet/pr_fsm_table.py.
        FsmDef d;
        d.model = "oms_packet_discarder";
        d.initial = "INIT";
        d.states = {
            {"INIT", true, "e0", "", ""},
            {"WAIT", false, "e1", "x1", ""},
            {"IDLE", true, "e2", "", ""},
            {"DROP", true, "e3", "", ""},
        };
        d.transitions = {
            {"INIT", "WAIT", "default", "", "tr_0"},
            {"WAIT", "DROP", "PKT_DROP", "", "tr_2"},
            {"WAIT", "IDLE", "NO_PKT_DROP", "", "tr_4"},
            {"WAIT", "WAIT", "default", "", "tr_10"},
            {"IDLE", "WAIT", "default", "", "tr_5"},
            {"DROP", "WAIT", "default", "", "tr_3"},
        };
        d.state_vars = {"List* pkt_discard_list_ptr", "Boolean pkt_discard_modeling", "int num_pkts_to_discard"};
        d.temp_vars = {"Objid my_objid", "Objid packet_discard_comp_attr_objid", "Packet* pkptr", "int intrpt_type = OPC_INT_UNDEF", "int intrpt_strm = OPC_INT_UNDEF", "int intrpt_code = OPC_INT_UNDEF", "char debug_string [128]"};
        // utilities/oms/oms_packet_discarder.pr.m: `begsim intrpt` on, `endsim intrpt` off.
        d.intrpts.begsim = true;
        // utilities/oms/oms_packet_discarder.pr.m: `Packet Discard Modeling` is a toggle whose
        // default is the symbol "Enabled" (1). `Packet Discard Configuration` is compound, default
        // "None": see declare_no_rows.
        d.attributes = {{"Packet Discard Modeling", AttrValue{std::int64_t{1}}, "", "Enabled", {}}};
        d.doc = "The reference's own oms_packet_discarder, generated from utilities/oms/oms_packet_discarder.pr.m "
                "by the reference's op_mko: forwards between two streams and destroys the packets it is told to.";
        return d;
    }();
    return def;
}

// pnni/pnni_overload_proc: the one process of `PNNI Overload`, a configuration object. Its initial
// state `wait` schedules a self interrupt at the current time and goes on it to `Init`
// (ref/src/pnni_overload_proc.pr.c:464-480), which reads the simulation attribute `ATM Dynamic
// Routing Protocol` and, only if that is PNNI, every row of `PNNI Overload Config`: for each row
// naming one node, with both times given and no overlap with an earlier row for that node, it
// finds the node's process registered under protocol "pnni" and schedules remote interrupts 20
// (start) and 21 (stop, unless "End of Simulation") at that process's module (:93-158, :161-200,
// :424-440).
// `Init` has no transition. Finding K87 is two uninitialised reads on its paths.
const FsmDef& pnni_overload_proc_table() {
    static const FsmDef def = [] {
        // Read from ref/src/pnni_overload_proc.pr.c by sim/tools/opnet/pr_fsm_table.py.
        FsmDef d;
        d.model = "pnni_overload_proc";
        d.initial = "wait";
        d.states = {
            {"Init", false, "e0", "x0", ""},
            {"wait", false, "e1", "x1", ""},
        };
        d.transitions = {
            {"wait", "Init", "default", "", "tr_0"},
        };
        d.temp_vars = {"int rte_protocol"};
        // pnni/pnni_overload_proc.pr.m: `begsim intrpt` on, `endsim intrpt` off.
        d.intrpts.begsim = true;
        // `PNNI Overload Config` is compound and its default is the symbol "None", no rows: see
        // declare_pnni_overload_proc.
        d.doc = "The reference's own pnni_overload_proc, generated from pnni/pnni_overload_proc.pr.m by the "
                "reference's op_mko: schedules each configured node's PNNI overload start and stop.";
        return d;
    }();
    return def;
}

#define NETLAB_REF_MODEL(ident, name)                                                           \
    const RefModel ident{#name,           &name##_table(),        &name,            &_op_##name##_init, \
                         &_op_##name##_alloc, &_op_##name##_terminate, &_op_##name##_diag, &_op_##name##_svar, \
                         keeps_network_wide_state(#name)}
NETLAB_REF_MODEL(kTestFlowParameters, test_flow_parameters);
NETLAB_REF_MODEL(kNoAttributes, no_attributes);
NETLAB_REF_MODEL(kAtAttributeDefiner, at_attribute_definer);
NETLAB_REF_MODEL(kDistSource, dist_source);
NETLAB_REF_MODEL(kJamPulseProc, jam_pulse_proc);
NETLAB_REF_MODEL(kSimpleJammerSource, simple_jammer_source);
NETLAB_REF_MODEL(kOmsPacketDiscarder, oms_packet_discarder);
NETLAB_REF_MODEL(kPnniOverloadProc, pnni_overload_proc);
#undef NETLAB_REF_MODEL

// base/dist_source.pr.m declares `Distribution Specification` as a compound attribute whose
// default is one row of the row's own defaults: `Distribution Parameters` "uniform (10, 100)" and
// `Restriction on Outcome Values` 0, the symbol "Only Positive Outcomes" (the other symbol,
// "None (i.e., Allow Negative Outcomes)", is 1). Created only if the module does not carry it.
process::KpStatus declare_dist_source(process::Network& net, process::ObjId module) {
    if (net.attr_exists(module, "Distribution Specification")) return {};
    auto spec = net.add_compound(module, "Distribution Specification");
    if (!spec) return process::kp_fail(spec.error());
    auto row = net.add_row(*spec);
    if (!row) return process::kp_fail(row.error());
    net.set_attr(*row, "Distribution Parameters", AttrValue{std::string("uniform (10, 100)")});
    net.set_attr(*row, "Restriction on Outcome Values", AttrValue{std::int64_t{0}});
    return {};
}

// A compound attribute whose declared default is a symbol with no rows ("None"): created empty,
// and only if the module does not carry it.
process::KpStatus declare_no_rows(process::Network& net, process::ObjId module, const char* attr) {
    if (net.attr_exists(module, attr)) return {};
    if (auto c = net.add_compound(module, attr); !c) return process::kp_fail(c.error());
    return {};
}
process::KpStatus declare_oms_packet_discarder(process::Network& net, process::ObjId module) {
    return declare_no_rows(net, module, "Packet Discard Configuration");
}
process::KpStatus declare_pnni_overload_proc(process::Network& net, process::ObjId module) {
    return declare_no_rows(net, module, "PNNI Overload Config");
}

}  // namespace

process::KpStatus register_tail_models(process::ProcessModelRegistry& reg) {
    process::KpStatus first_failure{};
    for (const RefModel* m : {&kTestFlowParameters, &kNoAttributes, &kAtAttributeDefiner, &kDistSource,
                              &kJamPulseProc, &kSimpleJammerSource, &kOmsPacketDiscarder, &kPnniOverloadProc}) {
        auto r = reg.add(m->name, [m] { return std::unique_ptr<process::Process>(std::make_unique<RefProcess>(*m)); });
        if (!r && first_failure) first_failure = r;
    }
    if (auto r = reg.add_declarer("dist_source", &declare_dist_source); !r && first_failure) first_failure = r;
    if (auto r = reg.add_declarer("oms_packet_discarder", &declare_oms_packet_discarder); !r && first_failure)
        first_failure = r;
    if (auto r = reg.add_declarer("pnni_overload_proc", &declare_pnni_overload_proc); !r && first_failure)
        first_failure = r;
    return first_failure;
}

}  // namespace netlab::refport
