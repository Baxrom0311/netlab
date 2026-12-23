// refport_models.cpp -- the netlab table for each reference .pr.c compiled into this product.
//
// PROVENANCE: ours, but READ OFF the reference. Every state name, forced flag, transition,
// evaluation order and initial state below was extracted from the generated file's own FSM_*
// macros by sim/tools/opnet/pr_fsm_table.py, and the statistic declarations, the state-variable
// declarations and the begsim setting from the matching .pr.m. Nothing here is a design decision; a mismatch
// between this table and the generated file is a defect in the extraction, and RefProcess checks
// the two against each other at run time (the initial block, the transition targets and the
// address of the state block).

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <variant>

#include "netlab/packet/format.hpp"
#include "netlab/process/kp.hpp"
#include "netlab/process/module.hpp"
#include "struct_fields.hpp"
#include "netlab/refport/ref_process.hpp"
#include "ref_atm_device_models.hpp"
#include "ref_tail_models.hpp"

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

// The entry points ref/src/ip_system_management.pr.c defines.
void ip_system_management(void);
::VosT_Poolmem_Class_Desc* _op_ip_system_management_init(int* init_block_ptr);
void* _op_ip_system_management_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_ip_system_management_terminate(void);
void _op_ip_system_management_diag(void);
void _op_ip_system_management_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);

// The entry points ref/src/legacy_protocols.pr.c defines.
void legacy_protocols(void);
::VosT_Poolmem_Class_Desc* _op_legacy_protocols_init(int* init_block_ptr);
void* _op_legacy_protocols_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_legacy_protocols_terminate(void);
void _op_legacy_protocols_diag(void);
void _op_legacy_protocols_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);

// The entry points ref/src/router_security.pr.c defines.
void router_security(void);
::VosT_Poolmem_Class_Desc* _op_router_security_init(int* init_block_ptr);
void* _op_router_security_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_router_security_terminate(void);
void _op_router_security_diag(void);
void _op_router_security_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);

// The entry points ref/src/oms_resource_manager.pr.c defines.
void oms_resource_manager(void);
::VosT_Poolmem_Class_Desc* _op_oms_resource_manager_init(int* init_block_ptr);
void* _op_oms_resource_manager_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_oms_resource_manager_terminate(void);
void _op_oms_resource_manager_diag(void);
void _op_oms_resource_manager_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);

// The entry points ref/src/tr_llc_interface_v2.pr.c defines.
void tr_llc_interface_v2(void);
::VosT_Poolmem_Class_Desc* _op_tr_llc_interface_v2_init(int* init_block_ptr);
void* _op_tr_llc_interface_v2_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_tr_llc_interface_v2_terminate(void);
void _op_tr_llc_interface_v2_diag(void);
void _op_tr_llc_interface_v2_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);
// The entry points ref/src/tr_mac_interface.pr.c defines.
void tr_mac_interface(void);
::VosT_Poolmem_Class_Desc* _op_tr_mac_interface_init(int* init_block_ptr);
void* _op_tr_mac_interface_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_tr_mac_interface_terminate(void);
void _op_tr_mac_interface_diag(void);
void _op_tr_mac_interface_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);

// The entry points ref/src/eth_mac_v2.pr.c defines.
void eth_mac_v2(void);
::VosT_Poolmem_Class_Desc* _op_eth_mac_v2_init(int* init_block_ptr);
void* _op_eth_mac_v2_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_eth_mac_v2_terminate(void);
void _op_eth_mac_v2_diag(void);
void _op_eth_mac_v2_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);

// The entry points ref/src/tr_hub_proc.pr.c defines.
void tr_hub_proc(void);
::VosT_Poolmem_Class_Desc* _op_tr_hub_proc_init(int* init_block_ptr);
void* _op_tr_hub_proc_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_tr_hub_proc_terminate(void);
void _op_tr_hub_proc_diag(void);
void _op_tr_hub_proc_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);

// The entry points ref/src/fddi_hub_proc.pr.c defines.
void fddi_hub_proc(void);
::VosT_Poolmem_Class_Desc* _op_fddi_hub_proc_init(int* init_block_ptr);
void* _op_fddi_hub_proc_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_fddi_hub_proc_terminate(void);
void _op_fddi_hub_proc_diag(void);
void _op_fddi_hub_proc_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);

// The entry points ref/src/rpg_dispatcher.pr.c defines.
void rpg_dispatcher(void);
::VosT_Poolmem_Class_Desc* _op_rpg_dispatcher_init(int* init_block_ptr);
void* _op_rpg_dispatcher_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_rpg_dispatcher_terminate(void);
void _op_rpg_dispatcher_diag(void);
void _op_rpg_dispatcher_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);
// The entry points ref/src/rpg_mgr.pr.c defines.
void rpg_mgr(void);
::VosT_Poolmem_Class_Desc* _op_rpg_mgr_init(int* init_block_ptr);
void* _op_rpg_mgr_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_rpg_mgr_terminate(void);
void _op_rpg_mgr_diag(void);
void _op_rpg_mgr_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);
// The entry points ref/src/rpg_flow.pr.c defines.
void rpg_flow(void);
::VosT_Poolmem_Class_Desc* _op_rpg_flow_init(int* init_block_ptr);
void* _op_rpg_flow_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_rpg_flow_terminate(void);
void _op_rpg_flow_diag(void);
void _op_rpg_flow_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);
// The entry points ref/src/rpg_source.pr.c defines.
void rpg_source(void);
::VosT_Poolmem_Class_Desc* _op_rpg_source_init(int* init_block_ptr);
void* _op_rpg_source_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_rpg_source_terminate(void);
void _op_rpg_source_diag(void);
void _op_rpg_source_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);
// The entry points ref/src/rpg_onoff_source.pr.c defines.
void rpg_onoff_source(void);
::VosT_Poolmem_Class_Desc* _op_rpg_onoff_source_init(int* init_block_ptr);
void* _op_rpg_onoff_source_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_rpg_onoff_source_terminate(void);
void _op_rpg_onoff_source_diag(void);
void _op_rpg_onoff_source_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);
// The entry points ref/src/ip_vpn_config.pr.c defines.
void ip_vpn_config(void);
::VosT_Poolmem_Class_Desc* _op_ip_vpn_config_init(int* init_block_ptr);
void* _op_ip_vpn_config_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_ip_vpn_config_terminate(void);
void _op_ip_vpn_config_diag(void);
void _op_ip_vpn_config_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);
// The entry points ref/src/ip_traf_gen.pr.c defines.
void ip_traf_gen(void);
::VosT_Poolmem_Class_Desc* _op_ip_traf_gen_init(int* init_block_ptr);
void* _op_ip_traf_gen_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_ip_traf_gen_terminate(void);
void _op_ip_traf_gen_diag(void);
void _op_ip_traf_gen_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);
// The entry points ref/src/Plane.pr.c defines.
void Plane(void);
::VosT_Poolmem_Class_Desc* _op_Plane_init(int* init_block_ptr);
void* _op_Plane_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_Plane_terminate(void);
void _op_Plane_diag(void);
void _op_Plane_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);
// The entry points ref/src/fddi_mac_interface.pr.c defines.
void fddi_mac_interface(void);
::VosT_Poolmem_Class_Desc* _op_fddi_mac_interface_init(int* init_block_ptr);
void* _op_fddi_mac_interface_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_fddi_mac_interface_terminate(void);
void _op_fddi_mac_interface_diag(void);
void _op_fddi_mac_interface_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);
// The entry points ref/src/fddi_mac_v4.pr.c defines.
void fddi_mac_v4(void);
::VosT_Poolmem_Class_Desc* _op_fddi_mac_v4_init(int* init_block_ptr);
void* _op_fddi_mac_v4_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_fddi_mac_v4_terminate(void);
void _op_fddi_mac_v4_diag(void);
void _op_fddi_mac_v4_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);
// The entry points ref/src/telecom_switch.pr.c defines.
void telecom_switch(void);
::VosT_Poolmem_Class_Desc* _op_telecom_switch_init(int* init_block_ptr);
void* _op_telecom_switch_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_telecom_switch_terminate(void);
void _op_telecom_switch_diag(void);
void _op_telecom_switch_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);

// The entry points ref/src/oms_simple_cpu.pr.c defines.
void oms_simple_cpu(void);
::VosT_Poolmem_Class_Desc* _op_oms_simple_cpu_init(int* init_block_ptr);
void* _op_oms_simple_cpu_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_oms_simple_cpu_terminate(void);
void _op_oms_simple_cpu_diag(void);
void _op_oms_simple_cpu_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);

// The entry points ref/src/ams_atm_trans_v3.pr.c defines.
void ams_atm_trans_v3(void);
::VosT_Poolmem_Class_Desc* _op_ams_atm_trans_v3_init(int* init_block_ptr);
void* _op_ams_atm_trans_v3_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_ams_atm_trans_v3_terminate(void);
void _op_ams_atm_trans_v3_diag(void);
void _op_ams_atm_trans_v3_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);

// The entry points ref/src/ams_atm_sw_v3.pr.c defines.
void ams_atm_sw_v3(void);
::VosT_Poolmem_Class_Desc* _op_ams_atm_sw_v3_init(int* init_block_ptr);
void* _op_ams_atm_sw_v3_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_ams_atm_sw_v3_terminate(void);
void _op_ams_atm_sw_v3_diag(void);
void _op_ams_atm_sw_v3_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);

// The entry points ref/src/ams_atm_layer_v3.pr.c defines.
void ams_atm_layer_v3(void);
::VosT_Poolmem_Class_Desc* _op_ams_atm_layer_v3_init(int* init_block_ptr);
void* _op_ams_atm_layer_v3_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_ams_atm_layer_v3_terminate(void);
void _op_ams_atm_layer_v3_diag(void);
void _op_ams_atm_layer_v3_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);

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
                          // From the audit: the table of rings, `max_ring_id` and `max_address`
                          // in tr_addr_resolve_sup.ex.c, the address pools of
                          // oms_auto_addr_support.ex.c, and more. Measured before this
                          // flag existed: two whole rings in two partitions ended three
                          // different ways in six runs at 2 and 8 threads.
                          keeps_network_wide_state("tr_mac_op_v2")};

const RefModel kSink{"sink",          &sink_table(),  &sink,         &_op_sink_init,
                     &_op_sink_alloc, &_op_sink_terminate, &_op_sink_diag, &_op_sink_svar,
                     keeps_network_wide_state("sink")};

// ---- the three placeholders: ip/ip_system_management, ip/legacy_protocols, ip/router_security --
//
// Each is a 200-line generated file with ONE unforced state, no state variables, no function
// block and no executives: the reference's node models carry a module under these names (145, 134
// and 18 of the library's 401 devices) and the process model behind it does nothing. They are
// ported rather than re-drawn because "does nothing" comes in two different shapes here, and the
// difference is the reference's, not something to be tidied away:
//
//   * ip_system_management and router_security: state `st_0` with a `default` transition back to
//     itself (FSM_TRANSIT_FORCE at :109 of each). Every interrupt is absorbed, for ever.
//   * legacy_protocols: state `n/a` with NO transition at all -- FSM_TRANSIT_MISSING ("n/a") at
//     legacy_protocols.pr.c:109, which kernel_include/p_fsm_dec.h:297-298 expands to
//     `sim_pro_err_transit (st_name_str, 0)`. Its FIRST interrupt runs the enter executives and
//     blocks; a SECOND one has nowhere to go and the reference stops the run. So a node that
//     wires anything into `legacy_protocols` is a node the reference refuses to run, which is a
//     property of the device and has to survive the port. tests/test_placeholder_models.cpp
//     drives both shapes.
//
// `begsim intrpt` is OFF for all three, read from the .pr.m: the sixteen bytes after the attribute
// name end `00000002 00000000` where sink, ip_encap_v4 and tr_mac_op_v2 (all begsim) carry
// `0000000a 00000001`. So in a device none of them is entered at t=0, and since no stream or
// statistic wire reaches them they are never entered at all.
FsmDef placeholder_table(const char* model, const char* state, bool self_loop, const char* doc) {
    FsmDef d;
    d.model = model;
    d.initial = state;
    d.states = {{state, false, "e0", "x0", "the model's only state; it has no executives"}};
    if (self_loop) d.transitions = {{state, state, "default", "", "tr_-1"}};
    d.intrpts.begsim = false;
    d.doc = doc;
    return d;
}

const FsmDef& ip_system_management_table() {
    static const FsmDef def = placeholder_table(
        "ip_system_management", "st_0", true,
        "The reference's own ip_system_management, generated from ip/ip_system_management.pr.m: one "
        "state that absorbs every interrupt.");
    return def;
}
const FsmDef& router_security_table() {
    static const FsmDef def = placeholder_table(
        "router_security", "st_0", true,
        "The reference's own router_security, generated from ip/router_security.pr.m: one state that "
        "absorbs every interrupt.");
    return def;
}
const FsmDef& legacy_protocols_table() {
    static const FsmDef def = placeholder_table(
        "legacy_protocols", "n/a", false,
        "The reference's own legacy_protocols, generated from ip/legacy_protocols.pr.m: one state "
        "with no way out, so a second interrupt is a missing transition.");
    return def;
}

// utilities/oms/oms_resource_manager.pr.c: the module 158 devices carry as `CPU`. Two states. Its
// whole job is `Spawn`: read the module's `Resource Type`, create an `oms_simple_cpu` child with
// op_pro_create and invoke it once (:153-154). It then waits in `Wait`, which has NO outgoing
// transition (FSM_TRANSIT_MISSING at :182) -- "the primary process instance associated with the
// module, hence stay alive". The child is what the resource is; this model only owns it.
//
// It was refused until 2026-12-22 on the grounds that oms_simple_cpu "does not compile". That was
// re-measured and is no longer true: the file compiles against this tree's headers, and its link
// closure is five reference sources, all of which are now in ref/src.
const FsmDef& oms_resource_manager_table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = "oms_resource_manager";
        d.initial = "Spawn";
        d.states = {
            {"Spawn", true, "e0", "x0", "read `Resource Type`; create and invoke the oms_simple_cpu child"},
            {"Wait", false, "e1", "x1", "stay alive; NO outgoing transition"},
        };
        d.transitions = {{"Spawn", "Wait", "default", "", "tr_22"}};
        d.state_vars = {"Objid my_mod_id", "Prohandle simple_cpu_pro_handle", "char* resource_type"};
        // The one SCALAR model attribute the .pr.m declares, with its declared default: `Resource
        // Type`, a string, default "CPU". Network::add_module gives a module every attribute its
        // model declares, so the read at :130 always finds it -- which matters, because that read
        // is unchecked and the next line is strlen() of the buffer it was meant to fill. The two
        // COMPOUND attributes the .pr.m declares cannot be stated here (an AttrDef default is a
        // scalar); declare_model_attributes below supplies those.
        d.attributes = {{"Resource Type", process::AttrValue{std::string("CPU")}, "",
                         "the type of resource this module signifies", {}}};
        // utilities/oms/oms_resource_manager.pr.m sets `begsim intrpt` (the same sixteen bytes as
        // base/sink.pr.m), which is what makes the CPU exist before anything asks for it.
        d.intrpts.begsim = true;
        d.doc = "The reference's own oms_resource_manager, generated from "
                "utilities/oms/oms_resource_manager.pr.m, driven by this engine.";
        return d;
    }();
    return def;
}

