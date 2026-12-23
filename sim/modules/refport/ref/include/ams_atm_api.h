/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/ams_atm_api.h (5098 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of the ATM family's support tier (sim/tools/opnet/census/atm_closure.py).
 */
/* ams_atm_api.h						*/
/* Application Programmer's Interface	*/
/* definitions for the ATM Model Suite.	*/

/****************************************/
/*		Copyright (c) 1986-2008			*/
/*	   by OPNET Technologies, Inc.		*/
/*		(A Delaware Corporation)		*/
/*	7255 Woodmont Av., Suite 250  		*/
/*     Bethesda, MD 20814, U.S.A.       */
/*			All Rights Reserved.		*/
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef	_AMS_ATM_API_H_INCLUDED_
#define _AMS_ATM_API_H_INCLUDED_

#include "ip_rte_v4.h" /* For IPC_SUBINTF_PHYS_INTF	*/

#if defined (__cplusplus)
extern "C" {
#endif

#define	AMSC_CONN_ICI	"atm_conn_ici"


#define	AMSC_CONN_PARAM_MIN_VALUE					101
#define	AMSC_CONN_PARAM_MAX_VALUE					206

#define	AMSC_CONN_PARAM_CONN_STATUS					101
#define AMSC_CONN_PARAM_CONN_TYPE					102
#define	AMSC_CONN_PARAM_CALLING_PARTY_ADDR			103
#define	AMSC_CONN_PARAM_CALLED_PARTY_ADDR			104
#define	AMSC_CONN_PARAM_CALLED_PARTY_SAP			105
#define	AMSC_CONN_PARAM_VPI_VALUE					106
#define	AMSC_CONN_PARAM_VCI_VALUE					107
#define	AMSC_CONN_PARAM_PORT_VALUE					108
#define	AMSC_CONN_PARAM_AAL_TYPE					109
#define	AMSC_CONN_PARAM_AAL_PARAMS_ICIPTR			110
#define	AMSC_CONN_PARAM_QOS_CLASS					111
#define	AMSC_CONN_PARAM_QOS_PARAMS_PTR				112
#define	AMSC_CONN_PARAM_TRAF_CONTRACT_PTR			113
#define	AMSC_CONN_PARAM_AAL_HANDLE_ICIPTR			114
#define	AMSC_CONN_PARAM_VC_HANDLE_ICIPTR			115
#define AMSC_CONN_PARAM_SSCOP_STATUS				116
#define AMSC_CONN_PARAM_STAT_HANDLES				117
#define AMSC_CONN_PARAM_CALLING_PARTY_NODE_OBJID	118
#define AMSC_CONN_PARAM_CALLED_PARTY_NODE_OBJID		119
#define AMSC_CONN_PARAM_CLIENT_REG_STATUS			120
#define AMSC_CONN_PARAM_IN_CHAR_DESC_PTR			121
#define AMSC_CONN_PARAM_OUT_CHAR_DESC_PTR			122
#define AMSC_CONN_PARAM_LOCAL_MINOR_PORT			123
#define AMSC_CONN_PARAM_REMOTE_MINOR_PORT			124

/* These macros are not general connection	*/
/* information, but are implementation		*/
/* specific members.						*/
#define	AMSC_CONN_INFO_CC_TO_APL_STRM				201
#define	AMSC_CONN_INFO_APL_TO_CC_STRM				202
#define AMSC_CONN_INFO_APL_OBJID					203
#define AMSC_CONN_INFO_APL_LAYER_HANDLE				204
#define AMSC_CONN_INFO_CALL_START_TIME				205
#define AMSC_CONN_INFO_SPVX_DEL_TIME				206


/* Invalid values.							*/
#define	AMSC_CONN_HANDLE_NIL				OPC_NIL

/* The ams_atm_conn_create function has been replaced with	*/
/* ams_atm_conn_on_subinterface_create which supports 		*/
/* IP subinterfaces. #define the earlier function to a call	*/
/* to the new function										*/
#define ams_atm_conn_create(atm_conn_handle,dest_addr,dest_sap,src_addr,aal_type,qos_class,aal_params_iciptr,traffic_contract_ptr,qos_params_ptr,sscop_status)\
	ams_atm_conn_on_subinterface_create (atm_conn_handle, dest_addr, dest_sap, IPC_SUBINTF_PHYS_INTF, src_addr, IPC_SUBINTF_PHYS_INTF, aal_type, qos_class, aal_params_iciptr, traffic_contract_ptr, qos_params_ptr, sscop_status)
		
/*** Function Prototypes ****/
ATMC_EXPORT void							
ams_atm_conn_client_register (AtmT_Connection_Handle atm_connection_handle,
	AmsT_Neighbor_Data* nbr_data_ptr);

ATMC_EXPORT Boolean
ams_atm_conn_client_register_status_check (AtmT_Connection_Handle conn_handle);

ATMC_EXPORT	AtmT_Connection_Handle			
ams_atm_conn_handle_create (AmsT_Neighbor_Data* nbr_data_ptr);

ATMC_EXPORT void 							
ams_atm_conn_handle_destroy (AtmT_Connection_Handle atm_conn_handle);

ATMC_EXPORT	void							
ams_atm_conn_on_subinterface_create (AtmT_Connection_Handle atm_conn_handle, 
	int dest_addr, int dest_sap, int dest_minor_port, 
	int src_addr, int src_minor_port, int aal_type, 
	int qos_class, Ici*	aal_params_iciptr, 
	AmsT_Traf_Contract* traffic_contract_ptr, 
	AmsT_QoS_Parms* qos_params_ptr, int sscop_status);

ATMC_EXPORT void 							
ams_atm_control_conn_create  (AtmT_Connection_Handle atm_conn_handle,
	int vpi, int vci, int aal_type, int port, int sscop_status);

ATMC_EXPORT void 							
ams_atm_conn_teardown (AtmT_Connection_Handle atm_conn_handle);

ATMC_EXPORT void 							
ams_atm_conn_data_send (AtmT_Connection_Handle atm_conn_handle, 
	Packet* pkptr);

ATMC_EXPORT void 							
ams_atm_conn_data_send_delayed (AtmT_Connection_Handle atm_conn_handle, 
	Packet* pkptr, double delay);

ATMC_EXPORT void							
ams_atm_cc_notify (AtmT_Connection_Handle, int primitive);

ATMC_EXPORT Compcode 						
ams_atm_conn_param_get (AtmT_Connection_Handle atm_conn_handle,
	int parameter, void* value_ptr);

ATMC_EXPORT Compcode 						
ams_atm_conn_param_set (AtmT_Connection_Handle atm_conn_handle,
	int parameter, ...);

ATMC_EXPORT void 							
ams_atm_conn_info_print (AtmT_Connection_Handle atm_conn_hndl);

ATMC_EXPORT List*							
ams_atm_spvx_list_from_cc_get (Objid module_objid, Objid node_objid);

ATMC_EXPORT Compcode						
ams_atm_conn_handle_first_match (List* conn_handle_list_ptr, int src_addr,
	int dest_addr, int reqd_aal_type, int reqd_qos_class, int reqd_vc_objid, 
	AtmT_Connection_Handle* first_match_ptr, int* list_index_ptr);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif


