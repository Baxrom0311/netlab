/* PROVENANCE: the reference's own process model jammers/jam_pulse_proc.pr.m, OPNET Modeler 14.5 standard model library,
 * turned into its C form by the reference's own tool in the reference VM on 2026-12-22:
 *   op_mko.exe -type pr -m jam_pulse_proc -mod_dirs C:\Users\Docker\nlgen_pr
 * (11780 bytes, 397 lines as generated; sha256 0b33524861a316b409315e1cc0e45e4439340b1a5cbb3a8df0f480cc1d708476).
 * The installation ships this model as a .pr.m only. Manifest row: model `jam_pulse_proc` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum; eight
 * models that DO ship a .pr.c were regenerated the same way and each differs from the shipped
 * file in the stamp line only. Not our work. Used under the permission recorded in
 * sim/CONTRACT.md. Changes: this header; CR removed.
 */
/* Process model C form file: jam_pulse_proc.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char jam_pulse_proc_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2AFA3A 6B2AFA3A 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

/** Include files **/
#include	"jammers.h"

/** State Transition Macros **/
#define BEGSIM 		op_intrpt_type () == OPC_INTRPT_BEGSIM
#define START_TX	op_intrpt_type () == OPC_INTRPT_SELF
#define END_TX		op_intrpt_type () == OPC_INTRPT_STAT

/** Function Prototypes **/
static void	jam_pulse_error (const char* msg);
static void	jam_pulse_warn (const char* msg);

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
	double	                 		pulse_dur                                       ;
	double	                 		silence_dur                                     ;
	int	                    		pk_len                                          ;
	} jam_pulse_proc_state;

