/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/atm/ams_atm_call_control.pr.c (145088 bytes, 3640 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* Process model C form file: ams_atm_call_control.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char ams_atm_call_control_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_runsim 7 6B12F4DE 6B12F4DE 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                 ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

#include <ams_interfaces_v2.h>
#include <ams_atm_interfaces_v3.h>
#include <ams_atm_api.h>
#include <ams_atm_sim_attr_cache.h>
#include <ams_aal_interfaces.h>
#include <oms_pr.h>
#include <oms_tan.h>
#include <ams_basetraf_defs.h>
#include <oms_atm_pvc_notif_log_support.h>
#include <oms_basetraf_ext.h>
#include <oms_data_def.h>

/* Defines for 'if' expressions within states. */
#define NEIGHBOR_NOTIFY		((op_intrpt_type () == OPC_INTRPT_REMOTE) && \
							 (op_intrpt_code () == AMSC_NEIGHBOR_NOTIFY))

#define NOTIFY_COMPLETE  	((ams_neighbor_notify_is_complete (nbr_data_ptr) == OPC_TRUE))

#define LTRACE_ACTIVE		(op_prg_odb_ltrace_active ("ams") ||		\
							 op_prg_odb_ltrace_active ("ams_atm") ||	\
							 op_prg_odb_ltrace_active ("ams_atm_call_control"))
	
#define LTRACE_PVX				(op_prg_odb_ltrace_active ("pvx"))
	
#define BASETRAF_TRACE_ACTIVE	((op_prg_odb_ltrace_active ("ams_basetraf")) || \
								 (op_prg_odb_ltrace_active ("basetraf")))

/* Define a constant for end of simulation		*/
#define	AMSC_CC_END_OF_SIM	-1.0

/* Types of Primitives from client can be related to: 	*/
/* 1. ATM Connection.									*/
/* 2. AAL Connection									*/
#define	Est_Req				primitive == AMSC_SETUP_Req ||   \
							primitive == AMSC_AA_ESTAB_Req
#define Est_Ind				primitive == AMSC_SETUP_Ind || 	 \
							primitive == AMSC_AA_ESTAB_Ind
#define Est_Con				primitive == AMSC_SETUP_Con || 	 \
							primitive == AMSC_AA_ESTAB_Con
#define	Rel_Req				primitive == AMSC_RELEASE_Req || \
							primitive == AMSC_AA_RELEASE_Req
#define	Rel_Ind				primitive == AMSC_RELEASE_Ind || \
  							primitive == AMSC_AA_RELEASE_Ind
#define	Rel_Con				primitive == AMSC_RELEASE_Con || \
							primitive == AMSC_AA_RELEASE_Con

#define BASETRAF_SND		primitive == AMSC_BASETRAF_SEND
#define DATA				intrpt_type == OPC_INTRPT_STRM || \
							BASETRAF_SND

/* Windows uses _stricmp instead of strcasecmp for		*/
/* case-insensitive comparisons							*/
/* HOST_PC_INTEL_WIN32 is defined by comp_msvc, so it	*/
/* will always be present on Windows.					*/
#if defined (HOST_PC_INTEL_WIN32)
#	define	STRCASECMP	_stricmp
#else
#	define	STRCASECMP	strcasecmp
#endif

/* Globals for Call Blocking ratio statistics   */
static Stathandle   call_block_ratio_ghandle;
static Stathandle	call_setup_time_ghandle;

/* Flag to indicate whether the routes dump		*/
/* has already been cleared by another process	*/
static Boolean		atm_dump_file_cleared = OPC_FALSE;

/* Function Prototypes	*/
static void		ams_atm_call_control_sv_init (void);
static void		ams_atm_call_control_nbr_intrpt_proc (AmsT_Neighbor_Data* ndata_ptr, 
	AmsT_Neighbor_Desc* ndesc_ptr,void* state_ptr);
static void		ams_cc_basetraf_spawn (void);
static void		ams_cc_signal_to_sigmod (Ici* if_iciptr, int primitive);
static void		ams_cc_signal_to_aal (Ici* if_iciptr, int primitive);
static void		ams_cc_signal_to_apl (Objid apl_module_id, Ici* if_iciptr, int primitive);
static void		ams_call_control_conn_handle_bind (AtmT_Connection_Handle atm_conn_handle);
static Objid	ams_call_control_apl_objid_obtain (int sap_number);
static void		ams_call_control_delete_spvx (void*, int);
static void		ams_cc_spvx_conn_handle_remove (AtmT_Connection_Handle atm_connection_handle);
static void		ams_atm_call_control_spvx_port_conf (AtmT_Connection_Handle atm_connection_handle);
static void		ams_atm_call_control_spvp_port_conf (AtmT_Connection_Handle atm_conn_hndl,
						char* port_name, int vpi_value, Boolean rev_dir_flag);
static void		ams_atm_call_control_spvc_port_conf (AtmT_Connection_Handle atm_conn_hndl,
						int source_atm_address, int dest_atm_address, char* port_name,
						int vpi_value, int vci_value, Boolean rev_dir_flag, Boolean soft_pvc);
static void		ams_call_control_setup (AmsT_PVX_Desc*);
static void		ams_call_control_error (const char*, const char*, const char*);

static void 	ams_cc_spvx_conf_spawn(void);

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
	AtmT_ATM_State*	        		atm_state_ptr                                   ;	/* ATM state of this entire node. System-wide  */
	                        		                                                	/* ATM information is maintained here.       */
	List*	                  		stored_event_lptr                               ;	/* List for storing all events that occur before  */
	                        		                                                	/* completion of neighbor notification process.  */
	Boolean	                		stored_event_pending                            ;	/* Is there a stored event that needs to be processed  */
	Objid	                  		my_id                                           ;	/* Object ID of the call control process.  */
	Objid	                  		my_node_id                                      ;	/* Object ID of the encompassing node  */
	char	                   		proc_model_name [64]                            ;	/* Name of this process model. It is good to hardcode the names as   */
	                        		                                                	/* they can change. But storing them will be usefule while printing  */
	                        		                                                	/* out error messages.                                               */
	char	                   		pid_string [256]                                ;	/* Name of this process model. It is good to hardcode the names as   */
	                        		                                                	/* they can change. But storing them will be usefule while printing  */
	                        		                                                	/* out error messages.                                               */
	AmsT_Neighbor_Data*	    		nbr_data_ptr                                    ;	/* The "neighbor data" stores information about the connected neighbors  */
	                        		                                                	/* This layer expects to be connected to atleast to the signaling later  */
	                        		                                                	/* and the AAL layer.                                                    */
	Objid	                  		sig_layer_module_id                             ;	/* Object ID of the signaling module. The call control will often  */
	                        		                                                	/* communicate with the signaling layer to create and tear down    */
	                        		                                                	/* connections.                                                    */
	Objid	                  		aal_module_id                                   ;	/* Object ID of the AAL module. The call control forwards data  */
	                        		                                                	/* to this layer, after the connection has been setup.          */
	int	                    		from_aal_stream_index                           ;	/* Stream through which the traffic from AAL is received.  */
	int	                    		to_aal_stream_index                             ;	/* Stream index that should be used to reach AAL.  */
	int	                    		from_sig_layer_stream_index                     ;	/* Stream through which the traffic from signaling module is received.  */
	int	                    		to_sig_layer_stream_index                       ;	/* Stream index that should be used to reach the signaling module.  */
	List*	                  		atm_conn_list_ptr                               ;	/* List of ATM connections that currently exist on this node.  */
	Stathandle	             		call_block_ratio_lhandle                        ;	/* Stathandle for Call Blocking Ratio (local stat)  */
	Stathandle	             		call_setup_time_lhandle                         ;	/* Stathandle for Call Setup Time (local stat)  */
	int	                    		calls_attempted_local_count                     ;	/* Number of calls attempted by this node  */
	int	                    		calls_rejected_local_count                      ;	/* Number of calls that were initiated from this node and were   */
	                        		                                                	/* rejected (by Call Admission Control or Route Lookup Failure)  */
	List*	                  		pvx_conn_handle_lptr                            ;	/* List of connection handles corresponding to PVCs  */
	                        		                                                	/* or PVPs originating at this node                   */
	OmsT_Pr_Handle	         		my_oms_pr_rec_handle                            ;	/* Handle for this process maintained by oms_pr package  */
	Prohandle	              		ams_basetraf_prohandle                          ;	/* Handle to the ams_basetraf child process  */
	AmsT_Basetraf_CC_Ptc_Mem*			ams_basetraf_ptc_mem_ptr                        ;	/* Pointer to memory shared between this process and child  */
	                        		                                                	/* ams_basetraf process.                             */
	int	                    		ams_basetraf_proid                              ;	/* Process ID of the ams_basetraf child process  */
	Prohandle	              		my_prohandle                                    ;	/* Process handle of this process  */
	Boolean	                		use_ams_basetraf                                ;	/* Will this node use background traffic via ATM?  */
	Boolean	                		ready_to_process_new_call                       ;	/* This one is used in sequential setup. When it is true, new  */
	                        		                                                	/* calls have to wait till old ones finished.                  */
	List*	                  		list_of_call_to_process                         ;	/* This list stores all the calls to be processed  */
	Boolean	                		export_routed_connections                       ;	/* Flag to indicate to export routed connections  */
	Boolean	                		export_unrouted_connections                     ;	/* Flag to indicate to export unrouted connections  */
	int	                    		spvx_setup_mode                                 ;	/* Mode of setup of the SPVX connections based on the  */
	                        		                                                	/* demand sequencing attribute                         */
	} ams_atm_call_control_state;

