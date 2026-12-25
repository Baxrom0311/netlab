/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/server_support.h (4008 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of servers/server_mgr.pr.c.
 */
/* server_support.h				*/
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

#ifndef _SERVER_SUPPORT_H_INCL_
#define _SERVER_SUPPORT_H_INCL_

/**
 ** This file contains non-public portions of the Server API. These
 ** are not part of the API, and may change without notice.
 **/

/** Include Directives **/
#include <opnet.h>
#include <oms_pr.h>
#include <oms_qm.h>
#include <oms_dim_stat_support.h>

/* Include the database data structures. */
#include <oms_data_def.h>
#include <oms_data_def_ds_defs.h>

/* Include header that contains data structs, enums and constants 	*/
/* used by the server process models and external files.			*/
#include "server_api.h"

#if defined (__cplusplus)
extern "C" {
#endif


/** ------ External Functions --------- **/


/*
 * Initialize the server support functions
 */ 
void				Server_Support_init (void);

/*
 * Get a handle from the job's name (or task name). This is for defined custom applications.
 */
ServerT_Job_Type* 	Server_Lookup_Job (ServerT_Job_Table * job_table_handle, const char * job_name);
ServerT_Job_Type*	Server_Lookup_Job_From_Index (
										ServerT_Job_Table * job_table_handle, int index);

/*
 * Create an instance of a job at the given index in the job table handle.
 */ 
ServerT_Job_Handle 	Server_Create_Job_From_Index (ServerT_Job_Table_Handle job_table_handle, int job_index);

/*
 *	Routines used to handle ServerT_Job_Ici instances
 */
void 				Server_Send_Next_Node_From_Ici (Ici * iciptr, double delay);
ServerT_Job_Step* 	Server_Remove_Node_From_Ici (Ici * iciptr);
ServerT_Job_Ici* 	Server_Get_Step_Info (Ici * iciptr);
void 				Server_Destroy_Node_List (Ici * iciptr);

/*
 * Function to free the memory associated with a job handle 
 */
void
Server_Free_Job_Handle (ServerT_Job_Handle job_handle);

/*
 * Function to free the contents of the active threads hash table associated with a job instance
 * The function accepts a void* instead of Ici* so that it can be used as a destroy proc 
 * for a string hash table
 */
void 				Server_Free_Server_Job_Ici (void *	iciptr);

/*
 * Function to the print all the processing steps required for completion of a complete job or 
 * part of a job
 */
void				server_support_print_step_list (Ici * iciptr, 
												ServerT_Job_Instance * job_handle, 
												ServerT_Job_Table * job_table_handle);

/* start originally in oms_server_data_def.h	*/

/* ------------------------------------------------------------------------------------------	*/
/*               Lookup functions (which use oms_data_def package)								*/
/* ------------------------------------------------------------------------------------------	*/

/* Lookup functions to obtain information that has been parsed by server_definer	*/
/* process model and registered with the oms_data_def package						*/
ServerT_Disk * 					server_lookup_disk_type (const char* disk_type_name);

ServerT_Disk_Interface *		server_lookup_disk_interface_type (const char* disk_interface_type_name);

ServerT_OS_Description * 		server_lookup_os_def (const char* osname);

ServerT_OS_Description * 		server_lookup_os_def_in_list (List* os_defs_list_ptr, const char* osname);


ServerT_Server_Description *	server_lookup_server_type (const char* server_type_name);
char* update_server_benchmark_string (const char*);

ServerT_Job * 					server_lookup_job_type (const char* job_type_name);

/* end originally in oms_server_data_def.h	*/


#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif /* for _SERVER_SUPPORT_H_INCL_ */
