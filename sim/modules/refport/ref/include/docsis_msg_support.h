/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/docsis_msg_support.h (5002 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of docsis_cmts, taken in by the bulk import (sim/tools/opnet/bulk_import.py).
 */
/* docsis_log_support.h					*/
/* Definitions of functions to handle 	*/
/* frames for docsis model.				*/

/****************************************/
/*  	Copyright (c) 1987-2008       */
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef	_DOCSIS_MSG_SUPPORT_H_INCLUDED_
#define _DOCSIS_MSG_SUPPORT_H_INCLUDED_

/* Include directives.			*/
#include "opnet.h"
#include <stdio.h>
#include <stdarg.h>
#include <docsis_qos.h>

#if defined (__cplusplus)
extern "C" {
#endif

/** Function prototypes.	**/
DocsisT_MAC_Header*				docsis_msg_mac_hdr_alloc (void);
DocsisT_MAC_Header*				docsis_msg_mac_hdr_create (
	                                   DocsisT_Frame_Cntrl_Parm fc_param,
	                                   int mac_parm, int len_sid,
	                                   DocsisT_TLV_Array* ehdr_tlv_array);
DocsisT_MAC_Header*				docsis_msg_mac_hdr_copy (
	                                   DocsisT_MAC_Header* mac_hdr_ptr);
void                            docsis_msg_ehdr_copy (DocsisT_TLV_Array* from_ehdr_ptr,
	                                   DocsisT_TLV_Array* to_ehdr_ptr);
void							docsis_msg_mac_hdr_dealloc (DocsisT_MAC_Header* docsis_mac_hdr_ptr);
DocsisT_Mgmt_Msg_Header*		docsis_msg_mgmt_hdr_mem_alloc (void);
DocsisT_Mgmt_Msg_Header*		docsis_msg_mgmt_hdr_create (int dest_addr,
	                                   int src_addr, int msg_type, int ch_id);
DocsisT_Mgmt_Msg_Header*		docsis_msg_mgmt_hdr_copy (
	                                   DocsisT_Mgmt_Msg_Header* hdr_ptr);
void							docsis_msg_mgmt_hdr_dealloc (
	                                   DocsisT_Mgmt_Msg_Header* hdr_ptr);
Packet*							docsis_msg_ucd_create (int station_address, int ch_id);
int								docsis_cmts_send_ucd (Prohandle child_prohandle,
	                                   int station_address, int up_ch_id, int dn_ch_id);
Packet*							docsis_msg_sync_create (int station_address);
int								docsis_cmts_send_sync (Prohandle  child_prohandle,
	                                   int station_address, int dn_ch_id);
void							docsis_cmts_send_data (Packet* pdu_ptr,
	                                   Prohandle child_prohandle,
	                                   int dest_addr, int src_addr);
Packet*							docsis_msg_cm_create_frag_data_pkt (Packet* pdu_ptr,
	                                   int source_addr, int dest_address,
	                                   DocsisT_TLV_Array* tlv_array, DocsisT_Ucd* ucd);
Packet*							docsis_msg_rng_rsp_create (int cm_sid,
	                                   double pk_delay,
	                                   int station_addr, int ch_id);
int								docsis_msg_cmts_send_rng_rsp (
	                                   Prohandle child_prohandle, int sid,
	                                   double pk_delay, int station_address, int up_ch_id, int dn_ch_id);
DocsisT_MAP*					docsis_map_mem_alloc (void);
void							docsis_msg_map_free (DocsisT_MAP*  map_ptr);
void							docsis_map_copy (DocsisT_MAP* from_map_ptr,
	                                   DocsisT_MAP* to_map_ptr);
Packet*							docsis_cmts_create_init_map (int station_address,
	                                   double last_ack_time, double map_end_time,
	                                   double slot_offset, int ch_id);
Packet* 						docsis_cmts_create_map (int station_address,
	                                   DocsisT_Lev_Data* ld_ptr, int ch_id);
int								docsis_cmts_send_init_map (Prohandle child_prohandle,
	                                   int station_address, double last_ack_time,
	                                   double map_end_time, double slot_offset, int up_ch_id, int dn_ch_id);
int								docsis_cmts_send_map (Prohandle child_prohandle,
	                                   int station_address,
	                                   DocsisT_Lev_Data* ld_ptr, int up_ch_id, int dn_ch_id);

DocsisT_Mgmt_Msg_Header*		docsis_msg_mng_header_access (Packet* packet_ptr);

void							docsis_msg_send_data (Packet* pdu_ptr,
	                                   Prohandle child_prohandle, int dest_addr,
	                                   int src_addr, char* phs_profile_name_ptr, int up_ch_id, int dn_ch_id);
Packet*							docsis_msg_req_create (int station_address,
	                                   int station_SID, int req_size, int req_type, int request_size,
	                                   DocsisT_Ucd* ucd_ptr);

Packet*							docsis_msg_create_data_pdu (int dest_addr, int src_addr, int ch_id, Packet* payload_pkptr);
Packet*							docsis_msg_create_data_mac_pkt (DocsisT_Frame_Cntrl_Parm fc_param, int len_sid, Packet* pdu_ptr);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif /* _DOCSIS_MSG_SUPPORT_H_INCLUDED_ */
