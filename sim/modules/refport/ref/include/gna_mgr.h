/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/gna_mgr.h (49590 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of sna_host, taken in by the bulk import (sim/tools/opnet/bulk_import.py).
 */
/**				gna_mgr.h			   		**/
/** Header file containing definition for	**/
/** supporting application management and	**/
/** inter-processes communication.			**/

/****************************************/
/*      Copyright (c) 1987-2008		*/
/*      by OPNET Technologies, Inc.   	*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef	_GNA_MGR_H_INCLUDED_
#define _GNA_MGR_H_INCLUDED_

/* Included libraries.	*/
#include	<oms_dist_support.h>
#include	<oms_dt.h>
#include	<oms_qm.h>
#include	<asm_server_api.h>
#include	<mframe_api.h>
#include	<gna_support.h>
#include	<gna_ace_support_v3.h>
#include	<gna_custom_attr_support.h>
#include	<rtp_api.h>
#include 	<apptrack.h>

#if defined (__cplusplus)
extern "C" {
#endif

/* Definition of HTTP macros.		*/
/* To be included in gna_support.	*/
#define HTTP_GET			0
#define HTTP_RTRV			1
#define HTTP_WAIT			2
#define HTTP_GET_WAIT		3
#define	HTTP_CLOSE			4
#define HTTP_GET_CLOSE		5
#define HTTP_RTRV_CLOSE 	6
#define HTTP_NO_SIGNAL		0
#define HTTP_SIGNAL			1
#define HTTP_SIGNAL_CACHE 	2

/* Macro definitions for interrupt codes used by */
/* the manager.									 */
#define GnaC_Http_Close 	-3
#define GnaC_Http_Open 		-4
#define	GnaC_Http_Inline_Send -5
#define GnaC_Http_Rtrv_Complete -6
#define GnaC_Http_Client_Closed -7
#define GnaC_Exp_Req_Size_Not_Used	-1000.0

/* Specifies the average size of the */
/* HTTP Get command packet 			 */
#define Http_Get_Size 350

/* Macros specifying the type of connection */
#define NEW_CONNECTION 0
#define REUSE_CONNECTION 1

/* Macros describing HTTP versions */
#define HTTP10			0
#define HTTP11			1

/* Specifies whether the page is a new page or a page */
/* retreived as a followup to an inline object.		  */
#define FIRST_PAGE		0
#define INLINE_PAGE		1

#define GnaC_Undefined				-1

#define GnaC_Symbolic_Name_Res_Loose	0
#define GnaC_Symbolic_Name_Res_Fixed	1

/* Indicates if no phase timer is being used */
#define	GnaC_No_Phase_Timer			-1.0

/* The following macros used in the GNA	*/
/* packets to indicate its type - i.e.,	*/
/* request or response, entry or query.	*/
#define GnaC_Entry					-2
#define GnaC_Query					-3
#define GnaC_Unspec					-4

/* Indicates whether a process's parent	*/
/* process is a server process or a		*/
/* client process.						*/
#define GnaC_Parent_Type_Client  	0
#define GnaC_Parent_Type_Server 	1

/* Indicate phase completion for custom	*/
/* application task.					*/
#define GnaC_Dispatch_From_Source	0
#define GnaC_Arrival_At_Dest		1
#define GnaC_Dispatch_From_Dest		2
#define GnaC_Arrival_At_Source		3

/* Indicates the signaling protocol for */
/* the Voice & Video Application        */
#define GNAC_VOIP_PROTOCOL_NONE		0
#define GNAC_VOIP_PROTOCOL_SIP		1
#define GNAC_VOIP_PROTOCOL_H323		2

/* Indicates the simulation mode for the */
/* Voice & Video Application             */
#define GNAC_TRAFFIC_AND_CONTROL	0
#define GNAC_CONTROL_ONLY			1

/* Constant for All Applications */
#define GNAC_ALL_APPS               "All Applications"

#define GNAC_END_OF_LAST_APP_DIST   "constant (-100)"
#define GNAC_END_OF_LAST_TASK_DIST   "constant (-1000)"

/* GnaT_ApType: Specifies various application types,	*/
/* such as Video , Voice, Email and etc.				*/
/* 														*/
/* NOTE: The app types are assigned values starting 	*/
/* from 0, hence the last entry counts the number of	*/
/* app types defined. When adding new application type	*/
/* do not assign any specific value to the app type.	*/
typedef enum
    {
	GnaT_ApType_Dbase = 0,
	GnaT_ApType_Email,
	GnaT_ApType_Ftp,
	GnaT_ApType_Http,
	GnaT_ApType_Rlogin,
	GnaT_ApType_Print,
	GnaT_ApType_Video,
	GnaT_ApType_Voice,
	GnaT_ApType_Custom,
	GnaT_ApType_Stream,		/* Add new application types here, before the last entry */

	GnaT_ApType_Count		/* This values counts the number of application	*/
							/* types defined. Hence this be the last entry 	*/
							/* of this enum.								*/
	} GnaT_ApType;

/* Commands issues by custom mgr to custom client */
typedef enum
	{
	GnaC_Custom_Command_Close = 0,
	GnaC_Custom_Command_Req,
	GnaC_Custom_Command_Req_And_Close,
	GnaC_Custom_Command_Req_Wait
	} GnaT_Custom_Mgr_Command;

typedef enum
	{
	GnaC_Custom_Traf_Req_Resp = 0,
	GnaC_Custom_Traf_Req_Req = 1		
	} GnaT_Custom_Traf_Relation;

/* Interrupt codes used by the Custom Manager	*/
typedef enum GnaT_Custom_Mgr_Intrpt_Code
	{
	GnaC_Custom_Rtrv_Complete 		= -6,
	GnaC_Custom_Client_Closed		= -7,
	GnaC_Custom_Remote_Mgr			= -8,
	GnaC_Custom_Close				= -9,
	GnaC_Custom_Remote_Destination	= -10,
	GnaC_Custom_ACE_Task_End		= -11,
	GnaC_Custom_Phase_Timer_Expire  = -12,
	GnaC_Custom_Close_Session 		= -13,
	Go_To_Wait			 		    = -14,
	GnaC_Custom_Remote_Task_Over    = -15,
	GnaC_Custom_Update_Info			= -20,
	GnaC_Custom_Got_Response		= -25,
	GnaC_Custom_Generic_Done		= -26,
	GnaC_Custom_Phase_Plugin_Done	= -27,
	GnaC_Custom_Generic_Kill		= -28,
	GnaC_Custom_ACE_Task_Complete	= -29,
	GnaC_Custom_ACE_Trace_Complete	= -30,
	GnaC_Custom_ACE_Task_and_Trace_Complete	= -31
	} GnaT_Custom_Mgr_Intrpt_Code;

/* Structures below are filled in configuration object and should	*/
/* not be modified during simulation since many nodes are			*/
/* referencing them.												*/
/*------------------------------------------------------------------*/

/* GnaT_Traffic_Desc: Specifies parameters used for generating	*/
/* traffic for each task. Although these parameters have the	*/
/* same structure, the values for source->destination and		*/
/* destination->source traffic may be different.				*/
typedef struct
	{
	OmsT_Dist_Handle	init_time_dist_handle;
	OmsT_Dist_Handle	transfer_count_dist_handle;
	OmsT_Dist_Handle	intertransfer_time_dist_handle;
	OmsT_Dist_Handle	transfer_size_dist_handle;
	OmsT_Dist_Handle	pkts_per_req_dist_handle;
	OmsT_Dist_Handle	pkts_per_resp_dist_handle;
	char*				server_job_name_ptr;
	} GnaT_Traffic_Desc;

/* GnaT_Phase_Desc and GnaT_Task_Desc: Specifies parameters		*/
/* associated with each separate phase and task. These get set	*/
/* up with values during the initial parsing in the beginning	*/
/* of a simulation. The pointer to this structure is stored in 	*/
/* global memory using oms_data_def.							*/
typedef struct
	{
	char*							phase_name_ptr;
	char*							startup_dependency_ptr;
	char*							source_name_ptr;
	char*							destination_name_ptr;
	GnaT_Traffic_Desc*			 	source_to_dest_ptr;
	GnaT_Traffic_Desc* 			 	dest_to_source_ptr;
	GnaT_Custom_Traf_Relation	 	traffic_relation;
	int								end_marker;
	int								conn_limit;
	int								conn_policy;
	double							phase_duration;
	int								timeout_action;
	char							trans_protocol [128];
	char							plugin_str [256];		
	} GnaT_Phase_Desc; 

/* GnaT_Task_Desc: refer above.	*/
typedef struct
	{
	char*						task_name_ptr;
	int							phase_row_count;
	GnaT_Phase_Desc**			phase_desc_ptr;
	char*						ace_filename;
    GnaT_CA_Attr_Task_Spec*  	task_spec_attr_ptr;
	} GnaT_Task_Desc;


/* Specifies parameters for custom application type */				  
/* Application should be using one or more task		*/
typedef struct
	{
	int						        task_row_count;				 /* Indicates number of tasks used in application */
	GnaT_Task_Desc**		        task_desc_ptr;			     /* Pointer to included tasks.					  */	
	double*					        task_weights_ptr;			 /* Weights of each task.						  */ 	
	char*				 	        trans_protocol;				 /* Transport protocol.							  */
	int						        task_ordering;				 /* Specifies task ordering.					  */
	int						        number_of_used_tasks;		 /* Number of tasks used for Serial (Random).	  */
	int*					        symbolic_name_resolutions_ptr;
	double					        trans_conn_timeout_period;	 /* Time after which reused transport conn expires*/
	Boolean					        rsvp_status;				 /* Flag to enable RSVP.						  */
	char*					        outbound_flow_ptr;			 /* Outbound flow profile.						  */
	char*					        inbound_flow_ptr;	    	 /* Inbound flow profile.						  */
	OmsT_Qm_Tos				        tos;						 /* Type of Service for QoS.				      */
	char					        custom_app_name [256];		 /* Name of custom app started for each	*/
									        					 /* request sent by this application.	*/
	int						        hit_rate;					 /* Probability that custom app will be  */
											        			 /* invoked for this request.			*/
	} GnaT_Custom_Desc;


/* GnaT_Dbase_Desc: Specifies parameters for database application type */
typedef struct
	{
	double				trans_mix;						/* Proportion of query/entry.			*/
	char*				trans_intertime_dist_name_ptr;	/* inter-transaction time distribution.	*/
	OmsT_Dist_Handle	trans_size_dist_handle;			/* Transaction size distribution.		*/
	char*			    symb_server_ptr;				/* Symbolic server name.				*/
	Boolean				rsvp_status;					/* Flag to enable RSVP.					*/
	char*				outbound_flow_ptr;				/* Outbound flow profile.				*/
	char*				inbound_flow_ptr;				/* Inbound flow profile.				*/
	OmsT_Qm_Tos			tos;							/* Type of Service for QoS.				*/
	char				custom_app_name [256];			/* Name of custom app started for each	*/
														/* request sent by this application.	*/
	int					hit_rate;						/* Probability that custom app will be  */
														/* invoked for this request.			*/
	} GnaT_Dbase_Desc;

/* GnaT_Email_Desc: Specifies parameters for email application type */
typedef struct
	{
	char*				send_intertime_dist_name_ptr;	/* Distribution for time between each group		*/
														/* of sent emails.								*/
	char*				recv_intertime_dist_name_ptr;	/* Distribution for time between each group of	*/
														/* received emails.								*/
	OmsT_Dist_Handle	email_size_dist_handle;			/* Email size distribution (sent and received).	*/
	OmsT_Dist_Handle	send_group_size_dist_handle;	/* Distribution for number of emails sent in	*/
														/* one group of emails.							*/
	OmsT_Dist_Handle	rcv_group_size_dist_handle;		/* Distribution for number of emails received	*/
														/* in one group of email.						*/
	char*			    symb_server_ptr;				/* Symbolic server name.						*/
	Boolean				rsvp_status;					/* Flag to enable RSVP.							*/
	char*				outbound_flow_ptr;				/* Outbound flow profile.						*/
	char*				inbound_flow_ptr;				/* Inbound flow profile.						*/
	OmsT_Qm_Tos			tos;							/* Type of Service for QoS.						*/
	char				custom_app_name [256];			/* Name of custom app started for each	*/
														/* request sent by this application.	*/
	int					hit_rate;						/* Probability that custom app will be  */
														/* invoked for this request.			*/
	} GnaT_Email_Desc;
/* GnaT_Ftp_Desc: Specifies parameters for ftp application type */
typedef struct
	{
	double					command_mix;						/* Proportion of get/put.				*/
	char*					inter_request_time_dist_name_ptr;	/* Inter-request time distribution.		*/
	OmsT_Dist_Handle		file_size_dist_handle;				/* File size distribution.				*/
	char*			    	symb_server_ptr;					/* Symbolic server name.				*/
	Boolean					rsvp_status;						/* Flag to enable RSVP.					*/
	char*					outbound_flow_ptr;					/* Outbound flow profile.				*/
	char*					inbound_flow_ptr;					/* Inbound flow profile.				*/
	OmsT_Qm_Tos				tos;								/* Type of Service for QoS.				*/
	char					custom_app_name [256];				/* Name of custom app started for each	*/
	                                                            /* request sent by this application.	*/
	int						hit_rate;						   	/* Probability that custom app will be  */
	                                                            /* invoked for this request.			*/
	} GnaT_Ftp_Desc;

/* GnaT_Http_Obj_Desc: Specifies parameters for HTTP page */
typedef struct
	{
	OmsT_Dist_Handle		object_size_dist_handle;
	OmsT_Dist_Handle		object_number_dist_handle;
	char*					location_server;
	char					group_name [256];
	char					custom_app_name [256];
	int						hit_rate;						/* Probability that custom app will be  */
															/* invoked for this request.			*/
	} GnaT_Http_Obj_Desc;

/* GnaT_Http_Desc: Specifies parameters for http application  type*/
typedef struct
	{
	char*					page_intertime_dist_name_ptr; 	/* Specifies page interarrival times 		*/
	int						max_connections;				/* Max number of concurrent connections 	*/
	int						http_ver;						/* Http version (1.0 or 1.1)				*/
	double					initial_repeat_probability;		/* Initial repeat probability for page  	*/
	OmsT_Dist_Handle		pages_per_server_dist_handle;	/* Number of pages fetched from same server	*/
	OmsT_Dist_Handle		refresh_intertime_dist_handle;	/* Time for refreshing TCP connections		*/
	double					object_randomness;				/* Object randomness.						*/
	char*					symb_server_ptr;				/* Name of the symbolic server				*/
	int						number_of_inline_objects;		/* Specifies the number of inline objects	*/
	int						num_pipelined_requests;			/* Pipeline buffer size for HTTP 1.1		*/
	OmsT_Dist_Handle		request_size_dist_handle;		/* Average Size of HTTP request */
	GnaT_Http_Obj_Desc**	page_desc_ptr;					/* Page description							*/
	Boolean					rsvp_status;					/* Flag to enable RSVP.						*/
	char*					outbound_flow_ptr;				/* Outbound flow profile.					*/
	char*					inbound_flow_ptr;				/* Inbound flow profile.					*/
	OmsT_Qm_Tos				tos;							/* Type of Service for QoS.					*/
	} GnaT_Http_Desc;

	
/* GnaT_Rlogin_Desc: Specifies parameters for rlogin application  type */
typedef struct
	{
	char*				inter_command_time_dist_name_ptr;	/* Inter-command time distribution.	*/
	OmsT_Dist_Handle	terminal_traffic_dist_handle;		/* Distribution for command size	*/
															/* in terminal.						*/
	OmsT_Dist_Handle	host_traffic_dist_handle;			/* Distribution for command size	*/
															/* in remote host.					*/
	char*			    symb_server_ptr;					/* Symbolic server name.			*/
	Boolean				rsvp_status;						/* Flag to enable RSVP.				*/
	char*				outbound_flow_ptr;					/* Outbound flow profile.			*/
	char*				inbound_flow_ptr;					/* Inbound flow profile.			*/
	OmsT_Qm_Tos			tos;								/* Type of Service for QoS.			*/
	char				custom_app_name [256];				/* Name of custom app started for each	*/
	int					hit_rate;							/* Probability that custom app will be  */
															/* invoked for this request.			*/														/* request sent by this application.	*/
	} GnaT_Rlogin_Desc;

/* GnaT_Print_Desc: Specifies parameters for print application  type */
typedef struct
	{
	char*				print_intertime_dist_name_ptr;	/* Distribution for time between files	*/
														/* sent to printer.						*/
	OmsT_Dist_Handle	file_size_dist_handle;			/* File size distribution.				*/
	char*			    symb_server_ptr;				/* Symbolic server name.				*/
	Boolean				rsvp_status;					/* Flag to enable RSVP.					*/
	char*				outbound_flow_ptr;				/* Outbound flow profile.				*/
	char*				inbound_flow_ptr;				/* Inbound flow profile.				*/
	OmsT_Qm_Tos			tos;							/* Type of Service for QoS.				*/
	} GnaT_Print_Desc;

/* GnaT_Video_Desc: Specifies parameters for video application type*/
typedef struct
	{
	char*				incoming_frame_intertime_dist_name_ptr;	/* Distribution name for time between	*/
																/* outgoing frames.						*/
	char*				outgoing_frame_intertime_dist_name_ptr;	/* Distribution name for time between	*/
																/* incoming frames.						*/
	char*           	incoming_frame_size_dist_name_ptr;		/* Distribution name for Incoming and	*/
	char*           	outgoing_frame_size_dist_name_ptr;		/* Outgoing frame size.             	*/
	OmsT_Dist_Handle	incoming_frame_size_dist_handle;		/* Incoming frame size distribution.	*/
	OmsT_Dist_Handle	outgoing_frame_size_dist_handle;		/* Outgoing frame size distribution.	*/
	char*			    symb_server_ptr;						/* Symbolic servere name.				*/
	Boolean				rsvp_status;							/* Flag to enable RSVP.                 */
	char*				outbound_flow_ptr;						/* Outbound flow profile.               */
	char*				inbound_flow_ptr;						/* Inbound flow profile.                */	
	OmsT_Qm_Tos			tos;									/* Type of Service for QoS.             */
    double              bgutil_traffic_percent;                 /* % of traffic modeled as background       */   
	} GnaT_Video_Desc;

/* GnaT_Voice_Desc: Specifies parameters for voice application type */
typedef struct
	{
    char*               incoming_silence_length_dist_str;       /* Silence length distributions in string   */
    char*               outgoing_silence_length_dist_str;       /* format which is used for bgutil traffic	*/
    char*               incoming_talk_spurt_length_dist_str;    /* Silence length distributions in string   */
    char*               outgoing_talk_spurt_length_dist_str;    /* format which is used for bgutil traffic	*/

	OmsT_Dist_Handle	incoming_silence_length_dist_handle;	/* Incoming silence length distribution.	*/
	OmsT_Dist_Handle	outgoing_silence_length_dist_handle;	/* Outgoing silence length distribution.	*/
	OmsT_Dist_Handle	incoming_talk_spurt_length_dist_handle;	/* Incoming talk spurt length distribution.	*/
	OmsT_Dist_Handle	outgoing_talk_spurt_length_dist_handle;	/* Outgoing talk spurt length distribution.	*/
	int					frames_per_packet;						/* Number of frames per voice packet.		*/
	char*				incoming_encoder_scheme;				/* Incoming encoder scheme profile.			*/				
	char*				outgoing_encoder_scheme;				/* Outgoing encoder scheme profile.			*/
	char*			    symb_server_ptr;						/* Symbolic server name.					*/
	Boolean				rsvp_status;							/* Flag to enable RSVP.						*/
	char*				outbound_flow_ptr;						/* Outbound flow profile.					*/
	char*				inbound_flow_ptr;						/* Inbound flow profile.					*/
	OmsT_Qm_Tos			tos;									/* Type of Service for QoS.					*/	 
    double              bgutil_traffic_percent;                 /* % of traffic modeled as background       */   
    double              compression_delay;                 		/* Time taken to compress a voice sample    */   
    double              decompression_delay;                 	/* Time taken to decompress a voice packet  */   
    int                 signaling_protocol;                     /* VoIP protocol to use - None/SIP/H.323    */   
    int                 sim_mode;                               /* Simulate Signaling and/or Traffic        */   
	
	char*				incoming_mos_scheme;					/* Incoming MOS scheme profile.				*/
	char*				outgoing_mos_scheme;					/* Outgoing MOS scheme profile.				*/
	} GnaT_Voice_Desc;


/** GnaT_Voice_Prev_Packet_Info: Information about the last packet received **/
/** on a node which is used for computing jitter, out-of-order sequence 	**/
/** lost packets, etc														**/
typedef struct
	{
	double		time_stamp;
	int			seq_number;
	double		play_back_time;	
	} GnaT_Voice_Prev_Packet_Info;

/*****Opnetwork Lab************/
/* This is definition of the streaming application for the opnetwork lab */
/* GnaT_Streaming_Desc.														 */
typedef struct
	{
	OmsT_Dist_Handle	packet_size_dist_handle;				/* Distribution for the size of streaming packets 	*/
	OmsT_Dist_Handle	file_size_dist_handle;					/* Distribution for the size of the media file 		*/	
	double				buffer_duration;						/* Duration of the preroll							*/
	int					stream_speed;							/* Speed at which stream is being transmitted.		*/	
	} GnaT_Stream_Info;
	

typedef struct
	{
	int					stream_row_count;						/* Indicates the total number of streams.			*/
	GnaT_Stream_Info**	stream_info_ptr;						/* Pointer to array of pointers for each stream.   	*/
	char*				transport_protocol;						/* Transport protocol used for the streaming. 		*/
	char*			    symb_server_ptr;						/* Symbolic server name.							*/
	OmsT_Qm_Tos			tos;									/* Type of Service for QoS.             			*/
	Boolean				rsvp_status;							/* Flag to enable RSVP.								*/
	char*				outbound_flow_ptr;						/* Outbound flow profile.							*/
	char*				inbound_flow_ptr;						/* Inbound flow profile.							*/
	} GnaT_Stream_Desc;


/* GnaT_Application_Desc: Specifies the parameters		*/
/* associated with each application. This structure is	*/
/* populated during the initial parsing (at the			*/
/* beginning of simulation after task parsing is done.)	*/
/* The pointer to this structure is stored in global	*/
/* memory using oms_data_def.							*/
typedef struct
	{
	char*		application_name_ptr;	/* name of this application (e.g., Web	*/
										/* Browsing, E-mailing, etc.)			*/
	GnaT_ApType	application_type;		/* Type of application for which this	*/
										/* description is valid.				*/
	void*		application_desc_ptr;	/* This can be of different application	*/
										/* types (HTTP, Email, Custom, etc.)	*/
	} GnaT_Application_Desc;	 

/* GnaT_Application_Comp: Specifies parameters added to an application in the	*/
/* profile description. These parameters describe the repetitive behavior of	*/
/* the application.													   			*/  
typedef struct
	{

	GnaT_Application_Desc*	application_ptr;					/* Detailed description of application.			*/
	
	OmsT_Dist_Handle		start_offset_dist_handle;			/* Start offset time of application.			*/
	
	OmsT_Dist_Handle		duration_dist_handle;				/* Duration distribution.						*/
	
	OmsT_Dist_Handle		inter_repetition_dist_handle;		/* Distribution for time between each			*/
																/* application iteration.						*/
	
	OmsT_Dist_Handle		number_of_repetitions_dist_handle;	/* Distribution for number of					*/
																/* repetition of application in profile.		*/
	
	int						repetition_pattern;					/* Repetition pattern (Serial or Concurrent)	*/
	
	} GnaT_Application_Comp; 

/* GnaT_Profile_Desc: Specifies parameters associated with each separate    */
/* profile.This structure gets filled up with values during the initial		*/
/* parsing in the beginning of the simulation, after application parsing	*/
/* is done. The pointer to this structure is stored in global memory using	*/
/* oms_data_def.												  			*/
typedef struct
	{
	char*					profile_name_ptr;					/* Profile name.							*/

	int						appl_row_count;						/* Number of applications in profile.		*/
	
	GnaT_Application_Comp**	applications_ptr;					/* Description of applications.				*/
	
	int						operation_mode;						/* Operation mode (Serial ordered, 			*/
																/* Serial Random or Concurrent) for			*/
																/* applications.							*/
	
	OmsT_Dist_Handle		start_time_dist_handle;				/* Profile start time distribution.			*/
	
	OmsT_Dist_Handle		duration_dist_handle;				/* Profile duration distribution.			*/
	
	OmsT_Dist_Handle		inter_repetition_dist_handle;		/* Inter-profile repetition distribution.	*/
	
	OmsT_Dist_Handle		number_of_repetitions_dist_handle;	/* Distribution for number of repetitions.	*/
	
	int						repetition_pattern;					/* Profile repetition pattern (Serial or	*/
																/* Concurrent.								*/

	List*					ace_task_lptr;						/* A list of active ace tasks.				*/		
	} GnaT_Profile_Desc;


/* The structures below are filed up and used on the client side. */
/*----------------------------------------------------------------*/

/* GnaT_Application_Server: Specifies parameters for the real	*/
/* (as oposed to symbolic) server.								*/
typedef struct
	{

	char*  	server_name;		/* Actual server name.			*/
	
	double	selection_weight;	/* Weight for server selection.	*/
	
	} GnaT_Application_Server;

/* GnaT_Global_Info: Structure containing global information, which are	*/
/* common to all applications.											*/
typedef struct
	{
	
	double				segment_size;				/* Maximum segment size for traffic	*/
													/* Sent to TPAL.					*/
	
	Objid				local_tpal_objid;			/* Local TPAL object ID.			*/

	int*				active_appl_inst_count;		/* Running count of current active	*/
													/* application instances. Currently	*/
													/* only custom application instances*/
													/* are being accounted for. 		*/

	Stathandle*			active_appl_inst_stathdl;	/* Stat handle to write the 		*/
													/* count of active instances of 	*/
													/* each application. Currently only	*/
													/* we only write custom application	*/
													/* instance count.					*/
	
	} GnaT_Global_Info;

/* GnaT_Nam_Appl: Specifies parameters for client application. These  */
/* parameters will be passed from Profile Manager to	*/
/* Application Manager, which will spawn applications.	*/
typedef struct
	{
	
	GnaT_Application_Comp*		application_comp_ptr;		/* Application composite description.	*/
	
	double						application_duration;		/* Application duration.				*/
	
	int 						server_count;				/* Number of defined servers.			*/
	
	GnaT_Application_Server**	appl_servers_ptr;			/* List of defined servers.				*/

	OmsT_Dt_Key					last_iteration_key;			/* Key of the last iteration of the 	*/
															/* application instance. This key is	*/
															/* in profile manager.					*/
	
	double						last_iteration_end_time;	/* End time of the last iteration of	*/
															/* the application instance. This is	*/
															/* used in profile manager.				*/
	
	char*						transport_protocol;			/* Transport protocol of application.	*/

	int							stat_index;					/* Statistic index for the couple		*/
															/* Profile/Application.					*/
	
	char*						profile_name_ptr;			/* Profile name in which application is	*/
															/* defined.								*/

	GnaT_Global_Info*			global_info_ptr;			/* Pointer to structure containing		*/
															/* general information common to all	*/
															/* applications.						*/

	int							wkstn_id;					/* Workstation ID in LAN model only.	*/

	LlmT_Lan_Handle				lan_handle;					/* Lan handle in LAN model only.		*/

	GnaT_Rsvp_Config_Params*	rsvp_parameters_ptr;		/* RSVP parameters sent to TPAL.		*/
	
	List*						custom_ace_task_lptr;		/* List of maintained ACE tasks.		*/

	List*						supported_sources_lptr;

	int							parent_type;

	int							tcp_mtu;					/* TCP MTU used by HTTP 1.1 */
	
	int							rep_index;					/* Application Repetition index for 	*/
															/* Custom Application.					*/
			
	int							profile_rep_index;			/* Profile repetition index for			*/
															/* Custom Application.					*/
	
	int							application_row_index;		/* Index of application inside profile	*/
	
	double						scaling_factor;				/* Scaling factor to take into account	*/
															/* fractional factor.					*/
	
	Boolean						invoked_remotely;			/* Indicates that this profile is invoked	*/
															/* remotely for custom mta.					*/

	OmsT_Dt_Key					profile_app_index;			/* Used for signalling by custom mgr */
	                                                        /* back to the profile manager.	     */

	double						profile_end_time;

	ServerT_Mode				server_modeling_method;		/* Specifies the Server compatibility mode	*/
															/* one of Simple CPU, Detailed Server or	*/
															/* Mainframe.								*/

	OmsT_Resource_Handle		cpu_resource_handle;		/* Specifies the handle to the cpu resource */

	AsmT_Server_Job_Table_Handle	job_table_handle;		/* Specifies the handle to the servers job table */

	MframeT_Wkld_Table*			mframe_wkld_table_handle;	/* Handle to the mainframe workload table.	*/
	
	
    int                         profile_instance_index;     /* Identifies the instance of the profile     */

    int                         appl_instance_index;        /* Identifies the instance of the application */

    char*                       node_name_ptr;              /* Node on which this application will run    */

	/* Used for invoking custom application when triggered by some other application */
	Boolean						invoked_from_clsvr_mgr;     /* Specifies if custom mgr is invoked directly from */
															/* gna_clsvr_mgr.									*/
	SimT_Pk_Id							pkt_id;				/* Request id for which application is started */
	} GnaT_Nam_Appl;


/* GnaT_Nam_Profile: Specifies parameters for client profile. These	*/
/* parameters will be passed from NAM to Profile Manager.			*/
typedef struct
	{
	
	char*   				profile_name_ptr;		/* Profile name.							*/
	
	double					profile_duration;		/* Profile duration.						*/
	
	int						number_of_applications;	/* Number of applications in profile.		*/ 
	
	GnaT_Nam_Appl**			application_ptr;		/* Description of all applications in		*/
													/* profile including specifics of client.	*/
	
	GnaT_Profile_Desc*	    profile_desc_ptr;		/* Profile description (repeatability...)	*/
	
	int						rep_index;

	int						appl_rep_index;
	
	Boolean					invoked_remotely;		/* Indicates that this profile is invoked	*/
	                                                /* remotely for custom mta.					*/
	int						longevity;	

	int						custom_app_row_index;	/* Index of custom application which is 	*/
	                                                /* spawned remotely for custom mta.			*/		
	} GnaT_Nam_Profile;


/* GnaT_Nam_Desc: Specifies Profile paramers stored at the NAM layer 	*/
/* These are used for spawning and keeping track of profile managers.	*/
typedef struct
    {

	int						number_of_profiles;		/* Number of profiles.					*/
	
	GnaT_Nam_Profile**      profile_ptr;			/* Profile description.					*/
	
	Prohandle**				open_profiles_ptr;		/* Process handles of spawned profiles.	*/
	
	} GnaT_Nam_Desc;

/* GnaT_Cli_Email_Params_Info: Specifies parameters passed to an email	*/
/* client by email manager at the beginning of each session.			*/
typedef struct
	{
	
	GnaT_Application_Type		email_type;				/* Type of email (Received or sent).	*/
	
	char* 						server_name;			/* Server name for email session.		*/
	
	OmsT_Dist_Handle			email_size_dist_handle;	/* Email size distribution.				*/
	
	int							email_count;			/* Number of emails in group.			*/
	
	GnaT_Nam_Appl*				app_info_ptr;			/* Information about application.		*/
	
	OmsT_Qm_Tos					tos;					/* Type of Service for QoS.				*/
	
	} GnaT_Cli_Email_Params_Info;

/* GnaT_Cli_Ftp_Params_Info: Specifies parameters passed to an	*/
/* FTP client by FTP manager at the beginning of each session. 	*/
typedef struct
	{
	
	GnaT_Application_Type	request_type;						/* Type of request (Put or Get).		*/

	double					request_size;						/* Request size (bytes).				*/
	
	char*					server_name;						/* Server name for FTP session.			*/
	
	GnaT_Nam_Appl*			app_info_ptr;						/* Information about application.		*/
	
	OmsT_Qm_Tos				tos;								/* Type of Service for QoS.				*/
	
	ApptrackT_Profile_Info*		apptrack_profile_info_ptr;		/* 	apptracking support			        */
	} GnaT_Cli_Ftp_Params_Info;

/* GnaT_Cli_Print_Params_Info: Specifies parameters passed to an	*/
/* print client by print manager at the beginning of each session.	*/ 
typedef struct
	{
	
	double						file_size;						/* Size of file sent to printer.		*/
	
	char*						server_name;					/* Server name for print session.		*/
	
	GnaT_Nam_Appl*				app_info_ptr;					/* Information about application.		*/
	
	OmsT_Qm_Tos					tos;							/* Type of Service for QoS.				*/
	} GnaT_Cli_Print_Params_Info;

/************Opnetwork Lab***********************************************/
/*----------------------------------------------------------------------*/
/* GnaT_Cli_Stream_Params_Info: Specifies parameters passed to an		*/
/* stream client by stream manager at the beginning of each session.	*/ 
typedef struct
	{
	int						number_of_responses;    /* Number of files send back by the server  */
	
	int						strm_index;				/* Stream index.							*/
	
	int						preroll_buffer_size;	/* The size of the preroll buffer		    */
	
	double					req_packet_size;	   	/* Size of the request packet.				*/
	
	double					resp_packet_size;		/* Size of the response packet.				*/
	
	double					resp_service_time;		/* Duration for the service of resp packet 	*/
		
	double					stream_speed;			/* Indicates streaming speed 				*/
	
	double					estimated_plaback_time;	/* The time it should take to play back		*/
													/* file without any network delays.			*/	
	double					end_time;
		
	char*					server_name;			/* Server name for print session.			*/
	
	GnaT_Nam_Appl*			app_info_ptr;			/* Information about application.			*/
	
	OmsT_Qm_Tos				tos;					/* Type of Service for QoS.					*/
	
	GnaT_Cli_Mgr_Session*	session_ptr;			/* Information about the stream params .    */
	
	} GnaT_Cli_Stream_Params_Info;
/*--------------------------------------------------------------------------------------*/

/* GnaT_Cli_Http_Params: Specifies parameters passed to an Http	*/
/* client by Http manager at the beginning of each session.		*/
typedef struct
	{
	OmsT_Dt_Key				sess_key;			/* Key to get client TCP 		*/
												/* session info from dt package */
	
	OmsT_Dt_Handle			sess_handle;		/* Handle to dt package			*/
	
	char*					server_name;		/* Specifies tpal name of the 	*/
	                                            /* destination server 			*/
	
	Prohandle				mgr_prohndle;		/* Specifies prohandle of the 	*/
	                                            /* http  manager 				*/
	
	OmsT_Dist_Handle	    req_size_dist_handle;	/* Specifies distribution for 	*/
													/* average request size.		*/
	
	double					exp_req_size;			/* Explicit size of request 	*/
	                                                /* packet set only at cache 	*/
	                                                /* server.					 	*/
	
	List*					packet_sizes_lptr;		/* List of return object sizes	*/
	
	int						serv_index;				/* Specifies numeric index of 	*/
													/* the server as it was mapped 	*/
													/* in http	manager.			*/
	
	int						command;				/* Specifies command given to 	*/
													/* http client by the manager	*/

	int						signal;					/* Indicates whether client 	*/
													/* should inform manager about 	*/
													/* recieved packets 			*/

	double					end_time;				/* Application end time.		*/

	GnaT_Nam_Appl*			app_info_ptr;			/* Pointer to information about	*/
													/* the http application 		*/
	
	OmsT_Qm_Tos				tos;					/* Specifies TOS			 	*/

	SimT_Pk_Id				cache_pkt_id;			/* Id of packet not found in cache */
	
	OpT_uInt32*				apptrack_id_ptr;		/* Apptracking support			*/
	} GnaT_Cli_Http_Params;


typedef struct
	{
	int							number_of_servers;
	GnaT_Application_Server**	appl_servers_ptr;
	List*						server_indexes_lptr;
	} GnaT_Cli_Object_Servers;


typedef struct
	{
	int							number_of_inline_objects;
	GnaT_Http_Obj_Desc**		page_desc_ptr;	
	GnaT_Cli_Object_Servers**	object_servers_ptr;
	} GnaT_Cli_Http_Page;

typedef struct
	{
	double		size;
	char		group_name [256];
	char		custom_app_name [256];
	int			hit_rate;
	} GnaT_Http_Request;

/* used to store pending event for this module */
typedef struct 
	{
	int         pro_id;
	Evhandle    ev_handle;
	} GnaT_Pending_Event;

/** GnaT_App_Mod_Mem: module memory for each application module.	**/
typedef struct
    {
    /* For SIP signaling */
    Prohandle*                    sip_UAC_mgr_prohndl_ptr;

    /* For H.323 signaling */
    Prohandle*                    h323_mgr_prohndl_ptr;

	/* For Application Bgutil Traffic */
    AppT_Bgutil_Node_Handle      node_bgutil_hndl;
    Boolean                      app_bgutil_capable;       /* flags if node is capable of genarating app bgutil traffic */ 

	/* For HTTP application.	*/
	PrgT_String_Hash_Table*      http_obj_stat_htable_ptr;
	int						     next_http_obj_stat_index;	

	/* For Custom application.	*/
	PrgT_String_Hash_Table*	     cust_art_stat_htable_ptr;
	int						     next_cust_art_stat_index;
    Boolean                      tstats_export;
    OmsT_Ext_File_Handle         tstats_file_handle;

	/* For ACE applications.	*/
	List*					     ace_task_list_ptr;
	List                         pending_event_list;
	}GnaT_App_Mod_Mem;

/* GnaT_Cli_Custom_Params: Specifies parameters passed to 			 */
/* custom client by custom manager at the beginning of each session. */ 
typedef struct
	{
	OmsT_Dt_Key				sess_key;					/* Key to get client TCP 		*/
	                                                    /* session info from dt package */
	
	OmsT_Dt_Handle			sess_handle;				/* Handle to dt package			*/
	
	char					server_name [256];			 /* Specifies tpal name of the 	*/
	                                                    /* destination server 			*/	
	Prohandle				mgr_prohndle;				/* Specifies prohandle of the 	*/
	                                                    /* client manager 				*/
	
	int						serv_index;					/* Specifies numeric index of 	*/
	                                                    /* the server as it was mapped 	*/
														/* in custom manager.			*/

	GnaT_Custom_Mgr_Command	command;					/* Specifies command given to 	*/
	                                                    /* custom cli by the manager	*/
	
	int						signal;						/* Indicates whether client 	*/
	 													/* should inform manager about 	*/
	 													/* recieved packets 			*/
															
	OmsT_Dist_Handle		req_pkt_size_dist_handle;   /* Size of each request packet 	*/ 
	
	OmsT_Dist_Handle		resp_pkt_size_dist_handle;	/* Size distribution of response*/
	                                                    /* packets						*/
	
	OmsT_Dist_Handle		req_pkt_count_dist_handle;	/* Specifies the number of 		*/
	                                                    /* packets send to the server 	*/
														/* in one transaction request 	*/
	
	OmsT_Dist_Handle		resp_pkt_count_dist_handle;	/* Specifies how many packets 	*/
	                                                    /* need to be requested from the*/
	                                                    /* server						*/
	
	OmsT_Dist_Handle		resp_delay_dist_handle;		/* Intertransfer delay on the 	*/
														/* server 						*/
	
	OmsT_Dist_Handle		intereq_delay_dist_handle;  /* Specifies interrequest time	*/


	double					additional_intereq_delay;	/* Additional delay that needs  */
	                                                    /* to be observed by clients	*/
	                                                    /* between request for serial 	*/
	                                                    /* mode when connections are not*/
	                                                    /* being reused.				*/
	
	double					end_time;					/* Application end time.		*/
	int						phase_index;				/* Current phase index			*/
    char*                   phase_name_ptr;             /* Current phase name           */
	int						task_index;					/* Current task index			*/
	int						request_count;				/* Number of requests to be sent*/
														/* simultaniously 				*/
	
	int						parent_type;				/* Parent type : client or		*/
														/* server 						*/
	
	int						final_indication;			/* Specifies end marker for the */
														/* phase 						*/
	
	double					initialization_time;		/* Initialization delay in the 	*/
														/* beginning of the phase 		*/
	
	
	
	GnaT_Nam_Appl*			app_info_ptr;				/* Pointer to information about	*/
														/* the custom application 		*/
	
	int						end_marker;					/* Specifies what constitutes 	*/
														/* the end of phase.			*/

	Boolean					last_transaction_notify;	/* Indicates whether the server */
														/* should notify client about	*/
														/* the status of the last 		*/
														/* transaction in the phase.	*/
	
	char*					transport_protocol;			/* Specifies transport protocol	*/
	OmsT_Qm_Tos				tos;						/* Specifies TOS			 	*/
	Boolean					first_request;				/* Indicates whether this is the*/
                                                        /* the first request in a phase.*/
	GnaT_Custom_Traf_Relation traffic_relation;			/* Idicates traffic relation.	*/
	double					timeout_period;				/* Indicates when client should	*/
	                                                    /* timeout.						*/ 
	char*					job_name;					/* Name of the server job for	*/
                                                        /* this phase					*/	 
    char*                   task_name_ptr;              /* Current Task Name            */
    int                     appl_instance_index;        /* Identifies the application   */
	                                                    /* instance                     */
    int                     profile_instance_index;     /* Identifies the profile       */
	                                                    /* instance                     */
    char*                   node_name_ptr;              /* Node on which this client    */
	                                                    /* runs                         */ 

	} GnaT_Cli_Custom_Params;

/* Structure used for specifying background application traffic */
/* this will be enchanced later.								*/
typedef struct
	{
	OmsT_Dt_Key				sess_key;
	OmsT_Dt_Handle			sess_handle;
	char*					server_name;
	GnaT_Nam_Appl*			app_info_ptr;
	int						total_requests;
	int						total_responses;
	double					total_request_size;
	double					total_response_size;
	int						service_type;
	} GnaT_Cli_Bgu_Params;



/* GnaT_Generic_Info: Used for passing the information from the     */
/* custom_manager to the generic process model.                     */
typedef struct
	{
	int				phase_index;				/* phase index									*/	
	int				task_index;					/* task index									*/
	int				server_index;				/* server index									*/
	char			plugin_str [256];		 	/* plugin symbol for the specific process model	*/
	char			server_name [256];		  	/* server name									*/
	GnaT_Nam_Appl*	nam_appl_ptr;				/* Pointer to the information passed from       */
												/* manager to the custom manager                */
	} GnaT_Generic_Info;

/* Structures used in profile manager process model	*/
/*--------------------------------------------------*/

/* Operation mode for iteration of applications	*/
/* in a profile.								*/
typedef enum 
	{
	GnaC_Serial_Random,
	GnaC_Serial_Ordered,
	GnaC_Simultaneous
	} GnaT_Operation_Mode;

/* Structure indicating the status of an application.	*/
/* This is included in the record of each application	*/
/* being scheduled.					*/
typedef enum 
	{
	GnaC_Application_Spawn = -4,
	GnaC_Application_Close,
	GnaC_Profile_End,
	GnaC_Application_Other
	} GnaT_App_Action;

/* Repetition pattern for an application iteration.	*/
typedef enum 
	{
	GnaC_Serial,
	GnaC_Concurrent
	} GnaT_App_Repetition_Pattern;

/* Record maintained for each application instance	*/
/* being scheduled.				        */
typedef struct
	{
	
	GnaT_App_Action	  app_action;		        /* Status of application instance.	   */
	
	int		  application_index;	        /* Application index in profile		   */
						        /* (Row number in profile.)		   */

	int		  number_of_repetitions_left;	/* Number of repetitions left for	   */
							/* this application.			   */

	Prohandle	  app_mgr_prohandle;	        /* Process handle for application instance.*/
	Evhandle	  event_handle;			/* Event handle is stored to clean	   */
	
	int      instances;    /* Number of instances that are created of the application manager 
							  (CA, database etc.). This is used only for custom application in
						      case CA duration is end of last task so that we know when to 
						      free the memory. We will free the memory once all instances are
						      done. For the rest of the applications and CA in other cases
						      this is not important since they never send a complete indication
						      back to profile manager. The profile manager schedules it itself
						      since it knows when the application will end. 
						      The value for this member will change as and when we get an
						      intrpt from the application process model and we will destroy
						      the record once this is zero. */
	

	} GnaT_App_Record;

/* Shared memory used between NAM and profile manager.	*/
typedef struct
	{	
	GnaT_Nam_Profile*		profile_information_ptr;	/* Profile description.	*/
    char*                   node_name_ptr;              /* Name of the node on which the profile runs  */
    int                     profile_instance_index;     /* Index of the profile instance               */
	int                     clsvr_mgr_intrpt_code;      /* Intrpt code to be used to indicate the end of profile */
	Prohandle               clsvr_mgr_prohandle;        /* Process handle to gna_clsvr_mgr process model */
	} GnaT_Nam_Profile_Shared_Mem;

typedef struct
	{
	char*			source_name_ptr;
	Prohandle		mgr_prohandle;
	Objid			object_id;
	char*			profile_name_ptr;
	char*			application_name_ptr;
	char*			tpal_name_ptr;
	int				application_index;
	} GnaT_Custom_Info_Entry;

typedef struct
	{
	Prohandle  prohandle;
	char	   server_name [256];
	} GnaT_Custom_Return_Object;


/***************** Global Variables	*****************/

/* List used for maintaining custom manager process	*/
/* records. This is used by custom manager process.	*/
/* It is defined in task_config.pr.m				*/
extern List*	gna_global_custom_mgr_lptr;

extern int		global_custom_mgr_index;

/***************** Function Prototypes ***********************/

Ici*		tpal_app_session_open (int type_of_session, char* remote_host, char* service_name,
							    	int remote_port, int local_port, char* protocol, 
									GnaT_Cli_Mgr_Session* sess_ptr, Objid tpal_objid, 
								   GnaT_Rsvp_Config_Params* rsvp_params_ptr, OmsT_Qm_Tos tos,
								   Boolean ltrace_active);

void		app_video_setup_send (GnaT_Nam_Appl* application_info_ptr, double end_of_application, Ici* req_ici_ptr,
								  double segment_size,  AppT_Bgutil_Node_Handle calling_party_bgutil_handle,
                                  double bgutil_traffic_percent, OpT_uInt32 apptrack_instance_id, Boolean trace_active);

Packet*		app_pkt_create (GnaT_Application_Type, double pk_size, double resp_pk_size, int command,
							int echo_required, int number_of_responses, Ici* req_ici_ptr, GnaT_Nam_Appl* appl_info_ptr, 
							Boolean trace_active);

int			app_rcvd_pkt_command_get (Packet* pkptr, Boolean trace_active);

void		tpal_app_session_close (Objid tpal_objid, Boolean trace_active);

double		tpal_dist_positive_outcome (OmsT_Dist_Handle dist_handle, const char *app_name, const char *attr_name);

double		tpal_dist_nonnegative_outcome (OmsT_Dist_Handle dist_handle, char *app_name, char *attr_name);

char*		app_server_name_select (GnaT_Nam_Appl* application_info_ptr);

List*		gna_custom_mgr_destination_discover (List* return_lptr, char* tpal_name, 
													char* profile_name, char* application_name, int appl_index);

void		gna_custom_mgr_info_add	 (Objid	src_objid, Prohandle src_prohandle, char* src_name_ptr, 
											char* prof_name_ptr, char* appl_name_ptr, 
											char* tpal_name_ptr, int appl_index);

List*		gna_custom_mgr_source_discover (List* return_lptr, char* source_name);

void		gna_custom_mgr_info_remove (char* tpal_name, char* profile_name, char* application_name, int appl_index);

Boolean     gna_custom_mgr_exists (char* tpal_name, char* profile_name, char* application_name, int appl_index);

double		app_support_traffic_scaling_factor_get (void);

void		tpal_app_name_in_pkt_set (Packet* pkptr, char* app_name_ptr);

void		tpal_custom_app_name_in_pkt_set (Packet* pkptr, char* app_name_ptr, int hit_rate);

void 		gna_custom_mgr_symbolic_resolution_store (char* cust_app_id, char* symbolic_name, char* real_name);

char*		gna_custom_mgr_symbolic_name_resol_get (char* cust_app_id, char* symbolic_name);

void		gna_custom_mgr_symbolic_resolutions_clear (char* cust_app_id);

/**  Prototypes of functions defined in gna_app_support **/

OmsT_Protocol   gna_appl_transport_protocol_spec_get (Objid appl_module_objid, GnaT_ApType app_type);

OmsT_Protocol   gna_transport_protocol_str_to_enum (char* transport_protocol_str);

char*           gna_apptype_to_attr_str (GnaT_ApType app_type);

int             gna_tcp_mtu_get (Objid node_objid);

int             gna_tcp_rcv_buf_size_get (Objid node_objid);

Objid           gna_node_objid_from_tpal_addr_get (char* node_tpal_addr);

void            gna_tcp_trfc_profile_get (int		appl_payload_bytes,
						                  int		tcp_rcv_buf_size_bytes,
						                  double	round_trip_time,
						                  int		tcp_mtu_bytes,
						                  double* 	bits_per_sec_ptr,
						                  double*   pkts_per_sec_ptr,
						                  double*   send_time_ptr);

double          gna_next_scheduled_time_calc (double silence_length, 
                                              double bgutil_traffic_percent, 
                                              double end_of_application);

void            gna_app_bgutil_trfc_gen (AppT_Bgutil_Node_Handle        src_handle, 
                                         AppT_Bgutil_Node_Handle        dest_handle, 
                                         AppT_Bgutil_Traffic_Params*  	bgutil_traffic_params_ptr);

Packet*         gna_voice_setup_ack_pk_create (Ici* req_ici_ptr, 
                                               AppT_Bgutil_Node_Handle called_party_bgutil_handle, 
                                               GnaT_Nam_Appl* appl_info_ptr, 
											   Boolean ltrace_active);

Packet*         gna_video_setup_ack_pk_create (Ici* req_ici_ptr, 
                                               AppT_Bgutil_Node_Handle called_party_bgutil_handle, 
                                               GnaT_Nam_Appl* appl_info_ptr, 
											   Boolean ltrace_active);

double          gna_sim_duration_get (Boolean trace_active);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif /* _GNA_MGR_H_INCLUDED_ */
  




