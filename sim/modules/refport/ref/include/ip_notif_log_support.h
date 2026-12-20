/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/ip_notif_log_support.h (15715 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_encap_v4.pr.c.
 */
/** ip_notif_log_support.h						**/
/** IP Relay Model Suite support package		**/
/** for simulation notification logging.		**/

/****************************************/
/*		Copyright (c) 1987-2008		*/
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

#ifndef _IP_NOTIF_LOG_SUPPORT_H_INCL_
#define	_IP_NOTIF_LOG_SUPPORT_H_INCL_

#include <ip_addr_v4.h>
#include "ip_cmn_rte_table.h"
#include "ip_rte_map_support.h"
#include "ip_support.h"

#if defined (__cplusplus)
extern "C" {
#endif

/** Macro definitions.			**/
#define		IPC_CONF_LOG_LIMIT		"IP Configuration Log Message Limit"
#define		IPC_PROTO_LOG_LIMIT		"IP Protocol Log Message Limit"
#define		IPC_RESULTS_LOG_LIMIT	"IP Results Log Message Limit"
#define		IPC_LOW_LEV_LOG_LIMIT	"IP Low-Level Log Message Limit"

/** Global Variables			**/
/* Log handles for model configuration messages. */ 
extern Log_Handle		ip_addr_map_loghndl;
extern Log_Handle		ip_config_error_loghndl;
extern Log_Handle		ip_config_warning_loghndl;

/* Log handles for protocol event messages.	*/
extern Log_Handle		ip_prot_error_loghndl;
extern Log_Handle		ip_prot_warning_loghndl;

/* Log handles for messages indicating unexpected	*/
/* results.						*/
extern Log_Handle		ip_results_warn_loghndl;

/* Log handles for KP invocation failures.		*/
extern Log_Handle		ip_kp_error_loghndl;

/* Log handle to inform user about useful results*/
extern Log_Handle		ip_result_loghndl;

/** Forward Declarations.		**/
struct IpT_Rte_Module_Data;

typedef enum
	{
	IpC_Mcast_RP_Invalid_Unknown = 0,
	IpC_Mcast_RP_Invalid_Static_RP_Addr,
	IpC_Mcast_RP_Invalid_Static_Group_Addr,
	IpC_Mcast_RP_Invalid_Auto_RP_Addr,
	IpC_Mcast_RP_Invalid_Auto_Group_Addr,
	IpC_Mcast_RP_Invalid_Bootstrap_RP_Addr,
	IpC_Mcast_RP_Invalid_Bootstrap_Group_Addr,
	IpC_Mcast_RP_Invalid_Static_Group_Acl,
	IpC_Mcast_RP_Invalid_Auto_Group_Acl,
	IpC_Mcast_RP_Invalid_Bootstrap_Group_Acl
	} IpT_Mcast_RP_Invalid_Conf;	

/** Funtion Declarations.		**/
void			ip_notif_log_handles_init (void);
void			ipnl_duplicate_ip_address_error (const char* addr, const char* mask);
void			ipnl_addresses_unavailable_in_subnet_error (const char* subnet);
void			ipnl_incompatible_subnet_error (const char* subnet, const char* prev_subnet, const char* objects);
void			ipnl_subnet_mask_error_for_manet (void);
void			ipnl_family_mismatch_pkt_drop_in_manet (SimT_Pk_Id packet_id, int addr_node, int addr_pkt);
void			ipnl_incompatible_network_addresses_error (List* same_net_interface_listptr);
void			ipnl_incompatible_address_and_subnet_error (const char* address, const char* mask, const char* objects);
void			ipnl_default_route_selection_info (Objid host_node, Objid default_router);
void			ipnl_invalid_default_route (const char* default_rte_str, InetT_Addr_Family addr_family);
void			ipnl_cfgerr_defroute (InetT_Addr_Family addr_family);
void			ipnl_default_gtwy_configuration_ignored_log_write (void);
void			ipnl_cfgwarn_intfcfg (int);
void			ipnl_unnumbered_interface_made_auto_assigned (char* iface_name);
void			ipnl_cfgwarn_unnumbered_intf_not_dumb (Objid node_id, const char* iface_name);
void			ipnl_invalid_unnumbered_source_intf_log_write (const char* unnumbered_intf_name, const char* src_intf_name);
void			ipnl_missing_rows_in_intf_info_log_write (int, int);
void            ipnl_cfgwarn_compcfg (int, int);
void			ipnl_protwarn_pkformat (SimT_Pk_Id, SimT_Pk_Id, const char*);
void			ipnl_reswarn_pktinsert (SimT_Pk_Id, SimT_Pk_Id, const char*);
void			ipnl_reswarn_slot_pktinsert (SimT_Pk_Id, SimT_Pk_Id, const char*, int);
void			ipnl_cfgwarn_nonrouting_multihomed (int);
void			ipnl_proterr_nexthop_error (const char*);
void			ipnl_invalid_next_hop_in_pkt_log_write (struct IpT_Rte_Module_Data* iprmd_ptr, 
					int input_intf_tbl_index, IpT_Dgram_Fields* pk_fd_ptr);
void			ipnl_proterr_major_port_error (int, IpT_Address, int);
void            ipnl_proterr_major_port_invalid (int, IpT_Rte_Proc_Id);
void			ipnl_cfgwarn_mcastrcv (SimT_Pk_Id, SimT_Pk_Id, const char*);
void			ipnl_unknown_input_iface_log_write (const int strm_index, const char* addr,
					const SimT_Pk_Id pkid, const SimT_Pk_Id pktreeid);
void			ipnl_proterr_noroute_ripospf (const char*, const char*, SimT_Pk_Id, SimT_Pk_Id);
void			ipnl_proterr_noroute_static (const char*, SimT_Pk_Id, SimT_Pk_Id);
void			ipnl_default_route_not_directly_connected_log_write (char* default_route_addr_str,
					InetT_Addr_Family addr_family);
void			ipnl_invalid_routing_table_log_write (char* ip_addr_str);
void			ipnl_invalid_port_info_log_write (const char* dest_str, const char* nh_str,
					IpT_Rte_Proc_Id proto, IpT_Port_Info port_info, struct IpT_Rte_Module_Data* iprmd_ptr);
void			ipnl_port_info_not_specified_in_rte_log_write (const char* dest_str, const char* nh_str,
					IpT_Rte_Proc_Id proto, IpT_Port_Info port_info, struct IpT_Rte_Module_Data* iprmd_ptr);
void			ipnl_cfgerr_intfnoslot (const char*);
void			ipnl_cfgwarn_intfmultislot (int, int, int);
void			ipnl_cfgwarn_unknown_comp_scheme (const char* iface_name, const char* comp_scheme_name);
void			ipnl_cfgwarn_ospf_route_noredist (InetT_Address dest);
void			ipnl_cfgerr_rte_proto_inconsistency (List* same_net_interface_listptr);
char*			ip_notif_log_routing_protocol_list_to_string (char* rte_proto_str, List* route_proto_lptr);
void			ipnl_reswarn_ttlexp (SimT_Pk_Id, SimT_Pk_Id, const char*, const char*);
#define			ipnl_inet_addr_to_nodename		inet_address_to_hname
#define			ipnl_ipaddr_to_nodename			ip_address_to_nodename
void			ipnl_rte_table_from_file_log_write (void);
void            ipnl_firewall_dgram_reject_log_write (void);
void			ipnl_protwarn_mcast_no_major_port_specified (Packet* pkptr, InetT_Address dest_addr);
void			ipnl_protwarn_mcast_invalid_application_req (void);
void			ipnl_protwarn_mcast_custom_invalid_application_req (void);
void			ipnl_protwarn_mcast_invalid_intf (const char* intf_name);
void			ipnl_protwarn_mcast_cannot_fwd_pkt_to_intf (Packet* pkptr, char* intf_name);
void			ipnl_protwarn_mcast_rte_cannot_join_leave_grp (char* ip_addr_str, int ip_intf_num);
void			ipnl_cfgerr_pim_sm_child_process_not_created (void);
void			ipnl_sim_terminate (void);
void			ipnl_invalid_icmp_echo_reply_log_write (Objid src_module_objid, Objid this_module_objid);
void			ipnl_icmp_ping_pattern_not_found (const char* ping_pattern_str);
void			ipnl_icmp_ip_version_not_supported (const char* dest_name, InetT_Addr_Family version);
void			ipnl_icmp_no_valid_address_for_destination (const char* dest_name, InetT_Addr_Family version);
void			ipnl_icmp_invalid_address_specification (const char* ip_addr_str, InetT_Addr_Family version);
void			ipnl_icmp_invalid_address_for_destination (const char* ip_addr_str, const char* dest_name);
void			ipnl_icmp_invalid_source_address_specification (const char* ip_addr_str, const char* dest_name, InetT_Addr_Family version);
void			ipnl_protwarn_higher_layer_proto_already_registered (
					const char* exist_higher_layer_protocol_label_ptr, int exist_higher_layer_protocol_id,
					int invalid_higher_layer_protocol_id);
void			ipnl_protwarn_higher_layer_proto_register_id_exists (
					const char* new_higher_layer_protocol_label_ptr, int exist_higher_layer_protocol_id,
					const char* exist_higher_layer_protocol_label_ptr, int new_higher_layer_protocol_id);
void			ipnl_protwarn_mcast_custom_rte_invalid_update_req (void);
void 			ipnl_protwarn_radio_staticassignment_req (void);
void			ipnl_protwarn_radio_static_reassign (char* address_string_old, char* address_string);
void 			ipnl_redist_default_warn (IpT_Rte_Proc_Id route_proto, Objid node_id, const char* orig_proto);
void 			ipnl_rte_table_route_loss (IpT_Cmn_Rte_Table_Entry* route_entry, Boolean abool);
void			ipnl_no_process (const char* rte_proto);
void            ipnl_pim_sm_pkt_dropped_in_start_log_write (double);
void            ipnl_igmp_pkt_dropped_in_start_log_write (double, int);
void			ipnl_shutdown_intf_log_write (List* lptr);
void 			ipnl_shutdown_intf_send_log_write (Objid node_id, const char* intf_name, SimT_Pk_Id packet_id);
void			ipnl_shutdown_intf_recv_log_write (Objid node_id, const char* intf_name, SimT_Pk_Id packet_id);
void			ipnl_inactive_member_intf_recv_log_write (Objid node_id, const char* member_intf_name, const char* aggr_intf_name, SimT_Pk_Id packet_id);
void			ipnl_subintf_without_vlan_id_log_write (const char* intf_name);
void			ipnl_unmappable_vlan_pkt_drop_log_write (Objid node_id, const char* intf_name, int pkt_vid, Packet* pkptr);
void			ipnl_invalid_row_in_prefix_filter_config (const char* list_id, int row_index, const char* network_str);
void			ipnl_rte_map_invalid_match_prop (Objid node_id, Objid match_objid, int match_property, int match_condition,
					const char* match_value_str, IpT_Rte_Map_Type rte_map_type);
void			ipnl_rte_map_invalid_match_condition (Objid match_objid, int match_condition, IpT_Rte_Map_Type rte_map_type);
void			ipnl_rte_map_invalid_match_combo (Objid match_objid,int match_property, int match_condition, IpT_Rte_Map_Type rte_map_type);
void			ipnl_rte_map_invalid_addr_str (Objid match_objid, IpT_Rte_Map_Type rte_map_type);
void			ipnl_rte_map_invalid_set_combo (Objid set_objid,int set_attr, int set_oper, IpT_Rte_Map_Type rte_map_type);
void			ipnl_rte_map_invalid_set_info_log_write (const char* rte_map_label_str, const char* term_str,
					IpT_Rte_Map_Set_Attr set_attr, IpT_Rte_Map_Set_Oper set_oper, const char* set_value_str);
void			ipnl_rte_map_invalid_set_attr_log_write (Objid node_objid, Objid set_objid, IpT_Rte_Map_Type rte_map_type,
					IpT_Rte_Map_Set_Attr set_attr, IpT_Rte_Map_Set_Oper set_oper, const char* set_value_str);
void		   	ipnl_acl_invalid_label_for_route (int acl_type, char* acl_name);
void			ipnl_rte_map_invalid_filter_in_match_info_log_write (Objid match_info_objid, const char* ith_filter_name, IpT_Rte_Map_Type rte_map_type);
void			ipnl_rte_map_invalid_match_value_log_write (Objid match_info_objid, IpT_Rte_Map_Match_Prop match_property,
					IpT_Rte_Map_Match_Cond match_condition, const char* match_value, IpT_Rte_Map_Type rte_map_type);
void			ipnl_rtab_addr_error_log_started_log_write (void);
void			ipnl_rte_map_invalid_label (char* acl_name);
void			ipnl_unmappable_next_hop_addr_log_write (void);
void			ipnl_invalid_address_for_subinterface_log_write (const char*, const char*, const char*);
void			ipnl_invalid_port_info_in_route_table_entry_log_write (IpT_Rte_Proc_Id src_protocol);
void 			ipnl_cfgwarn_next_hop_name_for_broadcast_intf (const char* intf_name);
void 			ipnl_cfgwarn_next_hop_name_for_no_ip_addr_intf (const char* intf_name);
void			ipnl_rte_map_invalid_match_info_log_write (Objid match_objid,int match_property,
					int match_condition, const char* match_string, IpT_Rte_Map_Type rte_map_type);
void			ip_nl_rte_map_invalid_set_log_write (const char* prot_str, int set_attr, int set_oper); 
void			ip_nl_rte_map_invalid_match_log_write (const char* prot_str, int match_property, int match_condition);
void			ip_nl_dsr_not_enabled_log_write (const char* protocol);
void			ip_nl_tunnel_routing_loop_src_log_write (const char* intf_name);
void			ip_nl_tunnel_routing_loop_dest_log_write (const char* intf_name);
void			ip_nl_tunnel_gre_sequence_log_write (const char* intf_name);
void			ip_nl_tunnel_passenger_proto_log_write (const char* intf_name, const char* proto_name);
void			ip_nl_tunnel_mtu_log_write (const char* intf_name);	
void			ip_nl_tunnel_modes_mismatch_log_write (const char* intf_name, const char* proto_name);
void	        ip_nl_tunnel_creation_error_log_write (const char* attr_name, const char* attr_value);
void			ip_nl_tunnel_to_dest_not_found_log_write (const char* dest_addr_str);
void			ip_nl_tunnel_mode_ipsec_not_supported_log_write (Objid iface_description_objid);
void			ipnl_dupl_intf_name_error (Objid first_intf_name_objid, const char* intf_name);
void			ipnl_cpu_stats_not_written_log_write (void);
void			ip_nl_loopback_no_rte_proto_warn (void);
void			ip_nl_acl_object_group_hier_limit_log_write (int limit);
void			ip_nl_nat_ios_intf_status_log_write (const char* intf_name);
void			ip_vrf_mpls_not_enabled_log_write (void);
void			ipnl_no_ipv6_gbl_addrs_log_write (const char* node_name);
void			ipnl_protwarn_mcast_igmp_pkt_on_unsupp_intf (char* intf_name);
void			ipnl_protwarn_mcast_pim_invalid_rp_conf_log_add (IpT_Mcast_RP_Invalid_Conf attr_code, char* address, Objid module_objid);
void			ipnl_protwarn_mcast_pim_invalid_rp_conf_log_write (void*  PRG_ARG_UNUSED (state_ptr), int PRG_ARG_UNUSED (code));
void			ipnl_protwarn_mcast_bootstrap_not_supp (void);
void			ipnl_protwarn_mcast_auto_rp_no_ma (void);
void			ipnl_protwarn_mcast_rp_unknown_log_add (IpT_Address group_address, Objid node_objid);
void			ipnl_protwarn_mcast_rp_unknown_log_write (void*  PRG_ARG_UNUSED (state_ptr), int PRG_ARG_UNUSED (code));
void			ipnl_protwarn_mcast_endsim_log_write (void*  PRG_ARG_UNUSED (state_ptr), int PRG_ARG_UNUSED (code));
void			ipnl_protwarn_mcast_no_ucast_route_log_add (IpT_Address dest_address, Objid node_objid);
void			ip_pim_sm_sim_log_handles_init (void);
void			ipnl_protwarn_mcast_no_ucast_route_log_add (IpT_Address dest_address, Objid node_objid);
void			ipnl_protwarn_mcast_no_ucast_route_log_write (void*  PRG_ARG_UNUSED (state_ptr), int PRG_ARG_UNUSED (code));
void			ip_pim_sm_log_no_dr_info_found (IpT_Interface_Info* intf_ptr);
void			ipnl_mcast_spt_info_write (void*  PRG_ARG_UNUSED (state_ptr), int PRG_ARG_UNUSED (code));
void			ipnl_mcast_spt_info_add (IpT_Address group_address, IpT_Address src_address, Objid node_objid);
void			ipnl_protwarn_mcast_no_mcast_route_log_write (Packet* pkptr, IpT_Address group_address, IpT_Address src_addr);
void			ipnl_aggregate_intf_invalid_log_write (const char* member_intf_name, const char* aggr_intf_name);
void			ipnl_lacp_pdu_rcvd_on_non_group_interface_log_write (Objid node_id, const char* intf_name);
void			ipnl_unsupported_aggregation_type_log_write (Objid node_id, const char* intf_name);
void			ipnl_unsupported_aggregation_proto_log_write (Objid node_id, const char* intf_name);
void			ipnl_protwarn_mcast_not_supp_for_pim_join (IpT_Address grp_addr, IpT_Address rp_addr, char* intf_name);
void			ipnl_igmp_req_on_unsupp_pim_iface_log_write (IpT_Address mcast_addr, char* intf_name);
void			ipnl_hello_msg_on_unsupp_pim_iface_log_write (char* intf_name);
void			ip_nl_nat_invalid_config_log_write (const char* msg_str);
void			ipnl_ip_demand_auto_src_addr_dest_load_balancing (void);
void			ipnl_mcast_source_listen_to_group_unsupp ();
void			ipnl_dual_msfc_config_sync_disabled_unsupported_write (Objid node_id); 
void			ipnl_dual_msfc_intf_misconfig_write (Objid node_id, const char* intf_name, const char* error_msg);
void			ipnl_no_valid_iface (void);
void 			ipnl_arp_sim_eff_log_write (void);
void			ipnl_manet_multiple_manet_protocols_error (List* intrerface_lptr, int active_manet_routing_protocol);
void			ipnl_manet_invalid_manet_gateway_protocol_error (int manet_routing_protocol_id);
void			ipnl_manet_gateway_with_only_one_interface_error (List* interface_table_ptr);
void			ipnl_manet_gateway_manet_active_on_all_interfaces_error (void);
void			ipnl_manet_rte_protocol_name_get (int manet_routing_protocol_id, char* manet_protocol_name);
void			ipnl_pim_sm_sim_eff_log_write (void);
void
ipnl_vlan_interface_invalid_vlan_identifier_configuration (const char* intf_name);
void
ipnl_subinterface_invalid_vlan_identifier_configuration (const char* intf_name);


#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif	/* _IP_NOTIF_LOG_SUPPORT_H_INCL_ */

