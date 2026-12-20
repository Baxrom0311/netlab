/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/oms_qm.h (46311 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_encap_v4.pr.c.
 */
/* oms_qm.h */
/* Opnet Model Support package          */
/* Queue Management sub-package         */

/****************************************/
/*      Copyright (c) 1987-2008       	*/
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/* Protect against multiple includes.   */
#ifndef _OMS_QM_H_INCLUDED
#define _OMS_QM_H_INCLUDED

#include <opnet.h>
#include <math.h>
#include <string.h>

#include <oms_bgutil.h>
#include <oms_buffer_pk.h>
#include <oms_stat_support.h>
#include <oms_dim_stat_support.h>

#if defined (__cplusplus)
extern "C" {
#endif

#ifndef OMSC_EXPORT
#define OMSC_EXPORT
#endif


/** SECTION -- Macro Definitions    **/
#define     OMSC_NO_RED                 0
#define     OMSC_RED                    1
#define     OMSC_WRED                   2

#define		OMSC_DONOT_PERFORM_MICRO_SIM -99
#define     OMSC_NO_QUEUES_IN_SERVICE   -99
#define     OMSC_UNCOMPUTED             -1.0
#define     OMSC_QUEUE_DELETED          -10
#define     OMSC_UNASSIGNED             -1

#define     OMSC_DEFAULT_QUEUE          1
#define     OMSC_LOW_LATENCY_QUEUE      2
#define     OMSC_DEFAULT_AND_LLQ        3
#define     OMSC_NON_DATA_QUEUE         4

#define     OMSC_MOTHER_POOL            0
#define     OMSC_POOL_WITH_QUEUE        1
#define     OMSC_POOL_WITH_POOL         2

#define     OMSC_RSVP_TOTAL_BYTE_COUNT  200000
#define     OMSC_CREATE_QUEUES          10
#define     OMSC_CREATE_QPOOLS          20

#define     LTRACE_QM 			op_prg_odb_ltrace_active ("oms_qm")
#define     LTRACE_MICRO_SIM 	op_prg_odb_ltrace_active ("micro_sim")

#define 	LTRACE_WRR(iface_index) (op_prg_odb_ltrace_active ("wrr") ||\
	oms_qm_is_trace_for_interface_active (iface_index, "wrr"))

/* This macro needs to be here as OMS_QM clients */
/* also use this information.                    */
#define 	OMSC_MICRO_SIM_PACKET_MARKER	29

/* Convergence related information */
#define		MAX_CGENCE_ROWS		  4
#define		MAX_CGENCE_COLS		  2
#define     MAX_INTVL_INCR        17      
#define     CNVG_RESET_LIMIT      10
#define     CNVG_INTVL_UNLIMITED  -1

/* Macros for masking microsim flags. */
#define FLAGS_INIT 			        		0x0000
#define Q_SIZE_CONVERGENCE     				0x0001
#define Q_SIZE_CNVG_DEQUEUE					0x0002
#define Q_SIZE_CNVG_FORCED					0x0004
#define Q_SIZE_CNVG_RESET					0x0008
#define Q_SIZE_CNVG_PK_DROP 				0x0010
#define ARRIVALS_DONE_FLAG     				0x0001
#define DEPARTURES_DONE_FLAG				0x0002

/* These macros set microsim flags. */
#define INIT_ALL_FLAGS(x)					(x & FLAGS_INIT)
#define SET_Q_SIZE_CONVERGENCE(x)           (x | Q_SIZE_CONVERGENCE)
#define SET_Q_SIZE_CNVG_DEQUEUE(x)          (x | Q_SIZE_CNVG_DEQUEUE)
#define SET_Q_SIZE_CNVG_FORCED(x)           (x | Q_SIZE_CNVG_FORCED)
#define SET_Q_SIZE_CNVG_RESET(x)            (x | Q_SIZE_CNVG_RESET)
#define SET_Q_SIZE_CNVG_PK_DROP(x)          (x | Q_SIZE_CNVG_PK_DROP)
#define SET_ARRIVALS_DONE(x)                (x | ARRIVALS_DONE_FLAG)
#define SET_DEPARTURES_DONE(x)              (x | DEPARTURES_DONE_FLAG)

/* These macros test whether microsim flags are set. */
#define Q_SIZES_CONVERGED(x)                (x & Q_SIZE_CONVERGENCE)
#define CONVERGENCE_IN_DEQUEUE(x)           (x & Q_SIZE_CNVG_DEQUEUE)
#define FORCED_CONVERGENCE(x)               (x & Q_SIZE_CNVG_FORCED)
#define CNVG_ALREADY_RESET(x)               (x & Q_SIZE_CNVG_RESET)
#define PACKET_DROPPED(x)                   (x & Q_SIZE_CNVG_PK_DROP)
#define ARRIVALS_DONE(x)                    (x & ARRIVALS_DONE_FLAG)
#define DEPARTURES_DONE(x)                  (x & DEPARTURES_DONE_FLAG)

/* These macros are used by the LLQ rate limiter. */
#define     OMS_LLQ_RATE_LIMITER_USED       1.0
#define     OMS_LLQ_RATE_LIMITER_NOT_USED   2.0


/** SECTION -- Enumerated Types **/
typedef enum
    {
    OmsC_Qm_No_Queuing          = -1,
    OmsC_Qm_FIFO_Queuing        = 0,
    OmsC_Qm_WFQ_Queuing         = 1,
    OmsC_Qm_Priority_Queuing    = 2,
    OmsC_Qm_Custom_Queuing      = 3,
	OmsC_Qm_WRR_Queuing			= 4,
	OmsC_Qm_RR_Queuing			= 5,
	OmsC_Qm_MWRR_Queuing       	= 6,
	OmsC_Qm_DWRR_Queuing        = 7,
	OmsC_Qm_MDRR_Queuing        = 8,
	OmsC_Qm_Max_Queuing_Schemes	= 9	/* should be last-but-one entry */
    } OmsT_Qm_Queuing_Scheme;

typedef enum
	{
	OmsC_Qm_Specify 			= -1,
	OmsC_Qm_Comment 			= -2,	
	OmsC_Qm_No_Change 			= -3,	
	OmsC_Qm_Ip_Acl 				= 150,
	OmsC_Qm_Discard_Class       = 250, 
	OmsC_Qm_Dscp 				= 300,
	OmsC_Qm_Packet_Size			= 550,
	OmsC_Qm_Ip_Precedence 		= 600,
	OmsC_Qm_Queue_Number		= 660,
	OmsC_Qm_Protocol			= 650,
	OmsC_Qm_Route_Map           = 800, 
	OmsC_Qm_Type_of_Service		= 900,
	OmsC_Qm_Tcp_Port			= 950,
	OmsC_Qm_Udp_Port			= 951,
	OmsC_Qm_Any_Protocol_Port	= 952,
	OmsC_Qm_Src_Ip_Prefix		= 1000,
	OmsC_Qm_Dest_Ip_Prefix		= 1001,
	OmsC_Qm_Incoming_Interface 	= 5002,
	OmsC_Qm_Ip_Packet 			= 5005,
	OmsC_Qm_Forwarding_Class 	= 5006
	} OmsT_Qm_Property_Type;	

typedef enum OmsT_Qm_Tos
    {
    OmsC_Qm_Tos_Unspecified        	= -1,
    OmsC_Qm_Best_Effort            	= 0,
    OmsC_Qm_Background             	= 32,
    OmsC_Qm_Standard               	= 64,
    OmsC_Qm_Excellent_Effort       	= 96,
    OmsC_Qm_Streaming_Multimedia   	= 128,
    OmsC_Qm_Interactive_Multimedia 	= 160,
    OmsC_Qm_Interactive_Voice      	= 192,
    OmsC_Qm_Tos_Reserved           	= 224,
    OmsC_Qm_AF11	= 40,
    OmsC_Qm_AF12    = 48,
    OmsC_Qm_AF13    = 56,
    OmsC_Qm_AF21    = 72,
    OmsC_Qm_AF22   	= 80,
    OmsC_Qm_AF23 	= 88,
    OmsC_Qm_AF31    = 104,
    OmsC_Qm_AF32    = 112,
    OmsC_Qm_AF33    = 120,
    OmsC_Qm_AF41    = 136,
    OmsC_Qm_AF42    = 144,
    OmsC_Qm_AF43    = 152,
    OmsC_Qm_EF      = 184
	} OmsT_Qm_Tos;


/*    7   6   5   4   3   2   1   0			*/ 
/*  --------------------------------- 		*/
/* |     Prec   |      ToS      | ECN|		*/
/*  ---------------------------------		*/

/* Enum for IP Precedence i.e. MSB three bits in the Tos Byte	*/
typedef enum OmsT_Qm_Prec
    {
    OmsC_Qm_Prec_Unspecified       		= -1,
    OmsC_Qm_Prec_Best_Effort            = 0,
    OmsC_Qm_Prec_Background             = 1,
    OmsC_Qm_Prec_Standard               = 2,
    OmsC_Qm_Prec_Excellent_Effort       = 3,
    OmsC_Qm_Prec_Streaming_Multimedia   = 4,
    OmsC_Qm_Prec_Interactive_Multimedia = 5,
    OmsC_Qm_Prec_Interactive_Voice      = 6,
    OmsC_Qm_Prec_Reserved          		= 7
    } OmsT_Qm_Prec;

/* Enum for IP ToS i.e. middle 4 bits (1,2,3,4 bit) in the Tos Byte	*/
typedef enum OmsT_Qm_IP_Tos
    {
    OmsC_Qm_IP_Tos_Unspecified     = -1,
    OmsC_Qm_All_Normal             = 0,
    OmsC_Qm_Minimize_Monetary_Cost = 1,
    OmsC_Qm_Maximize_Reliability   = 2,
    OmsC_Qm_Maximize_Throughput    = 4,
    OmsC_Qm_Minimize_Delay		   = 8
    } OmsT_Qm_IP_Tos;

/* Enum for IP Precedence i.e. MSB three bits in the Tos Byte	*/
typedef enum 
	{
	OmsC_Qm_Dscp_Unspecified = -1,
	OmsC_Qm_Dscp_AF11	= 40,
    OmsC_Qm_Dscp_AF12   = 48,
    OmsC_Qm_Dscp_AF13   = 56,
    OmsC_Qm_Dscp_AF21   = 72,
    OmsC_Qm_Dscp_AF22   = 80,
    OmsC_Qm_Dscp_AF23 	= 88,
    OmsC_Qm_Dscp_AF31   = 104,
    OmsC_Qm_Dscp_AF32   = 112,
    OmsC_Qm_Dscp_AF33   = 120,
    OmsC_Qm_Dscp_AF41   = 136,
    OmsC_Qm_Dscp_AF42   = 144,
    OmsC_Qm_Dscp_AF43   = 152,
    OmsC_Qm_Dscp_EF     = 184
	} OmsT_Qm_Dscp;

typedef enum
    {
    OmsC_Qm_Send_Packet         = 0,
    OmsC_Qm_Dropped_Packet      = 1,
    OmsC_Qm_Queued_Packet       = 2,
	OmsC_Qm_Dequeue_Abort		= 3,
	OmsC_Qm_Dequeue_Packet		= 4,
	OmsC_Qm_Invalid_Signal	
    } OmsT_Qm_Signal;

typedef enum
	{
	OmsC_Qm_IP	= 0,
	OmsC_Qm_ATM,
	OmsC_Qm_STB,
	OmsC_Qm_UMTS,
   	OmsC_Qm_Max_Arch_Types	
	} OmsT_Qm_Arch_Type;

typedef enum
	{
	OmsC_Qm_Min_Attrib_Type = -1,
	OmsC_Qm_Weight = 0,
	OmsC_Qm_LLQ_Rate_Limit,
	OmsC_Qm_Burst_Size_Bytes,
	OmsC_Qm_Byte_Count,
	OmsC_Qm_Max_Size,
	OmsC_Qm_RSVP_Bandwidth,
	OmsC_Qm_Queue_Type,
	OmsC_Qm_Pool_Type,
	OmsC_Qm_MTU_Size,
	OmsC_Qm_RED_Status, /* RED attribs should be the last group */
	OmsC_Qm_RED_Match_Property,
	OmsC_Qm_RED_Match_Value,
	OmsC_Qm_RED_Exp_Weight_Factor,
	OmsC_Qm_RED_Min_Threshold,
	OmsC_Qm_RED_Max_Threshold,
	OmsC_Qm_RED_Prob_Denominator,
	OmsC_Qm_Max_Attrib_Type 
	} OmsT_Qm_Attribute_Type;

typedef enum OmsT_Qm_Stat_Index
	{
	OmsC_Qm_Buffer_Size_Bytes		= 0,
	OmsC_Qm_Buffer_Size_Packets		= 1,
	OmsC_Qm_Buffer_Queuing_Delay	= 2,
	OmsC_Qm_Traffic_Sent_Pps		= 3,
	OmsC_Qm_Traffic_Sent_Bps		= 4,
	OmsC_Qm_Traffic_Rcvd_Pps		= 5,
	OmsC_Qm_Traffic_Rcvd_Bps		= 6,
	OmsC_Qm_Traffic_Dropped_Pps		= 7,
	OmsC_Qm_Traffic_Dropped_Bps		= 8,
	OmsC_Qm_Queuing_Delay_Jitter	= 9,
	OmsC_Qm_RED_Avg_Queue_Size		= 10,
	OmsC_Qm_Max_Stat_Index			= 11 	/* must remain last */
	} OmsT_Qm_Stat_Index;	

typedef enum
	{
	OmsC_Qm_Micro_Sim_Packet,
	OmsC_Qm_Real_Packet,
	OmsC_Qm_No_Packet
	} OmsT_Qm_Packet_Type;

typedef enum
	{
	OmsC_Qm_Equals = 0,	
	OmsC_Qm_Gt,
	OmsC_Qm_Lt,
	OmsC_Qm_Not_Equals		
	} OmsT_Qm_Match_Operator;

typedef enum
	{
	OmsC_Qm_Match_All,
	OmsC_Qm_Match_Any
	} OmsT_Qm_Match_Type;

typedef enum
	{
	OmsC_Qm_Classifier_Global_Config,
	OmsC_Qm_Classifier_Class_Map,
	OmsC_Qm_Classifier_Single_Match_Property
	} OmsT_Qm_Classifier_Type;

typedef enum
	{
	OmsC_Action_Transmit  = 0,
	OmsC_Action_Drop      = 1,
	OmsC_Action_Continue  = 2,
	OmsC_Action_Unchanged = 3
	} OmsT_Qm_Action_Type;	

typedef enum
	{
	OmsC_Rate_Limit_Conform 	= 0,
	OmsC_Rate_Limit_Exceed 		= 1,
	OmsC_Rate_Limit_Violate 	= 2,
	OmsC_Rate_Limit_Max_Outcomes= 3
	} OmsT_Qm_Policer_Outcome;



/***** (SECTION -- Data structures) *******/

/* This structure defines the main characteristics of a 	*/
/* packet so that it should be sent to the correct queue.   */
typedef struct IpT_Pkt_Info
    {
    int         	drop_precedence;/* Used by RED while dropping packets.  */
    OmsT_Qm_Tos 	tos;            /* Type of Service of the packet.       */
    int         	protocol;       /* protocol of the packet.(TCP/UDP/etc.)*/
    InetT_Address 	source_address; /* source_address of the packet.        */
    InetT_Address 	dest_address;   /* destination address of the packet.   */
    int         	source_port;    /* source port of the packet.           */
    int         	dest_port;      /* destination port of the packet.      */
    int         	incoming_iface; /* Incoming interface for the packet.   */
	int				queue_id;		/* Queue to which this packet belongs.	*/
	int				CE;
	int				ECT;
	int				packet_size;
	int             loss_priority;
    int             queue_number; 	
	char *          class_name;
	char *          policer_name;
	Boolean			pk_fragment;
	Packet*			pkptr;
    } IpT_Pkt_Info;

typedef struct AtmT_Pkt_Info
	{
	int			queue_id;
	Boolean		sop;
	Boolean		eop;
	Boolean		cop;
	int			vpi;
	int			vci;
	} AtmT_Pkt_Info;

typedef union 
	{
	IpT_Pkt_Info	ip_pkt_info;
	AtmT_Pkt_Info	atm_pkt_info;
	} OmsT_Qm_Pkt_Info;

typedef struct
    {
    List*   value_lptr;               /* List to hold values in chronological     */
	                                  /* order while operating in micro-sim mode. */
    OmsT_Dim_Stat_Handle  shandle;    /* Handle to statistic - always check for   */
	                                  /* its validity using oms_dim_stat_support. */
    } OmsT_Qm_Stat_Handle;

/* Time and value combinations stored in a list */
/* for different statistics while in mu-sim mode*/
typedef struct
    {
    double      time;
    double      value;
    } OmsT_Qm_Stat_Value;

typedef OmsT_Qm_Stat_Handle OmsT_Qm_Stats [OmsC_Qm_Max_Stat_Index];

/* Forward declarations */
typedef struct OmsT_Qm_Queue_Pool 	OmsT_Qm_Queue_Pool;
typedef struct OmsT_Qm_Mu_Sim_Vars 	OmsT_Qm_Mu_Sim_Vars;
typedef struct OmsT_Qm_Attributes	OmsT_Qm_Attributes;
typedef struct OmsT_Qm_Info			OmsT_Qm_Info;

/*V ---------------------------------------------------------------------------- V*/
/*############# Qm_Queue_Info: run-time variables for each queue ###############*/
/*V ---------------------------------------------------------------------------- V*/
typedef struct 
    {
	/* Refr to parent queue pool; Should be first member */
	OmsT_Qm_Queue_Pool*	parent_queue_pool_ptr; 

	int                 queue_index;            /* Index of the queue                   */
    OmsT_Buffer_Handle	buffer_handle;  		/* Buffer handle to store packets.		*/
	void* 				drop_policy_vars_ptr;	/* Drop policy (eg: RED, EPD) variables */   
	void*				qscheme_vars_ptr; 		/* Queuing scheme specific run-time vars*/
    OmsT_Qm_Stats    	queue_stats;       		/* Stathandles for various queue stats	*/
    OmsT_Stat_Data*  	qdelay_stat_data_ptr;   /* Maintain samples for queue delay 	*/
    OmsT_Qm_Pkt_Info 	pkt_info;               /* IP specific packet info 				*/
	Boolean				queue_to_delete;
	Boolean				stats_regd;				/* Statistics registered for this queue	*/
    Boolean				bgutil_active;          /* Indicates if a queue carries 		*/
                                                /* bgutil traffic.              		*/
	
    /* Members for micro-sim convergence : reqd @ highest hierarchy only ??? 			*/
	OmsT_Qm_Mu_Sim_Vars*	mu_sim_vars_ptr;

    } OmsT_Qm_Queue_Info;


struct OmsT_Qm_Queue_Pool
	{
	/* Refr to parent queue pool; Should be first member */
	OmsT_Qm_Queue_Pool*	parent_queue_pool_ptr; 

	/* Array of queue_infos in this pool */
	OmsT_Qm_Queue_Info**	queue_info_parray;

	/* Array of subq pools in this pool */
	OmsT_Qm_Queue_Pool**	queue_pool_parray;

	/* Static attributes corresponding to array queues */
    OmsT_Qm_Attributes*	attributes_ptr;         

	/* Buffer (main pool or sub-pool) supply for queues in this pool */	
	OmsT_Buffer_Pool_Handle buffer_pool_handle;

	/* Queuing scheme of queues in this pool */
    OmsT_Qm_Queuing_Scheme 	queue_processing_scheme; 	

	/* Queue scheme specific run time vars  */
	/* These vars are in accordance to the  */
	/* qscheme of the parent of this pool   */
	/* if any. Any vars related to the      */
	/* scheme with which this services the  */
	/* pools or the queues within it are    */
	/* other than the ones specified here   */
	void*                   qscheme_vars_ptr;

	/* Queue which is currently serviced.   */
    int                     queue_to_service;       

	/* reference to main queue mgmt info DS */
	OmsT_Qm_Info*	qmgmt_info_ptr;

	/* WFQ variables common across all queues in this pool */
    double                  total_weight;           /* Total weight of all the queues.      */
    double                  last_real_time;         /* Time of last event (arrival or send) */
    double                  last_virtual_time;      /* Virtual time of last event.          */
    int                     total_active_weight;    /* Sum of active queues weights.        */

	/* CQ variables common across all queues in this pool */
    OpT_Packet_Size         cq_current_byte_count;  

	
	/* WRR variables common across all queues in this pool */
	double                  queue_counter_sum;
	double                  queue_weight_sum;

	};


/* ---------------------------------------------*/
/*                                              */
/*         Per-Q run time variables 			*/ 
/*                                              */
/* ---------------------------------------------*/
struct OmsT_Qm_Mu_Sim_Vars
	{
    /** Members used for micro-sim **/
    double                      next_pkt_arrival_time;  /* Time of next packet arrival  */
    OmsT_Bgutil_Routed_State*   bgutil_routed_state_ptr;/* Bgutil state information     */

    /* Members for micro-sim convergence */
    OmsT_Stat_Data*     qsize_stat_data_ptr;   /* Maintain samples for mean/var calc*/
    double              last_action_time;      /* Last enqueue or dequeue time.		*/

    /* First three rows with indices (0,1,2) are used to store  */
	/* [mean q_size,std_dev] sampled at every TAU.			    */
    /* ROW 3 : COL 0 --> Number of times, convergence check has */
    /*                   has been performed for this queue.     */
    /* ROW 3 : COL 1 --> Random q_size (N*) measured at time T* */
	/*          	     used during forwardfill on convergence.*/       
    double              convergence_stats [MAX_CGENCE_ROWS][MAX_CGENCE_COLS];

    /* Array to store difference in time between T* and */
    /* each packet's arrival time.                      */
    double* arrival_time_array;

    /* Array of virtual arrival time stored for the first 10 of */
    /* N* packets at time T*. Will be used on forwardfill after */
    /* detecting convergence in the WFQ scheme.                 */
    double* vat_array;

	};

/* Structure for storing LLQ variables. */
typedef struct
	{
	/*----- Per-Q run-time vars for PQ */
    double  last_update_time;       
    int  	num_tokens; 		/* Number of tokens currently in the bucket. */
	} OmsT_Qm_PQ_Vars;


typedef struct
	{
	/*----- Per-Q run-time vars for WFQ */
    double  previous_finish_time;       /* Previous finish time.            */
    double  finish_time;                /* finish_time of the packet.       */
	} OmsT_Qm_WFQ_Vars;


typedef struct
	{
	/*----- Per-Q run-time vars for RED*/
	double  average_queue_size;
	double  start_idle_time;
	} OmsT_Qm_RED_Vars;


typedef struct
	{
	/*---- Per-Q run-time vars for WRR */
	int    queue_counter;
	int    queue_weight;
	} OmsT_Qm_WRR_Vars;

typedef struct
	{
	/*---- Per-Q run-time vars for RR */
	int    next_queue;
	} OmsT_Qm_RR_Vars;

typedef struct
	{
	/*---- Per-Q run-time vars for DWRR_MDRR_MWRR */
	OpT_Packet_Size     deficit_counter;
	} OmsT_Qm_XXRR_Vars;

/* -------------------------------------------------*/
/*                                              	*/
/*      Per-Q static IP attributes (user confgd)	*/ 
/*                                              	*/
/* -------------------------------------------------*/
struct OmsT_Qm_Attributes
    {
    int         pool_type;                  /* Type of the pool.                    */
    int        	no_queues;                  /* Number of queues or queue sub-pools  */
	int         default_queue;              /* Default queue for queuing packets.   */
    int        	max_total_no_buf_pkts;      /* Maximum number of buffered packets.  */
	int*        priority_mapping;           /* Mapping of priority labels to queue id's  */
    void**	    queue_configuration;        /* Queue parameters stored as an array  */
                                            /* Each index relates to a queue        */
    List        classification_list;        /* Criteriae to classify packets.       */
    };

/* Drop policy parameters for each IP queue (user confgd) */
typedef struct
	{
	/* RED/WRED match property from the RED/WRED profiles table. Can be one of three   */
	/* values: Discard Class, DSCP, Precedence. The value indicates the criterion used */
	/* for traffic policing. The actual parameters for the policing are help in the    */
	/* structure member red_params_ptr of type OmsT_Qm_RED_Queue_Params below.         */
    OmsT_Qm_Property_Type  match_property;	
   
    int     exponential_weight_factor;      /* Parameter used to compute the average    */
                                            /* queue size.                              */
    Boolean	ce_marking;					    /* CE marking is needed for ECN support. If */
											/* enabled, dgrams are marked, not dropped. */
    
    /* List of OmsT_Qm_RED_Class_Params *, one for each match value.  For example, if    */
	/* red_match_property is DSCP, then one list memeber carries the parameters for AF11,*/ 
	/* another for AF12, etc.                                                            */
    List  *red_class_params_lptr;	         
    
    } OmsT_Qm_RED_Queue_Params;


/* Drop policy parameters for each class in an IP queue (user confgd) */
typedef struct
	{
    /* If the red_match_property in OmsT_Qm_IP_Queue_Configuration is DSCP, say,          */
	/* then corresponding match_values would be AF11, AF12, EF, etc. Depending on         */
	/* red_match_property, match_value will contain OmsT_Qm_Dscp values, OmsT_Qm_Prec     */
	/* values, or OmsT_Qm_Discard values. The match value must be compared to that of     */
    /* the packet to decide whether the drop policy indicated by this structure applies   */
    /* to the packet.                                                                     */ 
    OmsT_Qm_Tos match_value;

    int         minimum_threshold;            /* When the average queue size is bigger    */
                                              /* than the minimum threshold, packets are  */
                                              /* randomly dropped.                        */
    int         maximum_threshold;            /* When the average queue size is bigger    */
                                              /* than the maximum threshold, all traffic  */
                                              /* is dropped.                              */
    int       mark_probability_denominator;   /* Fraction of the traffic dropped when     */
                                              /* the average queue size reaches the       */
                                              /* maximum threshold.                       */
    } OmsT_Qm_RED_Class_Params;



/*V ---------------------------------------------------------------------------- V*/
/* DS for QUEUE MANAGEMENT of the entire interface */
/*V ---------------------------------------------------------------------------- V*/
typedef struct
	{
    Boolean                 called_by_sue;          /* Flag to indicate queue system update */
    double                  q_clock_time;           /* Clock internal to the q interface    */
    double                  q_tick;                 /* Clock ticks while in retro mode.     */
    int                     num_mu_sim_packets;     /* Number of micro-sim packets in the   */
                                                    /* interface buffers.                   */
	
	int                     cnvg_flags;             /* Contains 5 masked convergence flags  */
	                                                /* indicating the following:            */
	                                                /* 1) Queue sizes in all ques converged */ 
		                                            /* 2) Convergence occured in dequeue    */
		                                            /* 3) Forced convergence occured        */
		                                            /* 4) Convg parameters reset occured    */
		                                            /* 5) Packet has been dropped           */
	
	int                     finish_flags;           /* Contains 2 masked flags:             */
													/* 1) Arrivals done for mu-sim interval */
													/* 2) Departures done for mu-sim intval */	
	
    Boolean                 q_state_freeze;         /* All real pkts serviced and only mu   */
                                                    /* packets exist in a queue.            */
	Evhandle                evhandle;               /* Status of scheduled departure event  */

    double                  next_stat_update_time;  /* Next time mean/std.dev when computed */
    double                  prev_stat_update_time;  /* Last time mean/std.dev when computed */

	double					random_t;				/* A random time chosen in a sampling	*/
													/* interval to take snapshot of all Qs.	*/
    double                  cvg_sampling_intvl;     /* Sampling time for convergence        */
                                                    /* detection. This time grows expon'lly */
	double                  orig_sampling_intvl;    /* Stores the initial value of the      */
	                                                /* convergence sampling interval.       */ 
	int                     cvg_intvl_incr_count;   /* Counts how many times has the cvg    */
	                                                /* sampling interval been increased     */
	                                                /*(doubled) within a microsim.          */
    Pmohandle               stats_pmh;              /* Store (time,data) in a mu-sim and    */
                                                    /* then update stathandles after mu-sim */

    FILE*                   wfq_fptr;               /* Update WFQ info in this file         */
    FILE*                   cvg_fptr;               /* Update convergence info in this file */
	} OmsT_Qm_Mu_Sim_Info;


struct OmsT_Qm_Info
    {
	OmsT_Qm_Queue_Pool*     child_queue_pool_ptr;
	OmsT_Qm_Queue_Pool*		default_queue_pool_ptr;
	OmsT_Qm_Queue_Pool*		qpool_in_service_ptr;

	OmsT_Buffer_Pool_Handle buffer_pool_handle;     /* From which buffers & subpools are allocated */

	OmsT_Qm_Arch_Type		arch_type;				/* IP or ATM ...*/
	void*					arch_info;				/* Architecture specific information	*/
	int                     interface_index;        /* intf for IP and port index for ATM   */
	int *                   layer_type_ptr;         /* Layer type. IP or ATM.               */ 
	double                  static_bg_scaling_ratio;/* Fraction of the link static bgutil   */
	                                                /* assigned  to this queue pool.        */
    double                  service_rate;           /* Service rate of the processor.       */
    double                  max_buffer_size;        /* Maximum buffer in bytes on interface.*/
    Boolean                 rsvp_flag;              /* Indicate whether RSVP is enabled.    */
    Boolean                 processor_busy;         /* Flag to indicate the status of proc  */
    double                  prev_pkt_departure_time;/* Svc compl time of previous packet.   */
	double					prev_pkt_dequeue_time;  /* Dequeue time of previous packet.		*/
	Evhandle				dequeue_evhandle;		/* Evhandle for previous pkt svc compl.	*/
	OmsT_Qm_Queuing_Scheme	queue_processing_scheme;/* Queuing scheme of this interface		*/

    /************ Members used to communicate with QM client ****************/
    OmsT_Qm_Signal          signal;                 /* QM signal to the invoker process     */
    Prohandle               invoker_prhandle;       /* Process handle of the QM pkg invoker */
    Packet*                 sending_packet_ptr;     /* Packet to be sent out of IP interface*/

    /************ Members used for micro-sim ****************/
    Boolean                 iface_bgutil_active;    /* Indicate if an interface has bgutil  */
	OmsT_Qm_Mu_Sim_Info*	mu_sim_info_ptr;
	OmsT_Bgutil_Static_State* static_util_ptr;      /* Pointer to link static bgutil load.  */ 
	};


/* Used in OmsT_Qm_Property_Definition  */
/* for storing multiple match values of */
/* the same type.                       */ 
typedef struct 
	{
    short    num_entries;
    short *  value_array;
	} OmsT_Qm_Values_Table;


typedef struct 
	{
	OmsT_Qm_Property_Type 	property;
	OmsT_Qm_Match_Operator	match_operator;	
    OmsT_Qm_Values_Table    table;  /* stores multiple values of the same type. */
	union
		{
		void*			ip_acl_lptr; /* resolve to list reference */
		char*           route_map_name; 
		OmsT_Qm_Tos		tos; /* Overloaded to store DSCP, Precedence, ToS */		
		int				packet_size;
		short			incoming_intf;
		short			allow_all_ip_pkts;
		short			port_number;
		short			source_port;
		short			dest_port;
		short			protocol;
		short           queue_number; 
		} value;	
	} OmsT_Qm_Property_Definition;



typedef struct
	{
	char *                          class_name;
	int 							num_of_match_props;
	OmsT_Qm_Property_Definition* 	property_definition_tbl;
	OmsT_Qm_Match_Type 				match_type;
	} OmsT_Qm_Class_Map;

typedef struct
	{	
    OmsT_Qm_Tos 		tos;            /* Type of Service of the packet.       		*/
    int         		protocol;       /* Protocol of the packet.             	 		*/
    InetT_Address_Range src_ip_range;	/* Source range of the packet.        			*/
    InetT_Address_Range dst_ip_range;	/* Destination range of the packet.  			*/	
    int         		source_port;    /* Source port of the packet.           		*/
    int         		dest_port;      /* Destination port of the packet.      		*/
    int         		incoming_iface; /* Incoming interface of the packet.    		*/
	} OmsT_Qm_Global_Config_Classifier;
	
typedef struct
	{
	OmsT_Qm_Classifier_Type	classifier_type;
	
	union
		{
		OmsT_Qm_Class_Map					class_map;		
		OmsT_Qm_Property_Definition 		match_definition;
		OmsT_Qm_Global_Config_Classifier 	global_classifier;
		} classifier_definition;
	
	} OmsT_Qm_Classifier_Criteria;


typedef struct
	{		
	OmsT_Qm_Action_Type				action;
	OmsT_Qm_Property_Definition		set_property;
	} OmsT_Qm_Action_Definition;

/* This structure stores CAR parameters for a class of service.	*/
/* A class of service (COS) allows to classify packet and apply	*/
/* a specific action to each of them.							*/
typedef struct
	{
	OmsT_Qm_Classifier_Criteria	classifier_criteria;
	
	double	average_rate;		/* Data rate contract.							*/
	int	normal_burst_size;		/* Normal burst size allowed before some 		*/
								/* traffic doesn't comply the policy.			*/
	int	excess_burst_size;		/* Excess burst size allowed before ALL traffic	*/
								/* doesn't comply any more.						*/

	/* Action definition for each policer outcome */
	OmsT_Qm_Action_Definition	action_definition_table [OmsC_Rate_Limit_Max_Outcomes];

	} OmsT_Qm_Cos_Definition;


/* Defines a structure for a CAR profile. An array of this structure	*/
/* is created for each interface.										*/
typedef struct
	{
	char *		name;			/* Name of the CAR profile.									*/	
	int			number_of_cos;	/* Number of class of service  (COS) on this interface.		*/
	OmsT_Qm_Cos_Definition*	
				cos_definition;	/* Definition of each class of service on this interface.	*/
	} OmsT_Qm_Car_Profile;


/* Structure maintaining the CAR state information for one class of service (COS).	*/
typedef struct
	{
	double	bucket_size;		/* Contains the current bucket size.		*/	
	double	last_update_time;	/* Last time the bucket size was updated.	*/
	double	actual_debt;		/* Current debt of the COS.					*/ 
	double	compounded_debt;	/* Current compounded debt of the COS.		*/
	} OmsT_Qm_Car_Information;


/* Structure storing all the stathandles for CAR statistics on one interface.	*/
typedef struct
	{
	Stathandle	in_traffic_dropped_in_pps_stathandle;
	Stathandle	in_traffic_dropped_in_bps_stathandle;
	Stathandle	out_traffic_dropped_in_pps_stathandle;
	Stathandle	out_traffic_dropped_in_bps_stathandle;
	} OmsT_Qm_Car_Stat_Info;


/* Structure storing per class packet marking information. */
typedef struct
	{
	short num_set_properties;
	
    OmsT_Qm_Classifier_Criteria    classif_criteria;

	OmsT_Qm_Property_Definition **  set_property_pptr;  /* Array storing set properties. */
	
	} OmsT_Qm_Class_Marking_Info;


/* Structure maintaining interface marking information. */
typedef struct
	{
	short num_classes;
	
	OmsT_Qm_Class_Marking_Info * class_marking_info_ptr;
	
	} OmsT_Qm_Marking_Information;


/***** (SECTION -- Function pointer definitions) *******/
typedef OmsT_Qm_Pkt_Info (* OmsT_Qm_Classifier_Func_Ptr)(Packet*,
	OmsT_Qm_Queue_Pool**, int*);

typedef OmsT_Qm_Info*    (* OmsT_Qm_Info_Assign_Func_Ptr)(int, double, 
	OmsT_Qm_Info*, OmsT_Buffer_Pool_Handle);


/***** (SECTION -- Function pointer definitions, types and their tables) *******/

/* Function types specific to different QM_Client architectures */
typedef enum
	{
	OmsC_Qm_Attribute_Get_Func = 0,
	OmsC_Qm_Enqueue_Test_Func,
	OmsC_Qm_Drop_Policy_Vars_Create_Func,
	OmsC_Qm_Drop_Policy_Vars_Update_Func,
	OmsC_Qm_Drop_Policy_Vars_Delete_Func,
	OmsC_Qm_Dequeue_Time_Get_Func,
	OmsC_Qm_Dequeue_Schedule_Func,
	OmsC_Qm_Dequeue_Test_Func,
	OmsC_Qm_Service_Time_Get_Func,
	OmsC_Qm_Get_Pool_Weight_Func,
	OmsC_Qm_Micro_Sim_Enable_Func,
	OmsC_Qm_Max_Arch_Func_Types			/* should be the last entry */
	} OmsT_Qm_Arch_Func_Types;

/* Global property definition that can be used for initialization */
extern OmsT_Qm_Property_Definition		IP_QOS_DEFAULT_PROPERTY;

/* Function ptr definitions specific to different QM_Client architectures */
typedef Compcode (* OmsT_Qm_Attribute_Get_Func) (OmsT_Qm_Queue_Pool* qpool_ptr, 
	OmsT_Qm_Attribute_Type attrib_type, int q_idx, void* data_ptr);

typedef OmsT_Buffer_Insert (* OmsT_Qm_Enqueue_Test_Func) (OmsT_Qm_Info*, 
	OmsT_Qm_Queue_Info*, Packet*, OmsT_Qm_Pkt_Info);

typedef void (*OmsT_Qm_Drop_Policy_Vars_Create_Func) (OmsT_Qm_Queue_Pool*, 
	OmsT_Qm_Queue_Info*, int);

typedef void (*OmsT_Qm_Drop_Policy_Vars_Update_Func) (OmsT_Qm_Info*, 
	OmsT_Qm_Queue_Pool*, int, double);

typedef void (*OmsT_Qm_Drop_Policy_Vars_Delete_Func) (OmsT_Qm_Queue_Info*);

typedef double (*OmsT_Qm_Dequeue_Time_Get_Func) (OmsT_Qm_Info*, double, double);

typedef void (*OmsT_Qm_Dequeue_Schedule_Func) (Packet*, OmsT_Qm_Queue_Pool*, double);

typedef Boolean (* OmsT_Qm_Dequeue_Test_Func) (OmsT_Qm_Queue_Info *qinfo_ptr);

typedef double (* OmsT_Qm_Service_Time_Get_Func) (OmsT_Qm_Info*, Packet*);

typedef int (* OmsT_Qm_Get_Pool_Weight_Func) (OmsT_Qm_Queue_Pool*);

typedef Boolean (* OmsT_Qm_Micro_Sim_Enable_Func) (OmsT_Qm_Queue_Info*);

typedef Packet* (* OmsT_Qm_Tracer_Info_Analyze_Func) (Packet*, Boolean);

typedef void (* OmsT_Qm_Arch_Void_Func) (void);

/* Global Table to maintain architecture specific functions - declared in oms_qm.ex.c */
extern OmsT_Qm_Arch_Void_Func OmsI_Arch_Specific_Func_Table [OmsC_Qm_Max_Arch_Types] [OmsC_Qm_Max_Arch_Func_Types];

/* Macros to reference functions pointer in the table*/
#define OMS_ATTRIBUTE_GET_FUNC(arch_type)  ((OmsT_Qm_Attribute_Get_Func)\
	OmsI_Arch_Specific_Func_Table [arch_type][OmsC_Qm_Attribute_Get_Func])

