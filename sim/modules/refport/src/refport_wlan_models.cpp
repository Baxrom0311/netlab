// refport_wlan_models.cpp -- the netlab tables of the reference's wireless LAN MAC: the dispatcher
// `wlan_dispatch` that every WLAN device of the library names, and the two MACs it creates by name,
// `wlan_mac` (DCF and PCF) and `wlan_mac_hcf` (802.11e), which share wlan_support.ex.c.
//
// PROVENANCE: ours, but READ OFF the reference, exactly as refport_models.cpp is: every state,
// forced flag, transition and evaluation order was extracted from the generated file's FSM_*
// macros by sim/tools/opnet/pr_fsm_table.py; the state and temporary variables from the generated
// state structure and temporary block; the statistics from the op_stat_reg calls; every attribute
// default and interrupt setting from wireless_lan/wlan_dispatch.pr.m (ref_prm_defaults.inc, which
// sim/tools/opnet/prm_attrs.py generates). Each ref/src file is what the reference's own op_mko
// wrote from a .pr.m the installation ships without a .pr.c; its header names the manifest row.
//
// THE NAME RULE. wlan_dispatch.pr.c:157-158 creates its child BY NAME, "wlan_mac_hcf" or
// "wlan_mac", and this product's own wireless module already publishes a `wlan_mac`
// (wireless/src/mac.cpp). The reference's is registered as `ref:wlan_mac`, and op_pro_create in
// the C shim -- which only reference code calls -- tries `ref:<name>` before `<name>`, so a
// reference parent gets the reference's child and both MACs can be in one registry
// (sim/docs/refport.md, "Reference names this product also uses"). `wlan_mac_interface`, the
// layer between a WLAN MAC and its source and sink, is the same case and has the same answer.
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

#include "netlab/kernel/event.hpp"

#include "netlab/process/kp.hpp"
#include "netlab/process/module.hpp"
#include "netlab/refport/ref_process.hpp"
#include "ref_prm_defaults.hpp"
#include "ref_wlan_models.hpp"

extern "C" {
// The entry points ref/src/wlan_dispatch.pr.c defines.
void wlan_dispatch(void);
::VosT_Poolmem_Class_Desc* _op_wlan_dispatch_init(int* init_block_ptr);
void* _op_wlan_dispatch_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_wlan_dispatch_terminate(void);
void _op_wlan_dispatch_diag(void);
void _op_wlan_dispatch_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);
// The entry points ref/src/wlan_mac.pr.c defines.
void wlan_mac(void);
::VosT_Poolmem_Class_Desc* _op_wlan_mac_init(int* init_block_ptr);
void* _op_wlan_mac_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_wlan_mac_terminate(void);
void _op_wlan_mac_diag(void);
void _op_wlan_mac_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);
// The entry points ref/src/wlan_mac_hcf.pr.c defines.
void wlan_mac_hcf(void);
::VosT_Poolmem_Class_Desc* _op_wlan_mac_hcf_init(int* init_block_ptr);
void* _op_wlan_mac_hcf_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_wlan_mac_hcf_terminate(void);
void _op_wlan_mac_hcf_diag(void);
void _op_wlan_mac_hcf_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);
// The entry points ref/src/wlan_mac_interface.pr.c defines.
void wlan_mac_interface(void);
::VosT_Poolmem_Class_Desc* _op_wlan_mac_interface_init(int* init_block_ptr);
void* _op_wlan_mac_interface_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_wlan_mac_interface_terminate(void);
void _op_wlan_mac_interface_diag(void);
void _op_wlan_mac_interface_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);
}  // extern "C"

