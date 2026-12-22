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
#include <string_view>

#include "netlab/refport/ref_process.hpp"

extern "C" {
// The entry points ref/src/sink.pr.c defines, in the generated spelling. VosT_Address is void*
// (vos.h:1147) but VosT_Obtype is NOT -- it is VosT_Poolmem_Class_Desc* (vos.h:1491) -- so init
// and alloc are declared with that type and not with void*. Finding K46.
void sink(void);
::VosT_Poolmem_Class_Desc* _op_sink_init(int* init_block_ptr);
void* _op_sink_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_sink_terminate(void);
void _op_sink_diag(void);
void _op_sink_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);

// The entry points ref/src/ip_encap_v4.pr.c defines.
void ip_encap_v4(void);
::VosT_Poolmem_Class_Desc* _op_ip_encap_v4_init(int* init_block_ptr);
void* _op_ip_encap_v4_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_ip_encap_v4_terminate(void);
void _op_ip_encap_v4_diag(void);
void _op_ip_encap_v4_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);

// The entry points ref/src/tr_mac_op_v2.pr.c defines.
void tr_mac_op_v2(void);
::VosT_Poolmem_Class_Desc* _op_tr_mac_op_v2_init(int* init_block_ptr);
void* _op_tr_mac_op_v2_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_tr_mac_op_v2_terminate(void);
void _op_tr_mac_op_v2_diag(void);
void _op_tr_mac_op_v2_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);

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

// Whether a model may run in one partition only is NOT written here by hand (finding K50). It is
// what sim/tools/opnet/ref_state_audit.py found: the model's entry point reaches, through the
// functions it names, at least one static object that holds something about the simulated
// network. The audit writes ref_network_wide_models.inc, the ctest entry
// netlab_refport_state_audit fails when that file is stale, and a model the audit has no row for
// does not compile -- the throw below is not a constant expression.
consteval bool keeps_network_wide_state(std::string_view model) {
#define NETLAB_REF_MODEL_STATE(name, objects) \
    if (model == name) return (objects) > 0;
#include "ref_network_wide_models.inc"
#undef NETLAB_REF_MODEL_STATE
    throw "this model has no row in ref_network_wide_models.inc: run ref_state_audit.py --write";
}

const RefModel kIpEncapV4{"ip_encap_v4",
                          &ip_encap_v4_table(),
                          &ip_encap_v4,
                          &_op_ip_encap_v4_init,
                          &_op_ip_encap_v4_alloc,
                          &_op_ip_encap_v4_terminate,
                          &_op_ip_encap_v4_diag,
                          &_op_ip_encap_v4_svar,
                          keeps_network_wide_state("ip_encap_v4")};

