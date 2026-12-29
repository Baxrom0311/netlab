/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/applications/traffic_engine.pr.c (56691 bytes, 1532 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 * Taken in by the bulk import (sim/tools/opnet/bulk_import.py) for traffic_engine.
 */
/* Process model C form file: traffic_engine.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char traffic_engine_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_runsim 7 6B12F4E0 6B12F4E0 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                 ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

/* Included Header Files */
#include "traffic_engine_support.h"

/***** Macro definitions *****/
#define CONN_ALREADY_CLOSED   -2.0

/*** Transition Conditions ***/

/* TPAL Specific Transitions */
#define ESTAB		    (intrpt_type == OPC_INTRPT_REMOTE && intrpt_code == TPALC_EV_CONF_OPEN)
#define FIN_RECV	    (intrpt_type == OPC_INTRPT_REMOTE && intrpt_code == TPALC_EV_IND_FIN_RECEIVE)
#define CLOSED			(intrpt_type == OPC_INTRPT_REMOTE && intrpt_code == TPALC_EV_IND_CLOSE)		
#define PKT_RECV        (intrpt_type == OPC_INTRPT_STRM)
#define OPEN_IND   		(intrpt_type == OPC_INTRPT_REMOTE && intrpt_code == TPALC_EV_IND_OPEN)
#define ABORT			(intrpt_type == OPC_INTRPT_REMOTE && intrpt_code == TPALC_EV_IND_ABORT)
/* Application Specific Transitions */
#define REQUEST_PASSIVE 	(intrpt_type == OPC_INTRPT_PROCESS && (REQ_TYPE_TCP || REQ_TYPE_UDP || REQ_TYPE_DDP || REQ_TYPE_FC_TRANS))
#define REQ_TYPE_TCP		(intrpt_code == TrafC_Engine_Request_Passive_TCP)
#define REQ_TYPE_UDP		(intrpt_code == TrafC_Engine_Request_Passive_UDP)
#define REQ_TYPE_DDP		(intrpt_code == TrafC_Engine_Request_Passive_DDP)
#define REQ_TYPE_FC_TRANS	(intrpt_code == TrafC_Engine_Request_Passive_FC_TRANS)
#define TRAFFIC_GEN     	(intrpt_type == OPC_INTRPT_PROCESS && intrpt_code == TrafC_Engine_Traf_Generate)
#define APP_REQUEST	    	(REQUEST_PASSIVE || TRAFFIC_GEN)

/* Self Generated Transitions */
#define	CONN_OPEN_REQ			(intrpt_type == OPC_INTRPT_SELF && intrpt_code == TrafC_Engine_Conn_Open)
#define CONN_CLOSE		    (intrpt_type == OPC_INTRPT_SELF && intrpt_code == TrafC_Engine_Conn_Close)
#define REQ_SEND    	    (intrpt_type == OPC_INTRPT_SELF && intrpt_code == TrafC_Engine_Request_Send)


/***** Function Declarations *****/
static Boolean		traf_engine_agent_register ();
static void 		traf_engine_register_stats (TrafT_Engine_Phase *phase_ptr, int flag);
static Boolean		traf_engine_service_request_passive ();
static void			traf_engine_service_request_generate (Ici* intrpt_ici_ptr);
static Boolean		traf_engine_open_process (Ici* intrpt_ici_ptr);
static void			traf_engine_estab_process (Ici*intrpt_ici_ptr);
static void			traf_engine_process_request (Ici* intrpt_ici_ptr, TrafT_Engine_Phase* my_phase_ptr, Packet* recvd_pk_ptr);
static void			traf_engine_process_response (Ici* intrpt_ici_ptr, TrafT_Engine_Phase* my_phase_ptr, Packet* recvd_pk_ptr);
static void			traf_engine_create_and_send_response (TrafT_Engine_Phase* my_phase_ptr, Packet *recvd_pk_ptr);
static void 		traf_engine_initiate_close (Ici* intrpt_ici_ptr);
static void 		traf_engine_respond_to_close (Ici* intrpt_ici_ptr);
static void 		traf_engine_respond_to_abort (Ici* intrpt_ici_ptr);
static void			traf_engine_dismantle_connection (Ici* intrpt_ici_ptr);
static void			traf_engine_send_request (TrafT_Engine_Phase* my_phase_ptr);
static double		traf_engine_inter_req_time_get (OmsT_Dist_Handle rate_handle, double traffic_mix);
static double		traf_engine_inter_req_time_get (OmsT_Dist_Handle rate_handle, double traffic_mix);
static void			traf_engine_next_request_schedule (TrafT_Engine_Phase*	my_phase_ptr, Ici* traf_engine_self_ici_ptr);
static void			traf_engine_final_response_check (TrafT_Engine_Phase*	phase_ptr);
static Boolean		traf_engine_transport_int_to_str (TrafT_Engine_Transport request_transport_type, char *transport_protocol);
static void 		traf_engine_unexpected_intrpt (void);



/* End of Header Block */

#if !defined (VOSD_NO_FIN)
#undef	BIN
#undef	BOUT
#define	BIN		FIN_LOCAL_FIELD(_op_last_line_passed) = __LINE__ - _op_block_origin;
#define	BOUT	BIN
#define	BINIT	FIN_LOCAL_FIELD(_op_last_line_passed) = 0; _op_block_origin = __LINE__;
#else
#define	BINIT
#endif /* #if !defined (VOSD_NO_FIN) */



/* State variable definitions */
typedef struct
	{
	/* Internal state tracking for FSM */
	FSM_SYS_STATE
	/* State Variables */
	Objid	                  		my_module_id                                    ;
	Objid	                  		my_node_id                                      ;
	char*	                  		my_tpal_address                                 ;
	double	                 		inter_req_time                                  ;
	} traffic_engine_state;

#define my_module_id            		op_sv_ptr->my_module_id
#define my_node_id              		op_sv_ptr->my_node_id
#define my_tpal_address         		op_sv_ptr->my_tpal_address
#define inter_req_time          		op_sv_ptr->inter_req_time

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	traffic_engine_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((traffic_engine_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static Boolean
traf_engine_agent_register ()
	{
	int transports_status;
	int ret_val =OPC_FALSE;
	
	/* This function registers the agent on the node */
	FIN (traf_engine_agent_register (void));
		
	/* If there is no TPAL or TCP modules in this node, return an error */
	if (traf_engine_tpal_module_id_get (my_node_id) == OPC_OBJID_INVALID)
		{
		ret_val = OPC_FALSE;
		}

	/* Get the existing transport modules on this node */
	transports_status =  traf_engine_transports_check (my_node_id);

	/* Registering the agent with the tpal */
	if ((transports_status & TrafC_Engine_TCP_Module_Exists) != 0)
		{
		tpal_service_register (my_node_id, "tcp", (char *)"SIMPLE TE", TrafC_Engine_Port, TrafC_Engine_Popularity);
		ret_val = OPC_TRUE;
		}
	if ((transports_status & TrafC_Engine_UDP_Module_Exists) != 0)
		{
		tpal_service_register (my_node_id, "udp", (char *)"SIMPLE TE", TrafC_Engine_Port, TrafC_Engine_Popularity);
		ret_val = OPC_TRUE;
		}
	if ((transports_status & TrafC_Engine_TCP_Module_Exists) != 0)
		{
		tpal_service_register (my_node_id, "ddp", (char *)"SIMPLE TE", TrafC_Engine_Port, TrafC_Engine_Popularity);
		ret_val = OPC_TRUE;
		}
	if ((transports_status & TrafC_Engine_FC_TRANS_Module_Exists) != 0)
		{
		tpal_service_register (my_node_id, "fc_trans", (char *)"SIMPLE TE", TrafC_Engine_Port, TrafC_Engine_Popularity);
		ret_val = OPC_TRUE;
		}
	
	/* Register the entry in the static agent pro_handle list */
	traf_engine_agent_access (OPC_NIL, my_tpal_address, TrafC_Engine_Set);	
	
	FRET (OPC_TRUE);
	}/* End traf_engine_agent_register () */

static Boolean
traf_engine_transport_int_to_str (TrafT_Engine_Transport request_transport_type, char *transport_protocol)
	{
	Boolean ret_value = OPC_TRUE;
	
	/* This function set the transport protocol to the appropriate string */
	FIN (traf_engine_transport_int_to_str (request_transport_type, transport_protocol));
	
	switch (request_transport_type)
		{
			case TrafC_Engine_TCP:
				strcpy (transport_protocol, "tcp");
				break;
			case TrafC_Engine_UDP:
				strcpy (transport_protocol, "udp");
				break;
			case TrafC_Engine_DDP:		
				strcpy (transport_protocol, "ddp");
				break;
			case TrafC_Engine_FC_TRANS:		
				strcpy (transport_protocol, "fc_trans");
				break;
			default:
				ret_value = OPC_FALSE;
				break;
		}
	
	FRET (ret_value);
	} /* End traf_engine_transport_int_to_str () */
	
static Boolean
traf_engine_service_request_passive (TrafT_Engine_Transport request_transport_type)
	{
	TrafT_Engine_Session_Data* 	session_data_ptr;
	char						transport_protocol[128];
	Boolean						recognized_transport = OPC_FALSE;
	/* This function is called to service the passive request from the application */
	FIN (traf_engine_service_request_passive ());
	
	/* Set the transport protocol according the request type */
	recognized_transport = traf_engine_transport_int_to_str (request_transport_type, transport_protocol);
	
	if (recognized_transport == OPC_FALSE)
		{
		op_prg_odb_print_major ("TRAFFIC ENGINE", "Unknown transport type - cant get the appropriate string", OPC_NIL);
		}
	else
		{
		/* The session_data for the traffic engine agent, tpal associates this with the passive conncn */
		/* which the agent opens to the tpal 														   */
		session_data_ptr						  = (TrafT_Engine_Session_Data *) op_prg_mem_alloc (sizeof(TrafT_Engine_Session_Data));
		session_data_ptr->transport_protocol_type  = request_transport_type;
		session_data_ptr->agent_prohandle		  = op_pro_self ();
		session_data_ptr->session_data_identifier = TrafC_Engine_Passive_Agent;
		session_data_ptr->data_ptr 				  = (void *)tpal_session_open_passive_v2 (my_node_id, TrafC_Engine_Port, transport_protocol, 
															(char *) "SIMPLE TE", session_data_ptr, OPC_NIL, OmsC_Qm_Tos_Unspecified, APPL_TYPE_TRAFFIC_ENGINE);

		}
	
	FRET (recognized_transport);
	} /* End traf_engine_agent_register ()*/

static void
traf_engine_service_request_generate (Ici* traf_engine_app_ici_ptr)
	{
	TrafT_Engine_Phase*			my_phase_ptr;

	/* This function processes the application request to generate traffic */
	FIN (traf_engine_service_request_generate (traf_engine_app_ici_ptr));
	
	/* Get the ici and the phase_ptr from the ici */
	if (op_ici_attr_get (traf_engine_app_ici_ptr, "phase_ptr", &my_phase_ptr) == OPC_COMPCODE_FAILURE)
		{
		traf_engine_print_error ("ici returned failure in traffic gen");
		}

	/* We need to open a new active connection, so we need the phase ptr  */
	/* a new OPEN needs the phase pointer, so install the same ici 		  */
	op_ici_install (traf_engine_app_ici_ptr);
		
	/* If the session ici ptr in nil, we have to open a new conn so reister */
	/* stats and schedule a self interrupt to OPEN a connection     		*/
	if (my_phase_ptr->conn_handle->src_session_ici_ptr == OPC_NIL)
		{
		traf_engine_register_stats (my_phase_ptr, TrafC_Engine_Request_Side);
		my_phase_ptr->next_scheduled_evhandle = op_intrpt_schedule_self (op_sim_time(), TrafC_Engine_Conn_Open);
		}
	else
		{
		/* Read the relevant info and schedule the send_intrpt */
		/* we come here only if we are re-using connections    */
		}

	FOUT;
	} /* End traf_engine_service_request_generate () */

static Boolean
traf_engine_open_process (Ici* traf_engine_app_ici_ptr)
	{
	TrafT_Engine_Phase*			my_phase_ptr;
	TrafT_Engine_Session_Data*	session_data_ptr;
	Boolean						recognized_transport = OPC_FALSE;
	char						transport_protocol[128];

	/* This function sends the OPEN command to TPAL */
	FIN (traf_engine_open_process (traf_engine_app_ici_ptr));

	/* Get the details needed from the ici first */
  	if (op_ici_attr_get (traf_engine_app_ici_ptr, "phase_ptr", &my_phase_ptr) == OPC_COMPCODE_FAILURE)
		{
		traf_engine_print_error(" the attribute phase_ptr doesn't exist");
		}

	/* Set the transport protocol according the request type */
	recognized_transport = traf_engine_transport_int_to_str (my_phase_ptr->transport_protocol, transport_protocol);
	
	if (recognized_transport == OPC_FALSE)
		{
		op_prg_odb_print_major ("TRAFFIC ENGINE", "Unknown transport type - cant get the appropriate string", OPC_NIL);
		}
	else
		{	
		/* This is the ici for the application's connection										   */
		/* Store the session ici ptr in the conn_handle											   */
		/* We keep phase_ptr alive by passing it for the data pointer 							   */
		/* from now on, whenever we get intrpt from tpal, the session data points to the phase_ptr */
		session_data_ptr				  		  = (TrafT_Engine_Session_Data *) op_prg_mem_alloc(sizeof(TrafT_Engine_Session_Data));
		session_data_ptr->agent_prohandle 		  = op_pro_self ();
		session_data_ptr->session_data_identifier = TrafC_Engine_Active_Agent;
		session_data_ptr->transport_protocol_type = my_phase_ptr->transport_protocol;
		session_data_ptr->data_ptr 				  = (void *) my_phase_ptr;
		
		/* Open the active connection to tpal */
		my_phase_ptr->conn_handle->src_session_ici_ptr = tpal_session_open_active_v2 (my_node_id, my_phase_ptr->dest_address, 
																TrafC_Engine_Port, transport_protocol,(char*) "SIMPLE TE", session_data_ptr, 
																	OPC_NIL, (OmsT_Qm_Tos)(my_phase_ptr->tos), APPL_TYPE_TRAFFIC_ENGINE);

		}
	

	FRET (recognized_transport);
	} /* End traf_engine_open_process () */

static void
traf_engine_handle_open_ind (Ici* session_ici_ptr)
	{
	TrafT_Engine_Session_Data	*session_data_ptr, *new_session_data_ptr;
	char transport_protocol [128];
	Boolean recognized_transport = OPC_FALSE;
	
	/* This function handles OPEN IND, on server, spawns new passive */
	FIN (traf_engine_handle_open_ind (session_ici_ptr));

	/* Get the session_data_ptr */
	op_ici_attr_get (session_ici_ptr, "Application ID", &session_data_ptr);

	/* Set the transport protocol according the request type */
	recognized_transport = traf_engine_transport_int_to_str (session_data_ptr->transport_protocol_type, transport_protocol);
	
	/*** Check if this is client or server, if client: do nothing, warn***/
	if (session_data_ptr->session_data_identifier == TrafC_Engine_Active_Agent)
		{
		op_prg_odb_print_major ("TRAF_ENGINE_ERROR", "active end received OPEN IND....something wrong", OPC_NIL);
		}
	else
		{	
		/*** we should spawn new session       ***/

		/* Allocate memory for the session data ptr */
		new_session_data_ptr = (TrafT_Engine_Session_Data *) op_prg_mem_alloc(sizeof(TrafT_Engine_Session_Data));
		
		/* Set the agent process handle of the session data ptr */
		new_session_data_ptr->agent_prohandle = op_pro_self ();
		
		/* Set the type of end to be passive */
		new_session_data_ptr->session_data_identifier = TrafC_Engine_Passive_Agent;
		
		/* Set the transport protocol type of the session data ptr*/
		new_session_data_ptr->transport_protocol_type  = session_data_ptr->transport_protocol_type;
		
		/* Set the data pointer to the ici returned by the passive open */
		new_session_data_ptr->data_ptr = (void *)tpal_session_open_passive_v2 (my_node_id, TrafC_Engine_Port, transport_protocol, 
																(char *) "SIMPLE TE", new_session_data_ptr, OPC_NIL, 
																	OmsC_Qm_Tos_Unspecified, APPL_TYPE_TRAFFIC_ENGINE);
		}
		
	FOUT;
	
	} /* traf_engine_handle_open_ind () */

static void
traf_engine_estab_process (Ici* session_ici_ptr)
	{
	TrafT_Engine_Phase*			my_phase_ptr;
	TrafT_Engine_Session_Data*	session_data_ptr;
	Ici*						traf_engine_self_ici_ptr;
	
	/* This function processes the Connection ESTAB signal */
	/* coming from TPAL - at this point the connection has */
	/* been established and the first request is sent      */
	FIN (traf_engine_estab_process (session_ici_ptr));
	
	/* Get the session_data_ptr */
	op_ici_attr_get (session_ici_ptr, "Application ID", &session_data_ptr);
	
	/*** Check if this is the source and send the traffic ***/
	if (session_data_ptr->session_data_identifier == TrafC_Engine_Active_Agent)
		{
		/* Get the phase pointer */
		my_phase_ptr = (TrafT_Engine_Phase *) session_data_ptr->data_ptr;
		
		/* Since the ESTAB signal is sent to both end nodes, check if */
		/* this node is the Source or Destination of the Demand       */
		if (!strcmp(my_phase_ptr->src_address, my_tpal_address))
			{	
			/*** We are active end (src) and the connection is set   ***/
			/*** create the ici to store the phase_info and install  ***/
			/*** this ici is destroyed after the last packet is sent ***/
			/*** schedule a self intrpt to send traffic			   	 ***/
			
		   	/* Create an ICI to schedule a self interrupt */
			traf_engine_self_ici_ptr = op_ici_create ("traf_engine_self");
				
			/* Set the phase_ptr attribute of the ici */
			op_ici_attr_set (traf_engine_self_ici_ptr, "phase_ptr", my_phase_ptr);
				
			/* Install the ici */
			op_ici_install (traf_engine_self_ici_ptr);
				
			/* Sanity check whether we need to send any traffic at all */
			if ((my_phase_ptr->phase_state_ptr->req_count) < (my_phase_ptr->req_spec_ptr->num_requests))
				{
				/* Schedule the self intrpt to send a request */
				my_phase_ptr->next_scheduled_evhandle = op_intrpt_schedule_self (op_sim_time (), TrafC_Engine_Request_Send);
				}
			else
				{
				/* Schedule the self intrpt to close the connection */
				my_phase_ptr->next_scheduled_evhandle = op_intrpt_schedule_self (op_sim_time (), TrafC_Engine_Conn_Close);
				}
			}
		else
			{
			/* The src_address in the phase ptr doesn't match the node name - shouldn't happen */
			/* If we are active agent, we must the source									   */	
			op_prg_odb_print_major ("Traffic Engine Error: Unexpected Interrupt Received", OPC_NIL);
			}
		}
	else 
		{	
		 /* Do nothing, we have already spawned a new session */
		}
	
	FOUT;
	} /* End traf_engine_estab_process () */

static void
traf_engine_send_request ( TrafT_Engine_Phase* phase_ptr)
	{
	Packet*				req_pk_ptr;
	double				req_pk_size_bytes;
	
	/* This function sends out a request packet based on */
	/* the specifications of the phase                   */
	FIN (traf_engine_send_request (phase_ptr));

	/* The req_pk_size is in bytes */
	req_pk_size_bytes = ceil (oms_dist_nonnegative_outcome (phase_ptr->req_spec_ptr->req_size_handle));
	
	if (req_pk_size_bytes == 0.0)
		FOUT;
	
	/* Create the request packet */
	req_pk_ptr = op_pk_create_fmt ("traffic_engine");
		
	/* Stamp the packet, the response is a copy of this packet */
	/* to be used to compute response time					   */
	op_pk_stamp (req_pk_ptr);
	
	/* Set the size of the packet in bits*/
	op_pk_total_size_set (req_pk_ptr, (8 * req_pk_size_bytes));
	
	/* Set the type of the pkt of type request */
	op_pk_nfd_set (req_pk_ptr, "pkt_type", TrafC_Engine_Request);
	
	/* Set the phase_ptr field of the packet to that got from ici */
	op_pk_nfd_set (req_pk_ptr, "phase_ptr", phase_ptr, traf_engine_simple_pkt_phase_field_copy, 
		traf_engine_simple_pkt_phase_field_destroy, sizeof(TrafT_Engine_Phase));
	
	/* Send out the created packet with the session_ici_ptr and update the state  */
	/* This was set in the phase_ptr in the 'open' state when new conn was opened */
	op_ici_install (phase_ptr->conn_handle->src_session_ici_ptr);
	op_pk_send (req_pk_ptr, 0);

	/* Write out the trace messages */
	if (op_sim_debug () && 
			 op_prg_odb_ltrace_active ("te_debug"))
		{
		op_prg_odb_print_major ("Sending app demand request.", OPC_NIL);
		}

	/* Write the traffic_sent stats */
	Oms_Dim_Stat_Write (phase_ptr->stats_ptr->traffic_sent_A_pps_dim_stathandle, 1.0);
	Oms_Dim_Stat_Write (phase_ptr->stats_ptr->traffic_sent_A_pps_dim_stathandle, 0.0);
	Oms_Dim_Stat_Write (phase_ptr->stats_ptr->traffic_sent_A_bps_dim_stathandle, req_pk_size_bytes);
	Oms_Dim_Stat_Write (phase_ptr->stats_ptr->traffic_sent_A_bps_dim_stathandle, 0.0);
	
	/* Update the phase state */
	(phase_ptr->phase_state_ptr->req_count)++;

	FOUT;
	} /* End traf_engine_send_request () */


static void
traf_engine_process_request (Ici* session_ici_ptr, TrafT_Engine_Phase* phase_ptr, Packet* recvd_pk_ptr)
	{
	double						recvd_pk_size_bytes;
	TrafT_Engine_Session_Data*	session_data_ptr;

	/* This function process the REQUEST packet that has been received */
	FIN (traf_engine_process_request (session_ici_ptr, phase_ptr, recvd_pk_ptr));
	
	/* Get packet size in bytes*/
	recvd_pk_size_bytes = (op_pk_total_size_get (recvd_pk_ptr) ) / 8; 

	/* This happens only for first packet: we are dest and our session_ici_ptr */
	/* is not yet stored in the conn_handle of the phase_ptr, so store it      */
	/* Also for the first packet, register the stat handles 				   */
	if (phase_ptr->conn_handle->dest_session_ici_ptr == OPC_NIL)
		{
		/* Get the session_data_ptr from the TPAL's ici */
		op_ici_attr_get (session_ici_ptr, "Application ID", &session_data_ptr);

		/* Sanity check*/
		if (session_data_ptr->session_data_identifier == TrafC_Engine_Passive_Agent)
			{
			/* On the passive side, we stored the ici in session_data_ptr's data_ptr */
			phase_ptr->conn_handle->dest_session_ici_ptr = (Ici *)session_data_ptr->data_ptr;
			
			/* We register the response side stats */
			traf_engine_register_stats (phase_ptr, TrafC_Engine_Response_Side);
			}
		else
			{
			/* The pkt type indicates we are dest, but the session data doesn't say our end is passive */
			/* Print out the error message 															   */
			op_prg_odb_print_major ("Traffic Engine Error: Unexpected Packet Type Received", OPC_NIL);
			}
		}

	/* Write out the trace messages */
	if (op_sim_debug () && 
			 op_prg_odb_ltrace_active ("te_debug"))
		{
		op_prg_odb_print_major ("Received app demand request.", OPC_NIL);
		}

	/* Write out the traffic recvd stat */
	Oms_Dim_Stat_Write (phase_ptr->stats_ptr->traffic_recvd_B_pps_dim_stathandle, 1.0);
	Oms_Dim_Stat_Write (phase_ptr->stats_ptr->traffic_recvd_B_pps_dim_stathandle, 0.0);
	Oms_Dim_Stat_Write (phase_ptr->stats_ptr->traffic_recvd_B_bps_dim_stathandle, recvd_pk_size_bytes);
	Oms_Dim_Stat_Write (phase_ptr->stats_ptr->traffic_recvd_B_bps_dim_stathandle, 0.0);
	
	FOUT;
	} /* End traf_engine_process_request () */

static void
traf_engine_process_response (Ici* session_ici_ptr, TrafT_Engine_Phase* phase_ptr, Packet* recvd_pk_ptr)
	{
	double 						recvd_pk_size_bytes;
	TrafT_Engine_Session_Data*	session_data_ptr;
	double						resp_time;
	
	/* This function processes the Response packet received by this process */
	FIN (traf_engine_process_response (session_ici_ptr, phase_ptr, recvd_pk_ptr));
	
	/* Get packet size in bytes*/
	recvd_pk_size_bytes = (op_pk_total_size_get (recvd_pk_ptr) ) / 8; 

	/* We received response, so we are active end */
	op_ici_attr_get (session_ici_ptr, "Application ID", &session_data_ptr);
	
	/* Sanity check */
	if (session_data_ptr->session_data_identifier != TrafC_Engine_Active_Agent)
		{
		/* Issue an error */
		op_prg_odb_print_major ("Traffic Engine Error: Unexpected Packet Type Received", OPC_NIL);
		}
	else
		{
		/* Increment the response count */
		(phase_ptr->phase_state_ptr->resp_count)++;
		}
		
	/* Write out the trace messages */
	if (op_sim_debug () && 
			 op_prg_odb_ltrace_active ("te_debug"))
		{
		op_prg_odb_print_major ("Received app demand response", OPC_NIL);
		}
	
	/* Compute the response time */
	resp_time = op_sim_time () - op_pk_stamp_time_get (recvd_pk_ptr);

	/* Write out the traffic recvd stat */
	Oms_Dim_Stat_Write (phase_ptr->stats_ptr->traffic_recvd_A_pps_dim_stathandle, 1.0);
	Oms_Dim_Stat_Write (phase_ptr->stats_ptr->traffic_recvd_A_pps_dim_stathandle, 0.0);
	Oms_Dim_Stat_Write (phase_ptr->stats_ptr->traffic_recvd_A_bps_dim_stathandle, recvd_pk_size_bytes);
	Oms_Dim_Stat_Write (phase_ptr->stats_ptr->traffic_recvd_A_bps_dim_stathandle, 0.0);
	
	/* Write out the resp time stat */
	Oms_Dim_Stat_Write (phase_ptr->stats_ptr->resp_time_A_dim_stathandle, resp_time);
	
	FOUT;
	} /* End traf_engine_process_engine () */ 

static void
traf_engine_create_and_send_response (TrafT_Engine_Phase* phase_ptr, Packet *recvd_pk_ptr)
	{
	Packet* 		resp_pk_ptr;
	double			resp_pk_size_bytes;
	
	/* This function sends a Response packet based on the */
	/* specification in the phase                         */
	FIN (traf_engine_create_and_send_response (phase_ptr));
	
	/* The resp_pk_size is in bytes */
	resp_pk_size_bytes = ceil (oms_dist_nonnegative_outcome (phase_ptr->resp_spec_ptr->resp_size_handle));
	
	if (resp_pk_size_bytes == 0.0)
		FOUT;

	/* Create the response packet and set the fields*/
	resp_pk_ptr = op_pk_copy (recvd_pk_ptr); 
		
	/* Set the response size of the packet in bits */
	op_pk_total_size_set (resp_pk_ptr, (8 * resp_pk_size_bytes));	
	
	/* Set the pkt type to be response */
	op_pk_nfd_set (resp_pk_ptr, "pkt_type", TrafC_Engine_Response);
	
	/* Set the phase ptr to be the one which we got fromt the request */
	op_pk_nfd_set (resp_pk_ptr, "phase_ptr", phase_ptr, traf_engine_simple_pkt_phase_field_copy, traf_engine_simple_pkt_phase_field_destroy,
					sizeof(TrafT_Engine_Phase));

	/* Install the session_ici_ptr from the conn_handle and send the packet */
	op_ici_install (phase_ptr->conn_handle->dest_session_ici_ptr);
	op_pk_send (resp_pk_ptr, 0);

	/* Write out the trace messages */
	if (op_sim_debug () && 
			 op_prg_odb_ltrace_active ("te_debug"))
		{
		op_prg_odb_print_major ("Sending app demand response.", OPC_NIL);
		}

	/* Write out the traffic sent stat */
	Oms_Dim_Stat_Write (phase_ptr->stats_ptr->traffic_sent_B_pps_dim_stathandle, 1.0);
	Oms_Dim_Stat_Write (phase_ptr->stats_ptr->traffic_sent_B_pps_dim_stathandle, 0.0);
	Oms_Dim_Stat_Write (phase_ptr->stats_ptr->traffic_sent_B_bps_dim_stathandle, resp_pk_size_bytes);
	Oms_Dim_Stat_Write (phase_ptr->stats_ptr->traffic_sent_B_bps_dim_stathandle, 0.0);

	FOUT;
	} /* End traf_engine_create_and_send_response () */

static void 
traf_engine_initiate_close (Ici* traf_engine_self_ici_ptr)
	{
	TrafT_Engine_Phase*			my_phase_ptr;

	/* This function send a CLOSE command to TPAL */
	FIN (traf_engine_initiate_close (traf_engine_self_ici_ptr));

	/* Get the phase_ptr from the ici of the self_intrpt */
	op_ici_attr_get (traf_engine_self_ici_ptr, "phase_ptr", &my_phase_ptr);

	/* Check if this process is the source or destination */
	/* and install the ICI accordingly					  */
	if (!strcmp(my_phase_ptr->conn_handle->src_address, my_tpal_address))
		{
		/* Install the session ici of the src */
		op_ici_install (my_phase_ptr->conn_handle->src_session_ici_ptr);
		}
	
	else if (!strcmp(my_phase_ptr->conn_handle->dest_address, my_tpal_address))
		{
		/* Install the session ici of the destn */
		op_ici_install (my_phase_ptr->conn_handle->dest_session_ici_ptr);
		}
	
	/* Issue a close to tpal */
	tpal_session_close (my_node_id);

	FOUT;
	} /* End traf_engine_initiate_close () */


static void 
traf_engine_respond_to_close (Ici* tpal_ind_ici_ptr)
	{
	TrafT_Engine_Phase*			my_phase_ptr;
	TrafT_Engine_Session_Data*	session_data_ptr;
	Ici*						session_ici_ptr;
	
	/* This function response to a CLOSE signal from the peer */
	/* process by sending a CLOSE command to TPAL             */
	FIN (traf_engine_respond_to_close (tpal_ind_ici_ptr));

	/* Here the other end has initiated the close, so we close too */ 
   op_ici_attr_get (tpal_ind_ici_ptr, "Application ID", &session_data_ptr);
	
	/* Depending on the which type of conncn end we are, install appropriate ici and close */
    if (session_data_ptr->session_data_identifier == TrafC_Engine_Passive_Agent)
		{	
		/* Get the correct ici to install */
		session_ici_ptr = (Ici *)session_data_ptr->data_ptr;
		}
	else
		{
		/* Get the correct ici to install*/
		my_phase_ptr 	= (TrafT_Engine_Phase *)(session_data_ptr->data_ptr);
		session_ici_ptr = my_phase_ptr->conn_handle->src_session_ici_ptr;
		}
	
	/* Install the ici */
	op_ici_install (session_ici_ptr);
	
	/* Issue a close to tpal */
	tpal_session_close (my_node_id);

	FOUT;
	} /* End traf_engine_respond_to_close () */

static void
traf_engine_respond_to_abort (Ici* tpal_ind_ici_ptr)
	{
	/* This function responds to ABORT signal */
	FIN (traf_engine_respond_to_abort (tpal_ind_ici_ptr));
	
	/* dismantle the connection */
	traf_engine_dismantle_connection (tpal_ind_ici_ptr);
	
	/* write out a sim log */
	traf_engine_abort_log_write ();
	FOUT;
	} /* End traf_engine_respond_to_abort () */

static void
traf_engine_dismantle_connection (Ici* tpal_ind_ici_ptr)
	{
	TrafT_Engine_Phase*			my_phase_ptr;
	TrafT_Engine_Session_Data*	session_data_ptr;
	Ici*						session_ici_ptr;
	
	/* These function frees the memory after a connection has been fully closed */
	FIN (traf_engine_dismantle_connection (tpal_ind_ici_ptr));

	/* Get the session_data_ptr */
	op_ici_attr_get (tpal_ind_ici_ptr, "Application ID", &session_data_ptr);
   
   /* Depending on the which type of connction end we are, free the approp. memory */
    if (session_data_ptr->session_data_identifier == TrafC_Engine_Passive_Agent)
		{	
		/** freeing mem at the passive end **/
		session_ici_ptr = (Ici *)session_data_ptr->data_ptr;
		op_ici_destroy (session_ici_ptr);
		}
	else
		{
		/** Freeing mem at the active end **/
		
		/* Get the correct ici to destroy*/
		my_phase_ptr 	= (TrafT_Engine_Phase *)(session_data_ptr->data_ptr);
		
		/* Destroy any pending events */
		if (op_ev_valid (my_phase_ptr->next_scheduled_evhandle))
			op_ev_cancel (my_phase_ptr->next_scheduled_evhandle);
		
		session_ici_ptr = my_phase_ptr->conn_handle->src_session_ici_ptr;
		op_ici_destroy (session_ici_ptr);
		
		/* Delete the conn_handle structure's memory */
		op_prg_mem_free (my_phase_ptr->conn_handle->src_address);
		op_prg_mem_free (my_phase_ptr->conn_handle->dest_address);
		op_prg_mem_free (my_phase_ptr->conn_handle);
		
		/* Delete the phase_ptr's memory */
		op_prg_mem_free (my_phase_ptr->src_address);
		op_prg_mem_free (my_phase_ptr->dest_address);
		oms_dist_destroy (my_phase_ptr->req_spec_ptr->req_size_handle);
		oms_dist_destroy (my_phase_ptr->req_spec_ptr->rate_handle);
		op_prg_mem_free (my_phase_ptr->req_spec_ptr);
		oms_dist_destroy (my_phase_ptr->resp_spec_ptr->resp_size_handle);
		op_prg_mem_free (my_phase_ptr->resp_spec_ptr);
		op_prg_mem_free (my_phase_ptr->stats_ptr);
		op_prg_mem_free (my_phase_ptr);
		}
   
	/* Destroy the ici we got from tpal */	
	op_ici_destroy (tpal_ind_ici_ptr);
	
	FOUT;
	} /* End traf_engine_dismantle_connection () */


static void 
traf_engine_register_stats (TrafT_Engine_Phase* phase_ptr, int end_node_side_identifier)
	{

	/* This functions registers the stats declared by the application */
	FIN (traf_engine_register_stats(phase_ptr, end_node_side_identifier));
	
	if (end_node_side_identifier == TrafC_Engine_Request_Side)
		{
		/** Register the stats on the request side **/
		
		/* Register and Annotate the Traffic Sent (packets/sec) statistic */
		phase_ptr->stats_ptr->traffic_sent_A_pps_dim_stathandle 
					= Oms_Dim_Stat_Reg(my_module_id, phase_ptr->stats_ptr->app_name, "Traffic Sent (packets/sec)", 
											phase_ptr->stats_ptr->oms_stat_annotn_string, OPC_STAT_LOCAL);
		Oms_Dim_Stat_Annotate (phase_ptr->stats_ptr->traffic_sent_A_pps_dim_stathandle, phase_ptr->stats_ptr->oms_stat_annotn_string);
		
		/* Register and Annotate the Traffic Sent (bytes/sec) statistic */
		phase_ptr->stats_ptr->traffic_sent_A_bps_dim_stathandle 
					= Oms_Dim_Stat_Reg(my_module_id, phase_ptr->stats_ptr->app_name, "Traffic Sent (bytes/sec)", 
											phase_ptr->stats_ptr->oms_stat_annotn_string, OPC_STAT_LOCAL);
		Oms_Dim_Stat_Annotate (phase_ptr->stats_ptr->traffic_sent_A_bps_dim_stathandle, phase_ptr->stats_ptr->oms_stat_annotn_string);
		
		/* Register and Annotate the Traffic Received (packets/sec) statistic */
		phase_ptr->stats_ptr->traffic_recvd_A_pps_dim_stathandle 
					= Oms_Dim_Stat_Reg(my_module_id, phase_ptr->stats_ptr->app_name, "Traffic Received (packets/sec)", 
											phase_ptr->stats_ptr->oms_stat_annotn_string, OPC_STAT_LOCAL);
		Oms_Dim_Stat_Annotate (phase_ptr->stats_ptr->traffic_recvd_A_pps_dim_stathandle, phase_ptr->stats_ptr->oms_stat_annotn_string);
		
		/* Register and Annotate the Traffic Received (bytes/sec) statistic */
		phase_ptr->stats_ptr->traffic_recvd_A_bps_dim_stathandle 
					= Oms_Dim_Stat_Reg(my_module_id, phase_ptr->stats_ptr->app_name, "Traffic Received (bytes/sec)", 
											phase_ptr->stats_ptr->oms_stat_annotn_string, OPC_STAT_LOCAL);
		Oms_Dim_Stat_Annotate (phase_ptr->stats_ptr->traffic_recvd_A_bps_dim_stathandle, phase_ptr->stats_ptr->oms_stat_annotn_string);
		
		/* Register and Annotate the Response Time (seconds) statistic */
		phase_ptr->stats_ptr->resp_time_A_dim_stathandle 
					= Oms_Dim_Stat_Reg(my_module_id, phase_ptr->stats_ptr->app_name, "Response Time (seconds)", 
											phase_ptr->stats_ptr->oms_stat_annotn_string, OPC_STAT_LOCAL);
		Oms_Dim_Stat_Annotate (phase_ptr->stats_ptr->resp_time_A_dim_stathandle, phase_ptr->stats_ptr->oms_stat_annotn_string);
		
		}
	
	else if (end_node_side_identifier == TrafC_Engine_Response_Side)
		{
		
		/** Register the corresponding stathandles on the response side **/
		
		/* Register and Annotate the Traffic Sent (packets/sec) statistic */
		phase_ptr->stats_ptr->traffic_sent_B_pps_dim_stathandle 
					= Oms_Dim_Stat_Reg(my_module_id, phase_ptr->stats_ptr->app_name, "Traffic Sent (packets/sec)", 
											phase_ptr->stats_ptr->oms_stat_annotn_string, OPC_STAT_LOCAL);
		Oms_Dim_Stat_Annotate (phase_ptr->stats_ptr->traffic_sent_B_pps_dim_stathandle, phase_ptr->stats_ptr->oms_stat_annotn_string);
		
		/* Register and Annotate the Traffic Sent (bytes/sec) statistic */
		phase_ptr->stats_ptr->traffic_sent_B_bps_dim_stathandle 
					= Oms_Dim_Stat_Reg(my_module_id, phase_ptr->stats_ptr->app_name, "Traffic Sent (bytes/sec)", 
											phase_ptr->stats_ptr->oms_stat_annotn_string, OPC_STAT_LOCAL);
		Oms_Dim_Stat_Annotate (phase_ptr->stats_ptr->traffic_sent_B_bps_dim_stathandle, phase_ptr->stats_ptr->oms_stat_annotn_string);
		
		/* Register and Annotate the Traffic Received (packets/sec) statistic */
		phase_ptr->stats_ptr->traffic_recvd_B_pps_dim_stathandle 
					= Oms_Dim_Stat_Reg(my_module_id, phase_ptr->stats_ptr->app_name, "Traffic Received (packets/sec)", 
											phase_ptr->stats_ptr->oms_stat_annotn_string, OPC_STAT_LOCAL);
		Oms_Dim_Stat_Annotate (phase_ptr->stats_ptr->traffic_recvd_B_pps_dim_stathandle, phase_ptr->stats_ptr->oms_stat_annotn_string);
		
		/* Register and Annotate the Traffic Received (bytes/sec) statistic */
		phase_ptr->stats_ptr->traffic_recvd_B_bps_dim_stathandle 
					= Oms_Dim_Stat_Reg(my_module_id, phase_ptr->stats_ptr->app_name, "Traffic Received (bytes/sec)", 
											phase_ptr->stats_ptr->oms_stat_annotn_string, OPC_STAT_LOCAL);
		Oms_Dim_Stat_Annotate (phase_ptr->stats_ptr->traffic_recvd_B_bps_dim_stathandle, phase_ptr->stats_ptr->oms_stat_annotn_string);
		
		}

	else
		{
		/* Issue an error */
		op_prg_odb_print_major ("Traffic Engine error: Unexpected Side Identifier Received", OPC_NIL);
		}
	
	FOUT;
	} /* End traf_engine_register_stats () */

static double
traf_engine_inter_req_time_get (OmsT_Dist_Handle rate_handle, double traffic_mix)
	{
	double			inter_request_time = -1;
	double			req_rate;
	
	/* This function gets the Inter request time based on the specified */
	/* distribution and then adjusts it for the background traffic      */
	FIN (traf_engine_inter_req_time_get (rate_handle,traffic_mix));

	/* Get the request rate which is specified in requests per hour */
	req_rate = oms_dist_outcome (rate_handle);

	/* If the distribution specifies it to 0, reset it to 1 */
	if(req_rate == 0.0)	
		req_rate = 1.0;
	
	/* Get the inter request time in seconds */
	inter_request_time = 3600/req_rate;
	
	/* Adjust for the background traffic - traffic_mix corresponds to rate, so divide */
	if (traffic_mix < 100.0)
		{
		inter_request_time = inter_request_time / (1 - traffic_mix/100);
		}
	else
		{
		/* All traffic is bgutil, return -1 to signal an error */
		inter_request_time = -1;
		}
   
	FRET (inter_request_time);
	}/* End traf_engine_inter_req_time_get () */

static void
traf_engine_next_request_schedule (TrafT_Engine_Phase*	my_phase_ptr, Ici* traf_engine_self_ici_ptr)
	{
	
	/* This function checks if there are more requests to be sent */
	/* and accordingly schedules an interrupt					  */			
	FIN (traf_engine_next_request_schedule (my_phase_ptr, traf_engine_self_ici_ptr));
	
	/* Check to see if we have more sending to do */
	if ( (my_phase_ptr->phase_state_ptr->req_count < my_phase_ptr->req_spec_ptr->num_requests) &&
		((op_sim_time () + inter_req_time) < my_phase_ptr->end_time))
		{
		/* Install the same ici */
		op_ici_install (traf_engine_self_ici_ptr);
	
		/* Schedule a self intrpt after inter_req_time to send traffic */
		my_phase_ptr->next_scheduled_evhandle = 
			op_intrpt_schedule_self (op_sim_time () + inter_req_time, TrafC_Engine_Request_Send);
		}
	else
		{
		/* We are done with sending the packets, the close will be done upon the receipt of the last response */
		op_ici_destroy (traf_engine_self_ici_ptr);
		}

	FOUT;
	}/* End traf_engine_next_request_schedule () */


static void
traf_engine_final_response_check (TrafT_Engine_Phase*	phase_ptr)
	{
	Ici*			traf_engine_self_ici_ptr;
	
	/* This function checks if this is the final response or if the duration */
	/* of the application is complete, in which case a CLOSE interrupt is    */
	/* scheduled 															 */
	FIN (traf_engine_final_response_check (phase_ptr));

	if (phase_ptr->end_time == CONN_ALREADY_CLOSED)
        {
	    /* We have already closed this connection before, do nothing. */
	    FOUT;
	    }

	/* Check if the response count equals the total number of requests that were to    */
	/* be sent as part of this application, which would mean this is the last response */
	/* Otherwise check if the application duration is over                             */
	if (phase_ptr->phase_state_ptr->resp_count == phase_ptr->req_spec_ptr->num_requests ||
		op_sim_time () + inter_req_time > phase_ptr->end_time)
		{
		if (op_ev_valid (phase_ptr->next_scheduled_evhandle))
			op_ev_cancel (phase_ptr->next_scheduled_evhandle);
		/* Create an ici */
		traf_engine_self_ici_ptr = op_ici_create ("traf_engine_self");
		
		/* Set its phase ptr to the phase ptr we received */
		op_ici_attr_set (traf_engine_self_ici_ptr, "phase_ptr", phase_ptr);
		
		/* Install the ICI */
		op_ici_install (traf_engine_self_ici_ptr);
		
		/* Schedule an intrpt for conn close */
		phase_ptr->next_scheduled_evhandle = 
			op_intrpt_schedule_self (op_sim_time (), TrafC_Engine_Conn_Close);

        /* Set the phase time to a special value to indicate */
        /* that the connection has already been closed. */
        phase_ptr->end_time = CONN_ALREADY_CLOSED;
		}

	FOUT;
	} /* End traf_engine_final_response_check () */

static void 
traf_engine_unexpected_intrpt (void)
	{
	int intrpt_type, intrpt_code;
	char temp_msg [128];
	
	FIN (traf_engine_unexpected_intrpt ());

	/* Get the intrpt type and code */
	intrpt_type = op_intrpt_type ();
	intrpt_code = op_intrpt_code ();
	
	switch (intrpt_type)
		{
		case OPC_INTRPT_STRM:
		sprintf (temp_msg, "Stream interrupt (%d)\n", intrpt_type);
			break;
	
		case OPC_INTRPT_REMOTE:
		sprintf (temp_msg, "Remote interrupt (%d)\n", intrpt_type);
	
			switch (intrpt_code)
				{
				case TPALC_EV_IND_OPEN:
				sprintf (temp_msg, " Open Indication (%d)\n", intrpt_code);
					break;
		
				case TPALC_EV_CONF_OPEN:
				sprintf (temp_msg, " Open conformation (%d)\n", intrpt_code);
					break;
		
				case TPALC_EV_IND_CLOSE:
				sprintf (temp_msg, " Close Indication (%d)\n", intrpt_code);
					break;
		
				case TPALC_EV_IND_ABORT:
				sprintf (temp_msg, " Abort Indication (%d)\n", intrpt_code);
					break;
				
				default:
				sprintf (temp_msg, " Interrupt code = %d\n", intrpt_code);
				}
			break;
		
		case OPC_INTRPT_SELF:
		sprintf (temp_msg, "Self interrupt (%d) code (%d)\n", intrpt_type, intrpt_code);
			break;
	
		case OPC_INTRPT_PROCESS:
			sprintf (temp_msg, "Process interrupt (%d) code (%d)\n", intrpt_type, intrpt_code);
				break;
	
		default:
			sprintf (temp_msg,"Other interrupt (%d) code (%d)\n", intrpt_type, intrpt_code);
			break;
	
		}

	op_prg_odb_print_major (temp_msg, OPC_NIL);
	
	FOUT;
	} /* End traf_engine_unexpected_intrpt (void) */

/* End of Function Block */

/* Undefine optional tracing in FIN/FOUT/FRET */
/* The FSM has its own tracing code and the other */
/* functions should not have any tracing.		  */
#undef FIN_TRACING
#define FIN_TRACING

#undef FOUTRET_TRACING
#define FOUTRET_TRACING

#if defined (__cplusplus)
extern "C" {
#endif
	void traffic_engine (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_traffic_engine_init (int * init_block_ptr);
	void _op_traffic_engine_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_traffic_engine_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_traffic_engine_alloc (VosT_Obtype, int);
	void _op_traffic_engine_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
traffic_engine (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (traffic_engine ());

		{
		/* Temporary Variables */
		int						intrpt_code = 0;
		int 					intrpt_type = 0;
		Ici*					intrpt_ici_ptr = OPC_NIL;
		int 					pkt_type = 0;
		Packet*					recvd_pk_ptr = OPC_NIL;
		TrafT_Engine_Phase*		phase_ptr = OPC_NIL;
		Objid					my_tpal_objid = OPC_OBJID_INVALID;
		
		/* End of Temporary Variables */


		FSM_ENTER ("traffic_engine")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (wait) enter executives **/
			FSM_STATE_ENTER_UNFORCED (0, "wait", state0_enter_exec, "traffic_engine [wait enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (1,"traffic_engine")


			/** state (wait) exit executives **/
			FSM_STATE_EXIT_UNFORCED (0, "wait", "traffic_engine [wait exit execs]")
				FSM_PROFILE_SECTION_IN ("traffic_engine [wait exit execs]", state0_exit_exec)
				{
				/* Get the interrupt type */
				intrpt_type    = op_intrpt_type();
				
				/* Get the interrupt code */
				intrpt_code    = op_intrpt_code();
				
				/* Get the interrupt ICI */
				intrpt_ici_ptr = op_intrpt_ici();
				
				}
				FSM_PROFILE_SECTION_OUT (state0_exit_exec)


			/** state (wait) transition processing **/
			FSM_PROFILE_SECTION_IN ("traffic_engine [wait trans conditions]", state0_trans_conds)
			FSM_INIT_COND (REQ_SEND)
			FSM_TEST_COND (CONN_OPEN_REQ || ESTAB || OPEN_IND)
			FSM_TEST_COND (FIN_RECV || CONN_CLOSE || CLOSED || ABORT)
			FSM_TEST_COND (APP_REQUEST)
			FSM_TEST_COND (PKT_RECV)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("wait")
			FSM_PROFILE_SECTION_OUT (state0_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 3, state3_enter_exec, ;, "REQ_SEND", "", "wait", "send", "tr_48", "traffic_engine [wait -> send : REQ_SEND / ]")
				FSM_CASE_TRANSIT (1, 1, state1_enter_exec, ;, "CONN_OPEN_REQ || ESTAB || OPEN_IND", "", "wait", "open_conn", "tr_50", "traffic_engine [wait -> open_conn : CONN_OPEN_REQ || ESTAB || OPEN_IND / ]")
				FSM_CASE_TRANSIT (2, 2, state2_enter_exec, ;, "FIN_RECV || CONN_CLOSE || CLOSED || ABORT", "", "wait", "close_conn", "tr_57", "traffic_engine [wait -> close_conn : FIN_RECV || CONN_CLOSE || CLOSED || ABORT / ]")
				FSM_CASE_TRANSIT (3, 6, state6_enter_exec, ;, "APP_REQUEST", "", "wait", "app_req", "tr_63", "traffic_engine [wait -> app_req : APP_REQUEST / ]")
				FSM_CASE_TRANSIT (4, 4, state4_enter_exec, ;, "PKT_RECV", "", "wait", "receive", "tr_68", "traffic_engine [wait -> receive : PKT_RECV / ]")
				FSM_CASE_TRANSIT (5, 0, state0_enter_exec, traf_engine_unexpected_intrpt();, "default", "traf_engine_unexpected_intrpt()", "wait", "wait", "tr_66", "traffic_engine [wait -> wait : default / traf_engine_unexpected_intrpt()]")
				}
				/*---------------------------------------------------------*/



			/** state (open_conn) enter executives **/
			FSM_STATE_ENTER_FORCED (1, "open_conn", state1_enter_exec, "traffic_engine [open_conn enter execs]")
				FSM_PROFILE_SECTION_IN ("traffic_engine [open_conn enter execs]", state1_enter_exec)
				{
				/** This state is reached whenever a new connection needs to be opened **/
				if (CONN_OPEN_REQ)
					{
					/* Process the OPEN interrupt */
					traf_engine_open_process (intrpt_ici_ptr);
					
					/* Destroy the ICI */
					op_ici_destroy (intrpt_ici_ptr);
					}
				
				else if (ESTAB)
					{
					/* Process the ESTAB interrupt */
					traf_engine_estab_process (intrpt_ici_ptr);
					}
				
				else if (OPEN_IND)
					{
					/* Proces the OPEN_IND interrrupt */
					/* Client side: nothing, 	      */
					/* Server side: spawn new process */
					traf_engine_handle_open_ind (intrpt_ici_ptr);
					
					}
				}
				FSM_PROFILE_SECTION_OUT (state1_enter_exec)

			/** state (open_conn) exit executives **/
			FSM_STATE_EXIT_FORCED (1, "open_conn", "traffic_engine [open_conn exit execs]")


			/** state (open_conn) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "open_conn", "wait", "tr_51", "traffic_engine [open_conn -> wait : default / ]")
				/*---------------------------------------------------------*/



			/** state (close_conn) enter executives **/
			FSM_STATE_ENTER_FORCED (2, "close_conn", state2_enter_exec, "traffic_engine [close_conn enter execs]")
				FSM_PROFILE_SECTION_IN ("traffic_engine [close_conn enter execs]", state2_enter_exec)
				{
				/** This state is reached when a connection needs to be closed **/
				
				if (CONN_CLOSE)
					{
					/** Initiate the close **/
					traf_engine_initiate_close (intrpt_ici_ptr);
					}
				
				else if (FIN_RECV)
					{
					/* Peer process wants to close the connection */
					traf_engine_respond_to_close (intrpt_ici_ptr);
					}
				
				else if (ABORT)
					{
					/* handle the abort from lower layer */
					traf_engine_respond_to_abort (intrpt_ici_ptr);
					}
				
				else if (CLOSED)
					{
				 	/*** The connection has been closed, we have to deallocate the memory ***/
					traf_engine_dismantle_connection (intrpt_ici_ptr);
					}
				
				
				}
				FSM_PROFILE_SECTION_OUT (state2_enter_exec)

			/** state (close_conn) exit executives **/
			FSM_STATE_EXIT_FORCED (2, "close_conn", "traffic_engine [close_conn exit execs]")


			/** state (close_conn) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "close_conn", "wait", "tr_61", "traffic_engine [close_conn -> wait : default / ]")
				/*---------------------------------------------------------*/



			/** state (send) enter executives **/
			FSM_STATE_ENTER_FORCED (3, "send", state3_enter_exec, "traffic_engine [send enter execs]")
				FSM_PROFILE_SECTION_IN ("traffic_engine [send enter execs]", state3_enter_exec)
				{
				/** This state is reached when a Request packet needs to be sent **/
				
				/* Get the phase_ptr from the ici */
				op_ici_attr_get (intrpt_ici_ptr, "phase_ptr", &phase_ptr);
				
				/* Send the request and write the stats */
				traf_engine_send_request (phase_ptr);
				
				/* Check if there is discrete traffic configured */
				if (phase_ptr->traffic_mix < 100)
					{
					/* Get the inter-request time for the next request based on the specified distribution */
					inter_req_time = traf_engine_inter_req_time_get (phase_ptr->req_spec_ptr->rate_handle, phase_ptr->traffic_mix);
					}
				else
					{
					/* All traffic is generated as background, do not send any discrete traffic */
					inter_req_time = phase_ptr->end_time;
					}
					
				/* Schedule the next request */
				traf_engine_next_request_schedule (phase_ptr, intrpt_ici_ptr);
				
				}
				FSM_PROFILE_SECTION_OUT (state3_enter_exec)

			/** state (send) exit executives **/
			FSM_STATE_EXIT_FORCED (3, "send", "traffic_engine [send exit execs]")
				FSM_PROFILE_SECTION_IN ("traffic_engine [send exit execs]", state3_exit_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state3_exit_exec)


			/** state (send) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "send", "wait", "tr_49", "traffic_engine [send -> wait : default / ]")
				/*---------------------------------------------------------*/



			/** state (receive) enter executives **/
			FSM_STATE_ENTER_FORCED (4, "receive", state4_enter_exec, "traffic_engine [receive enter execs]")
				FSM_PROFILE_SECTION_IN ("traffic_engine [receive enter execs]", state4_enter_exec)
				{
				/** This state is reached when a Request or Response packet is received **/
				
				/* We received pkt from the tpal layer */
				/* Get the packet	 */	
				recvd_pk_ptr 	= op_pk_get (op_intrpt_strm ());
				
				/* Determine if request or response */
				op_pk_nfd_get (recvd_pk_ptr, "pkt_type", &pkt_type);
				
				/* Get the phase info from the packet */
				op_pk_nfd_get (recvd_pk_ptr, "phase_ptr", &phase_ptr);
				 
				if (pkt_type == TrafC_Engine_Request)
					{
					/* Process the request */
					traf_engine_process_request (intrpt_ici_ptr, phase_ptr, recvd_pk_ptr);
					
					/* Send the response */
					traf_engine_create_and_send_response (phase_ptr, recvd_pk_ptr);
				
					/* Destroy the request packet since the app_demand doesn't need it */
					op_pk_destroy (recvd_pk_ptr);
					
					}
				
				else if (pkt_type == TrafC_Engine_Response)
					{
					/* Process the response */
					traf_engine_process_response (intrpt_ici_ptr, phase_ptr, recvd_pk_ptr);
					
				  	/* The app_demand doesn't need the response, so destroy*/
					op_pk_destroy (recvd_pk_ptr);
				
					/* If we have received all responses or time is up, issue a close with self intrpt*/
					traf_engine_final_response_check (phase_ptr);
				  	}
				
				else
					{
					/* Unexpected packet type - issue an error */
					op_prg_odb_print_major ("Traffic Engine Error: Unexpected Packet Type received", OPC_NIL);
					}
				}
				FSM_PROFILE_SECTION_OUT (state4_enter_exec)

			/** state (receive) exit executives **/
			FSM_STATE_EXIT_FORCED (4, "receive", "traffic_engine [receive exit execs]")


			/** state (receive) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "receive", "wait", "tr_67", "traffic_engine [receive -> wait : default / ]")
				/*---------------------------------------------------------*/



			/** state (init) enter executives **/
			FSM_STATE_ENTER_FORCED_NOLABEL (5, "init", "traffic_engine [init enter execs]")
				FSM_PROFILE_SECTION_IN ("traffic_engine [init enter execs]", state5_enter_exec)
				{
				/* Get the module and node ids */
				my_module_id 	= op_id_self ();
				my_node_id   	= op_topo_parent (my_module_id);
				
				/* Get the tpal module id */
				my_tpal_objid = traf_engine_tpal_module_id_get (my_node_id);
				
				/* Get the tpal address */
				my_tpal_address = traf_engine_tpal_addr_get (my_tpal_objid);
				
				/* Register the traffic engine as a service with tpal */
				traf_engine_agent_register ();
				}
				FSM_PROFILE_SECTION_OUT (state5_enter_exec)

			/** state (init) exit executives **/
			FSM_STATE_EXIT_FORCED (5, "init", "traffic_engine [init exit execs]")


			/** state (init) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "init", "wait", "tr_54", "traffic_engine [init -> wait : default / ]")
				/*---------------------------------------------------------*/



			/** state (app_req) enter executives **/
			FSM_STATE_ENTER_FORCED (6, "app_req", state6_enter_exec, "traffic_engine [app_req enter execs]")
				FSM_PROFILE_SECTION_IN ("traffic_engine [app_req enter execs]", state6_enter_exec)
				{
				/** This state is reached when the Application sends a Request **/
				/** to the Traffic Engine using the Traffic Engine API		   **/
				
				switch (intrpt_code)
					{
					/* This is the request from app to generate traffic */
					case 	TrafC_Engine_Traf_Generate:
						{
						traf_engine_service_request_generate (intrpt_ici_ptr);	
						}
						break;
						
					/* This is the request from the app to open a passive tcp connection */	
					case	TrafC_Engine_Request_Passive_TCP:
						{
						traf_engine_service_request_passive (TrafC_Engine_TCP);
						}
						break;
				
					/* This is the request from the app to open a passive udp connection */	
					case	TrafC_Engine_Request_Passive_UDP:
						{
						traf_engine_service_request_passive (TrafC_Engine_UDP);
						}
						break;
					/* This is the request from the app to open a passive connection */	
					case	TrafC_Engine_Request_Passive_DDP:
						{
						traf_engine_service_request_passive (TrafC_Engine_DDP);
						}
						break;
				
					/* This is the request from the app to open a passive connection */	
					case	TrafC_Engine_Request_Passive_FC_TRANS:
						{
						traf_engine_service_request_passive (TrafC_Engine_FC_TRANS);
						}
						break;
						
					default:
						break;
						
					}		
				}
				FSM_PROFILE_SECTION_OUT (state6_enter_exec)

			/** state (app_req) exit executives **/
			FSM_STATE_EXIT_FORCED (6, "app_req", "traffic_engine [app_req exit execs]")


			/** state (app_req) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "app_req", "wait", "tr_65", "traffic_engine [app_req -> wait : default / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (5,"traffic_engine")
		}
	}




void
_op_traffic_engine_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_traffic_engine_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_traffic_engine_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_traffic_engine_svar function. */
#undef my_module_id
#undef my_node_id
#undef my_tpal_address
#undef inter_req_time

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_traffic_engine_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_traffic_engine_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (traffic_engine)",
		sizeof (traffic_engine_state));
	*init_block_ptr = 10;

	FRET (obtype)
	}

VosT_Address
_op_traffic_engine_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	traffic_engine_state * ptr;
	FIN_MT (_op_traffic_engine_alloc (obtype))

	ptr = (traffic_engine_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "traffic_engine [init enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_traffic_engine_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	traffic_engine_state		*prs_ptr;

	FIN_MT (_op_traffic_engine_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (traffic_engine_state *)gen_ptr;

	if (strcmp ("my_module_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_module_id);
		FOUT
		}
	if (strcmp ("my_node_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_node_id);
		FOUT
		}
	if (strcmp ("my_tpal_address" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_tpal_address);
		FOUT
		}
	if (strcmp ("inter_req_time" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->inter_req_time);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

