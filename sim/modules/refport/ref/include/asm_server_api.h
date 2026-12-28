/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/asm_server_api.h (4674 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/*======================================================================================================*/
/* asm_server_api.h																						*/
/* File that defines the data structures, constants and function definitions used by models	to start 	*/
/* server / mainframe workload instances																*/
/*======================================================================================================*/

/****************************************/
/*      Copyright (c) 1986-2008         */
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250      	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/* Protect against multiple includes. 																	*/
#ifndef	_ASM_SERVER_API_H_INCLUDED_
#define _ASM_SERVER_API_H_INCLUDED_

#if defined (__cplusplus)
extern "C" {
#endif

/*======================================================================================================*/
/* Included Header Files																				*/
/*======================================================================================================*/
#include <mframe_api.h>
#include <server_api.h>

/*======================================================================================================*/
/* Constants																							*/
/*======================================================================================================*/

/*======================================================================================================*/
/* Enumerated Type																						*/
/*======================================================================================================*/
typedef enum
	{
	AsmC_Server_Type_Server,
	AsmC_Server_Type_Mainframe
	} AsmT_Server_Type;

/*======================================================================================================*/
/* Data Structures																						*/
/*======================================================================================================*/

/* Union for the job tables 																			*/
typedef union
    {
    MframeT_Wkld_Table_Handle		mframe_wkld_table_hndl;
    ServerT_Job_Table_Handle		server_job_table_hndl;
    } AsmU_Server_Job_Table;


/* Union for the jobs																					*/		
typedef union
    {
    MframeT_Trans_Handle			mframe_trans_hndl;
    ServerT_Job_Handle				server_job_hndl;
    } AsmU_Server_Job;


/* This is the job table																				*/
typedef struct
	{
	AsmT_Server_Type				server_type;					/* Advanced Server or Mainframe		*/
	AsmU_Server_Job_Table			job_table;
	} AsmT_Server_Job_Table;

/* This is the job																						*/
typedef struct
	{
	AsmT_Server_Type				server_type;					/* Advanced Server or Mainframe		*/
	AsmU_Server_Job					job;	
	} AsmT_Server_Job;

typedef AsmT_Server_Job_Table*		AsmT_Server_Job_Table_Handle;
typedef AsmT_Server_Job*			AsmT_Server_Job_Handle;


/*======================================================================================================*/
/* External Functions																					*/
/*======================================================================================================*/
DLLEXPORT AsmT_Server_Job_Table_Handle		Asm_Server_Get_Job_Table 			(Objid node_id);
DLLEXPORT AsmT_Server_Job_Handle			Asm_Server_Create_Job_From_Name 	(AsmT_Server_Job_Table_Handle job_table_hndl, const char* job_name);
DLLEXPORT Boolean				       		Asm_Server_Job_Is_Valid				(AsmT_Server_Job_Handle job_hndl);
DLLEXPORT void				       			Asm_Server_Process_Job				(AsmT_Server_Job_Handle job_hndl, Prohandle calling_proc, void* job_data);
DLLEXPORT void			       				Asm_Server_Process_Partial_Job 		(AsmT_Server_Job_Handle job_hndl, Prohandle calling_proc, void* job_data, double exec_units, double total_exec_units);
DLLEXPORT void		      					Asm_Server_Close_Job				(AsmT_Server_Job_Handle job_hndl);
DLLEXPORT void			      				Asm_Server_Abort_Job				(AsmT_Server_Job_Handle job_hndl);
DLLEXPORT void				       			Asm_Server_Process_Job_With_Threads	(AsmT_Server_Job_Handle job_hndl, Prohandle calling_proc, void* job_data, int num_threads);


/*======================================================================================================*/
/* Internal Functions																					*/
/*======================================================================================================*/

#if defined (__cplusplus)
} /* end of 'extern "C" {'																				*/
#endif

/* End if for protection against multiple includes. 													*/
#endif /* _ASM_SERVER_API_H_INCLUDED_ */




