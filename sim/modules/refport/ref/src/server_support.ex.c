/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/servers/server_support.ex.c (89477 bytes, 2692 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* server_support.ex.c:            		*/
/* Opnet Model Support package          */
/* Server sub-package          			*/

/****************************************/
/*      Copyright (c) 1987-2008       */
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)       */
/*         7255 Woodmont Avenue    		*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/* Define symbolic constant for export. */
#define SERVERC_EXPORT     DLLEXPORT


/* ---- (SECTION_INC) Include Directives ---- */
#include <stdlib.h>
#include <string.h>
#include <opnet.h>
#include <oms_data_def.h>
#include <oms_pr.h>

#include "oms_resource_defs.h"
#include "server_support.h"
#include "server_log_support.h"

/* ---- (SECTION_LDT) Local Datatypes ---- */

static Cmohandle 	cmo_handle; 	/* Catmem handle used to allocate memory in this file	*/

/* ---- (SECTION_LP) Local Prototypes ---- */

/* Utility functions */
static void						server_support_warn (const char* msg1, const char* msg2, const char* msg3);
static void						server_support_job_submited_after_completion (const char* job_name, int instance);
static void						server_support_job_instance_nil_log (void);
static void						server_support_total_excution_zero_log (const char* job_name);
static void						server_support_undefined_job_tried_tobe_created_log (const char* job_name);
static void						server_support_job_inactive_log (const char* job_name);
static void						server_support_max_instance_count_reached_log (const char* job_name, int max_count);
static void						server_support_job_instance_rejected_log (const char* job_name, int instance_limit);

static char*					server_support_new_string (const char *oldstring);
static void						server_support_process_job_after_job_complete (ServerT_Job_Handle job_instance, 
																			ServerT_Thread_Data* thread_data);
static void 					server_support_add_disk_step (List* nodelist, ServerT_Job_Type_Handle jobtype_hndl, 
													int io_idx, int num_rd, int num_wt, int num_pgrd, int num_pgwt);


/* Pooled memory functions. These allocate memory from a memory pool instead of using alloc/free */
static ServerT_Job_Step*		server_support_new_job_step (void);
static ServerT_Job*				server_support_new_job (void);
static ServerT_Job_Instance*	server_support_new_job_instance (void);
static ServerT_Job_Type*		server_support_new_job_type (void);
static ServerT_Job_Table*		server_support_new_job_table (void);
static ServerT_Job_Ici*			server_support_new_job_ici (void);

/* Instance counter */
static int						server_support_next_instance (void);

/* Server processing steps */
static ServerT_Job_Step*		server_support_create_cpu_node (
										ServerT_Job_Type_Handle job_type_handle, 
										double cpu_time, double delay);
static ServerT_Job_Step*		server_support_create_disk_node (
										ServerT_Job_Type_Handle job_type_handle,
										ServerT_Disk_Operation operation);
static ServerT_Job_Step*		server_support_create_paging_node (
										ServerT_Job_Type_Handle job_type_handle, 
										ServerT_Disk_Operation operation);
static ServerT_Job_Step*		server_support_create_dispatch_node (
										ServerT_Job_Type_Handle job_type_handle, int intrpt_code);
static ServerT_Job_Handle		server_support_create_job (ServerT_Job_Type_Handle job_type_handle);

/* Process discovery helpers */
static OmsT_Pr_Handle			server_support_discover_node_with_id (Objid node_id, const char *name);
static OmsT_Pr_Handle			server_support_discover_node (const char *name);

/* Create a job instance */
static ServerT_Job_Type_Handle	server_support_create_job_type_handle (
										ServerT_Job_Table_Handle job_table_handle, 
										ServerT_Job *job_ptr);

/* Function to create and free storage distribution arrays for dynamic jobs */
static ServerT_Storage_Usage**	server_support_storage_distribution_create (
										List* partn_dist_lptr, int* num_partn);
static void							server_support_storage_distribution_free (
										ServerT_Storage_Usage** partn_dist_pptr, int num_partn);


/* ---- (SECTION_ECP) Externally Callable Procedures ---- */

void			
Server_Support_init (void)
	{
	static Boolean 	initialized = OPC_FALSE;
	
	/** Registers the catmem handle used to allocate memory	**/
	/** by all the functions defined in this file.			**/
	FIN (Server_Support_init ());

	if (initialized == OPC_FALSE)
		{
		/* register the categorized memory handle */
		cmo_handle = prg_cmo_define ("server support dynamic memory");

		initialized = OPC_TRUE;
		}

	FOUT;
	}


SERVERC_EXPORT ServerT_Job_Table_Handle
Server_Get_Job_Table_Handle (Objid node_id)
	{
	OmsT_Pr_Handle					process_handle;
	ServerT_Job_Table_Handle		job_table_handle;
	double							temp_num_job;

	/**	Get the job table information from the dispatcher **/
	FIN (Server_Get_Job_Table_Handle (node_id));

	/* Obtain the discovered process record handle.			*/
	process_handle = server_support_discover_node_with_id (node_id, "dispatch");


	if (process_handle != OPC_NIL)
		{
		job_table_handle = server_support_new_job_table ();

		/* Get the job table */
		oms_pr_attr_get (process_handle, 
			"job description", OMSC_PR_POINTER, &(job_table_handle->job_table) );

		/* Get the number of job types in the job table	*/
		oms_pr_attr_get (process_handle, 
			"number of job types", OMSC_PR_NUMBER, &temp_num_job);
		job_table_handle->job_table_size = (int)temp_num_job;

		/* Get the paging system information */
		oms_pr_attr_get (process_handle, 
			"paging", OMSC_PR_POINTER, &(job_table_handle->paging_systems_pptr) );

		/* Get the process objects */
		oms_pr_attr_get (process_handle, 
			"process handle", OMSC_PR_PROHANDLE, &(job_table_handle->dispatch_object), 
			OPC_NIL);
		
		process_handle = server_support_discover_node ("cpu");
		oms_pr_attr_get (process_handle, 
			"process handle", OMSC_PR_PROHANDLE, &(job_table_handle->cpu_object), 
			OPC_NIL);
		
		process_handle = server_support_discover_node ("disk");
		oms_pr_attr_get (process_handle, 
			"process handle", OMSC_PR_PROHANDLE, &(job_table_handle->disk_object), 
			OPC_NIL);
		}
	else
		{
		job_table_handle = OPC_NIL;
		}

	FRET (job_table_handle);
	}


ServerT_Job_Type_Handle
Server_Lookup_Job (ServerT_Job_Table_Handle job_table_handle, const char *job_name)
	{
	int							job_i;
	int							n_jobs;
	ServerT_Job_Type_Handle job_type_handle;
	ServerT_Job *			job_ptr;

	/**	Get a job handle from the job's name. This is for defined custom applications. **/
	FIN (Server_Lookup_Job (job_table_handle, job_name));

	n_jobs = job_table_handle->job_table_size;
	job_type_handle = OPC_NIL;
	for (job_i = 0; (job_i < n_jobs) && (job_type_handle == OPC_NIL); job_i++)
		{
		job_ptr = job_table_handle->job_table [job_i];
		if (strcmp (job_ptr->job_name, job_name) == 0)
			{
			job_type_handle = server_support_create_job_type_handle (job_table_handle, job_ptr);
			break;
			}
		}

	FRET (job_type_handle);
	}


ServerT_Job_Type_Handle
Server_Lookup_Job_From_Index (ServerT_Job_Table_Handle job_table_handle, int index)
	{
	ServerT_Job_Type_Handle job_type_handle;
	ServerT_Job *			job_ptr;

	/**	Get a job handle from it's index in the job table. This is for defined custom applications. **/
	FIN (Server_Lookup_Job_From_Index (job_table_handle, index));

	job_ptr = job_table_handle->job_table [index]; 

	job_type_handle = server_support_create_job_type_handle (job_table_handle, job_ptr);

	FRET (job_type_handle);
	}


/* Called by Server_Process_Job and Server_Process_Partial_Job	*/
static void
server_support_process_job_after_job_complete (ServerT_Job_Handle job_instance, ServerT_Thread_Data*	thread_data)
	{
	Ici*		iciptr	= OPC_NIL;
	char		debug_str [1024];	
	Boolean		trace_threads = OPC_FALSE;

	/** A job instance that has its 'portion_complete' >= 100, will be queued	**/
	/** if there are other threads of this instance that are currently active	**/
	/** else a job completion event is scheduled immediayely					**/
	FIN (server_support_process_job_after_job_complete (job_instance, thread_data));
	
	/* Set the trace */
	if (op_sim_debug())
		trace_threads = op_prg_odb_ltrace_active ("threads");
	
	
	/* The thread does not need any processind, thread not being 	*/
	/* sent to server dispatch do not create a node list			*/
	job_instance->process_partial_after_job_complete = OPC_TRUE;		

	/* write a simulation log (warning)	*/
	server_support_job_submited_after_completion (job_instance->job_type_handle->job_ptr->job_name, job_instance->instance);
		
	if (op_prg_odb_ltrace_active ("job_dispatch") == OPC_TRUE)
		{
		server_support_warn ("Attempting to process partial job after it's complete", 
			job_instance->job_type_handle->job_ptr->job_name, OPC_NIL);
		}
		
	/* This thread does not need any processing, queue up the request 	*/
	/* if there are other threads active, else send a job completion	*/
	/* interrupt to the submitting process.								*/
	if (job_instance->active_thread_count > 0)
		{
		if (trace_threads)
			{
			sprintf (debug_str, "Queuing Request: for Job %s instance %d thread id %d", 
				job_instance->job_type_handle->job_ptr->job_name, job_instance->instance, thread_data->thread_id);
		
			op_prg_odb_print_major (debug_str, OPC_NIL);
			}
		
		op_prg_list_insert (job_instance->post_completion_threads, thread_data, OPC_LISTPOS_TAIL);
		}
	else
		{
		/* No active threads, send job completion interrupt to submitting process	*/
		if (op_pro_valid (thread_data->submitting_proc))
			{
			if (trace_threads)
				{
				sprintf (debug_str, "Sending Job COmpletion Interrupt: for Job %s instance %d thread id %d", 
					job_instance->job_type_handle->job_ptr->job_name, job_instance->instance, thread_data->thread_id);
		
				op_prg_odb_print_major (debug_str, OPC_NIL);
				}
			
			/* Create an ICI that carries the job data              */
			iciptr = op_ici_create ("oms_job_data");
			op_ici_attr_set (iciptr, "job data", thread_data->job_data);
			op_ici_attr_set (iciptr, "job id", 0);
			
			op_ici_install (iciptr);
			op_intrpt_schedule_process (thread_data->submitting_proc, op_sim_time (), OMSC_JOB_COMPLETE);
			op_ici_install (OPC_NIL);
			}
		
		if (trace_threads)
			{
			sprintf (debug_str, "Freeing Thread: for Job %s instance %d thread id %d", 
				job_instance->job_type_handle->job_ptr->job_name, job_instance->instance, thread_data->thread_id);
		
			op_prg_odb_print_major (debug_str, OPC_NIL);
			}

		/* thread_data was allocated, but not used hence free memory	*/
		op_prg_mem_free (thread_data);
		}
	
	FOUT;
	}


