// refport_atm_devices.cpp -- the netlab table for each reference ATM process model the ATM devices
// of the library name beyond the translator, the switch and the layer (refport_models.cpp).
//
// PROVENANCE: ours, but READ OFF the reference, exactly as refport_models.cpp is: every state,
// forced flag, transition and evaluation order was extracted from the file's FSM_* macros by
// sim/tools/opnet/pr_fsm_table.py, and every interrupt setting and attribute default from the
// matching .pr.m by sim/tools/opnet/prm_attrs.py.

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <variant>

#include "ref_shared_state.hpp"
#include "netlab/process/module.hpp"
#include "netlab/refport/ip_bridge.hpp"
#include "netlab/refport/ref_process.hpp"
#include "ref_atm_device_models.hpp"
#include "ref_prm_defaults.hpp"

extern "C" {
// The entry points ref/src/ams_aal_disp_v3.pr.c defines.
void ams_aal_disp_v3(void);
::VosT_Poolmem_Class_Desc* _op_ams_aal_disp_v3_init(int* init_block_ptr);
void* _op_ams_aal_disp_v3_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_ams_aal_disp_v3_terminate(void);
void _op_ams_aal_disp_v3_diag(void);
void _op_ams_aal_disp_v3_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);
// The entry points ref/src/ams_atm_call_control.pr.c defines.
void ams_atm_call_control(void);
::VosT_Poolmem_Class_Desc* _op_ams_atm_call_control_init(int* init_block_ptr);
void* _op_ams_atm_call_control_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_ams_atm_call_control_terminate(void);
void _op_ams_atm_call_control_diag(void);
void _op_ams_atm_call_control_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);
// The entry points ref/src/ams_atm_signaling.pr.c defines.
void ams_atm_signaling(void);
::VosT_Poolmem_Class_Desc* _op_ams_atm_signaling_init(int* init_block_ptr);
void* _op_ams_atm_signaling_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_ams_atm_signaling_terminate(void);
void _op_ams_atm_signaling_diag(void);
void _op_ams_atm_signaling_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);
// The entry points ref/src/ams_atm_rte.pr.c defines.
void ams_atm_rte(void);
::VosT_Poolmem_Class_Desc* _op_ams_atm_rte_init(int* init_block_ptr);
void* _op_ams_atm_rte_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_ams_atm_rte_terminate(void);
void _op_ams_atm_rte_diag(void);
void _op_ams_atm_rte_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);
// The entry points ref/src/ams_ipif_v4.pr.c defines.
void ams_ipif_v4(void);
::VosT_Poolmem_Class_Desc* _op_ams_ipif_v4_init(int* init_block_ptr);
void* _op_ams_ipif_v4_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_ams_ipif_v4_terminate(void);
void _op_ams_ipif_v4_diag(void);
void _op_ams_ipif_v4_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);
// The entry points ref/src/ams_traf_gen_v3.pr.c defines.
void ams_traf_gen_v3(void);
::VosT_Poolmem_Class_Desc* _op_ams_traf_gen_v3_init(int* init_block_ptr);
void* _op_ams_traf_gen_v3_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_ams_traf_gen_v3_terminate(void);
void _op_ams_traf_gen_v3_diag(void);
void _op_ams_traf_gen_v3_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);
// The entry points ref/src/ams_traf_sink_v3.pr.c defines.
void ams_traf_sink_v3(void);
::VosT_Poolmem_Class_Desc* _op_ams_traf_sink_v3_init(int* init_block_ptr);
void* _op_ams_traf_sink_v3_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_ams_traf_sink_v3_terminate(void);
void _op_ams_traf_sink_v3_diag(void);
void _op_ams_traf_sink_v3_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);
// The entry points ref/src/ams_atm_dr_v3.pr.c defines.
void ams_atm_dr_v3(void);
::VosT_Poolmem_Class_Desc* _op_ams_atm_dr_v3_init(int* init_block_ptr);
void* _op_ams_atm_dr_v3_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_ams_atm_dr_v3_terminate(void);
void _op_ams_atm_dr_v3_diag(void);
void _op_ams_atm_dr_v3_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);
// The entry points ref/src/ams_aal5_conn_v3.pr.c defines.
void ams_aal5_conn_v3(void);
::VosT_Poolmem_Class_Desc* _op_ams_aal5_conn_v3_init(int* init_block_ptr);
void* _op_ams_aal5_conn_v3_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_ams_aal5_conn_v3_terminate(void);
void _op_ams_aal5_conn_v3_diag(void);
void _op_ams_aal5_conn_v3_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);
// The entry points ref/src/ams_aal_sscop.pr.c defines.
void ams_aal_sscop(void);
::VosT_Poolmem_Class_Desc* _op_ams_aal_sscop_init(int* init_block_ptr);
void* _op_ams_aal_sscop_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_ams_aal_sscop_terminate(void);
void _op_ams_aal_sscop_diag(void);
void _op_ams_aal_sscop_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);
// The entry points ref/src/ams_atm_call_src_v3.pr.c defines.
void ams_atm_call_src_v3(void);
::VosT_Poolmem_Class_Desc* _op_ams_atm_call_src_v3_init(int* init_block_ptr);
void* _op_ams_atm_call_src_v3_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_ams_atm_call_src_v3_terminate(void);
void _op_ams_atm_call_src_v3_diag(void);
void _op_ams_atm_call_src_v3_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);
// The entry points ref/src/ams_atm_call_net_v3.pr.c defines.
void ams_atm_call_net_v3(void);
::VosT_Poolmem_Class_Desc* _op_ams_atm_call_net_v3_init(int* init_block_ptr);
void* _op_ams_atm_call_net_v3_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_ams_atm_call_net_v3_terminate(void);
void _op_ams_atm_call_net_v3_diag(void);
void _op_ams_atm_call_net_v3_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);
// The entry points ref/src/ams_atm_call_dst_v3.pr.c defines.
void ams_atm_call_dst_v3(void);
::VosT_Poolmem_Class_Desc* _op_ams_atm_call_dst_v3_init(int* init_block_ptr);
void* _op_ams_atm_call_dst_v3_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_ams_atm_call_dst_v3_terminate(void);
void _op_ams_atm_call_dst_v3_diag(void);
void _op_ams_atm_call_dst_v3_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);
// The entry points ref/src/oms_atm_spvx_conf.pr.c defines.
void oms_atm_spvx_conf(void);
::VosT_Poolmem_Class_Desc* _op_oms_atm_spvx_conf_init(int* init_block_ptr);
void* _op_oms_atm_spvx_conf_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_oms_atm_spvx_conf_terminate(void);
void _op_oms_atm_spvx_conf_diag(void);
void _op_oms_atm_spvx_conf_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);
// The entry points ref/src/atm_spvx_conf.pr.c defines.
void atm_spvx_conf(void);
::VosT_Poolmem_Class_Desc* _op_atm_spvx_conf_init(int* init_block_ptr);
void* _op_atm_spvx_conf_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_atm_spvx_conf_terminate(void);
void _op_atm_spvx_conf_diag(void);
void _op_atm_spvx_conf_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);
// The entry points ref/src/ams_basetraf.pr.c defines.
void ams_basetraf(void);
::VosT_Poolmem_Class_Desc* _op_ams_basetraf_init(int* init_block_ptr);
void* _op_ams_basetraf_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_ams_basetraf_terminate(void);
void _op_ams_basetraf_diag(void);
void _op_ams_basetraf_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);
// The entry points ref/src/oms_basetraf_src.pr.c defines.
void oms_basetraf_src(void);
::VosT_Poolmem_Class_Desc* _op_oms_basetraf_src_init(int* init_block_ptr);
void* _op_oms_basetraf_src_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_oms_basetraf_src_terminate(void);
void _op_oms_basetraf_src_diag(void);
void _op_oms_basetraf_src_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);
}  // extern "C"

namespace netlab::refport {
namespace {

using process::FsmDef;

void from_prm(FsmDef& d, std::size_t k) {
    d.intrpts.begsim = prm::begsim_at(k);
    d.intrpts.endsim = prm::endsim_at(k);
    d.attributes = prm::attr_defs_at(k);
}

consteval bool keeps_network_wide_state(std::string_view model) {
#define NETLAB_REF_MODEL_STATE(name, objects) \
    if (model == name) return (objects) > 0;
#include "ref_network_wide_models.inc"
#undef NETLAB_REF_MODEL_STATE
    throw "this model has no row in ref_network_wide_models.inc: run ref_state_audit.py --write";
}

// atm/ams_aal_disp_v3: the AAL of every ATM node. It notifies its neighbours, queues setup
// requests until notification is complete, and creates one connection process per call by AAL type
// (ams_aal1_conn_v3, ams_aal2_conn_v3, ams_aal34_conn_v3, ams_aal5_conn_v3) and the SAAL
// (ams_aal_sscop) for signalling.
const FsmDef& ams_aal_disp_v3_table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = "ams_aal_disp_v3";
        d.initial = "INIT";
        d.states = {
            {"dispatch", false, "e0", "x0", ""},
            {"INIT", true, "e1", "", ""},
            {"notify", true, "e2", "", ""},
            {"setup", true, "e3", "", ""},
            {"conn irpt", true, "e4", "", ""},
            {"SAAL PDU", true, "e5", "", ""},
            {"cpcs/sar", true, "e6", "", ""},
        };
        d.transitions = {
            {"dispatch", "notify", "NEIGHBOR_NOTIFY", "", ""},
            {"dispatch", "setup", "SSCOP_CONN_SIGNAL", "", ""},
            {"dispatch", "SAAL PDU", "SSCOP_PDU", "", ""},
            {"dispatch", "cpcs/sar", "CPCS_SAR", "", ""},
            {"dispatch", "conn irpt", "default", "", ""},
            {"INIT", "dispatch", "default", "", ""},
            {"notify", "dispatch", "default", "", ""},
            {"setup", "dispatch", "default", "", ""},
            {"conn irpt", "dispatch", "default", "", ""},
            {"SAAL PDU", "dispatch", "default", "", ""},
            {"cpcs/sar", "dispatch", "default", "", ""},
        };
        d.state_vars = {
            "int my_pro_id", "Boolean neighbor_notify_is_complete", "List request_queue",
            "AalT_Module_Data module_data", "Boolean debug_mode", "char pid_string [128]",
            "int my_address", "AmsT_Aal_Current_Ev_Info* to_sscop_cur_ev_info_ptr", "Objid my_id",
            "AtmT_ATM_State* atm_state_ptr", "double sar_rate", "Objid sscop_parms_child_objid",
        };
        d.temp_vars = {
            "AtmT_Connection_Handle atm_connection_handle", "Ici* if_iciptr", "int intrpt_type",
            "int intrpt_code", "Ici* aal_handle_iciptr", "Prohandle* aal_prohandle_ptr",
            "int aal_type", "Objid atm_stream_id", "Ici* req_iciptr", "int primitive",
            "int src_address", "Prohandle sscop_prohandle", "Prohandle* sscop_prohandle_ptr",
            "Packet* sscop_pdu", "AalT_Ptc* ptc_mem_ptr", "AalT_Ptc* temp_ptc_mem_ptr",
            "AalT_Conn_Info* conn_info_ptr", "Prohandle aal_prohandle",
        };
        // The .pr.m's interrupt settings and declared defaults (ref_prm_defaults.inc).
        from_prm(d, prm::index_of("ams_aal_disp_v3"));
        d.doc = "The reference's own AAL dispatcher: creates one AAL connection process per call and the SAAL, from atm/ams_aal_disp_v3.pr.c.";
        return d;
    }();
    return def;
}

