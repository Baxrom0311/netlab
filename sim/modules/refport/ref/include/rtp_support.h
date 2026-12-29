/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/rtp_support.h (7036 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of sna_host, taken in by the bulk import (sim/tools/opnet/bulk_import.py).
 */
/* rtp_api.h: Definitions and declarations for theP  model */

/****************************************/
/*		Copyright (c) 2004-2008			*/
/*	   by OPNET Technologies, Inc.		*/
/*		(A Delaware Corporation)		*/
/*	3400 International Drive,  N.W.		*/
/*		Washington, D.C., U.S.A.		*/
/*		   All Rights Reserved.			*/
/****************************************/

#ifndef _rtp_support_h_
#define _rtp_support_h_

/***** Include files *****/
#include <opnet.h>
#include <oms_qm.h>
#include <gna_sup_lib.h>
#include <gna_sup_process_support.h>
#include <gna_sup_conn_api.h>
#include <oms_dim_stat_support.h>
#include <oms_tan.h>

#if defined (__cplusplus)
extern "C" {
#endif

/***** Symbolic Constants and Macros ****/
#define		RTPC_SESSION_OPEN					1001	
#define		RTPC_SESSION_OPEN_SRC				1002	
#define		RTPC_SESSION_OPEN_DEST				1003	
#define		RTPC_SESSION_OPEN_SRC_MCAST			1004	
#define		RTPC_SESSION_OPEN_DEST_MCAST		1005	
#define		RTPC_SESSION_CLOSE					1006	
#define		RTPC_PACKET_SEND					1007

#define		RTPC_MAX_SEQ_START_NUM				1000000000

#define		RTPC_MCAST_APP_ID					2

/* Type Definition */
#define  	RtpT_Session_Handle                 RtpT_Session_Info_Shell*
#define  	RtpT_Stream_Handle                  RtpT_Stream_Info_Shell*

/***** Enumerated Constants *****/
typedef enum
	{
    RtpC_Client_Src,
    RtpC_Client_Dest,
    RtpC_Client_Src_Mcast,
    RtpC_Client_Dest_Mcast
	} RtpT_Client_Type;


/***** Data Structures *****/

/** RtpT_Local_Stathandles: Stathandles for local RTP statistics **/
typedef struct
	{
	OmsT_Dim_Stat_Handle	delay_lstathndl;
	OmsT_Dim_Stat_Handle	delay_variance_lstathndl;
	OmsT_Dim_Stat_Handle	jitter_lstathndl;
	OmsT_Dim_Stat_Handle	traf_sent_pps_lstathndl;
	OmsT_Dim_Stat_Handle	traf_sent_bps_lstathndl;
	OmsT_Dim_Stat_Handle	traf_rcvd_pps_lstathndl;
	OmsT_Dim_Stat_Handle	traf_rcvd_bps_lstathndl;
	} RtpT_Local_Stathandles;

/** RtpT_Global_Stathandles: Stathandles for global RTP statistics **/
typedef struct
	{
	OmsT_Dim_Stat_Handle	delay_gstathndl;
	OmsT_Dim_Stat_Handle	delay_variance_gstathndl;
	OmsT_Dim_Stat_Handle	jitter_gstathndl;
	OmsT_Dim_Stat_Handle	traf_sent_pps_gstathndl;
	OmsT_Dim_Stat_Handle	traf_sent_bps_gstathndl;
	OmsT_Dim_Stat_Handle	traf_rcvd_pps_gstathndl;
	OmsT_Dim_Stat_Handle	traf_rcvd_bps_gstathndl;
	} RtpT_Global_Stathandles;

//** RtpT_Session_Info: Information associated with a single stream **/
typedef struct 
	{
	char*						src_tpal_addr;
	char*						dest_tpal_addr;
	char*						app_id;
	GnaT_Sup_Protocol			transport_protocol;
	int							transport_port;
	OmsT_Qm_Tos					tos;
	GnaT_Rsvp_Config_Params* 	src_rsvp_params_ptr;
	GnaT_Rsvp_Config_Params* 	dest_rsvp_params_ptr;
	Prohandle					src_cli_prohndl;
	Prohandle					dest_cli_prohndl;
	Prohandle					src_app_prohndl;
	Prohandle					dest_app_prohndl;
	Objid						src_module_id;
	Objid						dest_module_id;
	GnaT_Conn_Handle			conn_hndl;
	GnaT_Mcast_Conn_Handle		mcast_conn_hndl;
	void*						user_data_ptr;
	} RtpT_Session_Info;

/** RtpT_Session_Info_Shell: Thin shell around the Session Information 	**/
/* to check for validity of Session Handles before using them.     		**/
typedef struct 
	{
	RtpT_Session_Info*	session_info_ptr;
	} RtpT_Session_Info_Shell;

/** RtpT_Prev_Packet_Info: Information about the last packet received   **/
/** on a node which is used for computing jitter, out-of-order sequence **/
/** lost packets, etc													**/
typedef struct
	{
	double		time_stamp;
	int			seq_number;
	double		time_rcvd;	
	} RtpT_Prev_Packet_Info;

/** RtpT_Stream_Info: Information associated with a single stream **/
typedef struct 
	{
	int     					next_seq_num_src;
	int     					next_seq_num_dest;
	RtpT_Session_Handle			session_handle;
	char*						stat_annot_str;
	RtpT_Local_Stathandles* 	src_lstathndls_ptr;	
	RtpT_Local_Stathandles* 	dest_lstathndls_ptr;
	RtpT_Prev_Packet_Info*		src_prev_pk_info_ptr;
	RtpT_Prev_Packet_Info*		dest_prev_pk_info_ptr; 
	GnaT_Sup_Stat_Data*			src_delay_stat_data_ptr;
	GnaT_Sup_Stat_Data*			dest_delay_stat_data_ptr; 
	int							in_use_count;
	Boolean						marked_for_freeing;
	void*						user_data_ptr;
	} RtpT_Stream_Info;	

/** RtpT_Stream_Info_Shell: Thin shell around the Stream Information **/
/* to check for validity of Stream Handles before using them.    **/
typedef struct 
	{
	RtpT_Stream_Info*	stream_info_ptr;
	} RtpT_Stream_Info_Shell;

/** RtpT_Header_Info: Information carried in the header of the RTP packet **/
typedef struct 
	{
	double 				time_stamp;
	int     			seq_number;
	RtpT_Stream_Handle	stream_handle;
	int					in_use_count;
	} RtpT_Header;	

/** RtpT_Session_Mgr_to_Cli_Argmem: Argument memory passed vy session manager **/
/** to session cli when it is created and invoked							  **/
typedef struct 
	{
	RtpT_Client_Type			client_type;	
	RtpT_Session_Handle			session_handle;
	PrgT_String_Hash_Table*		mcast_lstathandles_htable_ptr;
	} RtpT_Session_Mgr_to_Cli_Argmem;	


/***** Function Declarations *****/

/* Gloab Data Management Functins */
PrgT_String_Hash_Table*			rtp_session_mgr_htable_get ();
PrgT_String_Hash_Table*			rtp_app_proc_htable_get ();
PrgT_String_Hash_Table*			rtp_module_htable_get ();
Prohandle						rtp_app_register_lookup (const char* tpal_addr, const char* app_id);

/* Session Related Functions */
Ici*							rtp_session_ici_create (RtpT_Session_Handle 		session_hndl);
RtpT_Session_Handle				rtp_session_hndl_create (const char*				src_tpal_addr, 
														 const char* 				dest_tpal_addr, 
														 const char* 				app_id, 
														 GnaT_Sup_Protocol 			transport_protocol, 
														 int 						transport_port, 
														 OmsT_Qm_Tos				tos,
														 GnaT_Rsvp_Config_Params*	src_rsvp_params_ptr,
														 GnaT_Rsvp_Config_Params*	dest_rsvp_params_ptr,
														 void* 						session_user_data_ptr);
void							rtp_session_handle_free (RtpT_Session_Handle session_hndl);

/* Stream Related Functions */
void							rtp_stream_handle_free (RtpT_Stream_Handle stream_hndl);

/* Packet Related Functions */
Ici*							rtp_pk_send_ici_create (Packet* app_pk_ptr, RtpT_Stream_Handle stream_hndl, double time_stamp);

/*** Multicast Support Functions **/
void							rtp_mcast_cli_spawn (RtpT_Client_Type client_type, PrgT_String_Hash_Table* mcast_lstathandles_htable_ptr);

/*** Utility Functions ***/
RtpT_Session_Mgr_to_Cli_Argmem*		rtp_mgr_to_cli_argmem_create (RtpT_Client_Type 			client_type, 
																  RtpT_Session_Handle 		session_hndl, 
																  PrgT_String_Hash_Table* 	mcast_lstathandles_htable_ptr);

void								rtp_mgr_to_cli_argmem_free (RtpT_Session_Mgr_to_Cli_Argmem* mgr_to_cli_argmem_ptr);

/* Statistics Related Functions */
void							rtp_lstats_reg_src_and_dest (RtpT_Stream_Handle stream_hndl);
void							rtp_lstats_reg (Objid module_objid, RtpT_Local_Stathandles* lstathndls_ptr, const char* lstat_annot_str);

/*** Functions for reading simulation attributes ***/
Boolean							rtp_api_safe_mode_enabled ();

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif /* for _rtp_support_h_	*/

