/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/ip/ip_pim_sm_support.ex.c (74754 bytes, 2193 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 * Taken in by the bulk import (sim/tools/opnet/bulk_import.py) for ip_attribute_definer.
 */
/**  ip_pim_sm_support.ex.c			**/

/********************************************/
/*		Copyright (c) 1987-2008			*/
/*		by OPNET Technologies, Inc.			*/
/*		 (A Delaware Corporation)			*/
/*	  7255 Woodmont Av., Suite 250  		*/
/*     Bethesda, MD 20814, U.S.A.       */
/*		 All Rights Reserved.				*/
/********************************************/

/****** Include Directives *******/
#include <ip_pim_sm_support.h>
#include <string.h>
#include <math.h>
#include <oms_routing_convergence.h>

/****** Macro definition *********/
#define PKPRINT_STRING_INSERT(str, contents, list)							\
	{																		\
	str = (char *) op_prg_mem_alloc ((strlen (contents) + 1) * sizeof (char));\
	strcpy (str, contents);													\
	op_prg_list_insert (list, str, OPC_LISTPOS_TAIL);						\
	}

/* Global variables for PIM-SM routing convergence */
static OmsT_Stat_Names_Set  convergence_stat_names = 
	{
	"PIM-SM.Router Convergence Duration", 
	"PIM-SM.Router Convergence Activity"
	};

static OmsT_Stat_Names_Set  parent_convergence_stat_names = 
	{
	"PIM-SM.Network Convergence Duration (sec)", 
	"PIM-SM.Network Convergence Activity"
	};

/* Used to keep track of the next dimension stat index for routing convergence	*/
/* statistic registration with OMS.												*/
static int Ip_Pim_Next_Routing_Convg_Stat_Index = 0;

/* This hash table is used to keep track of which IP multicast group address	*/
/* goes with which dimensioned stat index.										*/
PrgT_String_Hash_Table* Ip_Pim_Routing_Convg_Stat_Index_Hash_Table = PRGC_NIL;

/****** Procedures Definition ****/
IpT_Pim_Sm_Rte_Entry*
ip_pim_sm_support_mcast_rte_entry_get (IpT_Address grp_addr, IpT_Address src_addr, IpT_Pim_Sm_Ip_Intf in_intf, List* route_table)
	{
	IpT_Pim_Sm_Rte_Entry*		rte_entry_ptr=OPC_NIL;
	int							list_size, i;

	/** Returns the route entry information data structure for the	**/
	/** given group address. First looks for a SPT entry. If it		**/
	/** doesn't exists, looks for a RPT entry. If no SPT or RPT		**/
	/** entry in found, this function returns OPC_NIL				**/
	/** Note: If in_intf is OPC_INT_UNDEF, the in_intfs are not		**/
	/** compared. This feature is needed for RSVP					**/
	FIN (ip_pim_sm_support_mcast_rte_entry_get (grp_addr, src_addr, in_intf, route_table));

	/* Determine the size of the route entry table	*/
	list_size = op_prg_list_size (route_table);

	/* In the multicast route table, the SPT route entries are inserted	*/
	/* at the head of the list, whereas RPT entries are inserted at the	*/
	/* tail. Traversing through the list from index 0 will result in	*/
	/* first looking for SPT entry and then for RPT entry if we haven't	*/
	/* found a SPT entry												*/
	for (i=0; i<list_size; i++)
		{
		/* Obtain ith element from the list	*/
		rte_entry_ptr = (IpT_Pim_Sm_Rte_Entry *) op_prg_list_access (route_table, i);

		/* Check if this is the route entry we are interested in */
		if (ip_address_equal (grp_addr, rte_entry_ptr->grp_addr) == OPC_TRUE)
			{
			/** We found a route entry for the Group	**/

			/* Check if this is a SPT route entry	*/
			if (rte_entry_ptr->wc_flag == OPC_FALSE)
				{
				/** This is a SPT route entry	**/

				/* Check if the Source of the packet matches with this entry	*/
				if (ip_address_equal (rte_entry_ptr->src_addr, src_addr) == OPC_TRUE)
					{
					/** Note: If 'In' interface on this (S, G) entry is set to		**/
					/** OPC_INT_UNDEF, it means that the router, which called this	**/
					/** function is the RP for G. Return this entry without			**/
					/** checking for 'In' interfaces. If given in_intf is			**/
					/** OPC_INT_UNDEF, don't compare the in_intfs. This is for RSVP	**/

					if ((rte_entry_ptr->in_intf == OPC_INT_UNDEF) || (in_intf == OPC_INT_UNDEF))
						{
						/** The caller of this function is the RP for G.	**/
						/** Return this route entry							**/
						FRET (rte_entry_ptr);
						}
						
					/* If 'In' interfaces match	return this route entry */
					if (rte_entry_ptr->in_intf == in_intf)
						{
						FRET (rte_entry_ptr);
						}
					else if (rte_entry_ptr->spt_flag == OPC_TRUE)
						{
						/* The SPT-bit is set, but 'In' interfaces	*/
						/* doesn't match. Discard the packet		*/
						FRET (OPC_NIL);
						}
					}
				}
			else
				{
				/** This is a RPT route entry	**/

				/** Note: If 'In' interface on this (*, G) entry is set to		**/
				/** OPC_INT_UNDEF, it means that the router, which called this	**/
				/** function is the RP for G. Return this entry without			**/
				/** checking for 'In' interfaces. If the given in_intf is		**/
				/** OPC_INT_UNDEF, don't compare the in_intfs. This is for RSVP	**/

				if ((rte_entry_ptr->in_intf == OPC_INT_UNDEF) || (in_intf == OPC_INT_UNDEF))
					{
					/** The caller of this function is the RP for G.	**/
					/** Return this route entry							**/
					FRET (rte_entry_ptr);
					}

				/* If 'In' interfaces match return this route entry	*/
				if (rte_entry_ptr->in_intf == in_intf)
					{
					FRET (rte_entry_ptr);
					}
				}
			}
		}

	/* We didn't find any route entry. Return OPC_NIL	*/
	FRET (OPC_NIL);
	}

IpT_Address
ip_pim_sm_rp_addr_get (PrgT_String_Hash_Table*	rp_hash_table_ptr,
List* rp_info_lptr, IpT_Address grp_addr, int hash_mask)
	{
	int                         table_size, i;
	IpT_Pim_Sm_Rp_Info*         rp_info_ptr;
	Boolean						permit_flag;
	InetT_Address 				inet_grp_addr;
	IpT_Address					acl_ip_address, acl_ip_mask;
	IpT_Address					best_match_ip_address = IPC_ADDR_INVALID;
	IpT_Address					best_match_ip_mask = IPC_ADDR_INVALID;
	IpT_Address					best_rp_addr = IPC_ADDR_INVALID;
	IpT_Address					mask_address;
	IpT_RP_Info_Source			best_rp_source = IpC_RP_Info_Source_Invalid;
	Boolean						best_rp_changed;
	Boolean						overwrite_flag = OPC_FALSE;
	int							best_priority = 0;
	char						grp_addr_str [64];
	IpT_Address *				rp_addr_ptr;
	char*						grp_addr_ptr;
	void* 						dummy;

	/** Locates and returns the Rendezvous Point (RP) address   **/
	/** for the given group address from the RP information     **/
	/** table. If RP is not found, returns IPC_ADDR_INVALID     **/
	FIN (ip_pim_sm_rp_addr_get (rp_info_lptr, grp_addr));
	
	/* First try to get the RP from the hash table.	*/
	ip_address_print (grp_addr_str, grp_addr);
	
	/* Check if an entry exists for the supplied string	*/
	rp_addr_ptr = (IpT_Address *) prg_string_hash_table_item_get (rp_hash_table_ptr, grp_addr_str);

	if (rp_addr_ptr != OPC_NIL)
		{
		FRET (*rp_addr_ptr);
		}
	
	/* This is the first time we are searching for this group.	*/
	/* Search in the RP list.									*/

	/* Determine the size of the RP information table   */
	table_size = op_prg_list_size (rp_info_lptr);
	
	/* Create inet address from the group address.	*/
	inet_grp_addr = inet_address_from_ipv4_address_create (grp_addr);

	/* Traverse through the table to locate the RP  */
	/* address for the given group address          */
	for (i = 0; i < table_size; i++)
		{ 
		/* Initialize the flag that say whether best RP has changed.	*/
		best_rp_changed = OPC_FALSE;
		
		/* Obtain ith element from the list */
		rp_info_ptr = (IpT_Pim_Sm_Rp_Info *) op_prg_list_access (rp_info_lptr, i);
		
		/* Check if this is the RP information we are looking for   */
		if (ip_address_equal (rp_info_ptr->grp_addr, IPC_ADDR_INVALID) == OPC_FALSE)
			{
			/* The entry specifies RP by an address.	*/
			
			/* Create the mask based on its length.	*/
			mask_address = ip_smask_from_length_create (rp_info_ptr->mask); 
			
			/* Check whether the group address falls into the range	*/
			/* of addresses defined in RP info.						*/
			if (ip_address_mask (rp_info_ptr->grp_addr, mask_address) == 
				ip_address_mask (grp_addr, mask_address))
				{
				if (best_rp_source == IpC_RP_Info_Source_Invalid)
					{
					/* Store the best match group address and mask.	*/
					best_match_ip_address 	= ip_address_copy (rp_info_ptr->grp_addr);
					best_match_ip_mask		= ip_address_copy (mask_address);
				
					/* Store the best RP address	*/
					best_rp_addr = ip_address_copy (rp_info_ptr->rp_addr);
					
					best_rp_changed = OPC_TRUE;
					
					overwrite_flag = rp_info_ptr->overwrite;
					}
				
				else if ((best_rp_source == IpC_RP_Info_Source_Static)
					&& (rp_info_ptr->rp_source_proto == IpC_RP_Info_Source_Static))
					{
					best_rp_changed = ip_pim_sm_two_static_rps_compare (rp_info_ptr->grp_addr, mask_address, rp_info_ptr->rp_addr,
						&best_match_ip_address, &best_match_ip_mask, &best_rp_addr);
					

					}
				else if ((best_rp_source == IpC_RP_Info_Source_Static) && 
					((rp_info_ptr->rp_source_proto == IpC_RP_Info_Source_Auto_RP) || 
						(rp_info_ptr->rp_source_proto == IpC_RP_Info_Source_Bootstrap)))
					{
					/* Auto-RP overwrites static entries unles overwrite flag set.	*/
					best_rp_changed = ip_pim_sm_static_dynamic_compare (rp_info_ptr->grp_addr, mask_address, rp_info_ptr->rp_addr,
						&best_match_ip_address, &best_match_ip_mask, &best_rp_addr, &overwrite_flag);
					}
				else if ((best_rp_source == IpC_RP_Info_Source_Auto_RP) &&
					(rp_info_ptr->rp_source_proto == IpC_RP_Info_Source_Auto_RP))
					{
					ip_pim_sm_two_auto_rps_compare (rp_info_ptr->grp_addr, mask_address, rp_info_ptr->rp_addr,
						&best_match_ip_address, &best_match_ip_mask, &best_rp_addr);
					}
				else if ((best_rp_source == IpC_RP_Info_Source_Bootstrap) &&
					(rp_info_ptr->rp_source_proto == IpC_RP_Info_Source_Bootstrap))
					{
					best_rp_changed = ip_pim_sm_two_bootstrap_compare (rp_info_ptr->grp_addr, mask_address, rp_info_ptr->rp_addr, rp_info_ptr->priority,
						&best_match_ip_address, &best_match_ip_mask, &best_rp_addr, &best_priority, grp_addr, hash_mask);
					}

				}
				
			if (best_rp_changed == OPC_TRUE)
				{
				best_rp_source = rp_info_ptr->rp_source_proto;
		
				overwrite_flag = rp_info_ptr->overwrite;
				}
			}
		else
			{
			/* Group address was defined using ACL.					*/
			/* Check whether this ACL permits the group address.	*/
			permit_flag = Inet_Acl_Std_Apply_Address (rp_info_ptr->acl_list_ptr, inet_grp_addr, 
								&acl_ip_address, &acl_ip_mask);
						
			if (permit_flag == OPC_TRUE)
				{	
				if (best_rp_source == IpC_RP_Info_Source_Invalid)
					{
					/* Store the best match group address and mask.	*/
					best_match_ip_address = ip_address_copy (acl_ip_address);
					best_match_ip_mask = ip_address_copy (acl_ip_mask);
				
					/* Store the best RP address	*/
					best_rp_addr = ip_address_copy (rp_info_ptr->rp_addr);
					
					best_rp_changed = OPC_TRUE;
					
					best_rp_source 	= rp_info_ptr->rp_source_proto;
					
					overwrite_flag 	= rp_info_ptr->overwrite;
					}
				else if ((best_rp_source == IpC_RP_Info_Source_Static)
					&& (rp_info_ptr->rp_source_proto == IpC_RP_Info_Source_Static))
					{
					best_rp_changed = ip_pim_sm_two_static_rps_compare (acl_ip_address, acl_ip_mask, rp_info_ptr->rp_addr,
						&best_match_ip_address, &best_match_ip_mask, &best_rp_addr);
					}
				else if ((best_rp_source == IpC_RP_Info_Source_Static)
					&& ((rp_info_ptr->rp_source_proto == IpC_RP_Info_Source_Auto_RP) || 
						(rp_info_ptr->rp_source_proto == IpC_RP_Info_Source_Bootstrap)))
					{
					/* Auto-RP overwrites static entries unles overwrite flag set.	*/
					best_rp_changed = ip_pim_sm_static_dynamic_compare (acl_ip_address, acl_ip_mask, rp_info_ptr->rp_addr,
						&best_match_ip_address, &best_match_ip_mask, &best_rp_addr, &overwrite_flag);
					}
				else if ((best_rp_source == IpC_RP_Info_Source_Auto_RP) &&
					(rp_info_ptr->rp_source_proto == IpC_RP_Info_Source_Auto_RP))
					{
					ip_pim_sm_two_auto_rps_compare (acl_ip_address, acl_ip_mask, rp_info_ptr->rp_addr,
						&best_match_ip_address, &best_match_ip_mask, &best_rp_addr);
					}
				else if ((best_rp_source == IpC_RP_Info_Source_Auto_RP) &&
					(rp_info_ptr->rp_source_proto == IpC_RP_Info_Source_Bootstrap))
					{
					ip_pim_sm_auto_bootstrap_compare ();
					}
				else if ((best_rp_source == IpC_RP_Info_Source_Bootstrap) &&
					(rp_info_ptr->rp_source_proto == IpC_RP_Info_Source_Bootstrap))
					{
					best_rp_changed = ip_pim_sm_two_bootstrap_compare (acl_ip_address, acl_ip_mask, rp_info_ptr->rp_addr, rp_info_ptr->priority,
						&best_match_ip_address, &best_match_ip_mask, &best_rp_addr, &best_priority, grp_addr, hash_mask);
					}
				
				if (best_rp_changed == OPC_TRUE)
					{
					best_rp_source = rp_info_ptr->rp_source_proto;
		
					overwrite_flag = rp_info_ptr->overwrite;
					
					/* Store priority.	*/
					best_priority = rp_info_ptr->priority;
					}
				}			
			}
		}
	
	/* An RP has been found. Insert it into the hash table, 	*/
	/* so as we can do faster lookup next time.					*/
	
	/* Allocate memory for group address.	*/
	grp_addr_ptr = (char*) op_prg_mem_alloc ((strlen (grp_addr_str) + 1) * sizeof (char));
	
	/* Copy the group address.	*/
	strcpy (grp_addr_ptr, grp_addr_str);
		
	/* Allocate memory for the RP address.	*/
	rp_addr_ptr = (IpT_Address*) op_prg_mem_alloc (sizeof (IpT_Address));
	
	*rp_addr_ptr = ip_address_copy (best_rp_addr); 
							
	prg_string_hash_table_item_insert (rp_hash_table_ptr, grp_addr_ptr, rp_addr_ptr, &dummy);
		
	FRET (best_rp_addr);
	}


Boolean
ip_pim_sm_two_static_rps_compare (IpT_Address current_group_addr, IpT_Address current_group_mask, IpT_Address current_rp_addr,
	IpT_Address* best_group_addr_ptr, IpT_Address* best_group_mask_ptr, IpT_Address* best_rp_addr_ptr)
	{
	Boolean				compare_value;
	
	/* Compare 2 static RPs and return the best one.	*/
	/* Criteria:										*/
	/* 1. If the new RP definition has a longer prefix,	*/
	/* 	  select it.									*/
	/* 2. If theprefixes are equal, take the RP with	*/
	/*    higher IP address.							*/
	/* 3. If there was no match so far (best group mask	*/
	/*    would be set to an invalid address, take the 	*/
	/* 	  current one.									*/
	FIN (ip_pim_sm_two_static_rps_compare (<args>));
	
	/* The ACL permits the group address.	*/
	compare_value = ip_address_ptr_compare (best_group_mask_ptr, &current_group_mask);
								
	if ((ip_address_equal (*best_group_mask_ptr, IPC_ADDR_INVALID)) || (compare_value == 1) || 
		((compare_value == 0) && (ip_address_ptr_compare (best_rp_addr_ptr, &current_rp_addr) == 1)))
		{
		/* Store the best match group address and mask.	*/
		*best_group_addr_ptr = ip_address_copy (current_group_addr);
		*best_group_mask_ptr = ip_address_copy (current_group_mask);
				
		/* Store the best RP address	*/
		*best_rp_addr_ptr = ip_address_copy (current_rp_addr);
							
		FRET (OPC_TRUE);
		}
	
	FRET (OPC_FALSE);
	}


Boolean
ip_pim_sm_static_dynamic_compare (IpT_Address current_group_addr, IpT_Address current_group_mask, IpT_Address current_rp_addr,
	IpT_Address* best_group_addr_ptr, IpT_Address* best_group_mask_ptr, IpT_Address* best_rp_addr_ptr, Boolean* overwrite_flag_ptr)
	{
	/** Compares RP statically configured on a router with	**/
	/** one found dynamically by auto-rp or bootstrap.		**/
	/** If overwrite flag is set, static RP conf should be	**/
	/** used. Otherwise use the dynamically found RP.		**/
	FIN (ip_pim_sm_static_dynamic_compare());
	
	if (*overwrite_flag_ptr == OPC_TRUE)
		{
		/* Auto-RP entry should not overwrite static entry.	*/
		FRET (OPC_FALSE);
		}
	else
		{
		/* Store the best match group address and mask.	*/
		*best_group_addr_ptr = ip_address_copy (current_group_addr);
		*best_group_mask_ptr = ip_address_copy (current_group_mask);
				
		/* Store the best RP address	*/
		*best_rp_addr_ptr = ip_address_copy (current_rp_addr);
	
		/* Reset overwrite flag.	*/
		*overwrite_flag_ptr = OPC_FALSE;

		FRET (OPC_TRUE);
		}
	}

Boolean
ip_pim_sm_auto_bootstrap_compare (void)
	{	
	/** Auto-RP routes are preferredover bootstrap.	**/
	FIN (ip_pim_sm_auto_bootstrap_compare (<args>));
	
	/* No change should be performed.	*/
	/* Just return.						*/
	FRET (OPC_FALSE);
	}

Boolean
ip_pim_sm_two_auto_rps_compare (IpT_Address current_group_addr, IpT_Address current_group_mask, IpT_Address current_rp_addr,
	IpT_Address* best_group_addr_ptr, IpT_Address* best_group_mask_ptr, IpT_Address* best_rp_addr_ptr)
	{
	
	/* Compares 2 RPs found by auto-RP and returns the better one.	*/
	/* Rule: RP with a higher RP address should be used.			*/
	FIN (ip_pim_sm_two_auto_rps_compare (<args>));
	
	/* The ACL permits the group address.	*/
	if (ip_address_ptr_compare (best_rp_addr_ptr, &current_rp_addr) == 1)
		{
		/* This RP has a higher IP address. Take it.	*/
		
		/* Store the best match group address and mask.	*/
		*best_group_addr_ptr = ip_address_copy (current_group_addr);
		*best_group_mask_ptr = ip_address_copy (current_group_mask);
				
		/* Store the best RP address	*/
		*best_rp_addr_ptr = ip_address_copy (current_rp_addr);
	
		FRET (OPC_TRUE);
		}

	FRET (OPC_FALSE);
	}

Boolean
ip_pim_sm_two_bootstrap_compare (IpT_Address current_group_addr, IpT_Address current_group_mask, IpT_Address current_rp_addr, int priority,
	IpT_Address* best_group_addr_ptr, IpT_Address* best_group_mask_ptr, IpT_Address* best_rp_addr_ptr, int* best_priority_ptr, 
	int hash_mask, IpT_Address grp_addr)
	{
	Boolean				compare_value = -1, best_value_changed = OPC_FALSE;
	double 				best_hash_value, current_hash_value;
	
	/** Criteria: 												**/
	/** 1. Longest prefix match.								**/
	/** 2. Highest priority										**/
	/** 3. Output from PIM hash function.						**/
	/** See section 4.8.1 from deaft-ietf-pim-sm-v2-new-09.txt	**/
	FIN (ip_pim_sm_two_auto_rps_compare (<args>));
	
	if (ip_address_equal (*best_group_mask_ptr, IPC_ADDR_INVALID))
		best_value_changed = OPC_TRUE;
	else
		compare_value = ip_address_ptr_compare (best_group_mask_ptr, &current_group_mask);
		
	if (compare_value == 1)
		best_value_changed = OPC_TRUE;
	else if (compare_value == 0)
		{
		/* Compare the priorities.	*/
		if (priority > *best_priority_ptr)
			best_value_changed = OPC_TRUE;
		else if (priority == *best_priority_ptr)
			{
			best_hash_value = (1103515245 * ((1103515245 * (grp_addr & hash_mask) + 12345) ^ (*best_rp_addr_ptr)) + 12345);
			
			best_hash_value = best_hash_value - (floor (best_hash_value / (pow (2.0, 31))) * pow (2.0, 31));
			
			current_hash_value = (1103515245 * ((1103515245 * (grp_addr & hash_mask) + 12345) ^ (*best_rp_addr_ptr)) + 12345);
												 
			current_hash_value = current_hash_value - (floor (current_hash_value / (pow (2.0, 31))) * (pow (2.0, 31)));									 
			
			if (current_hash_value > best_hash_value)
				best_value_changed = OPC_TRUE;
			}
		}
	
	if (best_value_changed == OPC_TRUE)
		{
		/* This RP definition is a better 			*/
		/* match than the previous one. Use it.		*/
		*best_group_addr_ptr 	= ip_address_copy (current_group_addr);
		*best_group_mask_ptr 	= ip_address_copy (current_group_mask); 
		*best_rp_addr_ptr 		= ip_address_copy (current_rp_addr);
		*best_priority_ptr 		= priority;
		
		FRET (OPC_TRUE);
		}
	
	FRET (OPC_FALSE);
	}


IpT_Pim_Sm_Rte_Entry*
ip_pim_sm_rte_entry_alloc (void)
	{
	static Boolean			rte_entry_pmo_defined=OPC_FALSE;
	static Pmohandle		rte_entry_pmh;
	IpT_Pim_Sm_Rte_Entry*	rte_entry_ptr;

	/** Allocates memory from a pooled memory for IpT_Pim_Sm_Rte_Entry data **/
	/** structure, initializes its fields and returns a pointer to it		**/
	FIN (ip_pim_sm_rte_entry_alloc (void));

	/* Define a pooled memory object for IpT_Pim_Sm_Rte_Entry	*/
	/* data structure, if it is not yet defined					*/
	if (rte_entry_pmo_defined == OPC_FALSE)
		{
		/* Set the pooled memory defined variable to OPC_TRUE	*/
		/* to prevent redundant definitions						*/
		rte_entry_pmo_defined = OPC_TRUE;

		/* Define the pooled memory for IpT_Pim_Sm_Rte_Entry data structure	*/
		rte_entry_pmh = op_prg_pmo_define ("IpT_Pim_Sm_Rte_Entry data structures",
							sizeof (IpT_Pim_Sm_Rte_Entry), 64);
		}

	/* Allocate memory from the pool */
	rte_entry_ptr = (IpT_Pim_Sm_Rte_Entry *) op_prg_pmo_alloc (rte_entry_pmh);

	/* Check if memory has been allocated */
	if (rte_entry_ptr == OPC_NIL)
		{
		/* Memory is not allocated. Report an error message and terminate the simulation */
		ip_pim_sm_support_error ("Couldn't allocate memory for IpT_Pim_Sm_Rte_Entry data structure",
			"from the pooled memory", OPC_NIL);
		}

	/* Initialize the fields of this data structure */
	rte_entry_ptr->src_addr = IPC_ADDR_INVALID;
	rte_entry_ptr->grp_addr = IPC_ADDR_INVALID;
	rte_entry_ptr->rpt_flag = OPC_FALSE;
	rte_entry_ptr->spt_flag = OPC_FALSE;
	rte_entry_ptr->wc_flag = OPC_FALSE;
	rte_entry_ptr->in_intf = OPC_INT_UNDEF;
	rte_entry_ptr->in_intf_addr = ip_address_copy (IPC_ADDR_INVALID); 
	rte_entry_ptr->out_intf_table_lptr = op_prg_list_create ();
	rte_entry_ptr->pkt_count_lptr = OPC_NIL;

	rte_entry_ptr->send_register_msgs = OPC_TRUE;
	rte_entry_ptr->send_reg_stop_msgs = OPC_TRUE;

	/* Return a pointer to the allocated memory */
	FRET (rte_entry_ptr);
	}


void
ip_pim_sm_rte_entry_dealloc (IpT_Pim_Sm_Rte_Entry* rte_entry_ptr)
	{
	int									oif_table_size, i;
	IpT_Pim_Sm_Out_Intf_Table_Entry*	out_intf_table_entry_ptr;


	/** Deallocates the memory for IpT_Pim_Sm_Rte_Entry data structure and its fields	**/
	FIN (ip_pim_sm_rte_entry_dealloc (rte_entry_ptr));

	/* Loop through each of the elements in the oif table	*/
	/* and cancel any oif expiration events that may have	*/
	/* been scheduled.										*/
	oif_table_size = op_prg_list_size (rte_entry_ptr->out_intf_table_lptr);
	
	for (i = 0; i < oif_table_size; i++)
		{
		/* Get a handle on the ith entry.					*/
		out_intf_table_entry_ptr = (IpT_Pim_Sm_Out_Intf_Table_Entry *) op_prg_list_remove (rte_entry_ptr->out_intf_table_lptr, PRGC_LISTPOS_HEAD);
		
		ip_pim_sm_out_intf_table_entry_dealloc (out_intf_table_entry_ptr);		
		}

	/* Deallocate the Out Interface list	*/
	op_prg_mem_free (rte_entry_ptr->out_intf_table_lptr);

	/* Deallocate the Packet count list, only if its created	*/
	if (rte_entry_ptr->pkt_count_lptr != OPC_NIL)
		{
		/* Deallocate the elements of the Packet count list	*/
		op_prg_list_free (rte_entry_ptr->pkt_count_lptr);

		/* Deallocate the Packet count list	*/
		op_prg_mem_free (rte_entry_ptr->pkt_count_lptr);
		}

	/* Destroy the IP addresses	*/
	ip_address_destroy (rte_entry_ptr->src_addr);
	ip_address_destroy (rte_entry_ptr->grp_addr);

	/* Make sure to cancel the Data Timeout event if it was	*/
	/* ever scheduled.										*/
	op_ev_cancel_if_pending (rte_entry_ptr->data_timeout_evhandle);
	
	/* Cancel all other timer events associated with this	*/
	/* route entry.											*/
	op_ev_cancel_if_pending (rte_entry_ptr->send_reg_stop_evhandle);
	op_ev_cancel_if_pending (rte_entry_ptr->send_reg_evhandle);

	/* Deallocate the data structure	*/
	op_prg_mem_free (rte_entry_ptr);

	FOUT;
	}


IpT_Pim_Sm_Dr_Entry*
ip_pim_sm_dr_entry_alloc (void)
	{
	static Boolean			dr_entry_pmo_defined=OPC_FALSE;
	static Pmohandle		dr_entry_pmh;
	IpT_Pim_Sm_Dr_Entry*	dr_entry_ptr;

	/** Allocates memory from a pooled memory for IpT_Pim_Sm_Dr_Entry data	**/
	/** structure, initializes its fields and returns a pointer to it 		**/
	FIN (ip_pim_sm_dr_entry_alloc (void));

	/* Define a pooled memory object for IpT_Pim_Sm_Dr_Entry	*/
	/* data structure, if it is not yet defined					*/
	if (dr_entry_pmo_defined == OPC_FALSE)
		{
		/* Set the pooled memory defined variable to OPC_TRUE	*/
		/* to prevent redundant definitions						*/
		dr_entry_pmo_defined = OPC_TRUE;

		/* Define the pooled memory for IpT_Pim_Sm_Dr_Entry data structure	*/
		dr_entry_pmh = op_prg_pmo_define ("IpT_Pim_Sm_Dr_Entry data structures",
							sizeof (IpT_Pim_Sm_Dr_Entry), 32);
		}

	/* Allocate memory from the pool */
	dr_entry_ptr = (IpT_Pim_Sm_Dr_Entry *) op_prg_pmo_alloc (dr_entry_pmh);

	/* Check if memory has been allocated */
	if (dr_entry_ptr == OPC_NIL)
		{
		/* Memory is not allocated. Report an error message and terminate the simulation */
		ip_pim_sm_support_error ("Couldn't allocate memory for IpT_Pim_Sm_Dr_Entry data structure",
			"from the pooled memory", OPC_NIL);
		}

	/* Initialize the fields of the data structure	*/
	dr_entry_ptr->dr_ip_addr = IPC_ADDR_INVALID;
	dr_entry_ptr->i_am_dr_flag = OPC_FALSE;
	dr_entry_ptr->nbr_entry_ptr = OPC_NIL;

	/* Return a pointer to the allocated memory */
	FRET (dr_entry_ptr);
	}


void
ip_pim_sm_dr_entry_dealloc (IpT_Pim_Sm_Dr_Entry* dr_entry_ptr)
	{
	/** Deallocates the memory for IpT_Pim_Sm_Dr_Entry data structure	**/
	FIN (ip_pim_sm_rte_entry_dealloc (dr_entry_ptr));

	/* Destroy the IP addresses	*/
	ip_address_destroy (dr_entry_ptr->dr_ip_addr);

	/* Make sure to cancel the timeout event.  A check should be	*/
	/* done before canceling the event to make sure that this		*/
	/* function was not called as a result of this entry timing out.*/
	op_ev_cancel_if_pending (dr_entry_ptr->timeout_evhandle);

	/* Deallocate the memory	*/
	op_prg_mem_free (dr_entry_ptr);

	FOUT;
	}


IpT_Pim_Sm_Nbr_Entry*
ip_pim_sm_nbr_entry_alloc (void)
	
/* Allocates memory from a pooled memory for IpT_Pim_Sm_Nbr_Entry data	*/
/* structure, initializes its fields and returns a pointer to it 		*/
	
	{
	static Boolean			nbr_entry_pmo_defined = OPC_FALSE;
	static Pmohandle		nbr_entry_pmh;
	IpT_Pim_Sm_Nbr_Entry*	nbr_entry_ptr;
	
	
	FIN (ip_pim_sm_nbr_entry_alloc (void));
	
	/* Define a pooled memory object for IpT_Pim_Sm_Nbr_Entry data		*/
	/* structure, if it is not yet defined								*/
	if (nbr_entry_pmo_defined == OPC_FALSE)
		{
		/* Set the pooled memory defined variable to OPC_TRUE to prevent*/
		/* redundant definitions										*/
		nbr_entry_pmo_defined = OPC_TRUE;

		/* Define the pooled memory for IpT_Pim_Sm_Nbr_Entry data		*/
		/* structure													*/
		nbr_entry_pmh = op_prg_pmo_define ("IpT_Pim_Sm_Nbr_Entry data structures",
							sizeof (IpT_Pim_Sm_Nbr_Entry), 100);
		}

	/* Allocate memory from the pool 									*/
	nbr_entry_ptr = (IpT_Pim_Sm_Nbr_Entry *) op_prg_pmo_alloc (nbr_entry_pmh);
	
	/* Check if memory has been allocated 								*/
	if (nbr_entry_ptr == OPC_NIL)
		{
		/* Memory is not allocated. Report an error message and			*/
		/* terminate the simulation 									*/
		ip_pim_sm_support_error ("Couldn't allocate memory for IpT_Pim_Sm_Nbr_Entry data structure",
			"from the pooled memory", OPC_NIL);
		}
	
	/* Initialize the fields of the data structure						*/
	nbr_entry_ptr->nbr_ip_addr = IPC_ADDR_INVALID;
	nbr_entry_ptr->intf_num = OPC_INT_UNDEF;
	nbr_entry_ptr->dr_flag = OPC_FALSE;
	nbr_entry_ptr->hold_time = 105.0;
	nbr_entry_ptr->last_update_time = op_sim_time ();
	
	FRET (nbr_entry_ptr);
	}


void
ip_pim_sm_nbr_entry_dealloc (IpT_Pim_Sm_Nbr_Entry* nbr_entry_ptr)
	
/* Deallocates the memory for IpT_Pim_Sm_Nbr_Entry data structure		*/
	
	{
	FIN (ip_pim_sm_nbr_entry_dealloc (nbr_entry_ptr));
	
	/* Destroy the IP addresses											*/
	ip_address_destroy (nbr_entry_ptr->nbr_ip_addr);
	
	/* Deallocate the memory											*/
	op_prg_mem_free (nbr_entry_ptr);
	
	FOUT;
	}


IpT_Pim_Sm_Nbr_Entry*
ip_pim_sm_nbr_entry_get (List* nbr_lptr,
						 IpT_Address nbr_ip_addr)
	
/* Returns the nbr_entry structure corresponding to the provided	*/
/* neighbor IP address.  If no entry is found for the given address,*/
/* this function will return NIL back.								*/
	
	{
	int							num_nbrs;
	int							i;
	IpT_Pim_Sm_Nbr_Entry*		nbr_entry_ptr = OPC_NIL;
	
	
	FIN (ip_pim_sm_nbr_entry_get (nbr_lptr, nbr_ip_addr));
	
	/* Get a handle on the size of the nbr list.					*/
	num_nbrs = op_prg_list_size (nbr_lptr);
	
	/* Loop through the list and search for the entry that			*/
	/* corresponds to the nbr address provided.						*/
	for (i = 0; i < num_nbrs; i++)
		{
		/* Get a handle on the ith entry in the list.				*/
		nbr_entry_ptr = (IpT_Pim_Sm_Nbr_Entry *) op_prg_list_access (nbr_lptr, i);
		
		/* Check if this is the entry we are looking for.			*/
		if (ip_address_equal (nbr_entry_ptr->nbr_ip_addr, nbr_ip_addr))
			{
			/* This is the entry we are looking for.  Return this	*/
			/* value to the calling function.						*/
			FRET (nbr_entry_ptr);
			}
		}
	
	/* Entry was not found.  Return NIL.							*/
	FRET (OPC_NIL);
	}


IpT_Pim_Sm_Join_Prune_Src*
ip_pim_sm_join_prune_src_create (IpT_Pim_Sm_Rte_Entry* rte_entry_ptr,
								 IpT_Address src_addr,
								 Boolean wc_flag,
								 Boolean rpt_flag)
	
/* Allocates a Join_Prune_Src data structure and sets the members of	*/
/* the data structure to their correct values.  Will then return the	*/
/* newly created/properly set data structure.							*/
	
	{
	IpT_Pim_Sm_Join_Prune_Src*		join_prune_src_ptr = OPC_NIL;
	
	
	FIN (ip_pim_sm_join_prune_src_create (rte_entry_ptr, src_addr, wc_flag, rpt_flag));
	
	/* Create the Join/Prune Source data structure						*/
	join_prune_src_ptr = ip_pim_sm_join_prune_src_alloc ();

	/* Set the fields of Join/Prune Source data structure				*/
	join_prune_src_ptr->src_addr = src_addr;
	join_prune_src_ptr->wc_bit = wc_flag;
	join_prune_src_ptr->rpt_bit = rpt_flag;
	
	FRET (join_prune_src_ptr);
	}


IpT_Pim_Sm_Join_Prune_List_Elem*
ip_pim_sm_join_prune_grp_create (IpT_Pim_Sm_Rte_Entry* rte_entry_ptr)
	
/* Allocates a Join_Prune_List_Elem data structure and sets the members	*/
/* of the data structure to their correct values.  Will then return 	*/
/* the newly created/properly set data structure.						*/
	
	{
	IpT_Pim_Sm_Join_Prune_List_Elem* 	join_prune_lelem_ptr = OPC_NIL;
	
	
	FIN (ip_pim_sm_join_prune_grp_create (rte_entry_ptr));
	
	/* Create the Join/Prune list element								*/
	join_prune_lelem_ptr = ip_pim_sm_join_prune_list_elem_alloc ();

	/* Set the fields of Join/Prune list element						*/
	join_prune_lelem_ptr->grp_addr = rte_entry_ptr->grp_addr;
	
	FRET (join_prune_lelem_ptr);
	}


void
ip_pim_sm_join_prune_list_src_insert (IpT_Pim_Sm_Join_Prune_List_Elem* join_prune_lelem_ptr,
									  IpT_Pim_Sm_Join_Prune_Src* join_prune_src_ptr,
									  Boolean join_prune)
	
/* This function will add the join_prune_src_ptr to the Join/Prune lists*/
/* in the join_prune_lelem_ptr.  It will be added to the Join list if	*/
/* the join_prune flag is TRUE, and to the Prune list if the flag is	*/
/* FALSE.																*/
	
	{
	FIN (ip_pim_sm_join_prune_list_src_insert (join_prune_lelem_ptr, join_prune_src_ptr, join_prune));

	if (join_prune == OPC_TRUE)
		{
		/* The route entry is added to the join list	*/
		join_prune_lelem_ptr->num_join_src++;

		/* Add the source to the Join list	*/
		op_prg_list_insert (join_prune_lelem_ptr->join_src_lptr, join_prune_src_ptr, OPC_LISTPOS_TAIL);
		}
	else
		{
		/* The route entry is added to the prune list	*/
		join_prune_lelem_ptr->num_prune_src++;

		/* Add the source to the Prune list	*/
		op_prg_list_insert (join_prune_lelem_ptr->prune_src_lptr, join_prune_src_ptr, OPC_LISTPOS_TAIL);
		}
	
	FOUT;
	}


void
ip_pim_sm_join_prune_list_grp_insert (IpT_Pim_Sm_Join_Prune_Msg* join_prune_msg_ptr,
									  IpT_Pim_Sm_Join_Prune_List_Elem* join_prune_lelem_ptr)
	
	{
	FIN (ip_pim_sm_join_prune_list_grp_insert (join_prune_msg_ptr, join_prune_lelem_ptr));
	
	/* Increment the number of groups for which a join/prune message	*/
	/* is being sent.													*/
	join_prune_msg_ptr->num_grps++;
	
	/* Place the prune_lelem data structure into the join/prune list	*/
	op_prg_list_insert (join_prune_msg_ptr->join_prune_lptr, join_prune_lelem_ptr, OPC_LISTPOS_TAIL);
	
	FOUT;
	}


IpT_Pim_Sm_Hello_Msg*
ip_pim_sm_hello_msg_create (void)
	{
	static Boolean			hello_msg_pmo_defined=OPC_FALSE;
	static Pmohandle		hello_msg_pmh;
	IpT_Pim_Sm_Hello_Msg*	hello_msg_ptr;

	/** Allocates memory from a pooled memory for IpT_Pim_Sm_Hello_Msg data	**/
	/** structure, initializes its fields and returns a pointer to it 		**/
	FIN (ip_pim_sm_hello_msg_create (void));

	/* Define a pooled memory object for IpT_Pim_Sm_Hello_Msg	*/
	/* data structure, if it is not yet defined					*/
	if (hello_msg_pmo_defined == OPC_FALSE)
		{
		/* Set the pooled memory defined variable to OPC_TRUE	*/
		/* to prevent redundant definitions						*/
		hello_msg_pmo_defined = OPC_TRUE;

		/* Define the pooled memory for IpT_Pim_Sm_Hello_Msg data structure	*/
		hello_msg_pmh = op_prg_pmo_define ("IpT_Pim_Sm_Hello_Msg data structures",
							sizeof (IpT_Pim_Sm_Hello_Msg), 32);
		}

	/* Allocate memory from the pool */
	hello_msg_ptr = (IpT_Pim_Sm_Hello_Msg *) op_prg_pmo_alloc (hello_msg_pmh);

	/* Check if memory has been allocated */
	if (hello_msg_ptr == OPC_NIL)
		{
		/* Memory is not allocated. Report an error message and terminate the simulation */
		ip_pim_sm_support_error ("Couldn't allocate memory for IpT_Pim_Sm_Hello_Msg data structure",
			"from the pooled memory", OPC_NIL);
		}

	/* Initialize the fields of the data structure	*/
	hello_msg_ptr->option_type = OPC_INT_UNDEF;
	hello_msg_ptr->option_len = 0;
	hello_msg_ptr->option_value = -1.0;

	/* Return a pointer to the allocated memory */
	FRET (hello_msg_ptr);
	}


IpT_Pim_Sm_Hello_Msg*
ip_pim_sm_hello_msg_copy (IpT_Pim_Sm_Hello_Msg* hello_msg_ptr)
	{
	IpT_Pim_Sm_Hello_Msg* copy_hello_msg_ptr;

	/** Makes a copy of the given Hello message and returns a pointer to the copy	**/
	FIN (ip_pim_sm_hello_msg_copy (hello_msg_ptr));

	/* Create a Hello message	*/
	copy_hello_msg_ptr = ip_pim_sm_hello_msg_create ();

	/* Copy the contents of the given Hello message	*/
	op_prg_mem_copy (hello_msg_ptr, copy_hello_msg_ptr, sizeof (IpT_Pim_Sm_Hello_Msg));

	/* Return a pointer to the copy */
	FRET (copy_hello_msg_ptr);
	}


void
ip_pim_sm_hello_msg_destroy (IpT_Pim_Sm_Hello_Msg* hello_msg_ptr)
	{
	/** Deallocates the memory for IpT_Pim_Sm_Hello_Msg data structure	**/
	FIN (ip_pim_sm_hello_msg_destroy (hello_msg_ptr));

	/* Deallocate the memory	*/
	op_prg_mem_free (hello_msg_ptr);

	FOUT;
	}


void
ip_pim_sm_hello_msg_print (IpT_Pim_Sm_Hello_Msg* hello_msg_ptr, PrgT_List* output_lptr)
	{
	char	temp_str [256];
	char*	alloc_str;

	/** Places the contents of the Hello message structure	**/
	/** in a printable format in the given list				**/
	FIN (ip_pim_sm_hello_msg_print (hello_msg_ptr, output_lptr));

	sprintf (temp_str, "      OptionType        int         %-16d(16)", hello_msg_ptr->option_type);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_lptr)

	sprintf (temp_str, "      OptionLength      int         %-16d(16)", hello_msg_ptr->option_len);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_lptr)

	sprintf (temp_str, "      OptionValue       double      %-16.6f(32)", hello_msg_ptr->option_value);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_lptr)

	FOUT;
	}