// atm/ams_atm_call_control: call admission and the PVX tables. After neighbour notification it
// creates ams_basetraf only when the node has a demand, and atm_spvx_conf only when the network has
// connection demands and no ATM_SPVx_Config node (ams_atm_call_control.pr.c:374-379, :1400-1435).
const FsmDef& ams_atm_call_control_table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = "ams_atm_call_control";
        d.initial = "INIT";
        d.states = {
            {"idle", false, "e0", "x0", ""},
            {"Est_Req", true, "e1", "", ""},
            {"Est_Ind", true, "e2", "", ""},
            {"Rel_Ind", true, "e3", "", ""},
            {"Rel_Req", true, "e4", "", ""},
            {"data", true, "e5", "", ""},
            {"INIT", true, "e6", "", ""},
            {"config", false, "e7", "x7", ""},
            {"Est_Con", true, "e8", "", ""},
            {"Rel_Con", true, "e9", "", ""},
            {"spawn_basetraf", true, "e10", "", ""},
            {"PVX_CONFIG", true, "e11", "", ""},
            {"Hard_PVX_CONF", true, "e12", "", ""},
        };
        d.transitions = {
            {"idle", "data", "DATA", "", ""},
            {"idle", "Est_Req", "Est_Req", "", ""},
            {"idle", "Est_Ind", "Est_Ind", "", ""},
            {"idle", "Est_Con", "Est_Con", "", ""},
            {"idle", "Rel_Con", "Rel_Con", "", ""},
            {"idle", "Rel_Ind", "Rel_Ind", "", ""},
            {"idle", "Rel_Req", "Rel_Req", "", ""},
            {"idle", "PVX_CONFIG", "PVX_CONFIG", "", ""},
            {"idle", "Hard_PVX_CONF", "HARDCODED_PVX_CONFIG", "", ""},
            {"idle", "idle", "default", "", ""},
            {"Est_Req", "idle", "default", "", ""},
            {"Est_Ind", "idle", "default", "", ""},
            {"Rel_Ind", "idle", "default", "", ""},
            {"Rel_Req", "idle", "default", "", ""},
            {"data", "idle", "default", "", ""},
            {"INIT", "config", "default", "", ""},
            {"config", "spawn_basetraf", "NOTIFY_COMPLETE", "", ""},
            {"config", "config", "default", "", ""},
            {"Est_Con", "idle", "default", "", ""},
            {"Rel_Con", "idle", "default", "", ""},
            {"spawn_basetraf", "idle", "default", "", ""},
            {"PVX_CONFIG", "idle", "default", "", ""},
            {"Hard_PVX_CONF", "idle", "default", "", ""},
        };
        d.state_vars = {
            "AtmT_ATM_State* atm_state_ptr", "List* stored_event_lptr",
            "Boolean stored_event_pending", "Objid my_id", "Objid my_node_id",
            "char proc_model_name [64]", "char pid_string [256]",
            "AmsT_Neighbor_Data* nbr_data_ptr", "Objid sig_layer_module_id", "Objid aal_module_id",
            "int from_aal_stream_index", "int to_aal_stream_index",
            "int from_sig_layer_stream_index", "int to_sig_layer_stream_index",
            "List* atm_conn_list_ptr", "Stathandle call_block_ratio_lhandle",
            "Stathandle call_setup_time_lhandle", "int calls_attempted_local_count",
            "int calls_rejected_local_count", "List* pvx_conn_handle_lptr",
            "OmsT_Pr_Handle my_oms_pr_rec_handle", "Prohandle ams_basetraf_prohandle",
            "AmsT_Basetraf_CC_Ptc_Mem* ams_basetraf_ptc_mem_ptr", "int ams_basetraf_proid",
            "Prohandle my_prohandle", "Boolean use_ams_basetraf",
            "Boolean ready_to_process_new_call", "List* list_of_call_to_process",
            "Boolean export_routed_connections", "Boolean export_unrouted_connections",
            "int spvx_setup_mode",
        };
        d.temp_vars = {
            "char msg_str [128]", "Evhandle evh", "AmsT_Event_Info* event_ptr",
            "AtmT_Conn_Status conn_status", "double start_time", "double deletion_time",
            "double sim_duration", "double current_time", "Ici* intrpt_iciptr", "int intrpt_code",
            "int intrpt_type", "int intrpt_source", "int intrpt_strm", "int primitive",
            "int outstrm", "Packet* pkptr", "AtmT_Connection_Handle atm_connection_handle",
            "int sscop_status", "int sap_number", "Objid appl_objid", "int source_atm_addr",
            "int calls_attempted_global_count", "int calls_rejected_global_count",
            "int cc_to_apl_strm_id", "int list_index", "Boolean is_pvc_config",
            "AmsT_PVX_Desc* pvx_element_ptr", "AmsT_Traf_Characteristic_Desc* in_char_desc_ptr",
            "AmsT_Traf_Characteristic_Desc* out_char_desc_ptr",
            "AmsT_Traf_Characteristic_Desc* tmp_char_desc_ptr", "char str1[256]",
            "Packet* bgutil_pkptr", "char trace_str1 [512]", "char trace_str2 [512]",
            "char trace_str3 [512]", "char dest_hname [256]",
            "char cc_mod_name [OMSC_HNAME_MAX_LEN]", "char apl_mod_name [OMSC_HNAME_MAX_LEN]",
            "Objid dest_objid", "int num_pvx, i", "int in_port_num, out_port_num", "int pvx_type",
            "int vpi_value_allocated", "int incmg_vpi", "int incmg_vci", "int outg_vpi",
            "int outg_vci", "int ici_type", "Boolean rev_dir_flag",
            "AmsT_Hard_PVX_Desc* hard_pvx_ptr", "AtmT_Port_Desc* port_desc_ptr",
            "AtmT_VP_Desc* vp_desc_ptr", "AtmT_VC_Desc* vc_desc_ptr",
            "AtmT_Call_Desc* call_desc_ptr", "AmsT_Traf_Contract* traf_cont_ptr",
            "List* hard_pvx_lptr", "Boolean vp_supported", "char* port_num_str",
            "OmsT_Source_Type source_type",
        };
        // The .pr.m's interrupt settings and declared defaults (ref_prm_defaults.inc).
        from_prm(d, prm::index_of("ams_atm_call_control"));
        d.doc = "The reference's own ATM call control: call setup and release between the application, the AAL and signalling, and the hard PVX table, from atm/ams_atm_call_control.pr.c.";
        return d;
    }();
    return def;
}

// atm/ams_atm_signaling: the signalling layer. It creates the per-call ams_atm_call_src_v3,
// ams_atm_call_dst_v3 and ams_atm_call_net_v3 processes when a call is set up.
const FsmDef& ams_atm_signaling_table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = "ams_atm_signaling";
        d.initial = "INIT";
        d.states = {
            {"INIT", true, "e0", "", ""},
            {"wait", false, "e1", "x1", ""},
            {"AAL Estab", true, "e2", "", ""},
            {"AAL other", true, "e3", "", ""},
            {"control cell", true, "e4", "", ""},
            {"ATM setup", true, "e5", "", ""},
            {"config", false, "e6", "x6", ""},
            {"AAL intrpt", true, "e7", "", ""},
            {"ATM signal other", true, "e8", "", ""},
            {"INIT 2", false, "e9", "x9", ""},
            {"Recovery", true, "e10", "", ""},
            {"Failure", true, "e11", "", ""},
        };
        d.transitions = {
            {"INIT", "config", "default", "", ""},
            {"wait", "control cell", "ATM_CELL", "", ""},
            {"wait", "AAL intrpt", "CALL_CONTROL_INTRPT", "", ""},
            {"wait", "wait", "EVENT_STORED", "", ""},
            {"wait", "Recovery", "ELEMENT_RECOVER", "", ""},
            {"wait", "Failure", "FAIL_INTRUPT", "", ""},
            {"AAL Estab", "wait", "default", "", ""},
            {"AAL other", "wait", "default", "", ""},
            {"control cell", "ATM setup", "ATM_SETUP", "", ""},
            {"control cell", "ATM signal other", "ATM_SIGNAL_OTHER", "", ""},
            {"ATM setup", "wait", "default", "", ""},
            {"config", "INIT 2", "NOTIFY_COMPLETE", "", ""},
            {"config", "config", "default", "", ""},
            {"AAL intrpt", "AAL Estab", "AAL_SETUP_REQ", "", ""},
            {"AAL intrpt", "wait", "SIGVC_ESTAB_Con", "", ""},
            {"AAL intrpt", "AAL other", "default", "", ""},
            {"ATM signal other", "wait", "default", "", ""},
            {"INIT 2", "wait", "WAIT", "", ""},
            {"INIT 2", "INIT 2", "default", "", ""},
            {"Recovery", "wait", "default", "", ""},
            {"Failure", "wait", "default", "", ""},
        };
        d.state_vars = {
            "Objid my_id", "Objid my_node_objid", "Prohandle my_prohandle", "int my_pro_id",
            "char proc_model_name[20]", "char pid_string [128]", "Prohandle route_pro_handle",
            "List stored_event_list", "Boolean stored_event_pending",
            "Objid call_control_module_id", "int to_call_control_stream_index",
            "int from_call_control_stream_index", "Boolean debug_mode",
            "AtmT_ATM_State* atm_state_ptr", "AmsT_Neighbor_Data* nbr_data_ptr",
            "AtmT_Mgmt_Interface* mgmt_if_ptr", "AtmT_Trace_Info tr_info",
            "OmsT_Pr_Handle own_process_record_handle", "AtmT_Connection_Handle* conn_handle_ptr",
            "Boolean* pvx_source", "List* trunk_report_list_ptr",
        };
        d.temp_vars = {
            "int call_ref", "int retry_count", "int dest_addr", "Packet* atm_signal_pkptr",
            "int message_type", "int port_value", "Ici* vc_handle_ptr", "char disp_string [128]",
            "Boolean stored_event_flag", "Objid reroute_parms_objid", "Objid reroute_child_objid",
            "Prohandle call_prohandle", "int aal_primitive", "Evhandle evh", "int num_interfaces",
            "int intf_index", "AmsT_Event_Info* event_ptr", "Objid source_objid",
            "AmsT_Rte_Protocol dyn_rte_protocol", "char spvc_retry_timer_str [256]",
            "AtmT_Port_Desc* port_desc_ptr", "AtmT_VP_Desc* vp_desc_ptr",
            "AtmT_Call_Desc* call_desc_ptr", "AtmT_VC_Desc* vc_desc_ptr", "int vc_index",
            "int intrpt_type", "int intrpt_code", "int intrpt_strm", "Ici* intrpt_ici",
            "AtmT_Connection_Handle incoming_conn_handle", "List proc_record_handle_list",
            "OmsT_Pr_Handle rte_proc_record_handle", "Objid rtemod_objid",
            "Compcode rtemod_compcode", "AtmT_Dr_Route_Info** route_info_pptr",
            "int record_handle_list_size", "AtmT_Port_Desc* failed_port_desc_ptr",
            "int link_fail_report_export", "char node_name [128]", "Objid neighbor_node_objid",
            "char neighbor_node_name [128]", "AtmT_Failure_Info* failure_info",
            "int num_links_assoc, link_counter", "Objid link_objid", "int num_out_assoc, i",
            "Objid rx_objid", "Objid strm_objid", "int trans_in_strm_index",
            "Boolean complete_failure",
        };
        // The .pr.m's interrupt settings and declared defaults (ref_prm_defaults.inc).
        from_prm(d, prm::index_of("ams_atm_signaling"));
        d.doc = "The reference's own ATM signalling (Q.2931 messages over the SAAL), from atm/ams_atm_signaling.pr.c.";
        return d;
    }();
    return def;
}