SERVERC_EXPORT void
Server_Process_Job (ServerT_Job_Handle job_instance, Prohandle calling_proc, void* job_data)
	{
	Ici*						iciptr;
	Ici*						dummy_iciptr;
	List*						node_list;
	ServerT_Thread_Data*		thread_data;
	char						thr_id_str [32];
	char						debug_str1[1024];
	char						debug_str2[1024];
	Boolean						trace_threads = OPC_FALSE;

	/**	Excute a job to completion. **/
	FIN (Server_Process_Job (job_instance, calling_proc, job_data));

	/* Set the trace */
	if (op_sim_debug())
		trace_threads = op_prg_odb_ltrace_active ("threads");
	
	if (job_instance == OPC_NIL)
		{
		/* write a sim log      */
		server_support_job_instance_nil_log ();
		
		op_sim_end ("Server_Process_Job was passed a NIL job handle",
					"Possibly job instance was not created before calling this function",
					"Refer to simulation log message",
					"");
		}
	

	/* create a thread	*/
	thread_data = (ServerT_Thread_Data *) prg_cmo_alloc (cmo_handle, sizeof (ServerT_Thread_Data));
	
	thread_data->thread_id = (job_instance->next_thread_id)++;
	thread_data->submitting_proc = calling_proc;
	thread_data->job_data = job_data;
	
	if (trace_threads)
		{
		sprintf (debug_str1, "New Thread Created: for Job %s instance %d thread id %d", 
			job_instance->job_type_handle->job_ptr->job_name, job_instance->instance, thread_data->thread_id);
	
		op_prg_odb_print_major (debug_str1, OPC_NIL);
		}

	if (job_instance->portion_complete >= 100.0)
		{
		server_support_process_job_after_job_complete (job_instance, thread_data);
		}
	else
		{
		/* Execute the entire node list, starting and stopping at the dispatcher */
		node_list = job_instance->node_list;
		job_instance->node_list = OPC_NIL;	/* The null list means there's nothing more to do... */
		job_instance->portion_complete = 100.0;
	
		/* Prepend dispatch step to the step list so that server_dispatch can start processing the job	*/
		op_prg_list_insert (node_list, 
			server_support_create_dispatch_node (job_instance->job_type_handle, ServerC_Dispatch_Run), 
			OPC_LISTPOS_HEAD);

		/* Create an ICI to represent the task */
		iciptr = op_ici_create ("server_job");
		op_ici_attr_set (iciptr, "job_handle", job_instance);
		op_ici_attr_set (iciptr, "job_node_list", node_list);
		op_ici_attr_set (iciptr, "thread_data", thread_data);

		sprintf (thr_id_str, "%d", thread_data->thread_id);
		prg_string_hash_table_item_insert (job_instance->active_threads, thr_id_str, (void *) iciptr, (void **) &dummy_iciptr);

		/* A job instance being processed partially may have been executed to completion	*/
		job_instance->active_thread_count += 1; 

		if (trace_threads)
			{
			sprintf (debug_str1, "Server_Process_Job: for Job %s instance %d thread id %d", 
				job_instance->job_type_handle->job_ptr->job_name, job_instance->instance, thread_data->thread_id);
		
			sprintf (debug_str2, "Active thread count increased to %d", job_instance->active_thread_count);
		
			op_prg_odb_print_major (debug_str1, debug_str2, OPC_NIL);
			}
	
		/* 'start_processing_time' will be set by server_dispatch in the run state	*/
	
		/* Send the ICI to the first node in the list */
		Server_Send_Next_Node_From_Ici (iciptr, 0.0);
		
		} /* end if (job_instance->portion_complete >= 100.0) */

	FOUT;
	}

SERVERC_EXPORT void
Server_Process_Job_With_Threads (ServerT_Job_Handle job_instance, Prohandle calling_proc, void* job_data, int num_threads)
	{
	int i;
	Boolean						trace_threads = OPC_FALSE;

	/**	Excute a job to completion. **/
	FIN (Server_Process_Job_With_Threads (job_instance, calling_proc, job_data, num_threads));

	/* Set the trace */
	if (op_sim_debug())
		trace_threads = op_prg_odb_ltrace_active ("threads");
	
	if (job_instance == OPC_NIL)
		{
		/* write a sim log      */
		server_support_job_instance_nil_log ();
		
		op_sim_end ("Server_Process_Job_With_Threads was passed a NIL job handle",
					"Possibly job instance was not created before calling this function",
					"Refer to simulation log message",
					"");
		}
	
	/* Set flag on the job instance to indicate that completion events should be sent only once */
	job_instance->inform_process_only_after_last_thread_completes = OPC_TRUE;
	
	/* Get the process handle of the server dispatch process */
	
	
	/* Obtain thread information from job description if needed */
	if (num_threads <= 0)
		{
		/* use Thread information from job description */
		
		ServerT_Job* job_desc = job_instance->job_type_handle->job_ptr;
		for (i =0; i < job_desc->job_threads_ptr->num_threads - 1; i++)
			{
			/* Get a thread */
			ServerT_Thread* thread_ptr = job_desc->job_threads_ptr->threads_pptr[i];
			
			/* Process the thread */
			Server_Process_Partial_Job (job_instance, 
				calling_proc, job_data, 
				(double) thread_ptr->weight, 
				(double) job_desc->job_threads_ptr->total_weight);
			}
		}
	else
		{
		/* create threads with equal weights */
		
		for (i =0; i < num_threads - 1; i++)
			{			
			/* Process the thread */
			Server_Process_Partial_Job (job_instance, 
				calling_proc, job_data, 
				1, num_threads);
			}
		}
	
	/* The last thread should always complete the remaining job */
	Server_Process_Job (job_instance, calling_proc, job_data);
		
	
	FOUT;	
	}

SERVERC_EXPORT void
Server_Process_Partial_Job (ServerT_Job_Handle job_instance, Prohandle calling_proc, void* job_data, 
												double execution_units, double total_execution_units)
	{
	Ici*						iciptr;
	Ici*						dummy_iciptr;
	List*						node_list;
	double						portion;
	double						service_time;
	ServerT_Job_Step*			node_entry;
	ServerT_Thread_Data*		thread_data;
	char						thr_id_str [32];
	char						debug_str1[1024];
	char						debug_str2[1024];
	Boolean						trace_threads = OPC_FALSE;

	/**	Just part of the job is executed at this time. **/
	FIN (Server_Process_Partial_Job (job_instance, calling_proc, job_data, execution_units, total_execution_units));
	
	/* Set the trace */
	if (op_sim_debug())
		trace_threads = op_prg_odb_ltrace_active ("threads");
	
	if (job_instance == OPC_NIL)
		{
		/* write a sim log      */
		server_support_job_instance_nil_log ();
		
		op_sim_end ("Server_Process_Partial_Job was passed a NIL job handle",
					"Possibly job instance was not created before calling this function",
					"Refer to simulation log message",
					"");
		}
	
	/* create a thread	*/
	thread_data = (ServerT_Thread_Data *) prg_cmo_alloc (cmo_handle, sizeof (ServerT_Thread_Data));

	thread_data->thread_id = (job_instance->next_thread_id)++;
	thread_data->submitting_proc = calling_proc;
	thread_data->job_data = job_data;
	
	if (trace_threads)
		{
		sprintf (debug_str1, "New Thread Created: for Job %s instance %d thread id %d", 
			job_instance->job_type_handle->job_ptr->job_name, job_instance->instance, thread_data->thread_id);
	
		op_prg_odb_print_major (debug_str1, OPC_NIL);
		}


	if (job_instance->portion_complete >= 100.0)
		{
		server_support_process_job_after_job_complete (job_instance, thread_data);
		}
	else
		{
		if (total_execution_units > 0 && execution_units > 0)
			{			
			/* How much of the job are we to execute? */
			portion = (execution_units / total_execution_units);
			}
		else
			{
			if (total_execution_units <= 0)
				{
				/* total execution units is less than or equal to 0	*/
				/* write a sim log.. the first time this occurs */
				server_support_total_excution_zero_log (job_instance->job_type_handle->job_ptr->job_name);
				}
			
			/* Set portion to zero and continue processing... so that the	*/
			/* submitting process gets the job completion event immediately	*/
			portion = 0.0;
			}
			
		/* Where are we in the job now? */
		if ((job_instance->portion_complete + portion * 100) >= 100.0)
			{
			/* Execute the entire node list, starting and stopping at the dispatcher */
			node_list = job_instance->node_list;
			job_instance->node_list = OPC_NIL;	/* The null list means there's nothing more to do... */
			job_instance->portion_complete = 100.0;
			}
		else
			{
			/* Creat a new list with only those elements which need to be executed */
			service_time = job_instance->cpu_total_requirement * portion;
			node_list = op_prg_list_create ();
			while ((service_time > 0) && (op_prg_list_size (job_instance->node_list) > 0))
				{
				node_entry = (ServerT_Job_Step *) op_prg_list_remove (job_instance->node_list, OPC_LISTPOS_HEAD);
				if (op_pro_id (node_entry->node) == op_pro_id (job_instance->job_type_handle->job_table_handle->cpu_object))
					{
					/* Will this bring us past the end of our requirement? */
					if (service_time < node_entry->cpu_time)
						{
						/* split this node into two smaller pieces */
						op_prg_list_insert (job_instance->node_list,
							server_support_create_cpu_node (job_instance->job_type_handle, node_entry->cpu_time - service_time, node_entry->calibration_time / 2.0),
							OPC_LISTPOS_HEAD);
						node_entry->cpu_time = service_time;
						node_entry->calibration_time /= 2.0;
						}
					service_time -= node_entry->cpu_time;
					op_prg_list_insert (node_list, node_entry, OPC_LISTPOS_TAIL);
					}
				else
					{
					op_prg_list_insert (node_list, node_entry, OPC_LISTPOS_TAIL);
					}
				}
			op_prg_list_insert (node_list, 
				server_support_create_dispatch_node (job_instance->job_type_handle, ServerC_Dispatch_Complete), OPC_LISTPOS_TAIL);
			
			if (op_prg_list_size (job_instance->node_list) == 0)
				{
				op_prg_mem_free (job_instance->node_list);
				job_instance->node_list = OPC_NIL;
				job_instance->portion_complete = 100.0;
				}
			else
				{
				job_instance->portion_complete += (portion * 100); 
				}
			}
	
		/* Prepend dispatch step to the step list so that server_dispatch can start processing the job	*/
		op_prg_list_insert (node_list, 
			server_support_create_dispatch_node (job_instance->job_type_handle, ServerC_Dispatch_Run), 
			OPC_LISTPOS_HEAD);

		/* Create an ICI to represent the task */
		iciptr = op_ici_create ("server_job");
		op_ici_attr_set (iciptr, "job_handle", job_instance);
		op_ici_attr_set (iciptr, "job_node_list", node_list);
		op_ici_attr_set (iciptr, "thread_data", thread_data);

		sprintf (thr_id_str, "%d", thread_data->thread_id);
		prg_string_hash_table_item_insert (job_instance->active_threads, thr_id_str, 
												(void *) iciptr, (void **) &dummy_iciptr);
	
		job_instance->active_thread_count += 1; 

		if (trace_threads)
			{
			sprintf (debug_str1, "Server_Process_Partial_Job: for Job %s instance %d thread id %d", 
				job_instance->job_type_handle->job_ptr->job_name, job_instance->instance, thread_data->thread_id);
		
			sprintf (debug_str2, "Active thread count increased to %d", job_instance->active_thread_count);
		
			op_prg_odb_print_major (debug_str1, debug_str2, OPC_NIL);
			}
	
		/* 'start_processing_time' will be set by server_dispatch in the run state	*/
	
		/* Send the ICI to the first node in the list */
		Server_Send_Next_Node_From_Ici (iciptr, 0.0);
		
		} /* end if (job_instance->portion_complete >= 100.0) */
	
	FOUT;
	}

static ServerT_Storage_Usage**
server_support_storage_distribution_create (List* partn_dist_lptr, int* num_partn)
	{
	int                         partn_i;
	ServerT_Storage_Usage** distribution = OPC_NIL;
	ServerT_Storage_Usage*  storage_usage_ptr;
	double                      total_weight = 0.0;

	/** The partn_dist_lptr contains elements of ServerT_Storage_Usage, for each partition  **/
	/** that the dynamic job can access. Similar to the parse storage distribution function of  **/
	/** server_mgr process model, this function requires 2 passes, first pass identifies the    **/
	/** total weight and the second pass sets the access percentage.                            **/
	FIN (server_support_storage_distribution_create (partn_dist_lptr, num_partn));

	if (partn_dist_lptr == OPC_NIL)
		{
		*num_partn = 0;
		FRET (distribution);
		}

	*num_partn = op_prg_list_size (partn_dist_lptr);
	if (*num_partn > 0)
		{
		distribution = (ServerT_Storage_Usage **) prg_cmo_alloc (cmo_handle, 
											sizeof (ServerT_Storage_Usage *) * *num_partn);
		}

	for (partn_i = 0; partn_i < *num_partn; partn_i++)
		{
		storage_usage_ptr = (ServerT_Storage_Usage *) op_prg_list_access (partn_dist_lptr, partn_i);

		/* allocate memory for each of the usage structs, the caller of the Create_Dynamic_Job may  */
		/* create multiple jobs with the same list. Hence it is the resposibility of the caller     */
		/* free memory for the storage usage structures once they are no longer required.           */
		distribution [partn_i] = (ServerT_Storage_Usage *) prg_cmo_alloc (cmo_handle, 
																sizeof (ServerT_Storage_Usage));
		distribution [partn_i]->storage_name = server_support_new_string (storage_usage_ptr->storage_name);
		distribution [partn_i]->storage_index = -1; /* set in server_disk */
		distribution [partn_i]->ratio = storage_usage_ptr->ratio;
		total_weight += storage_usage_ptr->ratio;
		}

	total_weight /= 100; /* Convert access weights into percentages */
	for (partn_i = 0; partn_i < *num_partn; partn_i++)
		{
		distribution [partn_i]->ratio /= total_weight;
		}

	FRET (distribution);
	}

SERVERC_EXPORT ServerT_Job_Handle
Server_Create_Dynamic_Job (ServerT_Job_Table_Handle job_table_handle, const char *job_name,
									const char *baseline_server, const char *job_class,
									const char *cpu_time, int priority, const char *page_faults,
									const char *n_reads, const char *n_writes,
									const char *read_block_size, const char *write_block_size,
									List* read_str_partn_access_dist, List* write_str_partn_access_dist)
	{
	ServerT_Job_Handle          job_handle;
	ServerT_Job_Type_Handle     job_type_handle;
	ServerT_Job *               job_ptr;

	/** Define a job on the fly. The job can then be executed using the previous routines.      **/
	/** When the job goes to completion, it ceases to exist.                                    **/
	/** If the job name exists, following information is used from the original job definition: **/
	/**     Only_Once, Job Interarrival time, calibration dalay, connection limit & policy,     **/
	/**     interprocess time, CPU partition name, and most importantly the Job type (used for  **/
	/**     statistics reporting)                                                               **/
	FIN (Server_Create_Dynamic_Job (job_table_handle, job_name, baseline_server, job_class, cpu_time, priority, page_faults, n_reads, n_writes, read_block_size, write_block_size, read_str_partn_access_dist, write_str_partn_access_dist));

	job_type_handle = Server_Lookup_Job (job_table_handle, job_name);
	if (job_type_handle == OPC_NIL)
		{
		/* Since we were unable to find a predefined job, we'll create one of our own */
		job_type_handle = server_support_new_job_type ();
		job_type_handle->dynamic_job = OPC_TRUE;
		job_type_handle->job_table_handle = job_table_handle;
		job_ptr = server_support_new_job ();
		job_type_handle->job_ptr = job_ptr;

		job_ptr->job_name = server_support_new_string (job_name);

		/* set the memory requirements to the symbolic constant "Unknown"   */
		job_ptr->memory_size = oms_dist_load_from_string ("constant (0)");
		job_ptr->rss = oms_dist_load_from_string ("constant (-1)");
		job_ptr->memory_persistence = oms_dist_load_from_string ("constant (-1)");

		/* server dependent configuration */
		job_ptr->start_time = op_sim_time ();
		job_ptr->end_time = SERVERC_END_TIME_END_OF_SIM;
		job_ptr->inactive_job = OPC_FALSE;
		job_ptr->once_only = OPC_TRUE;
		job_ptr->interarrival = OPC_NIL;
		job_ptr->num_instances = 1;
		job_ptr->calibration_settings.m_io_delay_scaling_factor = 1.0;
		job_ptr->calibration_settings.m_completion_delay_dist_hdl = oms_dist_load_from_string ("constant (0)");
		job_ptr->connection_limit = 1;
		job_ptr->connection_policy = ServerC_Connection_Reject;
		job_ptr->interprocess = oms_dist_load_from_string ("constant (0)");
		}
	else
		{
		job_type_handle->dynamic_job = OPC_TRUE;

		/* Make a copy of the job pointer to allow multiple dynamic 	*/
		/* job instances with the same job name							*/
		job_ptr = server_support_new_job ();

		/* copy the job attributes set in server_mgr process model  */
		job_ptr->job_name = job_type_handle->job_ptr->job_name;
		job_ptr->memory_size = job_type_handle->job_ptr->memory_size;
		job_ptr->rss = job_type_handle->job_ptr->rss;
		job_ptr->memory_persistence = job_type_handle->job_ptr->memory_persistence;
		job_ptr->num_instances = 1; /* This is a dynamic job		*/

		/* server dependent configuration */
		job_ptr->start_time = job_type_handle->job_ptr->start_time;
		job_ptr->end_time = job_type_handle->job_ptr->end_time;
		job_ptr->inactive_job = job_type_handle->job_ptr->inactive_job;
		job_ptr->once_only = job_type_handle->job_ptr->once_only;
		job_ptr->interarrival = job_type_handle->job_ptr->interarrival;
		job_ptr->calibration_settings = job_type_handle->job_ptr->calibration_settings;
		job_ptr->connection_limit = job_type_handle->job_ptr->connection_limit;
		job_ptr->connection_policy = job_type_handle->job_ptr->connection_policy;
		job_ptr->interprocess = job_type_handle->job_ptr->interprocess;
		job_ptr->cpu_partition_name = job_type_handle->job_ptr->cpu_partition_name;
		job_ptr->cpu_partition_index = job_type_handle->job_ptr->cpu_partition_index;
		job_ptr->index = job_type_handle->job_ptr->index;

		/* we have obtained all the information from the global job ptr, update the job type handle */
		job_type_handle->job_ptr = job_ptr;
		}

	/* server independent configuration information */
	job_ptr->measured_system = server_support_new_string (baseline_server);
	job_ptr->job_class = server_support_new_string (job_class);
	job_ptr->cpu_time = oms_dist_load_from_string (cpu_time);
	job_ptr->page_faults = oms_dist_load_from_string (page_faults);
	job_ptr->disk_reads = oms_dist_load_from_string (n_reads);
	job_ptr->disk_writes = oms_dist_load_from_string (n_writes);
	job_ptr->read_block_size = oms_dist_load_from_string (read_block_size);
	job_ptr->write_block_size = oms_dist_load_from_string (write_block_size);

	/* job configuration information tied to this server    */
	job_ptr->job_priority = priority;
	job_ptr->read_partn_distributions = server_support_storage_distribution_create (
											read_str_partn_access_dist,
											&(job_ptr->num_read_partn_distributions));
	job_ptr->write_partn_distributions = server_support_storage_distribution_create (
											write_str_partn_access_dist,
											&(job_ptr->num_write_partn_distributions));

	job_ptr->scaling_factor = -1;   /* Indicate that the scaling factor hasn't yet been computed    */
	job_ptr->active_count = 0;      /* There are no jobs active ie, each dynamic job instance is    */
									/* treated as an independent job)                               */			
	job_ptr->total_instance_count = 0;	/* And no instances have been created so far.				*/


	/* Initialize the decimal residue of IO sizes   */
	job_ptr->n_reads_decimal_residue = 0.0;
	job_ptr->n_writes_decimal_residue = 0.0;
	job_ptr->n_page_faults_decimal_residue = 0.0;

	job_handle = server_support_create_job (job_type_handle);

	FRET (job_handle);
	}

/** Job creation routines **/

SERVERC_EXPORT ServerT_Job_Handle 
Server_Create_Job (ServerT_Job_Table_Handle job_table_handle, const char *job_name)
	{
	ServerT_Job_Handle			job_handle;
	ServerT_Job_Type_Handle		job_type_handle;

	/** Create a new job instance based on the job's name **/
	FIN (Server_Create_Job (job_table_handle, job_name));

	job_type_handle = Server_Lookup_Job (job_table_handle, job_name);
	if (job_type_handle == OPC_NIL)
		{
		/* Job not found in the job table, write a simulation log message   */
		/* and return OPC_NIL (an invalid job handle)                       */
		server_support_undefined_job_tried_tobe_created_log (job_name);

		job_handle = OPC_NIL;
		}
	else
		{
		job_handle = server_support_create_job (job_type_handle);
		if (job_handle == OPC_NIL)
			{
			/* Free the job type handle allocated above	*/
			op_prg_mem_free (job_type_handle);
			}
		}

	FRET (job_handle);
	}

ServerT_Job_Handle 
Server_Create_Job_From_Index (ServerT_Job_Table_Handle job_table_handle, int job_index)
	{
	ServerT_Job_Handle		job_handle;
	ServerT_Job_Type_Handle	job_type_handle;

	/** Create a new job instance based on it's index into the job table **/
	FIN (Server_Create_Job_From_Index (job_table_handle, job_index));

	job_type_handle = Server_Lookup_Job_From_Index (job_table_handle, job_index);
	if (job_type_handle == OPC_NIL)
		{
		job_handle = OPC_NIL;
		}
	else
		{
		job_handle = server_support_create_job (job_type_handle);
		if (job_handle == OPC_NIL)
			{
			/* Free the job type handle allocated above	*/
			op_prg_mem_free (job_type_handle);
			}
		}

	FRET (job_handle);
	}

SERVERC_EXPORT Boolean
Server_Job_Handle_Valid (ServerT_Job_Handle instance)
	{
	Boolean ret_val = OPC_TRUE;

	/** Returns OPC_FALSE if the job instance is not valid.         **/
	/** For now the check for a job instance's validity is simple   **/
	/** just check if the job instance is OPC_NIL.                  **/
	FIN (Server_Job_Handle_Valid (instance));

	if (instance == OPC_NIL)
		{
		/* job handle not valid */
		ret_val = OPC_FALSE;
		}

	FRET (ret_val);
	}

SERVERC_EXPORT void 
Server_Abort_Job (ServerT_Job_Handle job_handle)
	{
	Ici* 		iciptr;
	//char						debug_str1[1024];
	//char						debug_str2[1024];

	/** An active job instance can be aborted, the server_dispatch on the node on which 	**/
	/** the job instance is running is informed about the same so that the server_dispatch	**/
	/** can cancel sending a OMSC_JOB_COMPLETE event to the process that submitted this job	**/
	/** Also an aborted job is not removed from the system immediately, its completes 		**/
	/** the service at the current job step (cpu or disk), and is then sent to 				**/
	/** server_dispatch	to close the job (update house keeping information).				**/
	FIN (Server_Abort_Job (job_handle))
			
	iciptr = op_ici_create ("server_job");
	op_ici_attr_set (iciptr, "job_handle", job_handle);
	op_ici_install (iciptr);

	/* send a process interrupt to the server_dispatch process on the node running the instance	*/
	op_intrpt_schedule_process (job_handle->job_type_handle->job_table_handle->dispatch_object, 
														op_sim_time (), ServerC_Dispatch_Abort);
	op_ici_install (OPC_NIL);

	FOUT;
	}

static void        
server_support_storage_distribution_free (ServerT_Storage_Usage** partn_dist_pptr, int num_partn)
	{
	int                         partn_i;

	/** Free each ServerT_Storage_Usage member      **/
	FIN (server_support_storage_distribution_free (partn_dist_pptr, num_partn));

	if (partn_dist_pptr == OPC_NIL || num_partn == 0)
		{
		FOUT;
		}

	for (partn_i = 0; partn_i < num_partn; partn_i++)
		{
		/* free memory for each of the usage structs    */
		op_prg_mem_free (partn_dist_pptr [partn_i]->storage_name);
		op_prg_mem_free (partn_dist_pptr [partn_i]);
		}

	/* Free the array of pointers	*/
	op_prg_mem_free (partn_dist_pptr);

	FOUT;
	}