// utilities/oms/oms_simple_cpu.pr.c: the CPU itself, a CHILD process -- no node model names it and
// only oms_resource_manager creates it. `Init` reads the module's `Resource Parameters` row,
// builds the background-utilisation state (oms_bgutil_static_state_create), creates the resource
// (Oms_Resource_Handle_Create, ref/src/oms_resource_support.ex.c) and publishes its handle in the
// process registry under protocol "resource". After that it is a trampoline: the resource package
// schedules a process interrupt with code OMSC_SIMPLE_CPU_SCHEDULE_CALL and an event state naming
// a procedure, and `call_func` calls it (:434-436). That is how a job's completion callback runs
// in the CPU's context rather than the requester's.
//
// `EndInit` has ONE conditional transition and no default (FSM_TRANSIT_ONLY at :402), so an
// interrupt that is not SCHEDULE_CALL is a missing transition and the reference stops.
const FsmDef& oms_simple_cpu_table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = "oms_simple_cpu";
        d.initial = "Init";
        d.states = {
            {"Init", true, "e0", "x0", "parse the resource, create it, register it"},
            {"EndInit", false, "e1", "x1", "wait for a scheduled call -- NO DEFAULT"},
            {"call_func", true, "e2", "x2", "call the procedure the event state names"},
        };
        d.transitions = {
            {"Init", "EndInit", "default", "", "tr_22"},
            {"EndInit", "call_func", "SCHEDULE_CALL", "", "tr_5"},
            {"call_func", "EndInit", "default", "", "tr_6"},
        };
        d.state_vars = {
            "Objid my_mod_id", "Objid my_node_id", "Prohandle my_prohandle", "int my_pro_id",
            "char* my_proc_model_name", "OmsT_Pr_Handle my_proc_reg_handle",
            "OmsT_Resource_Handle my_resource_handle", "int num_resources", "int contention_modeling",
            "double proc_speed_multiplier", "OmsT_Multi_Task_Info* multi_tasking_info",
            "OmsT_Bgutil_Static_State* bgutil_state_ptr", "int intrpt_code", "int intrpt_type",
        };
        d.temp_vars = {"OmsT_Resource_Function_Call_Info* call_info_ptr"};
        d.intrpts.begsim = true;
        d.doc = "The reference's own oms_simple_cpu, generated from utilities/oms/oms_simple_cpu.pr.m, "
                "driven by this engine.";
        return d;
    }();
    return def;
}

// tr/tr_llc_interface_v2.pr.c: the token-ring MAC's interface to the layer above, a CHILD process --
// tr_mac_op_v2 creates one at ref/src/tr_mac_op_v2.pr.c:427 with a TrT_Share block as parent
// memory and invokes it for every interrupt that is not the ring's own. Five states, read off the
// generated FSM_ macros (ref/src/tr_llc_interface_v2.pr.c:476-869, four lines on from the
// reference's own numbering):
//   init      forced     reads the share block, registers five statistics; SHARED_MODE / SWITCHED_MODE
//   shared    unforced   its EXIT execs take a higher-layer packet and queue it as a tr_mac_fr
//   switched  unforced   PKT_ARRIVAL / TXN_END -- NO DEFAULT
//   pkt_arr   forced     build the frame and send it to the peer MAC, or queue it
//   txn_end   forced     the transmission ended: send the next queued frame
// `init`'s pair is exhaustive only while the parent's mode is one of the two, which the parent
// guarantees by creating the child in `shared_init` or `switched` only. `switched` has no default:
// an interrupt that is neither a stream nor a self interrupt stops the model, as in the reference.
const FsmDef& tr_llc_interface_v2_table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = "tr_llc_interface_v2";
        d.initial = "init";
        d.states = {
            {"init", true, "e0", "x0", "read the parent's share block, register the statistics"},
            {"shared", false, "e1", "x1", "shared mode: queue what the higher layer sends"},
            {"switched", false, "e2", "x2", "switched mode: wait for a packet or the end of a transmission -- NO DEFAULT"},
            {"pkt_arr", true, "e3", "x3", "frame the packet and send or queue it"},
            {"txn_end", true, "e4", "x4", "the channel is free: send the next queued frame"},
        };
        d.transitions = {
            {"init", "shared", "SHARED_MODE", "", "tr_1"},
            {"init", "switched", "SWITCHED_MODE", "", "tr_19"},
            {"shared", "shared", "default", "", "tr_2"},
            {"switched", "pkt_arr", "PKT_ARRIVAL", "", "tr_23"},
            {"switched", "txn_end", "TXN_END", "", "tr_27"},
            {"pkt_arr", "switched", "default", "", "tr_25"},
            {"txn_end", "switched", "default", "", "tr_29"},
        };
        d.state_vars = {
            "TrT_Share* Tr_Share", "Stathandle packet_load_handle", "Stathandle bit_load_handle",
            "Stathandle packet_sec_load_handle", "Stathandle bit_sec_load_handle", "Stathandle comp_ind_handle",
            "double txn_channel_idle_time", "Evhandle txn_channel_idle_time_evh",
            "TrT_Sim_Eff_Mode tr_sim_eff_mode", "Objid dest_mac_objid", "int dest_strm_index",
        };
        d.temp_vars = {
            "char pk_format[255]", "Packet* pdu_pkt_ptr", "Packet* mac_frame_ptr", "Evhandle evh",
            "double bit_load", "double current_time", "int intrpt_type",
        };
        d.doc = "The reference's own tr_llc_interface_v2, generated from tr/tr_llc_interface_v2.pr.m, "
                "driven by this engine.";
        return d;
    }();
    return def;
}

// tr/tr_hub_proc: the token-ring hub, the one process of the reference's four `tr*_hub` node
// models. The library ships it as a .pr.m only; ref/src/tr_hub_proc.pr.c is what the reference's
// own op_mko wrote from it (the file's header names the manifest row). Three states, read off the
// generated FSM_ macros (ref/src/tr_hub_proc.pr.c:368-629):
//   init   unforced   ENTER: efficiency mode, statistics, log handles, a self interrupt for now.
//                     EXIT (on that interrupt): one port per point-to-point transmitter -- the
//                     duplex link behind its receiver, the link's data rate (the first one found
//                     is imposed on the rest), the module and stream at the far end, its MAC
//                     address
//   wait   unforced   PK_ARRIVAL -- NO DEFAULT
//   arrv   forced     count the frame if it is entering the ring here, and pass it to the next
//                     CONNECTED port: op_pk_deliver to the far module under transmission
//                     efficiency, op_pk_send to the transmitter otherwise
// `wait` has one transition and no default (FSM_TRANSIT_ONLY at :557): an interrupt that is not
// a stream interrupt stops the model, as in the reference.
const FsmDef& tr_hub_proc_table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = "tr_hub_proc";
        d.initial = "init";
        d.states = {
            {"init", false, "e0", "x0", "mode, statistics, log handles; on the self interrupt, the port table"},
            {"wait", false, "e1", "x1", "wait for a frame on any port -- NO DEFAULT"},
            {"arrv", true, "e2", "x2", "count the frame and pass it to the next connected port"},
        };
        d.transitions = {
            {"init", "wait", "default", "", "tr_0"},
            {"wait", "arrv", "PK_ARRIVAL", "", "tr_2"},
            {"arrv", "wait", "default", "", "tr_3"},
        };
        d.state_vars = {
            "int transceiver_count", "Tr_Hub_Port_Info* tr_hub_port_info", "Stathandle tr_ring_util_lshandle",
            "Stathandle tr_ring_thru_bps_lshandle", "Stathandle tr_ring_thru_pps_lshandle",
            "TrT_Sim_Eff_Mode tr_sim_eff_mode", "double tr_hub_data_rate",
        };
        d.temp_vars = {
            "Objid my_id", "Objid node_objid", "double link_rate", "Packet* pkptr", "int i",
            "Objid tx_objid", "Objid rx_objid", "Objid link_objid", "Objid tx_strm_objid", "Objid rx_strm_objid",
            "int tx_strm_index", "int rx_strm_index", "Objid client_node_objid", "List* pr_discovery_list",
        };
        // tr/tr_hub_proc.pr.m sets `begsim intrpt`: the sixteen bytes after the attribute name end
        // `0000000a 00000001`, as sink's and tr_mac_op_v2's do. Without it the first frame to
        // reach a hub is the interrupt that ENTERS `init`, and is never taken off its stream.
        d.intrpts.begsim = true;
        d.doc = "The reference's own tr_hub_proc, generated from tr/tr_hub_proc.pr.m by the reference's "
                "op_mko, driven by this engine.";
        return d;
    }();
    return def;
}

// fddi/fddi_hub_proc: the FDDI hub, the one process of the reference's four `fddi*_hub_adv` node
// models, generated like tr_hub_proc from a .pr.m the library ships without a .pr.c. The same
// three states and the same ring of ports (ref/src/fddi_hub_proc.pr.c:358-585); what differs is
// read, not assumed:
//   * it never looks at the link's data rate except to read it (:434) -- there is no unifying of
//     rates and no state variable for one; the statistics divide by a literal 100000000 (:253-261)
//   * the efficiency switch is fddi_tx_accelerate (ref/src/fddi_support.ex.c), from the
//     simulation attribute "FDDI Transmission Efficiency", on by default
//   * a port whose address is still FDDIC_HUB_UNINIT_MAC_ADDR is looked up again at the first
//     data frame (:228-244)
// `wait` has one transition and no default (FSM_TRANSIT_ONLY at :514), as in the token-ring hub.
const FsmDef& fddi_hub_proc_table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = "fddi_hub_proc";
        d.initial = "init";
        d.states = {
            {"init", false, "e0", "x0", "statistics, log handles, the switch; on the self interrupt, the port table"},
            {"wait", false, "e1", "x1", "wait for a frame on any port -- NO DEFAULT"},
            {"arrv", true, "e2", "x2", "count the frame and pass it to the next connected port"},
        };
        d.transitions = {
            {"init", "wait", "default", "", "tr_0"},
            {"wait", "arrv", "PK_ARRIVAL", "", "tr_2"},
            {"arrv", "wait", "default", "", "tr_3"},
        };
        d.state_vars = {
            "Objid my_id", "int transceiver_count", "Fddi_Hub_Port_Info* fddi_hub_port_info",
            "Stathandle fddi_ring_util_lshandle", "Stathandle fddi_ring_thru_bps_lshandle",
            "Stathandle fddi_ring_thru_pps_lshandle",
        };
        d.temp_vars = {
            "Objid node_objid", "double link_rate", "Packet* pkptr", "int i",
            "Objid tx_objid", "Objid rx_objid", "Objid link_objid", "Objid tx_strm_objid", "Objid rx_strm_objid",
            "int tx_strm_index", "int rx_strm_index", "Objid client_node_objid", "List* pr_discovery_list",
        };
        // fddi/fddi_hub_proc.pr.m sets `begsim intrpt` (the sixteen bytes after the attribute name
        // end `0000000a 00000001`).
        d.intrpts.begsim = true;
        d.doc = "The reference's own fddi_hub_proc, generated from fddi/fddi_hub_proc.pr.m by the reference's "
                "op_mko, driven by this engine.";
        return d;
    }();
    return def;
}

// pricing/telecom_switch: the one process of six `telecom_*` node models, and a model with
// nothing in it -- one unforced state `init` with no executives and a default transition back
// to itself (ref/src/telecom_switch.pr.c:109-128), no state variables, no function block. The
// devices exist for the reference's circuit-pricing views; in a simulation the process absorbs
// every interrupt and takes no packet off a stream. Unlike the three placeholders above,
// pricing/telecom_switch.pr.m DOES set `begsim intrpt` (`0000000a 00000001`), so it is entered
// at the start of the run.
const FsmDef& telecom_switch_table() {
    static const FsmDef def = [] {
        FsmDef d = placeholder_table(
            "telecom_switch", "init", true,
            "The reference's own telecom_switch, generated from pricing/telecom_switch.pr.m by the "
            "reference's op_mko: one state that absorbs every interrupt.");
        d.transitions = {{"init", "init", "default", "", "tr_0"}};
        d.intrpts.begsim = true;
        return d;
    }();
    return def;
}

