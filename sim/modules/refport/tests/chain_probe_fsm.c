/* chain_probe_fsm.c -- OURS. Not the reference's, and deliberately not named .pr.c.
 *
 * PROVENANCE: written by hand for this test, in the SHAPE the reference's process editor
 * generates: the same <model>_state struct opening with FSM_SYS_STATE, the same
 * `#define NAME op_sv_ptr->NAME` shortcuts, the same FIN_PREAMBLE_DEC/CODE redefinition, the same
 * six entry points, the same block switch with 2*i and 2*i+1 cases, and the same FSM_* calls with
 * the same arities. No line of it is copied from the reference; what is taken is the form, which
 * include/opnet_fsm.h documents and all 172 generated files share.
 *
 * WHAT IT IS FOR. ref/src/sink.pr.c is the product's oracle for the ported generated form, and it
 * cannot test the one thing the engine's chain mode exists for: the sink writes no temporary in
 * one state and reads it in another, which is why it was the right first file to port and is the
 * wrong one to prove this. 75 of the reference's 172 models do exactly that, 474 reads in all,
 * and the shape is always the one below -- `tpal_v3` and `tpal_intf_x25_v2` both set
 * `intrpt_ici_ptr = op_intrpt_ici ()` in an unforced state's EXIT executives and read it in the
 * ENTER executives of the forced state that follows.
 *
 *   wait (unforced)  exit execs:  code = op_intrpt_code (); doubled = 2 * code;
 *   carry (forced)   enter execs: op_stat_write (..., (double) doubled);
 *
 * `doubled` is a C local of this file's one function. Under one call per block it is a fresh
 * TPROBEC_UNSET by the time `carry` is entered; under one call per invocation it is what `wait`
 * wrote, because the `goto` from wait's transition to state2_enter_exec never leaves the frame.
 * The test beside this file asserts the series is 2*code, so a seam that lost the temporary
 * would fail it deterministically rather than by whatever the stack happened to hold.
 *
 * The machine also covers the two transition forms a chain needs: `wait` leaves through
 * FSM_TRANSIT_SWITCH with a tested condition and a default, `init`, `carry` and `drop` through
 * FSM_TRANSIT_FORCE.
 */
#include <string.h>

#include <opnet.h>

/* State variable definitions */
typedef struct
	{
	/* Internal state tracking for FSM */
	FSM_SYS_STATE
	/* State Variables */
	Stathandle	             		carried_stathandle                              ;
	int		             			carries                                         ;
	int		             			drops                                           ;
	} chain_probe_state;

/* The value a temporary has before anything writes it. An initialiser in the temporary block is
 * the process editor's own convention -- generated models carry `Boolean found = OPC_FALSE;` and
 * the like -- and here it is what turns a lost temporary from undefined behaviour into a value
 * the test can assert on: a `carry` that did not see `wait`'s write writes TPROBEC_UNSET to the
 * statistic instead of 2*code, deterministically and on every platform. Clang's
 * -Wsometimes-uninitialized asks for it too, and it is right to: entering the block switch at
 * `carry`'s case rather than through the chain is a path the C admits even though the engine
 * never takes it. */
#define TPROBEC_UNSET			(-7)

#define carried_stathandle      		op_sv_ptr->carried_stathandle
#define carries                 		op_sv_ptr->carries
#define drops                   		op_sv_ptr->drops

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	chain_probe_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((chain_probe_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));

/* The codes `init` schedules for itself, and the one that fails the condition. The test reads
 * the same table, so the two cannot drift. */
const int chain_probe_codes [] = {3, 7, 0, 11};
const int chain_probe_code_count = 4;

