/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/gna_ace_api.h (10476 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/* gna_ace_api.h: Definitions and declarations	    */
/* for supporting ACE integration with the generic	*/
/* network application (GNA) models.				*/

/****************************************/
/*		Copyright (c) 1986-2008			*/
/*	   by OPNET Technologies, Inc.		*/
/*		(A Delaware Corporation)		*/
/*	3400 International Drive,  N.W.		*/
/*		Washington, D.C., U.S.A.		*/
/*		   All Rights Reserved.			*/
/****************************************/

#ifndef _gna_ace_api_h_
#define _gna_ace_api_h_

/***** Include files *****/
#include <opnet.h>
#include <atc.h>
#include <oms_qm.h>
#include <gna_sup_lib.h>
#include <oms_dist_support.h>

#if defined (__cplusplus)
extern "C" {
#endif

/***** Symbolic constants *****/
#define		GnaC_ACE_Final_Response				-127
#define		GnaC_ACE_Trace_Complete				-128
#define 	GnaC_ACE_Abort                     	-83

/*** Feedback Setting Macro Definitions ***/
#define 	GNA_ACE_MACRO_BIT_GET(x,p)			((x>>p)&1)
#define 	GNA_ACE_MACRO_BIT_SET(x,p)			((1<<p)|x)
#define 	GNA_ACE_MACRO_BIT_UNSET(x,p)		(x&(~(1<<p)))

/*** Feedback Bits ***/
#define		GNAC_ACE_FINAL_RESPONSE_BIT			0
#define		GNAC_ACE_TRACE_COMPLETE_BIT			1
#define		GNAC_ACE_APP_TRACK_BIT			    2

/** Enumerated Constants **/
/** GnaT_Ace_FIle_Type: represents the type of ACE file -     **/
/** captured ACE file or ACE Whiteboard model                 **/
typedef enum
    {
	GnaC_Trace_File_Type_ACE,
	GnaC_Trace_File_Type_AED
	} GnaT_Trace_File_Type;

/** GnaT_Ace_Stat_Type: represents the type of stat - Local   **/
/** or Global                                                 **/
typedef enum
    {
	GnaC_Ace_Stat_Type_Local,
	GnaC_Ace_Stat_Type_Global
	} GnaT_Ace_Stat_Type;

/** GnaT_Ace_Stat_Collection_Mode: represents the mode in which **/
/** the stat is collected                                       **/
typedef enum
    {
	GnaC_Ace_Stat_Collection_Mode_All_Values,
	GnaC_Ace_Stat_Collection_Mode_Sum_Time,
	GnaC_Ace_Stat_Collection_Mode_Sample_Mean,
	GnaC_Ace_Stat_Collection_Mode_Time_Average,
	GnaC_Ace_Stat_Collection_Mode_Sum
    } GnaT_Ace_Stat_Collection_Mode;

/** Structures **/

/* Type Definition */

/* Forward Declarations */
typedef  struct  ApsT_AppRun									ApsT_AppRun;	
typedef  struct _GnaT_Ace_Sim_Info_Shell*						GnaT_Ace_Sim_Handle;
typedef  struct _GnaT_Ace_AppRun_Node_Info*						GnaT_Ace_AppRun_Node_Handle;
typedef  struct _GnaT_Ace_Conn_Info_Shell* 						GnaT_Ace_Conn_Handle;
typedef  struct _GnaT_Ace_AppRun_Server_Job_Info_Shell* 		GnaT_Ace_AppRun_Server_Job_Handle;

typedef struct ApsT_Server_Job
	{
	//	Purpose:	This structure is the underlying C object (ob_itself) in the Server Job Python Class
	ApsT_AppRun*         			  	m_appRun_ptr;
	GnaT_Ace_AppRun_Server_Job_Handle	m_ace_server_job_handle;
	} ApsT_Server_Job;

/* GnaT_Ace_Dest_Prefs_Info : Contains information about all the    */
/* destination addresses for a particular destination tier          */
typedef struct
    {
    char*  		dest_tier_name;
	char*		app_name;
    List*       dest_addr_lptr;
    } GnaT_Ace_Dest_Prefs_Info; 

/* GnaT_Ace_Dest_Pref_Addr : Contains information about a single  */
/* destination address                                            */
typedef struct
    {
    char*        dest_node_addr;
    int          selection_weight;
    } GnaT_Ace_Dest_Pref_Addr; 


/*-----SECTION-ECP (Externally Callable Procedures) -----------------*/

/*** DO NOT DESTROY/MODIFY ANY LIST, HASH TABLE, HANDLE, etc RETURNED BY THESE FUNCTIONS ***/

GnaT_Ace_Sim_Handle		gna_ace_sim_start (const char* 			ace_filename, 
										   List* 				ace_attrs_lptr, 
										   GnaT_Sup_Protocol 	transport_protocol,
										   OmsT_Qm_Tos 			type_of_service,
										   const char*			app_name,
										   const char* 			stat_annotation_str,
										   int					feedback_options,
										   Prohandle			calling_proc,
										   void*				user_data_ptr);

void					gna_ace_sim_abort (GnaT_Ace_Sim_Handle ace_sim_hndl);

/* AppRun Feedback Support */

Compcode		gna_ace_appRun_timer_set 			(GnaT_Ace_Sim_Handle 	ace_sim_hndl,  
													 double 			 	sim_time, 
													 void* 				 	user_data_ptr, 
													 ApsT_AppRun* 			apprun_ptr);

Compcode		gna_ace_appRun_action_timeout_set 	(GnaT_Ace_Sim_Handle 	ace_sim_hndl,  
													 AtcT_Action_Handle 	action_hndl, 
													 double 				delta_time, 
													 void* 					user_data_ptr, 
													 ApsT_AppRun* 			apprun_ptr);

Compcode		gna_ace_appRun_action_feedback_req  (GnaT_Ace_Sim_Handle 	ace_sim_hndl,  
													 AtcT_Action_Handle 	action_hndl, 
													 AtcT_Feedback_Req_Type feedback_type, 
													 void* 					user_data_ptr, 
													 ApsT_AppRun* 			apprun_ptr);


/* AppRun Topo Support */

List*							gna_ace_appRun_all_nodes_get 				();
List*							gna_ace_appRun_tier_configured_nodes_get 	(const char* tier_name);

PrgT_String_Hash_Table* 		gna_ace_appRun_tier_node_map_get 			(GnaT_Ace_Sim_Handle ace_sim_hndl);
GnaT_Ace_AppRun_Node_Handle		gna_ace_appRun_tier_node_get				(GnaT_Ace_Sim_Handle ace_sim_hndl, const char* tier_name);
Compcode						gna_ace_appRun_tier_node_set				(GnaT_Ace_Sim_Handle ace_sim_hndl, const char* tier_name, GnaT_Ace_AppRun_Node_Handle node_hndl);

GnaT_Ace_AppRun_Node_Handle    	gna_ace_appRun_node_get_by_name 			(const char* node_name);
List*							gna_ace_appRun_dest_prefs_get				(GnaT_Ace_AppRun_Node_Handle node_hndl);
Objid							gna_ace_appRun_node_objid_get				(GnaT_Ace_AppRun_Node_Handle node_hndl);
const char*						gna_ace_appRun_node_name_get				(GnaT_Ace_AppRun_Node_Handle node_hndl);
const char*						gna_ace_appRun_node_tpal_addr_get			(GnaT_Ace_AppRun_Node_Handle node_hndl);


/* AppRun GoTO Support */
Compcode                        gna_ace_appRun_goto_action 					(GnaT_Ace_Sim_Handle ace_sim_hndl, AtcT_Action_Handle action_hndl);

/* AppRun Ignore Support */
Compcode                        gna_ace_appRun_ignore_child_actions 		(GnaT_Ace_Sim_Handle ace_sim_hndl);

/* AppRun Action Support */
Compcode                        gna_ace_appRun_action_exec 					(GnaT_Ace_Sim_Handle ace_sim_hndl, AtcT_Action_Handle action_hndl);

Compcode                        gna_ace_appRun_child_actions_suspend		(GnaT_Ace_Sim_Handle ace_sim_hndl, AtcT_Action_Handle action_hndl, AtcT_Action_Stage action_stage);
Compcode                        gna_ace_appRun_child_actions_resume			(GnaT_Ace_Sim_Handle ace_sim_hndl, AtcT_Action_Handle action_hndl, AtcT_Action_Stage action_stage);

// Support for exeuting child actions that are not suspended
Compcode                        gna_ace_appRun_child_actions_execute 		(GnaT_Ace_Sim_Handle ace_sim_hndl, AtcT_Action_Handle action_hndl, AtcT_Action_Stage action_stage);

/* AppRun Connection Support */
List*							gna_ace_appRun_active_conn_list_get	     	(GnaT_Ace_Sim_Handle ace_sim_hndl);

Boolean                     	gna_ace_appRun_connection_active 			(GnaT_Ace_Sim_Handle ace_sim_hndl, int conn_id);
GnaT_Ace_Conn_Handle			gna_ace_appRun_conn_hndl_get 				(GnaT_Ace_Sim_Handle ace_sim_hndl, int conn_id);

Boolean                     	gna_ace_appRun_conn_hndl_valid 			 	(GnaT_Ace_Conn_Handle ace_conn_hndl);

int								gna_ace_appRun_conn_id_get 					(GnaT_Ace_Conn_Handle ace_conn_hndl);
const char*						gna_ace_appRun_conn_src_tier_get 			(GnaT_Ace_Conn_Handle ace_conn_hndl);
const char*						gna_ace_appRun_conn_dest_tier_get 			(GnaT_Ace_Conn_Handle ace_conn_hndl);

/* AppRun Server Support */

GnaT_Ace_AppRun_Server_Job_Handle	gna_ace_appRun_server_job_create	  	(GnaT_Ace_Sim_Handle 	ace_sim_hndl,
	                                                                         const char* 			tier_name,
	                                                                         const char* 			job_name,
	                                                                         double					total_exec_units,
																			 void* 					python_object_ptr, 
																			 ApsT_Server_Job* 		server_job_hndl);

Boolean								gna_ace_appRun_server_job_process	  	(GnaT_Ace_Sim_Handle 	ace_sim_hndl,
																			GnaT_Ace_AppRun_Server_Job_Handle		apprun_server_job_hndl, 
																		  	 double									exec_units, 
																			 void* 									user_data_ptr, 
																			 ApsT_AppRun* 							apprun_ptr);

Boolean								gna_ace_appRun_server_job_process_with_threads (GnaT_Ace_Sim_Handle 				ace_sim_handle,
																					GnaT_Ace_AppRun_Server_Job_Handle 	ace_apprun_server_job_hndl, 
																					int									num_threads, 
																					void* 								user_data_ptr, 
																					ApsT_AppRun* 						appRun_ptr);


Boolean								gna_ace_appRun_server_job_abort			(GnaT_Ace_AppRun_Server_Job_Handle apprun_server_job_hndl);

double								gna_ace_appRun_server_job_total_exec_units_get (GnaT_Ace_AppRun_Server_Job_Handle ace_apprun_server_job_hndl);

double								gna_ace_appRun_server_job_completed_exec_units_get (GnaT_Ace_AppRun_Server_Job_Handle ace_apprun_server_job_hndl);

double								gna_ace_appRun_server_job_used_exec_units_get (GnaT_Ace_AppRun_Server_Job_Handle ace_apprun_server_job_hndl);

double								gna_ace_appRun_server_job_available_exec_units_get (GnaT_Ace_AppRun_Server_Job_Handle ace_apprun_server_job_hndl);

Boolean								gna_ace_appRun_server_job_valid (GnaT_Ace_AppRun_Server_Job_Handle ace_apprun_server_job_hndl);

/* Distribution outcome support */
double                          gna_ace_appl_delay_get (AtcT_Action_Handle action_hndl);
double                          gna_ace_user_delay_get (AtcT_Action_Handle action_hndl);
double    					    gna_ace_msg_size_get (AtcT_Action_Handle action_hndl);
double						    gna_ace_dist_outcome_get (AtcT_Dist_Type dist_type, double arg1, double arg2, double def_value);

/* User defined stats           */
OmsT_Dim_Stat_Handle            gna_ace_stat_register (Objid node_objid, char* stat_name, 
	                                                   GnaT_Ace_Stat_Type stat_type, 
	                                                   GnaT_Ace_Stat_Collection_Mode stat_collect_mode);

void                            gna_ace_stat_write (OmsT_Dim_Stat_Handle stat_hndl, double value);

void                            gna_ace_stat_write_time (OmsT_Dim_Stat_Handle stat_hndl, double value, double time);

void							appy_aps_job_mem_dealloc (void* job_pyobject, ApsT_Server_Job* aps_job_hndl);



#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif /* for _gna_ace_api_h_	*/