// fddi/fddi_mac_v4.pr.m: the FDDI MAC, the process 12 of the library's 401 device models were one
// short of. The installation ships it as a .pr.m only; ref/src/fddi_mac_v4.pr.c is what the
// reference's own `op_mko -type pr` makes of it (the file's header names its manifest row). The
// table is sim/tools/opnet/pr_fsm_table.py's reading of that file.
//
// It is tr_mac_op_v2's sibling and was plainly written from the same outline: START (is there a
// link behind the transmitter? ref/src/fddi_mac_v4.pr.c:4450-4454), REG (the ring registration
// through fddi_addr_resolve_sup_v4.ex.c and oms_auto_addr_support.ex.c, :3743-3952), then CLAIM
// for a shared-mode MAC and SWITCHED for a switched one. START's pair is `!UNCONNECTED` /
// `UNCONNECTED`, complementary; REG's is `SHARED_MODE` / `SWITCHED_MODE` with no default, and
// :3748 makes the mode one or the other, so its missing default is not reachable either.
//
// What differs from token ring, and is the model's: the token is CREATED by one station per ring
// (INIT, `spawn_token`, :2227-2233), the ring's shared values -- T_Opr, the TRT timers and their event
// handles, the registered count -- live in one FddiT_Ring_Attrs per ring that every MAC of the
// ring points at (:151-214), and by default the token is not circulated at all while nobody has
// anything to send: `Fddi_Tk_Accelerate` is 1 at :172, ISSUE_TK then BLOCKS the token and
// cancels every station's TRT (fddi_tk_block, :751-804), and the next packet from above
// re-injects it where it would have been (fddi_tk_unblock). So an idle FDDI ring schedules
// nothing, which is why this model's rings are cheap and why op_ev_time had to learn
// OPC_TIME_INVALID (:790).
//
// Statistics: eleven Stathandles, left undeclared for the reason given at tr_mac_op_v2 above.
const FsmDef& fddi_mac_v4_table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = "fddi_mac_v4";
        d.initial = "START";
        d.states = {
            {"INIT", true, "e0", "", "allocate the timers, start TRT, decide whether to spawn the token"},
            {"IDLE", false, "e1", "x1", "wait: a token, a frame, a TRT expiry or a packet from above"},
            {"ISSUE_TK", true, "e2", "", "send the token on (or block it, under token acceleration)"},
            {"RCV_TK", true, "e3", "", "take the token: is it usable?"},
            {"FR_RCV", true, "e4", "", "a frame arrived: mine to strip?"},
            {"FR_STRIP", true, "e5", "", "strip my own frame off the ring"},
            {"FR_REPEAT", true, "e6", "", "copy up if addressed here, and repeat"},
            {"TRT_EXP", true, "e7", "", "TRT expired: count it late"},
            {"ENCAP", true, "e8", "", "encapsulate a packet from above and queue it"},
            {"TX_DATA", true, "e9", "", "send queued frames while the timers allow"},
            {"CLAIM", false, "e10", "x10", "register the station and bid for T_Opr"},
            {"REG", false, "e11", "x11", "register in the ring, then branch on mode -- NO DEFAULT"},
            {"SWITCHED", false, "e12", "x12", "switched-mode operation"},
            {"START", false, "e13", "x13", "is there a link? register the process -- NO DEFAULT"},
            {"UNCONN", false, "e14", "x14", "the MAC is unconnected and does nothing"},
        };
        d.transitions = {
            {"INIT", "ISSUE_TK", "spawn_token", "", ""},
            {"INIT", "IDLE", "default", "", ""},
            {"IDLE", "RCV_TK", "TK_RECEIVED", "", ""},
            {"IDLE", "FR_RCV", "RC_FRAME", "", ""},
            {"IDLE", "TRT_EXP", "TRT_EXPIRE", "", ""},
            {"IDLE", "ENCAP", "FRAME_ARRIVAL", "", ""},
            {"IDLE", "IDLE", "default", "", ""},
            {"ISSUE_TK", "IDLE", "default", "", ""},
            {"RCV_TK", "TX_DATA", "tk_usable", "", ""},
            {"RCV_TK", "ISSUE_TK", "default", "", ""},
            {"FR_RCV", "FR_STRIP", "STRIP", "", ""},
            {"FR_RCV", "FR_REPEAT", "default", "", ""},
            {"FR_STRIP", "IDLE", "default", "", ""},
            {"FR_REPEAT", "IDLE", "default", "", ""},
            {"TRT_EXP", "IDLE", "default", "", ""},
            {"ENCAP", "IDLE", "default", "", ""},
            {"TX_DATA", "ISSUE_TK", "default", "", ""},
            {"CLAIM", "INIT", "default", "", ""},
            {"REG", "CLAIM", "SHARED_MODE", "", "tr_113"},
            {"REG", "SWITCHED", "SWITCHED_MODE", "", "tr_190"},
            {"SWITCHED", "SWITCHED", "default", "", "tr_192"},
            {"START", "REG", "!UNCONNECTED", "", "tr_194"},
            {"START", "UNCONN", "UNCONNECTED", "", "tr_115"},
            {"UNCONN", "UNCONN", "default", "", "tr_116"},
        };
        d.state_vars = {
            "int ring_id", "FddiT_Timer* THT", "double T_Req", "double T_Pri[8]", "Objid my_objid",
            "int spawn_token", "OpT_Int64 my_address", "FddiT_Mac_Oper_Mode mac_operational_mode",
            "Packet* tk_pkptr", "double sync_bandwidth", "double sync_pc", "int restricted",
            "OpT_Int64 res_peer", "int tk_registered", "Ici* to_llc_ici_ptr", "int tk_trace_on",
            "int promiscuous", "int separate_sync_queueing", "FddiT_Ring_Attrs* fddi_attrs_ptr",
            "Stathandle packet_load_handle", "Stathandle bit_load_handle",
            "Stathandle packet_sec_load_handle", "Stathandle bit_sec_load_handle",
            "Stathandle packet_thru_handle", "Stathandle bit_thru_handle",
            "Stathandle packet_sec_thru_handle", "Stathandle bit_sec_thru_handle",
            "Stathandle ete_handle", "Stathandle global_ete_handle", "Boolean efficient_strip",
            "Objid dest_mac_objid", "int dest_strm_index",
            "OmsT_Pr_Handle own_process_record_handle", "double txn_channel_idle_time",
            "double last_transmission", "Boolean mac_is_bridge_port", "List* fddi_frame_list_ptr",
            "Boolean t_opr_value_changed", "double total_sync_bandwidth",
            "Stathandle mac_delay_gstathandle", "int strm_to_higher_layer",
            "int strm_from_higher_layer", "int strm_to_ipx", "int strm_from_ipx",
            "Objid own_node_objid", "Boolean mac_port_of_a_gateway_node",
            "List* ring_mod_objid_list", "OmsT_Aa_Address_Handle oms_aa_handle",
            "Sbhandle reassembly_buffer", "Objid mac_comp_objid", "Objid mac_attr_objid",
            "HsrpT_Info* hsrp_info_ptr",
        };
        // fddi/fddi_mac_v4.pr.m sets `begsim intrpt`: the sixteen bytes after the attribute's
        // name end `0000000a 00000001`, as sink's and tr_mac_op_v2's do.
        d.intrpts.begsim = true;
        d.doc = "The reference's own FDDI MAC, generated from fddi/fddi_mac_v4.pr.m by the reference's own "
                "op_mko, driven by this engine.";
        return d;
    }();
    return def;
}

// tr/tr_mac_interface.pr.m: the layer between a traffic source and the token-ring MAC in
// `tr_station_adv` -- it picks a destination address and a priority for every packet the source
// hands it, and passes what the MAC delivers on to stream 0 (the sink). The installation ships it
// as a .pr.m only; ref/src/tr_mac_interface.pr.c is what the reference's own `op_mko -type pr`
// makes of it (the file's header says how). Six states, read off the generated FSM_ macros
// (ref/src/tr_mac_interface.pr.c, six lines on from the generated file's own numbering):
//   init                unforced   register at "mac_if", create and INSTALL a `mac_request` ICI for
//                                  the whole run, self interrupt at the current time
//   reg                 unforced   one more self interrupt, so the MAC has registered
//   wait                unforced   its EXIT execs discover the node's one "protocol" = "mac"
//                                  process, read its address, ring and address handle, find the
//                                  two streams, and resolve `low dest address`/`high dest address`
//   idle                unforced   APPL_LAYER_PKT_ARRVL / MAC_LAYER_PKT_ARRVL -- NO DEFAULT
//   appl layer arrival  forced     draw a priority and a destination, send to the MAC
//   mac layer arrival   forced     send to stream 0
// `idle` has no default: its EXIT execs call op_pk_get on whatever stream interrupted, and an
// interrupt that is not a stream stops the model, as in the reference. The two attributes are the
// model's own, both defaulting to the symbol that means -2 ("Minimum Dest Address" / "Maximum Dest
// Address", MIN_DEST_ADDR and MAX_DEST_ADDR at ref/src/tr_mac_interface.pr.c:31-32; "Broadcast" is
// -1): together they mean "any end-station MAC of the network, drawn per packet".
const FsmDef& tr_mac_interface_table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = "tr_mac_interface";
        d.initial = "init";
        d.states = {
            {"init", false, "e0", "x0", "register at mac_if, install the request ICI, self interrupt"},
            {"reg", false, "e1", "x1", "let the MAC register: one more self interrupt"},
            {"idle", false, "e2", "x2", "wait for a packet from the source or from the MAC -- NO DEFAULT"},
            {"appl layer arrival", true, "e3", "x3", "choose priority and destination, send to the MAC"},
            {"mac layer arrival", true, "e4", "x4", "pass the delivered packet to stream 0"},
            {"wait", false, "e5", "x5", "discover the MAC, read its address and ring, resolve the destination range"},
        };
        d.transitions = {
            {"init", "reg", "default", "", "tr_0"},
            {"reg", "wait", "default", "", "tr_12"},
            {"idle", "appl layer arrival", "APPL_LAYER_PKT_ARRVL", "", "tr_4"},
            {"idle", "mac layer arrival", "MAC_LAYER_PKT_ARRVL", "", "tr_9"},
            {"appl layer arrival", "idle", "default", "", "tr_5"},
            {"mac layer arrival", "idle", "default", "", "tr_10"},
            {"wait", "idle", "default", "", "tr_13"},
        };
        d.state_vars = {
            "Objid my_id", "Objid own_node_objid", "Objid subnet_objid", "Prohandle own_prohandle",
            "char proc_model_name[20]", "OmsT_Pr_Handle own_process_record_handle", "int outstrm_to_mac",
            "int instrm_from_mac", "Ici* intf_mac_req_iciptr", "int low_dest_index", "int high_dest_index",
            "OpT_Int64 station_addr", "Packet* pkptr", "Objid ring_id", "Distribution* prio_dist_ptr",
            "OpT_uInt64 destination_address", "OmsT_Aa_Address_Handle oms_aa_handle",
        };
        d.temp_vars = {
            "List* proc_record_handle_list_ptr", "int record_handle_list_size", "OmsT_Pr_Handle process_record_handle",
            "Objid mac_module_objid", "Objid mac_comp_objid", "Objid mac_attr_objid", "int intrpt_type",
            "int intrpt_strm", "OpT_Int64 dest_addr", "int num_tries", "double priority", "char err_msg[128]",
            "int low_dest_addr", "int high_dest_addr", "int integer_mac_address",
        };
        d.attributes = {
            {"low dest address", process::AttrValue{std::int64_t{-2}}, "", "Minimum Dest Address (-2); Broadcast is -1", {}},
            {"high dest address", process::AttrValue{std::int64_t{-2}}, "", "Maximum Dest Address (-2); Broadcast is -1", {}},
        };
        // tr/tr_mac_interface.pr.m sets `begsim intrpt` (the same sixteen bytes as sink's).
        d.intrpts.begsim = true;
        d.doc = "The reference's own tr_mac_interface, generated from tr/tr_mac_interface.pr.m by the "
                "reference's op_mko, driven by this engine.";
        return d;
    }();
    return def;
}

// atm/ams_atm_trans_v3, ams_atm_sw_v3 and ams_atm_layer_v3: the three processes every ATM switch
// and gateway of the reference carries (atm*_crossconn_adv, atm*_cloud_adv, the ATM gateways), read
// off the generated FSM_ macros by sim/tools/opnet/pr_fsm_table.py, each condition named with its
// own text. `begsim intrpt` is on for all three and `endsim intrpt` for the switch alone (the .pr.m
// bytes after each name end `0000000a 00000001`; trans and layer carry `0000000a 00000000` and
// `00000002 00000000` for endsim).
const FsmDef& ams_atm_trans_v3_table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = "ams_atm_trans_v3";
        d.initial = "INIT";
        d.states = {
            {"INIT", true, "e0", "", ""},
            {"wait", false, "e1", "x1", ""},
            {"ATM cell", true, "e2", "", ""},
            {"control cell", true, "e3", "", ""},
            {"data cell", true, "e4", "", ""},
            {"config", false, "e5", "x5", ""},
        };
        d.transitions = {
            {"INIT", "config", "default", "", ""},
            {"wait", "wait", "EVENT_STORED", "", ""},
            {"wait", "ATM cell", "default", "", ""},
            {"ATM cell", "control cell", "CONTROL_CELL", "", ""},
            {"ATM cell", "data cell", "default", "", ""},
            {"control cell", "wait", "default", "", ""},
            {"data cell", "wait", "default", "", ""},
            {"config", "wait", "NOTIFY_COMPLETE", "", ""},
            {"config", "config", "default", "", ""},
        };
        d.state_vars = {
            "AtmT_ATM_State* atm_state_ptr", "char pid_string[64]", "Objid my_id",
            "AmsT_Neighbor_Data* nbr_data_ptr", "List stored_event_list",
            "int stored_event_pending", "Objid layer_module_id", "Objid sw_module_id",
            "int to_layer_stream_index", "double vp_vc_delay", "double vp_delay",
            "List switch_list", "AtmT_Switch_Info* switch_array", "int switch_count",
            "Boolean debug_mode", "Boolean log_written", "Boolean tag_log_written",
            "AtmT_UPC_Config* cbr_upc_ptr", "AtmT_UPC_Config* vbr_upc_ptr",
            "AtmT_UPC_Config* abr_upc_ptr", "AtmT_UPC_Config* ubr_upc_ptr",
            "Boolean UPC_function_option",
        };
        d.temp_vars = {
            "Packet* atm_cell_pkptr", "int payload_type", "int vci_value", "int vpi_value",
            "int port_value", "char msg_string[256]", "Boolean stored_event_flag",
            "AmsT_Event_Info* event_ptr", "AtmT_Port_Desc* pdesc_ptr", "AtmT_VP_Desc* vp_ptr",
            "AtmT_VC_Desc* vc_ptr", "int intrpt_strm", "int upc_status", "Evhandle evh",
            "AtmT_Cell_Header_Fields* atm_cell_pk_fd_ptr", "AmsT_Traf_Contract* traf_contract_ptr",
            "AtmT_Call_Desc* call_desc_ptr", "AtmT_UPC_Config* upc_ptr", "int upc_config_option",
            "int the_class", "int call_ref",
        };
        d.intrpts.begsim = true;
        d.doc = "The reference's own ATM translator: per-port UPC and VPI/VCI translation, from atm/ams_atm_trans_v3.pr.c.";
        return d;
    }();
    return def;
}

