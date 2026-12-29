/* PROVENANCE: the reference's own process model utilities/oms/oms_mux_demux_mac_interface.pr.m, OPNET Modeler 14.5 standard model
 * library, turned into its C form by the reference's own tool in the reference VM:
 *   op_mko.exe -type pr -m oms_mux_demux_mac_interface -mod_dirs C:\Users\Docker\nlgen_pr
 * (26128 bytes, 728 lines as generated; sha256 372e7533ed0d76b56a8f2d0a3ae072b47b56d1c3b7a260512fa1a70ae67102db).
 * The installation ships this model as a .pr.m only. Manifest row: model `oms_mux_demux_mac_interface` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum.
 * Not our work. Used under the permission recorded in sim/CONTRACT.md. Taken in by the bulk
 * import (sim/tools/opnet/bulk_import.py, sim/docs/bulk-import.md). Changes: this header; CR
 * removed.
 */
/* Process model C form file: oms_mux_demux_mac_interface.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char oms_mux_demux_mac_interface_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2AFA54 6B2AFA54 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

/***** Header file declarations. *****/
#include "oms_auto_addr_support.h"
#include "oms_tan.h"
#include "oms_pr.h"
#include "oms_mux_demux_mac_support.h"

/***** Transition macros ******/
#define MAC_LAYER_PKT_ARVL	(intrpt_type == OPC_INTRPT_STRM && intrpt_strm != instrm_from_hl)
#define APPL_LAYER_PKT_ARVL	(intrpt_type == OPC_INTRPT_STRM && intrpt_strm == instrm_from_hl)
#define MAC_MUX_DEMUX_CMD	(intrpt_type == OPC_INTRPT_REMOTE)

/***** Constants	******/ 	
#define MAC_BROADCAST		-1
#define TO_ARP_STREAM_INDEX 0


/***** Local function prototypes ******/
static void				oms_mux_demux_sv_init (void);
static void				oms_mux_demux_register (void);
static OmsT_Mux_Demux_User_Info*	oms_mux_demux_user_record_create (InetT_Address* user_ip_addr_ptr, OpT_Int64 user_mac_addr, int user_sector_out_stream_index);
static void				oms_mux_demux_user_record_add_update_by_mac_addr (InetT_Address* user_ip_addr_ptr, OpT_Int64 user_mac_addr, int out_stream_index);
static void				oms_mux_demux_user_record_remove_by_mac_addr (OpT_Int64 user_mac_addr, int out_stream_index);
static int				oms_mux_demux_user_mac_stream_index_find_by_mac_addr (OpT_Int64 user_mac_addr);
static int				oms_mux_demux_user_mac_stream_index_find_by_ip_addr (InetT_Address* user_ip_addr_ptr);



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
	Objid	                  		my_objid                                        ;	/* Object identifier of the surrounding module. */
	Objid	                  		my_node_objid                                   ;	/* Object identifier of the surrounding node. */
	int	                    		instrm_from_hl                                  ;	/* Stream index of the packet stream coming from higher layers. */
	int	                    		outstrm_to_hl                                   ;	/* Stream index of the packet stream going to higher layers. */
	Ici*	                   		wimax_mac_req_iciptr                            ;	/* Interface control information needed to indicate */
	                        		                                                	/* to the MAC of the destination to which packet    */
	                        		                                                	/* needs to be sent.                                */
	PrgT_Bin_Hash_Table*	   		user_ip_to_sector_stream_hashtbl_ptr            ;	/* Hash table used to map beteen IP address and sector.	 */
	Ici*	                   		mac_iciptr                                      ;
	} oms_mux_demux_mac_interface_state;

