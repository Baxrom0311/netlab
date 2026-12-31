/* PROVENANCE: the reference's own process model docsis/docsis_cmts_rtp.pr.m, OPNET Modeler 14.5 standard model
 * library, turned into its C form by the reference's own tool in the reference VM:
 *   op_mko.exe -type pr -m docsis_cmts_rtp -mod_dirs C:\Users\Docker\nlgen_pr
 * (24186 bytes, 742 lines as generated; sha256 9a1fb7f1c0e1ab8d3a006bcf344b4a7734d43bd03d30e1c0f2bb75855b800565).
 * The installation ships this model as a .pr.m only. Manifest row: model `docsis_cmts_rtp` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum.
 * Not our work. Used under the permission recorded in sim/CONTRACT.md. Taken in by the bulk
 * import (sim/tools/opnet/bulk_import.py, sim/docs/bulk-import.md). Changes: this header; CR
 * removed.
 */
/* Process model C form file: docsis_cmts_rtp.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char docsis_cmts_rtp_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2B1A72 6B2B1A72 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

#include <math.h>
#include <stdlib.h>
#include <docsis.h>
#include <docsis_qos.h>

#define DOCSISC_RTP_TIMER_EXPIRED (-1.0)

#define DOCSISC_RTP_VIOL_GRANT 		"Grant cannot occur in idle state"
#define DOCSISC_RTP_VIOL_SETUP 		"Grant cannot be pending during setup()"
#define DOCSISC_RTP_VIOL_NILARG 	"Process invoked without arguments"
#define DOCSISC_RTP_VIOL_NILPARAM 	"Process created without parameters"
#define DOCSISC_RTP_VIOL_RESET 		"Grant still pending during reset operation"

#define IS_REQUEST 	(*aptr == DocsisC_Rtp_Type_Req)
#define IS_GRANT 	(*aptr == DocsisC_Rtp_Type_Grant)
#define PRIM_CLICK 	(*aptr == DocsisC_Rtp_Type_Click)

#define IS_EXPIRED 	(PRIM_CLICK && time_sync_interval == 0.0)

#define IS_CLICK 	(PRIM_CLICK && time_sync_interval != 0.0)

#define DOCSISC_RTP_PLL_DRIFT 	(1)
#define DOCSISC_RTP_PLL_LOCKED 	(2)

#define DOCSISC_RTP_CLICK_THRESHOLD 		(1000)
#define DOCSISC_RTP_EXCESSIVE_POLL_RATIO 	(0.67)

#define EVENT_PROLOG \
    { \
    aptr = (int*) op_pro_argmem_access(); \
    if (!aptr) \
		docsis_cmts_rtp_abort (DOCSISC_RTP_VIOL_NILARG); \
    if (PRIM_CLICK) \
		{ \
		current_time_delta = op_sim_time() - time_last_click; \
		if (first_map) {current_time_delta = 0.0; first_map = OPC_FALSE; } \
		time_last_click = op_sim_time(); \
		if (time_sync_interval != DOCSISC_RTP_TIMER_EXPIRED)\
			time_sync_interval = (time_sync_interval >= current_time_delta) \
			? time_sync_interval - current_time_delta  \
	        : 0.0; \
		time_poll_interval = (time_poll_interval >= current_time_delta) \
	    ? time_poll_interval - current_time_delta \
	    : 0.0; \
		} \
    }

#define DOCSISC_CMTS_EPSILON (100e-6)

#define reset 			docsis_cmts_rtp_reset
#define click			docsis_cmts_rtp_click
#define grant			docsis_cmts_rtp_grant
#define request			docsis_cmts_rtp_request
#define setup 			docsis_cmts_rtp_setup


static void 					docsis_cmts_rtp_reset (void);
static void 					docsis_cmts_rtp_click (int); 
static void 					docsis_cmts_rtp_grant (void);
static void 					docsis_cmts_rtp_request (void);
static void 					docsis_cmts_rtp_abort (const char*);
static void 					docsis_cmts_rtp_setup (double);

static int 				dbg_machine = -1;




 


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
	DocsisT_Rtp_Proc_Param	 		pbloc                                           ;	/* Parameters used to invoke this process by a parent process.	  */
	                        		                                                	/* This data structure contains poll interval, drift interval, 	 */
	                        		                                                	/* sync interval, attached SID, return region, and the 			       */
	                        		                                                	/* maximum poll interval.										                              */
	int*	                   		return_ptr                                      ;	/* Specifies whether a request should be granted in the MAP 	 */
	                        		                                                	/* which is just being created.									                      */
	double	                 		time_sync_interval                              ;	/* Time since the last synchronization.					 */
	double	                 		time_poll_interval                              ;	/* Time since the last polling.							 */
	double	                 		current_time_delta                              ;
	double	                 		active_poll_interval                            ;	/* Polling interval.									 */
	double	                 		time_last_click                                 ;	/* The last time a click event occurred.	 */
	int	                    		grant_pending                                   ;	/* Specifies whether a grant was asked for but not yet granted.	 */
	int	                    		request_expected                                ;	/* Specifies whether a request is expected.			 */
	int	                    		num_clicks                                      ;	/* Number of clicks. This is used to make sure that CM does not */
	                        		                                                	/* make too agressive reservations.								                     */
	int	                    		num_polls                                       ;	/* Number of polls. This is used to make sure that CM does not */
	                        		                                                	/* make too agressive reservations.								                    */
	int	                    		num_slips                                       ;	/* probably unnecesary */
	Boolean	                		in_locked_state                                 ;	/* probably unnecesary */
	int	                    		is_init                                         ;	/* probably unnecesary */
	Boolean	                		first_map                                       ;	/* Specifies whtehr this is the first MAP.				 */
	char *	                 		state_name                                      ;	/* Name of the current state.				 */
	} docsis_cmts_rtp_state;

#define pbloc                   		op_sv_ptr->pbloc
#define return_ptr              		op_sv_ptr->return_ptr
#define time_sync_interval      		op_sv_ptr->time_sync_interval
#define time_poll_interval      		op_sv_ptr->time_poll_interval
#define current_time_delta      		op_sv_ptr->current_time_delta
#define active_poll_interval    		op_sv_ptr->active_poll_interval
#define time_last_click         		op_sv_ptr->time_last_click
#define grant_pending           		op_sv_ptr->grant_pending
#define request_expected        		op_sv_ptr->request_expected
#define num_clicks              		op_sv_ptr->num_clicks
#define num_polls               		op_sv_ptr->num_polls
#define num_slips               		op_sv_ptr->num_slips
#define in_locked_state         		op_sv_ptr->in_locked_state
#define is_init                 		op_sv_ptr->is_init
#define first_map               		op_sv_ptr->first_map
#define state_name              		op_sv_ptr->state_name

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	docsis_cmts_rtp_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((docsis_cmts_rtp_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void 
docsis_cmts_rtp_setup (double x)
	/** This function is called during a transition to a lock state	**/
	/** It is used to reset state variables.						**/
    {
    FIN (docsis_cmts_rtp_setup (x));

    active_poll_interval = x;
	
    if (time_poll_interval > active_poll_interval)
		time_poll_interval = active_poll_interval;
    
    request_expected 		= 0;
    *return_ptr 			= 0;

    FOUT;
    }


static void 
docsis_cmts_rtp_abort (const char *p)
    {
	/** Abort a simulation after a problem has been detected.	**/
    FIN (docsis_cmts_rtp_abort (p));
    
    op_sim_end ("An error has been detected in", "DOCSIS CMTS RTP process (docsis_cmts_rtp.pr.m)", 
		"Assertion Violation", p);
    
    FOUT;
    }


static void 
docsis_cmts_rtp_request (void)
    {
	/** This function is called after a request has been received.	**/
	/** Reset state variables.										**/
    FIN (docsis_cmts_rtp_request ());
    
	/* There is a pending grant, but no expected request 	*/
	/* (multiple outstanding requests are not allowed).		*/
    grant_pending 		= 1;
    request_expected 	= 0;
    
	/* Reset time sync interval.	*/
	time_sync_interval = pbloc.sync_interval;

    FOUT;
    }


static void 
docsis_cmts_rtp_grant (void)
    {
	/** A grant has been inserted into the MAP.				**/
	/** Reset state variable indicating a pending request.	**/
    FIN (docsis_cmts_rtp_grant ());
    
    grant_pending = 0;

    FOUT;
    }


static void 
docsis_cmts_rtp_click (int cstate)
    {
	char 	print_array [80];
	/** This function is executed when the parent process 	**/
	/** creates a MAP message. It is used to determine 		**/
	/** whether a grant should be issued to this SID.		**/
    FIN (docsis_cmts_rtp_click (state));

    *return_ptr = 0;

    if (!grant_pending)
		{
		/** A grant is not pending.	**/
		if (request_expected)
			{
			/** A request is expected.	**/
						
			/** Ask for the grant to be issued.	**/
			
			/* slip a slot and retransmit */
			/* counter ++; */
			time_poll_interval += current_time_delta;
			*return_ptr 		= OPC_TRUE;
			num_slips++;
			}
		else
			{
			/** There is no pending request.	**/
			
			if (time_poll_interval <= DOCSISC_CMTS_EPSILON)
				{
				/** Since the poll interval is 0, ask for a grant to be issued.	**/
				*return_ptr = OPC_TRUE;
				time_poll_interval = active_poll_interval;
				
				if (cstate == DOCSISC_RTP_PLL_LOCKED)
					{
					/* Request is expected now.	*/
					request_expected = OPC_TRUE;
					}
				}
			}
		}
    
    if (*return_ptr)
		{
		num_polls++;
		}

    if (num_clicks++ > DOCSISC_RTP_CLICK_THRESHOLD)
		{
		/** Make sure that the station does not ask for resources too agressivelly.	*/
		
		double excessive_thresh = 
			(double) num_clicks * DOCSISC_RTP_EXCESSIVE_POLL_RATIO;

		if (num_polls > (int) excessive_thresh)
			{
			strcpy (print_array,"Polling ratio too high on steady-state basis"); 
			
			/* commented for testing purposes.	*/
			/*docsis_cmts_rtp_abort (print_array);*/
			}
		}

    FOUT;
    }


static void 
docsis_cmts_rtp_reset (void)
    {
    double rv;
    
	/** Reset state variables.	**/
    FIN (docsis_cmts_rtp_reset ());

    time_last_click 	= op_sim_time();
    current_time_delta 	= 0.0;

    time_sync_interval 	= DOCSISC_RTP_TIMER_EXPIRED;
	
    rv 					= (double)(rand () & 0xffff) / 65536.0;
    time_poll_interval 	= rv * pbloc.poll_interval;

    grant_pending = 0;

    docsis_cmts_rtp_setup (pbloc.poll_interval);
    
    in_locked_state = 0;
    is_init 		= 0;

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
	void docsis_cmts_rtp (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_docsis_cmts_rtp_init (int * init_block_ptr);
	void _op_docsis_cmts_rtp_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_docsis_cmts_rtp_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_docsis_cmts_rtp_alloc (VosT_Obtype, int);
	void _op_docsis_cmts_rtp_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
docsis_cmts_rtp (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (docsis_cmts_rtp ());

		{
		/* Temporary Variables */
		int*						aptr;
		DocsisT_Rtp_Proc_Param*		rp_ptr;
		char						print_array [80];
		/* End of Temporary Variables */


		FSM_ENTER ("docsis_cmts_rtp")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (init) enter executives **/
			FSM_STATE_ENTER_FORCED_NOLABEL (0, "init", "docsis_cmts_rtp [init enter execs]")
				FSM_PROFILE_SECTION_IN ("docsis_cmts_rtp [init enter execs]", state0_enter_exec)
				{
				/*****************************************************************************/
				/**																			**/
				/** Initialize state variables. Read parent-to-child memory.				**/
				/**																			**/
				/*****************************************************************************/
				
				/* Access the information stored in teh parent-to-child memory.	*/
				rp_ptr = (DocsisT_Rtp_Proc_Param*) op_pro_parmem_access ();
				
				if (!rp_ptr)
				    {
					/** Parent-to-child memory points to an invalid memory.	**/
					
					/* Abort the simulation.	*/
					strcpy ( print_array,DOCSISC_RTP_VIOL_NILPARAM); 
					
				    docsis_cmts_rtp_abort (print_array);
				    }
				
				/* Initialize state varaibles.	*/
				pbloc.poll_interval 	= rp_ptr->poll_interval;
				pbloc.sync_interval 	= rp_ptr->sync_interval;
				pbloc.drift_interval 	= rp_ptr->drift_interval;
				pbloc.attached_sid 		= rp_ptr->attached_sid;
				
				return_ptr = &rp_ptr->return_region;
				
				num_slips	= 0;
				num_clicks 	= 0;
				num_polls 	= 0;
				
				time_last_click = op_sim_time();
				
				current_time_delta = 0.0;
				
				first_map 	= 1;
				is_init 	= 1;
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** state (init) exit executives **/
			FSM_STATE_EXIT_FORCED (0, "init", "docsis_cmts_rtp [init exit execs]")


			/** state (init) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, reset();, "default", "reset()", "init", "idle", "tr_0", "docsis_cmts_rtp [init -> idle : default / reset()]")
				/*---------------------------------------------------------*/



			/** state (idle) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "idle", state1_enter_exec, "docsis_cmts_rtp [idle enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"docsis_cmts_rtp")


			/** state (idle) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "idle", "docsis_cmts_rtp [idle exit execs]")
				FSM_PROFILE_SECTION_IN ("docsis_cmts_rtp [idle exit execs]", state1_exit_exec)
				{
				EVENT_PROLOG;
				}
				FSM_PROFILE_SECTION_OUT (state1_exit_exec)


			/** state (idle) transition processing **/
			FSM_PROFILE_SECTION_IN ("docsis_cmts_rtp [idle trans conditions]", state1_trans_conds)
			FSM_INIT_COND (IS_REQUEST)
			FSM_TEST_COND (IS_CLICK)
			FSM_TEST_COND (IS_GRANT)
			FSM_TEST_LOGIC ("idle")
			FSM_PROFILE_SECTION_OUT (state1_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 3, state3_enter_exec, setup(pbloc.drift_interval); request();, "IS_REQUEST", "setup(pbloc.drift_interval); request()", "idle", "track", "tr_1", "docsis_cmts_rtp [idle -> track : IS_REQUEST / setup(pbloc.drift_interval); request()]")
				FSM_CASE_TRANSIT (1, 1, state1_enter_exec, click(DOCSISC_RTP_PLL_DRIFT);, "IS_CLICK", "click(DOCSISC_RTP_PLL_DRIFT)", "idle", "idle", "tr_7", "docsis_cmts_rtp [idle -> idle : IS_CLICK / click(DOCSISC_RTP_PLL_DRIFT)]")
				FSM_CASE_TRANSIT (2, 1, state1_enter_exec, grant();, "IS_GRANT", "grant()", "idle", "idle", "tr_16", "docsis_cmts_rtp [idle -> idle : IS_GRANT / grant()]")
				}
				/*---------------------------------------------------------*/



			/** state (lock) enter executives **/
			FSM_STATE_ENTER_UNFORCED (2, "lock", state2_enter_exec, "docsis_cmts_rtp [lock enter execs]")
				FSM_PROFILE_SECTION_IN ("docsis_cmts_rtp [lock enter execs]", state2_enter_exec)
				{
				if (!in_locked_state && IS_REQUEST)
				    {
				    in_locked_state = OPC_TRUE;
				    }
				}
				FSM_PROFILE_SECTION_OUT (state2_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (5,"docsis_cmts_rtp")


			/** state (lock) exit executives **/
			FSM_STATE_EXIT_UNFORCED (2, "lock", "docsis_cmts_rtp [lock exit execs]")
				FSM_PROFILE_SECTION_IN ("docsis_cmts_rtp [lock exit execs]", state2_exit_exec)
				{
				EVENT_PROLOG;
				}
				FSM_PROFILE_SECTION_OUT (state2_exit_exec)


			/** state (lock) transition processing **/
			FSM_PROFILE_SECTION_IN ("docsis_cmts_rtp [lock trans conditions]", state2_trans_conds)
			FSM_INIT_COND (IS_EXPIRED)
			FSM_TEST_COND (IS_GRANT)
			FSM_TEST_COND (IS_REQUEST)
			FSM_TEST_COND (IS_CLICK)
			FSM_TEST_LOGIC ("lock")
			FSM_PROFILE_SECTION_OUT (state2_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 1, state1_enter_exec, reset();, "IS_EXPIRED", "reset()", "lock", "idle", "tr_4", "docsis_cmts_rtp [lock -> idle : IS_EXPIRED / reset()]")
				FSM_CASE_TRANSIT (1, 2, state2_enter_exec, grant();, "IS_GRANT", "grant()", "lock", "lock", "tr_14", "docsis_cmts_rtp [lock -> lock : IS_GRANT / grant()]")
				FSM_CASE_TRANSIT (2, 2, state2_enter_exec, request();, "IS_REQUEST", "request()", "lock", "lock", "tr_18", "docsis_cmts_rtp [lock -> lock : IS_REQUEST / request()]")
				FSM_CASE_TRANSIT (3, 2, state2_enter_exec, click(DOCSISC_RTP_PLL_LOCKED);, "IS_CLICK", "click(DOCSISC_RTP_PLL_LOCKED)", "lock", "lock", "tr_22", "docsis_cmts_rtp [lock -> lock : IS_CLICK / click(DOCSISC_RTP_PLL_LOCKED)]")
				}
				/*---------------------------------------------------------*/



			/** state (track) enter executives **/
			FSM_STATE_ENTER_UNFORCED (3, "track", state3_enter_exec, "docsis_cmts_rtp [track enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (7,"docsis_cmts_rtp")


			/** state (track) exit executives **/
			FSM_STATE_EXIT_UNFORCED (3, "track", "docsis_cmts_rtp [track exit execs]")
				FSM_PROFILE_SECTION_IN ("docsis_cmts_rtp [track exit execs]", state3_exit_exec)
				{
				EVENT_PROLOG;
				}
				FSM_PROFILE_SECTION_OUT (state3_exit_exec)


			/** state (track) transition processing **/
			FSM_PROFILE_SECTION_IN ("docsis_cmts_rtp [track trans conditions]", state3_trans_conds)
			FSM_INIT_COND (IS_EXPIRED)
			FSM_TEST_COND (IS_REQUEST)
			FSM_TEST_COND (IS_CLICK)
			FSM_TEST_COND (IS_GRANT)
			FSM_TEST_LOGIC ("track")
			FSM_PROFILE_SECTION_OUT (state3_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 1, state1_enter_exec, reset();, "IS_EXPIRED", "reset()", "track", "idle", "tr_2", "docsis_cmts_rtp [track -> idle : IS_EXPIRED / reset()]")
				FSM_CASE_TRANSIT (1, 2, state2_enter_exec, setup(pbloc.poll_interval);request();, "IS_REQUEST", "setup(pbloc.poll_interval);request()", "track", "lock", "tr_3", "docsis_cmts_rtp [track -> lock : IS_REQUEST / setup(pbloc.poll_interval);request()]")
				FSM_CASE_TRANSIT (2, 3, state3_enter_exec, click(DOCSISC_RTP_PLL_DRIFT);, "IS_CLICK", "click(DOCSISC_RTP_PLL_DRIFT)", "track", "track", "tr_9", "docsis_cmts_rtp [track -> track : IS_CLICK / click(DOCSISC_RTP_PLL_DRIFT)]")
				FSM_CASE_TRANSIT (3, 3, state3_enter_exec, grant();, "IS_GRANT", "grant()", "track", "track", "tr_12", "docsis_cmts_rtp [track -> track : IS_GRANT / grant()]")
				}
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"docsis_cmts_rtp")
		}
	}




void
_op_docsis_cmts_rtp_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_docsis_cmts_rtp_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_docsis_cmts_rtp_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_docsis_cmts_rtp_svar function. */
#undef pbloc
#undef return_ptr
#undef time_sync_interval
#undef time_poll_interval
#undef current_time_delta
#undef active_poll_interval
#undef time_last_click
#undef grant_pending
#undef request_expected
#undef num_clicks
#undef num_polls
#undef num_slips
#undef in_locked_state
#undef is_init
#undef first_map
#undef state_name

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_docsis_cmts_rtp_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_docsis_cmts_rtp_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (docsis_cmts_rtp)",
		sizeof (docsis_cmts_rtp_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_docsis_cmts_rtp_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	docsis_cmts_rtp_state * ptr;
	FIN_MT (_op_docsis_cmts_rtp_alloc (obtype))

	ptr = (docsis_cmts_rtp_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "docsis_cmts_rtp [init enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_docsis_cmts_rtp_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	docsis_cmts_rtp_state		*prs_ptr;

	FIN_MT (_op_docsis_cmts_rtp_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (docsis_cmts_rtp_state *)gen_ptr;

	if (strcmp ("pbloc" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->pbloc);
		FOUT
		}
	if (strcmp ("return_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->return_ptr);
		FOUT
		}
	if (strcmp ("time_sync_interval" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->time_sync_interval);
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
	if (strcmp ("active_poll_interval" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->active_poll_interval);
		FOUT
		}
	if (strcmp ("time_last_click" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->time_last_click);
		FOUT
		}
	if (strcmp ("grant_pending" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->grant_pending);
		FOUT
		}
	if (strcmp ("request_expected" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->request_expected);
		FOUT
		}
	if (strcmp ("num_clicks" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->num_clicks);
		FOUT
		}
	if (strcmp ("num_polls" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->num_polls);
		FOUT
		}
	if (strcmp ("num_slips" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->num_slips);
		FOUT
		}
	if (strcmp ("in_locked_state" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->in_locked_state);
		FOUT
		}
	if (strcmp ("is_init" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->is_init);
		FOUT
		}
	if (strcmp ("first_map" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->first_map);
		FOUT
		}
	if (strcmp ("state_name" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->state_name);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