// atm/ams_atm_rte: the routing parent of every ATM switch, generated from its .pr.m. Init reads
// the network's `ATM Dynamic Routing Protocol` and moves to one of three unforced states, each of
// which creates one child -- ams_atm_dr_v3 for distance-vector routing, pnni_node_mgr for
// explicit PNNI, pnni_rte for fast-mode PNNI -- and steers its interrupts to it. Init has no default transition: the three conditions cover the attribute's
// three values.
const FsmDef& ams_atm_rte_table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = "ams_atm_rte";
        d.initial = "Init";
        d.states = {
            {"Init", true, "e0", "", ""},
            {"DV_based", false, "e1", "x1", ""},
            {"Exp_PNNI", false, "e2", "x2", ""},
            {"FM_PNNI", false, "e3", "x3", ""},
        };
        d.transitions = {
            {"Init", "DV_based", "DV_Based_Rte", "", ""},
            {"Init", "Exp_PNNI", "Exp_PNNI", "", ""},
            {"Init", "FM_PNNI", "FM_PNNI", "", ""},
        };
        d.state_vars = {
            "AmsT_Rte_Protocol dyn_rte_protocol", "Prohandle dyn_rte_prohandle",
            "Prohandle my_prohandle",
        };
        d.temp_vars = {
            "int rte_protocol", "PnniT_Ptc_Mem* ptc_mem_ptr", "char temp_str [128]",
        };
        // The .pr.m's interrupt settings and declared defaults (ref_prm_defaults.inc).
        from_prm(d, prm::index_of("ams_atm_rte"));
        d.doc = "The reference's own ATM routing parent, generated from atm/ams_atm_rte.pr.m by the reference's op_mko: creates the network's dynamic routing protocol process.";
        return d;
    }();
    return def;
}

// atm/ams_ipif_v4: IP over ATM, between ip_encap_v4 and the AAL. It reads the reference's own IP
// module data through the process registry: the IP support layer's bridge builds it, and the
// procedures of the IP group it calls are the reference's own (ref/src, the IP support layer).
const FsmDef& ams_ipif_v4_table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = "ams_ipif_v4";
        d.initial = "INIT";
        d.states = {
            {"WAIT", false, "e0", "x0", ""},
            {"ARRIVAL", true, "e1", "", ""},
            {"ESTAB", true, "e2", "", ""},
            {"TERMIN", true, "e3", "", ""},
            {"ERROR", true, "e4", "", ""},
            {"INIT", false, "e5", "x5", ""},
            {"END", true, "e6", "", ""},
            {"INCOMING", true, "e7", "", ""},
            {"cc_sync", false, "e8", "x8", ""},
            {"layer_sync", false, "e9", "x9", ""},
            {"arp_config_1", false, "e10", "x10", ""},
            {"ip_sync_1", false, "e11", "x11", ""},
            {"ip_sync_2", false, "e12", "x12", ""},
            {"arp_config_2", true, "e13", "", ""},
        };
        d.transitions = {
            {"WAIT", "ARRIVAL", "ARRIVAL", "", ""},
            {"WAIT", "ESTAB", "ESTAB", "", ""},
            {"WAIT", "TERMIN", "TERMIN || RELEASE", "", ""},
            {"WAIT", "END", "CALL_END", "", ""},
            {"WAIT", "INCOMING", "INCOMING", "", ""},
            {"WAIT", "arp_config_2", "ARP_CONFIGURE", "", ""},
            {"WAIT", "ERROR", "default", "", ""},
            {"ARRIVAL", "WAIT", "default", "", ""},
            {"ESTAB", "WAIT", "default", "", ""},
            {"TERMIN", "WAIT", "default", "", ""},
            {"ERROR", "WAIT", "default", "", ""},
            {"INIT", "cc_sync", "NEIGHBOR_NOTIFY", "", ""},
            {"INIT", "INIT", "default", "", ""},
            {"END", "WAIT", "default", "", ""},
            {"INCOMING", "WAIT", "default", "", ""},
            {"cc_sync", "layer_sync", "(SELF_INTRPT)", "", ""},
            {"layer_sync", "ip_sync_1", "ATM_ADDR_RESOLVED", "", ""},
            {"layer_sync", "layer_sync", "default", "", ""},
            {"arp_config_1", "WAIT", "(SELF_INTRPT)", "", ""},
            {"ip_sync_1", "ip_sync_2", "(SELF_INTRPT)", "", ""},
            {"ip_sync_2", "arp_config_1", "(SELF_INTRPT)", "", ""},
            {"arp_config_2", "WAIT", "default", "", ""},
        };
        d.state_vars = {
            "Objid my_id", "Objid my_node_id", "Objid call_control_module_id", "List* packet_list",
            "AmsT_Neighbor_Data* neighbor_data_ptr", "int to_call_control_stream_index",
            "int from_call_control_stream_index", "int to_ip_stream_index",
            "int from_ip_stream_index", "int debug_mode", "double inactive_release_time",
            "Boolean dest_addr_info_obtained", "List* dest_addr_list_ptr [2]",
            "NatoT_Table_Handle global_ip_table_handle", "IpT_Interface_Info * local_intf_ptr",
            "short local_intf_table_index", "Boolean log_written", "int sv_atm_address",
            "OmsT_Pr_Handle own_process_record_handle", "Boolean pvc_configuration_complete",
            "Boolean pvp_configuration_complete",
            "PrgT_String_Hash_Table* gbl_net_addr_htable_ptr", "AtmT_ATM_State* atm_state_ptr",
            "List* spvx_conn_handle_lptr", "List* atm_conn_char_name_lptr",
            "PrgT_String_Hash_Table* connection_ref_htable",
            "PrgT_String_Hash_Table* pvx_connection_set_htable",
            "PrgT_String_Hash_Table* svc_connection_set_htable", "List* old_connections_lptr",
            "AmsT_Ipif_Conn_Table_Entry* subintf_pvx_conn_ptr_array",
            "PrgT_String_Hash_Table** subintf_svc_htable_ptr_array",
            "PrgT_String_Hash_Table* vc_name_htable", "Boolean no_svc_log_written",
            "IpT_Rte_Module_Data * ip_module_data_ptr",
            "PrgT_String_Hash_Table* svc_traf_contract_htable", "Boolean svc_disabled",
            "AmsT_Ipif_Pk_Struc pk_struc", "char pid_string [128]", "char proc_model_name [50]",
        };
        d.temp_vars = {
            "Ici* iciptr", "Ici* ipif_handle_iciptr", "int dest_addr", "int conn_type",
            "Boolean bgutil_svc", "AmsT_Ipif_Conn* conn_ptr",
            "AtmT_Connection_Handle atm_connection_handle", "AmsT_Ipif_Pk_Struc* pk_struc_copy",
            "int primitive", "int conn_ref", "int intrpt_type", "int intrpt_code",
        };
        // The .pr.m's interrupt settings and declared defaults (ref_prm_defaults.inc).
        from_prm(d, prm::index_of("ams_ipif_v4"));
        d.doc = "The reference's own IP over ATM interface: maps datagrams onto SVCs and PVCs, and ATM ARP, from atm/ams_ipif_v4.pr.c.";
        return d;
    }();
    return def;
}

// atm/ams_traf_gen_v3: the ATM application of atm_uni_src_adv and atm_station_adv, generated from
// its .pr.m. Once its neighbours are notified it schedules each `ATM Application Parameters` row's
// first call, asks call control for the connection, and sends on it until the call ends.
const FsmDef& ams_traf_gen_v3_table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = "ams_traf_gen_v3";
        d.initial = "INIT";
        d.states = {
            {"INIT", true, "e0", "", ""},
            {"config", false, "e1", "x1", ""},
            {"wait", false, "e2", "x2", ""},
            {"Est_Con", true, "e3", "", ""},
            {"Rel_Ind", true, "e4", "", ""},
            {"Rel_Con", true, "e5", "", ""},
            {"schedule", true, "e6", "", ""},
            {"Rel_Req", true, "e7", "", ""},
        };
        d.transitions = {
            {"INIT", "config", "default", "", ""},
            {"config", "schedule", "NOTIFY_COMPLETE", "", ""},
            {"config", "config", "default", "", ""},
            {"wait", "Rel_Con", "REL_CON", "", ""},
            {"wait", "Rel_Ind", "REL_IND", "", ""},
            {"wait", "Est_Con", "EST_CON", "", ""},
            {"wait", "Rel_Req", "REL_REQ", "", ""},
            {"wait", "wait", "default", "", ""},
            {"Est_Con", "wait", "default", "", ""},
            {"Rel_Ind", "wait", "default", "", ""},
            {"Rel_Con", "wait", "default", "", ""},
            {"schedule", "wait", "default", "", ""},
            {"Rel_Req", "wait", "default", "", ""},
        };
        d.state_vars = {
            "int debug_mode", "double avg_rate", "Objid call_control_module_id",
            "char pid_string [128]", "int to_call_control_stream_index", "Objid my_id",
            "List* proc_record_list", "AmsT_Neighbor_Data* nbr_data_ptr",
            "OmsT_Stat_Data* delay_stat_data_ptr", "Stathandle actual_load_bits_handle",
            "Stathandle actual_load_pkts_handle", "Stathandle actual_load_pps_handle",
            "Stathandle actual_load_bps_handle", "Stathandle global_actual_load_bits_handle",
            "Stathandle global_actual_load_pkts_handle",
            "Stathandle global_actual_load_pps_handle", "Stathandle global_actual_load_bps_handle",
            "Stathandle delay_handle", "Stathandle delay_variance_handle", "int num_sources",
            "List* conn_list", "char proc_model_name[15]",
            "OmsT_Pr_Handle own_process_record_handle", "Objid my_node_id",
            "List* pvc_pvp_conn_list", "Objid comp_id", "int conn_ref", "char node_name[128]",
            "AtmT_ATM_State* atm_state_ptr", "List* spvx_conn_handle_lptr", "double CBR_rate",
            "int SDT_block_size", "int PFC_payload_size", "int FEC_enable",
            "double aal1_gen_interval", "int aal1_pkt_size", "Boolean self_sink_check_done",
            "Boolean node_is_sink", "OmsT_Aa_Address_Handle oms_aa_handle",
        };
        d.temp_vars = {
            "int count", "double start_time", "int intrpt_type", "int intrpt_code",
            "int primitive", "Ici* iciptr", "AtmT_Connection_Handle incoming_conn_handle",
            "Ici* traf_src_handle_iciptr", "AmsT_Traf_Gen_Conn_Info* conn_ptr",
            "Objid traf_gen_child_id", "Objid arr_parm_id", "Objid arr_parm_child_id",
            "Packet* pkptr", "char disp_str [128]", "OmsT_Dist_Handle start_time_handle",
            "char start_time_str [256]", "double aal1_start_time_offset",
            "AtmT_AAL1_Mode aal1_mode", "double aal1_cell_rate",
        };
        // The .pr.m's interrupt settings and declared defaults (ref_prm_defaults.inc).
        from_prm(d, prm::index_of("ams_traf_gen_v3"));
        d.doc = "The reference's own ATM traffic generator, generated from atm/ams_traf_gen_v3.pr.m by the reference's op_mko: places calls and sends AAL traffic on them.";
        return d;
    }();
    return def;
}