// tr/tr_mac_op_v2.pr.c, the token-ring MAC: twelve states, and the model 214 of the library's 401
// device models would need before a token ring runs. The table below was read out of the generated
// file by sim/tools/opnet/pr_fsm_table.py and then checked against the file by hand, because what
// matters about it is not the state list but which states carry a DEFAULT.
//
// Four of the six states that evaluate conditions have none -- `strip`, `await MA`, `ring_reg` and
// `init` -- and `repeat` and `tx frs` are the only two that do. That is the shape this model was
// ported to exercise. `init`'s pair is `!UNCONNECTED` then `UNCONNECTED`, exactly complementary, so
// one of them is always true and its missing default can never be reached; `ring_reg`'s pair is
// `SWITCHED_MODE` then `SHARED_MODE`, which are complementary only if a MAC is always in one mode or
// the other; and `strip`'s three are `GO_REPEAT`, `RCV_FRAME`, `FORWARD_TOKEN`, which are not
// exhaustive at all. So `ring_reg` and `strip` are where a defaultless state can actually be
// reached with nothing true, and tests/test_tr_mac_op_v2.cpp drives both.
//
// The reference's answer when that happens is to stop: kernel_include/p_fsm_dec.h:292-294 makes
// FSM_TEST_LOGIC `if (_op_num_true_cond != 1) sim_pro_err_transit (st_name_str,
// _op_num_true_cond);`, which fires for ZERO true conditions exactly as it does for more than one,
// and :297-298 gives a dedicated FSM_TRANSIT_MISSING for the same purpose. This engine reaches the
// same verdict by its own route -- FsmEngine::choose returns NoTransition and RefProcess's
// op_netlab_fsm_select answers -1, which the generated `switch` has no case for -- rather than
// falling to ordinal 0, which is what would send a shared-mode station down the switched-mode path.
//
// Statistics: the model holds seven Stathandles and tr/tr_mac_op_v2.pr.m declares them, but this
// list is left empty. FsmDef::statistics is a DECLARATION list that nothing is generated from and
// that only op_stat_dim_size_get consults; decoding seven records out of a 117 200-byte binary .pr.m
// is a separate job from porting the machine, and leaving it empty cannot make a transition wrong.
const FsmDef& tr_mac_op_v2_table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = "tr_mac_op_v2";
        d.initial = "init";
        d.states = {
            {"repeat", false, "e0", "x0", "hold the ring: repeat what arrives, or take the token"},
            {"tx frs", false, "e1", "x1", "transmitting frames"},
            {"strip", false, "e2", "x2", "strip own frames off the ring -- NO DEFAULT"},
            {"restack", true, "e3", "", "pop the priority and reservation stacks"},
            {"mstacks", false, "e4", "x4", "modify the stacks"},
            {"await MA", false, "e5", "x5", "wait for the address-match flag -- NO DEFAULT"},
            {"shared", false, "e6", "x6", "shared-mode operation"},
            {"ring_reg", false, "e7", "x7", "register in the ring, then branch on mode -- NO DEFAULT"},
            {"switched", false, "e8", "x8", "switched-mode operation"},
            {"init", false, "e9", "x9", "read attributes and decide whether this MAC is used -- NO DEFAULT"},
            {"mac_not_used", false, "e10", "x10", "the MAC is unconnected and does nothing"},
            {"shared_init", false, "e11", "x11", "shared-mode initialisation"},
        };
        // In the order the generated condition chains evaluate them, each named with the
        // condition's OWN text from the generated FSM_INIT_COND / FSM_TEST_COND -- so a reader of
        // this table sees what the reference tests, not an ordinal. In chain mode the engine takes
        // the truth values from the generated chain by position and the name is documentation, but
        // it is the name tests/test_tr_mac_op_v2.cpp asserts against.
        d.transitions = {
            {"repeat", "mstacks", "RESTACK_OP", "", ""},
            {"repeat", "tx frs", "READY_TO_XMT", "", ""},
            {"repeat", "repeat", "FORWARD_TOKEN", "", ""},
            {"repeat", "repeat", "default", "", ""},
            {"tx frs", "await MA", "TX_DONE && !TK_XMIT", "", ""},
            {"tx frs", "tx frs", "RCV_FRAME", "", ""},
            {"tx frs", "strip", "TX_DONE && TK_XMIT", "", ""},
            {"tx frs", "tx frs", "default", "", ""},
            {"strip", "repeat", "GO_REPEAT", "", ""},
            {"strip", "strip", "RCV_FRAME", "", ""},
            {"strip", "strip", "FORWARD_TOKEN", "", ""},
            {"restack", "repeat", "default", "", ""},
            {"mstacks", "restack", "default", "", ""},
            {"await MA", "strip", "(RCV_FRAME)", "", ""},
            {"shared", "repeat", "default", "", ""},
            {"ring_reg", "switched", "SWITCHED_MODE", "", ""},
            {"ring_reg", "shared_init", "SHARED_MODE", "", ""},
            {"switched", "switched", "default", "", ""},
            {"init", "ring_reg", "!UNCONNECTED", "", ""},
            {"init", "mac_not_used", "UNCONNECTED", "", ""},
            {"mac_not_used", "mac_not_used", "default", "", ""},
            {"shared_init", "shared", "default", "", ""},
        };
        d.state_vars = {
            "double Tr_THT", "int Tr_F_MA", "int Tr_R_Pr", "int Tr_R_Rr", "List* Tr_S_Sr",
            "List* Tr_S_Sx", "Packet* Tr_Token", "Packet* Tr_Pkptr", "int Tr_R_Sr", "int Tr_R_Sx",
            "Objid Tr_My_Objid", "OpT_Int64 Tr_My_Address", "int Tr_My_Ring_Index",
            "Evhandle init_evh", "Ici* Tr_To_Llc_Ici_Ptr", "int Tr_Tk_Prio", "int Tr_Pm",
            "double Tr_PDU_Xmt_Time", "Evhandle Tr_I_Flag_Hndl", "int Tr_I_Flag_Hndl_OK",
            "int Tr_Ring_ID", "double Tr_THT_Exp", "double Tr_Mod_Stacks_Time", "int promiscuous",
            "TrT_Ring_Attrs* tr_attrs_ptr", "Stathandle packet_thru_handle",
            "Stathandle bit_thru_handle", "Stathandle packet_sec_thru_handle",
            "Stathandle bit_sec_thru_handle", "Stathandle ete_handle", "Stathandle global_ete_handle",
            "Objid hub_objid", "TrT_Mac_Oper_Mode mac_operational_mode", "Objid dest_mac_objid",
            "int dest_strm_index", "OmsT_Pr_Handle own_process_record_handle",
            "Boolean mac_is_part_of_bridge", "TrT_Sim_Eff_Mode tr_sim_eff_mode",
            "List* phys_layer_pkt_list_ptr", "Stathandle mac_delay_gstathandle",
            "int strm_to_higher_layer", "int strm_from_higher_layer", "int strm_to_ipx",
            "int strm_from_ipx", "Objid own_node_objid", "Boolean mac_port_of_a_gateway_node",
            "List* ring_mod_objid_list", "OmsT_Aa_Address_Handle oms_aa_handle",
            "Sbhandle reassembly_buffer", "OmsT_Pkt_Analyzer_Info* pkt_capture_info_ptr",
            "Objid mac_comp_objid", "Objid mac_attr_objid", "HsrpT_Info* hsrp_info_ptr",
        };
        d.temp_vars = {
            "int spawn_token", "int spawn_station", "double prop_delay", "int st_latency",
            "Evhandle evh", "int status", "int lowest_addr", "Objid next_mac_node_objid",
            "Objid next_node_objid", "Objid next_link_objid", "Objid rx_objid",
            "Objid* mac_objid_ptr", "Objid tx_objid", "Objid tx_comp_attr_objid",
            "Objid tx_channel_objid", "Prohandle mac_prohandle", "int number_of_links_connected",
            "Boolean mode", "Objid neighbor_op_mode", "Boolean accept",
            "List* proc_record_handle_list_ptr", "OmsT_Pr_Handle proc_record_handle",
            "Objid mod_objid", "Boolean tr_ltrace_active", "Boolean continue_traversing",
            "double current_time", "double last_transmission", "double tx_delay",
            "double tr_pk_size", "int list_size", "Objid dest_mac_comp_objid",
            "Objid dest_mac_attr_objid", "List proc_record_list", "int integer_mac_address",
        };
        d.intrpts.begsim = true;
        d.doc = "The reference's own token-ring MAC, generated from tr/tr_mac_op_v2.pr.m, driven by this engine.";
        return d;
    }();
    return def;
}

