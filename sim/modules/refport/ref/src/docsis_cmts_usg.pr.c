/* PROVENANCE: the reference's own process model docsis/docsis_cmts_usg.pr.m, OPNET Modeler 14.5 standard model
 * library, turned into its C form by the reference's own tool in the reference VM:
 *   op_mko.exe -type pr -m docsis_cmts_usg -mod_dirs C:\Users\Docker\nlgen_pr
 * (14331 bytes, 472 lines as generated; sha256 e7312eb0bedb8c893cd0fb644f8ca34330f52be2b49affb4b6d8cdb9508fed49).
 * The installation ships this model as a .pr.m only. Manifest row: model `docsis_cmts_usg` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum.
 * Not our work. Used under the permission recorded in sim/CONTRACT.md. Taken in by the bulk
 * import (sim/tools/opnet/bulk_import.py, sim/docs/bulk-import.md). Changes: this header; CR
 * removed.
 */
/* Process model C form file: docsis_cmts_usg.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char docsis_cmts_usg_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2B1A74 6B2B1A74 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

#include <stdlib.h>
#include "opnet.h"
#include <docsis_qos.h>

#define USG_VIOL_NILARG 			0
#define USG_VIOL_NILPARAM 			1

#define PRIM_CLICK (*aptr == DocsisC_Usg_Type_Click)
#define IS_CLICK (PRIM_CLICK)

#define PRIM_GRANT (*aptr == DocsisC_Usg_Type_Grant)
#define IS_GRANT (PRIM_GRANT)

#define EVENT_PROLOG \
    { \
    aptr = (int*) op_pro_argmem_access(); \
    if (!aptr) \
		docsis_cmts_usg_abort (USG_VIOL_NILARG); \
    if (PRIM_CLICK) \
		{ \
		current_time_delta = op_sim_time() - time_last_click; \
		if (first_map == OPC_TRUE) { current_time_delta = 0.0; first_map = OPC_FALSE; } \
		time_last_click = op_sim_time(); \
		time_poll_interval -= current_time_delta; \
	} \
    }

#define reset 			docsis_cmts_usg_reset
#define click			docsis_cmts_usg_click
#define grant			docsis_cmts_usg_grant

static void 		docsis_cmts_usg_reset (void);
static void 		docsis_cmts_usg_click (void);
static void 		docsis_cmts_usg_grant (void); 
static void 		docsis_cmts_usg_abort (int	code);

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
	DocsisT_Usg_Proc_Param	 		pbloc                                           ;	/* Process parameters, contain poll interval attached SID	 */
	                        		                                                	/* and return value.										                             */
	int*	                   		return_code_ptr                                 ;	/* Stores a falg specifying whether a grant for this SID	 */
	                        		                                                	/* should be issued.										                            */
	double	                 		time_poll_interval                              ;	/* Time difference between the time since the last click and 	 */
	                        		                                                	/* the poll interval.											                               */
	                        		                                                	/* A grant should be issued anytime this value is <= 0 sec.		  */
	double	                 		current_time_delta                              ;	/* Time since the last click.								 */
	double	                 		time_last_click                                 ;	/* Time when the last click was executed (click = time when a	 */
	                        		                                                	/* MAP is being created.										                             */
	int	                    		grant_expected                                  ;	/* Specifies whether a grant is expected (meaning a grant was 	 */
	                        		                                                	/* requested during the last click, and the grant was not yet 	 */
	                        		                                                	/* issued.														                                        */
	Boolean	                		first_map                                       ;	/* Specifies whether the current MAP is the first MAP.	 */
	} docsis_cmts_usg_state;