#define OMS_ENQ_TEST_FUNC(arch_type) ((OmsT_Qm_Enqueue_Test_Func)\
	OmsI_Arch_Specific_Func_Table [arch_type] [OmsC_Qm_Enqueue_Test_Func])

#define OMS_DEQ_TEST_FUNC(arch_type) ((OmsT_Qm_Dequeue_Test_Func)\
	OmsI_Arch_Specific_Func_Table [arch_type] [OmsC_Qm_Dequeue_Test_Func])

#define OMS_DROP_POLICY_VARS_CREATE_FUNC(arch_type) ((OmsT_Qm_Drop_Policy_Vars_Create_Func)\
	OmsI_Arch_Specific_Func_Table [arch_type] [OmsC_Qm_Drop_Policy_Vars_Create_Func])

#define OMS_DROP_POLICY_VARS_UPDATE_FUNC(arch_type) ((OmsT_Qm_Drop_Policy_Vars_Update_Func)\
	OmsI_Arch_Specific_Func_Table [arch_type] [OmsC_Qm_Drop_Policy_Vars_Update_Func])

#define OMS_DROP_POLICY_VARS_DELETE_FUNC(arch_type) ((OmsT_Qm_Drop_Policy_Vars_Delete_Func)\
	OmsI_Arch_Specific_Func_Table [arch_type] [OmsC_Qm_Drop_Policy_Vars_Delete_Func])

