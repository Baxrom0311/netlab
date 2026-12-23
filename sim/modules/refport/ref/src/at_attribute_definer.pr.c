/* PROVENANCE: the reference's own process model atv/at_attribute_definer.pr.m, OPNET Modeler 14.5 standard model library,
 * turned into its C form by the reference's own tool in the reference VM on 2026-12-22:
 *   op_mko.exe -type pr -m at_attribute_definer -mod_dirs C:\Users\Docker\nlgen_pr
 * (6030 bytes, 229 lines as generated; sha256 76052093d8bd52ffce59221505f22b9e248e773f1ceddc9d9a7ac7e308848260).
 * The installation ships this model as a .pr.m only. Manifest row: model `at_attribute_definer` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum; eight
 * models that DO ship a .pr.c were regenerated the same way and each differs from the shipped
 * file in the stamp line only. Not our work. Used under the permission recorded in
 * sim/CONTRACT.md. Changes: this header; CR removed.
 */
/* Process model C form file: at_attribute_definer.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char at_attribute_definer_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2B1A57 6B2B1A57 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

#include <opnet.h>
#include <oms_pr.h>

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
	} at_attribute_definer_state;


/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	at_attribute_definer_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((at_attribute_definer_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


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
	void at_attribute_definer (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_at_attribute_definer_init (int * init_block_ptr);
	void _op_at_attribute_definer_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_at_attribute_definer_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_at_attribute_definer_alloc (VosT_Obtype, int);
	void _op_at_attribute_definer_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
at_attribute_definer (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (at_attribute_definer ());

		{


		FSM_ENTER_NO_VARS ("at_attribute_definer")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (Init) enter executives **/
			FSM_STATE_ENTER_UNFORCED_NOLABEL (0, "Init", "at_attribute_definer [Init enter execs]")
				FSM_PROFILE_SECTION_IN ("at_attribute_definer [Init enter execs]", state0_enter_exec)
				{
				OmsT_Pr_Handle		my_proc_reg_handle;
				Objid				at_attr_definer_objid;
				Boolean				status;
				
				at_attr_definer_objid = op_id_self();
				
				if (op_ima_obj_attr_get(at_attr_definer_objid, "Reachability Info Export", &status)
					!= OPC_COMPCODE_FAILURE)
					{
					/* Register the process with OMS Process Registry	*/
					my_proc_reg_handle = oms_pr_process_register (op_topo_parent (op_id_self()), 
						op_id_self(), op_pro_self(), "Reachability Analysis");
				
					/* Publish the RA Export Status with OMS PR. */
					oms_pr_attr_set (my_proc_reg_handle, "RA Export Status", OMSC_PR_NUMBER, (double) status, OPC_NIL);
					}
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (1,"at_attribute_definer")


			/** state (Init) exit executives **/
			FSM_STATE_EXIT_UNFORCED (0, "Init", "at_attribute_definer [Init exit execs]")


			/** state (Init) transition processing **/
			FSM_TRANSIT_MISSING ("Init")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"at_attribute_definer")
		}
	}




void
_op_at_attribute_definer_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_at_attribute_definer_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_at_attribute_definer_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_at_attribute_definer_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_at_attribute_definer_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (at_attribute_definer)",
		sizeof (at_attribute_definer_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_at_attribute_definer_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	at_attribute_definer_state * ptr;
	FIN_MT (_op_at_attribute_definer_alloc (obtype))

	ptr = (at_attribute_definer_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "at_attribute_definer [Init enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_at_attribute_definer_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{

	FIN_MT (_op_at_attribute_definer_svar (gen_ptr, var_name, var_p_ptr))

	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

