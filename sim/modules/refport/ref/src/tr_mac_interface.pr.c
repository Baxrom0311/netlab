/* PROVENANCE: the reference's own process model tr/tr_mac_interface.pr.m, OPNET Modeler 14.5 standard
 * model library, turned into its C form by the reference's own `op_mko -type pr` in the reference VM on 2026-12-22
 * (31524 bytes, 864 lines). The installation ships this model as a .pr.m only. Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. Changes: this header; the model was compiled under the name NLTRmif and
 * that name is put back; CR removed. sim/docs/node-models.md says how the same tool reproduces a shipped .pr.c.
 */
/* Process model C form file: tr_mac_interface.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char tr_mac_interface_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2ACEE7 6B2ACEE7 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

/* Include the required external files  */
#include "tr_addr_resolve_sup.h"
#include "oms_pr.h"
#include "oms_tan.h"
#include "oms_auto_addr_support.h"

/* Defines the default maximum and minimum values  */
/* for the  destination address                    */
#define MAX_DEST_ADDR			-2
#define MIN_DEST_ADDR			-2

/* Define low and high priorities for packets. */
#define TR_LOW_PRIO				0
#define TR_HIGH_PRIO			7

/* Define maximum number of attempts to	*/
/* find a destination address.			*/
#define	TRY_THRESH				1024

/* Definition for the transition conditions  */
#define MAC_LAYER_PKT_ARRVL (intrpt_type == OPC_INTRPT_STRM  && intrpt_strm == instrm_from_mac)
#define APPL_LAYER_PKT_ARRVL (intrpt_type == OPC_INTRPT_STRM && intrpt_strm != instrm_from_mac)

/* Definitions of the local functions for this process */
static void		tr_mac_higher_layer_intf_init ();
static void     tr_gen_error (const char* msg0, const char* msg1, const char* msg2);
static void     tr_gen_warn (const char* msg0, const char* msg1, const char* msg2);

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
	Objid	                  		my_id                                           ;	/* Own id */
	Objid	                  		own_node_objid                                  ;	/* Objid of the node to which this module belongs */
	Objid	                  		subnet_objid                                    ;	/* Objid of the subnet to which this module belongs */
	Prohandle	              		own_prohandle                                   ;	/* Handle to its own process */
	char	                   		proc_model_name[20]                             ;	/* Name of the process model */
	OmsT_Pr_Handle	         		own_process_record_handle                       ;	/* Handle to the process record in the model registry */
	int	                    		outstrm_to_mac                                  ;	/* Stream number of the stream going to the mac */
	int	                    		instrm_from_mac                                 ;	/* Stream number of the stream coming from the mac */
	Ici*	                   		intf_mac_req_iciptr                             ;	/* Pointer to the ethernet interface ici */
	int	                    		low_dest_index                                  ;	/* Index of lowest destination address possible */
	int	                    		high_dest_index                                 ;	/* Index of highest destination address possible */
	OpT_Int64	              		station_addr                                    ;	/* Address of the mac module */
	Packet *	               		pkptr                                           ;	/* Pointer to the generated packet */
	Objid	                  		ring_id                                         ;	/* Ring id to which the station belongs */
	Distribution *	         		prio_dist_ptr                                   ;	/* Pointer to the distribution which generates the priority for the */
	                        		                                                	/* packets                                                          */
	OpT_uInt64	             		destination_address                             ;	/* Destination address associated with the packets that are */
	                        		                                                	/* forwarded to the lower layer by this process.            */
	OmsT_Aa_Address_Handle	 		oms_aa_handle                                   ;	/* Auto-address assignment handle. Used while      */
	                        		                                                	/* auto-address and destination address selection. */
	} tr_mac_interface_state;