#define OMS_DEQUEUE_TIME_GET_FUNC(arch_type) ((OmsT_Qm_Dequeue_Time_Get_Func)\
	OmsI_Arch_Specific_Func_Table [arch_type] [OmsC_Qm_Dequeue_Time_Get_Func])

#define OMS_PKT_DEQUEUE_SCHEDULE(arch_type) ((OmsT_Qm_Dequeue_Schedule_Func)\
	OmsI_Arch_Specific_Func_Table [arch_type] [OmsC_Qm_Dequeue_Schedule_Func])

#define OMS_SERVICE_TIME_GET_FUNC(arch_type) ((OmsT_Qm_Service_Time_Get_Func)\
	OmsI_Arch_Specific_Func_Table [arch_type] [OmsC_Qm_Service_Time_Get_Func])

#define OMS_GET_POOL_WEIGHT_FUNC(arch_type) ((OmsT_Qm_Get_Pool_Weight_Func)\
	OmsI_Arch_Specific_Func_Table [arch_type] [OmsC_Qm_Get_Pool_Weight_Func])

#define OMS_MICRO_SIM_ENABLE_FUNC(arch_type) ((OmsT_Qm_Micro_Sim_Enable_Func)\
	OmsI_Arch_Specific_Func_Table [arch_type] [OmsC_Qm_Micro_Sim_Enable_Func])

