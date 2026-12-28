/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/gna_sup_conn_api.h (4231 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/** gna_sup_conn_api.h               **/

/**	This file contains data type, macro	 **/
/**	and function definitions used by     **/
/** GNA Connection Support Package.		 **/

/****************************************/
/*       Copyright (c)  2001-2008       */
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)       */
/*   7255 Woodmont Av., Suite 250       */
/*     Bethesda, MD 20814, U.S.A.       */
/*         All Rights Reserved.         */
/****************************************/

#ifndef	_GNA_SUP_CONN_API_H_INCLUDED_
#define _GNA_SUP_CONN_API_H_INCLUDED_


/***** Include Files *****/
#include <opnet.h>
#include <oms_qm.h>
#include <gna_sup_lib.h>
#include <tpal_api.h>

#if defined (__cplusplus)
extern "C" {
#endif


/*----- Macro Definitions  -----------------*/
#define			GnaC_Conn_Estab				21
#define			GnaC_Conn_Closed			31
#define			GnaC_Conn_Aborted			41
#define			GnaC_Conn_FIN_RCVD			51

/*----- Enumerated Constants ----------------*/

typedef enum
	{
    GnaC_Src_to_Dest,
    GnaC_Dest_to_Src
	} GnaT_Conn_Direction;

/*----- Data Structure Definitions  -----------------*/

/* Type Definition */ 
typedef  struct _GnaT_Conn_Info_Shell* 			GnaT_Conn_Handle;
typedef  struct _GnaT_Mcast_Conn_Info_Shell* 	GnaT_Mcast_Conn_Handle;

/* GnaT_Passive_Conn_Params : Contains specifications for opening   */
/* a passive connection												*/
typedef struct
    {
    GnaT_Sup_Protocol      		transport_protocol;
	int							transport_port;
	OmsT_Qm_Tos					tos;
	GnaT_Rsvp_Config_Params* 	rsvp_params_ptr;
	} GnaT_Passive_Conn_Params; 


/* GnaT_Active_Conn_Params : Contains specifications for opening    */
/* an active connection												*/
typedef struct
    {
    GnaT_Sup_Protocol      		transport_protocol;
	int							transport_port;
	OmsT_Qm_Tos					tos;
	GnaT_Rsvp_Config_Params* 	rsvp_params_ptr;
    } GnaT_Active_Conn_Params; 

/*-----SECTION-ECP (Externally Callable Procedures) -----------------*/

Compcode			gna_sup_conn_open_passive 		(const char* tpal_addr, GnaT_Passive_Conn_Params* passive_conn_params_ptr);

GnaT_Conn_Handle	gna_sup_conn_open_active 		(const char* 				src_tpal_addr, 
													 const char* 				dest_tpal_addr, 
													 GnaT_Active_Conn_Params* 	active_conn_params_ptr, 
													 const char* 				conn_tag);

Compcode	gna_sup_conn_close 						(GnaT_Conn_Handle conn_hndl);
Compcode	gna_sup_conn_abort 						(GnaT_Conn_Handle conn_hndl);
Compcode	gna_sup_conn_half_close					(GnaT_Conn_Handle conn_hndl, GnaT_Conn_Direction direction);

Boolean		gna_sup_conn_hndl_valid 				(GnaT_Conn_Handle conn_hndl);
Boolean		gna_sup_conn_estab_check 				(GnaT_Conn_Handle conn_hndl);
const char*	gna_sup_conn_src_tpal_addr_get 			(GnaT_Conn_Handle conn_hndl);
const char*	gna_sup_conn_dest_tpal_addr_get 		(GnaT_Conn_Handle conn_hndl);
void		gna_sup_conn_pk_send 					(Packet* pk_ptr, GnaT_Conn_Handle conn_hndl, GnaT_Conn_Direction direction);

void		gna_sup_conn_feedback_register 		  	(GnaT_Conn_Handle conn_hndl, Prohandle reg_prohndl, void* user_data_ptr);
void		gna_sup_conn_feedback_register_specific	(GnaT_Conn_Handle conn_hndl, Prohandle reg_prohndl, void* user_data_ptr, int code);
void		gna_sup_conn_feedback_deregister	  	(GnaT_Conn_Handle conn_hndl, Prohandle dereg_prohndl);
void		gna_sup_conn_feedback_deregister_specific	  	(GnaT_Conn_Handle conn_hndl, Prohandle dereg_prohndl, int code);
Boolean		gna_sup_conn_feedback_register_check  	(GnaT_Conn_Handle conn_hndl, Prohandle reg_prohndl);

void		gna_sup_conns_in_htable_tear_down     	(PrgT_String_Hash_Table* conns_htable_ptr, Boolean connections_abort, Boolean deregister);

/*** Multicast Support ***/
Compcode				gna_sup_conn_mcast_support 			(const char* node_tpal_addr, int transport_port);
Packet*					gna_sup_conn_mcast_pk_get 			(Ici* mcast_conn_estab_ici_ptr);
GnaT_Mcast_Conn_Handle	gna_sup_conn_mcast_conn_hndl_get 	(Ici* mcast_conn_estab_ici_ptr);
void					gna_sup_conn_mcast_pk_send 			(Packet* pk_ptr, GnaT_Mcast_Conn_Handle mcast_conn_hndl);
Compcode				gna_sup_conn_mcast_close 			(GnaT_Mcast_Conn_Handle mcast_conn_hndl);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif /* _GNA_SUP_CONN_API_H_INCLUDED_ */

























