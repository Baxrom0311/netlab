/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/oms_atm_pvc_notif_log_support.h (2773 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of the ATM family's support tier (sim/tools/opnet/census/atm_closure.py).
 */
/* oms_atm_pvc_notif_log_support.h */
/* File that defines data structures and constants used	*/
/* for loggin messages generated durring SPVX/PVX setup.*/

/****************************************/
/*        Copyright (c) 1986-2008       */
/*       by OPNET Technologies, Inc.    */
/*        (A Delaware Corporation)      */
/*    3400 International Drive, N.W.    */
/*       Washington, D.C., 20008, USA   */
/*         All Rights Reserved          */
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef	_OMS_ATM_PVC_NOTIF_LOG_SUPPORT_H_INCLUDED_
#define _OMS_ATM_PVC_NOTIF_LOG_SUPPORT_H_INCLUDED_

#if defined (__cplusplus)
extern "C" {
#endif

void			oms_atm_pvx_invalid_src_dest_log_write (char* source_node_name, char* dest_node_name, Objid pvx_id, const char* error_str);
void			oms_atm_pvc_notif_log_init ();
void			oms_atm_pvc_invalid_num_fields_log_write (int, int, int);
void			oms_atm_pvx_bad_no_nodes_log_write (int, int, char*, char*);
void			oms_atm_pvx_invalid_src_node ();
void			oms_atm_pvx_not_connected_log_write (Objid source_node_id, Objid dest_node_id);
void			oms_atm_pvx_no_network_address_match_log_write (Objid source_node_id, Objid dest_node_id);
void			oms_atm_pvx_address_translation_failed (Objid node_id, char* node_ip_addr);
void			oms_atm_pvx_invalid_native_atm_source_log_write (Objid, int);
void			oms_atm_pvx_no_pvx_support_in_tpal_log_write (Objid);
void			oms_atm_pvx_duplicate_src_dest_log_write (char*, char*, int);
void			oms_atm_pvx_sorted_list_log_write (AmsT_PVX_Desc*, Boolean);
void			oms_atm_pvx_invalid_num_crkt_fields_log_write (int num_fields, int expected_num_fields, int pvx_id);
void			oms_atm_pvx_invalid_num_hop_fields_log_write (int num_fields, int expected_num_fields, char* pvx_name_str, int hop_id);
void			oms_atm_hard_pvx_invalid_src_dest_log_write (char* source_node_name, char* dest_node_name, char* pvx_name_str, const char* error_str);
void			oms_atm_hard_pvx_duplicate_src_dest_log_write (char* pvx_name);
void			oms_atm_pvx_missing_src_dest_log_write (char* pvx_name_str);
void			oms_atm_hard_pvx_bad_node_log_write (char* pvx_name_str, char* node_name);
void 			oms_atm_hard_pvx_bad_port_log_write (char*, char*, Boolean);
void			oms_atm_pvx_vc_not_supported_vp (Objid src_id, AmsT_Hard_PVX_Desc* hard_pvx_ptr, Boolean rev_dir_flag);
void			oms_atm_pref_route_invalid_node_log_write (char*);
void			oms_atm_pvc_number_of_vc_routed_log_write (int calls_attempted, int calls_rejected);	
void			oms_atm_soft_pvx_invalid_src_dest_log_write(const char* pvx_name, const char* error_str);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif /* _OMS_ATM_PVC_NOTIF_LOG_SUPPORT_H_INCLUDED_ */
