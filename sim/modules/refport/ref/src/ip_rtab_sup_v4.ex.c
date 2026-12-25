/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/ip/ip_rtab_sup_v4.ex.c (12928 bytes, 375 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* ip_rtab_sup_v4.ex.c */
/* Address conversion procedures for the IP example model */

/****************************************/
/*	 	Copyright (c) 1987-2008		*/
/*		by OPNET Technologies, Inc.		*/
/*		(A Delaware Corporation)		*/
/*	7255 Woodmont Av., Suite 250  		*/
/*     Bethesda, MD 20814, U.S.A.       */
/*			All Rights Reserved.		*/
/****************************************/

#include <stdlib.h>				/* atoi() */
#include <opnet.h>
#include "nato.h"
#include "ip_addr_v4.h"
#include "ip_rte_v4.h"
#include "ip_notif_log_support.h"
#include "ip_support.h"
#include "ip_rte_support.h"
#include <oms_ext_file_support.h>
#include "oms_tan.h"

/* Global variables			*/
Boolean					ip_nato_tables_created = OPC_FALSE;
NatoT_Table_Handle		ip_networks_table_handle = OPC_NIL;
NatoT_Table_Handle		ip_table_handle = OPC_NIL;

/* Internal functions	*/
//static void ip_rtab_lower_layer_address_register (InetT_Address addr, int lower_layer_address, int lower_layer_addr_type);

void
ip_rtab_local_addr_register (InetT_Address* ip_addr_ptr, IpT_Rte_Module_Data* iprmd_ptr)
	{
	int					status;

	/** Register local IP address within the network wide IP	**/
	/** optimized address conversion table.						**/
	FIN (ip_rtab_local_addr_register (ip_addr_ptr, iprmd_ptr));

	/* Store this IP address along with its compacted (integer) form	*/
	/* in the global IP address table maintained in the NATO package.	*/
	/* Since NATO allows for storing address types with two components	*/
	/* and IP addresses are implemented as "single" component addresses	*/
	/* use zero for the second component argument of the registration	*/
	/* function below. Also, create an association between this IP		*/
	/* address and the object ID of the node in which this IP model		*/
	/* is present. This provides a convenient mapping of IP addresses	*/
	/* to containing node object IDs which helps in mapping addresses	*/
	/* to node names when printing out simulation log messages.			*/
    status = nato_table_inet_address_register (ip_table_handle, ip_addr_ptr, 0,
		iprmd_ptr->node_id, iprmd_ptr->module_id);

    /* If the registration was not successful, return an error. */
	if (status == NATOC_TABLE_FORM_INVALID)
		op_sim_end ("Error at function ip_rtab_local_addrs_register: global ip table",
			"is in usage mode and no registrations can be performed", OPC_NIL, OPC_NIL);

	FOUT;
	}

int
inet_rtab_unique_addr_convert (InetT_Address addr, IpT_Addr_Status* addr_status_ptr)
	{
    int					fast_address;

	/** Given an IP address, return a small integer "fast address" **/
	/** to be used as an index into the IP routing table.          **/

	FIN (inet_rtab_unique_addr_convert (addr));

	/* Before performing lookup, get integer representation of IP address. */
	fast_address = nato_table_inet_address_to_index (ip_table_handle, &addr, 0);

	if (fast_address == NATOC_INDEX_INVALID)
		{
		FRET (IPC_FAST_ADDR_INVALID);
		}

	/* If this address' status is requested then check the address		*/
	/* status if there are other duplicate addresses or	if this is		*/
	/* a unique inet address											*/
	if (addr_status_ptr != OPC_NIL)
		{
		*addr_status_ptr = (nato_table_entry_is_duplicate (ip_table_handle, fast_address)) ?
			IPC_ADDR_STATUS_DUPLICATE : IPC_ADDR_STATUS_UNIQUE;
		}

	FRET (fast_address);
	}

InetT_Address
inet_rtab_index_to_addr_convert (int addr_index)
	{
	int				num_addrs;	
	InetT_Address	ip_address;

	/** Given the fast address (index in NATO table), return the IP address	**/
	FIN (inet_rtab_index_to_addr_convert (int fast_addr));

	if (addr_index < 0)
		FRET (INETC_ADDRESS_INVALID);
	
	num_addrs = ip_rtab_num_addrs_registered ();
	
	if (addr_index >= num_addrs)
		FRET (INETC_ADDRESS_INVALID);
	
	/* Get the fast address and convert it to IP address */
	ip_address = nato_table_index_to_major_inet_address (ip_table_handle, addr_index);		

	FRET (ip_address);
	}

Objid
ip_rtab_index_to_node_objid_convert (int addr_index)
	{
	Objid	ip_node_objid;
	
	FIN (ip_rtab_index_to_node_objid_convert (int addr_index));
	
	ip_node_objid = nato_table_address_node_objid_get (ip_table_handle, addr_index);

	FRET (ip_node_objid);
	}

Boolean
inet_rtab_addr_exists (InetT_Address addr)
	{
	/** Returns OPC_TRUE if the given IP address is assigned	**/
	/** to any IP interface in the network						**/
	FIN (inet_rtab_addr_exists (addr));

	/* Check if a fast address exists. If it exists it 	*/
	/* means the given IP address is assigned to an IP	*/
	/* interface in the network							*/
	if (nato_table_inet_address_to_index (ip_table_handle, &addr, 0) != NATOC_INDEX_INVALID)
		{
		/* The given IP address exists in the network	*/
		FRET (OPC_TRUE);
		}
	else
		{
		FRET (OPC_FALSE);
		}
	}


int
ip_rtab_num_addrs_registered (void)
	{
	int                 num_addrs_registered;
			
	/** Determine the number of addresses registered in the global address table. **/
	FIN (ip_rtab_num_addrs_registered (void));
														
	num_addrs_registered = nato_table_size (ip_table_handle);
																									   
	FRET (num_addrs_registered);
	}


int
ip_rtab_num_networks_registered (void)
	{
	int					num_nets_registered;

	/** Determine the number of networks registered in the	**/
	/** "global ip networks" table.							**/
	FIN (ip_rtab_num_networks_registered (void));
														
	/* Complete the NATO table build before attempting to find the numbr of registered  */
	/* networks. This way the classful network protocols like RIP and IGRP will get the */
	/* correct number of network entries when they are building their routing tables.	*/
	/* The build complete will also add the classful networks to the nato table			*/
	nato_table_build_complete (ip_networks_table_handle);

	/* Find the number of valid registered IP network addresses.	*/
	num_nets_registered = nato_table_size (ip_networks_table_handle);

	FRET (num_nets_registered);
	}

int
inet_rtab_network_convert (InetT_Address addr)
	{
    int							fast_address;
	Objid						mod_id;
	char						hname_str [OMSC_HNAME_MAX_LEN];
	char						error_string1 [80];
	char						error_string2 [80];
	char						error_string3 [80];
	char						output_string [256];
	char						ip_addr_str [IPC_ADDR_STR_LEN];
	OmsT_Ext_File_Handle		addr_err_log_file_handle;

	/** Given an IP network, return a small integer "fast address"	**/
	/** to be used as an index into the IP network routing table.	**/
	FIN (inet_rtab_network_convert (addr));

	/* Perform a lookup in the global NATO IP-networks table. */
	fast_address = nato_table_inet_address_to_index (ip_networks_table_handle, &addr, 0);

	if (fast_address == NATOC_INDEX_INVALID)
		{
		/* redirect the output to the address error log file */
		addr_err_log_file_handle = ip_support_addr_err_log_file_handle_get ();

		/* Write out a sim log pointing the user to this */
		/* this file									 */
		ipnl_rtab_addr_error_log_started_log_write ();
		
		inet_address_print (ip_addr_str, addr);
		/* Generate the module name  - hierarchical */
		mod_id = op_id_self ();			
		oms_tan_hname_get (mod_id, hname_str);
		
		/* It is efficient to create the whole str  */
		/* and write to the file than sending each  */
		/* Line to the file							*/
		sprintf (error_string1, "T (%.2f),  Module (%s)", op_sim_time (), hname_str);
		sprintf (error_string2, "Global IP Networks table does not contain IP address (%s)", ip_addr_str);
		strcpy  (error_string3, "------------------------------------------------------------------------");
		sprintf (output_string, "%s \n%s \n%s \n\n", error_string1, error_string2, error_string3);
		
		/* Add the output string to the log file	*/
		Oms_Ext_File_Info_Append (addr_err_log_file_handle, output_string);
		
		FRET (IPC_FAST_ADDR_INVALID);
		}

	FRET (fast_address);
	}


void
ip_rtab_intf_lower_layer_address_register (IpT_Interface_Info* intf_ptr, OpT_Int64 lower_layer_address,
	int lower_layer_addr_type)
	{
	int					i, num_subinterfaces;
	int					j, num_addresses;
	IpT_Interface_Info*	ip_iface_elem_ptr;
	InetT_Address		ip_address;

	/** Registers the specified lower layer address in the Nato Table	**/
	/** corresponding to all the addresses of the given interface		**/
	FIN (ip_rtab_intf_lower_layer_address_register (intf_ptr, lower_layer_address, lower_layer_addr_type));

	/* Store the lower layer address information for this interface		*/
	if ((intf_ptr != OPC_NIL) && (intf_ptr->phys_intf_info_ptr != OPC_NIL))
		intf_ptr->phys_intf_info_ptr->lower_layer_addr = lower_layer_address;
	
	/* The type is also being stored in the interface object.	*/
	switch (lower_layer_addr_type)
		{
		case (NATOC_LOWER_LAYER_ADDR_TYPE_0):
			intf_ptr->phys_intf_info_ptr->lower_layer_type = (OpT_Int8) IpC_Intf_Lower_Layer_LAN;
			break;
		case (NATOC_LOWER_LAYER_ADDR_TYPE_1):
			intf_ptr->phys_intf_info_ptr->lower_layer_type = (OpT_Int8) IpC_Intf_Lower_Layer_ATM;
			break;
		case (NATOC_LOWER_LAYER_ADDR_TYPE_2):
			intf_ptr->phys_intf_info_ptr->lower_layer_type = (OpT_Int8) IpC_Intf_Lower_Layer_FR;
			break;
		default:
			op_sim_end ("Unexpected lower layer type in ip_rtab_intf_lower_layer_address_register ()", "", "", "");
		}				
		
	/* Get the number of subinterfaces									*/
	num_subinterfaces = ip_rte_num_subinterfaces_get (intf_ptr);

	for (i = IPC_SUBINTF_PHYS_INTF; i < num_subinterfaces; i++)
		{
		/* Get the ip address of the ith subinterface.			*/
		ip_iface_elem_ptr = ip_rte_ith_subintf_info_get (intf_ptr, i);

		/* If IPv4 is active on this interface, register the	*/
		/* IPv4 address.										*/
		if ((ip_rte_intf_ipv4_active (ip_iface_elem_ptr)) && (!ip_rte_intf_unnumbered (ip_iface_elem_ptr)))
			{
			/* Register the primary address and secondary addresses	*/
			num_addresses = ip_rte_intf_num_secondary_addresses_get (ip_iface_elem_ptr);
			
			/* Note that the secondary address index of -1 		*/
			/* corresponds to the primary address.				*/
			for (j = -1; j < num_addresses; j++)
				{
				/* Get j-th secondary ip address				*/
				ip_address = inet_rte_intf_secondary_addr_get (ip_iface_elem_ptr, j);

				/* Register the address in the global table.			*/
				ip_rtab_lower_layer_address_register (ip_address, lower_layer_address, lower_layer_addr_type);

				/* Register the minor port also.					*/
				ip_rtab_lower_layer_address_register (ip_address, (OpT_Int64) i, NATOC_LOWER_LAYER_ADDR_TYPE_3);
				}
			}

		/* If IPv6 is active, register the IPv6 addresses.		*/
		if (ip_rte_intf_ipv6_active (ip_iface_elem_ptr))
			{
			/* Get the link local address.						*/
			ip_address = ip_rte_intf_link_local_addr_get_fast (ip_iface_elem_ptr);

			/* Register the corresponding lower layer address	*/
			ip_rtab_lower_layer_address_register (ip_address, lower_layer_address, lower_layer_addr_type);

			/* Register the minor port also.					*/
			ip_rtab_lower_layer_address_register (ip_address, (OpT_Int64) i, NATOC_LOWER_LAYER_ADDR_TYPE_3);
			
			/* We do not need to destroy the address because	*/
			/* we used ip_rte_intf_link_local_addr_get_fast		*/

			/* Now loop through all the global address and 		*/
			/* register them too.								*/
			num_addresses = ip_rte_intf_num_ipv6_gbl_addrs_get (ip_iface_elem_ptr);

			for (j = 0; j < num_addresses; j++)
				{
				ip_address = ip_rte_intf_ith_gbl_ipv6_addr_get_fast (ip_iface_elem_ptr, j);

				/* Register the corresponding lower layer address*/
				ip_rtab_lower_layer_address_register (ip_address, lower_layer_address, lower_layer_addr_type);

				/* Register the minor port also.				*/
				ip_rtab_lower_layer_address_register (ip_address, i, NATOC_LOWER_LAYER_ADDR_TYPE_3);
				}
			}
		}

	FOUT;
	}

void	
ip_rtab_lower_layer_address_register (InetT_Address ip_addr, OpT_Int64 lower_layer_address, int lower_layer_addr_type)
	{
	int				fast_addr;
	int				status;
	char			ip_addr_str [IPC_ADDR_STR_LEN];
	char*			error;

	/** Regsters the specified address in the Nato Table.		**/
	FIN (ip_rtab_lower_layer_address_register (addr, lower_layer_address, lower_layer_addr_type));

	/* Skip No IP address interfaces.							*/
	if (inet_address_equal (ip_addr, InetI_No_Ipv4_Address))
		{
		FOUT;
		}

	/* Get the fast address corresponding to the specified 		*/
	/* IP address.												*/
	fast_addr = inet_rtab_addr_convert (ip_addr);

	status = nato_table_lower_layer_address_register (ip_table_handle, fast_addr, lower_layer_address, 
		lower_layer_addr_type);
		
	/* 	Check the return status of the registration to 			*/
	/*	make sure that it was successful.						*/
	if (status == NATOC_LOWER_LAYER_ADDR_TYPE_INVALID)
		{
		op_sim_end ("Error at function ip_rtab_lower_layer_addresses_register: The address type is invalid", 
			OPC_NIL, OPC_NIL, OPC_NIL);
		}
	else if (status == NATOC_INDEX_INVALID)
		{
		inet_address_print (ip_addr_str, ip_addr);
		error = (char*) op_prg_mem_alloc (128 * sizeof (char));
		sprintf (error, "IP address: (%s)", ip_addr_str);
		op_sim_end ("Error at function arp_rtab_phys_addr_register:", error, "is invalid", 
			OPC_NIL);
		}

	FOUT;
	}
