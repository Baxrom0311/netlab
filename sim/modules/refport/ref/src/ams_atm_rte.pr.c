/* PROVENANCE: the reference's own process model atm/ams_atm_rte.pr.m, OPNET Modeler 14.5 standard model library,
 * turned into its C form by the reference's own tool in the reference VM on 2026-12-22:
 *   op_mko.exe -type pr -m ams_atm_rte -mod_dirs C:\Users\Docker\nlgen_pr
 * (13491 bytes, 435 lines as generated; sha256 a28a3c753178b147463bb2c2ab4dcbb49a4d883b466ae37a204c41ddfbb69c18).
 * The installation ships this model as a .pr.m only. Manifest row: model `ams_atm_rte` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum; eight
 * models that DO ship a .pr.c were regenerated the same way and each differs from the shipped
 * file in the stamp line only. Not our work. Used under the permission recorded in
 * sim/CONTRACT.md. Changes: this header; CR removed.
 */
/* Process model C form file: ams_atm_rte.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char ams_atm_rte_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2B1A52 6B2B1A52 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

#include <ams_interfaces_v2.h>
#include <ams_atm_interfaces_v3.h>
#include <ams_atm_api.h>
#include <ams_atm_address_support.h>
#include <ams_atm_sim_attr_cache.h>
#include <pnni.h>
#include <pnni_tdb_ptypes.h>
#include <pnni_nbr_fsm.h>
#include <pnni_rte_ptypes.h>

#define DV_Based_Rte	(dyn_rte_protocol == AmsC_Rte_Protocol_DVDR)
#define Exp_PNNI		(dyn_rte_protocol == AmsC_Rte_Protocol_Exp_PNNI)
#define FM_PNNI			(dyn_rte_protocol == AmsC_Rte_Protocol_An_PNNI)

static void				ams_atm_dr_intrpt_regsiter (void);

extern void				pnni_rte_routing_protocol_set (AmsT_Rte_Protocol);

extern void				pnni_mem_init (void);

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
	AmsT_Rte_Protocol	      		dyn_rte_protocol                                ;	/* What is the dynamic routing protocol used in this network.  */
	                        		                                                	/* It can be either (a) PNNI or (b) DV-based.                  */
	Prohandle	              		dyn_rte_prohandle                               ;	/* Process handle to the dynamic routing protocol specified in this  */
	                        		                                                	/* network                                                           */
	Prohandle	              		my_prohandle                                    ;	/* Own Process Handle  */
	} ams_atm_rte_state;