// atm/ams_traf_sink_v3: the ATM application of atm_uni_dest_adv and atm_station_adv, generated
// from its .pr.m. It accepts an incoming call with `acceptance_probability` and destroys what
// arrives, recording delay and throughput.
const FsmDef& ams_traf_sink_v3_table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = "ams_traf_sink_v3";
        d.initial = "INIT";
        d.states = {
            {"sink", false, "e0", "x0", ""},
            {"INIT", false, "e1", "x1", ""},
        };
        d.transitions = {
            {"sink", "sink", "default", "", ""},
            {"INIT", "sink", "default", "", ""},
        };
        d.state_vars = {
            "int debug_mode", "char pid_string [128]", "int accept_flag",
            "AmsT_Neighbor_Data* neighbor_data_ptr", "Stathandle actual_thruput_bits_handle",
            "Stathandle actual_thruput_pkts_handle", "Stathandle actual_thruput_bps_handle",
            "Stathandle actual_thruput_pps_handle", "Stathandle global_actual_thruput_bits_handle",
            "Stathandle global_actual_thruput_pkts_handle",
            "Stathandle global_actual_thruput_bps_handle",
            "Stathandle global_actual_thruput_pps_handle",
        };
        d.temp_vars = {
            "Ici* if_iciptr", "int primitive", "double delay", "double delay_variance",
            "Packet* pkptr", "AtmT_Connection_Handle atm_connection_handle",
            "AmsT_Traf_Contract* tmp_traf_con_ptr", "Stathandle* delay_handle_ptr",
            "Stathandle* delay_variance_handle_ptr", "OmsT_Stat_Data* delay_stat_data_ptr",
            "Objid my_id", "Objid own_node_objid", "Prohandle own_prohandle",
            "char proc_model_name [128]", "OmsT_Pr_Handle own_process_record_handle",
        };
        // The .pr.m's interrupt settings and declared defaults (ref_prm_defaults.inc).
        from_prm(d, prm::index_of("ams_traf_sink_v3"));
        d.doc = "The reference's own ATM traffic sink, generated from atm/ams_traf_sink_v3.pr.m by the reference's op_mko: accepts calls and counts what arrives.";
        return d;
    }();
    return def;
}

// atm/ams_atm_dr_v3: the distance-vector routing protocol, generated from its .pr.m, which
// ams_atm_rte creates in its own module for the default `ATM Dynamic Routing Protocol` (0,
// ams_atm_sim_attr_cache.ex.c:176-201) and steers the module's stream, remote, failure,
// recovery and end interrupts to (ams_atm_rte.pr.c:98-114). It reads the router's
// `ATM Routing Parameters` / `Distance Vector Parameters` (ams_atm_dr_v3.pr.c:1791-1796).
const FsmDef& ams_atm_dr_v3_table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = "ams_atm_dr_v3";
        d.initial = "INIT";
        d.states = {
            {"WAIT", false, "e0", "x0", ""},
            {"ADVERT", true, "e1", "", ""},
            {"ARP", true, "e2", "", ""},
            {"UPDATE", true, "e3", "", ""},
            {"INIT 2", false, "e4", "x4", ""},
            {"FAILURE", true, "e5", "", ""},
            {"RECOVERY", true, "e6", "", ""},
            {"INIT", true, "e7", "", ""},
            {"config", false, "e8", "x8", ""},
        };
        d.transitions = {
            {"WAIT", "ADVERT", "RTE_AD", "", ""},
            {"WAIT", "ARP", "ARP", "", ""},
            {"WAIT", "UPDATE", "UPDATE", "", ""},
            {"WAIT", "FAILURE", "FAILURE", "", ""},
            {"WAIT", "RECOVERY", "RECOVERY", "", ""},
            {"WAIT", "WAIT", "default", "", ""},
            {"ADVERT", "WAIT", "default", "", ""},
            {"ARP", "WAIT", "default", "", ""},
            {"UPDATE", "WAIT", "default", "", ""},
            {"INIT 2", "UPDATE", "default", "", ""},
            {"FAILURE", "WAIT", "default", "", ""},
            {"RECOVERY", "UPDATE", "default", "", ""},
            {"INIT", "config", "default", "", ""},
            {"config", "INIT 2", "NOTIFY_COMPLETE", "", ""},
            {"config", "config", "default", "", ""},
        };
        d.state_vars = {
            "Objid my_id", "Objid my_pro_id", "Objid my_node_id", "Prohandle my_prohandle",
            "Objid call_control_module_id", "int to_call_control_stream_index",
            "int from_call_control_stream_index", "AtmT_Dr_Node_Addr loc_node_addr",
            "AtmT_Trace_Info tr_info", "AmsT_Neighbor_Data* nbr_data_ptr",
            "List stored_event_list", "Boolean stored_event_pending",
            "AtmT_Connection_Handle* conn_handle_pptr", "OmsT_Pr_Handle own_process_record_handle",
            "int node_type", "List* route_list", "List* destination_address_list",
            "AtmT_Dr_Intf* interface_table", "int num_interfaces", "char proc_model_name [128]",
            "char pid_string [128]", "AtmT_ATM_State* atm_state_ptr", "int to_layer_stream_index",
            "Boolean passive_failure_detection", "Boolean debug_mode",
            "double regular_route_update", "AtmT_Dr_Route_Info* route_info_ptr",
            "List* gbl_end_station_address_map_list_ptr", "Boolean rte_sim_efficiency_enabled",
            "double rte_stop_time", "Objid sigmod_objid", "Objid dv_rte_child_params",
        };
        d.temp_vars = {
            "int i", "double dr_start_time", "int inv_type, intrpt_type", "Packet* pk_ptr",
            "int pk_type", "AtmT_Dr_Node_Addr dest_node_addr", "AtmT_Dr_Node_Addr src_node_addr",
            "int src_node_type", "AtmT_Port_Desc* pdesc_ptr", "AtmT_Dr_Route* route_ptr",
            "AtmT_Dr_Intf* intf_ptr", "int port", "char msg_str [128]",
            "Boolean active_failure_detection", "Evhandle evh", "double next_rte_update_time",
            "Ici* intrpt_iciptr", "AtmT_Connection_Handle connection_handle",
            "AtmT_ATM_State* nbr_atm_state_ptr", "int nbr_port_id",
            "AtmT_Port_Desc* nbr_port_desc_ptr", "Objid atm_rte_params",
            "Objid atm_rte_child_parms", "Objid dv_rte_params",
        };
        // The .pr.m's interrupt settings and declared defaults (ref_prm_defaults.inc).
        from_prm(d, prm::index_of("ams_atm_dr_v3"));
        d.doc = "The reference's own ATM distance-vector routing, generated from atm/ams_atm_dr_v3.pr.m by the reference's op_mko: route advertisements between switches, child of ams_atm_rte.";
        return d;
    }();
    return def;
}

// atm/ams_aal5_conn_v3: one AAL5 connection, a child ams_aal_disp_v3 creates per connection of
// that type (and the SAAL's data path). Segments to and reassembles from the ATM layer.
const FsmDef& ams_aal5_conn_v3_table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = "ams_aal5_conn_v3";
        d.initial = "setup";
        d.states = {
            {"setup", true, "e0", "", ""},
            {"data", false, "e1", "x1", ""},
            {"to_atm", true, "e2", "", ""},
            {"fr_atm", true, "e3", "", ""},
            {"end", true, "e4", "", ""},
            {"data_rel", false, "e5", "x5", ""},
            {"to_atm_rel", true, "e6", "", ""},
            {"fr_atm_rel", true, "e7", "", ""},
            {"release", true, "e8", "", ""},
            {"seg_send", true, "e9", "", ""},
            {"seg_send_rel", true, "e10", "", ""},
        };
        d.transitions = {
            {"setup", "data", "default", "", ""},
            {"data", "fr_atm", "FROM_ATM_DATA", "", ""},
            {"data", "to_atm", "TO_ATM_DATA || SSCOP_PDU", "", ""},
            {"data", "release", "release", "", ""},
            {"data", "seg_send", "PAYLOAD_SEND_TIMER", "", ""},
            {"to_atm", "data", "default", "", ""},
            {"fr_atm", "data", "default", "", ""},
            {"data_rel", "end", "release", "", ""},
            {"data_rel", "fr_atm_rel", "FROM_ATM_DATA", "", ""},
            {"data_rel", "to_atm_rel", "TO_ATM_DATA", "", ""},
            {"data_rel", "seg_send_rel", "PAYLOAD_SEND_TIMER", "", ""},
            {"data_rel", "release", "default", "", ""},
            {"to_atm_rel", "data_rel", "default", "", ""},
            {"fr_atm_rel", "data_rel", "default", "", ""},
            {"release", "data_rel", "default", "", ""},
            {"seg_send", "data", "default", "", ""},
            {"seg_send_rel", "data_rel", "default", "", ""},
        };
        d.state_vars = {
            "Prohandle my_prohandle", "Prohandle my_par_prohandle", "int my_pro_id",
            "AalT_Ptc* ptc_mem_ptr", "AalT_Module_Data* module_data_ptr",
            "AtmT_Connection_Handle atm_connection_handle", "int to_apl_stream_index",
            "int from_apl_stream_index", "char pid_string [128]", "Boolean debug_mode",
            "Sbhandle segmentation_buffer", "Sbhandle reassembly_buffer",
            "AmsT_Neighbor_Data* nbr_data_ptr", "double segmentation_time",
            "Prohandle* saal_prohandle_ptr", "Boolean sscop_prohandle_stored", "double seg_delay",
            "Boolean compound_cell_mode_is_enabled", "AmsT_Stat_Data ams_aal5_ete_data_local",
            "Stathandle global_ete_shandle", "Stathandle global_ete_var_shandle",
            "Stathandle ete_shandle", "Stathandle ete_var_shandle",
            "Boolean segment_send_scheduled", "Evhandle segment_send_evh",
            "List* cpcs_pdu_list_ptr", "int cpcs_pdu_list_size", "int cpcs_pdu_PT_field_index",
        };
        d.temp_vars = {
            "Objid apl_stream_id", "Objid my_id", "Packet* pkptr", "Packet* cpcs_pdu_ptr",
            "int user_to_user", "AmsT_Aal_Current_Ev_Info* aal_argmem_ptr", "int release",
            "Ici* sscop_iciptr", "double pcr", "double ete_delay", "Evhandle evh",
            "int intrpt_type", "int intrpt_strm", "int intrpt_code", "int payload_type",
            "Packet* test_cpcs_pdu_pkptr", "AmsT_Traf_Contract* traffic_contract_ptr",
        };
        // The .pr.m's interrupt settings and declared defaults (ref_prm_defaults.inc).
        from_prm(d, prm::index_of("ams_aal5_conn_v3"));
        d.doc = "The reference's own AAL5 connection process, from atm/ams_aal5_conn_v3.pr.c: CPCS framing and segmentation for one connection, child of ams_aal_disp_v3.";
        return d;
    }();
    return def;
}