IpT_Pim_Sm_Register_Msg*
ip_pim_sm_register_msg_create (void)
	{
	static Boolean				reg_msg_pmo_defined=OPC_FALSE;
	static Pmohandle			reg_msg_pmh;
	IpT_Pim_Sm_Register_Msg*	reg_msg_ptr;

	/** Allocates memory from a pooled memory for IpT_Pim_Sm_Register_Msg data	**/
	/** structure, initializes its fields and returns a pointer to it	 		**/
	FIN (ip_pim_sm_register_msg_create (void));

	/* Define a pooled memory object for IpT_Pim_Sm_Register_Msg	*/
	/* data structure, if it is not yet defined						*/
	if (reg_msg_pmo_defined == OPC_FALSE)
		{
		/* Set the pooled memory defined variable to OPC_TRUE	*/
		/* to prevent redundant definitions						*/
		reg_msg_pmo_defined = OPC_TRUE;

		/* Define the pooled memory for IpT_Pim_Sm_Register_Msg data structure	*/
		reg_msg_pmh = op_prg_pmo_define ("IpT_Pim_Sm_Register_Msg data structures",
							sizeof (IpT_Pim_Sm_Register_Msg), 64);
		}

	/* Allocate memory from the pool */
	reg_msg_ptr = (IpT_Pim_Sm_Register_Msg *) op_prg_pmo_alloc (reg_msg_pmh);

	/* Check if memory has been allocated */
	if (reg_msg_ptr == OPC_NIL)
		{
		/* Memory is not allocated. Report an error message and terminate the simulation */
		ip_pim_sm_support_error ("Couldn't allocate memory for IpT_Pim_Sm_Register_Msg data structure",
			"from the pooled memory", OPC_NIL);
		}

	/* Initialize the fields of the data structure	*/
	reg_msg_ptr->border_bit = OPC_FALSE;
	reg_msg_ptr->null_bit = OPC_FALSE;

	/* Return a pointer to the allocated memory */
	FRET (reg_msg_ptr);
	}


IpT_Pim_Sm_Register_Msg*
ip_pim_sm_register_msg_copy (IpT_Pim_Sm_Register_Msg* reg_msg_ptr)
	{
	IpT_Pim_Sm_Register_Msg* copy_reg_msg_ptr;

	/** Makes a copy of the given Register message and returns a pointer to the copy	**/
	FIN (ip_pim_sm_reg_msg_copy (reg_msg_ptr));

	/* Create a Register message	*/
	copy_reg_msg_ptr = ip_pim_sm_register_msg_create ();

	/* Copy the contents of the given Register message	*/
	copy_reg_msg_ptr->border_bit = reg_msg_ptr->border_bit;
	copy_reg_msg_ptr->null_bit = reg_msg_ptr->null_bit;

	/* Return a pointer to the copy */
	FRET (copy_reg_msg_ptr);
	}


void
ip_pim_sm_register_msg_destroy (IpT_Pim_Sm_Register_Msg* reg_msg_ptr)
	{
	/** Deallocates the memory for IpT_Pim_Sm_Register_Msg data structure	**/
	FIN (ip_pim_sm_register_msg_destroy (reg_msg_ptr));

	/* Deallocate the memory	*/
	op_prg_mem_free (reg_msg_ptr);

	FOUT;
	}


void
ip_pim_sm_register_msg_print (IpT_Pim_Sm_Register_Msg* reg_msg_ptr, PrgT_List* output_lptr)
	{
	char	temp_str [256];
	char*	alloc_str;

	/** Places the contents of the Register message structure	**/
	/** in a printable format in the given list				**/
	FIN (ip_pim_sm_register_msg_print (reg_msg_ptr, output_lptr));

	sprintf (temp_str, "      Border_bit        int         %-16d(1)", reg_msg_ptr->border_bit);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_lptr)

	sprintf (temp_str, "      Null_bit          int         %-16d(1)", reg_msg_ptr->null_bit);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_lptr)

	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_lptr)

	FOUT;
	}

