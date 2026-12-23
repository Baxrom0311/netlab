/* PROVENANCE: the reference's own process model base/dist_source.pr.m, OPNET Modeler 14.5 standard model library,
 * turned into its C form by the reference's own tool in the reference VM on 2026-12-22:
 *   op_mko.exe -type pr -m dist_source -mod_dirs C:\Users\Docker\nlgen_pr
 * (11459 bytes, 389 lines as generated; sha256 f40e383d0ff5dfd7570ecb9915582631af0afc4fc26da61685b2e06e1fc09db0).
 * The installation ships this model as a .pr.m only. Manifest row: model `dist_source` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum; eight
 * models that DO ship a .pr.c were regenerated the same way and each differs from the shipped
 * file in the stamp line only. Not our work. Used under the permission recorded in
 * sim/CONTRACT.md. Changes: this header; CR removed.
 */
/* Process model C form file: dist_source.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char dist_source_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2B1A6B 6B2B1A6B 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

/* Include files. */
#include "oms_dist_support.h"

#define	DISTC_ONLY_POSTIVE_OUTCOMES 0
	
/* Define data structures used by this model. */
typedef struct
	{
	OmsT_Dist_Handle	dist_handle;
	int					dist_outcome_restriction;
	Stathandle			dist_stathandle;
	} Dist_Source_Params;

/* Function Declarations.	*/
static void				dist_source_sv_init ();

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
	char	                   		pid_string [64]                                 ;	/* Process ID display string  */
	Boolean	                		debug_mode                                      ;	/* Determines whether the simulation is in debug mode  */
	int	                    		sample_count                                    ;	/* Number of samples for distribution outcome generation  */
	int	                    		dist_count                                      ;	/* Number of samples for distribution outcome generation  */
	Dist_Source_Params*	    		dist_source_params                              ;	/* Arguments specified for distributions.  */
	int	                    		dist_outcome_type                               ;
	} dist_source_state;

#define pid_string              		op_sv_ptr->pid_string
#define debug_mode              		op_sv_ptr->debug_mode
#define sample_count            		op_sv_ptr->sample_count
#define dist_count              		op_sv_ptr->dist_count
#define dist_source_params      		op_sv_ptr->dist_source_params
#define dist_outcome_type       		op_sv_ptr->dist_outcome_type

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	dist_source_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((dist_source_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void
dist_source_sv_init ()
	{
	Prohandle			my_prohandle;
	int					my_pro_id;
	Objid				my_id;
	Objid				dist_conf_objid;
	Objid				dist_spec_entry_objid;
	char				dist_string [128];
	int					i_th_dist;
	
	/**	Initializes state variables associated with		**/
	/**	this process model.								**/
	FIN (dist_source_sv_init ());

	/*	Determine the prohandle of this process as well as	*/
	/*	the object IDs of the containing module and node.*/
	my_prohandle = op_pro_self ();
	my_pro_id = op_pro_id (my_prohandle);
	my_id = op_id_self ();

	/*	Determine the process ID display string.	*/
	sprintf (pid_string, "bursty_source PID (%d)", my_pro_id);
	
	/*	Determine whether or not the simulation is in debug	*/
	/*	mode.  Trace statement are only enabled when the	*/
	/*	simulation is in debug mode.						*/
	debug_mode = op_sim_debug ();
	
	/* Read the sample generation parameters.	*/
	op_ima_obj_attr_get (my_id, "Number of Samples/Distribution", &sample_count);

	/* Determine the distribution specified for distribution generation.	*/
	op_ima_obj_attr_get (my_id, "Distribution Specification", &dist_conf_objid);
	
	/* Obtain the number of specifications provided for		*/
	/* sample generation.									*/
	dist_count = op_topo_child_count (dist_conf_objid, OPC_OBJTYPE_GENERIC);
	
	/* Create sufficient elements to store specificaiton.	*/
	dist_source_params = (Dist_Source_Params *) op_prg_mem_alloc (dist_count * sizeof (Dist_Source_Params));
	
	/* Loop through the list of specifications and create	*/
	/* entries.												*/
	for (i_th_dist = 0; i_th_dist < dist_count; i_th_dist++)
		{
		/* Obtain the object identifier for each entry.		*/ 
		dist_spec_entry_objid = op_topo_child (dist_conf_objid, OPC_OBJTYPE_GENERIC, i_th_dist);
 
		/* Determine the distribution name.	*/
		op_ima_obj_attr_get (dist_spec_entry_objid, "Distribution Parameters", dist_string);
		
		/* Determine any restriction on distribution outcomes.	*/
		op_ima_obj_attr_get (dist_spec_entry_objid, "Restriction on Outcome Values", &dist_source_params [i_th_dist].dist_outcome_restriction);

		/* Load distribution.	*/
		dist_source_params [i_th_dist].dist_handle = oms_dist_load_from_string (dist_string);
		
		/* Create a statistic handle to record outcomes.	*/
		if (dist_source_params [i_th_dist].dist_outcome_restriction == DISTC_ONLY_POSTIVE_OUTCOMES)
			{
			strcat (dist_string, " [Only Positive Outcomes]");
			}
		
		dist_source_params [i_th_dist].dist_stathandle = op_stat_reg ("Distribution.Distribution Outcomes", i_th_dist, OPC_STAT_LOCAL);
		op_stat_annotate (dist_source_params [i_th_dist].dist_stathandle, dist_string);
		}
		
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
	void dist_source (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_dist_source_init (int * init_block_ptr);
	void _op_dist_source_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_dist_source_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_dist_source_alloc (VosT_Obtype, int);
	void _op_dist_source_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
dist_source (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (dist_source ());

		{
		/* Temporary Variables */
		int					i_th_sample;
		int					i_th_dist;
		double				dist_outcome;
		/* End of Temporary Variables */


		FSM_ENTER_NO_VARS ("dist_source")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (init) enter executives **/
			FSM_STATE_ENTER_UNFORCED_NOLABEL (0, "init", "dist_source [init enter execs]")
				FSM_PROFILE_SECTION_IN ("dist_source [init enter execs]", state0_enter_exec)
				{
				/* Initialize the traffic generation parameters.	*/
				dist_source_sv_init ();
				
				/* Generate distribution outcomes by looping through	*/
				/* the list of specifications for sample counts.		*/
				for (i_th_dist = 0; i_th_dist < dist_count; i_th_dist++)
					{
					for (i_th_sample = 0; i_th_sample < sample_count; i_th_sample++)
						{
						/* Load distribution.	*/
						if (dist_source_params [i_th_dist].dist_outcome_restriction == DISTC_ONLY_POSTIVE_OUTCOMES)
							{
							dist_outcome = oms_dist_nonnegative_outcome (dist_source_params [i_th_dist].dist_handle);
							}
						else
							{
							/* No restriction on outcome values. */
							dist_outcome = oms_dist_outcome (dist_source_params [i_th_dist].dist_handle);
							}
				
						/* Record statistics.	*/
						op_stat_write (dist_source_params [i_th_dist].dist_stathandle, dist_outcome);
						}
					}
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (1,"dist_source")


			/** state (init) exit executives **/
			FSM_STATE_EXIT_UNFORCED (0, "init", "dist_source [init exit execs]")


			/** state (init) transition processing **/
			FSM_TRANSIT_MISSING ("init")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"dist_source")
		}
	}




void
_op_dist_source_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_dist_source_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_dist_source_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_dist_source_svar function. */
#undef pid_string
#undef debug_mode
#undef sample_count
#undef dist_count
#undef dist_source_params
#undef dist_outcome_type

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_dist_source_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_dist_source_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (dist_source)",
		sizeof (dist_source_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_dist_source_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	dist_source_state * ptr;
	FIN_MT (_op_dist_source_alloc (obtype))

	ptr = (dist_source_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "dist_source [init enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_dist_source_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	dist_source_state		*prs_ptr;

	FIN_MT (_op_dist_source_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (dist_source_state *)gen_ptr;

	if (strcmp ("pid_string" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->pid_string);
		FOUT
		}
	if (strcmp ("debug_mode" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->debug_mode);
		FOUT
		}
	if (strcmp ("sample_count" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->sample_count);
		FOUT
		}
	if (strcmp ("dist_count" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->dist_count);
		FOUT
		}
	if (strcmp ("dist_source_params" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->dist_source_params);
		FOUT
		}
	if (strcmp ("dist_outcome_type" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->dist_outcome_type);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

