/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/atm/ams_atm_call_src_v3.pr.c (141379 bytes, 3482 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* Process model C form file: ams_atm_call_src_v3.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char ams_atm_call_src_v3_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_runsim 7 6B12F4DE 6B12F4DE 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                 ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

#include <ams_interfaces_v2.h>
#include <ams_atm_rte_support.h>
#include <ams_atm_interfaces_v3.h>
#include <ams_atm_api.h>
#include <ams_atm_sim_attr_cache.h>
#include <oms_pr.h>
#include <oms_tan.h>
#include <oms_dist_support.h>
#include <pnni_rte_ptypes.h>
#include <pnni_rte_dtypes.h>
#include <pnni_tdb_ptypes.h>

/* Defines for transition conditions. */
#define ATM_CELL			(intrpt_type == OPC_INTRPT_STRM)

#define ATM_TIMER			(intrpt_type == OPC_INTRPT_SELF)

#define AAL_INTRPT			(intrpt_type == OPC_INTRPT_REMOTE)

#define ATM_RELEASE_REQ		((AAL_INTRPT) && (primitive == AMSC_RELEASE_Req))

#define ATM_CALL_PROC	 	((ATM_CELL) && (message_type == AMSC_ATM_TYPE_CALL_PROC))

#define ATM_CONNECT		 	((ATM_CELL) && (message_type == AMSC_ATM_TYPE_CONNECT))

#define ATM_RELEASE			((ATM_CELL) && (message_type == AMSC_ATM_TYPE_RELEASE))

#define AA_RELEASE_IND		((AAL_INTRPT) && (primitive == AMSC_AA_RELEASE_Ind))

#define ATM_RELEASE_CMPL	((ATM_CELL) && (message_type == AMSC_ATM_TYPE_RELEASE_CMPL))

#define ATM_REL_ANY			(ATM_RELEASE_CMPL || ATM_RELEASE)

#define CALL_FWD			(max_node_call_count_reached == OPC_FALSE)

#define CALLING_SWITCH		(atm_state_ptr->node_type == AtmC_NNI_Node)

#define RTE_PROTOCOL_IS_PNNI (dyn_rte_protocol == AmsC_Rte_Protocol_Exp_PNNI || dyn_rte_protocol == AmsC_Rte_Protocol_An_PNNI)

#define ROUTE_AVAIL			(route_available_flag == OPC_TRUE)

#define FAILURE_EVENT		(intrpt_code == AMSC_ATM_FAILURE_EVENT)

#define REROUTE_FAILURE		((CALLING_SWITCH) && (num_spvc_reroute_attempts < spvc_reroute_attempts) &&  \
							((cause_value == AMSC_ATM_REL_CAUSE_FAILURE) || \
							(cause_value == AMSC_ATM_REL_CAUSE_PREF_ROUTE_FAILURE)))

#define REROUTE_CRANKBACK	((pnni_reroute == OPC_TRUE) || ((!RTE_PROTOCOL_IS_PNNI) && \
							(cause_value != AMSC_ATM_REL_CAUSE_NONE)   && \
							(cause_value != AMSC_ATM_REL_CAUSE_NORMAL) && \
							(cause_value != AMSC_ATM_REL_CAUSE_FAILURE)))

#define PNNI_CRANKBACK		(RTE_PROTOCOL_IS_PNNI && \
							 (crankback_ie->cause != PNNIC_CRANKBACK_NO_ROUTE) && \
							 (crankback_ie->cause != PNNIC_CRANKBACK_UNSET) && \
							  crankback_attempts < spvc_reroute_attempts)

#define T303_FIRST_EXP		(ATM_TIMER && (intrpt_code == AMSC_ATM_TIMER_T303) && (T303_count == 1))
#define T303_SECOND_EXP		(ATM_TIMER && (intrpt_code == AMSC_ATM_TIMER_T303) && (T303_count == 2))

#define T308_FIRST_EXP		(ATM_TIMER && (intrpt_code == AMSC_ATM_TIMER_T308) && (T308_count == 1))
#define T308_SECOND_EXP		(ATM_TIMER && (intrpt_code == AMSC_ATM_TIMER_T308) && (T308_count == 2))

#define T310_EXP			(ATM_TIMER && (intrpt_code == AMSC_ATM_TIMER_T310))

/* Defines for transition executives */
#define AAL_NOTIFY			ams_atm_cc_notify (atm_connection_handle, AMSC_RELEASE_Ind);

/* Defines for 'if' conditional expressions within states. */
#define LTRACE_ACTIVE			(debug_mode && 									\
							 	(op_prg_odb_ltrace_active ("ams") ||			\
							  	op_prg_odb_ltrace_active ("ams_atm") ||			\
							  	op_prg_odb_ltrace_active ("ams_atm_mgmt") || 	\
							  	op_prg_odb_ltrace_active ("ams_atm_call") ||	\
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
static void 				ams_atm_call_src_mod_sv_init ();
static void					ams_atm_csrc_error (const char*,const char*,const char*);
static Objid				ams_atm_call_src_obtain_node_objid (int);
static void					ams_atm_call_src_pnni_module_intrpt (int port_id, int service_category);
static Boolean				ams_atm_call_src_route_validate (AtmT_Conn_Type, Boolean, Boolean*, int);
static Boolean				ams_atm_call_src_crankback_handle (void);
static void					ams_atm_call_src_crankback_blocked_node_handle (PnniT_Djk_TDB* tdb_ptr);
static void					ams_atm_call_src_crankback_restore_links (void);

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
	int	                    		my_pro_id                                       ;
	Prohandle	              		my_prohandle                                    ;
	char	                   		pid_string [128]                                ;
	Objid	                  		my_id                                           ;
	Objid	                  		layer_module_id                                 ;
	Objid	                  		tlx_module_id                                   ;
	int	                    		to_layer_stream_index                           ;
	AtmT_Dr_Route_Info*	    		route_info_ptr                                  ;
	AtmT_Trace_Info	        		tr_info                                         ;
	Boolean	                		debug_mode                                      ;
	Ici*	                   		aal_handle_iciptr                               ;
	AtmT_Call_Desc*	        		call_dsptr                                      ;
	int	                    		route_index                                     ;
	int	                    		cause_value                                     ;
	int	                    		qos_class                                       ;
	Boolean	                		rel_requested_due_to_310_expiry                 ;
	Evhandle	               		T303_evhandle                                   ;	/* Timer variables.  */
	Evhandle	               		T308_evhandle                                   ;
	Evhandle	               		T310_evhandle                                   ;
	int	                    		T303_count                                      ;
	int	                    		T308_count                                      ;
	char	                   		call_ref_trace_str [25]                         ;	/* call trace string variable  */
	AtmT_Connection_Handle*			conn_handle_ptr                                 ;	/* This is the list of signaling channel connections to transfer  */
	                        		                                                	/* the signaling messages.                                        */
	AtmT_Connection_Handle	 		atm_connection_handle                           ;	/* This is the connection handle for which the open is being  */
	                        		                                                	/* attempted, say VPI = 1, VCI = 17                    */
	Objid	                  		node_id                                         ;
	char	                   		node_name [OMSC_HNAME_MAX_LEN]                  ;
	char	                   		pvp_call_ref_trace_str [25]                     ;
	Objid	                  		pnni_module_objid                               ;
	int	                    		pnni_metric                                     ;
	int	                    		dyn_rte_protocol                                ;
	Boolean	                		dtl_source_flag                                 ;	/* Used by crankback to determine which node made a routing  */
	                        		                                                	/* decision                                                  */
	List*	                  		pref_route_list_ptr                             ;	/* Stack containing the prefered hops for this call  */
	PnniT_Crankback_IE*	    		crankback_ie                                    ;	/* PNNI crankback information element  */
	int	                    		spvc_reroute_attempts                           ;	/* Number of SPVC Reroute attempts  */
	OmsT_Dist_Handle	       		spvc_reroute_timer_dsptr                        ;	/* Time between reroute attempts  */
	Boolean	                		reroute_on_failure                              ;	/* Flag to indicate to reroute the SPVC due to failure  */
	int	                    		num_spvc_reroute_attempts                       ;	/* Number of attempts to reroute the SPVC  */
	Boolean	                		pvp_used_for_call_flag                          ;	/* Flag to indicate whether this is a VC within a PVP  */
	AtmT_Node_Id*	          		atm_node_id_ptr                                 ;	/* AtmT_Node_Id representation necessary for PNNI  */
	AtmT_Peer_Group_Id*	    		atm_pg_id_ptr                                   ;	/* AtmT_Peer_Group_Id representation needed for PNNI  */
	List*	                  		restore_link_ig_lptr                            ;	/* List of links to restore after crankback has found an alternate  */
	                        		                                                	/* route to the destination                                         */
	Boolean	                		route_report                                    ;	/* Flag to indicate whether to export the routes taken by the VC  */
	                        		                                                	/* originating from this node                                     */
	int	                    		crankback_attempts                              ;	/* Number of crankback attempts  */
	Boolean	                		reroute_on_crankback                            ;	/* Flag to indicate to reroute the SPVC due to crankback by either  */
	                        		                                                	/* Distance vector routing or PNNI                                  */
	Boolean	                		reroute_pref_path                               ;	/* Flag indicating the pref path has been failed and need to be retired right away  */
	} ams_atm_call_src_v3_state;

#define atm_state_ptr           		op_sv_ptr->atm_state_ptr
#define my_pro_id               		op_sv_ptr->my_pro_id
#define my_prohandle            		op_sv_ptr->my_prohandle
#define pid_string              		op_sv_ptr->pid_string
#define my_id                   		op_sv_ptr->my_id
#define layer_module_id         		op_sv_ptr->layer_module_id
#define tlx_module_id           		op_sv_ptr->tlx_module_id
#define to_layer_stream_index   		op_sv_ptr->to_layer_stream_index
#define route_info_ptr          		op_sv_ptr->route_info_ptr
#define tr_info                 		op_sv_ptr->tr_info
#define debug_mode              		op_sv_ptr->debug_mode
#define aal_handle_iciptr       		op_sv_ptr->aal_handle_iciptr
#define call_dsptr              		op_sv_ptr->call_dsptr
#define route_index             		op_sv_ptr->route_index
#define cause_value             		op_sv_ptr->cause_value
#define qos_class               		op_sv_ptr->qos_class
#define rel_requested_due_to_310_expiry		op_sv_ptr->rel_requested_due_to_310_expiry
#define T303_evhandle           		op_sv_ptr->T303_evhandle
#define T308_evhandle           		op_sv_ptr->T308_evhandle
#define T310_evhandle           		op_sv_ptr->T310_evhandle
#define T303_count              		op_sv_ptr->T303_count
#define T308_count              		op_sv_ptr->T308_count
#define call_ref_trace_str      		op_sv_ptr->call_ref_trace_str
#define conn_handle_ptr         		op_sv_ptr->conn_handle_ptr
#define atm_connection_handle   		op_sv_ptr->atm_connection_handle
#define node_id                 		op_sv_ptr->node_id
#define node_name               		op_sv_ptr->node_name
#define pvp_call_ref_trace_str  		op_sv_ptr->pvp_call_ref_trace_str
#define pnni_module_objid       		op_sv_ptr->pnni_module_objid
#define pnni_metric             		op_sv_ptr->pnni_metric
#define dyn_rte_protocol        		op_sv_ptr->dyn_rte_protocol
#define dtl_source_flag         		op_sv_ptr->dtl_source_flag
#define pref_route_list_ptr     		op_sv_ptr->pref_route_list_ptr
#define crankback_ie            		op_sv_ptr->crankback_ie
#define spvc_reroute_attempts   		op_sv_ptr->spvc_reroute_attempts
#define spvc_reroute_timer_dsptr		op_sv_ptr->spvc_reroute_timer_dsptr
#define reroute_on_failure      		op_sv_ptr->reroute_on_failure
#define num_spvc_reroute_attempts		op_sv_ptr->num_spvc_reroute_attempts
#define pvp_used_for_call_flag  		op_sv_ptr->pvp_used_for_call_flag
#define atm_node_id_ptr         		op_sv_ptr->atm_node_id_ptr
#define atm_pg_id_ptr           		op_sv_ptr->atm_pg_id_ptr
#define restore_link_ig_lptr    		op_sv_ptr->restore_link_ig_lptr
#define route_report            		op_sv_ptr->route_report
#define crankback_attempts      		op_sv_ptr->crankback_attempts
#define reroute_on_crankback    		op_sv_ptr->reroute_on_crankback
#define reroute_pref_path       		op_sv_ptr->reroute_pref_path

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	ams_atm_call_src_v3_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((ams_atm_call_src_v3_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void
ams_atm_call_src_mod_sv_init ()
	{
	AtmT_Mgmt_Interface*	mgmt_if_ptr;
	char					temp_str [20] = "Unknown";
	List*           		proc_record_handle_list_ptr;
	int             		record_handle_list_size;
	OmsT_Pr_Handle  		process_record_handle;

	/** This procedure initializes the state variables that	**/
	/** are not passed in directly from the parent process.	**/
	FIN (ams_atm_call_src_mod_sv_init ());

	/* Obtain the module's object ID. */
	my_id = op_id_self ();

	/* Get the node id and node name	*/
	node_id = op_topo_parent (my_id);

	/* Initialize the node name to Unknown	*/
	strcpy (node_name, temp_str);
	
	/* Obtain the hierarchical name of this node	*/
	oms_tan_hname_get (node_id, node_name);

	/* Obtain the process handle */
	my_prohandle = op_pro_self ();
	
	/* Obtain process ID of this ATM process for trace statements. */
	my_pro_id = op_pro_id (my_prohandle);

	/* Set up the display string. */
	sprintf (pid_string, "ams_atm_call_src PID (%d)", my_pro_id);

	/* Obtain pointer to ATM state data structure 	*/
	/* and other interface information. 			*/
	mgmt_if_ptr = (AtmT_Mgmt_Interface*) op_pro_parmem_access ();
	if (mgmt_if_ptr == OPC_NIL)
		ams_atm_csrc_error ("Unable to get ATM state data from parent memory.",
			OPC_NIL, OPC_NIL);

	atm_state_ptr 			= mgmt_if_ptr->asptr;
	layer_module_id 		= mgmt_if_ptr->layer_module_objid;
	tlx_module_id 			= mgmt_if_ptr->tlx_module_objid;
	to_layer_stream_index 	= mgmt_if_ptr->to_layer_strm_index;	
	route_info_ptr			= mgmt_if_ptr->rte_info_ptr;
	conn_handle_ptr			= mgmt_if_ptr->sig_conn_handle_ptr;  
	spvc_reroute_attempts	= mgmt_if_ptr->spvc_retry_attempts;
	spvc_reroute_timer_dsptr= mgmt_if_ptr->spvc_retry_timer_dsptr;
	route_report			= mgmt_if_ptr->routes_export;
	
	/* Trace information for message sending. */
	tr_info.pid_str = pid_string;
	tr_info.asptr = atm_state_ptr;

	/* Determine if the simulation is in debug mode	*/
	debug_mode = op_sim_debug ();
	
	/* Set the first route index to 0.				*/
	route_index = 0;
	
	/* Set the 'release' and 'release complete'		*/
	/* message cause to a NONE value.				*/
	cause_value = AMSC_ATM_REL_CAUSE_NONE; 
	
	/* Flag to indicate to reroute SPVC		*/
	/* connections on a failure				*/
	reroute_on_failure = OPC_FALSE;
	
	/* Flag to indicate to reroute the SPVC	*/
	/* conection due to crankback			*/
	reroute_on_crankback = OPC_FALSE;
	
	/* Initailize the PVP setup flag	*/
	pvp_used_for_call_flag = OPC_FALSE;
	
	/* Initialize the number of crankback attempts	*/
	crankback_attempts = 0;
	
	/* Number of tries to reroute an SPVC	*/
	num_spvc_reroute_attempts = 0;
	
	/* Allocate memory for the PNNI Crankback information element	*/
	/* and initialize to the non-rerouting default value			*/
	crankback_ie = pnni_sig_crankback_ie_init ();

	/* Set the flag indicating 310 expiry to false	*/
	rel_requested_due_to_310_expiry = OPC_FALSE;
	
	proc_record_handle_list_ptr = op_prg_list_create ();
	
	oms_pr_process_discover (OPC_OBJID_INVALID, proc_record_handle_list_ptr,
		"node objid",	OMSC_PR_OBJID,		node_id,
		"protocol", 	OMSC_PR_STRING,		"pnni",
		OPC_NIL);

	/* If the PNNI process registered itself, then there*/
	/* must be a valid match							*/
	record_handle_list_size = op_prg_list_size (proc_record_handle_list_ptr);
	
	if (record_handle_list_size > 1)
		{
		/* An error should be created if there are more	    */
		/* than one PNNI process in the local node,			*/
		op_sim_end ("Error: Several PNNI processes found in the node", "", "", "");
		}
	
	if (record_handle_list_size == 1)
		{
		/*	Obtain a handle on the process record.	*/
		process_record_handle = (OmsT_Pr_Handle) op_prg_list_access (proc_record_handle_list_ptr, 
																	 OPC_LISTPOS_HEAD);

		/* Obtain the module objid for the PNNI module. 		*/
		if (oms_pr_attr_get (process_record_handle, "module objid", 
							 OMSC_PR_OBJID, &pnni_module_objid) == OPC_COMPCODE_FAILURE)
			
			ams_atm_csrc_error ("Unable to get module objid of PNNI module.", OPC_NIL, OPC_NIL);
		
		if (oms_pr_attr_get (process_record_handle, "metric", 
							 OMSC_PR_INT32, &pnni_metric)	== OPC_COMPCODE_FAILURE)
			
			ams_atm_csrc_error ("Unable to get the PNNI metric", OPC_NIL, OPC_NIL);
		}
	
	/* Deallocate the contents of the list */
	while (op_prg_list_size (proc_record_handle_list_ptr))
			op_prg_list_remove (proc_record_handle_list_ptr, OPC_LISTPOS_HEAD);
	
	/* Deallocate the memory allocated to the list */
	op_prg_mem_free (proc_record_handle_list_ptr);

	/* Flag to indicate a special situation involving misconfigured preferred path. */
	reroute_pref_path = OPC_FALSE;

	FOUT;
	}


static void
ams_atm_csrc_error (const char* msg0, const char* msg1, const char* msg2)
	{
	/** Print an error message and exit the simulation. **/
	FIN (ams_atm_csrc_error (msg0, msg1, msg2));

	op_sim_end ("Error in ATM call source process (ams_atm_call_src_v3):",
		msg0, msg1, msg2);

	FOUT;
	}

static Objid
ams_atm_call_src_obtain_node_objid (int atm_addr)
	{
	List*				process_handle_list_ptr;
	Objid				layer_objid;
	int					list_size;
	OmsT_Pr_Handle		process_record_handle;

	/** This function obtains the name of the	**/
	/** node with the specified ATM address		**/
	FIN (ams_atm_call_src_obtain_node_objid ());

	/* Create a list for storing all the discovered processes	*/
	process_handle_list_ptr = op_prg_list_create ();

	/* Discover all processes registered as the lms_les process	*/
	oms_pr_process_discover (OPC_OBJID_INVALID, process_handle_list_ptr,
		"protocol",    OMSC_PR_STRING, "atm_layer",
		"atm_address", OMSC_PR_INT32,  atm_addr, 
		OPC_NIL);
	
	/* Obtain the number of registered elements					*/
	list_size = op_prg_list_size (process_handle_list_ptr);
	if (list_size == 0)
		{
		/* The is no node with the specified address			*/
		FRET (OPC_OBJID_INVALID);
		}

	/* Access the process object ID 							*/
	process_record_handle = (OmsT_Pr_Handle) op_prg_list_access (process_handle_list_ptr, OPC_LISTPOS_HEAD);
	oms_pr_attr_get (process_record_handle, "module objid", OMSC_PR_OBJID, &layer_objid);
	
	/* Deallocate no longer needed process registry information	*/
	while (op_prg_list_size (process_handle_list_ptr))
		op_prg_list_remove (process_handle_list_ptr, OPC_LISTPOS_HEAD);
	op_prg_mem_free (process_handle_list_ptr);

	FRET (layer_objid);
	}


static void
ams_atm_call_src_pnni_module_intrpt (int port_id, int service_category)
	{
	/** This function interrupts the PNNI module	**/
	/** whenever there is a change in the qos level	**/
	/** parameters or bandwidth.					**/
	Ici*	iciptr;
	
	FIN (ams_atm_call_src_pnni_module_intrpt (port_id, service_category));
	
	iciptr = op_ici_create ("pnni_change_ici");
	op_ici_attr_set (iciptr, "port_id", port_id);
	op_ici_attr_set (iciptr, "service_category", service_category);
	op_ici_install (iciptr);
	
	op_intrpt_schedule_remote (op_sim_time (), PNNIC_UPDATE_INTRPT, pnni_module_objid);
	
	op_ici_install (OPC_NIL);
	
	FOUT;
	}


static Boolean
ams_atm_call_src_route_validate (AtmT_Conn_Type conn_type, Boolean rev_dir_flag, 
								Boolean* bandwidth_unavailable, int vpi_value)
	{
	AtmT_VC_Desc*		vc_ptr;
	AtmT_Port_Desc*     port_desc_ptr;
	Compcode			status = OPC_COMPCODE_FAILURE;
	int					link_condition;
	Boolean				route_available_flag;
	int					next_node_order = AMSC_ATM_NEXT_NODE_ORDER_UNSET;
	char				disp_string [128];
	int					vpi_value_allocated;
	int					vci_value = OPC_INT_UNDEF;
	char*				port_num_str = OPC_NIL;
	
	/** When this function is called, the dynamic routing **/
	/** has already determined a path to the destination. **/
	/** This function validates that path by executing 	  **/
	/** the call admission control algorithm. It also 	  **/
	/** tries to determine the VPI/VCI for this call.	  **/
	FIN (ams_atm_call_src_route_validate (conn_type, pvp_used_for_call_flag, rev_dir_flag));
	
	/* Check if the connected link is enabled */
	port_desc_ptr = &atm_state_ptr->port_data.port_array [call_dsptr->to_dest_port];

	if (!port_desc_ptr->logical_port)
		{
		/* Only one link associated with this port. */
		op_ima_obj_attr_get (port_desc_ptr->link_id [0], "condition", &link_condition);
		}
	else
		{
		/* Check the bandwidth. */
		if (port_desc_ptr->ima_desc_ptr->current_total_bandwidth == 0.0)
			{
			link_condition = OPC_BOOLINT_DISABLED;
			}
		else
			{
			link_condition = OPC_BOOLINT_ENABLED;
			}
		}

	if (link_condition == OPC_BOOLINT_ENABLED)
		{
		/* A route is available to the destination */
		route_available_flag = OPC_TRUE;
		}
	else
		{
		/* A route is unavailable */
		route_available_flag = OPC_FALSE;
		}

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
	
	/* If this is a UNI node connected to another UNI node	*/
	/* next_node_order is UNSET. The precedence in such a 	*/
	/* case is determined here comparing this node's ATM	*/
	/* address with the called node's ATM address.			*/
	if (next_node_order == AMSC_ATM_NEXT_NODE_ORDER_UNSET)
		{
		if (atm_state_ptr->atm_address > call_dsptr->dest_atm_addr)
			next_node_order = AMSC_ATM_NEXT_NODE_ORDER_LOWER;
		else
			next_node_order = AMSC_ATM_NEXT_NODE_ORDER_HIGHER;
		}
		
	if (conn_type == AtmC_Conn_Type_SPVP)
		{
		if (LTRACE_PVP_ACTIVE)
			{
			op_prg_odb_print_major (pid_string, "A PVP connection setup is being received.", OPC_NIL);
			}
	
		switch (next_node_order)
			{
			case AMSC_ATM_NEXT_NODE_ORDER_HIGHER:
				{
				if (ams_atm_vp_supports_traffic (atm_state_ptr, call_dsptr->to_dest_port, 
												AMSC_ATM_DEFAULT_VPI, call_dsptr->traf_contract_ptr,
												call_dsptr->qos_parms_ptr, qos_class, rev_dir_flag) == OPC_TRUE)
					{
					call_dsptr->to_dest_vpi  = AMSC_ATM_VPI_UNSET;
					call_dsptr->to_dest_vci  = AMSC_ATM_VCI_UNSET;
					}
				else
					{
					/* VP1 does not support the traffic contract requested	*/
					/* Do not setup a new VP on the outgoing port.			*/
					route_available_flag = OPC_FALSE;
			
					if (LTRACE_PVP_ACTIVE)
						{
						sprintf (disp_string, "The traffic contract requested by the PVP cannot be supported by port (%d)", call_dsptr->to_dest_port);
						op_prg_odb_print_major (pid_string, disp_string, "Reject the PVP and destroy this process", OPC_NIL);
						}
					}
			
				break;
				}
			
			case AMSC_ATM_NEXT_NODE_ORDER_LOWER:
				{	
				/* This is a PVP connection setup request. Check whether 	*/
				/* the VP1 can support the VP traffic contract.				*/
				if (ams_atm_vp_supports_traffic (atm_state_ptr, call_dsptr->to_dest_port, 
												AMSC_ATM_DEFAULT_VPI, call_dsptr->traf_contract_ptr,
												call_dsptr->qos_parms_ptr, qos_class, rev_dir_flag) == OPC_TRUE)
					{
					/* VP1 supports the traffic contract requested. Setup	*/
					/* a VP on that port.									*/
					vpi_value_allocated = ams_atm_vp_alloc (atm_state_ptr, call_dsptr->to_dest_port, -1, qos_class, 
															call_dsptr->traf_contract_ptr, call_dsptr->qos_parms_ptr, rev_dir_flag);
					
					/* Increment the number of calls on this node	*/
					ams_atm_node_call_count_increment (atm_state_ptr);
					
					/* Increment the number of calls on this port	*/
					ams_atm_port_call_count_increment (atm_state_ptr, call_dsptr->to_dest_port);
					
					if (RTE_PROTOCOL_IS_PNNI && (atm_state_ptr->node_type == AtmC_NNI_Node))
						{
						/* Interrupt the pnni module indicating change in bandwidth allocation	*/ 
						ams_atm_call_src_pnni_module_intrpt (call_dsptr->to_dest_port, qos_class);
						}
				
					if (LTRACE_PVP_ACTIVE)
						{
						sprintf (disp_string, "A PVP is being setup on port (%d) with VPI (%d)", call_dsptr->to_dest_port, vpi_value_allocated);
						op_prg_odb_print_major (pid_string, disp_string, OPC_NIL);
						}
				
					call_dsptr->to_dest_vpi  = vpi_value_allocated;
					call_dsptr->to_dest_vci  = AMSC_ATM_VCI_UNSET;
					}
				else
					{
					/* VP1 does not support the traffic contract requested	*/
					/* Do not setup a new VP on the outgoing port.			*/
					route_available_flag = OPC_FALSE;
			
					if (LTRACE_PVP_ACTIVE)
						{
						sprintf (disp_string, "The traffic contract requested by the PVP cannot be supported by port (%d)", call_dsptr->to_dest_port);
						op_prg_odb_print_major (pid_string, disp_string, "Reject the PVP and destroy this process", OPC_NIL);
						}
					}
			
				break;
				}
			
			default:
				{
				if (call_dsptr->call_ref >= 0)
					{
					sprintf (disp_string, "Unable to get next node order info at port %d", call_dsptr->to_dest_port);
					ams_atm_csrc_error (disp_string, OPC_NIL, OPC_NIL);
					}
			
				break;
				}
			}
		}
	else
		{
		switch (next_node_order)
			{
			case AMSC_ATM_NEXT_NODE_ORDER_HIGHER:
		 		{
				/* Being a User node we will allow the		*/
				/* connected Network node to assign the		*/
				/* VPI/VCI values for this call.			*/
				status = ams_atm_avail_vp_vc_find (atm_state_ptr, call_dsptr->to_dest_port, 
						&vpi_value, &vci_value, call_dsptr->traf_contract_ptr, 
						call_dsptr->qos_parms_ptr, qos_class, rev_dir_flag, OPC_NIL);
				
				/* If a PVP is used for the call,  the		*/
				/* source assigns the VPI value to be used.	*/
				if ((status == OPC_COMPCODE_SUCCESS) && (pvp_used_for_call_flag))
					{
					call_dsptr->to_dest_vpi  = vpi_value;
					call_dsptr->to_dest_vci  = AMSC_ATM_VCI_UNSET;
					}
				else if ((status == OPC_COMPCODE_SUCCESS) && (!pvp_used_for_call_flag))
					{
					call_dsptr->to_dest_vpi  = AMSC_ATM_VPI_UNSET;
					call_dsptr->to_dest_vci  = AMSC_ATM_VCI_UNSET;
					}
				else
					{
					/*	Reject the call.					*/
					route_available_flag = OPC_FALSE;
					
					/* Also set the flag to indicate that 	*/
					/* the call was rejected due to 		*/
					/* unavailable bandwidth.				*/
					*bandwidth_unavailable = OPC_TRUE;
					}
				
				break;
				}

			case AMSC_ATM_NEXT_NODE_ORDER_LOWER:
				{
				/* As this is a network element the SETUP	*/
				/* message will contain VPI/VCI assignments	*/
				/* Verify that there is a VP and VC			*/
				/* available on this port for this call. If	*/
				/* the completion status indicates success,	*/
				/* then this port is acceptable to try as a	*/
				/* route.									*/
				status = ams_atm_avail_vp_vc_find (atm_state_ptr, call_dsptr->to_dest_port, 
						&vpi_value, &vci_value, call_dsptr->traf_contract_ptr, 
						call_dsptr->qos_parms_ptr, qos_class, rev_dir_flag, OPC_NIL);
	
				if (status == OPC_COMPCODE_SUCCESS)
					{
					/* A route is available to forward		*/
					/* this call.							*/
					route_available_flag = OPC_TRUE;
					
					/* The VPI and VCI values are set		*/
					/* before the call forwarded			*/
					call_dsptr->to_dest_vpi  = vpi_value;
					call_dsptr->to_dest_vci  = vci_value;
					
					/* Allocate the VPI/VCI for this call.	*/
					vc_ptr = ams_atm_vp_vc_alloc (atm_state_ptr, call_dsptr->to_dest_port, 
							call_dsptr->to_dest_vpi, call_dsptr->to_dest_vci, qos_class, call_dsptr->traf_contract_ptr, call_dsptr->qos_parms_ptr, rev_dir_flag);
					
					if (vc_ptr == OPC_NIL)
						{
						port_num_str = ams_atm_obtain_port_name_from_int_port (atm_state_ptr, call_dsptr->to_dest_port);
						
						/* Unable to allocate duplicate VC on port	*/
						ams_atm_duplicate_vc_log_write (call_dsptr->to_dest_vpi, call_dsptr->to_dest_vci, port_num_str, 
								call_dsptr->traf_contract_ptr->connection_name, AtmC_Conn_Type_SPVC, qos_class);
						
						/* Reject the call	*/
						FRET (OPC_FALSE);
						}
					
					/* Increment the number of calls if this is not a VC 	*/
					/* setup within the PVP									*/
					if (!((vpi_value > AMSC_ATM_DEFAULT_VPI) && (call_dsptr->conn_type == AtmC_Conn_Type_SVC)))
						{
						/* Increment the number of calls on this node	*/
						ams_atm_node_call_count_increment (atm_state_ptr);
						
						/* Increment the number of calls on this port	*/
						ams_atm_port_call_count_increment (atm_state_ptr, call_dsptr->to_dest_port);
						}
					
					if (RTE_PROTOCOL_IS_PNNI && (atm_state_ptr->node_type == AtmC_NNI_Node))
						{
						/* Interrupt the pnni module indicating change in bandwidth allocation	*/ 
						ams_atm_call_src_pnni_module_intrpt (call_dsptr->to_dest_port, qos_class);
						}

					vc_ptr->call_desc_ptr = call_dsptr;
					vc_ptr->forward_flag  = OPC_FALSE;
					vc_ptr->to_dest_dir   = OPC_TRUE;

					/* Initialize the ABR parameters for	*/
					/* this connection if this is an ABR VC	*/
					if (qos_class == AMSC_QOS_CLASS_ABR)
						ams_tm_initialize_abr_parameters (vc_ptr);
					}
				else
					{
					/*	Reject the call.					*/
					route_available_flag = OPC_FALSE;
					
					/* Also set the flag to indicate that 	*/
					/* the call was rejected due to 		*/
					/* unavailable bandwidth.				*/
					*bandwidth_unavailable = OPC_TRUE;
					}
				break;
				}

			default:
				{
				if (call_dsptr->call_ref >= 0)
					{
					sprintf (disp_string, "Unable to get next node order info at port %d", call_dsptr->to_dest_port);
					ams_atm_csrc_error (disp_string, OPC_NIL, OPC_NIL);
					}
				break;
				}
			}
		}
	
	FRET (route_available_flag);
	}


/******* CRANKBACK *********/

static Boolean
ams_atm_call_src_crankback_handle (void)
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
	FIN (ams_atm_call_src_crankback_handle (<args>));
	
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
				ams_atm_call_src_crankback_blocked_node_handle (tdb_ptr);
					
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
ams_atm_call_src_crankback_blocked_node_handle (PnniT_Djk_TDB* tdb_ptr)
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
	FIN (ams_atm_call_src_crankback_blocked_node_handle (<args>));
	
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
ams_atm_call_src_crankback_restore_links (void)
	{
	int				link_count, num_links;
	PnniT_Link_IG*	link_ig_ptr = OPC_NIL;
	
	/* Reset all of the links marked inactive by crankback	to active */
	FIN (ams_atm_call_src_crankback_restore_links (<args>));
	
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
	void ams_atm_call_src_v3 (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_ams_atm_call_src_v3_init (int * init_block_ptr);
	void _op_ams_atm_call_src_v3_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_ams_atm_call_src_v3_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_ams_atm_call_src_v3_alloc (VosT_Obtype, int);
	void _op_ams_atm_call_src_v3_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
ams_atm_call_src_v3 (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (ams_atm_call_src_v3 ());

		{
		/* Temporary Variables */
		int					call_ref;
		int					dest_addr  = 15;
		int					remote_minor_port;
		char				disp_string [128];
		Packet*				atm_signal_pkptr;
		int					nsap;
		int					calling_party_address;
		int					local_minor_port;
		int					message_type;
		int					vci_value;
		int					vpi_value = 0;
		int					vpi_value_allocated;
		Ici*				if_iciptr;
		AtmT_VC_Desc*		vc_ptr;
		int					intrpt_type;
		int					intrpt_code = OPC_INT_UNDEF;
		Ici*				intrpt_ici;
		Boolean				route_available_flag;
		Boolean				bandwidth_unavailable = OPC_FALSE;
		int					previous_call_status = AMSC_ATM_CALL_STATUS_UNKNOWN;
		Compcode			status = OPC_COMPCODE_FAILURE;
		int					primitive;
		AmsT_Traf_Contract*	traf_contract_ptr;	
		int					AAL_type;
		char*				port_num_str = OPC_NIL;
		char*				output_link_name = OPC_NIL;
		
		Boolean				rev_dir_flag = OPC_FALSE;
		Ici*				aal_parms_iciptr;
		AtmT_AAL_Params*	aal_params_struct_ptr;
		int					port_value = -1;
		int					other_call_ref = -1;
		
		Objid				node_objid;
		AmsT_QoS_Parms*		qos_parms_ptr;
		AtmT_Conn_Type		conn_type;
		AtmT_Port_Desc*     port_desc_ptr;
		double				spvc_reroute_timer;
		
		List*				route_list_ptr = OPC_NIL;
		List*				record_route_lptr = OPC_NIL;
		Boolean				vc_route_status = OPC_FALSE;
		char*				temp_str;
		char*				node_name_str = OPC_NIL;
		Boolean				terminate_process_flag = OPC_FALSE;
		Boolean				max_node_call_count_reached = OPC_FALSE;
		AmsT_Traf_Parms		traf_parms;
		
		/* Variable to monitor if we received a CONNECT	*/
		/* message while waiting for a RELEASE_CMPL.	*/
		Boolean				received_connect_in_rel_req = OPC_FALSE;
		PnniT_DTL*			dtl_stack_ptr = OPC_NIL;
		PnniT_End_Stn_Info*	end_station_addr_map_ptr = OPC_NIL;
		
		/* Crankback */
		Boolean				pnni_reroute = OPC_FALSE;
		char				crankback_msg [50];
		
		/* Preferred Routing	*/
		int					next_node_atm_addr = OPC_INT_UNDEF;
		int					outgoing_port_id;
		Boolean				pref_node_flag = OPC_FALSE;
		AmsT_Pref_Node*		first_node_in_pref_rte;
		Compcode			route_found = OPC_COMPCODE_FAILURE;
		
		/* Reroute on failure	*/
		AtmT_Failure_Info*  failure_info = OPC_NIL;
		/* End of Temporary Variables */


		FSM_ENTER ("ams_atm_call_src_v3")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (INIT) enter executives **/
			FSM_STATE_ENTER_FORCED_NOLABEL (0, "INIT", "ams_atm_call_src_v3 [INIT enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_src_v3 [INIT enter execs]", state0_enter_exec)
				{
				/* A new request has arrived from an AAL to start a new		*/
				/* Virtual Channel Connection.  The call data structures 	*/
				/* must be set up and a request sent out to the ATM network.*/
				
				/* Initialize state variables. 		 */
				ams_atm_call_src_mod_sv_init ();
				
				dyn_rte_protocol = ams_atm_DRP_sim_attr_get (OPC_FALSE);
				
				/* Obtain the pertinent information from the request.	*/
				intrpt_ici = op_intrpt_ici ();
				if (intrpt_ici == OPC_NIL ||
					op_ici_attr_get (intrpt_ici, "atm conn handle", &atm_connection_handle) == OPC_COMPCODE_FAILURE)
					ams_atm_csrc_error ("Unable to read connection information from interrupt ICI", 
										OPC_NIL, OPC_NIL);
				
				ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_CALLED_PARTY_ADDR, &dest_addr);
				ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_CALLED_PARTY_SAP,  &nsap);
				ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_CALLING_PARTY_ADDR,&calling_party_address);
				ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_AAL_TYPE, 		  &AAL_type);
				ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_AAL_HANDLE_ICIPTR, &aal_handle_iciptr);
				ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_AAL_PARAMS_ICIPTR, &aal_parms_iciptr);
				ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_QOS_CLASS, 	  	  &qos_class);
				ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_QOS_PARAMS_PTR, 	  &qos_parms_ptr);
				ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_TRAF_CONTRACT_PTR, &traf_contract_ptr);
				ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_CONN_TYPE, 		  &conn_type);
				ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_VPI_VALUE,		  &vpi_value);
				ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_LOCAL_MINOR_PORT,  &local_minor_port);
				ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_REMOTE_MINOR_PORT, &remote_minor_port);
				
				/* If the VPI value is 1 or greater, then the call setup is 	*/
				/* using a PVP.													*/
				if (vpi_value > 0 && conn_type == AtmC_Conn_Type_SVC)
					{
					pvp_used_for_call_flag = OPC_TRUE;
					
					if (LTRACE_PVP_ACTIVE || LTRACE_ACTIVE)
						{
						sprintf (disp_string, "Using a PVP with VPI value (%d) to setup the call to destination (%d)", vpi_value, dest_addr);
						op_prg_odb_print_major (pid_string,"A call setup is being received.", disp_string, OPC_NIL);
						}
					}
				
				/* Preferred routing */
				pref_route_list_ptr = traf_contract_ptr->pref_rte_list_ptr;
				
				if ((RTE_PROTOCOL_IS_PNNI) && (atm_state_ptr->node_type == AtmC_NNI_Node))
					{
					/* Initialize the notification log */
					pnni_rte_notification_log_init ();
					
					/* Obtain the AtmT_Node_Id representation of this node,	*/
					/* which is used by PNNI to obtain hash table keys		*/
					pnni_sig_node_info_get (node_id, &atm_node_id_ptr, &atm_pg_id_ptr);
					}
				
				/* If the traffic contract does not contain any traffic 		*/
				/* characteristics information, set them to default 			*/ 
				if ((traf_contract_ptr->in_char_name == OPC_NIL) && 
					(traf_contract_ptr->out_char_name == OPC_NIL))
					{
					traf_contract_ptr->in_char_name = (char *) op_prg_mem_alloc ((strlen ("Default") + 1) * sizeof (char));
					strcpy (traf_contract_ptr->in_char_name, "Default");
					
					traf_contract_ptr->out_char_name = (char *) op_prg_mem_alloc ((strlen ("Default") + 1) * sizeof (char));
					strcpy (traf_contract_ptr->out_char_name, "Default");
					}
				
				/* The aal_parms_iciptr carries the AAL parameters from the AAL */
				/* to the ATM mgmt module to be sent to the other side AAL.		*/
				/* If this parameter is NIL, then there is no extra inofrmation */
				/* to be carried to the other side and so set the structure 	*/
				/* to OPC_NIL. The "setup message send" procedure on finding  	*/
				/* the struct is NIL would not set this field in the SETUP 		*/
				/* packet.														*/
				if (aal_parms_iciptr != OPC_NIL)
					{
					/* Convert the aal_params_iciptr from the Ici structure		*/
					/* to the AtmT_AAL_params data structure. This data 		*/
					/* will now be passed along with the signalling packets.	*/
					aal_params_struct_ptr = ams_atm_aal_params_struct_create (aal_parms_iciptr, AAL_type);
					}
				else
					{
					aal_params_struct_ptr = OPC_NIL;
				    }
					
				/* Create a call descriptor data structure for this call.		*/
				call_dsptr = ams_atm_call_add (atm_state_ptr->call_mapping, AMSC_ATM_CALL_REF_NONE);
				
				/* Initialize the current call ref for this call  */
				call_ref = call_dsptr->call_ref; 
				
				/* intialize the retry count to 0, indicating that this is      */
				/* first attempt to set up and connection with the destination  */
				call_dsptr->to_src_retry_count = 0;
				
				/* convert the call ref integer value into a string for tracing purposes.*/
				sprintf (call_ref_trace_str, "ams_atm_call_ref_%d", call_dsptr->call_ref);
				
				sprintf (pvp_call_ref_trace_str, "pvp_call_ref_%d", call_dsptr->call_ref);
				
				if (LTRACE_ACTIVE)
					{
					sprintf (disp_string, "for destination with address (%d).", dest_addr);
					op_prg_odb_print_major (pid_string, 
						"Received AA ESTABLISH Request signal from AAL via ATM Layer module", 
						disp_string, OPC_NIL);
					}
				
				if (LTRACE_CALLREF_ACTIVE)
					{
					sprintf (disp_string, "call with call ref %d/%d added to call list", 
										  call_dsptr->call_ref, call_dsptr->to_dest_retry_count);
					op_prg_odb_print_major (pid_string, disp_string, OPC_NIL);
					}
				
				/* Store this process' handle in the call descriptor	*/
				/* and set other fields within the data structure.		*/
				call_dsptr->prohandle 				= op_pro_self ();
				call_dsptr->dest_atm_addr 			= dest_addr;
				call_dsptr->dest_nsap 				= nsap;
				call_dsptr->qos_desc.the_class 		= qos_class;
				call_dsptr->traf_contract_ptr 		= traf_contract_ptr;
				call_dsptr->AAL_type 				= AAL_type;
				call_dsptr->conn_type				= conn_type;
				call_dsptr->local_minor_port		= local_minor_port;
				call_dsptr->calling_party_address 	= calling_party_address;
				call_dsptr->remote_minor_port		= remote_minor_port;
				
				/* Store the AAL parms received from the application as	*/
				/* the AAL parms would be released on the release of	*/
				/* the connection.										*/
				if (aal_params_struct_ptr != OPC_NIL)
					{
					call_dsptr->aal_params_struct_ptr = aal_params_struct_ptr;
					}
				
				/* Store the qos received from the application as the	*/
				/* qos would be released on the release of the			*/
				/* connection.											*/
				call_dsptr->qos_parms_ptr = qos_parms_ptr;
				
				/* Initialize the VPI/VCI fields of the call ds to UNSET. */
				call_dsptr->to_dest_vpi = AMSC_ATM_VPI_UNSET;
				call_dsptr->to_dest_vci = AMSC_ATM_VCI_UNSET;
				
				/* Store the aal handle provided by the AAL in the call ds.	*/
				call_dsptr->aal_handle_ptr = aal_handle_iciptr;
				call_dsptr->vc_handle_ptr  = op_ici_create ("ams_atm_handle");
				if (call_dsptr->vc_handle_ptr == OPC_NIL ||
					op_ici_attr_set (call_dsptr->vc_handle_ptr, "call desc pointer", call_dsptr) == OPC_COMPCODE_FAILURE)
					{
					ams_atm_csrc_error ("Unable to create or initialize AAL handle ICI.", OPC_NIL, OPC_NIL);
					}
				
				/* Set the VC handle in the connection handle.				*/
				ams_atm_conn_param_set (atm_connection_handle, AMSC_CONN_PARAM_VC_HANDLE_ICIPTR, call_dsptr->vc_handle_ptr);
				
				/* Set the node objid in the connection handle				*/
				ams_atm_conn_param_set (atm_connection_handle, AMSC_CONN_PARAM_CALLING_PARTY_NODE_OBJID, node_id);
				
				/* Check if this node can support another call				*/
				max_node_call_count_reached = ams_atm_max_node_call_count_reached (atm_state_ptr);
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** state (INIT) exit executives **/
			FSM_STATE_EXIT_FORCED (0, "INIT", "ams_atm_call_src_v3 [INIT exit execs]")


			/** state (INIT) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_atm_call_src_v3 [INIT trans conditions]", state0_trans_conds)
			FSM_INIT_COND (CALL_FWD)
			FSM_TEST_COND (!CALL_FWD)
			FSM_TEST_LOGIC ("INIT")
			FSM_PROFILE_SECTION_OUT (state0_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 8, state8_enter_exec, ;, "CALL_FWD", "", "INIT", "Call Route", "tr_74", "ams_atm_call_src_v3 [INIT -> Call Route : CALL_FWD / ]")
				FSM_CASE_TRANSIT (1, 6, state6_enter_exec, ;, "!CALL_FWD", "", "INIT", "reject call", "tr_119", "ams_atm_call_src_v3 [INIT -> reject call : !CALL_FWD / ]")
				}
				/*---------------------------------------------------------*/



			/** state (Call Initiated (1)) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "Call Initiated (1)", state1_enter_exec, "ams_atm_call_src_v3 [Call Initiated (1) enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_src_v3 [Call Initiated (1) enter execs]", state1_enter_exec)
				{
				/* Create a list to store the nodes traversed	*/
				/* by the setup message. This is done so that 	*/
				/* we can print out the route information of	*/
				/* all the nodes traversed.						*/
				vc_route_status = ams_atm_vc_rte_sim_attr_get (OPC_FALSE);
				
				if ((route_report == OPC_TRUE) || (vc_route_status == OPC_TRUE) ||
					(ams_atm_vc_routes_export_get () == OPC_TRUE))
					{
					route_list_ptr = op_prg_list_create ();
					
					/* Insert the name of the node into the route info list	*/
					temp_str = (char *) op_prg_mem_alloc (128 * sizeof (char));
					
					if (!strcmp (atm_connection_handle->ingress_port_name, "Unassigned"))
						{
						sprintf (temp_str, "%s:N/A:%s:%d:%d", node_name, 
									ams_atm_obtain_port_name_from_int_port (atm_state_ptr, call_dsptr->to_dest_port),
									atm_connection_handle->ingress_vpi, atm_connection_handle->ingress_vci);
						op_prg_list_insert (route_list_ptr, temp_str, OPC_LISTPOS_TAIL);
						}
					else
						{
						sprintf (temp_str, "%s:N/A:%s:%d:%d", node_name, atm_connection_handle->ingress_port_name,
									atm_connection_handle->ingress_vpi, atm_connection_handle->ingress_vci);
						op_prg_list_insert (route_list_ptr, temp_str, OPC_LISTPOS_TAIL);
						}
					}
				else
					{
					route_list_ptr = OPC_NIL;
					}
				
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
				
				/* Check whether the record routes option	*/
				/* is enabled. If so, collect the routes	*/
				/* taken by the VC's. By default, the 		*/
				/* record routes option is enabled			*/
				if (ams_atm_record_routes_get () == OPC_TRUE)
					{
					/* Record the route of nodes and links	*/
					/* traversed by the connection. This is	*/
					/* recorded in the path display format	*/
					/* if the record route option is enabled*/
					record_route_lptr = op_prg_list_create ();
					
					/* Insert the source node name	*/
					node_name_str = (char *) op_prg_mem_alloc ((strlen (node_name) + 1) * sizeof (char));
					strcpy (node_name_str, node_name);
					op_prg_list_insert (record_route_lptr, node_name_str, OPC_LISTPOS_TAIL);
					
					/* Insert the node name	of the first node */
					node_name_str = (char *) op_prg_mem_alloc ((strlen (node_name) + 1) * sizeof (char));
					strcpy (node_name_str, node_name);
					op_prg_list_insert (record_route_lptr, node_name_str, OPC_LISTPOS_TAIL);
					
					/* Insert the outgoing link name	*/
					output_link_name = ams_atm_link_name_get (atm_state_ptr, call_dsptr->to_dest_port);
					op_prg_list_insert (record_route_lptr, output_link_name, OPC_LISTPOS_TAIL);
					}
				else
					record_route_lptr = OPC_NIL;
				
					
				/* Send a setup packet to the next node. */
				INSTALL_TRACE (tr_info);
				ams_atm_setup_message_send (&tr_info, conn_handle_ptr [call_dsptr->to_dest_port], call_dsptr->call_ref, 
											call_dsptr->to_dest_retry_count, call_dsptr->to_dest_port, call_dsptr->to_dest_vpi, 
											call_dsptr->to_dest_vci, OPC_TRUE, call_dsptr->traf_contract_ptr, call_dsptr->dest_atm_addr,
											call_dsptr->dest_nsap, call_dsptr->remote_minor_port, call_dsptr->calling_party_address, 
											call_dsptr->local_minor_port, call_dsptr->qos_desc.the_class, 
											call_dsptr->AAL_type, call_dsptr->aal_params_struct_ptr, call_dsptr->qos_parms_ptr, 
											node_id, call_dsptr->conn_type, dtl_stack_ptr, route_list_ptr, record_route_lptr, 
											atm_connection_handle->calling_party_node_id, atm_connection_handle->called_party_node_id, 
											atm_connection_handle->egress_port_name, atm_connection_handle->egress_vpi, 
											atm_connection_handle->egress_vci);
				
				/* Start the T303 timer and increment the counter. */
				T303_evhandle = ams_atm_timer_schedule (&tr_info, AMSC_ATM_TIMER_T303);
				T303_count++;
				
				/* Set the call status. */
				call_dsptr->status = AMSC_ATM_CALL_STATUS_CALL_INIT;
				
				/* Reset the flag to reroute on crankback	*/
				reroute_on_crankback = OPC_FALSE;
				}
				FSM_PROFILE_SECTION_OUT (state1_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"ams_atm_call_src_v3")


			/** state (Call Initiated (1)) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "Call Initiated (1)", "ams_atm_call_src_v3 [Call Initiated (1) exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_src_v3 [Call Initiated (1) exit execs]", state1_exit_exec)
				{
				/* This state expects one of several events to occur: 	*/
				/* 1. T303 timer expiration.							*/
				/* 2. Call proceeding message.							*/
				/* 3. Connect message.									*/
				/* 4. Release complete message.							*/
				
				/* Determine what caused the process to wake up. */
				intrpt_type = op_intrpt_type ();
				
				/* If the event is a timer expiration, handle the timer. */
				if (ATM_TIMER)
					{
					/* Verify that this is the T303 timer. */
					intrpt_code = op_intrpt_code ();
					if (intrpt_code != AMSC_ATM_TIMER_T303)
						ams_atm_protocol_violation ("Timer other than T303 expired.");
					}
				else
					{
					/* This must be a stream interrupt.  Obtain the	*/
					/* signal packet and the message type.			*/
				
					/* Obtain the signalling packet pointer. */
					atm_signal_pkptr = (Packet*) op_pro_argmem_access ();
					if (atm_signal_pkptr == OPC_NIL)
						ams_atm_csrc_error ("Unable to get signal packet from parent memory.", OPC_NIL, OPC_NIL);
				
					/* Obtain the pertinent information stored	*/
					/* within the signalling packet.			*/
					if (op_pk_nfd_get (atm_signal_pkptr, "call reference", &call_ref)     == OPC_COMPCODE_FAILURE ||
						op_pk_nfd_get (atm_signal_pkptr, "message type",   &message_type) == OPC_COMPCODE_FAILURE)
						{
						ams_atm_csrc_error ("Unable to get information from signal packet.", OPC_NIL, OPC_NIL);
						}
				
					/* Verify that the call reference value is valid. */
					if (call_ref != call_dsptr->call_ref)
						ams_atm_protocol_violation ("Call reference value in message is not valid.");
				
					/* Cancel the T303 timer. */
					INSTALL_TRACE (tr_info);
					ams_atm_timer_cancel (&tr_info, AMSC_ATM_TIMER_T303, T303_evhandle);
					}
				}
				FSM_PROFILE_SECTION_OUT (state1_exit_exec)


			/** state (Call Initiated (1)) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_atm_call_src_v3 [Call Initiated (1) trans conditions]", state1_trans_conds)
			FSM_INIT_COND (T303_FIRST_EXP)
			FSM_TEST_COND (T303_SECOND_EXP)
			FSM_TEST_COND (ATM_RELEASE_CMPL)
			FSM_TEST_COND (ATM_CONNECT || ATM_CALL_PROC)
			FSM_TEST_LOGIC ("Call Initiated (1)")
			FSM_PROFILE_SECTION_OUT (state1_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 1, state1_enter_exec, ;, "T303_FIRST_EXP", "", "Call Initiated (1)", "Call Initiated (1)", "tr_78", "ams_atm_call_src_v3 [Call Initiated (1) -> Call Initiated (1) : T303_FIRST_EXP / ]")
				FSM_CASE_TRANSIT (1, 6, state6_enter_exec, ;, "T303_SECOND_EXP", "", "Call Initiated (1)", "reject call", "tr_86", "ams_atm_call_src_v3 [Call Initiated (1) -> reject call : T303_SECOND_EXP / ]")
				FSM_CASE_TRANSIT (2, 9, state9_enter_exec, ;, "ATM_RELEASE_CMPL", "", "Call Initiated (1)", "release cmpl", "tr_97", "ams_atm_call_src_v3 [Call Initiated (1) -> release cmpl : ATM_RELEASE_CMPL / ]")
				FSM_CASE_TRANSIT (3, 10, state10_enter_exec, ;, "ATM_CONNECT || ATM_CALL_PROC", "", "Call Initiated (1)", "call alloc", "tr_104", "ams_atm_call_src_v3 [Call Initiated (1) -> call alloc : ATM_CONNECT || ATM_CALL_PROC / ]")
				}
				/*---------------------------------------------------------*/



			/** state (Outgoing Call Proceeding (3)) enter executives **/
			FSM_STATE_ENTER_UNFORCED (2, "Outgoing Call Proceeding (3)", state2_enter_exec, "ams_atm_call_src_v3 [Outgoing Call Proceeding (3) enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_src_v3 [Outgoing Call Proceeding (3) enter execs]", state2_enter_exec)
				{
				/* This state handles a "call proceeding" message.  */
				if (LTRACE_ACTIVE)
					{
					sprintf (disp_string, 
						"CALL PROCEEDING message from network for call with reference # = %d/%d.", 
						call_dsptr->call_ref, call_dsptr->to_dest_retry_count);
					op_prg_odb_print_major (pid_string, "Received CELL from ATM Translation module.", 
						disp_string, OPC_NIL);
					}
				
				/* Start the T310 timer. */
				INSTALL_TRACE (tr_info);
				T310_evhandle = ams_atm_timer_schedule (&tr_info, AMSC_ATM_TIMER_T310);
				
				/* Set the call status. */
				call_dsptr->status = AMSC_ATM_CALL_STATUS_OUT_CALL_PROC;
				}
				FSM_PROFILE_SECTION_OUT (state2_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (5,"ams_atm_call_src_v3")


			/** state (Outgoing Call Proceeding (3)) exit executives **/
			FSM_STATE_EXIT_UNFORCED (2, "Outgoing Call Proceeding (3)", "ams_atm_call_src_v3 [Outgoing Call Proceeding (3) exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_src_v3 [Outgoing Call Proceeding (3) exit execs]", state2_exit_exec)
				{
				/* This state expects one of several events to occur: 	*/
				/* 1. T310 timer expiration.							*/
				/* 2. Connect message.									*/
				/* 3. Release message.									*/
				/* 4. Release complete message 							*/
				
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
				
					/* Set the cause value for the 'release' message.	*/
					cause_value = AMSC_ATM_REL_CAUSE_TIMER_EXP;
				
					/* Set the boolean rel_requested_due_to_310_expiry	*/
					/* to be OPC_TRUE.									*/
					rel_requested_due_to_310_expiry = OPC_TRUE;
				
					/* The transition conditions will cause the process	*/
					/* to go to the "Release Request (11)" state which	*/
					/* will send a release message.						*/
					}
				else
					{
					/* This must be a stream interrupt.  Obtain the	*/
					/* signal packet and the message type.			*/
				
					/* Obtain the signalling packet pointer. */
					atm_signal_pkptr = (Packet*) op_pro_argmem_access ();
				 	if (atm_signal_pkptr == OPC_NIL)
						ams_atm_csrc_error ("Unable to get signal packet from parent memory.",
							OPC_NIL, OPC_NIL);
				
					/* Obtain the pertinent information stored	*/
					/* within the signalling packet.			*/
					if (op_pk_nfd_get (atm_signal_pkptr, "call reference", &call_ref)     == OPC_COMPCODE_FAILURE ||
						op_pk_nfd_get (atm_signal_pkptr, "message type",   &message_type) == OPC_COMPCODE_FAILURE)
						{
						ams_atm_csrc_error ("Unable to get information from signal packet.", OPC_NIL, OPC_NIL);
						}
				
					/* Verify that the call reference value is valid. */
					if (call_ref != call_dsptr->call_ref)
						ams_atm_protocol_violation ("Call reference value in message is not valid.");
				
					/* Destroy the signaling packet if it is a CONNECT message. */
					if (message_type == AMSC_ATM_TYPE_CONNECT)
						{
						/* Obtain the destination node object ID from CONNECT message */
						if (op_pk_nfd_get (atm_signal_pkptr, "dest node objid", &node_objid) == OPC_COMPCODE_FAILURE)
							{
							ams_atm_csrc_error ("Unable to get destination node objid from CONNECT packet.", OPC_NIL, OPC_NIL);
							}	
					
						/* Set the value of destn node objid in the connection handle */
						ams_atm_conn_param_set (atm_connection_handle, AMSC_CONN_PARAM_CALLED_PARTY_NODE_OBJID, node_objid);
						
						op_pk_destroy (atm_signal_pkptr);
						}
				
					/* Cancel the T310 timer. */
					INSTALL_TRACE (tr_info);
					ams_atm_timer_cancel (&tr_info, AMSC_ATM_TIMER_T310, T310_evhandle);
					}
				}
				FSM_PROFILE_SECTION_OUT (state2_exit_exec)


			/** state (Outgoing Call Proceeding (3)) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_atm_call_src_v3 [Outgoing Call Proceeding (3) trans conditions]", state2_trans_conds)
			FSM_INIT_COND (ATM_CONNECT)
			FSM_TEST_COND (T310_EXP)
			FSM_TEST_COND (ATM_RELEASE)
			FSM_TEST_COND (ATM_RELEASE_CMPL)
			FSM_TEST_LOGIC ("Outgoing Call Proceeding (3)")
			FSM_PROFILE_SECTION_OUT (state2_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 3, state3_enter_exec, ;, "ATM_CONNECT", "", "Outgoing Call Proceeding (3)", "Active", "tr_79", "ams_atm_call_src_v3 [Outgoing Call Proceeding (3) -> Active : ATM_CONNECT / ]")
				FSM_CASE_TRANSIT (1, 4, state4_enter_exec, ;, "T310_EXP", "", "Outgoing Call Proceeding (3)", "Release Request (11)", "tr_80", "ams_atm_call_src_v3 [Outgoing Call Proceeding (3) -> Release Request (11) : T310_EXP / ]")
				FSM_CASE_TRANSIT (2, 5, state5_enter_exec, ;, "ATM_RELEASE", "", "Outgoing Call Proceeding (3)", "Release Indication (12)", "tr_91", "ams_atm_call_src_v3 [Outgoing Call Proceeding (3) -> Release Indication (12) : ATM_RELEASE / ]")
				FSM_CASE_TRANSIT (3, 9, state9_enter_exec, ;, "ATM_RELEASE_CMPL", "", "Outgoing Call Proceeding (3)", "release cmpl", "tr_102", "ams_atm_call_src_v3 [Outgoing Call Proceeding (3) -> release cmpl : ATM_RELEASE_CMPL / ]")
				}
				/*---------------------------------------------------------*/



			/** state (Active) enter executives **/
			FSM_STATE_ENTER_UNFORCED (3, "Active", state3_enter_exec, "ams_atm_call_src_v3 [Active enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_src_v3 [Active enter execs]", state3_enter_exec)
				{
				/* This state handles a "connect" message.  */
				if (LTRACE_ACTIVE)
					{
					sprintf (disp_string, 
						"CONNECT message from network for call with reference # = %d/%d.", 
						call_ref, call_dsptr->to_dest_retry_count);
					op_prg_odb_print_major (pid_string, "Received CELL from ATM Translation module.", 
						disp_string, OPC_NIL);
					}
				
				/* If the status of the call is not ACTIVE, then send	*/
				/* the connect information to the AAL.  If the status	*/
				/* is CONNECT, then a duplicate connect has been recv'd	*/
				/* and the connect information has already been sent to	*/
				/* the AAL.  In that case, just send another connect 	*/
				/* ack message.											*/
				if (call_dsptr->status != AMSC_ATM_CALL_STATUS_ACTIVE)
					{
					/* The connect message is destined for this node. 	*/
					/* Set up the call indication ICI for the AAL.		*/
				
					if (LTRACE_ACTIVE)
						{
						op_prg_odb_print_major (pid_string, 
							"Sending AA ESTABLISH Confirm signal to ATM Layer module,",
							"which will forward the signal to the AAL module.", OPC_NIL);
						}
				
					/* Set the VPI, VCI and PORT values in the connection 	*/
					/* handle before sending the conformation to the 		*/
					/* application											*/
					ams_atm_conn_param_set (atm_connection_handle, AMSC_CONN_PARAM_PORT_VALUE, call_dsptr->to_dest_port);
					ams_atm_conn_param_set (atm_connection_handle, AMSC_CONN_PARAM_VPI_VALUE, call_dsptr->to_dest_vpi);
					ams_atm_conn_param_set (atm_connection_handle, AMSC_CONN_PARAM_VCI_VALUE, call_dsptr->to_dest_vci);
				
					/* Notify the application layer	through call control	*/
					ams_atm_cc_notify (atm_connection_handle, AMSC_SETUP_Con);
					}
				
				/* Create, initialize and send "connect ack" message to	*/
				/* the previous node, which send the "connect" message.	*/
				INSTALL_TRACE (tr_info);
				ams_atm_connect_ack_message_send (&tr_info, conn_handle_ptr [call_dsptr->to_dest_port], call_ref, 
												  call_dsptr->to_dest_retry_count, call_dsptr->to_dest_port);
				
				/* Set the call status. */
				call_dsptr->status = AMSC_ATM_CALL_STATUS_ACTIVE;
				
				/* Reset the number of attempt to reroute the SPVC	*/
				num_spvc_reroute_attempts = 0;
				
				/* The call is active. Do not attempt	*/
				/* to reroute unless there is a failure	*/
				reroute_on_failure = OPC_FALSE;
				}
				FSM_PROFILE_SECTION_OUT (state3_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (7,"ams_atm_call_src_v3")


			/** state (Active) exit executives **/
			FSM_STATE_EXIT_UNFORCED (3, "Active", "ams_atm_call_src_v3 [Active exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_src_v3 [Active exit execs]", state3_exit_exec)
				{
				/* This state expects one of several events to occur: 	*/
				/* 1. AAL end request.									*/
				/* 2. Release message.									*/
				
				/* Determine what caused the process to wake up. */
				intrpt_type = op_intrpt_type ();
				intrpt_code = op_intrpt_code ();
				
				/* If the event is an AAL interrupt, handle the request. */
				if (AAL_INTRPT && !FAILURE_EVENT)
					{
					/* Obtain the AA primitive and verify its validity. */
					if_iciptr = op_intrpt_ici ();
					if (if_iciptr == OPC_NIL ||
						op_ici_attr_get (if_iciptr, "primitive", &primitive) == OPC_COMPCODE_FAILURE)
						{
						ams_atm_csrc_error ("Unable to get primitive from ICI.", OPC_NIL, OPC_NIL);
						}
				
					if (primitive == AMSC_AA_RELEASE_Ind)
						{
						if (LTRACE_ACTIVE)
							{
							op_prg_odb_print_major (pid_string, 
								"Received RELEASE Indication from AAL (SSCOP) via call control.", OPC_NIL);
							}
						}
					
					else if (primitive == AMSC_RELEASE_Req)
						{
						if (LTRACE_ACTIVE)
							{
							op_prg_odb_print_major (pid_string, 
								"Received RELEASE Request signal from Application.", OPC_NIL);
							}
						}
					else
						ams_atm_protocol_violation ("Received unexpected signal, expected RELEASE request.");
				
					/* Set the cause value that will go into the 		*/
					/* 'release' message.								*/
					cause_value = AMSC_ATM_REL_CAUSE_NORMAL;
				
					/* The transition conditions will cause the process	*/
					/* to go to the "Release Request (11)" state which	*/
					/* will send a release message.						*/
					
					}
				else if (FAILURE_EVENT)
					{
					failure_info = (AtmT_Failure_Info*) op_pro_argmem_access ();
				
					cause_value = failure_info->cause_val;
				
					/* Decrement if the call count if the call is valid	*/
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
						
					/* Set the Reroute flag to TRUE	*/
					reroute_on_failure = OPC_TRUE;
					
					/* Reset the call field values.					*/
					call_dsptr->to_dest_port = AMSC_ATM_PORT_UNSET;
					call_dsptr->to_dest_vpi  = AMSC_ATM_VPI_UNSET;
					call_dsptr->to_dest_vci  = AMSC_ATM_VCI_UNSET;
					
					/* Increment the retry count in call description */
					/* data structure.                               */
					call_dsptr->to_dest_retry_count++;
						
					if (RTE_PROTOCOL_IS_PNNI)
						{
						/* Interrupt the pnni module indicating change in bandwidth allocation	*/ 
						ams_atm_call_src_pnni_module_intrpt (call_dsptr->to_dest_port, call_dsptr->qos_desc.the_class);
						}
					}
				else
					{
					/* This must be a stream interrupt.  Obtain the	*/
					/* signal packet and the message type.			*/
				
					/* Obtain the signalling packet pointer. */
					atm_signal_pkptr = (Packet*) op_pro_argmem_access ();
					if (atm_signal_pkptr == OPC_NIL)
						ams_atm_csrc_error ("Unable to get signal packet pointer from parent memory.",
							OPC_NIL, OPC_NIL);
				
					/* Obtain the pertinent information stored	*/
					/* within the signalling packet.			*/
					if (op_pk_nfd_get (atm_signal_pkptr, "call reference", &call_ref) == OPC_COMPCODE_FAILURE ||
						op_pk_nfd_get (atm_signal_pkptr, "message type", &message_type) == OPC_COMPCODE_FAILURE ||
						op_pk_nfd_get (atm_signal_pkptr, "cause", &cause_value) == OPC_COMPCODE_FAILURE)
						{
						ams_atm_csrc_error ("Unable to get information from signal packet.", OPC_NIL, OPC_NIL);
						}
					
					/* Verify that the call reference value is valid. */
					if (call_ref != call_dsptr->call_ref)
						ams_atm_protocol_violation ("Call reference value in message is not valid.");
					}
				}
				FSM_PROFILE_SECTION_OUT (state3_exit_exec)


			/** state (Active) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_atm_call_src_v3 [Active trans conditions]", state3_trans_conds)
			FSM_INIT_COND (ATM_RELEASE_REQ)
			FSM_TEST_COND (ATM_RELEASE || AA_RELEASE_IND)
			FSM_TEST_COND (ATM_RELEASE_CMPL)
			FSM_TEST_COND (FAILURE_EVENT && !CALLING_SWITCH)
			FSM_TEST_COND (FAILURE_EVENT && CALLING_SWITCH)
			FSM_TEST_LOGIC ("Active")
			FSM_PROFILE_SECTION_OUT (state3_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 4, state4_enter_exec, ;, "ATM_RELEASE_REQ", "", "Active", "Release Request (11)", "tr_82", "ams_atm_call_src_v3 [Active -> Release Request (11) : ATM_RELEASE_REQ / ]")
				FSM_CASE_TRANSIT (1, 5, state5_enter_exec, ;, "ATM_RELEASE || AA_RELEASE_IND", "", "Active", "Release Indication (12)", "tr_83", "ams_atm_call_src_v3 [Active -> Release Indication (12) : ATM_RELEASE || AA_RELEASE_IND / ]")
				FSM_CASE_TRANSIT (2, 9, state9_enter_exec, ;, "ATM_RELEASE_CMPL", "", "Active", "release cmpl", "tr_98", "ams_atm_call_src_v3 [Active -> release cmpl : ATM_RELEASE_CMPL / ]")
				FSM_CASE_TRANSIT (3, 7, state7_enter_exec, ;, "FAILURE_EVENT && !CALLING_SWITCH", "", "Active", "NULL", "tr_133", "ams_atm_call_src_v3 [Active -> NULL : FAILURE_EVENT && !CALLING_SWITCH / ]")
				FSM_CASE_TRANSIT (4, 11, state11_enter_exec, ;, "FAILURE_EVENT && CALLING_SWITCH", "", "Active", "retry_on_failure", "tr_134", "ams_atm_call_src_v3 [Active -> retry_on_failure : FAILURE_EVENT && CALLING_SWITCH / ]")
				}
				/*---------------------------------------------------------*/



			/** state (Release Request (11)) enter executives **/
			FSM_STATE_ENTER_UNFORCED (4, "Release Request (11)", state4_enter_exec, "ams_atm_call_src_v3 [Release Request (11) enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_src_v3 [Release Request (11) enter execs]", state4_enter_exec)
				{
				/* This state sends a release message. However,	*/
				/* if this state was enetered due to the		*/
				/* reception of a CONNECT message while			*/
				/* awaiting a RELEASE_CMPL, do not send the 	*/
				/* RELEASE message.		 						*/
				if (received_connect_in_rel_req != OPC_TRUE)
					{
					INSTALL_TRACE (tr_info);
					ams_atm_release_message_send (&tr_info, conn_handle_ptr [call_dsptr->to_dest_port],
												  call_dsptr->call_ref, call_dsptr->to_dest_retry_count,
												  call_dsptr->to_dest_port, cause_value);
				
					/* Start the T308 timer and increment	*/
					/* the counter. 						*/
					T308_evhandle = ams_atm_timer_schedule (&tr_info, AMSC_ATM_TIMER_T308);
					T308_count++;
				
					/* Set the call status. 				*/
					call_dsptr->status = AMSC_ATM_CALL_STATUS_REL_REQUEST;
					}
				
				}
				FSM_PROFILE_SECTION_OUT (state4_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (9,"ams_atm_call_src_v3")


			/** state (Release Request (11)) exit executives **/
			FSM_STATE_EXIT_UNFORCED (4, "Release Request (11)", "ams_atm_call_src_v3 [Release Request (11) exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_src_v3 [Release Request (11) exit execs]", state4_exit_exec)
				{
				/* This state expects one of several events to occur: 	*/
				/* 1. T308 timer expiration.							*/
				/* 2. Release message.									*/
				/* 3. Release complete message.							*/
				/* 4. Connect message (to be ignored.)					*/
				
				/* Determine what caused the process to wake up.		*/
				intrpt_type = op_intrpt_type ();
				
				/* If the event is a timer expiration, handle the timer */
				if (ATM_TIMER)
					{
					/* Verify that this is the T308 timer.				*/
					intrpt_code = op_intrpt_code ();
					if (intrpt_code != AMSC_ATM_TIMER_T308)
						ams_atm_protocol_violation ("Timer other than T308 expired.");
					}
				else
					{
					/* This must be a stream interrupt.  Obtain the		*/
					/* signal packet and the message type.				*/
				
					/* Obtain the signalling packet pointer.			*/
					atm_signal_pkptr = (Packet*) op_pro_argmem_access ();
					if (atm_signal_pkptr == OPC_NIL)
						ams_atm_csrc_error ("Unable to get signal packet from parent memory.", OPC_NIL, OPC_NIL);
				
					/* Obtain the pertinent information stored within	*/
					/* the signalling packet.							*/
					if (op_pk_nfd_get (atm_signal_pkptr, "call reference", &call_ref)     == OPC_COMPCODE_FAILURE ||
						op_pk_nfd_get (atm_signal_pkptr, "message type",   &message_type) == OPC_COMPCODE_FAILURE)
						{
						ams_atm_csrc_error ("Unable to get information from signal packet.", OPC_NIL, OPC_NIL);
						}
				
					/* Destroy the signalling packet. */
					op_pk_destroy (atm_signal_pkptr);
					
					/*	Based on the "message type" of the received		*/
					/*	ATM cell, determine the next transition.		*/
					if (message_type == AMSC_ATM_TYPE_CONNECT)
						{
						/* A "connect" indication has been received.	*/
						/* However, this connection process is awaiting	*/
						/* a "release" as it found the assigned VPI/VCI	*/
						/* value unacceptable. Ignore this message and	*/
						/* transition back to the same state.			*/
						received_connect_in_rel_req = OPC_TRUE;
				
						/* Print debugging statements.					*/
						if (LTRACE_ACTIVE)
							{
							op_prg_odb_print_major (pid_string, 
								"Received CONNECT message.  Ignoring it as", "a RELEASE CMPL message is being awaited.", OPC_NIL);
							}
						}
				
					/* If the message is not a CONNECT, it could be		*/
					/* either a RELEASE or RELEASE_COMPLETE. A release	*/
					/* complete message could be received in response 	*/
					/* any release message sent out by this signaling	*/
					/* entity. If a Release message is received it could*/
					/* be a case of clear collision where both the		*/
					/* communicating entities will are trying to release*/
					/* the connection at the same time. In such a case 	*/
					/* the release message will be treated as Release	*/
					/* Complete and the corresponding actions taken.	*/
					else if (message_type == AMSC_ATM_TYPE_RELEASE_CMPL ||
							 message_type == AMSC_ATM_TYPE_RELEASE)
						{
						/* Verify that the call reference value is valid.	*/
						if (call_ref != call_dsptr->call_ref)
							ams_atm_protocol_violation ("Call reference value in message is not valid.");
				
						/* Cancel the T308 timer. 							*/
						INSTALL_TRACE (tr_info);
						ams_atm_timer_cancel (&tr_info, AMSC_ATM_TIMER_T308, T308_evhandle);
				
						
						/* Send the appropriate signal to the AAL module 	*/
						/* If release was requested due to 310 timer expiry */
						/* send a release indication to the AAL layer, as   */
						/* AAL was never sent a Establish confirm signal.	*/
						/* But, if the release complete is for a release    */
						/* request originated by the AAL module, send the   */
						/* AAL layer a Relase Confirm signal.				*/
						if (rel_requested_due_to_310_expiry == OPC_TRUE)
							{
							/* It was not possible to route the call.  Send the 	*/
							/* rejection indication to the AAL.						*/
				
							if (LTRACE_ACTIVE)
								{
								op_prg_odb_print_major (pid_string, 
									"Sending RELEASE Indication signal to Call Control,",
									"which will forward the signal to the Application module.", OPC_NIL);
								}
				
							/* Set up the call indication ICI for the AAL.	*/
							ams_atm_cc_notify (atm_connection_handle, AMSC_RELEASE_Ind);
							}
						else
							{
							/* The release complete was received in 	*/
							/* to a release request generated by the	*/
							/* application layer. Forward a release		*/
							/* confirm to the application layer.		*/
							if (LTRACE_ACTIVE)
								{
								op_prg_odb_print_major (pid_string, 
									"Sending AA RELEASE Confirm signal to Call Control,",
									"which will forward the signal to the Application module.", OPC_NIL);
								}
				
							/* Send a 'release confirm' signal to the AAL. */
							ams_atm_cc_notify (atm_connection_handle, AMSC_RELEASE_Con);
							}
						}
					}
				}
				FSM_PROFILE_SECTION_OUT (state4_exit_exec)


			/** state (Release Request (11)) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_atm_call_src_v3 [Release Request (11) trans conditions]", state4_trans_conds)
			FSM_INIT_COND (T308_FIRST_EXP || ATM_CONNECT)
			FSM_TEST_COND (T308_SECOND_EXP || ATM_REL_ANY)
			FSM_TEST_LOGIC ("Release Request (11)")
			FSM_PROFILE_SECTION_OUT (state4_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 4, state4_enter_exec, ;, "T308_FIRST_EXP || ATM_CONNECT", "", "Release Request (11)", "Release Request (11)", "tr_84", "ams_atm_call_src_v3 [Release Request (11) -> Release Request (11) : T308_FIRST_EXP || ATM_CONNECT / ]")
				FSM_CASE_TRANSIT (1, 7, state7_enter_exec, ;, "T308_SECOND_EXP || ATM_REL_ANY", "", "Release Request (11)", "NULL", "tr_89", "ams_atm_call_src_v3 [Release Request (11) -> NULL : T308_SECOND_EXP || ATM_REL_ANY / ]")
				}
				/*---------------------------------------------------------*/



			/** state (Release Indication (12)) enter executives **/
			FSM_STATE_ENTER_FORCED (5, "Release Indication (12)", state5_enter_exec, "ams_atm_call_src_v3 [Release Indication (12) enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_src_v3 [Release Indication (12) enter execs]", state5_enter_exec)
				{
				/* This state is attained if this process received a Release message */
				/* from the network or AA_Release_Ind from the AAL layer.			 */
				
				if (ATM_RELEASE)
					{
					/* This state handles a "release" message.  */
					if (LTRACE_ACTIVE)
						{
						sprintf (disp_string, "RELEASE message from network for call with reference # = %d/%d.", 
											call_ref, call_dsptr->to_dest_retry_count);
						op_prg_odb_print_major (pid_string, "Received CELL from ATM Translation module.", 
							disp_string, OPC_NIL);
						}
				
					/* Obtain the cause value from the 'release' message. */
					if (op_pk_nfd_get (atm_signal_pkptr, "cause", &cause_value) == OPC_COMPCODE_FAILURE)
						ams_atm_csrc_error ("Unable to get cause value from release message.", OPC_NIL, OPC_NIL);
				
					/* Destroy the signalling packet. */
					op_pk_destroy (atm_signal_pkptr);
				
					/* Send a "release complete" message to the previous	*/
					/* node.  												*/
					INSTALL_TRACE (tr_info);
					ams_atm_release_complete_message_send (&tr_info, conn_handle_ptr [call_dsptr->to_dest_port], 
															call_dsptr->call_ref, call_dsptr->to_dest_retry_count, 
															call_dsptr->to_dest_port, cause_value, OPC_NIL);
				
					/* Store the previous call state value. */
					previous_call_status = call_dsptr->status;
					}
				
				/* Notify the Application process that of the call END. */
				if (LTRACE_ACTIVE)
					{
					op_prg_odb_print_major (pid_string, 
						"Sending RELEASE Indication signal to Call Control,",
						"which will forward the signal to the Application.", OPC_NIL);
					}
				
				ams_atm_cc_notify (atm_connection_handle, AMSC_RELEASE_Ind);
					
				/* Set the call status. */
				call_dsptr->status = AMSC_ATM_CALL_STATUS_REL_INDICATION;
					
				}
				FSM_PROFILE_SECTION_OUT (state5_enter_exec)

			/** state (Release Indication (12)) exit executives **/
			FSM_STATE_EXIT_FORCED (5, "Release Indication (12)", "ams_atm_call_src_v3 [Release Indication (12) exit execs]")


			/** state (Release Indication (12)) transition processing **/
			FSM_TRANSIT_FORCE (7, state7_enter_exec, ;, "default", "", "Release Indication (12)", "NULL", "tr_100", "ams_atm_call_src_v3 [Release Indication (12) -> NULL : default / ]")
				/*---------------------------------------------------------*/



			/** state (reject call) enter executives **/
			FSM_STATE_ENTER_FORCED (6, "reject call", state6_enter_exec, "ams_atm_call_src_v3 [reject call enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_src_v3 [reject call enter execs]", state6_enter_exec)
				{
				/* It was not possible to route the call.  Send the 	*/
				/* rejection indication to the AAL.						*/
				
				if (call_dsptr != OPC_NIL)
					if ((!CALLING_SWITCH) && (cause_value != AMSC_ATM_REL_CAUSE_FAILURE))
						ams_atm_call_failure_release_cause_update (call_ref, AMSC_ATM_REL_CAUSE_NO_ROUTE);
				
				/* Log a message in the simulation notification log		*/
				if ((bandwidth_unavailable == OPC_TRUE) && (call_dsptr->dest_atm_addr == -1))
					{
					ams_atm_invalid_dest_log_write (my_id);
					}
				else
					{
					/* Obtain the name of the node with the requested ATM address */
					node_objid = ams_atm_call_src_obtain_node_objid (call_dsptr->dest_atm_addr);
				
					if (node_objid == OPC_OBJID_INVALID)
						{
						/* This is not a valid destination.				*/
						ams_atm_invalid_dest_log_write (my_id);
						}
					else
						{
						ams_atm_cannot_route_call_log_write (call_dsptr->dest_atm_addr, qos_class, 
							my_id, node_objid, call_dsptr->traf_contract_ptr->connection_name);
						}
					}
				
				if (LTRACE_ACTIVE)
					{
					op_prg_odb_print_major (pid_string, 
						"Sending RELEASE Indication signal to Call Control,",
						"which will forward the signal to the Application.", OPC_NIL);
					}
				ams_atm_cc_notify (atm_connection_handle, AMSC_RELEASE_Ind); 
				
				/* Now also send a Release Complete message to the node indentified as the next node for */
				/* the call. Sending this message is not needed per the UNI standards. But we need this */
				/* message to make sure that the other side frees up the VPI and VCI allocated for the  */
				/* call, before this node could send out the next setup reusing the VPI/VCI which will  */
				/* be freed when this call enters the NULL state.                                       */
				if (intrpt_code == AMSC_ATM_TIMER_T303)
					{
				    INSTALL_TRACE (tr_info);
				    /* Set the cause value for the 'release' message.   */
				    cause_value = AMSC_ATM_REL_CAUSE_TIMER_EXP;
				    ams_atm_release_complete_message_send (&tr_info, conn_handle_ptr [call_dsptr->to_dest_port],
				    										call_dsptr->call_ref, call_dsptr->to_dest_retry_count, 
															call_dsptr->to_dest_port, cause_value, OPC_NIL);
				    }
				
				}
				FSM_PROFILE_SECTION_OUT (state6_enter_exec)

			/** state (reject call) exit executives **/
			FSM_STATE_EXIT_FORCED (6, "reject call", "ams_atm_call_src_v3 [reject call exit execs]")


			/** state (reject call) transition processing **/
			FSM_TRANSIT_FORCE (7, state7_enter_exec, ;, "default", "", "reject call", "NULL", "tr_87", "ams_atm_call_src_v3 [reject call -> NULL : default / ]")
				/*---------------------------------------------------------*/



			/** state (NULL) enter executives **/
			FSM_STATE_ENTER_UNFORCED (7, "NULL", state7_enter_exec, "ams_atm_call_src_v3 [NULL enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_src_v3 [NULL enter execs]", state7_enter_exec)
				{
				/* This state clears the call and destroys the process. */
				
				/* Free the VP/VC for future use, if one has been 		*/
				/* allocated for this call.								*/
				if (call_dsptr->to_dest_vpi != AMSC_ATM_VPI_UNSET && call_dsptr->to_dest_vci != AMSC_ATM_VCI_UNSET)
					{
					ams_atm_vp_vc_free (atm_state_ptr, call_dsptr->to_dest_port, 
						call_dsptr->to_dest_vpi, call_dsptr->to_dest_vci);
					
					/* Decrement the number of calls if this is not a VC 	*/
					/* setup within the PVP									*/
					if (!((call_dsptr->to_dest_vpi > AMSC_ATM_DEFAULT_VPI) && (call_dsptr->conn_type == AtmC_Conn_Type_SVC)))
						{
						/* Decrement the number of calls on this node	*/
						ams_atm_node_call_count_decrement (atm_state_ptr);
						
						/* Decrement the number of calls on this port	*/
						ams_atm_port_call_count_decrement (atm_state_ptr, call_dsptr->to_dest_port);
						}
					
					if (RTE_PROTOCOL_IS_PNNI && (atm_state_ptr->node_type == AtmC_NNI_Node))
						{
						/* Interrupt the pnni module indicating change in bandwidth allocation	*/ 
						ams_atm_call_src_pnni_module_intrpt (call_dsptr->to_dest_port, call_dsptr->qos_desc.the_class);
						}
					}
				
				if (call_dsptr->conn_type == AtmC_Conn_Type_SPVP && call_dsptr->to_dest_vpi != AMSC_ATM_VPI_UNSET)
					{
					/* The VP setup failed. Free the VP on the port.	*/
					ams_atm_vp_free (atm_state_ptr, call_dsptr->to_dest_port, call_dsptr->to_dest_vpi);
					
					/* Decrement the number of calls on this node	*/
					ams_atm_node_call_count_decrement (atm_state_ptr);
					
					/* Decrement the number of calls on this port	*/
					ams_atm_port_call_count_decrement (atm_state_ptr, call_dsptr->to_dest_port);
					
					if (RTE_PROTOCOL_IS_PNNI && (atm_state_ptr->node_type == AtmC_NNI_Node))
						{
						/* Interrupt the pnni module indicating change in bandwidth allocation	*/ 
						ams_atm_call_src_pnni_module_intrpt (call_dsptr->to_dest_port, call_dsptr->qos_desc.the_class);
						}
					}
				
				/* Destroy the ATM Handle ICI			*/
				op_ici_destroy (call_dsptr->vc_handle_ptr);
				
				/* Notify AAL if this is a failure of a link	*/
				/* on the source UNI node						*/
				if (FAILURE_EVENT && !CALLING_SWITCH)
					ams_atm_cc_notify (atm_connection_handle, AMSC_RELEASE_Ind);
				
				/* Remove the call from the call list. */
				ams_atm_call_remove (atm_state_ptr->call_mapping, call_dsptr->call_ref);
				
				/* Free the memory used by the PNNI Crankback information element.	*/
				op_prg_mem_free (crankback_ie->blocked_transit_ptr);
				op_prg_mem_free (crankback_ie);
				
				/* Destroy this process. */
				if (op_pro_destroy (op_pro_self ()) == OPC_COMPCODE_FAILURE)
					ams_atm_csrc_error ("Unable to terminate process.", OPC_NIL, OPC_NIL);
				}
				FSM_PROFILE_SECTION_OUT (state7_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (15,"ams_atm_call_src_v3")


			/** state (NULL) exit executives **/
			FSM_STATE_EXIT_UNFORCED (7, "NULL", "ams_atm_call_src_v3 [NULL exit execs]")


			/** state (NULL) transition processing **/
			FSM_TRANSIT_MISSING ("NULL")
				/*---------------------------------------------------------*/



			/** state (Call Route) enter executives **/
			FSM_STATE_ENTER_FORCED (8, "Call Route", state8_enter_exec, "ams_atm_call_src_v3 [Call Route enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_src_v3 [Call Route enter execs]", state8_enter_exec)
				{
				/* Trace statements.*/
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
				
				/* Set the expiration count of the timers to 0	*/
				T303_count = 0;
				T308_count = 0;
				
				if (atm_state_ptr->node_type == AtmC_UNI_Node)
					{
					/* Check if port 0 is a connected port	*/
					if ((atm_state_ptr->port_data.port_count > 0) && (reroute_on_crankback == OPC_FALSE))
						{
						/* All UNI Nodes have only one output port.			*/
						/* Force the route to take the only available port 	*/
						/* If this is a crankback. Do not reroute for UNI	*/
						/* nodes. Only NNI nodes do a reroute on crankback	*/
						/* as the UNI nodes do not have a routing module	*/
						call_dsptr->to_dest_port = 0;
					
						/* Validate the route using CAC algorithm. 	*/
						/* Also assign VPI/VCI values if possible.	*/
						route_available_flag = ams_atm_call_src_route_validate (call_dsptr->conn_type, rev_dir_flag, &bandwidth_unavailable, vpi_value);
						}
					else
						{
						/* This is an unconnected node in the network	*/
						/* Reject the call.								*/
						route_available_flag = OPC_FALSE;
						}
					}
				else
					{
					/* This is a NNI Node. Find a route to the destination	*/
					
					/* Attempt to create a route for the call. 			*/
					/* There can be different routes to reach the		*/
					/* destination node. Try all possibilities till a 	*/
					/* route which has enough bandwidth and supports 	*/
					/* the requested QoS class is available.			*/
					/* If the call is using a PVP, then take the same	*/
					/* path the PVP took.								*/
					route_available_flag = OPC_FALSE;
					
					if ((pvp_used_for_call_flag == OPC_FALSE) && (atm_state_ptr->pnni_overload == OPC_FALSE))
						{
						/* PVP is not used for the call.	*/
						/* Find a route to the destination.	*/
						
						/* Determine if this is a node on the preferred DTL and obtain	*/
						/* the next preferred node and/or outgoing port, if specified */
						pref_node_flag = ams_atm_pref_route_process (pref_route_list_ptr,  call_dsptr, 
								atm_state_ptr, node_id, &next_node_atm_addr, &outgoing_port_id);
						
						if (pref_node_flag)
							{
							/* We have a preferred route to be used for this call. */
							cause_value = AMSC_ATM_REL_CAUSE_PREF_ROUTE_FAILURE;
							reroute_pref_path = OPC_TRUE;
							
							if (reroute_on_failure || reroute_on_crankback
								|| !ams_atm_is_direct_neighbor (atm_state_ptr,next_node_atm_addr, AMSC_ATM_DR_PORT_UNKNOWN))
								{
								/* A failure has occured. If this is the	*/
								/* source node of the call, reroute the		*/
								/* omitting the preferred route				*/
								next_node_atm_addr = call_dsptr->dest_atm_addr;
								outgoing_port_id = AMSC_ATM_DR_PORT_UNKNOWN;
							
								/* Remove the preferred route list if applicable. */
								if (pref_route_list_ptr)
									{
									op_prg_list_free (pref_route_list_ptr);
									op_prg_mem_free (pref_route_list_ptr);
									pref_route_list_ptr = OPC_NIL;
									call_dsptr->traf_contract_ptr->pref_rte_list_ptr = OPC_NIL;
									}
								
								/* Reset the route index for distance vector	*/
								route_index = 0;
								}
							}
				
						if (RTE_PROTOCOL_IS_PNNI)
							{		
							if (op_prg_odb_ltrace_active ("dtl"))
								op_prg_odb_print_major ("Received a NNI SETUP Message", "Creating a DTL", OPC_NIL);
								
							/* DTL Structure not Present in packet. We're the node on the UNI-NNI boundry.	*/
							/* When the message_send function is called with the non-null 'DTL_Stack'		*/
							/* the DTL stack will be correctly inserted into the SETUP message.				*/
								
							/* Extract the traffic parameters from the contract */		
							ams_atm_traffic_parameters_obtain (&traf_parms, call_dsptr->traf_contract_ptr);
						
							/* Determine if this is an SVCC connection	*/
							/* or a normal connection setup.			*/
							if (atm_connection_handle->svcc_connection == OPC_TRUE)
								{
								/* An SVCC Connection is setup between two LGN nodes	*/
								/* which are in different peer groups. Find the 		*/
								/* uplink IG which connects to this remote LGN upnode	*/
								if (pnni_sig_svcc_route_find (call_dsptr->calling_party_address, call_dsptr->dest_atm_addr, node_id, 
									qos_class, pnni_metric, &traf_parms, call_dsptr->qos_parms_ptr, &dtl_stack_ptr,
									atm_connection_handle->calling_party_node_id, 
									atm_connection_handle->called_party_node_id) == OPC_COMPCODE_SUCCESS)
										{
										/* Process the DTL stack to retrieve the next destination port */
										status = pnni_sig_process_dtl_list (node_id, dtl_stack_ptr, &(call_dsptr->to_dest_port),
													qos_class, pnni_metric, &traf_parms, call_dsptr->qos_parms_ptr, call_dsptr->dtl_ie, 
													OPC_NIL, &dtl_source_flag, atm_connection_handle->svcc_connection);			
										}
								}
							else
								{
								/* Normal connection setup */
								
								/* Initialize the route found flag. It changes	*/
								/* if we attempt to find a new route and fail	*/
								route_found = OPC_COMPCODE_SUCCESS;
								
								/* Record that this node made a routing decision.	*/
								dtl_source_flag = OPC_TRUE;
								
								do 
									{     				
									/* DTLs are built to the next preferred node, if one is specified,	*/
									/* or to the final destination.  Route for the next leg				*/									
									if ((route_found = pnni_sig_nni_route_find  (call_dsptr->calling_party_address, next_node_atm_addr, node_id,  
											qos_class, pnni_metric, &traf_parms, call_dsptr->qos_parms_ptr, &dtl_stack_ptr,  
											outgoing_port_id, call_dsptr->dest_atm_addr, OPC_NIL)) != OPC_COMPCODE_SUCCESS)
										{
										if (LTRACE_DTL_ACTIVE)
											op_prg_odb_print_major ("Route to preferred node or destination not found", OPC_NIL);
										
										/* If we've already tried to route to the final destination */
										/* and it failed, break.  Route_found will be FAILURE		*/
										if (next_node_atm_addr == call_dsptr->dest_atm_addr)
											break;
										
										/* No route was found to the next preferred node. 	*/
										/* Remove it from the preferred node list and try 	*/
										/* routing to the new next preferred node			*/
										first_node_in_pref_rte = (AmsT_Pref_Node*) op_prg_list_remove (pref_route_list_ptr, 
												OPC_LISTPOS_HEAD);
										op_prg_mem_free (first_node_in_pref_rte);
										
										/* Obtain the next node (preferred node or destination) */
										next_node_atm_addr = ams_atm_obtain_next_pref_node (pref_route_list_ptr, call_dsptr);
										}						
									} while (route_found != OPC_COMPCODE_SUCCESS);
								
								/* If we had made a new SPT for crankback */
								/* restore the original SPT now			  */
								if (pnni_reroute)
									{
									ams_atm_call_src_crankback_restore_links ();
									}
								
								if (route_found == OPC_COMPCODE_SUCCESS) 
									{				
									/* Process the DTL stack to retrieve the next destination port */
									status = pnni_sig_process_dtl_list (node_id, dtl_stack_ptr, &(call_dsptr->to_dest_port), qos_class,
											pnni_metric, &traf_parms, call_dsptr->qos_parms_ptr, call_dsptr->dtl_ie, OPC_NIL, 
											&dtl_source_flag, atm_connection_handle->svcc_connection);
									}
								}
						
							if (status == OPC_COMPCODE_SUCCESS)
								{
								/* Validate the route using CAC algorithm. 	*/
								/* Also assign VPI/VCI values if possible.	*/
								route_available_flag = ams_atm_call_src_route_validate (call_dsptr->conn_type, rev_dir_flag, &bandwidth_unavailable, vpi_value);			
								}
							}
						else 
							{
							/* Distance vector is used as routing protocol 		*/
							if (op_prg_odb_ltrace_active ("dtl"))
								op_prg_odb_print_major ("Received a UNI SETUP Message",OPC_NIL);
							
							/* Find out the address map for destination node from the global map */
							end_station_addr_map_ptr = pnni_rte_end_station_address_map_find (call_dsptr->dest_atm_addr);
							
							if (end_station_addr_map_ptr != OPC_NIL)
								{
								/* The destination address belongs to an end station.		*/
								/* Create a DTL structure and set destination information 	*/
								pnni_rte_destination_nni_node_info_set (call_dsptr->dest_atm_addr, end_station_addr_map_ptr->ntwk_node_objid,
														end_station_addr_map_ptr->ntwk_node_atm_addr, OPC_NIL, OPC_NIL, &dtl_stack_ptr);			
							
								if (end_station_addr_map_ptr->ntwk_node_objid == node_id)
									{
									/* This is the source node of the call that 		*/
									/* directly connects to the destination UNI node	*/
									if (reroute_on_failure || reroute_on_crankback)
										{
										/* The call has already been attempted to be 	*/
										/* routed across the only link that is 			*/
										/* available to the destination. Do not reroute	*/
										/* the call as it will always fail.				*/
										route_available_flag = OPC_FALSE;
										}
									else
										{
										/* Set the port id which connection destination NNI to end-station node */
										call_dsptr->to_dest_port = end_station_addr_map_ptr->port_id;
									
										/* Set the route available flag */
										route_available_flag = OPC_TRUE;
				
										/* Validate the route using CAC algorithm. 	*/
										/* Also assign VPI/VCI values if possible.	*/
										route_available_flag = ams_atm_call_src_route_validate (call_dsptr->conn_type, rev_dir_flag, &bandwidth_unavailable, vpi_value);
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
								
							/* Try to find the first possible port to route to destination NNI node */
							while (route_available_flag == OPC_FALSE)
								{
								/* DV routes to the NNI node and not the final UNI node	*/
								/* so if it was assigned to the final UNI node		 	*/
								/* by preferred routing, change it to the correct addr	*/
								if (next_node_atm_addr == call_dsptr->dest_atm_addr)
									next_node_atm_addr = dtl_stack_ptr->dest_ntwk_node_flat_address;
								
								if (outgoing_port_id != AMSC_ATM_DR_PORT_UNKNOWN)
									{
									/* Preferred routing is used for the call	*/
									/* Try and route on the outgoing port		*/
									/* specified in the preferred route.		*/
									if (ams_atm_call_route_on_port (route_info_ptr, next_node_atm_addr, 
											AMSC_ROUTE_COST_ARRAY_INDEX, outgoing_port_id) != OPC_COMPCODE_SUCCESS)
										{
										/* No route was found using the outgoing port	*/
										/* specified in the preferred route. Try and 	*/
										/* route the call to the next hop using any 	*/
										/* available port.								*/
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
											route_available_flag = ams_atm_call_src_route_validate (call_dsptr->conn_type, rev_dir_flag, &bandwidth_unavailable, vpi_value);
											
											route_index ++;
											}
										}
									else
										{
										/* A route was found to the next hop in the	*/
										/* preferred route using the port specified	*/
										/* Validate the call and set the outgoing 	*/
										/* port for this call.						*/
										call_dsptr->to_dest_port = outgoing_port_id;
										
										/* Validate the route using CAC algorithm. 	*/
										/* Also assign VPI/VCI values if possible.	*/
										route_available_flag = ams_atm_call_src_route_validate (call_dsptr->conn_type, rev_dir_flag, &bandwidth_unavailable, vpi_value);
										
										if (route_available_flag == OPC_FALSE)
											break;
										
										route_index ++;
										}
									}
								else
									{
									/* Preferred DTL not used or outgoing port not	*/
									/* specified. Try and route the call to the		*/
									/* final destination.							*/
												
									if (ams_atm_call_route (route_info_ptr, next_node_atm_addr, AMSC_ROUTE_COST_ARRAY_INDEX, 
															route_index, &(call_dsptr->to_dest_port)) != OPC_COMPCODE_SUCCESS)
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
										route_available_flag = ams_atm_call_src_route_validate (call_dsptr->conn_type, rev_dir_flag, &bandwidth_unavailable, vpi_value);
										
										route_index ++;
										}
									}
								}
							}
						}
					}
				
				/* Now that the output port has been identified, check 	*/
				/* if a new call can be originated on this port			*/
				if (call_dsptr->to_dest_port >= 0)
					{
					port_desc_ptr = &atm_state_ptr->port_data.port_array [call_dsptr->to_dest_port];
					if (ams_atm_max_port_call_count_reached (port_desc_ptr, call_dsptr->to_dest_port) == OPC_TRUE)
						route_available_flag = OPC_FALSE;
					}
				
				/* Store the port value.  Note that this is the start		*/
				/* of the connection, so the input and output ports			*/
				/* are the same port.  Note also that if a route is not		*/
				/* available, the port value won't be used, so setting		*/
				/* the value in the call desc has no negative side-effects.	*/
				call_dsptr->to_src_port = call_dsptr->to_dest_port;
					
				/* Set the call status. */
				call_dsptr->status = AMSC_ATM_CALL_STATUS_NULL;
				
				}
				FSM_PROFILE_SECTION_OUT (state8_enter_exec)

			/** state (Call Route) exit executives **/
			FSM_STATE_EXIT_FORCED (8, "Call Route", "ams_atm_call_src_v3 [Call Route exit execs]")


			/** state (Call Route) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_atm_call_src_v3 [Call Route trans conditions]", state8_trans_conds)
			FSM_INIT_COND (ROUTE_AVAIL)
			FSM_TEST_COND (!REROUTE_FAILURE && !ROUTE_AVAIL)
			FSM_TEST_COND (REROUTE_FAILURE && !ROUTE_AVAIL)
			FSM_TEST_LOGIC ("Call Route")
			FSM_PROFILE_SECTION_OUT (state8_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 1, state1_enter_exec, ;, "ROUTE_AVAIL", "", "Call Route", "Call Initiated (1)", "tr_93", "ams_atm_call_src_v3 [Call Route -> Call Initiated (1) : ROUTE_AVAIL / ]")
				FSM_CASE_TRANSIT (1, 6, state6_enter_exec, ;, "!REROUTE_FAILURE && !ROUTE_AVAIL", "", "Call Route", "reject call", "tr_96", "ams_atm_call_src_v3 [Call Route -> reject call : !REROUTE_FAILURE && !ROUTE_AVAIL / ]")
				FSM_CASE_TRANSIT (2, 11, state11_enter_exec, ;, "REROUTE_FAILURE && !ROUTE_AVAIL", "", "Call Route", "retry_on_failure", "tr_125", "ams_atm_call_src_v3 [Call Route -> retry_on_failure : REROUTE_FAILURE && !ROUTE_AVAIL / ]")
				}
				/*---------------------------------------------------------*/



			/** state (release cmpl) enter executives **/
			FSM_STATE_ENTER_FORCED (9, "release cmpl", state9_enter_exec, "ams_atm_call_src_v3 [release cmpl enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_src_v3 [release cmpl enter execs]", state9_enter_exec)
				{
				/* Obtain the cause for the 'release' or 	*/
				/* 'release complete' message.				*/
				if (op_pk_nfd_get (atm_signal_pkptr, "cause", &cause_value) == OPC_COMPCODE_FAILURE)
					{
					ams_atm_csrc_error ("Unable to get cause value from signal packet.", OPC_NIL, OPC_NIL);
					}
				
				if (ATM_RELEASE_CMPL && op_pk_nfd_is_set(atm_signal_pkptr, "crankback IE"))
					{
					op_prg_mem_free (crankback_ie->blocked_transit_ptr);
					op_prg_mem_free (crankback_ie);
					
					if (op_pk_nfd_get (atm_signal_pkptr, "crankback IE", &crankback_ie) == OPC_COMPCODE_FAILURE)
						ams_atm_csrc_error ("Unable to get crankback IE from signal packet.", OPC_NIL, OPC_NIL);
					}
				
				/* Destroy the signalling packet.				*/
				op_pk_destroy (atm_signal_pkptr);
				
				/* Obtain the name of the node with the requested ATM address */
				node_objid = ams_atm_call_src_obtain_node_objid (call_dsptr->dest_atm_addr);
				
				if (node_objid == OPC_OBJID_INVALID)
					{
					/* This is not a valid destination.				*/
					ams_atm_invalid_dest_log_write (my_id);
					}
				else
					{
					ams_atm_cannot_route_call_log_write (call_dsptr->dest_atm_addr, 
						qos_class, my_id, node_objid, call_dsptr->traf_contract_ptr->connection_name);
					}
								
				/* Free the previous VP/VC, if set.				*/
				if ((call_dsptr->to_dest_vpi != AMSC_ATM_VPI_UNSET) && (call_dsptr->conn_type != AtmC_Conn_Type_SPVP))
					{
					/* Decrement the number of calls if this is not a VC 	*/
					/* setup within the PVP									*/
					if (!((call_dsptr->to_dest_vpi > AMSC_ATM_DEFAULT_VPI) && (call_dsptr->conn_type == AtmC_Conn_Type_SVC)))
						{
						/* Decrement the number of calls on this node	*/
						ams_atm_node_call_count_decrement (atm_state_ptr);
						
						/* Decrement the number of calls on this port	*/
						ams_atm_port_call_count_decrement (atm_state_ptr, call_dsptr->to_dest_port);
						}
					
					ams_atm_vp_vc_free (atm_state_ptr, call_dsptr->to_dest_port, 
						call_dsptr->to_dest_vpi, call_dsptr->to_dest_vci);
					
					if (RTE_PROTOCOL_IS_PNNI && (atm_state_ptr->node_type == AtmC_NNI_Node))
						{
						/* Interrupt the pnni module indicating change in bandwidth allocation	*/ 
						ams_atm_call_src_pnni_module_intrpt (call_dsptr->to_dest_port, call_dsptr->qos_desc.the_class);
						}
					}
				
				if ((call_dsptr->to_dest_vpi != AMSC_ATM_VPI_UNSET) && (call_dsptr->conn_type == AtmC_Conn_Type_SPVP))
					{
					/* The VP setup failed. Free the VP allocated on the port	*/
					ams_atm_vp_free (atm_state_ptr, call_dsptr->to_dest_port, call_dsptr->to_dest_vpi);
					
					/* Decrement the number of calls on this node	*/
					ams_atm_node_call_count_decrement (atm_state_ptr);
					
					/* Decrement the call count on this port	*/
					ams_atm_port_call_count_decrement (atm_state_ptr, call_dsptr->to_dest_port);
					
					if (RTE_PROTOCOL_IS_PNNI && (atm_state_ptr->node_type == AtmC_NNI_Node))
						{
						/* Interrupt the pnni module indicating change in bandwidth allocation	*/ 
						ams_atm_call_src_pnni_module_intrpt (call_dsptr->to_dest_port, call_dsptr->qos_desc.the_class);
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
						
						/* Set information in the crankback IE	*/
						crankback_ie->blocked_transit_ptr->vpi = call_dsptr->to_dest_vpi;
						crankback_ie->blocked_transit_ptr->vci = call_dsptr->to_dest_vci;
						
						/* Set port info if this is the first link cranked back on. 		*/
						/* Similar for recording the preceeding node of a Blocked Node type	*/
						if (crankback_ie->blocked_transit_ptr->port_id == OPC_INT_UNDEF)
							crankback_ie->blocked_transit_ptr->port_id = call_dsptr->to_dest_port;
						if (crankback_ie->blocked_transit_ptr->pre_node_id_str == OPC_NIL)
							crankback_ie->blocked_transit_ptr->pre_node_id_str = atm_node_id_string_get (atm_node_id_ptr);
						
						pnni_reroute = ams_atm_call_src_crankback_handle ();
						crankback_attempts++;
						}
					}
				else
					{
					/* It could be that we are back here because of pref path misconfiguration. */
					/* We will start fresh. */
					pnni_reroute = OPC_TRUE;
					}
				
				if (REROUTE_FAILURE || REROUTE_CRANKBACK)
					{
					/** Rerouting must be done	**/
				    	
					/* Reset the outgoing port*/
					call_dsptr->to_dest_port = AMSC_ATM_PORT_UNSET;
					
					/* Increment the retry count in call description */
				    /* data structure.                               */
				    call_dsptr->to_dest_retry_count++;
					
					if ((cause_value == AMSC_ATM_REL_CAUSE_FAILURE) || \
						(cause_value == AMSC_ATM_REL_CAUSE_PREF_ROUTE_FAILURE))
						reroute_on_failure = OPC_TRUE;
					else
						reroute_on_crankback = OPC_TRUE;
					
					if (pref_route_list_ptr)
						{
						reroute_pref_path = OPC_TRUE;
						}
					}
				
				/* Set the VPI/VCI fields of the call to UNSET. 	*/
				call_dsptr->to_dest_vpi = AMSC_ATM_VPI_UNSET;
				call_dsptr->to_dest_vci = AMSC_ATM_VCI_UNSET;
				
				/* Update the call status. 							*/
				call_dsptr->status = AMSC_ATM_CALL_STATUS_NULL;
				}
				FSM_PROFILE_SECTION_OUT (state9_enter_exec)

			/** state (release cmpl) exit executives **/
			FSM_STATE_EXIT_FORCED (9, "release cmpl", "ams_atm_call_src_v3 [release cmpl exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_src_v3 [release cmpl exit execs]", state9_exit_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state9_exit_exec)


			/** state (release cmpl) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_atm_call_src_v3 [release cmpl trans conditions]", state9_trans_conds)
			FSM_INIT_COND (REROUTE_FAILURE)
			FSM_TEST_COND (REROUTE_CRANKBACK)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("release cmpl")
			FSM_PROFILE_SECTION_OUT (state9_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 11, state11_enter_exec, ;, "REROUTE_FAILURE", "", "release cmpl", "retry_on_failure", "tr_135", "ams_atm_call_src_v3 [release cmpl -> retry_on_failure : REROUTE_FAILURE / ]")
				FSM_CASE_TRANSIT (1, 8, state8_enter_exec, ;, "REROUTE_CRANKBACK", "", "release cmpl", "Call Route", "tr_137", "ams_atm_call_src_v3 [release cmpl -> Call Route : REROUTE_CRANKBACK / ]")
				FSM_CASE_TRANSIT (2, 7, state7_enter_exec, AAL_NOTIFY;, "default", "AAL_NOTIFY", "release cmpl", "NULL", "tr_118", "ams_atm_call_src_v3 [release cmpl -> NULL : default / AAL_NOTIFY]")
				}
				/*---------------------------------------------------------*/



			/** state (call alloc) enter executives **/
			FSM_STATE_ENTER_FORCED (10, "call alloc", state10_enter_exec, "ams_atm_call_src_v3 [call alloc enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_src_v3 [call alloc enter execs]", state10_enter_exec)
				{
				/* Obtain the pertinent information stored		*/
				/* within the signalling packet and then 		*/
				/* destroy the packet.							*/				 
				if (op_pk_nfd_get (atm_signal_pkptr, "connection ID VPI", &vpi_value) == OPC_COMPCODE_FAILURE ||
					op_pk_nfd_get (atm_signal_pkptr, "conn_type", &conn_type) == OPC_COMPCODE_FAILURE ||
					op_pk_nfd_get (atm_signal_pkptr, "connection ID VCI", &vci_value) == OPC_COMPCODE_FAILURE)
					{
					ams_atm_csrc_error ("Unable to get information from signal packet.", OPC_NIL, OPC_NIL);
					}
				
				/* Determine the input port on which the cell	*/
				/* arrived. The same port will be used as the	*/
				/* output port for the return cells (The port	*/
				/* value is stored in the last field of the		*/
				/* signalling packet.)							*/
				op_pk_fd_get (atm_signal_pkptr, op_pk_fd_max_index (atm_signal_pkptr), &port_value);
				
				if (ATM_CONNECT)
					{
					if (op_pk_nfd_get (atm_signal_pkptr, "dest node objid", &node_objid) == OPC_COMPCODE_FAILURE)
						{
						ams_atm_csrc_error ("Unable to get destination node objid from CONNECT packet.", OPC_NIL, OPC_NIL);
						}	
					
					/* Set the value of destn node objid in the connection handle */
					ams_atm_conn_param_set (atm_connection_handle, AMSC_CONN_PARAM_CALLED_PARTY_NODE_OBJID, node_objid);
					}
				
				/* Destroy the signalling packet.				*/
				op_pk_destroy (atm_signal_pkptr);
				
				if (vpi_value != AMSC_ATM_VPI_UNSET)
					{
					/* Check for a conflict in the VPI asignment	*/
					/* Though this should not happen, check and  	*/
					/* display an error message						*/
					if (conn_type == AtmC_Conn_Type_SPVP)
						{
						if (ams_atm_vp_is_free (atm_state_ptr, port_value, vpi_value) == OPC_TRUE)
							{
							/* Check if the incoming call assignments are supported by this node	*/
							/* This is done since the available bandwidth could have changed from 	*/
							/* time the call setup was sent and a call proceeding is received.		*/
							if (ams_atm_vp_supports_traffic (atm_state_ptr, call_dsptr->to_dest_port, AMSC_ATM_DEFAULT_VPI, call_dsptr->traf_contract_ptr,
															 call_dsptr->qos_parms_ptr, qos_class, rev_dir_flag) == OPC_TRUE)
								{
								vpi_value_allocated = ams_atm_vp_alloc (atm_state_ptr, call_dsptr->to_dest_port, -1, qos_class, 
																		call_dsptr->traf_contract_ptr, call_dsptr->qos_parms_ptr, rev_dir_flag);
								
								/* Increment the number of calls on this node	*/
								ams_atm_node_call_count_increment (atm_state_ptr);
								
								/* Increment the number of calls on this port	*/
								ams_atm_port_call_count_increment (atm_state_ptr, call_dsptr->to_dest_port);
								
								if (RTE_PROTOCOL_IS_PNNI && (atm_state_ptr->node_type == AtmC_NNI_Node))
									{
									/* Interrupt the pnni module indicating change in bandwidth allocation	*/ 
									ams_atm_call_src_pnni_module_intrpt (call_dsptr->to_dest_port, qos_class);
									}
						
								call_dsptr->to_dest_vpi  = vpi_value_allocated;
								call_dsptr->to_dest_vci  = AMSC_ATM_VCI_UNSET;
								}
							else
								{
								/* The node's port does not support the requested parameters by the	*/
								/* call. Send a release complete message to indicate the neighboring*/
								/* nodes to terminate the call.										*/
								ams_atm_release_complete_message_send (&tr_info, conn_handle_ptr [call_dsptr->to_dest_port],
															call_dsptr->call_ref, call_dsptr->to_dest_retry_count, 
															call_dsptr->to_dest_port, AMSC_ATM_REL_CAUSE_NORMAL, OPC_NIL);
								
								ams_atm_cc_notify (atm_connection_handle, AMSC_RELEASE_Ind); 
								
								/* Remove the process that handles this call,	*/
								/* if it exists. 								*/
								ams_atm_call_remove (atm_state_ptr->call_mapping, call_ref);
								
								terminate_process_flag = OPC_TRUE;
								}
							}
						else
							{
							sprintf (disp_string, "Allocation of VPI for call ref # %d failed", call_dsptr->call_ref);
							ams_atm_csrc_error (disp_string, "Call proceeding/Connect received with conflicting VPI assignments", OPC_NIL);
							}
						}
					else
						{
						if (ams_atm_vp_vc_is_free (atm_state_ptr, port_value, vpi_value,
							vci_value, &other_call_ref) == OPC_TRUE)
							{
							/* Check if the incoming call assignments are supported by this node	*/
							/* This is done since the available bandwidth could have changed from 	*/
							/* time the call setup was sent and a call proceeding is received.		*/
							if (ams_atm_vp_supports_traffic (atm_state_ptr, call_dsptr->to_dest_port, AMSC_ATM_DEFAULT_VPI, call_dsptr->traf_contract_ptr,
															 call_dsptr->qos_parms_ptr, qos_class, rev_dir_flag) == OPC_TRUE)
								{
								/* We have an acceptable set of VPI/VCI value.	*/
								/* set the VPI/VCI values in the call descriptor*/
								call_dsptr->to_dest_port = port_value;
								call_dsptr->to_dest_vpi  = vpi_value;
								call_dsptr->to_dest_vci  = vci_value;
							
						
								/* Allocate the bandwidth for this call. We did */
								/* allocate it when we sent in the SETUP message*/
								vc_ptr = ams_atm_vp_vc_alloc (atm_state_ptr, call_dsptr->to_dest_port, call_dsptr->to_dest_vpi, 
															  call_dsptr->to_dest_vci, call_dsptr->qos_desc.the_class, 
															  call_dsptr->traf_contract_ptr, call_dsptr->qos_parms_ptr, rev_dir_flag);
						
								if (vc_ptr == OPC_NIL)
									{
									port_num_str = ams_atm_obtain_port_name_from_int_port (atm_state_ptr, call_dsptr->to_dest_port);
									
									/* Unable to allocate duplicate VC on port	*/
									ams_atm_duplicate_vc_log_write (call_dsptr->to_dest_vpi, call_dsptr->to_dest_vci, port_num_str, 
											call_dsptr->traf_contract_ptr->connection_name, AtmC_Conn_Type_SPVC, call_dsptr->qos_desc.the_class);
									
									/* The node's port already has the requested VC in use	*/
									/* Release the call as a duplicate VC has been requested*/
									ams_atm_release_complete_message_send (&tr_info, conn_handle_ptr [call_dsptr->to_dest_port],
																			call_dsptr->call_ref, call_dsptr->to_dest_retry_count, 
																			call_dsptr->to_dest_port, AMSC_ATM_REL_CAUSE_NORMAL, OPC_NIL);
								
									ams_atm_cc_notify (atm_connection_handle, AMSC_RELEASE_Ind); 
								
									/* Remove the process that handles this call,	*/
									/* if it exists. 								*/
									ams_atm_call_remove (atm_state_ptr->call_mapping, call_ref);
								
									terminate_process_flag = OPC_TRUE;
									}
								else
									{
									/* Increment the number of calls if this is not a VC 	*/
									/* setup within the PVP									*/
									if (!((vpi_value > AMSC_ATM_DEFAULT_VPI) && (call_dsptr->conn_type == AtmC_Conn_Type_SVC)))
										{
										/* Increment the number of calls on this node	*/
										ams_atm_node_call_count_increment (atm_state_ptr);
										
										/* Increment the number of calls on this port	*/
										ams_atm_port_call_count_increment (atm_state_ptr, call_dsptr->to_dest_port);
										}
									
									if (RTE_PROTOCOL_IS_PNNI && (atm_state_ptr->node_type == AtmC_NNI_Node))
										{
										/* Interrupt the pnni module indicating change in bandwidth allocation	*/ 
										ams_atm_call_src_pnni_module_intrpt (call_dsptr->to_dest_port, call_dsptr->qos_desc.the_class);
										}
						
									vc_ptr->call_desc_ptr = call_dsptr;
									vc_ptr->forward_flag  = OPC_FALSE;
									vc_ptr->to_dest_dir   = OPC_TRUE;
							
									/* Initialize the ABR parameters for	*/
									/* this connection if this is an ABR VC	*/
									if (qos_class == AMSC_QOS_CLASS_ABR)
										ams_tm_initialize_abr_parameters (vc_ptr);
									}
								}
							else
								{
								/* The node's port does not support the requested parameters by the	*/
								/* call. Send a release complete message to indicate the neighboring*/
								/* nodes to terminate the call.										*/
								ams_atm_release_complete_message_send (&tr_info, conn_handle_ptr [call_dsptr->to_dest_port],
																		call_dsptr->call_ref, call_dsptr->to_dest_retry_count, 
																		call_dsptr->to_dest_port, AMSC_ATM_REL_CAUSE_NORMAL, OPC_NIL);
								
								ams_atm_cc_notify (atm_connection_handle, AMSC_RELEASE_Ind); 
								
								/* Remove the process that handles this call,	*/
								/* if it exists. 								*/
								ams_atm_call_remove (atm_state_ptr->call_mapping, call_ref);
								
								terminate_process_flag = OPC_TRUE;
								}
							}
						else
							{
							sprintf (disp_string, "Allocation of VPI/VCI for call ref # %d failed", call_dsptr->call_ref);
							ams_atm_csrc_error (disp_string, "Call proceeding/Connect received with conflicting VPI/VCI assignments", OPC_NIL);
							}
						}
					}
				else
					{
					/* We have received a call_proceeding/connect from the	*/
					/* next which has accepted our VPI/VCI request and will	*/
					/* the same for the call.								*/
					}
				
				if (terminate_process_flag == OPC_TRUE)
					{
					/* Destroy this process. */
					if (op_pro_destroy (op_pro_self ()) == OPC_COMPCODE_FAILURE)
						ams_atm_csrc_error ("Unable to terminate process.", OPC_NIL, OPC_NIL);
					}
				}
				FSM_PROFILE_SECTION_OUT (state10_enter_exec)

			/** state (call alloc) exit executives **/
			FSM_STATE_EXIT_FORCED (10, "call alloc", "ams_atm_call_src_v3 [call alloc exit execs]")


			/** state (call alloc) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_atm_call_src_v3 [call alloc trans conditions]", state10_trans_conds)
			FSM_INIT_COND (ATM_CALL_PROC)
			FSM_TEST_COND (ATM_CONNECT)
			FSM_TEST_LOGIC ("call alloc")
			FSM_PROFILE_SECTION_OUT (state10_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 2, state2_enter_exec, ;, "ATM_CALL_PROC", "", "call alloc", "Outgoing Call Proceeding (3)", "tr_75", "ams_atm_call_src_v3 [call alloc -> Outgoing Call Proceeding (3) : ATM_CALL_PROC / ]")
				FSM_CASE_TRANSIT (1, 3, state3_enter_exec, ;, "ATM_CONNECT", "", "call alloc", "Active", "tr_76", "ams_atm_call_src_v3 [call alloc -> Active : ATM_CONNECT / ]")
				}
				/*---------------------------------------------------------*/



			/** state (retry_on_failure) enter executives **/
			FSM_STATE_ENTER_UNFORCED (11, "retry_on_failure", state11_enter_exec, "ams_atm_call_src_v3 [retry_on_failure enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_src_v3 [retry_on_failure enter execs]", state11_enter_exec)
				{
				/* Reset the reason and route index so	*/
				/* that all routes are considered		*/
				route_index = 0;
				
				/* Increment the number of reroute attempts	*/
				num_spvc_reroute_attempts++;
				
				/* Remove the preferred route list if applicable. */
				if (pref_route_list_ptr)
					{
					op_prg_list_free (pref_route_list_ptr);
					op_prg_mem_free (pref_route_list_ptr);
					pref_route_list_ptr = OPC_NIL;
					call_dsptr->traf_contract_ptr->pref_rte_list_ptr = OPC_NIL;
					}
				
				/* Retry to reroute the call after the Retry Duration	*/
				if (reroute_pref_path)
					{
					op_intrpt_schedule_self (op_sim_time (), 0);
					}
				else
					{
					spvc_reroute_timer = oms_dist_outcome (spvc_reroute_timer_dsptr);
					op_intrpt_schedule_self (op_sim_time () + spvc_reroute_timer, 0);
					}
				}
				FSM_PROFILE_SECTION_OUT (state11_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (23,"ams_atm_call_src_v3")


			/** state (retry_on_failure) exit executives **/
			FSM_STATE_EXIT_UNFORCED (11, "retry_on_failure", "ams_atm_call_src_v3 [retry_on_failure exit execs]")


			/** state (retry_on_failure) transition processing **/
			FSM_TRANSIT_FORCE (8, state8_enter_exec, ;, "default", "", "retry_on_failure", "Call Route", "tr_126", "ams_atm_call_src_v3 [retry_on_failure -> Call Route : default / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"ams_atm_call_src_v3")
		}
	}




void
_op_ams_atm_call_src_v3_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
#if defined (OPD_ALLOW_ODB)
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = __LINE__+1;
#endif

	FIN_MT (_op_ams_atm_call_src_v3_diag ())

	if (1)
		{

		/* Diagnostic Block */

		BINIT
		{
		/* Display connection information, if requested. */
		if (LTRACE_CONNECT_ACTIVE)
			{
			char				objid_string [256];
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
_op_ams_atm_call_src_v3_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_ams_atm_call_src_v3_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_ams_atm_call_src_v3_svar function. */
#undef atm_state_ptr
#undef my_pro_id
#undef my_prohandle
#undef pid_string
#undef my_id
#undef layer_module_id
#undef tlx_module_id
#undef to_layer_stream_index
#undef route_info_ptr
#undef tr_info
#undef debug_mode
#undef aal_handle_iciptr
#undef call_dsptr
#undef route_index
#undef cause_value
#undef qos_class
#undef rel_requested_due_to_310_expiry
#undef T303_evhandle
#undef T308_evhandle
#undef T310_evhandle
#undef T303_count
#undef T308_count
#undef call_ref_trace_str
#undef conn_handle_ptr
#undef atm_connection_handle
#undef node_id
#undef node_name
#undef pvp_call_ref_trace_str
#undef pnni_module_objid
#undef pnni_metric
#undef dyn_rte_protocol
#undef dtl_source_flag
#undef pref_route_list_ptr
#undef crankback_ie
#undef spvc_reroute_attempts
#undef spvc_reroute_timer_dsptr
#undef reroute_on_failure
#undef num_spvc_reroute_attempts
#undef pvp_used_for_call_flag
#undef atm_node_id_ptr
#undef atm_pg_id_ptr
#undef restore_link_ig_lptr
#undef route_report
#undef crankback_attempts
#undef reroute_on_crankback
#undef reroute_pref_path

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_ams_atm_call_src_v3_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_ams_atm_call_src_v3_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (ams_atm_call_src_v3)",
		sizeof (ams_atm_call_src_v3_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_ams_atm_call_src_v3_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	ams_atm_call_src_v3_state * ptr;
	FIN_MT (_op_ams_atm_call_src_v3_alloc (obtype))

	ptr = (ams_atm_call_src_v3_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "ams_atm_call_src_v3 [INIT enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_ams_atm_call_src_v3_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	ams_atm_call_src_v3_state		*prs_ptr;

	FIN_MT (_op_ams_atm_call_src_v3_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (ams_atm_call_src_v3_state *)gen_ptr;

	if (strcmp ("atm_state_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->atm_state_ptr);
		FOUT
		}
	if (strcmp ("my_pro_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_pro_id);
		FOUT
		}
	if (strcmp ("my_prohandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_prohandle);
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
	if (strcmp ("route_info_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->route_info_ptr);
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
	if (strcmp ("aal_handle_iciptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->aal_handle_iciptr);
		FOUT
		}
	if (strcmp ("call_dsptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->call_dsptr);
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
	if (strcmp ("qos_class" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->qos_class);
		FOUT
		}
	if (strcmp ("rel_requested_due_to_310_expiry" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->rel_requested_due_to_310_expiry);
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
	if (strcmp ("atm_connection_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->atm_connection_handle);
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
	if (strcmp ("pvp_call_ref_trace_str" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->pvp_call_ref_trace_str);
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
	if (strcmp ("dyn_rte_protocol" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->dyn_rte_protocol);
		FOUT
		}
	if (strcmp ("dtl_source_flag" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->dtl_source_flag);
		FOUT
		}
	if (strcmp ("pref_route_list_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->pref_route_list_ptr);
		FOUT
		}
	if (strcmp ("crankback_ie" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->crankback_ie);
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
	if (strcmp ("pvp_used_for_call_flag" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->pvp_used_for_call_flag);
		FOUT
		}
	if (strcmp ("atm_node_id_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->atm_node_id_ptr);
		FOUT
		}
	if (strcmp ("atm_pg_id_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->atm_pg_id_ptr);
		FOUT
		}
	if (strcmp ("restore_link_ig_lptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->restore_link_ig_lptr);
		FOUT
		}
	if (strcmp ("route_report" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->route_report);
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
	if (strcmp ("reroute_pref_path" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->reroute_pref_path);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

