/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/utilities/oms/oms_atm_pvc_notif_log_support.ex.c (37179 bytes, 1202 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* Notification logging for ATM PVC Configuration */

/****************************************/
/*      Copyright (c) 1987-2008		*/
/*            by MIL 3, Inc.           	*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/


/***** Includes *****/
#include <opnet.h>
#include <oms_tan.h>
#include <ams_interfaces_v2.h>
#include <ams_atm_interfaces_v3.h>
#include <oms_atm_pvc_notif_log_support.h>


/***** Log Handles *****/
Log_Handle	oms_atm_pvc_log_handle;

/* Results-oriented notification log handles.	*/
Log_Handle	oms_atm_results_log_handle;

/***** Macros *****/
#define		OMSC_ATM_PVC_LOG_LIMIT		"ATM PVC Configuration Log Message Limit"
#define		OMSC_ATM_RESULTS_LOG_LIMIT	"ATM Results Log Message Limit"
#define 	OMSC_PVX_DESC_MAX_LEN       256  
#define 	OMSC_ATM_MSG_BFR_INCREMENT	25 * OMSC_PVX_DESC_MAX_LEN

/***** Procedures *****/
void
oms_atm_pvc_notif_log_init (void)
    {
    int				oms_atm_pvc_log_limit   = 64;
	int				oms_atm_results_log_limit 	= 128;
    static Boolean	oms_atm_pvc_log_initialized = OPC_FALSE;

    /**	Initializes handles used for simulation notification	**/
    /**	logging.  Creates a log handle for each distinct tuple	**/
    /**	(i.e., <Category, Class, Subclass>) -- these handles	**/
    /**	are later used by the ATM  models to log messages.		**/
    FIN (oms_atm_pvc_notif_log_init ());

    /*	Create log handles if not already created.				*/
    if (oms_atm_pvc_log_initialized == OPC_FALSE)
		{
		/* Set flag to prevent re-initialization.				*/
		oms_atm_pvc_log_initialized = OPC_TRUE;

		/* If specified, obtain the values set for the maximum	*/
		/* number of log entries on a per "category" basis.		*/
		if (op_ima_sim_attr_exists (OMSC_ATM_PVC_LOG_LIMIT))
		    op_ima_sim_attr_get (OPC_IMA_INTEGER, OMSC_ATM_PVC_LOG_LIMIT, &oms_atm_pvc_log_limit);
		
		if (op_ima_sim_attr_exists (OMSC_ATM_RESULTS_LOG_LIMIT))
		    op_ima_sim_attr_get (OPC_IMA_INTEGER, OMSC_ATM_RESULTS_LOG_LIMIT, &oms_atm_results_log_limit);
	
		/* Configuration related notification handles.			*/
		oms_atm_pvc_log_handle = op_prg_log_handle_create (OpC_Log_Category_Configuration, 
	    							"ATM PVC", "Configuration", oms_atm_pvc_log_limit);
		
		/* Results-oriented notification log handles.		*/
		oms_atm_results_log_handle = op_prg_log_handle_create (OpC_Log_Category_Results, 
	    							"ATM PVC", "Result", oms_atm_results_log_limit);
		}

    FOUT;
    }

void
oms_atm_pvx_invalid_src_dest_log_write (char* source_node_name, char* dest_node_name,
	Objid pvx_id, const char* error_str)
	{
	const char*		default_error_str = 
		" 1. There is no such source or destination\n"
		" 2. The source/destination names are not unique\n"
		" 3. The source is the same as the destination\n"
		" 4. The source and destination are not connected\n"
		"    directly by an ATM network\n";

	/** This function writes a log indicating	**/
	/** that the source and destination of a PVX**/
	/** entry are invalid						**/
	FIN (oms_atm_pvx_invalid_src_dest_log_write ());

	/* If no error has been specified, use the	*/
	/* default error message.					*/
	if (OPC_NIL == error_str)
		{
		error_str = default_error_str;
		}

	/* Write the notification log */
	op_prg_log_entry_write (oms_atm_pvc_log_handle,
		"ERROR(S):\n"
		" The following PVX Configuration is invalid\n"
		" PVX Object Id: %d\n"
		" Source Node Name: %s\n"
		" Destination Node Name: %s\n"
		"\n"
		"REASON(S):\n"
		"%s"
		"\n"
		"SUGGESTION(S):\n"
		" 1. Ensure that there is only one device with\n"
		"    the above name in the ENTIRE NETWORK\n"
		"    This includes all possible subnets also\n"
		"    Use the \"Find\" feature and locate all\n"
		"    nodes that have the above names\n"
		" 2. You cannot setup a PVX from a node to itself\n"
		"    The source and destination should be different\n"
		" 3. Look for other log messages indicating\n"
		"    if there is a non-ATM protocol that has\n"
		"    been detected. This will result in a mismatch\n"
		"    of IP network addresses. Ensure that both devices\n"
		"    are connected directly via ATM\n"
		"\n"
		"NOTE(S)\n"
		" 1. This PVX entry is BEING IGNORED\n"
		" 2. The device will attempt to setup an SVC\n"
		"    if it cannot locate a PVX to the destination\n"
		"    The application results will be normal\n"
		" 3. Background routed traffic cannot traverse\n"
		"    an SVC and will be dropped\n"
		"\n",
		pvx_id,
		source_node_name,
		dest_node_name,
		error_str);

	FOUT;
	}

void
oms_atm_pvc_invalid_num_fields_log_write (int num_fields, int expected_num_fields, int pvc_id)
	{
	/** This function issues a log message	**/
	/** indicating that the number of fields**/
	/** specified in the PVC configuration  **/
	/** file is invalid.					**/
	FIN (oms_atm_pvc_invalid_num_fields_log_write (<args>));

	/* Write the notification log */
	op_prg_log_entry_write (oms_atm_pvc_log_handle,
		"ERROR(S):\n"
		" Invalid number of fields in the SPVx entry\n"
		" specified.\n"
		" SPVx Entry Number: %d\n"
		" ...(The first entry start at zero)\n"
		" Number of fields counted: %d\n"
		" Number of fields expected: %d\n"
		"\n"
		"SUGGESTION(S)\n"
		" 1) Ensure that the number of fields specified\n"
		"    in the SPVx configuration file is %d\n"
		"    The description of each field and expected\n"
		"    value is specified in the comments of the\n"
		"    example SPVx configuration file\n"
		"    \"atm_spvx_config_example.gdf\"\n"
		"    Please read the above example file\n"
		"    and ensure that the SPVx entry is accurate\n"
		" 2) Also note that if you have an old file format\n"
		"    of 22 fields, you can run the converter program\n"
		"    provided in the <opnet_dir>/<release_dir>/models/std/atm\n"
		"    directory to convert the file to the new %d field format\n"
		"\n"
		"NOTE(S)\n"
		" 1. This SPVx entry is BEING IGNORED\n"
		" 2. The device will attempt to setup an SVC\n"
		"    if it cannot locate a SPVx to the destination\n"
		"    The application results will be normal\n"
		"\n",
		pvc_id, num_fields,	expected_num_fields, expected_num_fields, 
		expected_num_fields);

	FOUT;
	}

void
oms_atm_pvx_bad_no_nodes_log_write (int no_of_source_matches, int no_of_dest_matches,
	char* source_node_name, char* dest_node_name)
	{
	/** This function issues a log message	**/
	/** indicating that the number of nodes	**/
	/** located with a given source and		**/
	/** destination name is invalid			**/
	FIN (oms_atm_pvx_bad_no_nodes_log_write ());

	/* Write the notification log */
	op_prg_log_entry_write (oms_atm_pvc_log_handle,
		"WARNING(S):\n"
		" The following PVX entry is invalid:\n"
		" Source Node Name: %s\n"
		" Destination Node Name: %s\n"
		"\n"
		"REASON(S)\n"
		" The number of devices with the name\n"
		" \"%s\" is: %d\n"
		" The number of devices with the name\n"
		" \"%s\" is: %d\n"
		"\n"
		"SUGGESTION(S)\n"
		" There must be ONE AND ONLY ONE node with the\n"
		" the above name(s) and this name MUST be\n"
		" UNIQUE across the entire network\n"
		"\n"
		" If you have nodes in the top subnet whose\n"
		" names coincide with nodes within other subnets\n"
		" ensure that you place the nodes in the top\n"
		" subnet within a new subnet and use the\n"
		" the full hierarchical name in all cases\n"
		" For example, subnet_0.my_device\n"
		"\n"
		" Subsequent logs may indicate that this\n"
		" PVX entry is being ignored\n"
		"\n",
		source_node_name,
		dest_node_name,
		source_node_name,
		no_of_source_matches,
		dest_node_name,
		no_of_dest_matches);

	FOUT;
	}

void
oms_atm_pvc_locate_atm_addr_log_write (Objid node_id, int PRG_ARG_UNUSED(num_of_atm_layers))
	{
	char		node_name[OMSC_HNAME_MAX_LEN] = "Unknown";

	/** This function issues a log message	**/
	/** indicating that the number of pro-	**/
	/** -cesses registered as atm_layer is	**/
	/** not as expected and hence the ATM	**/
	/** layer address could not be obtained	**/
	FIN (oms_atm_pvc_locate_atm_addr_log_write ());

	/* Obtain the full node name given its object ID */
	oms_tan_hname_get (node_id, node_name);

	/* Write the notification log */
	op_prg_log_entry_write (oms_atm_pvc_log_handle,
		"ERROR(S):\n"
		" Attempt to locate the ATM address within\n"
		" the node \"%s\" failed\n"
		"\n"
		"REASON(S):\n"
		" 1. Ensure that this device is running\n"
		"    the ATM protocol and has a valid\n"
		"    ATM address. This address is specified\n"
		"    as an attribute on this device\n"
		" 2. If there is a valid ATM address on\n"
		"    this device, it may be possible that\n"
		"    registration of this address is not\n"
		"    complete\n"
		"\n"
		"SUGGESTION(S)\n"
		" 1. Ensure that this device is running\n"
		"    the ATM protocol and has a valid\n"
		"    ATM address specified\n"
		"    Note that the ATM address attribute\n"
		"    may not be visible and you may have\n"
		"    select the advanced version of this device\n"
		"    to view this attribute\n"
		" 2. Set the PVC Configuration Start Time\n"
		"    to a higher value (at least 5.0 seconds)\n"
		"\n",
		node_name);

	FOUT;
	}

void
oms_atm_pvx_invalid_src_node ()
	{
	/** This function issues a log message	**/
	/** indicating that the source node		**/
	/** object ID obtained was invalid		**/
	FIN (oms_atm_pvx_invalid_src_node ());

	/* Write the notification log */
	op_prg_log_entry_write (oms_atm_pvc_log_handle,
		"ERROR(S):\n"
		" Unable to wakeup source device in order to\n"
		" perform PVX setup\n"
		"\n"
		"REASON(S):\n"
		" There may be an invalid entry in the\n"
		" PVX configuration table\n"
		"\n"
		"SUGGESTION(S):\n"
		" Verify other log messages indicating\n"
		" an invalid PVX configuration entry.\n"
		" 1. Ensure that the PVX is from the\n"
		" source to the destination and not backwards\n"
		" 2. Ensure that the names of the source\n"
		" and destination devices is accurate\n"
		" 3. Ensure that the source and destination\n"
		" are unique\n"
		" 4. It is possible that the source and\n"
		" destination devices are of different\n"
		" types and cannot talk to each other.\n"
		" For example a LANE workstation cannot\n"
		" talk to a non-LANE server and viceversa\n"
		" Ensure that the client and servers are of\n"
		" the same types and if you have a mixed network,\n"
		" ensure that the correct client selects the\n"
		" correct server.\n"
		" 5. Look for other log messages indicating\n"
		" invalid PVX configurations. Note that there\n"
		" may not be other messages if you have a\n"
		" source attempting to talk to a destination\n"
		" that it cannot reach as explained in point (4)\n"
		"\n");

	FOUT;
	}

void
oms_atm_pvx_not_connected_log_write (Objid src_id, Objid dest_id)
	{
	char		src_node_name[OMSC_HNAME_MAX_LEN] = "Unknown";
	char		dest_node_name[OMSC_HNAME_MAX_LEN] = "Unknown";

	/** This function issues a log message	**/
	/** indicating that the source or dest	**/
	/** nodes are not connected at all		**/
	FIN (oms_atm_pvx_not_connected_log_write ());

	/* Obtain the full node name given its object ID */
	oms_tan_hname_get (src_id, src_node_name);
	oms_tan_hname_get (dest_id, dest_node_name);

	/* Write the notification log */
	op_prg_log_entry_write (oms_atm_pvc_log_handle,
		"ERROR(S):\n"
		" The source or destination node have\n"
		" not been connected. However a PVX\n"
		" has been configured for this node\n"
		" Source Node: %s\n"
		" Destination Node: %s\n"
		"SUGGESTION(S):\n"
		" Ensure that these nodes are connected\n"
		" to the network. Additionally, a PVX\n"
		" requires ATM from source to destination\n"
		" Ensure that the source and destination\n"
		" are connected directly via ATM i.e they\n"
		" should not be connected via an IP backbond\n"
		"\n",
		src_node_name,
		dest_node_name);

	FOUT;
	}

void
oms_atm_pvx_no_network_address_match_log_write (Objid src_id, Objid dest_id)
	{
	char		src_node_name[OMSC_HNAME_MAX_LEN] = "Unknown";
	char		dest_node_name[OMSC_HNAME_MAX_LEN] = "Unknown";

	/** This function issues a log message	**/
	/** indicating that there is no address	**/
	/** match between the source and dest.	**/
	FIN (oms_atm_pvx_no_network_address_match_log_write ());

	/* Obtain the full node name given its object ID */
	oms_tan_hname_get (src_id, src_node_name);
	oms_tan_hname_get (dest_id, dest_node_name);

	/* Write the notification log */
	op_prg_log_entry_write (oms_atm_pvc_log_handle,
		"ERROR(S):\n"
		" There is no match in network addresses\n"
		" between the source and destination nodes\n"
		" Source Node: %s\n"
		" Destination Node: %s\n"
		"\n"
		" The PVX configuration for the above nodes\n"
		" will be subsequently ignored\n"
		"\n"
		"REASON(S):\n"
		" A PVX can be setup only if there is a direct\n"
		" ATM network between the source and destination\n"
		" i.e the two interfaces are on the same IP\n"
		" network. If there is an IP backbone or a router\n"
		" between these nodes, a PVX cannot be setup\n"
		"\n"
		"SUGGESTION(S):\n"
		" Ensure that there is a direct ATM path from\n"
		" the source to the destination. Ensure that\n"
		" there is no router or non-ATM protocol\n"
		" that the PVX must go over, in which case, the\n"
		" setup will fail\n"
		"\n",
		src_node_name,
		dest_node_name);

	FOUT;
	}

void
oms_atm_pvx_address_translation_failed (Objid node_id, char* node_ip_addr)
	{
	char		node_name[OMSC_HNAME_MAX_LEN] = "Unknown";

	/** This function issues a log message	**/
	/** indicating that address translation	**/
	/** has failed							**/
	FIN (oms_atm_pvx_address_translation_failed ());

	/* Obtain the full node name given its object ID */
	oms_tan_hname_get (node_id, node_name);

	/* Write the notification log */
	op_prg_log_entry_write (oms_atm_pvc_log_handle,
		"ERROR(S):\n"
		" Attempt to find the ATM address given the IP\n"
		" address for the source and destination nodes\n"
		" failed\n"
		" Node Name: %s\n"
		" Node IP Address: %s\n"
		"\n"
		"REASON(S):\n"
		" The address translation table was not built\n"
		" or does not exist\n"
		"\n"
		"SUGGESTION(S):\n"
		" Ensure that the routers to which PVXs\n"
		" have been configured have valid IP addresses\n"
		"\n",
		node_name,
		node_ip_addr);
	
	FOUT;
	}

void
oms_atm_pvx_invalid_native_atm_source_log_write (Objid src_id, int no_sources)
	{
	char		src_node_name[OMSC_HNAME_MAX_LEN] = "Unknown";

	/** This function indicates that an invalid	**/
	/** number of native ATM sources has been	**/
	/** located within a node					**/
	FIN (oms_atm_pvx_invalid_native_atm_source_log_write ());

	/* Obtain the full node name given its object ID */
	oms_tan_hname_get (src_id, src_node_name);

	/* Write the notification log */
	op_prg_log_entry_write (oms_atm_pvc_log_handle,
		"WARNING(S):\n"
		" An invalid number (%d) native ATM sources\n"
		" has been located within one device\n"
		" Device Name: %s\n"
		"\n"
		"EFFECT(S):\n"
		" The request to configure a PVX from\n"
		" this source node will be ignore since\n"
		" it is not clear which native source\n"
		" has requested a PVX\n"
		"\n"
		"SUGGESTION(S):\n"
		" Do not configure PVXs from a device\n"
		" that has more than one native ATM source\n"
		" This configuration is presently not supported\n"
		"\n"
		"NOTE(S):\n"
		" This PVX configuration will be ignored\n"
		"\n",
		no_sources,
		src_node_name);

	FOUT;
	}

void
oms_atm_pvx_no_pvx_support_in_tpal_log_write (Objid src_id)
	{
	char		src_node_name[OMSC_HNAME_MAX_LEN] = "Unknown";

	/** This function indicates that an invalid	**/
	/** number of TPAL modules has been			**/
	/** located within a node					**/
	FIN (oms_atm_pvx_no_pvx_support_in_tpal_log_write ());

	/* Obtain the full node name given its object ID */
	oms_tan_hname_get (src_id, src_node_name);

	/* Write the notification log */
	op_prg_log_entry_write (oms_atm_pvc_log_handle,
		"WARNING(S):\n"
		" PVC configuration is currently NOT supported\n"
		" from devices that are running GNA over TPAL\n"
		" over ATM. Example devices that do not support\n"
		" PVX configuration are:\n"
		" atm_uni_client\n"
		" atm_uni_server\n"
		"\n"
		"EFFECT(S):\n"
		" The request to configure a PVX from this\n"
		" device will be ignored. An SVC will be\n"
		" used instead\n"
		"\n"
		"SUGGESTION(S):\n"
		" IF PVXs are required, use any device running\n"
		" IP (atm_wkstn, atm_server) or using a native\n"
		" ATM source (atm_uni_src, atm_uni_dest) or\n"
		" any device running LANE over ATM\n"
		"\n"
		" If you have to use this device, set the session\n"
		" duration to a value larger than the simulation\n"
		" runtime so that the SVC behaves like a PVX\n"
		"\n"
		"NOTE(S):\n"
		" This PVX configuration is being ignored\n"
		"\n",
		src_node_name);

	FOUT;
	}

void
oms_atm_pvx_duplicate_src_dest_log_write (char* source_node_name, char* dest_node_name, int pvx_id)
	{
	/** This function issues a log message	**/
	/** indicating that the source and dest	**/
	/** entry are duplicate					**/
	FIN (oms_atm_pvx_duplicate_src_dest_log_write ());

	/* Write the notification log */
	op_prg_log_entry_write (oms_atm_pvc_log_handle,
		"ERROR(S):\n"
		" The following PVX Configuration is duplicate\n"
		" PVX Entry Number: %d\n"
		" ...(The first entry start at zero)\n"
		" Source Node Name: %s\n"
		" Destination Node Name: %s\n"
		"\n"
		"REASON(S):\n"
		" There is another entry existing for the\n"
		" same source destination combination\n"
		"\n"
		"SUGGESTION(S):\n"
		" Ensure that there are no duplicate PVX\n"
		" entries for a given combination of\n"
		" source and destination nodes\n"
		"\n"
		"NOTE(S):\n"
		" 1. This PVX entry is BEING IGNORED\n"
		" 2. The device will attempt to setup an SVC\n"
		"    if it cannot locate a PVX to the destination\n"
		"    The application results will be normal\n"
		"\n",
		pvx_id,
		source_node_name,
		dest_node_name);

	FOUT;
	}

void
oms_atm_pvx_sorted_list_log_write (AmsT_PVX_Desc* pvx_sort_ptr, Boolean flag)
	{
	char			pvx_desc_msg_str [OMSC_PVX_DESC_MAX_LEN];
	static char*	message_buffer = OPC_NIL;
	static int		msg_buffer_len = 0;
	char *			tmp_str = OPC_NIL;

	/** This function issues a log message **/
	/** indicating the sequence of the	   **/
	/** connections been called for setup  **/
	/** When flag is true, we print each   **/
	/** SPVx connection to a temp string   **/
	/** When flag is false, we print all   **/
	/** to the simulation log			   **/
	FIN (oms_atm_pvx_sorted_list_log_write (<args>));
	
	if (OPC_NIL == message_buffer)
		{
		message_buffer = (char*) op_prg_mem_alloc (50 * OMSC_PVX_DESC_MAX_LEN);
		msg_buffer_len = 50 * OMSC_PVX_DESC_MAX_LEN;
		}
	
	if (flag)
		{
		/* Check if there is enough space to store another SPVX. If not, increment the length of the buffer.*/
		if ((msg_buffer_len - strlen(message_buffer)) <= OMSC_PVX_DESC_MAX_LEN)
			{
			/* Increase the memory for the message buffer	*/
			tmp_str = (char*) op_prg_mem_alloc (msg_buffer_len + OMSC_ATM_MSG_BFR_INCREMENT);
			strcpy (tmp_str, message_buffer);
			
			/* Destroy the old buffer 	*/
			op_prg_mem_free (message_buffer);
	
			msg_buffer_len += OMSC_ATM_MSG_BFR_INCREMENT;
			
			message_buffer = tmp_str;
			}
		
		/* Append the SPVx information	*/
		/* to a temporary string		*/
		strcat (message_buffer,"\n");
		
		if (pvx_sort_ptr->pvx_traffic_contract_ptr->connection_name != OPC_NIL && 
			strlen(pvx_sort_ptr->pvx_traffic_contract_ptr->connection_name)>0)
			{
			sprintf (pvx_desc_msg_str,"%-15s\t\t",pvx_sort_ptr->pvx_traffic_contract_ptr->connection_name);
			}
		else
			{
			strcpy (pvx_desc_msg_str, "N/A            \t\t");					   
			}
		
		strcat (message_buffer,pvx_desc_msg_str);
		sprintf (pvx_desc_msg_str,"%-f\t",pvx_sort_ptr->pvx_start_time);
		strcat (message_buffer,pvx_desc_msg_str);
		sprintf (pvx_desc_msg_str,"%d\t\t\t",pvx_sort_ptr->pvx_connection_weight);
		strcat (message_buffer,pvx_desc_msg_str);
					
		/* Print out SPVX Type		*/
		if (pvx_sort_ptr->spvx_type == 0)
			{
			strcpy (pvx_desc_msg_str,"SPVC\t\t");
			strcat (message_buffer,pvx_desc_msg_str);
			}
		else 
			{
			strcpy (pvx_desc_msg_str,"SPVP\t\t");
			strcat (message_buffer,pvx_desc_msg_str);
			}
					
		/* This switch is used to print the QoS type and bandwidth	*/
		switch (pvx_sort_ptr->pvx_qos_class)
			{
			case 0:
				{
				strcpy (pvx_desc_msg_str,"CBR    \t\tPCR = ");
				strcat (message_buffer,pvx_desc_msg_str);
				sprintf (pvx_desc_msg_str,"%-1.6f",0.000384*pvx_sort_ptr->pvx_traffic_contract_ptr->calling_ctd.src_traf_desc.pcr);
				strcat (message_buffer,pvx_desc_msg_str);
				break;
				}
				
			case 1:
				{
				strcpy (pvx_desc_msg_str,"RT-VBR\t\tSCR = ");
				strcat (message_buffer,pvx_desc_msg_str);
				sprintf (pvx_desc_msg_str,"%-1.6f",0.000384*pvx_sort_ptr->pvx_traffic_contract_ptr->calling_ctd.src_traf_desc.scr);
				strcat (message_buffer,pvx_desc_msg_str);
				break;
				}
				
			case 2:
				{
				strcpy (pvx_desc_msg_str,"NRT-VBR\t\tSCR = ");
				strcat (message_buffer,pvx_desc_msg_str);
				sprintf (pvx_desc_msg_str,"%-1.6f",0.000384*pvx_sort_ptr->pvx_traffic_contract_ptr->calling_ctd.src_traf_desc.scr);
				strcat (message_buffer,pvx_desc_msg_str);
				break;
				}
				
			case 3:
				{
				strcpy (pvx_desc_msg_str,"ABR    \t\tMCR = ");
				strcat (message_buffer,pvx_desc_msg_str);
				sprintf (pvx_desc_msg_str,"%-1.6f",0.000384*pvx_sort_ptr->pvx_traffic_contract_ptr->calling_ctd.src_traf_desc.mcr);
				strcat (message_buffer,pvx_desc_msg_str);
				break;
				}
				
			case 4:
				{
				strcpy (pvx_desc_msg_str,"UBR    \t\t");
				strcat (message_buffer,pvx_desc_msg_str);
				strcpy (pvx_desc_msg_str,"N/A    \t\t");
				strcat (message_buffer,pvx_desc_msg_str);
				break;
				}
			
			default:
				{
				strcpy (pvx_desc_msg_str,"None   \t");
				strcat (message_buffer,pvx_desc_msg_str);
				strcpy (pvx_desc_msg_str,"N/A    \t\t");
				strcat (message_buffer,pvx_desc_msg_str);
				}
			} /* End of switch	*/
		} /* End of IF	*/
	else
		{
		/* Print all to simulation log	*/
		/*sprintf (s,"The Following sequence was used to provision\nSPVXes defined on the ATM_SPVx_Config node(s):\n\n\nConn.          \t\tTime\t\tConn.\t\tSPVx\t\tQoS\t\t\tReserved\nName           \t\t(Sec.)\t\tWeight\t\tType\t\tClass\t\tBW(Mbps)\n=========================================================================================");
		strcat (s,sum);*/
		op_prg_log_entry_write (oms_atm_pvc_log_handle, 
			"The Following sequence was used to provision\nSPVXes defined on the ATM_SPVx_Config node(s):\n\n\nConn.          \t\tTime\t\tConn.\t\tSPVx\t\tQoS\t\t\tReserved\nName           \t\t(Sec.)\t\tWeight\t\tType\t\tClass\t\tBW(Mbps)\n=========================================================================================%s",
			message_buffer);
		}
	
	FOUT;
	}


void
oms_atm_pvx_invalid_num_crkt_fields_log_write (int num_fields, int expected_num_fields, int pvx_id)
	{
	/** This function issues a log message	**/
	/** indicating that the number of fields**/
	/** specified in the PVX configuration  **/
	/** file is invalid.					**/
	FIN (oms_atm_pvx_invalid_num_crkt_fields_log_write ());

	/* Write the notification log */
	op_prg_log_entry_write (oms_atm_pvc_log_handle,
		"ERROR(S):\n"
		" Invalid number of fields in the PVX entry\n"
		" specified.\n"
		" PVX Entry Number: %d\n"
		" ...(The first entry start at zero)\n"
		" Number of fields counted: %d\n"
		" Number of fields expected: %d\n"
		"\n"
		"SUGGESTION(S)\n"
		" Ensure that the number of fields specified\n"
		" for the General PVX Description in the	\n"
		" PVX configuration file is %d\n"
		" The description of each field and expected\n"
		" value is specified in the comments of the\n"
		" example PVX configuration file\n"
		" \"atm_pvx_config.gdf\"\n"
		" Please read the above example file\n"
		" and ensure that the PVX entry is accurate\n"
		"\n"
		"NOTE(S)\n"
		" 1. This PVX entry is BEING IGNORED\n"
		" 2. The device will attempt to setup an SVC\n"
		"    if it cannot locate a PVX to the destination\n"
		"    The application results will be normal\n"
		"\n",
		pvx_id,
		num_fields,
		expected_num_fields,
		expected_num_fields);

	FOUT;
	}

void
oms_atm_pvx_invalid_num_hop_fields_log_write (int num_fields, int expected_num_fields, char* pvx_name_str, int hop_id)
	{
	/** This function issues a log message	**/
	/** indicating that the number of fields**/
	/** specified in the hop description in	**/
	/** PVX configuration file is invalid.	**/
	FIN (oms_atm_pvx_invalid_num_hop_fields_log_write ());

	/* Write the notification log */
	op_prg_log_entry_write (oms_atm_pvc_log_handle,
		"ERROR(S):\n"
		" Invalid number of fields in the hop description\n"
		" for PVX entry specified.\n"
		" PVX: %s\n"
		" Hop Entry Number: %d\n"
		" ...(The first entry start at zero)\n"
		" Number of fields counted: %d\n"
		" Number of fields expected: %d\n"
		"\n"
		"SUGGESTION(S)\n"
		" Ensure that the number of fields specified\n"
		" for the PVX Hop Description in the\n"
		" PVX configuration file is %d\n"
		" The description of each field and expected\n"
		" value is specified in the comments of the\n"
		" example PVX configuration file\n"
		" \"atm_pvx_config.gdf\"\n"
		" Please read the above example file\n"
		" and ensure that the PVX entry is accurate\n"
		"\n"
		"NOTE(S)\n"
		" 1. This PVX entry is BEING IGNORED\n"
		" 2. The device will attempt to setup an SVC\n"
		"    if it cannot locate a PVX to the destination\n"
		"    The application results will be normal\n"
		"\n",
		pvx_name_str,
		hop_id,
		num_fields,
		expected_num_fields,
		expected_num_fields);

	FOUT;
	}

void
oms_atm_pvx_missing_src_dest_log_write (char* pvx_name_str)
	{
	/** This function writes a log indicating	**/
	/** that the source and destination of a PVX**/
	/** entry were not specified				**/
	FIN (oms_atm_pvx_missing_src_dest_log_write ());

	/* Write the notification log */
	op_prg_log_entry_write (oms_atm_pvc_log_handle,
		"ERROR(S):\n"
		" The following PVX Configuration is invalid\n"
		" PVX: %s\n"
		"\n"
		"REASON(S):\n"
		" The source/destination is not specified\n"
		"\n"
		"SUGGESTION(S):\n"
		" Ensure that one source and one destination\n"
		" have been specified for the PVX Circuit.\n"
		"\n"
		"NOTE(S)\n"
		" 1. This PVX entry is BEING IGNORED\n"
		" 2. The device will attempt to setup an SVC\n"
		"    if it cannot locate a PVX to the destination\n"
		"    The application results will be normal\n"
		"\n",
		pvx_name_str);

	FOUT;
	}

void
oms_atm_hard_pvx_bad_node_log_write (char* pvx_name_str, char* node_name)
	{
	/** This function issues a log message	**/
	/** indicating that the number of nodes	**/
	/** located with a given name is invalid**/
	FIN (oms_atm_hard_pvx_bad_node_log_write ());

	/* Write the notification log */
	op_prg_log_entry_write (oms_atm_pvc_log_handle,
		"ERROR(S):\n"
		" The following PVX Hop entry is invalid:\n"
		" PVX: %s\n"
		" Hop Node: %s\n"
		"\n"
		"REASON(S)\n"
		" 1. There is no device, or more than one\n"
		"    device with the name %s.\n"
		"\n"	
		" 2. This PVX entry is not mapped to an\n"
		"	 IP physical-interface or sub-interface.\n"
		"\n"
		"SUGGESTION(S)\n"
		" 1. There must be ONE AND ONLY ONE node with the\n"
		"    the above name and this name MUST be\n"
		"    UNIQUE across the entire network\n"
		"    If you have nodes in the top subnet whose\n"
		"    names coincide with nodes within other subnets\n"
		"    ensure that you place the nodes in the top\n"
		"    subnet within a new subnet and use the\n"
		"    the full hierarchical name in all cases\n"
		"    For example, subnet_0.my_device\n"
		"    Subsequent logs may indicate that this\n"
		"    PVX Hop entry is being ignored\n"
		"\n" 
		" 2. Hard PVX connections should be mapped to \n"
		"    an IP physical-interface or sub-interface.\n"
		"    Set the PVX name in the ATM layer-2 mapping\n"
		"    attribute of an interface.\n"
		"\n",
		pvx_name_str,
		node_name,
		node_name);

	FOUT;
	}

void
oms_atm_hard_pvx_bad_port_log_write (char* pvx_name_str, char* port_name, Boolean in_direction)
	{
	char		dir_string [9];
	
	/** This function issues a log message	**/
	/** indicating that the number of nodes	**/
	/** located with a given name is invalid**/
	FIN (oms_atm_hard_pvx_bad_port_log_write (pvx_name_str, port_name, in_direction));
	
	if (in_direction == OPC_TRUE)
		sprintf (dir_string, "Incoming");
	else
		sprintf (dir_string, "Outgoing");
		
	/* Write the notification log */
	op_prg_log_entry_write (oms_atm_pvc_log_handle,
		"ERROR(S):\n"
		" The following PVX is invalid at this node:\n"
		" PVX: %s\n"
		" %s Port: %s\n"
		"\n"
		"REASON(S)\n"
		" 1. The port is unassigned\n"
		" 2. The port is not valid\n"
		"\n"
		"SUGGESTION(S)\n"
		" Verify that the %s Port on has been\n"
		" assigned and is valid.\n"
		"\n"
		" Subsequent logs may indicate that this\n"
		" PVX Hop entry is being ignored\n"
		"\n",
		pvx_name_str,
		dir_string, port_name,
		dir_string);

	FOUT;
	}

void
oms_atm_pvx_vc_not_supported_vp (Objid src_id, AmsT_Hard_PVX_Desc* hard_pvx_ptr, Boolean rev_dir_flag)
	{
	char		src_node_name[OMSC_HNAME_MAX_LEN] = "Unknown";
	char		pvx_name [612];
	char		port_name [128];
	char		vpi_str [11];
	char		vci_str [11];

	/** This function indicates that the traffic	**/
	/** contract for a PVX cannot be supported at	**/
	/** the given node.								**/
	FIN (oms_atm_pvx_vc_not_supported_vp ());

	/* Obtain the full node name given its object ID */
	oms_tan_hname_get (src_id, src_node_name);

	/* Construct the PVX name & description string. */
	sprintf (pvx_name, "%s (%s)", hard_pvx_ptr->ckt_name_str, hard_pvx_ptr->ckt_desc_str);

	/* GLIU: Changing port num to port name.  Checking for unassigned vpi/vci */
	if (rev_dir_flag == OPC_FALSE)
		{
		/* Obtain incoming port, VPI, and VCI values */
		strcpy (port_name, hard_pvx_ptr->incmg_port_name);
		
		if (hard_pvx_ptr->incmg_vpi == OPC_INT_UNDEF)
			sprintf (vpi_str, "Unassigned");
		else
			sprintf (vpi_str, "%d", hard_pvx_ptr->incmg_vpi);
		
		if (hard_pvx_ptr->incmg_vci == OPC_INT_UNDEF)
			sprintf (vci_str, "Unassigned");
		else
			sprintf (vci_str, "%d", hard_pvx_ptr->incmg_vci);
		}
	else
		{
		/* Obtain outgoing port, VPI, and VCI values */
		strcpy (port_name, hard_pvx_ptr->outg_port_name);
		
		if (hard_pvx_ptr->outg_vpi == OPC_INT_UNDEF)
			sprintf (vpi_str, "Unassigned");
		else
			sprintf (vpi_str, "%d", hard_pvx_ptr->outg_vpi);
		
		if (hard_pvx_ptr->outg_vci == OPC_INT_UNDEF)
			sprintf (vci_str, "Unassigned");
		else
			sprintf (vci_str, "%d", hard_pvx_ptr->outg_vci);
		}

	/* Write the notification log */
	op_prg_log_entry_write (oms_atm_pvc_log_handle,
		"WARNING(S):\n"
		" The following PVX Configuration is invalid\n"
		" PVX: %s\n"
		" Hop Node Name: %s\n"
		" Port: %s\n"
		" VPI: %s\n"
		" VCI: %s\n"
		" The traffic contract cannot be met by this node.\n"
		"\n"
		"EFFECT(S):\n"
		" The request to configure a PVX from this\n"
		" device will be ignored.  Any packets\n"
		" arriving will be discarded.\n"
		"\n"
		"SUGGESTION(S):\n"
		" See Call Admission error above for\n"
		" Traffic Contract and QoS details.\n"
		"\n"
		"NOTE(S):\n"
		" This hop in the PVX configuration is being ignored\n"
		"\n",
		pvx_name,
		src_node_name,
		port_name,
		vpi_str,
		vci_str);

	FOUT;
	}


void
oms_atm_soft_pvx_invalid_src_dest_log_write(const char* spvx_name, const char* error_str)
	{
	/* Writes a log indicating that   */
	/* the source or destination of   */
	/* a soft VC cannot be determined.*/
	const char*		default_error_str = 
		" 1. There is no such source or destination\n"
		" 2. The source/destination names are not unique\n"
		" 3. The source is the same as the destination\n"
		" 4. The source and destination are not connected\n"
		"    directly by an ATM network\n";

	FIN (oms_atm_soft_pvx_invalid_src_dest_log_write()); 

	/* If no valid error message is provided,	*/
	/* Create a default one.					*/
	if (OPC_NIL == error_str)
		{
		error_str = default_error_str;
		}
	
	op_prg_log_entry_write (oms_atm_pvc_log_handle, 
		"ERROR(S):\n"
		" The SPVX \"%s\" is invalid.\n"
		"\n"
		"POSSIBLE CAUSE(S):\n"
		"%s"
		"\n\n"
		"SUGGESTION(S):\n"
		" (1) Ensure that the source and the destination are connected\n"
		"     to a single ATM network. \n"
		" (2) If you want the SPVX to carry traffic between two specific \n"
		"     (sub)interfaces on the two nodes, then configure the SPVX \n"
		"     name in the layer-2 mapping of (sub)interfaces on the source \n"		
		"     and the destination. \n",
		spvx_name, error_str); 
	
	
	FOUT; 
	}

void
oms_atm_hard_pvx_invalid_src_dest_log_write (char* source_node_name,
	char* dest_node_name, char* pvx_name, const char* error_str)
	{
	/** This function writes a log indicating	**/
	/** that the source and destination of a PVX**/
	/** entry are invalid						**/
	const char*		default_error_str = 
		" 1. There is no such source or destination\n"
		" 2. The source/destination names are not unique\n"
		" 3. The source is the same as the destination\n"
		" 4. The source and destination are not connected\n"
		"    directly by an ATM network\n";

	FIN (oms_atm_hard_pvx_invalid_src_dest_log_write ());

	/* If no valid error message is provided,	*/
	/* Create a default one.					*/
	if (OPC_NIL == error_str)
		{
		error_str = default_error_str;
		}
	
	/* Write the notification log */
	op_prg_log_entry_write (oms_atm_pvc_log_handle,
		"ERROR(S):\n"
		" The following PVX Configuration is invalid\n"
		" PVX: %s\n"
		" Source Node Name: %s\n"
		" Destination Node Name: %s\n"
		"\n"
		"REASON(S):\n"
		"%s"	
		"\n"
		"SUGGESTION(S):\n"
		" 1. Ensure that the name of the source/destination\n"
		"    is accurate. Check for spelling mistakes\n"
	    " 2. Ensure that there is only one device with\n"
		"    the above name in the ENTIRE NETWORK.\n"
		"    This includes all possible subnets also\n"
		"    Use the \"Find\" feature and locate all\n"
		"    nodes that have the above names.\n"
		" 3. You cannot setup a PVX from a node to itself\n"
		"    The source and destination should be different.\n"
		" 4. Look for other log messages indicating\n"
		"    if there is a non-ATM protocol that has\n"
		"    been detected. This will result in a mismatch\n"
		"    of IP network addresses. Ensure that both devices\n"
		"    are connected directly via ATM.\n"
		" 5. If source/destination are IP nodes, ensure that\n"
		"    their interfaces/sub-interfaces connecting to PVX\n" 
		"    end-points are in the same IP network.\n"
		" 6. If the source is an IP node and the destination is\n"
		"	 not an IP node (or vice versa), configure layer 2\n"
		"	 mapping on the IP node to bind this VC to an interface\n"
		"	 on the IP node.\n"	
		"\n"
		"NOTE(S)\n"
		" 1. This PVX entry is BEING IGNORED.\n"
		" 2. The device will attempt to setup an SVC\n"
		"    if it cannot locate a PVX to the destination\n"
		"    The application results will be normal.\n"
		"\n",
		pvx_name, 
		source_node_name,
		dest_node_name, error_str);

	FOUT;
	}

void
oms_atm_hard_pvx_duplicate_src_dest_log_write (char* pvx_name)
	{
	/** This function issues a log message	**/
	/** indicating that the source and dest	**/
	/** entry are duplicate					**/
	FIN (oms_atm_pvx_duplicate_src_dest_log_write ());

	/* Write the notification log */
	op_prg_log_entry_write (oms_atm_pvc_log_handle,
		"ERROR(S):\n"
		" The following PVX Configuration is duplicate\n"
		" PVX: %s\n"
		"\n"
		"REASON(S):\n"
		" There are multiple Origin and/or Termination\n"
		" nodes specified for the PVX Circuit\n"
		"\n"
		"SUGGESTION(S):\n"
		" Ensure that there are is only one Origin\n"
		" and one Termination for the given PVX\n"
		"\n"
		"NOTE(S):\n"
		" 1. This PVX entry is BEING IGNORED\n"
		" 2. The device will attempt to setup an SVC\n"
		"    if it cannot locate a PVX to the destination\n"
		"    The application results will be normal\n"
		"\n",
		pvx_name);

	FOUT;
	}

void			
oms_atm_pref_route_invalid_node_log_write (char* node_name)
	{
	/** This function issues a log message 	**/
	/** indicating that the preferred node 	**/
	/** in a preferred DTL configuration	**/
	/** is invalid							**/
	FIN (oms_atm_pref_route_invalid_node_log_write (node_name))
	
	/* Write the notification log */
	op_prg_log_entry_write (oms_atm_pvc_log_handle,
		"ERROR(S):\n"
		" The following Preferred DTL node is invalid \n"
		" Node name: %s\n"
		"\n"
		"SUGGESTION(S):\n"
		" Ensure that the node exists\n"
		"\n",
		node_name);
	
	FOUT;
	}


void
oms_atm_pvc_number_of_vc_routed_log_write (int calls_attempted, int calls_rejected)
	{
	int			calls_accepted = 0;
	
	/** This function prints the log of the 	**/
	/** total number of calls routed			**/
	FIN (oms_atm_pvc_number_of_vc_routed_log_write (<args>));
	
	/* Total calls accepted	*/
	calls_accepted = calls_attempted - calls_rejected;
	
	/* Write the notification log */
	op_prg_log_entry_write (oms_atm_results_log_handle,
		"RESULT(S):\n"
		" Routed %d out of %d calls \n"
		"\n"
		"NOTE(S):\n"
		" To look at the routed connections, \n"
		" open the GDF file :\n"
		" <project_name>-<scenario_name>-atm_vc_routed_connections.gdf\n"
		"\n"
		" To look at the unrouted connections \n"
		" open the GDF file :\n"
		" <project_name>-<scenario_name>-atm_vc_unrouted_connections.gdf\n"
		"\n",
		calls_accepted, calls_attempted);
	
	FOUT;
	}
