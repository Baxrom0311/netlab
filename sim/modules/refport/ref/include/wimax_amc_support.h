/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/wimax_amc_support.h (3246 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of wimax_attribute_definer, taken in by the bulk import (sim/tools/opnet/bulk_import.py).
 */
/** wimax_amc_support.h					**/
/** Wimax model support package	for		**/
/** Adaptive modulation and coding      **/

/****************************************/
/*	    Copyright (c) 1987-2008			*/
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

#ifndef _WIMAX_AMC_SUPPORT_H_INCL_
#define	_WIMAX_AMC_SUPPORT_H_INCL_

#include <wimax_support.h>

#if defined (__cplusplus)
extern "C" {
#endif

/* define the index of the starting position */
/* within the burst profile list             */
/* currently we will choose the most         */
/* conservative profile which will be        */
/* indicated by index 0 since the profiles   */
/* are all ordered                           */
#define WIMAXC_AMC_STARTING_PROFILE_INDEX    0

WimaxT_Ms_AMC_State * wimax_amc_state_create (int ss_mac_objid, WimaxT_Measurement_Threshold_Direction threshold_direction);

void wimax_amc_measurement_module_registration (List * burst_profile_info_lptr, WimaxT_Data_Plane_Config* data_plane_config_ptr, Objid mod_objid, int ss_mac_objid, int measurement_type);

void wimax_amc_measurement_threshold_get (List * burst_profile_info_lptr, int curr_profile_index, double * man_exit_threshold_ptr, double * min_entry_threshold_ptr);

void wimax_amc_modulation_coding_adapt (WimaxT_Burst_Profile_Set * ul_profile_set_ptr, WimaxT_Measurement_Threshold_Direction threshold_direction, 
		double curr_measurement, double * new_man_exit_threshold_ptr, 
	    double * new_min_entry_threshold_ptr, WimaxT_Region region, WimaxT_Associated_SS_Info * ss_info_ptr);

void wimax_amc_initialize_ss_mod_coding (WimaxT_Associated_SS_Info * ss_info_ptr, 
	WimaxT_Burst_Profile_Set * profile_set_ptr, WimaxT_Region region);

int wimax_amc_quantize_cinr_measurement (double actual_cinr);

void wimax_amc_measurement_by_type_notification_set (int measurement_type, int ss_mac_objid, WimaxT_Data_Plane_Config* data_plane_config_ptr, Boolean is_enabled);

WimaxT_Associated_SS_CQI_Info * wimax_amc_cqi_group_element_get (List * cqi_ss_group_lptr, int cqich_period, int num_slots, int * cqi_frame_offset_ptr, int frame_number);

int wimax_amc_by_cqi_frame_offset_ss_order (const void * a_ptr, const void * b_ptr);

void
wimax_amc_cqi_slot_allocation_for_ss_remove (List * cqi_ss_group_lptr, int ss_mac_objid);

WimaxT_Service_Flow *
wimax_amc_cqich_flow_setup (WimaxT_Data_Plane_Config* data_plane_config_ptr, const WimaxT_Phy_Profile* phy_profile_ptr);

void
wimax_amc_cqi_flow_update (WimaxT_Service_Flow * cqi_svc_flow_ptr, WimaxT_Data_Plane_Config* data_plane_ptr);

void
wimax_amc_request_element_size_symbols_adjust (WimaxT_Request_Element* elem_ptr);

void
wimax_amc_state_destroy (WimaxT_Ms_AMC_State * amc_state_ptr);

Boolean
wimax_amc_profile_mod_coding_get (List * burst_profile_info_lptr, int curr_profile_index, int * bits_per_symbol_ptr, double * coding_rate_ptr);

void
wimax_amc_adaptive_service_flow_mod_coding_initialize (WimaxT_Service_Flow * svc_flow_ptr, WimaxT_Associated_SS_Info * ss_info_ptr);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif
