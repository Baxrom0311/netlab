/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/ip/ip_acl_support.ex.c (158025 bytes, 4614 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/****************************************/
/*      Copyright (c) 1986-2008		*/
/*      by OPNET Technologies, Inc.    	*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

#include	<opnet.h>
#include	<udp_dgram_sup.h>
#include	<tcp_seg_sup.h>
#include	<ip_addr_v4.h>
#include 	<string.h>
#include	<ctype.h>
#include 	<oms_tan.h>
#include	<stdlib.h>
#include	<ip_notif_log_support.h>
#include	<ip_acl_support.h>
#include	<ip_rte_map_support.h>
#include	<oms_string_support.h>
#include	<ip_rte_support.h>
#include	<ip_firewall.h>
#include 	<oms_string_support.h>
#include	<prg_ip_address.h>	
#include 	<ip_support.h>
#include 	<bgp.h>	


/********* Global Variables *****************/
const char*		as_path_match_array [] = {"NONE","Contains", "Starts With", "Ends With" };
const char* acl_type_strs [IpC_Acl_Num_Types] = { "EXTENDED", "EXTENDED (IPv6)", "EXTENDED (Filter)",
								"PREFIX", "PREFIX (IPv6)", "AS PATH", "COMMUNITY LIST", "Standard", "Firewall Filter" };

/********* Internal Declarations ************/ 
static 	IpT_Acl_Ext_Entry*	ip_acl_ext_entry_create ();
static 	IpT_Acl_Std_Entry*	ip_acl_std_entry_create ();
static 	void				ip_acl_ext_entry_destroy (IpT_Acl_Ext_Entry* acl_entry_ptr);
static void					ip_acl_std_entry_destroy (IpT_Acl_Std_Entry* acl_entry_ptr);
/* static 	void				ip_acl_ext_list_destroy (IpT_Acl_List* acl_list_ptr);*/
static 	void				ip_acl_ext_list_print (IpT_Acl_List* acl_list_ptr);
static 	void				ip_acl_std_list_print (IpT_Acl_List* acl_list_ptr);
static	IpT_Acl_List*		ip_acl_ext_list_construct (Objid list_config_objid, char* list_id, IpT_Acl_Type acl_type, IpT_Rte_Module_Data* iprmd_ptr);
static	IpT_Acl_List*		ip_acl_std_list_construct (Objid list_config_objid, char* list_id, IpT_Rte_Module_Data* iprmd_ptr);
static void					ip_acl_list_destroy (IpT_Acl_List* acl_list_ptr);
static IpT_Acl_List*		ip_acl_pre_list_construct (Objid list_config_objid, char* list_id, IpT_Acl_Type acl_type);
static Compcode				ip_acl_pre_network_and_length_read (IpT_Acl_Pre_Entry* acl_entry_ptr, char* network_str);
static const char*			ip_acl_regexp_standard_to_cisco_convert (const char * regexp);
static IpT_Acl_List*		ip_acl_as_list_construct (Objid list_config_objid, char* list_id);
static IpT_Acl_List*		ip_acl_comm_list_construct (Objid list_config_objid, char* list_id, IpT_Acl_Comm_Type comm_list_type);
#define ip_acl_leading_and_trailing_spaces_remove	oms_string_leading_and_trailing_spaces_remove

static IpT_Acl_AS_Path_Term	*ip_acl_as_entry_create ();
static Boolean					ip_acl_ext_apply_wildcard (InetT_Address addr, IpT_Acl_Ext_Addr_Pair* addr_pair_ptr, int call_count);
static void						ip_acl_ext_entry_addr_info_parse (IpT_Acl_Ext_Entry* acl_entry_ptr,
									Objid acl_entry_objid, IpT_Acl_Type acl_type, IpT_Rte_Module_Data* iprmd_ptr);
static IpT_Acl_Ext_Addr_Pair*	ip_acl_ext_ipv4_addr_info_parse (Objid addr_info_objid, IpT_Rte_Module_Data* iprmd_ptr);
static void						ip_acl_std_ipv4_addr_info_parse (IpT_Acl_Std_Entry* acl_entry_ptr, Objid addr_info_objid, IpT_Rte_Module_Data* iprmd_ptr);
static IpT_Acl_Ext_Addr_Pair*	ip_acl_ext_ipv6_addr_info_parse (const char* prefix_str);
static IpT_Acl_Ext_Addr_Pair*	ip_acl_ext_addr_pair_mem_alloc (void);
static void						ip_acl_ext_addr_pair_destroy (IpT_Acl_Ext_Addr_Pair* addr_pair_ptr);

static IpT_Acl_Ext_Addr_Pair*	ip_acl_ext_filter_addr_info_parse (Objid addr_info_objid, IpT_Rte_Module_Data* iprmd_ptr);
static void						ip_acl_ext_entry_protocol_info_parse (IpT_Acl_Ext_Entry* acl_entry_ptr, Objid acl_entry_objid, 
									IpT_Acl_Type acl_type, IpT_Rte_Module_Data* iprmd_ptr);

static void						ip_acl_ext_entry_port_info_parse (IpT_Acl_Ext_Entry* acl_entry_ptr, Objid acl_entry_objid, 
									IpT_Acl_Type acl_type, IpT_Rte_Module_Data* iprmd_ptr);
static IpT_Acl_Ext_Port			ip_acl_ext_filter_port_info_read (Objid acl_entry_objid, const char* attr_name, IpT_Rte_Module_Data* iprmd_ptr);
static Boolean					ip_acl_ext_apply_protocol (IpT_Acl_Ext_Protocol* protocol_ptr, int protocol, int call_count);
static Boolean					ip_acl_ext_apply_port (IpT_Acl_Ext_Port* port_ptr, int port, int protocol, int call_count);

static void						ip_acl_ext_src_dest_port_range_info_parse (IpT_Acl_Ext_Entry* acl_entry_ptr, Objid acl_entry_objid);
static IpT_Acl_Ext_Port			ip_acl_ext_port_list_to_array_convert (List* port_info_lptr);
static void						ip_acl_ext_port_destroy  (IpT_Acl_Ext_Port* port_ptr);
static void 					ip_acl_ext_addr_info_intf_name_resolve (IpT_Acl_Ext_Addr_Pair* addr_pair_ptr);

#define		IPC_ACL_OBJECT_GROUP_HIERARCHY_LIMIT	10
/*static Boolean				ip_acl_port_match (IpT_Acl_Port* acl_port_ptr, Packet* pk_ptr, int protocol);*/

/**************************************************************************************************************/
/******************************************** Internal Functions **********************************************/
/**************************************************************************************************************/

static void				
ip_acl_list_destroy (IpT_Acl_List* acl_list_ptr)
	{
	int	i;
	
	FIN (ip_acl_list_destroy (IpT_Acl_List* acl_list_ptr));
	
	for (i = 0; i < acl_list_ptr->acl_list_size; i++)
		{
		switch (acl_list_ptr->acl_type)
			{
			case IpC_Acl_Type_Ext:
			case IpC_Acl_Type_IPv6_Ext:
			case IpC_Acl_Type_Pix_Ext:
				ip_acl_ext_entry_destroy ((IpT_Acl_Ext_Entry *) acl_list_ptr->acl_entry.acl_list_array [i]);
				break;
			case IpC_Acl_Type_Pre:
			case IpC_Acl_Type_IPv6_Pre:
				op_prg_mem_free (acl_list_ptr->acl_entry.acl_list_array [i]);
				break;
			case IpC_Acl_Type_Std:
				ip_acl_std_entry_destroy ((IpT_Acl_Std_Entry *) acl_list_ptr->acl_entry.acl_list_array [i]);
				break;
			default:
				break;
		  	}
		}

	if (acl_list_ptr->acl_list_size > 0)
		{
		op_prg_mem_free (acl_list_ptr->acl_entry.acl_list_array);
		op_prg_mem_free (acl_list_ptr->acl_list_id);
		}
	
	FOUT;
	}


/** Internal Functions for Extended Access Control Lists **/

static IpT_Acl_Ext_Entry*
ip_acl_ext_entry_create ()
	{
	IpT_Acl_Ext_Entry*		acl_entry_ptr;
	
	/* Create and initialize this data structure */
	FIN (ip_acl_entry_create ());
	
	/* Allocate memory */
	acl_entry_ptr = (IpT_Acl_Ext_Entry*) op_prg_mem_alloc (sizeof (IpT_Acl_Ext_Entry));
	
	/* Initialize values */
	acl_entry_ptr->action 			= OPC_FALSE;
	acl_entry_ptr->protocol.type 	= IpC_Acl_Ext_Protocol_Invalid;
	acl_entry_ptr->source_pair_ptr 	= OPC_NIL;
	acl_entry_ptr->dest_pair_ptr	= OPC_NIL;
	acl_entry_ptr->ip_tos			= OmsC_Qm_IP_Tos_Unspecified;
	acl_entry_ptr->ip_prec			= OmsC_Qm_Prec_Unspecified;
	acl_entry_ptr->dscp				= OmsC_Qm_Dscp_Unspecified;
	acl_entry_ptr->source_port.type	= IpC_Acl_Ext_Port_Invalid;
	acl_entry_ptr->dest_port.type	= IpC_Acl_Ext_Port_Invalid;
	
	FRET (acl_entry_ptr);
	}

static IpT_Acl_Std_Entry*
ip_acl_std_entry_create ()
	{
	IpT_Acl_Std_Entry*		acl_entry_ptr;
	
	/* Create and initialize this data structure */
	FIN (ip_acl_std_entry_create ());
	
	/* Allocate memory */
	acl_entry_ptr = (IpT_Acl_Std_Entry*) op_prg_mem_alloc (sizeof (IpT_Acl_Std_Entry));
	
	/* Initialize values */
	acl_entry_ptr->action 			= OPC_FALSE;
	acl_entry_ptr->addr_pair.network_address 	= inet_address_copy (InetI_Default_v4_Addr);
	acl_entry_ptr->addr_pair.value.wildcard_complement 	= IpI_Default_Addr;
	
	FRET (acl_entry_ptr);
	}

static void				
ip_acl_ext_entry_destroy (IpT_Acl_Ext_Entry* acl_entry_ptr)
	{
	/* Deallocate and destroy this data structure */
	FIN (ip_acl_ext_entry_destroy (acl_entry_ptr));
	
	if (acl_entry_ptr == OPC_NIL)
		{
		FOUT;
		}
	
	/* Destroy the allocated memory */
	ip_acl_ext_addr_pair_destroy (acl_entry_ptr->source_pair_ptr);
	ip_acl_ext_addr_pair_destroy (acl_entry_ptr->dest_pair_ptr);
	
	/* Destroy the port values array */
	ip_acl_ext_port_destroy (&(acl_entry_ptr->source_port));	
	ip_acl_ext_port_destroy (&(acl_entry_ptr->dest_port));	
	
	/* Deallocate the entry itself */
	op_prg_mem_free (acl_entry_ptr);
	
	FOUT;
	}

static void				
ip_acl_std_entry_destroy (IpT_Acl_Std_Entry* acl_entry_ptr)
	{
	/* Deallocate and destroy this data structure */
	FIN (ip_acl_std_entry_destroy (acl_entry_ptr));
	
	if (acl_entry_ptr == OPC_NIL)
		{
		FOUT;
		}
	
	/* Deallocate the memory allocated to the address	*/
	inet_address_destroy (acl_entry_ptr->addr_pair.network_address);
	
	/* Deallocate the entry itself */
	op_prg_mem_free (acl_entry_ptr);
	
	FOUT;
	}

static void
ip_acl_ext_port_destroy  (IpT_Acl_Ext_Port* port_ptr)
	{
	/** Destroy the (src or dest) port structure present in	**/
	/** the ACL entry. If the port structure corresponds to	**/
	/** a range, then we free the memory. If it corresponds	**/
	/** to an object group, we leave the object group alone	**/
	/** because the object group may be referenced by other	**/
	/** ACLs.												**/
	FIN (ip_acl_ext_port_destroy (port_ptr));
	
	if (port_ptr != OPC_NIL)
		{
		if (port_ptr->type == IpC_Acl_Ext_Port_Range)
			op_prg_mem_free (port_ptr->value.port_values_array);
	
		op_prg_mem_free (port_ptr);
		}
	
	FOUT;
	}
	

#if 0
	
static void				
ip_acl_ext_list_destroy (IpT_Acl_List* acl_list_ptr)
	{
	int	i;
	
	FIN (ip_acl_ext_list_destroy (IpT_Acl_Ext_List* acl_list_ptr));
	
	for (i = 0; i < acl_list_ptr->acl_list_size; i++)
		{
		ip_acl_ext_entry_destroy ((IpT_Acl_Ext_Entry*) acl_list_ptr->acl_entry.acl_list_array [i]);
		}
	
	op_prg_mem_free (acl_list_ptr->acl_entry.acl_list_array);
	op_prg_mem_free (acl_list_ptr->acl_list_id);
	
	FOUT;
	}

#endif

static void
ip_acl_ext_list_print (IpT_Acl_List* acl_list_ptr)
	{
	int						ith_entry;
	IpT_Acl_Ext_Entry*		curr_entry;
	char					action [10];
	char					source_pair_str [96];
	char					dest_pair_str [96];
	char					protocol_str [96];	
	
	/* Print the Access Control List */
	FIN (ip_acl_list_print (IpT_Acl_List* acl_list_ptr));
	
	/* Print the ACL name first */
	printf ("access-list \"%s\"\n", acl_list_ptr->acl_list_id);

	for (ith_entry = 0; ith_entry < acl_list_ptr->acl_list_size; ith_entry++)
		{
		curr_entry = (IpT_Acl_Ext_Entry *) acl_list_ptr->acl_entry.acl_list_array [ith_entry];
		
		/* Read the values */
		if (curr_entry->action == OPC_TRUE)
			strcpy (action, "permit");
		else
			strcpy (action, "deny");
		
		/* Get strings out of source and destination pairs */
		ip_acl_ext_addr_pair_print (source_pair_str, curr_entry->source_pair_ptr);
		ip_acl_ext_addr_pair_print (dest_pair_str, curr_entry->dest_pair_ptr);
		
		/* Read the protocol information.	*/
		if (curr_entry->protocol.type == IpC_Acl_Ext_Protocol_Value)
			sprintf (protocol_str, "%d", curr_entry->protocol.value.protocol);
		else
			sprintf (protocol_str, "Obj Group: %s", (curr_entry->protocol.value.object_group_ptr->name));
		
		/* Print all entries that are guaranteed to have a single value.	*/
		printf ("\n%s Protocol: %s Src: %s, Dest: %s, ToS: %d DSCP: %d Prec: %d\n",
			action, protocol_str, source_pair_str, dest_pair_str, 
			curr_entry->ip_tos, curr_entry->ip_prec, curr_entry->dscp);
		
		/* The port information for source and destination can be a port range	*/
		/* or an object group.													*/		
		ip_acl_ext_port_info_print ("Source Port", &(curr_entry->source_port));
		ip_acl_ext_port_info_print ("Dest Port", &(curr_entry->dest_port));
		}
	FOUT;
	}

void
ip_acl_ext_port_info_print (const char* port_field_str, IpT_Acl_Ext_Port* port_ptr)
	{
	int						ith_port;
	char					opcode_str [8];	
	
	/** Print the src or dest port information. It could be either a port range	**/
	/** or an object group.														**/
	FIN (ip_acl_ext_port_info_print (port_field_str, port_ptr));
	
	if (port_ptr->type == IpC_Acl_Ext_Port_Object_Group)
		printf ("\t%s: Obj Group: %s\n", port_field_str, port_ptr->value.object_group_ptr->name);
	else
		{		
		/* Get port information */
		for (ith_port = 0; ith_port < port_ptr->port_array_size; ith_port ++)
			{						
			printf ("\t%s: \n", port_field_str);
			/* Assign string to port opcode */
			switch (port_ptr->value.port_values_array [ith_port].opcode)
				{
				case IpC_Acl_Ext_Opcode_None:
					{
					strcpy (opcode_str, "no_code");
					break;
					}
				case IpC_Acl_Ext_Opcode_Eq:
					{
					strcpy (opcode_str, "eq");
					break;
					}
				case IpC_Acl_Ext_Opcode_Neq:
					{
					strcpy (opcode_str, "neq");
					break;
					}
				case IpC_Acl_Ext_Opcode_Gt:
					{
					strcpy (opcode_str, "gt");
					break;
					}
				case IpC_Acl_Ext_Opcode_Lt:
					{
					strcpy (opcode_str, "lt");
					break;
					}
				default:
					{  
					strcpy (opcode_str, "N/A");
					break;
					}
				}
				
			printf ("\t%s %d \n", opcode_str, port_ptr->value.port_values_array [ith_port].port_value);
			}
		}
	
	FOUT;
	}

void
ip_acl_ext_addr_pair_print (char* addr_pair_str, const IpT_Acl_Ext_Addr_Pair* addr_pair_ptr)
	{
	char			wildcard_str [IPC_ADDR_STR_LEN];
	char			prefix_len_str [8];

	/** Create a string representation of the given Extended ACL	**/
	/** prefix information.											**/

	FIN (ip_acl_ext_addr_pair_print (addr_pair_str, addr_pair_ptr));

	/** The address pair can be in two different formats depending	**/
	/** on whether it represents an IPv4 prefix or an IPv6 prefix.	**/

	/* Convert the network address into string format.				*/
	inet_address_print (addr_pair_str, addr_pair_ptr->network_address);

	/* Check the address family.									*/
	switch (inet_address_family_get (&(addr_pair_ptr->network_address)))
		{
		case InetC_Addr_Family_v4:
			/* Print the string in the <addr> <wildcard> format.	*/

			/* Get a string representation of the wildcard.			*/
			ip_address_print (wildcard_str, ip_address_complement (addr_pair_ptr->value.wildcard_complement));

			/* Append a space and the wildcard_str to the address	*/
			/* string.												*/
			strcat (addr_pair_str, " ");
			strcat (addr_pair_str, wildcard_str);

			break;

		case InetC_Addr_Family_v6:
			/* Print the string in the <addr>/prefix len format.	*/

			/* Get a string representation of the prefix length.	*/
			sprintf (prefix_len_str, "/%d", inet_smask_length_count (addr_pair_ptr->value.prefix_length));

			/* Append this information to the address string.		*/
			strcat (addr_pair_str, prefix_len_str);

			break;

		default:
			/* If the address is invalid, then this refers to an object group or an interface.	*/
			if (addr_pair_ptr->value.addr_info_ptr->type == IpC_Acl_Ext_Addr_Info_Object_Group)
				sprintf (addr_pair_str, "Obj Group: %s", addr_pair_ptr->value.addr_info_ptr->info.object_group_ptr->name);
			else
				sprintf (addr_pair_str, "Interface: %s", addr_pair_ptr->value.addr_info_ptr->info.intf_name);
		
			break;
		}

	FOUT;
	}

static void
ip_acl_std_list_print (IpT_Acl_List* acl_list_ptr)
	{
	int						ith_entry;
	IpT_Acl_Std_Entry*		curr_entry;
	char					action [10];
	char					addr_pair_str [96];
	
	/* Print the Access Control List */
	FIN (ip_acl_std_list_print (IpT_Acl_List* acl_list_ptr));
	
	/* Print the ACL name first */
	printf ("access-list \"%s\"\n", acl_list_ptr->acl_list_id);

	for (ith_entry = 0; ith_entry < acl_list_ptr->acl_list_size; ith_entry++)
		{
		curr_entry = (IpT_Acl_Std_Entry *) acl_list_ptr->acl_entry.acl_list_array [ith_entry];
		
		/* Read the values */
		if (curr_entry->action == OPC_TRUE)
			strcpy (action, "permit");
		else
			strcpy (action, "deny");
		
		/* Conver the address pair into a string.	*/
		ip_acl_ext_addr_pair_print (addr_pair_str, &(curr_entry->addr_pair));
		
		/* Print all entries that are guaranteed to have a single value.	*/
		printf ("\n%s %sn", action, addr_pair_str);
		}

	FOUT;
	}

static IpT_Acl_List*
ip_acl_ext_list_construct (Objid list_config_objid, char* list_id, IpT_Acl_Type acl_type, IpT_Rte_Module_Data* iprmd_ptr)
	{
	IpT_Acl_List*			acl_list_ptr;
	IpT_Acl_Ext_Entry*		acl_entry_ptr;
	
	Objid					acl_entry_objid;
	int 					total_acl_entries, ith_acl_entry;
	int						valid_entries = 0;
	int						tos;
	int						precedence;
	int						dscp;
	
	/* Read the attributes under "List Configuration" to	*/
	/* create structure to hold each Access Control List  	*/
	FIN (ip_acl_ext_list_construct (list_config_objid, list_id, acl_type, iprmd_ptr));
	
	/* Loop through all the children of the List Configuration  */
	/* Each entry represents an entry in an ACL 				*/
	total_acl_entries = op_topo_child_count (list_config_objid, OPC_OBJTYPE_GENERIC);
	
	/* Create the ACL List structure that will hold */
	/* all the entries for this list configuration	*/
	acl_list_ptr = (IpT_Acl_List *) ip_acl_list_create
		(list_id, total_acl_entries, acl_type);
	
	acl_list_ptr->acl_list_size = total_acl_entries;
	
	for (ith_acl_entry = 0; ith_acl_entry <total_acl_entries; ith_acl_entry++)
		{
		acl_entry_objid = op_topo_child (list_config_objid, OPC_OBJTYPE_GENERIC, ith_acl_entry);
			
		/* Allocate memory for  the structure that will hold this entry */
		acl_entry_ptr = ip_acl_ext_entry_create ();
		
		/* Read the attributes from the list entry */

		op_ima_obj_attr_get (acl_entry_objid, "Action", &(acl_entry_ptr->action));

		ip_acl_ext_entry_protocol_info_parse (acl_entry_ptr, acl_entry_objid, acl_type, iprmd_ptr);
		
		/* Read in the source and destination prefix information	*/
		ip_acl_ext_entry_addr_info_parse (acl_entry_ptr, acl_entry_objid, acl_type, iprmd_ptr);

		/* If there was an error, ignore this entry.				*/
		if ((OPC_NIL == acl_entry_ptr->source_pair_ptr) || 
			(OPC_NIL == acl_entry_ptr->dest_pair_ptr))
			{
			ip_acl_ext_entry_destroy (acl_entry_ptr);
			continue;
			}

		/* Extended ACLs defined under PIX Parameters do not have these attributes.	*/
		if (acl_type != IpC_Acl_Type_Pix_Ext)
			{
			/* Read ToS configuration */
			op_ima_obj_attr_get (acl_entry_objid, "ToS", &tos);
			acl_entry_ptr->ip_tos = (OmsT_Qm_IP_Tos) tos;
		
			/* Read Precedence configuration */
			op_ima_obj_attr_get (acl_entry_objid, "Precedence", &precedence);
			acl_entry_ptr->ip_prec = (OmsT_Qm_Prec) precedence;
			
		
			/* Read Tos configuration */
			op_ima_obj_attr_get (acl_entry_objid, "DSCP", &dscp);
			acl_entry_ptr->dscp = (OmsT_Qm_Dscp) dscp;

			op_ima_obj_attr_get_toggle (acl_entry_objid, "Fragments", &acl_entry_ptr->fragments);
			}
		
		/* Read Port configuration */
		ip_acl_ext_entry_port_info_parse (acl_entry_ptr, acl_entry_objid, acl_type, iprmd_ptr);
				
		/* Enter the valid entry into the acl array */
		acl_list_ptr->acl_entry.acl_list_array [valid_entries] = acl_entry_ptr;
		valid_entries++;
		}
	
	/* Make sure there is at least on valid entry configured for this ACL */
	if (valid_entries == 0)
		{
		/* Destroy the ACL list structure and return OPC_NIL */
		ip_acl_list_destroy (acl_list_ptr);
		FRET (OPC_NIL);
		}
	else
		{
		/* Valid ACLs, return the ACL that was created */
		FRET (acl_list_ptr);
		}
	}

static IpT_Acl_List*
ip_acl_std_list_construct (Objid list_config_objid, char* list_id, IpT_Rte_Module_Data* iprmd_ptr)
	{
	IpT_Acl_List*			acl_list_ptr;
	IpT_Acl_Std_Entry*		acl_entry_ptr;
	
	Objid					acl_entry_objid;
	int 					total_acl_entries, ith_acl_entry;
	int						valid_entries = 0;
	
	/* Read the attributes under "List Configuration" to	*/
	/* create structure to hold each Access Control List  	*/

	FIN (ip_acl_std_list_construct (list_config_objid, list_id, acl_type, iprmd_ptr));
	
	/* Loop through all the children of the List Configuration  */
	/* Each entry represents an entry in an ACL 				*/
	total_acl_entries = op_topo_child_count (list_config_objid, OPC_OBJTYPE_GENERIC);
	
	/* Create the ACL List structure that will hold */
	/* all the entries for this list configuration	*/
	acl_list_ptr = (IpT_Acl_List *) ip_acl_list_create (list_id, total_acl_entries, IpC_Acl_Type_Std);
	
	acl_list_ptr->acl_list_size = total_acl_entries;
	
	for (ith_acl_entry = 0; ith_acl_entry <total_acl_entries; ith_acl_entry++)
		{
		acl_entry_objid = op_topo_child (list_config_objid, OPC_OBJTYPE_GENERIC, ith_acl_entry);
			
		/* Allocate memory for  the structure that will hold this entry */
		acl_entry_ptr = ip_acl_std_entry_create ();
		
		/* Read the attributes from the list entry */

		op_ima_obj_attr_get (acl_entry_objid, "Action", &(acl_entry_ptr->action));

		/* Read in the source and destination prefix information	*/
		ip_acl_std_ipv4_addr_info_parse (acl_entry_ptr, acl_entry_objid, iprmd_ptr);

		/* If there was an error, ignore this entry.				*/
		if (!inet_address_valid (acl_entry_ptr->addr_pair.network_address))
			{
			ip_acl_std_entry_destroy (acl_entry_ptr);
			continue;
			}

		/* Enter the valid entry into the acl array */
		acl_list_ptr->acl_entry.acl_list_array [valid_entries] = acl_entry_ptr;
		valid_entries++;
		}
	
	/* Make sure there is at least on valid entry configured for this ACL */
	if (valid_entries == 0)
		{
		/* Destroy the ACL list structure and return OPC_NIL */
		ip_acl_list_destroy (acl_list_ptr);
		FRET (OPC_NIL);
		}
	else
		{
		/* Valid ACLs, return the ACL that was created */
		FRET (acl_list_ptr);
		}
	}

static void
ip_acl_std_ipv4_addr_info_parse (IpT_Acl_Std_Entry* acl_entry_ptr, Objid addr_info_objid, IpT_Rte_Module_Data* iprmd_ptr)
	{
	char					addr_str [128], wildcard_or_mask_str [128];
	IpT_Address				address, wildcard_or_mask;

	/** Parse the address and wildcard information specified	**/
	/** under the given attribute.								**/
	/** Depending on device, configuration may be a wildcard or	**/
	/** a subnet mask.											**/  

	FIN (ip_acl_std_ipv4_addr_info_parse (acl_entry_ptr, addr_info_objid, iprmd_ptr));

	/* Read the Address and wildcard values specified.			*/
	op_ima_obj_attr_get (addr_info_objid, "Address", addr_str);
	op_ima_obj_attr_get (addr_info_objid, "Wildcard/Subnet Mask", wildcard_or_mask_str);
		
	/* Parse the address and the wildcard.						*/
	address 			= ip_address_create (addr_str);
	wildcard_or_mask 	= ip_address_create (wildcard_or_mask_str);

	/* If either of the values were invalid, return NIL.		*/
	if ((ip_address_equal (address, IPC_ADDR_INVALID)) ||
		(ip_address_equal (wildcard_or_mask, IPC_ADDR_INVALID)))
		{
		/* Ignore this entry due to bad source pair configuration */
		acl_entry_ptr->addr_pair.network_address = inet_address_copy (INETC_ADDRESS_INVALID);
		FOUT;
		}

	/* Store the address and the wildcard.	*/
	acl_entry_ptr->addr_pair.network_address = inet_address_from_ipv4_address_create (address);

	/* On Extreme devices, the attribute corresponds to a subnet mask, which is already 	*/
	/* the complement of the wildcard. 														*/
	if ((iprmd_ptr->vendor_name != OPC_NIL) && (strstr (iprmd_ptr->vendor_name, "eXtreme") != OPC_NIL))
		acl_entry_ptr->addr_pair.value.wildcard_complement = ip_address_copy (wildcard_or_mask);
	else
		acl_entry_ptr->addr_pair.value.wildcard_complement = ip_address_complement (wildcard_or_mask);

	FOUT;
	}


IpT_Acl_List*
ip_pix_get_acl_from_network_object_group (IpT_Acl_Ext_Object_Group *object_group_ptr, Boolean map_to_source)
	{
	IpT_Acl_Ext_Addr_Pair*	addr_pair_ptr;
	IpT_Acl_Ext_Addr_Pair*	any_addr_pair_ptr;
	IpT_Acl_Ext_Entry*		acl_entry_ptr;
	IpT_Acl_List*			acl_list_ptr;
	char					list_id[128];
	
	/* Translate network object group in to PIX ACL */
	FIN (ip_pix_get_acl_from_network_object_group (object_group_ptr, map_to_source));

	if (object_group_ptr == OPC_NIL)
		FRET (OPC_NIL);

	sprintf (list_id, "ObjGroupACL_%s", object_group_ptr->name);
	acl_list_ptr = (IpT_Acl_List *) ip_acl_list_create
		(list_id, 1, IpC_Acl_Type_Pix_Ext);	
	acl_entry_ptr = ip_acl_ext_entry_create ();
		
	addr_pair_ptr = ip_acl_ext_addr_pair_mem_alloc ();
	addr_pair_ptr->network_address = inet_address_copy (INETC_ADDRESS_INVALID);

	addr_pair_ptr->value.addr_info_ptr = (IpT_Acl_Ext_Addr_Info *) op_prg_mem_alloc (sizeof (IpT_Acl_Ext_Addr_Info));
	addr_pair_ptr->value.addr_info_ptr->type = IpC_Acl_Ext_Addr_Info_Object_Group;
	addr_pair_ptr->value.addr_info_ptr->info.object_group_ptr = object_group_ptr;

	any_addr_pair_ptr = ip_acl_ext_addr_pair_mem_alloc (); 
	any_addr_pair_ptr->network_address = inet_address_mask (InetI_Default_v4_Addr, inet_smask_from_ipv4_smask_create (IpI_Default_Addr));
	any_addr_pair_ptr->value.wildcard_complement = IpI_Default_Addr;
	
	
	if (map_to_source)
		{
		/* Set source to specified net_obj, and destination to Any */
		acl_entry_ptr->source_pair_ptr = addr_pair_ptr;
		acl_entry_ptr->dest_pair_ptr = any_addr_pair_ptr;
		}
	else
		{
		/* Set destination to specified net_obj, and source to Any */
		acl_entry_ptr->dest_pair_ptr = addr_pair_ptr;
		acl_entry_ptr->source_pair_ptr = any_addr_pair_ptr;
		}

	/* Set the protocol to Any */
	acl_entry_ptr->protocol.type = IpC_Acl_Ext_Protocol_Value;  
	acl_entry_ptr->protocol.value.protocol = -1; 

	/* Set the port/protocol to Any */
	acl_entry_ptr->source_port.type = IpC_Acl_Ext_Port_Range;
	acl_entry_ptr->source_port.port_array_size = 0; 	
	acl_entry_ptr->source_port.value.port_values_array = OPC_NIL;
	acl_entry_ptr->source_port.protocol_type 	= IPC_PIX_ACL_SERVICE_PROTOCOL_INVALID; 
	acl_entry_ptr->dest_port.type = IpC_Acl_Ext_Port_Range;
	acl_entry_ptr->dest_port.port_array_size = 0; 	
	acl_entry_ptr->dest_port.value.port_values_array = OPC_NIL;
	acl_entry_ptr->dest_port.protocol_type	= IPC_PIX_ACL_SERVICE_PROTOCOL_INVALID;  	

	/* Set Action Permit */
	acl_entry_ptr->action = IpC_Acl_Result_Permit;
	
	acl_list_ptr->acl_entry.acl_list_array[0] = acl_entry_ptr;
	acl_list_ptr->acl_list_size = 1;

	FRET (acl_list_ptr);
	}
 

/********************* Internal Functions for Prefix Access Control Lists *****************************/

static IpT_Acl_Pre_Entry*
ip_acl_pre_entry_create ()
	{
	IpT_Acl_Pre_Entry*		acl_entry_ptr;
	
	/* Create and initialize this data structure */
	FIN (ip_acl_pre_entry_create ());
	
	/* Allocate memory */
	acl_entry_ptr = (IpT_Acl_Pre_Entry*) op_prg_mem_alloc (sizeof (IpT_Acl_Pre_Entry));
	
	/* Initialize values */
	acl_entry_ptr->action 		= OPC_FALSE;
	acl_entry_ptr->network	 	= inet_address_copy (INETC_ADDRESS_INVALID);
	acl_entry_ptr->net_length 	= 24;
	acl_entry_ptr->ge_value		= -1; 
	acl_entry_ptr->le_value		= -1; 
	acl_entry_ptr->override		= IpC_Acl_Pre_Override_None;
	
	FRET (acl_entry_ptr);
	}

static void
ip_acl_pre_list_print (IpT_Acl_List* acl_list_ptr)
	{
	int						ith_entry;
	IpT_Acl_Pre_Entry*		curr_entry;
	char					override_str [15];

	char					action [10];
	char					network_str [IPC_ADDR_STR_LEN];
	char					network_combo_str [IPC_ADDR_STR_LEN + 3];
	
	/* Print the Access Control List */
	FIN (ip_acl_list_print (IpT_Acl_List* acl_list_ptr));
	
	for (ith_entry = 0; ith_entry < acl_list_ptr->acl_list_size; ith_entry++)
		{
		curr_entry = (IpT_Acl_Pre_Entry *) acl_list_ptr->acl_entry.acl_list_array [ith_entry];
		
		/* Read the values */
		if (curr_entry->action == OPC_TRUE)
			strcpy (action, "PERMIT");
		else
			strcpy (action, "DENY");
		
		/* Print ip address to printable string value and obtain the mask length */
		inet_address_print (network_str, curr_entry->network);
		sprintf (network_combo_str, "%s/%d", network_str, curr_entry->net_length);
		
		/* Convert override to printable string */
		switch (curr_entry->override)
			{
			case IpC_Acl_Pre_Override_None:
				{
				strcpy (override_str, "None");
				break;
				}	
		    case IpC_Acl_Pre_Override_Permit:
				{
				strcpy (override_str, "PERMIT");
				break;
				}
			case IpC_Acl_Pre_Override_Deny:
				{
				strcpy (override_str, "DENY");
				break;
				}
			case IpC_Acl_Pre_Override_Term:
				{
				strcpy (override_str, "Next Term");
				break;
				}
			case IpC_Acl_Pre_Override_Map:
				{
				strcpy (override_str, "Next Map");
				break;
				}
			}
		
		printf ("prefix-list %s  %-7s %-35s ge_value = %-3d  le_value = %-3d override = %s\n",
			acl_list_ptr->acl_list_id, action, network_combo_str, curr_entry->ge_value,
			curr_entry->le_value, override_str);
		
		}
	
	FOUT;
	}



static IpT_Acl_List*
ip_acl_pre_list_construct (Objid list_config_objid, char* list_id, IpT_Acl_Type acl_type)
	{
	IpT_Acl_List*			acl_list_ptr;
	IpT_Acl_Pre_Entry*		acl_entry_ptr;
	Objid					acl_entry_objid;
	char					network_str [256];
	int 					total_acl_entries, ith_acl_entry;
	int						valid_entries = 0;
	Compcode				status;
	
	/* Read the attributes under "List Configuration" to	*/
	/* create structure to hold each Access Control List  	*/
	FIN (ip_acl_pre_list_construct (list_config_objid, list_id, acl_type));
	
	/* Loop through all the children of the List Configuration  */
	/* Each entry represents an entry in an ACL 				*/
	total_acl_entries = op_topo_child_count (list_config_objid, OPC_OBJTYPE_GENERIC);
	
	/* Create the ACL List structure that will hold */
	/* all the entries for this list configuration	*/
	/* We do not support IPv6 prefix filters currently */
	acl_list_ptr = (IpT_Acl_List *) ip_acl_list_create
		(list_id, total_acl_entries, acl_type);
	
	for (ith_acl_entry = 0; ith_acl_entry <total_acl_entries; ith_acl_entry++)
		{
		acl_entry_objid = op_topo_child (list_config_objid, OPC_OBJTYPE_GENERIC, ith_acl_entry);
			
		/* Allocate memory for  the structure that will hold this entry */
		acl_entry_ptr = ip_acl_pre_entry_create ();
		
		/* Read the attributes from the list entry						*/

		/* Read in the GE and LE values first because they might be		*/
		/* overwritten by the length specified in the prefix.			*/
		op_ima_obj_attr_get (acl_entry_objid, "GE Value", &(acl_entry_ptr->ge_value));
		op_ima_obj_attr_get (acl_entry_objid, "LE Value", &(acl_entry_ptr->le_value));

		/* Read in the Network/Length attribute.						*/
		op_ima_obj_attr_get (acl_entry_objid, "Network/Length", &network_str);
		
		/* Call the function that will parse this information. If there	*/
		status = ip_acl_pre_network_and_length_read (acl_entry_ptr, network_str);

		/* was an error, skip this row.									*/
		if (OPC_COMPCODE_FAILURE == status)
			{
			op_prg_mem_free (acl_entry_ptr);

			/* Write a log message.										*/
			ipnl_invalid_row_in_prefix_filter_config (list_id, ith_acl_entry, network_str);

			continue;
			}
		
		/* Obtain the rest of the components of the prefix entry */
		op_ima_obj_attr_get (acl_entry_objid, "Permit/Deny", &(acl_entry_ptr->action));
		op_ima_obj_attr_get (acl_entry_objid, "Override Action", &(acl_entry_ptr->override));
			
		/* Enter the valid entry into the acl array */
		acl_list_ptr->acl_entry.acl_list_array [valid_entries] = acl_entry_ptr;
		valid_entries++;
		}
						  
	/* Make sure there is at least on valid entry configured for this ACL */
	if (valid_entries == 0)
		{
		/* Destroy the ACL list structure and return OPC_NIL */
		ip_acl_list_destroy (acl_list_ptr);
		FRET (OPC_NIL);
		}
	else
		{
		/* Valid ACLs, return the ACL that was created */
		acl_list_ptr->acl_list_size = valid_entries;
		FRET (acl_list_ptr);
		}
		
	}

static Compcode
ip_acl_pre_network_and_length_read (IpT_Acl_Pre_Entry* acl_entry_ptr, char* network_str)
	{
	InetT_Address_Range	addr_range;
	int					max_length;

	/** This function parses the string specified under the 		**/
	/** Network/Length attribute of a row of of a prefix filter.	**/
	/** The LE and GE values are assumed to have been already read.	**/

	FIN (ip_acl_pre_network_and_length_read (acl_entry_ptr, network_str));

	/* Call the function that will parse the given string and		*/
	/* convert into an InetT_Addr_Range representation.				*/
	addr_range = inet_address_range_str_parse (network_str, InetC_Addr_Family_Unknown);

	/* Check for errors.											*/
	if (! inet_address_range_valid (addr_range))
		{
		/* Error. return failure.									*/
		FRET (OPC_COMPCODE_FAILURE);
		}

	/* Store the network address and length parts separately.	*/
	acl_entry_ptr->network = inet_address_range_network_addr_get (&addr_range);
	acl_entry_ptr->net_length = inet_address_range_mask_len_get (&addr_range);

	/* Set the max_length to 32 or 128 depending on the address		*/
	/* family.														*/
	max_length = (InetC_Addr_Family_v4 == inet_address_range_family_get (&addr_range)) ? 32 : 128;
					
	/* Check if the net length was explicitly specified in the		*/
	/* string.														*/
	if (NULL != strchr (network_str, '/'))
		{
		/* The prefix length was specified.							*/

		/* If neither the ge nor the le value was specified, use*/
		/* the prefix length as the ge and le values.			*/
		if ((-1 == acl_entry_ptr->ge_value) && (-1 == acl_entry_ptr->le_value))
			{
			/* The subnet mask has to match the specified length*/
			/* exactly.											*/
			acl_entry_ptr->ge_value = acl_entry_ptr->net_length;
			acl_entry_ptr->le_value = acl_entry_ptr->net_length;
			}
		/* If the le value alone is specified, use the prefix	*/
		/* length as the ge value.								*/
		else if ((-1 == acl_entry_ptr->ge_value) && (-1 != acl_entry_ptr->le_value))
			{
			acl_entry_ptr->ge_value = acl_entry_ptr->net_length;
			}
		else
			{
			/* The GE value has been specified. If it is less	*/
			/* than the prefix length the ge value will be		*/
			/* overridden by the prefix length.					*/
			if (acl_entry_ptr->ge_value < acl_entry_ptr->net_length)
				{
				acl_entry_ptr->ge_value = acl_entry_ptr->net_length;
				}

			/* If the LE value has not been specified, set it to*/
			/* max_length.										*/
			if (-1 == acl_entry_ptr->le_value)
				{
				acl_entry_ptr->le_value = max_length;
				}
			}
		}
	else
		{
		/* The network length has not been specified.			*/
		/* We should match any prefix whose network address		*/
		/* matches the given network address exactly and whose	*/
		/* subnet mask falls within the le and ge values		*/
		/* specified. If no ge or le value has been specified,	*/
		/* all subnet mask lengths will be matched.				*/
		
		/* If the le value has not been specified, use max_length*/
		if (-1 == acl_entry_ptr->le_value)
			{
			acl_entry_ptr->le_value = max_length;
			}

		/* If the ge value has not been specified, use 0.		*/
		if (-1 == acl_entry_ptr->ge_value)
			{
			acl_entry_ptr->ge_value = 0;
			}
		}
	/* Free the memory allocated to the original address range.		*/
	inet_address_range_destroy (&addr_range);

	FRET (OPC_COMPCODE_SUCCESS);
	}

char*
ip_acl_regexp_cisco_to_standard_convert (const char * regexp)
	{
	const char  *replace_str;
	int         replace_len, alloc;
	char        *new_regexp;
	const char  *src_scan, *replace_scan;
	char		*dest_scan;

	/** Returns a dynamically allocated string that contains the standard 	**/
	/** regular expression string that corresponds to the given 			**/
	/** Cisco-syntax regular expression.  The returned string must be 		**/
	/** deallocated with prg_mem_free. 										**/
	/** For example, the input string of "_32768_" will result in a return	**/
	/** string of "(^|[ ,{}()_]|$)32768(^|[ ,{}()_]|$)"						**/
	FIN (ip_acl_regexp_cisco_to_standard_convert (regexp));

	/* If the regular expression does not contain an underscore, all we 	*/
	/* need to do is copy the existing string into a new one and return it.	*/
	if (NULL == strchr (regexp, '_'))
		{
		/* Allocate enough memory to hold a copy of the regular expression	*/
		new_regexp = (char*) op_prg_mem_alloc ((strlen (regexp) + 1) * sizeof (char));

		/* Copy the existing regualar expression and return it.				*/
		strcpy (new_regexp, regexp);
		FRET (new_regexp);
		}

	/* Cisco regular expressions provide an additional special character as	*/
	/* a handy convenience.													*/
	/* A non escaped underscore (_) is a short hand for expressing a 		*/
	/* regular expression that matches:										*/
	/*	- space 															*/
	/*	- coma 																*/
	/*	- left curly brace 													*/
	/*	- right curly brace 												*/
	/*	- match beginning of input string 									*/
	/*	- match end of input string 										*/
	/*	- left parenthesis 													*/
	/*	- right parenthesis 												*/
	/*  - an underscore character											*/
	replace_str = "(^|[ ,{}()_]|$)";
	replace_len = strlen (replace_str);

	/* Make the first pass through the source string, determining how much */
	/* memory to allocate for the new string.  We need at least one char */
	/* for the string terminator. */
	alloc = 1;
	src_scan = regexp;
	while (*src_scan != '\0')
		 {
		 /* See if we are escaping the next character. */
		 if (*src_scan == '\\')
			 {
			 src_scan++;

			 /* Escaped underscores will be replaced with simple underscores, */
			 /* but other escaped characters will remain escaped. */
			 if (*src_scan != '_')
				 alloc++;

			 alloc++;
			 }
		 else if (*src_scan == '_')
			 {
			 /* Non-escaped underscores will be replaced with our replacement */
			 /* string. */
			 alloc += replace_len;
			 }
		 else
			 {
			 /* Other non-escaped characters will stay the same. */
			 alloc++;
			 }

		 src_scan++;
		 }

	/* Allocate the memory for the new string. */
	new_regexp = (char *) op_prg_mem_alloc (alloc * sizeof (char));

	src_scan = regexp;
	dest_scan = new_regexp;
	while (*src_scan != '\0')
		 {
		 if (*src_scan == '\\')
			 {
			 src_scan++;

			 /* Replace escaped underscores with simple underscores, but keep */
			 /* other escaped characters escaped. */
			 if (*src_scan != '_')
				 {
				 *(dest_scan++) = '\\';
				 }
			 *(dest_scan++) = *src_scan;
			 }
		 else if (*src_scan == '_')
			 {
			 /* Replace non-escaped underscores with our replacement string. */
			 replace_scan = replace_str;
			 while (*replace_scan != '\0')
				 *(dest_scan++) = *(replace_scan++);
			 }
		 else
			 {
			 /* Carry over other non-escaped characters. */
			 *(dest_scan++) = *src_scan;
			 }

		 src_scan++;
		 }

	/* Terminate the new string. */
	*dest_scan = '\0';

	/* Return the new string. */
	FRET (new_regexp);
	}

static const char*
ip_acl_regexp_standard_to_cisco_convert (const char * regexp)
	{
	static char		new_regex [256];
	const char*		replace_str = "(^|[ ,{}()_]|$)";
	const int		replace_str_len = strlen (replace_str);
	char*			substring;
	int				i, trailing_string_len;

	/** This function undoes the changes made by the		**/
	/** ip_acl_regexp_cisco_to_standard_convert function	**/
	/** This is meant to be used only for the purposes of	**/
	/** printing out the regular expression in the original	**/
	/** form. There is no guarantee that the string returned**/
	/** is exactly same as the original string.				**/

	FIN (ip_acl_regexp_standard_to_cisco_convert (regexp));

	/* Copy the regular expresssion into the local string	*/
	strcpy (new_regex, regexp);

	/* Replace all instances of the replacement string with	*/
	/* an underscore.										*/
	while ((substring = strstr (new_regex, replace_str)) != NULL)
		{
		/* Calculate the length of the string after the		*/
		/* replacement string.								*/
		trailing_string_len = strlen (substring) - replace_str_len;

		/* Insert an _ in place of the replacement string	*/
		*(substring++) = '_';

		/* Shift the rest of the string to the left by		*/
		/* replace_str - 1.									*/
		for (i = 0; i <= trailing_string_len; i++)
			{
			substring [i] = substring [i + replace_str_len - 1];
			}
		}

	/* Return the replacement string just constructed.		*/
	FRET (new_regex);
	}

/********************* Internal Functions for AS Path Access Control Lists *****************************/

static IpT_Acl_AS_Path_Term*
ip_acl_as_entry_create ()
	{
	IpT_Acl_AS_Path_Term*		acl_entry_ptr;
	
	/* Create and initialize this data structure */
	FIN (ip_acl_as_entry_create ());
	
	/* Allocate memory */
	acl_entry_ptr = (IpT_Acl_AS_Path_Term*) op_prg_mem_alloc (sizeof (IpT_Acl_AS_Path_Term));
	
	/* Initialize values */
	acl_entry_ptr->action 			= OPC_FALSE;
	acl_entry_ptr->match_expression = OPC_NIL;
	
	FRET (acl_entry_ptr);
	}



static IpT_Acl_List*
ip_acl_as_list_construct (Objid list_config_objid, char* list_id)
	{
	IpT_Acl_List*			acl_list_ptr;
	IpT_Acl_AS_Path_Term*	acl_entry_ptr;
	Objid					acl_entry_objid;
	int 					total_acl_entries, ith_acl_entry;
	int						valid_entries = 0;
	char					match_expr_str [4096];
	
	/* Read the attributes under "List Configuration" to	*/
	/* create structure to hold each Access Control List  	*/
	FIN (ip_acl_as_list_construct (Objid list_config_objid));
	
	/* Loop through all the children of the List Configuration  */
	/* Each entry represents an entry in an ACL 				*/
	total_acl_entries = op_topo_child_count (list_config_objid, OPC_OBJTYPE_GENERIC);
	
	/* Create the ACL List structure that will hold */
	/* all the entries for this list configuration	*/
	/* The address family is not applicable to		*/
	/* AS Path Lists.								*/
	acl_list_ptr = (IpT_Acl_List *)
		ip_acl_list_create (list_id, total_acl_entries, IpC_Acl_Type_AS);
	
	acl_list_ptr->acl_list_size = total_acl_entries;
	
	for (ith_acl_entry = 0; ith_acl_entry <total_acl_entries; ith_acl_entry++)
		{
		acl_entry_objid = op_topo_child (list_config_objid, OPC_OBJTYPE_GENERIC, ith_acl_entry);
			
		/* Allocate memory for  the structure that will hold this entry */
		acl_entry_ptr = ip_acl_as_entry_create ();
		
		/* Read the attributes from the list entry */
		op_ima_obj_attr_get (acl_entry_objid, "Action", &(acl_entry_ptr->action));
		op_ima_obj_attr_get (acl_entry_objid, "Match Expression", &match_expr_str);
		
		/* Remove any leading and trailing spaces in the regular	*/
		/* expression.												*/
		ip_acl_leading_and_trailing_spaces_remove (match_expr_str);

		/* Call the function that will convert any Cisco specific	*/
		/* regular expression characters into the standard form		*/
		acl_entry_ptr->match_expression = ip_acl_regexp_cisco_to_standard_convert (match_expr_str);

		/* Enter the valid entry into the acl array */
		acl_list_ptr->acl_entry.acl_list_array [valid_entries] = acl_entry_ptr;
		valid_entries++;
		}
						  
	/* Make sure there is at least on valid entry configured for this ACL */
	if (valid_entries == 0)
		{
		/* Destroy the ACL list structure and return OPC_NIL */
		ip_acl_list_destroy (acl_list_ptr);
		FRET (OPC_NIL);
		}
	else
		{
		/* Valid ACLs, return the ACL that was created */
		FRET (acl_list_ptr);
		}
		
	}

static void
ip_acl_as_list_print (IpT_Acl_List* acl_list_ptr)
	{
	int						ith_entry;
	IpT_Acl_AS_Path_Term*	curr_entry;
	const char*				action;
	
	/* Print the Access Control List */
	FIN (ip_acl_as_list_print (IpT_Acl_List* acl_list_ptr));
	
	printf ("AS Path List: %s\n", acl_list_ptr->acl_list_id);
	printf ("=================\n");

	for (ith_entry = 0; ith_entry < acl_list_ptr->acl_list_size; ith_entry++)
		{
		curr_entry = (IpT_Acl_AS_Path_Term *) acl_list_ptr->acl_entry.acl_list_array [ith_entry];
		
		/* Read the values */
		if (curr_entry->action == OPC_TRUE)
			action = "PERMIT";
		else
			action = "DENY";

		/* Print out the match expression. Call the function	*/
		/* that will undo the cisco to standard conversion		*/
		/* performed before printing it out.					*/
		printf ("%-10s %-15s\n", action, ip_acl_regexp_standard_to_cisco_convert
			(curr_entry->match_expression));
		}
	
	FOUT;
	}



/********************* Internal Functions for community Access Control Lists *****************************/

static IpT_Acl_List*
ip_acl_comm_list_construct (Objid list_config_objid, char* list_id, IpT_Acl_Comm_Type comm_list_type)
	{
	IpT_Acl_List*			acl_list_ptr;
	IpT_Acl_Comm_Group*		acl_entry_ptr;
	Objid					acl_entry_objid;
	char					community_str [254];
	int 					total_acl_entries, ith_acl_entry;
	int						valid_entries = 0;
	Compcode				code;
	
	/* Read the attributes under "List Configuration" to	*/
	/* create structure to hold each Access Control List  	*/
	FIN (ip_acl_comm_list_construct (Objid list_config_objid));
	
	/* Loop through all the children of the List Configuration  */
	/* Each entry represents an entry in an ACL 				*/
	total_acl_entries = op_topo_child_count (list_config_objid, OPC_OBJTYPE_GENERIC);
	
	/* Create the ACL List structure that will hold */
	/* all the entries for this list configuration	*/
	/* The address family is not applicable to		*/
	/* Community Lists.								*/
	acl_list_ptr = (IpT_Acl_List *)
		ip_acl_list_create (list_id, total_acl_entries, IpC_Acl_Type_Comm);
	
	acl_list_ptr->acl_list_size = total_acl_entries;
	
	for (ith_acl_entry = 0; ith_acl_entry <total_acl_entries; ith_acl_entry++)
		{
		acl_entry_objid = op_topo_child (list_config_objid, OPC_OBJTYPE_GENERIC, ith_acl_entry);
			
		/* Allocate memory for  the structure that will hold this entry */
		acl_entry_ptr = ip_acl_comm_entry_create ();
		
		/* Read the attributes from the list entry */
		op_ima_obj_attr_get (acl_entry_objid, "Permit/Deny", &(acl_entry_ptr->permit));
		op_ima_obj_attr_get (acl_entry_objid, "Community Number", community_str);
		
		/* Set the type of comm list */
		acl_entry_ptr->comm_list_type = comm_list_type;
		
		code = ip_acl_comm_str_parse (acl_entry_ptr, community_str);
		
		if (code == OPC_COMPCODE_SUCCESS)
			{
			/* Enter the valid entry into the acl array */
			acl_list_ptr->acl_entry.acl_list_array [valid_entries] = acl_entry_ptr;
			valid_entries++;
			}
		}
						  
	/* Make sure there is at least on valid entry configured for this ACL */
	if (valid_entries == 0)
		{
		/* Destroy the ACL list structure and return OPC_NIL */
		ip_acl_list_destroy (acl_list_ptr);
		FRET (OPC_NIL);
		}
	else
		{
		/* Valid ACLs, return the ACL that was created */
		FRET (acl_list_ptr);
		}
		
	}


Compcode
ip_acl_comm_str_parse (IpT_Acl_Comm_Group* comm_group_ptr, char* comm_number_list_str)
	{
	List*				comm_number_list_ptr;
	int					ith_community;
	char*				curr_comm_str;
	
	/** This function parses a string of comma separated 		**/
	/** community numbers and stores them in the specified group**/
	
	FIN (ip_acl_comm_str_parse (comm_group_ptr, comm_number_list_str));

	/* For Expanded Community lists, the string will be a single	*/
	/* regular expression. It is possible that the regular 			*/
	/* expression might contain Cisco style underscores. Call the	*/
	/* function that will convert these into standard regular 		*/
	/* expressions.													*/
	if (IpC_Acl_Comm_Type_Expanded == comm_group_ptr->comm_list_type)
		{
		comm_group_ptr->num_communities = 1;
		comm_group_ptr->comm_str_array = (char **) op_prg_mem_alloc (sizeof (char *));

		/* Remove any leading and trailing spaces in the regular	*/
		/* expression.												*/
		ip_acl_leading_and_trailing_spaces_remove (comm_number_list_str);

		/* Call the function that will convert any Cisco specific	*/
		/* regular expression characters into the standard form		*/
		*(comm_group_ptr->comm_str_array) = ip_acl_regexp_cisco_to_standard_convert (comm_number_list_str);

		FRET (OPC_COMPCODE_SUCCESS);
		}

	/* For standard community lists, the string will be a comma or	*/
	/* space separated list of community numbers.					*/
	comm_number_list_ptr = prg_str_decomp (comm_number_list_str, ", ");
	if (OPC_NIL == comm_number_list_ptr)
		{
		/* An error occured while parsing the string. Return	*/
		/* Failure.												*/
		FRET (OPC_COMPCODE_FAILURE);
		}
	
	/* Otherwise the number of communities is the size	*/
	/* of the list.										*/
	comm_group_ptr->num_communities = op_prg_list_size (comm_number_list_ptr);
	
	/* If the list is empty, just set the array to nil	*/
	/* and return succes. Also free up the list memory	*/
	if (0 == comm_group_ptr->num_communities)
		{
		comm_group_ptr->comm_str_array = OPC_NIL;
		op_prg_list_free (comm_number_list_ptr);
		op_prg_mem_free (comm_number_list_ptr);
		FRET (OPC_COMPCODE_SUCCESS);
		}
	
	/* Allocate space for the communities */
	comm_group_ptr->comm_str_array = (char **) op_prg_mem_alloc (sizeof (char *) * comm_group_ptr->num_communities);
	
	/* Store the community entries */
	for (ith_community = 0; ith_community < comm_group_ptr->num_communities; ith_community++)
		{
		curr_comm_str = (char *) op_prg_list_remove (comm_number_list_ptr, OPC_LISTPOS_HEAD);
		comm_group_ptr->comm_str_array [ith_community] = prg_string_copy (curr_comm_str);
		}
	
	/* Free up the list memory.							*/
	op_prg_list_free (comm_number_list_ptr);
	op_prg_mem_free (comm_number_list_ptr);
	
	/* Return success.									*/
	FRET (OPC_COMPCODE_SUCCESS);
	}
	
BgpT_Community_Number
ip_acl_comm_number_create (const char* orig_community_number_str, Boolean* error_ptr)
	{
	
	char					*colon_char_ptr;
	BgpT_Community_Number	community_number;
	char*					community_number_str;
	Boolean					is_rt_ext_comm = OPC_FALSE;
	
	
	/** This function returns the community number		**/
	/** corresponding to the specified string.			**/
	/** The community number might be expressed in one	**/
	/** four possible formats.							**/
	/** 1. Well known communities may be entered as such**/
	/**    e.g NO_EXPORT.								**/
	/** 2. In the form <IP addr>:<community number>		**/
	/** 3. In the form <As number>:<community number>	**/
	/**	   e.g 100:70.									**/
	/** 4. In hexadecimal notation. e.g 0x00460046.		**/
	/** 5. In decimal notation. e.g 101234.				**/
	/** This function handles all these notations.		**/

	FIN (ip_acl_comm_number_create (community_number_str));
	
	/* Create copy of original community number */
	community_number_str = prg_string_copy (orig_community_number_str); 
	
	/* Set the error ptr to false initially				*/
	*error_ptr = OPC_FALSE;
	
	/* The first step is to remove any leading and		*/
	/* trailing spaces. This has to be done before		*/
	/* comparing the string to one of the well known	*/
	/* community strings.								*/
	oms_string_leading_and_trailing_spaces_remove (community_number_str);
	
	/* Now that we have removed all leading and trailing*/
	/* characters, compare it to the well known			*/
	/* communities. if we find a match, return the 		*/
	/* corresponding 32-bit value.						*/	   
	if ((0 == strcmp (community_number_str, "NO_EXPORT")) ||
		(0 == strcmp (community_number_str, "no-export")))
		{
		community_number = IPC_COMMUNITY_NO_EXPORT;
		}
	else if ((0 == strcmp (community_number_str, "NO_ADVERTISE"))||
		(0 == strcmp (community_number_str, "no-advertise")))
		{
		community_number = IPC_COMMUNITY_NO_ADVERTISE;
		}
	else if ((0 == strcmp (community_number_str, "NO_EXPORT_SUBCONFED"))||
		(0 == strcmp (community_number_str, "local-as")))
		{
		community_number = IPC_COMMUNITY_NO_EXPORT_SUBCONFED;
		}
	else if ((0 == strcmp (community_number_str, "Internet"))||
		(0 == strcmp (community_number_str, "internet"))||
		(0 == strcmp (community_number_str, "INTERNET")))
		{
		community_number = IPC_COMMUNITY_INTERNET;
		}
	else if ((0 == strcmp (community_number_str, "NONE")) ||
		(0 == strcmp (community_number_str, "None")) ||
		(0 == strcmp (community_number_str, "none")))
		{
		community_number = IPC_COMMUNITY_NONE;
		}
	
	/* If the string contains a colon, then it can be	*/
	/* a standard community or an extended community.	*/
	/* There is a single function that can interpret	*/
	/* both these strings. Standard communities look	*/
	/* like <AS_NUM>:<COMM_NUM>, whereas extended		*/
	/* communities look like "target:<num>:<num>".		*/
	/* The function must be passed only the number		*/
	/* portion (without the target keyword.				*/
	else if (strchr (community_number_str, ':'))
		{
		/* If this is a route target extended community	*/
		/* remove the "target:" prefix.					*/
		if ((strstr (community_number_str, "target") != OPC_NIL) ||
		  (strstr (community_number_str, "rt") != OPC_NIL))
			{
			colon_char_ptr = strchr (community_number_str, ':');
			colon_char_ptr++;
			is_rt_ext_comm = OPC_TRUE;
			}
		else
			{
			/* Standard comm. Pass the entire string.	*/
			colon_char_ptr = community_number_str;
		    is_rt_ext_comm = OPC_FALSE;
			}

		community_number = ip_acl_comm_number_from_string_create (colon_char_ptr, is_rt_ext_comm, error_ptr);
		}
	   	   
	/* The community is specified as a single number (decimal or hex).	*/
	else
		{
		community_number = (BgpT_Community_Number) oms_string_to_int (community_number_str, 
			0, INT_MAX, error_ptr);
		}
	
	/* Free allocated memory */
	op_prg_mem_free (community_number_str);
	
	FRET (community_number);
	}

void
ip_acl_comm_list_print (IpT_Acl_List* acl_list_ptr)
	{
	int						ith_entry;
	int						ith_comm;
	IpT_Acl_Comm_Group*		curr_entry;
	const char*				action;
	char					comm_list_str [256];
	char					curr_comm_str [256];
	const char*				list_type_str;
	
	/* Print the Access Control List */
	FIN (ip_acl_as_list_print (IpT_Acl_List* acl_list_ptr));
	
	if (IpC_Acl_Comm_Type_Expanded == ((IpT_Acl_Comm_Group *) acl_list_ptr->acl_entry.acl_list_array [0])->comm_list_type)
		{
		list_type_str = "Expanded";
		}
	else
		{
		list_type_str = "Standard";
		}

	printf ("Community List: %s (%s)\n", acl_list_ptr->acl_list_id, list_type_str);
	printf ("=================================\n");
	for (ith_entry = 0; ith_entry < acl_list_ptr->acl_list_size; ith_entry++)
		{
		curr_entry = (IpT_Acl_Comm_Group *) acl_list_ptr->acl_entry.acl_list_array [ith_entry];
		
		/* Read the values */
		action = (curr_entry->permit) ? "PERMIT" : "DENY";

		if (IpC_Acl_Comm_Type_Expanded == curr_entry->comm_list_type)
			{
			/* If the list is an expanded list, it will have	*/
			/* only one element in the array and it will be a	*/
			/* regular expression. Call the 					*/
			/* ip_acl_regexp_standard_to_cisco_convert function	*/
			/* to convert the regular expression into the normal*/
			/* form before printing it.							*/
			printf ("%6s: %s\n", action, ip_acl_regexp_standard_to_cisco_convert
				(curr_entry->comm_str_array [0]));
			}
		else
			{
			/* initialize the string to be concatenated 		*/
			comm_list_str [0] = '\0';
			
			for (ith_comm = 0; ith_comm < curr_entry->num_communities; ith_comm++)
				{
				sprintf (curr_comm_str, "\"%s\" ",curr_entry->comm_str_array [ith_comm]);
				
				strcat (comm_list_str, curr_comm_str);
				}
			
			printf ("%6s: %s\n", action, comm_list_str);
			}
		}
	
	FOUT;
	}

static void
ip_acl_ext_entry_protocol_info_parse (IpT_Acl_Ext_Entry* acl_entry_ptr, Objid acl_entry_objid, 
	IpT_Acl_Type acl_type, IpT_Rte_Module_Data* iprmd_ptr)
	{
	int							proto_val;
	char						hash_key [96], attr_str [64];
	Objid						protocol_objid;
	
	/** Read in the protocol information based on the type of ACL.	**/
	FIN (ip_acl_ext_entry_protocol_info_parse (acl_entry_ptr, acl_entry_objid, acl_type, iprmd_ptr));
	
	switch (acl_type)
		{
		case (IpC_Acl_Type_Ext):
		case (IpC_Acl_Type_IPv6_Ext):
		
			/* For these two types of ACLs, the protocol attribute is a single value.	*/	
			op_ima_obj_attr_get_int32 (acl_entry_objid, "Protocol", &proto_val);	
			acl_entry_ptr->protocol.type = IpC_Acl_Ext_Protocol_Value;
			acl_entry_ptr->protocol.value.protocol = proto_val;
			
			break;
		
		case (IpC_Acl_Type_Pix_Ext):
		
			/* For this ACL, the protocol field is a compound attribute.	*/
			op_ima_obj_attr_get (acl_entry_objid, "Protocol", &protocol_objid);
			protocol_objid = op_topo_child (protocol_objid, OPC_OBJTYPE_GENERIC, 0);

			op_ima_obj_attr_get_int32 (protocol_objid, "Protocol", &proto_val);	
			if (proto_val < 0)
				{
				/* Protocol value has been set to <Not Set>.	*/
				/* Check to see if this is an object group.		*/
				op_ima_obj_attr_get_str (protocol_objid, "Protocol Object Group", 64, attr_str);
		
				if (strcmp (attr_str, "Not Configured") != 0)				
					{
					/* The protocol has been entered as an object group.	*/
					acl_entry_ptr->protocol.type = IpC_Acl_Ext_Protocol_Object_Group;
				
					/* The key under which the object group is stored is actually a	*/
					/* combination of the string "Protocol" and the group name.		*/
					sprintf (hash_key, "Protocol-%s", attr_str);
					acl_entry_ptr->protocol.value.object_group_ptr = (IpT_Acl_Ext_Object_Group *) 
						prg_string_hash_table_item_get (iprmd_ptr->object_group_htable_ptr, hash_key);
				
					if (acl_entry_ptr->protocol.value.object_group_ptr == OPC_NIL)
						acl_entry_ptr->protocol.type = IpC_Acl_Ext_Protocol_Invalid;
					}
				else
					{
					/* Protocol value is set to Not Set and group is set to Not Configured.	*/
					/* This protocol value will not be used for matching purposes.			*/
					acl_entry_ptr->protocol.type = IpC_Acl_Ext_Protocol_Value;
					acl_entry_ptr->protocol.value.protocol = proto_val;
					}
				}
			else
				{
				/* A value has been configured for the protocol.	*/
				acl_entry_ptr->protocol.type = IpC_Acl_Ext_Protocol_Value;
				acl_entry_ptr->protocol.value.protocol = proto_val;
				}
			break;
		
		default:
			break;
		}
	
	FOUT;
	}

static void
ip_acl_ext_entry_port_info_parse (IpT_Acl_Ext_Entry* acl_entry_ptr, Objid acl_entry_objid, 
									IpT_Acl_Type acl_type, IpT_Rte_Module_Data* iprmd_ptr)
	{
	/** Read in port information of ACL entry, based on ACL type.	**/
	FIN (ip_acl_ext_port_info_parse (acl_entry_ptr, acl_entry_objid, acl_type, iprmd_ptr));
				
	switch (acl_type)
		{
		case (IpC_Acl_Type_Ext):
		case (IpC_Acl_Type_IPv6_Ext):
			/* For extended ACLs under routing parameters, the port configuration	*/
			/* is a single compound attribute. The attribute is parsed and two port	*/
			/* information objects are created, one for source and the other for	*/
			/* destination.															*/
			ip_acl_ext_src_dest_port_range_info_parse (acl_entry_ptr, acl_entry_objid);
			
			break;
			
		case (IpC_Acl_Type_Pix_Ext):
			/* In case of extended ACLs under PIX Parameters, the source and dest port	*/
			/* information is present under different attributes. These are read in		*/
			/* separately.																*/
		
			/* Read the source information first.	*/
			acl_entry_ptr->source_port = ip_acl_ext_filter_port_info_read (acl_entry_objid, "Source Port", iprmd_ptr);
		
			/* Read the destination information next.	*/
			acl_entry_ptr->dest_port = ip_acl_ext_filter_port_info_read (acl_entry_objid, "Destination Port", iprmd_ptr);

			break;
		
		default:
			break;
		}
	
	FOUT;
	}

static IpT_Acl_Ext_Port
ip_acl_ext_filter_port_info_read (Objid acl_entry_objid, const char* attr_name, IpT_Rte_Module_Data* iprmd_ptr)
	{
	Objid						port_objid, port_range_objid, port_child_objid;
	char						attr_str [64], hash_key [96];	
	IpT_Acl_Ext_Port			port;
	int							ith_port, port_child_count;
	IpT_Acl_Ext_Port_Info*		port_info_detail_ptr;

	/** Parse the Source Port / Destination Port field of the ACL under PIX Parameters.	**/
	/** The port information may be a range or an object group name.					**/
	FIN (ip_acl_ext_filter_port_info_read (acl_entry_objid, attr_name, iprmd_ptr));
		 
	op_ima_obj_attr_get (acl_entry_objid, attr_name, &port_objid);
	port_objid = op_topo_child (port_objid, OPC_OBJTYPE_GENERIC, 0);
	
	/* We will assume that a port range has been specified. If the	*/
	/* range is set to <Not Set>, then we will look at the object	*/
	/* group configuration.											*/	
	port.type = IpC_Acl_Ext_Port_Range;				
	
	/* The protocol type value is valid only if the port range is	*/
	/* specified inside an object group. Since we are reading the	*/
	/* port information from the ACL attribute and NOT the object	*/
	/* group configuration here, this value is set to invalid. If	*/
	/* set to invalid, then this field is ignoring when trying to	*/
	/* match the ACL entry. This, non-PIX extended ACLs will be		*/
	/* ignorant of this field.										*/	
	port.protocol_type 	= IPC_PIX_ACL_SERVICE_PROTOCOL_INVALID;
	
	op_ima_obj_attr_get (port_objid, "Port", &port_range_objid);
	port_child_count = op_topo_child_count (port_range_objid, OPC_OBJTYPE_GENERIC);
	port.port_array_size 	= port_child_count;
	
	port.value.port_values_array = OPC_NIL;
	
	if (port_child_count > 0)
		{
		port.value.port_values_array = (IpT_Acl_Ext_Port_Info *) 
			op_prg_mem_alloc (sizeof (IpT_Acl_Ext_Port_Info) * port_child_count);
		}
		
	for (ith_port = 0; ith_port < port_child_count; ith_port ++)
		{
		port_child_objid = op_topo_child (port_range_objid, OPC_OBJTYPE_GENERIC, ith_port);			
		port_info_detail_ptr = &port.value.port_values_array [ith_port];
		
		op_ima_obj_attr_get (port_child_objid, "Operator", &(port_info_detail_ptr->opcode));
		op_ima_obj_attr_get (port_child_objid, "Port Value", &(port_info_detail_ptr->port_value));
		}
	
	/* If the port attribute is set to <Not Set> (opcode = -1 and value = -1),	*/
	/* then we check to see if any object group has been configured.			*/
	if (port.port_array_size == 1)
		{
		if ((port.value.port_values_array [0].opcode == IpC_Acl_Ext_Opcode_None) &&
			(port.value.port_values_array [0].port_value == 0))
			{
			/* The port value is Not Set. Check to see if a service object group 	*/
			/* has been specified instead of the port range.						*/
			op_ima_obj_attr_get_str (port_objid, "Service Object Group", 64, attr_str);
			if (strcmp (attr_str, "Not Configured") != 0)
				{
				/* The port range has been specified as an object group.		*/
				/* Delete the port values array and read in the object group.	*/
				op_prg_mem_free (port.value.port_values_array);
				
				port.type = IpC_Acl_Ext_Port_Object_Group;
		
				/* The actual key is the string "Service-<obj grp>".		*/
				sprintf (hash_key, "Service-%s", attr_str);
				port.value.object_group_ptr = (IpT_Acl_Ext_Object_Group *) 
					prg_string_hash_table_item_get (iprmd_ptr->object_group_htable_ptr, hash_key);		
		
				if (port.value.object_group_ptr == OPC_NIL)
					port.type = IpC_Acl_Ext_Port_Invalid;
				}		
			/* If no object group has been specified, the port information is left at	*/
			/* <Not Set>, where it will be equivalent to a wildcard that will match all	*/
			/* packets.																	*/	
			}
		}

	FRET (port);
	}
				
static void	
ip_acl_ext_src_dest_port_range_info_parse (IpT_Acl_Ext_Entry* acl_entry_ptr, Objid acl_entry_objid)
	{
	Objid							port_objid, port_child_objid;
	int								ith_port, port_child_count;
	IpT_Acl_Ext_Port_Info*			port_info_detail_ptr;
	List							src_port_list, dest_port_list;
	Boolean							src_dest;
	
	/** Function to parse port range compound attribute under Routing Parameters Extend ACL		**/
	/** configuration and IPv6 extended ACL configuration. A single compound attribute contains	**/
	/** both source and destination port constraints. Two temporary lists are built, one for	**/
	/** source port information and another for destination port information. These lists are	**/
	/** then transferred into two arrays to hold this information.								**/
	FIN (ip_acl_ext_src_dest_port_range_info_parse (acl_entry_ptr, acl_entry_objid));
	
	op_prg_list_init (&src_port_list);
	op_prg_list_init (&dest_port_list);
	
	op_ima_obj_attr_get (acl_entry_objid, "Port Configuration", &port_objid);
	port_child_count = op_topo_child_count (port_objid, OPC_OBJTYPE_GENERIC);
	
	for (ith_port = 0; ith_port < port_child_count; ith_port ++)
		{
		port_child_objid = op_topo_child (port_objid, OPC_OBJTYPE_GENERIC, ith_port);			
		port_info_detail_ptr = (IpT_Acl_Ext_Port_Info *) op_prg_mem_alloc (sizeof (IpT_Acl_Ext_Port_Info));

		op_ima_obj_attr_get (port_child_objid, "Operator", &(port_info_detail_ptr->opcode));
		op_ima_obj_attr_get (port_child_objid, "Port Value", &(port_info_detail_ptr->port_value));
		
		/* Put the structure in the appropriate list.	*/
		op_ima_obj_attr_get (port_child_objid, "Source/Dest Port", &src_dest);
		if (src_dest)
			op_prg_list_insert (&src_port_list, port_info_detail_ptr, OPC_LISTPOS_TAIL);
		else
			op_prg_list_insert (&dest_port_list, port_info_detail_ptr, OPC_LISTPOS_TAIL);
		}
	
	/* Transfer the contents from the list into source and dest port arrays.	*/
	acl_entry_ptr->source_port = ip_acl_ext_port_list_to_array_convert (&src_port_list);
	acl_entry_ptr->dest_port = ip_acl_ext_port_list_to_array_convert (&dest_port_list);

	FOUT;
	}

static IpT_Acl_Ext_Port
ip_acl_ext_port_list_to_array_convert (List* port_info_lptr)
	{
	int						object_index;
	IpT_Acl_Ext_Port_Info*	orig_port_info_ptr;
	IpT_Acl_Ext_Port		port;
	
	/** Move the port information objects from a list to a port object	**/
	/** (which contains an array of the information objects).			**/
	FIN (ip_acl_ext_port_list_to_array_convert (port_info_lptr));
	
	port.type = IpC_Acl_Ext_Port_Range;
	port.port_array_size = op_prg_list_size (port_info_lptr);
	
	/* The protocol type in the port structure is valid only for object		*/
	/* groups. It is set to invalid for port objects that directly refer	*/
	/* to the port value array.												*/
	port.protocol_type 	= IPC_PIX_ACL_SERVICE_PROTOCOL_INVALID;
	
	if (port.port_array_size > 0)
		{
		port.value.port_values_array =  (IpT_Acl_Ext_Port_Info *) 
			op_prg_mem_alloc (sizeof (IpT_Acl_Ext_Port_Info) * port.port_array_size);
	
		for (object_index = 0; object_index < port.port_array_size; object_index++)
			{
			orig_port_info_ptr = (IpT_Acl_Ext_Port_Info *) op_prg_list_remove (port_info_lptr, OPC_LISTPOS_HEAD);
			port.value.port_values_array [object_index] = *orig_port_info_ptr;
			op_prg_mem_free (orig_port_info_ptr);
			}
		}
	
	FRET (port);
	}
	
static void
ip_acl_ext_entry_addr_info_parse (IpT_Acl_Ext_Entry* acl_entry_ptr, Objid acl_entry_objid,
	IpT_Acl_Type acl_type, IpT_Rte_Module_Data* iprmd_ptr)
	{
	char			prefix_str [128];
	Objid			source_objid, dest_objid;

	/** Parse the source and destination address information	**/
	/** specified in one row of an extended ACL.				**/

	FIN (ip_acl_ext_entry_addr_info_parse (acl_entry_ptr, acl_entry_objid, acl_type, iprmd_ptr));

	
	switch (acl_type)
		{
		case (IpC_Acl_Type_Ext):
			
			/* In the case of IPv4 extended ACLs this information will	*/
			/* be specified in the form of a source address and a wild	*/
			/* card. In IPv6 ACLs, this information is specified in the	*/
			/* form of a network address and a prefix length.			*/
			/* Get the object ID of the compound attribute that		*/
			/* contains the source address and wildcard.			*/
			op_ima_obj_attr_get (acl_entry_objid, "Source", &source_objid);
			source_objid = op_topo_child (source_objid, OPC_OBJTYPE_GENERIC, 0);
		
			/* Call the function that will set the source_pair_ptr	*/
			/* element appropriately.								*/
			acl_entry_ptr->source_pair_ptr = ip_acl_ext_ipv4_addr_info_parse (source_objid, iprmd_ptr);

			/* Do the same for the destination information.			*/
			op_ima_obj_attr_get (acl_entry_objid, "Destination", &dest_objid);
			dest_objid = op_topo_child (dest_objid, OPC_OBJTYPE_GENERIC, 0);

			/* Call the function that will set the dest_pair_ptr	*/
			/* element appropriately.								*/
			acl_entry_ptr->dest_pair_ptr = ip_acl_ext_ipv4_addr_info_parse (dest_objid, iprmd_ptr);
			
			break;
	
		case (IpC_Acl_Type_IPv6_Ext):

			/* This is an IPv6 ACL. The source and destination		*/
			/* information will be specified in the form of a prefix*/
			/* and length.											*/

			/* Read in the source prefix and length and call the	*/
			/* function that will parse this information.			*/
			op_ima_obj_attr_get (acl_entry_objid, "Source Prefix/Length", prefix_str);
			acl_entry_ptr->source_pair_ptr = ip_acl_ext_ipv6_addr_info_parse (prefix_str);
		
			/* Read in the dest prefix and length and call the		*/
			/* function that will parse this information.			*/
			op_ima_obj_attr_get (acl_entry_objid, "Destination Prefix/Length", prefix_str);
			acl_entry_ptr->dest_pair_ptr = ip_acl_ext_ipv6_addr_info_parse (prefix_str);
		
			break;
		
		case (IpC_Acl_Type_Pix_Ext):
			
			/* This is a PIX ACL that may contain object groups.	*/
			
			/* Get the objid of the source information and call support function.	*/
			op_ima_obj_attr_get (acl_entry_objid, "Source Address", &source_objid);
			source_objid = op_topo_child (source_objid, OPC_OBJTYPE_GENERIC, 0);
			acl_entry_ptr->source_pair_ptr = ip_acl_ext_filter_addr_info_parse (source_objid, iprmd_ptr);
		
			/* Do the same for the destination information.	*/
			op_ima_obj_attr_get (acl_entry_objid, "Destination Address", &dest_objid);
			dest_objid = op_topo_child (dest_objid, OPC_OBJTYPE_GENERIC, 0);
			acl_entry_ptr->dest_pair_ptr = ip_acl_ext_filter_addr_info_parse (dest_objid, iprmd_ptr);
			
			break;
		
		default:
			break;
		}

	FOUT;
	}

static IpT_Acl_Ext_Addr_Pair*
ip_acl_ext_ipv4_addr_info_parse (Objid addr_info_objid, IpT_Rte_Module_Data* iprmd_ptr)
	{
	char					addr_str [128], wildcard_or_mask_str [128];
	IpT_Address				address, wildcard_or_mask;
	IpT_Acl_Ext_Addr_Pair*	addr_pair_ptr;

	/** Parse the address and wildcard information specified	**/
	/** under the given attribute.								**/

	FIN (ip_acl_ext_ipv4_addr_info_parse (addr_info_objid, iprmd_ptr));

	/* Read the Address and wildcard values specified.			*/
	op_ima_obj_attr_get (addr_info_objid, "IP Address", addr_str);
	op_ima_obj_attr_get (addr_info_objid, "Wildcard/Subnet Mask", wildcard_or_mask_str);
		
	/* Parse the address and the wildcard.						*/
	address 	= ip_address_create (addr_str);
	wildcard_or_mask 	= ip_address_create (wildcard_or_mask_str);

	/* If either of the values were invalid, return NIL.		*/
	if ((ip_address_equal (address, IPC_ADDR_INVALID)) ||
		(ip_address_equal (wildcard_or_mask, IPC_ADDR_INVALID)))
		{
		/* Ignore this entry due to bad source pair configuration */
		FRET (OPC_NIL);
		}

	/* Allocate memory to store the address and wildcard.		*/
	addr_pair_ptr = ip_acl_ext_addr_pair_mem_alloc ();

	/* Store the address and the wildcard complement. For Extreme	*/
	/* devices, the attribute contains a subnet mask. For all other	*/
	/* devices, the attribute contains the wildcard.				*/
	if ((iprmd_ptr->vendor_name != OPC_NIL) && (strstr (iprmd_ptr->vendor_name, "eXtreme") != OPC_NIL))
		addr_pair_ptr->value.wildcard_complement = ip_address_copy (wildcard_or_mask);	
	else
		addr_pair_ptr->value.wildcard_complement = ip_address_complement (wildcard_or_mask);
	
	addr_pair_ptr->network_address = 
		inet_address_from_ipv4_address_create (ip_address_mask (address, addr_pair_ptr->value.wildcard_complement));

	/* Return addr_pair structure.								*/
	FRET (addr_pair_ptr);
	}

static IpT_Acl_Ext_Addr_Pair*
ip_acl_ext_ipv6_addr_info_parse (const char* prefix_str)
	{
	char					prefix_str_copy [256];
	char*					slash_ptr;
	char*					prefix_len_str;
	int						prefix_length;
	Boolean					error;
	InetT_Address			prefix;
	IpT_Acl_Ext_Addr_Pair*	addr_pair_ptr;

	/** Parse the prefix string specified for an IPv6 ACL		**/
	/** The string will be specified in the form addr/prefix len**/

	FIN (ip_acl_ext_ipv6_addr_info_parse (prefix_str));

	/* Create a local copy of the string.						*/
	strcpy (prefix_str_copy, prefix_str);
	
	/* Check if there is a / character in the string.			*/
	slash_ptr = strchr (prefix_str_copy, '/');

	if (NULL != slash_ptr)
		{
		/* A prefix length has been specified.					*/
		/* Replace the / character with a null character so that*/
		/* the original string now points to the address alone.	*/
		*slash_ptr = '\0';

		/* The string representing the prefix length starts		*/
		/* immeidately after the / character.					*/
		prefix_len_str = slash_ptr + 1;

		/* Parse the prefix length specified.					*/
		prefix_length = oms_string_to_int (prefix_len_str, 0, 128, &error);

		/* Check for errors.									*/
		if (error)
			{
			FRET (OPC_NIL);
			}
		}
	else
		{
		/* No prefix length was specified. Assume it to be 128	*/
		prefix_length = 128;
		}

	/* Parse the address specification.							*/
	prefix = inet_address_create (prefix_str_copy, InetC_Addr_Family_v6);

	/* Check for errors.										*/
	if (! inet_address_valid (prefix))
		{
		FRET (OPC_NIL);
		}

	/* Allocate memory to store the address and wildcard.		*/
	addr_pair_ptr = ip_acl_ext_addr_pair_mem_alloc ();

	/* Store the address and the prefix length.	*/
	addr_pair_ptr->value.prefix_length = inet_smask_from_length_create (prefix_length);

	/* Mask the address with the specified mask before storing it*/
	addr_pair_ptr->network_address = inet_address_mask (prefix, addr_pair_ptr->value.prefix_length);

	/* Free the memory allocated to the prefix local variable.	*/
	/* inet_address_mask would have allocated memory for the	*/
	/* network address.											*/
	inet_address_destroy (prefix);

	/* Return addr_pair structure.								*/
	FRET (addr_pair_ptr);
	}

static IpT_Acl_Ext_Addr_Pair*
ip_acl_ext_filter_addr_info_parse (Objid addr_info_objid, IpT_Rte_Module_Data* iprmd_ptr)
	{
	char							attr_str [64], hash_key [96];
	IpT_Acl_Ext_Addr_Pair*			addr_pair_ptr = OPC_NIL;
	InetT_Address					addr;		
	IpT_Address						mask;
	
	/** Parse the address information for a filter ACL. An address	**/
	/** may be specified or an object group may be specified.		**/
	FIN (ip_acl_ext_filter_addr_info_parse (addr_info_objid, iprmd_ptr));
	
	op_ima_obj_attr_get_str (addr_info_objid, "IP Address", 64, attr_str);
	
	if (strcmp (attr_str, "Not Configured") != 0)
		{
		addr = inet_address_create (attr_str, InetC_Addr_Family_Unknown);
		if (inet_address_equal (addr, INETC_ADDRESS_INVALID))
			{
			FRET (OPC_NIL);
			}
		
		/* The mask is assumed to be in v4 format.	*/
		op_ima_obj_attr_get_str (addr_info_objid, "Subnet Mask", 64, attr_str);
		mask = ip_address_create (attr_str);
		if (ip_address_equal (mask, IPC_ADDR_INVALID))
			mask = IpI_Broadcast_Addr;
		
		addr_pair_ptr = ip_acl_ext_addr_pair_mem_alloc ();
		
		/* The network address is created by masking the address with the	*/
		/* specified mask (wildcard complement).							*/
		addr_pair_ptr->network_address = inet_address_mask (addr, inet_smask_from_ipv4_smask_create (mask));
		addr_pair_ptr->value.wildcard_complement = mask;
		}
	else
		{
		/* Network address is not specified. Read the object group configuration.	*/
		op_ima_obj_attr_get_str (addr_info_objid, "Network Object Group", 64, attr_str);
		if (strcmp (attr_str, "Not Configured") != 0)
			{
			addr_pair_ptr = ip_acl_ext_addr_pair_mem_alloc ();
			addr_pair_ptr->network_address = inet_address_copy (INETC_ADDRESS_INVALID);
			
			addr_pair_ptr->value.addr_info_ptr = (IpT_Acl_Ext_Addr_Info *) op_prg_mem_alloc (sizeof (IpT_Acl_Ext_Addr_Info));
			addr_pair_ptr->value.addr_info_ptr->type = IpC_Acl_Ext_Addr_Info_Object_Group;
		
			/* The hash key under which the object group is stored is a combination	*/
			/* of the word Network and the group name.								*/
			sprintf (hash_key, "Network-%s", attr_str);
			addr_pair_ptr->value.addr_info_ptr->info.object_group_ptr = (IpT_Acl_Ext_Object_Group *) 
				prg_string_hash_table_item_get (iprmd_ptr->object_group_htable_ptr, hash_key);
			}
		else
			{
			/* Network object group is not specified. A source interface may be specified.	*/
			if (op_ima_obj_attr_exists (addr_info_objid, "Interface"))
				{
				op_ima_obj_attr_get_str (addr_info_objid, "Interface", sizeof (attr_str), attr_str);
				if (strcmp (attr_str, "Not Configured") != 0)	
					{
					addr_pair_ptr = ip_acl_ext_addr_pair_mem_alloc ();
					addr_pair_ptr->network_address = inet_address_copy (INETC_ADDRESS_INVALID);
			
					addr_pair_ptr->value.addr_info_ptr =  (IpT_Acl_Ext_Addr_Info *) op_prg_mem_alloc (sizeof (IpT_Acl_Ext_Addr_Info));
					addr_pair_ptr->value.addr_info_ptr->type = IpC_Acl_Ext_Addr_Info_Intf_Name;
				
					/* Copy the name of the interface.	*/
					addr_pair_ptr->value.addr_info_ptr->info.intf_name = prg_string_copy (attr_str);
					}
				}
			}
		}
	
	FRET (addr_pair_ptr);
	}
		
		

static IpT_Acl_Ext_Addr_Pair*
ip_acl_ext_addr_pair_mem_alloc (void)
	{
	IpT_Acl_Ext_Addr_Pair*	addr_pair_ptr;

	/** Allocate enough memory for an IpT_Acl_Ext_Addr_Pair	**/
	/** structure.											**/

	FIN (ip_acl_ext_addr_pair_mem_alloc (void));

	addr_pair_ptr = (IpT_Acl_Ext_Addr_Pair*) op_prg_mem_alloc (sizeof (IpT_Acl_Ext_Addr_Pair));

	FRET (addr_pair_ptr);
	}

static Boolean
ip_acl_ext_apply_wildcard (InetT_Address addr, IpT_Acl_Ext_Addr_Pair* addr_pair_ptr, int call_count)
	{
	InetT_Addr_Family		addr_family;
	IpT_Address				masked_addr;
	InetT_Address			masked_ipv6_addr;
	Boolean					match;

	/** Checks whether the given address matches the		**/
	/** specified network address/wildcard pair.			**/

	FIN (ip_acl_ext_apply_wildcard (addr, addr_pair_ptr, call_count));

	/* Are we dealing with an IPv4 or an IPv6 address.		*/
	addr_family = inet_address_family_get (&addr_pair_ptr->network_address);

	/* The processing depends on the version of IP.			*/
	switch (addr_family)
		{
		case InetC_Addr_Family_v4:
			/* Mask the given address with complement of the*/
			/* wildcard and compare the result against the	*/
			/* network address.								*/
			masked_addr = ip_address_mask (inet_ipv4_address_get (addr), addr_pair_ptr->value.wildcard_complement);
			match = ip_address_equal (masked_addr, inet_ipv4_address_get (addr_pair_ptr->network_address));

			break;

		case InetC_Addr_Family_v6:
			/* Mask the given address with the subnet mask	*/
			/* and compare the result against the network	*/
			/* address.										*/
			masked_ipv6_addr = inet_address_mask (addr, addr_pair_ptr->value.prefix_length);
			match = inet_address_equal (masked_ipv6_addr, addr_pair_ptr->network_address);

			/* Free memory allocated to the masked address	*/
			inet_address_destroy (masked_ipv6_addr);

			break;

		default:
			/* If the address family is invalid, then the	*/
			/* addr_pair info is an object group or an		*/
			/* interface name.								*/	
			if (addr_pair_ptr->value.addr_info_ptr->type == IpC_Acl_Ext_Addr_Info_Object_Group)
				{
				/* The Address information is an object group. Invoke the appropriate	*/
				/* function. Args 3, and 4 are protocol and port numbers, that are 		*/
				/* invalid for network objects.											*/	
				match = ip_acl_ext_apply_object (addr_pair_ptr->value.addr_info_ptr->info.object_group_ptr, addr, IpC_Protocol_Unspec, 0, call_count);
				}
			else
				{
				/* The source address has been specified as an interface. This must be	*/
				/* converted into an appropriate address and the same function must be	*/
				/* called again. 														*/
				ip_acl_ext_addr_info_intf_name_resolve (addr_pair_ptr);
				match = ip_acl_ext_apply_wildcard (addr, addr_pair_ptr, call_count);
				}
		
			break;
		}

	/* Return the value of the match variable.				*/
	FRET (match);
	}

static void 
ip_acl_ext_addr_info_intf_name_resolve (IpT_Acl_Ext_Addr_Pair* addr_pair_ptr)
	{
	char*						intf_name;
	IpT_Rte_Module_Data*		iprmd_ptr;
	IpT_Interface_Info*			intf_info_ptr;
	int							intf_index;
	InetT_Address				addr;	
	
	/** This function resolves the interface name present in the address info	**/
	/** of the addr pair structure to an address and sets the fields in the 	**/
	/** addr pair structure appropriately.										**/
	FIN (ip_acl_ext_addr_info_intf_name_resolve (addr_pair_ptr));
	
	intf_name = addr_pair_ptr->value.addr_info_ptr->info.intf_name;
	
	/* IP module data of the current node is required for resolving the name.	*/
	/* PIX is currently supported for v4 addresses only.						*/
	iprmd_ptr = ip_support_module_data_get (op_topo_parent (op_id_self ()));
	inet_rte_is_local_intf_name (addr_pair_ptr->value.addr_info_ptr->info.intf_name,
		iprmd_ptr, &intf_index, &intf_info_ptr, InetC_Addr_Family_v4);

	/* Free the memory taken up by the interface name.	*/
	op_prg_mem_free (addr_pair_ptr->value.addr_info_ptr->info.intf_name);
	
	/* If the interface name has not been successfully resolved, then we will	*/
	/* set this up as an invalid object group.									*/
	if (intf_info_ptr == OPC_NIL)
		{
		addr_pair_ptr->value.addr_info_ptr->type = IpC_Acl_Ext_Addr_Info_Object_Group;
		addr_pair_ptr->value.addr_info_ptr->info.object_group_ptr = OPC_NIL;
		}
	else
		{
		/* Set the address of the interface as the source address.	*/
		addr = inet_rte_intf_addr_get (intf_info_ptr, InetC_Addr_Family_v4);
		addr_pair_ptr->network_address = inet_address_copy (addr);
		
		/* The address has been resolved. The mask/wildcard complement must be set	*/
		/* correctly and the memory taken up by the addr_info structure must be		*/
		/* freed.																	*/
		op_prg_mem_free (addr_pair_ptr->value.addr_info_ptr);
	
		/* Since only the interface is specified, we assume an exact match is required.	*/
		/* The subnet mask will be /32.													*/
		addr_pair_ptr->value.wildcard_complement = IpI_Broadcast_Addr;
		}
	
	FOUT;
	}
	
	
			
static Boolean
ip_acl_ext_apply_protocol (IpT_Acl_Ext_Protocol* protocol_ptr, int protocol, int call_count)
	{
	Boolean match = OPC_TRUE;
	
	/** Check if the given protocol matches the ACL entry.	**/
	/** Handle protocol object groups appropriately.		**/
	FIN (ip_acl_ext_apply_protocol (protocol_ptr, protocol, call_count));
	
	if (protocol_ptr->type == IpC_Acl_Ext_Protocol_Value)
		{
		/* If the protocol is a value, then compare the numbers.	*/
		if ((protocol_ptr->value.protocol > 0) &&
			(protocol_ptr->value.protocol != protocol))
			match = OPC_FALSE;
		}
	else
		{
		/* The protocol structure is an object group. Call the appropriate function.	*/
		/* The address and port fields in the function call can be set to any value.	*/
		/* They will be ignored by the function for a protocol object group.			*/
		match = ip_acl_ext_apply_object (protocol_ptr->value.object_group_ptr, INETC_ADDRESS_INVALID, protocol, 0,  call_count);
		}
	
	FRET (match);
	}


static Boolean
ip_acl_ext_apply_port (IpT_Acl_Ext_Port* port_ptr, int port_value, int protocol, int call_count)
	{
	Boolean 					port_match_found;
	IpT_Acl_Ext_Port_Info*		port_value_detail_ptr;
	int							ith_port;
	
	/** Match the port information of the packet. 			**/
	FIN (ip_acl_ext_apply_port (port_ptr, port_value, protocol, call_count));
	
	/* The port object may be a range of values, or it may be	*/
	/* an object group.											*/
	if (port_ptr->type == IpC_Acl_Ext_Port_Range)
		{
		/* Check the protocol type for a match.		*/
		/* If the protocol-type in the service object is explicitly set to TCP	*/
		/* or UDP, then the protocol field in the packet must match.			*/
		if (((port_ptr->protocol_type == IPC_PIX_ACL_SERVICE_PROTOCOL_TCP) && (protocol != IpC_Protocol_Tcp)) ||
			((port_ptr->protocol_type == IPC_PIX_ACL_SERVICE_PROTOCOL_UDP) && (protocol != IpC_Protocol_Udp)) ||
			((port_ptr->protocol_type == IPC_PIX_ACL_SERVICE_PROTOCOL_TCP_UDP) &&
				(protocol != IpC_Protocol_Tcp) && (protocol != IpC_Protocol_Udp)))
				FRET (OPC_FALSE);
		
		/* If the port object is entry, then we consider it to be a match. This	*/
		/* can happen in the case of extended ACLs where only source (or dest)	*/
		/* ports are specified.													*/
		if (port_ptr->port_array_size == 0)
			FRET (OPC_TRUE);
			
		/* The port object is a range of values. Match the port information	*/
		for (ith_port = 0; ith_port < port_ptr->port_array_size; ith_port ++)
			{				
			port_value_detail_ptr = &((port_ptr->value).port_values_array [ith_port]);
			port_match_found = OPC_FALSE;
		
			/* if port_value or operator is "NOT SET", then it is	*/
			/*	equivalent of that specification to be ignored. 	*/	
			if ((port_value_detail_ptr->opcode == IpC_Acl_Ext_Opcode_None) ||
				(port_value_detail_ptr->port_value == -1))
				{
				port_match_found = OPC_TRUE;
				continue;
				}
		
			/* Switch on the opcode and find a match	*/
			switch (port_value_detail_ptr->opcode)
				{
				case (IpC_Acl_Ext_Opcode_Eq):
					/* If port is not equal then there is no match	*/
					/* continue with the next entry					*/
					if (port_value == port_value_detail_ptr->port_value)
						port_match_found = OPC_TRUE;
			
					break;
			
				case (IpC_Acl_Ext_Opcode_Gt):
					/* If port is less then or equal then there is	*/
					/* no match	continue with the next entry		*/
					if (port_value > port_value_detail_ptr->port_value)
						port_match_found = OPC_TRUE;
			
					break;
			
				case (IpC_Acl_Ext_Opcode_Lt):
					/* If port is greater then or equal then there	*/
					/* is no match continue with the next entry		*/
					if (port_value < port_value_detail_ptr->port_value)
						port_match_found = OPC_TRUE;
			
					break;
			
				case (IpC_Acl_Ext_Opcode_Neq):
					/* If port numbers are equal, then report it as	*/
					/* no match and continue with next entry.		*/
					if (port_value != port_value_detail_ptr->port_value)
						port_match_found = OPC_TRUE;
				
					break;
				
				/* If op_code is invalid then continue with			*/
				/* the next entry									*/	
				default:
					port_match_found = OPC_TRUE;
				}
			/* All port entries must match. If a match has not been found	*/
			/* then we can stop and return failure.							*/
			if (port_match_found == OPC_FALSE)
				break;
			}
		}
	else
		{
		/* The port object is an object group. We must go through all the objects	*/
		/* present in the object group till we find a match. The address field is	*/	
		/* not used for port (service) objects, but the protocol value is used for	*/
		/* matching purposes. This has to be specified correctly.					*/
		port_match_found = ip_acl_ext_apply_object (port_ptr->value.object_group_ptr, INETC_ADDRESS_INVALID, 
			protocol, port_value, call_count);
		}
	FRET (port_match_found);
	}
	
Boolean
ip_acl_ext_apply_object (IpT_Acl_Ext_Object_Group* object_group_ptr, InetT_Address addr, int protocol,
	int port,  int call_count)
	{
	IpT_Acl_Ext_Addr_Pair*	addr_pair_ptr;
	IpT_Acl_Ext_Protocol*	protocol_ptr;
	IpT_Acl_Ext_Port*		port_ptr;
	int						num_elements, element_index;
	Boolean					match;
	
	FIN (ip_acl_ext_apply_object (object_group_ptr, addr, protocol, port, call_count));

	if (LTRACE_PIX_ACTIVE)
		{
		op_prg_odb_print_major ("Applying object", object_group_ptr->name, OPC_NIL);
		}
	
	/* Make sure that object groups are not invoking each other in a loop.	*/
	if (call_count++ == IPC_ACL_OBJECT_GROUP_HIERARCHY_LIMIT)
		{
		ip_nl_acl_object_group_hier_limit_log_write (IPC_ACL_OBJECT_GROUP_HIERARCHY_LIMIT);
		FRET (OPC_FALSE);
		}
	
	/* Go through all the objects in the group and try for a match.	*/
	num_elements = prg_vector_size (object_group_ptr->object_vptr);
	
	for (element_index = 0; element_index < num_elements; element_index++)
		{
		switch (object_group_ptr->type)
			{
			case (IpC_Acl_Ext_Object_Group_Network):
				addr_pair_ptr = (IpT_Acl_Ext_Addr_Pair *) prg_vector_access (object_group_ptr->object_vptr, element_index);
				match = ip_acl_ext_apply_wildcard (addr, addr_pair_ptr, call_count);			
				break;
			
			case (IpC_Acl_Ext_Object_Group_Protocol):
				protocol_ptr = (IpT_Acl_Ext_Protocol *) prg_vector_access (object_group_ptr->object_vptr, element_index);
				match = ip_acl_ext_apply_protocol (protocol_ptr, protocol, call_count);
				break;
			
			case (IpC_Acl_Ext_Object_Group_Service):
				port_ptr = (IpT_Acl_Ext_Port *) prg_vector_access (object_group_ptr->object_vptr, element_index);
				match = ip_acl_ext_apply_port (port_ptr, port, protocol, call_count);
				break;
			}
		
		/* If a match has been found, we need to look no further.	*/
		if (match)
			break;
		}
	
	FRET (match);
	}

static void
ip_acl_ext_addr_pair_destroy (IpT_Acl_Ext_Addr_Pair* addr_pair_ptr)
	{
	/** Frees the memory allocated to the addr_pair structure**/

	FIN (ip_acl_ext_addr_pair_destroy (addr_pair_ptr));

	if (addr_pair_ptr != OPC_NIL)
		{
		/* Destroy the addresses in the structre first			*/
		inet_address_destroy (addr_pair_ptr->network_address);

		/* Now free the memory allocated to the structure itself*/
		op_prg_mem_free (addr_pair_ptr);
		}

	FOUT;
	}
	
/**************************************************************************************************************/
/******************************************** External Functions **********************************************/
/**************************************************************************************************************/

void*		
ip_acl_list_create (char* list_id, int list_size, IpT_Acl_Type acl_type)
	{
	IpT_Acl_List*		acl_list_ptr;
	int					ith_entry;
	
	/* Create and initialize the ACL list data structure */
	FIN (ip_acl_list_create (list_id, list_size, acl_type));

   	/* Allocate memory */
	acl_list_ptr = (IpT_Acl_List *) op_prg_mem_alloc (sizeof (IpT_Acl_List));

	if (list_size > 0)
		{
		/* Set the name of the ACL list */
		acl_list_ptr->acl_list_id = prg_string_copy (list_id);
	
		/* Set the type of list */
		acl_list_ptr->acl_type = acl_type;

		acl_list_ptr->acl_list_size = list_size;
	
		/* Allocate the space for the dynamic array */
		/* that will hold the entries of the ACL	*/
		acl_list_ptr->acl_entry.acl_list_array = (void **) op_prg_mem_alloc (sizeof (void*) * list_size);
	
		/* Initilize each of the entries to NIL.	*/
		for (ith_entry = 0; ith_entry < list_size; ith_entry++)
			{
			acl_list_ptr->acl_entry.acl_list_array [ith_entry] = OPC_NIL;
			}
		}
	
	FRET (acl_list_ptr);
	}

IpT_Acl_Comm_Group*
ip_acl_comm_entry_create ()
	{
	IpT_Acl_Comm_Group*		acl_entry_ptr;
	
	/* Create and initialize this data structure */
	FIN (ip_acl_comm_entry_create ());
	
	/* Allocate memory */
	acl_entry_ptr = (IpT_Acl_Comm_Group*) op_prg_mem_alloc (sizeof (IpT_Acl_Comm_Group));
	
	/* Initialize values */
	acl_entry_ptr->permit 				= OPC_FALSE;
	acl_entry_ptr->num_communities 		= 0;
	acl_entry_ptr->comm_list_type		= IpC_Acl_Comm_Type_Standard;
	
	FRET (acl_entry_ptr);
	}

char*				
ip_acl_comm_num_to_string (BgpT_Community_Number comm_number)
	{
	char*	  	ret_string;
	int		  	temp_as, temp_comm, temp_type;
	char		temp_as_str [254];
	char		temp_comm_str [254];
	
	FIN (ip_acl_comm_num_to_string (int comm_number));
	
	/* If this is a standard community, the AS number will be 16 bits long.	*/
	/* If it is an extended community, the AS portion will be 32 bits long.	*/
	if (IP_ACL_COMM_IS_EXT (comm_number))
		{
		/* Extended communities can have an AS number or an IP address in the admin portion.	*/
		temp_type = IP_ACL_EXT_COMM_TYPE_GET (comm_number);
		temp_as = IP_ACL_EXT_COMM_ADMIN_NUM_GET (comm_number);

		if (IpC_Ext_Comm_Type_IP_Addr == temp_type)
			ip_address_print (temp_as_str, temp_as);
		else
			sprintf (temp_as_str, "%d", temp_as);

		/* The assigned number is 16 bits long for both standard and extended communities.	*/
		temp_comm = IP_ACL_EXT_COMM_ASSGN_NUM_GET (comm_number);

		/* Prepend the string "RT" if this is a route target ext comm.	*/
		sprintf (temp_comm_str, "%s%s:%d", 
			IP_ACL_COMM_IS_RT_EXT (comm_number) ? "RT ":"",
			temp_as_str, temp_comm);
		}
	else
		{
		/* First check if the value is the same as any of the well-known communities.	*/
		switch (comm_number)
			{
			case IPC_COMMUNITY_NO_EXPORT:
				strcpy (temp_comm_str, "NO_EXPORT");
				break;

			case IPC_COMMUNITY_NO_ADVERTISE:
				strcpy (temp_comm_str, "NO_ADVERTISE");
				break;

			case IPC_COMMUNITY_NO_EXPORT_SUBCONFED:
				strcpy (temp_comm_str, "NO_EXPORT_SUBCONFED");
				break;

			case IPC_COMMUNITY_INTERNET:
				strcpy (temp_comm_str, "INTERNET");
				break;

			default:	
			/* Standard communities have a 16 bit AS number.	*/
			temp_as = IP_ACL_STD_COMM_ADMIN_NUM_GET (comm_number);
			sprintf (temp_as_str, "%d", temp_as);

			/* The assigned number is 16 bits long for both standard and extended communities.	*/
			temp_comm = IP_ACL_STD_COMM_ASSGN_NUM_GET (comm_number);
			sprintf (temp_comm_str, "%s:%d", temp_as_str, temp_comm);
			}
		}
	
	ret_string = prg_string_copy (temp_comm_str);

	FRET (ret_string);
	}

PrgT_String_Hash_Table *
Inet_Acl_Table_Create (Objid acl_config_objid, IpT_Acl_Type acl_type, IpT_Rte_Module_Data* iprmd_ptr)
	{
	PrgT_String_Hash_Table*	acl_table_ptr;
	Objid					acl_list_objid;
	Objid					list_config_objid;
	char					list_id [124];
	int						ith_acl_list;
	int						total_acl_lists;
	int						valid_acl_lists = 0;
	IpT_Acl_Comm_Type		comm_list_type;
   
	void*					acl_list_ptr;
	
	/* Read the attributes under "Standard/Extended ACLs" and create */
	/* the hash table that will hold the the ACL entries		*/
	FIN (Inet_Acl_Table_Create (acl_config_objid, acl_type, iprmd_ptr));
	
	/* Loop through all the children of the ACL Configuration Table */
	/* Each child represents a different Access Control List		*/
   	total_acl_lists = op_topo_child_count (acl_config_objid, OPC_OBJTYPE_GENERIC);
	
	if (total_acl_lists > 0)
		{
		/* Create a Hash Table to hold the ACL lists */
		acl_table_ptr = prg_string_hash_table_create (total_acl_lists, IPC_ACL_ID_STR_LEN);
		}
	else
		{
		FRET (OPC_NIL);
		}
	
	for (ith_acl_list = 0; ith_acl_list < total_acl_lists; ith_acl_list++)
		{
		/* Obtain the objid of each Access Control List and its configuration */
		acl_list_objid = op_topo_child (acl_config_objid, OPC_OBJTYPE_GENERIC, ith_acl_list);
		
		switch (acl_type)
			{
			case IpC_Acl_Type_Ext:
			case IpC_Acl_Type_IPv6_Ext:
			case IpC_Acl_Type_Pix_Ext:
				/* Obtain the Configuration and Name for this ACL and 			*/
				/* create the structure that will hold the list configuration 	*/
				op_ima_obj_attr_get (acl_list_objid, "List Name", &list_id);
				op_ima_obj_attr_get (acl_list_objid, "List Configuration", &list_config_objid);
		
				/* Only if the list has a valid name or number will its configuration be read */
				if (strcmp (list_id, "<Not Set>") == 0 || strlen (list_id) > IPC_ACL_ID_STR_LEN)
					{
					/* Need a sim log stating that the list named "list_id" was not accepted */
					continue;
					}
				
				acl_list_ptr = ip_acl_ext_list_construct (list_config_objid, list_id, acl_type, iprmd_ptr);
				break;

			case (IpC_Acl_Type_Pre):
			case (IpC_Acl_Type_IPv6_Pre):
				{
				/* Obtain the Configuration and Name for this ACL and 			*/
				/* create the structure that will hold the list configuration 	*/
				op_ima_obj_attr_get (acl_list_objid, "List Name", &list_id);
				op_ima_obj_attr_get (acl_list_objid, "List Configuration", &list_config_objid);
				
				/* Only if the list has a valid name or number will its configuration be read */
				if (strcmp (list_id, "<Not Set>") == 0 || strlen (list_id) > IPC_ACL_ID_STR_LEN)
					{
					/* Need a sim log stating that the list named "list_id" was not accepted */
					continue;
					}
				
				acl_list_ptr = ip_acl_pre_list_construct (list_config_objid, list_id, acl_type);
				break;
				}
			case (IpC_Acl_Type_AS):
				{
				/* Obtain the Configuration and Name for this ACL and 			*/
				/* create the structure that will hold the list configuration 	*/
				op_ima_obj_attr_get (acl_list_objid, "List Name", &list_id);
				op_ima_obj_attr_get (acl_list_objid, "AS Path Configuration", &list_config_objid);
				
				/* Only if the list has a valid name or number will its configuration be read */
				if (strcmp (list_id, "<Not Set>") == 0 || strlen (list_id) > IPC_ACL_ID_STR_LEN)
					{
					/* Need a sim log stating that the list named "list_id" was not accepted */
					continue;
					}
				
				acl_list_ptr = ip_acl_as_list_construct (list_config_objid, list_id);
				break;
				}
			case (IpC_Acl_Type_Comm):
				{
				/* Obtain the Configuration and Name for this ACL and 			*/
				/* create the structure that will hold the list configuration 	*/
				op_ima_obj_attr_get (acl_list_objid, "Community List Number", &list_id);
				op_ima_obj_attr_get (acl_list_objid, "Community Number Groups", &list_config_objid);
				op_ima_obj_attr_get (acl_list_objid, "Community List Type", &comm_list_type);
				
				/* Only if the list has a valid name or number will its configuration be read */
				if (strcmp (list_id, "<Not Set>") == 0 || strlen (list_id) > IPC_ACL_ID_STR_LEN)
					{
					/* Need a sim log stating that the list named "list_id" was not accepted */
					continue;
					}
				
				acl_list_ptr = ip_acl_comm_list_construct (list_config_objid, list_id, comm_list_type);
				break;
				}
			case (IpC_Acl_Type_Std):
				/* Obtain the Configuration and Name for this ACL and 			*/
				/* create the structure that will hold the list configuration 	*/
				op_ima_obj_attr_get (acl_list_objid, "List Name", &list_id);
				op_ima_obj_attr_get (acl_list_objid, "List Configuration", &list_config_objid);
		
				/* Only if the list has a valid name or number will its configuration be read */
				if (strcmp (list_id, "<Not Set>") == 0 || strlen (list_id) > IPC_ACL_ID_STR_LEN)
					{
					/* Need a sim log stating that the list named "list_id" was not accepted */
					continue;
					}
				
				acl_list_ptr = ip_acl_std_list_construct (list_config_objid, list_id, iprmd_ptr);
				break;

			default:
				{
				/* unsupported ACL type, print sim log */
				break;
				}
			}
		
		/* Make sure the List Configuration was valid */
		if (acl_list_ptr != OPC_NIL)
			{
			/* Enter the list into the acl table */
			prg_string_hash_table_item_insert (acl_table_ptr, list_id, acl_list_ptr, (void **)OPC_NIL);
			valid_acl_lists++;
			}
		}
	
  	/* Make sure there is at least on valid ACL configured for this router */
	if (valid_acl_lists == 0)
		{
		/* NO valid ACLs, destroy the hash table and return OPC_NIL */
		prg_string_hash_table_free (acl_table_ptr);

		FRET (OPC_NIL);
		}
	else
		{
		/* Valid ACLs, return the table that has been createed */
		FRET (acl_table_ptr);
		}
	}


void 
Inet_Acl_Table_Print (IpT_Acl_Table* acl_table, IpT_Acl_Type acl_type, const char* node_name)
	{
	List*				key_lptr;
	IpT_Acl_List*		acl_list_ptr;
	int					ith_key, total_keys;
	char*				curr_key;
	
	FIN (Inet_Acl_Table_Print (acl_table, node_name));
	
	key_lptr = prg_string_hash_table_keys_get (acl_table);
	
	total_keys = op_prg_list_size (key_lptr);
	
	printf ("NODE: %s \n", node_name);
	
 	if (total_keys == 0)
		{
		printf ("<No configured %s ACLs on this node> \n\n\n", acl_type_strs [acl_type]);
		}
	
	/* Sort the keys.	*/
	prg_list_sort (key_lptr, (PrgT_List_Compare_Proc) strcmp);

	for (ith_key = 0; ith_key < total_keys; ith_key++)
		{
		curr_key = (char *) op_prg_list_remove (key_lptr, OPC_LISTPOS_HEAD);
		
		acl_list_ptr = (IpT_Acl_List*) prg_string_hash_table_item_get (acl_table, curr_key);
		
		/* Print out the ACL information, based on the type of ACL */
		switch (acl_type)
			{
			case IpC_Acl_Type_Ext:
			case IpC_Acl_Type_IPv6_Ext:
			case IpC_Acl_Type_Pix_Ext:
				ip_acl_ext_list_print (acl_list_ptr);
				printf (" \n\n");
				break;

			case IpC_Acl_Type_Pre:
			case IpC_Acl_Type_IPv6_Pre:
				ip_acl_pre_list_print (acl_list_ptr);
			   	printf (" \n\n");
				break;

			case IpC_Acl_Type_AS:
				ip_acl_as_list_print (acl_list_ptr);
				printf (" \n\n");
				break;

			case IpC_Acl_Type_Comm:
				ip_acl_comm_list_print (acl_list_ptr);
				printf (" \n\n");
				break;

			case IpC_Acl_Type_Std:
				ip_acl_std_list_print (acl_list_ptr);
				printf (" \n\n");
				break;

			default:
				/* Should not occur.								*/
				printf ("%s\n", curr_key);
				printf ("Error: Invalid ACL type.\n");
				break;
		   }
		op_prg_mem_free (curr_key);
		}
	
	/* Free the memory allocated to the list of keys.			*/
	op_prg_mem_free (key_lptr);

	FOUT;
	}
	

void
Inet_Acl_Ext_Table_Print (IpT_Acl_Table* acl_table, const char* node_name)
	{
	List*				key_lptr;
	IpT_Acl_List*		acl_list_ptr;
	int					ith_key, total_keys;
	char*				curr_key;
	
	FIN (Inet_Acl_Ext_Table_Print (IpT_Acl_Table acl_table));
	
	key_lptr = prg_string_hash_table_keys_get (acl_table);
	
	total_keys = op_prg_list_size (key_lptr);

	printf ("NODE: %s \n", node_name);
	
 	if (total_keys == 0)
		{
		printf ("<No configured Extended ACLs on this node> \n\n\n");
		}
	
	for (ith_key = 0; ith_key < total_keys; ith_key++)
		{
		curr_key = (char *) op_prg_list_remove (key_lptr, OPC_LISTPOS_HEAD);
		
		acl_list_ptr = (IpT_Acl_List*) prg_string_hash_table_item_get (acl_table, curr_key);
		
		ip_acl_ext_list_print (acl_list_ptr);
		printf (" \n\n");
		op_prg_mem_free (curr_key);
		}
	
	op_prg_mem_free (key_lptr);
	
	FOUT;
	}

void
Inet_Acl_Std_Table_Print (IpT_Acl_Table* acl_table, const char* node_name)
	{
	List*				key_lptr;
	IpT_Acl_List*		acl_list_ptr;
	int					ith_key, total_keys;
	char*				curr_key;
	
	FIN (Inet_Acl_Std_Table_Print (IpT_Acl_Table acl_table));
	
	key_lptr = prg_string_hash_table_keys_get (acl_table);
	
	total_keys = op_prg_list_size (key_lptr);

	printf ("NODE: %s \n", node_name);
	
 	if (total_keys == 0)
		{
		printf ("<No configured Standard ACLs on this node> \n\n\n");
		}
	
	for (ith_key = 0; ith_key < total_keys; ith_key++)
		{
		curr_key = (char *) op_prg_list_remove (key_lptr, OPC_LISTPOS_HEAD);
		
		acl_list_ptr = (IpT_Acl_List*) prg_string_hash_table_item_get (acl_table, curr_key);
		
		ip_acl_std_list_print (acl_list_ptr);
		printf (" \n\n");
		op_prg_mem_free (curr_key);
		}

	op_prg_mem_free (key_lptr);
	
	FOUT;
	}

void
Inet_Acl_Pre_Table_Print (IpT_Acl_Table* acl_table, const char* node_name)
	{
	List*				key_lptr;
	IpT_Acl_List*		acl_list_ptr;
	int					ith_key, total_keys;
	char*				curr_key;
	
	FIN (Inet_Acl_Pre_Table_Print (IpT_Acl_Table acl_table));
	
	key_lptr = prg_string_hash_table_keys_get (acl_table);
	
	total_keys = op_prg_list_size (key_lptr);

	printf ("NODE: %s \n", node_name);
	
 	if (total_keys == 0)
		{
		printf ("<No configured Prefix ACLs on this node> \n\n\n");
		}
	
	for (ith_key = 0; ith_key < total_keys; ith_key++)
		{
		curr_key = (char *) op_prg_list_remove (key_lptr, OPC_LISTPOS_HEAD);
		
		acl_list_ptr = (IpT_Acl_List*) prg_string_hash_table_item_get (acl_table, curr_key);
		
		ip_acl_pre_list_print (acl_list_ptr);
		
		printf (" \n\n");

		op_prg_mem_free (curr_key);
		}
	
	op_prg_mem_free (key_lptr);
	
	FOUT;
	}

IpT_Acl_List*
Inet_Acl_Filter_Get (IpT_Rte_Module_Data* iprmd_ptr, char* filter_name,
	OpT_uInt32 filter_types)
	{
	IpT_Acl_List*	acl_list_ptr;

	/** Returns a filter of the specified name configured on a node.	**/
	/** The filter could be a prefix filter, an extended ACL, an AS path**/
	/** list or a community list. The acceptable filter types can be	**/
	/** restricted by the filter_types argument. Each filter type		**/
	/** has a corresponding bit position in this argument value. So		**/
	/** the value passed to this function can be constucted by			**/
	/** peforming a bitwise OR of one or more of IPC_ACL_TYPE_EXT,		**/
	/** IPC_ACL_TYPE_IPv6_EXT, IPC_ACL_TYPE_PRE, IPC_ACL_TYPE_IPV6_PRE,	**/
	/** IPC_ACL_TYPE_AS and IPC_ACL_TYPE_COMM. Set						**/
	/** this argument to IPC_ACL_TYPE_ALL to accept all filter types.	**/

	FIN (Inet_Acl_Filter_Get (iprmd_ptr, filter_name, filter_types));

	/* If extended ACLs is one of the acceptable filter types, look for	*/
	/* an extended ACL with the specified name.							*/
	if (filter_types & IPC_ACL_TYPE_EXT)
		{
		/* Look for an extended ACL with the specified name.			*/
		acl_list_ptr = Inet_Acl_List_Get (iprmd_ptr->acl_ext_table, filter_name);

		/* If we found a matching entry, return it.						*/
		if (OPC_NIL != acl_list_ptr)
			{
			FRET (acl_list_ptr);
			}
		}

	/* If IPv6 extended ACLs is one of the acceptable filter types, look*/
	/* for an IPv6 extended ACL with the specified name.				*/
	if (filter_types & IPC_ACL_TYPE_IPV6_EXT)
		{
		/* Look for an extended ACL with the specified name.			*/
		acl_list_ptr = Inet_Acl_List_Get (iprmd_ptr->acl_ipv6_ext_table, filter_name);

		/* If we found a matching entry, return it.						*/
		if (OPC_NIL != acl_list_ptr)
			{
			FRET (acl_list_ptr);
			}
		}

	/* If Standard ACLs is one of the acceptable filter types, look for	*/
	/* a standard ACL with the specified name.							*/
	if (filter_types & IPC_ACL_TYPE_STD)
		{
		/* Look for a community list with the specified name.			*/
		acl_list_ptr = Inet_Acl_List_Get (iprmd_ptr->acl_std_table, filter_name);

		/* If we found a matching entry, return it.						*/
		if (OPC_NIL != acl_list_ptr)
			{
			FRET (acl_list_ptr);
			}
		}

	/* If extended ACLs under PIX Parameters is one of the types.	*/
	/* look for a PIX type ACL with the specified name.				*/
	if (filter_types & IPC_ACL_TYPE_PIX_EXT)
		{
		acl_list_ptr = Inet_Acl_List_Get (iprmd_ptr->acl_filter_ext_table, filter_name);
		
		if (OPC_NIL != acl_list_ptr)
			{
			FRET (acl_list_ptr);
			}
		}
	

	/* If prefix filters is one of the acceptable filter types, look for*/
	/* a prefix filter with the specified name.							*/
	if (filter_types & IPC_ACL_TYPE_PRE)
		{
		/* Look for a prefix filter with the specified name.			*/
		acl_list_ptr = Inet_Acl_List_Get (iprmd_ptr->acl_pre_table, filter_name);

		/* If we found a matching entry, return it.						*/
		if (OPC_NIL != acl_list_ptr)
			{
			FRET (acl_list_ptr);
			}
		}

	/* If IPv6 prefix filters is one of the acceptable filter types,	*/
	/* look for a prefix filter with the specified name.				*/
	if (filter_types & IPC_ACL_TYPE_IPV6_PRE)
		{
		/* Look for an IPv6 prefix filter with the specified name.		*/
		acl_list_ptr = Inet_Acl_List_Get (iprmd_ptr->acl_ipv6_pre_table, filter_name);

		/* If we found a matching entry, return it.						*/
		if (OPC_NIL != acl_list_ptr)
			{
			FRET (acl_list_ptr);
			}
		}

	/* If AS path lists is one of the acceptable filter types, look for	*/
	/* an AS path list with the specified name.							*/
	if (filter_types & IPC_ACL_TYPE_AS)
		{
		/* Look for an as path list with the specified name.			*/
		acl_list_ptr = Inet_Acl_List_Get (iprmd_ptr->acl_as_path_table, filter_name);

		/* If we found a matching entry, return it.						*/
		if (OPC_NIL != acl_list_ptr)
			{
			FRET (acl_list_ptr);
			}
		}

	/* If Community List is one of the acceptable filter types, look for*/
	/* a community list with the specified name.						*/
	if (filter_types & IPC_ACL_TYPE_COMM)
		{
		/* Look for a community list with the specified name.			*/
		acl_list_ptr = Inet_Acl_List_Get (iprmd_ptr->acl_comm_table, filter_name);

		/* If we found a matching entry, return it.						*/
		if (OPC_NIL != acl_list_ptr)
			{
			FRET (acl_list_ptr);
			}
		}

	/* If Firewall Filter is one of the acceptable filter types, look for*/
	/* a firewall filter with the specified name.						*/
	if (filter_types & IPC_ACL_TYPE_FW_FILTER)
		{
		/* Look for a community list with the specified name.			*/
		acl_list_ptr = Inet_Acl_List_Get (iprmd_ptr->acl_fw_filter_table, filter_name);

		/* If we found a matching entry, return it.						*/
		if (OPC_NIL != acl_list_ptr)
			{
			FRET (acl_list_ptr);
			}
		}

	/* We did not find a matching filter entry. Return NIL.				*/
	FRET (OPC_NIL);
	}

Boolean
Inet_Acl_Apply_Packet (IpT_Rte_Module_Data* iprmd_ptr, IpT_Acl_List* acl_list_ptr, Packet* pkptr,
	InetT_Address* next_hop_ptr, int* out_iface_ptr, IpT_Rte_Table_Lookup* rt_lookup_ptr,
	const char* input_intf_name)
	{
	Boolean					return_value;
	IpT_Pkt_Socket_Info		socket_info;
	Compcode				status;

	/** Apply the given acl to the packet. The ACL could be a	**/
	/** prefix filter or an extended ACL.						**/

	FIN (Inet_Acl_Apply_Packet (iprmd_ptr, acl_list_ptr, pkptr, next_hop_ptr, ...));
	
	status = ip_support_ip_pkt_socket_info_extract (pkptr, &socket_info);
	
	if (status == OPC_COMPCODE_FAILURE)
		{
		/* If the socket information cannot be extracted, then deny the packet.	*/
		return_value = OPC_FALSE;		
		}
	else
		{
		return_value = Inet_Acl_Apply_Socket (iprmd_ptr, acl_list_ptr, &socket_info,
			INETC_ADDRESS_INVALID, next_hop_ptr, out_iface_ptr, rt_lookup_ptr, input_intf_name);
		}

	ip_support_ip_pkt_socket_info_contents_destroy (&socket_info);

	FRET (return_value);
	}

Boolean
Inet_Acl_Apply_Socket (IpT_Rte_Module_Data* iprmd_ptr, IpT_Acl_List* acl_list_ptr,
	IpT_Pkt_Socket_Info* socket_info_ptr, InetT_Address ip_address, InetT_Address* next_hop_ptr,
	int* out_iface_ptr, IpT_Rte_Table_Lookup* rt_lookup_ptr, const char* input_intf_name)
	{
	Boolean		return_value;

	/** Apply the given acl to the socket. The ACL could be a	**/
	/** prefix filter a standard/extended ACL or a firewall		**/
	/** filter. The ip_address argument is used to specify the	**/
	/** address to which a prefix filter/standard ACL must be	**/
	/** applied. This would typically be either the source or	**/
	/** the destination address of the packet. If the address is**/
	/** invalid, the filter will be applied to the source		**/
	/** address of the packet. This argument is ignored for		**/
	/** extended ACLs and prefix filters.						**/

	FIN (Inet_Acl_Apply_Socket (iprmd_ptr, acl_list_ptr, socket_info_ptr, next_hop_ptr, ...));

	/* Call the appropriate function depending on the ACL type.	*/
	switch (acl_list_ptr->acl_type)
		{
		case IpC_Acl_Type_Ext:
		case IpC_Acl_Type_IPv6_Ext:
		case IpC_Acl_Type_Pix_Ext:
			return_value = Inet_Acl_Ext_List_Apply_Socket (acl_list_ptr, socket_info_ptr);
			break;

		case IpC_Acl_Type_Pre:
		case IpC_Acl_Type_IPv6_Pre:
			/* If the IP adress argument is invalid, use the	*/
			/* source address of the packet.					*/
			if (! inet_address_valid (ip_address))
				{
				ip_address = socket_info_ptr->source_address;
				}
			return_value = Inet_Acl_Pre_List_Apply_Address (acl_list_ptr, ip_address);
			break;

		case IpC_Acl_Type_Std:
			/* If the IP adress argument is invalid, use the	*/
			/* source address of the packet.					*/
			if (! inet_address_valid (ip_address))
				{
				ip_address = socket_info_ptr->source_address;
				}
			return_value = Inet_Acl_Std_List_Apply_Address (acl_list_ptr, ip_address);
			break;

		case IpC_Acl_Type_Fw_Filter:
			return_value = Inet_Acl_Fw_Filter_Apply_Socket (iprmd_ptr, acl_list_ptr, socket_info_ptr,
				next_hop_ptr, out_iface_ptr, rt_lookup_ptr, input_intf_name);
			break;

		default:
			/* AS Path Lists and Community lists cannot be		*/
			/* applied to packets. Permit the packet.			*/
			return_value = OPC_TRUE;
			break;
		}
	FRET (return_value);
	}


Boolean
Inet_Acl_Apply_Route (IpT_Acl_List* acl_list_ptr, InetT_Address dest_net,
	InetT_Subnet_Mask smask, IpT_Acl_Pre_Override* override)
	{
	Boolean			is_match;

	/** Check if a route matches the specified ACL. The ACL can	**/
	/** be an extended ACL or a prefix filter.					**/

	FIN (Inet_Acl_Apply_Route (acl_list_ptr, dest_net, smask, overide));

	/* If the ACL is NIL, return true.							*/
	if (OPC_NIL == acl_list_ptr)
		{
		FRET (OPC_TRUE);
		}

	/* Call the appropriate function depending on the ACL type	*/
	switch (acl_list_ptr->acl_type)
		{
		case IpC_Acl_Type_Ext:
		case IpC_Acl_Type_IPv6_Ext:
			is_match = Inet_Acl_Ext_List_Apply_Route (acl_list_ptr, dest_net, smask);
			break;

		case IpC_Acl_Type_Pre:
		case IpC_Acl_Type_IPv6_Pre:
			is_match = Inet_Acl_Pre_List_Apply_Route (acl_list_ptr, dest_net, smask, override);
			break;

		case IpC_Acl_Type_Std:
			is_match = Inet_Acl_Std_List_Apply_Route (acl_list_ptr, dest_net);
			break;

		default:
			/* Invalid ACL type.	*/
			is_match = OPC_FALSE;
			break;
		}

	FRET (is_match);
	}

Boolean				
Inet_Acl_Ext_Apply_Route (IpT_Acl_Table* acl_table, char* acl_label, InetT_Address dest_net, InetT_Subnet_Mask smask)
	{
	IpT_Acl_List*		acl_list_ptr;
	Boolean				ret_value;
	
	/** Check if a route matches the specified Extended ACL.	**/
	/** The Extended ACL must be specified by name. If a handle	**/
	/** to the prefix filter is directly available, use the		**/
	/** Inet_Acl_Ext_List_Apply_Route function.					**/

	FIN (Inet_Acl_Ext_Apply_Route (acl_table,acl_label, dest_net, smask));
	
	/* If there is no ACL configuration, PERMIT the route */
	if ((acl_table == OPC_NIL) || (acl_label == OPC_NIL))
		{
		FRET (OPC_TRUE);
		}
	
	/* Obtain the ACL list with the appropriate label */
	acl_list_ptr = (IpT_Acl_List *) prg_string_hash_table_item_get (acl_table, acl_label);
	
	/* If there is no ACL with the given label, PERMIT the route */
	if (acl_list_ptr == OPC_NIL)
		{
		/* NOTE: Shouldn't occur with active attribute 	*/
		ipnl_acl_invalid_label_for_route (IpC_Acl_Type_Ext, acl_label);
		FRET (OPC_TRUE);
		}

	/* Call the function that will actually apply the ACL list.			*/
	ret_value = Inet_Acl_Ext_List_Apply_Route (acl_list_ptr, dest_net, smask);

	/* Return the value returned by the above function.					*/
	FRET (ret_value);
	}

Boolean
Inet_Acl_Ext_List_Apply_Route (IpT_Acl_List* acl_list_ptr, InetT_Address dest_net,
	InetT_Subnet_Mask smask)
	{
	IpT_Acl_Ext_Entry*	curr_entry_ptr;
	int					ith_entry;
	Boolean				ret_value = OPC_FALSE; /* An implicit DENY ALL at the end of every ACL */

	/** Check if the route matches the given Extended ACL. A handle to	**/
	/** the Extended ACL is required to use this function. If only the	**/
	/** name is available, use the Inet_Acl_Ext_Apply_Route wrapper.	**/

	/** Apply the ACL list, entry by entry, until there is a match 		**/
	/** If there is a match return the action associated with the match **/
	/** NOTE: If there is no match in the list, the route is denied.	**/

	FIN (Inet_Acl_Ext_List_Apply_Route (acl_list_ptr, dest_net, smask));

	for (ith_entry = 0; ith_entry < acl_list_ptr->acl_list_size; ith_entry++)
		{
		/* Obtain the ith_entry from the array */
		curr_entry_ptr = (IpT_Acl_Ext_Entry*) acl_list_ptr->acl_entry.acl_list_array [ith_entry];
		
		/* This signifies there are no more valid entries in the ACL list */
		if (curr_entry_ptr == OPC_NIL)
			{
			break;
			}
		
		/* Cisco's behavior is to match the destination network against	*/
		/* the source address/wild card and the subnet mask against the	*/
		/* destination address/wild card.								*/
		if ((ip_acl_ext_apply_wildcard (dest_net, curr_entry_ptr->source_pair_ptr, 0) == OPC_TRUE) &&
			(ip_acl_ext_apply_wildcard (inet_address_from_ipv4_address_create (ip_smask_from_inet_smask_create (smask)),
				curr_entry_ptr->dest_pair_ptr, 0) == OPC_TRUE))
			{
			ret_value = curr_entry_ptr->action;
			break;
			}
		}
	
	/* Either all entries have run with no match or a match has been found */
	/* Either return the value of the match, or DENY the packet as default */
	FRET (ret_value);
	}

Boolean				
Inet_Acl_Std_Apply_Route (IpT_Acl_Table* acl_table, char* acl_label, InetT_Address dest_net)
	{
	IpT_Acl_List*		acl_list_ptr;
	Boolean				ret_value;
	
	/** Check if a route matches the specified Standard ACL.	**/
	/** The Standard ACL must be specified by name. If a handle	**/
	/** to the standard ACL is directly available, use the		**/
	/** Inet_Acl_Std_List_Apply_Route function.					**/

	FIN (Inet_Acl_Std_Apply_Route (acl_table,acl_label, dest_net));
	
	/* If there is no ACL configuration, PERMIT the route */
	if ((acl_table == OPC_NIL) || (acl_label == OPC_NIL))
		{
		FRET (OPC_TRUE);
		}
	
	/* Obtain the ACL list with the appropriate label */
	acl_list_ptr = (IpT_Acl_List *) prg_string_hash_table_item_get (acl_table, acl_label);
	
	/* If there is no ACL with the given label, PERMIT the route */
	if (acl_list_ptr == OPC_NIL)
		{
		/* NOTE: Shouldn't occur with active attribute 	*/
		ipnl_acl_invalid_label_for_route (IpC_Acl_Type_Std, acl_label);
		FRET (OPC_TRUE);
		}

	/* Call the function that will actually apply the ACL list.			*/
	ret_value = Inet_Acl_Std_List_Apply_Route (acl_list_ptr, dest_net);

	/* Return the value returned by the above function.					*/
	FRET (ret_value);
	}

Boolean
Inet_Acl_Std_List_Apply_Route (IpT_Acl_List* acl_list_ptr, InetT_Address dest_net)
	{
	IpT_Acl_Std_Entry*	curr_entry_ptr;
	int					ith_entry;
	Boolean				ret_value = OPC_FALSE; /* An implicit DENY ALL at the end of every ACL */

	/** Check if the route matches the given Standard ACL. A handle to	**/
	/** the Standard ACL is required to use this function. If only the	**/
	/** name is available, use the Inet_Acl_Ext_Apply_Route wrapper.	**/

	/** Apply the ACL list, entry by entry, until there is a match 		**/
	/** If there is a match return the action associated with the match **/
	/** NOTE: If there is no match in the list, the route is denied.	**/

	FIN (Inet_Acl_Std_List_Apply_Route (acl_list_ptr, dest_net));

	for (ith_entry = 0; ith_entry < acl_list_ptr->acl_list_size; ith_entry++)
		{
		/* Obtain the ith_entry from the array */
		curr_entry_ptr = (IpT_Acl_Std_Entry*) acl_list_ptr->acl_entry.acl_list_array [ith_entry];
		
		/* This signifies there are no more valid entries in the ACL list */
		if (curr_entry_ptr == OPC_NIL)
			{
			break;
			}
		
		/* Check if the destination address matches the specified		*/
		/* address wildcard pair.										*/
		if (ip_acl_ext_apply_wildcard (dest_net, &(curr_entry_ptr->addr_pair), 0))
			{
			ret_value = curr_entry_ptr->action;
			break;
			}
		}
	
	/* Either all entries have run with no match or a match has been found */
	/* Either return the value of the match, or DENY the packet as default */
	FRET (ret_value);
	}

Boolean
Inet_Acl_Pre_List_Apply_Packet (IpT_Acl_List* prefix_filter_ptr, Packet* ip_dgram_ptr)
	{
	IpT_Dgram_Fields*		ip_dgram_fields_ptr;
	Compcode				status;
	Boolean					is_match;

	/** Apply the specified prefix filter to an IP datagram. To **/
	/** apply a prefix filter to a packet, make sure that the	**/
	/** source address of the packet matches the prefix filter. **/
	/** Use a /32 subnet mask for matching purposes.			**/

	FIN (Inet_Acl_Pre_List_Apply_Packet (prefix_filter_ptr, pkptr));

	/* We need to apply the prefix filter to the source address	*/
	/* of the packet. Get a handle to the IP header structure.	*/
	status = op_pk_nfd_access (ip_dgram_ptr, "fields", &ip_dgram_fields_ptr);

	/* If there was an error in extracting this information,	*/
	/* accept the packet.										*/
	if (OPC_COMPCODE_FAILURE == status)
		{
		is_match = OPC_TRUE;
		}
	else
		{
		/* Apply the prefix list to the source address.			*/
		is_match = Inet_Acl_Pre_List_Apply_Address (prefix_filter_ptr, ip_dgram_fields_ptr->src_addr);
		}

	/* Return whether or not the packet matched.				*/
	FRET (is_match);
	}

Boolean
Inet_Acl_Pre_List_Apply_Address (IpT_Acl_List* prefix_filter_ptr, InetT_Address ip_address)
	{
	Boolean					is_match;
	IpT_Acl_Pre_Override	override;

	/** Apply the specified prefix filter to an IP datagram  socket **/
	/** information. To apply a prefix filter to a packet, ensure	**/
	/** that the source address of the packet matches the prefix 	**/
	/** filter. Use an invalid subnet mask for matching purposes.	**/

	FIN (Inet_Acl_Pre_List_Apply_Address (prefix_filter_ptr, ip_address));

	/* Call the function that will apply the prefix filter to	*/
	/* the source address of the packet. Set the subnet mask	*/
	/* to invalid.												*/
	is_match = Inet_Acl_Pre_List_Apply_Route (prefix_filter_ptr,
		ip_address, INETC_SMASK_INVALID, &override);

	/* Return whether or not the packet matched.				*/
	FRET (is_match);
	}

Boolean
Inet_Acl_Pre_Apply_Route (IpT_Acl_Table* acl_table, char* acl_label, InetT_Address addr,
 												InetT_Subnet_Mask mask, IpT_Acl_Pre_Override* override)
	{
	IpT_Acl_List*			acl_list_ptr;
	Boolean					ret_value;

	/** Check if a route matches the specified Prefix Filter.	**/
	/** The prefix filter must be specified by name. If a handle**/
	/** to the prefix filter is directly available, use the		**/
	/** Inet_Acl_Pre_List_Apply_Route function.					**/

	FIN (Inet_Acl_Pre_Apply_Route (acl_table, acl_label, addr, mask, override));
	
	/* If there is no ACL configuration, PERMIT the route */
	if (acl_table == OPC_NIL || acl_label == OPC_NIL)
		{
		FRET (OPC_TRUE);
		}
	
	/* Obtain the ACL list with the appropriate label */
	acl_list_ptr = (IpT_Acl_List *) prg_string_hash_table_item_get (acl_table, acl_label);
	
	/* If there is no ACL with the given label, PERMIT the route */
	if (acl_list_ptr == OPC_NIL)
		{
		/* NOTE: Shouldn't occur with active attribute 	*/
		ipnl_acl_invalid_label_for_route (IpC_Acl_Type_Pre, acl_label);
		FRET (OPC_TRUE);
		}
	
	/* Call the function that will actually apply the ACL list.			*/
	ret_value = Inet_Acl_Pre_List_Apply_Route (acl_list_ptr, addr, mask, override);

	/* Return the result.												*/
	FRET (ret_value);
	}

Boolean
Inet_Acl_Pre_List_Apply_Route (IpT_Acl_List* acl_list_ptr, InetT_Address addr,
 	InetT_Subnet_Mask mask, IpT_Acl_Pre_Override* override)
	{
	int						ith_entry;
	int						mask_length;
	IpT_Acl_Pre_Entry*		curr_entry_ptr;
	InetT_Subnet_Mask		entry_mask;
	Boolean					ret_value = OPC_FALSE; /* An implicit DENY ALL at the end of every ACL */
	InetT_Address			masked_addr;

	/** Check if a route matches the given prefix fitler. A handle to	**/
	/** the prefix filter is required to use this function. If only the	**/
	/** name is available, use the Inet_Acl_Pre_Apply_Route wrapper.	**/

	/* Apply the ACL list, entry by entry, until there is a match 		*/
	/* If there is a match return the action associated with the match 	*/
	/* NOTE: If there is no match in the list, the route is denied.		*/

	FIN (Inet_Acl_Pre_List_Apply_Route (prefix_filter_list, addr, mask, override));

	for (ith_entry = 0; ith_entry < acl_list_ptr->acl_list_size; ith_entry++)
		{
		/* Obtain the ith_entry from the array */
		curr_entry_ptr = (IpT_Acl_Pre_Entry*) acl_list_ptr->acl_entry.acl_list_array [ith_entry];
		
		/* This signifies there are no more valid entries in the ACL list */
		if (curr_entry_ptr == OPC_NIL)
			{
			break;
			}
		
		/* Create a subnet mask from the length of the current entry */
		entry_mask = inet_smask_from_length_create (curr_entry_ptr->net_length);

		/* Compare the given address and subnet mask with the current entry in the Prefix List 	*/
		/* The prefixes must match and the subnet mask must fall within the bounds of the entry	*/
		/* NOTE: There is a special 'any' condition in which the entry will match with all 		*/
		/* addresses. This is handled with a network length of zero.							*/
		masked_addr = inet_address_mask (addr,entry_mask);

		if (inet_address_equal (masked_addr, curr_entry_ptr->network))
			{
			inet_address_destroy (masked_addr);

			/* Only if the prefixes match do we check for a match against mask length */
			mask_length = inet_smask_length_count (mask);
			
			/* First check to see if the subnet mask entered in invalid */
			/* This can occur when filtering classful routing protocols */
			/* that don't send a subnet mask with routing updates.		*/
			/* In this case the mask is assumed a match.				*/
			if (! inet_smask_valid (mask))
				{
				*override = curr_entry_ptr->override;
				FRET (curr_entry_ptr->action);
				}

			/* We have a valid subnet mask. Make sure that it falls		*/
			/* within the ge and le values specified.					*/
			if ((mask_length >= curr_entry_ptr->ge_value) && (mask_length <= curr_entry_ptr->le_value))
				{
				/* Set the override and return the action of the matching entry */
				*override = curr_entry_ptr->override;
				FRET (curr_entry_ptr->action);
				}
			}
		else
			{
			inet_address_destroy (masked_addr);
			/* This entry is not a match, try the next entry */
			continue;
			}	
		}
	
	/* Either all entries have run with no match or a match has been found */
	/* Either return the value of the match, or DENY the packet as default */
	FRET (ret_value);
	}

Boolean
Ip_Acl_List_Comm_Apply_List (IpT_Acl_List* acl_list_ptr, List* comm_list, Boolean exact)
	{
	int						ith_entry;
	int						jth_array_comm, kth_list_comm;
	int						lth_comm;
	int						comm_list_size;
	BgpT_Community_Number	curr_array_comm;
	BgpT_Community_Number*	curr_list_comm_ptr;
	IpT_Acl_Comm_Group*		curr_entry_ptr;
	Boolean					match = OPC_TRUE;
	Boolean					ret_value = OPC_FALSE; /* An implicit DENY ALL at the end of every ACL */
	Boolean					error = OPC_FALSE;
	
	IpT_Acl_Comm_Type		curr_list_type;
	char					comm_str [256] = "";
	char*					curr_list_str;

	/** Check if a given route matches the specified community list. A		**/
	/** handle to the community list itself is required to use this function**/
	/** If only the list name is available, use Inet_Acl_Comm_Apply_List	**/

	FIN (Ip_Acl_List_Comm_Apply_List (acl_list_ptr, comm_list, exact));

	/* Obtain the size of the community list passed in */
	comm_list_size = op_prg_list_size (comm_list);
	
	/* Must determine if this is a Standard or Expanded Community List 	*/
	/* Use the first entry in the Community List to determine this.		*/
	curr_entry_ptr = (IpT_Acl_Comm_Group*) acl_list_ptr->acl_entry.acl_list_array [0];
	curr_list_type = curr_entry_ptr->comm_list_type;
	
	/* Expanded community lists can be matched against regular expressions  */
	/* must create a string representation of the community list of network */
	if ((curr_list_type == IpC_Acl_Comm_Type_Expanded) && comm_list_size > 0)
		{
		for (lth_comm = 0; lth_comm < comm_list_size; lth_comm++)
			{
			curr_list_comm_ptr = (BgpT_Community_Number *) op_prg_list_access (comm_list, lth_comm);
			curr_list_str = ip_acl_comm_num_to_string (*curr_list_comm_ptr);
			strcat (comm_str, curr_list_str);
			op_prg_mem_free (curr_list_str);
			}

		/* Remove the trailing space character from the string			*/
		comm_str [strlen (comm_str) - 1] = '\0';
		}
		
	/* Apply the ACL list, entry by entry, until there is a match 		*/
	/* If there is a match return the action associated with the match 	*/
	/* NOTE: If there is no match in the list, the route is denied.		*/
	for (ith_entry = 0; ith_entry < acl_list_ptr->acl_list_size; ith_entry++)
		{
		/* Obtain the ith_entry from the array */
		curr_entry_ptr = (IpT_Acl_Comm_Group*) acl_list_ptr->acl_entry.acl_list_array [ith_entry];
		
		/* This signifies there are no more valid entries in the ACL list */
		if (curr_entry_ptr == OPC_NIL)
			{
			break;
			}
		
		/* Must compare the Communities in list provided against the Community ACL 	*/
		/* For every element in the Community ACL, check it against the list of 	*/
		/* communities provided to see if the element is included					*/
		/* Initialize the match flag to be true to indicate that if the current		*/
		/* group does not have any entrties, it will be considered a match.			*/
		for (jth_array_comm = 0; (jth_array_comm < curr_entry_ptr->num_communities); jth_array_comm++)
			{
			/*****************************************************************************/
			/** There are two types of Community Lists supported: Standard and Expanded **/
			/** Standard - each entry in the community array is an actual community 	**/
			/**			   and is matched each community associated with the network	**/
			/** Expanded - each entry in the community array is treated as a regular	**/
			/** 		   expression and is matched against the string representation	**/
			/**			   of the list of communities associated with the network.		**/
			/*****************************************************************************/
			
			if (curr_list_type == IpC_Acl_Comm_Type_Expanded)
				{
				match = prg_string_regexp_match (comm_str, curr_entry_ptr->comm_str_array [jth_array_comm],
					0, OPC_NIL, OPC_NIL);

				}
			else
				{
				/* Initialize match flag to false. It will be set to true	*/
		 		/* only if the current community number is present in the 	*/
				/* community list of the route.								*/
				match = OPC_FALSE;

				curr_array_comm = ip_acl_comm_number_create (curr_entry_ptr->comm_str_array [jth_array_comm], &error);
				
				/* If the current element in the community list is not a valid community list, skip the element */
				if (error)
					continue;
				
				/* Traverse list to search for match to current community list element */
				for (kth_list_comm = 0; kth_list_comm < comm_list_size; kth_list_comm++)
					{
					curr_list_comm_ptr = (BgpT_Community_Number *) op_prg_list_access (comm_list, kth_list_comm);
				
					/* If a match is found, or the list contains the 'internet' keyword */
					if ((curr_array_comm == *curr_list_comm_ptr) || (curr_array_comm == IPC_COMMUNITY_INTERNET))
						{
						match = OPC_TRUE;
						break;
						}
					}
				}

			/* The given route list will be considered to have matched		*/
			/* a community group only if it matches every single community	*/
			/* in the group. So if the community list did not match the		*/
			/* current community, break out of the loop. 					*/
			if (OPC_FALSE == match)
				{
				break;
				}
			}

		/* All of the communities for this entry have been tested 			*/
		/* If it is a match, return true or false, depending on the permit	*/
		/* flag of this group.												*/
		if (match == OPC_TRUE)
			{
			/* If the match must be exact compare the size of the 		*/
			/* community array and the size of the list of communities.	*/								 
			if (!exact || (curr_entry_ptr->num_communities == comm_list_size))
				{
				ret_value = curr_entry_ptr->permit;
				FRET (ret_value);
				}
			}
		}
	
	/* Either all entries have run with no match or a match has been found */
	/* Either return the value of the match, or DENY the packet as default */
	FRET (OPC_FALSE);
	}

Boolean				
Ip_Acl_As_Apply_Path (IpT_Acl_Table* acl_table, char* acl_label, List* as_list)
	{
	IpT_Acl_List*			acl_list_ptr;
	Boolean					ret_value;
	
	/** Check if a given route matches an AS path list specified by name	**/
	/** If a handle to the AS list itself is available, use the				**/
	/** Ip_Acl_List_As_Apply_Path function.									**/

	FIN (Ip_Acl_As_Apply_Path (IpT_Acl_Table* acl_table, char* acl_label, List* as_list));
	
	/* If there is no ACL configuration, PERMIT the route */
	if (acl_table == OPC_NIL || acl_label == OPC_NIL)
		{
		FRET (OPC_TRUE);
		}
	
	/* Obtain the ACL list with the appropriate label */
	acl_list_ptr = (IpT_Acl_List *) prg_string_hash_table_item_get (acl_table, acl_label);
	
	/* If there is no ACL with the given label, PERMIT the route */
	if (acl_list_ptr == OPC_NIL)
		{
		/* NOTE: Shouldn't occur with active attribute 	*/
		ipnl_acl_invalid_label_for_route (IpC_Acl_Type_AS, acl_label);
		FRET (OPC_TRUE);
		}

	/* Call the function that will apply the AS path list.		*/
	ret_value = Ip_Acl_List_As_Apply_Path (acl_list_ptr, as_list);

	FRET (ret_value);
	}

Boolean
Ip_Acl_List_As_Apply_Path (IpT_Acl_List* acl_list_ptr, List* as_list)
	{
	int						ith_entry, jth_path_index;
	int						as_list_size = op_prg_list_size (as_list);
	int*					curr_path_ptr;
	IpT_Acl_AS_Path_Term*	curr_entry_ptr;
	Boolean					ret_value = OPC_FALSE; /* An implicit DENY ALL at the end of every ACL */
	char					as_path_str [256];
	char*					as_path_str_end;
	char					trace_msg0 [128];
	char					trace_msg1 [128];

	/** Check if a given route matches an AS path list. A handle to the	**/
	/** AS Path list is required to use this function. If only the name	**/
	/** of the AS Path is available, use Ip_Acl_As_Apply_Path.			**/

	FIN (Ip_Acl_List_As_Apply_Path (acl_list_ptr, as_list));

	/* Apply the ACL list, entry by entry, until there is a match 		*/
	/* If there is a match return the action associated with the match 	*/
	/* NOTE: If there is no match in the list, the route is denied.		*/
	for (ith_entry = 0; ith_entry < acl_list_ptr->acl_list_size; ith_entry++)
		{
		/* Obtain the ith_entry from the array */
		curr_entry_ptr = (IpT_Acl_AS_Path_Term *) acl_list_ptr->acl_entry.acl_list_array [ith_entry];
		
		/* This signifies there are no more valid entries in the ACL list */
		if (curr_entry_ptr == OPC_NIL)
			{
			break;
			}
		
		/* Convert the as path list of the route to a string and match	*/
		/* the string against the specified regular expression.			*/

		/* Initialize the as_path_str variable to a null string.		*/
		*as_path_str = '\0';

		/* The variable as_path_str_end always points to the end of		*/
		/* as_path_str.													*/
		as_path_str_end = as_path_str;

		for (jth_path_index = 0; jth_path_index < as_list_size; jth_path_index++)
			{
			curr_path_ptr = (int *) op_prg_list_access (as_list, jth_path_index);
			
			/* Place a comma between path entries */
			if (jth_path_index != as_list_size - 1)
				{
				as_path_str_end += sprintf (as_path_str_end, "%d,", *curr_path_ptr);
				}
			else
				{
				as_path_str_end += sprintf (as_path_str_end, "%d", *curr_path_ptr);
				}
			}

		/* Perform regular expression matching on as path string and match expression 		*/
		/* If a match occurs return the action associated w/ this entry in the AS Path list */
		if (prg_string_regexp_match (as_path_str, curr_entry_ptr->match_expression,
				0, OPC_NIL, OPC_NIL) == OPC_TRUE)
			{
			if (op_prg_odb_ltrace_active ("as_regexp"))
				{
				sprintf (trace_msg0, "The path string \"%s\" matched the regular",  as_path_str);
				sprintf (trace_msg1, "expression \"%s\".", ip_acl_regexp_standard_to_cisco_convert
					(curr_entry_ptr->match_expression));
				op_prg_odb_print_minor (trace_msg0, trace_msg1, OPC_NIL);
				}
			ret_value = curr_entry_ptr->action;
			break;
			}
		if (op_prg_odb_ltrace_active ("as_regexp"))
			{
			sprintf (trace_msg0, "The path string \"%s\" did not match the regular",  as_path_str);
			sprintf (trace_msg1, "expression \"%s\".", ip_acl_regexp_standard_to_cisco_convert
				(curr_entry_ptr->match_expression));
			op_prg_odb_print_minor (trace_msg0, trace_msg1, OPC_NIL);
			}
		}
	
	/* Either all entries have run with no match or a match has been found */
	/* Either return the value of the match, or DENY the packet as default */
	FRET (ret_value);
	}
		
IpT_Acl_Filter_Info*
Inet_Acl_Filter_Read (struct IpT_Rte_Module_Data* iprmd_ptr,
	Objid rte_filter_objid, IpT_Acl_Filter_Info* rtr_info_ptr)
	{
	char			   			in_pre_filter [128] 	= "None";
	char						out_pre_filter [128] 	= "None";
	IpT_Acl_Filter_Info* 		filter_info = OPC_NIL;	
	Objid						rte_filters_child_objid;
	
	/* This function will read the filter configuration for an interface*/
	/* If no route filters have been configured in the given attributes	*/
	/* represented by the given Objid, then the attributes in the given	*/
	/* structure will be used by default, if configured.				*/
	FIN (Inet_Acl_Filter_Read ());
	
	/* If the rte_filter_objid is invalid, assume that no filters are	*/
	/* configured. 														*/
	if (OPC_OBJID_INVALID == rte_filter_objid)
		{
		strcpy (out_pre_filter, "None");
		strcpy (in_pre_filter, "None");
		}
	else
		{
		/* Obtain the objid of the route filters */
		rte_filters_child_objid = op_topo_child (rte_filter_objid, OPC_OBJTYPE_GENERIC, 0);
	
		/* Read the Filter settings one-by-one */
		op_ima_obj_attr_get (rte_filters_child_objid, "Send Filter", &out_pre_filter);
		op_ima_obj_attr_get (rte_filters_child_objid, "Receive Filter", &in_pre_filter);
		}
	
	/* Allocate the filter info only if required i.e. if the Filter	*/
	/* info has been configured or if the router info_ptr has		*/
	/* filter info available										*/
	if ((strcmp (out_pre_filter, "None") != 0) ||
		(strcmp (in_pre_filter, "None") != 0))
		{
		/* Allocate memory for the structure to hold filter names	*/
		filter_info = (IpT_Acl_Filter_Info *) op_prg_mem_alloc (sizeof (IpT_Acl_Filter_Info));
		}
	else if ((rtr_info_ptr != OPC_NIL) &&
			  ((rtr_info_ptr->pre_filter_out != OPC_NIL) ||
			  (rtr_info_ptr->pre_filter_in != OPC_NIL)))
		{
		/* Allocate memory for the structure to hold filter names	*/
		filter_info = (IpT_Acl_Filter_Info *) op_prg_mem_alloc (sizeof (IpT_Acl_Filter_Info));
		}
	
	/* Return Nil if the filter info is not configured				*/
	if (filter_info == OPC_NIL)
		FRET (OPC_NIL);
	
	
	/* Check each filter to see if it has been configured or left to default of None */
	/* Check the Send Prefix Filter */
	if (strcmp (out_pre_filter, "None") != 0)
		{
		filter_info->pre_filter_out = Inet_Acl_Filter_Get (iprmd_ptr, out_pre_filter,
			IPC_ACL_TYPE_EXT | IPC_ACL_TYPE_PIX_EXT | IPC_ACL_TYPE_PRE | IPC_ACL_TYPE_STD | IPC_ACL_TYPE_FW_FILTER);
		}
	else
		{
		/* If the local filter isn't configured, check the router wide filter */
		if (rtr_info_ptr == OPC_NIL || rtr_info_ptr->pre_filter_out == OPC_NIL)
			filter_info->pre_filter_out = OPC_NIL;
		else 
			filter_info->pre_filter_out = rtr_info_ptr->pre_filter_out;
		}
	
	/* Check the Receive Prefix Filter */
	if (strcmp (in_pre_filter, "None") != 0)
		{
		filter_info->pre_filter_in = Inet_Acl_Filter_Get (iprmd_ptr, in_pre_filter,
			IPC_ACL_TYPE_EXT | IPC_ACL_TYPE_PIX_EXT | IPC_ACL_TYPE_PRE | IPC_ACL_TYPE_STD | IPC_ACL_TYPE_FW_FILTER);
		}
	else
		{
		/* If the local filter isn't configured, check the router wide filter */
		if (rtr_info_ptr == OPC_NIL || rtr_info_ptr->pre_filter_in == OPC_NIL)
			filter_info->pre_filter_in = OPC_NIL;
		else 
			filter_info->pre_filter_in = rtr_info_ptr->pre_filter_in;
		}
	
	FRET (filter_info);
	}


IpT_Acl_Result
Inet_Acl_Ext_Apply_Packet_Core (IpT_Acl_Table* acl_table, char* acl_label, Packet* pkt_ptr)
	{
	IpT_Acl_List*				acl_list_ptr;
	IpT_Acl_Result				ret_value;
	
	/** Check if a packet matches the specified Extended ACL.	**/
	/** The Extended ACL must be specified by name. If a handle	**/
	/** to the prefix filter is directly available, use the		**/
	/** Inet_Acl_Ext_List_Apply_Packet function.				**/

	/* Apply the ACL with label "acl_label" to the packet 	*/
	/* Return TRUE if the packet is permitted and FALSE if	*/
	/* it should be dropped									*/
	FIN (Inet_Acl_Ext_Apply_Packet_Core (acl_table, acl_label, pkt_ptr));
	
	/* If there is no ACL configuration, PERMIT	*/
	if ((acl_table == OPC_NIL) || (acl_label == OPC_NIL) || (pkt_ptr == OPC_NIL))
		FRET (IpC_Acl_Result_Permit);
	
	/* Obtain the ACL list with the appropriate label 		*/
	acl_list_ptr = (IpT_Acl_List *) prg_string_hash_table_item_get (acl_table, acl_label);
	
	/* If there is no ACL with the given label,				*/
	/* then PERMIT the packet 								*/
	if (acl_list_ptr == OPC_NIL)
		FRET (IpC_Acl_Result_Permit);
	
	/* Now call the function that will actually apply the	*/
	/* ACL.													*/
	ret_value = Inet_Acl_Ext_List_Apply_Packet_Core (acl_list_ptr, pkt_ptr);

	FRET (ret_value);
	}


IpT_Acl_Result
Inet_Acl_Ext_List_Apply_Packet_Core (IpT_Acl_List* acl_list_ptr, Packet* pkt_ptr)
	{
	IpT_Acl_Result	ret_value;
	IpT_Pkt_Socket_Info			pkt_socket_info; 

	/** Check if the packet matches the given Extended ACL. A handle to	**/
	/** the Extended ACL is required to use this function. If only the	**/
	/** name is available, use the Inet_Acl_Ext_Apply_Packet wrapper.	**/
	FIN (Inet_Acl_Ext_List_Apply_Packet_Core (acl_list_ptr, pkt_ptr));
	
	/* Get the content of the Field called "fields" in		*/
	/* the IP-Datagram in order to get the tos, protocol,	*/
	/* the destination and source address.					*/
	/* If not able to extract socket information Deny		*/
	if (ip_support_ip_pkt_socket_info_extract (pkt_ptr, &pkt_socket_info) == OPC_COMPCODE_FAILURE)
		{
		ret_value = IpC_Acl_Result_Deny;
		}
	else
		{
		ret_value = Inet_Acl_Ext_List_Apply_Socket_Core (acl_list_ptr, &pkt_socket_info);
		}

	ip_support_ip_pkt_socket_info_contents_destroy (&pkt_socket_info);

	FRET (ret_value);
	}
	
	
IpT_Acl_Result
Inet_Acl_Ext_List_Apply_Socket_Core (IpT_Acl_List* acl_list_ptr, IpT_Pkt_Socket_Info* socket_info_ptr)
	{
	IpT_Acl_Ext_Entry*			curr_entry_ptr;
	int							ith_entry;
	IpT_Acl_Result				ret_value 			= IpC_Acl_Result_NoMatch; 
	int							packet_tos			= OPC_INT_INVALID;
	int							protocol			= OPC_INT_INVALID;
	InetT_Address				dest_address;
	InetT_Address				source_address;
	int							source_port			= OPC_INT_INVALID;
	int							dest_port			= OPC_INT_INVALID;
	
	/** Check if the given socket information matches an extended ACL.	**/	
	FIN (Inet_Acl_Ext_List_Apply_Socket_Core (extended_acl_list, socket_info_ptr));	

	/* Set local variables to pieces of information extracted 	*/
	/* from the socket information input.						*/
	packet_tos 		= socket_info_ptr->packet_tos; 
	protocol		= socket_info_ptr->protocol;	
	source_address 	= socket_info_ptr->source_address;
	dest_address	= socket_info_ptr->dest_address;
	source_port		= socket_info_ptr->source_port;
	dest_port		= socket_info_ptr->dest_port;
	
	/* Apply the ACL list, entry by entry, until there is	*/
	/* a match. If there is a match return False to drop	*/
	/* the packet. NOTE: If there is no match in the list,	*/
	/* the packet is permitted								*/
	for (ith_entry = 0; ith_entry < acl_list_ptr->acl_list_size; ith_entry++)
		{
		/* Obtain the ith_entry from the array */
		curr_entry_ptr = (IpT_Acl_Ext_Entry*) acl_list_ptr->acl_entry.acl_list_array [ith_entry];
		
		/* This signifies there are no more valid entries	*/
		/* in the ACL list 									*/
		if (curr_entry_ptr == OPC_NIL)
			break;
				
		/* Compare the destination network and subnet mask	*/
		/* with the ACL entry 								*/
		if (ip_acl_ext_apply_wildcard (source_address, curr_entry_ptr->source_pair_ptr, 0) == OPC_TRUE &&
			ip_acl_ext_apply_wildcard (dest_address, curr_entry_ptr->dest_pair_ptr, 0) == OPC_TRUE)
			{
			
			/* If IP Tos is specified and does not match	*/
			/* then continue with the next entry			*/
			if ((curr_entry_ptr->ip_tos != OmsC_Qm_IP_Tos_Unspecified) &&
				(!IP_TOS_COMPONENT_MATCH (packet_tos, curr_entry_ptr->ip_tos)))
				continue;
	
			/* If IP Prec is specified and does not match	*/
			/* then continue with the next entry			*/
			if ((curr_entry_ptr->ip_prec != OmsC_Qm_Prec_Unspecified) &&
				(!IP_PREC_COMPONENT_MATCH (packet_tos, curr_entry_ptr->ip_prec)))
				continue;
	
			/* If DSCP is specified and does not match		*/
			/* then continue with the next entry			*/
			if ((curr_entry_ptr->dscp != OmsC_Qm_Dscp_Unspecified) &&
				(curr_entry_ptr->dscp != packet_tos))
				continue;
	
			/* If protocol does not match continue with		*/
			/* the next entry								*/
			if (ip_acl_ext_apply_protocol (&(curr_entry_ptr->protocol), protocol, 0) == OPC_FALSE)
				continue;

			/* For normal IP extended ACLs, implement the	*/
			/* algorithm that takes into account the 		*/
			/* fragments keyword.							*/
			if (IpC_Acl_Type_Pix_Ext != acl_list_ptr->acl_type)
				{
				Boolean			acl_line_l3_only;
				/* The reference for the following algorithm is a Cisco	*/
				/* whitepaper on ACLs and IP fragments (Doc ID 8014).	*/
				
				/* If there is no port matching done, then this is ACL	*/
				/* line is L3 only.										*/ 		
				acl_line_l3_only = ((curr_entry_ptr->source_port.port_array_size == 0) &&
									(curr_entry_ptr->dest_port.port_array_size == 0));	

				/* At this point, the L3 information in the ACL line has matched.	*/
				if (socket_info_ptr->non_initial_frag)
					{
					if (acl_line_l3_only)
						{
						ret_value = (curr_entry_ptr->action) ? IpC_Acl_Result_Permit : IpC_Acl_Result_Deny ;	
						break;
						}
					else
						{
						/* The ACL line contains both L3 and L4 info. If the action	*/
						/* is a permit, then we consider it a match.				*/
						if (OPC_TRUE == curr_entry_ptr->action)
							{
							ret_value = IpC_Acl_Result_Permit;
							break;
							}
						else
							{
							/* The packet got denied based on L3 info. But there may	*/
							/* have been something in the L4 that would have passed it.	*/
							/* Since we do not have access to packet's L4 info, we are	*/
							/* conservative and do not deny. Go to the next line.		*/
							continue;
							}
						} /* End if ACL contains L3/L4 info	*/
					} /* End if packet is a non-initial fragment	*/
				else
					{
					/* Either the packet is not a fragment or it is the first fragment.	*/
					/* In either case, we have the port information.					*/
					if (acl_line_l3_only)
						{
						/* This is an ACL line that contains L3 information only. */
						if (curr_entry_ptr->fragments)
							{
							/* ACL lines with fragment keyword must not be executed on	*/
							/* initial or non-fragments. Go to next line of ACL.		*/
							continue;
							}
						else
							{
							/* No fragments keyword. ACL action can be taken.	*/
							ret_value = (curr_entry_ptr->action) ? IpC_Acl_Result_Permit : IpC_Acl_Result_Deny;
							break;
							}
						}
					else
						{
						/* Both ACL and packet contain L4 information. Take action if 	*/
						/* there is a match.											*/
						if ((ip_acl_ext_apply_port (&(curr_entry_ptr->source_port), source_port, protocol, 0) == OPC_FALSE)||
							(ip_acl_ext_apply_port (&(curr_entry_ptr->dest_port), dest_port, protocol, 0) == OPC_FALSE))
							continue;
						else
							{
							ret_value = (curr_entry_ptr->action) ? IpC_Acl_Result_Permit : IpC_Acl_Result_Deny ;
							break;
							}
						}
					} /* End if initial or non-fragment	*/
				} /* End if IOS IP extended ACLs	*/
			/* For PIX ACLs, we just test the port information.	*/
			else
				{
				/* If Port is defined the match the port info		*/
				/* All entries in port configuration should match 	*/
				/* Service objects use protocol value in addition 	*/
				/* to the port value, for matching purposes.		*/
				if ((ip_acl_ext_apply_port (&(curr_entry_ptr->source_port), source_port, protocol, 0) == OPC_FALSE)||
					(ip_acl_ext_apply_port (&(curr_entry_ptr->dest_port), dest_port, protocol, 0) == OPC_FALSE))
					continue;

				/* A match has been found. Get the action on	*/
				/* this ACL. If action is deny then the packet	*/
				/* should be dropped							*/
				ret_value = (curr_entry_ptr->action) ? IpC_Acl_Result_Permit : IpC_Acl_Result_Deny ;
				break;
				}
			}
		}
	
	/* Either all entries have run with no match or			*/
	/* a match has been found. Either return the value		*/
	/* of the match, or deny the packet as default 			*/
	FRET (ret_value);
	}

IpT_Acl_Result
Inet_Acl_Firewall_Rules_Apply_Packet (List* extended_acl_lptr, Packet* pkptr, IpT_Acl_List **match_acl_ptr)
	{
	IpT_Acl_Result				ret_value = IpC_Acl_Result_NoMatch;
	IpT_Acl_List* 				extended_acl_list_ptr;
	int							list_size, list_index;

	/* In CheckPoint there is not implicit Deny at the end 
	 * Return:  Permit, Deny, NoMatch. 
	 * Set "match_acl_ptr" to matched ACL */
	FIN (Inet_Acl_CheckPoint_List_Apply_Packet (extended_acl_list, pkptr));

	*match_acl_ptr = OPC_NIL;
	
	/* If the list is empty traffic Permitted by default */
	if (!extended_acl_lptr)
		FRET (IpC_Acl_Result_Permit);
	
	list_size = prg_list_size (extended_acl_lptr);
	for (list_index = 0; list_index < list_size; list_index++)
		{
		extended_acl_list_ptr = (IpT_Acl_List *) prg_list_access (extended_acl_lptr, list_index);
		
		/* Only PIX ACLs are allowed - Should have been taken care by 
		 * Active Attribute handler */
		if (extended_acl_list_ptr->acl_type != IpC_Acl_Type_Pix_Ext)
			continue;

		ret_value = Inet_Acl_Ext_List_Apply_Packet_Core (extended_acl_list_ptr, pkptr);
		
		if (ret_value != IpC_Acl_Result_NoMatch)
			{
			*match_acl_ptr = extended_acl_list_ptr;
			FRET (ret_value);
			}
		}
	
	FRET (ret_value);
	}


Boolean				
Inet_Acl_Std_Apply_Packet (IpT_Acl_Table* acl_table, char* acl_label, Packet* pkt_ptr)
	{
	IpT_Acl_List*				acl_list_ptr;
	Boolean						ret_value;
	
	/** Check if a packet matches the specified Standard ACL.	**/
	/** The Standard ACL must be specified by name. If a handle	**/
	/** to the standard ACL is directly available, use the		**/
	/** Inet_Acl_Std_List_Apply_Packet function.				**/

	/* Apply the ACL with label "acl_label" to the packet 	*/
	/* Return TRUE if the packet is permitted and FALSE if	*/
	/* it should be dropped									*/

	FIN (Inet_Acl_Std_Apply_Packet (acl_table, acl_label, pkt_ptr));
	
	/* If there is no ACL configuration, PERMIT the packet	*/
	if ((acl_table == OPC_NIL) || (acl_label == OPC_NIL) || (pkt_ptr == OPC_NIL))
		FRET (OPC_TRUE);
	
	/* Obtain the ACL list with the appropriate label 		*/
	acl_list_ptr = (IpT_Acl_List *) prg_string_hash_table_item_get (acl_table, acl_label);
	
	/* If there is no ACL with the given label,				*/
	/* then PERMIT the packet 								*/
	if (acl_list_ptr == OPC_NIL)
		FRET (OPC_TRUE);
	
	/* Now call the function that will actually apply the	*/
	/* ACL.													*/
	ret_value = Inet_Acl_Std_List_Apply_Packet (acl_list_ptr, pkt_ptr);

	FRET (ret_value);
	}


Boolean
Inet_Acl_Std_List_Apply_Packet (IpT_Acl_List* acl_list_ptr, Packet* pkt_ptr)
	{
	Boolean					is_match;
	IpT_Dgram_Fields*		ip_dgram_fields_ptr;
	Compcode				status;

	/** Check if the packet matches the given Standard ACL. A handle to	**/
	/** the Extended ACL is required to use this function. If only the	**/
	/** name is available, use the Inet_Acl_Ext_Apply_Packet wrapper.	**/

	/** Apply the specified ACL to the packet. Return TRUE if the		**/
	/** packet is permitted and FALSE if it should be dropped			**/

	FIN (Inet_Acl_Std_List_Apply_Packet (acl_list_ptr, pkt_ptr));
	
	/* We need to apply the prefix filter to the source address	*/
	/* of the packet. Get a handle to the IP header structure.	*/
	status = op_pk_nfd_access (pkt_ptr, "fields", &ip_dgram_fields_ptr);

	/* If there was an error in extracting this information, return		*/
	/* false.															*/
	if (status == OPC_COMPCODE_FAILURE)
		{
		is_match = OPC_FALSE;
		}
	else
		{
		is_match = Inet_Acl_Std_List_Apply_Address (acl_list_ptr, ip_dgram_fields_ptr->src_addr);
		}

	FRET (is_match);
	}

Boolean
Inet_Acl_Std_List_Apply_Address (IpT_Acl_List* acl_list_ptr, InetT_Address ip_address)
	{
	IpT_Acl_Std_Entry*			curr_entry_ptr;
	int							ith_entry;
	Boolean						ret_value 			= OPC_FALSE; /* An implicit Deny ALL at the end of every ACL */
	
	/** Check if the given address matches a standard ACL.	**/	
	FIN (Inet_Acl_Std_List_Apply_Address (extended_acl_list, ip_address));	

	/* Apply the ACL list, entry by entry, until there is	*/
	/* a match. If there is a match return False to drop	*/
	/* the packet. NOTE: If there is no match in the list,	*/
	/* the packet is permitted								*/
	for (ith_entry = 0; ith_entry < acl_list_ptr->acl_list_size; ith_entry++)
		{
		/* Obtain the ith_entry from the array */
		curr_entry_ptr = (IpT_Acl_Std_Entry*) acl_list_ptr->acl_entry.acl_list_array [ith_entry];
		
		/* This signifies there are no more valid entries	*/
		/* in the ACL list 									*/
		if (curr_entry_ptr == OPC_NIL)
			break;
				
		/* Check if the source address of the packet matches*/
		/* the ACL.											*/
		if (ip_acl_ext_apply_wildcard (ip_address, &(curr_entry_ptr->addr_pair), 0))
			{
			/* A match has been found. Get the action on	*/
			/* this ACL. If action is deny then the packet	*/
			/* should be dropped							*/
			ret_value = curr_entry_ptr->action;
			break;
			}
		}
	
	/* Either all entries have run with no match or			*/
	/* a match has been found. Either return the value		*/
	/* of the match, or deny the packet as default 			*/
	FRET (ret_value);
	}

Boolean
Inet_Acl_Fw_Filter_Apply_Socket (IpT_Rte_Module_Data* iprmd_ptr, IpT_Acl_List* acl_list_ptr,
	IpT_Pkt_Socket_Info* socket_info_ptr, InetT_Address* next_hop_ptr, int* out_iface_ptr,
	IpT_Rte_Table_Lookup* rt_lookup_ptr, const char* input_intf_name)
	{
	Boolean					ret_value;

	/** Pass a given packet through a firewall filter.		**/

	FIN (Inet_Acl_Fw_Filter_Apply_Socket (iprmd_ptr, acl_list_ptr, socket_info_ptr, next_hop_ptr));

	/* TODO: Change route map code so that it accepts the	*/
	/* socket information.									*/
	/* Call the function that will apply the filter to the	*/
	/* packet.												*/
	ret_value = Ip_Rte_Map_Packet_Apply (iprmd_ptr,
		acl_list_ptr->acl_list_id, socket_info_ptr->orig_pkptr,
		ip_rte_support_packet_match, ip_rte_support_packet_alter,
		next_hop_ptr, out_iface_ptr, rt_lookup_ptr, 
		input_intf_name);

	FRET (ret_value);
	}

IpT_Acl_Table*
ip_acl_fw_filter_table_create (IpT_Rte_Module_Data* iprmd_ptr)
	{
	IpT_Acl_Table*		fw_filter_acl_table;
	PrgT_List*			fw_filter_name_lptr;
	int					i, num_fw_filters;
	char*				ith_fw_filter_name;
	IpT_Acl_List*		ith_fw_filter_acl;
	IpT_Rte_Map_Table*	fw_filter_rte_map_table;

	/** Create a firewall filter ACL table from the firewall**/
	/** filter route map table.								**/

	FIN (ip_acl_fw_filter_table_create (fw_filter_rte_map_table));

	/* Get a handle to the firewall filter route map table.	*/
	fw_filter_rte_map_table = iprmd_ptr->firewall_filter_table;

	/* If the fw_filter_rte_map_table is empty, return NIL	*/
	if (OPC_NIL == fw_filter_rte_map_table)
		{
		FRET (OPC_NIL);
		}

	/* Get the list of keys.								*/
	fw_filter_name_lptr = prg_string_hash_table_keys_get (fw_filter_rte_map_table);

	/* Get the number of firewall filters.					*/
	num_fw_filters = prg_list_size (fw_filter_name_lptr);

	/* Create an ACL table big enough to hold all of them	*/
	fw_filter_acl_table = prg_string_hash_table_create (num_fw_filters, IPC_ACL_ID_STR_LEN);

	/* Loop through each firewall filter route map and move	*/
	/* it to the acl table.									*/
	for (i = 0; i < num_fw_filters; i++)
		{
		/* Get the name of the ith firewall filter.			*/
		ith_fw_filter_name = (char*) prg_list_remove (fw_filter_name_lptr, OPC_LISTPOS_HEAD);

		/* Allocated memory to hold the ACL entry.			*/
		ith_fw_filter_acl = (IpT_Acl_List*) op_prg_mem_alloc (sizeof (IpT_Acl_List));

		/* Set the ACL type.								*/
		ith_fw_filter_acl->acl_type = IpC_Acl_Type_Fw_Filter;

		/* Store the firewall filter name.					*/
		ith_fw_filter_acl->acl_list_id = ith_fw_filter_name;

		/* Store a handle to the route map itself.			*/
		ith_fw_filter_acl->acl_entry.firewall_filter =
			Ip_Rte_Map_From_Label_Get (fw_filter_rte_map_table, ith_fw_filter_name);

		/* Set the number of entries to 1. It will not be	*/
		/* used.											*/
		ith_fw_filter_acl->acl_list_size = 1;

		/* Add the entry to the hash table.					*/
		prg_string_hash_table_item_insert (fw_filter_acl_table,
			ith_fw_filter_name, ith_fw_filter_acl, PRGC_NIL);
		}

	/* The filter list would now be empty. Free the			*/
	/* memory allocated to the container.					*/
	prg_mem_free (fw_filter_name_lptr);

	FRET (fw_filter_acl_table);
	}


Boolean
Inet_Acl_Std_Apply_Address (IpT_Acl_List* acl_list_ptr, InetT_Address dest_net, 
	IpT_Address* ip_addr_ptr, IpT_Address* mask_ptr)
	{
	IpT_Acl_Std_Entry*	curr_entry_ptr;
	int					ith_entry;
	Boolean				ret_value = OPC_FALSE; /* An implicit DENY ALL at the end of every ACL */

	/** This function checks whether the destination address is permitted.	**/
	/** If the destination is permitted, it also returns the address and 	**/
	/** the mask in the ACL that permits it.								**/
	FIN (Inet_Acl_Std_Apply_Address (<args>));
		
	for (ith_entry = 0; ith_entry < acl_list_ptr->acl_list_size; ith_entry++)
		{
		/* Obtain the ith_entry from the array */
		curr_entry_ptr = (IpT_Acl_Std_Entry*) acl_list_ptr->acl_entry.acl_list_array [ith_entry];
		
		/* This signifies there are no more valid entries in the ACL list */
		if (curr_entry_ptr == OPC_NIL)
			{
			break;
			}
		
		/* Check if the destination address matches the specified		*/
		/* address wildcard pair.										*/
		if (ip_acl_ext_apply_wildcard (dest_net, &(curr_entry_ptr->addr_pair), 0))
			{
			ret_value = curr_entry_ptr->action;
			
			*ip_addr_ptr 	= curr_entry_ptr->addr_pair.network_address.address.ipv4_addr;
			*mask_ptr 		= curr_entry_ptr->addr_pair.value.wildcard_complement;
			break;
			}
		}
	
	/* Either all entries have run with no match or a match has been found */
	/* Either return the value of the match, or DENY the packet as default */
	FRET (ret_value);
	}

OpT_uInt64 
ip_acl_comm_number_from_string_create (const char* comm_str, Boolean is_rt_ext_comm, Boolean* error_ptr)
	{
	char		*admin_num_str, *assigned_num_str, *community_number_str, *colon_char_ptr;
	IpT_Address	ip_addr;
	int			temp_type;
	OpT_uInt64	temp_comm, comm_number, temp_admin_num, temp_assigned_num;
	Boolean		admin_num_created = OPC_FALSE;

	/** Creates a 64 bit community number from an <AS/IP-ADDR>:<NUM> format.	**/
	/** Can be used to create route-target extended communities as well as 		**/
	/** standard 32 bit communities. In OPNET, 32 bit standard communities are 	**/
	/** also stored in 64 bit integers for efficiency purposes. They are 		**/
	/** distinguished by placing all 1's in the first 32 bits.					**/
	FIN (ip_acl_comm_number_from_string_create ());
		
	*error_ptr = OPC_FALSE;
	
	/* This function is used to parse communities/RTs in the colon notation only.	*/
	if (strchr (comm_str, ':') == OPC_NIL)
		*error_ptr = OPC_TRUE;
	else
		{
		/* Make a copy to work with.	*/
		community_number_str = prg_string_copy (comm_str);

		colon_char_ptr = strchr (community_number_str, ':');

		/* Split the string into two strings.	*/
		*colon_char_ptr = '\0';

		admin_num_str = community_number_str;
		assigned_num_str = colon_char_ptr + 1;
		
		/* The global (admin portion) may be an IP address only	*/
		/* for extended communities.							*/
		if (is_rt_ext_comm)
			{
			if (strchr (admin_num_str, '.'))
				{
				ip_addr = ip_address_create (admin_num_str);
	
				if (ip_address_equal (ip_addr, IPC_ADDR_INVALID) == OPC_FALSE)
					{
					/* Admin number is an IP address. */
					temp_type = IpC_Ext_Comm_Type_IP_Addr;
					temp_admin_num = (OpT_uInt64) ip_addr;
					admin_num_created = OPC_TRUE;
					}
				}
			}

		/* If the admin number is not an IP address, then it must be an AS number.	*/
		if (!admin_num_created)
			{
			/* Admin field is an AS number.	*/
			temp_type =	IpC_Ext_Comm_Type_AS_Num;
			temp_admin_num = (OpT_uInt64) oms_string_to_int (admin_num_str, 0 /* min admin number */, INT_MAX, error_ptr);

			/* If this is not an extended community, then the first field	*/
			/* should be of only 16 bits (<= 65535).						*/

			if ((OPC_FALSE == *error_ptr) && (!is_rt_ext_comm) && (IPC_MAX_AS_NUMBER < temp_admin_num))
				*error_ptr = OPC_TRUE;
			}

		temp_assigned_num = (OpT_uInt64) oms_string_to_int (assigned_num_str, 0, IPC_MAX_AS_NUMBER, error_ptr);

		/* Build the 64 bit community number only if there are no errors.	*/
		if (OPC_FALSE == *error_ptr)
			{
			comm_number = 0;
			
			if (is_rt_ext_comm)
				{
				/* Reference : 	draft-ietf-idr-bgp-ext-communities-07.txt	*/

				/* first octet 	- 0x01 (IP address) / 0x02 (AS number)		*/
				temp_comm  = temp_type;
				comm_number |= temp_comm << 56;

				/* Second octet - 0x02 for route targets, 0x00 otherwise.	*/
				comm_number |= RT_EXT_COMM_FLAG_64BIT;

				/* next four octets - IP address / AS number				*/
				temp_comm = temp_admin_num << 16;
				comm_number |= temp_comm;

				/* next two octets - assigned number						*/
				comm_number |= temp_assigned_num;
				}
			else
				{
				/* Standard communities - first 32 bits are 0,							*/
				/* next 16 bits are AS number, and the last 16 are community number.	*/
				comm_number = ((temp_admin_num << 16) | temp_assigned_num);
				}
			}

		op_prg_mem_free (community_number_str);
		}

	FRET (comm_number);
	}

void
ip_acl_bgp_comm_list_print (BgpT_Community_List* comm_list_ptr)
	{
	int				ith_comm, ith_group;
	const char*		permit_str;
	char*			comm_str;
	
	FIN (ip_acl_bgp_comm_list_print ());

	for (ith_group = 0; ith_group < comm_list_ptr->num_groups; ith_group++)
		{
		permit_str = (comm_list_ptr->group_array [ith_group].permit) ? "Permit" : "Deny";
		printf ("Group %d - %s : ", ith_group, permit_str);

		for (ith_comm = 0; ith_comm < comm_list_ptr->group_array [ith_group].num_communities; ith_comm++)
			{
			comm_str = ip_acl_comm_num_to_string (comm_list_ptr->group_array [ith_group].communities_array [ith_comm]);
			printf ("%s", comm_str);
			op_prg_mem_free (comm_str);
			if (ith_comm < comm_list_ptr->group_array [ith_group].num_communities - 1)
				printf (", ");
			else
				printf ("\n\n");
			}
		}
	FOUT;
	}

	