#define my_objid                		op_sv_ptr->my_objid
#define my_node_objid           		op_sv_ptr->my_node_objid
#define instrm_from_hl          		op_sv_ptr->instrm_from_hl
#define outstrm_to_hl           		op_sv_ptr->outstrm_to_hl
#define wimax_mac_req_iciptr    		op_sv_ptr->wimax_mac_req_iciptr
#define user_ip_to_sector_stream_hashtbl_ptr		op_sv_ptr->user_ip_to_sector_stream_hashtbl_ptr
#define mac_iciptr              		op_sv_ptr->mac_iciptr

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	oms_mux_demux_mac_interface_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((oms_mux_demux_mac_interface_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void
oms_mux_demux_sv_init (void)
	{
	/** Initializes all state variables used in this	**/
	/** process model.									**/
	FIN (oms_mux_demux_sv_init ());

	/* Object identifier for the surrounding module and node.	*/
	my_objid = op_id_self ();
	my_node_objid = op_topo_parent (my_objid);

	/* Stream indices to and from the WLAN MAC process.	*/
	/* these will be set in the "exit execs" of "init".	*/
	outstrm_to_hl  = 0;
	instrm_from_hl = 0;

	/* Create the table with multiple ASN 		*/
	/* network domains.							*/
	user_ip_to_sector_stream_hashtbl_ptr = prg_bin_hash_table_create (6, sizeof(OpT_Int64)); 
	
	/* Create an ICI to communicate with data link layer. 		*/
	mac_iciptr = op_ici_create ("ip_mac_req");
	
	FOUT;
	}

static void
oms_mux_demux_register (void)
	{
	char				proc_model_name [128];
	OmsT_Pr_Handle		own_process_record_handle;
	Prohandle			own_prohandle;

	/** Register this process in the model-wide process registry.	**/
	FIN (oms_mux_demux_register ());

	/* Obtain the process model name and process handle.	*/
	op_ima_obj_attr_get (my_objid, "process model", proc_model_name);
	own_prohandle = op_pro_self ();

	/* Register this process in the model-wide process registry	*/
	own_process_record_handle = (OmsT_Pr_Handle) oms_pr_process_register (
			my_node_objid, my_objid, own_prohandle, proc_model_name);

	/* Register this protocol attribute and the element address	*/
	/* of this process into the model-wide registry.			*/
	/* Make sure to advertise "mac_if" = "TRUE", ARP will 		*/
	/* detect this setting and understand that this module		*/
	/* is an interface between MAC and ARP.						*/	
	oms_pr_attr_set (own_process_record_handle,
		"node objid",	OMSC_PR_OBJID,		my_node_objid,
		"protocol",		OMSC_PR_STRING,		"mac_interface",
		"mac_if",		OMSC_PR_STRING,		"TRUE",
		OPC_NIL);

	FOUT;
	}

static OmsT_Mux_Demux_User_Info*
oms_mux_demux_user_record_create (InetT_Address* user_ip_addr_ptr, OpT_Int64 user_mac_addr, int user_sector_out_stream_index)
	{
	OmsT_Mux_Demux_User_Info* user_info_ptr;
	
	/** Creates a record for the MAC-to-stream_index hash table.	**/
	FIN (oms_mux_demux_user_record_create ());
	
	/* Allocate memory for the entry.								*/
	user_info_ptr = oms_mux_demux_user_info_allocate();
	
	/* Assign the values to the record.								*/
	user_info_ptr->user_ip_addr_ptr = user_ip_addr_ptr;
	user_info_ptr->user_mac_addr = user_mac_addr;	
	user_info_ptr->sector_out_stream_index = user_sector_out_stream_index;
	
	FRET (user_info_ptr);
	}


static void
oms_mux_demux_user_record_add_update_by_mac_addr (InetT_Address* user_ip_addr_ptr, OpT_Int64 user_mac_addr, int out_stream_index)
	{
	OmsT_Mux_Demux_User_Info* user_info_ptr;
	OmsT_Mux_Demux_User_Info* tmp_user_info_ptr = PRGC_NIL;
	
	/** Search for the user record, if it does not exist a		**/
	/** a new entry is created, otherwise the existing record	**/
	/** is updated.												**/	
	FIN (oms_mux_demux_user_record_add_update ());
	
	/* Search for the user by MAC address.						*/
	user_info_ptr = (OmsT_Mux_Demux_User_Info*) prg_bin_hash_table_item_get(user_ip_to_sector_stream_hashtbl_ptr, &user_mac_addr);
	
	/* Check if an entry already exists.						*/
	if (user_info_ptr != OPC_NIL)
		{
		/* UPdate the existing entry.							*/
		user_info_ptr->user_ip_addr_ptr = user_ip_addr_ptr;
		user_info_ptr->user_mac_addr = user_mac_addr;		
		user_info_ptr->sector_out_stream_index = out_stream_index;
		}
	else
		{
		/* Create a new record.									*/
		user_info_ptr = oms_mux_demux_user_record_create (user_ip_addr_ptr, user_mac_addr, out_stream_index);

		/* Insert the new record.								*/
		prg_bin_hash_table_item_insert(user_ip_to_sector_stream_hashtbl_ptr, &user_mac_addr, user_info_ptr, (void**) &tmp_user_info_ptr);
		}
	
	FOUT;
	}

static void
oms_mux_demux_user_record_add_update_by_ip_addr (InetT_Address* user_ip_addr_ptr, OpT_Int64 user_mac_addr, int out_stream_index)
	{
	OmsT_Mux_Demux_User_Info* user_info_ptr;
	OmsT_Mux_Demux_User_Info* tmp_user_info_ptr = PRGC_NIL;
	
	/** Search for the user record, if it does not exist a		**/
	/** a new entry is created, otherwise the existing record	**/
	/** is updated.												**/	
	FIN (oms_mux_demux_user_record_add_update ());
	
	/* Search for the user by IP address.						*/
	user_info_ptr = (OmsT_Mux_Demux_User_Info*) prg_bin_hash_table_item_get(user_ip_to_sector_stream_hashtbl_ptr, user_ip_addr_ptr);
	
	/* Check if an entry already exists.						*/
	if (user_info_ptr != OPC_NIL)
		{
		/* UPdate the existing entry.							*/
		user_info_ptr->user_ip_addr_ptr = user_ip_addr_ptr;
		user_info_ptr->user_mac_addr = user_mac_addr;		
		user_info_ptr->sector_out_stream_index = out_stream_index;
		}
	else
		{
		/* Create a new record.									*/
		user_info_ptr = oms_mux_demux_user_record_create (user_ip_addr_ptr, user_mac_addr, out_stream_index);

		/* Insert the new record.								*/
		prg_bin_hash_table_item_insert(user_ip_to_sector_stream_hashtbl_ptr, user_ip_addr_ptr, user_info_ptr, (void**) &tmp_user_info_ptr);
		}
	
	FOUT;
	}

static void
oms_mux_demux_user_record_remove_by_mac_addr (OpT_Int64 user_mac_addr, int out_stream_index)
	{
	OmsT_Mux_Demux_User_Info* user_info_ptr;
	
	/** If a user record is found with the same values indicated**/
	/** by the caller module, remove it. 						**/
	FIN (oms_mux_demux_user_record_remove_by_mac_addr ());
	
	/* Search for the user record by MAC address.				*/
	user_info_ptr = (OmsT_Mux_Demux_User_Info*) prg_bin_hash_table_item_get (user_ip_to_sector_stream_hashtbl_ptr, &user_mac_addr);

	/* Remove only if the out stream index matches the one 		*/
	/* indicated by the caller module. Otherwise it means that 	*/
	/* another module (MAC) already updated the user record		*/
	/* to another stream index.									*/
	if (user_info_ptr->sector_out_stream_index == out_stream_index)
		{
		user_info_ptr = (OmsT_Mux_Demux_User_Info*) prg_bin_hash_table_item_remove (user_ip_to_sector_stream_hashtbl_ptr, &user_mac_addr);
		op_prg_mem_free (user_info_ptr);
		}
	
	FOUT;
	}

static int
oms_mux_demux_user_mac_stream_index_find_by_mac_addr (OpT_Int64 user_mac_addr)
	{
	OmsT_Mux_Demux_User_Info* user_info_ptr;
	
	/** Find the user record using the MAC address and return	**/
	/** the corresponding output stream index.					**/
	FIN (oms_mux_demux_user_mac_stream_index_find_by_mac_addr ());
	
	/* Find the user record.									*/
	user_info_ptr = (OmsT_Mux_Demux_User_Info*) prg_bin_hash_table_item_get (user_ip_to_sector_stream_hashtbl_ptr, &user_mac_addr);
	
	/* If the record does not exist, then return and invalid	*/
	/* stream index.											*/
	if (user_info_ptr == OPC_NIL)
		FRET (OPC_INT_UNDEF);
	
	/* Return the stream index.									*/
	FRET (user_info_ptr->sector_out_stream_index);
	}

static int
oms_mux_demux_user_mac_stream_index_find_by_ip_addr (InetT_Address* user_ip_addr_ptr)
	{
	OmsT_Mux_Demux_User_Info* user_info_ptr;
	
	/** Find the user record using the IP address and return	**/
	/** the corresponding output stream index.					**/
	FIN (oms_mux_demux_user_mac_stream_index_find_by_ip_addr ());
	
	/* Find the user record.									*/
	user_info_ptr = (OmsT_Mux_Demux_User_Info*) prg_bin_hash_table_item_get (user_ip_to_sector_stream_hashtbl_ptr, user_ip_addr_ptr);
	
	/* If the record does not exist, then return and invalid	*/
	/* stream index.											*/
	if (user_info_ptr == OPC_NIL)
		FRET (OPC_INT_UNDEF);
	
	/* Return the stream index.									*/
	FRET (user_info_ptr->sector_out_stream_index);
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
	void oms_mux_demux_mac_interface (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_oms_mux_demux_mac_interface_init (int * init_block_ptr);
	void _op_oms_mux_demux_mac_interface_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_oms_mux_demux_mac_interface_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_oms_mux_demux_mac_interface_alloc (VosT_Obtype, int);
	void _op_oms_mux_demux_mac_interface_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
oms_mux_demux_mac_interface (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (oms_mux_demux_mac_interface ());

		{
		/* Temporary Variables */
		Packet*				pkptr;
		int					intrpt_type = OPC_INT_UNDEF;
		int					intrpt_strm = OPC_INT_UNDEF;
		int					intrpt_code = OPC_INT_UNDEF;
		
		OmsT_Mux_Demux_User_Info* mux_demux_state_info_ptr = OPC_NIL;
		/* End of Temporary Variables */


		FSM_ENTER ("oms_mux_demux_mac_interface")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (init) enter executives **/
			FSM_STATE_ENTER_UNFORCED_NOLABEL (0, "init", "oms_mux_demux_mac_interface [init enter execs]")
				FSM_PROFILE_SECTION_IN ("oms_mux_demux_mac_interface [init enter execs]", state0_enter_exec)
				{
				/* Initialize the state variables used by this model.	*/
				oms_mux_demux_sv_init ();
				
				/* Perform registration tasks.							*/
				oms_mux_demux_register ();
				
				/* Schedule a self interrupt to wait for lower layer	*/
				/* wlan MAC process to initialize and register itself in	*/
				/* the model-wide process registry.						*/
				op_intrpt_schedule_self (op_sim_time (), 0);
				
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (1,"oms_mux_demux_mac_interface")


			/** state (init) exit executives **/
			FSM_STATE_EXIT_UNFORCED (0, "init", "oms_mux_demux_mac_interface [init exit execs]")


			/** state (init) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "init", "idle", "tr_24", "oms_mux_demux_mac_interface [init -> idle : default / ]")
				/*---------------------------------------------------------*/



			/** state (idle) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "idle", state1_enter_exec, "oms_mux_demux_mac_interface [idle enter execs]")
				FSM_PROFILE_SECTION_IN ("oms_mux_demux_mac_interface [idle enter execs]", state1_enter_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state1_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"oms_mux_demux_mac_interface")


			/** state (idle) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "idle", "oms_mux_demux_mac_interface [idle exit execs]")
				FSM_PROFILE_SECTION_IN ("oms_mux_demux_mac_interface [idle exit execs]", state1_exit_exec)
				{
				intrpt_type = op_intrpt_type ();
				
				if (intrpt_type == OPC_INTRPT_STRM)
					{
					intrpt_strm = op_intrpt_strm ();
					pkptr = op_pk_get (intrpt_strm);
					}
				
				
				}
				FSM_PROFILE_SECTION_OUT (state1_exit_exec)


			/** state (idle) transition processing **/
			FSM_PROFILE_SECTION_IN ("oms_mux_demux_mac_interface [idle trans conditions]", state1_trans_conds)
			FSM_INIT_COND (APPL_LAYER_PKT_ARVL)
			FSM_TEST_COND (MAC_LAYER_PKT_ARVL)
			FSM_TEST_COND (MAC_MUX_DEMUX_CMD)
			FSM_TEST_LOGIC ("idle")
			FSM_PROFILE_SECTION_OUT (state1_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 2, state2_enter_exec, ;, "APPL_LAYER_PKT_ARVL", "", "idle", "appl layer arrival", "tr_14", "oms_mux_demux_mac_interface [idle -> appl layer arrival : APPL_LAYER_PKT_ARVL / ]")
				FSM_CASE_TRANSIT (1, 3, state3_enter_exec, ;, "MAC_LAYER_PKT_ARVL", "", "idle", "mac layer arrival", "tr_17", "oms_mux_demux_mac_interface [idle -> mac layer arrival : MAC_LAYER_PKT_ARVL / ]")
				FSM_CASE_TRANSIT (2, 4, state4_enter_exec, ;, "MAC_MUX_DEMUX_CMD", "", "idle", "mux demux", "tr_7", "oms_mux_demux_mac_interface [idle -> mux demux : MAC_MUX_DEMUX_CMD / ]")
				}
				/*---------------------------------------------------------*/



			/** state (appl layer arrival) enter executives **/
			FSM_STATE_ENTER_FORCED (2, "appl layer arrival", state2_enter_exec, "oms_mux_demux_mac_interface [appl layer arrival enter execs]")
				FSM_PROFILE_SECTION_IN ("oms_mux_demux_mac_interface [appl layer arrival enter execs]", state2_enter_exec)
				{
				OpT_Int64	 			dest_mac;
				Ici*					iciptr;
				int						out_stream_mac_index = OPC_INT_UNDEF;
				
				
				/* Pass the information comming from ARP to the corresponding WiMAX MAC 	*/
				/* module. There may be multiple WiMAX MAC modules representing different	*/
				/* sectors in this BS.														*/
				/* The right output stream index (to the right sector) is found based on the*/
				/* IP address of the destination (MS).										*/
				
				
				/* Get the ICI comming from ARP.											*/
				iciptr = op_intrpt_ici (); 
				if (iciptr == OPC_NIL)
					{
					/* Return invalid MAC */
					op_sim_end ("WiMAX mux demux error","Cannot access ARP ICI","","");
					}
				
				/* Read the MAC destination address.										*/
				op_ici_attr_get_int64 (iciptr, "dest_addr", &dest_mac); 
				
				/* Set the MAC destination address.											*/
				op_ici_attr_set_int64 (mac_iciptr, "dest_addr", dest_mac);
				
				/* Install the control information and send it to	*/
				/* the MAC layer.									*/
				op_ici_install (mac_iciptr);
				
				/* Check for destination MAC address broadcast.								*/
				if (dest_mac == MAC_BROADCAST) 
					{
					/* Send a copy of the packet to each sector.							*/
					op_pk_send (op_pk_copy (pkptr), 1);
					op_pk_send (op_pk_copy (pkptr), 2);
					op_pk_send (pkptr, 3);
					}
				else
					{
					/* Obtain the output stream index to the MAC where the MS is registered.*/
					out_stream_mac_index = oms_mux_demux_user_mac_stream_index_find_by_mac_addr (dest_mac);
				 	
					/* Verify that the stream index is valid.								*/
					if (out_stream_mac_index != OPC_INT_UNDEF)
						/* Send the packet.													*/
						op_pk_send (pkptr, out_stream_mac_index);
					else
						/* Invalid stream index, drop the packet.							*/
						op_pk_destroy (pkptr);
					}
				
				}
				FSM_PROFILE_SECTION_OUT (state2_enter_exec)

			/** state (appl layer arrival) exit executives **/
			FSM_STATE_EXIT_FORCED (2, "appl layer arrival", "oms_mux_demux_mac_interface [appl layer arrival exit execs]")


			/** state (appl layer arrival) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "appl layer arrival", "idle", "tr_16", "oms_mux_demux_mac_interface [appl layer arrival -> idle : default / ]")
				/*---------------------------------------------------------*/



			/** state (mac layer arrival) enter executives **/
			FSM_STATE_ENTER_FORCED (3, "mac layer arrival", state3_enter_exec, "oms_mux_demux_mac_interface [mac layer arrival enter execs]")
				FSM_PROFILE_SECTION_IN ("oms_mux_demux_mac_interface [mac layer arrival enter execs]", state3_enter_exec)
				{
				/* A packet arrived from the MAC layer. Pass it to 	*/
				/* higher layers.									*/
				op_pk_send (pkptr, TO_ARP_STREAM_INDEX);
				
				}
				FSM_PROFILE_SECTION_OUT (state3_enter_exec)

			/** state (mac layer arrival) exit executives **/
			FSM_STATE_EXIT_FORCED (3, "mac layer arrival", "oms_mux_demux_mac_interface [mac layer arrival exit execs]")


			/** state (mac layer arrival) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "mac layer arrival", "idle", "tr_19", "oms_mux_demux_mac_interface [mac layer arrival -> idle : default / ]")
				/*---------------------------------------------------------*/



			/** state (mux demux) enter executives **/
			FSM_STATE_ENTER_FORCED (4, "mux demux", state4_enter_exec, "oms_mux_demux_mac_interface [mux demux enter execs]")
				FSM_PROFILE_SECTION_IN ("oms_mux_demux_mac_interface [mux demux enter execs]", state4_enter_exec)
				{
				/* Process commands comming from the MAC layer.			*/
				
				/* The command type is in the interrupt code.			*/	
				intrpt_code = op_intrpt_code ();
				
				/* Get the message information through the event state.	*/
				mux_demux_state_info_ptr = (OmsT_Mux_Demux_User_Info*) op_ev_state (op_ev_current ());
				
				/* Evaluate the command code.							*/
				if  (OMSC_UPDATE_MUX_DEMUX_CODE)
					{
					/* Add/update the MS information in the MUX/DEMUX 	*/
					/* table.											*/
					oms_mux_demux_user_record_add_update_by_mac_addr 
							(mux_demux_state_info_ptr->user_ip_addr_ptr, 
							mux_demux_state_info_ptr->user_mac_addr,  
							mux_demux_state_info_ptr->sector_out_stream_index);
					}
				else /* OMSC_REMOVE_MUX_DEMUX_CODE */
					{
					/* Remove the MS information from the MUX/DEMUX 	*/
					/* table.											*/
					oms_mux_demux_user_record_remove_by_mac_addr (mux_demux_state_info_ptr->user_mac_addr, 
														mux_demux_state_info_ptr->sector_out_stream_index);
					}
				
				
				/* If the event state indicates it, deallocate it.		*/
				if (mux_demux_state_info_ptr->deallocate_memory == OPC_TRUE)
					{
					oms_mux_demux_user_info_deallocate(mux_demux_state_info_ptr);
					}
				}
				FSM_PROFILE_SECTION_OUT (state4_enter_exec)

			/** state (mux demux) exit executives **/
			FSM_STATE_EXIT_FORCED (4, "mux demux", "oms_mux_demux_mac_interface [mux demux exit execs]")


			/** state (mux demux) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "mux demux", "idle", "tr_8", "oms_mux_demux_mac_interface [mux demux -> idle : default / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"oms_mux_demux_mac_interface")
		}
	}




void
_op_oms_mux_demux_mac_interface_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_oms_mux_demux_mac_interface_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_oms_mux_demux_mac_interface_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_oms_mux_demux_mac_interface_svar function. */
#undef my_objid
#undef my_node_objid
#undef instrm_from_hl
#undef outstrm_to_hl
#undef wimax_mac_req_iciptr
#undef user_ip_to_sector_stream_hashtbl_ptr
#undef mac_iciptr

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_oms_mux_demux_mac_interface_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_oms_mux_demux_mac_interface_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (oms_mux_demux_mac_interface)",
		sizeof (oms_mux_demux_mac_interface_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_oms_mux_demux_mac_interface_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	oms_mux_demux_mac_interface_state * ptr;
	FIN_MT (_op_oms_mux_demux_mac_interface_alloc (obtype))

	ptr = (oms_mux_demux_mac_interface_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "oms_mux_demux_mac_interface [init enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_oms_mux_demux_mac_interface_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	oms_mux_demux_mac_interface_state		*prs_ptr;

	FIN_MT (_op_oms_mux_demux_mac_interface_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (oms_mux_demux_mac_interface_state *)gen_ptr;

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
	if (strcmp ("instrm_from_hl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->instrm_from_hl);
		FOUT
		}
	if (strcmp ("outstrm_to_hl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->outstrm_to_hl);
		FOUT
		}
	if (strcmp ("wimax_mac_req_iciptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->wimax_mac_req_iciptr);
		FOUT
		}
	if (strcmp ("user_ip_to_sector_stream_hashtbl_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->user_ip_to_sector_stream_hashtbl_ptr);
		FOUT
		}
	if (strcmp ("mac_iciptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->mac_iciptr);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