SERVERC_EXPORT void 
Server_Close_Job (ServerT_Job_Handle job_handle)
	{
	ServerT_Job_Type_Handle		job_type_handle;
	ServerT_Job*				job_ptr;
	char							debug_str [512];

	/** Free the resources associated with a job instance **/
	FIN (Server_Close_Job (job_handle));

	/* do not free the job if there are active threads currently being processed in either CPU or Disk	*/
	if (job_handle->active_thread_count > 0)
		{
		if (op_prg_odb_ltrace_active ("job_dispatch") == OPC_TRUE)
			{
			sprintf (debug_str, "Server_Close_Job called for job %s instance %d which has %d active threads",
				job_handle->job_type_handle->job_ptr->job_name, job_handle->instance, job_handle->active_thread_count);
			op_prg_odb_print_major (debug_str, 
				"Memory associated with the job is NOT being freed until all active threads complete", OPC_NIL);
			}
		
		/* set the flag, so that when the last active thread completes, this function is called again	*/
		job_handle->close_after_last_active_thread_completes = OPC_TRUE;
		
		FOUT;
		}
	
	if (job_handle->num_cached_writes_being_processed > 0)
		{
		if (op_prg_odb_ltrace_active ("job_dispatch") == OPC_TRUE)
			{
			sprintf (debug_str, "Server_Close_Job called for job %s instance %d which has %d cached writes being processed",
				job_handle->job_type_handle->job_ptr->job_name, job_handle->instance, 
				job_handle->num_cached_writes_being_processed);
			op_prg_odb_print_major (debug_str, 
				"Memory associated with the job is NOT being freed until all cached writes complete", OPC_NIL);
			}
		
		/* set the flag, so that when the last cached write completes, this function is called again	*/
		job_handle->close_after_last_cached_write_completes = OPC_TRUE;
		
		FOUT;
		}

	if (job_handle->num_replications_being_processed > 0)
		{
		if (op_prg_odb_ltrace_active ("job_dispatch") == OPC_TRUE || op_prg_odb_ltrace_active ("replication") == OPC_TRUE)
			{
			sprintf (debug_str, "Server_Close_Job called for job %s instance %d which has %d replications being processed",
				job_handle->job_type_handle->job_ptr->job_name, job_handle->instance, 
				job_handle->num_replications_being_processed);
			op_prg_odb_print_major (debug_str, 
				"Memory associated with the job is NOT being freed until all replications complete", OPC_NIL);
			}
		
		/* set the flag, so that when the last cached write completes, this function is called again	*/
		job_handle->close_after_last_replication_completes = OPC_TRUE;
		
		FOUT;
		}

	job_type_handle = job_handle->job_type_handle;
	job_ptr = job_type_handle->job_ptr;
	if (job_type_handle->dynamic_job == OPC_FALSE) 
		{
		/* the values pointed by job_ptr have not been copied and will needed again by the  	*/
		/* next job instance hence just free the data associated with the job instance.			*/
		}
	else
		{
		/* we have allocated the following in Server_Create_Dynamic_Job ()  */

		/* Free any distributions */
		oms_dist_destroy (job_ptr->cpu_time);
		oms_dist_destroy (job_ptr->page_faults);
		oms_dist_destroy (job_ptr->disk_reads);
		oms_dist_destroy (job_ptr->disk_writes);
		oms_dist_destroy (job_ptr->read_block_size);
		oms_dist_destroy (job_ptr->write_block_size);

		/* Free any memory used */
		op_prg_mem_free (job_ptr->measured_system);
		op_prg_mem_free (job_ptr->job_class);

		/* Free the storage distribution arrays */
		server_support_storage_distribution_free (job_ptr->read_partn_distributions, job_ptr->num_read_partn_distributions);
		server_support_storage_distribution_free (job_ptr->write_partn_distributions, job_ptr->num_write_partn_distributions);

		/* Free the job     */
		op_prg_mem_free (job_ptr);
		}
	
	/* Free the memory of the job handle */
	Server_Free_Job_Handle (job_handle);
		
	FOUT;
	}

void
Server_Free_Job_Handle (ServerT_Job_Handle job_handle)
	{
	/** Deallocates the data associated with the job handle **/
	FIN (Server_Free_Job_Handle (ServerT_Job_Handle job_handle));
	
	/* Server_Create_Job allocates memory for the job type handler, hence free it here	*/
	op_prg_mem_free (job_handle->job_type_handle);

	/* These are actually done outside the scope of this function! */
	if (job_handle->node_list != OPC_NIL)
		{
		op_prg_list_free (job_handle->node_list);
		op_prg_mem_free (job_handle->node_list);
		job_handle->node_list = OPC_NIL;
		}
	
	/* Deallocate the active threads hash table, the hash contents are Server Job Ici*'s	*/
	if (job_handle->active_threads != OPC_NIL)
		{
		prg_string_hash_table_free_proc (job_handle->active_threads, Server_Free_Server_Job_Ici);
		job_handle->active_threads = OPC_NIL;
		}

	/* free the post completion threads list, and set post_completion_threads to OPC_NIL	*/
	if (job_handle->post_completion_threads != OPC_NIL)
		{
		op_prg_list_free (job_handle->post_completion_threads);
		op_prg_mem_free (job_handle->post_completion_threads);
		job_handle->post_completion_threads = OPC_NIL;
		}
	
	/* Dellocate the thread completion event handles list	*/
	if (job_handle->thread_completion_evhdls != OPC_NIL)
		{
		op_prg_list_free (job_handle->thread_completion_evhdls);
		op_prg_mem_free (job_handle->thread_completion_evhdls);
		job_handle->thread_completion_evhdls = OPC_NIL;
		}
	
	/* server_support_create_job allocates space for each new job instance */
	op_prg_mem_free (job_handle);

	FOUT;
	}

void
Server_Free_Server_Job_Ici (void* hash_table_entry_content)
	{
	Ici*						iciptr 		= (Ici *)hash_table_entry_content;
	ServerT_Thread_Data*		thread_data	= OPC_NIL;
	char						debug_str [512];
	
	/** Deallocates the thread data and node list members of the 	**/
	/** server_job ICI, and destroys the ICI itself					**/
	FIN (Server_Free_Server_Job_Ici (hash_table_entry_content));
	
	/* deallocate thread data	*/
	op_ici_attr_get (iciptr, "thread_data", &thread_data);

	if (op_sim_debug () && op_prg_odb_ltrace_active ("threads") == OPC_TRUE && thread_data != OPC_NIL)
		{
		sprintf (debug_str, "Freeing Thread: %d thread id %d", thread_data->thread_id, 1);
		
		op_prg_odb_print_major (debug_str, OPC_NIL);
		}

	op_prg_mem_free (thread_data);
	
	Server_Destroy_Node_List (iciptr);
	
	/* Deallocate the ICI itself	*/
	op_ici_destroy (iciptr);
	
	/* sananth: debug */
	iciptr = OPC_NIL;
	/* sananth: debug */
	
	FOUT;
	}


void
server_support_print_step_list (Ici* iciptr, ServerT_Job_Instance* job_handle, 
										ServerT_Job_Table* job_table_handle)
	{
	char						debug_str [512];
	List*						job_step_list;
	ServerT_Job_Step*		step_ptr;
	int							step_list_size;
	int							step_i;
	ServerT_Thread_Data*	thread_data;
	
	FIN (server_support_print_step_list (iciptr, job_handle, job_table_handle));
	
	op_ici_attr_get (iciptr, "job_node_list", &job_step_list);
	op_ici_attr_get (iciptr, "thread_data", &thread_data);
	
	/* Go through the node list and print the step relevant information	*/
	step_list_size = op_prg_list_size (job_step_list);
	sprintf (debug_str, "Job %s (instance %d, thread %d) step list size = %d, contains the following nodes", 
									job_handle->job_type_handle->job_ptr->job_name, 
									job_handle->instance, thread_data->thread_id,
									step_list_size);
	op_prg_odb_print_major (debug_str, OPC_NIL);
	
	for (step_i = 0; step_i < step_list_size; step_i++)
		{
		step_ptr = (ServerT_Job_Step *) op_prg_list_access (job_step_list, step_i);
		
		/* If this is a CPU step, print CPU time and calibration delay	*/
		if (op_pro_id (step_ptr->node) == op_pro_id (job_table_handle->cpu_object))
			{
			sprintf (debug_str, "Server CPU step: CPU Time requirement = %f Calibration time = %f", 
														step_ptr->cpu_time, step_ptr->calibration_time);
			op_prg_odb_print_minor (debug_str, OPC_NIL);
			}
			
		/* If this is a disk step, print disk operation	*/
		else if (op_pro_id (step_ptr->node) == op_pro_id (job_table_handle->disk_object))
			{
			switch (step_ptr->operation)
				{
				case ServerC_Disk_Operation_Read:
				op_prg_odb_print_minor ("Server Disk step: Read", OPC_NIL);
				break;
				
				case ServerC_Disk_Operation_Write:
				op_prg_odb_print_minor ("Server Disk step: Write", OPC_NIL);
				break;
					
				case ServerC_Disk_Operation_Page_Read:
				op_prg_odb_print_minor ("Server Disk step: Page Read", OPC_NIL);
				break;
					
				case ServerC_Disk_Operation_Page_Write:
				op_prg_odb_print_minor ("Server Disk step: page Write", OPC_NIL);
				break;
				}
			}
		/* If this is a dispatch step, print the interrupt code	*/
		else if (op_pro_id (step_ptr->node) == op_pro_id (job_table_handle->dispatch_object))
			{
			switch (step_ptr->intrpt_code)
				{
				case ServerC_Dispatch_Run:
				op_prg_odb_print_minor ("Server dispatch step: run", OPC_NIL);
				break;
					
				case ServerC_Dispatch_Complete:
				op_prg_odb_print_minor ("Server dispatch step: job complete", OPC_NIL);
				break;
				}
			}
		} /* end for */
	
	FOUT;
	}
	
	
static void
server_support_send_next_node (Ici* iciptr, Prohandle node, int intrpt_code, double delay)
	{
	/** When a job is finished at a specific processing node, it is **/
	/** moved to the next node in the list.							**/
	FIN (server_support_send_next_node (iciptr, node, intrpt_code, delay));

	op_ici_install (iciptr);
	op_intrpt_schedule_process (node, op_sim_time () + delay, intrpt_code);
	op_ici_install (OPC_NIL);

	FOUT;
	}

void
Server_Send_Next_Node_From_Ici (Ici* iciptr, double delay)
	{
	List*					job_node_list;
	ServerT_Job_Step*	nodeptr;
	ServerT_Job_Handle	job_handle;
	int						step_i;
	int						job_node_list_size;
	char					msg_buf [256];

	/** The next processing node is obtained from the list maintained **/
	/** as an ici attribute											  **/
	FIN (Server_Send_Next_Node_From_Ici (iciptr, delay));

	op_ici_attr_get (iciptr, "job_node_list", &job_node_list );
	op_ici_attr_get (iciptr, "job_handle", &job_handle);
	
	if (job_handle->job_aborted == OPC_TRUE)
		{
		/* remove all but the last job step (the server_dispatch step indicating	*/
		/* job completion).															*/
		job_node_list_size = op_prg_list_size (job_node_list);
		for (step_i = 0; step_i < job_node_list_size - 1; step_i++)
			{
			op_prg_mem_free ((ServerT_Job_Step *) op_prg_list_remove (job_node_list, OPC_LISTPOS_HEAD));
			}
	
		/* Get the last state from the list, and verify that is the job completion step */
		nodeptr = (ServerT_Job_Step *) op_prg_list_access (job_node_list, OPC_LISTPOS_HEAD);

		if (op_pro_id (job_handle->job_type_handle->job_table_handle->dispatch_object) != 
			op_pro_id (nodeptr->node) ||
			nodeptr->intrpt_code != ServerC_Dispatch_Complete)
			{
			/* Last step was not a server_dispatch completion step	*/
			sprintf (msg_buf, "Incorrect node list for job %s instance %d\n", 
								job_handle->job_type_handle->job_ptr->job_name,
								job_handle->instance);
			op_sim_end (msg_buf, OPC_NIL, OPC_NIL, OPC_NIL);
			}
		}
	else
		{
		/* Get the next state from the list */
		nodeptr = (ServerT_Job_Step *) op_prg_list_access (job_node_list, OPC_LISTPOS_HEAD);
		}

	/* Schedule the next processing state */
	server_support_send_next_node (iciptr, nodeptr->node, nodeptr->intrpt_code, delay);

	FOUT;
	}

