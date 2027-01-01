/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/atm/ams_basetraf.pr.c (35932 bytes, 950 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 * Taken in on sim/atm-spvc, for the ATM SPVC configuration (sim/docs/refport.md, "ATM SPVCs").
 */
/* Process model C form file: ams_basetraf.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char ams_basetraf_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_runsim 7 6B12F4DE 6B12F4DE 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                 ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

#include "ams_interfaces_v2.h"
#include "ams_atm_interfaces_v3.h"
#include "ams_atm_api.h"
#include "ams_basetraf_defs.h"
#include "oms_basetraf_ext.h"
#include "oms_tan.h"

/* Transition conditions	*/
#define INVOKED_BY_PARENT	(op_pro_id (invoker_prohandle) == parent_proid)
#define INVOKED_BY_CHILD	(op_pro_id (invoker_prohandle) == oms_basetraf_proid)
#define GOT_ATM_ADDRESS		(my_atm_address != AMSC_ATM_ADDR_INVALID)
#define PACKET_FROM_PARENT 	((INVOKED_BY_PARENT) && (atm_conn_handle == OPC_NIL))
#define RELEASE_IND			((INVOKED_BY_PARENT) && (atm_conn_handle != OPC_NIL))


/* Tracing information */
#define LTRACE_ACTIVE		((op_prg_odb_ltrace_active ("ams_basetraf"))	|| \
							 (op_prg_odb_ltrace_active ("basetraf"))		|| \
							 (op_prg_odb_ltrace_active ("atm")))

/* Invalid values	*/
#define INVALID_CONV_INDEX	(-1)

static void ams_basetraf_sv_init (void);
static void ams_basetraf_error (const char* msg1, const char* msg2);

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
	AmsT_Basetraf_CC_Ptc_Mem*			cc_ptc_mem_ptr                                  ;	/* Pointer to memory shared between this process and parent  */
	                        		                                                	/* ams_atm_call_control process.                      */
	AmsT_Basetraf_Oms_Ptc_Mem *			oms_ptc_mem_ptr                                 ;	/* Pointer to memory shared between this process and child  */
	                        		                                                	/* oms_basetraf_src process.                         */
	Prohandle	              		my_prohandle                                    ;
	int	                    		parent_proid                                    ;	/* Process ID of ams_atm_call_control process that created  */
	                        		                                                	/* this process                                   */
	int	                    		oms_basetraf_proid                              ;	/* Process ID of  oms_basetraf_src process created  */
	                        		                                                	/* by this process                          */
	Stathandle	             		local_tracer_in_ete_hndl                        ;	/* Stathandle to store the End to End delay statistics of all the  */
	                        		                                                	/* tracer packet that originate from this node.                    */
	Stathandle	             		globl_atm_tracer_ete_delay_hndl                 ;	/* Statistic to record the time taken for a tracer packet  */
	                        		                                                	/* to travel from the source to the destination.           */
	                        		                                                	/* Global across all ATM basetraf sources              */
	List *	                 		pvx_conn_handle_lptr                            ;	/* List of connection handles as maintained by call control  */
	Objid	                  		my_objid                                        ;	/* Object ID of this module  */
	Objid	                  		my_node_objid                                   ;	/* Object ID of this node  */
	int	                    		my_atm_address                                  ;
	AtmT_Connection_Handle*			conn_handle_array                               ;
	char	                   		pid_string [64]                                 ;
	} ams_basetraf_state;

