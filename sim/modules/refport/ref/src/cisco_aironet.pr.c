/* PROVENANCE: the reference's own process model wireless/cisco_aironet.pr.m, OPNET Modeler 14.5 standard model
 * library, turned into its C form by the reference's own tool in the reference VM:
 *   op_mko.exe -type pr -m cisco_aironet -mod_dirs C:\Users\Docker\nlgen_pr
 * (9239 bytes, 313 lines as generated; sha256 0ac05b339120596eb84d5f4a01d2c71d0acbdbf86e50a851cf77d09c896318a7).
 * The installation ships this model as a .pr.m only. Manifest row: model `cisco_aironet` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum.
 * Not our work. Used under the permission recorded in sim/CONTRACT.md. Taken in by the bulk
 * import (sim/tools/opnet/bulk_import.py, sim/docs/bulk-import.md). Changes: this header; CR
 * removed.
 */
/* Process model C form file: cisco_aironet.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char cisco_aironet_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2AFA58 6B2AFA58 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

/** Include files	**/
#include <oms_pr.h>

/** Globals			**/
Boolean		des_log_written = OPC_FALSE;
Log_Handle	log_handle;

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
	Boolean	                		packet_received                                 ;	/* A flag indicating whether we received any packet.	 */
	} cisco_aironet_state;

#define packet_received         		op_sv_ptr->packet_received

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	cisco_aironet_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((cisco_aironet_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* No Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ };
#endif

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
	void cisco_aironet (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_cisco_aironet_init (int * init_block_ptr);
	void _op_cisco_aironet_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_cisco_aironet_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_cisco_aironet_alloc (VosT_Obtype, int);
	void _op_cisco_aironet_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
cisco_aironet (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (cisco_aironet ());

		{
		/* Temporary Variables */
		Objid			own_objid;
		char			proc_model_name[32];
		OmsT_Pr_Handle	own_process_record_handle;
		/* End of Temporary Variables */


		FSM_ENTER_NO_VARS ("cisco_aironet")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (SIM_BEGIN) enter executives **/
			FSM_STATE_ENTER_FORCED_NOLABEL (0, "SIM_BEGIN", "cisco_aironet [SIM_BEGIN enter execs]")
				FSM_PROFILE_SECTION_IN ("cisco_aironet [SIM_BEGIN enter execs]", state0_enter_exec)
				{
				/* This process model is not expected to be used	*/
				/* in discrete event simulations. If it is used,	*/
				/* write a one-time simulation notification log		*/
				/* message.											*/
				if (des_log_written == OPC_FALSE)
					{
					/* Create the log handle.						*/
					log_handle = op_prg_log_handle_create (OpC_Log_Category_Configuration, "Cisco Aironet AP", "Information", 10);
				
					op_prg_log_entry_write (log_handle,
						"INFORMATION:\n"
						"At least one Cisco Aironet AP device is detected\n"
						"in the network. Cisco Aironet AP devices are not\n"
						"supported in discrete event simulations. Hence,\n"			
						"they will be assumed nonexistent. They will not\n"
						"generate any packets or initiate any communication.\n"
						"If they receive packets, they will destroy them\n"
						"silently.\n");
						
					des_log_written = OPC_TRUE;
					}
				
				/* Initialize the state variables.					*/
				packet_received = OPC_FALSE;
				
				/* We need to register with the process registery	*/
				/* so that connected Ethernet MACs can discover us.	*/
				own_objid = op_id_self ();
				op_ima_obj_attr_get (own_objid, "process model", proc_model_name);
				own_process_record_handle = (OmsT_Pr_Handle) oms_pr_process_register (op_topo_parent (own_objid), own_objid, 
																					  op_pro_self (), proc_model_name);
				oms_pr_attr_set (own_process_record_handle, 
					"location", 	OMSC_PR_STRING, 	"mac_if",
				   	OPC_NIL);
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** state (SIM_BEGIN) exit executives **/
			FSM_STATE_EXIT_FORCED (0, "SIM_BEGIN", "cisco_aironet [SIM_BEGIN exit execs]")


			/** state (SIM_BEGIN) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "SIM_BEGIN", "NO_OP", "tr_1", "cisco_aironet [SIM_BEGIN -> NO_OP : default / ]")
				/*---------------------------------------------------------*/



			/** state (NO_OP) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "NO_OP", state1_enter_exec, "cisco_aironet [NO_OP enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"cisco_aironet")


			/** state (NO_OP) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "NO_OP", "cisco_aironet [NO_OP exit execs]")
				FSM_PROFILE_SECTION_IN ("cisco_aironet [NO_OP exit execs]", state1_exit_exec)
				{
				/* Only stream interrupts are expected, since the	*/
				/* Ethernet or wireless interfaces may receive		*/
				/* packets and forward them. Destroy the packet and	*/
				/* write a one time log message.					*/
				op_pk_destroy (op_pk_get (op_intrpt_strm ()));
				
				if (packet_received == OPC_FALSE)
					{
					op_prg_log_entry_write (log_handle,
						"INFORMATION:\n"
						"This Cisco Aironet AP device has received a packet\n"
						"through one of its interfaces. Cisco Aironet AP\n"
						"devices are not supported in discrete event simulations.\n"			
						"Hence, this packet and any other packet that this node\n"
						"may receive later in the simulation will be discarded.\n"
						"This message won't be repeated for this node.\n");
					
					packet_received = OPC_TRUE;
					}
				}
				FSM_PROFILE_SECTION_OUT (state1_exit_exec)


			/** state (NO_OP) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "NO_OP", "NO_OP", "tr_2", "cisco_aironet [NO_OP -> NO_OP : default / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"cisco_aironet")
		}
	}




void
_op_cisco_aironet_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_cisco_aironet_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_cisco_aironet_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_cisco_aironet_svar function. */
#undef packet_received

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_cisco_aironet_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_cisco_aironet_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (cisco_aironet)",
		sizeof (cisco_aironet_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_cisco_aironet_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	cisco_aironet_state * ptr;
	FIN_MT (_op_cisco_aironet_alloc (obtype))

	ptr = (cisco_aironet_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "cisco_aironet [SIM_BEGIN enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_cisco_aironet_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	cisco_aironet_state		*prs_ptr;

	FIN_MT (_op_cisco_aironet_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (cisco_aironet_state *)gen_ptr;

	if (strcmp ("packet_received" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->packet_received);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