ServerT_Job_Step*
Server_Remove_Node_From_Ici (Ici* iciptr)
	{
	List*					job_node_list;
	ServerT_Job_Step*	nodeptr;

	/** This node is removed from the node list associated with the ici	**/
	FIN (Server_Remove_Node_From_Ici (iciptr));

	op_ici_attr_get (iciptr, "job_node_list", &job_node_list);

	/* Remove the node from the list */
	nodeptr = (ServerT_Job_Step *) op_prg_list_remove (job_node_list, OPC_LISTPOS_HEAD);

	/* Reinstall the list with the one element removed */
	op_ici_attr_set (iciptr, "job_node_list", job_node_list);

	FRET (nodeptr);
	}

void
Server_Destroy_Node_List (Ici* iciptr)
	{
	List*				job_node_list;

	/** When we're done with the node list, it must be destroyed	**/
	FIN (Server_Destroy_Node_List (iciptr));

	op_ici_attr_get (iciptr, "job_node_list", &job_node_list );

	/* Ensure the list is empty, and destroy it! */
	if (job_node_list != OPC_NIL)
		{
		op_prg_list_free (job_node_list);
		op_prg_mem_free (job_node_list);
		}

	FOUT;
	}

ServerT_Job_Ici*
Server_Get_Step_Info (Ici* iciptr)
	{
	ServerT_Job_Step*	nodeptr;
	ServerT_Job_Ici*	jobptr;

	/** Information about the current processing step is obtained from the ici **/
	FIN (Server_Get_Step_Info (iciptr));

	/* Allocated a new ServerT_Job_Ici structure for this job step	*/
	jobptr = server_support_new_job_ici ();
	
	/* Initialize the members of the structure	*/
	jobptr->iciptr = iciptr;

	/* Determine the type of job */
	op_ici_attr_get (iciptr, "job_handle", &(jobptr->job_handle) );
	jobptr->job_desc = jobptr->job_handle->job_type_handle->job_ptr;

	/* Mark the arrival time for stats */
	jobptr->arrival_time = op_sim_time ();

	/* Get specific job step information */
	nodeptr = Server_Remove_Node_From_Ici (iciptr);
	jobptr->cpu_time = nodeptr->cpu_time;
	jobptr->calibration_time = nodeptr->calibration_time;
	
	jobptr->operation = nodeptr->operation;
	jobptr->cached_write_op = OPC_FALSE;
	
	/* When replication, if requested, is complete only when write to primary 	*/
	/* and replication of the data to the remote partitions is complete.		*/
	jobptr->write_to_primary_completed = OPC_FALSE;

	/* Initialize the replication counts to -1, marking that replication has not been started	*/
	jobptr->num_rep_wr_no_wait 	= -1;
	jobptr->num_rep_wr_wait 	= -1;
	jobptr->num_wr_rep_no_wait 	= -1;
	jobptr->num_wr_rep_wait 	= -1;
	jobptr->num_sim_no_wait 	= -1;
	jobptr->num_sim_wait 		= -1;
	
	/* Initialize this flag, this flag will be set to OPC_TRUE, when the 	*/
	/* all the reps that have request awaiting for completion complete and 	*/
	/* the requested processing is done.									*/
	jobptr->wait_reps_completion_handled = OPC_FALSE;
	
	op_prg_mem_free (nodeptr);

	FRET (jobptr);
	}

/* ---- (SECTION_ICP) Internally Callable Procedures ---- */

static void
server_support_warn (const char* msg1, const char* msg2, const char* msg3)
	{
	/** Print a warning message and resume. **/
	FIN (server_support_warn (msg1, msg2, msg3));
	
	op_prg_odb_print_major ("Warning from server_support:", msg1, msg2, msg3, OPC_NIL);
    
	FOUT;
	}

static void
server_support_undefined_job_tried_tobe_created_log (const char* job_name)
	{
	Log_Handle      server_job_undefined_loghandle;

	FIN (server_support_undefined_job_tried_tobe_created_log (job_name));

	server_job_undefined_loghandle = op_prg_log_handle_create (OpC_Log_Category_Lowlevel, "Server",
																						"Error", 1);
	op_prg_log_entry_write (
		server_job_undefined_loghandle,
		"ERROR(S):\n"
		" Unable to create a job instance of type \"%s\"\n"
		"\n"
		"POSSIBLE CAUSE(S):\n"
		" 1. Job name \"%s\" not defined in the \"Job Definitions\" table of this node.\n"
		"\n"
		"SUGGESTIONS:\n"
		" 1. Add an entry of job \"%s\" to this server node's \"Job Definitions\" table.\n"
		"\n",
		job_name, job_name,job_name);

	FOUT;
	}

static void						
server_support_max_instance_count_reached_log (const char* job_name, int max_count)
	{
	static Log_Handle      	server_job_instance_rejected_loghandle;
	int						log_handle_created = OPC_FALSE;
	static Boolean			log_written = OPC_FALSE;

	FIN (server_support_max_instance_count_reached_log (job_name, max_count));

	if (!log_handle_created)
		{
		server_job_instance_rejected_loghandle = op_prg_log_handle_create (OpC_Log_Category_Lowlevel, 
																				"Server", "Max Instance Count", 1);
		log_handle_created = OPC_TRUE;
		}

	if (log_written == OPC_FALSE)
		{
		op_prg_log_entry_write (
			server_job_instance_rejected_loghandle,
			"WARNING(S):\n"
			" Unable to create a job instance of type \"%s\", number of instances created\n"
			" exceeds the total number of instances configured\n"
			"\n"
			"POSSIBLE CAUSE(S):\n"
			" 1. Job \"%s\" has been configured with number of transactions of %d\n"
			"\n"
			"SUGGESTIONS:\n"
			" 1. Increase the number of transactions, so that more instances can be created\n"
			"\n"
			"This message will not be repeated.\n"
			"\n",
			job_name, job_name, max_count);

		/* Don't write any more messages	*/
		log_written = OPC_TRUE;
		}

	FOUT;
	}

static void						
server_support_job_inactive_log (const char* job_name)
	{
	static Log_Handle      	server_job_instance_rejected_loghandle;
	int						log_handle_created = OPC_FALSE;
	static Boolean			log_written = OPC_FALSE;

	FIN (server_support_job_inactive_log (job_name));

	if (!log_handle_created)
		{
		server_job_instance_rejected_loghandle = op_prg_log_handle_create (OpC_Log_Category_Lowlevel, 
																				"Server", "Inactive Job", 1);
		log_handle_created = OPC_TRUE;
		}

	if (log_written == OPC_FALSE)
		{
		op_prg_log_entry_write (
			server_job_instance_rejected_loghandle,
			"WARNING(S):\n"
			" Unable to create a job instance of type \"%s\"\n"
			"\n"
			"POSSIBLE CAUSE(S):\n"
			" 1. Job \"%s\" has been configured as an inactive job on this server\n"
			"\n"
			"SUGGESTIONS:\n"
			" 1. If you want job instances (either standalone or triggered by\n"
			"    applications), change the Transaction Trigger Mechanism attribute\n"
			"    accordingly.\n"
			"\n"
			"This message will not be repeated.\n"
			"\n",
			job_name, job_name);
		
		/* Don't write any more messages	*/
		log_written = OPC_TRUE;
		}

	FOUT;
	}

static void
server_support_job_instance_rejected_log (const char* job_name, int instance_limit)
	{
	static Log_Handle      	server_job_instance_rejected_loghandle;
	int						log_handle_created = OPC_FALSE;
	static Boolean			log_written = OPC_FALSE;

	FIN (server_support_job_instance_rejected_log (job_name, instance_limit));

	if (!log_handle_created)
		{
		server_job_instance_rejected_loghandle = op_prg_log_handle_create (OpC_Log_Category_Lowlevel, 
																				"Server", "Active Instance Count", 1);
		log_handle_created = OPC_TRUE;
		}

	if (log_written == OPC_FALSE)
		{
		op_prg_log_entry_write (
			server_job_instance_rejected_loghandle,
			"WARNING(S):\n"
			" Unable to create a job instance of type \"%s\", instance limit reached\n"
			"\n"
			"POSSIBLE CAUSE(S):\n"
			" 1. Job \"%s\" has been configured with a instance limit of %d\n"
			"    and its instance limit policy is set to \"Reject\"\n"
			"\n"
			"SUGGESTIONS:\n"
			" 1. Increase the instance limit, so that there can be more simultaneous instances\n"
			" 2. Set the instance policy to \"Queue Requests\".\n"
			"\n"
			"This message will not be repeated.\n"
			"\n",
			job_name, job_name, instance_limit);
		
		/* Don't write any more messages	*/
		log_written = OPC_TRUE;
		}

	FOUT;
	}


static void
server_support_job_submited_after_completion (const char* job_name, int instance)
	{
	Log_Handle		server_job_complete_loghandle;
	
	FIN (server_support_job_submited_after_completion (job_name, instance));
	
	server_job_complete_loghandle = op_prg_log_handle_create (OpC_Log_Category_Lowlevel, "Server",
																			"Warning", 1);
	
	op_prg_log_entry_write (
		server_job_complete_loghandle,
		"WARNING(S):\n"
		" Server_Process_Partial_Job or Server_Process_Job was called for a\n"
		" job %s instance %d after it was completely executed\n"
		"\n"
		" This request is being ignored. If no other threads of this instance are\n"
		" currently active a job completion event for the submitting process will be\n"
		" scheduled immediately, else once all active threads complete\n"	
		"\n",
		job_name, instance);
			
	FOUT;
	}

static void							
server_support_job_instance_nil_log (void)
	{
	Log_Handle		server_job_handle_nil_loghandle;
	
	FIN (server_support_job_instance_nil_log ());
	
	server_job_handle_nil_loghandle = op_prg_log_handle_create (OpC_Log_Category_Lowlevel, "Server",
																			"Invalid_Event", 1);
	
	op_prg_log_entry_write (
		server_job_handle_nil_loghandle,
		"ERROR(S):\n"
		" Server_Process_Partial_Job or Server_Process_Job was passed a NIL job handle.\n"
		"\n"
		"POSSIBLE CAUSE(S):\n"
		" 1. Job instance was not created before calling this function.\n"			
		"\n"
		"SUGGESTIONS:\n"
		" Please make sure a job is created using \"Server_Create_Job\" or\n"
		" \"Server_Create_Dynamic_Job\".\n"	
		"\n");
			
			
	FOUT;
	}

static void							
server_support_total_excution_zero_log (const char* job_name)
	{
	Log_Handle		server_total_excution_zero_loghandle;
	static Boolean	write_log = OPC_TRUE;
	
	FIN (server_support_total_excution_zero_log (job_name));
	
	if (write_log == OPC_TRUE)
		{
		server_total_excution_zero_loghandle = op_prg_log_handle_create (OpC_Log_Category_Lowlevel, "Server", 
																					"Execution_Time_Zero", 1);
		op_prg_log_entry_write (
			server_total_excution_zero_loghandle,
			"ERROR(S):\n"
			" Server_Process_Partial_Job was passed a total execution time\n"
			" of zero for job instance of type \"%s\".\n"
			"\n"
			"POSSIBLE CAUSE(S):\n"
			" 1. With ACE, it could mean that the total delay at a tier is not\n"
			"    being computed correctly\n"
			"\n"
			"SUGGESTIONS:\n"
			" Do not associate any advanced server job with\n"
			" the ACE tier assigned to this node. This problem\n"
			" may or may not appear with other tiers.\n"
			"\n"
			" Set the \"Advanced Server Model Integration\" attribute\n"
			" under \"Application: ACE Tier Configuration\" attribute\n"
			" to \"Not Used\".\n"
			"\n"
			" Set the \"Server: Modeling Method\" attribute to\n"
            " \"Simple CPU\"\n"
            "\n",
            job_name);

            write_log = OPC_FALSE;	
		}
	
	FOUT;
	}

static char *
server_support_new_string (const char *oldstring)
	{
	char	*newstring;

	/** Creates a copy of an existing string **/
	FIN (server_support_new_string (oldstring));

	newstring = (char *) prg_cmo_alloc (cmo_handle, strlen (oldstring) + 1);
	strcpy (newstring, oldstring);

	FRET (newstring);
	}

/** Memory pooling routines. **/

