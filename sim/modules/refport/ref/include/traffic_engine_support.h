/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/traffic_engine_support.h (7864 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of traffic_engine, taken in by the bulk import (sim/tools/opnet/bulk_import.py).
 */
/** traffic_engine_support.h                 **/

/**	This file data type definitions and	 **/
/**	macro definitions used by the        **/
/** Traffic Engine Package.		     	 **/

/****************************************/
/*       Copyright (c)  2001-2008       */
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)       */
/*   7255 Woodmont Av., Suite 250       */
/*     Bethesda, MD 20814, U.S.A.       */
/*         All Rights Reserved.         */
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef			   		__TRAFFIC_ENGINE_SUPPORT_H__
#define		     		__TRAFFIC_ENGINE_SUPPORT_H__

/* Included libraries.	*/
#include <tpal_api.h>
#include <oms_qm.h>
#include "oms_dim_stat_support.h"
 
#if defined (__cplusplus)
extern "C" {
#endif

/* This is used in gna_clsvr_mgr to register the service with TPAL */
#define APPL_TYPE_TRAFFIC_ENGINE		1111

/* Specifies the options for opening the connections for the Traffic Agent */
#define TrafC_Engine_Port				1000
#define TrafC_Engine_Popularity			10

/* Used by the Traffic Agent to differentitate Request and Response */
#define TrafC_Engine_Request 			100
#define TrafC_Engine_Response			200

/* Used by the api functions and the te_agent to specify code for self & process intrpts */
#define TrafC_Engine_Request_Send				001
#define TrafC_Engine_Conn_Close					002
#define TrafC_Engine_Conn_Open					003
#define TrafC_Engine_Traf_Generate				004
#define TrafC_Engine_Request_Passive_TCP		005
#define TrafC_Engine_Request_Passive_UDP		006
#define TrafC_Engine_Request_Passive_DDP 		007
#define TrafC_Engine_Request_Passive_FC_TRANS	010

/* Flag to set or access the entry in the static list of agent name-prohandle pairs */
/* To do: hash tabel instead of the list */
#define TrafC_Engine_Access				000
#define TrafC_Engine_Set				001
	
/* Flag to indicate which type of stats to register */
#define TrafC_Engine_Request_Side		000
#define TrafC_Engine_Response_Side		001

/* Bitsets for checking transport modules */
#define 	TrafC_Engine_TCP_Module_Exists			(1<<0)
#define	 	TrafC_Engine_UDP_Module_Exists			(1<<1)
#define		TrafC_Engine_TPAL_Module_Exists			(1<<2)
#define		TrafC_Engine_FC_TRANS_Module_Exists		(1<<3)

/* Type Definition */ 
typedef  struct _TrafT_Engine_Conn_Info* 	TrafT_Engine_Conn_Handle;

/* Used the structure 'TrafT_Engine_Session_Data'*/
typedef enum
	{
	TrafC_Engine_Passive_Agent = 0,
	TrafC_Engine_Active_Agent
	} TrafT_Engine_Session_Data_Identifier;

/* Possible transports */
typedef enum
	{
	TrafC_Engine_TCP =0,
	TrafC_Engine_UDP,
	TrafC_Engine_DDP,
	TrafC_Engine_FC_TRANS,
	TrafC_Engine_Transport_Unknown
	} TrafT_Engine_Transport;

/* TrafT_Engine_Session_Data: Used for commn between the te_agent and the tpal 		    					 */
/* Used in ICI for self intrpts in the agent, to differentiate which end of the connction we are			 */
/* For active connctions, we want tpal to associate phase_ptr (which has the session_ici_ptr also)with 		 */
/* the session data																							 */
/* For passive conncs, we want tpal to associate the session_ici_ptr of agent-tpal with the session data	 */
/* Since intrpt types are same for active and passive, we rely on this session data retrived from the intrpt */
/* We also store our type - active or passive so that when we identify ourselves after a self intrpt		 */
typedef struct 
	{
	void*									data_ptr;
	TrafT_Engine_Transport					transport_protocol_type;
    Prohandle                   			agent_prohandle;
	TrafT_Engine_Session_Data_Identifier	session_data_identifier;
	} TrafT_Engine_Session_Data;

/*  TrafT_Engine_Request: Used fro specifying the Request Parameters */
typedef struct
	{
	OmsT_Dist_Handle 	req_size_handle;
	char				req_size_dist_str [128];
	OmsT_Dist_Handle 	rate_handle;
	char				rate_dist_str [128];
	int 				num_requests;
	} TrafT_Engine_Request;

/*  TrafT_Engine_Response: Used for specifying the Response Parameters */
typedef struct
	{
	OmsT_Dist_Handle 	resp_size_handle;
	char				resp_size_dist_str [128];
	} TrafT_Engine_Response;

/* TrafT_Engine_Statistics: Used for holding the statistics handles */
typedef struct
	{
	char					app_name[128];
	char					oms_stat_annotn_string[128];
	OmsT_Dim_Stat_Handle	traffic_sent_A_pps_dim_stathandle;	/* packets/sec 	*/
	OmsT_Dim_Stat_Handle	traffic_sent_A_bps_dim_stathandle;	/* bytes/sec	*/
	OmsT_Dim_Stat_Handle	traffic_sent_B_pps_dim_stathandle;
	OmsT_Dim_Stat_Handle	traffic_sent_B_bps_dim_stathandle;
	OmsT_Dim_Stat_Handle	traffic_recvd_A_pps_dim_stathandle;
	OmsT_Dim_Stat_Handle	traffic_recvd_A_bps_dim_stathandle;
	OmsT_Dim_Stat_Handle	traffic_recvd_B_pps_dim_stathandle;
	OmsT_Dim_Stat_Handle	traffic_recvd_B_bps_dim_stathandle;
	OmsT_Dim_Stat_Handle	resp_time_A_dim_stathandle;
	
	} TrafT_Engine_Statistics;
	
	

/* TrafT_Engine_Agent_Map: List entry for mapping the process handle of the agent to its node */
typedef struct
	{
	char* 		agent_tpal_address;			/* we need a tpal address here..*/
	Prohandle 	agent_prohandle;
	} TrafT_Engine_Agent_Map;

/*  TrafT_Engine_Phase_State: State maintained in the agent about the phase */
typedef struct
	{
	int req_count;
	int resp_count;
	} TrafT_Engine_Phase_State;

/* TrafT_Engine_Conn_Info: Handle used by the agent to identify the connection */
typedef struct _TrafT_Engine_Conn_Info
	{
	char*							src_address;
	char*							dest_address;
	Ici*							src_session_ici_ptr;
	Ici*							dest_session_ici_ptr;
	struct _TrafT_Engine_Phase*		phase_ptr;
	} TrafT_Engine_Conn_Info;

/* TrafT_Engine_Bgutil_Params: Parameters for generating Background traffic */ 	
typedef struct
	{
	OmsT_Bgutil_Pdf 	req_size_pdf;
	double				req_size_mean;
	double				req_size_variance;
	OmsT_Bgutil_Pdf		resp_size_pdf;
	double				resp_size_mean;
	double				resp_size_variance;
	double				rate_mean;
	} TrafT_Engine_Bgutil_Params;
	
/* TrafT_Engine_Phase: Stores the complete description of a single Phase */
typedef struct _TrafT_Engine_Phase
	{
	char* 								src_address;
	char* 								dest_address;
	Objid								src_objid;
	Objid								dest_objid;
	double								start_time;
	double								end_time;
	int									tos;
	double								traffic_mix;
	TrafT_Engine_Transport				transport_protocol;
	TrafT_Engine_Request* 				req_spec_ptr;
	TrafT_Engine_Response* 				resp_spec_ptr;
	TrafT_Engine_Conn_Handle			conn_handle;
	TrafT_Engine_Phase_State*	        phase_state_ptr;
	TrafT_Engine_Statistics*			stats_ptr;
	TrafT_Engine_Bgutil_Params*			bgutil_params_ptr;
	Evhandle							next_scheduled_evhandle;
	} TrafT_Engine_Phase;

/*** Function Definitions ***/

/* API Functions */
void 					traf_engine_traffic_generate (TrafT_Engine_Phase* phase_ptr);
void					traf_engine_request_passive (int protocol);
Objid					traf_engine_tpal_module_id_get (Objid  node_objid);
Objid					traf_engine_tcp_module_id_get (Objid  node_objid);
char*					traf_engine_tpal_addr_get (Objid  tpal_module_id);
int						traf_engine_transports_check (Objid  node_objid);
Boolean 				traf_engine_module_check(Objid node_objid, char *module_name);


/* Traffic Engine Functions */
void 					traf_engine_print_error (const char* err_string);
int 					traf_engine_agent_map_compare (const void* ptr1, const void* ptr2);
Boolean 				traf_engine_agent_access (Prohandle* agent_prohandle_ptr, char* agent_tpal_address, int set_flag);
TrafT_Engine_Phase* 	traf_engine_simple_pkt_phase_field_copy (TrafT_Engine_Phase* phase_ptr, int size);
void 					traf_engine_simple_pkt_phase_field_destroy (TrafT_Engine_Phase *phase_ptr);
Boolean 				traf_engine_intrpt_is_for_traf_engine (Ici* intrpt_ici_ptr);
void					traf_engine_redirect_intrpt_to_traf_engine (Ici* intrpt_ici_ptr);
void					traf_engine_abort_log_write ();

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif	/**__TRAFFIC_ENGINE_SUPPORT_H__**/
