/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/ip/ip_ot_support.ex.c (81365 bytes, 2232 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/** IP Model Suite support package to  **/
/** write Object Table (OT) reports    **/

/****************************************/
/*		Copyright (c) 1987-2008		*/
/*      by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/


/** Include directives.			**/
#include <opnet.h>
#include <string.h>
#include <ip_addr_v4.h>
#include <ip_rte_v4.h>
#include <ip_rte_table_v4.h>
#include <nato.h>
#include <oms_tan.h>
#include <ip_notif_log_support.h>
#include <ip_cmn_rte_table.h>
#include <ip_rte_map_support.h>
#include <ip_acl_support.h>
#include <ip_sim_attr_cache.h>
#include <ip_rte_support.h>
#include <ip_ot_support.h>
#include <oms_ot_support.h>
#include <oma_ot.h>
#include <bgp.h>
#include <ip_vrf_table.h>
#include <oms_sim_attr_cache.h>
#include <oms_string_support.h>
#include <oms_rr.h>

/* ---- Local Functions ------ */
#if defined (__cplusplus)
extern "C" {
#endif

/* These arrays hold the names of the different columns					*/
/* in the respective table. The arrays will be used for column names	*/
/* while creating the templates, and will also be used as column tags	*/
/* while wrting into the tables											*/



static const char*					cmn_rte_columns_name_array [] 	= 
		{"Destination",					"Source Protocol", 				"Route Preference", 
		"Metric",						"Next Hop Address", 			"Next Hop Node", 	
		"Outgoing Interface",			"Outgoing LSP",					"Insertion Time (secs)"};  	

static const char* 					cmn_rte_columns_tag_array []	=
		{"DestAddr", 					"SrcProto",						"AdminDist",
		"RouteMetric",					"NextHopAddr",					"NextHopNode",					
		"OutgoingIfc",					"NextHopLsp",					"InsertTime"};			

typedef enum 
	{IpC_Cmn_Rte_Dest_Address = 0, 		IpC_Cmn_Rte_Src_Protocol,		IpC_Cmn_Rte_Route_Pref,
	 IpC_Cmn_Rte_Route_Metric,			IpC_Cmn_Rte_Next_Hop_Addr,		IpC_Cmn_Rte_Next_Hop_Node_Name,
	 IpC_Cmn_Rte_Outgoing_Intf,			IpC_Cmn_Rte_Outgoing_LSP,		IpC_Cmn_Rte_Insertion_Time,
	 IpC_Cmn_Rte_Num_Columns /* should remain as last entry 			*/	
	} IpT_Cmn_Rte_Table_Column_Index;

/* ICMP Route : Any changes to this array should be reflected in		*/
/* the global enum, following the array									*/
static const char*	icmp_columns_name_array [] 		= 
	{"IP Address",						"Hop Delay", 					"Node Name", 
	 "MPLS Label", 						"MPLS EXP"};

typedef enum 
	{IpC_Icmp_Ip_Addr = 0, 		 		IpC_Icmp_Hop_Delay,		 		IpC_Icmp_Node_Name,
	 IpC_Icmp_Mpls_Label,				IpC_Icmp_Mpls_Exp,				IpC_Icmp_Num_Columns /* should remain as last entry */	
	} IpT_Icmp_Table_Column_Index;

/* Demand Table : Any changes to this array should be reflected in		*/
/* the global enum, following the array									*/
static const char*	demand_performance_columns_name_array [] 	= 
	{"Demand Name",						"Status", 						"Element", 
	 "Split (%)", 						"Forwarding Packet Delay",		"Protocol Stack",
	 "Routing Protocol", 				"Metric"};

typedef enum 
	{IpC_Demand_Name = 0, 		 		IpC_Demand_Status,		 		IpC_Demand_Element,
	 IpC_Demand_Split_Percent,			IpC_Demand_Fwd_Pkt_Delay,		Ipc_Demand_Prot_Stack,
	 Ipc_Demand_Routing_Prot,			Ipc_Demand_Metric,				IpC_Demand_Num_Columns /* should remain as last entry */	
	 } IpT_Demand_Table_Column_Index;

static void ip_ot_cmn_rte_table_write (IpT_Rte_Module_Data* ip_module_data_ptr, IpT_Cmn_Rte_Table* route_table, OmaT_Ot_Table* ot_cmn_rte_table, InetT_Addr_Family addr_family);
static void ip_ot_cmn_rte_table_entry_write (IpT_Cmn_Rte_Table_Entry* route_entry, OmaT_Ot_Table* ot_cmn_rte_table, IpT_Rte_Module_Data* iprmd_ptr);
static void ip_ot_cmn_rte_table_gtwy_of_last_resort_write (IpT_Cmn_Rte_Table* route_table, OmaT_Ot_Table* ot_cmn_rte_table);
static void ip_ot_icmp_table_write (Packet* ip_dgram_pkptr, double response_time, InetT_Address dest_addr, OmaT_Ot_Table* ot_icmp_table);

/***** Global definitions and declarations for security related functions *****/

/* Global Variables */
static int					num_routable				= 0;
static int					num_unroutable				= 0;
static OmaT_Ot_Writer		*sec_ot_writer_ptr		= OPC_NIL;
static OmaT_Ot_Table    	*sec_ot_summary_table		= OPC_NIL;
static OmaT_Ot_Table 		*sec_ot_violations_table	= OPC_NIL;
static OmaT_Ot_Table 		*sec_ot_conformance_table	= OPC_NIL;

static Boolean				eos_scheduled 					= OPC_FALSE;
static int					ot_file_open_scheduled_counter 	= 0;

/* These arrays hold the names of the different columns					*/
/* in the respective table. The arrays will be used for column names	*/
/* while creating the templates, and will also be used as column tags	*/
/* while wrting into the tables											*/

/* Security Conf : Any changes to this array should be reflected in		*/
/* the global enum, following the array									*/
static const char*	security_conf_viol_columns_name_array [] 	= 
	{"Demand Name",						"Time", 						"Expected Behavior",
	 "Status",							"Description"};

typedef enum 
	{IpC_Sec_Conf_Dmd_Name = 0, 	 	IpC_Sec_Conf_Time,			 	IpC_Sec_Conf_Exp_Behavior,
	 IpC_Sec_Conf_Status,				IpC_Sec_Conf_Description, 		IpC_Sec_Conf_Num_Columns /* should remain as last entry */	
	} IpT_Sec_Conf_Table_Column_Index;

/* Security Life Cycle: Any changes to this array should be reflected in*/
/* the global enum, following the array									*/
static const char*	security_life_cycle_columns_name_array [] 	= 
	{"Node", 							"Interface/Link", 				"Action",
	 "Route Map/Filter"};

typedef enum 
	{IpC_Sec_Lc_Node = 0, 		 		IpC_Sec_Lc_Iface_Link,	 		IpC_Sec_Lc_Action,
	 IpC_Sec_Lc_RteMap_Filter,			IpC_Sec_Lc_Num_Columns /* should remain as last entry */	
	} IpT_Sec_Lc_Table_Column_Index;

static int			security_summary_columns_name_array_size = 2;
static const char*	security_summary_columns_name_array [] 	= {"Network Security Summary", 	" "};

static void ip_security_ot_demand_results_write (char* node_name, IpT_Tracer_Pkt_IP_Info* tracer_ip_info_ptr, Boolean routable, 
											Objid demand_id, char* filter_name, char* iface_name_str,
											List* rr_list_ptr);
	
static void ip_security_ot_demand_summary_write(void* dummy1, int dummy2);

static void ip_security_ot_file_create (OmaT_Ot_Template** ot_life_cycle_template_pptr);

static void ip_security_ot_demand_life_cycle_write (char* node_name, OmaT_Ot_Table* ot_life_cycle_table, List* ip_policy_action_lptr,
										List* rr_list_ptr);

static void ip_security_ot_demand_last_hop_write (List* ip_policy_action_lptr, 
													char* node_name, char* filter_name, 
													char* iface_name_str, Boolean routable);

static void ip_security_ot_policy_action_to_string_convert (IpT_Policy_Action policy_action, char* action_str);


static OmaT_Ot_Writer*	ip_security_ot_file_open ();
static OmaT_Ot_Template* ip_security_ot_template_create (const char* columns_name_array [], int array_size);
static void ip_security_ot_file_close_eos (void* PRG_ARG_UNUSED(data_ptr), int PRG_ARG_UNUSED(code));
static void ip_security_ot_file_close ();
static void ip_security_ot_file_open_count_increment ();
static Boolean ip_security_ot_file_open_count_decrement ();

/***************** End of Security related declarations+definitions **********/

static OmaT_Ot_Template 	*ot_cmn_rte_table_template	= OPC_NIL;

/***************** Start of Fwding Table Import related declarations+definitions **********/
static void					ip_cmn_rte_table_from_ot_parse (IpT_Rte_Module_Data* ip_rmd_ptr, OmaT_Ot_Table* ot_table_ptr);
static IpT_Rte_Proc_Id 		ip_cmn_rte_table_proc_id_from_string_get (char* src_routing_protocol);

/***************** End of Fwding Table Import related declarations+definitions **********/

	
#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* ---- Externally Callable Procedures ---- */
void
ip_ot_cmn_rte_table_export (IpT_Rte_Module_Data* ip_module_data_ptr,
	int PRG_ARG_UNUSED (code))
	{
	OmaT_Ot_Writer* 			ot_writer_ptr 				= OPC_NIL;
	OmaT_Ot_Table       		*ot_cmn_rte_table			= OPC_NIL;
	OmaT_Ot_Table_Type	    	table_type;
	char						table_name [512]			= "Unknown";
	
	FIN (ip_ot_cmn_rte_table_export (<args>));
	
	/* Check if we received the valid data								*/
	if (ip_module_data_ptr == OPC_NIL)
		FOUT;
	
	/* Get the OT file to write into									*/
	ot_writer_ptr =	Oms_Ot_File_Get ();
	
	/* If the OT writer couild not be obtained then exit the function	*/
	if (ot_writer_ptr == OPC_NIL)
		FOUT;
	
	/* If do not yet have the template then get the template for		*/
	/* this table														*/		
	
	if (ot_cmn_rte_table_template == OPC_NIL)
		ot_cmn_rte_table_template = Oms_Ot_Template_Create_Core (cmn_rte_columns_tag_array, cmn_rte_columns_name_array, IpC_Cmn_Rte_Num_Columns);
		
	/* Print out both IPv4 and IPv6 entries.							*/
	
	/* Unless the specified addr family is enabled on this node,	*/
	/* don't print anything.										*/
	if (ip_rte_node_ip_version_active (ip_module_data_ptr, InetC_Addr_Family_v4))
		{
		/* Create the table name for the IP Forwarding Table		*/
		/* If exporting at end of sim, use a special name.			*/
		if (op_sim_at_end())
			sprintf (table_name, "Performance.IP Forwarding Table at End of Simulation");
		else
			sprintf (table_name, "Performance.IP Forwarding Table at %d seconds", (int) op_sim_time ());
		
		/* Create the Common Route table for this node						*/
		table_type = OmaC_Table_Type_Site;
		ot_cmn_rte_table = Oma_Ot_Writer_Table_Add (ot_writer_ptr, table_type,
								"", ip_module_data_ptr->node_name, table_name, 
								ot_cmn_rte_table_template);
		
		/* Write out the common route table									*/
		ip_ot_cmn_rte_table_write (ip_module_data_ptr, ip_module_data_ptr->ip_route_table, ot_cmn_rte_table, InetC_Addr_Family_v4);
		
		/* Destroy the table												*/
		if (ot_cmn_rte_table != OPC_NIL)
			Oma_Ot_Table_Destroy (ot_cmn_rte_table);
		
		/* Re initilize the cmn rte table								*/
		ot_cmn_rte_table = OPC_NIL;
		}
	
	/* Unless the specified addr family is enabled on this node,	*/
	/* don't print anything.										*/
	if (ip_rte_node_ip_version_active (ip_module_data_ptr, InetC_Addr_Family_v6))
		{
		/* Create the table name for Demand life cycle						*/
		sprintf (table_name, "Performance.IPv6 Forwarding Table at %d seconds", (int) op_sim_time ());
		
		/* Create the Common Route table for this node						*/
		table_type = OmaC_Table_Type_Site;
		ot_cmn_rte_table = Oma_Ot_Writer_Table_Add (ot_writer_ptr, table_type,
								"", ip_module_data_ptr->node_name, table_name, 
								ot_cmn_rte_table_template);
		
		/* Write out the common route table									*/
		ip_ot_cmn_rte_table_write (ip_module_data_ptr, ip_module_data_ptr->ip_route_table, ot_cmn_rte_table, InetC_Addr_Family_v6); 
		
		/* Destroy the table												*/
		if (ot_cmn_rte_table != OPC_NIL)
			Oma_Ot_Table_Destroy (ot_cmn_rte_table);
		}
	
	FOUT;
	}

/* ---- Internally Callable Procedures ---- */
static void
ip_ot_cmn_rte_table_write (IpT_Rte_Module_Data* ip_module_data_ptr, IpT_Cmn_Rte_Table* route_table, OmaT_Ot_Table* ot_cmn_rte_table,
	InetT_Addr_Family addr_family)
	{
	IpT_Cmn_Rte_Table_Entry*	route_entry;
	int							i_th_entry;
	int							num_entries;
	const char*					proto_names[] = {"IPv4", "IPv6"};
	char						temp_str[128];
	
	/** Export routing table to a report **/
	FIN (ip_ot_cmn_rte_table_write (<args>));

	if ((ip_module_data_ptr == OPC_NIL) || (route_table == OPC_NIL))
		FOUT;
	
	/* Determine the number of entries in the common routing table.	*/
	num_entries = ip_cmn_rte_table_num_entries_get (route_table, addr_family);

	/* Write out column value 											*/
	if (num_entries == 0)
		{
		sprintf (temp_str, "There are zero entries in the %s route table", proto_names[addr_family]);
		
		Oma_Ot_Table_Cell_Value_Set (ot_cmn_rte_table, cmn_rte_columns_tag_array [0], temp_str);
		Oma_Ot_Table_Row_Write (ot_cmn_rte_table);
		}
	else
		{
		/* For IPv4, 0/0 routes are stored separately.		*/
		/* Print them out first to preserve the numeric order*/
		if (InetC_Addr_Family_v4 == addr_family)
			{
			/* If there are any 0/0 routes we need to write out the one with	*/
			/* the lowest admin distance.										*/
			route_entry = ip_cmn_rte_table_best_default_route_get (route_table);
		
			if (OPC_NIL != route_entry)
				ip_ot_cmn_rte_table_entry_write (route_entry, ot_cmn_rte_table, ip_module_data_ptr);
			}

		/* Loop over the route table for further processing */
		for (i_th_entry = 0; i_th_entry < num_entries; i_th_entry++)
			{
			/* Access the i'th entry in the route table.    */
			route_entry = ip_cmn_rte_table_access (route_table, i_th_entry, addr_family);
			
			/* Make sure the entry is not hidden (e.g. alt interfaces on dual MSFC devices).	*/
			if (!ip_cmn_rte_table_entry_dont_display_flag_is_set (route_entry))
				ip_ot_cmn_rte_table_entry_write (route_entry, ot_cmn_rte_table, ip_module_data_ptr);
			}

		/* For IPv4, 0/0 routes are stored separately.		*/
		if (InetC_Addr_Family_v4 == addr_family)
			{
			/* Print out the gateway of last resort information also.			*/
			ip_ot_cmn_rte_table_gtwy_of_last_resort_write (route_table, ot_cmn_rte_table);
			}
		}

	/* Write out a blank row											*/
	Oma_Ot_Table_Row_Write (ot_cmn_rte_table);
		
	FOUT;
	}

static void
ip_ot_cmn_rte_table_entry_write (IpT_Cmn_Rte_Table_Entry* route_entry, OmaT_Ot_Table* ot_cmn_rte_table,
	IpT_Rte_Module_Data* iprmd_ptr)
	{
    char						dest_addr_cidr_str [INETC_ADDR_RANGE_STR_LEN + 1];
    char						next_hop [INETC_ADDR_STR_LEN];
    char						rte_protocol [256];
    int							i_th_rte, num_routes;
	char						temp_string [1000];
	IpT_Next_Hop_Entry*			next_hop_ptr;
	char						unresolved_intf_name [512]	= "Unresolved";
	const char*					intf_name;
    char						next_hop_name [OMSC_HNAME_MAX_LEN] = "Unresolved";
	int							max_int = (int) 0xFFFFFFFFU;
	OmaT_Ot_Hot_Link*			next_hop_node_name_hl_ptr = OPC_NIL;

	/** Export an entry in the common route table to the ot table.		**/

	FIN (ip_ot_cmn_rte_table_entry_write ());

	/* Determine routing protocol for this entry.	*/
	ip_cmn_rte_proto_name_print (rte_protocol, route_entry->route_src_proto);

	/* Create temporary strings for printing destination-specific	*/
	/* information.													*/
	ip_cmn_rte_table_dest_prefix_print (dest_addr_cidr_str, route_entry->dest_prefix);
	
	/* If the route is being used as a candidate default, append a	*/
	/* '*' to the Destination address string.						*/
	if (ip_cmn_rte_table_entry_cand_default_flag_is_set (route_entry))
		{
		strcat (dest_addr_cidr_str, "*");
		}

	/* Number of next hops for this destination.					*/
	num_routes = op_prg_list_size (route_entry->next_hop_list);

	/* Loop thorugh the available routes.						*/
	for (i_th_rte = 0; i_th_rte < num_routes; i_th_rte++)
		{
		if (i_th_rte == 0)
			{
			/* If there are multiple next-hops, write dest-addr for	*/
			/* first next-hop only.									*/						
			Oma_Ot_Table_Cell_Value_Set (ot_cmn_rte_table, 
				cmn_rte_columns_tag_array [IpC_Cmn_Rte_Dest_Address], dest_addr_cidr_str);
			}
		else 
			{
			/* If there are multiple next-hops, write dest-addr for	*/
			/* first next-hop only.									*/						
			Oma_Ot_Table_Cell_Value_Set (ot_cmn_rte_table, 
				cmn_rte_columns_tag_array [IpC_Cmn_Rte_Dest_Address], " ");
			}

		/* Get the next-hop reference 							*/
		next_hop_ptr = (IpT_Next_Hop_Entry *) op_prg_list_access (route_entry->next_hop_list, i_th_rte);
		
		/* Initialize the next hop name 						*/
		strcpy (next_hop_name, "N/A");
		
		/* Find next-hop IP address based on output intf info.	*/
		if (next_hop_ptr->port_info.intf_tbl_index == IPC_INTF_TBL_INDEX_NULL0)
			strcpy (next_hop, "Null0");
		else if (next_hop_ptr->port_info.intf_tbl_index == IPC_INTF_TBL_INDEX_LSP)
			strcpy (next_hop, "LSP");
		else
			{
			/* Get string representation of next-hop IP address */
			inet_address_print (next_hop, next_hop_ptr->next_hop);
			}
			
		/* Make sure that the next hop is not invalid			*/
		if ((strcmp (next_hop, "Invalid") == 0) ||
			(strcmp (next_hop, "Invalid IP Address") == 0))
			{
			/* Next hop is invalid. write Unresolved in table	*/	
			strcpy (next_hop, "Unresolved");
			strcpy (next_hop_name, "Unresolved");
			}
		else if ((next_hop_ptr->port_info.intf_tbl_index != IPC_INTF_TBL_INDEX_LSP) &&
				 (next_hop_ptr->port_info.intf_tbl_index != IPC_INTF_TBL_INDEX_NULL0))
			{
			/* Translate address to node-name  					*/
			inet_address_to_hname (next_hop_ptr->next_hop, next_hop_name);					
			}
		if (op_prg_odb_ltrace_active ("vrf_debug"))
			printf ("%s - %s - %s - %f \n", dest_addr_cidr_str, next_hop_name, rte_protocol, next_hop_ptr->route_insert_time);
					 
		/* Write next-hop address and next-hop-node-name 		*/
		Oma_Ot_Table_Cell_Value_Set (ot_cmn_rte_table, cmn_rte_columns_tag_array [IpC_Cmn_Rte_Next_Hop_Addr], next_hop);
		Oma_Ot_Table_Cell_Value_Set (ot_cmn_rte_table, cmn_rte_columns_tag_array [IpC_Cmn_Rte_Next_Hop_Node_Name], next_hop_name);

		/* If next-hop-node-name is valid, create a hot-link	*/
		if (strcmp (next_hop_name, "N/A"))
			{
			/* Create and set hot-link to next-hop-node-name	*/	
			next_hop_node_name_hl_ptr = Oma_Ot_Hot_Link_Create ();					
			Oma_Ot_Hot_Link_Object_Set (next_hop_node_name_hl_ptr, next_hop_name);
			Oma_Ot_Table_Cell_Hot_Link_Set (ot_cmn_rte_table, 
				cmn_rte_columns_tag_array [IpC_Cmn_Rte_Next_Hop_Node_Name], next_hop_node_name_hl_ptr);						
			
			}
		
		/* Get the interface name or LSP name */
		intf_name = ip_rte_port_info_intf_name_get (&next_hop_ptr->port_info, iprmd_ptr);
		
		if (OPC_NIL == intf_name)
			intf_name = unresolved_intf_name;
		else
			{
			/* If interface name is unknown then set it to		*/
			/* "Unresolved". This is done because intf name		*/
			/* in Port info is initialized to "Unknown" during	*/
			/* initialization. But during reporting we want to	*/
			/* report it as unresolved 							*/
			if (strcmp (intf_name, "Unknown") == 0)
				intf_name = unresolved_intf_name;
			}
		
		if (next_hop_ptr->port_info.intf_tbl_index == IPC_INTF_TBL_INDEX_LSP)
			{
			/* Write LSP name */
			Oma_Ot_Table_Cell_Value_Set (ot_cmn_rte_table, cmn_rte_columns_tag_array [IpC_Cmn_Rte_Outgoing_LSP], intf_name);
			Oma_Ot_Table_Cell_Value_Set (ot_cmn_rte_table, cmn_rte_columns_tag_array [IpC_Cmn_Rte_Outgoing_Intf], "N/A");						
			}
		else if (next_hop_ptr->port_info.intf_tbl_index == IPC_INTF_TBL_INDEX_LDP_BIND)
			{
			/* Write the LSP name */
			Oma_Ot_Table_Cell_Value_Set (ot_cmn_rte_table, cmn_rte_columns_tag_array [IpC_Cmn_Rte_Outgoing_Intf], intf_name);
			/* Indicate this route is LDP controlled */
			Oma_Ot_Table_Cell_Value_Set (ot_cmn_rte_table, cmn_rte_columns_tag_array [IpC_Cmn_Rte_Outgoing_LSP], "LDP controlled");
			}
		else if (ip_rte_port_info_contains_mpls_info (&next_hop_ptr->port_info))
			{
			/* For VRF table entries, the port info contains a special structure containing	*/
			/* top and bottom label information.											*/
			int 			intf_index;
			MplsT_Label		top_label, bottom_label;
			MplsT_NHLFE*	top_nhlfe_ptr;
			MplsT_NHLFE*	bottom_nhlfe_ptr;
			const char*		lsp_name;
			IpT_Address		next_hop_ip_addr;
			
			ip_vrf_port_info_mpls_switching_info_get (&next_hop_ptr->port_info, &intf_index, &next_hop_ip_addr, 
				&top_label, &bottom_label, &top_nhlfe_ptr, &bottom_nhlfe_ptr, iprmd_ptr); 

			/* Interface may be invalid if the next hop is not reachable.	*/
			/* This can happen for static routes because we do not check 	*/
			/* for next hop reachability for static routes in VRF tables.	*/
			if (IPC_INTF_INDEX_INVALID == intf_index)
				intf_name = "Unresolved";
			/* The interface index may be Null0 for static entries.	*/
			else if (IPC_INTF_TBL_INDEX_NULL0 == intf_index)
				intf_name = "Null0";
			else 
				intf_name = ip_rte_intf_name_get (ip_rte_intf_tbl_access (iprmd_ptr, intf_index));	

			lsp_name = (OPC_NIL == top_nhlfe_ptr) ? "N/A" : top_nhlfe_ptr->lsp_name;

			Oma_Ot_Table_Cell_Value_Set (ot_cmn_rte_table, cmn_rte_columns_tag_array [IpC_Cmn_Rte_Outgoing_Intf], intf_name);
			Oma_Ot_Table_Cell_Value_Set (ot_cmn_rte_table, cmn_rte_columns_tag_array [IpC_Cmn_Rte_Outgoing_LSP], lsp_name);	
			}
		else
			{
			/* Write Interface name */
			Oma_Ot_Table_Cell_Value_Set (ot_cmn_rte_table, cmn_rte_columns_tag_array [IpC_Cmn_Rte_Outgoing_Intf], intf_name);
			Oma_Ot_Table_Cell_Value_Set (ot_cmn_rte_table, cmn_rte_columns_tag_array [IpC_Cmn_Rte_Outgoing_LSP], "N/A");						
			}
				
		/* Write route metric */
		if (next_hop_ptr->route_metric != max_int && next_hop_ptr->route_metric != -1)
			sprintf (temp_string, "%d", next_hop_ptr->route_metric);
		else
			sprintf (temp_string, "%s", "Infinite");
			
		Oma_Ot_Table_Cell_Value_Set (ot_cmn_rte_table, cmn_rte_columns_tag_array [IpC_Cmn_Rte_Route_Metric], temp_string);

		/* Write Source protocol name */
		Oma_Ot_Table_Cell_Value_Set (ot_cmn_rte_table, cmn_rte_columns_tag_array [IpC_Cmn_Rte_Src_Protocol], rte_protocol);
			
		/* Create the string and Write out admin weight/rte preference value	*/
		sprintf (temp_string, "%d", route_entry->admin_distance);
		Oma_Ot_Table_Cell_Value_Set (ot_cmn_rte_table, cmn_rte_columns_tag_array [IpC_Cmn_Rte_Route_Pref], temp_string);
			
		/* Create the string and Write route insertion time	*/
		sprintf (temp_string, "%.3f", next_hop_ptr->route_insert_time);
		Oma_Ot_Table_Cell_Value_Set (ot_cmn_rte_table, cmn_rte_columns_tag_array [IpC_Cmn_Rte_Insertion_Time], temp_string);
			
		/* Write out the rows constructed to each corresponding table		*/
		Oma_Ot_Table_Row_Write (ot_cmn_rte_table);

		/* Destroy and initialize hot-link for next iteration */
		if (next_hop_node_name_hl_ptr != OPC_NIL)
			{
			Oma_Ot_Hot_Link_Destroy (next_hop_node_name_hl_ptr);				
			next_hop_node_name_hl_ptr = OPC_NIL;
			}
		}

	FOUT;
	}

static void
ip_ot_cmn_rte_table_gtwy_of_last_resort_write (IpT_Cmn_Rte_Table* route_table,
	OmaT_Ot_Table* ot_cmn_rte_table)
	{
	IpT_Cmn_Rte_Table_Entry*	route_entry;
	InetT_Address				next_hop_addr, dest_net_addr;
	char						next_hop_str [INETC_ADDR_STR_LEN];
	char						dest_addr_str [INETC_ADDR_STR_LEN];
	char						temp_string [1000];

	/** Writes out the information about the gateway of last resort.	**/

	FIN (ip_ot_cmn_rte_table_gtwy_of_last_resort_write (route_table, ot_cmn_rte_table));

	/* Write a blank row.											*/
	Oma_Ot_Table_Row_Write (ot_cmn_rte_table);

	/* Write out column value 											*/
	Oma_Ot_Table_Cell_Value_Set (ot_cmn_rte_table, cmn_rte_columns_tag_array [0], "Gateway of last resort is");
	
	if (OPC_NIL != (route_table->gateway_of_last_resort))
		{
		/* Get the gateway of last resort.								*/
		route_entry = route_table->gateway_of_last_resort;

		/* Get the first next hop. Even if there are multiple next hops	*/
		/* we print out only the first one.								*/
		next_hop_addr = inet_cmn_rte_table_entry_hop_get (route_entry, 0, OPC_NIL);
		inet_address_print (next_hop_str, next_hop_addr);

		/* Print the destination network address also.					*/
		dest_net_addr = ip_cmn_rte_table_dest_prefix_addr_get (route_entry->dest_prefix);
		inet_address_print (dest_addr_str, dest_net_addr);
		sprintf (temp_string, "%s to network %s", next_hop_str, dest_addr_str);

		/* Write out column value 										*/
		Oma_Ot_Table_Cell_Value_Set (ot_cmn_rte_table, cmn_rte_columns_tag_array [1], temp_string);
		
		/* Write out the rows constructed to each corresponding table	*/
		Oma_Ot_Table_Row_Write (ot_cmn_rte_table);

		/* Candidate default routes will be marked with a *. Add an		*/
		/* explanation.													*/
		strcpy (temp_string, "* - candidate default");

		/* Write out column value 										*/
		Oma_Ot_Table_Cell_Value_Set (ot_cmn_rte_table, cmn_rte_columns_tag_array [0], temp_string);
		
		/* Write out the rows constructed to each corresponding table	*/
		Oma_Ot_Table_Row_Write (ot_cmn_rte_table);
		}
	else
		{
		/* Gateway of last resort is not set.							*/
		strcpy (temp_string, "not set");

		/* Write out column value 										*/
		Oma_Ot_Table_Cell_Value_Set (ot_cmn_rte_table, cmn_rte_columns_tag_array [1], temp_string);
		
		/* Write out the rows constructed to each corresponding table	*/
		Oma_Ot_Table_Row_Write (ot_cmn_rte_table);
		}

	/* Return.		*/
	FOUT;
	}


/* ---- Externally Callable Procedures ---- */
void
ip_ot_vrf_table_export (IpT_Rte_Module_Data* ip_module_data_ptr)
	{
	OmaT_Ot_Writer* 			ot_writer_ptr 				= OPC_NIL;
	OmaT_Ot_Table       		*ot_vrf_table			= OPC_NIL;
	char						table_name [512]			= " ";
	int							num_vrfs, vrf_index;
	IpT_Vrf_Table*				vrf_table;	
	
	FIN (ip_ot_vrf_table_export (<args>));
	
	/* Get the OT file to write into									*/
	ot_writer_ptr =	Oms_Ot_File_Get ();
	
	/* If the OT writer couild not be obtained then exit the function	*/
	if (ot_writer_ptr == OPC_NIL)
		FOUT;
	
	/* If do not yet have the template then get the template for		*/
	/* this table. Use the common route table template.					*/
	if (ot_cmn_rte_table_template == OPC_NIL)
		ot_cmn_rte_table_template = Oms_Ot_Template_Create_Core (cmn_rte_columns_tag_array, cmn_rte_columns_name_array, IpC_Cmn_Rte_Num_Columns);
	
	num_vrfs = ip_vrf_table_num_vrfs_get (ip_module_data_ptr);	
	
	for (vrf_index = 0; vrf_index < num_vrfs; vrf_index++)
		{
		/* Get the VRf table from the hash table		*/
		vrf_table = ip_vrf_table_for_vrf_index_get (ip_module_data_ptr, vrf_index);
	
		if (vrf_table != OPC_NIL)
			{
			sprintf (table_name, "Performance.VRF Table: %s at %d seconds", vrf_table->vrf_name, (int) op_sim_time ());
			ot_vrf_table = Oma_Ot_Writer_Table_Add (ot_writer_ptr, OmaC_Table_Type_Site,
								"", ip_module_data_ptr->node_name, table_name, 
								ot_cmn_rte_table_template);

			ip_ot_cmn_rte_table_write (ip_module_data_ptr, ip_vrf_table_cmn_rte_table_get (vrf_table), ot_vrf_table, InetC_Addr_Family_v4);

			/* Destroy the table												*/
			if (ot_vrf_table != OPC_NIL)
				Oma_Ot_Table_Destroy (ot_vrf_table);
			}
		}

	FOUT;
	}
	
	
/* ---- Internally Callable Procedures ---- */

/* ---- Externally Callable Procedures ---- */
void
ip_ot_icmp_route_table_export (Packet* ip_dgram_pkptr, double response_time, 
										InetT_Address dest_addr, char* dest_name, char* src_name)
	{
	OmaT_Ot_Writer* 			ot_writer_ptr 				= OPC_NIL;
	static OmaT_Ot_Template 	*ot_icmp_table_template		= OPC_NIL;
	OmaT_Ot_Table       		*ot_icmp_table				= OPC_NIL;
	OmaT_Ot_Table_Type	    	table_type;
	char						table_name [512]			= " ";
	
	/* This function exports the ICMP record route details to OT rpt*/
	FIN (ip_ot_icmp_route_table_export (<args>));
	
	/* Check if we received the valid data							*/
	if ((ip_dgram_pkptr == OPC_NIL) ||
		(dest_name == OPC_NIL))
		FOUT;
	
	/* Get the OT file to write into								*/
	ot_writer_ptr =	Oms_Ot_File_Open ();
	
	/* If the OT writer couild not be obtained then exit the proc	*/
	if (ot_writer_ptr == OPC_NIL)
		FOUT;
	
	/* If do not yet have the template then get the template for	*/
	/* this table													*/		
	if (ot_icmp_table_template == OPC_NIL)
		ot_icmp_table_template = Oms_Ot_Template_Create (icmp_columns_name_array, IpC_Icmp_Num_Columns);
	
	/* Change the name to Underscore format							*/
	oms_tan_dotted_hname_to_underscores (dest_name);

	/* Create the table name for Demand life cycle					*/
	sprintf (table_name, "Performance.Ping Report for %s at %d seconds", dest_name, (int) op_sim_time ());
	
	/* Create the Ping table for this node							*/
	table_type = OmaC_Table_Type_Site;
	ot_icmp_table = Oma_Ot_Writer_Table_Add (ot_writer_ptr, table_type,
								"", src_name, table_name, 
								ot_icmp_table_template);
		
	/* Write out the Ping route table								*/
	ip_ot_icmp_table_write (ip_dgram_pkptr, response_time, dest_addr, ot_icmp_table);
		
	/* Destroy the table											*/
	if (ot_icmp_table != OPC_NIL)
		Oma_Ot_Table_Destroy (ot_icmp_table);
	
	/* Get the OT file to write into								*/
	Oms_Ot_File_Close ();
	
	FOUT;
	}
		
static void
ip_ot_icmp_table_write (Packet* ip_dgram_pkptr, double response_time, InetT_Address dest_addr, OmaT_Ot_Table* ot_icmp_table)
	{
	IpT_Dgram_Options*		ip_dgram_options_ptr;
	char					dest_ip_address [INETC_ADDR_STR_LEN];
	char					ip_address [INETC_ADDR_STR_LEN];
	char					temp_str [256];
	char					node_name [OMSC_HNAME_MAX_LEN] = "Unknown";
	IpT_Icmp_Ping_Data*		ping_data_ptr;
	double					last_entry_time = OPC_DBL_INVALID;
	double					hop_delay;
	OmaT_Ot_Hot_Link    	*node_hot_link_ptr;
	int						i, num_hops;
	char					short_name [512];
	
	/** Log the route traversed (in terms of outgoing IP interfaces	**/
	/** by the incoming echo reply packet from the time the request	**/
	/** was generated by this node.)								**/
	FIN (ip_ot_icmp_table_write (<args>));

	/* Get the destination's IP address in a printable form.		*/
	inet_address_print (dest_ip_address, dest_addr);

	/* Obtain a handle on the options fields carried in the IP dgram*/
	op_pk_nfd_access (ip_dgram_pkptr, "options", &ip_dgram_options_ptr);

    /* Insert each hop in the OT table. 							*/
	num_hops = op_prg_list_size (ip_dgram_options_ptr->route_data_lptr);
	for (i = 0; i < num_hops; i++)
        {
		/* Access the i_th IP interface address.    */
        ping_data_ptr = (IpT_Icmp_Ping_Data *) op_prg_list_access
			(ip_dgram_options_ptr->route_data_lptr, i);
		
        /* Get the IP Address in a printable form.  */
        inet_address_print (ip_address, ping_data_ptr->ip_address);
 
        /* Obtain the node name to which this address belongs.  */
		inet_address_to_hname (ping_data_ptr->ip_address, node_name);
			
		/* Calculate the hop delay from the previous hop.	*/
		if (last_entry_time == OPC_DBL_INVALID)
			{
			hop_delay = 0.0;
			last_entry_time = ping_data_ptr->current_entry_time;
			}
		else
			{
			hop_delay = ping_data_ptr->current_entry_time - last_entry_time;
			last_entry_time = ping_data_ptr->current_entry_time;
			}

		/* Write out this column's value: IP Address				*/
		Oma_Ot_Table_Cell_Value_Set (ot_icmp_table, icmp_columns_name_array [IpC_Icmp_Ip_Addr], ip_address);
			
		/* Create the temp string									*/
		sprintf (temp_str, "%.3f", hop_delay);
			
		/* Write out this column's value: Hop delay					*/
		Oma_Ot_Table_Cell_Value_Set (ot_icmp_table, icmp_columns_name_array [IpC_Icmp_Hop_Delay], temp_str);
		
		
		/* Write out this column's value: Hop name					*/
		oms_tan_common_subnet_name_remove (node_name, short_name);
		Oma_Ot_Table_Cell_Value_Set (ot_icmp_table, icmp_columns_name_array [IpC_Icmp_Node_Name], short_name);
		
		/* Set a hot link to this node name							*/
		/*  and Destroy the Object hot links						*/		
		node_hot_link_ptr = Oma_Ot_Hot_Link_Create ();
		Oma_Ot_Hot_Link_Object_Set (node_hot_link_ptr, node_name);
		Oma_Ot_Table_Cell_Hot_Link_Set (ot_icmp_table, icmp_columns_name_array [IpC_Icmp_Node_Name], node_hot_link_ptr);
		Oma_Ot_Hot_Link_Destroy (node_hot_link_ptr);
		
		/* Insert label information if applicable. If no MPLS label	*/
		/* information is present, then ip_rte_support sets this	*/
		/* value as OPC_INT_UNDEF.									*/
		if (ping_data_ptr->mpls_label != OPC_INT_UNDEF)
			{
			/* Create the temp string								*/
			sprintf (temp_str, "%d", ping_data_ptr->mpls_label);
			
			/* Write out this column's value: MPLS Label			*/
			Oma_Ot_Table_Cell_Value_Set (ot_icmp_table, icmp_columns_name_array [IpC_Icmp_Mpls_Label], temp_str);
		
			/* Create the temp string								*/
			sprintf (temp_str, "%d", ping_data_ptr->mpls_exp);
			
			/* Write out this column's value: EXP value				*/
			Oma_Ot_Table_Cell_Value_Set (ot_icmp_table, icmp_columns_name_array [IpC_Icmp_Mpls_Exp], temp_str);
			}
	
		/* Write out row constructed to ping table					*/
		Oma_Ot_Table_Row_Write (ot_icmp_table);
	
		/* Reset the ping data_ptr to OPC_NIL for discard function 	*/
		ping_data_ptr = OPC_NIL;
		}
	
	/* Write out a blank row										*/
	Oma_Ot_Table_Row_Write (ot_icmp_table);
	
	/* Create the temp string										*/
	sprintf (temp_str, "%.3f seconds", response_time);
	
	/* Write out string for total response time						*/
	Oma_Ot_Table_Cell_Value_Set (ot_icmp_table, icmp_columns_name_array [0], "Total Response Time:");
	
	/* Write out this column's value: Total time					*/
	Oma_Ot_Table_Cell_Value_Set (ot_icmp_table, icmp_columns_name_array [1], temp_str);
	
	/* Write out the rows constructed to ping table					*/
	Oma_Ot_Table_Row_Write (ot_icmp_table);
	
	FOUT;
	}

/* ---------- IP Security OT related functions ------- */

void
ip_ot_security_demand_results_log (Packet* pkt_ptr, char* node_name, Boolean routable, char* filter_name, char* iface_name_str)
	{
	Packet*							tracer_pk_ptr				= OPC_NIL;
	IpT_Tracer_Pkt_IP_Info*			tracer_ip_info_ptr			= OPC_NIL;
	IpT_Policy_Check_Info*			policy_check_info_ptr		= OPC_NIL;
	List*							ip_policy_action_lptr		= OPC_NIL;
	Objid							demand_id					= OPC_OBJID_INVALID;
	List*							rr_list_ptr;
	
	FIN (ip_security_ot_demand_results_log (pkt_ptr, node_name, routable));
	
	/* Check the validity of the passed arguments			*/
	if ((node_name == OPC_NIL) || (pkt_ptr == OPC_NIL))
		FOUT;
	
	/* This is a tracer packet get the IP info			*/
	/* from the field inside the tracer packet			*/
	
	/* Get the IP info field from inside the tracer		*/
	/* packet											*/	
	if ((op_pk_nfd_get (pkt_ptr, "data", &tracer_pk_ptr) == OPC_COMPCODE_SUCCESS) &&
		(op_pk_nfd_access (tracer_pk_ptr, "ip_info_ptr", &tracer_ip_info_ptr) == OPC_COMPCODE_SUCCESS))
		{
		/* Retrieve the recorded route information from the packet.	*/
		rr_list_ptr = oms_rr_pkt_rte_data_get (tracer_pk_ptr);

		if (tracer_ip_info_ptr->ip_policy_check_info_ptr != OPC_NIL)
			{
			/* Get the Policy Checker info ptr if 			*/
			/* it is set we will get the pointer else		*/
			/* we will get nil								*/
			policy_check_info_ptr = tracer_ip_info_ptr->ip_policy_check_info_ptr;
			
			/* Get the list of IP Policy Actions			*/
			ip_policy_action_lptr = policy_check_info_ptr->ip_policy_action_lptr;
		
			/* Get the demand ID						*/	
			demand_id = policy_check_info_ptr->demand_id;
				
			/* Write the demands info, to finally write into an OT file		*/
			/* at the end													*/
			ip_security_ot_demand_results_write (node_name, tracer_ip_info_ptr, routable, demand_id, filter_name, 
										iface_name_str, rr_list_ptr);
			}
		
		/* Encapsulate the tracer packet back into	*/
		/* IP Dgram packet again					*/	
		if (tracer_pk_ptr != OPC_NIL)
			op_pk_nfd_set (pkt_ptr, "data", tracer_pk_ptr);
		}
	
	FOUT;
	}

static void
ip_security_ot_demand_results_write (char* node_name, IpT_Tracer_Pkt_IP_Info*	tracer_ip_info_ptr, Boolean routable, 
										Objid demand_id, char* filter_name, char* iface_name_str, 
										List* rr_list_ptr)
	{
	OmaT_Ot_Table_Type	    table_type;
    
	OmaT_Ot_Table       	*ot_life_cycle_table		= OPC_NIL;
	static OmaT_Ot_Template *ot_life_cycle_template		= OPC_NIL;
	
    OmaT_Ot_Hot_Link    	*hl_ptr1;
    OmaT_Ot_Hot_Link    	*hl_ptr3;
	char					routable_msg [128];
	char					demand_hname [OMSC_HNAME_MAX_LEN];
	char					table_name [512];
	char					tmp_str [512];
	static Boolean			end_of_sim_intrpt_scheduled = OPC_FALSE;
	IpT_Policy_Check_Info*	policy_check_info_ptr	= OPC_NIL;
	OmaT_Ot_Table       	*temp_ot_violations_or_conformance_table = OPC_NIL;
	Boolean					expected_behavior		= OPC_FALSE;
	static Boolean			file_created			= OPC_FALSE;
	
	/* This function will be called everytime policy check packet		*/
	/* reaches the destination or is being destroyed					*/
	FIN (ip_security_ot_demand_results_write (<args>));
	
	/* Get the policy Check info										*/
	policy_check_info_ptr = tracer_ip_info_ptr->ip_policy_check_info_ptr;
		
	/* Insert the last node into the list of actions					*/
	/* If IP Policy actions are required to be printed at the end		*/
	/* then store this information 										*/
	if ((policy_check_info_ptr != OPC_NIL) &&
		(policy_check_info_ptr->record_details == OPC_TRUE) &&
		(policy_check_info_ptr->ip_policy_action_lptr != OPC_NIL))
		{
		/* Write out the last node in scurity demand life cycle			*/	
		ip_security_ot_demand_last_hop_write (policy_check_info_ptr->ip_policy_action_lptr, 
													node_name, filter_name, 
													iface_name_str, routable);
		}
	
	/* Get the expected behavior for this demand						*/
	expected_behavior		= policy_check_info_ptr->reachable;
		
	/* If we do not have OT file yet then get it						*/
	if (file_created == OPC_FALSE)
		{
		/* Create the OT file all the global tables & the templates		*/
		ip_security_ot_file_create (&ot_life_cycle_template);
		
		/* Set the flag that OT file has been created now				*/
		file_created = OPC_TRUE;
		}
	
	/* Create the string for demand successful or failed				*/
	if (routable == OPC_TRUE)
		{
		/* Create a string for Success and increment the success count	*/
		sprintf (routable_msg, "Destination Reachable");
		}
	else
		{
		/* Create a string for Failure and increment the fail count		*/
		sprintf (routable_msg, "Blocked at %s", node_name);
		}
		
	/* Write out column 1 hotlink 										*/
	hl_ptr1 = Oma_Ot_Hot_Link_Create ();
	if (demand_id != OPC_OBJID_INVALID)
		{
		oms_tan_hname_get (demand_id, demand_hname);
		Oma_Ot_Hot_Link_Object_Set (hl_ptr1, demand_hname);
		}
	else
		Oma_Ot_Hot_Link_Object_Set (hl_ptr1, node_name);
	
	/* If Record details was enabled then write life cycle				*/
	if ((policy_check_info_ptr != OPC_NIL) &&
		(policy_check_info_ptr->record_details == OPC_TRUE))
		{
		/* Create the table name for Demand life cycle					*/
		sprintf (table_name, "Network Security.Security Demand Routing at %d seconds", (int) op_sim_time ());
		
		/* Create the table for per demand								*/
		table_type = OmaC_Table_Type_Demand;
		ot_life_cycle_table = Oma_Ot_Writer_Table_Add (sec_ot_writer_ptr,
			table_type, "", tracer_ip_info_ptr->demand_name, table_name, ot_life_cycle_template);
		
		/* Write the demand lide cycle in OT table						*/
		ip_security_ot_demand_life_cycle_write (node_name, ot_life_cycle_table, 
													policy_check_info_ptr->ip_policy_action_lptr, 
													rr_list_ptr);	
		
		/* Write out column 3 hyperlink 								*/
		hl_ptr3 = Oma_Ot_Hot_Link_Create ();
		Oma_Ot_Hot_Link_Table_Set (hl_ptr3, table_name);
		
		/* Relate this Hyper link to the object i.e. Demand as the table*/
		/* is not a global table										*/
		Oma_Ot_Hot_Link_Object_Set (hl_ptr3, tracer_ip_info_ptr->demand_name);
		}
	
	/* Create the string for demand successful or failed				*/
	if (((routable == OPC_TRUE) && (expected_behavior == OPC_FALSE)) ||
		((routable == OPC_FALSE) && (expected_behavior == OPC_TRUE)))
		{
		num_routable++;
		temp_ot_violations_or_conformance_table = sec_ot_violations_table;
		}
	else
		{
		temp_ot_violations_or_conformance_table = sec_ot_conformance_table;
		num_unroutable++;
		}
	
	/* Write out column 1 value: demand Name							*/
	Oma_Ot_Table_Cell_Value_Set (temp_ot_violations_or_conformance_table, security_conf_viol_columns_name_array [IpC_Sec_Conf_Dmd_Name], tracer_ip_info_ptr->demand_name);
		
	Oma_Ot_Table_Cell_Hot_Link_Set (temp_ot_violations_or_conformance_table, security_conf_viol_columns_name_array [IpC_Sec_Conf_Dmd_Name], hl_ptr1);
	
	/* Write out column 2 value: Time									*/
	sprintf (tmp_str, "%f", op_sim_time ());
	Oma_Ot_Table_Cell_Value_Set (temp_ot_violations_or_conformance_table, security_conf_viol_columns_name_array [IpC_Sec_Conf_Time], tmp_str);
	
	/* Get the string for expected behavior								*/
	if (expected_behavior == OPC_TRUE)
		strcpy (tmp_str, "Permit");
	else
		strcpy (tmp_str, "Deny");
	
	/* Write out column 4 value: Expected Behavior						*/
	Oma_Ot_Table_Cell_Value_Set (temp_ot_violations_or_conformance_table, security_conf_viol_columns_name_array [IpC_Sec_Conf_Exp_Behavior], tmp_str);

	/* Write out column 5 value: Description							*/
	/* Need to write out the demand description as the last column		*/
	if (op_ima_obj_attr_exists (demand_id, "Description"))
		{
		op_ima_obj_attr_get (demand_id, "Description", tmp_str);
		
		if (strlen (tmp_str) > 0)
			Oma_Ot_Table_Cell_Value_Set (temp_ot_violations_or_conformance_table, security_conf_viol_columns_name_array [IpC_Sec_Conf_Description], tmp_str);
		}
	
	/* Write out column 3 value: Routable message						*/
	Oma_Ot_Table_Cell_Value_Set (temp_ot_violations_or_conformance_table, security_conf_viol_columns_name_array [IpC_Sec_Conf_Status], routable_msg);
	
	/* Make sure that record route details is enabled					*/
	if ((policy_check_info_ptr != OPC_NIL) &&
		(policy_check_info_ptr->record_details == OPC_TRUE))
		{
		/* Record details is enabled. write the table hyper link		*/
		Oma_Ot_Table_Cell_Hot_Link_Set (temp_ot_violations_or_conformance_table, security_conf_viol_columns_name_array [IpC_Sec_Conf_Status], hl_ptr3);
		}
			
	/* Write out the rows constructed to each corresponding table		*/
	Oma_Ot_Table_Row_Write (temp_ot_violations_or_conformance_table);
	
	/* Destroy the Object hot links											*/
	Oma_Ot_Hot_Link_Destroy (hl_ptr1);
	
	/* Make sure that record route details is enabled						*/
	/* Destroy the Life cycle hyper links, if available						*/
	if ((policy_check_info_ptr != OPC_NIL) &&
		(policy_check_info_ptr->record_details == OPC_TRUE))
		{
		Oma_Ot_Hot_Link_Destroy (hl_ptr3);
		}
		
	/* Destroy the table													*/
	if (ot_life_cycle_table != OPC_NIL)
		Oma_Ot_Table_Destroy (ot_life_cycle_table);
	
	/* Schedule an intrpt for the end of		*/
	/* simulation to print the demand status	*/	
	if (end_of_sim_intrpt_scheduled == OPC_FALSE)
		{
		op_intrpt_schedule_call (OPC_INTRPT_SCHED_CALL_ENDSIM, 0,
			ip_security_ot_demand_summary_write, OPC_NIL);
	
		/* Set the flaf that end of sim file close call has been scheduled	*/
		end_of_sim_intrpt_scheduled = OPC_TRUE;
		}			
	
	FOUT;
	}

static void 
ip_security_ot_demand_summary_write (void* PRG_ARG_UNUSED (dummy1), int PRG_ARG_UNUSED (dummy2))
	{
	char					tmp_str [512] 	= "Unknown";
	
	/* This function writes out the final Summary table and then close	*/
	/* the OT file														*/
	FIN (ip_security_ot_demand_summary_write);
	
	/* Sanity Check														*/ 
	if (sec_ot_summary_table == OPC_NIL)
		FOUT;
	
	/* Create the string to be written out to OT						*/
	sprintf (tmp_str, "%d", (num_routable + num_unroutable));
	
	/* Write out the string for total number of checks					*/
	Oma_Ot_Table_Cell_Value_Set (sec_ot_summary_table, security_summary_columns_name_array [0], "Total Checks");
	
	/* Write out column 2 value ; Total checks							*/
	Oma_Ot_Table_Cell_Value_Set (sec_ot_summary_table, security_summary_columns_name_array [1], tmp_str);
	
	/* Write out the rows constructed to security summary table			*/
	Oma_Ot_Table_Row_Write (sec_ot_summary_table);
		
	/* Create the string to be written out to OT						*/
	sprintf (tmp_str, "%d", num_routable);
	
	/* Write out the string for total violations						*/
	Oma_Ot_Table_Cell_Value_Set (sec_ot_summary_table, security_summary_columns_name_array [0], "Total Violations");
	
	/* Write out column 2 value : Total violations						*/
	Oma_Ot_Table_Cell_Value_Set (sec_ot_summary_table, security_summary_columns_name_array [1], tmp_str);
	
	/* Write out the rows constructed to security summary table			*/
	Oma_Ot_Table_Row_Write (sec_ot_summary_table);
	
	/* Create the string to be written out to OT						*/
	sprintf (tmp_str, "%d", num_unroutable);
	
	/* Write out the string for total number of conformance				*/
	Oma_Ot_Table_Cell_Value_Set (sec_ot_summary_table, security_summary_columns_name_array [0], "Total Conformance");
	
	/* Write out column 2 value : Total conformance						*/
	Oma_Ot_Table_Cell_Value_Set (sec_ot_summary_table, security_summary_columns_name_array [1], tmp_str);
	
	/* Write out the rows constructed to security summary table			*/
	Oma_Ot_Table_Row_Write (sec_ot_summary_table);

	/* Destroy the table												*/
	if (sec_ot_summary_table != OPC_NIL)
		Oma_Ot_Table_Destroy (sec_ot_summary_table);
	
	/* Destroy the table												*/
	if (sec_ot_violations_table != OPC_NIL)
		Oma_Ot_Table_Destroy (sec_ot_violations_table);
	
	/* Destroy the table												*/
	if (sec_ot_conformance_table != OPC_NIL)
		Oma_Ot_Table_Destroy (sec_ot_conformance_table);
	
	/* Close the OT file												*/	
	ip_security_ot_file_close ();
	
	/* Write the trace message										*/							
	if (op_prg_odb_ltrace_active ("sec_demand_ot") == OPC_TRUE)
		op_prg_odb_print_major ("Closing the OT File for Security Demands",
										OPC_NIL);
	
	FOUT;
	}

static void
ip_security_ot_policy_action_to_string_convert (IpT_Policy_Action policy_action, char* action_str)
	{
	FIN (ip_security_ot_policy_action_to_string_convert ());
	
	if (action_str == OPC_NIL)
		FOUT;
			
	switch (policy_action)
		{
		case (IpC_Policy_Action_Unknown):
			{
			strcpy (action_str, "Unknown");
			break;
			}

		case (IpC_Policy_Action_Drop):
			{
			strcpy (action_str,"Dropped");
			break;
			}

		case (IpC_Policy_Action_Reroute):
			{
			strcpy (action_str,"Re-Routed");
			break;
			}

		case (IpC_Policy_Action_Alter_Tos):
			{
			strcpy (action_str,"Altered TOS");
			break;
			}

		case (IpC_Policy_Action_Alter_Prec):
			{
			strcpy (action_str,"Altered Precedence");
			break;
			}
			
		case (IpC_Policy_Action_Alter_Dscp):
			{
			strcpy (action_str,"Altered DSCP");
			break;
			}
			
		case (IpC_Policy_Action_Traverse):
			{
			strcpy (action_str,"Traversed");
			break;
			}

		case (IpC_Policy_Action_Destination_Reached):
			{
			strcpy (action_str,"Destination Reached");
			break;
			}
		}
	
	FOUT;
	}

static void
ip_security_ot_file_create (OmaT_Ot_Template** ot_life_cycle_template_pptr)
	{
	OmaT_Ot_Template 		*policy_check_ot_template	= OPC_NIL;
	OmaT_Ot_Table_Type	    table_type;
	OmaT_Ot_Template 		*sec_summary_ot_template	= OPC_NIL;     	
	/* Create the OT file all the global tables and their templates		*/
	FIN (ip_security_ot_file_create);

	/* Write the trace message										*/							
	if (op_prg_odb_ltrace_active ("sec_demand_ot") == OPC_TRUE)
		op_prg_odb_print_major ("Opening the OT File for Security Demands",
										OPC_NIL);
	
	/* Get the OT file to write into									*/
	sec_ot_writer_ptr =	ip_security_ot_file_open ();
	
	/* If the OT writer couild not be obtained then exit the function	*/
	if (sec_ot_writer_ptr == OPC_NIL)
		FOUT;
	
	/* If do not yet have the template then get the template for		*/
	/* this table														*/
	if (policy_check_ot_template == OPC_NIL)
		policy_check_ot_template = ip_security_ot_template_create (security_conf_viol_columns_name_array, 
																IpC_Sec_Conf_Num_Columns);
	
	/* If do not yet have the template then get the template for		*/
	/* this table														*/		
	if (sec_summary_ot_template == OPC_NIL)
		sec_summary_ot_template = ip_security_ot_template_create (security_summary_columns_name_array, 
																security_summary_columns_name_array_size);
	
	/* If do not yet have the template then get the template for		*/
	/* this table														*/		
	if (*ot_life_cycle_template_pptr == OPC_NIL)
		*ot_life_cycle_template_pptr = ip_security_ot_template_create (security_life_cycle_columns_name_array, 
																IpC_Sec_Lc_Num_Columns);
	
	/* Create the Global table											*/
	table_type = OmaC_Table_Type_Global;
	sec_ot_violations_table = Oma_Ot_Writer_Table_Add (sec_ot_writer_ptr,
		table_type, "", "", "Network Security.Violations", policy_check_ot_template);
	
	sec_ot_conformance_table = Oma_Ot_Writer_Table_Add (sec_ot_writer_ptr,
		table_type, "", "","Network Security.Conformance", policy_check_ot_template);
	
	sec_ot_summary_table = Oma_Ot_Writer_Table_Add (sec_ot_writer_ptr,
		table_type, "", "", "Network Security.Summary", sec_summary_ot_template);
	
	FOUT;
	}

static void
ip_security_ot_demand_life_cycle_write (char* node_name, OmaT_Ot_Table* ot_life_cycle_table, List* ip_policy_action_lptr,
											List* rr_list_ptr)
	{
	IpT_Policy_Action_Info*	policy_action_info_ptr 	= OPC_NIL;
	int						rte_size				= 0;
	int						rte_index				= 0;
	Boolean					node_written 			= OPC_FALSE;
	List*					node_link_lptr			= OPC_NIL;
	int						next_lc_index			= 0;
	int						life_cycle_size			= 0;
	int						lc_index				= 0;
	char*					node_link_str			= OPC_NIL;
	char*					node_str				= OPC_NIL;
	char*					link_str				= OPC_NIL;
	char					temp_node_name [256]	= " ";
	char					tmp_str [512]			= " ";
	char					short_name [512];
		
	/* NOTE: The contents of rr_list_ptr must not be modified since		*/
	/* the memory is owned by the oms_rr package. The same list is 		*/
	/* used to build the file used to display demand routes.			*/		
	FIN (ip_security_ot_demand_life_cycle_write (<args>));
	
	/* Get the size of the life cycle list for this demand				*/
	life_cycle_size = op_prg_list_size (ip_policy_action_lptr);
	
	/* Get the size of the route list for this demand					*/
	rte_size = op_prg_list_size (rr_list_ptr);
		
	/* This contains a list which stores information about all the		*/
	/* <node, link> pairs traversed by a bgutil tracer packet.			*/
	/* Write all the life cycle of the demand packet into the table		*/
	for (rte_index = 1; rte_index < rte_size; rte_index++)
		{
		/* Get the next node link string from the demands route			*/	
		node_link_str = (char*) op_prg_list_access (rr_list_ptr, rte_index);
		
		/* If the string is set to incomplete then contibnue with next	*/
		if (strcmp (node_link_str, "Incomplete") == 0)
			continue;
		
		/* Decompose the node-link string into two						*/
		node_link_lptr = op_prg_str_decomp (node_link_str, ",");
		
		/* Get the node name											*/
		node_str = (char*) op_prg_list_access (node_link_lptr, 0);
		
		/* Get the Link name											*/
		if (op_prg_list_size (node_link_lptr) > 1)
			link_str = (char*) op_prg_list_access (node_link_lptr, 1);
		
		/* Write all the life cycle of the demand packet into the table		*/
		for (lc_index = 0; lc_index < life_cycle_size; lc_index++)
			{
			/* Get the next policy action information available				*/	
			policy_action_info_ptr = (IpT_Policy_Action_Info*) op_prg_list_access (ip_policy_action_lptr, lc_index);
			
			/* Make sure that the node names are node same					*/
			if (strcmp (node_str, policy_action_info_ptr->node_name) != 0)
				continue;
				
			/* Mark node written as true									*/
			node_written = OPC_TRUE;
			
			/* Write out column 1 value : Node name							*/
			if (strcmp (temp_node_name, policy_action_info_ptr->node_name) != 0)
				{
				/* Write down the node name									*/	
				oms_tan_common_subnet_name_remove (policy_action_info_ptr->node_name, short_name);
				Oma_Ot_Table_Cell_Value_Set (ot_life_cycle_table, security_life_cycle_columns_name_array [IpC_Sec_Lc_Node], short_name);
				
				/* Copy the node name to match with next entry				*/	
				strcpy (temp_node_name, policy_action_info_ptr->node_name);
				}
			
			/* Write out column 2 value : Interface name					*/
			if (policy_action_info_ptr->iface_name != OPC_NIL)
				{
				oms_tan_common_subnet_name_remove (policy_action_info_ptr->iface_name, short_name);
				Oma_Ot_Table_Cell_Value_Set (ot_life_cycle_table, security_life_cycle_columns_name_array [IpC_Sec_Lc_Iface_Link], short_name);
				}
			
			/* Create the temp string to be printed out						*/
			ip_security_ot_policy_action_to_string_convert (policy_action_info_ptr->policy_action, tmp_str);
			
			/* Write out column 3 value: Action 							*/
			Oma_Ot_Table_Cell_Value_Set (ot_life_cycle_table, security_life_cycle_columns_name_array [IpC_Sec_Lc_Action], tmp_str);
			
			/* Write out column 4 value : Route map / Filter name			*/
			if (policy_action_info_ptr->rte_map_or_filter_name != OPC_NIL)
				Oma_Ot_Table_Cell_Value_Set (ot_life_cycle_table, security_life_cycle_columns_name_array [IpC_Sec_Lc_RteMap_Filter], 
																	policy_action_info_ptr->rte_map_or_filter_name);
			
			/* Write out the rows constructed to Demand Life Cycle table	*/
			Oma_Ot_Table_Row_Write (ot_life_cycle_table);
			
			/* Set the next_lc_index this will be used to write out			*/
			/* remaining hops in the life cycle								*/
			next_lc_index = lc_index + 1;
			}
		
		/* If the hop is not yet written in OT report the write here		*/
		if ((node_written == OPC_FALSE) &&
			(node_str != OPC_NIL))
			{
			/* Write down the node name										*/	
			oms_tan_common_subnet_name_remove (node_str, short_name);
			Oma_Ot_Table_Cell_Value_Set (ot_life_cycle_table, security_life_cycle_columns_name_array [IpC_Sec_Lc_Node], short_name);
			}
		
		/* Write out column 2 value : Link Name								*/
		if (link_str != OPC_NIL)
			{
			oms_tan_common_subnet_name_remove (link_str, short_name);
			Oma_Ot_Table_Cell_Value_Set (ot_life_cycle_table, security_life_cycle_columns_name_array [IpC_Sec_Lc_Iface_Link], short_name);
			}
		
		/* Write out column 3 value : Action is Traversed					*/
		Oma_Ot_Table_Cell_Value_Set (ot_life_cycle_table, security_life_cycle_columns_name_array [IpC_Sec_Lc_Action], "Traversed");
	
		/* Write out the rows constructed to Demand Life Cycle table		*/
		Oma_Ot_Table_Row_Write (ot_life_cycle_table);
		
		/* Free the list of decomposed strings								*/
		op_prg_list_free (node_link_lptr);
		op_prg_mem_free (node_link_lptr);
		
		/* Re initialize the node_link_str									*/
		node_link_lptr = OPC_NIL;
		node_written = OPC_FALSE;
		}
	
	/* Reinitialize the temp node name										*/
	strcpy (temp_node_name, " ");
	
	/* Write all the life cycle of the demand packet into the table		*/
	for (lc_index = next_lc_index; lc_index < life_cycle_size; lc_index++)
		{
		policy_action_info_ptr = (IpT_Policy_Action_Info*) op_prg_list_access (ip_policy_action_lptr, lc_index);
		
		/* Write out column 1 value : Node name							*/
		if (strcmp (temp_node_name, policy_action_info_ptr->node_name) != 0)
			{
			/* Write down the node name									*/
			oms_tan_common_subnet_name_remove (policy_action_info_ptr->node_name, short_name);
			Oma_Ot_Table_Cell_Value_Set (ot_life_cycle_table, security_life_cycle_columns_name_array [IpC_Sec_Lc_Node], short_name);
			
			/* Copy the node name to match with next entry				*/	
			strcpy (temp_node_name, policy_action_info_ptr->node_name);
			}
		
		/* Write out column 2 value : Interface name					*/
		if (policy_action_info_ptr->iface_name != OPC_NIL)
			{
			oms_tan_common_subnet_name_remove (policy_action_info_ptr->iface_name, short_name);
			Oma_Ot_Table_Cell_Value_Set (ot_life_cycle_table, security_life_cycle_columns_name_array [IpC_Sec_Lc_Iface_Link], short_name);
			}
		
		/* Create the temp string to be printed out						*/
		ip_security_ot_policy_action_to_string_convert (policy_action_info_ptr->policy_action, tmp_str);
		
		/* Write out column 3 value : Action							*/
		Oma_Ot_Table_Cell_Value_Set (ot_life_cycle_table, security_life_cycle_columns_name_array [IpC_Sec_Lc_Action], tmp_str);
	
		/* Write out column 4 value : Route map or Filter Name			*/
		if (policy_action_info_ptr->rte_map_or_filter_name != OPC_NIL)
			Oma_Ot_Table_Cell_Value_Set (ot_life_cycle_table, security_life_cycle_columns_name_array [IpC_Sec_Lc_RteMap_Filter], policy_action_info_ptr->rte_map_or_filter_name);
		
		/* Write out the rows constructed to Demand Life Cycle table	*/
		Oma_Ot_Table_Row_Write (ot_life_cycle_table);
		}
		
	/* If Life cycle size was zero than this means that last hop for	*/
	/* the demand is not written out yet. Write last hop in this case	*/
	if (life_cycle_size <= 0)
		{
		/* Write out column 1 value : Node name							*/
		oms_tan_common_subnet_name_remove (node_name, short_name);
		Oma_Ot_Table_Cell_Value_Set (ot_life_cycle_table, security_life_cycle_columns_name_array [IpC_Sec_Lc_Node], short_name);
		
		/* Write out column 3 value : Destination Reached				*/
		Oma_Ot_Table_Cell_Value_Set (ot_life_cycle_table, security_life_cycle_columns_name_array [IpC_Sec_Lc_Action], "Destination Reached");
	
		/* Write out the rows constructed to demand Life Cycle table	*/
		Oma_Ot_Table_Row_Write (ot_life_cycle_table);
		}
	
	FOUT;
	}

static void
ip_security_ot_demand_last_hop_write (List* ip_policy_action_lptr, 
													char* node_name, char* filter_name, 
													char* iface_name_str, Boolean routable)
	{
	IpT_Policy_Action_Info*		policy_action_info_ptr = OPC_NIL;
	
	/* Write out the last node in scurity demand life cycle		*/	
	FIN (ip_security_ot_demand_last_hop_write ());
	
	/* Add all the action info to the list						*/
	/* This info will be ouput at the end in					*/		
	/* IP Policy Check Report OT Tables							*/
	
	/* Create the Policy Action Info							*/
	policy_action_info_ptr = (IpT_Policy_Action_Info*) op_prg_mem_alloc (sizeof (IpT_Policy_Action_Info));
	policy_action_info_ptr->node_name = (char*) op_prg_mem_alloc ( sizeof (char) * (strlen (node_name) + 1));
	strcpy (policy_action_info_ptr->node_name, node_name);
	
	/* Initialize all the fields								*/	
	policy_action_info_ptr->rte_map_or_filter_name 	= OPC_NIL;
	policy_action_info_ptr->iface_name				= OPC_NIL;
	
	/* Set the policy action and other information				*/
	if (routable == OPC_TRUE)
		policy_action_info_ptr->policy_action 		= IpC_Policy_Action_Destination_Reached;
	else
		{
		/* Packet is being dropped before reaching the dest		*/	
		policy_action_info_ptr->policy_action 		= IpC_Policy_Action_Drop;
		
		/* If Filter name is available then write filter name	*/	
		if (filter_name != OPC_NIL)
			{
			policy_action_info_ptr->rte_map_or_filter_name 	= (char*) op_prg_mem_alloc ( sizeof (char) * (strlen (filter_name) + 20));
			sprintf (policy_action_info_ptr->rte_map_or_filter_name, "Filter \"%s\"", filter_name);
			}
		
		/* If Iface name is available then write iface name		*/	
		if (iface_name_str != OPC_NIL)
			{
			policy_action_info_ptr->iface_name = (char*) op_prg_mem_alloc ( sizeof (char) * (strlen (iface_name_str) + 1));
			strcpy (policy_action_info_ptr->iface_name, iface_name_str);
			}
		}
			
	/* Insert the message into the list that will be carried	*/
	/* with the packet											*/
	op_prg_list_insert (ip_policy_action_lptr, policy_action_info_ptr, OPC_LISTPOS_TAIL);
		
	FOUT;
	}

static OmaT_Ot_Writer*
ip_security_ot_file_open ()
	{
	const char*					sim_net_name_orig					= OPC_NIL;
	char sim_net_name [1024];
	char					ot_net_name [256];
	static Boolean			end_of_sim_call_scheduled 	= OPC_FALSE;
	static Boolean			file_already_open			= OPC_FALSE;
	
	/* This function returns the OT wrotre pointer. If the writer has	*/
	/* already been created then it returnns the existing writer else	*/
	/* it create a new writer and return it 							*/
	/* Note: For every call to this function there should be a call		*/
	/* to the "file close" function "ip_security_ot_file_close ()"				*/

	FIN (ip_security_ot_file_open (void));

	/* Increment the OT file Close scheduled counter					*/
	ip_security_ot_file_open_count_increment ();
		
	/* If OT writer already exist then return that						*/
	if (sec_ot_writer_ptr != OPC_NIL)
		FRET (sec_ot_writer_ptr);
	
	/* Make sure that the file was not open before.						*/
	if (file_already_open == OPC_TRUE)
		{
		/* Write the trace message										*/							
		if (op_prg_odb_ltrace_active ("ip_security_ot") == OPC_TRUE)
			op_prg_odb_print_major ("Trying to open a Security OT file that is already closed",
										OPC_NIL);
		
		/* If we reach here then this means that output file was once	*/
		/* opened earlier and then closed later. During the simulation	*/
		/* this is the second time that this same file is being open	*/
		/* Do not allow this and just return Nil here, so that 			*/
		/* the calling function will not be able to write into this		*/
		/* "already closed" file.										*/
		FRET (OPC_NIL);
		}
		
	/* Set the flag that the file is open now							*/
	file_already_open = OPC_TRUE;
	
	/* Run name is <project>-<scenario>-DES-#. This must be used 		*/
	/* to support concurrent runs of parameterized simulations.			*/
	sim_net_name_orig = Oms_Sim_Attr_Run_Name_Get ();
	strcpy (sim_net_name, sim_net_name_orig);
		
	/* If the name of the file could not be obtained then return nil	*/
	if (sim_net_name == OPC_NIL)
		FRET (OPC_NIL);
	
	/* if the net name is bigger then (256 - 18) then truncate the name	*/
	/* As our ot file name van only be 256 chars long					*/	
	if (strlen (sim_net_name) > 238)
		(sim_net_name [238]) = '\0';
		
	/* Dashed change this name to underscored name						*/
	oms_tan_dashed_hname_to_underscores (sim_net_name);

	/* Add the security results string to the ot file name				*/
	sprintf (ot_net_name, "%s%s", sim_net_name, "_security_results");
	
	/* If OT file name is available then open it						*/
	sec_ot_writer_ptr = Oma_Ot_Writer_Open (ot_net_name);

	/* Write the trace message											*/							
	if (op_prg_odb_ltrace_active ("ip_security_ot") == OPC_TRUE)
		op_prg_odb_print_major ("Opening the OT file", OPC_NIL);

	/* Set the network model name in the OT writer						*/
	Oma_Ot_Writer_Network_Model_Name_Set (sec_ot_writer_ptr, ot_net_name);

	/* If call to close the file is not scheduled yet then, schedule	*/
	/* the call to close the file										*/
	if (end_of_sim_call_scheduled == OPC_FALSE)
		{
		/* Schedule the call to close the file							*/
		op_intrpt_schedule_call (OPC_INTRPT_SCHED_CALL_ENDSIM, 0, ip_security_ot_file_close_eos, OPC_NIL);
		
		/* Set the flag to true											*/
		end_of_sim_call_scheduled = OPC_TRUE;
		
		/* Increment the OT file Close scheduled counter				*/
		ip_security_ot_file_open_count_increment ();
		}
	
	FRET (sec_ot_writer_ptr);
	}

void
ip_security_ot_file_init ()
	{
	static Boolean		file_initialized = OPC_FALSE;
	
	/* This function initialize the OT file and flush all the results	*/
	/* from previous run.												*/
	FIN (ip_security_ot_file_init (void));

	/* If file already initialize then return							*/
	if (file_initialized == OPC_TRUE)
		FOUT;
	
	/* Set the flag that file is intialized now							*/
	file_initialized = OPC_TRUE;
	
	/* Write the trace message											*/							
	if (op_prg_odb_ltrace_active ("ip_security_ot") == OPC_TRUE)
		op_prg_odb_print_major ("Initializing the Security OT file", OPC_NIL);

	/* Open the Ot file													*/	
	ip_security_ot_file_open ();

	/* Decrement the OT file Close scheduled counter					*/
	/* As this call to file open was just to initialize the file. No	*/
	/* code will be explicitly closing the file for this open			*/
	ip_security_ot_file_open_count_decrement ();
	
	FOUT;
	}

static OmaT_Ot_Template*
ip_security_ot_template_create (const char* columns_name_array [], int array_size)
	{
	OmaT_Ot_Template*		ot_template_ptr = OPC_NIL;
	int                  	options			= 0;
	OmaT_Ot_Value_Type  	value_type;
    int						array_index 		= 0;
	
	/* This function creates a new template for the OT file and		*/
	/* add all the columns to the template depending on list of		*/
	/* the columns name passed										*/
	FIN (ip_security_ot_template_create (<args>));
	
	/* Check the validity of the writer								*/
	if ((sec_ot_writer_ptr == OPC_NIL) ||
		(array_size <= 0))
		FRET (OPC_NIL);
	
	/* Create a new template for this table							*/
	ot_template_ptr = Oma_Ot_Writer_Template_Add (sec_ot_writer_ptr);
	
	/* Set the options value										*/
	options = OMAC_OT_TABLE_TEMPLATE_OPT_MULTIPLE_VALUES_PER_CELL;
		
	/* At present value type will always be string					*/
	/* This is done for proper left allignment of all the values	*/
	/* even doubles or intergers									*/
	value_type = OmaC_Ot_Value_Type_String;
		
	/* Loop through all the column names and create the columns		*/
	/* in this template												*/
	for (array_index = 0; array_index < array_size; array_index++)
		{
		/* Create the next column in this table						*/
		Oma_Ot_Template_Column_Add (ot_template_ptr,
			columns_name_array [array_index], columns_name_array [array_index], "%s", value_type, options);
		}
		
	FRET (ot_template_ptr);
	}

static void
ip_security_ot_file_close_eos (void* PRG_ARG_UNUSED(data_ptr), int PRG_ARG_UNUSED(code))
	{
	Boolean			close_file 	= OPC_FALSE;
	double			present_time = 0.0;
 	double			sim_duration = 0.0;
	char			msg_str [256];
	
	/* This function is a cover function to ip_security_ot_writer_close		*/
	/* in oms_ot.ex.c and is called at end of simulation to close	*/
	/* the OT file, it is same as ip_security_ot_file_close, but checks		*/	
	/* if the End-Of-Sim occured before the actual simulation time	*/
	/* i.e. due to some abort or due to user clicked on "Stop Run"	*/
	/* button. If that is the case then this function forcibly 		*/
	/* close the OT file, and do not consider counters				*/
	FIN (ip_security_ot_file_close_eos ());
	
	if (op_prg_odb_ltrace_active ("ip_security_ot"))
		op_prg_odb_print_major ("Executing ip_security_ot_file_close_eos", OPC_NIL);
	
	/* Get the simulation time configured							*/
	sim_duration = Oms_Sim_Attr_Duration_Get ();
	
	/* Get the present simulation time								*/
	present_time = op_sim_time ();
	
	/* If present simulation time is less then the sim duration		*/
	/* then we know that this end of sim interrupt has occured 		*/
	/* forcibly, at this point do not consider the remaining		*/
	/* counters and just close the OT file							*/
	/* Also make sure that no other end-of-sim (eos) are scheduled	*/
	/* If yes then do not forcibly close the file as other clients 	*/
	/* might still have to write to this OT file					*/
	if ((present_time < sim_duration) &&
		(eos_scheduled 	== OPC_FALSE))
		{
		/* Write the trace message									*/							
		if (op_prg_odb_ltrace_active ("ip_security_ot") == OPC_TRUE)
			op_prg_odb_print_major ("ip_security_ot_file_close_eos: Closing the OT file before actual simulation end time", OPC_NIL);
	
		/* If OT writer exist then close the Writer and the ot file	*/
		/* Close the writer and set its pointer as nil				*/
		Oma_Ot_Writer_Close (sec_ot_writer_ptr);
		sec_ot_writer_ptr = OPC_NIL;
		FOUT;
		}
			
	/* If OT writer exist then close the Writer and the ot file		*/
	if (sec_ot_writer_ptr == OPC_NIL)
		FOUT;
		
	/* Decrement the OT file Close scheduled counter				*/
	close_file = ip_security_ot_file_open_count_decrement ();
	
	/* If the counter is more then 0 then do not close the file		*/
	/* yet and exit here. As this means that there are more tables	*/
	/* to be written before the file should be closed				*/	
	if (close_file == OPC_FALSE)
		{
		/* Write the trace message										*/							
		if (op_prg_odb_ltrace_active ("ip_security_ot") == OPC_TRUE)
			{
			sprintf (msg_str, "ip_security_ot_file_close_eos: Not Closing the OT file as open counter = %d", ot_file_open_scheduled_counter);
			op_prg_odb_print_major (msg_str, OPC_NIL);
			}
		FOUT;
		}
	
	/* Write the trace message										*/							
	if (op_prg_odb_ltrace_active ("ip_security_ot") == OPC_TRUE)
		op_prg_odb_print_major ("ip_security_ot_file_close_eos: Closing the OT file", OPC_NIL);
		
	/* If OT writer exist then close the Writer and the ot file		*/
	/* Close the writer and set its pointer as nil					*/
	Oma_Ot_Writer_Close (sec_ot_writer_ptr);
	sec_ot_writer_ptr = OPC_NIL;
	
	FOUT;
	}
	
static void
ip_security_ot_file_close ()
	{
	Boolean			close_file = OPC_FALSE;
	char			msg_str [256];
	
	/* This function is a cover function to ip_security_ot_writer_close		*/
	/* in oms_ot.ex.c and is called at end of simulation to close	*/
	/* the OT file													*/	
	FIN (ip_security_ot_file_close ());
	
	/* If OT writer exist then close the Writer and the ot file		*/
	if (sec_ot_writer_ptr == OPC_NIL)
		FOUT;
	
	/* Decrement the OT file Close scheduled counter				*/
	close_file = ip_security_ot_file_open_count_decrement ();
	
	/* If the counter is more then 0 then do not close the file		*/
	/* yet and exit here. As this means that there are more tables	*/
	/* to be written before the file should be closed				*/	
	if (close_file == OPC_FALSE)
		{
		/* Write the trace message										*/							
		if (op_prg_odb_ltrace_active ("ip_security_ot") == OPC_TRUE)
			{
			sprintf (msg_str, "ip_security_ot_file_close : Not Closing the OT file as open counter = %d", ot_file_open_scheduled_counter);
			op_prg_odb_print_major (msg_str, OPC_NIL);
			}
		FOUT;
		}
	
	/* Write the trace message										*/							
	if (op_prg_odb_ltrace_active ("ip_security_ot") == OPC_TRUE)
		op_prg_odb_print_major ("ip_security_ot_file_close : Closing the OT file", OPC_NIL);
		
	/* If OT writer exist then close the Writer and the ot file		*/
	/* Close the writer and set its pointer as nil					*/
	Oma_Ot_Writer_Close (sec_ot_writer_ptr);
	sec_ot_writer_ptr = OPC_NIL;
	
	FOUT;
	}

static void
ip_security_ot_file_open_count_increment ()
	{
	char			msg_str [256];
	
	FIN (ip_security_ot_file_open_count_increment ());
	
	/* Increment the OT file Open counter							*/
	ot_file_open_scheduled_counter++;
	
	/* Write the trace message										*/							
	if (op_prg_odb_ltrace_active ("ip_security_ot") == OPC_TRUE)
		{
		sprintf (msg_str, "Incrementing counter from %d->%d", (ot_file_open_scheduled_counter - 1), ot_file_open_scheduled_counter);
		op_prg_odb_print_major (msg_str, OPC_NIL);
		}
	
	FOUT;
	}

static Boolean
ip_security_ot_file_open_count_decrement ()
	{
	char			msg_str [256];
	Boolean 		ret_val = OPC_FALSE;
	
	FIN (ip_security_ot_file_open_count_decrement ());
	
	/* Increment the OT file Open counter							*/
	ot_file_open_scheduled_counter--;
	
	/* Write the trace message										*/							
	if (op_prg_odb_ltrace_active ("ip_security_ot") == OPC_TRUE)
		{
		sprintf (msg_str, "Decrementing counter from %d->%d", (ot_file_open_scheduled_counter + 1), ot_file_open_scheduled_counter);
		op_prg_odb_print_major (msg_str, OPC_NIL);
		}
	
	/* If the couter has reached 0 then return True					*/
	if (ot_file_open_scheduled_counter <= 0)
		ret_val = OPC_TRUE;
	else
		ret_val = OPC_FALSE;
		
	FRET (ret_val);
	}


/* ---------- IP Forwarding Table Import related functions ------- */
Compcode
ip_cmn_rte_table_import_from_ot (IpT_Rte_Module_Data* ip_rmd_ptr)
	{
	char 	ot_file_name [256];
	char 	ot_file_path [512];
	Boolean ot_file_found;
	char	table_name [512];
	int 	rte_table_src;
	OmaT_Ot_Reader*	ot_reader_ptr;
	OmaT_Ot_Table*	ot_table_ptr;
	static Boolean  is_error_msg_written = OPC_FALSE;
	
	/** Entry Function to import OT file called by ip_dispatch **/
	FIN (ip_cmn_rte_table_import_from_ot (void));

	/* If an end-station and manet not enabled, quit this function */	
	if ((!ip_rmd_ptr->gateway_status) && (!ip_manet_is_enabled (ip_rmd_ptr)))
		FRET (OPC_COMPCODE_SUCCESS);

	/* OT files are backed up as import_ot_bk */
	strcpy (ot_file_name, "ot_import_bk");

	op_ima_sim_attr_get (OPC_IMA_INTEGER, "IP Routing Table Source", &rte_table_src);

	/* Based on route-table-source attribute, determine OT-name and table-name */	
	if (rte_table_src == 1)
		{
		/* DES */		
		strcpy (table_name, "Performance.IP Forwarding Table at End of Simulation");
		}
	else if (rte_table_src == 2)
		{
		/* FLAN */
		strcpy (table_name, "Performance.IPv4 Forwarding Table");
		}

	/* Obtain handle to OT file */
	ot_file_found = prg_tfile_path_get (ot_file_name,
		PrgC_Tfile_Type_Outtables, ot_file_path, 512);

	if (ot_file_found == PrgC_Compcode_Failure)
		{
		/* Protect against multiple errors */
		if (!is_error_msg_written)
			{
			char temp_str [256];
			char temp_str1[256];
			sprintf (temp_str, 
				"Unable to find %s output table file for this scenario", 
				(rte_table_src == 1)? "DES":"Flow Analysis");

			sprintf (temp_str1,
				"Run %s once and export its routing tables before setting \"IP Routing Table Export/Import\" to import", 
				(rte_table_src == 1) ? "DES" : "Flow Analysis");
			
			is_error_msg_written = OPC_TRUE;
			op_sim_error (OPC_SIM_ERROR_WARNING, temp_str, temp_str1);
			}
		
		FRET (OPC_COMPCODE_FAILURE);
		}
		
	ot_reader_ptr = Oma_Ot_Reader_Open (ot_file_name);
	
	if (ot_reader_ptr == PRGC_NIL)		
		{
		/* Protect against multiple errors */
		if (!is_error_msg_written)
			{
			char temp_str [256];
			char temp_str1[256];
			sprintf (temp_str, 
				"Unable to find %s output table file for this scenario", 
				(rte_table_src == 1)? "DES":"Flow Analysis");

			sprintf (temp_str1,
				"Run %s once and export its routing tables before setting \"IP Routing Table Export/Import\" to import", 
				(rte_table_src == 1) ? "DES" : "Flow Analysis");
			
			is_error_msg_written = OPC_TRUE;
			op_sim_error (OPC_SIM_ERROR_WARNING, temp_str, temp_str1);
			}
		
		FRET (OPC_COMPCODE_FAILURE);
		}
		
	
	/* Obtain handle to forwarding table of this node */
	ot_table_ptr = Oma_Ot_Reader_Table_Get (ot_reader_ptr, "", 
		ip_rmd_ptr->node_name, table_name);
	
	if (ot_table_ptr == PRGC_NIL)
		{
		char temp_str [256];
		sprintf (temp_str, 
			"Unable to find %s forwarding table report for %s node", 
			((rte_table_src == 1) ? "DES":"FLAN"), ip_rmd_ptr->node_name);

		op_sim_error (OPC_SIM_ERROR_WARNING, temp_str, "Export forwarding table report before running simulation");

		FRET (OPC_COMPCODE_FAILURE);
		}
		
	/* Parse FLAN/DES forwarding table */
	ip_cmn_rte_table_from_ot_parse (ip_rmd_ptr, ot_table_ptr);
	
	Oma_Ot_Table_Destroy (ot_table_ptr);
	Oma_Ot_Reader_Close (ot_reader_ptr);	

	
	FRET (OPC_COMPCODE_SUCCESS);
	}
	
static void
ip_cmn_rte_table_from_ot_parse (IpT_Rte_Module_Data* ip_rmd_ptr, OmaT_Ot_Table* ot_table_ptr)
	{
	int				col_cnt, row_cnt, ith_row, jth_col;
	char*			col_val_str = PRGC_NIL;
	char			dest_ntwk_str [256], prefix_len_str [256];
	char*			default_ntwk_str;
	int				str_len_b4_slash, str_len_b4_star;
	Boolean 		error, dest_prefix_invalid, rte_entry_invalid = OPC_FALSE;
	int 			route_pref, metric, prefix_len;
	int 			intf_index;
	Boolean			zero_slash_zero_present = OPC_FALSE;
	InetT_Address	dest_ntwk_addr, next_hop_addr, default_ntwk_addr;
	IpT_Rte_Proc_Id rte_proto_id;

	IpT_Interface_Info* intf_info_ptr;
	IpT_Port_Info 		output_port_info;					
	IpT_Dest_Prefix 	dest_prefix;
	OmaT_Ot_Template*	ot_template_ptr;

	/* Parse each row/column of the fwding table	*/
	/* and insert route entries in DES table.		*/	
	FIN (ip_cmn_rte_table_from_ot_parse (Oma_Ot_Table* ot_table_ptr));

	/* Determine number of rows and columns */	
	ot_template_ptr = Oma_Ot_Table_Template_Get (ot_table_ptr);
	col_cnt = Oma_Ot_Template_Column_Count_Get (ot_template_ptr);
	row_cnt = Oma_Ot_Table_Row_Count_Get (ot_table_ptr);
	
	for (ith_row = 0; ith_row < row_cnt; ith_row ++, rte_entry_invalid = OPC_FALSE)
		{
		for (jth_col = 0; (jth_col < col_cnt) && !rte_entry_invalid; jth_col++)
			{
			Oma_Ot_Table_Cell_Value_Get (ot_table_ptr, ith_row, jth_col, &col_val_str);
		
			/* Get the value of each column in the table */	
			switch (jth_col)
				{
				case 0:
					{	
					/* dest prefix column */

					/* Prefixes are denoted with <ntwk>/<prefix_len> */
					if (strstr (col_val_str, "/") == OPC_NIL)
						{
						/* invalidate this prefix */
						dest_prefix_invalid = OPC_TRUE;
						continue;
						}
					else
						{
						dest_prefix_invalid = OPC_FALSE;
						}
					
					/* Split the string to ntwk and prefix */
					str_len_b4_slash = strcspn (col_val_str, "/");
				
					/* Get the destination prefix */
					strcpy (dest_ntwk_str, col_val_str);
					dest_ntwk_str [str_len_b4_slash] = '\0';
					
					if (strcmp (dest_ntwk_str, "0.0.0.0") == 0)
						zero_slash_zero_present = OPC_TRUE;
					
					/* Get the prefix length */
					strcpy (prefix_len_str, col_val_str + str_len_b4_slash + 1);					
					str_len_b4_star = strcspn (prefix_len_str, "*");
					prefix_len_str [str_len_b4_star] = '\0';
					
					/* convert strings to addr or int */
					dest_ntwk_addr = inet_address_create (dest_ntwk_str, InetC_Addr_Family_v4);
					prefix_len = oms_string_to_int (prefix_len_str, 0, 128, &error);
				
					/* create dest-prefix */
					dest_prefix = ip_cmn_rte_table_dest_prefix_create (dest_ntwk_addr, prefix_len);
					break;
					}
				case 1:
					{
					/* source protocol */
					
					/* handle GOLR */
					/* If GOLR is set, first column states "Gateway of last resort is" 	*/
					/* and this column states "<gtwy_addr> to network <ntwk_addr>"		*/

					/* If GOLR is not set, first column states "Gateway of last resort is" 	*/
					/* and this column states "not set"										*/
					
					if (strstr (col_val_str, "to network"))
						{
						/* Do not attempt to insert GOLR if zero_slash_zero is present */
						if (zero_slash_zero_present)
							continue;
						
						/* If GOLR, get the default_ntwk_str	*/
						/* which is after last blank character 	*/
						default_ntwk_str = strrchr (col_val_str, ' ');
					
						/* Add default ntwk address to common route table */
						default_ntwk_addr = inet_address_create (default_ntwk_str+1, InetC_Addr_Family_v4);						
						ip_cmn_rte_default_network_add (ip_rmd_ptr->ip_route_table, default_ntwk_addr);

						continue;
						}
					
					/* Convert protocol string to proto_id, an internal numeric representation */
					rte_proto_id = ip_cmn_rte_table_proc_id_from_string_get (col_val_str);
					break;
					}
				case 2:
					{
					/* route preference */
					route_pref = oms_string_to_int (col_val_str, 0, 65535, &error);
					
					if (error && (dest_prefix_invalid))
						{
						/* A route entry is considered invalid only if 	*/
						/* dest_prefix and route-pref are invalid 		*/
						
						/* This is to support multi-next hop routes where 	*/
						/* dest-prefix is invalid but rest of the columns	*/
						/* are valid.										*/
						rte_entry_invalid = OPC_TRUE;
						continue;
						}
					else
						{
						rte_entry_invalid = OPC_FALSE;
						}							
					
					break;
					}
				case 3:
					{
					/* metric */
					metric = oms_string_to_int (col_val_str, 0, OPC_INT_INFINITY, &error);
					break;
					}
				case 4:				
					{
					/* next-hop-address */
				
					/* Handle special cases */	
					if (strcmp (col_val_str, "LSP") == 0)
						{
						output_port_info.intf_tbl_index = IPC_INTF_TBL_INDEX_LSP;
						next_hop_addr = inet_address_copy (InetI_Default_v4_Addr);
						}
					else if (strcmp (col_val_str, "N/A"))
						{
						next_hop_addr = inet_address_create (col_val_str, InetC_Addr_Family_v4);
						}
					
					break;
					}
				case 5:
					{
					/* next-hop-node */
					break;
					}
				case 6:
					{
					/* outgoing interface name */
					
					/* remote next hop */
					if (strcmp (col_val_str, "Unresolved") == 0)
						{
						output_port_info = ip_rte_port_info_create (IPC_INTF_INDEX_INVALID, OPC_NIL);
						}
					/* Null0 next-hop */
					else if (strcmp (col_val_str, "Null0") == 0)
						{						
						output_port_info = ip_rte_port_info_create (IPC_INTF_TBL_INDEX_NULL0, col_val_str);
						next_hop_addr = inet_address_copy (InetI_Null0_Next_Hop_Addr);
						}
					/* resolved next hop */
					else
						{
						inet_rte_is_local_intf_name (col_val_str, ip_rmd_ptr, &intf_index,
							&intf_info_ptr, InetC_Addr_Family_v4);
				
						if (intf_index > inet_rte_num_interfaces_get (ip_rmd_ptr))
							{
							rte_entry_invalid = OPC_TRUE;
							break;
							}

						output_port_info = ip_rte_port_info_from_tbl_index (ip_rmd_ptr, intf_index);
						}					
					
					break;
					}
				case 7:
					{
					/* outgoing lsp */
					if (output_port_info.intf_tbl_index == IPC_INTF_TBL_INDEX_LSP)
						output_port_info.output_info.intf_name = prg_string_copy (col_val_str);
					
					break;
					}
				default:
					{
					break;
					}
				} /* end of switch (end of one column) */
		
			} /* end of one row  */

		if (!rte_entry_invalid)
			Inet_Cmn_Rte_Table_Entry_Add (ip_rmd_ptr->ip_route_table, (void*) OPC_NIL,
				dest_prefix, next_hop_addr, output_port_info, metric, rte_proto_id, route_pref);
		
		} /* end of all rows  */

	FOUT;
	}

static IpT_Rte_Proc_Id 
ip_cmn_rte_table_proc_id_from_string_get (char* src_routing_protocol)	
	{
	Boolean is_string_split = OPC_FALSE, error;
	int i, str_b4_space, process_id;
	IpT_Rte_Proc_Id rte_proc_id;
	char proto_name_str [256], process_id_str [256];

	/* Determine routing process id from a string */	
	FIN (ip_cmn_rte_table_proc_id_from_string_get (char* src_routing_protocol));
	
	for (i=0; i < IpC_Dyn_Rte_Number; i++)
		{
		if (strcmp (src_routing_protocol, IpC_Dyn_Rte_Prot_Names [i]) == 0)
			{
			/* if there is a direct match, it should be a protocol	*/
			/* which does not support multiple processes 			*/
			
			rte_proc_id = IP_CMN_RTE_TABLE_UNIQUE_ROUTE_PROTO_ID (i, IPC_NO_MULTIPLE_PROC);
			break;
			}
		else if (strcmp (src_routing_protocol, "EBGP") == 0)
			{
			/* Make an exception for EBGP as FLAN inserts routes as EBGP 	*/
			/* whereas DES stores routes as BGP.							*/	
			rte_proc_id = IP_CMN_RTE_TABLE_UNIQUE_ROUTE_PROTO_ID (IPC_DYN_RTE_BGP, IPC_NO_MULTIPLE_PROC);
			break;
			}
		else
			{
			/* string in format <protocol> <proc_id> */

			/* Split the protocol string once for every invocation of this function */
			if (!is_string_split)
				{
				str_b4_space = strcspn (src_routing_protocol, " ");
			
				if (str_b4_space == 0)
					{
					/* error condition */
					rte_proc_id = IP_CMN_RTE_TABLE_UNIQUE_ROUTE_PROTO_ID (IPC_DYN_RTE_CUSTOM, IPC_NO_MULTIPLE_PROC);
					break;
					}
				else
					{
					strcpy (proto_name_str, src_routing_protocol);
					proto_name_str [str_b4_space] = '\0';
					strcpy (process_id_str, src_routing_protocol + str_b4_space + 1);				
					process_id = oms_string_to_int (process_id_str, 0, 65535, &error);
					}
				
				is_string_split = OPC_TRUE;
				}
			
			/* Try matching split protocol name with standard names */
			if (strcmp (proto_name_str, IpC_Dyn_Rte_Prot_Names [i]) == 0)
				{
				rte_proc_id = IP_CMN_RTE_TABLE_UNIQUE_ROUTE_PROTO_ID (i, process_id);
				break;
				}
			}
		}
	
	FRET (rte_proc_id);
	}
				
				
	

