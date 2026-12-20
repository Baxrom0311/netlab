/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/oms_basetraf_ext.h (11229 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_encap_v4.pr.c.
 */
/* oms_basetraf_ext.h */
/* externally visible definitions for OMS baseline traffic generation package.*/


/****************************************/
/*      Copyright (c) 1986-2008       	*/
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

#ifndef _OMS_BASETRAF_EXT_H_INCL_
#define _OMS_BASETRAF_EXT_H_INCL_

/* Include header files */
#include <oms_data_def_ds_defs.h>
#include <oms_ext_file_support.h>
#include <oms_dim_stat_support.h>
#include <oms_stat_support.h> 

#if defined (__cplusplus)
extern "C" {
#endif

#ifndef		OMSC_EXPORT
#define		OMSC_EXPORT
#endif

/* Constants */

/* Certain routing nodes (e.g. bridges) will broadcast 				*/
/* packets addressed to nodes which have been silent for the entire */ 
/* simulation. To avoid having basetraf traffic broadcast, we 		*/
/* will have every basetraf destination send a packet to each of	*/
/* its sources.  We will set the end_time of the basetraf event		*/
/* equal to this constant to indicate this is a destiation to 		*/
/* source event.													*/
#define OMSC_BASETRAF_DEST_TO_SRC_EVENT -1.0

/* Define an upper limit to the number of flow-based bgutil statistics	*/
/* available as simulation output.										*/
#define OMSC_BASETRAF_FLOW_STAT_DIM_LIMIT	100

/* Define a constant indicating the usage of default settings for  */
/* the number of tracer packets per interval.                      */
#define OMSC_BASETRAF_DEFAULT_NUM_TR_PKTS    -1

/* Defaults used for background traffic parsing */
#define NEVER_START 				-2.0
#define DEFAULT_TRAFFIC_START_TIME	-1.0

/* Constants to determine the way how packet sizes are   */
/* calculated from the bits/packets per second profiles. */
#define OMSC_BASETRAF_PK_SIZE_PER_INTERVAL    -1.0
#define OMSC_BASETRAF_PK_SIZE_TIME_AVERAGE    -2.0
	
	
/* Destination object ID for multicast destinations.	*/
#define OMSC_BASETRAF_MCAST_DEST_OBJID	0

#define oms_basetraf_pkt_dest_handle(bgutil_pkptr,local_incoming_ete_stathandle,per_protocol_tracer_ete_stathandle) \
	oms_basetraf_pkt_dest_process(bgutil_pkptr,local_incoming_ete_stathandle,per_protocol_tracer_ete_stathandle)
		
/* Typedefs */
typedef enum
	{
	OmsC_Protocol_IP,
	OmsC_Protocol_ATM,
    OmsC_Protocol_TCP,
    OmsC_Protocol_UDP,
    OmsC_Protocol_AAL5,
    OmsC_Protocol_X25,
    OmsC_Protocol_FR,
    OmsC_Protocol_NCP,
	OmsC_Protocol_FC,
	OmsC_Protocol_MPLS,
	OmsC_Protocol_Count,
    OmsC_Protocol_Invalid
	} OmsT_Protocol;

typedef enum
	{
	OmsC_Source_IP = 0,
	OmsC_Source_ATM,
	OmsC_Source_FC,
	OmsC_Source_FR,
	OmsC_Source_MPLS,
	OmsC_Source_Undefined
	} OmsT_Source_Type;  


typedef struct
	{
	double				start_time;
	double				end_time;
	double				bits_per_sec;
	double				packets_per_sec;
	int					conversation_index;
	} OmsT_Basetraf_Event;


/* The following enum is used to determine what */
/* king of route-recording capability has been  */
/* enabled for tracer packets.                  */
typedef enum OmsT_Tracer_RR_Option
    {
    OmsC_Tracer_RR_Disabled = 0,
    OmsC_Tracer_RR_One_Per_Flow,
    OmsC_Tracer_RR_All_Packets
    } OmsT_Tracer_RR_Option;


/* This enum is used to denote different protocol  */
/* layers causing bgutil traffic segmentation.     */
typedef enum OmsT_Tracer_Layer_Type
    { 
	OmsC_Tracer_Ethernet = 0,
    OmsC_Tracer_Frame_Relay,
    OmsC_Tracer_ATM,
    OmsC_Tracer_IP,
	OmsC_Tracer_ESP,
	OmsC_Tracer_ESP_Remove
    } OmsT_Tracer_Layer_Type;

/* Struct used for storing bgutil traffic */
/* segmentation information.              */                      
typedef struct
	{
	OmsT_Tracer_Layer_Type			    layer_type;
    OmsT_Bgutil_Pdf                     pk_size_pdf;
	double								bits_multiplier;
	double								packets_multiplier;
	} OmsT_Tracer_Segm_Info;

/* Struct used during traffic demand parsing stage */
typedef struct
	{
	Objid					dmnd_objid;
	Objid					far_end_objid; 
	PrgT_Profile_Handle		bps_profile_handle; 
	PrgT_Profile_Handle		pps_profile_handle; 
	Boolean					is_traffic_from_vc; 
	double					demand_start_time; 
	double                  traffic_mix;
    double                  pk_size_for_pps_profile;
	} OmsT_Traffic_Demand_Info; 

/* Struct used to store demand statistics handles. */
typedef struct
	{
	double           last_sent_stat_update_time;
	double           last_received_stat_update_time;
	double           last_delay_value;
	
	Stathandle	     ete_delay_hndl;
	Stathandle	     jitter_hndl;
	Stathandle	     traff_sent_bps_hndl;
	Stathandle	     traff_sent_pps_hndl;
	Stathandle	     traff_receiv_bps_hndl;
	Stathandle	     traff_receiv_pps_hndl;
	} OmsT_Basetraf_Demand_Stat_Info;


/* Struct used to store explicit traffic generation */
/* parameters on a demand.                          */
typedef struct
	{
	double				avg_pk_size;
    double				avg_ia_time;
	OmsT_Dist_Handle    ia_time_dist_handle;
	OmsT_Dist_Handle    pk_size_dist_handle;
	} OmsT_Basetraf_Explicit_Traf_Params;


/* For each conversation which has this location as a source, we will 	      */
/* maintain info specific to that conversation, including destination objid,  */
/* destination address, and some sense of the variation in the packet size 	  */
/* The protocol-specific information such as tos for ip and aal_type for atm  */
/* will be included here as void*, and it will be recast and treated elsewhere*/
/* in a protocol-aware part of the code. 								      */
/* For IP, recast protocol info to the type IpT_Conversation_Info.            */
/* For ATM, recast protocol info to the type AtmT_Conversation_Info. 		  */

typedef struct
	{
	void*					protocol_info; 
	Objid					dest_objid;
	Objid                   demand_objid;
	double					pk_size_std_dev;
	double					at_src_flow_id;
    
    int						tracer_pks_per_interval;
	int                     start_overhead_at_layer; 
	Boolean                 model_atm_overhead;
	OmsT_Bgutil_Pdf			ia_time_pdf;
	OmsT_Bgutil_Pdf			pk_size_pdf;
	double					pk_size_var;
	double					ia_time_var;
	double                  explicit_traffic_ratio;
   
	Stathandle						   * ete_delay_stathandle_ptr;
    OmsT_Basetraf_Demand_Stat_Info     * stat_info_ptr;
    OmsT_Basetraf_Explicit_Traf_Params * explicit_traffic_params_ptr;
	} OmsT_Basetraf_Conversation_Info;


/* Struct for storing explicit demand packet information. */
typedef struct
	{
	double			               	 pk_size;
	OmsT_Basetraf_Conversation_Info * conversation_info_ptr;
	} OmsT_Demand_Packet_Info;

typedef struct
	{
	int									event_count;
	int									event_index;
	int									num_conversations;
	OmsT_Basetraf_Event**				event_ptr_array;
	OmsT_Basetraf_Conversation_Info*	conversation_info_array;
	} OmsT_Basetraf_Agenda;


/* Structure used for the bgutil tracer packet format */
struct OmsT_Bgutil_Tracer_Packet_Info
	{
	Objid							src_objid;
	Objid							dest_objid;
	Objid							vc_objid;
	double							flow_id;
	double							hold_time;
    double							generation_idx;
	double							bandwidth;
	double							packets_per_sec;
	double							pk_size_std_dev;
	Stathandle						*ete_delay_stathandle_ptr;
	OmsT_Bgutil_Pdf					pk_size_pdf;
	OmsT_Bgutil_Pdf					ia_time_pdf;
	double							pk_size_var;
	double							ia_time_var;

	/* List storing bgutil traffic segmentation information,  */
    /* elements of type OmsT_Tracer_Segm_Info.                */
    List	               			segmentation_data_list;

	/* Attribute storing the highest layer at which */
	/* segmentation and overhead should be modeled. */                     
    int                             start_overhead_at_layer; 
	
	/* Attribute deciding whether atm overhead is  */ 
	/* modeled for atm traffic demands or not.     */ 
	Boolean                         model_atm_overhead;
	
	/* Struct storing demand related information.   */ 
    OmsT_Basetraf_Conversation_Info * conversation_info;
	};

typedef struct OmsT_Bgutil_Tracer_Packet_Info OmsT_Bgutil_Tracer_Packet_Info; 


/* Prototypes */


OMSC_EXPORT double
oms_basetraf_get_flow_index(void);

OMSC_EXPORT void
oms_prg_string_replace (char** work_str, char* rep_str);

OMSC_EXPORT void
oms_topo_hname_get (Objid  objid, char* hname);

OMSC_EXPORT Compcode
oms_basetraf_node_addr_reg (Objid objid, OmsT_Protocol protocol, void* addr_ptr);

OMSC_EXPORT Compcode
oms_basetraf_node_addr_from_objid (Objid objid, OmsT_Protocol protocol, void** address_pptr);

OMSC_EXPORT Compcode
oms_basetraf_next_event_schedule (OmsT_Basetraf_Agenda* agenda_ptr);

OMSC_EXPORT OmsT_Basetraf_Event*
oms_basetraf_event_data_get (OmsT_Basetraf_Agenda* agenda_ptr);

OMSC_EXPORT void
oms_basetraf_pkt_dest_process (Packet* bgutil_pkptr, Stathandle local_incoming_ete_stathandle,
	Stathandle per_protocol_tracer_ete_stathandle);

OMSC_EXPORT void
oms_basetraf_demand_pkt_dest_handle (Packet* demand_pkptr, Stathandle local_incoming_ete_stathandle,
	Stathandle per_protocol_tracer_ete_stathandle);

OMSC_EXPORT void
oms_basetraf_demand_endsim_stats_update (void * state_ptr, int code);

OMSC_EXPORT void* 
oms_basetraf_support_null_copy_proc (void* data_ptr);

OMSC_EXPORT void  
oms_basetraf_support_null_dealloc_proc (void * PRG_ARG_UNUSED(data_ptr));

OMSC_EXPORT OmsT_Bgutil_Tracer_Packet_Info*
oms_basetraf_support_tracer_pk_mem_alloc (void);

OMSC_EXPORT void
oms_basetraf_support_tracer_pk_dealloc_proc (void * data_ptr);

OMSC_EXPORT void*
oms_basetraf_support_tracer_pk_copy_proc (void * data_ptr);

OMSC_EXPORT  void
oms_basetraf_support_tracer_pk_print_proc (void* trc_pkt_info_ptr, Prg_List* output_lptr);

OMSC_EXPORT OmsT_Tracer_Segm_Info*
oms_basetraf_segm_info_mem_alloc (void); 

OMSC_EXPORT void
oms_basetraf_segm_info_dealloc (void * segm_ino_ptr); 

OMSC_EXPORT void*
oms_basetraf_segm_list_elems_copy (List * original_list_ptr, List * new_list_ptr);

OMSC_EXPORT void
oms_basetraf_segm_list_elems_free (List * list_ptr);

OMSC_EXPORT void
oms_basetraf_support_bgutil_pdf_name_get (OmsT_Bgutil_Pdf bgutil_pdf, char* str_ptr); 		

OMSC_EXPORT void
oms_basetraf_set_bgutil();

OMSC_EXPORT Boolean
oms_basetraf_check_for_bgutil(); 

OMSC_EXPORT Boolean
oms_basetraf_set_bgutil_for_demands(); 

OMSC_EXPORT double*
oms_basetraf_generation_index_get ();

OMSC_EXPORT void
oms_basetraf_bgutil_pdf_details_parse (char* pdf_details_str, OmsT_Bgutil_Pdf* pdf_enum_ptr, double* variance_ptr);

OMSC_EXPORT void
oms_basetraf_demand_dest_list_get (Objid node_objid, OmsT_Protocol protocol, List* out_dmnd_list_ptr, double sim_duration);

OMSC_EXPORT void
oms_basetraf_demand_src_list_get (Objid node_objid, OmsT_Protocol protocol, List* in_dmnd_list_ptr, double sim_duration);

OMSC_EXPORT void 
oms_profile_generate_events (PrgT_Profile_Handle pps_hndl, PrgT_Profile_Handle bps_hndl,
	double start_time, double duration, double delta_t_to_endsim, double growth_factor, int* num_intervals, 
	OmsT_Basetraf_Event** event_list, double* std_dev, int demand_index, double sim_duration, 
	Boolean trace_active, Cmohandle cmo_h, Objid dest_objid, double pk_size_for_pps_profile);

OMSC_EXPORT void
oms_basetraf_event_print (OmsT_Basetraf_Event* traf_event_ptr);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif
