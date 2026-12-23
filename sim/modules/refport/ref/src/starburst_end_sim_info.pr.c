/* PROVENANCE: the reference's own process model example_networks/parallel_simulations/starburst_end_sim_info.pr.m, OPNET Modeler 14.5 standard model library,
 * turned into its C form by the reference's own tool in the reference VM on 2026-12-22:
 *   op_mko.exe -type pr -m starburst_end_sim_info -mod_dirs C:\Users\Docker\nlgen_pr
 * (5983 bytes, 223 lines as generated; sha256 b7813ae258ca2f2615bea3a10b9968a65100fc30f82bafb15df9264f476c267e).
 * The installation ships this model as a .pr.m only. Manifest row: model `starburst_end_sim_info` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum; eight
 * models that DO ship a .pr.c were regenerated the same way and each differs from the shipped
 * file in the stamp line only. Not our work. Used under the permission recorded in
 * sim/CONTRACT.md. Changes: this header; CR removed.
 */
/* Process model C form file: starburst_end_sim_info.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char starburst_end_sim_info_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2AFA2E 6B2AFA2E 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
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
	} starburst_end_sim_info_state;


/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	starburst_end_sim_info_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((starburst_end_sim_info_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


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
	void starburst_end_sim_info (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_starburst_end_sim_info_init (int * init_block_ptr);
	void _op_starburst_end_sim_info_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_starburst_end_sim_info_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_starburst_end_sim_info_alloc (VosT_Obtype, int);
	void _op_starburst_end_sim_info_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
starburst_end_sim_info (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (starburst_end_sim_info ());

		{


		FSM_ENTER_NO_VARS ("starburst_end_sim_info")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (init) enter executives **/
			FSM_STATE_ENTER_UNFORCED_NOLABEL (0, "init", "starburst_end_sim_info [init enter execs]")
				FSM_PROFILE_SECTION_IN ("starburst_end_sim_info [init enter execs]", state0_enter_exec)
				{
				{
				double	sim_time, num_events, rate;
				char	net_name [1000];
				op_sim_info_get (OPC_IMA_DOUBLE, OPC_SIM_INFO_ELAPSED_TIME, &sim_time);
				op_sim_info_get (OPC_IMA_DOUBLE, OPC_SIM_INFO_EXECUTED_EVENTS, &num_events);
				
				
				net_name [0] = '\0';
				op_ima_sim_attr_get (OPC_IMA_STRING, "bench_title", net_name);
				if (!net_name[0])
					op_ima_sim_attr_get (OPC_IMA_STRING, "net_name", net_name);
				
				if (sim_time == 0.0) /* unlikely but better safe */
					rate = 0.0;
				else
					rate = num_events/sim_time;
				printf ("BENCHMARK\t%s\t%g\t%g\t%g\n",
					net_name, sim_time, num_events, rate);
				}
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (1,"starburst_end_sim_info")


			/** state (init) exit executives **/
			FSM_STATE_EXIT_UNFORCED (0, "init", "starburst_end_sim_info [init exit execs]")


			/** state (init) transition processing **/
			FSM_TRANSIT_MISSING ("init")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"starburst_end_sim_info")
		}
	}




void
_op_starburst_end_sim_info_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_starburst_end_sim_info_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_starburst_end_sim_info_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_starburst_end_sim_info_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_starburst_end_sim_info_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (starburst_end_sim_info)",
		sizeof (starburst_end_sim_info_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_starburst_end_sim_info_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	starburst_end_sim_info_state * ptr;
	FIN_MT (_op_starburst_end_sim_info_alloc (obtype))

	ptr = (starburst_end_sim_info_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "starburst_end_sim_info [init enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_starburst_end_sim_info_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{

	FIN_MT (_op_starburst_end_sim_info_svar (gen_ptr, var_name, var_p_ptr))

	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

