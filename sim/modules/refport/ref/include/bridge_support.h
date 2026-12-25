/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/bridge_support.h (4031 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of rrp/hsrp.pr.c, rrp/hsrp_group.pr.c and rrp/rrp_mgr.pr.c.
 */


/****************************************/
/*      Copyright (c) 1986-2008       	*/
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef	_BRIDGE_SUPPORT_H_INCLUDED_
#define _BRIDGE_SUPPORT_H_INCLUDED_

#include "bridge_header.h"

#if defined (__cplusplus)
extern "C" {
#endif

StbT_Sim_Eff_Mode	stb_sim_eff_mode_determine (void);
int					stb_vlan_index_from_vid_obtain (int vid, StbT_Vlan_Config_Table* supported_vlans_ptr);
void				stb_filtering_db_aged_flush (StbT_Filtering_Info** db_ptr, double aging_time, Boolean ltrace_active);
void				stb_pk_stats_update (Packet* pkptr, double pk_size, double* last_stat_update_time_ptr,
										 OmsT_Bgutil_Routed_State** bgutil_routed_state_pptr,
										 Stathandle* packet_shandle_ptr, Stathandle* packet_sec_shandle_ptr,
										 Stathandle* bit_shandle_ptr, Stathandle* bit_sec_shandle_ptr,
										 double pk_switching_rate, Boolean do_bgutil);

void                stb_pk_dim_stats_update (Packet* pkptr, double pk_size, double * last_stat_update_time_ptr,
	                                     OmsT_Bgutil_Routed_State **bgutil_routed_state_pptr,
	                                     OmsT_Dim_Stat_Handle dim_packet_shandle, OmsT_Dim_Stat_Handle dim_packet_sec_shandle,
	                                     OmsT_Dim_Stat_Handle dim_bit_shandle, OmsT_Dim_Stat_Handle bit_sec_shandle,
 	                                     double pk_switching_rate, Boolean do_bgutil);

void 				stb_anim_update_port (char obj_name [50], Anvid net_vid, int state, int category);
Boolean				stb_send_queued_entity (StbT_General_Shared *gen_ptr, int direct_stream, StbT_Port_Map *port_ptr, Ici *iciptr);
void				stb_entity_to_port_send (Packet* entity, int dest_stream, int dest_port_no, OpT_Int64 src_addr, OpT_Int64 dst_addr, 
											 StbT_Port_Map* port_config_arr, StbT_General_Shared* gen_ptr);
void				stb_pdu_send (Packet* pdu_pkptr, OpT_Int64 src_addr, OpT_Int64 dst_addr, StbT_Protocol_Type protocol_type, int dest_port_strm,
								  StbT_Port_Map* port_ptr, Ici* mac_req_ici_ptr, Prohandle agg_proto_phndl);
void				stb_entity_sim_end_schedule (const char* line1, const char* line2, const char* line3);
void				stb_entity_sim_end (void* err_msg_arr_v, int PRG_ARG_UNUSED(code));
Boolean				stb_port_is_active (Objid port_objid);

/* Function prototypes for        */
/* bridge_notif_log_support.ex.c. */
extern void		bridge_notification_log_init (void);
extern void		bridge_destroying_packets_log_write (void);
extern void 	bridge_topo_change_with_sim_efficiency_log_write (void);
extern void		bridge_unsupported_port_vlan_log_write (const char* port_name, int port_strm_ind, int vid);
extern void		bridge_unsupported_port_group_vlan_log_write (const char* group_name, int vid);
extern void		bridge_unsupported_subintf_vlan_log_write (const char* subintf_name, int vid);
extern void		stb_pvstp_mismatch_log_write (void);
extern void		stb_stp_ivl_mismatch_log_write (void);
extern void		bridge_rstp_fast_start_disabled_log_write (char* port_name);
extern void 	stb_mstp_aged_bpdu_received_log_write (void);
extern void		stb_qos_equal_priority_queues_log_write (StbT_Port_QoS_Config* port_qos_config_ptr, char* port_name, int queue1 , int queue2, int priority);
extern void		stb_qos_multiple_prio_queue_log_write (char* port_name, int queue_index);
extern void		stb_qos_up_to_multi_queues_log_write (char* port_name, int up_value, int queue1, int queue2);
extern void		stb_qos_unmapped_up_log_write (char* port_name, int up_value, int default_queue);

/* In bridge_gw.ex.c */
Objid	bridge_tx_rx_find (Objid mac_objid, Boolean tx_ind, int bridge_category);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif /* _BRIDGE_SUPPORT_H_INCLUDED_ */