#define pulse_dur               		op_sv_ptr->pulse_dur
#define silence_dur             		op_sv_ptr->silence_dur
#define pk_len                  		op_sv_ptr->pk_len

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	jam_pulse_proc_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((jam_pulse_proc_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void
jam_pulse_error (const char * msg)
	{
	/** Print an error message and exit the simulation. **/
	FIN (jam_pulse_error (msg));

	op_sim_end ("Error in pulsed jammer process (jam_pulse_proc):",
		msg, OPC_NIL, OPC_NIL);

	FOUT;
	}


static void
jam_pulse_warn (const char * msg)
	{
	/** Print a warning message and resume. **/
	FIN (jam_pulse_warn (msg));

	op_sim_message ("Warning from pulsed jammer process (jam_pulse_proc):", msg);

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
	void jam_pulse_proc (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_jam_pulse_proc_init (int * init_block_ptr);
	void _op_jam_pulse_proc_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_jam_pulse_proc_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_jam_pulse_proc_alloc (VosT_Obtype, int);
	void _op_jam_pulse_proc_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
jam_pulse_proc (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (jam_pulse_proc ());

		{
		/* Temporary Variables */
		Packet*		pkptr;
		Evhandle	evh;
		/* End of Temporary Variables */


		FSM_ENTER_NO_VARS ("jam_pulse_proc")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (INIT) enter executives **/
			FSM_STATE_ENTER_FORCED_NOLABEL (0, "INIT", "jam_pulse_proc [INIT enter execs]")
				FSM_PROFILE_SECTION_IN ("jam_pulse_proc [INIT enter execs]", state0_enter_exec)
				{
				/* Determine the pulse timing parameters. */
				if (op_ima_obj_attr_get (op_id_self (), "pulse on time", &pulse_dur) == OPC_COMPCODE_FAILURE ||
					op_ima_obj_attr_get (op_id_self (), "pulse off time", &silence_dur) == OPC_COMPCODE_FAILURE)
					{
					jam_pulse_error ("Unable to get pulse on/off times from attributes.");
					}
				
				/* Schedule the end of the first silence (process begins with a silence). */
				evh = op_intrpt_schedule_self (silence_dur, 0);
				if (op_ev_valid (evh) == OPC_FALSE)
					jam_pulse_error ("Unable to schedule end of first silence.");
				
				/* Transmissions will be based on a transmission rate of	*/
				/* 1Mbit/sec, thus the packet length should be selected		*/
				/* to yield the proper pulse duration.						*/
				pk_len = pulse_dur * 1000000;
				
				 
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** state (INIT) exit executives **/
			FSM_STATE_EXIT_FORCED (0, "INIT", "jam_pulse_proc [INIT exit execs]")
				FSM_PROFILE_SECTION_IN ("jam_pulse_proc [INIT exit execs]", state0_exit_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state0_exit_exec)


			/** state (INIT) transition processing **/
			FSM_TRANSIT_ONLY ((BEGSIM), 3, state3_enter_exec, ;, INIT, "BEGSIM", "", "INIT", "wait for first pulse", "tr_21", "jam_pulse_proc [INIT -> wait for first pulse : BEGSIM / ]")
				/*---------------------------------------------------------*/



			/** state (TX_ON) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "TX_ON", state1_enter_exec, "jam_pulse_proc [TX_ON enter execs]")
				FSM_PROFILE_SECTION_IN ("jam_pulse_proc [TX_ON enter execs]", state1_enter_exec)
				{
				/* Begin a new transmission. 						*/
				
				/* Create a packet of size such that it will		*/
				/* occupy 'pulse on time' seconds on the channel.	*/ 
				pkptr = op_pk_create (pk_len);
				if (pkptr == OPC_NIL)
					jam_pulse_error ("Unable to create jamming packet.");
				
				/* Set the corresponding encapsulation bit to mark	*/
				/* this packet as a "jammer generated" packet.		*/
				op_pk_encap_flag_set (pkptr, OMSC_JAMMER_ENCAP_FLAG_INDEX);
				
				/* Send the packet to the transmitter. 				*/
				op_pk_send (pkptr, 0);
				
				}
				FSM_PROFILE_SECTION_OUT (state1_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"jam_pulse_proc")


			/** state (TX_ON) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "TX_ON", "jam_pulse_proc [TX_ON exit execs]")


			/** state (TX_ON) transition processing **/
			FSM_TRANSIT_ONLY ((END_TX), 2, state2_enter_exec, ;, TX_ON, "END_TX", "", "TX_ON", "TX_OFF", " ", "jam_pulse_proc [TX_ON -> TX_OFF : END_TX / ]")
				/*---------------------------------------------------------*/



			/** state (TX_OFF) enter executives **/
			FSM_STATE_ENTER_UNFORCED (2, "TX_OFF", state2_enter_exec, "jam_pulse_proc [TX_OFF enter execs]")
				FSM_PROFILE_SECTION_IN ("jam_pulse_proc [TX_OFF enter execs]", state2_enter_exec)
				{
				/* Schedule the start of the next pulse. */
				evh = op_intrpt_schedule_self (op_sim_time () + silence_dur, 0);
				if (op_ev_valid (evh) == OPC_FALSE)
					jam_pulse_warn ("Unable to schedule next pulse.");
				}
				FSM_PROFILE_SECTION_OUT (state2_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (5,"jam_pulse_proc")


			/** state (TX_OFF) exit executives **/
			FSM_STATE_EXIT_UNFORCED (2, "TX_OFF", "jam_pulse_proc [TX_OFF exit execs]")


			/** state (TX_OFF) transition processing **/
			FSM_TRANSIT_ONLY ((START_TX), 1, state1_enter_exec, ;, TX_OFF, "START_TX", "", "TX_OFF", "TX_ON", " ", "jam_pulse_proc [TX_OFF -> TX_ON : START_TX / ]")
				/*---------------------------------------------------------*/



			/** state (wait for first pulse) enter executives **/
			FSM_STATE_ENTER_UNFORCED (3, "wait for first pulse", state3_enter_exec, "jam_pulse_proc [wait for first pulse enter execs]")
				FSM_PROFILE_SECTION_IN ("jam_pulse_proc [wait for first pulse enter execs]", state3_enter_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state3_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (7,"jam_pulse_proc")


			/** state (wait for first pulse) exit executives **/
			FSM_STATE_EXIT_UNFORCED (3, "wait for first pulse", "jam_pulse_proc [wait for first pulse exit execs]")
				FSM_PROFILE_SECTION_IN ("jam_pulse_proc [wait for first pulse exit execs]", state3_exit_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state3_exit_exec)


			/** state (wait for first pulse) transition processing **/
			FSM_TRANSIT_ONLY ((START_TX), 1, state1_enter_exec, ;, wait for first pulse, "START_TX", "", "wait for first pulse", "TX_ON", "tr_23", "jam_pulse_proc [wait for first pulse -> TX_ON : START_TX / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"jam_pulse_proc")
		}
	}




void
_op_jam_pulse_proc_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_jam_pulse_proc_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_jam_pulse_proc_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_jam_pulse_proc_svar function. */
#undef pulse_dur
#undef silence_dur
#undef pk_len

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_jam_pulse_proc_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_jam_pulse_proc_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (jam_pulse_proc)",
		sizeof (jam_pulse_proc_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_jam_pulse_proc_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	jam_pulse_proc_state * ptr;
	FIN_MT (_op_jam_pulse_proc_alloc (obtype))

	ptr = (jam_pulse_proc_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "jam_pulse_proc [INIT enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_jam_pulse_proc_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	jam_pulse_proc_state		*prs_ptr;

	FIN_MT (_op_jam_pulse_proc_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (jam_pulse_proc_state *)gen_ptr;

	if (strcmp ("pulse_dur" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->pulse_dur);
		FOUT
		}
	if (strcmp ("silence_dur" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->silence_dur);
		FOUT
		}
	if (strcmp ("pk_len" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->pk_len);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

