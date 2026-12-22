/* PROVENANCE: the reference's own process model pnni/pnni_overload_proc.pr.m, OPNET Modeler 14.5 standard model library,
 * turned into its C form by the reference's own tool in the reference VM on 2026-12-22:
 *   op_mko.exe -type pr -m pnni_overload_proc -mod_dirs C:\Users\Docker\nlgen_pr
 * (18090 bytes, 560 lines as generated; sha256 09c45aa6a0dc3c97cfe950171575f747046e54a1e1480be237f53b7193af5075).
 * The installation ships this model as a .pr.m only. Manifest row: model `pnni_overload_proc` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum; eight
 * models that DO ship a .pr.c were regenerated the same way and each differs from the shipped
 * file in the stamp line only. Not our work. Used under the permission recorded in
 * sim/CONTRACT.md. Changes: this header; CR removed.
 */
/* Process model C form file: pnni_overload_proc.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char pnni_overload_proc_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2AFA42 6B2AFA42 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

#include <ams_interfaces_v2.h>
#include <ams_atm_interfaces_v3.h>
#include <ams_atm_api.h>
#include <ams_atm_address_support.h>
#include <oms_pr.h>
#include <oms_tan.h>
#include <pnni.h> 
 
#define UNSPECIFIED            	-1
#define END_OF_SIM              -2
 
#define LTRACE_OVERLOAD 		op_prg_odb_ltrace_active ("overload")

/* Function prototypes */
void            pnni_overload_comp_attr_obtain(void);
void			pnni_overload_schedule_and_record (List* overload_list_ptr, Objid node_objid, 
						double start_time, double stop_time, char* node_name);
Objid    		pnni_overload_verify_node (char* node_name);
Boolean  		pnni_overload_verify_times (List* overload_list_ptr, Objid node_objid, 
						double start_time, double stop_time);
void            pnni_overload_add_to_list (Objid node_objid, double start_time, double stop_time);
OmsT_Pr_Handle  pnni_overload_obtain_pnni_pr_handle (Objid node_objid);
void            pnni_overload_proc_error (char* msg1, char* msg2);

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
	} pnni_overload_proc_state;


/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	pnni_overload_proc_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((pnni_overload_proc_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

void
pnni_overload_comp_attr_obtain(void)
	{
	Objid           		pnni_overload_comp_attr_id;
	Objid                   overload_child_objid;
	int                     num_confs, index;
	char                  	node_name [128];
	static double           start_time, stop_time;
	Objid                   node_objid;
	List*					overload_list_ptr;  /* List of PnniT_Overload_Desc structures */
	
	/** This function obtains the user defined overload     **/
	/** start and stop times and schedules the interrupts.  **/
	FIN (pnni_overload_comp_attr_obtain());
	
	/* Obtain the PVC configuration compound attribute ID */
	op_ima_obj_attr_get (op_id_self(), "PNNI Overload Config", &pnni_overload_comp_attr_id);
	
	/* Obtain the number of overloads specified */
	/* within the compound attribute            */
	num_confs = op_topo_child_count (pnni_overload_comp_attr_id, OPC_OBJTYPE_GENERIC);
	
	/* Create the list that will record overload configurations already scheduled */
	overload_list_ptr = op_prg_list_create ();
	
	/* Parse the compound attribute table and save */
	/* each element into the PVC list              */
	for (index = 0; index < num_confs; index++)
		{
		/* Obtain the child object ID that represents one PVC */
		overload_child_objid = op_topo_child (pnni_overload_comp_attr_id, OPC_OBJTYPE_GENERIC, index);
		
		/* Obtain the node name specified in the overload entry */
		op_ima_obj_attr_get (overload_child_objid, "Node Name", node_name);
		
		/* Obtain the overload start and stop times */
		op_ima_obj_attr_get (overload_child_objid, "Overload Start Time", &start_time);
		op_ima_obj_attr_get (overload_child_objid, "Overload Stop Time", &stop_time);
		
		/* Do not handle unconfigured lines with attributes  */
		/* as default "Unspecified"                          */
		if ((!strcmp (node_name, "Unassigned")) || (start_time == UNSPECIFIED) || 
			(stop_time == UNSPECIFIED))
			continue;
		
		/* Verify that the node and overload times are valid (ie. node */
		/* exists and overload times do not overlap for a single node) */
		if (((node_objid = pnni_overload_verify_node (node_name)) != OPC_OBJID_INVALID) && 
			((pnni_overload_verify_times (overload_list_ptr, node_objid, start_time, stop_time) != OPC_FALSE)))
			{
			/* Schedule interrupt and record overload */
			pnni_overload_schedule_and_record (overload_list_ptr, node_objid, start_time, stop_time, node_name);
			}
		}
	
	/* Free memory */
	num_confs = op_prg_list_size (overload_list_ptr);
	for (index = 0; index < num_confs; index++)
		{
		op_prg_mem_free (op_prg_list_remove (overload_list_ptr, OPC_LISTPOS_HEAD));
		}
		
	/* Deallocate the list  */
	op_prg_list_free (overload_list_ptr);
	
	FOUT;
	}

void
pnni_overload_schedule_and_record (List* overload_list_ptr, Objid node_objid, double start_time, 
		double stop_time, char* node_name)
	{
	OmsT_Pr_Handle          pnni_pr_handle;
	Objid                   node_module_objid;
	PnniT_Overload_Desc*    overload_desc_ptr;
	char                 	msg[128];
	
	/** Schedule overload and record the overload configuration in a list.	**/
	/** This list is used to detect overlapping configurations.  			**/
	FIN (pnni_overload_schedule_and_record (overload_list_ptr, node_objid, start_time, stop_time));
	
	/* Schedule the interrupt to start and end overload.*/
	/* Locate the node_manager module within this node 	*/
	pnni_pr_handle = pnni_overload_obtain_pnni_pr_handle (node_objid);
	oms_pr_attr_get (pnni_pr_handle, "module objid", OMSC_PR_OBJID, &node_module_objid);
		
	if (node_module_objid != OPC_OBJID_INVALID)
		{
		/* Send remote interrupt for the start time */                        
		op_intrpt_schedule_remote (start_time, PNNI_OVERLOAD_START, 
				node_module_objid);
			
		/* Send remote interrupt for the stop time  */
		/* if it is not End of Simulation.          */
		if (stop_time != END_OF_SIM)
			{
			op_intrpt_schedule_remote (stop_time, PNNI_OVERLOAD_STOP,
					node_module_objid);
			}	
		
		/* Print some debugging information */
		if (LTRACE_OVERLOAD)
			{
			if (stop_time == END_OF_SIM)
				sprintf (msg, "Scheduled overload for node %s (Start [%.2f], Stop [End of sim])", 
						node_name, start_time);
			else
				sprintf (msg, "Scheduled overload for node %s (Start [%.2f], Stop [%.2f])", 
						node_name, start_time, stop_time);
			op_prg_odb_print_major ("PNNI Overload", msg, OPC_NIL);
			}
		}
	else
		{
		/* Node to be overloaded not found */
		sprintf (msg, "PNNI Overload: ATM_rte module objid could not be obtained for node %d. Overload not scheduled.",				
				node_objid);
		op_prg_odb_print_major (msg, OPC_NIL);
		}
	
	/* Create a new overload record and add it to the list */
	overload_desc_ptr = (PnniT_Overload_Desc*) op_prg_mem_alloc (sizeof (PnniT_Overload_Desc));
	overload_desc_ptr->node_objid = node_objid;
	overload_desc_ptr->start_time = start_time;
	overload_desc_ptr->stop_time = stop_time;
	op_prg_list_insert (overload_list_ptr, overload_desc_ptr, OPC_LISTPOS_TAIL);	
	
	FOUT;
	}

Objid
pnni_overload_verify_node (char* node_name)     
	{
	int             num_matches = 0;
	int             node_count, i;
	Objid           temp_node_objid, node_objid = OPC_OBJID_INVALID;
	char            temp_node_name [128];
	char            msg[128];
	
	/** This function verifies if the node specified  **/
	/** is valid and returns the objid of the node.   **/
	FIN (pnni_overload_proc_verify_node (node_name));
	
	/* Obtain the total count of nodes in the network  */
	node_count = op_topo_object_count (OPC_OBJTYPE_NDFIX);
	
	/* Check if the node name is the full hierarchical */
    /* name. If so, obtain the node object ID.    	   */
	if (oms_tan_name_is_heirachical (node_name))
		{
		/* Obtain the node object ID from the name */
		node_objid = oms_tan_objid_from_hname_get (0, OPC_OBJTYPE_NDFIX, node_name);
		
		if (node_objid != OPC_OBJID_INVALID)
			num_matches++;
		}
	else
		{
		/* Loop through the nodes and record the number */
		/* of nodes with the given node name.           */
		for (i = 0; i < node_count; i++)
			{
			/* Obtain the node object ID and name */
			temp_node_objid = op_topo_object (OPC_OBJTYPE_NDFIX, i);
			op_ima_obj_attr_get (temp_node_objid, "name", temp_node_name);
			
			if (strcmp (node_name, temp_node_name) == 0)
				{
				node_objid = temp_node_objid;
				num_matches++;
				}
			}	
		}	
	
	/* Ensure that there is one and only one node   */
	/* with the given unique name.  It is possible  */
	/* that one node in different subnets may have  */
	/* the same name.                               */
	if ((num_matches > 1) || (num_matches < 1))
		{
		/* Set the object ID's to invalid and   */
		/* issue a failure status flag          */
		node_objid = OPC_OBJID_INVALID;
		
		/* Report the invalid node name */
		sprintf (msg, "Pnni overload: Invalid node named %s appears %d times(s)", node_name, num_matches);
		op_prg_odb_print_major (msg, OPC_NIL);
		}
	
	FRET (node_objid);
	}       

Boolean
pnni_overload_verify_times (List* overload_list_ptr, Objid new_node_objid, double new_start_time, double new_stop_time)
	{
	int                     i, list_size;
	PnniT_Overload_Desc*    overload_desc_ptr;
	
	/** Loop through the list of overload configurations to **/
	/** check that the same node does not have an another   **/
	/** overlapping overload period                         **/
	FIN (pnni_overload_proc_verify_times (node_objid))
		
	list_size = op_prg_list_size (overload_list_ptr);
	
	for (i=0; i < list_size; i++)
		{
		/* Check if the same node is being overloaded */
		overload_desc_ptr = (PnniT_Overload_Desc*) op_prg_list_access (overload_list_ptr, i);
		if (new_node_objid == overload_desc_ptr->node_objid)
			{
			/* Case where this new entry continues into */
			/* a previous overload configuration        */
			if ((new_start_time < overload_desc_ptr->start_time) && 
				((new_stop_time > overload_desc_ptr->start_time) || (new_stop_time == END_OF_SIM)))
				{
				op_prg_odb_print_major ("An overload configuration overlaps with a previous one", OPC_NIL);
				FRET (OPC_FALSE);
				}
			
			/* Case where this new entry starts in the */
			/* midde of a previous overload config     */
			if ((new_start_time > overload_desc_ptr->start_time) &&
				(new_start_time < overload_desc_ptr->stop_time))
				{
				op_prg_odb_print_major ("An overload configuration overlaps with a previous one", OPC_NIL);
				FRET (OPC_FALSE);
				}
			}
		}
	/* Entry does not conflict and can be accepted */
	FRET (OPC_TRUE);
	}

OmsT_Pr_Handle
pnni_overload_obtain_pnni_pr_handle (Objid node_objid)
	{
	List*               proc_rechandle_lptr;
	OmsT_Pr_Handle  	pnni_pr_handle;
	char                 msg [128];
	
	/** Obtain the process ID for the pnni node     **/
	/** manager process in the overloaded node      **/
	FIN (pnni_overload_obtain_pnni_pr_handle (node_objid));
	
	proc_rechandle_lptr = op_prg_list_create();
	
	/* Discover all processes registered as the ATM layer for       */
	/* the source node                                              */
	oms_pr_process_discover (OPC_OBJID_INVALID, proc_rechandle_lptr,
		"node objid", OMSC_PR_OBJID, node_objid,
		"protocol", OMSC_PR_STRING, "pnni", OPC_NIL);
	
	if (op_prg_list_size (proc_rechandle_lptr) == 1)
		{
		pnni_pr_handle = (OmsT_Pr_Handle) op_prg_list_access (proc_rechandle_lptr, OPC_LISTPOS_HEAD);
		op_prg_mem_free (proc_rechandle_lptr);
		}
	else
		{
		/* One and only one pnni node manager process should exist per node */
		sprintf (msg, "Process discovery for pnni process in node %d failed", node_objid);
		pnni_overload_proc_error (msg, OPC_NIL);
		}
	
	FRET (pnni_pr_handle);
	}

void
pnni_overload_proc_error (char* msg1, char* msg2)
	{
	/** Terminate the simulation with an error message.             **/     
	FIN (pnni_overload_proc_error(msg1, msg2));
	
	/* op_sim_end ("ERROR (pnni_overload_proc.pr.m): ", msg1, msg2, OPC_NIL); */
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
	void pnni_overload_proc (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_pnni_overload_proc_init (int * init_block_ptr);
	void _op_pnni_overload_proc_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_pnni_overload_proc_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_pnni_overload_proc_alloc (VosT_Obtype, int);
	void _op_pnni_overload_proc_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
pnni_overload_proc (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (pnni_overload_proc ());

		{
		/* Temporary Variables */
		int						rte_protocol;
		/* End of Temporary Variables */


		FSM_ENTER_NO_VARS ("pnni_overload_proc")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (Init) enter executives **/
			FSM_STATE_ENTER_UNFORCED (0, "Init", state0_enter_exec, "pnni_overload_proc [Init enter execs]")
				FSM_PROFILE_SECTION_IN ("pnni_overload_proc [Init enter execs]", state0_enter_exec)
				{
				/* Check that the dynamic routing protocol used is PNNI (not DV) */
				if (op_ima_sim_attr_exists ("ATM Dynamic Routing Protocol"))
					{       
					op_ima_sim_attr_get (OPC_IMA_INTEGER, "ATM Dynamic Routing Protocol",
							&rte_protocol);
					}
				
				if (rte_protocol == AmsC_Rte_Protocol_Exp_PNNI)
					{  
					/* Read through the compound attribute and verify       */
					/* that nodes and start/stop times are valid.           */
					pnni_overload_comp_attr_obtain();
					}
				else
					{
					/* Change this to a log message */
					op_prg_odb_print_major ("PNNI Overload Configuration requires PNNI as \
						the ATM Dymanic Routing Protocol (simulation attribute)", OPC_NIL);
					}
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (1,"pnni_overload_proc")


			/** state (Init) exit executives **/
			FSM_STATE_EXIT_UNFORCED (0, "Init", "pnni_overload_proc [Init exit execs]")


			/** state (Init) transition processing **/
			FSM_TRANSIT_MISSING ("Init")
				/*---------------------------------------------------------*/



			/** state (wait) enter executives **/
			FSM_STATE_ENTER_UNFORCED_NOLABEL (1, "wait", "pnni_overload_proc [wait enter execs]")
				FSM_PROFILE_SECTION_IN ("pnni_overload_proc [wait enter execs]", state1_enter_exec)
				{
				op_intrpt_schedule_self (op_sim_time(), 0);
				}
				FSM_PROFILE_SECTION_OUT (state1_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"pnni_overload_proc")


			/** state (wait) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "wait", "pnni_overload_proc [wait exit execs]")


			/** state (wait) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "wait", "Init", "tr_0", "pnni_overload_proc [wait -> Init : default / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (1,"pnni_overload_proc")
		}
	}




void
_op_pnni_overload_proc_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_pnni_overload_proc_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_pnni_overload_proc_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_pnni_overload_proc_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_pnni_overload_proc_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (pnni_overload_proc)",
		sizeof (pnni_overload_proc_state));
	*init_block_ptr = 2;

	FRET (obtype)
	}

VosT_Address
_op_pnni_overload_proc_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	pnni_overload_proc_state * ptr;
	FIN_MT (_op_pnni_overload_proc_alloc (obtype))

	ptr = (pnni_overload_proc_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "pnni_overload_proc [wait enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_pnni_overload_proc_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{

	FIN_MT (_op_pnni_overload_proc_svar (gen_ptr, var_name, var_p_ptr))

	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