// atm/ams_aal_sscop: SSCOP, the SAAL's reliable layer over AAL5, a child ams_aal_disp_v3 creates
// for a connection that asks for it, and for signalling.
const FsmDef& ams_aal_sscop_table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = "ams_aal_sscop";
        d.initial = "Init";
        d.states = {
            {"Idle", false, "e0", "x0", ""},
            {"Outgoing Conn", false, "e1", "x1", ""},
            {"Incoming Conn", true, "e2", "", ""},
            {"Outgoing disconn", false, "e3", "x3", ""},
            {"Recovery", false, "e4", "x4", ""},
            {"Data Xfer", false, "e5", "x5", ""},
            {"Init", true, "e6", "", ""},
        };
        d.transitions = {
            {"Idle", "Incoming Conn", "BGN", "", ""},
            {"Idle", "Outgoing Conn", "AA_Estab_Req", "", ""},
            {"Idle", "Idle", "default", "", ""},
            {"Outgoing Conn", "Idle", "AA_Release_Ind", "", ""},
            {"Outgoing Conn", "Data Xfer", "AA_Estab_Con || BGN || BGAK", "", ""},
            {"Outgoing Conn", "Outgoing disconn", "AA_Release_Req", "", ""},
            {"Outgoing Conn", "Outgoing Conn", "default", "", ""},
            {"Incoming Conn", "Idle", "AA_Release_Ind || BGREJ || END", "", ""},
            {"Incoming Conn", "Idle", "AA_Release_Req", "", ""},
            {"Incoming Conn", "Data Xfer", "default", "", ""},
            {"Outgoing disconn", "Outgoing Conn", "AA_Estab_Req", "", ""},
            {"Outgoing disconn", "Idle", "AA_Release_Con || END || ENDAK || BGREJ", "", ""},
            {"Outgoing disconn", "Incoming Conn", "BGN", "", ""},
            {"Outgoing disconn", "Outgoing disconn", "default", "", ""},
            {"Recovery", "Outgoing disconn", "AA_Release_Req", "", ""},
            {"Recovery", "Idle", "AA_Release_Ind", "", ""},
            {"Data Xfer", "Idle", "AA_Release_Ind || Timer_NoResp_Expiry || END", "", ""},
            {"Data Xfer", "Outgoing disconn", "AA_Release_Req", "", ""},
            {"Data Xfer", "Data Xfer", "default", "", ""},
            {"Init", "Outgoing Conn", "AA_Estab_Req", "", ""},
            {"Init", "Incoming Conn", "BGN", "", ""},
            {"Init", "Idle", "default", "", ""},
        };
        d.state_vars = {
            "Objid my_id", "Objid my_node_id", "Prohandle my_prohandle", "int my_pro_id",
            "Objid higher_layer_module_id", "int to_higher_layer_strm_index",
            "char err_msg_str [128]", "Prohandle* aal_conn_prohandle_ptr",
            "AmsT_SSCOP_State proc_state", "int vt_send_seq", "int vt_poll_seq", "int vt_ack_seq",
            "int vt_poll_ack", "int vt_max_send_seq", "int vt_poll_data", "int vt_max_poll_data",
            "int vt_cc", "int vt_max_cc", "int vt_conn_seq", "int vr_receive_seq",
            "int vr_highest_seq", "int vr_max_receive_seq", "int vr_conn_seq", "int max_stat",
            "AmsT_SSCOP_Queue_Handle trans_queue", "AmsT_SSCOP_Queue_Handle trans_buf",
            "AmsT_SSCOP_Queue_Handle retrans_queue", "AmsT_SSCOP_Queue_Handle receive_buf",
            "Evhandle timer_poll_evh", "double timer_poll_value", "Evhandle timer_noresp_evh",
            "double timer_noresp_value", "Evhandle timer_idle_evh", "double timer_idle_value",
            "Evhandle timer_keepalive_evh", "double timer_keepalive_value",
            "Evhandle timer_cc_evh", "double timer_cc_value",
            "AtmT_Connection_Handle atm_connection_handle",
            "AmsT_Aal_Current_Ev_Info* to_aal_conn_ev_info_ptr", "Boolean sd_pdu_queued_up",
            "Boolean ams_sscop_clear_buffers", "Boolean credit", "Boolean poll_after_retrans",
            "Boolean sscop_sim_eff_mode_enabled", "Boolean timer_idle_active",
        };
        d.temp_vars = {
            "AmsT_SSCOP_Event current_event", "AmsT_Aal_Current_Ev_Info* current_ev_info_ptr",
            "int incoming_conn_seq", "AmsT_SSCOP_BGN_Pdu_Params* bgn_pdu_params_ptr",
            "AmsT_SSCOP_BGAK_Pdu_Params* bgak_pdu_params_ptr",
        };
        // The .pr.m's interrupt settings and declared defaults (ref_prm_defaults.inc).
        from_prm(d, prm::index_of("ams_aal_sscop"));
        d.doc = "The reference's own SSCOP (Q.2110) process, from atm/ams_aal_sscop.pr.c: assured transfer for signalling and for applications that ask for it, child of ams_aal_disp_v3.";
        return d;
    }();
    return def;
}

// atm/ams_atm_call_src_v3: the calling side of one SVC, a child ams_atm_signaling creates per call
// it originates.
const FsmDef& ams_atm_call_src_v3_table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = "ams_atm_call_src_v3";
        d.initial = "INIT";
        d.states = {
            {"INIT", true, "e0", "", ""},
            {"Call Initiated (1)", false, "e1", "x1", ""},
            {"Outgoing Call Proceeding (3)", false, "e2", "x2", ""},
            {"Active", false, "e3", "x3", ""},
            {"Release Request (11)", false, "e4", "x4", ""},
            {"Release Indication (12)", true, "e5", "", ""},
            {"reject call", true, "e6", "", ""},
            {"NULL", false, "e7", "x7", ""},
            {"Call Route", true, "e8", "", ""},
            {"release cmpl", true, "e9", "", ""},
            {"call alloc", true, "e10", "", ""},
            {"retry_on_failure", false, "e11", "x11", ""},
        };
        d.transitions = {
            {"INIT", "Call Route", "CALL_FWD", "", ""},
            {"INIT", "reject call", "!CALL_FWD", "", ""},
            {"Call Initiated (1)", "Call Initiated (1)", "T303_FIRST_EXP", "", ""},
            {"Call Initiated (1)", "reject call", "T303_SECOND_EXP", "", ""},
            {"Call Initiated (1)", "release cmpl", "ATM_RELEASE_CMPL", "", ""},
            {"Call Initiated (1)", "call alloc", "ATM_CONNECT || ATM_CALL_PROC", "", ""},
            {"Outgoing Call Proceeding (3)", "Active", "ATM_CONNECT", "", ""},
            {"Outgoing Call Proceeding (3)", "Release Request (11)", "T310_EXP", "", ""},
            {"Outgoing Call Proceeding (3)", "Release Indication (12)", "ATM_RELEASE", "", ""},
            {"Outgoing Call Proceeding (3)", "release cmpl", "ATM_RELEASE_CMPL", "", ""},
            {"Active", "Release Request (11)", "ATM_RELEASE_REQ", "", ""},
            {"Active", "Release Indication (12)", "ATM_RELEASE || AA_RELEASE_IND", "", ""},
            {"Active", "release cmpl", "ATM_RELEASE_CMPL", "", ""},
            {"Active", "NULL", "FAILURE_EVENT && !CALLING_SWITCH", "", ""},
            {"Active", "retry_on_failure", "FAILURE_EVENT && CALLING_SWITCH", "", ""},
            {"Release Request (11)", "Release Request (11)", "T308_FIRST_EXP || ATM_CONNECT", "", ""},
            {"Release Request (11)", "NULL", "T308_SECOND_EXP || ATM_REL_ANY", "", ""},
            {"Release Indication (12)", "NULL", "default", "", ""},
            {"reject call", "NULL", "default", "", ""},
            {"Call Route", "Call Initiated (1)", "ROUTE_AVAIL", "", ""},
            {"Call Route", "reject call", "!REROUTE_FAILURE && !ROUTE_AVAIL", "", ""},
            {"Call Route", "retry_on_failure", "REROUTE_FAILURE && !ROUTE_AVAIL", "", ""},
            {"release cmpl", "retry_on_failure", "REROUTE_FAILURE", "", ""},
            {"release cmpl", "Call Route", "REROUTE_CRANKBACK", "", ""},
            {"release cmpl", "NULL", "default", "", ""},
            {"call alloc", "Outgoing Call Proceeding (3)", "ATM_CALL_PROC", "", ""},
            {"call alloc", "Active", "ATM_CONNECT", "", ""},
            {"retry_on_failure", "Call Route", "default", "", ""},
        };
        d.state_vars = {
            "AtmT_ATM_State* atm_state_ptr", "int my_pro_id", "Prohandle my_prohandle",
            "char pid_string [128]", "Objid my_id", "Objid layer_module_id", "Objid tlx_module_id",
            "int to_layer_stream_index", "AtmT_Dr_Route_Info* route_info_ptr",
            "AtmT_Trace_Info tr_info", "Boolean debug_mode", "Ici* aal_handle_iciptr",
            "AtmT_Call_Desc* call_dsptr", "int route_index", "int cause_value", "int qos_class",
            "Boolean rel_requested_due_to_310_expiry", "Evhandle T303_evhandle",
            "Evhandle T308_evhandle", "Evhandle T310_evhandle", "int T303_count", "int T308_count",
            "char call_ref_trace_str [25]", "AtmT_Connection_Handle* conn_handle_ptr",
            "AtmT_Connection_Handle atm_connection_handle", "Objid node_id",
            "char node_name [OMSC_HNAME_MAX_LEN]", "char pvp_call_ref_trace_str [25]",
            "Objid pnni_module_objid", "int pnni_metric", "int dyn_rte_protocol",
            "Boolean dtl_source_flag", "List* pref_route_list_ptr",
            "PnniT_Crankback_IE* crankback_ie", "int spvc_reroute_attempts",
            "OmsT_Dist_Handle spvc_reroute_timer_dsptr", "Boolean reroute_on_failure",
            "int num_spvc_reroute_attempts", "Boolean pvp_used_for_call_flag",
            "AtmT_Node_Id* atm_node_id_ptr", "AtmT_Peer_Group_Id* atm_pg_id_ptr",
            "List* restore_link_ig_lptr", "Boolean route_report", "int crankback_attempts",
            "Boolean reroute_on_crankback", "Boolean reroute_pref_path",
        };
        d.temp_vars = {
            "int call_ref", "int dest_addr", "int remote_minor_port", "char disp_string [128]",
            "Packet* atm_signal_pkptr", "int nsap", "int calling_party_address",
            "int local_minor_port", "int message_type", "int vci_value", "int vpi_value",
            "int vpi_value_allocated", "Ici* if_iciptr", "AtmT_VC_Desc* vc_ptr", "int intrpt_type",
            "int intrpt_code", "Ici* intrpt_ici", "Boolean route_available_flag",
            "Boolean bandwidth_unavailable", "int previous_call_status", "Compcode status",
            "int primitive", "AmsT_Traf_Contract* traf_contract_ptr", "int AAL_type",
            "char* port_num_str", "char* output_link_name", "Boolean rev_dir_flag",
            "Ici* aal_parms_iciptr", "AtmT_AAL_Params* aal_params_struct_ptr", "int port_value",
            "int other_call_ref", "Objid node_objid", "AmsT_QoS_Parms* qos_parms_ptr",
            "AtmT_Conn_Type conn_type", "AtmT_Port_Desc* port_desc_ptr",
            "double spvc_reroute_timer", "List* route_list_ptr", "List* record_route_lptr",
            "Boolean vc_route_status", "char* temp_str", "char* node_name_str",
            "Boolean terminate_process_flag", "Boolean max_node_call_count_reached",
            "AmsT_Traf_Parms traf_parms", "Boolean received_connect_in_rel_req",
            "PnniT_DTL* dtl_stack_ptr", "PnniT_End_Stn_Info* end_station_addr_map_ptr",
            "Boolean pnni_reroute", "char crankback_msg [50]", "int next_node_atm_addr",
            "int outgoing_port_id", "Boolean pref_node_flag",
            "AmsT_Pref_Node* first_node_in_pref_rte", "Compcode route_found",
            "AtmT_Failure_Info* failure_info",
        };
        // The .pr.m's interrupt settings and declared defaults (ref_prm_defaults.inc).
        from_prm(d, prm::index_of("ams_atm_call_src_v3"));
        d.doc = "The reference's own UNI/PNNI calling-side call process, from atm/ams_atm_call_src_v3.pr.c: SETUP, CALL PROCEEDING, CONNECT and release for one outgoing call, child of ams_atm_signaling.";
        return d;
    }();
    return def;
}

