/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/docsis_log_support.h (4587 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of docsis/docsis_attribute_definer.pr.c.
 */
/* docsis_log_support.h						*/
/* Definitions log functions for docsis		*/
/* model.									*/

/****************************************/
/*  	Copyright (c) 1987-2008       */
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef	_DOCSIS_LOG_SUPPORT_H_INCLUDED_
#define _DOCSIS_LOG_SUPPORT_H_INCLUDED_

/* Include directives.			*/
#include "opnet.h"
#include <stdio.h>
#include <stdarg.h>
#include <docsis_qos.h>
#include <docsis_frame.h>


#if defined (__cplusplus)
extern "C" {
#endif

/* Functions from docsis_log_support.ex.c.		*/
void							docsis_log_serv_type_to_str_convert (
	                                  DocsisT_QoS_Srvc service_type,
									  char * print_array);
void							docsis_log_ie_type_to_str_convert (
	                                  DocsisT_IE_Type ie_type, char* print_array);
void							docsis_log_frag_type_to_str_convert (
	                                  DocsisT_Frag_Flag frag_type,
									  char* print_array);
void							docsis_log_cont_type_to_str_convert (
	                                  DocsisT_QoS_Cont cont_type,
									  char* print_array);
void							docsis_log_boolean_type_to_str_convert (
	                                  Boolean bool_type, char* print_array);
void							docsis_log_mgmt_msg_type_to_str_convert (
	                                  DocsisT_Mgmt_Msg_Type msg_type,
									  char* print_array);
void							docsis_log_frm_cntrl_parm_type_to_str_convert (
	                                  DocsisT_Frame_Cntrl_Parm param_type,
									  char* print_array);
void							docsis_log_cmts_map_list_print (List* list_ptr,
	                                  double slot_time);
void							docsis_log_cmts_master_list_print (List* list_ptr);
void                            docsis_log_mac_header_pkprint (
	                                  void* pk_void_ptr,
									  Prg_List* output_list);
void							docsis_log_mac_mgmt_header_pkprint (
	                                  void* pk_void_ptr,
									  Prg_List* output_list);
void							docsis_notif_log_handles_init (void);
void							docsis_log_max_number_attempts_exceeded (void);
void							docsis_log_unsuff_grant_size (int avail_bytes,
	                                  int phy_oh);
void							docsis_log_map_full_no_grants (void);
void							docsis_log_map_full_many_cont_slots (void);
void							docsis_log_usg_no_slots (int sid,
	                                  int requested_slots, int available_slots);
void							docsis_log_total_slots_exceeded (int map_slots,
	                                  int usg_slots, int req_slots,
	                                  int num_contention_slots);
void							docsis_log_frag_not_supported_slots_needed (int sid, int slots_left,
	                                  int req_slot);
void							docsis_log_cm_not_connected (void);
void							docsis_log_cmts_not_connected (void);
void							docsis_log_no_master_list_entry (int sid);
void							docsis_log_max_profile_name_length_exceeded (const char* profile_name_ptr, const char* profile_ptr);
void							docsis_log_max_profile_entries_exceeded (const char* profile_ptr);
void                            docsis_log_no_docsis_conf_object (void);
void                            docsis_log_suppress_size_negative (char* profile_name);
void			                docsis_log_ugs_max_pkt_size_exceeded (void);
void                            docsis_log_cmts_data_rcvd_before_reg (void);
void                            docsis_log_cm_data_rcvd_before_reg (void);
void                            docsis_log_up_dn_ch_overlap (int dn_ch_id, int up_ch_id);
void                            docsis_log_up_up_ch_overlap (int up_ch1_id, int up_ch2_id);
void                           	docsis_log_undefined_profile (const char* profile_type, const char* profile_name); 
void 							docsis_log_dn_dn_ch_overlap (int dn_ch1_id, int dn_ch2_id);
void 							docsis_log_dnstrm_not_exists (void);
void                            docsis_log_cmts_unexpected_pkt_received (void);
void							docsis_log_upstrm_not_supp (int channel_id, int num_channels, Objid	cm_node_objid);
void							docsis_log_frag_supp_to_str_convert (DocsisT_QoS_Frag frag_type, char * print_array);


#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif /* _DOCSIS_LOG_SUPPORT_H_INCLUDED_ */
