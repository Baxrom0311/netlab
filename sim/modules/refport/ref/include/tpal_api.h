/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/tpal_api.h (2881 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/* tpal_api.h: Application Programming  */
/* Interface for transport protocol     */
/* adaptation layer            			*/

/****************************************/
/*      Copyright (c) 1986-2008         */
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250       */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

#ifndef _TPAL_API_H_
#define _TPAL_API_H_

#include <opnet.h>
#include <tpal.h>
#include <oms_qm.h>
#include <rsvp_app_support.h>

#if defined (__cplusplus)
extern "C" {
#endif
/* Tpal module info */
typedef struct
	{
	Objid	tpal_objid;
	} TpalT_Info;


/* Enum types for session statuses */
typedef enum
	{
	TpalC_Session_Estab = 0,
	TpalC_Session_Closed,
	TpalC_Session_Aborted,
	TpalC_Session_Status_Invalid	
	} TpalT_Status;

/*** TPAL API function Prototypes ***/
Ici* 			tpal_session_open_passive_v2 (Objid my_node_objid, int local_port, char* protocol, 
								   char* service_name, void* app_id_ptr, 
								   GnaT_Rsvp_Config_Params* rsvp_params_ptr,
								   OmsT_Qm_Tos tos, int appl_type);

Ici* 			tpal_session_open_active_v2 (Objid my_node_objid, char* remote_address, int remote_port, char* protocol, 
								   char* service_name, void* app_id_ptr, 
								   GnaT_Rsvp_Config_Params* rsvp_params_ptr,
								   OmsT_Qm_Tos tos, int appl_type);

Ici* 			tpal_session_open_passive (Objid my_node_objid, int local_port, const char * protocol, 
								   const char* service_name, void* app_id_ptr, 
								   GnaT_Rsvp_Config_Params* rsvp_params_ptr,
								   OmsT_Qm_Tos tos);

Ici* 			tpal_session_open_active (Objid my_node_objid, const char* remote_address, int remote_port, const char* protocol, 
								   const char* service_name, void* app_id_ptr, 
								   GnaT_Rsvp_Config_Params* rsvp_params_ptr,
								   OmsT_Qm_Tos tos);

void  			tpal_session_close (Objid my_node_objid);

void  			tpal_session_abort  (Objid my_node_objid);

void  			tpal_service_register (Objid my_node_objid, const char* protocol, 
									const char* service_name, int port, double popularity);
	
TpalT_Status 	tpal_session_status_get (void);

char*  			tpal_name_get (Objid my_node_objid);

Objid 			tpal_objid_discover (Objid my_node_objid);

TpalT_Trans_Rec*   tpal_api_trans_rec_from_name (const char* protocol_name, List* transport_lptr);
char*              tpal_api_serv_select (TpalT_Trans_Rec* trans_rec_ptr, const char* host_class, 
	const char* service, TpalT_Port port, char* tpal_addr, const char* protocol_name);

/* Support Function Prototypes */
void				tpal_support_warn 		  (const char* msg);
void				tpal_support_error 		  (const char* msg1, const char* msg2, const char* msg3);

#if defined (__cplusplus)
}  /* extern "C" { */
#endif

#endif /* #ifndef _TPAL_API_H_ */ 