#define cc_ptc_mem_ptr          		op_sv_ptr->cc_ptc_mem_ptr
#define oms_ptc_mem_ptr         		op_sv_ptr->oms_ptc_mem_ptr
#define my_prohandle            		op_sv_ptr->my_prohandle
#define parent_proid            		op_sv_ptr->parent_proid
#define oms_basetraf_proid      		op_sv_ptr->oms_basetraf_proid
#define local_tracer_in_ete_hndl		op_sv_ptr->local_tracer_in_ete_hndl
#define globl_atm_tracer_ete_delay_hndl		op_sv_ptr->globl_atm_tracer_ete_delay_hndl
#define pvx_conn_handle_lptr    		op_sv_ptr->pvx_conn_handle_lptr
#define my_objid                		op_sv_ptr->my_objid
#define my_node_objid           		op_sv_ptr->my_node_objid
#define my_atm_address          		op_sv_ptr->my_atm_address
#define conn_handle_array       		op_sv_ptr->conn_handle_array
#define pid_string              		op_sv_ptr->pid_string

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	ams_basetraf_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((ams_basetraf_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void
ams_basetraf_sv_init (void)
	{
	/** Initializes state variables */
	FIN (ams_basetraf_sv_init ());
	
	/* Get this process handle */
	my_prohandle = op_pro_self ();
	
	/* Obtain the module's and node's objid. */
	my_objid = op_id_self ();
	my_node_objid = op_topo_parent (my_objid);

	/* Find parent info of this process */
	parent_proid = op_pro_id (op_pro_parent (my_prohandle));
		
	/* create string used for printing trace messages.	*/
	sprintf (pid_string, "ams_basetraf (%d)", op_pro_id (my_prohandle));
	
	FOUT;
	}


static void
ams_basetraf_error (const char* msg1, const char* msg2)
	{
	/** Print an error message and exit the simulation. **/
	FIN (ams_basetraf_error (msg1, msg2));

	op_sim_end ("Error from ams_basetraf process model:",
				msg1, msg2, OPC_NIL);
	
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
	void ams_basetraf (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_ams_basetraf_init (int * init_block_ptr);
	void _op_ams_basetraf_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_ams_basetraf_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_ams_basetraf_alloc (VosT_Obtype, int);
	void _op_ams_basetraf_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
ams_basetraf (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (ams_basetraf ());

		{
		/* Temporary Variables */
		/* For temporary storage.	*/
		Packet*				pk_ptr;
		int					conn_index;
		
		/* Need a variable to give protocol information to	*/
		/* oms_basetraf_src.								*/
		OmsT_Protocol		oms_basetraf_protocol;
		
		/* For determining the invoker.		*/
		int					invocation_mode;
		Prohandle			invoker_prohandle;
		
		/* Variables for finding a PVC	*/
		int						dest_atm_addr;
		int						list_index;
		AtmT_Connection_Handle	pvx_conn_handle;
		AtmT_Conn_Type			pvx_conn_type;
		Ici*					if_iciptr;
		AtmT_Conn_Status		conn_status;
		int						my_aal_type; 
		int						my_qos_class; 
		Objid					my_vc_objid; 
		AtmT_Conversation_Info* atm_conv_info_ptr = OPC_NIL; 
		
		
		/* Variables to terminate the connection	*/
		AtmT_Connection_Handle	atm_conn_handle;
		
		/* Tracing variables	*/
		char					trace_str [512];
		char					trace_str2 [512];
		char					src_hname  [OMSC_HNAME_MAX_LEN];
		char					dest_hname [OMSC_HNAME_MAX_LEN];
		Objid					src_objid;
		Objid					dest_objid;
		Objid					src_node_objid;
		int						atm_address;
			
		/* End of Temporary Variables */


		FSM_ENTER ("ams_basetraf")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (init) enter executives **/
			FSM_STATE_ENTER_FORCED_NOLABEL (0, "init", "ams_basetraf [init enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_basetraf [init enter execs]", state0_enter_exec)
				{
				/* Determine the initial values of the state variables and set up	*/
				/* the initial state of this instantiation of the ams_basetraf		*/
				/* process.															*/
				ams_basetraf_sv_init ();
				
				/* Access parent-to-child memory from parent.	 */
				cc_ptc_mem_ptr = (AmsT_Basetraf_CC_Ptc_Mem *) op_pro_parmem_access ();
				
				/* This array will hold pointers to the connection handles for each	*/
				/* traffic conversation.											*/
				conn_handle_array = OPC_NIL;
				
				/* Discover the reference to SPVX conn handle list	*/
				/* maintained by the call control module.  Since 	*/
				/* call control registers the list before neighbor	*/
				/* notification, yet this process is not created	*/
				/* until after neighbor notification, it must exist	*/
				/* at this time.									*/
				pvx_conn_handle_lptr = cc_ptc_mem_ptr->pvx_conn_hndl_lptr;
				
				/* Register stathandles	*/
				globl_atm_tracer_ete_delay_hndl	= op_stat_reg ("ATM.Background Traffic Delay (sec)",
					OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
				local_tracer_in_ete_hndl	 	= op_stat_reg ("ATM.Background Traffic Delay <-- (sec)",
					OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
				
				/* Don't create oms_basetraf_src until the ATM_layer module has resolved	*/
				/* its address.																*/
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** state (init) exit executives **/
			FSM_STATE_EXIT_FORCED (0, "init", "ams_basetraf [init exit execs]")


			/** state (init) transition processing **/
			FSM_TRANSIT_FORCE (4, state4_enter_exec, ;, "default", "", "init", "wait_for_addr", "tr_15", "ams_basetraf [init -> wait_for_addr : default / ]")
				/*---------------------------------------------------------*/



			/** state (wait) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "wait", state1_enter_exec, "ams_basetraf [wait enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"ams_basetraf")


			/** state (wait) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "wait", "ams_basetraf [wait exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_basetraf [wait exit execs]", state1_exit_exec)
				{
				/* Determine if this process was invoked by the parent ams_atm_call_control	*/
				/* process or the child oms_basetraf_src process.  No other process should	*/
				/* invoke this process.  The next state will be	based on which process 		*/
				/* invoked this process.  													*/
				invoker_prohandle = op_pro_invoker (my_prohandle, &invocation_mode);
				
				/* catch invocation from child */
				if (op_pro_id(invoker_prohandle) == oms_basetraf_proid)
					{	
					atm_conv_info_ptr = (AtmT_Conversation_Info*) op_pro_argmem_access(); 	
					}
				
				if (atm_conv_info_ptr != OPC_NIL)
					{
					my_aal_type = atm_conv_info_ptr->aal_type; 
					my_qos_class = atm_conv_info_ptr->qos_class; 
					my_vc_objid = atm_conv_info_ptr->vc_objid; 
					}
				
				if ((invocation_mode == OPC_PROINV_DIRECT) || (invocation_mode == OPC_PROINV_ERROR))
					{
					/* This process should never be invoked directly by the sim kernel.	*/
					ams_basetraf_error ("Unexpected invocation mode.", OPC_NIL);
					}
				
				/* Obtain argument memory from the invocation. The parent process 	*/
				/* (ams_atm_call_control) passes NON-NIL argument to indicate		*/
				/* connection teardown for a PVC for which ams_basetraf is a client	*/
				/* If NON-NIL, it passes conn_ici_ptr which contain conn-handle.	*/
				atm_conn_handle = (AtmT_Connection_Handle) op_pro_argmem_access ();
				}
				FSM_PROFILE_SECTION_OUT (state1_exit_exec)


			/** state (wait) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_basetraf [wait trans conditions]", state1_trans_conds)
			FSM_INIT_COND (INVOKED_BY_CHILD)
			FSM_TEST_COND (PACKET_FROM_PARENT)
			FSM_TEST_COND (RELEASE_IND)
			FSM_TEST_LOGIC ("wait")
			FSM_PROFILE_SECTION_OUT (state1_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 2, state2_enter_exec, ;, "INVOKED_BY_CHILD", "", "wait", "send_packet", "tr_2", "ams_basetraf [wait -> send_packet : INVOKED_BY_CHILD / ]")
				FSM_CASE_TRANSIT (1, 3, state3_enter_exec, ;, "PACKET_FROM_PARENT", "", "wait", "rec_delay_stats", "tr_13", "ams_basetraf [wait -> rec_delay_stats : PACKET_FROM_PARENT / ]")
				FSM_CASE_TRANSIT (2, 5, state5_enter_exec, ;, "RELEASE_IND", "", "wait", "release_ind", "tr_19", "ams_basetraf [wait -> release_ind : RELEASE_IND / ]")
				}
				/*---------------------------------------------------------*/



			/** state (send_packet) enter executives **/
			FSM_STATE_ENTER_FORCED (2, "send_packet", state2_enter_exec, "ams_basetraf [send_packet enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_basetraf [send_packet enter execs]", state2_enter_exec)
				{
				/* The oms_basetraf_src child process invoked this process.  Thus, it	*/
				/* must have a tracer packet ready to send.  Determine what connection	*/
				/* to send the packet on, and invoke the ams_atm_call_control process	*/
				/* that is this process' parent.										*/
				
				if (LTRACE_ACTIVE)
					{
					dest_objid = ams_atm_obtain_node_objid (oms_ptc_mem_ptr->pk_dest_atm_addr);
					oms_tan_hname_get (dest_objid, dest_hname);
					
					sprintf (trace_str,
						"Tracer packet ready to send to node (%s), objid (%d), ATM address (%d)",
						dest_hname, dest_objid, oms_ptc_mem_ptr->pk_dest_atm_addr);
					op_prg_odb_print_major (pid_string, trace_str, OPC_NIL);
					}
				
				/* First, check to see if the array of connection handles has been built yet.	*/
				if (conn_handle_array == OPC_NIL)
					{
					/* The array of connection handles has not been built, so build it.	*/
					if (LTRACE_ACTIVE)
						{
						sprintf (trace_str, "Building connection handle array for (%d) conversations.",
							oms_ptc_mem_ptr->num_conversations);
						op_prg_odb_print_major (pid_string, trace_str, OPC_NIL);
						}
					
					/* By this point, the traffic agenda will have been built, so the			*/
					/* oms_basetraf_src process will have indicated the number of connections	*/
					conn_handle_array = (AtmT_Connection_Handle *)
						op_prg_mem_alloc (sizeof (AtmT_Connection_Handle) * oms_ptc_mem_ptr->num_conversations);
					
					/* Initially, make all connection handles NIL.	*/
					for (conn_index = 0; conn_index < oms_ptc_mem_ptr->num_conversations; conn_index++)
						{
						conn_handle_array [conn_index] = AMSC_CONN_HANDLE_NIL;
						}
					}
				
				/* From here on, the connection handle array will be assumed to have been built	*/
				
				/* Find out if there is an existing connection handle for this packet's		*/
				/* conversation.  Each packet sent from oms_basetraf_src should also 		*/
				/* indicate the index of the conversation for easy access to the connection.*/
				pvx_conn_handle = conn_handle_array [oms_ptc_mem_ptr->pk_agenda_conv_index];
				
				if (pvx_conn_handle == AMSC_CONN_HANDLE_NIL)
					{
					/* No connection handle was found in the array, so search for one	*/
					/* in the list of connection handles maintained by the 				*/
					/* ams_atm_call_control	process.									*/
					
					/* Prep other variables to search for a connection handle			*/
					dest_atm_addr = oms_ptc_mem_ptr->pk_dest_atm_addr;
					list_index = 0;
				
					/* Loop until an acceptable connection handle is found or until there		*/
					/* are no more connection handles to search.								*/
					while (pvx_conn_handle == AMSC_CONN_HANDLE_NIL)
						{
						/* No PVC has yet been found over which traffic will be sent. */
						if (ams_atm_conn_handle_first_match (pvx_conn_handle_lptr, my_atm_address, dest_atm_addr,
							my_aal_type, my_qos_class, my_vc_objid, &pvx_conn_handle, &list_index)
							== OPC_COMPCODE_FAILURE)
							{
							/* Break out of the loop if there are no more VCs to search through.   */
							break;
							}
					
						/* Check the connection type.	   */
						ams_atm_conn_param_get (pvx_conn_handle, AMSC_CONN_PARAM_CONN_TYPE, &pvx_conn_type);
					
						if ((pvx_conn_type != AtmC_Conn_Type_SPVC) && (pvx_conn_type != AtmC_Conn_Type_PVC))
							{
							/* Only PVCs are supported now.  SPVPs only have SVC connections in them, so	*/
							/* they are not supported.  Reset the connection handle to NIL, increment		*/
							/* list_index, and re-search during the next iteration.							*/
							pvx_conn_handle = AMSC_CONN_HANDLE_NIL;
							list_index++;
							}
						}
				
					if (pvx_conn_handle == AMSC_CONN_HANDLE_NIL) 
						{
						dest_objid = ams_atm_obtain_node_objid (dest_atm_addr);
				
						if (my_vc_objid == OPC_OBJID_INVALID)
							{
							/* If pvx_conn_handle is still NIL, then an error has occurred.	*/
							/* Log the error and destroy the packet.						*/
							atm_basetraf_no_matching_conn_found (my_node_objid, dest_objid, 
								my_qos_class, my_aal_type);
							}
						
						
						/* If debugging, print log info to console, also.	*/
						if (LTRACE_ACTIVE)
							{
							sprintf (trace_str, "In ams_basetraf process model in node (%s, objid: %d),",
								src_hname, my_node_objid);
							sprintf (trace_str2, "no PVC found to destination node (%s, objid: %d).",
								dest_hname, dest_objid);
							
							op_prg_odb_print_major (pid_string, trace_str, trace_str2,
								"Make sure VCs are created before background traffic begins.", OPC_NIL);
							}
				
						op_pk_destroy (oms_ptc_mem_ptr->encap_pkptr);
						oms_ptc_mem_ptr->encap_pkptr = OPC_NIL;
						}
					else
						{
						/* Add the connection handle to the array.	*/
						conn_handle_array [oms_ptc_mem_ptr->pk_agenda_conv_index] = pvx_conn_handle;
						
						/* Register this process as a source for this connection.	*/
						ams_atm_conn_client_register (pvx_conn_handle, cc_ptc_mem_ptr->neighbor_data_ptr);
						
						/* If no ICI set for this connection, create one. Set the connection handle	*/
						/* and the primitive in it and forward it to the call control module		*/
						if (pvx_conn_handle->conn_iciptr == OPC_NIL)
							{
							/* Create a connection ICI that will be used for all data */
							/* transfers on this connection.						  */
							if_iciptr = op_ici_create (AMSC_CONN_ICI);
							if ((if_iciptr == OPC_NIL) ||
								op_ici_attr_set (if_iciptr, "atm conn handle", pvx_conn_handle) == OPC_COMPCODE_FAILURE)
								{
								ams_basetraf_error ("Unable to create/initialize interface ICI for ATM.", OPC_NIL);
								}
				
							/* Store this ICI in the connection handle.						*/
							pvx_conn_handle->conn_iciptr = if_iciptr;
							}
						}
					}
				
				
				if (pvx_conn_handle != AMSC_CONN_HANDLE_NIL)
					{
					/* Before every tracer packet is sent out, the prmitive must be set correctly.	*/
					if (((if_iciptr = pvx_conn_handle->conn_iciptr) == OPC_NIL) ||
						op_ici_attr_set (if_iciptr, "primitive", AMSC_BASETRAF_SEND) == OPC_COMPCODE_FAILURE)
						{
						ams_basetraf_error ("Unable to initialize interface ICI for ATM.", OPC_NIL);
						}
					}
					
				if (pvx_conn_handle != AMSC_CONN_HANDLE_NIL)
					{
					/* Make sure connection is still up; if not, drop packet.  */
					ams_atm_conn_param_get (pvx_conn_handle, AMSC_CONN_PARAM_CONN_STATUS, (int*) &conn_status);
					
					if (conn_status != AtmC_Conn_Status_Established)
						{
						/* Write a simulation log */
						dest_objid = ams_atm_obtain_node_objid (dest_atm_addr);
						atm_basetraf_no_matching_conn_found (my_node_objid, dest_objid, 
							my_qos_class, my_aal_type);
						
						/* If debugging, print log info to console, also.  */
						if (LTRACE_ACTIVE)
							{
							sprintf (trace_str, "In ams_basetraf process model in node (%s, objid: %d),",
								src_hname, my_node_objid);
							sprintf (trace_str2, "no PVC found to destination node (%s, objid: %d).",
								dest_hname, dest_objid);
						
							op_prg_odb_print_major (pid_string, trace_str, trace_str2,
								"Make sure VCs are created before background traffic begins.", OPC_NIL);
							}
				
						op_pk_destroy (oms_ptc_mem_ptr->encap_pkptr);
						oms_ptc_mem_ptr->encap_pkptr = OPC_NIL;		
						}
					}
				
				
				/* Only send packet if no error occurred earlier.	*/
				if (oms_ptc_mem_ptr->encap_pkptr != OPC_NIL)
					{
					OmsT_Bgutil_Tracer_Packet_Info*			pk_info_ptr;
					Packet*									tracer_pkptr = OPC_NIL;
				
					if (LTRACE_ACTIVE)
						{
						sprintf (trace_str, "Sending packet on PVC with (VPI, VCI) = (%d, %d)",
							pvx_conn_handle->vpi_value, pvx_conn_handle->vci_value);
						op_prg_odb_print_minor (trace_str, OPC_NIL);
						}
					
					/* Install the ICI for the appropriate connection. */
					op_ici_install (pvx_conn_handle->conn_iciptr);
				
					/* Install the encapsulated tracer packet in the	*/
					/* parent-to-child memory shared with call control.	*/
					cc_ptc_mem_ptr->tracer_pkptr = oms_ptc_mem_ptr->encap_pkptr;
				
					
					if (op_pk_encap_flag_is_set (oms_ptc_mem_ptr->encap_pkptr, OMSC_BGUTIL_ENCAP_FLAG_INDEX))
						{
						/* Add the objid of the VC to the tracer packet. This will be used in	*/
						/* the pipeline stages for building link usage reports.					*/
						op_pk_nfd_get (oms_ptc_mem_ptr->encap_pkptr, "tracer packet", &tracer_pkptr);
						op_pk_nfd_access (tracer_pkptr, "trac_pkt_info_ptr", &pk_info_ptr);
						pk_info_ptr->vc_objid = pvx_conn_handle->traffic_contract_ptr->vc_objid;
						op_pk_nfd_set (oms_ptc_mem_ptr->encap_pkptr, "tracer packet", tracer_pkptr);
						}		
											  
					/* Force an interrupt on this module.  The root (call control)	*/
					/* process will handle it.										*/
					op_intrpt_force_remote (0, my_objid);
					}
				}
				FSM_PROFILE_SECTION_OUT (state2_enter_exec)

			/** state (send_packet) exit executives **/
			FSM_STATE_EXIT_FORCED (2, "send_packet", "ams_basetraf [send_packet exit execs]")


			/** state (send_packet) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "send_packet", "wait", "tr_11", "ams_basetraf [send_packet -> wait : default / ]")
				/*---------------------------------------------------------*/



			/** state (rec_delay_stats) enter executives **/
			FSM_STATE_ENTER_FORCED (3, "rec_delay_stats", state3_enter_exec, "ams_basetraf [rec_delay_stats enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_basetraf [rec_delay_stats enter execs]", state3_enter_exec)
				{
				/* The ams_atm_call_control parent process invoked this process.  Thus,	*/
				/* the call control process received a tracer packet and put a pointer	*/
				/* to the encapsulated tracer packet into the parent-to-child memory.	*/
				/* Record the appropriate delay statistics.								*/
				
				/* Access the packet from the parent process first.	*/
				pk_ptr = cc_ptc_mem_ptr->tracer_pkptr;
				
				if (LTRACE_ACTIVE)
					{
					src_objid = op_pk_creation_mod_get (pk_ptr);
					src_node_objid = op_topo_parent (src_objid);
					oms_tan_hname_get (src_node_objid, src_hname);
					ams_atm_obtain_atm_address (src_node_objid, &atm_address);
					
					sprintf (trace_str,
						"Tracer packet received from node (%s), objid (%d), ATM address (%d)",
						src_hname, src_objid, atm_address);
					op_prg_odb_print_major (pid_string, trace_str, OPC_NIL);
					}
				
				if (op_pk_encap_flag_is_set (pk_ptr, OMSC_DEMAND_ENCAP_FLAG_INDEX) == OPC_TRUE)
					{
					/* This packet is a demand packet destined for this node 	*/
				   	/* Write the delay stats.									*/
					oms_basetraf_demand_pkt_dest_handle (pk_ptr, local_tracer_in_ete_hndl,
						globl_atm_tracer_ete_delay_hndl);
					}
				else
					{
					/* This packet is a bgutil tracer packet destined for this */
				   	/* node. Write the delay stats.								*/
					oms_basetraf_pkt_dest_handle (pk_ptr, local_tracer_in_ete_hndl,
						globl_atm_tracer_ete_delay_hndl);
					}	
				}
				FSM_PROFILE_SECTION_OUT (state3_enter_exec)

			/** state (rec_delay_stats) exit executives **/
			FSM_STATE_EXIT_FORCED (3, "rec_delay_stats", "ams_basetraf [rec_delay_stats exit execs]")


			/** state (rec_delay_stats) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "rec_delay_stats", "wait", "tr_8", "ams_basetraf [rec_delay_stats -> wait : default / ]")
				/*---------------------------------------------------------*/



			/** state (wait_for_addr) enter executives **/
			FSM_STATE_ENTER_UNFORCED (4, "wait_for_addr", state4_enter_exec, "ams_basetraf [wait_for_addr enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_basetraf [wait_for_addr enter execs]", state4_enter_exec)
				{
				/* Wait until the ATM layer process registers the ATM 	*/
				/* address of this node before continuing.				*/
				
				/* Don't do anything else yet.  Just schedule an interrupt	*/
				/* to let other events get executed.						*/
				op_intrpt_schedule_self (op_sim_time (), 0);
				}
				FSM_PROFILE_SECTION_OUT (state4_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (9,"ams_basetraf")


			/** state (wait_for_addr) exit executives **/
			FSM_STATE_EXIT_UNFORCED (4, "wait_for_addr", "ams_basetraf [wait_for_addr exit execs]")
				FSM_PROFILE_SECTION_IN ("ams_basetraf [wait_for_addr exit execs]", state4_exit_exec)
				{
				/* If the ATM layer process has registered the ATM address of this node,	*/
				/* create the child oms_basetraf_src process and initialize variables that	*/
				/* require the ATM address.  Otherwise,	wait in this state.					*/
				
				/* First, check to see if the ATM layer has registered its address	*/
				my_atm_address = cc_ptc_mem_ptr->atm_st_ptr->atm_address;
				
				if (my_atm_address != AMSC_ATM_ADDR_INVALID)
					{
					Prohandle oms_basetraf_prohandle;
					
					/* ATM layer has registered its address, so proceed with initialization	*/
					/* that requires the ATM address.										*/
				
					/* Create and initialize parent-to-child memory for oms_basetraf_src child process */
					oms_ptc_mem_ptr = (AmsT_Basetraf_Oms_Ptc_Mem*) op_prg_mem_alloc (sizeof (AmsT_Basetraf_Oms_Ptc_Mem));
					oms_ptc_mem_ptr->num_conversations = 0;
					oms_ptc_mem_ptr->encap_pkptr = OPC_NIL;
					oms_ptc_mem_ptr->pk_dest_atm_addr = AMSC_ATM_DEST_ADDR_UNSET;
					oms_ptc_mem_ptr->pk_agenda_conv_index = INVALID_CONV_INDEX;
					
					/* Create oms_basetraf_src child process to generate tracer packets */
					oms_basetraf_prohandle = op_pro_create ("oms_basetraf_src", oms_ptc_mem_ptr);
					
					if ((oms_basetraf_proid = op_pro_id (oms_basetraf_prohandle)) == OPC_PRO_ID_INVALID)
						{
						/* Print error and end sim if unable to correctly create child process */
						ams_basetraf_error ("Unable to create child oms_basetraf_src process.", OPC_NIL);
						}
					
					if (LTRACE_ACTIVE)
						{
						sprintf (trace_str, "Process oms_basetraf_src (ID: %d) created successfully",
							oms_basetraf_proid);
						op_prg_odb_print_major (pid_string, trace_str, OPC_NIL);
						}
				
					/* Invoke the process to initialize	it */
					oms_basetraf_protocol = OmsC_Protocol_ATM;
					op_pro_invoke (oms_basetraf_prohandle, &oms_basetraf_protocol);
					}
				else
					{
					if (LTRACE_ACTIVE)
						{
						op_prg_odb_print_major (pid_string, "ATM_layer has not yet registered the ATM address of this node.",
							OPC_NIL);
						}
					}
				}
				FSM_PROFILE_SECTION_OUT (state4_exit_exec)


			/** state (wait_for_addr) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_basetraf [wait_for_addr trans conditions]", state4_trans_conds)
			FSM_INIT_COND (GOT_ATM_ADDRESS)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("wait_for_addr")
			FSM_PROFILE_SECTION_OUT (state4_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 1, state1_enter_exec, ;, "GOT_ATM_ADDRESS", "", "wait_for_addr", "wait", "tr_16", "ams_basetraf [wait_for_addr -> wait : GOT_ATM_ADDRESS / ]")
				FSM_CASE_TRANSIT (1, 4, state4_enter_exec, ;, "default", "", "wait_for_addr", "wait_for_addr", "tr_17", "ams_basetraf [wait_for_addr -> wait_for_addr : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (release_ind) enter executives **/
			FSM_STATE_ENTER_FORCED (5, "release_ind", state5_enter_exec, "ams_basetraf [release_ind enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_basetraf [release_ind enter execs]", state5_enter_exec)
				{
				/* The ams_atm_call_control parent process invoked this process on obtaining	*/
				/* release confirmation/indication for a ATM connection. Release the memory 	*/
				/* used by this connection.														*/  
				
				if (LTRACE_ACTIVE)
					{
					sprintf (trace_str,
						"Received release indication/confirmation for a connection");
					op_prg_odb_print_major (pid_string, trace_str, OPC_NIL);
					}
				
				/* Loop thru connections of all conversations to find matching index */
				for (conn_index = 0; conn_index < oms_ptc_mem_ptr->num_conversations; conn_index++)
					{
					if (conn_handle_array [conn_index] == AMSC_CONN_HANDLE_NIL)
						continue;
					
					if (conn_handle_array [conn_index] == atm_conn_handle)
						/* Found a match */
						break;
					}
				
				if (conn_index == oms_ptc_mem_ptr->num_conversations)
					{
					/* If no match was found - flag an error message */
					/* This condition should never arise.			 */
					ams_basetraf_error ("Unable to find a connection being used by this process", OPC_NIL);
					}
				
				/* Update the ATM VC statistics for this connection	*/
				ams_atm_vc_pk_stats_conn_update (cc_ptc_mem_ptr->atm_st_ptr, conn_handle_array [conn_index]);
				
				/* Matching connection found - release memory	*/
				ams_atm_conn_handle_destroy (conn_handle_array [conn_index]);
				
				/* Initialize the memory pointer */
				conn_handle_array [conn_index] = AMSC_CONN_HANDLE_NIL;
				}
				FSM_PROFILE_SECTION_OUT (state5_enter_exec)

			/** state (release_ind) exit executives **/
			FSM_STATE_EXIT_FORCED (5, "release_ind", "ams_basetraf [release_ind exit execs]")


			/** state (release_ind) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "release_ind", "wait", "tr_21", "ams_basetraf [release_ind -> wait : default / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"ams_basetraf")
		}
	}




void
_op_ams_basetraf_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_ams_basetraf_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_ams_basetraf_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_ams_basetraf_svar function. */
#undef cc_ptc_mem_ptr
#undef oms_ptc_mem_ptr
#undef my_prohandle
#undef parent_proid
#undef oms_basetraf_proid
#undef local_tracer_in_ete_hndl
#undef globl_atm_tracer_ete_delay_hndl
#undef pvx_conn_handle_lptr
#undef my_objid
#undef my_node_objid
#undef my_atm_address
#undef conn_handle_array
#undef pid_string

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_ams_basetraf_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_ams_basetraf_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (ams_basetraf)",
		sizeof (ams_basetraf_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_ams_basetraf_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	ams_basetraf_state * ptr;
	FIN_MT (_op_ams_basetraf_alloc (obtype))

	ptr = (ams_basetraf_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "ams_basetraf [init enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_ams_basetraf_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	ams_basetraf_state		*prs_ptr;

	FIN_MT (_op_ams_basetraf_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (ams_basetraf_state *)gen_ptr;

	if (strcmp ("cc_ptc_mem_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->cc_ptc_mem_ptr);
		FOUT
		}
	if (strcmp ("oms_ptc_mem_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->oms_ptc_mem_ptr);
		FOUT
		}
	if (strcmp ("my_prohandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_prohandle);
		FOUT
		}
	if (strcmp ("parent_proid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->parent_proid);
		FOUT
		}
	if (strcmp ("oms_basetraf_proid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->oms_basetraf_proid);
		FOUT
		}
	if (strcmp ("local_tracer_in_ete_hndl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->local_tracer_in_ete_hndl);
		FOUT
		}
	if (strcmp ("globl_atm_tracer_ete_delay_hndl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->globl_atm_tracer_ete_delay_hndl);
		FOUT
		}
	if (strcmp ("pvx_conn_handle_lptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->pvx_conn_handle_lptr);
		FOUT
		}
	if (strcmp ("my_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_objid);
		FOUT
		}
	if (strcmp ("my_node_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_node_objid);
		FOUT
		}
	if (strcmp ("my_atm_address" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_atm_address);
		FOUT
		}
	if (strcmp ("conn_handle_array" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->conn_handle_array);
		FOUT
		}
	if (strcmp ("pid_string" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->pid_string);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