/* Function types specific to different Queueing Schemes */
typedef enum
	{
	OmsC_Qm_Pkt_Deq_Complete = 0,
	OmsC_Qm_Queue_Select,
	OmsC_Qm_Qscheme_Vars_Create,
	OmsC_Qm_Qscheme_Vars_Init,
	OmsC_Qm_Qscheme_Vars_Update_Deq,
	OmsC_Qm_Qscheme_Vars_Update_Enq,
	OmsC_Qm_Qscheme_Vars_Delete,
	OmsC_Qm_Max_Qscheme_Func_Types	/* should be the last entry */
	} OmsT_Qm_Qscheme_Func_Types;

/* Function ptr definitions specific to different Qschemes */
typedef void (* OmsT_Qm_Pkt_Deq_Complete_Func) (OmsT_Qm_Info*, OmsT_Qm_Queue_Pool*, int);

typedef int (* OmsT_Qm_Queue_Select_Func) (OmsT_Qm_Info*, OmsT_Qm_Queue_Pool*);

typedef void (* OmsT_Qm_Qscheme_Vars_Create_Func) (OmsT_Qm_Queue_Info*, OmsT_Qm_Queue_Pool*);

typedef void (* OmsT_Qm_Qscheme_Vars_Init_Func) (OmsT_Qm_Queue_Info*, OmsT_Qm_Queue_Pool*);

