/* PROVENANCE: the reference's own process model fddi/fddi_mac_interface.pr.m, OPNET Modeler 14.5 standard model
 * library, turned into its C form by the reference's own tool in the reference VM on 2026-12-22:
 *   op_mko.exe -type pr -m fddi_mac_interface -mod_dirs C:\Users\Docker\nlgen_pr
 * (33554 bytes, 881 lines as generated; sha256 2b8876bab530d673d316b99cda783c2e559a3456b035ac3a1e6ee2d57456058d).
 * The installation ships this model as a .pr.m only. Manifest row: model `fddi_mac_interface` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum; eight
 * models that DO ship a .pr.c were regenerated the same way and each differs from the shipped
 * file in the stamp line only. Not our work. Used under the permission recorded in
 * sim/CONTRACT.md. Changes: this header; CR removed.
 */
/* Process model C form file: fddi_mac_interface.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char fddi_mac_interface_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2AFA32 6B2AFA32 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

/* Include the required external files	*/
#include "fddi_addr_resolve_sup_v4.h"
#include "oms_pr.h"
#include "oms_tan.h"
#include "oms_auto_addr_support.h"

/* Defines the default maximum and minimum values	*/
/* for the  destination address						*/
#define MAX_DEST_ADDR			-2
#define MIN_DEST_ADDR			-2

/* Define maximum number of attempts to	*/
/* find a destination address.			*/
#define	TRY_THRESH				1024

/* Define possible service classes for frames. */
#define FDDI_SVC_ASYNC			0
#define FDDI_SVC_SYNC			1

/* Define token classes. */
#define FDDI_TK_NONRESTRICTED	0
#define FDDI_TK_RESTRICTED		1

/* Definition for the transition conditions	*/
#define MAC_LAYER_PKT_ARRVL (intrpt_type == OPC_INTRPT_STRM  && intrpt_strm == instrm_from_mac)
#define APPL_LAYER_PKT_ARRVL (intrpt_type == OPC_INTRPT_STRM && intrpt_strm != instrm_from_mac)