#if defined (__cplusplus)
extern "C" {
#endif
	void chain_probe (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_chain_probe_init (int * init_block_ptr);
	void _op_chain_probe_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_chain_probe_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_chain_probe_alloc (VosT_Obtype, int);
	void _op_chain_probe_svar (void *, const char *, void **);
#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif


void
chain_probe (OP_SIM_CONTEXT_ARG_OPT)
	{
	FIN_MT (chain_probe ());

		{
		/* Temporary Variables */
		int		code = TPROBEC_UNSET;
		int		doubled = TPROBEC_UNSET;
		/* End of Temporary Variables */


		FSM_ENTER ("chain_probe")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (wait) enter executives **/
			FSM_STATE_ENTER_UNFORCED (0, "wait", state0_enter_exec, "chain_probe [wait enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (1,"chain_probe")


			/** state (wait) exit executives **/
			FSM_STATE_EXIT_UNFORCED (0, "wait", "chain_probe [wait exit execs]")
				FSM_PROFILE_SECTION_IN ("chain_probe [wait exit execs]", state0_exit_exec)
				{
				code = op_intrpt_code ();
				doubled = 2 * code;
				}
				FSM_PROFILE_SECTION_OUT (state0_exit_exec)


			/** state (wait) transition processing **/
			FSM_PROFILE_SECTION_IN ("chain_probe [wait trans conditions]", state0_trans_conds)
			FSM_INIT_COND ((code > 0))
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("wait")
			FSM_PROFILE_SECTION_OUT (state0_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 2, state2_enter_exec, ;, "code > 0", "", "wait", "carry", "tr_0", "chain_probe [wait -> carry : code > 0 / ]")
				FSM_CASE_TRANSIT (1, 3, state3_enter_exec, ;, "default", "", "wait", "drop", "tr_1", "chain_probe [wait -> drop : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (init) enter executives **/
			FSM_STATE_ENTER_FORCED_NOLABEL (1, "init", "chain_probe [init enter execs]")
				FSM_PROFILE_SECTION_IN ("chain_probe [init enter execs]", state1_enter_exec)
				{
				int		i;

				carried_stathandle = op_stat_reg ("Chain Probe.Carried", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
				carries = 0;
				drops = 0;
				for (i = 0; i < chain_probe_code_count; i++)
					op_intrpt_schedule_self ((double) (i + 1), chain_probe_codes [i]);
				}
				FSM_PROFILE_SECTION_OUT (state1_enter_exec)

			/** state (init) exit executives **/
			FSM_STATE_EXIT_FORCED (1, "init", "chain_probe [init exit execs]")


			/** state (init) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "init", "wait", "tr_2", "chain_probe [init -> wait : default / ]")
				/*---------------------------------------------------------*/



			/** state (carry) enter executives **/
			FSM_STATE_ENTER_FORCED (2, "carry", state2_enter_exec, "chain_probe [carry enter execs]")
				FSM_PROFILE_SECTION_IN ("chain_probe [carry enter execs]", state2_enter_exec)
				{
				/* `doubled` was written while LEAVING `wait`, which is a different state of the
				   same invocation. This is the read 474 of the reference's own reads are. */
				op_stat_write (carried_stathandle, (double) doubled);
				carries++;
				}
				FSM_PROFILE_SECTION_OUT (state2_enter_exec)

			/** state (carry) exit executives **/
			FSM_STATE_EXIT_FORCED (2, "carry", "chain_probe [carry exit execs]")


			/** state (carry) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "carry", "wait", "tr_3", "chain_probe [carry -> wait : default / ]")
				/*---------------------------------------------------------*/



			/** state (drop) enter executives **/
			FSM_STATE_ENTER_FORCED (3, "drop", state3_enter_exec, "chain_probe [drop enter execs]")
				FSM_PROFILE_SECTION_IN ("chain_probe [drop enter execs]", state3_enter_exec)
				{
				op_stat_write (carried_stathandle, -1.0);
				drops++;
				}
				FSM_PROFILE_SECTION_OUT (state3_enter_exec)

			/** state (drop) exit executives **/
			FSM_STATE_EXIT_FORCED (3, "drop", "chain_probe [drop exit execs]")


			/** state (drop) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "drop", "wait", "tr_4", "chain_probe [drop -> wait : default / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (1,"chain_probe")
		}
	}




void
_op_chain_probe_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_chain_probe_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_chain_probe_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


#undef carried_stathandle
#undef carries
#undef drops

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_chain_probe_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_chain_probe_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (chain_probe)",
		sizeof (chain_probe_state));
	*init_block_ptr = 2;

	FRET (obtype)
	}

VosT_Address
_op_chain_probe_alloc (VosT_Obtype obtype, int init_block)
	{
	chain_probe_state * ptr;
	FIN_MT (_op_chain_probe_alloc (obtype))

	ptr = (chain_probe_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_chain_probe_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	chain_probe_state		*prs_ptr;

	FIN_MT (_op_chain_probe_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (chain_probe_state *)gen_ptr;

	if (strcmp ("carried_stathandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->carried_stathandle);
		FOUT
		}
	if (strcmp ("carries" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->carries);
		FOUT
		}
	if (strcmp ("drops" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->drops);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}
