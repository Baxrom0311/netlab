/* PROVENANCE: the reference's own process model pricing/telecom_switch.pr.m, OPNET Modeler 14.5 standard model library,
 * turned into its C form by the reference's own tool in the reference VM on 2026-12-22:
 *   op_mko.exe -type pr -m telecom_switch -mod_dirs C:\Users\Docker\nlgen_pr
 * (5033 bytes, 200 lines as generated; sha256 6d773adaa7803d058e2cba63ba4af9a37bd46e33fecd2d25346132bd1c025403).
 * The installation ships this model as a .pr.m only. Manifest row: model `telecom_switch` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum; eight
 * models that DO ship a .pr.c were regenerated the same way and each differs from the shipped
 * file in the stamp line only. Not our work. Used under the permission recorded in
 * sim/CONTRACT.md. Changes: this header; CR removed.
 */
/* Process model C form file: telecom_switch.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char telecom_switch_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2AFA43 6B2AFA43 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>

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
	} telecom_switch_state;


/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	telecom_switch_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((telecom_switch_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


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
	void telecom_switch (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_telecom_switch_init (int * init_block_ptr);
	void _op_telecom_switch_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_telecom_switch_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_telecom_switch_alloc (VosT_Obtype, int);
	void _op_telecom_switch_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
telecom_switch (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (telecom_switch ());

		{


		FSM_ENTER_NO_VARS ("telecom_switch")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (init) enter executives **/
			FSM_STATE_ENTER_UNFORCED (0, "init", state0_enter_exec, "telecom_switch [init enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (1,"telecom_switch")


			/** state (init) exit executives **/
			FSM_STATE_EXIT_UNFORCED (0, "init", "telecom_switch [init exit execs]")


			/** state (init) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "init", "init", "tr_0", "telecom_switch [init -> init : default / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"telecom_switch")
		}
	}




void
_op_telecom_switch_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_telecom_switch_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_telecom_switch_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_telecom_switch_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_telecom_switch_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (telecom_switch)",
		sizeof (telecom_switch_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_telecom_switch_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	telecom_switch_state * ptr;
	FIN_MT (_op_telecom_switch_alloc (obtype))

	ptr = (telecom_switch_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "telecom_switch [init enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_telecom_switch_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{

	FIN_MT (_op_telecom_switch_svar (gen_ptr, var_name, var_p_ptr))

	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