typedef void (* OmsT_Qm_Qscheme_Vars_Update_Deq_Func) (OmsT_Qm_Queue_Info*, OmsT_Qm_Queue_Pool*, Packet*);

typedef void (* OmsT_Qm_Qscheme_Vars_Update_Enq_Func) (Packet*, OmsT_Qm_Info*, OmsT_Qm_Queue_Pool*, int);

typedef void (* OmsT_Qm_Qscheme_Vars_Delete_Func) (OmsT_Qm_Queue_Info*, OmsT_Qm_Queue_Pool*);

typedef void (* OmsT_Qm_Qscheme_Void_Func) (void);

/* Global Table to maintain Qscheme specific functions - declared in oms_qm.ex.c */
extern OmsT_Qm_Qscheme_Void_Func OmsI_Qscheme_Specific_Func_Table [OmsC_Qm_Max_Queuing_Schemes] [OmsC_Qm_Max_Qscheme_Func_Types];

/* Macros to reference functions pointer in the table*/
#define OMS_PKT_DEQ_COMPLETE_FUNC(qscheme) ((OmsT_Qm_Pkt_Deq_Complete_Func)\
	OmsI_Qscheme_Specific_Func_Table [qscheme][OmsC_Qm_Pkt_Deq_Complete])

#define OMS_QUEUE_SELECT_FUNC(qscheme) ((OmsT_Qm_Queue_Select_Func)\
	OmsI_Qscheme_Specific_Func_Table [qscheme][OmsC_Qm_Queue_Select])