const FsmDef& ams_atm_sw_v3_table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = "ams_atm_sw_v3";
        d.initial = "Init";
        d.states = {
            {"Init", true, "e0", "", ""},
            {"Wait", false, "e1", "x1", ""},
            {"Config", false, "e2", "x2", ""},
            {"VD/D", true, "e3", "", ""},
            {"Source_R1", true, "e4", "", ""},
            {"Fabric Delay", true, "e5", "", ""},
            {"Enqueue", true, "e6", "", ""},
            {"Dequeue", true, "e7", "", ""},
            {"Cell_Arrival", true, "e8", "", ""},
            {"Cloud", false, "e9", "x9", ""},
        };
        d.transitions = {
            {"Init", "Config", "default", "", ""},
            {"Wait", "Enqueue", "END_FABRIC_DELAY", "", ""},
            {"Wait", "Dequeue", "CELL_TRANSMIT", "", ""},
            {"Wait", "Cell_Arrival", "!ATM_CLOUD && CELL_ARRIVAL", "", ""},
            {"Wait", "Wait", "EVENT_STORED", "", ""},
            {"Wait", "Wait", "ENDSIM", "", ""},
            {"Wait", "Cloud", "ATM_CLOUD && CELL_ARRIVAL", "", ""},
            {"Config", "Config", "!NOTIFY_COMPLETE", "", ""},
            {"Config", "Wait", "default", "", ""},
            {"VD/D", "Source_R1", "default", "", ""},
            {"Source_R1", "Dequeue", "SEND_BRM", "", ""},
            {"Source_R1", "Fabric Delay", "default", "", ""},
            {"Fabric Delay", "Wait", "!ZERO_FABRIC_DELAY", "", ""},
            {"Fabric Delay", "Enqueue", "ZERO_FABRIC_DELAY", "", ""},
            {"Enqueue", "Wait", "default", "", ""},
            {"Dequeue", "Wait", "default", "", ""},
            {"Cell_Arrival", "VD/D", "LK_TRAF && VSVD_ON && !SIG_CELL", "", ""},
            {"Cell_Arrival", "Source_R1", "APP_TRAFFIC && !SIG_CELL", "", ""},
            {"Cell_Arrival", "Fabric Delay", "(LK_TRAF && !VSVD_ON) || (SIG_CELL)", "", ""},
            {"Cloud", "Wait", "ENDSIM || EVENT_STORED", "", ""},
            {"Cloud", "Cloud", "CELL_ARRIVAL", "", ""},
        };
        d.state_vars = {
            "char pid_string[128] ; /* State variables for frequently used internal info. */",
            "Objid my_id",
            "AmsT_Neighbor_Data* nbr_data_ptr ; /* State variables for neighbor notification. */",
            "List stored_event_list", "int stored_event_pending",
            "Objid layer_module_id ; /* Variables initialized after neighbor notification */",
            "Objid tlx_module_id", "int from_layer_stream_index", "int from_tlx_stream_index",
            "AtmT_ATM_State* atm_state_ptr ; /* Pointer that contains all state information */",
            "Boolean debug_mode ; /* Debug mode indicator for trace information */",
            "double fabric_delay ; /* Fabric delay value for this switch in seconds */",
            "Evhandle evh ; /* Generic event handle for scheduled event checking */",
            "List* pkt_list ; /* List that stores packets waiting to be switched */",
            "/* through the switch fabric */",
            "Boolean vsvd_mode ; /* Feedback scheme and VSVD mode for ABR */",
            "int feedback_scheme ; /* Type of ABR feedback scheme - ERICA or EFCI */",
            "OmsT_Dim_Stat_Handle acr_handle[AMSC_ATM_MAX_DIMENSION_INDEX] ; /* Statistic handles for standard statistics */",
            "Boolean acr_stat_reg_status[AMSC_ATM_MAX_DIMENSION_INDEX]",
            "int vpi_value ; /* Cell information obtain from the ATM cell header */",
            "int vci_value", "int port_value", "int pt_index",
            "AtmT_Port_Desc* pdesc_ptr ; /* Pointers for port information, VP and VC information */",
            "AtmT_VP_Desc* vp_ptr", "AtmT_VC_Desc* vc_ptr",
            "AtmT_Port_Desc* input_pdesc_ptr ; /* Input port descriptors and VP/VC information */",
            "AtmT_VP_Desc* input_vp_ptr", "AtmT_VC_Desc* input_vc_ptr",
            "AtmT_Call_Desc* call_dsptr ; /* Call description pointer */",
            "Boolean rm_cell_flag ; /* Flag that indicates that this is an RM cell */",
            "int cell_count ; /* Cell count for compound cell mode and the buffer */",
            "/* where the cell belongs */",
            "int input_port ; /* Input port information for the arriving cell */", "int input_vpi",
            "int input_vci", "Boolean sim_efficiency ; /* Simulation efficiency mode */",
            "AtmT_Trace_Info tr_info ; /* Trace information pointer */",
            "char debug_string[25] ; /* String for displaying ABR port trace */",
            "int direc ; /* Direction of the RM cell and CCR from the RM cell */",
            "double ccr_new", "List* call_info_lptr", "List* queue_info_lptr",
            "short int log_written ; /* Flag that indicates that a log has been written */",
            "/* This variable tracks two logs and they are */",
            "/* 1. Cell Loss due to inadequate buffer & */",
            "/* 2. No EPD/PPD support for bgutil traffic. */",
            "/* It sets BIT 0 (LSB) for cell loss log and sets */",
            "/* BIT 1 (LSB + 1) for other log. */", "double curr_sim_time",
            "Boolean acr_log_written ; /* Flag that indicates if the ACR less than TCR log has been written. */",
            "double* port_last_txn_end_time ; /* Array of scheduled transmission times for cells in each port */",
            "double cell_loss_ratio ; /* The ratio of cells discarded to the th total number of cells submitted to this cloud */",
            "OmsT_Dist_Handle cell_latency_dhandle ; /* Distribution Handle to obtain PDF outcomes for cell latency cloud nodes */",
            "Boolean atm_cloud_flag ; /* A flag to indicate if the surrounding node is an ATM Cloud */",
            "int clp_value", "int call_ref_in_pkt",
            "Boolean record_atm_vc_shandle ; /* Flag that indicates that the ATM VC Statistics Handles need to */",
            "/* be setup on this node. */",
            "AtmT_Connection_Handle atm_connection_handle ; /* Connection handle of the current packet */",
            "OmsT_Qm_Queue_Info* queue_info_ptr ; /* Pointer to the Queue info struture for a given queue in the port */",
            "Boolean apply_ABR_rules ; /* Flag set to TRUE when the ABR rules need to be applied */",
            "/* but the process is busy */",
            "Stathandle cloud_cell_latency_shandle ; /* Stathandles for Cloud node */",
            "Stathandle cloud_cells_fwd_shandle", "Stathandle cloud_bits_fwd_shandle",
            "Stathandle cloud_cells_rcvd_shandle", "Stathandle cloud_bits_rcvd_shandle",
            "Stathandle cloud_cells_dropped_shandle",
        };
        d.temp_vars = {
            "Boolean stored_event_flag", "AmsT_Event_Info* event_ptr", "double pcr", "double mcr",
            "int intrpt_type", "int intrpt_code", "int intrpt_strm", "int CI", "int NI", "int BN",
            "double ER", "double CCR", "double MCR", "Boolean cell_destination",
            "Boolean cell_source", "Packet* payload_pkptr", "Packet* atm_cell_pkptr",
            "AtmT_Frame_Fields* pk_fd_ptr", "char disp_string[512]", "int stream_index",
            "double tx_delay", "double latency", "OmsT_Qm_Queue_Pool* pool_ptr",
            "OmsT_Qm_Info* qm_info", "OmsT_Qm_Queue_Info* q_info_ptr", "Ici* qos_ici_ptr",
            "int queue_index", "double pkt_deq_t", "double extra_time_for_next_cell_send",
            "Boolean dequeue_ok",
        };
        d.intrpts.begsim = true;
        d.intrpts.endsim = true;
        d.doc = "The reference's own ATM switch fabric: queueing, scheduling and ABR rate control, from atm/ams_atm_sw_v3.pr.c.";
        return d;
    }();
    return def;
}

const FsmDef& ams_atm_layer_v3_table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = "ams_atm_layer_v3";
        d.initial = "init";
        d.states = {
            {"init", true, "e0", "", ""},
            {"wait", false, "e1", "x1", ""},
            {"AAL int", true, "e2", "", ""},
            {"from mgmt", true, "e3", "", ""},
            {"to AAL", true, "e4", "", ""},
            {"notif", false, "e5", "x5", ""},
            {"MGMT int", true, "e6", "", ""},
            {"from AAL", true, "e7", "", ""},
            {"reg", false, "e8", "x8", ""},
        };
        d.transitions = {
            {"init", "notif", "default", "", ""},
            {"wait", "AAL int", "AAL_INTRPT", "", ""},
            {"wait", "from mgmt", "MGMT_CELL", "", ""},
            {"wait", "to AAL", "TLX_CELL", "", ""},
            {"wait", "MGMT int", "MGMT_INTRPT", "", ""},
            {"wait", "from AAL", "AAL_CELL", "", ""},
            {"wait", "wait", "EVENT_STORED", "", ""},
            {"wait", "wait", "default", "", ""},
            {"AAL int", "wait", "default", "", ""},
            {"from mgmt", "wait", "default", "", ""},
            {"to AAL", "wait", "default", "", ""},
            {"notif", "reg", "NOTIFY_COMPLETE", "", ""},
            {"notif", "notif", "default", "", ""},
            {"MGMT int", "wait", "default", "", ""},
            {"from AAL", "wait", "default", "", ""},
            {"reg", "wait", "ATM_ADDR_RESOLVED", "", ""},
            {"reg", "reg", "default", "", ""},
        };
        d.state_vars = {
            "AtmT_ATM_State atm_state ; /* State variables for VP/VC tracking. */",
            "int my_address ; /* State variables for frequently used internal info. */",
            "char pid_string[64]", "Objid my_id", "Objid own_node_objid",
            "Boolean atm_address_resolved ; /* Boolean flag to indicate that the ATM */",
            "/* address has been resolved */", "OmsT_Aa_Address_Handle oms_addr_handle",
            "Boolean atm_address_registered ; /* Boolean flag to indicate that the ATM */",
            "/* address has been registered */",
            "AmsT_Neighbor_Data* nbr_data_ptr ; /* State variables for neighbor notification. */",
            "List stored_event_list", "int stored_event_pending",
            "Objid aal_module_id ; /* State variables for AAL module object IDs */",
            "/* and stream indices. */",
            "Ici* to_aal_conn_iciptr ; /* ICI to communicate with the AAL layer */",
            "/* There are no signals exchanged between AAL */",
            "/* and the ATM Layer and the primitives are */",
            "/* always Data Indication prmitives. */", "int to_aal_stream_index",
            "int from_aal_stream_index",
            "OmsT_Pr_Handle own_process_record_handle ; /* State variable for the model-wide registry. */",
            "Objid mgmt_module_id ; /* State variables for tracking neighbors. */",
            "Objid tlx_module_id", "List switch_list", "AtmT_Switch_Info* switch_array",
            "int switch_count", "Evhandle notif_evh", "Evhandle addr_evh",
            "Stathandle ete_delay_local_shandle ; /* Define statistic collection handles. */",
            "Stathandle ete_delay_global_shandle", "Stathandle CDV_local_shandle",
            "Stathandle CDV_global_shandle",
            "Stathandle ete_delay_qos_shandle[AMSC_QOS_CLASS_COUNT]",
            "Stathandle ete_delay_qos_local_shandle[AMSC_QOS_CLASS_COUNT]",
            "Stathandle CDV_qos_shandle[AMSC_QOS_CLASS_COUNT]",
            "Stathandle CDV_qos_local_shandle[AMSC_QOS_CLASS_COUNT]",
        };
        d.temp_vars = {
            "int class_index", "Packet* user_data_pkptr", "Packet* atm_cell_pkptr",
            "int cell_count", "int vci_value", "int vpi_value", "int port_value",
            "Ici* vc_handle_ptr", "int aal_type", "Packet* bgutil_pkptr", "int out_stream_index",
            "int payload_type", "Evhandle evh", "AtmT_Call_Desc* call_desc_ptr",
            "AtmT_Port_Desc* pdesc_ptr", "AtmT_VP_Desc* vp_ptr", "AtmT_VC_Desc* vc_ptr",
            "AtmT_Connection_Handle atm_connection_handle",
            "AtmT_Conn_Stat_Handles* per_vc_stat_handles_ptr", "AtmT_Conn_Status conn_status",
            "AmsT_Event_Info* event_ptr", "int stored_event_flag", "int intrpt_type",
            "Objid intrpt_source", "int intrpt_code", "int intrpt_strm", "Ici* intrpt_ici",
            "Prohandle own_prohandle", "char proc_model_name[128]",
            "AtmT_Cell_Header_Fields* atm_cell_fd_ptr",
        };
        d.intrpts.begsim = true;
        d.doc = "The reference's own ATM layer: owns the node's ATM state and joins the AAL to the switch, from atm/ams_atm_layer_v3.pr.c.";
        return d;
    }();
    return def;
}

// ethcoax/eth_mac_v2: the coax Ethernet MAC -- CSMA/CD on a bus -- of the reference's
// `ethcoax_station_adv` and its four `ethcoax*_bridge_adv`. The library ships it as a .pr.m only;
// ref/src/eth_mac_v2.pr.c is what the reference's own op_mko wrote from it (the file's header names
// the manifest row). Eleven states, read off the generated FSM_ macros (ref/src/eth_mac_v2.pr.c
// :676-1617); numbers are the generated state indices:
//   0  INIT       unforced  ENTER: the `MAC Parameters` row, the address handle, fourteen
//                           statistics, a self interrupt for now. EXIT: the address, the process
//                           registry, THE BUS TRANSMITTER on output stream 0 and its channel's
//                           data rate (:768-800, finding K88), the LLC ICI, promiscuous mode,
//                           bridge / IPX / ARP neighbours, a second self interrupt for now
//   10 start      unforced  EXIT: the address again (auto-addressing may have moved it), the
//                           registry record (`mac_type` "eth_coax")
//   1  TX_WAIT    unforced  ENTER: stat interrupts off. EXIT: accept a frame from below or above
//   2  FRM_START  forced    take the head of the queue, attempts = 0, `Frame Waiting` = 1
//   3  DEF_WAIT   unforced  ENTER: stat interrupts on. Leaves on a DEFERENCE stat interrupt at 0
//   4  TX_START   forced    copy the frame, attempts++, `Frame Waiting` = 0, send the copy
//   5  TXEV_WAIT  unforced  COLLISION on the collision-detect stat going to 1, FRM_END on the
//                           transmitter's busy stat going to 0
//   6  COLLISION  unforced  count it, a self interrupt JAM_SIZE (32) bit times on, stat
//                           interrupts off, frag_time = now - frame_start_time
//   7  TX_ABORT   forced    `abort` to the transmitter channel; late if frag_time > 512 bit times,
//                           excess at attempts >= 16, otherwise retransmit pending
//   8  BACKOFF    unforced  (int) uniform(0, max_backoff) slots of 512 bit times, max_backoff 2 on
//                           the first collision and doubling up to the tenth attempt
//   9  FRM_END    forced    all interrupts on, the stored frame destroyed
// States are in the generated index order and each state's transitions in the order its condition
// chain tests them, which is what RefProcess binds them by. Five transitions carry an executive
// the generated chain runs itself and the table therefore leaves blank: SET_ENTRY (reentry = 0)
// into COLLISION and into BACKOFF, SET_REENTRY (reentry = 1) on the two self-loops of those
// states, and SET_FRM_WAIT (`Frame Waiting` = 1) from BACKOFF to DEF_WAIT.
const FsmDef& eth_mac_v2_table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = "eth_mac_v2";
        d.initial = "INIT";
        d.states = {
            {"INIT", false, "e0", "x0", "attributes and statistics; on the self interrupt, the address, the bus transmitter and its data rate, the neighbours"},
            {"TX_WAIT", false, "e1", "x1", "wait for a frame from above; physical-layer statistics masked"},
            {"FRM_START", true, "e2", "", "dequeue the frame, zero the attempts, raise Frame Waiting"},
            {"DEF_WAIT", false, "e3", "x3", "wait for the deference variable to fall"},
            {"TX_START", true, "e4", "", "send a copy of the frame to the bus transmitter"},
            {"TXEV_WAIT", false, "e5", "x5", "wait for a collision or for the transmitter to fall idle"},
            {"COLLISION", false, "e6", "x6", "jam for 32 bit times"},
            {"TX_ABORT", true, "e7", "", "abort the transmitter channel and classify the collision"},
            {"BACKOFF", false, "e8", "x8", "truncated binary exponential backoff"},
            {"FRM_END", true, "e9", "", "discard the stored frame"},
            {"start", false, "", "x10", "confirm the address after auto-addressing"},
        };
        d.transitions = {
            {"INIT", "start", "default", "", "tr_133"},
            {"start", "TX_WAIT", "default", "", "tr_134"},
            {"TX_WAIT", "FRM_START", "FRAME_ARRIVAL && !QUEUE_EMPTY", "", "tr_1_0"},
            {"TX_WAIT", "TX_WAIT", "default", "", "tr_1_1"},
            {"FRM_START", "TX_START", "DEFERENCE_OFF", "", "tr_2_0"},
            {"FRM_START", "DEF_WAIT", "default", "", "tr_2_1"},
            {"DEF_WAIT", "TX_START", "DEFERENCE_LOW", "", "tr_3_0"},
            {"DEF_WAIT", "DEF_WAIT", "default", "", "tr_3_1"},
            {"TX_START", "TXEV_WAIT", "default", "", "tr_4_0"},
            {"TXEV_WAIT", "COLLISION", "COLL_DET_HIGH", "", "tr_5_0"},
            {"TXEV_WAIT", "FRM_END", "XMITTING_LOW", "", "tr_5_1"},
            {"TXEV_WAIT", "TXEV_WAIT", "default", "", "tr_5_2"},
            {"COLLISION", "TX_ABORT", "JAM_END", "", "tr_6_0"},
            {"COLLISION", "COLLISION", "default", "", "tr_6_1"},
            {"TX_ABORT", "FRM_END", "EXCESS_COL || LATE_COL", "", "tr_7_0"},
            {"TX_ABORT", "BACKOFF", "default", "", "tr_7_1"},
            {"BACKOFF", "TX_START", "BACKOFF_END && DEFERENCE_OFF", "", "tr_8_0"},
            {"BACKOFF", "DEF_WAIT", "BACKOFF_END && DEFERENCE_ON", "", "tr_8_1"},
            {"BACKOFF", "BACKOFF", "default", "", "tr_8_2"},
            {"FRM_END", "TX_WAIT", "QUEUE_EMPTY", "", "tr_9_0"},
            {"FRM_END", "FRM_START", "default", "", "tr_9_1"},
        };
        d.state_vars = {
            "int frame_waiting", "int attempts", "int tx_comp_status", "int max_backoff", "Packet* current_frame",
            "Packet* arriv_frame", "double frame_start_time", "Ici* llc_iciptr", "Objid tx_objid",
            "Objid tx_channel_objid", "OpT_Int64 my_address", "Objid my_objid", "double bit_rate", "double frag_time",
            "int reentry", "int promis", "Boolean mac_port_of_a_bridge_switch_node",
            "OmsT_Pr_Handle own_process_record_handle", "Objid own_node_objid", "Prohandle own_prohandle",
            "char proc_model_name[20]", "Stathandle frame_handle", "Stathandle packet_load_handle",
            "Stathandle bit_load_handle", "Stathandle packet_sec_load_handle", "Stathandle bit_sec_load_handle",
            "Stathandle collision_num_handle", "Stathandle packet_thru_handle", "Stathandle bit_thru_handle",
            "Stathandle packet_sec_thru_handle", "Stathandle bit_sec_thru_handle", "Stathandle ete_handle",
            "Stathandle global_ete_handle", "Stathandle retrans_handle", "double eth_mac_global_ete_delay",
            "int strm_to_ip", "int strm_from_ip", "int strm_to_ipx", "int strm_from_ipx",
            "OmsT_Aa_Address_Handle oms_aa_handle", "Objid mac_comp_objid", "Objid mac_attr_objid",
        };
        d.temp_vars = {
            "Packet* tx_frame", "double backoff_slots", "Evhandle evh", "char str[512]", "Objid tx_comp_attr_objid",
            "int my_32bit_address", "Objid mod_objid", "List* proc_record_handle_list_ptr",
            "OmsT_Pr_Handle proc_record_handle", "int intrpt_strm", "int intrpt_type",
        };
        // ethcoax/eth_mac_v2.pr.m sets `begsim intrpt` (the sixteen bytes after the attribute name
        // end `0000000a 00000001`) and `subqueue count` 1: the model queues frames from above in
        // subqueue 0 (ref/src/eth_mac_v2.pr.c:566).
        d.intrpts.begsim = true;
        d.subqueue_count = 1;
        d.doc = "The reference's own eth_mac_v2, generated from ethcoax/eth_mac_v2.pr.m by the reference's "
                "op_mko, driven by this engine.";
        return d;
    }();
    return def;
}