#define atm_state_ptr           		op_sv_ptr->atm_state_ptr
#define stored_event_lptr       		op_sv_ptr->stored_event_lptr
#define stored_event_pending    		op_sv_ptr->stored_event_pending
#define my_id                   		op_sv_ptr->my_id
#define my_node_id              		op_sv_ptr->my_node_id
#define proc_model_name         		op_sv_ptr->proc_model_name
#define pid_string              		op_sv_ptr->pid_string
#define nbr_data_ptr            		op_sv_ptr->nbr_data_ptr
#define sig_layer_module_id     		op_sv_ptr->sig_layer_module_id
#define aal_module_id           		op_sv_ptr->aal_module_id
#define from_aal_stream_index   		op_sv_ptr->from_aal_stream_index
#define to_aal_stream_index     		op_sv_ptr->to_aal_stream_index
#define from_sig_layer_stream_index		op_sv_ptr->from_sig_layer_stream_index
#define to_sig_layer_stream_index		op_sv_ptr->to_sig_layer_stream_index
#define atm_conn_list_ptr       		op_sv_ptr->atm_conn_list_ptr
#define call_block_ratio_lhandle		op_sv_ptr->call_block_ratio_lhandle
#define call_setup_time_lhandle 		op_sv_ptr->call_setup_time_lhandle
#define calls_attempted_local_count		op_sv_ptr->calls_attempted_local_count
#define calls_rejected_local_count		op_sv_ptr->calls_rejected_local_count
#define pvx_conn_handle_lptr    		op_sv_ptr->pvx_conn_handle_lptr
#define my_oms_pr_rec_handle    		op_sv_ptr->my_oms_pr_rec_handle
#define ams_basetraf_prohandle  		op_sv_ptr->ams_basetraf_prohandle
#define ams_basetraf_ptc_mem_ptr		op_sv_ptr->ams_basetraf_ptc_mem_ptr
#define ams_basetraf_proid      		op_sv_ptr->ams_basetraf_proid
#define my_prohandle            		op_sv_ptr->my_prohandle
#define use_ams_basetraf        		op_sv_ptr->use_ams_basetraf
#define ready_to_process_new_call		op_sv_ptr->ready_to_process_new_call
#define list_of_call_to_process 		op_sv_ptr->list_of_call_to_process
#define export_routed_connections		op_sv_ptr->export_routed_connections
#define export_unrouted_connections		op_sv_ptr->export_unrouted_connections
#define spvx_setup_mode         		op_sv_ptr->spvx_setup_mode

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	ams_atm_call_control_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((ams_atm_call_control_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void
ams_atm_call_control_sv_init (void)
	{
	/** Initialize all state variables that belongs to this process	**/
	FIN (ams_atm_call_control_sv_init ());
  
	/* Obtain the process handle of this process				*/
	my_prohandle = op_pro_self ();

	/* Obtain the object ID of this process' parent module.		*/
	my_id = op_id_self ();

	/* Obtain the node ID for convienient access				*/
	my_node_id = op_topo_parent (op_id_self ());

	/* Obtain the process model name							*/
	op_ima_obj_attr_get (my_id, "process model", proc_model_name);
	
	/* Initialize the neighboring module IDs to NULL.  Neighbor */
	/* notification process depends on this intialization		*/
	sig_layer_module_id = OPC_OBJID_NULL;
	aal_module_id		= OPC_OBJID_NULL;

	/* Intialize the stored  event list							*/
	stored_event_lptr = op_prg_list_create ();
	
	/* Initialize the connection handle lists for PVCs/PVPs	*/
	pvx_conn_handle_lptr = op_prg_list_create ();
	
	/*	Register the process in the model-wide registry.			*/
	my_oms_pr_rec_handle = oms_pr_process_register 
		(my_node_id, my_id, op_pro_self (), proc_model_name);
	
	/* Register the connection handle lists in the process registry.	*/
	/* Also, register the "protocol" as "call_control"					*/
	oms_pr_attr_set (my_oms_pr_rec_handle,
		"pvx conn handle list", OMSC_PR_POINTER, pvx_conn_handle_lptr,
		"protocol", OMSC_PR_STRING, AMSC_MOD_PROTO_CALL_CONTROL,
		OPC_NIL);
	
	FOUT;
	}

static void
ams_atm_call_control_nbr_intrpt_proc (AmsT_Neighbor_Data* PRG_ARG_UNUSED (ndata_ptr), 
	AmsT_Neighbor_Desc* ndesc_ptr, void* PRG_ARG_UNUSED (state_ptr))
	{
	AmsT_Neighbor_Verify_Desc	vdesc;

	/** This procedure handles a neighbor notification event in the	**/
	/** ATM call control layer.  It determines the neighbor's object**/
	/** ID and type, and verifies that there are a correct number	**/
	/**  of interconnections.										**/
	FIN (ams_atm_call_control_nbr_intrpt_proc (ndata_ptr, ndesc_ptr, state_ptr));

	/* Switch based on the AMS type. */
	switch (ndesc_ptr->module_amstype)
		{
		case AMSC_MTYPE_ATM_SIG:
			{
			/* Build the verify desc data structure. */
			vdesc.mod_id 		= my_id;
			vdesc.nbr_id 		= ndesc_ptr->module_objid;
			vdesc.nbr_id_ptr 	= &sig_layer_module_id;
			vdesc.mod_name 		= "ATM Call Control";
			vdesc.nbr_name 		= "ATM Signaling";
			vdesc.nbr_type 		= AMSC_MTYPE_ATM_SIG;
			vdesc.from_nbr_strm_cnt 		= 1;
			vdesc.from_nbr_strm_index_ptr 	= OPC_NIL;
			vdesc.to_nbr_strm_cnt 			= 1;
			vdesc.to_nbr_strm_index_ptr 	= OPC_NIL;

			/* Verify that the neighbor has the correct characteristics. */
			ams_neighbor_verify (&vdesc);
			break;
			}

		case AMSC_MTYPE_AAL:
			{
			/* Build the verify desc data structure. */
			vdesc.mod_id 		= my_id;
			vdesc.nbr_id 		= ndesc_ptr->module_objid;
			vdesc.nbr_id_ptr 	= &aal_module_id;
			vdesc.mod_name 		= "ATM Layer";
			vdesc.nbr_name 		= "AAL";
			vdesc.nbr_type 		= AMSC_MTYPE_AAL;
			vdesc.from_nbr_strm_cnt 		= 1;
			vdesc.from_nbr_strm_index_ptr 	= &from_aal_stream_index; 
			vdesc.to_nbr_strm_cnt 			= 1;
			vdesc.to_nbr_strm_index_ptr 	= &to_aal_stream_index;

			/* Verify that the neighbor has the correct characteristics. */
			ams_neighbor_verify (&vdesc);

			break;
			}

		default:
			{
			/* The only other type of module that can be neighbouring with the 	*/
			/* call control are ATM clients (ATM Service Users) or the routing	*/
			/* module. There can be	more than one client module sitting on top 	*/
			/* of call control. So,	storing details of the client modules is 	*/
			/* skipped, but a check to make sure that the indication was 		*/
			/* received from a client is required.								*/
			if (ndesc_ptr->module_amstype != AMSC_MTYPE_ATM_CLIENT &&
				ndesc_ptr->module_amstype != AMSC_MTYPE_ATM_RTE)
				{
				/* This is an unexpected neighbor.  Issue error message. 		*/
				ams_call_control_error ("Received a neighbor notification from a module",
					"of an unexpected type.", OPC_NIL);
				}

			break;
			}
		}

	/* If all of the neighbors have checked in, verify that all of the 	*/
	/* required module types have been located.  If not, then issue		*/
	/* an error message and exit the simulation.						*/
	if (ams_neighbor_notify_is_complete (nbr_data_ptr) == OPC_TRUE)
		{
		if ((sig_layer_module_id == OPC_OBJID_NULL) ||
			(aal_module_id == OPC_OBJID_NULL))
			{
			/* At least one of the required module types is missing. Issue	*/
			/* error message.												*/
			ams_call_control_error ("Did not receive neighbor notifications from",
				"all required module types, which are AMSC_MTYPE_ATM_MGMT,",
				"AMSC_MTYPE_ATM_XLATE, and AMSC_MTYPE_ATM_SWITCH.");
			}
 		}

	FOUT;
	}

static void
ams_cc_basetraf_spawn (void)
	{	
	/* Spawn a basetraf process which is traffic generator for	*/
	/* background traffic information of this node. It will be	*/
	/* spawned for connected interfaces only.					*/
	FIN (ams_cc_basetraf_spawn (void));

	/* The background traffic generating child process will be spawned */
	/* if there is at least one demand, incoming or outgoing, tied to  */
	/* the surrounding node. */
	use_ams_basetraf = (
		(op_topo_assoc_count(my_node_id, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_DEMAND_FLOW)>0) 
	     || (op_topo_assoc_count(my_node_id, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_DEMAND_FLOW)>0)
		 || (op_topo_assoc_count(my_node_id, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_DEMAND_CONN)>0)
		 || (op_topo_assoc_count(my_node_id, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_DEMAND_CONN)>0));
	
	if (use_ams_basetraf)
		{
		/* Spawn ams_basetraf.  This child process will create an		*/
		/* instance of oms_basetraf_src, which will generate tracer 	*/
		/* packets containing traffic information about bgutil demands	*/
		/* attached to this node. 										*/
		/* If this node has no traffic specified on its attached demand,*/
		/* the ams_basetraf/oms_basetraf_src child processes will not   */
		/* have any effect.									            */
		/* When we create the child process, we install shared memory,  */
		/* which we will later use to receive a packet from the child	*/
		/* or send a packet to the child.								*/
	
		/* First, allocate and initialize parent-to-child memory		*/
		ams_basetraf_ptc_mem_ptr = (AmsT_Basetraf_CC_Ptc_Mem*) 
			op_prg_mem_alloc (sizeof (AmsT_Basetraf_CC_Ptc_Mem));
		ams_basetraf_ptc_mem_ptr->tracer_pkptr = OPC_NIL;
		ams_basetraf_ptc_mem_ptr->pvx_conn_hndl_lptr = pvx_conn_handle_lptr;
		ams_basetraf_ptc_mem_ptr->neighbor_data_ptr = nbr_data_ptr;
		ams_basetraf_ptc_mem_ptr->atm_st_ptr = atm_state_ptr;

		ams_basetraf_prohandle = op_pro_create ("ams_basetraf", ams_basetraf_ptc_mem_ptr);
		if (op_pro_id (ams_basetraf_prohandle) == OPC_PRO_ID_INVALID)
			{
			/* Print error and end sim if unable to correctly create child process */
			ams_call_control_error ("Unable to create child ams_basetraf_src process.",
				OPC_NIL, OPC_NIL);
			}
		ams_basetraf_proid = op_pro_id (ams_basetraf_prohandle);
	
		/* Invoke the process to initialize	it */
		op_pro_invoke (ams_basetraf_prohandle, OPC_NIL);
		}
	
	FOUT;
	}


static void
ams_cc_signal_to_sigmod (Ici* if_iciptr, int primitive)
	{
	/** This procedure will forward the setup request from the 	**/
	/** application to the signaling layer.						**/
	FIN (ams_cc_signal_to_sigmod (if_iciptr, primitive));

	/* Set the primitive 									*/
	op_ici_attr_set (if_iciptr, "primitive", primitive);
	
	/* Install the ICI										*/
	op_ici_install (if_iciptr);

	/* Send the remote interrupt to the Signaling Module.	*/
	op_intrpt_force_remote (AMSC_INTERFACE_SIGNAL, sig_layer_module_id);
	
	FOUT;
	}

static void
ams_cc_signal_to_aal (Ici* if_iciptr, int primitive)
	{
	/** This procedure will forward the setup request from the 	**/
	/** application to the AAL module.							**/
	FIN (ams_cc_signal_to_aal (Ici*));

	/* Set the primitive and install the ICI 				*/
	op_ici_attr_set (if_iciptr, "primitive", primitive);
	op_ici_install (if_iciptr);

	/* Send the remote interrupt to the AAL module.			*/
	op_intrpt_force_remote (primitive, aal_module_id);

	FOUT;
	}

static void
ams_cc_signal_to_apl (Objid apl_module_id, Ici* if_iciptr, int primitive)
	{
	char	trace_str1 [512];
	char	trace_str2 [512];
	char	node_name  [OMSC_HNAME_MAX_LEN];
	
	/** This procedure will forward the setup request from the 	**/
	/** application to the Application layer.					**/
	FIN (ams_cc_signal_to_apl (<args>));

	
	/* Set the primitive and install the ICI 				*/
	op_ici_attr_set (if_iciptr, "primitive", primitive);
	op_ici_install (if_iciptr);

	/* Send the remote interrupt to the Application Module.	*/
	if (apl_module_id != OPC_OBJID_INVALID)
	    {
	    op_intrpt_force_remote (AMSC_INTERFACE_SIGNAL, apl_module_id);
	    }
	else
	    {
	    if (LTRACE_ACTIVE)
			{			
			oms_tan_hname_get (my_node_id, node_name);
			sprintf (trace_str1, 
				"Attempted to signal invalid application module from call control module (%d)",
				my_id);
			sprintf (trace_str2, "in node (%s, objid: %d)", node_name, my_node_id);
			op_prg_odb_print_major (pid_string, trace_str1, trace_str2, OPC_NIL);
			}
	    }

	FOUT;
	}

static void
ams_call_control_conn_handle_bind (AtmT_Connection_Handle atm_conn_handle)
	{
	int 			vci_value 	= OPC_INT_UNDEF;
	int				vpi_value 	= OPC_INT_UNDEF;
	int				port_value 	= OPC_INT_UNDEF;
	AtmT_Port_Desc*	pdesc_ptr 	= OPC_NIL;
	AtmT_VP_Desc*	vp_ptr		= OPC_NIL;
	AtmT_VC_Desc*	vc_ptr		= OPC_NIL;

	/* This procedure associates the connection handle with	*/
	/* the VC descriptor held in the ATM state.This will 	*/
	/* help to draw the connection handle using the VPI/VCI */
	/* fields. This will be done for incoming packets where	*/
	/* all you have is the VPI and VCI it carries.			*/
	FIN (ams_call_control_conn_handle_bind (atm_connection_handle));

	/* Get the connection parameter values.					*/
	ams_atm_conn_param_get (atm_conn_handle, AMSC_CONN_PARAM_VPI_VALUE,
							&vpi_value);
	ams_atm_conn_param_get (atm_conn_handle, AMSC_CONN_PARAM_VCI_VALUE,
							&vci_value);
	ams_atm_conn_param_get (atm_conn_handle, AMSC_CONN_PARAM_PORT_VALUE,
							&port_value);

	/* Find vc description from port/vpi/vci combination	*/
	pdesc_ptr = &atm_state_ptr->port_data.port_array [port_value];
	
	vp_ptr = &pdesc_ptr->vp_data.vp_array [vpi_value];

	if (vci_value != AMSC_ATM_VCI_UNSET)
		{
		vc_ptr = vp_ptr->vc_array [vci_value];

		/* Set the connection handle in the vc description		*/
		vc_ptr->connection_handle = atm_conn_handle;
		}

	FOUT;
	}	

static Objid
ams_call_control_apl_objid_obtain (int sap_number)	
	{
    AmsT_Neighbor_Desc*		nbr_desc_ptr;
	int						i, count, client_index;
	double					dval;

	/** This procedure returns the object ID of the AAL client	**/
	/** module attached at the SAP specified by the SAP number.	**/
	/** The symbolic constant value AMSC_AAL_SAP_ANY may be 	**/
	/** used to have the AAL module randomly choose from a		**/
	/** client module.	If no such AAL client module exists or	**/
	/** any other error occurs, the value OPC_OBJID_INVALID 	**/
	/** will be returned.										**/
	FIN (ams_call_control_apl_objid_obtain (sap_number));

	/* If a specific SAP number is specified, use it to look	*/
	/* into the neighbor information data structure.			*/
	if (sap_number != AMSC_AAL_SAP_ANY)
		{
        /* Verify that the SAP number is within a valid range. 	*/
		if (sap_number >= nbr_data_ptr->stream_array_size)
			{
			/* The SAP number is greater than any possible SAP	*/
			/* number for this AAL module.  Return the error	*/
			/* value.											*/
			FRET (OPC_OBJID_INVALID);
			}

		/* Obtain the neighbor descriptor for the specified		*/
		/* module.												*/
	    nbr_desc_ptr = nbr_data_ptr->stream_array [sap_number].in_ndesc_ptr;

		/* Verify that there is a neighbor there.				*/
		if (nbr_desc_ptr == OPC_NIL)
			{
			/* There is no neighbor module at that SAP.  Return	*/
			/* the error value.									*/
			FRET (OPC_OBJID_INVALID);
			}

		/* Verify that the neighbor module is an AAL client		*/
		/* module.												*/
		if (nbr_desc_ptr->module_amstype != AMSC_MTYPE_ATM_CLIENT)
			{
			/* The neighbor is not an AAL client module. Return	*/
			/* the error value.									*/
			FRET (OPC_OBJID_INVALID);
			}

		/* The neighbor has been verified to be a valid AAL		*/
		/* client module SAP.  Return the neighbor module's 	*/
		/* object ID.											*/
		FRET (nbr_desc_ptr->module_objid);
		}

	/* The calling party requested any AAL client, so attempt	*/
	/* to choose one.											*/
	/* Determine how many AAL client modules are neighbors.		*/
	count = 0;
	for (i = 0; i < nbr_data_ptr->stream_array_size; i++)
		{
		/* Obtain the i-th in neighor descriptor.	*/
		nbr_desc_ptr = nbr_data_ptr->stream_array [i].in_ndesc_ptr;

		/* Include this neighbor if is the the correct type. */
		if (nbr_desc_ptr != OPC_NIL && 
			nbr_desc_ptr->module_amstype == AMSC_MTYPE_ATM_CLIENT)
			{
			count++;
			}
		}

	/* If there are none, then return the error value. */
	if (count == 0)
		FRET (OPC_OBJID_INVALID);

	/* Randomly choose a neighbor AAL client. */
	dval = op_dist_uniform ((double) count);
	if (dval == OPC_DBL_INVALID)
		ams_call_control_error ("Unable to get AAL client index from distribution.", 
								OPC_NIL, OPC_NIL);
	client_index = (int) dval;

	/* Loop through the neighbor modules and find the 	*/
	/* client-index-th one.								*/
	count = 0; 
	for (i = 0; i < nbr_data_ptr->stream_array_size; i++)
		{
		/* Obtain the i-th in neighbor descriptor.	*/
		nbr_desc_ptr = nbr_data_ptr->stream_array [i].in_ndesc_ptr;

		/* Include this neighbor if is the the correct type. */
		if (nbr_desc_ptr != OPC_NIL && 
			nbr_desc_ptr->module_amstype == AMSC_MTYPE_ATM_CLIENT)
			{
			/* Determine if this is the client. */
			if (count == client_index)
				{
				/* This the the randomly chosen client module.	*/
				/* Return the client module's object ID.		*/
				FRET (nbr_desc_ptr->module_objid);
				}
			else
				{
				/* Increment the count of found AAL clients.	*/
				count++;
				}
			}
		}

	/* If, for some unexpected reason, there is no client	*/
	/* at this point, return the error value.				*/
	FRET (OPC_OBJID_INVALID);	
	} 

static void
ams_call_control_delete_spvx (void* atm_conn_handle1, int PRG_ARG_UNUSED (code))
	{
	AtmT_Conn_Type			conn_type = AtmC_Conn_Type_Unknown;
	Objid					apl_mod_id;
	Ici*					if_iciptr = OPC_NIL;
	double					deletion_time;
	AtmT_Connection_Handle 	atm_conn_handle;
	
	/** This function deletes an SPVx by requesting the higher layer 			**/
	/** to tear down its connection and then tearing down the ATM connection.	**/
	FIN (ams_call_control_delete_spvx (atm_conn_handle, code));
	
	atm_conn_handle = (AtmT_Connection_Handle) atm_conn_handle1;

	/* Get the connection type	*/
	ams_atm_conn_param_get (atm_conn_handle, AMSC_CONN_PARAM_CONN_TYPE, &conn_type);
	
	/* Do not delete SPVC connections that carry background traffic	*/
	if ((conn_type == AtmC_Conn_Type_SPVC) &&
		(atm_conn_handle->conn_stat_handles_ptr != OPC_NIL) &&
		(atm_conn_handle->conn_stat_handles_ptr->load_bgutil_routed_state_ptr != OPC_NIL))
		{
		/* This is a SPVC connection that is carrying background traffic	*/
		/* Do not delete this connection. Write a log message.				*/
		ams_atm_conn_carrying_bkg_traf_log_write (atm_conn_handle->traffic_contract_ptr->connection_name);
		
		FOUT;
		}
	
	/* Check registration status of this connection handle */
	if (ams_atm_conn_client_register_status_check (atm_conn_handle) == OPC_TRUE)
		{
		/* Get the Objid of the higher-layer (application) module	*/
		ams_atm_conn_param_get (atm_conn_handle, AMSC_CONN_INFO_APL_OBJID, &apl_mod_id);
		
		/* Get the SPVX deletion time	*/
		ams_atm_conn_param_get (atm_conn_handle, AMSC_CONN_INFO_SPVX_DEL_TIME, &deletion_time);
	
		/* First indicate a connection close to the higher layer.		*/
		if (apl_mod_id != OPC_OBJID_INVALID)
			{
			/* Check if the deletion time is not end of simulation.	*/
			/* This could have been changed by one of the clients 	*/
			/* of call control.										*/
			if (deletion_time != AMSC_CC_END_OF_SIM)
				{
				if (LTRACE_ACTIVE)			
					op_prg_odb_print_major (
						"Issuing connection close to higher layer from call control", OPC_NIL);
				
				ams_cc_signal_to_apl (apl_mod_id, atm_conn_handle->conn_iciptr, AMSC_RELEASE_Req);
				}
			else
				{
				FOUT;
				}
			}
		}
	else
		{
		/* If there are no clients for this connection handle	*/
		/* initiate connection teardown procedure.				*/
        if_iciptr = op_ici_create (AMSC_CONN_ICI);
		
        if ((if_iciptr == OPC_NIL) ||
			op_ici_attr_set (if_iciptr, "atm conn handle", atm_conn_handle) == OPC_COMPCODE_FAILURE)
			ams_call_control_error ("Unable to create/initialize connection ICI", OPC_NIL, OPC_NIL);

		ams_cc_signal_to_sigmod (if_iciptr, AMSC_RELEASE_Req);
		}
	
	/* Set the status of this connection to be released so that	*/
	/* no applications use this connection while it is waiting	*/
	/* for RELEASE_CONFIRMATION.								*/
	ams_atm_conn_param_set (atm_conn_handle, AMSC_CONN_PARAM_CONN_STATUS,
		AtmC_Conn_Status_Release);
	
	FOUT;
	}

static void
ams_cc_spvx_conn_handle_remove (AtmT_Connection_Handle atm_connection_handle)
	{	
	int							vpi_value, sup_vpi_value;
	int							vci_value, sup_vci_value;
	int							conn_type, sup_conn_type;
	AtmT_Connection_Handle		tmp_atm_conn_handle;
	int							count, size;

	/** Remove SPVX connection handle from the list **/
	FIN (ams_cc_spvx_conn_handle_remove (AtmT_Connection_Handle));
	
	ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_VPI_VALUE, &vpi_value);
	ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_VCI_VALUE, &vci_value);
	ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_CONN_TYPE, &conn_type);
	
	size = op_prg_list_size (pvx_conn_handle_lptr);
	
	for (count = 0; count < size; count++)
		{
		tmp_atm_conn_handle = (AtmT_Connection_Handle) op_prg_list_access (pvx_conn_handle_lptr, count);
		
		ams_atm_conn_param_get (tmp_atm_conn_handle, AMSC_CONN_PARAM_VPI_VALUE, &sup_vpi_value);
		ams_atm_conn_param_get (tmp_atm_conn_handle, AMSC_CONN_PARAM_VCI_VALUE, &sup_vci_value);
		ams_atm_conn_param_get (tmp_atm_conn_handle, AMSC_CONN_PARAM_CONN_TYPE, &sup_conn_type);
		
		if (vpi_value == sup_vpi_value && vci_value == sup_vci_value && conn_type == sup_conn_type)
			{
			op_prg_list_remove (pvx_conn_handle_lptr, count);
			
			break;
			}
		}
	
	FOUT;
	}

static void
ams_call_control_setup (AmsT_PVX_Desc* pvx_element_ptr)
	{
	int 								cc_to_apl_strm_id;
	AtmT_Connection_Handle 				atm_connection_handle;
	AmsT_Traf_Characteristic_Desc*		in_char_desc_ptr = OPC_NIL;
	AmsT_Traf_Characteristic_Desc*		out_char_desc_ptr = OPC_NIL;
	AmsT_Traf_Characteristic_Desc*		tmp_char_desc_ptr = OPC_NIL;
	Boolean								spvx_demand_sequencing_output = ams_atm_spvx_demand_seq_log_export_get ();
	char								str1[256];
	int									src_port_num;
	
	/** This function does the call control setup.			**/
	/** In squential mode, when one call is sent out		**/
	/** the next call will be sent out when first one is 	**/
	/** finished.											**/
	FIN (ams_call_control_setup (<args>));
	
	/* If it is sequential, put the new call at the end of	*/
	/* the list when it is not OPC_NIL						*/
	if (spvx_setup_mode == 1)
		{ 
		if( pvx_element_ptr != OPC_NIL)
			op_prg_list_insert (list_of_call_to_process, pvx_element_ptr, OPC_LISTPOS_TAIL);
		
		/* If we can process new call and the list is not   */
		/* empty, we process the call at the head of the 	*/
		/* list												*/
		if (ready_to_process_new_call && (op_prg_list_size (list_of_call_to_process) > 0) )
			pvx_element_ptr = (AmsT_PVX_Desc*) op_prg_list_remove (list_of_call_to_process,OPC_LISTPOS_HEAD);
		else
			pvx_element_ptr = OPC_NIL;
		}	
	
	/* Here we just print it to the temp. string		*/
	/* becase when we print it after end_of_sim			*/
	/* interupt, some memory seems to be relased		*/
	/* which causes print error							*/
	if ((pvx_element_ptr != OPC_NIL) && spvx_demand_sequencing_output)
		oms_atm_pvx_sorted_list_log_write (pvx_element_ptr, OPC_TRUE);
    
	/* Check if we have a valid port number available	*/
	/* It can be possible that unconnected port numbers	*/
	/* have been configured on the PVCs and thus no		*/
	/* valid connected port can be found				*/
	src_port_num = ams_atm_obtain_int_port_from_port_name (atm_state_ptr, pvx_element_ptr->source_port_name);
	
	/* If there is no valid port number is found then 	*/
	/* set the port name as "Unassigned" (default value)*/
	if (src_port_num == -1)
		strcpy (pvx_element_ptr->source_port_name, "Unassigned");
	
	/* Ensure that the return PVX pointer is valid		*/
	if ((pvx_element_ptr != OPC_NIL) && (pvx_element_ptr->source_node_objid == my_node_id))
		{	
		/* Create a connection handle for this connection			*/
		atm_connection_handle = ams_atm_conn_handle_create (nbr_data_ptr);

		/* Set this connection's name */
		if (atm_connection_handle->conn_name  == OPC_NIL)
			{
			atm_connection_handle->conn_name = (char *) op_prg_mem_alloc (sizeof (char)* 
				(strlen (pvx_element_ptr->spvx_name) + 1)); 
			strcpy(atm_connection_handle->conn_name, pvx_element_ptr->spvx_name);
			}

		if (pvx_element_ptr->spvx_type == 0)
			{
			/* Set the connection type to be PVC */
			ams_atm_conn_param_set (atm_connection_handle, 
				AMSC_CONN_PARAM_CONN_TYPE, AtmC_Conn_Type_SPVC);
			
			/* Get a default application layer object ID			*/
			atm_connection_handle->apl_mod_id = ams_call_control_apl_objid_obtain (AMSC_AAL_SAP_ANY);

			if (atm_connection_handle->apl_mod_id != OPC_OBJID_INVALID)
				{
				/* Find the stream connecting to the application module	*/
				cc_to_apl_strm_id = op_topo_connect (atm_connection_handle->call_control_mod_id, 
					atm_connection_handle->apl_mod_id, OPC_OBJTYPE_STRM, 0);
				op_ima_obj_attr_get (cc_to_apl_strm_id, "src stream", 
					&(atm_connection_handle->from_cc_to_apl_stream_index));
				}
			
			if (LTRACE_ACTIVE)
				op_prg_odb_print_major ("Setting up a SPVC", OPC_NIL);
			}
		else 
			{
			/* Set the connection type to be SPVP */
			ams_atm_conn_param_set (atm_connection_handle, AMSC_CONN_PARAM_CONN_TYPE, AtmC_Conn_Type_SPVP);
		
			/* The CONN_ICI for SPVP is created on its creation, as it will be used next when */
			/* the SPVP itself needs to be torn down. Unlike other connection types, no other	*/
			/* operations are performed on an SPVP's connection handle until then.				*/
		
			/* Create an interface ICI for the SPVP connection handle */
			atm_connection_handle->conn_iciptr = op_ici_create (AMSC_CONN_ICI);

			/* Set the connection handle in the ICI     */
			op_ici_attr_set (atm_connection_handle->conn_iciptr, "atm conn handle", atm_connection_handle);
			
			if (LTRACE_ACTIVE)
				op_prg_odb_print_major ("Setting up a SPVP", OPC_NIL);
			}
	
		/* Set the SPVX deletion time in the connection handle	*/
		ams_atm_conn_param_set (atm_connection_handle, AMSC_CONN_INFO_SPVX_DEL_TIME,
								pvx_element_ptr->pvx_stop_time);
		
		/* Set the Ingress and Egress Parameters in the connection handle	*/
		strcpy (atm_connection_handle->ingress_port_name, pvx_element_ptr->source_port_name);
		strcpy (atm_connection_handle->egress_port_name, pvx_element_ptr->dest_port_name);
		atm_connection_handle->ingress_vpi = pvx_element_ptr->source_vpi;
		atm_connection_handle->ingress_vci = pvx_element_ptr->source_vci;
		atm_connection_handle->egress_vpi = pvx_element_ptr->dest_vpi;
		atm_connection_handle->egress_vci = pvx_element_ptr->dest_vci;
		
		/* Set the traffic charcteristics in the connection handle */
		if ((pvx_element_ptr->pvx_traffic_contract_ptr->in_char_name != OPC_NIL) && 
			(pvx_element_ptr->pvx_traffic_contract_ptr->out_char_name != OPC_NIL))
			{
			/* Read incoming characteristics from the global database	*/
			tmp_char_desc_ptr = (AmsT_Traf_Characteristic_Desc*) 
					oms_data_def_entry_access ("Traffic Characteristics Definition", pvx_element_ptr->pvx_traffic_contract_ptr->in_char_name);
			if (tmp_char_desc_ptr == OPC_NIL)
				{
				if (!strcmp (pvx_element_ptr->pvx_traffic_contract_ptr->in_char_name, "Default"))
					in_char_desc_ptr = ams_atm_default_ip_characteristics_set ();
				else
					{
					sprintf (str1, "%s ", pvx_element_ptr->pvx_traffic_contract_ptr->in_char_name);
					strcat (str1, "is not defined in the Characteristics definition."); 
					ams_call_control_error ( str1, OPC_NIL, OPC_NIL);
					}
				}
			else
				in_char_desc_ptr = ams_traffic_characteristics_copy (tmp_char_desc_ptr);
			
			/* Read outgoing characteristics from the global database	*/
			tmp_char_desc_ptr = (AmsT_Traf_Characteristic_Desc*) 
				oms_data_def_entry_access ("Traffic Characteristics Definition", pvx_element_ptr->pvx_traffic_contract_ptr->out_char_name);
			if (tmp_char_desc_ptr == OPC_NIL) 
				{
				if (!strcmp (pvx_element_ptr->pvx_traffic_contract_ptr->out_char_name, "Default"))
					out_char_desc_ptr = ams_atm_default_ip_characteristics_set ();
				else
					{
					sprintf (str1, "%s ", pvx_element_ptr->pvx_traffic_contract_ptr->out_char_name);
					strcat (str1, "is not defined in the Characteristics definition."); 
					ams_call_control_error ( str1, OPC_NIL, OPC_NIL);
					}
				}
			else
				out_char_desc_ptr = ams_traffic_characteristics_copy (tmp_char_desc_ptr);
			}
		else
			ams_call_control_error ("No characteristics defined for these PVX connections",
				OPC_NIL, OPC_NIL);
		
		/* Set the incoming & outgoing pvx_char_desc_ptr in the connection handle */
		ams_atm_conn_param_set (atm_connection_handle, AMSC_CONN_PARAM_IN_CHAR_DESC_PTR, in_char_desc_ptr);
		ams_atm_conn_param_set (atm_connection_handle, AMSC_CONN_PARAM_OUT_CHAR_DESC_PTR, out_char_desc_ptr);

		
		/* Add connection handle to appropriate list	*/
		op_prg_list_insert (pvx_conn_handle_lptr, atm_connection_handle, OPC_LISTPOS_TAIL);
		
		/* Issue the ESTAB request		*/
		ams_atm_conn_on_subinterface_create (atm_connection_handle, pvx_element_ptr->dest_atm_address,
			AMSC_AAL_SAP_ANY, pvx_element_ptr->dest_minor_port, pvx_element_ptr->source_atm_address,
		   	pvx_element_ptr->source_minor_port, pvx_element_ptr->pvx_aal_type,
			pvx_element_ptr->pvx_qos_class, OPC_NIL /* aal_params_iciptr */,
			pvx_element_ptr->pvx_traffic_contract_ptr, pvx_element_ptr->pvx_qos_parms_ptr,
			AMSC_AAL_SSCOP_DISABLED);

		/* Retain the objid of the VC corresponding to this connection */
		atm_connection_handle->traffic_contract_ptr->vc_objid = pvx_element_ptr->vc_objid; 
	 
		/* If it is sequntial mode, we need to set flag */
		/* to 0, so no more call can be processed untill*/
		/* current one is finished						*/
		if(spvx_setup_mode == 1)
			ready_to_process_new_call = 0;
		}
	
	/* Otherwise, ignore request	*/
	FOUT;
	}


static void
ams_atm_call_control_spvx_port_conf (AtmT_Connection_Handle atm_connection_handle)
	{
	int						my_atm_address;
	int						port_num;
	AmsT_Traf_Contract*		traf_cont_ptr = OPC_NIL;
	AtmT_Call_Desc*			call_desc_ptr = OPC_NIL;
	AtmT_Port_Desc*			pdesc_ptr = OPC_NIL;
	AtmT_VP_Desc*			vp_desc_ptr = OPC_NIL;
	AtmT_VC_Desc*			vc_desc_ptr = OPC_NIL;
	Boolean					rev_dir_flag;

	/** Setup the user specified port configuration		**/
	/** associated with the SPVX.	This is only		**/
	/** setup for NNI nodes (not endstation).			**/
	FIN (ams_atm_call_control_spvx_port_conf (<args>));

	my_atm_address = atm_state_ptr->atm_address;
	traf_cont_ptr = atm_connection_handle->traffic_contract_ptr;

	if (atm_state_ptr->node_type == AtmC_UNI_Node)
		{
		if (LTRACE_ACTIVE)
			{
			op_prg_odb_print_major (pid_string, "This is a UNI node, so no port setup will be done.", OPC_NIL);
			}

		/* This is a UNI node.  There is no need to		*/
		/* setup the incoming port on an endstation.	*/
		FOUT;
		}

	/* Setup the port configuration. If this node is not 	*/
	/* the destination or the source, do nothing. 			*/
	if ((my_atm_address != atm_connection_handle->called_party_address) &&
		(my_atm_address != atm_connection_handle->calling_party_address))
		{
		FOUT;
		}

	/* Configure the Ingress/Egress Port according to the user specified parameters.	*/
	if (atm_connection_handle->conn_type == AtmC_Conn_Type_SPVP)
		{
		if (my_atm_address == atm_connection_handle->calling_party_address)
			{
			if (LTRACE_ACTIVE)
				{
				op_prg_odb_print_major (pid_string, "services up the Ingress port for the SPVP", OPC_NIL);
				}
			
			ams_atm_call_control_spvp_port_conf (atm_connection_handle, atm_connection_handle->ingress_port_name, 
													atm_connection_handle->ingress_vpi, AMSC_DIR_REVERSE);
			}
		else
			{
			if (LTRACE_ACTIVE)
				{
				op_prg_odb_print_major (pid_string, "services up the Egress port for the SPVP", OPC_NIL);
				}
			
			ams_atm_call_control_spvp_port_conf (atm_connection_handle, atm_connection_handle->egress_port_name, 
													atm_connection_handle->egress_vpi, AMSC_DIR_FORWARD);
			}
		}
	else
		{
		if (my_atm_address == atm_connection_handle->calling_party_address)
			{
			if (LTRACE_ACTIVE)
				{
				op_prg_odb_print_major (pid_string, "Setting up the Ingress port for the SPVC", OPC_NIL);
				}
			
			ams_atm_call_control_spvc_port_conf (atm_connection_handle, atm_connection_handle->calling_party_address, 
									atm_connection_handle->called_party_address, atm_connection_handle->ingress_port_name, 
									atm_connection_handle->ingress_vpi, atm_connection_handle->ingress_vci, 
									AMSC_DIR_FORWARD, OPC_FALSE);
			}
		else
			{
			if (LTRACE_ACTIVE)
				{
				op_prg_odb_print_major (pid_string, "Setting up the Egress port for the SPVC", OPC_NIL);
				}
			
			rev_dir_flag = OPC_FALSE;
			ams_atm_call_control_spvc_port_conf (atm_connection_handle, atm_connection_handle->calling_party_address, 
									atm_connection_handle->called_party_address, atm_connection_handle->egress_port_name, 
									atm_connection_handle->egress_vpi, atm_connection_handle->egress_vci, 
									AMSC_DIR_FORWARD, OPC_FALSE);
			}
		}

	/* The SPVx connection is updated with the next output port parameters	*/
	/* if it is specified. This is done to switch the data traffic from the	*/
	/* SPVx to and hard PVx that may be present.							*/
	if ((strcmp (atm_connection_handle->egress_port_name, "Unassigned") != 0) && 
			(my_atm_address == atm_connection_handle->called_party_address))
		{
		/* For the destination of the SPVx, specify the Egress Parameters	*/
		pdesc_ptr = &atm_state_ptr->port_data.port_array [atm_connection_handle->port_value];
		port_num = ams_atm_obtain_int_port_from_port_name (atm_state_ptr, atm_connection_handle->egress_port_name);
		vp_desc_ptr = &pdesc_ptr->vp_data.vp_array [atm_connection_handle->vpi_value];
		if (atm_connection_handle->conn_type == AtmC_Conn_Type_SPVP)
			{
			/* This is a SPVP connection. Only the VPI needs to be updated	*/
			vp_desc_ptr->next_output_port = port_num;
			vp_desc_ptr->next_output_vpi  = atm_connection_handle->egress_vpi;
			vp_desc_ptr->vp_switched = OPC_TRUE;
			}
		else
			{
			/* This is a SPVC connection. Both VPI and VCI are updated		*/
			vc_desc_ptr = vp_desc_ptr->vc_array [atm_connection_handle->vci_value];
			call_desc_ptr = vc_desc_ptr->call_desc_ptr;

			call_desc_ptr->to_dest_port		= port_num;
			call_desc_ptr->to_dest_vpi		= atm_connection_handle->egress_vpi;
			call_desc_ptr->to_dest_vci		= atm_connection_handle->egress_vci;

			vc_desc_ptr->next_output_port 	= port_num;
			vc_desc_ptr->next_output_vpi  	= atm_connection_handle->egress_vpi;
			vc_desc_ptr->next_output_vci  	= atm_connection_handle->egress_vci;
			vc_desc_ptr->forward_flag 	  	= OPC_TRUE;
			}
		}
	else if ((strcmp (atm_connection_handle->ingress_port_name, "Unassigned") != 0) && 
					(my_atm_address == atm_connection_handle->calling_party_address))
		{
		/* For the Source of the SPVx, specify the Ingress Parameters	*/
		pdesc_ptr = &atm_state_ptr->port_data.port_array [atm_connection_handle->port_value];
		port_num = ams_atm_obtain_int_port_from_port_name (atm_state_ptr, atm_connection_handle->ingress_port_name);
		vp_desc_ptr = &pdesc_ptr->vp_data.vp_array [atm_connection_handle->vpi_value];
		if (atm_connection_handle->conn_type == AtmC_Conn_Type_SPVP)
			{
			/* This is a SPVP connection. Only the VPI needs to be updated	*/
			vp_desc_ptr->next_output_port = port_num;
			vp_desc_ptr->next_output_vpi  = atm_connection_handle->ingress_vpi;
			vp_desc_ptr->vp_switched = OPC_TRUE;
			}
		else
			{
			/* This is a SPVC connection. Both VPI and VCI are updated		*/
			vc_desc_ptr = vp_desc_ptr->vc_array [atm_connection_handle->vci_value];
			call_desc_ptr = vc_desc_ptr->call_desc_ptr;

			call_desc_ptr->to_dest_port		= port_num;
			call_desc_ptr->to_dest_vpi		= atm_connection_handle->ingress_vpi;
			call_desc_ptr->to_dest_vci		= atm_connection_handle->ingress_vci;

			vc_desc_ptr->next_output_port 	= port_num;
			vc_desc_ptr->next_output_vpi  	= atm_connection_handle->ingress_vpi;
			vc_desc_ptr->next_output_vci  	= atm_connection_handle->ingress_vci;
			vc_desc_ptr->forward_flag 	  	= OPC_TRUE;
			}
		}

	FOUT;
	}


static void
ams_atm_call_control_spvp_port_conf (AtmT_Connection_Handle atm_conn_hndl, char* port_name, 
										int vpi_value, Boolean rev_dir_flag)
	{
	int					port_num;
	int					vpi_value_allocated;
	AtmT_VP_Desc*		vp_desc_ptr = OPC_NIL;
	AtmT_Port_Desc*		port_desc_ptr = OPC_NIL;
	char*				port_num_str = OPC_NIL;

	/** Setup the port according to the given specifications.				**/
	/** Set rev_dir_flag to OPC_TRUE to establish the ingress parameters	**/
	/** and use OPC_TRUE for the egress parameters.							**/
	/**	The atm connection handle is for an existing connection that		**/
	/** leaves this node on a port other than 'in_port_index'.				**/
	FIN (ams_atm_call_control_spvp_port_conf (<args>));

	/* Translate the port number to the port index value	*/
	port_num = ams_atm_obtain_int_port_from_port_name (atm_state_ptr, port_name);
	
	/* Check that the port is valid */
	if ((port_num > atm_state_ptr->in_stream_map.stream_count) || (port_num < 0))
		{
		FOUT;
		}	

	/* If the port is the same as the the existing connections port, exit. */
	if (port_num == atm_conn_hndl->port_value)
		{
		FOUT;
		}

	/* Get the port description and see the number of VPI currently allocated */
	port_desc_ptr = &atm_state_ptr->port_data.port_array [port_num];

	/* Alloc the VPI only if the VPI value is not yet been used. */
	if (ams_atm_vp_is_free (atm_state_ptr, port_num, vpi_value))
		{
		vpi_value_allocated = ams_atm_vp_alloc (atm_state_ptr, port_num, vpi_value, atm_conn_hndl->qos_class,
			atm_conn_hndl->traffic_contract_ptr, atm_conn_hndl->qos_params_ptr, rev_dir_flag);
		
		/* Increment the call count on this port	*/
		ams_atm_port_call_count_increment (atm_state_ptr, port_num);
		}
	else
		{
		port_num_str = ams_atm_obtain_port_name_from_int_port (atm_state_ptr, port_num);
			
		/* VPI is not free.	*/
		ams_atm_duplicate_vc_log_write (vpi_value, 0, port_num_str, 
						 atm_conn_hndl->traffic_contract_ptr->connection_name,
						atm_conn_hndl->conn_type, atm_conn_hndl->qos_class);
			
		FOUT;
		}
	
	vp_desc_ptr = &port_desc_ptr->vp_data.vp_array [vpi_value];

	/* Setup the PVP (port and VPI values) */
	vp_desc_ptr->vp_switched = OPC_TRUE;
	vp_desc_ptr->next_output_port = atm_conn_hndl->port_value;
	vp_desc_ptr->next_output_vpi = atm_conn_hndl->vpi_value;

	FOUT;
	}


