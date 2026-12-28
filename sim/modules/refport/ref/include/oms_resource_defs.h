/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/oms_resource_defs.h (6999 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/* oms_resource_defs.h: Definitions and declarations  */
/* for supporting ACE integration withource package.	*/

/****************************************/
/*      Copyright (c) 1986-2008         */
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)        */
/*  7255 Woodmont Av., Suite 250       */
/*     Bethesda, MD 20814, U.S.A.       */
/*         All Rights Reserved.         */
/****************************************/

#ifndef _oms_resource_defs_h_
#define _oms_resource_defs_h_

#include "oms_bgutil.h"

#if defined (__cplusplus)
extern "C" {
#endif

#ifndef OMSC_EXPORT
#define OMSC_EXPORT
#endif

/* Attempting to use a unique code	*/
#define OMSC_JOB_COMPLETE			23
#define OMSC_JOB_ID_INVALID			OPC_NIL	
#define OMSC_JOB_ID_VALUE_INVALID	-1	
#define OMSC_RESOURCE_JOB_ID_NONE	0

/* Background utilization defs		*/
#define OMSC_EV_BGUTIL_UPDATE		-2
#define OMSC_EV_BGUTIL_STATS_UDPATE	-3
#define OMSC_ENDSIM_ONLY_UPDATE -29

/* Job service times for a given 	*/
/* background utilizations will 	*/
/* +/- this percent. Should be 		*/
/* between 0 & 1, inclusive.		*/	
#define OMSC_BGUTIL_DIST_FACTOR 	0.2

/* Number of intervals used	when	*/
/* backdating the background 		*/
/* utilization statistic. 			*/
#define OMSC_STAT_BACKDATE_INTRVL_NUM	10

/* The interrupt codes used by 		*/
/* simple cpu process model			*/
#define OMSC_SIMPLE_CPU_SCHEDULE_CALL	0	

typedef enum
	{
	OmsC_Resource_Recompute_Trigger_Job_Insert,
	OmsC_Resource_Recompute_Trigger_Job_Complete,
	OmsC_Resource_Recompute_Trigger_Job_Terminate,
	OmsC_Resource_Recompute_Trigger_Bgutil_Update
	} OmsT_Resource_Recompute_Trigger;

typedef enum
	{
	OmsC_Resource_Contention_Already_Modeled,
	OmsC_Resource_Contention_To_Be_Modeled
	} OmsT_Resource_Contention_Modeling;

typedef enum
	{
	OmsC_Resource_Option_Contention_Modeling
	} OmsT_Resource_Option;

/* The enumeration type signifying whether the Hold or Linear mode is used	*/
typedef enum
	{
	OmsC_Hold	= 0,
	OmsC_Linear = 1
	} OmsT_Interpolation_Mode;

/* The Structure storing the multi task table information in terms of 		*/
/* no_of_tasks to performance fraction association							*/
typedef struct
	{
	int							no_of_tasks;
	double						performance_fraction;
	OmsT_Interpolation_Mode		interpolate_mode;	
	} OmsT_Multi_Task_Table;

/* The Multi-tasking information. Contains the number of entries in the 	*/
/* multi-tasking table and the table itself									*/
typedef struct
	{
	int							num_entries;
	OmsT_Multi_Task_Table*		multi_tasking_table;
	} OmsT_Multi_Task_Info;

typedef struct
	{
	/** The Job Identifier				**/
	/** Contains a job identifier - of	**/
	/** type integer and the resource	**/
	/** element that is currently 		**/
	/** servicing the job				**/
	int 			job_id_value;

	/* The resource data has been set 	*/
	/* void as it is cannot be declared	*/
	/* ahead of Job Id Info 			*/
	void*			resource_element_dptr;
	} OmsT_Resource_Job_Id_Info;

typedef struct
	{
	OmsT_Resource_Job_Id_Info*	job_id;
	double						job_start_time;
	double						last_update_time;
	double						rem_job_size;
	void*						job_data;

	/* Who submitted the job.	*/
	Prohandle	submitting_proc;
	} OmsT_Resource_Job_Info;

/* This structure is used to pass the information about the function to be 	*/
/* called and its parameters. Instances of this structure are created when	*/
/* the oms_resource API informs oms_simple_cpu process model to call a 		*/
/* function at the specified time. This information is passed as event state*/
typedef struct
	{
	/* Function pointer		*/
	SimT_Intrpt_Callback 	func_ptr;
	
	/* Function parameters	*/
	void * 					state_info_ptr;
	int 					code;
	} OmsT_Resource_Function_Call_Info;

typedef struct
	{
	/* Information on individual	*/
	/* resources.					*/
	int			resource_id;	/* Unique identifier for this resource element */
	List*		job_lptr;		/* List of jobs being processed in this resource element */
	int			max_job_id_value;

	/* Resource options				*/
	OmsT_Resource_Contention_Modeling contention_mode;
	double		proc_speed_multiplier;

	/* Process handle of the simple CPU model instance	*/
	Prohandle	simple_cpu_prohndl;

	/* Information on next due job	*/
	OmsT_Resource_Job_Info *	next_due_job;
	double						next_compl_time;
	Evhandle					next_due_evhandle;
	OmsT_Resource_Function_Call_Info *	next_due_evhandle_infoptr;

	/* Multi-tasking information	*/
	OmsT_Multi_Task_Info*	multi_tasking_info;

	/* Background utilization info	*/
	OmsT_Bgutil_Static_State* 	bgutil_state_ptr;
	double						prev_bg_utilization;
	double						prev_bg_util_spec;
	double						resource_idle_time;

	/* Resource statistics			*/
	Stathandle				util_stat_handle;

	/* Resource utilization */
	double                  utilization;
	} OmsT_Resource_Data;

typedef struct 
	{
	/* Resource characterization	*/
	Objid		node_objid;
	Objid		module_objid;
	char*		resource_type;

	/* Number of resources of the	*/
	/* specified type.				*/
	int			num_resources;

	/* Individual Resource info.		*/
	/* There could be more than one		*/
	/* resource of the same type in the */
	/* node. The resource data holds 	*/
	/* information on each of these		*/
	/*individual resources.				*/
	OmsT_Resource_Data* resource_data_ptr;
	} OmsT_Resource_Info;

/* The actual data structures are opaque and only visible inside the package */
typedef OmsT_Resource_Info *		OmsT_Resource_Handle;
typedef OmsT_Resource_Job_Info *	OmsT_Resource_Job_Handle;
typedef	OmsT_Resource_Job_Id_Info *	OmsT_Resource_Job_Id; 
typedef	int							OmsT_Resource_Job_Id_Value; 

/* Externally callable Procedures.	*/
OMSC_EXPORT OmsT_Resource_Handle 		Oms_Resource_Handle_Create (Objid node_id, Prohandle simple_cpu_prohndl,
										const char* resource_type, int num_resources, 
										OmsT_Resource_Contention_Modeling contention_modeling_mode, 
										double proc_speed_multiplier, 
										OmsT_Multi_Task_Info* multi_task_table,
										OmsT_Bgutil_Static_State* bgutil_state_ptr);
OMSC_EXPORT OmsT_Resource_Handle		Oms_Resource_Handle_Get (Objid node_id, Objid module_id, const char* resource_type);
OMSC_EXPORT OmsT_Resource_Job_Id		Oms_Resource_Job_Insert (OmsT_Resource_Handle rsrc_hndl, 
										Prohandle calling_proc, void* job_data, double job_size);
OMSC_EXPORT Compcode					Oms_Resource_Job_Terminate (OmsT_Resource_Job_Id job_to_be_terminted, 
										void** job_data_pptr);
OMSC_EXPORT List* 						Oms_Resource_Self_Job_List_Get (OmsT_Resource_Handle rsrc_hndl,
										Prohandle calling_proc);
OMSC_EXPORT double 						Oms_Resource_Average_Processing_Delay_Get (OmsT_Resource_Handle rsrc_hndl);
OMSC_EXPORT Boolean						Oms_Resource_Job_Id_Equal (OmsT_Resource_Job_Id first_job_id, OmsT_Resource_Job_Id second_job_id);
OMSC_EXPORT void						Oms_Resource_Job_List_Print (OmsT_Resource_Handle rsrc_hndl);
OMSC_EXPORT double                      Oms_Resource_Utilization_Get (OmsT_Resource_Handle rsrc_hndl);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif /* For _oms_resource_defs_h_	*/

