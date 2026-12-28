/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/mframe.h (45228 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */

/*======================================================================================================*/
/* mframe.h																								*/
/* File that defines the data structures and constants used by Mainframe Models							*/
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
#ifndef	_MFRAME_H_INCLUDED_
#define _MFRAME_H_INCLUDED_

#if defined (__cplusplus)
extern "C" {
#endif

/*======================================================================================================*/
/* Included Header Files																				*/
/*======================================================================================================*/
#include <opnet.h>
#include <oms_data_def.h>
#include <string.h>
#include <prg_vector.h>
#include <oms_dim_stat_support.h>
#include <oms_ot_support.h>
#include <oms_tan.h>
#include <oms_resource_defs.h>
#include <oms_pr.h>

/*======================================================================================================*/
/* Constants																							*/
/*======================================================================================================*/

/* These constants are used for inserting and accessing data from data_def								*/
#define MFRAME_CAT_MFRAME_DEF			"Mainframe - Mframe Definitions"
#define MFRAME_CAT_SVC_CLASS_DEF		"Mainframe - Service Class Definitions"
#define MFRAME_CAT_RPT_CLASS_DEF		"Mainframe - Report Class Definitions"
#define MFRAME_CAT_WKLD_DEF				"Mainframe - Workload Definitions"
#define BASIC_MODE_CLUSTER				"BASIC Mode Cluster"
#define LPAR_MODE_CLUSTER				"LPAR Mode Cluster"
#define BASIC_LPAR						"BASIC LPAR"

#define MFRAMEC_DISCRETIONARY_GOAL_PI	0.81           	/* 0.81 		*/
#define MFRAMEC_TIME_SLICE_25_MSEC		0.025          	/* 25 msec 		*/
#define MFRAMEC_POLICY_INTERVAL_TIME    10             	/* 10 sec 		*/
#define MFRAMEC_UTIL_FACTOR				100.0			/* 100%			*/	 
#define MFRAMEC_TRANS_COMPL_PERCENT_100	100.0			/* 100%			*/
#define MFRAMEC_TRANS_COMPL_PERCENT_0	0.0				/* 0%			*/

#define LTRACE_MFRAME_ACTIVE            (op_prg_odb_ltrace_active ("mframe"))
#define LTRACE_MFRAME_DEF_ACTIVE        ((op_prg_odb_ltrace_active ("mframe")) || (op_prg_odb_ltrace_active ("mframe_def")))
#define LTRACE_MFRAME_CLUSTER_ACTIVE    ((op_prg_odb_ltrace_active ("mframe")) || (op_prg_odb_ltrace_active ("mframe_cluster")))
#define LTRACE_MFRAME_BASE_ACTIVE       ((op_prg_odb_ltrace_active ("mframe")) || (op_prg_odb_ltrace_active ("mframe_base")))
#define LTRACE_MFRAME_DPI_ACTIVE        ((op_prg_odb_ltrace_active ("mframe")) || (op_prg_odb_ltrace_active ("mframe_dpi")))
#define LTRACE_MFRAME_IRD_ACTIVE        ((op_prg_odb_ltrace_active ("mframe")) || (op_prg_odb_ltrace_active ("mframe_ird")))

#define MFRAME_VALUE_FROM_DIST(dist_hndl) oms_dist_nonnegative_outcome(dist_hndl)

/*======================================================================================================*/
/* Enumerated Type																						*/
/*======================================================================================================*/

/* IMPORTANT NOTE: Do not change the order within the given enum as they corresponds to the values		*/
/* used in the attributes																				*/

typedef enum
	{
	MframeC_Goal_Type_Response_Time,
	MframeC_Goal_Type_Velocity,
	MframeC_Goal_Type_Discretionary,
	MframeC_Goal_Type_Response_Time_Average
	} MframeT_Goal_Type;
	
typedef	enum
	{
	MframeC_LPAR_Mode_Compatibility,
	MframeC_LPAR_Mode_Goal,
	MframeC_LPAR_Mode_Coupling_Facility
	} MframeT_LPAR_Mode;
	
typedef enum
	{
	MframeC_Machine_Mode_Basic,
	MframeC_Machine_Mode_LPAR
	} MframeT_Machine_Mode;

typedef enum
	{
	MframeC_CP_Type_Shared,
	MframeC_CP_Type_Dedicated
	} MframeC_CP_Type;

typedef enum
	{
	MframeC_zAAP_Type_Shared,
	MframeC_zAAP_Type_Dedicated
	} MframeC_zAAP_Type;

typedef enum
	{
	MframeC_Ev_Type_Process,
	MframeC_Ev_Type_IO,
	MframeC_Ev_Type_Aux_Pg_Fault,
	MframeC_Ev_Type_Exp_Pg_Fault,
	MframeC_Ev_Type_Pg_Fault,
	MframeC_Ev_Type_Abort,
	MframeC_Ev_Type_Pause,
	MframeC_Ev_Type_zAAP_Process
	} MframeT_Ev_Type;

typedef enum
	{
	MframeC_PCP_State_Off,
	MframeC_PCP_State_On,
	MframeC_PCP_State_Busy
	} MframeT_PCP_State;

typedef enum
	{
	MframeC_PzAAP_State_Off,
	MframeC_PzAAP_State_On,
	MframeC_PzAAP_State_Busy
	} MframeT_PzAAP_State;

typedef enum
    {
   	MframeC_Intrpt_Code_Start_Instance,
	MframeC_Intrpt_Code_Close_Instance,
	MframeC_Intrpt_Code_Advance_Instance,
	MframeC_Intrpt_Code_Thread_Process_Done,
	MframeC_Intrpt_Code_Thread_IO_Done,
	MframeC_Intrpt_Code_Thread_Paging_Done,
	MframeC_Intrpt_Code_Thread_Pausing_Done,
	MframeC_Intrpt_Code_Policy_Interval,
	MframeC_Intrpt_Code_Abort,
	MframeC_Intrpt_Code_Thread_zAAP_Process_Done
	} MframeT_LPAR_Intrpt_Code;

typedef enum
    {
   	MframeC_LPAR_Capping_Not_Used,
	MframeC_LPAR_Capping_Used	
	} MframeT_LPAR_Capping_Type;

typedef enum
    {
   	MframeC_Thread_Action_Process,
	MframeC_Thread_Action_IO,
	MframeC_Thread_Action_Paging,
	MframeC_Thread_Action_Abort_Close,
	MframeC_Thread_Action_Pause,
	MframeC_Thread_Action_Invalid,
	MframeC_Thread_Action_zAAP_Process
	} MframeT_Thread_Action_Type;

typedef enum
	{
	MframeC_Table_Write_Code_Start,
	MframeC_Table_Write_Code_Normal,
	MframeC_Table_Write_Code_End
	} MframeT_Table_Write_Code;

typedef enum
	{
	MframeC_IRD_Mode_Disabled,
	MframeC_IRD_Mode_Enabled
	} MframeT_IRD_Mode_Type;

typedef enum
	{
	MframeC_Trans_Limit_Policy_Queue,
	MframeC_Trans_Limit_Policy_Reject
	} MframeT_Trans_Limit_Policy_Type;

typedef enum
	{
	MframeC_Missing_Goal_Cause_CPU,
	MframeC_Missing_Goal_Cause_IO
	} MframeT_Missing_Goal_Cause;

typedef enum
	{
	MframeC_Proc_Selec_Scheme_Round_Robin,
	MframeC_Proc_Selec_Scheme_First_Avail
	} MframeT_Proc_Selec_Scheme;

typedef enum
	{
	MframeC_Trans_Start_Type_Internal,
	MframeC_Trans_Start_Type_Application_Complete,
	MframeC_Trans_Start_Type_Application_Partial,
	MframeC_Trans_Start_Type_Not_Started
	} MframeT_App_Start_Type;

/*======================================================================================================*/
/* Data Structures																						*/
/*======================================================================================================*/

/********************************************************************************************************/
/* The following data structures are populated by the mainframe definition object						*/
/********************************************************************************************************/

/* Benchmark information associated with each mainframe. All this is static data						*/
typedef struct
	{
	char* 				name;								/* Name of the benchmark 					*/
	double				value;								/* Value corresponding to it 				*/
	} MframeT_Benchmark;


/* Mainrfame configuration information. All this is static data.										*/
typedef struct
	{
	char*				model_name;							/* Mainframe Model 							*/
	int					num_cp;								/* Number of Central Processors 			*/
	int					num_sap;							/* Number of System Assist Processors 		*/
	int					num_icf;							/* Number of Integrated Coupling Facility 	*/
															/* processors								*/
	int					num_ifl;							/* Number of Integrated Facility for Linux 	*/
															/* processors 								*/
	int					num_zaap;							/* Number of zSeries Application Assist 	*/
															/* Processors 								*/
	int					num_ce;								/* Number of Cryptographic Elements 		*/
	int					num_sti;							/* Number of Self-timed interfaces 			*/
	double				memory;								/* Memory 									*/	
	double				srm_const;							/* SRM Constant 							*/
	List*				bmark_lptr;							/* List of all the benchmarks associated 	*/
															/* with this machine 						*/
	} MframeT_Mframe;


/* Report class information. All this is static data													*/
typedef struct
	{
	char*				name;								/* Name of the report class 				*/
	List*				wkld_lptr;							/* List of workloads part of this report 	*/
	} MframeT_Report_Class;


/* Performance Goal information. All this is static data												*/
typedef struct 
	{
	int						period;							/* Index for the period of for this SCP		*/
	int						type;							/* Type of goal 							*/
	double					response_time;					/* Value for response time goal 			*/
	double					velocity;						/* Value for velocity goal 					*/
	double					trans_meeting_goal_percent;		/* % of transactions meeting the goal 		*/
	double 					duration;						/* Duration for this period					*/
	int						importance;						/* Business importance associated with this */
															/* period									*/
															/* will be a multiple of 100.				*/
	
	} MframeT_Perf_Goal;
	

/* Resource Group information. All this is static data													*/
typedef struct
	{
	double				min_su;								/* Min. service units to be allocated 		*/
	double				max_su;								/* Max. service units to be allocated 		*/
	} MframeT_Resource_Group;


/* Service Class Definition. All this is static data													*/
typedef struct
	{
	char*					name;							/* Name of the service class 				*/
	MframeT_Perf_Goal**		perf_goal_ptr_arr;				/* Array of Performance Goals associated  	*/
															/* with this Service Class					*/
	int         			perf_goal_ptr_arr_size;			/* Size of the array						*/
	MframeT_Resource_Group*	res_grp_ptr;					/* Resource Group associated with this 		*/
															/* Service Class							*/	
	} MframeT_Svc_Class;


/* Workload Information. All this is static data														*/		
typedef struct
	{
	char*					name;							/* Name of the workload 					*/
	char*					measured_system;				/* System on which workload was measured 	*/
	char*					benchmark;						/* Benchmark used  							*/
	OmsT_Dist_Handle		process_time_dist_hndl;			/* Processing time distribution 			*/
	
#ifdef NOT_USED_FOR_PHASE1	
	OmsT_Dist_Handle		io_size_dist_hndl;				/* Distribution for size of each I/O(bytes)	*/
#endif
	
	OmsT_Dist_Handle		num_io_dist_hndl;				/* Number of I/Os distribution 				*/
	OmsT_Dist_Handle		io_resp_time_dist_hndl;			/* Distribution for the IO response time in	*/
															/* seconds on per IO basis					*/	
	OmsT_Dist_Handle		aux_pg_fault_dist_hndl;			/* Number of Aux page faults distribution 	*/
	OmsT_Dist_Handle		aux_shared_pg_fault_dist_hndl;	/* Number of Aux shared page faults 		*/
															/* distribution								*/
	OmsT_Dist_Handle		exp_pg_fault_dist_hndl;			/* Number of Exp page faults distribution 	*/
	OmsT_Dist_Handle		exp_shared_pg_fault_dist_hndl;	/* Number of Exp shared page faults 		*/
															/* distribution								*/	
	OmsT_Dist_Handle		central_mem_dist_hndl;			/* Central mem used distribution 			*/
	OmsT_Dist_Handle		exp_mem_dist_hndl;				/* Expanded mem used distribution 			*/	
	OmsT_Dist_Handle		zaap_process_time_dist_hndl;	/* zAAP Processing time distribution 		*/

	} MframeT_Wkld;

	
typedef struct
	{
	int						tot_trans_over;					/* Total number of transactions that are	*/
															/* over.									*/
	int						trans_meeting_goal_over;		/* Number of transactions that are over and	*/
															/* are meeting the goal 					*/
	double					pi;								/* Average value of the PI					*/
	double					su_used;						/* Number of Service Units used				*/	
	double					zaap_su_used;					/* Number of zAAP Service Units used		*/	
	
	/****************************************************************************************************/
	/* The following information is to keep track of the memory.										*/
	/****************************************************************************************************/
	double					cen_mem_used_per_period;		/* Central memory used per period			*/
	double					exp_mem_used_per_period;		/* Expanded memory used per period			*/

	/****************************************************************************************************/
	/* The following is used to keep track of utilization stats											*/
	/****************************************************************************************************/
	double					curr_util_per_period;			/* Current value of util per period. 	 	*/
	double					zaap_curr_util_per_period;		/* Current value of zAAP util per period.   */
	
	/****************************************************************************************************/
	/* The following are the statictic handles on per period basis										*/
	/****************************************************************************************************/
	OmsT_Dim_Stat_Handle	aux_hard_pg_fault_pp_shndl;
	OmsT_Dim_Stat_Handle	exp_hard_pg_fault_pp_shndl;
	OmsT_Dim_Stat_Handle	exp_mem_pp_shndl;
	OmsT_Dim_Stat_Handle	cen_mem_pp_shndl;
	OmsT_Dim_Stat_Handle	io_time_pp_shndl;
	OmsT_Dim_Stat_Handle	proc_time_pp_shndl;
	OmsT_Dim_Stat_Handle	proc_q_time_pp_shndl;
	OmsT_Dim_Stat_Handle	proc_util_pp_shndl;
	OmsT_Dim_Stat_Handle	completion_time_pp_shndl;
	OmsT_Dim_Stat_Handle	trans_rejected_pp_shndl;
	OmsT_Dim_Stat_Handle	trans_completed_pp_shndl;
	OmsT_Dim_Stat_Handle	trans_created_pp_shndl;
	OmsT_Dim_Stat_Handle	pi_pp_shndl;	
	OmsT_Dim_Stat_Handle	velocity_pp_shndl;	
	OmsT_Dim_Stat_Handle	su_pp_shndl;	

	/* The following are zAAP based statistic handles on a per period basis								*/
	OmsT_Dim_Stat_Handle	zaap_proc_time_pp_shndl;
	OmsT_Dim_Stat_Handle	zaap_proc_q_time_pp_shndl;
	OmsT_Dim_Stat_Handle	zaap_proc_util_pp_shndl;
	OmsT_Dim_Stat_Handle	zaap_su_pp_shndl;	
	
	} MframeT_Svc_Per_Period;

/********************************************************************************************************/
/* The following data structures are populated by the mainframe node									*/
/********************************************************************************************************/
struct MframeT_LPAR;
struct MframeT_Svc_Class_Period;
struct MframeT_Wkld_Instance;
struct MframeT_Thread;
struct MframeT_PCP;
struct MframeT_PzAAP;
struct MframeT_Trans;
	
/* Cluster Configuration. All this is static data														*/
typedef struct
	{
	char*					name;							/* Name of the cluster 						*/
	MframeT_Mframe*			mframe_ptr;						/* Pointer to the mainframe whose clusters 	*/
															/* are being formed 						*/
	struct MframeT_LPAR**	lpar_ptr_arr;	
	int						lpar_ptr_arr_size;
	
	Boolean					ird_enabled;					/* If IRD should kick in or not				*/
	double					ird_interval;					/* How often should this be done (in sec.)	*/
	Boolean					collect_wkld_report;			/* Boolean to see if the wkld report needs 	*/
															/* to be collected or not					*/
	int						proc_selec_scheme;				/* This can be Round Robin or First 		*/
															/* Available								*/
	
	/****************************************************************************************************/
	/* The following information is to keep track of the memory.										*/
	/****************************************************************************************************/
	double					cen_mem_used;					/* Central memory used 						*/
	double					exp_mem_used;					/* Expanded memory used 					*/
	
	/****************************************************************************************************/
	/* The following is used to keep track of utilization stats											*/
	/****************************************************************************************************/
	double					curr_util;						/* Current value of util. It will be a 		*/
															/* multiple of 100.							*/
	double					zaap_curr_util;					/* Current value of zAAP util. It will be a	*/
															/* multiple of 100.							*/

	
	/****************************************************************************************************/
	/* The following are the statictic handles															*/
	/****************************************************************************************************/
	Stathandle	aux_hard_pg_fault_shndl;
	Stathandle	exp_hard_pg_fault_shndl;	
	Stathandle	exp_mem_shndl;
	Stathandle	cen_mem_shndl;
	Stathandle	io_time_shndl;
	Stathandle	proc_time_shndl;
	Stathandle	proc_q_time_shndl;
	Stathandle	proc_util_shndl;
	Stathandle	trans_rejected_shndl;
	Stathandle	trans_completed_shndl;
	Stathandle	trans_created_shndl;
	
	/* The following are zAAP based statistic handles on a per cluster basis.							*/
	Stathandle	zaap_proc_time_shndl;
	Stathandle	zaap_proc_q_time_shndl;
	Stathandle	zaap_proc_util_shndl;

	} MframeT_Cluster;


/* LPAR Configuration Information. All this is static data other than "num_lcp" and "weight"			*/
typedef struct MframeT_LPAR
	{
	char*					name;							/* Name of the LPAR 						*/
	char*					cluster_name;					/* Name of the cluster to which it belongs 	*/
	char*					oper_sys;						/* Operating system running 				*/
	int						num_lcp;						/* Number of Logical Central Processors 	*/
	int						oper_mode;						/* Mode of operation - Compatibility, Goal  */
															/* Mode or CF								*/
	OmsT_Dist_Handle		pg_process_time_dist_hndl;		/* Paging processing time distribution 		*/
	OmsT_Dist_Handle		pg_count_dist_hndl;				/* Number of pages being read distribution 	*/
	double	   				weight;							/* Initial CP weight of the LPAR			*/		
	double					pg_size;						/* Size of the page 						*/
	double					aux_hard_fault_percent;			/* Aux hard page fault percentage 			*/
	double					exp_hard_fault_percent;			/* Exp hard page fault percentage 			*/
	double					io_access_time;					/* Access time for I/O 						*/
	double					io_transfer_rate;				/* Transfer rate in bytes per sec 			*/
	Boolean				  	capping_used;					/* Capping for LPAR. Specifies whether it 	*/
															/* is used or not							*/
	Boolean					cp_type;						/* CP Type - Shared or Dedicated 			*/
	List*					wkld_grp_lptr;					/* List of workload groups that run on this */
															/* LPAR										*/
	MframeT_Cluster*		cluster_ptr;					/* Pointer to the encapsulating cluster 	*/
	struct MframeT_PCP**	pcp_ptr_arr;					/* Array of dedicated PCPs. This will be	*/
															/* OPC_NIL in case the LPAR has shared PCPs	*/
	int						next_pcp_to_be_used;			/* This is the index of the next PCP that   */
															/* will be used for assigning the LCP. It 	*/
															/* only be used in case of dedicated PCP 	*/
															/* the state variable to shred PCP will be 	*/
															/* used.									*/		

	/* zAAP related attributes on the LPAR.																*/
	int						num_lzaap;						/* Number of Logical zAAP Processors	 	*/
	Boolean					zaap_type;						/* zAAP Type - Shared or Dedicated 			*/
	double	   				zaap_weight;					/* Initial zAAP weight of the LPAR			*/		
	Boolean					zaap_ifa_crossover;				/* Specify if the zAAP eligible part can 	*/
															/* run on CPs and zAAPs 					*/
	Boolean					zaap_honor_priority;			/* Determine whether priorities are honored */
															/* when zAAP work is running on general 	*/
															/* purpose CPs.								*/
	struct MframeT_PzAAP**	pzaap_ptr_arr;					/* Array of dedicated PzAAPs. This will be	*/
															/* OPC_NIL when the LPAR has shared PzAAPs	*/
	int						next_pzaap_to_be_used;			/* This is the index of the next PzAAP that	*/
															/* will be used for assigning the LzAAP. It	*/
															/* only be used in case of dedicated PzAAP.	*/
															/* In the case of a shared PzAAP, the state */
															/* variable to shred PCP will be used.		*/		
		
	/****************************************************************************************************/
	/* Following is the dynamic information that is maintained on per LPAR basis						*/
	/****************************************************************************************************/
	
	List*					thread_lptr;   					/* Sorted list of threads of workload 		*/
															/* instances running on this LPAR 			*/
															/* Threads are added upon the start of the 	*/
	                                                        /* transaction and are removed once they 	*/
	                                                        /* are assigned to an LCP or are on hold	*/
	                                                        /* because of partial processing			*/
	List*					zaap_thread_lptr;				/* Sorted list of threads of workload 		*/
															/* instances running on this LPAR 			*/
															/* Threads are added upon the start of the 	*/
	                                                        /* transaction and are removed once they 	*/
	                                                        /* are assigned to an LzAAP or are on hold	*/
	                                                        /* because of partial processing			*/

	List*					lcp_lptr;						/* List of Logical Partitions in this LPAR 	*/
															/* Added in the beginning of the simulation */
															/* in the first place. They can be added or */
															/* removed depending on IRD. 				*/

	List*					lzaap_lptr;						/* List of Logical zAAPs in this LPAR. They	*/
															/* are added at the beginning of the 		*/
															/* simulation 								*/
	
	double					weight_pcent;					/* Weight Percentage 						*/
	double					zaap_weight_pcent;				/* zAAP Weight Percentage - From the z9 and	*/
															/* z890 onwards, zAAPs use a separate 		*/
															/* weighting system. As for older systems, 	*/
															/* the zAAPs just use the lpar weight	 	*/
	double					target;							/* Target LPAR 								*/
	double					zaap_target;					/* Target LPAR for zAAP						*/
	
	/****************************************************************************************************/
	/* The following information is to keep track of the memory.										*/
	/****************************************************************************************************/
	double					cen_mem_used;					/* Central memory used 						*/
	double					exp_mem_used;					/* Expanded memory used 					*/

	/****************************************************************************************************/
	/* The following is used to keep track of utilization stats											*/
	/****************************************************************************************************/
	double					curr_util;						/* Current value of util. It will be a 		*/
															/* multiple of 100.							*/
	double					zaap_curr_util;					/* Current value of LPAR zAAP util. It will */
															/* be a multiple of 100.					*/
	
	/****************************************************************************************************/
	/* The following are the statictic handles															*/
	/****************************************************************************************************/
	OmsT_Dim_Stat_Handle	aux_hard_pg_fault_shndl;
	OmsT_Dim_Stat_Handle	exp_hard_pg_fault_shndl;
	OmsT_Dim_Stat_Handle	exp_mem_shndl;
	OmsT_Dim_Stat_Handle	cen_mem_shndl;
	OmsT_Dim_Stat_Handle	io_time_shndl;
	OmsT_Dim_Stat_Handle	proc_time_shndl;
	OmsT_Dim_Stat_Handle	proc_q_time_shndl;
	OmsT_Dim_Stat_Handle	proc_util_shndl;
	OmsT_Dim_Stat_Handle	trans_rejected_shndl;
	OmsT_Dim_Stat_Handle	trans_completed_shndl;
	OmsT_Dim_Stat_Handle	trans_created_shndl;
	OmsT_Dim_Stat_Handle	weight_shndl;
	OmsT_Dim_Stat_Handle	lcp_shndl;	

	/* The following are zAAP based statistic handles on a per LPAR basis.								*/
	OmsT_Dim_Stat_Handle	zaap_proc_time_shndl;
	OmsT_Dim_Stat_Handle	zaap_proc_q_time_shndl;
	OmsT_Dim_Stat_Handle	zaap_proc_util_shndl;
	OmsT_Dim_Stat_Handle	zaap_weight_shndl;
	OmsT_Dim_Stat_Handle	lzaap_shndl;	

	} MframeT_LPAR;


/* Workload Group. It contains a list of all the service class periods. All this data is static			*/	
typedef struct
	{
	char*					name;							/* Name of the workload group 				*/
	struct MframeT_Svc_Class_Period**	scp_ptr_arr;		/* Array of service class periods within 	*/
															/* this workload group 						*/
	int						scp_ptr_arr_size;				/* Size of the array 						*/
	MframeT_LPAR*			lpar_ptr;						/* Pointer to the LPAR under which this 	*/
															/* wkld is running 							*/
	
	/****************************************************************************************************/
	/* The following information is to keep track of the memory.										*/
	/****************************************************************************************************/
	double					cen_mem_used;					/* Central memory used 						*/
	double					exp_mem_used;					/* Expanded memory used 					*/
	
	/****************************************************************************************************/
	/* The following is used to keep track of utilization stats											*/
	/****************************************************************************************************/
	double					curr_util;						/* Current value of util. It will be a 		*/
															/* multiple of 100.							*/
	double					zaap_curr_util;					/* Current value of zAAP utilization. It 	*/
															/* will be a multiple of 100.				*/
	
	/****************************************************************************************************/
	/* The following are the statictic handles															*/
	/****************************************************************************************************/
	OmsT_Dim_Stat_Handle	aux_hard_pg_fault_shndl;
	OmsT_Dim_Stat_Handle	exp_hard_pg_fault_shndl;
	OmsT_Dim_Stat_Handle	exp_mem_shndl;
	OmsT_Dim_Stat_Handle	cen_mem_shndl;
	OmsT_Dim_Stat_Handle	io_time_shndl;
	OmsT_Dim_Stat_Handle	proc_time_shndl;
	OmsT_Dim_Stat_Handle	proc_q_time_shndl;
	OmsT_Dim_Stat_Handle	proc_util_shndl;
	OmsT_Dim_Stat_Handle	trans_rejected_shndl;
	OmsT_Dim_Stat_Handle	trans_completed_shndl;
	OmsT_Dim_Stat_Handle	trans_created_shndl;

	/* The following are zAAP based statistic handles on a per workload group basis.					*/
	OmsT_Dim_Stat_Handle	zaap_proc_time_shndl;
	OmsT_Dim_Stat_Handle	zaap_proc_q_time_shndl;
	OmsT_Dim_Stat_Handle	zaap_proc_util_shndl;
	
	} MframeT_Wkld_Grp;


/* Service Class Period. It contains a list of workloads that are part of the service class. All this 	*/
/* data is static																						*/
typedef struct MframeT_Svc_Class_Period
	{
	MframeT_Svc_Class*		svc_class_ptr;					/* Service Class 							*/
	struct MframeT_Wkld_Instance** wins_ptr_arr;			/* Array of all the workloads as part of 	*/
															/* this Service Class 						*/
	MframeT_Svc_Per_Period** svc_pp_ptr_arr;						/* Per Period information and statistics	*/
	int						wins_ptr_arr_size;				/* Size of the array 						*/
	MframeT_Wkld_Grp*		wgrp_ptr;						/* Pointer to the workload group to which 	*/
															/* this SCP belongs 						*/
	
	int						tot_trans_over;					/* Total number of transactions that are	*/
															/* over.									*/
	int						trans_meeting_goal_over;		/* Number of transactions that are over and	*/
															/* are meeting the goal 					*/
	double					su_used;						/* Number of Service Units used	under CPs	*/	
	double					zaap_su_used;					/* Number of Service Units used under zAAPs	*/	
	int						rcv_svc_period_number;			/* This is the receiver service class 		*/
															/* period number that is used if IRD is 	*/
															/* enabled.									*/
	int						donor_svc_period_number;		/* This is the donor service class period	*/
															/* number that is used if IRD is enabled.	*/	
	/****************************************************************************************************/
	/* The following information is to keep track of the memory.										*/
	/****************************************************************************************************/
	double					cen_mem_used;					/* Central memory used 						*/
	double					exp_mem_used;					/* Expanded memory used 					*/
	
	
	/****************************************************************************************************/
	/* The following is used to keep track of utilization stats											*/
	/****************************************************************************************************/
	double					curr_util;						/* Current value of util. It will be a 		*/
															/* multiple of 100.							*/
	double					zaap_curr_util;					/* Current value of zAAP utilization. It 	*/
															/* will be a multiple of 100.				*/
	
	/****************************************************************************************************/
	/* The following are the statictic handles for the entire service class								*/
	/****************************************************************************************************/
	OmsT_Dim_Stat_Handle	aux_hard_pg_fault_shndl;
	OmsT_Dim_Stat_Handle	exp_hard_pg_fault_shndl;
	OmsT_Dim_Stat_Handle	exp_mem_shndl;
	OmsT_Dim_Stat_Handle	cen_mem_shndl;
	OmsT_Dim_Stat_Handle	io_time_shndl;
	OmsT_Dim_Stat_Handle	proc_time_shndl;
	OmsT_Dim_Stat_Handle	proc_q_time_shndl;
	OmsT_Dim_Stat_Handle	proc_util_shndl;
	OmsT_Dim_Stat_Handle	completion_time_shndl;
	OmsT_Dim_Stat_Handle	trans_rejected_shndl;
	OmsT_Dim_Stat_Handle	trans_completed_shndl;
	OmsT_Dim_Stat_Handle	trans_created_shndl;
	OmsT_Dim_Stat_Handle	pi_shndl;	
	OmsT_Dim_Stat_Handle	velocity_shndl;	
	OmsT_Dim_Stat_Handle	su_shndl;	

	/* The following are zAAP based statistic handles on a per service class basis.						*/
	OmsT_Dim_Stat_Handle	zaap_su_shndl;
	OmsT_Dim_Stat_Handle	zaap_proc_time_shndl;
	OmsT_Dim_Stat_Handle	zaap_proc_q_time_shndl;
	OmsT_Dim_Stat_Handle	zaap_proc_util_shndl;
	
	} MframeT_Svc_Class_Period;


/* Workload Instance of a particular LPAR configuration.	All this is static data other than 			*/
/* "num_trans_left" and "List of trans"																	*/
typedef struct MframeT_Wkld_Instance
	{
	MframeT_Wkld*			wkld_ptr;						/* Workload 								*/
	OmsT_Dist_Handle		tps_dist_hndl;					/* Distribution for transactions per sec.  	*/
	OmsT_Dist_Handle		num_threads_dist_hndl;			/* Number of threads distribution for each 	*/
															/* workload transaction 					*/
	Prohandle				cluster_pro_hndl;				/* Process handle of the cluster			*/
	int						curr_trans_index;				/* Used to provide transaction IDs			*/
	List*					trans_lptr;						/* List of transactions. A trans will be 	*/
															/* added to it when it 						*/
															/* starts and will be removed from it once 	*/
															/* it ends. The list will never be destroyed*/
	int						num_trans_left;					/* Init. to total number of transactions 	*/
															/* for this workload 						*/
	int						num_trans_completed;			/* Number of trans. that have completed		*/
	int						num_trans_rejected;				/* Number of trans. that are rejected		*/
	int						num_trans_compl_goal;			/* Number of trans. completed that have met	*/
															/* the goal requirements					*/
	MframeT_Svc_Class_Period*	scp_ptr;					/* Pointer to the SCP to which this wkld 	*/
															/* instance belong 							*/
	double					start_time;						/* Start time for the transactions of the 	*/
															/* workload 								*/
	double					duration;						/* Duration of this workload 				*/
	int						max_parallel_trans;				/* Max. number of trans that can be 		*/
															/* processed parallely						*/
	int						trans_limit_policy;				/* Either the trans can be Queued or Reject	*/
	List*					queued_trans_lptr;				/* List of queued transactions				*/
	double                  bmark_factor;                   /* Normalizing factor for the workload. 	*/
															/* Since the machine on which the workload 	*/
															/* is measured is different from this one,  */
                                                        	/* this factor normalizes the load for this */
															/* machine 									*/
	
	/****************************************************************************************************/
	/* The following is used to keep track of the number of IOs and page faults as depending upon the	*/
	/* number of threads and values for the transactions, they can be in fractions. We keep track of 	*/
	/* remainder for each thread and add them up and assign to the next thread when the value is > 1	*/
	/****************************************************************************************************/
	double					num_io_rem;						/* Remainder value for number of IOs		*/
	double					aux_pg_fault_rem;				/* Remainder value for number of AUX faults	*/
	double					exp_pg_fault_rem;				/* Remainder value for number of EXP faults	*/
	
	
	/****************************************************************************************************/
	/* The following information is to keep track of the goals, i.e. if they are being met or not and 	*/
	/* also for stat collection purposes																*/
	/****************************************************************************************************/
	double					avg_resp_time;					/* Avg. Response time for the transaction 	*/
	double					avg_io_resp_time;				/* Avg. IO Resp time for the transaction	*/
	double					avg_proc_q_time;				/* Avg. Processor Queue Time				*/	
	double					avg_proc_time;					/* Avg. Processor Time						*/
	double					avg_zaap_proc_time;				/* Avg. zAAP Processing Time				*/
	double					avg_aux_pg_fault;				/* Avg. Aux. Page Faults for the trans		*/
	double					avg_exp_pg_fault;				/* Avg. Exp. Page Faults for the trans		*/
	double					avg_cen_mem_used;				/* Avg. Central Memory Used					*/
	double					avg_exp_mem_used;				/* Avg. Expanded Memory Used				*/
	double					avg_velocity;					/* Avg. Velocity for the transaction 		*/

	/****************************************************************************************************/
	/* The following information is to keep track of the memory.										*/
	/****************************************************************************************************/
	double					cen_mem_used;					/* Central memory used 						*/
	double					exp_mem_used;					/* Expanded memory used 					*/
	
	/****************************************************************************************************/
	/* The following is used to keep track of utilization stats											*/
	/****************************************************************************************************/
	double					curr_util;						/* Current value of util. It will be a 		*/
															/* multiple of 100.							*/
	double					zaap_curr_util;					/* Current value of zAAP util. It will be a	*/
															/* multiple of 100.							*/
	
	/****************************************************************************************************/
	/* The following are the statictic handles															*/
	/****************************************************************************************************/
	OmsT_Dim_Stat_Handle	aux_hard_pg_fault_shndl;
	OmsT_Dim_Stat_Handle	exp_hard_pg_fault_shndl;
	OmsT_Dim_Stat_Handle	exp_mem_shndl;
	OmsT_Dim_Stat_Handle	cen_mem_shndl;
	OmsT_Dim_Stat_Handle	io_time_shndl;
	OmsT_Dim_Stat_Handle	proc_time_shndl;
	OmsT_Dim_Stat_Handle	proc_q_time_shndl;
	OmsT_Dim_Stat_Handle	proc_util_shndl;
	OmsT_Dim_Stat_Handle	completion_time_shndl;
	OmsT_Dim_Stat_Handle	trans_rejected_shndl;
	OmsT_Dim_Stat_Handle	trans_completed_shndl;
	OmsT_Dim_Stat_Handle	trans_created_shndl;
	OmsT_Dim_Stat_Handle	velocity_shndl;	

	/* The following are the zAAP statistic handles on a per workload instance basis.					*/
	OmsT_Dim_Stat_Handle	zaap_proc_time_shndl;
	OmsT_Dim_Stat_Handle	zaap_proc_q_time_shndl;
	OmsT_Dim_Stat_Handle	zaap_proc_util_shndl;

	} MframeT_Wkld_Instance;

/* Data for the workload transaction.																	*/
typedef struct MframeT_Trans
	{
	int						id;								/* ID of the transaction					*/
	struct MframeT_Thread**	thread_ptr_arr;					/* Array of threads for the this trans 		*/
	int						thread_ptr_arr_size;			/* Size of the array 						*/	
	MframeT_Wkld_Instance*	wins_ptr;						/* Cross reference to the wins				*/
	
	/****************************************************************************************************/
	/* The following information is used for the application, i.e. when the transaction is started by 	*/
 	/* the application																					*/	
	/****************************************************************************************************/
	Boolean					aborted;						/* Check to see if trans is aborted or not	*/
	int						start_type;						/* Check to see if the transaction has 		*/
															/* or not and if started, then by whom?		*/
	List*					app_info_lptr;					/* List of application info pointers. We 	*/
															/* need a list because of partial processing*/
	double					percent_to_be_completed;		/* % of transaction to be completed			*/		
															/* It will be set to 100% in case other than*/
															/* partial processing						*/
	Boolean					premature_close_rcvd;			/* It is possible in case of ACE for mframe	*/
															/* to receive a CLOSE command before the 	*/
															/* transaction has actually completed. In 	*/
															/* such cases, the transaction will be 		*/
															/* closed and memory released when it is 	*/
															/* completed								*/	
	double					duration_under_current_scp;		/* This is the duration in terms of service */
															/* units that has been consumed by this 	*/
															/* transaction in the current service class	*/
															/* period.									*/
	int						current_scp_number;				/* This is the period number of the service */
															/* class period that this transaction is 	*/
															/* currently under.							*/
	/****************************************************************************************************/
	/* The following is used for stat data collection													*/
	/****************************************************************************************************/
	double					start_time;						/* Start time of the current transaction - 	*/
															/* upon creation of threads 				*/
	double					proc_time;						/* Processing Time spent by the current 	*/
															/* transaction								*/
	double					proc_q_time;					/* Processor Queue Time spent by the 		*/
															/* current transaction						*/
	double					zaap_proc_time;					/* zAAP Processing Time spent by the	 	*/
															/* current transaction						*/
	double					zaap_proc_q_time;				/* zAAP Processor Queue Time spent by the 	*/
															/* current transaction						*/
	double					io_time;						/* I/O Time spent by the current trans		*/
	int						num_aux_pg_fault;				/* Number of hard aux. page faults for 		*/
															/* current trans							*/
	int						num_exp_pg_fault;				/* Number of hard exp. page faults for 		*/
															/* current trans							*/
	double					cen_mem_used;					/* Central memory used by current trans		*/
	double					exp_mem_used;					/* Expanded memory used by current trans	*/
	} MframeT_Trans;



/* Workload transaction application data																*/
typedef struct
	{
	Prohandle				calling_proc;					/* Process handle of the calling proceure	*/
	void*					app_data;						/* App data - used by app only				*/
	Evhandle				ev_hndl;						/* Handle of the event when the calling 	*/
															/* proc was notified that the transaction 	*/
															/* is complete. We need to keep it in case	*/
															/* the trans is aborted before app knows 	*/
															/* that the trans is done and then we need 	*/
															/* to cancel the event						*/	
	double					percent_compl;					/* Percentage of transaction completed		*/
	} MframeT_App_Info;


/* Data for the current workload transaction's thread. All this data is static other than started and 	*/
/* over and event list but the struc. itself is dynamic													*/	
typedef struct MframeT_Thread
	{
	double					central_mem;					/* Central mem used  						*/
	double					exp_mem;						/* Expanded mem used 						*/
	double					proc_wait_start_time;			/* Start of the wait time till processing 	*/
															/* is done									*/
	double					zaap_proc_wait_start_time;		/* Start of the wait time till zAAP 		*/
															/* processing is done						*/
	double					io_access_time;					/* I/O Access time in case An Aux. Hard Pg 	*/
															/* Fault occurs 							*/
	List*					ev_lptr;						/* List of events that will take place	 	*/					
	Boolean					started;						/* TRUE indiactes that the thread has 		*/
															/* started - upon assignment to LCP 		*/
	Boolean					over;							/* TRUE indicates that the thread has 		*/
	                                                        /* completed                                */
	double					tot_time;						/* Total time that is required by this 		*/
															/* thread. This will be sum of processing &	*/
															/* IO events if info for them is available	*/
	double					time_compl;						/* Time completed by the thread				*/
	int						num_pause_ev;					/* Number of Pause Events					*/
	double 					last_partial_compl_percent;		/* Last partial completed percentage		*/
	MframeT_Trans*			trans_ptr;						/* Pointer to the transaction to which this	*/
															/* thread belongs 							*/
	} MframeT_Thread;


/* Event structure for the threads																		*/	
typedef struct
	{
	int						type;							/* Processing (general or zAAP), IO or 		*/
															/* Memory Access 							*/
	double					rel_time;						/* Relative time of occurence of the event 	*/
	double					duration;						/* Duration of event left 					*/
	Boolean					started;						/* TRUE indiactes that event has started 	*/
	Boolean					over;							/* TRUE indicates that event has completed 	*/
	} MframeT_Event;


/* Data structure for the Logical Central Processor for the LPAR										*/
typedef struct
	{
	int						id;								/* Index of the LCP within this LPAR 		*/
	int						num_dispatch;					/* Number of times this LCP has been 		*/
															/* dispatched to a PCP 						*/	
	double					dpi;							/* Dispatching Priority Index for this LCP 	*/
	double					target_pcent;					/* Target LCP Percentage					*/
	MframeT_LPAR*			lpar_ptr;						/* Pointer to the LAPR to which this LCP 	*/
															/* belongs									*/			
	MframeT_Thread*			thread_ptr;						/* Pointer to the currently running thread  */
															/* on this LCP								*/
	Boolean					to_be_removed;					/* Will be set to TRUE when it has to be 	*/
															/* removed as decied by the IRD 			*/
	
	} MframeT_LCP;


/* Data structure for the Physical Central Processor for the LPAR										*/
typedef struct MframeT_PCP
	{
	int						id;								/* ID of the Physical General CP 			*/	
	int						state;							/* Current state of the General CP			*/
	double					time_slice;						/* Current value of the time slice 			*/
	MframeT_LCP*			lcp_ptr;						/* Current LCP being worked on 				*/
	
	OmsT_Dim_Stat_Handle	proc_time_shndl;				/* Processing Time Stathandle				*/
	OmsT_Dim_Stat_Handle	proc_util_shndl;				/* Processor Utilization Stathandle			*/	
	} MframeT_PCP;

/* Data structure for the Logical zSeries Application Assist Processor for the LPAR						*/
typedef struct
	{
	int						id;								/* Index of the LzaaP within this LPAR 		*/
	int						num_dispatch;					/* Number of times this LzaaP has been 		*/
															/* dispatched to a PzAAP					*/	
	double					dpi;							/* Dispatching Priority Index for the LzAAP	*/
	double					target_pcent;					/* Target LzAAP Percentage					*/
	MframeT_LPAR*			lpar_ptr;						/* Pointer to the LPAR to which this LzAAP 	*/
															/* belongs									*/			
	MframeT_Thread*			thread_ptr;						/* Pointer to the currently running thread  */
															/* on this LzAAP							*/
	} MframeT_LzAAP;

/* Data structure for the Physical zSeries Application Assist Processor for the LPAR					*/
typedef struct MframeT_PzAAP
	{
	int						id;								/* ID of the Physical zAAP processor 		*/	
	int						state;							/* Current state of the CP 					*/
	double					time_slice;						/* Current value of the time slice 			*/
	MframeT_LzAAP*			lzaap_ptr;						/* Current LzAAP being worked on			*/
	
	OmsT_Dim_Stat_Handle	zaap_proc_time_shndl;			/* Processing Time Stathandle				*/
	OmsT_Dim_Stat_Handle	zaap_proc_util_shndl;			/* Processor Utilization Stathandle			*/	
	} MframeT_PzAAP;


/* Data srructure used to pass ICI information when a thread completes an event. A structure is used	*/
/* so that only one call is made to op_ici_attr_get rather than more									*/
typedef struct
	{
	MframeT_Thread*		thread_ptr;
	MframeT_LPAR*		lpar_ptr;
	MframeT_PCP*		pcp_ptr;
	MframeT_PzAAP*		pzaap_ptr;
	} MframeT_Thread_ICI;


#if defined (__cplusplus)
} /* end of 'extern "C" {'																				*/
#endif

/* End if for protection against multiple includes. 													*/
#endif /* _MFRAME_H_INCLUDED_ */

