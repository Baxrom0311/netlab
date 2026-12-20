/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/gna_support.h (19392 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/* gna_support.h: Definitions and declarations for the	*/
/* GNA generic network application model.				*/

/****************************************/
/*		  Copyright (c) 1987-2008		*/
/*		by OPNET Technologies, Inc.		*/
/*		(A Delaware Corporation)		*/
/*	 7255 Woodmont Av., Suite 250  	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*			All Rights Reserved.		*/
/****************************************/

#ifndef _GNA_SUPPORT_H_
#define _GNA_SUPPORT_H_

#include <gna_api.h>
#include <app_bgutil_support.h>
#include <rsvp_app_support.h>
#include <llm_support.h>
#include <oms_dist_support.h>
#include <oms_data_def_ds_defs.h>
#include <gna_ace_support_v3.h>


#if defined (__cplusplus)
extern "C" {
#endif

/***** Typedefs/Constants *****/

/* Enumerated constants with which the distribution names array */
/* is indexed. Note that the first four entries require two		*/
/* arguments for proper loading/outcomes. This categorization	*/
/* is later used to determine whether the specified PDFs have	*/
/* the correct number of input arguments (required as in some	*/
/* of the applications, the input argument attribute is of 		*/
/* datatype "string" -- e.g., Custom Application.)				*/
typedef enum GnaT_Pdf_Index 
	{
	GnaC_Pdf_Uniform,
	GnaC_Pdf_UniformInt,
	GnaC_Pdf_Erlang,
	GnaC_Pdf_Normal,
	GnaC_Pdf_Bernoulli,
	GnaC_Pdf_ChiSquare,
	GnaC_Pdf_Constant,
	GnaC_Pdf_Exponential,
	GnaC_Pdf_Poisson
	} GnaT_Pdf_Index;


/* GnaT_Prof_Instance: Used for tracking the number of     */
/* instances of a certain profile spawned on a certain node */
typedef struct
	{
	char*      profile_name_ptr;
    int        highest_index;
	} GnaT_Profile_Instance; 

/* GnaT_Appl_Instance: Used for tracking the number of     */
/* instances of a certain application spawned by a certain  */
/* profile instance                                         */
typedef struct
	{
	char*      appl_name_ptr;
    int        highest_index;
	} GnaT_Application_Instance; 

/* GnaT_Task_Instance: Used for tracking the number of     */
/* instances of a certain task spawned by a certain         */
/* application instance                                     */
typedef struct
	{
	char*      task_name_ptr;
    int        highest_index;
	} GnaT_Task_Instance; 

/* GnaT_Stat_Data: Used for statistics collection of voice */
/* packet delay variance.                                  */
typedef struct
	{
	double sample_sum;
	double sample_sq_sum;
	double sample_count;
	} GnaT_Stat_Data;

/* GnaT_Voice_Conversation_Pair: Holds a mapping for calling and called */
/* party. Used by the calling party to rename dimensioned statistics    */
typedef struct
	{
	Objid					called_node_objid;					
	int						caller_row_index;
	} GnaT_Voice_Conversation_Pair;

/* >>> Forward Declaration */
typedef struct _ApptrackT_Profile_Info _ApptrackT_Profile_Info;

/* GnaT_Voice_Called_Attributes: Parameters sent by the calling party */
/* to the called party. The called party uses these parameters to 	  */
/* compute its traffic characteristics (burst_ia, lull_ia, pkt_size..)*/
typedef struct
	{
	OmsT_Dist_Handle		 silence_length_dist_handle;		   /* Called Party's silence duration	                          */ 
	OmsT_Dist_Handle		 talk_spurt_length_dist_handle;		   /* Called Party's speech duration	                          */ 
    char*                    silence_length_dist_str;              /* Called Party's silence duration in string format            */
    char*                    talk_spurt_length_dist_str;           /* Called Party's speech duration in string format             */
	char					 encoder_name[128];					   /* Called Party Encoder Name 		                          */
	int						 caller_id;							   /* Calling Party's caller_id 		                          */
	int						 caller_app_index;					   /* Caller's cli_app_index: Unique across the network           */
	double					 caller_duration;					   /* Calling Party's duration 		                              */
	int						 voice_frames_per_packet;			   /* Number of voice frames that would be transmitted per packet */
	double					 scaling_factor;					   /* Traffic scaling factor.			                          */
	Objid                    calling_party_objid;           	   /* Calling party object ID.                                    */
	char*					 application_name;					   /* Name of the application of calling party.	                  */
	char*					 profile_name;						   /* Name of the profile of calling party.		                  */
	OmsT_Qm_Tos			     tos;								   /* Type of Service for QoS.					                  */	 
    double                   bgutil_traffic_percent;               /* % of traffic modeled as background                          */   
    double              	 compression_delay;                    /* Time taken to compress a voice sample    					  */   
    double              	 decompression_delay;                  /* Time taken to decompress a voice packet  					  */   
    int                      sim_mode;                             /* Control and/or Traffic plane simulation                     */   
	AppT_Bgutil_Node_Handle  voice_calling_party_bgutil_handle;    /* Bgutil Traffic handle of calling party                      */	
    AppT_Bgutil_Node_Handle  voice_called_party_bgutil_handle;     /* Bgutil Traffic handle of called party                       */	
	_ApptrackT_Profile_Info* apptrack_info_ptr;		        	   /* apptracking support					   				      */
	char					 mos_name[128];						   /* Called Party MOS Name										  */
	} GnaT_Voice_Called_Attribs;

/* GnaT_Voice_Sess_Params: The set of voice specific attributes passed	*/
/* to a calling party gna_cli by net_app_mgr.							*/
typedef struct
	{
	double						speech_pkt_size;				/* Packet Size while in burst state */
	double						silence_pkt_size;				/* Packet Size while in lull state */
	double						first_pkt_time_adj;				/* Time adjustment for first pkt arrv in any state */
	double						next_pkt_time_adj;				/* Time adjustment for pkt arrv while in steady state */
	List*						voice_estab_calls_lptr;         /* A list of voice conversation pairs initiated by calling party*/
	List*						voice_recvd_calls_lptr;         /* A list of voice application indices received by called party*/ 
	GnaT_Voice_Called_Attribs* 	called_attribs_ptr;				/* Attributes to be passed to called party */
	} GnaT_Voice_Sess_Params;

/* GnaT_Video_Exchange_Pair : Holds a mapping for outgoing and incoming */
/* video streams. Used by both ends to annotate the statistics.			*/
typedef struct 
	{
	Objid		called_node_objid;
	int			caller_row_index;
	} GnaT_Video_Exchange_Pair;

/* GnaT_Video_In_Stream_Params: The set of parameters passed to the called_party */
/* to define its video application characteristics.							     */
typedef struct
	{
	char*						frame_interarriv_time_dist_name_ptr;	/* Frame Rate of the incoming video stream */		
	char*						frame_size_dist_name_ptr;	            /* Frame Size of the incoming video stream */		
	OmsT_Dist_Handle			frame_size_dist_handle;					/* Frame Size of the incoming video stream */
	double						caller_duration;						/* Calling Party's Duration				   */
	int							caller_id;								/* Calling Party's row index			   */
	int							caller_app_index;   					/* Calling Party's cli_app_index: Unique   */
	double						scaling_factor;							/* Traffic scaling factor.				   */
	Objid						calling_party_objid;					/* Calling party object ID.                */
    char*      		            application_name; 			            /* Name of the application of calling party*/
	char*						profile_name;							/* Name of the profile of calling party.   */
	OmsT_Qm_Tos			        tos;								    /* Type of Service for QoS.		           */	 
    double                      bgutil_traffic_percent;                 /* % of traffic modeled as background      */   
    AppT_Bgutil_Node_Handle     video_calling_party_bgutil_handle;      /* Bgutil Traffic handle of calling party  */	
    AppT_Bgutil_Node_Handle     video_called_party_bgutil_handle;       /* Bgutil Traffic handle of called party   */
	OpT_uInt32					apptrack_id;							/* Apptracking Support					   */
    } GnaT_Video_In_Stream_Params;

/* GnaT_Video_Sess_Params: The set of video session specific attribute */
/* passed to gna_cli by net_app_mgr.								   */
typedef struct
	{
	List*						 video_outgoing_streams_lptr;	/* List of Outgoing Video Streams with end node info */
	List*						 video_incoming_streams_lptr;	/* List of Incoming Video Streams with end node info */
	GnaT_Video_In_Stream_Params* video_in_stream_params_ptr;	/* Attributes to be passed to the called partry 	 */
	} GnaT_Video_Sess_Params;

/* Enumnerated constants storing information about the various modes of parameter retrieval. */
typedef enum
    {
    GnaC_File_Based,
    GnaC_Dist_Based
    } GnaT_Attr_Value_Mode;

/* Stores information about the parameter in question for Mta application */
typedef enum
    {
    GnaC_Req_Gen_Time,
    GnaC_Res_Gen_Time,
    GnaC_Req_Data_Size,
    GnaC_Res_Data_Size
    } GnaT_Transfer_Mode;

/** GnaT_Cli_Mgr_Session: Record maintained by each session spawned by the	**/
/** application manager processes. These include both passive and active	**/
/** clients (including ACE tiers). This structure is also referenced by		**/
/** the TPALlayer to provide a "prohndl" (process handle) for dispatching	**/
/** to the appropriate application manager.									**/
typedef struct
    {
	/* The following elemenst are for HTTP and Custom applications.		*/
	List*					objects_queued_lptr;	/* List used to store object requests	*/
												    /* for persistent TCP connections (an	*/
												    /* HTTP 1.1/Custom Application feature)	*/
	double					expire_time;			/* Time at which the persistent TCP		*/
												    /* conenctions expire.					*/
	Prohandle				mgr_prohndl;			/* Process handle of the manager.		*/
		
	/* The following elements are common to all applications.			*/
	Prohandle				prohndl;			/* Process handle of the application manager.	*/
	char					service [128];	    /* Name of the requested service (e.g., Email)	*/
	int						sess_index;			/* Index used to distinguish sessions (useful	*/
												/* for writing statistics).						*/
	int						sess_type;          /* Differentiates between a Passive or Active Session.	*/
	Evhandle				mrg_abort_evhandle;	/* The event scheduled by the mrg pro to abort a client session. */
	int						type_of_service;
    } GnaT_Cli_Mgr_Session;


/* Specifies the mode of the traffic scaling used: either All or Just Background traffic	*/
/* In case of all the application layer also involves the traffic scaling otherwise its 	*/
/* limited to lower layers like IP															*/
typedef enum
	{
	GnaC_All_Traffic,
	GnaC_Background_Traffic
	} GnaC_Traffic_Scaling_Mode;


/* Function Declarations for logging. */
void		gna_notification_log_init (void);
void		gna_http_abort_retry_log_write (void);
void		gna_close_retrans_log_write (const char* appl_name, const char* server_name);
void		gna_open_failed_log_write (const char* appl_name);
void		gna_open_failed_log_write (const char* appl_name);
void		gna_spawn_loop_log_write (const char* appl_name);
void		gna_stop_time_log_write (const char* appl_name, double start_time, double stop_time);
void		gna_first_sess_after_end_log_write (const char* appl_name, double start_time, double sim_duration);
void		gna_unsup_prot_log_write (const char* appl_name);
void		gna_scaling_factor_set_log_write (double scaling_factor);
void		gna_distribution_arguments_error_log_write (const char* pdf_name, double pdf_arg_value, const char* attribute); 
void        gna_parser_abort_log_write (const char*, const char*, int);
void		gna_llm_incompat_ace_specification (const char* profile_name);

void		gna_missing_profile_log_write (const char* profile_name);
void		gna_missing_service_log_write (const char* application_name);
void		gna_missing_application_log_write (const char* profile_name, const char* application_name);
void		gna_incorrectly_configured_application_log_write (const char* application_name);
void		gna_serial_random_appl_with_infinite_duration_log_write (const char* profile_name, const char* application_name);
void		gna_serial_ordered_appl_with_infinite_duration_log_write (const char* profile_name, const char* application_name);
void		gna_profile_repetition_ignored_log_write (const char* profile_name);
void        gna_destination_prefs_duplicate_entry_log_write (const char* application_name, const char* symbolic_name);
void		gna_http_destination_not_found_log_write (const char* application_name);
void        gna_http_first_page_misconfig_log_write ();
void		gna_disabled_traffic_scaling_log_write (void);
void		gna_ace_source_tier_not_supported_log_write (const char* profile_name, const char* application_name, const char* filename); 
void        gna_ace_repeated_close_action_log_write (const char* task_name, const char* filename);
void        gna_service_time_exceed_duration_log_write (const char* app_name, double processing_speed, double service_time, double sim_duration, double curr_time,
	          const char* packet_type, double size);

/* Log functions called by the ACE */
void        gna_ace_tier_not_resolved_log_write (const char* task_name, const char* tier_name, const char* filename);
void        gna_ace_transport_protocol_log_write (const char* task_name);
void        gna_ace_contention_config_log_write ();
void        gna_ace_task_duration_expand_log_write (void);
void        gna_ace_premature_termination_log_write (const char* task_name);
void		gna_ace_abort_log_write (const char* task_name);
void        gna_ace_job_create_fail_log_write (const char* job_name);
void		gna_ace_acausal_wait_action_log_write (const char* current_tier_name, const char* destination_tier_name);
void        gna_ace_aed_job_log_write (char* job_name, char* tier_name, int total_job_instances);
void        gna_ace_trace_load_failure_log_write (const char* task_name, const char* trace_file_name);
void        gna_ace_transp_proto_trace_and_conf_diff_log_write (const char* task_name);
void        gna_stat_dim_exceeded_log_write (const char* application_name, int stat_dim);
void        gna_ace_appRun_init_failure_log_write (const char* task_name);
void        gna_ace_64bit_mode_appRun_failure_log_write (const char* task_name);
void		gna_ace_apprun_job_create_fail_log_write (const char* job_name, const char* tier_name);
void		gna_ace_apprun_job_tier_not_found_log_write (const char* job_name, const char* tier_name);
void		gna_ace_apprun_invalid_exec_units_log_write (const char* job_name, const char* tier_name);
void		gna_ace_apprun_invalid_total_exec_units_log_write (const char* job_name, const char* tier_name);
void		gna_ace_apprun_inconsistent_exec_units_log_write (const char* job_name, const char* tier_name);
void		gna_ace_apprun_excess_exec_units_log_write (const char* job_name, const char* tier_name);
void		gna_ace_apprun_invalid_job_hndl_log_write ();

/* Log functions called by the Voice Application */
void		gna_voice_default_encoder_params_log_write (const char* encoder_scheme);
void        gna_voice_dest_unavailable_log_write (const char* appl_name);
void		gna_voice_dest_not_found_log_write (const char* remote_host);
void        gna_voice_sip_service_unavailable_log_write (const char* appl_name);

/* The Log Function for the Multi-tier Application	*/
void		gna_mta_invalid_prev_source_log_write (const char* profile_name);
void		gna_mta_invalid_prev_dest_log_write (const char* profile_name);
void		gna_mta_no_trans_record_log_write (const char* profile_name);
void		gna_mta_not_final_node_log_write (const char* profile_name, int cur_row_index);
void		gna_mta_not_orig_node_log_write (const char* profile_name, int cur_row_index);
void		gna_mta_broken_seq_log_write (const char* profile_name, const char* source_addr, const char* dest_addr, int row_index);
void		gna_mta_profile_name_log_write (const char* profile_name);
void		gna_mta_invalid_not_appl_log_write (const char* profile_name);
void 		gna_mta_source_address_invalid_log_write (const char* profile_name, const char* source_address, const char* tpal_address);
void		gna_mta_events_mismatch_log_write (const char *profile_name, int cur_row_index);
void        gna_custom_identical_concurrent_tasks_log_write (const char* appl_name, const char* task_name);
void		gna_custom_destination_not_found_log_write (const char* application_name);
void		gna_custom_symbolic_name_not_resolved_log_write (const char* symbolic_name, const char* task_name, const char* phase_name);
void		gna_custom_job_not_found_log_write (const char* job_name);
void		gna_custom_wkld_not_found_log_write (const char* job_name);
void		gna_custom_mgr_multiple_concurrent_tasks_log_write (const char* task_name);

void		gna_transport_connection_type_not_supported_log_write (const char* app_name, const char* phase_name, const char* protocol_name);
void		gna_invalid_phase_config_log_write (char* task_name_ptr, char* phase_name_ptr, int phase_index);
void		gna_profile_aborting_apps_log_write (const char* profile_name);
void        gna_profile_not_started_apps_log_write (const char* profile_name, const char* app_name, double profile_duration, double app_start_time);
void        gna_cache_origin_server_same_log_write (char* tpal_address, char* app_name);
void        gna_tier_mapped_twiced_log_write (char* tier_name);	
void        gna_tier_not_mapped_log_write (char* tier_name);	

/* Prototypes of functions defined in gna_support */
GnaT_Voice_Called_Attribs*		gna_voice_fdstruct_create ();
GnaT_Voice_Called_Attribs*		gna_voice_fdstruct_copy (GnaT_Voice_Called_Attribs*);
void							gna_voice_fdstruct_destroy (GnaT_Voice_Called_Attribs*);
void						 	gna_voice_fields_pkprint (void*, Prg_List*);

GnaT_Video_In_Stream_Params*	gna_video_fdstruct_create ();
GnaT_Video_In_Stream_Params*	gna_video_fdstruct_copy (GnaT_Video_In_Stream_Params*);
void							gna_video_fdstruct_destroy (GnaT_Video_In_Stream_Params*);
void						 	gna_video_fields_pkprint (void*, Prg_List*);

void							gna_stat_data_init (GnaT_Stat_Data*);
void							gna_stat_sample_add (GnaT_Stat_Data*, double);
double							gna_stat_mean_obtain (GnaT_Stat_Data*);
double							gna_stat_variance_obtain (GnaT_Stat_Data*);

char*							gna_application_name_find (GnaT_Application_Type);
void 							gna_mta_no_values_load_log_write (const char* profile_name, int row, const char* filename, const char* descriptor_name);
char*                           gna_net_name_sim_attr_get ();  /* return value is cached - user should not free its memory */ 
Boolean                         gna_net_topo_is_flat ();
void*							gna_apptrack_id_copy (void* orig_apptrack_id_ptr, unsigned PRG_ARG_UNUSED(size));
void							gna_apptrack_id_free (void* PRG_ARG_UNUSED (orig_apptrack_id_ptr));

/* Log function for IP multicast support	*/
void		gna_mcast_addr_invalid_log_write (const char* ip_grp_str);
void		gna_mcast_join_time_invalid_log_write (const char* ip_grp_str, double joining_time);
void        gna_mcast_leave_time_invalid_log_write (const char* ip_grp_str, double leaving_time);

/* Log function for improper distribution specification */
void		gna_dist_outcome_threshold_reached_log_write (OmsT_Dist_Handle dist_handle, char *app_name, char *attr_name);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif /* !defined _GNA_SUPPORT_H_ */
