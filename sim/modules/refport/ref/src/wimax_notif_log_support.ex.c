/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/wimax/wimax_notif_log_support.ex.c (30101 bytes, 852 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 * Taken in by the bulk import (sim/tools/opnet/bulk_import.py) for wimax_attribute_definer.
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

/** Include directives 		**/
#include <opnet.h>
#include <string.h>
#include "wimax_support.h"
#include "wimax_notif_log_support.h"


/* Simulation notification log handles */
Log_Handle 		wimax_conf_log_handle; 
Log_Handle		wimax_results_log_handle; 

void
wimax_notification_log_init (void)
	{
	static Boolean		wimax_notif_log_initialized = OPC_FALSE; 
	
	/**	Initializes handles used for simulation notification	**/
    /**	logging.  Creates a log handle for each distinct tuple	**/
    /**	(i.e., <Category, Class, Subclass>) -- these handles	**/
    /**	are later used by the Wimax  models to log messages.	**/
	FIN (wimax_notification_log_init ()); 
	
	/* Log handles are created only once */
	/* for the entire simulation. 		 */
	if (OPC_FALSE == wimax_notif_log_initialized)
		{
		/* Prevent this code for initializing */
		wimax_notif_log_initialized = OPC_TRUE; 
		
		wimax_conf_log_handle = op_prg_log_handle_create (OpC_Log_Category_Configuration,
			 "WiMAX", "Attribute Settings", WIMAX_MAX_LOGS_PER_HANDLE); 
		
		wimax_results_log_handle = op_prg_log_handle_create (OpC_Log_Category_Results, 
			"WiMAX", "Attribute Settings", WIMAX_MAX_LOGS_PER_HANDLE); 
		}
	
	FOUT; 
	}


void
wimax_zero_phy_params_not_allowed_log_write (const char* profile_type, char* profile_name, const char* attribute_name)
	{
	/* Some parameters cannot be zero at PHY profile parsing. */
	/* This log is called to notify of any possible division  */
	/* by zero. 											  */
	FIN (wimax_zero_phy_params_not_allowed_log_write (profile_type, profile_name, attribute_name)); 
	
	op_prg_log_entry_write (wimax_conf_log_handle, 
		"ERROR: The profile [%s] defined"
		" under %s PHY Profiles in the Wimax Config node"
		" has an unexpected zero value set against its"
		" %s attribute. The profile is ignored.\n"
		"\n"
		"CAUSE:	The %s PHY profiles cannot have zero"
		" assigned to the %s attribute, as this value"
		" does not make sense in PHY computations.\n"	
		"\n"
		"SUGGESTION: Modify the value assigned to the"
		" %s attribute to some reasonable"
		" non-zero value. ", 
		profile_name, profile_type, attribute_name, 
		profile_type, attribute_name, attribute_name); 
	
	FOUT; 
	}


void	
wimax_no_integer_subcarriers_per_subchannel_log_write (const char* profile_type, char* profile_name, int num_subchannels, int num_subcarriers)
	{
	/* There must be an integer number of subcarriers per subchannel. */
	/* If not, we lower the number of subcarriers accordingly. This   */
	/* is the warning for the user. 								  */
	FIN (wimax_no_integer_subcarriers_per_subchannel_log_write (profile_type, profile_name, num_subchannels, num_subcarriers)); 
	
	op_prg_log_entry_write (wimax_conf_log_handle, 
		"WARNING: %s PHY Profile (%s) has a remainder"
		" when dividing the number of data subcarriers"
		" %d to the number of data subchannels %d.\n"
		"\n"	
		"ACTION: The number of subcarriers is lowered.\n"	
		" by the size of the remainder.\n"
		"\n"	
		"SUGGESTION: Check the settings for Number of Data Subcarriers"
		" attribute inside the PHY profile definition.",
		profile_type, profile_name, num_subcarriers, num_subchannels); 
	
	FOUT; 
	}
	

void
wimax_ss_bs_phy_profiles_different_log_write (char* bs_name, char* ss_profile_name, char* bs_profile_name)
	{
	/* The SS must use the same PHY profile as the BS, in order */
	/* for communication between the two to occur. Inform the   */
	/* user if there is a discrepancy in PHY profiles between   */
	/* one BS and its associated SS. This log is written from   */
	/* the SS context. 											*/
	FIN (wimax_ss_bs_phy_profiles_different_log_write (bs_name)); 
	
	op_prg_log_entry_write (wimax_conf_log_handle, 
		"ERROR:  This SS node is not able to communicate"
		" with the serving BS node [%s].\n"	
		"\n"
		"CAUSE: This SS node is using the WiMAX PHY profile"
		" \"%s\","	
		" while the BS node [%s] is using the"
		" WiMAX PHY profile \"%s\"." 	
		" The SS and BS nodes must use the same PHY"
		" profile in order to communicate.\n"
		"\n"	
		"SUGGESTION: Modify the PHY Profile attribute under"
		" WiMAX Parameters on this SS node in order"	
		" to match the value of the same attribute on"
		" the serving BS node.",
		bs_name, ss_profile_name, bs_name, bs_profile_name); 	
	
	FOUT; 
	}

void
wimax_no_compatible_bs_found_for_ss_log_write (char* ss_profile_name)
	{
	/* The SS must use the same PHY profile as the BS, in order  */
	/* for communication between the two to occur. Inform the    */
	/* user if no compatible BS nodes found for this SS.  		 */
	FIN (wimax_no_compatible_bs_found_for_ss_log_write (ss_profile_name)); 
	
	op_prg_log_entry_write (wimax_conf_log_handle, 
		"ERROR: This SS node is not able to find a BS node of"
		" compatible PHY profile. The SS node is using"
		" WiMAX PHY profile \"%s\".\n"
		"\n"
		"CAUSE: There may be no BS nodes at all in the network."
		" Or there are BS nodes in the network, but none"
		" of them is using the \"%s\" PHY profile. \n"
		"\n"
		"SUGGESTION: Check to see if there is at least one BS node"
		" in the network. If so, make sure PHY Profile"
		" attribute under the WiMAX Parameters of this"
		" SS node carries the same value of a similar"
		" attribute on one of the BS nodes.", 
		ss_profile_name, ss_profile_name); 
	
	FOUT; 
	}

void
wimax_phy_profile_symbol_in_frame_inconsistency_log_write (char* profile_name, double symbol_time, double frame_time)
	{
	/* Alert if the symbol time is greater than the frame time */
	FIN (wimax_phy_profile_symbol_frame_inconsistency_log_write (profile_name)); 
	
	op_prg_log_entry_write (wimax_conf_log_handle, 
		"WARNING: PHY Profile (%s) has a symbol lasting for"
		" %.4f microseconds, which is longer than"
		" than the frame duration of %.4f milliseconds.\n"
		"\n"	
		"ACTION: No action to correct this misconfiguration"
		" will be taken.\n"	
		"\n"	
		"SUGGESTION: Check the settings for Frame Duration and"
		" and Symbol Duration attributes inside the"
		" PHY profile definition. Remember the "
		" symbol time and frame time are entered in"
		" in different units.",
		profile_name, symbol_time, frame_time); 
	
	FOUT; 
	}


void
wimax_arp_efficiency_disabled_log_write (void)
	{
	static Boolean	msg_already_logged = OPC_FALSE; 
	/* Alert if the ARP sim efficiency is disabled */
	FIN (wimax_arp_efficiency_disabled_log_write ()); 

	if (!msg_already_logged)
		{
		op_prg_log_entry_write (wimax_conf_log_handle, 
			"WARNING: The global simulation attribute ARP"
			" Sim Efficiency is disabled. The WiMAX model"
			" does not currently support broadcast, so ARP"
			" cannot operate in subnets containing Wimax nodes.\n"
			"\n"	
			"ACTION: No action to correct this misconfiguration"
			" will be taken. Traffic may be dropped.\n"	
			"\n"	
			"SUGGESTION: Set the ARP Sim Efficiency to Enabled."
			"This message will not be repeated."); 
		
		/* Keep your promise: don't repeat it */
		msg_already_logged = OPC_TRUE; 
		}
	
	FOUT; 
	}


void
wimax_unsolicited_poll_interval_extreme_log_write (char* service_class_name, const char* sched_type_str, 
	const char* how_extreme_str, int default_poll_to_pk_ratio, double default_poll_interval)
	{
	char  	bps_rate_attribute [64] = "bps"; 
	
	/* Alert if the unsolicited poll interval is unreasonably   */
	/* big or unreasonably small. In case the value set against */
	/* the Unsolicited Poll Interval is either too small or too */
	/* big, we overwrite it with a default value and we write   */
	/* this log in order to inform the user of the overwriting. */
	FIN (wimax_unsolicited_poll_interval_extreme_log_write (service_class_name)); 
	
	if (0 == strcmp (sched_type_str, "nrtPS"))
		{
		sprintf (bps_rate_attribute, "Minimum Guaranteed Traffic Rate"); 
		}
	else if (0 == strcmp (sched_type_str, "rtPS"))
		{
		sprintf (bps_rate_attribute, "Maximum Sustained Traffic Rate"); 
		}
	
	op_prg_log_entry_write (wimax_conf_log_handle, 
		"WARNING: Service class (%s) of scheduling type (%s)"
		" has a very %s \"Unsolicited Poll Interval\" value.\n"
		"\n"
		"ACTION: The value configured against the \"Unsolicited"
		" Poll Interval\" attribute of the %s service class is"
		" overwritten with a default value of %.8f seconds."
		" The default value is computed to be equivalent to"
		" a polls/second rate that is %d times the packets/second"
		" rate equivalent to the \"%s\" attribute setting.\n"	
		"\n"
		"SUGGESTION: Check the value set against the \"Unsolicited"
		" Poll Interval\" attribute of the service class %s and"
		" consider changing it so it is not so %s.",
		service_class_name, sched_type_str, how_extreme_str, 
		service_class_name, default_poll_interval,
		default_poll_to_pk_ratio, bps_rate_attribute, 
		service_class_name, how_extreme_str); 
	
	
	FOUT; 
	}

void
wimax_undefined_service_class_name_log_write (char* service_class_name, const char* referenced_in_object)
	{
	/* Alert if we are referencing a service class name */
	/* that is not defined on the Wimax Config node.    */
	FIN (wimax_undefined_service_class_name_log_write (service_class_name, referenced_in_object)); 
	
	op_prg_log_entry_write (wimax_conf_log_handle, 
		"ERROR: Service class \"%s\""
		" referenced in a %s under the WiMAX Parameters"
		" of this node is not defined.\n"
		"\n"
		"CAUSE: A definition for this service class is not"	
		" present in the WiMAX Config node.\n"	
		"\n"	
		"SUGGESTION: Add a definition for \"%s\""
		" under the MAC Service Class Definitions"
		" attribute of the Wimax Config node.",	 
		service_class_name, referenced_in_object, service_class_name); 
	
	FOUT; 
	}

void
wimax_unsupported_modulation_coding_combination_name_log_write (char* node_name, const char* modulation_name, const char* coding_name, const char* direction)
	{
	/** Alert if an unsupported modulation and coding	**/
	/** combination is configured. 						**/
	FIN (wimax_unsupported_modulation_coding_combination_name_log_write (char* node_name, const char* modulation_name, const char* coding_name, const char* direction)); 
	
	op_prg_log_entry_write (wimax_conf_log_handle, 
		"WARNING: %s service flow in SS \"%s\""
		" with modulation %s is set to use coding rate %s"
		" which is not supported for this modulation.\n"
		"\n"
		"ACTION: The coding rate for this service flow is changed"	
		" to 1/2 for this simulation.\n"	
		"\n"	
		"SUGGESTION: Change the coding rate attribute of this"
		" flow to 1/2 or 3/4, which are the supported coding"
		" rates for modulations QPSK and 16-QAM. Modulation 64-QAM"
		" is the only one that supports 2/3 coding rate.",	 
		direction, node_name, modulation_name, coding_name); 
	
	FOUT; 
	}

void
wimax_too_large_ul_subframe_log_write (WimaxT_Phy_Profile* phy_profile_ptr, int ul_subframe_size)
	{
	/** Write a log message indicating that the requested	**/
	/** UL subframe is too large with respect to the size	**/
	/** of the frame.										**/
	FIN (wimax_too_large_ul_subframe_log_write (phy_profile_ptr, ul_subframe_size));
	
	op_prg_log_entry_write (wimax_conf_log_handle, 
		"WARNING: The UL subframe size specified for the PHY"
		" profile %s is not accepted. The model requires DL"
		" subframe to be at least 25 percent of the frame (i.e., UL"
		" subframe size cannot exceed 75 percent of the frame). For"
		" this PHY profile, frame size = %d symbols, requested UL"
		" subframe size = %d symbols.\n"
		"\n"
		"ACTION: The UL subframe size is set to %d symbols.\n"	
		"\n"	
		"SUGGESTION: Make sure that the configured UL subframe"
		" size is equal or less than %d symbols.",	 
		phy_profile_ptr->name, phy_profile_ptr->num_symbol_times_per_frame, ul_subframe_size,
		phy_profile_ptr->num_symbol_times_per_ul, phy_profile_ptr->num_symbol_times_per_ul); 

	FOUT;
	}

void 
wimax_unsupported_phy_type_log_write (char* node_name)	
	{
	
	FIN (wimax_unsupported_phy_type_log_write ());
			
	op_prg_log_entry_write (wimax_conf_log_handle, 
		"WARNING: Node %s is set to use single carrier WiMAX"
		" configuration, but the simulation is set to run in"
		" \"Physical Layer Enabled\" mode (it uses wireless"
		" pipeline stages), which is currently not supported"
		" for single carrier model.\n"
		"\n"
		"ACTION: This node will be set to run in"
		" \"Framing Module Enabled\" mode (no wireless pipeline"
		" stages). \n"	
		"\n"	
		"SUGGESTION: For use of \"Physical Layer Enabled\" mode"
		" the node must be set to an OFDMA physical layer profile"
		" configuration.",	 
		node_name); 
	
	FOUT;
	}
	
void
wimax_mob_nbr_adv_no_neighbors_available_log_write (char* node_name, WimaxT_Bs_Nbr_Adv_Config* nbr_adv_config_ptr)
	{
	char*	nbrhood_id_list_str; 
	char   	nbrhood_id_str [13];
	int		nbrhood_idx;
	
	/** Alert if an unsupported modulation and coding	**/
	/** combination is configured. 						**/
	FIN (wimax_mob_nbr_adv_no_neighbors_available_log_write ()); 
	
	nbrhood_id_list_str = (char*) op_prg_mem_alloc (((nbr_adv_config_ptr->neighborhoods_count * 12 /*max int digits + comma + space*/) + 1 /*NULL*/)* sizeof(char));
	
	for (nbrhood_idx = 0; nbrhood_idx < nbr_adv_config_ptr->neighborhoods_count - 1; nbrhood_idx++)
		{
		sprintf (nbrhood_id_str, "%-10d, ", nbr_adv_config_ptr->neighborhoods_id_array [nbrhood_idx]); 
		strcat (nbrhood_id_list_str, nbrhood_id_str);
		}
	
	sprintf (nbrhood_id_str, "%-10d", nbr_adv_config_ptr->neighborhoods_id_array [nbrhood_idx]); 
	strcat (nbrhood_id_list_str, nbrhood_id_str);	
	
	op_prg_log_entry_write (wimax_conf_log_handle, 
		"WARNING: BS [%s] does not have any neighbors."		
		"\n\n"
		"CAUSE:\n"
		"The neighborhood IDs indicated in attribute:\n"
		"\"WiMAX Parameters-> Mobility Parameters-> Neighbor Advertisement Parameters-> Neighborhood Membership\"\n\n"	
		"do not match the neighborhood IDs of any other BS "
		"nodes in the network. The current BS node belongs to the following neighborhood(s):\n"	
		"%s"	
		"\n\n"	
		"ACTION:\n"
		"BS [%s] will not send any MOB_NBR-ADV messages."
		"\n\n"	
		"SUGGESTIONS: \n"
		" a) If this is the intended configuration ignore this "
		"message.\n"
		" b) Otherwise, review the neighborhood membership configured "
		"for BS [%s] and its expected BS neigbhors and assign the right neighborhood "
		"IDs to them.",	 
		node_name, nbrhood_id_list_str, node_name, node_name); 
	
	FOUT; 
	}

void
wimax_mob_scn_interval_table_modified_log_write (WimaxT_Configured_Scan_Interval_Parameters scn_inteval_params)
	{
	char	scn_value_row_str [256]; 
	char*	scn_value_table_str;
	int		i;
	
	/** Alert if an unsupported modulation and coding	**/
	/** combination is configured. 						**/
	FIN (wimax_mob_nbr_adv_no_neighbors_available_log_write ()); 
	
	scn_value_table_str = (char*) op_prg_mem_alloc ((((scn_inteval_params.scan_threshold_count * 2 /* row + separator*/) * 127 /*Max row size*/) + 1 /*NULL*/)* sizeof(char));
	
	for (i = 0; i < scn_inteval_params.scan_threshold_count; i++)
		{
		sprintf (scn_value_row_str, "| %9.3f | %5d | %5d | %5d |\n---------------------------------------------\n", 
			scn_inteval_params.scan_interval_values_array[i].scan_threshold,
			scn_inteval_params.scan_interval_values_array[i].scan_interval_duration_N, 
			scn_inteval_params.scan_interval_values_array[i].scan_interleaving_duration_P,
			scn_inteval_params.scan_interval_values_array[i].scan_iterations_count_T);  
		strcat (scn_value_table_str, scn_value_row_str);	
		}	
	
	op_prg_log_entry_write (wimax_conf_log_handle, 
		"WARNING: The table specified in attribute \"Scanning Intervals\" has been modified by the model in this node."		
		"\n\n"
		"CAUSES:\n"
		"a) There are rows with duplicated \"Scanning Threshold\" values. All threshold values must be unique in the table.\n"
		"b) And/or, the rows are not ordered based on the \"Scanning Threshold\" values. Rows must be in descendent order based on the threshold values.\n\n"
		"ACTION:\n"
		"Removing rows corresponding to duplicated threshold values and/or sorting the table based on the threshold value. The final table is:"
		"\n\n----------   Scan Interval Table   ----------\n"
		"-------------------------------------n"	
		"| Threshold |   N   |   P   |   T   |\n"
		"-------------------------------------\n"		
		"%s"	
		"\n\n"	
		"SUGGESTIONS: \n"
		" a) If the table above is expected, ignore this "
		"message.\n"
		" b) Otherwise, review the \"Scanning Intervals\" "
		"configured for this node.",	 
		scn_value_table_str); 
	
	FOUT; 
	}


void
wimax_rng_max_power_exceeded_log_write (double power_mwatts, 
	char* ss_node_name_ptr, char* bs_node_name_ptr)
	{
	static Boolean	msg_already_logged = OPC_FALSE;
	/* Alert if the MS is already at its maximum power, when a 		*/
	/* a correction upwards comes from the BS. In this situation, 	*/
	/* because the MS cannot meet the correction, it must abort     */
	/* the ranging process lest it should fall into an infinite     */
	/* loop of receving corrections it cannot meet. The user is     */
	/* warned by this log of such an occurence. 				    */
	FIN (wimax_rng_max_power_exceeded_log_write (power_mwatts)); 
	
	if (!msg_already_logged)
		{
		op_prg_log_entry_write (wimax_results_log_handle, 
			"SYMPTOM(S): The MS (%s) is aborting"
			" initial ranging with the BS (%s).\n"
			"\n"
			"CAUSE(S): The MS received a power correction that - "
			" if applied - would push the MS's power beyond" 
			" its maximum allowed total power of %.4f mW. \n"	
			"\n"
			"SUGGESTION(S): No action is necessary. Should you want"
			" to increase the chances that the MS associates with"
			" this BS, then consider increasing the maximum power"
			" of the SS above %.4f mW. Alternatively, consider"
			" lowering the limits of the interval of tolerated"
			" power at the BS. This message will not be repeated.\n", 
			ss_node_name_ptr, bs_node_name_ptr, power_mwatts, power_mwatts); 
		
	    msg_already_logged = OPC_TRUE; 
		}
	
	FOUT; 
	}

void
wimax_rng_inversion_power_limits_log_write (char* node_name, double min_power, double max_power)
	{
	/* Alert if the power limits for the BS acceptable received power have */
	/* been misconfigured, with the min power higher than the max power.   */
	FIN (wimax_rng_inversion_power_limits_log_write (min_power, max_power)); 
	
    op_prg_log_entry_write (wimax_conf_log_handle, 
		"WARNING: \n"
		"BS [%s] has the tolerable received power interval misconfigured."		
		"\n\n"
		"CAUSE:\n"
		"The maximum power density setting (%.2f dBm/subchannel) is larger than "
		"the minimum power density setting (%.2f dBm/subchannel)."			
		"\n\n"	
		"ACTION:\n"
		"The value for maximum power density (%.2f dBm/subchannel) configured in "
		"\"WiMAX Parameters-> BS Parameters-> Received Power Tolerance -> Maximum Power Density\"\n"
		"is ignored and overwritten by the value for minimum "
		"power density (%.2f dBm/subchannel) configured in "
		"\"WiMAX Parameters-> BS Parameters-> Received Power Tolerance -> Maximum Power Density\"\n"
		"\n\n"	
		"SUGGESTIONS: \n"
		"Correct the attribute settings."
		"\n\n",	 
		node_name, max_power, min_power, max_power, min_power); 
	
	FOUT; 
	}

void
wimax_cdma_codes_limit_exceeded (char* node_name, int num_codes_used, int max_codes_allowed)
	{
	static Boolean	msg_already_logged = OPC_FALSE;
	FIN (wimax_cdma_codes_limit_exceeded (node_name, num_codes_used, max_codes_allowed)); 
	
	if (!msg_already_logged)
		{
		op_prg_log_entry_write (wimax_conf_log_handle, 
			"WARNING: The BS (%s) uses an unrealistic number of CDMA codes.\n"
			"\n"
			"CAUSE(S): A total of %d CDMA codes are defined under"
			"\"WiMAX Parameters-> BS Parameters-> CDMA Codes\"." 
			" This exceeds the maximum allowed of %d CDMA codes. \n"	
			"\n"
			"SUGGESTION(S): Lower the number of configured CDMA"
			" codes in any subset of the CDMA categories."
			" This message will not repeated.", 
			node_name, num_codes_used, max_codes_allowed); 
		
	    msg_already_logged = OPC_TRUE; 
		}
	
	FOUT; 
	}

void wimax_harq_invalid_with_global_sim_efficiency (WimaxT_Service_Flow*  service_flow_ptr, Objid module_objid)
	{
	Objid		src_node_objid;
	char 		src_node_name [128]; 
	char		flow_dir [10];		
	
	FIN (wimax_harq_invalid_with_global_sim_efficiency (...));
	
	src_node_objid 	= op_topo_parent (module_objid) ; 
	op_ima_obj_attr_get_str (src_node_objid, "name", 128, src_node_name); 
	
	if (service_flow_ptr->direction == WimaxC_Direction_UL)
		strcpy (flow_dir, "uplink");
	else
		strcpy (flow_dir, "downlink");
	
	op_prg_log_entry_write (wimax_conf_log_handle, 
		"WARNING: \n"
		"The %s service flow configured on (%s) with the service class (%s)\n"	
		"has HARQ set to enabled. HARQ cannot be used on this service flow."
		"\n\n"
		"CAUSE:\n"
		"Global simulation efficiency is enabled in the simulation. In this mode, physical layer\n"
		"is abstracted, and hence HARQ cannot be used.	"	
		"\n\n"	
		"ACTION:\n"
		"Disabling HARQ for the above service flow "
		"\n\n"	
		"SUGGESTIONS: \n"
		"Disable the Global simulation efficiency. In WiMAX Config object, set Efficiency Mode to Physical Layer Enabled"
		"\n\n",	 
		flow_dir, src_node_name, service_flow_ptr->service_class_name); 
	
	
	FOUT;
	}

void wimax_harq_invalid_with_ugs (WimaxT_Service_Flow*  service_flow_ptr, Objid module_objid)
	{
	Objid		src_node_objid;
	char 		src_node_name [128]; 
	char		flow_dir [10];
		
	FIN (wimax_harq_invalid_with_ugs (...));
	
	src_node_objid 	= op_topo_parent (module_objid) ; 
	op_ima_obj_attr_get_str (src_node_objid, "name", 128, src_node_name); 

	if (service_flow_ptr->direction == WimaxC_Direction_UL)
		strcpy (flow_dir, "uplink");
	else
		strcpy (flow_dir, "downlink");
	
	op_prg_log_entry_write (wimax_conf_log_handle, 
		"WARNING: \n"
		"The %s service flow configured on (%s) with the service class (%s)\n"	
		"has HARQ set to enabled. HARQ cannot be used on this service flow."
		"\n\n"
		"CAUSE:\n"
		"The service class type for this flow is UGS. HARQ cannot be used in conjunction with UGS\n"
		"due to extra unpredictable bandwidth allocations resulting from retransmissions	"	
		"\n\n"	
		"ACTION:\n"
		"Disabling HARQ for the above service flow "
		"\n\n"	
		"SUGGESTIONS: \n"
		"Change the service class type to one of ertPS/rtPS/nrtPS/BE for this service flow."
		"\n\n",	 
		flow_dir, src_node_name, service_flow_ptr->service_class_name); 
	
	
	FOUT;
	}

void
wimax_adaptive_flow_configured_with_no_ranging (char * node_name, char * svc_flow_name, WimaxT_Service_Flow_Direction direction)
	{
	char temp_buf [512] = "";
	/* Service flow is configured to be adaptive but mobility */
	/* and rangning are not enabled							  */
	FIN (wimax_adaptive_flow_configured_with_no_ranging); 
	
	if (node_name == OPC_NIL || svc_flow_name == OPC_NIL)
		FOUT;
	
	if (direction == WimaxC_Direction_UL)
		{
		strcpy (temp_buf, "UL");
		}
	else
		{
		strcpy (temp_buf, "DL");
		}
	
	op_prg_log_entry_write (wimax_conf_log_handle, 
		"WARNING: %s Service flow %s on node %s"
		" has modulation and coding set to Adaptive" 
		" but mobility and ranging is not enabled.\n"
		"\n"
		"CAUSE:	Adaptive modulation and coding cannot"
		" work unless Efficiency mode is set to"
		" Mobility and Ranging Enabled. QPSK 1/2 MC  "
        " being assigned to be flow               .\n"	
		"\n"
		"SUGGESTION: Set the Efficiency Mode on the  "
		" Config node to Mobility and Ranging Enabled.", 
		temp_buf, svc_flow_name, node_name); 
	
	FOUT; 
	}

void
wimax_bs_unable_to_assign_cqich_slot_to_ss (char * bs_node_name, char * ss_node_name)
	{
	/* Admitting SS but not being able to assign CQICH slot   */
	/* fir CINR feedback 									  */
	FIN (wimax_bs_unable_to_assign_cqich_slot_to_ss); 
	
	if (bs_node_name == OPC_NIL || ss_node_name == OPC_NIL)
		FOUT;
	
	op_prg_log_entry_write (wimax_conf_log_handle, 
		"WARNING: Base station %s was unable to assign"
		" a CQICH slot to Subscriber Station %s.\n"
		"\n"
		"CAUSE:	Fast Feedback Area is too small for the"
		" number of SSes associated with the BS.\n"
		"\n"
		"EFFECT: Modulation and coding will not be adaptively"
		" changed for adaptive service flows between this pair"
		" of SS and BS.\n"
		"\n"	
		"SUGGESTION: Increase the duration of the Fast"
		" Feedback Area by changing the attribute" 
		" OFDM Phy Profiles->Frame Structure->Fast Feedback Area.", 
		bs_node_name, ss_node_name); 
	
	FOUT; 
	}

void
wimax_amc_profile_set_has_no_profiles (char * profile_set_name, WimaxT_Region region)
	{
	char buf [512];
	FIN (wimax_amc_profile_set_has_no_profiles); 
	
	if (profile_set_name == OPC_NIL)
		FOUT;
	
	if (region == WimaxC_Region_UL)
		{
		strcpy (buf, "UL Profile Sets");
		}
	else
		{
		strcpy (buf, "DL Profile Sets");
		}
	
	op_prg_log_entry_write (wimax_conf_log_handle, 
		"WARNING: Profile Set %s within %s attribute has no"
		" Valid Profiles defined.\n"
		"\n"
		"CAUSE:	No valid profiles exist for this profile set.\n"
		"\n"
		"SUGGESTION: Define valid profiles for this set.", 
		profile_set_name, buf); 
	
	FOUT; 
	}

void
wimax_invalid_amc_profile_set (char * profile_set_name, WimaxT_Region region)
	{
	char buf [512];
	FIN (wimax_invalid_amc_profile_set); 
	
	if (profile_set_name == OPC_NIL)
		FOUT;
	
	if (region == WimaxC_Region_UL)
		{
		strcpy (buf, "UL Profile Sets");
		}
	else
		{
		strcpy (buf, "DL Profile Sets");
		}
	
	op_prg_log_entry_write (wimax_conf_log_handle, 
		"WARNING: Profile Set %s within %s attribute has invalid"
		" profiles.\n"
		"\n"
		"SUGGESTION: Define profiles that follow the given rules."
		" For any two profiles that have increasing Mandatory Exit"
		" Thresholds, the following should always hold true."
		" In the conditions presented below Profile a has the"
		" lower Mandatory Exit Threshold and Profile b has"
		" the higher Mandatory Exit Threshold"
		" amongst the profiles \n"
		" 1. Man Exit (a) <= Man Exit (b) \n"
		" 2. Min Entry (a) < Min Entry (b) \n"
		" 3. Man Exit (b) >= Min Entry (a) \n"
		" 4. bits per sym * coding (a)<=bits per sym * coding (b) \n"
		" 5. Man Exit (a) < Min Entry (a)"	,
		profile_set_name, buf); 
	
	FOUT; 
	}

void
wimax_undefined_amc_profile_referred (char * bs_name_str, char * profile_set_name, WimaxT_Region region)
	{
	char buf [512];
	char buf2 [512];
	FIN (wimax_invalid_amc_profile_set); 
	
	if (profile_set_name == OPC_NIL)
		FOUT;
	
	if (region == WimaxC_Region_UL)
		{
		strcpy (buf, "UL Profile Sets");
		strcpy (buf2, "UL AMC Profile Set");
		}
	else
		{
		strcpy (buf, "DL Profile Sets");
		strcpy (buf2, "DL AMC Profile Set");
		}
	
	op_prg_log_entry_write (wimax_conf_log_handle, 
		"WARNING: Node %s refers to a AMC Profile Set named %s but that profile is not"
		" defined on the WiMAX config object.\n"
		"\n"
		"SUGGESTION: Either define the burst profile %s on the Config object"
		" within the attribute %s. Or choose a different burst profile on node %s"
		" by modifying the attribute %s within BS Parameters",
		bs_name_str, profile_set_name, profile_set_name, buf, bs_name_str, buf2); 
	
	FOUT; 
	}

void
wimax_min_max_traffic_rate_inconsistent_log_write (char * svc_class_name)
	{
	FIN (wimax_min_max_traffic_rate_inconsistent_log_write);
	
	op_prg_log_entry_write (wimax_conf_log_handle, 
		"WARNING: For service class %s Maximum Sustainable"
		" Traffic Rate is less than the Minimum Reserved Traffic Rate.\n"
		"\n"
		"REMEDIAL ACTION: The Maximum Sustainable Traffic Rate is being set to"
		" the same value as the Minimum Reserved Traffic Rate for this service class.\n"
		"\n"	
		"SUGGESTION: Change the attribute Maximum Sustainable Traffic Rate"
		" to be at least as much as the Minimum Reserved Traffic Rate"
		" for this service class. The attributes are set under" 
		" the MAC Service Class Definitions on the WiMAX Config object.", 
		svc_class_name); 
	
	FOUT;
	}

void
wimax_bs_unable_to_accomodate_incoming_ss (char* bs_name_str, char* ss_name_ptr)
	{
	FIN (wimax_min_max_traffic_rate_inconsistent_log_write (...));
	
	op_prg_log_entry_write (wimax_conf_log_handle, 
		"WARNING: The base station node %s encountered a subscriber station %s"
		" which it is unable to accomodate. All DSA requests from %s will be ignored.\n"
		"\n"
		"CAUSE: This is likely to be a result of misconfiguration."
		" Check the maximum number of allowable SS nodes under WiMAX Parameters/BS Parameters on node %s\n"
		"\n"	
		"SUGGESTION: Consider setting the efficiency level to Ranging and Mobility enabled"
		" in the WiMAX configuration object. This allows SS to naturally discover and attach to a BS.\n"
		" Also set the maximum number of allowable SS nodes more than the SS nodes expected to communicate" 
		" with the current BS. This will allow the BS to consider DSA requests from all SS nodes.", 
		bs_name_str, ss_name_ptr, ss_name_ptr, bs_name_str); 
	
	FOUT;
	}

void 	wimax_invalid_hysteresis_setting_log_write(char* node_name_str, double ho_hysteresis ,double ho_multitarget_hysteresis)
	{
	
	FIN(wimax_invalid_hysteresis_setting_log_write)
	op_prg_log_entry_write (wimax_conf_log_handle, 
		"WARNING: There is a misconfiguration in the attribute WiMAX Parameters/SS Parameters"
		"/Mobility Parameters/Handover Parameters/Multitarget Handover Threshold Hysteresis"
		" in %s."
		"\n \n"
		"CAUSE: This is because Multitarget Handover Threshold Hysteresis is greater than"
		" Handover Threshold Hysteresis in %s"
		"\n \n"
		"ACTION: The attribute WiMAX Parameters/SS Parameters/Mobility Parameters/Handover"
		"Parameters/Multitarget Handover Threshold Hysteresis set by the user as %f is now reset "
		" by the simulation equal to Handover Threshold Hysteresis[%f] in %s."
		"\n \n"
		"SUGGESTION:Consider setting the Multitarget Handover Threshold Hysteresis"
		" to a value less than or equal to Handover Threshold Hysteresis and "
		" greater than or equal to zero in %s.", 
		node_name_str, node_name_str, ho_multitarget_hysteresis, ho_hysteresis,node_name_str,node_name_str);	
	FOUT;	
	}
