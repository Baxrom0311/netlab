/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/atm/ams_atm_signaling.pr.c (77886 bytes, 2051 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* Process model C form file: ams_atm_signaling.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char ams_atm_signaling_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_runsim 7 6B12F4DE 6B12F4DE 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                 ";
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
#include <ams_atm_ima_support.h>
#include <oms_dist_support.h>

/* Defines for transition conditions. */
#define	WAIT				((intrpt_type == OPC_INTRPT_SELF) && \
							(intrpt_code == 0))

#define NOTIFY_COMPLETE  	(ams_neighbor_notify_is_complete (nbr_data_ptr) == OPC_TRUE) 

#define EVENT_STORED		(stored_event_flag == OPC_TRUE)

#define ATM_CELL			((intrpt_type == OPC_INTRPT_STRM) && (!EVENT_STORED))

#define CALL_CONTROL_INTRPT	((intrpt_type == OPC_INTRPT_REMOTE) &&		\
							 (intrpt_code != AMSC_NEIGHBOR_NOTIFY) &&	\
							 (intrpt_code != AMSC_ATM_FAILURE_EVENT) &&	\
							 (!EVENT_STORED))

#define ELEMENT_RECOVER		(intrpt_type == OPC_INTRPT_RECOVER)

#define FAIL_INTRUPT		((intrpt_type == OPC_INTRPT_REMOTE) &&		\
							 (intrpt_code == AMSC_ATM_FAILURE_EVENT) && \
							 (!EVENT_STORED))
							
#define AAL_SETUP_REQ		(aal_primitive == AMSC_SETUP_Req)

#define SIGVC_ESTAB_Con		(aal_primitive == AMSC_SETUP_Con)

#define AA_RELEASE_IND		(aal_primitive == AMSC_AA_RELEASE_Ind)

#define RELEASE_REQ			(aal_primitive == AMSC_RELEASE_Req)

#define ATM_SETUP		 	(message_type == AMSC_ATM_TYPE_SETUP)

#define ATM_CALL_PROC	 	(message_type == AMSC_ATM_TYPE_CALL_PROC)

#define ATM_CONNECT		 	(message_type == AMSC_ATM_TYPE_CONNECT)

#define ATM_CONNECT_ACK		(message_type == AMSC_ATM_TYPE_CONNECT_ACK)

#define ATM_RELEASE			(message_type == AMSC_ATM_TYPE_RELEASE)

#define ATM_RELEASE_CMPL	(message_type == AMSC_ATM_TYPE_RELEASE_CMPL)

#define ATM_SIGNAL_OTHER	(ATM_CALL_PROC || ATM_CONNECT || ATM_CONNECT_ACK || 	\
							  ATM_RELEASE || ATM_RELEASE_CMPL)


/* Defines for 'if' conditional expressions within states. */
#define LTRACE_ACTIVE		(debug_mode &&								\
							 (op_prg_odb_ltrace_active ("ams") ||		\
							  op_prg_odb_ltrace_active ("ams_atm") ||	\
							  op_prg_odb_ltrace_active ("ams_atm_mgmt")))

#define LTRACE_DB_ACTIVE		(op_prg_odb_ltrace_active ("db_all"))

#define LTRACE_CONNECT_ACTIVE 	(LTRACE_DB_ACTIVE || op_prg_odb_ltrace_active ("connect"))

#define LTRACE_STATE_ACTIVE 	(LTRACE_DB_ACTIVE || op_prg_odb_ltrace_active ("state"))

#define LTRACE_CALL_ACTIVE	 	(LTRACE_DB_ACTIVE || op_prg_odb_ltrace_active ("call"))

#define NEIGHBOR_NOTIFY		((op_intrpt_type () == OPC_INTRPT_REMOTE) && \
							 (op_intrpt_code () == AMSC_NEIGHBOR_NOTIFY))

#define NEIGHBOR_NOTIFY_CHECK		((op_intrpt_type () == OPC_INTRPT_SELF) && \
									 (op_intrpt_code () == AMSC_ATM_NOTIFY_CHECK))

#define INSTALL_TRACE(trace_struct)	\
	trace_struct.label_trace = LTRACE_ACTIVE;

/* Procedure declarations. */
static void			ams_atm_mgmt_nbr_intrpt_proc (AmsT_Neighbor_Data*, AmsT_Neighbor_Desc*, void*);
static void			ams_atm_mgmt_mod_sv_init ();
static void			ams_atm_mgmt_error (const char*, const char*, const char*);
static void			ams_atm_sig_link_report_print_sched (void);
static Objid		ams_atm_sig_neighbor_node_id_get (Objid);
static void			ams_atm_sig_failure_info_add (AtmT_Failure_Info*, AtmT_Port_Desc*);
static void			ams_atm_defer_sigvc ();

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
	Objid	                  		my_id                                           ;	/* Information about this process, that will be   */
	                        		                                                	/* frequently accessed.*.                  */
	Objid	                  		my_node_objid                                   ;
	Prohandle	              		my_prohandle                                    ;
	int	                    		my_pro_id                                       ;
	char	                   		proc_model_name[20]                             ;
	char	                   		pid_string [128]                                ;
	Prohandle	              		route_pro_handle                                ;	/* Route lookup procedure from the routing module  */
	List	                   		stored_event_list                               ;	/* Certain requests from the higher layers could    */
	                        		                                                	/* not be complied with immediately due to service  */
	                        		                                                	/* unavailability. These requests are stored to be  */
	                        		                                                	/* processed later.                         */
	Boolean	                		stored_event_pending                            ;
	Objid	                  		call_control_module_id                          ;
	int	                    		to_call_control_stream_index                    ;
	int	                    		from_call_control_stream_index                  ;
	Boolean	                		debug_mode                                      ;	/* The debug mode should be initialized before each  */
	                        		                                                	/* invovation of the process. It is declared as a    */
	                        		                                                	/* state variable, so that it can be made available   */
	                        		                                                	/* in the function block too.                   */
	AtmT_ATM_State*	        		atm_state_ptr                                   ;	/* Variables that is used to store/share state   */
	                        		                                                	/* information with the other layers.          */
	AmsT_Neighbor_Data*	    		nbr_data_ptr                                    ;
	AtmT_Mgmt_Interface*	   		mgmt_if_ptr                                     ;
	AtmT_Trace_Info	        		tr_info                                         ;
	OmsT_Pr_Handle	         		own_process_record_handle                       ;
	AtmT_Connection_Handle*			conn_handle_ptr                                 ;
	Boolean*	               		pvx_source                                      ;
	List*	                  		trunk_report_list_ptr                           ;	/* Information regarding each trunk attached to the switch  */
	} ams_atm_signaling_state;