/* Definitions of the local functions for this process */
static void			fddi_mac_higher_layer_intf_init ();
static void         fddi_gen_error (const char* msg0, const char* msg1, const char* msg2);
static void         fddi_gen_warn (const char* msg0, const char* msg1, const char* msg2);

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
	double	                 		async_mix                                       ;	/* Portion of asynchronous traffic generated */
	OpT_Int64	              		destination_address                             ;	/* Destination address associated with the packets that are */
	                        		                                                	/* forwarded to the lower layer by this process.            */
	OmsT_Aa_Address_Handle	 		oms_aa_handle                                   ;	/* Auto-address assignment handle. Used while      */
	                        		                                                	/* auto-address and destination address selection. */
	Objid	                  		mac_comp_objid                                  ;	/* A compound variable to store all ethernet mac parameters */
	                        		                                                	/* pertaining to one fddi interface                         */
	Objid	                  		mac_attr_objid                                  ;	/* The objid that corresponds to fddi mac parameters */
	} fddi_mac_interface_state;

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
#define async_mix               		op_sv_ptr->async_mix
#define destination_address     		op_sv_ptr->destination_address
#define oms_aa_handle           		op_sv_ptr->oms_aa_handle
#define mac_comp_objid          		op_sv_ptr->mac_comp_objid
#define mac_attr_objid          		op_sv_ptr->mac_attr_objid

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	fddi_mac_interface_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((fddi_mac_interface_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void  
fddi_mac_higher_layer_intf_init ()
    {  
    /** Initializes the state variables for this process model	**/
    /** and registers itself in the model-wide reigtry			**/
    FIN(fddi_mac_higher_layer_intf_init ());

    /* Gets its own id	*/     
    my_id = op_id_self  ();
   
    /* Gets the object id of the node to which this module belongs */
    own_node_objid 	=   op_topo_parent (my_id);
  
    /* Gets the objid of its subnet	*/
    subnet_objid 	=   op_topo_parent (own_node_objid);
    
    /* Gets a handle to its process	*/
    own_prohandle	=   op_pro_self ();

    /* Gets the name of its process model	*/
    op_ima_obj_attr_get (my_id, "process model", proc_model_name);
  
    /* Gets a process record handle to record its process in	*/
    /* the regisrty                                             */
    own_process_record_handle = (OmsT_Pr_Handle) oms_pr_process_register ( own_node_objid, my_id, 
                                 own_prohandle, proc_model_name);
  
    /* Sets the required attributes in the process registry	*/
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
fddi_gen_error (const char* msg0, const char* msg1, const char* msg2)
	{
	/** Print an error message and exit the simulation. **/
	FIN (fddi_gen_error (msg0, msg1, msg2));

	op_sim_end ("Error in FDDI interface model (fddi_mac_interface):",
		msg0, msg1, msg2);

	FOUT;
	}

static void
fddi_gen_warn (const char * msg0, const char * msg1, const char * msg2)
	{
	/** Print a warning message and resume. **/
	FIN (fddi_gen_warn (msg0, msg1, msg2));

	op_prg_odb_print_major (
		"Warning from FDDI interface model (fddi_mac_interface):",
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
	void fddi_mac_interface (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_fddi_mac_interface_init (int * init_block_ptr);
	void _op_fddi_mac_interface_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_fddi_mac_interface_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_fddi_mac_interface_alloc (VosT_Obtype, int);
	void _op_fddi_mac_interface_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
fddi_mac_interface (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (fddi_mac_interface ());

		{
		/* Temporary Variables */
		List*           proc_record_handle_list_ptr;
		int             record_handle_list_size;
		OmsT_Pr_Handle  process_record_handle;
		Objid           mac_module_objid;
		int             intrpt_type = OPC_INT_UNDEF;
		int             intrpt_strm = OPC_INT_UNDEF;
		OpT_Int64      	dest_addr;
		int             num_tries;
		double          dval;
		int             svc_type;
		char			err_msg [128];
		int				low_dest_addr, high_dest_addr;
		int				integer_station_addr = OMSC_AA_NO_ATTR;
		/* End of Temporary Variables */


		FSM_ENTER ("fddi_mac_interface")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (init) enter executives **/
			FSM_STATE_ENTER_UNFORCED_NOLABEL (0, "init", "fddi_mac_interface [init enter execs]")
				FSM_PROFILE_SECTION_IN ("fddi_mac_interface [init enter execs]", state0_enter_exec)
				{
				/* This function initializes its state variables and  */
				/* registers itself in the process registry           */ 
				fddi_mac_higher_layer_intf_init ();
				
				/* Set up an interface control information (ICI) structure to	*/
				/* communicate parameters to the MAC layer process.  We will	*/
				/* leave this ICI installed for the entire simulation.			*/
				intf_mac_req_iciptr = op_ici_create ("mac_request");
				op_ici_install (intf_mac_req_iciptr);
				
				/* Schedules a self interrrupt  */
				op_intrpt_schedule_self (op_sim_time (), 0);
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (1,"fddi_mac_interface")


			/** state (init) exit executives **/
			FSM_STATE_EXIT_UNFORCED (0, "init", "fddi_mac_interface [init exit execs]")


			/** state (init) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "init", "reg", "tr_0", "fddi_mac_interface [init -> reg : default / ]")
				/*---------------------------------------------------------*/



			/** state (reg) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "reg", state1_enter_exec, "fddi_mac_interface [reg enter execs]")
				FSM_PROFILE_SECTION_IN ("fddi_mac_interface [reg enter execs]", state1_enter_exec)
				{
				/** This state waits for the mac layer to register     **/
				/**	itself in the process registry before discovering  **/
				/**	the mac process.								   **/
				
				/* Schedules a self interrupt.						    */
				op_intrpt_schedule_self (op_sim_time (), 0);
				}
				FSM_PROFILE_SECTION_OUT (state1_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"fddi_mac_interface")


			/** state (reg) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "reg", "fddi_mac_interface [reg exit execs]")
				FSM_PROFILE_SECTION_IN ("fddi_mac_interface [reg exit execs]", state1_exit_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state1_exit_exec)


			/** state (reg) transition processing **/
			FSM_TRANSIT_FORCE (5, state5_enter_exec, ;, "default", "", "reg", "wait", "tr_12", "fddi_mac_interface [reg -> wait : default / ]")
				/*---------------------------------------------------------*/



			/** state (idle) enter executives **/
			FSM_STATE_ENTER_UNFORCED (2, "idle", state2_enter_exec, "fddi_mac_interface [idle enter execs]")
				FSM_PROFILE_SECTION_IN ("fddi_mac_interface [idle enter execs]", state2_enter_exec)
				{
				/** This state waits for a packet to arrive either from **/
				/**	another station through the mac layer or from its   **/
				/**	generator. 											**/
				}
				FSM_PROFILE_SECTION_OUT (state2_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (5,"fddi_mac_interface")


			/** state (idle) exit executives **/
			FSM_STATE_EXIT_UNFORCED (2, "idle", "fddi_mac_interface [idle exit execs]")
				FSM_PROFILE_SECTION_IN ("fddi_mac_interface [idle exit execs]", state2_exit_exec)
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
			FSM_PROFILE_SECTION_IN ("fddi_mac_interface [idle trans conditions]", state2_trans_conds)
			FSM_INIT_COND (APPL_LAYER_PKT_ARRVL)
			FSM_TEST_COND (MAC_LAYER_PKT_ARRVL)
			FSM_TEST_LOGIC ("idle")
			FSM_PROFILE_SECTION_OUT (state2_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 3, state3_enter_exec, ;, "APPL_LAYER_PKT_ARRVL", "", "idle", "appl layer arrival", "tr_4", "fddi_mac_interface [idle -> appl layer arrival : APPL_LAYER_PKT_ARRVL / ]")
				FSM_CASE_TRANSIT (1, 4, state4_enter_exec, ;, "MAC_LAYER_PKT_ARRVL", "", "idle", "mac layer arrival", "tr_9", "fddi_mac_interface [idle -> mac layer arrival : MAC_LAYER_PKT_ARRVL / ]")
				}
				/*---------------------------------------------------------*/



			/** state (appl layer arrival) enter executives **/
			FSM_STATE_ENTER_FORCED (3, "appl layer arrival", state3_enter_exec, "fddi_mac_interface [appl layer arrival enter execs]")
				FSM_PROFILE_SECTION_IN ("fddi_mac_interface [appl layer arrival enter execs]", state3_enter_exec)
				{
				/** A packet arrives from this station's generator to  **/
				/**	be sent to another station. This state determines  **/
				/**	the destination of the packet and sets the 		   **/
				/**	appropriate fields in the ICI and then sends the   **/ 
				/**	packet to the intended node. 		  			   **/
				
				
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
						oms_aa_dest_addr_from_range_get (oms_aa_handle, &integer_station_addr, low_dest_index, high_dest_index);
						dest_addr = integer_station_addr;
						}
					else
						{
						integer_station_addr = (int) destination_address;
						oms_aa_dest_addr_get (oms_aa_handle, &integer_station_addr);
						dest_addr = integer_station_addr;
						}
					} while ((dest_addr == station_addr) && (num_tries < TRY_THRESH));
				
				if (dest_addr == station_addr)
					fddi_gen_error ("Unable to choose remote address.", OPC_NIL, OPC_NIL);
				
				if (dest_addr == OMSC_AA_UNINIT_ADDR)
					{
					/* No valid destination found */
					op_pk_destroy (pkptr);
					}
				else
					{
					/* Set this information in the interface control	*/
					/* information to be sent to the MAC layer.			*/
					if (op_ici_attr_set_int64 (intf_mac_req_iciptr, "dest_addr", dest_addr) == OPC_COMPCODE_FAILURE)
						fddi_gen_error ("Unable to set destination address in ICI", OPC_NIL, OPC_NIL);
				
					/* Assign the service class. */
					dval = op_dist_uniform (1.0);
					if (dval == OPC_DBL_INVALID)
						{
						fddi_gen_error ("Uniform distribution returned invalid value.",
							OPC_NIL, OPC_NIL);
						}
				
					if (dval <= async_mix)
						svc_type = FDDI_SVC_ASYNC;
					else
						svc_type = FDDI_SVC_SYNC;
				
					if (op_ici_attr_set (intf_mac_req_iciptr, "svc_class", svc_type) == OPC_COMPCODE_FAILURE)
						fddi_gen_error ("Unable to set service class field in ICI.", OPC_NIL, OPC_NIL);
				
					/* Request only nonrestricted tokens after transmission. */
					if (op_ici_attr_set (intf_mac_req_iciptr, "tk_class", FDDI_TK_NONRESTRICTED)
						== OPC_COMPCODE_FAILURE)
						fddi_gen_error ("Unable to set token class field in ICI.", OPC_NIL, OPC_NIL);
				
					/* Always use priority 0. */
					if (op_ici_attr_set (intf_mac_req_iciptr, "pri", 0) == OPC_COMPCODE_FAILURE)
						fddi_gen_error ("Unable to set priority field in ICI.", OPC_NIL, OPC_NIL);
					
					/* Send the packet to the lower layer */
					op_pk_send (pkptr, outstrm_to_mac);
					}
				}
				FSM_PROFILE_SECTION_OUT (state3_enter_exec)

			/** state (appl layer arrival) exit executives **/
			FSM_STATE_EXIT_FORCED (3, "appl layer arrival", "fddi_mac_interface [appl layer arrival exit execs]")


			/** state (appl layer arrival) transition processing **/
			FSM_TRANSIT_FORCE (2, state2_enter_exec, ;, "default", "", "appl layer arrival", "idle", "tr_5", "fddi_mac_interface [appl layer arrival -> idle : default / ]")
				/*---------------------------------------------------------*/



			/** state (mac layer arrival) enter executives **/
			FSM_STATE_ENTER_FORCED (4, "mac layer arrival", state4_enter_exec, "fddi_mac_interface [mac layer arrival enter execs]")
				FSM_PROFILE_SECTION_IN ("fddi_mac_interface [mac layer arrival enter execs]", state4_enter_exec)
				{
				/* A packet arrived from the MAC layer. Since the MAC	*/
				/* layer would have forwarded this only if it were		*/
				/* destined for this node, forward this packet to the	*/
				/* higher layer.										*/
				op_pk_send (pkptr, 0);
				}
				FSM_PROFILE_SECTION_OUT (state4_enter_exec)

			/** state (mac layer arrival) exit executives **/
			FSM_STATE_EXIT_FORCED (4, "mac layer arrival", "fddi_mac_interface [mac layer arrival exit execs]")


			/** state (mac layer arrival) transition processing **/
			FSM_TRANSIT_FORCE (2, state2_enter_exec, ;, "default", "", "mac layer arrival", "idle", "tr_10", "fddi_mac_interface [mac layer arrival -> idle : default / ]")
				/*---------------------------------------------------------*/



			/** state (wait) enter executives **/
			FSM_STATE_ENTER_UNFORCED (5, "wait", state5_enter_exec, "fddi_mac_interface [wait enter execs]")
				FSM_PROFILE_SECTION_IN ("fddi_mac_interface [wait enter execs]", state5_enter_exec)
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
			FSM_EXIT (11,"fddi_mac_interface")


			/** state (wait) exit executives **/
			FSM_STATE_EXIT_UNFORCED (5, "wait", "fddi_mac_interface [wait exit execs]")
				FSM_PROFILE_SECTION_IN ("fddi_mac_interface [wait exit execs]", state5_exit_exec)
				{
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
					/* than one FDDI-MAC process in the local node,	*/
					/* or if no match is found.						*/
					fddi_gen_error("Error: either zero or several FDDI MAC processes found in the interface", OPC_NIL, OPC_NIL);
					}
				else
					{
					/*	Obtain a handle on the process record.	*/
					process_record_handle = (OmsT_Pr_Handle) op_prg_list_access (proc_record_handle_list_ptr, OPC_LISTPOS_HEAD);
				
					/* Obtain the module objid for the FDDI MAC module.	*/
					oms_pr_attr_get (process_record_handle, "module objid", OMSC_PR_OBJID, &mac_module_objid); 
				 
					/* Obtain the module MAC attribute id 		*/
					op_ima_obj_attr_get (mac_module_objid, "MAC Parameters",&mac_comp_objid); 
					mac_attr_objid = op_topo_child(mac_comp_objid, OPC_OBJTYPE_GENERIC, 0);
							
				    /* Obtain the address of the mac module */
				    op_ima_obj_attr_get (mac_attr_objid, "Address", &integer_station_addr);
					station_addr = integer_station_addr;
				
					/* Obtain the handle to auto address pool used by the MAC module.	*/
					oms_pr_attr_get (process_record_handle, "auto address handle", OMSC_PR_POINTER, &oms_aa_handle);
				
					/* Obtain the ring ID and set it in the model-wide		*/
					/* process registry.									*/
					op_ima_obj_attr_get (mac_attr_objid, "Ring ID", &ring_id);
					oms_pr_attr_set (own_process_record_handle, "Ring ID", OMSC_PR_OBJID, ring_id, OPC_NIL);
				
					/* Determine the mix of asynchronous and synchronous	*/
					/* traffic.	 This is expressed as the proportion of		*/
					/* asynchronous traffic, i.e., a value of 1.0 indicates	*/
					/* that all produced traffic shall be asynchronous.		*/
					if (op_ima_obj_attr_get (my_id, "async mix", &async_mix) == OPC_COMPCODE_FAILURE)
						{
						fddi_gen_error ("Unable to read async/sync mix attribute.", OPC_NIL, OPC_NIL);
						}
				
					/* Obtain the stream numbers connected to and from the	*/
					/* FDDI MAC layer process.								*/
					oms_tan_neighbor_streams_find (my_id, mac_module_objid, &instrm_from_mac, &outstrm_to_mac);
				    }
				
				/* Determine address range for destination assignment. */
				if ((op_ima_obj_attr_get (my_id, "low dest address",  &low_dest_addr)  == OPC_COMPCODE_FAILURE) ||
					(op_ima_obj_attr_get (my_id, "high dest address", &high_dest_addr) == OPC_COMPCODE_FAILURE))
					{
					fddi_gen_error ("Unable to read destination address range.", OPC_NIL, OPC_NIL);
					}
				
				/* If any single address is specified as broadcst, indicate this as an error 			*/
				/* Both the low and high destination addresses together can be specified as broadcast 	*/
				if (((low_dest_addr == -1) && (high_dest_addr != -1)) || 
					((high_dest_addr == -1) && (low_dest_addr != -1)))
					{
					fddi_gen_error ("Both the Lowest and Highest Destination addresses must be specified as Broadcast", "Any one attribute cannot be Broadcast", OPC_NIL);
					}
				
				/* Check whether highest destination address is not lower than the lowest destination 		*/
				/* address (also check it is not a broadcast address or MAX_DEST_ADDR).						*/
				if ((high_dest_addr < low_dest_addr) && (high_dest_addr >= 0))
					{
				    fddi_gen_warn ("Specified lowest destination address is greater than specified highest destination address.",
						"Setting the lowest destination address to Minimum Dest Address, and the highest to Maximum Dest Address.", OPC_NIL);
				
				    /* If so, then set the lowest destination address to the minimum destination address	*/
					/* and the highest destination address to the highest destination address.  			*/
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
						fddi_gen_error ("Invalid destination MAC address.", "No MAC was found with the address:", err_msg);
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
							fddi_gen_error ("Invalid destination MAC address.", "No MAC was found with the address:", err_msg);
							}
				        else if (oms_aa_dest_addr_check (oms_aa_handle, low_dest_addr) == OPC_FALSE)
							{
							sprintf (err_msg, "MAC address specified as the lowest destination address (%d)", low_dest_addr); 
							fddi_gen_error (err_msg, "is not configured as a valid destination address.", 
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
							fddi_gen_error ("Invalid destination MAC address.", "No MAC was found with the address:", err_msg);
							}
				        else if (oms_aa_dest_addr_check (oms_aa_handle, high_dest_addr) == OPC_FALSE)
							{
							sprintf (err_msg, "MAC address specified as the highest destination address (%d)", high_dest_addr); 
							fddi_gen_error (err_msg, "is not configured as a valid destination address.", 
											"Most probably that MAC belongs to a switch or bridge node.");
							}
						}
					}
				}
				FSM_PROFILE_SECTION_OUT (state5_exit_exec)


			/** state (wait) transition processing **/
			FSM_TRANSIT_FORCE (2, state2_enter_exec, ;, "default", "", "wait", "idle", "tr_13", "fddi_mac_interface [wait -> idle : default / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"fddi_mac_interface")
		}
	}




void
_op_fddi_mac_interface_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_fddi_mac_interface_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_fddi_mac_interface_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_fddi_mac_interface_svar function. */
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
#undef async_mix
#undef destination_address
#undef oms_aa_handle
#undef mac_comp_objid
#undef mac_attr_objid

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_fddi_mac_interface_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_fddi_mac_interface_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (fddi_mac_interface)",
		sizeof (fddi_mac_interface_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_fddi_mac_interface_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	fddi_mac_interface_state * ptr;
	FIN_MT (_op_fddi_mac_interface_alloc (obtype))

	ptr = (fddi_mac_interface_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "fddi_mac_interface [init enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_fddi_mac_interface_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	fddi_mac_interface_state		*prs_ptr;

	FIN_MT (_op_fddi_mac_interface_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (fddi_mac_interface_state *)gen_ptr;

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
	if (strcmp ("async_mix" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->async_mix);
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
	if (strcmp ("mac_comp_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->mac_comp_objid);
		FOUT
		}
	if (strcmp ("mac_attr_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->mac_attr_objid);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