static void
ams_atm_call_control_spvc_port_conf (AtmT_Connection_Handle atm_conn_hndl, int source_atm_address, 
										int dest_atm_address, char* port_name, int vpi_value, 
										int vci_value, Boolean rev_dir_flag, Boolean soft_pvc)
	{
	AtmT_Connection_Handle			atm_connection_handle;
	AtmT_Call_Desc*					call_desc_ptr = OPC_NIL;
	int								port_num;
	int								vpi_value_allocated;
	AtmT_VC_Desc*					vc_desc_ptr = OPC_NIL;
	AtmT_Port_Desc*					port_desc_ptr = OPC_NIL;
	int								other_call_ref;
	Boolean							vp_supported = OPC_FALSE;
	char*							port_num_str = OPC_NIL;

	/** Setup the port according to the given specifications.				**/
	/** Set rev_dir_flag to OPC_TRUE to establish the ingress parameters	**/
	/** and use OPC_TRUE for the egress parameters.							**/
	/**	The atm connection handle is for an existing connection that		**/
	/** leaves this node on a port other than 'in_port_index'.				**/
	FIN (ams_atm_call_control_spvc_port_conf (<args>));

	/* Translate the port number to the port index value	*/
	port_num = ams_atm_obtain_int_port_from_port_name (atm_state_ptr, port_name);
	
	/* Check that the port is valid */
	if ((port_num > atm_state_ptr->in_stream_map.stream_count) || (port_num < 0))
		{
		FOUT;
		}
	
	/* If the port is the same as the the existing connections port, exit. */
	if (port_num == atm_conn_hndl->port_value)
		{
		FOUT;
		}
	
	/* Get the port description and see the number of VPI currently allocated */
	port_desc_ptr = &atm_state_ptr->port_data.port_array [port_num];

	/* Alloc the VPI only if the VPI value is not yet been used. */
	if (ams_atm_vp_is_free (atm_state_ptr, port_num, vpi_value))
		{
		vpi_value_allocated = ams_atm_vp_alloc (atm_state_ptr, port_num, vpi_value, atm_conn_hndl->qos_class,
			atm_conn_hndl->traffic_contract_ptr, atm_conn_hndl->qos_params_ptr, rev_dir_flag);
		}

	/* Now that we do have an allocated VPI, check if the VCI is available */
	if (ams_atm_vp_vc_is_free (atm_state_ptr, port_num, vpi_value, vci_value, &other_call_ref))
		{
		/* Check if the VPI is setup to handle an extra VCI					*/
		vp_supported = ams_atm_vp_supports_traffic (atm_state_ptr, port_num, vpi_value, atm_conn_hndl->traffic_contract_ptr,
			atm_conn_hndl->qos_params_ptr, atm_conn_hndl->qos_class, rev_dir_flag);
	
		if (vp_supported)
			{
			/* Allocate the VPI/VCI for this call. (outgoing)	*/
			vc_desc_ptr = ams_atm_vp_vc_alloc (atm_state_ptr, port_num, vpi_value, vci_value, atm_conn_hndl->qos_class,
				atm_conn_hndl->traffic_contract_ptr, atm_conn_hndl->qos_params_ptr, rev_dir_flag);
			}
		}
		
	/* At this point we should have a valid vc_desciption is everything has gone 	*/
	/* all right. But if the vc_description is NULL then there would have been a	*/
	/* duplicate VPI or VCI request													*/
	 if (vc_desc_ptr == OPC_NIL)
		{
		 port_num_str = ams_atm_obtain_port_name_from_int_port (atm_state_ptr, port_num);
			
		 /* Unable to allocate VC on port	*/
		 ams_atm_duplicate_vc_log_write (vpi_value, vci_value, port_num_str, 
							atm_conn_hndl->traffic_contract_ptr->connection_name, 
							atm_conn_hndl->conn_type, atm_conn_hndl->qos_class);
		FOUT;		
		}

	/* Increment the number of calls on this port	*/
	ams_atm_port_call_count_increment (atm_state_ptr, port_num);
		
	/* Create a connection handle for this connection			*/
	atm_connection_handle = ams_atm_conn_handle_create (nbr_data_ptr);

	/* A call description and connection handle is needed to setup the PVXs. */
	call_desc_ptr = ams_atm_call_add (atm_state_ptr->call_mapping, AMSC_ATM_CALL_REF_NONE);

	call_desc_ptr->status 					= AMSC_ATM_CALL_STATUS_ACTIVE;
	call_desc_ptr->qos_parms_ptr 			= atm_conn_hndl->qos_params_ptr;
	call_desc_ptr->traf_contract_ptr		= atm_conn_hndl->traffic_contract_ptr;
	call_desc_ptr->qos_desc.the_class		= atm_conn_hndl->qos_class;
	
	if (rev_dir_flag == AMSC_DIR_FORWARD)
		{
		/* Configure the ports in the forward direction	*/
		call_desc_ptr->to_dest_port			= atm_conn_hndl->port_value;
		call_desc_ptr->to_dest_vpi			= atm_conn_hndl->vpi_value;
		call_desc_ptr->to_dest_vci			= atm_conn_hndl->vci_value;
		call_desc_ptr->to_src_port			= port_num;
		call_desc_ptr->to_src_vpi			= vpi_value;
		call_desc_ptr->to_src_vci			= vci_value;
		vc_desc_ptr->next_output_port 		= atm_conn_hndl->port_value;
		vc_desc_ptr->next_output_vpi  		= atm_conn_hndl->vpi_value;
		vc_desc_ptr->next_output_vci  		= atm_conn_hndl->vci_value;
		vc_desc_ptr->forward_flag 	  		= OPC_TRUE;
		atm_connection_handle->port_value	= port_num;
		atm_connection_handle->vpi_value	= vpi_value;
		atm_connection_handle->vci_value	= vci_value;
		}
	else
		{
		/* Configure the ports in the reverse direction	*/
		call_desc_ptr->to_dest_port			= port_num;
		call_desc_ptr->to_dest_vpi			= vpi_value;
		call_desc_ptr->to_dest_vci			= vci_value;
		call_desc_ptr->to_src_port			= atm_conn_hndl->port_value;
		call_desc_ptr->to_src_vpi			= atm_conn_hndl->vpi_value;
		call_desc_ptr->to_src_vci			= atm_conn_hndl->vci_value;
		vc_desc_ptr->next_output_port 		= port_num;
		vc_desc_ptr->next_output_vpi  		= vpi_value;
		vc_desc_ptr->next_output_vci  		= vci_value;
		vc_desc_ptr->forward_flag 	  		= OPC_TRUE;
		atm_connection_handle->port_value	= atm_conn_hndl->port_value;
		atm_connection_handle->vpi_value	= atm_conn_hndl->vpi_value;
		atm_connection_handle->vci_value	= atm_conn_hndl->vci_value;
		}
	
	call_desc_ptr->calling_party_address	= source_atm_address;
	call_desc_ptr->dest_atm_addr			= dest_atm_address;

	/* Set the connection type based on whether the connection	*/
	/* is a soft PVC or a hard PVC.								*/
	if (soft_pvc)
		{
		call_desc_ptr->conn_type 						= AtmC_Conn_Type_SPVC;
		atm_connection_handle->conn_type 				= AtmC_Conn_Type_SPVC;
		}
	else
		{
		call_desc_ptr->conn_type 						= AtmC_Conn_Type_PVC;
		atm_connection_handle->conn_type 				= AtmC_Conn_Type_PVC;
		}
	
	atm_connection_handle->aal_type  				= atm_conn_hndl->aal_type;
	atm_connection_handle->qos_params_ptr 			= atm_conn_hndl->qos_params_ptr;
	atm_connection_handle->traffic_contract_ptr 	= atm_conn_hndl->traffic_contract_ptr;
	atm_connection_handle->conn_stat_handles_ptr 	= OPC_NIL;
	atm_connection_handle->called_party_address		= atm_conn_hndl->called_party_address;
	atm_connection_handle->calling_party_address	= atm_conn_hndl->calling_party_address;
	atm_connection_handle->qos_class 				= atm_conn_hndl->qos_class;
	atm_connection_handle->conn_status 				= AtmC_Conn_Status_Established;
	
	/* No need to retain the objid of the VC for the connection     */
	/* on intermediary nodes. The reason we retain the objid is     */
	/* for mapping traffic defined on a VC to that VC. However,     */
	/* this mapping is done on the source node, not on intermediary */
	/* nodes.														*/
	if (atm_connection_handle->traffic_contract_ptr != OPC_NIL)
		{
		atm_connection_handle->traffic_contract_ptr->vc_objid = OPC_OBJID_INVALID;
		}

	/* Set the vc handle for the call description. */
	call_desc_ptr->vc_handle_ptr  = op_ici_create ("ams_atm_handle");
	if (call_desc_ptr->vc_handle_ptr == OPC_NIL ||
		op_ici_attr_set (call_desc_ptr->vc_handle_ptr, "call desc pointer", call_desc_ptr) == OPC_COMPCODE_FAILURE)
		{
		ams_call_control_error ("Unable to create or initialize AAL handle ICI.", OPC_NIL, OPC_NIL);
		}

	/* Set the VC handle in the connection handle.				*/
	ams_atm_conn_param_set (atm_connection_handle, AMSC_CONN_PARAM_VC_HANDLE_ICIPTR, call_desc_ptr->vc_handle_ptr);

	/* Bind the connection handle and call description to the VC Desc. */
	vc_desc_ptr->connection_handle = atm_connection_handle;
	vc_desc_ptr->call_desc_ptr	   = call_desc_ptr;
	
	/* If this is an ABR PVC, initialize the ABR parameters	*/
	if (atm_conn_hndl->qos_class == AMSC_QOS_CLASS_ABR)
		ams_tm_initialize_abr_parameters (vc_desc_ptr);

	FOUT;
	}

			
static void
ams_call_control_error (const char* msg0, const char* msg1, const char* msg2)
	{
	/** Print an error message and exit the simulation. **/
	FIN (ams_atm_call_control_error (msg0, msg1, msg2));

	op_sim_end ("Error in ATM Call Control process (ams_atm_call_control):",
		msg0, msg1, msg2);

	FOUT;
	}