IpT_Pim_Sm_Register_Stop_Msg*
ip_pim_sm_register_stop_msg_create (void)
	{
	static Boolean				reg_stop_msg_pmo_defined=OPC_FALSE;
	static Pmohandle			reg_stop_msg_pmh;
	IpT_Pim_Sm_Register_Stop_Msg*	reg_stop_msg_ptr;

	/** Allocates memory from a pooled memory for IpT_Pim_Sm_Register_Stop_Msg data	**/
	/** structure, initializes its fields and returns a pointer to it	 		**/
	FIN (ip_pim_sm_register_stop_msg_create (void));

	/* Define a pooled memory object for IpT_Pim_Sm_Register_Stop_Msg	*/
	/* data structure, if it is not yet defined						*/
	if (reg_stop_msg_pmo_defined == OPC_FALSE)
		{
		/* Set the pooled memory defined variable to OPC_TRUE	*/
		/* to prevent redundant definitions						*/
		reg_stop_msg_pmo_defined = OPC_TRUE;

		/* Define the pooled memory for IpT_Pim_Sm_Register_Stop_Msg data structure	*/
		reg_stop_msg_pmh = op_prg_pmo_define ("IpT_Pim_Sm_Register_Stop_Msg data structures",
							sizeof (IpT_Pim_Sm_Register_Stop_Msg), 64);
		}

	/* Allocate memory from the pool */
	reg_stop_msg_ptr = (IpT_Pim_Sm_Register_Stop_Msg *) op_prg_pmo_alloc (reg_stop_msg_pmh);

	/* Check if memory has been allocated */
	if (reg_stop_msg_ptr == OPC_NIL)
		{
		/* Memory is not allocated. Report an error message and terminate the simulation */
		ip_pim_sm_support_error ("Couldn't allocate memory for IpT_Pim_Sm_Register_Stop_Msg data structure",
			"from the pooled memory", OPC_NIL);
		}

	/* Initialize the fields of the data structure	*/
	reg_stop_msg_ptr->src_addr = ip_address_copy (IPC_ADDR_INVALID);
	reg_stop_msg_ptr->grp_addr = ip_address_copy (IPC_ADDR_INVALID);

	/* Return a pointer to the allocated memory */
	FRET (reg_stop_msg_ptr);
	}


IpT_Pim_Sm_Register_Stop_Msg*
ip_pim_sm_register_stop_msg_copy (IpT_Pim_Sm_Register_Stop_Msg* reg_stop_msg_ptr)
	{
	IpT_Pim_Sm_Register_Stop_Msg* copy_reg_stop_msg_ptr;

	/** Makes a copy of the given Register message and returns a pointer to the copy	**/
	FIN (ip_pim_sm_reg_stop_msg_copy (reg_stop_msg_ptr));

	/* Create a Register message	*/
	copy_reg_stop_msg_ptr = ip_pim_sm_register_stop_msg_create ();

	/* Copy the contents of the given Register stop message	*/
	copy_reg_stop_msg_ptr->src_addr = ip_address_copy (reg_stop_msg_ptr->src_addr);
	copy_reg_stop_msg_ptr->grp_addr = ip_address_copy (reg_stop_msg_ptr->grp_addr);

	/* Return a pointer to the copy */
	FRET (copy_reg_stop_msg_ptr);
	}


void
ip_pim_sm_register_stop_msg_destroy (IpT_Pim_Sm_Register_Stop_Msg* reg_stop_msg_ptr)
	{
	/** Deallocates the memory for IpT_Pim_Sm_Register_Stop_Msg data structure	**/
	FIN (ip_pim_sm_register_stop_msg_destroy (reg_stop_msg_ptr));

	/* Deallocate the memory	*/
	op_prg_mem_free (reg_stop_msg_ptr);

	FOUT;
	}


void
ip_pim_sm_register_stop_msg_print (IpT_Pim_Sm_Register_Stop_Msg* reg_stop_msg_ptr, PrgT_List* output_lptr)
	{
	char	temp_str [256];
	char	ip_addr_str [IPC_ADDR_STR_LEN];
	char*	alloc_str;

	/** Places the contents of the Register-Stop message structure	**/
	/** in a printable format in the given list				**/
	FIN (ip_pim_sm_register_stop_msg_print (reg_stop_msg_ptr, output_lptr));

	ip_address_print (ip_addr_str, reg_stop_msg_ptr->src_addr);
	sprintf (temp_str, "      Source ip_addr     %-16s(32)", ip_addr_str);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_lptr)

	ip_address_print (ip_addr_str, reg_stop_msg_ptr->grp_addr);
	sprintf (temp_str, "      Group ip_addr     %-16s(32)", ip_addr_str);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_lptr)

	FOUT;
	}


IpT_Pim_Sm_Join_Prune_Msg*
ip_pim_sm_join_prune_msg_create (void)
	{
	static Boolean				join_prune_msg_pmo_defined=OPC_FALSE;
	static Pmohandle			join_prune_msg_pmh;
	IpT_Pim_Sm_Join_Prune_Msg*	join_prune_msg_ptr;

	/** Allocates memory from a pooled memory for IpT_Pim_Sm_Join_Prune_Msg **/
	/** data structure, initializes its fields and returns a pointer to it 	**/
	FIN (ip_pim_sm_join_prune_msg_create (void));

	/* Define a pooled memory object for IpT_Pim_Sm_Join_Prune_Msg	*/
	/* data structure, if it is not yet defined						*/
	if (join_prune_msg_pmo_defined == OPC_FALSE)
		{
		/* Set the pooled memory defined variable to OPC_TRUE	*/
		/* to prevent redundant definitions						*/
		join_prune_msg_pmo_defined = OPC_TRUE;

		/* Define the pooled memory for IpT_Pim_Sm_Join_Prune_Msg data structure	*/
		join_prune_msg_pmh = op_prg_pmo_define ("IpT_Pim_Sm_Join_Prune_Msg data structures",
							sizeof (IpT_Pim_Sm_Join_Prune_Msg), 32);
		}

	/* Allocate memory from the pool */
	join_prune_msg_ptr = (IpT_Pim_Sm_Join_Prune_Msg *) op_prg_pmo_alloc (join_prune_msg_pmh);

	/* Check if memory has been allocated */
	if (join_prune_msg_ptr == OPC_NIL)
		{
		/* Memory is not allocated. Report an error message and terminate the simulation */
		ip_pim_sm_support_error ("Couldn't allocate memory for IpT_Pim_Sm_Join_Prune_Msg data structure",
			"from the pooled memory", OPC_NIL);
		}

	/* Initialize the fields of the data structure	*/
	join_prune_msg_ptr->upstream_neighbor_addr = IPC_ADDR_INVALID;
	join_prune_msg_ptr->num_grps = 0;
	join_prune_msg_ptr->hold_time = -1.0;
	join_prune_msg_ptr->join_prune_lptr = op_prg_list_create ();

	/* Return a pointer to the allocated memory */
	FRET (join_prune_msg_ptr);
	}


IpT_Pim_Sm_Join_Prune_Msg*
ip_pim_sm_join_prune_msg_copy (IpT_Pim_Sm_Join_Prune_Msg* join_prune_msg_ptr)
	{
	IpT_Pim_Sm_Join_Prune_Msg* 			copy_join_prune_msg_ptr;
	int									list_size, i;
	IpT_Pim_Sm_Join_Prune_List_Elem*	join_prune_lelem_ptr;
	IpT_Pim_Sm_Join_Prune_List_Elem*	copy_join_prune_lelem_ptr;

	/** Makes a copy of the given Join/Prune message and returns a pointer to the copy	**/
	FIN (ip_pim_sm_join_prune_msg_copy (join_prune_msg_ptr));

	/* Create a Join/Prune message	*/
	copy_join_prune_msg_ptr = ip_pim_sm_join_prune_msg_create ();

	/* Copy the contents of the given Join/Prune message to the new one	*/
	copy_join_prune_msg_ptr->upstream_neighbor_addr = ip_address_copy (join_prune_msg_ptr->upstream_neighbor_addr);
	copy_join_prune_msg_ptr->num_grps = join_prune_msg_ptr->num_grps;
	copy_join_prune_msg_ptr->hold_time = join_prune_msg_ptr->hold_time;

	/** Copy the elements of the list field	**/

	/* Determine the size of the list	*/
	list_size = op_prg_list_size (join_prune_msg_ptr->join_prune_lptr);

	/* Make a copy of each element of the list and store it	*/
	/* in the copy of the Join/Prune message				*/
	for (i=0; i<list_size; i++)
		{
		/* Obtain the ith element from the list */
		join_prune_lelem_ptr = (IpT_Pim_Sm_Join_Prune_List_Elem *) op_prg_list_access (join_prune_msg_ptr->join_prune_lptr, i);

		/* Create a copy of this element	*/
		copy_join_prune_lelem_ptr = ip_pim_sm_join_prune_list_elem_alloc ();
		copy_join_prune_lelem_ptr->grp_addr = ip_address_copy (join_prune_lelem_ptr->grp_addr);
		copy_join_prune_lelem_ptr->num_join_src = join_prune_lelem_ptr->num_join_src;
		copy_join_prune_lelem_ptr->num_prune_src = join_prune_lelem_ptr->num_prune_src;
		op_prg_list_elems_copy (join_prune_lelem_ptr->join_src_lptr, copy_join_prune_lelem_ptr->join_src_lptr);
		op_prg_list_elems_copy (join_prune_lelem_ptr->prune_src_lptr, copy_join_prune_lelem_ptr->prune_src_lptr);

		/* Store this element copy in the copy of the Join/Prune message	*/
		op_prg_list_insert (copy_join_prune_msg_ptr->join_prune_lptr, copy_join_prune_lelem_ptr, i);
		}
	
	/* Return a pointer to the copy */
	FRET (copy_join_prune_msg_ptr);
	}


void
ip_pim_sm_join_prune_msg_destroy (IpT_Pim_Sm_Join_Prune_Msg* join_prune_msg_ptr)
	{
	int										list_size, i;
	IpT_Pim_Sm_Join_Prune_List_Elem*		join_prune_lelem_ptr;

	/** Deallocates the memory for IpT_Pim_Sm_Join_Prune_Msg data structure	**/
	FIN (ip_pim_sm_join_prune_msg_destroy (join_prune_msg_ptr));

	/** First, deallocate the elements of the Join/Prune list **/

	/* Determine the size of the Join/Prune list	*/
	list_size = op_prg_list_size (join_prune_msg_ptr->join_prune_lptr);

	/* Traverse through the list and deallocate each element	*/
	for (i=0; i<list_size; i++)
		{
		/* Remove the ith element from the list	*/
		join_prune_lelem_ptr = (IpT_Pim_Sm_Join_Prune_List_Elem *) op_prg_list_remove (join_prune_msg_ptr->join_prune_lptr, PRGC_LISTPOS_HEAD);

		/* Deallocate this element	*/
		ip_pim_sm_join_prune_list_elem_dealloc (join_prune_lelem_ptr);
		}

	/* Deallocate the Join/Prune list	*/
	op_prg_mem_free (join_prune_msg_ptr->join_prune_lptr);

	/* Destroy the IP address	*/
	ip_address_destroy (join_prune_msg_ptr->upstream_neighbor_addr);

	/* Deallocate the data structure	*/
	op_prg_mem_free (join_prune_msg_ptr);

	FOUT;
	}