#define dyn_rte_protocol        		op_sv_ptr->dyn_rte_protocol
#define dyn_rte_prohandle       		op_sv_ptr->dyn_rte_prohandle
#define my_prohandle            		op_sv_ptr->my_prohandle

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	ams_atm_rte_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((ams_atm_rte_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void
ams_atm_dr_intrpt_regsiter (void)
	{
	/** Regsiter all interrupt types to be steered   	**/
	/** automatically towards the correct child process	**/
	/** without interrupting the parent					**/
	FIN (ams_atm_dr_intrpt_regsiter (void))
		
	/* The two interrupts expected by the routing 		*/
	/* processes are stream interrupts (packet arrivals)*/
	/* and remote interrupts.							*/
	op_intrpt_type_register (OPC_INTRPT_STRM, 	dyn_rte_prohandle);
	op_intrpt_type_register (OPC_INTRPT_RECOVER,dyn_rte_prohandle);
	op_intrpt_type_register (OPC_INTRPT_FAIL, 	dyn_rte_prohandle);
	op_intrpt_type_register (OPC_INTRPT_REMOTE, dyn_rte_prohandle);		
	op_intrpt_type_register (OPC_INTRPT_ENDSIM, dyn_rte_prohandle);
	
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
	void ams_atm_rte (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_ams_atm_rte_init (int * init_block_ptr);
	void _op_ams_atm_rte_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_ams_atm_rte_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_ams_atm_rte_alloc (VosT_Obtype, int);
	void _op_ams_atm_rte_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
ams_atm_rte (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (ams_atm_rte ());

		{
		/* Temporary Variables */
		int					rte_protocol = 0;
		PnniT_Ptc_Mem*		ptc_mem_ptr = OPC_NIL;
		char				temp_str [128];
		/* End of Temporary Variables */


		FSM_ENTER ("ams_atm_rte")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (Init) enter executives **/
			FSM_STATE_ENTER_FORCED_NOLABEL (0, "Init", "ams_atm_rte [Init enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_rte [Init enter execs]", state0_enter_exec)
				{
				/* My prohandle	*/
				my_prohandle = op_pro_self ();
				
				pnni_mem_init ();
				
				/* What is the dynamic routing protocol used in this network. */
				/* It can be either (a) PNNI or (b) DV-based.                 */
				rte_protocol = ams_atm_DRP_sim_attr_get (OPC_FALSE);
				
				if (rte_protocol == 0)
					{
					dyn_rte_protocol = AmsC_Rte_Protocol_DVDR;
					strcpy (temp_str, "Distance Vector Routing");
					op_pro_tag_set (my_prohandle, temp_str);
					}
				else if (rte_protocol == 1)
					{
					dyn_rte_protocol = AmsC_Rte_Protocol_Exp_PNNI;
					strcpy (temp_str, "Explicit PNNI Routing");
					op_pro_tag_set (my_prohandle, temp_str);
					}
				else
					{
					dyn_rte_protocol = AmsC_Rte_Protocol_An_PNNI;
					strcpy (temp_str, "Fast Mode PNNI Routing");
					op_pro_tag_set (my_prohandle, temp_str);
					}
				
				/* Set the routing protocol globally	*/
				pnni_rte_routing_protocol_set (dyn_rte_protocol);
				
				
				/* Just transition to the appropriate state based on 	*/
				/* the configured dynamic routing protocol is			*/
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** state (Init) exit executives **/
			FSM_STATE_EXIT_FORCED (0, "Init", "ams_atm_rte [Init exit execs]")


			/** state (Init) transition processing **/
			FSM_PROFILE_SECTION_IN ("ams_atm_rte [Init trans conditions]", state0_trans_conds)
			FSM_INIT_COND (DV_Based_Rte)
			FSM_TEST_COND (Exp_PNNI)
			FSM_TEST_COND (FM_PNNI)
			FSM_TEST_LOGIC ("Init")
			FSM_PROFILE_SECTION_OUT (state0_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 1, state1_enter_exec, ;, "DV_Based_Rte", "", "Init", "DV_based", "tr_0", "ams_atm_rte [Init -> DV_based : DV_Based_Rte / ]")
				FSM_CASE_TRANSIT (1, 2, state2_enter_exec, ;, "Exp_PNNI", "", "Init", "Exp_PNNI", "tr_2", "ams_atm_rte [Init -> Exp_PNNI : Exp_PNNI / ]")
				FSM_CASE_TRANSIT (2, 3, state3_enter_exec, ;, "FM_PNNI", "", "Init", "FM_PNNI", "tr_6", "ams_atm_rte [Init -> FM_PNNI : FM_PNNI / ]")
				}
				/*---------------------------------------------------------*/



			/** state (DV_based) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "DV_based", state1_enter_exec, "ams_atm_rte [DV_based enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_rte [DV_based enter execs]", state1_enter_exec)
				{
				/* Create the process for  distance vector based 	*/
				/* dynamic  routing protocol						*/
				dyn_rte_prohandle = op_pro_create ("ams_atm_dr_v3", 
													OPC_NIL /* No data passed */);
				
				/* Regsiter all interrupts such that they're steered */
				/* automatically towards the correct child process	 */
				/* without interrupting the parent					 */
				ams_atm_dr_intrpt_regsiter ();
				
				/* Invoke the process so that can initialize itself	*/
				op_pro_invoke (dyn_rte_prohandle, OPC_NIL);
				}
				FSM_PROFILE_SECTION_OUT (state1_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"ams_atm_rte")


			/** state (DV_based) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "DV_based", "ams_atm_rte [DV_based exit execs]")


			/** state (DV_based) transition processing **/
			FSM_TRANSIT_MISSING ("DV_based")
				/*---------------------------------------------------------*/



			/** state (Exp_PNNI) enter executives **/
			FSM_STATE_ENTER_UNFORCED (2, "Exp_PNNI", state2_enter_exec, "ams_atm_rte [Exp_PNNI enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_rte [Exp_PNNI enter execs]", state2_enter_exec)
				{
				/* Create the process for PNNI routing	*/
				ptc_mem_ptr = pnni_support_ptc_mem_create ();
				
				dyn_rte_prohandle = op_pro_create ("pnni_node_mgr", ptc_mem_ptr);
				
				/* Regsiter all interrupts such that they're steered */
				/* automatically towards the correct child process	 */
				/* without interrupting the parent					 */
				ams_atm_dr_intrpt_regsiter ();
				
				/* Invoke the process so that can initialize itself	*/
				op_pro_invoke (dyn_rte_prohandle, OPC_NIL);
				}
				FSM_PROFILE_SECTION_OUT (state2_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (5,"ams_atm_rte")


			/** state (Exp_PNNI) exit executives **/
			FSM_STATE_EXIT_UNFORCED (2, "Exp_PNNI", "ams_atm_rte [Exp_PNNI exit execs]")


			/** state (Exp_PNNI) transition processing **/
			FSM_TRANSIT_MISSING ("Exp_PNNI")
				/*---------------------------------------------------------*/



			/** state (FM_PNNI) enter executives **/
			FSM_STATE_ENTER_UNFORCED (3, "FM_PNNI", state3_enter_exec, "ams_atm_rte [FM_PNNI enter execs]")
				FSM_PROFILE_SECTION_IN ("ams_atm_rte [FM_PNNI enter execs]", state3_enter_exec)
				{
				/* Create the process for Fast-Mode PNNI routing	*/
				dyn_rte_prohandle = op_pro_create ("pnni_rte", OPC_NIL);
				
				/* Regsiter all interrupts such that they're steered */
				/* automatically towards the correct child process	 */
				/* without interrupting the parent					 */
				ams_atm_dr_intrpt_regsiter ();
				
				/* Invoke the process so that can initialize itself	*/
				op_pro_invoke (dyn_rte_prohandle, OPC_NIL);
				}
				FSM_PROFILE_SECTION_OUT (state3_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (7,"ams_atm_rte")


			/** state (FM_PNNI) exit executives **/
			FSM_STATE_EXIT_UNFORCED (3, "FM_PNNI", "ams_atm_rte [FM_PNNI exit execs]")


			/** state (FM_PNNI) transition processing **/
			FSM_TRANSIT_MISSING ("FM_PNNI")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"ams_atm_rte")
		}
	}




void
_op_ams_atm_rte_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_ams_atm_rte_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_ams_atm_rte_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_ams_atm_rte_svar function. */
#undef dyn_rte_protocol
#undef dyn_rte_prohandle
#undef my_prohandle

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_ams_atm_rte_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_ams_atm_rte_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (ams_atm_rte)",
		sizeof (ams_atm_rte_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_ams_atm_rte_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	ams_atm_rte_state * ptr;
	FIN_MT (_op_ams_atm_rte_alloc (obtype))

	ptr = (ams_atm_rte_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "ams_atm_rte [Init enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_ams_atm_rte_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	ams_atm_rte_state		*prs_ptr;

	FIN_MT (_op_ams_atm_rte_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (ams_atm_rte_state *)gen_ptr;

	if (strcmp ("dyn_rte_protocol" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->dyn_rte_protocol);
		FOUT
		}
	if (strcmp ("dyn_rte_prohandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->dyn_rte_prohandle);
		FOUT
		}
	if (strcmp ("my_prohandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_prohandle);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

