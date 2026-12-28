/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/server_api.h (3431 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/* server_api.h        			*/
/* Definitions file for         */
/* Opnet Model Support package  */
/* server sub-package  			*/

/****************************************/
/* 	     Copyright (c) 1987-2008      	*/
/*		by OPNET Technologies, Inc.		*/
/*	   (A Delaware Corporation)     	*/
/*	3400 International Drive,  N.W  	*/
/*	   Washington, D.C., U.S.A.     	*/
/*	     All Rights Reserved.       	*/
/****************************************/

#ifndef _SERVER_API_H_INCL_
#define _SERVER_API_H_INCL_

/** Include Directives **/
#include <server_data.h>

/* Define symbolic constant for export. */
#define SERVERC_EXPORT     DLLEXPORT


#if defined (__cplusplus)
extern "C" {
#endif

/** -------- Data Structures --------- **/

/** ------ External Functions --------- **/


/*
 *	Get the job table information from the dispatcher
 */
SERVERC_EXPORT ServerT_Job_Table_Handle
Server_Get_Job_Table_Handle (Objid node_id);


/*
 *	Create an instance of a job that has been defined in the job table.
 */
SERVERC_EXPORT ServerT_Job_Handle 
Server_Create_Job (ServerT_Job_Table_Handle job_table_handle, const char *job_name);

/*
 *	Define a job on the fly. The job can then be executed using the normal routines. 
 *  When the job goes to completion, it ceases to exist.
 *
 *	If the job name exists, following information is used from the original job definition:
 *		Only_Once, Job Interarrival time, calibration dalay, connection limit & policy, interprocess time
 * 		CPU partition name, and most importantly the Job type (used for statistics reporting)
 */
SERVERC_EXPORT ServerT_Job_Handle
Server_Create_Dynamic_Job (ServerT_Job_Table_Handle job_table_handle, const char *job_name,
                                    const char *baseline_server,  const char *job_class,
                                    const char *cpu_time, int priority, const char *page_faults,
                                    const char *n_reads, const char *n_writes,
                                    const char *read_block_size, const char *write_block_size,
                                    List* read_str_partn_access_dist, List* write_str_partn_access_dist);


/*
 * Check if a job handle is valid.
 */
SERVERC_EXPORT Boolean
Server_Job_Handle_Valid (ServerT_Job_Handle instance);

/*
 *	Excute a job to completion.
 */
SERVERC_EXPORT void
Server_Process_Job (ServerT_Job_Handle job_instance, Prohandle calling_proc, void* job_data);

/*
 *	Execute part of the job. Portions of a job can be executed in parallel.
 */
SERVERC_EXPORT void
Server_Process_Partial_Job (ServerT_Job_Handle job_instance, Prohandle calling_proc, void* job_data, 
												double excution_units, double total_execution_units);


/*
 * Create threads, execute job to completion, inform calling process only when all threads are complete
 */
SERVERC_EXPORT void
Server_Process_Job_With_Threads (ServerT_Job_Handle job_instance, 
											Prohandle calling_proc, void* job_data, int num_threads);


/*
 *	Clean up a job once we're done.
 */
SERVERC_EXPORT void 
Server_Close_Job (ServerT_Job_Handle job_handle);

/*
 *	Abort a job being processed. Once a job is aborted, the submitting process will 
 *  not receive a process interrupt (OMSC_JOB_COMPLETE) indicating job completion.
 */
SERVERC_EXPORT void 
Server_Abort_Job (ServerT_Job_Handle job_handle);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif /* for _SERVER_API_H_INCL_ */
