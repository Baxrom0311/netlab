/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/ip/ip_rte_table_v4.ex.c (34385 bytes, 925 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/****************************************/
/*     Copyright (c) 1987-2008	*/
/*	by OPNET Technologies, Inc.	*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

/* ip_rte_table_v4.ex.c: Support file for ip_dispatch process model	*/
/* This file implements services for static routing tables in IP.	*/

/***** Includes *****/
#include <opnet.h>
#include <string.h>

/* IP specific header files. */
#include <ip_cmn_rte_table.h>
#include <ip_addr_v4.h>
#include <ip_rte_v4.h>
#include <ip_rte_support.h>
#include <ip_rte_table_v4.h>
#include <ip_rte_support.h>
#include <ip_notif_log_support.h>
#include <mpls_support.h>
#include <mpls_path_support.h>
#include <ip_vrf_table.h>
#include <bgp.h>
#include <oms_tan.h>
#include <mobile_ip_support.h>

char* ip_null0_intf_name = "Null0";

static InetT_Address
ip_rte_next_hop_str_parse (const char* next_addr_str, InetT_Addr_Family addr_family, IpT_Rte_Module_Data* iprmd_ptr);

/***** Functions *****/
IpT_Rte_Table*
ip_rte_table_create (IpT_Rte_Module_Data* iprmd_ptr)
	{
	IpT_Rte_Table*		ip_static_rte_table;

	/** Create an empty static routing table.			**/

	FIN (ip_rte_table_create (iprmd_ptr));

	/* Create the IP Static Routing Table */
	ip_static_rte_table = (IpT_Rte_Table *) op_prg_mem_alloc (sizeof (IpT_Rte_Table));

	/* If IPv4 is enabled on this node, create the list of	*/
	/* resolved and unresolved static routes.				*/
	if (ip_rte_node_ipv4_active (iprmd_ptr))
		{
		ip_static_rte_table->resolved_static_route_lists[InetC_Addr_Family_v4] = op_prg_list_create ();
		ip_static_rte_table->unresolved_static_route_lists[InetC_Addr_Family_v4] = op_prg_list_create ();
		}
	else
		{
		ip_static_rte_table->resolved_static_route_lists[InetC_Addr_Family_v4] = OPC_NIL;
		ip_static_rte_table->unresolved_static_route_lists[InetC_Addr_Family_v4] = OPC_NIL;
		}
		
	/* If IPv6 is enabled on this node, create the list of	*/
	/* resolved and unresolved static routes.				*/
	if (ip_rte_node_ipv6_active (iprmd_ptr))
		{
		ip_static_rte_table->resolved_static_route_lists[InetC_Addr_Family_v6] = op_prg_list_create ();
		ip_static_rte_table->unresolved_static_route_lists[InetC_Addr_Family_v6] = op_prg_list_create ();
		}
	else
		{
		ip_static_rte_table->resolved_static_route_lists[InetC_Addr_Family_v6] = OPC_NIL;
		ip_static_rte_table->unresolved_static_route_lists[InetC_Addr_Family_v6] = OPC_NIL;
		}
	
	FRET (ip_static_rte_table);
	}

Compcode inet_rte_addr_contained_in_local_networks (InetT_Address lookup_addr, InetT_Addr_Family addr_family, 
	IpT_Cmn_Rte_Table* route_table, IpT_Port_Info* port_info_ptr)
    {
    /* This function looks up a specified address in the router's directly connected routes         */
    /* This function has been written to replace the function inet_rte_addr_local_network           */
    /* This is so, because in cases like MANET, a directly connected route may exist with /32       */
    /* or /128 no matter what interface configuration is. Hence an explicit route table lookup      */
    /* is needed to determine if the specified address is really contained in router's directly */
    /* attached networks.                                                                                                                                           */
        
    InetT_Address                           next_hop_addr;
    IpT_Rte_Proc_Id                         src_proto;
    IpT_Cmn_Rte_Table_Entry*        		route_entry_ptr;
        
    FIN (inet_rte_addr_contained_in_local_networks (...));
       
    /* Initialize the port_info */
    *port_info_ptr = ip_rte_port_info_create (IPC_INTF_INDEX_INVALID, OPC_NIL);
        
    /* Lookup the above dest_prefix in the routing table                                                                            */
    if (inet_cmn_rte_table_lookup (route_table, lookup_addr, &next_hop_addr, 
        port_info_ptr, &src_proto, &route_entry_ptr) == OPC_COMPCODE_SUCCESS)
        {
        /* Return success if the source protocol is Direct                                                                              */
        if ((IP_CMN_RTE_TABLE_ROUTEPROC_PROTOCOL (route_entry_ptr->route_src_proto) == IpC_Dyn_Rte_Directly_Connected) ||
			(IP_CMN_RTE_TABLE_ROUTEPROC_PROTOCOL (route_entry_ptr->route_src_proto) == IpC_Dyn_Rte_Local)) 
            {
            FRET (OPC_COMPCODE_SUCCESS);
            }

        /* If the source routing protocol is anything other than Direct, it is a failure                */
		/* Since the routing table lookup would have filled the port info, it is important to undo it	*/
		*port_info_ptr = ip_rte_port_info_create (IPC_INTF_INDEX_INVALID, OPC_NIL);
        FRET (OPC_COMPCODE_FAILURE);
        }
        
    FRET (OPC_COMPCODE_FAILURE);
    }

void
ip_rte_table_parse (Objid table_objid, IpT_Cmn_Rte_Table* route_table, 
	IpT_Rte_Module_Data* iprmd_ptr, InetT_Addr_Family addr_family)
	{
	int						num_entries, entry_index;
	Objid					entry_objid;
	char					dest_addr_str [IPC_ADDR_STR_LEN];
	char					subnet_mask_str [IPC_ADDR_STR_LEN];
	char					next_addr_str [1024];
	int						admin_weight;
	InetT_Address			dest_intf_addr, next_addr;
	IpT_Address				ipv4_subnet_mask;
	InetT_Subnet_Mask		subnet_mask;
	IpT_Port_Info			port_info;
	IpT_Rte_Table*			ip_static_rte_table;
	IpT_Interface_Info*		ip_intf_ptr;
	Boolean					rte_entry_status;
	char			 		vpn_name_str [256];
	Boolean					vpn_site 			= OPC_FALSE;
	IpT_Vrf_Table*		 	vrf_table			= OPC_NIL;
	Boolean					null0_next_hop;
	int						prefix_len;
	IpT_Dest_Prefix			dest_prefix;
	IpT_Rte_Table_Entry*	src_route_ptr;
	
	/** Parse the static routing table comp. attr. and for	*/
	/** entry therein, add a corresponding entry in the		*/
	/** common routing table for this node.					*/
	FIN (ip_rte_table_parse (table_objid, route_table, iprmd_ptr, addr_family));

	/* Get the size of the table. */
	num_entries = op_topo_child_count (table_objid, OPC_OBJTYPE_GENERIC);

	/* If there are no entries in the table, return OPC_NIL	*/
	if (0 == num_entries)
		{
		FOUT;
		}
		
	/* Set the Static route entry match funtion in IP module memory */
	/* Do this before inserting the routes so that any route-map	*/
	/* configured for the redistribution will use the correct match	*/
	/* proc.														*/	
	ip_rte_map_callbacks_register (IPC_DYN_RTE_STATIC,
										(IpT_Rte_Map_Entry_Match_Proc)  ip_rte_table_static_entry_match,
										OPC_NIL /* no set proc */);
	ip_rte_rpl_callbacks_register (IPC_DYN_RTE_STATIC,
										ip_rte_rpl_static_entry_match, OPC_NIL);
	ip_rte_print_proc_register (IPC_DYN_RTE_STATIC,
	   									(IpT_Rte_Entry_Print_Proc) ip_rte_table_static_entry_print);	
		

	/* Get a handle to the IP static routing table.			*/
	ip_static_rte_table = iprmd_ptr->ip_static_rte_table;
	
	/* Loop through each entry, and add it to the table. */
	for (entry_index = 0; entry_index < num_entries; entry_index++)
		{
		/* Initialize flags */
	    rte_entry_status 	= OPC_TRUE;
		vpn_site 			= OPC_FALSE;
		vrf_table 			= OPC_NIL;
		null0_next_hop		= OPC_FALSE;

		/* Get current entry. */
		entry_objid = op_topo_child (table_objid, OPC_OBJTYPE_GENERIC, entry_index);

		/* For IPv4 static routing tables, read in the		*/
		/* VRF name also.									*/
		if (InetC_Addr_Family_v4 == addr_family)
			{
			/* Get the VPN Name 								*/ 
			op_ima_obj_attr_get_str (entry_objid, "VRF Name", sizeof (vpn_name_str), vpn_name_str);
			
			/* Check if this static route belongs to			*/
			/* a VPN Site then enable the VPN Site Flag			*/
			if (strcmp (vpn_name_str, "None") != 0)
				{
				/* Make Sure that MPLS is enabled on this node	*/
				/* If yes parse other information for this		*/
				/* entry and mark it as VPN site else			*/
				/* ignore it and continue with the next entries	*/
				if (ip_mpls_is_enabled (iprmd_ptr) && ip_node_is_pe (iprmd_ptr))
					vpn_site = OPC_TRUE;
				else
					continue;
				}
			}
		
		/* Get attributes from entry. */
		op_ima_obj_attr_get_str (entry_objid, "Destination Address", sizeof (dest_addr_str), dest_addr_str);
		op_ima_obj_attr_get_str (entry_objid, "Next Hop", sizeof (next_addr_str), next_addr_str);
		op_ima_obj_attr_get_int32 (entry_objid, "Administrative Weight", &admin_weight);
				
		/* Convert address strings into the form	*/
		/* in which they are stored and operated on	*/
		/* as address objects.						*/
		dest_intf_addr = inet_address_create (dest_addr_str, addr_family);
		
		/* Perform validity check  before reading subnet mask. Default subnet 	*/
		/* masks can be created only for legal unicast addresses.				*/
		if ((! inet_address_valid (dest_intf_addr)) || inet_address_is_multicast (dest_intf_addr)) 
			{
			continue;
			}

		/* Read in the subnet mask. The attribute name will be		*/
		/* different for IPv4 and IPv6.								*/
		if (InetC_Addr_Family_v4 == addr_family)
			{
			op_ima_obj_attr_get_str (entry_objid, "Subnet Mask", sizeof (subnet_mask_str), subnet_mask_str);
			if (strcmp (subnet_mask_str, IPC_RTE_TABLE_SMASK_CLASS_BASED) == 0) 
				{
				ipv4_subnet_mask = ip_default_smask_create (inet_ipv4_address_get (dest_intf_addr));
				subnet_mask = inet_default_smask_create (dest_intf_addr);
				}
			else
				{
				ipv4_subnet_mask = ip_address_create (subnet_mask_str);
				subnet_mask = inet_smask_from_ipv4_smask_create (ipv4_subnet_mask);
				}
			}
		else
			{
			/* The subnet mask will be specified as a prefix length */
			op_ima_obj_attr_get_int32 (entry_objid, "Prefix Length", &prefix_len);

			/* Convert the prefix length to a subnet mask.			*/
			subnet_mask = inet_smask_from_length_create (prefix_len);
			}

		next_addr = ip_rte_next_hop_str_parse (next_addr_str, addr_family, iprmd_ptr);
		
		/* Check for validity of mask and next hop.	*/
		if (! inet_smask_valid (subnet_mask) || ! inet_address_valid (next_addr))
			continue;
		
		/* Get the port_info to reach the next hop.				*/
		if (inet_address_equal (next_addr, InetI_Null0_Next_Hop_Addr))
			{
			port_info = ip_rte_port_info_create (IPC_INTF_TBL_INDEX_NULL0, ip_null0_intf_name);
			}
		else
			{
			if (OPC_COMPCODE_SUCCESS == inet_rte_addr_contained_in_local_networks (next_addr, addr_family, route_table, &port_info))
				{
				/* The next hop is directly connected, check if	*/
				/* this is a tunnel interface.					*/
				ip_intf_ptr = inet_rte_intf_tbl_access_by_port_info (iprmd_ptr, port_info);

				if (ip_rte_intf_is_tunnel (ip_intf_ptr))
					{
					/* Accept routes that use tunnel interfaces as	*/
					/* the next hop.								*/
					rte_entry_status = OPC_TRUE;
					
					/* If this is a point to multipoint tunnel, e.g.*/
					/* IPv6 (6to4), then the next hop address will	*/
					/* have to be decided when routing the packet.	*/
					/* Set the next hop to an invalid address to	*/
					/* indicate this.								*/
					if (ip_rte_intf_tunnel_is_point_to_multipoint_v6 (ip_intf_ptr))
						{
						/* Destroy the existing address.			*/
						inet_address_destroy (next_addr);
						next_addr = INETC_ADDRESS_INVALID;
						}
					}
				}
			}
		
		dest_prefix = ip_cmn_rte_table_dest_prefix_create (dest_intf_addr, subnet_mask);

		/* VPN routes go into the VRF table.						*/
		if (vpn_site == OPC_TRUE)
			{
			/* This route belongs to a VPN, enter the route into	*/
			/* VRF table											*/
			
			/* Get the VRF table for this VRF name					*/
			vrf_table = ip_vrf_table_get (vpn_name_str, iprmd_ptr);
			
			if (vrf_table != OPC_NIL)
				{
				/* At this point, call the *old function* to fill in the correct		*/
				/* port info for this MPLS port											*/
				inet_rte_addr_local_network (next_addr, iprmd_ptr, &port_info);
				
				/* Create the source route object for the static route.	*/
				src_route_ptr = (IpT_Rte_Table_Entry *) op_prg_mem_alloc (sizeof (IpT_Rte_Table_Entry));
				src_route_ptr->valid = OPC_TRUE;
				src_route_ptr->dest_prefix = ip_cmn_rte_table_dest_prefix_copy (dest_prefix);
				src_route_ptr->admin_weight = admin_weight;
				src_route_ptr->next_hop = inet_address_copy (next_addr);
				
				/* Add this entry into VRF table for this VPN			*/
				Ip_Cmn_Rte_Table_Entry_Add (ip_vrf_table_cmn_rte_table_get (vrf_table),
					src_route_ptr,   /* src_entry */
					ip_address_mask (inet_ipv4_address_get (dest_intf_addr), ipv4_subnet_mask), /* dest addr */
					ipv4_subnet_mask, /* dest mask */ 
					inet_ipv4_address_get (next_addr), /* next hop */
					port_info,
				   	IPC_STATIC_RTE_METRIC, /* metric */
					IP_CMN_RTE_TABLE_UNIQUE_ROUTE_PROTO_ID (IpC_Dyn_Rte_Static, IPC_NO_MULTIPLE_PROC), /* protocol */
					admin_weight); 
				}
			}
		else
			{
			/* This route does not belong to any VPN enter the		*/
			/* route into IP common route table						*/
			ip_cmn_rte_static_route_add (route_table, ip_static_rte_table,
				dest_prefix, next_addr, port_info, admin_weight);
			}

		/* The function dest_prefix_copy makes a copy of the dest_prefix	*/
		/* internally.														*/
		ip_cmn_rte_table_dest_prefix_destroy (dest_prefix);

		/* Deallocate memory for all InetT_Address objects.		*/
		inet_address_destroy (dest_intf_addr);
		inet_address_destroy (next_addr);
		}
	
	FOUT;
	}

static InetT_Address
ip_rte_next_hop_str_parse (const char* next_addr_str, InetT_Addr_Family addr_family, IpT_Rte_Module_Data* iprmd_ptr)
	{
	InetT_Address			next_addr;
	char					*intf_name, *addr_str, next_addr_str_copy [1024], *blank_ptr;
	IpT_Interface_Info*		intf_info_ptr;
	InetT_Address_Range*	intf_addr_range_ptr;
	FIN (ip_rte_next_hop_str_parse ());

	/* Create an InetT_Address object to represent the next hop	*/
	/* interface address.										*/
	/* If the next hop was specified as "Null0", set the next	*/
	/* address to an invalid address.							*/
	if (0 == strcmp (next_addr_str, "Null0"))
		{
		next_addr = inet_address_copy (InetI_Null0_Next_Hop_Addr);
		}
	else if (inet_address_string_test (next_addr_str, addr_family))
		{
		next_addr = inet_address_create (next_addr_str, addr_family);
		}
	else
		{
		strcpy (next_addr_str_copy, next_addr_str);
		
		/* This could be just an interface name, or an interface name	*/
		/* and a next hop address together.								*/
		if (strchr (next_addr_str_copy, ' ') == OPC_NIL)
			{
			/* Only interface name. Convert this into next hop address.	*/
			next_addr = ip_rte_next_hop_address_from_intf_name_get (iprmd_ptr, 
							next_addr_str_copy /* intf_name*/, addr_family, OPC_NIL);
			}
		else
			{
			/* Out interface and next hop address are available. Honor both	*/
			/* if possible.													*/
			blank_ptr = strchr (next_addr_str_copy, ' ');
			addr_str =  blank_ptr + 1;
			*blank_ptr = '\0';
			intf_name = next_addr_str_copy;

			/* If the next hop address corresponds to the same subnet as the	*/
			/* given interface, then use that as the next hop. 					*/
			if (inet_rte_is_local_intf_name (intf_name, iprmd_ptr, OPC_NIL, 
				&intf_info_ptr, addr_family) == OPC_FALSE)
				{
				/* Invalid interface name.		*/
				next_addr = INETC_ADDRESS_INVALID;
				}
			else
				{
				next_addr = inet_address_create (addr_str, addr_family);

				if (inet_address_valid (next_addr))
					{
					/* Check if this address falls in the subnet of the interface. DES can handle only 	*/
					/* directly connected next hop addresses, since proxy ARP is not available.			*/
					if (OPC_FALSE == inet_rte_intf_addr_range_check (intf_info_ptr, next_addr, &intf_addr_range_ptr))
						{
						/* Next hop is not directly connected and hence cannot be used. Use API to look	*/
						/* for a unique next hop that is connected to this interface.					*/
						next_addr = ip_rte_next_hop_address_from_intf_name_get (iprmd_ptr, 
							intf_name, addr_family, OPC_NIL);
						}
					}
				else
					{
					/* Invalid next hop address. Try to find a unique next hop connected to the interface.	*/
					next_addr = ip_rte_next_hop_address_from_intf_name_get (iprmd_ptr, 
							intf_name, addr_family, OPC_NIL);
					}
				}	/* End - else if given interface name is invalid.	*/
			} /* End - else if attribute contains both intf name and next hop address	*/
		} /* End - else if next hop string is not Null0 and is not a simple IP address 	*/

	FRET (next_addr);
	}
	
InetT_Address
ip_rte_next_hop_address_from_intf_name_get (IpT_Rte_Module_Data* iprmd_ptr, char* intf_name,
	InetT_Addr_Family addr_family, int* intf_index_p)
	{
	IpT_Interface_Info	*intf_info_ptr = OPC_NIL;
	InetT_Address		next_hop_ip_addr;
	
	/** Determine the address of the interface on the neighboring router	**/
	/** Note that this will work only if there is only one other interface	**/
	/** that is part of the same IP subnet.									**/

	FIN (ip_rte_next_hop_address_from_intf_name_get (IpT_Rte_Module_Data* iprmd_ptr, char* intf_name));
	
	/* Look for an interface with the specified name on this node.			*/
	if (inet_rte_is_local_intf_name (intf_name, iprmd_ptr, intf_index_p, 
			&intf_info_ptr, InetC_Addr_Family_Unknown) == OPC_FALSE)
		{
		/* Invalid interface name.		*/
		FRET (INETC_ADDRESS_INVALID);
		}
	
	/* Call the function that will determine the next hop address.			*/
	next_hop_ip_addr = ip_rte_next_hop_address_from_intf_get (iprmd_ptr, intf_info_ptr, addr_family);

	/* Return the address we determined.									*/
	FRET (next_hop_ip_addr);
	}

InetT_Address
ip_rte_next_hop_address_from_intf_get (IpT_Rte_Module_Data* PRG_ARG_UNUSED (iprmd_ptr),
	IpT_Interface_Info* intf_info_ptr, InetT_Addr_Family addr_family)
	{
	int						num_addrs_in_same_subnet;
	int						sec_addr_index, num_secondary_addresses;
	InetT_Address			next_hop_ip_addr;
	const char*				intf_name;
	InetT_Address_Range*	addr_range_ptr;

	/** Determine the address of the interface on the neighboring router	**/
	/** Note that this will work only if there is only one other interface	**/
	/** that is part of the same IP subnet.									**/

	FIN (ip_rte_next_hop_address_from_intf_get (iprmd_ptr, intf_index, addr_family));

	/* Make sure the specified IP version is active on the interface*/
	if (!ip_rte_intf_ip_version_active (intf_info_ptr, addr_family))
		{
		FRET (INETC_ADDRESS_INVALID);
		}
	
	/* If the specified interface is a tunnel, just use the local	*/
	/* address as the next hop.										*/
	if (ip_rte_intf_is_tunnel (intf_info_ptr))
		{
		next_hop_ip_addr = inet_rte_intf_addr_get (intf_info_ptr, addr_family);

		FRET (next_hop_ip_addr);
		}

	/* For IPv4 we need to handle No IP address and unnumbered		*/
	/* interfaces.													*/
	if (InetC_Addr_Family_v4 == addr_family)
		{
		/* Make sure the interface IP address was not set as 		*/
		/* NO IP Address											*/
		if (ip_rte_intf_no_ip_address (intf_info_ptr))
			{
			/* Write a log message									*/
			intf_name = ip_rte_intf_name_get (intf_info_ptr);
			ipnl_cfgwarn_next_hop_name_for_no_ip_addr_intf (intf_name);

			FRET (INETC_ADDRESS_INVALID);
			}

		/* If the interface is unnumbered, use the local address as */
		/* the next hop.											*/
		if (ip_rte_intf_unnumbered (intf_info_ptr))
			{
			next_hop_ip_addr = inet_rte_v4intf_addr_get (intf_info_ptr);

			FRET (next_hop_ip_addr);
			}
		}

	/* Go through all addresses defined on this interface and look	*/
	/* in the global (NATO) table for another address lying in the 	*/
	/* same subnet.													*/

	num_secondary_addresses = ip_rte_intf_num_secondary_addresses_get (intf_info_ptr);

	/* We can use a single loop to access both primary and secondary		*/
	/* ranges. An index of -1 yields information about the primary address.	*/
	for (sec_addr_index = -1; sec_addr_index < num_secondary_addresses; sec_addr_index++)
		{
		addr_range_ptr = inet_rte_intf_secondary_addr_range_get (intf_info_ptr, sec_addr_index);
		
		next_hop_ip_addr = nato_nbr_ip_addr_in_range_find_unique (addr_range_ptr, &num_addrs_in_same_subnet);
			
		if (num_addrs_in_same_subnet > 1)
			{
			/* There are multiple addresses in the given range. Next hop cannot be	*/
			/* uniquely determined. Write log message and exit.						*/
			intf_name = ip_rte_intf_name_get (intf_info_ptr);
			ipnl_cfgwarn_next_hop_name_for_broadcast_intf (intf_name);
		
			FRET (INETC_ADDRESS_INVALID);
			}
		else if (num_addrs_in_same_subnet == 1)
			{
			/* A unique next hop is found in the given address range. Return this value.	*/
			FRET (next_hop_ip_addr);
			}
		}

	/* We have looked through all the address ranges specified for this interface and 	*/
	/* have not found a next hop. The search has failed.								*/
	FRET (INETC_ADDRESS_INVALID);
	}


Compcode
ip_rte_table_route_install (IpT_Rte_Table* rte_table, IpT_Cmn_Rte_Table* cmn_rte_table,
	IpT_Dest_Prefix dest_prefix)
	{
	int						ith_entry, num_entries;
	IpT_Rte_Table_Entry*	rte_entry_ptr;
	IpT_Port_Info			port_info;
	InetT_Addr_Family		addr_family;
	
	/* The Static route table will now attempt to install its route   	*/
	/* to the given destination into the IP Common Route Table 			*/
	FIN (ip_rte_table_route_install (fast_index, rte_table, cmn_rte_table, dest_addr, dest_mask));
	
	/* Get the address family of the route.								*/
	addr_family = ip_cmn_rte_table_dest_prefix_addr_family_get (dest_prefix);

	/* Check to see if the static route table has an entry for this destination */
	num_entries = op_prg_list_size (rte_table->resolved_static_route_lists[addr_family]);
	for (ith_entry = 0; ith_entry < num_entries; ith_entry++)
		{
		rte_entry_ptr = (IpT_Rte_Table_Entry*) op_prg_list_access
			(rte_table->resolved_static_route_lists[addr_family], ith_entry);
		
		if (ip_cmn_rte_table_dest_prefix_equal (rte_entry_ptr->dest_prefix, dest_prefix))
			{
			/* Set default port information to reach the next hop.		*/
			inet_rte_addr_local_network (rte_entry_ptr->next_hop, cmn_rte_table->iprmd_ptr, &port_info);
	
			Inet_Cmn_Rte_Table_Entry_Add (cmn_rte_table, (void*) rte_entry_ptr, rte_entry_ptr->dest_prefix,
				rte_entry_ptr->next_hop, port_info, 1, IP_CMN_RTE_TABLE_UNIQUE_ROUTE_PROTO_ID (IpC_Dyn_Rte_Static, IPC_NO_MULTIPLE_PROC),
				rte_entry_ptr->admin_weight);
			}
		}
	
	FRET (OPC_COMPCODE_SUCCESS);
	}

/***** Support for Dynamic Routing *****/
IpT_Rte_Info*
ip_dyn_rte_info_create (void)
	{
	IpT_Rte_Info *			info_ptr;

	/** Allocate and initialize a dynamic routing info structure. **/
	FIN (ip_dyn_rte_info_create (void));

	info_ptr = (IpT_Rte_Info *)op_prg_mem_alloc (sizeof (IpT_Rte_Info));
	info_ptr->table_handle = OPC_NIL;
	info_ptr->install_proc = OPC_NIL;

	FRET (info_ptr);
	}


int
ip_dyn_rte_protocol_obtain (char* rte_protocol_label_ptr)
    {
    char                        ip_dyn_rte_spec [64];
    static int					ip_dyn_rte_specification = IpC_Rte_None;
 
    /** Obtain the IP dynamic routing protocol specification from the	**/
	/** simulation attribute "IP Default Routing Protocol". If a value	**/
	/** other than "Default" (i.e., as specified on interfaces) is set,	**/
	/** then it overwrites any protocol specification on the interface.	**/
    FIN (ip_dyn_rte_protocol_obtain (rte_protocol_label_ptr));
 
    /* If the default routing protocol has not been determined,	*/
    /* determine its value.										*/
    if (ip_dyn_rte_specification == IpC_Rte_None)
        {
        /* Initialize the variable used to determine whether	*/
        /* which dynamic routing protocol is used.				*/
        strcpy (ip_dyn_rte_spec, "Default");
 
        /* Obtain the value of the simulation attribute "IP	*/
        /* Dynamic Routing Protocol", if specified.			*/
        if (op_ima_sim_attr_exists ("IP Dynamic Routing Protocol") == OPC_TRUE)
            {
            /* The simulation attribute has been specified a value. */
            op_ima_sim_attr_get (OPC_IMA_STRING, "IP Dynamic Routing Protocol", ip_dyn_rte_spec);
            }

        /*  Store this information as a process model state. This   */
        /*  will be used at various places in the model.            */
        if (strcmp (ip_dyn_rte_spec, "Default") == 0)
            {
			/* The routing protocol specified on the interfaces	*/
			/* should be used as the default routing protocol.	*/
            ip_dyn_rte_specification = IpC_Rte_Default;
            }
        else if (strcmp (ip_dyn_rte_spec, "RIP") == 0)
            {
            /* RIP protocol has been specified to be used across	*/
			/* all interfaces in the model.							*/
            ip_dyn_rte_specification = IpC_Rte_Rip;
            }
        else if (strcmp (ip_dyn_rte_spec, "IGRP") == 0)
            {
            /* IGRP protocol has been specified to be used across	*/
			/* all interfaces in the model.							*/
            ip_dyn_rte_specification = IpC_Rte_Igrp;
            }
        else if (strcmp (ip_dyn_rte_spec, "EIGRP") == 0)
			{
			/* EIGRP protocol has been specified to be used across  */
			/* all interfaces in the model.                         */
			ip_dyn_rte_specification = IpC_Rte_Eigrp;
			}
        else if (strcmp (ip_dyn_rte_spec, "OSPF") == 0)
            {
            /* OSPF protocol has been specified to be used across	*/
			/* all interfaces in the model.							*/
            ip_dyn_rte_specification = IpC_Rte_Ospf;
            }
        else if (strcmp (ip_dyn_rte_spec, "BGP") == 0)
            {
            /* BGP protocol has been specified to be used across	*/
			/* all interfaces in the model.							*/
            ip_dyn_rte_specification = IpC_Rte_Bgp;
            }
         else if (strcmp (ip_dyn_rte_spec, "IS-IS") == 0)
            {
            /* IS-IS protocol has been specified to be used across	*/
			/* all interfaces in the model.							*/
            ip_dyn_rte_specification = IpC_Rte_Isis;
            }
       	else
	    	{
	    	/* Custom routing protocol has been specified to be     */
	    	/* used across all interfaces in the model. Get the     */
	    	/* corresponding protocol id.                           */
	    	ip_dyn_rte_specification = IP_CMN_RTE_TABLE_ROUTEPROC_PROTOCOL (ip_cmn_rte_table_custom_rte_protocol_id_get (ip_dyn_rte_spec));  

	    	/* If a matching label is not found use the default value.  */
	    	if (ip_dyn_rte_specification == -1)
				{
				/* An invalid value has been specified. We will use the	*/
				/* values specified on the individual interfaces as the	*/
				/* default routing protocol.                           	*/
				ip_dyn_rte_specification = IpC_Rte_Default;
				}
	    	}

		/* Copy the routing protocol label.								*/
		strcpy (rte_protocol_label_ptr, ip_dyn_rte_spec);
		}
 
    /* Return the dynamic routing protocol to be used.	*/
    FRET (ip_dyn_rte_specification);
    }

int
ip_rte_intf_index_from_intf_addr_get (IpT_Rte_Module_Data* iprmd_ptr, InetT_Address intf_addr)
	{
	int					iface_index, number_of_iface;
	IpT_Interface_Info* intf_info_ptr = OPC_NIL;
	
	FIN (ip_rte_intf_index_from_intf_addr_get (IpT_Rte_Module_Data* iprmd_ptr, InetT_Address intf_addr));
	
	/* Get the number of connected interfaces in the IP module.	*/     
	number_of_iface = ip_rte_num_interfaces_get (iprmd_ptr);

	for (iface_index = 0; iface_index < number_of_iface ; iface_index++)
		{ 
		/* Get interface information.	*/
		intf_info_ptr = ip_rte_intf_tbl_access (iprmd_ptr, iface_index);

		/* Skip loopback interfaces.								*/
		if (ip_rte_intf_is_loopback (intf_info_ptr))
			continue;
		
		/* If the Address we are looking for is same as this one 	*/
		/* then return the interface index							*/
		if (inet_address_range_address_equal (inet_rte_v4intf_addr_range_get (intf_info_ptr), &intf_addr))
			FRET (iface_index);
		}
	/* No Match was found return -1, i.e. invalid index				*/
	FRET (IPC_INTF_INDEX_INVALID);
	}

void*
ip_rte_table_static_entry_access (IpT_Rte_Table_Entry* rte_entry_ptr, int match_condition)
	{
	IpT_Address_Range*	addr_range_ptr;
	IpT_Address*		addr_ptr;
	int*				int_ptr;
	
	/* This function is used to provide access to a EIGRP route table entry */
	FIN (ip_rte_table_static_entry_access (IpT_Rte_Table_Entry* rte_entry_ptr, int match_condition));
	
	switch (match_condition)
		{
		/* In this case the destination and mask of the STATIC entry must be returned */
		case IpC_Rte_Map_Match_Property_IpAddress:
			{
			addr_range_ptr = (IpT_Address_Range *) op_prg_mem_alloc (sizeof (IpT_Address_Range));
			*addr_range_ptr = ip_cmn_rte_table_dest_prefix_ipv4_addr_range_get (rte_entry_ptr->dest_prefix);
			
			FRET (addr_range_ptr);
			}
		/* In this case the next hop of the STATIC entry must be returned */	
		case IpC_Rte_Map_Match_Property_Next_Hop:
			{
			/* Must return the next hop */
			addr_ptr = ip_address_create_dynamic (inet_ipv4_address_get (rte_entry_ptr->next_hop));
			
			FRET (addr_ptr);
			}
		/* In this case the route type, 'internal' or 'external', of the entry must be returned */
		case IpC_Rte_Map_Match_Property_Route_Type:
			{
			/* Create the int that will be returned */
			int_ptr = (int *) op_prg_mem_alloc (sizeof (int));
			
			/* Static Rte will always be internal							*/
			*int_ptr = IpC_Rte_Map_Route_Type_Int;
				
			FRET (int_ptr);
			}
		/* In this case the metric of the route must be returned */
		case IpC_Rte_Map_Match_Property_Metric:
			{
			/* Create the int that will be returned */
			int_ptr = (int *) op_prg_mem_alloc (sizeof (int));
			
			/* Must return the admin weight */
			*int_ptr = rte_entry_ptr->admin_weight;
			
			FRET (int_ptr);
			}
	  	default:
			{
			/* Need a sim log message */
			break;
			}
			
			
		/* End of switch */	
		}
	FRET (OPC_NIL);
	}

Boolean
ip_rte_table_static_entry_match (IpT_Rte_Table_Entry* rte_entry_ptr, IpT_Rte_Map_Match_Info* match_info_ptr, 
								IpT_Acl_Table* PRG_ARG_UNUSED (as_path_table), IpT_Acl_Table* PRG_ARG_UNUSED (comm_table), 
								IpT_Acl_Table* PRG_ARG_UNUSED (acl_table), IpT_Acl_Table* PRG_ARG_UNUSED (prefix_table),
								IpT_Acl_Pre_Override* override)
	{
	IpT_Address			address;
	IpT_Address			subnet_mask;
	int					int_value, i;
	Boolean				is_match	= OPC_FALSE;
	
	/* This function is used to provide match to a STATIC route table entry */
	FIN (ip_rte_table_static_entry_match (<args>));

	/* Use the ith match condition to check for a match */
	switch (match_info_ptr->match_property)
		{
		case (IpC_Rte_Map_Match_Property_None):
			/* Nothing being compared, indicate match */
			is_match = OPC_TRUE;
			
			break;
		case (IpC_Rte_Map_Match_Property_IpAddress):
			/* Extract the address and subnet mask from the dest prefix. */
			address = ip_cmn_rte_table_dest_prefix_ipv4_addr_get (rte_entry_ptr->dest_prefix);
			subnet_mask = ip_cmn_rte_table_dest_prefix_ipv4_mask_get (rte_entry_ptr->dest_prefix);

			/* Call the function that will perform the match.			*/
			is_match = ip_rte_map_ip_address_match (address, subnet_mask, match_info_ptr, override);

			break;
		case (IpC_Rte_Map_Match_Property_Next_Hop):
			/* Must get the next hop */
			address = inet_ipv4_address_get (rte_entry_ptr->next_hop);

			/* Call the function that will perform the match.			*/
			/* Subnet mask doesn't make sense over here. Just set it to	*/
			/* an invalid value.										*/
			is_match = ip_rte_map_ip_address_match (address, IPC_ADDR_INVALID, match_info_ptr, override);

			break;
	  	case (IpC_Rte_Map_Match_Property_Metric):
			/* We are matching based on the Metric, obtain the Metric of the route entry */
			int_value = rte_entry_ptr->admin_weight;
			
			/* We must determine if the Metric of the route entry matches the given metric */
			is_match = (match_info_ptr->match_term.match_int == int_value);

			break;
		/* In this case the route type, 'internal' or 'external', of the entry must be returned */
		case IpC_Rte_Map_Match_Property_Route_Type:
			/* Static Rte will always be internal							*/
			int_value = IpC_Rte_Map_Route_Type_Int;
			
			/* We must determine if the Route Type of the route entry matches the given route type */
			is_match = (match_info_ptr->match_term.match_int == int_value);
			
			break;
		
		case IpC_Rte_Map_Match_Property_Redist_Protocol:
			/* List of supported protocols must contain static.	*/
			for (i = 0; i < match_info_ptr->match_term.match_value_array.num_entries; i++)
				{
				is_match = oms_sv_range_check (match_info_ptr->match_term.match_value_array.value_array.number_range_array [i],
					IPC_DYN_RTE_STATIC);
				if (OPC_TRUE == is_match)
				   break;
				}
			break;
	  	default:
			/* Write a log message.										*/
			ip_nl_rte_map_invalid_match_log_write ("Static",  match_info_ptr->match_property,
				match_info_ptr->match_condition);
			break;
			
		/* End of switch */	
		}
	FRET (is_match);
	}

DciT_Policy_Ret_Code 
ip_rte_rpl_static_entry_match (void* target_struct, DciT_Policy_Property property_type, 
	 DciT_Policy_Match_Condition condition_type, PrgT_List* values_lptr)
	{
	Boolean						match = OPC_FALSE;
	IpT_Rte_Table_Entry*	rte_entry_ptr;
	IpT_Rte_RPL_State*			rpl_state_ptr;
	
	FIN (ip_rte_rpl_dir_conn_entry_match ());

	rpl_state_ptr = (IpT_Rte_RPL_State *) target_struct;
	rte_entry_ptr = (IpT_Rte_Table_Entry *) rpl_state_ptr->orig_entry_ptr;

	switch (property_type)
		{
		case DciC_Policy_Property_Destination:
			match = ip_rte_rpl_prefix_match (&rte_entry_ptr->dest_prefix, values_lptr);
			break;
			
		case DciC_Policy_Property_Next_Hop:
			match = ip_rte_rpl_address_match (&rte_entry_ptr->next_hop, values_lptr);
			break;

		default:
			/* Other properties are invalid for direct routes, or are not supported in DES.	*/
			; /* Some compilers do not like empty case statements (will happen with opt kernel).	*/
#ifndef OPD_NO_DEBUG
			if (op_prg_odb_ltrace_active ("rte_policy"))
				{
				char	msg_str [1024];
				strcpy (msg_str, "The property: ");
				Ip_Rte_RPL_Property_To_String (msg_str, property_type);
			   	strcat (msg_str, " is either invalid for static routes, or is not supported in DES.");
				op_prg_odb_print_major (msg_str, OPC_NIL);
				}
#endif
		}	

	FRET (match ? DciC_Policy_Ret_Code_Success : DciC_Policy_Ret_Code_Failure);
	}
			

void ip_rte_table_static_entry_print (IpT_Rte_Table_Entry* rte_entry_ptr)
	{
	char		prefix_str [INETC_ADDR_RANGE_STR_LEN];
	char		nhop_str [INETC_ADDR_STR_LEN];
	
	FIN (ip_rte_table_static_entry_print ());
	
	ip_cmn_rte_table_dest_prefix_print (prefix_str, rte_entry_ptr->dest_prefix);
	inet_address_print (nhop_str, rte_entry_ptr->next_hop);

	printf ("%s \t%s %d (%s)", prefix_str, nhop_str, rte_entry_ptr->admin_weight, 
				rte_entry_ptr->valid ? "valid" : "invalid");

	FOUT;
	}
	

	
