/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/atm/ams_atm_call_net_v3.pr.c (216037 bytes, 5306 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* Process model C form file: ams_atm_call_net_v3.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char ams_atm_call_net_v3_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_runsim 7 6B12F4DE 6B12F4DE 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                 ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

#include <ams_interfaces_v2.h>
#include <ams_atm_rte_support.h>
#include <ams_atm_interfaces_v3.h>
#include <ams_atm_api.h>
#include <ams_atm_address_support.h>
#include <ams_atm_sim_attr_cache.h>
#include <ams_pk_support.h>
#include <oms_tan.h>
#include <pnni_rte_ptypes.h>
#include <pnni_rte_dtypes.h>
#include <pnni_tdb_ptypes.h>
#include <oms_dist_support.h>

/* Defines for transition conditions. */
#define ATM_CELL			(intrpt_type == OPC_INTRPT_STRM)

#define ATM_TIMER			(intrpt_type == OPC_INTRPT_SELF)

#define AAL_INTRPT			(intrpt_type == OPC_INTRPT_REMOTE)

#define ATM_SETUP		 	((ATM_CELL) && (message_type == AMSC_ATM_TYPE_SETUP))

#define ATM_CALL_PROC	 	((ATM_CELL) && (message_type == AMSC_ATM_TYPE_CALL_PROC))

#define ATM_CONNECT		 	((ATM_CELL) && (message_type == AMSC_ATM_TYPE_CONNECT))

#define ATM_CONNECT_ACK		((ATM_CELL) && ((message_type == AMSC_ATM_TYPE_CONNECT_ACK) || \
							 (message_type == AMSC_ATM_TYPE_CONNECT)))

#define ATM_RELEASE			((ATM_CELL) && (message_type == AMSC_ATM_TYPE_RELEASE))

#define ATM_RELEASE_CMPL	((ATM_CELL) && (message_type == AMSC_ATM_TYPE_RELEASE_CMPL))

#define ATM_REL_ANY			(ATM_RELEASE_CMPL || ATM_RELEASE)

#define RTE_PROTOCOL_IS_PNNI (dyn_rte_protocol == AmsC_Rte_Protocol_Exp_PNNI || dyn_rte_protocol == AmsC_Rte_Protocol_An_PNNI)

#define ROUTE_AVAIL			(route_available_flag == OPC_TRUE)

#define CALLING_SWITCH		(call_dsptr->calling_switch)
	
#define FAILURE_EVENT		(intrpt_code == AMSC_ATM_FAILURE_EVENT)

#define REROUTE_FAILURE		((CALLING_SWITCH) && (num_spvc_reroute_attempts < spvc_reroute_attempts) &&  \
							(cause_value == AMSC_ATM_REL_CAUSE_FAILURE))

#define REROUTE_CRANKBACK	(((pnni_reroute == OPC_TRUE) && \
							(cause_value != AMSC_ATM_REL_CAUSE_PREF_ROUTE_FAILURE)) || \
							((!RTE_PROTOCOL_IS_PNNI) && \
							(cause_value != AMSC_ATM_REL_CAUSE_NONE)   && \
							(cause_value != AMSC_ATM_REL_CAUSE_NORMAL) && \
							(cause_value != AMSC_ATM_REL_CAUSE_TIMER_EXP) && \
							(cause_value != AMSC_ATM_REL_CAUSE_FAILURE)))

#define PNNI_CRANKBACK		(RTE_PROTOCOL_IS_PNNI && \
							 (crankback_ie->cause != PNNIC_CRANKBACK_NO_ROUTE) && \
							 (crankback_ie->cause != PNNIC_CRANKBACK_UNSET) && \
							  (crankback_attempts < spvc_reroute_attempts))

#define REROUTED_CALL		(CALLING_SWITCH && (reroute_on_failure == OPC_TRUE))

#define VC_AVAIL			(vc_available_flag == OPC_TRUE)

#define VP_SETUP			(pvp_setup_flag == OPC_TRUE)

#define T303_FIRST_EXP		(ATM_TIMER && (intrpt_code == AMSC_ATM_TIMER_T303) && (T303_count == 1))
#define T303_SECOND_EXP		(ATM_TIMER && (intrpt_code == AMSC_ATM_TIMER_T303) && (T303_count == 2))

#define T308_FIRST_EXP		(ATM_TIMER && (intrpt_code == AMSC_ATM_TIMER_T308) && (T308_count == 1))
#define T308_SECOND_EXP		(ATM_TIMER && (intrpt_code == AMSC_ATM_TIMER_T308) && (T308_count == 2))

#define T310_EXP			(ATM_TIMER && (intrpt_code == AMSC_ATM_TIMER_T310))

#define T313_EXP			(ATM_TIMER && (intrpt_code == AMSC_ATM_TIMER_T313))

#define RELREQ_DONE			((release_to_src == OPC_FALSE) && (release_to_dest == OPC_FALSE))

#define FWD_CALL			(call_revisit == OPC_FALSE)

#define	AMSC_ACTIVE_CALL	0

#define REROUTE_CALL_ACTIVE	((intrpt_type == OPC_INTRPT_SELF) && (intrpt_code == AMSC_ACTIVE_CALL))

/* Defines for 'if' conditional expressions within states. */
#define LTRACE_ACTIVE		(debug_mode &&									\
							 (op_prg_odb_ltrace_active ("ams") ||			\
							  op_prg_odb_ltrace_active ("ams_atm") ||		\
							  op_prg_odb_ltrace_active ("ams_atm_mgmt") ||	\
							  op_prg_odb_ltrace_active ("ams_atm_call") || 	\
							  op_prg_odb_ltrace_active (call_ref_trace_str)))

#define LTRACE_DB_ACTIVE		(op_prg_odb_ltrace_active ("db_all"))

#define LTRACE_CONNECT_ACTIVE 	(LTRACE_DB_ACTIVE || op_prg_odb_ltrace_active ("connect"))

#define LTRACE_STATE_ACTIVE 	(LTRACE_DB_ACTIVE || op_prg_odb_ltrace_active ("state"))

#define LTRACE_CALL_ACTIVE	 	(LTRACE_DB_ACTIVE || op_prg_odb_ltrace_active ("call"))

#define LTRACE_CALLREF_ACTIVE	(LTRACE_DB_ACTIVE || op_prg_odb_ltrace_active (call_ref_trace_str))

#define LTRACE_PVP_ACTIVE		(op_prg_odb_ltrace_active (pvp_call_ref_trace_str))

#define LTRACE_DTL_ACTIVE		(op_prg_odb_ltrace_active ("dtl"))

#define LTRACE_CRANKBACK		(op_prg_odb_ltrace_active ("crankback") || \
								op_prg_odb_ltrace_active ("ams_atm_call") || \
								op_prg_odb_ltrace_active ("ams"))

#define INSTALL_TRACE(trace_struct)	\
	trace_struct.label_trace = LTRACE_ACTIVE;

/* Procedure declarations. */
static void		ams_atm_call_net_sv_init ();
static Boolean 	ams_atm_call_net_revisit (int, int, int);
static void 	ams_atm_call_net_next_hop_update (int, int, int, Boolean);
static void		ams_atm_call_net_pvp_next_hop_update (int vpi_value);
static void		ams_atm_call_net_final_hop_updates (int, int, int);
static void		ams_atm_call_net_pnni_module_intrpt (int, int);
static void		ams_atm_cnet_error (const char*, const char*, const char*);
static Boolean	ams_atm_call_net_route_validate (int, Boolean, int);

/* Crankback procedures	*/
static Boolean	ams_atm_call_net_crankback_handle ();
static void		ams_atm_call_net_crankback_blocked_node_handle (PnniT_Djk_TDB* tdb_ptr);
static void 	ams_atm_call_net_crankback_restore_links ();
static Objid	ams_atm_call_net_obtain_module_objid (int atm_addr);

extern void		ams_objid_convert (Objid, char*);
extern void 	ams_atm_state_print (AtmT_ATM_State*);
extern int      ams_atm_next_node_order_get (AtmT_ATM_State*, int);
extern void     ams_tm_initialize_abr_parameters (AtmT_VC_Desc* vc_ptr);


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
	AtmT_ATM_State*	        		atm_state_ptr                                   ;
	AtmT_Call_Desc*	        		call_dsptr                                      ;
	int	                    		my_pro_id                                       ;
	char	                   		pid_string [128]                                ;
	Objid	                  		my_id                                           ;
	AtmT_Dr_Route_Info*	    		route_info_ptr                                  ;
	Objid	                  		layer_module_id                                 ;
	Objid	                  		tlx_module_id                                   ;
	int	                    		to_layer_stream_index                           ;
	AtmT_Trace_Info	        		tr_info                                         ;
	Boolean	                		debug_mode                                      ;
	Boolean	                		release_to_src                                  ;
	Boolean	                		release_to_dest                                 ;
	Boolean	                		send_or_resend_release                          ;
	int	                    		route_index                                     ;
	int	                    		cause_value                                     ;
	Evhandle	               		T303_evhandle                                   ;	/* Timer variables.  */
	Evhandle	               		T308_evhandle                                   ;
	Evhandle	               		T310_evhandle                                   ;
	Evhandle	               		T313_evhandle                                   ;
	int	                    		T303_count                                      ;
	int	                    		T308_count                                      ;
	char	                   		call_ref_trace_str [25]                         ;	/* call trace string variable  */
	AtmT_Connection_Handle*			conn_handle_ptr                                 ;
	Objid	                  		node_id                                         ;
	char	                   		node_name [OMSC_HNAME_MAX_LEN]                  ;
	Objid	                  		pnni_module_objid                               ;
	int	                    		pnni_metric                                     ;
	char	                   		pvp_call_ref_trace_str [25]                     ;
	int	                    		dyn_rte_protocol                                ;
	List*	                  		pref_route_list_ptr                             ;	/* Stack containing the prefered hops for this call  */
	int	                    		my_atm_addr                                     ;
	PnniT_Crankback_IE*	    		crankback_ie                                    ;	/* PNNI crankback information element  */
	Boolean	                		dtl_source_flag                                 ;	/* Record if this node made a routing decision  */
	PnniT_DTL*	             		copy_dtl_ptr                                    ;	/* Copy of DTL; may be necessary for crankback  */
	AtmT_Node_Id*	          		atm_node_id_ptr                                 ;	/* AtmT_Node_Id representation necessary for PNNI  */
	List*	                  		copy_route_lptr                                 ;	/* Copy of list of nodes traversed in the call  */
	List*	                  		restore_link_ig_lptr                            ;	/* List of links to restore after crankback has found an alternate  */
	                        		                                                	/* route to the destination                                         */
	char*	                  		egress_port_name                                ;	/* Port specific name  */
	int	                    		egress_vpi                                      ;	/* User specified egress VPI  */
	int	                    		egress_vci                                      ;	/* User specified egress VCI  */
	AtmT_Peer_Group_Id*	    		atm_pg_id_ptr                                   ;	/* AtmT_Peer_Group_Id representation needed for PNNI  */
	Objid	                  		source_node_objid                               ;	/* Object ID of the source node of the connection  */
	AtmT_Node_Id*	          		calling_party_node_id                           ;	/* PNNI Node ID of the calling party node  */
	AtmT_Node_Id*	          		called_party_node_id                            ;	/* PNNI Node ID of the called party node  */
	List*	                  		copy_record_rte_ptr                             ;	/* Copy of the list of nodes and links traversed for the record  */
	                        		                                                	/* route option if the node cranks back                          */
	Boolean	                		reroute_on_failure                              ;	/* Flag to indicate to reroute the SPVC due to failure  */
	                        		                                                	/* This flag is set and reset after every reroute       */
	int	                    		num_spvc_reroute_attempts                       ;	/* Number of attempts to reroute the SPVC  */
	int	                    		spvc_reroute_attempts                           ;	/* Number of SPVC Reroute attempts  */
	OmsT_Dist_Handle	       		spvc_reroute_timer_dsptr                        ;	/* Time between reroute attempts  */
	Boolean	                		pvp_used_for_call_flag                          ;	/* Flag to indicate that this is a VC setup within a PVP  */
	Boolean	                		pvp_setup_flag                                  ;	/* Flag to indicate that this is a SPVP setup  */
	Boolean	                		svcc_connection                                 ;	/* Flag to indicate whether this is an SVCC connection  */
	int	                    		crankback_attempts                              ;	/* Number of crankback attempts tried  */
	Boolean	                		reroute_on_crankback                            ;	/* Flag to indicate to reroute the SPVC due to crankback by either  */
	                        		                                                	/* Distance vector routing or PNNI                                  */
	} ams_atm_call_net_v3_state;

#define atm_state_ptr           		op_sv_ptr->atm_state_ptr
#define call_dsptr              		op_sv_ptr->call_dsptr
#define my_pro_id               		op_sv_ptr->my_pro_id
#define pid_string              		op_sv_ptr->pid_string
#define my_id                   		op_sv_ptr->my_id
#define route_info_ptr          		op_sv_ptr->route_info_ptr
#define layer_module_id         		op_sv_ptr->layer_module_id
#define tlx_module_id           		op_sv_ptr->tlx_module_id
#define to_layer_stream_index   		op_sv_ptr->to_layer_stream_index
#define tr_info                 		op_sv_ptr->tr_info
#define debug_mode              		op_sv_ptr->debug_mode
#define release_to_src          		op_sv_ptr->release_to_src
#define release_to_dest         		op_sv_ptr->release_to_dest
#define send_or_resend_release  		op_sv_ptr->send_or_resend_release
#define route_index             		op_sv_ptr->route_index
#define cause_value             		op_sv_ptr->cause_value
#define T303_evhandle           		op_sv_ptr->T303_evhandle
#define T308_evhandle           		op_sv_ptr->T308_evhandle
#define T310_evhandle           		op_sv_ptr->T310_evhandle
#define T313_evhandle           		op_sv_ptr->T313_evhandle
#define T303_count              		op_sv_ptr->T303_count
#define T308_count              		op_sv_ptr->T308_count
#define call_ref_trace_str      		op_sv_ptr->call_ref_trace_str
#define conn_handle_ptr         		op_sv_ptr->conn_handle_ptr
#define node_id                 		op_sv_ptr->node_id
#define node_name               		op_sv_ptr->node_name
#define pnni_module_objid       		op_sv_ptr->pnni_module_objid
#define pnni_metric             		op_sv_ptr->pnni_metric
#define pvp_call_ref_trace_str  		op_sv_ptr->pvp_call_ref_trace_str
#define dyn_rte_protocol        		op_sv_ptr->dyn_rte_protocol
#define pref_route_list_ptr     		op_sv_ptr->pref_route_list_ptr
#define my_atm_addr             		op_sv_ptr->my_atm_addr
#define crankback_ie            		op_sv_ptr->crankback_ie
#define dtl_source_flag         		op_sv_ptr->dtl_source_flag
#define copy_dtl_ptr            		op_sv_ptr->copy_dtl_ptr
#define atm_node_id_ptr         		op_sv_ptr->atm_node_id_ptr
#define copy_route_lptr         		op_sv_ptr->copy_route_lptr
#define restore_link_ig_lptr    		op_sv_ptr->restore_link_ig_lptr
#define egress_port_name        		op_sv_ptr->egress_port_name
#define egress_vpi              		op_sv_ptr->egress_vpi
#define egress_vci              		op_sv_ptr->egress_vci
#define atm_pg_id_ptr           		op_sv_ptr->atm_pg_id_ptr
#define source_node_objid       		op_sv_ptr->source_node_objid
#define calling_party_node_id   		op_sv_ptr->calling_party_node_id
#define called_party_node_id    		op_sv_ptr->called_party_node_id
#define copy_record_rte_ptr     		op_sv_ptr->copy_record_rte_ptr
#define reroute_on_failure      		op_sv_ptr->reroute_on_failure
#define num_spvc_reroute_attempts		op_sv_ptr->num_spvc_reroute_attempts
#define spvc_reroute_attempts   		op_sv_ptr->spvc_reroute_attempts
#define spvc_reroute_timer_dsptr		op_sv_ptr->spvc_reroute_timer_dsptr
#define pvp_used_for_call_flag  		op_sv_ptr->pvp_used_for_call_flag
#define pvp_setup_flag          		op_sv_ptr->pvp_setup_flag
#define svcc_connection         		op_sv_ptr->svcc_connection
#define crankback_attempts      		op_sv_ptr->crankback_attempts
#define reroute_on_crankback    		op_sv_ptr->reroute_on_crankback

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	ams_atm_call_net_v3_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((ams_atm_call_net_v3_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif


static void
ams_atm_call_net_sv_init ()
	{
	AtmT_Mgmt_Interface*	mgmt_if_ptr;
	char					temp_str [20] = "Unknown";
	List	           		proc_record_handle_list;
	int             		record_handle_list_size;
	OmsT_Pr_Handle  		process_record_handle;

	/** This procedure initializes the state variables that	**/
	/** are not available directly from the parent process.	**/
	FIN (ams_atm_call_mid_mod_sv_init ());

	/* Obtain the module's object ID. */
	my_id = op_id_self ();
	
	/* Obtain the node's objid	*/
	node_id = op_topo_parent (my_id);
	
	/* Obtain the node's atm address */
	ams_atm_obtain_atm_address (node_id, &my_atm_addr);
	
	/* Initialize the node name to be Unknown 	*/
	strcpy (node_name, temp_str);
	
	/* Obtain the hierarchical name of this node	*/
	oms_tan_hname_get (node_id, node_name);

	/* Obtain process ID of this ATM process for trace statements. */
	my_pro_id = op_pro_id (op_pro_self ());

	/* Set up the display string. */
	sprintf (pid_string, "ams_atm_call_net PID (%d)", my_pro_id);

	/* Read in and set state variable values. */
	mgmt_if_ptr = (AtmT_Mgmt_Interface*) op_pro_parmem_access ();
	if (mgmt_if_ptr == OPC_NIL)
		ams_atm_cnet_error ("Unable to get state record from parent memory.", OPC_NIL, OPC_NIL);
	
	atm_state_ptr 			= mgmt_if_ptr->asptr;
	layer_module_id 		= mgmt_if_ptr->layer_module_objid;
	tlx_module_id 			= mgmt_if_ptr->tlx_module_objid;
	to_layer_stream_index 	= mgmt_if_ptr->to_layer_strm_index;
	route_info_ptr			= mgmt_if_ptr->rte_info_ptr;
	conn_handle_ptr			= mgmt_if_ptr->sig_conn_handle_ptr;
	spvc_reroute_attempts	= mgmt_if_ptr->spvc_retry_attempts;
	spvc_reroute_timer_dsptr= mgmt_if_ptr->spvc_retry_timer_dsptr;
	
	/* Trace information for message sending. */
	tr_info.pid_str 	= pid_string;
	tr_info.asptr 		= atm_state_ptr;

	/* Store state of debug mode. */
	debug_mode = op_sim_debug ();

	/* Set the routing index to 0. */
	route_index = 0;

	/* Initialize the flag that indicates	*/
	/* whether to send or resend the release*/
	/* messages in the release indication 	*/
	/* state. In some situations, these 	*/
	/* messages should not be resent.		*/
	send_or_resend_release = OPC_TRUE;
	
	/* Flag to indicate to reroute SPVC		*/
	/* connections on a failure				*/
	reroute_on_failure = OPC_FALSE;
	
	/* Flag to indicate to reroute the SPVC	*/
	/* conection due to crankback			*/
	reroute_on_crankback = OPC_FALSE;
	
	/* Initialize the PVP setup flags	*/
	pvp_used_for_call_flag = OPC_FALSE;
	pvp_setup_flag = OPC_FALSE;
	
	/* Initialize the SVCC connection flag	*/
	svcc_connection = OPC_FALSE;
	
	/* Number of tries to reroute an SPVC	*/
	num_spvc_reroute_attempts = 0;
	
	/* Initialize the number of crankback attempts	*/
	crankback_attempts = 0;
	
	/* Initialize the copy for the DTL	*/
	copy_dtl_ptr = OPC_NIL;

	/* Set the release cause to 'no route',	*/
	/* which will be the default value if	*/
	/* no route is available. 				*/
	cause_value = AMSC_ATM_REL_CAUSE_NO_ROUTE;
	
	/* Allocate memory for the PNNI Crankback information element	*/
	/* and initialize to the non-rerouting default value			*/
	crankback_ie = pnni_sig_crankback_ie_init ();
	
	op_prg_list_init (&proc_record_handle_list);
	
	oms_pr_process_discover (OPC_OBJID_INVALID, &proc_record_handle_list,
		"node objid",	OMSC_PR_OBJID,		node_id,
		"protocol", 	OMSC_PR_STRING,		"pnni",
		OPC_NIL);

	/* If the PNNI process registered itself, then there*/
	/* must be a valid match							*/
	record_handle_list_size = op_prg_list_size (&proc_record_handle_list);
	
	if (record_handle_list_size > 1)
		{
		/* An error should be created if there are more	    */
		/* than one PNNI process in the local node,			*/
		op_sim_end ("Error: Several PNNI processes found in the node", "", "", "");
		}
	if (record_handle_list_size == 1)
		{
		/*	Obtain a handle on the process record.	*/
		process_record_handle = (OmsT_Pr_Handle) op_prg_list_remove (&proc_record_handle_list, 
																	 OPC_LISTPOS_HEAD);

		/* Obtain the module objid for the PNNI module. 		*/
		if (oms_pr_attr_get (process_record_handle, "module objid", 
							 OMSC_PR_OBJID, &pnni_module_objid) == OPC_COMPCODE_FAILURE)
			
			ams_atm_cnet_error ("Unable to get module objid of PNNI module.", OPC_NIL, OPC_NIL);
		
		if (oms_pr_attr_get (process_record_handle, "metric", 
							 OMSC_PR_INT32, &pnni_metric)	== OPC_COMPCODE_FAILURE)
			
			ams_atm_cnet_error ("Unable to get the PNNI metric", OPC_NIL, OPC_NIL);
		}
	
	/* The only cell in the list has been removed. Nothing else to free.	*/

	FOUT;
	}


static Boolean
ams_atm_call_net_revisit (int call_ref, int port_value, int call_retry_count)
	{
	Boolean			call_revisited;
	AtmT_Call_Desc*	call_desc_ptr;
	char			disp_string [128];

	/** This procedure determines if the call has been		**/
	/** routed through this node before.  It also cleans	**/
	/** out old call references as well.					**/
	FIN (ams_atm_call_net_revisit (call_ref, port_value, call_retry_count));
	
	/* Determine if the call has been routed through this	*/
	/* node before.											*/
	if ((call_desc_ptr = ams_atm_call_access (atm_state_ptr->call_mapping, call_ref)) == OPC_NIL)
		{
		call_revisited = OPC_FALSE;
		}
	else
		{
		/* There is already a call created with this	*/
		/* call reference, so it is already in progress.*/
		call_revisited = OPC_TRUE;
	
		/* Determine if the 'setup' message is a repeat	*/
		/* from the previous node or another 'setup'	*/
		/* message that has made it around to this node	*/
		/* via a circuitous route.						*/
		if (port_value == call_desc_ptr->to_src_port)
			{
			/* The call 'setup' message is a repeat.	*/
	
			if (LTRACE_ACTIVE)
				{
				sprintf (disp_string, "SETUP message from network for call with reference # = %d.", call_ref);
				
				op_prg_odb_print_major (pid_string, "Received CELL from ATM Translation module.", 
										disp_string, "Call is already in progress.", 
										"Dropping SETUP message.", OPC_NIL);
				}
			}
		else
			{
	        /* The 'setup' message is another 'setup'	*/
			/* for the same call that has been routed	*/
			/* back to this place.						*/
			/* Send a 'release complete' message to the node	*/
			/* that sent the 'release' message.					*/
			if (LTRACE_ACTIVE)
				{
				sprintf (disp_string, "SETUP message from network for call with reference # = %d.", call_ref);
				
				op_prg_odb_print_major (pid_string, "Received CELL from ATM Translation module.", 
										disp_string, "Call is already routed through this node.",
										"Sending RELEASE COMPLETE message.", OPC_NIL);
				}
	
			INSTALL_TRACE (tr_info);
			crankback_ie->cause = PNNIC_CRANKBACK_NO_ROUTE;
			ams_atm_release_complete_message_send (&tr_info, conn_handle_ptr [port_value], call_ref, 
													call_retry_count, port_value, 
													AMSC_ATM_REL_CAUSE_NO_ROUTE, crankback_ie);
			}
		}

	FRET (call_revisited);
	}


static void
ams_atm_call_net_next_hop_update (int port_value, int vpi_value, int vci_value, Boolean rev_dir_flag)
	{
	AtmT_Port_Desc*	pdesc_ptr;
	AtmT_VP_Desc*	vp_ptr;
	AtmT_VC_Desc*	vc_ptr;
	char*			port_num_str = OPC_NIL;

	/** This procedure udpates the call and VC data structures to 	**/
	/** be consistent with the new next hop information.			**/
	FIN (ams_atm_call_net_next_hop_update (port_value, vpi_value, vci_value, rev_dir_flag));

	/* The call can be routed and the bandwidth	*/
	/* is available to be allocated.			*/
	/* Setup the to destination VP/VC data.		*/
	call_dsptr->to_dest_port = port_value;
	call_dsptr->to_dest_vpi  = vpi_value;
	call_dsptr->to_dest_vci  = vci_value;
				
	/* Store the next hop information in the VC	*/
	/* data structure. Make sure that we are 	*/
	/* not updating an UNSET VPI/VCI's next hop	*/
	/* information.		    					*/
	if ((call_dsptr->to_src_vpi != AMSC_ATM_VPI_UNSET) &&
        (call_dsptr->to_src_vci != AMSC_ATM_VCI_UNSET))
		{
		pdesc_ptr = &atm_state_ptr->port_data.port_array [call_dsptr->to_src_port];
		vp_ptr    = &pdesc_ptr->vp_data.vp_array [call_dsptr->to_src_vpi];
		vc_ptr    = vp_ptr->vc_array [call_dsptr->to_src_vci];
		
		vp_ptr->next_output_port = port_value;
		vp_ptr->next_output_vpi = vpi_value;
		
		vc_ptr->forward_flag = OPC_TRUE;
		vc_ptr->next_output_port = port_value;
		vc_ptr->next_output_vpi  = vpi_value;
		vc_ptr->next_output_vci  = vci_value;
		vc_ptr->to_dest_dir      = OPC_TRUE;
		}
					
	/* Allocate the bandwidth for the return call 	*/
	/* direction and setup the other required 		*/
	/* fields.										*/
	vc_ptr = ams_atm_vp_vc_alloc (atm_state_ptr, port_value, vpi_value, vci_value, 
								  call_dsptr->qos_desc.the_class, call_dsptr->traf_contract_ptr, 
								  call_dsptr->qos_parms_ptr, rev_dir_flag);
	
	if (vc_ptr == OPC_NIL)
		{
		port_num_str = ams_atm_obtain_port_name_from_int_port (atm_state_ptr, port_value);
		
		/* Unable to allocate duplicate VC	*/
		/* VC is already in use.			*/
		ams_atm_duplicate_vc_log_write (vpi_value, vci_value, port_num_str, 
								call_dsptr->traf_contract_ptr->connection_name, 
								call_dsptr->conn_type, call_dsptr->qos_desc.the_class);
		
		FOUT;
		}
	
	/* Increment the number of calls if this	*/
	/* is not a VC setup within the PVP			*/
	if (!((vpi_value > AMSC_ATM_DEFAULT_VPI) && (call_dsptr->conn_type == AtmC_Conn_Type_SVC)))
		{
		/* Increment the number of calls on this node	*/
		ams_atm_node_call_count_increment (atm_state_ptr);
		
		/* Increment the number of calls on this port	*/
		ams_atm_port_call_count_increment (atm_state_ptr, port_value);
		}
	
	vc_ptr->call_desc_ptr    = call_dsptr;
	vc_ptr->forward_flag     = OPC_TRUE;
	vc_ptr->next_output_port = call_dsptr->to_src_port;
	vc_ptr->next_output_vpi  = call_dsptr->to_src_vpi;
	vc_ptr->next_output_vci  = call_dsptr->to_src_vci;
	vc_ptr->to_dest_dir      = OPC_FALSE;
	
	/* Allocate the bandwidth for the return call 	*/
	/* direction and setup the other required 		*/
	/* fields.										*/
	pdesc_ptr = &atm_state_ptr->port_data.port_array [port_value];
	vp_ptr    = &pdesc_ptr->vp_data.vp_array [vpi_value];
	vp_ptr->next_output_port = call_dsptr->to_src_port;
	vp_ptr->next_output_vpi  = call_dsptr->to_src_vpi;

	/* Initialize the ABR parameters for	*/
	/* this connection if this is an ABR VC	*/
	if (call_dsptr->qos_desc.the_class == AMSC_QOS_CLASS_ABR)
		ams_tm_initialize_abr_parameters (vc_ptr);


	FOUT;
	}
	
	
static void	
ams_atm_call_net_pvp_next_hop_update (int vpi_value)
	{
	AtmT_Port_Desc*	pdesc_ptr;
	AtmT_VP_Desc*	vp_ptr;
	
	/** Update the next hop information for the PVP	**/
	FIN (ams_atm_call_net_pvp_next_hop_update (vpi_value));
	
	/* Foward Direction	*/
	pdesc_ptr = &atm_state_ptr->port_data.port_array [call_dsptr->to_src_port];
	vp_ptr    = &pdesc_ptr->vp_data.vp_array [call_dsptr->to_src_vpi];
	
	vp_ptr->next_output_port = call_dsptr->to_dest_port;
	vp_ptr->next_output_vpi = vpi_value;
	
	/* Reverse Direction	*/
	pdesc_ptr = &atm_state_ptr->port_data.port_array [call_dsptr->to_dest_port];
	vp_ptr    = &pdesc_ptr->vp_data.vp_array [vpi_value];
	
	vp_ptr->next_output_port = call_dsptr->to_src_port;
	vp_ptr->next_output_vpi  = call_dsptr->to_src_vpi;
	
	FOUT;
	}
	

static void
ams_atm_call_net_final_hop_updates (int port_value, int vpi_value, int vci_value)
	{
	AtmT_Port_Desc*	pdesc_ptr;
	AtmT_VP_Desc*	vp_ptr;
	AtmT_VC_Desc*	vc_ptr;
	
	char			disp_str [128] = "\0";
	
	/** This procedure udpates the call and VC data structures to 	**/
	/** be consistent with the final and new next hop information.	**/
	FIN (ams_atm_call_net_final_hop_updates (port_value, vpi_value, vci_value));
	
	/* Store the next hop information in the VP and VC ds.	*/
	pdesc_ptr = &atm_state_ptr->port_data.port_array [call_dsptr->to_src_port];
	vp_ptr    = &pdesc_ptr->vp_data.vp_array [call_dsptr->to_src_vpi];
	
	/* If this is a PVP, update the VP ds	*/
	if (call_dsptr->conn_type == AtmC_Conn_Type_SPVP || 
		call_dsptr->conn_type == AtmC_Conn_Type_PVP)
		{
		vp_ptr->next_output_port = port_value;
		vp_ptr->next_output_vpi  = vpi_value;
		vp_ptr->vp_switched = OPC_TRUE;
		
		if (LTRACE_PVP_ACTIVE)
			{
			sprintf (disp_str, "Next Output port for PVP [%d] is [%d] for this port [%d]", 
					 vp_ptr->next_output_vpi, vp_ptr->next_output_port, call_dsptr->to_src_port);
			
			op_prg_odb_print_major ("Input port", disp_str, OPC_NIL);
			}
			

		}
	
	else  /* This could be an SVC or an SPVC. Update the VCI swapping info also */
		{
		vc_ptr    = vp_ptr->vc_array [call_dsptr->to_src_vci];

		/* Update network to destination node information.		*/
		vc_ptr->forward_flag     = OPC_TRUE;
		vc_ptr->next_output_port = port_value;
		vc_ptr->next_output_vpi  = vpi_value;
		vc_ptr->next_output_vci  = vci_value;
		vc_ptr->to_dest_dir      = OPC_TRUE;
		}
	
	
	/************************************************************/	
	/** Perform similar updates for the other side of the call **/
	/************************************************************/	
					
	/* Allocate the bandwidth for the return call 	*/
	/* direction and setup the other required 		*/
	/* fields.										*/
	pdesc_ptr = &atm_state_ptr->port_data.port_array [port_value];
	vp_ptr    = &pdesc_ptr->vp_data.vp_array [vpi_value];
	
	/* If this is a PVP, update the VP ds	*/
	if (call_dsptr->conn_type == AtmC_Conn_Type_SPVP || 
		call_dsptr->conn_type == AtmC_Conn_Type_PVP)
		{
		vp_ptr->next_output_port = call_dsptr->to_src_port;
		vp_ptr->next_output_vpi  = call_dsptr->to_src_vpi;
		vp_ptr->vp_switched = OPC_TRUE;

		if (LTRACE_PVP_ACTIVE)
			{
			sprintf (disp_str, "Next Output port for PVP [%d] is [%d] for this port [%d]", 
					 vp_ptr->next_output_vpi, vp_ptr->next_output_port, port_value);
			
			op_prg_odb_print_major ("Output port", disp_str, OPC_NIL);
			}
		
		}
	
	else  /* This could be an SVC or an SPVC. Update the VCI swapping info also */
		{
		vc_ptr    = vp_ptr->vc_array [vci_value];

		/* Update network to source node information.	*/
		vc_ptr->forward_flag     = OPC_TRUE;
		vc_ptr->next_output_port = call_dsptr->to_src_port;
		vc_ptr->next_output_vpi  = call_dsptr->to_src_vpi;
		vc_ptr->next_output_vci  = call_dsptr->to_src_vci;
		vc_ptr->to_dest_dir      = OPC_FALSE;
		}

	FOUT;
	}

static void
ams_atm_call_net_pnni_module_intrpt (int port_id, int service_category)
	{
	Ici*	iciptr;
	
	/** This function interrupts the PNNI module	**/
	/** whenever there is a change in the qos level	**/
	/** parameters or bandwidth.					**/
	FIN (ams_atm_call_net_pnni_module_intrpt (<args>));
	
	iciptr = op_ici_create ("pnni_change_ici");
	op_ici_attr_set (iciptr, "port_id", port_id);
	op_ici_attr_set (iciptr, "service_category", service_category);
	op_ici_install (iciptr);
	
	op_intrpt_schedule_remote (op_sim_time (), PNNIC_UPDATE_INTRPT, pnni_module_objid);
	
	op_ici_install (OPC_NIL);
	
	FOUT;
	}

static Boolean
ams_atm_call_net_route_validate (int qos_class, Boolean rev_dir_flag, int next_output_vpi)
	{
	int			vpi_value_allocated;
	int			vpi_value = next_output_vpi;
	int			vci_value = AMSC_ATM_VCI_UNSET;
	int			next_node_order = AMSC_ATM_NEXT_NODE_ORDER_UNSET;
	char		disp_string [128] = "\0";
	Compcode	status;
	Boolean		route_available_flag = OPC_TRUE;
	
	/** When this function is called, the dynamic routing **/
	/** has already determined a path to the destination. **/
	/** This function validates that path by executing 	  **/
	/** the call admission control algorithm. It also 	  **/
	/** tries to determine the VPI/VCI for this call.	  **/
	FIN (ams_atm_call_net_route_validate (<args>));
	
	
	/* The call can be routed. First verify		*/
	/* that the port chosen is not the same		*/
	/* port on which the SETUP request arrived.	*/
	/* If so, then this port may not be used.	*/
	if (call_dsptr->to_dest_port == call_dsptr->to_src_port)
		{
		/* This is the same port on which the 	*/
		/* the SETUP request arrived.	   		*/
		/* This port is not valid.				*/
		if (LTRACE_ACTIVE)
			{
			op_prg_odb_print_major (pid_string, 
				"Call Rejected as Outgoing Port is the same as incoming port", OPC_NIL);
			}
		
		if (RTE_PROTOCOL_IS_PNNI)
			{
			/* Set the crankback message that no route is found	*/
			pnni_sig_crankback_ie_set (crankback_ie, PnniC_Blocked_Node, PNNIC_CRANKBACK_USER_CELL_RATE_NA,
				node_id, OPC_INT_UNDEF);
			}
		
		FRET (OPC_FALSE);
		}
	
	if (pvp_setup_flag) 
		{
		/* If this is a PVP setup, check if VP 1 can	*/
		/* accomodate this call's traffic contract.		*/
		
		/* Determine next node order */
		next_node_order = ams_atm_next_node_order_get (atm_state_ptr, call_dsptr->to_dest_port);

		switch (next_node_order)
			{
			case AMSC_ATM_NEXT_NODE_ORDER_HIGHER:
				{
				if (ams_atm_vp_supports_traffic (atm_state_ptr, call_dsptr->to_dest_port, AMSC_ATM_DEFAULT_VPI, 
												 call_dsptr->traf_contract_ptr, call_dsptr->qos_parms_ptr, 
												 qos_class, rev_dir_flag) == OPC_TRUE)
					{
					call_dsptr->to_dest_vpi  = AMSC_ATM_VPI_UNSET;
					call_dsptr->to_dest_vci  = AMSC_ATM_VCI_UNSET;
					}
				else
					{
					/* VP1 does not support the traffic. Do not		*/
					/* setup the VP.								*/					
				
					if (LTRACE_PVP_ACTIVE)
						{
						sprintf (disp_string, "The traffic contract requested by the PVP cannot be supported by outgoing port (%d)", 
								 call_dsptr->to_dest_port);
						
						op_prg_odb_print_major (pid_string, disp_string, 
							"Reject the PVP and destroy this process", OPC_NIL);
						}
					
					if (RTE_PROTOCOL_IS_PNNI)
						{
						/* PNNI Crankback: Insufficient resources at the succeeding end of the 	*/
						/* link. Call or party clearing message is returned with a crankback IE	*/
						/* Set type to Blocked_Node so we do not try to reroute to this node 	*/
						pnni_sig_crankback_ie_set (crankback_ie, PnniC_Blocked_Node, PNNIC_CRANKBACK_USER_CELL_RATE_NA,
							node_id, OPC_INT_UNDEF);
						}
					
					FRET (OPC_FALSE);
					}
				
				break;
				}
				
			case AMSC_ATM_NEXT_NODE_ORDER_LOWER:
				{	
				if (ams_atm_vp_supports_traffic (atm_state_ptr, call_dsptr->to_dest_port, AMSC_ATM_DEFAULT_VPI, 
												 call_dsptr->traf_contract_ptr, call_dsptr->qos_parms_ptr, 
												 qos_class, rev_dir_flag) == OPC_TRUE)
					{
					/* VP1 supports the traffic. Allocate a new VP 	*/
					/* on the specified port.						*/
					vpi_value_allocated = ams_atm_vp_alloc (atm_state_ptr, call_dsptr->to_dest_port, -1, 
															qos_class, call_dsptr->traf_contract_ptr, 
															call_dsptr->qos_parms_ptr, rev_dir_flag);
					
					/* Increment the number of calls on this node	*/
					ams_atm_node_call_count_increment (atm_state_ptr);
					
					/* Increment the number of calls on this port	*/
					ams_atm_port_call_count_increment (atm_state_ptr, call_dsptr->to_dest_port);
					
					call_dsptr->to_dest_vpi  = vpi_value_allocated;
					call_dsptr->to_dest_vci  = AMSC_ATM_VCI_UNSET;
					
					ams_atm_call_net_pvp_next_hop_update (vpi_value_allocated);
					
					if (RTE_PROTOCOL_IS_PNNI)
						{
						/* Interrupt the pnni module indicating change in bandwidth allocation	*/ 
						ams_atm_call_net_pnni_module_intrpt (call_dsptr->to_dest_port, qos_class);
						}
			
					if (LTRACE_PVP_ACTIVE)
						{
						sprintf (disp_string, "A PVP is being setup on outgoing port (%d) with VPI (%d)", 
								 call_dsptr->to_dest_port, vpi_value_allocated);
						
						op_prg_odb_print_major (pid_string, disp_string, OPC_NIL);
						}
					}
				else
					{
					/* VP1 does not support the traffic. Do not		*/
					/* setup the VP.								*/				
				
					if (LTRACE_PVP_ACTIVE)
						{
						sprintf (disp_string, "The traffic contract requested by the PVP cannot be supported by outgoing port (%d)", 
								 call_dsptr->to_dest_port);
						
						op_prg_odb_print_major (pid_string, disp_string, 
							                    "Reject the PVP and destroy this process", OPC_NIL);
						}
					
					if (RTE_PROTOCOL_IS_PNNI)
						{
						/* PNNI Crankback: Insufficient resources at the succeeding end of the 	*/
						/* link. Call or party clearing message is returned with a crankback IE	*/
						/* Set type to Blocked_Node so we do not try to reroute to this node 	*/
						pnni_sig_crankback_ie_set (crankback_ie, PnniC_Blocked_Node, PNNIC_CRANKBACK_USER_CELL_RATE_NA,
							node_id, OPC_INT_UNDEF);
						}
					
					FRET (OPC_FALSE);
					}
				
				break;
				}
			}	
		}	
	else 
		{
		/* A route is available to the destination and this is 	*/
		/* not a PVP setup. Find a VC on the VP.				*/

		/* Attempt to find VP and VC value on port.	*/
		status = ams_atm_avail_vp_vc_find (atm_state_ptr, call_dsptr->to_dest_port, &vpi_value, 
										   &vci_value, call_dsptr->traf_contract_ptr, 
										   call_dsptr->qos_parms_ptr, call_dsptr->qos_desc.the_class, 
										   rev_dir_flag, crankback_ie);
		
		if (status == OPC_COMPCODE_FAILURE)
			{
			/* There in insufficient bandwidth	*/
			/* for this call on this port; try	*/
			/* the next best port, as chosen by	*/
			/* the routing process.				*/
  
			/* Set the release cause. 			*/
			cause_value = AMSC_ATM_REL_CAUSE_USER_CELL_RATE;
				
			/* Trace statements. 				*/
			if (LTRACE_ACTIVE)
				{
				sprintf (disp_string, "Insufficient bandwidth available port (%d).", 
						 call_dsptr->to_dest_port);
				
				op_prg_odb_print_major (pid_string, "Unable to route potential call.",
										disp_string, OPC_NIL);
				}
			
			if (RTE_PROTOCOL_IS_PNNI)
				{
				/* PNNI Crankback: Insufficient resources at the succeeding end of the 	*/
				/* link. Call or party clearing message is returned with a crankback IE	*/
				/* Set type to Blocked_Node so we do not try to reroute to this node 	*/
				pnni_sig_crankback_ie_set (crankback_ie, PnniC_Blocked_Node, PNNIC_CRANKBACK_USER_CELL_RATE_NA,
					node_id, OPC_INT_UNDEF);
				}
	
			FRET (OPC_FALSE);
				
			}
		
		else
			{
			/* Set the route flag to true. 						*/
			route_available_flag = OPC_TRUE;
		
			/* Set the call status. 							*/
			call_dsptr->status =  AMSC_ATM_CALL_STATUS_OUT_CALL_PROC;

			/* At this stage find out who has the precedence to */
			/* control the VPI/VCI assignement on this port.	*/
			/* If the succeeding node has a higher precedence	*/
			/* then the SETUP message will be sent without a 	*/
			/* VPI/VCI assignment, otherwise this node will 	*/
			/* assign a VPI/VCI. Note that this precedence order*/
			/* has been mutually establised before any call was */
			/* started and will hold good for any call(s) that 	*/
			/* that use this port.								*/
			next_node_order = ams_atm_next_node_order_get (atm_state_ptr, call_dsptr->to_dest_port);

			switch (next_node_order)
				{
				case AMSC_ATM_NEXT_NODE_ORDER_HIGHER:
					{
					if (pvp_used_for_call_flag)
						{
						call_dsptr->to_dest_vpi  = vpi_value;
						call_dsptr->to_dest_vci  = AMSC_ATM_VCI_UNSET;
						}
					else
						{
						call_dsptr->to_dest_vpi  = AMSC_ATM_VPI_UNSET;
						call_dsptr->to_dest_vci  = AMSC_ATM_VCI_UNSET;
						}
						
					break;
					}

				case AMSC_ATM_NEXT_NODE_ORDER_LOWER:
					{
					/* As this is a network element the SETUP message 		*/
					/* will contain VPI/VCI assignments.					*/
					/* Verify that there is a VP and VC available on this	*/
					/* port for this call.  If the completion status 		*/
					/* indicates success, then this port is acceptable to	*/
					/* try as a route.										*/
				
					/* The VPI and VCI values are set before the call   */
					/* forwarded										*/
					
					/* The actual bandwidth allocation  */
					/* for this call made during the 	*/
					/* next hop update call.			*/
					call_dsptr->to_dest_vpi		= vpi_value;
					call_dsptr->to_dest_vci 	= vci_value;
				
					/* Set the new next hop information.	*/
					ams_atm_call_net_next_hop_update (call_dsptr->to_dest_port, vpi_value, 
													  vci_value, rev_dir_flag);
					
					
					if (RTE_PROTOCOL_IS_PNNI)
						{
						/* Interrupt the pnni module indicating change in bandwidth allocation	*/ 
						ams_atm_call_net_pnni_module_intrpt (call_dsptr->to_dest_port, qos_class);
						}

					break;
					}

			 	default:
					{
					if (call_dsptr->call_ref >= 0)
						{
						sprintf (disp_string, "Unable to get next node order info at port %d", 
							     call_dsptr->to_dest_port);
						
						ams_atm_cnet_error (disp_string, OPC_NIL, OPC_NIL);
						}

					break;
					}
				}
			}
		}
	
	FRET (route_available_flag);
	}


static Boolean
ams_atm_call_net_crankback_handle (void)
	{
	PnniT_Djk_TDB*				tdb_ptr = OPC_NIL;
	PnniT_Djk_TDB_Record		*blocked_node_tdb_record_ptr = OPC_NIL, *root_node_tdb_record_ptr = OPC_NIL;
	char*						node_id_str = OPC_NIL;
	char*						pg_id_str = OPC_NIL;
	PnniT_Link_IG*				link_ig_ptr = OPC_NIL;
	Boolean						reroute_flag = OPC_FALSE;
	int							current_level_id;
	AmsT_Rte_Protocol 			rte_protocol = pnni_rte_routing_protocol_get ();
	PrgT_String_Hash_Table*		global_tdb_hash_table_ptr = pnni_rte_support_tdb_htable_get ();
	
	/** Determine whether to reroute in a crankback	**/
	/** and make necessary changes to the TDB.		**/
	FIN (ams_atm_call_net_crankback_handle (<args>));
	
	/* Obtain reference to the DJK TDB 	*/
	if (rte_protocol == AmsC_Rte_Protocol_Exp_PNNI)
		{
		tdb_ptr = pnni_gbl_support_djk_tdb_get();
		}
	else
		{
		pg_id_str = atm_peer_group_id_string_get (atm_pg_id_ptr);
		tdb_ptr = (PnniT_Djk_TDB*) prg_string_hash_table_item_get (global_tdb_hash_table_ptr, pg_id_str);
		op_prg_mem_free (pg_id_str);
		}
	
	/* Allocate memory for the list of link igs that are set inactive 	*/
	/* (so they can be reset after the call is rerouted)				*/
	restore_link_ig_lptr = op_prg_list_create ();	

	switch (crankback_ie->blocked_transit_type)
		{
		case (PnniC_Blocked_Succ_End):
			{
			if (crankback_ie->cause == PNNIC_CRANKBACK_REQUESTED_VPCI_VCI_NA)
				{
				/* This case should not happen. Do not reroute. */
				}
			else
				{	
				atm_node_id_param_get (atm_node_id_ptr, AtmC_Current_Level_Id, &current_level_id);
				if ((dtl_source_flag == OPC_TRUE) && (crankback_ie->level == current_level_id))
					{
					/* This node made a routing decision at this level which resulted 	*/
					/* in crankback. Try creating an alternate route by	setting the 	*/
					/* blocked node/link inactive in the TDB and then remaking the SPT	*/
						
					/* Create the key to get the record for this node from the hash table */
					node_id_str = atm_node_id_string_get (atm_node_id_ptr);
					
					/* Note: This node IS the preceding node (because Blocked_Succ_Node	*/
					/* crankback messages become Blocked_Links from the preceding node)	*/					
					root_node_tdb_record_ptr =
							(PnniT_Djk_TDB_Record *) prg_string_hash_table_item_get (tdb_ptr->nodal_info_htable_ptr, 		
							node_id_str);
				
					op_prg_mem_free (node_id_str);
					
					/* Find the link and set its condition to be DOWN */
					link_ig_ptr = pnni_sig_get_link_on_port (call_dsptr->to_dest_port, root_node_tdb_record_ptr);

					if ((link_ig_ptr != OPC_NIL) && (link_ig_ptr->edge_data_ptr != OPC_NIL))
						{						
						link_ig_ptr->edge_data_ptr->link_condition = PnniC_Link_Condition_Down;
						/* Record the link IG marked inactive so it can be reset later */
						op_prg_list_insert (restore_link_ig_lptr, link_ig_ptr, OPC_LISTPOS_HEAD);
						}
					
					/* Set flag to reroute with the new crankback info */
					reroute_flag = OPC_TRUE;
					}
				else
					{
					/* Set information in the crankback IE before forwarding the release message */
					pnni_sig_crankback_ie_set (crankback_ie, PnniC_Blocked_Link, crankback_ie->cause, 
							node_id, call_dsptr->to_dest_port);
					
					/* Do not reroute */
					}
				}
			
			break;						
			}
						
		case (PnniC_Blocked_Node):
			{
			atm_node_id_param_get (atm_node_id_ptr, AtmC_Current_Level_Id, &current_level_id);
			if ((dtl_source_flag == OPC_TRUE) && (crankback_ie->level == current_level_id))
				{
				/* This node made a routing decision at this level which resulted	*/
				/* in crankback.  Try creating an alternate route by setting all	*/
				/* links to the blocked node (and all higher level representations)	*/
				/* inactive in the TDB and then remaking the SPT.					*/
				ams_atm_call_net_crankback_blocked_node_handle (tdb_ptr);
					
				if (op_prg_list_size (restore_link_ig_lptr) > 0)
					{
					reroute_flag = OPC_TRUE;
					}
				else
					{
					/* If no change was made, do not reroute */
					reroute_flag = OPC_FALSE;
					}
				}
						
			break;
			}
			
		case (PnniC_Blocked_Link):
			{
			atm_node_id_param_get (atm_node_id_ptr, AtmC_Current_Level_Id, &current_level_id);
			if ((dtl_source_flag == OPC_TRUE) && (crankback_ie->level == current_level_id))
				{
				/* This node made a routing decision at this level which resulted 	*/
				/* in crankback. Try creating an alternate route by	setting the 	*/
				/* blocked node/link inactive in the TDB and then remaking the SPT	*/
				
				/* Obtain reference to the TDB record of the preceding node */
				blocked_node_tdb_record_ptr = 
						(PnniT_Djk_TDB_Record *) prg_string_hash_table_item_get (tdb_ptr->nodal_info_htable_ptr, 
						crankback_ie->blocked_transit_ptr->pre_node_id_str);
				
				/* Find the link and set its condition to be DOWN 	*/
				link_ig_ptr = pnni_sig_get_link_on_port (crankback_ie->blocked_transit_ptr->port_id, 
						blocked_node_tdb_record_ptr);
				
				if ((link_ig_ptr != OPC_NIL) && (link_ig_ptr->edge_data_ptr != OPC_NIL))
					{
					link_ig_ptr->edge_data_ptr->link_condition = PnniC_Link_Condition_Down;

					/* Record the link IG marked inactive so it can be reset later */
					op_prg_list_insert (restore_link_ig_lptr, link_ig_ptr, OPC_LISTPOS_HEAD);
					}
				
				reroute_flag = OPC_TRUE;
				}
					 
			break;
			}
		}	
	
	FRET (reroute_flag);
	}


static void		
ams_atm_call_net_crankback_blocked_node_handle (PnniT_Djk_TDB* tdb_ptr)
	{
	PnniT_Djk_TDB_Record	*blocked_node_tdb_record_ptr = OPC_NIL;
	PnniT_Link_IG			*first_link_ig_ptr = OPC_NIL, *link_ig_ptr = OPC_NIL;
	List*					check_link_ig_lptr = OPC_NIL;
	int						list_count, list_size;
	char*					blocked_node_id_str = OPC_NIL;
	PnniT_Link_Type			blocked_link_type;
	
	/** Inactivates all links (horizontal links, uplinks, induced uplinks,	**/
	/** and LGN hlinks) to the blocked node.  This is necessary instead		**/
	/** of directly inactivating the node because the node could be a LGN.	**/
	/** Record all links marked inactive so they can be reset later.		**/
	FIN (ams_atm_call_net_crankback_blocked_node_handle (<args>));
	
	/* Mark the first link on which the crankback was received	*/
	/* (ie the input link to the blocked node) as inactive 		*/
	blocked_node_tdb_record_ptr = 
			(PnniT_Djk_TDB_Record *) prg_string_hash_table_item_get (tdb_ptr->nodal_info_htable_ptr, 
			crankback_ie->blocked_transit_ptr->pre_node_id_str);
	
	first_link_ig_ptr = pnni_sig_get_link_on_port (crankback_ie->blocked_transit_ptr->port_id, 
						blocked_node_tdb_record_ptr);	
	
	if ((first_link_ig_ptr != OPC_NIL) && (first_link_ig_ptr->edge_data_ptr != OPC_NIL))
		{
		first_link_ig_ptr->edge_data_ptr->link_condition = PnniC_Link_Condition_Down;
		
		/* Record the link IG marked inactive so it can be reset later */
		op_prg_list_insert (restore_link_ig_lptr, first_link_ig_ptr, OPC_LISTPOS_HEAD);
		}
	
	/* Allocate memory for the list of link igs to check */
	check_link_ig_lptr = op_prg_list_create ();
	
	/* Record the blocked node id and link type for easier referenece	*/
	blocked_node_id_str = crankback_ie->blocked_transit_ptr->succ_node_id_str;
	blocked_link_type = first_link_ig_ptr->edge_data_ptr->link_type;
	
	if (blocked_link_type == PnniC_Horz_Link)
		{
		/* If the first link is an inside link (ie hlink), check	*/
		/* for other hlinks to the failed node and inactivate them.	*/
		pnni_sig_obtain_link_ig_list (check_link_ig_lptr, tdb_ptr, blocked_link_type);
		list_size = op_prg_list_size (check_link_ig_lptr);
		for (list_count = 0; list_count < list_size; list_count++)
			{
			link_ig_ptr = (PnniT_Link_IG*) op_prg_list_access (check_link_ig_lptr, list_count);
			
			if (strcmp (link_ig_ptr->nbr_node_id_str_ptr, blocked_node_id_str) == 0)
				{
				link_ig_ptr->edge_data_ptr->link_condition = PnniC_Link_Condition_Down;
				op_prg_list_insert (restore_link_ig_lptr, link_ig_ptr, OPC_LISTPOS_HEAD);
				}
			}
		}
	else if (blocked_link_type == PnniC_Up_Link)
		{
		/* If the first link is an outside link (ie uplink), set	*/
		/* every higher level representation of the link inactive.	*/
		/* Do the same for every outside link from any node in my PG*/
		
		/* Find every outside link from every node in the PG to the failed node */
		pnni_sig_obtain_link_ig_list (check_link_ig_lptr, tdb_ptr, blocked_link_type);
		list_size = op_prg_list_size (check_link_ig_lptr);
		for (list_count = 0; list_count < list_size; list_count++)
			{
			/* Check if the link is from my PG and to the blocked node */
			link_ig_ptr = (PnniT_Link_IG*) op_prg_list_access (check_link_ig_lptr, list_count);
			
			if (strcmp (link_ig_ptr->nbr_node_id_str_ptr, blocked_node_id_str) == 0)
				{
				link_ig_ptr->edge_data_ptr->link_condition = PnniC_Link_Condition_Down;
				op_prg_list_insert (restore_link_ig_lptr, link_ig_ptr, OPC_LISTPOS_HEAD);
				}
			}		
		}
	
	/* Free the list	*/
	op_prg_mem_free (check_link_ig_lptr);
	
	FOUT;
	}


static void
ams_atm_call_net_crankback_restore_links ()
	{
	int				link_count, num_links;
	PnniT_Link_IG*	link_ig_ptr = OPC_NIL;
	
	/* Reset all of the links marked inactive by crankback	to active */
	FIN (ams_atm_call_net_crankback_restore_links (<args>));
	
	if (LTRACE_CRANKBACK)
		op_prg_odb_print_major ("Crankback: Restore link condition(s)", OPC_NIL);
	
	num_links = op_prg_list_size (restore_link_ig_lptr);
	
	for (link_count = 0; link_count < num_links; link_count++)
		{
		link_ig_ptr = (PnniT_Link_IG*) op_prg_list_access (restore_link_ig_lptr, link_count);
		link_ig_ptr->edge_data_ptr->link_condition = PnniC_Link_Condition_Up;
		}
	
	/* Free the list	*/
	op_prg_mem_free (restore_link_ig_lptr);
	
	FOUT;
	}
		
		
static Objid
ams_atm_call_net_obtain_module_objid (int atm_addr)
	{
	List				process_handle_list;
	Objid				layer_objid;
	int					list_size;
	OmsT_Pr_Handle		process_record_handle;

	/** This function obtains the name of the	**/
	/** node with the specified ATM address		**/
	FIN (ams_atm_call_net_obtain_module_objid (<args>));

	/* Init a list for storing all the discovered processes	*/
	op_prg_list_init (&process_handle_list);

	/* Discover all processes registered as the lms_les process	*/
	oms_pr_process_discover (OPC_OBJID_INVALID, &process_handle_list,
		"protocol",    OMSC_PR_STRING, "atm_layer",
		"atm_address", OMSC_PR_INT32,  atm_addr, 
		OPC_NIL);
	
	/* Obtain the number of registered elements					*/
	list_size = op_prg_list_size (&process_handle_list);
	if (list_size == 0)
		{
		/* The is no node with the specified address			*/
		FRET (OPC_OBJID_INVALID);
		}

	/* Access the process object ID 							*/
	process_record_handle = (OmsT_Pr_Handle) op_prg_list_remove (&process_handle_list, OPC_LISTPOS_HEAD);
	oms_pr_attr_get (process_record_handle, "module objid", OMSC_PR_OBJID, &layer_objid);
	
	/* There is one element less in the list.	*/
	list_size--;
	
	/* Deallocate no longer needed process registry information	*/
	while (list_size > 0)
		{
		op_prg_list_remove (&process_handle_list, OPC_LISTPOS_HEAD);
		list_size--;
		}

	FRET (layer_objid);
	}


static void
ams_atm_cnet_error (const char* msg0, const char* msg1, const char* msg2)
	{
	/** Print an error message and exit the simulation. **/
	FIN (ams_atm_cnet_error (msg0, msg1, msg2));

	op_sim_end ("Error in ATM intermediate node signal process (ams_atm_call_net_v2):",
				msg0, msg1, msg2);

	FOUT;
	}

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
	void ams_atm_call_net_v3 (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_ams_atm_call_net_v3_init (int * init_block_ptr);
	void _op_ams_atm_call_net_v3_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_ams_atm_call_net_v3_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_ams_atm_call_net_v3_alloc (VosT_Obtype, int);
	void _op_ams_atm_call_net_v3_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
ams_atm_call_net_v3 (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (ams_atm_call_net_v3 ());

		{
		/* Temporary Variables */
		int					call_ref = -1;
		int					call_retry_count = -1;
		int					other_call_ref;
		int					dest_addr;
		Compcode			status = OPC_COMPCODE_FAILURE;
		char				disp_string [128];
		Packet*				atm_signal_pkptr;
		int					nsap;
		int					dest_minor_port;
		int					calling_party_address;
		int					src_minor_port;
		int					message_type;
		int					port_value;
		int					vci_value = AMSC_ATM_VCI_UNSET;
		int					vpi_value = AMSC_ATM_VPI_UNSET;
		Objid				node_objid;
		Boolean				from_source_direction = OPC_FALSE;
		int					intrpt_type;
		int					intrpt_code;
		Boolean				use_vpi_vci_values;
		Boolean				route_available_flag = OPC_TRUE;
		Boolean				call_revisit = OPC_TRUE;
		Boolean				vc_available_flag = OPC_TRUE;
		Boolean				max_node_call_count_reached = OPC_FALSE;
		int					qos_class;
		int					AAL_type;
		char*				port_num_str = OPC_NIL;
		double				spvc_reroute_timer;
		
		AtmT_VC_Desc*		vc_ptr;
		AtmT_Port_Desc*     port_desc_ptr;
		AtmT_Port_Desc*		pdesc_ptr;
		AtmT_VP_Desc*       vp_ptr;
		AmsT_Traf_Contract*	traf_contract_ptr;
		AtmT_Conn_Type		conn_type;
		
		Boolean				rev_dir_flag = OPC_FALSE;
		AtmT_Call_Desc*		call_desc_ptr = OPC_NIL;
		AtmT_AAL_Params*	aal_params_struct_ptr = OPC_NIL;
		AmsT_QoS_Parms*		qos_parms_ptr;
		AmsT_Traf_Parms		traf_parms;
		List*				route_list_ptr = OPC_NIL;
		List*				record_route_lptr = OPC_NIL;
		AtmT_Record_Route*	temp_route_info_ptr = OPC_NIL;
		char*				output_link_name = OPC_NIL;
		char				*temp_str, *node_name_str;
		Boolean				terminate_process_flag = OPC_FALSE;
		Objid				dest_mod_id;
		PnniT_DTL*			dtl_stack_ptr = OPC_NIL;
		PnniT_End_Stn_Info* end_station_addr_map_ptr = OPC_NIL;
		AtmT_Failure_Info*  failure_info = OPC_NIL;
		
		/* Variables to handle AA_RELEASE_IND */
		int*				failed_port_ptr = OPC_NIL;
		Ici*				if_iciptr = OPC_NIL;
		int					primitive;
		
		/* Preferred Routing	*/
		int					next_node_atm_addr = OPC_INT_UNDEF;
		int					outgoing_port_id;
		Boolean				pref_node_flag = OPC_FALSE;
		Compcode			route_found = OPC_COMPCODE_FAILURE;
		
		/* Crankback */
		Boolean				pnni_reroute = OPC_FALSE;
		char				crankback_msg [50];
		
		/* Call Failure */
		/* End of Temporary Variables */


		FSM_ENTER ("ams_atm_call_net_v3")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (INIT) enter executives **/
			FSM_STATE_ENTER_FORCED_NOLABEL (0, "INIT", "ams_atm_call_net_v3 [INIT enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_net_v3 [INIT enter execs]", state0_enter_exec)
				{
				/* Initialize state variables.						*/
				ams_atm_call_net_sv_init ();
				
				/* Set the expiration count of the timers to 0.		*/
				T303_count = 0;
				T308_count = 0;
				
				dyn_rte_protocol = ams_atm_DRP_sim_attr_get (OPC_FALSE);
				
				if (RTE_PROTOCOL_IS_PNNI)
					{
					/* Initialize the notification log */
					pnni_rte_notification_log_init ();
					
					/* Obtain the AtmT_Node_Id representation of this node,	*/
					/* which is used by PNNI to obtain hash table keys		*/
					pnni_sig_node_info_get (node_id, &atm_node_id_ptr, &atm_pg_id_ptr);
					}
				
				/* Obtain the signalling packet pointer.			*/
				atm_signal_pkptr = (Packet*) op_pro_argmem_access ();
				if (atm_signal_pkptr == OPC_NIL)
					ams_atm_cnet_error ("Unable to get signal packet from argument memory.", OPC_NIL, OPC_NIL);
				
				/* Obtain the call setup information from the cell. */
				if (op_pk_nfd_get (atm_signal_pkptr, "call reference", &call_ref) == OPC_COMPCODE_FAILURE ||
					op_pk_nfd_get (atm_signal_pkptr, "call retry count", &call_retry_count) == OPC_COMPCODE_FAILURE)
					{
					ams_atm_cnet_error ("Unable to get call reference from signal packet.", OPC_NIL, OPC_NIL);
					}
				
				/* Convert the call ref integer value into a string */
				/* for tracing purposes.							*/
				sprintf (call_ref_trace_str, "ams_atm_call_ref_%d", call_ref);
				
				sprintf (pvp_call_ref_trace_str, "pvp_call_ref_%d", call_ref);
				
				if (LTRACE_ACTIVE)
					{
					sprintf (disp_string, "SETUP message from network for call with reference # = %d/%d.", call_ref, 
											call_retry_count);
					op_prg_odb_print_major (pid_string, "Received CELL from ATM Translation module.", disp_string, OPC_NIL);
					}
				
				/* Determine which input port the cell arrived on.	*/
				/* The same port will be used as the output port	*/
				/* for the return cells.							*/
				/* The port value is stored in the last field of 	*/
				/* signalling packet.								*/
				if (op_pk_fd_get (atm_signal_pkptr, op_pk_fd_max_index (atm_signal_pkptr), &port_value) == OPC_COMPCODE_FAILURE)
					{
					ams_atm_cnet_error ("Unable to get port value from signal packet.", OPC_NIL, OPC_NIL);
					}
				
				/* Determine if the call has been routed through this node before. */
				call_revisit = ams_atm_call_net_revisit (call_ref, port_value, call_retry_count); 
				
				/* check if this node can accept another connection */
				max_node_call_count_reached = ams_atm_max_node_call_count_reached (atm_state_ptr); 
				
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** state (INIT) exit executives **/
			FSM_STATE_EXIT_FORCED (0, "INIT", "ams_atm_call_net_v3 [INIT exit execs]")


			/** state (INIT) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_atm_call_net_v3 [INIT trans conditions]", state0_trans_conds)
			FSM_INIT_COND (FWD_CALL)
			FSM_TEST_COND (!FWD_CALL)
			FSM_TEST_LOGIC ("INIT")
			FSM_PROFILE_SECTION_OUT (state0_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 1, state1_enter_exec, ;, "FWD_CALL", "", "INIT", "Call Initiated (1)", "tr_74", "ams_atm_call_net_v3 [INIT -> Call Initiated (1) : FWD_CALL / ]")
				FSM_CASE_TRANSIT (1, 10, state10_enter_exec, ;, "!FWD_CALL", "", "INIT", "No Fwd Call", "tr_96", "ams_atm_call_net_v3 [INIT -> No Fwd Call : !FWD_CALL / ]")
				}
				/*---------------------------------------------------------*/



			/** state (Call Initiated (1)) enter executives **/
			FSM_STATE_ENTER_FORCED (1, "Call Initiated (1)", state1_enter_exec, "ams_atm_call_net_v3 [Call Initiated (1) enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_net_v3 [Call Initiated (1) enter execs]", state1_enter_exec)
				{
				/* Obtain the call setup information from the cell. */
				if (op_pk_nfd_get (atm_signal_pkptr, "user cell rate",   	 	&traf_contract_ptr)		== OPC_COMPCODE_FAILURE ||
					op_pk_nfd_get (atm_signal_pkptr, "AAL type",		 	 	&AAL_type)				== OPC_COMPCODE_FAILURE ||
					op_pk_nfd_get (atm_signal_pkptr, "called party address",	&dest_addr)				== OPC_COMPCODE_FAILURE ||
					op_pk_nfd_get (atm_signal_pkptr, "called party SAP",		&nsap)					== OPC_COMPCODE_FAILURE ||
					op_pk_nfd_get (atm_signal_pkptr, "called party minor port",	&dest_minor_port)		== OPC_COMPCODE_FAILURE ||
					op_pk_nfd_get (atm_signal_pkptr, "calling party address",	&calling_party_address)	== OPC_COMPCODE_FAILURE ||
					op_pk_nfd_get (atm_signal_pkptr, "calling party minor port",&src_minor_port)		== OPC_COMPCODE_FAILURE ||
					op_pk_nfd_get (atm_signal_pkptr, "connection ID VPI",		&vpi_value)				== OPC_COMPCODE_FAILURE ||
					op_pk_nfd_get (atm_signal_pkptr, "connection ID VCI",		&vci_value)				== OPC_COMPCODE_FAILURE ||
					op_pk_nfd_get (atm_signal_pkptr, "QoS class",			    &qos_class)				== OPC_COMPCODE_FAILURE ||
					op_pk_nfd_get (atm_signal_pkptr, "conn_type",				&conn_type)				== OPC_COMPCODE_FAILURE ||
					op_pk_nfd_get (atm_signal_pkptr, "called party soft PVPC",	&egress_vpi)			== OPC_COMPCODE_FAILURE ||
					op_pk_nfd_get (atm_signal_pkptr, "called party soft PVCC",	&egress_vci)			== OPC_COMPCODE_FAILURE ||
					op_pk_nfd_get (atm_signal_pkptr, "called party egress port",&egress_port_name)		== OPC_COMPCODE_FAILURE ||
					op_pk_nfd_get (atm_signal_pkptr, "QoS parameters",			&qos_parms_ptr)			== OPC_COMPCODE_FAILURE ||
					op_pk_nfd_get (atm_signal_pkptr, "source node objid",		&source_node_objid)			== OPC_COMPCODE_FAILURE)
					{
					ams_atm_cnet_error ("Unable to get call setup information from cell.", OPC_NIL, OPC_NIL);
					}
				
				if (op_pk_nfd_is_set (atm_signal_pkptr, "calling party node ID"))
					{
					op_pk_nfd_get (atm_signal_pkptr, "calling party node ID",	&calling_party_node_id);
					
					/* This field is set only for SVCC connections	*/
					svcc_connection = OPC_TRUE;
					}
				
				if (op_pk_nfd_is_set (atm_signal_pkptr, "called party node ID"))
					{
					op_pk_nfd_get (atm_signal_pkptr, "called party node ID", 	&called_party_node_id);
				  	}
				
				if (op_pk_nfd_is_set (atm_signal_pkptr, "DTL Structure"))
					{
					if (op_pk_nfd_get (atm_signal_pkptr, "DTL Structure", &dtl_stack_ptr) == OPC_COMPCODE_FAILURE)
						ams_atm_cnet_error ("Unable to get DTL Structure from SETUP Packet", OPC_NIL, OPC_NIL);
					
					pnni_sig_dtl_copy (&copy_dtl_ptr, dtl_stack_ptr);
					}
				
				if (op_pk_nfd_is_set (atm_signal_pkptr, "route_info"))
					{
					if (op_pk_nfd_access (atm_signal_pkptr, "route_info", &temp_route_info_ptr) == OPC_COMPCODE_FAILURE)
						ams_atm_cnet_error ("Unable to get route information from SETUP Packet", OPC_NIL, OPC_NIL);
				
					/* Since we are destorying the packet we need to make a copy of the list	*/
					if (temp_route_info_ptr->text_route_list_ptr != OPC_NIL)
						{
						route_list_ptr = op_prg_list_create ();
						
						while (op_prg_list_size (temp_route_info_ptr->text_route_list_ptr) > 0)
							{	
							temp_str = (char*) op_prg_list_remove (temp_route_info_ptr->text_route_list_ptr, OPC_LISTPOS_HEAD);
							op_prg_list_insert (route_list_ptr, temp_str, OPC_LISTPOS_TAIL);
							}
						
						/* Copy the route list in case crankback returns to this node later*/
						copy_route_lptr = op_prg_list_create ();
						op_prg_list_elems_copy (route_list_ptr, copy_route_lptr);
						}
					else
						{
						route_list_ptr = OPC_NIL;
						}
					
					/* Record the route for route display	*/
					if (temp_route_info_ptr->record_route_list_ptr != OPC_NIL)
						{
						record_route_lptr = op_prg_list_create ();
						
						while (op_prg_list_size (temp_route_info_ptr->record_route_list_ptr) > 0)
							{	
							temp_str = (char*) op_prg_list_remove (temp_route_info_ptr->record_route_list_ptr, OPC_LISTPOS_HEAD);
							op_prg_list_insert (record_route_lptr, temp_str, OPC_LISTPOS_TAIL);
							}
						
						copy_record_rte_ptr = op_prg_list_create ();
						op_prg_list_elems_copy (record_route_lptr, copy_record_rte_ptr);
						}
					else
						{
						record_route_lptr = OPC_NIL;
						}
					}
				else
					{
					route_list_ptr = OPC_NIL;
					}
					
				/* Preferred routing */
				pref_route_list_ptr = traf_contract_ptr->pref_rte_list_ptr;
					
				/* If the VPI value is greater than 0 and the connection type is SVC,   */
				/* then a PVP is being used for the call.								*/
				if ((vpi_value > 0) && (conn_type == AtmC_Conn_Type_SVC))
					{
					pvp_used_for_call_flag = OPC_TRUE;
					
					if (LTRACE_PVP_ACTIVE || LTRACE_ACTIVE)
						{
						sprintf (disp_string, "Using a PVP with VPI value (%d) to setup the call", vpi_value);
						op_prg_odb_print_major (pid_string,"A call setup is being received.", disp_string, OPC_NIL);
						}
					}
				
				/* Check if the AAL Parameters feld is set. If yes  */
				/* obtain the information otherwise set the aal 	*/
				/* parameters structure pointer to OPC_NIL.			*/
				/* When the procedure 'ams_atm_setup_message_send()'*/
				/* finds that the aal parameters pointer is NIL it  */
				/* sends a SETUP message without setting the AAL 	*/
				/* parametr field in the packet.					*/
				if (op_pk_nfd_is_set (atm_signal_pkptr, "AAL parameters") == OPC_TRUE)
					{
					if (op_pk_nfd_get (atm_signal_pkptr, "AAL parameters", &aal_params_struct_ptr) == OPC_COMPCODE_FAILURE)
						{
						ams_atm_cnet_error ("Unable to get AAL parameters information from signal packet.", OPC_NIL, OPC_NIL);
						}
					}
				else
					{
					aal_params_struct_ptr = OPC_NIL;
					}
				 
				/* Destroy the signalling packet.				 	*/
				op_pk_destroy (atm_signal_pkptr);
				
				/* Check for the reverse direction support for the	*/
				/* received traffic contract. Set a flag to 		*/
				/* indicate this.									*/
				rev_dir_flag = OPC_TRUE;
				
				if (conn_type == AtmC_Conn_Type_SPVP)
					{
					if (vpi_value == AMSC_ATM_VPI_UNSET)
						{
						/* This is a PVP connection setup request. Check whether 	*/
						/* the VP1 can support the VP traffic contract.				*/
						if (ams_atm_vp_supports_traffic (atm_state_ptr, port_value, AMSC_ATM_DEFAULT_VPI, traf_contract_ptr, 
														qos_parms_ptr, qos_class, rev_dir_flag) == OPC_TRUE)
							{
							/* VP1 supports the traffic contract requested. Setup	*/
							/* a VP on that port.									*/
							vpi_value = ams_atm_vp_alloc (atm_state_ptr, port_value, -1, qos_class, traf_contract_ptr, 
															qos_parms_ptr, rev_dir_flag);
							
							/* Increment the number of calls on this port	*/
							ams_atm_port_call_count_increment (atm_state_ptr, port_value);
						
							if (RTE_PROTOCOL_IS_PNNI)
								{
								/* Interrupt the pnni module indicating change in bandwidth allocation	*/ 
								ams_atm_call_net_pnni_module_intrpt (port_value, qos_class);
								}
							
							pvp_setup_flag 		= OPC_TRUE;
							vc_available_flag 	= OPC_FALSE;
							use_vpi_vci_values 	= OPC_TRUE;
						
							if (LTRACE_PVP_ACTIVE)
								{
								sprintf (disp_string, "A PVP is being setup on incoming port (%d) with VPI (%d)", port_value, vpi_value);
								op_prg_odb_print_major (pid_string, disp_string, OPC_NIL);
								}
							}
						else
							{
							/* VP1 does not support the traffic contract requested	*/
							/* Do not setup a new VP on the outgoing port.			*/
							pvp_setup_flag = OPC_FALSE;
							vc_available_flag = OPC_FALSE;
							use_vpi_vci_values = OPC_FALSE;
							
							if (RTE_PROTOCOL_IS_PNNI)
								{
								/* PNNI Crankback: Insufficient resources at the succeeding end of the 	*/
								/* link. Call or party clearing message is returned with a crankback IE	*/
								/* Set type to Blocked_Node so we do not try to reroute to this node 	*/
								pnni_sig_crankback_ie_set (crankback_ie, PnniC_Blocked_Node, PNNIC_CRANKBACK_USER_CELL_RATE_NA,
										node_id, OPC_INT_UNDEF);
								}
							
							if (LTRACE_PVP_ACTIVE)
								{
								sprintf (disp_string, "The traffic contract requested by the PVP cannot be supported by incoming port (%d)", port_value);
								op_prg_odb_print_major (pid_string, disp_string, "Reject the PVP and destroy this process", OPC_NIL);
								}
							}
						}
					else
						{
						if (ams_atm_vp_is_free (atm_state_ptr, port_value, vpi_value) == OPC_TRUE)
							{
							/* There is no conflict. 					*/		
							/* Note that the old values are not to be 	*/
							/* used in the "call proceeding" message,	*/
							/* if it is going to be sent.				*/
							use_vpi_vci_values = OPC_FALSE;
				
							/* Check for support of QoS and Bandwidth   */
							/* requirements.							*/
							if (ams_atm_vp_supports_traffic (atm_state_ptr, port_value, AMSC_ATM_DEFAULT_VPI,
								traf_contract_ptr, qos_parms_ptr, qos_class, rev_dir_flag) == OPC_TRUE)
								{
								ams_atm_vp_alloc (atm_state_ptr, port_value, vpi_value, qos_class, traf_contract_ptr, 
															qos_parms_ptr, rev_dir_flag);
								
								/* Increment the number of calls on this port	*/
								ams_atm_port_call_count_increment (atm_state_ptr, port_value);
								
								if (LTRACE_PVP_ACTIVE)
									{
									sprintf (disp_string, "A PVP is being setup on incoming port (%d) with VPI (%d)", port_value, vpi_value);
									op_prg_odb_print_major (pid_string, disp_string, OPC_NIL);
									}
				
								if (RTE_PROTOCOL_IS_PNNI)
									{
									ams_atm_call_net_pnni_module_intrpt (port_value, qos_class);
									}
								
								pvp_setup_flag = OPC_TRUE;
								vc_available_flag = OPC_FALSE;
								}
							else
								{
								pvp_setup_flag = OPC_FALSE;
								vc_available_flag = OPC_FALSE;
							
								if (RTE_PROTOCOL_IS_PNNI)
									{
									/* PNNI Crankback: Insufficient resources at the succeeding end of the 	*/
									/* link. Call or party clearing message is returned with a crankback IE	*/
									/* Set type to Blocked_Node so we do not try to reroute to this node 	*/
									pnni_sig_crankback_ie_set (crankback_ie, PnniC_Blocked_Node, PNNIC_CRANKBACK_USER_CELL_RATE_NA,
											node_id, OPC_INT_UNDEF);
									}
				
								if (LTRACE_PVP_ACTIVE)
									{
									sprintf (disp_string, "The traffic contract requested by the PVP cannot be supported by incoming port (%d)", port_value);
									op_prg_odb_print_major (pid_string, disp_string, "Reject the PVP and destroy this process", OPC_NIL);
									}
								}
							}
						else
							{
							/* There is a conflict. Print an error  	*/
							/* message to report the fault.				*/
							sprintf (disp_string, "Allocation of VPI failed for call # %d", call_ref);
							ams_atm_cnet_error (disp_string, "Received a SETUP with conflicting values", OPC_NIL);
							
							if (RTE_PROTOCOL_IS_PNNI)
								{
								/* PNNI Crankback: Requested VPI not available 	*/
								pnni_sig_crankback_ie_set (crankback_ie, PnniC_Blocked_Succ_End, PNNIC_CRANKBACK_REQUESTED_VPCI_VCI_NA,
										node_id, OPC_INT_UNDEF);
								}
							}
						}
					}
				else
					{
					/* Determine if the VPI and VCI values are set, or	*/
					/* if they need to be set.							*/
					if ((vpi_value == AMSC_ATM_VPI_UNSET) || (vci_value == AMSC_ATM_VCI_UNSET))
						{
						/* If the VPI/VCI values are unset, then this   */
						/* node has a higher precedence order than the 	*/
						/* preceeding node and hence will control the 	*/
						/* assignment of VPI/VCI values.				*/
						status = ams_atm_avail_vp_vc_find (atm_state_ptr, port_value, &vpi_value, &vci_value, 
							traf_contract_ptr, qos_parms_ptr, qos_class, rev_dir_flag, crankback_ie);
						if (status == OPC_COMPCODE_FAILURE)
							{
							/* There are no available VP or VC that can support	*/
							/* the requirements of this call. Set the flag that	*/
							/* indicates whether the VP/VC were available.  	*/
							/* Note that the flag is pre-set to OPC_TRUE.		*/
							vc_available_flag = OPC_FALSE;
							
							/* Set the cause value that will be relayed by the	*/
							/* 'release' message.								*/
							cause_value = AMSC_ATM_REL_CAUSE_USER_CELL_RATE;
							
							if (RTE_PROTOCOL_IS_PNNI)
								{
								/* PNNI Crankback: Insufficient resources at the succeeding end of the link.*/
								/* Set the crankback IE that will be relayed by the 'release' message.		*/
								/* Set type to Blocked_Node so we do not try to reroute to this node 		*/
								pnni_sig_crankback_ie_set (crankback_ie, PnniC_Blocked_Node, PNNIC_CRANKBACK_USER_CELL_RATE_NA,
										node_id, OPC_INT_UNDEF);
								}
							}
				
						/* Note that the new values are to be used in	*/
						/* the "call proceeding" message.				*/
						use_vpi_vci_values = OPC_TRUE;
						}
					else
						{
						/* VPI and VCI values were provided in the call	*/
						/* setup message.  These values may conflict	*/
						/* with values sent by this node that passed	*/
						/* by each other between nodes. Check for a 	*/
						/* conflict, which will be indicated by the 	*/
						/* fact that the VP and VC specified are 		*/
						/* already in use.								*/
						if (ams_atm_vp_vc_is_free (atm_state_ptr, port_value, vpi_value, 
							vci_value, &other_call_ref) == OPC_TRUE)
							{
							/* There is no conflict. 					*/		
							/* Note that the old values are not to be 	*/
							/* used in the "call proceeding" message,	*/
							/* if it is going to be sent.				*/
							use_vpi_vci_values = OPC_FALSE;
				
							/* Check for support of QoS and Bandwidth   */
							/* requirements.							*/
							if (ams_atm_vp_supports_traffic (atm_state_ptr, port_value, 
								vpi_value, traf_contract_ptr, qos_parms_ptr, qos_class, rev_dir_flag) == OPC_TRUE)
								{
								vc_available_flag = OPC_TRUE;
								}
							else
								{
								vc_available_flag = OPC_FALSE;
				
								if (RTE_PROTOCOL_IS_PNNI)
									{
									/* PNNI Crankback: Insufficient resources at the succeeding end of the link.*/
									/* Set the crankback IE that will be relayed by the 'release' message.		*/
									/* Set type to Blocked_Node so we do not try to reroute to this node 		*/
									pnni_sig_crankback_ie_set (crankback_ie, PnniC_Blocked_Node, PNNIC_CRANKBACK_USER_CELL_RATE_NA,
											node_id, OPC_INT_UNDEF);
									}
								}
							}
						else
							{
							/* There is a conflict. Print an error  	*/
							/* message to report the fault.				*/
							sprintf (disp_string, "Allocation of VPI/VCI failed for call # %d", call_ref);
							ams_atm_cnet_error (disp_string, "Received a SETUP with conflicting values", OPC_NIL);
							
							if (RTE_PROTOCOL_IS_PNNI)
								{
								/* PNNI Crankback: Requested VPI not available 	*/
								pnni_sig_crankback_ie_set (crankback_ie, PnniC_Blocked_Succ_End, PNNIC_CRANKBACK_REQUESTED_VPCI_VCI_NA,
										node_id, OPC_INT_UNDEF);
								}
							}
						}
					}
				
				/* Do not originate new calls if the node using PNNI and the node is overloaded */
				if ((RTE_PROTOCOL_IS_PNNI) && (atm_state_ptr->pnni_overload == OPC_TRUE) &&
						(dtl_stack_ptr == OPC_NIL))
					{
					vc_available_flag = OPC_FALSE;
					pvp_setup_flag = OPC_FALSE;
					}
				
				/* Check for invalid configuration if a SPVx connection	*/
				/* is configured between ATM domains crossing IP 		*/
				/* boundaries. The logic here is that if the node is a	*/
				/* UNI node, and not the destination, then it is an 	*/
				/* invalid configuration. This is because this process	*/
				/* will only be spawned on intermediate nodes			*/
				if ((atm_state_ptr->node_type == AtmC_UNI_Node) && 
					(dest_addr != atm_state_ptr->atm_address))
					{
					/* This is an error condition where a call setup	*/
					/* is trying to go through an IP node to another 	*/
					/* destination. Reject the call.					*/
					vc_available_flag = OPC_FALSE;
					pvp_setup_flag = OPC_FALSE;
					
					/* Write a log message to indicate the failure of	*/
					/* this connection due to corrsing of boundaries	*/
					ams_atm_diff_atm_domains_log_write (conn_type, traf_contract_ptr->connection_name, qos_class);
					}
				
				/* If a VP/VC is available or if it is a pvp setup		*/
				/* request, then setup the call.						*/
				if ((vc_available_flag == OPC_TRUE) || (pvp_setup_flag))
					{
					/* Create a call descriptor data structure.	 The	*/
					/* creation of the call ds is independent of 		*/
					/* whether the call can continue from here, as the	*/
					/* call ds also serves as a record of the attempt	*/
					/* to route the call through this node. 			*/
					call_dsptr = ams_atm_call_add (atm_state_ptr->call_mapping, call_ref);
					
					if (LTRACE_CALLREF_ACTIVE)
						{
						sprintf (disp_string, "Call with call ref (%d) added to call list.", call_dsptr->call_ref);
						op_prg_odb_print_major (pid_string, disp_string, OPC_NIL);
						}
					
					/* Set the fields in the call descriptor.			*/
					call_dsptr->prohandle             = op_pro_self ();	
					call_dsptr->to_src_retry_count	  = call_retry_count;
					call_dsptr->to_dest_retry_count	  = call_retry_count;
					call_dsptr->to_src_port           = port_value; 
					call_dsptr->to_src_vpi            = vpi_value; 
					call_dsptr->to_src_vci            = vci_value; 
					call_dsptr->dest_atm_addr         = dest_addr;
					call_dsptr->dest_nsap             = nsap;
					call_dsptr->remote_minor_port	  = dest_minor_port;
					call_dsptr->calling_party_address = calling_party_address;
					call_dsptr->local_minor_port 	  = src_minor_port;
					call_dsptr->qos_desc.the_class    = qos_class;
					call_dsptr->AAL_type              = AAL_type;
					call_dsptr->aal_params_struct_ptr = aal_params_struct_ptr;
					call_dsptr->qos_parms_ptr		  = qos_parms_ptr;
					call_dsptr->traf_contract_ptr     = traf_contract_ptr;
					call_dsptr->conn_type			  = conn_type;
					}
				
				/* Allocate a VC on the VP only if it is not a PVP setup*/
				if ((vc_available_flag == OPC_TRUE) && (!pvp_setup_flag)) 	
					{
					/* Allocate the bandwidth for the incoming call		*/
					/* and setup the other required fields.				*/
					vc_ptr = ams_atm_vp_vc_alloc (atm_state_ptr, port_value, vpi_value, vci_value, qos_class, traf_contract_ptr, qos_parms_ptr, rev_dir_flag);
					if (vc_ptr == OPC_NIL)
						{
						port_num_str = ams_atm_obtain_port_name_from_int_port (atm_state_ptr, port_value);
						
						/* Unable to allocate VC on port	*/
						/* as VC is already in use.			*/
						/* Release the call.			   	*/
						ams_atm_duplicate_vc_log_write (vpi_value, vci_value, port_num_str, 
												traf_contract_ptr->connection_name, conn_type, qos_class);
						
						vc_available_flag = OPC_FALSE;
						}
					else
						{
						/* Increment the call count if this is not a VC setup	*/
						/* within the PVP										*/
						if (!pvp_used_for_call_flag)
							{
							ams_atm_port_call_count_increment (atm_state_ptr, port_value);
							}
						
						vc_ptr->call_desc_ptr = call_dsptr;
						vc_ptr->forward_flag  = OPC_TRUE;
						vc_ptr->to_dest_dir   = OPC_FALSE;
					
						if (RTE_PROTOCOL_IS_PNNI)
							{
							/* Interrupt the pnni module indicating change in bandwidth allocation	*/ 
							ams_atm_call_net_pnni_module_intrpt (port_value, qos_class);
							}
					
						/* Initialize the ABR parameters for	*/
						/* this connection if this is an ABR VC	*/
						if (qos_class == AMSC_QOS_CLASS_ABR)
							ams_tm_initialize_abr_parameters (vc_ptr);
						}
					}
				
				if ((vc_available_flag == OPC_TRUE) || (pvp_setup_flag))
					{
					/* Send a "call proceeding" message to the previous	*/
					/* node.  											*/
					INSTALL_TRACE (tr_info);
					ams_atm_proceeding_message_send (&tr_info, conn_handle_ptr [call_dsptr->to_src_port],
														call_dsptr->call_ref, call_dsptr->to_src_retry_count, 
														call_dsptr->to_src_port, call_dsptr->to_src_vpi, 
														call_dsptr->to_src_vci, use_vpi_vci_values, call_dsptr->conn_type);
					
				   	/* Set the call status. */
					call_dsptr->status =  AMSC_ATM_CALL_STATUS_CALL_INIT;
					}
				
				if  ((vc_available_flag == OPC_TRUE) && (pvp_used_for_call_flag))
					{
					/* A PVP is being used for call setup. We are going to	  	*/
					/* check for conformance in both directions using the VP 	*/
					/* traffic contract parameters used by the VC for call setup*/
					port_desc_ptr = &atm_state_ptr->port_data.port_array [port_value];
					vp_ptr = &port_desc_ptr->vp_data.vp_array [vpi_value];
					ams_atm_pvp_conformance_data_init (&call_dsptr->to_dest_conf_data, vp_ptr->traf_parms_ptr, OPC_TRUE);
					ams_atm_pvp_conformance_data_init (&call_dsptr->to_src_conf_data, vp_ptr->traf_parms_ptr, OPC_FALSE);	
					}
				else
					{
					/* This is a PVP setup or the call is using a SVC or PVC	*/
					/* The incoming traffic contract is going to be used for	*/
					/* conformance.												*/
					if ((vc_available_flag == OPC_TRUE) || (pvp_setup_flag))
						{
						/* Initialize the conformance data for both directions.	*/
						ams_atm_conformance_data_init (&call_dsptr->to_dest_conf_data, traf_contract_ptr, OPC_TRUE);
						ams_atm_conformance_data_init (&call_dsptr->to_src_conf_data,  traf_contract_ptr, OPC_FALSE);
						}
					}
				}
				FSM_PROFILE_SECTION_OUT (state1_enter_exec)

			/** state (Call Initiated (1)) exit executives **/
			FSM_STATE_EXIT_FORCED (1, "Call Initiated (1)", "ams_atm_call_net_v3 [Call Initiated (1) exit execs]")


			/** state (Call Initiated (1)) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_atm_call_net_v3 [Call Initiated (1) trans conditions]", state1_trans_conds)
			FSM_INIT_COND ((VC_AVAIL) || (VP_SETUP))
			FSM_TEST_COND ((!VC_AVAIL) && (!VP_SETUP))
			FSM_TEST_LOGIC ("Call Initiated (1)")
			FSM_PROFILE_SECTION_OUT (state1_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 2, state2_enter_exec, ;, "(VC_AVAIL) || (VP_SETUP)", "", "Call Initiated (1)", "Outgoing Call Proceeding (3)", "tr_75", "ams_atm_call_net_v3 [Call Initiated (1) -> Outgoing Call Proceeding (3) : (VC_AVAIL) || (VP_SETUP) / ]")
				FSM_CASE_TRANSIT (1, 12, state12_enter_exec, ;, "(!VC_AVAIL) && (!VP_SETUP)", "", "Call Initiated (1)", "release_cmpl", "tr_97", "ams_atm_call_net_v3 [Call Initiated (1) -> release_cmpl : (!VC_AVAIL) && (!VP_SETUP) / ]")
				}
				/*---------------------------------------------------------*/



			/** state (Outgoing Call Proceeding (3)) enter executives **/
			FSM_STATE_ENTER_FORCED (2, "Outgoing Call Proceeding (3)", state2_enter_exec, "ams_atm_call_net_v3 [Outgoing Call Proceeding (3) enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_net_v3 [Outgoing Call Proceeding (3) enter execs]", state2_enter_exec)
				{
				int		hop_count;
				
				/* The call setup is destined for another node, so 	*/
				/* route the call, set up another outgoing channel 	*/
				/* and forward the cell to the network.				*/
				
				/* Trace statements.								*/
				if (LTRACE_ACTIVE)
					{
					sprintf (disp_string, "to node with address (%d).", call_dsptr->dest_atm_addr); 
					op_prg_odb_print_major (pid_string, "Attempting to route potential call",
						disp_string, OPC_NIL);
					}
				
				/* Check for the forward direction support for the	*/
				/* received traffic contract. Set a flag to 		*/
				/* indicate this.									*/
				rev_dir_flag = OPC_FALSE;
				
				/* Attempt to create a route for the call. 			*/
				/* There can be different routes to reach the		*/
				/* destination node. Try all possibilities till a 	*/
				/* route which has enough bandwidth and supports 	*/
				/* the requested QoS class is available.			*/
				/* If the call is using a PVP, then take the same	*/
				/* path the PVP took.								*/
				route_available_flag = OPC_FALSE;
				
				/* Set the expiration count of the timers to 0	*/
				T303_count = 0;
				T308_count = 0;
				
				if ((!pvp_used_for_call_flag) || (pvp_setup_flag))
					{
					/* PVP is not used for the call or it is a PVP setup request.	*/
					/* Find a route to the destination.								*/
					
					/* Determine if this is a node on the preferred DTL and obtain	*/
					/* the next preferred node and/or outgoing port, if specified */
					pref_node_flag = ams_atm_pref_route_process (pref_route_list_ptr,  call_dsptr, 
							atm_state_ptr, node_id, &next_node_atm_addr, &outgoing_port_id);
					
					if ((pref_node_flag) && (reroute_on_failure || reroute_on_crankback))
						{
						/* A failure has occured. If this is the	*/
						/* source node of the call, reroute the		*/
						/* omitting the preferred route				*/
						next_node_atm_addr = call_dsptr->dest_atm_addr;
						outgoing_port_id = AMSC_ATM_DR_PORT_UNKNOWN;
						
						/* Reset the route index for distance vector	*/
						route_index = 0;
						}
					
					/* If the outgoing port is invalid, make it unspecified */
					if (outgoing_port_id == call_dsptr->to_src_port)
						outgoing_port_id = AMSC_ATM_DR_PORT_UNKNOWN;
				
					if (RTE_PROTOCOL_IS_PNNI)
						{		
						if (dtl_stack_ptr == OPC_NIL)	
							{
							/* DTL Structure not Present in packet. We're the node on the UNI-NNI boundry.	*/
							/* When the message_send function is called with the non-null 'DTL_Stack'		*/
							/* the DTL stack will be correctly inserted into the SETUP message.				*/
							if (LTRACE_DTL_ACTIVE)
								op_prg_odb_print_major ("Received a UNI SETUP Message", "Creating a DTL", OPC_NIL);
							
							/* This is the source NNI node of the call 				*/
							call_dsptr->calling_switch = OPC_TRUE;
				
							if (!reroute_on_failure)
								{
								if (route_list_ptr != OPC_NIL)
									{
									call_dsptr->reroute_list_ptr = op_prg_list_create ();
									op_prg_list_elems_copy (route_list_ptr, call_dsptr->reroute_list_ptr);	
									call_dsptr->route_list_print_active = OPC_TRUE;
									}
								else
									{
									call_dsptr->reroute_list_ptr = OPC_NIL;
									call_dsptr->route_list_print_active = OPC_FALSE;
									}
								}
				
							if ((reroute_on_crankback || reroute_on_failure) && (route_list_ptr != OPC_NIL) && 
								(op_prg_list_size (route_list_ptr) > 1) && (route_index > 0))
								{
								op_prg_list_remove (route_list_ptr, OPC_LISTPOS_TAIL);
								op_prg_list_remove (call_dsptr->reroute_list_ptr, OPC_LISTPOS_TAIL);
								}
							}
						else						
							{
							if (LTRACE_DTL_ACTIVE)
								op_prg_odb_print_major ("Received a NNI SETUP Message", "Processing the DTL", OPC_NIL);			
							}
								
						/* Extract the traffic parameters from the contract */		
						ams_atm_traffic_parameters_obtain (&traf_parms, call_dsptr->traf_contract_ptr);
							
						/* Initialize the route found flag. This changes*/
						/* if we attempt to find a new route and fail	*/
						route_found = OPC_COMPCODE_SUCCESS;
							
						/* Create a new route if this is the UNI node, if this is a preferred	*/
						/* node and is not the destination NNI node (because dtl processing 	*/
						/* handles if this is the final dest), or if a crankback occurred		*/
						if ((dtl_stack_ptr == OPC_NIL) ||
							(pref_node_flag && (my_atm_addr != call_dsptr->dest_atm_addr)))
							{  
							/* Record that this node made a routing decision.	*/
							dtl_source_flag = OPC_TRUE;
								
							/* DTLs are built to the next preferred node, if one is specified,	*/
							/* or to the final destination.  Route for the next leg				*/									
							if ((route_found = pnni_sig_route_find (call_dsptr->calling_party_address, next_node_atm_addr, node_id, 
								call_dsptr->qos_desc.the_class, pnni_metric, &traf_parms, call_dsptr->qos_parms_ptr, &dtl_stack_ptr, 
								outgoing_port_id, call_dsptr->dest_atm_addr, crankback_ie)) == OPC_COMPCODE_SUCCESS)
								{
								/* If we are on a preferred path then we cannot have two hop path! (Nortel specific) */
								if (pref_node_flag && (atm_state_ptr->device_vendor == AtmC_Vendor_Nortel))
									{
									/* Is this a single hop path we just found? */
									hop_count = op_prg_list_size (((PnniT_DTL*) op_prg_list_access 
										(dtl_stack_ptr->dtl_ie_lptr, OPC_LISTPOS_HEAD))->dtl_ie_lptr);
				
									if (hop_count > 2)
										{
										/* This is not acceptable with Nortel implementation. */
										route_found = OPC_COMPCODE_FAILURE;
										op_prg_list_free (pref_route_list_ptr);
										op_prg_mem_free (pref_route_list_ptr);
									
										/* Fail this call with unofficial cause for now. */
										cause_value = AMSC_ATM_REL_CAUSE_PREF_ROUTE_FAILURE;
										}
									}
								}
							else
								{
								if (LTRACE_DTL_ACTIVE)
									op_prg_odb_print_major ("Route to preferred node or destination not found", OPC_NIL);
								}
							}
						   									
						if (route_found == OPC_COMPCODE_SUCCESS) 
							{				
							/* Process the DTL stack to retrieve the next destination port */
							if (pnni_sig_process_dtl_list (node_id, dtl_stack_ptr, &(call_dsptr->to_dest_port), call_dsptr->qos_desc.the_class,
									pnni_metric, &traf_parms, call_dsptr->qos_parms_ptr, call_dsptr->dtl_ie, crankback_ie, 
									&dtl_source_flag, svcc_connection) == OPC_COMPCODE_SUCCESS)
								{
								/* Validate the route using CAC algorithm. 	*/
								/* Also assign VPI/VCI values if possible.	*/
								
								/* Catch preferred path related misconfiguration here. (Nortel specific) */
								if (pref_node_flag && (call_dsptr->to_dest_port != outgoing_port_id) 
									&& (outgoing_port_id != AMSC_ATM_DR_PORT_UNKNOWN) && (atm_state_ptr->device_vendor == AtmC_Vendor_Nortel))
									{
									/* Fail this call with unofficial cause for now. */
									cause_value = AMSC_ATM_REL_CAUSE_PREF_ROUTE_FAILURE;
									}
								else
									{
									route_available_flag = ams_atm_call_net_route_validate (call_dsptr->qos_desc.the_class, rev_dir_flag, AMSC_ATM_VPI_UNSET);			
									}
								}
							else
								{
								/* Set the crankback message that no route is found	*/
								pnni_sig_crankback_ie_set (crankback_ie, PnniC_Blocked_Node, PNNIC_CRANKBACK_USER_CELL_RATE_NA,
											node_id, OPC_INT_UNDEF);
								}
							}
						else
							{
							if (LTRACE_DTL_ACTIVE)
								op_prg_odb_print_major ("Route to preferred node or destination not found", OPC_NIL);
							}		
						
						/* If we had made a new SPT for crankback */
						/* restore the original SPT now			  */
						if (pnni_reroute)
							{
							/* Restore the links that were set to failed	*/
							/* for crankback								*/
							ams_atm_call_net_crankback_restore_links ();
							}
						}
					else 
						{
						/* Distance vector is used as routing protocol 		*/
						if (dtl_stack_ptr == OPC_NIL)	
							{
							if (LTRACE_DTL_ACTIVE)
								op_prg_odb_print_major ("Received a UNI SETUP Message",OPC_NIL);
							
							/* This is the source NNI node of the call 				*/
							call_dsptr->calling_switch = OPC_TRUE;
				
							if (!reroute_on_failure)
								{
								if (route_list_ptr != OPC_NIL)
									{
									call_dsptr->reroute_list_ptr = op_prg_list_create ();
									op_prg_list_elems_copy (route_list_ptr, call_dsptr->reroute_list_ptr);	
									call_dsptr->route_list_print_active = OPC_TRUE;
									}
								else
									{
									call_dsptr->reroute_list_ptr = OPC_NIL;
									call_dsptr->route_list_print_active = OPC_FALSE;
									}
								}
				
							if ((reroute_on_crankback || reroute_on_failure) && (route_list_ptr != OPC_NIL) &&
								(op_prg_list_size (route_list_ptr) > 1) && (route_index > 0))
								{
								op_prg_list_remove (route_list_ptr, OPC_LISTPOS_TAIL);
								op_prg_list_remove (call_dsptr->reroute_list_ptr, OPC_LISTPOS_TAIL);
								}
							
							/* Find out the address map for destination node from the global map */
							end_station_addr_map_ptr = pnni_rte_end_station_address_map_find (call_dsptr->dest_atm_addr);
							
							if (end_station_addr_map_ptr != OPC_NIL)
								{
								/* The destination address belongs to an end station.	  */
								/* Create a DTL structure and set destination information */
								pnni_rte_destination_nni_node_info_set (call_dsptr->dest_atm_addr, end_station_addr_map_ptr->ntwk_node_objid, 
																		end_station_addr_map_ptr->ntwk_node_atm_addr,
																		OPC_NIL, OPC_NIL, &dtl_stack_ptr);	
							
								if (end_station_addr_map_ptr->ntwk_node_objid == node_id)
									{
									/* This node is the NNI node that connects to the	*/
									/* UNI end station node that is the destination		*/
									if (reroute_on_failure || reroute_on_crankback)
										{
										/* If this is a call that needs to be rerouted	*/
										/* make sure that this node is not the final	*/
										/* egress node to the end station. Since the	*/
										/* only port to the destination has already		*/
										/* been attempted, this call will always be		*/
										/* rejected if we attempt to reoute.			*/
										route_available_flag = OPC_FALSE;
										}
									else
										{
										/* Set the port id which connection destination	*/
										/* NNI to end-station node 						*/
										call_dsptr->to_dest_port = end_station_addr_map_ptr->port_id;
										
										/* Set the route available flag */
										route_available_flag = OPC_TRUE;
										
										/* Validate the route using CAC algorithm. 	*/
										/* Also assign VPI/VCI values if possible.	*/
										route_available_flag = ams_atm_call_net_route_validate (call_dsptr->qos_desc.the_class, rev_dir_flag, AMSC_ATM_VPI_UNSET);
										}
									}
								}
							else
								{
								/* The destination address is another switch in the network */
								/* Create a DTL structure and set destination information 	*/
								pnni_rte_destination_nni_node_info_set (call_dsptr->dest_atm_addr, OPC_OBJID_NULL,
														call_dsptr->dest_atm_addr, OPC_NIL, OPC_NIL, &dtl_stack_ptr);
								}
							}
						else
							{
							if (op_prg_odb_ltrace_active ("dtl"))
								op_prg_odb_print_major ("Received a NNI SETUP Message",OPC_NIL);
							
							/* First check if this is the destination NNI node */
							if (dtl_stack_ptr->dest_ntwk_node_flat_address == my_atm_addr)
								{
								if (pnni_sig_get_dest_phy_port (node_id, call_dsptr->dest_atm_addr, &(call_dsptr->to_dest_port))
																						== OPC_COMPCODE_SUCCESS)
									route_available_flag = OPC_TRUE;
				
									/* Validate the route using CAC algorithm. 	*/
									/* Also assign VPI/VCI values if possible.	*/
									route_available_flag = ams_atm_call_net_route_validate (call_dsptr->qos_desc.the_class, rev_dir_flag, AMSC_ATM_VPI_UNSET);
								}
							}
						
						/* Try to find the first possible port to route to destination NNI node */
						while (route_available_flag == OPC_FALSE)
							{
							/* DV routes to the egress NNI node and not the final 	*/
							/* UNI node so if it was assigned to the UNI node	 	*/
							/* by preferred routing, change it to the correct addr	*/
							if (next_node_atm_addr == call_dsptr->dest_atm_addr)
								next_node_atm_addr = dtl_stack_ptr->dest_ntwk_node_flat_address;
							
							if (outgoing_port_id != AMSC_ATM_DR_PORT_UNKNOWN)
								{
								if (ams_atm_call_route_on_port (route_info_ptr, next_node_atm_addr, 
											AMSC_ROUTE_COST_ARRAY_INDEX, outgoing_port_id) != OPC_COMPCODE_SUCCESS)
									{
									if (ams_atm_call_route (route_info_ptr, next_node_atm_addr, 
															AMSC_ROUTE_COST_ARRAY_INDEX, route_index, 
															&(call_dsptr->to_dest_port)) != OPC_COMPCODE_SUCCESS)
										{
										/* Unable to create route for call request.	*/
										/* Reject call request.						*/
										route_available_flag = OPC_FALSE;
										break;
										}
									else 
										{
										/* Validate the route using CAC algorithm. 	*/
										/* Also assign VPI/VCI values if possible.	*/
										route_available_flag = ams_atm_call_net_route_validate (call_dsptr->qos_desc.the_class, rev_dir_flag, AMSC_ATM_VPI_UNSET);
										route_index ++;
										}
									}				 
								else
									{
									call_dsptr->to_dest_port = outgoing_port_id;
													
									/* Validate the route using CAC algorithm. 	*/
									/* Also assign VPI/VCI values if possible.	*/
									route_available_flag = ams_atm_call_net_route_validate (call_dsptr->qos_desc.the_class, rev_dir_flag, AMSC_ATM_VPI_UNSET);
									route_index ++;
									}
								}
												
							else 
								{
								/* Preferred DTL not used or outgoing port not specified*/
											
								if (ams_atm_call_route (route_info_ptr, next_node_atm_addr, 
														AMSC_ROUTE_COST_ARRAY_INDEX, route_index, 
														&(call_dsptr->to_dest_port)) != OPC_COMPCODE_SUCCESS)
									{
									/* Unable to create route for call request.	*/
									/* Reject call request.						*/
									route_available_flag = OPC_FALSE;
									break;
									}
								else 
									{
									/* Validate the route using CAC algorithm. 	*/
									/* Also assign VPI/VCI values if possible.	*/
									route_available_flag = ams_atm_call_net_route_validate (call_dsptr->qos_desc.the_class, rev_dir_flag, AMSC_ATM_VPI_UNSET);
									route_index ++;
									}
								}
							} /* while (route_available_flag == OPC_FALSE)	*/
						} /* end of DVDR */			
					}	
				else
					{
					/* A PVP is being used for the call. Take the same output port	*/
					/* and output VPI (same route) taken by the PVP.				*/
					pdesc_ptr 					= &atm_state_ptr->port_data.port_array [call_dsptr->to_src_port];
					vp_ptr    					= &pdesc_ptr->vp_data.vp_array [call_dsptr->to_src_vpi];
					call_dsptr->to_dest_port 	= vp_ptr->next_output_port;
					vpi_value 					= vp_ptr->next_output_vpi;
						
					if (call_dsptr->to_dest_port == AMSC_ATM_PORT_UNSET)
						{
						status = OPC_COMPCODE_FAILURE;
						route_available_flag = OPC_FALSE;
						}
					else
						{
						status = OPC_COMPCODE_SUCCESS;
				
						/* Validate the route using CAC algorithm	*/
						/* Also assign VPI/VCI values if possible.	*/		
						route_available_flag = ams_atm_call_net_route_validate (call_dsptr->qos_desc.the_class, rev_dir_flag, vp_ptr->next_output_vpi);				
				
						if (LTRACE_PVP_ACTIVE && route_available_flag)
							{
							sprintf (disp_string, "VC in PVP [%d] using output port [%d] to destination (%d)", 
									 vpi_value, call_dsptr->to_dest_port, call_dsptr->dest_atm_addr);
							
							op_prg_odb_print_major (disp_string, OPC_NIL);
							}		
						}	
					}
					
				/* Now that the output port has been identified, check 	*/
				/* if a new call can be originated on this port			*/
				if (call_dsptr->to_dest_port >= 0)
					{
					pdesc_ptr = &atm_state_ptr->port_data.port_array [call_dsptr->to_dest_port];
					if (ams_atm_max_port_call_count_reached (pdesc_ptr, call_dsptr->to_dest_port) == OPC_TRUE)
						route_available_flag = OPC_FALSE;
					}
				
				/* If it is not possible to route the call farther,		*/
				/* send a 'release complete' message in the source 		*/
				/* direction.											*/
				
				/* Store the interrupt type.							*/
				intrpt_type = op_intrpt_type ();
				
				/* Set the message type to none.						*/
				message_type = AMSC_ATM_TYPE_NONE;
				}
				FSM_PROFILE_SECTION_OUT (state2_enter_exec)

			/** state (Outgoing Call Proceeding (3)) exit executives **/
			FSM_STATE_EXIT_FORCED (2, "Outgoing Call Proceeding (3)", "ams_atm_call_net_v3 [Outgoing Call Proceeding (3) exit execs]")


			/** state (Outgoing Call Proceeding (3)) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_atm_call_net_v3 [Outgoing Call Proceeding (3) trans conditions]", state2_trans_conds)
			FSM_INIT_COND (ROUTE_AVAIL)
			FSM_TEST_COND (!REROUTE_FAILURE && !ROUTE_AVAIL)
			FSM_TEST_COND (REROUTE_FAILURE && !ROUTE_AVAIL)
			FSM_TEST_LOGIC ("Outgoing Call Proceeding (3)")
			FSM_PROFILE_SECTION_OUT (state2_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 3, state3_enter_exec, ;, "ROUTE_AVAIL", "", "Outgoing Call Proceeding (3)", "Call Present (6)", "tr_76", "ams_atm_call_net_v3 [Outgoing Call Proceeding (3) -> Call Present (6) : ROUTE_AVAIL / ]")
				FSM_CASE_TRANSIT (1, 12, state12_enter_exec, ;, "!REROUTE_FAILURE && !ROUTE_AVAIL", "", "Outgoing Call Proceeding (3)", "release_cmpl", "tr_142", "ams_atm_call_net_v3 [Outgoing Call Proceeding (3) -> release_cmpl : !REROUTE_FAILURE && !ROUTE_AVAIL / ]")
				FSM_CASE_TRANSIT (2, 13, state13_enter_exec, ;, "REROUTE_FAILURE && !ROUTE_AVAIL", "", "Outgoing Call Proceeding (3)", "retry_on_failure", "tr_149", "ams_atm_call_net_v3 [Outgoing Call Proceeding (3) -> retry_on_failure : REROUTE_FAILURE && !ROUTE_AVAIL / ]")
				}
				/*---------------------------------------------------------*/



			/** state (Call Present (6)) enter executives **/
			FSM_STATE_ENTER_UNFORCED (3, "Call Present (6)", state3_enter_exec, "ams_atm_call_net_v3 [Call Present (6) enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_net_v3 [Call Present (6) enter execs]", state3_enter_exec)
				{
				/*	Send a setup packet to the next node. */
				/*	(i.e., in the direction of the called node.)	*/
				INSTALL_TRACE (tr_info);
				
				if (route_list_ptr != OPC_NIL)
					{
					/* Set the node name in the list of nodes traversed	*/
					/* by the setup message.							*/
					temp_str = (char *) op_prg_mem_alloc (128 * sizeof (char));
				
					/* Format: node_name:in_port:out_port:in_vpi:in_vci	*/
					sprintf (temp_str, "%s:%s:%s:%d:%d", node_name, 
							 ams_atm_obtain_port_name_from_int_port (atm_state_ptr, call_dsptr->to_src_port),
							 ams_atm_obtain_port_name_from_int_port (atm_state_ptr, call_dsptr->to_dest_port),
							 call_dsptr->to_src_vpi, call_dsptr->to_src_vci);
					
					op_prg_list_insert (route_list_ptr, temp_str, OPC_LISTPOS_TAIL);
					}
				
				if (record_route_lptr != OPC_NIL)
					{
					/* Insert the node name	*/
					node_name_str = (char *) op_prg_mem_alloc ((strlen (node_name) + 1) * sizeof (char));
					strcpy (node_name_str, node_name);
					op_prg_list_insert (record_route_lptr, node_name_str, OPC_LISTPOS_TAIL);
				
					/* Insert the outgoing link name	*/
					output_link_name = ams_atm_link_name_get (atm_state_ptr, call_dsptr->to_dest_port);
					op_prg_list_insert (record_route_lptr, output_link_name, OPC_LISTPOS_TAIL);
					}
				
				/* Do not re-transmit the SETUP message at timer 303*/
				/* first expiry.The second expiry will take you to  */
				/* the release complete state						*/
				if	(!T303_FIRST_EXP)
					{	
					ams_atm_setup_message_send (&tr_info, conn_handle_ptr [call_dsptr->to_dest_port], 
													call_dsptr->call_ref, call_dsptr->to_dest_retry_count, 
													call_dsptr->to_dest_port, call_dsptr->to_dest_vpi, 
													call_dsptr->to_dest_vci, OPC_TRUE, call_dsptr->traf_contract_ptr, 
													call_dsptr->dest_atm_addr, call_dsptr->dest_nsap, 
													call_dsptr->remote_minor_port, call_dsptr->calling_party_address, 
													call_dsptr->local_minor_port, call_dsptr->qos_desc.the_class,
													call_dsptr->AAL_type, call_dsptr->aal_params_struct_ptr, 
													call_dsptr->qos_parms_ptr, source_node_objid, call_dsptr->conn_type,
													dtl_stack_ptr, route_list_ptr, record_route_lptr, calling_party_node_id, 
													called_party_node_id, egress_port_name, egress_vpi, egress_vci);
					
					/* Reset the value of the T303 counter		   */
					T303_count = 1;	
					}
				else
					{
					/* The timer has expired for the first time    */
					/* Do not reset the timer. Just increment the  */
					/* count.									   */
					T303_count++;
					}
					
				/* Start the T303 timer and increment the counter.	*/
				T303_evhandle = ams_atm_timer_schedule (&tr_info, AMSC_ATM_TIMER_T303);
				
				
				/* Set the call status.								*/
				call_dsptr->status =  AMSC_ATM_CALL_STATUS_CALL_PRESENT;
				
				/* Reset the flag to reroute on crankback	*/
				reroute_on_crankback = OPC_FALSE;
				}
				FSM_PROFILE_SECTION_OUT (state3_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (7,"ams_atm_call_net_v3")


			/** state (Call Present (6)) exit executives **/
			FSM_STATE_EXIT_UNFORCED (3, "Call Present (6)", "ams_atm_call_net_v3 [Call Present (6) exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_net_v3 [Call Present (6) exit execs]", state3_exit_exec)
				{
				/* This state expects one of several events to occur: 	*/
				/* 1. T303 timer expiration.							*/
				/* 2. Call proceeding message.							*/
				/* 3. Connect message.									*/
				/* 4. Release complete message.							*/
				
				/* Determine what caused the process to wake up.		*/
				intrpt_type = op_intrpt_type ();
				
				/* If the event is a timer expiration, handle the timer	*/
				if (ATM_TIMER)
					{
					/* Verify that this is the T303 timer.				*/
					intrpt_code = op_intrpt_code ();
					if (intrpt_code != AMSC_ATM_TIMER_T303)
						ams_atm_protocol_violation ("Timer other than T303 expired.");
				
					/* When the timer expires for the second time		*/
					/* this process hasn't heard from the succeeding	*/
					/* node for the last 8 secs and so will send a 		*/
					/* release complete message to the preceeding node 	*/
					/* and destroy itself.								*/
					if (T303_SECOND_EXP)
						{
						cause_value = AMSC_ATM_REL_CAUSE_TIMER_EXP;
						
						if (RTE_PROTOCOL_IS_PNNI)
							pnni_sig_crankback_ie_set (crankback_ie, PnniC_Blocked_Node, PNNIC_CRANKBACK_NO_ROUTE, 
														node_id, OPC_INT_UNDEF);
				        }
					}
				else
					{
					/* This must be a stream interrupt.  Obtain the		*/
					/* signaling packet and the message type.			*/
					atm_signal_pkptr = (Packet*) op_pro_argmem_access ();
					if (atm_signal_pkptr == OPC_NIL)
						ams_atm_cnet_error ("Unable to get signal packet from argument memory.", OPC_NIL, OPC_NIL);
				
					/* Obtain the pertinent information stored within	*/
					/* the signalling packet.							*/
					if (op_pk_nfd_get (atm_signal_pkptr, "call reference", &call_ref)     == OPC_COMPCODE_FAILURE ||
						op_pk_nfd_get (atm_signal_pkptr, "message type",   &message_type) == OPC_COMPCODE_FAILURE)
						{
						ams_atm_cnet_error ("Unable to get information from signal packet.", OPC_NIL, OPC_NIL);
						}
				
					/* Verify that the call reference value is valid.	*/
					if (call_ref != call_dsptr->call_ref)
						ams_atm_protocol_violation ("Call reference value in message is not valid.");
				
					/* Cancel the T303 timer.							*/
					if (op_ev_valid (T303_evhandle) == OPC_TRUE)
						{
						INSTALL_TRACE (tr_info);
						ams_atm_timer_cancel (&tr_info, AMSC_ATM_TIMER_T303, T303_evhandle);
						}
					}
				}
				FSM_PROFILE_SECTION_OUT (state3_exit_exec)


			/** state (Call Present (6)) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_atm_call_net_v3 [Call Present (6) trans conditions]", state3_trans_conds)
			FSM_INIT_COND (T303_FIRST_EXP)
			FSM_TEST_COND (ATM_REL_ANY)
			FSM_TEST_COND (ATM_CALL_PROC)
			FSM_TEST_COND (ATM_CONNECT)
			FSM_TEST_COND (T303_SECOND_EXP)
			FSM_TEST_LOGIC ("Call Present (6)")
			FSM_PROFILE_SECTION_OUT (state3_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 3, state3_enter_exec, ;, "T303_FIRST_EXP", "", "Call Present (6)", "Call Present (6)", "tr_77", "ams_atm_call_net_v3 [Call Present (6) -> Call Present (6) : T303_FIRST_EXP / ]")
				FSM_CASE_TRANSIT (1, 11, state11_enter_exec, ;, "ATM_REL_ANY", "", "Call Present (6)", "call clear", "tr_78", "ams_atm_call_net_v3 [Call Present (6) -> call clear : ATM_REL_ANY / ]")
				FSM_CASE_TRANSIT (2, 6, state6_enter_exec, ;, "ATM_CALL_PROC", "", "Call Present (6)", "Incoming Call Proceeding (9)", "tr_80", "ams_atm_call_net_v3 [Call Present (6) -> Incoming Call Proceeding (9) : ATM_CALL_PROC / ]")
				FSM_CASE_TRANSIT (3, 7, state7_enter_exec, ;, "ATM_CONNECT", "", "Call Present (6)", "Connect Request (8)", "tr_82", "ams_atm_call_net_v3 [Call Present (6) -> Connect Request (8) : ATM_CONNECT / ]")
				FSM_CASE_TRANSIT (4, 12, state12_enter_exec, ;, "T303_SECOND_EXP", "", "Call Present (6)", "release_cmpl", "tr_144", "ams_atm_call_net_v3 [Call Present (6) -> release_cmpl : T303_SECOND_EXP / ]")
				}
				/*---------------------------------------------------------*/



			/** state (call clear cont) enter executives **/
			FSM_STATE_ENTER_FORCED (4, "call clear cont", state4_enter_exec, "ams_atm_call_net_v3 [call clear cont enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_net_v3 [call clear cont enter execs]", state4_enter_exec)
				{
				/* If this state was invoked due to a 'release' message,	*/
				/* then prepare the flags required for sending other		*/
				/* release messages.										*/
				if (ATM_RELEASE)
					{
					/* Prepare the flags required for sending 'release'		*/
					/* messages in the correct directions.	Determine		*/
					/* which direction to send the next 'release' message. 	*/
					if (from_source_direction)
						{
						/* Send the next 'release' message to the dest.		*/
						release_to_src 	= OPC_FALSE;
						release_to_dest = OPC_TRUE;
						}
					else
						{
						/* Send the next 'release' message to the src.		*/
						release_to_src 	= OPC_TRUE;
						release_to_dest = OPC_FALSE;
						}
					}
				            
				/* If this state was invoked due to a "release complete"	*/
				/* message, then forward the "release complete" message in	*/
				/* the same direction.  									*/
				else if (ATM_RELEASE_CMPL)
					{
					/* Send a "release complete" message in the same 		*/
					/* direction and cause value as the previous one.		*/
					INSTALL_TRACE (tr_info);
					
					if (from_source_direction)
						{
						if ((call_dsptr->conn_type == AtmC_Conn_Type_SPVP) && (call_dsptr->to_src_vpi != AMSC_ATM_VPI_UNSET))
							{
							/* This is a PVP setup message. Free the VP on 	*/
							/* the source port 								*/
							ams_atm_vp_free (atm_state_ptr, call_dsptr->to_src_port, call_dsptr->to_src_vpi);
							call_dsptr->to_src_vpi = AMSC_ATM_VPI_UNSET;
							
							/* Decrement the call count on this port	*/
							ams_atm_port_call_count_decrement (atm_state_ptr, call_dsptr->to_src_port);
							}
						else if (call_dsptr->conn_type != AtmC_Conn_Type_SPVP)
							{
						    /* Decrement the number of calls if this is not a VC 	*/
							/* setup within the PVP									*/
							if (!((call_dsptr->to_dest_vpi > AMSC_ATM_DEFAULT_VPI) && (call_dsptr->conn_type == AtmC_Conn_Type_SVC)))
								{
								/* Decrement if the number of calls if the call is valid	*/
								if (ams_atm_vp_vc_call_ref (atm_state_ptr, call_dsptr->to_dest_port, 
									call_dsptr->to_dest_vpi, call_dsptr->to_dest_vci) != AMSC_ATM_CALL_REF_NONE)
									{
									/* Decrement the number of calls on this node	*/
									ams_atm_node_call_count_decrement (atm_state_ptr);
									
									/* Decrement the number of calls on this port	*/
									ams_atm_port_call_count_decrement (atm_state_ptr, call_dsptr->to_dest_port);
									}
								}
							
							/* Free the VP/VC for future use. */
							ams_atm_vp_vc_call_ref_free (atm_state_ptr, call_dsptr->to_dest_port, 
								call_dsptr->to_dest_vpi, call_dsptr->to_dest_vci, call_dsptr->call_ref);
							}
				
						/* Continue the message towards the called node. */
						ams_atm_release_complete_message_send (&tr_info, 
									 	conn_handle_ptr [call_dsptr->to_dest_port], call_dsptr->call_ref, 
										call_dsptr->to_dest_retry_count, call_dsptr->to_dest_port, cause_value, crankback_ie);
						}
					else
						{
						if ((call_dsptr->conn_type == AtmC_Conn_Type_SPVP) && (call_dsptr->to_dest_vpi != AMSC_ATM_VPI_UNSET))
							{
							/* This is a PVP setup message. Free the VP on 	*/
							/* the destination port 						*/
							ams_atm_vp_free (atm_state_ptr, call_dsptr->to_dest_port, call_dsptr->to_dest_vpi);
							call_dsptr->to_dest_vpi = AMSC_ATM_VPI_UNSET;
							
							/* Decrement the number of calls on this node	*/
							ams_atm_node_call_count_decrement (atm_state_ptr);
							
							/* Decrement the number of calls on this port	*/
							ams_atm_port_call_count_decrement (atm_state_ptr, call_dsptr->to_dest_port);
							}
						else
							{
						    /* Decrement the call count if this is not a VC setup	*/
							/* within the PVP										*/
							if (!((call_dsptr->to_src_vpi > AMSC_ATM_DEFAULT_VPI) && (call_dsptr->conn_type == AtmC_Conn_Type_SVC)))
								{
								/* Decrement if the call is valid	*/
								if (ams_atm_vp_vc_call_ref (atm_state_ptr, call_dsptr->to_src_port, 
									call_dsptr->to_src_vpi, call_dsptr->to_src_vci) != AMSC_ATM_CALL_REF_NONE)
									ams_atm_port_call_count_decrement (atm_state_ptr, call_dsptr->to_src_port);
								}
							
							/* Free the VP/VC for future use. */
							ams_atm_vp_vc_call_ref_free (atm_state_ptr, call_dsptr->to_src_port, 
								call_dsptr->to_src_vpi, call_dsptr->to_src_vci, call_dsptr->call_ref);
							}
				
						/* Continue the message towards the calling node. */
						ams_atm_release_complete_message_send (&tr_info, conn_handle_ptr [call_dsptr->to_src_port], 
										call_dsptr->call_ref, call_dsptr->to_src_retry_count, 
										call_dsptr->to_src_port, cause_value, crankback_ie);
				      	}
					}
				
				if (RTE_PROTOCOL_IS_PNNI)
					{
					/* Interrupt the pnni module indicating change in bandwidth allocation	*/ 
					ams_atm_call_net_pnni_module_intrpt (call_dsptr->to_src_port, call_dsptr->qos_desc.the_class);
					}
				
				}
				FSM_PROFILE_SECTION_OUT (state4_enter_exec)

			/** state (call clear cont) exit executives **/
			FSM_STATE_EXIT_FORCED (4, "call clear cont", "ams_atm_call_net_v3 [call clear cont exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_net_v3 [call clear cont exit execs]", state4_exit_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state4_exit_exec)


			/** state (call clear cont) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_atm_call_net_v3 [call clear cont trans conditions]", state4_trans_conds)
			FSM_INIT_COND (ATM_RELEASE)
			FSM_TEST_COND (ATM_RELEASE_CMPL)
			FSM_TEST_LOGIC ("call clear cont")
			FSM_PROFILE_SECTION_OUT (state4_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 9, state9_enter_exec, ;, "ATM_RELEASE", "", "call clear cont", "Release Indication (12)", "tr_94", "ams_atm_call_net_v3 [call clear cont -> Release Indication (12) : ATM_RELEASE / ]")
				FSM_CASE_TRANSIT (1, 5, state5_enter_exec, ;, "ATM_RELEASE_CMPL", "", "call clear cont", "NULL", "tr_95", "ams_atm_call_net_v3 [call clear cont -> NULL : ATM_RELEASE_CMPL / ]")
				}
				/*---------------------------------------------------------*/



			/** state (NULL) enter executives **/
			FSM_STATE_ENTER_UNFORCED (5, "NULL", state5_enter_exec, "ams_atm_call_net_v3 [NULL enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_net_v3 [NULL enter execs]", state5_enter_exec)
				{
				if (call_dsptr->conn_type != AtmC_Conn_Type_SPVP)
					{
					/* Decrement the call count if this is not a VC setup	*/
					/* within the PVP										*/
					if (!((call_dsptr->to_src_vpi > AMSC_ATM_DEFAULT_VPI) && (call_dsptr->conn_type == AtmC_Conn_Type_SVC)))
						{
						/* Decrement if the call is valid	*/
						if (ams_atm_vp_vc_call_ref (atm_state_ptr, call_dsptr->to_src_port, 
							call_dsptr->to_src_vpi, call_dsptr->to_src_vci) != AMSC_ATM_CALL_REF_NONE)
							ams_atm_port_call_count_decrement (atm_state_ptr, call_dsptr->to_src_port);
						}
					
					/* Free the VP/VC for future use. The procedure would free the	*/
					/* the VPI/VCI only if this call  still owns it.				*/
					ams_atm_vp_vc_call_ref_free (atm_state_ptr, call_dsptr->to_src_port, 
						call_dsptr->to_src_vpi, call_dsptr->to_src_vci, call_dsptr->call_ref);
					
					/* Decrement the number of calls if this is not a VC 	*/
					/* setup within the PVP									*/
					if (!((call_dsptr->to_dest_vpi > AMSC_ATM_DEFAULT_VPI) && (call_dsptr->conn_type == AtmC_Conn_Type_SVC)))
						{
						/* Decrement the number of calls if the call is valid	*/
						if (ams_atm_vp_vc_call_ref (atm_state_ptr, call_dsptr->to_dest_port, 
							call_dsptr->to_dest_vpi, call_dsptr->to_dest_vci) != AMSC_ATM_CALL_REF_NONE)
							{
							/* Decrement the number of calls on this node	*/
							ams_atm_node_call_count_decrement (atm_state_ptr);
							
							/* Decrement the number of calls on this port	*/
							ams_atm_port_call_count_decrement (atm_state_ptr, call_dsptr->to_dest_port);
							}
						}
					
					/* Free the VP/VC for future use.								*/
					ams_atm_vp_vc_call_ref_free (atm_state_ptr, call_dsptr->to_dest_port, 
						call_dsptr->to_dest_vpi, call_dsptr->to_dest_vci, call_dsptr->call_ref);
					}
				
				if (RTE_PROTOCOL_IS_PNNI)
					{
					/* Interrupt the pnni module indicating change in bandwidth allocation	*/ 
					ams_atm_call_net_pnni_module_intrpt (call_dsptr->to_dest_port, call_dsptr->qos_desc.the_class);
					}
				
				/* Remove the call from the list */
				ams_atm_call_remove (atm_state_ptr->call_mapping, call_dsptr->call_ref);					  
				
				/* Clear all self interrupts if any pending */
				if (op_ev_valid (T303_evhandle) && op_ev_pending (T303_evhandle))
					op_ev_cancel (T303_evhandle);
				if (op_ev_valid (T308_evhandle) && op_ev_pending (T308_evhandle))
					op_ev_cancel (T308_evhandle);
				if (op_ev_valid (T310_evhandle) && op_ev_pending (T310_evhandle))
					op_ev_cancel (T310_evhandle);
				if (op_ev_valid (T313_evhandle) && op_ev_pending (T313_evhandle))
					op_ev_cancel (T313_evhandle);
				
				/* Destroy this process. */
				if (op_pro_destroy (op_pro_self ()) == OPC_COMPCODE_FAILURE)
					ams_atm_cnet_error ("Unable to terminate process.", OPC_NIL, OPC_NIL);
				}
				FSM_PROFILE_SECTION_OUT (state5_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (11,"ams_atm_call_net_v3")


			/** state (NULL) exit executives **/
			FSM_STATE_EXIT_UNFORCED (5, "NULL", "ams_atm_call_net_v3 [NULL exit execs]")


			/** state (NULL) transition processing **/
			FSM_TRANSIT_MISSING ("NULL")
				/*---------------------------------------------------------*/



			/** state (Incoming Call Proceeding (9)) enter executives **/
			FSM_STATE_ENTER_UNFORCED (6, "Incoming Call Proceeding (9)", state6_enter_exec, "ams_atm_call_net_v3 [Incoming Call Proceeding (9) enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_net_v3 [Incoming Call Proceeding (9) enter execs]", state6_enter_exec)
				{
				if (LTRACE_ACTIVE)
					{
					sprintf (disp_string, "CALL PROCEEDING message from network for call with reference # = %d/%d.", 
						call_dsptr->call_ref, call_dsptr->to_dest_retry_count);
					op_prg_odb_print_major (pid_string, "Received CELL from ATM Translation module.", 
						disp_string, OPC_NIL);
					}
				
				/* Obtain the pertinent information stored		*/
				/* within the signalling packet and then 		*/
				/* destroy the packet.							*/				 
				if (op_pk_nfd_get (atm_signal_pkptr, "connection ID VPI", &vpi_value) == OPC_COMPCODE_FAILURE ||
					op_pk_nfd_get (atm_signal_pkptr, "conn_type", &conn_type) == OPC_COMPCODE_FAILURE ||
					op_pk_nfd_get (atm_signal_pkptr, "connection ID VCI", &vci_value) == OPC_COMPCODE_FAILURE)
					{
					ams_atm_cnet_error ("Unable to get information from signal packet.", OPC_NIL, OPC_NIL);
					}
				
				/* set the reverse direction support flag		*/
				rev_dir_flag = OPC_FALSE;
				
				/* Destroy the signalling packet.				*/
				op_pk_destroy (atm_signal_pkptr);
				
				if (vpi_value != AMSC_ATM_VPI_UNSET)
					{
					if (conn_type == AtmC_Conn_Type_SPVP)
						{
						if (ams_atm_vp_is_free (atm_state_ptr, call_dsptr->to_dest_port, vpi_value) == OPC_TRUE)
							{
							/* Check if the incoming call assignments are supported by this node	*/
							/* This is done since the available bandwidth could have changed from 	*/
							/* time the call setup was sent and a call proceeding is received.		*/			
							if (ams_atm_vp_supports_traffic (atm_state_ptr, call_dsptr->to_dest_port, AMSC_ATM_DEFAULT_VPI, call_dsptr->traf_contract_ptr,
															call_dsptr->qos_parms_ptr, call_dsptr->qos_desc.the_class, rev_dir_flag) == OPC_TRUE)
								{
								ams_atm_vp_alloc (atm_state_ptr, call_dsptr->to_dest_port, vpi_value, call_dsptr->qos_desc.the_class, 
												  call_dsptr->traf_contract_ptr, call_dsptr->qos_parms_ptr, rev_dir_flag);
								
								/* Increment the number of calls on this node	*/
								ams_atm_node_call_count_increment (atm_state_ptr);
								
								/* Increment the number of calls on this port	*/
								ams_atm_port_call_count_increment (atm_state_ptr, call_dsptr->to_dest_port);
						
								call_dsptr->to_dest_vpi  = vpi_value;
								call_dsptr->to_dest_vci  = AMSC_ATM_VCI_UNSET;
							
								if (LTRACE_PVP_ACTIVE)
									{
									sprintf (disp_string, "A PVP is being setup on outgoing port (%d) with VPI (%d)", 
											 call_dsptr->to_dest_port, vpi_value);
									
									op_prg_odb_print_major (pid_string, disp_string, OPC_NIL);
									}
							
								/* Update the next hop information	*/
								ams_atm_call_net_pvp_next_hop_update (vpi_value);
							
								if (RTE_PROTOCOL_IS_PNNI)
									{
									/* Interrupt the pnni module indicating change in bandwidth allocation	*/ 
									ams_atm_call_net_pnni_module_intrpt (call_dsptr->to_dest_port, call_dsptr->qos_desc.the_class);
									}
								}
							else
								{
								/* The node's port does not support the requested parameters by the	*/
								/* call. Send a release complete message to indicate the neighboring*/
								/* nodes to terminate the call.										*/
								/* Send the release complete message to the source 					*/
								ams_atm_release_complete_message_send (&tr_info, conn_handle_ptr [call_dsptr->to_src_port], 
																		call_dsptr->call_ref, call_dsptr->to_src_retry_count, 
																		call_dsptr->to_src_port, AMSC_ATM_REL_CAUSE_NORMAL, OPC_NIL);
								
								/* Send the release complete message to the next node	*/
								ams_atm_release_complete_message_send (&tr_info, conn_handle_ptr [call_dsptr->to_dest_port],
																		call_dsptr->call_ref, call_dsptr->to_dest_retry_count, 
																		call_dsptr->to_dest_port, AMSC_ATM_REL_CAUSE_NORMAL, OPC_NIL);
								
								if (call_dsptr->conn_type != AtmC_Conn_Type_SPVP)
									{
									/* Decrement the call count if this is not a VC setup	*/
									/* within the PVP										*/
									if (!((call_dsptr->to_src_vpi > AMSC_ATM_DEFAULT_VPI) && (call_dsptr->conn_type == AtmC_Conn_Type_SVC)))
										{
										/* Decrement if the call is valid	*/
										if (ams_atm_vp_vc_call_ref (atm_state_ptr, call_dsptr->to_src_port, 
											call_dsptr->to_src_vpi, call_dsptr->to_src_vci) != AMSC_ATM_CALL_REF_NONE)
											ams_atm_port_call_count_decrement (atm_state_ptr, call_dsptr->to_src_port);
										}
									
									/* Free the VP/VC on the source side for future use.	*/ 
									/* The procedure would free the VPI/VCI only if this 	*/
									/* call  still owns it.									*/
									ams_atm_vp_vc_call_ref_free (atm_state_ptr, call_dsptr->to_src_port, 
										call_dsptr->to_src_vpi, call_dsptr->to_src_vci, call_dsptr->call_ref);
									}
				
								/* Remove the process that handles this call,	*/
								/* if it exists. 								*/
								ams_atm_call_remove (atm_state_ptr->call_mapping, call_ref);
								
								terminate_process_flag = OPC_TRUE;
								}
							}
						else
							{
							sprintf (disp_string, "Allocation of VPI for call ref # %d failed", call_dsptr->call_ref);
							
							ams_atm_cnet_error (disp_string, "Call proceeding received with conflicting VPI assignments", OPC_NIL);
							}
						}
					else
						{
						/* Check for a conflict in the VPI/VCI asignment*/
						/* Though this should not happen, check and  	*/
						/* display an error message						*/
						if (ams_atm_vp_vc_is_free (atm_state_ptr, call_dsptr->to_dest_port, vpi_value, 
												   vci_value, &other_call_ref) == OPC_TRUE)
							{
							/* Check if the incoming call assignments are supported by this node	*/
							/* This is done since the available bandwidth could have changed from 	*/
							/* time the call setup was sent and a call proceeding is received.		*/
							if (ams_atm_vp_supports_traffic (atm_state_ptr, call_dsptr->to_dest_port, vpi_value, 
															 call_dsptr->traf_contract_ptr, call_dsptr->qos_parms_ptr, 
															 call_dsptr->qos_desc.the_class, rev_dir_flag) == OPC_TRUE)
								{
								/* The VPI and VCI values are set before the call   */
								/* forwarded										*/
								/* The actual bandwidth allocation  */
								/* for this call made during the 	*/
								/* next hop update call.			*/
								call_dsptr->to_dest_vpi		= vpi_value;
								call_dsptr->to_dest_vci 	= vci_value;
							
								/* Set the new next hop information	*/
								ams_atm_call_net_next_hop_update (call_dsptr->to_dest_port, vpi_value, vci_value, rev_dir_flag);
							
								if (RTE_PROTOCOL_IS_PNNI)
									{					
									/* Interrupt the pnni module indicating change in bandwidth allocation	*/ 
									ams_atm_call_net_pnni_module_intrpt (call_dsptr->to_dest_port, call_dsptr->qos_desc.the_class);
									}
								}
							else
								{
								/* The node's port does not support the requested parameters by the	*/
								/* call. Send a release complete message to indicate the neighboring*/
								/* nodes to terminate the call.										*/
								/* Send the release complete message to the source 					*/
								ams_atm_release_complete_message_send (&tr_info, conn_handle_ptr [call_dsptr->to_src_port], 
																		call_dsptr->call_ref, call_dsptr->to_src_retry_count, 
																		call_dsptr->to_src_port, AMSC_ATM_REL_CAUSE_NORMAL, OPC_NIL);
								
								/* Send the release complete message to the next node	*/
								ams_atm_release_complete_message_send (&tr_info, conn_handle_ptr [call_dsptr->to_dest_port],
																		call_dsptr->call_ref, call_dsptr->to_dest_retry_count, 
																		call_dsptr->to_dest_port, AMSC_ATM_REL_CAUSE_NORMAL, OPC_NIL);
							
								if (call_dsptr->conn_type != AtmC_Conn_Type_SPVP)
									{
									/* Decrement the call count if this is not a VC setup	*/
									/* within the PVP										*/
									if (!((call_dsptr->to_src_vpi > AMSC_ATM_DEFAULT_VPI) && (call_dsptr->conn_type == AtmC_Conn_Type_SVC)))
										{
										/* Decrement if the call is valid	*/
										if (ams_atm_vp_vc_call_ref (atm_state_ptr, call_dsptr->to_src_port, 
											call_dsptr->to_src_vpi, call_dsptr->to_src_vci) != AMSC_ATM_CALL_REF_NONE)
											ams_atm_port_call_count_decrement (atm_state_ptr, call_dsptr->to_src_port);
										}
									
									/* Free the VP/VC on the source side for future use.	*/ 
									/* The procedure would free the VPI/VCI only if this 	*/
									/* call  still owns it.									*/
									ams_atm_vp_vc_call_ref_free (atm_state_ptr, call_dsptr->to_src_port, 
										call_dsptr->to_src_vpi, call_dsptr->to_src_vci, call_dsptr->call_ref);
									}
				
								/* Remove the process that handles this call,	*/
								/* if it exists. 								*/
								ams_atm_call_remove (atm_state_ptr->call_mapping, call_ref);
									
								terminate_process_flag = OPC_TRUE;
								}
							}
						else
							{
							sprintf(disp_string, "allocation of VPI/VCI for call ref # %d failed", call_dsptr->call_ref);
							
							ams_atm_cnet_error (disp_string,"Call proceeding received with conflicting VPI/VCI assignments",OPC_NIL);
							}
						}
					}
				else
					{
					/* We have received a call_proceeding/connect from the next */
					/* which has accepted our VPI/VCI request and will  */
					/* the same for the call.							*/
					}
				
				if (terminate_process_flag == OPC_TRUE)
					{
					/* Destroy this process. */
					if (op_pro_destroy (op_pro_self ()) == OPC_COMPCODE_FAILURE)
						ams_atm_cnet_error ("Unable to terminate process.", OPC_NIL, OPC_NIL);
					}
				else
					{
					/* Start the T310 timer.					*/
					INSTALL_TRACE (tr_info);
					T310_evhandle = ams_atm_timer_schedule (&tr_info, AMSC_ATM_TIMER_T310);
				
					/* Set the call status.						*/
					call_dsptr->status =  AMSC_ATM_CALL_STATUS_IN_CALL_PROC;
					}
				}
				FSM_PROFILE_SECTION_OUT (state6_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (13,"ams_atm_call_net_v3")


			/** state (Incoming Call Proceeding (9)) exit executives **/
			FSM_STATE_EXIT_UNFORCED (6, "Incoming Call Proceeding (9)", "ams_atm_call_net_v3 [Incoming Call Proceeding (9) exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_net_v3 [Incoming Call Proceeding (9) exit execs]", state6_exit_exec)
				{
				/* This state expects one of several events to occur: 	*/
				/* 1. T310 timer expiration.							*/
				/* 2. Connect message.									*/
				/* 3. Release complete message.							*/
				/* 4. Setup message 									*/
				
				/* Determine what caused the process to wake up. */
				intrpt_type = op_intrpt_type ();
				
				/* If the event is a timer, then verify that it is the	*/
				/* correct timer. 										*/
				if (ATM_TIMER)
					{
					/* Verify that this is the T310 timer. */
					intrpt_code = op_intrpt_code ();
					if (intrpt_code != AMSC_ATM_TIMER_T310)
						ams_atm_protocol_violation ("Timer other than T310 expired.");
				
					/* The transition conditions will cause the process	*/
					/* to go to the "Release Request (11)" state which	*/
					/* will send a release message.						*/
					/* Send a 'release' message towards both source and	*/
					/* destination.										*/
					release_to_src = OPC_TRUE;
					release_to_dest = OPC_TRUE;
					}
				else
					{
					/* This must be a stream interrupt.  Obtain the	*/
					/* signal packet and the message type.			*/
				
					/* Obtain the signalling packet pointer.		*/
					atm_signal_pkptr = (Packet*) op_pro_argmem_access ();
					if (atm_signal_pkptr == OPC_NIL)
						ams_atm_cnet_error ("Unable to get signal packet from argument memory.", OPC_NIL, OPC_NIL);
				
					/* Obtain the pertinent information stored		*/
					/* within the signalling packet.				*/
					if (op_pk_nfd_get (atm_signal_pkptr, "call reference", &call_ref) == OPC_COMPCODE_FAILURE ||
						op_pk_nfd_get (atm_signal_pkptr, "message type", &message_type) == OPC_COMPCODE_FAILURE)
						{
						ams_atm_cnet_error ("Unable to get information from signal packet.", OPC_NIL, OPC_NIL);
						}
				
					/* Verify that the call reference value is valid. */
					if (call_ref != call_dsptr->call_ref)
						ams_atm_protocol_violation ("Call reference value in message is not valid.");
				
					/* Cancel the T310 timer.							*/
					if (op_ev_valid (T310_evhandle) == OPC_TRUE)
						{
						INSTALL_TRACE (tr_info);
						ams_atm_timer_cancel (&tr_info, AMSC_ATM_TIMER_T310, T310_evhandle);
						}
					}
				}
				FSM_PROFILE_SECTION_OUT (state6_exit_exec)


			/** state (Incoming Call Proceeding (9)) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_atm_call_net_v3 [Incoming Call Proceeding (9) trans conditions]", state6_trans_conds)
			FSM_INIT_COND (ATM_REL_ANY)
			FSM_TEST_COND (ATM_CONNECT)
			FSM_TEST_COND (T310_EXP)
			FSM_TEST_LOGIC ("Incoming Call Proceeding (9)")
			FSM_PROFILE_SECTION_OUT (state6_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 11, state11_enter_exec, ;, "ATM_REL_ANY", "", "Incoming Call Proceeding (9)", "call clear", "tr_81", "ams_atm_call_net_v3 [Incoming Call Proceeding (9) -> call clear : ATM_REL_ANY / ]")
				FSM_CASE_TRANSIT (1, 7, state7_enter_exec, ;, "ATM_CONNECT", "", "Incoming Call Proceeding (9)", "Connect Request (8)", "tr_83", "ams_atm_call_net_v3 [Incoming Call Proceeding (9) -> Connect Request (8) : ATM_CONNECT / ]")
				FSM_CASE_TRANSIT (2, 9, state9_enter_exec, ;, "T310_EXP", "", "Incoming Call Proceeding (9)", "Release Indication (12)", "tr_87", "ams_atm_call_net_v3 [Incoming Call Proceeding (9) -> Release Indication (12) : T310_EXP / ]")
				}
				/*---------------------------------------------------------*/



			/** state (Connect Request (8)) enter executives **/
			FSM_STATE_ENTER_UNFORCED (7, "Connect Request (8)", state7_enter_exec, "ams_atm_call_net_v3 [Connect Request (8) enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_net_v3 [Connect Request (8) enter execs]", state7_enter_exec)
				{
				/* This state primarily handles a CONNECT message. 		*/
				/* If it is a CONNECT message, then send a CONNECT ACK	*/
				/* message to the called node.							*/
				/* If this node did not assign VPI/VCI values in its 	*/
				/* SETUP message and did not get a CALL PROCEEDING		*/
				/* then it is likely that the CONNECT message will 		*/
				/* the VPI/VCI values to be used.						*/
				if (ATM_CONNECT)
					{
					if (LTRACE_ACTIVE)
						{
						sprintf (disp_string, "CONNECT message from network for call with reference # = %d/%d.", 
								 call_dsptr->call_ref, call_dsptr->to_dest_retry_count);
						
						op_prg_odb_print_major (pid_string, "Received CELL from ATM Translation module.", 
												disp_string, OPC_NIL);
						}
					
					/* Check for the forward direction support for the	*/
					/* received traffic contract. Set a flag to 		*/
					/* indicate this.									*/
					rev_dir_flag = OPC_FALSE;
				
					/* Obtain the pertinent information stored		*/
					/* within the signalling packet and then 		*/
					/* destroy the packet.							*/				 
					if (op_pk_nfd_get (atm_signal_pkptr, "connection ID VPI", &vpi_value) 	== OPC_COMPCODE_FAILURE ||
						op_pk_nfd_get (atm_signal_pkptr, "conn_type", &conn_type) 			== OPC_COMPCODE_FAILURE ||
						op_pk_nfd_get (atm_signal_pkptr, "connection ID VCI", &vci_value) 	== OPC_COMPCODE_FAILURE ||
						op_pk_nfd_get (atm_signal_pkptr, "dest node objid", &node_objid) 	== OPC_COMPCODE_FAILURE)
						{
						ams_atm_cnet_error ("Unable to get information from signal packet.", OPC_NIL, OPC_NIL);
						}
				
					/* Destroy the signalling packet.				*/
					op_pk_destroy (atm_signal_pkptr);
				
					if (vpi_value != AMSC_ATM_VPI_UNSET)
						{
						if (conn_type == AtmC_Conn_Type_SPVP)
							{
							if (ams_atm_vp_is_free (atm_state_ptr, call_dsptr->to_dest_port, vpi_value) == OPC_TRUE)
								{
								/* Check if the incoming call assignments are supported by this node	*/
								/* This is done since the available bandwidth could have changed from 	*/
								/* time the call setup was sent and a call proceeding is received.		*/
								if (ams_atm_vp_supports_traffic (atm_state_ptr, call_dsptr->to_dest_port, AMSC_ATM_DEFAULT_VPI, 
																 call_dsptr->traf_contract_ptr, call_dsptr->qos_parms_ptr, 
																 call_dsptr->qos_desc.the_class, rev_dir_flag) == OPC_TRUE)
									{
									ams_atm_vp_alloc (atm_state_ptr, call_dsptr->to_dest_port, vpi_value, 
													  call_dsptr->qos_desc.the_class, call_dsptr->traf_contract_ptr, 
													  call_dsptr->qos_parms_ptr, rev_dir_flag);
									
									/* Increment the number of calls on this node	*/
									ams_atm_node_call_count_increment (atm_state_ptr);
									
									/* Increment the number of calls on this port	*/
									ams_atm_port_call_count_increment (atm_state_ptr, call_dsptr->to_dest_port);
						
									call_dsptr->to_dest_vpi  = vpi_value;
									call_dsptr->to_dest_vci  = AMSC_ATM_VCI_UNSET;
								
									/* Update the next hop information	*/
									ams_atm_call_net_pvp_next_hop_update (vpi_value);
								
									if (RTE_PROTOCOL_IS_PNNI)
										{
										/* Interrupt the pnni module indicating change in bandwidth allocation	*/ 
										ams_atm_call_net_pnni_module_intrpt (call_dsptr->to_dest_port, call_dsptr->qos_desc.the_class);
										}
									}
								else
									{
									/* The node's port does not support the requested parameters by the	*/
									/* call. Send a release complete message to indicate the neighboring*/
									/* nodes to terminate the call.										*/
									/* Send the release complete message to the source 					*/
									ams_atm_release_complete_message_send (&tr_info, conn_handle_ptr [call_dsptr->to_src_port], 
																			call_dsptr->call_ref, call_dsptr->to_src_retry_count, 
																			call_dsptr->to_src_port, AMSC_ATM_REL_CAUSE_NORMAL, OPC_NIL);
								
									/* Send the release complete message to the next node	*/
									ams_atm_release_complete_message_send (&tr_info, conn_handle_ptr [call_dsptr->to_dest_port],
																			call_dsptr->call_ref, call_dsptr->to_dest_retry_count, 
																			call_dsptr->to_dest_port, AMSC_ATM_REL_CAUSE_NORMAL, OPC_NIL);
								
									/* Remove the process that handles this call,	*/
									/* if it exists. 								*/
									ams_atm_call_remove (atm_state_ptr->call_mapping, call_ref);
									
									terminate_process_flag = OPC_TRUE;
									}
								}
							else
								{
								sprintf (disp_string, "Allocation of VPI for call ref # %d failed", call_dsptr->call_ref);
								
								ams_atm_cnet_error (disp_string, "Connect received with conflicting VPI assignments", OPC_NIL);
								}
							}
						else
							{
							/* The values not being UNSET means that the 	*/
							/* succeding node controls the VP/VC assignment */
							/* for this port.								*/ 
							/* Check for a conflict in the VPI/VCI asignment*/
							/* Though this should not happen, check and  	*/
							/* display an error message						*/
					
							if (ams_atm_vp_vc_is_free (atm_state_ptr, call_dsptr->to_dest_port, vpi_value, 
													   vci_value, &other_call_ref) == OPC_TRUE)
								{
								/* Check if the incoming call assignments are supported by this node	*/
								/* This is done since the available bandwidth could have changed from 	*/
								/* time the call setup was sent and a call proceeding is received.		*/
								if (ams_atm_vp_supports_traffic (atm_state_ptr, call_dsptr->to_dest_port, vpi_value, 
																 call_dsptr->traf_contract_ptr, call_dsptr->qos_parms_ptr, 
																 call_dsptr->qos_desc.the_class, rev_dir_flag) == OPC_TRUE)
									{
									/* The actual bandwidth allocation is made 		*/
									/* during the call to next hop update procedure.*/
									call_dsptr->to_dest_vpi		= vpi_value;
									call_dsptr->to_dest_vci 	= vci_value;
							
									/* Set the new next hop information				*/
									ams_atm_call_net_next_hop_update (call_dsptr->to_dest_port, vpi_value, vci_value, rev_dir_flag);
							
									if (RTE_PROTOCOL_IS_PNNI)
										{
										/* Interrupt the pnni module indicating change in bandwidth allocation	*/ 
										ams_atm_call_net_pnni_module_intrpt (call_dsptr->to_dest_port, call_dsptr->qos_desc.the_class);
										}
									}
								else
									{
									/* The node's port does not support the requested parameters by the	*/
									/* call. Send a release complete message to indicate the neighboring*/
									/* nodes to terminate the call.										*/
									/* Send the release complete message to the source 					*/
									ams_atm_release_complete_message_send (&tr_info, conn_handle_ptr [call_dsptr->to_src_port], 
																			call_dsptr->call_ref, call_dsptr->to_src_retry_count, 
																			call_dsptr->to_src_port, AMSC_ATM_REL_CAUSE_NORMAL, OPC_NIL);
								
									/* Send the release complete message to the next node	*/
									ams_atm_release_complete_message_send (&tr_info, conn_handle_ptr [call_dsptr->to_dest_port],
																			call_dsptr->call_ref, call_dsptr->to_dest_retry_count, 
																			call_dsptr->to_dest_port, AMSC_ATM_REL_CAUSE_NORMAL, OPC_NIL);
								
									/* Remove the process that handles this call,	*/
									/* if it exists. 								*/
									ams_atm_call_remove (atm_state_ptr->call_mapping, call_ref);
									
									terminate_process_flag = OPC_TRUE;
									}
								}
							else
								{
								sprintf (disp_string, "allocation of VPI/VCI for call ref # %d failed", call_dsptr->call_ref);
								
								ams_atm_cnet_error (disp_string, "Connect received with conflicting VPI/VCI assignments", OPC_NIL);
								}
							}
						}
					else
						{
						/* We have received a connect from the next		    */
						/* which has accepted our VPI/VCI request and will  */
						/* the same for the call.							*/
						}
				
					if (terminate_process_flag != OPC_TRUE)
						{
						/* Send a CONNECT ACK message to the previous node.	*/
						INSTALL_TRACE (tr_info);
						ams_atm_connect_ack_message_send (&tr_info, conn_handle_ptr [call_dsptr->to_dest_port], 
															call_dsptr->call_ref, call_dsptr->to_dest_retry_count, 
															call_dsptr->to_dest_port);
				
						/* Set the call status.								*/
						call_dsptr->status =  AMSC_ATM_CALL_STATUS_CONN_REQUEST;
						}
					}
				
				if (terminate_process_flag == OPC_TRUE)
					{
					/* Destroy this process. */
					if (op_pro_destroy (op_pro_self ()) == OPC_COMPCODE_FAILURE)
						ams_atm_cnet_error ("Unable to terminate process.", OPC_NIL, OPC_NIL);
					}
				else
					{
					if (reroute_on_failure == OPC_FALSE)
						{
						/* Send a "connect" message to the next	node.		*/
						INSTALL_TRACE (tr_info);
						ams_atm_connect_message_send (&tr_info, conn_handle_ptr [call_dsptr->to_src_port], 
														call_dsptr->call_ref, call_dsptr->to_src_retry_count, call_dsptr->to_src_port, 
														call_dsptr->to_src_vpi, call_dsptr->to_src_vci, OPC_FALSE, 
														call_dsptr->traf_contract_ptr, node_objid, call_dsptr->conn_type);
				
						/* Start the T313 timer.							*/
						INSTALL_TRACE (tr_info);
						T313_evhandle = ams_atm_timer_schedule (&tr_info, AMSC_ATM_TIMER_T313);
						}
					else
						{
						/* This call has been rerouted. Set the	*/
						/* reroute flag to false and schedule	*/
						/* a self interrupt to move to the 		*/
						/* ACTIVE state as there will be no		*/
						/* connect ACk received from the		*/
						/* previous node as no connect is sent	*/
						/* back as this is the calling switch	*/
						reroute_on_failure = OPC_FALSE;
						op_intrpt_schedule_self (op_sim_time (), AMSC_ACTIVE_CALL);
						}
					}
				}
				FSM_PROFILE_SECTION_OUT (state7_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (15,"ams_atm_call_net_v3")


			/** state (Connect Request (8)) exit executives **/
			FSM_STATE_EXIT_UNFORCED (7, "Connect Request (8)", "ams_atm_call_net_v3 [Connect Request (8) exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_net_v3 [Connect Request (8) exit execs]", state7_exit_exec)
				{
				/* This state expects one of several events to occur: 	*/
				/* 1. T313 timer expiration.							*/
				/* 2. Connect ack message.								*/
				
				/* Determine what caused the process to wake up.		*/
				intrpt_type = op_intrpt_type ();
				intrpt_code = op_intrpt_code ();
				
				/* If the event is a timer, then verify that it is the	*/
				/* correct timer. 										*/
				if (ATM_TIMER && !REROUTE_CALL_ACTIVE)
					{
					/* Verify that this is the T313 timer.				*/
					if (intrpt_code != AMSC_ATM_TIMER_T313)
						ams_atm_protocol_violation ("Timer other than T313 expired.");
				
					/* set the cause value to be equal to release due to*/
					/* timer expiry.									*/
					cause_value = AMSC_ATM_REL_CAUSE_TIMER_EXP;
				
					/* The transition conditions will cause the process	*/
					/* to go to the "Release Request (11)" state which	*/
					/* will send a release message.						*/
					/* Send a 'release' message towards both source and	*/
					/* destination.										*/
					release_to_src = OPC_TRUE;
					release_to_dest = OPC_TRUE;
					}
				else if (REROUTE_CALL_ACTIVE)
					{
					/* Self interrupt during a reroute of a call due to	*/
					/* failures in the network. This interrupt is 		*/
					/* scheduled as this is the calling node of the		*/
					/* call and no connect is sent to the UNI node.		*/
					/* Hence, no connect ACK will be received from the	*/
					/* UNI node to make the call move to active			*/
					
					/* DO NOTHING	*/
					}
				else
					{
					/* This must be a stream interrupt.  Obtain the		*/
					/* signaling packet and the message type.			*/
					atm_signal_pkptr = (Packet*) op_pro_argmem_access ();
					if (atm_signal_pkptr == OPC_NIL)
						ams_atm_cnet_error ("Unable to get signal packet from argument memory.", OPC_NIL, OPC_NIL);
				
					/* Obtain the pertinent information stored within	*/
					/* the signalling packet.							*/
					if (op_pk_nfd_get (atm_signal_pkptr, "call reference", 	&call_ref)		== OPC_COMPCODE_FAILURE ||
						op_pk_nfd_get (atm_signal_pkptr, "message type", 	&message_type)	== OPC_COMPCODE_FAILURE)
						{
						ams_atm_cnet_error ("Unable to get information from signal packet.", OPC_NIL, OPC_NIL);
						}
				
					/* Verify that the call reference value is valid.	*/
					if (call_ref != call_dsptr->call_ref)
						ams_atm_protocol_violation ("Call reference value in message is not valid.");
				
					/* Cancel the T313 timer.							*/
					if (op_ev_valid (T313_evhandle) == OPC_TRUE)
						{
						INSTALL_TRACE (tr_info);
						ams_atm_timer_cancel (&tr_info, AMSC_ATM_TIMER_T313, T313_evhandle);
						}
					}
				}
				FSM_PROFILE_SECTION_OUT (state7_exit_exec)


			/** state (Connect Request (8)) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_atm_call_net_v3 [Connect Request (8) trans conditions]", state7_trans_conds)
			FSM_INIT_COND (ATM_CONNECT_ACK || REROUTE_CALL_ACTIVE)
			FSM_TEST_COND (T313_EXP)
			FSM_TEST_COND (ATM_REL_ANY)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("Connect Request (8)")
			FSM_PROFILE_SECTION_OUT (state7_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 8, state8_enter_exec, ;, "ATM_CONNECT_ACK || REROUTE_CALL_ACTIVE", "", "Connect Request (8)", "Active (10)", "tr_84", "ams_atm_call_net_v3 [Connect Request (8) -> Active (10) : ATM_CONNECT_ACK || REROUTE_CALL_ACTIVE / ]")
				FSM_CASE_TRANSIT (1, 9, state9_enter_exec, ;, "T313_EXP", "", "Connect Request (8)", "Release Indication (12)", "tr_90", "ams_atm_call_net_v3 [Connect Request (8) -> Release Indication (12) : T313_EXP / ]")
				FSM_CASE_TRANSIT (2, 11, state11_enter_exec, ;, "ATM_REL_ANY", "", "Connect Request (8)", "call clear", "tr_129", "ams_atm_call_net_v3 [Connect Request (8) -> call clear : ATM_REL_ANY / ]")
				FSM_CASE_TRANSIT (3, 7, state7_enter_exec, ;, "default", "", "Connect Request (8)", "Connect Request (8)", "tr_140", "ams_atm_call_net_v3 [Connect Request (8) -> Connect Request (8) : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (Active (10)) enter executives **/
			FSM_STATE_ENTER_UNFORCED (8, "Active (10)", state8_enter_exec, "ams_atm_call_net_v3 [Active (10) enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_net_v3 [Active (10) enter execs]", state8_enter_exec)
				{
				if (ATM_CONNECT_ACK)
					{
					/* We have received a CONNECT ACK Message	*/
					if (LTRACE_ACTIVE)
						{
						sprintf (disp_string, "CONNECT ACK message from network for call with reference # = %d/%d.", 
							call_ref, call_dsptr->to_src_retry_count);
						op_prg_odb_print_major (pid_string, "Received CELL from ATM Translation module.", 
							disp_string, OPC_NIL);
						}
				
					/* Destroy the signalling packet.	*/
					op_pk_destroy (atm_signal_pkptr);
					}
				
				/* Upadte the VPI/VCI assignments.	*/
				ams_atm_call_net_final_hop_updates (call_dsptr->to_dest_port, call_dsptr->to_dest_vpi, call_dsptr->to_dest_vci);
				
				/* Set the call status.				*/
				call_dsptr->status =  AMSC_ATM_CALL_STATUS_ACTIVE;
				
				/* Reset the number of attempt to reroute the SPVC	*/
				num_spvc_reroute_attempts = 0;
				}
				FSM_PROFILE_SECTION_OUT (state8_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (17,"ams_atm_call_net_v3")


			/** state (Active (10)) exit executives **/
			FSM_STATE_EXIT_UNFORCED (8, "Active (10)", "ams_atm_call_net_v3 [Active (10) exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_net_v3 [Active (10) exit execs]", state8_exit_exec)
				{
				/* This state expects one event to occur: 	*/
				/* 1. Release message.						*/
				
				/* Obtain the interrupt type. */
				intrpt_type = op_intrpt_type ();
				intrpt_code = op_intrpt_code ();
				
				if (AAL_INTRPT && !FAILURE_EVENT)
					{
					/* Obtain the AA primitive and verify its validity. */
					if_iciptr = op_intrpt_ici ();
					if (if_iciptr == OPC_NIL ||
						op_ici_attr_get (if_iciptr, "primitive", &primitive) == OPC_COMPCODE_FAILURE)
						{
						ams_atm_cnet_error ("Unable to get primitive from ICI.", OPC_NIL, OPC_NIL);
						}
				
					if (primitive == AMSC_AA_RELEASE_Ind)
						{
						if (LTRACE_ACTIVE)
							{
							op_prg_odb_print_major (pid_string, 
								"Received RELEASE Indication from AAL (SSCOP) via call control.", OPC_NIL);			
							}
						
						/* Access the failed port number determined by ams_atm_signaling process */
						failed_port_ptr = (int *) op_pro_argmem_access ();
						
						if (call_dsptr->to_dest_port == *failed_port_ptr) 
							{
							/* The port connecting to the destination node has failed.  */
							/* Send a release message on the source port.				*/
							release_to_src  = OPC_TRUE;
							release_to_dest = OPC_FALSE;
							}
						else
							{
							/* The port connecting to the source port has failed.*/
							/* Send a release message on the destination port.	 */
							release_to_dest = OPC_TRUE;
							release_to_src  = OPC_FALSE;
							}
						}
					}
				else if (FAILURE_EVENT)
					{
					failure_info = (AtmT_Failure_Info*) op_pro_argmem_access ();
				
					cause_value = failure_info->cause_val;
					
					/* Figure out which direction (to_src or to_dest) */
					if (call_dsptr->to_dest_port == failure_info->failed_port)
						{
						release_to_src  = OPC_TRUE;
						release_to_dest = OPC_FALSE;
						}
					else
						{
						release_to_dest = OPC_TRUE;
						release_to_src  = OPC_FALSE;
						}
					
					
					if (release_to_src)
						{	
						/* The port connecting to the destination node has failed.  */
									
						/* Decrement the number of calls if the call is valid	*/
						if (ams_atm_vp_vc_call_ref (atm_state_ptr, call_dsptr->to_dest_port, 
							call_dsptr->to_dest_vpi, call_dsptr->to_dest_vci) != AMSC_ATM_CALL_REF_NONE)
							{
							/* Decrement the number of calls on this node	*/
							ams_atm_node_call_count_decrement (atm_state_ptr);
						
							/* Decrement the number of calls on this port	*/
							ams_atm_port_call_count_decrement (atm_state_ptr, call_dsptr->to_dest_port);
							}
											
						/* Free the VP/VC for future use. */
						ams_atm_vp_vc_call_ref_free (atm_state_ptr, call_dsptr->to_dest_port, 
							call_dsptr->to_dest_vpi, call_dsptr->to_dest_vci, call_dsptr->call_ref);
							
						if (!CALLING_SWITCH)
							{
							/* Send the message towards the calling node.				*/
							ams_atm_release_complete_message_send (&tr_info, conn_handle_ptr [call_dsptr->to_src_port], 
																	call_dsptr->call_ref, call_dsptr->to_src_retry_count, 
																	call_dsptr->to_src_port, AMSC_ATM_REL_CAUSE_FAILURE, 
																	crankback_ie);
							}
						else
							{
							/* This is the calling switch	*/
								
							/* Set the Reroute flag to TRUE	*/
							reroute_on_failure = OPC_TRUE;
						
							/* Reset the route taken	*/
							route_list_ptr = ams_atm_route_info_list_copy (copy_route_lptr);
							record_route_lptr = ams_atm_route_info_list_copy (copy_record_rte_ptr);
						
							/* Reset the call field values.					*/
							call_dsptr->to_dest_port = AMSC_ATM_PORT_UNSET;
							call_dsptr->to_dest_vpi  = AMSC_ATM_VPI_UNSET;
							call_dsptr->to_dest_vci  = AMSC_ATM_VCI_UNSET;
							
							/* Reset the route index so that all routes are considered	*/
							route_index = 0;
							
							/* Increment the retry count in call description */
							/* data structure.                               */
							call_dsptr->to_dest_retry_count++;
							}
						
						if (RTE_PROTOCOL_IS_PNNI)
							{
							/* Interrupt the pnni module indicating change in bandwidth allocation	*/ 
							ams_atm_call_net_pnni_module_intrpt (call_dsptr->to_dest_port, call_dsptr->qos_desc.the_class);
							}
						}
					else
						{
						/* The port connecting to the source port has failed.*/
								
						/* Decrement if the call count if the call is valid	*/
						if (ams_atm_vp_vc_call_ref (atm_state_ptr, call_dsptr->to_src_port, 
							call_dsptr->to_src_vpi, call_dsptr->to_src_vci) != AMSC_ATM_CALL_REF_NONE)
							{
							/* Decrement the number of calls on this node	*/
							ams_atm_node_call_count_decrement (atm_state_ptr);
									
							/* Decrement the number of calls on this port	*/
							ams_atm_port_call_count_decrement (atm_state_ptr, call_dsptr->to_src_port);
							}
									
						/* Free the VP/VC for future use. */
						ams_atm_vp_vc_call_ref_free (atm_state_ptr, call_dsptr->to_src_port, 
										call_dsptr->to_src_vpi, call_dsptr->to_src_vci, call_dsptr->call_ref);
						
						/* Send the message towards the called node.	*/
						ams_atm_release_complete_message_send (&tr_info, conn_handle_ptr [call_dsptr->to_dest_port], 
																call_dsptr->call_ref, call_dsptr->to_dest_retry_count, 
																call_dsptr->to_dest_port, AMSC_ATM_REL_CAUSE_FAILURE, 
																crankback_ie);
						
						/* Do not try and reroute the call as the source port has failed	*/
						/* If this is the calling switch, the port connecting to the UNI	*/
						/* node has failed. In this case, the call should not be rerouted	*/
						call_dsptr->calling_switch = OPC_FALSE;
						}
					}
				else
					{
					/* Obtain the signalling packet pointer. */
					atm_signal_pkptr = (Packet*) op_pro_argmem_access ();
					if (atm_signal_pkptr == OPC_NIL)
						ams_atm_cnet_error ("Unable to get signal packet from argument memory.", OPC_NIL, OPC_NIL);
				
					/* Obtain the pertinent information stored	*/
					/* within the signalling packet.			*/
					if (op_pk_nfd_get (atm_signal_pkptr, "call reference", &call_ref) == OPC_COMPCODE_FAILURE   ||
						op_pk_nfd_get (atm_signal_pkptr, "message type", &message_type) == OPC_COMPCODE_FAILURE ||
						op_pk_nfd_get (atm_signal_pkptr, "cause", &cause_value) == OPC_COMPCODE_FAILURE)
						{
						ams_atm_cnet_error ("Unable to get information from signal packet.", OPC_NIL, OPC_NIL);
						}
					
					/* If this is a failure event, reset the route index	*/
					/* to try every possible route							*/
					if (cause_value == AMSC_ATM_REL_CAUSE_FAILURE)
						route_index = 0;
				
					/* Verify that the call reference value is valid. */
					if (call_ref != call_dsptr->call_ref)
						ams_atm_protocol_violation ("Call reference value in message is not valid.");
					}
				
				}
				FSM_PROFILE_SECTION_OUT (state8_exit_exec)


			/** state (Active (10)) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_atm_call_net_v3 [Active (10) trans conditions]", state8_trans_conds)
			FSM_INIT_COND (AAL_INTRPT  && !FAILURE_EVENT)
			FSM_TEST_COND (FAILURE_EVENT && !CALLING_SWITCH)
			FSM_TEST_COND (FAILURE_EVENT && CALLING_SWITCH)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("Active (10)")
			FSM_PROFILE_SECTION_OUT (state8_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 9, state9_enter_exec, ;, "AAL_INTRPT  && !FAILURE_EVENT", "", "Active (10)", "Release Indication (12)", "tr_141", "ams_atm_call_net_v3 [Active (10) -> Release Indication (12) : AAL_INTRPT  && !FAILURE_EVENT / ]")
				FSM_CASE_TRANSIT (1, 5, state5_enter_exec, ;, "FAILURE_EVENT && !CALLING_SWITCH", "", "Active (10)", "NULL", "tr_152", "ams_atm_call_net_v3 [Active (10) -> NULL : FAILURE_EVENT && !CALLING_SWITCH / ]")
				FSM_CASE_TRANSIT (2, 13, state13_enter_exec, ;, "FAILURE_EVENT && CALLING_SWITCH", "", "Active (10)", "retry_on_failure", "tr_164", "ams_atm_call_net_v3 [Active (10) -> retry_on_failure : FAILURE_EVENT && CALLING_SWITCH / ]")
				FSM_CASE_TRANSIT (3, 11, state11_enter_exec, ;, "default", "", "Active (10)", "call clear", "tr_85", "ams_atm_call_net_v3 [Active (10) -> call clear : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (Release Indication (12)) enter executives **/
			FSM_STATE_ENTER_UNFORCED (9, "Release Indication (12)", state9_enter_exec, "ams_atm_call_net_v3 [Release Indication (12) enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_net_v3 [Release Indication (12) enter execs]", state9_enter_exec)
				{
				/* If this enter executive can be entered for	*/
				/* the first time when transitioning from other */
				/* states or can be reentered due to transition	*/
				/* from its own exit executives. 				*/
				/* Case 1: First time entry: Based onthe release*/
				/* flags release messages are sent out in the 	*/
				/* appropriate directions. The send_or_resend	*/
				/* flag still maintains its initialized value of*/
				/* OPC_TRUE.									*/
				/* Case 2: Re-entry: The release messages are 	*/
				/* sent only if the reentry was due to a timer	*/
				/* expiry otherwise the send_or_resend flag 	*/
				/* would be OPC_FALSE.							*/
				if (send_or_resend_release == OPC_TRUE)
					{
					/* Prepare trace information. */
					INSTALL_TRACE (tr_info);
				
					if (T310_EXP)
				   		{
						/* On timer expiries send a release towards the source with a	*/
						/* cause value NO_ROUTE. This would trigger crankback at the 	*/
						/* preceeding node. Send a cause value of TIMER_EXPIRY towards	*/
						/* the destination.												*/
						
						/* Send a 'release' message towards the calling node, if required. */
						if (release_to_src)
							{
							ams_atm_release_message_send (&tr_info, conn_handle_ptr [call_dsptr->to_src_port], 
									call_dsptr->call_ref, call_dsptr->to_src_retry_count, call_dsptr->to_src_port, 
									AMSC_ATM_REL_CAUSE_NO_ROUTE);
							}
				
						/* Send a 'release' message towards the called node, if required. */
						if (release_to_dest)
							{
							ams_atm_release_message_send (&tr_info, conn_handle_ptr [call_dsptr->to_dest_port], 
									call_dsptr->call_ref, call_dsptr->to_dest_retry_count, 
								   	call_dsptr->to_dest_port, AMSC_ATM_REL_CAUSE_TIMER_EXP);
							}
						}
					else if (AAL_INTRPT)
				   		{
						/* On receiving an AAL interrupt from SSCOP, a NORMAL release 		*/
						/* message needs to be sent out. SSCOP sends this interrupt if it	*/
						/* has lost connectivity to adjacent neighbor due to link or node 	*/
						/* failure.															*/
						
						/* Send a 'release' message towards the calling node, if required. 	*/
						if (release_to_src)
							{
							ams_atm_release_message_send (&tr_info, conn_handle_ptr [call_dsptr->to_src_port], 
									call_dsptr->call_ref, call_dsptr->to_src_retry_count, call_dsptr->to_src_port, 
									AMSC_ATM_REL_CAUSE_NORMAL);
							}
				
						/* Send a 'release' message towards the called node, if required. */
						if (release_to_dest)
							{
							ams_atm_release_message_send (&tr_info, conn_handle_ptr [call_dsptr->to_dest_port], 
									call_dsptr->call_ref, call_dsptr->to_dest_retry_count, 
								   	call_dsptr->to_dest_port, AMSC_ATM_REL_CAUSE_NORMAL);
							}
						}		
					else
						{
						/* This is a not mal release. Forward the release message with the	*/
						/* appropriate cause values											*/
						
						/* Send a 'release' message towards the calling node, if required. */
						if (release_to_src)
							{
							ams_atm_release_message_send (&tr_info, conn_handle_ptr [call_dsptr->to_src_port], 
									call_dsptr->call_ref, call_dsptr->to_src_retry_count, call_dsptr->to_src_port, 
									cause_value);
							}
				
						/* Send a 'release' message towards the called node, if required. */
						if (release_to_dest)
							{
							ams_atm_release_message_send (&tr_info, conn_handle_ptr [call_dsptr->to_dest_port], 
									call_dsptr->call_ref, call_dsptr->to_dest_retry_count, 
								   	call_dsptr->to_dest_port, cause_value);
							}
						}
						
					/* Start the T308 timer and increment the counter. */
					T308_evhandle = ams_atm_timer_schedule (&tr_info, AMSC_ATM_TIMER_T308);
					T308_count++;
					}
				
				
				/* Set the call status. */
				call_dsptr->status =  AMSC_ATM_CALL_STATUS_REL_INDICATION;
				}
				FSM_PROFILE_SECTION_OUT (state9_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (19,"ams_atm_call_net_v3")


			/** state (Release Indication (12)) exit executives **/
			FSM_STATE_EXIT_UNFORCED (9, "Release Indication (12)", "ams_atm_call_net_v3 [Release Indication (12) exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_net_v3 [Release Indication (12) exit execs]", state9_exit_exec)
				{
				/* This state expects one of several events to occur: 	*/
				/* 1. T308 timer expiration.							*/
				/* 2. Release message.									*/
				/* 3. Release complete message.							*/
				
				/* Determine what caused the process to wake up. */
				intrpt_type = op_intrpt_type ();
				
				/* If the event is a timer expiration, handle the timer. */
				if (ATM_TIMER)
					{
					/* Verify that this is the T308 timer. */
					intrpt_code = op_intrpt_code ();
					if (intrpt_code != AMSC_ATM_TIMER_T308)
						ams_atm_protocol_violation ("Timer other than T308 expired.");
				
					/* As the timer has expired the release	*/
					/* messages for which release complete 	*/
					/* has not yet been received has to be 	*/
					/* resent.								*/
					send_or_resend_release = OPC_TRUE;
					}
				else if (AAL_INTRPT)
					{
					/* If an AAL interrupt occurs when this FSM is in the exit	*/
					/* executives of release indication (typically after SSCOP  */
					/* goes into IDLE state), ignore it.						*/
					release_to_src  = OPC_FALSE;
					release_to_dest = OPC_FALSE;
					}
				else
					{
					/* This must be a stream interrupt.  Obtain the	*/
					/* signal packet and the message type.	There	*/
					/* is no need to resend teh release messages if */
					/* we enter the enter execs of this state to 	*/
					/* wait for thepending release complete messages*/
					send_or_resend_release = OPC_FALSE;
				
					/* Obtain the signalling packet pointer. */
					atm_signal_pkptr = (Packet*) op_pro_argmem_access ();
					if (atm_signal_pkptr == OPC_NIL)
						ams_atm_cnet_error ("Unable to get signal packet from argument memory.", OPC_NIL, OPC_NIL);
				
					/* Obtain the pertinent information stored	*/
					/* within the signalling packet.			*/
					if (op_pk_nfd_get (atm_signal_pkptr, "call reference", &call_ref) == OPC_COMPCODE_FAILURE ||
						op_pk_nfd_get (atm_signal_pkptr, "call retry count", &call_retry_count) == OPC_COMPCODE_FAILURE ||
						op_pk_nfd_get (atm_signal_pkptr, "message type", &message_type) == OPC_COMPCODE_FAILURE)
						{
						ams_atm_cnet_error ("Unable to get information from signal packet.", OPC_NIL, OPC_NIL);
						}
				
					/* Verify that the call reference value is valid. */
					if (call_ref != call_dsptr->call_ref)
						ams_atm_protocol_violation ("Call reference value in message is not valid.");
				
					/* If the message is a Release message of any kind	*/
					/* attempt to read the "cause" field, otherwise		*/
					/* just drop the packet as the process is now 		*/
					/* waiting to release the call and hence will  not	*/
					/* entertain any other signaling messages.			*/
					if (ATM_REL_ANY)
						{
						if (op_pk_nfd_get (atm_signal_pkptr, "cause", &cause_value) == OPC_COMPCODE_FAILURE)
							{
							ams_atm_cnet_error ("Unable to get information from signal packet.", OPC_NIL, OPC_NIL);
							}
				
						/* Determine which input port the cell arrived on,	*/
						/* so that it may be determined which direction the	*/
						/* message came from.								*/
						/* The port value is stored in the last field of 	*/
						/* signalling packet.								*/
						if (op_pk_fd_get (atm_signal_pkptr, op_pk_fd_max_index (atm_signal_pkptr), &port_value) == OPC_COMPCODE_FAILURE)
							ams_atm_cnet_error ("Unable to get port value from signal packet.", OPC_NIL, OPC_NIL);
				
						if (port_value == call_dsptr->to_src_port)
							from_source_direction = OPC_TRUE;
						else from_source_direction = OPC_FALSE;
				
						/* Destroy the original signalling packet. */
						op_pk_destroy (atm_signal_pkptr);
				    	
						/* If the message type indicates a 'release complete'	*/
						/* message, then determine which direction the message	*/
						/* came from and eliminate it.							*/
						if (ATM_RELEASE_CMPL)
							{
							if (LTRACE_ACTIVE)
								{
								sprintf (disp_string, "RELEASE COMPLETE message from network for call with reference # = %d/%d.", 
									call_ref, call_retry_count);
								op_prg_odb_print_major (pid_string, "Received CELL from ATM Translation module.", 
									disp_string, OPC_NIL);
								}
				
							if (from_source_direction)
								{
								if (call_dsptr->conn_type == AtmC_Conn_Type_SPVP)
									{
									ams_atm_vp_free (atm_state_ptr, call_dsptr->to_src_port, call_dsptr->to_src_vpi);
									
									/* Decrement the call count on this port	*/
									ams_atm_port_call_count_decrement (atm_state_ptr, call_dsptr->to_src_port);
									}
								else
									{
									/* Decrement the call count if this is not a VC setup	*/
									/* within the PVP										*/
									if (!((call_dsptr->to_src_vpi > AMSC_ATM_DEFAULT_VPI) && (call_dsptr->conn_type == AtmC_Conn_Type_SVC)))
										{
										/* Decrement if the call is valid	*/
										if (ams_atm_vp_vc_call_ref (atm_state_ptr, call_dsptr->to_src_port, 
											call_dsptr->to_src_vpi, call_dsptr->to_src_vci) != AMSC_ATM_CALL_REF_NONE)
											ams_atm_port_call_count_decrement (atm_state_ptr, call_dsptr->to_src_port);
										}
									
									/* Free the VP/VC for future use. */
									ams_atm_vp_vc_call_ref_free (atm_state_ptr, call_dsptr->to_src_port, 
										call_dsptr->to_src_vpi, call_dsptr->to_src_vci, call_dsptr->call_ref);
									}
					
								release_to_src = OPC_FALSE;
								}
							else 
								{
								if (call_dsptr->conn_type == AtmC_Conn_Type_SPVP)
									{
									ams_atm_vp_free (atm_state_ptr, call_dsptr->to_dest_port, call_dsptr->to_dest_vpi);
									
									/* Decrement the number of calls on this node	*/
									ams_atm_node_call_count_decrement (atm_state_ptr);
									
									/* Decrement the  number of calls on this port	*/
									ams_atm_port_call_count_decrement (atm_state_ptr, call_dsptr->to_dest_port);
									}
								else
									{
									/* Decrement the number of calls if this is not a VC 	*/
									/* setup within the PVP									*/
									if (!((call_dsptr->to_dest_vpi > AMSC_ATM_DEFAULT_VPI) && (call_dsptr->conn_type == AtmC_Conn_Type_SVC)))
										{
										/* Decrement if the number of calls if the call is valid	*/
										if (ams_atm_vp_vc_call_ref (atm_state_ptr, call_dsptr->to_dest_port, 
											call_dsptr->to_dest_vpi, call_dsptr->to_dest_vci) != AMSC_ATM_CALL_REF_NONE)
											{
											/* Decrement the number of calls on this node	*/
											ams_atm_node_call_count_decrement (atm_state_ptr);
											
											/* Decrement the  number of calls on this port	*/
											ams_atm_port_call_count_decrement (atm_state_ptr, call_dsptr->to_dest_port);
											}
										}
									
									/* Free the VP/VC for future use. */
									ams_atm_vp_vc_call_ref_free (atm_state_ptr, call_dsptr->to_dest_port, 
										call_dsptr->to_dest_vpi, call_dsptr->to_dest_vci, call_dsptr->call_ref);
									}
							
								release_to_dest = OPC_FALSE;
								}
							}
				
						/* If the message type indicates a 'release' message,	*/
						/* then determine which direction the message came from	*/
						/* and determine if this constitutes a "clear 			*/
						/* collision" which dictates going to the the NULL 		*/
						/* state.												*/
						else if (ATM_RELEASE)
							{
							if (LTRACE_ACTIVE)
								{
								sprintf (disp_string, "RELEASE message from network for call with reference # = %d/%d.", 
									call_ref, call_retry_count);
								op_prg_odb_print_major (pid_string, "Received CELL from ATM Translation module.", 
									disp_string, OPC_NIL);
								}
					
							if (from_source_direction)
								{
							    if (release_to_src)
									{
									/* This is a "clear collision". */
									release_to_src = OPC_FALSE;
									}
								else
									{
									if (call_dsptr->conn_type == AtmC_Conn_Type_SPVP)
										{
										ams_atm_vp_free (atm_state_ptr, call_dsptr->to_src_port, call_dsptr->to_src_vpi);
										
										/* Decrement the call count on this port	*/
										ams_atm_port_call_count_decrement (atm_state_ptr, call_dsptr->to_src_port);
										}
									else
										{
										/* Decrement the call count if this is not a VC setup	*/
										/* within the PVP										*/
										if (!((call_dsptr->to_src_vpi > AMSC_ATM_DEFAULT_VPI) && (call_dsptr->conn_type == AtmC_Conn_Type_SVC)))
											{
											/* Decrement if the call is valid	*/
											if (ams_atm_vp_vc_call_ref (atm_state_ptr, call_dsptr->to_src_port, 
												call_dsptr->to_src_vpi, call_dsptr->to_src_vci) != AMSC_ATM_CALL_REF_NONE)
												ams_atm_port_call_count_decrement (atm_state_ptr, call_dsptr->to_src_port);
											}
										
										/* This is not a "clear collision". Send a 	*/
										/* reply 'release complete' message.		*/
										/* Free the VP/VC for future use. 			*/
										ams_atm_vp_vc_call_ref_free (atm_state_ptr, call_dsptr->to_src_port, 
											call_dsptr->to_src_vpi, call_dsptr->to_src_vci, call_dsptr->call_ref);
										}
									
										INSTALL_TRACE (tr_info);
										ams_atm_release_complete_message_send (&tr_info, 
											conn_handle_ptr [call_dsptr->to_src_port], call_dsptr->call_ref, 
											call_dsptr->to_src_retry_count, call_dsptr->to_src_port, cause_value, crankback_ie);
									}
								}
							else
								{
							    if (release_to_dest)
									{
									/* This is a "clear collision". */
									release_to_dest = OPC_FALSE;
									}
								else
									{
									if (call_dsptr->conn_type == AtmC_Conn_Type_SPVP)
										{
										ams_atm_vp_free (atm_state_ptr, call_dsptr->to_dest_port, call_dsptr->to_dest_vpi);
										
										/* Decrement the number of calls on this node	*/
										ams_atm_node_call_count_decrement (atm_state_ptr);
										
										/* Decrement the number of calls on this port	*/
										ams_atm_port_call_count_decrement (atm_state_ptr, call_dsptr->to_dest_port);
										}
									else
										{
										/* Decrement the number of calls if this is not a VC 	*/
										/* setup within the PVP									*/
										if (!((call_dsptr->to_dest_vpi > AMSC_ATM_DEFAULT_VPI) && (call_dsptr->conn_type == AtmC_Conn_Type_SVC)))
											{
											/* Decrement the number of calls if the call is valid	*/
											if (ams_atm_vp_vc_call_ref (atm_state_ptr, call_dsptr->to_dest_port, 
												call_dsptr->to_dest_vpi, call_dsptr->to_dest_vci) != AMSC_ATM_CALL_REF_NONE)
												{
												/* Decrement the number of calls on this node	*/
												ams_atm_node_call_count_decrement (atm_state_ptr);
												
												/* Decrement the number of calls on this port	*/
												ams_atm_port_call_count_decrement (atm_state_ptr, call_dsptr->to_dest_port);
												}
											}
										
										/* This is not a "clear collision". Send a 	*/
										/* reply 'release complete' message.		*/
										/* Free the VP/VC for future use. 			*/
										ams_atm_vp_vc_call_ref_free (atm_state_ptr, call_dsptr->to_dest_port, 
											call_dsptr->to_dest_vpi, call_dsptr->to_dest_vci, call_dsptr->call_ref);
										}
				        	
									INSTALL_TRACE (tr_info);
									ams_atm_release_complete_message_send (&tr_info, 
										conn_handle_ptr [call_dsptr->to_dest_port], call_dsptr->call_ref, 
										call_dsptr->to_dest_retry_count, call_dsptr->to_dest_port, cause_value, crankback_ie);
									}
								}
							}
						}
					else
						{
						/* This message is not response to the release request	*/
						/* Simply drop the packet.								*/
						op_pk_destroy (atm_signal_pkptr);
						}
				
					/* Cancel the T308 timer, if the release request is done. */
					if (RELREQ_DONE)
						{
						INSTALL_TRACE (tr_info);
						ams_atm_timer_cancel (&tr_info, AMSC_ATM_TIMER_T308, T308_evhandle);
						}
					}
				}
				FSM_PROFILE_SECTION_OUT (state9_exit_exec)


			/** state (Release Indication (12)) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_atm_call_net_v3 [Release Indication (12) trans conditions]", state9_trans_conds)
			FSM_INIT_COND (T308_SECOND_EXP || RELREQ_DONE)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("Release Indication (12)")
			FSM_PROFILE_SECTION_OUT (state9_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 5, state5_enter_exec, ;, "T308_SECOND_EXP || RELREQ_DONE", "", "Release Indication (12)", "NULL", "Release Indication (12)", "ams_atm_call_net_v3 [Release Indication (12) -> NULL : T308_SECOND_EXP || RELREQ_DONE / ]")
				FSM_CASE_TRANSIT (1, 9, state9_enter_exec, ;, "default", "", "Release Indication (12)", "Release Indication (12)", "tr_88", "ams_atm_call_net_v3 [Release Indication (12) -> Release Indication (12) : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (No Fwd Call) enter executives **/
			FSM_STATE_ENTER_UNFORCED (10, "No Fwd Call", state10_enter_exec, "ams_atm_call_net_v3 [No Fwd Call enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_net_v3 [No Fwd Call enter execs]", state10_enter_exec)
				{
				/* It has already been attempted to route this call	*/
				/* through this node, so destroy the signalling		*/
				/* packet and destroy this process.					*/
				
				/* Destroy the signalling packet.					*/
				op_pk_destroy (atm_signal_pkptr);
				
				/* Destroy this process.							*/
				if (op_pro_destroy (op_pro_self ()) == OPC_COMPCODE_FAILURE)
					ams_atm_cnet_error ("Unable to terminate process.", OPC_NIL, OPC_NIL);
				}
				FSM_PROFILE_SECTION_OUT (state10_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (21,"ams_atm_call_net_v3")


			/** state (No Fwd Call) exit executives **/
			FSM_STATE_EXIT_UNFORCED (10, "No Fwd Call", "ams_atm_call_net_v3 [No Fwd Call exit execs]")


			/** state (No Fwd Call) transition processing **/
			FSM_TRANSIT_MISSING ("No Fwd Call")
				/*---------------------------------------------------------*/



			/** state (call clear) enter executives **/
			FSM_STATE_ENTER_FORCED (11, "call clear", state11_enter_exec, "ams_atm_call_net_v3 [call clear enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_net_v3 [call clear enter execs]", state11_enter_exec)
				{
				/* Obtain the cause for the 'release' or 	*/
				/* 'release complete' message.				*/
				if (op_pk_nfd_get (atm_signal_pkptr, "cause", &cause_value) == OPC_COMPCODE_FAILURE)
					ams_atm_cnet_error ("Unable to get 'cause' value from signal packet.", OPC_NIL, OPC_NIL);
				
				if (op_pk_nfd_get (atm_signal_pkptr, "call retry count", &call_retry_count) == OPC_COMPCODE_FAILURE)
					ams_atm_cnet_error ("Unable to get 'call retry count' value from signal packet.", OPC_NIL, OPC_NIL);
				
				/* Crankback IE should be included with a release complete message */
				if (ATM_RELEASE_CMPL && op_pk_nfd_is_set(atm_signal_pkptr, "crankback IE"))
					{
					if (op_pk_nfd_get (atm_signal_pkptr, "crankback IE", &crankback_ie) == OPC_COMPCODE_FAILURE)
						ams_atm_cnet_error ("Unable to get 'crankback IE' value from signal packet.", OPC_NIL, OPC_NIL);
					}
				
				/* Determine which input port the cell arrived on,	*/
				/* so that it may be determined which way to send	*/
				/* the next  message.								*/
				/* The port value is stored in the last field of 	*/
				/* signalling packet.								*/
				if (op_pk_fd_get (atm_signal_pkptr, op_pk_fd_max_index (atm_signal_pkptr), 
								  &port_value) == OPC_COMPCODE_FAILURE)
					
					ams_atm_cnet_error ("Unable to get port value from signal packet.", OPC_NIL, OPC_NIL);
				
				if (port_value == call_dsptr->to_src_port)
					{
					from_source_direction = OPC_TRUE;
					rev_dir_flag = OPC_TRUE;
					}
				else
					{
					from_source_direction = OPC_FALSE;
					rev_dir_flag = OPC_FALSE;
					}
				
				/* Destroy the original packet.					*/
				op_pk_destroy (atm_signal_pkptr);
				
				/* If the message was a 'release' message, then	*/
				/* display information as required and send a	*/
				/* 'release complete' message in reply.			*/
				if (ATM_RELEASE)
					{
					if (LTRACE_ACTIVE)
						{
						sprintf (disp_string, "RELEASE message from network for call with reference # = %d/%d.", 
								 call_ref, call_retry_count);
						
						op_prg_odb_print_major (pid_string, "Received CELL from ATM Translation module.", 
												disp_string, OPC_NIL);
						}
				
					INSTALL_TRACE (tr_info);
				
					if (cause_value == AMSC_ATM_REL_CAUSE_VPI_VCI_UNACC)
						{
						/* This is an error condition. The source cannot refuse */
						/* the VPI/VCI values set in the call proceeding.		*/
						/* If the source had not set any VPI/VC in its SETUP    */
						/* message, it has to accept the assigned VPI/VCI values*/
						sprintf (disp_string, "Error in VPI/VCI assignment for call ref # %d", call_dsptr->call_ref);
						
						ams_atm_cnet_error (disp_string, "RELEASE message from source with unacceptable VPI/VCI", OPC_NIL);
						}
					else
						{
						/* The cause has to be a normal release as the suceeding*/
						/* node would send a relese complete for any other cause*/
						if (from_source_direction)
							{
							if (call_dsptr->conn_type == AtmC_Conn_Type_SPVP)
								{
								/* This is a PVP setup message. Free the VP on 	*/
								/* the source port 								*/
								ams_atm_vp_free (atm_state_ptr, call_dsptr->to_src_port, call_dsptr->to_src_vpi);
								
								/* Decrement the call count on this port	*/
								ams_atm_port_call_count_decrement (atm_state_ptr, call_dsptr->to_src_port);
								}
							else
								{
								/* Decrement the call count if this is not a VC setup	*/
								/* within the PVP										*/
								if (!((call_dsptr->to_src_vpi > AMSC_ATM_DEFAULT_VPI) && (call_dsptr->conn_type == AtmC_Conn_Type_SVC)))
									{
									/* Decrement if the call is valid	*/
									if (ams_atm_vp_vc_call_ref (atm_state_ptr, call_dsptr->to_src_port, 
										call_dsptr->to_src_vpi, call_dsptr->to_src_vci) != AMSC_ATM_CALL_REF_NONE)
										ams_atm_port_call_count_decrement (atm_state_ptr, call_dsptr->to_src_port);
									}
								
								/* Free the VP/VC for future use. */
								ams_atm_vp_vc_call_ref_free (atm_state_ptr, call_dsptr->to_src_port, 
															 call_dsptr->to_src_vpi, call_dsptr->to_src_vci, 
															 call_dsptr->call_ref);
								}
							
							/* Send the message towards the calling node.				*/
							ams_atm_release_complete_message_send (&tr_info, conn_handle_ptr [call_dsptr->to_src_port], 
																	call_dsptr->call_ref, call_dsptr->to_src_retry_count, 
																	call_dsptr->to_src_port, cause_value, crankback_ie);
							}
						else
							{
							if (call_dsptr->conn_type == AtmC_Conn_Type_SPVP)
								{
								/* This is a PVP setup message. Free the VP on 	*/
								/* the destination port 						*/
								ams_atm_vp_free (atm_state_ptr, call_dsptr->to_dest_port, call_dsptr->to_dest_vpi);
								
								/* Decrement the number of calls on this node	*/
								ams_atm_node_call_count_decrement (atm_state_ptr);
								
								/* Decrement the number of calls on this port	*/
								ams_atm_port_call_count_decrement (atm_state_ptr, call_dsptr->to_dest_port);
								}
							else
								{
								/* Decrement the number of calls if this is not a VC 	*/
								/* setup within the PVP									*/
								if (!((call_dsptr->to_dest_vpi > AMSC_ATM_DEFAULT_VPI) && (call_dsptr->conn_type == AtmC_Conn_Type_SVC)))
									{
									/* Decrement if the call count if the call is valid	*/
									if (ams_atm_vp_vc_call_ref (atm_state_ptr, call_dsptr->to_dest_port, 
										call_dsptr->to_dest_vpi, call_dsptr->to_dest_vci) != AMSC_ATM_CALL_REF_NONE)
										{
										/* Decrement the number of calls on this node	*/
										ams_atm_node_call_count_decrement (atm_state_ptr);
										
										/* Decrement the number of calls on this port	*/
										ams_atm_port_call_count_decrement (atm_state_ptr, call_dsptr->to_dest_port);
										}
									}
								
								/* Free the VP/VC for future use. */
								ams_atm_vp_vc_call_ref_free (atm_state_ptr, call_dsptr->to_dest_port, 
															 call_dsptr->to_dest_vpi, call_dsptr->to_dest_vci, 
															 call_dsptr->call_ref);
								}
				
							/* Send the message towards the called node.	*/
							ams_atm_release_complete_message_send (&tr_info, conn_handle_ptr [call_dsptr->to_dest_port], 
																	call_dsptr->call_ref, call_dsptr->to_dest_retry_count, 
																	call_dsptr->to_dest_port, cause_value, crankback_ie);
				      		}
						}
					}
				
				if (RTE_PROTOCOL_IS_PNNI)
					{
					/* Interrupt the pnni module indicating change in bandwidth allocation	*/ 
					ams_atm_call_net_pnni_module_intrpt (call_dsptr->to_dest_port, call_dsptr->qos_desc.the_class);
					}
				
				/* If the message was 'release complete', display info	*/
				/* if required, but send no response.					*/
				if (ATM_RELEASE_CMPL)
					{
					if (LTRACE_ACTIVE)
						{
						sprintf (disp_string, "RELEASE COMPLETE message from network for call with reference # = %d.", 
								 call_ref);
						
						op_prg_odb_print_major (pid_string, "Received CELL from ATM Translation module.", 
												disp_string, OPC_NIL);
						}
						
					if (cause_value == AMSC_ATM_REL_CAUSE_VPI_VCI_UNACC)
						{
						/* This is an error condition. The source cannot refuse */
						/* the VPI/VCI values set in the call proceeding.		*/
						/* If the source had not set any VPI/VC in its SETUP    */
						/* message, it has to accept the assigned VPI/VCI values*/
						sprintf (disp_string, "error in VPI/VCI assignment for call ref # %d", call_dsptr->call_ref);
						
						ams_atm_cnet_error (disp_string,"RELEASE message from source with unacceptable VPI/VCI", OPC_NIL);
						}
					}
				
				/* Note: Rerouting is done when the routing protocol*/
				/* is set to DISTANCE VECTOR or the PNNI Crankback 	*/
				/* cause calls for crankback alternate routing		*/
				if (crankback_ie != OPC_NIL)
					{
					if (PNNI_CRANKBACK)
						{
						if (LTRACE_CRANKBACK)
							{
							strcpy (crankback_msg, "Crankback IE received. ");
							pnni_sig_crankback_ie_ltrace_print (crankback_ie, crankback_msg);
							}
						
						/* Print a log message indicating that a call was cranked back */
						pnni_rte_crankback_received_log_write (call_ref, crankback_ie->cause);
						
						/* Reset variables	*/
						if (copy_dtl_ptr != OPC_NIL)
							pnni_sig_dtl_copy (&dtl_stack_ptr, copy_dtl_ptr);
				
						/* Set information in the crankback IE	*/
						crankback_ie->blocked_transit_ptr->vpi = call_dsptr->to_dest_vpi;
						crankback_ie->blocked_transit_ptr->vci = call_dsptr->to_dest_vci;
						
						/* Set port info if this is the first link cranked back on. 		*/
						/* Similar for recording the preceeding node of a Blocked Node type	*/
						if (crankback_ie->blocked_transit_ptr->port_id == OPC_INT_UNDEF)
							crankback_ie->blocked_transit_ptr->port_id = call_dsptr->to_dest_port;
						if (crankback_ie->blocked_transit_ptr->pre_node_id_str == OPC_NIL)
							crankback_ie->blocked_transit_ptr->pre_node_id_str = atm_node_id_string_get (atm_node_id_ptr);
						
						pnni_reroute = ams_atm_call_net_crankback_handle ();
						crankback_attempts++;
						}
					}
				
				if (REROUTE_FAILURE || REROUTE_CRANKBACK)
					{
					/* Rerouting must be done; but first free the 	*/
					/* previous VC towards the destination. 		*/
					/* Free the VP/VC for future use. 				*/
					/* Befeore freeing always check if the VPI or   */
					/* VCI values are UNSET							*/
					if (call_dsptr->to_dest_vpi != AMSC_ATM_VPI_UNSET)
						{
						/* Decrement the number of calls if this is not a VC 	*/
						/* setup within the PVP									*/
						if (!((call_dsptr->to_dest_vpi > AMSC_ATM_DEFAULT_VPI) && (call_dsptr->conn_type == AtmC_Conn_Type_SVC)))
							{
							/* Decrement if the number of calls if the call is valid	*/
							if (ams_atm_vp_vc_call_ref (atm_state_ptr, call_dsptr->to_dest_port, 
								call_dsptr->to_dest_vpi, call_dsptr->to_dest_vci) != AMSC_ATM_CALL_REF_NONE)
								{
								/* Decrement the number of calls on this node	*/
								ams_atm_node_call_count_decrement (atm_state_ptr);
								
								/* Decrement the number of calls on this port	*/
								ams_atm_port_call_count_decrement (atm_state_ptr, call_dsptr->to_dest_port);
								}
							}
						
						ams_atm_vp_vc_call_ref_free (atm_state_ptr, call_dsptr->to_dest_port, 
									call_dsptr->to_dest_vpi, call_dsptr->to_dest_vci, call_dsptr->call_ref);
						}
				    	
					/* Reset the call field values.					*/
					call_dsptr->to_dest_port = AMSC_ATM_PORT_UNSET;
					call_dsptr->to_dest_vpi  = AMSC_ATM_VPI_UNSET;
					call_dsptr->to_dest_vci  = AMSC_ATM_VCI_UNSET;
					
					/* Reset variables	*/
					route_list_ptr = ams_atm_route_info_list_copy (copy_route_lptr);
					record_route_lptr = ams_atm_route_info_list_copy (copy_record_rte_ptr);
				
					/* Increment the retry count in call description */
				    /* data structure.                               */
				    call_dsptr->to_dest_retry_count++;
					
					if (cause_value == AMSC_ATM_REL_CAUSE_FAILURE)
						reroute_on_failure = OPC_TRUE;
					else
						reroute_on_crankback = OPC_TRUE;
					}
				else
					{
					if ((RTE_PROTOCOL_IS_PNNI) && (crankback_ie != OPC_NIL))
						{
						/* This node does not reroute the crankback, but record the */
						/* preceeding node and outgoing port for the first link		*/
						/* cranked back on if it is a Blocked Node type				*/
						if ((crankback_ie->blocked_transit_type == PnniC_Blocked_Node) && 
								(crankback_ie->blocked_transit_ptr->port_id == OPC_INT_UNDEF))
							{
							crankback_ie->blocked_transit_ptr->port_id = call_dsptr->to_dest_port;
							crankback_ie->blocked_transit_ptr->pre_node_id_str = atm_node_id_string_get (atm_node_id_ptr);
							}
						}
					}
				}
				FSM_PROFILE_SECTION_OUT (state11_enter_exec)

			/** state (call clear) exit executives **/
			FSM_STATE_EXIT_FORCED (11, "call clear", "ams_atm_call_net_v3 [call clear exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_net_v3 [call clear exit execs]", state11_exit_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state11_exit_exec)


			/** state (call clear) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_atm_call_net_v3 [call clear trans conditions]", state11_trans_conds)
			FSM_INIT_COND (REROUTE_FAILURE)
			FSM_TEST_COND (REROUTE_CRANKBACK)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("call clear")
			FSM_PROFILE_SECTION_OUT (state11_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 13, state13_enter_exec, ;, "REROUTE_FAILURE", "", "call clear", "retry_on_failure", "tr_165", "ams_atm_call_net_v3 [call clear -> retry_on_failure : REROUTE_FAILURE / ]")
				FSM_CASE_TRANSIT (1, 2, state2_enter_exec, ;, "REROUTE_CRANKBACK", "", "call clear", "Outgoing Call Proceeding (3)", "tr_167", "ams_atm_call_net_v3 [call clear -> Outgoing Call Proceeding (3) : REROUTE_CRANKBACK / ]")
				FSM_CASE_TRANSIT (2, 4, state4_enter_exec, ;, "default", "", "call clear", "call clear cont", "tr_98", "ams_atm_call_net_v3 [call clear -> call clear cont : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (release_cmpl) enter executives **/
			FSM_STATE_ENTER_UNFORCED (12, "release_cmpl", state12_enter_exec, "ams_atm_call_net_v3 [release_cmpl enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_net_v3 [release_cmpl enter execs]", state12_enter_exec)
				{
				/* Send a RELEASE COMPLETE message to the source if	*/
				/* the call cannot be set up. This could be due to	*/
				/* an unavailable VPI/VCI in the reverse direction 	*/
				/* or if no known route to the destination exists	*/
				
				/* Update the call ref temporary variable so that	*/
				/* it holds a valid value.	If no VC was available	*/
				/* to begin with, then a call descriptor would not  */
				/* have been set up and call_dsptr will be NIL. In  */
				/* this case the value of call ref will hold the    */
				/* valid value received from the SETUP message.		*/
				if (VC_AVAIL)
					{
					call_ref = call_dsptr->call_ref;
					call_retry_count = call_dsptr->to_src_retry_count;
					}
				
				/* Display the cause of the 'release complete'		*/
				/* message if tracing is active.					*/
				if (LTRACE_ACTIVE)
					{
					sprintf (disp_string, "Unable to accept call with reference # = %d/%d.", call_ref, call_retry_count);
					op_prg_odb_print_major (pid_string, disp_string, OPC_NIL);
					ams_atm_release_cause_to_string (cause_value, disp_string);
					op_prg_odb_print_minor (disp_string, OPC_NIL);
					}
				
				if (call_dsptr != OPC_NIL)
					if (CALLING_SWITCH && (cause_value != AMSC_ATM_REL_CAUSE_FAILURE))
						ams_atm_call_failure_release_cause_update (call_ref, cause_value);
				
				/* Send the message towards the calling node.		*/
				INSTALL_TRACE (tr_info);
				
				/* Verify if a call descriptor exists for this call	*/ 
				call_desc_ptr = ams_atm_call_access (atm_state_ptr->call_mapping, call_ref);
				
				/* We need to handle the following two cases:		*/
				/* 1. When VPI/VCI is available in the				*/
				/*	  direction from which the SETUP was received	*/
				/* 2. When there is no route available to forward	*/
				/*    the incoming call to the destination.			*/
				/* This may be due to unavailability of bandwidth	*/
				/* or timer T303 expiration. In either cases, we	*/
				/* need to send REL_CMPL to the source node.		*/
				if (call_desc_ptr != OPC_NIL)
					{
					/* Display a log message indicating that the call could not be completed */
					dest_mod_id = ams_atm_call_net_obtain_module_objid (call_dsptr->dest_atm_addr);
					ams_atm_cannot_route_call_log_write (call_dsptr->dest_atm_addr, call_dsptr->qos_desc.the_class, 
							my_id, dest_mod_id, call_dsptr->traf_contract_ptr->connection_name);
					
				  	/* Send the release complete message.			*/
					if (cause_value == AMSC_ATM_REL_CAUSE_PREF_ROUTE_FAILURE)
						{
						ams_atm_release_complete_message_send (&tr_info, conn_handle_ptr [call_dsptr->to_src_port], 
						call_ref, call_dsptr->to_src_retry_count, call_dsptr->to_src_port, cause_value, OPC_NIL);
						}
					else
						{
						ams_atm_release_complete_message_send (&tr_info, conn_handle_ptr [call_dsptr->to_src_port], 
						call_ref, call_dsptr->to_src_retry_count, call_dsptr->to_src_port, cause_value, crankback_ie);
						}
				
					/* Free any allocated VPI/VCI for future use	*/
					/* In the source direction 						*/
					if ((call_dsptr->to_src_vpi != AMSC_ATM_VPI_UNSET) && (call_dsptr->to_src_vci != AMSC_ATM_VCI_UNSET))
						{
						/* Decrement the call count if this is not a VC setup	*/
						/* within the PVP										*/
						if (!((call_dsptr->to_src_vpi > AMSC_ATM_DEFAULT_VPI) && (call_dsptr->conn_type == AtmC_Conn_Type_SVC)))
							{
							/* Decrement if the call is valid	*/
							if (ams_atm_vp_vc_call_ref (atm_state_ptr, call_dsptr->to_src_port, 
								call_dsptr->to_src_vpi, call_dsptr->to_src_vci) != AMSC_ATM_CALL_REF_NONE)
								ams_atm_port_call_count_decrement (atm_state_ptr, call_dsptr->to_src_port);
							}
						
						ams_atm_vp_vc_call_ref_free (atm_state_ptr, call_dsptr->to_src_port, 
							call_dsptr->to_src_vpi, call_dsptr->to_src_vci, call_dsptr->call_ref);
						}
					
					if (VP_SETUP)
						{
						ams_atm_vp_free (atm_state_ptr, call_dsptr->to_src_port, call_dsptr->to_src_vpi);
						
						/* Decrement the call count on this port	*/
						ams_atm_port_call_count_decrement (atm_state_ptr, call_dsptr->to_src_port);
						}
				
					if ((call_dsptr->to_dest_port != AMSC_ATM_PORT_UNSET &&
				        call_dsptr->to_dest_vpi  != AMSC_ATM_VPI_UNSET  &&
				        call_dsptr->to_dest_vci  != AMSC_ATM_VCI_UNSET) ||
						(call_dsptr->to_dest_port != AMSC_ATM_PORT_UNSET &&
						call_dsptr->conn_type == AtmC_Conn_Type_SPVP))
				        {
				        /* Send the release complete message.           */
				        /* Making sure that the dest does not retry the */
				        /* the connection. set the cause value to       */
				        /* NORMAL.                                      */
				        crankback_ie = OPC_NIL;
				        ams_atm_release_complete_message_send (&tr_info, conn_handle_ptr [call_dsptr->to_dest_port], call_ref, 
				        	call_dsptr->to_dest_retry_count, call_dsptr->to_dest_port, AMSC_ATM_REL_CAUSE_NORMAL, crankback_ie);
				        }
					
					/* Free any allocated VPI/VCI for fututre use	*/
					/* In the dest direction 						*/
					if ((call_dsptr->to_dest_vpi != AMSC_ATM_VPI_UNSET) && (call_dsptr->to_dest_vci != AMSC_ATM_VCI_UNSET))
						{
						/* Decrement the number of calls if this is not a VC 	*/
						/* setup within the PVP									*/
						if (!((call_dsptr->to_dest_vpi > AMSC_ATM_DEFAULT_VPI) && (call_dsptr->conn_type == AtmC_Conn_Type_SVC)))
							{
							/* Decrement the number of calls if the call is valid	*/
							if (ams_atm_vp_vc_call_ref (atm_state_ptr, call_dsptr->to_dest_port, 
								call_dsptr->to_dest_vpi, call_dsptr->to_dest_vci) != AMSC_ATM_CALL_REF_NONE)
								{
								/* Decrement the number of calls on this node	*/
								ams_atm_node_call_count_decrement (atm_state_ptr);
								
								/* Decrement the number of calls on this port	*/
								ams_atm_port_call_count_decrement (atm_state_ptr, call_dsptr->to_dest_port);
								}
							}
						
						ams_atm_vp_vc_call_ref_free (atm_state_ptr, call_dsptr->to_dest_port, 
							call_dsptr->to_dest_vpi, call_dsptr->to_dest_vci, call_dsptr->call_ref);
						}
					
					if ((call_dsptr->conn_type == AtmC_Conn_Type_SPVP) && (call_dsptr->to_dest_port != AMSC_ATM_PORT_UNSET))
						{
						ams_atm_vp_free (atm_state_ptr, call_dsptr->to_dest_port, call_dsptr->to_dest_vpi);
						
						/* Decrement the number of calls on this node	*/
						ams_atm_node_call_count_decrement (atm_state_ptr);
						
						/* Decrement the call count on this port	*/
						ams_atm_port_call_count_decrement (atm_state_ptr, call_dsptr->to_dest_port);
						}
					
					qos_class = call_dsptr->qos_desc.the_class;
				
					/* Remove the process that handles this call,	*/
					/* if it exists. 								*/
					ams_atm_call_remove (atm_state_ptr->call_mapping, call_ref);
					}
				else
					{
					/* The call has not been added to the call list */
					/* yet. Just send the release complete message.	*/
					ams_atm_release_complete_message_send (&tr_info, conn_handle_ptr [port_value], 
						call_ref, call_retry_count, port_value, cause_value, crankback_ie);
					
					if ((vpi_value != AMSC_ATM_VPI_UNSET) && (vci_value != AMSC_ATM_VCI_UNSET))
						{
						/* Free the call ref only if this node decided the vpi/vci 	*/
						/* (ie if this node is the higher node and nbr is lower)	*/
						if (ams_atm_next_node_order_get (atm_state_ptr, port_value) == AMSC_ATM_NEXT_NODE_ORDER_LOWER)
							{
							/* Decrement the call count if this is not a VC setup	*/
							/* within the PVP										*/
							if (!((vpi_value > AMSC_ATM_DEFAULT_VPI) && (call_dsptr->conn_type == AtmC_Conn_Type_SVC)))
								{
								/* Decrement if the call is valid	*/
								if (ams_atm_vp_vc_call_ref (atm_state_ptr, port_value, vpi_value, 
															vci_value) != AMSC_ATM_CALL_REF_NONE)
									ams_atm_port_call_count_decrement (atm_state_ptr, port_value);
								}
							
							ams_atm_vp_vc_call_ref_free (atm_state_ptr, port_value, 
								vpi_value, vci_value, call_ref);
							}
						}
					
					if (VP_SETUP)
						{
						ams_atm_vp_free (atm_state_ptr, port_value, vpi_value);
						
						/* Decrement the call count on this port	*/
						ams_atm_port_call_count_decrement (atm_state_ptr, port_value);
						}
					
					}
				
				if (RTE_PROTOCOL_IS_PNNI)
					{
					/* Interrupt the pnni module indicating change in bandwidth allocation	*/ 
					ams_atm_call_net_pnni_module_intrpt (port_value, qos_class);
					}
				
				/* Free the route lists	*/
				op_prg_list_free (route_list_ptr);
				op_prg_mem_free (route_list_ptr);
				
				op_prg_list_free (record_route_lptr);
				op_prg_mem_free (record_route_lptr);
				
				/* Destroy this process.							*/
				if (op_pro_destroy (op_pro_self ()) == OPC_COMPCODE_FAILURE)
					ams_atm_cnet_error ("Unable to terminate process.", OPC_NIL, OPC_NIL);
				
				}
				FSM_PROFILE_SECTION_OUT (state12_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (25,"ams_atm_call_net_v3")


			/** state (release_cmpl) exit executives **/
			FSM_STATE_EXIT_UNFORCED (12, "release_cmpl", "ams_atm_call_net_v3 [release_cmpl exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_net_v3 [release_cmpl exit execs]", state12_exit_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state12_exit_exec)


			/** state (release_cmpl) transition processing **/
			FSM_TRANSIT_MISSING ("release_cmpl")
				/*---------------------------------------------------------*/



			/** state (retry_on_failure) enter executives **/
			FSM_STATE_ENTER_UNFORCED (13, "retry_on_failure", state13_enter_exec, "ams_atm_call_net_v3 [retry_on_failure enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_net_v3 [retry_on_failure enter execs]", state13_enter_exec)
				{
				/* Reset the reason and route index so	*/
				/* that all routes are considered		*/
				route_index = 0;
				
				/* Increment the number of reroute attempts	*/
				num_spvc_reroute_attempts++;
				
				/* Retry to reroute the call after the Retry Duration	*/
				spvc_reroute_timer = oms_dist_outcome (spvc_reroute_timer_dsptr);
				op_intrpt_schedule_self (op_sim_time () + spvc_reroute_timer, 0);
				
				/* Free the route lists	*/
				if (route_list_ptr != OPC_NIL)
					{
					op_prg_list_free (route_list_ptr);
					op_prg_mem_free (route_list_ptr);
					}
				
				if (record_route_lptr != OPC_NIL)
					{
					op_prg_list_free (record_route_lptr);
					op_prg_mem_free (record_route_lptr);
					}
				}
				FSM_PROFILE_SECTION_OUT (state13_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (27,"ams_atm_call_net_v3")


			/** state (retry_on_failure) exit executives **/
			FSM_STATE_EXIT_UNFORCED (13, "retry_on_failure", "ams_atm_call_net_v3 [retry_on_failure exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_net_v3 [retry_on_failure exit execs]", state13_exit_exec)
				{
				/* Reset variables	*/
				route_list_ptr = ams_atm_route_info_list_copy (copy_route_lptr);
				record_route_lptr = ams_atm_route_info_list_copy (copy_record_rte_ptr);
				}
				FSM_PROFILE_SECTION_OUT (state13_exit_exec)


			/** state (retry_on_failure) transition processing **/
			FSM_TRANSIT_FORCE (2, state2_enter_exec, ;, "default", "", "retry_on_failure", "Outgoing Call Proceeding (3)", "tr_150", "ams_atm_call_net_v3 [retry_on_failure -> Outgoing Call Proceeding (3) : default / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"ams_atm_call_net_v3")
		}
	}




void
_op_ams_atm_call_net_v3_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
#if defined (OPD_ALLOW_ODB)
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = __LINE__+1;
#endif

	FIN_MT (_op_ams_atm_call_net_v3_diag ())

	if (1)
		{

		/* Diagnostic Block */

		BINIT
		{
		/* Declarations at top of block.	*/
		char				objid_string [256];
		
		/* Display connection information, if requested. */
		if (LTRACE_CONNECT_ACTIVE)
			{
			/* Print neighbor information. */
			ams_objid_convert (tlx_module_id, objid_string);
			printf ("ATM Translation module object ID: %s\n", objid_string);
			ams_objid_convert (layer_module_id, objid_string);
			printf ("ATM Layer module object ID: %s\n\n", objid_string);	
			}	
		
		/* Display ATM state information, if requested. */
		if (LTRACE_STATE_ACTIVE)
			ams_atm_state_print (atm_state_ptr);
		
		/* Display call information, if requested. */
		if (LTRACE_CALL_ACTIVE)
			ams_atm_call_print (call_dsptr);
		
		}

		/* End of Diagnostic Block */

		}

	FOUT
#endif /* OPD_ALLOW_ODB */
	}




void
_op_ams_atm_call_net_v3_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_ams_atm_call_net_v3_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_ams_atm_call_net_v3_svar function. */
#undef atm_state_ptr
#undef call_dsptr
#undef my_pro_id
#undef pid_string
#undef my_id
#undef route_info_ptr
#undef layer_module_id
#undef tlx_module_id
#undef to_layer_stream_index
#undef tr_info
#undef debug_mode
#undef release_to_src
#undef release_to_dest
#undef send_or_resend_release
#undef route_index
#undef cause_value
#undef T303_evhandle
#undef T308_evhandle
#undef T310_evhandle
#undef T313_evhandle
#undef T303_count
#undef T308_count
#undef call_ref_trace_str
#undef conn_handle_ptr
#undef node_id
#undef node_name
#undef pnni_module_objid
#undef pnni_metric
#undef pvp_call_ref_trace_str
#undef dyn_rte_protocol
#undef pref_route_list_ptr
#undef my_atm_addr
#undef crankback_ie
#undef dtl_source_flag
#undef copy_dtl_ptr
#undef atm_node_id_ptr
#undef copy_route_lptr
#undef restore_link_ig_lptr
#undef egress_port_name
#undef egress_vpi
#undef egress_vci
#undef atm_pg_id_ptr
#undef source_node_objid
#undef calling_party_node_id
#undef called_party_node_id
#undef copy_record_rte_ptr
#undef reroute_on_failure
#undef num_spvc_reroute_attempts
#undef spvc_reroute_attempts
#undef spvc_reroute_timer_dsptr
#undef pvp_used_for_call_flag
#undef pvp_setup_flag
#undef svcc_connection
#undef crankback_attempts
#undef reroute_on_crankback

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_ams_atm_call_net_v3_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_ams_atm_call_net_v3_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (ams_atm_call_net_v3)",
		sizeof (ams_atm_call_net_v3_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_ams_atm_call_net_v3_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	ams_atm_call_net_v3_state * ptr;
	FIN_MT (_op_ams_atm_call_net_v3_alloc (obtype))

	ptr = (ams_atm_call_net_v3_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "ams_atm_call_net_v3 [INIT enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_ams_atm_call_net_v3_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	ams_atm_call_net_v3_state		*prs_ptr;

	FIN_MT (_op_ams_atm_call_net_v3_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (ams_atm_call_net_v3_state *)gen_ptr;

	if (strcmp ("atm_state_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->atm_state_ptr);
		FOUT
		}
	if (strcmp ("call_dsptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->call_dsptr);
		FOUT
		}
	if (strcmp ("my_pro_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_pro_id);
		FOUT
		}
	if (strcmp ("pid_string" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->pid_string);
		FOUT
		}
	if (strcmp ("my_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_id);
		FOUT
		}
	if (strcmp ("route_info_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->route_info_ptr);
		FOUT
		}
	if (strcmp ("layer_module_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->layer_module_id);
		FOUT
		}
	if (strcmp ("tlx_module_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->tlx_module_id);
		FOUT
		}
	if (strcmp ("to_layer_stream_index" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->to_layer_stream_index);
		FOUT
		}
	if (strcmp ("tr_info" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->tr_info);
		FOUT
		}
	if (strcmp ("debug_mode" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->debug_mode);
		FOUT
		}
	if (strcmp ("release_to_src" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->release_to_src);
		FOUT
		}
	if (strcmp ("release_to_dest" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->release_to_dest);
		FOUT
		}
	if (strcmp ("send_or_resend_release" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->send_or_resend_release);
		FOUT
		}
	if (strcmp ("route_index" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->route_index);
		FOUT
		}
	if (strcmp ("cause_value" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->cause_value);
		FOUT
		}
	if (strcmp ("T303_evhandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->T303_evhandle);
		FOUT
		}
	if (strcmp ("T308_evhandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->T308_evhandle);
		FOUT
		}
	if (strcmp ("T310_evhandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->T310_evhandle);
		FOUT
		}
	if (strcmp ("T313_evhandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->T313_evhandle);
		FOUT
		}
	if (strcmp ("T303_count" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->T303_count);
		FOUT
		}
	if (strcmp ("T308_count" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->T308_count);
		FOUT
		}
	if (strcmp ("call_ref_trace_str" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->call_ref_trace_str);
		FOUT
		}
	if (strcmp ("conn_handle_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->conn_handle_ptr);
		FOUT
		}
	if (strcmp ("node_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->node_id);
		FOUT
		}
	if (strcmp ("node_name" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->node_name);
		FOUT
		}
	if (strcmp ("pnni_module_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->pnni_module_objid);
		FOUT
		}
	if (strcmp ("pnni_metric" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->pnni_metric);
		FOUT
		}
	if (strcmp ("pvp_call_ref_trace_str" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->pvp_call_ref_trace_str);
		FOUT
		}
	if (strcmp ("dyn_rte_protocol" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->dyn_rte_protocol);
		FOUT
		}
	if (strcmp ("pref_route_list_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->pref_route_list_ptr);
		FOUT
		}
	if (strcmp ("my_atm_addr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_atm_addr);
		FOUT
		}
	if (strcmp ("crankback_ie" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->crankback_ie);
		FOUT
		}
	if (strcmp ("dtl_source_flag" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->dtl_source_flag);
		FOUT
		}
	if (strcmp ("copy_dtl_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->copy_dtl_ptr);
		FOUT
		}
	if (strcmp ("atm_node_id_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->atm_node_id_ptr);
		FOUT
		}
	if (strcmp ("copy_route_lptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->copy_route_lptr);
		FOUT
		}
	if (strcmp ("restore_link_ig_lptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->restore_link_ig_lptr);
		FOUT
		}
	if (strcmp ("egress_port_name" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->egress_port_name);
		FOUT
		}
	if (strcmp ("egress_vpi" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->egress_vpi);
		FOUT
		}
	if (strcmp ("egress_vci" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->egress_vci);
		FOUT
		}
	if (strcmp ("atm_pg_id_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->atm_pg_id_ptr);
		FOUT
		}
	if (strcmp ("source_node_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->source_node_objid);
		FOUT
		}
	if (strcmp ("calling_party_node_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->calling_party_node_id);
		FOUT
		}
	if (strcmp ("called_party_node_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->called_party_node_id);
		FOUT
		}
	if (strcmp ("copy_record_rte_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->copy_record_rte_ptr);
		FOUT
		}
	if (strcmp ("reroute_on_failure" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->reroute_on_failure);
		FOUT
		}
	if (strcmp ("num_spvc_reroute_attempts" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->num_spvc_reroute_attempts);
		FOUT
		}
	if (strcmp ("spvc_reroute_attempts" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->spvc_reroute_attempts);
		FOUT
		}
	if (strcmp ("spvc_reroute_timer_dsptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->spvc_reroute_timer_dsptr);
		FOUT
		}
	if (strcmp ("pvp_used_for_call_flag" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->pvp_used_for_call_flag);
		FOUT
		}
	if (strcmp ("pvp_setup_flag" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->pvp_setup_flag);
		FOUT
		}
	if (strcmp ("svcc_connection" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->svcc_connection);
		FOUT
		}
	if (strcmp ("crankback_attempts" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->crankback_attempts);
		FOUT
		}
	if (strcmp ("reroute_on_crankback" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->reroute_on_crankback);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