// fddi/fddi_mac_interface.pr.m: the FDDI twin of tr_mac_interface above, between the source and
// fddi_mac_v4 in `fddi_station_adv`. Shipped as a .pr.m only; ref/src/fddi_mac_interface.pr.c is
// what the reference's own op_mko makes of it. The FSM is tr_mac_interface's -- the same six
// states, the same seven transitions, the same tr_ labels (ref/src/fddi_mac_interface.pr.c:272-675)
// -- and the code differs in four places: no priority distribution (every frame is `pri` 0), a
// service class drawn per frame from op_dist_uniform (1.0) against the model's own `async mix`
// (asynchronous when the draw is <= the mix, :432-447), `tk_class` always non-restricted, and the
// branch that tr_mac_interface leaves at -4 (finding K76) seeds its variable with the
// destination before the call here (:409-413). `async mix` is the model's third attribute; its default is the symbol
// "50%", 0.5 (the map in the .pr.m: 0% 0.0, 25% 0.25, 50% 0.5, 75% 0.75, 100% 1.0).
const FsmDef& fddi_mac_interface_table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = "fddi_mac_interface";
        d.initial = "init";
        d.states = {
            {"init", false, "e0", "x0", "register at mac_if, install the request ICI, self interrupt"},
            {"reg", false, "e1", "x1", "let the MAC register: one more self interrupt"},
            {"idle", false, "e2", "x2", "wait for a packet from the source or from the MAC -- NO DEFAULT"},
            {"appl layer arrival", true, "e3", "x3", "choose destination and service class, send to the MAC"},
            {"mac layer arrival", true, "e4", "x4", "pass the delivered packet to stream 0"},
            {"wait", false, "e5", "x5", "discover the MAC, read its address and ring, resolve the destination range"},
        };
        d.transitions = {
            {"init", "reg", "default", "", "tr_0"},
            {"reg", "wait", "default", "", "tr_12"},
            {"idle", "appl layer arrival", "APPL_LAYER_PKT_ARRVL", "", "tr_4"},
            {"idle", "mac layer arrival", "MAC_LAYER_PKT_ARRVL", "", "tr_9"},
            {"appl layer arrival", "idle", "default", "", "tr_5"},
            {"mac layer arrival", "idle", "default", "", "tr_10"},
            {"wait", "idle", "default", "", "tr_13"},
        };
        d.state_vars = {
            "Objid my_id", "Objid own_node_objid", "Objid subnet_objid", "Prohandle own_prohandle",
            "char proc_model_name[20]", "OmsT_Pr_Handle own_process_record_handle", "int outstrm_to_mac",
            "int instrm_from_mac", "Ici* intf_mac_req_iciptr", "int low_dest_index", "int high_dest_index",
            "OpT_Int64 station_addr", "Packet* pkptr", "Objid ring_id", "double async_mix",
            "OpT_Int64 destination_address", "OmsT_Aa_Address_Handle oms_aa_handle", "Objid mac_comp_objid",
            "Objid mac_attr_objid",
        };
        d.temp_vars = {
            "List* proc_record_handle_list_ptr", "int record_handle_list_size", "OmsT_Pr_Handle process_record_handle",
            "Objid mac_module_objid", "int intrpt_type", "int intrpt_strm", "OpT_Int64 dest_addr", "int num_tries",
            "double dval", "int svc_type", "char err_msg[128]", "int low_dest_addr", "int high_dest_addr",
            "int integer_station_addr",
        };
        d.attributes = {
            {"low dest address", process::AttrValue{std::int64_t{-2}}, "", "Minimum Dest Address (-2); Broadcast is -1", {}},
            {"high dest address", process::AttrValue{std::int64_t{-2}}, "", "Maximum Dest Address (-2); Broadcast is -1", {}},
            {"async mix", process::AttrValue{0.5}, "", "symbol 50%: the share of frames sent asynchronous", {}},
        };
        // fddi/fddi_mac_interface.pr.m sets `begsim intrpt`, as tr_mac_interface.pr.m does.
        d.intrpts.begsim = true;
        d.doc = "The reference's own fddi_mac_interface, generated from fddi/fddi_mac_interface.pr.m by the "
                "reference's op_mko, driven by this engine.";
        return d;
    }();
    return def;
}

// tutorial_req/module/hla/Plane.pr.m: the process of the HLA tutorial's `Plane` node, shipped as
// a .pr.m only (ref/src/Plane.pr.c is op_mko's). Two states (ref/src/Plane.pr.c:121-161): `init`,
// forced, keeps the node's object id; `wait`, unforced, returns to itself on every interrupt, and
// on a REGULAR one reads the node's position "to have animation updated" (:153) and throws it away. The
// .pr.m sets `begsim intrpt` (the bytes of tr_mac_interface.pr.m's) and an `intrpt interval` of
// 1.0 s, so the first regular interrupt comes at 1 s -- and op_ima_obj_pos_get is REFUSED by name
// here (src/opnet_c_shim.cpp: its last three results are geocentric x, y, z, which this product
// does not compute). The model runs until then and stops there, by name.
const FsmDef& Plane_table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = "Plane";
        d.initial = "init";
        d.states = {
            {"init", true, "e0", "", "keep the parent node's object id"},
            {"wait", false, "", "x1", "on a regular interrupt, read the node's position and discard it"},
        };
        d.transitions = {
            {"init", "wait", "default", "", "tr_0"},
            {"wait", "wait", "default", "", "tr_1"},
        };
        d.state_vars = {"Objid parent_id"};
        d.intrpts.begsim = true;
        d.intrpts.interval = SimTime::from_seconds(1.0);
        d.doc = "The reference's own Plane (the HLA tutorial's node process), generated from its .pr.m by the "
                "reference's op_mko, driven by this engine.";
        return d;
    }();
    return def;
}

// ip/ip_traf_gen.pr.m: a source and sink of raw IP traffic, above ip_encap_v4 in
// ethernet_ip_station_adv and ppp_ip_station_adv. Shipped as a .pr.m only (ref/src/ip_traf_gen.pr.c
// is op_mko's). Two states (ref/src/ip_traf_gen.pr.c:418-477): `init`, forced, creates the
// ip_encap_req_v4 ICI, registers the five local statistics, takes a higher-layer protocol id from
// IP's registry and registers itself in the process registry with protocol "ip_traf_gen" (which
// is how ip_encap_v4 finds it), reads its flows and schedules one self interrupt per flow at that
// flow's start time, the row number as the code (:124-250); `wait`, unforced, tests STREAM first
// -- a packet from IP is counted, its delay written and the packet destroyed -- then SELF -- a
// packet of the flow's size is sent to IP with the flow's destination and ToS in the ICI, and the
// next one scheduled (:251-363). There is no default transition: any other interrupt is the
// reference's "no transition" error.
// The .pr.m sets `begsim intrpt` (the same bytes as tr_mac_interface.pr.m) and no regular interval.
// Its one model attribute, `Traffic Generation Parameters`, is compound and defaults to the symbol
// "None", no rows: see declare_model_attributes. It declares five LOCAL statistics in group
// "IP Traffic Generator" and four global ones that the code never registers (not declared here).
// A flow loads two distributions through oms_dist_load_from_string (:222-226). oms_dist_load's
// first call asks the kernel for the names of the installation's PDF files,
// prg_tfile_name_list_get (ref/src/oms_dist_support.ex.c:525): refused by name until 2026-12-23,
// answered since with the 22 names measured from the reference's installation (src/prg_c_shim.cpp).
const FsmDef& ip_traf_gen_table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = "ip_traf_gen";
        d.initial = "init";
        d.states = {
            {"init", true, "e0", "", "state variables, register with IP and the process registry, read the flows"},
            {"wait", false, "", "x1", "read the interrupt type"},
        };
        d.transitions = {
            {"init", "wait", "default", "", "tr_31"},
            {"wait", "wait", "STREAM_INTERRUPT", "", "tr_37"},
            {"wait", "wait", "SELF_INTERRUPT", "", "tr_35"},
        };
        d.state_vars = {
            "Objid my_objid", "Objid my_node_objid", "Objid my_subnet_objid",
            "IpT_Traf_Gen_Flow_Info* ip_traf_gen_flow_info_array", "int higher_layer_proto_id",
            "Ici* ip_encap_req_ici_ptr", "Stathandle traf_delay", "Stathandle traf_sent_bps",
            "Stathandle traf_rcvd_bps", "Stathandle traf_sent_pps", "Stathandle traf_rcvd_pps",
        };
        d.temp_vars = {"int intrpt_type"};
        for (const char* name : {"Delay (secs)", "Traffic Received (bits/sec)", "Traffic Received (packets/sec)",
                                 "Traffic Sent (bits/sec)", "Traffic Sent (packets/sec)"})
            d.statistics.push_back(StatDef{"IP Traffic Generator", name, StatScope::Local, 0, ""});
        d.intrpts.begsim = true;
        d.doc = "The reference's own ip_traf_gen, generated from ip/ip_traf_gen.pr.m by the reference's op_mko, "
                "driven by this engine.";
        return d;
    }();
    return def;
}

// ip/ip_vpn_config.pr.m: the VPN configuration object, the one process of the `ip_vpn_config` and
// `IP VPN Config` utility nodes. Shipped as a .pr.m only (ref/src/ip_vpn_config.pr.c is op_mko's).
// Three states (ref/src/ip_vpn_config.pr.c:902-1011): `Init0`, forced, the initial one, zeroes the
// count; `init`, unforced, schedules itself at t = 0 four times with IP_INIT_WAIT "to allow lower
// layers to be configured", then once with IP_VPN_CONFIG_START (:908-922), and leaves on that code
// for `parse`; `parse`, unforced and with NO transition (FSM_TRANSIT_MISSING, :992), registers the
// process as "ip_vpn_config_object", creates the network-wide tunnel list
// (ref/src/ip_vpn_support.ex.c), parses the tunnels, publishes the maximum number of tunnels per
// router in the data-definition registry ("IP VPN Definition" / "Maximum Number of Tunnel
// Support", the simulation attribute `VPN Maximum Supported Tunnels`, else 32; :823-844) and
// sends each tunnel's two IP modules a remote interrupt (:274-340).
// The .pr.m sets `begsim intrpt` (the bytes of tr_mac_interface.pr.m's), no interval. Its one model
// attribute, `VPN Configuration`, is compound, default the symbol "None", no rows
// (declare_model_attributes) -- so with the default there is no tunnel, nothing is notified, and
// the run is the registration and the published maximum.
const FsmDef& ip_vpn_config_table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = "ip_vpn_config";
        d.initial = "Init0";
        d.states = {
            {"init", false, "e0", "x0", "wait for IP: four self interrupts at t = 0, then the start code"},
            {"parse", false, "e1", "", "register, parse the tunnels, publish the maximum, notify IP -- NO TRANSITION"},
            {"Init0", true, "e2", "", "zero the count of initialisation interrupts"},
        };
        d.transitions = {
            {"init", "init", "INIT_WAIT", "", "tr_26"},
            {"init", "parse", "IP_INIT_COMPLETE", "", "tr_28"},
            {"Init0", "init", "default", "", "tr_30"},
        };
        d.state_vars = {
            "Objid my_objid", "Prohandle own_prochandle", "char proc_model_name[32]", "Objid own_node_objid",
            "OmsT_Pr_Handle own_process_record_handle", "int ip_init_intrpt_count",
        };
        d.temp_vars = {"int intrpt_type", "int intrpt_code"};
        d.intrpts.begsim = true;
        d.doc = "The reference's own ip_vpn_config, generated from ip/ip_vpn_config.pr.m by the reference's "
                "op_mko, driven by this engine.";
        return d;
    }();
    return def;
}

// traf_gen/rpg_dispatcher.pr.m: the Raw Packet Generator, the self-similar source of
// ethernet_rpg_station_adv, ethernet_rpg_wkstn_adv and ppp_rpg_wkstn_adv. Shipped as a .pr.m only
// (ref/src/rpg_dispatcher.pr.c is op_mko's). Five states (:357-640): `init`, unforced, registers
// the five RPG statistics, takes a higher-layer protocol id "rpg" from IP, registers itself in the
// process registry (protocol "rpg", location "mac_if", :116-150), reads the simulation attribute
// `RPG Start Time` once per run (default 100 s; the flag and the value are file-scope globals,
// :27-31) and schedules itself at t = now; `wait` waits one more wave; `discover` finds the layer
// below through the registry -- exactly one "ip_encap" in the node means over IP, else exactly one
// "mac" (its address and auto-address handle) means over MAC, anything else ends the run -- and
// `dispatch`, forced, spawns one rpg_mgr per row of `Traffic Generation Parameters`; `sink`
// destroys what arrives from below and writes its size and delay. rpg_pk_send (:170-256), the one
// procedure every child sends through, rounds the size DOWN to a multiple of 8 bits after taking
// the ceiling, and over MAC cuts anything above 12000 bits into 12000-bit pieces.
// The .pr.m sets `begsim intrpt` (the bytes of tr_mac_interface.pr.m's). Its one model attribute,
// `Traffic Generation Parameters`, is compound and defaults to the symbol "None", no rows: see
// declare_model_attributes.
const FsmDef& rpg_dispatcher_table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = "rpg_dispatcher";
        d.initial = "init";
        d.states = {
            {"init", false, "e0", "x0", "state variables, register with IP and the registry, read RPG Start Time"},
            {"dispatch", true, "e1", "", "spawn one rpg_mgr per row of Traffic Generation Parameters"},
            {"sink", false, "e2", "x2", "destroy what arrives from below, write its size and delay"},
            {"discover", false, "e3", "x3", "find the layer below: one ip_encap, else one mac"},
            {"wait", false, "e4", "x4", "one more wave of zero-delay interrupts"},
        };
        d.transitions = {
            {"init", "wait", "default", "", "tr_31"},
            {"dispatch", "sink", "default", "", "tr_1"},
            {"sink", "sink", "default", "", "tr_17"},
            {"discover", "dispatch", "default", "", "tr_29"},
            {"wait", "discover", "default", "", "tr_32"},
        };
        d.state_vars = {
            "Objid my_objid", "Objid my_node_objid", "Objid my_subnet_objid", "RpgT_Dispatch_Info* dispatch_info_ptr",
            "int instrm_from_low", "OmsT_Aa_Address_Handle aa_addr_handle", "Stathandle local_packets_received_hndl",
            "Stathandle local_bits_received_hndl", "Stathandle local_delay_hndl",
            "Stathandle global_packets_received_hndl", "Stathandle global_bits_received_hndl",
            "RpgT_Operation_Mode mode",
        };
        d.temp_vars = {
            "List* proc_record_handle_lptr", "int proc_record_handle_list_size", "OmsT_Pr_Handle low_prh",
            "double net_address", "int low_address", "int outstrm_to_low", "Objid low_module_objid",
            "Objid trafgen_params_comp_objid", "int row_count", "int i", "Prohandle rpg_mgr_prh", "Packet* pkptr",
            "double pk_size", "int higher_layer_proto_id",
        };
        for (const char* name : {"Delay (secs)", "Traffic Received (bits/sec)", "Traffic Received (packets/sec)",
                                 "Traffic Sent (bits/sec)", "Traffic Sent (packets/sec)"})
            d.statistics.push_back(StatDef{"RPG", name, StatScope::Local, 0, ""});
        d.intrpts.begsim = true;
        d.doc = "The reference's own rpg_dispatcher, generated from traf_gen/rpg_dispatcher.pr.m by the reference's "
                "op_mko, driven by this engine.";
        return d;
    }();
    return def;
}

// traf_gen/rpg_mgr.pr.m: one arrival process of an rpg_dispatcher, a child of it. `init`
// (:1173-1365) schedules itself at the row's `Start Time` (-1: the dispatcher's RPG Start Time)
// and, on that interrupt, reads the row's `Arrival Process`, computes the fractal point process's
// parameters (Sup-FRP: :147-246; the ON-OFF kinds :249-540; the shot-noise kinds :542-735),
// builds the destination table from `Destination Information` (:737-795; over IP an `IP Address`
// other than "Not Used" is taken as written, :940-947), loads `Packet Size` through
// oms_dist_load_from_string and leaves for `spawn_sources` -- M rpg_source or rpg_onoff_source
// children, all handed one shared RpgT_Process_State, and no transition after (FSM_TRANSIT_MISSING,
// :1410) -- or for the shot-noise states, which spawn rpg_flow children per flow.
const FsmDef& rpg_mgr_table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = "rpg_mgr";
        d.initial = "init";
        d.states = {
            {"init", false, "e0", "x0", "wait for the start time, then read the arrival process"},
            {"spawn_sources", false, "e1", "x1", "spawn the M sources -- NO TRANSITION"},
            {"FSNDP_init", true, "e2", "", "shot-noise: the input process and the flow lists"},
            {"generate_flows", false, "e3", "x3", "shot-noise: a flow starts or ends"},
        };
        d.transitions = {
            {"init", "spawn_sources", "Sup_FRP || ON_OFF", "", "tr_0"},
            {"init", "FSNDP_init", "SHOT_NOISE", "", "tr_3"},
            {"FSNDP_init", "generate_flows", "default", "", "tr_9"},
            {"generate_flows", "generate_flows", "FLOW_START || FLOW_END", "", "tr_11"},
        };
        d.state_vars = {
            "RpgT_Process_State* process_state_ptr", "OmsT_Dist_Handle in_proc_dist_ptr",
            "OmsT_Dist_Handle filter_height_dist_ptr", "List* flow_child_prh_lptr", "List* idle_child_index_lptr",
            "Stathandle flow_arrival_hndl", "RpgT_Dispatch_Info* dispatch_info_ptr", "Objid traffic_gen_params_objid",
        };
        d.temp_vars = {
            "double start_time", "Objid arrival_proc_comp_objid", "Objid arrival_proc_objid",
            "Objid in_proc_params_comp_objid", "Objid in_proc_params_objid", "char pksize_pdf_info [256]",
            "RpgT_Destination_Array* dest_table_ptr", "char proc_name [64]", "double average_arrival_rate",
            "double hurst_parameter", "double fractal_onset_time_scale", "double source_activity_ratio",
            "double peak_to_mean_ratio", "double average_flow_duration", "char filter_height_pdf_str [256]", "int tos",
            "int num_sources = 1", "double location_parameter = 0.0", "double shape_parameter = 0.0",
            "double rate_parameter = 0.0", "double exp_mean = 0.0", "double exp_rate = 0.0",
            "RpgT_Process_Type type = RpgC_ExpON_PowOFF_PP", "int i", "int* index_ptr", "Prohandle source_prh",
            "Prohandle* prh_ptr",
        };
        d.statistics.push_back(StatDef{"RPG", "Flow Arrival Rate (flows/sec)", StatScope::Local, 0, ""});
        d.doc = "The reference's own rpg_mgr, generated from traf_gen/rpg_mgr.pr.m by the reference's op_mko, "
                "driven by this engine.";
        return d;
    }();
    return def;
}

// traf_gen/rpg_flow.pr.m: one flow of a shot-noise arrival process, a child of rpg_mgr.
const FsmDef& rpg_flow_table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = "rpg_flow";
        d.initial = "init";
        d.states = {
            {"init", true, "e0", "", "state variables and statistics"},
            {"FLOW_ON", false, "e1", "x1", "a flow is on"},
            {"FLOW_OFF", false, "e2", "x2", "idle, waiting for the parent's next flow"},
            {"GENERATE", true, "e3", "", "send a packet"},
        };
        d.transitions = {
            {"init", "FLOW_ON", "default", "FLOW_START", "tr_0"},
            {"FLOW_ON", "FLOW_OFF", "FLOW_END", "", "tr_1"},
            {"FLOW_ON", "GENERATE", "PACKET_GENERATE", "", "tr_6"},
            {"FLOW_ON", "FLOW_ON", "default", "", "tr_10"},
            {"FLOW_OFF", "FLOW_ON", "default", "FLOW_START", "tr_2"},
            {"GENERATE", "FLOW_ON", "default", "", "tr_7"},
        };
        d.state_vars = {
            "int index", "RpgT_Process_State* process_state_ptr", "Evhandle next_pk_evh", "double mean_pk_arrival",
            "Stathandle flow_duration_hndl", "Stathandle flow_packet_count_hndl", "Stathandle filter_height_hndl",
            "Stathandle one_pk_flow_hndl", "int flow_packet_count", "double flow_bit_count",
            "double time_last_packet_sent", "double time_next_packet_send", "double flow_duration", "double flow_end",
            "unsigned int dest_addr", "OmsT_Dist_Handle pk_size_dist_ptr", "RpgT_Destination_Array* dest_recs_ptr",
            "RpgT_Operation_Mode op_mode", "RpgT_Process_Type pr_type", "int outstrm", "Ici* pk_fwd_iciptr",
            "RpgT_Sent_Stathandles* sent_stats_hndl_ptr", "int tos",
        };
        d.temp_vars = {"Boolean extended_flow", "int intrpt_type", "int intrpt_code", "double current_time",
                       "char filename [64]", "char dirname [512]", "char ip_addr_str [IPC_ADDR_STR_LEN]"};
        d.doc = "The reference's own rpg_flow, generated from traf_gen/rpg_flow.pr.m by the reference's op_mko, "
                "driven by this engine.";
        return d;
    }();
    return def;
}

// traf_gen/rpg_source.pr.m: one Sup-FRP source, a child of rpg_mgr. `init`, forced (:139-187),
// loads "smoothed pareto" (location, shape) -- oms_dist_support's own distribution, not one of
// the kernel's -- schedules the first packet at its `first outcome`, creates the request ICI
// (mac_request over MAC, ip_encap_req_v4 over IP) and registers the four Traffic Sent
// statistics; `create` sends one packet through rpg_pk_send per interrupt and schedules the next
// one an outcome later (:200-222).
const FsmDef& rpg_source_table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = "rpg_source";
        d.initial = "init";
        d.states = {
            {"init", true, "e0", "", "load the arrival distribution, schedule the first packet"},
            {"create", false, "e1", "x1", "send a packet, schedule the next"},
        };
        d.transitions = {
            {"init", "create", "default", "", "tr_2"},
            {"create", "create", "default", "", "tr_0"},
        };
        d.state_vars = {
            "OmsT_Dist_Handle pk_arrival_dist_ptr", "OmsT_Dist_Handle pk_size_dist_ptr", "unsigned int dest_addr",
            "RpgT_Operation_Mode op_mode", "RpgT_Process_Type pr_type", "int outstrm", "Ici* pk_fwd_iciptr",
            "RpgT_Sent_Stathandles* sent_stats_hndl_ptr", "int tos",
        };
        d.temp_vars = {"double first_packet_arrival", "RpgT_Process_State* process_state_ptr"};
        d.doc = "The reference's own rpg_source, generated from traf_gen/rpg_source.pr.m by the reference's op_mko, "
                "driven by this engine.";
        return d;
    }();
    return def;
}

// traf_gen/rpg_onoff_source.pr.m: one ON-OFF source, a child of rpg_mgr.
const FsmDef& rpg_onoff_source_table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = "rpg_onoff_source";
        d.initial = "INIT";
        d.states = {
            {"INIT", true, "e0", "", "load the ON and OFF distributions, start ON or OFF"},
            {"ON", false, "e1", "x1", "sending"},
            {"OFF", false, "e2", "x2", "silent"},
        };
        d.transitions = {
            {"INIT", "OFF", "START_OFF", "", "tr_4"},
            {"INIT", "ON", "START_ON", "", "tr_12"},
            {"ON", "ON", "PACKET_GENERATE", "", "tr_0"},
            {"ON", "OFF", "SOURCE_OFF", "", "tr_7"},
            {"OFF", "ON", "SOURCE_ON", "", "tr_14"},
        };
        d.state_vars = {
            "RpgT_Process_State* process_state_ptr", "Objid own_id", "OmsT_Dist_Handle on_period_dist_ptr",
            "OmsT_Dist_Handle off_period_dist_ptr", "OmsT_Dist_Handle pk_gen_rate_dist_ptr", "Boolean source_on",
            "Evhandle next_pk_evh", "OmsT_Dist_Handle pk_size_dist_ptr", "unsigned int dest_addr",
            "RpgT_Operation_Mode op_mode", "RpgT_Process_Type pr_type", "int outstrm", "Ici* pk_fwd_iciptr",
            "RpgT_Sent_Stathandles* sent_stats_hndl_ptr", "int tos",
        };
        d.temp_vars = {"double on_probability", "OmsT_Dist_Handle on_off_dist_ptr"};
        d.doc = "The reference's own rpg_onoff_source, generated from traf_gen/rpg_onoff_source.pr.m by the "
                "reference's op_mko, driven by this engine.";
        return d;
    }();
    return def;
}

#define NETLAB_REF_MODEL(ident, name)                                                           \
    const RefModel ident{#name,           &name##_table(),        &name,            &_op_##name##_init, \
                         &_op_##name##_alloc, &_op_##name##_terminate, &_op_##name##_diag, &_op_##name##_svar, \
                         keeps_network_wide_state(#name)}
NETLAB_REF_MODEL(kIpSystemManagement, ip_system_management);
NETLAB_REF_MODEL(kLegacyProtocols, legacy_protocols);
NETLAB_REF_MODEL(kRouterSecurity, router_security);
NETLAB_REF_MODEL(kOmsSimpleCpu, oms_simple_cpu);
NETLAB_REF_MODEL(kTrLlcInterfaceV2, tr_llc_interface_v2);
NETLAB_REF_MODEL(kTrHubProc, tr_hub_proc);
NETLAB_REF_MODEL(kFddiHubProc, fddi_hub_proc);
NETLAB_REF_MODEL(kTelecomSwitch, telecom_switch);
NETLAB_REF_MODEL(kTrMacInterface, tr_mac_interface);
NETLAB_REF_MODEL(kAmsAtmTransV3, ams_atm_trans_v3);
NETLAB_REF_MODEL(kAmsAtmSwV3, ams_atm_sw_v3);
NETLAB_REF_MODEL(kAmsAtmLayerV3, ams_atm_layer_v3);
NETLAB_REF_MODEL(kEthMacV2, eth_mac_v2);
NETLAB_REF_MODEL(kFddiMacV4, fddi_mac_v4);
NETLAB_REF_MODEL(kFddiMacInterface, fddi_mac_interface);
NETLAB_REF_MODEL(kPlane, Plane);
NETLAB_REF_MODEL(kIpTrafGen, ip_traf_gen);
NETLAB_REF_MODEL(kIpVpnConfig, ip_vpn_config);
NETLAB_REF_MODEL(kRpgDispatcher, rpg_dispatcher);
NETLAB_REF_MODEL(kRpgMgr, rpg_mgr);
NETLAB_REF_MODEL(kRpgFlow, rpg_flow);
NETLAB_REF_MODEL(kRpgSource, rpg_source);
NETLAB_REF_MODEL(kRpgOnoffSource, rpg_onoff_source);
#undef NETLAB_REF_MODEL

// oms_resource_manager keeps network-wide state (finding K50) on behalf of the child it spawns:
// RefProcess checks the mark against a module's ROOT model, and oms_simple_cpu is never a root.
// The mark is the audit's, not a hand's: sim/tools/opnet/ref_state_audit.py charges a model with
// what the children it creates reach, and oms_simple_cpu reaches three objects of kind `network`
// -- its own `message_logged` (oms_simple_cpu.pr.c:247), the shared `dummy_state_ptr`
// (oms_bgutil.ex.c:8102) and the once-per-run warning flag at oms_bgutil.ex.c:8750 -- beside the
// "first call" caches the port first named (oms_bgutil.ex.c:8099-8102 and :4338-4339,
// oms_resource_support.ex.c:1186-1187), which the audit classes as handles and configuration.
// Every CPU initialises at t=0, and two partitions run t=0 on two threads, so with a CPU in each
// those are unsynchronised writes to one C object: a data race, refused by name.
// tests/test_oms_resource.cpp runs both sides: CPUs together in either partition of two give
// identical results at 1/2/4/8 threads, and a CPU in each is refused.
const RefModel kOmsResourceManager{"oms_resource_manager",
                                   &oms_resource_manager_table(),
                                   &oms_resource_manager,
                                   &_op_oms_resource_manager_init,
                                   &_op_oms_resource_manager_alloc,
                                   &_op_oms_resource_manager_terminate,
                                   &_op_oms_resource_manager_diag,
                                   &_op_oms_resource_manager_svar,
                                   keeps_network_wide_state("oms_resource_manager")};

}  // namespace

const RefModel& sink_model() { return kSink; }
const RefModel& ip_encap_v4_model() { return kIpEncapV4; }
const RefModel& tr_mac_op_v2_model() { return kTrMacOpV2; }
const RefModel& ip_system_management_model() { return kIpSystemManagement; }
const RefModel& legacy_protocols_model() { return kLegacyProtocols; }
const RefModel& router_security_model() { return kRouterSecurity; }
const RefModel& oms_resource_manager_model() { return kOmsResourceManager; }
const RefModel& oms_simple_cpu_model() { return kOmsSimpleCpu; }
const RefModel& tr_llc_interface_v2_model() { return kTrLlcInterfaceV2; }
const RefModel& tr_hub_proc_model() { return kTrHubProc; }
const RefModel& fddi_hub_proc_model() { return kFddiHubProc; }
const RefModel& telecom_switch_model() { return kTelecomSwitch; }
const RefModel& tr_mac_interface_model() { return kTrMacInterface; }
const RefModel& ams_atm_trans_v3_model() { return kAmsAtmTransV3; }
const RefModel& ams_atm_sw_v3_model() { return kAmsAtmSwV3; }
const RefModel& ams_atm_layer_v3_model() { return kAmsAtmLayerV3; }
const RefModel& eth_mac_v2_model() { return kEthMacV2; }
const RefModel& fddi_mac_v4_model() { return kFddiMacV4; }
const RefModel& fddi_mac_interface_model() { return kFddiMacInterface; }
const RefModel& Plane_model() { return kPlane; }
const RefModel& ip_traf_gen_model() { return kIpTrafGen; }
const RefModel& ip_vpn_config_model() { return kIpVpnConfig; }
const RefModel& rpg_dispatcher_model() { return kRpgDispatcher; }
const RefModel& rpg_mgr_model() { return kRpgMgr; }
const RefModel& rpg_flow_model() { return kRpgFlow; }
const RefModel& rpg_source_model() { return kRpgSource; }
const RefModel& rpg_onoff_source_model() { return kRpgOnoffSource; }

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
    for (const RefModel* m : {&kSink, &kIpEncapV4, &kTrMacOpV2, &kIpSystemManagement, &kLegacyProtocols,
                              &kRouterSecurity, &kOmsResourceManager, &kOmsSimpleCpu,
                              &kTrLlcInterfaceV2, &kTrHubProc, &kFddiHubProc, &kTelecomSwitch,
                              &kTrMacInterface, &kAmsAtmTransV3, &kAmsAtmSwV3, &kAmsAtmLayerV3,
                              &kEthMacV2, &kFddiMacV4, &kFddiMacInterface, &kPlane, &kIpTrafGen,
                              &kIpVpnConfig, &kRpgDispatcher, &kRpgMgr, &kRpgFlow, &kRpgSource, &kRpgOnoffSource}) {
        if (auto r = add(*m); !r && first_failure) first_failure = r;
    }
    // The models that each complete one or two devices: src/refport_tail_models.cpp.
    if (auto r = register_tail_models(reg); !r && first_failure) first_failure = r;
    // The ATM devices' further models: src/refport_atm_devices.cpp.
    if (auto r = register_atm_device_models(reg); !r && first_failure) first_failure = r;
    // oms_resource_manager's two compound model attributes: see declare_model_attributes.
    if (auto r = reg.add_declarer("oms_resource_manager", &declare_model_attributes); !r && first_failure)
        first_failure = r;
    if (auto r = reg.add_declarer("tr_mac_op_v2", &declare_model_attributes); !r && first_failure)
        first_failure = r;
    if (auto r = reg.add_declarer("eth_mac_v2", &declare_model_attributes); !r && first_failure)
        first_failure = r;
    if (auto r = reg.add_declarer("fddi_mac_v4", &declare_model_attributes); !r && first_failure)
        first_failure = r;
    // ip_traf_gen's, ip_vpn_config's and rpg_dispatcher's compound defaults. The first two had a
    // branch in declare_model_attributes from 2026-12-23 and were never registered as declarers, so
    // the branch never ran; it did not show because a missing compound reads as no rows.
    for (const char* name : {"ip_traf_gen", "ip_vpn_config", "rpg_dispatcher"})
        if (auto r = reg.add_declarer(name, &declare_model_attributes); !r && first_failure) first_failure = r;
    return first_failure;
}