const RefModel kTrMacOpV2{"tr_mac_op_v2",
                          &tr_mac_op_v2_table(),
                          &tr_mac_op_v2,
                          &_op_tr_mac_op_v2_init,
                          &_op_tr_mac_op_v2_alloc,
                          &_op_tr_mac_op_v2_terminate,
                          &_op_tr_mac_op_v2_diag,
                          &_op_tr_mac_op_v2_svar,
                          // Seven objects, from the audit: the table of rings, `max_ring_id` and
                          // `max_address` in tr_addr_resolve_sup.ex.c, the address pools of
                          // oms_auto_addr_support.ex.c, and three more. Measured before this
                          // flag existed: two whole rings in two partitions ended three
                          // different ways in six runs at 2 and 8 threads.
                          keeps_network_wide_state("tr_mac_op_v2")};

const RefModel kSink{"sink",          &sink_table(),  &sink,         &_op_sink_init,
                     &_op_sink_alloc, &_op_sink_terminate, &_op_sink_diag, &_op_sink_svar,
                     keeps_network_wide_state("sink")};

}  // namespace

const RefModel& sink_model() { return kSink; }
const RefModel& ip_encap_v4_model() { return kIpEncapV4; }
const RefModel& tr_mac_op_v2_model() { return kTrMacOpV2; }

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
    for (const RefModel* m : {&kSink, &kIpEncapV4, &kTrMacOpV2}) {
        if (auto r = add(*m); !r && first_failure) first_failure = r;
    }
    return first_failure;
}

}  // namespace netlab::refport