void
ip_pim_sm_join_prune_msg_print (IpT_Pim_Sm_Join_Prune_Msg* join_prune_msg_ptr, PrgT_List* output_lptr)
	{
	char									temp_str [256];
	char*									alloc_str;
	char									ip_addr_str [IPC_ADDR_STR_LEN];
	int										i, j;
	IpT_Pim_Sm_Join_Prune_List_Elem*		join_prune_list_elem_ptr;
	IpT_Pim_Sm_Join_Prune_Src*				join_prune_src_elem_ptr;

	/** Places the contents of the Join/Prune message structure	**/
	/** in a printable format in the given list					**/
	FIN (ip_pim_sm_join_prune_msg_print (join_prune_msg_ptr, output_lptr));

	ip_address_print (ip_addr_str, join_prune_msg_ptr->upstream_neighbor_addr);
	sprintf (temp_str, "      Upstream_Neighbor ip_addr     %-16s(32)", ip_addr_str);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_lptr)

	sprintf (temp_str, "      Num_Groups        int         %-16d(8)", join_prune_msg_ptr->num_grps);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_lptr)

	sprintf (temp_str, "      Holdtime          double      %-16.6f(16)", join_prune_msg_ptr->hold_time);
	PKPRINT_STRING_INSERT (alloc_str, temp_str, output_lptr)

	for (i=0; i<join_prune_msg_ptr->num_grps; i++)
		{
		/* Obtain ith element from the list	*/
		join_prune_list_elem_ptr = (IpT_Pim_Sm_Join_Prune_List_Elem *) op_prg_list_access (join_prune_msg_ptr->join_prune_lptr, i);

		ip_address_print (ip_addr_str, join_prune_list_elem_ptr->grp_addr);
		sprintf (temp_str, "      Mcast_Grp_Addr    ip_addr      %-16s(32)", ip_addr_str);
		PKPRINT_STRING_INSERT (alloc_str, temp_str, output_lptr)

		sprintf (temp_str, "      Num_Join_Srcs     int          %-16d(16)", join_prune_list_elem_ptr->num_join_src);
		PKPRINT_STRING_INSERT (alloc_str, temp_str, output_lptr)

		sprintf (temp_str, "      Num_Prune_Srcs    int          %-16d(16)", join_prune_list_elem_ptr->num_prune_src);
		PKPRINT_STRING_INSERT (alloc_str, temp_str, output_lptr)

		/* Print the Joined Source addresses	*/
		for (j=0; j<join_prune_list_elem_ptr->num_join_src; j++)
			{
			/* Obtain jth element from the list	*/
			join_prune_src_elem_ptr = (IpT_Pim_Sm_Join_Prune_Src *) op_prg_list_access (join_prune_list_elem_ptr->join_src_lptr, j);

			ip_address_print (ip_addr_str, join_prune_src_elem_ptr->src_addr);
			sprintf (temp_str, "      Join_Src_Addr_%d  ip_addr      %-16s(32)", j, ip_addr_str);
			PKPRINT_STRING_INSERT (alloc_str, temp_str, output_lptr)

			sprintf (temp_str, "         WC-bit         int          %-16d(1)", join_prune_src_elem_ptr->wc_bit);
			PKPRINT_STRING_INSERT (alloc_str, temp_str, output_lptr)

			sprintf (temp_str, "         RPT-bit        int          %-16d(1)", join_prune_src_elem_ptr->rpt_bit);
			PKPRINT_STRING_INSERT (alloc_str, temp_str, output_lptr)
			}

		/* Print the Pruned Sources addresses	*/
		for (j=0; j<join_prune_list_elem_ptr->num_prune_src; j++)
			{
			/* Obtain jth element from the list	*/
			join_prune_src_elem_ptr = (IpT_Pim_Sm_Join_Prune_Src *) op_prg_list_access (join_prune_list_elem_ptr->prune_src_lptr, j);

			ip_address_print (ip_addr_str, join_prune_src_elem_ptr->src_addr);
			sprintf (temp_str, "      Prune_Src_Addr_%d ip_addr      %-16s(32)", j, ip_addr_str);
			PKPRINT_STRING_INSERT (alloc_str, temp_str, output_lptr)

			sprintf (temp_str, "         WC-bit         int          %-16d(1)", join_prune_src_elem_ptr->wc_bit);
			PKPRINT_STRING_INSERT (alloc_str, temp_str, output_lptr)

			sprintf (temp_str, "         RPT-bit        int          %-16d(1)", join_prune_src_elem_ptr->rpt_bit);
			PKPRINT_STRING_INSERT (alloc_str, temp_str, output_lptr)
			}
		}


	FOUT;
	}


IpT_Pim_Sm_Msg*
ip_pim_sm_msg_create (void)
	{
	static Boolean				msg_pmo_defined=OPC_FALSE;
	static Pmohandle			msg_pmh;
	IpT_Pim_Sm_Msg*	msg_ptr;

	/** Allocates memory from a pooled memory for IpT_Pim_Sm_Msg data	**/
	/** structure, initializes its fields and returns a pointer to it.	**/
	/** And also associates a print procedure for the 'message' field	**/
	/** of ip_pim_sm packet format										**/
	FIN (ip_pim_sm_msg_create (void));

	/* Define a pooled memory object for IpT_Pim_Sm_Msg	*/
	/* data structure, if it is not yet defined			*/
	if (msg_pmo_defined == OPC_FALSE)
		{
		/* Set the pooled memory defined variable to OPC_TRUE	*/
		/* to prevent redundant definitions						*/
		msg_pmo_defined = OPC_TRUE;

		/* Define the pooled memory for IpT_Pim_Sm_Msg data structure	*/
		msg_pmh = op_prg_pmo_define ("IpT_Pim_Sm_Msg data structures",
							sizeof (IpT_Pim_Sm_Msg), 64);

		/* Register a print procedure for the 'message' field of	*/
		/* ip_pim_sm packet format									*/
		op_pk_format_print_proc_set ("ip_pim_sm", "message", ip_pim_sm_msg_print);
		}

	/* Allocate memory from the pool */
	msg_ptr = (IpT_Pim_Sm_Msg *) op_prg_pmo_alloc (msg_pmh);

	/* Check if memory has been allocated */
	if (msg_ptr == OPC_NIL)
		{
		/* Memory is not allocated. Report an error message and terminate the simulation */
		ip_pim_sm_support_error ("Couldn't allocate memory for IpT_Pim_Sm_Msg data structure",
			"from the pooled memory", OPC_NIL);
		}

	/* Initialize the fields of the data structure	*/
	msg_ptr->msg_type = IpC_Pim_Sm_Invalid_Msg;
	msg_ptr->msg_ds_ptr = OPC_NIL;

	/* Return a pointer to the allocated memory */
	FRET (msg_ptr);
	}


IpT_Pim_Sm_Msg*
ip_pim_sm_msg_copy (IpT_Pim_Sm_Msg* msg_ptr)
	{
	IpT_Pim_Sm_Msg* copy_msg_ptr;

	/** Makes a copy of the given PIM-SM  message and returns a pointer to the copy	**/
	FIN (ip_pim_sm_reg_msg_copy (reg_msg_ptr));

	/* Create a PIM-SM message	*/
	copy_msg_ptr = ip_pim_sm_msg_create ();

	/* Copy the contents of the given PIM-SM message	*/
	copy_msg_ptr->msg_type = msg_ptr->msg_type;

	/* Copy the PIM-SM message data structure encapsulated in this data structure	*/
	switch (msg_ptr->msg_type)
		{
		case IpC_Pim_Sm_Hello_Msg:
			{
			/* A Hello message is encapsulated in this data structure	*/
			copy_msg_ptr->msg_ds_ptr = ip_pim_sm_hello_msg_copy ((IpT_Pim_Sm_Hello_Msg *)msg_ptr->msg_ds_ptr);

			break;
			}
		
		case IpC_Pim_Sm_Register_Msg:
			{
			/* A Register message is encapsulated in this data structure	*/
			copy_msg_ptr->msg_ds_ptr = ip_pim_sm_register_msg_copy ((IpT_Pim_Sm_Register_Msg *)msg_ptr->msg_ds_ptr);

			break;
			}
		case IpC_Pim_Sm_Register_Stop_Msg:
			{
			/* A Register-Stop message is encapsulated in this data structure    */
			copy_msg_ptr->msg_ds_ptr = ip_pim_sm_register_stop_msg_copy ((IpT_Pim_Sm_Register_Stop_Msg *)msg_ptr->msg_ds_ptr);

			break;
			}

		case IpC_Pim_Sm_Join_Prune_Msg:
			{
			/* A Join/Prune message is encapsulated in this data structure	*/
			copy_msg_ptr->msg_ds_ptr = ip_pim_sm_join_prune_msg_copy ((IpT_Pim_Sm_Join_Prune_Msg *)msg_ptr->msg_ds_ptr);

			break;
			}

		default:
			{
			/* Unknown message type. Report an error message	*/
			/* and terminate the simulation						*/
			ip_pim_sm_support_error ("Error in function ip_pim_sm_msg_copy.",
				"Unknown message is stored in IpT_Pim_Sm_Msg data structure.", OPC_NIL);
			
			break;
			}
		}

	/* Return a pointer to the copy */
	FRET (copy_msg_ptr);
	}


void
ip_pim_sm_msg_destroy (IpT_Pim_Sm_Msg* msg_ptr)
	{
	/** Deallocates the memory for IpT_Pim_Sm_Msg data structure	**/
	FIN (ip_pim_sm_msg_destroy (msg_ptr));

	/* Destroy the PIM-SM message data structure encapsulated in this data structure	*/
	switch (msg_ptr->msg_type)
		{
		case IpC_Pim_Sm_Hello_Msg:
			{
			/* A Hello message is encapsulated in this data structure	*/
			ip_pim_sm_hello_msg_destroy ((IpT_Pim_Sm_Hello_Msg *)msg_ptr->msg_ds_ptr);

			break;
			}
		
		case IpC_Pim_Sm_Register_Msg:
			{
			/* A Register message is encapsulated in this data structure	*/
			ip_pim_sm_register_msg_destroy ((IpT_Pim_Sm_Register_Msg *)msg_ptr->msg_ds_ptr);

			break;
			}
		case IpC_Pim_Sm_Register_Stop_Msg:
			{
			/* A Register-Stop message is encapsulated in this data structure    */
			ip_pim_sm_register_stop_msg_destroy ((IpT_Pim_Sm_Register_Stop_Msg*)msg_ptr->msg_ds_ptr);

			break;
			}

		case IpC_Pim_Sm_Join_Prune_Msg:
			{
			/* A Join/Prune message is encapsulated in this data structure	*/
			ip_pim_sm_join_prune_msg_destroy ((IpT_Pim_Sm_Join_Prune_Msg *)msg_ptr->msg_ds_ptr);

			break;
			}

		default:
			{
			/* Unknown message type. Report an error message	*/
			/* and terminate the simulation						*/
			ip_pim_sm_support_error ("Error in function ip_pim_sm_msg_copy.",
				"Unknown message is stored in IpT_Pim_Sm_Msg data structure.", OPC_NIL);
			
			break;
			}
		}


	/* Deallocate the memory	*/
	op_prg_mem_free (msg_ptr);

	FOUT;
	}


void
ip_pim_sm_msg_print (void* generic_msg_ptr, PrgT_List* output_lptr)
	{
	IpT_Pim_Sm_Msg* msg_ptr; 
	/** Places the contents of the PIM-SM message structure	**/
	/** in a printable format in the given list				**/
	FIN (ip_pim_sm_msg_print (msg_ptr, output_lptr));

	msg_ptr = (IpT_Pim_Sm_Msg*) generic_msg_ptr; 
	
	/* Place the contents of the PIM-SM message data structure	*/
	/* encapsulated in this data structure in a printable		*/
	/* format in the given list									*/
	switch (msg_ptr->msg_type)
		{
		case IpC_Pim_Sm_Hello_Msg:
			{
			/* A Hello message is encapsulated in this data structure	*/
			ip_pim_sm_hello_msg_print ((IpT_Pim_Sm_Hello_Msg *)msg_ptr->msg_ds_ptr, output_lptr);

			break;
			}
		
		case IpC_Pim_Sm_Register_Msg:
			{
			/* A Register message is encapsulated in this data structure	*/
			ip_pim_sm_register_msg_print ((IpT_Pim_Sm_Register_Msg *)msg_ptr->msg_ds_ptr, output_lptr);

			break;
			}
		case IpC_Pim_Sm_Register_Stop_Msg:
			{
			/* A Register-stop message is encapsulated in this data structure    */
			ip_pim_sm_register_stop_msg_print ((IpT_Pim_Sm_Register_Stop_Msg*)msg_ptr->msg_ds_ptr, output_lptr);

			break;
			}

		case IpC_Pim_Sm_Join_Prune_Msg:
			{
			/* A Join/Prune message is encapsulated in this data structure	*/
			ip_pim_sm_join_prune_msg_print ((IpT_Pim_Sm_Join_Prune_Msg *)msg_ptr->msg_ds_ptr, output_lptr);

			break;
			}

		default:
			{
			/* Unknown message type. Report an error message	*/
			/* and terminate the simulation						*/
			ip_pim_sm_support_error ("Error in function ip_pim_sm_msg_copy.",
				"Unknown message is stored in IpT_Pim_Sm_Msg data structure.", OPC_NIL);
			
			break;
			}
		}

	FOUT;
	}


