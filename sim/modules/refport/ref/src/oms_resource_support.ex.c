/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/utilities/oms/oms_resource_support.ex.c (55417 bytes, 1375 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */

/* OPNET Model Support package  */
/* Support package for Modeling */
/* effect of resource sharing	*/

/****************************************/
/* 		Copyright (C) 1986-2008		*/
/*       by OPNET Technologies, Inc.	*/
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

#define OMSC_EXPORT DLLEXPORT

#include <opnet.h>
#include <oms_pr.h>
#include <string.h>
#include "oms_resource_defs.h"
#define	 OMSC_RESOURCE_JOB_SIZE_LOWER_BOUND	10E-15

/* Prototypes - Internally callable procedures.  */
static OmsT_Resource_Job_Handle oms_resource_job_table_recompute (OmsT_Resource_Data* resource_data_ptr,
                                            OmsT_Resource_Job_Id_Value job_id_value, /* Job completed */
                                            OmsT_Resource_Job_Handle new_job_ptr, /* Job to be inserted */
                                            OmsT_Resource_Recompute_Trigger trigger);
static void                 oms_resource_job_completed (void* arg_ptr, int code);
static double               oms_resource_proc_fraction_get (OmsT_Resource_Data* rsrc_data, int jobs);
static double               oms_resource_bg_utilization_get (OmsT_Resource_Data* rsrc_data_ptr);
static void                 oms_resource_bg_utilization_update (void* rsrc_data_ptr, int code);
static void                 oms_resource_bg_utilization_stats_update (OmsT_Resource_Data* rsrc_data_ptr);

static void                 oms_resource_fatal_error   (const char msg_str1 [128], const char msg_str2 [128]);

static void 				oms_resource_schedule_call (Prohandle prohndl, double event_time, 
											SimT_Intrpt_Callback func_ptr, int code, void * state_info_ptr, 
											OmsT_Resource_Function_Call_Info ** ret_infopptr, Evhandle * ret_evhndl_ptr);

OMSC_EXPORT OmsT_Resource_Handle
Oms_Resource_Handle_Create (Objid node_id, Prohandle simple_cpu_prohndl, const char* resource_type, 
	int num_resources, OmsT_Resource_Contention_Modeling contention_modeling_mode, 
	double proc_speed_multiplier, OmsT_Multi_Task_Info* multi_tasking_info,
	OmsT_Bgutil_Static_State* bgutil_state_ptr)
	{
	OmsT_Resource_Handle	new_resource;
	OmsT_Resource_Data*		ith_resource_data_ptr = OPC_NIL;
	double					next_bgutil_change_time = 0.0;
	int						index_i = 0;
	char					stat_name [128];

	/** Creates a shard resource of the specified type.				**/
	FIN (oms_resource_handle_create (node_id, cpu_prohndl, rsrc_type, num_rsrc, contention, proc_speed_multiplier, bgutil_state))

	/* Allocate memory	for the resource handle						*/
	new_resource = (OmsT_Resource_Info *) op_prg_mem_alloc (sizeof (OmsT_Resource_Info));

	/* Set the resource characteristics								*/
	new_resource->node_objid	= node_id;

	/* Allocate memory as required to store the resource type		*/
	new_resource->resource_type = (char*) op_prg_mem_alloc (sizeof (strlen (resource_type)+1));

	/* Strcpy the type		*/
	strcpy (new_resource->resource_type, resource_type);

	/* Store the number of resources available						*/
	new_resource->num_resources = num_resources;

	/* Create the resource data for each of the resource elements	*/
	new_resource->resource_data_ptr = (OmsT_Resource_Data*) 
		op_prg_mem_alloc (num_resources * sizeof (OmsT_Resource_Data));

	/* Loop through each of these resource elements and intialize	*/
	/* their members (e.g., job list, max job ID etc.				*/
	for (index_i = 0; index_i < num_resources; index_i++)
		{
		ith_resource_data_ptr = &new_resource->resource_data_ptr [index_i];

		/* Initialize the job related members							*/
		ith_resource_data_ptr->resource_id			= index_i+1; 
		ith_resource_data_ptr->job_lptr				= op_prg_list_create ();
		ith_resource_data_ptr->max_job_id_value		= 0;
		ith_resource_data_ptr->contention_mode 		= contention_modeling_mode;
		ith_resource_data_ptr->next_compl_time		= OPC_DBL_INFINITY;
		ith_resource_data_ptr->proc_speed_multiplier= proc_speed_multiplier;
		ith_resource_data_ptr->multi_tasking_info 	= multi_tasking_info;

		/* Set the process handle of the simple cpu process instance	*/
		ith_resource_data_ptr->simple_cpu_prohndl 	= simple_cpu_prohndl;

		/* Initialize the statistic data							*/
		ith_resource_data_ptr->util_stat_handle = op_stat_reg ("resource.Utilization (%)", index_i,
																OPC_STAT_LOCAL);

		sprintf (stat_name, "CPU [%d] - Utilization (%%)", ith_resource_data_ptr->resource_id); 
		op_stat_rename (ith_resource_data_ptr->util_stat_handle, stat_name);

		/* Initialize the statistic with zero utilization			*/
		op_stat_write (ith_resource_data_ptr->util_stat_handle, 0.0);
		ith_resource_data_ptr->utilization = 0.0;

		/* store the background utilization data					*/
		ith_resource_data_ptr->bgutil_state_ptr 	= bgutil_state_ptr;

		/* Initialize the background utilization information		*/
		oms_resource_bg_utilization_get (ith_resource_data_ptr);

		/* Get the time of the next utilization change.                     */
        next_bgutil_change_time = oms_bgutil_static_next_time_get (bgutil_state_ptr);
 
        if (next_bgutil_change_time != OMSC_BGUTIL_STATIC_NO_CHANGE)
            {
            /* Schedule an event for when we will recompute the background  */
            /* utilization and do the utilization statistic update.         */

			/* Since this function is called from the context of oms_simple_cpu	*/
			/* we do not need to issue a process interrupt						*/
            op_intrpt_schedule_call (next_bgutil_change_time, OMSC_EV_BGUTIL_UPDATE,
				oms_resource_bg_utilization_update, ith_resource_data_ptr);
            }

		/* For each resource element, no matter what bg_util data it has	*/
		/* - schedule an interrupt at endsim to update statistics.			*/

		/* Since this function is called from the context of oms_simple_cpu	*/
		/* we do not need to issue a process interrupt						*/
		op_intrpt_schedule_call(OPC_INTRPT_SCHED_CALL_ENDSIM, OMSC_ENDSIM_ONLY_UPDATE,
			oms_resource_bg_utilization_update, ith_resource_data_ptr);
		}

	FRET (new_resource);
	}

OMSC_EXPORT OmsT_Resource_Handle
Oms_Resource_Handle_Auxilliary_Get (Objid node_id, Objid PRG_ARG_UNUSED (mod_id), const char* resource_type)
	{
	OmsT_Resource_Handle	new_resource;
	OmsT_Resource_Data*		ith_resource_data_ptr = OPC_NIL;

	/** A call to oms_resource_handle_get will return a descriptor to the 	**/
	/** CPU resource information. Any other protocol layer will also be		**/
	/** loading the same CPU as the applications. If the other protocol		**/
	/** layers want a seperate resource handle, they request it by a call	**/
	/** to handle_auxilliary_get. This resource handle will not contain any	**/
	/** information on background loading, multi-tasking and multi-resource **/
   	/** capabilities. No statistics are collectible either					**/
	FIN (Oms_Resource_Handle_Auxilliary_Get (node_id, mod_id, resource_type))

	/* Allocate memory	for the resource handle						*/
	new_resource = (OmsT_Resource_Info*) op_prg_mem_alloc (sizeof (OmsT_Resource_Info));

	/* Set the resource characteristics								*/
	new_resource->node_objid	= node_id;

	/* Allocate memory as required to store the resource type		*/
	new_resource->resource_type = (char*) op_prg_mem_alloc (sizeof (strlen (resource_type)+1));

	/* Strcpy the type		*/
	strcpy (new_resource->resource_type, resource_type);

	/* Store the number of resources available						*/
	new_resource->num_resources = 1; /* Just a single resource for all unshared resources */

	/* Create the resource data for each of the resource elements	*/
	new_resource->resource_data_ptr = (OmsT_Resource_Data*) 
		op_prg_mem_alloc (new_resource->num_resources * sizeof (OmsT_Resource_Data));

	/* There is only one resource here, get rid of the for loop */
	/* Loop through each of these resource elements and intialize	*/
	/* their members (e.g., job list, max job ID etc.				*/

       	ith_resource_data_ptr = &new_resource->resource_data_ptr [0];
       	/* Initialize the job related members							*/
       	ith_resource_data_ptr->resource_id			= 1; 
       	ith_resource_data_ptr->job_lptr				= op_prg_list_create ();
       	ith_resource_data_ptr->max_job_id_value		= 0;
       	ith_resource_data_ptr->contention_mode 		= OmsC_Resource_Contention_To_Be_Modeled;
       	ith_resource_data_ptr->next_compl_time		= OPC_DBL_INFINITY;
       	ith_resource_data_ptr->proc_speed_multiplier= 1.0;
       	ith_resource_data_ptr->multi_tasking_info 	= OPC_NIL;

       	/* No statistics collected for auxilliary resources */
       	
       	/* No Bacground loading for auxilliary resources either */
       	ith_resource_data_ptr->bgutil_state_ptr 	= OPC_NIL;

	FRET (new_resource);
	}

OMSC_EXPORT OmsT_Resource_Handle
Oms_Resource_Handle_Get (Objid node_id, Objid PRG_ARG_UNUSED(module_id), 
	const char* resource_type)
	{
	List*					proc_record_list_ptr	= OPC_NIL;
	OmsT_Resource_Handle	rsrc_hndl 				= OPC_NIL;
	OmsT_Pr_Handle			rsrc_proc_record_hndl	= OPC_NIL;
	Boolean					resource_available		= OPC_FALSE;
	char					msg_str1 [80];

	/* Returns a handle to the resources shared across this node	*/
	FIN (OmsT_Resource_Handle_Get (Objid node_id, Objid module_id, char* resource_type))

	/* Create the list required to store the process handles		*/
	proc_record_list_ptr = op_prg_list_create ();

	/* Attempt to find a resource of the specified type in present	*/
	/* in this node.												*/
	resource_available = oms_pr_process_discover (OPC_OBJID_INVALID, proc_record_list_ptr,
		"node objid", 		OMSC_PR_OBJID, node_id,
		"protocol",			OMSC_PR_STRING, "resource",
		"resource type", 	OMSC_PR_STRING, resource_type,
		OPC_NIL);

	if (resource_available)
		{
		/* Return a handle to the resource							*/
		/* If more than one resource of this same type is available	*/
		/* we need to attempt to rendezvous these resources and 	*/
		/* present them as a single resource to the requesting proc	*/

		/* Just get the first process handle						*/
		rsrc_proc_record_hndl = (OmsT_Pr_Handle) op_prg_list_access (proc_record_list_ptr, 
																 OPC_LISTPOS_HEAD);

		/* Obtain the resource handle published by this process		*/
		oms_pr_attr_get (rsrc_proc_record_hndl,
				"resource handle", 	OMSC_PR_POINTER, 	&rsrc_hndl,
				OPC_NIL);
		}
	else
		{
		/* There is no resource of the specified type 		*/
		/* available on this node. Write out a message		*/
		sprintf (msg_str1, "No resource of type %s available", resource_type);
		op_sim_message ( "From function Oms_Resource_Handle_Get	",
						msg_str1);
		}

	/* Clean up the list used for storing the process handles	*/
	while (op_prg_list_size (proc_record_list_ptr))
		{
		op_prg_list_remove (proc_record_list_ptr, OPC_LISTPOS_HEAD);
		}
	op_prg_mem_free (proc_record_list_ptr);

	/* Return the resource handle to the calling function		*/
	FRET (rsrc_hndl);
	}

OMSC_EXPORT OmsT_Resource_Job_Id
Oms_Resource_Job_Insert (OmsT_Resource_Handle rsrc_hndl, Prohandle calling_proc,
	void* job_data, double job_size)
	{
	int							element_to_use		 = 0;
	OmsT_Resource_Data*			resource_element_data= OPC_NIL;
	OmsT_Resource_Job_Handle	job_ptr				= OPC_NIL;
	double						current_time;

	/** Inserts a job into the existing list and computes the job	**/
	/** completion time based on the service scheme.				**/
	FIN (Oms_Resource_Job_Insert (rsrc_hndl, void* job_ptr, double job_size));

	/* Get the current simulation time.								*/
	current_time = op_sim_time ();
	
	/* Make sure that this is valid resource handle					*/
	if (rsrc_hndl == OPC_NIL)
		{
		FRET (OMSC_JOB_ID_INVALID);
		}

	/* Attempt to find a processing element to which the job will	*/
	/* be submitter for processing.									*/
	if (rsrc_hndl->num_resources > 1)
		{
		element_to_use = (int) op_dist_uniform (rsrc_hndl->num_resources);
		}

	/* If there is only one resource element, element to use is 0 	*/
	/* Find the resource data corresponding to the element to use	*/
	resource_element_data = &rsrc_hndl->resource_data_ptr [element_to_use];

	/* Check if the resource element is valid						*/
	if (resource_element_data == OPC_NIL)
		{
		/* This is a fatal error. Terminate the simulation			*/
		oms_resource_fatal_error ("In function Oms_Resource_Job_Insert",
							  	  "Unable to obtain a valid resource data handle");
		}

	/* create a new job and set its members							*/
	job_ptr 		 						= (OmsT_Resource_Job_Info*) op_prg_mem_alloc (sizeof (OmsT_Resource_Job_Info));
	job_ptr->job_id  						= (OmsT_Resource_Job_Id_Info*) op_prg_mem_alloc (sizeof (OmsT_Resource_Job_Id_Info));
	job_ptr->job_id->job_id_value			= ++resource_element_data->max_job_id_value;
	job_ptr->job_id->resource_element_dptr  = resource_element_data;
	job_ptr->submitting_proc				= calling_proc;
	job_ptr->job_data						= job_data;
	job_ptr->job_start_time					= current_time;
	job_ptr->rem_job_size					= job_size;
	job_ptr->last_update_time				= current_time;

	/* Re-visit the job table and compute the completion time of 	*/
	/* the job with the least remaining job size.					*/
	oms_resource_job_table_recompute (resource_element_data, OMSC_RESOURCE_JOB_ID_NONE,
									job_ptr, OmsC_Resource_Recompute_Trigger_Job_Insert);

	FRET (job_ptr->job_id);
	}

double
Oms_Resource_Utilization_Get (OmsT_Resource_Handle rsrc_hndl)
	{
	int                  i;
	double               avg_util = 0.0;
	OmsT_Resource_Data*  ith_resource_data_ptr;

	/* Get the average utilization across all of the resources. */
	FIN (Oms_Resource_Utilization_Get (rsrc_hndl));
	
	/* Loop through all of the resource elements */
	/* and add up there utilizations.            */
	for (i = 0; i < rsrc_hndl->num_resources; i++)
		{
		ith_resource_data_ptr = &rsrc_hndl->resource_data_ptr [i];
		
		avg_util += ith_resource_data_ptr->utilization;
		}

	if (rsrc_hndl->num_resources > 0)
		{
		avg_util = avg_util / rsrc_hndl->num_resources;
		}
	else
		{
		avg_util = 0.0;
		}
	
	FRET (avg_util);
	}


static OmsT_Resource_Job_Handle 
oms_resource_job_table_recompute (OmsT_Resource_Data* resource_data_ptr, 
	OmsT_Resource_Job_Id_Value job_id_value, /* Job that completed */
	OmsT_Resource_Job_Handle new_job_ptr, /* Job to be inserted */ 
    OmsT_Resource_Recompute_Trigger trigger)
	{
	char				msg_str1 [64];
	char				msg_str2 [64];
	char				msg_str3 [64];
	char				msg_str4 [64];
	int					current_rsrc_load 			= 0;
	int					new_rsrc_load	  			= 0;
	int					index_i						= 0;
	int					index_of_completed_job 		= OPC_INT_UNDEF;
	double				job_done_since_last_update 	= 0.0;
	double				resource_avail_time			= 1.0;
	double				current_bg_utilization		= 0.0;
	double				least_remaining_job_size	= OPC_DBL_INFINITY;
	double				current_time;
	OmsT_Resource_Job_Handle completed_job_ptr  	= OPC_NIL; 
	OmsT_Resource_Job_Handle ith_job_ptr  			= OPC_NIL; 
	PrgT_List_Cell * cell_ptr;
		
	/** Procedure that recomputes the completion times. Based on what	**/
	/** triggered the recomputation of the routes, either inserting a	**/
	/** new job or completion of a existing job, the resource load is	**/
	/** computed and the time remaining for each job is updated.		**/
	/** This procedure also takes into account multi-tasking table and	**/
	/** background utilization configurations.							**/
	FIN (oms_resource_completion_time_recompute (resource_data_ptr, job_id_value, job_ptr, trigger))

	/* Get the current simulation time.									*/
	current_time = op_sim_time ();
	
	/********************************************************************/
	/* Step 1: 	Compute current load and the new load on the resource	*/
	/* 			based on the event that triggered the recomputation		*/	
	/********************************************************************/
	switch (trigger)
		{
		case OmsC_Resource_Recompute_Trigger_Job_Insert:
			{
			/* Cancel the previously scheduled completion event			*/
			if (op_ev_valid (resource_data_ptr->next_due_evhandle))
				{
				op_ev_cancel (resource_data_ptr->next_due_evhandle);
				op_prg_mem_free (resource_data_ptr->next_due_evhandle_infoptr);
				}

			/* Get the current resource load							*/
			current_rsrc_load = op_prg_list_size (resource_data_ptr->job_lptr);

			/* The new resource load after inserting the new job		*/
			new_rsrc_load	  = current_rsrc_load + 1;

			/* If the current load is zero it means that the resource 	*/
			/* been idle for a while. If the resource had background 	*/
			/* utilization update the utilization stats.				*/
			if (current_rsrc_load == 0)
				{
				/* continue if there is any background utilization specified */
				if (resource_data_ptr->bgutil_state_ptr != OPC_NIL &&
					resource_data_ptr->bgutil_state_ptr->index_max>=0)
					{
					oms_resource_bg_utilization_stats_update (resource_data_ptr);
					}
				}

			/* Initialize the least remaining job size and the next due	*/
			/* job to the new job. The new job is not yet added to the	*/
			/* list.													*/
			least_remaining_job_size            = new_job_ptr->rem_job_size;
            resource_data_ptr->next_due_job     = new_job_ptr;

			break;
			}

		case OmsC_Resource_Recompute_Trigger_Job_Terminate:
			{
			/* If a job is being terminated the current schedule 		*/
			/* completion is not valid. Cancel that event				*/
			/* Further processing for Job termination and job 			*/
			/* completion events are the same. Just fall through to the	*/
			/* next case. Need not break here.							*/
			}

		case OmsC_Resource_Recompute_Trigger_Job_Complete:
			{
			/* The current resource load								*/
			current_rsrc_load = op_prg_list_size (resource_data_ptr->job_lptr);

			/* New resource load after removing the completed job		*/
			new_rsrc_load	  = current_rsrc_load - 1;

			break;
			}

		case OmsC_Resource_Recompute_Trigger_Bgutil_Update:
			{
			/* Cancel the previously scheduled completion event			*/
			if (op_ev_valid (resource_data_ptr->next_due_evhandle))
				{
				op_ev_cancel (resource_data_ptr->next_due_evhandle);
				op_prg_mem_free (resource_data_ptr->next_due_evhandle_infoptr);
				}

			/* The current load and the new load are the same 			*/
			current_rsrc_load = new_rsrc_load = op_prg_list_size (resource_data_ptr->job_lptr);

			/* Update the background utilization statistics				*/
			/* continue if there is any background utilization specified*/
			if (current_rsrc_load == 0 && resource_data_ptr->bgutil_state_ptr != OPC_NIL &&
				resource_data_ptr->bgutil_state_ptr->index_max>=0)
				{
				oms_resource_bg_utilization_stats_update (resource_data_ptr);
				}

			break;
			}
		}

	/********************************************************************/
	/* Step 2: Visit each of the ongoing jobs and update the remaining	*/
	/* time for each of them.											*/
	/*******************************************************************/

	/* Having initialized the current load and new load compute the 	*/
	/* amount of work that has been completed for each job based on 	*/
	/* the current load and the time remaining for each job based on	*/
	/* the new load. Consider multi-taksing and bgutil configs also		*/
	for (cell_ptr = prg_list_head_cell_get (resource_data_ptr->job_lptr), index_i = 0;
		 cell_ptr;
		 cell_ptr = prg_list_cell_next_get (cell_ptr), index_i++)
		{
		/* Inspect each job currently being processed					*/ 
		ith_job_ptr = (OmsT_Resource_Job_Handle)prg_list_cell_data_get (cell_ptr);

		if (ith_job_ptr->job_id->job_id_value == job_id_value)
			{
			/* This is the job to be removed note note down the job 	*/
			/* index and it will be removed after the recomputation		*/
			/* The time remaining for this job need not be computed		*/
			/* as this job is not  complete and hence nothing remains	*/
			index_of_completed_job  = index_i;
			continue;
			}

		/* From the multi-tasking table find the fraction of the    	*/
        /* resource time each job could have gotten given the      		*/
        /* current load.                                            	*/
        resource_avail_time = oms_resource_proc_fraction_get (resource_data_ptr, current_rsrc_load);
    
		/* The resource availability time could have been 		*/
		/* further reduced if there was background utilization	*/
		if (resource_data_ptr->prev_bg_utilization > 0.0)
			{
			resource_avail_time = (1.0 - resource_data_ptr->prev_bg_utilization) * resource_avail_time;
			}

        /* Compute how much of this job has been completed since    	*/
        /* it was last visited.                                     	*/
        if (resource_data_ptr->contention_mode == OmsC_Resource_Contention_Already_Modeled)
            {
            job_done_since_last_update = (current_time - ith_job_ptr->last_update_time) *
											resource_data_ptr->proc_speed_multiplier;
            }
        else
            {
            job_done_since_last_update = ((current_time * resource_avail_time) - 
											(ith_job_ptr->last_update_time * resource_avail_time)) * 
											(resource_data_ptr->proc_speed_multiplier);
            }
 
        /* How much of the job still remains                        */
        ith_job_ptr->rem_job_size -= job_done_since_last_update;

		/* If the remaining job size is lesser than 1E-15 (very small) 	*/
		/* set the remaning job size to be 0.0. It is possible that we	*/
		/* could run into some precision problems if the job sizes got	*/
		/* that small.													*/
		if (fabs (ith_job_ptr->rem_job_size) < OMSC_RESOURCE_JOB_SIZE_LOWER_BOUND)
			{
			ith_job_ptr->rem_job_size = 0.0;
			}

        /* Check if the remaining time is the lesser than any other */
        /* remaining time previously encountered.                   */
        if (ith_job_ptr->rem_job_size < least_remaining_job_size)
            {
            least_remaining_job_size            = ith_job_ptr->rem_job_size;
            resource_data_ptr->next_due_job 	= ith_job_ptr;
            }
    
        /* Update the time at which the job status was updated      */
        ith_job_ptr->last_update_time = current_time;
 
        /* Continue with the loop                                   */
        }
		
	/* If we have comleted a job or terminated an existing one make	*/
	/* sure that we successfully located the job					*/
	if (trigger == OmsC_Resource_Recompute_Trigger_Job_Terminate)
		{
		/* Check the index of completed job and ensure that it is 	*/
		/* not OPC_INT_INVALID										*/
		if (index_of_completed_job == OPC_INT_UNDEF)
			{
			FRET (OPC_NIL);
			}
		else
			{
			/* The job to be terminated is a valid job. Cancel the 	*/
			/* currently schedule next completion time 				*/
			if ( op_ev_valid (resource_data_ptr->next_due_evhandle))
				{
				op_ev_cancel (resource_data_ptr->next_due_evhandle);
				op_prg_mem_free (resource_data_ptr->next_due_evhandle_infoptr);
				}
			}	
		}

	/********************************************************************/
	/* Step 3: Recompute the actual completion time (after accounting 	*/
	/* for the contention) and schedule an interrupt					*/
	/********************************************************************/

	/* Compute the current background utilization			*/
	current_bg_utilization = oms_resource_bg_utilization_get (resource_data_ptr);

	/* If the recomputation was triggered by a job completion it is	*/
	/* possible that the new resource load could be zero.			*/
	/* Schedule the next completion only if there are ongoing jobs	*/
	if (new_rsrc_load > 0)
		{
		/* Compute the completion time for the next due job             */
        if (resource_data_ptr->contention_mode == OmsC_Resource_Contention_Already_Modeled)
            {
            resource_data_ptr->next_compl_time = current_time + 
								(least_remaining_job_size / resource_data_ptr->proc_speed_multiplier);
            }
        else
            {
			/* Compute the fraction of the resource time available	*/
			/* for each job.										*/
            resource_avail_time = oms_resource_proc_fraction_get (resource_data_ptr, new_rsrc_load);

			/* The resource availability time could have been 		*/
			/* further reduced if there was background utilization	*/
			if (current_bg_utilization > 0.0)
				{
				resource_avail_time = (1.0 - current_bg_utilization) * resource_avail_time;
				}

            /* Compute the next completion time                     */
            resource_data_ptr->next_compl_time = current_time + (least_remaining_job_size / resource_avail_time 
                                                                    / resource_data_ptr->proc_speed_multiplier);
            }
         
        if (op_prg_odb_ltrace_active ("oms_resource"))
            {
            sprintf (msg_str1, "Job due for completion next: %d", 
								resource_data_ptr->next_due_job->job_id->job_id_value);
            sprintf (msg_str2, "         Remaining Job Size: %g (secs)",
                                            resource_data_ptr->next_due_job->rem_job_size);
            sprintf (msg_str3, "            Completion Time: %g (secs)", resource_data_ptr->next_compl_time);
            sprintf (msg_str4, "            Job Started at : %g (secs)",
                                            resource_data_ptr->next_due_job->job_start_time);

            op_prg_odb_print_minor (msg_str1, msg_str2, msg_str3, msg_str4, OPC_NIL);
            }
 
		/* Ensure that the next compl time is not less than */
		/* the current time.								*/
		if (resource_data_ptr->next_compl_time < current_time)
			{
			/* Set it to current time						*/
			resource_data_ptr->next_compl_time = current_time;
			}

        /* schedule an interrupt for the job completion.	*/
		oms_resource_schedule_call (resource_data_ptr->simple_cpu_prohndl, 
									resource_data_ptr->next_compl_time, 
									oms_resource_job_completed,  /* function to be called	*/
									resource_data_ptr->next_due_job->job_id->job_id_value, /* event code	*/
									resource_data_ptr->next_due_job->job_id, /* data pointer passed to the function	*/
									&(resource_data_ptr->next_due_evhandle_infoptr), 
									&(resource_data_ptr->next_due_evhandle));
		}
	else
		{
		/* There are no jobs being processed.							*/
        /* Reinitialize the values of the next jobs due to complete     */
        resource_data_ptr->next_compl_time  = OPC_DBL_INFINITY;
        resource_data_ptr->next_due_job     = OPC_NIL;
        }

	/********************************************************************/
	/* Step 4: Insert or Remove the job as per the trigger				*/
	/********************************************************************/
	switch (trigger)
        {
        case OmsC_Resource_Recompute_Trigger_Job_Insert:
            {
			/* Insert the new job into the list							*/
			op_prg_list_insert (resource_data_ptr->job_lptr, new_job_ptr, OPC_LISTPOS_TAIL);

			/* If the current load is zero then the resource has been	*/
			/* idle for a while. Update the Background utilization as 	*/
			/* appropriately and mark the resource as currently in use	*/
			if (current_rsrc_load == 0 &&
				op_stat_valid (resource_data_ptr->util_stat_handle))
				{
        		op_stat_write (resource_data_ptr->util_stat_handle, 100.0);
				resource_data_ptr->utilization += 1.0;
				}

            break;
            }
 
        case OmsC_Resource_Recompute_Trigger_Job_Complete:
		case OmsC_Resource_Recompute_Trigger_Job_Terminate:
            {
			/* Remove the job identified earlier from the list			*/
			completed_job_ptr = (OmsT_Resource_Job_Handle) op_prg_list_remove (resource_data_ptr->job_lptr, index_of_completed_job);

			/* If the new load is zero then the resource is not being	*/
			/* utilized. Write out the utilization statistic			*/
			if (new_rsrc_load == 0)
				{
				/* Note down the time. Required for recording the 		*/
				/* background utilization statistic later.				*/
				resource_data_ptr->resource_idle_time = current_time;

				/* Mark the resource as not utilized					*/
				if (op_stat_valid (resource_data_ptr->util_stat_handle))
        			op_stat_write (resource_data_ptr->util_stat_handle, 0.0);
				}

            break;
            }

		/* Nothing needs to be done at this stage if the recompute was	*/
		/* triggered by background utilization.							*/

		/* End of Switch */ 
        }

	/* Return the completed job ptr. If the trigger was job insert or	*/
	/* bgutil update then the completed job ptr would be OPC_NIL		*/
	FRET (completed_job_ptr);
	}

static void
oms_resource_job_completed (void* arg_ptr, int code)
	{
	Boolean						trace_active			= OPC_FALSE;
	OmsT_Resource_Job_Handle	completed_job_ptr	 	= OPC_NIL;
	OmsT_Resource_Data*         resource_element_data	= OPC_NIL;
	OmsT_Resource_Job_Id_Info*	job_id					= OPC_NIL;
	OmsT_Resource_Job_Id_Value	job_id_value			= OMSC_JOB_ID_VALUE_INVALID;
	Ici*						job_info_iciptr			= OPC_NIL;

	/* This procedure will be called when a job is completed. This	*/
	/* is as a result of the procedure call interrupt.				*/
	FIN (oms_resource_job_completed (void* arg_ptr));

	/* The argument passed is the resrouce handle and the interrupt	*/
	/* code is the job ID.											*/
	trace_active = op_prg_odb_ltrace_active ("oms_resource");

	/* Get the job ID which just completed							*/
	job_id_value = code;
	
	/* Cast the argument to be a resource handle					*/
	job_id = (OmsT_Resource_Job_Id_Info*) arg_ptr;

	/* The resource element that is servicing this job is a member	*/
	/* of this job identifier information data						*/
	resource_element_data = (OmsT_Resource_Data*) job_id->resource_element_dptr;

	/* Make sure that this is valid resource handle					*/
	if (resource_element_data == OPC_NIL)
		{
		FOUT;
		}

	if (trace_active)
		{
		op_prg_odb_print_major ("Job Completed", "Recomputing job table", OPC_NIL);
		}

	/* Re-visit the job table and compute the completion time of    */
    /* the job with the least remaining job size.                   */
    completed_job_ptr = oms_resource_job_table_recompute (resource_element_data, 
										job_id_value, /* job to be removed*/ OPC_NIL, 
										OmsC_Resource_Recompute_Trigger_Job_Complete);

	/* Create an ICI that carries the job data              */
	if (completed_job_ptr->job_data != OPC_NIL)
		{
    	job_info_iciptr = op_ici_create ("oms_job_data");
    	op_ici_attr_set (job_info_iciptr, "job data", completed_job_ptr->job_data);
		op_ici_attr_set (job_info_iciptr, "job id", job_id);
    	op_ici_install (job_info_iciptr);
		}
	else
		{
		/* There is no job data to be passed to the calling proc     */
		op_ici_install (OPC_NIL);
		}
             
    /* Indicate the process that submitted the job      */
    op_intrpt_schedule_process (completed_job_ptr->submitting_proc, op_sim_time (),
                                OMSC_JOB_COMPLETE);

	/* Free up the memory allocated for the job id		*/
	/* It is now upon the calling process to free the	*/
	/* job ID.											*/
	/* op_prg_mem_free (job_id);						*/

	/* Free up the memory allocated for the job handle	*/
	op_prg_mem_free (completed_job_ptr);
	
	FOUT;
	}

OMSC_EXPORT Compcode
Oms_Resource_Job_Terminate (OmsT_Resource_Job_Id job_to_be_deleted, void** job_data_pptr)
	{
	Boolean						trace_active		 = OPC_FALSE;
	OmsT_Resource_Data*			resource_element_data= OPC_NIL;
	OmsT_Resource_Job_Handle	completed_job_ptr 	 = OPC_NIL;
	OmsT_Resource_Job_Id_Value	job_id_value		 = OPC_NIL;
	char						msg_str1 [80];

	/** This function is called when a job needs to be 	**/
	/** terminated prematurely. The Job ID that is 		**/
	/** returned  when the job gets inserted is 		**/
	/** passed to this function.						**/
	FIN (oms_resource_job_terminate (OmsT_Resource_Job_Id job_to_be_deleted));

	/* Obtain the resource element which is servicing	*/
	/* servicing this job								*/
	resource_element_data = (OmsT_Resource_Data*) job_to_be_deleted->resource_element_dptr;
	job_id_value		  = job_to_be_deleted->job_id_value;
	trace_active 		  = op_prg_odb_ltrace_active ("oms_resource");

	if (resource_element_data == OPC_NIL)
		FRET (OPC_COMPCODE_FAILURE);

	if (trace_active)
		{
		/* Create the trace message							*/
		sprintf (msg_str1, "Terminating Job #%d", job_id_value);	
		op_prg_odb_print_major (msg_str1, "Recomputing job table", OPC_NIL);
		}

	/* Re-visit the job table and recompute completion times */
    completed_job_ptr = oms_resource_job_table_recompute (resource_element_data, 
										job_id_value, /* job to be removed*/ 
										OPC_NIL /* Nothing to be inserted */, 
										OmsC_Resource_Recompute_Trigger_Job_Terminate);

	/* Make sure that the job to be terminated was actually	*/
	/* located in the job table								*/
	if (completed_job_ptr == OPC_NIL)
		{
		FRET (OPC_COMPCODE_FAILURE);
		}

	/* Send back the job data to the calling process		*/
	/* The resource package does not have any authority on	*/
	/* this data. The calling process should decide if the	*/
	/* should be preserved or destroyed						*/
	if (job_data_pptr != OPC_NIL)
		*job_data_pptr = completed_job_ptr->job_data;

	/* Free up the memory allocated for the job that was 	*/
	/* just terminated										*/
	op_prg_mem_free (completed_job_ptr);

	/* Free up the memory for the job id					*/
	op_prg_mem_free (job_to_be_deleted);

	FRET (OPC_COMPCODE_SUCCESS);
	}

OMSC_EXPORT List*
Oms_Resource_Self_Job_List_Get (OmsT_Resource_Handle rsrc_hndl, Prohandle calling_proc)
	{
	List*						ret_list_ptr			= OPC_NIL;
	OmsT_Resource_Data*			ith_rsrc_elem_data_ptr  = OPC_NIL;
	OmsT_Resource_Job_Handle	ith_job_handle			= OPC_NIL;
	int							num_rsrc_elems			= 0;
	int							num_jobs				= 0;
	int							index_i					= 0;
	int							job_index_i				= 0;

	/** Procedure to return a list of Job Ids of all the	**/
	/** jobs that were submitted by the calling process		**/
	FIN (Oms_Resource_Self_Job_List_Get (rsrc_hndl, calling_proc))

	/* Create the list that will contain the Job Ids		*/
	ret_list_ptr = op_prg_list_create ();

	/* Obtain the number of resources elements present		*/
	num_rsrc_elems = rsrc_hndl->num_resources;

	for (index_i = 0; index_i < num_rsrc_elems; index_i++)
		{
		ith_rsrc_elem_data_ptr 		= &rsrc_hndl->resource_data_ptr [index_i]; 
		num_jobs					= op_prg_list_size (ith_rsrc_elem_data_ptr->job_lptr);

		/* Loop through all the jobs in the job list and	*/
		/* add the job IDs submitted by the calling proc	*/
		/* to the job list									*/
		for (job_index_i = 0; job_index_i < num_jobs; job_index_i++)
			{
			/* Access the jobs in the list and store the 	*/
			/* ID in the list if the submitting proc is 	*/
			/* the same as the calling proc					*/
			ith_job_handle = (OmsT_Resource_Job_Handle) op_prg_list_access (ith_rsrc_elem_data_ptr->job_lptr,
																	job_index_i);

			/* Check for the submitting proc				*/
			if (op_pro_id (ith_job_handle->submitting_proc) == op_pro_id (calling_proc))
				{
				/* This job should be returned to be calling*/
				/* process									*/
				op_prg_list_insert (ret_list_ptr, ith_job_handle->job_id, OPC_LISTPOS_TAIL);
				}

			/* Move on to the next job						*/
			}
		
		/* Move on to the next resource element				*/
		}

	/* Return the list										*/
	FRET (ret_list_ptr);

	}

OMSC_EXPORT Boolean
Oms_Resource_Job_Id_Equal (OmsT_Resource_Job_Id first_job_id, OmsT_Resource_Job_Id second_job_id)
	{
	OmsT_Resource_Data*	first_job_id_resource_dptr = OPC_NIL;
	OmsT_Resource_Data* second_job_id_resource_dptr = OPC_NIL;

	/** Returns OPC TRUE if the job id values are the same. **/
	/** It is just not the job ID value that needs to be 	**/
	/** compared but also the resource element that the 	**/
	/** jobs are submitted to. The Job ID values are unique **/
	/** only across a single resource element				**/
	FIN (Oms_Resource_Job_Id_Equal (first_job, second_job))

	/* Deal with invalid job ids */
	if (first_job_id == OMSC_JOB_ID_INVALID)
		{
		if (second_job_id == OMSC_JOB_ID_INVALID)
			{
			FRET (OPC_TRUE);
			}
		FRET (OPC_FALSE);
		}
	else if (second_job_id == OMSC_JOB_ID_INVALID)
		{
		FRET (OPC_FALSE);
		}

	/* Return OPC_TRUE if both the job ID values and the	**/
	/* the resource elment IDs match						**/
	if (first_job_id->job_id_value == second_job_id->job_id_value)
		{
		first_job_id_resource_dptr = (OmsT_Resource_Data*) first_job_id->resource_element_dptr;
		second_job_id_resource_dptr = (OmsT_Resource_Data*) second_job_id->resource_element_dptr;

		/* Check if both the job IDs are referring to the 	*/
		/* same resource element 							*/
		if (first_job_id_resource_dptr->resource_id == second_job_id_resource_dptr->resource_id)
			{
			/* Return TRUE	*/
			FRET (OPC_TRUE);
			}
		}

	/* Even if one of the conditions is not satisfied, 		*/
	/* return OPC_FALSE 									*/
	FRET (OPC_FALSE);
	}

static double
oms_resource_proc_fraction_get (OmsT_Resource_Data* rsrc_data_ptr, int jobs)
    {
    int         			table_index;
	int						table_entries;
    char        			msg0 [128];
    int         			prev_jobs;
    OmsT_Interpolation_Mode interpolation_mode;
	OmsT_Multi_Task_Table*	multi_tasking_table;
    double      			prev_proc_fraction = 0.0;
    double      			proc_fraction = 0.0;

    /** The function returns the processing fraction depending on the 			**/
    /** number of jobs on the server. Also if the job entry does not match to   **/
    /** any table entry, then the processing fraction value is calculated based **/
    /** on the interpolation mode specified. If the interpolation mode is HOLD  **/
    /** then the last table entry which is less than the current jobs value is  **/
    /** is searched for the processing fraction. Else the processing fraction   **/
    /** is calculated by linear interpolation from the last found nearest entry **/
    FIN (oms_get_proc_fraction (jobs));

	/* If there is multi-tasking info provided for the processor use it	*/
	/* otherwise return a fraction of 1/num_jobs						*/
	if (rsrc_data_ptr->multi_tasking_info == OPC_NIL)
		{
		proc_fraction = 1.0/jobs;
		FRET (proc_fraction);
		}
	else
		{
		/* For ease of reference store multi_tasking_table into a temp variable */
		multi_tasking_table = rsrc_data_ptr->multi_tasking_info->multi_tasking_table;
		table_entries 		= rsrc_data_ptr->multi_tasking_info->num_entries;

    	/* The trace mode active enables the printing of the following line */
    	if (op_prg_odb_ltrace_active ("oms_resource"))
        	{
        	sprintf (msg0, "The Number of entries = %d", table_entries);
        	op_prg_odb_print_minor (msg0, OPC_NIL);
        	}

    	/* For all the table entries match the jobs to the no_of_jobs in the*/
    	/* table and return the processing fraction corresponding to that   */
    	for (table_index = 0; table_index < table_entries; ++table_index)
        	{
        	/* No match , continue stepping through the table               */
        	if (multi_tasking_table [table_index].no_of_tasks < jobs)
            	continue;

        	/* The current jobs exactly matches the number of jobs in the   */
        	/* table_index th entry for the table. Return the performance   */
        	/* fraction for that table_index.                               */
        	else if ( multi_tasking_table [table_index].no_of_tasks == jobs)
            	{
            	FRET (multi_tasking_table [table_index].performance_fraction);
            	}

        	/* The current jobs have to be interpolated to obtain the approx.*/
        	/* processing fraction value from the table                      */
        	else
            	{
            	/* If the current number of jobs are less than the first    */
            	/* in the table, then return the processing fraction of the */
            	/* first table entry.                               		*/
				if (table_index == 0)
                	{
                	FRET (multi_tasking_table [table_index].performance_fraction);
                	}
            	else 
                	{
                	/* Get the interpolation mode   (HOLD or LINEAR)             */  
                	interpolation_mode = multi_tasking_table [table_index - 1].interpolate_mode;

                	/* If the HOLD mode is specified for the first entry than return    */
                	/* the processing fraction of the previous entry.                   */
                	if (interpolation_mode == OmsC_Hold)
                    	{
                    	FRET (multi_tasking_table [table_index - 1].performance_fraction);
                    	}

                	/* In the LINEAR mode, the upper and lower table entries are interpolated   */
                	/* to get the delta value and the processing fraction would be the multi-   */
                	/* plication of delta and the jobs.                                         */
                	else if (interpolation_mode == OmsC_Linear)
                    	{
                    	/* Here the ratio of the previous jobs to the current jobs is taken     */
                    	/* and multilplied by the prevvious processing fraction to get the      */
                    	/* current processing fraction                                          */
                    	prev_jobs = multi_tasking_table [table_index - 1].no_of_tasks;
                    	prev_proc_fraction = multi_tasking_table [table_index - 1].performance_fraction;

                    	/* In case of Multi-processor systems where the previous and the current*/
                    	/* processing fraction match, the same processing fraction is returned  */
                    	if (prev_proc_fraction == multi_tasking_table [table_index].performance_fraction)
                        	{
                        	FRET (prev_proc_fraction);
                        	}
                    	else 
                        	{
                        	/* The new processing fraction is obtained from the ratio previous jobs */
                        	/* to the current one and multiplied by the previous processing fraction*/
                        	proc_fraction = ((double)(prev_jobs))/jobs;
                        	proc_fraction *= prev_proc_fraction;
                        	FRET (proc_fraction);
                        	}
                    	}    
                	}
            	}    
        	}

    	/* The current number of jobs does not lie in any of the specified  */
    	/* ranges. What needs to be done now is to return the performance   */
    	/* fraction of the last table entry. This would hold the processing */
    	/* fraction after the interval expires.                             */
    	FRET (multi_tasking_table [table_index - 1].performance_fraction);

		}
    }

static void
oms_resource_schedule_call (Prohandle prohndl, double event_time, SimT_Intrpt_Callback func_ptr, 
							int code, void * state_info_ptr, 
							OmsT_Resource_Function_Call_Info ** ret_infopptr, Evhandle * ret_evhndl_ptr)
	{
	Evhandle							evhndl;
	OmsT_Resource_Function_Call_Info *	call_info_ptr;

	FIN (oms_resource_schedule_call (prohndl, event_time, func_ptr, code, state_info_ptr, ret_icipptr, ret_evhndl_ptr));
	
	/* Allocate an instance of the call info ptr and set the required info	*/
	/* to be passed to the simple CPU process.								*/
	call_info_ptr = (OmsT_Resource_Function_Call_Info *) op_prg_mem_alloc (sizeof (OmsT_Resource_Function_Call_Info));
	if (call_info_ptr == OPC_NIL)
		{
		oms_resource_fatal_error (
				"Could not allocate memory for call info state pointer", "Cannot schedule call");
		}

	call_info_ptr->func_ptr			= func_ptr;
	call_info_ptr->state_info_ptr	= state_info_ptr;
	call_info_ptr->code 			= code;

	/* Schedule a process interrupt & set the call info as event state		*/
	op_ev_state_install (call_info_ptr, OPC_NIL);
	evhndl = op_intrpt_schedule_process (prohndl, event_time, OMSC_SIMPLE_CPU_SCHEDULE_CALL);

	/* Uninstall the event state											*/
	op_ev_state_install (OPC_NIL, OPC_NIL);

	/* If the info pointer, event handle have been requested return the same*/
	if (ret_infopptr)
		*ret_infopptr = call_info_ptr;

	if (ret_evhndl_ptr)
		*ret_evhndl_ptr = evhndl;

	FOUT;
	}

static double
oms_resource_bg_utilization_get (OmsT_Resource_Data* rsrc_data_ptr)
	{
	double 	spec_background_utilization 	= 0.0;
	double 	background_utilization			= 0.0;
	double 	current_time;

	/** Procedure to identify how much of the processor is being used by**/
	/** the background process.											**/
	FIN (oms_resource_bg_utilization_get (rsrc_data_ptr));
	
	/* Get the current simulation time.									*/
	current_time = op_sim_time ();
		
	/* Check if this resource unit is background loaded					*/
	if (rsrc_data_ptr->bgutil_state_ptr == OPC_NIL)
		{
		FRET (0.0)
		}
	
	/* Get the current background utilization as was specified	*/
	/* by the background utilization model attribute.			*/
	spec_background_utilization = oms_bgutil_static_utilization_get (rsrc_data_ptr->bgutil_state_ptr, 
																	 current_time, OmsC_Bgutil_Get_Cur);

	/* The utilization we will use here is stochastically based */
	/* on the utilization specified.							*/
	background_utilization = oms_bgutil_dist_utilization (spec_background_utilization, OMSC_BGUTIL_DIST_FACTOR);

	/* Remember this background utilization.			*/
	rsrc_data_ptr->prev_bg_utilization 	= background_utilization;
	rsrc_data_ptr->prev_bg_util_spec	= spec_background_utilization;

	FRET (background_utilization);
	}

static void
oms_resource_bg_utilization_update (void* arg_ptr, int PRG_ARG_UNUSED (code))
	{
	double						next_bgutil_change_time = OPC_DBL_INFINITY;
	OmsT_Resource_Data*			resource_data_ptr		= OPC_NIL;
	OmsT_Bgutil_Static_State*	bgutil_state_ptr		= OPC_NIL;

	/** Procedure to udpate the background utilization status based	**/
	/** on the background utilization specified for this resource	**/
	FIN (oms_resource_bg_utilization_update (void* arg_ptr));

	/* Cast the argument ptr as a resource data ptr					*/
	resource_data_ptr = (OmsT_Resource_Data*) arg_ptr;
	bgutil_state_ptr  = resource_data_ptr->bgutil_state_ptr;

	if (bgutil_state_ptr != OPC_NIL &&
		bgutil_state_ptr->index_max >= 0)
		{
		/* Recompute the job completion times, which will also	*/
		/* update the utilization statistics.					*/
		oms_resource_job_table_recompute (resource_data_ptr, 
										  OMSC_RESOURCE_JOB_ID_NONE,
										  OPC_NIL, 
										  OmsC_Resource_Recompute_Trigger_Bgutil_Update);

		/* Get the time of the next utilization change. 					*/
		next_bgutil_change_time = oms_bgutil_static_next_time_get (bgutil_state_ptr);

		if (next_bgutil_change_time != OMSC_BGUTIL_STATIC_NO_CHANGE)
			{
			/* Schedule an event for when we will recompute the background 	*/
			/* utilization and do the utilization statistic update.			*/
			oms_resource_schedule_call (resource_data_ptr->simple_cpu_prohndl, 
										next_bgutil_change_time, 
										oms_resource_bg_utilization_update,  /* function to be called	*/
										OMSC_EV_BGUTIL_UPDATE, /* event code	*/
										resource_data_ptr, /* data pointer passed to the function	*/
										OPC_NIL, OPC_NIL); /* don't need the info and event handle	*/
			}
		}
		
	FOUT;
	}

static void
oms_resource_bg_utilization_stats_update (OmsT_Resource_Data* resource_data_ptr)
	{
	int							intrvl_index 		= 0;
	double						current_time;
	double						backdate_time		= 0;
	double						busy_duration		= 0.0;
	double						segment_duration	= 0.0;
	double						segment_utilization	= 0.0;
	static Boolean are_intervals_fixed = OPC_FALSE; 
	static double  update_intv_length = 1; 
	int num_segments = 0;	
	double sim_duration = 1000; 
	int values_per_sim = 100;
	
	/** Update the background utilization statistics for the resource	**/
	FIN (oms_resource_bg_utilization_stats_update (resource_data_ptr));

	/* Get the current simulation time.									*/
	current_time = op_sim_time ();
		
       	/* Background utilization statistics are updated	*/
       	/* in the time duration when a resource is idle. 	*/
		
       	/* There is no need to update the statistics when	*/
       	/* a resource is busy as the job in service already	*/
       	/* accounts for background utilization.				*/
		
       	/* When a simulation is terminated, this routine is	*/
       	/* invoked to update statistics. If a resource was	*/
       	/* busy, not doing this check will result in logs 	*/
       	/* about data points being written after a bucket 	*/
       	/* has been closed.									*/

       	/* We model a static bgutil utilization of say 60%, by choosing  */
       	/* "small enough" time intervals, and marking the resource busy  */
       	/* 60% of each interval, while marking it free the remaining 40% */
		
       	/* "Small enough" for the time intervals used in writing to the   */
       	/* utilization statistic, means they should be smaller than the   */
       	/* average data collection time that goes in collecting one point */
       	/* in the utilization statistic. That way, the user will see the  */
       	/* time-averaged utilization he expects, even if the instantaneous*/
       	/* (non-average) value of the resource utilization statistic can  */
       	/* only be either 100% or 0% */ 
       	if (are_intervals_fixed == OPC_FALSE)
       		{
       		/* The length of the utilization interval will be fixed only once. */
       		/* The granularity of the utilization interval should be smaller   */
       		/* than the bucket granularity of the statistics. Assume defaults  */
       		/* for the bucket granularity of the statistic. */
       		 
       		if (op_ima_sim_attr_exists("duration") == OPC_TRUE)
       			{
       			op_ima_sim_attr_get(OPC_IMA_DOUBLE, "duration", &sim_duration);
       			}
				
       		if (op_ima_sim_attr_exists("num_collect_values") == OPC_TRUE)
       			{
       			op_ima_sim_attr_get(OPC_IMA_INTEGER, "num_collect_values", &values_per_sim);
       			}
			
       		/* avoid division by zero */
       		if (values_per_sim == 0)
       		    values_per_sim = 100;
			
       		update_intv_length	= sim_duration / values_per_sim; 
       		are_intervals_fixed = OPC_TRUE; 
       		}
		
       	/* We will start backdating at the time the processor went idle. */
       	backdate_time = resource_data_ptr->resource_idle_time;

       	/* Check for boundary conditions before starting the update */
       	if ((current_time == backdate_time) ||
       		(current_time - backdate_time < 1.0e-6) ||
       		(backdate_time > current_time))
       		FOUT;
		
       	/* We divide the entire period into equal sub-intervals, called utilization   */  
       	/* intervals. For each utilization interval, we will write two points to the  */
       	/* utilization statistic: the first of 100% utilization at the beginning,     */
       	/* the second 0% somewhere in the middle of the intervals, in such a way that */
       	/* the time interval between the first point and the second point (meaning    */
       	/* the 100% utilization period) will extend a proportion p out of the length  */
       	/* of the whole utilization intervals. We choose p to equal the utilization   */
       	/* level. Thus a time average over the utilization intervals should give the  */
       	/* utilization level configured for the static background utilization.        */
		
       	/* The granularity of the utilization intervals will be 50 times finer than */
       	/* the granularity of default statistic buckets for the utilization stat.   */
       	num_segments = 50 * (current_time - backdate_time)/update_intv_length;
		
       	/* Do not allow the number of utilization intervals to be zero during */
       	/* any static utilization update - otherwise, no update will be done. */     
       	if (num_segments <1) num_segments = OMSC_STAT_BACKDATE_INTRVL_NUM;
       	segment_duration = (current_time - backdate_time)/ num_segments;

       	for (intrvl_index = 0; intrvl_index < num_segments; intrvl_index++)
       		{
       		/* Start the utilization interval by marking the processor busy. */
       		op_stat_write_t (resource_data_ptr->util_stat_handle, 100.0, backdate_time);

       		/* Each segment will have its own utilization based on the 	*/
       		/* previous specified utilization.							*/
       		if (op_prg_odb_ltrace_active ("oms_resource"))
       			printf ("Previous specified BGUTIL %g \n", resource_data_ptr->prev_bg_util_spec);
			
       		segment_utilization = oms_bgutil_dist_uniform_utilization (resource_data_ptr->prev_bg_util_spec, 
       			 OMSC_BGUTIL_DIST_FACTOR);

       		/* Each segment should be busy for the segment length 		*/
       		/* multiplied by the utilization of that segment.			*/
       		busy_duration = segment_duration * segment_utilization;

       		/* Mark the processor free after a time proportional to the     */
       		/* utilization value elapsed since the beginning of the current */
       		/* utilization interval. */
       		op_stat_write_t (resource_data_ptr->util_stat_handle, 0.0, backdate_time + busy_duration);

       		/* Move forward to the next utilization interval. */
       		backdate_time += segment_duration;
			
/*     		if ((current_time == backdate_time) ||
       			(current_time - backdate_time < 1.0e-6) ||
       			(backdate_time > current_time))
       			FOUT;
*/			
       		}

       	/* Update the time at which process goes idle.	*/
       	resource_data_ptr->resource_idle_time = backdate_time;

	FOUT;
	}


/** Traces and debugger outputs										**/
OMSC_EXPORT void
Oms_Resource_Job_List_Print (OmsT_Resource_Handle rsrc_hndl)
	{
	int						 num_rsrc_elems = 0;
	int						 index_i;
	OmsT_Resource_Data*		 ith_resource_element_data = OPC_NIL;
	int						 num_jobs = 0;
	int						 index	  = 0;
	OmsT_Resource_Job_Handle ith_job_ptr = OPC_NIL;

	/** Prints out the list of task currently handled by the		**/
	/** resource in ODB friendly manner.							**/
	FIN (oms_resource_job_list_print (OmsT_Resource_Handle rsrc_hndl))

	/* Find the number of processing elements (resource elements) 	*/
	/* available to provide the required services.					*/
	num_rsrc_elems = rsrc_hndl->num_resources;

	for (index_i = 0; index_i < num_rsrc_elems; index_i++)
		{
		/* Get the ith resource element								*/
		ith_resource_element_data = &rsrc_hndl->resource_data_ptr [index_i];
		printf ("%-10s #%d\n\n","Job List for Resource Element", (index_i +1));

		/* Find the number of taks currently in the task list			*/
		num_jobs = op_prg_list_size (ith_resource_element_data->job_lptr);

		if (num_jobs == 0)
			{
			printf (" %-15s\n", "No tasks being processed currently");
			continue;
			}

		/* Loop through the jobs and print them 						*/
		printf ("%-15s %-4s %-8s %-18s  %-22s %-18s\n", "", "#", "Job Id", 
										"Job Start Time", "Remaining Job Size",
										"Last Update Time");

		for (index = 0; index < num_jobs; index++)
			{
			ith_job_ptr = (OmsT_Resource_Job_Handle) op_prg_list_access (ith_resource_element_data->job_lptr, index);

			printf ("%-15s %-6d %-10d %-20g %-20g %-20g\n", "", 
											 index, ith_job_ptr->job_id->job_id_value,
											 ith_job_ptr->job_start_time,
											 ith_job_ptr->rem_job_size,
											 ith_job_ptr->last_update_time);
			}

		/* Continue with the next resource element					*/
		}

	FOUT;
	}

static void
oms_resource_fatal_error (const char msg_str1 [128], const char msg_str2 [128])
	{
	/** Terminates simulation with the error messages **/
	FIN (oms_resource_fatal_error (const char msg_str1 [128], const char msg_str2 [128]))

	/* Call op_sim_end	*/
	op_sim_end ("Error in OMS Resource Support Package", msg_str1, msg_str2, OPC_NIL);
	FOUT;
	}