static void ams_cc_spvx_conf_spawn(void)
	{
	static Boolean 		vc_parsing_pending = OPC_TRUE; 
	List 				proc_record_handle_list; 
	int  				total_conn_num; 
	Prohandle			ams_spvx_conf_prohandle;
	int*				dummy_ptr; 
	
	/* This function spawns the child process ams_atm_spvx_conf     */
	/* in case the node ATM_SPVX_Conf is missing from the network   */
	/* and if preliminary test indicate that ATM VC demands are     */
	/* present in the network. The ams_atm_spvx_conf process model  */
	/* is reponsible for parsing these VC demands as well as waking */
	/* up the corresponding source modules for VC setup.            */
	FIN (ams_cc_spvx_conf_spawn()); 

	if (vc_parsing_pending == OPC_TRUE)
		{
		/* Look for evidence of ATM VCs being present in the network */
		total_conn_num = op_topo_object_count (OPC_OBJTYPE_DEMAND_CONN); 
		
		if (total_conn_num == 0)
			{
			/* No connection demands => no ATM VC demands => */
			/* => no parsing is necessary.                   */
			vc_parsing_pending = OPC_FALSE; 
			}
		else
			{
			/* Some ATM VC demands may be present. */
			/* Check if the ATM SPVX Config node   */
			/* is present to start parsing them.   */
			op_prg_list_init (&proc_record_handle_list); 
			
			/* An ATM SPVX Config node signals its  */
			/* presence via the process registry.   */
			oms_pr_process_discover (OPC_OBJID_INVALID, &proc_record_handle_list,
				"process name", OMSC_PR_STRING, "oms_atm_spvx_conf", 
				OPC_NIL); 
			
			if (op_prg_list_size (&proc_record_handle_list) > 0)
				{
				/* If there is at least one ATM SPVX Config node, */
				/* allow it to do the parsing, by setting a flag  */
				/* to disable this function from ever parsing.    */
				vc_parsing_pending = OPC_FALSE;
				}
			else 
				{
				/* Block this procedure from being unnecessarily repeated */
				vc_parsing_pending = OPC_FALSE; 
				
				/* Create the process resonsible for parsing the ATM VCs  */
				/* and waking up the corresponding source modules.        */
				ams_spvx_conf_prohandle = op_pro_create ("atm_spvx_conf", OPC_NIL); 
				
				if (! op_pro_valid (ams_spvx_conf_prohandle))
					{
					op_sim_end ("Error in an ATM Call Control module (ams_atm_call_control): ", 
						"Unable to create child atm_spvx_conf process.", OPC_NIL, OPC_NIL); 
					}
				
				
				/* Create dummy argmem argument for op_pro_invoke - we will */
				/* use this argument to decide whether the atm_spvx_conf    */
				/* child process is invoked from this process or from the   */
				/* root process of the ATM SPVX Config node. In the latter  */
				/* case, we need to parse more than ATM VC demands.         */
				dummy_ptr = (int *) op_prg_mem_alloc (sizeof (int)); 
				
				/* Invoke the process responsible for parsing the ATM VCs */
				/* and waking up the corresponding source modules.        */
				op_pro_invoke (ams_spvx_conf_prohandle, dummy_ptr); 
				}
			
			/* Clean up the contents of the list of discovered processes */
			while (op_prg_list_size (&proc_record_handle_list) > 0)
				{
				op_prg_list_remove (&proc_record_handle_list, OPC_LISTPOS_HEAD); 
				}
			}	
		}
	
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
	void ams_atm_call_control (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_ams_atm_call_control_init (int * init_block_ptr);
	void _op_ams_atm_call_control_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_ams_atm_call_control_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_ams_atm_call_control_alloc (VosT_Obtype, int);
	void _op_ams_atm_call_control_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
ams_atm_call_control (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (ams_atm_call_control ());

		{
		/* Temporary Variables */
		char				msg_str [128];
		Evhandle			evh; /* For stored event	*/
		AmsT_Event_Info*	event_ptr = OPC_NIL;
		
		AtmT_Conn_Status 	conn_status 	= AtmC_Conn_Status_Unset;
		double				start_time	= 0;
		double				deletion_time;
		double				sim_duration;
		double				current_time;
		Ici*				intrpt_iciptr 	= OPC_NIL;
		int					intrpt_code 	= OPC_INT_UNDEF;
		int					intrpt_type 	= OPC_INT_UNDEF;
		int					intrpt_source	= OPC_OBJID_INVALID;
		int					intrpt_strm		= OPC_INT_UNDEF;
		int					primitive		= OPC_INT_UNDEF;
		int					outstrm			= OPC_INT_UNDEF;
		Packet*				pkptr			= OPC_NIL;
		AtmT_Connection_Handle	atm_connection_handle	= AMSC_CONN_HANDLE_NIL;
		int					sscop_status	= AMSC_AAL_SSCOP_DISABLED;
		int					sap_number		= OPC_INT_UNDEF;
		Objid				appl_objid		= OPC_INT_UNDEF;
		int					source_atm_addr = OPC_INT_UNDEF;
		int					calls_attempted_global_count = 0;
		int					calls_rejected_global_count = 0;
		
		/* Connection information for each connection */
		/* that is serviced by this call control layer*/
		int					cc_to_apl_strm_id = OPC_INT_UNDEF;
		
		/* For PVC/PVP setup	*/
		int						list_index;
		Boolean					is_pvc_config;		
		AmsT_PVX_Desc*			pvx_element_ptr = OPC_NIL;
		AmsT_Traf_Characteristic_Desc*	in_char_desc_ptr = OPC_NIL;
		AmsT_Traf_Characteristic_Desc*	out_char_desc_ptr = OPC_NIL;
		AmsT_Traf_Characteristic_Desc*	tmp_char_desc_ptr = OPC_NIL;
		char							str1[256];
				
				
		/* For interfacing to ams_basetraf process */
		Packet*				bgutil_pkptr;
				
		/* For tracing	*/
		char	trace_str1 [512];
		char	trace_str2 [512];
		char	trace_str3 [512];
		char	dest_hname [256];
		char 	cc_mod_name  [OMSC_HNAME_MAX_LEN];
		char 	apl_mod_name [OMSC_HNAME_MAX_LEN];
		Objid	dest_objid;
		
		/* PVX Configuration variables */
		int							num_pvx, i;
		int							in_port_num, out_port_num;
		int							pvx_type;
		int							vpi_value_allocated;
		int							incmg_vpi;
		int							incmg_vci;
		int							outg_vpi;
		int							outg_vci;
		int							ici_type;
		Boolean						rev_dir_flag;
		AmsT_Hard_PVX_Desc*			hard_pvx_ptr = OPC_NIL;
		AtmT_Port_Desc*				port_desc_ptr = OPC_NIL;
		AtmT_VP_Desc*				vp_desc_ptr = OPC_NIL;
		AtmT_VC_Desc*				vc_desc_ptr = OPC_NIL;
		AtmT_Call_Desc*				call_desc_ptr = OPC_NIL;
		AmsT_Traf_Contract*			traf_cont_ptr = OPC_NIL;
		List*						hard_pvx_lptr = OPC_NIL;
		Boolean						vp_supported = OPC_FALSE;
		char*						port_num_str = OPC_NIL;
		OmsT_Source_Type			source_type = OmsC_Source_Undefined; 
		
		/* End of Temporary Variables */


		FSM_ENTER ("ams_atm_call_control")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (idle) enter executives **/
			FSM_STATE_ENTER_UNFORCED (0, "idle", state0_enter_exec, "ams_atm_call_control [idle enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (1,"ams_atm_call_control")


			/** state (idle) exit executives **/
			FSM_STATE_EXIT_UNFORCED (0, "idle", "ams_atm_call_control [idle exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_control [idle exit execs]", state0_exit_exec)
				{
				if (stored_event_pending == OPC_FALSE)
					{
					/* This is not a stored event			*/
				
					/* Get interrupt related information	*/
					intrpt_code 	= op_intrpt_code ();
					intrpt_type 	= op_intrpt_type ();
					intrpt_iciptr 	= op_intrpt_ici ();
					if (intrpt_type == OPC_INTRPT_STRM)
						{
						intrpt_strm		= op_intrpt_strm ();
						}
				
					/* All interrupts (other than the neighbor		*/
					/* notification and PVX configuration) sent to 	*/
					/* the call control must have a primitive field */
					/* set in it.  The interrupts for the call 		*/
					/* control can be originated by a client, the 	*/
					/* AAL or the signaling entity.					*/
					if ((!PVC_CONFIG) && (!PVP_CONFIG) && (!HARDCODED_PVX_CONFIG))
						{
						if (intrpt_iciptr == OPC_NIL 				||
							op_ici_attr_get (intrpt_iciptr, "primitive", &primitive) == OPC_COMPCODE_FAILURE ||
							op_ici_attr_get (intrpt_iciptr, "atm conn handle", &atm_connection_handle) == OPC_COMPCODE_FAILURE)
							{
							ams_call_control_error ("Unable to get required information from interrupt ICI",
								OPC_NIL, OPC_NIL);
							}
						}
					}
				else
					{
					if (op_intrpt_type () == OPC_INTRPT_SELF &&
						op_intrpt_code () == AMSC_ATM_STORED_EVENT)
					 	{
						/* This is a stored event and must be 	*/
						/* handled now							*/
						/* Obtain the event from the stored event list.		*/
						event_ptr = (AmsT_Event_Info*) op_prg_list_remove (stored_event_lptr, OPC_LISTPOS_HEAD);
						
						/* Extract the event information. */
						intrpt_type 	= event_ptr->intrpt_type;
						intrpt_source 	= event_ptr->intrpt_source;
						intrpt_strm 	= event_ptr->intrpt_strm;
						intrpt_code 	= event_ptr->intrpt_code;	
						intrpt_iciptr 	= event_ptr->intrpt_ici;
					
						/* Get the associated primitive		*/
						if (intrpt_iciptr == OPC_NIL 				||
						op_ici_attr_get (intrpt_iciptr, "primitive", &primitive) == OPC_COMPCODE_FAILURE ||
						op_ici_attr_get (intrpt_iciptr, "atm conn handle", &atm_connection_handle) == OPC_COMPCODE_FAILURE)
							{
							ams_call_control_error ("Unable to get required information from interrupt ICI",
													OPC_NIL, OPC_NIL);
							}
					
						/* Deallocate the event data structure. */
						op_prg_mem_free (event_ptr);
				
						/* If there are more pending stored events, schedule	*/
						/* a self interrupt to signal the next event.			*/
						if (op_prg_list_size (stored_event_lptr) > 0)
							{
							/* Schedule the next stored event interrupt. */
							op_intrpt_schedule_self (op_sim_time (), AMSC_ATM_STORED_EVENT);
							}
						else
							{
							/* There are no more stored events. */
							stored_event_pending = OPC_FALSE;
							}
						}
					else
						{
						/* This is a new interrupt but we are 	*/
						/* not yet done processing all stored   */
						/* events. So, store this event.		*/
						ams_event_store (stored_event_lptr);
				
						/* Issue debug statement if required.				*/
						if (LTRACE_ACTIVE)
							{
				            op_prg_odb_print_major (pid_string, 
								"Storing event for later execution.", OPC_NIL);
							}
						}
				
					/* Both possible cases with stored_event 	*/
					/* being TRUE has been handled.				*/
					}
				}
				FSM_PROFILE_SECTION_OUT (state0_exit_exec)


			/** state (idle) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_atm_call_control [idle trans conditions]", state0_trans_conds)
			FSM_INIT_COND (DATA)
			FSM_TEST_COND (Est_Req)
			FSM_TEST_COND (Est_Ind)
			FSM_TEST_COND (Est_Con)
			FSM_TEST_COND (Rel_Con)
			FSM_TEST_COND (Rel_Ind)
			FSM_TEST_COND (Rel_Req)
			FSM_TEST_COND (PVX_CONFIG)
			FSM_TEST_COND (HARDCODED_PVX_CONFIG)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("idle")
			FSM_PROFILE_SECTION_OUT (state0_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 5, state5_enter_exec, ;, "DATA", "", "idle", "data", "tr_49", "ams_atm_call_control [idle -> data : DATA / ]")
				FSM_CASE_TRANSIT (1, 1, state1_enter_exec, ;, "Est_Req", "", "idle", "Est_Req", "tr_68", "ams_atm_call_control [idle -> Est_Req : Est_Req / ]")
				FSM_CASE_TRANSIT (2, 2, state2_enter_exec, ;, "Est_Ind", "", "idle", "Est_Ind", "tr_69", "ams_atm_call_control [idle -> Est_Ind : Est_Ind / ]")
				FSM_CASE_TRANSIT (3, 8, state8_enter_exec, ;, "Est_Con", "", "idle", "Est_Con", "tr_70", "ams_atm_call_control [idle -> Est_Con : Est_Con / ]")
				FSM_CASE_TRANSIT (4, 9, state9_enter_exec, ;, "Rel_Con", "", "idle", "Rel_Con", "tr_72", "ams_atm_call_control [idle -> Rel_Con : Rel_Con / ]")
				FSM_CASE_TRANSIT (5, 3, state3_enter_exec, ;, "Rel_Ind", "", "idle", "Rel_Ind", "tr_73", "ams_atm_call_control [idle -> Rel_Ind : Rel_Ind / ]")
				FSM_CASE_TRANSIT (6, 4, state4_enter_exec, ;, "Rel_Req", "", "idle", "Rel_Req", "tr_74", "ams_atm_call_control [idle -> Rel_Req : Rel_Req / ]")
				FSM_CASE_TRANSIT (7, 11, state11_enter_exec, ;, "PVX_CONFIG", "", "idle", "PVX_CONFIG", "tr_93", "ams_atm_call_control [idle -> PVX_CONFIG : PVX_CONFIG / ]")
				FSM_CASE_TRANSIT (8, 12, state12_enter_exec, ;, "HARDCODED_PVX_CONFIG", "", "idle", "Hard_PVX_CONF", "tr_95", "ams_atm_call_control [idle -> Hard_PVX_CONF : HARDCODED_PVX_CONFIG / ]")
				FSM_CASE_TRANSIT (9, 0, state0_enter_exec, ;, "default", "", "idle", "idle", "tr_85", "ams_atm_call_control [idle -> idle : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (Est_Req) enter executives **/
			FSM_STATE_ENTER_FORCED (1, "Est_Req", state1_enter_exec, "ams_atm_call_control [Est_Req enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_control [Est_Req enter execs]", state1_enter_exec)
				{
				/** Received a setup request from the Application layer	**/
				/** There are two things that needs to be done.			**/
				/** 1. The request has to be forwarded to the signaling	**/
				/**    entity.											**/
				/** 2. AAL has to be informed that a new connection is 	**/
				/**	   coming up and it can get intialized.				**/ 
				
				/* First check if the connection handle is valid		*/
				if (atm_connection_handle == AMSC_CONN_HANDLE_NIL)
					{
					ams_call_control_error ("Invalid call handle with SETUP request",
											OPC_NIL, OPC_NIL);
					}
				
				/* Process the incoming request							*/
				ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_CONN_STATUS, &conn_status);
				
				/* A setup request might require setting up a VC via	*/
				/* signaling or it might be for using a well known 		*/
				/* connection. If a VC has to be setup forward the 		*/
				/* setup request to the Signaling layer. If the higher	*/
				/* layer is going to use a well known VPI/VCI send an	*/
				/* indication to the AAL layer to spawn a connection.	*/
				if (conn_status == AtmC_Conn_Status_Call_Proc)
					{
					/* Send the SETUP request to the signaling module	*/
					ams_cc_signal_to_sigmod (intrpt_iciptr, AMSC_SETUP_Req);
				
					/* Update the calls attempted count 				*/
					ams_atm_total_calls_attempted_increment ();
					calls_attempted_local_count++;
					}
				else
					{
					/* The Port/VPI/VCI combination should be mapped to	*/
					/* a connection handle when the data comes into this*/
					/* node. The connection handle will be stored as a 	*/
					/* member of the vc_description data after a VPI &	*/
					/* VCI have been allocated.							*/
					ams_call_control_conn_handle_bind (atm_connection_handle);	
					if (atm_connection_handle->conn_type != AtmC_Conn_Type_SPVP)
						{
						ams_cc_signal_to_aal (intrpt_iciptr, AMSC_AA_CPCS_CREATE_Req);
						}
				
					/* Find if SSCOP is required for this connection. 	*/
					/* If it is, then the connection is not fully setup	*/
					/* until the AAL connection is made.				*/
					ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_SSCOP_STATUS, 
											&sscop_status);
					if (sscop_status == AMSC_AAL_SSCOP_ENABLED)
						{
						if (atm_connection_handle->conn_type != AtmC_Conn_Type_SPVP)
							{
							ams_cc_signal_to_aal (intrpt_iciptr, AMSC_AA_ESTAB_Req);
							}
						}
					}
				
				/* Destroy the interrupt ICI							*/
				op_ici_destroy (intrpt_iciptr);
				}
				FSM_PROFILE_SECTION_OUT (state1_enter_exec)

			/** state (Est_Req) exit executives **/
			FSM_STATE_EXIT_FORCED (1, "Est_Req", "ams_atm_call_control [Est_Req exit execs]")


			/** state (Est_Req) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "Est_Req", "idle", "tr_76", "ams_atm_call_control [Est_Req -> idle : default / ]")
				/*---------------------------------------------------------*/



			/** state (Est_Ind) enter executives **/
			FSM_STATE_ENTER_FORCED (2, "Est_Ind", state2_enter_exec, "ams_atm_call_control [Est_Ind enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_control [Est_Ind enter execs]", state2_enter_exec)
				{
				/** 1. Find if the dest sap actually exists 			**/	
				/** 2. Associate the connection handle to the vc handle **/	
				/** 3. Send a request to the AAL layer to create an AAL	**/
				/**		connection process with the specified AAL type	**/
				/** 4. Convey the Estab Indication to the application	**/
				
				/* 1. Obtain the destination SAP number and attempt to	*/
				/* the locate the destination module					*/
				
				if (primitive == AMSC_SETUP_Ind)
					{
					ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_CALLED_PARTY_SAP, &sap_number);
					appl_objid = ams_call_control_apl_objid_obtain (sap_number);
				
					if ((appl_objid == OPC_OBJID_INVALID) && (LTRACE_ACTIVE))
						{
						/* When a PVX is being set up between switches, there will be no higher	*/
						/* level module.  Thus, warn if debugging, but otherwise continue, 		*/
						/* except for functionality that requires a higher layer application	*/
						/* module.																*/
						op_prg_odb_print_major (pid_string, "Unable to locate destination based on SAP", OPC_NIL); 
						}
								
					ams_call_control_conn_handle_bind (atm_connection_handle);
						
					if ((appl_objid != OPC_OBJID_INVALID) &&
						(atm_connection_handle->conn_type == AtmC_Conn_Type_SVC))
						{
						ams_cc_signal_to_apl (appl_objid, intrpt_iciptr, AMSC_SETUP_Ind);
						}
					if (atm_connection_handle->conn_type != AtmC_Conn_Type_SPVP)
						{
						ams_cc_signal_to_aal (intrpt_iciptr, AMSC_AA_CPCS_CREATE_Req);
						}
					if ((appl_objid != OPC_OBJID_INVALID) &&
						(atm_connection_handle->conn_type != AtmC_Conn_Type_SVC))
						{
						atm_connection_handle->apl_mod_id = appl_objid;
						cc_to_apl_strm_id = op_topo_connect (atm_connection_handle->call_control_mod_id, 
							atm_connection_handle->apl_mod_id, OPC_OBJTYPE_STRM, 0);
						op_ima_obj_attr_get (cc_to_apl_strm_id, "src stream", 
							&(atm_connection_handle->from_cc_to_apl_stream_index));
						}
						
					ams_cc_signal_to_sigmod (intrpt_iciptr, AMSC_SETUP_Res);
					
					/* Set the connection status to be established	*/
					ams_atm_conn_param_set (atm_connection_handle, AMSC_CONN_PARAM_CONN_STATUS,
						AtmC_Conn_Status_Established);
					
					if (atm_connection_handle->conn_type != AtmC_Conn_Type_SVC)
						{
						/* SPVXs must also have the outgoing port setup established.	*/
						ams_atm_call_control_spvx_port_conf (atm_connection_handle);
						
						/* Add connection handle SPVX connection handle list */
						op_prg_list_insert (pvx_conn_handle_lptr, atm_connection_handle, OPC_LISTPOS_TAIL);	
						}	
					}
				else
					{
					/* This is an establish Indication from the AAL */
					/* The application right now do not care about	*/
					/* these indications. Igonre					*/
					}
				
				/* Destroy the ICI used for the communications	*/	
				op_ici_destroy (intrpt_iciptr);
					
				}
				FSM_PROFILE_SECTION_OUT (state2_enter_exec)

			/** state (Est_Ind) exit executives **/
			FSM_STATE_EXIT_FORCED (2, "Est_Ind", "ams_atm_call_control [Est_Ind exit execs]")


			/** state (Est_Ind) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "Est_Ind", "idle", "tr_77", "ams_atm_call_control [Est_Ind -> idle : default / ]")
				/*---------------------------------------------------------*/



			/** state (Rel_Ind) enter executives **/
			FSM_STATE_ENTER_FORCED (3, "Rel_Ind", state3_enter_exec, "ams_atm_call_control [Rel_Ind enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_control [Rel_Ind enter execs]", state3_enter_exec)
				{
				/** Expected signals: 	1. AMSC_AA_RELEASE_Ind	**/
				/** 					2. AMSC_RELEASE_Ind 	**/
				
				/* Get the application module which initiated the call	*/
				ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_INFO_APL_OBJID, &appl_objid);
				ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_CALLING_PARTY_ADDR, &source_atm_addr);
				
				if (primitive == AMSC_RELEASE_Ind)
					{
					/* Get the connection status							*/
					ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_CONN_STATUS,
											&conn_status);
				
					/* Make a request to release the CPCS process only if 	*/
					/* the connection was previously established			*/
					if (conn_status == AtmC_Conn_Status_Established)
						{
						/* This is a normal release, i.e., release after the*/
						/* call is completed.								*/
						if (atm_connection_handle->conn_type != AtmC_Conn_Type_SPVP)
							{
							ams_cc_signal_to_aal (intrpt_iciptr, AMSC_AA_CPCS_DESTROY_Req);
							}
						
						/* Remove item from SPVX connection handle list	*/
						if (atm_connection_handle->conn_type != AtmC_Conn_Type_SVC)
							{
							ams_cc_spvx_conn_handle_remove (atm_connection_handle);
							}		
						}
					else
						{
						/* We have a call admission failure.	*/
						/* Update the call block ratio stats	*/
						calls_rejected_local_count++;
						ams_atm_total_calls_rejected_increment ();
					
						calls_attempted_global_count = ams_atm_total_calls_attempted_get ();
						calls_rejected_global_count = ams_atm_total_calls_rejected_get ();
						
						/* Write out the statistics	*/
						op_stat_write (call_block_ratio_lhandle, 
									(((double) calls_rejected_local_count)/((double) calls_attempted_local_count))*100);
						op_stat_write (call_block_ratio_ghandle, 
									(((double) calls_rejected_global_count)/((double)calls_attempted_global_count))*100);
						
						if ((export_unrouted_connections == OPC_TRUE) && (atm_connection_handle->conn_type != AtmC_Conn_Type_SVC))
							{
							/* Export the Unrouted connections	*/
							ams_atm_unrouted_conn_info_print (atm_connection_handle);
							}
						}
					}
				
				/* Inform respective application modules that the 	*/
				/* connection has been released, except when call	*/
				/* control is the initiating process.				*/
				if (ams_atm_conn_client_register_status_check (atm_connection_handle) == OPC_TRUE)
					{
					if (appl_objid != my_id)
						{
						/* Send an interrupt to application layer */
						ams_cc_signal_to_apl (appl_objid, intrpt_iciptr, primitive);
						}
					else
						{
						/* Invoke the BASETRAF process to inform about	*/
						/* release for connection teardown. Invoke the	*/
						/* basetraf with NON-NIL argument memory to		*/
						/* indicate CONNECTION TEARDOWN.				*/
						op_pro_invoke (ams_basetraf_prohandle, atm_connection_handle);
						}
					}
				
				/* destroy the ICI used	*/
				op_ici_destroy (intrpt_iciptr);
				
				/* If it is sequential mode and the atm 	*/
				/* address is source address, we can process*/
				/* new call									*/
				if ((atm_state_ptr->atm_address == source_atm_addr) && (spvx_setup_mode == 1))
					{
					/* Set the flag to 1	*/
					ready_to_process_new_call = 1;
				
					/* Call the ams_call_control_setup with	*/
					/* a null pointer						*/
					if (op_prg_list_size (list_of_call_to_process) > 0)
						ams_call_control_setup (OPC_NIL);
					}
				}
				FSM_PROFILE_SECTION_OUT (state3_enter_exec)

			/** state (Rel_Ind) exit executives **/
			FSM_STATE_EXIT_FORCED (3, "Rel_Ind", "ams_atm_call_control [Rel_Ind exit execs]")


			/** state (Rel_Ind) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "Rel_Ind", "idle", "tr_82", "ams_atm_call_control [Rel_Ind -> idle : default / ]")
				/*---------------------------------------------------------*/



			/** state (Rel_Req) enter executives **/
			FSM_STATE_ENTER_FORCED (4, "Rel_Req", state4_enter_exec, "ams_atm_call_control [Rel_Req enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_control [Rel_Req enter execs]", state4_enter_exec)
				{
				/** We have received a request for a connection teardown.	*/
				/** Forward request to the signaling module					*/
				if (atm_connection_handle == AMSC_CONN_HANDLE_NIL)
					{
					ams_call_control_error ("Invalid call handle with SETUP request",
											OPC_NIL, OPC_NIL);
					}
				
				/* Set the status of this connection to be released so that	*/
				/* no applications use this connection while it is waiting	*/
				/* for RELEASE_CONFIRMATION.								*/
				ams_atm_conn_param_set (atm_connection_handle, AMSC_CONN_PARAM_CONN_STATUS,
					AtmC_Conn_Status_Release);
							
				/* Check if this connection is using SSCOP 				*/
				ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_SSCOP_STATUS,
										&sscop_status);
				
				if (sscop_status == AMSC_AAL_SSCOP_ENABLED)
					{
					if (atm_connection_handle->conn_type != AtmC_Conn_Type_SPVP)
						{
						/* First pass the request to AAL Layer				*/
						ams_cc_signal_to_aal (intrpt_iciptr, AMSC_AA_RELEASE_Req);
						}
					}
				else
					{
					ams_cc_signal_to_sigmod (intrpt_iciptr, AMSC_RELEASE_Req);
					}
				
				/* All communication from Call Control are forced 		*/
				/* interrupts. The incoming ICIs are destroyed after 	*/
				/* all synchronization and co-ordination are done.		*/ 
				op_ici_destroy (intrpt_iciptr);
				
				}
				FSM_PROFILE_SECTION_OUT (state4_enter_exec)

			/** state (Rel_Req) exit executives **/
			FSM_STATE_EXIT_FORCED (4, "Rel_Req", "ams_atm_call_control [Rel_Req exit execs]")


			/** state (Rel_Req) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "Rel_Req", "idle", "tr_83", "ams_atm_call_control [Rel_Req -> idle : default / ]")
				/*---------------------------------------------------------*/



			/** state (data) enter executives **/
			FSM_STATE_ENTER_FORCED (5, "data", state5_enter_exec, "ams_atm_call_control [data enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_control [data enter execs]", state5_enter_exec)
				{
				/* State Description: Handles all incoming (lower layer to APL) and		*/
				/* outgoing (APL to lower layers). The data is forwarded appropriately	*/
				/* either to the AAL or the APL.										*/
				
				/* Get the packet from the appropriate location.	*/
				if (BASETRAF_SND)
					{
					/* Packet is from ams_basetraf process model, so get packet from 	*/
					/* parent-to-child memory.											*/
					pkptr = ams_basetraf_ptc_mem_ptr->tracer_pkptr;
					
					if (BASETRAF_TRACE_ACTIVE)
						{
						op_prg_odb_print_major (pid_string, "Received tracer packet from ams_basetraf.", OPC_NIL);
						}
					}
				else
					{
					/* Packet if from an input stream.	*/
					pkptr = op_pk_get (intrpt_strm);
					}
								
				/* Find if the packet is from AAL, or from APL or ams_basetraf			*/
				if (intrpt_strm == from_aal_stream_index)
					{
				    Boolean  is_tracer_packet = OPC_FALSE;
					Boolean  is_demand_packet = OPC_FALSE;
					
					/* Packet is from AAL.  It could be destined for application layer	*/
					/* or ams_basetraf.													*/
						
					/* Check here if the packet to be forwarded to the higher layer contains  */
					/* a backgroung traffic tracer/demand packet sent from ams_basetraf.	  */
					if (op_pk_encap_flag_is_set (pkptr, OMSC_BGUTIL_ENCAP_FLAG_INDEX))
						is_tracer_packet = OPC_TRUE;
					if (op_pk_encap_flag_is_set (pkptr, OMSC_DEMAND_ENCAP_FLAG_INDEX))
						is_demand_packet = OPC_TRUE;
					   
					if (is_tracer_packet || is_demand_packet)
						{
						/* This is a tracer/demand packet. If it is destined for ATM, it will be   */
						/* sent to the ATM child process responsible for bgutil (ams_basetraf). If */ 
						/* it is destined for IP, it will be sent above the ATM on the layer stack.*/
						if (is_tracer_packet)
							op_pk_encap_pk_access (pkptr, "bgutil_tracer", &bgutil_pkptr);
				        else    
						    op_pk_encap_pk_access (pkptr, "demand_info", &bgutil_pkptr);
						
						if (bgutil_pkptr != OPC_NIL)
							{
							op_pk_nfd_get (bgutil_pkptr, "src_type", &source_type); 
							if (source_type == OmsC_Source_ATM)
								{
								if (BASETRAF_TRACE_ACTIVE)
									{
									op_prg_odb_print_major (pid_string, "Received tracer packet from AAL.", OPC_NIL);
									}
						        
								/* This is a tracer packet destined for here, so forwarding it	*/
								/* to the ams_basetraf process for statistic recording, etc.    */ 
								ams_basetraf_ptc_mem_ptr->tracer_pkptr = bgutil_pkptr;
								op_pro_invoke (ams_basetraf_prohandle, OPC_NIL);
				
								/* Destroy the packet. */
								op_pk_destroy (pkptr); 
								}
							else if ((source_type == OmsC_Source_IP) || (source_type == OmsC_Source_MPLS))
								{
								/* This tracer packet is destined for the IP layer. */
								ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_INFO_CC_TO_APL_STRM,
									&outstrm);
								
								/* Install the ICI and send the data out							*/
								op_ici_install (intrpt_iciptr);
								op_pk_send (pkptr, outstrm);
								}
							else if (source_type == OmsC_Source_FR)
								{
								/* This is a special case of an IWF frame relay */
								/* tracer. Disable the flags so that the packet */
								/* gets forwarded to the higher layer.          */
				   			   is_tracer_packet = is_demand_packet = OPC_FALSE;
								}
							else
								{
							    printf("Dropping tracer packet of unknown origin.");
				
								/* Dropping tracer packet of unknown origin. */ 
								op_pk_destroy (pkptr); 
								}
							}
						else
							{
							/* This is a dest->src bgutil package */
							if (BASETRAF_TRACE_ACTIVE)
								{
								op_prg_odb_print_minor ("Tracer packet was destination-to-source.", OPC_NIL);
								}
				
							op_pk_destroy (pkptr); 
							}
						}
				
					
				    if (!is_tracer_packet && !is_demand_packet) 
						{
						/* This is either not a tracer packet, or it is a special case of an IWF frame relay */
					   	/* tracer packet. In both cases the packet should be forwarded to application layer. */
						ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_INFO_CC_TO_APL_STRM,
							&outstrm);
						
						if (outstrm != AMSC_ATM_STRM_UNSET)
							{
							/* Install the ICI and send the data out */
							op_ici_install (intrpt_iciptr);
							op_pk_send (pkptr, outstrm);
							}
						else 
							{
							op_pk_destroy(pkptr); 
							}
						}	
					}
				else
					{
					/* Data from application or ams_basetraf to be sent to the AAL 	*/
					/* layer.  The connection status is to be checked before the 	*/
					/* data is delivered to the AAL layer.							*/
					ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_CONN_STATUS,
											&conn_status);
					if (conn_status == AtmC_Conn_Status_Established)
						{		
						/* Set the primitive to indicate that this packet carries data	*/
						op_ici_attr_set (intrpt_iciptr, "primitive", AMSC_AA_DATA_Req);
				
						/* This data is from the application. Needs to go to  AAL		*/
						outstrm = to_aal_stream_index;
				
						/* Install the ICI and send the data out							*/
						op_ici_install (intrpt_iciptr);
						op_pk_send (pkptr, outstrm);
						}
					else
						{
						/* Do not forward the data to the AAL layer as the connection	*/
						/* is being released.											*/
						
						if (LTRACE_ACTIVE || (BASETRAF_TRACE_ACTIVE && BASETRAF_SND))
							{			
							dest_objid = ams_atm_obtain_node_objid (atm_connection_handle->called_party_address);
							oms_tan_hname_get (dest_objid, dest_hname);
							
							sprintf (trace_str1, "Destroying packet destined for AAL on VC with (VPI, VCI) = (%d, %d)",
								atm_connection_handle->vpi_value, atm_connection_handle->vci_value);
							
							op_prg_odb_print_major (pid_string, trace_str1, "because the connection is being released", OPC_NIL);
							}
						
						op_pk_destroy (pkptr);
						}
					}
				
				/* Nothing to be freed or destroyed as all the incoming information	*/
				/* has been forwarded.												*/
				}
				FSM_PROFILE_SECTION_OUT (state5_enter_exec)

			/** state (data) exit executives **/
			FSM_STATE_EXIT_FORCED (5, "data", "ams_atm_call_control [data exit execs]")


			/** state (data) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "data", "idle", "tr_50", "ams_atm_call_control [data -> idle : default / ]")
				/*---------------------------------------------------------*/



			/** state (INIT) enter executives **/
			FSM_STATE_ENTER_FORCED_NOLABEL (6, "INIT", "ams_atm_call_control [INIT enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_control [INIT enter execs]", state6_enter_exec)
				{
				/* Determine the initial values of the state variables and set up	*/
				/* the initial state of this instantiation of this					*/
				/* ams_atm_call_control process.									*/
				ams_atm_call_control_sv_init ();
				
				 
				
				/* Register the Call Blocking Ratio and the Call Setup time stats	*/
				call_block_ratio_lhandle = op_stat_reg ("ATM.Call Blocking Ratio (%)", 
												OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
				call_block_ratio_ghandle = op_stat_reg ("ATM.Call Blocking Ratio (%)", 
												OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
				
				/* Local and global call setup time stats							*/
				call_setup_time_lhandle = op_stat_reg ("ATM.Call Setup Time (sec)",
												OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
				call_setup_time_ghandle = op_stat_reg ("ATM.Call Setup Time (sec)",
												OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
				
				/* Intialize number of calls attempted and rejected (local only)		*/
				calls_attempted_local_count = 0;
				calls_rejected_local_count 	= 0;
				
				/* Obtain and send out neighbor information.						*/
				nbr_data_ptr = ams_neighbor_data_build ();
				ams_neighbor_notify (nbr_data_ptr, AMSC_MTYPE_CALL_CONTROL);
				
				/* Create the list for call control									*/
				list_of_call_to_process = op_prg_list_create ();
				
				/* Set ready to process new call to be true							*/
				ready_to_process_new_call = 1;
				
				/* Clear the routes dump file from 	*/
				/* the previous run if any			*/
				if (atm_dump_file_cleared == OPC_FALSE)
					{
					Oms_Ext_File_Clear (OMSC_EXT_FILE_PROJ_SCEN_NAME, "atm_vc_routes_dump", OMSC_EXT_FILE_GDF);
					atm_dump_file_cleared = OPC_TRUE;
					}
				}
				FSM_PROFILE_SECTION_OUT (state6_enter_exec)

			/** state (INIT) exit executives **/
			FSM_STATE_EXIT_FORCED (6, "INIT", "ams_atm_call_control [INIT exit execs]")


			/** state (INIT) transition processing **/
			FSM_TRANSIT_FORCE (7, state7_enter_exec, ;, "default", "", "INIT", "config", "tr_1", "ams_atm_call_control [INIT -> config : default / ]")
				/*---------------------------------------------------------*/



			/** state (config) enter executives **/
			FSM_STATE_ENTER_UNFORCED (7, "config", state7_enter_exec, "ams_atm_call_control [config enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (15,"ams_atm_call_control")


			/** state (config) exit executives **/
			FSM_STATE_EXIT_UNFORCED (7, "config", "ams_atm_call_control [config exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_control [config exit execs]", state7_exit_exec)
				{
				/* Check for non-existant SPVX Config Object */
				//ams_atm_check_missing_spvx_conf ();
				
				/* Ams_traf_gen expects either a neighbor notification interrupt,	*/
				/* or a spurious signal.											*/
				if (NEIGHBOR_NOTIFY)
					{
					/* This is a 'neighbor notify' signal.							*/
					if (LTRACE_ACTIVE)
						{
				    	op_prg_odb_print_major (pid_string, "Received neighbor notification.", OPC_NIL);
						}
				
					/* Handle the neighbor notification.							*/
					ams_neighbor_interrupt_handle (nbr_data_ptr, ams_atm_call_control_nbr_intrpt_proc, OPC_NIL);
					}
				else
					{
					/* This is not a neighbor notification, so store the	*/
					/* pertinent information for later handling.			*/
					ams_event_store (stored_event_lptr);
				
					/* Schedule self interrupt, if this is the first event	*/
					/* to be stored.										*/
					if (stored_event_pending == OPC_FALSE)
						{
						/* Note that events are now pending. */
						stored_event_pending = OPC_TRUE;
						
						current_time = op_sim_time ();
				
						/* Schedule the next stored event interrupt. */
						evh = op_intrpt_schedule_self (current_time, AMSC_ATM_STORED_EVENT);
						if (op_ev_valid (evh) == OPC_FALSE)
							ams_call_control_error ("Unable to schedule self interrupt for stored event.",
								OPC_NIL, OPC_NIL);
						}
					
					/* Issue debug statement if required.				*/
					if (LTRACE_ACTIVE)
						{
				        op_prg_odb_print_major (pid_string, "Storing event for later execution.", OPC_NIL);
						}
					}
				}
				FSM_PROFILE_SECTION_OUT (state7_exit_exec)


			/** state (config) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_atm_call_control [config trans conditions]", state7_trans_conds)
			FSM_INIT_COND (NOTIFY_COMPLETE)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("config")
			FSM_PROFILE_SECTION_OUT (state7_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 10, state10_enter_exec, ;, "NOTIFY_COMPLETE", "", "config", "spawn_basetraf", "tr_87", "ams_atm_call_control [config -> spawn_basetraf : NOTIFY_COMPLETE / ]")
				FSM_CASE_TRANSIT (1, 7, state7_enter_exec, ;, "default", "", "config", "config", "tr_0", "ams_atm_call_control [config -> config : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (Est_Con) enter executives **/
			FSM_STATE_ENTER_FORCED (8, "Est_Con", state8_enter_exec, "ams_atm_call_control [Est_Con enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_control [Est_Con enter execs]", state8_enter_exec)
				{
				/** 1. Associate the connection handle to the vc handle **/	
				/** 2. Send a request to the AAL layer to create an AAL	**/
				/**		connection process with the specified AAL type	**/
				/** 3. Convey the Estab Indication to the application	**/
				
				/* Get the application module which initiated the call	*/
				ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_INFO_APL_OBJID, &appl_objid);
				ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_CALLING_PARTY_ADDR, &source_atm_addr);
				current_time = op_sim_time ();
				
				if (LTRACE_ACTIVE)
					{
					oms_tan_hname_get (my_id, cc_mod_name);
					if (appl_objid != OPC_OBJID_INVALID)
						{
						oms_tan_hname_get (appl_objid, apl_mod_name);
						}
					else
						strcpy (apl_mod_name, "INVALID");
					
					sprintf (trace_str1, "In call control module (%s, objid: %d),", cc_mod_name, my_id);
					sprintf (trace_str2, "got SETUP CON for appl module (%s, objid: %d),", apl_mod_name, appl_objid);
					sprintf (trace_str3, "for (%d) connection on VPI (%d), VCI (%d)", atm_connection_handle->conn_type,
					atm_connection_handle->vpi_value, atm_connection_handle->vci_value);
					
					op_prg_odb_print_major (pid_string, trace_str1, trace_str2, trace_str3, OPC_NIL);
					}
				
				if (primitive == AMSC_SETUP_Con)
					{
					calls_attempted_global_count = ams_atm_total_calls_attempted_get ();
					calls_rejected_global_count = ams_atm_total_calls_rejected_get ();
					
					/* Update the call blocking ratio statistics and the */
					/* the call setup time stats.						 */
					/* Write out the statics as a cumulative ratio		*/
					op_stat_write (call_block_ratio_ghandle, (((double) calls_rejected_global_count)/((double) calls_attempted_global_count))*100);
				
					/* Call blocking ratio local statistics.			*/
					op_stat_write (call_block_ratio_lhandle, (((double) calls_rejected_local_count)/((double) calls_attempted_local_count))*100);
					
					/* How much time did it take for connection setup	*/
					ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_INFO_CALL_START_TIME, &start_time);
				
					/* Write out the global and local statistics		*/
					op_stat_write (call_setup_time_lhandle, (current_time - start_time));
					op_stat_write (call_setup_time_ghandle, (current_time - start_time));
				
					/* Set the connection status in the conn handle		*/
					ams_atm_conn_param_set (atm_connection_handle, AMSC_CONN_PARAM_CONN_STATUS, 
											AtmC_Conn_Status_Established);
				
					ams_call_control_conn_handle_bind (atm_connection_handle);
					if (atm_connection_handle->conn_type != AtmC_Conn_Type_SPVP)
						{
						ams_cc_signal_to_aal (intrpt_iciptr, AMSC_AA_CPCS_CREATE_Req);
						}
					
					if ((export_routed_connections == OPC_TRUE) && (atm_connection_handle->conn_type != AtmC_Conn_Type_SVC))
						{
						/* Export the routed connections	*/
						ams_atm_routed_conn_info_print (atm_connection_handle);
						}
					
					/* Get simulation duration for later.	*/
					sim_duration = ams_atm_sim_duration_sim_attr_get (OPC_FALSE);
					
					/* Find if SSCOP is required for this connection. 	*/
					/* If it is, then the connection is not fully setup	*/
					/* until the AAL connection is made.				*/
					ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_PARAM_SSCOP_STATUS, 
											&sscop_status);
					if (sscop_status == AMSC_AAL_SSCOP_ENABLED)
						{
						if (atm_connection_handle->conn_type != AtmC_Conn_Type_SPVP)
							{
							ams_cc_signal_to_aal (intrpt_iciptr, AMSC_AA_ESTAB_Req);
							}
						}
					else
						{
						/* No SSCOP required. The connection is ready 	*/
						/* for un-assured mode data transfer			*/
						if (atm_connection_handle->conn_type == AtmC_Conn_Type_SVC)
							{
							ams_cc_signal_to_apl (appl_objid, intrpt_iciptr, AMSC_SETUP_Con);
							}
						else
							{
							/* Schedule the deletion of the SPVx if specified	*/
							ams_atm_conn_param_get (atm_connection_handle, 
								AMSC_CONN_INFO_SPVX_DEL_TIME, &deletion_time);
							
							/* The deletion time should be greater than the current time	*/
							/* and less than the simulation duration.						*/
							if ((deletion_time > current_time) && (deletion_time <= sim_duration))
								{
								op_intrpt_schedule_call (deletion_time, 0, ams_call_control_delete_spvx, atm_connection_handle);
								}
							else
								{
								if (LTRACE_ACTIVE)
									{
									if ((deletion_time != -1) && (deletion_time < 0.0))/* -1 is a special value for end of sim */
										{
										sprintf (msg_str, 
												"PVX deletion not scheduled due to invalid deletion time (%f)", 
												deletion_time);
										op_prg_odb_print_major (pid_string, msg_str, OPC_NIL);
										}
									}
								}
							
							/* SPVXs must also have the incoming port setup established.	*/
							ams_atm_call_control_spvx_port_conf (atm_connection_handle);
							}
						}
					}
				else
					{
					/* The SSCOP (AAL) connection has been setup and	*/
					/* ready for assured mode data transfer				*/
					if (atm_connection_handle->conn_type == AtmC_Conn_Type_SVC)
						{
						ams_cc_signal_to_apl (appl_objid, intrpt_iciptr, AMSC_SETUP_Con);
						}
					else
						{
						/* Schedule the deletion of the SPVx if specified	*/
						ams_atm_conn_param_get (atm_connection_handle, 
							AMSC_CONN_INFO_SPVX_DEL_TIME, &deletion_time);
					
						/* Get simulation duration							*/
						sim_duration = ams_atm_sim_duration_sim_attr_get (OPC_FALSE);
					
						/* The deletion time should be greater than the current time	*/
						/* and less than the simulation duration.						*/
						if ((deletion_time > current_time) && (deletion_time <= sim_duration))
							{
							/* Only schedule deletion if deletion time is during the sim.	*/
							op_intrpt_schedule_call (deletion_time, 0, ams_call_control_delete_spvx, atm_connection_handle);
							}
						else
							{
							if (LTRACE_ACTIVE)
								{
								if ((deletion_time != -1) && (deletion_time < 0.0)) /* -1 is a special value for end of sim */
									{
									sprintf (msg_str, 
										"PVX deletion not scheduled due to invalid deletion time (%f)", 
										deletion_time);
								
									op_prg_odb_print_major (pid_string, msg_str, OPC_NIL);
									}
								}
							}
						}
					}
				
				/* Destroy the ICI used for communication 	*/
				op_ici_destroy (intrpt_iciptr);	
				
				/* If it is sequential mode and the atm 	*/
				/* address is source address, we can process*/
				/* new call									*/
				if((spvx_setup_mode == 1) && (atm_state_ptr->atm_address == source_atm_addr))
					{
					/* Set the flag to 1	*/
					ready_to_process_new_call = 1;
					
					/* Call the ams_call_control_setup with	*/
					/* a null pointer						*/
					if(op_prg_list_size (list_of_call_to_process) > 0)
						ams_call_control_setup (OPC_NIL);
					}
				}
				FSM_PROFILE_SECTION_OUT (state8_enter_exec)

			/** state (Est_Con) exit executives **/
			FSM_STATE_EXIT_FORCED (8, "Est_Con", "ams_atm_call_control [Est_Con exit execs]")


			/** state (Est_Con) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "Est_Con", "idle", "tr_78", "ams_atm_call_control [Est_Con -> idle : default / ]")
				/*---------------------------------------------------------*/



			/** state (Rel_Con) enter executives **/
			FSM_STATE_ENTER_FORCED (9, "Rel_Con", state9_enter_exec, "ams_atm_call_control [Rel_Con enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_control [Rel_Con enter execs]", state9_enter_exec)
				{
				if (primitive == AMSC_AA_RELEASE_Con)
					{
					/* The SSCOP connection has been torn down	*/
					/* Tear down the ATM VC						*/
					ams_cc_signal_to_sigmod (intrpt_iciptr, AMSC_RELEASE_Req);
					}
				else
					{
					/* Get the application module which initiated the call	*/
					ams_atm_conn_param_get (atm_connection_handle, AMSC_CONN_INFO_APL_OBJID, &appl_objid);
					
					if (atm_connection_handle->conn_type != AtmC_Conn_Type_SPVP)
						{
						ams_cc_signal_to_aal (intrpt_iciptr, AMSC_AA_CPCS_DESTROY_Req);
						}
					
					/* Remove item from SPVX connection handle list after getting release confirm */
					if (atm_connection_handle->conn_type != AtmC_Conn_Type_SVC)
						{
						ams_cc_spvx_conn_handle_remove (atm_connection_handle);
						}
				
					/* Inform respective application modules that the 	*/
					/* connection has been released, except when call	*/
					/* control is the initiating process.				*/	
					if (ams_atm_conn_client_register_status_check (atm_connection_handle) == OPC_TRUE)
						{
						if (appl_objid != my_id)
							{
							/* Send an interrupt to the application layer */ 
							ams_cc_signal_to_apl (appl_objid, intrpt_iciptr, AMSC_RELEASE_Con);
							}
						else 
							{
							/* Invoke the BASETRAF process to inform about	*/
							/* release for connection teardown. Invoke the	*/
							/* basetraf with NON-NIL argument memory to		*/
							/* indicate CONNECTION TEARDOWN.				*/
							op_pro_invoke (ams_basetraf_prohandle, atm_connection_handle);
							}
						}
					}
				
				/* Destroy the communicatio ICI	*/
				op_ici_destroy (intrpt_iciptr);
				
				}
				FSM_PROFILE_SECTION_OUT (state9_enter_exec)

			/** state (Rel_Con) exit executives **/
			FSM_STATE_EXIT_FORCED (9, "Rel_Con", "ams_atm_call_control [Rel_Con exit execs]")


			/** state (Rel_Con) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "Rel_Con", "idle", "tr_80", "ams_atm_call_control [Rel_Con -> idle : default / ]")
				/*---------------------------------------------------------*/



			/** state (spawn_basetraf) enter executives **/
			FSM_STATE_ENTER_FORCED (10, "spawn_basetraf", state10_enter_exec, "ams_atm_call_control [spawn_basetraf enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_control [spawn_basetraf enter execs]", state10_enter_exec)
				{
				/* Obtain ATM state information */
				atm_state_ptr = ams_atm_state_info_get (my_id);
				
				/* Spawn ams_basetraf process iff this interface is connected */
				if (atm_state_ptr->port_data.port_count > 0)
					{
					ams_cc_basetraf_spawn ();
					}
				
				/* Spawn oms_atm_spvx_conf process to parse VC demands and wakeup */
				/* sources for VC setup, if necessary. */
				ams_cc_spvx_conf_spawn ();
				
				/* Get the variables to export the routed and unrouted connections	*/
				export_routed_connections = ams_atm_spvx_routed_conn_export_get ();
				export_unrouted_connections = ams_atm_spvx_unrouted_conn_export_get ();
				spvx_setup_mode = ams_atm_spvx_setup_mode_get ();
				}
				FSM_PROFILE_SECTION_OUT (state10_enter_exec)

			/** state (spawn_basetraf) exit executives **/
			FSM_STATE_EXIT_FORCED (10, "spawn_basetraf", "ams_atm_call_control [spawn_basetraf exit execs]")


			/** state (spawn_basetraf) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "spawn_basetraf", "idle", "tr_89", "ams_atm_call_control [spawn_basetraf -> idle : default / ]")
				/*---------------------------------------------------------*/



			/** state (PVX_CONFIG) enter executives **/
			FSM_STATE_ENTER_FORCED (11, "PVX_CONFIG", state11_enter_exec, "ams_atm_call_control [PVX_CONFIG enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_control [PVX_CONFIG enter execs]", state11_enter_exec)
				{
				/*********************************************************/
				/** This state receives a remote interrupt from the		**/
				/** PVX configuration object. Once the interrupt is		**/
				/** received, the global PVC/PVP (PVX) list is searched **/
				/** for all PVX's originating from this node. A call	**/
				/** setup is initiated for all PVX's. This procedure	**/
				/** is executed only once even though this node may		**/
				/** receive may interrupts for PVX configuration		**/
				/** The entire PVX table will be parsed in the first	**/
				/** round so that all PVX's from this node are setup	**/
				/*********************************************************/
				
				/* First, determine if PVC or PVP configuration.  			*/
				/* Value of PVC_CONFIG macro will distinguish the 2 cases	*/
				is_pvc_config = PVC_CONFIG;
				
				if (intrpt_iciptr == OPC_NIL)
				    {
				    if (is_pvc_config)			/* PVC setup */
						ams_call_control_error ("Unable to get ICI from remote interrupt for PVC setup",
												OPC_NIL, OPC_NIL);
				    else						/* PVP setup */
						ams_call_control_error ("Unable to get ICI from remote interrupt for PVP setup",
												OPC_NIL, OPC_NIL);
				    }
				
				/* Get the list index from the ICI to access	*/
				/* the list of PVX's.							*/
				if (op_ici_attr_get (intrpt_iciptr, "list_index", &list_index) == OPC_COMPCODE_FAILURE)
				    {
				    ams_call_control_error ("The list_index field in the ICI oms_atm_spvx_config has not been set",
					OPC_NIL, OPC_NIL);
				    }
				
				/* Destory the ICI	*/
				op_ici_destroy (intrpt_iciptr);
				
				/* Locate the PVX that needs to be setup from 	*/
				/* this node. Note that there may be PVX's to	*/
				/* many destinations							*/
				
				/* Access the PVx	*/
				pvx_element_ptr = (AmsT_PVX_Desc*) op_prg_list_access (pvx_list_ptr, list_index);
				
				/* Setup the PVx	*/
				ams_call_control_setup (pvx_element_ptr);
				}
				FSM_PROFILE_SECTION_OUT (state11_enter_exec)

			/** state (PVX_CONFIG) exit executives **/
			FSM_STATE_EXIT_FORCED (11, "PVX_CONFIG", "ams_atm_call_control [PVX_CONFIG exit execs]")


			/** state (PVX_CONFIG) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "PVX_CONFIG", "idle", "tr_91", "ams_atm_call_control [PVX_CONFIG -> idle : default / ]")
				/*---------------------------------------------------------*/



			/** state (Hard_PVX_CONF) enter executives **/
			FSM_STATE_ENTER_FORCED (12, "Hard_PVX_CONF", state12_enter_exec, "ams_atm_call_control [Hard_PVX_CONF enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_call_control [Hard_PVX_CONF enter execs]", state12_enter_exec)
				{
				/* Add the configured PVXs to the mapping table. */
				
				if (intrpt_iciptr == OPC_NIL)
				    {
					ams_call_control_error ("Unable to get ICI from remote interrupt for Hardcoded PVX setup",
					    OPC_NIL, OPC_NIL);
				    }
				
				/* Get the list Hard PVXs from the ICI.	*/
				if (op_ici_attr_get (intrpt_iciptr, "type", &ici_type) == OPC_COMPCODE_FAILURE)
				    {
				    ams_call_control_error ("The Hard PVX List field in the ICI oms_atm_pvx_config has not been set",
					OPC_NIL, OPC_NIL);
				    }
				
				if (op_ici_attr_get (intrpt_iciptr, "Hard PVX Node Description", &hard_pvx_lptr) == OPC_COMPCODE_FAILURE)
				    {
				    ams_call_control_error ("The Hard PVX List field in the ICI oms_atm_pvx_config has not been set",
					OPC_NIL, OPC_NIL);
				    }
				
				/* For every entry in the Hard PVX List, retrieve the PVX type, the ports, VPIs and VCIs 	*/
				/* One by one add the PVXs to the appropriate port descriptions. 							*/
				num_pvx = op_prg_list_size (hard_pvx_lptr);
				for (i = 0; i < num_pvx; i++)
					{
					if (ams_atm_max_node_call_count_reached (atm_state_ptr) == OPC_TRUE)
						break;
					
					hard_pvx_ptr = (AmsT_Hard_PVX_Desc*) op_prg_list_access (hard_pvx_lptr, i);
				
					/* Get the port numbers for the given ports, then get	*/
					/* the port description of the incoming_port.			*/
					out_port_num = ams_atm_obtain_int_port_from_port_name (atm_state_ptr, hard_pvx_ptr->outg_port_name);
					in_port_num = ams_atm_obtain_int_port_from_port_name (atm_state_ptr, hard_pvx_ptr->incmg_port_name);
					
					/* Check if the ports have not been specified */
					if ((in_port_num == -1) && (hard_pvx_ptr->source == OPC_FALSE))
						{
						/* flag = OPC_TRUE for incoming direction */
						oms_atm_hard_pvx_bad_port_log_write (hard_pvx_ptr->ckt_name_str, hard_pvx_ptr->incmg_port_name, OPC_TRUE);
						
						continue;
						}
					else if ((out_port_num == -1) && (hard_pvx_ptr->destination == OPC_FALSE))
						{
						/* flag = OPC_FALSE for outgoing direction */
						oms_atm_hard_pvx_bad_port_log_write (hard_pvx_ptr->ckt_name_str, hard_pvx_ptr->outg_port_name, OPC_FALSE);
						
						continue;
						}
					
					pvx_type = hard_pvx_ptr->pvx_type;
					incmg_vpi = hard_pvx_ptr->incmg_vpi;
					outg_vpi = hard_pvx_ptr->outg_vpi;
				
					/* Generate the traffic contract */
					traf_cont_ptr = (AmsT_Traf_Contract*) ams_tm_traffic_contract_create (hard_pvx_ptr->traf_parms_ptr);
					if (traf_cont_ptr == OPC_NIL)
						{
						ams_call_control_error ("Unable to create a traffic contract given the traffic parameters",
							OPC_NIL, OPC_NIL);
						}
					/* Set the circuit name and description according to the PVX Name and Description	*/
					/* Only set them if they are not NOT_USED.											*/
					if ((hard_pvx_ptr->ckt_name_str != OPC_NIL) && (strcmp (hard_pvx_ptr->ckt_name_str, AMSC_SPVX_CONFIG_NOT_USED_STR)))
						{
						traf_cont_ptr->connection_name = (char*) op_prg_mem_alloc (sizeof (char)* (strlen (hard_pvx_ptr->ckt_name_str) + 1));
						strcpy (traf_cont_ptr->connection_name, hard_pvx_ptr->ckt_name_str);
						}
					
					if ((hard_pvx_ptr->ckt_desc_str != OPC_NIL) && (strcmp (hard_pvx_ptr->ckt_desc_str, AMSC_SPVX_CONFIG_NOT_USED_STR)))
						{
						traf_cont_ptr->connection_description = (char*) op_prg_mem_alloc (sizeof (char)* (strlen (hard_pvx_ptr->ckt_desc_str) + 1));
						strcpy (traf_cont_ptr->connection_description, hard_pvx_ptr->ckt_desc_str);
						}
					
					/* Set the incoming traffic characteristics in the traffic contract.				*/
					if (hard_pvx_ptr->in_char_name != OPC_NIL)
						{
						traf_cont_ptr->in_char_name = (char *) op_prg_mem_alloc ((strlen (hard_pvx_ptr->in_char_name) + 1) * sizeof (char));
						strcpy (traf_cont_ptr->in_char_name, hard_pvx_ptr->in_char_name);
						}
					
					/* Set the outgoing traffic characteristics in the traffic contract.				*/
					if (hard_pvx_ptr->out_char_name != OPC_NIL)
						{
						traf_cont_ptr->out_char_name = (char *) op_prg_mem_alloc ((strlen (hard_pvx_ptr->out_char_name) + 1) * sizeof (char));
						strcpy (traf_cont_ptr->out_char_name, hard_pvx_ptr->out_char_name);
						}
						
					if (LTRACE_PVX)
						{
						sprintf (msg_str, "Allocating PVX (%s : %s)", hard_pvx_ptr->ckt_name_str, hard_pvx_ptr->ckt_desc_str);
						op_prg_odb_print_major (msg_str, OPC_NIL);
						}
				
					if (pvx_type == 0)
						{
						/* PVC. (Macro defined in oms_atm_spvx_conf) */
						incmg_vci = hard_pvx_ptr->incmg_vci;
						outg_vci = hard_pvx_ptr->outg_vci;
						}
					else
						{
						/* PVP */
						incmg_vci = AMSC_ATM_VCI_UNSET;
						outg_vci = AMSC_ATM_VCI_UNSET;
						}
					
					/* The VP must be allocated for PVP and PVC creation, but only if the	*/
					/* VPI is greater than 0.  Only the outgoing direction is allocated		*/
					/* since Hardcoded PVXs are uni-directional, unless its the destination.*/
					/* The destination must allocate in the reverse direction to receive 	*/
					/* the traffic properly.												*/
					if ((!hard_pvx_ptr->destination) && (outg_vpi > AMSC_ATM_DEFAULT_VPI))
						{
						/* Setup the PVP on the port */
						rev_dir_flag = OPC_FALSE;
						vp_supported = ams_atm_vp_supports_traffic (atm_state_ptr, out_port_num, AMSC_ATM_DEFAULT_VPI,
									traf_cont_ptr, hard_pvx_ptr->qos_parms_ptr, hard_pvx_ptr->qos_class, rev_dir_flag);
						
						if (vp_supported)
							{
							/* Get the port description and see the number of VPI currently allocated */
							port_desc_ptr = &atm_state_ptr->port_data.port_array [out_port_num];
							
							/* Alloc the VPI only if the VPI value is not yet been used. */
							if (ams_atm_vp_is_free (atm_state_ptr, out_port_num, outg_vpi) == OPC_TRUE)
								{
								vpi_value_allocated = ams_atm_vp_alloc (atm_state_ptr, out_port_num, outg_vpi, 
													hard_pvx_ptr->qos_class, traf_cont_ptr, hard_pvx_ptr->qos_parms_ptr, rev_dir_flag);
								}
							else
								{
								/* The VPI is not free as it is being used by another VP	*/
								/* If the type of connection is a PVP, a log is written		*/
								/* and the PVP connection ignored as this is a duplicate.	*/
								/* VPI is not free.											*/
								if (pvx_type == 1)
									{
									port_num_str = ams_atm_obtain_port_name_from_int_port (atm_state_ptr, out_port_num);
														
									ams_atm_duplicate_vc_log_write (outg_vpi, 0, port_num_str, 
															traf_cont_ptr->connection_name,
															AtmC_Conn_Type_PVP, hard_pvx_ptr->qos_class);
							
									continue;
									}
								}
							
							/* If this is a PVP, increment the number	*/
							/* of calls on this port.					*/
							if (pvx_type == 1)
								ams_atm_port_call_count_increment (atm_state_ptr, out_port_num);
							}
						else
							{
							oms_atm_pvx_vc_not_supported_vp (my_node_id, hard_pvx_ptr, rev_dir_flag);
							continue;
							}
						}
					else if ((hard_pvx_ptr->destination) && (incmg_vpi > AMSC_ATM_DEFAULT_VPI))
						{
						/* Setup the PVP on the port */
						rev_dir_flag = OPC_TRUE;
						
						vp_supported = ams_atm_vp_supports_traffic (atm_state_ptr, in_port_num, AMSC_ATM_DEFAULT_VPI,
									traf_cont_ptr, hard_pvx_ptr->qos_parms_ptr, hard_pvx_ptr->qos_class, rev_dir_flag);
						
						if (vp_supported)
							{
							/* Get the port description and see the number of VPI currently allocated */
							port_desc_ptr = &atm_state_ptr->port_data.port_array [in_port_num];
							
							/* Alloc the VPI only if the VPI value is not yet been used. */
							if (ams_atm_vp_is_free (atm_state_ptr, in_port_num, incmg_vpi) == OPC_TRUE)
								{
								vpi_value_allocated = ams_atm_vp_alloc (atm_state_ptr, in_port_num, incmg_vpi, 
										hard_pvx_ptr->qos_class, traf_cont_ptr, hard_pvx_ptr->qos_parms_ptr, rev_dir_flag);
								}
							else
								{
								/* The VPI is not free as it is being used by another VP	*/
								/* If the type of connection is a PVP, a log is written		*/
								/* and the PVP connection ignored as this is a duplicate.	*/
								/* VPI is not free.											*/
								if (pvx_type == 1)
									{
									port_num_str = ams_atm_obtain_port_name_from_int_port (atm_state_ptr, in_port_num);
									
									ams_atm_duplicate_vc_log_write (incmg_vpi, 0, port_num_str, 
															traf_cont_ptr->connection_name,
															AtmC_Conn_Type_PVP, hard_pvx_ptr->qos_class);
							
									continue;
									}
								}
							
							/* If this is a PVP, increment the number	*/
							/* of calls on this port.					*/
							if (pvx_type == 1)
								ams_atm_port_call_count_increment (atm_state_ptr, in_port_num);
							}
						else
							{
							oms_atm_pvx_vc_not_supported_vp (my_node_id, hard_pvx_ptr, rev_dir_flag);
							continue;
							}
						}
					
					/* If the type is PVC, alloc the VC.	*/
					if (pvx_type == 0)
						{
						/* The source, and all hops, only create the outgoing VC.	*/
						/* The destination only creates the incoming VC.			*/
						if (!hard_pvx_ptr->destination)
							{
							rev_dir_flag = OPC_FALSE;
							
							if (outg_vpi == AMSC_ATM_DEFAULT_VPI)
								{
								/* Before attempting to allocate the VC, determine if the VP can support the traffic. */
								vp_supported = ams_atm_vp_supports_traffic (atm_state_ptr, out_port_num, outg_vpi,
												traf_cont_ptr, hard_pvx_ptr->qos_parms_ptr, hard_pvx_ptr->qos_class, rev_dir_flag);
								}
							else
								{
								vp_supported = OPC_TRUE;
								}
							
							if (vp_supported)
								{
								/* Allocate the VPI/VCI for this call. (outgoing)	*/
								vc_desc_ptr = ams_atm_vp_vc_alloc (atm_state_ptr, out_port_num, outg_vpi, outg_vci, 
									hard_pvx_ptr->qos_class, traf_cont_ptr, hard_pvx_ptr->qos_parms_ptr, rev_dir_flag);
								
								if (vc_desc_ptr == OPC_NIL)
									{
									port_num_str = ams_atm_obtain_port_name_from_int_port (atm_state_ptr, out_port_num);
									
									/* Unable to allocate duplicate VC on port	*/
									ams_atm_duplicate_vc_log_write (outg_vpi, outg_vci, port_num_str, 
												traf_cont_ptr->connection_name, AtmC_Conn_Type_PVC, hard_pvx_ptr->qos_class);
									continue;
									}
								else
									{
									/* Increment the number of calls on this port	*/
									ams_atm_port_call_count_increment (atm_state_ptr, out_port_num);
									}
								}
							else
								{
								oms_atm_pvx_vc_not_supported_vp (my_node_id, hard_pvx_ptr, rev_dir_flag);
								continue;
								}
							}
						else
							{
							rev_dir_flag = OPC_TRUE;
							
							if (incmg_vpi == AMSC_ATM_DEFAULT_VPI)
								{
								/* Before attempting to allocate the VC, determine if the VP can support the traffic. */
								vp_supported = ams_atm_vp_supports_traffic (atm_state_ptr, in_port_num, incmg_vpi,
												traf_cont_ptr, hard_pvx_ptr->qos_parms_ptr, hard_pvx_ptr->qos_class, rev_dir_flag);
								}
							else
								{
								vp_supported = OPC_TRUE;
								}
							
							if (vp_supported)
								{
								/* Allocate the VPI/VCI for this call. (outgoing)	*/
								vc_desc_ptr = ams_atm_vp_vc_alloc (atm_state_ptr, in_port_num, incmg_vpi, incmg_vci, 
									hard_pvx_ptr->qos_class, traf_cont_ptr, hard_pvx_ptr->qos_parms_ptr, rev_dir_flag);
								
								if (vc_desc_ptr == OPC_NIL)
									{
									port_num_str = ams_atm_obtain_port_name_from_int_port (atm_state_ptr, in_port_num);
									
									/* Unable to allocate duplicate VC on port	*/
									ams_atm_duplicate_vc_log_write (incmg_vpi, incmg_vci, port_num_str, 
												traf_cont_ptr->connection_name, AtmC_Conn_Type_PVC, hard_pvx_ptr->qos_class);
									continue;
									}
								else
									{
									/* Increment the number of calls on this port	*/
									ams_atm_port_call_count_increment (atm_state_ptr, in_port_num);
									}
								}
							else
								{
								oms_atm_pvx_vc_not_supported_vp (my_node_id, hard_pvx_ptr, rev_dir_flag);
								continue;
								}
							}
						}
				
					/* Create a connection handle for this connection			*/
					atm_connection_handle = ams_atm_conn_handle_create (nbr_data_ptr);
				
					/* A call description and connection handle is needed to setup the PVXs. */
					call_desc_ptr = ams_atm_call_add (atm_state_ptr->call_mapping, AMSC_ATM_CALL_REF_NONE);
					
					call_desc_ptr->status 					= AMSC_ATM_CALL_STATUS_ACTIVE;
					call_desc_ptr->qos_parms_ptr 			= hard_pvx_ptr->qos_parms_ptr;
					call_desc_ptr->traf_contract_ptr		= traf_cont_ptr;
					call_desc_ptr->to_dest_port				= out_port_num;
					call_desc_ptr->to_dest_vpi				= outg_vpi;
					call_desc_ptr->to_dest_vci				= outg_vci;
					call_desc_ptr->to_src_port				= in_port_num;
					call_desc_ptr->to_src_vpi				= incmg_vpi;
					call_desc_ptr->to_src_vci				= incmg_vci;
					call_desc_ptr->calling_party_address	= hard_pvx_ptr->source_atm_address;
					call_desc_ptr->dest_atm_addr			= hard_pvx_ptr->dest_atm_address;
					call_desc_ptr->qos_desc.the_class 			= hard_pvx_ptr->qos_class;
				
					if (pvx_type == 0)
						{
						call_desc_ptr->conn_type					= AtmC_Conn_Type_PVC;
						atm_connection_handle->conn_type 			= AtmC_Conn_Type_PVC;
						}
					else
						{
						call_desc_ptr->conn_type					= AtmC_Conn_Type_PVP;
						atm_connection_handle->conn_type 			= AtmC_Conn_Type_PVP;
						}
				
					atm_connection_handle->aal_type  				= hard_pvx_ptr->aal_type;
					atm_connection_handle->qos_params_ptr 			= hard_pvx_ptr->qos_parms_ptr;
					atm_connection_handle->traffic_contract_ptr 	= traf_cont_ptr;
					atm_connection_handle->conn_stat_handles_ptr 	= OPC_NIL;
					
					/* Retain the objid of the VC corresponding to this connection */
					atm_connection_handle->traffic_contract_ptr->vc_objid = hard_pvx_ptr->vc_objid; 
				
					atm_connection_handle->conn_name				= (char*) op_prg_mem_alloc 
						(sizeof (char)* (strlen (hard_pvx_ptr->ckt_name_str) + 1));
					strcpy (atm_connection_handle->conn_name, hard_pvx_ptr->ckt_name_str);
					
					atm_connection_handle->called_party_address		= hard_pvx_ptr->dest_atm_address;
					atm_connection_handle->calling_party_address	= hard_pvx_ptr->source_atm_address;
				
					atm_connection_handle->port_value				= out_port_num;
					atm_connection_handle->vpi_value				= outg_vpi;
					atm_connection_handle->vci_value				= outg_vci;
					atm_connection_handle->qos_class 				= hard_pvx_ptr->qos_class;
					atm_connection_handle->conn_status 				= AtmC_Conn_Status_Established;
					
					if (hard_pvx_ptr->destination)
						{
						atm_connection_handle->port_value				= in_port_num;
						atm_connection_handle->vpi_value				= incmg_vpi;
						atm_connection_handle->vci_value				= incmg_vci;
						}
					else
						{
						atm_connection_handle->port_value				= out_port_num;
						atm_connection_handle->vpi_value				= outg_vpi;
						atm_connection_handle->vci_value				= outg_vci;
						}
					
					if ((hard_pvx_ptr->destination) || (hard_pvx_ptr->source))
						{
						/* Store the minor port of the subinterface to which	*/
						/* the PVX is connected.								*/
						atm_connection_handle->local_minor_port	= hard_pvx_ptr->minor_port;
						call_desc_ptr->local_minor_port			= hard_pvx_ptr->minor_port;
						
						/* Set the traffic charcteristics in the connection handle */
						if ((hard_pvx_ptr->in_char_name != OPC_NIL) && (hard_pvx_ptr->out_char_name != OPC_NIL))
							{
							/* Read incoming characteristics from the global database	*/
							tmp_char_desc_ptr = (AmsT_Traf_Characteristic_Desc*) 
								oms_data_def_entry_access ("Traffic Characteristics Definition", hard_pvx_ptr->in_char_name);
							if (tmp_char_desc_ptr == OPC_NIL)
								{
								if (!strcmp (hard_pvx_ptr->in_char_name, "Default"))
									in_char_desc_ptr = ams_atm_default_ip_characteristics_set ();
								else
									{
									sprintf (str1, "%s ", hard_pvx_ptr->in_char_name);
									strcat (str1, "is not defined in the Characteristics definition."); 
									ams_call_control_error ( str1, OPC_NIL, OPC_NIL);
									}
								}
							else
								in_char_desc_ptr = ams_traffic_characteristics_copy (tmp_char_desc_ptr);
							
							/* Read outgoing characteristics from the global database	*/
							tmp_char_desc_ptr = (AmsT_Traf_Characteristic_Desc*) 
								oms_data_def_entry_access ("Traffic Characteristics Definition", hard_pvx_ptr->out_char_name);
							if (tmp_char_desc_ptr == OPC_NIL) 
								{
								if (!strcmp (hard_pvx_ptr->out_char_name, "Default"))
									out_char_desc_ptr = ams_atm_default_ip_characteristics_set ();
								else
									{
									sprintf (str1, "%s ", hard_pvx_ptr->out_char_name);
									strcat (str1, "is not defined in the Characteristics definition."); 
									ams_call_control_error ( str1, OPC_NIL, OPC_NIL);
									}
								}
							else
								out_char_desc_ptr = ams_traffic_characteristics_copy (tmp_char_desc_ptr);
							}
						else
							ams_call_control_error ("No characteristics defined for these PVX connections",
								OPC_NIL, OPC_NIL);
						
						/* Set the incoming & outgoing pvx_char_desc_ptr in the connection handle */
						ams_atm_conn_param_set (atm_connection_handle, AMSC_CONN_PARAM_IN_CHAR_DESC_PTR, in_char_desc_ptr);
						ams_atm_conn_param_set (atm_connection_handle, AMSC_CONN_PARAM_OUT_CHAR_DESC_PTR, out_char_desc_ptr);
				
						/* Get a default application layer object ID			*/
						atm_connection_handle->apl_mod_id = ams_call_control_apl_objid_obtain (AMSC_AAL_SAP_ANY);
				
						if (atm_connection_handle->apl_mod_id != OPC_OBJID_INVALID)
							{
							/* Find the stream connecting to the application module	*/
							cc_to_apl_strm_id = op_topo_connect (atm_connection_handle->call_control_mod_id, 
								atm_connection_handle->apl_mod_id, OPC_OBJTYPE_STRM, 0);
							
							op_ima_obj_attr_get (cc_to_apl_strm_id, "src stream", 
								&(atm_connection_handle->from_cc_to_apl_stream_index));
							}
						}
				
				
					/* If the type is PVC, the next port/VPI/VCI goes in the VC description and the		*/
					/*	the VP desc is not vp_switched.  Otherwise all info goes in the VP description	*/
					if (pvx_type == 0)
						{
						/* For source and destination nodes */
						/* the call is sent up the stack	*/
						/* and is not switched onto the 	*/
						/* output port.						*/
						if (hard_pvx_ptr->destination)
							{
							vc_desc_ptr->forward_flag 		= OPC_FALSE;
							vc_desc_ptr->next_output_port 	= in_port_num;
							vc_desc_ptr->next_output_vpi  	= incmg_vpi;
							vc_desc_ptr->next_output_vci  	= incmg_vci;
							}
						else if (hard_pvx_ptr->source)
							{
							vc_desc_ptr->forward_flag 		= OPC_FALSE;
							vc_desc_ptr->next_output_port 	= out_port_num;
							vc_desc_ptr->next_output_vpi  	= outg_vpi;
							vc_desc_ptr->next_output_vci  	= outg_vci;
							}
						else
							{
							vc_desc_ptr->forward_flag 	  	= OPC_TRUE;
							vc_desc_ptr->next_output_port 	= in_port_num;
							vc_desc_ptr->next_output_vpi  	= incmg_vpi;
							vc_desc_ptr->next_output_vci  	= incmg_vci;
							}
					
						/* Set the vc handle for the call description. */
						call_desc_ptr->vc_handle_ptr  = op_ici_create ("ams_atm_handle");
						if (call_desc_ptr->vc_handle_ptr == OPC_NIL ||
							op_ici_attr_set (call_desc_ptr->vc_handle_ptr, "call desc pointer", call_desc_ptr) == OPC_COMPCODE_FAILURE)
							{
							ams_call_control_error ("Unable to create or initialize AAL handle ICI.", OPC_NIL, OPC_NIL);
							}
				
						/* Set the VC handle in the connection handle.				*/
						ams_atm_conn_param_set (atm_connection_handle, AMSC_CONN_PARAM_VC_HANDLE_ICIPTR, call_desc_ptr->vc_handle_ptr);
				
						/* Bind the connection handle and call description to the VC Desc. */
						vc_desc_ptr->connection_handle = atm_connection_handle;
						vc_desc_ptr->call_desc_ptr	   = call_desc_ptr;
						
						/* If this is an ABR PVC, initialize the ABR parameters	*/
						if (hard_pvx_ptr->qos_class == AMSC_QOS_CLASS_ABR)
							ams_tm_initialize_abr_parameters (vc_desc_ptr);
				
						/* Prepare the incoming port to recieve the described traffic	*/
						/* on transit nodes.											*/
						if (!hard_pvx_ptr->destination && !hard_pvx_ptr->source)
							{
							ams_atm_call_control_spvc_port_conf (atm_connection_handle, hard_pvx_ptr->source_atm_address, hard_pvx_ptr->dest_atm_address,
																 hard_pvx_ptr->incmg_port_name, incmg_vpi, incmg_vci, AMSC_DIR_FORWARD, OPC_FALSE);
							}
						
						/* If this is the source or destination, setup an AAL process for the circuit. */
						if ((atm_state_ptr->atm_address == hard_pvx_ptr->source_atm_address) ||
							(atm_state_ptr->atm_address == hard_pvx_ptr->dest_atm_address))
							{
							intrpt_iciptr = op_ici_create (AMSC_CONN_ICI);
							
							if (intrpt_iciptr == OPC_NIL ||
								op_ici_attr_set (intrpt_iciptr, "primitive", AMSC_SETUP_Req) == OPC_COMPCODE_FAILURE ||
								op_ici_attr_set (intrpt_iciptr, "atm conn handle", atm_connection_handle) == OPC_COMPCODE_FAILURE)
								{
								ams_call_control_error("In function ams_atm_map_create",
									"Unable to create/initialize interface ICI for ATM.", OPC_NIL);
								}
							
							op_ici_install (intrpt_iciptr);		
							
							/* Create AAL proces in the AAL layer, corresponding to the AAL type */
							ams_cc_signal_to_aal (intrpt_iciptr, AMSC_AA_CPCS_CREATE_Req);
							op_ici_destroy (intrpt_iciptr);
							}
						}
					else
						{
						/* This is a PVP setup	*/
						if (hard_pvx_ptr->destination)
							{
							port_desc_ptr = &atm_state_ptr->port_data.port_array [in_port_num];
							vp_desc_ptr = &port_desc_ptr->vp_data.vp_array [incmg_vpi];
							vp_desc_ptr->next_output_port	= in_port_num;
							vp_desc_ptr->next_output_vpi 	= incmg_vpi;
							vp_desc_ptr->vp_switched 		= OPC_FALSE;
							}
						else if (hard_pvx_ptr->source)
							{
							port_desc_ptr = &atm_state_ptr->port_data.port_array [out_port_num];
							vp_desc_ptr = &port_desc_ptr->vp_data.vp_array [outg_vpi];
							vp_desc_ptr->next_output_port 	= out_port_num;
							vp_desc_ptr->next_output_vpi 	= outg_vpi;
							vp_desc_ptr->vp_switched 		= OPC_FALSE;
							}
						else
							{
							port_desc_ptr = &atm_state_ptr->port_data.port_array [out_port_num];
							vp_desc_ptr = &port_desc_ptr->vp_data.vp_array [outg_vpi];
							vp_desc_ptr->next_output_port 	= in_port_num;
							vp_desc_ptr->next_output_vpi 	= incmg_vpi;
							vp_desc_ptr->vp_switched 		= OPC_TRUE;
							}
				
						/* Prepare the incoming port to recieve the described traffic	*/
						/* on transit nodes.											*/
						if (!hard_pvx_ptr->destination && !hard_pvx_ptr->source)
							{
							ams_atm_call_control_spvp_port_conf (atm_connection_handle, hard_pvx_ptr->incmg_port_name, incmg_vpi, AMSC_DIR_REVERSE);
							}
						}
					
					/* Add connection handle to appropriate list. Hardcoded PVXs will be added 	*/
					/* at the head so they will be considered first when choosing a connection	*/
					/* Only source and destination nodes need to add this connection to the		*/
					/* list of available connections so that the upper layers can choose an 	*/
					/* appropriate connection for the incoming call.							*/
					if ((hard_pvx_ptr->source) || (hard_pvx_ptr->destination))
						{ 		
						op_prg_list_insert (pvx_conn_handle_lptr, atm_connection_handle, OPC_LISTPOS_HEAD);		
						}
					
					if (LTRACE_ACTIVE)
						{
						if (pvx_type == 0)
							{
							sprintf (msg_str, "Adding PVC: inVPI-%d inVCI-%d outVPI-%d outVCI-%d", incmg_vpi, incmg_vci, 
								atm_connection_handle->vpi_value, atm_connection_handle->vci_value);
							}
						else
							{
							sprintf (msg_str, "Adding PVP: inVPI-%d outVPI-%d", incmg_vpi, outg_vpi);
							}
						
						op_prg_odb_print_major (pid_string, msg_str, OPC_NIL);
						}
					
					/* Increment the number of connections on the node	*/
					ams_atm_node_call_count_increment (atm_state_ptr);
					} /* End of FOR	*/
				}
				FSM_PROFILE_SECTION_OUT (state12_enter_exec)

			/** state (Hard_PVX_CONF) exit executives **/
			FSM_STATE_EXIT_FORCED (12, "Hard_PVX_CONF", "ams_atm_call_control [Hard_PVX_CONF exit execs]")


			/** state (Hard_PVX_CONF) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "Hard_PVX_CONF", "idle", "tr_97", "ams_atm_call_control [Hard_PVX_CONF -> idle : default / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (6,"ams_atm_call_control")
		}
	}




void
_op_ams_atm_call_control_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
#if defined (OPD_ALLOW_ODB)
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = __LINE__+1;
#endif

	FIN_MT (_op_ams_atm_call_control_diag ())

	if (1)
		{

		/* Diagnostic Block */

		BINIT
		{
		/* Declarations at top of block.	*/
		char				msg_str [128];
		
		/* Display connection information, if requested. */
		/* Print information. */
		ams_neighbor_data_print (nbr_data_ptr, ams_neighbor_desc_print_noop);
		
		/* Print neighbor information. */
		ams_objid_convert (aal_module_id, msg_str);
		printf ("AAL object ID: %s\n", msg_str);
		ams_objid_convert (sig_layer_module_id, msg_str);
		printf ("ATM Signaling Layer module object ID: %s\n\n", msg_str);	
			
		}

		/* End of Diagnostic Block */

		}

	FOUT