static ServerT_Job_Step *
server_support_new_job_step (void)
	{
	ServerT_Job_Step *new_step;

	static Pmohandle job_step_pool = OPC_PMO_INVALID;

	/** Create a new ServerT_Job_Step object **/
	/** To facilitate memory tracking, and to improve performance, dynamic structures   **/
	/** are allocated from a memory pools.												**/
	/** Each pool maintains a static pool handle which is initially set as invalid. The	**/
	/** first time the function is called, the pool is created and available for		**/
	/** subsequent function calls.														**/
	FIN (server_support_new_job_step ());

	if (job_step_pool == OPC_PMO_INVALID)
		{
		job_step_pool = op_prg_pmo_define ("ServerT_Job_Step", sizeof (ServerT_Job_Step), 100);
		}

	if (job_step_pool == OPC_PMO_INVALID)
		{
		new_step = OPC_NIL;
		}
	else
		{
		new_step = (ServerT_Job_Step *) op_prg_pmo_alloc (job_step_pool);
		}

	FRET (new_step);
	}

static ServerT_Job *
server_support_new_job (void)
	{
	ServerT_Job *new_job;

	static Pmohandle job_pool = OPC_PMO_INVALID;

	/** Create a new ServerT_Job object **/
	/** To facilitate memory tracking, and to improve performance, dynamic structures   **/
	/** are allocated from a memory pools.												**/
	/** Each pool maintains a static pool handle which is initially set as invalid. The	**/
	/** first time the function is called, the pool is created and available for		**/
	/** subsequent function calls.														**/
	FIN (server_support_new_job ());

	if (job_pool == OPC_PMO_INVALID)
		{
		job_pool = op_prg_pmo_define ("ServerT_Job", sizeof (ServerT_Job), 100);
		}

	if (job_pool == OPC_PMO_INVALID)
		{
		new_job = OPC_NIL;
		}
	else
		{
		new_job = (ServerT_Job *) op_prg_pmo_alloc (job_pool);
		}

	FRET (new_job);
	}

static ServerT_Job_Instance *
server_support_new_job_instance (void)
	{
	ServerT_Job_Instance*	new_job;

	static Pmohandle 			job_pool = OPC_PMO_INVALID;

	/** Create a new ServerT_Job_Instance object **/
	/** To facilitate memory tracking, and to improve performance, dynamic structures   **/
	/** are allocated from a memory pools.												**/
	/** Each pool maintains a static pool handle which is initially set as invalid. The	**/
	/** first time the function is called, the pool is created and available for		**/
	/** subsequent function calls.														**/
	FIN (server_support_new_job_instance ());

	if (job_pool == OPC_PMO_INVALID)
		{
		job_pool = op_prg_pmo_define ("ServerT_Job_Instance", sizeof (ServerT_Job_Instance), 100);
		}

	if (job_pool == OPC_PMO_INVALID)
		{
		new_job = OPC_NIL;
		}
	else
		{
		new_job = (ServerT_Job_Instance *) op_prg_pmo_alloc (job_pool);
		}

	FRET (new_job);
	}

static ServerT_Job_Type *
server_support_new_job_type (void)
	{
	ServerT_Job_Type*	new_job;

	static Pmohandle 		job_pool = OPC_PMO_INVALID;

	/** Create a new ServerT_Job_Type object */
	/** To facilitate memory tracking, and to improve performance, dynamic structures   **/
	/** are allocated from a memory pools.												**/
	/** Each pool maintains a static pool handle which is initially set as invalid. The	**/
	/** first time the function is called, the pool is created and available for		**/
	/** subsequent function calls.														**/
	FIN (server_support_new_job_type ());

	if (job_pool == OPC_PMO_INVALID)
		{
		job_pool = op_prg_pmo_define ("ServerT_Job_Type", sizeof (ServerT_Job_Type), 100);
		}

	if (job_pool == OPC_PMO_INVALID)
		{
		new_job = OPC_NIL;
		}
	else
		{
		new_job = (ServerT_Job_Type *) op_prg_pmo_alloc (job_pool);
		}

	FRET (new_job);
	}

static ServerT_Job_Table *
server_support_new_job_table (void)
	{
	ServerT_Job_Table*	new_job;
	
	static Pmohandle 		job_pool = OPC_PMO_INVALID;

	/** Create a new ServerT_Job_Table object **/
	/** To facilitate memory tracking, and to improve performance, dynamic structures   **/
	/** are allocated from a memory pools.												**/
	/** Each pool maintains a static pool handle which is initially set as invalid. The	**/
	/** first time the function is called, the pool is created and available for		**/
	/** subsequent function calls.														**/
	FIN (server_support_new_job_table ());

	if (job_pool == OPC_PMO_INVALID)
		{
		job_pool = op_prg_pmo_define ("ServerT_Job_Table", sizeof (ServerT_Job_Table), 100);
		}

	if (job_pool == OPC_PMO_INVALID)
		{
		new_job = OPC_NIL;
		}
	else
		{
		new_job = (ServerT_Job_Table *) op_prg_pmo_alloc (job_pool);
		}

	FRET (new_job);
	}


static ServerT_Job_Ici*
server_support_new_job_ici (void)
	{
	ServerT_Job_Ici*	new_job;

	static Pmohandle 		job_pool = OPC_PMO_INVALID;

	/** Create a new ServerT_Job_Ici object **/
	/** To facilitate memory tracking, and to improve performance, dynamic structures   **/
	/** are allocated from a memory pools.												**/
	/** Each pool maintains a static pool handle which is initially set as invalid. The	**/
	/** first time the function is called, the pool is created and available for		**/
	/** subsequent function calls.														**/
	FIN (server_support_new_job_ici ());

	if (job_pool == OPC_PMO_INVALID)
		{
		job_pool = op_prg_pmo_define ("ServerT_Job_Ici", sizeof (ServerT_Job_Ici), 100);
		}

	if (job_pool == OPC_PMO_INVALID)
		{
		new_job = OPC_NIL;
		}
	else
		{
		new_job = (ServerT_Job_Ici *) op_prg_pmo_alloc (job_pool);
		}

	FRET (new_job);
	}

static int
server_support_next_instance (void)
	{
	static int	handle_counter = 0;

	/** In order to provide each job instance with a unique identifier, a rotating		**/
	/** counter is maintained as a static variable. Each time a new instance is created	**/
	/** the counter is incremented and the new value returned.							**/
	FIN (server_support_next_instance ());

	handle_counter = handle_counter + 1;

	FRET (handle_counter);
	}



static ServerT_Job_Step*
server_support_create_cpu_node (ServerT_Job_Type_Handle job_type_handle, double cpu_time, double delay)
	{
	ServerT_Job_Step*		job_node;

	/** Create a job processing node which represents a stop at the CPU	**/
	/**		This will include information on the amount of processing	**/
	/**		required by this job step.									**/
	FIN (server_support_create_cpu_node (job_type_handle, cpu_time, delay));
	
	job_node = server_support_new_job_step ();
	job_node->node = job_type_handle->job_table_handle->cpu_object;
	job_node->cpu_time = cpu_time;
	job_node->calibration_time = delay;
	job_node->intrpt_code = 0;

	FRET (job_node);
	}


static ServerT_Job_Step*
server_support_create_disk_node (ServerT_Job_Type_Handle job_type_handle,
							 ServerT_Disk_Operation operation)
	{
	ServerT_Job_Step*		job_node;

	/** Create a job processing node which represents a stop at the disk**/
	/**		This will include information on the type of disk operation	**/
	/**		required by this job step.									**/
	FIN (server_support_create_disk_node (job_type_handle, operation));
	
	job_node = server_support_new_job_step ();
	job_node->node = job_type_handle->job_table_handle->disk_object;
	job_node->operation = operation;
	job_node->intrpt_code = ServerC_Disk_New_IO_Request;
	
	FRET (job_node);
	}


static ServerT_Job_Step*
server_support_create_paging_node (ServerT_Job_Type_Handle job_type_handle, 
							   ServerT_Disk_Operation operation)
	{
	ServerT_Job_Step*		job_node;

	/** Create a job processing node which represents a stop at the disk**/
	/**		This will include information on the type of disk operation	**/
	/**		required by this job step.									**/
	FIN (server_support_create_disk_node (job_type_handle, operation));
	
	job_node = server_support_new_job_step ();
	job_node->node = job_type_handle->job_table_handle->disk_object;
	job_node->operation = operation;
	job_node->intrpt_code = ServerC_Disk_New_IO_Request;
	
	FRET (job_node);
	}


static ServerT_Job_Step*
server_support_create_dispatch_node (ServerT_Job_Type_Handle job_type_handle, int intrpt_code)
	{
	ServerT_Job_Step*		job_node;

	/** Create a job processing node which represents a return to the	**/
	/**		dispatcher for completion and statistics collection.		    **/
	FIN (server_support_create_dispatch_node (job_type_handle, intrpt_code));
	
	job_node = server_support_new_job_step ();
	job_node->node = job_type_handle->job_table_handle->dispatch_object;
	job_node->intrpt_code = intrpt_code;
	
	FRET (job_node);
	}


