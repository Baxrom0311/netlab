/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/utilities/oms/oms_simple_cpu.pr.c (22050 bytes, 640 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* Process model C form file: oms_simple_cpu.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char oms_simple_cpu_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_runsim 7 6B12F4E0 6B12F4E0 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                 ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

#include <oms_pr.h>
#include "oms_resource_defs.h"

/* transition definitions	*/
#define SCHEDULE_CALL 		(intrpt_type == OPC_INTRPT_PROCESS && intrpt_code == OMSC_SIMPLE_CPU_SCHEDULE_CALL)

/* Prototypes of Internally Callable functions	*/
static void oms_simple_cpu_resource_specs_parse ();
static void	oms_simple_cpu_sv_init (void);
static OmsT_Multi_Task_Info*  oms_simple_cpu_multi_tasking_table_read ();

static void oms_simple_cpu_call_info_null (void);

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
	Objid	                  		my_node_id                                      ;	/* Self node ID  */
	Prohandle	              		my_prohandle                                    ;	/* Self Process Handle  */
	int	                    		my_pro_id                                       ;	/* Self process ID  */
	char*	                  		my_proc_model_name                              ;	/* Self Process Model Name  */
	OmsT_Pr_Handle	         		my_proc_reg_handle                              ;	/* Self Process Registry Handle  */
	OmsT_Resource_Handle	   		my_resource_handle                              ;	/* Handle to the resource characterized by this module  */
	int	                    		num_resources                                   ;	/* Number of resources of the specified type available  */
	int	                    		contention_modeling                             ;	/* Can take either of two values:  */
	                        		                                                	/* Contention Already Modeled      */
	                        		                                                	/* Contention To Be Modeled        */
	double	                 		proc_speed_multiplier                           ;	/* A convenient scaling factor to increase the processing speed  */
	OmsT_Multi_Task_Info*	  		multi_tasking_info                              ;	/* When more than one (n) task is being handled by the processor, all  */
	                        		                                                	/* the jobs may not get exactly 1/nth of the processor time. The       */
	                        		                                                	/* fraction of the processing time received for each job can be input  */
	                        		                                                	/* through the multi-tasking table                                     */
	OmsT_Bgutil_Static_State*			bgutil_state_ptr                                ;	/* background utilization specifications  */
	int	                    		intrpt_code                                     ;	/* Current interrupt code          */
	                        		                                                	/* cached op_intrpt_code () value  */
	int	                    		intrpt_type                                     ;	/* cached op_intrpt_type () value  */
	} oms_simple_cpu_state;