// atm/ams_atm_call_net_v3: one SVC through a switch, a child ams_atm_signaling creates per call it
// forwards.
const FsmDef& ams_atm_call_net_v3_table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = "ams_atm_call_net_v3";
        d.initial = "INIT";
        d.states = {
            {"INIT", true, "e0", "", ""},
            {"Call Initiated (1)", true, "e1", "", ""},
            {"Outgoing Call Proceeding (3)", true, "e2", "", ""},
            {"Call Present (6)", false, "e3", "x3", ""},
            {"call clear cont", true, "e4", "", ""},
            {"NULL", false, "e5", "x5", ""},
            {"Incoming Call Proceeding (9)", false, "e6", "x6", ""},
            {"Connect Request (8)", false, "e7", "x7", ""},
            {"Active (10)", false, "e8", "x8", ""},
            {"Release Indication (12)", false, "e9", "x9", ""},
            {"No Fwd Call", false, "e10", "x10", ""},
            {"call clear", true, "e11", "", ""},
            {"release_cmpl", false, "e12", "x12", ""},
            {"retry_on_failure", false, "e13", "x13", ""},
        };
        d.transitions = {
            {"INIT", "Call Initiated (1)", "FWD_CALL", "", ""},
            {"INIT", "No Fwd Call", "!FWD_CALL", "", ""},
            {"Call Initiated (1)", "Outgoing Call Proceeding (3)", "(VC_AVAIL) || (VP_SETUP)", "", ""},
            {"Call Initiated (1)", "release_cmpl", "(!VC_AVAIL) && (!VP_SETUP)", "", ""},
            {"Outgoing Call Proceeding (3)", "Call Present (6)", "ROUTE_AVAIL", "", ""},
            {"Outgoing Call Proceeding (3)", "release_cmpl", "!REROUTE_FAILURE && !ROUTE_AVAIL", "", ""},
            {"Outgoing Call Proceeding (3)", "retry_on_failure", "REROUTE_FAILURE && !ROUTE_AVAIL", "", ""},
            {"Call Present (6)", "Call Present (6)", "T303_FIRST_EXP", "", ""},
            {"Call Present (6)", "call clear", "ATM_REL_ANY", "", ""},
            {"Call Present (6)", "Incoming Call Proceeding (9)", "ATM_CALL_PROC", "", ""},
            {"Call Present (6)", "Connect Request (8)", "ATM_CONNECT", "", ""},
            {"Call Present (6)", "release_cmpl", "T303_SECOND_EXP", "", ""},
            {"call clear cont", "Release Indication (12)", "ATM_RELEASE", "", ""},
            {"call clear cont", "NULL", "ATM_RELEASE_CMPL", "", ""},
            {"Incoming Call Proceeding (9)", "call clear", "ATM_REL_ANY", "", ""},
            {"Incoming Call Proceeding (9)", "Connect Request (8)", "ATM_CONNECT", "", ""},
            {"Incoming Call Proceeding (9)", "Release Indication (12)", "T310_EXP", "", ""},
            {"Connect Request (8)", "Active (10)", "ATM_CONNECT_ACK || REROUTE_CALL_ACTIVE", "", ""},
            {"Connect Request (8)", "Release Indication (12)", "T313_EXP", "", ""},
            {"Connect Request (8)", "call clear", "ATM_REL_ANY", "", ""},
            {"Connect Request (8)", "Connect Request (8)", "default", "", ""},
            {"Active (10)", "Release Indication (12)", "AAL_INTRPT && !FAILURE_EVENT", "", ""},
            {"Active (10)", "NULL", "FAILURE_EVENT && !CALLING_SWITCH", "", ""},
            {"Active (10)", "retry_on_failure", "FAILURE_EVENT && CALLING_SWITCH", "", ""},
            {"Active (10)", "call clear", "default", "", ""},
            {"Release Indication (12)", "NULL", "T308_SECOND_EXP || RELREQ_DONE", "", ""},
            {"Release Indication (12)", "Release Indication (12)", "default", "", ""},
            {"call clear", "retry_on_failure", "REROUTE_FAILURE", "", ""},
            {"call clear", "Outgoing Call Proceeding (3)", "REROUTE_CRANKBACK", "", ""},
            {"call clear", "call clear cont", "default", "", ""},
            {"retry_on_failure", "Outgoing Call Proceeding (3)", "default", "", ""},
        };
        d.state_vars = {
            "AtmT_ATM_State* atm_state_ptr", "AtmT_Call_Desc* call_dsptr", "int my_pro_id",
            "char pid_string [128]", "Objid my_id", "AtmT_Dr_Route_Info* route_info_ptr",
            "Objid layer_module_id", "Objid tlx_module_id", "int to_layer_stream_index",
            "AtmT_Trace_Info tr_info", "Boolean debug_mode", "Boolean release_to_src",
            "Boolean release_to_dest", "Boolean send_or_resend_release", "int route_index",
            "int cause_value", "Evhandle T303_evhandle", "Evhandle T308_evhandle",
            "Evhandle T310_evhandle", "Evhandle T313_evhandle", "int T303_count", "int T308_count",
            "char call_ref_trace_str [25]", "AtmT_Connection_Handle* conn_handle_ptr",
            "Objid node_id", "char node_name [OMSC_HNAME_MAX_LEN]", "Objid pnni_module_objid",
            "int pnni_metric", "char pvp_call_ref_trace_str [25]", "int dyn_rte_protocol",
            "List* pref_route_list_ptr", "int my_atm_addr", "PnniT_Crankback_IE* crankback_ie",
            "Boolean dtl_source_flag", "PnniT_DTL* copy_dtl_ptr", "AtmT_Node_Id* atm_node_id_ptr",
            "List* copy_route_lptr", "List* restore_link_ig_lptr", "char* egress_port_name",
            "int egress_vpi", "int egress_vci", "AtmT_Peer_Group_Id* atm_pg_id_ptr",
            "Objid source_node_objid", "AtmT_Node_Id* calling_party_node_id",
            "AtmT_Node_Id* called_party_node_id", "List* copy_record_rte_ptr",
            "Boolean reroute_on_failure", "int num_spvc_reroute_attempts",
            "int spvc_reroute_attempts", "OmsT_Dist_Handle spvc_reroute_timer_dsptr",
            "Boolean pvp_used_for_call_flag", "Boolean pvp_setup_flag", "Boolean svcc_connection",
            "int crankback_attempts", "Boolean reroute_on_crankback",
        };
        d.temp_vars = {
            "int call_ref", "int call_retry_count", "int other_call_ref", "int dest_addr",
            "Compcode status", "char disp_string [128]", "Packet* atm_signal_pkptr", "int nsap",
            "int dest_minor_port", "int calling_party_address", "int src_minor_port",
            "int message_type", "int port_value", "int vci_value", "int vpi_value",
            "Objid node_objid", "Boolean from_source_direction", "int intrpt_type",
            "int intrpt_code", "Boolean use_vpi_vci_values", "Boolean route_available_flag",
            "Boolean call_revisit", "Boolean vc_available_flag",
            "Boolean max_node_call_count_reached", "int qos_class", "int AAL_type",
            "char* port_num_str", "double spvc_reroute_timer", "AtmT_VC_Desc* vc_ptr",
            "AtmT_Port_Desc* port_desc_ptr", "AtmT_Port_Desc* pdesc_ptr", "AtmT_VP_Desc* vp_ptr",
            "AmsT_Traf_Contract* traf_contract_ptr", "AtmT_Conn_Type conn_type",
            "Boolean rev_dir_flag", "AtmT_Call_Desc* call_desc_ptr",
            "AtmT_AAL_Params* aal_params_struct_ptr", "AmsT_QoS_Parms* qos_parms_ptr",
            "AmsT_Traf_Parms traf_parms", "List* route_list_ptr", "List* record_route_lptr",
            "AtmT_Record_Route* temp_route_info_ptr", "char* output_link_name",
            "char *temp_str, *node_name_str", "Boolean terminate_process_flag",
            "Objid dest_mod_id", "PnniT_DTL* dtl_stack_ptr",
            "PnniT_End_Stn_Info* end_station_addr_map_ptr", "AtmT_Failure_Info* failure_info",
            "int* failed_port_ptr", "Ici* if_iciptr", "int primitive", "int next_node_atm_addr",
            "int outgoing_port_id", "Boolean pref_node_flag", "Compcode route_found",
            "Boolean pnni_reroute", "char crankback_msg [50]",
        };
        // The .pr.m's interrupt settings and declared defaults (ref_prm_defaults.inc).
        from_prm(d, prm::index_of("ams_atm_call_net_v3"));
        d.doc = "The reference's own intermediate-switch call process, from atm/ams_atm_call_net_v3.pr.c: routes and admits one call through a switch, child of ams_atm_signaling.";
        return d;
    }();
    return def;
}