IpT_Pim_Sm_Join_Prune_List_Elem*
ip_pim_sm_join_prune_list_elem_alloc (void)
	{
	static Boolean							join_prune_list_elem_pmo_defined=OPC_FALSE;
	static Pmohandle						join_prune_list_elem_pmh;
	IpT_Pim_Sm_Join_Prune_List_Elem*		join_prune_list_elem_ptr;

	/** Allocates memory from a pooled memory for IpT_Pim_Sm_Join_Prune_List_Elem 	**/
	/** data structure, initializes its fields and returns a pointer to it			**/
	FIN (ip_pim_sm_join_prune_list_elem_alloc (void));

	/* Define a pooled memory object for IpT_Pim_Sm_Join_Prune_List_Elem	*/
	/* data structure, if it is not yet defined								*/
	if (join_prune_list_elem_pmo_defined == OPC_FALSE)
		{
		/* Set the pooled memory defined variable to OPC_TRUE	*/
		/* to prevent redundant definitions						*/
		join_prune_list_elem_pmo_defined = OPC_TRUE;

		/* Define the pooled memory for IpT_Pim_Sm_Join_Prune_List_Elem data structure	*/
		join_prune_list_elem_pmh = op_prg_pmo_define ("IpT_Pim_Sm_Join_Prune_List_Elem data structures",
							sizeof (IpT_Pim_Sm_Join_Prune_List_Elem), 32);
		}

	/* Allocate memory from the pool */
	join_prune_list_elem_ptr = (IpT_Pim_Sm_Join_Prune_List_Elem *) op_prg_pmo_alloc (join_prune_list_elem_pmh);

	/* Check if memory has been allocated */
	if (join_prune_list_elem_ptr == OPC_NIL)
		{
		/* Memory is not allocated. Report an error message and terminate the simulation */
		ip_pim_sm_support_error ("Couldn't allocate memory for IpT_Pim_Sm_Join_Prune_List_Elem data structure",
			"from the pooled memory", OPC_NIL);
		}

	/* Initialize the fields of this data structure */
	join_prune_list_elem_ptr->grp_addr = IPC_ADDR_INVALID;
	join_prune_list_elem_ptr->num_join_src = 0;
	join_prune_list_elem_ptr->num_prune_src = 0;
	join_prune_list_elem_ptr->join_src_lptr = op_prg_list_create ();
	join_prune_list_elem_ptr->prune_src_lptr = op_prg_list_create ();


	/* Return a pointer to the allocated memory */
	FRET (join_prune_list_elem_ptr);
	}


void
ip_pim_sm_join_prune_list_elem_dealloc (IpT_Pim_Sm_Join_Prune_List_Elem* join_prune_list_elem_ptr)
	{
	/** Deallocates the memory for IpT_Pim_Sm_Join_Prune_List_Elem data structure and its fields	**/
	FIN (ip_pim_sm_join_prune_list_elem_dealloc (join_prune_list_elem_ptr));

	/* Deallocate the elements in the Join Source list */
	op_prg_list_free (join_prune_list_elem_ptr->join_src_lptr);

	/* Deallocate the Join Source list	*/
	op_prg_mem_free (join_prune_list_elem_ptr->join_src_lptr);

	/* Deallocate the elements in the Prune Source list */
	op_prg_list_free (join_prune_list_elem_ptr->prune_src_lptr);

	/* Deallocate the Prune Source list	*/
	op_prg_mem_free (join_prune_list_elem_ptr->prune_src_lptr);

	/* Destroy the IP address	*/
	ip_address_destroy (join_prune_list_elem_ptr->grp_addr);

	/* Deallocate the data structure	*/
	op_prg_mem_free (join_prune_list_elem_ptr);

	FOUT;
	}


IpT_Pim_Sm_Join_Prune_Src*
ip_pim_sm_join_prune_src_alloc (void)
	{
	static Boolean							join_prune_src_pmo_defined=OPC_FALSE;
	static Pmohandle						join_prune_src_pmh;
	IpT_Pim_Sm_Join_Prune_Src*				join_prune_src_ptr;

	/** Allocates memory from a pooled memory for IpT_Pim_Sm_Join_Prune_Src	**/
	/** data structure, initializes its fields and returns a pointer to it	**/
	FIN (ip_pim_sm_join_prune_src_alloc (void));

	/* Define a pooled memory object for IpT_Pim_Sm_Join_Prune_Src	*/
	/* data structure, if it is not yet defined						*/
	if (join_prune_src_pmo_defined == OPC_FALSE)
		{
		/* Set the pooled memory defined variable to OPC_TRUE	*/
		/* to prevent redundant definitions						*/
		join_prune_src_pmo_defined = OPC_TRUE;

		/* Define the pooled memory for IpT_Pim_Sm_Join_Prune_Src data structure	*/
		join_prune_src_pmh = op_prg_pmo_define ("IpT_Pim_Sm_Join_Prune_Src data structures",
							sizeof (IpT_Pim_Sm_Join_Prune_Src), 32);
		}

	/* Allocate memory from the pool */
	join_prune_src_ptr = (IpT_Pim_Sm_Join_Prune_Src *) op_prg_pmo_alloc (join_prune_src_pmh);

	/* Check if memory has been allocated */
	if (join_prune_src_ptr == OPC_NIL)
		{
		/* Memory is not allocated. Report an error message and terminate the simulation */
		ip_pim_sm_support_error ("Couldn't allocate memory for IpT_Pim_Sm_Join_Prune_Src data structure",
			"from the pooled memory", OPC_NIL);
		}

	/* Initialize the fields of this data structure	*/
	join_prune_src_ptr->src_addr = IPC_ADDR_INVALID;
	join_prune_src_ptr->wc_bit = OPC_FALSE;
	join_prune_src_ptr->rpt_bit = OPC_FALSE;

	/* Return a pointer to the allocated memory */
	FRET (join_prune_src_ptr);
	}


void
ip_pim_sm_join_prune_src_dealloc (IpT_Pim_Sm_Join_Prune_Src* join_prune_src_ptr)
	{
	/** Deallocates the memory for IpT_Pim_Sm_Join_Prune_Src data structure	**/
	FIN (ip_pim_sm_join_prune_src_dealloc (join_prune_src_ptr));

	/* Destroy the IP address	*/
	ip_address_destroy (join_prune_src_ptr->src_addr);

	/* Deallocate the data structure	*/
	op_prg_mem_free (join_prune_src_ptr);

	FOUT;
	}


IpT_Pim_Sm_Rp_Info*
ip_pim_sm_rp_info_alloc (void)
	{
	static Boolean			rp_info_pmo_defined=OPC_FALSE;
	static Pmohandle		rp_info_pmh;
	IpT_Pim_Sm_Rp_Info*		rp_info_ptr;

	/** Allocates memory from a pooled memory for IpT_Pim_Sm_Rp_Info data	**/
	/** structure, initializes its fields and returns a pointer to it 		**/
	FIN (ip_pim_sm_rp_info_alloc (void));

	/* Define a pooled memory object for IpT_Pim_Sm_Rp_Info		*/
	/* data structure, if it is not yet defined					*/
	if (rp_info_pmo_defined == OPC_FALSE)
		{
		/* Set the pooled memory defined variable to OPC_TRUE	*/
		/* to prevent redundant definitions						*/
		rp_info_pmo_defined = OPC_TRUE;

		/* Define the pooled memory for IpT_Pim_Sm_Rp_Info data structure	*/
		rp_info_pmh = op_prg_pmo_define ("IpT_Pim_Sm_Rp_Info data structures",
							sizeof (IpT_Pim_Sm_Rp_Info), 8);
		}

	/* Allocate memory from the pool */
	rp_info_ptr = (IpT_Pim_Sm_Rp_Info *) op_prg_pmo_alloc (rp_info_pmh);

	/* Check if memory has been allocated */
	if (rp_info_ptr == OPC_NIL)
		{
		/* Memory is not allocated. Report an error message and terminate the simulation */
		ip_pim_sm_support_error ("Couldn't allocate memory for IpT_Pim_Sm_Rp_Info data structure",
			"from the pooled memory", OPC_NIL);
		}

	/* Initialize the fields of the data structure	*/
	rp_info_ptr->grp_addr 			= IPC_ADDR_INVALID;
	rp_info_ptr->rp_addr 			= IPC_ADDR_INVALID;	
	rp_info_ptr->mask				= 32;
	rp_info_ptr->rp_source_proto	= IpC_RP_Info_Source_Invalid;
	rp_info_ptr->overwrite			= OPC_FALSE;

	/* Return a pointer to the allocated memory */
	FRET (rp_info_ptr);
	}


void
ip_pim_sm_rp_info_dealloc (IpT_Pim_Sm_Rp_Info* rp_info_ptr)
	{
	/** Deallocates the memory for IpT_Pim_Sm_Rp_Info data structure	**/
	FIN (ip_pim_sm_rp_info_dealloc (rp_info_ptr));

	/* Destroy the IP addresses	*/
	ip_address_destroy (rp_info_ptr->grp_addr);
	ip_address_destroy (rp_info_ptr->rp_addr);

	/* Deallocate the memory	*/
	op_prg_mem_free (rp_info_ptr);

	FOUT;
	}


IpT_Pim_Sm_Rp_Info*
ip_pim_sm_rp_info_get (List* rp_info_lptr, IpT_Address grp_addr)
	{
	IpT_Pim_Sm_Rp_Info*			rp_info_ptr;
	int							list_size, i;

	/** Locates and returns the RP information data structure	**/
	/** for the given group address from the given RP Info 		**/
	/** list. If RP	information is not found, returns OPC_NIL	**/ 
	FIN (ip_pim_sm_rp_info_get (rp_info_lptr, grp_addr));

	/* Determine the size of the RP information list	*/
	list_size = op_prg_list_size (rp_info_lptr);

	/* Traverse through the list to locate the RP information	*/
	/* element of interest										*/
	for (i=0; i<list_size; i++)
		{
		/* Obtain ith element from the list	*/
		rp_info_ptr = (IpT_Pim_Sm_Rp_Info *) op_prg_list_access (rp_info_lptr, i);

		/* Check if this is the RP information for the given group address	*/
		if (ip_address_equal (grp_addr, rp_info_ptr->grp_addr) == OPC_TRUE)
			{
			/* We found the RP information element of interest. Return it	*/
			FRET (rp_info_ptr);
			}
		}

	/* The RP information for the given group address doesn't	*/
	/* exist in the given list. Return OPC_NIL					*/
	FRET (OPC_NIL);
	}