#define my_mod_id               		op_sv_ptr->my_mod_id
#define my_node_id              		op_sv_ptr->my_node_id
#define my_prohandle            		op_sv_ptr->my_prohandle
#define my_pro_id               		op_sv_ptr->my_pro_id
#define my_proc_model_name      		op_sv_ptr->my_proc_model_name
#define my_proc_reg_handle      		op_sv_ptr->my_proc_reg_handle
#define my_resource_handle      		op_sv_ptr->my_resource_handle
#define num_resources           		op_sv_ptr->num_resources
#define contention_modeling     		op_sv_ptr->contention_modeling
#define proc_speed_multiplier   		op_sv_ptr->proc_speed_multiplier
#define multi_tasking_info      		op_sv_ptr->multi_tasking_info
#define bgutil_state_ptr        		op_sv_ptr->bgutil_state_ptr
#define intrpt_code             		op_sv_ptr->intrpt_code
#define intrpt_type             		op_sv_ptr->intrpt_type

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	oms_simple_cpu_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((oms_simple_cpu_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void
oms_simple_cpu_sv_init (void)
	{
	char 	proc_model_name [64];

	/** Intializes the state of this process. Collects info	on	**/
	/** process. module and node contexts.						**/
	FIN (oms_simple_cpu_sv_init (void))

	my_mod_id 	= op_id_self ();
	my_node_id 	= op_topo_parent (my_mod_id);
	my_prohandle= op_pro_self ();
	my_pro_id	= op_pro_id (my_prohandle);
	
	/* Get the process model name		*/
	op_ima_obj_attr_get (my_mod_id, "process model", proc_model_name);
	
	/* Allocate a string of the required length to store the name */
	my_proc_model_name = (char *)
		op_prg_mem_alloc ((strlen (proc_model_name)+1) * sizeof (char));
	strcpy (my_proc_model_name, proc_model_name);

	/* Done Initializing the process state */
	FOUT;
	}

static void
oms_simple_cpu_resource_specs_parse (void)
	{
	Objid       rsrc_params_objid  	= OPC_OBJID_INVALID;
    Objid       ith_row_objid    	= OPC_OBJID_INVALID;

	/** Procedure to parse the specifications of the resource 	**/
	/** that this module characterizes. 						**/
	FIN (oms_simple_cpu_resource_specs_parse (void))

	/* Get a handle to the resource parameters specification		*/
	op_ima_obj_attr_get (my_mod_id, "Resource Parameters", &rsrc_params_objid);

    /* Each row of this attribute characterizes a resource of       */
    /* specific type. Get the first row.                            */
    ith_row_objid = op_topo_child (rsrc_params_objid, OPC_OBJTYPE_GENERIC, 0);

    /* Obtain the number of resources of the specified type present */
    op_ima_obj_attr_get (ith_row_objid, "Number of Resources", &num_resources);

    /* Obtain the number of resources of the specified type present */
    op_ima_obj_attr_get (ith_row_objid, "Processing Speed Multiplier", &proc_speed_multiplier);

    /* Get information on how contention modeleing mode.            */
    op_ima_obj_attr_get (ith_row_objid, "Task Contention Mode", &contention_modeling);

	/* If the contention modeling mode is set to explicitly model	*/
	/* contention read specifications from the multi-tasking table	*/
	/* to find how to share the processor between mutliple tasks	*/
	if (contention_modeling == OmsC_Resource_Contention_To_Be_Modeled)
		{
		multi_tasking_info = oms_simple_cpu_multi_tasking_table_read ();
		}
	
	/* Parse the Background utilization specifications				*/
	bgutil_state_ptr = oms_bgutil_static_state_create (my_mod_id, my_node_id);

	/* Done parsing	*/
	FOUT;
	}

static OmsT_Multi_Task_Info* 
oms_simple_cpu_multi_tasking_table_read ()
	{
	Objid       			rsrc_params_objid  		= OPC_OBJID_INVALID;
    Objid       			ith_row_objid    		= OPC_OBJID_INVALID;
	Objid					multi_task_table_objid  = OPC_OBJID_INVALID;
	Objid					multi_task_row_objid	= OPC_OBJID_INVALID;

	OmsT_Multi_Task_Info*   multi_tasking_info_ptr	= OPC_NIL;
	OmsT_Multi_Task_Table*	multi_tasking_table_ptr = OPC_NIL;
	int						table_entries			= 0;
	int	                    table_index				= 0;
	
	/** When the server handles multiple (n) tasks each job	may not get	**/
	/** exactly 1/nth of the processing time. The multi-tasking table	**/
	/** allows the user to input data on how to share the processor		**/
	/** time between the different tasks								**/
	FIN (oms_simple_cpu_multi_tasking_table_read ());
	
	/* Get a handle to the resource parameters specification	*/
	op_ima_obj_attr_get (my_mod_id, "Resource Parameters", &rsrc_params_objid);

    /* Each row of this attribute characterizes a resource of    */
    /* specific type. Get the first row.                         */
    ith_row_objid = op_topo_child (rsrc_params_objid, OPC_OBJTYPE_GENERIC, 0);

	/* The Multi-Tasking table contains tuples of <active jobs, pocessing fraction>	*/
	/* to give the relationship between jobs to processing fraction in a multi		*/
	/* processor envionment.														*/
	op_ima_obj_attr_get (ith_row_objid, "Multi-tasking Performance Table", &multi_task_table_objid);

	/* Obtain the number of entries in the table				*/
	table_entries = op_topo_child_count (multi_task_table_objid, OPC_OBJTYPE_GENERIC);

	if (table_entries > 0)
		{
		/* Allocate memory for the multi-tasking information element	*/
		multi_tasking_info_ptr = (OmsT_Multi_Task_Info*) op_prg_mem_alloc (sizeof (OmsT_Multi_Task_Info));

		/* Store the number of entries in the table as part of the info	*/
		multi_tasking_info_ptr->num_entries = table_entries;

		/* Allocate an array for table data structure elements	*/
		multi_tasking_table_ptr = (OmsT_Multi_Task_Table*) op_prg_mem_alloc (table_entries * sizeof (OmsT_Multi_Task_Table));

		/* Loop through all the elements of the compound table	*/
		for (table_index = 0; table_index < table_entries; ++table_index)
			{
			/* Get the multi-tasking table individual row element			*/
			multi_task_row_objid = op_topo_child (multi_task_table_objid, OPC_OBJTYPE_GENERIC, table_index);
	
			/* Get the information from each row of the multi-task table	*/
			op_ima_obj_attr_get (multi_task_row_objid, "Number of Tasks", &multi_tasking_table_ptr[table_index].no_of_tasks);
			op_ima_obj_attr_get (multi_task_row_objid, "Performance Fraction", 
				&multi_tasking_table_ptr[table_index].performance_fraction);
			op_ima_obj_attr_get (multi_task_row_objid, "Interpolation Mode", 
				&multi_tasking_table_ptr[table_index].interpolate_mode);
			}

		/* Store the multi-tasking table as part of multi-tasking information	*/
		multi_tasking_info_ptr->multi_tasking_table = multi_tasking_table_ptr;
		}
		
	FRET (multi_tasking_info_ptr);
	}

static void 
oms_simple_cpu_call_info_null (void)
	{
	Log_Handle	info_null_loghandle;
	static int	message_logged = OPC_FALSE;
	
	FIN (oms_simple_cpu_call_info_null ());

	if (message_logged == OPC_FALSE)
		{
		info_null_loghandle = op_prg_log_handle_create (
			OpC_Log_Category_Lowlevel, "Simple CPU", "Call_Info_Invalid", 1);
		
		op_prg_log_entry_write (
			info_null_loghandle,
			"ERROR(S):\n"
			" oms_simple_cpu process model in state call_func was unable to\n"
			" obtain function information from the event state.\n"
			"\n"
			"POSSIBLE CAUSE(S):\n"
			" 1. Memory allocation failed, look for other recoverable errors\n"
			"    suggesting the same.\n"
			" 2. oms_simple_cpu process received an unexpected interrupt\n"
			"\n");
		
		/* Do not repeat this message	*/
		message_logged = OPC_TRUE;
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
	void oms_simple_cpu (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_oms_simple_cpu_init (int * init_block_ptr);
	void _op_oms_simple_cpu_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_oms_simple_cpu_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_oms_simple_cpu_alloc (VosT_Obtype, int);
	void _op_oms_simple_cpu_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
oms_simple_cpu (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (oms_simple_cpu ());

		{
		/* Temporary Variables */
		OmsT_Resource_Function_Call_Info * 	call_info_ptr;
		/* End of Temporary Variables */


		FSM_ENTER_NO_VARS ("oms_simple_cpu")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (Init) enter executives **/
			FSM_STATE_ENTER_FORCED_NOLABEL (0, "Init", "oms_simple_cpu [Init enter execs]")
				FSM_PROFILE_SECTION_IN ("oms_simple_cpu [Init enter execs]", state0_enter_exec)
				{
				/* Initialize the process							*/
				oms_simple_cpu_sv_init ();
				
				/* Parse the oms resource specifications			*/
				oms_simple_cpu_resource_specs_parse ();
				
				/* Create resources of all specified types and make	*/
				/* handles available to entities that would like to	*/
				/* use them, through the process registry			*/
				my_resource_handle = Oms_Resource_Handle_Create (my_node_id, my_prohandle, "CPU",
					num_resources, (OmsT_Resource_Contention_Modeling)contention_modeling,
					proc_speed_multiplier, multi_tasking_info, bgutil_state_ptr);
				
				/* Register the Resource process in the process 	*/
				/* registry and obtain a handle.					*/
				my_proc_reg_handle = oms_pr_process_register (my_node_id,
					my_mod_id, my_prohandle, my_proc_model_name);
					 
				/* Set the protocol attribute and dynamic routing information in the 	*/
				/* registry using the process handle obtained in the previous step.		*/
				oms_pr_attr_set (my_proc_reg_handle,
					"protocol",             OMSC_PR_STRING,     "resource",
					"resource type",		OMSC_PR_STRING,		"CPU",
					"resource handle", 		OMSC_PR_POINTER,    my_resource_handle,
					OPC_NIL);
				
				
				
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** state (Init) exit executives **/
			FSM_STATE_EXIT_FORCED (0, "Init", "oms_simple_cpu [Init exit execs]")


			/** state (Init) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "Init", "EndInit", "tr_22", "oms_simple_cpu [Init -> EndInit : default / ]")
				/*---------------------------------------------------------*/



			/** state (EndInit) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "EndInit", state1_enter_exec, "oms_simple_cpu [EndInit enter execs]")
				FSM_PROFILE_SECTION_IN ("oms_simple_cpu [EndInit enter execs]", state1_enter_exec)
				{
				/* Make the resource available by staying alive */
				}
				FSM_PROFILE_SECTION_OUT (state1_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"oms_simple_cpu")


			/** state (EndInit) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "EndInit", "oms_simple_cpu [EndInit exit execs]")
				FSM_PROFILE_SECTION_IN ("oms_simple_cpu [EndInit exit execs]", state1_exit_exec)
				{
				intrpt_code = op_intrpt_code ();
				intrpt_type = op_intrpt_type ();
				}
				FSM_PROFILE_SECTION_OUT (state1_exit_exec)


			/** state (EndInit) transition processing **/
			FSM_TRANSIT_ONLY ((SCHEDULE_CALL), 2, state2_enter_exec, ;, EndInit, "SCHEDULE_CALL", "", "EndInit", "call_func", "tr_5", "oms_simple_cpu [EndInit -> call_func : SCHEDULE_CALL / ]")
				/*---------------------------------------------------------*/



			/** state (call_func) enter executives **/
			FSM_STATE_ENTER_FORCED (2, "call_func", state2_enter_exec, "oms_simple_cpu [call_func enter execs]")
				FSM_PROFILE_SECTION_IN ("oms_simple_cpu [call_func enter execs]", state2_enter_exec)
				{
				/* The state assoicated with the event	 	*/
				/* carries information about the function 	*/
				/* to be called and parameters to be passed	*/
				/* to it.									*/
				call_info_ptr = (OmsT_Resource_Function_Call_Info *) 
												op_intrpt_state_ptr_get ();
				
				if (call_info_ptr == OPC_NIL)
					{
					/* Write a rate limited log						*/
					oms_simple_cpu_call_info_null ();
					}
				else
					{
				
					/* Pass the data pointer and the code to 		*/
					/* the function.								*/
					(*(call_info_ptr->func_ptr)) (
										call_info_ptr->state_info_ptr, 
										call_info_ptr->code);
				
					/* The state info is pointer no longer needed	*/
					op_prg_mem_free (call_info_ptr);
					}
				}
				FSM_PROFILE_SECTION_OUT (state2_enter_exec)

			/** state (call_func) exit executives **/
			FSM_STATE_EXIT_FORCED (2, "call_func", "oms_simple_cpu [call_func exit execs]")


			/** state (call_func) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "call_func", "EndInit", "tr_6", "oms_simple_cpu [call_func -> EndInit : default / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"oms_simple_cpu")
		}
	}




void
_op_oms_simple_cpu_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
#if defined (OPD_ALLOW_ODB)
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = __LINE__+1;
#endif

	FIN_MT (_op_oms_simple_cpu_diag ())

	if (1)
		{

		/* Diagnostic Block */

		BINIT
		{
		Oms_Resource_Job_List_Print (my_resource_handle);
		}

		/* End of Diagnostic Block */

		}

	FOUT
#endif /* OPD_ALLOW_ODB */
	}




void
_op_oms_simple_cpu_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_oms_simple_cpu_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_oms_simple_cpu_svar function. */
#undef my_mod_id
#undef my_node_id
#undef my_prohandle
#undef my_pro_id
#undef my_proc_model_name
#undef my_proc_reg_handle
#undef my_resource_handle
#undef num_resources
#undef contention_modeling
#undef proc_speed_multiplier
#undef multi_tasking_info
#undef bgutil_state_ptr
#undef intrpt_code
#undef intrpt_type

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_oms_simple_cpu_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_oms_simple_cpu_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (oms_simple_cpu)",
		sizeof (oms_simple_cpu_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_oms_simple_cpu_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	oms_simple_cpu_state * ptr;
	FIN_MT (_op_oms_simple_cpu_alloc (obtype))

	ptr = (oms_simple_cpu_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "oms_simple_cpu [Init enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_oms_simple_cpu_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	oms_simple_cpu_state		*prs_ptr;

	FIN_MT (_op_oms_simple_cpu_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (oms_simple_cpu_state *)gen_ptr;

	if (strcmp ("my_mod_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_mod_id);
		FOUT
		}
	if (strcmp ("my_node_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_node_id);
		FOUT
		}
	if (strcmp ("my_prohandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_prohandle);
		FOUT
		}
	if (strcmp ("my_pro_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_pro_id);
		FOUT
		}
	if (strcmp ("my_proc_model_name" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_proc_model_name);
		FOUT
		}
	if (strcmp ("my_proc_reg_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_proc_reg_handle);
		FOUT
		}
	if (strcmp ("my_resource_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_resource_handle);
		FOUT
		}
	if (strcmp ("num_resources" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->num_resources);
		FOUT
		}
	if (strcmp ("contention_modeling" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->contention_modeling);
		FOUT
		}
	if (strcmp ("proc_speed_multiplier" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->proc_speed_multiplier);
		FOUT
		}
	if (strcmp ("multi_tasking_info" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->multi_tasking_info);
		FOUT
		}
	if (strcmp ("bgutil_state_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->bgutil_state_ptr);
		FOUT
		}
	if (strcmp ("intrpt_code" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->intrpt_code);
		FOUT
		}
	if (strcmp ("intrpt_type" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->intrpt_type);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

