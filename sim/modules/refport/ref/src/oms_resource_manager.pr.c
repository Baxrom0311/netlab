/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/utilities/oms/oms_resource_manager.pr.c (8609 bytes, 307 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* Process model C form file: oms_resource_manager.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char oms_resource_manager_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_runsim 7 6B12F4E0 6B12F4E0 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                 ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

#include <oms_pr.h>
#include "oms_resource_defs.h"

/* Prototypes of Internally Callable functions	*/
static void oms_resource_mgr_resource_specs_parse ();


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
	Objid	                  		my_mod_id                                       ;	/* self module ID  */
	Prohandle	              		simple_cpu_pro_handle                           ;	/* Process Handle of the simple cpu process model instance  */
	char*	                  		resource_type                                   ;	/* Resource Type (CPU or Memory)  */
	} oms_resource_manager_state;

#define my_mod_id               		op_sv_ptr->my_mod_id
#define simple_cpu_pro_handle   		op_sv_ptr->simple_cpu_pro_handle
#define resource_type           		op_sv_ptr->resource_type

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	oms_resource_manager_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((oms_resource_manager_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void
oms_resource_mgr_resource_specs_parse (void)
	{
	char		rsrc_type [64];

	/** Procedure to parse the specifications of the resource 	**/
	/** that this module characterizes. 						**/
	FIN (oms_resource_mgr_resource_specs_parse (void))

	my_mod_id = op_id_self ();
	
	/* First get the type of this resource						*/
	op_ima_obj_attr_get (my_mod_id,"Resource Type", &rsrc_type);

	/* Store the resource type as a state variable				*/
	resource_type = (char *)op_prg_mem_alloc ((strlen (rsrc_type)+1) * sizeof (char));
	strcpy (resource_type, rsrc_type);

	/* Done parsing	*/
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
	void oms_resource_manager (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_oms_resource_manager_init (int * init_block_ptr);
	void _op_oms_resource_manager_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_oms_resource_manager_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_oms_resource_manager_alloc (VosT_Obtype, int);
	void _op_oms_resource_manager_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
oms_resource_manager (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (oms_resource_manager ());

		{


		FSM_ENTER_NO_VARS ("oms_resource_manager")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (Spawn) enter executives **/
			FSM_STATE_ENTER_FORCED_NOLABEL (0, "Spawn", "oms_resource_manager [Spawn enter execs]")
				FSM_PROFILE_SECTION_IN ("oms_resource_manager [Spawn enter execs]", state0_enter_exec)
				{
				/* Parse the oms resource specifications			*/
				oms_resource_mgr_resource_specs_parse ();
				
				/* Create and invoke an instance of the simple cpu 	*/
				/* process model									*/
				simple_cpu_pro_handle = op_pro_create ("oms_simple_cpu", OPC_NIL);
				op_pro_invoke (simple_cpu_pro_handle, OPC_NIL);
				
				
				
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** state (Spawn) exit executives **/
			FSM_STATE_EXIT_FORCED (0, "Spawn", "oms_resource_manager [Spawn exit execs]")


			/** state (Spawn) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "Spawn", "Wait", "tr_22", "oms_resource_manager [Spawn -> Wait : default / ]")
				/*---------------------------------------------------------*/



			/** state (Wait) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "Wait", state1_enter_exec, "oms_resource_manager [Wait enter execs]")
				FSM_PROFILE_SECTION_IN ("oms_resource_manager [Wait enter execs]", state1_enter_exec)
				{
				/* This the primary process instance associated with the module, hence stay alive */
				}
				FSM_PROFILE_SECTION_OUT (state1_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"oms_resource_manager")


			/** state (Wait) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "Wait", "oms_resource_manager [Wait exit execs]")


			/** state (Wait) transition processing **/
			FSM_TRANSIT_MISSING ("Wait")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"oms_resource_manager")
		}
	}




void
_op_oms_resource_manager_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_oms_resource_manager_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_oms_resource_manager_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_oms_resource_manager_svar function. */
#undef my_mod_id
#undef simple_cpu_pro_handle
#undef resource_type

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_oms_resource_manager_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_oms_resource_manager_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (oms_resource_manager)",
		sizeof (oms_resource_manager_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_oms_resource_manager_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	oms_resource_manager_state * ptr;
	FIN_MT (_op_oms_resource_manager_alloc (obtype))

	ptr = (oms_resource_manager_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "oms_resource_manager [Spawn enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_oms_resource_manager_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	oms_resource_manager_state		*prs_ptr;

	FIN_MT (_op_oms_resource_manager_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (oms_resource_manager_state *)gen_ptr;

	if (strcmp ("my_mod_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_mod_id);
		FOUT
		}
	if (strcmp ("simple_cpu_pro_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->simple_cpu_pro_handle);
		FOUT
		}
	if (strcmp ("resource_type" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->resource_type);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