#define OMS_QSCHEME_VARS_CREATE_FUNC(qscheme) ((OmsT_Qm_Qscheme_Vars_Create_Func)\
	OmsI_Qscheme_Specific_Func_Table [qscheme][OmsC_Qm_Qscheme_Vars_Create])

#define OMS_QSCHEME_VARS_INIT_FUNC(qscheme) ((OmsT_Qm_Qscheme_Vars_Init_Func)\
	OmsI_Qscheme_Specific_Func_Table [qscheme][OmsC_Qm_Qscheme_Vars_Init])

#define OMS_QSCHEME_VARS_UPDATE_DEQ_FUNC(qscheme) ((OmsT_Qm_Qscheme_Vars_Update_Deq_Func)\
	OmsI_Qscheme_Specific_Func_Table [qscheme][OmsC_Qm_Qscheme_Vars_Update_Deq])

#define OMS_QSCHEME_VARS_UPDATE_ENQ_FUNC(qscheme) ((OmsT_Qm_Qscheme_Vars_Update_Enq_Func)\
	OmsI_Qscheme_Specific_Func_Table [qscheme][OmsC_Qm_Qscheme_Vars_Update_Enq])

#define OMS_QSCHEME_VARS_DELETE_FUNC(qscheme) ((OmsT_Qm_Qscheme_Vars_Delete_Func)\
	OmsI_Qscheme_Specific_Func_Table [qscheme][OmsC_Qm_Qscheme_Vars_Delete])

/******* (SECION -- Function Prototypes) *******/
OMSC_EXPORT OmsT_Qm_Info *
Oms_Qm_Info_Create (int interface_index, double speed, 
	OmsT_Qm_Info_Assign_Func_Ptr assign_function_ptr,
	OmsT_Buffer_Pool_Handle buffer_pool, OmsT_Qm_Queuing_Scheme q_scheme,
	Prohandle qm_invoker_prohandle, OmsT_Qm_Arch_Type qm_client_type,
	void* arch_info);

OMSC_EXPORT void
Oms_Qm_Packet_Process (Packet *pkptr, OmsT_Qm_Info* qm_info, 
	OmsT_Qm_Classifier_Func_Ptr classify_func_ptr, 
	OmsT_Qm_Queue_Pool** sel_qpool_pptr, int *enqueue_id_ptr);

OMSC_EXPORT Boolean
Oms_Qm_Packet_Enqueue (Packet* pkptr, OmsT_Qm_Info* qm_info, OmsT_Qm_Queue_Info* q_info_ptr,
	OmsT_Qm_Pkt_Info pkt_info, double insert_time, int enqueue_q_id);

OMSC_EXPORT void
Oms_Qm_Packet_Dequeue (OmsT_Qm_Queue_Pool** qpool_ptr, int* q_id,
	double* svc_compl_t, double* pkt_deq_t);

OMSC_EXPORT int
Oms_Qm_Queue_Size_Get (int queue_id, OmsT_Qm_Queue_Pool *qpool_ptr);

typedef void (* OmsT_Qm_Visited_Func) (OmsT_Qm_Queue_Info*, void*, Boolean*);

OMSC_EXPORT void
oms_qm_visit_all_queues (OmsT_Qm_Queue_Pool* qpool_ptr, 
	OmsT_Qm_Visited_Func visited_func,
	void* data_ptr, Boolean* break_cond_ptr);

OMSC_EXPORT void
oms_qm_initialize_all_pools (OmsT_Qm_Queue_Pool* qpool_ptr, double cur_time);

OMSC_EXPORT void
oms_qm_pool_branch_update (OmsT_Qm_Queue_Info* qinfo_ptr, Packet* pkptr);

OMSC_EXPORT Packet*
oms_qm_packet_extract_handler (OmsT_Qm_Info* qm_info, OmsT_Qm_Queue_Info* qinfo_ptr, 
	int dequeue_id, double* svc_compl_t_ptr, double* deq_t_ptr);

OMSC_EXPORT void
oms_qm_static_bgutil_update (void * data_ptr, int q_id);

OMSC_EXPORT void    
oms_qm_package_init (void);

/* -------------------------------------------------*/
/*** RED algorithm specific functions ***/
/* -------------------------------------------------*/
OMSC_EXPORT Boolean 
oms_qm_red_packet_drop (double	avge_queue_size, int red_status,
	OmsT_Qm_RED_Queue_Params* red_params_ptr, int dscp);

OMSC_EXPORT void
oms_qm_red_vars_create (OmsT_Qm_Queue_Pool* qpool_ptr, 
	OmsT_Qm_Queue_Info* qinfo_ptr, int qindex);

OMSC_EXPORT void
oms_qm_red_variables_update (OmsT_Qm_Info* qm_info, OmsT_Qm_Queue_Pool* qpool_ptr, 
	int q_id, double current_time);

OMSC_EXPORT void
oms_qm_red_variables_delete (OmsT_Qm_Queue_Info* qinfo_ptr);

OMSC_EXPORT void
Oms_Qm_Average_Queue_Size_Update (OmsT_Qm_Queue_Info* queue_info_ptr, 
	int exp_weight_factor);

/* -------------------------------------------------*/
/*** Statistics related procedures.			***/
/* -------------------------------------------------*/

OMSC_EXPORT void
oms_qm_statistic_set (OmsT_Qm_Queue_Info* qinfo_ptr, 
	OmsT_Qm_Stat_Index stat_index, OmsT_Dim_Stat_Handle  shandle_ptr);

/*--------------------------------------------------*/
/*** Dummy Functions                              ***/
/*--------------------------------------------------*/
OMSC_EXPORT void
oms_qm_qscheme_stub (void);

OMSC_EXPORT void
oms_qm_arch_stub (void);

OMSC_EXPORT int
oms_qm_stat_time_value_compare (const void *stat_value_ptr_1,
	const void* stat_value_ptr_2);

OMSC_EXPORT void
oms_qm_statistics_store (OmsT_Qm_Info* qm_info,
	OmsT_Qm_Queue_Info* q_info_ptr, double stat_time, 
	double q_delay, double pk_size_bits);

OMSC_EXPORT void
oms_qm_statistics_update (OmsT_Qm_Queue_Info* q_info_ptr, 
	double q_delay, Packet* pkptr, OmsT_Qm_Signal signal);

/* -------------------------------------------------*/
/*** 	Queuing Scheme specific procedures 		  ***/
/* -------------------------------------------------*/

/*** Procedures invoked on completion of packet service */

/*** Procedures to select next queue based on each queuing scheme */
OMSC_EXPORT int
Oms_Qm_FIFO_Queue_Select (OmsT_Qm_Info* qm_info, OmsT_Qm_Queue_Pool* qpool_ptr);

OMSC_EXPORT int
Oms_Qm_Pq_Queue_Select (OmsT_Qm_Info* qm_info, OmsT_Qm_Queue_Pool* qpool_ptr);