// atm/ams_atm_call_dst_v3: the called side of one SVC, a child ams_atm_signaling creates per call
// it terminates.
const FsmDef& ams_atm_call_dst_v3_table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = "ams_atm_call_dst_v3";
        d.initial = "INIT";
        d.states = {
            {"INIT", true, "e0", "", ""},
            {"Call Present (6)", false, "e1", "x1", ""},
            {"Release Indication (12)", true, "e2", "", ""},
            {"Connect Request (8)", false, "e3", "x3", ""},
            {"Release Request (11)", false, "e4", "x4", ""},
            {"Active (10)", false, "e5", "x5", ""},
            {"NULL", false, "e6", "x6", ""},
            {"call rejected", true, "e7", "", ""},
            {"Call Init", true, "e8", "", ""},
        };
        d.transitions = {
            {"INIT", "Call Init", "(ATM_CELL)", "", ""},
            {"Call Present (6)", "Release Indication (12)", "ATM_RELEASE", "", ""},
            {"Call Present (6)", "Connect Request (8)", "AAL_ACCEPTED", "", ""},
            {"Call Present (6)", "call rejected", "AAL_REJECTED", "", ""},
            {"Release Indication (12)", "NULL", "default", "", ""},
            {"Connect Request (8)", "Release Request (11)", "T313_EXP", "", ""},
            {"Connect Request (8)", "Active (10)", "ATM_CONNECT_ACK", "", ""},
            {"Connect Request (8)", "Release Indication (12)", "ATM_REL_ANY", "", ""},
            {"Release Request (11)", "NULL", "T308_SECOND_EXP || ATM_REL_ANY", "", ""},
            {"Release Request (11)", "Release Request (11)", "T308_FIRST_EXP || ATM_CONNECT_ACK", "", ""},
            {"Active (10)", "Release Request (11)", "ATM_RELEASE_REQ", "", ""},
            {"Active (10)", "Release Indication (12)", "ATM_REL_ANY || AA_RELEASE_IND || FAILURE_EVENT", "", ""},
            {"call rejected", "NULL", "default", "", ""},
            {"Call Init", "Call Present (6)", "(VC_AVAIL) || (VP_SETUP)", "", ""},
            {"Call Init", "call rejected", "!VC_AVAIL", "", ""},
        };
        d.state_vars = {
            "AtmT_ATM_State* atm_state_ptr", "AtmT_Call_Desc* call_dsptr", "int my_pro_id",
            "Prohandle my_prohandle", "char pid_string [128]", "Objid my_id",
            "AtmT_Dr_Route_Info* route_info_ptr", "Objid layer_module_id", "Objid tlx_module_id",
            "int to_layer_stream_index", "AtmT_Trace_Info tr_info", "Boolean debug_mode",
            "int cause_value", "Boolean use_vpi_vci_values", "Evhandle T308_evhandle",
            "Evhandle T313_evhandle", "int T308_count", "char call_ref_trace_str [25]",
            "AtmT_Connection_Handle* conn_handle_ptr",
            "AtmT_Connection_Handle atm_connection_handle", "AmsT_Neighbor_Data* nbr_data_ptr",
            "Objid node_id", "char node_name [OMSC_HNAME_MAX_LEN]", "List* route_list_ptr",
            "double start_time", "char qos_category [5][20]", "char pvp_call_ref_trace_str [25]",
            "AmsT_Rte_Protocol dyn_rte_protocol", "Objid pnni_module_objid", "int pnni_metric",
            "List* record_route_lptr",
        };
        d.temp_vars = {
            "int call_ref", "int call_retry_count", "int dest_addr", "int dest_SAP",
            "int local_minor_port", "int calling_party_address", "int remote_minor_port",
            "char disp_string [128]", "Packet* atm_signal_pkptr", "int message_type",
            "int port_value", "int vci_value", "int vpi_value", "AtmT_Conn_Type conn_type",
            "Ici* aal_handle_ptr", "Ici* vc_handle_ptr", "Ici* if_iciptr", "AtmT_VC_Desc* vc_ptr",
            "int intrpt_type", "int intrpt_code", "Boolean vc_available_flag", "Compcode status",
            "int qos_class", "int AAL_type", "Ici* aal_parms_iciptr",
            "AtmT_AAL_Params* aal_params_struct_ptr", "int primitive",
            "AmsT_Traf_Contract* traf_contract_ptr", "Boolean rev_dir_flag", "int other_call_ref",
            "AmsT_QoS_Parms* qos_parms_ptr", "Boolean max_node_call_count_reached",
            "Boolean pvp_setup_flag", "char* temp_str", "char* input_port_name",
            "AtmT_Node_Id* calling_party_node_id", "AtmT_Node_Id* called_party_node_id",
            "char* egress_port_name", "int egress_vpi", "int egress_vci", "Objid src_node_objid",
            "AtmT_Record_Route* temp_route_info_ptr",
        };
        // The .pr.m's interrupt settings and declared defaults (ref_prm_defaults.inc).
        from_prm(d, prm::index_of("ams_atm_call_dst_v3"));
        d.doc = "The reference's own called-side call process, from atm/ams_atm_call_dst_v3.pr.c: answers one incoming call, child of ams_atm_signaling.";
        return d;
    }();
    return def;
}

// utilities/oms/oms_atm_spvx_conf, generated by op_mko: the root process of the ATM_SPVx_Config
// utility node. At begsim it registers itself in the process registry as "oms_atm_spvx_conf" (the
// name call control looks for, ams_atm_call_control.pr.c:1419-1421) and creates and invokes its
// parser atm_spvx_conf with no argument memory, which tells the parser it runs in the config node.
const FsmDef& oms_atm_spvx_conf_table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = "oms_atm_spvx_conf";
        d.initial = "init";
        d.states = {
            {"init", false, "e0", "x0", ""},
        };
        d.temp_vars = {
            "OmsT_Pr_Handle my_atm_proc_reg_handle", "Objid my_node_id", "Objid my_id", "char proc_model_name[64]",
            "Prohandle atm_spvx_conf_prohandle",
        };
        // The .pr.m's interrupt settings and declared defaults (ref_prm_defaults.inc). Among them
        // `SPVX Configuration File` and `PVX Configuration File`, "NOT_USED": the parser reads
        // each into a 128-byte stack buffer (atm_spvx_conf.pr.c:944, :3250) and compares it with
        // "NOT_USED" before it reads a file, so declaring them is what keeps that buffer written
        // on every path through this node (finding K166).
        from_prm(d, prm::index_of("oms_atm_spvx_conf"));
        d.doc = "The reference's own ATM_SPVx_Config root, from utilities/oms/oms_atm_spvx_conf.pr.m as op_mko generates it: registers the node and starts atm_spvx_conf.";
        return d;
    }();
    return def;
}

// atm/atm_spvx_conf: the parser of the network's ATM virtual-circuit configuration. Created with
// nil argument memory by the config node's root (above), it also reads the node's jitter,
// sequencing mode and reports (:5907-5936); created by call control when the network has
// connection demands and no config node (ams_atm_call_control.pr.c:1385-1450), it parses the
// demands only. Seven time-0 stages let every AAL client initialise before it parses the demands
// (SPVX_Conf) and wakes each source with a remote interrupt at its start time.
const FsmDef& atm_spvx_conf_table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = "atm_spvx_conf";
        d.initial = "Init";
        d.states = {
            {"Init", false, "e0", "x0", ""},
            {"Wait1", false, "e1", "x1", ""},
            {"Wait2", false, "e2", "x2", ""},
            {"Wait3", false, "e3", "x3", ""},
            {"Wait4", false, "e4", "x4", ""},
            {"Wait5", false, "e5", "x5", ""},
            {"Wait6", false, "e6", "x6", ""},
            {"SPVX_Conf", true, "e7", "", ""},
            {"PVx_Conf", false, "e8", "x8", ""},
            {"list_cleanup", false, "e9", "x9", ""},
        };
        d.transitions = {
            {"Init", "Wait1", "default", "", "tr_2"},
            {"Wait1", "Wait2", "default", "", "tr_3"},
            {"Wait2", "Wait3", "default", "", "tr_13"},
            {"Wait3", "Wait4", "default", "", "tr_14"},
            {"Wait4", "Wait5", "default", "", "tr_17"},
            {"Wait5", "Wait6", "default", "", "tr_18"},
            {"Wait6", "SPVX_Conf", "default", "", "tr_19"},
            {"SPVX_Conf", "PVx_Conf", "default", "", "tr_15"},
            {"PVx_Conf", "list_cleanup", "default", "", "tr_16"},
        };
        d.state_vars = {
            "double pvx_conf_start_time", "NatoT_Table_Handle global_ip_table_handle", "Objid my_id",
            "int spvx_order_bandwidth", "int spvx_order_pvx", "int spvx_qos_rank[5]", "int number_of_qos_rank",
            "int spvx_preference_rank[4]", "int number_of_spvx_rank", "Boolean spvx_demand_log_printed",
            "List* node_lptr", "double spvx_start_time_jitter", "double spvx_start_time_spread",
            "Boolean spvx_jitter_flag", "Boolean spvx_demand_sequencing_output", "Objid my_node_id",
            "Boolean is_extra_parsing_required", "double max_spvx_start_time", "Boolean parsed_demands",
        };
        d.temp_vars = {
            "int intrpt_type", "Objid jitter_objid", "Objid jitter_child_objid", "Objid spvx_demand_seq_objid",
            "Objid spvx_demand_seq_child_objid", "int spvx_setup_mode",
        };
        from_prm(d, prm::index_of("atm_spvx_conf"));
        d.doc = "The reference's own SPVC parser, from atm/atm_spvx_conf.pr.c: reads the network's ATM SPVx demands and wakes each source's call control at its start time.";
        return d;
    }();
    return def;
}

