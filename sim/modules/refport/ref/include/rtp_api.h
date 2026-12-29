/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/rtp_api.h (2986 bytes). Not our work. Used under the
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

#ifndef _rtp_api_h_
#define _rtp_api_h_

/***** Include files *****/
#include <opnet.h>
#include <oms_qm.h>
#include <gna_sup_lib.h>
#include <rtp_support.h>

#if defined (__cplusplus)
extern "C" {
#endif

/***** Symbolic Constants and Macros ****/
#define		RTPC_SESSION_ESTAB					2001	
#define		RTPC_PACKET_RECEIVED				2002
#define		RTPC_SESSION_CLOSED					2003	

/***** Enumerated Constants *****/

typedef enum
	{
    RtpC_Src_to_Dest,
    RtpC_Dest_to_Src
	} RtpT_Direction;

/***** Data Structures *****/

/** RtpT_Packet_Info: Information passed to the application along with the aplication packet **/
typedef struct
	{
	double 					time_stamp;
	int     				seq_number;
	void*					session_user_data_ptr;
	void*					stream_user_data_ptr;
	RtpT_Session_Handle		session_handle;
	RtpT_Stream_Handle		stream_handle;
	} RtpT_Packet_Info;


/***** Function Declarations *****/

/** Initialization and Registration Functions **/
void						rtp_init ();
void						rtp_service_start ();
void						rtp_app_register (const char* tpal_addr, const char* app_id, Prohandle app_prohndl);


/** Session Related Functions **/
RtpT_Session_Handle 		rtp_session_open (const char*					src_tpal_addr, 
											  const char* 					dest_tpal_addr, 
											  const char* 					app_id, 
											  GnaT_Sup_Protocol 			transport_protocol, 
											  int 							transport_port, 
											  OmsT_Qm_Tos					tos,
											  GnaT_Rsvp_Config_Params*		src_rsvp_params_ptr,
											  GnaT_Rsvp_Config_Params*		dest_rsvp_params_ptr,
											  void* 						session_user_data_ptr);
void						rtp_session_close (RtpT_Session_Handle session_hndl);
RtpT_Session_Handle 		rtp_session_handle_get (Ici* rtp_session_ici_ptr);
void*						rtp_session_user_data_get (RtpT_Session_Handle session_hndl);
Boolean						rtp_session_valid (RtpT_Session_Handle session_hndl);

/** Stream Related Functions **/
RtpT_Stream_Handle 			rtp_stream_create (RtpT_Session_Handle session_hndl, void* stream_user_data, const char* stat_annot_str);
void						rtp_stream_remove (RtpT_Stream_Handle stream_hndl);
void*						rtp_stream_user_data_get (RtpT_Stream_Handle stream_hndl);
Boolean						rtp_stream_valid (RtpT_Stream_Handle stream_hndl);

/** Packet Related Functions **/
void						rtp_pk_send (Packet* app_pk_ptr, RtpT_Stream_Handle stream_hndl, double time_stamp, RtpT_Direction direction);
Packet*						rtp_app_pk_get (Ici* rtp_pk_ici_ptr);
RtpT_Packet_Info*			rtp_pk_info_get (Ici* rtp_pk_ici_ptr);
void						rtp_pk_info_free (RtpT_Packet_Info* pk_info_ptr);


#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif /* for _rtp_api_h_	*/

