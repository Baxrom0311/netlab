/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/atm/ams_atm_call_dst_v3.pr.c (84523 bytes, 2148 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* Process model C form file: ams_atm_call_dst_v3.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char ams_atm_call_dst_v3_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_runsim 7 6B12F4DE 6B12F4DE 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                 ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

#include <ams_interfaces_v2.h>
#include <ams_atm_rte_support.h>
#include <ams_atm_interfaces_v3.h>
#include <ams_atm_api.h>
#include <ams_atm_sim_attr_cache.h>
#include <ams_pk_support.h>
#include <oms_pr.h>
#include <oms_tan.h>
#include <pnni.h>
#include <pnni_rte_dtypes.h>
#include <pnni_rte_ptypes.h>

/* Defines for transition conditions. */
#define ATM_CELL			(intrpt_type == OPC_INTRPT_STRM)

#define ATM_TIMER			(intrpt_type == OPC_INTRPT_SELF)

#define AAL_INTRPT			(intrpt_type == OPC_INTRPT_REMOTE)

#define AAL_ACCEPTED		((AAL_INTRPT) && (primitive == AMSC_SETUP_Res))

#define AAL_REJECTED		((AAL_INTRPT) && (primitive == AMSC_RELEASE_Req))
	
#define ATM_CONNECT_ACK		((ATM_CELL) && (message_type == AMSC_ATM_TYPE_CONNECT_ACK))

#define ATM_RELEASE			((ATM_CELL) && (message_type == AMSC_ATM_TYPE_RELEASE))

#define ATM_RELEASE_REQ		((AAL_INTRPT) && (primitive == AMSC_RELEASE_Req))

#define AA_RELEASE_IND		((AAL_INTRPT) && (primitive == AMSC_AA_RELEASE_Ind))

#define ATM_RELEASE_CMPL	((ATM_CELL) && (message_type == AMSC_ATM_TYPE_RELEASE_CMPL))

#define ATM_REL_ANY			(ATM_RELEASE_CMPL || ATM_RELEASE)

#define CONTINUE			(ATM_CELL && max_node_call_count_reached == OPC_FALSE)

#define VC_AVAIL			(vc_available_flag == OPC_TRUE)

#define VP_SETUP			(pvp_setup_flag == OPC_TRUE)

#define FAILURE_EVENT		(intrpt_code == AMSC_ATM_FAILURE_EVENT)

#define RTE_PROTOCOL_IS_PNNI ((dyn_rte_protocol == AmsC_Rte_Protocol_Exp_PNNI) || (dyn_rte_protocol == AmsC_Rte_Protocol_An_PNNI))

#define T308_FIRST_EXP		((ATM_TIMER) && (intrpt_code == AMSC_ATM_TIMER_T308) && (T308_count == 1))
#define T308_SECOND_EXP		((ATM_TIMER) && (intrpt_code == AMSC_ATM_TIMER_T308) && (T308_count == 2))

#define T310_EXP			((ATM_TIMER) && (intrpt_code == AMSC_ATM_TIMER_T310))

#define T313_EXP			((ATM_TIMER) && (intrpt_code == AMSC_ATM_TIMER_T313))

/* Defines for 'if' conditional expressions within states. */
#define LTRACE_ACTIVE		(debug_mode &&									\
							 (op_prg_odb_ltrace_active ("ams") ||			\
							  op_prg_odb_ltrace_active ("ams_atm") ||		\
							  op_prg_odb_ltrace_active ("ams_atm_mgmt") || 	\
							  op_prg_odb_ltrace_active ("ams_atm_call") ||  \
							  op_prg_odb_ltrace_active (call_ref_trace_str)))

#define LTRACE_DB_ACTIVE		(op_prg_odb_ltrace_active ("db_all"))

#define LTRACE_CONNECT_ACTIVE 	(LTRACE_DB_ACTIVE || op_prg_odb_ltrace_active ("connect"))

#define LTRACE_STATE_ACTIVE 	(LTRACE_DB_ACTIVE || op_prg_odb_ltrace_active ("state"))

#define LTRACE_CALL_ACTIVE	 	(LTRACE_DB_ACTIVE || op_prg_odb_ltrace_active ("call"))

#define LTRACE_CALLREF_ACTIVE	(LTRACE_DB_ACTIVE || op_prg_odb_ltrace_active (call_ref_trace_str))

#define LTRACE_PVP_ACTIVE		(op_prg_odb_ltrace_active (pvp_call_ref_trace_str))

#define INSTALL_TRACE(trace_struct)	\
	trace_struct.label_trace = LTRACE_ACTIVE;

/* Procedure declarations. */
static void			ams_atm_call_dst_mod_sv_init (void);
static void         ams_atm_call_dst_rel_ind_notify (void);
static void			ams_atm_call_dst_pnni_module_intrpt (int port_id, int service_category);
static void			ams_atm_cdst_error (const char*, const char*, const char*);
static void			ams_atm_ip_traf_char_set (void);

extern void			ams_objid_convert (Objid, char*);
extern void			ams_atm_state_print (AtmT_ATM_State*);
extern Ici*			ams_atm_aal_params_ici_create (AtmT_AAL_Params*, int);
extern void			ams_tm_initialize_abr_parameters (AtmT_VC_Desc* vc_ptr);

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
	Prohandle	              		my_prohandle                                    ;
	char	                   		pid_string [128]                                ;
	Objid	                  		my_id                                           ;
	AtmT_Dr_Route_Info*	    		route_info_ptr                                  ;
	Objid	                  		layer_module_id                                 ;
	Objid	                  		tlx_module_id                                   ;
	int	                    		to_layer_stream_index                           ;
	AtmT_Trace_Info	        		tr_info                                         ;
	Boolean	                		debug_mode                                      ;
	int	                    		cause_value                                     ;
	Boolean	                		use_vpi_vci_values                              ;
	Evhandle	               		T308_evhandle                                   ;	/* Timer variables.  */
	Evhandle	               		T313_evhandle                                   ;
	int	                    		T308_count                                      ;
	char	                   		call_ref_trace_str [25]                         ;	/* call trace string variable  */
	AtmT_Connection_Handle*			conn_handle_ptr                                 ;
	AtmT_Connection_Handle	 		atm_connection_handle                           ;
	AmsT_Neighbor_Data*	    		nbr_data_ptr                                    ;
	Objid	                  		node_id                                         ;
	char	                   		node_name [OMSC_HNAME_MAX_LEN]                  ;
	List*	                  		route_list_ptr                                  ;
	double	                 		start_time                                      ;
	char	                   		qos_category [5][20]                            ;
	char	                   		pvp_call_ref_trace_str [25]                     ;
	AmsT_Rte_Protocol	      		dyn_rte_protocol                                ;
	Objid	                  		pnni_module_objid                               ;
	int	                    		pnni_metric                                     ;
	List*	                  		record_route_lptr                               ;
	} ams_atm_call_dst_v3_state;

