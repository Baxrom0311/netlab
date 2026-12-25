/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/ip/ip_vrf_table.ex.c (38536 bytes, 1098 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/****************************************/
/*      Copyright (c) 1987-2008			*/
/*      by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

/** ip_vrf_table.ex.c					**/
/** API's to construct, change, add, or	**/
/** delete VRF: VPN Routing and			**/
/**  Forwarding	Table 					**/

/** Include directives.					**/
#include	<opnet.h>
#include	<ip_addr_v4.h>
#include	<ip_rte_v4.h>
#include	<ip_cmn_rte_table.h>
#include 	<string.h>
#include 	<oms_tan.h>
#include	<stdlib.h>
#include	<ip_notif_log_support.h>
#include	<ip_rte_support.h>
#include	<ip_sim_attr_cache.h>
#include  	<ip_vrf_table.h>
#include	<bgp.h>
#include	<mpls_support.h>
#include	<mpls_path_support.h>
#include 	<oms_log_support.h>
#include 	<ip_acl_support.h>
#include 	<oms_string_support.h>

/** Internally Callable Procedures.	**/
static void
ip_vrf_notification_log_init (void);

static void
ip_vrf_route_target_not_valid (char* route_target_str);

static void 
ip_vrf_misconfig_log_write (const char* node_name, const char* vrf_name, const char* reason_str);

IpT_Route_Distinguisher* 
ip_vrf_rd_from_string_create (const char* rd_str, Boolean* error_ptr);


/* Simulation notification log handle.			*/
Log_Handle	ip_vrf_config_log_handle;

/* Protocol error notification log handles.		*/
Log_Handle	ip_vrf_prot_log_handle;

static Pmohandle	port_mpls_info_pmh;

static void
ip_vrf_table_route_targets_parse (Objid vrf_row_objid, IpT_Vrf_Table* vrf_rte_table)
	{
	List						import_rt_list, export_rt_list;
	int							rt_config_number		= 0;
	Objid						rt_config_objid;
	Objid						next_rt_row_objid;
	int							list_index_i 			= 0;
	char						rt_str [256];
	OpT_uInt64					rt_ext_comm, *rt_ext_comm_ptr;
	Boolean						error;
	IpT_Rte_Target_Type			rt_action;
	int							temp_rt_action			= OPC_INT_UNDEF;

	/** Parse the route target attribute and created extended community lists	**/
	/** for the import and export targets.										**/
	FIN (ip_vrf_table_route_targets_parse ());

	/* Get the Route Targets For this VRF Table				*/
	op_ima_obj_attr_get (vrf_row_objid, "Route Target", &rt_config_objid);
	
	/* Get the number of Route Targets						*/
	rt_config_number = op_topo_child_count (rt_config_objid, OPC_OBJTYPE_GENERIC);

	op_prg_list_init (&import_rt_list);
	op_prg_list_init (&export_rt_list);
	
	for (list_index_i = 0; list_index_i < rt_config_number; list_index_i++)
		{
		/* Get the handel to next Row in the Configs		*/
		next_rt_row_objid = op_topo_child (rt_config_objid, OPC_OBJTYPE_GENERIC, list_index_i);
		
		/* Get the VPN Name 								*/ 
		op_ima_obj_attr_get (next_rt_row_objid , "Route Target", rt_str);

		rt_ext_comm = ip_acl_comm_number_from_string_create (rt_str, OPC_TRUE /* interpret as RT */, &error);

		if (error)
			{
			/* Write sim log about invalid RT.	*/
			ip_vrf_route_target_not_valid (rt_str);
			continue;
			}

#ifndef OPD_NO_DEBUG
		if (op_prg_odb_ltrace_active ("ip_vrf"))
			{
			char*	comm_str;
			comm_str = ip_acl_comm_num_to_string (rt_ext_comm);
			op_prg_odb_print_major ("Route target", comm_str, OPC_NIL);
			op_prg_mem_free (comm_str);
			}
#endif
		
		/* Get the Route Target action 						*/ 
		op_ima_obj_attr_get (next_rt_row_objid , "Action", &temp_rt_action);
		rt_action = (IpT_Rte_Target_Type) temp_rt_action;
			
		/* Add to import and/or export lists, based on the specified action.	*/
		if ((IpC_Rte_Target_Import_Export == rt_action) ||
			(IpC_Rte_Target_Export == rt_action))
			{
			rt_ext_comm_ptr = (OpT_uInt64 *) op_prg_mem_alloc (sizeof (OpT_uInt64));
			*rt_ext_comm_ptr = rt_ext_comm;		
			op_prg_list_insert (&export_rt_list, rt_ext_comm_ptr, OPC_LISTPOS_TAIL);
			}
		
		if ((IpC_Rte_Target_Import_Export == rt_action) ||
			(IpC_Rte_Target_Import == rt_action))
			{
			rt_ext_comm_ptr = (OpT_uInt64 *) op_prg_mem_alloc (sizeof (OpT_uInt64));
			*rt_ext_comm_ptr = rt_ext_comm;	
			op_prg_list_insert (&import_rt_list, rt_ext_comm_ptr, OPC_LISTPOS_TAIL);
			}
		}

	/* Convert the temporary lists into BgpT_Community_Lists.	*/
	/* We may have only an import list or only an export list,	*/
	/* in some special cases (like Hub-Spoke topology.			*/
	if (op_prg_list_size (&import_rt_list) > 0)
		vrf_rte_table->import_rt_comm_lptr = ip_vrf_bgp_comm_list_from_list_create (&import_rt_list);
	
	if (op_prg_list_size (&export_rt_list) > 0)
		vrf_rte_table->export_rt_comm_lptr = ip_vrf_bgp_comm_list_from_list_create (&export_rt_list);
	FOUT;
	}

IpT_Vrf_Table*
ip_vrf_table_create (Objid node_objid, char* vrf_name, IpT_Rte_Module_Data* iprmd_ptr)
	{
	IpT_Vrf_Table*				vrf_rte_table;
	Objid 						vrf_config_objid;
	Objid						next_row_objid;
	int							vrf_config_number		= 0;
	char						vrf_name_str [256];
	char						temp_rd_str [256];
	int							list_index 				= 0;
	static Boolean				first_time				= OPC_TRUE;						
	char						export_policy_str [256], import_policy_str [256];
	Boolean						error;
	IpT_Rte_Proc_Id 			redist_routeproc_id;
	int*						metric_ptr;	
	char						msg_str [512];
	MplsT_Label_Space_Handle	label_space_handle;

	/** Allocate memory for an IpT_Vrf_Table object 				**/
	/** and return a pointer to it.									**/
	/** NOTE:	If a VRF table already exist for this				**/
	/** 		Vrf name then this function will return				**/
	/** 		the pointer to the existing VRF Table  				**/
	FIN (ip_vrf_table_create (Objid node_objid, char* vrf_name));

	/* Initialize pooled memory handles, the first time this 		*/
	/* function is called.											*/
	if (first_time)
		{
		port_mpls_info_pmh = op_prg_pmo_define ("MplsT_Port_Output_Info", sizeof (MplsT_Port_Output_Info), 16);
		first_time = OPC_FALSE;
			
		/* Initialize the RVRF Notification Logs						*/
		ip_vrf_notification_log_init ();
		}

	/* Initialize table so that we return NIL if a table cannot be created	*/
	/* due to misconfiguration.												*/
	vrf_rte_table = OPC_NIL;
		
	/* Get the VRF Configurations								*/
	op_ima_obj_attr_get (node_objid, "ip.VRF Instances", &vrf_config_objid);
	
	/* Get the number of VPNs		 							*/
	vrf_config_number = op_topo_child_count (vrf_config_objid, OPC_OBJTYPE_GENERIC);
	
	for (list_index = 0; list_index < vrf_config_number; list_index++)
		{
		/* Get the handel to next Row in the Configs			*/
		next_row_objid = op_topo_child (vrf_config_objid, OPC_OBJTYPE_GENERIC, list_index);
		
		/* Get the VPN Name 									*/ 
		op_ima_obj_attr_get (next_row_objid , "VRF Name", vrf_name_str);
		
		/* Skip VRFs that do not have the given name.	*/
		if (strcmp (vrf_name_str, vrf_name) != 0)
			continue;
		
		/************************************/
		/* VRF TABLE STRUCTURE				*/
		/************************************/
		
		/* Allocate memory.									*/
		vrf_rte_table = (IpT_Vrf_Table*) op_prg_mem_alloc (sizeof (IpT_Vrf_Table));
						
		/* Initialize the Route Distinguisher				*/
		vrf_rte_table->route_distinguisher	= OPC_NIL;
		vrf_rte_table->export_policy_ptr	= OPC_NIL;
		vrf_rte_table->import_policy_ptr	= OPC_NIL;
		vrf_rte_table->export_rt_comm_lptr	= OPC_NIL;
		vrf_rte_table->import_rt_comm_lptr	= OPC_NIL;
			
		/************************************/
		/* ROUTE DISTINGUISHER				*/
		/************************************/
		
		/* Get the Route Distinguisher for this entry			*/
		op_ima_obj_attr_get (next_row_objid , "Route Distinguisher <ASN/IP:nn>", temp_rd_str);
			
		vrf_rte_table->route_distinguisher = ip_vrf_rd_from_string_create (temp_rd_str, &error);
		if (error)
			{
			/* Invalid route distinguisher.	*/
			sprintf (msg_str, "Invalid route distinguisher \"%s\"", temp_rd_str);
			ip_vrf_misconfig_log_write (iprmd_ptr->node_name, vrf_name, msg_str);
			op_prg_mem_free (vrf_rte_table);
			FRET (OPC_NIL);
			}
		
#ifndef OPD_NO_DEBUG
		if (op_prg_odb_ltrace_active ("ip_vrf"))
			{
			char	rd_str [64];
			ip_vrf_rd_print (rd_str, vrf_rte_table->route_distinguisher);
			op_prg_odb_print_major ("Route Distinguisher", rd_str, OPC_NIL);
			}
#endif			

		/************************************/
		/* ROUTE TARGETS / POLICIES			*/
		/************************************/
		
		/* If the device is not a Juniper device, then only route targets must be configured.	*/
		/* Export/import policies are supported only on Juniper devices.						*/

		if ((OPC_NIL == iprmd_ptr->vendor_name) || (strcmp (iprmd_ptr->vendor_name, "Juniper Networks") != 0))
			{
			ip_vrf_table_route_targets_parse (next_row_objid, vrf_rte_table);
			} 
		else
			{
			/* This is a Juniper device. Policies may be configured.	*/
			op_ima_obj_attr_get_str (next_row_objid, "Export Policies", 256, export_policy_str);
			if (strcmp (export_policy_str, "Not Configured") != 0)
				vrf_rte_table->export_policy_ptr = Ip_Rte_Map_From_Label_Get (iprmd_ptr->rte_map_table, export_policy_str);
			
			op_ima_obj_attr_get_str (next_row_objid, "Import Policies", 256, import_policy_str);
			if (strcmp (import_policy_str, "Not Configured") != 0)
				vrf_rte_table->import_policy_ptr = Ip_Rte_Map_From_Label_Get (iprmd_ptr->rte_map_table, import_policy_str);

			/* If either of the policies was not configured, the device may be running a 	*/
			/* default policy. Default policies are nothing but a VRF target name set 		*/
			/* export, import or both.														*/
			if ((strcmp (import_policy_str, "Not Configured") == 0)	||
				(strcmp (export_policy_str, "Not Configured") == 0))
				ip_vrf_table_route_targets_parse (next_row_objid, vrf_rte_table);
			}

		/* VRF lite support: In VRF lite implementations, no targets or policies will be configured.	*/
		/* So, do not ignore such configurations.														*/
		/* Note that a VRF can do only import or only export in some cases,		*/
		/* e.g. a hub-spoke topology.											*/	
		if ((OPC_NIL == vrf_rte_table->import_rt_comm_lptr) &&
			(OPC_NIL == vrf_rte_table->export_rt_comm_lptr) &&
			(OPC_NIL == vrf_rte_table->export_policy_ptr) &&
			(OPC_NIL == vrf_rte_table->import_policy_ptr))
			{
			/*
			ip_vrf_misconfig_log_write (iprmd_ptr->node_name, vrf_name, "VRF with neither policies nor route targets");
			op_prg_mem_free (vrf_rte_table); 
			FRET (OPC_NIL); 
			*/
			}
	
		/*************/
		/* VRF Label */	
		/*************/
		else
			{
			/* This has policies or targets, which implies that this is an MPLS VPN (RFC 2547/4364).	*/
			/* If MPLS is not configured, this VRF cannot be supported.									*/
			if (!ip_mpls_is_enabled (iprmd_ptr))
				{
				FRET (OPC_NIL);
				}
			else
				{
				vrf_rte_table->vrf_label = (MplsT_Label *) op_prg_mem_alloc (sizeof (MplsT_Label));
				label_space_handle = mpls_label_space_handle_get (iprmd_ptr, MPLSC_VPN_LABEL_SPACE_INDEX);
				*(vrf_rte_table->vrf_label) = mpls_new_label_allocate (label_space_handle);
				mpls_support_ilm_build_for_vpn_label (iprmd_ptr, label_space_handle, *(vrf_rte_table->vrf_label), IPC_ADDR_INVALID, IPC_INTF_INDEX_INVALID);
				}
			}

		vrf_rte_table->vrf_name = prg_string_copy (vrf_name);

		vrf_rte_table->ip_cmn_rte_table_ptr = ip_cmn_rte_table_create (node_objid,
			iprmd_ptr, 
			vrf_rte_table /* pointer to the VRF table to which the route table belongs */);

		if ((OPC_NIL != iprmd_ptr->vendor_name) && (strcmp (iprmd_ptr->vendor_name, "Juniper Networks") == 0))
			{
			/* For Juniper devices, there will be no other redistribution configuration.	*/
			/* That is a part of the policy. In order to run the policy on routes entering	*/
			/* the VRF, we need to configure redistribution from all protocols into BGP.	*/
			redist_routeproc_id = IP_CMN_RTE_TABLE_UNIQUE_ROUTE_PROTO_ID (IPC_DYN_RTE_BGP, 
			IPC_NO_MULTIPLE_PROC); 
			
			/* Set the metric to a special value that signifies that the IGP metric must be	*/
			/* used. If the user wants a different metric, that must be enforced in the 	*/
			/* policy.																		*/		
			metric_ptr = (int *) op_prg_mem_alloc (sizeof (int));
			*metric_ptr = IpC_Use_Igp_Metric;
			
			ip_cmn_rte_table_redist_from_all_configure (node_objid, vrf_rte_table->ip_cmn_rte_table_ptr, 
				redist_routeproc_id, metric_ptr, OPC_TRUE /* redist from dir-conn also */);
			}

		break;
		}
				
	FRET (vrf_rte_table);
	}

IpT_Port_Info
ip_vrf_entry_port_info_create (IpT_Address next_hop,	
								MplsT_NHLFE* top_nhlfe_ptr,
								MplsT_Label* bottom_label_ptr,
								int outgoing_intf,
								IpT_Rte_Module_Data* iprmd_ptr) 
								
	{
	IpT_Port_Info				port_info;	
	MplsT_Port_Output_Info*		mpls_info_ptr;
	
	/* This Function adds an entry to the passed vrf table	*/
	FIN (ip_vrf_entry_port_info_create);

	/* If MPLS is not enabled on this node, inform the user.	*/
	if (!ip_mpls_is_enabled (iprmd_ptr))
		{
		ip_vrf_mpls_not_enabled_log_write ();
		port_info.intf_tbl_index = IPC_INTF_INDEX_INVALID;
		FRET (port_info);
		}

	/* Labels are located per VRF at time zero. So bottom label is always expected to be	*/
	/* available at the time of port info creation.											*/	
	if (MPLSC_NULL_LABEL == *bottom_label_ptr)
		op_sim_end ("Error in ip_vrf_entry_port_info_create", "Bottom label is NULL", "", "");

	/* The port info structure contains the top and bottom NHLFEs.	*/
	port_info.intf_tbl_index = IPC_INTF_TBL_INDEX_MPLS;
	mpls_info_ptr = (MplsT_Port_Output_Info *) op_prg_pmo_alloc (port_mpls_info_pmh);
	mpls_info_ptr->bottom_label = *bottom_label_ptr;
	mpls_info_ptr->top_nhlfe_ptr = top_nhlfe_ptr;
	mpls_info_ptr->ref_count = 1;
	port_info.output_info.mpls_info_ptr = mpls_info_ptr;

	/* TODO:RK Do we need to increment the ref count of the NHLFEs? Is there a copy proc for the same?	*/
	
	#ifndef OPD_NO_DEBUG
	/* Write trace information							*/
	if (op_prg_odb_ltrace_active ("ip_vrf"))
		{
		char 						msg1 [256];
		char 						msg2 [256];
		char 						msg3 [256];
		char 						next_hop_addr_str [IPC_ADDR_STR_LEN];
		ip_address_print (next_hop_addr_str, next_hop);
		sprintf (msg1, "Next Hop:		%s", next_hop_addr_str);
		sprintf (msg2, "Bottom Label = %d", *bottom_label_ptr);

		/* Top NHLFE may be OPC_NIL for locally connected customers.	*/
		if (OPC_NIL == top_nhlfe_ptr)
			strcpy (msg3, "Top Label = UNDEF");
		else
			sprintf (msg3, "Top Label = %d", top_nhlfe_ptr->outgoing_label);
		
		op_prg_odb_print_major ("Creating port info with label information", msg1, msg2, msg3, OPC_NIL);
		}
	#endif
	
	FRET (port_info);
	}

Compcode
ip_vrf_table_route_delete (IpT_Vrf_Table* vrf_table, IpT_Address dest, IpT_Address mask, IpT_Rte_Proc_Id proto)
	{
	Compcode					retcode		= OPC_COMPCODE_FAILURE;
	char 						msg1 [256];
	char 						msg2 [256];
	char 						dest_addr_str [64];
	
	/** Find and delete THE MATCHING ENTRY from the IP		**/
	/** route table. On success return OPC_COMPCODE_SUCCESS	**/
	/** otherwise, return OPC_COMPCODE_FAILURE.				**/
	/** An entry is characterized by its destination, mask	**/
	/** and source protocol values.							**/
	FIN (ip_vrf_table_route_delete ());
	
	/* Write trace information							*/
	if (op_prg_odb_ltrace_active ("ip_vrf"))
		{
		sprintf (msg1, "VRF:		%s", vrf_table->vrf_name);
		ip_address_print (dest_addr_str, dest);
		sprintf (msg2, "Destination:	%s", dest_addr_str);
		op_prg_odb_print_major ("Deleting route from VRF Table", msg1, msg2, OPC_NIL);
		}
	
	/* Call the func to delete route from IP Cmn Rte Table	*/
	retcode = Ip_Cmn_Rte_Table_Route_Delete (ip_vrf_table_cmn_rte_table_get (vrf_table), dest, mask, proto);
	
	FRET (retcode);
	}


Compcode
ip_vrf_table_entry_delete (IpT_Vrf_Table* vrf_table, IpT_Address dest, IpT_Address mask, 
								IpT_Address next_hop, IpT_Rte_Proc_Id proto)
	{
	Compcode					retcode		= OPC_COMPCODE_FAILURE;
	char 						msg1 [256];
	char 						msg2 [256];
	char 						msg3 [256];
	char 						dest_addr_str [64];
	char 						next_hop_addr_str [64];
	
	/* This function will delete a next hop entry for given destination   	*/
	/* The destination (route entry) will not be altered, only at attempt 	*/
	/* to delete the next hop entry that matches the parm given				*/
	FIN (ip_vrf_table_entry_delete (route_table, dest, mask, next_hop, proto));

	/* Write trace information							*/
	if (op_prg_odb_ltrace_active ("ip_vrf"))
		{
		sprintf (msg1, "VRF:		%s", vrf_table->vrf_name);
		ip_address_print (dest_addr_str, dest);
		sprintf (msg2, "Destination:	%s", dest_addr_str);
		ip_address_print (next_hop_addr_str, next_hop);
		sprintf (msg3, "Next Hop:		%s", next_hop_addr_str);
		op_prg_odb_print_major ("Deleting entry from VRF Table", msg1, msg2, msg3, OPC_NIL);
		}
	
	/* Call function to delete a particular entry from Cmn Rte Table		*/	
	retcode = Ip_Cmn_Rte_Table_Entry_Delete (ip_vrf_table_cmn_rte_table_get (vrf_table), dest, mask, next_hop, proto);

	FRET (retcode);
	}

Compcode 			
ip_vrf_table_lookup (IpT_Vrf_Table* vrf_table, IpT_Address dest_addr, MplsT_Label* top_label_ptr, MplsT_Label* bottom_label_ptr, 
							int* out_intf_index, IpT_Address* next_hop_addr, MplsT_NHLFE** top_nhlfe_pptr, MplsT_NHLFE** bottom_nhlfe_pptr)

	{
	static const IpT_Rte_Proc_Id direct_routes_proto_id = IP_CMN_RTE_TABLE_UNIQUE_ROUTE_PROTO_ID (IPC_DYN_RTE_DIRECTLY_CONNECTED, IPC_NO_MULTIPLE_PROC);
	static const IpT_Rte_Proc_Id local_routes_proto_id = IP_CMN_RTE_TABLE_UNIQUE_ROUTE_PROTO_ID (IPC_DYN_RTE_LOCAL, IPC_NO_MULTIPLE_PROC);
	Compcode					compcode;
	IpT_Port_Info				port_info;
	IpT_Rte_Proc_Id				src_proto;
	
	/** Given a next hop entry from the VRF table, return the correct outgoing	**/
	/** interface and next IP hop address. If the destination is reachable from	**/
	/** a local CE, the next hop info is present in the bottom label, and the 	**/
	/** top label will not be present. If the destination is connected to a 	**/
    /** remote PE, then the top label contains the lsp to use.					**/
	FIN (ip_vrf_table_lookup (vrf_table, dest_addr, top_label_ptr, bottom_label_ptr,  out_intf_index, next_hop_addr, top_nhlfe_pptr));

	/* Use cmn rte table API to get the port info etc.	*/
	compcode = ip_cmn_rte_table_recursive_lookup (OPC_TRUE, ip_vrf_table_cmn_rte_table_get (vrf_table), dest_addr, next_hop_addr, &port_info, &src_proto, OPC_NIL);
	
	if (OPC_COMPCODE_SUCCESS == compcode)
		{
		if (ip_rte_port_info_contains_mpls_info (&port_info))	
			{
			/* This is a route to a remote VPN site. Get the top and bottom label information.	*/
			ip_vrf_port_info_mpls_switching_info_get (&port_info, out_intf_index, next_hop_addr, top_label_ptr, bottom_label_ptr, top_nhlfe_pptr,
			   bottom_nhlfe_pptr, vrf_table->ip_cmn_rte_table_ptr->iprmd_ptr);

			/* For single hop destinations controlled by LDP, the next hop address	*/
			/* will be set to invalid. In that case, the destination address must 	*/
			/* used as the next hop address.										*/
			if (ip_address_equal (*next_hop_addr, IPC_ADDR_INVALID))
				*next_hop_addr = ip_address_copy (dest_addr);
			}
		else
			{
			/* This is a route to a local VRF site. Get the outgoing interface from the port info.	*/
			*out_intf_index = ip_rte_intf_tbl_index_from_port_info_get	(vrf_table->ip_cmn_rte_table_ptr->iprmd_ptr, port_info);
		
			/* There is one (bottom) label allocated per VRF.	*/
			*bottom_label_ptr = ip_vrf_table_vrf_label_get (vrf_table);
			
			*bottom_nhlfe_pptr = OPC_NIL; 	
		
			*top_label_ptr = MPLSC_NULL_LABEL;
			*top_nhlfe_pptr = OPC_NIL;

			if ((direct_routes_proto_id == src_proto) || (local_routes_proto_id == src_proto))
				*next_hop_addr = ip_address_copy (dest_addr);
			}
		}

	FRET (compcode);
	}
	
Boolean
ip_vrf_table_entry_exists (IpT_Vrf_Table* vrf_table, IpT_Address dest, IpT_Address mask, int admin_distance)
	{
	Boolean 					entry_exist	= OPC_FALSE;
	
	/** Returns a OPC_TRUE if an entry associated with a 	**/
	/** certain destination network address, mask and		**/
	/** administrative distance exists, otherwise returns	**/
	/** OPC_FALSE.											**/
	FIN (ip_vrf_table_entry_exists (route_table, dest, mask, admin_distance));

	/* Call a function to chect if the entry is there in	*/
	/* the Rte Table										*/
	entry_exist = Ip_Cmn_Rte_Table_Entry_Exists (ip_vrf_table_cmn_rte_table_get (vrf_table), dest, mask, admin_distance);

	FRET (entry_exist);
	}



/* Update the entry in VRF table									*/
void
ip_vrf_table_entry_update (IpT_Rte_Module_Data* iprmd_ptr, IpT_Address next_bgp_hop_addr, MplsT_NHLFE* top_nhlfe_ptr, int new_metric)
	{
 	IpT_Vrf_Table*				vrf_rte_table;
	int							i,j, num_entries, num_routes;
	IpT_Next_Hop_Entry *		next_hop_ptr;
	int							vrf_index, num_vrfs;
	IpT_Cmn_Rte_Table_Entry* 	route_entry;

	
	/* This function updates the status of entry in					*/
	/* VRF table													*/
	/* We are using metric of a next hop entry as its status in		*/
	/* VRF table. It can be set to active or inactive				*/
							
	FIN (ip_vrf_table_entry_update ());
	
	num_vrfs = ip_vrf_table_num_vrfs_get (iprmd_ptr);

	for (vrf_index = 0; vrf_index < num_vrfs; vrf_index++)
		{
		/* Get the VRf table from the hash table				*/
		vrf_rte_table = ip_vrf_table_for_vrf_index_get (iprmd_ptr, vrf_index);
	
		if (vrf_rte_table != OPC_NIL)
			{
			/* Get the number of entries in the table.			*/
			num_entries = ip_cmn_rte_table_num_entries_get (ip_vrf_table_cmn_rte_table_get (vrf_rte_table), InetC_Addr_Family_v4);
				
			/* Loop over the route table for further processing	*/
			for (i = 0; i < num_entries; i++)
				{
				/* Access the i'th entry in the route table.	*/
				route_entry = ip_cmn_rte_table_access (ip_vrf_table_cmn_rte_table_get (vrf_rte_table), i, InetC_Addr_Family_v4); 
					
				/* Get the number of route for this entry		*/
				num_routes = op_prg_list_size (route_entry->next_hop_list);
					
				/* Loop through all the routes and update		*/
				/* the metric if there is a match				*/
				for (j = 0; j < num_routes; j++)
					{
					/* Get next bgp hop info					*/
					next_hop_ptr = (IpT_Next_Hop_Entry*) op_prg_list_access (route_entry->next_hop_list, j);
						
					if (ip_address_equal (inet_ipv4_address_get (next_hop_ptr->next_hop), next_bgp_hop_addr))
						{
#ifndef OPD_NO_DEBUG
						/* Write trace information							*/
						if (op_prg_odb_ltrace_active ("ip_vrf"))
							{
							char 						msg1 [256];
							char 						msg2 [256];
							char 						msg3 [256];
							char 						msg4 [256];
							char 						next_hop_addr_str [64];
							sprintf (msg1, "VRF:		%s", ip_vrf_table_name_get (vrf_rte_table));
							ip_address_print (next_hop_addr_str, next_bgp_hop_addr);
							sprintf (msg2, "Next Hop:		%s", next_hop_addr_str);
							sprintf (msg3, "Old Route Metric:		%d", next_hop_ptr->route_metric);
							sprintf (msg4, "New Route Metric:		%d", new_metric);
							op_prg_odb_print_major ("Adding new entry to VRF Table", msg1, msg2, msg3, msg4, OPC_NIL);
							}
#endif						
							
						next_hop_ptr->port_info.output_info.mpls_info_ptr->top_nhlfe_ptr = top_nhlfe_ptr;
						next_hop_ptr->route_metric = new_metric;
						}
					}
				}
			}
		}
	FOUT;
	}
		

IpT_Vrf_Table*
ip_vrf_table_get (const char* vrf_name, IpT_Rte_Module_Data* iprmd_ptr)
	{
	int				num_vrfs, vrf_index;
	IpT_Vrf_Table*	vrf_table;
	char*			vrf_rte_table = OPC_NIL;
	
	FIN (ip_vrf_table_get (vrf_name, iprmd_ptr));

	if (!ip_node_is_pe (iprmd_ptr))
		FRET (OPC_NIL);
			
	num_vrfs = ip_vrf_table_num_vrfs_get (iprmd_ptr);

	for (vrf_index = 0; vrf_index < num_vrfs; vrf_index++)
		{
		vrf_table = ip_vrf_table_for_vrf_index_get (iprmd_ptr, vrf_index);
		vrf_rte_table = ip_vrf_table_name_get (vrf_table);
		if (vrf_rte_table != OPC_NIL)
			{
			if (strcmp (vrf_name, vrf_rte_table) == 0)
				FRET (vrf_table);
			}
		}
	FRET (OPC_NIL);
	}

	
IpT_Vrf_Table* 
ip_vrf_table_from_list (List* vrf_table_lptr, const char* vrf_name)
	{
	int				vrf_index, num_vrfs;
	IpT_Vrf_Table*	vrf_table;
	
	/** Retrieves VRF of a given name from a list of VRFs.	**/
	/** Used in ip_dispatch at the time of building the 	**/
	/** VRF array.											**/
	FIN (ip_vrf_table_from_list (vrf_table_lptr));

	num_vrfs = op_prg_list_size (vrf_table_lptr);

	for (vrf_index = 0; vrf_index < num_vrfs; vrf_index++)
		{
		vrf_table = (IpT_Vrf_Table *) op_prg_list_access (vrf_table_lptr, vrf_index);

		/* Name has matched. Return table.	*/
		if (strcmp (vrf_table->vrf_name, vrf_name) == 0)
			FRET (vrf_table);
		}

	/* No match.	*/

	FRET (OPC_NIL);
	}
	

Boolean
ip_vrf_table_rd_compare (IpT_Route_Distinguisher* first_route_distinguisher, IpT_Route_Distinguisher* second_route_distinguisher)
	{
	/** Compare the two given route distinguishers and return	**/
	/** -1 if the first one is smaller							**/
	/** 0 if they are equal, and								**/
	/** 1 if the first one is larger.							**/
	FIN (ip_vrf_table_rd_compare (first_route_distinguisher, second_route_distinguisher));
	
	/* First check whether route distinguishers are valid.		*/
	if (first_route_distinguisher == OPC_NIL && second_route_distinguisher == OPC_NIL)
		{
		FRET (0);
		}
	else if (first_route_distinguisher == OPC_NIL)
		{
		FRET (-1);
		}
	else if (second_route_distinguisher == OPC_NIL)
		{
		FRET (1);
		}
	
	/* Both of them are valid. Compare them.					*/
	if (first_route_distinguisher->type < second_route_distinguisher->type)
		{
		FRET (-1);
		}
	else if (first_route_distinguisher->type > second_route_distinguisher->type)
		{
		FRET (1);
		}
	else
		{
		/* Distinguishers are same type. Compare the AS numbers.*/
		if (first_route_distinguisher->admin_field.as_number < second_route_distinguisher->admin_field.as_number)
			{
			FRET (-1);
			}
		else if (first_route_distinguisher->admin_field.as_number > second_route_distinguisher->admin_field.as_number)
			{
			FRET (1);
			}
		else
			{
			/* Also AS numbers are same. Make the final check.	*/
			if (first_route_distinguisher->assigned_number < second_route_distinguisher->assigned_number)
				{
				FRET (-1);
				}
			else if (first_route_distinguisher->assigned_number > second_route_distinguisher->assigned_number)
				{
				FRET (1);
				}
			}
		}

	/* If we come to this point, then the route distinguishers	*/
	/* are same.												*/
	FRET (0);
	}

/** Internally Callable Procedures.	**/
static void
ip_vrf_notification_log_init (void)
    {
    int				ip_vrf_config_log_limit  	= 32;
    int				ip_vrf_prot_log_limit   	= 32;
    static Boolean	ip_vrf_log_initialized 		= OPC_FALSE;

    /**	Initializes handles used for simulation notification	**/
    /**	logging.  Creates a log handle for each distinct tuple	**/
    /**	(i.e., <Category, Class, Subclass>) -- these handles	**/
    /**	are later used by the mpls models to log messages.		**/
    FIN (ip_vrf_notification_log_init ());

    /*	Create log handles if not already created.				*/
    if (ip_vrf_log_initialized == OPC_FALSE)
		{
		/* Set flag to prevent re-initialization.				*/
		ip_vrf_log_initialized = OPC_TRUE;

		/* Configuration related notification handles.			*/
		ip_vrf_config_log_handle = op_prg_log_handle_create (OpC_Log_Category_Configuration, 
	    							"IP VRF", "Configuration", ip_vrf_config_log_limit);
		
		/* Protocol related log handles							*/
		ip_vrf_prot_log_handle = op_prg_log_handle_create (OpC_Log_Category_Protocol, 
	    							"IP VRF", "Routing Protocol", ip_vrf_prot_log_limit);   
		}

    FOUT;
    }

static void
ip_vrf_route_target_not_valid (char* route_target_str)
	{
	
	FIN (ip_vrf_route_target_not_valid (char* route_target_str));
	
	op_prg_log_entry_write (ip_vrf_config_log_handle,
		"WARNING:\n"
		" Route Target [%s] configured is not a valid		\n"
		" configuration. There may be undesired results 	\n"
		" due to this configuration							\n"	
		"\n"
		"REASON(S):\n"
		" Route Target should consist of two parts 			\n"
		" ASN/IP:Admin No.									\n"
		" 1. Either both parts are not configured			\n"
		" 2. More then two parts configured					\n"
		" 3. Either of the two parts value is bigger then	\n"
		" 	 two to the power sixteen (2 ^ 16)				\n"	
		"\n"	
		"SUGGESTION(S):\n"
		" Configure Route Target [%s] with following format:\n"
		" ASN/IP:Admin No.									\n"
		"\n"
		" Where, ASN and Admin No. are less then two to		\n"
		" the power sixteen (2 ^ 16) 						\n"
		"\n",
		route_target_str, route_target_str);
	
	FOUT;
	}

void
ip_vrf_port_info_mpls_switching_info_get (IpT_Port_Info* port_info_ptr, int* intf_index_ptr, IpT_Address* next_hop_ptr,
	MplsT_Label* top_label_ptr, MplsT_Label* bottom_label_ptr, MplsT_NHLFE** top_nhlfe_pptr, MplsT_NHLFE** bottom_nhlfe_pptr, 
	IpT_Rte_Module_Data* iprmd_ptr)
	{
	/** Retrieve forwarding and label info from port info structure.	**/
	FIN (ip_vrf_port_info_mpls_switching_info_get (args));

	*bottom_label_ptr = ip_rte_port_info_mpls_bottom_label_get (port_info_ptr);
	*top_nhlfe_pptr =  ip_rte_port_info_mpls_top_nhlfe_get (port_info_ptr);

	if (OPC_NIL == *top_nhlfe_pptr)
		{
		/* We always expect a top NHLFE because this function is called only for networks		*/
		/* reachable through remote PEs. But this can be NIL if the LSP to the remote PE fails.	*/
		*intf_index_ptr = IPC_INTF_INDEX_INVALID;
		}
		/* If top label is present, then the destination is connected to a remote PE.	*/
	else
		{
		*top_label_ptr = (*top_nhlfe_pptr)->outgoing_label;
		*intf_index_ptr = (*top_nhlfe_pptr)->outgoing_interface;
		*next_hop_ptr = ip_address_copy ((*top_nhlfe_pptr)->next_hop_address);
		}
	
	FOUT;
	}

int
ip_vrf_index_for_intf_index_get (IpT_Rte_Module_Data* iprmd_ptr, int intf_index)
	{
	IpT_Vrf_Table*		vrf_table_ptr;
	/** Given an interface index, this function returns the position of the	**/
	/** VRF table in the VRF table array maintained in IP module data. It	**/
	/** returns the value zero if the interface is not part of a VRF.		**/
	FIN (ip_vrf_index_for_intf_index_get (iprmd_ptr, intf_index));

	if (ip_node_is_pe (iprmd_ptr))
		{
		/* The VRF table contains the index of the VRF in the IP VRF table array.	*/
		vrf_table_ptr = ip_vrf_table_for_intf_index_get (iprmd_ptr, intf_index);

		if (OPC_NIL != vrf_table_ptr)
			{
			/* A VRF is found. The VRF stores its position in the VRF table array.	*/
			FRET (ip_vrf_table_vrf_index_get (vrf_table_ptr));
			}
		else
			{
			/* The interface does not correspond to a VRF. Return the common RIP table.	*/
			FRET (IPC_VRF_INDEX_NONE);
			}
		}
	else
		{
		FRET (IPC_VRF_INDEX_NONE);
		}
	}

IpT_Vrf_Table*		
ip_vrf_table_from_label_get (IpT_Rte_Module_Data* iprmd_ptr, MplsT_Label label)
	{
	IpT_Vrf_Table*		vrf_table_ptr = OPC_NIL;
	int					num_vrfs, vrf_index;

	/** Given a VRF label, find the VRF table that corresponds to that label.	**/
	/** Return OPC_NIL if a matching VRF table was not found.					**/
	FIN (ip_vrf_table_from_label_get (iprmd_ptr, label));

	if (ip_node_is_pe (iprmd_ptr))
		{
		num_vrfs = iprmd_ptr->vrf_info_ptr->num_vrfs;

		for (vrf_index = 0; vrf_index < num_vrfs; vrf_index++)
			{
			vrf_table_ptr = iprmd_ptr->vrf_info_ptr->vrf_table_array[vrf_index];

			if ((vrf_table_ptr != OPC_NIL) && (*(vrf_table_ptr->vrf_label) == label))
				FRET (vrf_table_ptr);
			}
		}
	FRET (OPC_NIL);
	}

BgpT_Community_List*
ip_vrf_bgp_comm_list_from_list_create (List* comm_number_lptr)
	{
	BgpT_Community_List*		comm_list_ptr;
	int 						num_comms, i;
	BgpT_Community_Number		*comm_number_ptr;
	/** This function takes a list of pointers to BgpT_Community_Number	**/
	/** objects and creates a structure of BgpT_Community_List.			**/
	FIN (ip_vrf_bgp_comm_list_from_list_create ());

	comm_list_ptr = (BgpT_Community_List *) op_prg_mem_alloc (sizeof (BgpT_Community_List));
	comm_list_ptr->num_groups = 1;
	comm_list_ptr->group_array = (BgpT_Community_Group *) op_prg_mem_alloc (sizeof (BgpT_Community_Group));
	comm_list_ptr->group_array [0].permit = OPC_TRUE;
		
	num_comms = op_prg_list_size (comm_number_lptr);
	comm_list_ptr->group_array [0].num_communities = num_comms;
	comm_list_ptr->group_array [0].communities_array = 
					(BgpT_Community_Number *) op_prg_mem_alloc (num_comms * sizeof (BgpT_Community_Number));

	for (i = 0; i < num_comms; i++)
		{
		comm_number_ptr = (OpT_uInt64 *) op_prg_list_remove (comm_number_lptr, PRGC_LISTPOS_HEAD);
		comm_list_ptr->group_array [0].communities_array [i] = (BgpT_Community_Number) *comm_number_ptr;
		op_prg_mem_free (comm_number_ptr);
		}

	FRET (comm_list_ptr);
	}

void
ip_vrf_rd_print (char* rd_str, IpT_Route_Distinguisher* rd_ptr)
	{
	char	admin_field_str [32];
	FIN (ip_vrf_rd_print ());

	if (IpC_Ext_Comm_Type_IP_Addr == rd_ptr->type)
		ip_address_print (admin_field_str, rd_ptr->admin_field.ip_address);
	else
		sprintf (admin_field_str, "%u", rd_ptr->admin_field.as_number);

	sprintf (rd_str, "%s:%u", admin_field_str, rd_ptr->assigned_number);

	FOUT;
	}
			
void 
ip_vrf_info_print (IpT_Vrf_Table* vrf_table_ptr)
	{
	char		msg_str [1024];
	
	/** Prints out configuration info of VRF tables, for debugging purposes.	**/
	FIN (ip_vrf_info_print ());

	ip_vrf_rd_print (msg_str, vrf_table_ptr->route_distinguisher);
	
	printf ("**************************************************************\n");
	printf ("VRF : %s - Route Distinguisher - %s\n", vrf_table_ptr->vrf_name, msg_str);
	printf ("**************************************************************\n\n");

	if (vrf_table_ptr->import_rt_comm_lptr != OPC_NIL)
		{
		printf ("Import Route Target(s): \n");
		ip_acl_bgp_comm_list_print (vrf_table_ptr->import_rt_comm_lptr);

		printf ("Export Route Target(s): \n");
		ip_acl_bgp_comm_list_print (vrf_table_ptr->export_rt_comm_lptr);
		}

	if (vrf_table_ptr->import_policy_ptr != OPC_NIL)
		{
		printf ("Import Policy: %s \n\n", vrf_table_ptr->import_policy_ptr->label);
		printf ("Export Policy: %s \n\n", vrf_table_ptr->export_policy_ptr->label);
		}

	FOUT;
	}

static void 
ip_vrf_misconfig_log_write (const char* node_name, const char* vrf_name, const char* reason_str)
	{
	static OmsT_Log_Handle		oms_log_handle = OMSC_LOG_HANDLE_INVALID;
	
	FIN (ip_vrf_misconfig_log_write ());

		
	/* If this is the first time this function is being called,	*/
	/* initialize the oms log handle.							*/
	if (OMSC_LOG_HANDLE_INVALID == oms_log_handle)
		{
		oms_log_handle = oms_log_handle_create (OpC_Log_Category_Configuration,
			"IP - VRF", "Model_Configuration_Warning", 100, op_sim_time (),
			"WARNING:\n"
			" The following VRF Instances are being ignored due to misconfiguration. The\n"
			" complete list of such instances is given at the end of this message. \n"
			"\n"
			"RESULT(S):\n"
			" These VRFs will not be set up. All routes learnt through the interfaces \n"
			" on which these VRFs are configured will be added to the IP forwarding	\n"
			" table. This may lead to undesired routing behavior.\n"
			"\n"
			"SUGGESTION(S):\n"
			" (1) Please ensure that the route distinguisher, the route targets and/or \n"
			"     the import and export policies are configured correctly. \n"
			" (2) The route distinguisher and the route targets must be of the format  \n"
			"     <AS number:nn> or <IP addr:nn>, where \"nn\" must be a 16-bit integer \n"
			"     represented in the decimal format. \n"
			" (3) The names of the export and import policies must correspond to valid \n"
			"     route-maps configured under IP Routing Parameters -> Route Map Configuration. \n"
			" (4) For Juniper devices, both route targets and export/import policies \n"
			"     may be specified. Any specified import policy will override the import \n"
			"     route target configuration, and any specified export policy will override \n"	
			"     the export route target configuration. \n"
			" (5) For all other devices, only route target configuration is used. Export and \n"
			"     import policies are not read. \n" 
						"\n"
			"     Node Name          VRF Name           Reason\n"
			"     =========          ========           ======\n",
		"");
		}
	
	oms_log_message_append (oms_log_handle, "     %15s    %15s    %s\n", node_name, vrf_name, reason_str);

	FOUT;
	}
	

IpT_Route_Distinguisher* 
ip_vrf_rd_from_string_create (const char* rd_str, Boolean* error_ptr)
	{
	char		*admin_num_str, *assigned_num_str, rd_copy_str [128], *colon_char_ptr;
	int			assigned_num_limit;	
	IpT_Route_Distinguisher* rd_ptr = OPC_NIL;

	/** Creates a route distinguisher from a string. The string can be of the	**/
	/** form "<ip_addr>:<num>" or "<num>:<num>".								**/
	/** RD has a 2 byte type field that can be zero, one or two.				**/
	/** Type 0 RD has a two byte admin number and four byte assigned num.		**/
	/** Type 1 RD has a four byte admin number (an ip address) and a two byte	**/
	/** assigned number. Type 2 RD has a four byte admin num (4 byte AS num)	**/
	/** and a two byte assigned number.											**/
	/** The type field must be deduced from the string.							**/
	FIN (ip_vrf_rd_from_string_create ());
		
	*error_ptr = OPC_FALSE;
	
	/* This function parses the colon notation only.	*/
	if (strchr (rd_str, ':') == OPC_NIL)
		*error_ptr = OPC_TRUE;
	else
		{
		rd_ptr = (IpT_Route_Distinguisher *) op_prg_mem_alloc (sizeof (IpT_Route_Distinguisher));
		
		/* Make a copy to work with.	*/
		strcpy (rd_copy_str, rd_str);

		colon_char_ptr = strchr (rd_copy_str, ':');

		/* Split the string into two strings.	*/
		*colon_char_ptr = '\0';

		admin_num_str = rd_copy_str;
		assigned_num_str = colon_char_ptr + 1;
		
		/****************************************/
		/* ADMIN NUMBER							*/
		/****************************************/
		if (strchr (admin_num_str, '.'))
			{
			/* Admin number is an IP address.	*/
			rd_ptr->type = 1;
			rd_ptr->admin_field.ip_address = ip_address_create (admin_num_str);
			
			/* Only two bytes are available for assigned num.	*/
			assigned_num_limit = IPC_MAX_AS_NUMBER;
			
			if (ip_address_equal (rd_ptr->admin_field.ip_address, IPC_ADDR_INVALID))
				*error_ptr = OPC_TRUE;
			}
		else
			{
			/* If the admin number is not an IP address, then it must be an AS number.	*/
			rd_ptr->admin_field.as_number = oms_string_to_int (admin_num_str, 0 /* min admin number */, INT_MAX, error_ptr);
			if (OPC_FALSE == *error_ptr)
				{
				/* If the admin number is 2 octets, then 4 octets are available for assigned number.	*/
			   if (rd_ptr->admin_field.as_number <= IPC_MAX_AS_NUMBER)
				   {
				   rd_ptr->type = 0;
				   assigned_num_limit = INT_MAX;
				   }
			   else
				   {
				   rd_ptr->type = 2;
				   assigned_num_limit = IPC_MAX_AS_NUMBER;
				   }
				}
			}
		
		/****************************************/
		/* ASSIGNED NUMBER						*/
		/****************************************/
		if (OPC_FALSE == *error_ptr)
			{
			rd_ptr->assigned_number =  oms_string_to_int (assigned_num_str, 0 /* min admin number */, assigned_num_limit, error_ptr);
			}

		if (*error_ptr)
			{
			op_prg_mem_free (rd_ptr);
			rd_ptr = OPC_NIL;
			}
		}

	FRET (rd_ptr);
	}