#define pbloc                   		op_sv_ptr->pbloc
#define return_code_ptr         		op_sv_ptr->return_code_ptr
#define time_poll_interval      		op_sv_ptr->time_poll_interval
#define current_time_delta      		op_sv_ptr->current_time_delta
#define time_last_click         		op_sv_ptr->time_last_click
#define grant_expected          		op_sv_ptr->grant_expected
#define first_map               		op_sv_ptr->first_map

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	docsis_cmts_usg_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((docsis_cmts_usg_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void 
docsis_cmts_usg_abort (int code)
    {
	/** There is a problem. Abort the simulation.	**/
    FIN (docsis_cmts_usg_abort());
	
	if (code == USG_VIOL_NILARG)
		{  
		op_sim_end ("Error in the DOCSIS CMTS USG process", 
			"Process invoked without arguments", OPC_NIL, OPC_NIL);
		}
	else
		{
		op_sim_end ("Error in the DOCSIS CMTS USG process", 
			"Process created without parameters", OPC_NIL, OPC_NIL);
		}
	
    FOUT;
    }


static void
docsis_cmts_usg_click (void)
    {
	/** This function is invoked when CMTS creates a MAP.	**/
	/** It is called to find out whether a slot should be	**/
	/** granted in the MAP, which is now being created.		**/
	/** The function returns OPC_TRUE if a slot should be	**/
	/** granted, otherwise it return OPC_FALSE.				**/
	FIN (docsis_cmts_usg_click ());

	/* Initialize the return code.	*/
    *return_code_ptr = OPC_FALSE;
		
    if (grant_expected > 0)
		{
		/* A grant is expected.	*/
		*return_code_ptr = grant_expected;
		}

    if (time_poll_interval <= 0.0)
		{
		/** Timer expired. It is again time to issue a grant.	**/
		
		/* Time between polls is greater than the difference	*/
		/* between the current time and the last time a grant	*/
		/* was issued.											*/
		*return_code_ptr 	= ++grant_expected;
		time_poll_interval += pbloc.poll_interval;
		}
	
    FOUT;
    }


static void 
docsis_cmts_usg_reset (void)
    {
    double	 rv;
    
	/** Reset state variables.	**/
    FIN (docsis_cmts_usg_reset ());

    time_last_click 	= op_sim_time();
    current_time_delta 	= 0.0;

    rv = (double)(rand () & 0xffff) / 65536.0;
    time_poll_interval = rv * pbloc.poll_interval;

    grant_expected 	= 0;
    first_map 		= OPC_TRUE;
	
    FOUT;
    }


static void 
docsis_cmts_usg_grant (void)
    {
	/** A grant was received, decrement the number of pending grants.	**/
    FIN (docsis_cmts_usg_grant ());

    grant_expected--;
	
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
	void docsis_cmts_usg (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_docsis_cmts_usg_init (int * init_block_ptr);
	void _op_docsis_cmts_usg_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_docsis_cmts_usg_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_docsis_cmts_usg_alloc (VosT_Obtype, int);
	void _op_docsis_cmts_usg_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
docsis_cmts_usg (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (docsis_cmts_usg ());

		{
		/* Temporary Variables */
		int*							aptr;
		DocsisT_Usg_Proc_Param*			us_ptr;
		/* End of Temporary Variables */


		FSM_ENTER ("docsis_cmts_usg")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (init) enter executives **/
			FSM_STATE_ENTER_FORCED_NOLABEL (0, "init", "docsis_cmts_usg [init enter execs]")
				FSM_PROFILE_SECTION_IN ("docsis_cmts_usg [init enter execs]", state0_enter_exec)
				{
				/*****************************************************************************/
				/**																			**/
				/** Initialize state variables. Read parent-to-child memory.				**/
				/**																			**/
				/*****************************************************************************/
				
				/* Get a pointer to parent-to-child shared memory.	*/
				us_ptr = (DocsisT_Usg_Proc_Param*) op_pro_parmem_access ();
				
				if (!us_ptr)
				    {
					/** The pointer is invalid. Abort the simulation.	*/
				    docsis_cmts_usg_abort (USG_VIOL_NILPARAM);
				    }
				
				/* Set state variables.	*/
				pbloc.poll_interval 	= us_ptr->poll_interval;
				pbloc.attached_sid 		= us_ptr->attached_sid;
				
				return_code_ptr 		= &(us_ptr->return_region);
					
				first_map = OPC_TRUE;
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** state (init) exit executives **/
			FSM_STATE_EXIT_FORCED (0, "init", "docsis_cmts_usg [init exit execs]")


			/** state (init) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, reset();, "default", "reset()", "init", "sleep", "tr_0", "docsis_cmts_usg [init -> sleep : default / reset()]")
				/*---------------------------------------------------------*/



			/** state (sleep) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "sleep", state1_enter_exec, "docsis_cmts_usg [sleep enter execs]")
				FSM_PROFILE_SECTION_IN ("docsis_cmts_usg [sleep enter execs]", state1_enter_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state1_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"docsis_cmts_usg")


			/** state (sleep) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "sleep", "docsis_cmts_usg [sleep exit execs]")
				FSM_PROFILE_SECTION_IN ("docsis_cmts_usg [sleep exit execs]", state1_exit_exec)
				{
				EVENT_PROLOG;
				
				}
				FSM_PROFILE_SECTION_OUT (state1_exit_exec)


			/** state (sleep) transition processing **/
			FSM_PROFILE_SECTION_IN ("docsis_cmts_usg [sleep trans conditions]", state1_trans_conds)
			FSM_INIT_COND (IS_CLICK)
			FSM_TEST_COND (IS_GRANT)
			FSM_TEST_LOGIC ("sleep")
			FSM_PROFILE_SECTION_OUT (state1_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 1, state1_enter_exec, click();, "IS_CLICK", "click()", "sleep", "sleep", "tr_3", "docsis_cmts_usg [sleep -> sleep : IS_CLICK / click()]")
				FSM_CASE_TRANSIT (1, 1, state1_enter_exec, grant();, "IS_GRANT", "grant()", "sleep", "sleep", "tr_5", "docsis_cmts_usg [sleep -> sleep : IS_GRANT / grant()]")
				}
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"docsis_cmts_usg")
		}
	}




void
_op_docsis_cmts_usg_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_docsis_cmts_usg_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_docsis_cmts_usg_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_docsis_cmts_usg_svar function. */
#undef pbloc
#undef return_code_ptr
#undef time_poll_interval
#undef current_time_delta
#undef time_last_click
#undef grant_expected
#undef first_map

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_docsis_cmts_usg_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_docsis_cmts_usg_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (docsis_cmts_usg)",
		sizeof (docsis_cmts_usg_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_docsis_cmts_usg_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	docsis_cmts_usg_state * ptr;
	FIN_MT (_op_docsis_cmts_usg_alloc (obtype))

	ptr = (docsis_cmts_usg_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "docsis_cmts_usg [init enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_docsis_cmts_usg_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	docsis_cmts_usg_state		*prs_ptr;

	FIN_MT (_op_docsis_cmts_usg_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (docsis_cmts_usg_state *)gen_ptr;

	if (strcmp ("pbloc" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->pbloc);
		FOUT
		}
	if (strcmp ("return_code_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->return_code_ptr);
		FOUT
		}
	if (strcmp ("time_poll_interval" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->time_poll_interval);
		FOUT
		}
	if (strcmp ("current_time_delta" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->current_time_delta);
		FOUT
		}
	if (strcmp ("time_last_click" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->time_last_click);
		FOUT
		}
	if (strcmp ("grant_expected" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->grant_expected);
		FOUT
		}
	if (strcmp ("first_map" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->first_map);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

