/* PROVENANCE: the reference's own process model wimax/wimax_attribute_definer.pr.m, OPNET Modeler 14.5 standard model
 * library, turned into its C form by the reference's own tool in the reference VM:
 *   op_mko.exe -type pr -m wimax_attribute_definer -mod_dirs C:\Users\Docker\nlgen_pr
 * (50073 bytes, 1204 lines as generated; sha256 9abcfcafeb916a5128c9b92296d4bc3ed47b26709996136e5770fd644886c706).
 * The installation ships this model as a .pr.m only. Manifest row: model `wimax_attribute_definer` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum.
 * Not our work. Used under the permission recorded in sim/CONTRACT.md. Taken in by the bulk
 * import (sim/tools/opnet/bulk_import.py, sim/docs/bulk-import.md). Changes: this header; CR
 * removed.
 */
/* Process model C form file: wimax_attribute_definer.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char wimax_attribute_definer_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2AFA57 6B2AFA57 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

/***** Include files *****/
#include <oms_data_def.h>
#include <wimax_support.h>
#include <wimax_phy_support.h>
#include <wimax_notif_log_support.h>

/*** Constants ***/

/* Special Attribute Values */
#define	WIMAXC_25_PRCNT_UL_SUBFR	-1
#define	WIMAXC_50_PRCNT_UL_SUBFR	-2
#define	WIMAXC_75_PRCNT_UL_SUBFR	-3
	
/*** External Global Variables ***/
extern int 			global_efficiency_level; 
extern int			class_global_counter;

/*** Function Prototypes ***/
static void			wimax_attribute_service_class_parse (void); 
static void			wimax_attribute_phy_profiles_parse (void); 
static void			wimax_attribute_by_type_phy_profiles_parse (const char* attr_name, WimaxT_Phy_Type profile_type);
static void			wimax_attribute_contention_delay_params_parse (void);
static void			wimax_attribute_efficiency_mode_parse(void);
static void			wimax_attribute_freq_division_parse (char* profile_name, Objid zones_cattr_objid, WimaxT_Frequency_Division** freq_info_pptr); 
static void         wimax_attribute_burst_profiles_parse (WimaxT_Region region);
static Boolean         wimax_attribute_profile_set_is_valid (WimaxT_Burst_Profile_Set * profile_set_ptr, WimaxT_Region region);

/* End of Header Block */

#if !defined (VOSD_NO_FIN)
#undef	BIN
#undef	BOUT
#define	BIN		FIN_LOCAL_FIELD(_op_last_line_passed) = __LINE__ - _op_block_origin;
#define	BOUT	BIN
#define	BINIT	FIN_LOCAL_FIELD(_op_last_line_passed) = 0; _op_block_origin = __LINE__;
#else
#define	BINIT
#endif /* #if !defined (VOSD_NO_FIN) */



/* State variable definitions */
typedef struct
	{
	/* Internal state tracking for FSM */
	FSM_SYS_STATE
	/* State Variables */
	Objid	                  		my_id                                           ;
	Objid	                  		my_node_id                                      ;
	} wimax_attribute_definer_state;

