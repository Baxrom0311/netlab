/* PROVENANCE: the reference's own process model utilities/oms/oms_atm_spvx_conf.pr.m, OPNET Modeler 14.5 standard model
 * library, turned into its C form by the reference's own tool in the reference VM:
 *   op_mko.exe -type pr -m oms_atm_spvx_conf -mod_dirs C:\Users\Docker\nlgen_pr
 * (7195 bytes, 272 lines as generated; sha256 261a934b262c1e8062e96a531d63ac232fe88585d47f3fd5b60b2fcb2c98bbb1).
 * The installation ships this model as a .pr.m only. Manifest row: model `oms_atm_spvx_conf` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum.
 * Not our work. Used under the permission recorded in sim/CONTRACT.md. Taken in on
 * sim/atm-spvc, for the ATM SPVC configuration (sim/docs/refport.md, "ATM SPVCs"). Changes: this header; CR
 * removed.
 */
/* Process model C form file: oms_atm_spvx_conf.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char oms_atm_spvx_conf_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2AFA53 6B2AFA53 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

#include <oms_pr.h>

static void		oms_atm_spvx_conf_error (const char* msg1, const char* msg2, const char* msg3);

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
	} oms_atm_spvx_conf_state;


/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	oms_atm_spvx_conf_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((oms_atm_spvx_conf_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void
oms_atm_spvx_conf_error (const char* msg1, const char* msg2, const char* msg3)
	{
	/** This function terminates the simulation	**/
	/** with an error message.					**/
	FIN (oms_atm_pvx_conf_error ());

	/* Terminate the simulation with an error */
	op_sim_end ("ERROR (oms_atm_pvc_conf.pr.m)", msg1, msg2, msg3);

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
	void oms_atm_spvx_conf (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_oms_atm_spvx_conf_init (int * init_block_ptr);
	void _op_oms_atm_spvx_conf_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_oms_atm_spvx_conf_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_oms_atm_spvx_conf_alloc (VosT_Obtype, int);
	void _op_oms_atm_spvx_conf_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
oms_atm_spvx_conf (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (oms_atm_spvx_conf ());

		{
		/* Temporary Variables */
		
		OmsT_Pr_Handle	my_atm_proc_reg_handle;
		
		Objid my_node_id; 
		Objid my_id; 
		
		char			proc_model_name[64]; 
		Prohandle 		atm_spvx_conf_prohandle; 
		/* End of Temporary Variables */


		FSM_ENTER_NO_VARS ("oms_atm_spvx_conf")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (init) enter executives **/
			FSM_STATE_ENTER_UNFORCED_NOLABEL (0, "init", "oms_atm_spvx_conf [init enter execs]")
				FSM_PROFILE_SECTION_IN ("oms_atm_spvx_conf [init enter execs]", state0_enter_exec)
				{
				
				my_id = op_id_self ();
				
				my_node_id = op_topo_parent (op_id_self ()); 
				
				/*Obtain the process model's name */
				op_ima_obj_attr_get (my_id, "process model", proc_model_name); 
				
				
				/* Register this process with the model-wide registry -   */
				/* the registration will help determine whether there is  */
				/* at least one instance of this process in the model.    */
				my_atm_proc_reg_handle = oms_pr_process_register (my_node_id, my_id, 
					op_pro_self (), proc_model_name);
				
				/* No other attributes need to set in the registry handle above     */
				/* since we are only interested to see if a process with this       */
				/* process model's name has registered. The 'process name' attribute*/
				/* is set by default in the function oms_pr_process_register().     */
				
				
				atm_spvx_conf_prohandle = op_pro_create ("atm_spvx_conf", OPC_NIL); 
				
				if (! op_pro_valid (atm_spvx_conf_prohandle))
					{
					op_sim_end ("Error in the ATM SPVX Config node (oms_atm_spvx_conf): ", 
										"Unable to create child atm_spvx_conf process.", OPC_NIL, OPC_NIL); 
					}
				
				op_pro_invoke (atm_spvx_conf_prohandle, OPC_NIL); 
				
				
				
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (1,"oms_atm_spvx_conf")


			/** state (init) exit executives **/
			FSM_STATE_EXIT_UNFORCED (0, "init", "oms_atm_spvx_conf [init exit execs]")


			/** state (init) transition processing **/
			FSM_TRANSIT_MISSING ("init")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"oms_atm_spvx_conf")
		}
	}




void
_op_oms_atm_spvx_conf_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_oms_atm_spvx_conf_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_oms_atm_spvx_conf_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_oms_atm_spvx_conf_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_oms_atm_spvx_conf_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (oms_atm_spvx_conf)",
		sizeof (oms_atm_spvx_conf_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_oms_atm_spvx_conf_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	oms_atm_spvx_conf_state * ptr;
	FIN_MT (_op_oms_atm_spvx_conf_alloc (obtype))

	ptr = (oms_atm_spvx_conf_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "oms_atm_spvx_conf [init enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_oms_atm_spvx_conf_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{

	FIN_MT (_op_oms_atm_spvx_conf_svar (gen_ptr, var_name, var_p_ptr))

	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

