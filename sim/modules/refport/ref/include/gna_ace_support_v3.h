/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/gna_ace_support_v3.h (20725 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/* gna_ace_support_v3.h: Definitions and declarations	*/
/* for supporting ACE integration with the generic		*/
/* network application (GNA) models.					*/

/****************************************/
/*		Copyright (c) 1986-2008			*/
/*	   by OPNET Technologies, Inc.		*/
/*		(A Delaware Corporation)		*/
/*	3400 International Drive,  N.W.		*/
/*		Washington, D.C., U.S.A.		*/
/*		   All Rights Reserved.			*/
/****************************************/

#ifndef _gna_ace_support_v3_h_
#define _gna_ace_support_v3_h_

/***** Include files *****/
#include <opnet.h>
#include <atc.h>
#include <oms_data_def.h>
#include <oms_qm.h>
#include <oms_dist_support.h>
#include <oms_resource_defs.h>
#include <asm_server_api.h>
#include <gna_ace_api.h>
#include <gna_support.h>
#include <oms_dim_stat_support.h>
#include <oms_tan.h>
#include <gna_sup_conn_api.h>

#if defined (__cplusplus)
extern "C" {
#endif

/***** Symbolic constants/Macros *****/
#define GNAC_ACE_TIER_CONFIG_ALL_APPS       "All Applications"
#define GNAC_ACE_ACTION_INVALID_ID       	-1010101010
#define GNAC_ACE_SERVER_JOB_HTABLE_SIZE    	16

/** Listening Port for ACE clients **/
#define GnaC_ACE_Passive_Port               200
#define GNAC_ACE_SAFE_TIME                  0.0001

/** Macros used to schedule remote interrupts to gna_clsvr_mgr **/
#define GnaC_ACE_Task_Cli_Spawn_Req            -98
#define GnaC_ACE_Task_Uni_Cli_Spawn_Req        -97

/** Macros used to schedule remote interrupts to/from gna_ace_task_cli **/
#define GnaC_ACE_Passive_Conn_Open             -89
#define GnaC_ACE_Active_Conn_Open              -88
#define GnaC_ACE_Msg_Send                      -87
#define GnaC_ACE_Conn_Close                    -86
#define GnaC_ACE_Done                          -85
#define GnaC_ACE_Feedback                      -79
#define GnaC_ACE_Delay                         -69
#define GnaC_ACE_Delay_Over                    -68
#define GnaC_ACE_FIN_ACK                       -59
#define GnaC_ACE_Network_Failure               -49
#define GnaC_ACE_Task_Mgr_Destroy              -39

/** Macros used to pass AppRun requests to gna_ace_task_mgr **/
#define GnaC_ACE_AppRun_Req                    -29
#define GnaC_ACE_AppRun_Timeout                -28
#define GnaC_ACE_AppRun_Action_Timeout         -27

/*** AppRun FLAG Bits ***/
#define	GNAC_ACE_APPRUN_GOTO_TRIGGER		0
#define	GNAC_ACE_PARENT_FEEDBACK_BIT		1
#define	GNAC_ACE_APPRUN_IGNORE_TRIGGER		2

/*** Place Holder until ATC is updated ***/
//#define AtcC_Feedback_Req_Final_Response 	4

/** Enumerated Constants **/

/** GnaT_Ace_Apprun_Req: Identifies the type of request made by AppRun **/
typedef enum
	{
	GnaC_ACE_AppRun_Req_Invalid,
	GnaC_ACE_AppRun_Req_Timer_Set,
	GnaC_ACE_AppRun_Req_Action_Timeout_Set,
	GnaC_ACE_AppRun_Req_Feedback_Msg_Send,
	GnaC_ACE_AppRun_Req_Feedback_Msg_Received,
	GnaC_ACE_AppRun_Req_Action_Exec,
	GnaC_ACE_AppRun_Req_Action_Resume,
	GnaC_ACE_AppRun_Req_Final_Response,
	GnaC_ACE_AppRun_Req_Exec_Deps, /* Same as resuming, but without suspension */ 
	GnaC_ACE_AppRun_Req_Server_Job_Process,
	GnaC_ACE_AppRun_Req_Server_Job_Abort
	} GnaT_ACE_AppRun_Req_Type;

/** GnaT_Ace_Task_Repeat_Mode: represents the mode in which	**/
/** tasks are repeated.									**/
typedef enum
	{
	GnaC_Ace_Task_Repeat_No_Limit = -1,
	GnaC_Ace_Task_Repeat_Serial = 0,
	GnaC_Ace_Task_Repeat_Concurrent = 1
	} GnaT_Ace_Task_Repeat_Mode;

/** GnaT_Ace_Cli_Type: represents whether a given ace_task_cli     **/
/** represents the src or dest when opening a transport connection **/
/** This is used by the clients to decide how they communicate     **/
/** information and feedback to the ace_task_mgr                   **/
typedef enum
	{
	GnaC_Ace_Src_Cli,
	GnaC_Ace_Dest_Cli,
	GnaC_Ace_Uni_Cli
	} GnaT_Ace_Cli_Type;

/** GnaT_Ace_Contention_Model: represents whether the Simple CPU   **/
/** Model (OMS Resource) or the Advanced Server Model should be    **/
/** used for modeling contention.                                  **/
typedef enum
	{
	GnaC_Ace_Contention_Invalid = -1,
	GnaC_Ace_Contention_Simple = 0,
	GnaC_Ace_Contention_Advanced
	} GnaT_Ace_Contention_Model;

/** GnaT_Ace_Next_Proc_Stage: represents the processing stage **/
/** of the action. An action could have completed its START	or**/
/** END stages, could be waiting for an external feedback or  **/
/** it can be the last action of the task                     **/

typedef enum
	{
	GnaC_Ace_Start_Dep_Actions_Process,
	GnaC_Ace_End_Dep_Actions_Process,
	GnaC_Ace_Start_and_End_Dep_Actions_Process,
	GnaC_Ace_Wait_for_Ext_Feedback,
	GnaC_Ace_Task_Done,
	GnaC_Ace_Actions_Process_Suspend,
	GnaC_Ace_All_Actions_Suspend,
	GnaC_Ace_Ignore_Dependencies
	} GnaT_Ace_Next_Proc_Stage;

/** GnaT_Ace_Server_Job_Trigger: identifies the source of     **/
/** a server job. A server job can be riggered by an ATC WAIT **/
/** action or it can be triggered by the python script in an  **/
/** ACE Whiteboard model									  **/
typedef enum
	{
	GnaC_ACE_Server_Job_Trigger_Invalid,
	GnaC_ACE_Server_Job_Trigger_ATC,
	GnaC_ACE_Server_Job_Trigger_AppRun
	} GnaT_Ace_Server_Job_Trigger;

/** ACE relevent structures **/

/** GnaT_Ace_Sim_Info: Used for maintaining configuration information for    **/
/** running an ACE simulation and for commiunicating with the parent process **/
typedef struct
	{
	/** Following fields contain simulation specifications **/
	char*						ace_filename;
	List*						ace_attrs_lptr;
	char*						transport_protocol;
	OmsT_Qm_Tos					tos;
	char*						app_name;
	char*						stat_annotation_str;
	int							feedback_options;
	Prohandle					calling_proc;
	Prohandle					ace_task_mgr_prohndl;
	void*						user_data_ptr;

	/** Following fields are used to provide Topo Support for AppRun **/
	PrgT_String_Hash_Table*		appRun_tier_node_map_htable_ptr;
	List*						sv_tier_node_map_lptr;
	List*						sv_active_conn_lptr;
	PrgT_String_Hash_Table**	sv_appRun_suspend_actions_htable_pptr;
	PrgT_String_Hash_Table**	sv_appRun_timed_actions_htable_pptr;
	PrgT_String_Hash_Table**	sv_appRun_timers_htable_pptr;
	PrgT_String_Hash_Table**	sv_appRun_feedback_actions_htable_pptr;
	PrgT_Bin_Hash_Table**		sv_appRun_active_jobs_htable_pptr;
	int*						sv_num_actions_active_ptr;			
	int*						sv_num_acausal_actions_ptr;			
	int*						sv_job_htable_next_key_ptr;			
	int							flags;
	} GnaT_Ace_Sim_Info;		


/** GnaT_Ace_Sim_Handle: Provides a shell for the Ace_Sim_Info and enables     **/
/** communication between the calling process and the ACE Task Manager without **/
/** and danger of memory corruption if an invalid handle is used			   **/
typedef struct _GnaT_Ace_Sim_Info_Shell
	{
	GnaT_Ace_Sim_Info*		ace_sim_info_ptr;
	} GnaT_Ace_Sim_Info_Shell;

/* GnaT_Ace_Tier_Job_Info: Used during integration with advanced */
/* server models. Contains information about the server job used */
/* to model contention on a particular tier                      */
typedef struct
	{
    const char*             	tier_name;
    char*                    	job_name;
    int                      	total_job_instances;
    int                      	job_instances_created;
    AsmT_Server_Job_Handle   	job_handle;
    Boolean                  	job_initiated;              
    double                   	total_tier_appl_delay;
    double                   	tier_appl_delay_simulated;
    double                   	job_delay_simulated;
	Boolean                  	initiated_for_aed_trace;
	int						 	job_htable_key;
    } GnaT_Ace_Tier_Job_Info;


/* GnaT_Ace_Tier_Appl_Delay: Contains information about the total */
/* application delay associated with a each tier in a given ACE   */
/* trace file - used for integration with advanced server models  */
typedef struct
	{
	char*      trace_file_name;
	List*      tier_appl_delay_lptr;
	} GnaT_Ace_Tier_Appl_Delay;

/* GnaT_Ace_Conn_Info : Contains info about the processes that  */
/* are communicating on a a given Transport connection          */
typedef struct
	{
	int                   conn_id;                 
    char*                 trans_protocol;              /* Transport Protocol                               */
	OmsT_Qm_Tos           tos;                         /* Type of service                                  */
	Prohandle             src_cli_hndl;                /* This is the cli that initiated the connection    */
    Prohandle             dest_cli_hndl;               /* This is the cli to which the connection was made */
	char*                 src_cli_node_addr;           /* Addr of the node in which this cli exists        */
	char*                 dest_cli_node_addr;          /* Addr of the node in which this cli exists        */
    const char*           src_tier_name;               /* Tier which the src represents                    */
    const char*           dest_tier_name;              /* Tier which the dest represents                   */
    int                   dest_cli_listening_port;     /* Port on which the ace client will listen         */
    Boolean               conn_estab;                  /* Track if conn has been established               */
    Boolean               src_to_dest_conn_active;     /* Since we do not support 1-sided connection close */
    Boolean               dest_to_src_conn_active;     /* we need to track if any side has closed the conn */	
	List*				  pending_send_actions_lptr;   /* SEND actions waiting for the connection to open  */	
	List*				  pending_close_actions_lptr;  /* CLOSE actions waiting for the connection to open */	
	GnaT_Conn_Handle	  conn_hndl;		   		   /* Connection handle returned by the connection API */
	} GnaT_Ace_Conn_Info;

/* GnaT_Ace_Conn_Info_Shell : Contains the Connection Info and provides */
/* the possibility to create a Connection Handle to ensure that the API */
/* can check for invalid handles before processing them					*/
typedef struct _GnaT_Ace_Conn_Info_Shell
	{
	GnaT_Ace_Conn_Info*		conn_info_ptr;		
	} GnaT_Ace_Conn_Info_Shell;

/* GnaT_Ace_Action_Handle : Provides an envelope for the AtcT_Action_Handle */
/* so that we can associate an integer ID with the action_handle. Such an ID*/
/* is not provided by the ATC api but is very useful when tracing an Ace    */
/* application in the odb by using the "gna_ace" label trace (ltrace)       */
typedef struct
	{
	AtcT_Action_Handle        action_hndl;
    int                       action_id;
	Prohandle                 src_cli_hndl;            /* Src of the action    */
    Prohandle                 dest_cli_hndl;           /* Dest of the action   */
	} GnaT_Ace_Action_Handle;

/* GnaT_Ace_Conversation_Pair : Contains a pair of tiers that       */
/* communicate with each other in a given ACE trace                 */
typedef struct
	{
	const char*        tier_a_name;
	const char*        tier_b_name;
	} GnaT_Ace_Conversation_Pair;

/* GnaT_Ace_Dest_Pref_Proc_Info : Contains information about a node  */
/* which is needed for processing the dest prefs on that node        */  
typedef struct
    {
    const char*  node_tier_name;  /* Tier that this node has been assigned        */
    Objid        app_module_id;   /* Objid of the Application module on this node */
    } GnaT_Ace_Dest_Pref_Proc_Info; 

/* GnaT_Ace_Node_Info : Contains information about a node that is  */
/* useful for resolving the tiers to specific nodes                */  
typedef struct 
    {
    Prohandle                    	clsvr_hndl;
    char*                        	node_addr;
    double                       	popularity;
    Objid                        	app_module_id;
    OmsT_Resource_Handle         	cpu_resource_handle;
    char*                        	job_name;
    int                          	job_instances;
    GnaT_Ace_Contention_Model    	contention_model;
    } GnaT_Ace_Node_Info; 

/* GnaT_Ace_Tier_Config : Contains information about a single tier*/
/* configured on this node                                        */
typedef struct
    {
    char*                      tier_name;
    char*                      app_name;
    double                     popularity;
    char*                      job_name;
    int                        job_instances;
    GnaT_Ace_Contention_Model  contention_model;
    } GnaT_Ace_Tier_Config; 

/* GnaT_Ace_Tier_Node_Map : Contains a mapping of which node in the */
/* network has been chosen to represent a particular ACE tier       */
typedef struct
	{
	const char*                		tier_name;
    Prohandle*                 		tier_clsvr_hndl_ptr;
    OmsT_Resource_Handle       		cpu_resource_handle;          /* Handle to the CPU for modeling contention */
    char*                      		job_name;                     /* Job information for modeling contention   */
    int                        		job_instances;                /* using advanced server models              */
    GnaT_Ace_Contention_Model  		contention_model;             /* User preference for modeling contention   */
    double                     		tier_appl_delay; 
	} GnaT_Ace_Tier_Node_Map;

/* GnaT_Ace_Network_Tier_Info : Contains info about all the nodes    */
/* in the network registered for a particular ACE tier. Info is      */
/* stored in the form of the process handle of the gna_clsvr_mgr of  */
/* each node. 													     */
typedef struct
	{
	char*    	tier_name;
	char*    	app_name;
	List*   	node_info_lptr;
	} GnaT_Ace_Network_Tier_Info;


/** GnaT_Ace_Clsvr_Cli_Info: Used for passing argmem when **/
/** gna_ace_task_cli is invoked by gna_clsvr_mgr          **/      
typedef struct
   {
   GnaT_Ace_Conn_Info*             	conn_info_ptr;                /* Info of the connection to operate on       */
   OmsT_Resource_Handle            	cpu_resource_handle;          /* Handle to the CPU for modeling contention  */
   AsmT_Server_Job_Table_Handle    	job_table_handle;             /* Handle to the Advanced Server Model        */ 
   char*                           	stat_annotation_str;          /* Annotation for the ACE stats               */
   List*                           	ports_in_use_lptr;            /* List of ports in use for passive conns     */
   GnaT_Ace_Tier_Job_Info*         	job_info_ptr;                 /* Advanced Server Model Job Information      */
   GnaT_Ace_Contention_Model       	contention_model;             /* Simple or Advanced Contention Model        */
   Boolean            				pyscript_exists;              /* ACE/simple AED or complex AED              */
   PrgT_Bin_Hash_Table**			active_oms_jobs_htbl_pptr;	  /* Table of active OMS Resource job handles  	*/		
   PrgT_Bin_Hash_Table**			active_server_jobs_htbl_pptr; /* Table of active Adv Server job handles  	*/	
   int*								job_htbl_next_key_ptr;		  /* Integer key to the jobs hash tables		*/	
   } GnaT_Ace_Clsvr_Cli_Info;

/** GnaT_Ace_AppRun_Node_Info: Used for storing node specific informatin for **/
/** each ACE node in the network to support topology queries from AppRun     **/
typedef struct _GnaT_Ace_AppRun_Node_Info
	{
	char*							node_name;
	Objid							node_objid;
	char*							tpal_addr;
	List*							dprefs_lptr;
	Prohandle						clsvr_prohndl;	
    AsmT_Server_Job_Table_Handle    asm_job_table_hndl;             /* Handle to the Advanced Server Model        */ 
	} GnaT_Ace_AppRun_Node_Info;
	
	
/** GnaT_Ace_Apprun_Timer_Info: Used for passing specifications about the **/
/** AppRun Timer Request to the gna_ace_task_mgr						  **/
typedef struct
	{
	double			time;
	int				timer_id;
	void*			user_data_ptr;
	ApsT_AppRun* 	appRun_ptr;
	Evhandle		ev_handle;
	} GnaT_Ace_Apprun_Timer_Info;

/** GnaT_Ace_Apprun_Action_Timeout_Info: Used for passing specifications about the **/
/** AppRun Action Timout Request to the gna_ace_task_mgr						   **/
typedef struct
	{
	AtcT_Action_Handle	action_hndl;
	double				delta_time;
	void*				user_data_ptr;
	ApsT_AppRun* 		appRun_ptr;
	Evhandle			ev_handle;
	} GnaT_Ace_Apprun_Action_Timeout_Info;

/** GnaT_Ace_Apprun_Feedback_Info: Used for passing specifications about the **/
/** AppRun Feedback Request to the gna_ace_task_mgr				     		 **/
typedef struct
	{
	AtcT_Action_Handle	action_hndl;
	void*				user_data_ptr;
	ApsT_AppRun* 		appRun_ptr;
	} GnaT_Ace_Apprun_Feedback_Info;

/** GnaT_Ace_Apprun_Action_Exec_Info: Used for passing specifications about the **/
/** AppRun Action Execute Request to the gna_ace_task_mgr				     	**/
typedef struct
	{
	AtcT_Action_Handle	action_hndl;
	} GnaT_Ace_Apprun_Action_Exec_Info;

/** GnaT_Ace_Apprun_Action_Resume_Info: Used for passing specifications about the **/
/** AppRun Action Resume Request to the gna_ace_task_mgr				     	  **/
typedef struct
	{
	AtcT_Action_Handle	action_hndl;
	AtcT_Action_Stage	action_stage;
	} GnaT_Ace_Apprun_Action_Resume_Info;

/** GnaT_Ace_Apprun_Server_Job_Info: Stores the information related to a specific **/
/** server job trigged from an ACE Whiteboard script							  **/
typedef struct
	{
	AsmT_Server_Job_Handle	asm_job_hndl;	
	char*					job_name;
	char*					tier_name;
	int						job_id;
	double					total_exec_units;
	double					used_exec_units;
	double					threads_created_for_units;
	double					completed_exec_units;
	GnaT_Ace_Sim_Handle 	ace_sim_hndl;
	int						job_htable_key;
	void*					python_job_hndl;
	ApsT_Server_Job*		aps_job_hndl;	
	} GnaT_Ace_Apprun_Server_Job_Info;

/** GnaT_Ace_Apprun_Server_Job_Info_Shell: Shell for storing the GnaT_Ace_Apprun_Server_Job_Info pointer  **/
/** Provides for a safe API mode and prevents memory corruption if an invalid handle is passed to the API **/ 
typedef struct _GnaT_Ace_AppRun_Server_Job_Info_Shell
	{
	GnaT_Ace_Apprun_Server_Job_Info*	ace_apprun_server_job_info_ptr;
	} GnaT_Ace_Apprun_Server_Job_Info_Shell;


/** GnaT_Ace_AppRun_Server_Job_Req_Info: Used for passing specifications about the **/
/** AppRun Server Job Processing Request to the gna_ace_task_mgr **/ 
typedef struct
	{
	GnaT_Ace_AppRun_Server_Job_Handle 	ace_apprun_server_job_hndl;	
	double								exec_units;
	void*								user_data_ptr;
	ApsT_AppRun* 						appRun_ptr;
	Boolean								process_entire_job_with_threads;
	int									num_threads;	
	} GnaT_Ace_AppRun_Server_Job_Req_Info;
	

/*Data structure to store message timer information	*/
typedef struct
	{
	Ici* 		ici_ptr;
	Boolean		timer_expired;
	} GnaT_Ace_Timer_Info;

	
/*-----SECTION-ECP (Externally Callable Procedures) -----------------*/
void		gna_ace_sim_handle_contents_free (GnaT_Ace_Sim_Handle ace_sim_hndl);
void		gna_ace_sim_signal_feedback (GnaT_Ace_Sim_Handle ace_sim_hndl, int intrpt_code);
Packet* gna_ace_app_pkt_create (double pk_size, Prohandle* dest_prohndl);

/*-----SECTION-ICP (Internally Callable Procedures) -----------------*/
Prohandle* gna_ace_pk_dest_prohndl_copy (Prohandle* orig_dest_prohndl_ptr, int PRG_ARG_UNUSED(size));
void gna_ace_dest_prohndl_free (Prohandle* dest_prohndl_ptr);

/*** Gloabl Lists & Hash Tables Support ***/
List*		gna_ace_tier_configuration_get (void);
List*		gna_ace_trace_appl_delay_get (void);
void		gna_ace_tier_configured_nodes_htable_item_insert (GnaT_Ace_AppRun_Node_Info* appRun_node_info_ptr, const char* tier_name);
void		gna_ace_appRun_node_info_htable_item_insert (GnaT_Ace_AppRun_Node_Info* appRun_node_info_ptr);
void		gna_ace_appRun_tier_node_map_htable_update (GnaT_Ace_Sim_Handle ace_sim_hndl, GnaT_Ace_Tier_Node_Map* new_tier_node_map_ptr);

/*** Server Support Functions ***/
void		gna_ace_server_job_htable_insert (PrgT_Bin_Hash_Table** job_htable_pptr, int* key_ptr, void* job_hndl);
void*		gna_ace_server_job_htable_remove (PrgT_Bin_Hash_Table* job_htable_ptr, int* key_ptr);

/*** AppRun Support Functions ***/
Boolean		gna_ace_apprun_exec_units_valid (GnaT_Ace_AppRun_Server_Job_Handle ace_apprun_server_job_hndl, double exec_units);
void		gna_ace_appRun_server_job_free (GnaT_Ace_AppRun_Server_Job_Handle ace_apprun_server_job_hndl);

/* ------- Generic Utility Functions -------- */
GnaT_Ace_Tier_Node_Map*		gna_ace_tier_node_map_create (const char* tier_name, GnaT_Ace_Node_Info* node_info_ptr);
GnaT_Ace_Node_Info*			gna_ace_node_info_from_node_addr_get (const char* node_addr, List* network_tiers_lptr);
GnaT_Ace_Node_Info*			gna_ace_node_info_for_tier_from_node_addr_get (const char* tier_name, const char* node_addr, List* network_tiers_lptr);
GnaT_Ace_Network_Tier_Info* gna_ace_network_ace_tier_get (const char* tier_name, const char* app_name);
void						gna_ace_action_type_to_str (AtcT_Action_Type action_type, char* action_type_str_buffer);

/*** ODB Support Functions ***/
void		gna_ace_ltrace_activate (void);
void		gna_ace_apprun_active_action_trace_print (int pro_id, int num_active_actions, const char* func_str, const char* action_str);
void		gna_ace_appRun_node_info_htable_nodes_print (void);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif /* for _gna_ace_support_v3_h_	*/