#define atm_state_ptr           		op_sv_ptr->atm_state_ptr
#define call_dsptr              		op_sv_ptr->call_dsptr
#define my_pro_id               		op_sv_ptr->my_pro_id
#define my_prohandle            		op_sv_ptr->my_prohandle
#define pid_string              		op_sv_ptr->pid_string
#define my_id                   		op_sv_ptr->my_id
#define route_info_ptr          		op_sv_ptr->route_info_ptr
#define layer_module_id         		op_sv_ptr->layer_module_id
#define tlx_module_id           		op_sv_ptr->tlx_module_id
#define to_layer_stream_index   		op_sv_ptr->to_layer_stream_index
#define tr_info                 		op_sv_ptr->tr_info
#define debug_mode              		op_sv_ptr->debug_mode
#define cause_value             		op_sv_ptr->cause_value
#define use_vpi_vci_values      		op_sv_ptr->use_vpi_vci_values
#define T308_evhandle           		op_sv_ptr->T308_evhandle
#define T313_evhandle           		op_sv_ptr->T313_evhandle
#define T308_count              		op_sv_ptr->T308_count
#define call_ref_trace_str      		op_sv_ptr->call_ref_trace_str
#define conn_handle_ptr         		op_sv_ptr->conn_handle_ptr
#define atm_connection_handle   		op_sv_ptr->atm_connection_handle
#define nbr_data_ptr            		op_sv_ptr->nbr_data_ptr
#define node_id                 		op_sv_ptr->node_id
#define node_name               		op_sv_ptr->node_name
#define route_list_ptr          		op_sv_ptr->route_list_ptr
#define start_time              		op_sv_ptr->start_time
#define qos_category            		op_sv_ptr->qos_category
#define pvp_call_ref_trace_str  		op_sv_ptr->pvp_call_ref_trace_str
#define dyn_rte_protocol        		op_sv_ptr->dyn_rte_protocol
#define pnni_module_objid       		op_sv_ptr->pnni_module_objid
#define pnni_metric             		op_sv_ptr->pnni_metric
#define record_route_lptr       		op_sv_ptr->record_route_lptr

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	ams_atm_call_dst_v3_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((ams_atm_call_dst_v3_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void
ams_atm_call_dst_mod_sv_init (void)
	{
	AtmT_Mgmt_Interface*	mgmt_if_ptr;
	char					temp_str [20] = "Unknown";
	char					temp_str1 [10] = "CBR";
	char					temp_str2 [10] = "rt-VBR";
	char					temp_str3 [10] = "nrt-VBR";
	char					temp_str4 [10] = "ABR";
	char					temp_str5 [10] = "UBR";
	List*           		proc_record_handle_list_ptr = OPC_NIL;
	int             		record_handle_list_size;
	OmsT_Pr_Handle  		process_record_handle;
	
	/** This procedure initializes the state variables used	**/
	/** to keep track of the AMS module object IDs and 		**/
	/** stream indices.										**/
	FIN (ams_atm_call_dst_mod_sv_init ());

	/* Obtain the module's object ID. */
	my_id = op_id_self ();
	
	/* Obtain the node ID	*/
	node_id = op_topo_parent (my_id);
	
	/* Initialize the node name to Unknown	*/
	strcpy (node_name, temp_str);
	
	/* Obtain the hierarchical name of this node	*/
	oms_tan_hname_get (node_id, node_name);
	
	/* Initialize the route list to be NIL	*/
	route_list_ptr = OPC_NIL;
	
	strcpy (qos_category [0], temp_str1);
	strcpy (qos_category [1], temp_str2);
	strcpy (qos_category [2], temp_str3);
	strcpy (qos_category [3], temp_str4);
	strcpy (qos_category [4], temp_str5);

	/* Obtain the process handle */
	my_prohandle =  op_pro_self ();

	/* Obtain process ID of this ATM process for trace statements. */
	my_pro_id = op_pro_id (my_prohandle);

	/* Set up the display string. */
	sprintf (pid_string, "ams_atm_call_dst PID (%d)", my_pro_id);

	/* Obtain pointer to ATM state data structure 	*/
	/* and other interface information. 			*/
	mgmt_if_ptr = (AtmT_Mgmt_Interface*) op_pro_parmem_access ();
	if (mgmt_if_ptr == OPC_NIL)
		ams_atm_cdst_error ("Unable to get ATM state information from parent memory.", OPC_NIL, OPC_NIL);
	atm_state_ptr 			= mgmt_if_ptr->asptr;
	layer_module_id 		= mgmt_if_ptr->layer_module_objid;
	tlx_module_id 			= mgmt_if_ptr->tlx_module_objid;
	to_layer_stream_index 	= mgmt_if_ptr->to_layer_strm_index;	
	route_info_ptr			= mgmt_if_ptr->rte_info_ptr;
	conn_handle_ptr			= mgmt_if_ptr->sig_conn_handle_ptr;                                         
	nbr_data_ptr			= mgmt_if_ptr->neighbor_data_ptr;

	/* Trace information for message sending. */
	tr_info.pid_str = pid_string;
	tr_info.asptr = atm_state_ptr;

	/* Store the state of the debug mode. */
	debug_mode = op_sim_debug ();

	/* Initialize the cause value.			*/
	cause_value = AMSC_ATM_REL_CAUSE_NONE;
	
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
			ams_atm_cdst_error ("Unable to get module objid of PNNI module.", OPC_NIL, OPC_NIL);
		
		if (oms_pr_attr_get (process_record_handle, "metric", 
							 OMSC_PR_INT32, &pnni_metric)	== OPC_COMPCODE_FAILURE)
			ams_atm_cdst_error ("Unable to get the PNNI metric", OPC_NIL, OPC_NIL);
		}
	
	/* Deallocate the contents of the list */
	while (op_prg_list_size (proc_record_handle_list_ptr))
			op_prg_list_remove (proc_record_handle_list_ptr, OPC_LISTPOS_HEAD);
	
	/* Deallocate the memory allocated to the list */
	op_prg_mem_free (proc_record_handle_list_ptr);
	
	FOUT;
	}

static void
ams_atm_call_dst_rel_ind_notify (void)
	{
    /** Notifies the AAL process (through the ATM layer process)    **/
    /** that a call is in the process of being released.            **/
    FIN (ams_atm_call_dst_rel_ind_notify ());
    
    /* The RELEASE message is destined for this node.               */
    if (LTRACE_ACTIVE)
		{
        op_prg_odb_print_major (pid_string, 
          		"Sending RELEASE Indication Call Control,",
           		"which will forward the signal to the Application.", OPC_NIL);
        }
	ams_atm_cc_notify (atm_connection_handle, AMSC_RELEASE_Ind);

    FOUT;
    }

static void
ams_atm_call_dst_pnni_module_intrpt (int port_id, int service_category)
	{
	/** This function interrupts the PNNI module	**/
	/** whenever there is a change in the qos level	**/
	/** parameters or bandwidth.					**/
	Ici*	iciptr;
	
	FIN (ams_atm_call_dst_pnni_module_intrpt (port_id, service_category));
	
	iciptr = op_ici_create ("pnni_change_ici");
	op_ici_attr_set (iciptr, "port_id", port_id);
	op_ici_attr_set (iciptr, "service_category", service_category);
	op_ici_install (iciptr);
	
	op_intrpt_schedule_remote (op_sim_time (), PNNIC_UPDATE_INTRPT, pnni_module_objid);
	
	op_ici_install (OPC_NIL);
	
	FOUT;
	}


static void
ams_atm_cdst_error (const char* msg0, const char* msg1, const char* msg2)
	{
	/** Print an error message and exit the simulation. **/
	FIN (ams_atm_cdst_error (msg0, msg1, msg2));

	op_sim_end ("Error in ATM call destination process (ams_atm_call_dst_v2):",
		msg0, msg1, msg2);

	FOUT;
	}


static void
ams_atm_ip_traf_char_set (void)
	{
	AmsT_Traf_Characteristic_Desc*	in_char_desc_ptr = OPC_NIL;
	AmsT_Traf_Characteristic_Desc*	out_char_desc_ptr = OPC_NIL;
	AmsT_Traf_Characteristic_Desc*	tmp_char_desc_ptr = OPC_NIL;
	
	/** This function sets the IP traffic characteristics 	**/
	/** in the connection handle based on the characteristic**/
	/** names received in the traffic contract 				**/
	FIN (ams_atm_ip_traf_char_set (void));
	
	/* If the char names in the traffic contract are not 	*/
	/* NIL, get the corresponding characteristics. 			*/
	if ((call_dsptr->traf_contract_ptr->in_char_name != OPC_NIL) && (call_dsptr->traf_contract_ptr->out_char_name != OPC_NIL))
		{
		/* Read incoming characteristics from the global database	*/
		tmp_char_desc_ptr = (AmsT_Traf_Characteristic_Desc*) 
					oms_data_def_entry_access ("Traffic Characteristics Definition", call_dsptr->traf_contract_ptr->in_char_name);
		if ((tmp_char_desc_ptr == OPC_NIL) && 
			(!strcmp (call_dsptr->traf_contract_ptr->in_char_name, "Default")))
			in_char_desc_ptr = ams_atm_default_ip_characteristics_set ();
		else
			in_char_desc_ptr = ams_traffic_characteristics_copy (tmp_char_desc_ptr);
		
		/* Read outgoing characteristics from the global database	*/
		tmp_char_desc_ptr = (AmsT_Traf_Characteristic_Desc*) 
					oms_data_def_entry_access ("Traffic Characteristics Definition", call_dsptr->traf_contract_ptr->out_char_name);
		if ((tmp_char_desc_ptr == OPC_NIL) && 
			(!strcmp (call_dsptr->traf_contract_ptr->out_char_name, "Default")))
			out_char_desc_ptr = ams_atm_default_ip_characteristics_set ();
		else
			out_char_desc_ptr = ams_traffic_characteristics_copy (tmp_char_desc_ptr);
		}
	else
		ams_atm_cdst_error ("Received traffic contract does not contain characteristics information.", OPC_NIL, OPC_NIL);
	
	/* Set the incoming & outgoing pvx_char_desc_ptr in the connection handle */
	ams_atm_conn_param_set (atm_connection_handle, AMSC_CONN_PARAM_IN_CHAR_DESC_PTR, in_char_desc_ptr);
	ams_atm_conn_param_set (atm_connection_handle, AMSC_CONN_PARAM_OUT_CHAR_DESC_PTR, out_char_desc_ptr);
	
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
	void ams_atm_call_dst_v3 (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_ams_atm_call_dst_v3_init (int * init_block_ptr);
	void _op_ams_atm_call_dst_v3_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_ams_atm_call_dst_v3_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_ams_atm_call_dst_v3_alloc (VosT_Obtype, int);
	void _op_ams_atm_call_dst_v3_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
ams_atm_call_dst_v3 (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (ams_atm_call_dst_v3 ());

		{
		/* Temporary Variables */
		int					call_ref;
		int					call_retry_count = -1;
		int					dest_addr;
		int					dest_SAP;
		int					local_minor_port;
		int					calling_party_address;
		int					remote_minor_port;
		char				disp_string [128];
		Packet*				atm_signal_pkptr;
		int					message_type;
		int					port_value;
		int					vci_value;
		int					vpi_value;
		AtmT_Conn_Type		conn_type;
		Ici* 				aal_handle_ptr;
		Ici* 				vc_handle_ptr;
		Ici*				if_iciptr;
		AtmT_VC_Desc*		vc_ptr;
		int					intrpt_type;
		int					intrpt_code;
		Boolean				vc_available_flag = OPC_TRUE;
		Compcode			status;
		int					qos_class;
		int					AAL_type;
		Ici*				aal_parms_iciptr;
		AtmT_AAL_Params* 	aal_params_struct_ptr = OPC_NIL;
		int					primitive;
		AmsT_Traf_Contract*	traf_contract_ptr;
		Boolean				rev_dir_flag = OPC_FALSE;
		int					other_call_ref = -1;
		AmsT_QoS_Parms*		qos_parms_ptr;
		Boolean				max_node_call_count_reached = OPC_FALSE;
		Boolean				pvp_setup_flag = OPC_FALSE;
		char*				temp_str;
		char*				input_port_name;
		AtmT_Node_Id*		calling_party_node_id = OPC_NIL;
		AtmT_Node_Id*		called_party_node_id = OPC_NIL;
		char*				egress_port_name;
		int					egress_vpi;
		int					egress_vci;
		Objid				src_node_objid;
		AtmT_Record_Route*	temp_route_info_ptr = OPC_NIL;
		
		/* Call Failure */
		/* End of Temporary Variables */


		FSM_ENTER ("ams_atm_call_dst_v3")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (INIT) enter executives **/
			FSM_STATE_ENTER_FORCED_NOLABEL (0, "INIT", "ams_atm_call_dst_v3 [INIT enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_dst_v3 [INIT enter execs]", state0_enter_exec)
				{
				/* Initialize module object ID state variables. */
				ams_atm_call_dst_mod_sv_init ();
				
				/* Set the expiration count of the timers to 0. */
				T308_count = 0;
				
				/* Obtain the interrupt type. */
				intrpt_type = op_intrpt_type ();
				
				/* Determine the routing protocol chosen */
				dyn_rte_protocol = ams_atm_DRP_sim_attr_get (OPC_FALSE);
				
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** state (INIT) exit executives **/
			FSM_STATE_EXIT_FORCED (0, "INIT", "ams_atm_call_dst_v3 [INIT exit execs]")


			/** state (INIT) transition processing **/
			FSM_TRANSIT_ONLY ((ATM_CELL), 8, state8_enter_exec, ;, INIT, "ATM_CELL", "", "INIT", "Call Init", "tr_74", "ams_atm_call_dst_v3 [INIT -> Call Init : ATM_CELL / ]")
				/*---------------------------------------------------------*/



			/** state (Call Present (6)) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "Call Present (6)", state1_enter_exec, "ams_atm_call_dst_v3 [Call Present (6) enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_dst_v3 [Call Present (6) enter execs]", state1_enter_exec)
				{
				/* Create a call descriptor data structure.				*/
				call_dsptr = ams_atm_call_add (atm_state_ptr->call_mapping, call_ref);
				
				/* Set the call retry count to the value received in    */
				/* the setup message.                                   */
				call_dsptr->to_src_retry_count = call_retry_count;
				
				if (LTRACE_CALLREF_ACTIVE)
					{
					sprintf (disp_string, "call with call ref %d/%d added to call list", call_dsptr->call_ref, 
											call_dsptr->to_src_retry_count);
					op_prg_odb_print_major (pid_string, 
						disp_string, OPC_NIL, OPC_NIL);
					}
				
				call_dsptr->dest_atm_addr 			= dest_addr;
				call_dsptr->dest_nsap 				= dest_SAP;
				call_dsptr->local_minor_port 		= local_minor_port;
				call_dsptr->calling_party_address 	= calling_party_address;
				call_dsptr->remote_minor_port		= remote_minor_port;
				call_dsptr->to_src_port 			= port_value;
				call_dsptr->to_src_vpi 				= vpi_value; 
				call_dsptr->to_src_vci 				= vci_value; 
				call_dsptr->qos_desc.the_class		= qos_class;
				call_dsptr->AAL_type 				= AAL_type;
				call_dsptr->aal_params_struct_ptr 	= aal_params_struct_ptr;
				call_dsptr->prohandle 				= op_pro_self ();	
				call_dsptr->traf_contract_ptr 		= traf_contract_ptr;
				call_dsptr->qos_parms_ptr			= qos_parms_ptr;
				call_dsptr->conn_type				= conn_type;
				
				/* If this is not a PVP setup, allocate a VC on the VP.		*/
				if (!pvp_setup_flag)
					{
					/* Allocate the bandwidth for the incoming call and 	*/
					/* setup the other required fields.						*/
					/* Check has already ben made in the Call_Initiated 	*/
					/* state on whether the VC is free. So no check is		*/
					/* needed here to catch a duplicate VC asignment.		*/
					vc_ptr = ams_atm_vp_vc_alloc (atm_state_ptr, port_value, vpi_value, vci_value, qos_class, traf_contract_ptr, qos_parms_ptr, rev_dir_flag);
				   	vc_ptr->call_desc_ptr = call_dsptr;
					vc_ptr->forward_flag = OPC_FALSE;
					vc_ptr->to_dest_dir = OPC_FALSE;
					
					/* Increment the number of calls if this is not a VC 	*/
					/* setup within the PVP									*/
					if (!((vpi_value > AMSC_ATM_DEFAULT_VPI) && (call_dsptr->conn_type == AtmC_Conn_Type_SVC)))
						{
						/* Increment the number of calls on this node	*/
						ams_atm_node_call_count_increment (atm_state_ptr);
						
						/* Increment the number of calls on this port	*/
						ams_atm_port_call_count_increment (atm_state_ptr, port_value);
						}
					
					if (RTE_PROTOCOL_IS_PNNI && (atm_state_ptr->node_type == AtmC_NNI_Node))
						{
						/* Interrupt the pnni module indicating change in bandwidth allocation	*/ 
						ams_atm_call_dst_pnni_module_intrpt (port_value, qos_class);
						}
				
					/* Initialize the ABR parameters for	*/
					/* this connection if this is an ABR VC	*/
					if (qos_class == AMSC_QOS_CLASS_ABR)
						ams_tm_initialize_abr_parameters (vc_ptr);
					}
				
				if (LTRACE_ACTIVE)
					{
					op_prg_odb_print_major (pid_string, 
						"Sending AA ESTABLISH Indication signal to ATM Layer module,",
						"which will forward the signal to the AAL module.", OPC_NIL);
					}
				
				if (call_dsptr->aal_params_struct_ptr != OPC_NIL)
					{
					/* Convert the AAL parameter information into Ici format*/
					/* This information will now pass to the upper layers 	*/
					/* through an Interface Ici.							*/ 
					aal_parms_iciptr = ams_atm_aal_params_ici_create (call_dsptr->aal_params_struct_ptr, AAL_type);
					}
				else
					aal_parms_iciptr = OPC_NIL;
				
				/* Allocate and configure vc handle ICI.	*/
				call_dsptr->vc_handle_ptr = vc_handle_ptr = op_ici_create ("ams_atm_handle");
				if (vc_handle_ptr == OPC_NIL ||
					op_ici_attr_set (vc_handle_ptr, "call desc pointer", call_dsptr) == OPC_COMPCODE_FAILURE)
					{
					ams_atm_cdst_error ("Unable to create or configure VC handle ICI.", OPC_NIL, OPC_NIL);
					}
				
				/* create a connection handle for this new connection and	*/
				/* set the relevant connection parameters.					*/
				atm_connection_handle = ams_atm_conn_handle_create (nbr_data_ptr);
				
				/* Fill in the required connection information				*/
				ams_atm_conn_param_set (atm_connection_handle, AMSC_CONN_PARAM_CALLED_PARTY_ADDR, 	call_dsptr->dest_atm_addr);
				ams_atm_conn_param_set (atm_connection_handle, AMSC_CONN_PARAM_CALLED_PARTY_SAP,  	call_dsptr->dest_nsap);
				ams_atm_conn_param_set (atm_connection_handle, AMSC_CONN_PARAM_CALLING_PARTY_ADDR,	call_dsptr->calling_party_address);
				ams_atm_conn_param_set (atm_connection_handle, AMSC_CONN_PARAM_AAL_TYPE, 		  	call_dsptr->AAL_type);
				ams_atm_conn_param_set (atm_connection_handle, AMSC_CONN_PARAM_AAL_PARAMS_ICIPTR, 	aal_parms_iciptr);
				ams_atm_conn_param_set (atm_connection_handle, AMSC_CONN_PARAM_QOS_PARAMS_PTR, 	  	call_dsptr->qos_parms_ptr);
				ams_atm_conn_param_set (atm_connection_handle, AMSC_CONN_PARAM_TRAF_CONTRACT_PTR, 	call_dsptr->traf_contract_ptr);
				ams_atm_conn_param_set (atm_connection_handle, AMSC_CONN_PARAM_PORT_VALUE, 		  	port_value);
				ams_atm_conn_param_set (atm_connection_handle, AMSC_CONN_PARAM_VPI_VALUE, 		  	vpi_value);
				ams_atm_conn_param_set (atm_connection_handle, AMSC_CONN_PARAM_VCI_VALUE, 		  	vci_value);
				ams_atm_conn_param_set (atm_connection_handle, AMSC_CONN_PARAM_VC_HANDLE_ICIPTR, 	call_dsptr->vc_handle_ptr);
				ams_atm_conn_param_set (atm_connection_handle, AMSC_CONN_PARAM_CONN_TYPE,			call_dsptr->conn_type);
				ams_atm_conn_param_set (atm_connection_handle, AMSC_CONN_PARAM_QOS_CLASS,			call_dsptr->qos_desc.the_class);
				ams_atm_conn_param_set (atm_connection_handle, AMSC_CONN_PARAM_CALLING_PARTY_NODE_OBJID, src_node_objid);
				ams_atm_conn_param_set (atm_connection_handle, AMSC_CONN_PARAM_CALLED_PARTY_NODE_OBJID, node_id);
				ams_atm_conn_param_set (atm_connection_handle, AMSC_CONN_PARAM_LOCAL_MINOR_PORT, 	call_dsptr->local_minor_port);
				ams_atm_conn_param_set (atm_connection_handle, AMSC_CONN_PARAM_REMOTE_MINOR_PORT,	call_dsptr->remote_minor_port);
				
				if (calling_party_node_id != OPC_NIL)
					{
					atm_connection_handle->calling_party_node_id = (AtmT_Node_Id*) op_prg_mem_alloc (sizeof (AtmT_Node_Id));
					op_prg_mem_copy (calling_party_node_id, atm_connection_handle->calling_party_node_id, sizeof (AtmT_Node_Id));
					}
				
				if (called_party_node_id != OPC_NIL)
					{
					atm_connection_handle->called_party_node_id = (AtmT_Node_Id*) op_prg_mem_alloc (sizeof (AtmT_Node_Id));
					op_prg_mem_copy (called_party_node_id, atm_connection_handle->called_party_node_id, sizeof (AtmT_Node_Id));
					}
				
				/* Set the egress parameters in the connection handle	*/
				strcpy (atm_connection_handle->egress_port_name, egress_port_name);
				atm_connection_handle->egress_vpi = egress_vpi;
				atm_connection_handle->egress_vci = egress_vci;
				
				/* Free the memory used by the egress port name string.	*/
				op_prg_mem_free (egress_port_name);
				
				/* Set the connection name if available 				*/
				if (call_dsptr->traf_contract_ptr->connection_name != OPC_NIL)
					atm_connection_handle->conn_name = call_dsptr->traf_contract_ptr->connection_name;
				
				/* Set the IP traffic characteristics in the connection handle */
				ams_atm_ip_traf_char_set ();
				
				/* Send the call setup request to the Application 		*/
				/* through call control.								*/	
				ams_atm_cc_notify (atm_connection_handle, AMSC_SETUP_Ind);
				 
				/* Note: A "call proceeding" message is to be sent to	*/
				/* the network only in the case where it is not 		*/
				/* possible to respond with a "connect" or a "release	*/
				/* complete" message before a T303 timer expiration,	*/
				/* which is currently set to 4 seconds.  Since it is 	*/
				/* expected that the AAL will be able to respond in all	*/
				/* cases before that period, a "call proceeding" 		*/
				/* message will not be sent.  However, the code is left	*/
				/* in place, so that it will be simple to include this	*/
				/* operation if required. If this code were to be 		*/
				/* called, it should be done from the enter execs of 	*/
				/* 'incoming call proceeding' state, which would have	*/
				/* to be created for this process model.				*/
				
				/** Send a "call proceeding" message to the previous node.						**/
				/** INSTALL_TRACE (tr_info); 													**/
				/** ams_atm_proceeding_message_send (&tr_info, to_layer_stream_index, 			**/
				/**		call_dsptr->call_ref, call_dsptr->to_src_port, call_dsptr->to_src_vpi, 	**/
				/**		call_dsptr->to_src_vci, OPC_FALSE);  									**/
				
				/* Set the call status. */
				call_dsptr->status =  AMSC_ATM_CALL_STATUS_CALL_PRESENT;
				}
				FSM_PROFILE_SECTION_OUT (state1_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"ams_atm_call_dst_v3")


			/** state (Call Present (6)) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "Call Present (6)", "ams_atm_call_dst_v3 [Call Present (6) exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_dst_v3 [Call Present (6) exit execs]", state1_exit_exec)
				{
				/* This state expects one of several events to occur: 	*/
				/* 1. AAL Indication.									*/
				/* 2. Release message.									*/
				
				/* Determine what caused the process to wake up. */
				intrpt_type = op_intrpt_type ();
				
				if (AAL_INTRPT)
					{
					/* This is an AAL interrupt.  Obtain the AAL to ATM		*/
					/* primitive to determine whether the call was accepted.*/
					if_iciptr = op_intrpt_ici ();
					if (if_iciptr == OPC_NIL ||
						op_ici_attr_get (if_iciptr, "primitive", &primitive) == OPC_COMPCODE_FAILURE)
						{
						ams_atm_cdst_error ("Unable to get primitive from ICI.", OPC_NIL, OPC_NIL);
						}
				
					/* Set the release cause, if the call is rejected. */
					if (primitive == AMSC_RELEASE_Req)
						{
						/* Set the release cause. */
						cause_value = AMSC_ATM_REL_CAUSE_CALL_REJECTED;
				
						if (LTRACE_ACTIVE)
							{
							op_prg_odb_print_major (pid_string,
								"Received RELEASE Request signal from Application via Call Control.", 
								OPC_NIL);
							}
						}
				
					/* And check for the only other valid response value. */
					else if (primitive == AMSC_SETUP_Res)
						{
						if (LTRACE_ACTIVE)
							{
							op_prg_odb_print_major (pid_string,
								"Received ESATBLISH Response signal from Application via Call Control.", 
								OPC_NIL);
							}
				
						}
					else
						{
						ams_atm_protocol_violation (
							"Did not receive one of two expected signals: ESTABLISH Res or RELEASE Req.");
						}
					}
				else
					{
					/* This must be a stream interrupt.  Obtain the	*/
					/* signal packet and the message type.			*/
				
					/* Obtain the signalling packet pointer. */
					atm_signal_pkptr = (Packet*) op_pro_argmem_access ();
					if (atm_signal_pkptr == OPC_NIL)
						ams_atm_cdst_error ("Unable to get signal packet from argument memory.", OPC_NIL, OPC_NIL);
				
					/* Obtain the pertinent information stored	*/
					/* within the signalling packet.			*/
					if (op_pk_nfd_get (atm_signal_pkptr, "call reference", &call_ref) == OPC_COMPCODE_FAILURE ||
						op_pk_nfd_get (atm_signal_pkptr, "message type", &message_type) == OPC_COMPCODE_FAILURE)
						{
						ams_atm_cdst_error ("Unable to get information from signal packet.", OPC_NIL, OPC_NIL);
						}
				
					/* Verify that the call reference value is valid. */
					if (call_ref != call_dsptr->call_ref)
						ams_atm_protocol_violation ("Call reference value in message is not valid.");
					}
				}
				FSM_PROFILE_SECTION_OUT (state1_exit_exec)


			/** state (Call Present (6)) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_atm_call_dst_v3 [Call Present (6) trans conditions]", state1_trans_conds)
			FSM_INIT_COND (ATM_RELEASE)
			FSM_TEST_COND (AAL_ACCEPTED)
			FSM_TEST_COND (AAL_REJECTED)
			FSM_TEST_LOGIC ("Call Present (6)")
			FSM_PROFILE_SECTION_OUT (state1_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 2, state2_enter_exec, ;, "ATM_RELEASE", "", "Call Present (6)", "Release Indication (12)", "tr_76", "ams_atm_call_dst_v3 [Call Present (6) -> Release Indication (12) : ATM_RELEASE / ]")
				FSM_CASE_TRANSIT (1, 3, state3_enter_exec, ;, "AAL_ACCEPTED", "", "Call Present (6)", "Connect Request (8)", "tr_77", "ams_atm_call_dst_v3 [Call Present (6) -> Connect Request (8) : AAL_ACCEPTED / ]")
				FSM_CASE_TRANSIT (2, 7, state7_enter_exec, ;, "AAL_REJECTED", "", "Call Present (6)", "call rejected", "tr_87", "ams_atm_call_dst_v3 [Call Present (6) -> call rejected : AAL_REJECTED / ]")
				}
				/*---------------------------------------------------------*/



			/** state (Release Indication (12)) enter executives **/
			FSM_STATE_ENTER_FORCED (2, "Release Indication (12)", state2_enter_exec, "ams_atm_call_dst_v3 [Release Indication (12) enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_dst_v3 [Release Indication (12) enter execs]", state2_enter_exec)
				{
				if (ATM_RELEASE)
					{
					/* This state handles a "release" message.  */
				
					/* Obtain the cause from the release message. */
					if (op_pk_nfd_get (atm_signal_pkptr, "cause", &cause_value) == OPC_COMPCODE_FAILURE)
						ams_atm_cdst_error ("Unable to get cause value from signal packet.", OPC_NIL, OPC_NIL);
				
					/* Destroy the signalling packet. */
					op_pk_destroy (atm_signal_pkptr);
				
					if (LTRACE_ACTIVE)
						{
						sprintf (disp_string, 
							"RELEASE message from network for call with reference # = %d/%d.", call_ref, 
							call_dsptr->to_src_retry_count);
						op_prg_odb_print_major (pid_string, "Received CELL from ATM Translation module.", 
							disp_string, OPC_NIL);
						}
				
				
					/* Send a "release complete" message to the previous	*/
					/* node if we received a release message 				*/
					if (message_type == AMSC_ATM_TYPE_RELEASE)
						{
						INSTALL_TRACE (tr_info);
						ams_atm_release_complete_message_send (&tr_info, conn_handle_ptr [call_dsptr->to_src_port], 
							call_dsptr->call_ref, call_dsptr->to_src_retry_count, call_dsptr->to_src_port, cause_value, OPC_NIL);
						}
					}
				else if (ATM_RELEASE_CMPL)
					{
					if (LTRACE_ACTIVE)
						{
						sprintf (disp_string, 
							"RELEASE COMPLETE message from network for call with reference # = %d/%d.", call_ref, 
							call_dsptr->to_src_retry_count);
						op_prg_odb_print_major (pid_string, "Received CELL from ATM Translation module.", 
							disp_string, OPC_NIL);
						}
					
					/* Destroy the signalling packet. */
					op_pk_destroy (atm_signal_pkptr);
					}
				
				/* Notify the AAL process that of the call END. */
				ams_atm_call_dst_rel_ind_notify ();
				
				/* Set the call status. */
				call_dsptr->status =  AMSC_ATM_CALL_STATUS_REL_INDICATION;
				}
				FSM_PROFILE_SECTION_OUT (state2_enter_exec)

			/** state (Release Indication (12)) exit executives **/
			FSM_STATE_EXIT_FORCED (2, "Release Indication (12)", "ams_atm_call_dst_v3 [Release Indication (12) exit execs]")


			/** state (Release Indication (12)) transition processing **/
			FSM_TRANSIT_FORCE (6, state6_enter_exec, ;, "default", "", "Release Indication (12)", "NULL", "tr_84", "ams_atm_call_dst_v3 [Release Indication (12) -> NULL : default / ]")
				/*---------------------------------------------------------*/



			/** state (Connect Request (8)) enter executives **/
			FSM_STATE_ENTER_UNFORCED (3, "Connect Request (8)", state3_enter_exec, "ams_atm_call_dst_v3 [Connect Request (8) enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_dst_v3 [Connect Request (8) enter execs]", state3_enter_exec)
				{
				/* Received a call indication status from the AAL 	*/
				/* module.  Forward status to the ATM net.			*/
				
				/* Get the AAL handle from the connection handle	*/
				ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_AAL_HANDLE_ICIPTR,
										&aal_handle_ptr);
				
				/* Store the AAL handle in the call descriptor data	*/
				/* structure.  This handle will be passed up to the	*/
				/* AAL module with cells that arrive from the 		*/
				/* source node.										*/
				call_dsptr->aal_handle_ptr = aal_handle_ptr;
				
				/* Send a "connect" message to the next	node.  		*/
				INSTALL_TRACE (tr_info);
				ams_atm_connect_message_send (&tr_info, conn_handle_ptr [call_dsptr->to_src_port],
							call_dsptr->call_ref, call_dsptr->to_src_retry_count, call_dsptr->to_src_port, 
							call_dsptr->to_src_vpi, call_dsptr->to_src_vci, use_vpi_vci_values, 
							call_dsptr->traf_contract_ptr, node_id, call_dsptr->conn_type);
					 
				/* Start the T313 timer. */
				INSTALL_TRACE (tr_info);
				T313_evhandle = ams_atm_timer_schedule (&tr_info, AMSC_ATM_TIMER_T313);
					
				/* Set the call status. */
				call_dsptr->status =  AMSC_ATM_CALL_STATUS_CONN_REQUEST;
				
				if (route_list_ptr != OPC_NIL)
					{
				    if (!strcmp (atm_connection_handle->egress_port_name, "Unassigned"))
						{
						input_port_name = ams_atm_obtain_port_name_from_int_port (atm_state_ptr, call_dsptr->to_src_port);
						
						/* If this route is routed due to a failure	*/
						/* update the link failure info structure 	*/
						ams_atm_call_failure_info_update (call_dsptr->call_ref, route_list_ptr, node_name, input_port_name, 
															atm_connection_handle->egress_vpi, atm_connection_handle->egress_vci);
				
						
						ams_atm_route_information_print (route_list_ptr, qos_category [call_dsptr->qos_desc.the_class], 
										start_time, call_dsptr->call_ref, call_dsptr->conn_type, node_name, input_port_name, call_dsptr,
										atm_connection_handle->egress_vpi, atm_connection_handle->egress_vci);
						}
					else
						{
						/* If this route is routed due to a failure	*/
						/* update the link failure info structure 	*/
						ams_atm_call_failure_info_update (call_dsptr->call_ref, route_list_ptr, node_name, 
												atm_connection_handle->egress_port_name, atm_connection_handle->egress_vpi, 
												atm_connection_handle->egress_vci);
						
						ams_atm_route_information_print (route_list_ptr, qos_category [call_dsptr->qos_desc.the_class], 
										start_time, call_dsptr->call_ref, call_dsptr->conn_type, node_name, 
										atm_connection_handle->egress_port_name, call_dsptr,
										atm_connection_handle->egress_vpi, atm_connection_handle->egress_vci);
						}
					}
				
				if (record_route_lptr != OPC_NIL)
					{
					/* Record the route taken for display	*/
					ams_atm_route_display_record (record_route_lptr, node_name, start_time, 
							call_dsptr->call_ref, call_dsptr->traf_contract_ptr->connection_name);
					}
				}
				FSM_PROFILE_SECTION_OUT (state3_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (7,"ams_atm_call_dst_v3")


			/** state (Connect Request (8)) exit executives **/
			FSM_STATE_EXIT_UNFORCED (3, "Connect Request (8)", "ams_atm_call_dst_v3 [Connect Request (8) exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_dst_v3 [Connect Request (8) exit execs]", state3_exit_exec)
				{
				/* This state expects one of several events to occur: 	*/
				/* 1. T313 timer expiration.							*/
				/* 2. Connect ack message.								*/
				
				/* Determine what caused the process to wake up. */
				intrpt_type = op_intrpt_type ();
				
				/* If the event is a timer, then verify that it is the	*/
				/* correct timer. 										*/
				if (ATM_TIMER)
					{
					/* Verify that this is the T313 timer. */
					intrpt_code = op_intrpt_code ();
					if (intrpt_code != AMSC_ATM_TIMER_T313)
						ams_atm_protocol_violation ("Timer other than T313 expired.");
				
					/* Set the cause value. */
					cause_value = AMSC_ATM_REL_CAUSE_TIMER_EXP;
				
					/* The transition conditions will cause the process	*/
					/* to go to the "Release Request (11)" state which	*/
					/* will send a release message.						*/
					if (LTRACE_ACTIVE)
						{
						op_prg_odb_print_major (pid_string, 
							"Timer T313 expired waiting for a CONNECT ACK message.",
							"Sending RELEASE message to the previous node.", OPC_NIL);
						}
					}
				else
					{
					/* This must be a stream interrupt.  Obtain the	*/
					/* signal packet and the message type.			*/
				
					/* Obtain the signalling packet pointer. */
					atm_signal_pkptr = (Packet*) op_pro_argmem_access ();
					if (atm_signal_pkptr == OPC_NIL)
						ams_atm_cdst_error ("Unable to get signal packet from argument memory.", OPC_NIL, OPC_NIL);
				
					/* Obtain the pertinent information stored	*/
					/* within the signalling packet.			*/
					if (op_pk_nfd_get (atm_signal_pkptr, "call reference", &call_ref) == OPC_COMPCODE_FAILURE ||
						op_pk_nfd_get (atm_signal_pkptr, "message type",   &message_type) == OPC_COMPCODE_FAILURE)
						{
						ams_atm_cdst_error ("Unable to get information from signal packet.", OPC_NIL, OPC_NIL);
						}
				
					/* Verify that the call reference value is valid. */
					if (call_ref != call_dsptr->call_ref)
						ams_atm_protocol_violation ("Call reference value in message is not valid.");
				
					/* Cancel the T313 timer. */
					INSTALL_TRACE (tr_info);
					ams_atm_timer_cancel (&tr_info, AMSC_ATM_TIMER_T313, T313_evhandle);
					}
				}
				FSM_PROFILE_SECTION_OUT (state3_exit_exec)


			/** state (Connect Request (8)) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_atm_call_dst_v3 [Connect Request (8) trans conditions]", state3_trans_conds)
			FSM_INIT_COND (T313_EXP)
			FSM_TEST_COND (ATM_CONNECT_ACK)
			FSM_TEST_COND (ATM_REL_ANY)
			FSM_TEST_LOGIC ("Connect Request (8)")
			FSM_PROFILE_SECTION_OUT (state3_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 4, state4_enter_exec, ;, "T313_EXP", "", "Connect Request (8)", "Release Request (11)", "tr_78", "ams_atm_call_dst_v3 [Connect Request (8) -> Release Request (11) : T313_EXP / ]")
				FSM_CASE_TRANSIT (1, 5, state5_enter_exec, ;, "ATM_CONNECT_ACK", "", "Connect Request (8)", "Active (10)", "tr_79", "ams_atm_call_dst_v3 [Connect Request (8) -> Active (10) : ATM_CONNECT_ACK / ]")
				FSM_CASE_TRANSIT (2, 2, state2_enter_exec, ;, "ATM_REL_ANY", "", "Connect Request (8)", "Release Indication (12)", "tr_73", "ams_atm_call_dst_v3 [Connect Request (8) -> Release Indication (12) : ATM_REL_ANY / ]")
				}
				/*---------------------------------------------------------*/



			/** state (Release Request (11)) enter executives **/
			FSM_STATE_ENTER_UNFORCED (4, "Release Request (11)", state4_enter_exec, "ams_atm_call_dst_v3 [Release Request (11) enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_dst_v3 [Release Request (11) enter execs]", state4_enter_exec)
				{
				if (!ATM_CONNECT_ACK)
					{
					/* Send a "release" message to the next	node.  	*/
					INSTALL_TRACE (tr_info);
					ams_atm_release_message_send (&tr_info, conn_handle_ptr [call_dsptr->to_src_port], 
							call_dsptr->call_ref, call_dsptr->to_src_retry_count, 
							call_dsptr->to_src_port, cause_value);
				
					/* Start the T308 timer and increment the counter. */
					T308_evhandle = ams_atm_timer_schedule (&tr_info, AMSC_ATM_TIMER_T308);
					T308_count++;
				
					/* Set the call status. */
					call_dsptr->status =  AMSC_ATM_CALL_STATUS_REL_REQUEST;
					}
				else
					{
					/* Receiving a CONNECT ACK in this state indicates that	*/
					/* the delays in the network from the preceding node	*/
					/* is greater than 4 sec. Ignore it.					*/
					}
				}
				FSM_PROFILE_SECTION_OUT (state4_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (9,"ams_atm_call_dst_v3")


			/** state (Release Request (11)) exit executives **/
			FSM_STATE_EXIT_UNFORCED (4, "Release Request (11)", "ams_atm_call_dst_v3 [Release Request (11) exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_dst_v3 [Release Request (11) exit execs]", state4_exit_exec)
				{
				/* Determine what caused the process to wake up. */
				intrpt_type = op_intrpt_type ();
				
				/* Reset the cause value variable. */
				cause_value = AMSC_ATM_REL_CAUSE_NONE;
				
				/* This state expects one of several events to occur:		*/
				/* 1. T308 timer expiration.								*/
				/* 2. Release message.										*/
				/* 3. Release complete message.								*/
				/* 4. Connect ACK while waiting for 3. This can happen		*/
				/*    for example, when there are delays greater than T313	*/
				/*    timer value for data coming from the previous node.	*/
				/* If the event is a timer expiration, handle the timer. */
				if (ATM_TIMER)
					{
					/* Verify that this is the T308 timer. */
					intrpt_code = op_intrpt_code ();
					if (intrpt_code != AMSC_ATM_TIMER_T308)
						ams_atm_protocol_violation ("Timer other than T308 expired.");
				
					/* Check if the T308 timer expired for a second time.   */
					/* The RELEASE message sent to the AAL layer via the    */
					/* ATM layer in this node.                                                              */
					if (T308_SECOND_EXP)
						{
				    	if (LTRACE_ACTIVE)
				    		{
				        	op_prg_odb_print_major (pid_string, 
				        				"Sending AA RELEASE Indication signal to ATM Layer module,",
				        				"which will forward the signal to the AAL module.", OPC_NIL);
				        	}
				                                
				    	/* Notify the Application of the call END. */
						ams_atm_cc_notify (atm_connection_handle, AMSC_RELEASE_Ind);
						}
					}
				else
					{
					/* This must be a stream interrupt.  Obtain the	*/
					/* signal packet and the message type.			*/
				
					/* Obtain the signalling packet pointer. */
					atm_signal_pkptr = (Packet*) op_pro_argmem_access ();
					if (atm_signal_pkptr == OPC_NIL)
						ams_atm_cdst_error ("Unable to get signal packet from argument memory.", OPC_NIL, OPC_NIL);
				
					/* Obtain the pertinent information stored	*/
					/* within the signalling packet.			*/
					if (op_pk_nfd_get (atm_signal_pkptr, "call reference", &call_ref) == OPC_COMPCODE_FAILURE ||
						op_pk_nfd_get (atm_signal_pkptr, "message type", &message_type) == OPC_COMPCODE_FAILURE ||
						op_pk_nfd_get (atm_signal_pkptr, "cause", &cause_value) == OPC_COMPCODE_FAILURE)
						{
						ams_atm_cdst_error ("Unable to get information from signal packet.", OPC_NIL, OPC_NIL);
						}
				
					/* Verify that the call reference value is valid. */
					if (call_ref != call_dsptr->call_ref)
						ams_atm_protocol_violation ("Call reference value in message is not valid.");
				
					/* Check if it is a CONNECT ACK message.	*/
					if (ATM_CONNECT_ACK)
						{
						/* Received a CONNECT ACK -- this indicates that the time	*/
						/* it took the CONNECT ACK to get from the previous node	*/
						/* is greater than the value for T313 timer.				*/
						if (LTRACE_ACTIVE)
							{
							op_prg_odb_print_major (pid_string, 
								"Ignoring the received CONNECT ACK message while waiting for",
								"a RELEASE COMPLETE message.", OPC_NIL);
							}
						}
					else
						{
						/* This must be a release completion message. Cancel the T308 timer. */
						INSTALL_TRACE (tr_info);
						ams_atm_timer_cancel (&tr_info, AMSC_ATM_TIMER_T308, T308_evhandle);
				
						if (LTRACE_ACTIVE)
							{
							op_prg_odb_print_major (pid_string, 
								"Sending AA RELEASE Confirm signal to ATM Layer module,",
								"which will forward the signal to the AAL module.", OPC_NIL);
							}
				
						/* Notify the AAL process that of the call END. */
						ams_atm_cc_notify (atm_connection_handle, AMSC_RELEASE_Con);
						}
					}
				
				}
				FSM_PROFILE_SECTION_OUT (state4_exit_exec)


			/** state (Release Request (11)) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_atm_call_dst_v3 [Release Request (11) trans conditions]", state4_trans_conds)
			FSM_INIT_COND (T308_SECOND_EXP || ATM_REL_ANY)
			FSM_TEST_COND (T308_FIRST_EXP || ATM_CONNECT_ACK)
			FSM_TEST_LOGIC ("Release Request (11)")
			FSM_PROFILE_SECTION_OUT (state4_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 6, state6_enter_exec, ;, "T308_SECOND_EXP || ATM_REL_ANY", "", "Release Request (11)", "NULL", "tr_81", "ams_atm_call_dst_v3 [Release Request (11) -> NULL : T308_SECOND_EXP || ATM_REL_ANY / ]")
				FSM_CASE_TRANSIT (1, 4, state4_enter_exec, ;, "T308_FIRST_EXP || ATM_CONNECT_ACK", "", "Release Request (11)", "Release Request (11)", "tr_82", "ams_atm_call_dst_v3 [Release Request (11) -> Release Request (11) : T308_FIRST_EXP || ATM_CONNECT_ACK / ]")
				}
				/*---------------------------------------------------------*/



			/** state (Active (10)) enter executives **/
			FSM_STATE_ENTER_UNFORCED (5, "Active (10)", state5_enter_exec, "ams_atm_call_dst_v3 [Active (10) enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_dst_v3 [Active (10) enter execs]", state5_enter_exec)
				{
				if (LTRACE_ACTIVE)
					{
					sprintf (disp_string, 
						"CONNECT ACK message from network for call with reference # = %d/%d.", 
						call_ref, call_dsptr->to_src_retry_count);
					op_prg_odb_print_major (pid_string, "Received CELL from ATM Translation module.", 
						disp_string, OPC_NIL);
					}
				
				/* Destroy the signalling packet. */
				op_pk_destroy (atm_signal_pkptr);
				
				/* Set the call status. */
				call_dsptr->status =  AMSC_ATM_CALL_STATUS_ACTIVE;
				}
				FSM_PROFILE_SECTION_OUT (state5_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (11,"ams_atm_call_dst_v3")


			/** state (Active (10)) exit executives **/
			FSM_STATE_EXIT_UNFORCED (5, "Active (10)", "ams_atm_call_dst_v3 [Active (10) exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_dst_v3 [Active (10) exit execs]", state5_exit_exec)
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
					/* Obtain the AAL to ATM primitive. */
					if_iciptr = op_intrpt_ici ();
					if (if_iciptr == OPC_NIL ||
						op_ici_attr_get (if_iciptr, "primitive", &primitive) == OPC_COMPCODE_FAILURE)
						{
						ams_atm_cdst_error ("Unable to get primitive from ICI.", OPC_NIL, OPC_NIL);
						}
				
					if (primitive == AMSC_AA_RELEASE_Ind)
						{
						if (LTRACE_ACTIVE)
							{
							op_prg_odb_print_major (pid_string, 
								"Received RELEASE Indication from AAL (SSCOP).", OPC_NIL);
							}
				
						/* The transition conditions will cause the process		*/
						/* to go to the NULL state which will kill this process	*/
						}
						
					else if (primitive == AMSC_RELEASE_Req)
						{
						if (LTRACE_ACTIVE)
							{
							op_prg_odb_print_major (pid_string, 
								"Received RELEASE Request signal from Application via Call Control.", OPC_NIL);
							}
						
						/* The transition conditions will cause the process	*/
						/* to go to the "Release Request (11)" state which	*/
						/* will send a release message.						*/
				
						}
					else
						ams_atm_protocol_violation ("Received unexpected interrupt from APL; expected RELEASE Req signal.");
				
				
					/* Set the release cause value. */
					cause_value = AMSC_ATM_REL_CAUSE_NORMAL;
				
					}
				else if (FAILURE_EVENT)
					{
					/* Do nothing	*/
					}
				else
					{
					/* This must be a stream interrupt.  Obtain the	*/
					/* signal packet and the message type.			*/
				
					/* Obtain the signalling packet pointer. */
					atm_signal_pkptr = (Packet*) op_pro_argmem_access ();
					if (atm_signal_pkptr == OPC_NIL)
						ams_atm_cdst_error ("Unable to get signal packet from argument memory.", OPC_NIL, OPC_NIL);
				
					/* Obtain the pertinent information stored	*/
					/* within the signalling packet.			*/
					if (op_pk_nfd_get (atm_signal_pkptr, "call reference", &call_ref) == OPC_COMPCODE_FAILURE ||
						op_pk_nfd_get (atm_signal_pkptr, "message type", &message_type) == OPC_COMPCODE_FAILURE ||
						op_pk_nfd_get (atm_signal_pkptr, "cause", &cause_value) == OPC_COMPCODE_FAILURE)
						{
						ams_atm_cdst_error ("Unable to get information from signal packet.", OPC_NIL, OPC_NIL);
						}
				
					/* Verify that the call reference value is valid. */
					if (call_ref != call_dsptr->call_ref)
						ams_atm_protocol_violation ("Call reference value in message is not valid.");
					}
				}
				FSM_PROFILE_SECTION_OUT (state5_exit_exec)


			/** state (Active (10)) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_atm_call_dst_v3 [Active (10) trans conditions]", state5_trans_conds)
			FSM_INIT_COND (ATM_RELEASE_REQ)
			FSM_TEST_COND (ATM_REL_ANY || AA_RELEASE_IND || FAILURE_EVENT)
			FSM_TEST_LOGIC ("Active (10)")
			FSM_PROFILE_SECTION_OUT (state5_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 4, state4_enter_exec, ;, "ATM_RELEASE_REQ", "", "Active (10)", "Release Request (11)", "tr_85", "ams_atm_call_dst_v3 [Active (10) -> Release Request (11) : ATM_RELEASE_REQ / ]")
				FSM_CASE_TRANSIT (1, 2, state2_enter_exec, ;, "ATM_REL_ANY || AA_RELEASE_IND || FAILURE_EVENT", "", "Active (10)", "Release Indication (12)", "tr_86", "ams_atm_call_dst_v3 [Active (10) -> Release Indication (12) : ATM_REL_ANY || AA_RELEASE_IND || FAILURE_EVENT / ]")
				}
				/*---------------------------------------------------------*/



			/** state (NULL) enter executives **/
			FSM_STATE_ENTER_UNFORCED (6, "NULL", state6_enter_exec, "ams_atm_call_dst_v3 [NULL enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_dst_v3 [NULL enter execs]", state6_enter_exec)
				{
				/* Free the VPI/VCI allocated to the call if	*/
				/* the reason for its connection release is not	*/
				/* an unacceptable value of the VPI/VCI.		*/
				if ((cause_value != AMSC_ATM_REL_CAUSE_VPI_VCI_UNACC)  && (cause_value != AMSC_ATM_REL_CAUSE_USER_CELL_RATE))
					{
					if ((call_dsptr != OPC_NIL) && (call_dsptr->conn_type == AtmC_Conn_Type_SPVP))
						{
						if (call_dsptr->to_src_vpi != AMSC_ATM_VPI_UNSET)
							{
							/* The PVP could not be setup on the	*/
							/* incoming port. Free the VP.			*/
							ams_atm_vp_free (atm_state_ptr, call_dsptr->to_src_port, 
								call_dsptr->to_src_vpi);
							
							/* Decrement the number of calls on this node	*/
							ams_atm_node_call_count_decrement (atm_state_ptr);
							
							/* Decrement the number of calls on this port	*/
							ams_atm_port_call_count_decrement (atm_state_ptr, call_dsptr->to_src_port);
							
							if (RTE_PROTOCOL_IS_PNNI && (atm_state_ptr->node_type == AtmC_NNI_Node))
								{
								/* Interrupt the pnni module indicating change in bandwidth allocation	*/ 
								ams_atm_call_dst_pnni_module_intrpt (call_dsptr->to_src_port, call_dsptr->qos_desc.the_class);
								}
							}
						}
					else
						{
						if (call_dsptr != OPC_NIL)
							{
							/* Decrement the call count if this is not a VC setup	*/
							/* within the PVP										*/
							if (!((call_dsptr->to_src_vpi > AMSC_ATM_DEFAULT_VPI) && (call_dsptr->conn_type == AtmC_Conn_Type_SVC)))
								{
								/* Decrement the number of calls on this node	*/
								ams_atm_node_call_count_decrement (atm_state_ptr);
								
								/* Decrement the number of calls on this port	*/
								ams_atm_port_call_count_decrement (atm_state_ptr, call_dsptr->to_src_port);
								}
							
							/* Free the VP/VC for future use.			*/
							ams_atm_vp_vc_free (atm_state_ptr, call_dsptr->to_src_port, 
								call_dsptr->to_src_vpi, call_dsptr->to_src_vci);
						
							if (RTE_PROTOCOL_IS_PNNI && (atm_state_ptr->node_type == AtmC_NNI_Node))
								{
								/* Interrupt the pnni module indicating change in bandwidth allocation	*/ 
								ams_atm_call_dst_pnni_module_intrpt (call_dsptr->to_src_port, call_dsptr->qos_desc.the_class);
								}
							}
						}
					}
				
				/* Remove the call from the call list only if	*/
				/* one was allocated.							*/
				if ((VC_AVAIL) || 
					((call_dsptr != OPC_NIL) &&
					(call_dsptr->conn_type == AtmC_Conn_Type_SPVP)))
					{
					op_ici_destroy (call_dsptr->vc_handle_ptr);
					ams_atm_call_remove (atm_state_ptr->call_mapping, call_dsptr->call_ref);
					}
				
				/* Destroy this process.						*/
				if (op_pro_destroy (op_pro_self ()) == OPC_COMPCODE_FAILURE)
					ams_atm_cdst_error ("Unable to terminate process.", OPC_NIL, OPC_NIL);
				}
				FSM_PROFILE_SECTION_OUT (state6_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (13,"ams_atm_call_dst_v3")


			/** state (NULL) exit executives **/
			FSM_STATE_EXIT_UNFORCED (6, "NULL", "ams_atm_call_dst_v3 [NULL exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_dst_v3 [NULL exit execs]", state6_exit_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state6_exit_exec)


			/** state (NULL) transition processing **/
			FSM_TRANSIT_MISSING ("NULL")
				/*---------------------------------------------------------*/



			/** state (call rejected) enter executives **/
			FSM_STATE_ENTER_FORCED (7, "call rejected", state7_enter_exec, "ams_atm_call_dst_v3 [call rejected enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_dst_v3 [call rejected enter execs]", state7_enter_exec)
				{
				/* Send a "release complete" message to the previous	*/
				/* node.  												*/
				INSTALL_TRACE (tr_info);
				if (VC_AVAIL)
					{
					ams_atm_release_complete_message_send (&tr_info, conn_handle_ptr [call_dsptr->to_src_port], 
							call_dsptr->call_ref, call_dsptr->to_src_retry_count, 
							call_dsptr->to_src_port, cause_value, OPC_NIL);
					}
				else
					{
					ams_atm_release_complete_message_send (&tr_info, conn_handle_ptr [port_value], 
						call_ref, call_retry_count, port_value, cause_value, OPC_NIL);
					}
				}
				FSM_PROFILE_SECTION_OUT (state7_enter_exec)

			/** state (call rejected) exit executives **/
			FSM_STATE_EXIT_FORCED (7, "call rejected", "ams_atm_call_dst_v3 [call rejected exit execs]")


			/** state (call rejected) transition processing **/
			FSM_TRANSIT_FORCE (6, state6_enter_exec, ;, "default", "", "call rejected", "NULL", "tr_88", "ams_atm_call_dst_v3 [call rejected -> NULL : default / ]")
				/*---------------------------------------------------------*/



			/** state (Call Init) enter executives **/
			FSM_STATE_ENTER_FORCED (8, "Call Init", state8_enter_exec, "ams_atm_call_dst_v3 [Call Init enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_dst_v3 [Call Init enter execs]", state8_enter_exec)
				{
				/* This state handles a "setup" message.  */
				
				/* Obtain the signalling packet pointer. */
				atm_signal_pkptr = (Packet*) op_pro_argmem_access ();
				if (atm_signal_pkptr == OPC_NIL)
					ams_atm_cdst_error ("Unable to get signal packet from argument memory.", OPC_NIL, OPC_NIL);
				
				/* Obtain the call setup information from the cell. */
				/* Note that since this node is the destination,	*/
				/* The local minor port would be stored in the 		*/
				/* called party minor port field of the setup packet*/
				if (op_pk_nfd_get (atm_signal_pkptr, "call reference",   	 	&call_ref)				== OPC_COMPCODE_FAILURE || 
					op_pk_nfd_get (atm_signal_pkptr, "call retry count",     	&call_retry_count)  	== OPC_COMPCODE_FAILURE ||
					op_pk_nfd_get (atm_signal_pkptr, "user cell rate",   	 	&traf_contract_ptr)		== OPC_COMPCODE_FAILURE || 
					op_pk_nfd_get (atm_signal_pkptr, "AAL type",   	 		 	&AAL_type)				== OPC_COMPCODE_FAILURE ||
					op_pk_nfd_get (atm_signal_pkptr, "called party address", 	&dest_addr)				== OPC_COMPCODE_FAILURE ||
					op_pk_nfd_get (atm_signal_pkptr, "called party minor port",	&local_minor_port)		== OPC_COMPCODE_FAILURE ||
					op_pk_nfd_get (atm_signal_pkptr, "called party SAP", 	 	&dest_SAP)				== OPC_COMPCODE_FAILURE ||
					op_pk_nfd_get (atm_signal_pkptr, "calling party address",	&calling_party_address)	== OPC_COMPCODE_FAILURE ||
					op_pk_nfd_get (atm_signal_pkptr, "calling party minor port",&remote_minor_port)		== OPC_COMPCODE_FAILURE ||
					op_pk_nfd_get (atm_signal_pkptr, "connection ID VPI",	 	&vpi_value)				== OPC_COMPCODE_FAILURE ||
					op_pk_nfd_get (atm_signal_pkptr, "connection ID VCI",	 	&vci_value)				== OPC_COMPCODE_FAILURE ||
					op_pk_nfd_get (atm_signal_pkptr, "conn_type",	 			&conn_type)				== OPC_COMPCODE_FAILURE ||
					op_pk_nfd_get (atm_signal_pkptr, "QoS class",	 	 	  	&qos_class)				== OPC_COMPCODE_FAILURE ||
					op_pk_nfd_get (atm_signal_pkptr, "called party soft PVPC",	&egress_vpi)			== OPC_COMPCODE_FAILURE ||
					op_pk_nfd_get (atm_signal_pkptr, "called party soft PVCC",	&egress_vci)			== OPC_COMPCODE_FAILURE ||
					op_pk_nfd_get (atm_signal_pkptr, "called party egress port",&egress_port_name)		== OPC_COMPCODE_FAILURE ||
					op_pk_nfd_get (atm_signal_pkptr, "QoS parameters",			&qos_parms_ptr)			== OPC_COMPCODE_FAILURE ||
					op_pk_nfd_get (atm_signal_pkptr, "source node objid",		&src_node_objid)		== OPC_COMPCODE_FAILURE)
					{
					ams_atm_cdst_error ("Unable to get call setup information from signal packet.", OPC_NIL, OPC_NIL);
					}
				
				/* Check if we have a valid port number available	*/
				/* It can be possible that unconnected port numbers	*/
				/* have been configured on the PVCs and thus no		*/
				/* valid connected port can be found				*/
				/* If there is no valid port number is found then 	*/
				/* set the port name as "Unassigned" (default value)*/
				if (ams_atm_obtain_int_port_from_port_name (atm_state_ptr, egress_port_name) == -1)
					{
					/* Free the memory that was returned by nfd get	*/
					op_prg_mem_free (egress_port_name);
					
					/* Allocate new memory to hold "Unassigned"		*/
					egress_port_name = (char*) op_prg_mem_alloc (strlen ("Unassigned") + 1);
					
					/* Change egress port name to be "Unassigned"	*/
					strcpy (egress_port_name, "Unassigned");
					}
						
				if (op_pk_nfd_is_set (atm_signal_pkptr, "calling party node ID"))
					{
					op_pk_nfd_get (atm_signal_pkptr, "calling party node ID",	&calling_party_node_id);
					}
				
				if (op_pk_nfd_is_set (atm_signal_pkptr, "called party node ID"))
					{
					op_pk_nfd_get (atm_signal_pkptr, "called party node ID", 	&called_party_node_id);
				  	}
				
				/* The "AAL parameters" field, if present, carries the AAL		*/
				/* parameters from the AAL */
				/* to the ATM mgmt module to be sent to the other side AAL.		*/
				/* If this parameter is NIL, then there is no extra inofrmation */
				/* to be carried to the other side and so set the structure 	*/
				/* to OPC_NIL. The "setup message send" procedure on finding  	*/
				/* the struct is NIL would not set this field in the SETUP 		*/
				/* packet.														*/
				if (op_pk_nfd_is_set (atm_signal_pkptr, "AAL parameters") == OPC_TRUE)
					{
					if (op_pk_nfd_get (atm_signal_pkptr, "AAL parameters", &aal_params_struct_ptr) == OPC_COMPCODE_FAILURE)
						{
						ams_atm_cdst_error ("Unable to get AAL parameters information from signal packet.", OPC_NIL, OPC_NIL);
						}
					}
				else
					{
					aal_params_struct_ptr = OPC_NIL;
					}
				
				if (op_pk_nfd_is_set (atm_signal_pkptr, "route_info"))
					{
					if (op_pk_nfd_access (atm_signal_pkptr, "route_info", &temp_route_info_ptr) == OPC_COMPCODE_FAILURE)
						ams_atm_cdst_error ("Unable to get route information from SETUP Packet", OPC_NIL, OPC_NIL);
					
					/* Since we are destorying the packet we need to make a copy of the list	*/
					if (temp_route_info_ptr->text_route_list_ptr != OPC_NIL)
						{
						route_list_ptr = op_prg_list_create ();
						
						while (op_prg_list_size (temp_route_info_ptr->text_route_list_ptr) > 0)
							{	
							temp_str = (char*) op_prg_list_remove (temp_route_info_ptr->text_route_list_ptr, OPC_LISTPOS_HEAD);
							op_prg_list_insert (route_list_ptr, temp_str, OPC_LISTPOS_TAIL);
							}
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
				
				if ((route_list_ptr != OPC_NIL) || (record_route_lptr != OPC_NIL))
					{
					start_time = op_pk_creation_time_get (atm_signal_pkptr);
					}
				
				/* convert the call ref integer value into a string */
				/* for tracing purposes.							*/
				sprintf (call_ref_trace_str, "ams_atm_call_ref_%d", call_ref);
				
				sprintf (pvp_call_ref_trace_str, "pvp_call_ref_%d", call_ref);
				
				if (LTRACE_ACTIVE)
					{
					sprintf (disp_string, "SETUP message from network for call with reference # = %d/%d.", call_ref, call_retry_count);
					op_prg_odb_print_major (pid_string, "Received CELL from ATM Translation module.", 
						disp_string, OPC_NIL);
					}
				
				/* Determine which input port the cell arrived on.	*/
				/* The same port will be used as the output port	*/
				/* for the return cells.							*/
				/* The port value is stored in the last field of 	*/
				/* signalling packet.								*/
				if (op_pk_fd_get (atm_signal_pkptr, op_pk_fd_max_index (atm_signal_pkptr), &port_value) == OPC_COMPCODE_FAILURE)
					ams_atm_cdst_error ("Unable to get port value from signal packet.", OPC_NIL, OPC_NIL);
				
				/* Destroy the signalling packet. */
				op_pk_destroy (atm_signal_pkptr);
				
				/* Check for the reverse direction support for the	*/
				/* received traffic contract. Set a flag to 		*/
				/* indicate this.									*/
				rev_dir_flag = OPC_TRUE;
				
				/* check if we can support a new call on this node	*/
				max_node_call_count_reached = ams_atm_max_node_call_count_reached (atm_state_ptr);
				if (max_node_call_count_reached == OPC_TRUE)
					{
					vc_available_flag = OPC_FALSE;
					cause_value = AMSC_ATM_REL_CAUSE_USER_CELL_RATE;
					}
				
				/* Check if this is a PVP setup request.			*/
				if (max_node_call_count_reached == OPC_FALSE && 
					conn_type == AtmC_Conn_Type_SPVP)
					{
					if (vpi_value == AMSC_ATM_VPI_UNSET)
						{
						/* This is a request for PVP setup. Check 		*/
						/* whether VP1 supports the traffic contract	*/
						/* requested by the VP.							*/
						if (ams_atm_vp_supports_traffic (atm_state_ptr, port_value, AMSC_ATM_DEFAULT_VPI, traf_contract_ptr,
															qos_parms_ptr, qos_class, rev_dir_flag) == OPC_TRUE)
							{
							/* Allocate the VP on that port.			*/
							vpi_value = ams_atm_vp_alloc (atm_state_ptr, port_value, vpi_value, qos_class, traf_contract_ptr, qos_parms_ptr, rev_dir_flag);
							pvp_setup_flag = OPC_TRUE;
							use_vpi_vci_values = OPC_TRUE;
							
							/* Increment the number of calls on this node	*/
							ams_atm_node_call_count_increment (atm_state_ptr);
							
							/* Increment the number of calls on this port	*/
							ams_atm_port_call_count_increment (atm_state_ptr, port_value);
							
							if (RTE_PROTOCOL_IS_PNNI && (atm_state_ptr->node_type == AtmC_NNI_Node))
								{
								/* Interrupt the pnni module indicating change in bandwidth allocation	*/ 
								ams_atm_call_dst_pnni_module_intrpt (port_value, qos_class);
								}
						
							if (LTRACE_PVP_ACTIVE)
								{
								sprintf (disp_string, "A PVP is being setup on incoming port (%d) with VPI (%d)", port_value, vpi_value);
								op_prg_odb_print_major (pid_string, disp_string, OPC_NIL);
								}
							}
						else
							{
							/* VP1 does not support the traffic. Do not	*/
							/* setup the VP.							*/
							vc_available_flag = OPC_FALSE;
							
							if (LTRACE_PVP_ACTIVE)
								{
								sprintf (disp_string, "The traffic contract requested by the PVP cannot be supported by incoming port (%d)", port_value);
								op_prg_odb_print_major (pid_string, disp_string, "Reject the PVP and destroy this process", OPC_NIL);
								}
							}
						}
					else
						{
						/* When the 'connect' message is sent, don't use	*/
						/* the VPI and VCI values.							*/
						use_vpi_vci_values = OPC_FALSE;
				
						if (ams_atm_vp_is_free (atm_state_ptr, port_value, vpi_value) == OPC_TRUE)
							{
							/* There is no conflict.					*/
							/* Check for support of QoS and Bandwidth   */
							/* requirements.							*/
							if (ams_atm_vp_supports_traffic (atm_state_ptr, port_value, AMSC_ATM_DEFAULT_VPI, 
								traf_contract_ptr, qos_parms_ptr, qos_class, rev_dir_flag) == OPC_TRUE)
								{
								ams_atm_vp_alloc (atm_state_ptr, port_value, vpi_value, qos_class, traf_contract_ptr, qos_parms_ptr, rev_dir_flag);
								
								/* Increment the number of calls on this node	*/
								ams_atm_node_call_count_increment (atm_state_ptr);
								
								/* Increment the number of calls on this port	*/
								ams_atm_port_call_count_increment (atm_state_ptr, port_value);
								
								if (RTE_PROTOCOL_IS_PNNI && (atm_state_ptr->node_type == AtmC_NNI_Node))
									{
									/* Interrupt the pnni module indicating change in bandwidth allocation	*/ 
									ams_atm_call_dst_pnni_module_intrpt (port_value, qos_class);
									}
								
								pvp_setup_flag = OPC_TRUE;
								}
							else	
								{
								/* VP1 does not support the traffic. Do not	*/
								/* setup the VP.							*/
								vc_available_flag = OPC_FALSE;
				
								/* Set the cause value that will be relayed by the	*/
								/* 'release' message.								*/
								cause_value = AMSC_ATM_REL_CAUSE_USER_CELL_RATE;
								}
							}
						else
							{
							/* There is a conflict. Print an error  	*/
							/* message to report the fault.				*/
							sprintf (disp_string, "Allocation of VPI failed for call # %d", call_ref);
							ams_atm_cdst_error (disp_string, "Received a SETUP with conflicting values", OPC_NIL);			
							}
						}
					}
				else if (max_node_call_count_reached == OPC_FALSE &&
						 conn_type != AtmC_Conn_Type_SPVP)
					{
					/* Determine if the VPI and VCI values are set, or	*/
					/* if they need to be set.							*/
					if ((vpi_value == AMSC_ATM_VPI_UNSET) || (vci_value == AMSC_ATM_VCI_UNSET))
						{
						/* The VPI and VCI values must be set. */
						status = ams_atm_avail_vp_vc_find (atm_state_ptr, port_value, &vpi_value, &vci_value, 
							traf_contract_ptr, qos_parms_ptr, qos_class, rev_dir_flag, OPC_NIL);
						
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
				
							if (LTRACE_ACTIVE)
								{
								sprintf (disp_string, "Insufficient resources for call with reference # = %d/%d.", call_ref, call_retry_count);
								op_prg_odb_print_major (pid_string, "Attempted to allocate VP/VC for call.", 
									disp_string, OPC_NIL);
								}
							}
						else
							{
							vc_available_flag = OPC_TRUE;
							}
					   
						/* If a 'connect' message is to be sent, use the 	*/
						/* just-obtained VPI and VCI values.				*/
						/* It is OK to set it even when there is no VP/VC 	*/
						/* available, as in such a case there will be no 	*/
						/* CONNECT message sent.							*/
						use_vpi_vci_values = OPC_TRUE;
						}
					else
						{
						/* When the 'connect' message is sent, don't use	*/
						/* the VPI and VCI values.							*/
						use_vpi_vci_values = OPC_FALSE;
						
						/* The VPI and VCI values may conflict with		*/
						/* values already assisgned by this node. Check	*/
						/* for a conflict, which is indicated by the 	*/
						/* fact that the VP and VC specified are		*/
						/* already in use.								*/
						if (ams_atm_vp_vc_is_free (atm_state_ptr, port_value, vpi_value, 
							vci_value, &other_call_ref) == OPC_TRUE)
							{
							/* There is no conflict.					*/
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
				
								/* Set the cause value that will be relayed by the	*/
								/* 'release' message.								*/
								cause_value = AMSC_ATM_REL_CAUSE_USER_CELL_RATE;
								}
							}
						else
							{
							/* There is a conflict. Print an error  	*/
							/* message to report the fault.				*/
							sprintf (disp_string, "Allocation of VPI/VCI failed for call # %d", call_ref);
							ams_atm_cdst_error (disp_string, "Received a SETUP with conflicting values", OPC_NIL);			
							}
						}
					}
				
				
				}
				FSM_PROFILE_SECTION_OUT (state8_enter_exec)

			/** state (Call Init) exit executives **/
			FSM_STATE_EXIT_FORCED (8, "Call Init", "ams_atm_call_dst_v3 [Call Init exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_dst_v3 [Call Init exit execs]", state8_exit_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state8_exit_exec)


			/** state (Call Init) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_atm_call_dst_v3 [Call Init trans conditions]", state8_trans_conds)
			FSM_INIT_COND ((VC_AVAIL) || (VP_SETUP))
			FSM_TEST_COND (!VC_AVAIL)
			FSM_TEST_LOGIC ("Call Init")
			FSM_PROFILE_SECTION_OUT (state8_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 1, state1_enter_exec, ;, "(VC_AVAIL) || (VP_SETUP)", "", "Call Init", "Call Present (6)", "tr_90", "ams_atm_call_dst_v3 [Call Init -> Call Present (6) : (VC_AVAIL) || (VP_SETUP) / ]")
				FSM_CASE_TRANSIT (1, 7, state7_enter_exec, ;, "!VC_AVAIL", "", "Call Init", "call rejected", "tr_91", "ams_atm_call_dst_v3 [Call Init -> call rejected : !VC_AVAIL / ]")
				}
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"ams_atm_call_dst_v3")
		}
	}




void
_op_ams_atm_call_dst_v3_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
#if defined (OPD_ALLOW_ODB)
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = __LINE__+1;
#endif

	FIN_MT (_op_ams_atm_call_dst_v3_diag ())

	if (1)
		{

		/* Diagnostic Block */

		BINIT
		{
		/* Display connection information, if requested. */
		if (LTRACE_CONNECT_ACTIVE)
			{
			char	objid_string [256];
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
_op_ams_atm_call_dst_v3_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_ams_atm_call_dst_v3_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_ams_atm_call_dst_v3_svar function. */
#undef atm_state_ptr
#undef call_dsptr
#undef my_pro_id
#undef my_prohandle
#undef pid_string
#undef my_id
#undef route_info_ptr
#undef layer_module_id
#undef tlx_module_id
#undef to_layer_stream_index
#undef tr_info
#undef debug_mode
#undef cause_value
#undef use_vpi_vci_values
#undef T308_evhandle
#undef T313_evhandle
#undef T308_count
#undef call_ref_trace_str
#undef conn_handle_ptr
#undef atm_connection_handle
#undef nbr_data_ptr
#undef node_id
#undef node_name
#undef route_list_ptr
#undef start_time
#undef qos_category
#undef pvp_call_ref_trace_str
#undef dyn_rte_protocol
#undef pnni_module_objid
#undef pnni_metric
#undef record_route_lptr

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_ams_atm_call_dst_v3_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_ams_atm_call_dst_v3_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (ams_atm_call_dst_v3)",
		sizeof (ams_atm_call_dst_v3_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_ams_atm_call_dst_v3_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	ams_atm_call_dst_v3_state * ptr;
	FIN_MT (_op_ams_atm_call_dst_v3_alloc (obtype))

	ptr = (ams_atm_call_dst_v3_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "ams_atm_call_dst_v3 [INIT enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_ams_atm_call_dst_v3_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	ams_atm_call_dst_v3_state		*prs_ptr;

	FIN_MT (_op_ams_atm_call_dst_v3_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (ams_atm_call_dst_v3_state *)gen_ptr;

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
	if (strcmp ("cause_value" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->cause_value);
		FOUT
		}
	if (strcmp ("use_vpi_vci_values" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->use_vpi_vci_values);
		FOUT
		}
	if (strcmp ("T308_evhandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->T308_evhandle);
		FOUT
		}
	if (strcmp ("T313_evhandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->T313_evhandle);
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
	if (strcmp ("nbr_data_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->nbr_data_ptr);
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
	if (strcmp ("route_list_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->route_list_ptr);
		FOUT
		}
	if (strcmp ("start_time" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->start_time);
		FOUT
		}
	if (strcmp ("qos_category" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->qos_category);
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
	if (strcmp ("record_route_lptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->record_route_lptr);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

