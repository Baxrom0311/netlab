/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/igrp/igrp_support.ex.c (7956 bytes, 205 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/** igrp_support.ex.c						**/
/** IGRP model support package		        **/

/****************************************/
/*		Copyright (c) 1987-2008		*/
/*     by OPNET Technologies, Inc.     	*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/


/** Include directives.			**/
#include <opnet.h>
#include <string.h>
#include <ip_addr_v4.h>
#include <ip_cmn_rte_table.h>
#include <ip_notif_log_support.h>
#include <ip_rte_support.h>
#include <igrp.h>
#include <igrp_notif_log_support.h>

Compcode 
igrp_support_rte_entry_alter (IgrpT_Route* route_ptr, int set_attr, int set_oper, const void* value_ptr)
	{
	int*					int_value_ptr;
	
	/* This function is used to alter a IGRP route table entry based on the attribute to be altered (set_attr) 	*/
	/* the way in which it is to be altered (set_oper) and the value that will be used to alter it (value_ptr)	*/
	FIN (igrp_support_rte_entry_alter (IgrpT_Route* route_ptr, int set_attr, int set_oper, void* value_ptr));
	
	/* If a NIL pointer if entered for the rte pointer, return failure */
	if (route_ptr == OPC_NIL || value_ptr == OPC_NIL)
		FRET (OPC_COMPCODE_FAILURE);
		
	switch (set_attr)
		{
		/* In this case the the metric of the route will be altered */
		case IpC_Rte_Map_Set_Attr_Metric:
		case IpC_Rte_Map_Set_Attr_Igrp_Eigrp_Metric:
			{
			/* If attribute is metric, the value_ptr is assumed to be int array */
			int_value_ptr = (int*) value_ptr;
			
			/* If the operation specifies to change the attribute, set the value given */
			if (set_oper == IpC_Rte_Map_Set_Oper_SetAs)
				{
				route_ptr->bandwidth 	= int_value_ptr [IpC_Rte_Map_Metric_Comp_Band];
				route_ptr->delay		= int_value_ptr [IpC_Rte_Map_Metric_Comp_Delay];
				route_ptr->reliability  = int_value_ptr [IpC_Rte_Map_Metric_Comp_Rel];
				route_ptr->load			= int_value_ptr [IpC_Rte_Map_Metric_Comp_Load];
				route_ptr->mtu			= int_value_ptr [IpC_Rte_Map_Metric_Comp_MTU];
				
				/* Restrict the metrics within the max range.	*/
				if (route_ptr->delay > IGRPC_MAX_DELAY)
					route_ptr->delay = IGRPC_MAX_DELAY;
				
				if (route_ptr->reliability > IGRPC_MAX_RELIABILITY)
					route_ptr->reliability = IGRPC_MAX_RELIABILITY;
				
				if (route_ptr->load > IGRPC_MAX_LOAD)
					route_ptr->load = IGRPC_MAX_LOAD;
				
				if (route_ptr->mtu > IGRPC_MAX_MTU)
					route_ptr->mtu = IGRPC_MAX_MTU;
				}
			else
				{
				/* Unrecognized set operation */
				FRET (OPC_COMPCODE_FAILURE);
				}
			
			/* If this has been reached, the value has been set properly */
			FRET (OPC_COMPCODE_SUCCESS);
			}
	  	default:
			{
			/* Write a sim log message */
			ip_nl_rte_map_invalid_set_log_write ("IGRP", set_attr, set_oper);
			break;
			}
			
		/* End of switch */	
		}
	FRET (OPC_COMPCODE_FAILURE);
	}

Boolean
igrp_support_rte_entry_match (IgrpT_Destination* rte_entry_ptr, IpT_Rte_Map_Match_Info* match_info_ptr, 
								IpT_Acl_Table* PRG_ARG_UNUSED (as_path_table), IpT_Acl_Table* PRG_ARG_UNUSED (comm_table), 
								IpT_Acl_Table* PRG_ARG_UNUSED (acl_table), IpT_Acl_Table* PRG_ARG_UNUSED (prefix_table), IpT_Acl_Pre_Override* override)
	{
	int					int_value;
	IgrpT_Route*		route_ptr		= OPC_NIL	;
	Boolean				is_match		= OPC_FALSE;
	IpT_Address			addr_mask;
	
	/* This function is used to provide match to a IGRP route table entry */
	FIN (igrp_support_rte_entry_match (<args>));

	/* Use the ith match condition to check for a match */
	switch (match_info_ptr->match_property)
		{
		case (IpC_Rte_Map_Match_Property_None):
			/* Nothing being compared, indicate match */
			is_match = OPC_TRUE;
			
			break;
		case (IpC_Rte_Map_Match_Property_IpAddress):
			/* Get the subnet mask for this address							*/
			addr_mask = ip_default_smask_create (rte_entry_ptr->dest_net_addr);
			
			/* Call the function that will perform the match.			*/
			is_match = ip_rte_map_ip_address_match (rte_entry_ptr->dest_net_addr,
												addr_mask, match_info_ptr, override);

			break;
		case (IpC_Rte_Map_Match_Property_Next_Hop):
			/* Must get the first entry of the route list and return the next hop */
			route_ptr = (IgrpT_Route*) op_prg_list_access (rte_entry_ptr->route_lptr, OPC_LISTPOS_HEAD);
			
			/* Now we must determine if we are using an Ext. Access List, Prefix List, or an explicit address and mask */
			/* Call the function that will perform the match.			*/
			/* Subnet mask doesn't make sense over here. Just set it to	*/
			/* an invalid value.										*/
			is_match = ip_rte_map_ip_address_match (route_ptr->next_net_addr, IPC_ADDR_INVALID, match_info_ptr, override);

			break;
	  	case (IpC_Rte_Map_Match_Property_Metric):
			/* Must get the first entry of the route list and return the next hop */
			route_ptr = (IgrpT_Route*) op_prg_list_access (rte_entry_ptr->route_lptr, OPC_LISTPOS_HEAD);
			
			/* We are matching based on the Metric, obtain the Metric of the route entry */
			int_value = route_ptr->metric;
			
			/* We must determine if the Metric of the route entry matches the given metric */
			is_match = (match_info_ptr->match_term.match_int == int_value);

			break;
		/* In this case the route type, 'internal' or 'external', of the entry must be returned */
		case IpC_Rte_Map_Match_Property_Route_Type:
			/* Check if the route is external */
			if (rte_entry_ptr->learnt_from != IgrpC_Net_Learned_External)
				int_value = IpC_Rte_Map_Route_Type_Int;
			else
				int_value = IpC_Rte_Map_Route_Type_Ext;
			
			/* We must determine if the Route Type of the route entry matches the given route type */
			is_match = (match_info_ptr->match_term.match_int == int_value);
			
			break;
	  	default:
			/* Write a sim log message */
			ip_nl_rte_map_invalid_match_log_write ("IGRP", match_info_ptr->match_property, match_info_ptr->match_condition);
			break;
			
		/* End of switch */	
		}
	FRET (is_match);
	}

Compcode		
Igrp_Support_Cmn_Rte_Table_Entry_Add (IpT_Cmn_Rte_Table* route_table,	void* src_obj_ptr,
											IpT_Address dest_addr, IpT_Address subnet_mask, 
											IpT_Address next_hop_addr, IpT_Port_Info port_info, 
											int metric, IpT_Rte_Proc_Id proto, int admin_distance,
											InetT_Prefix_Distance**	per_prefix_dist_arr_pptr,
											int per_prefix_dist_array_size)
	{
	Compcode				ret_value = OPC_COMPCODE_SUCCESS;
	InetT_Subnet_Mask		inet_dest_smask;
	InetT_Address			inet_dest_addr, inet_dest_masked_addr;
	
	/* This function is a cover function to "Ip_Cmn_Rte_Table_Entry_Add"	*/
	/* This function first apply any per-prefix admin distance or filters	*/
    /* and then call "Ip_Cmn_Rte_Table_Entry_Add" aith new distance values 	*/
	FIN (Igrp_Support_Cmn_Rte_Table_Entry_Add (<args>));

	/* If per-prefix admin distance	is configured apply it and check if		*/
    /* per-prefix filter passes the route									*/
	if ((per_prefix_dist_arr_pptr != OPC_NIL) && (per_prefix_dist_array_size > 0))
		{
		/* Get Inet masked address from available IpT_Address and mask		*/
		inet_dest_addr			= inet_address_from_ipv4_address_create (dest_addr);
		inet_dest_smask   		= inet_smask_from_ipv4_smask_create (subnet_mask);
		inet_dest_masked_addr 	= inet_address_mask (inet_dest_addr, inet_dest_smask);
		
		ret_value = ip_rte_support_prefix_distance_obtain (per_prefix_dist_arr_pptr, per_prefix_dist_array_size, 
															inet_dest_masked_addr, inet_dest_smask, &admin_distance);
		}

	/* If per-prefix config do not exist for this update or if this prefix 	*/
	/* succeeded the filter then add to common rte table					*/
	if (ret_value == OPC_COMPCODE_SUCCESS)	
		{
		/* Finally call the "Ip_Cmn_Rte_Table_Entry_Add" to add prefix to	*/
		/* IP Common Route Table											*/
		ret_value = Ip_Cmn_Rte_Table_Entry_Add (route_table,src_obj_ptr,
													dest_addr, subnet_mask, next_hop_addr,
													port_info, metric, proto, admin_distance);
		}
	
	FRET (ret_value);
	}
