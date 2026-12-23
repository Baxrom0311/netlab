/* PROVENANCE: the reference's own process model tutorial_req/module/hla/Plane.pr.m, OPNET Modeler 14.5
 * standard model library, turned into its C form by the reference's own tool in the reference VM on 2026-12-22:
 *   op_mko.exe -type pr -m Plane -mod_dirs C:\Users\Docker\nlgen_pr
 * (6482 bytes, 259 lines as generated; sha256 512046f98851220bd7a18a61006529be61d3cb321900856fedeac91f1b1fa164).
 * The installation ships this model as a .pr.m only. Manifest row: model `Plane` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum; eight
 * models that DO ship a .pr.c were regenerated the same way and each differs from the shipped
 * file in the stamp line only. Not our work. Used under the permission recorded in
 * sim/CONTRACT.md. Changes: this header; CR removed.
 */
/* Process model C form file: Plane.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char Plane_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2AFA4B 6B2AFA4B 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

#include <string.h>
#include <stdio.h>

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
	Objid	                  		parent_id                                       ;	/* ID of parent node */
	} Plane_state;

#define parent_id               		op_sv_ptr->parent_id

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	Plane_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((Plane_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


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
	void Plane (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_Plane_init (int * init_block_ptr);
	void _op_Plane_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_Plane_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_Plane_alloc (VosT_Obtype, int);
	void _op_Plane_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
Plane (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (Plane ());

		{


		FSM_ENTER_NO_VARS ("Plane")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (init) enter executives **/
			FSM_STATE_ENTER_FORCED_NOLABEL (0, "init", "Plane [init enter execs]")
				FSM_PROFILE_SECTION_IN ("Plane [init enter execs]", state0_enter_exec)
				{
				parent_id = op_topo_parent (op_id_self());
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** state (init) exit executives **/
			FSM_STATE_EXIT_FORCED (0, "init", "Plane [init exit execs]")


			/** state (init) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "init", "wait", "tr_0", "Plane [init -> wait : default / ]")
				/*---------------------------------------------------------*/



			/** state (wait) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "wait", state1_enter_exec, "Plane [wait enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"Plane")


			/** state (wait) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "wait", "Plane [wait exit execs]")
				FSM_PROFILE_SECTION_IN ("Plane [wait exit execs]", state1_exit_exec)
				{
				if (op_intrpt_type () == OPC_INTRPT_REGULAR)
					{
					double dummy;
					/* just check position to have animation updated */
					op_ima_obj_pos_get (parent_id, &dummy, &dummy, &dummy,
						&dummy, &dummy, &dummy);
					}
				}
				FSM_PROFILE_SECTION_OUT (state1_exit_exec)


			/** state (wait) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "wait", "wait", "tr_1", "Plane [wait -> wait : default / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"Plane")
		}
	}




void
_op_Plane_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_Plane_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_Plane_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_Plane_svar function. */
#undef parent_id

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_Plane_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_Plane_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (Plane)",
		sizeof (Plane_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_Plane_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	Plane_state * ptr;
	FIN_MT (_op_Plane_alloc (obtype))

	ptr = (Plane_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "Plane [init enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_Plane_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	Plane_state		*prs_ptr;

	FIN_MT (_op_Plane_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (Plane_state *)gen_ptr;

	if (strcmp ("parent_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->parent_id);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

