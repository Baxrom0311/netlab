/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/oms_bgutil.h (23252 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_encap_v4.pr.c.
 */
/* oms_bgutil.h: 						*/
/* Opnet Model Support package			*/
/* Background utilization sub-package	*/

/****************************************/
/*      Copyright (c) 1986-2008		*/
/*     by OPNET Technologies, Inc.    	*/
/*      (A Delaware Corporation)      	*/
/*   7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*        All Rights Reserved.         	*/
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef	_OMS_BGUTIL_H_INCLUDED_
#define _OMS_BGUTIL_H_INCLUDED_

#ifndef		OMSC_EXPORT
#define		OMSC_EXPORT
#endif

/* Include files							 */
#include	<oms_data_def_ds_defs.h>
#include    <oms_basetraf_ext.h>
#include    <prg_bin_hash.h>
#include    <stdlib.h> /* for atof */

#if defined (__cplusplus)
extern "C" {
#endif

/* ---- (SECTION_SC) SYMBOLIC CONSTANTS ---- */

/* Constant specifying which encap flag index is tagged */
/* by calling op_pk_encap_flag_set() on bgtuil pks to	*/
/* enable interested models to easily find bgtuil pks.	*/
#define OMSC_BGUTIL_ENCAP_FLAG_INDEX 31

/* Encap flag used for denoting explicit demand packets.*/
#define OMSC_DEMAND_ENCAP_FLAG_INDEX 28 
	
/* Constant specifying which encap flag index is tagged */
/* by calling op_pk_encap_flag_set() on security check	*/
/* pks to enable interested models to easily find 		*/
/* security check packets.								*/
#define OMSC_SECURITY_ENCAP_FLAG_INDEX 27

/* Return value from oms_bgutil_static_next_time_get 	*/
/* indicating there are no further changes in the 		*/
/* static background utilization.						*/
#define OMSC_BGUTIL_STATIC_NO_CHANGE 	-1.0

/* Reusability threshold for bgutil	packet interarrival	*/
/* time distributions in the form of					*/
/* abs (dist_new_mean - dist_old_mean) / dist_old_mean.	*/
#define OMSC_BGUTIL_DIST_MEAN_TRHOLD	0.01

#define OMSC_BGUTIL_DIST_FACTOR			0.2

#define OMSC_BGUTIL_NO_MEMORY_BOUNDS	(-1)

#define UNITS_IN_BPS					OPC_TRUE
#define UNITS_IN_PPS					OPC_FALSE

#define DO_SCALE						0.0
#define DO_NOT_SCALE					-1.0

/* Constants specifying protocol overheads and maximum segment */
/* sizes to be used for bgutil traffic segmentation.           */
#define OMSC_BGUTIL_OVERHEAD_ATM           40.0         /*  8 *  5 bytes */
#define OMSC_BGUTIL_OVERHEAD_ETHERNET      208.0        /*  8 * 26 bytes */
#define OMSC_BGUTIL_OVERHEAD_FRAME_RELAY   64.0         /*  8 *  8 bytes */

#define OMSC_BGUTIL_SEGMENT_ATM            424.0        /*  8 * 53 bytes */

#define OMSC_BGUTIL_DO_NOT_SEGMENT         OPC_DBL_INFINITY

/* Macro to check whether congestion areas are enabled. */ 
#define CONGESTION_AREAS_ENABLED oms_bgutil_congestion_areas_enabled()   

/* Possible values for the link usage report global attribute.	*/
#define OMSC_BGUTIL_LINK_REPORT_UNKNOWN		-1
#define	OMSC_BGUTIL_LINK_REPORT_DISABLED	0
#define OMSC_BGUTIL_LINK_REPORT_ALL_ENDSIM	1
#define OMSC_BGUTIL_LINK_REPORT_ALL_PEAK	2
#define OMSC_BGUTIL_LINK_REPORT_PER_LINK	3

	

/* ---- (SECTION_DT) DATA TYPES ---- */

typedef enum OsmT_Bgutil_Objtype
	{
	OmsC_Bgutil_Objtype_Link,
	OmsC_Bgutil_Objtype_Router,
	OmsC_Bgutil_Objtype_Lan
	} OsmT_Bgutil_Objtype;


typedef enum OsmT_Bgutil_Mixing_Mode
	{
	OmsC_Bgutil_Mixing_Unassigned = -1,
	OmsC_Bgutil_Mixing_Averaged   =  0,
	OmsC_Bgutil_Mixing_Full       =  1
	} OsmT_Bgutil_Mixing_Mode;


/* The following enum is used when adjusting the packet size.				*/
/* Do not modify these values since they are being used in caluclations.	*/
typedef enum OsmT_Bgutil_Header_Adjust
	{
	OmsC_Bgutil_Header_Remove = -1,
	OmsC_Bgutil_Header_Add = 1 
	} OsmT_Bgutil_Header_Adjust;

/* An array of these structs specify the time and background utilization	*/
/* for the background utilization we get from the "background utilization"  */
/* compound attribute on the link.											*/
typedef struct 
	{
	double time;
	double utilization;
	} OmsT_Bgutil_Static_Elem;

/* Data for the array specifying the bg util from the link	*/
/* background utilization attribute.						*/
typedef struct OmsT_Bgutil_Static_State
	{
	OmsT_Bgutil_Static_Elem*	array;			/* bg util specification array from the link. 		*/
	int							cur_index;		/* current index of bg util specification array. 	*/
	int							index_max;		/* max index of bg util specification array. 		*/
	double 						avg_pk_size;    /* average packet size for this bg util on the link */
	} OmsT_Bgutil_Static_State;

/* Holds the list of OmsT_Bgutil_Routed_Elems, as well as 	*/
/* the total utilization due to routed bgutil tracers.		*/
typedef struct
	{
	double		total_utilization;
	double		total_packets_per_sec;
	double		total_bits_per_sec;
	double		total_wanted_rate; /* bandwidth demanded by all flows irrespective of capacity */
	double		avg_bits_per_packet;
	double		weighted_pk_size_std_dev;
	double		expiration_time;
	double      static_bg_scaling_ratio;  /* Fraction of link static bgutil load */
	                                      /* assigned to this element.           */ 
	List		hash;
	List        next_pkt_arrvl_sorted_list;
    Boolean     table_in_bps; 	
	OmsT_Bgutil_Static_State* static_util_ptr;  /* Pointer to the link static bgutil load. */         
	} OmsT_Bgutil_Routed_Table; 

/* State specific to the routed utilization. */
typedef struct OmsT_Bgutil_Routed_State
	{
	/* State for op_dist_qwait_est(). */
	Qwhandle						qwait_handle;			/* Handle passed to op_dist_qwait_est().	 	*/
	void*							pk_work_proc_state_ptr;	/* State pointer that will be passed to			*/
															/* op_dist_qwait_est() as the job procedure		*/
															/* state pointer. */
	/* State for specifying the routed bg util. */
	OmsT_Bgutil_Routed_Table		table;
	int								bgutil_pk_seen;
	
	int*                            delay_layer_info_ptr;   /* Node delay layer information for avoiding    */
	                                                        /* used for avoiding delay double-counting.     */       

	/* The background utilization for the previous time we used	*/
	/* this routed state.										*/
	double							prev_utilization;

	/* Data for calculating average pk processing time. */
	/* ### note: If routers don't use this, should be moved to pk_work_proc_state. */ 
	double							pk_work_accum;	/* accumulated txdel (processing time) of packets. */
	double							pk_count;		/* total count of packets.  */
													/* txdel_accum / pk_count = average processing time. */
	} OmsT_Bgutil_Routed_State;

typedef enum
    {
	OmsC_Bgutil_Get_Cur,
	OmsC_Bgutil_Get_Prev
    } OmsT_Bgutil_Get_Opt;

typedef enum
	{
	OmsC_Bgutil_New_Tracer_All_Flows,
	OmsC_Bgutil_All_Flows,
	OmsC_Bgutil_One_Flow
	} OmsT_Bgutil_Update_Type;

typedef enum
	{
	OmsC_Bgutil_Layer_Link,
	OmsC_Bgutil_Layer_ATM,
	OmsC_Bgutil_Layer_IP
	} OmsT_Bgutil_Layer_Type;

/* User defined state that is passed to the 2 user defined work procs. 	*/
/* State is general to the various types of objects doing background 	*/
/* utilization with this oms package.									*/
typedef struct
	{
	OsmT_Bgutil_Objtype		bgutil_objtype;
	double					est_job_work_mean;
	double 					routed_background_utilization;
	Boolean					use_mm1;
	Boolean					reported_capping_bgutil;
	double					last_seen_ia_time;
	OmsT_Dist_Handle		last_used_ia_dist_ptr;
	OmsT_Dist_Handle		service_time_dist_ptr;
	double					service_time_dist_mean;
	OmsT_Dist_Handle		last_seen_pk_size_dist_ptr;
	double					last_seen_pk_size;
	double					processing_rate;
	} OmsT_Bgutil_Base_Work_Proc_State;

/* User defined state that is passed to the 2 user defined pk_work_proc. 	*/ 
/* This state is unique to routers.											*/
typedef struct
	{
	OmsT_Bgutil_Base_Work_Proc_State 	base_state;
	double								buffer_space;
	double								avg_bytes_per_packet;
	/* Information filled in when invoking the callback */
	double								dropped_bytes;
	double								dropped_packets;
	double								num_packets;
	double								num_bytes;
	} OmsT_Bgutil_Router_Work_Proc_State;

/* User defined state that is passed to the 2 user defined pk_work_proc. 	*/ 
/* This state is unique to links.											*/
typedef struct 
	{
	OmsT_Bgutil_Base_Work_Proc_State 	base_state;
	OmsT_Bgutil_Static_State*			bgutil_static_state_ptr;
	double								dropped_bytes;
	double								dropped_packets;
	int									tx_ch_objid;
	double								last_stat_update_time;
	double                              accumulated_tx_time;
	} OmsT_Bgutil_Link_Work_Proc_State;

/* Specifies the utilization for a conversation pair.  */
typedef struct
	{
	double  flow_id;
	Objid	vc_objid;	 
	double	expiration_time; /* When this utilization expires */
	double	utilization;
	double 	pk_size_std_dev;
	double  bits_per_sec;      /* bits_per_sec and packets_per_sec will together record */	
	double	packets_per_sec;   /* the currently sent rates in bps and pps respectively  */
	double	wanted_rate; /* flow rate the conversation pair demands, irrespective of capacity limit */
						 /* this want-to-send flow rate will be in the same units as the capacity   */
	double	generation_index;
	OmsT_Dist_Handle ia_time_dist_ptr;
	OmsT_Dist_Handle pkt_size_dist_ptr;
	double	last_seen_pkt_ia_time;
	double	last_seen_pkt_size;

		/* This element will be destroyed if a new tracer	*/
		/* packet arrives with value ZERO for bgutil. But	*/
		/* there can be multiple next_pkt_arrival_info		*/
		/* elements	that have reference to this element.	*/
		
		/* num_refs will be used to maintain the number of	*/
		/* references to this element. So this element 		*/
		/* not be destroyed until num_refs = 0.				*/
	int		num_refs;
	
		/* If a new tracer pkt brings in non-zero bgutil, 	*/
		/* this element can be reused. generation_index will*/
		/* maintain n-th time this element is re-used. A  	*/
		/* next_pkt_arrvl_info element is invalid if 	 	*/
		/* the gen_index it maintains is less than gen_index*/
		/* of routed_elem. num_refs will be reset on changing*/
		/* gen_index of this element.						*/
		
		/* gen_index will be set to a negative number if	*/
		/* this routed_elem is not reused and if num_refs 	*/
		/* is positive. In this case, this element will be	*/
		/* destroyed when num_refs become zero.				*/
	double	life_start_time;
	} OmsT_Bgutil_Routed_Elem;


/* Conversation pair hash entry for the particular source */
typedef struct
	{
	Objid	src_objid;
	List	list;			/* list of OmsT_Bgutil_Routed_Elems */
	} OmsT_Bgutil_Src_Elem;

/* Elements stored in sorted list of Bgutil Table */
typedef struct
	{
	double						pkt_arrival_time;
	double						pkt_size;
	OmsT_Bgutil_Routed_Elem*	routed_elem_ptr;
	
	/* This element is invalid if				*/
	/*	1. If this gen_index is less than		*/
	/* 	   the gen_index on bgutil_routed_elem.	*/
	/*	2. If gen_index on bgutil_routed_elem 	*/
	/*	   is a negative number.				*/	
	double						routed_elem_gen_index;
	} OmsT_Next_Pkt_Arrival_Info;


/* Channel state used for storing congestion area information. 	*/
typedef struct
	{
	OmsT_Bgutil_Routed_State*		routed_bgutil_state_ptr;

	char *			                port_name_ptr;
	char *			                node_name_ptr;
    char *			                node_link_name_ptr;	
	Boolean                         congestion_area;
	} OmsT_Bgutil_Channel_State;

typedef struct OmsT_Bgutil_Link_Usage_Info
	{
	/* Description of the current flow peak, during the current bucket.							*/
	double					flow_peak_start_time;
	double 					flow_peak_end_time;
	double					flow_peak_total_util;
	double					flow_peak_static_util;	
	List					flow_peak_list;

	/* The rest of the fields support NCES application tracking.								*/
	double					last_peak_info_update_time;

	/* Statistics for the explicit traffic flow in the current bucket.							*/
	PrgT_Bin_Hash_Table	*	current_explicit_hash_ptr;	/* current hash table of appl traffic	*/
	OpT_Packet_Size			current_bucket_explicit_traffic;
	double					current_bucket_start_time;
	double					current_bucket_end_time;	/* zero means not initialized			*/

	/* Description of the peak over the entire run.  Zero means there is none.					*/
	double					run_peak_start_time;
	double 					run_peak_end_time;
	double					run_peak_total_util;		/* the run_peak_utilization				*/
	double					run_peak_static_util;		/* the contribution of static flows		*/
	double					run_peak_explicit_util;		/* the contribution of explicit flows	*/
	List					run_peak_flow_list;			/* list of routed flows					*/
	PrgT_Bin_Hash_Table	*	run_peak_explicit_hash_ptr;	/* hash table of peak appl traffic		*/
	double					run_peak_bucket_size;		/* the last bucket may be smaller		*/

	} OmsT_Bgutil_Link_Usage_Info;

typedef struct OmsT_Bgutil_Link_Flow_Info
	{
	Objid				flow_objid;
	Objid				vc_objid;
	double				traffic_bps;
	} OmsT_Bgutil_Link_Flow_Info;


/* ---- (SECTION -- FUNCTION POINTERS DEFINITION) ---- */

	
/* Function for handling segmentation and overheads in bgutil. */
typedef void (*OmsT_Bgutil_Segmentation_Func) (OmsT_Tracer_Segm_Info* segmentation_info_ptr, 
	double old_pps, double old_bps, double overhead, double mtu, double min_segm_size, 
	void* info_ptr);

/* ---- (SECTION_FP) FUNCTION PROTOTYPES ---- */

/* Backward compatibility */
#define oms_bgutil_routed_utilization_get(bgutil_routed_state_ptr, 		\
		pkptr, cur_time, tx_drate, routed_packets_per_sec_ptr, 			\
		routed_pk_size_std_dev_ptr, option)								\
	oms_bgutil_routed_utilization_get_core (bgutil_routed_state_ptr,	\
		pkptr, cur_time, tx_drate, routed_packets_per_sec_ptr,			\
		routed_pk_size_std_dev_ptr, OPC_NIL, OPC_NIL, option)

OMSC_EXPORT double
oms_bgutil_routed_utilization_get_core (OmsT_Bgutil_Routed_State* bgutil_routed_state_ptr, 
	Packet * pkptr, double cur_time, double tx_drate, 
	double * routed_packets_per_sec_ptr, double * routed_pk_size_std_dev_ptr, 
	double * routed_pk_size_avg_ptr, Boolean * is_trace_pkt_ptr, 
	OmsT_Bgutil_Get_Opt option);

OMSC_EXPORT double
oms_bgutil_link_delay_calculate (Packet* pkptr, double tx_delay, 
	double tx_drate, Objid tx_ch_objid,
    OmsT_Bgutil_Static_State** bgutil_static_state_pptr, 
	OmsT_Bgutil_Routed_State** bgutil_routed_state_pptr);

OMSC_EXPORT OmsT_Bgutil_Channel_State*
oms_bgutil_channel_state_create();

OMSC_EXPORT Boolean
oms_bgutil_state_info_update (Packet* pkptr, double tx_drate, 
	char* node_port_name_ptr, Boolean * previous_congestion_area_ptr, int * num_flows_ptr, 
	double * utilization_ptr, OmsT_Bgutil_Routed_State** bgutil_routed_state_pptr);

OMSC_EXPORT Boolean
oms_bgutil_congestion_areas_enabled (); 


#define oms_bgutil_router_delay_calculate(pkptr, cur_insertion_time,  	\
		constant_processing_time, bgutil_routed_state_pptr)				\
	oms_bgutil_router_delay_calculate_core (pkptr, bgutil_routed_state_pptr, \
		cur_insertion_time, OMSC_BGUTIL_NO_MEMORY_BOUNDS,				\
		1/constant_processing_time, OPC_TRUE, constant_processing_time,	\
		OPC_TRUE, 0.0, OPC_NIL, OPC_NIL)

OMSC_EXPORT OmsT_Bgutil_Pdf
oms_bgutil_pdf_from_name (const char* pdf_name);

OMSC_EXPORT void
oms_bgutil_segmentation_info_update (Packet* bgutil_pkptr, OmsT_Bgutil_Tracer_Packet_Info*     
	trc_pkt_info_ptr, OmsT_Tracer_Layer_Type layer_type, double overhead, double mtu, 
    double min_segm_size, OmsT_Bgutil_Segmentation_Func segmentation_function,
	Boolean force_update, void* info_ptr);

OMSC_EXPORT double
oms_bgutil_router_delay_calculate_core (Packet * pkptr,
	OmsT_Bgutil_Routed_State ** bgutil_routed_state_pptr,
	double          cur_insertion_time,
	double          free_space,
	double          packet_processing_rate,
	Boolean         rate_in_pps,
	double          explicit_packet_service_time,
	OpT_Boolean    bgutil_removal,
	double          processed_bgutil,
	double *        bgutil_bytes_ptr,
	double *        bgutil_packets_ptr);

OMSC_EXPORT void
oms_bgutil_pdf_details_parse (OmsT_Bgutil_Pdf pdf, 
	List* args_lptr, 
	Boolean pk_size_pdf,
	double* var_over_mean_sq_ptr, 
	double* variance_ptr, 
	double* min_ptr, 
	double* mean_ptr);

OMSC_EXPORT double
oms_bgutil_new_tracer_info_update (OmsT_Bgutil_Routed_State* bgutil_routed_state_ptr, 
	Packet *pkptr, 	double cur_time, double tx_drate, double* routed_packets_per_sec_ptr, 
	double* routed_pk_size_std_dev_ptr, double * avg_bits_per_packet_ptr, 
	OmsT_Bgutil_Get_Opt option, OmsT_Bgutil_Tracer_Packet_Info * tracer_info_ptr);

OMSC_EXPORT void
oms_bgutil_pk_size_dist_update (OmsT_Bgutil_Base_Work_Proc_State* base_proc_state_ptr,
		double mean_pk_size);

OMSC_EXPORT double
oms_bgutil_static_utilization_get (OmsT_Bgutil_Static_State * bgutil_static_state_ptr, 
    double cur_time, OmsT_Bgutil_Get_Opt option);

OMSC_EXPORT double 
oms_bgutil_static_util_table_entry_update (OmsT_Bgutil_Routed_Table *table, double cur_time,
	double capacity, OmsT_Bgutil_Get_Opt option);

OMSC_EXPORT void
oms_bgutil_global_info_access (Objid node_id, Objid link_id,
	OmsT_Bgutil_Static_State ** static_state_pptr, int ** delay_layer_info_pptr);

