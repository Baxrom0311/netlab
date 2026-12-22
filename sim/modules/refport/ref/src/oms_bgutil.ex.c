/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/utilities/oms/oms_bgutil.ex.c (465653 bytes, 12297 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* oms_bgutil.ex.c */

/****************************************/
/*      Copyright (c) 1986-2008		*/
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/


/* Define a symbolic constant for export. */
#define OMSC_EXPORT     DLLEXPORT

/* We have two modes of estimating the job size for the estimation jobs. 	*/
/* We can either use an exponentially distributed packet size based on		*/
/* the specified mean job size, or use the specified mean packet size		*/
/* as the fixed job size.  We choose a mode based on the ratio of mean		*/
/* job size to the standard deviation.  If it is greater than this constant	*/
/* we will choose exponentially distributed (M/M/1) packet sizes.			*/
/* This constant is choosen as a low value because the M/M/1 result is		*/
/* more likely and a more conservative estimate.							*/
#define OMSC_BGUTIL_MM1_STD_DEV_RATIO    0.1

/* Symbolic constant signifying there is no routed background  */
/* traffic but static background utilization only.             */
#define OMSC_BGUTIL_ONLY_STATIC_BGUTIL  -1.0

/* Symbolic constant representing a static background traffic */
/* element in the bgutil routed table.                        */ 
#define OMSC_BGUTIL_STATIC_FLOW         -1.0
#define OMSC_BGUTIL_STATIC_LOCAL        -1.0

/* Macros to identify negative values generated from different PDFs */
#define OMSC_BGUTIL_IA_TIME_NEGATIVE	100
#define OMSC_BGUTIL_PK_SIZE_NEGATIVE	200
#define OMSC_BGUTIL_NUM_PKTS_GEN		100
#define OMSC_BGUTIL_MIN_PKTS			10

/* This macro returns the work in the queue (in units of seconds)    */ 
/* after the given time interval has passed. If the time interval is */
/* greater than the work in the queue the queue became empty and we  */
/* return 0.  Otherwise, we return the work remaining. This macro is */
/* equivialent to MAX (initial_work_in_q - time_interval, 0).        */ 
#define SERVICE_Q(initial_work_in_q, time_interval) \
         ((time_interval) >= (initial_work_in_q)) ? \
                 0 : (initial_work_in_q) - (time_interval)

/* Default value for the bgutil average packet size on link loads. */
#define OMSC_DEFAULT_AVG_PK_SIZE_BYTES  576.0

/* Local constants															*/
#define	OMSC_BGUTIL_VALS_PER_STATISTIC	"num_collect_values"

#include "opnet.h"
#include <string.h>
#include <math.h>
#include <oms_bgutil.h>
#include <oms_pipeline.h>
#include <oms_bkg_util.h>
#include <oms_tan.h>
#include <oms_data_def.h>
#include <oms_basetraf_ext.h>
#include <oms_dim_stat_support.h>
#include <oms_sim_attr_cache.h> 
#include <oms_ot_support.h> 
#include <oms_sv.h>
#include <prg_bin_hash.h>
#include <apptrack.h>

#define oms_bgutil_max(a,b) (a>=b)?(a):(b)
#define oms_bgutil_min(a,b) (a<=b)?(a):(b)


/* ---- (SECTION_DT) DATA TYPES ---- */

/* Enum for congestion area type. */	
typedef enum OsmT_Bgutil_Congestion_Type
	{
	OsmC_Bgutil_No_Violation          = -1,
	OsmC_Bgutil_Utilization_Violation = 0,
    OsmC_Bgutil_Num_Flows_Violation   = 1,
    OsmC_Bgutil_Multiple_Violations   = 2
	} OsmT_Bgutil_Congestion_Type;
	
/* Defines entries used in congestion areas reports. */	
typedef struct 
	{
	char *   node_name;
	int      bucket_index;
	int      num_flows;
	double   utilization;
	
	OsmT_Bgutil_Congestion_Type  congestion_type;
	} OmsT_Bgutil_Report_Entry;

	
/* Used for storing congestion area metrics. */	
typedef struct 
	{
	int      num_flows;
	double   utilization;

	OsmT_Bgutil_Congestion_Type congestion_type;
	} OmsT_Bgutil_Metrics;

	
/* Used for storing node specific congestion area info. */	
typedef struct 
	{
	int         current_status;
	Boolean     bucket_status;
    char *      node_name;
	double      peak_utilization;
	List        node_report_list;
 	
	OmsT_Bgutil_Metrics current_metrics;
	OmsT_Bgutil_Metrics bucket_metrics;
	
	} OmsT_Bgutil_Node_Info;

	
/* Used for entries in explicit app traffic hash table. */	
typedef struct 
	{
	OpT_uInt32	 	app_id;
	OpT_Packet_Size	traffic_bytes;
	} OmsT_Bgutil_Explicit_Traffic;

/** Global data.				**/
static int					num_bgutil_links_in_network 		= 0;
static OmaT_Ot_Table*		global_link_usage_ot_ptr;
static OmaT_Ot_Template*	link_report_summary_template_ptr;
static OmaT_Ot_Template*	link_report_flows_template_ptr;
static OmaT_Ot_Template*	link_report_vc_flows_template_ptr;
static OmaT_Ot_Template*	link_report_apps_template_ptr;
static OmaT_Ot_Template*	link_report_cos_template_ptr;
static OmaT_Ot_Template*	link_report_types_template_ptr;
static OmaT_Ot_Template*	link_report_ip_template_ptr;
static OmaT_Ot_Template*	link_report_atm_template_ptr;
static OmaT_Ot_Template*	link_report_atm_types_template_ptr;	

/* Pooled memory for the entries in our application info hash table. */
static Pmohandle			apptrack_pmh;

/* Switches for labeled trackes */
static Boolean				ltrace_apptrack_active = OPC_FALSE;
static Boolean				ltrace_peakinfo_active = OPC_FALSE;

/* Column titles for the link usage reports. */

static const char* global_link_report_column_names_array [] = 
	{
	"Link Name", 	"Utilization Fwd (%)", 	"Throughput Fwd (Mbps)", 
	"Utilization Rtn (%)", "Throughput Rtn (Mbps)", "Details"
	};

static const char* link_report_summary_column_names_array [] = 
	{"Direction", "Bandwidth (Mbps)", "Time Period for Peak", "Utilization (%)", "Throughput (Mbps)", "Category", "Count"};

static const char* link_report_flows_column_names_array [] =
	{
	"Flow Name", "Source Node", "Source Address", "Destination Node", "Destination Address", 
	"Application Type", "Service Class", "Flow Volume (Mbps)", "Utilization (% of Link BW)",
	};

static const char* link_report_vc_flows_column_names_array [] =
	{
	"Flow Name", "Source Node", "Source Address", "Destination Node", "Destination Address", 
	"Application Type", "Service Class", "Flow Volume (Mbps)", "Utilization (% of Link BW)",
	"Utilization (% of VC BW)"
	};

static const char* link_report_apps_column_names_array [] =
	{"Application Name", "Traffic Volume (Mbps)", "Utilization (% of Link BW)"};

static const char* link_report_cos_column_names_array [] = 
	{"Service Class", "Traffic Volume (Mbps)", "Utilization (% of Link BW)"};

static const char* link_report_types_column_names_array [] = 
	{"Traffic Type", "Throughput (Mbps)", "Utilization (% of Link BW)"};

static const char* link_report_ip_column_names_array [] =
	{"Utilization (% of Link BW)", "Throughput (Mbps)", "Category", "Count" };

static const char* link_report_atm_column_names_array [] =
	{"VC Name", "Type", "Source", "Destination", "Reserved Bandwidth (Mbps)", "Utilized Bandwidth (Mbps)", 
	"Utilization (% of reserved BW)", "Utilization (% of Link BW)", "Category", "Count"};

static const char* link_report_atm_types_column_names_array [] =
	{"Traffic Type", "Throughput (Mbps)", "Utilization (% of Link BW)", "Utilization (% of VC BW)"};

/* Used to group flow data into different applications and service classes.	*/
typedef struct OmsT_Bgutil_Group_Flow_Info
	{
	char*				group_name;
	double				traffic_bps;
	} OmsT_Bgutil_Group_Flow_Info;


/* Log handles for messages indicating unexpected	*/
/* results.											*/
static Log_Handle	OmsI_Bgutil_Results_Warn_Loghndl;
static int		    OmsI_Bgutil_Results_Log_Limit = 30;	
static int			OmsI_Bgutil_Results_Logs_Reported = 1;
static Boolean		OmsI_Bgutil_Negative_Outcomes_from_IA_Pdf = OPC_FALSE;
static Boolean		OmsI_Bgutil_Negative_Outcomes_from_PK_Size_Pdf = OPC_FALSE;
static Boolean		OmsT_Bgutil_Notif_Log_Handles_Inited = OPC_FALSE;


/* ---- (SECTION_FP) FUNCTION PROTOTYPES ---- */
#if defined (__cplusplus)
extern "C" {
#endif

static int
group_flow_info_compare (const void *p1, const void *p2);

static double
oms_bgutil_app_bucket_length_get (void);

static void
oms_bgutil_link_schedule_endsim (void);

static void
oms_bgutil_link_stats_update (double  end_time, double tx_delay, 
	void * est_job_work_proc_state, Qwhandle* qwait_handle_ptr);

static OmsT_Bgutil_Link_Work_Proc_State*
oms_bgutil_link_work_proc_state_create (Objid tx_ch_objid, double tx_drate);

static double
oms_bgutil_static_utilization_weighted_av_get (OmsT_Bgutil_Static_State * bgutil_static_state_ptr, 
	double start_time, double end_time, int* next_valid_index_ptr);

static int
oms_bgutil_static_info_comp_proc (const void* static_elem_a, 
	const void* static_elem_b);

static void
oms_bgutil_notif_log_handles_init (void);

static void
oms_bgutil_nl_cap_router_bgutil (double util);

static void
oms_bgutil_nl_cap_link_bgutil (Objid channel_objid, double util);

static void
oms_bgutil_nl_cap_end (void);

static void
oms_bgutil_nl_negative_outcome_warn (int reason_for_negativeness);

static double 
oms_bgutil_qwait_estimate (double  est_end_time, double est_job_arrival_rate,
     void *est_job_work_proc_state, double new_work, Boolean outgoing_traffic,
     double processed_work, Qwhandle* qwait_handle_ptr,
	 OmsT_Bgutil_Routed_State* bgutil_routed_state_ptr,
	 double static_bgutil_scaling_factor);

static void
oms_bgutil_service_time_dist_update (OmsT_Bgutil_Base_Work_Proc_State* base_proc_state_ptr);

static int
oms_bgutil_pkt_arrvl_comp_proc (const void*, const void*);

static void
oms_bgutil_routed_table_init (OmsT_Bgutil_Routed_Table * util_table_ptr, Boolean in_bps, 
	double scaling_factor);

static int
oms_bgutil_routed_elem_comp_proc (const void* generic_bgutil_elem_a, 
	const void* generic_bgutil_elem_b);

static int
oms_bgutil_routed_hash_order (const void * e0, const void * e1);

static int
oms_bgutil_routed_hash_search (const void * e, const void * match);

static void
oms_bgutil_next_app_bucket_time_set (double *start, double *end, double current);

static double
oms_bgutil_variance_compute (OmsT_Bgutil_Pdf pdf, double mean_time, double min_time);

static OmsT_Next_Pkt_Arrival_Info *
oms_bgutil_next_pkt_arrival_info_create (void);

static void
oms_bgutil_pkt_arrivals_store_for_a_flow (OmsT_Bgutil_Routed_Elem * bgutil_elem_ptr,
	List* composite_flow_sorted_lptr, double pk_arrvl_time, double mu_sim_end_time);

static void 
oms_bgutil_scale_table_to_capacity (OmsT_Bgutil_Routed_Table* table, double capacity);

static void 
oms_bgutil_reassign_table_values(OmsT_Bgutil_Routed_Table* table, double capacity);

static int
oms_bgutil_num_flows_get (OmsT_Bgutil_Routed_Table* table);

static void
oms_bgutil_congestion_area_report_process (void* info_ptr, int code);

static void
oms_bgutil_bucket_process (PrgT_String_Hash_Table * node_table_ptr, List * bucket_report_lptr, 
	double time, double bucket_duration, int * low_idx_ptr, int * hi_idx_ptr);

static void
oms_bgutil_congestion_area_reports_write (PrgT_String_Hash_Table * node_table_ptr, List * bucket_report_lptr, 
	double bucket_duration, double sim_duration, int num_buckets);

static int
oms_bgutil_report_list_compare_proc (const void* elem_ptr_a, const void* elem_ptr_b);

static int
oms_bgutil_node_info_list_compare_proc (const void* elem_ptr_a, const void* elem_ptr_b);

static Boolean 
oms_bgutil_table_be_scaled (OmsT_Bgutil_Routed_Table* table);

static void 
oms_bgutil_flush_routed_elem (OmsT_Bgutil_Routed_Table *table,
	OmsT_Bgutil_Routed_Elem *old_bgutil_elem_ptr,
	double cur_time, double hold_time);

static OmsT_Bgutil_Routed_Elem* 
oms_bgutil_setup_new_routed_elem (OmsT_Bgutil_Routed_Table *table,
	double new_bandwidth, double new_packets_per_sec, double new_utilization, 
	OmsT_Bgutil_Routed_Elem *old_bgutil_elem_ptr, 
	Objid src_objid, Objid vc_objid, double flow_id, double new_pk_size_std_dev,
	double cur_time, double hold_time, double generation_index,
	OmsT_Bgutil_Pdf pk_size_pdf, double pk_size_var, 
	OmsT_Bgutil_Pdf ia_time_pdf, double ia_time_var,
	OmsT_Bgutil_Src_Elem **src_elem_pptr);

static void
oms_bgutil_routed_elem_discard (OmsT_Bgutil_Routed_Table* table,
	OmsT_Bgutil_Routed_Elem **old_bgutil_elem_pptr, 
	OmsT_Bgutil_Src_Elem **src_elem_pptr, int src_index);

static void
oms_bgutil_tracer_non_split_scale (OmsT_Bgutil_Routed_Table* table,
	double capacity, OmsT_Bgutil_Routed_Elem *bgutil_elem_ptr, 
	double* new_bandwidth, double* new_packets_per_sec, 
	double new_utilization);

static int
oms_bgutil_routed_elem_comp_proc (const void* generic_bgutil_elem_a, 
	const void* generic_bgutil_elem_b);

static int
oms_bgutil_routed_hash_search (const void * e, const void * match);

static int
oms_bgutil_routed_hash_order (const void * e0, const void * e1);

static double
oms_bgutil_routed_table_update (double* new_bandwidth, double capacity, 
	double* new_packets_per_sec, double new_pk_size_std_dev,
	Objid src_objid, Objid vc_objid, double flow_id, double cur_time, 
	double hold_time, double generation_index,
	OmsT_Bgutil_Pdf pk_size_pdf, double pk_size_var, 
	OmsT_Bgutil_Pdf ia_time_pdf, double ia_time_var,
	OmsT_Bgutil_Routed_Table* table, double* total_packets_per_sec_ptr, 
	double* weighted_pk_size_std_dev_ptr, double* avg_bits_per_packet_ptr);

static int
oms_bgutil_values_per_statistic_get (void);

static void
oms_bgutil_process_app_bucket (OmsT_Pipeline_Channel_State* chstate_ptr, double cur_time);

static void
oms_bgutil_process_flow_alone (OmsT_Pipeline_Channel_State* chstate_ptr, double cur_time);

static void
oms_bgutil_process_explicit_packet (Packet *pkptr, OmsT_Bgutil_Link_Usage_Info *puip);

static void
oms_bgutil_check_for_completed_bucket (Packet* pkptr, Objid tx_ch_objid, double cur_time);


/* FUNCTIONS FOR EXPORTING LINK USAGE INFORMATION TO OUTPUT TABLE REPORTS	*/

static void
oms_bgutil_link_report_traffic_info_get ( OmsT_Pipeline_Channel_State* chstate_ptr,
	double* datarate_mbps_ptr, double* flow_mbps_ptr, double* util_ptr,
	double* static_mbps_ptr, double* explicit_mbps_ptr, List* flow_info_lptr);

static void
oms_bgutil_link_report_flow_info_insert (List* flow_info_lptr, OmsT_Bgutil_Link_Flow_Info* flow_info_ptr);

static void
oms_bgutil_link_report_peak_info_update (OmsT_Pipeline_Channel_State* chan_state_ptr,
	double traffic_start_time, double traffic_end_time);

static void
oms_bgutil_link_report_flow_list_build (OmsT_Bgutil_Routed_State* routed_bgutil_state_ptr, List* flow_info_lptr);

static void
oms_bgutil_link_reports_export (Objid link_objid);

static void 
oms_bgutil_link_report_flow_info_classify (List* flow_lptr, List* app_lptr, List* cos_lptr);

static void
oms_bgutil_link_report_category_field_set (OmaT_Ot_Table* summary_table_ptr, const char* category, List* elems_lptr,
	const char* link_hname, double datarate_mbps, double static_mbps, const char* dir);

static void
oms_bgutil_link_report_traffic_types_table_build (OmaT_Ot_Table* summary_table_ptr, List* flow_lptr,  
	double datarate_mbps, double routed_mbps, double static_mbps, const char* link_hname, const char* dir, Boolean fwd_dir);

static void
oms_bgutil_link_report_hot_link_create (OmaT_Ot_Table* orig_table_ptr, const char* cell_name, const char* target_obj_hname, const char* target_table_name);

static void
oms_bgutil_link_report_static_peak_interval_get (OmsT_Bgutil_Static_State* static_bgutil_ptr, double start_time,
	double end_time, double* peak_util_ptr, double* peak_start_time_ptr, double* peak_end_time_ptr);

static void
oms_bgutil_link_report_summary_info_write (OmaT_Ot_Table* summary_table_ptr, OmsT_Pipeline_Channel_State* chstate_ptr, 
	const char* link_hname, const char* dir_str, Boolean fwd);

static void
oms_bgutil_link_report_type_ip_table_add (const char* ip_table_name, const char* link_hname, const char* dir, double datarate_mbps, 
	double ip_mbps, List* ip_flow_lptr);

static void
oms_bgutil_link_report_type_atm_table_add (const char* atm_table_name, const char* link_hname, const char* dir, double datarate_mbps,
	double atm_mbps, List* atm_flow_lptr, Boolean fwd_dir);

static void
oms_bgutil_link_report_atm_pvc_classify (List* flow_lptr, List* pvc_lptr);

static void
oms_bgutil_link_report_atm_pvc_tables_add (const char* pvc_name, const char* link_hname, const char* dir, 
	const char* type_table_name, const char* flow_table_name, double datarate_mbps, double vc_bw_mbps, 
	List* flow_lptr, double* util_bw_mbps_ptr, int* num_types_ptr, int* num_flows_ptr);

/*  ----------- (SECTION_FUNC) Functions ------------------ */

OMSC_EXPORT OmsT_Bgutil_Pdf
oms_bgutil_pdf_from_name (const char* pdf_name)
	{

	/** This fucntion coverts the given PDF name into an enumerated		**/
	/** type value, which is used in the rest of computations for		**/
	/** efficiency purposes.											**/
	FIN (attr_def_bgutil_pdf_from_name (pdf_name));

	/* Use string comparison to determine the PDF index of given PDF 	*/
	/* name. As a heuristic approach, start with most commonly used		*/
	/* PDFs.															*/
	if (strcmp (pdf_name, "exponential") == 0)
		{
		FRET (OmsC_Bgutil_Exponential);
		}
	else if (strcmp (pdf_name, "pareto") == 0)
		{
		FRET (OmsC_Bgutil_Pareto);
		}
	else if (strcmp (pdf_name, "normal") == 0)
		{
		FRET (OmsC_Bgutil_Normal);
		}
	else if (strcmp (pdf_name, "uniform") == 0)
		{
		FRET (OmsC_Bgutil_Uniform);
		}
	else if (strcmp (pdf_name, "constant") == 0)
		{
		FRET (OmsC_Bgutil_Constant);
		}

	/* If no match is found, return unknown PDF.						*/	
	FRET (OmsC_Bgutil_Unknown);
	}

OMSC_EXPORT void
oms_bgutil_pdf_details_parse (OmsT_Bgutil_Pdf pdf, List* args_lptr, Boolean pk_size_pdf,
	double* var_over_mean_sq_ptr, double* variance_ptr, double* min_ptr, double* mean_ptr)
	{
	/** This function parses the details of modeling the variability in	**/
	/** bgutil packet sizes or interarrival times. While doing that it	**/
	/** uses the PDF information in determining which further			**/
	/** information is necessary for the requested variability type.	**/
	FIN (attr_definer_bgutil_pdf_details_parse (pdf, args_lptr, pk_size_pdf, var_over_mean_sq_ptr, variance_ptr, min_ptr));

	/* Initialize the parameter fields of the bgutil info data			*/
	/* structure.														*/
	*var_over_mean_sq_ptr = -1.0;
	*variance_ptr = -1.0;
	*min_ptr = -1.0;

	/* Update these fields based on the distribution.					*/
	switch (pdf)
		{
         case OmsC_Bgutil_Constant:
			{
			/* For constant distribution, mean is the first argument */
			*mean_ptr = atof ((char *) op_prg_list_access (args_lptr, 1));
			
			/* For constant PDF, the variance, hence the variance over	*/
			/* mean ratio are always zero.								*/
			*var_over_mean_sq_ptr = 0.0;
			*variance_ptr = 0.0;
			break;
			}

		case OmsC_Bgutil_Exponential:
			{
			/* For exponential distribution, mean is the first argument */
			*mean_ptr = atof ((char *) op_prg_list_access (args_lptr, 1));
 
			/* For exponential distribution, variance is equal to		*/
			/* square of the mean.										*/
			*var_over_mean_sq_ptr = 1.0;
			break;
			}

		case OmsC_Bgutil_Normal:
			{
			/* For normal distribution, mean is the first argument 	*/
			*mean_ptr = atof ((char *) op_prg_list_access (args_lptr, 1));

			/* For normal distribution, variance is provided by the user */
			/* as the second parameter of the distribution. The value is */
			/* stored as the third element in the decomposition list.	 */
			*variance_ptr = atof ((char *) op_prg_list_access (args_lptr, 2));
			
			/* In case of packet size PDF handling, convert the	variance  */
			/* of the packet size from bytes into bits. The variance has  */
			/* a square dependence on the scale, therefore the conversion */
			/* factor is 64.                                              */
			if (pk_size_pdf == OPC_TRUE)
				{
				*variance_ptr *= 64.0;
				}
			
			*min_ptr = *variance_ptr;
 			
			break;
			}
			
		case OmsC_Bgutil_Pareto:
			{
			/* For pareto, location is the first argument 	*/
			*mean_ptr = atof ((char *) op_prg_list_access (args_lptr, 1));
			
			/* For pareto distribution, the second argument is the shape */
			/* parameter. Read it in and store the value as the third    */
			/* element in the decomposition list.		               	 */
			*variance_ptr = atof ((char *) op_prg_list_access (args_lptr, 2));
			*min_ptr = *variance_ptr;
			
			/* Calculate the true mean from the shape and location */
			/* parameters using the fromula   E = a * c/(c-1) .    */
			*mean_ptr *=  *variance_ptr / (*variance_ptr - 1.0); 
			
			/* In case of packet size PDF no conversion is needed since */
			/* the change of units from bytes to bits does not affect   */ 
			/* the shape parameter.                                     */ 
			
			break;
			}
			
		case OmsC_Bgutil_Uniform:
			{
			/* For uniform distribution, mean is the average of first (min) and second (max) argument 	*/
			*mean_ptr = (atof ((char *) op_prg_list_access (args_lptr, 1))+ atof ((char *) op_prg_list_access (args_lptr, 2)))/2;
 
			/* For uniform distribution, the variance can be computed  */
			/* using minimum  and mean values. Hence, read the minimum */
			/* packet size provided by the user and stored as the      */
			/* second element in the decomposition list.			   */
			*min_ptr = atof ((char *) op_prg_list_access (args_lptr, 1));

			/* In case of packet size PDF handling, convert the	minimum	*/
			/* packet size from bytes into bits.						*/
			if (pk_size_pdf == OPC_TRUE)
				{
				*min_ptr *= 8.0;
				}

			*variance_ptr = *min_ptr;
			
			break;
			}
			
		case OmsC_Bgutil_Unknown:
			{
			/* Unknown distribution, setthe mean to the first argument */
			*mean_ptr = atof ((char *) op_prg_list_access (args_lptr, 1));
			
			/* Unknown distribution. Disable the variability using		*/
			/* constant packet size.									*/
			*var_over_mean_sq_ptr = 0.0;
			*variance_ptr = 0.0;
			break;
			}
			
		default:
			{
			break;
			}
		}

	FOUT;
	}

/***** Functions called from pipeline stages *****/


OMSC_EXPORT double
oms_bgutil_link_delay_calculate (Packet* pkptr, double tx_delay, 
	double tx_drate, Objid tx_ch_objid,
    OmsT_Bgutil_Static_State** bgutil_static_state_pptr, 		/* may be nil */
	OmsT_Bgutil_Routed_State** bgutil_routed_state_pptr)		/* may be nil */
	{
	Objid								link_objid, node_objid;
	double 								cur_time;
	double								cur_insertion_time;
	OmsT_Bgutil_Static_State*			bgutil_static_state_ptr = OPC_NIL;
 	OmsT_Pipeline_Channel_State*		chan_state_ptr = OPC_NIL;	
	double								cur_static_bgutil;
	double								avg_static_bgutil; 
	int									dummy_int; 
	double								cur_routed_bgutil;
	double								cur_routed_packets_per_sec;
	double								cur_routed_pk_size_std_dev;
	double								cur_bgutil;
	double 								bg_delay = 0;
	OmsT_Bgutil_Routed_State*			bgutil_routed_state_ptr = OPC_NIL;
	OmsT_Bgutil_Traf_Config_Info*       traf_config_info_ptr; 
	OmsT_Bgutil_Link_Work_Proc_State* 	pk_work_proc_state_ptr;
	double								mean_pk_txdel;
	double								std_dev_ratio;
	double 								bg_pk_arrival_rate;
	char								msg0 [512];
	char								msg1 [512];
	char								msg2 [512];
	char								msg3 [512];
	char								msg4 [512];
	char								msg5 [512];
	char								msg6 [512];
	char								msg7 [512];

	double								update_until_time;
	double								new_bg_delay_at_update_until_time;
	double								prev_last_stat_update_time;
	int									final_iteration;
	int *                               delay_layer_info_ptr = OPC_NIL;
	double								dummy;
	double                              static_util_scaling_factor = 1.0;
	Boolean                             flow_mixing_enabled = OPC_FALSE;
	Boolean                             stat_write_only = OPC_FALSE;
	static Boolean						endsim_interrupts_scheduled = VOSC_FALSE;	
	
	/** This procedure calculates a delay based on two forms of background	**/
	/** utilization: 														**/
	/** 1) static utilization, which is specified via the background 		**/
	/** utilization compound attr on the links, and 						**/
	/** 2) routed utilization, which is specified by special bgutil tracer	**/
	/** packets which cross the link.										**/
	/** State information in OmsT_Bgutil_Static_State needs to be retained 	**/
	/** for each link, and information in OmsT_Bgutil_Routed_State needs to **/
	/** be retained for each transmitter channel.  							**/
	/** If the bgutil_static_state_pptr parameter is OPC_NIL, we will 		**/
	/** manage the link	state information and store on the link with 		**/
	/** op_ima_obj_state_set.  However, clients of this procedure may want 	**/
	/** to use the link state pointer set by op_ima_obj_state_set for their **/
	/** own purposes.  In this case, the bgutil_static_state_pptr parameter **/
	/** should be the address of an OmsT_Bgutil_Static_State pointer which 	**/
	/** this procedure will set. The client is then reponsible for storing 	**/
	/** a pointer to our OmsT_Bgutil_Static_State and setting the 			**/
	/** bgutil_static_state_pptr parameter to an address of an address of 	**/
	/** our OmsT_Bgutil_Static_State every time	this procedure is called 	**/
	/** for this link.  Clients should initialize the 						**/
	/** OmsT_Bgutil_Static_State pointer (*bgutil_static_state_pptr) to 	**/
	/** OPC_NIL the first time this procedure is called for this link.		**/
	/** These same conventions also apply to the bgutil_routed_state_pptr.	**/

/* Compute the delay due to background utilization. Setting the last next-to-last parameter to OPC_NIL 	*/
/* informs the oms bgutil package that it has the responsibility of storing the state it requires for	*/
/* the 'static' portion of the utilization; However, the last argument is non-NIL, indicating that 		*/
/* any state that the background utilization package requires will be provided by this procedure; this	*/
/* is the state we 'wrap into' our own proprietary channel state. 										*/
/* Called from *_txdel_bgutil.ps.c																		*/

	FIN (oms_bgutil_link_delay_calculate (pkptr, tx_delay, tx_drate, tx_ch_objid))

	/* Obtain the node objid that houses this transmitter channel 	*/
	/* This info is necessary while parsing direction specific 		*/	
	/* bgutil information specified on the links.					*/	
	node_objid = op_topo_parent (op_topo_parent (op_topo_parent (tx_ch_objid)));
	
	/*Obtain the attribute values of the bgutil config object */
	traf_config_info_ptr = oms_bgutil_config_info_retrieve(); 
	
	/* Set the flow mixing mode. */
	flow_mixing_enabled = traf_config_info_ptr->flow_mixing_enabled;
		
	/* Look at our ltrace settings. */
	ltrace_apptrack_active = op_prg_odb_ltrace_active ("apptrack");
	ltrace_peakinfo_active = op_prg_odb_ltrace_active ("peakinfo");

	/* Check if this is the first time this procedure has ever been called. */
	if (endsim_interrupts_scheduled == VOSC_FALSE)
		{
		/* Schedule endsim interupts for all background utilization links.	*/
		oms_bgutil_link_schedule_endsim ();

		apptrack_pmh = op_prg_pmo_define ("Apptrack Bgutil Explicit Traffic",
			sizeof (OmsT_Bgutil_Explicit_Traffic), 16);

		/* Only do this once for all links making using of this procedure.	*/
		endsim_interrupts_scheduled = VOSC_TRUE;
		}

	/* Get and possibly set up static utilization structures. */	
	if (bgutil_static_state_pptr == OPC_NIL)
		{
		/* Our client is not assuming responsibility for storing our static	*/
		/* state information.  We must do it ourselves.						*/
		
		/* Obtain reference to channel state for transmitter channel of interest */
		chan_state_ptr = (OmsT_Pipeline_Channel_State*) op_ima_obj_state_get (tx_ch_objid);

		if (chan_state_ptr == OPC_NIL)
			{
			sprintf (msg0,
				"Oms_Bgutil: Unable to retrieve channel state information from transmitter channel"); 
				
			op_sim_end (msg0, VOSC_NIL, VOSC_NIL, VOSC_NIL);
			}

		/* Get the current link bgutil state. If the object state pointer	*/
		/* is OPC_NIL, we need to set up the static utilization. 			*/		
		bgutil_static_state_ptr = chan_state_ptr->static_bgutil_state_ptr;
		
		if (bgutil_static_state_ptr == OPC_NIL)
			{
			link_objid = op_td_get_int (pkptr, OPC_TDA_PT_LINK_OBJID);
			
			/* The  bgutil static state p-pointer has never been set, so 	*/
			/* this must be the first time we have been called for this link*/
			/* Initialize the bgutil static state pointer.					*/
			
			/* Create and set the delay layer info pointer. */
			delay_layer_info_ptr = (int *) op_prg_mem_alloc (sizeof (int));
			*delay_layer_info_ptr = OmsC_Bgutil_Layer_Link;
				
			/* Obtain the static bgutil information for this link from a global */
			/* database. This call will also modify the delay_layer_info_ptr    */
			/* based on whether there is bgutil aware queuing at higher layers. */ 
			oms_bgutil_global_info_access (node_objid, link_objid,
					&bgutil_static_state_ptr, &delay_layer_info_ptr);
			
			
			/* We will use op_ima_obj_state_set to store in the the link 	*/
			/* object a dynamically allocated pointer to the 				*/
			/* bgutil_static_state_ptr.										*/
			bgutil_static_state_pptr = (OmsT_Bgutil_Static_State **) 
				op_prg_mem_alloc (sizeof (OmsT_Bgutil_Static_State *));
			
			*bgutil_static_state_pptr = bgutil_static_state_ptr;
			chan_state_ptr->static_bgutil_state_ptr = bgutil_static_state_ptr;
		
			/* Install channel state info back with the transmitter channel objiect */
			op_ima_obj_state_set (tx_ch_objid, chan_state_ptr);
			}
		}
	else
		{
		/* Our client is assuming responsibility for storing our static	*/
		/* state information.  											*/
		if (*bgutil_static_state_pptr == OPC_NIL)
			{
			/* The  bgutil static state pointer has never been set, 	*/
			/* so this must be the first time we have been called for 	*/
			/* this link.  Get the objid of the link. 					*/
			link_objid = op_td_get_int (pkptr, OPC_TDA_PT_LINK_OBJID);

			/* Initialize the bgutil static state pointer.			*/
			/* We store the pointer in *bgutil_static_state_pptr 	*/
			/* to enable our client to store it.					*/
			
			/* Create and set the delay layer info pointer. */
			delay_layer_info_ptr = (int *) op_prg_mem_alloc (sizeof (int));
			*delay_layer_info_ptr = OmsC_Bgutil_Layer_Link;
						
			/* Obtain the static bgutil information for this link from a global */
			/* database. This call will also modify the delay_layer_info_ptr    */
			/* based on whether there is bgutil aware queuing at higher layers. */ 
			oms_bgutil_global_info_access (node_objid, link_objid,
					bgutil_static_state_pptr, &delay_layer_info_ptr);
			
			
			/* Obtain reference to channel state for transmitter channel of interest */
			chan_state_ptr = (OmsT_Pipeline_Channel_State*) op_ima_obj_state_get (tx_ch_objid);

			if (chan_state_ptr == OPC_NIL)
				{
				sprintf (msg0,
					"Oms_Bgutil: Unable to retrieve channel state information from transmitter channel");
				
				op_sim_end (msg0, VOSC_NIL, VOSC_NIL, VOSC_NIL);
				}
			
			chan_state_ptr->static_bgutil_state_ptr = *bgutil_static_state_pptr;
		
			/* Install channel state info back with the transmitter channel objiect */
			op_ima_obj_state_set (tx_ch_objid, chan_state_ptr);
			}			
		}
	
	/* We will use a local varible pointing to our static state. */
	bgutil_static_state_ptr = *bgutil_static_state_pptr;
	
	/* Get and possibly set up routed utilization structures. */	
	if (bgutil_routed_state_pptr == OPC_NIL)
		{
		/* Our client is not assuming responsibility for storing our routed	*/
		/* state information.  We must do it ourselves.						*/
		
		/* Get the current routed bgutil state off this channel object.	If 	*/
		/* the object state pointer is OPC_NIL, we need to set up the 		*/
		/* routed utilization. 												*/	
		/* The link object state ptr (accessed via op_ima_obj_state_get) by */
		/* convention should be be a pointer to a pointer to 				*/
		/* OmsT_Bgutil_Routed_State.										*/
		/* The state of the transmitter channel actually is of type 		*/
		/* OmsT_Pipeline_Channel_State. But since the first member of that	*/
		/* structure is the routed state, this operation is ok.				*/
		bgutil_routed_state_pptr = (OmsT_Bgutil_Routed_State **) op_ima_obj_state_get (tx_ch_objid);

		if (bgutil_routed_state_pptr == OPC_NIL)
			{
			/* The  bgutil routed state p-pointer has never been set, so 	*/
			/* this must be the first time we have been called for this 	*/
			/* transmiter channel. Initialize the bgutil routed state       */
			/* pointer. Assume the service rate on the link will be in bps.	*/
			/* If this packet is a tracer, it must necessarily be the first */ 
			/* tracer on the link - if so, allocate the bgutil routed state */

		   	if (traf_config_info_ptr->do_scaling) 
		   		{
		   		bgutil_routed_state_ptr = oms_bgutil_routed_state_create (
		   			UNITS_IN_BPS, DO_SCALE);
			   	}
			else
			   	{
			   	bgutil_routed_state_ptr = oms_bgutil_routed_state_create( 
			   		UNITS_IN_BPS, DO_NOT_SCALE);
				}


			/* Create the state which will be passed in to op_dist_qwait_est*/
			/* as the state information for the 2 call back functions: one 	*/
			/* returns the background utilization work of a "estimation" or */
			/* background job.												*/	
			/* The other returns the "estimation" or background work over a */
			/* long	interval.												*/
			pk_work_proc_state_ptr = oms_bgutil_link_work_proc_state_create (tx_ch_objid, tx_drate);
		
			/* We need a pointer back to static state pointer. */
			pk_work_proc_state_ptr->bgutil_static_state_ptr = bgutil_static_state_ptr;
			
			/* The pk_work_proc_state_ptr is stored in the routed state. */
			bgutil_routed_state_ptr->pk_work_proc_state_ptr = pk_work_proc_state_ptr;

			/* Set the delay layer info pointer in the routed state. */
			bgutil_routed_state_ptr->delay_layer_info_ptr = delay_layer_info_ptr;
			
			/* We will use op_ima_obj_state_set to store in the channel 	*/
			/* object a dynamically  allocated pointer to the 				*/
			/* bgutil_routed_state_ptr.										*/
			bgutil_routed_state_pptr = (OmsT_Bgutil_Routed_State **) 
				op_prg_mem_alloc (sizeof (OmsT_Bgutil_Routed_State *));
			*bgutil_routed_state_pptr = bgutil_routed_state_ptr;
				

			/* Install on this channel the pointer to the bgutil routed state pointer. */
			op_ima_obj_state_set (tx_ch_objid, bgutil_routed_state_pptr);
			}
		}
	else	
		{
		if (*bgutil_routed_state_pptr == OPC_NIL)
			{
			/* The  bgutil routed state p-pointer has never been set, so 	*/
			/* this must be the first time we have been called for this 	*/
			/* transmiter channel.Initialize the bgutil routed state pointer*/
			/* Assume the service rate will be in bps.						*/
		    /* If this packet is a tracer, it must necessarily be the first */ 
			/* tracer on the link - if so, allocate the bgutil routed state */

			if (traf_config_info_ptr->do_scaling) 
				{
				*bgutil_routed_state_pptr = oms_bgutil_routed_state_create (
					UNITS_IN_BPS, DO_SCALE);
					}
			else
				{
				*bgutil_routed_state_pptr = oms_bgutil_routed_state_create (
					UNITS_IN_BPS, DO_NOT_SCALE);
				}

			/* Create the state which will be passed in to op_dist_qwait_est*/
			/* as the state information for the 2 call back functions: one 	*/
			/* returns the background utilization work of a "estimation" or */
			/* background job.												*/	
			/* The other returns the "estimation" or background work over a */
			/* long	interval.												*/
			pk_work_proc_state_ptr = oms_bgutil_link_work_proc_state_create (tx_ch_objid, tx_drate);
			
			/* We need a pointer back to static state pointer. */
			pk_work_proc_state_ptr->bgutil_static_state_ptr = bgutil_static_state_ptr;

			/* The pk_work_proc_state_ptr is stored in the routed state. */
			(*bgutil_routed_state_pptr)->pk_work_proc_state_ptr = pk_work_proc_state_ptr;
			
			/* Set the delay layer info pointer in the routed state. */
			(*bgutil_routed_state_pptr)->delay_layer_info_ptr = delay_layer_info_ptr;
			}

		/* We will use a local varible pointing to our routed state. */
		bgutil_routed_state_ptr = *bgutil_routed_state_pptr;
		}		
	
	/* Use a local varible pointing to our pk_work_proc_state. */	
	pk_work_proc_state_ptr = (OmsT_Bgutil_Link_Work_Proc_State *) bgutil_routed_state_ptr->pk_work_proc_state_ptr;
	
	/* Get the insertion time of this packet. */
	cur_insertion_time = op_td_get_dbl (pkptr, OPC_TDA_PT_PK_INSERT_TIME);

	/* Get the current specified static background utilization.	*/
	cur_static_bgutil = oms_bgutil_static_utilization_get (bgutil_static_state_ptr,
		cur_insertion_time, OmsC_Bgutil_Get_Prev);

	/* Set the pure stat writing mode based on the information in the delay layer */
	/* info. If the stat_write_only mode is used we  will include the background  */
	/* traffic in the statistics, but will not consider the additional delay it   */
	/* causes. This should be used in case there is a bgutil aware queuing scheme */
	/* configured at a higher layer, such as IP interface or ATM, that already    */
	/* accounts for the additional delay caused by the presence of background     */
	/* traffic. The bgutil_delay calculation on the transmitter should then be    */
	/* disabled in order not to count this delay twice.                           */
	if (bgutil_routed_state_ptr->delay_layer_info_ptr != OPC_NIL)
		{
		if (*bgutil_routed_state_ptr->delay_layer_info_ptr > OmsC_Bgutil_Layer_Link)
			{
			/* There is background traffic sensitive queuing at a higher layer. */
			/* Use the pure stat write mode to avoid delay double-counting.     */
			stat_write_only = OPC_TRUE;
			}
	    }
	
	/* Get ready to do the background utilization delay calculation.		*/
	/* We do the background utilization delay calculation for each segment 	*/
	/* of time which has a different routed background utilization value 	*/
	/* (we are using a weighted average of the static background utilization,*/
    /* which is OK for now).												*/	
	/* To do this, we loop over each segment, until the background 			*/
	/* utilization table does not have any entries which expire before the 	*/
	/* cur_insertion_time (we are doing the background utilization delay 	*/
	/* calculation up until cur_insertion_time). 							*/

	/* cache the value of the last time we updated stats on this channel. */
	prev_last_stat_update_time = pk_work_proc_state_ptr->last_stat_update_time;

	/* Get the current time. */
	cur_time = op_sim_time();

	/* Do processing related to detecting peaks of explicit traffic.		*/
	oms_bgutil_check_for_completed_bucket (pkptr, tx_ch_objid, cur_time);

	do 	
		{
		if (bgutil_routed_state_ptr->table.expiration_time > cur_insertion_time)
			{						
			/* The next entry of the background utilization table to expire	*/
		    /* will expire past cur_insertion_time, so this is our last (and*/
		    /* possibly only) segment of time with a different routed 		*/
			/* background utilization value, so this is	our last iteration 	*/
			/* of this loop.												*/
			final_iteration = OPC_TRUE;
			
			/* We want to update the background utlization calculation up 	*/
			/* to the current packet's insertion time.						*/
			update_until_time = cur_insertion_time;
			
			/* Get the current specified routed background utilization.		*/
			/* If this packet is a tracer packet we do not want to update   */
			/* the bgutil routed state based on the new traffic it carries  */
			/* now, but only later after we evaluate the delay for this     */
			/* packet. Therefore we pass in OPC_NIL for the pkptr argument. */
			cur_routed_bgutil = 
				oms_bgutil_routed_utilization_get (bgutil_routed_state_ptr, 
					OPC_NIL , update_until_time, tx_drate, 	
					&cur_routed_packets_per_sec, &cur_routed_pk_size_std_dev,
					OmsC_Bgutil_Get_Prev);
			}
		else
			{
			/* The background utilization table has an entry which will 	*/
			/* expire before cur_insertion_time (which means the background */
			/* utilization load changes	before cur_insertion_time), so we 	*/
			/* want to do the background utilization delay calculation now 	*/
			/* just for the segment of time which has constant background 	*/
			/* utiliaztion load.  We then have another iteration for the 	*/
			/* next segment of time that has constant background utiliaztion*/
		    /* load.														*/
			final_iteration = OPC_FALSE;

			/* This segment of time that has constant background utilization*/
		    /* load ends at when the next entry in the table expires.		*/
			update_until_time = bgutil_routed_state_ptr->table.expiration_time;
			
			/* Store the previous load information values.  When we do the 	*/
			/* background utiliaztion delay calculation below, it is for the*/
		    /* time up until the update_until_time, so we use the background*/
		    /* utilization load values which are valid over that time interval*/
			cur_routed_bgutil = bgutil_routed_state_ptr->table.total_utilization;
			cur_routed_packets_per_sec = bgutil_routed_state_ptr->table.total_packets_per_sec;
			cur_routed_pk_size_std_dev = bgutil_routed_state_ptr->table.weighted_pk_size_std_dev;
			
			/* Now that we have stored the load information, purge the entry*/
			/* which expires at update_until_time from the table.			*/
			/* Use OPC_NIL as the packet_ptr parameter so that the 			*/
			/* background utilization table won't be updated any background */
			/* utilization load information carried in pktpr.				*/
			oms_bgutil_routed_utilization_get (bgutil_routed_state_ptr, OPC_NIL,
				update_until_time, tx_drate, &dummy, &dummy, OmsC_Bgutil_Get_Prev);
			}
		
		/* Add together the background utilization we might have gotten		*/
		/* from bgutil packets and from the link background utilization		*/
	    /* attribute.														*/
		cur_bgutil = cur_routed_bgutil + cur_static_bgutil;

		/* Set the the routed utilization on the pk_work_proc_state_ptr. */
		/* This value will be used for the long interval estimation. 	*/
		pk_work_proc_state_ptr->base_state.routed_background_utilization = cur_routed_bgutil;
		
		/* Check if this is the final iteration */
		if (final_iteration == OPC_TRUE)
			{
			/* This is the final loop, so now we want to count the pkptr in */
			/* the accumulators which we use to calculate the mean of 		*/
			/* packets sizes which have been transmitted across this link 	*/
			/* on this transmitter channel.	(Side note: if final_iteration 	*/
			/* is false, pk_work_accum and pk_count will have already been 	*/
			/* incremented to a non-zero value because final_iteration can	*/
			/* only be false if there has been a packet which put an entry 	*/
			/* in the routed background utilization table.  This prevents a */
			/* divide by 0 error).											*/
			bgutil_routed_state_ptr->pk_work_accum += tx_delay;
			bgutil_routed_state_ptr->pk_count++;
			}
	
		/* Calculate the mean job size.   We will use mean job size 	*/
		/* as the size of the background delay packets. 				*/
		/* We will use one of 4 methods to calculate the mean job size. */

		/* Method #1: if routed bgutil is present, and there is a       */
		/* a specified average packet size for the static bgutil, we    */
		/* combine the routed bgutil average packet size with the       */
		/* static bgutil packet size in a weighted harmonic average -   */
		/* based on the latter, we estimate the mean job size.          */

		/* Method #2: if there is a specified average packet size for   */
		/* static bgutil, but routed bgutil is not present, then we     */
		/* base the estimation of the mean job size on the specified    */
		/* static bgutil average packet size alone. 					*/
		
		/* Method #3: if routed bgutil is present, but if there is no   */
		/* average specified for static bgutil, then we base the estimation */
		/* for the mean job size on the average packet size for routed  */
		/* bgutil alone. */

		/* Method #4: if no average packet size information is available*/
		/* neither for static nor for routed bgutil, then we base the   */
		/* estimation for the mean job size on a running average of mean*/
		/* job sizes for explicit packets already seen on this link.    */
	
		if ((bgutil_static_state_ptr != OPC_NIL) && (bgutil_static_state_ptr->index_max >= 0) && 
			(cur_routed_packets_per_sec > 0.0))
			{
			/* Method #1 */
			/* Take the mean packet transmission delay to be the  weighted */
			/* harmonic average of the routed and static mean transmission */
			/* delays, with weights given by the bps rates of static and   */
			/* routed bgutil.         									   */
			
			/* We will consider the time average of the static bgutil packet */
			/* size over the stats backdate interval. The average packet     */
			/* size for the static bgutil load goes into the computation of  */
			/* a mean job size for the transmitter. 						 */
			avg_static_bgutil = oms_bgutil_static_utilization_weighted_av_get (
				(*bgutil_static_state_pptr), prev_last_stat_update_time, cur_insertion_time, &dummy_int); 
		   
			/* Note that:  mean tx delay = (total_bps/total_pps) / tx_drate = total utilization/total pps */
			/* because total bps rate/ tx_drate = total utilization. This is key to the formula below.    */
			mean_pk_txdel = (cur_routed_bgutil + avg_static_bgutil)/ 
				(cur_routed_packets_per_sec + avg_static_bgutil*tx_drate/((*bgutil_static_state_pptr)->avg_pk_size)); 
			
			bg_pk_arrival_rate = cur_bgutil/mean_pk_txdel;
			
			/* Calculate the static utilization scaling factor. */
			if (avg_static_bgutil > 0.0)
				static_util_scaling_factor = ((cur_routed_bgutil + avg_static_bgutil) / cur_routed_bgutil);
			}
		else if ((bgutil_static_state_ptr != OPC_NIL) && (bgutil_static_state_ptr->index_max >= 0))
			{
			/* Method #2 */
			/* The packet size information included  */
			/* in the static state takes precedence. */
			mean_pk_txdel = ((*bgutil_static_state_pptr)->avg_pk_size) / tx_drate; 
			bg_pk_arrival_rate = cur_static_bgutil / mean_pk_txdel; 	
			
			/* Set the value of the scaling factor to indicate there */
			/* is no routed bgutil present.                          */
			static_util_scaling_factor = OMSC_BGUTIL_ONLY_STATIC_BGUTIL;
			}	
		else if (cur_routed_packets_per_sec > 0.0)
			{
			/* Method #3 */
			/* Use the current routed packets per second  as the 	*/
			/* background packet arrival rate.						*/
			bg_pk_arrival_rate = cur_routed_packets_per_sec;
			
			/* We have a packets per second which was specified by a 	*/
			/* routed background utilization tracer packet.				*/
			mean_pk_txdel = cur_bgutil / bg_pk_arrival_rate;
			}
		else
			{
			/* Method #4 */
			/* Calculate the mean job size, as a running average of 	*/
			/* job service times (tx_delay).  We will use mean job size */
			/* as the size of the bg delay packets. */
			mean_pk_txdel = bgutil_routed_state_ptr->pk_work_accum / bgutil_routed_state_ptr->pk_count;
			
			/* Minimum mean job size is a single bit packet */
			/* to avoid a division by 0. 					*/ 
			if (mean_pk_txdel == 0.0)
				{
				mean_pk_txdel = 1.0 / tx_drate;
				}
		
			/* Calc the mean bg packet arrival rate. */
			bg_pk_arrival_rate = cur_bgutil / mean_pk_txdel; 
			}
	
		/* Install mean_pk_txdel for use as the background packet job size. */
		pk_work_proc_state_ptr->base_state.est_job_work_mean = mean_pk_txdel;

		/* Look at the ratio of pk size to the pk size std deviation	*/
		/* to determine if we should use the M/D/1 or M/M/1 steady		*/
		/* state result. This flag will be used in the job estimation 	*/
		/* functions to determine if we should use an M/D/1 queue or 	*/
		/* an M/M/1 queue (constant size vs an exponentially 			*/
		/* distributed job size).										*/
		std_dev_ratio = (cur_routed_pk_size_std_dev / tx_drate) / mean_pk_txdel;
	
		if (std_dev_ratio < OMSC_BGUTIL_MM1_STD_DEV_RATIO)
			{
			/* Estimation jobs sizes use a fixed size of mean_pk_txdel. */
			pk_work_proc_state_ptr->base_state.use_mm1 = OPC_FALSE;
			}
		else
			{
			/* Estimation jobs sizes will be exponentially distributed. */
			pk_work_proc_state_ptr->base_state.use_mm1 = OPC_TRUE;
			}
	
		/* The qwait_handle maintains state information about the queue		*/
		/* and the background work in the queue.  Part of the state			*/
		/* in the qwait_handle concerns future events.  If the utilization	*/
		/* has increased sufficiently since the last time we used this qwait*/
		/* handle, we want to reset the state in the qwait handle concerning*/
		/* future events because the effects of the current utilization now */
		/* dominate the effects of the previous utilization.				*/
		/* We also peek inside the qwait handle to see if the planned start */
		/* of the estimation interval is in the future with respect to this */
		/* packet insertion, which is the end of the estimation interval.	*/
		if (bgutil_routed_state_ptr->qwait_handle.est_start_time > update_until_time &&
			cur_bgutil > 2.0 * bgutil_routed_state_ptr->prev_utilization)
			{
			/* Our utilization at least doubled since the last time we had 	*/
			/* an update. Reset the state of the qwait_handle by calling 	*/
			/* op_dist_qwait_est with the est_job_arrival_rate parameter 	*/
			/* set to 0.0.													*/
			op_dist_qwait_est (bgutil_routed_state_ptr->qwait_handle.prev_est_end_time,  
			 	0.0, pk_work_proc_state_ptr, 0.0, &bgutil_routed_state_ptr->qwait_handle);  
			}

		/* Save the this utilization for the next time. */
		bgutil_routed_state_ptr->prev_utilization = cur_bgutil;
	
		/* Calculate the estimated bg delay. */
		if (final_iteration == OPC_TRUE)
			{
			/* Calculate the estimated bg delay and update utilization 		*/
			/* statistics. Pass the tx_delay in so it can be added to the q */
			/* state information retained by the qwait_handle.				*/

			/* If we have done other iterations of this do/while loop,      */
			/* we may have previously accumulate values of bg_delay.		*/
			
			/* Check whether we need to estimate the delay caused by background */
			/* traffic or only write statistics and ignore the bg_delay.        */
			if (stat_write_only)
				{
				/* Write the link statistics. */
				oms_bgutil_link_stats_update (update_until_time, tx_delay, 
					pk_work_proc_state_ptr, &bgutil_routed_state_ptr->qwait_handle);
			
				/* Do not consider the delay caused by background traffic. */
				bg_delay = 0.0;
				}
			else 
				{
				/* Based on the flow mixing mode we will use different  */
				/* minisim procedures for estimating the delay.         */
				if (flow_mixing_enabled)
					{
					bg_delay +=  oms_bgutil_qwait_estimate (update_until_time, 
					bg_pk_arrival_rate, pk_work_proc_state_ptr, 
					tx_delay, OPC_TRUE, 0.0, &bgutil_routed_state_ptr->qwait_handle,
					bgutil_routed_state_ptr, static_util_scaling_factor);
					}
				else
					{
					bg_delay += op_dist_qwait_est (update_until_time,  
					bg_pk_arrival_rate, pk_work_proc_state_ptr,  
					tx_delay, &bgutil_routed_state_ptr->qwait_handle); 
					}
				}
			}
		else
			{
			/* Calculate the estimated bg delay and update utilization 		*/
			/* statistics. Because this is not the final iteration, we do 	*/
			/* not add in the work due to pkptr, so we pass in 0 for tx_delay.*/
			/* Treat this as a 0 bit packet arriving at update_until_time. */
			
			/* Check whether we need to estimate the delay caused by background */
			/* traffic or only write statistics and ignore the bg_delay.        */          
			if (stat_write_only)
				{
				/* Write the link statistics. */
				oms_bgutil_link_stats_update (update_until_time, 0.0, pk_work_proc_state_ptr,
					&bgutil_routed_state_ptr->qwait_handle);
				
				/* Do not consider the delay caused by background traffic. */
				new_bg_delay_at_update_until_time = 0.0;
				}
			else
				{
			    /* Based on the flow mixing mode we will use different  */
				/* minisim procedures for estimating the delay.         */
				if (flow_mixing_enabled)
					{
					new_bg_delay_at_update_until_time = oms_bgutil_qwait_estimate (update_until_time, 
					bg_pk_arrival_rate, pk_work_proc_state_ptr, 0, OPC_TRUE, 0.0,
					&bgutil_routed_state_ptr->qwait_handle, bgutil_routed_state_ptr, static_util_scaling_factor);
					}
				else
					{
					new_bg_delay_at_update_until_time = op_dist_qwait_est (update_until_time,  
					bg_pk_arrival_rate, pk_work_proc_state_ptr, 0,  
					&bgutil_routed_state_ptr->qwait_handle); 
					}
				}
				
			if (prev_last_stat_update_time >= cur_insertion_time)
				{
				/* there is already backlogged bgutil work in front of this packet. */
				/* all additional bgutil work queues in front of this packet. */
				bg_delay += new_bg_delay_at_update_until_time;
				}
			else
				{
				if (bg_delay > 0)
					{
					/* there is backlogged bgutil work from an ealier iteration of this loop. */
					/* all additional bgutil work queues in front of this packet. */
					bg_delay += new_bg_delay_at_update_until_time;
					}
				else if (update_until_time + new_bg_delay_at_update_until_time <= cur_insertion_time)
					{
					/* no backlogged bgutil work, and */
					/* this bg_delay is gone by the time cur_insertion_time occurs. */
					bg_delay = 0;
					}
				else
					{
					/* case: (update_until_time + new_bg_delay_at_update_until_time > cur_insertion_time) */
					/* no prior backlogged bgutil work, but this has crossed the boundry. */
					/* the bgutil delay will be bg_delay remaining at time cur_insertion_time. */
					bg_delay =  (update_until_time + new_bg_delay_at_update_until_time) - cur_insertion_time;
					}
				}
			}
	
		
		if (op_prg_odb_ltrace_active ("bgutil_delay"))
			{
			/* Print out debugging information. */
			op_prg_odb_print_major ("Calculated a background utilization delay for an explicitly modeled packet.", OPC_NIL);
			sprintf (msg0, "expl. pk id:                 " SIMC_PK_ID_FMT, op_pk_id (pkptr));
			sprintf (msg1, "expl. pk tx del:             %20.12f", tx_delay);
			sprintf (msg2, "expl. pk queue insert time:  %20.12f", cur_insertion_time);
			sprintf (msg3, "background utilization:      %20.12f", cur_bgutil); 
			sprintf (msg4, "background pks/sec:          %20.12f", bg_pk_arrival_rate);
			sprintf (msg5, "background pk mean tx del:   %20.12f", pk_work_proc_state_ptr->base_state.est_job_work_mean);
			if (pk_work_proc_state_ptr->base_state.use_mm1 == OPC_FALSE)
				{
				sprintf (msg6, "background pk size dist:     %20s", "Constant");
				}
			else
				{
				sprintf (msg6, "background pk size dist:     %20s", "Exponential");  
				}
			sprintf (msg7, "background utilization delay:%20.12f", bg_delay);

			op_prg_odb_print_minor (msg0, msg1, msg2, msg3, msg4, msg5, msg6, msg7, OPC_NIL);
			}
		} while (final_iteration == OPC_FALSE); 
	
	/* Check whether this is a tracer packet. */
	if (op_pk_encap_flag_is_set (pkptr, OMSC_BGUTIL_ENCAP_FLAG_INDEX))
		{
		/* This packet is a tracer packet. We need to update the bgutil  */
		/* routed state based on the new information in the packet.      */
		oms_bgutil_routed_utilization_get (bgutil_routed_state_ptr, pkptr,
				cur_time, tx_drate, &dummy, &dummy, OmsC_Bgutil_Get_Prev);

		/* If flow mixing mode is enabled we need to generate  */
		/* new arrivals based on the updated flow information. */
		if (flow_mixing_enabled)
			{
			oms_bgutil_pkt_arrivals_store (bgutil_routed_state_ptr, 
				OPC_NIL, cur_time, 2.0 * cur_time, OmsC_Bgutil_New_Tracer_All_Flows);
			
	        /* This function is needed to skip old generation arrival elements */
			/* and get reference to the latest arrival information element.	   */	
			oms_bgutil_next_pkt_arrv_time_compute (bgutil_routed_state_ptr, 
				cur_time, 2.0 * cur_time);
			}
		}
	
	if ((pk_work_proc_state_ptr->last_stat_update_time > cur_time + bg_delay) &&
		(stat_write_only == OPC_FALSE))
		{
		/* As a sanity check, make sure last_stat update time and 		*/
		/* bg_delay are in synch.										*/
		bg_delay = pk_work_proc_state_ptr->last_stat_update_time - cur_time;
		}
	
	/* Update when the last stat update will occur at the end of this 	*/
	/* packet transmission. The kernel will do this stat update.		*/
	pk_work_proc_state_ptr->last_stat_update_time = cur_time + bg_delay + tx_delay;
	
	FRET (bg_delay);
	}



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
	double *        bgutil_packets_ptr)
	{
	OmsT_Bgutil_Routed_State*				bgutil_routed_state_ptr = OPC_NIL;
	OmsT_Bgutil_Router_Work_Proc_State* 	pk_work_proc_state_ptr = OPC_NIL;
	OmsT_Bgutil_Traf_Config_Info*			traf_config_info_ptr = OPC_NIL; 
	double									cur_packets_per_sec;
	double									cur_routed_pk_size_std_dev;
	double									utilization;
	double									bg_delay;
	Boolean									is_tracer_pkt = OPC_FALSE;
	double									cur_avg_bits_per_packet;
	double									capacity; 
    double								    dummy;
	static Boolean                          flow_mixing_enabled;
	
	/* This procedure calculates the delay due to routed utilization. 	*/
	/* For efficiency purposes, this should only be called if			*/
	/* op_tim_init is known to have returned OPC_COMPCODE_SUCCESS.		*/
	/* We assume a valid (non-nil) value for bgutil_routed_state_pptr	*/
	/* *bgutil_routed_state_pptr should be initialized by the client	*/
	/* to OPC_NIL and we will fill in the pointer.						*/
	/* Returns the delay, and optionally fill in the amount of bytes/pkt*/
	FIN (oms_bgutil_router_delay_calculate_core (pkptr, ....));

	/* capacity variable to send into oms_bgutil_routed_utilization_get()*/
	capacity = packet_processing_rate; 
	
	if (*bgutil_routed_state_pptr == OPC_NIL)
	    {
		/* We have never filled in bgutil_routed_state_pptr and hence 	*/
		/* have not yet seen a tracer packet.							*/
		/* Check if this is a tracer packet.							*/
		if ((pkptr != OPC_NIL) &&
			op_pk_encap_flag_is_set (pkptr, OMSC_BGUTIL_ENCAP_FLAG_INDEX))
			{
			/* Set up our state.	*/
			traf_config_info_ptr = oms_bgutil_config_info_retrieve(); 
			
			/* Set the flow mixing mode */
			flow_mixing_enabled = traf_config_info_ptr->flow_mixing_enabled;
			
			if (traf_config_info_ptr->do_scaling)
				{
				if (rate_in_pps)
					{
					*bgutil_routed_state_pptr = oms_bgutil_routed_state_create (
						UNITS_IN_PPS, DO_SCALE );
					}
				else
					{
					*bgutil_routed_state_pptr = oms_bgutil_routed_state_create (
						UNITS_IN_BPS,  DO_SCALE );
					}
				}
			else
				{
				if (rate_in_pps)
					{
					*bgutil_routed_state_pptr = oms_bgutil_routed_state_create (
						UNITS_IN_PPS, DO_NOT_SCALE);
					}
				else
					{
					*bgutil_routed_state_pptr = oms_bgutil_routed_state_create (
						UNITS_IN_BPS, DO_NOT_SCALE);
					}
				}

			/* Use a local variable to reference the state ptr. */
			bgutil_routed_state_ptr = *bgutil_routed_state_pptr;

			/* Create the state which will be passed in to op_dist_qwait_est*/
		    /* as the state information for the 2 call back functions: one 	*/
			/* returns the background utilization work of a "estimation" or */
			/* background job. The other returns the "estimation" or 		*/
			/* background work over a long interval.						*/
			/* Store rate in pps as a negative value.						*/
			if (rate_in_pps)
				pk_work_proc_state_ptr = oms_bgutil_router_work_proc_state_create (-packet_processing_rate);
			else
				pk_work_proc_state_ptr = oms_bgutil_router_work_proc_state_create (packet_processing_rate);

			/* Processing rate is set up only once the tracer packet has	*/
			/* been visited and appropriate packet sizes or count obtained.	*/

			/* Save the pk_work_proc_state_ptr in the bgutil_routed_state_ptr.*/
			bgutil_routed_state_ptr->pk_work_proc_state_ptr = pk_work_proc_state_ptr;
			}
		else
			{
			/* This is not a tracer packet and we have not seen any tracer packets.	*/
			if (bgutil_bytes_ptr != OPC_NIL)
				*bgutil_bytes_ptr = 0.0;
			
			if (bgutil_packets_ptr != OPC_NIL)
				*bgutil_packets_ptr = 0.0;
			FRET (0.0);
			}
		}
			
	/* Use a local variable to reference the state ptr. */
	bgutil_routed_state_ptr = *bgutil_routed_state_pptr;
	
	/* Use a local varible pointing to our pk_work_proc_state. */	
	pk_work_proc_state_ptr = (OmsT_Bgutil_Router_Work_Proc_State *)
		bgutil_routed_state_ptr->pk_work_proc_state_ptr;

				
	/* Get the current specified routed packets per second utilization.	*/
	/* including the average packet size */
	oms_bgutil_routed_utilization_get_core (bgutil_routed_state_ptr, pkptr , 
		cur_insertion_time, capacity, &cur_packets_per_sec, 
		&cur_routed_pk_size_std_dev, &cur_avg_bits_per_packet,
		OPC_NIL, OmsC_Bgutil_Get_Cur);
	
	/* Check whether the packet is a tracer packet. */
	if ((pkptr != OPC_NIL) && op_pk_encap_flag_is_set (pkptr, OMSC_BGUTIL_ENCAP_FLAG_INDEX))
		{
		/* This is a tracer packet. */
		is_tracer_pkt = OPC_TRUE;
		
		/* Set appropriate processing duration for 1 packet */
		if (rate_in_pps)
			{
			/* fixed processing rate per packet */
			pk_work_proc_state_ptr->base_state.est_job_work_mean = 
				1 / packet_processing_rate;
			}
		else
			{
			/* rate in bps based on an average bits per packet */
			pk_work_proc_state_ptr->base_state.est_job_work_mean = 
				cur_avg_bits_per_packet / packet_processing_rate;
			}
		}

	/* Set the the routed utilization on the pk_work_proc_state_ptr. 	*/
	/* This value will be used for the long interval estimation. 		*/
	utilization = cur_packets_per_sec * pk_work_proc_state_ptr->base_state.est_job_work_mean;

	pk_work_proc_state_ptr->base_state.routed_background_utilization = utilization;

	/* Set the value of the packet size standard deviation.  This will be 	*/
	/* used in the job estimation functions to determine if we should	  	*/
	/* use an M/D/1 queue or an M/M/1 queue (i.e. a fixed size vs an		*/
	/* exponentially distributed job size).									*/
	pk_work_proc_state_ptr->base_state.use_mm1 = OPC_FALSE;
	
	/* The qwait_handle maintains state information about the queue			*/
	/* and the background work in the queue.  Part of the state				*/
	/* in the qwait_handle concerns future events.  If the utilizatation	*/
	/* has increased sufficiently since the last time we used this qwait 	*/
	/* handle, we want to reset the state in the qwait handle concerning	*/
	/* future events because the effects of the current utilization now 	*/
	/* dominate the effects of the previous utilization.					*/
	/* We also peek inside the qwait handle to see if the planned start 	*/
	/* of the estimation interval is in the future with respect to this 	*/
	/* packet insertion, which is the end of the estimation interval.		*/
	if (bgutil_routed_state_ptr->qwait_handle.est_start_time > cur_insertion_time &&
		utilization > 2.0 * bgutil_routed_state_ptr->prev_utilization)
		{
		/* Our utilization at least doubled since the last time we had an 	*/
		/* update. Reset the state of the qwait_handle by calling 			*/
		/* op_dist_qwait_est with the est_job_arrival_rate parameter set to 0.0*/
		op_dist_qwait_estimate (bgutil_routed_state_ptr->qwait_handle.prev_est_end_time,  
			0.0, pk_work_proc_state_ptr, 0.0, bgutil_removal, 0.0, 
			&bgutil_routed_state_ptr->qwait_handle); 
		}

	/* Save the utilization for the next time. */
	bgutil_routed_state_ptr->prev_utilization = utilization;

	/* Prepare callback to possibly drop bgutil packets if not enough	*/
	/* space to store them.												*/
	pk_work_proc_state_ptr->buffer_space = free_space;
	pk_work_proc_state_ptr->dropped_bytes = 0.0;
	pk_work_proc_state_ptr->dropped_packets = 0.0;
	pk_work_proc_state_ptr->avg_bytes_per_packet = cur_avg_bits_per_packet / 8;
	pk_work_proc_state_ptr->num_packets = 0;
	pk_work_proc_state_ptr->num_bytes = 0;

	/* Calculate the estimated bg delay. Based on the flow  */
	/* mixing mode we will use different minisim procedures */ 
	/* for estimating the delay.                            */
	if (flow_mixing_enabled)
		{
		bg_delay = oms_bgutil_qwait_estimate (cur_insertion_time, cur_packets_per_sec, 
			pk_work_proc_state_ptr,	
			explicit_packet_service_time,
			bgutil_removal, processed_bgutil,
			&bgutil_routed_state_ptr->qwait_handle, bgutil_routed_state_ptr, 1.0);
		}
	else
		{
		bg_delay = op_dist_qwait_estimate (cur_insertion_time, cur_packets_per_sec,  
			pk_work_proc_state_ptr,	 
			explicit_packet_service_time, 
			bgutil_removal, processed_bgutil, 
			&bgutil_routed_state_ptr->qwait_handle); 
		}
		
	/* If requested, convert delay into a number of bytes and packets */
	if (bgutil_packets_ptr != OPC_NIL)
		*bgutil_packets_ptr = pk_work_proc_state_ptr->num_packets;
	if (bgutil_bytes_ptr != OPC_NIL)
		*bgutil_bytes_ptr = pk_work_proc_state_ptr->num_bytes;

	if (op_prg_odb_ltrace_active ("bgutil_delay"))
		{
		char	msg0 [512], msg1 [512], msg2 [512], msg3 [512];
		char	msg4 [512], msg5 [512], msg6 [512], msg7 [512];
		/* Print out debugging information. */
		op_prg_odb_print_major ("Calculated a background utilization delay for an explicitly modeled packet.", OPC_NIL);
		if (pkptr == OPC_NIL)
			sprintf (msg0, "expl. pk id:                    %20s", "NIL PACKET");
		else
			sprintf (msg0, "expl. pk id:                    " SIMC_PK_ID_FMT, op_pk_id (pkptr));
		
		sprintf (msg1, "expl. pk process del:           %20.12f", explicit_packet_service_time);
		sprintf (msg2, "expl. pk queue insert time:     %20.12f", cur_insertion_time);
		sprintf (msg3, "background utilization:         %20.12f", utilization); 
		sprintf (msg4, "background pks/sec:             %20.12f", cur_packets_per_sec);
		sprintf (msg5, "background pk mean process del: %20.12f", pk_work_proc_state_ptr->base_state.est_job_work_mean);
		sprintf (msg6, "background pk process dist:     %20s", "Constant");
		sprintf (msg7, "background utilization delay:   %20.12f", bg_delay);

		op_prg_odb_print_minor (msg0, msg1, msg2, msg3, msg4, msg5, msg6, msg7, OPC_NIL);
		}

	if (is_tracer_pkt)
		{
		/* This packet is a tracer packet. We need to update the bgutil  */
		/* routed state based on the new information in the packet.      */
		oms_bgutil_routed_utilization_get (bgutil_routed_state_ptr, pkptr,
				cur_insertion_time, capacity, &dummy, &dummy, OmsC_Bgutil_Get_Prev);

		/* If flow mixing mode is enabled we need to generate  */
		/* new arrivals based on the updated flow information. */
		if (flow_mixing_enabled)
			{
			oms_bgutil_pkt_arrivals_store (bgutil_routed_state_ptr, 
				OPC_NIL, cur_insertion_time, 2.0 * cur_insertion_time, OmsC_Bgutil_New_Tracer_All_Flows);
		
			/* This function is needed to skip old generation arrival elements */
			/* and get reference to the latest arrival information element.	   */	
			oms_bgutil_next_pkt_arrv_time_compute (bgutil_routed_state_ptr, 
				cur_insertion_time, 2.0 * cur_insertion_time);
			}
		}	
	
	FRET (bg_delay);
	}


OMSC_EXPORT OmsT_Bgutil_Channel_State*
oms_bgutil_channel_state_create()
	{
	OmsT_Bgutil_Channel_State*			state_ptr;
	static Pmohandle					channel_state_pmo_handle = OPC_NIL;

	/* Creates a structure to hold congestion area info related to a channel. */
	FIN (oms_bgutil_channel_state_create ())

	/* Only register this class of memory on the first call.  */
	if (!channel_state_pmo_handle)
		{
		/* Obtain the memory category's handle. */
		channel_state_pmo_handle = op_prg_pmo_define ("OMS Bgutil Channel State",
			sizeof (OmsT_Bgutil_Channel_State), 25);
		}

	/* Obtain a single channel state object from the pooled memory category. */
	state_ptr = (OmsT_Bgutil_Channel_State*) op_prg_pmo_alloc (channel_state_pmo_handle);

	/* Initialize the members. */
	state_ptr->routed_bgutil_state_ptr = OPC_NIL;
	state_ptr->port_name_ptr           = OPC_NIL;
	state_ptr->node_name_ptr           = OPC_NIL;
	state_ptr->node_link_name_ptr      = OPC_NIL;
	state_ptr->congestion_area         = OPC_FALSE;
	
	FRET (state_ptr);
	}


OMSC_EXPORT Boolean
oms_bgutil_congestion_areas_enabled ()
	{
	OmsT_Bgutil_Traf_Config_Info*       traf_config_info_ptr;

	static Boolean      status     = OPC_FALSE;
	static Boolean      first_call = OPC_TRUE;     
	
   	/* This function checks whether congestion area */
	/* support is enabled in the attributes.        */
	FIN (oms_bgutil_congestion_areas_enabled ());

	if (first_call)
		{
        /* Check whether there are any demands in the network. */
		if (oms_basetraf_set_bgutil_for_demands())
			{
          	/* Obtain the attribute values of the bgutil config object */
			traf_config_info_ptr = oms_bgutil_config_info_retrieve(); 

			/* Check the attribute value. */
		    if (traf_config_info_ptr->congestion_areas_enabled)
				status = OPC_TRUE;
			}

		first_call = OPC_FALSE;
		}

	FRET (status);
	}


OMSC_EXPORT Boolean
oms_bgutil_state_info_update (Packet* pkptr, double tx_drate, char* node_port_name_ptr, 
	Boolean * previous_congestion_area_ptr, int * num_flows_ptr, double * utilization_ptr, 
	OmsT_Bgutil_Routed_State** bgutil_routed_state_pptr)
    {
	Boolean                             congestion_area = OPC_FALSE;
	Boolean                             match_all = OPC_FALSE;
	Boolean                             utilization_limit = OPC_FALSE;
	Boolean                             num_flows_limit = OPC_FALSE;
	
	double                              cur_time;
	double                              cur_routed_bgutil = 0.0;
	double								dummy;
		
	int                                 num_flows;
	
	OsmT_Bgutil_Congestion_Type         congestion_type = OsmC_Bgutil_No_Violation;
	OmsT_Bgutil_Routed_State*			bgutil_routed_state_ptr = OPC_NIL;
    OmsT_Bgutil_Traf_Config_Info*       traf_config_info_ptr; 

	OmsT_Bgutil_Congestion_Area_Metrics* threshold_metrics_ptr = OPC_NIL;		
    
	
    static Boolean                       report_processing_scheduled = OPC_FALSE;

	/* This function processes and updates the congestion areas info. */ 
	FIN (oms_bgutil_state_info_update (pkptr, ....));
	
	/* Obtain the attribute values of the bgutil config object */
	traf_config_info_ptr = oms_bgutil_config_info_retrieve(); 
	
	
	if (*bgutil_routed_state_pptr == OPC_NIL)
	   {
       /* Setup a bgutil routed state. */ 
	   
	   /* Check whether we have a tracer packet. */
	   if ((pkptr != OPC_NIL) &&
	   	op_pk_encap_flag_is_set (pkptr, OMSC_BGUTIL_ENCAP_FLAG_INDEX))
		{
		/* The  bgutil routed state  pointer has never been set, so 	*/
		/* this must be the first time we have been called for this 	*/
		/* transmiter channel.Initialize the bgutil routed state pointer*/
		/* Assume the service rate will be in bps.						*/
		/* If this packet is a tracer, it must necessarily be the first */ 
		/* tracer on the link - if so, allocate the bgutil routed state */

		if (traf_config_info_ptr->do_scaling) 
			{
			*bgutil_routed_state_pptr = oms_bgutil_routed_state_create (
				UNITS_IN_BPS, DO_SCALE);
			}
		else
			{
			*bgutil_routed_state_pptr = oms_bgutil_routed_state_create (
				UNITS_IN_BPS, DO_NOT_SCALE);
			}
		}
		else
			{
			/* This is not a tracer packet and we have not seen any tracer packets.	*/
			FRET (OPC_FALSE);
			}
		}
	
	/* Obtain the user defined congestion area definition thresholds. */
	threshold_metrics_ptr = traf_config_info_ptr->congestion_area_def_ptr->metrics_ptr;
	match_all = traf_config_info_ptr->congestion_area_def_ptr->match_all;
	
	/* We will use a local variable pointing to our routed state. */
	bgutil_routed_state_ptr = *bgutil_routed_state_pptr;
	
	/* Get the current time. */
	cur_time = op_sim_time ();
	
	/* Get and update the current routed utilization. */
	cur_routed_bgutil = oms_bgutil_routed_utilization_get (bgutil_routed_state_ptr, pkptr,
		cur_time, tx_drate, &dummy, &dummy, OmsC_Bgutil_Get_Cur);
	
   	/* Obtain the current number of flows */
	num_flows = oms_bgutil_num_flows_get (&bgutil_routed_state_ptr->table);
		
	/* Based on the user defined metrics check */
	/* whether this node is a congested area.  */
		
	if (cur_routed_bgutil > threshold_metrics_ptr->utilization) 
		{
		utilization_limit = OPC_TRUE;
		
		if (threshold_metrics_ptr->utilization >= 0.0)
			congestion_type = OsmC_Bgutil_Utilization_Violation;			
		}

	if (num_flows > threshold_metrics_ptr->num_flows)
		{
		num_flows_limit = OPC_TRUE;

 	    if (threshold_metrics_ptr->num_flows >= 0)
            {
			if (congestion_type == OsmC_Bgutil_Utilization_Violation)
				congestion_type = OsmC_Bgutil_Multiple_Violations;	
			else
				congestion_type = OsmC_Bgutil_Num_Flows_Violation;
		    }
		}

	if (match_all)
		{
		if (utilization_limit && num_flows_limit)
			congestion_area = OPC_TRUE;
		}
	else
		{
		if (utilization_limit || num_flows_limit)
			congestion_area = OPC_TRUE;
		}

	
	/* Check whether this is a tracer packet. Add a report if the node is */
	/* a congested area or if it just ceased to be one.                   */
	if (((pkptr != OPC_NIL) && op_pk_encap_flag_is_set (pkptr, OMSC_BGUTIL_ENCAP_FLAG_INDEX)) &&
		((congestion_area) || (!congestion_area && *previous_congestion_area_ptr)))
		{
		char    congestion_area_signal;
		char    message_str [2 * OMSC_HNAME_MAX_LEN];

		OmsT_Ext_File_Handle	congestion_file_hndl;
		

		/* Schedule the detailed report processing at the end of sim. */
		/* We will create OT files based on the detailed info.        */
		if (report_processing_scheduled == OPC_FALSE)
			{
			Oms_Ot_File_Open ();

			Oms_Ot_EndSim_Close ();
			
			op_intrpt_schedule_call (OPC_INTRPT_SCHED_CALL_ENDSIM, 0, oms_bgutil_congestion_area_report_process, 
				(void *) traf_config_info_ptr);
			
			report_processing_scheduled = OPC_TRUE;
			}

		/* Check the congestion area status and mark the    */
		/* the event type in the special signal character.  */
		if (congestion_area)
			{
			if (*previous_congestion_area_ptr)
				{
				/* This channel already was a congestion_area. */
				congestion_area_signal ='='; 
				}
			else
				{
				/* This channel just became a congestion_area. */
				congestion_area_signal ='+'; 
				}
			}
		else
			{
			/* This channel just ceased to be a congestion_area. */
			congestion_area_signal ='-'; 
			}

		/* Initialize the detailed report file if necessary. */	
		if (traf_config_info_ptr->congestion_area_file_hndl == OPC_NIL)
			{
			traf_config_info_ptr->congestion_area_file_hndl = Oms_Ext_File_Handle_Get (
					OMSC_EXT_FILE_PROJ_SCEN_NAME, "congestion_area_report", OMSC_EXT_FILE_GDF); 

			/* Cache the file handle. */
			congestion_file_hndl = traf_config_info_ptr->congestion_area_file_hndl;

			Oms_Ext_File_Open (congestion_file_hndl);

			/* Create the header lines. */				
			Oms_Ext_File_Info_Append (congestion_file_hndl, "CONGESTION AREAS REPORT\n");
			Oms_Ext_File_Info_Append (congestion_file_hndl, "---------------\n\n");
			Oms_Ext_File_Info_Append (congestion_file_hndl, "Time, Node Name, Signal, Utilization [%%], Number of Flows, Type\n");
			Oms_Ext_File_Info_Append (congestion_file_hndl, "-------------------------------------------------------\n");

			Oms_Ext_File_Close (congestion_file_hndl);
			}
		
		/* Create the message body. */
		sprintf (message_str, "%f,%s,%c,%f,%d,%d\n", cur_time, node_port_name_ptr, 
			congestion_area_signal,cur_routed_bgutil, num_flows, congestion_type);
				
		/* Append the message to the detailed report file. */
		Oms_Ext_File_Info_Append (traf_config_info_ptr->congestion_area_file_hndl, 
			message_str);

		/* Store the current status. */
		*previous_congestion_area_ptr = congestion_area;
	}
	
	
  	/* Save this utilization for the next time. */
	bgutil_routed_state_ptr->prev_utilization = cur_routed_bgutil;

	/* Populate the utilization and number of flows pointers. */
	if (num_flows_ptr != OPC_NIL)
		*num_flows_ptr = num_flows;
   	if (utilization_ptr != OPC_NIL)
		*utilization_ptr = cur_routed_bgutil;

	
	FRET (congestion_area);
	}


static OmsT_Bgutil_Routed_Elem*
oms_bgutil_routed_elem_create (Objid vc_objid)
	{
	static int						pmohandle_defined = OPC_FALSE;
	static Pmohandle				pmohandle;
	OmsT_Bgutil_Routed_Elem*		bgutil_elem_ptr;
	
	/** Allocate using pool mem. **/
	FIN (oms_bgutil_routed_elem_create ());

	if (pmohandle_defined == OPC_FALSE)
		{
		pmohandle = op_prg_pmo_define ("OmsT_Bgutil_Routed_Elem", sizeof (OmsT_Bgutil_Routed_Elem), 50);
		pmohandle_defined = OPC_TRUE;
		}
	
	bgutil_elem_ptr = (OmsT_Bgutil_Routed_Elem*) op_prg_pmo_alloc (pmohandle);

	bgutil_elem_ptr->vc_objid = vc_objid;
	bgutil_elem_ptr->ia_time_dist_ptr = OPC_NIL;
	bgutil_elem_ptr->pkt_size_dist_ptr = OPC_NIL;
	
	/* Number of memory blocks having reference to this	*/
	/* data structure. OmsT_Next_Pkt_Arrival_Info will	*/
	/* be the elements maintaining pointer to this.		*/
	bgutil_elem_ptr->num_refs = 0;
	
	FRET (bgutil_elem_ptr);
	}

static OmsT_Bgutil_Src_Elem*
oms_bgutil_src_elem_create (Objid src_objid)
	{
	static int						pmohandle_defined = OPC_FALSE;
	static Pmohandle				pmohandle;
	OmsT_Bgutil_Src_Elem*			src_elem_ptr;
	
	/** Allocate using pool mem. **/
	FIN (oms_bgutil_src_elem_create (src_objid));

	if (pmohandle_defined == OPC_FALSE)
		{
		pmohandle = op_prg_pmo_define ("OmsT_Bgutil_Src_Elem", sizeof (OmsT_Bgutil_Src_Elem), 50);
		pmohandle_defined = OPC_TRUE;
		}
	
	src_elem_ptr = (OmsT_Bgutil_Src_Elem*) op_prg_pmo_alloc (pmohandle);

	src_elem_ptr->src_objid = src_objid;
	op_prg_list_init (&src_elem_ptr->list);

	FRET (src_elem_ptr);
	}

static void
oms_bgutil_src_elem_destroy (OmsT_Bgutil_Src_Elem * src_elem_ptr)
	{
	/** Destroy source conversations hash entry **/
	FIN (oms_bgutil_src_elem_destroy (src_elem_ptr));

	/* Sanity check */
	/* This function shuold only be called when there are no more conversations left */
	if (op_prg_list_size (&src_elem_ptr->list))
		{
		op_sim_end ("Oms_Bgutil: conversation hash entry with non-empty conversations list is being destroyed",
			VOSC_NIL, VOSC_NIL, VOSC_NIL);
		}
	
	op_prg_mem_free (src_elem_ptr);
	
	FOUT;
	}

static void
oms_bgutil_routed_table_init (OmsT_Bgutil_Routed_Table * util_table_ptr, Boolean in_bps, 
	double scaling_factor)
	{
	/** Initializes the specified routed bgutil table.	**/
	FIN (oms_bgutil_routed_table_init (util_table_ptr))

	util_table_ptr->total_utilization = 0.0;
	util_table_ptr->total_packets_per_sec = 0.0;
	util_table_ptr->weighted_pk_size_std_dev = 0.0;
	util_table_ptr->expiration_time = OPC_DBL_INFINITY;
	
	op_prg_list_init (&util_table_ptr->hash); 
	op_prg_list_init (&util_table_ptr->next_pkt_arrvl_sorted_list);
	
	/* Initialize the static bgutil scaling ratio. */
	util_table_ptr->static_bg_scaling_ratio = 1.0;
	
	/* Initialize the static utilization ptr. */
	util_table_ptr->static_util_ptr = OPC_NIL;
	
	/* flag fixing the units the flows in this table will be scaled to (pps or bps)    */
	util_table_ptr->table_in_bps = in_bps; 
	/* the sign of total_wanted_rate is a flag that can enable(+) or disable(-) scaling */
	util_table_ptr->total_wanted_rate = scaling_factor; 		
	FOUT;
	}

static int
oms_bgutil_routed_elem_comp_proc (const void* generic_bgutil_elem_a, 
	const void* generic_bgutil_elem_b)
	{
	OmsT_Bgutil_Routed_Elem* bgutil_elem_a = OPC_NIL;
	OmsT_Bgutil_Routed_Elem* bgutil_elem_b = OPC_NIL;
	
	/** Comparison proc for op_prg_list_insert_sorted(). **/
	FIN (oms_bgutil_routed_elem_comp_proc (bgutil_elem_a, bgutil_elem_b))
	
	bgutil_elem_a = (OmsT_Bgutil_Routed_Elem*) generic_bgutil_elem_a;
 	bgutil_elem_b = (OmsT_Bgutil_Routed_Elem*) generic_bgutil_elem_b;
	
	if (bgutil_elem_a->expiration_time < bgutil_elem_b->expiration_time)
		{
		FRET (1);
		}
	else if (bgutil_elem_a->expiration_time > bgutil_elem_b->expiration_time)
		{
		FRET (-1);
		}			
	else
		{
		FRET (0);
		}
	}

static int
oms_bgutil_routed_hash_search (const void * e, const void * match)
	{
	int						src_objid;
	OmsT_Bgutil_Src_Elem	* src_elem_ptr;
	int						rc = 0;
	
	/** Utilization hash search method **/
	FIN (oms_bgutil_routed_hash_search (e, match));
	
	src_objid = *((int *) match);
	src_elem_ptr = (OmsT_Bgutil_Src_Elem *) e;
	
	if (src_elem_ptr->src_objid < src_objid)
		rc = 1;
	else if (src_elem_ptr->src_objid > src_objid)
		rc = -1;

	FRET (rc);
	}

static int
oms_bgutil_routed_hash_order (const void * e0, const void * e1)
	{
	OmsT_Bgutil_Src_Elem	* src_elem0_ptr = (OmsT_Bgutil_Src_Elem *) e0;
	OmsT_Bgutil_Src_Elem	* src_elem1_ptr = (OmsT_Bgutil_Src_Elem *) e1;
	int						rc = 0;
	
	/** Utilization hash ordering method **/
	FIN (oms_bgutil_routed_hash_order (e0, e1));

	if (src_elem0_ptr->src_objid < src_elem1_ptr->src_objid)
		{
		rc = 1;
		}
	else if (src_elem0_ptr->src_objid > src_elem1_ptr->src_objid)
		{
		rc = -1;
		}
			
	FRET (rc);
	}

static void 
oms_bgutil_reassign_table_values (OmsT_Bgutil_Routed_Table* table, double capacity)
	{
    int 	ith_src, ith_dest; 
	/* dimensions of source and destination lists */
    int 	num_src, num_dest; 
	/* if capacity is in bps, total_co_rate is the total sent rate in pps, and vice versa */
    double	total_co_rate; 
	/* used to accumulate the weighted sum needed for table->weighted_pk_size_std_dev */	
    double	pk_std_sum; 
    double 	pk_size;
    char    msg[250];

    OmsT_Bgutil_Src_Elem* 		src_ptr = OPC_NIL;    
    OmsT_Bgutil_Routed_Elem* 	routed_elem_ptr = OPC_NIL; 
    
	/** This procedure re-assigns the bps and pps rates inside all conversation pairs to correspond **/
    /** to the wanted_rate value. It is called by oms_bgutil_routed_table_update() to ensure that   **/
    /** going from over-utilization to under-utilization, the flow rates of the remaining flows are **/
	/** scaled up appropriately.                  													**/
	FIN (oms_bgutil_reassign_table_values (OmsT_Bgutil_Routed_Table* table, double capacity));
	
    total_co_rate 	= 0.0;
    pk_std_sum		= 0.0;
    num_src 		= op_prg_list_size(&table->hash);
	
    /* sweep through all sources in the conversation table */
	for (ith_src = 0; ith_src < num_src; ith_src++)
		{
        src_ptr = (OmsT_Bgutil_Src_Elem*) op_prg_list_access (&table->hash, ith_src);
		
        num_dest = op_prg_list_size(&src_ptr->list);
		
		/* for each source, sweep through all destinations */
        for (ith_dest = 0; ith_dest < num_dest; ith_dest++)
			{
            routed_elem_ptr = (OmsT_Bgutil_Routed_Elem*) op_prg_list_access(&src_ptr->list, ith_dest);
			
            if (op_prg_odb_ltrace_active("scaling_bgutil") == OPC_TRUE)
				{
                if (table->table_in_bps)
					{
					sprintf(msg, "src(%d)/flowid(%3.0f) bps traffic pair change: %f to %f", 
						src_ptr->src_objid, routed_elem_ptr->flow_id,  
						routed_elem_ptr->bits_per_sec,	routed_elem_ptr->wanted_rate);
					} 
				else 
					{
					sprintf(msg, "src(%d)/flowid(%3.0f) pps traffic pair change: %f to %f", 
						src_ptr->src_objid, routed_elem_ptr->flow_id,
						routed_elem_ptr->packets_per_sec, routed_elem_ptr->wanted_rate);
					}
				
				op_prg_odb_print_major (msg, OPC_NIL);
				}
			
			/* record pk_size for the current src-dest. conversation pair */
            pk_size = routed_elem_ptr->bits_per_sec/routed_elem_ptr->packets_per_sec;
			
            if (table->table_in_bps)
				{
				/* re-assign the wanted_rate in bps */
				routed_elem_ptr->bits_per_sec 		= routed_elem_ptr->wanted_rate;
				routed_elem_ptr->utilization 		= routed_elem_ptr->bits_per_sec/capacity;
				
				/* use pk_size to get the pps rate corresponding to the re-assigned bps rate */
				routed_elem_ptr->packets_per_sec	 = routed_elem_ptr->bits_per_sec / pk_size;
				
		    	/* if wanted_rate is in bps, total_co_rate accumulates */
				/* the total rate in pps across the whole bgutil table */
				total_co_rate += routed_elem_ptr->packets_per_sec;				
				
				pk_std_sum += routed_elem_ptr->pk_size_std_dev * routed_elem_ptr->packets_per_sec; 
				} 
			else 
				{
				/* re-assign the wanted_rate in pps */
				routed_elem_ptr->packets_per_sec	 = routed_elem_ptr->wanted_rate;
				routed_elem_ptr->utilization		 = routed_elem_ptr->packets_per_sec/capacity;
				
				/* use pk_size to get the bps rate corresponding to the re-assigned pps rate */
				routed_elem_ptr->bits_per_sec		 = routed_elem_ptr->packets_per_sec* pk_size; 
				
				/* if wanted_rate is in pps, total_co_rate accumulates */
				/* the total rate in bps across the whole bgutil table */
				total_co_rate += routed_elem_ptr->bits_per_sec;
				
 				pk_std_sum += routed_elem_ptr->pk_size_std_dev * routed_elem_ptr->packets_per_sec; 
				}
			}
		}
    
	if (table->table_in_bps)
		{
		table->total_bits_per_sec = table->total_wanted_rate; 
		table->total_packets_per_sec = total_co_rate;
		} 
	else 
		{
		table->total_packets_per_sec = table->total_wanted_rate;
		table->total_bits_per_sec = total_co_rate;
		}
	
	table->weighted_pk_size_std_dev = pk_std_sum/ table->total_packets_per_sec;
	table->total_utilization 		= table->total_wanted_rate/capacity; 
	table->avg_bits_per_packet 		= table->total_bits_per_sec/table->total_packets_per_sec;
	
	FOUT;
	}


static int
oms_bgutil_num_flows_get (OmsT_Bgutil_Routed_Table* table)
	{
    int 	ith_src; 
    int 	num_src; 
    int     num_flows = 0; 
	
    OmsT_Bgutil_Src_Elem* 		src_ptr = OPC_NIL;    
    
    /** Obtains the number of flows in the routed table. */
	FIN (oms_bgutil_num_flows_get (OmsT_Bgutil_Routed_Table* table));
	
	/* Obtain the number of source nodes. */
    num_src = op_prg_list_size(&table->hash);
	
    /* Sweep through all sources in the conversation table */
	for (ith_src = 0; ith_src < num_src; ith_src++)
		{
        src_ptr = (OmsT_Bgutil_Src_Elem*) op_prg_list_access (&table->hash, ith_src);

		/* Add the flows originating at this source. */
        num_flows += op_prg_list_size (&src_ptr->list);
		}
	
	FRET (num_flows);
	}


static void
oms_bgutil_congestion_area_report_process (void* traf_config_info_ptr, int PRG_ARG_UNUSED (code))
	{
	double                           bucket_duration;
	double                           sim_duration;
    double                           utilization;
	double                           time;

	int                              num_flows;
	int                              num_buckets;
	int                              num_entries;
	int                              line_index;
	int                              bucket_index;
	int                              low_bucket_idx = 0;
	int                              hi_bucket_idx = 0;
	int                              i, num_chars;
	
    char *                           current_line; 
	char *                           tmp_str;

	char                             status_char; 
	char                             port_name [OMSC_HNAME_MAX_LEN];
	char                             node_name [OMSC_HNAME_MAX_LEN];

    OsmT_Bgutil_Congestion_Type	     current_congestion_type = OsmC_Bgutil_No_Violation;
	OsmT_Bgutil_Congestion_Type	     bucket_congestion_type  = OsmC_Bgutil_No_Violation;
	
	OmsT_Ext_File_Handle	         file_hndl;
	PrgT_String_Hash_Table *         node_table_ptr;           

	List *                           line_decmp_lptr = OPC_NIL;
    List *                           entries_lptr = OPC_NIL;  	
	List *                           bucket_report_lptr = OPC_NIL;
	OmsT_Bgutil_Traf_Config_Info*    config_info_ptr; 
   
	OmsT_Bgutil_Node_Info *          node_info_ptr;            

    
	/* Function to process the congestion area report at the end of sim */
	FIN (oms_bgutil_congestion_area_report_process (void* info_ptr, int code));

    config_info_ptr = (OmsT_Bgutil_Traf_Config_Info*) traf_config_info_ptr; 
	
    file_hndl = config_info_ptr->congestion_area_file_hndl;

	/* Sanity check */
	if (file_hndl == OPC_NIL)
		FOUT;
	
    /* Read the entries from the detailed gdf file. */
    entries_lptr = prg_gdf_read (file_hndl->file_name);
    num_entries = op_prg_list_size (entries_lptr);	


    /* Close the gdf file. */
    Oms_Ext_File_Close (file_hndl);
	
    if (num_entries < 5)	
		{
		/* File contains no data, but headers only. */
        /* Free the allocated memory and exit.      */

        op_prg_list_free (entries_lptr);	
		op_prg_mem_free (entries_lptr);

		FOUT;
		}

	/* Get the user defined report bucket size. */
	bucket_duration = config_info_ptr->congestion_area_def_ptr->report_time_bucket;

	/* Sanity check */
    if (bucket_duration <= 0.0)
		bucket_duration = 300.0;
	
   	/* Obtain the simulation duration. */
    sim_duration = Oms_Sim_Attr_Duration_Get ();

    /* Calculate the number of buckets. */
    num_buckets =  ceil (sim_duration / bucket_duration);

    /* Allocate memory for bucket report lists. */
    bucket_report_lptr = (List *) op_prg_mem_alloc (num_buckets * sizeof (List));

    /* Initialize all the lists. */
	for (bucket_index = 0; bucket_index < num_buckets; bucket_index++)
		 {
		 op_prg_list_init (&(bucket_report_lptr [bucket_index]));
		 }
	   
    /* Create a hash table for storing node infromation. */
	node_table_ptr = prg_string_hash_table_create (50, 2 * OMSC_HNAME_MAX_LEN);
   
	/* Remove the first four header lines from the file.  */
	for (line_index = 0; line_index < 4; line_index++)
		 {
         current_line = (char *) op_prg_list_remove (entries_lptr, OPC_LISTPOS_HEAD);
		 op_prg_mem_free (current_line);
		 }


	while (op_prg_list_size (entries_lptr) > 0)
		{
		/* Get the next data line from the file. */
	    current_line = (char *) op_prg_list_remove (entries_lptr, OPC_LISTPOS_HEAD);

		/* Decompose the line entries. */
		line_decmp_lptr  = prg_str_decomp (current_line, ",");	

        /* Six entries are expected in a valid line. */
		if (prg_list_size (line_decmp_lptr) != 6 )
			{
			/* Free the allocated memory. */
			op_prg_list_free (line_decmp_lptr);
			op_prg_mem_free (line_decmp_lptr);
			op_prg_mem_free (current_line);

			continue;
			}
		
      	/* Obtain the time. */
		tmp_str = (char *) prg_list_remove (line_decmp_lptr, OPC_LISTPOS_HEAD);
        time = atof (tmp_str);
		op_prg_mem_free (tmp_str);
		
   		/* Obtain the port name */
		tmp_str = (char *) prg_list_remove (line_decmp_lptr, OPC_LISTPOS_HEAD);
        strcpy (port_name, tmp_str);
		op_prg_mem_free (tmp_str);
		
   		/* Obtain the status. */
		tmp_str = (char *) prg_list_remove (line_decmp_lptr, OPC_LISTPOS_HEAD);
        status_char = tmp_str [0];
		op_prg_mem_free (tmp_str);
	
      	/* Obtain the utilization. */
		tmp_str = (char *) prg_list_remove (line_decmp_lptr, OPC_LISTPOS_HEAD);
        utilization = atof (tmp_str);
		op_prg_mem_free (tmp_str);
 
      	/* Obtain the number of flows. */
		tmp_str = (char *) prg_list_remove (line_decmp_lptr, OPC_LISTPOS_HEAD);
        num_flows = atoi (tmp_str);
		op_prg_mem_free (tmp_str);

		/* Obtain the congestion area type. */
		tmp_str = (char *) prg_list_remove (line_decmp_lptr, OPC_LISTPOS_HEAD);
		current_congestion_type = (OsmT_Bgutil_Congestion_Type) atoi (tmp_str);
		op_prg_mem_free (tmp_str);

		
		if (time > ((low_bucket_idx + 1) * bucket_duration))
			{
            /* We crossed a new bucket boundary. Populate reports for the covered buckets. */
            oms_bgutil_bucket_process (node_table_ptr, bucket_report_lptr, time, 
				bucket_duration, &low_bucket_idx, &hi_bucket_idx);
			}

	
        /* Obtain the the node name by stripping off the port name. */ 
	    num_chars = strlen (port_name);

		for (i = num_chars; i > 0; i--)
		 {
		 if (port_name [i] == '.') 
			 {
             port_name [i] = '\0';
			 break;
			 }
		 }
		strcpy (node_name, port_name);

	   /** Update the hash table. **/
		
       node_info_ptr = (OmsT_Bgutil_Node_Info *) 
			prg_string_hash_table_item_get (node_table_ptr, node_name); 

       if (node_info_ptr == OPC_NIL)
	      {
          /* The node does not have an entry in the table. */
		  /* Create and insert a new entry.                */

		  /* Allocate memory for the node info */
          node_info_ptr = (OmsT_Bgutil_Node_Info *) 
			  op_prg_mem_alloc (sizeof (OmsT_Bgutil_Node_Info));

		  /* Initialize the members. */
		  node_info_ptr->current_status = 0;
		  node_info_ptr->peak_utilization = 0.0;
          node_info_ptr->bucket_status  = OPC_FALSE;
          op_prg_list_init (&node_info_ptr->node_report_list);

          node_info_ptr->current_metrics.utilization = 0.0;
	      node_info_ptr->current_metrics.num_flows   = 0;
          		  
		  node_info_ptr->bucket_metrics.utilization = 0.0;
	      node_info_ptr->bucket_metrics.num_flows   = 0;

          node_info_ptr->bucket_metrics.congestion_type  = OsmC_Bgutil_No_Violation;
          node_info_ptr->current_metrics.congestion_type = OsmC_Bgutil_No_Violation;

		  
		  /* Allocate memory for the node name . */
  		  node_info_ptr->node_name = (char *)
			 op_prg_mem_alloc (sizeof (char) * (strlen (node_name) + 1));
					 
		 /* Populate the entry values. */
		 strcpy (node_info_ptr->node_name, node_name);
		  
          prg_string_hash_table_item_insert (node_table_ptr, node_name, (void *) node_info_ptr, OPC_NIL); 
		  }

	    /* Update current metrics. */
        node_info_ptr->current_metrics.utilization     = utilization;
        node_info_ptr->current_metrics.num_flows       = num_flows;
		node_info_ptr->current_metrics.congestion_type = current_congestion_type;

	    
		/* Update peak bucket metrics. */
		if (utilization > node_info_ptr->bucket_metrics.utilization)
			node_info_ptr->bucket_metrics.utilization = utilization;

		if (num_flows > node_info_ptr->bucket_metrics.num_flows)
			node_info_ptr->bucket_metrics.num_flows = num_flows;

		/* Cache the bucket_congestion_type. */
		bucket_congestion_type = node_info_ptr->bucket_metrics.congestion_type;   
		
		/* Update the bucket congestion type. */
        if ((bucket_congestion_type  != current_congestion_type) &&
			(bucket_congestion_type  != OsmC_Bgutil_Multiple_Violations) &&
			(current_congestion_type != OsmC_Bgutil_No_Violation))
			{
			if (bucket_congestion_type == OsmC_Bgutil_No_Violation)
	            node_info_ptr->bucket_metrics.congestion_type = current_congestion_type;   
			else	
		    	node_info_ptr->bucket_metrics.congestion_type =	OsmC_Bgutil_Multiple_Violations;
			}
		
		/* Update status. */
        if (status_char == '+')
			{
            node_info_ptr->current_status ++;
			node_info_ptr->bucket_status = OPC_TRUE;
			}	
		else if (status_char == '-')
			{
			node_info_ptr->current_status --;
			}
	   }
    
   
	/* Process the report bucket after the last entry. */
	oms_bgutil_bucket_process (node_table_ptr, bucket_report_lptr, time + bucket_duration, 
		bucket_duration, &low_bucket_idx, &hi_bucket_idx);

    /* Update report buckets until the end of simulation. */
	if (hi_bucket_idx < num_buckets)
		{
		hi_bucket_idx = num_buckets - 1;
        
	    oms_bgutil_bucket_process (node_table_ptr, bucket_report_lptr, sim_duration, 
		bucket_duration, &low_bucket_idx, &hi_bucket_idx);
		}
	
    /* Create a node and bucket "ot" reports. */
    oms_bgutil_congestion_area_reports_write (node_table_ptr, bucket_report_lptr, 
	bucket_duration, sim_duration, num_buckets);
	
   	/* Free the memory used by the bucket report list. */
	op_prg_mem_free (bucket_report_lptr);
	
    /* Destroy the hash table .*/
	prg_string_hash_table_free (node_table_ptr);
	
	FOUT;
    }


static void
oms_bgutil_bucket_process (PrgT_String_Hash_Table * node_table_ptr, List * bucket_report_lptr,
	double time, double bucket_duration, int * low_idx_ptr, int * hi_idx_ptr)
	{
    int       low_bucket_idx;
	int       hi_bucket_idx;
	int       num_values;
    int       i,j;
	
	char *    tmp_node_name; 

	List *    values_lptr = OPC_NIL;

    OmsT_Bgutil_Node_Info *             tmp_node_info_ptr   = OPC_NIL; 
    OmsT_Bgutil_Report_Entry   *        report_entry   = OPC_NIL;

	
	/* This function is called from oms_bgutil_congestion_area_report_process(). */
	/* It processes the bucket information for the bucketized Time and Node      */
	/* reports that are later dumped into OT files.                              */

	FIN (oms_bgutil_bucket_process (node_table_ptr, bucket_report_lptr,...));

    /* Cache the bucket indices. */
    low_bucket_idx = *low_idx_ptr;
    hi_bucket_idx  = *hi_idx_ptr;
	
	/* Update the high bucket index in case we crossed multiple buckets. */
   	while (((hi_bucket_idx + 2) * bucket_duration) < time)
			{
			hi_bucket_idx++;
			}

   	/* Obtain the list containing all the values in the table. */
	values_lptr = prg_string_hash_table_values_get (node_table_ptr);

    num_values = op_prg_list_size (values_lptr);
	
	/* Loop through all node the entries in the hash table and    */
    /* check which of them need to be included in the reports.    */	
	
   	for (i = 0; i < num_values; i++)
		 {
		 tmp_node_info_ptr = (OmsT_Bgutil_Node_Info *) op_prg_list_access (values_lptr, i); 

		 tmp_node_name = tmp_node_info_ptr->node_name;
		 
		 if (tmp_node_info_ptr->bucket_status == OPC_TRUE)
			 {
			 /* This node is a congestion area. Include it in the reports. */

			 for (j = low_bucket_idx; j <= hi_bucket_idx; j++)
				 {
				 /** Update the node report. **/
				 
				 /* Allocate memory for the node report entry. */
				 report_entry = (OmsT_Bgutil_Report_Entry *)
					 op_prg_mem_alloc (sizeof (OmsT_Bgutil_Report_Entry));

				 
				 /* Populate the entry values. */
				 report_entry->node_name    = OPC_NIL;
				 report_entry->bucket_index = j;
				 report_entry->num_flows   = tmp_node_info_ptr->bucket_metrics.num_flows;
				 report_entry->utilization = tmp_node_info_ptr->bucket_metrics.utilization;
				 report_entry->congestion_type = tmp_node_info_ptr->bucket_metrics.congestion_type;
    
				 /* Insert the entry to the node report list. */
				 op_prg_list_insert (&tmp_node_info_ptr->node_report_list,
					 (void *) report_entry, OPC_LISTPOS_TAIL);
				 
				 /** Update the bucket report. **/
				 
				 /* Allocate memory for the bucket report entry. */
				 report_entry = (OmsT_Bgutil_Report_Entry *)
					 op_prg_mem_alloc (sizeof (OmsT_Bgutil_Report_Entry));
				 

				 /* Allocate memory for the node name . */
				 report_entry->node_name = (char *)
					 op_prg_mem_alloc (sizeof (char) * (strlen (tmp_node_name) + 1));
				 
				 /* Populate the entry values. */
				 strcpy (report_entry->node_name, tmp_node_name);
				 report_entry->num_flows   = tmp_node_info_ptr->bucket_metrics.num_flows;
				 report_entry->utilization = tmp_node_info_ptr->bucket_metrics.utilization;
				 report_entry->bucket_index = 0;
				 report_entry->congestion_type = tmp_node_info_ptr->bucket_metrics.congestion_type;

				 /* Update the node peak utilization. */
				 if (tmp_node_info_ptr->peak_utilization < report_entry->utilization)
					tmp_node_info_ptr->peak_utilization = report_entry->utilization;	 
				 
				 /* Insert the entry to the bucket report list. */
				 op_prg_list_insert_sorted (&(bucket_report_lptr [j]),
					 (void *) report_entry, oms_bgutil_report_list_compare_proc);

                 /* Update the bucket information for the remaining buckets. */
				 if (j == low_bucket_idx)
					 {
					 if (tmp_node_info_ptr->current_status > 0)
						 {
						 /* The node remains a congested area. */
						 tmp_node_info_ptr->bucket_status = OPC_TRUE;
						 tmp_node_info_ptr->bucket_metrics.utilization = tmp_node_info_ptr->current_metrics.utilization;
						 tmp_node_info_ptr->bucket_metrics.num_flows   = tmp_node_info_ptr->current_metrics.num_flows;
						 tmp_node_info_ptr->bucket_metrics.congestion_type = tmp_node_info_ptr->current_metrics.congestion_type;
						 }
					 else
						 {
                         /* The node ceases to be a congested area in this bucket. */
						 tmp_node_info_ptr->bucket_status = OPC_FALSE;
						 tmp_node_info_ptr->bucket_metrics.utilization = 0.0;
						 tmp_node_info_ptr->bucket_metrics.num_flows   = 0;
						 tmp_node_info_ptr->bucket_metrics.congestion_type   = OsmC_Bgutil_No_Violation;

						 /* No need to report remaining buckets. */
						 break;
						 }
					 }
				 }
			 }
		 }
		
	/* Free the memory used by the list. */
	op_prg_mem_free (values_lptr);
			
	/* Update bucket indices. */
    *hi_idx_ptr  = hi_bucket_idx + 1;
    *low_idx_ptr =  *hi_idx_ptr;
			
	FOUT;
	}


static void
oms_bgutil_congestion_area_reports_write (PrgT_String_Hash_Table * node_table_ptr, 
	List * bucket_report_lptr, double bucket_duration, double sim_duration, int num_buckets)
	{
	int       bucket_index;
	int       num_values, num_entries;
    int       i,j;

	double    start_time, end_time;
	
	char      value_str   [OMSC_HNAME_MAX_LEN];
    char      short_name  [OMSC_HNAME_MAX_LEN];
	char *    tmp_node_name; 

	List *    values_lptr = OPC_NIL;

	List      sorting_list;

    OmsT_Bgutil_Node_Info     *        tmp_node_info_ptr        = OPC_NIL; 
    OmsT_Bgutil_Report_Entry  *        report_entry             = OPC_NIL;

    OmaT_Ot_Writer            *        ot_writer_ptr 	    	= OPC_NIL;
	OmaT_Ot_Table       	  *        ot_node_table			= OPC_NIL;
    OmaT_Ot_Table       	  *        ot_time_table			= OPC_NIL;
	OmaT_Ot_Template          *        ot_node_table_template	= OPC_NIL;
	OmaT_Ot_Template          *        ot_time_table_template	= OPC_NIL;
    OmaT_Ot_Hot_Link          *		   node_name_hl_ptr = OPC_NIL;
   	
	const char*	node_table_columns_title_array [] 	= {"Node name", "Time interval [sec]", "Utilization [%]",
														"Number of flows", "Congestion Type"};
														
    const char*	time_table_columns_title_array [] 	= {"Time interval [sec]", "Node name", "Utilization [%]",
														"Number of flows", "Congestion Type"};

	/* This functions dumps the congestion areas info into OT files. */
	FIN (oms_bgutil_congestion_area_reports_write (node_table_ptr, bucket_report_lptr, ...));

	/* Get the OT file handle. */
    ot_writer_ptr = Oms_Ot_File_Get ();
	
	/* Create a template to be used for the time-based report. */
	ot_time_table_template = Oms_Ot_Template_Create_Options (time_table_columns_title_array, 5,
		OMAC_OT_TABLE_COLUMN_OPT_INHERIT_PREVIOUS_VALUE);

	/* Register the time-based report table. */
	ot_time_table = Oma_Ot_Writer_Table_Add (ot_writer_ptr, OmaC_Table_Type_Global, 
		"", "", "Congestion Areas.Time Report", ot_time_table_template);

	/* Loop through the time buckets. */
	for (bucket_index = 0; bucket_index < num_buckets; bucket_index++)
		 {
		 /* Get the number of congested areas reported in this time bucket. */
		 num_entries = op_prg_list_size (&(bucket_report_lptr [bucket_index]));

		 if (num_entries > 0)
			 {
             /* Calculate bucket start and end times. */
             start_time = bucket_index * bucket_duration;
         	 end_time = (bucket_index + 1) * bucket_duration;

	    	 if (end_time > sim_duration)
		 	     end_time = sim_duration;

			 /* Loop through the entries. */
             for (i = 0; i < num_entries; i++)
				 {
				 report_entry = (OmsT_Bgutil_Report_Entry *) 
					op_prg_list_remove (&(bucket_report_lptr [bucket_index]), OPC_LISTPOS_HEAD);
                 
				 /* Print out the bucket duration only once. */ 
				 if (i == 0)
				 	{ 
		        	/* Print out the bucket interval. */
			        sprintf (value_str, "%.1f - %.1f ", start_time, end_time);
	    			Oma_Ot_Table_Cell_Value_Set (ot_time_table, 
						time_table_columns_title_array [0], value_str);
					}
				else
					{
					 Oma_Ot_Table_Cell_Value_Set (ot_time_table, time_table_columns_title_array [0], "");
					}

				/* Remove the common subnet prefix from the node name. */
      	        oms_tan_common_subnet_name_remove (report_entry->node_name, short_name);

			    /* Print out the short node name. */
				Oma_Ot_Table_Cell_Value_Set (ot_time_table, time_table_columns_title_array [1],
				  short_name);

                /* Create and set hot-link to the node. */	
 			    node_name_hl_ptr = Oma_Ot_Hot_Link_Create ();					
				Oma_Ot_Hot_Link_Object_Set (node_name_hl_ptr, report_entry->node_name);
				Oma_Ot_Table_Cell_Hot_Link_Set (ot_time_table, time_table_columns_title_array [1], 
					node_name_hl_ptr);
				Oma_Ot_Hot_Link_Destroy (node_name_hl_ptr);

			    /* Print out the utilization. */
                sprintf (value_str, "%5.2f ", 100.0 * report_entry->utilization);
			    Oma_Ot_Table_Cell_Value_Set (ot_time_table, time_table_columns_title_array [2], value_str);
				  
                /* Print out the number of flows. */
                sprintf (value_str, "%d ", report_entry->num_flows);
			    Oma_Ot_Table_Cell_Value_Set (ot_time_table, time_table_columns_title_array [3], value_str);
				 
                /* Print out the congestion area type. */
				switch (report_entry->congestion_type)
					{
					case OsmC_Bgutil_Multiple_Violations:
						{
		                strcpy (value_str, "Multiple Violations");
						break;
						}
					case OsmC_Bgutil_Utilization_Violation:
						{
		                strcpy (value_str, "Utilization Violation");
						break;
						}
					case OsmC_Bgutil_Num_Flows_Violation:
						{
		                strcpy (value_str, "Number of Flows Violation");
						break;
						}
					default: 
						{
	                    strcpy (value_str, "No Violation");
						}
					}
			    Oma_Ot_Table_Cell_Value_Set (ot_time_table, time_table_columns_title_array [4], value_str);
				
                /* Write out the row to the bucket table.  */
			    Oma_Ot_Table_Row_Write (ot_time_table);

			    /* Free used memory. */
				op_prg_mem_free (report_entry->node_name);
        	    op_prg_mem_free (report_entry);
				}
			 }
		 }

    /* Create a template to be used for the node-based report. */
    ot_node_table_template = Oms_Ot_Template_Create_Options (node_table_columns_title_array, 5,
		OMAC_OT_TABLE_COLUMN_OPT_INHERIT_PREVIOUS_VALUE);

	/* Register the node-based report table. */
	ot_node_table = Oma_Ot_Writer_Table_Add (ot_writer_ptr, OmaC_Table_Type_Global,
		"", "", "Congestion Areas.Node Report", ot_node_table_template);
   	/* Obtain the list containing all nodes in the table. */
	values_lptr = prg_string_hash_table_values_get (node_table_ptr);

    num_values = op_prg_list_size (values_lptr);

    /* Initialize the sorting list. */
    op_prg_list_init (&sorting_list);

    /* Sort the nodes by peak utilization. */
	for (i = 0; i < num_values; i++)
		 {
		 /* Remove the element from the values list. */
         tmp_node_info_ptr = (OmsT_Bgutil_Node_Info *) op_prg_list_remove (values_lptr,
			 OPC_LISTPOS_HEAD);

		 /* Insert the element into the sorting list .*/
		 op_prg_list_insert_sorted (&sorting_list, (void *) tmp_node_info_ptr, 
			 oms_bgutil_node_info_list_compare_proc);
		 }

    /* Free the memory used by the list. */
	op_prg_mem_free (values_lptr);
 
	/* Dump the node-based info to an OT file. */
   	for (i = 0; i < num_values; i++)
		 {
		 tmp_node_info_ptr = (OmsT_Bgutil_Node_Info *) op_prg_list_remove (&sorting_list, OPC_LISTPOS_HEAD); 

         tmp_node_name = tmp_node_info_ptr->node_name;
		 
		 num_entries = op_prg_list_size (&tmp_node_info_ptr->node_report_list);


		 /* Report all the time buckets when this node was a congested area. */
         for (j = 0; j < num_entries; j++)
			 {
			 report_entry = (OmsT_Bgutil_Report_Entry *) 
				 op_prg_list_remove (&tmp_node_info_ptr->node_report_list, OPC_LISTPOS_HEAD);
               
			 /* Print out the node name only once. */
			 if (j == 0)
				 {
		 	 	 /* Remove the common subnet prefix from the node name. */
      	         oms_tan_common_subnet_name_remove (tmp_node_name, short_name);

                 /* Print out the short node name. */
				 Oma_Ot_Table_Cell_Value_Set (ot_node_table, node_table_columns_title_array [0],
					 short_name);

				 /* Create and set hot-link to the node. */	
				 node_name_hl_ptr = Oma_Ot_Hot_Link_Create ();					
				 Oma_Ot_Hot_Link_Object_Set (node_name_hl_ptr, tmp_node_name);
				 Oma_Ot_Table_Cell_Hot_Link_Set (ot_node_table, node_table_columns_title_array [0], 
					 node_name_hl_ptr);
				 Oma_Ot_Hot_Link_Destroy (node_name_hl_ptr);
				 }
			 else
               	Oma_Ot_Table_Cell_Value_Set (ot_node_table, node_table_columns_title_array [0], "");
				 
             /* Calculate bucket start and end times. */
             start_time = report_entry->bucket_index * bucket_duration;
             end_time = (report_entry->bucket_index + 1) * bucket_duration;

	 	     if (end_time > sim_duration)
				 end_time = sim_duration;
				
				  
	         /* Print out the bucket interval. */
             sprintf (value_str, "%.1f - %.1f ", start_time, end_time);
	         Oma_Ot_Table_Cell_Value_Set (ot_node_table, node_table_columns_title_array [1], value_str);

             /* Print out the utilization. */
             sprintf (value_str, "%5.2f ", 100.0 * report_entry->utilization);
			 Oma_Ot_Table_Cell_Value_Set (ot_node_table, node_table_columns_title_array [2], value_str);
 
             /* Print out the number of flows. */
             sprintf (value_str, "%d ", report_entry->num_flows);
			 Oma_Ot_Table_Cell_Value_Set (ot_node_table, node_table_columns_title_array [3], value_str);

			 /* Print out the congestion area type. */
			 switch (report_entry->congestion_type)
				{
				case OsmC_Bgutil_Multiple_Violations:
					{
					strcpy (value_str, "Multiple Violations");
					break;
					}
				case OsmC_Bgutil_Utilization_Violation:
					{
					strcpy (value_str, "Utilization Violation");
					break;
					}
				case OsmC_Bgutil_Num_Flows_Violation:
					{
					strcpy (value_str, "Number of Flows Violation");
					break;
					}
				default: 
					{
	                strcpy (value_str, "No Violation");
					}
				}
			    Oma_Ot_Table_Cell_Value_Set (ot_node_table, node_table_columns_title_array [4], value_str);
				
			 /* Write out the row to the node table.  */
			 Oma_Ot_Table_Row_Write (ot_node_table);
 
		
			 /* Free used memory. */
        	 op_prg_mem_free (report_entry);
			 }
			 
       	
		 /* Free the node_name string. */  
		op_prg_mem_free (tmp_node_info_ptr->node_name); 
		 
		/* Free the memory of the hash table element. */  
		op_prg_mem_free (tmp_node_info_ptr); 
         }

 
    /* Close the OT file. */
	Oms_Ot_File_Close ();

	FOUT;
	}


static int
oms_bgutil_report_list_compare_proc (const void* elem_ptr_a, const void* elem_ptr_b)
	{
    OmsT_Bgutil_Report_Entry *  element_a;
	OmsT_Bgutil_Report_Entry *  element_b;
	
	/* This function is used to sort node entries in the time-based. */
	/* congestion areas report. Sorting is based on utilization in   */
	/* the current time bucket.                                      */   
	FIN (oms_bgutil_report_list_compare_proc (elem_ptr_a, elem_ptr_b));
	
	element_a = (OmsT_Bgutil_Report_Entry *) elem_ptr_a;
	element_b = (OmsT_Bgutil_Report_Entry *) elem_ptr_b;
		
    if (element_a->utilization > element_b->utilization)
		{
		FRET (1);
		}
    else if (element_a->utilization < element_b->utilization)
		{
        FRET (-1); 
	    }
	else
		{
		FRET (0);
		}
	}


static int
oms_bgutil_node_info_list_compare_proc (const void* elem_ptr_a, const void* elem_ptr_b)
	{
    OmsT_Bgutil_Node_Info *  element_a;
	OmsT_Bgutil_Node_Info *  element_b;
	
	/* This function is used to sort nodes in the node-based congestion  */
	/* areas report. Sorting is based on the peak utilization during the */
	/* whole simulation duration.                                        */ 	
	FIN (oms_bgutil_node_info_list_compare_proc (elem_ptr_a, elem_ptr_b));
	
	element_a = (OmsT_Bgutil_Node_Info *) elem_ptr_a;
	element_b = (OmsT_Bgutil_Node_Info *) elem_ptr_b;
		
    if (element_a->peak_utilization > element_b->peak_utilization)
		{
		FRET (1);
		}
    else if (element_a->peak_utilization < element_b->peak_utilization)
		{
        FRET (-1); 
	    }
	else
		{
		FRET (0);
		}
	}


static void 
oms_bgutil_scale_table_to_capacity (OmsT_Bgutil_Routed_Table* table, double capacity)
	{
	/* assume pk_size is a const of proportionality between bps and pps rates */	
	double 	pk_size; 
	int 	ith_src, ith_dest; 
    int 	num_src, num_dest; 
	char	msg[250];
	
	OmsT_Bgutil_Src_Elem* 		src_ptr = OPC_NIL; 
	OmsT_Bgutil_Routed_Elem* 	routed_elem_ptr = OPC_NIL; 
	
	/* if the scaling is done in bps, total_co_rate		*/
	/* will be the total rate in pps, and vice-versa 	*/	
	double total_co_rate; 
	
	/* used to accumulate the weighted sum needed	*/
	/* for table->weighted_pk_size_std_dev 			*/	
	double pk_std_sum; 
	
	/** This function scales down the flow rates of each conversation pair in the **/
	/** routed table in order to make the total rate across the whole table fit   **/
	/** the capacity. The scaling is done always in the units of the capacity     **/
	/** (either bps or pps). If scaling is done in pps (bps) for each conversation**/
	/** pair the bps (pps) value will be adjusted accordingly per conversation    **/
	/** pair. At the end of scaling, the capacity available will be partitioned   **/
	/** proportionally to each flow's wanted rate. 								  **/

	FIN (oms_bgutil_scale_table_to_capacity (OmsT_Bgutil_Routed_Table* table, double capacity));
	
	total_co_rate 	= 0.0; 
	pk_std_sum 		= 0.0; 
	num_src 		= op_prg_list_size(&table->hash);
	
	/* sweep through all sources in the conversation table */
    for (ith_src = 0; ith_src < num_src; ith_src++)
		{
		src_ptr = (OmsT_Bgutil_Src_Elem*) op_prg_list_access(&table->hash, ith_src);
		num_dest = op_prg_list_size(&src_ptr->list);
		
		/* for each source, sweep through all destinations */
		for (ith_dest = 0; ith_dest < num_dest; ith_dest++)
			{
			routed_elem_ptr = (OmsT_Bgutil_Routed_Elem*) op_prg_list_access(&src_ptr->list, ith_dest);

			if (op_prg_odb_ltrace_active("scaling_bgutil") == OPC_TRUE)
				{
				if (table->table_in_bps)
					{
					sprintf(msg, "src(%d)/flowid(%3.0f) bps traffic pair change: %f to %f", 
						src_ptr->src_objid, routed_elem_ptr->flow_id, 
						routed_elem_ptr->bits_per_sec,
						(routed_elem_ptr->wanted_rate/table->total_wanted_rate)* capacity);
					} 
				else 
					{
					sprintf(msg, "src(%d)/flowid(%3.0f) pps traffic pair change: %f to %f", 
						src_ptr->src_objid, routed_elem_ptr->flow_id,  
						routed_elem_ptr->packets_per_sec,
						(routed_elem_ptr->wanted_rate/table->total_wanted_rate)* capacity);
					}
				
				op_prg_odb_print_major (msg, OPC_NIL);
				}
			
			/* record pk_size for the current src-dest. conversation pair */
			pk_size = routed_elem_ptr->bits_per_sec/routed_elem_ptr->packets_per_sec;
			
			if (table->table_in_bps)
				{
				/* scaling done in units of capacity, bps */
				routed_elem_ptr->bits_per_sec = 
					(routed_elem_ptr->wanted_rate/table->total_wanted_rate)* capacity;
				
				routed_elem_ptr->utilization = routed_elem_ptr->bits_per_sec/capacity;
				
				/* use pk_size to scale packets_per_sec */
				routed_elem_ptr->packets_per_sec = routed_elem_ptr->bits_per_sec / pk_size;
				
				/* if wanted_rate is in bps, total_co_rate accumulates */
				/* the total rate in pps across the whole bgutil table */
		    	total_co_rate 	+= routed_elem_ptr->packets_per_sec;
				pk_std_sum 		+= routed_elem_ptr->pk_size_std_dev * routed_elem_ptr->packets_per_sec; 
				} 
			else
				{
				/* scaling done in units of capacity, pps */				
				routed_elem_ptr->packets_per_sec = 
					(routed_elem_ptr->wanted_rate/table->total_wanted_rate)* capacity;
				
				routed_elem_ptr->utilization = routed_elem_ptr->packets_per_sec/capacity; 
				
				/* use pk_size to scale packets_per_sec */
				routed_elem_ptr->bits_per_sec = routed_elem_ptr->packets_per_sec* pk_size; 
				
				/* if wanted_rate is in pps, total_co_rate accumulates */
				/* the total rate in bps across the whole bgutil table */
				total_co_rate 	+= routed_elem_ptr->bits_per_sec;
 				pk_std_sum 		+= routed_elem_ptr->pk_size_std_dev * routed_elem_ptr->packets_per_sec; 
				}
			}
		}
	
	if (table->table_in_bps)
		{
		table->total_bits_per_sec = capacity; 
		table->total_packets_per_sec = total_co_rate;
		} 
	else 
		{
		table->total_packets_per_sec = capacity;
		table->total_bits_per_sec = total_co_rate;
		}
	
	/* a bottleneck will be fully utilized */
	table->total_utilization 		= 1.0; 
	table->weighted_pk_size_std_dev = pk_std_sum/ table->total_packets_per_sec;	
	table->avg_bits_per_packet 		= table->total_bits_per_sec/table->total_packets_per_sec; 
	
	FOUT;
	}


static Boolean 
oms_bgutil_table_be_scaled (OmsT_Bgutil_Routed_Table* table)
	{
	Boolean ret_val = OPC_FALSE; 
	
	/* This function tells whether scaling will be done or not    */
	/* over the current table. It does this by looking at the     */
	/* sign of the table DS member total_wanted_rate of table.    */
	/* The value of total_wanted_rate will be used in scaling,    */
	/* but in case scaling is disabled, the value is irrelevant - */
	/* thus, it was recycled to be used as a flag - if negative,  */
	/* it indicates scaling is disabled. 						  */
	FIN(oms_bgutil_table_be_scaled(OmsT_Bgutil_Routed_Table* table));
	
	if (table->total_wanted_rate >= 0.0) 
		ret_val = OPC_TRUE; 
	
	FRET(ret_val);
	}

static void 
oms_bgutil_flush_routed_elem (OmsT_Bgutil_Routed_Table *table,
	OmsT_Bgutil_Routed_Elem *old_bgutil_elem_ptr,
	double cur_time, double hold_time)
	{
	double new_total_packets_per_sec; 
	
	/** This function is called to remove the conversation pair **/
	/** information that the newly arrived tracer will replace  **/
	/** with in the routed_table. 								**/	
	FIN (oms_bgutil_flush_routed_elem(table, new_bandwidth, new_packets_per_sec)); 
	
	/* Subtract off the utilization associated with this src/dest.*/
	table->total_utilization 	-= old_bgutil_elem_ptr->utilization; 
	table->total_bits_per_sec 	-= old_bgutil_elem_ptr->bits_per_sec;
	
	if (oms_bgutil_table_be_scaled(table))
		{
		table->total_wanted_rate -= old_bgutil_elem_ptr->wanted_rate;
		}

	/* Cache the new arrival rate	*/
	new_total_packets_per_sec =
		table->total_packets_per_sec - old_bgutil_elem_ptr->packets_per_sec;

	if (new_total_packets_per_sec <= 0.0)
		{
		table->weighted_pk_size_std_dev = 0.0;
		table->avg_bits_per_packet = 0.0;
		}
	else
		{
		/* Recalculate the weighted packet size standard deviation.*/
		/* Each standard devation is weighted by the number of 	   */
		/* packets/sec it  represents.							   */
		table->weighted_pk_size_std_dev = 
			(table->weighted_pk_size_std_dev * table->total_packets_per_sec - 
			 old_bgutil_elem_ptr->packets_per_sec * old_bgutil_elem_ptr->pk_size_std_dev) 
				/	new_total_packets_per_sec;
		
		table->avg_bits_per_packet =
			table->total_bits_per_sec / new_total_packets_per_sec;
		}
	
	/* Update the table with new arrival rate */
	table->total_packets_per_sec = new_total_packets_per_sec;
	
	if (old_bgutil_elem_ptr->expiration_time == table->expiration_time)
		{
		/* We just removed the element at the head of the list.	*/
		/* This elements's expiration time was our cached value */
		/* of expiration time. We need to update the cached  	*/
		/* value of expiration time. But we'll do later, unless */
		/* new expiration time is even earlier.					*/
		if (cur_time + hold_time <= old_bgutil_elem_ptr->expiration_time)
			table->expiration_time = cur_time + hold_time;
		else
			table->expiration_time = OPC_DBL_INFINITY;
		}
	
	FOUT; 
	}


static OmsT_Bgutil_Routed_Elem* 
oms_bgutil_setup_new_routed_elem (OmsT_Bgutil_Routed_Table *table,
	double new_bandwidth, double new_packets_per_sec, double new_utilization, 
	OmsT_Bgutil_Routed_Elem *old_bgutil_elem_ptr, 
	Objid src_objid, Objid vc_objid, double flow_id, double new_pk_size_std_dev,
	double cur_time, double hold_time, double generation_index,
	OmsT_Bgutil_Pdf pk_size_pdf, double pk_size_var, 
	OmsT_Bgutil_Pdf ia_time_pdf, double ia_time_var,
	OmsT_Bgutil_Src_Elem **src_elem_pptr)
	{
	OmsT_Bgutil_Routed_Elem* new_bgutil_elem_ptr;
	double old_total_packets_per_sec; 
	Boolean	scaling_trace_active = op_prg_odb_ltrace_active ("scaling_bgutil");
	char msg0[250];
	
	/** This function is called to setup a new routed    **/
	/** element, to load it with the latest tracer       **/
	/** information and to attach it to the routed table.**/
	FIN(oms_bgutil_setup_new_routed_elem (table, new_bandwidth, new_packets_per_sec, ...));
	
	if (old_bgutil_elem_ptr)
		{
		/* reuse already allocated src -> dest util element */
		new_bgutil_elem_ptr = old_bgutil_elem_ptr;
		}
	else
		{
		if (scaling_trace_active)
			{
			op_prg_odb_print_major ("src-dest entry not in table-create now", OPC_NIL);
			}
		
		new_bgutil_elem_ptr = oms_bgutil_routed_elem_create (vc_objid);
		}
	
	/* Update this elem.  This might be the newly allocated bgutil element 		*/
	/* or we can reuse the old bgutil element we removed from the list which	*/
	/* corresponds to this src/dest. 											*/	
	new_bgutil_elem_ptr->packets_per_sec 	= new_packets_per_sec; 
	new_bgutil_elem_ptr->bits_per_sec 	    = new_bandwidth;
	new_bgutil_elem_ptr->utilization		= new_utilization; 
	new_bgutil_elem_ptr->pk_size_std_dev 	= new_pk_size_std_dev;
	new_bgutil_elem_ptr->expiration_time 	= cur_time + hold_time;
	new_bgutil_elem_ptr->generation_index 	= generation_index;
	new_bgutil_elem_ptr->life_start_time 	= cur_time;
	new_bgutil_elem_ptr->flow_id			= flow_id; 

	if (scaling_trace_active)
			{
			sprintf (msg0, "New gen routed_elem added to table with flowid [%3.0f]",
				new_bgutil_elem_ptr->flow_id);			
			op_prg_odb_print_major (msg0, OPC_NIL);
			}

	/* Account for the new element in the global table statistics. */
	/* Note that all the conversation pairs in the table may have  */
	/* their flows changed if scaling is necessary to fit capacity.*/
	/* Therefore, the flow rates that we are accounting now for    */
	/* this new conversation pair are by no means final.           */
	old_total_packets_per_sec 		= table->total_packets_per_sec; 
	table->total_packets_per_sec   += new_bgutil_elem_ptr->packets_per_sec; 
	table->total_bits_per_sec 	   += new_bgutil_elem_ptr->bits_per_sec; 
	table->weighted_pk_size_std_dev = 
		(table->weighted_pk_size_std_dev * old_total_packets_per_sec +
			new_bgutil_elem_ptr->pk_size_std_dev * new_bgutil_elem_ptr->packets_per_sec)/
		table->total_packets_per_sec; 
	table->total_utilization 	   += new_bgutil_elem_ptr->utilization; 
	table->avg_bits_per_packet 		= table->total_bits_per_sec/
		table->total_packets_per_sec;
			
	/** Load appropriate distributions for packets_per_sec and 		**/
	/** packet sizes. Mean and variances are obtained from tracer	**/								
	oms_bgutil_distribution_update (&new_bgutil_elem_ptr->ia_time_dist_ptr, ia_time_pdf,
		1.0/(new_packets_per_sec), &new_bgutil_elem_ptr->last_seen_pkt_ia_time, ia_time_var);
		
	oms_bgutil_distribution_update (&new_bgutil_elem_ptr->pkt_size_dist_ptr, pk_size_pdf,
		new_bandwidth/new_packets_per_sec, &new_bgutil_elem_ptr->last_seen_pkt_size, pk_size_var);
	
	
	/* See if this element is a first that will expire */
	if ((table->expiration_time != OPC_DBL_INFINITY) &&
		(new_bgutil_elem_ptr->expiration_time < table->expiration_time))
		{
		table->expiration_time = new_bgutil_elem_ptr->expiration_time;
		}
	
	if (oms_bgutil_table_be_scaled(table))
		{
		/* only in case of scaling, record the latest     */
		/* bandwidth demand for the current tracer's flow */
		/* otherwise, the total_wanted_rate of teh table  */
		/* is used as a binary flag based on its sign     */

		if (table->table_in_bps)
			{
			new_bgutil_elem_ptr->wanted_rate = new_bandwidth; 
			table->total_wanted_rate 	+= new_bandwidth;
			} 
		else 
			{
			new_bgutil_elem_ptr->wanted_rate = new_packets_per_sec; 
			table->total_wanted_rate 	+= new_packets_per_sec;
			} 
		}
	
	/* Create source hash entry if necessary */
	if (!(*src_elem_pptr))
		{
		*src_elem_pptr = oms_bgutil_src_elem_create (src_objid);		
		
		/* Add source entry to the cache */
		op_prg_list_insert_sorted (&table->hash, *src_elem_pptr, 
			oms_bgutil_routed_hash_order);
		}

	
	/* Add the utilization elem to the time-sorted src -> dest conversations list. */
	op_prg_list_insert_sorted (&(*src_elem_pptr)->list, 
		new_bgutil_elem_ptr, oms_bgutil_routed_elem_comp_proc);
	
	FRET(new_bgutil_elem_ptr); 
	}

static void
oms_bgutil_routed_elem_discard (OmsT_Bgutil_Routed_Table* table,
	OmsT_Bgutil_Routed_Elem **old_bgutil_elem_pptr, 
	OmsT_Bgutil_Src_Elem **src_elem_pptr, int src_index)
	{
	/** This function is being called to de-allocate the **/
	/** routed element corresponding to a cancelled      **/
	/** conversation pair in the routed table.           **/
	/** A conversation pair is canceled on the arrival   **/
	/** of a tracer destined for it that carries zero    **/
	/** utilization. 									 **/
	FIN(oms_bgutil_routed_elem_discard (table, old_bgutil_elem_ptr, ...)); 
	
	if ((*old_bgutil_elem_pptr)->num_refs == 0)
		{
		if ((*old_bgutil_elem_pptr)->ia_time_dist_ptr != OPC_NIL)
			oms_dist_destroy ((*old_bgutil_elem_pptr)->ia_time_dist_ptr);	
		
		(*old_bgutil_elem_pptr)->ia_time_dist_ptr = OPC_NIL;
		
		if ((*old_bgutil_elem_pptr)->pkt_size_dist_ptr != OPC_NIL)
			oms_dist_destroy ((*old_bgutil_elem_pptr)->pkt_size_dist_ptr);
		
		(*old_bgutil_elem_pptr)->pkt_size_dist_ptr = OPC_NIL;			
		
		/* We will not re-use this elem pointer.*/
		op_prg_mem_free (*old_bgutil_elem_pptr);
		*old_bgutil_elem_pptr = OPC_NIL;
		
		}
	else
		{
		/* Negative gen_index indicates that this data	*/
		/* structure is not valid anymore. Once	all		*/
		/* references to this DS have been removed, its	*/
		/* memory can be freed.							*/
		(*old_bgutil_elem_pptr)->generation_index = -1.0;
		}
		
	/* Release src hash entry if there are no  */
	/* more conversations left from the source */
	if (src_elem_pptr != OPC_NIL)
		{
		if (!op_prg_list_size (&(*src_elem_pptr)->list))
			{
			oms_bgutil_src_elem_destroy (*src_elem_pptr);		
			op_prg_list_remove (&table->hash, src_index);
			}
		}
	
	FOUT; 
	}
	
static void
oms_bgutil_tracer_non_split_scale (OmsT_Bgutil_Routed_Table* table,
	double capacity, OmsT_Bgutil_Routed_Elem *bgutil_elem_ptr, 
	double* new_bandwidth, double* new_packets_per_sec, 
	double new_utilization)
	{	
	Boolean	scaling_trace_active = op_prg_odb_ltrace_active ("scaling_bgutil");	
	double old_total_utilization; 
	
	/** This function is called to apply the scaling logic      **/
	/** to a non-split tracer. Tracers may be split for load    **/
	/** balancing. Unlike the case of a split-tracer, a non-    **/
	/** split tracer's utilization is replacing the utilization **/
	/** of its corresponding conversation pair. Such a          **/
	/** replacement may trigger scaling. 					    **/	
	FIN (oms_bgutil_tracer_non_split_scale (table, capacity, bgutil_elem_ptr, ...));
	
	/* Cache the total old utilization across the whole table   */
	/* before the table is updated with the new tracer's info   */
	/* We will use the cached value to check if the table util-	*/
	/* -ization was under capacity before the new tracer came.  */
	/* If so, we can avoid looping through the conv. pairs      */
	/* in order to re-assign them their wanted rates. This      */
	/* checking is done inside oms_bgutil_tracer_non_split_scale*/		
	old_total_utilization = table->total_utilization; 
	
	if (scaling_trace_active)
		op_prg_odb_print_major ("tracer updated - scaling enabled", OPC_NIL);

	/* scaling in case of non-split tracer packet */
	if (table->total_wanted_rate > capacity)
		{ 
		/* There is not enough bandwidth to accomodate the demand of the new tracer */
		/* Scale all flows to capacity. 											*/
		
		/* the following 2 assignments needed to prepare */
		/* for call to scale_table_to_capacity()         */
		if (bgutil_elem_ptr)
			{
			bgutil_elem_ptr->bits_per_sec		= *new_bandwidth;
			bgutil_elem_ptr->packets_per_sec	= *new_packets_per_sec; 
			}
		
		oms_bgutil_scale_table_to_capacity (table, capacity); 		
		}	
	else	
		{
		/* There is enough bandwidth available to accomodate the demand of the new tracer.*/
		/* Note that all the flows need to be updated, since the current under-utilization*/
		/* may have been preceded by a state of over-utilization.						  */
		/* However, if the current state of under-utilization was preceded by a state of  */
		/* under-utilization, there is no need to update all flows - the current flow has */
		/* already been inserted in the table and accounted for in oms_bgutil_setup_new_routed_elem() */
		
		/* The following 2 assignments needed to prepare for call to reassign_table_values() */
		if (bgutil_elem_ptr)
			{
			bgutil_elem_ptr->bits_per_sec 		= *new_bandwidth;
			bgutil_elem_ptr->packets_per_sec 	= *new_packets_per_sec; 
			}
		
	    /* assign their wanted_rate to each flow      */
		/* keeping in mind that such assignment is    */
		/* unnecessary if the table was underutilized */
		/* even before the new tracer came.           */
		if (old_total_utilization >= 1.0)
			{
			oms_bgutil_reassign_table_values(table, capacity);
			}
		}
	
	/* update information in outgoing tracer packet                 */
	/* this update is necessary only in case of new_bandwidth       */
	/* and new_packets_per_sec were modified as a result of scaling */
	if (new_utilization <= 0.0)
		{
		*new_bandwidth = 0.0; 
		*new_packets_per_sec = 0.0;
		}
	else
		{
		*new_bandwidth = bgutil_elem_ptr->bits_per_sec;  
		*new_packets_per_sec = bgutil_elem_ptr->packets_per_sec;
		}
	FOUT; 
	}

static double
oms_bgutil_routed_table_update (double* new_bandwidth, double capacity, 
	double* new_packets_per_sec, double new_pk_size_std_dev,
	Objid src_objid, Objid vc_objid, double flow_id, double cur_time, 
	double hold_time, double generation_index,
	OmsT_Bgutil_Pdf pk_size_pdf, double pk_size_var, 
	OmsT_Bgutil_Pdf ia_time_pdf, double ia_time_var,
	OmsT_Bgutil_Routed_Table* table, double* total_packets_per_sec_ptr, 
	double* weighted_pk_size_std_dev_ptr, double* avg_bits_per_packet_ptr)
	{
	int			index = -1.0;
	Boolean 	new_bgutil_zero = OPC_FALSE;
	int			source_index = -1.0;
	char		msg[250]; 

	OmsT_Bgutil_Src_Elem		*src_elem_ptr = OPC_NIL;
	OmsT_Bgutil_Routed_Elem		*old_bgutil_elem_ptr = OPC_NIL;
	OmsT_Bgutil_Routed_Elem 	*bgutil_elem_ptr = OPC_NIL;

	/* fraction of the total capacity that new tracer packet wants to occupy  */
	double new_utilization = -1.0; 

	/* The packet size for background traffic is not modified when the traffic   */
	/* is scaled down. Thus, the packet size will be a proportionality constant  */
	/* between the bps and pps rates - if I scale one of these rates, I can scale*/
	/* the other correspondingly by multiplication/division with avg_packet_size */
	double avg_pk_size = -1.0;  

	Boolean	scaling_trace_active = op_prg_odb_ltrace_active ("scaling_bgutil");	

	/** This function is called when a bgutil tracer pk comes across a 	    **/
	/** network element (link/CPU/Queue..). We search to see if this 		**/
	/** conversation pair info is in the table. If so, we replace it with 	**/
	/** the new conversation pair info. Otherwise, we add a new element to 	**/
	/** the table.															**/

	/** Returns the utilization of the newly updated table as well as fills	**/
    /** in the total_packets_per_sec_ptr and weighted_pk_size_std_dev_ptr.	**/

	/** There are cases when we do not want to activate the scaling logic.  **/
	/** For instance, in a frame relay context, scaling is not called for.  **/
	/** Therefore, we implement a 'switch' in this function that can revert **/
	/** to the old non-scaling behavior. oms_bgutil_table_be_scaled() will  **/
	/** return TRUE if the scaling logic is to be enabled on the table. A   **/
	/** flag for scaling is kept among the table DS members. See oms_bgutil_**/
	/** table_be_scaled() for details. 										**/
	FIN (oms_bgutil_routed_table_update ()); 

	/* Initialize the utilization of this flow based on its units */	
	if (capacity > 0)
		{
		if (table->table_in_bps)
			new_utilization = *new_bandwidth/capacity;
		else 
			new_utilization = *new_packets_per_sec/capacity; 
		}
	else
		{
		new_utilization = 0.0; 
		}

	if (*new_bandwidth == 0.0 || *new_packets_per_sec == 0.0)
		{
		/* This will only serve to cancel old utilization for this 	*/
		/* conversation pair.  There is no need to add an empty 	*/
		/* element to the table.									*/
		new_bgutil_zero = OPC_TRUE;

		avg_pk_size = 0.0;
		}
	else
		{
		/* Average packet size of a flow should remain constant,	*/
		/* in spite of changes to pps or bps. This info is used to	*/
		/* translate bps-->pps or vice-versa if one of them changes	*/
		avg_pk_size = *new_bandwidth/(*new_packets_per_sec); 
		}


	if (scaling_trace_active)
		{
		sprintf(msg, "Updating src(%d) traffic\n", src_objid); 
		op_prg_odb_print_major (msg, OPC_NIL);
		sprintf(msg, "The capacity we scale to is %f\n", capacity); 
		op_prg_odb_print_major (msg, OPC_NIL);

		if (table->table_in_bps)
			{
			sprintf(msg, "Total used bps before scaling: %f\n", table->total_bits_per_sec);
			op_prg_odb_print_major (msg, OPC_NIL);
			sprintf(msg, "Tracer wants new bps: %f\n", *new_bandwidth); 
			op_prg_odb_print_major (msg, OPC_NIL);
			} 
		else 
			{
			sprintf(msg, "Total used pps before scaling: %f\n", table->total_packets_per_sec);
			op_prg_odb_print_major (msg, OPC_NIL);
			sprintf(msg, "Tracer wants new pps: %f\n", *new_packets_per_sec); 
			op_prg_odb_print_major (msg, OPC_NIL);
			}
		}
	
	/* Search for an element representing the old utilization information 	*/
	/* for this conversation pair. Actual utilization elements are stored 	*/
	/* in a nested sub-list grouped by source_objid for efficiency.			*/
	
	/* Find source's hash sublist */
	src_elem_ptr = (OmsT_Bgutil_Src_Elem *) 
		op_prg_list_elem_find (&table->hash, oms_bgutil_routed_hash_search,
		 (void *) &src_objid, &source_index, VOSC_NIL);

	if (src_elem_ptr)
		{
		int		table_size = op_prg_list_size (&src_elem_ptr->list);
		
		/* Find source -> dest entry */
		for (index = 0; index < table_size; index++)
			{
			bgutil_elem_ptr = (OmsT_Bgutil_Routed_Elem *)
				op_prg_list_access (&src_elem_ptr->list, index);

			if (bgutil_elem_ptr->flow_id == flow_id)
				{
				break;
				}
			}

		if (index < table_size)
			{
			/** ---- ROUTED ELEM FOUND IN THE TABLE  ----	**/
			/* If the generation index of the current element is less than	*/
			/* the new generation index, we need to remove the old 			*/
			/* utilization for this src/dest and replace it with the new 	*/
			/* utilization for this src/dest.								*/		
			
			
			/** ----- CONV. PAIR FOUND ------ **/			
			/** ---- TRACER NOT SPLIT (OR) BGUTIL ZERO --- **/
			/** Found the destination entry in the list and tracer is not split	**/
			/** or tracer (-split) carries zero utilization. It is also assumed **/
			/** that a non-zero utilization tracer will never have a 			**/
			/** split-tracer with zero utilization.								**/
				
			if (scaling_trace_active)
				{
				sprintf(msg, "src-dest entry already in table-replacing it/flowid[%.0f]\n", flow_id);
				op_prg_odb_print_major (msg, OPC_NIL);
				}

			/* First, remove the utilization elem from the list. */
			old_bgutil_elem_ptr = (OmsT_Bgutil_Routed_Elem *)
				op_prg_list_remove (&src_elem_ptr->list, index);
			
						
			/* Then remove all traces of the element from global table variables */
			oms_bgutil_flush_routed_elem (table, 
				old_bgutil_elem_ptr, cur_time, hold_time); 
			}
		}
	
	/** --- NEW UTILIZATION IS ZERO --- **/	
	if (new_bgutil_zero) 
		{
		if (old_bgutil_elem_ptr == OPC_NIL)
			{
			/** ---- CONV.PAIR DOES NOT EXIST IN THE TABLE ---- **/
			
			/* Values passed in by reference, used by the invoker	*/			
			*total_packets_per_sec_ptr 		= table->total_packets_per_sec;
			*weighted_pk_size_std_dev_ptr 	= table->weighted_pk_size_std_dev;
			*avg_bits_per_packet_ptr 		= table->avg_bits_per_packet;

			*new_packets_per_sec = 0.0; /* no new packets   */
			*new_bandwidth = 0.0; 	  /* no new bandwidth */
			
			FRET (table->total_utilization);
			}
		else
			{
			/** ---- CONV.PAIR EXISTS IN THE TABLE; DISCARD IT ---- **/
			oms_bgutil_routed_elem_discard (table, &old_bgutil_elem_ptr,
				&src_elem_ptr, source_index); 
		
			*new_packets_per_sec = 0.0; /* no new packets   */
			*new_bandwidth = 0.0; 	  /* no new bandwidth */
			}
		}
	else
		{
		/** --- CREATE NEW ROUTED ELEM IF CONV.PAIR NOT FOUND	--- **/
		/** --- AND IF NEW BGUTIL IS NON-ZERO.					--- **/
		
		/** --- IF CONV.PAIR IS FOUND, UPDATE OLD BGUTIL ELEM 	--- **/
		/** --- INFO WITH THE NEW INFO BROUGHT IN BY THE TRACER --- **/

		/* We will re-use the old elem pointer for the new			*/
		/* utilization information.									*/
		
		/* Create and setup new bgutil element */		
		bgutil_elem_ptr = oms_bgutil_setup_new_routed_elem (table, *new_bandwidth,
			*new_packets_per_sec, new_utilization, old_bgutil_elem_ptr, 
			src_objid, vc_objid, flow_id, new_pk_size_std_dev, cur_time, hold_time, 
			generation_index, pk_size_pdf, pk_size_var, ia_time_pdf, 
			ia_time_var, &src_elem_ptr);
		

		if(oms_bgutil_table_be_scaled (table))
			{
			oms_bgutil_tracer_non_split_scale (table, capacity, bgutil_elem_ptr,
				new_bandwidth, new_packets_per_sec, new_utilization); 
			}
		else
			{
			if (scaling_trace_active)
				op_prg_odb_print_major ("tracer updated - scaling-disabled", OPC_NIL);
			}
		}

	/* Update cached earliest table cell expiration time if necessary */
	if (!op_prg_list_size (&table->hash)||
			table->total_bits_per_sec <= 0.0  || 
			table->total_packets_per_sec <= 0.0)
		{
		table->expiration_time = OPC_DBL_INFINITY;
		
		/* If our list size is 0, force the values to be exactly 0.0.			*/
		/* We might have had a very small floating point error causing 			*/
		/* us to be negative. which we want to correct by setting both to 0.0.	*/									
		/* Or we might have had one set to 0.0 and not the other, in which 		*/
		/* case we will set them both to 0.0.  (You can't have 0 length 		*/
		/* packets in the real world).											*/
		table->total_utilization = 0.0;
		table->total_packets_per_sec = 0.0;
		table->total_bits_per_sec = 0.0;
		table->avg_bits_per_packet = 0.0;
		table->weighted_pk_size_std_dev = 0.0;
		}
	else if (table->expiration_time == OPC_DBL_INFINITY)
		{
		/* This is a flag from above that we need to find a newer expiration time */
		for (index = op_prg_list_size (&table->hash)-1; index >= 0; index--)
			{
			/* All source -> dest conversation sublists are time sorted */
			src_elem_ptr = (OmsT_Bgutil_Src_Elem *) 
				op_prg_list_access (&table->hash, index);
			
			bgutil_elem_ptr = (OmsT_Bgutil_Routed_Elem *) 
				op_prg_list_access (&src_elem_ptr->list, OPC_LISTPOS_HEAD);

			if (bgutil_elem_ptr->expiration_time < table->expiration_time)
				table->expiration_time = bgutil_elem_ptr->expiration_time;
			}
		}
	

	/* Values passed in by reference, used by the invoker	*/
	*total_packets_per_sec_ptr 		= table->total_packets_per_sec;
	*weighted_pk_size_std_dev_ptr 	= table->weighted_pk_size_std_dev;
	*avg_bits_per_packet_ptr 		= table->avg_bits_per_packet;	
	
	FRET (table->total_utilization);
	}


OMSC_EXPORT double
oms_bgutil_routed_table_purge_stale_core (double cur_time, double capacity, 
	OmsT_Bgutil_Routed_Table* table, double *total_packets_per_sec_ptr, 
	double* weighted_pk_size_std_dev_ptr, double * avg_bits_per_packet_ptr)
	{
	int							src_index, list_size;
	OmsT_Bgutil_Src_Elem * 		src_elem_ptr = OPC_NIL;
	OmsT_Bgutil_Routed_Elem*	bgutil_elem_ptr = OPC_NIL;
	char		msg[250]; 
	
	Boolean	scaling_trace_active = op_prg_odb_ltrace_active ("scaling_bgutil");	
	
	/** This proc should be called everytime a packet comes across this link **/
    /** to remove bgutil elems from the table that have expired.			 **/
	/** No bgutil_elem will have an expiration_time that is less then the 	 **/
	/** cached value at .													 **/
	/** This proc assumes the list in time sorted order.					 **/
	/** Returns the utilization of the newly purged table as well as fills 	 **/
	/** in the total_packets_per_sec_ptr.									 **/
	FIN (oms_bgutil_routed_table_purge_stale_core (cur_time, table, total_packets_per_sec_ptr));

	if (table->expiration_time > cur_time)
		{
		/* No utilization elements have expired. */
		/* Set the packets per sec return value. */
		
		/* Set the packets per sec and pk size standard deviation return value. */
		*total_packets_per_sec_ptr 		= table->total_packets_per_sec;
		*weighted_pk_size_std_dev_ptr 	= table->weighted_pk_size_std_dev;
		
		if (avg_bits_per_packet_ptr != OPC_NIL)
			*avg_bits_per_packet_ptr = table->avg_bits_per_packet;
		
		FRET (table->total_utilization)
		}

	table->expiration_time = OPC_DBL_INFINITY;

	/* Actual bgutil elements are now stored in a nested 	*/
	/* sub-lists grouped by source_id for efficiency.		*/													
	for (src_index = op_prg_list_size (&table->hash)-1; src_index >=0; src_index--)
		{
		src_elem_ptr = (OmsT_Bgutil_Src_Elem *) 
			op_prg_list_access (&table->hash, src_index);
		
		list_size 	 = op_prg_list_size (&src_elem_ptr->list); 

		while (list_size)
			{
			/* Get the head of the list. */
			bgutil_elem_ptr = (OmsT_Bgutil_Routed_Elem *) 
				op_prg_list_access (&src_elem_ptr->list, OPC_LISTPOS_HEAD);

			if (bgutil_elem_ptr->expiration_time <= cur_time) 
				{
				/* This utilization element has expired.  Remove its 	*/
				/* utilization from the total, remove it from the list, */
				/* and free its memory.									*/
				if (scaling_trace_active)
					{
					sprintf(msg, "PURGE src(%d) /flow_id(%3.0f) traffic pair\n", 
						src_elem_ptr->src_objid,  
						bgutil_elem_ptr->flow_id); 
					
					op_prg_odb_print_major (msg, OPC_NIL);
					}

				
				oms_bgutil_flush_routed_elem (table, bgutil_elem_ptr, 0, 
					OPC_DBL_INFINITY);
					
				op_prg_list_remove (&src_elem_ptr->list, OPC_LISTPOS_HEAD);
				oms_bgutil_routed_elem_discard (OPC_NIL, &bgutil_elem_ptr,
					OPC_NIL, 0); 
				list_size --;
				
				
				if (oms_bgutil_table_be_scaled(table))
					{
					if (table->total_wanted_rate > capacity)
						{
						/* There is not enough enough bandwidth available */
						/* All flows are scaled to within capacity		  */
						oms_bgutil_scale_table_to_capacity (table, capacity);
						
						if (op_prg_odb_ltrace_active ("scaling_bgutil"))
							{
							sprintf(msg,"purge_stale/table scaled to capacity/total pps: %f\n", 
								table->total_packets_per_sec); 
							op_prg_odb_print_major(msg, OPC_NIL); 
							}
						}
					else
						{
						/* There is enough bandwidth available to accomodate the demand		*/
						/* of the new tracer. Note that all the flows need to be updated,	*/
						/* since the current under-utilization may have been preceded by a	*/
						/* state of over-utilization. assign their wanted_bits_per_sec 		*/
						/* rate to each flow 												*/
						if (table->total_utilization >= 1.0)
							oms_bgutil_reassign_table_values(table, capacity);
						
						if (op_prg_odb_ltrace_active ("scaling_bgutil"))
							{
							sprintf(msg,"purge_stale/table values reassigned/total pps: %f\n", 
								table->total_packets_per_sec); 
							op_prg_odb_print_major(msg, OPC_NIL); 
							}
						}
					
					/* Table scaled upon element removal */
					}
				} 			
			else
				{
				/* We passed curr time, so the remaining util elements have not yet expired.	*/
				/* Cache the expiration time of the utilization elem which is now at the		*/
				/* head of the list and break out of this for loop.								*/
				if (table->expiration_time > bgutil_elem_ptr->expiration_time)
					table->expiration_time = bgutil_elem_ptr->expiration_time;
				
				break;
				}
			} 

		/* Remove src -> dest hash entry if it's empty */
		if (!list_size)
			{
			oms_bgutil_src_elem_destroy (src_elem_ptr);
			op_prg_list_remove (&table->hash, src_index);
			}
		}
		
	if (table->total_bits_per_sec <= 0.0  || table->total_packets_per_sec <= 0.0 ||
		!op_prg_list_size (&table->hash))
		{
		/* We might have had a very small floating point error causing us to be negative.	*/
		/* which we want to correct be setting both to 0.0.									*/
		/* Or we might have had one set to 0.0 and not the other, in which case we will		*/
		/* set them both to 0.0.  (You can't have 0 length packets in the real world).		*/
		table->total_utilization = 0.0;
		table->total_packets_per_sec = 0.0;
		table->total_bits_per_sec = 0.0;
		table->avg_bits_per_packet = 0;
		table->weighted_pk_size_std_dev = 0.0;
		table->expiration_time = OPC_DBL_INFINITY;
		}

	/* Set the packets per sec and pk size standard deviation return value. */
	*total_packets_per_sec_ptr 		= table->total_packets_per_sec;
	*weighted_pk_size_std_dev_ptr 	= table->weighted_pk_size_std_dev;
	if (avg_bits_per_packet_ptr != OPC_NIL)
		*avg_bits_per_packet_ptr = table->avg_bits_per_packet;
	
	FRET (table->total_utilization);
	}


OmsT_Bgutil_Static_Elem*
oms_bgutil_static_lk_attr_get (Objid link_objid, Objid node_objid, char* static_bgutil_attr_name, 
	double traffic_growth_factor, int* max_index_ptr, double* avg_pk_size_ptr)
	{
	Objid						bgutil_objid; 
	Compcode 					status = OPC_COMPCODE_FAILURE;
	Boolean						this_is_node_A = OPC_FALSE;
	PrgT_Profile_Spec			bps_profile_spec; 
	PrgT_Profile_Handle			bps_profile_hndl = PRGC_NIL_PROFILE_HANDLE; 
	PrgT_Profile_Data_Entry*	bps_values; 
	unsigned int 				num_bps_entries;
	unsigned int				i, j; 
	OmsT_Bgutil_Static_Elem*	bgutil_link_array = OPC_NIL;
	int							start_index; 
	int                         num_classes = 0;
	double						capacity; 
	double						total_bits = 0.0;
	double						total_packets = 0.0; 
	Objid						transmitter_id;
	char						err_str [128]; 
    char                        link_direction_attribute [128] = "\0"; 

	static Boolean              network_base_time_obtained = OPC_FALSE;
	static PrgT_Date            network_base_time =  PRGC_DATE_VALUE_UNDEFINED; 
	
	FIN (oms_bgutil_static_lk_attr_get (link_objid, node_objid, max_index_ptr, avg_pk_size_ptr)); 

	/* Retrieve the attribute describing the static bg util load on this link */
	status = op_ima_obj_attr_get (link_objid, static_bgutil_attr_name, &bgutil_objid);

	if (status == OPC_COMPCODE_FAILURE)
		{
		sprintf (err_str, "Unable to get attribute \"%s\" from link.", static_bgutil_attr_name); 
		op_sim_end ("Error in point to point transmission delay pipeline stage (oms_bgutil_static_lk_attr_get):",
			err_str, OPC_NIL, OPC_NIL);
		}
	else
		{
		/* Determine object ID of "transmitter a" connected to this link. */
		transmitter_id = op_topo_assoc (link_objid, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_PTTX, 0);

		/* Check if "transmitter a" resides in the node of interest, as */
		/* there are two transmitters connected to a link.				*/	
		if (op_topo_parent (transmitter_id) == node_objid)
			{
			/* This node was the start-point of link creation. Check 	*/
			/* the "transmitter a" related attribute settings.			*/
			this_is_node_A = OPC_TRUE;
            
			strcpy (link_direction_attribute, "A -> B");
			}
		else
			{
			/* This node was the end-point of link creation. Check	*/
			/* the "transmitter b" related attribute settings.		*/
			this_is_node_A = OPC_FALSE;

			strcpy (link_direction_attribute, "B -> A");
			}
		

		/* Get the number of rows, each row correspons to a traffic class. */
		num_classes = op_topo_child_count (bgutil_objid, OPC_OBJTYPE_GENERIC);

		/* No Traffic Information specified. */
		if (num_classes <= 0)
			{
			/* Return a negative value as the max index, */
			/* which can later be checked to see if any  */
			/* utilization was specified. 				 */
			*max_index_ptr = -1;
			
			/* Don't allocate the array and return NIL.	 */
			FRET (OPC_NIL);
			}

		/* Loop through all the traffic classes and get the traffic profiles.  For   */
		/* now we will just add the per class profiles and create a total profile.   */
		/* We will not store or use any per class information.                       */
		for (i = 0; i < num_classes; i++)
			{
			double  tmp_bits = 0.0; 
			double  tmp_pkt_size = 0.0; 
			Objid   row_objid;
			Objid   link_direction_objid;
			Objid   direction_child_objid;
			Boolean unload_tmp_profile = OPC_FALSE;
			PrgT_Profile_Handle	tmp_bps_profile_hndl = PRGC_NIL_PROFILE_HANDLE; 

			/* Get the i-th row object id. */
            row_objid = op_topo_child (bgutil_objid, OPC_OBJTYPE_GENERIC, i);

			/* Get the attribute corresponding to the specific link direction. */
            status = op_ima_obj_attr_get (row_objid, link_direction_attribute, &link_direction_objid);
			direction_child_objid = op_topo_child (link_direction_objid, OPC_OBJTYPE_GENERIC, 0);

			if (status == OPC_COMPCODE_FAILURE)
			   {
			   op_sim_end ("Error in point to point transmission delay pipeline stage (oms_bgutil_static_lk_attr_get):",
			   "Unable to get link direction sub-attribute (A -> B/ B-> A)", OPC_NIL, OPC_NIL);
			   }

            /* Retrieve the corresponding load */
			status = op_ima_obj_attr_get (direction_child_objid, "Traffic Intensity", &bps_profile_spec); 

			if (status == OPC_COMPCODE_FAILURE)
			   {
			   op_sim_end ("Error in point to point transmission delay pipeline stage (oms_bgutil_static_lk_attr_get):",
			   "Unable to get sub-attribute \"Traffic Intensity \" ", OPC_NIL, OPC_NIL);
			   }

			if (bps_profile_hndl == PRGC_NIL_PROFILE_HANDLE)
				{
				/* We do not have a total profile yet, initialize the total profile.  */
   			    bps_profile_hndl = tmp_bps_profile_hndl = prg_profile_load (bps_profile_spec);
				}
			else 
				{
                /* We already have a total profile. Add the new profile to it. */

				/* Load the new profile */
                tmp_bps_profile_hndl = prg_profile_load (bps_profile_spec);

				/* Indicate that we need to unload this profile later. */
				unload_tmp_profile = OPC_TRUE;

				if (tmp_bps_profile_hndl != PRGC_NIL_PROFILE_HANDLE)
					{
					/* Store the old total profile handle */
                    PrgT_Profile_Handle	old_bps_profile_hndl = bps_profile_hndl;

					/* Create a new total profile by merging it with the new profile. */
					bps_profile_hndl = prg_profiles_merge_bt (PrgC_Profile_Merge_Add, old_bps_profile_hndl, tmp_bps_profile_hndl,  
						PRGC_PROFILE_MERGE_OPT_START_TIME_FORCED);

                   	/* Unload the old total profile. */
					prg_profile_unload (old_bps_profile_hndl);
					}
			    }

			if (tmp_bps_profile_hndl != PRGC_NIL_PROFILE_HANDLE)
				{
                /* Get the total number of bits in the new profile. */
				tmp_bits = prg_profile_volume_get (tmp_bps_profile_hndl, PRGC_DATE_VALUE_UNDEFINED, 
				    PRGC_DATE_VALUE_UNDEFINED, PRGC_PROFILE_DATA_OPT_INCLUDE_UNDEFINED);

                /* Retrieve the packet size */
			    status = op_ima_obj_attr_get (direction_child_objid, "Average Packet Size", &tmp_pkt_size); 

				if (status == OPC_COMPCODE_FAILURE)
			       {
			       op_sim_end ("Error in point to point transmission delay pipeline stage (oms_bgutil_static_attr_get):",
			       "Unable to get sub-attribute \"Average Packet Size\" ", OPC_NIL, OPC_NIL);
			       }

                /* Sanity check. */
		        if (tmp_pkt_size <= 0.0)
			       {
			       tmp_pkt_size = OMSC_DEFAULT_AVG_PK_SIZE_BYTES;
		           }
                 
				/* Update total bits/packets counters */
                if ((tmp_bits > 0.0) && (tmp_pkt_size > 0.0))
			       {
			       total_bits += tmp_bits;
                   total_packets += tmp_bits/(8.0 * tmp_pkt_size); 
		           }

				if (unload_tmp_profile)
					{
					/* This is not needed anymore */
	                prg_profile_unload (tmp_bps_profile_hndl);
					}
				}
		 }

        
		/* Calculate the average packet size */
        if ((total_bits > 0.0) && (total_packets > 0.0))
			{
            *avg_pk_size_ptr = total_bits/total_packets;
			}
		else
			{
			/* Use a default value in bits */
			*avg_pk_size_ptr = 8.0 * OMSC_DEFAULT_AVG_PK_SIZE_BYTES;
			}


		/* If no profile has been specified, signal to the calling  */
		/* context that no utilization is specified on this link.   */
		if (bps_profile_hndl == PRGC_NIL_PROFILE_HANDLE)
			{
			/* Return a negative value as the max index, */
			/* which can later be checked to see if any  */
			/* utilization was specified. 				 */
			*max_index_ptr = -1; 
			
			/* Do not allocate the array and return NIL  */
			FRET (OPC_NIL); 
			}
		
	    /* Obtain the network base time. */
		if (network_base_time_obtained == OPC_FALSE)
			{
		    network_base_time = op_sim_base_time_get ();

            if (network_base_time < 0.0)
				network_base_time = PRGC_DATE_VALUE_UNDEFINED;
		
			/* Do it only once. */
			network_base_time_obtained = OPC_TRUE;
			}

	    bps_values = prg_profile_all_data_entries_get_bt (bps_profile_hndl, network_base_time, 
			PRGC_PROFILE_DATA_OPT_INCLUDE_INITIAL, &num_bps_entries); 

        /* Unload the bps profile. */
        prg_profile_unload (bps_profile_hndl);	

		/* We assume that the data returned from the profile will be */
		/* sorted in ascending order of time. When editing a profile */
		/* it is not possible to introduce out of order times.       */		
		
		/* If we have no utilization, or a single utilization entry of 0.0,   */
		/* this in effect means that no utilization is specified on the link. */
		if ((num_bps_entries == 0) || ((num_bps_entries == 1) && (bps_values [0].y == 0.0)))
			{
			/* Return a negative value as the max index, */
			/* which can later be checked to see if any  */
			/* utilization was specified. 				 */
			*max_index_ptr = -1; 
			
			/* Do not allocate the array and return NIL  */
		    FRET (OPC_NIL); 
			}
	
        /* Write a simulation log if the hybrid */
        /* simulation efficiency mode is used.  */
        oms_bgutil_nl_hybrid_efficiency_used ();
		
		/* Allocate memory for an array to receive the values extracted from the bps profile */
		/* Make sure the first (time, bps) pair starts at time = 0 - if not, add a pair with */
		/* time = 0. */
		if ((num_bps_entries > 0) && (bps_values [0].x > 0))
			{
			bgutil_link_array = (OmsT_Bgutil_Static_Elem*) op_prg_mem_alloc ((num_bps_entries + 1) * 
				sizeof (OmsT_Bgutil_Static_Elem));
			/* Adding a zero utilization interval starting at time 0 */
			bgutil_link_array [0].time = 0.0; 
			bgutil_link_array [0].utilization = 0.0; 
			start_index = 1; 
			/* Update the dimension of the array */
			num_bps_entries++; 
			}
		else
			{
			bgutil_link_array = (OmsT_Bgutil_Static_Elem*) op_prg_mem_alloc (num_bps_entries * 
				sizeof (OmsT_Bgutil_Static_Elem));
			/* The first utilization interval from the profile starts at time 0, so no need */
			/* to add a zero utilization interval between time 0 and the first time in the  */
			/* profile. */
			start_index = 0; 
			}
				
		/* The utilization elements of the array we build and return from this function will have */
		/* an utilization value between 0 and 100 (in percents). In order to convert a bps value  */
		/* from the profile into an utilization value, we need to know the link capacity. 		  */
		status = op_ima_obj_attr_get (link_objid, "data rate", &capacity); 
		
		/* Transfer the values obtained from the bps profile into the array of utilization elements */
	   	for (i = start_index, j = 0; i < num_bps_entries; i++)
			{
			bgutil_link_array [i].time = bps_values [j].x; 
			bgutil_link_array [i].utilization = bps_values[j].y  * traffic_growth_factor 
				/ capacity; 
			/* Cap the utilization at 100 % */
			if (bgutil_link_array [i].utilization > 1) 
				bgutil_link_array [i].utilization = 1; 
			j++; 
			}
		
		/* Set the maximum valid index in the utilization array */
		*max_index_ptr = num_bps_entries - 1; 
		
		op_prg_mem_free (bps_values); 
		}
	
	 FRET (bgutil_link_array);  
	 }


OmsT_Bgutil_Static_Elem* 
oms_bgutil_static_cpu_attr_get (Objid cpu_objid, char* static_bgutil_attr_name, 
	double traffic_growth_factor, int* max_index_ptr)
	{
	Compcode					status;
	char						err_str [128];
	Objid						bgutil_objid;
	Objid						bgutil_entry_objid; 
	int							bgutil_count = 0; 
	List						bgutil_info_list; 
	OmsT_Bgutil_Static_Elem*	bgutil_info_ptr; 
	OmsT_Bgutil_Static_Elem*	bgutil_link_array; 
	int							bgutil_link_array_index = 0; 
	int							row_index; 
	int							array_size = 0; 
	
	double						time = 0.0; 
	double						utilization; 
	
	
	FIN (oms_bgutil_static_cpu_attr_get(cpu_objid, static_bgutil_attr_name, 
		traffic_growth_factor, max_index_ptr)); 
	
	status = op_ima_obj_attr_get (cpu_objid, "background utilization", &bgutil_objid); 
	
	if (status == OPC_COMPCODE_FAILURE)
		{
		sprintf (err_str, "Unable to get attribute \"%s\" from cpu.", static_bgutil_attr_name); 
		op_sim_end ("Error in CPU static utilization parsing (oms_bgutil_static_attr_get):",
			err_str, OPC_NIL, OPC_NIL); 
		}
	else
		{
		bgutil_count = op_topo_child_count (bgutil_objid, OPC_OBJTYPE_GENERIC); 
		
		if (bgutil_count == 0)
			{
			/* No utilization specified at all.								*/
			/* Return a negative number as the max index, which can later 	*/
			/* be checked to see if any utilization was specified.			*/
			*max_index_ptr = -1;

			/* Don't allocate the array, and return nil. */
			FRET (OPC_NIL)
			}
		
		/* Initialize a list to store background utilization attribute info */
		op_prg_list_init (&bgutil_info_list); 
		
		for (row_index = 0; row_index < bgutil_count; row_index++)
			{
			bgutil_entry_objid = op_topo_child (bgutil_objid, OPC_OBJTYPE_GENERIC, row_index);
	
			status = op_ima_obj_attr_get (bgutil_entry_objid, "time", &time);
			if (status == OPC_COMPCODE_FAILURE)
				{
				sprintf (err_str, "\"%s\" on link.", static_bgutil_attr_name);
				op_sim_end ("Error in oms_bgutil:",
					"Unable to get attribute \"time\" from compound attribute", 
					err_str, OPC_NIL);
				}

			status = op_ima_obj_attr_get ( bgutil_entry_objid, static_bgutil_attr_name, &utilization);
			if (status == OPC_COMPCODE_FAILURE)
				{
				sprintf (err_str, "\"%s\" on link.", static_bgutil_attr_name);
				op_sim_end ("Error in oms_bgutil:",
					"Unable to get attribute \"background utilization\" from compound attribute", 
					err_str, OPC_NIL);
				}
			
			
			/* If this the first time through the loop, do some checks 	*/
			/* and allocate the array of elements.						*/
			if (array_size == 0)
				{
				if (bgutil_count == 1 && utilization == 0.0)
					{
					/* We have a single utilization entry of 0.0. 	*/
					/* This effectivly is the same as no background */
					/* utilization specified.						*/
					/* Return a negative number as the max index, 	*/
					/* which can later be checked to see if any 	*/
					/* utilization was specified.					*/
					*max_index_ptr = -1;

					/* Don't allocate the array, and return nil. */
					FRET (OPC_NIL)
					}
				}

			/* Store bgutil information in a list and then compact them */
			/* into an array after parsing all rows. So count the rows	*/
			array_size ++;

			/* Allocate memory and store bgutil info in a list */
			bgutil_info_ptr =  (OmsT_Bgutil_Static_Elem *) 
				op_prg_mem_alloc (sizeof (OmsT_Bgutil_Static_Elem));
				
			bgutil_info_ptr->time = time;
			bgutil_info_ptr->utilization = (utilization / 100.0) * traffic_growth_factor;

			/* Place static bgutil info in each row into a sorted list */
			op_prg_list_insert_sorted (&bgutil_info_list, bgutil_info_ptr, 
					oms_bgutil_static_info_comp_proc);
			}
		
		if (op_prg_list_size (&bgutil_info_list) == 0)
			{
			/* If there were no utilization values specified	*/
			/* in a direction from node executing this code to	*/
			/* adjacent node, the list will contain 0 elements	*/
			*max_index_ptr = -1;
			
			FRET (OPC_NIL);
			}
		
		/* Access first element from the list, sorted in time */
		bgutil_info_ptr = (OmsT_Bgutil_Static_Elem *) op_prg_list_access (
			&bgutil_info_list, OPC_LISTPOS_HEAD);
		
		if (bgutil_info_ptr->time != 0.0)
			{
			/* If there is no utilization specified for time 0, we 	*/
			/* assume 0 utilization until the first non-zero time 	*/
			/* specified by the user in the utilization attribute.	*/
			/* We need to check up front if the compound attribute 	*/
			/* contains an entry for time 0.						*/
			/* If not, we need to allocate an extra element for 	*/
			/* time 0 specifying 0 utilization.						*/
			array_size ++;

			/* Allocate memory and store bgutil info in a list */
			bgutil_info_ptr =  (OmsT_Bgutil_Static_Elem *) 
				op_prg_mem_alloc (sizeof (OmsT_Bgutil_Static_Elem));
						
			/* Set the time 0 element to have 0 utilization. */
			bgutil_info_ptr->time = 0.0;
			bgutil_info_ptr->utilization = 0.0;

			/* This should be the first element in the list */
			op_prg_list_insert (&bgutil_info_list, bgutil_info_ptr, OPC_LISTPOS_HEAD); 
			}
		
		/** Compact the list into an array for faster indexing **/
		
		/* Allocate memory for the array */
		bgutil_link_array = (OmsT_Bgutil_Static_Elem *) 
			op_prg_mem_alloc (array_size * sizeof (OmsT_Bgutil_Static_Elem));

		for (bgutil_link_array_index = 0; bgutil_link_array_index < array_size; bgutil_link_array_index ++)
			{
			bgutil_info_ptr = (OmsT_Bgutil_Static_Elem*)
				op_prg_list_remove (&bgutil_info_list, OPC_LISTPOS_HEAD);
			
			bgutil_link_array [bgutil_link_array_index].time = bgutil_info_ptr->time;
			bgutil_link_array [bgutil_link_array_index].utilization = bgutil_info_ptr->utilization;
			
			op_prg_mem_free (bgutil_info_ptr);
			}
		
		op_prg_list_free (&bgutil_info_list);		
		}
		
	/* If we exited the loop, array_size is 1 greater */
	/* than the maximum valid index in the array.     */	
	*max_index_ptr = array_size - 1; 
	
	FRET (bgutil_link_array); 
	}


OMSC_EXPORT OmsT_Bgutil_Static_Elem*
oms_bgutil_static_attr_get (Objid link_objid, Objid node_objid, int* max_index_ptr, double* avg_pk_size_ptr)
	{

	OmsT_Bgutil_Static_Elem*	bgutil_link_array = OPC_NIL;

	static Boolean				already_called = OPC_FALSE;
	static double				traffic_growth_factor;
	
	/** This procedure gets the compound model attribute "background 	**/
	/** utilization" off the link and returns an array of Bgutil_Spec. 	**/
	/** If at any point we don't find the conventional bg utilization 	**/
	/** attributes, we will return a link utilization that is 0 for all **/
    /** time (e.g. a 1 element bgutil_link_array specifying 0 bg 		**/
	/** utilization at time 0. 											**/
	FIN (oms_bgutil_static_attr_get (link_objid, node_objid, max_index_ptr));

	if (already_called == OPC_FALSE)
		{
		/* This is the first call. We only need to do this once. */
		already_called = OPC_TRUE;
		
		/* Get the value for the simulation attribute traffic growth factor. */
		if (op_ima_sim_attr_exists ("Traffic Scaling Factor") == OPC_TRUE)
			{
			op_ima_sim_attr_get (OPC_IMA_DOUBLE, "Traffic Scaling Factor", 
				&traffic_growth_factor);
			}
		else
			{
			/* If the simulation attribute is not set, set it to 1.0	*/
			traffic_growth_factor = 1.0;
			}
		}
	
	if(op_ima_obj_attr_exists (link_objid, "background utilization") == OPC_TRUE)
		{
		/* This is for oms_resource_mgr and server_mgr cpu background utilization */
		bgutil_link_array = oms_bgutil_static_cpu_attr_get (link_objid, (char *) "background utilization", 
			traffic_growth_factor, max_index_ptr); 
		
		/* For the CPU utilization, we do not have access to an "Average Packet Size" attribute */
		avg_pk_size_ptr = OPC_NIL; 
		}
    else if (op_ima_obj_attr_exists (link_objid, "Traffic Information") == OPC_TRUE)
		{
		/* This is for link Background Utilization. Consider it only if */
		/* user requests for it to be included.							*/
		static Boolean	first_time = OPC_TRUE;
		static Boolean	include_traffic;

		if (first_time)
			{
			op_ima_sim_attr_get (OPC_IMA_TOGGLE, "Traffic from Link Loads", &include_traffic);
			first_time = OPC_FALSE;
			}

		if (include_traffic)
			{
			bgutil_link_array = oms_bgutil_static_lk_attr_get (link_objid, node_objid, (char *) "Traffic Information", 
				traffic_growth_factor, max_index_ptr, avg_pk_size_ptr); 
			}
		else
			bgutil_link_array = OPC_NIL;
		}
		
	FRET (bgutil_link_array);
	}
		
static int
oms_bgutil_static_info_comp_proc (const void* generic_static_elem_a, 
	const void* generic_static_elem_b)	
	{
	OmsT_Bgutil_Static_Elem* static_elem_a = OPC_NIL;
	OmsT_Bgutil_Static_Elem* static_elem_b = OPC_NIL;
	/** Call back procedure for sorting static bgutil  **/
	/** elements in ascending order of time.		   **/									
	FIN (oms_bgutil_static_info_comp_proc (static_elem_a, static_elem_b));

	static_elem_a = (OmsT_Bgutil_Static_Elem*) generic_static_elem_a;
	static_elem_b = (OmsT_Bgutil_Static_Elem*) generic_static_elem_b;
	
	if (static_elem_a->time < static_elem_b->time)
		{
		FRET (1);
		}	
	else if (static_elem_a->time > static_elem_b->time)
		{
		FRET (-1);
		}
	else
		{
		FRET (0);
		}
	}

	
static double
oms_bgutil_single_job_work_constant (void* state_ptr, double start_service_time)
	{
	double								bg_pk_delay;
	OmsT_Bgutil_Base_Work_Proc_State*	base_proc_state_ptr;
	OmsT_Bgutil_Router_Work_Proc_State* router_proc_state_ptr;
	OmsT_Bgutil_Link_Work_Proc_State* 	link_proc_state_ptr;
	int									tx_ch_objid;
	
	/* Proceedure to pass into op_dist_qwait_create as the pk_work_proc. 	*/
	/* This procedure is responsible for returning the amount of work for a */
	/* single background job (i.e. the time to process one background job). */
	FIN (oms_bgutil_job_constant (state_ptr, start_service_time))

	/* Cast to a base procedure state ptr. */ 
	base_proc_state_ptr = (OmsT_Bgutil_Base_Work_Proc_State *) state_ptr;
	
	switch (base_proc_state_ptr->bgutil_objtype)
		{
		case OmsC_Bgutil_Objtype_Router:
			{
			double	byte_size;
			int		pk_add = 1;

			/* Cast to a router proc state pointer. */
			router_proc_state_ptr = (OmsT_Bgutil_Router_Work_Proc_State *) state_ptr;
			
			/* For routers,the service time may vary based on the packet size.*/
			if (router_proc_state_ptr->base_state.processing_rate > 0)
				{
				/* Service rate in bps, thus dependent on packet size */
				/* Compute a service time using the PDF for bgutil packet 	*/
				/* sizes. First check whether we can reuse the previously 	*/
				/* loaded distribution for another outcome.					*/
				if (base_proc_state_ptr->est_job_work_mean != base_proc_state_ptr->service_time_dist_mean)
					{
					/* We have a new mean value. That requires a new distribution.	*/
					oms_bgutil_service_time_dist_update (&router_proc_state_ptr->base_state);
					}
				
				bg_pk_delay = oms_dist_outcome (base_proc_state_ptr->service_time_dist_ptr);
				byte_size = (bg_pk_delay * router_proc_state_ptr->base_state.processing_rate) / 8.0;
				}
			else
				{
				/* Service rate in pps, return mean value 	*/
				bg_pk_delay = router_proc_state_ptr->base_state.est_job_work_mean;
				byte_size = router_proc_state_ptr->avg_bytes_per_packet;
				}

			/* But it is possible that the storage space for this job	*/
			/* is exhausted, in which case we drop the packet.			*/
			if (router_proc_state_ptr->buffer_space != OMSC_BGUTIL_NO_MEMORY_BOUNDS)
				{
				if (router_proc_state_ptr->buffer_space >= byte_size)
					router_proc_state_ptr->buffer_space -= byte_size;
				else
					{
					/* Drop the packet -> no delay */
					bg_pk_delay = 0.0;
					router_proc_state_ptr->dropped_packets++;
					byte_size = 0;
					pk_add = 0;
					}
				}

			router_proc_state_ptr->num_bytes += byte_size;
			router_proc_state_ptr->num_packets += pk_add;

			break;
			}
		case OmsC_Bgutil_Objtype_Link:
			{
			/* Cast to a link proc state pointer. */
			link_proc_state_ptr = (OmsT_Bgutil_Link_Work_Proc_State *) state_ptr;
            
			/* For links, the service time may vary based on the packet size.*/
			if (link_proc_state_ptr->base_state.use_mm1 == OPC_TRUE)
				{
				/* We have a G/G/1 system, where the service time is not	*/
				/* constant (i.e. dependent on packet size). Compute a 		*/
				/* service time using the PDF for bgutil packet sizes. First*/
			    /* check whether we can reuse the previously loaded 		*/
				/* distribution for	another outcome.						*/
				if (base_proc_state_ptr->est_job_work_mean != base_proc_state_ptr->service_time_dist_mean)
					{
					/* We have a new mean value. That requires a new distribution.	*/
					oms_bgutil_service_time_dist_update (&link_proc_state_ptr->base_state);
					}
				
				bg_pk_delay = oms_dist_outcome (base_proc_state_ptr->service_time_dist_ptr);
				}
			else
				{
				/* G/D/1. Return the mean value since the service time is 	*/
				/* same	for all jobs.										*/
				bg_pk_delay = link_proc_state_ptr->base_state.est_job_work_mean;
				}
				
			/* Obtain object id of transmitter channel forwarding transmission*/
			tx_ch_objid = link_proc_state_ptr->tx_ch_objid;

			/* Notify the txch in order to update builtin stats.	*/
			/* This is optional.									*/
			op_ima_obj_event_notify (tx_ch_objid, 
				OPC_IMA_PTTXCH_EVENT_PK_DEQUEUE, 
				start_service_time, 
				start_service_time + bg_pk_delay, 
				link_proc_state_ptr->base_state.processing_rate * bg_pk_delay, 
				1.0);

			/* We need to remember the time of our last stat update to 		*/
			/* synchronize between this procedure being called from 		*/
			/* op_dist_qwait_est and the stat update process model.			*/
			link_proc_state_ptr->last_stat_update_time = start_service_time + bg_pk_delay;

			break;
			}
			
		default:
			break;
		}

	FRET (bg_pk_delay);
	}

static double
oms_bgutil_next_job_size_compute (OmsT_Bgutil_Routed_State* bgutil_routed_state_ptr,
    double insert_time, double start_service_time, double micro_sim_end_time,
	double static_bgutil_scaling_factor, void* state_ptr)
	{
	double								bg_pk_delay;
	double                              bit_size; 
	OmsT_Bgutil_Base_Work_Proc_State*	base_proc_state_ptr;
	OmsT_Bgutil_Router_Work_Proc_State* router_proc_state_ptr;
	OmsT_Bgutil_Link_Work_Proc_State* 	link_proc_state_ptr;
	int									tx_ch_objid;
	
	/** Function to compute next job (packet) size in a queue.  **/	
	/** A queue can have multiple flows at a given time and 	**/
	/** some special processing is required.					**/
	FIN (oms_bgutil_next_job_size_compute (bgutil_routed_state_ptr, insert_time, 
		service_start_time, micro_sim_end_time, state_ptr))

	/* Cast to a base procedure state ptr. */ 
	base_proc_state_ptr = (OmsT_Bgutil_Base_Work_Proc_State *) state_ptr;
	
	/* Obtain the size of the next packet from the bgutil routed state composite list. */
	bit_size = oms_bgutil_pkt_size_compute (bgutil_routed_state_ptr, insert_time, micro_sim_end_time);
	
	switch (base_proc_state_ptr->bgutil_objtype)
		{
		case OmsC_Bgutil_Objtype_Router:
			{
			double	byte_size;
			int		pk_add = 1;

			/* Cast to a router proc state pointer. */
			router_proc_state_ptr = (OmsT_Bgutil_Router_Work_Proc_State *) state_ptr;
		
			/* For routers,the service time may vary based on the packet size.*/
			if (router_proc_state_ptr->base_state.processing_rate > 0)
				{
				/* Service rate in bps, thus dependent on packet size */
				bg_pk_delay = bit_size / router_proc_state_ptr->base_state.processing_rate;
				byte_size = bit_size / 8.0;
				}
			else
				{
				/* Service rate in pps, return mean value 	*/
				bg_pk_delay = router_proc_state_ptr->base_state.est_job_work_mean;
				byte_size = bit_size / 8.0;
				}

			/* But it is possible that the storage space for this job	*/
			/* is exhausted, in which case we drop the packet.			*/
			if (router_proc_state_ptr->buffer_space != OMSC_BGUTIL_NO_MEMORY_BOUNDS)
				{
				if (router_proc_state_ptr->buffer_space >= byte_size)
					router_proc_state_ptr->buffer_space -= byte_size;
				else
					{
					/* Drop the packet -> no delay */
					bg_pk_delay = 0.0;
					router_proc_state_ptr->dropped_packets++;
					byte_size = 0;
					pk_add = 0;
					}
				}

			router_proc_state_ptr->num_bytes += byte_size;
			router_proc_state_ptr->num_packets += pk_add;

			break;
			}
		case OmsC_Bgutil_Objtype_Link:
			{
			/* Cast to a link proc state pointer. */
			link_proc_state_ptr = (OmsT_Bgutil_Link_Work_Proc_State *) state_ptr;

			/* Scale the delay to account static background utilization. */
			bit_size *= static_bgutil_scaling_factor;
			
			bg_pk_delay = bit_size / link_proc_state_ptr->base_state.processing_rate;
			
			/* Obtain object id of transmitter channel forwarding transmission*/
			tx_ch_objid = link_proc_state_ptr->tx_ch_objid;

			/* Notify the txch in order to update builtin stats.	*/
			/* This is optional.									*/
			op_ima_obj_event_notify (tx_ch_objid, 
				OPC_IMA_PTTXCH_EVENT_PK_DEQUEUE, 
				start_service_time, 
				start_service_time + bg_pk_delay, 
				bit_size, 
                1.0);
			
			/* We need to remember the time of our last stat update to 		*/
			/* synchronize between this procedure being called from 		*/
			/* op_dist_qwait_est and the stat update process model.			*/
			link_proc_state_ptr->last_stat_update_time = start_service_time + bg_pk_delay; 

			break;
			}
		default:
			break;	
		}

	FRET (bg_pk_delay);
	}

		

		
OMSC_EXPORT double
oms_bgutil_next_pkt_arrv_time_compute (OmsT_Bgutil_Routed_State* bgutil_routed_state_ptr,
    double insert_time, double micro_sim_end_time)
	{
	List*						composite_flow_sorted_lptr = OPC_NIL;
	OmsT_Bgutil_Routed_Elem*	routed_elem_ptr = OPC_NIL;
	OmsT_Next_Pkt_Arrival_Info*	next_pkt_arrival_info_ptr = OPC_NIL;

	/** Function to compute next packet arrival time in a queue **/	
	/** A queue can have multiple flows at a given time and 	**/
	/** some special processing is required.					**/
	FIN (oms_bgutil_next_pkt_arrv_time_compute (<args));
	
	/* Reference to a sorted list have next packet arrivals.*/
	/* List is sorted by next packet arrival time, across 	*/
	/* the flows in a single queue.							*/
	composite_flow_sorted_lptr = 
		&bgutil_routed_state_ptr->table.next_pkt_arrvl_sorted_list;
	
	if (!op_prg_list_size (composite_flow_sorted_lptr))
		{
		/* Generate "n" inter-arrival times from each component flow */
		/* and store in this composite list in a sorted manner		 */
		oms_bgutil_pkt_arrivals_store (bgutil_routed_state_ptr, OPC_NIL,
			insert_time, micro_sim_end_time, OmsC_Bgutil_All_Flows);
		}

	while (op_prg_list_size (composite_flow_sorted_lptr))
		{
		/* Next packet arrival info elements are stored in ascending	*/
		/* order of arrival times. User functions will use the composite*/
		/* list for finding arrival time followed by the packet size.	*/
		/* 		1. Functions finding arrival time should access the 	*/
		/*			element at the head of the list.					*/
		/*		2. Functions finding pkt size will remove the element	*/
		/* 			at the head of the list.							*/

		/* Obtain next packet arrival time information	*/
		/* from the first element of the sorted list. 	*/
		next_pkt_arrival_info_ptr = (OmsT_Next_Pkt_Arrival_Info *) 
			op_prg_list_access (composite_flow_sorted_lptr, OPC_LISTPOS_HEAD);
		
		/* Obtain flow information (src --> dest) info */
		routed_elem_ptr = (OmsT_Bgutil_Routed_Elem *) 
			next_pkt_arrival_info_ptr->routed_elem_ptr;
		
		if (routed_elem_ptr->generation_index < 0)
			{
			/* Routed elem life number is set to a negative	*/
			/* number if it is not valid anymore. It can be	*/
			/* -come invalid if it has expired.				*/

			/* Discard this arrival_info and free its memory. */
			next_pkt_arrival_info_ptr = (OmsT_Next_Pkt_Arrival_Info *) 
				op_prg_list_remove (composite_flow_sorted_lptr, OPC_LISTPOS_HEAD);

			op_prg_mem_free (next_pkt_arrival_info_ptr);
			next_pkt_arrival_info_ptr = OPC_NIL;
			
			/* Decrement the routed element reference count. */
			routed_elem_ptr->num_refs --;
			
			/* All references to an expired routed elem	are invalid.  */
			/* Free the element memory if this was the last reference.*/ 
			if (routed_elem_ptr->num_refs == 0)
				oms_bgutil_routed_elem_discard (OPC_NIL, &routed_elem_ptr,
				OPC_NIL, 0);
	
			continue;
			}

		if (next_pkt_arrival_info_ptr->routed_elem_gen_index < routed_elem_ptr->generation_index)
			{
			/* Next packet arrival information is generated at different times	*/
			/* There can be some STALE information elements existing - which 	*/
			/* are elements generated using previous generation of routed elem	*/
			/* Such information elements are invalid and hence discarded.		*/
			next_pkt_arrival_info_ptr = (OmsT_Next_Pkt_Arrival_Info *) 
				op_prg_list_remove (composite_flow_sorted_lptr, OPC_LISTPOS_HEAD);

			op_prg_mem_free (next_pkt_arrival_info_ptr);
			next_pkt_arrival_info_ptr = OPC_NIL;
			
			/* Decrement the routed element reference count. */
			routed_elem_ptr->num_refs --;

			/* While eliminating stale info elements, if a valid routed_elem is	*/
			/* found with no arrival info elements, generate them.				*/
			if ((routed_elem_ptr->num_refs == 0) && (routed_elem_ptr->generation_index >= 0))
				oms_bgutil_pkt_arrivals_store (bgutil_routed_state_ptr, routed_elem_ptr, 
					routed_elem_ptr->life_start_time, micro_sim_end_time, OmsC_Bgutil_One_Flow); 
				
			continue;
			}
	
		break;
		}
	
	if (next_pkt_arrival_info_ptr == OPC_NIL)
		{FRET (OPC_DBL_INFINITY);}
	else
		{FRET (next_pkt_arrival_info_ptr->pkt_arrival_time);}
	}

OMSC_EXPORT int
oms_bgutil_pkt_size_compute (OmsT_Bgutil_Routed_State* bgutil_routed_state_ptr,
	double insert_time, double micro_sim_end_time)
	{
	List*						composite_flow_sorted_lptr = OPC_NIL;
	OmsT_Bgutil_Routed_Elem*	routed_elem_ptr = OPC_NIL;
	OmsT_Next_Pkt_Arrival_Info*	next_pkt_arrival_info_ptr = OPC_NIL;
	int	bits_per_packet_int;

	/** Function to compute packet size	**/
	FIN (oms_bgutil_pkt_size_compute (bgutil_routed_state_ptr));
	
	/* Reference to a sorted list have next packet arrivals.*/
	/* List is sorted by next packet arrival time, across 	*/
	/* the flows in a single queue.							*/	
	composite_flow_sorted_lptr = 
		&bgutil_routed_state_ptr->table.next_pkt_arrvl_sorted_list;
	
	if (!op_prg_list_size (composite_flow_sorted_lptr))
		{
		/* Generate "n" inter-arrival times from each component flow */
		/* and store in this composite list in a sorted manner		 */
 		oms_bgutil_pkt_arrivals_store (bgutil_routed_state_ptr, OPC_NIL,
			insert_time, micro_sim_end_time, OmsC_Bgutil_All_Flows);
		}
	
	while (op_prg_list_size (composite_flow_sorted_lptr))
		{
		/* Next packet arrival info elements are stored in ascending	*/
		/* order of arrival times. User functions will use the composite*/
		/* list for finding arrival time followed by the packet size.	*/
		/* 		1. Functions finding arrival time should access the 	*/
		/*			element at the head of the list.					*/
		/*		2. Functions finding pkt size will remove the element	*/
		/* 			at the head of the list.							*/
		
		next_pkt_arrival_info_ptr = (OmsT_Next_Pkt_Arrival_Info *) 
			op_prg_list_remove (composite_flow_sorted_lptr, OPC_LISTPOS_HEAD);
		
		routed_elem_ptr = (OmsT_Bgutil_Routed_Elem *) 
			next_pkt_arrival_info_ptr->routed_elem_ptr;

		if (routed_elem_ptr->generation_index < 0)
			{
			/* Routed elem life number is set to a negative	*/
			/* number if it is not valid anymore. It can be	*/
			/* -come invalid if it has expired.				*/

			/* Discard this arrival_info and free its memory. */
			op_prg_mem_free (next_pkt_arrival_info_ptr);
			next_pkt_arrival_info_ptr = OPC_NIL;
			
			/* Decrement the routed element reference count. */
			routed_elem_ptr->num_refs --;
			
			/* All references to an expired routed elem	are invalid. */
			/* Free the element memory if this is the last reference.*/ 
			if (routed_elem_ptr->num_refs == 0)
				oms_bgutil_routed_elem_discard (OPC_NIL, &routed_elem_ptr,
				OPC_NIL, 0);
					
	
			continue;
			}

		if (next_pkt_arrival_info_ptr->routed_elem_gen_index < routed_elem_ptr->generation_index)
			{
			/* Next packet arrival information is generated at different times	*/
			/* There can be some STALE information elements existing - which 	*/
			/* are elements generated using previous generation of routed elem	*/
			/* Such information elements are invalid and hence discarded.		*/			
			op_prg_mem_free (next_pkt_arrival_info_ptr);
			next_pkt_arrival_info_ptr = OPC_NIL;

			/* Decrement the routed element reference count. */
			routed_elem_ptr->num_refs --;
			
			continue;
			}

		/* On removal of arrival element, if routed_elem is still valid and	*/
		/* if all references to it are exhausted, generate more.			*/
		routed_elem_ptr->num_refs --;

		if ((routed_elem_ptr->num_refs == 0) && (routed_elem_ptr->generation_index >= 0))
			oms_bgutil_pkt_arrivals_store (bgutil_routed_state_ptr, routed_elem_ptr,
				next_pkt_arrival_info_ptr->pkt_arrival_time, 
				micro_sim_end_time, OmsC_Bgutil_One_Flow);
		
		break;
		}	
        
		/* Rounding fractional outcomes to the next highest integer */
		bits_per_packet_int = (int) (ceil (next_pkt_arrival_info_ptr->pkt_size));
	
		if ((bits_per_packet_int % 8) != 0)
			{
			/* Rounding numbers to multiple of 8 */
			bits_per_packet_int = ((int)(next_pkt_arrival_info_ptr->pkt_size/8) + 1)  * 8;
			}
		
		/* Release memory used for arrival info element */
		op_prg_mem_free (next_pkt_arrival_info_ptr);
		next_pkt_arrival_info_ptr = OPC_NIL;
     
	FRET (bits_per_packet_int);		
	}

OMSC_EXPORT void
oms_bgutil_pkt_arrivals_store (OmsT_Bgutil_Routed_State* bgutil_routed_state_ptr,
    OmsT_Bgutil_Routed_Elem* routed_elem_ptr, double insert_time, 
	double micro_sim_end_time, OmsT_Bgutil_Update_Type bgutil_update_type)
	{
	int		ith_src, jth_flow;	
	List*	composite_flow_sorted_lptr = OPC_NIL;
	
	OmsT_Bgutil_Routed_Table	bgutil_table;
	OmsT_Bgutil_Routed_Elem*	bgutil_elem_ptr = OPC_NIL;
	OmsT_Bgutil_Src_Elem *		src_elem_ptr = OPC_NIL;
	
	/* Function to store packet arrivals of various flows in a queue.	*/
	/* A packet arrival is represented by next_pkt_arrival_info. These	*/
	/* elements are stored in time sorted manner. One common list is 	*/
	/* maintained for every queue. 										*/
	/* This function can generate arrivals for a specific queue or all	*/
	/* queues. Generation is for a specific queue if input argument 	*/
	/* routed_elem_ptr is not OPC_NIL.									*/
	/* For every flow, OMSC_BGUTIL_NUM_PKTS_GEN arrival elements are	*/
	/* generated. 														*/
	FIN (oms_bgutil_pkt_arrivals_store (<args>));
	
	/* Caching commonly used variables */
	bgutil_table = bgutil_routed_state_ptr->table;	 
	composite_flow_sorted_lptr = 
		&bgutil_routed_state_ptr->table.next_pkt_arrvl_sorted_list;		 
		 
	if ((bgutil_update_type == OmsC_Bgutil_One_Flow) && (routed_elem_ptr != OPC_NIL))
		{		
		/* Generate inter-arrivals for a specific traffic flow	*/
		/* of interest and merge into the composite flow list.	*/
		
		/* Generate arrival info elements */
		oms_bgutil_pkt_arrivals_store_for_a_flow (routed_elem_ptr,
			composite_flow_sorted_lptr, 
			insert_time /* Arrivals are generated from this time onwards */,
			micro_sim_end_time);
		
		FOUT;
		}
	
		
	/* Generate arrival info elements of all traffic flows 	*/
 	/* and merge them into the composite flow list.				*/
	for	(ith_src = 0; ith_src < op_prg_list_size (&bgutil_table.hash); ith_src++)
		{
		/* Loop through all originator nodes */
		src_elem_ptr = (OmsT_Bgutil_Src_Elem *) 
			op_prg_list_access (&bgutil_table.hash, ith_src);
		
		if (src_elem_ptr == OPC_NIL)
			continue;
		
		for (jth_flow = 0; jth_flow < op_prg_list_size (&src_elem_ptr->list); jth_flow ++)
			{
			/* Loop through all flows from a specific node passing this intermediate node */
			bgutil_elem_ptr = (OmsT_Bgutil_Routed_Elem *)
                op_prg_list_access (&src_elem_ptr->list, jth_flow);

			if (bgutil_elem_ptr == OPC_NIL)
				continue;
			
            /* Generate arrival info if none exist for a certain flow 	*/
			/* This should be an exception for arrivals_store soon		*/
			/* after the arrival of a tracer for split flows.			*/
			if (bgutil_elem_ptr->num_refs > 0) 
				continue;

			/* Generate arrival info elements */			
			oms_bgutil_pkt_arrivals_store_for_a_flow (bgutil_elem_ptr,
				composite_flow_sorted_lptr, 
				insert_time /* Arrivals are generated from this time onwards */,
				micro_sim_end_time);
			}
		}
	
	FOUT;
	}

static void
oms_bgutil_pkt_arrivals_store_for_a_flow (OmsT_Bgutil_Routed_Elem * bgutil_elem_ptr,
	List* composite_flow_sorted_lptr, double pk_arrvl_time, double micro_sim_end_time)
	{
	int		kth_pkt;
	double	pk_size;
	double 	pk_ia_time;
	char	msg0 [256], msg1 [256];
	double  interval_of_interest;
	int		num_packets;
	OmsT_Next_Pkt_Arrival_Info*	next_pkt_arrival_info_ptr = OPC_NIL;
	
	/** Generate arrival info elements for a flow **/
	FIN (oms_bgutil_pkt_arrivals_store_for_a_flow (<args>));

	if (op_prg_odb_ltrace_active ("bgutil_arrivals"))
		{
		sprintf (msg0, "Arrivals stored for routed elem with");
		sprintf (msg1, "life start [%f] and generation [%f]",
			bgutil_elem_ptr->life_start_time, bgutil_elem_ptr->generation_index);

		op_prg_odb_print_major (msg0, msg1, OPC_NIL);

		sprintf (msg1, "packets_per_sec [%f] and bits_per_sec [%f]",
			bgutil_elem_ptr->packets_per_sec, bgutil_elem_ptr->bits_per_sec);		

		op_prg_odb_print_minor (msg1, OPC_NIL);		
		}
	
	/* Arrival info elements are typically valid within a micro-sim interval */
	interval_of_interest = micro_sim_end_time - pk_arrvl_time;
	
	/* Compute number of packets that can arrive in this interval 	*/
	/* based on the arrival rate (pkts/sec) of this routed element.	*/
	num_packets = (int) (bgutil_elem_ptr->packets_per_sec * interval_of_interest);
	
	/* Generate atleast one packet */
	if (num_packets < 1)
		num_packets = 1;
	
	/* ration the memory space by limiting the generation 	*/
	/* count in a batch to pre-determined amount.			*/		
	if (num_packets > OMSC_BGUTIL_NUM_PKTS_GEN)
		num_packets = OMSC_BGUTIL_NUM_PKTS_GEN;

	/* For every flow, OMSC_BGUTIL_NUM_PKTS_GEN arrival elements are	*/
	/* generated in a given batch.										*/
	for (kth_pkt = 0; kth_pkt < num_packets; kth_pkt ++)
		{
		/* Arrival elements have pkt_size and pkt_arrvl_time info */
		
		/* Compute packet size */
		pk_size = oms_bgutil_pk_size_compute (bgutil_elem_ptr->pkt_size_dist_ptr);
		
		/* Compute inter-arrival time */
		pk_ia_time = oms_bgutil_ia_time_compute_core (bgutil_elem_ptr->ia_time_dist_ptr);
	  	
		/* Compute arrival time from the time of interest */
		pk_arrvl_time += pk_ia_time; 
		
		/* Populate the arrival info element. Each element  */
		/* maitains reference to its flow element which 	*/
		/* carries information brought by a tracer packet.	*/
		next_pkt_arrival_info_ptr = oms_bgutil_next_pkt_arrival_info_create ();				
		next_pkt_arrival_info_ptr->pkt_arrival_time 	= pk_arrvl_time;
		next_pkt_arrival_info_ptr->routed_elem_ptr 		= bgutil_elem_ptr;
		next_pkt_arrival_info_ptr->pkt_size				= pk_size;
		next_pkt_arrival_info_ptr->routed_elem_gen_index= bgutil_elem_ptr->generation_index;
		bgutil_elem_ptr->num_refs ++;
	
		if (op_prg_odb_ltrace_active ("bgutil_arrivals_info"))
			{
			sprintf (msg0, "Arrival time = [%f] and size = [%f]",
				pk_arrvl_time, pk_size);
			
			op_prg_odb_print_minor (msg0, OPC_NIL);
			}
			
		/* Maintain arrival info in the composite list of a queue */
		op_prg_list_insert_sorted (composite_flow_sorted_lptr, 
			next_pkt_arrival_info_ptr, oms_bgutil_pkt_arrvl_comp_proc);
		
		/* We will stop arrival time generation if arrivals are	*/
		/* beyond the traffic level validity time.				*/
		if (pk_arrvl_time > bgutil_elem_ptr->expiration_time)
			break;
		}

	if (op_prg_odb_ltrace_active ("bgutil_arrivals"))
		{
		sprintf (msg0, "Total number of arrivals in composite list = [%d]",
			op_prg_list_size (composite_flow_sorted_lptr));
		sprintf (msg1, "Num refs in the routed element = [%d]", bgutil_elem_ptr->num_refs);
				 
		op_prg_odb_print_minor (msg0, msg1, OPC_NIL);
		}
	
	FOUT;
	}

OMSC_EXPORT void 
oms_bgutil_arrival_info_delete (OmsT_Bgutil_Routed_State* bgutil_routed_state_ptr)
	{
	int		index, list_size;
	List	*composite_flow_sorted_lptr = OPC_NIL;
	OmsT_Next_Pkt_Arrival_Info	*next_pkt_arrival_info_ptr = OPC_NIL;
	OmsT_Bgutil_Routed_Elem*	routed_elem_ptr = OPC_NIL;	
	
	FIN (oms_bgutil_arrival_info_remove (bgutil_routed_state_ptr));

	/* Caching commonly used variables */
	composite_flow_sorted_lptr = 
		&bgutil_routed_state_ptr->table.next_pkt_arrvl_sorted_list;		 

	list_size = op_prg_list_size (composite_flow_sorted_lptr);
	
	for (index = 0; index < list_size; index ++)
		{
		/* Obtain next packet arrival time information	*/
		/* from the first element of the sorted list. 	*/
		next_pkt_arrival_info_ptr = (OmsT_Next_Pkt_Arrival_Info *) 
			op_prg_list_remove (composite_flow_sorted_lptr, OPC_LISTPOS_HEAD);
		
		/* Obtain flow information (src --> dest) info */
		routed_elem_ptr = (OmsT_Bgutil_Routed_Elem *) 
			next_pkt_arrival_info_ptr->routed_elem_ptr;
		
		/* Decrement the routed element reference count. */
		routed_elem_ptr->num_refs --;
		
		/* Discard this arrival_info and free its memory. */
		op_prg_mem_free (next_pkt_arrival_info_ptr);
		
		/* Routed elem life number is set to a negative	*/
		/* number if it is not valid anymore. It can be	*/
		/* -come invalid if it has expired.				*/
		
		/* All references to an expired routed elem	are invalid.  */
		/* Free the element memory if this is the last reference. */ 
		if ((routed_elem_ptr->generation_index < 0) && 
			(routed_elem_ptr->num_refs == 0))
			oms_bgutil_routed_elem_discard (OPC_NIL, &routed_elem_ptr,
				OPC_NIL, 0);
		}
	
	FOUT;
	
	}

	
static int
oms_bgutil_pkt_arrvl_comp_proc (const void* generic_pkt_arrival_info_a,
    const void* generic_pkt_arrival_info_b)
    {
	OmsT_Next_Pkt_Arrival_Info* pkt_arrival_info_a = OPC_NIL;
	OmsT_Next_Pkt_Arrival_Info* pkt_arrival_info_b = OPC_NIL;
    /** Comparision proc for sorted list of next packet arrival times in a queue **/
    FIN (oms_bgutil_pkt_arrvl_comp_proc (pkt_arrival_info_a, pkt_arrival_info_b));
	
	pkt_arrival_info_a = (OmsT_Next_Pkt_Arrival_Info*) generic_pkt_arrival_info_a;
	pkt_arrival_info_b = (OmsT_Next_Pkt_Arrival_Info*) generic_pkt_arrival_info_b;
	
    if (pkt_arrival_info_a->pkt_arrival_time < pkt_arrival_info_b->pkt_arrival_time)
        {FRET (1);}
    else if (pkt_arrival_info_a->pkt_arrival_time > pkt_arrival_info_b->pkt_arrival_time)
        {FRET (-1);}
    else
        {FRET (0);}
    }

static OmsT_Next_Pkt_Arrival_Info *
oms_bgutil_next_pkt_arrival_info_create (void)
    {
    static Boolean              pmohandle_defined = OPC_FALSE;
    static Pmohandle            pmohandle;
    OmsT_Next_Pkt_Arrival_Info* next_pkt_arrival_ptr = OPC_NIL;

    FIN (oms_bgutil_next_pkt_arrival_info_create (void));

    if (!pmohandle_defined)
        {
        pmohandle_defined = OPC_TRUE;

        pmohandle = op_prg_pmo_define ("OmsT_Next_Pkt_Arrival_Info",
            sizeof (OmsT_Next_Pkt_Arrival_Info), OMSC_BGUTIL_NUM_PKTS_GEN * 2);
        }

    next_pkt_arrival_ptr = (OmsT_Next_Pkt_Arrival_Info *) op_prg_pmo_alloc (pmohandle);
    next_pkt_arrival_ptr->pkt_arrival_time = 0.0;
	next_pkt_arrival_ptr->pkt_size = 0.0;
    next_pkt_arrival_ptr->routed_elem_ptr = OPC_NIL;
	
    FRET (next_pkt_arrival_ptr);
    }

OMSC_EXPORT void
oms_bgutil_distribution_update (OmsT_Dist_Handle* last_used_dist_handle_ptr, OmsT_Bgutil_Pdf pdf_name,
	double new_mean_value, double* last_seen_mean_value_ptr, double variance)
	{
	OmsT_Dist_Handle 	new_dist_handle;
	double				max_value, min_value;
	double				shape, location;
	
	/** Function to load distributions for packet inter-arrivals	**/
	/** and packet size on arrival of a new tracer packet. Tracer	**/
	/** packets bring in [PDF name : mean : variance] information.	**/
	/** 	1. PDF names remain constant for a flow in a simulation	**/
	/**		2. New distribution will be loaded if new mean value is	**/
	/**			different from previous mean value.					**/	
	FIN (oms_bgutil_distribution_update (<args>));
	
	if (*last_used_dist_handle_ptr != OPC_NIL)
		{
		/* If we have a distribution loaded already for pkt_ia_time or pkt_size,*/
		/* first check whether we can use the previous distribution handle for	*/
		/* another outcome.	We can do this, if the mean is the same (or, for 	*/
		/* simulation efficiency purposes, in the vicinity of the previous		*/
		/* value. By default the vicinity is defined as -+ 1%).					*/
		if (fabs (*last_seen_mean_value_ptr - new_mean_value) <
			*last_seen_mean_value_ptr * OMSC_BGUTIL_DIST_MEAN_TRHOLD)
			{
			/* we have a "hit". Do nothing */
			FOUT;
			}
		}
	
	/* Certain distributions take two arguments. Second argument	*/
	/* is either minimum value or variance of the mean. Min value 	*/
	/* is stored in the variance attribute.							*/
	min_value = variance;
	
	/* Load new distribution with new mean values */
	switch (pdf_name)
		{
		case OmsC_Bgutil_Constant:
			{
			/* We model constant bgutil job interarrival times. Return the	*/
			/* the mean.													*/
			new_dist_handle = oms_dist_load ("constant", new_mean_value, 0);
			break;
			}
		case OmsC_Bgutil_Exponential:
			{
			/* Since we know the mean value, there is no more parameters to	*/
			/* compute. Load the exponential distribution.					*/
			new_dist_handle = oms_dist_load ("exponential", new_mean_value, 0);
			break;
			}
		case OmsC_Bgutil_Uniform:
			{
			/* In case of uniform, we can compute the upper bound by using	*/
			/* the lower bound the mean value, and then load the			*/
			/* distribution. First make sure that the lower bound is not	*/
			/* higher than the mean value.									*/
			if (new_mean_value > min_value)
				{
				max_value = 2 * new_mean_value - min_value;
				new_dist_handle = oms_dist_load ("uniform", min_value, max_value);
				}
			else
				{
				/* User defined minimum interval time is higher than the	*/
				/* mean interarrival time. Switch to constant interarrival	*/
				/* time modeling for the arrival of the current bgutil job.	*/
				new_dist_handle = oms_dist_load ("constant", new_mean_value, 0);
				}
			break;
			}
		case OmsC_Bgutil_Normal:
			{
			/* In case of normal PDF, simply load the distribution since we	*/
			/* known all the parameter values.								*/
			new_dist_handle = oms_dist_load ("normal", new_mean_value, variance);
			break;
			}
		case OmsC_Bgutil_Pareto:
			{
			/* Shape is configured by the user */
			shape = variance;
			
			/* For Pareto, we need to compute the location parameter using	*/
			/* mean and the shape parameter. Ensure that shape is > 1. If	*/
			/* less than 1,  it will lead to a negative location.			*/
			if (shape > 1.0)
				{
				/* Compute the location and load the distribution */
				location =  new_mean_value * (shape - 1.0)/shape; 
				new_dist_handle = oms_dist_load ("pareto", location, shape);
				}
			else
				{
				/* User defined minimum interval time is higher than the	*/
				/* mean interarrival time. Switch to constant interarrival	*/
				/* time modeling for the arrival of the current bgutil job.	*/
				new_dist_handle = oms_dist_load ("constant", new_mean_value, 0);
				}
			break;
			}
		case OmsC_Bgutil_Unknown:
			{
			/* Unknown PDF. Switch to constant interarrival time modeling.	*/
			new_dist_handle = oms_dist_load ("constant", new_mean_value, 0);
			}
		}

	/* Destroy the old distribution handle if exists and store the new one.	*/
	if (*last_used_dist_handle_ptr != OPC_NIL)
		oms_dist_destroy (*last_used_dist_handle_ptr);
	
	*last_used_dist_handle_ptr = new_dist_handle;
	*last_seen_mean_value_ptr  = new_mean_value;
	
	FOUT;
	}
	
OMSC_EXPORT double
oms_bgutil_ia_time_compute_core (OmsT_Dist_Handle dist_ptr)
	{
	double intarrival_time;
	
	/** Function to compute inter-arrival time using given distribution **/
	/** It also ensures to give non-negative values.					**/
	FIN (oms_bgutil_ia_time_compute_core (dist_handle));
	
	intarrival_time = oms_dist_outcome (dist_ptr);
		
	if ((intarrival_time < 0.0) && 
		(OmsI_Bgutil_Negative_Outcomes_from_IA_Pdf == OPC_FALSE))
		{
		/* Report a log stating there are negative values from a 	*/
		/* distribution. This should be reported only once per sim.	*/	
		OmsI_Bgutil_Negative_Outcomes_from_IA_Pdf = OPC_TRUE;
			
		/* Warn the user about negative outcomes from PDFs if ia_time */
		oms_bgutil_nl_negative_outcome_warn (OMSC_BGUTIL_IA_TIME_NEGATIVE);
		}
		
	/* Restrict negative values for outcomes of Pdfs of interarrival time */
	while (intarrival_time < 0.0)
		{
		intarrival_time = oms_dist_outcome (dist_ptr);
		}
		
	FRET (intarrival_time);
	}

	
OMSC_EXPORT double
oms_bgutil_job_interarrival_compute (void* state_ptr, 
	double est_job_arrival_rate, double PRG_ARG_UNUSED(last_job_arrival_time))
	{

	OmsT_Bgutil_Base_Work_Proc_State*	base_proc_state_ptr;
	double								intarrival_time;
	OmsT_Bgutil_Traf_Config_Info*		traf_config_info_ptr;
	
	/** This is a call back function, associated with each qwait handle,	**/
	/** and called each time, when the kernel procedure op_dist_qwait_est()	**/
	/** is called, to return the interarrival time for the next bgutil job.	**/
	/** The function computes this interarrival time based on the PDF used	**/
	/** in modeling the bgutil job arrivals. Instead of loading a new		**/
	/** distribution each time, it uses the previous one for another		**/
	/** outcome, if the mean of the PDF has not changed since then.			**/
	FIN (oms_bgutil_job_interarrival_compute (state_ptr, est_job_arrival_rate, last_job_arrival_time));
	
	/* Cast to a base procedure state ptr.*/ 
	base_proc_state_ptr 	= (OmsT_Bgutil_Base_Work_Proc_State *) state_ptr;
	
	/* Obtain bgutil config information */	
	traf_config_info_ptr	= oms_bgutil_config_info_retrieve ();
	
	/* Load a distribution if not yet done. If already done, check	*/
	/* if we can reuse the distribution or if we have to load new	*/
	/* distribution with newer arguments.							*/											
	oms_bgutil_distribution_update (&base_proc_state_ptr->last_used_ia_dist_ptr,
		traf_config_info_ptr->ia_pdf, 1.0 / est_job_arrival_rate,
		&base_proc_state_ptr->last_seen_ia_time, traf_config_info_ptr->ia_variance);
	
	/* Generate the outcome of distribution */
	intarrival_time = 
		oms_bgutil_ia_time_compute_core (base_proc_state_ptr->last_used_ia_dist_ptr);
	
	FRET (intarrival_time);
	}
				
OMSC_EXPORT double
oms_bgutil_bkg_job_interarrival_compute (void* state_ptr, 
	double est_job_arrival_rate, double PRG_ARG_UNUSED(last_job_arrival_time))
	{
	OmsT_Bkg_Util_Work_Proc_State*	base_proc_state_ptr;
	double							intarrival_time;
	OmsT_Bgutil_Traf_Config_Info*	traf_config_info_ptr;
	
	/** This is a call back function, associated with each qwait handle,	**/
	/** and called each time, when the kernel procedure op_dist_qwait_est()	**/
	/** is called, to return the interarrival time for the next bgutil job.	**/
	/** The function computes this interarrival time based on the PDF used	**/
	/** in modeling the bgutil job arrivals. Instead of loading a new		**/
	/** distribution each time, it uses the previous one for another		**/
	/** outcome, if the mean of the PDF has not changed since then.			**/
	FIN (oms_bgutil_bkg_job_interarrival_compute (state_ptr, est_job_arrival_rate, last_job_arrival_time));

	/* Cast to a base procedure state ptr.	*/ 
	base_proc_state_ptr = (OmsT_Bkg_Util_Work_Proc_State *) state_ptr;
	
	/* Obtain bgutil config information */	
	traf_config_info_ptr = oms_bgutil_config_info_retrieve ();
	
	/* Load a distribution if not yet done. If already done, check	*/
	/* if we can reuse the distribution or if we have to load new	*/
	/* distribution with newer arguments.							*/											
	oms_bgutil_distribution_update (&base_proc_state_ptr->last_used_ia_dist_ptr,
		traf_config_info_ptr->ia_pdf, 1.0 / est_job_arrival_rate,
		&base_proc_state_ptr->last_seen_ia_time, traf_config_info_ptr->ia_variance);
	
	/* Generate the outcome of distribution */
	intarrival_time = 
		oms_bgutil_ia_time_compute_core (base_proc_state_ptr->last_used_ia_dist_ptr);

	FRET (intarrival_time);

	}

static void
oms_bgutil_service_time_dist_update (OmsT_Bgutil_Base_Work_Proc_State* base_proc_state_ptr)
	{
	double							mean_service_time;
	double							min_service_time, max_service_time, shape;
	double							service_time_variance;
	OmsT_Dist_Handle				new_dist_ptr;
	OmsT_Bgutil_Traf_Config_Info*	traf_config_info_ptr;
	
	/** This function updates the distribution to be used to generate		**/
	/** random service times by the call back function						**/
	/** oms_bgutil_single_job_work_constant(). The distributions are loaded	**/
	/** based on the PDF used in modeling the bgutil packet sizes.			**/
	FIN (oms_bgutil_service_time_dist_update (base_proc_state_ptr));

	/* Obtain bgutil config information */
	traf_config_info_ptr = oms_bgutil_config_info_retrieve ();
	
	/* Store the mean and minimum service times into local variables for	*/
	/* quick access during the computations.								*/
	mean_service_time = base_proc_state_ptr->est_job_work_mean;
	min_service_time = traf_config_info_ptr->pk_min / base_proc_state_ptr->processing_rate;

	/* Based on the PDF used in modeling bgutil packet sizes, load a		*/
	/* distribution to be used to generate random service times.			*/
	switch (traf_config_info_ptr->pk_pdf)
		{
		case OmsC_Bgutil_Constant:
			{
			/* We model constant bgutil packet sizes. Load the distribution.*/
			new_dist_ptr = oms_dist_load ("constant", mean_service_time, 0);
			break;
			}
		case OmsC_Bgutil_Exponential:
			{
			/* Since we know the mean value, there is no more parameters to	*/
			/* compute. Load the exponential distribution.					*/
			new_dist_ptr = oms_dist_load ("exponential", mean_service_time, 0);
			break;
			}
		case OmsC_Bgutil_Uniform:
			{
			/* In case of uniform, we can compute the upper bound by using	*/
			/* the lower bound the mean value, and then load the			*/
			/* distribution. First make sure that the lower bound is not	*/
			/* higher than the mean value.									*/
			if (mean_service_time > min_service_time)
				{
				max_service_time = 2 * mean_service_time - min_service_time;
				new_dist_ptr = oms_dist_load ("uniform", 
					min_service_time, max_service_time);
				}
			else
				{
				/* User defined minimum packet service time is higher than	*/
				/* the mean service time. Switch to constant service time	*/
				/* modeling for the service of the current bgutil job.		*/
				new_dist_ptr = oms_dist_load ("constant", mean_service_time, 0);
				}
			break;
			}
		case OmsC_Bgutil_Normal:
			{
			/* In case of normal PDF, simply load the distribution since we	*/
			/* known all the parameter values.								*/
			service_time_variance = traf_config_info_ptr->pk_variance /
			    pow (base_proc_state_ptr->processing_rate, 2);
			new_dist_ptr = oms_dist_load ("normal", 
				mean_service_time, service_time_variance);
			break;
			}
		case OmsC_Bgutil_Pareto:
			{
			/* Minimum packet size is considered to be the location parameter*/
			
            /* For Pareto, we need to compute the shape parameter using     */
            /* mean and the location parameter (= min. value). First make   */
            /* sure that mean value is higher than minimum value.           */
            if (mean_service_time > min_service_time)
                {
                /* Compute the shape parameter and load the distribution.   */
                shape = mean_service_time / (mean_service_time - min_service_time);
                new_dist_ptr = oms_dist_load ("pareto", min_service_time, shape);
                }
            else
                {
                /* User defined minimum packet service time is higher than  */
                /* the mean service time. Switch to constant service time   */
                /* modeling for the service of the current bgutil job.      */
                new_dist_ptr = oms_dist_load ("constant", mean_service_time, 0);
                }
            break;
			}
		case OmsC_Bgutil_Unknown:
			{
			/* Unknown PDF. Switch to constant interarrival time modeling.	*/
			new_dist_ptr = oms_dist_load ("constant", mean_service_time, 0);
			break;
			}
		}

	/* Destroy the old distribution handle if exists and store the new one.	*/
	if (base_proc_state_ptr->service_time_dist_ptr != OPC_NIL)
		oms_dist_destroy (base_proc_state_ptr->service_time_dist_ptr);
	base_proc_state_ptr->service_time_dist_ptr = new_dist_ptr;

	/* Store the current mean service time. If it does not change for the	*/
	/* next service time generation we can reuse the currently loaded		*/
	/* distribution for another outcome.									*/
	base_proc_state_ptr->service_time_dist_mean = mean_service_time;
	
	FOUT;
	}


OMSC_EXPORT void
oms_bgutil_pk_size_dist_update (OmsT_Bgutil_Base_Work_Proc_State* base_proc_state_ptr,
		double mean_pk_size)
	{
	OmsT_Bgutil_Traf_Config_Info*	traf_config_info_ptr;	
	
	/** This function updates the distribution to be used to generate		**/
	/** random packet sizes by the call back function						**/
	/** The distributions are loaded based on the PDF used in modeling 		**/
	/** the bgutil packet sizes.											**/
	FIN (oms_bgutil_pk_size_dist_update (base_proc_state_ptr));

	/* Obtain bgutil config information */
	traf_config_info_ptr = oms_bgutil_config_info_retrieve ();
	
	/* Load a distribution if not yet done. If already done, check	*/
	/* if we can reuse the distribution or if we have to load new	*/
	/* distribution with newer arguments.							*/											
	oms_bgutil_distribution_update (&base_proc_state_ptr->last_seen_pk_size_dist_ptr,
		traf_config_info_ptr->pk_pdf, mean_pk_size, &base_proc_state_ptr->last_seen_pk_size, 
		traf_config_info_ptr->pk_variance);
	
	FOUT;
	}

OMSC_EXPORT int
oms_bgutil_pk_size_compute (OmsT_Dist_Handle dist_ptr)
	{	
	double bits_per_packet;
	int	   bits_per_packet_int;
	
	/** Generates an outcome for the specified PDF of packet size.	**/
	/** It also checks for negativity of the values.				**/
	FIN (oms_bgutil_pk_size_compute (Distribution* dist_ptr));
	
	bits_per_packet = oms_dist_outcome (dist_ptr);
	
	if ((bits_per_packet < 0.0) && 
		(OmsI_Bgutil_Negative_Outcomes_from_PK_Size_Pdf == OPC_FALSE))
		{
		/* Report a log stating there are negative values from a 	*/
		/* distribution. This should be reported only once per sim.	*/	
		OmsI_Bgutil_Negative_Outcomes_from_PK_Size_Pdf = OPC_TRUE;
			
		/* Warn the user about negative outcomes from PDFs */
		oms_bgutil_nl_negative_outcome_warn (OMSC_BGUTIL_PK_SIZE_NEGATIVE);
		}
		
	/* Restrict negative values for outcomes of Pdfs of packet size */
	while (bits_per_packet < 0.0)
		bits_per_packet = oms_dist_outcome (dist_ptr);
	
	/* Rounding fractional outcomes to the next highest integer */
	bits_per_packet_int = (int) (ceil (bits_per_packet));
	
	if ((bits_per_packet_int % 8) != 0)
		{
		/* Rounding numbers to multiple of 8 */
		bits_per_packet_int = ((int)(bits_per_packet/8) + 1)  * 8;
		}
	
	FRET (bits_per_packet_int);
	}
	
	
static double
oms_bgutil_long_interval_work_in_queue (void * state_ptr, 
	double start_time, double end_time, double start_work_in_q)
	{
	OmsT_Bgutil_Base_Work_Proc_State*	base_proc_state_ptr;
	OmsT_Bgutil_Router_Work_Proc_State* router_proc_state_ptr;
	OmsT_Bgutil_Link_Work_Proc_State* 	link_proc_state_ptr;
	int									intrvl_index;
	double								spec_utilization;
	double								background_work_in_q;
	double								backdate_time;
	double								backdate_start_time;
	double								backdate_end_time;
	int									num_stat_updates;
	double								segment_duration;
	double								segment_utilization;
	Objid								tx_ch_objid;
	double								tx_drate;
	double								est_job_work_mean;
	double								busy_duration;
	double								num_bits;
	double								num_pks;
	double								spec_routed_utilization;
	double								spec_static_utilization;
	OmsT_Bgutil_Static_State*			bgutil_static_state_ptr;
	int 								index;
	int									index_max;
	OmsT_Bgutil_Static_Elem* 			static_array;	
	double								full_util_start_time, full_util_end_time;
	Boolean								do_full_utilization_interval;
	char								msg0[512];
	
	/** This procedure is a call back called by the op_dist_qwait_est () KP. **/
	/** The KP will call this procedure if the background utilization 		 **/
	/** estimation interval is greater than a paramaterized number of 		 **/
	/** estimation packet interarrival times. This procedure is responsible  **/
	/** for returning the amount of background utilization work to arrive 	 **/
	/** between start_time and end_time.  start_work_in_q is the total work  **/
	/** is secs (estimation work and explicitly modeled work) at start_time. **/
    /** state_ptr is client defined and is passed into op_dist_qwait_est (). **/
	/** This procedure assumes that the est_job_work_mean element of the 	 **/
	/** state_ptr struct has been set to a non-zero value.					 **/
	FIN (oms_bgutil_long_interval_work_in_queue (state_ptr, start_time, end_time, start_work_in_q));

	/* Cast to a base procedure state ptr. */ 
	base_proc_state_ptr = (OmsT_Bgutil_Base_Work_Proc_State *) state_ptr;

	switch (base_proc_state_ptr->bgutil_objtype)
		{
		case OmsC_Bgutil_Objtype_Router:
			{
			/* Cast to a router_proc_state_ptr. */
			router_proc_state_ptr  = (OmsT_Bgutil_Router_Work_Proc_State *) base_proc_state_ptr;

			/* Get the specified routed utilization. */
			spec_utilization = router_proc_state_ptr->base_state.routed_background_utilization;
			
			/* Report a warning if the utilization can cause unstable queueing. */
			if (spec_utilization >= 1.0)
				{
				if (OmsI_Bgutil_Results_Logs_Reported < OmsI_Bgutil_Results_Log_Limit &&
					router_proc_state_ptr->base_state.reported_capping_bgutil == OPC_FALSE)
					{
					/* Report a simulation log. */
					oms_bgutil_nl_cap_router_bgutil (spec_utilization);

					/* Because the oms bgutil notification log functions 	*/
					/* perform expensive operations, keep track externally 	*/
					/* of how many times they are called.					*/
					OmsI_Bgutil_Results_Logs_Reported++;

					/* Don't report again for this object. */
					router_proc_state_ptr->base_state.reported_capping_bgutil = OPC_TRUE;
					}
				else if (OmsI_Bgutil_Results_Logs_Reported == OmsI_Bgutil_Results_Log_Limit)
					{
					/* Because the oms bgutil notification log functions 	*/
					/* perform expensive operations, we keep track here of 	*/
					/* how many times they are called. Report that this is 	*/
					/* the last time a log will be reported.				*/
					oms_bgutil_nl_cap_end ();

					OmsI_Bgutil_Results_Logs_Reported++;
					}
				}

			/* Calculate the estimated background work in the				*/
			/* queue at end_time.											*/
			/* For routers, the processing time for a packet is constant, 	*/
			/* so we will set use_gg1 to OPC_FALSE.							*/
			background_work_in_q =  oms_bgutil_long_interval_bgutil_work_calc (start_time,
				end_time, start_work_in_q, spec_utilization,
				router_proc_state_ptr->base_state.est_job_work_mean,
				0.0, OPC_FALSE);

			/* If we are dealing with finite storage, make sure the 	*/
			/* background info fits.									*/
			if (router_proc_state_ptr->buffer_space != OMSC_BGUTIL_NO_MEMORY_BOUNDS)
				{
				double	count;

				/* Start with a duration */
				count = background_work_in_q;
				/* Get a number of packets based on the average time per pkt */
			   	count /= router_proc_state_ptr->base_state.est_job_work_mean;
				/* Finally get the number of bytes based on avg size */
				count *= router_proc_state_ptr->avg_bytes_per_packet;

				if (count > router_proc_state_ptr->buffer_space)
					{
					router_proc_state_ptr->dropped_packets = 
						(count - router_proc_state_ptr->buffer_space) / 
						router_proc_state_ptr->avg_bytes_per_packet;
					/* Reverse operation */
					count = router_proc_state_ptr->buffer_space;
					count /= router_proc_state_ptr->avg_bytes_per_packet;
					count *= router_proc_state_ptr->base_state.est_job_work_mean;
					background_work_in_q = count;
					}
				}

			break;
			}

		case OmsC_Bgutil_Objtype_Link:
			{
			OmsT_Pipeline_Channel_State*		chan_state_ptr;	

			/* Cast to a link_proc_state_ptr. */
			link_proc_state_ptr = (OmsT_Bgutil_Link_Work_Proc_State *) base_proc_state_ptr;
			/* Get pointer to the pipeline channel state, if it exists */
			chan_state_ptr = (OmsT_Pipeline_Channel_State*) op_ima_obj_state_get (link_proc_state_ptr->tx_ch_objid);
			
			/* Get a local copy of the bgutil_static_state_ptr. */
			bgutil_static_state_ptr = link_proc_state_ptr->bgutil_static_state_ptr;
			
			/* Get the specified routed utilization. */
			spec_routed_utilization = link_proc_state_ptr->base_state.routed_background_utilization;
			
			/* We first need to determine the amount of work that will be 	*/
			/* in the queue at the end of this interval (end_time).			*/
			/* For the static utilization, we will use a weighted average 	*/
			/* of the static utilization over the entire interval.			*/
			spec_static_utilization = 
				oms_bgutil_static_utilization_weighted_av_get (bgutil_static_state_ptr, 
					start_time, end_time, &index);
			
			/* Add together the routed and the static utilizations and 	*/
			/* make sure it is a legal value.							*/
			spec_utilization = spec_routed_utilization + spec_static_utilization;

			if (OPC_TRUE == ltrace_peakinfo_active)
				{

				sprintf(msg0,
					"oms_bgutil_long_interval_work_in_queue (): calling link_report_peak_info_update: tx_ch_objid = %d, start time = %f, end time = %f",
					link_proc_state_ptr->tx_ch_objid, start_time, end_time);	  
				op_prg_odb_print_major (msg0, OPC_NIL);
				}
			/* Record peak usage information on this link, if necessary.	*/
			oms_bgutil_link_report_peak_info_update (chan_state_ptr, start_time, end_time);	  

			/* Report a warning if the utilzation can cause unstable queueing.*/
			if (spec_utilization >= 1.0)
				{
				if (OmsI_Bgutil_Results_Logs_Reported < OmsI_Bgutil_Results_Log_Limit &&
					link_proc_state_ptr->base_state.reported_capping_bgutil == OPC_FALSE)
					{
					/* Report a simulation log. */
					oms_bgutil_nl_cap_link_bgutil (link_proc_state_ptr->tx_ch_objid, spec_utilization);
					
					/* Because the oms bgutil notification log functions	*/
				    /* perform expensive operations, keep track externally	*/
				    /* of how many times they are called.					*/
					OmsI_Bgutil_Results_Logs_Reported++;

					/* Don't report again for this object.	*/
					link_proc_state_ptr->base_state.reported_capping_bgutil = OPC_TRUE;
					}
				else if (OmsI_Bgutil_Results_Logs_Reported == OmsI_Bgutil_Results_Log_Limit)
					{
					/* Because the oms bgutil notification log functions	*/
				    /* perform expensive operations, we keep track here of	*/
				    /* how many times they are called. Report that this is 	*/
					/* the last time a log will be reported.				*/
					oms_bgutil_nl_cap_end ();
					
					OmsI_Bgutil_Results_Logs_Reported++;
					}
				}

			/* Calculate the estimated background work in the	*/
			/* queue at end_time.								*/
			background_work_in_q = oms_bgutil_long_interval_bgutil_work_calc (start_time,
				end_time, start_work_in_q, spec_utilization,
				link_proc_state_ptr->base_state.est_job_work_mean,
				link_proc_state_ptr->base_state.processing_rate,
				link_proc_state_ptr->base_state.use_mm1);

			/* Save vaules we are going to use for stat updates. */
			tx_ch_objid = link_proc_state_ptr->tx_ch_objid;
			tx_drate = link_proc_state_ptr->base_state.processing_rate;
			est_job_work_mean = link_proc_state_ptr->base_state.est_job_work_mean;
			if (bgutil_static_state_ptr != OPC_NIL)
				{
				index = bgutil_static_state_ptr->cur_index;
				index_max = bgutil_static_state_ptr->index_max;
				static_array = bgutil_static_state_ptr->array;
				}
			 else
 		        {
				index = 0;
		        index_max = -1;
		        static_array = OPC_NIL;
		        }
			
			/* Now do a backdating of link statistics for this interval. 	*/
			/* We are responsible here for updating the link statistics 	*/
			/* starting at the time the transmitter goes idle after 		*/
			/* the start_work_in_q until the the end of processing the		*/
			/* new background_work_in_q.									*/
			/* Determine what case we are in.								*/
			if (start_time + start_work_in_q >= end_time)
				{
				/* The new background work will queued up after  the 		*/
				/* initial work in the q. The link will be fully utilized	*/
				/* from the end of the processing of the intial work to 	*/
				/* the end of processing the background_work_in_q.			*/
				
				/* Do 1.0 utilization for the following interval.			*/
				do_full_utilization_interval = OPC_TRUE;
				full_util_start_time = start_time + start_work_in_q;
				full_util_end_time = start_time + start_work_in_q + background_work_in_q;
				}
			else if (spec_utilization >= 1.0)
				{
				/* The new background work will queued up after  the 		*/
				/* initial work in the q. The link will be fully utilized	*/
				/* from the end of the processing of the intial work to 	*/
				/* the end of processing the background_work_in_q.			*/
				
				/* Do 1.0 utilization for the following interval.			*/
				do_full_utilization_interval = OPC_TRUE;
				full_util_start_time = start_time + start_work_in_q;
				full_util_end_time = end_time + background_work_in_q;
				}
			else
				{
				/* This does not cover the interval we are responsible		*/
				/* for updating statistics.									*/
				do_full_utilization_interval = OPC_FALSE;
				}
			
			if (do_full_utilization_interval == OPC_TRUE)
				{
				if (full_util_end_time < full_util_start_time)
					{
					/* ### investigate this case (happends at end sim). */
					}
				
				/* Convert to total bits and total packets. */
				num_bits = tx_drate * (full_util_end_time - full_util_start_time);
				
				if (est_job_work_mean == 0.0)
					{
					num_pks = 0.0;
					}
				else
					{
					num_pks = (full_util_end_time - full_util_start_time) / est_job_work_mean;
					}
				
				/* Update the builtin link stats. */
				op_ima_obj_event_notify (tx_ch_objid,
					OPC_IMA_PTTXCH_EVENT_PK_DEQUEUE,
					full_util_start_time,
					full_util_end_time, 
					num_bits,
					num_pks);
				
				/* Record the time of the last stat update. */
				link_proc_state_ptr->last_stat_update_time = full_util_end_time;

				/* We are done and can return the background utilization work in the q.  */
				FRET (background_work_in_q);
				}

			/* Otherwise, update the link stats for the rest of the interval. */
			/* We are going to divide this interval into segments and 		  */
			/* do a statistic update for each segment.						  */
			/* Stats updated are bit thruput, pk thruput, and utilization.    */

			/* We will start backdating at the time the transmitter went idle.*/
			backdate_start_time = start_time + start_work_in_q;
			
			/* We will end backdating at the time the transmitter would go idle 	*/
			/* after transmitting the work in the queue that we calucluated above.	*/
			backdate_end_time = end_time + background_work_in_q;
			
			/* Determine how many stat updates we have since our last stat update. 	*/
			num_stat_updates = oms_bgutil_num_updates_get (backdate_end_time - backdate_start_time);
			
			/* We divide the entire period into num_stat_updates segments	*/
		    /* which will each contain one duty cycle where we set the		*/ 
			/* utilization first to 1.0 and then to 0.0.					*/
			segment_duration = (backdate_end_time - backdate_start_time) / num_stat_updates; 
			
			if (segment_duration > 0)
				{
				/* Prepare for the loop. */
				backdate_time = backdate_start_time;
				
				/* Loop.  One duty cycle per interval. */
				for (intrvl_index = 0; intrvl_index < num_stat_updates; intrvl_index++)
					{
					
					if (index_max < 0)
						{
						/* No static utilzation specified. */
						spec_static_utilization = 0.0;
						}
					else
						{
						/* Get the static background utilization which is valid over this interval. */
						if (static_array [index].time <= start_time &&
							(index_max == index ||
							 static_array [index + 1].time > end_time)) 
							{
							/* We don't straddle any changes in the static utilization. */
							spec_static_utilization = static_array [index].utilization;
							}
						else
							{
							/* Get a weighted average of the different static utilization. */
							spec_static_utilization = oms_bgutil_static_utilization_weighted_av_get (bgutil_static_state_ptr, 
								backdate_time, backdate_time + segment_duration, &index);
							}
						}
					
					/* Calculate the total specified utilization for this duty cycle. */
					spec_utilization = spec_static_utilization + spec_routed_utilization;
					
					if (spec_utilization == 0.0)
						{
						/* Continue with the next interation of the loop. */
						/* Move forward to the next segment. */
						backdate_time += segment_duration;
						
						continue;
						}
					
					/* Cap the utilization.  This value of the utilization	*/
				    /* is only used for the updating the stats (i.e. it is 	*/
					/* not used to calculate the work in the q), so we don't*/
				    /* bother reporting a simulation log here.				*/
					if (spec_utilization > 1.0)
						spec_utilization = 1.0;
					
					/* Each segment will have its own utilization based 	*/
					/* on the specified utilization.						*/
					segment_utilization = oms_bgutil_dist_uniform_utilization (spec_utilization, OMSC_BGUTIL_DIST_FACTOR);
					
					/* Each segment should be busy for the segment length 	*/
					/* multiplied by the utilization of that segment.		*/
					busy_duration = segment_duration * segment_utilization;
					
					num_bits = tx_drate * busy_duration;

					if (est_job_work_mean == 0.0)
						{
						num_pks = 0.0;
						}
					else
						{
						num_pks = busy_duration / est_job_work_mean;
						}

					op_ima_obj_event_notify (tx_ch_objid,
						OPC_IMA_PTTXCH_EVENT_PK_DEQUEUE,
						backdate_time,
						backdate_time + busy_duration,
						num_bits,
						num_pks);

					/* Move forward to the next segment. */
					backdate_time += segment_duration;
					}	
				
				/* Record the time of the last stat update. */
				link_proc_state_ptr->last_stat_update_time = backdate_end_time;
				}

			break;
			}
		default:
			break;
		}

	FRET (background_work_in_q)
	}

OMSC_EXPORT double
oms_bgutil_long_interval_bgutil_work_calc (double start_time,
	double end_time,
	double start_work_in_q,
	double spec_utilization,
	double est_job_work_mean,
	double service_rate,
	Boolean use_gg1)
	{
	double mean_job_interarrival;
	double est_length;
	double lin_q_size,sqrt_q_size,steady_state_q_size;
	double background_work_in_q;
	double serv_var = 0.0;
	double ia_var = 0.0;
	int case_num = -1;
	OmsT_Bgutil_Traf_Config_Info*	traf_config_info_ptr;	
	
	/** This provides the core funtionality of oms_bgutil_long_interval_work_in_queue 	**/
	/** This procedure is responsible for returning the 					**/
	/** amount of background utilization work to arrive between start_time 	**/
	/** and	end_time.  start_work_in_q is the total work is secs (estimation**/
    /** work and explicitly modeled work) at start_time.					**/
	/** This procedure uses and returns mean values because over the long 	**/
	/** interval mean values are somewhat appropriate, and because the 		**/
	/** op_dist_qwait_est () KP	will provide more a more precise estimation **/
	/** of variance in its more detailed short interval estimation mode 	**/
	/** (which immediately follows the long inteval estimation).			**/
	FIN (oms_bgutil_long_interval_bgutil_work_calc (start_time, end_time, start_work_in_q, ...));

	/* Obtain bgutil config information */
	traf_config_info_ptr = oms_bgutil_config_info_retrieve ();
	
	/** There are several cases to be handled, each with a different 		**/
	/** technique for calculating the background work in the q.  We will 	**/
	/** use min or max to insure there are no discontinuties between cases.	**/
	/** If the estimation invterval is shorter than the time to service the **/
	/** start_work_in_q:													**/
	/**  1) no background work arrival over this inverval will be serviced.	**/
	/** Otherwise, if utilization >= 1										**/
	/**  2) if utilization >> 1, the background work grows linearly.		**/
	/**  3) if utilization ~= 1, the background work grows w/ the square 	**/
	/** 	root of arrivals. **/
	/** Otherwise, utilization < 1.											**/
	/**  4) otherwise, the mean queue size can grow but not reach the 		**/
	/** 	steady state mean												**/
	/**  5) or the mean queue size can reach steady state.					**/
	/**  6) the preexsting work in the queue can dominate.					**/

	if (spec_utilization == 0 || est_job_work_mean == 0)
		{
		/* No background work will be generated. */
		FRET (0);
		}

	/* Determine the length of the estimation interval. */
	est_length = end_time - start_time;

	/* Determine the mean job interval time. */
	mean_job_interarrival = est_job_work_mean / spec_utilization;
	
	if (start_work_in_q >= est_length)
		{
		/* Case 1).															*/
		/* No background work arriving in this interval will be serviced 	*/
		/* because the start_work_in_q will not be done servicing at end_time.*/
		/* Therefore, the background_work_in_q at end_time will be all the	*/
		/* background work which arrives during this interval.				*/
		background_work_in_q = spec_utilization * est_length;
		case_num = 1;
		}
	else
		{
		/* start_work_in_q < est_length.									*/
		/* At least some background work will be serviced.					*/
		if (spec_utilization >= 1.0)
			{
			/* Large utilizations will cause the queue size to grow linearly.*/
			/* Utilzations near 1.0 cause the queue size to grow w/ the sqrt*/
			/* of the number of expected arrivals. Compute the q size using	*/
			/* both techiques, then use the maximum of those 2 values. The	*/
			/* max value will be from the linear technique for large 		*/
			/* utilzations, and from the sqrt technique for values near 1.0.*/

			/* Calc for the linear technique. spec_utilization * est_length */
			/* is the background work arriving over the interval. 			*/
			/* est_length - start_work_in_q is the background work serviced	*/
			/* after the start_work_in_q has been serviced. Organize the	*/
			/* computation based on: (a * b) - (b - c) = b * (a - 1) + c.	*/ 
			lin_q_size = (est_length * (spec_utilization - 1.0)) + start_work_in_q; 

			/* Calc for the sqrt technique.  spec_utilization * start_work_in_q*/
			/* is the background work which arrives while start_work_in_q is  */
			/* being serviced.  At time start_time + start_work_in_q, only	  */
			/* background work is in the q.  We then grow according to the 	  */
			/* sqrt	of (est_length - start_work_in_q) /mean_job_interarrival),*/
			/* which is the number of arrivals after we've grown linearly.	  */
			/* We could continue to grow linearly for a longer period of time,*/
			/* but if this is too conservative of an estimate, it's ok because*/
			/* the lin_q_size will dominate.								  */
			sqrt_q_size = (spec_utilization * start_work_in_q) +
				(est_job_work_mean * sqrt ((est_length - start_work_in_q) / mean_job_interarrival));

			/* Determine what case we are in and take the max. */
			if (lin_q_size > sqrt_q_size)
				{
				/* Case 2). */
				background_work_in_q = lin_q_size;
				case_num = 2;
				}
			else
				{
				/* Case 3). */
				background_work_in_q = sqrt_q_size;
				case_num = 3;
				}
			}
		else
			{
			/* start_work_in_q < est_length.								*/
			/* spec_utilization < 1.										*/ 
			/* The dominating effect may be the preexisting work, or the	*/
			/* queue may be approaching a steady state mean according to the*/
			/* sqrt of the number of arrivals, or enough interval may be long*/
			/* enough so that the steady state mean is appropriate.			*/
			/* Calculuate the background q size for each technique, then use*/
			/* the relative values to determine what case we are in.		*/

			/* If the preexisting work dominates, the server will always be	*/
			/* busy, and the background work will first grow then shrink	*/
			/* linearly.  The formula is the same as above for lin_q_size.	*/
			/* lin_q_size might have a negative value if the preexisting 	*/
			/* does not dominate. (this is ok, and will be handeled below).	*/
			/* Organize the	computation based on: 							*/
			/* (a * b) - (b - c) = b * (a - 1) + c.							*/
			lin_q_size = (est_length * (spec_utilization - 1.0)) + start_work_in_q;

			/* Determine the steady state q size given this utilization.	*/
			/* This ignores the start_work_in_q.							*/
			if (use_gg1 == OPC_FALSE)
				{
				/* We have a G/D/1 system, which has a constant service time*/
				/* (this is typical in router models where the service time */
				/* is determined from forwarding rate). Hence, use the G/D/1*/
				/* steady state queue size equations. Check the type of 	*/
				/* packet interarrivals to figure out "G".					*/
				if (traf_config_info_ptr->ia_pdf == OmsC_Bgutil_Exponential)
					{
					/* We are using a M/D/1 model.							*/
					steady_state_q_size = est_job_work_mean * (spec_utilization / (2.0 * (1.0 - spec_utilization)));
					}
				else if (traf_config_info_ptr->ia_pdf == OmsC_Bgutil_Constant)
					{
					/* We have a D/D/1 model. Since utilization is less 	*/
					/* than 1 the steady state queue size will be zero.		*/
					steady_state_q_size = 0.0;
					}
				else
					{
					/* We have a G/D/1 system, where G is not representing	*/
					/* constant or exponential arrivals. Hence we can 		*/
					/* consider	the system as a G/G/1 system with 0.0 		*/
					/* variance of service time, and compute the upper bound*/
				    /* for the steady state queue size. To do that, first 	*/
					/* determine the variance for bgutil packet arrivals.	*/

					/* First, check whether the variance is simply one of 	*/
					/* the input parameters of G (e.g. normal distribution).*/
					if (traf_config_info_ptr->ia_variance >= 0.0)
						ia_var = traf_config_info_ptr->ia_variance;

					else
						{
						/* We need to compute the variance using the current*/
						/* mean interarrival time and the parameters of the */
						/* distribution.									*/
						ia_var = oms_bgutil_variance_compute (traf_config_info_ptr->ia_pdf, mean_job_interarrival,
							traf_config_info_ptr->ia_min);
						}

					/* Compute the upper bound for queue waiting time in 	*/
					/* this G/D/1 system.									*/
					steady_state_q_size = ia_var / (mean_job_interarrival * 2.0 * (1.0 - spec_utilization));
					}
				}
			else
				{
				/* We have a G/G/1 system. First check whether we have 	*/
				/* a M/G/1 system.										*/
				if (traf_config_info_ptr->ia_pdf == OmsC_Bgutil_Exponential)
					{
					/* We are analytically modeling an M/G/1 system. Based	*/
				    /* on mean and variance of G, compute steady state queue*/
				    /* size	of the system using Pollaczek-Khinchin formula. */
					/* This formula requires the variance of the 			*/
					/* distribution. For some distributions, the variance 	*/
					/* can be easily computed by just using mean value. For */
					/* some, it is one of the distributions input parameters*/
				    /* and for other we need to compute the variance based 	*/
					/* on the current mean value and input parameter(s) of 	*/
					/* the distribution.									*/

					/* First check whether we have a simple relation 		*/
					/* between the square of mean and variance.				*/
					if (traf_config_info_ptr->pk_var_over_mean_sq >= 0.0)
						{
						steady_state_q_size = ((est_job_work_mean * est_job_work_mean) * (1.0 + traf_config_info_ptr->pk_var_over_mean_sq)) /
											  (mean_job_interarrival * 2 * (1.0 - spec_utilization));
						}

					/* Second, check whether the variance is simply one of 	*/
					/* the input parameters (e.g. normal distribution).		*/
					else if (traf_config_info_ptr->pk_variance >= 0.0)
						{
						/* Adjust the variance based on the service rate.	*/
						serv_var = traf_config_info_ptr->pk_variance / (service_rate * service_rate);

						/* Compute the mean queue size using the formula.	*/
						steady_state_q_size = ((est_job_work_mean * est_job_work_mean) + serv_var) /
										      (mean_job_interarrival * 2 * (1.0 - spec_utilization));
						}
					else
						{
						/* We need to compute the variance using the current*/
						/* mean service time and the parameters of the 		*/
						/* distribution.									*/
						serv_var = oms_bgutil_variance_compute (traf_config_info_ptr->pk_pdf, est_job_work_mean,
							traf_config_info_ptr->pk_min / service_rate);

						/* Calculate the mean queue size using the computed	*/
						/* variance value.									*/
						steady_state_q_size = ((est_job_work_mean * est_job_work_mean) + serv_var) /
											  (mean_job_interarrival * 2 * (1.0 - spec_utilization));
						}
					}

				else
					{
					/* We have a G/G/1 system where the interarrivals are not*/
					/* exponentially distributed. For such system we can 	 */
					/* compute the upper bound of queue waiting time by	using*/
					/* the formula:											 */
					/*														 */
					/*      mean_intarr_rate * (var_intarr + var_service)	 */
					/* W <= ---------------------------------------------	 */
					/*                  2 * (1 - utilization)				 */
					/* 														 */
					/* Hence, determine the variance for service time and	 */
					/* compute the maximum queue waiting time.				 */
				
					/* First check whether we have a simple relation between */
					/* the square of mean and variance for service times.	 */
					if (traf_config_info_ptr->pk_var_over_mean_sq >= 0.0)
						{
						serv_var = (est_job_work_mean * est_job_work_mean) * traf_config_info_ptr->pk_var_over_mean_sq;
						}

					/* Second, check whether the variance is simply one of  */
					/* the input parameters (e.g. normal distribution).		*/
					else if (traf_config_info_ptr->pk_variance >= 0.0)
						{
						/* Adjust the variance based on the service rate.	*/
						serv_var = traf_config_info_ptr->pk_variance / (service_rate * service_rate);
						}
					else
						{
						/* We need to compute the variance using the current*/
						/* mean service time and the parameters of the 		*/
						/* distribution.									*/
						serv_var = oms_bgutil_variance_compute (traf_config_info_ptr->pk_pdf, est_job_work_mean,
							traf_config_info_ptr->pk_min / service_rate);
						}

					/* Using the same approach determine the interarrival 	*/
					/* time variance of the bgutil packets. First check the	*/
					/* existence of a simple relation between the square of	*/
					/* mean and variance.									*/
					if (traf_config_info_ptr->ia_var_over_mean_sq >= 0.0)
						ia_var = (mean_job_interarrival * mean_job_interarrival) * traf_config_info_ptr->ia_var_over_mean_sq;

					/* Second, check whether the variance is simply one of  */
					/* the input parameters (e.g. normal distribution).		*/
					else if (traf_config_info_ptr->ia_variance >= 0.0)
						ia_var = traf_config_info_ptr->ia_variance;

					else
						{
						/* We need to compute the variance using the current*/
						/* mean interarrival time and the parameters of the */
						/* distribution.									*/
						ia_var = oms_bgutil_variance_compute (traf_config_info_ptr->ia_pdf, mean_job_interarrival,
							traf_config_info_ptr->ia_min);
						}

					/* Compute the upper bound for queue waiting time in */
					/* this G/G/1 system.								 */
					steady_state_q_size = (serv_var + ia_var) / (mean_job_interarrival * 2.0 * (1.0 - spec_utilization));
					}
					
				}
			
			/* Calculate what might be an upper bound on how large the mean q */
			/* size could be given the time it has had to grow.  This is the  */
			/* same formula for the sqrt case above.						  */
			sqrt_q_size = (spec_utilization * start_work_in_q) +
				(est_job_work_mean * sqrt ((est_length - start_work_in_q) / mean_job_interarrival));

			/* We want MAX (lin_q_size, MIN (steady_state_q_size, sqrt_q_size)). */ 
			if (steady_state_q_size >= sqrt_q_size && sqrt_q_size >= lin_q_size)
				{
				/* Case 4).  The initial work in the q does not dominate, but */
				/* there is not enough time in the estimation interval to use */
				/* the steady_state_q_size, so use the q size which is bounded*/
				/* as a functoin of time.									  */
				background_work_in_q = sqrt_q_size;
				case_num = 4;
				}
			else if	(sqrt_q_size >= steady_state_q_size && steady_state_q_size >= lin_q_size)
				{
				/* Case 5). The initial work in the q does not dominate, and */
				/* there is enough time to use the steady_state_q_size.		 */
				background_work_in_q = steady_state_q_size;
				case_num = 5;
				}
			else
				{
				/* Case 6). The initial work in the q dominates.			*/
				background_work_in_q = lin_q_size;
				case_num = 6;
				}
			}
		}

	if (op_prg_odb_ltrace_active ("bgutil_long_int"))
		{
		printf ("case (%d) (%5.3f) background_work_in_q (%6.10f)\n", 
			case_num, op_sim_time (), background_work_in_q);
		}
		
	FRET (background_work_in_q)
	}

static double
oms_bgutil_variance_compute (OmsT_Bgutil_Pdf pdf, double mean_time, double min_time)
	{
	double		variance;
	double		shape, location;
	double		time_diff, shape_minus_one;

	/** This function computes and returns the variance for the given PDF, **/
	/** mean value and minimum value.									   **/
	FIN (oms_bgutil_variance_compute (pdf, mean_time, min_time));

	/* Make sure that minimum service time is not greater than  */
	/* mean service time.										*/
	if (min_time >= mean_time)
		{
		/* The parameters are inconsistent. We assume the correctness of 	*/
		/* mean	service time and switch to constant distribution which has 0*/
		/* variance.														*/
		FRET (0.0);
		}

	/* Depending on the distribution used compute the variance.				*/
	switch (pdf)
		{
		case OmsC_Bgutil_Uniform:
			{
			/* Compute the variance using minimum and mean service times.	*/
			time_diff = mean_time - min_time;
			variance = (time_diff * time_diff) / 3.0;
			break;
			}

		case OmsC_Bgutil_Pareto:
			{
			/* Shape is configured by the user.								*/
			shape = min_time;
			
			/* If shape is less than 2 then variance is not defined for 	*/
			/* Pareto distribution.											*/
			if (shape > 2.0)
				{
				/* Determine the value of location parameter.				*/
				shape_minus_one = shape - 1.0;
				location = mean_time * shape_minus_one / shape;

				variance = (shape * (location * location)) / (shape_minus_one * shape_minus_one * (shape - 2.0));
				}
			else
				{
				/* Variance is not defined. Switch to exponential for		*/
				/* approximation where variance is square of mean.			*/
				variance = mean_time * mean_time; 
				}
			break;
			}
		default:
			{
			/* Unexpected distribution. Set variance to 0.0.				*/
			variance = 0.0;
			}
		}
		
	/* Return the computed variance value.									*/
	FRET (variance);
	}

static void
oms_bgutil_link_stat_external_update (void * PRG_ARG_UNUSED(state_ptr), int link_objid)
	{
	OmsT_Bgutil_Static_State*			bgutil_static_state_ptr = OPC_NIL;
	OmsT_Pipeline_Channel_State*		chan_state_ptr = OPC_NIL;
	double								cur_time;
	int									tx_count;
	int									tx_index;
	Objid								tx_objid;
	Objid								tx_ch_comp_id;
	Objid								node_objid;
	int									tx_ch_count;
	int									tx_ch_index;
	Objid								tx_ch_objid;
	OmsT_Bgutil_Routed_State*			bgutil_routed_state_ptr = OPC_NIL;
	double								routed_utilization;
	double								static_utilization; 
	double								packets_per_sec;
	double								pk_size_std_dev;
	double								tx_drate;
	OmsT_Bgutil_Link_Work_Proc_State* 	pk_work_proc_state_ptr = OPC_NIL;
	EthT_Pipeline_Tx_Ch_Mode			chan_mode = EthC_Unknown_Mode; 
	
	double								dummy;
	int									final_iteration;
	double								update_until_time;
	int									link_ch_count;
	char								txdel_model_str [64];
	int									dummy_int;

	OmsT_Bgutil_Link_Usage_Info			*puip;
	
	/** Update the links at the end of the simulation.						**/
	/** Called at end of simulation for certain link types					**/
	FIN (oms_bgutil_link_stat_external_update (link_objid, state_ptr));
	
	if (OPC_TRUE == ltrace_peakinfo_active)
		{
		op_prg_odb_print_major ("oms_bgutil_link_stat_external_update entered", OPC_NIL);
		}

	cur_time = op_sim_time ();

	tx_count = op_topo_assoc_count (link_objid, OPC_TOPO_ASSOC_IN, OPC_OBJMTYPE_XMIT);

	/* Can be attached to 1 or 2 transmitters. */
	for (tx_index = 0; tx_index < tx_count; tx_index++)
		{
		/* Obtain transmitter objid */
		tx_objid = op_topo_assoc (link_objid, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_PTTX, tx_index);
		
		/* Obtain objid of channel info, as there can be multiple channels on a transmitter */
        op_ima_obj_attr_get (tx_objid, "channel", &tx_ch_comp_id);
		
		/* Obtain node objid from transmitter objid */
		node_objid = op_topo_parent (tx_objid);
		
		/* Find the number of channels on transmitter */
		tx_ch_count = op_topo_child_count (tx_ch_comp_id, OPC_OBJTYPE_PTTXCH);
		
		/* Find the number of channels on the link */
		op_ima_obj_attr_get (link_objid, "channel count", &link_ch_count);
		
		if (link_ch_count < tx_ch_count)
			{
			/* Operate only on connected channels and ignore other channels */
			tx_ch_count = link_ch_count;
			}

		for (tx_ch_index = 0; tx_ch_index < tx_ch_count; tx_ch_index++)
			{
			tx_ch_objid = op_topo_child (tx_ch_comp_id, OPC_OBJTYPE_PTTXCH, tx_ch_index);

			/* Obtain reference to channel state for this transmitter		*/
			/* channel of interest.  If it's null, then we know 			*/
			/* that there no packets traversed the link using this 			*/
			/* transmitter channel. 										*/
			chan_state_ptr = (OmsT_Pipeline_Channel_State*) op_ima_obj_state_get (tx_ch_objid);

			/* If this is the very last bucket, we should do it now.  */
			if (chan_state_ptr != OPC_NIL && chan_state_ptr->peak_usage_info_ptr != OPC_NIL)
				{
				puip = chan_state_ptr->peak_usage_info_ptr;

				/* In case the simulation was prematurely stopped, make the bucket end time accurate. */
				if (puip->current_bucket_end_time < cur_time)
					{
					/* Now process the current bucket, which is not the last */
					oms_bgutil_process_app_bucket (chan_state_ptr, cur_time);
					}
				/* This is necessary because:								*/
				/* 1.  If current bucket is last, then we don't want to		*/
				/* overlap the end of simulation.							*/
				/* 2.  If there are buckets following the current bucket	*/
				/* without explicit traffic, we want to get the flow peak	*/
				/* for all of them.  current_bucket_end_time acts as a		*/
				/* clipping window.											*/
				puip->current_bucket_end_time = cur_time;
				}

			if (chan_state_ptr == OPC_NIL)
				{
				/* If no packets traversed a transmitter, channel state might	*/
				/* not be created. So routed_state and static_state will not	*/
				/* have any information.										*/
				bgutil_static_state_ptr = OPC_NIL;

				op_ima_obj_attr_get (link_objid, "txdel model", txdel_model_str);
				if (!strcmp (txdel_model_str, "eth_hub_txdel_bgutil"))
					{
					/* We still need to determine if the channel mode is one     */
					/* of the two modes for which we will ignore the background  */
					/* load. */
					chan_mode = oms_pipeline_tx_ch_mode_determine (tx_ch_objid); 
				
					if ((chan_mode == EthC_From_Hub) || 
						(chan_mode == EthC_Not_From_Hub_Half_Duplex))
						{
						continue;
						}
					}
				}
			else
				{
				/* Determine from the channel mode of this channel, whether */
				/* we will be recording link statistics. 					*/
				if ((chan_state_ptr->chan_mode == EthC_From_Hub) ||
					(chan_state_ptr->chan_mode == EthC_Not_From_Hub_Half_Duplex))
					{
					continue; 
					}
				
				/* Get the current link bgutil state. If the object state pointer	*/
				/* is OPC_NIL, we need to set up the static utilization. 			*/		
				bgutil_static_state_ptr = chan_state_ptr->static_bgutil_state_ptr;

				if (chan_state_ptr->routed_bgutil_state_ptr != OPC_NIL)
					{
					/* We have had packets cross this channel, so we have state	*/
					/* info we can use to update the the statistics.			*/
					bgutil_routed_state_ptr = chan_state_ptr->routed_bgutil_state_ptr;
					
					/* Use a local varible pointing to our pk_work_proc_state. */	
					pk_work_proc_state_ptr = (OmsT_Bgutil_Link_Work_Proc_State *) 
						bgutil_routed_state_ptr->pk_work_proc_state_ptr;

					/* Get ready to do the background utilization delay 		*/
					/* calculation.												*/	
					/* We do the background utilization delay calculation for 	*/
					/* each segment of time which has a different routed 		*/
					/* background utilization value (we are using a weighted 	*/
					/* average of the static background utilization, which is 	*/
					/* OK for now).												*/
					/* To do this, we loop over each segment, until the 		*/
					/* background utilization table does not have any entries 	*/
					/* which expire before the cur_time (we are doing the 		*/
					/* background utilization delay calculation up until cur_time)*/
					
					/* Get the data rate of this channel. 	*/ 
					op_ima_obj_attr_get (tx_ch_objid, "data rate", &tx_drate);

					do 	
						{
						/* Check to see if the next entry of the background 	*/
						/* utilization table will expire past cur_time 			*/
						/* (the end of simulation).								*/
						if (bgutil_routed_state_ptr->table.expiration_time > cur_time)
							{
							/* The next entry of the background utilization 	*/
							/* table to expire will expire past cur_time, so 	*/
							/* this is our last (and possibly only) segment		*/
							/* of time with a different routed background 		*/
							/* utilization value, so this is our last iteration */
							/* of this loop.									*/
							final_iteration = OPC_TRUE;
									
							/* We want to update the background utlization 		*/
							/* calculation up to the current packet's insertion */
							/* time.											*/
							update_until_time = cur_time;
							
							/* Get the routed utilization.						*/
							routed_utilization = 
								oms_bgutil_routed_table_purge_stale_core (
									update_until_time, tx_drate,
									&bgutil_routed_state_ptr->table,
									&packets_per_sec, &pk_size_std_dev,
									&dummy);
							}
						else
							{
							/* The background utilization table has an entry	*/
							/* which will expire before cur_time (which means 	*/
							/* the background utilization load changes before 	*/
							/* cur_time), so we want to do the background 		*/
							/* utilization delay calculation now just for the 	*/
							/* segment of time which has constant background 	*/
							/* utiliaztion load.  We then have another iteration*/
							/* for the next segment of time that has constant 	*/
							/* background utiliaztion load.						*/
							final_iteration = OPC_FALSE;
							
							/* This segment of time that has constant background*/
							/* utiliaztion load ends at when the next entry in  */
							/* the table expires.								*/
							update_until_time = bgutil_routed_state_ptr->table.expiration_time;
										
							/* Store the previous load information values.  	*/
							/* When we do the background utiliaztion delay 		*/
							/* calculation below, it is for the time up until 	*/
							/* the update_until_time, so we use the background 	*/
							/* utilization load values which are valid over that*/
							/* time interval.									*/
							routed_utilization = bgutil_routed_state_ptr->table.total_utilization;
							packets_per_sec = bgutil_routed_state_ptr->table.total_packets_per_sec;
							pk_size_std_dev = bgutil_routed_state_ptr->table.weighted_pk_size_std_dev;

							/* Now that we have stored the load information, 	*/
							/* purge the entry which expires at 				*/
							/* update_until_time from the table.				*/
							/* NOTE: this has the very important side effect of */
							/* updating the table.expiration_time.  If there are*/
							/* no more entries in the table, the 				*/
							/* table.expiration_time time will be set 			*/
							/* to OPC_DBL_INFINITY.								*/
							oms_bgutil_routed_table_purge_stale_core (update_until_time, tx_drate,
								&bgutil_routed_state_ptr->table, 
								&dummy, &dummy, &dummy);
							}
						
						pk_work_proc_state_ptr->base_state.routed_background_utilization = routed_utilization;
						
						
						/* Calculate the mean job size.   We will use mean job size 	*/
						/* as the size of the background delay packets. 				*/
						/* We will use one of 4 methods to calculate the mean job size. */
					
						/* Method #1: if routed bgutil is present, and there is a       */
						/* a specified average packet size for the static bgutil, we    */
						/* combine the routed bgutil average packet size with the       */
						/* static bgutil packet size in a weighted harmonic average -   */
						/* based on the latter, we estimate the mean job size.          */

						/* Method #2: if there is a specified average packet size for   */
						/* static bgutil, but routed bgutil is not present, then we     */
						/* base the estimation of the mean job size on the specified    */
						/* static bgutil average packet size alone. 					*/
			
						/* Method #3: if routed bgutil is present, but if there is no   */
						/* average specified for static bgutil, then we base the estimation */
						/* for the mean job size on the average packet size for routed  */
						/* bgutil alone. */

						/* Method #4: if no average packet size information is available*/
						/* neither for static nor for routed bgutil, then we base the   */
						/* estimation for the mean job size on a running average of mean*/
						/* job sizes for explicit packets already seen on this link.    */
						
						if ((routed_utilization != 0.0) && (packets_per_sec != 0.0) && 
							(bgutil_static_state_ptr != OPC_NIL) && (bgutil_static_state_ptr->index_max >= 0))
							{
							/* Method #1 */
							
							/* We will consider the time average of the static bgutil packet */
							/* size over the stats backdate interval. The average packet     */
							/* size for the static bgutil load goes into the computation of  */
							/* a mean job size for the transmitter. 						 */
							static_utilization = oms_bgutil_static_utilization_weighted_av_get (bgutil_static_state_ptr,
								pk_work_proc_state_ptr->last_stat_update_time, cur_time, &dummy_int); 
							pk_work_proc_state_ptr->base_state.est_job_work_mean =
								(routed_utilization + static_utilization) / 
								(packets_per_sec + (static_utilization * tx_drate) / bgutil_static_state_ptr->avg_pk_size); 	
							} 
						else if ((bgutil_static_state_ptr != OPC_NIL) && (bgutil_static_state_ptr->index_max >= 0))
							{
							/* Method #2 */
							/* static bgutil information takes precedence */
							pk_work_proc_state_ptr->base_state.est_job_work_mean = bgutil_static_state_ptr->avg_pk_size /tx_drate;
							}
						else if ((routed_utilization != 0.0) && (packets_per_sec != 0.0))
							{
							/* Method #3 */
							pk_work_proc_state_ptr->base_state.est_job_work_mean = routed_utilization / packets_per_sec;
							}
						else
							{ 
							/* Method #4 */
							/* Calculate the mean job size, as a running average of 	*/
							/* job service times (tx_delay).  We will use mean job size */
							/* as the size of the bg delay packets. */
							pk_work_proc_state_ptr->base_state.est_job_work_mean = 
								bgutil_routed_state_ptr->pk_work_accum / bgutil_routed_state_ptr->pk_count;
				
							/* Minimum mean job size is a single bit packet */
							/* to avoid a division by 0. 					*/ 
							if (pk_work_proc_state_ptr->base_state.est_job_work_mean == 0.0)
								{
								pk_work_proc_state_ptr->base_state.est_job_work_mean = 1 / tx_drate;
								}
							}


						/* Check to make sure that we are not updating past the end of sim. 	*/
						if ((pk_work_proc_state_ptr->last_stat_update_time >= cur_time) ||
							(pk_work_proc_state_ptr->last_stat_update_time >= update_until_time))
							{
							/* Our last stat update was past the end of sim (cur_time) or 		*/
							/* the last stat update was beyond the flow expiration time.		*/

							/* No need for any more stat updates, so break out of this loop.	*/
							break;
							}
						else
							{
							/* We want to update this stats.  This function will */
							/* also calulate a residual work in the q, but we 	 */
							/* will ignore that.								 */
							oms_bgutil_long_interval_work_in_queue (pk_work_proc_state_ptr, 
								 pk_work_proc_state_ptr->last_stat_update_time, update_until_time, 0.0);
							}

						} while (final_iteration == OPC_FALSE);
					}
				else
					{
					/* In order to use oms_bgutil_long_interval_work_in_queue 	*/
					/* to do our stat updates, we need to create a 				*/
					/* pk_work_proc_state_ptr which has reasonable values.		*/
					/* This involves making some arbitrary decisions about mean */
					/* packet sizes since we've never had any packets cross 	*/
					/* this channel.											*/

					/* Get the data rate of this channel. 	*/
					op_ima_obj_attr_get (tx_ch_objid, "data rate", &tx_drate);

					/* Create the pk_work_proc_state_ptr and give it some resonable values.	*/
					pk_work_proc_state_ptr = oms_bgutil_link_work_proc_state_create (tx_ch_objid, tx_drate);

					/* No routed utilization. */
					pk_work_proc_state_ptr->base_state.routed_background_utilization = 0.0;

					
					if (bgutil_static_state_ptr == OPC_NIL)
						{
						int * delay_layer_info_ptr;
						
						/* Since the static state pointer has never been set up,  	*/
						/* no packets, crossed this link earlier.					*/
						/* We need to set up the static state pointer.				*/
				
						/* Create and set the delay layer info pointer. */
						delay_layer_info_ptr = (int *) op_prg_mem_alloc (sizeof (int));
						*delay_layer_info_ptr = OmsC_Bgutil_Layer_Link;
						
						/* Obtain the static bgutil information for this link from a global */
						/* database. This call will also modify the delay_layer_info_ptr    */
						/* based on whether there is bgutil aware queuing at higher layers. */ 
						oms_bgutil_global_info_access (node_objid, link_objid,						
							&bgutil_static_state_ptr, &delay_layer_info_ptr);
						}
					
					if (bgutil_static_state_ptr != OPC_NIL)
						{
						/* We need a pointer back to static state pointer. */
						pk_work_proc_state_ptr->bgutil_static_state_ptr = bgutil_static_state_ptr;
						
						pk_work_proc_state_ptr->base_state.est_job_work_mean = bgutil_static_state_ptr->avg_pk_size / tx_drate;
										
						/* We want to update this stats.  This function will also	*/
						/* calculate a residual work in the q, but we will ignore that.*/
						oms_bgutil_long_interval_work_in_queue (pk_work_proc_state_ptr, 
							pk_work_proc_state_ptr->last_stat_update_time, cur_time, 0.0);
						}
					}		
				}
			}
		
		/* Free the memory used for static state, as we are done with it */
		/* Do not free the memory as it is required to					*/
		/* write out link OT reports. Also, since this is the end of 	*/
		/* the simulation, all memory is going to get freed anyway.		*/
		/*
		if (bgutil_static_state_ptr != OPC_NIL)
			{
			op_prg_mem_free (bgutil_static_state_ptr);	
			bgutil_static_state_ptr = OPC_NIL;
			if (chan_state_ptr)
				chan_state_ptr->static_bgutil_state_ptr = OPC_NIL; 
			}
		*/
		/* Free the memory used for routed state as well 				*/
		/* Do not free the memory as it is required to					*/
		/* write out link OT reports. Also, since this is the end of 	*/
		/* the simulation, all memory is going to get freed anyway.		*/
		/*
		if (bgutil_routed_state_ptr != OPC_NIL)
			{
			op_prg_mem_free (bgutil_routed_state_ptr);
			bgutil_routed_state_ptr = OPC_NIL;
			if (chan_state_ptr != OPC_NIL)
				chan_state_ptr->routed_bgutil_state_ptr = OPC_NIL;
			}
		*/
		}

	/* The user may have requested link usage OT reports, call the function that will generate them.	*/
	/* Do this at the end since static bgutil changes since the last tracer tracer packet has passed,	*/
	/* have been updated just now (in the do-while loop above).											*/
	/* Currently, only peak reports for links are supported.											*/
	if (op_sim_at_end () && oms_bgutil_link_report_sim_attr_get () == OMSC_BGUTIL_LINK_REPORT_ALL_PEAK)
		{
		oms_bgutil_link_reports_export (link_objid);
		
		/* One more link is done writing its report.	*/
		num_bgutil_links_in_network--;

		/* If all the links are done writing the information, the table can be written to disk.	*/
		if (0 == num_bgutil_links_in_network)
			Oms_Ot_File_Close ();
		}

	/* This keeps track of how many entities are using the apptrack kernel state	*/
	/* and deletes it when the last one is done.									*/
	apptrack_destroy (OPC_NIL, 0);

	FOUT;
	}

static void
oms_bgutil_link_schedule_endsim (void)
	{
	int							num_links;
	int							i;
	Objid						link_objid;
	char						txdel_model_str [512];
	static OmaT_Ot_Template     *global_template_ptr;
	char						global_link_usage_ot_name [256];
	OpT_Int8					report_setting;


    /** This procedure's purpose is to schedule procedure call intrpts 	**/
	/** for the end of simluation which will update the statistics of 	**/
	/** links using background utilization.								**/
	/** This is called exactly once during a simulation.				**/
	FIN (oms_bgutil_link_schedule_endsim ())

	num_links = op_topo_object_count (OPC_OBJMTYPE_LINK);
	
	for (i = 0; i < num_links; i++)
		{
		link_objid = op_topo_object (OPC_OBJMTYPE_LINK, i);
		
		op_ima_obj_attr_get (link_objid, "txdel model", txdel_model_str);
		
		if (!strcmp (txdel_model_str, "dpt_txdel_bgutil") ||
			!strcmp (txdel_model_str, "eth_hub_txdel_bgutil") ||
			!strcmp (txdel_model_str, "fc_txdel_bgutil"))
			{
			/* Make sure subsystem is initialized and "register" myself	*/
			/* as being a user, so it will persist until all users are	*/
			/* finished with it.										*/
			apptrack_init_core (OPC_FALSE);
			op_intrpt_schedule_call (OPC_INTRPT_SCHED_CALL_ENDSIM, 
				link_objid, oms_bgutil_link_stat_external_update, VOSC_NIL);

			/* Keep track of number of bgutil links in the network.		*/
			/* This will be used to determine when the OT file should	*/
			/* be closed (at the end of simulation).					*/
			num_bgutil_links_in_network++;

			}
		}

	/* Create table name.	*/
	report_setting = oms_bgutil_link_report_sim_attr_get ();
	if (report_setting != OMSC_BGUTIL_LINK_REPORT_DISABLED)
		{
		OmaT_Ot_Writer*		global_ot_writer_ptr;

		/* The OT writer is not guaranteed to be open if we try to get it at	*/
		/* the end of the simulation. It should be obtained and cached now.		*/
		global_ot_writer_ptr = Oms_Ot_File_Open ();

		Oms_Ot_EndSim_Close ();

		if (OMSC_BGUTIL_LINK_REPORT_ALL_PEAK == report_setting)
			strcpy (global_link_usage_ot_name, "Links.Peak Utilization");
		else
			strcpy (global_link_usage_ot_name, "Links.Utilization at End of Simulation");

		/* The global table contains a snapshot of all the links.	*/
		global_template_ptr = Oms_Ot_Template_Create (global_link_report_column_names_array, 
			sizeof (global_link_report_column_names_array) / sizeof (char *));

		/* Create table and save pointer to it in a static global variable.	*/
	
		global_link_usage_ot_ptr = Oma_Ot_Writer_Table_Add (global_ot_writer_ptr,
			OmaC_Table_Type_Global,
			PRGC_NIL,
			PRGC_NIL,
			global_link_usage_ot_name,
			global_template_ptr);

		/* Save pointers to these templates in static global variables.		*/
		link_report_summary_template_ptr = Oms_Ot_Template_Create (link_report_summary_column_names_array, 
			sizeof (link_report_summary_column_names_array) / sizeof (char *)); 
		
		link_report_flows_template_ptr = Oms_Ot_Template_Create (link_report_flows_column_names_array, 
			sizeof (link_report_flows_column_names_array) / sizeof (char *));

		link_report_vc_flows_template_ptr = Oms_Ot_Template_Create (link_report_vc_flows_column_names_array, 
			sizeof (link_report_vc_flows_column_names_array) / sizeof (char *));
		
		link_report_apps_template_ptr = Oms_Ot_Template_Create (link_report_apps_column_names_array, 
			sizeof (link_report_apps_column_names_array) / sizeof (char *));
		
		link_report_cos_template_ptr = Oms_Ot_Template_Create (link_report_cos_column_names_array,
  	        sizeof (link_report_cos_column_names_array) / sizeof (char *));

		link_report_types_template_ptr = Oms_Ot_Template_Create (link_report_types_column_names_array,
			sizeof (link_report_types_column_names_array) / sizeof (char *));

		link_report_ip_template_ptr = Oms_Ot_Template_Create (link_report_ip_column_names_array, 
			sizeof (link_report_ip_column_names_array) / sizeof (char *));

		link_report_atm_template_ptr = Oms_Ot_Template_Create (link_report_atm_column_names_array,
			sizeof (link_report_atm_column_names_array) / sizeof (char *));

		link_report_atm_types_template_ptr = Oms_Ot_Template_Create (link_report_atm_types_column_names_array,
			sizeof (link_report_atm_types_column_names_array) / sizeof (char *));
			
		}
	
	FOUT
	}

OMSC_EXPORT double
oms_bgutil_static_utilization_get (OmsT_Bgutil_Static_State * bgutil_static_state_ptr, 
	double cur_time, OmsT_Bgutil_Get_Opt option)
	{
	double cur_static_bgutil;

	/** Determine the current bg utilization from the bgutil_link_array.	**/
	/** The parameter option determines what to do if the cur_time is 		**/
	/** a time of transistion, e.g. the table has a time entry equal to		**/
	/** cur_time.  If the option is set to OmsC_Bgutil_Get_Prev, the 		**/
	/** utilization before the transition is returned, if option is 		**/
	/** OmsC_Bgutil_Get_Cur the utilization at the transition is returned.	**/
	/** If appropriate this function increments the cur_index stored in 	**/
	/** OmsT_Bgutil_Static_State to point to the correct utilization entry.	**/
	/** This funtion assumes it will never be called with a cur_time less 	**/
	/** less than a previous call, and for multiple calls with the same		**/
	/** cur_time, calls with OmsC_Bgutil_Get_Prev occur before				**/
	/** calls with OmsC_Bgutil_Get_Cur.										**/
	FIN (oms_bgutil_static_utilization_get (bgutil_static_state_ptr, cur_time, option))

	if (bgutil_static_state_ptr == OPC_NIL)
		FRET (0.0);
		
	if (bgutil_static_state_ptr->index_max < 0)
		/* No utilization specified, or only 1 period of 0 	*/
		/* utilization specified.							*/
		FRET (0.0)

	/* We need to keep moving forward in the bgutil description array,	*/
	/* while we don't about pass the end of the array,					*/
	/* and while we see that the entry 1 ahead in the array has a time	*/
	/* less than or equal to the current time.							*/
	/* At the end of this loop, state_ptr->cur_index will be the		*/
	/* largest index with a time equal to or greater than the current	*/
	/* time.															*/

	if (option == OmsC_Bgutil_Get_Cur)
		{
		while ((bgutil_static_state_ptr->cur_index < bgutil_static_state_ptr->index_max) &&
				(bgutil_static_state_ptr->cur_index + 1 <= bgutil_static_state_ptr->index_max))
			{
			if (cur_time >= bgutil_static_state_ptr->array [bgutil_static_state_ptr->cur_index + 1].time)
				bgutil_static_state_ptr->cur_index++;
			else	
				break;
			}	
		}
	else
		{
		while ((bgutil_static_state_ptr->cur_index < bgutil_static_state_ptr->index_max) &&
				(bgutil_static_state_ptr->cur_index + 1 <= bgutil_static_state_ptr->index_max))
			{
			if (cur_time > bgutil_static_state_ptr->array [bgutil_static_state_ptr->cur_index + 1].time)
				bgutil_static_state_ptr->cur_index++;
			else	
				break;
			}	
		}
	
	cur_static_bgutil = bgutil_static_state_ptr->array [bgutil_static_state_ptr->cur_index].utilization;

	FRET (cur_static_bgutil)
	}

static double
oms_bgutil_static_utilization_weighted_av_get (OmsT_Bgutil_Static_State * bgutil_static_state_ptr, 
	double start_time, double end_time, int* next_valid_index_ptr)
	{
	int 						index;
	int							index_max;
	OmsT_Bgutil_Static_Elem* 	static_array;
	double						interval_time;
	double						utilization;
	double						util_time;
	double						total_time;
	double						weighted_utilization;

	/** Assumes nothing about the the current index wrt the start or **/
	/* end times, but uses the current index as a starting point.	 **/
	FIN (oms_bgutil_static_utilization_weighted_av_get (bgutil_static_state_ptr, start_time, end_time, next_valid_index_ptr))

    if (bgutil_static_state_ptr == OPC_NIL)
	    {
	    /* No static utilization specified.	*/
	    FRET (0.0);
	    }

	if (bgutil_static_state_ptr->index_max < 0)
		{
		/* No utilization specified, or only 1 period of 0 	*/
		/* utilization specified.							*/
		/* There is no next valid index.					*/
		*next_valid_index_ptr = -1;
		FRET (0.0)
		}

	/* Cache values from the bgutil_static_state_ptr.	*/
	index = bgutil_static_state_ptr->cur_index;
	index_max = bgutil_static_state_ptr->index_max;
	static_array = bgutil_static_state_ptr->array;

	/* First we want to position ourselves in the array using			*/
	/* so that the time in the array at position index is				*/
	/* the largest time value in the array that is less than or equal	*/
	/* start_time.  This is because we want the utilization				*/
	/* which is valid starting a time start_time.						*/
	/* Starting at bgutil_static_state_ptr->cur_index,					*/
	/* we might have to move backwards in the array or move				*/
	/* forward in the array.											*/
	/* Rewind to the start_time if needed.								*/
	while (index > 0 &&
		start_time < static_array [index].time)
		{
		index--;
		}

	/* Fast forward to the start_time if needed. 	*/
	/* Index max might be 0.                    	*/
	while (index < index_max &&
		start_time >= static_array [index + 1].time)
		{
		index++;
		}

	if (index == index_max ||
		end_time < static_array [index + 1].time)
		{
		/* We don't straddle any intervals.	*/
		*next_valid_index_ptr = index;
		FRET (static_array [index].utilization)
		}
	else
		{
		/* We straddle at least one interval. We have to do a		*/
		/* weighted average.										*/
		/* Get the first interval. 									*/
		utilization = static_array [index].utilization;
		
		/* The time in this interval is the time from start_time to the	*/
		/* end of this interval.										*/
		interval_time = static_array [index + 1].time - start_time;
		
		util_time = utilization * interval_time;
		
		total_time = interval_time;

		/* Move forward to the next interval. */
		index++;
		
		/* Now we do a while loop to cover the case of straddling 	*/
		/* multiple intervals.										*/
		while (index < bgutil_static_state_ptr->index_max &&
			end_time > static_array [index + 1].time)
			{
			/* We completly straddle this interval. */
			interval_time = bgutil_static_state_ptr->array [index + 1].time - 
				bgutil_static_state_ptr->array [index].time;
			
			utilization = static_array [index].utilization;
			
			util_time += utilization * interval_time;
			
			total_time += interval_time;
			
			index++;
			}
	
		/* Get the last interval. */
		utilization = static_array [index].utilization;
		
		/* The time in this interval is the time from the start of the 	*/
		/* interval to the parameter end_time.							*/
		interval_time = end_time - static_array [index].time;
		
		util_time += utilization * interval_time;
		
		total_time += interval_time;
		
		weighted_utilization = util_time / total_time;

		*next_valid_index_ptr = index;
	
		FRET (weighted_utilization)
		}	
	}


OMSC_EXPORT  double
oms_bgutil_static_util_table_entry_update (OmsT_Bgutil_Routed_Table *table_ptr, double cur_time, 
	double capacity, OmsT_Bgutil_Get_Opt option)
	{
	double      expiration_time = OPC_DBL_INFINITY;
	double      intvl_start_time, hold_time;
	double      cur_static_bgutil;
	double      bits_per_second;
	double      packets_per_second;
	double      dummy;
	
	double              sim_end_time;
	OmsT_Bgutil_Static_State * static_state_ptr;
	
	/** This function updates the local flow representing link  **/
	/** static background utilization in the routed table.      **/
	FIN (oms_bgutil_static_util_table_entry_update (OmsT_Bgutil_Routed_Table *table_ptr, double cur_time,...))
		
   	/* Obtain the simulation duration. */
    sim_end_time = Oms_Sim_Attr_Duration_Get ();
		
	/* Exit the function if called at end of sim. */
	if (cur_time == sim_end_time)
		FRET (OPC_DBL_INFINITY); 
	
	/* Cache a local copy of the bgutil static state. */
	static_state_ptr = table_ptr->static_util_ptr;
	
	/* Sanity check. */	
	if (static_state_ptr == OPC_NIL) 
		FRET (OPC_DBL_INFINITY); 

	/* Check whether the static profile has any data */		
	if (static_state_ptr->index_max < 0)
		FRET (OPC_DBL_INFINITY); 
		
	/* Obtain the current static traffic level. */
	cur_static_bgutil = oms_bgutil_static_utilization_get (static_state_ptr,
		cur_time, option);
	
	/* Cache the current static utilization interval start time. */ 
	intvl_start_time = static_state_ptr->array [static_state_ptr->cur_index].time;
				
	if (static_state_ptr->cur_index == static_state_ptr->index_max)
		{
		/* This is the last interval in the profile. */
		
		/* Set the timers accordingly.            */
		hold_time = sim_end_time;
		expiration_time = OPC_DBL_INFINITY;
		
		if (cur_static_bgutil == 0.0)
			{
			/* Utilization for the last interval   */
			/* is zero. No need to do any updates. */
			FRET (OPC_DBL_INFINITY); 
			}
		}
	else
		{
		/* Get the current utilization interval hold time and expiration time.*/
		hold_time = static_state_ptr->array [static_state_ptr->cur_index + 1].time - intvl_start_time + 0.1;	
        expiration_time = static_state_ptr->array [static_state_ptr->cur_index + 1].time;
		}
		
	/* Calculate the bits per second corresponding to the current utilization level. */
	bits_per_second = cur_static_bgutil * capacity * table_ptr->static_bg_scaling_ratio;

	/* Calculate the corresponding packets per second. */
	packets_per_second = bits_per_second / static_state_ptr->avg_pk_size;
	
    /* Update the routed table entry for the local static flow with new information. */
	oms_bgutil_routed_table_update (&bits_per_second, capacity, &packets_per_second, 0.0, 
		OMSC_BGUTIL_STATIC_LOCAL, OMSC_BGUTIL_STATIC_LOCAL, OMSC_BGUTIL_STATIC_FLOW, 
		intvl_start_time, hold_time, (double) static_state_ptr->cur_index, OmsC_Bgutil_Constant, 0.0, 
		OmsC_Bgutil_Exponential, 1.0, table_ptr, &dummy, &dummy, &dummy);
	
	if (expiration_time == sim_end_time)
		expiration_time = OPC_DBL_INFINITY;
	
	FRET (expiration_time); 
	}


OMSC_EXPORT void
oms_bgutil_global_info_access (Objid node_id, Objid link_id,
	OmsT_Bgutil_Static_State ** static_state_pptr, int ** delay_layer_info_pptr)
	{   
	char        entry_name [64];
	OmsT_Bgutil_Static_State_Info*   state_info_ptr;
		
	/** This function maintains a global database storing bgutil information **/
	/** that needs to be available accross several protocol layers on the    **/
	/** same node. The database is categorized on the node-link pair basis.  **/
	/** The function populates the bgutil static state and the delay layer   **/
	/** info passed in in the function argumnets based on the entries in     **/
	/** the global database.                                                 **/
	FIN (oms_bgutil_global_info_access (<args>))

	/* Sanity check. */
	if ((link_id == OPC_OBJID_INVALID) || (node_id == OPC_OBJID_INVALID))
        {	
		*static_state_pptr = OPC_NIL;
	    FOUT;
		}
	
	/* Create the entry identifier from the node and link ID's. */	
    sprintf (entry_name, "%d-%d", node_id, link_id);	
		
	/* Query the global database for static bgutil info for this link. */
	state_info_ptr = (OmsT_Bgutil_Static_State_Info *) 
		oms_data_def_entry_access ("Static Background Traffic Info", entry_name);
	
	if (state_info_ptr == OPC_NIL)
		{
		/* This entry is not in the database. Create a new entry.  */
		
		/* Allocate memory for the new state info. */
		state_info_ptr = (OmsT_Bgutil_Static_State_Info *) 
				op_prg_mem_alloc (sizeof (OmsT_Bgutil_Static_State_Info));
		
		/* Initialize the delay_layer_info.*/
		state_info_ptr->delay_layer_info = OmsC_Bgutil_Layer_Link;
	
		/* Initialize the bgutil static state pointer. */
		state_info_ptr->bgutil_static_state_ptr = OPC_NIL;
	
		if (op_ima_obj_attr_exists (link_id, "Traffic Information"))
			{
			/* Obtain the static bgutil profile from the link attribute. */ 
			state_info_ptr->bgutil_static_state_ptr = oms_bgutil_static_state_create (link_id, node_id);
			}
		
		/* Insert the new entry into the database. */
		oms_data_def_entry_insert ("Static Background Traffic Info", entry_name,
			(void *) state_info_ptr);
		}

    /* Set the bgutil static profile in the pointer passed in in the arguments. */
	*static_state_pptr = state_info_ptr->bgutil_static_state_ptr;
		
	/* The delay layer info pointer stores the topmost layer */
	/* with bgutil aware queuing for this link-node pair.    */
	if (*(*delay_layer_info_pptr) > state_info_ptr->delay_layer_info)
		{
		/* The delay layer info passed in in the argument indicates */
		/* a higher layer than was so far stored in the database.   */
		/* Update the database entry.                               */
		state_info_ptr->delay_layer_info = *(*delay_layer_info_pptr);
		}
	
	/* Free the memory used by the pointer passed in in the */	
	/* arguments and set the pointer to the database entry. */
	op_prg_mem_free (*delay_layer_info_pptr);
	*delay_layer_info_pptr = &state_info_ptr->delay_layer_info;
		
	FOUT;
	}
	

OMSC_EXPORT double 
oms_bgutil_dist_uniform_utilization (double utilization, double plus_minus_factor)
	{
	double utilization_fraction;
	double input_utilization;
	double return_utilization;

	/** Takes a utilization and returns a utilization			**/
	/** a normal distribution.									**/
	/** Users of this function should want to preserve the		**/
	/** the mean of of the utilization.							**/
	/** Assumes a non-negative utilization and a 				**/
	/** plus_minus_factor between 0 and 1, inclusive.			**/
	FIN (oms_bgutil_dist_uniform_utilization (utilization))
		
	/* Utilization values greater than or equal to 1 are not allowed.		*/
	/* Cap the utilization at 99%											*/ 
	if (utilization > 0.99)
		input_utilization = 0.99;
	else	
		input_utilization = utilization;
	
	/* Convert the percentage plus_minus_factor for the job_multiplier specified. */
	utilization_fraction = plus_minus_factor * utilization;
	
	/* Put a cap on legal values. */
	if (input_utilization + utilization_fraction > .999)
		utilization_fraction = .999 - input_utilization;
	
	/* Obtain a utilization uniformly distributed around input_utilization. */
	return_utilization = input_utilization - utilization_fraction +  op_dist_uniform (2 * utilization_fraction);

	/* Put a cap on legal values. */
	if (return_utilization > .999)
		return_utilization = .999;
	
	FRET (return_utilization)
	}

OMSC_EXPORT double 
oms_bgutil_dist_utilization (double utilization, double plus_minus_factor)
	{
	double job_multiplier;
	double job_multiplier_fraction;
	double input_utilization;
	double return_utilization;

	/** Takes a utilization and returns a utilization			**/
	/** simply calculated from a normal distribution.			**/
	/** Users of this function should want to preserve the		**/
	/** the mean of 1 / (1 - utilization), which in a shared 	**/
	/** server is the job service time multiplier.				**/
	/** Assumes a non-negative utilization and a 				**/
	/** plus_minus_factor between 0 and 1, inclusive.			**/
	FIN (oms_bgutil_dist_utilization (utilization))
	
		
	/* Utilization values greater than or equal to 1 are not allowed.		*/
	/* Cap the utilization at 99.99%										*/ 
	if (utilization > 0.9999)
		input_utilization = 0.9999;
	else	
		input_utilization = utilization;
	
	/* Convert the utilization to a job service time multiplier.	*/
	/* We want to preserve the mean of the job_multiplier.			*/
	/* job_multiplier will be greater than or equal to 1.			*/
	job_multiplier = 1 / ( 1 - input_utilization);

	/* Convert the percentage plus_minus_factor for the job_multiplier specified. */
	job_multiplier_fraction = plus_minus_factor * job_multiplier;
	
	/* Put a cap on legal values. */
	if (job_multiplier - job_multiplier_fraction > 1.0)
		{
		/* Obtain a job_multiplier uniformly distributed between	*/
		/* job_multiplier - fraction and job_multiplier + fraction.	*/
		job_multiplier = job_multiplier - job_multiplier_fraction + op_dist_uniform (2 * job_multiplier_fraction);
		}	
	else	
		{
		/* Obtain a job_multiplier uniformly distributed 		*/
		/* around job_multiplier with 1.0 as the lower bound.	*/
		job_multiplier_fraction = job_multiplier - 1.0;
		job_multiplier = 1.0 + op_dist_uniform (2 * job_multiplier_fraction);
		}

	/* Convert back to utilization.  Note that this 	*/
	/* utilization might be greater than 99.99%.		*/
	return_utilization = 1 - (1 / job_multiplier);

	/* Cap return utilization.	*/
	if (return_utilization > 99.99)
		return_utilization = 99.99;
	
	FRET (return_utilization)
	}

OMSC_EXPORT double
oms_bgutil_static_next_time_get (OmsT_Bgutil_Static_State * bgutil_static_state_ptr)
	{
	/** This function gets the time of the next change in the utilization 	**/
	/** specified by the OmsT_Bgutil_Static_State, which contains an array 	**/
	/** specifying utilizations	and an index of the current entry in the 	**/
	/** array.  If the parameter cur_time is equal to the time of the 		**/
	/** currently indexed entry, this function will	return the time of the 	**/
	/** next entry.  Otherwise, this function will return the time of the 	**/
	/** current indexed entry.												**/
	/** It returns a -1 if the static utilization is not going to change 	**/
	/** again (if we are no more entries, or if no static utilization was 	**/
	/** specified).															**/
	/** The current index in OmsT_Bgutil_Static_State does not get 			**/
	/** incremented, and this function has no side effects.					**/
	FIN (oms_bgutil_static_next_time_get (bgutil_static_state_ptr, cur_time))

	if (bgutil_static_state_ptr == OPC_NIL)
		{
		/* No static utilization specified.	*/
		FRET (OMSC_BGUTIL_STATIC_NO_CHANGE);
		}
		
	if (bgutil_static_state_ptr->index_max < 0)
		{
		/* No static utilization specified.	*/
		FRET (OMSC_BGUTIL_STATIC_NO_CHANGE);
		}
	else if (bgutil_static_state_ptr->cur_index == bgutil_static_state_ptr->index_max)
		{
		/* We are at the last entry.  No further changes in the utilization.*/
		FRET (OMSC_BGUTIL_STATIC_NO_CHANGE);
		}
	else if (bgutil_static_state_ptr->cur_index < bgutil_static_state_ptr->index_max)
		{
		/* Return the time of the next change in utilization.	*/
		FRET (bgutil_static_state_ptr->array [bgutil_static_state_ptr->cur_index + 1].time);
		}
	else 
		{
		op_sim_message ("oms_bgutil_static_next_time_get: bgutil_static_state_ptr->cur_index", 
			"greater than bgutil_static_state_ptr->index_max.");
		FRET (OMSC_BGUTIL_STATIC_NO_CHANGE);
		}
	}


OMSC_EXPORT OmsT_Bgutil_Routed_State *
oms_bgutil_routed_state_create (Boolean in_bps, double scaling_flag )
	{
	static Pmohandle				pmohandle = OPC_PMO_INVALID;
	OmsT_Bgutil_Routed_State *		bgutil_routed_state_ptr;
	static int						long_interval_num     = -1;
	static int						long_interval_end_num = -1;
	OmsT_Bgutil_Traf_Config_Info*	traf_config_info_ptr;
	
	/* The OmsT_Bgutil_Routed_State pointer has never been set, so this 	*/
	/* must be the first time we have been called.  						*/
	/* Initialize the OmsT_Bgutil_Routed_State pointer. 					*/

	/* The parameters in the prototype of oms_bgutil_routed_state_create()  */
	/* are 2 flags passed to the function which initializes the routed_table*/
	/* inside the routed_state. 											*/
	/* "in_bps" specifies the units in which the flows in the table will be       */
	/* scaled later. One table will always be scaled in the same units depending  */
	/*  on the units of the capacity with respect to which the scaling is done    */
	/* "scaling_flag" is used to initialize the member 'total_wanted_rate' inside */
	/* the routed_table - if the scaling_flag is negative, no scaling to within   */
	/* capacity will be done. 													  */
	FIN (oms_bgutil_routed_state_create ())

	/* Obtain bgutil config information */
	traf_config_info_ptr = oms_bgutil_config_info_retrieve ();
		
	if (pmohandle == OPC_PMO_INVALID)
		{
		pmohandle = op_prg_pmo_define ("OmsT_Bgutil_Routed_State", 
			sizeof (OmsT_Bgutil_Routed_State), 25);

		if (pmohandle == OPC_PMO_INVALID)
			op_sim_end ("OMS_BGUTIL :", 
				"Unable to define pool memory for routed state", "", "");
		}

	bgutil_routed_state_ptr = (OmsT_Bgutil_Routed_State *) 
		op_prg_pmo_alloc (pmohandle);
	
	if (bgutil_routed_state_ptr == OPC_NIL)
		op_sim_end ("OMS_BGUTIL :", 
			"Unable to allocate memory for routed_state", "", "");
	
	/* Read the information that will determine our modeling approach for	*/
	/* background traffic from network-wide attribute database if it is not	*/
	/* already read.														*/
	if (long_interval_num < 0)
		{
		/* They are not read yet. Retrieve them from the database if		*/
		/* available. Otherwise use default values.							*/
		traf_config_info_ptr = oms_bgutil_config_info_retrieve ();

		/* Set the variables that define the bgutil modeling approach.		*/
		long_interval_num     = traf_config_info_ptr->long_duration;
		long_interval_end_num = traf_config_info_ptr->micro_duration;
		}

	
	bgutil_routed_state_ptr->qwait_handle = op_dist_qwait_gg1_handle_create (0.0, 
		oms_bgutil_single_job_work_constant,
		oms_bgutil_job_interarrival_compute,
		oms_bgutil_long_interval_work_in_queue,
		0.0,
		long_interval_num,
		long_interval_end_num);
		
	
	/* Initialize counters and accumlaters used to compute the packet service time. */
	bgutil_routed_state_ptr->pk_work_accum = 0;
	bgutil_routed_state_ptr->pk_count = 0;

	/* Init the tracer packet seen flag to false.	*/
	bgutil_routed_state_ptr->bgutil_pk_seen = OPC_FALSE;
	
	/* Initialize the delay layer info ptr. */
	bgutil_routed_state_ptr->delay_layer_info_ptr = OPC_NIL;
	
	/* Initialize the routed bgutil table.	*/
	oms_bgutil_routed_table_init (&bgutil_routed_state_ptr->table, in_bps, scaling_flag);

	FRET (bgutil_routed_state_ptr)
	}

OMSC_EXPORT OmsT_Bgutil_Routed_State*
oms_bgutil_demand_sent_stat_routed_state_get (Boolean create_state)
	{
    static OmsT_Bgutil_Routed_State* routed_state_ptr = OPC_NIL;
   
   	/* The function stores and returns a global routed state */
	/* used for updating traffic sent demand statistics.     */
	FIN (oms_bgutil_demand_sent_stat_routed_state_get ());

    if (create_state && (routed_state_ptr == OPC_NIL))
		{
		routed_state_ptr = oms_bgutil_routed_state_create (
				UNITS_IN_BPS, DO_NOT_SCALE); 
		}	
	
	FRET (routed_state_ptr);		
	}

OMSC_EXPORT OmsT_Bgutil_Routed_State*
oms_bgutil_demand_received_stat_routed_state_get (Boolean create_state)
	{
    static OmsT_Bgutil_Routed_State* routed_state_ptr = OPC_NIL;
    
	/* The function stores and returns a global routed state */
	/* used for updating traffic received demand statistics. */
	FIN (oms_bgutil_demand_received_stat_routed_state_get ());

    if (create_state && (routed_state_ptr == OPC_NIL))
		{
		routed_state_ptr = oms_bgutil_routed_state_create (
				UNITS_IN_BPS, DO_NOT_SCALE); 
		}	
	
	FRET (routed_state_ptr);		
	}



OMSC_EXPORT OmsT_Bgutil_Traf_Config_Info *
oms_bgutil_config_info_retrieve (void)
    {
    static OmsT_Bgutil_Traf_Config_Info*    config_info_ptr = OPC_NIL;
   
    /** This function queries the network-wide attribute        **/
    /** database for bgutil traffic configuration information   **/
    /** and the returns the found entry. This information is    **/
    /** placed there by the "Bgtuil Traffic Config" special     **/
    /** object. If this object is not placed into the network   **/
    /** model, then the database query will return OPC_NIL. In  **/
    /** this case, this function will return a handle to data   **/
    /** structure that is filled with default values.           **/
    FIN (oms_bgutil_config_info_retrieve ());

    if (config_info_ptr == OPC_NIL)
        {
        /* Query the network-wide attribute database for the bgutil */
        /* traffic configuration information.                       */
        config_info_ptr = (OmsT_Bgutil_Traf_Config_Info *)
            oms_data_def_entry_access ("Bgutil Traffic Config", "Bgutil Traffic Config");

        if (config_info_ptr == OPC_NIL)
            {
			OmsT_Bgutil_Congestion_Area_Def * tmp_congestion_area_def_ptr;

			
            /* If the Bgutil Traffic Config special object is not       */
            /* included in the network model, then this query will      */
            /* return OPC_NIL. In this case, allocate memory for the    */
            /* traffic config info data structure and fill the fields   */
            /* with default values.                                     */
            config_info_ptr = (OmsT_Bgutil_Traf_Config_Info *)
                op_prg_mem_alloc (sizeof (OmsT_Bgutil_Traf_Config_Info));

            /* Set the default values.                              */
            config_info_ptr->long_duration       = 150;
            config_info_ptr->micro_duration      = 100;
            config_info_ptr->pk_min              = -1.0;
            config_info_ptr->pk_variance         = -1.0;
            config_info_ptr->pk_var_over_mean_sq = 1.0;
            config_info_ptr->pk_pdf              = OmsC_Bgutil_Exponential;
            config_info_ptr->ia_min              = -1.0;
            config_info_ptr->ia_variance         = -1.0;
            config_info_ptr->ia_var_over_mean_sq = 1.0;
            config_info_ptr->ia_pdf              = OmsC_Bgutil_Exponential;
            config_info_ptr->mean_tolerance      = 0.1;
            config_info_ptr->std_dev_tolerance   = 0.1;
            config_info_ptr->cnvg_intvl_incr_limit = 17;
            config_info_ptr->do_scaling          = OPC_TRUE;
            config_info_ptr->flow_mixing_enabled = OPC_FALSE;
            config_info_ptr->atm_flow_mixing_enabled = OPC_FALSE;
            config_info_ptr->ip_flow_mixing_enabled = OPC_TRUE;
            strcpy (config_info_ptr->pk_pdf_name, "exponential");
            strcpy (config_info_ptr->ia_pdf_name, "exponential");
            config_info_ptr->congestion_areas_enabled  = OPC_FALSE;
            config_info_ptr->congestion_area_file_hndl = OPC_NIL;
			
			/* Allocate memory for the congestion area definition pointer. */
			config_info_ptr->congestion_area_def_ptr = (OmsT_Bgutil_Congestion_Area_Def *) 
				op_prg_mem_alloc (sizeof (OmsT_Bgutil_Congestion_Area_Def));
 
			/* Cache the congestion area definition pointer. */
			tmp_congestion_area_def_ptr = config_info_ptr->congestion_area_def_ptr;
 
			/* Allocate memory for the congestion area metrics pointer. */
			tmp_congestion_area_def_ptr->metrics_ptr = ( OmsT_Bgutil_Congestion_Area_Metrics *) 
				op_prg_mem_alloc (sizeof ( OmsT_Bgutil_Congestion_Area_Metrics));

			/* Set default values. */
			tmp_congestion_area_def_ptr->match_all                   = OPC_FALSE; 
			tmp_congestion_area_def_ptr->report_time_bucket          = 300.0;
			tmp_congestion_area_def_ptr->metrics_ptr->utilization    = 0.7;
			tmp_congestion_area_def_ptr->metrics_ptr->num_flows      = 10;
            }

		/* Override efficiency settings based on the simulation attribute. */
		if (op_ima_sim_attr_exists ("Hybrid Simulation Efficiency"))
			{
            Boolean efficiency_enabled = OPC_FALSE;
			
			op_ima_sim_attr_get (OPC_IMA_TOGGLE, "Hybrid Simulation Efficiency", 
				&efficiency_enabled);

			if (efficiency_enabled)
				{
				/* Use averaged flow mixing for all traffic types. */
                config_info_ptr->flow_mixing_enabled     = OPC_FALSE;
                config_info_ptr->ip_flow_mixing_enabled  = OPC_FALSE;
                config_info_ptr->atm_flow_mixing_enabled = OPC_FALSE;
			
			    /* Use "Always Tolerant" convergence microsim. */	
				config_info_ptr->mean_tolerance      =  1.0;
	            config_info_ptr->std_dev_tolerance   =  1.0;
				
				/* Use "Pureley Analytical" modeling approach. */	
				config_info_ptr->long_duration       = 1;
                config_info_ptr->micro_duration      = 1;
				}
			}
        }

    /* Return the handle to the retrieved or created config */
    /* info object. This info is accessed by different      */
    /* functions in this oms_bgutil_package.                */
    FRET (config_info_ptr);
    }

OMSC_EXPORT OsmT_Bgutil_Mixing_Mode
oms_bgutil_flow_mixing_mode_get (int layer_type)
	{
	 OmsT_Bgutil_Traf_Config_Info*	config_info_ptr = OPC_NIL;	
	
	static OsmT_Bgutil_Mixing_Mode   ip_flow_mixing_mode = OmsC_Bgutil_Mixing_Unassigned;
	static OsmT_Bgutil_Mixing_Mode  atm_flow_mixing_mode = OmsC_Bgutil_Mixing_Unassigned;
	
	/** This function retrieves, storesand returns the value **/
	/** of the global bgutil flow mixing mode attribute.     **/
	FIN (oms_bgutil_flow_mixing_mode_get ())
	
	if (ip_flow_mixing_mode == OmsC_Bgutil_Mixing_Unassigned) 
		{
		config_info_ptr = oms_bgutil_config_info_retrieve ();
						
		/* Obtain the bgutil flow mixing mode for IP. */
		if (config_info_ptr->ip_flow_mixing_enabled)
			ip_flow_mixing_mode = OmsC_Bgutil_Mixing_Full;		
		else
		    ip_flow_mixing_mode = OmsC_Bgutil_Mixing_Averaged;	 
		
		/* Obtain the bgutil flow mixing mode for ATM. */
		if (config_info_ptr->atm_flow_mixing_enabled)
			atm_flow_mixing_mode = OmsC_Bgutil_Mixing_Full;		
		else
		    atm_flow_mixing_mode = OmsC_Bgutil_Mixing_Averaged;	
	    } 	
			
	
	if (layer_type == 0)
		{
		/* IP */
		FRET (ip_flow_mixing_mode);
		}
	else
		{
		/* ATM */
		FRET (atm_flow_mixing_mode);
		}
	}


static OmsT_Bgutil_Link_Work_Proc_State*
oms_bgutil_link_work_proc_state_create (Objid tx_ch_objid, double tx_drate)
	{
	static int							pmohandle_defined = OPC_FALSE;
	static Pmohandle					pmohandle;
	OmsT_Bgutil_Link_Work_Proc_State*	work_proc_state_ptr;
	FIN (oms_bgutil_link_work_proc_state_create ())
		
	if (pmohandle_defined == OPC_FALSE)
		{
		pmohandle = op_prg_pmo_define ("OmsT_Bgutil_Link_Work_Proc_State", 
			sizeof (OmsT_Bgutil_Link_Work_Proc_State), 25);
		pmohandle_defined = OPC_TRUE;
		}
	
	work_proc_state_ptr = (OmsT_Bgutil_Link_Work_Proc_State*) 
		op_prg_pmo_alloc (pmohandle);	
	
	/* Set the type of the work proc state. */
	work_proc_state_ptr->base_state.bgutil_objtype = OmsC_Bgutil_Objtype_Link;

	/* Initialize the other elements of the base state.					*/
	work_proc_state_ptr->base_state.last_seen_ia_time			= -1.0;
	work_proc_state_ptr->base_state.last_used_ia_dist_ptr  		= OPC_NIL;
	work_proc_state_ptr->base_state.service_time_dist_mean 		= -1.0;
	work_proc_state_ptr->base_state.service_time_dist_ptr  		= OPC_NIL;
	work_proc_state_ptr->base_state.last_seen_pk_size_dist_ptr  = OPC_NIL;
	work_proc_state_ptr->base_state.last_seen_pk_size 			= -1.0;
	
	/* We need the tx_ch_objid to later call op_ima_obj_event_notify.	*/
	work_proc_state_ptr->tx_ch_objid = tx_ch_objid;
	
	/* We use the tx drate to calculate the number of bits of background	*/
    /* packets for updating bit throughput statistics.						*/
	work_proc_state_ptr->base_state.processing_rate = tx_drate;

	/* For simulation log purposes, we track if we have reported a 'capping bgutil' log.*/
	work_proc_state_ptr->base_state.reported_capping_bgutil = OPC_FALSE;
	
	/* Initialize the tx_time. This counter is used by oms_bgutil_link_stats_update() */
	/* function to report correctly the combined throughput coming from both explicit */
	/* and background traffic.                                                        */
	work_proc_state_ptr->accumulated_tx_time = 0.0;
	
	FRET (work_proc_state_ptr)
	}

OMSC_EXPORT OmsT_Bgutil_Router_Work_Proc_State*
oms_bgutil_router_work_proc_state_create (double processing_rate)
	{
	static int							pmohandle_defined = OPC_FALSE;
	static Pmohandle					pmohandle;
	OmsT_Bgutil_Router_Work_Proc_State*	work_proc_state_ptr;
	FIN (oms_bgutil_router_work_proc_state_create ())
		
	if (pmohandle_defined == OPC_FALSE)
		{
		pmohandle = op_prg_pmo_define ("OmsT_Bgutil_Router_Work_Proc_State", 
			sizeof (OmsT_Bgutil_Router_Work_Proc_State), 25);
		pmohandle_defined = OPC_TRUE;
		}
	
	work_proc_state_ptr = (OmsT_Bgutil_Router_Work_Proc_State*) 
		op_prg_pmo_alloc (pmohandle);	
	
	/* Set the type of the work proc state. */
	work_proc_state_ptr->base_state.bgutil_objtype = OmsC_Bgutil_Objtype_Router;
	
	/* Initialize the other values. 		*/
	work_proc_state_ptr->base_state.est_job_work_mean             = 0.0;
	work_proc_state_ptr->base_state.routed_background_utilization = 0.0;
	work_proc_state_ptr->base_state.last_seen_ia_time		      = -1.0;
	work_proc_state_ptr->base_state.last_used_ia_dist_ptr         = OPC_NIL;
	work_proc_state_ptr->base_state.service_time_dist_mean        = -1.0;
	work_proc_state_ptr->base_state.service_time_dist_ptr         = OPC_NIL;
	work_proc_state_ptr->base_state.last_seen_pk_size_dist_ptr    = OPC_NIL;
	work_proc_state_ptr->base_state.last_seen_pk_size 			  = -1.0;

	/* For simulation log purposes, we track if we have reported a 'capping bgutil' log. */
	work_proc_state_ptr->base_state.reported_capping_bgutil = OPC_FALSE;

	/* The rate will be a negative value if this is in pps */
	work_proc_state_ptr->base_state.processing_rate = processing_rate;
	
	FRET (work_proc_state_ptr)
	}

OMSC_EXPORT double
oms_bgutil_routed_utilization_get_core (
	OmsT_Bgutil_Routed_State* bgutil_routed_state_ptr, /* output? */
	Packet* pkptr,							/* input? */
	double cur_time,						/* input */
	double tx_drate, 						/* input */
	double* routed_packets_per_sec_ptr,		/* output */
	double* routed_pk_size_std_dev_ptr, 	/* output */
	double * avg_bits_per_packet_ptr,		/* output */
	Boolean * is_tracer_pkt_ptr, 			/* output */
	OmsT_Bgutil_Get_Opt option)				/* input, applies to tracer pkts only */
	{
	double		return_routed_bgutil;
	char		msg0 [512];
	Boolean		tracer;

	
	double 	packets_per_sec_l, pk_size_std_dev_l; 
	double 	avg_bits_per_packet_l;


	/** Check to see if we are dealing with a packet which contains an		**/
	/** encapusated bgutil tracer packet.									**/
	/** The parameter option determines what to do if the cur_time is 		**/
	/** a time of transistion, e.g. the packet is a tracer packet.			**/
	/** If the option is set to OmsC_Bgutil_Get_Prev, the 					**/
	/** utilization before the transition is returned, if option is 		**/
	/** OmsC_Bgutil_Get_Cur the utilization at the transition is returned.	**/
	/* This function appears to do 2 things.								*/
	/* 1. Updates the bgutil_routed_state database.							*/
	/* 2. Retrieves certain measurements from the bgutil_routed_state		*/
	/*	  database.															*/
	/* What is the return value???											*/

	FIN (oms_bgutil_routed_utilization_get_core (bgutil_routed_state_ptr, ...));

	if (pkptr != OPC_NIL &&
		op_pk_encap_flag_is_set (pkptr, OMSC_BGUTIL_ENCAP_FLAG_INDEX))
		{
		return_routed_bgutil = oms_bgutil_new_tracer_info_update (
			bgutil_routed_state_ptr, pkptr,	cur_time, tx_drate, 
			&packets_per_sec_l,	&pk_size_std_dev_l, &avg_bits_per_packet_l, 
			option, OPC_NIL);
			
		tracer = OPC_TRUE;
		}		
	else if (bgutil_routed_state_ptr->bgutil_pk_seen == OPC_TRUE)
		{
		/* Since there is no packet (or this packet is not 				*/
		/* a tracer	packet), we want to purge							*/
		/* any utilization that has expired, and return the utilization.*/
		/* This cannot be a transition time for the routed bgutil		*/
		/* because this is not a tracer packet, so the prev and cur		*/
		/* utilizations are the same.									*/
		
		return_routed_bgutil = oms_bgutil_routed_table_purge_stale_core (cur_time, tx_drate,
			&bgutil_routed_state_ptr->table, &packets_per_sec_l, 
			&pk_size_std_dev_l, &avg_bits_per_packet_l);
		
		tracer = OPC_FALSE;
		}
	else
		{
		/* We have never seen a bgutil tracer packet. 	*/
		/* We have no routed background utilization.	*/
		return_routed_bgutil = 0.0;		
		packets_per_sec_l = 0.0;	
		pk_size_std_dev_l = 0.0;
		avg_bits_per_packet_l = 0.0;
		tracer = OPC_FALSE;
		}

	if (op_prg_odb_ltrace_active ("bgutil_routed"))
		{
		/* Print out debugging information. */
		op_prg_odb_print_major ("Total routed background utilization for all conversations:", OPC_NIL);

		op_prg_odb_print_minor ("            bits/sec             pks/sec     pk size std dev", OPC_NIL);
		op_prg_odb_print_minor ("            ========             =======     =============== ", OPC_NIL);
		sprintf (msg0, "%20.5f %19.5f %19.3f", return_routed_bgutil,
			packets_per_sec_l, pk_size_std_dev_l);
		op_prg_odb_print_minor (msg0, OPC_NIL);
		}
		 
	
	if (routed_packets_per_sec_ptr != OPC_NIL)
		*routed_packets_per_sec_ptr = packets_per_sec_l;
	
	if (routed_pk_size_std_dev_ptr != OPC_NIL)
		*routed_pk_size_std_dev_ptr = pk_size_std_dev_l;
	
	if (is_tracer_pkt_ptr != OPC_NIL)
		*is_tracer_pkt_ptr = tracer;
	
	if (avg_bits_per_packet_ptr != OPC_NIL)
		*avg_bits_per_packet_ptr = avg_bits_per_packet_l;
			
	FRET (return_routed_bgutil);
	}


void oms_bgutil_adjust_ia_time_var(OmsT_Bgutil_Pdf pdf, double* ia_time_var, 
	double old_ia_time, double new_ia_time)
	{
	/* scale appropriately the ia_time_var - to retain the same std/mean ratio  */
	/* after scaling the mean value of the pps rate.             				*/

	switch (pdf) {
		case OmsC_Bgutil_Uniform:
			{ /* for the uniform distribution the ia_time_var transmitted in the tracer */
			  /* is the minimum value of the uniform distribution. 						*/ 
			  /* See details in oms_bgutil_distribution_update().						*/
			*ia_time_var = (*ia_time_var) * new_ia_time / old_ia_time; 
			break; 
			}
		default:
			{
			break; 
			}
		}
	}	


OMSC_EXPORT double
oms_bgutil_new_tracer_info_update (OmsT_Bgutil_Routed_State* bgutil_routed_state_ptr, 
	Packet *pkptr,							/* input */
	double cur_time,						/* input */
	double tx_drate,						/* input -- why is this just copied to capacity? */
	double* routed_packets_per_sec_ptr, 	/* output */
	double* routed_pk_size_std_dev_ptr,		/* output */
	double * avg_bits_per_packet_ptr, 		/* output */
	OmsT_Bgutil_Get_Opt option,				/* input OmsC_Bgutil_Get_Cur or OmsC_Bgutil_Get_Prev */
	OmsT_Bgutil_Tracer_Packet_Info * tracer_info_ptr)
	{
	double		flow_id; 
	double 		hold_time;
	double 		bandwidth;
	Objid		src_objid;
	Objid		vc_objid;
	Packet*		bgutil_pkptr = OPC_NIL;
	double		old_packets_per_sec; 
	double		src_dest_packets_per_sec;
	double		src_dest_pk_size_std_dev;
	double		prev_routed_bgutil;
	double		prev_routed_packets_per_sec;
	double		prev_routed_pk_size_std_dev;
	double		prev_avg_bits_per_packet;
	double		cur_routed_bgutil;
	double		cur_routed_packets_per_sec;
	double		cur_routed_pk_size_std_dev;
	double		cur_avg_bits_per_packet;
	double		return_routed_bgutil;
	char		msg0 [512];
	char		msg1 [512];
	char		msg2 [512];
	char		src_str  [OMSC_HNAME_MAX_LEN];
	double		generation_index;
	OmsT_Bgutil_Pdf	pk_size_pdf, ia_time_pdf;
	double			pk_size_var, ia_time_var;
	double 	packets_per_sec_l, pk_size_std_dev_l; 
	double 	avg_bits_per_packet_l;
	double	capacity;
	OmsT_Bgutil_Tracer_Packet_Info * trc_pkt_info_ptr = OPC_NIL;
	
	/** Actually updates the routed traffic info **/
	FIN (oms_bgutil_new_tracer_info_update (<args>));

	capacity = tx_drate; 


	/* The caller of this function passes in either a tracer  */
	/* info pointer or a packet that contains this info.      */ 
	if (tracer_info_ptr != OPC_NIL)
		{
		/* A non-nil tracer info has been passed in. Use it.  */
		trc_pkt_info_ptr = tracer_info_ptr;
		}
	else
		{
		/* Extract the tracer info from the packet. */
		
		/* Drill to get the actual bgutil packet. 	*/
		op_pk_encap_pk_access (pkptr, "bgutil_tracer", &bgutil_pkptr);

		if (bgutil_pkptr == OPC_NIL)
			{
			if (op_prg_odb_ltrace_active ("bgutil"))
				{
				op_prg_odb_print_major (
					"Error: Unable to get background utilization tracer packet.", OPC_NIL);
				}

			return_routed_bgutil = 0.0;
		
			if (routed_packets_per_sec_ptr != OPC_NIL)
				*routed_packets_per_sec_ptr = 0.0;
			if (avg_bits_per_packet_ptr != OPC_NIL)
				*avg_bits_per_packet_ptr = 0.0;

			FRET (return_routed_bgutil);
			}
		
		/* Get the tracer packet information  */
		op_pk_nfd_access (bgutil_pkptr, "trac_pkt_info_ptr", &trc_pkt_info_ptr);
		}
     	
	/* Get the src and dest objids. */
	
	if (trc_pkt_info_ptr->conversation_info != OPC_NIL)
		{
		/* Use demand objid if available. */
		src_objid = trc_pkt_info_ptr->conversation_info->demand_objid;
		}
	else
		{
		/* This is an app_bgutil tracer that has */
		/* no demand id. Use the source_objid.   */              
	    src_objid = trc_pkt_info_ptr->src_objid;
		}
	
	vc_objid = trc_pkt_info_ptr->vc_objid;
		
    bgutil_routed_state_ptr->bgutil_pk_seen = OPC_TRUE;
    
	/* Get the bandwidth for this src/dest pair. */
	bandwidth = trc_pkt_info_ptr->bandwidth;
	
	/* Get the number of packets per sec for this src/dest pair. */
	src_dest_packets_per_sec = trc_pkt_info_ptr->packets_per_sec;

	/* Get the packet size standard deviation for this src/dest pair. */
	src_dest_pk_size_std_dev = trc_pkt_info_ptr->pk_size_std_dev;
		
	/* Get the update interval.  This bandwidth will be valid from	*/
	/* cur_time to cur_time + hold_time								*/
	hold_time = trc_pkt_info_ptr->hold_time;
	
	/* Get the flow id of the flow this tracer represents */
	flow_id = trc_pkt_info_ptr->flow_id; 
	
	/* Get the generation index that is common to all split tracer	*/
	/* packets to figure out if this is replacement or additional	*/
	/* data.														*/
	generation_index = trc_pkt_info_ptr->generation_idx;
	
	/* Get the packet size and packet inter-arrival time PDF info */
	pk_size_pdf = trc_pkt_info_ptr->pk_size_pdf;
	pk_size_var = trc_pkt_info_ptr->pk_size_var;
	ia_time_pdf = trc_pkt_info_ptr->ia_time_pdf;
	ia_time_var = trc_pkt_info_ptr->ia_time_var;
	
	/* retain the pps rate of the tracer before scaling         */
	/* it will be used later for adjusting the ia_time variance */
	old_packets_per_sec = src_dest_packets_per_sec; 

	/* Purge any old utilization from the routed utilization table. */
	/* This funtion will return the most recent valid utilization,	*/
	/* NOT including the new utilization represented by this tracer	*/
	/* packet.														*/
	prev_routed_bgutil = oms_bgutil_routed_table_purge_stale_core (cur_time, capacity,
			&bgutil_routed_state_ptr->table, &prev_routed_packets_per_sec, 
			&prev_routed_pk_size_std_dev, &prev_avg_bits_per_packet);

	/* Update the routed utilization table with the new utilzition 	*/
	/* represented by this tracer packet. 							*/
	/* This funtion will return the most recent valid utilization,	*/
	/* including the new utilization represented by this tracer		*/
	/* packet.														*/
	cur_routed_bgutil = oms_bgutil_routed_table_update (&bandwidth,
			capacity, &src_dest_packets_per_sec, 
			src_dest_pk_size_std_dev, 
			src_objid, vc_objid, flow_id, cur_time, hold_time, generation_index,
			pk_size_pdf, pk_size_var, ia_time_pdf, ia_time_var,
			&bgutil_routed_state_ptr->table, 
			&cur_routed_packets_per_sec, &cur_routed_pk_size_std_dev,
			&cur_avg_bits_per_packet);

	/* Loading tracer with new values. This is required, because	*/
   	/* the routed_table_update function can scale bps & pps rates.	*/
	/* Scaling is done when aggregate flow rate exceeds capacity of	*/
	/* a server (link, CPU etc...).									*/
	trc_pkt_info_ptr->bandwidth       = bandwidth;
	trc_pkt_info_ptr->packets_per_sec = src_dest_packets_per_sec; 
	
	if (old_packets_per_sec != src_dest_packets_per_sec)
		{
		/* If pps value has been scaled, adjust the pk_ia_time variance */	

		/* Adjust the inter-arrival time variance after scaling the pps rate */
		oms_bgutil_adjust_ia_time_var(ia_time_pdf, &ia_time_var, 1.0/old_packets_per_sec,
			1.0/src_dest_packets_per_sec); 

		/* Send the new inter-arrival time variance into the tracer */
		trc_pkt_info_ptr->ia_time_var = ia_time_var;
		}

	if (option == OmsC_Bgutil_Get_Cur)
		{
		return_routed_bgutil  = cur_routed_bgutil;
		packets_per_sec_l 	  = cur_routed_packets_per_sec;			
		pk_size_std_dev_l 	  = cur_routed_pk_size_std_dev;			
		avg_bits_per_packet_l = cur_avg_bits_per_packet;
		}
	else
		{
		return_routed_bgutil  = prev_routed_bgutil;			
		packets_per_sec_l 	  = prev_routed_packets_per_sec;			
		pk_size_std_dev_l 	  = prev_routed_pk_size_std_dev;			
		avg_bits_per_packet_l = prev_avg_bits_per_packet;
		}

	if (op_prg_odb_ltrace_active ("bgutil_tracer_pk"))
		{
		/* Print out debugging information. */
		sprintf (msg0, "Processed background utilization tracer packet encapsulated in packet (" SIMC_PK_ID_FMT ")", op_pk_id (pkptr));
		op_prg_odb_print_major (msg0, OPC_NIL);

		oms_tan_hname_get (src_objid, src_str);
		sprintf (msg1, "Demand from src (%s) :", src_str);
		op_prg_odb_print_minor (msg1, OPC_NIL);
			
		op_prg_odb_print_minor ("            bits/sec             pks/sec     pk size std dev           hold time", OPC_NIL);
		op_prg_odb_print_minor ("            ========             =======     ===============           =========", OPC_NIL);
		sprintf (msg2, "%20.5f %19.5f %19.3f %19.3f", bandwidth, 
			src_dest_packets_per_sec, src_dest_pk_size_std_dev, hold_time);
		op_prg_odb_print_minor (msg2, OPC_NIL); 
		}	
	
	if (routed_packets_per_sec_ptr != OPC_NIL)
		*routed_packets_per_sec_ptr = packets_per_sec_l;
	
	if (routed_pk_size_std_dev_ptr != OPC_NIL)
		*routed_pk_size_std_dev_ptr = pk_size_std_dev_l;
	
	if (avg_bits_per_packet_ptr != OPC_NIL)
		*avg_bits_per_packet_ptr = avg_bits_per_packet_l;
	
	FRET (return_routed_bgutil);
	}
								   
OMSC_EXPORT OmsT_Bgutil_Static_State*
oms_bgutil_static_state_create (Objid objid, Objid node_objid)
	{
	OmsT_Bgutil_Static_State* 	bgutil_static_state_ptr;
	static int					pmohandle_defined = OPC_FALSE;
	static Pmohandle			pmohandle;
	
	static OmsT_Bgutil_Static_State* 	dummy_state_ptr = OPC_NIL;
	
	/* The link_bgutil_state pointer has never been set, so this must be 	*/
	/* the first time we have been called.  Initalize the link_bgutil_state	*/
    /* pointer. 															*/
	FIN (oms_bgutil_static_state_create (objid, node_objid))

	if (pmohandle_defined == OPC_FALSE)
		{
		pmohandle = op_prg_pmo_define ("OmsT_Bgutil_Static_State", 
			sizeof (OmsT_Bgutil_Static_State), 25);
		pmohandle_defined = OPC_TRUE;

		/* Create a dummy static state that all invalid static */
		/* states will point to. This is done to save memory.  */
		dummy_state_ptr = (OmsT_Bgutil_Static_State *)
		op_prg_pmo_alloc (pmohandle);

        /* Initialize the dummy static state. */
  	    dummy_state_ptr->array = OPC_NIL;	
	    dummy_state_ptr->index_max = -1;	
	    dummy_state_ptr->avg_pk_size = 12000.0; 
		}

	bgutil_static_state_ptr = (OmsT_Bgutil_Static_State *)
		op_prg_pmo_alloc (pmohandle);

    /* Initialize the members. */
  	bgutil_static_state_ptr->array = OPC_NIL;	
	bgutil_static_state_ptr->index_max = -1;	
	bgutil_static_state_ptr->avg_pk_size = 12000.0; 	   
	
	/* Get the bg util specification from the object with the static background utilization attributes. */
	bgutil_static_state_ptr->array = oms_bgutil_static_attr_get (objid, node_objid, 
		&bgutil_static_state_ptr->index_max, &bgutil_static_state_ptr->avg_pk_size);
	bgutil_static_state_ptr->cur_index = 0;

	/* Free the memory if profile invalid. */
    if (bgutil_static_state_ptr->index_max < 0)
		{
		op_prg_mem_free (bgutil_static_state_ptr);

		/* Set the state to point to the dummy state. */
	    bgutil_static_state_ptr = dummy_state_ptr;
		}
		
	FRET (bgutil_static_state_ptr)
	}


OMSC_EXPORT int
oms_bgutil_num_updates_get (double interval_duration)	
	{
	static double	desired_seconds_per_stat_update = -1.0;
	double 			sim_duration;
	int				num_collect_values;
	int				stat_updates_in_this_interval;

	/** This procedure takes an interval duration and returns the number 	**/
	/** of stat updates required during that interval to get a reasonable	**/
	/** number of stat updates over the course of the simulation.			**/
	FIN (oms_bgutil_num_updates_get (interval_duration));
	
	if (desired_seconds_per_stat_update <= 0.0)
		{
		/* Only do this once per simulation. */
		
		/* Get the environment attr value for default number of buckets. 	*/
		num_collect_values = oms_bgutil_values_per_statistic_get ();

		/* Obtain the simulation duration. */
		sim_duration = Oms_Sim_Attr_Duration_Get ();
			
		if (sim_duration <= 0.0 || num_collect_values == 0)
			{
			/* Handle illegal cases. */
			desired_seconds_per_stat_update = 1.0;
			}
		else
			{
			/* Over the course of the simulation, we would like our number 	*/
			/* of stat updates for each statistic to be at least 10 times 	*/
			/* the number of default bucket values.							*/
			desired_seconds_per_stat_update = sim_duration / (num_collect_values * 10); 
			}
		}
	
	/* Determine how many stat updates we need for this interval. */
	if (interval_duration <= desired_seconds_per_stat_update)
		{
		/* Interval is small. We need at least one stat update per interval. */
		stat_updates_in_this_interval = 1;
		}
	else
		{
		/* To meet our goal of stat updates per second, we need more than 	*/
		/* one stat update for this interval.								*/
		stat_updates_in_this_interval = (int) (interval_duration / desired_seconds_per_stat_update);
		}

	FRET (stat_updates_in_this_interval);
	}

void
oms_bgutil_tracer_ratio_split (OmsT_Bgutil_Tracer_Packet_Info*     
	trc_pkt_info_ptr, double ratio)
    {
	
    /** Modifies the content of the tracer packet so that it    **/
    /** represents a ratio of the original traffic parameters   **/
    FIN (oms_bgutil_tracer_ratio_split (pkptr, ratio));

    /* Update the bandwidth for this src/dest pair. */
    trc_pkt_info_ptr->bandwidth *= ratio;
    trc_pkt_info_ptr->packets_per_sec *= ratio;
	
    FOUT;
    }


void
oms_bgutil_tracer_segment_func (OmsT_Tracer_Segm_Info* segm_info_ptr, 
	double old_pps, double old_bps, double overhead, double mtu, 
	double PRG_ARG_UNUSED(min_segm_size), void* PRG_ARG_UNUSED(info_ptr))
    {
	double 			pk_size;
	double          new_pps;
	double          new_bps;
    
	/** The function is used as a callback from oms_bgutil_segmentation_info_update(). **/
	/** It performs bgutil traffic segmentation and adds protocol overheads. Arguments **/
	/** must match those of the OmsT_Bgutil_Segmentation_Func type.                    **/
    FIN (oms_bgutil_tracer_segment_func (<args>));        

	/* Calculate the average packet size. */
	pk_size = old_bps / old_pps;

	/* Sanity check. */
	if ((mtu - overhead) < 1.0 )
		{
		/* No room for data in the frame. */
		FOUT;
		}
		
	/* Add protocol layer overheads and segment */
	/* the packets if necessary.                */
	if ((pk_size + overhead) <= mtu )
		{
		/* No need for segmentation. Add overhead. */
		new_pps = old_pps;
		new_bps = old_bps * (pk_size + overhead)/ pk_size;
		
		}
	else
		{
		/* Segment packets and add overhead. */
		new_pps = old_pps * ceil (pk_size /(mtu - overhead));
		new_bps = old_bps + new_pps * overhead;
			
		/* All the packets will have the same size. */
		segm_info_ptr->pk_size_pdf = OmsC_Bgutil_Constant;
		}
		
	/* Set the new values in the list element. */
	segm_info_ptr->packets_multiplier = old_pps / new_pps;
	segm_info_ptr->bits_multiplier = old_bps / new_bps;
    
	
    FOUT;
    }


OMSC_EXPORT void
oms_bgutil_segmentation_info_update (Packet* bgutil_pkptr, OmsT_Bgutil_Tracer_Packet_Info*     
	trc_pkt_info_ptr, OmsT_Tracer_Layer_Type layer_type, double overhead, double mtu, 
	double min_segm_size, OmsT_Bgutil_Segmentation_Func segmentation_function, 
	Boolean force_update, void* info_ptr)
	{
	OmsT_Bgutil_Tracer_Packet_Info*  pk_info_ptr;
	OmsT_Tracer_Segm_Info*           segm_info_ptr;
	double                           old_pps, new_pps;
	double                           old_bps, new_bps;
    double                           ratio_pps = 1.0;
	double                           ratio_bps = 1.0; 
	double                           pk_size;
	int                              segm_list_size;
	int                              layer_counter = 0;
	int                              position_index; 
	int                              start_at_layer; 
	Boolean                          new_layer = OPC_TRUE;
	Boolean              			 restore_original = OPC_FALSE;
	List*                            tmp_list_ptr;
	
	/** This function takes care of segmenting background traffic   **/
	/** carried in the tracer packet and adding protocol overheads  **/
	/** As the tracer packet passes through different layers of the **/
	/** protocol stack (down/up) entries are added/removed in/from  **/
	/** its segmenation information list. The segmentation info     **/
	/** for each layer stores scaling ratios for the pps and bps    **/
	/** with respect to the original values. The reason for storing **/
	/** ratios and not actual values is because of the possibility  **/ 
	/** of tracer splitting (due to load balancing) or traffic      **/
	/** clipping (due to bottlenecks).                              **/
	
    FIN (oms_bgutil_segmentation_info_update (<args>));
	
	/* Check whether we were passed a non-nil tracer packet info  */
	/* ptr or whether we need to obtain it from the bgutil pkptr. */         
	if (trc_pkt_info_ptr == OPC_NIL)
		{
		if (bgutil_pkptr == OPC_NIL)
			{
			/* Both the packet pointer and the tracer packet info    */
			/* ptr passed in the arguments were nil. Cannot proceed. */
			FOUT;
			}
		else
			{
			/* Obtain the trc_pkt_info_ptr from the tracer packet. */
			op_pk_nfd_access (bgutil_pkptr, "trac_pkt_info_ptr", &pk_info_ptr);
			}
		}
	else
		{
		
		/* Use the trc_pkt_info_ptr passed in the argument. */
		pk_info_ptr = trc_pkt_info_ptr;
		}

	/* Check whether the tracer carries non-zero traffic. */
	if ((pk_info_ptr->packets_per_sec == 0.0) ||
		(pk_info_ptr->bandwidth       == 0.0))
		{
		FOUT;
		}

	/* Cache a copy of the segmentation data list ptr. */
	tmp_list_ptr = &pk_info_ptr->segmentation_data_list;
	
	/* Get the segmentation info list size. */
	segm_list_size = op_prg_list_size (tmp_list_ptr);

	/* Check the start_at_layer attribute to see whether we should   */
	/* consider overheads and segmentation at this particular layer. */ 
	start_at_layer = pk_info_ptr->start_overhead_at_layer;	

	if (layer_type == OmsC_Tracer_ATM)
		{
        /* Always do segmentation when entering the ATM layer     */
 		/* regardless of the segmentation settings in the demand. */
 		
		/* Check whether atm overhead should be modeled or not. */
		if (pk_info_ptr->model_atm_overhead == OPC_FALSE)
			overhead = 0.0;
		}
  	else 
		{
		if ((start_at_layer < 0) || (layer_type == OmsC_Tracer_ESP_Remove))
			{
			/* Negative value indicates no segmentation/overhead */
			/* modeling should be performed for this tracer.     */
			
			/* Also get here if the layer type is ESP Remove,	*/
			/* which means that the packet reached the end of	*/
			/* the ESP tunnel and all overhead can be removed.	*/
			
			if (segm_list_size > 0)
				{
				/* The segmentation list is not empty. This means  */
				/* the packet just left the ATM layer where it had */
				/* undergone segmentation. Set the flag to restore */
				/* the original traffic info in the pakcet.        */
				restore_original = OPC_TRUE;
				}
			else
				{
				FOUT;
				}
			}
		
	   if ((start_at_layer == 2) && (layer_type >= OmsC_Tracer_IP))
			{
			/* Segmentation/overhead modeling required to start  */
			/* at layer_2, but the current layer is IP or greater*/

			if (segm_list_size > 0)
				{
				/* Remove any layer_2 overhead.  */
				restore_original = OPC_TRUE;
				}
			else
				{
				FOUT;
				}
			}
		}
	
	   
	if (segm_list_size > 0)
		{
		/* Check whether this layer type already is in the */
		/* segmentation list or whether it is a new layer. */		
		
		/* Loop through the list starting from the lowest layer (tail).*/
		while (layer_counter < segm_list_size)
			{
			position_index = segm_list_size - 1 - layer_counter;
			
			/* Obtain the element from the list. */
			segm_info_ptr = (OmsT_Tracer_Segm_Info*) op_prg_list_access 
				(tmp_list_ptr, position_index);
			
			/* Increase the counter. It will be used in case the  */
			/* current layer already is in the segmentation list. */
			/* Then we may need to remove all the lower layers.   */
			layer_counter++;
						
			if (layer_type == segm_info_ptr->layer_type) 
					{
					/* Current layer already is in the segmentation list. */
					new_layer = OPC_FALSE;
				
					/* Adjust the info in the tracer.	*/
					pk_info_ptr->packets_per_sec *= ratio_pps;
					pk_info_ptr->bandwidth       *= ratio_bps;
					pk_info_ptr->pk_size_pdf      = segm_info_ptr->pk_size_pdf;
					
					break;
					}
			
			/* Accumulate the total scaling factor from all lower levels */
			/* so that we can restore the original traffic in case the   */
			/* current layer will be found in the segmentation list.     */
			ratio_pps *= segm_info_ptr->packets_multiplier;
			ratio_bps *= segm_info_ptr->bits_multiplier;
			}
		}
	
	
	if (restore_original)
		{
		/* This is a special case. Even though the segmentation attribute  */
		/* on the demand is disable we always need to do segmentation in   */
		/* the ATM layer beacuse it relies on the fix ATM cell size. After */
		/* leaving the ATM layer we however need to restore the original   */
		/* traffic information in the packet and delete the entries from   */
		/* the segmentation list.                                          */
		
		/* Restore the values in the tracer packet.		*/
		pk_info_ptr->packets_per_sec *= ratio_pps ;
		pk_info_ptr->bandwidth *= ratio_bps;
		
		/* Destroy the elements in the segmentation list. */	
		while (op_prg_list_size (tmp_list_ptr) > 0)
			{
			oms_basetraf_segm_info_dealloc (op_prg_list_remove (tmp_list_ptr, OPC_LISTPOS_HEAD));
			}	

		FOUT;
		}	
	
	if (new_layer)
		{
		/* The current layer is not in the segmentation list. Create a  */
		/* new entry for this layer type and insert it into the list.   */
	
		/* Allocate memory for the new element.  */
		segm_info_ptr = oms_basetraf_segm_info_mem_alloc();
		
		/* Initiate values in the new element. */
		segm_info_ptr->layer_type = layer_type;
		segm_info_ptr->pk_size_pdf = pk_info_ptr->pk_size_pdf;
		segm_info_ptr->packets_multiplier = 1.0;
		segm_info_ptr->bits_multiplier = 1.0;
		
		/* Insert the element into the list. */
		op_prg_list_insert (tmp_list_ptr, segm_info_ptr, OPC_LISTPOS_TAIL);
		}
	else
		{
		/* The current layer already has an entry in the segmentation list.  */
		/* This means we are going up the layer stack. Remove existing lower */
		/* layers from the segmentation list if any.                         */
		while (layer_counter > 1)
			{
			oms_basetraf_segm_info_dealloc (op_prg_list_remove (tmp_list_ptr, OPC_LISTPOS_TAIL));
			layer_counter--;
			}	
		}
	
    /* Check whether we need to update the segmentation info for this layer. */
	/* We need to do it if it is a new layer or if the function was called   */
	/* with the force_update flag.                                           */ 
	if (new_layer || force_update)
		{
		/* Set the local segmentation variables. */
		old_bps = pk_info_ptr->bandwidth; 
		old_pps	= pk_info_ptr->packets_per_sec;		
		
        /* If we are forcing update and resegmenting traffic in an    */
		/* existing layer we neet to strip off the old overhead firts */
		if (force_update)
			{
			pk_size = old_bps / old_pps;
			
			/* Strip off the overhead. */
			old_bps *= (pk_size - overhead)/ pk_size; 
			}
		
		/* Add protocol overheads and segment the traffic if needed. */
		/* Use the layer specific function passed in the argument.   */
		segmentation_function (segm_info_ptr, old_pps, old_bps, overhead, mtu, min_segm_size, info_ptr);
		
		/* Obtain the new bgutil traffic values. */
		new_pps = old_pps / segm_info_ptr->packets_multiplier;
		new_bps = old_bps / segm_info_ptr->bits_multiplier;
		
		/* Set the new values in the tracer packet.					*/
		pk_info_ptr->packets_per_sec = new_pps;
		pk_info_ptr->bandwidth = new_bps;
		pk_info_ptr->pk_size_pdf = segm_info_ptr->pk_size_pdf;		
		}
	
    FOUT;
    }

   
/***** Simulation Log procedures *****/

static void
oms_bgutil_notif_log_handles_init (void)
	{	
	/** This function initializes Log_Handle global vars. 			**/
	/** This procedure only needs to be be called once per sim.		**/
	FIN (oms_bgutil_notif_log_handles_init (void))

	if (OmsT_Bgutil_Notif_Log_Handles_Inited == OPC_FALSE)
		{
		/* Initialize log handle. */
		OmsT_Bgutil_Notif_Log_Handles_Inited = OPC_TRUE;
		
		if (op_ima_sim_attr_exists ("OMS Bgutil Results Log Message Limit"))
			{
			op_ima_sim_attr_get (OPC_IMA_INTEGER,
				"OMS Bgutil Results Log Message Limit", 
				&OmsI_Bgutil_Results_Log_Limit);
			}
		
		OmsI_Bgutil_Results_Warn_Loghndl = op_prg_log_handle_create (
			OpC_Log_Category_Results,
			"Background Utilization",
			"Unexpected_Results",
			OmsI_Bgutil_Results_Log_Limit);
		}

	FOUT
	}


static void
oms_bgutil_nl_cap_router_bgutil (double util)
	{
	Objid	node_objid;
	char	node_name [OMSC_HNAME_MAX_LEN];
	double	util_percent;
	
	/** This assumes it is called in the context of a proccess.			**/
	/** This procedure does some expensive operations knowing that its 	**/
	/** client is limiting the number of times it is called.			**/
	FIN (oms_bgutil_nl_cap_router_bgutil ());
	
	/* Get the node name. 	*/
	node_objid = op_topo_parent (op_id_self ());
	oms_tan_hname_get (node_objid, node_name);

	util_percent = 100 * util;
	
	oms_bgutil_notif_log_handles_init ();
	
	op_prg_log_entry_write (
		OmsI_Bgutil_Results_Warn_Loghndl,
		"WARNING:\n"
		" This node (%s) has greater than 100%% offered background\n"
		" utilization load.\n"
		"\n"
		" The offered background utilization load is currently\n"
		" (%.2f%%) of this node's maximum packet forwarding rate.\n"
		"\n"
		"EFFECTS:\n"
		" Large offered background utilization loads (including\n"
		" loads near 100%%) can cause long queueing delays and\n"
		" may lead to dropped and/or retransmitted packets.\n"
		"\n"
		"SUGGESTIONS:\n"
		" Increasing the switching speed or forwarding rate of\n"
		" this node will increase its capacity to handle the\n"
		" offered background utilization load. To change the\n"
		" switching speed or forwarding rate attribute, you may\n"
		" have to use the parent node model or derive a new node\n"
		" model.\n"
		"\n"
		" To examine this node's load during the rest of the\n"
		" simulation you can probe its throughput statistics.\n"
		"\n"
		" This warning will not be repeated again for this object.\n",
		node_name, util_percent);

	FOUT;
	}

static void
oms_bgutil_nl_cap_link_bgutil (Objid channel_objid, double util)
	{
	Objid	tx_objid, node_objid, link_objid;
	char	node_name [OMSC_HNAME_MAX_LEN];
	char	link_name [OMSC_HNAME_MAX_LEN];
	double	util_percent;
	
	/** This procedure does some expensive operations knowing that its 	**/
	/** client is limiting the number of times it is called.			**/
	FIN (oms_bgutil_nl_cap_link_bgutil (channel_objid));

	/* Get the transmitter objid. */
	tx_objid = op_topo_parent (op_topo_parent (channel_objid));
	
	/* Get this node name. */
	node_objid = op_topo_parent (tx_objid);
	oms_tan_hname_get (node_objid, node_name);
	
	/* Get this link name. */
	link_objid = op_topo_assoc (tx_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_LINK, 0);
	oms_tan_hname_get (link_objid, link_name);

	util_percent = 100 * util;

	oms_bgutil_notif_log_handles_init ();
		
	op_prg_log_entry_write (
		OmsI_Bgutil_Results_Warn_Loghndl,
		"WARNING:\n"
		" This link (%s) has greater than 100%%\n"
		" offered background utilization load.\n"
		"\n"
		" The offered background utilization load for this link's\n"
		" transmitter channel in node (%s) is currently\n"
		" (%.2f%%) of the channel's maximum transmission rate.\n"
		"\n"
		"EFFECTS:\n"
		" Large offered background utilization loads (including\n"
		" loads near 100%%) can cause long queueing delays and\n"
		" may lead to dropped and/or retransmitted packets.\n"
		"\n"
		"SUGGESTIONS:\n"
		" Increasing the transmission speed of this link will\n"
		" increase its capacity to handle the offered background\n"
		" utilization load.\n"
		"\n"
		" To examine this link's load during the rest of the\n"
		" simulation you can probe its throughput statistics.\n"
		"\n"
		" This warning will not be repeated again for this\n"
		" transmitter channel.\n",
		link_name, node_name, util_percent);

	FOUT;
	}

static void
oms_bgutil_nl_cap_end (void)
	{
	/** Report that we won't be logging any more capping **/
	/** background utilization offered load.			**/
	FIN (oms_bgutil_nl_cap_end (void));

	oms_bgutil_notif_log_handles_init ();

	op_prg_log_entry_write (
		OmsI_Bgutil_Results_Warn_Loghndl,
		"WARNING:\n"
		" No more \"greater than 100%% offered background\n"
		" utilization load\" log messages for the rest of\n"
		" this simulation.\n");

	FOUT;
	}


static void
oms_bgutil_nl_negative_outcome_warn (int reason_for_negativeness)
	{
	char	str1 [256];
	/** Generate a warning about negative values generated from 	**/
	/** PDFs specified for attributes of traffic like and ia_time 	**/
	/** and pk_size. This warning is generated once per simulation.	**/
	FIN (oms_bgutil_nl_negative_outcome_warn (int));
	
	switch (reason_for_negativeness)
		{
		case OMSC_BGUTIL_IA_TIME_NEGATIVE:
			{
			sprintf (str1, "packet inter-arrival time");
			break;
			}
		case OMSC_BGUTIL_PK_SIZE_NEGATIVE:
			{
			sprintf (str1, "packet size");
			break;
			}
		}
	oms_bgutil_notif_log_handles_init ();
	
	op_prg_log_entry_write (
		OmsI_Bgutil_Results_Warn_Loghndl,	
		"WARNING:\n"
		" Negative values detected for %s \n"
		" of routed background traffic and ignored.\n"	
		"\n"
		"REASON:\n"	
		" These values are outcomes of distributions specified in \n"
		" the background traffic utility node. If the utility node\n"
		" is not placed on the workspace, the distributions are set\n"
		" to \"exponential\" by default.\n"
		"\n"			
		"EFFECT:\n"	
		" As the negative value outcomes are being ignored, the\n"
		" distribution means (mu) might shift leading to unknown\n"
		" behavior. This will lead to different values for packet\n"
		" arrival rate and packet sizes as opposed to the values\n"
		" specified for routed background traffic.\n"
		"\n"
		"SUGGESTION:\n"
		" Place the background traffic utility node on the workspace\n"
		"               if not placed yet. Modify the distributions. To obtain \n"
		" deterministic behavior, set the distributions to \"constant\".\n"
		"\n"
		" This message will not be repeated again in this simulation\n",	
		str1);
	
	FOUT;
	}


OMSC_EXPORT void
oms_bgutil_nl_hybrid_efficiency_used (void)
	{
	Boolean         efficiency_enabled = OPC_FALSE;
	Log_Handle      OmsI_Bgutil_Sim_Eficiency_Loghndl;
	
	static Boolean	already_called = OPC_FALSE; 
	
	/** Generate a warning about the use of the Hybrid Simulation	**/
	/** Efficiency mode. Warning is generated once per simulation.	**/
	FIN (oms_bgutil_nl_hybrid_efficiency_used (void));
    
	/* This message will be logged only once. */
	if (already_called == OPC_TRUE)
		FOUT;
	
	already_called = OPC_TRUE;

    /* Check whether hybrid simulation efficiency is enabled. */	
	op_ima_sim_attr_get (OPC_IMA_TOGGLE, "Hybrid Simulation Efficiency", 
				&efficiency_enabled);

	/* Exit if efficiency mode not enabled. */
	if (efficiency_enabled == OPC_FALSE)
		FOUT;
	
	/* Create a new loghandle. */
	OmsI_Bgutil_Sim_Eficiency_Loghndl = op_prg_log_handle_create (
		OpC_Log_Category_Results,
		"Background Utilization",
		"Performance",
		 PRGC_LOG_ENTRY_WRITE_IGNORE_LIMIT);
	
    op_prg_log_entry_write (
		OmsI_Bgutil_Sim_Eficiency_Loghndl,	
		"WARNING:\n"
		" Hybrid Simulation Efficiency is enabled in\n"
		" the network.\n"
		"\n"
		"EFFECTs:\n"
        " A set of efficiency techniques for speeding up\n"
	    " the simulation with background traffic is enabled.\n"
        " This may result in loss of accuracy for certain\n"
	   	" simulation results, such as end-to-end delays and\n"
		" application response times.\n"
        " \n"
		" The efficiency features used are:\n"
		" \n"
        " a) \"Purely Analytical\" Traffic Modeling Approach\n"
        " b) \"Always Tolerant\" Queue Size Convergence\n"
        " c) \"Averaged\" Flow Mixing Mode\n"
		" \n"
		" The individual settings for the above efficiency\n"
	    " techniques can be configured using the attributes\n"
	   	" on the \"Background Traffic Config\" utility node\n"
	    " (this node is in the \"utilities\" object palette\n"
	    " and can be placed in the network). See individual\n"
	   	" attribute descriptions for more details.\n"   
		"\n"
		"SUGGESTION:\n"
		" The efficiency mode can be disabled by setting the\n"
	    " \"Hybrid Simulation Efficiency\" simulation attribute\n"
	    " to \"Disabled\" (the attribute is located under \"Global\n"
	    " Attributes\" in the \"Configure/Run DES\" editor).\n"	
		"\n"
		" This message will not be repeated again in this simulation.\n");	
		
	FOUT;
	}

OMSC_EXPORT void
oms_bgutil_stats_update_core (Packet* pkptr, double* last_stat_update_time_ptr,	
	OmsT_Bgutil_Routed_State* bgutil_routed_state_ptr,
	Stathandle* packet_shandle_ptr, Stathandle* packet_sec_shandle_ptr,
	Stathandle* bit_shandle_ptr, Stathandle* bit_sec_shandle_ptr,
	Stathandle* util_shandle_ptr, double capacity,
	OmsT_Static_Bgutil_Get_Proc static_bkg_util_get_proc,
	void* client_data_ptr, double curr_time_adjustment)
	{
	int				stat_updates_in_this_interval, ith_update;
	double			update_time = 0.0;
	double			curr_sim_time;
	double			fraction;
	double			routed_util = 0.0;
	double			static_util = 0.0; 
	double			routed_bits_per_sec = 0.0; 
	double			routed_packets_per_sec = 0.0;
	double			avg_bits_per_packet = 0.0; 
	double			routed_pk_size_std_dev = 0.0;
	double			update_interval = 0.0, update_time_mini_interval = 0.0;
	double			mean_bkg_bits_per_update = 0.0;
	double			mean_bkg_pks_per_update = 0.0;
	double			bkg_bits_per_update = 0.0;
	double			bkg_pks_per_update = 0.0;
	double			bkg_util_per_update = 0.0;
	double 			static_bkg_bits_per_sec = 0.0;
	double			static_bkg_pkts_per_sec = 0.0;
	Boolean			dummy;
   
	/**	Record statistics for packet/bit load, throughput and utilization.	**/
	/**	These statistics take into account background traffic (routed and 	**/
	/** static.																**/
	/** 																	**/
	/** bgutil_routed_state_ptr == OPC_NIL indicates no routed bgutil. 		**/
	/** static_bkg_util_get_proc == OPC_NIL indicates no static bgutil.		**/	
	/**																		**/
	/** Client code takes responsibility to determine static bgutil.		**/
	/**																		**/
	/** If the packet pointer is non-nil, we examine the packet to			**/
	/** determine if there is new background utilization traffic specified	**/
	/** in the packet.														**/
	FIN (oms_bgutil_stats_update_core (<args>));

	/* Do nothing if none of the stat-handles are valid */
	if ((!packet_shandle_ptr || (packet_shandle_ptr && !op_stat_valid (*packet_shandle_ptr))) &&
		(!packet_sec_shandle_ptr || (packet_sec_shandle_ptr && !op_stat_valid (*packet_sec_shandle_ptr))) &&
		(!bit_shandle_ptr || (bit_shandle_ptr && !op_stat_valid (*bit_shandle_ptr))) &&
		(!bit_sec_shandle_ptr || (bit_sec_shandle_ptr && !op_stat_valid (*bit_sec_shandle_ptr))) &&
		(!util_shandle_ptr || (util_shandle_ptr && !op_stat_valid (*util_shandle_ptr))))
		FOUT;
	
	/* Store current simulation time. Current time may be adjusted to stop 	*/
	/* stats-update loop at an earlier time than current_sim_time.			*/
	curr_sim_time = op_sim_time () - curr_time_adjustment;
	
	/* Check to see if we have any routed background utilization traffic in */
	/* this call.															*/
	if (bgutil_routed_state_ptr != OPC_NIL)
		{
		/* We do have routed background utilization traffic in this call.	*/
		/* Check to see if we have a packet.								*/
		if (pkptr != OPC_NIL)
			{
			/* This packet might contain a background utilization tracer packet.			*/
			/* Obtain the background utilization till the current time.						*/
			/* The value returned denotes the background utilization which is valid until 	*/
			/* right before the current time.  												*/
			/* Here we use 1.0 as the data rate so that oms_bgutil_routed_utilization_get()	*/
			/* return value will be in bits/sec. We do this because the date rate supplied	*/
			/* could be 0.																	*/
			routed_util = oms_bgutil_routed_utilization_get_core (bgutil_routed_state_ptr, 
				pkptr, curr_sim_time, capacity, &routed_packets_per_sec,  
				&routed_pk_size_std_dev, &avg_bits_per_packet, &dummy, OmsC_Bgutil_Get_Prev);
			}
		else
			{
			/* We do not have a packet to examine, but we still need to purge 	*/
			/* any utilization that has expired and determine the current		*/
			/* utilization.														*/
			routed_util = oms_bgutil_routed_table_purge_stale_core (curr_sim_time,
				capacity, &bgutil_routed_state_ptr->table, &routed_packets_per_sec,   
				&routed_pk_size_std_dev, &avg_bits_per_packet);
    		}
		
		routed_bits_per_sec = routed_packets_per_sec * avg_bits_per_packet; 
		}

	/* Check to see if we have any background utilization traffic in this node. */
	/* Background traffic can be routed background or static bkgrnd traffic.	*/
	if ((routed_packets_per_sec > 0.0) || 
		((static_bkg_util_get_proc) != OPC_NIL))
		{
		/* Backdate statistics vaules using op_stat_write_t() 	*/
		/* which represent the background utilization 			*/
		/* traffic since *last_stat_update_time_ptr.			*/
		
		/* Compute  statistics for the time upto				*/
		/* the current time. Find the time elapsed since		*/
		/* the last statistic update.							*/
		update_interval = curr_sim_time - *last_stat_update_time_ptr;
			
		/* Determine how many stat updates we should have 	*/
		/* during this interval.							*/
		stat_updates_in_this_interval = oms_bgutil_num_updates_get (update_interval);
			
		/* We will start our updates at the time of last stat update. */
		update_time = *last_stat_update_time_ptr;
		
		/* Each update interval is divided into many mini-intervals and	*/
		/* a data point is written in each of the mini intervals.		*/
		update_time_mini_interval = (update_interval / (double) stat_updates_in_this_interval);
			
		/* Obtain static background traffic in this update interval, if present */
		if ((static_bkg_util_get_proc) != OPC_NIL)
			{
			(static_bkg_util_get_proc) (update_time, routed_bits_per_sec, 
				routed_packets_per_sec, &static_bkg_bits_per_sec,
				&static_bkg_pkts_per_sec, client_data_ptr);
			
			if (bgutil_routed_state_ptr != OPC_NIL)
				{
				/* Obtain static background utilization in this update interval */
				if (bgutil_routed_state_ptr->table.table_in_bps)
					{
					static_util = static_bkg_bits_per_sec/ capacity;					 
					}
				else
					{
					static_util = static_bkg_pkts_per_sec/ capacity;
					}	
				}
			else
				{
				static_util = static_bkg_bits_per_sec/capacity; 
				}	
			}
		
		
		/* For each update, we will use a bits per second which is uniformly distributed 	*/
		/* about the specified routed background traffic bits per second.					*/
		
		/* Determine here the mean value for the number of bits for each update. */
		mean_bkg_bits_per_update = (routed_bits_per_sec + static_bkg_bits_per_sec)
			* update_time_mini_interval;
		
		/* Determine here the mean value for the number of packets for each update. */
		mean_bkg_pks_per_update  = (routed_packets_per_sec + static_bkg_pkts_per_sec) 
			* update_time_mini_interval;

		if ((op_sim_debug ()) && 
			(op_prg_odb_ltrace_active ("bgutil_stats")))
			{
			char	msg_str [64];
			sprintf (msg_str, "Writing <%d> data-points from <%f secs>", 
				stat_updates_in_this_interval, update_time);
			op_prg_odb_print_major (msg_str, OPC_NIL);
			}
		
		/* Now we will loop and do several stat updates which represent */
		/* the routed background utilization traffic.					*/
		for (ith_update = 0; ith_update < stat_updates_in_this_interval; ith_update++)
			{
			/* Obtain a fraction of the traffic level used for this update. Its value is  */
			/* uniformly distributed in the range 1.0 +- (0.5 * OMSC_BGUTIL_DIST_FACTOR). */
			fraction = 1.0 - OMSC_BGUTIL_DIST_FACTOR + op_dist_uniform (2.0 * OMSC_BGUTIL_DIST_FACTOR);
		
			/* Determine the background utilization bits to use for this update. */
			bkg_bits_per_update = mean_bkg_bits_per_update * fraction;
			
			/* Protection check for division-by-zero */
			if (mean_bkg_bits_per_update != 0.0)
				{
				/* Determine the background utilization pks to use for this update. */
				bkg_pks_per_update = 
					mean_bkg_pks_per_update * (bkg_bits_per_update / mean_bkg_bits_per_update);
				}
			else
				{
				bkg_pks_per_update = 0.0;
				}
			
			/* Write the stat values for this update. 				*/
			/* Calculate Statistics. In the model code (below), we	*/
			/* will record the "<units>/sec" statistic in <units>	*/
			/* where <units> can be "bits" or "packets". OPNET's	*/
			/* statistics "capture mode" feature will be used to	*/
			/* record it in <units>/sec.							*/ 
			if (packet_sec_shandle_ptr != OPC_NIL)
				{
				op_stat_write_t (*packet_sec_shandle_ptr, bkg_pks_per_update, update_time);
				}
			if (bit_sec_shandle_ptr != OPC_NIL)
				{
				op_stat_write_t (*bit_sec_shandle_ptr, bkg_bits_per_update, update_time);
				}
			if (packet_shandle_ptr != OPC_NIL)
				op_stat_write_t (*packet_shandle_ptr, bkg_pks_per_update, update_time);
			if (bit_shandle_ptr != OPC_NIL)
				op_stat_write_t (*bit_shandle_ptr, bkg_bits_per_update, update_time);
			
			if (util_shandle_ptr != OPC_NIL &&	capacity > 0.0)
				{	
				/* Determine the background utilization to be used for this update. */
				bkg_util_per_update = 100.0 * (routed_util + static_util) 
					* fraction * update_time_mini_interval;
				
				/* Update stats for the utilization. */
				op_stat_write_t (*util_shandle_ptr, bkg_util_per_update, update_time);
				}
			
			/* Move forward to the next stat update time. */
			update_time += update_time_mini_interval;
			}
		}
	
	if ((bgutil_routed_state_ptr != OPC_NIL) &&
		(pkptr == OPC_NIL))
		{
		
		/* Caller of this function, should write 0.0 value for xxx/sec	*/
		/* statistics and update last_stat_update_time outside this		*/
		/* function call. This is because last_stat_update_time need	*/
		/* not be current_time as in ATM and FR. 						*/
		/*																*/
		/* However, this function will write 0.0 value if pktptr is NIL	*/
		/* which is true for end-of-sim interrupts.						*/
		
		/* Record extra data-points to enable proper computation of		*/
		/* the "sum/time" based statistics if updated above. (OR)		*/
		/* We have to write 0.0 if there is zero background traffic.	*/
		if (packet_sec_shandle_ptr != OPC_NIL)
			op_stat_write (*packet_sec_shandle_ptr, 0.0);
		if (bit_sec_shandle_ptr != OPC_NIL)
			op_stat_write (*bit_sec_shandle_ptr,  0.0);
	
		if (util_shandle_ptr != OPC_NIL &&	capacity > 0.0)
			{
			/* We are also updating stats for the utilization.  */
			op_stat_write (*util_shandle_ptr, 0.0);
			}
	
		/* Maintain time at which these statistics were last updated.	*/
		/* This variable will be used as the starting time if we again	*/
		/* have to backdate the background utilization statisitcs.		*/
		*last_stat_update_time_ptr = curr_sim_time;
		}
		
	if ((op_sim_debug ()) && 
		(op_prg_odb_ltrace_active ("bgutil_stats")))
		{
		char	msg_str [64];
		sprintf (msg_str, "Completing stat-writing at <%f secs>", 
			*last_stat_update_time_ptr);
		op_prg_odb_print_major (msg_str, OPC_NIL);
		}
	
	FOUT;
	}

OMSC_EXPORT void
oms_bgutil_stats_update_for_flow (Objid demand_id, double* last_stat_update_time_ptr,	
	OmsT_Bgutil_Routed_State* bgutil_routed_state_ptr, Stathandle* packet_shandle_ptr, 
	Stathandle* packet_sec_shandle_ptr, Stathandle* bit_shandle_ptr, 
	Stathandle* bit_sec_shandle_ptr)
    {
	int				stat_updates_in_this_interval, ith_update;
	int			    source_index = -1.0;
	double			update_time = 0.0;
	double			curr_sim_time;
	double			fraction;
	double			routed_util = 0.0;
	double			routed_bits_per_sec = 0.0; 
	double			routed_packets_per_sec = 0.0;
	double			update_interval = 0.0, update_time_mini_interval = 0.0;
	double			mean_bkg_bits_per_update = 0.0;
	double			mean_bkg_pks_per_update = 0.0;
	double			bkg_bits_per_update = 0.0;
	double			bkg_pks_per_update = 0.0;
    double          dummy;
	
	OmsT_Bgutil_Src_Elem    * src_elem_ptr = OPC_NIL;
	OmsT_Bgutil_Routed_Table* table;

	/* The function updates throughput statistics for a specific flow */
	/* with background traffic values stoerd in the routed state.     */
   	FIN (oms_bgutil_stats_update_for_flow (<args>));

	/* Do nothing if none of the stat-handles are valid */
	if ((!packet_shandle_ptr || (packet_shandle_ptr && !op_stat_valid (*packet_shandle_ptr))) &&
		(!packet_sec_shandle_ptr || (packet_sec_shandle_ptr && !op_stat_valid (*packet_sec_shandle_ptr))) &&
		(!bit_shandle_ptr || (bit_shandle_ptr && !op_stat_valid (*bit_shandle_ptr))) &&
		(!bit_sec_shandle_ptr || (bit_sec_shandle_ptr && !op_stat_valid (*bit_sec_shandle_ptr)))) 
		FOUT;

	if (bgutil_routed_state_ptr == OPC_NIL)
		{
		FOUT;
		}

	/* Store current simulation time. */
	curr_sim_time = op_sim_time ();
	
	/* Cache the routed table. */   		    	
	table = &bgutil_routed_state_ptr->table;
	
	/* We need to purge any utilization that has expired and */
	/*   determine the current utilization		*/
	routed_util = oms_bgutil_routed_table_purge_stale_core (curr_sim_time,
		0.0, table, &dummy, &dummy, &dummy);

	/* Find the routed element corresponding to the flow. */

	/* Find source's hash sublist */
	src_elem_ptr = (OmsT_Bgutil_Src_Elem *) 
		op_prg_list_elem_find (&table->hash, oms_bgutil_routed_hash_search, 
		(void *) &demand_id, &source_index, VOSC_NIL);

	if (src_elem_ptr)
		{
		int index;    
		int	table_size = op_prg_list_size (&src_elem_ptr->list);
		OmsT_Bgutil_Routed_Elem * bgutil_elem_ptr; 
	
		/* Loop through the table entries. */
		for (index = 0; index < table_size; index++)
			{
			bgutil_elem_ptr = (OmsT_Bgutil_Routed_Elem *)
				op_prg_list_access (&src_elem_ptr->list, index);

			/* Add up values for all the entries in the list. The list will    */
			/* have multiple entries only if there is tracer packet splitting. */     
			routed_packets_per_sec += bgutil_elem_ptr->packets_per_sec;
			routed_bits_per_sec	   += bgutil_elem_ptr->bits_per_sec;			
			}
		}
	else
		{
		FOUT;
		}
		
	/* Check to see if we have any background utilization traffic in this node. */
	/* Background traffic can be routed background or static bkgrnd traffic.	*/
	if (routed_packets_per_sec > 0.0)  
		{
		/* Backdate statistics vaules using op_stat_write_t() 	*/
		/* which represent the background utilization 			*/
		/* traffic since *last_stat_update_time_ptr.			*/
		
		/* Compute  statistics for the time upto				*/
		/* the current time. Find the time elapsed since		*/
		/* the last statistic update.							*/
		update_interval = curr_sim_time - *last_stat_update_time_ptr;
			
		/* Determine how many stat updates we should have 	*/
		/* during this interval.							*/
		stat_updates_in_this_interval = oms_bgutil_num_updates_get (update_interval);
			
		/* We will start our updates at the time of last stat update. */
		update_time = *last_stat_update_time_ptr;
		
		/* Each update interval is divided into many mini-intervals and	*/
		/* a data point is written in each of the mini intervals.		*/
		update_time_mini_interval = (update_interval / (double) stat_updates_in_this_interval);
			
		/* For each update, we will use a bits per second which is uniformly distributed 	*/
		/* about the specified routed background traffic bits per second.					*/
		
		/* Determine here the mean value for the number of bits for each update. */
		mean_bkg_bits_per_update = routed_bits_per_sec * update_time_mini_interval;
		
		/* Determine here the mean value for the number of packets for each update. */
		mean_bkg_pks_per_update  = routed_packets_per_sec * update_time_mini_interval;

		if ((op_sim_debug ()) && 
			(op_prg_odb_ltrace_active ("bgutil_stats")))
			{
			char	msg_str [64];
			sprintf (msg_str, "Writing <%d> data-points from <%f secs>", 
				stat_updates_in_this_interval, update_time);
			op_prg_odb_print_major (msg_str, OPC_NIL);
			}
		
		/* Now we will loop and do several stat updates which represent */
		/* the routed background utilization traffic.					*/
		for (ith_update = 0; ith_update < stat_updates_in_this_interval; ith_update++)
			{
			/* Obtain a fraction of the traffic level used for this update. Its value is  */
			/* uniformly distributed in the range 1.0 +- (0.5 * OMSC_BGUTIL_DIST_FACTOR). */
			fraction = 1.0 - OMSC_BGUTIL_DIST_FACTOR + op_dist_uniform (2.0 * OMSC_BGUTIL_DIST_FACTOR);
		
			/* Determine the background utilization bits to use for this update. */
			bkg_bits_per_update = mean_bkg_bits_per_update * fraction;
			
			/* Protection check for division-by-zero */
			if (mean_bkg_bits_per_update != 0.0)
				{
				/* Determine the background utilization pks to use for this update. */
				bkg_pks_per_update = 
					mean_bkg_pks_per_update * (bkg_bits_per_update / mean_bkg_bits_per_update);
				}
			else
				{
				bkg_pks_per_update = 0.0;
				}
			
			/* Write the stat values for this update. 				*/
			/* Calculate Statistics. In the model code (below), we	*/
			/* will record the "<units>/sec" statistic in <units>	*/
			/* where <units> can be "bits" or "packets". OPNET's	*/
			/* statistics "capture mode" feature will be used to	*/
			/* record it in <units>/sec.							*/ 
			if (packet_sec_shandle_ptr != OPC_NIL)
				{
				op_stat_write_t (*packet_sec_shandle_ptr, bkg_pks_per_update, update_time);
				}
			if (bit_sec_shandle_ptr != OPC_NIL)
				{
				op_stat_write_t (*bit_sec_shandle_ptr, bkg_bits_per_update, update_time);
				}
			if (packet_shandle_ptr != OPC_NIL)
				op_stat_write_t (*packet_shandle_ptr, bkg_pks_per_update, update_time);
			if (bit_shandle_ptr != OPC_NIL)
				op_stat_write_t (*bit_shandle_ptr, bkg_bits_per_update, update_time);
			
			/* Move forward to the next stat update time. */
			update_time += update_time_mini_interval;
			}
		}
	
	/* Caller of this function, should write 0.0 value for xxx/sec	*/
	/* statistics and update last_stat_update_time outside this		*/
	/* function call. This is because last_stat_update_time need	*/
	/* not be current_time as in ATM and FR. 						*/
	/*																*/
	/* However, this function will write 0.0 value if pktptr is NIL	*/
	/* which is true for end-of-sim interrupts.						*/
	
	/* Record extra data-points to enable proper computation of		*/
	/* the "sum/time" based statistics if updated above. (OR)		*/
	/* We have to write 0.0 if there is zero background traffic.	*/
	if (packet_sec_shandle_ptr != OPC_NIL)
		op_stat_write (*packet_sec_shandle_ptr, 0.0);
	if (bit_sec_shandle_ptr != OPC_NIL)
		op_stat_write (*bit_sec_shandle_ptr,  0.0);
	
	/* Maintain time at which these statistics were last updated.	*/
	/* This variable will be used as the starting time if we again	*/
	/* have to backdate the background utilization statisitcs.		*/
	*last_stat_update_time_ptr = curr_sim_time;
		
	if ((op_sim_debug ()) && 
		(op_prg_odb_ltrace_active ("bgutil_stats")))
		{
		char	msg_str [64];
		sprintf (msg_str, "Completing stat-writing at <%f secs>", 
			*last_stat_update_time_ptr);
		op_prg_odb_print_major (msg_str, OPC_NIL);
		}
	
	FOUT;
	}


#ifdef	notdef
OMSC_EXPORT void
oms_bgutil_flush_flow_from_table(OmsT_Bgutil_Routed_Table* table, 
	double flow_id)
	{
	int num_src, num_flows, ith_src, ith_flow; 
	OmsT_Bgutil_Src_Elem* src_ptr; 
	OmsT_Bgutil_Routed_Elem* flow_ptr; 
	
	/** This function removes from the routing table	     **/
	/** any entries with a given flow id. This is necessary	 **/
	/** at a load_balancing point that undergoes a change    **/
	/** from splitting tracers to forwarding them directly.  **/
	/** Post-split, the split tracers will carry new flow ids**/
	/** which will make them impossible to associate with the**/
	/** flow that spawned them - if splitting is suddenly    **/
	/** removed, due to failure-recovery of all branches but **/
	/** one, then the no-longer-split flow must replace the  **/
	/** old information from the split flows. It is this func**/
	/** -tion's responsability to remove the split flow's    **/
	/** stale routed table entries.                          **/
	FIN (oms_bgutil_flush_flow_from_table (<args>));
	
	num_src = op_prg_list_size(&table->hash); 
	for(ith_src = 0; ith_src<num_src; ith_src++)
		{
		src_ptr = (OmsT_Bgutil_Src_Elem*) 
			op_prg_list_access(&table->hash, ith_src);
		num_flows = op_prg_list_size(&src_ptr->list); 
		for (ith_flow = 0; ith_flow<num_flows; ith_flow++)
			{
			flow_ptr = (OmsT_Bgutil_Routed_Elem*)
				op_prg_list_access(&src_ptr->list, ith_flow);
			if (flow_ptr->flow_id == flow_id)
				{
				oms_bgutil_routed_elem_discard(table, &flow_ptr, &src_ptr, ith_src);
				}
			}
		}
	FOUT; 
	}
#endif


OMSC_EXPORT void
oms_bgutil_bkg_stats_update (Packet* pkptr, double* last_stat_update_time_ptr,	
	OmsT_Bgutil_Routed_State* bgutil_routed_state_ptr,
	OmsT_Dim_Stat_Handle packet_shandle_ptr, OmsT_Dim_Stat_Handle packet_sec_shandle_ptr,
	OmsT_Dim_Stat_Handle bit_shandle_ptr, OmsT_Dim_Stat_Handle bit_sec_shandle_ptr,
	OmsT_Dim_Stat_Handle util_shandle_ptr, double capacity)
	{
	/** This function is a wrapper to update	**/
	/** dimensioned statistics using this		**/
	/** package for background traffic flows	**/
	FIN (oms_bgutil_bkg_stats_update (<args>));
	
	oms_bgutil_stats_update_core (pkptr, last_stat_update_time_ptr,	
			bgutil_routed_state_ptr, packet_shandle_ptr, 
			packet_sec_shandle_ptr,	bit_shandle_ptr, 
			bit_sec_shandle_ptr, util_shandle_ptr, capacity, 
			OPC_NIL, OPC_NIL, 0.0);
	
	FOUT;
	}


static double 
oms_bgutil_qwait_estimate (double  est_end_time,
     double                    est_job_arrival_rate,  
     void *                    est_job_work_proc_state,
     double                    new_work,           
      Boolean                  outgoing_traffic,
      double                   processed_work,
     Qwhandle*                 qwait_handle_ptr,
	 OmsT_Bgutil_Routed_State* bgutil_routed_state_ptr,  
	 double                    static_bgutil_scaling_factor)
     {
     /* This procedure returns an estimate of the amount of work left in a queue at */
     /* the end of the estimation interval.  "Work" here is defined as the waiting  */
	 /* time a new job would experience before starting service if it was inserted  */
	 /* into the queue at the end of the estimation interval (end_est_time). The    */
	 /* queue is a mg1 queue specified by the procedure parameters and takes into   */
	 /* account both internal "estimation" work and external work (which must be    */
	 /* serviced before internal "estimation" work).                                */
	 /* In addition, one can now control whether bgutil traffic is implicitly       */
	 /* processed and removed by this function (if 'outgoing_traffic' is true) or   */
	 /* if bgutil is simply used to generate pending traffic.  Pending traffic      */
	 /* can then be explicitly processed appropriately by some outside code and     */
	 /* corresponding amounts specified using 'processed_work'.                     */
 
	 /* funtion parameters: */
	 /*      est_end_time                    estimation end absolute time                            */
	 /*      est_job_arrival_rate            mean arrival rate for estimation jobs                   */
	 /*      est_job_work_proc_state         state that is passed to the est_job_work_proc           */
	 /*      new_work                        new work created external to this procedure (as opposed */  
	 /*                                      	to estimation work created by  this procedure)       */          
	 /*      qwait_handle_ptr                a "cookie" for maintaining qwait state                  */       
	 /*      outgoing_traffic                whether or not traffic is sent out automatically        */
	 /*                                      	This is set to 'false' when outgoing traffic is      */
	 /*                                         taken care of by the caller.                         */
	 /*      processed_work                  amount of outgoing work considered processed by         */
	 /*                                      	an outside process and thus removed from pending     */
     /*                                         queue                                                */
	 
     /* The estimation is done via a mini-simulation of a queue (total_work_in_q) */
	 /* which is internal to this function. The mini-simulation basically consists of: */
     /*      loop until mini-sim time passes est_end_time: */
     /*                  service the queue (for the mini-sim time elapsed */
     /*                  since we last serviced the queue) */
     /*                  add an "estimation" job to the queue */
     /*                  calculate the arrival of the next "estimation" job */
     /*                  move mini-sim time forward to that arrival */
 
	 /* This function assumes it is called for every new external job, and */
	 /* uses that assumption to maintain the external queue size in the qwhandle. */
	 /* If there is a break in calling this function for every new external job, */
	 /* a new qwhandle should be created with sim_qwait_handle_create to resync */
	 /* the external queue size.  At the start of this function, the qwait handle */
	 /* contains the est_end_time from the previous call to this function, */
	 /* and the external queue size at that prev_est_end_time. */
         
	 /* Conceptually, each mini-sim starts at the est_end_time */
	 /* of the previous call and runs to the current */
	 /* est_end_time.  However, in order to preserve the mean of "estimation" job */
     /* interarrival times, we must start each mini-sim at the arrival time of */
     /* the last "estimation" job that occurred during the previous call to */
     /* sim_dist_qwait_mg1_est.  That arrival time moved the previous mini-sim time */
	 /* past est_end_time (which ended that mini-sim), and is considered to have */
	 /* occurred during the current mini-sim as its first "estimation" job arrival. */
	 /* That arrival time is preseved between calls in qwait_handle->est_start_time. */
 
	 double long_interval_start_time;
	 double long_interval_end_time;
 
     double mini_sim_time;                     /* absolute time of our mini simulation */      
 
     double est_work_in_q;                     /* time delta to service estimation work */
     double total_work_in_q;                   /* time delta to service total work */
     double residual_work_in_q_remaining;      /* time delta to service remaining residual work */
 
	 double est_job_mean_interarrival_time;    /* time delta for avg est job */
     double est_job_interarrival_time = 0.0;   /* time delta for a particular est job*/
     double est_job_work;                      /* time delta to service job */
	 double prev_est_job_arrival_time;         /* absolute time */    
	 double long_interval_work = 0.0;
	 double next_arrival_time;   
 
     FIN (oms_bgutil_qwait_estimate (est_end_time, est_job_arrival_rate, est_job_work_proc_state,...));
	 
	 /* Remove any outside processed work from the pending amount */
	 if (qwait_handle_ptr->residual_work_in_q > processed_work)
		 qwait_handle_ptr->residual_work_in_q -= processed_work;
	 else
		 qwait_handle_ptr->residual_work_in_q = 0;
 
	 if (est_job_arrival_rate == 0.0)
		 {
		 /* If est_job_arrival_rate is 0, we won't add any estimation jobs. */
		 
		 /* If there is outgoing traffic, service the queue before adding the new work */
		 if (outgoing_traffic)
			 {
			 qwait_handle_ptr->residual_work_in_q = 
				 SERVICE_Q (qwait_handle_ptr->residual_work_in_q, 
					 est_end_time - qwait_handle_ptr->prev_est_end_time);
			 }
 
		 /* Add the new external work. */
		 qwait_handle_ptr->residual_work_in_q += new_work; 
 
		 /* Save state for the next call to this procedure. */
		 qwait_handle_ptr->prev_est_end_time = est_end_time;
                         
		 /* Set the est_start_time for the next call to this proc. */
		 qwait_handle_ptr->est_start_time = est_end_time;
 
		 /* Reset the status to NEW so that during the next call to  */
		 /* this proc w/ est_job_arrival_rate != 0.0, we will        */
		 /* generate a new arrival to get the proper est_start_time. */
		 qwait_handle_ptr->status = SIMC_DIST_QWAIT_HANDLE_NEW;
 
		 FRET (0.0)
			 }
	 else
		 {
		 /* Continue on our merry estimating way. */
		 est_job_mean_interarrival_time = 1 / est_job_arrival_rate;
		 }
	 
	 /* We check to see if it's appropriate to do a long interval estimation.   */
	 if (est_end_time - qwait_handle_ptr->prev_est_end_time  >
		 qwait_handle_ptr->long_interval_ia_num * est_job_mean_interarrival_time)
		 {
		 
		 /* Set up variables for call to the long interval call back function.   */
		 /* We use prev_est_end time because we don't care about est_start_time. */
		 long_interval_start_time = qwait_handle_ptr->prev_est_end_time;
		 long_interval_end_time = est_end_time - 
			 (qwait_handle_ptr->long_interval_single_job_num * est_job_mean_interarrival_time);
		 
		 /* Call the long interval call back function.           */
		 /* This returns the amount of new estimation work       */
		 /* arriving between long_interval_start_time and        */
		 /* long_interval_end_time which is still present        */
		 /* at long_interval_end_time.                                           */
		 long_interval_work = qwait_handle_ptr->long_interval_work_proc (est_job_work_proc_state,
			 long_interval_start_time, long_interval_end_time, 
			 qwait_handle_ptr->residual_work_in_q);
 
		 /* Prepare the qwait handle to possibly do the tight loop of generating single jobs.  */
		 /* We will start the estimation at the end of this long interval.                     */
		 qwait_handle_ptr->est_start_time = long_interval_end_time;
 
		 /* Reset the qwait handle to new so we will generate a first arrival.   */
		 qwait_handle_ptr->status = SIMC_DIST_QWAIT_HANDLE_NEW;
				 
		 /* If there is non-zero routed bgutil clear its list of arrival. These   */
		 /* arrivals became obsolete due to the time jump of the long interval.   */
		 if (static_bgutil_scaling_factor !=  OMSC_BGUTIL_ONLY_STATIC_BGUTIL)
			 oms_bgutil_arrival_info_delete (bgutil_routed_state_ptr);
		 }
 
     /* If we have a new qwhandle, we must generate the first estimated job arrival time */
     /* (we don't want to always start a new q handle with a job at est_start_time).     */
     if (qwait_handle_ptr->status == SIMC_DIST_QWAIT_HANDLE_NEW)
		 {
		 /* Calculate the interarrival time for a job. Set the estimation start time to */
		 /* the time of the estimation job arrival.       */
		 if (static_bgutil_scaling_factor == OMSC_BGUTIL_ONLY_STATIC_BGUTIL)
			 {
			 /* We have static bgutil only. Calculate the interarrival time */
			 /* based on the call back supplied in the qwait handle.        */ 
			 qwait_handle_ptr->est_start_time +=  
				 qwait_handle_ptr->est_job_inter_arrvl_proc (est_job_work_proc_state, 
					 est_job_arrival_rate, qwait_handle_ptr->est_start_time); 
			 }
		 else
			 {
			 /* There is non-zero routed bgutil traffic. Use the next arrival time */
			 /* from the composite list of routed bgutil traffic arrivals.         */
			 qwait_handle_ptr->est_start_time = oms_bgutil_next_pkt_arrv_time_compute (bgutil_routed_state_ptr, 
				 qwait_handle_ptr->est_start_time, est_end_time);
			 }
		 
		 /* We only want to do this once for each new qwait handles */
		 qwait_handle_ptr->status = SIMC_DIST_QWAIT_HANDLE_USED;
		 }
 
     if (qwait_handle_ptr->est_start_time > est_end_time)
		 {
		 /* Our next "estimation" job arrival time is past est_end_time. */
		 /* No "estimation" delay, no mini sim required.                 */
		 /* If outgoing traffic is modeled by bgutil,                    */
		 /* We must service the residual work in q for the interval      */
		 /* between the est_end_time and the previous est_end_time.      */
		 if (outgoing_traffic)
			 {
			 qwait_handle_ptr->residual_work_in_q = 
				 SERVICE_Q (qwait_handle_ptr->residual_work_in_q, 
					 est_end_time - qwait_handle_ptr->prev_est_end_time);
			 }
 
		 /* Add the new external work and long interval work (which will be 0 */
		 /* if we did not do the long inteverval estimation.)                 */
		 qwait_handle_ptr->residual_work_in_q += new_work + long_interval_work; 
 
		 /* Save state for the next call to this procedure.      */
		 qwait_handle_ptr->prev_est_end_time = est_end_time;
 
		 /* qwait_handle_ptr->est_start_time is still the arrival of  */
		 /* next "estimation" job, so no need to update it.           */
                 
		 FRET (long_interval_work);
		 }
     else
		 {
		 /* Service the residual q for the interval between the previous       */
		 /* est_end_time and est_start_time.  residual_work_in_q will then be  */
		 /* the residual work at est_start_time.                               */
		 qwait_handle_ptr->residual_work_in_q = 
		 SERVICE_Q (qwait_handle_ptr->residual_work_in_q, 
			 qwait_handle_ptr->est_start_time - qwait_handle_ptr->prev_est_end_time);
		 }
 
     /* Init mini sim time. */
     mini_sim_time = qwait_handle_ptr->est_start_time;
	 
     /* Initialize the total_work_in_q to be the residual work and any long interval work */
	 /* (which will be 0 if we did not do the long inteverval estimation). */
	 /* We will add the estimation work below in the main loop. */
     /* At the end of the procedure, we determine the estimation work left in the  */
	 /* q by subtracting any remaining residual work from total_work_in_q. */
	 /* long_interval_work is considered estimation work, and hence will not be subtracted */
	 /* out at then end. */
     total_work_in_q = qwait_handle_ptr->residual_work_in_q + long_interval_work; 
 
     /* Now we are about to enter the main loop of our mini-sim.  */
	 /* We have 2 cases. Upon entering this procedure:  */
	 /* (1) qwait_handle_ptr->status was SIMC_DIST_QWAIT_HANDLE_USED */
	 /* (2) qwait_handle_ptr->status was SIMC_DIST_QWAIT_HANDLE_NEW   */
 
	 /* Case (1): we have an "estimation" job arrival time that was  */
     /* stored in the qwait_handle_ptr->est_start_time during   */
     /* a previous call to this function.  */
	 /* Case (2): we have an "estimation" job arrival time that was   */
	 /* generated above. est_job_interarrival_time is the time between  */
	 /* est_start_time and the job arrival time. */
 
	 /* In both cases, mini_sim_time has been set to the job arrival time, and   */
	 /* we use est_job_interarrival_time as the  interval to service the queue,  */
	 /* which was est_job_interarrival_time was initialized to 0.   */ 
	 
	 /* If there is non-zero routed bgutil get the next job arrival time */
	 /* from the composite list of routed bgutil traffic arrivals. */
	 if (static_bgutil_scaling_factor !=  OMSC_BGUTIL_ONLY_STATIC_BGUTIL)
		 {
		 next_arrival_time = oms_bgutil_next_pkt_arrv_time_compute (bgutil_routed_state_ptr, 
			 qwait_handle_ptr->est_start_time, est_end_time);
	 
		 /* If the arrival happens before the current mini-sim time loop to */
		 /* get an entry that is larger than the current mini-sim time.     */
		 while (next_arrival_time < mini_sim_time)
			 {
			 /* This function is called just to remove the expired */
			 /* arrival from the composite list.                   */
			 oms_bgutil_pkt_size_compute (bgutil_routed_state_ptr, 
				 qwait_handle_ptr->est_start_time, est_end_time);
			 
			 /* Get the next entry from the composite list. */
			 next_arrival_time = oms_bgutil_next_pkt_arrv_time_compute (bgutil_routed_state_ptr, 
				 qwait_handle_ptr->est_start_time, est_end_time);
			 }
		 
		 mini_sim_time = next_arrival_time;
		 }	
	 
	 
	 while (mini_sim_time < est_end_time)
         {
		 /* If bgutil is responsible for removing processed traffic */
		 if (outgoing_traffic)
			 {
			 /* Service the queue. The time interval is the time that has elapsed      */
			 /* since we last serviced the queue, which is est_job_interarrival_time.  */
			 total_work_in_q = SERVICE_Q (total_work_in_q, est_job_interarrival_time);
			 }
     
         /* Generate work for this job arrival time. */
		 if (static_bgutil_scaling_factor == OMSC_BGUTIL_ONLY_STATIC_BGUTIL)
			{
			/* We have static bgutil only. Calculate the job size based on the  */
			/* call back supplied in the qwait handle.                          */        
			est_job_work = qwait_handle_ptr->est_job_work_proc (est_job_work_proc_state,   
                        mini_sim_time + total_work_in_q); 
			}
		 else
			{
			/* There is non-zero routed bgutil. Calculate the job size based on the */
			/* packet_size corresponding to the previous arrival generated from the */
			/* bgutil composite list. Here we will include the contribution coming  */
			/* from static background utilization.                                  */
			est_job_work = oms_bgutil_next_job_size_compute (bgutil_routed_state_ptr, mini_sim_time,  
				mini_sim_time + total_work_in_q, est_end_time, static_bgutil_scaling_factor, 
				est_job_work_proc_state); 
			}
		       
		/* Add this packet to the q. */
		total_work_in_q += est_job_work;
 
		/* At this point, the mini_sim is consistent-- the work in the q    */
		/* is correct for the value of mini_sim_time. */
		/* Now we need to generate next interarrival time and move the */
		/* mini-sim forward.                                                */
		/* Calculate the interarrival time for the next job. */
		if (static_bgutil_scaling_factor == OMSC_BGUTIL_ONLY_STATIC_BGUTIL)
			{
			/* We have static bgutil only. Calculate the interarrival time */
			/* based on the call back supplied in the qwait handle.        */ 
			est_job_interarrival_time = qwait_handle_ptr->est_job_inter_arrvl_proc (est_job_work_proc_state, 
				est_job_arrival_rate, mini_sim_time);
			}
		else
			{
			/* There is non-zero routed bgutil traffic. Use the next arrival time */
			/* from the composite list of routed bgutil traffic arrivals.         */
			next_arrival_time = oms_bgutil_next_pkt_arrv_time_compute (bgutil_routed_state_ptr, 
				qwait_handle_ptr->est_start_time, est_end_time);
			est_job_interarrival_time = next_arrival_time - mini_sim_time;
			}
		
		/* Move mini_sim_time forward to the job arrival time. */
         mini_sim_time += est_job_interarrival_time;
         }
 
     /* At this point, mini_sim_time is the arrival time of the first "estimation" job past est_end_time. */
     /* We have not yet serviced the q for the time between the previous "estimation" arrival and */
     /* est_end_time.  First, determine the time of our previous arrival.  */
     prev_est_job_arrival_time = mini_sim_time - est_job_interarrival_time;
     
	 /* If bgutil is responsible for removing processed traffic */
	 if (outgoing_traffic)
		 {
		 /* Secondly, service the q for the interval between the last arrival and the end of our mini sim. */
         total_work_in_q = SERVICE_Q (total_work_in_q, est_end_time - prev_est_job_arrival_time); 
		 }
 
     /* At this point, total_work_in_q is valid for est_end_time, and includes both */
     /* "estimation" work and any remaining residual work.  We want to return only the */
     /* "estimation" work (total_work_in_q minus any remaining residual work). */
 
	 /* If bgutil is responsible for removing processed traffic */
	 if (outgoing_traffic)
		 {
		 /* Calculate remaining residual work, which is the  */
		 /* initial residual work (qwait_handle_ptr->residual_work_in_q) */
		 /* remaining after the estimation interval has passed. */
		 residual_work_in_q_remaining = SERVICE_Q (qwait_handle_ptr->residual_work_in_q, 
			 est_end_time - qwait_handle_ptr->est_start_time);
		 }
	 else
		 residual_work_in_q_remaining = qwait_handle_ptr->residual_work_in_q;
     
     /* Calculate estimation work in the q at est_end_time. */
     est_work_in_q = total_work_in_q - residual_work_in_q_remaining;
     
	 /* Save state for the next call to this procedure. */
         
	 /* We will start the next mini sim at the "estimation" job arrival time that */
	 /* took us past the current est_end_time, which is the current mini_sim_time. */
     qwait_handle_ptr->est_start_time = mini_sim_time;
 
     /* Save the current estimation end time. */
     qwait_handle_ptr->prev_est_end_time = est_end_time;
 
	 /* Calculate and save the residual work (at this est_end_time) for */
	 /* the next call to this procedure. */
	 /* We want all the work that must be serviced before the next job can start service: */
	 /*                      the remaining residual work from the start of this call */
	 /*                      the "estimation" work in the q at est_end_time */
	 /*                      the new external work, which is inserted into the q at est_end_time */
	 /* The next call will use prev_est_end_time and the residual work at prev_est_end_time */
	 /* to calculate the initial residual work for that call. */
     qwait_handle_ptr->residual_work_in_q = total_work_in_q + new_work;
 
	 /* return the "estimation" work in the q */
	 FRET (est_work_in_q)
	 }			 


static void
oms_bgutil_link_stats_update (double  end_time, double tx_delay, 
	void * est_job_work_proc_state, Qwhandle* qwait_handle_ptr)
	{
	/* The procedure updates the link throughput and utilization statistics with values  */
	/* caused by background utilization. Unlike the oms_bgutil_qwait_estimate and        */
	/* op_dis_qwait_estimate functions, this procedure does not perform any bgutil delay */
	/* estimation. This procedure can be called as an alternative to these functions in  */
	/* case we do not want to include  bgutil delay on transmitters to avoid double      */
	/* counting (delay an explicit packet due to background traffic even though it has   */
	/* already been delayed in some queuing environment configured at a higher layer).   */

	OmsT_Bgutil_Link_Work_Proc_State* 	link_proc_state_ptr;
	int								    intrvl_index;
	double								spec_utilization;
	double                              start_time; 
	double								backdate_time;
	int								    num_stat_updates;
	double						  		segment_duration;
	double								segment_utilization;
	Objid								tx_ch_objid;
	double								tx_drate;
	double								est_job_work_mean;
	double								busy_duration;
	double								num_bits;
	double								num_pks;
	double								spec_routed_utilization;
	double								spec_static_utilization;
	OmsT_Bgutil_Static_State*			bgutil_static_state_ptr;
	int 								index;
	int								    index_max;
	OmsT_Bgutil_Static_Elem* 		  	static_array;	
	OmsT_Pipeline_Channel_State*		chan_state_ptr;	
	char								msg0[512];
	    
     FIN (oms_bgutil_link_stats_update (end_time,tx_delay, est_job_work_proc_state, qwait_handle_ptr));

	 /* Set the start of our new stat update interval. */
	 start_time = qwait_handle_ptr->prev_est_end_time;
	 	 
	 /* Save state for the next call to this procedure. */
	 qwait_handle_ptr->prev_est_end_time = end_time + tx_delay;
	 
	/* Cast to a link_proc_state_ptr. */
	 link_proc_state_ptr = (OmsT_Bgutil_Link_Work_Proc_State *) est_job_work_proc_state;
			
	 /* Get a local copy of the bgutil_static_state_ptr. */
	 bgutil_static_state_ptr = link_proc_state_ptr->bgutil_static_state_ptr;
			
	 /* Get the specified routed utilization. */
	 spec_routed_utilization = link_proc_state_ptr->base_state.routed_background_utilization;

	 /* Get the transmit channel object id. */
	 tx_ch_objid = link_proc_state_ptr->tx_ch_objid;
			
	 /* For the static utilization, we will use a weighted average 	*/
	 /* of the static utilization over the entire interval.			*/
	 spec_static_utilization = 
		 oms_bgutil_static_utilization_weighted_av_get (bgutil_static_state_ptr, 
			 start_time, end_time, &index);
	 
	 /* Add together the routed and the static utilizations and 	*/
	 /* make sure it is a legal value.							*/
	 spec_utilization = spec_routed_utilization + spec_static_utilization;
	
	 /* Get pointer to the pipeline channel state, if it exists */
	 chan_state_ptr = (OmsT_Pipeline_Channel_State*) op_ima_obj_state_get (tx_ch_objid);

	if (OPC_TRUE == ltrace_peakinfo_active)
		{
		sprintf(msg0,
			"oms_bgutil_link_stats_update calling link_report_peak_info_update (1): tx_ch_objid = %d, start time = %f, end time = %f",
			tx_ch_objid, start_time, end_time);	 
		op_prg_odb_print_major (msg0, OPC_NIL);
		}
	 /* Update the peak usage seen on this link so far, if needed.	*/
	 oms_bgutil_link_report_peak_info_update (chan_state_ptr, start_time, end_time);	 

	 /* Report a warning if the utilization can cause unstable queueing.*/
	 if (spec_utilization >= 1.0)
		 {
		 /* Report a simulation log. */
		 if (link_proc_state_ptr->base_state.reported_capping_bgutil == OPC_FALSE)
			 {
			 oms_bgutil_nl_cap_link_bgutil (tx_ch_objid, spec_utilization);
			      
			 /* Don't report again for this object.	*/
			 link_proc_state_ptr->base_state.reported_capping_bgutil = OPC_TRUE;
			 }
		 }
	 
	 /* Save vaules we are going to use for stat updates. */
	 tx_drate = link_proc_state_ptr->base_state.processing_rate;
	 est_job_work_mean = link_proc_state_ptr->base_state.est_job_work_mean;
	 if (bgutil_static_state_ptr != OPC_NIL)
		 {
		 index = bgutil_static_state_ptr->cur_index;
		 index_max = bgutil_static_state_ptr->index_max;
		 static_array = bgutil_static_state_ptr->array;
		 }
	 else
		 {
		 index = 0;
		 index_max = -1;
		 static_array = OPC_NIL;
		 }
	 
	 /* Now do a backdating of link statistics for this interval. 	*/
	 if (spec_utilization >= 1.0)
		 {
		 /* The link will be fully utilized	during this interval. */
		 /* Convert to total bits and total packets. */
		 num_bits = tx_drate * (end_time - start_time);
		 
		 if (est_job_work_mean == 0.0)
			 {
			 num_pks = 0.0;
			 }
		 else
			 {
			 num_pks = (end_time - start_time) / est_job_work_mean;
			 }
		 
		 /* Update the builtin link stats. */
		 op_ima_obj_event_notify (tx_ch_objid,
			 OPC_IMA_PTTXCH_EVENT_PK_DEQUEUE,
			 start_time,
			 end_time, 
			 num_bits,
			 num_pks);

 		/* Record peak usage information on this link, if necessary.	*/
		if (OPC_TRUE == ltrace_peakinfo_active)
			{
			sprintf(msg0,
				"oms_bgutil_link_stats_update calling link_report_peak_info_update (2): tx_ch_objid = %d, start time = %f, end time = %f",
				tx_ch_objid, start_time, end_time);	 
			op_prg_odb_print_major (msg0, OPC_NIL);
			}
		oms_bgutil_link_report_peak_info_update (chan_state_ptr, start_time, end_time);	
				
		 /* Record the time of the last stat update. */
		 link_proc_state_ptr->last_stat_update_time = end_time;
		 
		 /* Reset the accumulated_tx counter. */
		 link_proc_state_ptr->accumulated_tx_time = 0.0;
		 
		 /* We are done. */
		 FOUT;
		 }
	 
	 /* Otherwise, update the link stats for the rest of the interval. */
	 /* We are going to divide this interval into segments and do a    */
	 /* statistic update for each segment. Statistics updateed are bit */
	 /* throughput, packet throughput, and utilization.                */
	 
	 /* Determine how many stat updates we have since our last stat update. 	*/
	 num_stat_updates = oms_bgutil_num_updates_get (end_time - start_time);
	 
	 /* We divide the entire period into num_stat_updates segments	*/
	 /* which will each contain one duty cycle where we set the		*/ 
	 /* utilization first to 1.0 and then to 0.0.					*/
	 segment_duration = (end_time - start_time) / num_stat_updates; 
	 	
	 /* Increment the accumulated_tx_time. The explicit packet tx_time   */
	 /* needs to be accounted for when calculating the loading caused by */
	 /* bgutil traffic. We accumulate the tx_values in case of multiple  */
	 /* back-to-back explicit packets (segment_duration is zero).        */ 
	 link_proc_state_ptr->accumulated_tx_time += tx_delay;
	 
	 if (segment_duration > 0)
		 {
		 /* Prepare for the loop. */
		 backdate_time = start_time;
		 
		 /* Loop.  One duty cycle per interval. */
		 for (intrvl_index = 0; intrvl_index < num_stat_updates; intrvl_index++)
			 {
			 
			 if (index_max < 0)
				 {
				 /* No static utilzation specified. */
				 spec_static_utilization = 0.0;
				 }
			 else
				 {
				 /* Get the static background utilization which is valid over this interval. */
				 if (static_array [index].time <= start_time &&
					 (index_max == index ||
						 static_array [index + 1].time > end_time)) 
					 {
					 /* We don't straddle any changes in the static utilization. */
					 spec_static_utilization = static_array [index].utilization;
					 }
				 else
					 {
					 /* Get a weighted average of the different static utilization. */
					 spec_static_utilization = oms_bgutil_static_utilization_weighted_av_get (bgutil_static_state_ptr, 
						 backdate_time, backdate_time + segment_duration, &index);
					 }
				 }
			 
			 /* Calculate the total specified utilization for this duty cycle. */
			 spec_utilization = spec_static_utilization + spec_routed_utilization;
			 
			 if (spec_utilization == 0.0)
				 {
				 /* Continue with the next interation of the loop. */
				 /* Move forward to the next segment. */
				 backdate_time += segment_duration;
				 
				 continue;
				 }
			 
			 /* Cap the utilization.  This value of the utilization	*/
			 /* is only used for the updating the stats (i.e. it is 	*/
			 /* not used to calculate the work in the q), so we don't*/
			 /* bother reporting a simulation log here.				*/
			 if (spec_utilization > 1.0)
			 	 spec_utilization = 1.0;
			 
			 /* Each segment will have its own utilization based 	*/
			 /* on the specified utilization.						*/
			 segment_utilization = oms_bgutil_dist_uniform_utilization (spec_utilization, OMSC_BGUTIL_DIST_FACTOR);
			 
			 /* Each segment should be busy for the segment length 	*/
			 /* multiplied by the utilization of that segment.		*/			 
			 if (intrvl_index == (num_stat_updates - 1))
				 {
				 /* Last iteration.*/
				 
				 /* Include the accumulated tx_time in the bgutil traffic utilization calculation.   */
				 /* The explicit packet tx_time needs to be added to the segment duration. Otherwise */
				 /* it will go unaccounted for and the bgutil utilization will be too low. 	         */

				 busy_duration = segment_utilization * (segment_duration + link_proc_state_ptr->accumulated_tx_time); 
				 
				 if (busy_duration > segment_duration)
					 {	
					 /* Some of the accumulated tx_time could not be accounted for. Roll it over. */
					 link_proc_state_ptr->accumulated_tx_time = busy_duration - segment_duration;
					 }	 
				 else
					 {
					 /* All accumulated tx_time has been accounted for. Reset it. */
					 link_proc_state_ptr->accumulated_tx_time = 0.0;
					 }
				 }
			 else
				 {
				 busy_duration = segment_duration * segment_utilization;
				 }

			 
			 /* Cap the busy_duration. */
			 if (busy_duration > segment_duration)
				 busy_duration = segment_duration;
			 
			 
			 num_bits = tx_drate * busy_duration;
			 
			 if (est_job_work_mean == 0.0)
				 {
				 num_pks = 0.0;
				 }
			 else
				 {
				 num_pks = busy_duration / est_job_work_mean;
				 }
			 
			 op_ima_obj_event_notify (tx_ch_objid,
				 OPC_IMA_PTTXCH_EVENT_PK_DEQUEUE,
				 backdate_time,
				 backdate_time + busy_duration,
				 num_bits,
				 num_pks);

			 /* Record peak usage information on this link, if necessary.	*/
			if (OPC_TRUE == ltrace_peakinfo_active)
				{
				sprintf(msg0,
					"oms_bgutil_link_stats_update calling link_report_peak_info_update (3): tx_ch_objid = %d, start time = %f, end time = %f",
					tx_ch_objid, backdate_time, backdate_time + busy_duration);  
				op_prg_odb_print_major (msg0, OPC_NIL);
				}
			 oms_bgutil_link_report_peak_info_update (chan_state_ptr, backdate_time, backdate_time + busy_duration);  
			 
			 /* Move forward to the next segment. */
			 backdate_time += segment_duration;
			 }	
		 
		 /* Record the time of the last stat update. */
		 link_proc_state_ptr->last_stat_update_time = end_time;
		 }
	 
	 FOUT;
	 }

OpT_Int8
oms_bgutil_link_report_sim_attr_get (void)
	{
	static OpT_Int8 link_report_setting = OMSC_BGUTIL_LINK_REPORT_UNKNOWN;
	int				attr;

	/** Read the sim attr that specifies if and when link reports must be generated. **/
	FIN (oms_bgutil_link_report_sim_attr_get ());

	if (OMSC_BGUTIL_LINK_REPORT_UNKNOWN == link_report_setting)
		{
		if (op_ima_sim_attr_exists ("Link Usage Report"))
			{
			op_ima_sim_attr_get_int32 ("Link Usage Report", &attr);
			link_report_setting = (OpT_Int8) attr;
			}
		else
			link_report_setting = OMSC_BGUTIL_LINK_REPORT_DISABLED;
		}
	
	FRET (link_report_setting);
	}

static void
oms_bgutil_link_report_traffic_info_get ( OmsT_Pipeline_Channel_State* chstate_ptr,
	double* datarate_mbps_ptr,							/* output */
	double* flow_mbps_ptr,								/* output */
	double* util_ptr,									/* output */
	double* static_mbps_ptr,							/* output */
	double* explicit_mbps_ptr,							/* output */
	List* flow_info_lptr)								/* output */
	{
	/** Retrieve flow information from the channel state. Depending on the report setting,	**/
	/** the current information or the peak information is displayed.						**/
	/** This is called for each direction on a link.										**/
	/** It is called only if report_setting is OMSC_BGUTIL_LINK_REPORT_ALL_PEAK				**/
	/** chstate_ptr->peak_usage_info_ptr must be valid.  How do we know this???????????		**/
	FIN (oms_bgutil_link_report_traffic_info_get ());

	*datarate_mbps_ptr = chstate_ptr->data_rate / 1000000.0;
	op_prg_list_init (flow_info_lptr);

	/* Peak information is stored in a special data structure inside the channel state.	*/

	/* The peak usage information is tracked in a structure inside the channel state.	*/
	/* The reports, utilization is displayed as percentage of link BW.					*/	
	*util_ptr = chstate_ptr->peak_usage_info_ptr->run_peak_total_util * 100.0;
	*flow_mbps_ptr =  (*util_ptr) * (*datarate_mbps_ptr) / 100.0;
	*static_mbps_ptr = chstate_ptr->peak_usage_info_ptr->run_peak_static_util * (*datarate_mbps_ptr);
	*explicit_mbps_ptr = chstate_ptr->peak_usage_info_ptr->run_peak_explicit_util * (*datarate_mbps_ptr);
	
	/* The peak usage info structure has already got a list with details of the 	*/
	/* contributing flows. This list must be transferred to the list passed in by	*/
	/* the calling function.														*/
	op_prg_list_elems_copy (&(chstate_ptr->peak_usage_info_ptr->run_peak_flow_list), flow_info_lptr);

	/* The contents will be destroyed by the calling function (since both lists now contain	*/
	/* the same elements). However, we need to free the list cells and the list itself.		*/
	/* In order to speed things up, we will NOT be freeing this list since we know that		*/
	/* this function is being called at end of simulation and hence all memory is going to	*/
	/* be freed shortly anyway.																*/
	/* IF IN THE FUTURE THIS FUNCTION IS CALLED PRIOR TO ENDSIM, THIS MEMORY MUST BE FREED.	*/

	FOUT;
	}

static void
oms_bgutil_link_report_flow_list_build (OmsT_Bgutil_Routed_State* routed_bgutil_state_ptr, List* flow_info_lptr)
	{
	int								num_sources, num_flows_per_src, src_index, flow_index;
	OmsT_Bgutil_Src_Elem*			src_elem_ptr;
	OmsT_Bgutil_Routed_Elem*		routed_elem_ptr;
	OmsT_Bgutil_Link_Flow_Info      *flow_info_ptr;
	List*							src_elem_lptr = OPC_NIL;
	Objid							flow_objid;
	int								type;

	/** Function creates a flow info list.											**/
	/** The elements of this list are all type OmsT_Bgutil_Link_Flow_Info, 3-tuples	**/
	/** containing (flow_objid, vc_objid, traffic_bps).								**/
	/** This list can be a saved in order to remember the peak usage, or it			**/
	/** can be used immediately to create a report of the current usage.			**/
	/** Transfers the contents of the routed bgutil state into a flow info list.	**/
	/** This flow info list is later parsed to report link usage information.		**/
	FIN (oms_bgutil_link_report_flow_list_build ());

	src_elem_lptr =  &(routed_bgutil_state_ptr->table.hash);

	num_sources = op_prg_list_size (src_elem_lptr);

	for (src_index = 0; src_index < num_sources; src_index++)
		{
		src_elem_ptr = (OmsT_Bgutil_Src_Elem *) op_prg_list_access (src_elem_lptr, src_index);

		type = op_id_to_type (src_elem_ptr->src_objid);

		if ((type == OPC_OBJTYPE_DEMAND_FLOW) || (type == OPC_OBJTYPE_DEMAND_CONN))
			flow_objid = src_elem_ptr->src_objid;
		else
			flow_objid = OPC_OBJID_INVALID;

		num_flows_per_src = op_prg_list_size (&(src_elem_ptr->list));

		for (flow_index = 0; flow_index < num_flows_per_src; flow_index++)
			{
			routed_elem_ptr = (OmsT_Bgutil_Routed_Elem *) op_prg_list_access (&(src_elem_ptr->list), flow_index);

			flow_info_ptr = (OmsT_Bgutil_Link_Flow_Info *) op_prg_mem_alloc (sizeof (OmsT_Bgutil_Link_Flow_Info));
			flow_info_ptr->flow_objid = flow_objid;
			flow_info_ptr->vc_objid = routed_elem_ptr->vc_objid;
			flow_info_ptr->traffic_bps = routed_elem_ptr->bits_per_sec;
			
			oms_bgutil_link_report_flow_info_insert (flow_info_lptr, flow_info_ptr); 
			}
		}
	FOUT;
	}

static void
oms_bgutil_link_report_flow_info_insert (List* flow_info_lptr, OmsT_Bgutil_Link_Flow_Info* flow_info_ptr)
	{
	int							num_flows, flow_index;
	OmsT_Bgutil_Link_Flow_Info*	cur_flow_info_ptr;

	/** Add flow info to a container list. If an object already exists for this	**/
	/** demand, add the new object's magnitude to the existing one.				**/
	FIN (oms_bgutil_link_report_flow_info_insert ());

	num_flows = op_prg_list_size (flow_info_lptr);

	for (flow_index = 0; flow_index < num_flows; flow_index++)
		{
		cur_flow_info_ptr = (OmsT_Bgutil_Link_Flow_Info *) op_prg_list_access (flow_info_lptr, flow_index);

		if ((cur_flow_info_ptr->flow_objid == flow_info_ptr->flow_objid) &&
			(cur_flow_info_ptr->vc_objid == flow_info_ptr->vc_objid))
			{
			/* Found an object belonging to the same flow. Add the magnitude of the new	*/
			/* object to the existing object instead of creating duplicates.			*/
			cur_flow_info_ptr->traffic_bps += flow_info_ptr->traffic_bps;
			op_prg_mem_free (flow_info_ptr);
			FOUT;
			}
		}

	/* We have gone through the list without finding a match. Add new object to the list.	*/
	op_prg_list_insert (flow_info_lptr, flow_info_ptr, OPC_LISTPOS_TAIL);
	
	FOUT;
	}

static void
oms_bgutil_link_report_group_info_insert (List* group_info_lptr, OmsT_Bgutil_Group_Flow_Info* new_group_info_ptr)
	{
	int								num_flows, flow_index;
	OmsT_Bgutil_Group_Flow_Info*	cur_group_info_ptr;

	/** Add flow info to a container list. If an object already exists for this	**/
	/** demand, add the new object's magnitude to the existing one.				**/
	FIN (oms_bgutil_link_report_group_info_insert ());

	num_flows = op_prg_list_size (group_info_lptr);

	for (flow_index = 0; flow_index < num_flows; flow_index++)
		{
		cur_group_info_ptr = (OmsT_Bgutil_Group_Flow_Info *) op_prg_list_access (group_info_lptr, flow_index);

		if (strcmp (cur_group_info_ptr->group_name, new_group_info_ptr->group_name) == 0)
			{
			/* Found an object belonging to the same group. Add the magnitude of the new	*/
			/* object to the existing object instead of creating duplicates.				*/
			cur_group_info_ptr->traffic_bps += new_group_info_ptr->traffic_bps;
			op_prg_mem_free (new_group_info_ptr);
			FOUT;
			}
		}

	/* We have gone through the list without finding a match. Add new object to the list.	*/
	op_prg_list_insert (group_info_lptr, new_group_info_ptr, OPC_LISTPOS_TAIL);
	
	FOUT;
	}


/** Update the peak usage seen by this link (transmitter), if necessary.	**/
static void
oms_bgutil_link_report_peak_info_update (
	OmsT_Pipeline_Channel_State*	chan_state_ptr,
	double traffic_start_time,
	double traffic_end_time)
	{
	double							latest_total_util;
	double							diff;
	double							static_peak_start_time, static_peak_end_time, peak_static_util;	
	double							routed_bgutil;
	OmsT_Bgutil_Link_Usage_Info		*puip;
	Boolean							clipped = OPC_FALSE;
	
	/** Update the peak usage seen by this link (transmitter), if necessary.	**/
	FIN (oms_bgutil_link_report_peak_info_update ());

	/* We may not be keeping track of the peak information.	*/
	if (chan_state_ptr == OPC_NIL)
		FOUT;
	puip = chan_state_ptr->peak_usage_info_ptr;
	if (puip == OPC_NIL)
		FOUT;

	if (OPC_TRUE == ltrace_peakinfo_active)
		{
		printf("report_peak_info_update: ptr = " VOSC_PTR_FMT " name = %s time %f to %f, current peak %f at %f to %f\n",
			chan_state_ptr, chan_state_ptr->node_link_name_str, traffic_start_time, traffic_end_time,
			puip->flow_peak_total_util, puip->flow_peak_start_time, puip->flow_peak_end_time);
		}
	if (traffic_start_time > traffic_end_time)
		{
		char							msg0[512];
		sprintf(msg0, "start time = %f end time = %f",
		traffic_start_time, traffic_end_time);
		op_sim_error(OPC_SIM_ERROR_DIAGNOSTIC,
			"link_report_peak_info_update:  time is flowing backward!", msg0);
		}

	/* Calls to oms_bgutil_long_interval_work_in_queue () mess up our sequencing,	*/
	/* so clip the time according to our bucket. 									*/
	if (traffic_start_time < puip->current_bucket_start_time)
		{
		traffic_start_time = puip->current_bucket_start_time;
		clipped = OPC_TRUE;
		}
	if (traffic_end_time > puip->current_bucket_end_time)
		{
		traffic_end_time = puip->current_bucket_end_time;
		clipped = OPC_TRUE;
		}

	if (OPC_TRUE == ltrace_peakinfo_active)
		{
		printf("   clipped time to (%f to %f), bucket time = (%f to %f)\n",
			traffic_start_time, traffic_end_time,
			puip->current_bucket_start_time, puip->current_bucket_end_time);
		}

	/* Remember where we left off. */
	puip->last_peak_info_update_time = traffic_end_time;

	/* Get the peak level of static utilization seen in the update interval.	*/
	oms_bgutil_link_report_static_peak_interval_get (chan_state_ptr->static_bgutil_state_ptr, 
		traffic_start_time, traffic_end_time, &peak_static_util,
		&static_peak_start_time, &static_peak_end_time);

	routed_bgutil = chan_state_ptr->routed_bgutil_state_ptr->table.total_utilization;

	latest_total_util = routed_bgutil + peak_static_util;
	if (OPC_TRUE == ltrace_peakinfo_active)
		{
		printf("   routed_bgutil = %f, peak_static_util = %f, total = %f, static peak time = (%f to %f)\n",
			routed_bgutil, peak_static_util, latest_total_util, static_peak_start_time, static_peak_end_time);
		}

	/* If the latest usage is higher than what we have on record, our records need to be updated.	*/
	/* We use a precision of 1e-9 to avoid floating point precision errors.							*/
	diff = latest_total_util - puip->flow_peak_total_util;

	if (fabs (diff) <= 1e-9)
		{
		/* The two values are equal.The utilization level has not changed. 		*/
		/* If this interval is a continuation of the previous peak interval,	*/
		/* we will report the two as a single period, since it is in fact a		*/
		/* single interval of constant (peak) utilization. The end time of the	*/
		/* previous period and the start time of the next period will have a	*/
		/* slight gap due to the way in which bgutil functions are called.		*/
		if (fabs (puip->flow_peak_end_time - static_peak_start_time) < 5.0)
			{
			if (OPC_TRUE == ltrace_peakinfo_active)
				{
				printf("report_peak_info_update: case 1: extending peak_flow_end_time to %f\n", static_peak_end_time);
				printf("  previous flow_peak_start_time = %f, peak_flow_end_time = %f\n",
					puip->flow_peak_start_time, puip->flow_peak_end_time);
				}
			puip->flow_peak_end_time = static_peak_end_time;
			}
		else if (OPC_TRUE == ltrace_peakinfo_active)
				{
				printf("report_peak_info_update: case 1a: equal, but not extending.  flow peak end time %f and static peak start time %f\n",
					puip->flow_peak_end_time, static_peak_start_time);
				}
		
			
		}
	else if (diff > 0)
		{
		/* The new value is higher. We are seeing a new peak.	*/
		puip->flow_peak_total_util = latest_total_util;
		puip->flow_peak_static_util = peak_static_util;
		puip->flow_peak_start_time = static_peak_start_time;
		puip->flow_peak_end_time = static_peak_end_time;
		if (OPC_TRUE == ltrace_peakinfo_active)
			{
			printf("report_peak_info_update: case 2: new peak, static peak times are %f to %f\n",
				static_peak_start_time, static_peak_end_time);
			}

		/* Free the existing contents of the flow list since that info is stale.	*/
		prg_list_free (&(puip->flow_peak_list));

		/* If routed utilization exists at this time, a snapshot must be preserved for reporting purposes.	*/
		if (routed_bgutil > 0.0)
			oms_bgutil_link_report_flow_list_build (chan_state_ptr->routed_bgutil_state_ptr, 
				&(puip->flow_peak_list));
		}
	else if (OPC_TRUE == ltrace_peakinfo_active)
		{
		printf ("NOT updating peak util: old util : %f new util %f time: %f\n\n", 
			puip->flow_peak_total_util, latest_total_util, 
			puip->flow_peak_end_time);
		}
	FOUT;
	}

/* This function is called from oms_bgutil_link_stat_external_update () only if	*/
/* oms_bgutil_link_report_sim_attr_get () == OMSC_BGUTIL_LINK_REPORT_ALL_PEAK.	*/
static void
oms_bgutil_link_reports_export (Objid link_objid)
	{
	OmaT_Ot_Table					*summary_table_ptr;
	char							link_name [256], link_hname [OMSC_HNAME_MAX_LEN];
	OmaT_Ot_Writer*					ot_writer_ptr;
	OmsT_Pipeline_Channel_State		*a_chstate_ptr, *b_chstate_ptr = OPC_NIL;
	int								tx_count;
	Objid							tx_objid, txch_comp_objid, txch_objid, node_objid, rx_objid;
	char							a_name [256], b_name [256];
	char							dir_str [520];	
	
	/** Write out the summary, flows, applications and service classes reports for the link.	**/
	FIN (oms_bgutil_link_reports_export ());

	/********************************************************************************************/
	/* STEP 0: PRE-PROCESSING.																	*/	
	/********************************************************************************************/
	ot_writer_ptr = Oms_Ot_File_Get ();
	oms_tan_hname_get (link_objid, link_hname);
	op_ima_obj_attr_get_str (link_objid, "name", 256, link_name);

	tx_count = op_topo_assoc_count (link_objid, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_PTTX);

	if (tx_count == 0)
		FOUT;
	
	/* We consider the first channel of each transmitter.	*/
	tx_objid = op_topo_assoc (link_objid, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_PTTX, 0);
	op_ima_obj_attr_get (tx_objid, "channel", &txch_comp_objid);
    txch_objid = op_topo_child (txch_comp_objid, OPC_OBJTYPE_PTTXCH, 0);	
	a_chstate_ptr = (OmsT_Pipeline_Channel_State*) op_ima_obj_state_get (txch_objid);
	node_objid = op_topo_parent (tx_objid);
	op_ima_obj_attr_get_str (node_objid, "name", 256, a_name);

	/* Second transmitter is present only for a duplex link.	*/
	if (tx_count > 1)
		{
		tx_objid = op_topo_assoc (link_objid, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_PTTX, 1);
		op_ima_obj_attr_get (tx_objid, "channel", &txch_comp_objid);
	  	txch_objid = op_topo_child (txch_comp_objid, OPC_OBJTYPE_PTTXCH, 0);		
		b_chstate_ptr = (OmsT_Pipeline_Channel_State*) op_ima_obj_state_get (txch_objid);
		node_objid = op_topo_parent (tx_objid);
		op_ima_obj_attr_get_str (node_objid, "name", 256, b_name);
		}
	else
		{
		/* This is a simplex link. The name of the receiving site is obtained by 	*/
		/* determining the outgoing association of the link.						*/
		rx_objid = op_topo_assoc (link_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTRX, 0);
		node_objid = op_topo_parent (rx_objid);
		op_ima_obj_attr_get_str (node_objid, "name", 256, b_name);
		}

	/********************************************************************************************/
	/* STEP 1: CREATE TABLE																		*/
	/********************************************************************************************/
	summary_table_ptr = Oma_Ot_Writer_Table_Add (ot_writer_ptr,
		OmaC_Table_Type_Link,
		PRGC_NIL,
		link_hname,
		"Performance.Link Usage - Peak",
		link_report_summary_template_ptr);

	/* Global table fields also have to be set.	*/
	op_ima_obj_attr_get_str (link_objid, "name", 256, link_name);
	Oma_Ot_Table_Cell_Value_Set (global_link_usage_ot_ptr, "Link Name",	link_name);

	/********************************************************************************************/
	/* STEP 2: FORWARD DIRECTION.																*/
	/********************************************************************************************/

	if (OPC_NIL != a_chstate_ptr)
		{
		sprintf (dir_str, "%s --> %s", a_name, b_name);
		oms_bgutil_link_report_summary_info_write (summary_table_ptr, a_chstate_ptr, 
			link_hname, dir_str, OPC_TRUE /* fwd dir */);
		}

	/********************************************************************************************/
	/* STEP 3: REVERSE DIRECTION (ONLY FOR DUPLEX LINKS).										*/
	/********************************************************************************************/
	if (OPC_NIL != b_chstate_ptr)
		{
		/* Blank row before writing reverse information.	*/
		Oma_Ot_Table_Row_Write (summary_table_ptr);

		sprintf (dir_str, "%s --> %s", b_name, a_name);
		oms_bgutil_link_report_summary_info_write (summary_table_ptr, b_chstate_ptr, 
			link_hname, dir_str, OPC_FALSE /* not fwd dir */);
		}

	/********************************************************************************************/
	/* STEP 4: ADD LINK FROM GLOBAL TABLE TO LOCAL TABLE.										*/
	/********************************************************************************************/

	Oma_Ot_Table_Cell_Value_Set (global_link_usage_ot_ptr, "Details", "Details");
	oms_bgutil_link_report_hot_link_create (global_link_usage_ot_ptr, "Details", link_hname, "Performance.Link Usage - Peak");

	Oma_Ot_Table_Row_Write (global_link_usage_ot_ptr);

	FOUT;
	}

static int
group_flow_info_compare (const void *p1, const void *p2)
	{
	return strcmp (((OmsT_Bgutil_Group_Flow_Info *)p2)->group_name, ((OmsT_Bgutil_Group_Flow_Info *)p1)->group_name);
	}

/** Called from oms_bgutil_link_reports_export () to output summary information	**/
/** for a link in a particular direction										**/
/* chstate_ptr->peak_usage_info_ptr must be valid.  How do we know this??????????? */
static void
oms_bgutil_link_report_summary_info_write (
	OmaT_Ot_Table* summary_table_ptr,					/* output */
	OmsT_Pipeline_Channel_State* chstate_ptr, 			/* input */
	const char* link_hname,								/* input: full hierarchical name */
	const char* dir_str,								/* input: direction string */
	Boolean fwd_dir)									/* input: TRUE for forward direction */
	{
	double							datarate_mbps, flow_mbps, util, static_mbps;	
	char							str [520], util_field_name [32], throughput_field_name [32];
	List							flow_list, app_list, cos_list;
	double							cur_time;
	double							explicit_mbps;
	OmsT_Bgutil_Link_Usage_Info		*puip;
	char							msg0 [512];
	char							msg1 [512];
	
	/** Write out the summary information for a link in a given direction.	**/
	FIN (oms_bgutil_link_report_summary_info_write ());

	puip= chstate_ptr->peak_usage_info_ptr;

	/* In case the simulation was prematurely stopped, make the bucket end time accurate. */
	cur_time = op_sim_time ();
	if (puip->current_bucket_end_time > cur_time)
		puip->current_bucket_end_time = cur_time;

	
	/* We are at the end of simulation.														*/
	/* In oms_bgutil_link_stat_external_update (), if there was a current bucket with		*/
	/* traffic and it was not the very last bucket, it was processed.						*/
	/* After that, calls to oms_bgutil_long_interval_work_in_queue () brought our flow peak	*/
	/* up to date.  (There was nothing to reset it at bucket boundaries.)					*/
	/* At this point either:																*/
	/* 1.  The very last bucket has traffic.												*/
	/* or																					*/
	/* 2.  There is not explicit traffic in the current bucket or since, so the bucket		*/
	/*	   flow peak may be our overall peak.												*/

	if (puip->current_bucket_explicit_traffic != 0)
		{
		/* Now process the last bucket */
		oms_bgutil_process_app_bucket (chstate_ptr, cur_time);
		}
	else
		{
		/* Otherwise */
		oms_bgutil_process_flow_alone (chstate_ptr, cur_time);
		}

	/* Obtain information about traffic intensity.	*/
	oms_bgutil_link_report_traffic_info_get (chstate_ptr, &datarate_mbps,
	 &flow_mbps, &util, &static_mbps, &explicit_mbps, &flow_list);

	/* Classify the flow information based on application and ToS.	*/
	oms_bgutil_link_report_flow_info_classify (&flow_list, &app_list, &cos_list);


	/* Use the peak bucket application traffic hash table to add additional		*/
	/* entries to the app_list.													*/
	if (OPC_TRUE == ltrace_apptrack_active)
		{
		/* Print out debugging information. */
		sprintf (msg0, "link = %s, dir = %s", link_hname, dir_str);
		op_prg_odb_print_major ("Formatting the reports", msg0, OPC_NIL);
		}

	if (puip->run_peak_explicit_hash_ptr != OPC_NIL)
		{
		List							*expl_list;
		OmsT_Bgutil_Group_Flow_Info 	*app_info_ptr;
		OmsT_Bgutil_Explicit_Traffic 	*value_ptr;

		expl_list = prg_bin_hash_table_item_list_get (puip->run_peak_explicit_hash_ptr);
		if (expl_list == PRGC_NIL)
			{
			if (OPC_TRUE == ltrace_apptrack_active)
				{
				/* Print out debugging information. */
				sprintf (msg0, "The explicit traffic hash table is empty");
				op_prg_odb_print_minor (msg0, OPC_NIL);
				}
			}
		else
			{
			while (prg_list_size(expl_list) != 0)
				{
				value_ptr = (OmsT_Bgutil_Explicit_Traffic *) prg_list_remove(expl_list, OPC_LISTPOS_HEAD);

				app_info_ptr = (OmsT_Bgutil_Group_Flow_Info *) op_prg_mem_alloc (sizeof (OmsT_Bgutil_Group_Flow_Info));
				/* Call apptrack_type_name_get with the key to get the appl. name. */
				if (value_ptr->app_id == OPC_APPTRACK_APP_TYPE_INVALID ||
					OPC_NIL == (app_info_ptr->group_name = apptrack_type_name_get (value_ptr->app_id)))
					{
					app_info_ptr->group_name = prg_string_copy ("Explicit-Other");
					}
				/* Convert bytes into a rate, remembering that last bucket may be smaller. */
				app_info_ptr->traffic_bps = value_ptr->traffic_bytes / puip->run_peak_bucket_size;
				if (OPC_TRUE == ltrace_apptrack_active)
					{
					/* Print out debugging information. */
					sprintf (msg0, "Explicit traffic hash table entry: id = %d, traffic = %f",
						value_ptr->app_id, (double)value_ptr->traffic_bytes);
					sprintf (msg1, "Group name = %s, utilization = %f",
						app_info_ptr->group_name, app_info_ptr->traffic_bps);
					op_prg_odb_print_minor (msg0, msg1, OPC_NIL);
					}

				oms_bgutil_link_report_group_info_insert (&app_list, app_info_ptr);
				}
			prg_list_destroy(expl_list, OPC_FALSE);
			}
		}

	/* Sort the list of applications.										*/
	/* List elements are OmsT_Bgutil_Group_Flow_Info						*/

	op_prg_list_sort (&app_list, group_flow_info_compare);

	/* Direction.	*/
	Oma_Ot_Table_Cell_Value_Set (summary_table_ptr, "Direction", dir_str);

	/* Bandwidth.	*/
	sprintf (str, "%.3f", datarate_mbps);
	Oma_Ot_Table_Cell_Value_Set (summary_table_ptr, "Bandwidth (Mbps)", str);

	if (puip->run_peak_end_time != 0.0)
		{
		/* The peak end time will not be set correctly if the traffic never went down.	*/
		if (puip->run_peak_end_time  == -1.0)
			puip->run_peak_end_time = op_sim_time ();
		
		sprintf (str, "%.2f - %.2f", puip->run_peak_start_time, puip->run_peak_end_time);
		Oma_Ot_Table_Cell_Value_Set (summary_table_ptr, "Time Period for Peak", str);
		}
	else
		Oma_Ot_Table_Cell_Value_Set (summary_table_ptr, "Time Period for Peak", "N.A");

	/* Utilization.	*/
	sprintf (str, "%.2f", util);
	Oma_Ot_Table_Cell_Value_Set (summary_table_ptr, "Utilization (%)", str);

	/* Throughput.	*/
	sprintf (str, "%0.3f", flow_mbps);
	Oma_Ot_Table_Cell_Value_Set (summary_table_ptr, "Throughput (Mbps)", str);

	oms_bgutil_link_report_category_field_set (summary_table_ptr, "Traffic Flows", &flow_list, link_hname, datarate_mbps, static_mbps, dir_str);
	
	oms_bgutil_link_report_category_field_set (summary_table_ptr, "Applications", &app_list, link_hname, datarate_mbps, static_mbps, dir_str);

	oms_bgutil_link_report_category_field_set (summary_table_ptr, "Service Classes", &cos_list, link_hname, datarate_mbps, static_mbps, dir_str);

	oms_bgutil_link_report_traffic_types_table_build (summary_table_ptr, &flow_list, datarate_mbps,
		flow_mbps - static_mbps - explicit_mbps,/*!!! routed mbps */
		static_mbps, link_hname, dir_str, fwd_dir);

	/* FIELDS IN THE GLOBAL TABLE MUST ALSO BE SET.	*/

	if (fwd_dir)
		{
		strcpy (util_field_name, "Utilization Fwd (%)");
		strcpy (throughput_field_name, "Throughput Fwd (Mbps)");
		}
	else
		{
		strcpy (util_field_name, "Utilization Rtn (%)");
		strcpy (throughput_field_name, "Throughput Rtn (Mbps)");
		}
		
	/* Utilization.	*/
	sprintf (str, "%.2f", util);
	Oma_Ot_Table_Cell_Value_Set (global_link_usage_ot_ptr, util_field_name, str);
	
	/* Actual traffic magnitude.	*/
	sprintf (str, "%.3f", flow_mbps);
	Oma_Ot_Table_Cell_Value_Set (global_link_usage_ot_ptr, throughput_field_name, str);
	
	FOUT;
	}

static void 
oms_bgutil_link_report_flow_info_classify (List* flow_lptr, List* app_lptr, List* cos_lptr)
	{
	int								src_port, dest_port, cos, proto;
	int								num_flows, flow_index;
	OmsT_Bgutil_Group_Flow_Info		*app_info_ptr, *cos_info_ptr;
	OmsT_Bgutil_Link_Flow_Info		*flow_info_ptr;
	Objid							traff_char_objid;
	char							tech_str [32], str [128];	
	
	/** Classify flows into different application types or classes of service.	**/
	FIN (oms_bgutil_link_report_flow_info_classify ());

	op_prg_list_init (app_lptr);
	op_prg_list_init (cos_lptr);

	num_flows = op_prg_list_size (flow_lptr);

	for (flow_index = 0; flow_index < num_flows; flow_index++)
		{
		flow_info_ptr = (OmsT_Bgutil_Link_Flow_Info *) op_prg_list_access (flow_lptr, flow_index);
		app_info_ptr = (OmsT_Bgutil_Group_Flow_Info *) op_prg_mem_alloc (sizeof (OmsT_Bgutil_Group_Flow_Info));
		cos_info_ptr = (OmsT_Bgutil_Group_Flow_Info *) op_prg_mem_alloc (sizeof (OmsT_Bgutil_Group_Flow_Info));

		cos_info_ptr->traffic_bps = app_info_ptr->traffic_bps = flow_info_ptr->traffic_bps;

		if (flow_info_ptr->flow_objid != OPC_OBJID_INVALID)
			op_ima_obj_attr_get_str (flow_info_ptr->flow_objid, "technology", 32, tech_str);

		/* Flows generated due to app_bgutil do not have valid objid values. 	*/
		/* They are not categorized and will be later reported under the 		*/
		/* "Unknown" category. In addition to these, non-IP demands do not 		*/
		/* have an application and service class associated with them. They	are	*/
		/* also reported in the miscellaneous category.							*/
		if ((flow_info_ptr->flow_objid == OPC_OBJID_INVALID) ||
			(strcmp (tech_str, "IP") != 0))
			{
			cos_info_ptr->group_name = prg_string_copy ("Unknown");
			app_info_ptr->group_name = prg_string_copy ("Unknown");
			}
		else
			{
			/* Obtain the application type and class of service of this demand.	*/
			op_ima_obj_attr_get_int32 (flow_info_ptr->flow_objid, "Source Port", &src_port);
			op_ima_obj_attr_get_int32 (flow_info_ptr->flow_objid, "Destination Port", &dest_port);
			op_ima_obj_attr_get_int32 (flow_info_ptr->flow_objid, "Protocol", &proto);
			oms_sv_app_symbol_for_port_get (src_port, dest_port, proto, str);
			app_info_ptr->group_name = prg_string_copy (str);

			op_ima_obj_attr_get (flow_info_ptr->flow_objid, "Traffic Characteristics", &traff_char_objid);
			traff_char_objid = op_topo_child (traff_char_objid, OPC_OBJTYPE_GENERIC, 0);
			op_ima_obj_attr_get_int32 (traff_char_objid, "Type of Service", &cos);
			oms_sv_dscp_symbol_for_number_get (cos, str);
			cos_info_ptr->group_name = prg_string_copy (str);
			}
					
		oms_bgutil_link_report_group_info_insert (app_lptr, app_info_ptr);
		oms_bgutil_link_report_group_info_insert (cos_lptr, cos_info_ptr);
		}

	FOUT;
	}


static void
oms_bgutil_app_cos_table_write (OmaT_Ot_Table* table_ptr, List* elems_lptr,  double datarate_mbps, double static_mbps, 
	const char* table_name, const char* link_hname, int* count_ptr, Boolean app_table)
	{
	int									num_elems, elem_index;
	OmsT_Bgutil_Group_Flow_Info			*flow_info_ptr;
	char								str [256];
	double								other_bps = 0.0, other_mbps;
	OmaT_Ot_Writer*						ot_writer_ptr;
	const char* 						class_name;
	OmaT_Ot_Template*					template_ptr;
	
	/** Writes out rows corresponding to different applications or service classes,		**/
	/** from the given list of flows. Any flow that cannot be classified is added to	**/
	/** misc flows object passed to this function.										**/
	FIN (oms_bgutil_app_cos_table_write ());

	ot_writer_ptr = Oms_Ot_File_Get ();
	/* The table can be an application table or a service class table.	*/
	if (app_table)
		{
		class_name = "Application Name";
		template_ptr = link_report_apps_template_ptr;
		}
	else
		{
		class_name = "Service Class";
		template_ptr = link_report_cos_template_ptr;
		}

	table_ptr = Oma_Ot_Writer_Table_Add (ot_writer_ptr,
		OmaC_Table_Type_Link,
		PRGC_NIL,
		link_hname,
		table_name,
		template_ptr);

	*count_ptr = 0;
	num_elems = op_prg_list_size (elems_lptr);

	for (elem_index = 0; elem_index < num_elems; elem_index++)
		{
		flow_info_ptr = (OmsT_Bgutil_Group_Flow_Info *) op_prg_list_access (elems_lptr, elem_index);

		/* If the group name is known, the row can be written out. If the flow	*/
		/* could not be classified based on the ID, it is added to the last		*/
		/* category,  named "Unknown".											*/
		if (strcmp (flow_info_ptr->group_name, "Unknown") != 0)
			{	
			Oma_Ot_Table_Cell_Value_Set (table_ptr, class_name, flow_info_ptr->group_name);

			sprintf (str, "%.3f", flow_info_ptr->traffic_bps / 1000000.0);
			Oma_Ot_Table_Cell_Value_Set (table_ptr, "Traffic Volume (Mbps)", str);

			sprintf (str, "%.2f", flow_info_ptr->traffic_bps/(datarate_mbps * 1000000.0) * 100.0);
			Oma_Ot_Table_Cell_Value_Set (table_ptr, "Utilization (% of Link BW)", str);

			Oma_Ot_Table_Row_Write (table_ptr);

			/* Keep track of total number of distinct apps/service classes seen (that	*/
			/* we were able to categorize into a specific group).						*/
			(*count_ptr)++;
			}
		else
			{
			other_bps += flow_info_ptr->traffic_bps;
			}	
		}
	
	/* Baseline information is added to the other category.	*/
	other_mbps = other_bps/1000000.0 + static_mbps;

	/* All uncharacterized traffic is added to a single category.	*/
	if (other_mbps > 0)
		{
		(*count_ptr)++;
		Oma_Ot_Table_Cell_Value_Set (table_ptr, class_name, "Unknown");
		sprintf (str, "%.3f", other_mbps);
		Oma_Ot_Table_Cell_Value_Set (table_ptr, "Traffic Volume (Mbps)", str);
		sprintf (str, "%.2f", other_mbps/datarate_mbps * 100.0);
		Oma_Ot_Table_Cell_Value_Set (table_ptr, "Utilization (% of Link BW)", str);
		Oma_Ot_Table_Row_Write (table_ptr);
		}

	FOUT;
	}

static void 
oms_bgutil_link_report_traffic_flow_table_write (OmaT_Ot_Table* flows_table_ptr, List* flow_lptr, 
	double datarate_mbps, double vc_bw_mbps, double* other_bps_ptr, int *num_flows_ptr)
	{
	int									num_elems, elem_index;
	OmsT_Bgutil_Link_Flow_Info			*flow_info_ptr;
	char								str [256];
	Objid								src_node_objid, dest_node_objid, traff_char_objid;	
	int									cos, src_port, dest_port, proto;
	
	
	/** Used to generate a table for flows (just IP or ATM or both).	**/
	FIN (oms_bgutil_link_report_traffic_flow_table_write ());

	*num_flows_ptr = 0;
	*other_bps_ptr = 0.0;
	num_elems = op_prg_list_size (flow_lptr);

	for (elem_index = 0; elem_index < num_elems; elem_index++)
		{
		flow_info_ptr = (OmsT_Bgutil_Link_Flow_Info *) op_prg_list_access (flow_lptr, elem_index);

		if ((flow_info_ptr->flow_objid == OPC_OBJID_INVALID) ||
			(op_id_to_type (flow_info_ptr->flow_objid) == OPC_OBJTYPE_DEMAND_CONN))
			{
			*other_bps_ptr += flow_info_ptr->traffic_bps;
			continue;
			}

		(*num_flows_ptr)++;
		op_ima_obj_attr_get_str (flow_info_ptr->flow_objid, "name", 256, str);
		Oma_Ot_Table_Cell_Value_Set (flows_table_ptr, "Flow Name", str);

		src_node_objid = op_topo_assoc (flow_info_ptr->flow_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_NDFIX, 0);
		op_ima_obj_attr_get_str (src_node_objid, "name", 256, str);
		Oma_Ot_Table_Cell_Value_Set (flows_table_ptr, "Source Node", str);
	
		dest_node_objid = op_topo_assoc (flow_info_ptr->flow_objid, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_NDFIX, 0);
		op_ima_obj_attr_get_str (dest_node_objid, "name", 256, str);
		Oma_Ot_Table_Cell_Value_Set (flows_table_ptr, "Destination Node", str);
			
		/* Currently, source and destination addresses are to be written only for IP nodes.	*/
		/* The app type and service class are also available for only IP nodes.				*/
		op_ima_obj_attr_get_str (flow_info_ptr->flow_objid, "technology", 256, str);
		if (strcmp (str, "IP") == 0)
			{
			/* Get source and dest addresses from the demand. Since oms_basetraf code	*/
			/* sets these attributes if they are set to "Auto-assigned", we are 		*/
			/* guaranteed to find valid IP addresses on the attribute.					*/
			
			op_ima_obj_attr_get_str (flow_info_ptr->flow_objid, "Source IP Address", 256, str);
			Oma_Ot_Table_Cell_Value_Set (flows_table_ptr, "Source Address", str);
		
			op_ima_obj_attr_get_str (flow_info_ptr->flow_objid, "Destination IP Address", 256, str);
			Oma_Ot_Table_Cell_Value_Set (flows_table_ptr, "Destination Address", str);

			op_ima_obj_attr_get_int32 (flow_info_ptr->flow_objid, "Source Port", &src_port);
			op_ima_obj_attr_get_int32 (flow_info_ptr->flow_objid, "Destination Port", &dest_port);
			op_ima_obj_attr_get_int32 (flow_info_ptr->flow_objid, "Protocol", &proto);
			oms_sv_app_symbol_for_port_get (src_port, dest_port, proto, str);
			Oma_Ot_Table_Cell_Value_Set (flows_table_ptr, "Application Type", str);

			op_ima_obj_attr_get (flow_info_ptr->flow_objid, "Traffic Characteristics", &traff_char_objid);
			traff_char_objid = op_topo_child (traff_char_objid, OPC_OBJTYPE_GENERIC, 0);
			op_ima_obj_attr_get_int32 (traff_char_objid, "Type of Service", &cos);
			oms_sv_dscp_symbol_for_number_get ((OpT_Int32) cos, str);
			Oma_Ot_Table_Cell_Value_Set (flows_table_ptr, "Service Class", str);
			}
	
		sprintf (str, "%.3f", flow_info_ptr->traffic_bps / 1000000.0);
		Oma_Ot_Table_Cell_Value_Set (flows_table_ptr, "Flow Volume (Mbps)", str);

		sprintf (str, "%.2f", flow_info_ptr->traffic_bps/(1000000 * datarate_mbps) * 100.0);
		Oma_Ot_Table_Cell_Value_Set (flows_table_ptr, "Utilization (% of Link BW)", str);

		/* If a valid VC bandwidth is specified, utilization in terms of VC bw must also be written.	*/
		/* The calling function must pass a table that has the expected util column.					*/
		if (vc_bw_mbps > 0.0)
			{
			sprintf (str, "%.2f", flow_info_ptr->traffic_bps/(1000000 * vc_bw_mbps) * 100.0);
			Oma_Ot_Table_Cell_Value_Set (flows_table_ptr, "Utilization (% of VC BW)", str);
			}

		Oma_Ot_Table_Row_Write (flows_table_ptr);
		}
	FOUT;
	}

static void
oms_bgutil_link_report_category_field_set (OmaT_Ot_Table* summary_table_ptr, const char* category, List* elems_lptr,
	const char* link_hname, double datarate_mbps, double static_mbps, const char* dir)
	{
	char								str [256];
	int									num_elems, num_flows;
	OmaT_Ot_Table*						flows_table_ptr = OPC_NIL;
    OmaT_Ot_Table*                      table_ptr = OPC_NIL;
	OmaT_Ot_Writer*						ot_writer_ptr;
	char								table_name [256];
	double								other_bps;
	
	FIN (oms_bgutil_link_report_category_field_set ());

	ot_writer_ptr = Oms_Ot_File_Get ();
	
	Oma_Ot_Table_Cell_Value_Set (summary_table_ptr, "Category", category);
	
	num_elems = op_prg_list_size (elems_lptr);

	if (strcmp (category, "Traffic Flows") == 0)
		{
		if (num_elems == 0)
			{
			Oma_Ot_Table_Cell_Value_Set (summary_table_ptr, "Count", "None");
			}
		else
			{
			/* Build the flow table.	*/
			sprintf (table_name, "Performance.Traffic Flow Report (%s)", dir);
			flows_table_ptr = Oma_Ot_Writer_Table_Add (ot_writer_ptr,
				OmaC_Table_Type_Link,
				PRGC_NIL,
				link_hname, 
				table_name,
				link_report_flows_template_ptr);

			/* First row corresponds to baseline utilization.	*/
			if (static_mbps > 0.0)
				{
				Oma_Ot_Table_Cell_Value_Set (flows_table_ptr, "Flow Name", "Baseline");
				sprintf (str, "%.3f", static_mbps);
				Oma_Ot_Table_Cell_Value_Set (flows_table_ptr, "Flow Volume (Mbps)", str);
				sprintf (str, "%.2f", static_mbps/datarate_mbps * 100.0 );
				Oma_Ot_Table_Cell_Value_Set (flows_table_ptr, "Utilization (% of Link BW)", str);
				Oma_Ot_Table_Row_Write (flows_table_ptr);
				}

			/* Call function to list out individual flows.	*/
			oms_bgutil_link_report_traffic_flow_table_write (flows_table_ptr, elems_lptr, datarate_mbps, 
				0.0 /* top level flow table does not have VC utilization */,
				&other_bps, &num_flows);

			sprintf (str, "%d", num_flows);
			Oma_Ot_Table_Cell_Value_Set (summary_table_ptr, "Count", str);

			if (other_bps > 0)
				{
				/* Some app_bgutil (bgutil not from IP traffic demands) is present in the network.	*/
				Oma_Ot_Table_Cell_Value_Set (flows_table_ptr, "Flow Name", "Other");
					
				sprintf (str, "%.3f", other_bps / 1000000.0);
				Oma_Ot_Table_Cell_Value_Set (flows_table_ptr, "Flow Volume (Mbps)", str);

				sprintf (str, "%.2f", other_bps/(1000000 * datarate_mbps) * 100.0);
				Oma_Ot_Table_Cell_Value_Set (flows_table_ptr, "Utilization (% of Link BW)", str);

				Oma_Ot_Table_Row_Write (flows_table_ptr);
				}
			}
		}
	else 
		{
		/* Applications and service classes need similar treatment.	*/
		if (num_elems == 0)
			{
			Oma_Ot_Table_Cell_Value_Set (summary_table_ptr, "Count", "Not Categorized");
			}
		else
			{
			Boolean					app_table;
			int						total_count;

			/* Build the corresponding application or flow table.	*/
			app_table = (strcmp ("Applications", category) == 0);

			if (app_table)
				sprintf (table_name, "Performance.Application Report (%s)", dir);
			else
				sprintf (table_name, "Performance.Service Class Report (%s)", dir);

			oms_bgutil_app_cos_table_write (table_ptr, elems_lptr, datarate_mbps, static_mbps,
				table_name, link_hname, &total_count, app_table);

			sprintf (str, "%d", total_count);
			Oma_Ot_Table_Cell_Value_Set (summary_table_ptr, "Count", str);
			}
		}

	if (num_elems > 0)
		oms_bgutil_link_report_hot_link_create (summary_table_ptr, "Count", link_hname, table_name);
	
	Oma_Ot_Table_Row_Write (summary_table_ptr);

	FOUT;
	}

static void
oms_bgutil_link_report_hot_link_create (OmaT_Ot_Table* orig_table_ptr, const char* cell_name, const char* target_obj_hname, const char* target_table_name)
	{
	OmaT_Ot_Hot_Link*					hot_link_ptr;

	/** Create a hot link from one table to another.	**/
	FIN (oms_bgutil_link_report_hot_link_create ());

	hot_link_ptr = Oma_Ot_Hot_Link_Create ();					
	Oma_Ot_Hot_Link_Table_Set (hot_link_ptr, target_table_name);
	Oma_Ot_Hot_Link_Object_Set (hot_link_ptr, target_obj_hname); 
	Oma_Ot_Table_Cell_Hot_Link_Set (orig_table_ptr, cell_name, hot_link_ptr);
	Oma_Ot_Hot_Link_Destroy (hot_link_ptr);

	FOUT;
	}

static void
oms_bgutil_link_report_ip_atm_classify (List* flow_lptr, List* ip_lptr, List* atm_lptr, double* vc_baseline_bps_ptr, double* ip_bps_ptr, double* atm_bps_ptr,
	double* other_bps_ptr)
	{
	int								num_flows, flow_index;
	OmsT_Bgutil_Link_Flow_Info*		flow_info_ptr;
	char							str [256];

	FIN (oms_bgutil_link_report_ip_atm_classify ());

	op_prg_list_init (ip_lptr);
	op_prg_list_init (atm_lptr);
	*ip_bps_ptr = *atm_bps_ptr = *other_bps_ptr = *vc_baseline_bps_ptr = 0.0;
	
	num_flows = op_prg_list_size (flow_lptr);

	for (flow_index = 0; flow_index < num_flows; flow_index++)
		{
		flow_info_ptr = (OmsT_Bgutil_Link_Flow_Info *) op_prg_list_access (flow_lptr, flow_index);

		if (flow_info_ptr->flow_objid == OPC_OBJID_INVALID)
			*other_bps_ptr += flow_info_ptr->traffic_bps;
		
		else if (flow_info_ptr->flow_objid == flow_info_ptr->vc_objid)
			{
			/* This is the baseline load specified on an ATM PVC.	*/
			*vc_baseline_bps_ptr += flow_info_ptr->traffic_bps;

			/* Remove this flow from the list so that it does not show up in the flow table.	*/
			op_prg_list_remove (flow_lptr, flow_index);

			/* Do not free the memory of this object as it is present in other lists (original flow list, etc.)	*/
			flow_index--;
			num_flows--;
			}
		
		else
			{
			op_ima_obj_attr_get_str (flow_info_ptr->flow_objid, "technology", 256, str);
			
			if (strcmp (str, "IP") == 0)
				{
				*ip_bps_ptr += flow_info_ptr->traffic_bps;
				op_prg_list_insert (ip_lptr, flow_info_ptr, OPC_LISTPOS_TAIL);
				}
			else
				{
				*atm_bps_ptr += flow_info_ptr->traffic_bps;
				op_prg_list_insert (atm_lptr, flow_info_ptr, OPC_LISTPOS_TAIL);
				}
			}
		}
	FOUT;
	}


static void
oms_bgutil_link_report_traffic_types_table_build (OmaT_Ot_Table* summary_table_ptr, List* flow_lptr,  
	double datarate_mbps, double routed_mbps, double static_mbps, const char* link_hname, const char* dir, Boolean fwd_dir)
	{
	OmaT_Ot_Table					*type_table_ptr;
	OmaT_Ot_Writer*					ot_writer_ptr;
	char							str [256], type_table_name [256], ip_table_name [256], target_table_name [520];	
	int								num_types = 0;
	OmsT_Bgutil_Link_Flow_Info*		flow_info_ptr;
	Boolean							is_atm;
	
	/** Build the traffic types OT, and the IP OT and link them together.	**/
	FIN (oms_bgutil_link_report_traffic_types_table_build ());

	ot_writer_ptr = Oms_Ot_File_Get ();
	
	sprintf (type_table_name, "Performance.Traffic Type Report (%s)", dir);
	type_table_ptr = Oma_Ot_Writer_Table_Add (ot_writer_ptr,
		OmaC_Table_Type_Link,
		PRGC_NIL,
		link_hname,
		type_table_name,
		link_report_types_template_ptr);
	
	/********************************************************************************************/
	/* STEP 1: REPORT BASELINE.																	*/
	/********************************************************************************************/
	
	if (static_mbps > 0)
		{
		num_types++;

		Oma_Ot_Table_Cell_Value_Set (type_table_ptr, "Traffic Type", "Baseline");

		sprintf (str, "%.3f", static_mbps);
		Oma_Ot_Table_Cell_Value_Set (type_table_ptr, "Throughput (Mbps)", str);

		sprintf (str, "%.2f", static_mbps/datarate_mbps * 100.0);
		Oma_Ot_Table_Cell_Value_Set (type_table_ptr, "Utilization (% of Link BW)", str);

		Oma_Ot_Table_Row_Write (type_table_ptr);
		}

	/********************************************************************************************/
	/* STEP 2: REPORT ROUTED INFO.																*/
	/********************************************************************************************/
	
	/* If this link is an ATM link, then the two categories reported will be baseline and ATM.	*/
	/* Otherwise, the categories will be baseline and IP. 										*/

	/* If this is an ATM link, then the flows will have a valid VC value set inside them.	*/
	/* It is sufficient if we check any one flow for the existence of a vc objid.			*/
	
	if (op_prg_list_size (flow_lptr) > 0)
		{
		flow_info_ptr = (OmsT_Bgutil_Link_Flow_Info *) op_prg_list_access (flow_lptr, OPC_LISTPOS_HEAD);

		if (flow_info_ptr->vc_objid != OPC_OBJID_INVALID)
			is_atm = OPC_TRUE;
		else
			is_atm = OPC_FALSE;


		if (is_atm)
			{
			num_types++;

			Oma_Ot_Table_Cell_Value_Set (type_table_ptr, "Traffic Type", "ATM");

			sprintf (target_table_name, "Performance.ATM Traffic Report (%s)", dir);

			oms_bgutil_link_report_hot_link_create (type_table_ptr, "Traffic Type", link_hname, target_table_name);

			sprintf (str, "%.3f", routed_mbps);
			Oma_Ot_Table_Cell_Value_Set (type_table_ptr, "Throughput (Mbps)", str);

			sprintf (str, "%.2f", routed_mbps/datarate_mbps * 100.0);
			Oma_Ot_Table_Cell_Value_Set (type_table_ptr, "Utilization (% of Link BW)", str);

			Oma_Ot_Table_Row_Write (type_table_ptr);

			oms_bgutil_link_report_type_atm_table_add (target_table_name, link_hname, dir, datarate_mbps, routed_mbps, flow_lptr, fwd_dir);
			}
		else
			{
			num_types++;
			
			Oma_Ot_Table_Cell_Value_Set (type_table_ptr, "Traffic Type", "IP");

			sprintf (ip_table_name, "Performance.IP Traffic Report (%s)", dir);

			/* This cell is hot linked to the IP table.	*/
			oms_bgutil_link_report_hot_link_create (type_table_ptr, "Traffic Type", link_hname, ip_table_name);
			
			sprintf (str, "%.3f", routed_mbps);
			Oma_Ot_Table_Cell_Value_Set (type_table_ptr, "Throughput (Mbps)", str);

			sprintf (str, "%.2f", routed_mbps/datarate_mbps * 100.0);
			Oma_Ot_Table_Cell_Value_Set (type_table_ptr, "Utilization (% of Link BW)", str);

			Oma_Ot_Table_Row_Write (type_table_ptr);

			oms_bgutil_link_report_type_ip_table_add (ip_table_name, link_hname, dir, datarate_mbps, routed_mbps, flow_lptr);
			}
		}

	/* Write the row in the summary table.	*/
	if (num_types > 0)
		{
		sprintf (str, "%d", num_types);

		/* Link the summary table to the type table.	*/
		oms_bgutil_link_report_hot_link_create (summary_table_ptr, "Count", link_hname, type_table_name);
		}
	else
		strcpy (str, "None");
		
	Oma_Ot_Table_Cell_Value_Set (summary_table_ptr, "Category", "Traffic Types");
	Oma_Ot_Table_Cell_Value_Set (summary_table_ptr, "Count", str);

	Oma_Ot_Table_Row_Write (summary_table_ptr);

	FOUT;
	}


static void
oms_bgutil_link_report_vc_contract_info_get (Objid pvc_objid, char* str, double* vc_bw_mbps_ptr, Boolean fwd_dir)
	{
	Objid						traffic_contract_objid, requested_contract_objid, category_objid; 
	const char*					cell_rate_str, *dir_str;	
	
	/** Get the traffic contract and reserved data rate for the PVC.	**/
	FIN (oms_bgutil_link_report_vc_contract_info_get ());

	op_ima_obj_attr_get (pvc_objid, "Traffic Contract", &traffic_contract_objid);
	traffic_contract_objid = op_topo_child (traffic_contract_objid, OPC_OBJTYPE_GENERIC, 0);
	op_ima_obj_attr_get_str (traffic_contract_objid, "Category", 256, str);

	op_ima_obj_attr_get (traffic_contract_objid, "Requested Traffic Contract", &requested_contract_objid);
	requested_contract_objid = op_topo_child (requested_contract_objid, OPC_OBJTYPE_GENERIC, 0);

	if (strcmp (str, "UBR") == 0)
		{
		*vc_bw_mbps_ptr = 0.0;
		FOUT;
		}
	
	else if (strcmp (str, "CBR") == 0)
		cell_rate_str = "PCR";
	
	else if (strcmp (str, "ABR") == 0)
		cell_rate_str = "MCR";

	else
		cell_rate_str = "SCR";

	if (fwd_dir)
		dir_str = "Outgoing";
	else
		dir_str = "Incoming";

	op_ima_obj_attr_get (requested_contract_objid, cell_rate_str, &category_objid);
	category_objid = op_topo_child (category_objid, OPC_OBJTYPE_GENERIC, 0);

	op_ima_obj_attr_get_dbl (category_objid, dir_str, vc_bw_mbps_ptr);

	/* There is a symbol map value for "Same as incoming".	*/
	if (*vc_bw_mbps_ptr < 0.0)
		op_ima_obj_attr_get_dbl (category_objid, "Incoming", vc_bw_mbps_ptr);


	FOUT;
	}
	
static void
oms_bgutil_link_report_type_atm_table_add (const char* summary_table_name, const char* link_hname, const char* dir, double datarate_mbps,
	double PRG_ARG_UNUSED (total_mbps), List* flow_lptr, Boolean fwd_dir)
	{
	OmaT_Ot_Writer*						ot_writer_ptr;
	List								pvc_list, *pvc_flows_lptr;
	OmaT_Ot_Table						*summary_table_ptr;
    char								str [256], pvc_name [520]; 
	char								type_table_name [520], flow_table_name [520];
	int									num_pvc, pvc_index;
	double								vc_bw_mbps, util_bw_mbps;
	OmsT_Bgutil_Link_Flow_Info*			flow_info_ptr;
	Objid								pvc_objid, node_objid;
	int									traffic_type_count, traffic_flow_count;

	FIN (oms_bgutil_link_report_type_atm_table_add ());

	/* Create the summary table for all PVCs on the link.	*/
	ot_writer_ptr = Oms_Ot_File_Get ();
	
	summary_table_ptr = Oma_Ot_Writer_Table_Add (ot_writer_ptr,
			OmaC_Table_Type_Link,
			PRGC_NIL,
			link_hname, 
			summary_table_name,
			link_report_atm_template_ptr);
	
	/* Classify all flows into different PVCs. We will need to write out tables for each PVC.	*/
	oms_bgutil_link_report_atm_pvc_classify (flow_lptr, &pvc_list);

	/* Each element of pvc_list is a list of flows that have traversed this PVC.	*/
	/* Write out the table for each PVC.											*/
	num_pvc = op_prg_list_size (&pvc_list);

	for (pvc_index = 0; pvc_index < num_pvc; pvc_index++)
		{
		pvc_flows_lptr = (List *) op_prg_list_remove (&pvc_list, OPC_LISTPOS_HEAD);

		/* Retrieve the objid of the PVC to display summary information.	*/
		/* The same PVC objid will be present in all elements of this list.	*/
		flow_info_ptr = (OmsT_Bgutil_Link_Flow_Info *) op_prg_list_access (pvc_flows_lptr, OPC_LISTPOS_HEAD);
		pvc_objid = flow_info_ptr->vc_objid;

		/* The value will be invalid for SVCs.	*/
		if (OPC_OBJID_INVALID != pvc_objid)
			{
			op_ima_obj_attr_get_str (pvc_objid, "name", 256, pvc_name);

			node_objid = op_topo_assoc (pvc_objid, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_NDFIX, 0);
			op_ima_obj_attr_get_str (node_objid, "name", 256, str);
			Oma_Ot_Table_Cell_Value_Set (summary_table_ptr, "Destination", str);

			node_objid = op_topo_assoc (pvc_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_NDFIX, 0);
			op_ima_obj_attr_get_str (node_objid, "name", 256, str);
			Oma_Ot_Table_Cell_Value_Set (summary_table_ptr, "Source", str);

			oms_bgutil_link_report_vc_contract_info_get (pvc_objid, str, &vc_bw_mbps, fwd_dir);
			Oma_Ot_Table_Cell_Value_Set (summary_table_ptr, "Type", str);

			sprintf (str, "%.3f", vc_bw_mbps);
			Oma_Ot_Table_Cell_Value_Set (summary_table_ptr, "Reserved Bandwidth (Mbps)", str);
			}	
		else
			{
			vc_bw_mbps = 0.0;
			strcpy (pvc_name, "All SVCs");
			}

		Oma_Ot_Table_Cell_Value_Set (summary_table_ptr, "VC Name", pvc_name);

		sprintf (type_table_name, "Performance.ATM Traffic Type Report [%s (%s)]", pvc_name, dir);
		sprintf (flow_table_name, "Performance.ATM Traffic Flow Report [%s (%s)]", pvc_name, dir);

		/* Write out the individual table for this PVC.	*/
		oms_bgutil_link_report_atm_pvc_tables_add (pvc_name, link_hname, dir, type_table_name, flow_table_name,
			datarate_mbps, vc_bw_mbps, pvc_flows_lptr, &util_bw_mbps, &traffic_type_count, &traffic_flow_count);
			
		/* Some summary information has been returned by the above function. Write it out.	*/
		sprintf (str, "%.3f", util_bw_mbps);
			Oma_Ot_Table_Cell_Value_Set (summary_table_ptr, "Utilized Bandwidth (Mbps)", str);
			
		/* % VC utilization makes sense only for PVCs that have some reservation.			*/	
		if (vc_bw_mbps > 0.0)
			{
			sprintf (str, "%.2f", util_bw_mbps / vc_bw_mbps * 100.0);
			Oma_Ot_Table_Cell_Value_Set (summary_table_ptr, "Utilization (% of reserved BW)", str);
			}

		sprintf (str, "%.2f", util_bw_mbps / datarate_mbps * 100.0);
		Oma_Ot_Table_Cell_Value_Set (summary_table_ptr, "Utilization (% of Link BW)", str);


		Oma_Ot_Table_Cell_Value_Set (summary_table_ptr, "Category", "Flows");
		sprintf (str, "%d", traffic_flow_count);
		Oma_Ot_Table_Cell_Value_Set (summary_table_ptr, "Count", str);
		oms_bgutil_link_report_hot_link_create (summary_table_ptr, "Count", link_hname, flow_table_name);

		Oma_Ot_Table_Row_Write (summary_table_ptr);

		Oma_Ot_Table_Cell_Value_Set (summary_table_ptr, "Category", "Types");
		sprintf (str, "%d", traffic_type_count);
		Oma_Ot_Table_Cell_Value_Set (summary_table_ptr, "Count", str);
		oms_bgutil_link_report_hot_link_create (summary_table_ptr, "Count", link_hname, type_table_name);

		Oma_Ot_Table_Row_Write (summary_table_ptr);

		op_prg_mem_free (pvc_flows_lptr);
		}

	FOUT;
	}

static void
oms_bgutil_link_report_atm_pvc_classify (List* flow_lptr, List* pvc_lptr)
	{
	int								num_flows, flow_index, num_pvcs = 0, pvc_index;
	OmsT_Bgutil_Link_Flow_Info*		flow_info_ptr, *pvc_flow_info_ptr;
	List*							pvc_flow_info_lptr;
	
	/** Classify the contents of the flows list based on the VC over which they are traveling.	**/
	FIN (oms_bgutil_link_report_atm_pvc_classify ());

	op_prg_list_init (pvc_lptr);

	num_flows = op_prg_list_size (flow_lptr);

	for (flow_index = 0; flow_index < num_flows; flow_index++)
		{
		flow_info_ptr = (OmsT_Bgutil_Link_Flow_Info *) op_prg_list_access (flow_lptr, flow_index);

		/* Check if we have an entry for the PVC to which this flow belongs. */
		for (pvc_index = 0; pvc_index < num_pvcs; pvc_index++)
			{
			pvc_flow_info_lptr = (List *) op_prg_list_access (pvc_lptr, pvc_index);

			/* Look at the first element to find out the pvc objid.	*/
			pvc_flow_info_ptr = (OmsT_Bgutil_Link_Flow_Info *) op_prg_list_access (pvc_flow_info_lptr, OPC_LISTPOS_HEAD);

			/* Add the new flow to this list if it belongs to the same PVC.	*/
			if (flow_info_ptr->vc_objid == pvc_flow_info_ptr->vc_objid)
				break;
			}

		/* If a matching PVC has not been found, then we have to add a list for this PVC.	*/
		if (pvc_index == num_pvcs)
			{
			pvc_flow_info_lptr = op_prg_list_create ();
			num_pvcs++;
			op_prg_list_insert (pvc_lptr, pvc_flow_info_lptr, OPC_LISTPOS_TAIL);
			}

		/* Add the element to the PVC to which it belongs.	*/
		op_prg_list_insert (pvc_flow_info_lptr, flow_info_ptr, OPC_LISTPOS_TAIL);
		}

	FOUT;
	}
	
		
static void
oms_bgutil_link_report_atm_pvc_tables_add (const char* pvc_name, const char* link_hname, const char* dir, 
	const char* type_table_name, const char* flow_table_name, double datarate_mbps, double vc_bw_mbps, 
	List* flow_lptr, double* util_bw_mbps_ptr, int* num_types_ptr, int* num_flows_ptr)
	{
	OmaT_Ot_Writer*						ot_writer_ptr;
	OmaT_Ot_Table*						table_ptr, *flow_table_ptr;	
	char								target_table_name [520], str [256];
	List								atm_list, ip_list;
	double								atm_bps, ip_bps, other_bps, dummy_other_bps, vc_baseline_bps;
	int									num_flows;

	FIN (oms_bgutil_link_report_atm_pvc_tables_add ());

	ot_writer_ptr = Oms_Ot_File_Get ();


	/* First classify the flows. The function ip_atm_classify will remove baseline PVC loads from the 		*/
	/* list of flows and this will ensure that the flows table contains only explicitly configured demands.	*/

	oms_bgutil_link_report_ip_atm_classify (flow_lptr, &ip_list, &atm_list, &vc_baseline_bps, &ip_bps, &atm_bps, &other_bps);

	/* Write out the flows table. Since the PVC baseline flow objects have been removed by the function above,	*/
	/* the first row in the flow table is explicitly written out here.											*/
	flow_table_ptr = Oma_Ot_Writer_Table_Add (ot_writer_ptr,
		OmaC_Table_Type_Link,
		PRGC_NIL,
		link_hname, 
		flow_table_name,
		link_report_vc_flows_template_ptr);

	if (vc_baseline_bps > 0.0)
		{
		Oma_Ot_Table_Cell_Value_Set (flow_table_ptr, "Flow Name", "Baseline");

		sprintf (str, "%.3f", vc_baseline_bps / 1000000.0);
		Oma_Ot_Table_Cell_Value_Set (flow_table_ptr, "Flow Volume (Mbps)", str);

		sprintf (str, "%.2f", (vc_baseline_bps/(1000000.0 * datarate_mbps) * 100.0));
		Oma_Ot_Table_Cell_Value_Set (flow_table_ptr, "Utilization (% of Link BW)", str);
	
		if (vc_bw_mbps > 0.0)
			{
			sprintf (str, "%.2f", (vc_baseline_bps/(1000000.0 * vc_bw_mbps) * 100.0));
			Oma_Ot_Table_Cell_Value_Set (flow_table_ptr, "Utilization (% of VC BW)", str);
			}
		}

	Oma_Ot_Table_Row_Write (flow_table_ptr);
	
	oms_bgutil_link_report_traffic_flow_table_write (flow_table_ptr, flow_lptr, datarate_mbps,
		vc_bw_mbps, &dummy_other_bps, num_flows_ptr);

	*util_bw_mbps_ptr = (ip_bps + atm_bps + vc_baseline_bps + other_bps) / 1000000.0;

	table_ptr = Oma_Ot_Writer_Table_Add (ot_writer_ptr,
		OmaC_Table_Type_Link,
		PRGC_NIL,
		link_hname, 
		type_table_name,
		link_report_atm_types_template_ptr);

	*num_types_ptr = 0;

	if (vc_baseline_bps > 0)
		{
		(*num_types_ptr)++;

		Oma_Ot_Table_Cell_Value_Set (table_ptr, "Traffic Type", "Baseline");

		sprintf (str, "%0.3f", vc_baseline_bps / 1000000.0);
		Oma_Ot_Table_Cell_Value_Set (table_ptr, "Throughput (Mbps)", str);

		sprintf (str, "%.2f", (vc_baseline_bps /(1000000.0 * datarate_mbps) * 100.0));
		Oma_Ot_Table_Cell_Value_Set (table_ptr, "Utilization (% of Link BW)", str);

		if (vc_bw_mbps > 0.0)
			{
			sprintf (str, "%.2f", (vc_baseline_bps /(1000000.0 * vc_bw_mbps) * 100.0));
			Oma_Ot_Table_Cell_Value_Set (table_ptr, "Utilization (% of VC BW)", str);
			}

		Oma_Ot_Table_Row_Write (table_ptr);
		}

	if (ip_bps > 0)
		{
		(*num_types_ptr)++;
		
		Oma_Ot_Table_Cell_Value_Set (table_ptr, "Traffic Type", "IP Flows");

		sprintf (str, "%.3f", ip_bps/1000000.0);
		Oma_Ot_Table_Cell_Value_Set (table_ptr, "Throughput (Mbps)", str);

		sprintf (str, "%.2f", (ip_bps /(1000000.0 * datarate_mbps) * 100.0));
		Oma_Ot_Table_Cell_Value_Set (table_ptr, "Utilization (% of Link BW)", str);

		sprintf (str, "%.2f", (ip_bps /(1000000.0 * vc_bw_mbps) * 100.0));
		Oma_Ot_Table_Cell_Value_Set (table_ptr, "Utilization (% of VC BW)", str);

		sprintf (target_table_name, "Performance.IP over ATM Flow Report [%s (%s)]", pvc_name, dir);

		flow_table_ptr = Oma_Ot_Writer_Table_Add (ot_writer_ptr,
			OmaC_Table_Type_Link,
			PRGC_NIL,
			link_hname, 
			target_table_name,
			link_report_vc_flows_template_ptr);

		oms_bgutil_link_report_traffic_flow_table_write (flow_table_ptr, &ip_list, datarate_mbps, vc_bw_mbps,
			&dummy_other_bps /* dummy return argument, not used here */,
			&num_flows /* dummy return argument, not used here */);
	
		oms_bgutil_link_report_hot_link_create (table_ptr, "Traffic Type", link_hname, target_table_name);

		Oma_Ot_Table_Row_Write (table_ptr);
		}

	if (atm_bps > 0)
		{
		(*num_types_ptr)++;

		Oma_Ot_Table_Cell_Value_Set (table_ptr, "Traffic Type", "ATM Flows");

		sprintf (str, "%.3f", atm_bps/1000000.0);
		Oma_Ot_Table_Cell_Value_Set (table_ptr, "Throughput (Mbps)", str);

		sprintf (str, "%.2f", (atm_bps/(1000000.0 * datarate_mbps) * 100.0));
		Oma_Ot_Table_Cell_Value_Set (table_ptr, "Utilization (% of Link BW)", str);

		sprintf (str, "%.2f", (atm_bps/(1000000.0 * vc_bw_mbps) * 100.0));
		Oma_Ot_Table_Cell_Value_Set (table_ptr, "Utilization (% of VC BW)", str);

		sprintf (target_table_name, "Performance.ATM over ATM Flow Report [%s (%s)]", pvc_name, dir);

		flow_table_ptr = Oma_Ot_Writer_Table_Add (ot_writer_ptr,
			OmaC_Table_Type_Link,
			PRGC_NIL,
			link_hname, 
			target_table_name,
			link_report_vc_flows_template_ptr);

		oms_bgutil_link_report_traffic_flow_table_write (flow_table_ptr, &atm_list, datarate_mbps, vc_bw_mbps,
			&dummy_other_bps,
			&num_flows /* dummy return argument, not used here */);
	
		oms_bgutil_link_report_hot_link_create (table_ptr, "Traffic Type", link_hname, target_table_name);

		Oma_Ot_Table_Row_Write (table_ptr);
		}

	if (other_bps > 0)
		{
		(*num_types_ptr)++;

		Oma_Ot_Table_Cell_Value_Set (table_ptr, "Traffic Type", "Other");

		sprintf (str, "%.3f", other_bps/1000000.0);
		Oma_Ot_Table_Cell_Value_Set (table_ptr, "Throughput (Mbps)", str);

		sprintf (str, "%.2f", (other_bps/(1000000.0 * datarate_mbps) * 100.0));
		Oma_Ot_Table_Cell_Value_Set (table_ptr, "Utilization (% of Link BW)", str);

		Oma_Ot_Table_Row_Write (table_ptr);
		}

	FOUT;
	}

static void
oms_bgutil_link_report_type_ip_table_add (const char* ip_table_name, const char* link_hname, const char* dir, double datarate_mbps, 
	double ip_mbps, List* ip_flow_lptr)
	{
	OmaT_Ot_Table				*ip_table_ptr, *table_ptr;
	OmaT_Ot_Writer*				ot_writer_ptr;
	char						str [512], target_table_name [520];
	List						ip_app_list, ip_cos_list;
	int							total_count, num_flows;
	double						other_bps;	
	
	FIN (oms_bgutil_link_report_type_ip_table_add ());

	ot_writer_ptr = Oms_Ot_File_Get ();
	
	ip_table_ptr = Oma_Ot_Writer_Table_Add (ot_writer_ptr,
			OmaC_Table_Type_Link,
			PRGC_NIL,
			link_hname,
			ip_table_name,
			link_report_ip_template_ptr);

	sprintf (str, "%.3f", ip_mbps);
	Oma_Ot_Table_Cell_Value_Set (ip_table_ptr, "Throughput (Mbps)", str);
	
	sprintf (str, "%.2f", ip_mbps/datarate_mbps * 100.0);
	Oma_Ot_Table_Cell_Value_Set (ip_table_ptr, "Utilization (% of Link BW)", str);

	/* Categorize IP flows into applications and services classes.	*/
	oms_bgutil_link_report_flow_info_classify (ip_flow_lptr, &ip_app_list, &ip_cos_list);	

	/********************************************************************************************/
	/* STEP (A): ADDITIONAL IP INFORMATION (FLOWS)												*/
	/********************************************************************************************/

	Oma_Ot_Table_Cell_Value_Set (ip_table_ptr, "Category", "Flows");
	sprintf (str, "%d", op_prg_list_size (ip_flow_lptr));
	Oma_Ot_Table_Cell_Value_Set (ip_table_ptr, "Count", str);

	/* Create the table that contains just the IP flows.	*/
	sprintf (target_table_name, "Performance.IP Traffic Flow Report (%s)", dir);

	table_ptr = Oma_Ot_Writer_Table_Add (ot_writer_ptr,
		OmaC_Table_Type_Link,
		PRGC_NIL,
		link_hname, 
		target_table_name,
		link_report_flows_template_ptr);

	oms_bgutil_link_report_traffic_flow_table_write (table_ptr, ip_flow_lptr, datarate_mbps,
		0.0 /* IP flow table does not have notion of VCs	*/,
		&other_bps /* dummy return argument, not used here */,
		&num_flows  /* dummy return argument, not used here */);
	
	oms_bgutil_link_report_hot_link_create (ip_table_ptr, "Count", link_hname, target_table_name);
	Oma_Ot_Table_Row_Write (ip_table_ptr);

	/********************************************************************************************/
	/* STEP (B): ADDITIONAL IP INFORMATION (APPLICATIONS)										*/
	/********************************************************************************************/
	Oma_Ot_Table_Cell_Value_Set (ip_table_ptr, "Category", "Applications");
	
	sprintf (target_table_name, "Performance.IP Application Report (%s)", dir);

	oms_bgutil_app_cos_table_write (table_ptr, &ip_app_list, datarate_mbps, 0.0 /* no baseline for IP report */,
		target_table_name, link_hname,  &total_count, OPC_TRUE /* is application table */);
				
	sprintf (str, "%d", total_count);
	Oma_Ot_Table_Cell_Value_Set (ip_table_ptr, "Count", str);

	oms_bgutil_link_report_hot_link_create (ip_table_ptr, "Count", link_hname, target_table_name);
	Oma_Ot_Table_Row_Write (ip_table_ptr);

	/********************************************************************************************/
	/* STEP (C): ADDITIONAL IP INFORMATION (SERVICE CLASSES)									*/
	/********************************************************************************************/
	Oma_Ot_Table_Cell_Value_Set (ip_table_ptr, "Category", "Service Classes");

	sprintf (target_table_name, "Performance.IP Service Class Report (%s)", dir);

	oms_bgutil_app_cos_table_write (table_ptr, &ip_cos_list, datarate_mbps, 0.0 /* no baseline for IP report */,
		target_table_name, link_hname,  &total_count, OPC_FALSE /* is not application table */);
	
	sprintf (str, "%d", total_count);
	Oma_Ot_Table_Cell_Value_Set (ip_table_ptr, "Count", str);

	oms_bgutil_link_report_hot_link_create (ip_table_ptr, "Count", link_hname, target_table_name);
	Oma_Ot_Table_Row_Write (ip_table_ptr);

	FOUT;
	}

static void
oms_bgutil_link_report_static_peak_interval_get (OmsT_Bgutil_Static_State* static_bgutil_ptr, double start_time,
	double end_time, double* peak_util_ptr, double* peak_start_time_ptr, double* peak_end_time_ptr)
	{
	int				index = 0;
	
	/** This function calculates the peak level of static utilization, and the interval	**/
	/** during which this peak occurs, within a given time interval.					**/
	FIN (oms_bgutil_link_report_static_peak_interval_get ());

	/* There may not be static utilization on the link. In that case, the peak will be	*/
	/* zero and the peak interval will be equal to the query interval. 					*/
	if ((OPC_NIL == static_bgutil_ptr) || (OPC_NIL == static_bgutil_ptr->array))
		{
		*peak_util_ptr = 0.0;
		*peak_start_time_ptr = start_time;
		*peak_end_time_ptr = end_time;
		FOUT;
		}


	
	/* Come to the level corresponding to the specified start time.	*/
	while ((static_bgutil_ptr->array [index].time < start_time) && (index <= static_bgutil_ptr->index_max))
		{
		index++;
		}

	/* The peak seen so far is the first value seen at this time.	*/
	*peak_start_time_ptr = start_time;

	/* Since index has been incremented one extra time, subtract 1 to	*/
	/* determine the utilization corresponding to the first interval	*/
	/* that contains the start time specified.							*/
	*peak_util_ptr = static_bgutil_ptr->array [index - 1].utilization;

	/* We still do not know when the peak value ends. A special value is used to denote this condition.	*/
	*peak_end_time_ptr = -1.0;

	/* Loop from the next interval to the last interval in the specified time frame,	*/
	/* and find the maximum utilization. Since the variable index has been incremented	*/
	/* one extra time in the while loop (before exiting), no further incrementation	is	*/
	/* required.																		*/

	while ((static_bgutil_ptr->array [index].time < end_time) &&
		(index <= static_bgutil_ptr->index_max))
		{
		/* If we see a new high value, we update the peak information.	*/
		if (*peak_util_ptr < static_bgutil_ptr->array [index].utilization)
			{
			*peak_util_ptr = static_bgutil_ptr->array [index].utilization;
			*peak_start_time_ptr = static_bgutil_ptr->array [index].time;
			*peak_end_time_ptr = -1.0;

			}
		else if (*peak_util_ptr > static_bgutil_ptr->array [index].utilization)
			{
			/* If this level is not as high as the peak, we need not update the peak.	*/
			/* However, if this interval is the one immediately following the peak		*/
			/* interval, we need to record this time as the end time of the peak		*/
			/* interval.																*/
			if (*peak_end_time_ptr == -1.0)
				*peak_end_time_ptr = static_bgutil_ptr->array [index].time;
			}
		index++;
		}

	/* If the peak does not end somewhere in between the start time and the end time, then	*/
	/* the end time of the peak is set to the end of the given period.						*/
	if (*peak_end_time_ptr == -1.0)
		*peak_end_time_ptr = end_time;

	FOUT;
	}
	
OMSC_EXPORT void
oms_bgutil_link_overhead_adjust (Packet* pkptr, int header_size, OsmT_Bgutil_Header_Adjust adjust_flag)
	{
	OmsT_Bgutil_Tracer_Packet_Info*  	pk_info_ptr;
	Packet*								bgutil_pkptr;
	
	/** Add/substract link overhead from tracer packet.	**/
    FIN (oms_bgutil_link_overhead_adjust (pkptr, header_size, add_flag));
	
	/* Access the encapsulated bgutil packet.			*/
	op_pk_encap_pk_access (pkptr, "bgutil_tracer", &bgutil_pkptr);

	/* Obtain the trc_pkt_info_ptr from the tracer packet.*/
	op_pk_nfd_access (bgutil_pkptr, "trac_pkt_info_ptr", &pk_info_ptr);
	
	/* Check whether the tracer carries non-zero traffic. */
	if ((pk_info_ptr->packets_per_sec == 0.0) ||
		(pk_info_ptr->bandwidth       == 0.0))
		{
		FOUT;
		}
	
	if (pk_info_ptr->start_overhead_at_layer < 0)
		{
		/* No PPP overhead should be modeled.	*/
		FOUT;
		}
	
	/* Packet per second will be the same. What will change is bps value.	*/
	/* Add/remove the overhead.												*/
	pk_info_ptr->bandwidth += pk_info_ptr->packets_per_sec * header_size * adjust_flag;
		
    FOUT;
    }


static int
oms_bgutil_values_per_statistic_get (void)
	{
	static int values_per_statistic = -1;	/* static variable to remember it once it is computed. */

/** PURPOSE:  Function to retrieve values per statistic.					**/
/** REQUIRES: values per statistic from sim attributes.						**/
/** EFFECTS:  Ensures a reasonable value if attribute not found and caches	**/
/** it for subsequent calls.												**/

	FIN (oms_bgutil_values_per_statistic_get (void));
	if (values_per_statistic < 0)
		{
		if (op_ima_sim_attr_exists (OMSC_BGUTIL_VALS_PER_STATISTIC))
			{
			op_ima_sim_attr_get (OPC_IMA_INTEGER, OMSC_BGUTIL_VALS_PER_STATISTIC, &values_per_statistic);
			}
		if (values_per_statistic <= 0)
			values_per_statistic = 100;
		}
	FRET (values_per_statistic);
	}

static void
oms_bgutil_check_for_completed_bucket (Packet* pkptr, Objid tx_ch_objid, double cur_time)
{
 	OmsT_Pipeline_Channel_State*		chan_state_ptr;	
	OmsT_Bgutil_Link_Usage_Info*		puip;
	char								msg0 [512];

/** PURPOSE:  Function to do processing related to explicit packet			**/
/**	modeling and peak detection.											**/
/** REQUIRES: The current packet, the time and the channel state.			**/
/** EFFECTS:  Does the processing of buckets which have ended and adds a	**/
/** packet to the current bucket.											**/
	FIN (oms_bgutil_check_for_completed_bucket (Packet* pkptr, Objid tx_ch_objid, double cur_time));

	chan_state_ptr = (OmsT_Pipeline_Channel_State*) op_ima_obj_state_get (tx_ch_objid);
	if ((chan_state_ptr != OPC_NIL) && (chan_state_ptr->peak_usage_info_ptr != OPC_NIL))
		{

		puip = chan_state_ptr->peak_usage_info_ptr;

		/* If the OmsT_Bgutil_Link_Usage_Info structure has not been initialized, do it now. */
		if (puip->current_bucket_end_time <= 0.0)
			{
			puip->current_bucket_explicit_traffic = 0.0;
			/* Set the bucket times to the interval including right now. */
			oms_bgutil_next_app_bucket_time_set (
				&(puip->current_bucket_start_time),
				&(puip->current_bucket_end_time), cur_time);
			puip->current_explicit_hash_ptr =
				prg_bin_hash_table_create(10 /*arbitrary size*/, sizeof (int));
			if (OPC_TRUE == ltrace_apptrack_active)
				{
				/* Print out debugging information. */
				sprintf(msg0,
					"Initializing link usage info structure: tx_ch_objid = %d, bucket start time = %f, bucket end time = %f",
					tx_ch_objid, puip->current_bucket_start_time,
					puip->current_bucket_end_time);
				op_prg_odb_print_major (msg0, OPC_NIL);
				}
			}
		/* end of special initialization */

		/* Go through all the buckets that have passed so far. 				*/
		/* This is necessary because we have to specifically query to find	*/
		/* out what the static flow is.										*/
		if (cur_time > puip->current_bucket_end_time)
			{
			double bucket_length;
			int bucket_number;

			bucket_length = oms_bgutil_app_bucket_length_get ( );

			/* First process the completed bucket.							*/
			oms_bgutil_process_app_bucket (chan_state_ptr, cur_time);

			/* Calculate bucket_start_time & bucket_end_time for the		*/
			/* very next bucket, which may not be the one for the current	*/
			/* time.  Do this by pretending tht the current time is in the	*/
			/* middle of the very next bucket.								*/
			oms_bgutil_next_app_bucket_time_set (&(puip->current_bucket_start_time),
				&(puip->current_bucket_end_time),
				puip->current_bucket_end_time + bucket_length/2.0);

			/* Check to see if there are any buckets without explicit		*/
			/* between the one we just finished processing and the one		*/
			/* containing the current time.									*/
			if (puip->current_bucket_end_time < cur_time)
				{
				/* We have some buckets without any explicit traffic.		*/
				/* We could just loop through them, but we can just			*/
				/* process them all at once.								*/

				/* We already have the start time.  Now we just calculate	*/
				/* the end time.											*/
				bucket_number = (int)(cur_time / bucket_length);
				puip->current_bucket_end_time = bucket_length * (double)bucket_number;

				/* Find the peak for the new (possibly big) bucket!			*/

				oms_bgutil_process_flow_alone (chan_state_ptr, cur_time);

				/* Now set the current bucket to the right interval, that	*/
				/* is, the one containing the current time.					*/
				oms_bgutil_next_app_bucket_time_set (&(puip->current_bucket_start_time),
					&(puip->current_bucket_end_time), cur_time);
				}

			/* reset current_explicit_hash & bucket_explicit_traffic */
			/* reset bucket_peak_flow_info to current flows */
			/* At this point the bucket times have been set to reflect the	*/
			/* bucket we are in right now at this current simulation time.	*/
			if (OPC_TRUE == ltrace_peakinfo_active)
				{
				sprintf(msg0,
					"Calling link_report_peak_info_update to reset peak to current flows: tx_ch_objid = %d, times = (%f to %f)",
					tx_ch_objid,
					puip->current_bucket_start_time, cur_time);
				op_prg_odb_print_major (msg0, "Is this really necessary?", OPC_NIL);
				}

			/* flow_peak_total_util was set to negative, so this call 		*/
			/* detect zero as a peak for the new bucket!					*/
			oms_bgutil_link_report_peak_info_update (chan_state_ptr,
				puip->current_bucket_start_time, oms_bgutil_min(cur_time,puip->current_bucket_end_time));
			}

		/* Check whether this is a non-tracer packet. */
		if (! op_pk_encap_flag_is_set (pkptr, OMSC_BGUTIL_ENCAP_FLAG_INDEX))
			{
				oms_bgutil_process_explicit_packet (pkptr, puip);
			}

		}
	FOUT;
	}

static double
oms_bgutil_app_bucket_length_get (void)
	{
	static double bucket_length = -1.0;	/* static variable to remember it once it is computed. */

/** PURPOSE:  Function to retrieve bucket length.							**/
/** REQUIRES: simulation duration and values per statistic from sim			**/
/** attributes.																**/
/** EFFECTS:  Calculates bucket length and caches it for subsequent calls.	**/

	FIN (oms_bgutil_app_bucket_length_get (void));
	if (bucket_length < 0.0)
		{
		/* Calculate bucket length from simulation parameters */
		bucket_length = Oms_Sim_Attr_Duration_Get () /
			oms_bgutil_values_per_statistic_get ();
		}
	FRET (bucket_length);
	}

static void
oms_bgutil_next_app_bucket_time_set (
	double *start,				/* output: next bucket start time */
	double *end,				/* output: next bucket end time */
	double current)				/* input: the current time */
	{
	double bucket_length;
	int bucket_number;

/** PURPOSE:  Function to calculate times for the next bucket.				**/
/** REQUIRES: Current time and the bucket length.							**/
/** EFFECTS:  Start and end times are calculated for a bucket which			**/
/** includes the "current time".											**/
/** Calls oms_bgutil_app_bucket_length_get () to get the bucket length.		**/

	FIN (oms_bgutil_next_app_bucket_time_set (void));
	bucket_length = oms_bgutil_app_bucket_length_get ( );
	bucket_number = (int)(current / bucket_length);
	*start = bucket_length * (double)bucket_number;
	*end = *start + bucket_length;
	FOUT;
	}

static void
oms_bgutil_process_app_bucket (OmsT_Pipeline_Channel_State* chstate_ptr, double cur_time)
	{
	OmsT_Bgutil_Link_Usage_Info		*puip;
	double							bucket_explicit_utilization;
	double							bucket_size;
	double							bucket_peak_utilization;
	char							msg0 [512];
	char							msg1 [512];
	char							msg2 [512];
	char							msg3 [512];

/** PURPOSE:  Examines current bucket period (just ended) to determine if	**/
/** it represents a peak in traffic.										**/
/** REQUIRES: Channel state structure, esp the peak usage info structure.	**/
/** EFFECTS:  If a new peak is found, the particulars are saved.			**/
/** The current flow peak and the bucket are reset to zero.					**/

	FIN (oms_bgutil_process_app_bucket (chstate_ptr, curtime));

	puip = chstate_ptr->peak_usage_info_ptr;

	/* If necessary, finish peak detection for the current bucket.			*/
	if (OPC_TRUE == ltrace_peakinfo_active)
		{
		sprintf(msg0,
			"process_bucket: calling link_report_peak_info_update: last update time = %f, bucket end time = %f",
			puip->last_peak_info_update_time,
			puip->current_bucket_end_time);
		op_prg_odb_print_major (msg0, OPC_NIL);
		}

	if (puip->last_peak_info_update_time < puip->current_bucket_end_time)
		{
		oms_bgutil_link_report_peak_info_update (chstate_ptr,
			puip->last_peak_info_update_time, puip->current_bucket_end_time);
		}

	/* Calculate bucket_explicit_utilization for the current bucket.		*/
	/* from bucket_explicit_traffic, bucket_size and link capacity			*/
	bucket_size = puip->current_bucket_end_time - puip->current_bucket_start_time;
	/* The last bucket may be small, so we may want to ensure a minimum		*/
	/* size or skip the rest if bucket is too small.						*/
	if (bucket_size < 1.0)
		bucket_size = 1.0;
	bucket_explicit_utilization = (double)puip->current_bucket_explicit_traffic /
		(bucket_size * chstate_ptr->data_rate);

	/* Calculate bucket_peak_utilization (for the current bucket)			*/
	/* by adding bucket_explicit_utilization + bucket_flow_peak (from		*/
	/* total_util in bucket_peak_flow_info)									*/
	bucket_peak_utilization = bucket_explicit_utilization + puip->flow_peak_total_util; 

	if (OPC_TRUE == ltrace_apptrack_active)
		{
		/* Print out debugging information. */
		sprintf (msg0, "Processing bucket at time = %f", cur_time);
		op_prg_odb_print_major (msg0, OPC_NIL);
		sprintf (msg0, "our explicit traffic is " OPC_PACKET_SIZE_FMT ", data rate is %f, utilization is %f",
			puip->current_bucket_explicit_traffic,
			chstate_ptr->data_rate, bucket_explicit_utilization);
		sprintf (msg1, "flow_peak_util is %f, bucket_peak_util is %f",
			puip->flow_peak_total_util, bucket_peak_utilization);
		sprintf (msg2, "Times: flow = (%f to %f), bucket = (%f to %f)",
			puip->flow_peak_start_time, puip->flow_peak_end_time,
			puip->current_bucket_start_time, puip->current_bucket_end_time);
		if (bucket_peak_utilization > puip->run_peak_total_util)
			sprintf (msg3, "This is a new peak: Former peak was %f", puip->run_peak_total_util);
		else
			sprintf (msg3, "Not a new peak: Former peak was %f", puip->run_peak_total_util);

		op_prg_odb_print_minor (msg0, msg1, msg2, msg3, OPC_NIL);
		}


	/* Look for the case in which we have no explicit traffic and level is the same. */
	/* We want to be able to extend the period. */
	if ((fabs (bucket_peak_utilization - puip->run_peak_total_util) <= 1e-9)
		&& (puip->run_peak_explicit_util == 0.0 && bucket_explicit_utilization == 0.0))
		{
		if (puip->run_peak_end_time >= puip->flow_peak_start_time)
			puip->run_peak_end_time = puip->flow_peak_end_time;
		/* It's not necessary to reset the hash table, since there was no	*/
		/* explicit traffic.												*/
		}
	else if (bucket_peak_utilization > puip->run_peak_total_util)
		{
		/* We have a new peak utilization.									*/
		/* Make the current explicit traffic hash table into the peak.		*/
		/* Get rid of old explicit traffic hash table, move the current		*/
		/* to the peak, and create a new current table.						*/
		if (puip->run_peak_explicit_hash_ptr != OPC_NIL)
			{
			prg_bin_hash_table_destroy (puip->run_peak_explicit_hash_ptr, prg_mem_free);
			}
		puip->run_peak_explicit_hash_ptr = puip->current_explicit_hash_ptr;
		puip->current_explicit_hash_ptr = prg_bin_hash_table_create(10 /*arbitrary 1024 table size*/, sizeof (int));
		puip->run_peak_bucket_size = bucket_size;

		/* Record new peak value.											*/
		puip->run_peak_total_util = bucket_peak_utilization;
		puip->run_peak_static_util = puip->flow_peak_static_util; 
		puip->run_peak_explicit_util = bucket_explicit_utilization;

		/* Calculate start and end times of new peak						*/
		if (bucket_explicit_utilization == 0.0)
			{
			/* It's just the flows */
			puip->run_peak_start_time = puip->flow_peak_start_time;
			puip->run_peak_end_time = puip->flow_peak_end_time;
			}
		else if (puip->flow_peak_total_util == 0.0)
			{
			/* It's just the explict traffic that participate. */
			puip->run_peak_start_time = puip->current_bucket_start_time;
			puip->run_peak_end_time = puip->current_bucket_end_time;
			}
		else
			{
			/* The normal case:													*/
			puip->run_peak_start_time = oms_bgutil_max(puip->flow_peak_start_time, puip->current_bucket_start_time);
			puip->run_peak_end_time = oms_bgutil_min(puip->flow_peak_end_time, puip->current_bucket_end_time);
			/* Check for pathology.												*/
			/* We have to be prepared for the times of the bucket and the		*/
			/* bucket_peak_flow_info to be disjoint :-(							*/
			if (puip->run_peak_start_time > puip->run_peak_end_time)
				{
				sprintf(msg0, "flow = (%f to %f), bucket = (%f to %f)",
					puip->flow_peak_start_time, puip->flow_peak_end_time,
					puip->current_bucket_start_time, puip->current_bucket_end_time);

				op_sim_error(OPC_SIM_ERROR_DIAGNOSTIC,
					"Application tracking:  Pathological case:  times don't overlap",
					msg0);
				if (puip->flow_peak_start_time < puip->current_bucket_start_time)
					{
					puip->run_peak_start_time = puip->current_bucket_start_time;
					puip->run_peak_end_time =  puip->run_peak_start_time + 1.0;
					}
				else
					{
					puip->run_peak_end_time = puip->current_bucket_end_time;
					puip->run_peak_start_time =  puip->run_peak_end_time - 1.0;
					}
				}
			}
		/* save flow list from bucket_peak_flow_info*/
		/* Empty old run peak flow list */
		prg_list_free(&(puip->run_peak_flow_list));
		prg_list_elems_copy (&(puip->flow_peak_list), &(puip->run_peak_flow_list));
		}
	else
		{
		/* Not a new peak.  Just reset our bucket. */
		prg_bin_hash_table_destroy (puip->current_explicit_hash_ptr, prg_mem_free);
		puip->current_explicit_hash_ptr = prg_bin_hash_table_create(10 /*arbitrary 1024 table size*/, sizeof (int));
		}
	/* Finish resetting things. */
	puip->current_bucket_explicit_traffic = 0.0;
	/* Empty old bucket peak flow list */
	prg_list_free(&(puip->flow_peak_list));
	/* Set flow_peak_total_util to negative, so zero will be considered to	*/
	/* be a peak for the next bucket!										*/
	puip->flow_peak_total_util = -1.0;

	FOUT;
	}

static void
oms_bgutil_process_flow_alone (OmsT_Pipeline_Channel_State* chstate_ptr, double cur_time)
	{
	OmsT_Bgutil_Link_Usage_Info		*puip;
	char							msg0 [512];
	char							msg1 [512];
	char							msg2 [512];
	char							msg3 [512];

/** PURPOSE:  Examines current period (just ended) to determine if it		**/
/** represents a peak in traffic.  However, we know that the explicit		**/
/** traffic for the entire period is zero.									**/
/** REQUIRES: Channel state structure, esp the peak usage info structure.	**/
/** EFFECTS:  If a new peak is found, the particulars are saved.			**/
/** The current flow peak and the bucket are reset to zero.					**/

	FIN (oms_bgutil_process_flow_alone (chstate_ptr, curtime));

	puip = chstate_ptr->peak_usage_info_ptr;

	/* If necessary, finish peak detection for the current interval.		*/
	if (OPC_TRUE == ltrace_peakinfo_active)
		{
		sprintf(msg0,
			"process_flow_alone: calling link_report_peak_info_update: last update time = %f, interval end time = %f",
			puip->last_peak_info_update_time, cur_time);
		op_prg_odb_print_major (msg0, OPC_NIL);
		}

	if (puip->last_peak_info_update_time < cur_time)
		{
		oms_bgutil_link_report_peak_info_update (chstate_ptr,
			puip->last_peak_info_update_time, cur_time);
		}

	if (OPC_TRUE == ltrace_apptrack_active)
		{
		/* Print out debugging information. */
		sprintf (msg0, "Processing bucket at time = %f", cur_time);
		op_prg_odb_print_major (msg0, OPC_NIL);
		sprintf (msg1, "flow_peak_util is %f", puip->flow_peak_total_util); 
		sprintf (msg2, "Times: flow = (%f to %f), bucket = (%f to %f)",
			puip->flow_peak_start_time, puip->flow_peak_end_time,
			puip->current_bucket_start_time, puip->current_bucket_end_time);
		if (puip->flow_peak_total_util > puip->run_peak_total_util)
			sprintf (msg3, "This is a new peak: Former peak was %f", puip->run_peak_total_util);
		else
			sprintf (msg3, "Not a new peak: Former peak was %f", puip->run_peak_total_util);

		op_prg_odb_print_minor (msg0, msg1, msg2, msg3, OPC_NIL);
		}


	/* Look for the case in which we have no explicit traffic and level is the same. */
	/* We want to be able to extend the period. */
	if ((fabs (puip->flow_peak_total_util - puip->run_peak_total_util) <= 1e-9)
		&& (puip->run_peak_explicit_util == 0.0 ))
		{
		if (puip->run_peak_end_time >= puip->flow_peak_start_time)
			puip->run_peak_end_time = puip->flow_peak_end_time;
		/* It's not necessary to reset the hash table, since there was no	*/
		/* explicit traffic.												*/
		}
	else if (puip->flow_peak_total_util > puip->run_peak_total_util)
		{
		/* We have a new peak utilization.									*/
		/* Make the current explicit traffic hash table into the peak.		*/
		/* Get rid of old explicit traffic hash table, move the current		*/
		/* to the peak, and create a new current table.						*/
		/* Yes, the current one should be empty.							*/
		if (puip->run_peak_explicit_hash_ptr != OPC_NIL)
			{
			prg_bin_hash_table_destroy (puip->run_peak_explicit_hash_ptr, prg_mem_free);
			}
		puip->run_peak_explicit_hash_ptr = puip->current_explicit_hash_ptr;
		puip->current_explicit_hash_ptr = prg_bin_hash_table_create(10 /*arbitrary 1024 table size*/, sizeof (int));
		puip->run_peak_bucket_size = 1.0;		/* pro forma */

		/* Record new peak value.											*/
		puip->run_peak_total_util = puip->flow_peak_total_util;
		puip->run_peak_static_util = puip->flow_peak_static_util; 
		puip->run_peak_explicit_util = 0.0; 

		/* Calculate start and end times of new peak						*/
		/* It's just the flows */
		puip->run_peak_start_time = puip->flow_peak_start_time;
		puip->run_peak_end_time = puip->flow_peak_end_time;
		/* Empty old run peak flow list */
		prg_list_free(&(puip->run_peak_flow_list));
		prg_list_elems_copy (&(puip->flow_peak_list), &(puip->run_peak_flow_list));
		}
	else
		{
		/* Not a new peak.  Just reset our bucket. */
		prg_bin_hash_table_destroy (puip->current_explicit_hash_ptr, prg_mem_free);
		puip->current_explicit_hash_ptr = prg_bin_hash_table_create(10 /*arbitrary 1024 table size*/, sizeof (int));
		}
	/* Finish resetting things. */
	puip->current_bucket_explicit_traffic = 0.0;
	/* Empty old bucket peak flow list */
	prg_list_free(&(puip->flow_peak_list));
	/* Set flow_peak_total_util to negative, so zero will be considered to	*/
	/* be a peak for the next bucket!										*/
	puip->flow_peak_total_util = -1.0;

	FOUT;
	}

static void
oms_bgutil_process_explicit_packet (Packet *pkptr, OmsT_Bgutil_Link_Usage_Info *puip)
	{
	OpT_Packet_Size					pk_len;
	OmsT_Bgutil_Explicit_Traffic	*value_ptr;
	int								num_types;
	OpT_uInt32						*type_array;
	static OpT_uInt32				int_array[1] = {OPC_APPTRACK_APP_TYPE_INVALID};
	int								idx;
	Objid							link_objid;
	int								ch_idx;
	char							link_hname [OMSC_HNAME_MAX_LEN];

/** PURPOSE:  Save statistics in a bucket for actual (not tracer) packets.	**/
/** REQUIRES: Pointer to a packet and the struct to accumulate statistics	**/
/** for the particular link and direction.  Both pointers are checked		**/
/** before the function is called.											**/
/** EFFECTS:  The total traffic byte count is incremented, and entries are	**/
/** made in a data base of application types and byte counts.				**/

	FIN (oms_bgutil_process_explicit_packet (pkptr, puip));

	/* First increment the total traffic byte count.						*/
	pk_len = op_pk_total_size_get (pkptr);

	if (OPC_TRUE == ltrace_apptrack_active)
		{
		/* Print out debugging information. */
		link_objid = op_td_get_int (pkptr, OPC_TDA_PT_LINK_OBJID);
		ch_idx = op_td_get_int (pkptr, OPC_TDA_PT_TX_CH_OBJID);
		oms_tan_hname_get (link_objid, link_hname);

		/* not so verbose, please
		sprintf (msg0, "oms_bgutil_process_explicit_packet:  %s channel %d", link_hname, ch_idx);
		op_prg_odb_print_major (msg0, OPC_NIL);

		sprintf (msg0, "sim time = %f, packet size = " OPC_PACKET_SIZE_FMT, op_sim_time (), pk_len);

		op_prg_odb_print_minor (msg0, OPC_NIL);
		*/
		printf ("oms_bgutil_process_explicit_packet:  %s channel %d, ", link_hname, ch_idx);
		printf ("sim time = %f, packet size = " OPC_PACKET_SIZE_FMT "\n", op_sim_time (), pk_len);
		}

	puip->current_bucket_explicit_traffic += pk_len;

	/* call apptrack_pk_type_info_get () to get list of application types in packet. */
	if (OPC_COMPCODE_FAILURE == apptrack_pk_type_info_get (pkptr, &num_types, &type_array) || num_types < 1)
		{
		/* This did not go well.  Fake the results. */
		num_types = 1;
		type_array = int_array;
		}

	/* For all the application types supported by this packet, record the byte count.	*/
	for (idx = 0; idx < num_types; idx++)
		{
		value_ptr = (OmsT_Bgutil_Explicit_Traffic *) prg_bin_hash_table_item_get
			(puip->current_explicit_hash_ptr, &type_array[idx]);
		if (value_ptr == OPC_NIL)
			{
			value_ptr = (OmsT_Bgutil_Explicit_Traffic *) op_prg_pmo_alloc (apptrack_pmh);
			value_ptr->app_id = type_array[idx];
			value_ptr->traffic_bytes = pk_len;
			prg_bin_hash_table_item_insert (puip->current_explicit_hash_ptr, &type_array[idx], value_ptr, PRGC_NIL);
			}
		else
			{
			value_ptr->traffic_bytes += pk_len;
			}
		}

	FOUT;
	}


#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