// atm/ams_basetraf: the ATM half of background traffic. Call control spawns it for a node with a
// demand of either kind attached (ams_atm_call_control.pr.c:368-415); it creates
// oms_basetraf_src, which builds the node's traffic agenda from the demands' background traffic,
// and sends the tracer packets that agenda asks for over a matching connection.
const FsmDef& ams_basetraf_table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = "ams_basetraf";
        d.initial = "init";
        d.states = {
            {"init", true, "e0", "", ""},
            {"wait", false, "e1", "x1", ""},
            {"send_packet", true, "e2", "", ""},
            {"rec_delay_stats", true, "e3", "", ""},
            {"wait_for_addr", false, "e4", "x4", ""},
            {"release_ind", true, "e5", "", ""},
        };
        d.transitions = {
            {"init", "wait_for_addr", "default", "", "tr_15"},
            {"wait", "send_packet", "INVOKED_BY_CHILD", "", "tr_2"},
            {"wait", "rec_delay_stats", "PACKET_FROM_PARENT", "", "tr_13"},
            {"wait", "release_ind", "RELEASE_IND", "", "tr_19"},
            {"send_packet", "wait", "default", "", "tr_11"},
            {"rec_delay_stats", "wait", "default", "", "tr_8"},
            {"wait_for_addr", "wait", "GOT_ATM_ADDRESS", "", "tr_16"},
            {"wait_for_addr", "wait_for_addr", "default", "", "tr_17"},
            {"release_ind", "wait", "default", "", "tr_21"},
        };
        d.state_vars = {
            "AmsT_Basetraf_CC_Ptc_Mem* cc_ptc_mem_ptr", "AmsT_Basetraf_Oms_Ptc_Mem * oms_ptc_mem_ptr",
            "Prohandle my_prohandle", "int parent_proid", "int oms_basetraf_proid",
            "Stathandle local_tracer_in_ete_hndl", "Stathandle globl_atm_tracer_ete_delay_hndl",
            "List * pvx_conn_handle_lptr", "Objid my_objid", "Objid my_node_objid", "int my_atm_address",
            "AtmT_Connection_Handle* conn_handle_array", "char pid_string [64]",
        };
        d.temp_vars = {
            "Packet* pk_ptr", "int conn_index", "OmsT_Protocol oms_basetraf_protocol", "int invocation_mode",
            "Prohandle invoker_prohandle", "int dest_atm_addr", "int list_index",
            "AtmT_Connection_Handle pvx_conn_handle", "AtmT_Conn_Type pvx_conn_type", "Ici* if_iciptr",
            "AtmT_Conn_Status conn_status", "int my_aal_type", "int my_qos_class", "Objid my_vc_objid",
            "AtmT_Conversation_Info* atm_conv_info_ptr = OPC_NIL", "AtmT_Connection_Handle atm_conn_handle",
            "char trace_str [512]", "char trace_str2 [512]", "char src_hname [OMSC_HNAME_MAX_LEN]",
            "char dest_hname [OMSC_HNAME_MAX_LEN]", "Objid src_objid", "Objid dest_objid",
            "Objid src_node_objid", "int atm_address",
        };
        from_prm(d, prm::index_of("ams_basetraf"));
        d.doc = "The reference's own ATM background-traffic child of call control, from atm/ams_basetraf.pr.c.";
        return d;
    }();
    return def;
}

// utilities/oms/oms_basetraf_src: the protocol-independent half of background traffic, child of
// ams_basetraf here (and of IP, Frame Relay and Fibre Channel models elsewhere). It registers,
// builds the node's agenda of demands with background traffic, and stops when there are none.
const FsmDef& oms_basetraf_src_table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = "oms_basetraf_src";
        d.initial = "register";
        d.states = {
            {"register", false, "e0", "x0", ""},
            {"build", true, "e1", "", ""},
            {"generate", false, "e2", "x2", ""},
            {"stop", false, "e3", "x3", ""},
        };
        d.transitions = {
            {"register", "stop", "NO_ADDRESS", "", "tr_28"},
            {"register", "build", "default", "", "tr_0"},
            {"build", "stop", "AGENDA_EMPTY", "", "tr_9"},
            {"build", "generate", "default", "", "tr_30"},
            {"generate", "generate", "default", "", "tr_45"},
        };
        d.state_vars = {
            "InetT_Address my_ip_addr", "Objid my_id", "int my_process_id", "Prohandle my_process_handle",
            "Prohandle parent_prohandle", "OmsT_Basetraf_Agenda traffic_agenda", "Ici** to_ip_ici_array",
            "Compcode address_compcode", "OmsT_Destination_Status* destination_array",
            "Stathandle ete_delay_stathndl", "IpT_Ptc_Memory* ip_ptc_mem_ptr", "OmsT_Protocol my_protocol",
            "void* my_addr_ptr", "char trace_name [20]", "AmsT_Basetraf_Oms_Ptc_Mem* atm_ptc_mem_ptr",
            "int my_atm_addr", "double* generation_index_ptr", "FcT_Basetraf_Ptc_Mem* fc_ptc_mem_ptr",
            "FcT_Port_Address my_fc_addr", "IpT_Rte_Module_Data* iprmd_ptr",
        };
        from_prm(d, prm::index_of("oms_basetraf_src"));
        d.doc = "The reference's own background-traffic source, from utilities/oms/oms_basetraf_src.pr.c, as ams_basetraf's child.";
        return d;
    }();
    return def;
}

// A model's compound attributes, with the default rows its .pr.m declares, on a module that does
// not already carry them (ref_prm_defaults.inc).
template <std::size_t K>
process::KpStatus declare_from_prm(process::Network& net, process::ObjId module) {
    return prm::declare_compounds_at(net, module, K);
}

// The layer's compound defaults. Until finding K72 closed, a layer created before its switch was
// refused here by name under the old default order, in which the layer's reschedules for the
// current instant (ref/src/ams_atm_layer_v3.pr.c:330-372) ran before the switch ever did.
process::KpStatus declare_atm_layer(process::Network& net, process::ObjId module) {
    return declare_from_prm<prm::index_of("ams_atm_layer_v3")>(net, module);
}

#define NETLAB_REF_MODEL(ident, name)                                                           \
    const RefModel ident{#name,           &name##_table(),        &name,            &_op_##name##_init, \
                         &_op_##name##_alloc, &_op_##name##_terminate, &_op_##name##_diag, &_op_##name##_svar, \
                         keeps_network_wide_state(#name)}
NETLAB_REF_MODEL(kAmsAalDispV3, ams_aal_disp_v3);
NETLAB_REF_MODEL(kAmsAtmCallControl, ams_atm_call_control);
NETLAB_REF_MODEL(kAmsAtmSignaling, ams_atm_signaling);
NETLAB_REF_MODEL(kAmsAtmRte, ams_atm_rte);
NETLAB_REF_MODEL(kAmsIpifV4, ams_ipif_v4);
NETLAB_REF_MODEL(kAmsTrafGenV3, ams_traf_gen_v3);
NETLAB_REF_MODEL(kAmsTrafSinkV3, ams_traf_sink_v3);
NETLAB_REF_MODEL(kAmsAtmDrV3, ams_atm_dr_v3);
NETLAB_REF_MODEL(kAmsAal5ConnV3, ams_aal5_conn_v3);
NETLAB_REF_MODEL(kAmsAalSscop, ams_aal_sscop);
NETLAB_REF_MODEL(kAmsAtmCallSrcV3, ams_atm_call_src_v3);
NETLAB_REF_MODEL(kAmsAtmCallNetV3, ams_atm_call_net_v3);
NETLAB_REF_MODEL(kAmsAtmCallDstV3, ams_atm_call_dst_v3);
NETLAB_REF_MODEL(kOmsAtmSpvxConf, oms_atm_spvx_conf);
NETLAB_REF_MODEL(kAtmSpvxConf, atm_spvx_conf);
NETLAB_REF_MODEL(kAmsBasetraf, ams_basetraf);
NETLAB_REF_MODEL(kOmsBasetrafSrc, oms_basetraf_src);
#undef NETLAB_REF_MODEL

}  // namespace

process::KpStatus register_atm_device_models(process::ProcessModelRegistry& reg) {
    // The cross-model half of finding K50 (src/ref_shared_state.cpp); idempotent.
    if (auto r = shared_state_register(reg); !r) return r;
    process::KpStatus first_failure{};
    for (const RefModel* m : {&kAmsAalDispV3, &kAmsAtmCallControl, &kAmsAtmSignaling, &kAmsAtmRte, &kAmsIpifV4,
                              &kAmsTrafGenV3, &kAmsTrafSinkV3, &kAmsAtmDrV3, &kAmsAal5ConnV3, &kAmsAalSscop,
                              &kAmsAtmCallSrcV3, &kAmsAtmCallNetV3, &kAmsAtmCallDstV3, &kOmsAtmSpvxConf,
                              &kAtmSpvxConf, &kAmsBasetraf, &kOmsBasetrafSrc}) {
        auto r = reg.add(m->name, [m] { return std::unique_ptr<process::Process>(std::make_unique<RefProcess>(*m)); });
        if (!r && first_failure) first_failure = r;
        if (m->network_wide_state) reg.confine_to_one_partition(m->name);  // finding K50
    }
    // ams_ipif_v4 reads the reference's IP module data of its node through IP's process record
    // (ref/src/ams_ipif_v4.pr.c:4349) and dereferences it unchecked (:4370), so its node is a
    // client of the IP support layer's bridge (src/ip_rte_bridge.cpp), which builds that module
    // data, as igrp's and rrp_mgr's are.
    ip_bridge_client(kAmsIpifV4.name);
    if (auto b = ip_bridge_register(reg); !b && first_failure) first_failure = b;
    // The compound attributes each model reads, declared with their .pr.m defaults where the
    // module does not carry them: the layer's `ATM Parameters` (ams_atm_layer_v3.pr.c:254), the
    // router's `ATM Routing Parameters`, which its distance-vector child reads, IP
    // over ATM's `ATM IP Parameters` (ams_ipif_v4.pr.c:573) and the generator's `ATM Application
    // Parameters` (ams_traf_gen_v3.pr.c:1783), and the config node's `SPVX Demand Sequencing`,
    // `SPVX Start Time Jitter` and `ATM VC Reports` (atm_spvx_conf.pr.c:5913-5936, :774).
    struct Declarer {
        const char* model;
        process::KpStatus (*fn)(process::Network&, process::ObjId);
    };
    static constexpr Declarer kDeclarers[] = {
        {"ams_atm_layer_v3", &declare_atm_layer},
        {"ams_atm_rte", &declare_from_prm<prm::index_of("ams_atm_rte")>},
        {"ams_ipif_v4", &declare_from_prm<prm::index_of("ams_ipif_v4")>},
        {"ams_traf_gen_v3", &declare_from_prm<prm::index_of("ams_traf_gen_v3")>},
        {"oms_atm_spvx_conf", &declare_from_prm<prm::index_of("oms_atm_spvx_conf")>},
    };
    for (const Declarer& dc : kDeclarers)
        if (auto r = reg.add_declarer(dc.model, dc.fn); !r && first_failure) first_failure = r;
    return first_failure;
}

}  // namespace netlab::refport