#define my_id                   		op_sv_ptr->my_id
#define my_node_objid           		op_sv_ptr->my_node_objid
#define my_prohandle            		op_sv_ptr->my_prohandle
#define my_pro_id               		op_sv_ptr->my_pro_id
#define proc_model_name         		op_sv_ptr->proc_model_name
#define pid_string              		op_sv_ptr->pid_string
#define route_pro_handle        		op_sv_ptr->route_pro_handle
#define stored_event_list       		op_sv_ptr->stored_event_list
#define stored_event_pending    		op_sv_ptr->stored_event_pending
#define call_control_module_id  		op_sv_ptr->call_control_module_id
#define to_call_control_stream_index		op_sv_ptr->to_call_control_stream_index
#define from_call_control_stream_index		op_sv_ptr->from_call_control_stream_index
#define debug_mode              		op_sv_ptr->debug_mode
#define atm_state_ptr           		op_sv_ptr->atm_state_ptr
#define nbr_data_ptr            		op_sv_ptr->nbr_data_ptr
#define mgmt_if_ptr             		op_sv_ptr->mgmt_if_ptr
#define tr_info                 		op_sv_ptr->tr_info
#define own_process_record_handle		op_sv_ptr->own_process_record_handle
#define conn_handle_ptr         		op_sv_ptr->conn_handle_ptr
#define pvx_source              		op_sv_ptr->pvx_source
#define trunk_report_list_ptr   		op_sv_ptr->trunk_report_list_ptr

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	ams_atm_signaling_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((ams_atm_signaling_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void
ams_atm_mgmt_mod_sv_init ()
	{
	/** This procedure initializes the state variables used	**/
	/** to keep track of the AMS module object IDs and 		**/
	/** stream indices.										**/
	FIN (ams_atm_mgmt_mod_sv_init ());

	/* Obtain the module's object ID. */
	my_id = op_id_self ();

	/* Obtain process ID of this ATM process for trace statements. */
	my_pro_id = op_pro_id (op_pro_self ());

	/* Set up the display string. */
	sprintf (pid_string, "ams_atm_mgmt PID (%d)", my_pro_id);

	/* Initialize variables required for event storage. */
	op_prg_list_init (&stored_event_list);
	stored_event_pending = OPC_FALSE;
	
	/* Initialize the variables. */
	call_control_module_id 			= OPC_OBJID_NULL;
	to_call_control_stream_index 	= OPC_INT_UNDEF;
	from_call_control_stream_index 	= OPC_INT_UNDEF;
	
	/* Initailize the parent-to-child memory	*/
	mgmt_if_ptr = (AtmT_Mgmt_Interface*) op_prg_mem_alloc (sizeof (AtmT_Mgmt_Interface));
	
	/* Trace information for message sending. */
	tr_info.pid_str = pid_string;

	/* Store state of debug mode. */
	debug_mode = op_sim_debug ();

	FOUT;
	}


static void
ams_atm_mgmt_nbr_intrpt_proc (AmsT_Neighbor_Data * PRG_ARG_UNUSED (ndata_ptr), 
	AmsT_Neighbor_Desc * ndesc_ptr, void * PRG_ARG_UNUSED (state_ptr))
	{
	AmsT_Neighbor_Verify_Desc	vdesc;
		
	/** This procedure handles a neighbor notification event in an AMS	**/
	/** ATM mgmt specific manner.  It determines the neighbor's object	**/
	/** ID and type, and verifies that there are a correct number of 	**/
	/** interconnections.												**/
	FIN (ams_atm_mgmt_nbr_intrpt_proc (ndata_ptr, ndesc_ptr, state_ptr));

	/* Switch based on the AMS type. */
	switch (ndesc_ptr->module_amstype)
		{
		case AMSC_MTYPE_CALL_CONTROL:
			{
			/* Build the verify desc data structure. */
			vdesc.mod_id 		= my_id;
			vdesc.nbr_id 		= ndesc_ptr->module_objid;
			vdesc.nbr_id_ptr 	= &call_control_module_id;
			vdesc.mod_name 		= "ATM Signaling";
			vdesc.nbr_name 		= "ATM Call Control";
			vdesc.nbr_type 		= AMSC_MTYPE_CALL_CONTROL;
			vdesc.from_nbr_strm_cnt 		= 1;
			vdesc.from_nbr_strm_index_ptr 	= &from_call_control_stream_index;
			vdesc.to_nbr_strm_cnt 			= 1;
			vdesc.to_nbr_strm_index_ptr 	= &to_call_control_stream_index;

			/* Verify that the neighbor has the correct characteristics. */
			ams_neighbor_verify (&vdesc);

			break;
			}

		default:
			{
			/* This is an unexpected neighbor notification.  Issue error message. */
			ams_atm_mgmt_error ("Received a neighbor notification from a module",
				"of an unexpected type.", OPC_NIL);

			break;
			}
		}

	/* If all of the neighbors have checked in, verify that all of the 	*/
	/* required module types have been located.  If not, then issue		*/
	/* an error message and exit the simulation.						*/
	if (ams_neighbor_notify_is_complete (nbr_data_ptr) == OPC_TRUE)
		{
		if (call_control_module_id == OPC_OBJID_NULL) 
			{
			/* At least one of the required module types is missing. Issue	*/
			/* error message.												*/
			ams_atm_mgmt_error ("Did not receive neighbor notifications from ",
				"AMSC_MTYPE_ATM_CALL_CONTROL", OPC_NIL);
			}
 		}

	FOUT;
	}


static void
ams_atm_sig_link_report_print_sched (void)
	{
	char					disp_string [128];
	char					link_name [128];
	Objid					trunk_report_export_id;
	int						row_count, row_counter;
	Objid					row_entry_objid;
	double					sched_time;
	int						trunk_report_export;
	int						link_failure_report_export;
	Objid					neighbor_node_objid;
	int						assoc_count, assoc_counter;
	Objid 					assoc_link_id;
	char					tmp_string [256];
	char					tmp_node_name [256];
	char*					tmp_str_ptr;
	static Boolean			trunk_file_sorted = OPC_FALSE;
	AtmT_Trunk_Report_Info* trunk_info = OPC_NIL;
	
	/** Schedule interrupts to print the trunk report	**/
	/** at specified times during the simulation		**/
	FIN (ams_atm_sig_link_report_print_sched (void));
	
	/* If trunks connected to this node have any	*/
	/* link report's export turned on schedule an 	*/
	/* interupt to handle the report 				*/
	assoc_count = op_topo_assoc_count (my_node_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_LKDUP);

	for (assoc_counter = 0; assoc_counter < assoc_count; assoc_counter++)
		{
		assoc_link_id = op_topo_assoc (my_node_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_LKDUP, assoc_counter);
		
		if (op_ima_obj_attr_exists (assoc_link_id, "ATM Link Failure Report Export"))
			{
			op_ima_obj_attr_get (assoc_link_id, "ATM Link Failure Report Export", &link_failure_report_export);
			}
		else
			{
			link_failure_report_export = OPC_COND_DISABLED;
			}
		
		if (op_ima_obj_attr_exists (assoc_link_id, "ATM Trunk Report Export"))
			{
			op_ima_obj_attr_get (assoc_link_id, "ATM Trunk Report Export", &trunk_report_export_id);
		
			row_count = op_topo_child_count (trunk_report_export_id, OPC_OBJTYPE_GENERIC);

			if (row_count > 0)
				{
				trunk_report_export = OPC_COND_ENABLED;
				}
			else
				{
				trunk_report_export = OPC_COND_DISABLED;
				}
			}
		else
			{
			trunk_report_export = OPC_COND_DISABLED;
			}
		
		if ((trunk_report_export == OPC_COND_ENABLED) ||
			(link_failure_report_export == OPC_COND_ENABLED))
			{
			neighbor_node_objid = op_topo_assoc (assoc_link_id, 
												OPC_TOPO_ASSOC_OUT, 
												OPC_OBJTYPE_NODE_FIX, 
												 0);
		
			if (neighbor_node_objid == my_node_objid)
				{
				neighbor_node_objid = op_topo_assoc (assoc_link_id, 
													 OPC_TOPO_ASSOC_OUT, 
													 OPC_OBJTYPE_NODE_FIX, 
													 1);
				}	
	
			/* The node with the higher node ID that is 	*/
			/* connected to the link will print the report	*/
			if (my_node_objid > neighbor_node_objid)
				{
				if (trunk_report_export == OPC_COND_ENABLED)
					{
					trunk_info = (AtmT_Trunk_Report_Info*) op_prg_mem_alloc (sizeof (AtmT_Trunk_Report_Info));
					trunk_info->link_objid = assoc_link_id;
					trunk_info->src_node_id = my_node_objid;
					trunk_info->dest_node_id = neighbor_node_objid;
					
					/* In ATM standard models, transmitters in ATM switches	*/
					/* have their names starting with pt_xxx. At this time	*/
					/* we will support trunk export for links between ATM	*/
					/* switches only. 										*/				
					op_ima_obj_attr_get (assoc_link_id, "transmitter a", tmp_string);
					
					tmp_str_ptr = OPC_NIL;
					tmp_str_ptr = strstr (tmp_string, "pt_");

					if (tmp_str_ptr == OPC_NIL)
						{
						op_prg_mem_free (trunk_info);
						continue;
						}
					else
						{
						/* Advance the pointer to end of pt_ */
						tmp_str_ptr += 3;
						}
					
					op_ima_obj_attr_get (my_node_objid, "name", tmp_node_name);

					if (strstr (tmp_string, tmp_node_name) != OPC_NIL)
						{
						trunk_info->src_port = atoi (tmp_str_ptr);
						op_ima_obj_attr_get (assoc_link_id, "transmitter b", tmp_string);
						
						tmp_str_ptr = OPC_NIL;
						tmp_str_ptr = strstr (tmp_string, "pt_");

						if (tmp_str_ptr != OPC_NIL)
							{
							/* Advance the pointer to end of pt_ */
							tmp_str_ptr += 3;
							
							trunk_info->dest_port = atoi (tmp_str_ptr);
							}
						else
							{
							op_prg_mem_free (trunk_info);
							continue;
							}							
						}
					else
						{
						trunk_info->dest_port = atoi (tmp_str_ptr);
						op_ima_obj_attr_get (assoc_link_id, "transmitter b", tmp_string);
						
						tmp_str_ptr = OPC_NIL;
						tmp_str_ptr = strstr (tmp_string, "pt_");

						if (tmp_str_ptr != OPC_NIL)
							{
							/* Advance the pointer to end of pt_ */
							tmp_str_ptr += 3;
							trunk_info->src_port = atoi (tmp_str_ptr);
							}
						else
							{
							op_prg_mem_free (trunk_info);
							continue;
							}
						}			
					
			    	trunk_info->num_spvcs = 0;
					trunk_info->static_bandwidth = 0;
					trunk_info->bandwidth_allocated = 0;
					trunk_info->int_port = -1;
					
					ams_atm_trunk_report_list_add (trunk_info);
				
					if (LTRACE_ACTIVE)
						{
						op_ima_obj_attr_get (assoc_link_id, "name", link_name);
						sprintf (disp_string, "%s (%d)", link_name, assoc_link_id);				
						op_prg_odb_print_major (pid_string, "Scheduling Trunk Report for Trunk:", 
												disp_string, OPC_NIL);
						}
									 
					for (row_counter = 0; row_counter < row_count; row_counter++)
						{
						row_entry_objid = op_topo_child (trunk_report_export_id, OPC_OBJTYPE_GENERIC, row_counter);
						
						op_ima_obj_attr_get (row_entry_objid, "time", &sched_time);

						if (sched_time > 0.0)
							op_intrpt_schedule_call (sched_time, assoc_link_id, 
											 ams_atm_trunk_report_print, atm_state_ptr);
						
						}
					
					if (trunk_file_sorted == OPC_FALSE)
						{
						trunk_file_sorted = OPC_TRUE;
						op_intrpt_schedule_call (OPC_INTRPT_SCHED_CALL_ENDSIM, assoc_link_id,
												 ams_atm_trunk_report_sorted_print, atm_state_ptr);
						}
					}
				
				if (link_failure_report_export == OPC_COND_ENABLED)
					{
					op_intrpt_schedule_call (OPC_INTRPT_SCHED_CALL_ENDSIM, assoc_link_id, 
											 ams_atm_link_fail_report_print, 
											 atm_state_ptr);
					}
				}
			}
		}

	FOUT;
	}


static Objid
ams_atm_sig_neighbor_node_id_get (Objid link_objid)
	{
	Objid			neighbor_node_objid;
	
	/** This function returns the neighbor node	**/
	/** Object ID given the link ID and the		**/
	/** current node ID							**/
	FIN (ams_atm_sig_neighbor_node_id_get (<args>));
	
	/* Get the neighbor node ID	*/
	neighbor_node_objid = op_topo_assoc (link_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_NODE_FIX, 0);
		
	/* If the node ID is my node ID, then 	*/
	/* get the neighbor node ID				*/
	if (neighbor_node_objid == my_node_objid)
		{
		neighbor_node_objid = op_topo_assoc (link_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_NODE_FIX, 1);
		}
	
	FRET (neighbor_node_objid);
	}


static void
ams_atm_sig_failure_info_add (AtmT_Failure_Info* failure_info, AtmT_Port_Desc* port_desc_ptr)
	{
	AtmT_VP_Desc*						vp_desc_ptr   = OPC_NIL;
	AtmT_Call_Desc*						call_desc_ptr = OPC_NIL;
	AtmT_VC_Desc*						vc_desc_ptr	  = OPC_NIL;
	int									vc_index	  = OPC_INT_UNDEF;
	AtmT_Call_Failure_Reroute_Info*		call_info_ptr = OPC_NIL;
	Objid								calling_party_objid;
	Objid								called_party_objid;
	
	/** This function determines the list of SPVCs	**/
	/** passing through the failed link and adds	**/
	/** it to the failure information				**/
	FIN (ams_atm_sig_failure_info_add ());
	
	/* Obtain reference to VP Description DS */
	/* SPVC's are always setup on VPI = 0	 */
	vp_desc_ptr = &port_desc_ptr->vp_data.vp_array [AMSC_ATM_SIGVP_VPI];
					
	/* Loop thru all VCs within this VP */
	for (vc_index = 0; vc_index < vp_desc_ptr->vc_count; vc_index ++)
		{
		/* Obtain reference to VC Description DS */
		vc_desc_ptr = vp_desc_ptr->vc_array [vc_index];
					
		if (vc_desc_ptr == OPC_NIL)
			continue;
			
		/* Obtain reference to Call Description DS */
		call_desc_ptr = (AtmT_Call_Desc*) vc_desc_ptr->call_desc_ptr;
		
		if (call_desc_ptr == OPC_NIL)
			continue;
		
		if (op_pro_valid (call_desc_ptr->prohandle))
			{
			if (call_desc_ptr->status == AMSC_ATM_CALL_STATUS_ACTIVE) 							
				{
				if (call_desc_ptr->conn_type == AtmC_Conn_Type_SPVC)
					{
					failure_info->call_count++;

					call_info_ptr = (AtmT_Call_Failure_Reroute_Info*) op_prg_mem_alloc (sizeof (AtmT_Call_Failure_Reroute_Info));
					
					call_info_ptr->call_ref = call_desc_ptr->call_ref;
						
					calling_party_objid = ams_atm_obtain_node_objid (call_desc_ptr->calling_party_address);
					op_ima_obj_attr_get (calling_party_objid, "name", call_info_ptr->calling_party_name);
							
					called_party_objid = ams_atm_obtain_node_objid (call_desc_ptr->dest_atm_addr);
					op_ima_obj_attr_get (called_party_objid, "name", call_info_ptr->called_party_name);
							
					call_info_ptr->reroute_list_ptr = OPC_NIL;
							
					call_info_ptr->release_cause_value = AMSC_ATM_REL_CAUSE_FAILURE;
					op_prg_list_insert (failure_info->calls_failed_list_ptr, call_info_ptr, OPC_LISTPOS_TAIL); 
					}
				}
			}
		}
	
	FOUT;
	}


static void
ams_atm_mgmt_error (const char * msg0, const char * msg1, const char * msg2)
	{
	/** Print an error message and exit the simulation. **/
	FIN (ams_atm_mgmt_error (msg0, msg1, msg2));

	op_sim_end ("Error in ATM signaling process (ams_atm_signaling):",
		msg0, msg1, msg2);

	FOUT;
	}

static void
ams_atm_defer_sigvc ()
	{
	FIN (ams_atm_defer_sigvc ());
		
	/* Defering the SIGVC creation. This is to allow 	*/
	/* the ATM Layer auto-addressing to complete		*/
	op_intrpt_schedule_self (op_sim_time () + 0.05, 0);
	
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
	void ams_atm_signaling (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_ams_atm_signaling_init (int * init_block_ptr);
	void _op_ams_atm_signaling_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_ams_atm_signaling_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_ams_atm_signaling_alloc (VosT_Obtype, int);
	void _op_ams_atm_signaling_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
ams_atm_signaling (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (ams_atm_signaling ());

		{
		/* Temporary Variables */
		int					call_ref;
		int					retry_count = -1;
		int					dest_addr;
		Packet*				atm_signal_pkptr = OPC_NIL;
		int					message_type = AMSC_ATM_TYPE_NONE;
		int					port_value;
		Ici* 				vc_handle_ptr = OPC_NIL;
		char				disp_string [128];
		Boolean				stored_event_flag;
		Objid				reroute_parms_objid;
		Objid				reroute_child_objid;
		Prohandle			call_prohandle;
		int					aal_primitive;
		Evhandle			evh;
		int					num_interfaces = 0;
		int					intf_index = 0;
		AmsT_Event_Info*	event_ptr = OPC_NIL;
		Objid				source_objid;
		AmsT_Rte_Protocol	dyn_rte_protocol = AmsC_Rte_Protocol_Undef;
		char				spvc_retry_timer_str [256];
		
		/* Variables used to handle AA Release in (AAL other) state */
		AtmT_Port_Desc*		port_desc_ptr = OPC_NIL;
		AtmT_VP_Desc*		vp_desc_ptr   = OPC_NIL;
		AtmT_Call_Desc*		call_desc_ptr = OPC_NIL;
		AtmT_VC_Desc*		vc_desc_ptr	  = OPC_NIL;
		int					vc_index	  = OPC_INT_UNDEF;
		
		/* Event variables. */
		int		intrpt_type;
		int		intrpt_code;
		int		intrpt_strm;
		Ici*	intrpt_ici;
		AtmT_Connection_Handle	incoming_conn_handle = AMSC_CONN_HANDLE_NIL;
		
		
		List					proc_record_handle_list;
		OmsT_Pr_Handle			rte_proc_record_handle = OPC_NIL;
		Objid					rtemod_objid	= OPC_OBJID_INVALID;
		Compcode				rtemod_compcode;			 
		AtmT_Dr_Route_Info**	route_info_pptr = OPC_NIL;
		int						record_handle_list_size;
		
		
		/* ATM Call Information */
		AtmT_Port_Desc*			failed_port_desc_ptr;
		
		
		/* Link Report Information */
		int									link_fail_report_export;
		char				    			node_name [128];
		Objid								neighbor_node_objid;
		char 								neighbor_node_name [128];
		AtmT_Failure_Info* 					failure_info;
		int 								num_links_assoc, link_counter;
		Objid 								link_objid;
		int									num_out_assoc, i;
		Objid 								rx_objid;
		Objid 								strm_objid;
		int									trans_in_strm_index;
		
		Boolean			complete_failure;
		/* End of Temporary Variables */


		FSM_ENTER ("ams_atm_signaling")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (INIT) enter executives **/
			FSM_STATE_ENTER_FORCED_NOLABEL (0, "INIT", "ams_atm_signaling [INIT enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_signaling [INIT enter execs]", state0_enter_exec)
				{
				/* Initialize module object ID state variables. */
				ams_atm_mgmt_mod_sv_init ();
				
				/* Obtain and send out neighbor information. */
				nbr_data_ptr = ams_neighbor_data_build ();
				ams_neighbor_notify (nbr_data_ptr, AMSC_MTYPE_ATM_SIG);
				
				/* Register the ATM mgmt process in the model-wide registry.	*/
				/* Obtain the node's objid. */
				my_node_objid = op_topo_parent (my_id);
				
				/* Obtain the process's prohandle. */
				my_prohandle = op_pro_self ();
				
				/* Obtain the name of the process. It is the "process model" attribute of the module. */
				op_ima_obj_attr_get (my_id, "process model", proc_model_name);
				
				/* Register the process in the model-wide registry. */
				own_process_record_handle = (OmsT_Pr_Handle) oms_pr_process_register (my_node_objid, my_id,
											my_prohandle, proc_model_name);
				
				/* Register the protocol attribute in the registry. */
				oms_pr_attr_set (own_process_record_handle, 
							"protocol",		OMSC_PR_STRING,		AMSC_MOD_PROTO_ATM_SIG,
							OPC_NIL);
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** state (INIT) exit executives **/
			FSM_STATE_EXIT_FORCED (0, "INIT", "ams_atm_signaling [INIT exit execs]")


			/** state (INIT) transition processing **/
			FSM_TRANSIT_FORCE (6, state6_enter_exec, ;, "default", "", "INIT", "config", "tr_17", "ams_atm_signaling [INIT -> config : default / ]")
				/*---------------------------------------------------------*/



			/** state (wait) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "wait", state1_enter_exec, "ams_atm_signaling [wait enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_signaling [wait enter execs]", state1_enter_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state1_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"ams_atm_signaling")


			/** state (wait) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "wait", "ams_atm_signaling [wait exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_signaling [wait exit execs]", state1_exit_exec)
				{
				/* This process was just woken up to handle an event. 	*/
				/* There are several possible scenerios:					*/
				/* 1. The event is a standard interrupt, and this event is	*/
				/*		to be handled directly since no stored events are	*/
				/* 		pending.											*/
				/* 2. The event is a self interrupt, and is a notification	*/
				/* 		that there is a stored event that is to be handled.	*/
				/* 3. The event is a standard interrupt, but this event is 	*/
				/* 		to be stored, since other stored events are pending.*/
				
				/* Use the size of the stored event list as a quick check	*/
				/* to verify if this might be a stored event interrupt or	*/
				/* an actual direct event.									*/
				stored_event_flag = OPC_FALSE;
				if (stored_event_pending == OPC_FALSE)
					{
					/* This is a direct event.  Obtain the interrupt info.	*/
					/* This is case 1 described above.  Don't bother to get	*/
					/* the interrupt source, since we don't use that.		*/
					intrpt_type 	= op_intrpt_type ();
					if (intrpt_type == OPC_INTRPT_STRM)
						intrpt_strm  = op_intrpt_strm ();
					else intrpt_code = op_intrpt_code ();
					
					/* Obtain associated ICI if this is not a recovery interrupt */
					if (intrpt_type != OPC_INTRPT_RECOVER)
						{
						intrpt_ici 		= op_intrpt_ici ();
						if (intrpt_ici == OPC_NIL)
							ams_atm_mgmt_error ("Unable to get ICI for event.", OPC_NIL, OPC_NIL);
						}
					} 
				else
					{
					/* There is at least one stored event to be handled.	*/
					/* Determine if this is a stored event notification		*/
					/* (case 2) or an event that needs to be stored until	*/
					/* the previously stored events are handled (case 3).	*/
					if ((op_intrpt_type () == OPC_INTRPT_SELF) &&
						(op_intrpt_code () == AMSC_ATM_STORED_EVENT))
						{
				        /* This is a stored event notification (case 2).	*/
						/* Issue debug statement if required.				*/
						if (LTRACE_ACTIVE)
							{
				            op_prg_odb_print_major (pid_string, "Executing event from the stored-event list.", OPC_NIL);
							}
				
						/* Obtain the event from the stored event list.		*/
						event_ptr = (AmsT_Event_Info*) op_prg_list_remove (&stored_event_list, OPC_LISTPOS_HEAD);
						if (event_ptr == OPC_NIL)
							ams_atm_mgmt_error ("Unable to get stored event from list.", OPC_NIL, OPC_NIL);
						
						/* Extract the event information. */
						intrpt_type 	= event_ptr->intrpt_type;
						intrpt_strm 	= event_ptr->intrpt_strm;
						intrpt_code 	= event_ptr->intrpt_code;	
						intrpt_ici 		= event_ptr->intrpt_ici;
				
						/* Deallocate the event data structure. */
						op_prg_mem_free (event_ptr);
				
						/* If there are more pending stored events, schedule	*/
						/* a self interrupt to signal the next event.			*/
						if (op_prg_list_size (&stored_event_list) > 0)
							{
							/* Schedule the next stored event interrupt. */
							evh = op_intrpt_schedule_self (op_sim_time (), AMSC_ATM_STORED_EVENT);
							if (op_ev_valid (evh) == OPC_FALSE)
								ams_atm_mgmt_error ("Unable to schedule self interrupt for stored event.",
									OPC_NIL, OPC_NIL);
							}
						else
							{
							/* There are no more stored events. */
							stored_event_pending = OPC_FALSE;
							}
						}
					else
						{
						/* The event must be stored (case 3). Call the 		*/
						/* procedure that stores the event information.		*/
						ams_event_store (&stored_event_list);
				        stored_event_flag = OPC_TRUE;
				
						/* Issue debug statement if required.				*/
						if (LTRACE_ACTIVE)
							{
				            op_prg_odb_print_major (pid_string, "Storing event for later execution.", OPC_NIL);
							}
						}
					}
				}
				FSM_PROFILE_SECTION_OUT (state1_exit_exec)


			/** state (wait) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_atm_signaling [wait trans conditions]", state1_trans_conds)
			FSM_INIT_COND (ATM_CELL)
			FSM_TEST_COND (CALL_CONTROL_INTRPT)
			FSM_TEST_COND (EVENT_STORED)
			FSM_TEST_COND (ELEMENT_RECOVER)
			FSM_TEST_COND (FAIL_INTRUPT)
			FSM_TEST_LOGIC ("wait")
			FSM_PROFILE_SECTION_OUT (state1_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 4, state4_enter_exec, ;, "ATM_CELL", "", "wait", "control cell", "tr_43", "ams_atm_signaling [wait -> control cell : ATM_CELL / ]")
				FSM_CASE_TRANSIT (1, 7, state7_enter_exec, ;, "CALL_CONTROL_INTRPT", "", "wait", "AAL intrpt", "tr_52", "ams_atm_signaling [wait -> AAL intrpt : CALL_CONTROL_INTRPT / ]")
				FSM_CASE_TRANSIT (2, 1, state1_enter_exec, ;, "EVENT_STORED", "", "wait", "wait", "tr_53_0", "ams_atm_signaling [wait -> wait : EVENT_STORED / ]")
				FSM_CASE_TRANSIT (3, 10, state10_enter_exec, ;, "ELEMENT_RECOVER", "", "wait", "Recovery", "tr_110", "ams_atm_signaling [wait -> Recovery : ELEMENT_RECOVER / ]")
				FSM_CASE_TRANSIT (4, 11, state11_enter_exec, ;, "FAIL_INTRUPT", "", "wait", "Failure", "tr_113", "ams_atm_signaling [wait -> Failure : FAIL_INTRUPT / ]")
				}
				/*---------------------------------------------------------*/



			/** state (AAL Estab) enter executives **/
			FSM_STATE_ENTER_FORCED (2, "AAL Estab", state2_enter_exec, "ams_atm_signaling [AAL Estab enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_signaling [AAL Estab enter execs]", state2_enter_exec)
				{
				/* A new request has arrived from an AAL to start a new		*/
				/* Virtual Channel Connection.  The call data structures 	*/
				/* must be set up and a request sent out to the ATM network.*/
				
				if (LTRACE_ACTIVE)
					{
					op_prg_odb_print_major (pid_string, "Received CALL SETUP request from AAL.", 
						"Creating and invoking \"ams_atm_call_src\" process to handle the request.", OPC_NIL);
					}
				
				/* Create the process that will handle this call's	*/
				/* signalling and then invoke it.					*/
				call_prohandle = op_pro_create ("ams_atm_call_src_v3", mgmt_if_ptr);
				if (op_pro_valid (call_prohandle) == OPC_FALSE)
					ams_atm_mgmt_error ("Unable to create call source process.", OPC_NIL, OPC_NIL);
				if (op_pro_invoke (call_prohandle, OPC_NIL) == OPC_COMPCODE_FAILURE)
					ams_atm_mgmt_error ("Unable to invoke call source process.", OPC_NIL, OPC_NIL);
				
				}
				FSM_PROFILE_SECTION_OUT (state2_enter_exec)

			/** state (AAL Estab) exit executives **/
			FSM_STATE_EXIT_FORCED (2, "AAL Estab", "ams_atm_signaling [AAL Estab exit execs]")


			/** state (AAL Estab) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "AAL Estab", "wait", "tr_21", "ams_atm_signaling [AAL Estab -> wait : default / ]")
				/*---------------------------------------------------------*/



			/** state (AAL other) enter executives **/
			FSM_STATE_ENTER_FORCED (3, "AAL other", state3_enter_exec, "ams_atm_signaling [AAL other enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_signaling [AAL other enter execs]", state3_enter_exec)
				{
				/* This state handles interrupts from the AAL that	*/
				/* are not call setup requests.						*/
				if (op_ici_attr_get (intrpt_ici, "atm conn handle", &incoming_conn_handle) == OPC_COMPCODE_FAILURE)
					ams_atm_mgmt_error ("Unable to get primitive from ICI.", OPC_NIL, OPC_NIL);
				
				/* Obtain the VC handle stored in connection handle	*/
				ams_atm_conn_param_get (incoming_conn_handle, AMSC_CONN_PARAM_VC_HANDLE_ICIPTR, 
										&vc_handle_ptr);
				
				/* Obtain the call descriptor pointer that is */
				/* stored in the VC handle.					  */
				if (op_ici_attr_get (vc_handle_ptr, "call desc pointer", &call_desc_ptr) == OPC_COMPCODE_FAILURE)
					ams_atm_mgmt_error ("Unable to get call descriptor pointer from ICI.", OPC_NIL, OPC_NIL);
				
				
				if (AA_RELEASE_IND)
					{
					/* If this is a release indication from SSCOP, invoke all signaling */
					/* processes active on that port on which SSCOP operates. 			*/
					
					/* Obtain the failed port number. SSCOP operates on to_dest_port	*/
					/* specified in the call_desc DS.									*/
					intf_index = call_desc_ptr->to_dest_port;
					
					/* Obtain reference to the port description */
					port_desc_ptr = &atm_state_ptr->port_data.port_array [intf_index];
						
					/* Invoke and release all connections on VP 0 except SPVPs which have */
					/* VPI value of 1 or greater. Obtain reference to VP Description DS   */
					vp_desc_ptr = &port_desc_ptr->vp_data.vp_array [AMSC_ATM_DEFAULT_VPI];
					
					/* Loop thru all VCs within this VP */
					for (vc_index = 0; vc_index < vp_desc_ptr->vc_count; vc_index ++)
						{
						/* Obtain reference to VC Description DS */
						vc_desc_ptr = vp_desc_ptr->vc_array [vc_index];
					
						if (vc_desc_ptr == OPC_NIL)
							continue;
						
						/* Obtain reference to CAll Description DS */
						call_desc_ptr = (AtmT_Call_Desc*) vc_desc_ptr->call_desc_ptr;
					
						if (call_desc_ptr == OPC_NIL)
							continue;
						
						/* Do not consider PVCs as they are never released */
						if ((call_desc_ptr->conn_type != AtmC_Conn_Type_SPVC) &&
							(call_desc_ptr->status == AMSC_ATM_CALL_STATUS_ACTIVE) &&
						    (op_pro_valid (call_desc_ptr->prohandle)))
							{	
							/* Invoke the call handling process and indicate the port number on which SSCOP failed */
							/* This port number specified as argument memory will be accessed by call_net process. */
							if (op_pro_invoke (call_desc_ptr->prohandle, &intf_index) == OPC_COMPCODE_FAILURE)
							   ams_atm_mgmt_error ("Unable to invoke call handling process", OPC_NIL, OPC_NIL);
							}
						}
					}
				else
					{
					/* Invoke the process that handles this call.	*/
					if (op_pro_invoke (call_desc_ptr->prohandle, OPC_NIL) == OPC_COMPCODE_FAILURE)
						ams_atm_mgmt_error ("Unable to invoke call handling process.", OPC_NIL, OPC_NIL);
					}
				}
				FSM_PROFILE_SECTION_OUT (state3_enter_exec)

			/** state (AAL other) exit executives **/
			FSM_STATE_EXIT_FORCED (3, "AAL other", "ams_atm_signaling [AAL other exit execs]")


			/** state (AAL other) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "AAL other", "wait", "tr_26", "ams_atm_signaling [AAL other -> wait : default / ]")
				/*---------------------------------------------------------*/



			/** state (control cell) enter executives **/
			FSM_STATE_ENTER_FORCED (4, "control cell", state4_enter_exec, "ams_atm_signaling [control cell enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_signaling [control cell enter execs]", state4_enter_exec)
				{
				/* The cell arrived from the ATM network.			*/	
				/* Obtain the cell from the network. 				*/
				atm_signal_pkptr = op_pk_get (intrpt_strm);
				if (atm_signal_pkptr == OPC_NIL)
					ams_atm_mgmt_error ("Unable to get cell from network.", OPC_NIL, OPC_NIL);
					
				/* Obtain the message type from the signalling packet. */
				if (op_pk_nfd_get (atm_signal_pkptr, "message type", &message_type) == OPC_COMPCODE_FAILURE)
					ams_atm_mgmt_error ("Unable to get message type from signal packet.", OPC_NIL, OPC_NIL);
				
				/* Get the ICI accompnying the setup message. This ICI	*/
				/* contains the connection handle corresponding to the	*/
				/* signaling connection on which the packet was received*/
				intrpt_ici = op_intrpt_ici ();
				op_ici_attr_get (intrpt_ici, "atm conn handle", &incoming_conn_handle);
				ams_atm_conn_param_get (incoming_conn_handle, AMSC_CONN_PARAM_PORT_VALUE, &port_value);
				}
				FSM_PROFILE_SECTION_OUT (state4_enter_exec)

			/** state (control cell) exit executives **/
			FSM_STATE_EXIT_FORCED (4, "control cell", "ams_atm_signaling [control cell exit execs]")


			/** state (control cell) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_atm_signaling [control cell trans conditions]", state4_trans_conds)
			FSM_INIT_COND (ATM_SETUP)
			FSM_TEST_COND (ATM_SIGNAL_OTHER)
			FSM_TEST_LOGIC ("control cell")
			FSM_PROFILE_SECTION_OUT (state4_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 5, state5_enter_exec, ;, "ATM_SETUP", "", "control cell", "ATM setup", "tr_38", "ams_atm_signaling [control cell -> ATM setup : ATM_SETUP / ]")
				FSM_CASE_TRANSIT (1, 8, state8_enter_exec, ;, "ATM_SIGNAL_OTHER", "", "control cell", "ATM signal other", "tr_54", "ams_atm_signaling [control cell -> ATM signal other : ATM_SIGNAL_OTHER / ]")
				}
				/*---------------------------------------------------------*/



			/** state (ATM setup) enter executives **/
			FSM_STATE_ENTER_FORCED (5, "ATM setup", state5_enter_exec, "ams_atm_signaling [ATM setup enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_signaling [ATM setup enter execs]", state5_enter_exec)
				{
				/* This state handles a "setup" message.			*/
				/* Install the port value in the signalling packet. */
				op_pk_fd_set (atm_signal_pkptr, op_pk_fd_max_index (atm_signal_pkptr) + 1,
					OPC_FIELD_TYPE_INTEGER, port_value, 0);
								
				/* Obtain the call reference value.					*/
				if (op_pk_nfd_get (atm_signal_pkptr, "call reference", &call_ref) == OPC_COMPCODE_FAILURE ||
					op_pk_nfd_get (atm_signal_pkptr, "call retry count", &retry_count) == OPC_COMPCODE_FAILURE)
					ams_atm_mgmt_error ("Unable to get call reference value from signal packet.", OPC_NIL, OPC_NIL);
				
				/* Obtain the call desc pointer. 					*/
				call_desc_ptr = ams_atm_call_access (atm_state_ptr->call_mapping, call_ref);
				
				/* Since we are dealing with a SETUP message, we        */
				/* need to make sure that, there does not exist a       */
				/* process already created earlier to handle a          */
				/* previous SETUP for the same call reference.          */
				if (call_desc_ptr != OPC_NIL)
				   	{
				   	/* We should not be processing this duplicate   */
				   	/* SETUP message (e.g., it may be a SETUP               */
				   	/* received after the previous node times out.) */
				   	if (LTRACE_ACTIVE)
				   	  	{
				      	op_prg_odb_print_major (pid_string, "Received duplicate CALL SETUP request.", 
				      										"Ignoring it and destroying the SETUP message.", OPC_NIL);
				        }
					
					/* Send a 'release complete' message to the node	*/
					/* as a duplicate setup message has been received	*/
					INSTALL_TRACE (tr_info);
					tr_info.asptr 	= atm_state_ptr;
					tr_info.pid_str = pid_string;
					ams_atm_release_complete_message_send (&tr_info, conn_handle_ptr [port_value], call_ref, 
															retry_count, port_value, AMSC_ATM_REL_CAUSE_TIMER_EXP, 
															OPC_NIL);
				                                
				    /* Destroy the SETUP message.   */
				    op_pk_destroy (atm_signal_pkptr);
				    }
				else
				    {
					/* Create the process that will handle this call's	*/
					/* signalling and then invoke it. First determine	*/
					/* if the call is destined for here or not.			*/
					if (op_pk_nfd_get (atm_signal_pkptr, "called party address", &dest_addr) == OPC_COMPCODE_FAILURE)
							ams_atm_mgmt_error ("Unable to get called party address from signal packet.", OPC_NIL, OPC_NIL);
				
					if (dest_addr == atm_state_ptr->atm_address)
						{
						if (LTRACE_ACTIVE)
							{
							op_prg_odb_print_major (pid_string, "Received CALL SETUP request from AAL.", 
								"Creating and invoking \"ams_atm_call_dst_v3\" process to handle the request.", OPC_NIL);
							}
				
						/* This call is destined for here.  Create the	*/
						/* process that handles call destinations.		*/
						call_prohandle = op_pro_create ("ams_atm_call_dst_v3", mgmt_if_ptr);
						if (op_pro_valid (call_prohandle) == OPC_FALSE)
							ams_atm_mgmt_error ("Unable to create call destination process.", OPC_NIL, OPC_NIL);
						}
					else
						{
						if (LTRACE_ACTIVE)
							{
							op_prg_odb_print_major (pid_string, "Received CALL SETUP request from AAL.", 
								"Creating and invoking \"ams_atm_call_net_v3\" process to handle the request.", OPC_NIL);
							}
					
						/* This call is destined for another ATM 		*/
						/* location.  Create the process that handles	*/
						/* calls for other destinations.				*/
						call_prohandle = op_pro_create ("ams_atm_call_net_v3", mgmt_if_ptr);
						if (op_pro_valid (call_prohandle) == OPC_FALSE)
							ams_atm_mgmt_error ("Unable to create call net process.", OPC_NIL, OPC_NIL);
						}
				
					/* Invoke the process to handle the call setup packet. */
					if (op_pro_invoke (call_prohandle, atm_signal_pkptr) == OPC_COMPCODE_FAILURE)
						ams_atm_mgmt_error ("Unable to invoke call process to handle setup packet.",
											OPC_NIL, OPC_NIL);
					}
				}
				FSM_PROFILE_SECTION_OUT (state5_enter_exec)

			/** state (ATM setup) exit executives **/
			FSM_STATE_EXIT_FORCED (5, "ATM setup", "ams_atm_signaling [ATM setup exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_signaling [ATM setup exit execs]", state5_exit_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state5_exit_exec)


			/** state (ATM setup) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "ATM setup", "wait", "tr_39", "ams_atm_signaling [ATM setup -> wait : default / ]")
				/*---------------------------------------------------------*/



			/** state (config) enter executives **/
			FSM_STATE_ENTER_UNFORCED (6, "config", state6_enter_exec, "ams_atm_signaling [config enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_signaling [config enter execs]", state6_enter_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state6_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (13,"ams_atm_signaling")


			/** state (config) exit executives **/
			FSM_STATE_EXIT_UNFORCED (6, "config", "ams_atm_signaling [config exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_signaling [config exit execs]", state6_exit_exec)
				{
				if (NEIGHBOR_NOTIFY)
					{
					/* Trace statements. */
					if (LTRACE_ACTIVE)
						{
					   	op_prg_odb_print_major (pid_string, "Received neighbor notification.", OPC_NIL);
						}
				
					/* Handle the neighbor notification. */
					ams_neighbor_interrupt_handle (nbr_data_ptr, ams_atm_mgmt_nbr_intrpt_proc, OPC_NIL);
					}
				else
					{
					/* This is not a neighbor notification, so store the	*/
					/* pertinent information for later handling.			*/
					ams_event_store (&stored_event_list);
				
					/* Schedule self interrupt, if this is the first event	*/
					/* to be stored.										*/
					if (stored_event_pending == OPC_FALSE)
						{
						/* Note that events are now pending. */
						stored_event_pending = OPC_TRUE;
				
						/* Schedule the next stored event interrupt. */
						evh = op_intrpt_schedule_self (op_sim_time (), AMSC_ATM_STORED_EVENT);
						if (op_ev_valid (evh) == OPC_FALSE)
							ams_atm_mgmt_error ("Unable to schedule self interrupt for stored event.",
								OPC_NIL, OPC_NIL);
						}
					
					/* Issue debug statement if required.				*/
					if (LTRACE_ACTIVE)
						{
				        op_prg_odb_print_major (pid_string, "Storing event for later execution.", OPC_NIL);
						}
					}
				}
				FSM_PROFILE_SECTION_OUT (state6_exit_exec)


			/** state (config) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_atm_signaling [config trans conditions]", state6_trans_conds)
			FSM_INIT_COND (NOTIFY_COMPLETE)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("config")
			FSM_PROFILE_SECTION_OUT (state6_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 9, state9_enter_exec, ams_atm_defer_sigvc ();, "NOTIFY_COMPLETE", "ams_atm_defer_sigvc ()", "config", "INIT 2", "tr_104", "ams_atm_signaling [config -> INIT 2 : NOTIFY_COMPLETE / ams_atm_defer_sigvc ()]")
				FSM_CASE_TRANSIT (1, 6, state6_enter_exec, ;, "default", "", "config", "config", "tr_53", "ams_atm_signaling [config -> config : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (AAL intrpt) enter executives **/
			FSM_STATE_ENTER_FORCED (7, "AAL intrpt", state7_enter_exec, "ams_atm_signaling [AAL intrpt enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_signaling [AAL intrpt enter execs]", state7_enter_exec)
				{
				/* Obtain the AAL to ATM primitive. */
				if (op_ici_attr_get (intrpt_ici, "primitive", &aal_primitive) == OPC_COMPCODE_FAILURE)
					ams_atm_mgmt_error ("Unable to get primitive from ICI.", OPC_NIL, OPC_NIL);
				
				/* If the primitive is estab confirm then it should for as signaling channel	*/
				/* No operation required on receiving the signal. Just transition to WAIT		*/
				}
				FSM_PROFILE_SECTION_OUT (state7_enter_exec)

			/** state (AAL intrpt) exit executives **/
			FSM_STATE_EXIT_FORCED (7, "AAL intrpt", "ams_atm_signaling [AAL intrpt exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_signaling [AAL intrpt exit execs]", state7_exit_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state7_exit_exec)


			/** state (AAL intrpt) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_atm_signaling [AAL intrpt trans conditions]", state7_trans_conds)
			FSM_INIT_COND (AAL_SETUP_REQ)
			FSM_TEST_COND (SIGVC_ESTAB_Con)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("AAL intrpt")
			FSM_PROFILE_SECTION_OUT (state7_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 2, state2_enter_exec, ;, "AAL_SETUP_REQ", "", "AAL intrpt", "AAL Estab", "tr_18", "ams_atm_signaling [AAL intrpt -> AAL Estab : AAL_SETUP_REQ / ]")
				FSM_CASE_TRANSIT (1, 1, state1_enter_exec, ;, "SIGVC_ESTAB_Con", "", "AAL intrpt", "wait", "tr_108", "ams_atm_signaling [AAL intrpt -> wait : SIGVC_ESTAB_Con / ]")
				FSM_CASE_TRANSIT (2, 3, state3_enter_exec, ;, "default", "", "AAL intrpt", "AAL other", "tr_25", "ams_atm_signaling [AAL intrpt -> AAL other : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (ATM signal other) enter executives **/
			FSM_STATE_ENTER_FORCED (8, "ATM signal other", state8_enter_exec, "ams_atm_signaling [ATM signal other enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_signaling [ATM signal other enter execs]", state8_enter_exec)
				{
				/* This state handles signalling  messages  */
				/* other than "setup" messages.				*/
				
				/* Obtain the call reference value.			*/
				if (op_pk_nfd_get (atm_signal_pkptr, "call reference", &call_ref) == OPC_COMPCODE_FAILURE ||
					op_pk_nfd_get (atm_signal_pkptr, "call retry count", &retry_count) == OPC_COMPCODE_FAILURE)
					ams_atm_mgmt_error ("Unable to get call reference value from signal packet.", OPC_NIL, OPC_NIL);
				
				/* Obtain the call desc pointer. */
				call_desc_ptr = ams_atm_call_find (atm_state_ptr->call_mapping, call_ref, retry_count, port_value);
				
				/* Invoke the process that handles this call, if it exists.	*/
				/* Otherwise, drop the packet.								*/
				if ((call_desc_ptr != OPC_NIL) && (call_desc_ptr->status != AMSC_ATM_CALL_STATUS_NULL))
					{
					if (LTRACE_ACTIVE)
						{
						sprintf (disp_string, "Control message from network for call with reference # = %d.", call_ref);
						op_prg_odb_print_major (pid_string, "Received CELL from ATM Translation module.", 
							disp_string, "Call is in progress; invoking call's control process.", OPC_NIL);
						}
				
					/* Install the port value in the signalling packet. */
					op_pk_fd_set (atm_signal_pkptr, op_pk_fd_max_index (atm_signal_pkptr) + 1,
						OPC_FIELD_TYPE_INTEGER, port_value, 0);
				
					/* Invoke the call's control process. */
					if (op_pro_invoke (call_desc_ptr->prohandle, atm_signal_pkptr) == OPC_COMPCODE_FAILURE)
						ams_atm_mgmt_error ("Unable to invoke call control process.", OPC_NIL, OPC_NIL);
					}
				else 
					{
					/* Determine what type of control message arrived. */
					if (op_pk_nfd_get (atm_signal_pkptr, "message type", &message_type) == OPC_COMPCODE_FAILURE)
						ams_atm_mgmt_error ("Unable to get message type from signal packet.", OPC_NIL, OPC_NIL);
					
					/* If the message type was a 'release' then send a	*/
					/* 'release complete' message in reply.				*/
					if (message_type == AMSC_ATM_TYPE_RELEASE)
						{
						/* This is a 'release' message. */
						if (LTRACE_ACTIVE)
							{
							sprintf (disp_string, "RELEASE message from network for call with reference # = %d.", call_ref);
							op_prg_odb_print_major (pid_string, "Received CELL from ATM Translation module.", 
								disp_string, "Call is not in progress; sending RELEASE COMPLETE in reply.", OPC_NIL);
							}
				
						/* Send a 'release complete' message to the node	*/
						/* that sent the 'release' message.					*/
						INSTALL_TRACE (tr_info);
						tr_info.asptr 	= atm_state_ptr;
						tr_info.pid_str = pid_string;
						ams_atm_release_complete_message_send (&tr_info, conn_handle_ptr [port_value], call_ref, 
															retry_count, port_value, 0, OPC_NIL);
						}
					else
						{
						if (LTRACE_ACTIVE)
							{
							sprintf (disp_string, "Control message from network for call with reference # = %d.", call_ref);
							op_prg_odb_print_major (pid_string, "Received CELL from ATM Translation module.", 
								disp_string, "Call is not in progress; dropping message.", OPC_NIL);
							}
				    	}
				
					/* Destroy the packet. */
					op_pk_destroy (atm_signal_pkptr);
					}
				}
				FSM_PROFILE_SECTION_OUT (state8_enter_exec)

			/** state (ATM signal other) exit executives **/
			FSM_STATE_EXIT_FORCED (8, "ATM signal other", "ams_atm_signaling [ATM signal other exit execs]")


			/** state (ATM signal other) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "ATM signal other", "wait", "tr_55", "ams_atm_signaling [ATM signal other -> wait : default / ]")
				/*---------------------------------------------------------*/



			/** state (INIT 2) enter executives **/
			FSM_STATE_ENTER_UNFORCED (9, "INIT 2", state9_enter_exec, "ams_atm_signaling [INIT 2 enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (19,"ams_atm_signaling")


			/** state (INIT 2) exit executives **/
			FSM_STATE_EXIT_UNFORCED (9, "INIT 2", "ams_atm_signaling [INIT 2 exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_signaling [INIT 2 exit execs]", state9_exit_exec)
				{
				/* Initialize the interrupt information		*/
				intrpt_type = -1;
				intrpt_code = -1;
				
				/* Get the interrupt information			*/
				intrpt_type = op_intrpt_type ();
				intrpt_code = op_intrpt_code ();
				
				if ((intrpt_type == OPC_INTRPT_SELF) && (intrpt_code == 0))
					{
					/** 1. Initialize the atm state ptr, signaling connections	**/
					/** 2. 	Discover the routing module and obtain the process 	**/
					/**		handle of ams_atm_dr.								**/
					/** 3. Initialize the mgmt_if data element.					**/
					atm_state_ptr = ams_atm_state_info_get (my_id);
					
					/* Read the attributes for SPVC Reroute	*/
					op_ima_obj_attr_get (atm_state_ptr->atm_params_child_objid, "SPVC Reroute Parameters", &reroute_parms_objid);
					reroute_child_objid = op_topo_child (reroute_parms_objid, OPC_OBJTYPE_GENERIC, 0);
					
					op_ima_obj_attr_get (reroute_child_objid, "Number of Attempts", &mgmt_if_ptr->spvc_retry_attempts);
					op_ima_obj_attr_get (reroute_child_objid, "Time between Attempts", spvc_retry_timer_str);
					mgmt_if_ptr->spvc_retry_timer_dsptr = oms_dist_load_from_string (spvc_retry_timer_str);
					
					/* Read the Routes Export attribute	*/
					op_ima_obj_attr_get (atm_state_ptr->atm_params_child_objid, "VC Routes Report", &mgmt_if_ptr->routes_export);
					
					/* Initialize trunk and link_failure reports	*/
					/* for any links that export set to enabled 	*/
					ams_atm_sig_link_report_print_sched ();
					
					/* Find the number of outgoing interfaces initialize the	*/
					/* interface information data element.						*/
					num_interfaces = atm_state_ptr->port_data.port_count;
					
					if (num_interfaces > 0)
						{
						/* Initialize the array of connection handles used for transporting	*/
						/* the signaling data. These connections use VPI = 0/VCI = 5.		*/
						conn_handle_ptr = (AtmT_Connection_Handle*) 
							ams_mem_alloc (num_interfaces * sizeof (AtmT_Connection_Handle));	
						}
					
					/* Loop through to intitialize the connection handles for all the 		*/
					/* interfaces.															*/
					for (intf_index = 0; intf_index < num_interfaces; intf_index++)
						{
						/* Create a connection handle used for the Routing Channel			*/
						conn_handle_ptr [intf_index] = ams_atm_conn_handle_create (nbr_data_ptr);
						
						/* Register this node as the client or service user of this			*/
						/* connection. This node will be recogonized as the data source on	*/
						/* this connection.													*/ 
						ams_atm_conn_client_register (conn_handle_ptr [intf_index], nbr_data_ptr);
						
						/* Also create a connection handle to handle the data transfer on 	*/
						/* these ports. Routing data connection will use the well known		*/
						/* VPI = 0/ VC = 5 connection.										*/
						ams_atm_control_conn_create (conn_handle_ptr [intf_index], AMSC_ATM_SIGVP_VPI, 
							AMSC_ATM_SIGVC_VCI_SIGNAL, AMSC_AAL_5, intf_index,
							AMSC_AAL_SSCOP_ENABLED);
						}
					
					dyn_rte_protocol = ams_atm_DRP_sim_attr_get (OPC_FALSE);
					
					/* If the routing protocol is DR, obtain reference to its route table */
					if (dyn_rte_protocol == AmsC_Rte_Protocol_DVDR)
						{	
						/* Find the routing module connected to this stack */
						rtemod_objid = ams_atm_rtemod_find (my_id);
						
						if (rtemod_objid == OPC_INT_UNDEF)
							{
							/* Set a flag */
							rtemod_compcode = OPC_COMPCODE_FAILURE;
							
							/* UNI Nodes do not have a routing module	*/
							atm_state_ptr->node_type = AtmC_UNI_Node;
							
							if (LTRACE_ACTIVE)
								op_prg_odb_print_major ("No route module exists in this node", OPC_NIL);		
							}
						else
							{
							/* NNI Nodes have a routing module	*/
							atm_state_ptr->node_type = AtmC_NNI_Node;
							
							/* Init a temporary list to hold the contents returned  */
							/* the procedure oms_pr_discover.						  */
							op_prg_list_init (&proc_record_handle_list); 
							
							rtemod_compcode = oms_pr_process_discover (OPC_OBJID_INVALID, &proc_record_handle_list,
								"module objid",   OMSC_PR_OBJID,  rtemod_objid,	
								"protocol", 	  OMSC_PR_STRING, "atm_dr", 
								OPC_NIL);		
							}
						
						if (rtemod_compcode == OPC_COMPCODE_SUCCESS)
							{
							/* The resulting list should contain only one record. Just*/
							/* pickup the first process record from the record list	  */
							rte_proc_record_handle = (OmsT_Pr_Handle) op_prg_list_remove (&proc_record_handle_list, 
								OPC_LISTPOS_HEAD);
							
							if (oms_pr_attr_get (rte_proc_record_handle, "routing information", 
								OMSC_PR_POINTER, &route_info_pptr, OPC_NIL) == OPC_COMPCODE_FAILURE)
								{
								ams_atm_mgmt_error ("Could not get an handle to the routing information",
									OPC_NIL, OPC_NIL);
								}
							
							/* The only cell in the list has been removed. Nothing else to free.	*/		
							/* Free the memory allocated to store the process records */
							
							/* Store the route info pointer in management interface (shared memory)	*/
							/* This information will be used for route lookup by the child signaling*/
							/* processes.															*/
							mgmt_if_ptr->rte_info_ptr		= *route_info_pptr;
							}
						}
					
					else
						{
						/* The routing protocol used is PNNI	*/
						op_prg_list_init (&proc_record_handle_list); 
						oms_pr_process_discover (OPC_OBJID_INVALID, &proc_record_handle_list,
							"node objid",     OMSC_PR_OBJID,	my_node_objid,
							"protocol", 	  OMSC_PR_STRING,	"pnni", 
							OPC_NIL);
						
						record_handle_list_size = op_prg_list_size (&proc_record_handle_list);
						
						/* Determine the interface type */
						if (record_handle_list_size < 1)
							{
							/* Neighbor node is an end-station (wkstn, server or router).	*/
							/* Hence this port will not operate PNNI protocol.				*/
							atm_state_ptr->node_type = AtmC_UNI_Node;
							}
						else
							{
							/* Neighbor node is a switching node. So this port will operate	*/
							/* PNNI protocol.												*/
							atm_state_ptr->node_type = AtmC_NNI_Node;
							}
						
						/* Deallocate the contents of the list */
						while (record_handle_list_size > 0) 
							{
							op_prg_list_remove (&proc_record_handle_list, OPC_LISTPOS_HEAD);	
							record_handle_list_size--;
							}
						}
					
					/* Intialize the members of the management interface  */
					mgmt_if_ptr->asptr 				= atm_state_ptr;
					mgmt_if_ptr->sig_conn_handle_ptr = conn_handle_ptr;
					mgmt_if_ptr->neighbor_data_ptr	= nbr_data_ptr;
					}
				}
				FSM_PROFILE_SECTION_OUT (state9_exit_exec)


			/** state (INIT 2) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_atm_signaling [INIT 2 trans conditions]", state9_trans_conds)
			FSM_INIT_COND (WAIT)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("INIT 2")
			FSM_PROFILE_SECTION_OUT (state9_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 1, state1_enter_exec, ;, "WAIT", "", "INIT 2", "wait", "tr_106", "ams_atm_signaling [INIT 2 -> wait : WAIT / ]")
				FSM_CASE_TRANSIT (1, 9, state9_enter_exec, ;, "default", "", "INIT 2", "INIT 2", "tr_20", "ams_atm_signaling [INIT 2 -> INIT 2 : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (Recovery) enter executives **/
			FSM_STATE_ENTER_FORCED (10, "Recovery", state10_enter_exec, "ams_atm_signaling [Recovery enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_signaling [Recovery enter execs]", state10_enter_exec)
				{
				/* Get the source of the interrupt	*/
				source_objid = op_intrpt_source ();
				
				/* Find the number of outgoing interfaces initialize the	*/
				/* interface information data element.						*/
				num_interfaces = atm_state_ptr->port_data.port_count;
				
				/* Loop thru all ports in this ATM interface and identify that port	*/
				/* whose connected link recovered after a failure					*/
				for (intf_index = 0; intf_index < num_interfaces; intf_index++)
					{
					port_desc_ptr = &atm_state_ptr->port_data.port_array [intf_index];
					
					if (!port_desc_ptr->logical_port)
						{
						/* Regular physical port. */
						if ((source_objid == port_desc_ptr->link_id [0]) &&
							(conn_handle_ptr [intf_index]->conn_status == AtmC_Conn_Status_Release))
							{
							/* Re-establish the signaling channel connection on VPI = 0/ VCI = 5 */
							ams_atm_control_conn_create (conn_handle_ptr [intf_index], AMSC_ATM_SIGVP_VPI, 
											AMSC_ATM_SIGVC_VCI_SIGNAL, AMSC_AAL_5, intf_index,
											AMSC_AAL_SSCOP_ENABLED);
							
							/* One recovery interrupt is received for recovering element */
							break;
							}
						}
					else
						{
						/* Logical port.  Check all the links associated with it. */
						if (ams_atm_ima_check_link_recovery (port_desc_ptr, source_objid, &complete_failure)
							== OPC_COMPCODE_SUCCESS)
							{
							/* Re-establish the signaling channel connection only for the first time. */
							if (complete_failure)
								{
								ams_atm_control_conn_create (conn_handle_ptr [intf_index], AMSC_ATM_SIGVP_VPI, 
											AMSC_ATM_SIGVC_VCI_SIGNAL, AMSC_AAL_5, intf_index,
											AMSC_AAL_SSCOP_ENABLED);
								}
								
							break;
							}
						}
					}
				
				
				/* Note: New SIGVC connection needs to be created on a node recovery. However, */
				/* it is not being done now as SSCOP does not handle node recovery interrupts  */
				}
				FSM_PROFILE_SECTION_OUT (state10_enter_exec)

			/** state (Recovery) exit executives **/
			FSM_STATE_EXIT_FORCED (10, "Recovery", "ams_atm_signaling [Recovery exit execs]")


			/** state (Recovery) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "Recovery", "wait", "tr_111", "ams_atm_signaling [Recovery -> wait : default / ]")
				/*---------------------------------------------------------*/



			/** state (Failure) enter executives **/
			FSM_STATE_ENTER_FORCED (11, "Failure", state11_enter_exec, "ams_atm_signaling [Failure enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_signaling [Failure enter execs]", state11_enter_exec)
				{
				/** A FAILURE HAS OCCURED ON A LINK CONNECTING THIS NODE	**/
				
				if (LTRACE_ACTIVE)
				   {
				   op_prg_odb_print_major (pid_string, "Received a failure interrupt", 
					   						"Reroute any SPVC connections on failed port", OPC_NIL);
				   }
					
				
				/* Store the list of SPVC's that have failed	*/
				failure_info = ams_atm_call_failure_info_create ();
				failure_info->call_count = 0;
				failure_info->cause_val = AMSC_ATM_REL_CAUSE_FAILURE;
				if (failure_info->calls_failed_list_ptr == OPC_NIL)
					failure_info->calls_failed_list_ptr = op_prg_list_create ();
				
				/* Get the failure information from the ICI	*/
				op_ici_attr_get (intrpt_ici, "failed port", &failure_info->failed_port);
				failed_port_desc_ptr = &atm_state_ptr->port_data.port_array [failure_info->failed_port];
				op_ici_attr_get (intrpt_ici, "failed link", &failure_info->failed_link_id);
				
				/* If we are gathering information from this trunk. */
				if (failure_info->failed_link_id != OPC_OBJID_INVALID) 
					{
					/** This is a link failure interrupt	**/
					
					/* If a link has failed, we need to count the number of connections that failed */
					op_ima_obj_attr_get (failure_info->failed_link_id, "ATM Link Failure Report Export", &link_fail_report_export);
				
					if (link_fail_report_export == OPC_COND_ENABLED)
						{
						op_ima_obj_attr_get (my_node_objid, "name", node_name);
						neighbor_node_objid = ams_atm_sig_neighbor_node_id_get (failure_info->failed_link_id);
						
						/* The node with the higher node ID 	*/
						/* prints the output information		*/
						if (my_node_objid > neighbor_node_objid)
							{
							op_ima_obj_attr_get (neighbor_node_objid, "name", neighbor_node_name);
							sprintf (failure_info->trunk_name, "%s.%d\t-\t%s.", node_name, failure_info->failed_port, neighbor_node_name); 
							
							failure_info->src_node_id = my_node_objid;
							failure_info->dest_node_id = neighbor_node_objid;
							failure_info->src_port = ams_atm_obtain_port_name_from_int_port (atm_state_ptr, failure_info->failed_port);
							failure_info->dest_port = (char*) op_prg_mem_alloc ((strlen ("N/A") + 1) * sizeof (char));
							strcpy (failure_info->dest_port, "N/A");
							
							ams_atm_sig_failure_info_add (failure_info, failed_port_desc_ptr);
							ams_atm_call_failure_info_add (failure_info);
							}
						}
					}
				else 
					{
					/** This is a node failure interrupt	**/
					/** Each connected port receives an		**/
					/** interrupt. Determine the link		**/
					/** connected for the interrupted port	**/
					
					/* Get a list of links attached to this object.	*/
					/* Find the link associated with the port. 		*/
					num_links_assoc = op_topo_assoc_count (my_node_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_LKDUP);
				
					for (link_counter = 0; link_counter < num_links_assoc; link_counter++)
						{
						link_objid = op_topo_assoc (my_node_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_LKDUP, link_counter);
						
						num_out_assoc = op_topo_assoc_count (link_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTRX);
				
						for (i = 0; i < num_out_assoc; i++)
							{
							/* Obtain the objid of the i-th pt-pt receiver */
							rx_objid = op_topo_assoc (link_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTRX, i);
					
							/* Check if that pt-pt receiver resides in neighbor node */
							if (op_topo_parent (rx_objid) == my_node_objid)
								{
								/* Get the objid of the stream which connects pt-pt rx to ATM_trans module */
								strm_objid = op_topo_assoc (rx_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_STRM, 0);
						
								/* Get the stream index */
								op_ima_obj_attr_get (strm_objid, "dest stream", &trans_in_strm_index);
						
								/* Get the port number from the stream index	*/
								if (failure_info->failed_port == atm_state_ptr->in_stream_map.port_array [trans_in_strm_index])
									{
									failure_info->failed_link_id = link_objid;
									break;
									}
								}
							}
				
						if (failure_info->failed_link_id != OPC_OBJID_INVALID)
							{
							/* The link has been found	*/
							break;
							}
						}
						
					/* Print the above info */
					if (failure_info->failed_link_id != OPC_OBJID_INVALID) 
						{
						op_ima_obj_attr_get (failure_info->failed_link_id, "ATM Link Failure Report Export", &link_fail_report_export);
				
						if (link_fail_report_export == OPC_COND_ENABLED)
							{
							op_ima_obj_attr_get (my_node_objid, "name", node_name);
							neighbor_node_objid = ams_atm_sig_neighbor_node_id_get (failure_info->failed_link_id);
							
							op_ima_obj_attr_get (neighbor_node_objid, "name", neighbor_node_name);
							sprintf (failure_info->trunk_name, "%s.%d\t-\t%s.", node_name, failure_info->failed_port, neighbor_node_name); 
					
							failure_info->src_node_id = my_node_objid;
							failure_info->dest_node_id = neighbor_node_objid;
							failure_info->src_port = ams_atm_obtain_port_name_from_int_port (atm_state_ptr, failure_info->failed_port);
							failure_info->dest_port = (char*) op_prg_mem_alloc ((strlen ("N/A") + 1) * sizeof (char));
							
							ams_atm_sig_failure_info_add (failure_info, failed_port_desc_ptr);
							ams_atm_call_failure_info_add (failure_info);
							}
						}
					}
					
				
				/* Obtain reference to VP Description DS */
				/* SPVC's are always setup on VPI = 0	 */
				vp_desc_ptr = &failed_port_desc_ptr->vp_data.vp_array [AMSC_ATM_SIGVP_VPI];
				
				/* Loop thru all VCs within this VP */
				for (vc_index = 0; vc_index < vp_desc_ptr->vc_count; vc_index ++)
					{
					/* Obtain reference to VC Description DS */
					vc_desc_ptr = vp_desc_ptr->vc_array [vc_index];
					
					if (vc_desc_ptr == OPC_NIL)
						continue;
						
					/* Obtain reference to Call Description DS */
					call_desc_ptr = (AtmT_Call_Desc*) vc_desc_ptr->call_desc_ptr;
					
					if (call_desc_ptr == OPC_NIL)
						continue;
						
					if ((op_pro_valid (call_desc_ptr->prohandle)))
						{
						/* Invoke the call handling process and indicate the port number on which SSCOP failed */
						/* This port number specified as argument memory will be accessed by call_net process. */
						if (call_desc_ptr->status == AMSC_ATM_CALL_STATUS_ACTIVE)
							{
							if (call_desc_ptr->conn_type == AtmC_Conn_Type_SPVC)
								{
								if (op_pro_invoke (call_desc_ptr->prohandle, failure_info) == OPC_COMPCODE_FAILURE)
									ams_atm_mgmt_error ("Unable to invoke call handling process", OPC_NIL, OPC_NIL);
								}
							}
						}
					}
				}
				FSM_PROFILE_SECTION_OUT (state11_enter_exec)

			/** state (Failure) exit executives **/
			FSM_STATE_EXIT_FORCED (11, "Failure", "ams_atm_signaling [Failure exit execs]")


			/** state (Failure) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "Failure", "wait", "tr_112", "ams_atm_signaling [Failure -> wait : default / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"ams_atm_signaling")
		}
	}




void
_op_ams_atm_signaling_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
#if defined (OPD_ALLOW_ODB)
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = __LINE__+1;
#endif

	FIN_MT (_op_ams_atm_signaling_diag ())

	if (1)
		{

		/* Diagnostic Block */

		BINIT
		{
		/* Declarations at top of block.	*/
		char				objid_string [128];
		
		/* Display connection information, if requested. */
		/* Print information. */
		ams_neighbor_data_print (nbr_data_ptr, ams_neighbor_desc_print_noop);
		
		/* Print neighbor information. */
		ams_objid_convert (call_control_module_id, objid_string);
		printf ("Call Control Layer module object ID: %s\n\n", objid_string);	
			
		}

		/* End of Diagnostic Block */

		}

	FOUT
#endif /* OPD_ALLOW_ODB */
	}




void
_op_ams_atm_signaling_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_ams_atm_signaling_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_ams_atm_signaling_svar function. */
#undef my_id
#undef my_node_objid
#undef my_prohandle
#undef my_pro_id
#undef proc_model_name
#undef pid_string
#undef route_pro_handle
#undef stored_event_list
#undef stored_event_pending
#undef call_control_module_id
#undef to_call_control_stream_index
#undef from_call_control_stream_index
#undef debug_mode
#undef atm_state_ptr
#undef nbr_data_ptr
#undef mgmt_if_ptr
#undef tr_info
#undef own_process_record_handle
#undef conn_handle_ptr
#undef pvx_source
#undef trunk_report_list_ptr

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_ams_atm_signaling_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_ams_atm_signaling_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (ams_atm_signaling)",
		sizeof (ams_atm_signaling_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_ams_atm_signaling_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	ams_atm_signaling_state * ptr;
	FIN_MT (_op_ams_atm_signaling_alloc (obtype))

	ptr = (ams_atm_signaling_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "ams_atm_signaling [INIT enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_ams_atm_signaling_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	ams_atm_signaling_state		*prs_ptr;

	FIN_MT (_op_ams_atm_signaling_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (ams_atm_signaling_state *)gen_ptr;

	if (strcmp ("my_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_id);
		FOUT
		}
	if (strcmp ("my_node_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_node_objid);
		FOUT
		}
	if (strcmp ("my_prohandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_prohandle);
		FOUT
		}
	if (strcmp ("my_pro_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_pro_id);
		FOUT
		}
	if (strcmp ("proc_model_name" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->proc_model_name);
		FOUT
		}
	if (strcmp ("pid_string" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->pid_string);
		FOUT
		}
	if (strcmp ("route_pro_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->route_pro_handle);
		FOUT
		}
	if (strcmp ("stored_event_list" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->stored_event_list);
		FOUT
		}
	if (strcmp ("stored_event_pending" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->stored_event_pending);
		FOUT
		}
	if (strcmp ("call_control_module_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->call_control_module_id);
		FOUT
		}
	if (strcmp ("to_call_control_stream_index" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->to_call_control_stream_index);
		FOUT
		}
	if (strcmp ("from_call_control_stream_index" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->from_call_control_stream_index);
		FOUT
		}
	if (strcmp ("debug_mode" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->debug_mode);
		FOUT
		}
	if (strcmp ("atm_state_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->atm_state_ptr);
		FOUT
		}
	if (strcmp ("nbr_data_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->nbr_data_ptr);
		FOUT
		}
	if (strcmp ("mgmt_if_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->mgmt_if_ptr);
		FOUT
		}
	if (strcmp ("tr_info" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->tr_info);
		FOUT
		}
	if (strcmp ("own_process_record_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->own_process_record_handle);
		FOUT
		}
	if (strcmp ("conn_handle_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->conn_handle_ptr);
		FOUT
		}
	if (strcmp ("pvx_source" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->pvx_source);
		FOUT
		}
	if (strcmp ("trunk_report_list_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->trunk_report_list_ptr);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

