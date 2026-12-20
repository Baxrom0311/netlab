/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/ip_qos_support.h (17140 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_encap_v4.pr.c.
 */
/* ip_qos_support.h						*/
/* Qos routines for IP					*/

/****************************************/
/*  	Copyright (c) 1987-2008		*/
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef	HDR_IP_QOS_SUPPORT_H
#define HDR_IP_QOS_SUPPORT_H

#include	<tcp_seg_sup.h>
#include	<udp_dgram_sup.h>


#ifndef _IP_DGRAM_SUP_H_INCL_ 
#	include	<ip_dgram_sup.h>					/* Access IpT_Dgram_Fields */
#endif
	
#include 	<ip_higher_layer_proto_reg_sup.h> 	/* Routing protocol enums */

#include 	<rsvp.h>

#include 	<oms_qm.h>
#include 	<oms_buffer_pk.h>

#if defined (__cplusplus)
extern "C" {
#endif

/* ---- (SECTION_MD) MACRO DEFINITIONS ---- */
/**********************************************/
/* From RFC 2474,RFC 3168                     */
/*   7   6   5   4   3   2   1   0            */
/* +---+---+---+---+---+---+---+---+          */
/* | precedence|   tos     | ecn   |          */
/* +---+---+---+---+---+---+---+---+          */
/**********************************************/ 

/* Macro to get the first 3 precedence bit of 6 bits IP tos field 	*/
#define IP_PREC_COMPONENT(tos)       (tos & 0xE0)>>5   
/* Macro to get the last 3 tos  bit of 6 bits IP tos field        	*/
#define IP_TOS_COMPONENT(tos)        (tos & 0x1F)>>2   
/* Macro to get the last 2 ECN  bit of 1 byte IP tos field        	*/
#define IP_ECN_COMPONENT(tos)        (tos & 0x03)      

/* Macro to set the first 3 precedence bit of 6 bits IP tos field 	*/
/* 1. Mask the MSB three bits of the ToS value by (tos & 0x1F) 		*/
/* 2. Mask the MSB five bits of the new prec by (new_prec & 0x07)	*/
/* 3. Left Shift the new prec five times ((new_prec & 0x07) << 5)	*/
/* 4. OR the resulting new prec with orig ToS to store new value |	*/ 	
#define IP_PREC_COMPONENT_SET(tos, new_prec)       	((tos & 0x1F) | ((new_prec & 0x07) << 5))
 	
/* Macro to set the LSB 3 tos  bit of 6 bits IP tos field        	*/
/* 1. Mask the middle three bits of the ToS value by (tos & 0xE3)	*/
/* 2. Mask the MSB five bits of the new tos by (new_tos & 0x07)		*/
/* 3. Left Shift the new tos two times by ((new_tos  & 0x07) << 2)	*/
/* 4. OR the resulting new tos with orig ToS to store new value	|	*/ 	
#define IP_TOS_COMPONENT_SET(tos, new_tos)         	((tos & 0xE3) | ((new_tos  & 0x07) << 2))

/* Macro to compare the MSB 3 tos bit of 6 bits IP tos field       */
/* 1. Mask the LSB five bits of the tos value by (tos & 0xE0)		*/
/* 2. Right Shift the new tos 5 times by ((tos & 0xE0) >> 5)  		*/
/* 3. Compare it with prec value by (((tos & 0xE0) >> 5) == prec) 	*/
#define IP_PREC_COMPONENT_MATCH(tos, prec)  		((Boolean) ( (((tos) & 0xE0) >> 5) == (prec)))

/* Macro to compare the LSB 3 tos bit of 6 bits IP tos field   	*/
/* 1. Mask the MSB three bits of the tos value by (tos & 0x1F)		*/
/* 2. Right Shift the new tos 2 times by ((tos & 0x1F) >> 2)  		*/
/* 3. Right shift the four bits of Tos value 1 time, as we just 	*/
/* 	  store the 3 bits in Tos filed but not the LSB bit				*/ 
/* 4. Compare it with tos value by 									*/
/* (((tos & 0x1F) >> 2) == (four_bit_tos >> 1)) 					*/
#define IP_TOS_COMPONENT_MATCH(tos, four_bit_tos)  ((Boolean) ( (((tos) & 0x1F)>>2) == ((four_bit_tos) >> 1) ))   
	
/* Trace for IP-QoS specific actions */
#define LTRACE_IP_QOS   (op_prg_odb_ltrace_active ("ip_qos"))

/* RSVP specific macro definitions */
#define     OMSC_RSVP_TOTAL_BYTE_COUNT	200000
#define 	OMSC_QUEUE_DELETED_BY_RSVP	-10

/* ---- (SECTION_SC) SYMBOLIC CONSTANTS ---- */

/* ---- (SECTION_DT) DATA TYPES ---- */

typedef enum
    {
	IpC_QoS_Unknown		       = -1,
	IpC_QoS_Custom_Queuing     =  1,
	IpC_QoS_Dropping           =  2,
    IpC_QoS_DWFQ_Class_Based   =  3,
	IpC_QoS_DWRR               =  4,
	IpC_QoS_FIFO               =  5,
	IpC_QoS_MDRR               =  6,
	IpC_QoS_MWRR               =  7,
	IpC_QoS_Policing           =  8,
	IpC_QoS_Inbound_Policing   =  9,
	IpC_QoS_Outbound_Policing  = 10,
	IpC_QoS_Priority_Queuing   = 11,
	IpC_QoS_RED                = 12,
	IpC_QoS_Traffic_Class      = 13,
	IpC_QoS_Traffic_Policy     = 14,
	IpC_QoS_In_Traffic_Policy  = 15,
	IpC_QoS_Out_Traffic_Policy = 16,
	IpC_QoS_Traffic_Shaping    = 17,
	IpC_QoS_WFQ_Class_Based    = 18,
	IpC_QoS_WFQ_Flow_Based     = 19,
	IpC_QoS_Max_Scheme_Type    = 20 
    } IpT_QoS_Scheme_Type;


typedef enum
    {
	IpC_No_Queuing			= OmsC_Qm_No_Queuing,
    IpC_FIFO_Queuing        = OmsC_Qm_FIFO_Queuing,
    IpC_WFQ_Queuing         = OmsC_Qm_WFQ_Queuing,
    IpC_Priority_Queuing    = OmsC_Qm_Priority_Queuing,
    IpC_Custom_Queuing      = OmsC_Qm_Custom_Queuing,
	IpC_WRR_Queuing 		= OmsC_Qm_WRR_Queuing,
	IpC_RR_Queuing			= OmsC_Qm_RR_Queuing,
	IpC_MWRR_Queuing		= OmsC_Qm_MWRR_Queuing,
	IpC_DWRR_Queuing		= OmsC_Qm_DWRR_Queuing,
	IpC_MDRR_Queuing		= OmsC_Qm_MDRR_Queuing,
	IpC_Max_Queuing_Scheme	
    } IpT_Queuing_Scheme;


typedef enum
    {
	IpC_QoS_Profile_List,
	IpC_QoS_Policy_List,
	IpC_QoS_Marking_List,
	IpC_QoS_Class_List 
    } IpT_QoS_List_Type;


typedef struct
	{
	char *   class_name;
	char *   profile_name;
	
	}IpT_QoS_Policy_Entry;


typedef struct
	{
	char *   class_name;

	OmsT_Qm_Property_Definition	*  set_property_ptr;
	
	}IpT_QoS_Marking_Entry;


typedef struct
	{
	char *   class_name;		
	List	 set_property_list;
	
	}IpT_QoS_Class_Marking_Info;


typedef struct
	{
	char *   policy_name;
	List     scheduling_info_list;
	List     red_info_list;
	List     in_car_info_list;
	List     out_car_info_list;
	List     in_marking_info_list;
	List     out_marking_info_list;
	
	IpT_QoS_Scheme_Type scheduling_type;
	}IpT_QoS_Policy_Info;


typedef struct
	{
	char *   profile_name;
	List *   policy_list_ptr;
	
	IpT_QoS_Scheme_Type type;
	}IpT_QoS_Mechanism_Info;


typedef enum
    {
	IpC_QoS_BW_Type_Not_Used    = -1,
	IpC_QoS_Relative_Bandwidth  = 0,
	IpC_QoS_Absolute_Bandwidth  = 1,
	IpC_QoS_Remaining_Bandwidth = 2
    }IpT_QoS_Bandwidth_Type;

typedef struct
	{
	char *                       iface_name;
	int                          hold_q_capacity; 
	int                          buffer_size;
	double                       reserved_bandwidth;
	IpT_QoS_Bandwidth_Type       bandwidth_type;
	IpT_QoS_Mechanism_Info *     in_car_info;
	IpT_QoS_Mechanism_Info *     out_car_info;
	IpT_QoS_Mechanism_Info *	 scheduling_info;
	IpT_QoS_Mechanism_Info *	 red_info;
	IpT_QoS_Mechanism_Info *	 in_shaping_info;	
	IpT_QoS_Mechanism_Info *	 out_shaping_info;	
	List                     	 in_marking_list;
	List                         out_marking_list; 
	}IpT_QoS_Iface_Info;

typedef enum
    {
	IpC_QoS_Scheduling_Profile,
	IpC_QoS_CAR_Profile,
	IpC_QoS_RED_Profile,
    IpC_QoS_Class_Map_Profile,
	IpC_QoS_Shaping
    }IpT_QoS_Profile_Type;



typedef enum
    {
	IpC_QoS_Absolute_Limit  = 0,
	IpC_QoS_Relative_Limt   = 1,
	IpC_QoS_Temporal_Delay  = 2,
	IpC_QoS_Temporal_Value  = 3
    }IpT_QoS_Queue_Limit_Type;

typedef struct
	{
    char *   profile_name;
	void *   profile_ptr;
	void *   llq_profile_ptr;
	}IpT_QoS_Profile_Entry;


typedef struct
	{
	List *   scheduling_profiles_lptr;
	List *   sched_profiles_with_RED_lptr;
   	List *   fw_class_to_q_number_map;  	
	List     car_profiles_list;
    List     red_profiles_list;	
	List	 class_map_profiles_list;
	Objid *  attr_objid_ptr;	
	
	struct IpT_Rte_Module_Data    * module_data_ptr;
	PrgT_String_Hash_Table * profile_name_to_objid_htable_ptr;
	}IpT_QoS_Profiles_Dbase;


typedef struct
	{
	char *                      iface_name;
	char *                      q_profile_name;
	int                         buffer_size;
	double                      reserved_bandwidth;
	
	IpT_QoS_Bandwidth_Type      bandwidth_type;
	IpT_Queuing_Scheme          queuing_scheme;
	
	/* Store the incoming CAR profiles for all the interfaces.	 */
	OmsT_Qm_Car_Profile *		car_incoming_profile_ptr;
	/* Stores the traffic status (token bucket size) for each	 */
	/* COS (Class of Service in each incoming CAR profile.		 */
	OmsT_Qm_Car_Information *	car_incoming_info_ptr;
	/* Store the outgoing CAR profiles for all the interfaces.	 */
	OmsT_Qm_Car_Profile *		car_outgoing_profile_ptr;
	/* Stores the traffic status (token bucket size) for each	 */
	/* COS (Class of Service) in each outgoing CAR profile.		 */
	OmsT_Qm_Car_Information *	car_outgoing_info_ptr;
	
	/* Stores the incoming marking information for the interface.*/
	OmsT_Qm_Marking_Information * marking_incoming_info_ptr;
	/* Stores the outgoing marking information for the interface.*/
	OmsT_Qm_Marking_Information * marking_outgoing_info_ptr;
	
	OmsT_Qm_Attributes *        qm_attr_ptr;   
	OmsT_Qm_Attributes *        llq_qm_attr_ptr;
	}IpT_QoS_Iface_Config;

/* This structure is shared by the root process and the child process	*/
/* in charge of the output IP queuing mechanism.						*/
typedef struct
	{
	struct IpT_Rte_Module_Data*
				iprmd_ptr;					/* Module Data of the surronding node.			*/
	int			iface_index;				/* Output interface index.						*/
	Stathandle *locl_pk_dropped_hdl_ptr;	/* Statisitic handle for local packets dropped.	*/
	Stathandle *globl_pk_dropped_hdl_ptr;	/* Statistic handle for global packets dropped.	*/    
	Stathandle *locl_num_pkts_sent_hdl_ptr;	/* Statistic handle for total packets sent.		*/
	Stathandle *locl_num_mcasts_sent_hdl_ptr;	/* Statistic handle for multicast packets sent.	*/
	Stathandle *locl_num_bcasts_sent_hdl_ptr;	/* Statistic handle for Broadcast packats sent.	*/
	OmsT_Bgutil_Routed_State*
				sent_bgutil_state_ptr;		/* Needed to write stats for bgutil.			*/
	double		sent_pk_last_update_time;	/* Needed to write stats for bgutil.			*/
	Boolean		bgutil;						/* To know if bgutil is enabled or not.			*/
	int			statistic_index;			/* index to register queuing statistics.		*/
	int			rsvp_statistic_index;		/* Index to register RSVP statistics.			*/
	RsvpT_TC_Ici_Struct*
				rsvp_request_ptr;			/* RSVP request. (OPC_NIL is not used)			*/	
	} OmsT_Qm_Shared_Memory;

/* IP specific Queue parameters */
typedef struct
    {
	int		q_label;						/* Label used for statistic annotation 		*/

    double  weight;                         /* Weight of the queue for WFQ.             */
    int     byte_count_number;              /* Byte Count Number for Custom Queuing     */
    double  max_size;                       /* Max size of the queue during congestion. */

	IpT_QoS_Bandwidth_Type bandwidth_type;  /* Relative, Absolute, Remaining Percentage.*/ 

	int 	burst_size_bytes;				/* Burst size for LLQ policing.				*/
	
    /* RSVP parameters. */
    double  rsvp_reserved_bandwidth;        /* RSVP allocated bandwidth to this queue.  */

    /* RED parameters.  */
    int	 	red_status;                     /* To enable or disable RED or WRED.        */

	/* RED/WRED match property from the RED/WRED profiles table. Can be one of three    */
	/* values: Discard Class, DSCP, Precedence. The value indicates the criterion used  */
	/* for traffic policing. The actual parameters for the policing are held in the     */
	/* structure member red_params_ptr of type OmsT_Qm_RED_Queue_Params below.          */
    OmsT_Qm_Property_Type  red_match_property;	
 
	OmsT_Qm_RED_Queue_Params*  red_queue_params_ptr;  /* DS to store (W)RED parameters if enabled	*/ 

	} OmsT_Qm_IP_Queue_Configuration;
	

/* Enum for the pool types. The first one is used by the oms qm */
/* package, the rest can be used by IP.                         */
typedef enum
    {
	IpT_Mother_Pool = OMSC_MOTHER_POOL,
	IpT_RSVP_Pool,
	IpT_ToS_Pool,
	IpT_Protocol_Pool,
	IpT_Port_Pool,
	IpT_Fifo_Pool,
	IpT_WFQ_Pool,
	IpT_LLQ_Pool,
	IpT_PQ_Pool,
	IpT_CQ_Pool,
	IpT_MWRR_Pool,
	IpT_DWRR_Pool,
	IpT_MDRR_Pool,
	IpT_Max_Pool_Type
	} IpT_Pool_Type;


/* Classification schemes for each IP queue (user confgd) */
typedef struct
    {
    int         		queue_id;       	/* Queue for which the criteria are applied.	*/
	OmsT_Qm_Classifier_Criteria 
						classifier_criteria;

    } OmsT_Qm_IP_Classification_Criteria;


/* Structure for storing ip specific qos information in OmsT_Qm_Info	*/
typedef struct IpT_Qos_Info
	{
	char *  q_profile_name;
	int     buffer_size;
	double  reserved_bandwidth;
	IpT_QoS_Bandwidth_Type      bandwidth_type;
	
	OmsT_Qm_Attributes * attribs_ptr;
	OmsT_Qm_Attributes * llq_attribs_ptr;
	} IpT_Qos_Info;

/* This structure stores all the stathandles for one queue in one interface.    */
typedef struct
    {
   	/* Indicates whether the stat is registered.        */
    Boolean     stat_is_registered;                
	/* Statistic for queuing delay.                     */
    Stathandle  queuing_delay_stathandle;           
	/* Statistic for traffic dropped in packets/sec.    */
    Stathandle  traffic_dropped_in_pps_stathandle;  
   	/* Statistic for traffic sent in packets/sec.       */
    Stathandle  traffic_sent_in_pps_stathandle;    
	/* Statistic for traffic received in packets/sec.   */
    Stathandle  traffic_received_in_pps_stathandle; 
	/* Statistic for traffic dropped in bits/sec.       */
    Stathandle  traffic_dropped_in_bps_stathandle;  
	/* Statistic for traffic sent in bits/sec.          */
    Stathandle  traffic_sent_in_bps_stathandle;     
	/* Statistic for traffic received in bits/sec.      */
    Stathandle  traffic_received_in_bps_stathandle; 
	/* Average queue size calculated by RED.            */
    Stathandle  red_average_queue_size_stathandle;  

    /* Statistics for current number of bytes and packets taken care    */
    /* of directly by oms_buffer package.                               */
    } OmsT_Qm_Stat_Info;



/* ---- (SECTION_FP) FUNCTION PROTOTYPES ---- */
OMSC_EXPORT Boolean	
Ip_Qos_Car_Policy_Limit (Packet* pkptr, int incoming_interface, 
	OmsT_Qm_Car_Profile* car_profile, OmsT_Qm_Car_Information* car_info);
OMSC_EXPORT void	
Ip_Qos_Pk_Marking_Apply (Packet* pkptr, int incoming_interface, 
	OmsT_Qm_Marking_Information * marking_info_ptr);
OMSC_EXPORT void
ip_qos_sup_functions_register (void);
OMSC_EXPORT OmsT_Qm_Info *		
ip_qos_info_assign (int interface_index, 
	double speed, OmsT_Qm_Info * qm_info, OmsT_Buffer_Pool_Handle pool_handle);
OMSC_EXPORT OmsT_Qm_Info *      
ip_qos_with_rsvp_info_assign (int interface_index, 
	double speed, OmsT_Qm_Info * qm_info, OmsT_Buffer_Pool_Handle pool_handle);
OMSC_EXPORT OmsT_Qm_Pkt_Info
ip_qos_classifier (Packet* pkptr, OmsT_Qm_Queue_Pool** qpool_pptr, 
	int* enq_id_ptr);
OMSC_EXPORT void				
ip_qos_application_type_get (Packet* pkptr, IpT_Dgram_Fields* pk_fd_ptr, 
	int* source_port, int* dest_port);
OMSC_EXPORT OmsT_Qm_Queue_Pool*
ip_qos_queue_pool_create (OmsT_Qm_Info* qm_info,OmsT_Qm_Queuing_Scheme qscheme,
	OmsT_Buffer_Pool_Handle buffer_pool_handle, OmsT_Qm_Attributes* ip_attributes_ptr,
	int create_queues_or_pools) ;
OMSC_EXPORT OmsT_Qm_Attributes *	
ip_qos_attributes_create (int pool_type, int num_queues, 
	int max_num_packets, Boolean create_qconfig);
OMSC_EXPORT OmsT_Qm_IP_Queue_Configuration**
ip_qos_queue_config_mem_alloc (int num_queues);
OMSC_EXPORT OmsT_Qm_IP_Queue_Configuration*
ip_qos_queue_config_element_mem_alloc (void);
OMSC_EXPORT OmsT_Qm_IP_Classification_Criteria *
ip_qos_classification_criteria_create (int queue_id, OmsT_Qm_Tos tos, 
	int protocol, int source_port, int dest_port);
OMSC_EXPORT Compcode
ip_qos_hier_qpool_search (OmsT_Qm_Queue_Pool* qpool_ptr, const IpT_Pkt_Info* pkt_info, 
	int* enq_id_ptr, OmsT_Qm_Queue_Pool** sel_qpool_pptr,
	Packet* pkptr);
OMSC_EXPORT OmsT_Qm_IP_Classification_Criteria*
ip_qos_classify_scheme_mem_alloc (void);
OMSC_EXPORT OmsT_Qm_RED_Queue_Params*
ip_qos_red_queue_params_mem_alloc (void);
OMSC_EXPORT OmsT_Qm_RED_Class_Params*
ip_qos_red_class_params_mem_alloc (void);

OMSC_EXPORT Compcode
ip_qos_attribute_value_get (OmsT_Qm_Queue_Pool* qpool_ptr, 
	OmsT_Qm_Attribute_Type attrib_type, int q_idx, void* data_ptr);
OMSC_EXPORT void
ip_qos_pktinfo_print (Packet* pkptr, OmsT_Qm_Pkt_Info qm_pkt_info);
OMSC_EXPORT void
ip_qos_pk_info_init (IpT_Pkt_Info * pkt_info_ptr);
OMSC_EXPORT OmsT_Buffer_Insert 
ip_qos_packet_enqueue_test (OmsT_Qm_Info* qm_info, OmsT_Qm_Queue_Info* queue_info_ptr,  
	Packet* pkptr, OmsT_Qm_Pkt_Info qm_pkt_info);
OMSC_EXPORT Boolean
ip_qos_packet_dequeue_test (OmsT_Qm_Queue_Info* qinfo_ptr);
OMSC_EXPORT Boolean
ip_qos_micro_sim_enabler (OmsT_Qm_Queue_Info* qinfo_ptr);
OMSC_EXPORT Packet* 
ip_qos_tracer_info_analyzer (Packet* pkptr, Boolean analyze_flag);
OMSC_EXPORT char *
ip_qos_tos_value_to_tos_name_convert (OmsT_Qm_Tos tos_value);
OMSC_EXPORT double
ip_qos_service_time_get (OmsT_Qm_Info* qm_info, Packet* pkptr);
OMSC_EXPORT double
ip_qos_dequeue_time_get (OmsT_Qm_Info* qm_info, double curr_time, double prev_dep_time);
OMSC_EXPORT int
ip_qos_get_pool_weight (OmsT_Qm_Queue_Pool* pool_ptr);
OMSC_EXPORT void
ip_qos_info_process (void * module_data_ptr, List * qos_ifaces_lptr);
OMSC_EXPORT  int *
ip_qos_pq_priority_mapping_obtain (int * priority_label, int num_queues);


#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif


/* End if for protection against multiple includes. */
#endif /* HDR_IP_QOS_SUPPORT_H */