#define my_id                   		op_sv_ptr->my_id
#define own_node_objid          		op_sv_ptr->own_node_objid
#define subnet_objid            		op_sv_ptr->subnet_objid
#define own_prohandle           		op_sv_ptr->own_prohandle
#define proc_model_name         		op_sv_ptr->proc_model_name
#define own_process_record_handle		op_sv_ptr->own_process_record_handle
#define outstrm_to_mac          		op_sv_ptr->outstrm_to_mac
#define instrm_from_mac         		op_sv_ptr->instrm_from_mac
#define intf_mac_req_iciptr     		op_sv_ptr->intf_mac_req_iciptr
#define low_dest_index          		op_sv_ptr->low_dest_index
#define high_dest_index         		op_sv_ptr->high_dest_index
#define station_addr            		op_sv_ptr->station_addr
#define pkptr                   		op_sv_ptr->pkptr
#define ring_id                 		op_sv_ptr->ring_id
#define prio_dist_ptr           		op_sv_ptr->prio_dist_ptr
#define destination_address     		op_sv_ptr->destination_address
#define oms_aa_handle           		op_sv_ptr->oms_aa_handle

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	tr_mac_interface_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((tr_mac_interface_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void  
tr_mac_higher_layer_intf_init ()
    {  
    /** Initializes the state variables for this process model	**/
    /** and registers itself in the model-wide reigtry			**/
    FIN (tr_mac_higher_layer_intf_init ());

    /* Gets its own id */     
    my_id = op_id_self  ();
   
    /* Gets the object id of the node to which this module belongs */
    own_node_objid = op_topo_parent (my_id);
  
    /* Gets the objid of its subnet */
    subnet_objid = op_topo_parent (own_node_objid);
    
    /* Gets a handle to its process */
    own_prohandle = op_pro_self ();

    /* Gets the name of its process model */
    op_ima_obj_attr_get (my_id, "process model", proc_model_name);
  
    /* Gets a process record handle to record its process in       */
    /* the registry                                                */
    own_process_record_handle = (OmsT_Pr_Handle) oms_pr_process_register ( own_node_objid, my_id, 
                                 own_prohandle, proc_model_name);
  
    /* Sets the required attributes in the process registry */
    oms_pr_attr_set (own_process_record_handle, 
	    			"location", 	OMSC_PR_STRING, 	"mac_if",
		    		"subnet", 		OMSC_PR_OBJID, 		subnet_objid, 
			    	OPC_NIL);

    /* Stream numbers to the mac layer and from the mac layer which */
    /* which will be set in the exit execs of the wait state        */ 
    outstrm_to_mac  = OPC_INT_UNDEF; 
	instrm_from_mac = OPC_INT_UNDEF;

    FOUT;
    } 

static void
tr_gen_error (const char* msg0, const char* msg1, const char* msg2)
	{
	/** Print an error message and exit the simulation. **/
	FIN (tr_gen_error (msg0, msg1, msg2));

	op_sim_end ("Error in Token Ring interface model (tr_mac_interface):",
		msg0, msg1, msg2);

	FOUT;
	}

static void
tr_gen_warn (const char * msg0, const char * msg1, const char * msg2)
	{
	/** Print a warning message and resume. **/
	FIN (tr_gen_warn (msg0, msg1, msg2));

	op_prg_odb_print_major (
		"Warning from Token Ring interface model (tr_mac_interface):",
		msg0, msg1, msg2, OPC_NIL);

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
	void tr_mac_interface (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_tr_mac_interface_init (int * init_block_ptr);
	void _op_tr_mac_interface_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_tr_mac_interface_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_tr_mac_interface_alloc (VosT_Obtype, int);
	void _op_tr_mac_interface_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
tr_mac_interface (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (tr_mac_interface ());

		{
		/* Temporary Variables */
		List*           proc_record_handle_list_ptr;
		int             record_handle_list_size;
		OmsT_Pr_Handle  process_record_handle;
		Objid           mac_module_objid;
		Objid           mac_comp_objid;
		Objid           mac_attr_objid;
		int             intrpt_type = OPC_INT_UNDEF;
		int             intrpt_strm = OPC_INT_UNDEF;
		OpT_Int64       dest_addr;
		int             num_tries;
		double          priority;
		char			err_msg [128];
		int				low_dest_addr, high_dest_addr;
		int				integer_mac_address = OMSC_AA_NO_ATTR;
		/* End of Temporary Variables */


		FSM_ENTER ("tr_mac_interface")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (init) enter executives **/
			FSM_STATE_ENTER_UNFORCED_NOLABEL (0, "init", "tr_mac_interface [init enter execs]")
				FSM_PROFILE_SECTION_IN ("tr_mac_interface [init enter execs]", state0_enter_exec)
				{
				/** This function initializes its state variables and  			**/
				/** registers itself in the process registry.           		**/ 
				tr_mac_higher_layer_intf_init ();
				
				/* Set up an interface control information (ICI) structure to	*/
				/* communicate parameters to the MAC layer process.  We will	*/
				/* leave this ICI installed for the entire simulation.			*/
				intf_mac_req_iciptr = op_ici_create ("mac_request");
				op_ici_install (intf_mac_req_iciptr);
				
				/* Schedules a self interrrupt.								  	*/
				op_intrpt_schedule_self (op_sim_time (), 0);
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (1,"tr_mac_interface")


			/** state (init) exit executives **/
			FSM_STATE_EXIT_UNFORCED (0, "init", "tr_mac_interface [init exit execs]")


			/** state (init) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "init", "reg", "tr_0", "tr_mac_interface [init -> reg : default / ]")
				/*---------------------------------------------------------*/



			/** state (reg) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "reg", state1_enter_exec, "tr_mac_interface [reg enter execs]")
				FSM_PROFILE_SECTION_IN ("tr_mac_interface [reg enter execs]", state1_enter_exec)
				{
				/** This state waits for the mac layer to register     	**/
				/**	itself in the process registry before discovering  	**/
				/**	the mac process.								   	**/
				
				/* Schedules a self interrupt.							*/
				op_intrpt_schedule_self (op_sim_time (), 0);
				}
				FSM_PROFILE_SECTION_OUT (state1_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"tr_mac_interface")


			/** state (reg) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "reg", "tr_mac_interface [reg exit execs]")
				FSM_PROFILE_SECTION_IN ("tr_mac_interface [reg exit execs]", state1_exit_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state1_exit_exec)


			/** state (reg) transition processing **/
			FSM_TRANSIT_FORCE (5, state5_enter_exec, ;, "default", "", "reg", "wait", "tr_12", "tr_mac_interface [reg -> wait : default / ]")
				/*---------------------------------------------------------*/



			/** state (idle) enter executives **/
			FSM_STATE_ENTER_UNFORCED (2, "idle", state2_enter_exec, "tr_mac_interface [idle enter execs]")
				FSM_PROFILE_SECTION_IN ("tr_mac_interface [idle enter execs]", state2_enter_exec)
				{
				/** This state waits for a packet to arrive either from **/
				/**	another station through the mac layer or from its   **/
				/**	own station's generator. 							**/
				}
				FSM_PROFILE_SECTION_OUT (state2_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (5,"tr_mac_interface")


			/** state (idle) exit executives **/
			FSM_STATE_EXIT_UNFORCED (2, "idle", "tr_mac_interface [idle exit execs]")
				FSM_PROFILE_SECTION_IN ("tr_mac_interface [idle exit execs]", state2_exit_exec)
				{
				/* The only interrupt expected in this state is a	*/
				/* stream interrupt. It can be either from the MAC	*/
				/* layer for a packet destined for this node or		*/
				/* from the application layer for a packet destined	*/
				/* for some other node.								*/
				intrpt_type = op_intrpt_type ();
				intrpt_strm = op_intrpt_strm ();
				
				/*Get the packet from the appropriate stream        */
				pkptr = op_pk_get (intrpt_strm);
				}
				FSM_PROFILE_SECTION_OUT (state2_exit_exec)


			/** state (idle) transition processing **/
			FSM_PROFILE_SECTION_IN ("tr_mac_interface [idle trans conditions]", state2_trans_conds)
			FSM_INIT_COND (APPL_LAYER_PKT_ARRVL)
			FSM_TEST_COND (MAC_LAYER_PKT_ARRVL)
			FSM_TEST_LOGIC ("idle")
			FSM_PROFILE_SECTION_OUT (state2_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 3, state3_enter_exec, ;, "APPL_LAYER_PKT_ARRVL", "", "idle", "appl layer arrival", "tr_4", "tr_mac_interface [idle -> appl layer arrival : APPL_LAYER_PKT_ARRVL / ]")
				FSM_CASE_TRANSIT (1, 4, state4_enter_exec, ;, "MAC_LAYER_PKT_ARRVL", "", "idle", "mac layer arrival", "tr_9", "tr_mac_interface [idle -> mac layer arrival : MAC_LAYER_PKT_ARRVL / ]")
				}
				/*---------------------------------------------------------*/



			/** state (appl layer arrival) enter executives **/
			FSM_STATE_ENTER_FORCED (3, "appl layer arrival", state3_enter_exec, "tr_mac_interface [appl layer arrival enter execs]")
				FSM_PROFILE_SECTION_IN ("tr_mac_interface [appl layer arrival enter execs]", state3_enter_exec)
				{
				/** A packet arrives from this station's generator to  **/
				/**	be sent to another station. This state determines  **/
				/**	the destination of the packet and sets the 		   **/
				/**	appropriate fields in the ICI and then sends the   **/ 
				/**	packet to the intended node. 		  			   **/
				
				
				/* Choose a priority for this packet. */
				priority = op_dist_outcome (prio_dist_ptr);
				if (priority == OPC_DBL_INVALID)
					{
					tr_gen_error (
						"Unable to select priority for outgoing data packet.",
						"Call to op_dist_outcome() failed.", OPC_NIL);
					}
				
				/* Determine the destination. Don't try infinite times.					*/
				num_tries = 0;
				do	
					{
					/* Increment the try counter.  This will prevent an infinite loop.	*/
					num_tries++;
				
					/* Pick a random destination address unless the destination address	*/
					/* is already set to a specific value.								*/
					if (low_dest_index + high_dest_index > 0)
						{
						oms_aa_dest_addr_from_range_get (oms_aa_handle, &integer_mac_address, low_dest_index, high_dest_index);
						dest_addr = integer_mac_address;
						}
					else
						{
						dest_addr = destination_address;
						oms_aa_dest_addr_get (oms_aa_handle, &integer_mac_address);
						dest_addr = integer_mac_address;
						}
					} while ((dest_addr == station_addr) && (num_tries < TRY_THRESH));
				
				if (dest_addr == station_addr)
					tr_gen_error ("Unable to choose remote address.", OPC_NIL, OPC_NIL);
				
				
				if (dest_addr == OMSC_AA_UNINIT_ADDR)
					{
					/* No valid destination found */
					op_pk_destroy (pkptr);
					}
					
				else
					{
					/* Set this information in the interface control	*/
					/* information to be sent to the MAC layer.			*/
					if (op_ici_attr_set_int64 (intf_mac_req_iciptr, "dest_addr", dest_addr)
						== OPC_COMPCODE_FAILURE)
						{
						tr_gen_error ("Unable to set destination address in ICI.",
							OPC_NIL, OPC_NIL);
						}
				
					/* Set priority in the ICI. */
					if (op_ici_attr_set (intf_mac_req_iciptr, "pri", (int) priority)
						== OPC_COMPCODE_FAILURE)
						{
						tr_gen_error ("Unable to set priority field in ICI.",
							OPC_NIL, OPC_NIL); 
						}
				
					/* Send the packet to the lower layer */
					op_pk_send (pkptr, outstrm_to_mac);
					}
				}
				FSM_PROFILE_SECTION_OUT (state3_enter_exec)

			/** state (appl layer arrival) exit executives **/
			FSM_STATE_EXIT_FORCED (3, "appl layer arrival", "tr_mac_interface [appl layer arrival exit execs]")


			/** state (appl layer arrival) transition processing **/
			FSM_TRANSIT_FORCE (2, state2_enter_exec, ;, "default", "", "appl layer arrival", "idle", "tr_5", "tr_mac_interface [appl layer arrival -> idle : default / ]")
				/*---------------------------------------------------------*/



			/** state (mac layer arrival) enter executives **/
			FSM_STATE_ENTER_FORCED (4, "mac layer arrival", state4_enter_exec, "tr_mac_interface [mac layer arrival enter execs]")
				FSM_PROFILE_SECTION_IN ("tr_mac_interface [mac layer arrival enter execs]", state4_enter_exec)
				{
				/* A packet arrived from the MAC layer. Since the MAC	*/
				/* layer would have forwarded this only if it were		*/
				/* destined for this node, forward this packet to the	*/
				/* sink module.											*/
				op_pk_send (pkptr, 0);
				}
				FSM_PROFILE_SECTION_OUT (state4_enter_exec)

			/** state (mac layer arrival) exit executives **/
			FSM_STATE_EXIT_FORCED (4, "mac layer arrival", "tr_mac_interface [mac layer arrival exit execs]")


			/** state (mac layer arrival) transition processing **/
			FSM_TRANSIT_FORCE (2, state2_enter_exec, ;, "default", "", "mac layer arrival", "idle", "tr_10", "tr_mac_interface [mac layer arrival -> idle : default / ]")
				/*---------------------------------------------------------*/



			/** state (wait) enter executives **/
			FSM_STATE_ENTER_UNFORCED (5, "wait", state5_enter_exec, "tr_mac_interface [wait enter execs]")
				FSM_PROFILE_SECTION_IN ("tr_mac_interface [wait enter execs]", state5_enter_exec)
				{
				/**  This state waits for the final address assignment of the	**/
				/**  neighbor MAC module before reading that value, and waits	**/
				/**  for the mac_interface module of all the stations on the	**/
				/**  ring to register the ring ID so that it can build a valid	**/
				/**  list of destination addresses on the ring.					**/
				
				/* Schedules a self interrupt.								    */
				op_intrpt_schedule_self (op_sim_time (), 0);
				}
				FSM_PROFILE_SECTION_OUT (state5_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (11,"tr_mac_interface")


			/** state (wait) exit executives **/
			FSM_STATE_EXIT_UNFORCED (5, "wait", "tr_mac_interface [wait exit execs]")
				FSM_PROFILE_SECTION_IN ("tr_mac_interface [wait exit execs]", state5_exit_exec)
				{
				/**	This state discovers the mac process to obtain the mac	**/
				/**	address, ring id and the stream id's that connect the	**/
				/**	interface module to the mac module.						**/ 
				
				/* Obtain the MAC layer information for the local MAC	*/
				/* process from the model-wide registry.				*/
				proc_record_handle_list_ptr = op_prg_list_create ();
				oms_pr_process_discover (my_id, proc_record_handle_list_ptr,
					"node objid",   OMSC_PR_OBJID,      own_node_objid,  
				 	"protocol", 	OMSC_PR_STRING,		"mac",
					OPC_NIL);
				
				/* If the MAC process registered itself, then there	*/
				/* must be a valid match							*/
				record_handle_list_size = op_prg_list_size (proc_record_handle_list_ptr);
				if (record_handle_list_size != 1)
					{
					/* An error should be created if there are more	*/
					/* than one TR-MAC process in the local node,	*/
					/* or if no match is found.						*/
					tr_gen_error("Error: Either zero or several Token Ring MAC processes found in the interface", OPC_NIL, OPC_NIL);
					}
				else
					{
					/*	Obtain a handle on the process record.	*/
					process_record_handle = (OmsT_Pr_Handle) op_prg_list_access (proc_record_handle_list_ptr, OPC_LISTPOS_HEAD);
				
					/* Obtain the module objid for the Token Ring MAC module. 		*/
					oms_pr_attr_get (process_record_handle, "module objid", OMSC_PR_OBJID, &mac_module_objid); 
				 
									 
					/* Obtain the module MAC attribute id 		*/
					op_ima_obj_attr_get (mac_module_objid, "MAC Parameters", &mac_comp_objid); 
					mac_attr_objid = op_topo_child(mac_comp_objid, OPC_OBJTYPE_GENERIC, 0);
				
				    /* Obtain the address of the mac module.	*/
				    op_ima_obj_attr_get (mac_attr_objid, "Address", &integer_mac_address);
					station_addr = integer_mac_address;
				
					/* Obtain the handle to auto address pool used by the MAC module.	*/
					oms_pr_attr_get (process_record_handle, "auto address handle", OMSC_PR_POINTER, &oms_aa_handle);
				
					/* Obtain the ring ID and set it in the model-wide		*/
					/* process registry.									*/
					op_ima_obj_attr_get (mac_attr_objid, "Ring ID", &ring_id);
					oms_pr_attr_set (own_process_record_handle, "Ring ID", OMSC_PR_OBJID, ring_id, OPC_NIL);
				
					/* Obtain the stream numbers connected to and from the	*/
					/* Token Ring MAC layer process.								*/
					oms_tan_neighbor_streams_find (my_id, mac_module_objid, &instrm_from_mac, &outstrm_to_mac);
				    }
				
				/* Determine address range for destination assignment. */
				if ((op_ima_obj_attr_get (my_id, "low dest address", &low_dest_addr)
						== OPC_COMPCODE_FAILURE) ||
					(op_ima_obj_attr_get (my_id, "high dest address", &high_dest_addr)
						== OPC_COMPCODE_FAILURE))
					{
					tr_gen_error ("Unable to read destination address range.", OPC_NIL, OPC_NIL);
					}
				
				/* If any single address is specified as broadcast, indicate this as an error */
				/* Both the low and high destination addresses together can be specified as broadcast */
				if (((low_dest_addr == -1) && (high_dest_addr != -1)) || 
					((high_dest_addr == -1) && (low_dest_addr != -1)))
					{
					tr_gen_error ("Both the Lowest and Highest Destination addresses must be specified as Broadcast", "Any one attribute cannot be Broadcast", OPC_NIL);
					}
				
				/* Check whether highest destination address is not lower than the lowest destination 		*/
				/* address (also check it is not a broadcast address or MAX_DEST_ADDR).						*/
				if ((high_dest_addr < low_dest_addr) && (high_dest_addr >= 0))
					{
				    tr_gen_warn ("Specified lowest destination address is greater than specified highest destination address.",
						"Setting the lowest destination address to Minimum Dest Address, and the highest to Maximum Dest Address.", OPC_NIL);
				    /* If so, then set the lowest destination address to the minimum destination address	*/
					/* and the highest destination address to the highest destination address.  */
				    low_dest_addr  = MIN_DEST_ADDR;
					high_dest_addr = MAX_DEST_ADDR;    
				    }
				
				/* Determine our destination or destination range. Start by initializing the	*/
				/* range indices, which are used if a range is specified.						*/
				low_dest_index  = OMSC_AA_UNINIT_ADDR;
				high_dest_index = OMSC_AA_UNINIT_ADDR;
				if ((low_dest_addr == MIN_DEST_ADDR) && (high_dest_addr == MAX_DEST_ADDR))
					{
					/* We randomly pick our destination from universal address set.				*/
					destination_address = OMSC_AA_AUTO_ASSIGN;
					}
				else if (low_dest_addr == high_dest_addr)
					{
					/* We have a unique destination address specified. Check its validity.		*/
					if (low_dest_addr == -1)
						destination_address = OMSC_AA_BROADCAST;
				    else if (oms_aa_dest_addr_check (oms_aa_handle, low_dest_addr) == OPC_TRUE)
						destination_address = low_dest_addr;
					else
						{
						sprintf (err_msg, "%d", low_dest_addr); 
						tr_gen_error ("Invalid destination MAC address.", "No MAC was found with the address:", err_msg);
						}
					}
				else
					{
					/* We randomly pick our destination addresses from a subset of the			*/
					/* universal address set. Determine the lower and upper indices of this		*/
					/* subset in the global address array.										*/
					if (low_dest_addr == MIN_DEST_ADDR)
						low_dest_index = 0;
					else
						{
						low_dest_index = oms_aa_address_find (oms_aa_handle, low_dest_addr);
				
						/* Check validity of the lower bound.									*/
						if (low_dest_index < 0)
							{
							sprintf (err_msg, "%d", low_dest_addr); 
							tr_gen_error ("Invalid destination MAC address.", "No MAC was found with the address:", err_msg);
							}
				        else if (oms_aa_dest_addr_check (oms_aa_handle, low_dest_addr) == OPC_FALSE)
							{
							sprintf (err_msg, "MAC address specified as the lowest destination address (%d)", low_dest_addr); 
							tr_gen_error (err_msg, "is not configured as a valid destination address.", 
										  "Most probably that MAC belongs to a switch or bridge node.");
							}
						}
				
					/* Now determine the upper bound.											*/
					if (high_dest_addr == MAX_DEST_ADDR)
						high_dest_index = oms_aa_max_addr_index_get (oms_aa_handle);
					else
						{
						high_dest_index = oms_aa_address_find (oms_aa_handle, high_dest_addr);
				
						/* Check validity of the upper bound.									*/
						if (high_dest_index < 0)
							{
							sprintf (err_msg, "%d", high_dest_addr); 
							tr_gen_error ("Invalid destination MAC address.", "No MAC was found with the address:", err_msg);
							}
				        else if (oms_aa_dest_addr_check (oms_aa_handle, high_dest_addr) == OPC_FALSE)
							{
							sprintf (err_msg, "MAC address specified as the highest destination address (%d)", high_dest_addr); 
							tr_gen_error (err_msg, "is not configured as a valid destination address.", 
											"Most probably that MAC belongs to a switch or bridge node.");
							}
						}
					}
				           
				/* Set up a distribution for generation of priorities. 							*/
				prio_dist_ptr = op_dist_load ("uniform_int", TR_LOW_PRIO, TR_HIGH_PRIO);
				if (prio_dist_ptr == OPC_NIL)
					{
					tr_gen_error ("Unable to load uniform distribution for priority generation.", OPC_NIL, OPC_NIL);
					}
				}
				FSM_PROFILE_SECTION_OUT (state5_exit_exec)


			/** state (wait) transition processing **/
			FSM_TRANSIT_FORCE (2, state2_enter_exec, ;, "default", "", "wait", "idle", "tr_13", "tr_mac_interface [wait -> idle : default / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"tr_mac_interface")
		}
	}




void
_op_tr_mac_interface_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_tr_mac_interface_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_tr_mac_interface_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_tr_mac_interface_svar function. */
#undef my_id
#undef own_node_objid
#undef subnet_objid
#undef own_prohandle
#undef proc_model_name
#undef own_process_record_handle
#undef outstrm_to_mac
#undef instrm_from_mac
#undef intf_mac_req_iciptr
#undef low_dest_index
#undef high_dest_index
#undef station_addr
#undef pkptr
#undef ring_id
#undef prio_dist_ptr
#undef destination_address
#undef oms_aa_handle

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_tr_mac_interface_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_tr_mac_interface_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (tr_mac_interface)",
		sizeof (tr_mac_interface_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_tr_mac_interface_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	tr_mac_interface_state * ptr;
	FIN_MT (_op_tr_mac_interface_alloc (obtype))

	ptr = (tr_mac_interface_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "tr_mac_interface [init enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_tr_mac_interface_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	tr_mac_interface_state		*prs_ptr;

	FIN_MT (_op_tr_mac_interface_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (tr_mac_interface_state *)gen_ptr;

	if (strcmp ("my_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_id);
		FOUT
		}
	if (strcmp ("own_node_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->own_node_objid);
		FOUT
		}
	if (strcmp ("subnet_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->subnet_objid);
		FOUT
		}
	if (strcmp ("own_prohandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->own_prohandle);
		FOUT
		}
	if (strcmp ("proc_model_name" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->proc_model_name);
		FOUT
		}
	if (strcmp ("own_process_record_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->own_process_record_handle);
		FOUT
		}
	if (strcmp ("outstrm_to_mac" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->outstrm_to_mac);
		FOUT
		}
	if (strcmp ("instrm_from_mac" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->instrm_from_mac);
		FOUT
		}
	if (strcmp ("intf_mac_req_iciptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->intf_mac_req_iciptr);
		FOUT
		}
	if (strcmp ("low_dest_index" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->low_dest_index);
		FOUT
		}
	if (strcmp ("high_dest_index" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->high_dest_index);
		FOUT
		}
	if (strcmp ("station_addr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->station_addr);
		FOUT
		}
	if (strcmp ("pkptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->pkptr);
		FOUT
		}
	if (strcmp ("ring_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ring_id);
		FOUT
		}
	if (strcmp ("prio_dist_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->prio_dist_ptr);
		FOUT
		}
	if (strcmp ("destination_address" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->destination_address);
		FOUT
		}
	if (strcmp ("oms_aa_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->oms_aa_handle);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

