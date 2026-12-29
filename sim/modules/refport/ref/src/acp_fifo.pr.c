/* PROVENANCE: the reference's own process model base/acp_fifo.pr.m, OPNET Modeler 14.5 standard model
 * library, turned into its C form by the reference's own tool in the reference VM:
 *   op_mko.exe -type pr -m acp_fifo -mod_dirs C:\Users\Docker\nlgen_pr
 * (12334 bytes, 415 lines as generated; sha256 6b86fc1aed1e83a2ab6c8e7021d6d4707519d497890a8526e4b557c63bd4a168).
 * The installation ships this model as a .pr.m only. Manifest row: model `acp_fifo` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum.
 * Not our work. Used under the permission recorded in sim/CONTRACT.md. Taken in by the bulk
 * import (sim/tools/opnet/bulk_import.py, sim/docs/bulk-import.md). Changes: this header; CR
 * removed.
 */
/* Process model C form file: acp_fifo.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char acp_fifo_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2B1A6A 6B2B1A6A 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

#define QUEUE_EMPTY     (op_q_empty ())
#define SVC_COMPLETION  op_intrpt_type () == OPC_INTRPT_SELF
#define ARRIVAL         op_intrpt_type () == OPC_INTRPT_STRM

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
	int                     		server_busy                                     ;
	double                  		service_rate                                    ;
	Objid                   		own_id                                          ;
	} acp_fifo_state;

#define server_busy             		op_sv_ptr->server_busy
#define service_rate            		op_sv_ptr->service_rate
#define own_id                  		op_sv_ptr->own_id

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	acp_fifo_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((acp_fifo_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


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
	void acp_fifo (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_acp_fifo_init (int * init_block_ptr);
	void _op_acp_fifo_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_acp_fifo_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_acp_fifo_alloc (VosT_Obtype, int);
	void _op_acp_fifo_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
acp_fifo (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (acp_fifo ());

		{
		/* Temporary Variables */
		Packet*          pkptr;
		double          pk_svc_time;
		int             insert_ok;
		/* End of Temporary Variables */


		FSM_ENTER ("acp_fifo")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (init) enter executives **/
			FSM_STATE_ENTER_FORCED_NOLABEL (0, "init", "acp_fifo [init enter execs]")
				FSM_PROFILE_SECTION_IN ("acp_fifo [init enter execs]", state0_enter_exec)
				{
				/* initially the server is idle */
				server_busy = 0;
				
				/* get queue module's own object id */
				own_id = op_id_self ();
				  						
				/* get assigned value of server processing rate */
				op_ima_obj_attr_get (own_id, "service_rate", &service_rate);
				
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** state (init) exit executives **/
			FSM_STATE_EXIT_FORCED (0, "init", "acp_fifo [init exit execs]")


			/** state (init) transition processing **/
			FSM_PROFILE_SECTION_IN ("acp_fifo [init trans conditions]", state0_trans_conds)
			FSM_INIT_COND (ARRIVAL)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("init")
			FSM_PROFILE_SECTION_OUT (state0_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 1, state1_enter_exec, ;, "ARRIVAL", "", "init", "arrival", " ", "acp_fifo [init -> arrival : ARRIVAL / ]")
				FSM_CASE_TRANSIT (1, 2, state2_enter_exec, ;, "default", "", "init", "idle", " ", "acp_fifo [init -> idle : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (arrival) enter executives **/
			FSM_STATE_ENTER_FORCED (1, "arrival", state1_enter_exec, "acp_fifo [arrival enter execs]")
				FSM_PROFILE_SECTION_IN ("acp_fifo [arrival enter execs]", state1_enter_exec)
				{
				
				/* acquire the arriving packet */
				/* multiple arriving streams are supported. */
				pkptr = op_pk_get (op_intrpt_strm ());
				
				
				/* attempt to enqueue the packet at tail of subqueue 0 */
				if (op_subq_pk_insert (0, pkptr, OPC_QPOS_TAIL) != OPC_QINS_OK)
				    {
				    /* the insertion failed (due to a full queue) */
				    /* deallocate the packet */
				    op_pk_destroy (pkptr);
				
					/* set flag indicating insertion fail */
					/* this flag is used to determine transition */
					/* out of this state */
				    insert_ok = 0;
				    }
				else{
					/* insertion was successful */
				    insert_ok = 1;
				    }
				
				
				}
				FSM_PROFILE_SECTION_OUT (state1_enter_exec)

			/** state (arrival) exit executives **/
			FSM_STATE_EXIT_FORCED (1, "arrival", "acp_fifo [arrival exit execs]")


			/** state (arrival) transition processing **/
			FSM_PROFILE_SECTION_IN ("acp_fifo [arrival trans conditions]", state1_trans_conds)
			FSM_INIT_COND (!server_busy && insert_ok)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("arrival")
			FSM_PROFILE_SECTION_OUT (state1_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 3, state3_enter_exec, ;, "!server_busy && insert_ok", "", "arrival", "svc_start", " ", "acp_fifo [arrival -> svc_start : !server_busy && insert_ok / ]")
				FSM_CASE_TRANSIT (1, 2, state2_enter_exec, ;, "default", "", "arrival", "idle", " ", "acp_fifo [arrival -> idle : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (idle) enter executives **/
			FSM_STATE_ENTER_UNFORCED (2, "idle", state2_enter_exec, "acp_fifo [idle enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (5,"acp_fifo")


			/** state (idle) exit executives **/
			FSM_STATE_EXIT_UNFORCED (2, "idle", "acp_fifo [idle exit execs]")


			/** state (idle) transition processing **/
			FSM_PROFILE_SECTION_IN ("acp_fifo [idle trans conditions]", state2_trans_conds)
			FSM_INIT_COND (ARRIVAL)
			FSM_TEST_COND (SVC_COMPLETION)
			FSM_TEST_LOGIC ("idle")
			FSM_PROFILE_SECTION_OUT (state2_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 1, state1_enter_exec, ;, "ARRIVAL", "", "idle", "arrival", " ", "acp_fifo [idle -> arrival : ARRIVAL / ]")
				FSM_CASE_TRANSIT (1, 4, state4_enter_exec, ;, "SVC_COMPLETION", "", "idle", "svc_compl", " ", "acp_fifo [idle -> svc_compl : SVC_COMPLETION / ]")
				}
				/*---------------------------------------------------------*/



			/** state (svc_start) enter executives **/
			FSM_STATE_ENTER_FORCED (3, "svc_start", state3_enter_exec, "acp_fifo [svc_start enter execs]")
				FSM_PROFILE_SECTION_IN ("acp_fifo [svc_start enter execs]", state3_enter_exec)
				{
				/* determine the time required to complete */
				/* service of the packet */
				pk_svc_time = 1.0 / service_rate;
				
				/* schedule an interrupt for this process */
				/* at the time where service ends. */
				op_intrpt_schedule_self (op_sim_time () + pk_svc_time, 0);
				
				/* the server is now busy. */
				server_busy = 1;
				
				
				}
				FSM_PROFILE_SECTION_OUT (state3_enter_exec)

			/** state (svc_start) exit executives **/
			FSM_STATE_EXIT_FORCED (3, "svc_start", "acp_fifo [svc_start exit execs]")


			/** state (svc_start) transition processing **/
			FSM_TRANSIT_FORCE (2, state2_enter_exec, ;, "default", "", "svc_start", "idle", " ", "acp_fifo [svc_start -> idle : default / ]")
				/*---------------------------------------------------------*/



			/** state (svc_compl) enter executives **/
			FSM_STATE_ENTER_FORCED (4, "svc_compl", state4_enter_exec, "acp_fifo [svc_compl enter execs]")
				FSM_PROFILE_SECTION_IN ("acp_fifo [svc_compl enter execs]", state4_enter_exec)
				{
				/* extract packet at head of queue */
				/* this is the packet just finishing service */
				pkptr = op_subq_pk_remove (0, OPC_QPOS_HEAD);
				
				/* forward the packet on stream 0, */
				/* causing an immediate interrupt at dest. */
				op_pk_send_forced (pkptr, 0);
				
				/* server is idle again. */
				server_busy = 0;
				}
				FSM_PROFILE_SECTION_OUT (state4_enter_exec)

			/** state (svc_compl) exit executives **/
			FSM_STATE_EXIT_FORCED (4, "svc_compl", "acp_fifo [svc_compl exit execs]")


			/** state (svc_compl) transition processing **/
			FSM_PROFILE_SECTION_IN ("acp_fifo [svc_compl trans conditions]", state4_trans_conds)
			FSM_INIT_COND (!QUEUE_EMPTY)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("svc_compl")
			FSM_PROFILE_SECTION_OUT (state4_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 3, state3_enter_exec, ;, "!QUEUE_EMPTY", "", "svc_compl", "svc_start", " ", "acp_fifo [svc_compl -> svc_start : !QUEUE_EMPTY / ]")
				FSM_CASE_TRANSIT (1, 2, state2_enter_exec, ;, "default", "", "svc_compl", "idle", " ", "acp_fifo [svc_compl -> idle : default / ]")
				}
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"acp_fifo")
		}
	}




void
_op_acp_fifo_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_acp_fifo_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_acp_fifo_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_acp_fifo_svar function. */
#undef server_busy
#undef service_rate
#undef own_id

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_acp_fifo_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_acp_fifo_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (acp_fifo)",
		sizeof (acp_fifo_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_acp_fifo_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	acp_fifo_state * ptr;
	FIN_MT (_op_acp_fifo_alloc (obtype))

	ptr = (acp_fifo_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "acp_fifo [init enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_acp_fifo_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	acp_fifo_state		*prs_ptr;

	FIN_MT (_op_acp_fifo_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (acp_fifo_state *)gen_ptr;

	if (strcmp ("server_busy" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->server_busy);
		FOUT
		}
	if (strcmp ("service_rate" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->service_rate);
		FOUT
		}
	if (strcmp ("own_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->own_id);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