namespace netlab::refport {
namespace {

using process::FsmDef;
using process::StatDef;
using process::StatScope;

// The .pr.m's interrupt settings: all three set `begsim intrpt` (the sixteen bytes after the
// attribute's name end `0000000a 00000001`) and leave `endsim intrpt` off (`...02 00000000`).
void begsim_only(FsmDef& d) {
    d.intrpts.begsim = true;
    d.intrpts.endsim = false;
}

consteval bool keeps_network_wide_state(std::string_view model) {
#define NETLAB_REF_MODEL_STATE(name, objects) \
    if (model == name) return (objects) > 0;
#include "ref_network_wide_models.inc"
#undef NETLAB_REF_MODEL_STATE
    throw "this model has no row in ref_network_wide_models.inc: run ref_state_audit.py --write";
}

// wireless_lan/wlan_dispatch: the process of every WLAN MAC module of the library. Its one state
// `spawn` (unforced, no transition: ref/src/wlan_dispatch.pr.c, FSM_TRANSIT_MISSING) reads
// `Wireless LAN Parameters` > `HCF Parameters` > `Status` and creates "wlan_mac_hcf" when it is
// enabled, "wlan_mac" otherwise (:150-158); registers the child for the module's stream, stat and
// remote interrupts and invokes it once. Its header block DEFINES the globals wlan_support.h
// declares (:32-56): the field indices, the AP position list and the BSS identification approach.
const FsmDef& wlan_dispatch_table() {
    static const FsmDef def = [] {
        // Read from ref/src/wlan_dispatch.pr.c by sim/tools/opnet/pr_fsm_table.py.
        FsmDef d;
        d.model = "wlan_dispatch";
        d.initial = "spawn";
        d.states = {
            {"spawn", false, "e0", "x0", ""},
        };
        d.transitions = {
        };
        d.temp_vars = {
            "Objid comp_attr_objid, comp_attr_row_objid",
            "int hcf_support_int",
            "Prohandle mac_prohandle",
        };
        // The .pr.m's interrupt settings and declared defaults (ref_prm_defaults.inc): `Address`
        // and the compound `Wireless LAN Parameters`, declared on the module by the declarer.
        constexpr std::size_t k = prm::index_of("wlan_dispatch");
        d.intrpts.begsim = prm::begsim_at(k);
        d.intrpts.endsim = prm::endsim_at(k);
        d.attributes = prm::attr_defs_at(k);
        // The statistics the MAC children write are declared HERE, on the parent, which is the
        // model the node runs (wireless_lan/wlan_dispatch.pr.m's two statistic lists, read in the
        // file's order; wlan_mac.pr.m declares none). The one dimensioned entry is the global
        // `Network Load (bits/sec)`, 8 dimensions, one per BSS: what Oms_Dim_Stat_Reg asks
        // op_stat_dim_size_get for (oms_dim_stat_support.ex.c:147-150, wlan_mac.pr.c:1416), and
        // without which it registers nothing and the statistic is never written.
        for (const char* n : {"Backoff Slots (slots)", "Control Traffic Rcvd (bits/sec)",
                              "Control Traffic Rcvd (packets/sec)", "Control Traffic Sent (bits/sec)",
                              "Control Traffic Sent (packets/sec)", "Data Traffic Rcvd (bits/sec)",
                              "Data Traffic Rcvd (packets/sec)", "Data Traffic Sent (bits/sec)",
                              "Data Traffic Sent (packets/sec)", "Management Traffic Rcvd (bits/sec)",
                              "Management Traffic Rcvd (packets/sec)", "Management Traffic Sent (bits/sec)",
                              "Management Traffic Sent (packets/sec)", "Delay (sec)", "Queue Size (packets)",
                              "Load (bits/sec)", "Load (packets/sec)", "Media Access Delay (sec)",
                              "Retransmission Attempts (packets)", "Throughput (bits/sec)", "AP Connectivity",
                              "Data Dropped (Buffer Overflow) (bits/sec)", "Data Dropped (Buffer Overflow) (packets/sec)",
                              "Data Dropped (Retry Threshold Exceeded) (bits/sec)",
                              "Data Dropped (Retry Threshold Exceeded) (packets/sec)",
                              "Management Traffic Dropped (bits/sec)", "Management Traffic Dropped (packets/sec)"})
            d.statistics.push_back(StatDef{"Wireless Lan", n, StatScope::Local, 0, ""});
        for (const char* n : {"Delay (sec)", "Load (bits/sec)", "Media Access Delay (sec)", "Throughput (bits/sec)",
                              "Data Dropped (Buffer Overflow) (bits/sec)",
                              "Data Dropped (Retry Threshold Exceeded) (bits/sec)", "Network Load (bits/sec)",
                              "Retransmission Attempts (packets)"})
            d.statistics.push_back(StatDef{"Wireless LAN", n, StatScope::Global,
                                           std::string_view(n) == "Network Load (bits/sec)" ? 8 : 0, ""});
        d.doc = "The reference's own wlan_dispatch, generated from wireless_lan/wlan_dispatch.pr.m by the reference's op_mko.";
        return d;
    }();
    return def;
}

// wireless_lan/wlan_mac: the DCF (and PCF) MAC, a child of wlan_dispatch. Ten states.
const FsmDef& wlan_mac_table() {
    static const FsmDef def = [] {
        // Read from ref/src/wlan_mac.pr.c by sim/tools/opnet/pr_fsm_table.py.
        FsmDef d;
        d.model = "wlan_mac";
        d.initial = "INIT";
        d.states = {
            {"INIT", false, "e0", "x0", ""},
            {"IDLE", false, "e1", "x1", ""},
            {"DEFER", false, "e2", "x2", ""},
            {"BKOFF_NEEDED", true, "e3", "", ""},
            {"TRANSMIT", false, "e4", "x4", ""},
            {"BACKOFF", false, "e5", "x5", ""},
            {"FRM_END", true, "e6", "", ""},
            {"WAIT_FOR_RESPONSE", false, "e7", "x7", ""},
            {"BSS_INIT", false, "e8", "x8", ""},
            {"SCAN", false, "e9", "x9", ""},
        };
        d.transitions = {
            {"INIT", "BSS_INIT", "default", "", ""},  // default
            {"IDLE", "DEFER", "c1_0", "", ""},  // READY_TO_TRANSMIT && !wlan_flags->immediate_xmt
            {"IDLE", "TRANSMIT", "c1_1", "", ""},  // READY_TO_TRANSMIT && wlan_flags->immediate_xmt
            {"IDLE", "SCAN", "c1_2", "", ""},  // AP_DISCONNECTED
            {"IDLE", "IDLE", "default", "", ""},  // default
            {"DEFER", "BKOFF_NEEDED", "c2_0", "", ""},  // DEFERENCE_OFF
            {"DEFER", "IDLE", "c2_1", "", ""},  // IDLE_AFTER_CFP
            {"DEFER", "DEFER", "default", "", ""},  // default
            {"BKOFF_NEEDED", "TRANSMIT", "c3_0", "", ""},  // TRANSMIT_FRAME
            {"BKOFF_NEEDED", "BACKOFF", "c3_1", "", ""},  // PERFORM_BACKOFF
            {"TRANSMIT", "FRM_END", "c4_0", "", ""},  // TRANSMISSION_COMPLETE
            {"TRANSMIT", "TRANSMIT", "default", "", ""},  // default
            {"BACKOFF", "TRANSMIT", "c5_0", "", ""},  // PERFORM_TRANSMIT
            {"BACKOFF", "DEFER", "c5_1", "", ""},  // BACK_TO_DEFER
            {"BACKOFF", "IDLE", "c5_2", "", ""},  // BACK_TO_IDLE
            {"BACKOFF", "SCAN", "c5_3", "", ""},  // SCAN_AFTER_CW
            {"BACKOFF", "BACKOFF", "default", "", ""},  // default
            {"FRM_END", "IDLE", "c6_0", "", ""},  // FRM_END_TO_IDLE
            {"FRM_END", "WAIT_FOR_RESPONSE", "c6_1", "", ""},  // WAIT_FOR_FRAME
            {"FRM_END", "DEFER", "c6_2", "", ""},  // FRM_END_TO_DEFER
            {"FRM_END", "SCAN", "c6_3", "", ""},  // FRM_END_TO_SCAN
            {"WAIT_FOR_RESPONSE", "FRM_END", "c7_0", "", ""},  // FRAME_TIMEOUT || FRAME_RCVD
            {"WAIT_FOR_RESPONSE", "WAIT_FOR_RESPONSE", "default", "", ""},  // default
            {"BSS_INIT", "IDLE", "default", "", ""},  // default
            {"SCAN", "IDLE", "c9_0", "", ""},  // AP_CONNECTED && !DATA_FRAME_TO_TX
            {"SCAN", "DEFER", "c9_1", "", ""},  // AP_CONNECTED && DATA_FRAME_TO_TX
            {"SCAN", "SCAN", "default", "", ""},  // default
        };
        d.state_vars = {
            "int intrpt_type",
            "WlanT_Mac_Intrpt_Code intrpt_code",
            "OpT_Int64 my_address",
            "Objid my_objid",
            "Objid my_node_objid",
            "Objid my_subnet_objid",
            "Objid tx_objid",
            "Objid txch_objid",
            "Objid rx_objid",
            "Objid rxch_objid",
            "OmsT_Pr_Handle own_process_record_handle",
            "List* hld_list_ptr",
            "double data_tx_rate",
            "double operational_speed",
            "double control_data_rate",
            "double rcvd_frame_drate",
            "int frag_threshold",
            "int packet_seq_counter",
            "int packet_seq_control",
            "OpT_Int64 dcf_destination_addr",
            "OpT_Int64 dcf_orig_source_addr",
            "int hl_protocol_dcf",
            "OpT_Int64 pcf_destination_addr",
            "OpT_Int64 pcf_orig_source_addr",
            "int hl_protocol_pcf",
            "int packet_frag_number",
            "int pcf_packet_frag_number",
            "Sbhandle fragmentation_buffer_ptr",
            "Sbhandle common_rsmbuf_ptr",
            "Sbhandle mac_client_reassembly_buffer",
            "WlanT_Mac_Frame_Type fresp_to_send",
            "double nav_duration",
            "Evhandle nav_reset_evh",
            "int rts_threshold",
            "Boolean duplicate_entry",
            "WlanT_Mac_Frame_Type expected_frame_type",
            "double backoff_slots",
            "OpT_Int64 remote_sta_addr",
            "Stathandle packet_load_handle",
            "double intrpt_time",
            "Packet* wlan_transmit_frame_copy_ptr",
            "Stathandle backoff_slots_handle",
            "int instrm_from_mac_if",
            "int outstrm_to_mac_if",
            "int num_fragments",
            "OpT_Packet_Size remainder_size",
            "List* defragmentation_list_ptr",
            "WlanT_Mac_Flags* wlan_flags",
            "OmsT_Aa_Address_Handle oms_aa_handle",
            "double current_time",
            "double rcv_idle_time",
            "Pmohandle hld_pmh",
            "int max_backoff",
            "char current_state_name [32]",
            "Stathandle hl_packets_rcvd",
            "Stathandle media_access_delay",
            "Stathandle ete_delay_handle",
            "Stathandle global_ete_delay_handle",
            "Stathandle global_throughput_handle",
            "Stathandle global_load_handle",
            "Stathandle global_buffer_drop_handle",
            "Stathandle global_retx_drop_handle",
            "Stathandle global_mac_delay_handle",
            "Stathandle global_retrans_handle",
            "OmsT_Dim_Stat_Handle global_network_load_handle",
            "Stathandle ctrl_traffic_rcvd_handle_inbits",
            "Stathandle ctrl_traffic_sent_handle_inbits",
            "Stathandle ctrl_traffic_rcvd_handle",
            "Stathandle ctrl_traffic_sent_handle",
            "Stathandle mgmt_traffic_rcvd_handle_inbits",
            "Stathandle mgmt_traffic_sent_handle_inbits",
            "Stathandle mgmt_traffic_rcvd_handle",
            "Stathandle mgmt_traffic_sent_handle",
            "Stathandle data_traffic_rcvd_handle_inbits",
            "Stathandle data_traffic_sent_handle_inbits",
            "Stathandle data_traffic_rcvd_handle",
            "Stathandle data_traffic_sent_handle",
            "double sifs_time",
            "double slot_time",
            "int cw_min",
            "int cw_max",
            "double difs_time",
            "double plcp_overhead_control",
            "double plcp_overhead_data",
            "Stathandle retrans_handle",
            "Stathandle throughput_handle",
            "Stathandle ap_conn_handle",
            "int long_retry_limit",
            "int short_retry_limit",
            "int long_retry_count",
            "int short_retry_count",
            "WlanT_Mac_Frame_Type last_frametx_type",
            "Evhandle deference_evh",
            "Evhandle backoff_elapsed_evh",
            "Evhandle frame_timeout_evh",
            "double eifs_time",
            "int i_strm",
            "Boolean wlan_trace_active",
            "OpT_Packet_Id pkt_in_service",
            "Stathandle bits_load_handle",
            "int ap_flag",
            "Boolean bss_flag",
            "OpT_Int64 ap_mac_address",
            "int hld_max_size",
            "double max_receive_lifetime",
            "int accept_large_packets",
            "WlanT_Phy_Char_Code phy_char_flag",
            "WlanT_Phy_Type phy_type",
            "OpT_Packet_Size total_hlpk_size",
            "int total_hlpk_num",
            "Stathandle buffer_drop_pkts_handle",
            "Stathandle buffer_drop_bits_handle",
            "Stathandle retx_drop_pkts_handle",
            "Stathandle retx_drop_bits_handle",
            "Log_Handle drop_pkt_log_handle",
            "Log_Handle config_log_handle",
            "int drop_pkt_entry_log_flag",
            "double receive_time",
            "Ici* llc_iciptr",
            "double rx_power_threshold",
            "int bss_id",
            "int pcf_retry_count",
            "int poll_fail_count",
            "int max_poll_fails",
            "List* cfpd_list_ptr",
            "int pcf_queue_offset",
            "double beacon_int",
            "double beacon_tx_time",
            "Sbhandle pcf_frag_buffer_ptr",
            "Packet* wlan_pcf_transmit_frame_copy_ptr",
            "int pcf_num_fragments",
            "OpT_Packet_Size pcf_remainder_size",
            "OpT_Int64* polling_list",
            "int poll_list_size",
            "int poll_index",
            "double pifs_time",
            "Evhandle cfp_end_evh",
            "OpT_Packet_Id pcf_pkt_in_service",
            "int pcf_flag",
            "Boolean active_pc",
            "int cfp_prd",
            "int cfp_offset",
            "double cfp_length",
            "OpT_Packet_Size packet_size_dcf",
            "OpT_Packet_Size packet_size_pcf",
            "double receive_time_dcf",
            "double receive_time_pcf",
            "Boolean cfp_ap_medium_control",
            "int pcf_network",
            "int beacon_tx_count",
            "int rem_beacon_tx",
            "int channel_count",
            "int channel_num",
            "double first_chan_min_freq",
            "double channel_bandwidth",
            "double channel_spacing",
            "int eval_bss_id",
            "WlanT_Roam_State_Info* roam_state_ptr",
            "WlanT_Rx_State_Info* rx_state_info_ptr",
            "double ap_connectivity_check_interval",
            "double ap_connectivity_check_time",
            "Evhandle ap_connectivity_check_evhndl",
            "WlanT_AP_Position_Info* conn_ap_pos_info_ptr",
            "WlanT_Bss_Mapping_Info* my_bss_info_ptr",
            "WlanT_Peer_Info* ap_peer_info_ptr",
            "PrgT_Bin_Hash_Table* peer_info_hash_tbl",
            "Boolean debug_mode",
            "PrgT_Mutex* mapping_info_mutex",
        };
        d.temp_vars = {
            "OmsT_Pr_Handle process_record_handle",
            "List* proc_record_handle_list_ptr",
            "int record_handle_list_size",
            "int ap_count",
            "OpT_Int64 sta_addr",
            "int statype",
            "Objid mac_objid",
            "Objid mac_if_module_objid",
            "Objid parent_subnet_objid",
            "char name_str [128]",
            "Objid params_attr_objid",
            "Objid wlan_params_comp_attr_objid",
            "int i_cnt, j_cnt, k_cnt",
            "int addr_index",
            "Prohandle own_prohandle",
            "WlanT_Peer_Info* peer_info_ptr",
            "void* dummy_ptr",
            "double timer_duration",
            "char msg1 [256]",
            "WlanT_Phy_Char_Code sta_phy_char_flag, ap_phy_char_flag",
            "Boolean bad_packet_rcvd = OPC_FALSE",
            "Boolean bad_cts_to_self_rcvd",
            "Boolean pre_rx_status",
            "double pcf_active",
            "OpT_Int64 address",
            "int pcf_enabled_stations",
            "Boolean pcf_enabled_on_AP",
            "double tx_power",
            "double x_pos, y_pos, z_pos",
            "int integer_mac_address = -1",
        };
        d.statistics.push_back(StatDef{"Wireless LAN", "Data Dropped (Buffer Overflow) (bits/sec)", StatScope::Global, 0, ""});
        d.statistics.push_back(StatDef{"Wireless LAN", "Data Dropped (Retry Threshold Exceeded) (bits/sec)", StatScope::Global, 0, ""});
        d.statistics.push_back(StatDef{"Wireless LAN", "Delay (sec)", StatScope::Global, 0, ""});
        d.statistics.push_back(StatDef{"Wireless LAN", "Load (bits/sec)", StatScope::Global, 0, ""});
        d.statistics.push_back(StatDef{"Wireless LAN", "Media Access Delay (sec)", StatScope::Global, 0, ""});
        d.statistics.push_back(StatDef{"Wireless LAN", "Retransmission Attempts (packets)", StatScope::Global, 0, ""});
        d.statistics.push_back(StatDef{"Wireless LAN", "Throughput (bits/sec)", StatScope::Global, 0, ""});
        d.statistics.push_back(StatDef{"Wireless Lan", "AP Connectivity", StatScope::Local, 0, ""});
        d.statistics.push_back(StatDef{"Wireless Lan", "Backoff Slots (slots)", StatScope::Local, 0, ""});
        d.statistics.push_back(StatDef{"Wireless Lan", "Control Traffic Rcvd (bits/sec)", StatScope::Local, 0, ""});
        d.statistics.push_back(StatDef{"Wireless Lan", "Control Traffic Rcvd (packets/sec)", StatScope::Local, 0, ""});
        d.statistics.push_back(StatDef{"Wireless Lan", "Control Traffic Sent (bits/sec)", StatScope::Local, 0, ""});
        d.statistics.push_back(StatDef{"Wireless Lan", "Control Traffic Sent (packets/sec)", StatScope::Local, 0, ""});
        d.statistics.push_back(StatDef{"Wireless Lan", "Data Dropped (Buffer Overflow) (bits/sec)", StatScope::Local, 0, ""});
        d.statistics.push_back(StatDef{"Wireless Lan", "Data Dropped (Buffer Overflow) (packets/sec)", StatScope::Local, 0, ""});
        d.statistics.push_back(StatDef{"Wireless Lan", "Data Dropped (Retry Threshold Exceeded) (bits/sec)", StatScope::Local, 0, ""});
        d.statistics.push_back(StatDef{"Wireless Lan", "Data Dropped (Retry Threshold Exceeded) (packets/sec)", StatScope::Local, 0, ""});
        d.statistics.push_back(StatDef{"Wireless Lan", "Data Traffic Rcvd (bits/sec)", StatScope::Local, 0, ""});
        d.statistics.push_back(StatDef{"Wireless Lan", "Data Traffic Rcvd (packets/sec)", StatScope::Local, 0, ""});
        d.statistics.push_back(StatDef{"Wireless Lan", "Data Traffic Sent (bits/sec)", StatScope::Local, 0, ""});
        d.statistics.push_back(StatDef{"Wireless Lan", "Data Traffic Sent (packets/sec)", StatScope::Local, 0, ""});
        d.statistics.push_back(StatDef{"Wireless Lan", "Delay (sec)", StatScope::Local, 0, ""});
        d.statistics.push_back(StatDef{"Wireless Lan", "Load (bits/sec)", StatScope::Local, 0, ""});
        d.statistics.push_back(StatDef{"Wireless Lan", "Load (packets/sec)", StatScope::Local, 0, ""});
        d.statistics.push_back(StatDef{"Wireless Lan", "Management Traffic Rcvd (bits/sec)", StatScope::Local, 0, ""});
        d.statistics.push_back(StatDef{"Wireless Lan", "Management Traffic Rcvd (packets/sec)", StatScope::Local, 0, ""});
        d.statistics.push_back(StatDef{"Wireless Lan", "Management Traffic Sent (bits/sec)", StatScope::Local, 0, ""});
        d.statistics.push_back(StatDef{"Wireless Lan", "Management Traffic Sent (packets/sec)", StatScope::Local, 0, ""});
        d.statistics.push_back(StatDef{"Wireless Lan", "Media Access Delay (sec)", StatScope::Local, 0, ""});
        d.statistics.push_back(StatDef{"Wireless Lan", "Queue Size (packets)", StatScope::Local, 0, ""});
        d.statistics.push_back(StatDef{"Wireless Lan", "Retransmission Attempts (packets)", StatScope::Local, 0, ""});
        d.statistics.push_back(StatDef{"Wireless Lan", "Throughput (bits/sec)", StatScope::Local, 0, ""});
        begsim_only(d);
        d.doc = "The reference's own wlan_mac, generated from wireless_lan/wlan_mac.pr.m by the reference's op_mko.";
        return d;
    }();
    return def;
}

// wireless_lan/wlan_mac_hcf: the 802.11e HCF (EDCA) MAC, a child of wlan_dispatch. Ten states.
const FsmDef& wlan_mac_hcf_table() {
    static const FsmDef def = [] {
        // Read from ref/src/wlan_mac_hcf.pr.c by sim/tools/opnet/pr_fsm_table.py.
        FsmDef d;
        d.model = "wlan_mac_hcf";
        d.initial = "INIT";
        d.states = {
            {"INIT", false, "e0", "x0", ""},
            {"IDLE", false, "e1", "x1", ""},
            {"TRANSMIT", false, "e2", "x2", ""},
            {"FRAME END", true, "e3", "", ""},
            {"WAIT FOR RESPONSE", false, "e4", "x4", ""},
            {"BSS INIT", false, "e5", "x5", ""},
            {"SCAN", false, "e6", "x6", ""},
            {"SIFS", false, "e7", "x7", ""},
            {"MEDIUM BUSY", false, "e8", "x8", ""},
            {"IFS and BACKOFF", false, "e9", "x9", ""},
        };
        d.transitions = {
            {"INIT", "BSS INIT", "default", "", ""},  // default
            {"IDLE", "TRANSMIT", "c1_0", "", ""},  // IMMEDIATE_XMT
            {"IDLE", "SIFS", "c1_1", "", ""},  // RESPONSE_TO_SEND
            {"IDLE", "MEDIUM BUSY", "c1_2", "", ""},  // HL_FRAME_TO_SEND && !MEDIUM_IS_IDLE
            {"IDLE", "IFS and BACKOFF", "c1_3", "", ""},  // DEFER
            {"IDLE", "SCAN", "c1_4", "", ""},  // AP_DISCONNECTED
            {"IDLE", "IDLE", "default", "", ""},  // default
            {"TRANSMIT", "FRAME END", "c2_0", "", ""},  // TX_COMPLETE && !RESPONSE_EXPECTED
            {"TRANSMIT", "WAIT FOR RESPONSE", "c2_1", "", ""},  // TX_COMPLETE && RESPONSE_EXPECTED
            {"TRANSMIT", "TRANSMIT", "default", "", ""},  // default
            {"FRAME END", "IDLE", "c3_0", "", ""},  // FRM_END_TO_IDLE
            {"FRAME END", "SIFS", "c3_1", "", ""},  // RESPONSE_TO_SEND
            {"FRAME END", "IFS and BACKOFF", "c3_2", "", ""},  // HL_FRAME_TO_SEND && MEDIUM_IS_IDLE && !RESPONSE_TO_SEND
            {"FRAME END", "MEDIUM BUSY", "c3_3", "", ""},  // HL_FRAME_TO_SEND && !MEDIUM_IS_IDLE
            {"FRAME END", "SCAN", "c3_4", "", ""},  // AP_DISCONNECTED
            {"WAIT FOR RESPONSE", "FRAME END", "c4_0", "", ""},  // FRAME_TIMEOUT || FRAME_RCVD
            {"WAIT FOR RESPONSE", "WAIT FOR RESPONSE", "default", "", ""},  // default
            {"BSS INIT", "IDLE", "default", "", ""},  // default
            {"SCAN", "FRAME END", "c6_0", "", ""},  // AP_CONNECTED
            {"SCAN", "SCAN", "default", "", ""},  // default
            {"SIFS", "TRANSMIT", "c7_0", "", ""},  // END_OF_SIFS
            {"SIFS", "MEDIUM BUSY", "c7_1", "", ""},  // !MEDIUM_IS_IDLE
            {"SIFS", "SIFS", "default", "", ""},  // default
            {"MEDIUM BUSY", "SIFS", "c8_0", "", ""},  // MEDIUM_IS_IDLE && RESPONSE_TO_SEND
            {"MEDIUM BUSY", "IFS and BACKOFF", "c8_1", "", ""},  // MEDIUM_IS_IDLE && !RESPONSE_TO_SEND
            {"MEDIUM BUSY", "IDLE", "c8_2", "", ""},  // TX_QUEUE_FLUSHED
            {"MEDIUM BUSY", "MEDIUM BUSY", "default", "", ""},  // default
            {"IFS and BACKOFF", "MEDIUM BUSY", "c9_0", "", ""},  // SUSPENDED_BACKOFF
            {"IFS and BACKOFF", "TRANSMIT", "c9_1", "", ""},  // BACKOFF_COMPLETE
            {"IFS and BACKOFF", "IDLE", "c9_2", "", ""},  // CW_BACKOFF_COMPLETE
            {"IFS and BACKOFF", "SCAN", "c9_3", "", ""},  // SCAN_AFTER_CW
            {"IFS and BACKOFF", "IFS and BACKOFF", "default", "", ""},  // default
        };
        d.state_vars = {
            "int intrpt_type",
            "WlanT_Mac_Intrpt_Code intrpt_code",
            "OpT_Int64 my_address",
            "Objid my_objid",
            "Objid my_node_objid",
            "Objid my_subnet_objid",
            "Objid tx_objid",
            "Objid txch_objid",
            "Objid rx_objid",
            "Objid rxch_objid",
            "Objid own_ac_edca_params_objid",
            "OmsT_Pr_Handle own_process_record_handle",
            "double data_tx_rate",
            "double operational_speed",
            "double control_data_rate",
            "double rcvd_frame_drate",
            "int rcvd_bar_tid",
            "int frag_threshold",
            "int max_frags_per_msdu",
            "Sbhandle common_rsmbuf_ptr",
            "Sbhandle mac_client_reassembly_buffer",
            "WlanT_Mac_Frame_Type fresp_to_send",
            "OpT_Int64 response_sta_addr",
            "double nav_duration",
            "Evhandle nav_reset_evh",
            "int rts_threshold",
            "Boolean duplicate_entry",
            "WlanT_Mac_Frame_Type expected_frame_type",
            "double intrpt_time",
            "int instrm_from_mac_if",
            "int outstrm_to_mac_if",
            "int long_retry_limit",
            "int short_retry_limit",
            "List* defragmentation_list_ptr",
            "List* disassociating_sta_lptr",
            "WlanT_Mac_Flags* wlan_flags",
            "WlanT_AC_Bit_Flags* wlan_ac_flags",
            "OmsT_Aa_Address_Handle oms_aa_handle",
            "double current_time",
            "double rcv_idle_time",
            "Pmohandle hld_pmh",
            "char current_state_name [32]",
            "double sifs_time",
            "double slot_time",
            "double difs_time",
            "double plcp_overhead_control",
            "double plcp_overhead_data",
            "Evhandle backoff_elapsed_evh",
            "Evhandle frame_timeout_evh",
            "double eifs_time",
            "int i_strm",
            "Boolean wlan_trace_active",
            "int ap_flag",
            "Boolean bss_flag",
            "OpT_Int64 ap_mac_address",
            "int hld_max_size",
            "double max_receive_lifetime",
            "int accept_large_packets",
            "WlanT_Phy_Char_Code phy_char_flag",
            "WlanT_Phy_Type phy_type",
            "OpT_Packet_Size total_hlpk_size",
            "int total_hlpk_num",
            "Log_Handle drop_pkt_log_handle",
            "Log_Handle config_log_handle",
            "int drop_pkt_entry_log_flag",
            "double receive_time",
            "Ici* llc_iciptr",
            "double rx_power_threshold",
            "int bss_id",
            "double beacon_int",
            "int beacon_tx_count",
            "int rem_beacon_tx",
            "double beacon_tx_time",
            "int channel_count",
            "int channel_num",
            "double first_chan_min_freq",
            "double channel_bandwidth",
            "double channel_spacing",
            "int eval_bss_id",
            "WlanT_Roam_State_Info* roam_state_ptr",
            "WlanT_Rx_State_Info* rx_state_info_ptr",
            "double ap_connectivity_check_interval",
            "double ap_connectivity_check_time",
            "Evhandle ap_connectivity_check_evhndl",
            "WlanT_AP_Position_Info* conn_ap_pos_info_ptr",
            "WlanT_Bss_Mapping_Info* my_bss_info_ptr",
            "WlanT_HCF_Peer_Info* ap_peer_info_ptr",
            "Boolean debug_mode",
            "PrgT_Mutex* mapping_info_mutex",
            "Stathandle packet_load_handle",
            "Stathandle hl_packets_rcvd",
            "Stathandle media_access_delay",
            "Stathandle ete_delay_handle",
            "Stathandle global_ete_delay_handle",
            "Stathandle global_throughput_handle",
            "Stathandle global_load_handle",
            "Stathandle global_buffer_drop_handle",
            "Stathandle global_retx_drop_handle",
            "Stathandle global_mac_delay_handle",
            "Stathandle global_retrans_handle",
            "OmsT_Dim_Stat_Handle global_network_load_handle",
            "Stathandle ctrl_traffic_rcvd_handle_inbits",
            "Stathandle ctrl_traffic_sent_handle_inbits",
            "Stathandle ctrl_traffic_rcvd_handle",
            "Stathandle ctrl_traffic_sent_handle",
            "Stathandle mgmt_traffic_rcvd_handle_inbits",
            "Stathandle mgmt_traffic_sent_handle_inbits",
            "Stathandle mgmt_traffic_rcvd_handle",
            "Stathandle mgmt_traffic_sent_handle",
            "Stathandle data_traffic_rcvd_handle_inbits",
            "Stathandle data_traffic_sent_handle_inbits",
            "Stathandle data_traffic_rcvd_handle",
            "Stathandle data_traffic_sent_handle",
            "Stathandle retrans_handle",
            "Stathandle throughput_handle",
            "Stathandle ap_conn_handle",
            "Stathandle bits_load_handle",
            "Stathandle buffer_drop_pkts_handle",
            "Stathandle buffer_drop_bits_handle",
            "Stathandle retx_drop_pkts_handle",
            "Stathandle retx_drop_bits_handle",
            "Stathandle mgmt_retx_drop_pkts_handle",
            "Stathandle mgmt_retx_drop_bits_handle",
            "Stathandle total_reorder_size_handle",
            "int phy_cw_min",
            "int phy_cw_max",
            "int cwmin_arr [WLANC_HCF_AC_COUNT]",
            "int cwmax_arr [WLANC_HCF_AC_COUNT]",
            "int cw_arr [WLANC_HCF_AC_COUNT]",
            "int aifsn_arr [WLANC_HCF_AC_COUNT]",
            "double aifs_arr [WLANC_HCF_AC_COUNT]",
            "double txop_limit_arr [WLANC_HCF_AC_COUNT]",
            "List* hlpk_lptr_arr [WLANC_HCF_AC_COUNT]",
            "WlanT_HCF_Access_Category ac_queue_status_arr [WLANC_HCF_AC_COUNT + 1]",
            "OpT_uInt16 common_seq_count",
            "OpT_uInt16 pkt_seq_cntl_arr [WLANC_HCF_AC_COUNT]",
            "int num_fragments_arr [WLANC_HCF_AC_COUNT]",
            "OpT_Packet_Size remainder_size_arr [WLANC_HCF_AC_COUNT]",
            "Sbhandle fragmentation_buffer_arr [WLANC_HCF_AC_COUNT]",
            "Packet* mpdu_retx_copy_arr [WLANC_HCF_AC_COUNT]",
            "WlanT_AC_Deference_Info deference_info_arr [WLANC_HCF_AC_COUNT]",
            "short src_arr [WLANC_HCF_AC_COUNT]",
            "short lrc_arr [WLANC_HCF_AC_COUNT]",
            "OpT_Packet_Id served_pk_id_arr [WLANC_HCF_AC_COUNT]",
            "WlanT_Mac_Frame_Type last_tx_frtype_arr [WLANC_HCF_AC_COUNT]",
            "WlanT_Mac_Frame_Type txframe_type",
            "WlanT_AC_EDCA_Param_Rec* bss_edca_params_arr",
            "WlanT_HCF_TC_Config tc_config_arr [WLANC_HCF_TC_COUNT]",
            "WlanT_HCF_Access_Category cur_tx_ac",
            "WlanT_HCF_Access_Category backoff_ac",
            "Evhandle fresp_ifs_evh",
            "Evhandle nav_end_evh",
            "double bk_medium_idle_time",
            "double last_rcvd_duration",
            "double txop_start_time",
            "double total_ba_reorder_buf_size",
            "PrgT_Bin_Hash_Table* peer_info_hash_tbl",
            "Stathandle ac_load_bits_shndl_arr [WLANC_HCF_AC_COUNT]",
            "Stathandle ac_load_pkts_shndl_arr [WLANC_HCF_AC_COUNT]",
            "Stathandle ac_queue_size_shndl_arr [WLANC_HCF_AC_COUNT]",
            "Stathandle ac_backoff_slots_shndl_arr [WLANC_HCF_AC_COUNT]",
            "Stathandle ac_access_delay_shndl_arr [WLANC_HCF_AC_COUNT]",
            "Stathandle ac_delay_shndl_arr [WLANC_HCF_AC_COUNT]",
            "Stathandle ac_throughput_shndl_arr [WLANC_HCF_AC_COUNT]",
            "Stathandle ac_internal_coll_shndl_arr [WLANC_HCF_AC_COUNT - 1]",
            "Stathandle ac_dropped_buffer_bits_shndl_arr [WLANC_HCF_AC_COUNT]",
            "Stathandle ac_dropped_buffer_pkts_shndl_arr [WLANC_HCF_AC_COUNT]",
            "Stathandle ac_dropped_retx_bits_shndl_arr [WLANC_HCF_AC_COUNT]",
            "Stathandle ac_dropped_retx_pkts_shndl_arr [WLANC_HCF_AC_COUNT]",
            "Stathandle ac_gb_load_shndl_arr [WLANC_HCF_AC_COUNT]",
            "Stathandle ac_gb_access_delay_shndl_arr [WLANC_HCF_AC_COUNT]",
            "Stathandle ac_gb_delay_shndl_arr [WLANC_HCF_AC_COUNT]",
            "Stathandle ac_gb_throughput_shndl_arr [WLANC_HCF_AC_COUNT]",
            "Stathandle ac_gb_dropped_buffer_shndl_arr [WLANC_HCF_AC_COUNT]",
            "Stathandle ac_gb_dropped_retx_shndl_arr [WLANC_HCF_AC_COUNT]",
        };
        d.temp_vars = {
            "OmsT_Pr_Handle process_record_handle",
            "List* proc_record_handle_list_ptr",
            "OpT_Int64* sta_addr_ptr",
            "int record_handle_list_size",
            "int ap_count",
            "OpT_Int64 sta_addr",
            "int statype",
            "Boolean ap_ba_support",
            "Objid mac_objid",
            "Objid mac_if_module_objid",
            "Objid parent_subnet_objid",
            "char name_str [128]",
            "Objid params_attr_objid",
            "Objid wlan_params_comp_attr_objid",
            "int addr_index",
            "Prohandle own_prohandle",
            "WlanT_HCF_Peer_Info* peer_info_ptr",
            "void* dummy_ptr",
            "char msg1 [256]",
            "WlanT_Phy_Char_Code sta_phy_char_flag, ap_phy_char_flag",
            "Boolean bad_packet_rcvd = OPC_FALSE",
            "Boolean bad_cts_to_self_rcvd",
            "double tx_power",
            "double x_pos, y_pos, z_pos",
            "int ac_total_slots, min_backoff_slots, max_cw_slots",
            "WlanT_HCF_Access_Category ac, min_backoff_ac, max_cw_ac",
            "int slots_completed, ac_slots_completed",
            "WlanT_HCF_Access_Category new_hlpk_ac",
            "Boolean state_reentered = OPC_FALSE",
            "int i, j",
            "int integer_mac_address = -1",
        };
        // The per-access-category statistics are the ones wlan_mac_hcf.pr.m itself declares, with
        // the dimensions it gives them: 4, one per access category, and 3 for Internal Collision
        // Count. The rest are the parent's (wlan_dispatch_table).
        d.statistics.push_back(StatDef{"WLAN (Per HCF Access Category)", "AC Queue Size (packets)", StatScope::Local, 4, ""});
        d.statistics.push_back(StatDef{"WLAN (Per HCF Access Category)", "Backoff Slots (slots)", StatScope::Local, 4, ""});
        d.statistics.push_back(StatDef{"WLAN (Per HCF Access Category)", "Data Dropped (Buffer Overflow) (bits/sec)", StatScope::Global, 4, ""});
        d.statistics.push_back(StatDef{"WLAN (Per HCF Access Category)", "Data Dropped (Buffer Overflow) (bits/sec)", StatScope::Local, 4, ""});
        d.statistics.push_back(StatDef{"WLAN (Per HCF Access Category)", "Data Dropped (Buffer Overflow) (packets/sec)", StatScope::Local, 4, ""});
        d.statistics.push_back(StatDef{"WLAN (Per HCF Access Category)", "Data Dropped (Retry Threshold Exceeded) (bits/sec)", StatScope::Global, 4, ""});
        d.statistics.push_back(StatDef{"WLAN (Per HCF Access Category)", "Data Dropped (Retry Threshold Exceeded) (bits/sec)", StatScope::Local, 4, ""});
        d.statistics.push_back(StatDef{"WLAN (Per HCF Access Category)", "Data Dropped (Retry Threshold Exceeded) (packets/sec)", StatScope::Local, 4, ""});
        d.statistics.push_back(StatDef{"WLAN (Per HCF Access Category)", "Delay (sec)", StatScope::Global, 4, ""});
        d.statistics.push_back(StatDef{"WLAN (Per HCF Access Category)", "Delay (sec)", StatScope::Local, 4, ""});
        d.statistics.push_back(StatDef{"WLAN (Per HCF Access Category)", "Internal Collision Count", StatScope::Local, 3, ""});
        d.statistics.push_back(StatDef{"WLAN (Per HCF Access Category)", "Load (bits/sec)", StatScope::Global, 4, ""});
        d.statistics.push_back(StatDef{"WLAN (Per HCF Access Category)", "Load (bits/sec)", StatScope::Local, 4, ""});
        d.statistics.push_back(StatDef{"WLAN (Per HCF Access Category)", "Load (packets/sec)", StatScope::Local, 4, ""});
        d.statistics.push_back(StatDef{"WLAN (Per HCF Access Category)", "Media Access Delay (sec)", StatScope::Global, 4, ""});
        d.statistics.push_back(StatDef{"WLAN (Per HCF Access Category)", "Media Access Delay (sec)", StatScope::Local, 4, ""});
        d.statistics.push_back(StatDef{"WLAN (Per HCF Access Category)", "Throughput (bits/sec)", StatScope::Global, 4, ""});
        d.statistics.push_back(StatDef{"WLAN (Per HCF Access Category)", "Throughput (bits/sec)", StatScope::Local, 4, ""});
        d.statistics.push_back(StatDef{"WLAN Block-ACK", "Total Reordering Buffer Size (bytes)", StatScope::Local, 0, ""});
        d.statistics.push_back(StatDef{"Wireless LAN", "Data Dropped (Buffer Overflow) (bits/sec)", StatScope::Global, 0, ""});
        d.statistics.push_back(StatDef{"Wireless LAN", "Data Dropped (Retry Threshold Exceeded) (bits/sec)", StatScope::Global, 0, ""});
        d.statistics.push_back(StatDef{"Wireless LAN", "Delay (sec)", StatScope::Global, 0, ""});
        d.statistics.push_back(StatDef{"Wireless LAN", "Load (bits/sec)", StatScope::Global, 0, ""});
        d.statistics.push_back(StatDef{"Wireless LAN", "Media Access Delay (sec)", StatScope::Global, 0, ""});
        d.statistics.push_back(StatDef{"Wireless LAN", "Retransmission Attempts (packets)", StatScope::Global, 0, ""});
        d.statistics.push_back(StatDef{"Wireless LAN", "Throughput (bits/sec)", StatScope::Global, 0, ""});
        d.statistics.push_back(StatDef{"Wireless Lan", "AP Connectivity", StatScope::Local, 0, ""});
        d.statistics.push_back(StatDef{"Wireless Lan", "Control Traffic Rcvd (bits/sec)", StatScope::Local, 0, ""});
        d.statistics.push_back(StatDef{"Wireless Lan", "Control Traffic Rcvd (packets/sec)", StatScope::Local, 0, ""});
        d.statistics.push_back(StatDef{"Wireless Lan", "Control Traffic Sent (bits/sec)", StatScope::Local, 0, ""});
        d.statistics.push_back(StatDef{"Wireless Lan", "Control Traffic Sent (packets/sec)", StatScope::Local, 0, ""});
        d.statistics.push_back(StatDef{"Wireless Lan", "Data Dropped (Buffer Overflow) (bits/sec)", StatScope::Local, 0, ""});
        d.statistics.push_back(StatDef{"Wireless Lan", "Data Dropped (Buffer Overflow) (packets/sec)", StatScope::Local, 0, ""});
        d.statistics.push_back(StatDef{"Wireless Lan", "Data Dropped (Retry Threshold Exceeded) (bits/sec)", StatScope::Local, 0, ""});
        d.statistics.push_back(StatDef{"Wireless Lan", "Data Dropped (Retry Threshold Exceeded) (packets/sec)", StatScope::Local, 0, ""});
        d.statistics.push_back(StatDef{"Wireless Lan", "Data Traffic Rcvd (bits/sec)", StatScope::Local, 0, ""});
        d.statistics.push_back(StatDef{"Wireless Lan", "Data Traffic Rcvd (packets/sec)", StatScope::Local, 0, ""});
        d.statistics.push_back(StatDef{"Wireless Lan", "Data Traffic Sent (bits/sec)", StatScope::Local, 0, ""});
        d.statistics.push_back(StatDef{"Wireless Lan", "Data Traffic Sent (packets/sec)", StatScope::Local, 0, ""});
        d.statistics.push_back(StatDef{"Wireless Lan", "Delay (sec)", StatScope::Local, 0, ""});
        d.statistics.push_back(StatDef{"Wireless Lan", "Load (bits/sec)", StatScope::Local, 0, ""});
        d.statistics.push_back(StatDef{"Wireless Lan", "Load (packets/sec)", StatScope::Local, 0, ""});
        d.statistics.push_back(StatDef{"Wireless Lan", "Management Traffic Dropped (bits/sec)", StatScope::Local, 0, ""});
        d.statistics.push_back(StatDef{"Wireless Lan", "Management Traffic Dropped (packets/sec)", StatScope::Local, 0, ""});
        d.statistics.push_back(StatDef{"Wireless Lan", "Management Traffic Rcvd (bits/sec)", StatScope::Local, 0, ""});
        d.statistics.push_back(StatDef{"Wireless Lan", "Management Traffic Rcvd (packets/sec)", StatScope::Local, 0, ""});
        d.statistics.push_back(StatDef{"Wireless Lan", "Management Traffic Sent (bits/sec)", StatScope::Local, 0, ""});
        d.statistics.push_back(StatDef{"Wireless Lan", "Management Traffic Sent (packets/sec)", StatScope::Local, 0, ""});
        d.statistics.push_back(StatDef{"Wireless Lan", "Media Access Delay (sec)", StatScope::Local, 0, ""});
        d.statistics.push_back(StatDef{"Wireless Lan", "Queue Size (packets)", StatScope::Local, 0, ""});
        d.statistics.push_back(StatDef{"Wireless Lan", "Retransmission Attempts (packets)", StatScope::Local, 0, ""});
        d.statistics.push_back(StatDef{"Wireless Lan", "Throughput (bits/sec)", StatScope::Local, 0, ""});
        begsim_only(d);
        d.doc = "The reference's own wlan_mac_hcf, generated from wireless_lan/wlan_mac_hcf.pr.m by the reference's op_mko.";
        return d;
    }();
    return def;
}

// wireless_lan/wlan_mac_interface: between the MAC and the node's source and sink. `init` registers
// the process as protocol "arp" and schedules itself (ref/src/wlan_mac_interface.pr.c:150-170);
// `init2` and `wait` discover the node's MAC by its process record and its streams to and from it
// (:395-440). In `idle` a packet from the MAC goes up on stream 0 and one from anywhere else goes
// down with a `wlan_mac_request` ICI, its `dest_addr` the `Destination Address` attribute, or for
// "Random" (-2, the default) a destination drawn from the auto-addressing pool (:322-352).
const FsmDef& wlan_mac_interface_table() {
    static const FsmDef def = [] {
        // Read from ref/src/wlan_mac_interface.pr.c by sim/tools/opnet/pr_fsm_table.py.
        FsmDef d;
        d.model = "wlan_mac_interface";
        d.initial = "init";
        d.states = {
            {"init", false, "e0", "x0", ""},
            {"idle", false, "e1", "x1", ""},
            {"appl layer arrival", true, "e2", "", ""},
            {"mac layer arrival", true, "e3", "", ""},
            {"wait", false, "e4", "x4", ""},
            {"init2", false, "e5", "x5", ""},
        };
        d.transitions = {
            {"init", "init2", "default", "", ""},  // default
            {"idle", "appl layer arrival", "c1_0", "", ""},  // APPL_LAYER_PKT_ARVL
            {"idle", "mac layer arrival", "c1_1", "", ""},  // MAC_LAYER_PKT_ARVL
            {"appl layer arrival", "idle", "default", "", ""},  // default
            {"mac layer arrival", "idle", "default", "", ""},  // default
            {"wait", "idle", "default", "", ""},  // default
            {"init2", "wait", "default", "", ""},  // default
        };
        d.state_vars = {
            "Objid my_objid",
            "Objid my_node_objid",
            "int instrm_from_mac",
            "int outstrm_to_mac",
            "OpT_Int64 destination_address",
            "OmsT_Aa_Address_Handle oms_aa_handle",
            "OpT_Int64 mac_address",
            "Ici* wlan_mac_req_iciptr",
        };
        d.temp_vars = {
            "List* proc_record_handle_list_ptr",
            "int record_handle_list_size",
            "OmsT_Pr_Handle process_record_handle",
            "Objid mac_module_objid",
            "Boolean dest_addr_okay = OPC_FALSE",
            "OpT_Int64 ne_address = -1",
            "OpT_Int64 curr_dest_addr = OMSC_AA_AUTO_ASSIGN",
            "Packet* pkptr",
            "int intrpt_type = OPC_INT_UNDEF",
            "int intrpt_strm = OPC_INT_UNDEF",
            "int integer_mac_address = OMSC_AA_AUTO_ASSIGN",
        };
        // The .pr.m's interrupt settings and declared defaults (ref_prm_defaults.inc):
        // `Destination Address` -2 ("Random") and `Type of Service` 0.
        constexpr std::size_t k = prm::index_of("wlan_mac_interface");
        d.intrpts.begsim = prm::begsim_at(k);
        d.intrpts.endsim = prm::endsim_at(k);
        d.attributes = prm::attr_defs_at(k);
        d.doc = "The reference's own wlan_mac_interface, generated from wireless_lan/wlan_mac_interface.pr.m by "
                "the reference's op_mko.";
        return d;
    }();
    return def;
}

// `name` is the registry's; `audit` the model's row in ref_network_wide_models.inc.
#define NETLAB_REF_WLAN_MODEL(ident, name, fn)                                                      \
    const RefModel ident{name,                 &fn##_table(),       &fn,                &_op_##fn##_init, \
                         &_op_##fn##_alloc,    &_op_##fn##_terminate, &_op_##fn##_diag, &_op_##fn##_svar, \
                         keeps_network_wide_state(#fn)}
NETLAB_REF_WLAN_MODEL(kWlanDispatch, "wlan_dispatch", wlan_dispatch);
NETLAB_REF_WLAN_MODEL(kWlanMac, "ref:wlan_mac", wlan_mac);
NETLAB_REF_WLAN_MODEL(kWlanMacHcf, "wlan_mac_hcf", wlan_mac_hcf);
NETLAB_REF_WLAN_MODEL(kWlanMacInterface, "ref:wlan_mac_interface", wlan_mac_interface);
#undef NETLAB_REF_WLAN_MODEL

// Finding K72, the WLAN MAC's shape. The reference's wlan_mac initialises in three zero-delay
// steps, each ending in `op_intrpt_schedule_self (op_sim_time (), 0)` "to wait for mac interface to
// move to next state after registering" (ref/src/wlan_mac.pr.c:7276, :8372): INIT's enter adds the
// station's BSS to the run's BSS list (:1316), INIT's exit looks its index up (:1686) and BSS_INIT's
// exit DESTROYS the list (:8398). That is right only if every station's INIT exit runs before any
// station's BSS_INIT exit -- the reference's order of one instant, one queue in insertion order.
// Under this kernel's default order the first station runs both steps before the second runs
// its first, the second's lookup fails, and the reference ends the run with "Index of an unknown
// BSS ID requested (internal error)" (wlan_support.ex.c:624, measured 2026-12-23). So two WLAN
// MACs in one network are refused by name under the default order, before anything runs.
std::string wlan_order_refusal(const process::Network& net, process::ObjId module) {
    if (kernel::default_event_order() != kernel::EventOrder::Source) return {};
    for (const auto& m : net.modules()) {
        if (m->objid() == module || m->attrs().process_model != "wlan_dispatch") continue;
        return "wlan_dispatch: this network holds more than one WLAN MAC, which is refused under this kernel's "
               "default order of one instant: the reference's MAC builds the run's BSS list in one zero-delay step, "
               "reads it in the next and destroys it in the third, so every MAC must take the first two before any "
               "takes the third, and this kernel orders one instant by source module (finding K72; run with "
               "NETLAB_EVENT_ORDER=lineage)";
    }
    return {};
}

// `Wireless LAN Parameters` with the one row of defaults the .pr.m declares ("Default"), on a
// module that does not already carry it (ref_prm_defaults.inc).
process::KpStatus declare_wlan_dispatch(process::Network& net, process::ObjId module) {
    if (const std::string why = wlan_order_refusal(net, module); !why.empty()) {
        net.report(process::RunError{process::RunError::Kind::Kp, module, why, SimTime{}});
        return process::kp_fail(process::KpError::Unimplemented);
    }
    return prm::declare_compounds_at(net, module, prm::index_of("wlan_dispatch"));
}

}  // namespace

const RefModel& wlan_dispatch_model() { return kWlanDispatch; }
const RefModel& wlan_mac_model() { return kWlanMac; }
const RefModel& wlan_mac_hcf_model() { return kWlanMacHcf; }
const RefModel& wlan_mac_interface_model() { return kWlanMacInterface; }

process::KpStatus register_wlan_models(process::ProcessModelRegistry& reg) {
    process::KpStatus first_failure{};
    for (const RefModel* m : {&kWlanDispatch, &kWlanMac, &kWlanMacHcf, &kWlanMacInterface}) {
        auto r = reg.add(m->name, [m] { return std::unique_ptr<process::Process>(std::make_unique<RefProcess>(*m)); });
        if (!r && first_failure) first_failure = r;
    }
    if (auto r = reg.add_declarer("wlan_dispatch", &declare_wlan_dispatch); !r && first_failure) first_failure = r;
    return first_failure;
}

}  // namespace netlab::refport