#define my_id                   		op_sv_ptr->my_id
#define my_node_id              		op_sv_ptr->my_node_id

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	wimax_attribute_definer_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((wimax_attribute_definer_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void
wimax_attribute_service_class_parse (void)
	{
	Objid							classes_objid;
	Objid							ith_class_objid; 
	int								num_classes; 
	int								ith_class; 
	WimaxT_Service_Class*			svc_class_ptr = OPC_NIL; 
	char							string_buffer [256]; 
	
	/* Parses global attribute that define service classes */
	FIN (wimax_attribute_service_class_parse ()); 
	
	/* Get a handle to the compound attribute where the */
	/* service classes are defined. These are service   */
	/* class definitions global to the entire network.  */
	op_ima_obj_attr_get (my_id, "MAC Service Class Definitions", &classes_objid);
	
	/* Determine the number of service classes */
	num_classes = op_topo_child_count (classes_objid, OPC_OBJTYPE_GENERIC); 
	
	/* Go over the set of classes, parse each of them and register */
	/* them in the network-wide attribute database. 			   */
	for (ith_class = 0; ith_class < num_classes; ith_class ++)
		{
		/* Obtain the i-th class */
		ith_class_objid = op_topo_child (classes_objid, OPC_OBJTYPE_GENERIC, ith_class);	
		
		/* Allocate the memory to store information about this class */
		svc_class_ptr = (WimaxT_Service_Class*) op_prg_mem_alloc (sizeof (WimaxT_Service_Class)); 
		
		/* Parse the attributes and fill in the data structure */
		op_ima_obj_attr_get_str (ith_class_objid, "Service Class Name", 255, string_buffer); 
		svc_class_ptr->name = prg_string_copy (string_buffer); 

		op_ima_obj_attr_get_int32 (ith_class_objid, "Traffic Priority", &svc_class_ptr->traffic_priority); 
		op_ima_obj_attr_get (ith_class_objid, "Scheduling Type", &svc_class_ptr->scheduling_type); 
		op_ima_obj_attr_get_int32 (ith_class_objid, "Maximum Sustained Traffic Rate", &svc_class_ptr->max_sustained_traffic_rate); 
		op_ima_obj_attr_get_int32 (ith_class_objid, "Maximum Traffic Burst", &svc_class_ptr->max_traffic_burst); 
		op_ima_obj_attr_get_int32 (ith_class_objid, "Minimum Reserved Traffic Rate", &svc_class_ptr->min_reserved_traffic_rate);
		
		/* Make sure that the Max sustained Traffic Rate is  */
		/* at least as much as the minimum reserved traffic  */
		/* rate												 */
		if (svc_class_ptr->max_sustained_traffic_rate < svc_class_ptr->min_reserved_traffic_rate)
			{
			svc_class_ptr->max_sustained_traffic_rate =	svc_class_ptr->min_reserved_traffic_rate;
			
			/* Write a log message indicating that the change*/
			/* was made										 */
			wimax_min_max_traffic_rate_inconsistent_log_write (svc_class_ptr->name);
			}
		
		/* Maximum Latency is parsed only for UGS and ertPS. */
		if (WimaxC_UGS == svc_class_ptr->scheduling_type ||
			WimaxC_ertPS == svc_class_ptr->scheduling_type)
			{
			/* The maximum latency is expressed in milliseconds */
			op_ima_obj_attr_get_dbl (ith_class_objid, "Maximum Latency", &svc_class_ptr->max_latency);
			
			/* Adjust it from milliseconds to seconds before proceeding */
			svc_class_ptr->max_latency /= (double) MILLISECONDS_TO_ONE_SECOND; 
			}
		else
			{
			svc_class_ptr->max_latency = WIMAXC_INVALID_LATENCY; 
			}
		
		/* Assign a unique number to each service class.		*/
		svc_class_ptr->class_id = class_global_counter++;
		
		/* Initialize time between unsolicited polls */
		/* which applies only for rtPS, nrtPS conn.  */
		svc_class_ptr->inter_poll_time = WIMAX_POLL_INTERVAL_DEFAULT;
	
		/* For rtPS, nrtPS connections, parse the */
		/* the time between unsolicited polls. 	  */
		if ((WimaxC_rtPS == svc_class_ptr->scheduling_type) || (WimaxC_nrtPS == svc_class_ptr->scheduling_type))
			{
			op_ima_obj_attr_get_dbl (ith_class_objid, "Unsolicited Poll Interval", &svc_class_ptr->inter_poll_time); 
			svc_class_ptr->inter_poll_time /= MILLISECONDS_TO_ONE_SECOND; 
			
			if (WIMAX_TRACE_POLLING)
				{
				char	msg [256]; 
				char 	sched_type [8]; 
				
				if (WimaxC_rtPS == svc_class_ptr->scheduling_type)
					sprintf (sched_type, "rtPS"); 
				else
					sprintf (sched_type, "nrtPS"); 
				
				if (svc_class_ptr->inter_poll_time == WIMAX_POLL_INTERVAL_DEFAULT)
					{
					sprintf (msg, "%s service class %s parses an Unsolicited Polling Interval value of Auto-Calculated", 
						sched_type, svc_class_ptr->name); 
					}
				else
					{
					sprintf (msg, "%s service class %s parses an Unsolicited Polling Interval value of %.10f seconds", 
						sched_type, svc_class_ptr->name, svc_class_ptr->inter_poll_time); 
					}
				
				op_prg_odb_print_major (msg, OPC_NIL); 
				}
			}
		
		/* Insert it in the network-side data repository, */
		/* managed via oms_data functions. 				  */
		oms_data_def_entry_insert ("Wimax Service Class", svc_class_ptr->name, (void*) svc_class_ptr); 
		}
		
	FOUT; 
	}

static void
wimax_attribute_phy_profiles_parse (void)
	{
	/* Parse the global PHY profiles. 				  */
	/* There are two types of PHY profiles in 802.16: */
	/* 1. Single Carrier (SC)						  */
	/* 2. Orthogonal Frequency Division Multiplexing  */
	/*    (OFDM)									  */
	FIN (wimax_attribute_phy_profiles_parse ()); 
	
	wimax_attribute_by_type_phy_profiles_parse ("SC PHY Profiles", WimaxC_SC); 
	
	wimax_attribute_by_type_phy_profiles_parse ("OFDM PHY Profiles", WimaxC_OFDMA); 
	
	FOUT;
	}
	

static void			
wimax_attribute_by_type_phy_profiles_parse (const char* attr_name, WimaxT_Phy_Type profile_type)
	{
	WimaxT_Phy_Profile*		phy_profile_ptr = OPC_NIL; 
	Objid					profiles_cattr_objid; 
	Objid					cattr_objid; 
	Objid					child_objid; 
	Objid					child2_objid; 
	int						num_profiles; 
	int						ith_profile;
	Objid					ith_profile_objid; 
	char					string_buffer [256]; 
	int						num_contention_symbols 			= 10;
	int						ul_subframe_size;
	double					proportion_bw_req_contention 	= 50.0; 
	double					proportion_rng_contention	 	= 50.0; 
	double					symbol_times_multiple	= 1.0; 
	
	/* Parse the global PHY profiles */
	FIN (wimax_attribute_by_type_phy_profiles_parse ()); 
	
	/* Get the compound attribute describing */
	/* Single Carrier PHY profiles. 		 */
	op_ima_obj_attr_get (my_id, attr_name, &profiles_cattr_objid);  
	
	num_profiles = op_topo_child_count (profiles_cattr_objid, OPC_OBJTYPE_GENERIC); 
	
	/* Go over the set of profiles, parse each of them and  */
	/* register them in the network-wide attribute database */
	for (ith_profile = 0; ith_profile < num_profiles; ith_profile ++)
		{
		/* Obtain the ith profile */
		ith_profile_objid = op_topo_child (profiles_cattr_objid, OPC_OBJTYPE_GENERIC, ith_profile); 
		
		/* Allocate the memory to store information about this profile. */
		/* This memory will not be de-allocated during the simulation,  */
		/* and will persist in a global repository of information.     */
		phy_profile_ptr = (WimaxT_Phy_Profile*) op_prg_mem_alloc (sizeof (WimaxT_Phy_Profile));
		
		/* Parse the profile name. This name will be used to   */
		/* obtain the reference to the profile parameters from */
		/* the oms_data global information repository.         */
		op_ima_obj_attr_get_str (ith_profile_objid, "Profile Name", 255, string_buffer); 
		phy_profile_ptr->name = prg_string_copy (string_buffer); 
		
		/* Set the profile type (SC or OFDMA) */
		phy_profile_ptr->type = profile_type;
		
		/* Parse the frame duration */
		op_ima_obj_attr_get_dbl (ith_profile_objid, "Frame Duration", &phy_profile_ptr->frame_duration); 
		
		if (phy_profile_ptr->frame_duration == 0.0)
			{
			/* Urge the user to change the zero value */
			/* and inform this profile is ignored. 	  */
			wimax_zero_phy_params_not_allowed_log_write ((WimaxC_SC == profile_type ? "SC": "OFDMA"), 
				phy_profile_ptr->name, "Frame Duration"); 
			
			/* Ignore this profile */
			op_prg_mem_free (phy_profile_ptr->name); 
			op_prg_mem_free (phy_profile_ptr); 
			continue; 
			}
		
		/* Adjust from milliseconds to seconds. 	*/
		/* All the subsequent computations (e.g.  	*/
		/* for mapping) are performed in seconds.	*/
		phy_profile_ptr->frame_duration /= MILLISECONDS_TO_ONE_SECOND; 
		
		/* Parse the symbol duration */
		op_ima_obj_attr_get_dbl (ith_profile_objid, "Symbol Duration", &phy_profile_ptr->symbol_duration); 

		if (phy_profile_ptr->symbol_duration == 0.0)
			{
			/* Urge the user to change the zero value */
			/* and inform this profile is ignored. 	  */
			wimax_zero_phy_params_not_allowed_log_write ((WimaxC_SC == profile_type ? "SC": "OFDMA"), 
				phy_profile_ptr->name, "Symbol Duration"); 
			
			/* Ignore this profile */
			op_prg_mem_free (phy_profile_ptr->name); 
			op_prg_mem_free (phy_profile_ptr); 
			continue; 
			}
		
		/* Adjust from milliseconds to seconds. */
		phy_profile_ptr->symbol_duration /= MICROSECONDS_TO_ONE_SECOND; 

		if (WimaxC_OFDMA == profile_type)
			{
			/* For OFDMA systems (multiple frequency carriers)		*/
			/* the number of subcarriers is given in an attribute 	*/
			op_ima_obj_attr_get_int32(ith_profile_objid, "Number of Subcarriers", &phy_profile_ptr->num_subcarriers); 
			phy_profile_ptr->fft_index = wimax_phy_support_fft_size_index_get (phy_profile_ptr->num_subcarriers);			
			}
		else
			{
			/* For the SC, there is only one subcarrier. */
			phy_profile_ptr->num_subcarriers = 1; 
			
			/* Also, while we are here we can also parse the allocation   */
			/* quantum for SC. The allocation quantum for SC is same for  */
			/* the whole frame (as opposed to OFDMA, where the allocation */
			/* varies on a per-zone basis). 							  */
			op_ima_obj_attr_get_int32 (ith_profile_objid, "Allocation Quantum", &phy_profile_ptr->allocation_quantum);
			}
		
		/* Parse frame structure settings. 		   */
		/* These settings have to do with overhead */
		/* areas that are present on the frame.    */
		op_ima_obj_attr_get (ith_profile_objid, "Frame Structure", &cattr_objid); 
		child_objid = op_topo_child (cattr_objid , OPC_OBJTYPE_GENERIC, 0); 
		
		/* Parse durations of gaps (RTG, TTG), which are expressed in microseconds */					   
		op_ima_obj_attr_get_dbl (child_objid, "TTG", &phy_profile_ptr->duration_TTG); 
		op_ima_obj_attr_get_dbl (child_objid, "RTG", &phy_profile_ptr->duration_RTG); 
		/* Translate the gap values from microseconds into seconds */
		phy_profile_ptr->duration_TTG /= (double) MICROSECONDS_TO_ONE_SECOND; 
		phy_profile_ptr->duration_RTG /= (double) MICROSECONDS_TO_ONE_SECOND; 
		
		/* Compute the lengh of the frame in time, in 	*/
		/* units of symbol time. In multiple-carrier  	*/
		/* systems like OFDMA, this quantity is not   	*/
		/* the same as the frame capacity in symbols.	*/
		/* Also, gaps like TTG and RTG may not be an    */
		/* integer multiple of symbol time (they are in */
		/* SC PHY profiles, but not in OFDMA) - hence   */
		/* subtract RTG and TTG from frame duration.    */
		symbol_times_multiple = (phy_profile_ptr->frame_duration - 
			phy_profile_ptr->duration_TTG - phy_profile_ptr->duration_RTG)/phy_profile_ptr->symbol_duration;
		phy_profile_ptr->num_symbol_times_per_frame = (int) (symbol_times_multiple + 0.5);
		/* Let RTG pick up any slack left after an integer number of symbols */
		phy_profile_ptr->duration_RTG += (symbol_times_multiple - (double)phy_profile_ptr->num_symbol_times_per_frame) * phy_profile_ptr->symbol_duration; 

		/* Note that both SC and OFDMA have atomic units of allocation, */
		/* referred to as allocation quantum. No amount in symbols can  */
		/* be allocated that is below the allocation quantum. The allo- */
		/* cation quantum is specified on a per PHY profile basis. 		*/		
		
		/* Compute the total number of symbols per frame. This computation */
		/* is same for SC and OFDMA, where in SC case the number of sub-   */
		/* carriers is considered to be 1. Note that this computation gives*/
		/* the "raw" symbol capacity of the frame. Some symbols may not be */
		/* be usable to carry data, either because they fall on pilot or   */
		/* null subcarriers or because they fall in such gaps as TTG, RTG. */
		phy_profile_ptr->num_symbols_per_frame = phy_profile_ptr->num_subcarriers * phy_profile_ptr->num_symbol_times_per_frame; 

		/* Parse Frame Control Header area, in symbols for DC profiles.	*/
		if (phy_profile_ptr->type == WimaxC_SC)
			op_ima_obj_attr_get_int32 (child_objid, "FCH", &phy_profile_ptr->duration_FCH); 
		else
			/* Get the repetition count to be applied to DL-MAP in Dl	*/
			/* subframe for OFDM profiles.								*/
			op_ima_obj_attr_get (child_objid, "DL-MAP Repetition Count", &phy_profile_ptr->dl_map_rep_count);
					
		/* Parse duration of preambles, in symbols.    */
		op_ima_obj_attr_get_int32 (child_objid, "Frame Preambles", &phy_profile_ptr->duration_preambles);
		
		/* Parse the UL/DL boundary variability */
		op_ima_obj_attr_get (child_objid, "UL/DL Boundary", &cattr_objid); 
		child2_objid = op_topo_child (cattr_objid, OPC_OBJTYPE_GENERIC, 0); 
		/* We do not support variable boundary. For now ignore the corresponding */
		/* attribute. Instead, set the UL/DL variability to not variable. 		 */
		/* op_ima_obj_attr_get_toggle (child2_objid, "Boundary Position", &phy_profile_ptr->is_uldl_boundary_variable); */
		phy_profile_ptr->is_uldl_boundary_variable = OPC_FALSE; 
		
		/* Compute the UL and DL subframe sizes under the specified fixed		*/
		/* boundary.															*/
		if (phy_profile_ptr->is_uldl_boundary_variable == OPC_FALSE)
			{
			op_ima_obj_attr_get_int32 (child2_objid, "UL Subframe Size", &ul_subframe_size); 

			/* The subframe size may have specified in symbols or as a ratio.	*/
			if (ul_subframe_size >= 0)
				{
				/* User specified the number of symbols in UL subframe directly.*/
				phy_profile_ptr->num_symbol_times_per_ul = ul_subframe_size;

				/* We require the DL subframe to be at least 25% of the frame,	*/
				/* so UL subframe cannot be larger than 75% of the frame.		*/
				if (4 * phy_profile_ptr->num_symbol_times_per_ul > 3 * phy_profile_ptr->num_symbol_times_per_frame)
					{
					phy_profile_ptr->num_symbol_times_per_ul = (3 * phy_profile_ptr->num_symbol_times_per_frame) >> 2;
					
					/* Write a log message to report the adjusment.				*/
					wimax_too_large_ul_subframe_log_write (phy_profile_ptr, ul_subframe_size);
					}
				}	
			else
				{
				/* The UL/DL boundary was specified using a ratio. The expected	*/
				/* values are 25, 50 and 75%. While dividing the frame, if 		*/
				/* rounding-off of a symbol is needed, then add the fraction to	*/
				/* UL subframe for 25 and 50% cases, and to DL subframe for 75%	*/
				/* case.														*/
				if (ul_subframe_size == WIMAXC_25_PRCNT_UL_SUBFR)
					phy_profile_ptr->num_symbol_times_per_ul = (phy_profile_ptr->num_symbol_times_per_frame + 3) >> 2;
				else if (ul_subframe_size == WIMAXC_50_PRCNT_UL_SUBFR)
					phy_profile_ptr->num_symbol_times_per_ul = (phy_profile_ptr->num_symbol_times_per_frame + 1) >> 1;
				else if (ul_subframe_size == WIMAXC_75_PRCNT_UL_SUBFR)
					phy_profile_ptr->num_symbol_times_per_ul = (phy_profile_ptr->num_symbol_times_per_frame * 3) >> 2;
				else
					op_sim_end ("Error in WiMAX Attribute Definer Process:", "Unexpected frame boundary UL/DL ratio for PHY profile.", OPC_NIL, OPC_NIL);
				}						
			
			/* Compute the time dimension (in symbol times) of the DL. The	*/
			/* rest	of the frame is the DL subframe.						*/
			phy_profile_ptr->num_symbol_times_per_dl = phy_profile_ptr->num_symbol_times_per_frame - phy_profile_ptr->num_symbol_times_per_ul; 

			/* Compute the duration of the DL subframe in seconds. The duration */
			/* contains the preambles, but does not include the TTG. 			*/
			phy_profile_ptr->dl_duration = phy_profile_ptr->num_symbol_times_per_dl * phy_profile_ptr->symbol_duration; 
			
			/* Compute the duration of the UL subframe in seconds. The duration */
			/* does not include the RTG. 										*/
			phy_profile_ptr->ul_duration = phy_profile_ptr->num_symbol_times_per_ul * phy_profile_ptr->symbol_duration;
			}

		/* Prepare to parse the contention areas on the UL. 	*/
		/* There are two different hierarchies for contention 	*/
		/* attributes:                                          */
		/* 1. SC contention attributes. 						*/
		/* 2. OFDMA contention attributes. 						*/
		/* Both cases appear under the "Contention Area" compound.*/
		op_ima_obj_attr_get (child_objid, "Contention Area", &cattr_objid); 
		child2_objid = op_topo_child (cattr_objid, OPC_OBJTYPE_GENERIC, 0);
	
		/* Branch off to parse the Single Carrier (SC) case. */
		if (WimaxC_SC == profile_type)
			{
			/* Total contention area in symbols, for SC */
			op_ima_obj_attr_get_int32 (child2_objid, "Total UL Contention", &num_contention_symbols);
			
			/* Contention for ranging */
			op_ima_obj_attr_get_dbl (child2_objid, "Bandwidth Request Contention", &proportion_bw_req_contention);
			proportion_bw_req_contention /= 100; 
			/* Contention for bandwidth requests */
			op_ima_obj_attr_get_dbl (child2_objid, "Ranging Contention", &proportion_rng_contention); 
			proportion_rng_contention /= 100;
			
			/* Compute the duration in symbol times of 		*/
			/* the contention area for bandwidth requests.	*/
			phy_profile_ptr->contention_prng_bwr_symbols = (int) ceil (proportion_bw_req_contention * (double) num_contention_symbols);
			
			/* Compute the duration in symbol times of 		*/
		    /* the contention area for ranging. 			*/
			phy_profile_ptr->contention_irng_ho_symbols = num_contention_symbols - phy_profile_ptr->contention_prng_bwr_symbols;
			
			/* Compute contention in slots. One slot is one transmission opportunity.*/
		    /* The slot size may differ between contention areas used for different  */
			/* purposes (e.g. intial ranging, bandwidth requesting). However, the    */
			/* slot is a constant within contention areas dedicated to same purpose. */
			phy_profile_ptr->contention_prng_bwr_slots = phy_profile_ptr->contention_prng_bwr_symbols/WIMAXC_SC_CONTEND_SLOT_BWR;
			phy_profile_ptr->contention_irng_ho_slots = phy_profile_ptr->contention_irng_ho_symbols/WIMAXC_SC_CONTEND_SLOT_IRNG; 
			}
		else 
			/* Branch off to parse the OFDMA case. */
			{
			Objid	child3_objid; 
			
			/* Initial and Handover Ranging - parse the rectangular allocation. */
			op_ima_obj_attr_get (child2_objid, "Initial Ranging Area", &cattr_objid); 
			child3_objid = op_topo_child (cattr_objid, OPC_OBJTYPE_GENERIC, 0); 
			op_ima_obj_attr_get (child3_objid, "Number of Symbol Times", &phy_profile_ptr->contention_irng_ho_symbols); 
			op_ima_obj_attr_get (child3_objid, "Number of Subchannels", &phy_profile_ptr->contention_irng_ho_subch); 
			
			/* Periodic Ranging and Bandwidth Requesting - parse the rectangular allocation. */
			op_ima_obj_attr_get (child2_objid, "Periodic Ranging/Bandwidth Request Area", &cattr_objid); 
			child3_objid = op_topo_child (cattr_objid, OPC_OBJTYPE_GENERIC, 0); 
			op_ima_obj_attr_get (child3_objid, "Number of Symbol Times", &phy_profile_ptr->contention_prng_bwr_symbols); 
			op_ima_obj_attr_get (child3_objid, "Number of Subchannels", &phy_profile_ptr->contention_prng_bwr_subch); 
			
			/* Compute contention in slots. One slot is one transmission opportunity.*/
		    /* The slot size may differ between contention areas used for different  */
			/* purposes (e.g. intial ranging, bandwidth requesting). However, the    */
			/* slot is a constant within contention areas dedicated to same purpose. */
			phy_profile_ptr->contention_irng_ho_slots = 
				((int) (phy_profile_ptr->contention_irng_ho_symbols/WIMAXC_OFDMA_CONTEND_SLOT_IRNG_X)) *
				((int) (phy_profile_ptr->contention_irng_ho_subch/WIMAXC_OFDMA_CONTEND_SLOT_IRNG_Y)); 
			
			phy_profile_ptr->contention_prng_bwr_slots = 
				((int) (phy_profile_ptr->contention_prng_bwr_symbols/WIMAXC_OFDMA_CONTEND_SLOT_PRNG_X)) *
				((int) (phy_profile_ptr->contention_prng_bwr_subch/WIMAXC_OFDMA_CONTEND_SLOT_PRNG_Y));
			}
		
		/* Parse the Fast Feedback Area Related          */
		/* information for OFDMA frame structure         */
		if (WimaxC_OFDMA == profile_type)
			{
			op_ima_obj_attr_get (child_objid, "Fast Feedback Area", &cattr_objid);
			child2_objid = op_topo_child (cattr_objid, OPC_OBJTYPE_GENERIC, 0);
			op_ima_obj_attr_get (child2_objid, "Number of Symbol Times", &phy_profile_ptr->fast_feedback_symbols); 
			op_ima_obj_attr_get (child2_objid, "Number of Subchannels", &phy_profile_ptr->fast_feedback_subch); 
			
			/* Compute the fast feedback area in slots   */
			phy_profile_ptr->fast_feedback_slots = 
				((int) (phy_profile_ptr->fast_feedback_symbols/WIMAXC_OFDMA_FAST_FEEDBACK_SLOT_X)) *
				((int) (phy_profile_ptr->fast_feedback_subch/WIMAXC_OFDMA_FAST_FEEDBACK_SLOT_Y)); 
			
			if (WIMAX_TRACE_CQI)
				{
				char msg [1024] = "";
				
				snprintf (msg, 1023, "Number of CQICH slots available is %d", 
					phy_profile_ptr->fast_feedback_slots);
				
				op_prg_odb_print_major (msg, OPC_NIL);
				}
			}
					 		
		/* Parse the OFDMA-specific frequency division   */
		/* attributes. This includes allocation quantums */
		/* for each zone. Right now, we only allow a     */
		/* single zone over the UL and a single zone over*/
		/* the DL, but the architecture can be easily    */
		/* extended to allow multiple zones. 			 */
		
		/* Not applicable to Single Carrier */
		phy_profile_ptr->dl_freq_division_ptr = OPC_NIL; 
		phy_profile_ptr->ul_freq_division_ptr = OPC_NIL; 
		
		if (WimaxC_OFDMA == profile_type)
			{
			Objid		ul_zones_cattr_objid; 
			Objid 		dl_zones_cattr_objid; 
			
			/* Get the UL and DL zone attributes */
			op_ima_obj_attr_get (ith_profile_objid, "Frequency Division", &cattr_objid); 
			child_objid = op_topo_child (cattr_objid, OPC_OBJTYPE_GENERIC, 0); 
			op_ima_obj_attr_get (child_objid, "UL Zones", &ul_zones_cattr_objid); 
			op_ima_obj_attr_get (child_objid, "DL Zones", &dl_zones_cattr_objid); 
			
			/* Allocate the data structure for holding the DL frequency	*/
			/* division information and parse the frequency division	*/
			/* attribute for DL. 	 									*/
			wimax_attribute_freq_division_parse (phy_profile_ptr->name, dl_zones_cattr_objid, &phy_profile_ptr->dl_freq_division_ptr); 
			
			/* Determine the allocation quantum based on usage mode.	*/
			if (phy_profile_ptr->dl_freq_division_ptr->zone_usage_mode == DLPUSC)
				phy_profile_ptr->dl_freq_division_ptr->quantum_symbols = WIMAXC_PUSC_DL_QUANTUM_SYMBOLS;
			
			else /* FUSC */
				phy_profile_ptr->dl_freq_division_ptr->quantum_symbols = WIMAXC_FUSC_DL_QUANTUM_SYMBOLS;
	
			/* If the parsing DL frequency division was not successful, */
			/* ignore this profile. User is warned inside the parsing   */
			/* function _freq_division_parse(). 						*/
			if (OPC_NIL == phy_profile_ptr->dl_freq_division_ptr)
				{
				/* Ignore this profile */
				op_prg_mem_free (phy_profile_ptr->name); 
				op_prg_mem_free (phy_profile_ptr); 
				continue; 
				}
			
			/* Allocate the data structure for holding the UL frequency	*/
			/* division information and parse the frequency division	*/
			/* attribute for UL. 	 									*/
			wimax_attribute_freq_division_parse (phy_profile_ptr->name, ul_zones_cattr_objid, &phy_profile_ptr->ul_freq_division_ptr); 
			
			/* For uplink zones, the allocation quantum is 3 symbols.	*/
			phy_profile_ptr->ul_freq_division_ptr->quantum_symbols = WIMAXC_PUSC_UL_QUANTUM_SYMBOLS;
			
			/* If the parsing UL frequency division was not successful, */
			/* ignore this profile. User is warned inside the parsing   */
			/* function _freq_division_parse(). 						*/
			if (OPC_NIL == phy_profile_ptr->ul_freq_division_ptr)
				{
				/* Ignore this profile */
				if (OPC_NIL != phy_profile_ptr->dl_freq_division_ptr)
					op_prg_mem_free (phy_profile_ptr->dl_freq_division_ptr); 
				
				op_prg_mem_free (phy_profile_ptr->name); 
				op_prg_mem_free (phy_profile_ptr); 
				continue; 
				}
			}

		/* Duplexing technique: TDD or FDD */
		op_ima_obj_attr_get_int32 (ith_profile_objid, "Duplexing Technique", (int*) &phy_profile_ptr->duplex_mode); 

		/* TC overhead factor is the overhead incurred   */
		/* in some PHY profiles in order to reconstitute */
		/* MAC PDUs from FEC blocks. TC ovherhead =      */
		/* fraction of overhead to entire FEC block. 	 */
		op_ima_obj_attr_get_dbl (ith_profile_objid, "TC Sublayer Overhead Factor", &phy_profile_ptr->tc_overhead_factor); 
		
		/* Parse the channel coordinates in the spectrum */
		op_ima_obj_attr_get (ith_profile_objid, "Frequency Band", &cattr_objid);
		child_objid = op_topo_child (cattr_objid, OPC_OBJTYPE_GENERIC, 0); 
		/* Channel's lowest frequency, in GHz */
		op_ima_obj_attr_get_dbl (child_objid, "Base Frequency", &phy_profile_ptr->base_frequency); 
		/* Channel's bandwidth, in MHz 		  */
		op_ima_obj_attr_get_dbl (child_objid, "Bandwidth", &phy_profile_ptr->bandwidth);  
		
		/* This concludes the parsing of attributes that */
		/* both SC and OFDM profiles have in common.     */

		/* Insert the profile data structure into the global */
		/* oms_data information repository. Individual nodes */
		/* will query the global repository by profile name  */
		/* in order to find their applicable PHY settings.   */
		oms_data_def_entry_insert ("Wimax PHY Profiles",  phy_profile_ptr->name, (void*) phy_profile_ptr); 
		}		

	
	FOUT; 
	}


static void
wimax_attribute_freq_division_parse (char* profile_name, Objid zones_cattr_objid, WimaxT_Frequency_Division** freq_info_pptr)
	{
	Objid 							child_objid; 
	WimaxT_Frequency_Division*		freq_division_ptr = OPC_NIL; 
	int								num_subchannels	  = 0; 
	
	/* Parse the frequency division information, i.e. the information */
	/* related to zones covering either the UL or the DL (depending   */
	/* on which one the function is called). 						  */
	FIN (wimax_attribute_freq_division_parse (zones_cattr_objid, freq_info_ptr)); 

	/* According to the standard, there may be several zones covering */
	/* the UL or the DL. In the current implementation, we assume a   */
	/* single zone covers the UL and the DL. With this assumption in  */
	/* mind, we only parse one row under the UL/DL zones. 			  */
	child_objid = op_topo_child (zones_cattr_objid, OPC_OBJTYPE_GENERIC, 0); 
	
	/* Before anything else, check if the validity of 		*/
	/* Number of Subchannels setting is such that we can  	*/
	/* continue. The Number of Subchannels must be non-   	*/
	/* zero. 											  	*/
	op_ima_obj_attr_get_int32 (child_objid, "Number of Subchannels", &num_subchannels);
	
	if (num_subchannels == 0)
		{
		/* Warn user that this PHY profile is ignored. */
		wimax_zero_phy_params_not_allowed_log_write ("OFDMA", profile_name, "Number of Subchannels"); 
		
		/* Return invalid frequency information */
		*freq_info_pptr = OPC_NIL; 
		FOUT; 
		}
		
	/* Allocate the frequency division data structure */
	freq_division_ptr = (WimaxT_Frequency_Division*) op_prg_mem_alloc (sizeof (WimaxT_Frequency_Division)); 
	
	/* Parse values and set them in newly allocated structure */
	freq_division_ptr->num_subchannels = num_subchannels; 
	op_ima_obj_attr_get_int32 (child_objid, "Zone Extent", &freq_division_ptr->zone_extent); 
	op_ima_obj_attr_get_int32 (child_objid, "Number of Null Subcarriers Left", &freq_division_ptr->num_nulls_left); 
	op_ima_obj_attr_get_int32 (child_objid, "Number of Null Subcarriers Right", &freq_division_ptr->num_nulls_right); 
	op_ima_obj_attr_get_int32 (child_objid, "Number of Data Subcarriers", &freq_division_ptr->num_data_subcarriers); 
	op_ima_obj_attr_get_int32 (child_objid, "Usage Mode", &freq_division_ptr->zone_usage_mode); 	
	
	/* A configuration check is needed: the number of data subcarriers 	*/
	/* has to be an integer multiple of the number of subcarriers per  	*/
	/* subchannel. If not, an adjustment is made and the user is warned.*/
	if ((freq_division_ptr->num_data_subcarriers % num_subchannels) != 0)
		{
		wimax_no_integer_subcarriers_per_subchannel_log_write ("OFDMA", profile_name, 
			num_subchannels, freq_division_ptr->num_data_subcarriers); 
		
		freq_division_ptr->num_data_subcarriers = ((int)(freq_division_ptr->num_data_subcarriers/num_subchannels))*num_subchannels; 
		}
	
	/* Compute a derived quantity: number of subcarriers per subchannel */
	freq_division_ptr->num_subcarriers_per_subch = freq_division_ptr->num_data_subcarriers/freq_division_ptr->num_subchannels;
	
	/* Return the newly allocated structure */
	*freq_info_pptr = freq_division_ptr; 
	
	FOUT; 
	}


static void
wimax_attribute_contention_delay_params_parse (void)
	{
	Objid						comp_attr_objid; 
	Objid						child_attr_objid; 
	WimaxT_Contention_Params*	contention_params_ptr = OPC_NIL;
	char						distrib_name_str [128];
	
	/* Parse global attributes that define contention delay */
	FIN (wimax_attribute_contention_delay_params_parse ()); 
	
	/* Allocate the state to hold global parameters */
	contention_params_ptr = (WimaxT_Contention_Params*) op_prg_mem_alloc (sizeof (WimaxT_Contention_Params)); 
	
	/* Get a handle to the compound attribute */
	/* where the contention parameters are    */
	/* defined. 							  */
	op_ima_obj_attr_get (my_id, "Contention Parameters", &comp_attr_objid);
	
	/* This compound attribute has only one child */
	child_attr_objid = op_topo_child (comp_attr_objid, OPC_OBJTYPE_GENERIC, 0); 

	/* Read the probablity distribution specifications (in string form).	*/
	op_ima_obj_attr_get_str (child_attr_objid, "Number of Retries", 128, distrib_name_str); 

	/* Load a distribution handler base on the string obtained.				*/
	contention_params_ptr->delay_dist_hdl = oms_dist_load_from_string (distrib_name_str); 
	
	/* Insert it in network-wide data repository, */
	/* managed via oms_data functions. 			  */
	oms_data_def_entry_insert ("Wimax Contention Parameters", "Global" , (void*) contention_params_ptr); 

#ifndef OPD_NO_DEBUG	
	if (WIMAX_TRACE_CONTENTION)
		{
		op_prg_odb_print_major ("Contention Parameters found and parsed.", OPC_NIL); 
		}
#endif	
	
	FOUT; 
	}

static void
wimax_attribute_efficiency_mode_parse(void)
	{
	/* Parse the global attribute that toggles on      */
	/* or off the efficiency mode of the Wimax models. */
	/* Efficiency mode determines whether a leaner     */
	/* version of the Wimax models is to be used for   */
	/* the sake of scalability (however, the leaner    */
	/* version will lack some accuracy when compared   */
	/* to the full version). 						   */
	FIN (wimax_attribute_efficiency_mode_parse()); 

	/* We are reading this toggle in a global variable. */
	op_ima_obj_attr_get_int32 (my_id, "Efficiency Mode", &global_efficiency_level); 
	
	FOUT; 
	}

static void
wimax_attribute_burst_profiles_parse (WimaxT_Region region)
	{
	Objid                       bp_cattr_objid;   
	Objid                       child_objid;
	WimaxT_Burst_Profile_Set *	profile_set_ptr = OPC_NIL; 
	Objid					    profile_sets_cattr_objid; 
	int							num_profile_sets; 
	int							ith_profile_set;
	Objid						ith_profile_set_objid; 
	WimaxT_Burst_Profile_Info *	burst_profile_info_ptr = OPC_NIL; 
	WimaxT_Burst_Profile_Info *	robust_burst_profile_info_ptr = OPC_NIL; 
	Objid					    profiles_cattr_objid; 
	int							num_profiles; 
	int							ith_profile;
	Objid						ith_profile_objid; 
	char						string_buffer [256]; 
	List *                  	burst_profile_info_lptr = OPC_NIL;
	double      	            man_exit_threshold = 0;
	double          	        min_entry_threshold = 0;
	int                 	    moducoding = 0;
	char                    	category_name [256] = "";
	
	FIN (wimax_attribute_burst_profiles_parse);
	
	/* Get the burst profiles top level attribute */
	op_ima_obj_attr_get (my_id, "AMC Profile Sets Definitions", &bp_cattr_objid);
	child_objid = op_topo_child (bp_cattr_objid , OPC_OBJTYPE_GENERIC, 0);
	
	/* Get the compound attribute describing the burst profiles */
	/* This is either the downlink burst profiles or the uplink */
	/* burst profiles                                           */
	if (region == WimaxC_Region_UL)
		{
		op_ima_obj_attr_get (child_objid, "UL Profile Sets", &profile_sets_cattr_objid);
		strncpy (category_name, "Wimax UL AMC Profile Set", 255);
		}
	else
		{
		op_ima_obj_attr_get (child_objid, "DL Profile Sets", &profile_sets_cattr_objid);
		strncpy (category_name, "Wimax DL AMC Profile Set", 255);
		}
	
	/* Determine the number of profile sets */
	num_profile_sets = op_topo_child_count (profile_sets_cattr_objid, OPC_OBJTYPE_GENERIC); 
	
	/* Go over the set of profile sets, parse each of them and  */
	/* register them in the network-wide attribute database     */
	for (ith_profile_set = 0; ith_profile_set < num_profile_sets; ith_profile_set++)
		{
		/* Initialize the variable that will hold the robust    */
		/* profile that has been configured so that its man exit*/
		/* threshold can be set to negative infinity			*/
		robust_burst_profile_info_ptr = OPC_NIL;
		
		/* Obtain the ith profile set */
		ith_profile_set_objid = op_topo_child (profile_sets_cattr_objid, OPC_OBJTYPE_GENERIC, ith_profile_set); 
		
		/* Allocate the memory to store information about this profile set*/
		/* This memory will not be de-allocated during the simulation,    */
		/* and will persist in a global repository of information.        */
		profile_set_ptr = (WimaxT_Burst_Profile_Set*) op_prg_mem_alloc (sizeof (WimaxT_Burst_Profile_Set));
		
		/* Parse the profile set name. This name will be used to   */
		/* obtain the reference to the profile set parameters from */
		/* the oms_data global information repository.             */
		op_ima_obj_attr_get_str (ith_profile_set_objid, "Name", 255, string_buffer); 
		profile_set_ptr->profile_set_name = prg_string_copy (string_buffer);
		
		/* Allocate memory for the list that will contain the  */
		/* list of burst profiles                              */
		profile_set_ptr->burst_profile_info_lptr = op_prg_list_create ();
		burst_profile_info_lptr = profile_set_ptr->burst_profile_info_lptr;
		
		/* Get the compound attribute describing the profiles */
		op_ima_obj_attr_get (ith_profile_set_objid, "Profile Set Information", &profiles_cattr_objid);
		
		/* Determine the number of profiles that are members  */
		/* of this particular profile set                     */
		num_profiles = op_topo_child_count (profiles_cattr_objid, OPC_OBJTYPE_GENERIC);
		
		/* Go over each profile and populate the list         */
		/* burst_profile_info_lptr accordingly                */
		for (ith_profile = 0; ith_profile < num_profiles; ith_profile++)
			{
			/* Obtain the ith profile */
			ith_profile_objid = op_topo_child (profiles_cattr_objid, OPC_OBJTYPE_GENERIC, ith_profile); 
			
			/* determine mandatory exit threshold             */
			op_ima_obj_attr_get_dbl (ith_profile_objid, "Mandatory Exit Threshold", &man_exit_threshold);
			
			/* determine minimum entry threshold              */
			op_ima_obj_attr_get_dbl (ith_profile_objid, "Minimum Entry Threshold", &min_entry_threshold);
			
			/* Allocate memory to store the information about */
			/* the burst profile                              */
			burst_profile_info_ptr = (WimaxT_Burst_Profile_Info*) op_prg_mem_alloc (sizeof (WimaxT_Burst_Profile_Info));
			
			/* Set threshold infomration on the profiles      */
			burst_profile_info_ptr->man_exit_threshold = man_exit_threshold;
			burst_profile_info_ptr->min_entry_threshold = min_entry_threshold;
			
			/* Determine modulation and coding                */
			op_ima_obj_attr_get_int32 (ith_profile_objid, "Modulation and Coding", &moducoding);
			
			/* Set modualtion and coding in the burst profile */
			/* structure                             		  */
			burst_profile_info_ptr->mod_info_ptr = wimax_phy_modulation_info_get (moducoding);
			burst_profile_info_ptr->coding_info_ptr = wimax_phy_coding_info_get (moducoding);
			
			/* Insert the element into the list of burst      */
			/* containing the burst profiles                  */
			op_prg_list_insert_sorted (burst_profile_info_lptr, burst_profile_info_ptr, wimax_support_burst_profile_order);
			
			/* Keep track of the most robust burst profile */
			/* this will be useful since we want to set the*/
			/* Mandatory Exit Threshold of this profile to */
			/* negative infinity                           */
			if (robust_burst_profile_info_ptr == OPC_NIL)
				{
				robust_burst_profile_info_ptr = burst_profile_info_ptr;
				}
			else if (robust_burst_profile_info_ptr->man_exit_threshold > burst_profile_info_ptr->man_exit_threshold)
				{
				robust_burst_profile_info_ptr = burst_profile_info_ptr;
				}
			}
		
		/* Validate the input for this set of burst profiles */
		/* to make sure we have expected inputs				 */
		if (wimax_attribute_profile_set_is_valid (profile_set_ptr, region) == OPC_FALSE)
			{
			wimax_invalid_amc_profile_set (profile_set_ptr->profile_set_name, region);
			
			op_sim_end ("AMC Burst profiles are not in accordance with the acceptable inputs", 
				"Please check simulation log for further details.", OPC_NIL, OPC_NIL);
			}
		
		/* Set the mandatory exit threshold of the most     */
		/* robust burst profile to negative infinity        */
		if (robust_burst_profile_info_ptr)
			{
			robust_burst_profile_info_ptr->man_exit_threshold = VOSC_NA_DBL_NEG_INFINITY;
			}
		
		/* Insert the profile data structure into the global */
		/* oms_data information repository. Individual nodes */
		/* will query the repository by profile set name     */
		oms_data_def_entry_insert (category_name, profile_set_ptr->profile_set_name, (void*) profile_set_ptr); 
		}
	FOUT;
	}

static Boolean       
wimax_attribute_profile_set_is_valid (WimaxT_Burst_Profile_Set * profile_set_ptr, WimaxT_Region region)
	{
	int num_profiles = 0;
	int profile_index = 0;
	List * burst_profile_info_lptr = OPC_NIL;
	WimaxT_Burst_Profile_Info *	burst_profile_info_ptr = OPC_NIL; 
	WimaxT_Burst_Profile_Info *	prev_burst_profile_info_ptr = OPC_NIL;
	
	/* This function validates the input for the particular  */
	/* burst profile. The rules that make the burst profile  */
	/* set valid are as follows:							 */
	/* Moving from the profile that has the least Man exit   */
	/* threshold to the highest man exit threshold, the      */
	/* following should always be true. Profile a has the    */
	/* lower man exit threshold and profile b has the higher */
	/* man exit threshold amongst the two profiles		     */
	/* 1. Man Exit (a) <= Man Exit (b)						 */
	/* 2. Min Entry (a) < Min Entry (b)						 */
	/* 3. Man Exit (b) >= Min Entry (a)						 */
	/* 4. bits per sym * coding (a)<=bits per sym *coding (b)*/
	/* 5. Man Exit (a) < Min Entry (a)                       */
	FIN (wimax_attribute_profile_set_is_valid);
	
	/* Get the list of profiles              				 */
	burst_profile_info_lptr = profile_set_ptr->burst_profile_info_lptr;
	
	/* Make sure that list exists */
	if (burst_profile_info_lptr == OPC_NIL)
		FRET (OPC_FALSE);
	
	/* Get the profile count								 */
	num_profiles = op_prg_list_size (burst_profile_info_lptr);
	
	if (num_profiles == 0)
		{
		wimax_amc_profile_set_has_no_profiles (profile_set_ptr->profile_set_name, region);
		}
	
	/* Loop over the profiles 								 */
	for (profile_index = 0; profile_index < num_profiles; profile_index++)
		{
		burst_profile_info_ptr = (WimaxT_Burst_Profile_Info *) op_prg_list_access (burst_profile_info_lptr, profile_index);
		
		/* check 5 */
		if (burst_profile_info_ptr->man_exit_threshold >= burst_profile_info_ptr->min_entry_threshold)
			FRET (OPC_FALSE);
		
		/* Get the previous burst profile ptr				 */
		if (profile_index > 0)
			{
			prev_burst_profile_info_ptr = (WimaxT_Burst_Profile_Info *) op_prg_list_access (burst_profile_info_lptr, profile_index - 1);
			}
		
		if (prev_burst_profile_info_ptr)
			{
			if ((prev_burst_profile_info_ptr->man_exit_threshold == burst_profile_info_ptr->man_exit_threshold)
				&& (prev_burst_profile_info_ptr->min_entry_threshold > burst_profile_info_ptr->min_entry_threshold))
				{
				op_prg_list_remove (burst_profile_info_lptr, profile_index);
				op_prg_list_insert (burst_profile_info_lptr, burst_profile_info_ptr, profile_index - 1);
				profile_index = profile_index - 1;
				continue;
				}
			else if ((prev_burst_profile_info_ptr->man_exit_threshold == burst_profile_info_ptr->man_exit_threshold)
				&& (prev_burst_profile_info_ptr->min_entry_threshold == burst_profile_info_ptr->min_entry_threshold))
				{
				FRET (OPC_FALSE);
				}
			else
				{
				/* Check 2 */
				if (prev_burst_profile_info_ptr->min_entry_threshold > burst_profile_info_ptr->min_entry_threshold)
					FRET (OPC_FALSE);
				
				/* Check 3 */
				if (prev_burst_profile_info_ptr->min_entry_threshold > burst_profile_info_ptr->man_exit_threshold)
					FRET (OPC_FALSE);
				
				/* Check 4 */
				if ((prev_burst_profile_info_ptr->mod_info_ptr->bits_per_symbol * prev_burst_profile_info_ptr->coding_info_ptr->coding_rate) >
					(burst_profile_info_ptr->mod_info_ptr->bits_per_symbol * burst_profile_info_ptr->coding_info_ptr->coding_rate))
					FRET (OPC_FALSE);
				}
			}
		}
	FRET (OPC_TRUE);
	}

/* End of Function Block */

/* Undefine optional tracing in FIN/FOUT/FRET */
/* The FSM has its own tracing code and the other */
/* functions should not have any tracing.		  */
#undef FIN_TRACING
#define FIN_TRACING

#undef FOUTRET_TRACING
#define FOUTRET_TRACING

#if defined (__cplusplus)
extern "C" {
#endif
	void wimax_attribute_definer (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_wimax_attribute_definer_init (int * init_block_ptr);
	void _op_wimax_attribute_definer_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_wimax_attribute_definer_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_wimax_attribute_definer_alloc (VosT_Obtype, int);
	void _op_wimax_attribute_definer_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
wimax_attribute_definer (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (wimax_attribute_definer ());

		{


		FSM_ENTER_NO_VARS ("wimax_attribute_definer")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (parse) enter executives **/
			FSM_STATE_ENTER_UNFORCED_NOLABEL (0, "parse", "wimax_attribute_definer [parse enter execs]")
				FSM_PROFILE_SECTION_IN ("wimax_attribute_definer [parse enter execs]", state0_enter_exec)
				{
				my_id = op_id_self ();
				
				my_node_id = op_topo_parent (my_id); 
				
				/* Initialize WiMAX related notification logging.	*/
				wimax_notification_log_init ();
				
				/* Parse all the service class definitions.			*/
				wimax_attribute_service_class_parse (); 
				
				/* Parse all the PHY profiles.						*/
				wimax_attribute_phy_profiles_parse (); 
				
				/* Parse the contention delay parameters.			*/
				wimax_attribute_contention_delay_params_parse ();
				
				/* Parse the efficiency mode. The efficiency		*/
				/* mode is used to retrieve a scalable but less		*/
				/* accurate version of the Wimax model. 			*/
				wimax_attribute_efficiency_mode_parse(); 
				
				/* Parse information about the burst profiles that  */
				/* will be used for adaptive modulation and coding  */
				wimax_attribute_burst_profiles_parse (WimaxC_Region_UL);
				wimax_attribute_burst_profiles_parse (WimaxC_Region_DL);
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (1,"wimax_attribute_definer")


			/** state (parse) exit executives **/
			FSM_STATE_EXIT_UNFORCED (0, "parse", "wimax_attribute_definer [parse exit execs]")


			/** state (parse) transition processing **/
			FSM_TRANSIT_MISSING ("parse")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"wimax_attribute_definer")
		}
	}




void
_op_wimax_attribute_definer_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_wimax_attribute_definer_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_wimax_attribute_definer_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_wimax_attribute_definer_svar function. */
#undef my_id
#undef my_node_id

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_wimax_attribute_definer_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_wimax_attribute_definer_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (wimax_attribute_definer)",
		sizeof (wimax_attribute_definer_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_wimax_attribute_definer_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	wimax_attribute_definer_state * ptr;
	FIN_MT (_op_wimax_attribute_definer_alloc (obtype))

	ptr = (wimax_attribute_definer_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "wimax_attribute_definer [parse enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_wimax_attribute_definer_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	wimax_attribute_definer_state		*prs_ptr;

	FIN_MT (_op_wimax_attribute_definer_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (wimax_attribute_definer_state *)gen_ptr;

	if (strcmp ("my_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_id);
		FOUT
		}
	if (strcmp ("my_node_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_node_id);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

