/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/wimax/wimax_amc_support.ex.c (24187 bytes, 674 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 * Taken in by the bulk import (sim/tools/opnet/bulk_import.py) for wimax_attribute_definer.
 */
/** Wimax AMC Model Suite support package  **/

 
/****************************************/
/*      Copyright (c) 1987-2008         */
/*      by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

#include <opnet.h> 
#include "oms_pr.h"
#include "wimax_support.h"
#include "wimax_notif_log_support.h"
#include "oms_buffer.h"
#include "wimax_amc_support.h"

#ifndef _WIMAX_PHY_SUPPORT_H_INCL_
#include "wimax_phy_support.h"
#endif

extern Pmohandle 		burst_alloc_info_field_pmh;

/* Modulation and coding globals */
extern WimaxT_Modulation_Info global_mod_info_ptr [];
extern WimaxT_Coding_Info global_coding_info_ptr [];

WimaxT_Ms_AMC_State *
wimax_amc_state_create (int ss_mac_objid, WimaxT_Measurement_Threshold_Direction threshold_direction)
	{
	WimaxT_Ms_AMC_State * ms_amc_state_ptr = OPC_NIL;
	FIN (wimax_amc_state_create);
	
	ms_amc_state_ptr = (WimaxT_Ms_AMC_State *) op_prg_cmo_alloc (wimax_catmem_handle, sizeof (WimaxT_Ms_AMC_State));

	ms_amc_state_ptr->ss_mac_objid = ss_mac_objid;
	ms_amc_state_ptr->threshold_direction = threshold_direction;
	
	FRET (ms_amc_state_ptr);
	}

void
wimax_amc_state_destroy (WimaxT_Ms_AMC_State * amc_state_ptr)
	{
	FIN (wimax_amc_state_destroy);
	
	if (amc_state_ptr)
		op_prg_mem_free (amc_state_ptr);
	
	FOUT;
	}

void
wimax_amc_measurement_module_registration (List * burst_profile_info_lptr, WimaxT_Data_Plane_Config* data_plane_config_ptr, Objid mod_objid, int ss_mac_objid, int measurement_type)
	{
	WrlsT_Rx_State_Info*		rx_state_info_ptr = OPC_NIL;
	WimaxT_Ms_AMC_State * down_amc_state_ptr = OPC_NIL;
	WimaxT_Ms_AMC_State * up_amc_state_ptr = OPC_NIL;
	double man_exit_threshold = 0;
	double min_entry_threshold = 0;

	FIN (wimax_amc_measurement_module_registration ());
	
	/* If there are no profiles in the list, just exit out  */
	if (op_prg_list_size (burst_profile_info_lptr) == 0)
		FOUT;
	
	/* Create the AMC states so that notification state can */
	/* be set up correctly                                  */
	down_amc_state_ptr = wimax_amc_state_create (ss_mac_objid, WimaxC_Measurement_Threshold_Direction_Down);
	up_amc_state_ptr = wimax_amc_state_create (ss_mac_objid, WimaxC_Measurement_Threshold_Direction_Up);
	
	/* Access the receiver module.							*/
	rx_state_info_ptr = wimax_sup_rx_state_from_data_plane_get (data_plane_config_ptr);
	
	/* Get the initial threshold */
	wimax_amc_measurement_threshold_get (burst_profile_info_lptr, WIMAXC_AMC_STARTING_PROFILE_INDEX, &man_exit_threshold, &min_entry_threshold);
	
	/* Register AMC with measurement module. Since we would */
	/* require notifications when the mandatory exit        */
	/* threshold is crossed going down and when the minimum */
	/* threshold is crossed going up, we need to create two */
	/* separate notifications                               */
	
	/* Registeration for direction down (Man exit threshold)*/
	wimax_support_measurement_register (
		rx_state_info_ptr, 
		down_amc_state_ptr, 
		man_exit_threshold,
		&(mod_objid),
		(int) ss_mac_objid, /* Hash key: MS MAC objid */ 
		rx_state_info_ptr->measurement_module_ptr->alpha, (WimaxT_Measurement_Type) measurement_type,
		WimaxC_Measurement_Module_Type_AMC, WimaxC_Measurement_Threshold_Direction_Down);
		
	/* Registeration for direction up (Min entry threshold)*/
	wimax_support_measurement_register (
		rx_state_info_ptr, 
		up_amc_state_ptr, 
		min_entry_threshold,
		&(mod_objid),
		(int) ss_mac_objid, /* Hash key: MS MAC objid */ 
		rx_state_info_ptr->measurement_module_ptr->alpha, (WimaxT_Measurement_Type) measurement_type,
			WimaxC_Measurement_Module_Type_AMC, WimaxC_Measurement_Threshold_Direction_Up);

	/* Make sure that the measurements are enabled.	  */
	wimax_amc_measurement_by_type_notification_set ((WimaxT_Measurement_Type) measurement_type, 
		ss_mac_objid, data_plane_config_ptr, OPC_TRUE);
	
	FOUT;
	}

void
wimax_amc_measurement_by_type_notification_set (int measurement_type, int ss_mac_objid,  WimaxT_Data_Plane_Config* data_plane_config_ptr, Boolean is_enabled)
	{
	WrlsT_Rx_State_Info*		rx_state_info_ptr = OPC_NIL;
	/* Enabled / Disable the AMC module notifications */
	FIN (wimax_amc_measurement_notification_set);

	/* Access the receiver module.							*/
	rx_state_info_ptr = wimax_sup_rx_state_from_data_plane_get (data_plane_config_ptr);
	
	wimax_support_measurement_by_type_notification_set ((WimaxT_Measurement_Type) measurement_type, 
		ss_mac_objid, rx_state_info_ptr, is_enabled, 
		WimaxC_Measurement_Module_Type_AMC, WimaxC_Measurement_Threshold_Direction_Down);
	
	wimax_support_measurement_by_type_notification_set ((WimaxT_Measurement_Type) measurement_type, 
		ss_mac_objid, rx_state_info_ptr, is_enabled, 
		WimaxC_Measurement_Module_Type_AMC, WimaxC_Measurement_Threshold_Direction_Up);
	
	FOUT;
	}

void
wimax_amc_measurement_threshold_get (List * burst_profile_info_lptr, int curr_profile_index, double * man_exit_threshold_ptr, double * min_entry_threshold_ptr)
	{
	WimaxT_Burst_Profile_Info * burst_profile_info_ptr = OPC_NIL;
	
	/* Set the man_exit_threshold and the min_entry thresholds based on the */
	/* current profiles. The man_exit_threshold is the man exit threshold of*/
	/* the current profile and the min entry threshold is the min entry     */
	/* threshold of the next profiles that is more efficicent in terms of   */
	/* bits          														*/
	FIN (wimax_amc_measurement_threshold_get);
	
	/* Set man exit threshold                                               */
	burst_profile_info_ptr = (WimaxT_Burst_Profile_Info *) op_prg_list_access (burst_profile_info_lptr, curr_profile_index);
	*man_exit_threshold_ptr = burst_profile_info_ptr->man_exit_threshold;
	
	/* Set min entry threshold. In case this is the least conservative      */
	/* profile, set the threshold to Positive Infinity                      */
	if (op_prg_list_size (burst_profile_info_lptr) == (curr_profile_index + 1))
		{
		*min_entry_threshold_ptr = VOSC_NA_DBL_INFINITY;
		}
	else
		{
		burst_profile_info_ptr = (WimaxT_Burst_Profile_Info *) op_prg_list_access (burst_profile_info_lptr, curr_profile_index + 1);
		*min_entry_threshold_ptr = burst_profile_info_ptr->min_entry_threshold;
		}
	
	FOUT;
	}

void 
wimax_amc_modulation_coding_adapt (WimaxT_Burst_Profile_Set * profile_set_ptr, 
	WimaxT_Measurement_Threshold_Direction threshold_direction, 
	double curr_measurement, double * new_man_exit_threshold_ptr, 
    double * new_min_entry_threshold_ptr, WimaxT_Region region, 
	WimaxT_Associated_SS_Info * ss_info_ptr)
	{
	WimaxT_Burst_Profile_Info *   burst_profile_info_ptr = OPC_NIL;
	WimaxT_Burst_Profile_Info *   next_burst_profile_info_ptr = OPC_NIL;
	WimaxT_Burst_Profile_Info *   curr_burst_profile_info_ptr = OPC_NIL;
	List *                        burst_profile_info_lptr = OPC_NIL;
	int                           num_profiles = 0;
	int                   		  profile_index = 0;
	
	FIN (wimax_amc_modulation_coding_adapt);
	
	/* check if the modulation and coding parameters are set  */
	/* on the SS. If not, then just exit out                  */
	if (((region == WimaxC_Region_UL) && ((ss_info_ptr->ul_mod_info_ptr == OPC_NIL) || (ss_info_ptr->ul_coding_info_ptr == OPC_NIL)))
		|| ((region == WimaxC_Region_DL) && ((ss_info_ptr->dl_mod_info_ptr == OPC_NIL) || (ss_info_ptr->dl_coding_info_ptr == OPC_NIL))))
		{
		FOUT;
		}
	
	/* Get the list of burst profiles                         */
	burst_profile_info_lptr = profile_set_ptr->burst_profile_info_lptr;
	
	/* Determine number of burst profiles in the given list   */
	num_profiles = op_prg_list_size (burst_profile_info_lptr);
	
	/* Go over the list of burst profiles to determine the    */
	/* appropriate profile 									  */
	for (profile_index = 0; profile_index < num_profiles; profile_index++)
		{
		/* Get the actual burst profile                       */
		burst_profile_info_ptr = (WimaxT_Burst_Profile_Info *) op_prg_list_access (burst_profile_info_lptr, profile_index);
		
		/* Determine if this is the least conservative burst  */
		/* profile. If it is break out of the for loop        */
		if ((profile_index + 1) == num_profiles)
			{
			next_burst_profile_info_ptr = OPC_NIL;
			break;
			}
		else
			{
			/* Get the next burst profile in the list         */
			next_burst_profile_info_ptr = (WimaxT_Burst_Profile_Info *) op_prg_list_access (burst_profile_info_lptr, profile_index + 1);
			}
		
		if (threshold_direction == WimaxC_Measurement_Threshold_Direction_Up)
			{
			/* If the direction was Up, determine the Maximum value of*/
			/* the Minimum Entry Threshold in burst_profile_info_lptr */
			/* that is less than the current measurement. This is the */
			/* burst profile that will be used from now on. 		  */
			if ((burst_profile_info_ptr->min_entry_threshold < curr_measurement)
				&& (next_burst_profile_info_ptr->min_entry_threshold >= curr_measurement))
				{
				break;
				}
			}
		else if (threshold_direction == WimaxC_Measurement_Threshold_Direction_Down)
			{
			/* If the direction was Down, determine the Maximum value */
			/* of Mandatory Exit Threshold in burst_profile_info_lptr */
			/* that is less than the current measurement. This is the */
			/* burst profile that will be used from now on. 		  */
			if ((burst_profile_info_ptr->man_exit_threshold < curr_measurement)
				&& (next_burst_profile_info_ptr->man_exit_threshold >= curr_measurement))
				{
				break;
				}
			}
		}
	
	/* At this point the burst_profile_info_ptr is determined */
	/* to be the profile that will be used on the UL or DL    */
	if (burst_profile_info_ptr == OPC_NIL)
		FOUT;
	
	/* Set the man exit threshold to the burst profiles' man  */
	/* exit threshold 				                          */
	*new_man_exit_threshold_ptr = burst_profile_info_ptr->man_exit_threshold;
	
	/* Set the min entry threshold to be the next burst       */
	/* profiles' min exit threshold. If next burst profile is */
	/* set to NIL, set the min exit threshold to Positive     */
	/* Infinity                                               */
	if (next_burst_profile_info_ptr)
		{
		*new_min_entry_threshold_ptr = next_burst_profile_info_ptr->min_entry_threshold;
		}
	else
		{
		*new_min_entry_threshold_ptr = VOSC_NA_DBL_INFINITY;
		}
	
	if (WIMAX_TRACE_AMC)
		{
		char msg [1024] = "";
		char buf [1024] = "";
		char init_mod [1024] = "";
		char init_cod [1024] = "";
		char new_mod [1024] = "";
		char new_cod [1024] = "";
		
		if (region == WimaxC_Region_UL)
			{
			strcpy (buf, "UL");
			wimax_phy_mod_coding_strings_get (ss_info_ptr->ul_mod_info_ptr, ss_info_ptr->ul_coding_info_ptr, init_mod, init_cod);
			}
		else
			{
			strcpy (buf, "DL");
			wimax_phy_mod_coding_strings_get (ss_info_ptr->dl_mod_info_ptr, ss_info_ptr->dl_coding_info_ptr, init_mod, init_cod);
			}
		
		wimax_phy_mod_coding_strings_get (burst_profile_info_ptr->mod_info_ptr, burst_profile_info_ptr->coding_info_ptr, new_mod, new_cod);
		
		if ((strcmp (new_mod, init_mod) != 0) || (strcmp (new_cod, init_cod) != 0))
			{
			snprintf (msg, 1023, "Device: %s, Direction: %s", ss_info_ptr->ss_name_str, buf);
			op_prg_odb_print_major (msg, OPC_NIL);
			
			snprintf (msg, 1023, "Changed Modulation and Coding from %s %s to %s %s for all service flows", init_mod, init_cod, new_mod, new_cod);
			op_prg_odb_print_minor (msg, OPC_NIL);
			}
		}
	
	/* Change the modulation and coding in the ss_info_ptr    */
	/* All adaptive flows (UL or DL) will use this modulation */
	/* and coding for communication                           */
	if (region == WimaxC_Region_UL)
		{
		ss_info_ptr->ul_mod_info_ptr = burst_profile_info_ptr->mod_info_ptr;
		ss_info_ptr->ul_coding_info_ptr = burst_profile_info_ptr->coding_info_ptr;
		}
	else if (region == WimaxC_Region_DL)
		{
		if ((ss_info_ptr->dl_mod_info_ptr == burst_profile_info_ptr->mod_info_ptr)
			&& (ss_info_ptr->dl_coding_info_ptr == burst_profile_info_ptr->coding_info_ptr))
			{
			FOUT;
			}
		
		ss_info_ptr->dl_mod_info_ptr = burst_profile_info_ptr->mod_info_ptr;
		ss_info_ptr->dl_coding_info_ptr = burst_profile_info_ptr->coding_info_ptr;
		}
		
	/* Update the statistics for the particular region       */
	wimax_support_flows_information_bits_stat_update (ss_info_ptr, region, OPC_FALSE);
	
	FOUT;
	}

void
wimax_amc_initialize_ss_mod_coding (WimaxT_Associated_SS_Info * ss_info_ptr, 
	WimaxT_Burst_Profile_Set * profile_set_ptr, WimaxT_Region region)
	{
	WimaxT_Burst_Profile_Info * burst_profile_info_ptr = OPC_NIL;
	List * burst_profile_info_lptr = OPC_NIL;
	
	/* Initialize modulation and coding structures within */
	/* the ss_info_ptr to the most conservative profile   */
	FIN (wimax_amc_initialize_ss_mod_coding);
	
	if (profile_set_ptr == OPC_NIL)
		FOUT;
	
	burst_profile_info_lptr = profile_set_ptr->burst_profile_info_lptr; 
	
	if (burst_profile_info_lptr == OPC_NIL)
		FOUT;
	
	/* Make sure there is at least one entry in the set of*/
	/* profiles that was provided as an input             */
	if (op_prg_list_size (burst_profile_info_lptr) == 0)
		FOUT;
	
	/* Get the most conservative profile from the profile */
	/* set that was provided as an input                  */
	burst_profile_info_ptr = (WimaxT_Burst_Profile_Info *) op_prg_list_access (profile_set_ptr->burst_profile_info_lptr, OPC_LISTPOS_HEAD);
	
	if (region == WimaxC_Region_UL)
		{
		ss_info_ptr->ul_mod_info_ptr = burst_profile_info_ptr->mod_info_ptr;
		ss_info_ptr->ul_coding_info_ptr = burst_profile_info_ptr->coding_info_ptr;
		}
	else if (region == WimaxC_Region_DL)
		{
		ss_info_ptr->dl_mod_info_ptr = burst_profile_info_ptr->mod_info_ptr;
		ss_info_ptr->dl_coding_info_ptr = burst_profile_info_ptr->coding_info_ptr;
		}
	
	FOUT;
	}

int
wimax_amc_quantize_cinr_measurement (double actual_cinr)
	{
	int B = 3;
	/* Returns the quantized measurement of CINR based */
	/* on the input value. This neds to be performed   */
	/* before the CINR feedback can be sent from the SS*/
	/* to the BS									   */
	/* We are assuming the value of B to be 3 in       */
	/* equation 107b (section 8.4.5.4.10.6) of the 2005*/
	/* Wimax Standard document   					   */
	FIN (wimax_amc_quantize_cinr_measurement);
	
	if (actual_cinr <= -B)
		{
		FRET (0);
		}
	else if (actual_cinr > (30 - B))
		{
		FRET (31);
		}
	FRET ((int) (B + (ceil (actual_cinr))));
	}

WimaxT_Associated_SS_CQI_Info *
wimax_amc_cqi_group_element_get (List * cqi_ss_group_lptr, int cqich_period, int num_slots, int * cqi_frame_offset_ptr, int frame_number)
	{
	int group_index = 0;
	int num_groups = 0;
	int num_ss = 0;
	int index = 0;
	WimaxT_Associated_SS_CQI_Info * ss_cqi_info_ptr = OPC_NIL;
	WimaxT_Associated_SS_Info * ss_info_ptr = OPC_NIL;
	List * ss_info_lptr = OPC_NIL;
	int offset_arr [WIMAXC_MAX_CQI_OFFSET];
	int num_cqi_offsets = 0;
	int temp_var = 0;
	int arr_index = 0;
	
	FIN (wimax_amc_cqi_group_element_get);
	
	num_groups = op_prg_list_size (cqi_ss_group_lptr);
	
	for (group_index = 0; group_index < num_groups; group_index++)
		{
		ss_cqi_info_ptr= (WimaxT_Associated_SS_CQI_Info *) op_prg_list_access (cqi_ss_group_lptr, group_index);
		
		if (ss_cqi_info_ptr->cqich_period != cqich_period)
			continue;
		
		num_cqi_offsets = (int) pow (2, cqich_period);
		
		for (index = 0; index < num_cqi_offsets; index++)
			{
			offset_arr [index] = WIMAXC_CQI_OFFSET_UNOCCUPIED;
			}
		
		ss_info_lptr = ss_cqi_info_ptr->ss_info_lptr;
		num_ss = op_prg_list_size (ss_info_lptr);
		
		if (num_ss == (pow (2, cqich_period)))
			continue;
		
		for (index = 0; index < num_ss; index++)
			{
			ss_info_ptr = (WimaxT_Associated_SS_Info *) op_prg_list_access (ss_info_lptr, index);
			
			temp_var = ((frame_number - ss_info_ptr->cqich_ref_frame) % (num_cqi_offsets));
			
			if (temp_var == 0)
				temp_var = num_cqi_offsets;
			
			arr_index = ss_info_ptr->cqich_frame_offset + num_cqi_offsets - temp_var;
			
			if (arr_index >= WIMAXC_MAX_CQI_OFFSET)
				continue;
			
			offset_arr [arr_index] = WIMAXC_CQI_OFFSET_OCCUPIED;
			}
		
		for (index = 0; index < num_cqi_offsets; index++)
			{
			if (offset_arr [index] == WIMAXC_CQI_OFFSET_UNOCCUPIED)
				*cqi_frame_offset_ptr = index;
			}
		
		FRET (ss_cqi_info_ptr);
		}
	
	if (num_groups == num_slots)
		{
		FRET (OPC_NIL);
		}
	
	ss_cqi_info_ptr = (WimaxT_Associated_SS_CQI_Info*) op_prg_mem_alloc (sizeof (WimaxT_Associated_SS_CQI_Info));
	ss_cqi_info_ptr->cqich_period = cqich_period;
	ss_cqi_info_ptr->ss_info_lptr = op_prg_list_create ();
	op_prg_list_insert (cqi_ss_group_lptr, ss_cqi_info_ptr, OPC_LISTPOS_TAIL);
	*cqi_frame_offset_ptr = 0;
	
	FRET (ss_cqi_info_ptr);
	}

int
wimax_amc_by_cqi_frame_offset_ss_order (const void * a_ptr, const void * b_ptr)
	{
	WimaxT_Associated_SS_Info * ss_info_a_ptr = 
							(WimaxT_Associated_SS_Info *) a_ptr;
	WimaxT_Associated_SS_Info * ss_info_b_ptr = 
							(WimaxT_Associated_SS_Info *) b_ptr;
	
	FIN (wimax_amc_by_cqi_frame_offset_ss_order);

	if (ss_info_a_ptr->cqich_frame_offset < ss_info_b_ptr->cqich_frame_offset)
		{
		FRET (1);
		}
	else if (ss_info_a_ptr->cqich_frame_offset > ss_info_b_ptr->cqich_frame_offset)
		{
		FRET (-1);
		}
	
	FRET (0);
	}

void
wimax_amc_cqi_slot_allocation_for_ss_remove (List * cqi_ss_group_lptr, int ss_mac_objid)
	{
	int group_index = 0;
	int num_groups = 0;
	int num_ss = 0;
	int index = 0;
	WimaxT_Associated_SS_CQI_Info * ss_cqi_info_ptr = OPC_NIL;
	WimaxT_Associated_SS_Info * ss_info_ptr = OPC_NIL;
	List * ss_info_lptr = OPC_NIL;
	
	FIN (wimax_amc_cqi_slot_allocation_for_ss_remove);
	
	num_groups = op_prg_list_size (cqi_ss_group_lptr);
	
	for (group_index = 0; group_index < num_groups; group_index++)
		{
		ss_cqi_info_ptr= (WimaxT_Associated_SS_CQI_Info *) op_prg_list_access (cqi_ss_group_lptr, group_index);
		
		ss_info_lptr = ss_cqi_info_ptr->ss_info_lptr;
		num_ss = op_prg_list_size (ss_info_lptr);
		
		for (index = 0; index < num_ss; index++)
			{
			ss_info_ptr = (WimaxT_Associated_SS_Info *) op_prg_list_access (ss_info_lptr, index);
			
			if (ss_info_ptr->ss_mac_objid == ss_mac_objid)
				{
				op_prg_list_remove (ss_info_lptr, index);
				
				if (op_prg_list_size (ss_info_lptr) == 0)
					{
					op_prg_list_remove (cqi_ss_group_lptr, group_index);
					op_prg_mem_free (ss_info_lptr);
					op_prg_mem_free (ss_cqi_info_ptr);
					}
				
				group_index = num_groups;
				break;
				}
			}
		}
	FOUT;
	}

WimaxT_Service_Flow *
wimax_amc_cqich_flow_setup (WimaxT_Data_Plane_Config* data_plane_ptr, 
	const WimaxT_Phy_Profile* phy_profile_ptr)
	{
	WimaxT_Service_Flow* service_flow_ptr = OPC_NIL; 
	
	FIN (wimax_amc_cqich_flow_setup);
	
		/* Allocate the service flow */
	service_flow_ptr = (WimaxT_Service_Flow*) op_prg_cmo_alloc (wimax_catmem_handle, sizeof (WimaxT_Service_Flow)); 
	
	/* Store a reference to the data plane configuration */
	service_flow_ptr->data_plane_info_ptr = data_plane_ptr; 
	
	/* Assign SFID */
	service_flow_ptr->sfid = WIMAX_SFID_CQICH; 
	
	/* Assign CID. */
	service_flow_ptr->cid  = WIMAX_CID_FAST_FEEDBACK; 
	service_flow_ptr->old_cid  = WIMAX_CID_FAST_FEEDBACK;
	
	/* Assign direction: WimaxC_Direction_UL since the   */
	/* feedback travels on the uplink					 */
	service_flow_ptr->direction = WimaxC_Direction_UL;
	
	/* Assign the service class string: this is done for stats annotation.  */
	/* In general the service class is used to rendez-vous with the service */
	/* class during classification, but in this case, no classification is  */
	/* needed. Hence, the only use of service class string is for stats.    */
	service_flow_ptr->service_class_name = prg_string_copy (WIMAX_SERVICE_CLASS_CQICH); 
	service_flow_ptr->class_id = WIMAX_CLASS_ID_CQICH; 
		
	/* Effect settings for the UL, as if this connection is a unicast	*/
	/* connection from the MS to the BS. These values will be reset     */
	/* once the BS becomes known in the SS control. 					*/
	service_flow_ptr->dest_mac_addr 	= WIMAX_MAC_INVALID; /* because BS MAC is not known yet. */
	service_flow_ptr->dest_mac_objid 	= OPC_OBJID_INVALID; /* because BS MAC is not known yet. */ 
	service_flow_ptr->dest_node_name_ptr = prg_string_copy ("Unknown BS"); /* because BS is not known yet. */
		
	/* The source is not defined for the UL connections. */
	/* The values we set here are irrelevant. 			 */
	service_flow_ptr->src_mac_objid  = OPC_OBJID_INVALID; 
	service_flow_ptr->src_instrm_index = OPC_STRM_INVALID; 
	service_flow_ptr->src_node_name_ptr = prg_string_copy ("All"); 
		
	/* Set some default values for other parameters. */
	service_flow_ptr->idle_time			= WIMAX_IDLE_TIME_INFINITE; 
	service_flow_ptr->avg_sdu_size		= 1500*8; 
	service_flow_ptr->mod_info_pptr = (WimaxT_Modulation_Info **) op_prg_mem_alloc (sizeof (WimaxT_Modulation_Info*));
	*(service_flow_ptr->mod_info_pptr)      = &(global_mod_info_ptr [0]);
	service_flow_ptr->coding_info_pptr = (WimaxT_Coding_Info **) op_prg_mem_alloc (sizeof (WimaxT_Coding_Info*));
	*(service_flow_ptr->coding_info_pptr)   = &(global_coding_info_ptr [0]);
	service_flow_ptr->is_amc_enabled    = OPC_FALSE;
	service_flow_ptr->params_ptr = (WimaxT_SF_Params*) op_prg_cmo_alloc (wimax_catmem_handle, sizeof (WimaxT_SF_Params)); 
	service_flow_ptr->params_ptr->scheduling_type = WimaxC_Best_Effort; 
	service_flow_ptr->params_ptr->min_reserved_traffic_rate = 0; 
	service_flow_ptr->params_ptr->max_latency = WIMAXC_INVALID_LATENCY; 
	service_flow_ptr->max_data_buffer_size_bytes = 4000; 
	service_flow_ptr->pdu_drop_probability = 0.0; 
	service_flow_ptr->arq_params_ptr = OPC_NIL; 
	
	wimax_support_to_mux_conn_add (service_flow_ptr, data_plane_ptr, phy_profile_ptr); 
	
	FRET (service_flow_ptr);
	}

void
wimax_amc_cqi_flow_update (WimaxT_Service_Flow * cqi_svc_flow_ptr, WimaxT_Data_Plane_Config* data_plane_ptr)
	{
	FIN (wimax_amc_cqi_flow_update)
	
	cqi_svc_flow_ptr->dest_mac_addr = data_plane_ptr->bs_params_ptr->bs_mac_address;
	cqi_svc_flow_ptr->dest_mac_objid = data_plane_ptr->bs_params_ptr->bs_mac_objid;
	
	op_prg_mem_free (cqi_svc_flow_ptr->dest_node_name_ptr);
	cqi_svc_flow_ptr->dest_node_name_ptr = prg_string_copy (data_plane_ptr->bs_params_ptr->bs_name_str);
		
	FOUT;
	}

void
wimax_amc_request_element_size_symbols_adjust (WimaxT_Request_Element* elem_ptr)
	{
	double moducoding = 1;
	WimaxT_Service_Flow * service_flow_ptr = elem_ptr->service_flow_ptr;
	FIN (wimax_amc_request_element_size_symbols_adjust);
	
	if (service_flow_ptr->is_amc_enabled == OPC_FALSE)
		FOUT;
	
	/* We already have the correct symbols for HARQ retransmission */
	if (elem_ptr->purpose != WimaxC_Harq_Retransmit_Data)
		{
		moducoding = (((*(service_flow_ptr->mod_info_pptr))->bits_per_symbol) * ((*(service_flow_ptr->coding_info_pptr))->coding_rate));
		elem_ptr->bwr_size_symbols = (int) (ceil ((elem_ptr->bwr_size_bits) / moducoding));
		}
	
	FOUT;
	}

Boolean
wimax_amc_profile_mod_coding_get (List * burst_profile_info_lptr, int curr_profile_index, int * bits_per_symbol_ptr, double * coding_rate_ptr)
	{
	WimaxT_Burst_Profile_Info * burst_profile_info_ptr = OPC_NIL;
	
	FIN (wimax_amc_profile_mod_coding_get);
	
	if (burst_profile_info_lptr == OPC_NIL)
		FRET (OPC_FALSE);
	
	if (op_prg_list_size (burst_profile_info_lptr) <= curr_profile_index)
		FRET (OPC_FALSE);
	
	burst_profile_info_ptr = (WimaxT_Burst_Profile_Info *) op_prg_list_access (burst_profile_info_lptr, curr_profile_index);
	*bits_per_symbol_ptr = burst_profile_info_ptr->mod_info_ptr->bits_per_symbol;
	*coding_rate_ptr = burst_profile_info_ptr->coding_info_ptr->coding_rate;
	
	FRET (OPC_TRUE);
	}

void
wimax_amc_adaptive_service_flow_mod_coding_initialize (WimaxT_Service_Flow * svc_flow_ptr, WimaxT_Associated_SS_Info * ss_info_ptr)
	{
	FIN (wimax_amc_adaptive_service_flow_mod_coding_initialize);
	
	if (svc_flow_ptr == OPC_NIL || ss_info_ptr == OPC_NIL)
		FOUT;
	
	if (svc_flow_ptr->direction == WimaxC_Direction_UL)
		{
		svc_flow_ptr->mod_info_pptr = &(ss_info_ptr->ul_mod_info_ptr);
		svc_flow_ptr->coding_info_pptr = &(ss_info_ptr->ul_coding_info_ptr);
		}
	else if (svc_flow_ptr->direction == WimaxC_Direction_DL)
		{
		svc_flow_ptr->mod_info_pptr = &(ss_info_ptr->dl_mod_info_ptr);
		svc_flow_ptr->coding_info_pptr = &(ss_info_ptr->dl_coding_info_ptr);
		}
	
	FOUT;
	}