#endif /* OPD_ALLOW_ODB */
	}




void
_op_ams_atm_call_control_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = __LINE__;
#endif

	FIN_MT (_op_ams_atm_call_control_terminate ())

	if (1)
		{

		/* Termination Block */

		BINIT
		{
		
		}

		/* End of Termination Block */

		}
	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_ams_atm_call_control_svar function. */
#undef atm_state_ptr
#undef stored_event_lptr
#undef stored_event_pending
#undef my_id
#undef my_node_id
#undef proc_model_name
#undef pid_string
#undef nbr_data_ptr
#undef sig_layer_module_id
#undef aal_module_id
#undef from_aal_stream_index
#undef to_aal_stream_index
#undef from_sig_layer_stream_index
#undef to_sig_layer_stream_index
#undef atm_conn_list_ptr
#undef call_block_ratio_lhandle
#undef call_setup_time_lhandle
#undef calls_attempted_local_count
#undef calls_rejected_local_count
#undef pvx_conn_handle_lptr
#undef my_oms_pr_rec_handle
#undef ams_basetraf_prohandle
#undef ams_basetraf_ptc_mem_ptr
#undef ams_basetraf_proid
#undef my_prohandle
#undef use_ams_basetraf
#undef ready_to_process_new_call
#undef list_of_call_to_process
#undef export_routed_connections
#undef export_unrouted_connections
#undef spvx_setup_mode

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_ams_atm_call_control_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_ams_atm_call_control_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (ams_atm_call_control)",
		sizeof (ams_atm_call_control_state));
	*init_block_ptr = 12;

	FRET (obtype)
	}

VosT_Address
_op_ams_atm_call_control_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	ams_atm_call_control_state * ptr;
	FIN_MT (_op_ams_atm_call_control_alloc (obtype))

	ptr = (ams_atm_call_control_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "ams_atm_call_control [INIT enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_ams_atm_call_control_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	ams_atm_call_control_state		*prs_ptr;

	FIN_MT (_op_ams_atm_call_control_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (ams_atm_call_control_state *)gen_ptr;

	if (strcmp ("atm_state_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->atm_state_ptr);
		FOUT
		}
	if (strcmp ("stored_event_lptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->stored_event_lptr);
		FOUT
		}
	if (strcmp ("stored_event_pending" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->stored_event_pending);
		FOUT
		}
	if (strcmp ("my_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_id);
		FOUT
		}
	if (strcmp ("my_node_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_node_id);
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
	if (strcmp ("nbr_data_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->nbr_data_ptr);
		FOUT
		}
	if (strcmp ("sig_layer_module_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->sig_layer_module_id);
		FOUT
		}
	if (strcmp ("aal_module_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->aal_module_id);
		FOUT
		}
	if (strcmp ("from_aal_stream_index" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->from_aal_stream_index);
		FOUT
		}
	if (strcmp ("to_aal_stream_index" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->to_aal_stream_index);
		FOUT
		}
	if (strcmp ("from_sig_layer_stream_index" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->from_sig_layer_stream_index);
		FOUT
		}
	if (strcmp ("to_sig_layer_stream_index" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->to_sig_layer_stream_index);
		FOUT
		}
	if (strcmp ("atm_conn_list_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->atm_conn_list_ptr);
		FOUT
		}
	if (strcmp ("call_block_ratio_lhandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->call_block_ratio_lhandle);
		FOUT
		}
	if (strcmp ("call_setup_time_lhandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->call_setup_time_lhandle);
		FOUT
		}
	if (strcmp ("calls_attempted_local_count" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->calls_attempted_local_count);
		FOUT
		}
	if (strcmp ("calls_rejected_local_count" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->calls_rejected_local_count);
		FOUT
		}
	if (strcmp ("pvx_conn_handle_lptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->pvx_conn_handle_lptr);
		FOUT
		}
	if (strcmp ("my_oms_pr_rec_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_oms_pr_rec_handle);
		FOUT
		}
	if (strcmp ("ams_basetraf_prohandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ams_basetraf_prohandle);
		FOUT
		}
	if (strcmp ("ams_basetraf_ptc_mem_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ams_basetraf_ptc_mem_ptr);
		FOUT
		}
	if (strcmp ("ams_basetraf_proid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ams_basetraf_proid);
		FOUT
		}
	if (strcmp ("my_prohandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_prohandle);
		FOUT
		}
	if (strcmp ("use_ams_basetraf" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->use_ams_basetraf);
		FOUT
		}
	if (strcmp ("ready_to_process_new_call" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ready_to_process_new_call);
		FOUT
		}
	if (strcmp ("list_of_call_to_process" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->list_of_call_to_process);
		FOUT
		}
	if (strcmp ("export_routed_connections" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->export_routed_connections);
		FOUT
		}
	if (strcmp ("export_unrouted_connections" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->export_unrouted_connections);
		FOUT
		}
	if (strcmp ("spvx_setup_mode" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->spvx_setup_mode);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

