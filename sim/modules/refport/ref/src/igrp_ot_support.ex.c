/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/igrp/igrp_ot_support.ex.c (10238 bytes, 255 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/** IGRP Model Suite support package to **/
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

/* OT specific header files 	*/
#include <ip_rte_support.h>
#include <ip_ot_support.h>
#include <igrp_ot_support.h>
#include <oms_ot_support.h>
#include <oma_ot.h>

/* ---- Local Functions ------ */
#if defined (__cplusplus)
extern "C" {
#endif

/* These arrays hold the names of the different columns					*/
/* in the respective table. The arrays will be used for column names	*/
/* while creating the templates, and will also be used as column tags	*/
/* while wrting into the tables											*/
const char*	igrp_rte_table_columns_name_array [] 	= {"ProcessId",
														"DestAddr",						"Magnitude",			"NextHopAddr",
														"NextHopNode",					"OutgoingIfc",			"DelayPart",
														"BandwidthPart"};

typedef enum 
	{IgrpC_Rte_Tbl_Process_Id = 0,			IgrpC_Rte_Tbl_Dest_Address, 		IgrpC_Rte_Tbl_Metric,
	 IgrpC_Rte_Tbl_Next_Hop_Addr,			IgrpC_Rte_Tbl_Next_Hop_Node_Name,	IgrpC_Rte_Tbl_Outgoing_Intf,
	 IgrpC_Rte_Tbl_Delay,					IgrpC_Rte_Tbl_Bw,					IgrpC_Rte_Tbl_Num_Columns /* should remain as last entry 			*/	
	} IgrpT_Rte_Tbl_Table_Column_Index;

static void igrp_ot_rte_table_write (IpT_Rte_Module_Data* iprmd_ptr, IgrpT_Rte_Table* igrp_rte_table_ptr, OmaT_Ot_Table* ot_igrp_rte_table, int as_number);

	
#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* ---- Externally Callable Procedures ---- */
void
igrp_ot_rte_table_export (IgrpT_Rte_Table* igrp_rte_table_ptr, IpT_Rte_Module_Data* iprmd_ptr, char* node_name, int PRG_ARG_UNUSED (code), int as_number)
	{
	OmaT_Ot_Writer* 			ot_writer_ptr 				= OPC_NIL;
	static OmaT_Ot_Template 	*ot_igrp_rte_table_template	= OPC_NIL;
	OmaT_Ot_Table       		*ot_igrp_rte_table			= OPC_NIL;
	OmaT_Ot_Table_Type	    	table_type;
	char						table_name [512]			= " ";
	const char*	igrp_rte_table_columns_title_array [] 	= {	"AS Number",
														"Destination",					"Metric",					"Next Hop Address",
														"Next Hop Node",				"Outgoing Interface",		"Delay (msec)",
														"Bandwidth (Mbps)"};
	
	FIN (igrp_ot_rte_table_export (<args>));
	
	/* Check if we received the valid data								*/
	if ((iprmd_ptr == OPC_NIL) ||
		(igrp_rte_table_ptr == OPC_NIL))
		FOUT;
	
	/* Get the OT file to write into									*/
	ot_writer_ptr =	Oms_Ot_File_Get ();
	
	/* If the OT writer couild not be obtained then exit the function	*/
	if (ot_writer_ptr == OPC_NIL)
		FOUT;
	
	/* If do not yet have the tamplate then get the template for		*/
	/* this table														*/		
	if (ot_igrp_rte_table_template == OPC_NIL)
		ot_igrp_rte_table_template = Oms_Ot_Template_Create_Core (igrp_rte_table_columns_name_array, igrp_rte_table_columns_title_array, IgrpC_Rte_Tbl_Num_Columns);
		
	/* Create the table name for Demand life cycle						*/
	sprintf (table_name, "Performance.Routing Table - IGRP at %d seconds", (int) op_sim_time ());
	
	/* Create the Common Route table for this node						*/
	table_type = OmaC_Table_Type_Site;
	ot_igrp_rte_table = Oma_Ot_Writer_Table_Add (ot_writer_ptr, table_type,
								"", node_name, table_name, 
								ot_igrp_rte_table_template);
		
	/* Write out the RIP Rte Table										*/
	igrp_ot_rte_table_write (iprmd_ptr, igrp_rte_table_ptr, ot_igrp_rte_table, as_number);
		
	/* Destroy the table												*/
	if (ot_igrp_rte_table != OPC_NIL)
		Oma_Ot_Table_Destroy (ot_igrp_rte_table);
	
	FOUT;
	}

/* ---- Internally Callable Procedures ---- */
static void
igrp_ot_rte_table_write (IpT_Rte_Module_Data* iprmd_ptr, IgrpT_Rte_Table* igrp_rte_table_ptr, OmaT_Ot_Table* ot_igrp_rte_table, int as_number)
	{
	int             			i_count 			= 0; 
	int             			i					= 0; 
    int             			num_rte_entries		= 0;
	int             			num_routes			= 0;
	char						addr_str [64];
    IgrpT_Destination* 			ith_rte_entry_ptr	= OPC_NIL;
	List*						copy_bgp_rte_lptr	= OPC_NIL;
	char                		tmp_str [OMSC_HNAME_MAX_LEN];
	IpT_Address					invalid_ip_addr;
	IgrpT_Route*				ith_route_ptr 		= OPC_NIL;
	Boolean						row_written 		= OPC_FALSE;
	Objid						node_objid			= OPC_OBJID_INVALID;
	OmaT_Ot_Hot_Link*			next_hop_node_name_hl_ptr = OPC_NIL;
	IpT_Interface_Info*			iface_info_ptr 		= OPC_NIL;
		
	/* This function writes out all entries for this routing table	*/
	FIN (igrp_ot_rte_table_write (<args>));
	
	/* Copy the List of Routes										*/
	copy_bgp_rte_lptr = op_prg_list_create ();
	
	/* If there is not route list then do not do anything			*/
	if (igrp_rte_table_ptr->dest_ptr_array == OPC_NIL)
		FOUT;
	
	/* Create the invalid IP address to eliminate printing of		*/
	/* default address entries										*/
	invalid_ip_addr = ip_address_create ("0.0.0.0");
	
	/* Get the number of Route entries								*/
	num_rte_entries = igrp_rte_table_ptr->num_entries;
 
	/* Write out the AS Number										*/
	sprintf (tmp_str, "%d", as_number);
	Oma_Ot_Table_Cell_Value_Set (ot_igrp_rte_table, igrp_rte_table_columns_name_array [IgrpC_Rte_Tbl_Process_Id], tmp_str);
		
	/* loop through all the route entries and write them to OT rpts	*/
	for (i_count = 0; i_count < num_rte_entries; i_count ++)
		{
		/* Initialize the route entry								*/
		ith_rte_entry_ptr = OPC_NIL;
			
		/* Initialize the flag to know if row has been written to	*/
		/* the table												*/
		row_written = OPC_FALSE;
			
		/* Get the next route entry									*/
		ith_rte_entry_ptr = (IgrpT_Destination*) igrp_rte_table_ptr->dest_ptr_array [i_count];
		
		/* If the route entry is not available or dest address is	*/
		/* invalid then continue with next route entry				*/
		if ((ith_rte_entry_ptr == OPC_NIL) ||
			(ip_address_equal (ith_rte_entry_ptr->dest_net_addr, invalid_ip_addr)))
			continue;
		
		/* Write out only if the route is valid, else continue.		*/
		if (ith_rte_entry_ptr->valid == OPC_FALSE)
			continue;
		
		/* Write the Destination Network Address					*/
		ip_address_print (addr_str, ith_rte_entry_ptr->dest_net_addr);
		Oma_Ot_Table_Cell_Value_Set (ot_igrp_rte_table, igrp_rte_table_columns_name_array [IgrpC_Rte_Tbl_Dest_Address], addr_str);
	
		/* Get the number of routes available to this network		*/	
		num_routes = op_prg_list_size (ith_rte_entry_ptr->route_lptr);

		/* Print all the routes										*/
		for (i = 0; i < num_routes; i++)
			{
			/* Initialize the route pointer							*/
			ith_route_ptr = OPC_NIL;
			
			/* Get the next route available							*/
			ith_route_ptr = (IgrpT_Route*) op_prg_list_access (ith_rte_entry_ptr->route_lptr, i);
		
			/* If the route entry is not valid then continue		*/
			if (ith_route_ptr == OPC_NIL)
				continue;
			
			/* Print out the metric for this route.					*/
			sprintf (tmp_str, "%.f", ith_route_ptr->metric);
			Oma_Ot_Table_Cell_Value_Set (ot_igrp_rte_table, igrp_rte_table_columns_name_array [IgrpC_Rte_Tbl_Metric], tmp_str);
			
			/* Print out the Next Hop Address.						*/
			if (ip_address_equal (ith_route_ptr->next_net_addr, invalid_ip_addr))
				strcpy (addr_str, "Local Address");
			else
				{
				ip_address_print (addr_str, ith_route_ptr->next_net_addr);
				
				/* Get the next hop node id and name						*/
				node_objid = ip_address_to_nodeid (ith_route_ptr->next_net_addr);		
				}
			
			/* Write out the Next Hop Address.						*/
			Oma_Ot_Table_Cell_Value_Set (ot_igrp_rte_table, igrp_rte_table_columns_name_array [IgrpC_Rte_Tbl_Next_Hop_Addr], addr_str);
		
			/* If next-hop-node-name is valid, create a hot-link	*/
			if (strcmp (addr_str, "Local Address"))
				{
				if (node_objid != OPC_OBJID_INVALID)
					{
					oms_tan_hname_get (node_objid, tmp_str);
					Oma_Ot_Table_Cell_Value_Set (ot_igrp_rte_table, igrp_rte_table_columns_name_array [IgrpC_Rte_Tbl_Next_Hop_Node_Name], tmp_str);
					
					/* Create and set hot-link to next-hop-node-name	*/	
					next_hop_node_name_hl_ptr = Oma_Ot_Hot_Link_Create ();					
					Oma_Ot_Hot_Link_Object_Set (next_hop_node_name_hl_ptr, tmp_str);
					Oma_Ot_Table_Cell_Hot_Link_Set (ot_igrp_rte_table, igrp_rte_table_columns_name_array [IgrpC_Rte_Tbl_Next_Hop_Node_Name], next_hop_node_name_hl_ptr);
					Oma_Ot_Hot_Link_Destroy (next_hop_node_name_hl_ptr);
					
					/* Print out the out interface for this route.			*/
					iface_info_ptr = (IpT_Interface_Info*) ip_rte_intf_tbl_access (iprmd_ptr, ith_route_ptr->out_intf_index);
					Oma_Ot_Table_Cell_Value_Set (ot_igrp_rte_table, igrp_rte_table_columns_name_array [IgrpC_Rte_Tbl_Outgoing_Intf], iface_info_ptr->full_name);
					}
				else
					{
					/* Write unresolved for node name and outiface		*/ 
					Oma_Ot_Table_Cell_Value_Set (ot_igrp_rte_table, igrp_rte_table_columns_name_array [IgrpC_Rte_Tbl_Next_Hop_Node_Name], "Unresolved");
					Oma_Ot_Table_Cell_Value_Set (ot_igrp_rte_table, igrp_rte_table_columns_name_array [IgrpC_Rte_Tbl_Outgoing_Intf], "Unresolved");
					}
				}
						
			/* Print out the delay for this route.					*/
			sprintf (tmp_str, "%.2f", ith_route_ptr->delay/100.0);
			Oma_Ot_Table_Cell_Value_Set (ot_igrp_rte_table, igrp_rte_table_columns_name_array [IgrpC_Rte_Tbl_Delay], tmp_str);
			
			/* Print out the bandwidth for this route.				*/
			/* The bandwidth is normalized by dividing 10^7 Kbps	*/			
			/* with the intf bandwidth metric. But it must be 		*/
			/* printed in Mbps. Perform the necessary conversion.	*/
			sprintf (tmp_str, "%.3f", IGRPC_BW_NORMALIZATION_FACTOR_KBPS/ith_route_ptr->bandwidth/1000.0);
			Oma_Ot_Table_Cell_Value_Set (ot_igrp_rte_table, igrp_rte_table_columns_name_array [IgrpC_Rte_Tbl_Bw], tmp_str);
			
			/* Write out the row constructed to BGP rte table		*/
			Oma_Ot_Table_Row_Write (ot_igrp_rte_table);
			
			/* Set the flag that row has been written to the table	*/
			row_written = OPC_TRUE;
			}
		
		/* Write out the row constructed to IGRP rte table			*/
		if (row_written == OPC_FALSE)
			Oma_Ot_Table_Row_Write (ot_igrp_rte_table);
		}
			
	FOUT;
	}