OMSC_EXPORT int
Oms_Qm_Cq_Queue_Select (OmsT_Qm_Info * qm_info, OmsT_Qm_Queue_Pool* qpool_ptr);

OMSC_EXPORT int
Oms_Qm_Wfq_Queue_Select (OmsT_Qm_Info* qm_info, OmsT_Qm_Queue_Pool* qpool_ptr);

OMSC_EXPORT int
Oms_Qm_RR_Queue_Select (OmsT_Qm_Info* qm_info, OmsT_Qm_Queue_Pool* qpool_ptr);

OMSC_EXPORT int
Oms_Qm_WRR_Queue_Select (OmsT_Qm_Info* qm_info, OmsT_Qm_Queue_Pool* qpool_ptr);

OMSC_EXPORT int
Oms_Qm_XXRR_Queue_Select (OmsT_Qm_Info* qm_info, OmsT_Qm_Queue_Pool* qpool_ptr);


/*** Procedure to allocate memory which stores queue scheme specifics ***/
OMSC_EXPORT void
Oms_Qm_Pq_Vars_Create (OmsT_Qm_Queue_Info* qinfo_ptr, OmsT_Qm_Queue_Pool* pool_ptr);

OMSC_EXPORT void
Oms_Qm_Wfq_Vars_Create (OmsT_Qm_Queue_Info* qinfo_ptr, OmsT_Qm_Queue_Pool* pool_ptr);

OMSC_EXPORT void
Oms_Qm_WRR_Vars_Create (OmsT_Qm_Queue_Info* qinfo_ptr, OmsT_Qm_Queue_Pool* pool_ptr);

OMSC_EXPORT void
Oms_Qm_XXRR_Vars_Create (OmsT_Qm_Queue_Info* qinfo_ptr, OmsT_Qm_Queue_Pool* pool_ptr);


/*** Procedure to de-allocate memory which stores queue scheme specifics ***/
OMSC_EXPORT void
Oms_Qm_Pq_Vars_Delete (OmsT_Qm_Queue_Info* qinfo_ptr, OmsT_Qm_Queue_Pool* pool_ptr);

OMSC_EXPORT void
Oms_Qm_Wfq_Vars_Delete (OmsT_Qm_Queue_Info* qinfo_ptr, OmsT_Qm_Queue_Pool* pool_ptr);

/*** Procedure to initialize queue scheme specific variables ***/
OMSC_EXPORT void
Oms_Qm_Cq_Vars_Init (OmsT_Qm_Queue_Info* qinfo_ptr, OmsT_Qm_Queue_Pool* qpool_ptr);

OMSC_EXPORT void
Oms_Qm_Wfq_Vars_Init (OmsT_Qm_Queue_Info* qinfo_ptr, OmsT_Qm_Queue_Pool* qpool_ptr);

OMSC_EXPORT void
Oms_Qm_WRR_Vars_Init (OmsT_Qm_Queue_Info* qinfo_ptr, OmsT_Qm_Queue_Pool* qpool_ptr);

OMSC_EXPORT void
Oms_Qm_XXRR_Vars_Init (OmsT_Qm_Queue_Info* qinfo_ptr, OmsT_Qm_Queue_Pool* qpool_ptr);

/*** Procedures to update queuing scheme specific variables ***/
OMSC_EXPORT void
Oms_Qm_Cq_Vars_Update_Deq (OmsT_Qm_Queue_Info* qinfo_ptr, OmsT_Qm_Queue_Pool* qpool_ptr, Packet* pkptr);

OMSC_EXPORT void
Oms_Qm_Wfq_Vars_Update_Deq (OmsT_Qm_Queue_Info* qinfo_ptr, OmsT_Qm_Queue_Pool* qpool_ptr, Packet* PRG_ARG_UNUSED (pkptr));

OMSC_EXPORT void
Oms_Qm_WRR_Vars_Update_Deq (OmsT_Qm_Queue_Info* qinfo_ptr, OmsT_Qm_Queue_Pool* qpool_ptr, Packet* pkptr);

OMSC_EXPORT void
Oms_Qm_XXRR_Vars_Update_Deq (OmsT_Qm_Queue_Info* qinfo_ptr, OmsT_Qm_Queue_Pool* qpool_ptr, Packet* pkptr);

/*** Procedures to update variables on completion of packet service ***/
OMSC_EXPORT void
Oms_Qm_Wfq_Pkt_Deq_Complete (OmsT_Qm_Info* qm_info, OmsT_Qm_Queue_Pool* qpool_ptr, int q_id);

OMSC_EXPORT void
oms_qm_wfq_virtual_clock_adjust_on_enq (Packet* pkptr, OmsT_Qm_Info* qm_info,
	OmsT_Qm_Queue_Pool* qpool_ptr, int enq_id);


OMSC_EXPORT void
oms_qm_queuing_scheme_name_get (OmsT_Qm_Queuing_Scheme qscheme_index, char* sch_name);

OMSC_EXPORT void
oms_qm_warn (const char* msg_str1);

OMSC_EXPORT void
oms_qm_error (const char* msg_str1, const char* msg_str2);

 
/* -------------------------------------------------*/
/* MU-SIM specific procedures 						*/
/* -------------------------------------------------*/
OMSC_EXPORT Compcode
oms_qm_convergence_check (OmsT_Qm_Info* qm_info, OmsT_Qm_Queue_Info* q_info_ptr, 
	double action_time, /* can be arrival or departure */ double q_size);

OMSC_EXPORT void
oms_qm_per_q_snapshot_data_init (OmsT_Qm_Queue_Info* updt_q_info_ptr, 
	void* data_ptr, Boolean* break_cond_ptr);

OMSC_EXPORT Boolean
oms_qm_is_trace_for_interface_active (int interface_index, const char* trace_string);


/* -------------------------------------------------*/
/* OMS_QM support procedures used for queue-setup	*/
/* -------------------------------------------------*/
OMSC_EXPORT OmsT_Qm_Attributes*
oms_qm_support_attributes_mem_alloc (void);

OMSC_EXPORT char*
oms_qm_support_string_mem_alloc (const char* name);

OMSC_EXPORT OmsT_Qm_Queue_Pool*
oms_qm_support_queue_pool_mem_alloc (void);

OMSC_EXPORT void
oms_qm_support_qpool_array_create (OmsT_Qm_Queue_Pool* qpool_ptr, int num_pools);

OMSC_EXPORT void
oms_qm_support_queues_create (OmsT_Qm_Info* qm_info, OmsT_Qm_Queue_Pool *queue_pool_ptr, 
	int num_queues, OmsT_Buffer_Elements_Factor_Proc elements_factor_proc_v);

OMSC_EXPORT OmsT_Qm_Queue_Info *
oms_qm_support_queue_info_create (OmsT_Buffer_Pool_Handle pool_handle, 
	double qsize_in_pkts, OmsT_Buffer_Elements_Factor_Proc elements_factor_proc_v);

OMSC_EXPORT void
oms_qm_support_queue_add (OmsT_Qm_Info* qm_info, OmsT_Qm_Queue_Pool* qpool_ptr, 
	OmsT_Buffer_Elements_Factor_Proc elements_factor_proc_v);

OMSC_EXPORT void
oms_qm_support_queue_remove (OmsT_Qm_Info* qm_info, OmsT_Qm_Queue_Pool* qpool_ptr, int qindex);

OMSC_EXPORT void
oms_qm_nl_static_bgutil_queue_not_found (void);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif /* _OMS_QM_H_INCLUDED */