OMSC_EXPORT double
oms_bgutil_static_next_time_get (OmsT_Bgutil_Static_State * bgutil_static_state_ptr);

OMSC_EXPORT OmsT_Bgutil_Static_State*
oms_bgutil_static_state_create (Objid objid, Objid node_objid);

OMSC_EXPORT OmsT_Bgutil_Routed_State *
oms_bgutil_routed_state_create (Boolean in_bps, double scaling_flag);

OMSC_EXPORT OmsT_Bgutil_Router_Work_Proc_State*
oms_bgutil_router_work_proc_state_create (double processing_rate);

OMSC_EXPORT double 
oms_bgutil_dist_utilization (double utilization, double plus_minus_factor);

OMSC_EXPORT double 
oms_bgutil_dist_uniform_utilization (double utilization, double plus_minus_factor);

OMSC_EXPORT OmsT_Bgutil_Static_Elem*
oms_bgutil_static_attr_get (Objid link_objid, Objid node_objid, int* max_index_ptr,
	double* avg_pk_size_ptr);

OmsT_Bgutil_Static_Elem*
oms_bgutil_static_lk_attr_get (Objid link_objid, Objid node_objid, 
	char* static_bgutil_attr_name, double traffic_growth_factor, 
	int* max_index_ptr, double* avg_pk_size_ptr); 

OmsT_Bgutil_Static_Elem* 
oms_bgutil_static_cpu_attr_get (Objid cpu_objid, char* static_bgutil_attr_name, 
	double traffic_growth_factor, int* max_index_ptr);

OMSC_EXPORT int
oms_bgutil_num_updates_get (double interval_duration);

OMSC_EXPORT double
oms_bgutil_job_interarrival_compute (void* state_ptr, 
	double est_job_arrival_rate, double last_job_arrival_time);

OMSC_EXPORT double
oms_bgutil_bkg_job_interarrival_compute (void* state_ptr, 
	double est_job_arrival_rate, double last_job_arrival_time);

OMSC_EXPORT int
oms_bgutil_pk_size_compute (OmsT_Dist_Handle dist_ptr);

/* Backward compatibility */
#define oms_bgutil_routed_table_purge_stale(cur_time, table, capacity,		\
		total_packets_per_sec_ptr, weighted_pk_size_std_dev_ptr)			\
	oms_bgutil_routed_table_purge_stale_core (cur_time, table, capacity,	\
		total_packets_per_sec_ptr, weighted_pk_size_std_dev_ptr, OPC_NIL)	

OMSC_EXPORT double
oms_bgutil_routed_table_purge_stale_core (double cur_time, double capacity,
	OmsT_Bgutil_Routed_Table* table, double *total_packets_per_sec_ptr, 
	double* weighted_pk_size_std_dev_ptr, double * avg_bits_per_packet_ptr);

OMSC_EXPORT double
oms_bgutil_long_interval_bgutil_work_calc (double start_time,
	double end_time,
	double start_work_in_q,
	double spec_utilization,
	double est_job_work_mean,
	double service_rate,
	Boolean use_mm1);

OMSC_EXPORT OmsT_Bgutil_Traf_Config_Info*
oms_bgutil_config_info_retrieve (void);

OMSC_EXPORT OsmT_Bgutil_Mixing_Mode
oms_bgutil_flow_mixing_mode_get (int layer_type);


OMSC_EXPORT void
oms_bgutil_tracer_ratio_split (OmsT_Bgutil_Tracer_Packet_Info*     
	trc_pkt_info_ptr, double ratio);

/** This function is used as a callback from oms_bgutil_segmentation_info_update().**/
/** It performs bgutil traffic segmentation and adds protocol overheads. Arguments **/
/** must match those of the OmsT_Bgutil_Segmentation_Func type.                    **/
OMSC_EXPORT void
oms_bgutil_tracer_segment_func (OmsT_Tracer_Segm_Info* segmentation_info_ptr, double old_pps, double old_bps,
	double overhead, double mtu, double min_segm_size, void* info_ptr);

OMSC_EXPORT double
oms_bgutil_next_pkt_arrv_time_compute (OmsT_Bgutil_Routed_State* bgutil_routed_state_ptr,
    double insert_time, double micro_sim_end_time);

OMSC_EXPORT int
oms_bgutil_pkt_size_compute (OmsT_Bgutil_Routed_State* bgutil_routed_state_ptr, double insert_time, double micro_sim_end_time);

OMSC_EXPORT void
oms_bgutil_distribution_update (OmsT_Dist_Handle* last_used_dist_handle_ptr, 
	OmsT_Bgutil_Pdf pdf_name, double new_mean_value, 
	double* last_seen_mean_value_ptr, double variance);

OMSC_EXPORT double
oms_bgutil_ia_time_compute_core (OmsT_Dist_Handle dist_ptr);

OMSC_EXPORT OmsT_Bgutil_Routed_State*
oms_bgutil_demand_sent_stat_routed_state_get (Boolean create_state);

OMSC_EXPORT OmsT_Bgutil_Routed_State*
oms_bgutil_demand_received_stat_routed_state_get (Boolean create_state);

OMSC_EXPORT void
oms_bgutil_pkt_arrivals_store (OmsT_Bgutil_Routed_State* bgutil_routed_state_ptr,
    OmsT_Bgutil_Routed_Elem* routed_elem_ptr, double insert_time, 
	double mu_sim_end_time, OmsT_Bgutil_Update_Type bgutil_update_type);

OMSC_EXPORT void 
oms_bgutil_arrival_info_delete (OmsT_Bgutil_Routed_State* bgutil_routed_state_ptr);

OMSC_EXPORT void
oms_bgutil_bkg_stats_update (Packet* pkptr, double* last_stat_update_time_ptr,	
	OmsT_Bgutil_Routed_State* bgutil_routed_state_ptr,
	OmsT_Dim_Stat_Handle packet_shandle_ptr, OmsT_Dim_Stat_Handle packet_sec_shandle_ptr,
	OmsT_Dim_Stat_Handle bit_shandle_ptr, OmsT_Dim_Stat_Handle bit_sec_shandle_ptr,
	OmsT_Dim_Stat_Handle util_shandle_ptr, double capacity);

typedef void (*OmsT_Static_Bgutil_Get_Proc) (double, double, double, double*, double*, void*);

/* Backward Compatibility */  
#define oms_bgutil_stats_update(pkptr, last_stat_update_time_ptr, bgutil_routed_state_ptr,\
          packet_shandle_ptr, packet_sec_shandle_ptr, bit_shandle_ptr, bit_sec_shandle_ptr,\
          util_shandle_ptr, data_rate, static_bkg_util_get_proc)\
	    oms_bgutil_stats_update_core(pkptr, last_stat_update_time_ptr, bgutil_routed_state_ptr,\
          packet_shandle_ptr, packet_sec_shandle_ptr, bit_shandle_ptr, bit_sec_shandle_ptr,\
          util_shandle_ptr, data_rate, static_bkg_util_get_proc, OPC_NIL, 0.0)  

OMSC_EXPORT void
oms_bgutil_stats_update_core (Packet* pkptr, double* last_stat_update_time_ptr,	
	OmsT_Bgutil_Routed_State* bgutil_routed_state_ptr,
	Stathandle* packet_shandle_ptr, Stathandle* packet_sec_shandle_ptr,
	Stathandle* bit_shandle_ptr, Stathandle* bit_sec_shandle_ptr,
	Stathandle* util_shandle_ptr, double data_rate,
	OmsT_Static_Bgutil_Get_Proc static_bkg_util_get_proc,
	void* client_data_ptr, double curr_time_adjustment);

OMSC_EXPORT void
oms_bgutil_stats_update_for_flow (Objid demand_id, double* last_stat_update_time_ptr,	
	OmsT_Bgutil_Routed_State* bgutil_routed_state_ptr, Stathandle* packet_shandle_ptr, 
	Stathandle* packet_sec_shandle_ptr, Stathandle* bit_shandle_ptr, 
	Stathandle* bit_sec_shandle_ptr);

OMSC_EXPORT void
oms_bgutil_rr_info_record_in_pkt (Packet* bgutil_pkptr,
    const char* node_link_pair_name_str,
    void* PRG_ARG_UNUSED (state_ptr));

OpT_Int8
oms_bgutil_link_report_sim_attr_get (void);

OMSC_EXPORT void
oms_bgutil_link_overhead_adjust (Packet* pkptr, int header_size, OsmT_Bgutil_Header_Adjust adjust_flag);

OMSC_EXPORT void
oms_bgutil_nl_hybrid_efficiency_used (void);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif 