static ServerT_Job_Handle
server_support_create_job (ServerT_Job_Type_Handle job_type_handle)
	{
	double						cpu_time;
	
	double						total_job_cpu;	/* The total amount of time required by the CPU */
	double						calibration_time;
	int							total_ios;		/* The total number of I/O operations			*/
	ServerT_Job*			job_desc;
	double*						occurence_time;
	int							n_reads;
	double						n_reads_with_decimals;
	int							n_writes;
	double						n_writes_with_decimals;
	int							n_page_faults;
	double						n_page_faults_with_decimals;
	int							n_hard_faults;
	int							n_page_reads;
	int							n_page_writes;
	int							page_i;
	int							io_i;
	double						step_time;
	double						step_end;
	int							io_index;
	
	ServerT_Job_Handle		job_handle;
	int							job_cpu_partn;
	ServerT_Paging_System*	paging_system_ptr;

	/*  Jobs are based on a statistical analysis of the server in question. */
	/*  What's known about a job is:                                        */
	/*                                                                      */
	/*      1. The average amount of CPU used by a job                      */
	/*      2. The average number of I/O's performed by a job, for both     */
	/*         reads and writes                                             */
	/*      3. The distribution of these I/O's across the various disks     */
	/*      4. The average size of these I/O's                              */
	/*      5. Page fault information, which when combined with the paging  */
	/*         tasks info, provides overhead CPU and I/O information.       */
	/*                                                                      */
	/*  From this information a job is generated.                           */
	/*                                                                      */
	/*  At the dispatcher, we need to determine what the total CPU usage    */
	/*  for this instance might be. The number and type of I/O's are also   */
	/*  determined here, and they are uniformly distributed over the CPU    */
	/*  time. Finally, paging information, including CPU and I/O require-   */
	/*  ments are added in to complete the job.                             */
	/*                                                                      */
	/*  Where possible, information that's unique to a processing node is   */
	/*  deffered until the job reaches that node. For example, time slicing */
	/*  is implemented by the CPU node, and not factored in here. Similarly */
	/*  it is unecassary for the dispatcher to know what the size of a disk */
	/*  transfer is, or even to which disk. All we're concerned about at    */
	/*  this point are items which affect sequencing.                       */
	/*                                                                      */
	/*  A job is represented as an ICI, called server_job. It contains the  */
	/*  following info:                                                     */
	/*                                                                      */
	/*      1. int job_type             - index into the job description    */
	/*                                    table                             */
	/*      2. List job_node_list       - a list of the nodes a job must    */
	/*                                    visit in order to complete.       */
	/*                                                                      */
	/*  The job node list is a list of structures representing stages in a  */
	/*  jobs processing. It includes an Objid of the node which is to do    */
	/*  the actual processing. This alleviates each node from doing any     */
	/*  topology searches to find the next node in the processing chain.    */
	/*  It will also contain a minimal amount of information about the      */
	/*  node reflecting the information which the dispatcher was required   */
	/*  to know for job creation. For example, for a CPU node it would      */
	/*  include the amount of CPU time required for this portion of the     */
	/*  job.                                                                */
	/*                                                                      */
	/*  As a job passes from one node to the next, the sending node removes */
	/*  itself from the list. The result is a list which accurately         */
	/*  reflects the tasks which remain uncompleted.                        */
	/*                                                                      */
	/*  As new capabilities are added, the number of possible nodes will    */
	/*  grow. This can include new nodes such as network I/O nodes.         */
	/*                                                                      */
	/*  The final step along the job processing chain is a return to the    */
	/*  dispatcher, which then records the job's final statistics and       */
	/*  destroys the ICI.                                                   */
	FIN (server_support_create_job (job_type_handle));
	
	job_desc = job_type_handle->job_ptr;
	
	if (job_desc->inactive_job)
		{
		/* Job has been configured as inactive, cannot create instance		*/
		server_support_job_inactive_log (job_desc->job_name);

		job_handle = OPC_NIL;
		}
	else if ((job_desc->num_instances != SERVERC_INSTANCES_UNLIMITED) && 
		     (job_desc->total_instance_count >= job_desc->num_instances))
		{
		/* The total number of job instances created has equalled the max	*/
		/* number of instances to be created, cannot create instance		*/
		server_support_max_instance_count_reached_log (job_desc->job_name, job_desc->num_instances);

		job_handle = OPC_NIL;
		}
	else if ((job_desc->connection_limit > 0) &&
		(job_desc->active_count == job_desc->connection_limit) &&
		(job_desc->connection_policy == ServerC_Connection_Reject))
		{
		/* The number of instances of job has already reached the allowed connection    */
		/* limit and the instance policy is set to "Reject"                             */
		server_support_job_instance_rejected_log (job_desc->job_name, job_desc->connection_limit);

		job_handle = OPC_NIL;
		}
	else
		{
		/* Create the handle */
		job_handle = server_support_new_job_instance ();
		}
	
	if (job_handle == OPC_NIL)
		{
		/* If the job instance was rejected for any reason, update the reject stat	*/
		Oms_Dim_Stat_Write (job_desc->stat_instances_rejected_at_startup_by_job, 1.0);
		Oms_Dim_Stat_Write (job_desc->stat_instances_rejected_at_startup_by_job, 0.0);
		op_stat_write (job_desc->stat_instances_rejected_at_startup, 1.0);
		op_stat_write (job_desc->stat_instances_rejected_at_startup, 0.0);
		}
	else
		{
		job_handle->instance = server_support_next_instance ();
		job_handle->first_run = OPC_TRUE;
		job_handle->portion_complete = 0.0;
		job_handle->job_type_handle = job_type_handle;
		job_handle->creation_time = op_sim_time ();
		job_handle->job_aborted = OPC_FALSE;
		
		job_handle->next_thread_id = 0;
		job_handle->active_thread_count = 0;
		job_handle->active_threads = prg_string_hash_table_create (64, 32);
		job_handle->thread_completion_evhdls = op_prg_list_create ();

		job_handle->write_completion_stats = OPC_TRUE;		
		job_handle->job_instance_queued = OPC_FALSE;
		job_handle->close_after_last_active_thread_completes = OPC_FALSE;
		
		job_handle->process_partial_after_job_complete = OPC_FALSE;
		job_handle->post_completion_threads = op_prg_list_create ();
		
		job_handle->num_cached_writes_being_processed = 0;
		job_handle->close_after_last_cached_write_completes = OPC_FALSE;
		job_handle->write_storage_completion_stats = OPC_FALSE;
		
		job_handle->num_replications_being_processed = 0;
		job_handle->close_after_last_replication_completes = OPC_FALSE;
		
		/* initialize flag to keep track of when signal is to be sent */
		job_handle->inform_process_only_after_last_thread_completes = OPC_FALSE;

		/* Create the task list */
		job_handle->node_list = op_prg_list_create ();
	
		/* Get the job CPU information */
		total_job_cpu = oms_dist_nonnegative_outcome (job_desc->cpu_time);

		/* How much calibration time do we need? */
		calibration_time = oms_dist_outcome (job_desc->calibration_settings.m_completion_delay_dist_hdl);
		if (calibration_time < 0)
			calibration_time = 0;

		/* Get the disk i/o information */
		/* n_reads = (oms_dist_outcome (job_desc->disk_reads) + 0.5); */
		n_reads_with_decimals = oms_dist_outcome (job_desc->disk_reads);

		/* add the decimal residue to the new drawn IO size, the idea being: instead	*/
		/* of rounding the IO count add the non-integral part of all the IOs so far.	*/
		/* so that if Average Reads is configured as "constant (0.1)" every tenth job	*/
		/* instance has a IO.															*/
		n_reads_with_decimals += job_desc->n_reads_decimal_residue;

		if (n_reads_with_decimals > 0)
			{
			/* Use the integral part and store the non-integral part for future	*/
			n_reads = (int) n_reads_with_decimals;
			job_desc->n_reads_decimal_residue = n_reads_with_decimals - n_reads;
			}
		else
			{
			n_reads = 0;
			job_desc->n_reads_decimal_residue = 0;
			}

		/* n_writes = (oms_dist_outcome (job_desc->disk_writes) + 0.5); */
		n_writes_with_decimals = oms_dist_outcome (job_desc->disk_writes);

		/* add the decimal residue to the new drawn IO count	*/
		n_writes_with_decimals += job_desc->n_writes_decimal_residue;

		if (n_writes_with_decimals > 0)
			{
			/* Use the integral part and store the non-integral part for future	*/
			n_writes = (int) n_writes_with_decimals;
			job_desc->n_writes_decimal_residue = n_writes_with_decimals - n_writes;
			}
		else
			{
			n_writes = 0;
			job_desc->n_writes_decimal_residue = 0;
			}
	
		/* Generate the paging information */
		/* n_page_faults = (oms_dist_outcome (job_desc->page_faults) + 0.5); */
		n_page_faults_with_decimals = oms_dist_outcome (job_desc->page_faults);

		/* add the decimal residue to the new drawn IO count	*/
		n_page_faults_with_decimals += job_desc->n_page_faults_decimal_residue;

		if (n_page_faults_with_decimals > 0)
			{
			/* Use the integral part and store the non-integral part for future	*/
			n_page_faults = (int) n_page_faults_with_decimals;
			job_desc->n_page_faults_decimal_residue = n_page_faults_with_decimals - n_page_faults;
			}
		else
			{
			n_page_faults = 0;
			job_desc->n_page_faults_decimal_residue = 0;
			}

		job_cpu_partn = job_desc->cpu_partition_index;
		paging_system_ptr = job_type_handle->job_table_handle->paging_systems_pptr [job_cpu_partn];

		n_hard_faults = 0;
		for (page_i = 0; page_i < n_page_faults; page_i++)
			{
			/* Check each page fault to see if it's a hard fault */
			if (op_dist_uniform (100.0) < paging_system_ptr->hard_faults)
				n_hard_faults++;
			}
		n_page_reads = (n_hard_faults * oms_dist_outcome (paging_system_ptr->storage_reads) + 0.5);
		if (n_page_reads < 0)
			n_page_reads = 0;
		n_page_writes = (n_hard_faults * oms_dist_outcome (paging_system_ptr->storage_writes) + 0.5);
		if (n_page_writes < 0)
			n_page_writes = 0;
	
		/* Adjust CPU to allow for paging */
		total_job_cpu += (n_page_faults * oms_dist_nonnegative_outcome(paging_system_ptr->cpu_time));
		
		total_ios = n_reads + n_writes + n_page_reads + n_page_writes;
	
		/* Save the stats we know for writing by the dispatcher 	*/
		/* these variables do not change during job processing		*/
		job_handle->cpu_total_requirement = total_job_cpu;
		job_handle->cpu_segment_size = (total_job_cpu / (total_ios + 1.0));
		job_handle->disk_reads = n_reads;
		job_handle->disk_writes = n_writes;
		job_handle->hard_faults = n_hard_faults;
		job_handle->soft_faults = n_page_faults - n_hard_faults;

		/* Initialize the variables that maintain running counts	*/
		job_handle->cpu_service_time = 0.0; /* for "CPU Service Time" */
		job_handle->cpu_elapsed_time = 0; 	/* for "CPU Completion Time" */
		job_handle->cpu_wait_time = 0; 		/* for "CPU Wait Time" */
		job_handle->disk_response_time = 0; 	/* for "Storage Partition Response Time" */
		job_handle->disk_elapsed_time = 0; 	/* for "Storage Partition Completion Time" */
		job_handle->disk_interface_bus_wait_time = 0; /* for "Storage Partition Interface Bus Wait Time" */
		job_handle->disk_wait_time = 0; 	/* for "Storage Partition Wait Time" */
		job_handle->disk_service_time = 0; 	/* for "Storage Partition Service Time" */
		job_handle->total_elapsed_time = 0; /* for "Total Completion Time"	*/
		job_handle->startup_wait_time = 0; /* for "Startup Wait Time"	*/

		if (total_ios > 0)
			{
			occurence_time = (double *) prg_cmo_alloc (cmo_handle, sizeof (double) * total_ios);
			}
		else
			{
			occurence_time = OPC_NIL;
			}

		if (total_job_cpu > 0)
			{
			/* Disperse the I/Os through the job */
			for (io_i = 0; io_i < total_ios; io_i++)
				{
				occurence_time [io_i] = op_dist_uniform (total_job_cpu);
				}
		
			/* Create the steps required to complete the job */
			step_time = 0.0;
			while (step_time < total_job_cpu)
				{
				step_end = total_job_cpu;
				io_index = -1;
				for (io_i = 0; io_i < total_ios; io_i++)
					{
					/* Search for the next I/O */
					if ((occurence_time [io_i] < step_end) && (occurence_time [io_i] >= step_time))
						{
						step_end = occurence_time [io_i];
						io_index = io_i;
						}
					}
				if (io_index < 0)
					{
					/* No I/O was found, just add the CPU processing step	*/
					cpu_time = total_job_cpu - step_time;	/* Use the rest of the cpu time */
					if (cpu_time > 0.0)
						{
						op_prg_list_insert (job_handle->node_list, 
							server_support_create_cpu_node (job_type_handle, cpu_time, (calibration_time / (total_ios + 1.0))), 
							OPC_LISTPOS_TAIL);
						}
					step_time = total_job_cpu;
					}
				else
					{
					/* Add a CPU processing step, followed by an IO	step	*/
					cpu_time = step_end - step_time;
					if (cpu_time > 0.0)
						{
						op_prg_list_insert (job_handle->node_list, 
							server_support_create_cpu_node (job_type_handle, cpu_time, (calibration_time / (total_ios + 1.0))), 
							OPC_LISTPOS_TAIL);
						step_time += cpu_time;
						}
					server_support_add_disk_step (job_handle->node_list, job_type_handle, 
												io_index, n_reads, n_writes, n_page_reads, n_page_writes); 

					/* Mark the i/o as included in the list */
					occurence_time [io_index] = -1;
					}
				}
			}
		else if (total_job_cpu == 0) /* total_job_cpu is guaranteed to be nonnegative	*/
			{
			/* The job instance does not have any CPU processing requirement		*/
			/* Only IOs, randomize the order in which the reads and  writes occur	*/
			for (io_i = 0; io_i < total_ios; io_i++)
				{
				occurence_time [io_i] = 0;
				}
		
			for (io_i = 0; io_i < total_ios; io_i++)
				{
				/* get the IOs in a random order	*/
				do 
					{
					io_index = (int) op_dist_uniform (total_ios);
					} while (occurence_time [io_index] == -1);

				server_support_add_disk_step (job_handle->node_list, job_type_handle, 
											io_index, n_reads, n_writes, n_page_reads, n_page_writes); 

				/* The IO at the given index has been taken care of	*/
				occurence_time [io_index] = -1;
				}
			}
		
		if (occurence_time != OPC_NIL)
			{
			/* Destroy the i/o array */
			op_prg_mem_free (occurence_time);
			}

		/* Make sure that the job goes to server_dispatch after all its processing steps are complete	*/
		op_prg_list_insert (job_handle->node_list, 
							server_support_create_dispatch_node (job_type_handle, ServerC_Dispatch_Complete), 
							OPC_LISTPOS_TAIL);

		/* Created an instance	*/
		job_desc->total_instance_count += 1;
		}

	FRET (job_handle);
	}

static void
server_support_add_disk_step (List* nodelist, ServerT_Job_Type_Handle jobtype_hndl, 
							int io_idx, int num_rd, int num_wt, int num_pgrd, int num_pgwt)
	{
	FIN (server_support_add_disk_step (nodelist, jobtype_hndl, io_idx, num_rd, num_wt, num_pgrd, num_pgwt));

	if (io_idx < num_rd)
		{
		op_prg_list_insert (nodelist, 
							server_support_create_disk_node (jobtype_hndl, ServerC_Disk_Operation_Read), 
							OPC_LISTPOS_TAIL);
		}
	else if (io_idx < (num_rd + num_wt))
		{
		op_prg_list_insert (nodelist, 
							server_support_create_disk_node (jobtype_hndl, ServerC_Disk_Operation_Write), 
							OPC_LISTPOS_TAIL);
		}
	else if (io_idx < (num_rd + num_wt + num_pgrd))
		{
		op_prg_list_insert (nodelist, 
							server_support_create_paging_node (jobtype_hndl, ServerC_Disk_Operation_Page_Read), 
							OPC_LISTPOS_TAIL);
		}
	else if (io_idx < (num_rd + num_wt + num_pgrd + num_pgwt))
		{
		op_prg_list_insert (nodelist, 
							server_support_create_paging_node (jobtype_hndl, ServerC_Disk_Operation_Page_Write), 
							OPC_LISTPOS_TAIL);
		}

	FOUT;
	}

/*
 *	Find the dispatcher
 */
static OmsT_Pr_Handle
server_support_discover_node_with_id (Objid node_id, const char *name)
	{
	List*			proc_rechandle_lptr;
	OmsT_Pr_Handle	process_handle;

	FIN (server_support_discover_node (name));

	proc_rechandle_lptr = op_prg_list_create ();

	/* Find the handle for the process serving the named function */
	oms_pr_process_discover (OPC_OBJID_INVALID, proc_rechandle_lptr,
		"node objid",				OMSC_PR_OBJID,	node_id,
		"server process function",	OMSC_PR_STRING,	name,
		OPC_NIL);

	/* Assuming that only one process with the given function	*/
	/* name exists for the specified node, report an error if	*/
	/* this is NOT true.										*/
	process_handle = OPC_NIL;
	if (op_prg_list_size (proc_rechandle_lptr) == 1)
		{
		/* Obtain the discovered process record handle.			*/
		process_handle = (OmsT_Pr_Handle) op_prg_list_access (proc_rechandle_lptr, OPC_LISTPOS_HEAD);
		}

	/* Clean up the list used for storing the process handles	*/
	while (op_prg_list_size (proc_rechandle_lptr))
		{
		op_prg_list_remove (proc_rechandle_lptr, OPC_LISTPOS_HEAD);
		}
	op_prg_mem_free (proc_rechandle_lptr);
	
	FRET (process_handle);
	}

static OmsT_Pr_Handle
server_support_discover_node (const char *name)
	{
	Objid			own_node_objid;
	OmsT_Pr_Handle	process_handle;

	FIN (server_support_discover_node (name));

	/* Obtain our node ID so we can find the processes for our own node */
	own_node_objid = op_topo_parent (op_id_self ());

	process_handle = server_support_discover_node_with_id (own_node_objid, name);

	FRET (process_handle);
	}


/*
 *	Get the job instance table information from the dispatcher
 */

static ServerT_Job_Type_Handle
server_support_create_job_type_handle (ServerT_Job_Table_Handle job_table_handle, 
								   ServerT_Job *job_ptr)
	{
	ServerT_Job_Type_Handle job_type_handle;

	FIN (server_support_create_job_type_handle (job_table_handle, job_ptr));

	job_type_handle = server_support_new_job_type ();
	job_type_handle->dynamic_job = OPC_FALSE;
	job_type_handle->job_table_handle = job_table_handle;
	job_type_handle->job_ptr = job_ptr;

	FRET (job_type_handle);
	}
		

/* start originally in oms_server_data_def	*/


/* ------------------------------------------------------------------------------------------	*/
/*               Lookup functions (which use oms_data_def package)								*/
/* ------------------------------------------------------------------------------------------	*/

ServerT_Disk*
server_lookup_disk_type (const char* disk_type_name)
	{
	List*						disk_list_ptr;
	ServerT_Disk*			disk_ptr;
	int							compare;
	int							disk_i;

	FIN (server_lookup_disk_type (disk_type_name));

	disk_list_ptr = (List *) oms_data_def_entry_access ("Disk Drive Definitions",
													"Disk Drive Definition Table");

	disk_ptr = OPC_NIL;
	if (disk_list_ptr != OPC_NIL)
		{
		for (disk_i = 0; disk_i < op_prg_list_size (disk_list_ptr); disk_i++)
			{
			disk_ptr = (ServerT_Disk *) op_prg_list_access (disk_list_ptr, disk_i);
			compare = strcmp (disk_ptr->name, disk_type_name);
			if (compare < 0)
				{
				/* We've gone past where it would be in a sorted list */
				disk_ptr = OPC_NIL;
				break;
				}
			else if (compare == 0)
				{
				/* We've found it! */
				break;
				}
			}

		if (disk_i >= op_prg_list_size (disk_list_ptr))
			{
			/* We have gone through the entire list, without success	*/
			disk_ptr = OPC_NIL;
			}
		}

	FRET (disk_ptr);
	}

ServerT_Disk_Interface*
server_lookup_disk_interface_type (const char* disk_interface_type_name)
	{
	List*							iface_list_ptr;
	ServerT_Disk_Interface *	iface_ptr;
	int								compare;
	int								iface_i;

	FIN (server_lookup_disk_interface_type (disk_interface_type_name));

	iface_list_ptr = (List *) oms_data_def_entry_access ("Disk Interface Definitions",
													"Disk Interface Definition Table");

	iface_ptr = OPC_NIL;
	if (iface_list_ptr != OPC_NIL)
		{
		for (iface_i = 0; iface_i < op_prg_list_size (iface_list_ptr); iface_i++)
			{
			iface_ptr = (ServerT_Disk_Interface *) op_prg_list_access (iface_list_ptr, iface_i);
			compare = strcmp (iface_ptr->name, disk_interface_type_name);
			if (compare < 0)
				{
				/* We've gone past where it would be in a sorted list */
				iface_ptr = OPC_NIL;
				break;
				}
			else if (compare == 0)
				{
				/* We've found it! */
				break;
				}
			}
		
		if (iface_i >= op_prg_list_size (iface_list_ptr))
			{
			/* We have gone through the entire list, without success	*/
			iface_ptr = OPC_NIL;
			}
		}

	FRET (iface_ptr);
	}

ServerT_OS_Description*
server_lookup_os_def (const char* osname)
	{
	List*					os_defs_list_ptr;
	ServerT_OS_Description*	os_def_ptr;

	FIN (server_lookup_os_def (osname));

	os_defs_list_ptr = (List *) oms_data_def_entry_access ("Operating System Definitions",
												"Operating System Definition Table");
	os_def_ptr = server_lookup_os_def_in_list (os_defs_list_ptr, osname);

	FRET (os_def_ptr);
	}

ServerT_OS_Description*
server_lookup_os_def_in_list (List* os_defs_list_ptr, const char* osname)
	{
	ServerT_OS_Description*    	os_def_ptr;
	int                     	compare;
	int                     	os_i;

	FIN (server_lookup_os_def_in_list (os_defs_list_ptr, osname));

	os_def_ptr = OPC_NIL;
	if (os_defs_list_ptr != OPC_NIL)
		{
		for (os_i = 0; os_i < op_prg_list_size (os_defs_list_ptr); os_i++)
			{
			os_def_ptr = (ServerT_OS_Description *) op_prg_list_access (os_defs_list_ptr, os_i);
			compare = strcmp (os_def_ptr->osname, osname);
			if (compare < 0)
				{
				/* We've gone past where it would be in a sorted list */
				os_def_ptr = OPC_NIL;
				break;
				}
			else if (compare == 0)
				{
				/* We've found it! */
				break;
				}
			}

		if (os_i >= op_prg_list_size (os_defs_list_ptr))
			{
			/* We have gone through the entire list, without success	*/
			os_def_ptr = OPC_NIL;
			}
		}

	FRET (os_def_ptr);
	}

char*
update_server_benchmark_string (const char* orig_string)
	{
	
	char 							server[1024];
	char* 							tmp;
	char*							cpu;
	char* 							core;
	char* 							speed;
	char* 							os;
	char* 							status;
	char* 							last;
	char*							result;
	char							spec_str[1024];
	const char*						server_sep = ":: ";
	const char*						sep = ",";
	const char* 					thread_sep =  " 1 Thread(s) Per Core,";
	
	FIN (update_server_benchmark_string (orig_string));
	last = strstr (orig_string, "Thread");
	
	result = (char *)op_prg_mem_alloc (1024);
	
	if (last != NULL) 
		{
		strncpy (result, orig_string, 1024);
		
		}
	
	else {
		strncpy (spec_str, orig_string, sizeof (spec_str));
		
		tmp = strstr (spec_str, server_sep);
		strncpy (server, spec_str, tmp-spec_str);
		server [tmp-spec_str] = '\0';
		
		cpu = strtok (tmp, sep);
		core = strtok (NULL, sep);
		speed = strtok (NULL, sep);
		os = strtok (NULL, sep);
		status = strtok (NULL, sep);
		
		strcpy (result, "");
		strncat (result, server, strlen (server));
		strncat (result, cpu, strlen (cpu));
		strncat (result, ",", 1);
		strncat (result, core, strlen (core));
		strncat (result, ",", 1);
		strncat (result, thread_sep, strlen (thread_sep));
		strncat (result, speed, strlen(speed));
		strncat (result, ",", 1);
		strncat (result, os, strlen (os));
		strncat (result, ",", 1);
		strncat (result, status, strlen (status)+1);
		
		}
	FRET (result);
	}


ServerT_Server_Description*
server_lookup_server_type (const char* server_type_name)
	{
	List*							server_list_ptr;
	ServerT_Server_Description *	server_ptr;
	int								compare;
	int								server_i;
	char*							result;
	
	FIN (server_lookup_server_type (server_type_name));
	result = update_server_benchmark_string (server_type_name);
	
	server_list_ptr = (List *) oms_data_def_entry_access ("Server Definitions",	"Server Definition Table");

	server_ptr = OPC_NIL;
	if (server_list_ptr != OPC_NIL)
		{
		for (server_i = 0; server_i < op_prg_list_size (server_list_ptr); server_i++)
			{
			server_ptr = (ServerT_Server_Description *) op_prg_list_access (server_list_ptr, server_i);
			
			compare = strcmp (server_ptr->name, result);
			
			
			if (compare < 0)
				{
				/* We've gone past where it would be in a sorted list */
				server_ptr = OPC_NIL;
				break;
				}
			else if (compare == 0)
				{
				/* We've found it! */
				break;
				}
			}

		if (server_i >= op_prg_list_size (server_list_ptr))
			{
			/* We have gone through the entire list, without success	*/
			server_ptr = OPC_NIL;
			}
		}
	op_prg_mem_free (result);

	FRET (server_ptr);
	}

ServerT_Job*
server_lookup_job_type (const char* job_type_name)
	{
	List*			job_list_ptr;
	ServerT_Job*	job_ptr;
	int				compare;
	int				job_i;

	FIN (server_lookup_job_type (job_type_name));

	job_list_ptr = (List *) oms_data_def_entry_access ("Job Definitions",
													"Job Definition Table");

	job_ptr = OPC_NIL;
	if (job_list_ptr != OPC_NIL)
		{
		for (job_i = 0; job_i < op_prg_list_size (job_list_ptr); job_i++)
			{
			job_ptr = (ServerT_Job *) op_prg_list_access (job_list_ptr, job_i);
			compare = strcmp (job_ptr->job_name, job_type_name);
			if (compare < 0)
				{
				/* We've gone past where it would be in a sorted list */
				job_ptr = OPC_NIL;
				break;
				}
			else if (compare == 0)
				{
				/* We've found it! */
				break;
				}
			}

		if (job_i >= op_prg_list_size (job_list_ptr))
			{
			/* We have gone through the entire list, without success	*/
			job_ptr = OPC_NIL;
			}
		}

	FRET (job_ptr);
	}



/* end originally in oms_server_data_def	*/