namespace {
// tr/tr_mac_op_v2.pr.m declares two compound model attributes, and the model reads both
// unconditionally once its port has a link. Decoded from that file (the symbol maps are in it as
// a length-prefixed name followed by a type word and the value):
//   `MAC Parameters`, one row. The model's own default is the symbol "Default (Host)":
//        Address                  -2      symbol "Auto Assigned" (OMSC_AA_AUTO_ASSIGN)
//        Hop Propagation Delay    3.3E-06 seconds
//        Operational Mode         1       symbol "Switched"; the map is Switched = 1, Shared = 0
//        Promiscuous Mode         0       symbol "Disabled"; Enabled = 1, Disabled = 0
//        Ring ID                  -2      symbol "Auto Assigned" (RING_NUMBER_DYNAMIC)
//        Spawn Station Offset     0
//        Stack Modification Time  5E-06   seconds
//        Station Latency          4       bits; symbols 4, 8, 16
//        THT Duration             0.01    seconds
//     and a second symbol, "Default (Switch)", is the same row with Promiscuous Mode "Enabled".
//     Which of the two a MAC gets is the DEVICE's choice, not the model's: every port of the
//     fourteen bridge and switch node models promotes `mac_N.MAC Parameters` with the value
//     "Default (Switch)", and tr_station_adv leaves "Default (Host)". The device library does not
//     carry module attributes, so the choice is read here from a module attribute of ours,
//     `MAC Parameters preset`, which model::instantiate_device sets from
//     sim/modules/model/library/devices/module_attr_presets.tsv. Absent, the model's own default.
//   `pkt_capture_mode`: no rows, which is no capture (ref/src/oms_pkt_analyzer.ex.c:54-57).
// Each is created only if the module does not already carry it.
// HOW MANY TOKEN RINGS A NETWORK HAS: its tr_mac_op_v2 modules joined by links, counted as the
// connected groups of two or more. Three stations on three simplex links are one ring; two
// switches on one link are one; a station, two switches and a station in a row are three.
std::size_t token_rings(const process::Network& net) {
    using process::ObjId;
    using process::ObjType;
    using process::TopoAssoc;
    std::map<ObjId, ObjId> group;  // MAC -> the lowest MAC id of its group; ordered, and only counted
    for (ObjId q : net.objects_of(ObjType::MetaQps)) {
        const auto model = net.attr(q, "process model");
        if (model && std::holds_alternative<std::string>(*model) && std::get<std::string>(*model) == "tr_mac_op_v2")
            group.emplace(q, q);
    }
    const auto root = [&](ObjId x) {
        while (group.at(x) != x) x = group.at(x);
        return x;
    };
    for (const auto& [mac, unused] : group) {
        (void)unused;
        for (ObjId tx : net.associations(mac, TopoAssoc::Out, ObjType::PtTx))
            for (ObjId rx : net.associations(tx, TopoAssoc::Out, ObjType::PtRx))
                for (ObjId peer : net.associations(rx, TopoAssoc::Out, ObjType::MetaQps)) {
                    if (!group.contains(peer)) continue;
                    const ObjId a = root(mac), b = root(peer);
                    if (a != b) group[std::max(a, b)] = std::min(a, b);
                }
    }
    std::map<ObjId, std::size_t> members;
    for (const auto& [mac, unused] : group) {
        (void)unused;
        ++members[root(mac)];
    }
    std::size_t rings = 0;
    for (const auto& [r, n] : members) {
        (void)r;
        if (n >= 2) ++rings;
    }
    return rings;
}

// Whether some node holds two or more tr_mac_op_v2 modules: a bridge or a switch does, a station
// does not.
bool has_multi_mac_node(const process::Network& net) {
    std::map<process::ObjId, std::size_t> per_node;
    for (process::ObjId q : net.objects_of(process::ObjType::MetaQps)) {
        const auto model = net.attr(q, "process model");
        if (model && std::holds_alternative<std::string>(*model) && std::get<std::string>(*model) == "tr_mac_op_v2")
            if (++per_node[net.object(q).parent] >= 2) return true;
    }
    return false;
}

process::KpStatus declare_tr_mac_attributes(process::Network& net, process::ObjId module) {
    // REFUSED BY NAME: more than one token ring in a network that has a node with several
    // token-ring MACs -- a bridge or a switch (finding K72). tr_mac_op_v2 steps through its
    // initialisation with zero-delay self interrupts and relies on EVERY MAC having run one step
    // before any runs the next: the reference's kernel runs the events of one instant in the
    // order they were scheduled, measured with NLTRmk.em.c mode 0. This kernel orders one instant
    // by source module, so the MAC with the lowest object id runs all its steps first, and the
    // address package it shares with the others sizes its array from the MACs counted so far
    // (ref/src/oms_auto_addr_support.ex.c:190-198). MEASURED here before this refusal, each a
    // segmentation fault at :859 of that file: two switches joined by two links (two rings); a
    // station, two switches and a station in a row (three); the same without the last link (two).
    // What is NOT refused, because it runs: one ring of any devices, and several rings of
    // single-MAC stations (refport/tests/test_tr_ring.cpp builds two and three). That the
    // boundary is the multi-MAC node is what those measurements fit, not something derived.
    // Under the reference's own order of one instant (EventOrder::Lineage, or Bounded, which
    // agrees with it on this) the registration runs as written and nothing is refused.
    if (const std::size_t rings = token_rings(net);
        kernel::default_event_order() == kernel::EventOrder::Source && rings > 1 && has_multi_mac_node(net)) {
        net.report(process::RunError{process::RunError::Kind::Kp, module,
                                     "tr_mac_op_v2: this network has " + std::to_string(rings) +
                                         " token rings and a node with more than one token-ring MAC, which is "
                                         "refused: the reference's ring registration needs every MAC to run each "
                                         "zero-delay step of its initialisation before any runs the next, and this "
                                         "kernel orders one instant by source module (finding K72)",
                                     SimTime{}});
        return process::kp_fail(process::KpError::Unimplemented);
    }
    if (!net.attr_exists(module, "pkt_capture_mode")) {
        if (auto c = net.add_compound(module, "pkt_capture_mode"); !c) return process::kp_fail(c.error());
    }
    if (net.attr_exists(module, "MAC Parameters")) return {};
    bool promiscuous = false;
    if (const auto preset = net.attr(module, "MAC Parameters preset");
        preset && std::holds_alternative<std::string>(*preset)) {
        const std::string& s = std::get<std::string>(*preset);
        if (s == "Default (Switch)") promiscuous = true;
        else if (s != "Default (Host)") return process::kp_fail(process::KpError::InvalidArgument);
    }
    auto params = net.add_compound(module, "MAC Parameters");
    if (!params) return process::kp_fail(params.error());
    auto row = net.add_row(*params);
    if (!row) return process::kp_fail(row.error());
    using process::AttrValue;
    net.set_attr(*row, "Address", AttrValue{std::int64_t{-2}});
    net.set_attr(*row, "Hop Propagation Delay", AttrValue{3.3e-6});
    net.set_attr(*row, "Operational Mode", AttrValue{std::int64_t{1}});
    net.set_attr(*row, "Promiscuous Mode", AttrValue{std::int64_t{promiscuous ? 1 : 0}});
    net.set_attr(*row, "Ring ID", AttrValue{std::int64_t{-2}});
    net.set_attr(*row, "Spawn Station Offset", AttrValue{std::int64_t{0}});
    net.set_attr(*row, "Stack Modification Time", AttrValue{5.0e-6});
    net.set_attr(*row, "Station Latency", AttrValue{std::int64_t{4}});
    net.set_attr(*row, "THT Duration", AttrValue{0.01});
    return {};
}

// ethcoax/eth_mac_v2.pr.m declares one compound model attribute, `MAC Parameters`, and the model
// reads its one row unconditionally (ref/src/eth_mac_v2.pr.c:682-683, :728, :812). Decoded from
// the .pr.m, as tr_mac_op_v2's was:
//   default symbol "Default (Host)":    Address -2 ("Auto Assigned"), Promiscuous Mode 0 ("Disabled")
//   symbol "Default (Switch)":          Address -2, Promiscuous Mode 1 ("Enabled")
// A module that already carries the compound keeps it. One built by ethernet::EthBuilder states
// the two values as this product's flat attributes `MAC Parameters.Address` and
// `MAC Parameters.Promiscuous Mode`, and they are what the row is made from; a device document's
// `MAC Parameters preset` chooses between the two symbols.
// The process model of `id`, or "".
std::string model_of(const process::Network& net, process::ObjId id) {
    const auto m = net.attr(id, "process model");
    return m && std::holds_alternative<std::string>(*m) ? std::get<std::string>(*m) : std::string{};
}

// REFUSED BY NAME under this kernel's default order of one instant (finding K72), where the coax
// MAC's initialisation depends on every module having run one zero-delay step before any runs the
// next -- which the reference's kernel gives (one queue in insertion order, measured with
// NLTRmk.em.c mode 0) and EventOrder::Source does not: there the module with the lowest object id
// runs its whole chain of steps first. Two shapes, each MEASURED here before this refusal
// (2026-12-23, model/tests/test_coax_devices.cpp, GCC 15.2.0 Debug):
//   (a) a node with more than one eth_mac_v2 -- every `ethcoax<N>_bridge_adv`. A port MAC whose
//       `start` state exits before the node's other MACs have resolved their addresses calls
//       oms_aa_dest_status_set (ref/src/eth_mac_v2.pr.c:1603), whose search reads the last of the
//       addresses counted so far through a nil entry: a segmentation fault at
//       ref/src/oms_auto_addr_support.ex.c:860 -- the same package and the same fault as
//       tr_mac_op_v2's (declare_tr_mac_attributes above).
//   (b) a node in which an `ethernet_mac_interface` was created before the MAC --
//       `ethcoax_station_adv`, whose document lists `eth_mac_intf` before `mac`. The interface
//       looks for its MAC in the process registry two zero-delay steps after begin-simulation
//       (ethernet/src/station.cpp, `wait_exit`; three in the reference's, generated
//       ethernet_mac_interface.pr.c:245-300), the MAC registers in its INIT exit, one step after
//       (ref/src/eth_mac_v2.pr.c:757-763), and the interface's two steps run first: it ends the
//       run with "the node must contain exactly one MAC process".
// A station built by ethernet::EthBuilder creates its MAC first, so (b) does not reach it and
// model/tests/test_eth_coax_mac.cpp runs as it did. Under EventOrder::Lineage or Bounded, which
// agree with the reference on these steps, nothing is refused.
std::string eth_mac_v2_order_refusal(const process::Network& net, process::ObjId module) {
    if (kernel::default_event_order() != kernel::EventOrder::Source) return {};
    const process::ObjId node = net.object(module).parent;
    for (const process::ObjId sib : net.object(node).children) {
        if (sib == module) continue;
        const std::string m = model_of(net, sib);
        if (m == "eth_mac_v2")
            return "eth_mac_v2: this node holds more than one coax MAC (a bridge), which is refused under this "
                   "kernel's default order of one instant: the reference's address package needs every MAC to "
                   "resolve its address before any port MAC leaves its start state, and this kernel orders one "
                   "instant by source module (finding K72; run with NETLAB_EVENT_ORDER=lineage)";
        if (m == "ethernet_mac_interface" && sib < module)
            return "eth_mac_v2: this node's ethernet_mac_interface was created before its MAC, which is refused "
                   "under this kernel's default order of one instant: the interface looks for the MAC in the "
                   "registry two zero-delay steps after begin-simulation, before the MAC's one step has "
                   "registered it, because this kernel orders one instant by source module (finding K72; run "
                   "with NETLAB_EVENT_ORDER=lineage)";
    }
    return {};
}

process::KpStatus declare_eth_mac_v2_attributes(process::Network& net, process::ObjId module) {
    if (const std::string why = eth_mac_v2_order_refusal(net, module); !why.empty()) {
        net.report(process::RunError{process::RunError::Kind::Kp, module, why, SimTime{}});
        return process::kp_fail(process::KpError::Unimplemented);
    }
    if (net.attr_exists(module, "MAC Parameters")) return {};
    std::int64_t address = -2;
    std::int64_t promiscuous = 0;
    if (const auto preset = net.attr(module, "MAC Parameters preset");
        preset && std::holds_alternative<std::string>(*preset)) {
        const std::string& s = std::get<std::string>(*preset);
        if (s == "Default (Switch)") promiscuous = 1;
        else if (s != "Default (Host)") return process::kp_fail(process::KpError::InvalidArgument);
    }
    if (const auto a = net.attr(module, "MAC Parameters.Address"); a && std::holds_alternative<std::int64_t>(*a))
        address = std::get<std::int64_t>(*a);
    if (const auto p = net.attr(module, "MAC Parameters.Promiscuous Mode");
        p && std::holds_alternative<std::int64_t>(*p))
        promiscuous = std::get<std::int64_t>(*p);
    auto params = net.add_compound(module, "MAC Parameters");
    if (!params) return process::kp_fail(params.error());
    auto row = net.add_row(*params);
    if (!row) return process::kp_fail(row.error());
    net.set_attr(*row, "Address", process::AttrValue{address});
    net.set_attr(*row, "Promiscuous Mode", process::AttrValue{promiscuous});
    return {};
}

// fddi/fddi_mac_v4.pr.m declares ONE compound model attribute, `MAC Parameters`, one row, read
// unconditionally once the port has a link (ref/src/fddi_mac_v4.pr.c:3743-3747). Decoded from
// the .pr.m the way tr_mac_op_v2's was (each symbol is a length-prefixed name, a type word and
// the value). The model's own default is the symbol "Default (Host)":
//        Address                        -2      symbol "Auto Assigned" (OMSC_AA_AUTO_ASSIGN)
//        Operational Mode               1       symbol "Switched"; the map is Switched = 1,
//                                               Shared = 0, and :3748 reads it as a truth value
//        Promiscuous Mode               0       symbol "Disabled"; Enabled = 1
//        Requested TTRT                 0.004   seconds, symbol "4 msec" (3F70624DD2F1A9FC)
//        Ring ID                        -2      symbol "Auto Assigned" (RING_NUMBER_DYNAMIC,
//                                               ref/include/fddi_addr_resolve_sup_v4.h:23)
//        Separate Synchronous Queuing   0       symbol "Disabled"; Enabled = 1
//        Synchronous Bandwidth          -1.0    symbol "Auto Calculated" (BFF0000000000000)
// and "Default (Switch)" is the same row with Promiscuous Mode "Enabled" -- the same single
// difference as the token-ring MAC's two presets, and chosen the same way, by the device
// (`MAC Parameters preset`, library/devices/module_attr_presets.tsv).
// The three simulation attributes the .pr.m also declares are NOT declared here, and need not
// be: the model asks op_ima_sim_attr_exists first and its own fallbacks are the declared
// defaults -- FDDI Station Latency 1E-07 (:4095), FDDI Hop Propagation Delay 3.3E-06 (:4111),
// FDDI Spawn Station Offset 0 (:1953-1957).
//
// NOT REFUSED HERE, and that is a measurement still owed: tr_mac_op_v2's refusal of several
// rings with a multi-MAC node (finding K72) rests on a crash measured for token ring. This
// model registers through the same address package in the same zero-delay steps, so the same
// order dependence is to be expected; sim/docs/node-models.md says what was and was not run.
process::KpStatus declare_fddi_mac_attributes(process::Network& net, process::ObjId module) {
    if (net.attr_exists(module, "MAC Parameters")) return {};
    bool promiscuous = false;
    if (const auto preset = net.attr(module, "MAC Parameters preset");
        preset && std::holds_alternative<std::string>(*preset)) {
        const std::string& s = std::get<std::string>(*preset);
        if (s == "Default (Switch)") promiscuous = true;
        else if (s != "Default (Host)") return process::kp_fail(process::KpError::InvalidArgument);
    }
    auto params = net.add_compound(module, "MAC Parameters");
    if (!params) return process::kp_fail(params.error());
    auto row = net.add_row(*params);
    if (!row) return process::kp_fail(row.error());
    using process::AttrValue;
    net.set_attr(*row, "Address", AttrValue{std::int64_t{-2}});
    net.set_attr(*row, "Operational Mode", AttrValue{std::int64_t{1}});
    net.set_attr(*row, "Promiscuous Mode", AttrValue{std::int64_t{promiscuous ? 1 : 0}});
    net.set_attr(*row, "Requested TTRT", AttrValue{0.004});
    net.set_attr(*row, "Ring ID", AttrValue{std::int64_t{-2}});
    net.set_attr(*row, "Separate Synchronous Queuing", AttrValue{std::int64_t{0}});
    net.set_attr(*row, "Synchronous Bandwidth", AttrValue{-1.0});
    return {};
}
}  // namespace

process::KpStatus declare_model_attributes(process::Network& net, process::ObjId module) {
    const auto model = net.attr(module, "process model");
    if (!model || !std::holds_alternative<std::string>(*model)) return process::kp_fail(process::KpError::InvalidObject);
    if (std::get<std::string>(*model) == "tr_mac_op_v2") return declare_tr_mac_attributes(net, module);
    if (std::get<std::string>(*model) == "eth_mac_v2") return declare_eth_mac_v2_attributes(net, module);
    if (std::get<std::string>(*model) == "fddi_mac_v4") return declare_fddi_mac_attributes(net, module);
    if (std::get<std::string>(*model) == "ip_vpn_config") {
        // ip/ip_vpn_config.pr.m: `VPN Configuration`, compound, default the symbol "None", a count
        // of 0 -- no tunnel (ref/src/ip_vpn_config.pr.c:182-185).
        if (!net.attr_exists(module, "VPN Configuration"))
            if (auto c = net.add_compound(module, "VPN Configuration"); !c) return process::kp_fail(c.error());
        return {};
    }
    if (std::get<std::string>(*model) == "rpg_dispatcher") {
        // traf_gen/rpg_dispatcher.pr.m: `Traffic Generation Parameters`, compound, default the
        // symbol "None", a count of 0 -- no arrival process, so no rpg_mgr is spawned
        // (ref/src/rpg_dispatcher.pr.c:418-428).
        if (!net.attr_exists(module, "Traffic Generation Parameters"))
            if (auto c = net.add_compound(module, "Traffic Generation Parameters"); !c)
                return process::kp_fail(c.error());
        return {};
    }
    if (std::get<std::string>(*model) == "ip_traf_gen") {
        // ip/ip_traf_gen.pr.m: `Traffic Generation Parameters`, compound, default the symbol
        // "None", whose value decodes as a count of 0 -- no flows, so the model reads no row and
        // schedules nothing (ref/src/ip_traf_gen.pr.c:203-211).
        if (!net.attr_exists(module, "Traffic Generation Parameters"))
            if (auto c = net.add_compound(module, "Traffic Generation Parameters"); !c)
                return process::kp_fail(c.error());
        return {};
    }
    if (std::get<std::string>(*model) != "oms_resource_manager") return {};
    // utilities/oms/oms_resource_manager.pr.m declares three model attributes. `Resource Type` is
    // a scalar and is in the table above. The other two are compound, and their declared defaults
    // are symbols, decoded from the .pr.m:
    //   `Resource Parameters`     default "Single Processor": one row --
    //        Number of Resources            1     (the symbol's own value string is "1";
    //                                              "Multi Processor (3)" carries "3")
    //        Task Contention Mode           1     "Simulate Contention"; the symbol map is
    //                                              Simulate Contention = 1, Contention Already
    //                                              Modeled = 0, which is the order of
    //                                              OmsT_Resource_Contention_Modeling
    //                                              (ref/include/oms_resource_defs.h:65-69)
    //        Processing Speed Multiplier    1.0
    //        Multi-tasking Performance Table      "No Entries": no rows
    //   `background utilization`  default "None": no rows
    // Each is created only if the module does not already carry it, so a caller that set its own
    // -- a test, or a device document once the library carries attributes -- keeps it.
    if (!net.attr_exists(module, "Resource Parameters")) {
        auto params = net.add_compound(module, "Resource Parameters");
        if (!params) return process::kp_fail(params.error());
        auto row = net.add_row(*params);
        if (!row) return process::kp_fail(row.error());
        net.set_attr(*row, "Number of Resources", process::AttrValue{std::int64_t{1}});
        net.set_attr(*row, "Task Contention Mode", process::AttrValue{std::int64_t{1}});
        net.set_attr(*row, "Processing Speed Multiplier", process::AttrValue{1.0});
        if (auto table = net.add_compound(*row, "Multi-tasking Performance Table"); !table)
            return process::kp_fail(table.error());
    }
    if (!net.attr_exists(module, "background utilization")) {
        if (auto bg = net.add_compound(module, "background utilization"); !bg)
            return process::kp_fail(bg.error());
    }
    return {};
}

namespace {

// The two attributes of `oms_job_data` are STRUCTURE attributes, and what the reference puts in
// each is a pointer, through the untyped op_ici_attr_set (oms_resource_support.ex.c:748-749) and
// back out through the untyped op_ici_attr_get (applications/gna_phase_mcast_cli.pr.c:368). The
// shim's untyped pair decides what the caller pushed from the attribute's declared type, and for
// an integer attribute it reads an `int` -- half of a pointer. Registering the pair here is what
// tells it these two take a pointer.
//
// UNLIKE the other entries of this registry (src/struct_fields.hpp), the attribute holds the
// POINTER ITSELF and not a handle minted by the seam: the job data is the submitter's own pointer
// coming back to it, and the job id is the block Oms_Resource_Job_Insert returned to it, which it
// must free (oms_resource_support.ex.c:757-759). Both ends are processes of ONE NODE, and a node
// is one partition: the only way to a resource handle is Oms_Resource_Handle_Get, whose
// OMSC_PR_POINTER read aborts by name from another partition (finding K49). Neither value reaches
// a result.
void* job_attr_materialise(const packet::Ici& ici, std::string_view attr) {
    return process::kp::op_ici_attr_get_ptr(ici, attr).value_or(nullptr);
}
bool job_attr_store(packet::Ici& ici, std::string_view attr, const void* p) {
    return process::kp::op_ici_attr_set_ptr(ici, attr, const_cast<void*>(p)).has_value();
}
const bool job_structs_registered = [] {
    for (const char* attr : {"job data", "job id"})
        register_ici_struct("oms_job_data", attr, &job_attr_materialise, &job_attr_store);
    return true;
}();

}  // namespace

process::KpStatus register_ref_formats(packet::FormatRegistry& reg) {
    // utilities/oms/oms_job_data.ic.m, the ICI oms_resource_job_completed installs on the
    // OMSC_JOB_COMPLETE interrupt (ref/src/oms_resource_support.ex.c:744-750). The format file
    // declares two attributes, `job data@structure@@` and `job id@structure@@` -- both structures,
    // both with an EMPTY default. A pointer attribute is a 64-bit unsigned integer here
    // (kp::op_ici_attr_set_ptr), which is what the transports' own handle attributes are
    // (udp/src/formats.cpp); job_attr_store above is how the model's pointers get into them.
    (void)job_structs_registered;
    using packet::FieldDef;
    auto r = reg.add_shared({"oms_job_data", {FieldDef::uint_("job data", 64, 0), FieldDef::uint_("job id", 64, 0)}});
    if (!r) return process::kp_fail(process::KpError::InvalidArgument);
    return {};
}

}  // namespace netlab::refport
