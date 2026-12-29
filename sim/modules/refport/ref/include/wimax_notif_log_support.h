/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/wimax_notif_log_support.h (3731 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of wimax_attribute_definer, taken in by the bulk import (sim/tools/opnet/bulk_import.py).
 */
/** wimax_notif_log_support.h			**/
/** Wimax model support package	for		**/
/** simulation notification logging.	**/

/****************************************/
/*	    Copyright (c) 1987-2008			*/
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

#ifndef _WIMAX_NOTIF_LOG_SUPPORT_H_INCL_
#define	_WIMAX_NOTIF_LOG_SUPPORT_H_INCL_

#if defined (__cplusplus)
extern "C" {
#endif

/** Macro definitions 	**/
#define 	WIMAX_MAX_LOGS_PER_HANDLE		100

/** Data types		  	**/


/** Function declarations **/
void 	wimax_notification_log_init (void); 
void	wimax_zero_phy_params_not_allowed_log_write (const char* profile_type, char* profile_name, const char* attribute_name);
void	wimax_no_integer_subcarriers_per_subchannel_log_write (const char* profile_type, char* profile_name, int num_subchannels, int num_subcarriers); 
void	wimax_ss_bs_phy_profiles_different_log_write (char* bs_name, char* ss_profile_name, char* bs_profile_name);
void	wimax_no_compatible_bs_found_for_ss_log_write (char* ss_profile_name); 
void	wimax_phy_profile_symbol_in_frame_inconsistency_log_write (char* profile_name, double symbol_time, double frame_time);
void	wimax_undefined_service_class_name_log_write (char* service_class_name, const char* referenced_in_object);
void	wimax_unsolicited_poll_interval_extreme_log_write (char* service_class_name, const char* sched_type_str, 
			const char* how_extreme_str, int default_poll_to_pk_ratio, double default_poll_interval);
void	wimax_arp_efficiency_disabled_log_write (void); 
void	wimax_unsupported_modulation_coding_combination_name_log_write (char* node_name, const char* modulation_name, const char* coding_name, const char* direction);
void	wimax_too_large_ul_subframe_log_write (WimaxT_Phy_Profile* phy_profile_ptr, int ul_subframe_size);
void 	wimax_unsupported_phy_type_log_write (char* node_name);
void	wimax_mob_nbr_adv_no_neighbors_available_log_write (char* node_name, WimaxT_Bs_Nbr_Adv_Config* nbr_adv_config_ptr);
void	wimax_mob_scn_interval_table_modified_log_write (WimaxT_Configured_Scan_Interval_Parameters scn_inteval_params);
void	wimax_rng_max_power_exceeded_log_write (double power_mwatts, char* ss_node_name_ptr, char* bs_node_name_ptr); 
void	wimax_rng_inversion_power_limits_log_write (char* node_name, double min_power, double max_power); 
void	wimax_cdma_codes_limit_exceeded (char* node_name, int num_codes_used, int max_codes_allowed); 
void 	wimax_harq_invalid_with_global_sim_efficiency (WimaxT_Service_Flow*  service_flow_ptr, Objid module_objid);
void 	wimax_harq_invalid_with_ugs (WimaxT_Service_Flow*  service_flow_ptr, Objid module_objid);
void 	wimax_adaptive_flow_configured_with_no_ranging (char * node_name, char * svc_flow_name, WimaxT_Service_Flow_Direction direction);
void 	wimax_bs_unable_to_assign_cqich_slot_to_ss (char * bs_node_name, char * ss_node_name);
void 	wimax_amc_profile_set_has_no_profiles (char * profile_set_name, WimaxT_Region region);
void	wimax_invalid_amc_profile_set (char * profile_set_name, WimaxT_Region region);
void    wimax_undefined_amc_profile_referred (char * bs_name_str, char * profile_set_name, WimaxT_Region region);
void 	wimax_min_max_traffic_rate_inconsistent_log_write (char * svc_class_name);
void	wimax_bs_unable_to_accomodate_incoming_ss (char* bs_name_str, char* ss_name_ptr);
void 	wimax_invalid_hysteresis_setting_log_write(char* node_name_str, double ho_hysteresis ,double ho_multitarget_hysteresis);
	
#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif	/* _WIMAX_NOTIF_LOG_SUPPORT_H_INCL_ */