IpT_Pim_Sm_Out_Intf_Table_Entry*
ip_pim_sm_out_intf_table_entry_alloc (void)
	{
	static Boolean						out_intf_table_entry_pmo_defined=OPC_FALSE;
	static Pmohandle					out_intf_table_entry_pmh;
	IpT_Pim_Sm_Out_Intf_Table_Entry*	out_intf_table_entry_ptr;

	/** Allocates memory from a pooled memory for	**/
	/** IpT_Pim_Sm_Out_Intf_Table_Entry data		**/
	/** structure and returns a pointer to it		**/
	FIN (ip_pim_sm_out_intf_table_entry_alloc (void));

	/* Define a pooled memory object for IpT_Pim_Sm_Out_Intf_Table_Entry	*/
	/* data structure, if it is not yet defined								*/
	if (out_intf_table_entry_pmo_defined == OPC_FALSE)
		{
		/* Set the pooled memory defined variable to OPC_TRUE	*/
		/* to prevent redundant definitions						*/
		out_intf_table_entry_pmo_defined = OPC_TRUE;

		/* Define the pooled memory for IpT_Pim_Sm_Out_Intf_Table_Entry	*/
		/* data structure												*/
		out_intf_table_entry_pmh = op_prg_pmo_define ("IpT_Pim_Sm_Out_Intf_Table_Entry data structures",
								   sizeof (IpT_Pim_Sm_Out_Intf_Table_Entry), 64);
		}

	/* Allocate memory from the pool */
	out_intf_table_entry_ptr = (IpT_Pim_Sm_Out_Intf_Table_Entry *) op_prg_pmo_alloc (out_intf_table_entry_pmh);

	/* Check if memory has been allocated */
	if (out_intf_table_entry_ptr == OPC_NIL)
		{
		/* Memory is not allocated. Report an error message and terminate the simulation */
		ip_pim_sm_support_error ("Couldn't allocate memory for IpT_Pim_Sm_Out_Intf_Table_Entry",
			"data structure from the pooled memory", OPC_NIL);
		}

	/* Initialize the fields of the data structure	*/
	out_intf_table_entry_ptr->out_intf = OPC_INT_UNDEF;
	out_intf_table_entry_ptr->local_entry = OPC_FALSE;
	out_intf_table_entry_ptr->downstream_entry = OPC_FALSE;
	out_intf_table_entry_ptr->out_intf_addr = IPC_ADDR_INVALID;
	out_intf_table_entry_ptr->hold_time = 210.0;
	out_intf_table_entry_ptr->last_update_time = op_sim_time ();

	/* Return a pointer to the allocated memory */
	FRET (out_intf_table_entry_ptr);
	}


void
ip_pim_sm_out_intf_table_entry_dealloc (IpT_Pim_Sm_Out_Intf_Table_Entry* out_intf_table_entry_ptr)
	{
	/** Deallocates the memory for IpT_Pim_Sm_Out_Intf_Table_Entry	**/
	/** data structure												**/
	FIN (ip_pim_sm_out_intf_table_entry_dealloc (out_intf_table_entry_ptr));

	/* Make sure to cancel the timeout event.  A check should be	*/
	/* done before canceling the event to make sure that this		*/
	/* function was not called as a result of this entry timing out.*/
	op_ev_cancel_if_pending (out_intf_table_entry_ptr->timeout_evhandle);

	/* Deallocate the data structure	*/
	op_prg_mem_free (out_intf_table_entry_ptr);

	FOUT;
	}


IpT_Pim_Sm_Pkt_Count_Entry*
ip_pim_sm_pkt_count_entry_alloc (void)
	{
	static Boolean					pkt_count_entry_pmo_defined=OPC_FALSE;
	static Pmohandle				pkt_count_entry_pmh;
	IpT_Pim_Sm_Pkt_Count_Entry*		pkt_count_entry_ptr;

	/** Allocates memory from a pooled memory for IpT_Pim_Sm_Pkt_Count_Entry	**/
	/** data structure and returns a pointer to it								**/
	FIN (ip_pim_sm_pkt_count_entry_alloc (void));

	/* Define a pooled memory object for IpT_Pim_Sm_Pkt_Count_Entry		*/
	/* data structure, if it is not yet defined							*/
	if (pkt_count_entry_pmo_defined == OPC_FALSE)
		{
		/* Set the pooled memory defined variable to OPC_TRUE	*/
		/* to prevent redundant definitions						*/
		pkt_count_entry_pmo_defined = OPC_TRUE;

		/* Define the pooled memory for IpT_Pim_Sm_Pkt_Count_Entry data structure	*/
		pkt_count_entry_pmh = op_prg_pmo_define ("IpT_Pim_Sm_Pkt_Count_Entry data structures",
							sizeof (IpT_Pim_Sm_Pkt_Count_Entry), 64);
		}

	/* Allocate memory from the pool */
	pkt_count_entry_ptr = (IpT_Pim_Sm_Pkt_Count_Entry *) op_prg_pmo_alloc (pkt_count_entry_pmh);

	/* Check if memory has been allocated */
	if (pkt_count_entry_ptr == OPC_NIL)
		{
		/* Memory is not allocated. Report an error message and terminate the simulation */
		ip_pim_sm_support_error ("Couldn't allocate memory for IpT_Pim_Sm_Pkt_Count_Entry data structure",
			"from the pooled memory", OPC_NIL);
		}

	/* Initialize the fields of the data structure	*/
	pkt_count_entry_ptr->src_addr = IPC_ADDR_INVALID;
	pkt_count_entry_ptr->byte_count = 0;
	pkt_count_entry_ptr->spt_entry_exists = OPC_FALSE;

	/* Return a pointer to the allocated memory */
	FRET (pkt_count_entry_ptr);
	}


void
ip_pim_sm_pkt_count_entry_dealloc (IpT_Pim_Sm_Pkt_Count_Entry* pkt_count_entry_ptr)
	{
	/** Deallocates the memory for IpT_Pim_Sm_Pkt_Count_Entry data structure	**/
	FIN (ip_pim_sm_pkt_count_entry_dealloc (pkt_count_entry_ptr));

	/* Destroy the IP address	*/
	ip_address_destroy (pkt_count_entry_ptr->src_addr);

	/* Deallocate the data structure	*/
	op_prg_mem_free (pkt_count_entry_ptr);

	FOUT;
}


void
ip_pim_sm_rp_addr_validate (List* rp_info_table_lptr, Log_Handle loghndl)
	{
	IpT_Pim_Sm_Rp_Info*			rp_info_ptr;
	Boolean						invalid_rp_addr = OPC_FALSE;
	int							list_size, i;
	int							invalid_addr_num = 1;
	char						ip_addr_str [IPC_ADDR_STR_LEN];
	char						rp_invalid_addresses [2048];
	static int					times_called = 0;

	/** Checks for the validity of the RP address(s). Reports a log	**/
	/** message if there are any invalid RP address(s).				**/
	/** Limit the number of log messages to 5.						**/
	FIN (ip_pim_sm_rp_addr_validate (rp_info_table_lptr, loghndl));

	/* Check if this function has been called before	*/
	if (times_called < 5)
		{
		/** This is the first time this function has	**/
		/** been called. Validate the RP addresses		**/

		/* Initialize the invalid addresses string	*/
		rp_invalid_addresses [0] = '\0';

		/* Get the size of the RP Information table	*/
		list_size = op_prg_list_size (rp_info_table_lptr);

		/* Traverse through the RP information table and check each RP address	*/
		for (i=0; i<list_size; i++)
			{
			/* Get the ith entry from the table	*/
			rp_info_ptr = (IpT_Pim_Sm_Rp_Info *) op_prg_list_access (rp_info_table_lptr, i);

			/* Check if the RP address is valid	*/
			if (ip_rtab_addr_exists (rp_info_ptr->rp_addr) == OPC_FALSE)
				{
				/* Set the invalid address flag	*/
				invalid_rp_addr = OPC_TRUE;

				/* Convert the RP address into a printable format	*/
				ip_address_print (ip_addr_str, rp_info_ptr->rp_addr);
				
				/* Store this address in the string	*/
				sprintf (rp_invalid_addresses, "%s\t%d.\t%s\n", rp_invalid_addresses, 
					invalid_addr_num++, ip_addr_str);
				}
			}

		/* If there are invalid RP addresses, report a log message	*/
		/* and terminate the simulation								*/
		if (invalid_rp_addr == OPC_TRUE)
			{			
			/* Increment the number of times this message has been printed	*/
			times_called++;

			op_prg_log_entry_write (
				loghndl,
				"WARNING:\n"
				" The following Rendezvous Point (RP) IP\n"
				" address(s) are not present in the network.\n"
				"%s"
				"\n"
				"ACTION:\n"
				" None.\n"
				"\n"
				"POSSIBLE CAUSE(S):\n"
				" RP definition using static configuration,\n"
				" Auto-RP or Bootstrap contains IP addresses\n"
				" that have not been defined in the network.\n"
				"\n"
				"SUGGESTION(S):\n"
				" Make sure that the above IP address(s) are valid.\n"
				" A valid IP address is one which is assigned to\n"
				" any valid IP interface in the network.\n"
				"\n",
				rp_invalid_addresses);

			}
		}

		FOUT;
	}


void
ip_pim_sm_support_error (const char* msg1, const char* msg2, const char* msg3)
	{
	/** Reports the given error messages and terminates the simulation	**/
	FIN (ip_pim_sm_support_error (msg1, msg2, msg3));

	/* Report the error messages and terminate the simulation	*/
	op_sim_end ("Error in PIM-SM support code: ", msg1, msg2, msg3);

	FOUT;
	}


OmsT_Convergence_Handle
ip_pim_sm_get_routing_convg_stat_handle (OmsT_Convergence_Handle* convg_handle_array,
										 IpT_Address mcast_group_address,
										 Objid node_objid)
	
	{
	char				group_addr_str [IPC_ADDR_STR_LEN];
	char				description_str [56];
	int					stat_index = OPC_STAT_INDEX_NONE;
	int*				stat_index_ptr = OPC_NIL;
	void*				dummy_ptr = OPC_NIL;
	
	
	FIN (ip_pim_sm_get_routing_convg_stat_index (convg_handle_array, mcast_group_address, node_objid));
	
	/* Convert the IP group address into a string.  This will become the	*/
	/* key for the hash table.												*/
	ip_address_print (group_addr_str, mcast_group_address);
	
	/* First make sure that the hash table that hold all the PIM conversion	*/
	/* information has been created and initialized.						*/
	if (Ip_Pim_Routing_Convg_Stat_Index_Hash_Table == PRGC_NIL)
		{
		Ip_Pim_Routing_Convg_Stat_Index_Hash_Table = prg_string_hash_table_create (20, IPC_ADDR_STR_LEN);
		}
	else
		{	
		/* Search the hash table for the group address.						*/
		stat_index_ptr = (int *) prg_string_hash_table_item_get (Ip_Pim_Routing_Convg_Stat_Index_Hash_Table, group_addr_str);
		}
	
	/* Check if a index was obtained.  If it wasn't, then the index_ptr will*/
	/* be NIL.																*/
	if (stat_index_ptr == OPC_NIL)
		{
		/* No index was found.  Must create a new convergence handle using	*/
		/* the next available stat index.									*/
		stat_index = Ip_Pim_Next_Routing_Convg_Stat_Index;
		
		/* Increment the next available index for use next time.			*/
		Ip_Pim_Next_Routing_Convg_Stat_Index++;
		
		/* Create a new integer data structure that will be placed in the	*/
		/* hash table.														*/
		stat_index_ptr = (int *) op_prg_mem_alloc (sizeof (int));
		
		/* Set the stat_index_ptr to be the same value as stat_index.		*/
		*stat_index_ptr = stat_index;
		
		/* Also need to insert the stat_index into the hash table so that	*/
		/* it can be found later.											*/
		prg_string_hash_table_item_insert (Ip_Pim_Routing_Convg_Stat_Index_Hash_Table,
										   group_addr_str,
										   (void *) stat_index_ptr, 
										   &dummy_ptr); 
		}
	else
		{
		/* Dereference the pointer returned by the hash table search and	*/
		/* destroy the pointer that was returned.							*/
		stat_index = *stat_index_ptr;
		}
	
	/* If the handle in the array for this index has not been created yet,	*/
	/* create it now.														*/
	if (convg_handle_array [stat_index] == OPC_NIL)
		{
		/* Create a string that will be used to annotate the new stat.		*/
		sprintf (description_str, "Group %s", group_addr_str);
	
		/* Create the new convergence stat handle for the new stat index.	*/
		convg_handle_array [stat_index] = oms_routing_convergence_register (OmsC_Protocol_PIMSM,
																			node_objid,
																			description_str,
																			convergence_stat_names,
																			parent_convergence_stat_names,
																			stat_index);
		}
	
	FRET (convg_handle_array [stat_index]);
	}
