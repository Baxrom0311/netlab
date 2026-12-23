/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/ip/ip_support.ex.c (75086 bytes, 2014 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* ip_support.ex.c: 				*/
/* IP support package.				*/

/****************************************/
/*     Copyright (c) 1987-2008		*/
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

/* ---- (SECTION_INC) Include Directives ---- */

#include <opnet.h>
#include <nato.h>
#include <ip_rte_v4.h>
#include <ip_rte_support.h>
#include <prg_string_hash_funcs.h>
#include <oms_tan.h>
#include <ip_support.h>
#include <string.h>
#include <stdlib.h>
#include <oms_pr.h>
#include <oms_string_support.h>
#include <oms_log_support.h>

#define	IPC_VER_PREFER_ATTR_IPV4			1

/* All the memory allocation is done from this package.	*/
/* The pooled memory handle for PVX Matching Info is	*/
/* defined and used within this file.					*/
Pmohandle			pvx_match_info_pmh;

/* ---- (SECTION_SGV) Static Global Variables		  ----- */
/* Hash table used to do the mapping between node objid		*/
/* and the module data structure pointer of the node.		*/

static PrgT_String_Hash_Table* ip_module_data_htable_ptr;

static int						num_ip_nodes;

/* A global flag used to indicate if there is atleast a single dual MSFC device in	*/
/* the network. An efficiency technique used to avoid checking MSFC status for each	*/
/* node.																			*/
static Boolean IpI_Dual_Msfc_Devices_Exist = OPC_FALSE;


/* Maximum length of the string representation of Objid		*/
/* 20 chars should cover even 64 bit values.				*/
#define IPC_MAX_OBJID_STR_LEN	20

/* --- (SECTION_LP) Local functions	---	*/
static void
ip_support_module_data_htable_init (void);

static void
ip_support_policy_action_info_dealloc (IpT_Policy_Action_Info* policy_action_info_ptr);

static IpT_Policy_Action_Info*
ip_support_policy_action_info_copy (IpT_Policy_Action_Info* from_policy_action_info_ptr);

static IpT_Policy_Action_Info*
ip_support_policy_action_info_alloc ();

static void
ip_support_invalid_demand_log_write (Objid demand_objid, const char* reason_str);

static void 
ip_support_invalid_actual_addr_demand_log_write (Objid demand_objid, const char* src_dest, const char* addr);

static void
ip_support_demand_v6_ll_endpoint_log_write (Objid demand_objid, const char* src_dest_str);

/* ---- (SECTION_ECP) Externally Callable Procedures ---- */

DLLEXPORT char*
inet_address_to_nodename (const InetT_Address ip_address, char* node_name)
	{
	Objid							node_id;
	
	/** Uses a hash table maintained to retrun the host name	**/
	/** corresponding to the supplied IP address string.		**/
	FIN (inet_address_to_nodename (ip_addr_str));

	/* Get the objid of the node corresponding to this address	*/
	node_id = inet_support_node_id_from_ip_address_get (ip_address);

	if (node_id == OPC_OBJID_INVALID)
		{
		strcpy (node_name, "Unknown") ;
		}
	else
		{
		/* Get the name of that node.								*/
		op_ima_obj_attr_get (node_id, "name", node_name);
		}

	FRET (node_name);
	}


DLLEXPORT void
inet_address_to_hname (InetT_Address ip_address, char* hname)
	{
	Objid						node_objid;

	/** This function is called to obtain the name of the node	**/
	/** that has an IP interface whose address is the same as	**/
	/** one passed in as the first argument.					**/
	FIN (inet_address_to_hname (ip_address, hname));

	/* Get the object ID of the node object that contains the	*/
	/* IP interface denoted by this IP address. Recall that		*/
	/* this association (of IP address to containing node		*/
	/* object ID) is created when the IP model registers the IP	*/
	/* addresses of local interfaces during the execution of	*/
	/* the auto addressing phase.								*/
	node_objid = inet_support_node_id_from_ip_address_get (ip_address);

	/* If the lookup failed, copy in an appropriate string	*/
	/* and return.											*/
	if (node_objid == OPC_OBJID_INVALID)
		{
		/* Check if this address is a specially constructed address.	*/
		/* For example, an IPv4 mapped IPv6 address has an IPv4 		*/
		/* address embedded in the IPv6 address. In that case, use the	*/
		/* embedded address to get the node name.						*/
		if (inet_address_is_ipv4_mapped (&ip_address))
			{
			InetT_Address ipv4_addr;
			ipv4_addr = inet_ipv4_addr_from_ipv4_mapped_addr_get (&ip_address);
			node_objid = inet_support_node_id_from_ip_address_get (ipv4_addr);
			}
		}

	if (node_objid == OPC_OBJID_INVALID)
		{
		strcpy (hname, "INVALID IP ADDR");
		}
	else
		{
		/* Create a string with the hierarchical name of the node	*/
		/* object denoted by the object ID obtained in the previous	*/
		/* step.													*/
		oms_tan_hname_get (node_objid, hname);
		}
	FOUT;
	}


DLLEXPORT InetT_Address
inet_support_address_from_node_id_get (Objid node_objid, InetT_Addr_Family addr_family)
	{
	IpT_Rte_Module_Data *ip_module_data_ptr;
	InetT_Address		ip_address;
	
	/** Given a node object ID, this function returns the IP 	**/
	/** address on that node.									**/
	/** Primary Loopback addresses are returned for routers and **/
	/** multi-hommed nodes. The first or only interface address **/
	/** is returned for other nodes.							**/		
	FIN (inet_support_address_from_node_id_get (node_objid, addr_family));

	/* Obtain handle to IP interface table information */
	ip_module_data_ptr = ip_support_module_data_get (node_objid);
	
	if (ip_module_data_ptr == OPC_NIL)
		{
		/* Non-IP node. Return INETC_ADDRESS_INVALID			*/
		ip_address = INETC_ADDRESS_INVALID;
		}
	else
		{
		/* Find out the address version requested.			*/
		ip_address = inet_rte_first_loopback_intf_addr_get (ip_module_data_ptr, addr_family);
		}

	FRET (ip_address);
	}

DLLEXPORT void
ip_support_ip_address_and_mask_from_interface_name_get (IpT_Rte_Module_Data* iprmd_ptr, const char* intf_name,
								IpT_Address* intf_addr_ptr, IpT_Address* intf_mask_ptr)
	{
	IpT_Interface_Info* ip_iface_elem_ptr = OPC_NIL;
    int                 intf_table_size, intf_index;

	/** Function to get the interface address from the interface name **/
    FIN (ip_support_ip_address_from_interface_name_get (iprmd_ptr));

	/* Initialize the return values									*/
	*intf_addr_ptr = IPC_ADDR_INVALID;    
    *intf_addr_ptr = IPC_ADDR_INVALID;

	/* Find the size of the interface table							*/      
	intf_table_size = ip_rte_num_interfaces_get (iprmd_ptr);
 
	/* Loop through the interfaces and get the interface address	*/
	/* that corresponds to the specified interface name				*/
	for (intf_index = 0; intf_index < intf_table_size; intf_index ++)
    	{
        ip_iface_elem_ptr = ip_rte_intf_tbl_access (iprmd_ptr, intf_index);

        if (strcmp (ip_rte_intf_name_get (ip_iface_elem_ptr), intf_name) == 0)
           	{
			*intf_addr_ptr = ip_address_copy (ip_iface_elem_ptr->addr_range_ptr->address);
			*intf_mask_ptr = ip_address_copy (ip_iface_elem_ptr->addr_range_ptr->subnet_mask);

			break;
           	}
		}

	/* If we are here then we did not find an interface. Return 	*/
	/* IPC_ADDR_INVALID												*/ 

	FOUT;		
	}

DLLEXPORT void
inet_support_ip_address_and_mask_from_interface_name_get (struct IpT_Rte_Module_Data *iprmd_ptr, const char* intf_name,
                                InetT_Address* intf_addr_ptr, InetT_Subnet_Mask* intf_mask_ptr)
	{
	IpT_Interface_Info* ip_iface_elem_ptr = OPC_NIL;
    int                 intf_table_size, intf_index;

	/** Function to get the interface address from the interface name **/
    FIN (ip_support_ip_address_from_interface_name_get (iprmd_ptr));

	/* Find the size of the interface table							*/      
	intf_table_size = ip_rte_num_interfaces_get (iprmd_ptr);
 
	/* Loop through the interfaces and get the interface address	*/
	/* that corresponds to the specified interface name				*/
	for (intf_index = 0; intf_index < intf_table_size; intf_index ++)
    	{
        ip_iface_elem_ptr = ip_rte_intf_tbl_access (iprmd_ptr, intf_index);

        if (strcmp (ip_rte_intf_name_get (ip_iface_elem_ptr), intf_name) == 0)
           	{
			*intf_addr_ptr = inet_rte_v4intf_addr_get (ip_iface_elem_ptr);
			*intf_mask_ptr = inet_rte_v4intf_mask_get (ip_iface_elem_ptr);

			FOUT;
           	}
		}

	/* We did not find the correct interface return invalid			*/
	*intf_addr_ptr = INETC_ADDRESS_INVALID;

	FOUT;		
	}


/** IP-ATM/FR QoS Characteristics Matching ****/

DLLEXPORT IpT_Qos_Matching_Info*
ip_characteristic_match_info_create (void)
	{
	IpT_Qos_Matching_Info*			pvx_matching_info_ptr;
	
	/**	Creates information element used to find connections to 	**/
	/**	match so that the IP datagram can be transmitted over it.	**/
 	FIN (ip_characteristic_match_info_create (pkptr));

	/* Define pooled memory category for PVX Matching info			*/
	pvx_match_info_pmh = op_prg_pmo_define ("PVX Matching info", sizeof (IpT_Qos_Matching_Info), 2);

    /* Initialize pvx_matching_info and allocate memory */
	pvx_matching_info_ptr = (IpT_Qos_Matching_Info*) op_prg_pmo_alloc (pvx_match_info_pmh);
	
	FRET (pvx_matching_info_ptr);
	}

DLLEXPORT Compcode
ip_support_ip_pkt_socket_info_extract (Packet* pkptr, IpT_Pkt_Socket_Info* pkt_ip_info_ptr)
	{
	IpT_Dgram_Fields* 			pk_fd_ptr 		= OPC_NIL; 
	Packet*						tracer_pk_ptr	= OPC_NIL, *seg_pkptr;
	IpT_Tracer_Pkt_IP_Info*		tracer_ip_info_ptr;
	Boolean						socket_info_read = OPC_FALSE;
	List*						parent_pkt_lptr;
	
	/* The purpose of this function is to return the following set of items  */
	/* from an IP datagram: tos, protocol of encapsulated packet, dest. and  */
	/* source addresses, dest. and source ports.                             */ 
	/* This function returns OPC_COMPCODE_FAILURE if the IP packet does not  */
	/* have the "fields" field (OPC_COMPCODE_SUCCESS otherwise) - the return */
	/* value is needed in function Inet_Acl_Ext_List_Apply_Packet. The ret.  */
	/* value is not explicitly checked in other call instances. 			 */
	FIN (ip_support_ip_pkt_socket_info_extract (pkptr)); 
	
	/* A pointer to the original packet is stored in the socket information.	*/
	/* This will help in getting to the packet if only socket info is available.*/
	pkt_ip_info_ptr->orig_pkptr = pkptr;
	
	/* Get the content of the IP header fields */
	if (op_pk_nfd_access (pkptr, "fields", &pk_fd_ptr) == OPC_COMPCODE_FAILURE)
		{
		/*	For some reason, the IP packet does not contain			*/
		/*	this field. Set them to unused and default values.		*/
		pkt_ip_info_ptr->packet_tos = -1; 
		pkt_ip_info_ptr->protocol = -1;
		pkt_ip_info_ptr->source_address = INETC_ADDRESS_INVALID;
		pkt_ip_info_ptr->dest_address = INETC_ADDRESS_INVALID;
		pkt_ip_info_ptr->source_port = -1;
		pkt_ip_info_ptr->dest_port = -1;		
		pkt_ip_info_ptr->non_initial_frag = OPC_FALSE;
		}
	else 
		{	
		/* The TOS field is present in the IP header for	*/
		/* all types of packets.							*/
		pkt_ip_info_ptr->packet_tos = pk_fd_ptr->tos;
	
		/* Some clients are interested in whether this is 	*/
		/* a fragment without port information (e.g. ACLs)	*/
		pkt_ip_info_ptr->non_initial_frag = ((pk_fd_ptr->frag) && (pk_fd_ptr->offset != 0));
		
		/* For non-tracer packets, socket information is	*/
		/* present in the regular location.					*/
		/* Look at the protocol field and *not* the encap 	*/
		/* flag. If this is a tracer packet that is being	*/
		/* tunneled through another IP packet, we must 		*/
		/* return the socket information of the outer pkt	*/
		/* and *not* the socket information of the tracer.	*/
		if (pk_fd_ptr->protocol != IpC_Protocol_Basetraf)	
			{
			/* Source, dest and protocol are present in the	*/
			/* IP header.									*/
			pkt_ip_info_ptr->protocol  	=  pk_fd_ptr->protocol; 
			pkt_ip_info_ptr->source_address = inet_address_copy (pk_fd_ptr->src_addr);
			pkt_ip_info_ptr->dest_address 	= inet_address_copy (pk_fd_ptr->dest_addr);

			ip_qos_application_type_get (pkptr, pk_fd_ptr, &(pkt_ip_info_ptr->source_port), 
				&(pkt_ip_info_ptr->dest_port)); 
			
			socket_info_read = OPC_TRUE;
			}
		else
			{
			/* Tracer packets have socket information in a 		*/
			/* different location inside the packet.			*/ 	
			op_pk_nfd_get_pkt (pkptr, "data", &tracer_pk_ptr);

			if (tracer_pk_ptr != OPC_NIL)
				{
				/* Explicit basetraf packets may be fragmented.	*/
				/* In such a case, the actual payload should be	*/
				/* extracted from the segment.					*/
				if (op_sar_pk_is_segment (tracer_pk_ptr))
					{
					seg_pkptr = tracer_pk_ptr;
					parent_pkt_lptr = op_sar_seg_parent_packets_access (tracer_pk_ptr);
				  	tracer_pk_ptr = (Packet *)op_prg_list_remove (parent_pkt_lptr, OPC_LISTPOS_HEAD);
					
					/* IP does not concatenate packets in segments. So the list is guaranteed	*/
					/* to have only one item, which we have removed. No need to empty the list.	*/
					op_prg_mem_free (parent_pkt_lptr);
					}
					
				op_pk_nfd_access (tracer_pk_ptr, "ip_info_ptr", &tracer_ip_info_ptr);
			
				pkt_ip_info_ptr->protocol 		=  tracer_ip_info_ptr->protocol;   				    	
				pkt_ip_info_ptr->source_address = inet_address_copy (tracer_ip_info_ptr->actual_src_addr);
				pkt_ip_info_ptr->dest_address 	= inet_address_copy (tracer_ip_info_ptr->actual_dest_addr);
				
				/* Port information is available only for non-fragments or initial	*/
				/* fragments in the real world. Mimic this behavior.				*/
				if (!pkt_ip_info_ptr->non_initial_frag)
					{
					pkt_ip_info_ptr->source_port	= tracer_ip_info_ptr->src_port;
					pkt_ip_info_ptr->dest_port		= tracer_ip_info_ptr->dest_port;	
					}
				else
					{
					pkt_ip_info_ptr->source_port = -1;
					pkt_ip_info_ptr->dest_port = -1;
					}
				
				/* If the packet is a fragment, then the inner payload packet is 	*/
				/* actually a copy obtained using op_sar API.						*/
				if (pk_fd_ptr->frag)
					{
					op_pk_destroy (tracer_pk_ptr);
					tracer_pk_ptr = seg_pkptr;
					}
				
				/* Set the inner packet (fragment or non-fragment) inside the IP 	*/
				/* datagram.														*/	
				op_pk_nfd_set_pkt (pkptr, "data", tracer_pk_ptr);			

				socket_info_read = OPC_TRUE;
				}
			else
				{
				/* No data inside the IP datagram. This is a reverse dest	*/
				/* to source tracer packet sent to populate switch tables.	*/
				pkt_ip_info_ptr->protocol  	=  pk_fd_ptr->protocol; 
				pkt_ip_info_ptr->source_address = inet_address_copy (pk_fd_ptr->src_addr);
				pkt_ip_info_ptr->dest_address 	= inet_address_copy (pk_fd_ptr->dest_addr);

				pkt_ip_info_ptr->source_port = -1;
				pkt_ip_info_ptr->dest_port = -1;

				socket_info_read = OPC_TRUE;
				}
			}
		}
	
	FRET ((socket_info_read) ? OPC_COMPCODE_SUCCESS : OPC_COMPCODE_FAILURE);
	}

DLLEXPORT void
ip_support_ip_pkt_socket_info_apply (Packet* pkptr, IpT_Pkt_Socket_Info* pkt_ip_info_ptr, 
	Boolean apply_outer_and_inner, Boolean apply_source, Boolean apply_dest)
	{
	IpT_Dgram_Fields*			pk_fd_ptr;
	Packet*						tracer_pk_ptr;
	IpT_Tracer_Pkt_IP_Info*		tracer_ip_info_ptr;
	Boolean						pkt_is_tracer;
	
	/** This function is used to set the header fields of an IP packet based	**/
	/** on the socket information that is passed to this function. It handles	**/
	/** both explicit and background packets. 									**/	
	/** NOTE: THIS FUNCTION DOES NOT CHANGE THE PROTOCOL FIELD SINCE IT IS NOT	**/
	/** EXPECTED TO CHANGE AS A RESULT OF NETWORK ADDRESS TRANSLATION (WHICH 	**/
	/** IS THE ONLY CLIENT OF THIS FUNCTION AT THIS TIME). IF THIS 				**/
	/** FUNCTIONALITY IS CHANGED, THEN NAT MUST PASS THE CORRECT PROTOCOL 		**/
	/** NUMBER IN THE SOCKET INFORMATION. (FOR BGUTIL PACKETS, THE PROTOCOL IN	**/
	/** THE HEADER IS SET TO BASETRAF WHEREAS THE PROTOCOL IN THE SOCKET INFO	**/
	/** IS SET TO IP (-1)). SUCH CASES MUST BE CONSIDERED.						**/ 
	FIN (ip_support_ip_pkt_socket_info_apply (pkptr, pkt_ip_info_ptr, apply_outer_and_inner, apply_source, apply_dest));
	
	op_pk_nfd_access (pkptr, "fields", &pk_fd_ptr);	
	pk_fd_ptr->tos = pkt_ip_info_ptr->packet_tos;
	
	pkt_is_tracer = (op_pk_encap_flag_is_set (pkptr, OMSC_BGUTIL_ENCAP_FLAG_INDEX) ||
			op_pk_encap_flag_is_set (pkptr, OMSC_SECURITY_ENCAP_FLAG_INDEX));
	
	/* The information must be set into the main IP header in two cases:	*/
	/* - This is an explicit packet.										*/
	/* - This is a bgutil packet and the flag apply_outer_and_inner has 	*/
	/*   set to TRUE.														*/	
	if (!pkt_is_tracer ||
		(pkt_is_tracer && apply_outer_and_inner))
		{
		if (apply_source)
			{
			inet_address_destroy (pk_fd_ptr->src_addr);
			pk_fd_ptr->src_addr = inet_address_copy (pkt_ip_info_ptr->source_address);
			pk_fd_ptr->src_internal_addr = inet_rtab_addr_convert (pk_fd_ptr->src_addr);			
			}
		
		if (apply_dest)
			{
			inet_address_destroy (pk_fd_ptr->dest_addr);		
			pk_fd_ptr->dest_addr = inet_address_copy (pkt_ip_info_ptr->dest_address);		
			pk_fd_ptr->dest_internal_addr = inet_rtab_addr_convert (pk_fd_ptr->dest_addr);
			}

		ip_support_application_type_set (pkptr, pk_fd_ptr, pkt_ip_info_ptr->source_port, pkt_ip_info_ptr->dest_port,
			apply_source, apply_dest);
		}
	
	/* For tracer packets, we will have to change the information regarding	*/
	/* actual source and actual destination since policy routing will 		*/
	/* operate on actual source and actual destination.						*/
	if (pkt_is_tracer)
		{
		op_pk_encap_pk_access (pkptr, "bgutil_tracer", &tracer_pk_ptr);
		op_pk_nfd_access (tracer_pk_ptr, "ip_info_ptr", &tracer_ip_info_ptr);
		
		if (apply_source)
			{		
			inet_address_destroy (tracer_ip_info_ptr->actual_src_addr);			
			tracer_ip_info_ptr->actual_src_addr = inet_address_copy (pkt_ip_info_ptr->source_address);			
			tracer_ip_info_ptr->src_port		= pkt_ip_info_ptr->source_port;
			}
		if (apply_dest)
			{
			inet_address_destroy (tracer_ip_info_ptr->actual_dest_addr);
			tracer_ip_info_ptr->actual_dest_addr = inet_address_copy (pkt_ip_info_ptr->dest_address);
			tracer_ip_info_ptr->dest_port		 = pkt_ip_info_ptr->dest_port;
			}
		}
	
	FOUT;
	}

DLLEXPORT void
ip_support_application_type_set (Packet* pkptr, IpT_Dgram_Fields* pk_fd_ptr, int src_port, int dest_port,
	Boolean apply_source, Boolean apply_dest)
	{
	TcpT_Seg_Fields*                    tcp_fields_ptr = OPC_NIL;
	UdpT_Dgram_Fields*                  udp_fields_ptr = OPC_NIL;
	Packet *                            pk_data_ptr = OPC_NIL;

	/** This function sets the source and dest port in the TCP or UDP packet	**/
	/** contained inside this IP datagram, if the datagram is not a fragment.	**/
	FIN (ip_support_application_type_set (pkptr, pk_fd_ptr, src_port, dest_port, apply_source, apply_dest));

	/* The transport protocol packet can be obtained only if the packet is not	*/
	/* a fragment. Also protocol type must be TCP or UDP.						*/
	if ((pk_fd_ptr->frag == OPC_FALSE) && 
		((pk_fd_ptr->protocol == IpC_Protocol_Tcp) || (pk_fd_ptr->protocol == IpC_Protocol_Udp)))
		{	
		op_pk_nfd_get (pkptr, "data", &pk_data_ptr);
		
		if (pk_fd_ptr->protocol == IpC_Protocol_Tcp)
			{  
			/* Get the fields structure from the TCP header.*/
			op_pk_nfd_access (pk_data_ptr, "fields", &tcp_fields_ptr); 
			if (apply_source)
				tcp_fields_ptr->src_port 	= src_port;
			if (apply_dest)
				tcp_fields_ptr->dest_port	= dest_port;
			}
		else
			{
			/* Get the fields structure from the UDP header.	*/
			op_pk_nfd_access (pk_data_ptr, "fields", &udp_fields_ptr); 
			if (apply_source)
				udp_fields_ptr->src_port 	= src_port;
			if (apply_dest)
				udp_fields_ptr->dest_port	= dest_port;
			}
		
		op_pk_nfd_set (pkptr, "data",pk_data_ptr);
		}
		
	FOUT;
	}
	
	
DLLEXPORT void
ip_characteristic_match_info_init (Packet* pkptr, IpT_Qos_Matching_Info* pvx_matching_info_ptr)
	{
	IpT_Pkt_Socket_Info 			pkt_socket_info; 
	
	/**	Initializes information element used to find connections to **/
	/**	match so that the IP datagram can be transmitted over it.	**/
    /**	The higher layer packet is expected to provide input for	**/
    /**	allowing this procedure to create the elements required to	**/
	/**	find an appropriate PVC. Most of the required information	**/
    /**	is available in the IP datagram header.						**/
	FIN (ip_characteristic_match_info_init (pkptr, pvc_matching_info_ptr));
	
	/* Extract the following field from IP datagram or its */
	/* encapsulated packet: tos, protocol, destination and */
	/* source addresses, destination and source ports.     */
	ip_support_ip_pkt_socket_info_extract (pkptr, &pkt_socket_info);

	pvx_matching_info_ptr->tos = pkt_socket_info.packet_tos; 
	pvx_matching_info_ptr->protocol = pkt_socket_info.protocol;
	pvx_matching_info_ptr->source_address = inet_address_copy (pkt_socket_info.source_address);
	pvx_matching_info_ptr->dest_address = inet_address_copy (pkt_socket_info.dest_address);
	pvx_matching_info_ptr->source_port = pkt_socket_info.source_port;
	pvx_matching_info_ptr->destination_port = pkt_socket_info.dest_port;

	ip_support_ip_pkt_socket_info_contents_destroy (&pkt_socket_info);
	
	FOUT; 
	}


DLLEXPORT void
ip_characteristic_match_info_destroy (IpT_Qos_Matching_Info* pvx_matching_info_ptr)
	{
	/** This functions is used to destroy the pvx matching info	*/
	/* pointer and free up the memory.							*/
	FIN (ip_characteristic_match_info_destroy (IpT_Qos_Matching_Info* pkptr));
	
	if (pvx_matching_info_ptr != OPC_NIL)
		{
		/* Free the memory allocated to the IP address fields.	*/
		inet_address_destroy (pvx_matching_info_ptr->source_address);
		inet_address_destroy (pvx_matching_info_ptr->dest_address);

		/* Now free the memory allocated to the strucutre itself*/
		op_prg_mem_free (pvx_matching_info_ptr);
		}
	
	FOUT;
	}


DLLEXPORT Boolean 
ip_characteristic_match (IpT_Traf_Characteristic_Desc* conn_char_desc_ptr,
	IpT_Qos_Matching_Info* pkt_char_desc_ptr)
	{
	Boolean							app_type_supported;
	Boolean							tos_supported;
	Boolean							protocol_supported;
	Boolean							src_addr_supported;
	Boolean							dest_addr_supported;
	Boolean							src_port_supported;
	Boolean							dest_port_supported;
	int								count;
	int								index;
	
	/** Match the IP QoS Characteristics defined for the PVX connection with 	**/ 
	/** those of the packet. Return OPC_TRUE if they match.              		**/
	FIN (ip_characteristic_match (IpT_Traf_Characteristic_Desc* conn_char_desc_ptr,
		IpT_Qos_Matching_Info* pkt_char_desc_ptr));
	
	if ((conn_char_desc_ptr == OPC_NIL) || (pkt_char_desc_ptr == OPC_NIL))
		FRET (OPC_FALSE);
	
	/*	Initialize flags to indicate that a given PVC supports	*/
	/*	the input criteria.										*/
	app_type_supported  = OPC_FALSE;
	tos_supported 		= OPC_FALSE;
	protocol_supported 	= OPC_FALSE;
	src_addr_supported 	= OPC_FALSE;
	dest_addr_supported	= OPC_FALSE;
	src_port_supported 	= OPC_FALSE;
	dest_port_supported	= OPC_FALSE;
		
	/*	Check if the specified TOS is supported.			*/
	count = conn_char_desc_ptr->supported_tos_count;

	for (index = 0; index < count; index++)
		{
		if ((conn_char_desc_ptr->supported_tos_array [index] == pkt_char_desc_ptr->tos) ||
			(conn_char_desc_ptr->supported_tos_array [index] == -1))
			{
			tos_supported = OPC_TRUE;
			break;
			}
		}

	/*	Check if the specified protocol is supported.		*/
	count = conn_char_desc_ptr->supported_protocol_count;
	
	for (index = 0; index < count; index++)
		{
		if ((conn_char_desc_ptr->supported_protocol_array [index] == pkt_char_desc_ptr->protocol) ||
			(conn_char_desc_ptr->supported_protocol_array [index] == -1))
			{
			protocol_supported = OPC_TRUE;
			break;
			}
		}

	/* Check for source address support.                */
	count = conn_char_desc_ptr->supported_src_addr_count;
	for (index = 0; index < count; index++)
		{
		if (inet_address_equal (conn_char_desc_ptr->supported_src_addr_array [index], pkt_char_desc_ptr->source_address) ||
			(! inet_address_valid (conn_char_desc_ptr->supported_src_addr_array [index])))
			{
			src_addr_supported = OPC_TRUE;
			break;
			}
		}
	
	/* Check for destination address support.           */
	count = conn_char_desc_ptr->supported_dest_addr_count;
	for (index = 0; index < count; index++)
		{
		if (inet_address_equal (conn_char_desc_ptr->supported_dest_addr_array [index], pkt_char_desc_ptr->dest_address) ||
			(! inet_address_valid (conn_char_desc_ptr->supported_dest_addr_array [index])))
			{
			dest_addr_supported = OPC_TRUE;
			break;
			}
		}
	
	/* Check for source port support.                	*/
	count = conn_char_desc_ptr->supported_src_port_count;
	for (index = 0; index < count; index++)
		{
		if ((conn_char_desc_ptr->supported_src_port_array [index] == pkt_char_desc_ptr->source_port) ||
			(conn_char_desc_ptr->supported_src_port_array [index] == -1))
			{
			src_port_supported = OPC_TRUE;
			break;
			}
		}
	
	/* Check for destination port support.       		*/
	count = conn_char_desc_ptr->supported_dest_port_count;
	for (index = 0; index < count; index++)
		{
		if ((conn_char_desc_ptr->supported_dest_port_array [index] == pkt_char_desc_ptr->destination_port) ||
			(conn_char_desc_ptr->supported_dest_port_array [index] == -1))
			{
			dest_port_supported = OPC_TRUE;
			break;
			}
		}
	
	/* Check for supported application type */
	count = conn_char_desc_ptr->supported_app_type_count;
	for (index = 0; index < count; index++)
		{
		/* If either the source port or destination port of	the */
		/* application matches, the application is supported	*/
		if ((conn_char_desc_ptr->supported_app_type_array [index] == pkt_char_desc_ptr->destination_port) ||
			(conn_char_desc_ptr->supported_app_type_array [index] == pkt_char_desc_ptr->source_port) ||
			(conn_char_desc_ptr->supported_app_type_array [index] == -1))
			{
			app_type_supported = OPC_TRUE;
			break;
			}
		}
	
	/* Check if all conditions have been met to ensure that this	*/
	/* PVX can be used for transmitting the packet.				   	*/
	if ((tos_supported == OPC_TRUE) && (protocol_supported == OPC_TRUE) &&
		(src_addr_supported == OPC_TRUE) && (dest_addr_supported == OPC_TRUE) &&
		(src_port_supported == OPC_TRUE) && (dest_port_supported == OPC_TRUE) &&
		(app_type_supported == OPC_TRUE))
		{
		FRET (OPC_TRUE);
		}
	else
		/* The connection cannot carry the packet */
		FRET (OPC_FALSE);
	} /* End ip_characteristic_match */
	
OmsT_Ext_File_Handle
ip_support_addr_err_log_file_handle_get (void)
	{
	static OmsT_Ext_File_Handle		addr_err_log_file_handle;
	static Boolean					file_handle_initialized = OPC_FALSE;

	/** This function returns a handle to a file in which all	**/
	/** ip address errors may be written. The file is created	**/
	/** the first time this function is called and subsequent	**/
	/** calls will be returned a handle to this file.			**/

	FIN (ip_support_addr_err_log_file_handle_get ());

	/* Create the file if it doesn't exist.						*/
	if (OPC_FALSE == file_handle_initialized)
		{
		addr_err_log_file_handle = Oms_Ext_File_Handle_Get (OMSC_EXT_FILE_PROJ_SCEN_NAME,
										"ip_addr_err_log", "gdf");
		file_handle_initialized = OPC_TRUE;
		}

	/* Return the file handle.									*/
	FRET (addr_err_log_file_handle);
	}


DLLEXPORT Objid
inet_support_node_id_from_ip_address_get (InetT_Address node_ip_addr)
	{
	Objid							node_objid 			= OPC_OBJID_INVALID;
	int 							ipaddr_lkup_index;
	
	/*This function Obtain the object identifier of the specified	*/
	/* node ip address and return that ID.							*/ 
	FIN (inet_support_node_id_from_ip_address_get (IpT_Address node_ip_addr));
	
	/* Obtain the index to use in looking up the corresponding 		*/
	/* entry in the NATO table.										*/
	ipaddr_lkup_index = inet_rtab_addr_convert (node_ip_addr);
			
	/* If the lookup failed, continue with next address		*/
	if (ipaddr_lkup_index != IPC_FAST_ADDR_INVALID)	
		{
		/* Get the object ID of the node object that contains the	*/
		/* IP interface denoted by this IP address. Recall that		*/
		/* this association (of IP address to containing node		*/
		/* object ID) is created when the IP model registers the IP	*/
		/* addresses of local interfaces during the execution of	*/
		/* the auto addressing phase.								*/
		node_objid = nato_table_address_node_objid_get (ip_table_handle, ipaddr_lkup_index);
		}
				
	FRET(node_objid);			
	}

DLLEXPORT Objid
ip_support_node_id_from_name_get (char* node_name, Objid subnet_id)
	{
	Objid			node_objid = OPC_OBJID_INVALID;
		
	/*This function Obtain the object identifier of the specified	*/
	/* node name and return that ID.								*/ 
	FIN (ip_support_node_id_from_name_get (char* node_name, Objid subnet_id));
	
	/* Determine if	the node name is a heirarchical name or not		*/
	if (oms_tan_name_is_hierarchical (node_name) == OPC_TRUE)
		{
		/* The node name is heirarchical. Obtain the				*/
		/* the object identifier of that node.						*/
		node_objid = oms_tan_objid_from_hname_get (0, OPC_OBJTYPE_NDFIX, node_name);
		}
	else
		{
		/* The name is not heirarchical. This mean that the			*/
		/* node must reside in the surrounding subnet.				*/
		node_objid = op_id_from_name (subnet_id, OPC_OBJTYPE_NDFIX, node_name);
		}
				
	FRET(node_objid);			
	}

static void
ip_support_module_data_htable_init (void)
	{
	static Boolean		initialization_complete = OPC_FALSE;
	int					num_nodes;

	/** Initializes the hashtable that can be used to do the	**/
	/** mapping between node objid and the module data pointer	**/
	/** The pool memory handle to store structures in the 		**/
	/** hash table.												**/

	FIN (ip_support_module_data_htable_init (void));

	if (OPC_TRUE == initialization_complete)
		{
		/* No need to do the initialization twice.				*/
		FOUT;
		}

	/* Set the initialization_complete flag so that we do not	*/
	/* execute this function again.								*/
	initialization_complete = OPC_TRUE;

	/* Find out the number of nodes in this network. The number	*/
	/* of entries in the hash table is going to be at most this	*/
	/* number. There is no easy way of counting the number of ip*/
	/* nodes alone in the network.								*/
	num_nodes = op_topo_object_count (OPC_OBJMTYPE_NODE);

	ip_module_data_htable_ptr = prg_string_hash_table_create (num_nodes, IPC_MAX_OBJID_STR_LEN);

	FOUT;
	}
	
DLLEXPORT void
ip_support_module_data_htable_entry_add (IpT_Rte_Module_Data* iprmd_ptr)
	{
	char				objid_str [IPC_MAX_OBJID_STR_LEN];

	/** This function will be called by each ip node to	add		**/
	/** itself to the hash table used to map the node objid to	**/
	/** the ip_module_data_ptr of the node.						**/

	FIN (ip_support_module_data_htable_entry_add (node_objid, iprmd_ptr));

	/* Call the function that would initialize the hash table	*/
	/* if it has not been already done.							*/
	ip_support_module_data_htable_init ();

	/* Convert the objid to a string.							*/
	oms_string_hash_key_from_int64 (objid_str, (OpT_Int64) iprmd_ptr->node_id);

	/* Add an entry to the hash table.							*/
	prg_string_hash_table_item_insert (ip_module_data_htable_ptr, objid_str, iprmd_ptr, OPC_NIL);

	/* Increment the number of IP nodes also.					*/
	++num_ip_nodes;

	FOUT;
	}


DLLEXPORT IpT_Rte_Module_Data*
ip_support_module_data_get (Objid node_objid)
	{
	char							objid_str [IPC_MAX_OBJID_STR_LEN];
	IpT_Rte_Module_Data*			iprmd_ptr;
	
	/** This function returns a pointer to the ip module data	**/
	/** structure of a node specified by its node objid. 		**/
	/** If the specified node is not an ip module, OPC_NIL will	**/
	/** be returned.											**/

	FIN (ip_support_module_data_get (node_objid));

	/* Create a string form of the Objid						*/
	oms_string_hash_key_from_int64 (objid_str, (OpT_Int64) node_objid);

	/* Lookup the string in the hash table. If it exists, the	*/
	/* module data pointer will be returned, else OPC_NIL. So	*/
	/* we can return the value returned from the hash table		*/
	/* lookup directly.											*/
	iprmd_ptr = (IpT_Rte_Module_Data*) prg_string_hash_table_item_get 
		(ip_module_data_htable_ptr, objid_str);
	
	/* Return the module data pointer that we discovered*/
	FRET (iprmd_ptr);
	}

DLLEXPORT int
ip_support_num_ip_nodes_get (void)
	{
	/** Return the number of IP nodes in the network.				**/

	FIN (ip_support_num_ip_nodes_get (void));

	FRET (num_ip_nodes);
	}

DLLEXPORT IpT_Interface_Info*
ip_support_iface_from_name_get (List* interface_table_lptr, const char* intf_name)
	{
	IpT_Interface_Info* ip_iface_elem_ptr = OPC_NIL;
    int                 intf_table_size, intf_index;
	
	/** Function to get the real iface info ptr from the iface name	**/
    FIN (ip_support_iface_from_name_get ());

	/* Find the size of the interface table							*/      
	intf_table_size = op_prg_list_size (interface_table_lptr);
 
	/* Loop through the interfaces and get the interface address	*/
	/* that corresponds to the specified interface name				*/
	for (intf_index = 0; intf_index < intf_table_size; intf_index ++)
    	{
		/* Get the next interface info								*/
        ip_iface_elem_ptr = (IpT_Interface_Info *)
           op_prg_list_access (interface_table_lptr, intf_index);

        if (strcmp (ip_iface_elem_ptr->full_name, intf_name) == 0)
           	FRET (ip_iface_elem_ptr);
		}

	FRET (OPC_NIL);
	}

/** IP QoS Traffic Characteristics Copy function. 	**/
DLLEXPORT IpT_Traf_Characteristic_Desc*
ip_support_traf_characteristic_copy (IpT_Traf_Characteristic_Desc* traf_char_desc_ptr)
	{
	IpT_Traf_Characteristic_Desc*		traf_char_desc_copy_ptr = OPC_NIL;
	int									i;

	/** This procedure copies the specified			**/
	/** traffic characteristics structure.			**/
	FIN (ip_support_traf_characteristic_copy (traf_char_desc_ptr));
	
	/* Allocate memory for the new copy of traffic 			*/
	/* characteristics data structure & copy.				*/
	traf_char_desc_copy_ptr = (IpT_Traf_Characteristic_Desc*) ams_mem_alloc (sizeof (IpT_Traf_Characteristic_Desc));

	traf_char_desc_copy_ptr->supported_app_type_count = traf_char_desc_ptr->supported_app_type_count;
	traf_char_desc_copy_ptr->supported_app_type_array = (int*) op_prg_mem_copy_create 
		(traf_char_desc_ptr->supported_app_type_array,(traf_char_desc_ptr->supported_app_type_count * sizeof (int)));
	
	traf_char_desc_copy_ptr->supported_tos_count = traf_char_desc_ptr->supported_tos_count;
	traf_char_desc_copy_ptr->supported_tos_array = (int*) op_prg_mem_copy_create 
		(traf_char_desc_ptr->supported_tos_array,(traf_char_desc_ptr->supported_tos_count * sizeof (int)));
		
	traf_char_desc_copy_ptr->supported_protocol_count = traf_char_desc_ptr->supported_protocol_count;
	traf_char_desc_copy_ptr->supported_protocol_array = (int*) op_prg_mem_copy_create 
		(traf_char_desc_ptr->supported_protocol_array, 
		(traf_char_desc_ptr->supported_protocol_count * sizeof (int)));
	
	traf_char_desc_copy_ptr->supported_src_addr_count = traf_char_desc_ptr->supported_src_addr_count;
	traf_char_desc_copy_ptr->supported_src_addr_array = (InetT_Address*) op_prg_mem_alloc 
		(traf_char_desc_ptr->supported_src_addr_count * sizeof (InetT_Address));
	for (i = 0; i < traf_char_desc_ptr->supported_src_addr_count; i++)
		{
		traf_char_desc_copy_ptr->supported_src_addr_array [i] =
			inet_address_copy (traf_char_desc_ptr->supported_src_addr_array [i]);
		}
	
	traf_char_desc_copy_ptr->supported_dest_addr_count = traf_char_desc_ptr->supported_dest_addr_count;
	traf_char_desc_copy_ptr->supported_dest_addr_array = (InetT_Address*) op_prg_mem_alloc 
		(traf_char_desc_ptr->supported_dest_addr_count * sizeof (InetT_Address));
	for (i = 0; i < traf_char_desc_ptr->supported_dest_addr_count; i++)
		{
		traf_char_desc_copy_ptr->supported_dest_addr_array [i] =
			inet_address_copy (traf_char_desc_ptr->supported_dest_addr_array [i]);
		}
	
	traf_char_desc_copy_ptr->supported_src_port_count = traf_char_desc_ptr->supported_src_port_count;
	traf_char_desc_copy_ptr->supported_src_port_array = (int*) op_prg_mem_copy_create 
		(traf_char_desc_ptr->supported_src_port_array,(traf_char_desc_ptr->supported_src_port_count * sizeof (int)));
	
	traf_char_desc_copy_ptr->supported_dest_port_count = traf_char_desc_ptr->supported_dest_port_count;
	traf_char_desc_copy_ptr->supported_dest_port_array = (int*) op_prg_mem_copy_create 
		(traf_char_desc_ptr->supported_dest_port_array,(traf_char_desc_ptr->supported_dest_port_count * sizeof (int)));
	
	/* Allocate storage for the characteristics description 	*/
	/* name and copy if it exists								*/
	if (traf_char_desc_ptr->name != OPC_NIL)
		{
		traf_char_desc_copy_ptr->name = (char*) op_prg_mem_alloc ((strlen (traf_char_desc_ptr->name) + 1) * sizeof (char));
		strcpy (traf_char_desc_copy_ptr->name, traf_char_desc_ptr->name);
		}

	FRET (traf_char_desc_copy_ptr);
	}

DLLEXPORT void
ip_support_traf_characteristic_destroy (IpT_Traf_Characteristic_Desc* traf_char_ptr)
	{
	int					i;

	/** Function to deallocate the memory allocated to 	**/
	/** the IpT_Traf_Characteristic_Desc structure.		**/

	FIN (ip_support_traf_characteristic_destroy (traf_char_ptr));

	/* Free the memory allocated to the elements.		*/
	op_prg_mem_free (traf_char_ptr->name);
	op_prg_mem_free (traf_char_ptr->supported_app_type_array);
	op_prg_mem_free (traf_char_ptr->supported_tos_array);
	op_prg_mem_free (traf_char_ptr->supported_protocol_array);
	for (i = 0; i < traf_char_ptr->supported_src_addr_count; i++)
		{
		inet_address_destroy (traf_char_ptr->supported_src_addr_array [i]);
		}
	op_prg_mem_free (traf_char_ptr->supported_src_addr_array);
	for (i = 0; i < traf_char_ptr->supported_dest_addr_count; i++)
		{
		inet_address_destroy (traf_char_ptr->supported_dest_addr_array [i]);
		}
	op_prg_mem_free (traf_char_ptr->supported_dest_addr_array);
	op_prg_mem_free (traf_char_ptr->supported_src_port_array);
	op_prg_mem_free (traf_char_ptr->supported_dest_port_array);

	/* Free the memory allocated to the structure itself*/
	op_prg_mem_free (traf_char_ptr);

	FOUT;
	}

static IpT_Policy_Action_Info*
ip_support_policy_action_info_alloc ()
	{
	IpT_Policy_Action_Info* policy_action_info_ptr = OPC_NIL;
	
	/*  Allocate the Policy Action Info field structure.			*/
    FIN (ip_support_policy_action_info_alloc (<args>));
	
	/* Allocate the policy action info								*/
	policy_action_info_ptr = (IpT_Policy_Action_Info*) op_prg_mem_alloc (sizeof (IpT_Policy_Action_Info));
	
	/* Make sure we have a valid action info ptr					*/
	if (policy_action_info_ptr != OPC_NIL)
		{
		policy_action_info_ptr->node_name = OPC_NIL;
		policy_action_info_ptr->rte_map_or_filter_name = OPC_NIL;
		policy_action_info_ptr->iface_name = OPC_NIL;
		
		FRET (policy_action_info_ptr);
		}
	FRET (OPC_NIL);
	}

static void
ip_support_policy_action_info_dealloc (IpT_Policy_Action_Info* policy_action_info_ptr)
	{
	/*  Destroy the Policy Action Info field structure.				*/
    FIN (ip_support_policy_action_info_dealloc (<args>));
	
	/* Make sure we have a valid action info ptr					*/
	if (policy_action_info_ptr != OPC_NIL)
		{
		/* Free node name if exist									*/
		if (policy_action_info_ptr->node_name != OPC_NIL)
			op_prg_mem_free (policy_action_info_ptr->node_name);
			
		/* Free rte name or filter name if exist					*/
		if (policy_action_info_ptr->rte_map_or_filter_name != OPC_NIL)
			op_prg_mem_free (policy_action_info_ptr->rte_map_or_filter_name);
			
		/* Free iface name if exist									*/
		if (policy_action_info_ptr->iface_name != OPC_NIL)
			op_prg_mem_free (policy_action_info_ptr->iface_name);
			
		/* Free the policy action info itself						*/
		op_prg_mem_free (policy_action_info_ptr);
		}
	FOUT;
	}

static IpT_Policy_Action_Info*
ip_support_policy_action_info_copy (IpT_Policy_Action_Info* from_policy_action_info_ptr)
	{
	IpT_Policy_Action_Info* to_policy_action_info_ptr = OPC_NIL;
	
	/*  Copies the Policy Action Info field structure.				*/
    FIN (ip_support_policy_action_info_copy (<args>));
	
	/* Make sure we have a valid action info ptr					*/
	if (from_policy_action_info_ptr != OPC_NIL)
		{
		/* Allocate the memory for the new policy action info		*/
		to_policy_action_info_ptr = ip_support_policy_action_info_alloc ();
				
		op_prg_mem_copy (from_policy_action_info_ptr, to_policy_action_info_ptr, sizeof (IpT_Policy_Action_Info));
		
		/* Copy node name if exist									*/
		if (from_policy_action_info_ptr->node_name != OPC_NIL)
			{
			/* Allocate and copy the string							*/	
			to_policy_action_info_ptr->node_name = (char*) op_prg_mem_alloc ( strlen (from_policy_action_info_ptr->node_name) + 1);
			strcpy (to_policy_action_info_ptr->node_name, from_policy_action_info_ptr->node_name);
			}
			
				
		/* Copy rte name or filter name if exist					*/
		if (from_policy_action_info_ptr->rte_map_or_filter_name != OPC_NIL)
			{
			/* Allocate and copy the string							*/	
			to_policy_action_info_ptr->rte_map_or_filter_name = (char*) op_prg_mem_alloc ( strlen (from_policy_action_info_ptr->rte_map_or_filter_name) + 1);
			strcpy (to_policy_action_info_ptr->rte_map_or_filter_name, from_policy_action_info_ptr->rte_map_or_filter_name);
			}
				
		/* Copy iface name if exist									*/
		if (from_policy_action_info_ptr->iface_name != OPC_NIL)
			{
			/* Allocate and copy the string							*/	
			to_policy_action_info_ptr->iface_name = (char*) op_prg_mem_alloc ( strlen (from_policy_action_info_ptr->iface_name) + 1);
			strcpy (to_policy_action_info_ptr->iface_name, from_policy_action_info_ptr->iface_name);
			}
		}
	
	FRET (to_policy_action_info_ptr);
	}

DLLEXPORT IpT_Tracer_Pkt_IP_Info*
ip_support_tracer_pk_info_copy_proc (IpT_Tracer_Pkt_IP_Info* pk_fd_ptr, int PRG_ARG_UNUSED (size))
	{
	IpT_Policy_Check_Info*		copy_policy_check_info_ptr 	= OPC_NIL;
	IpT_Policy_Check_Info*		orig_policy_check_info_ptr 	= OPC_NIL;
	IpT_Tracer_Pkt_IP_Info* 	copy_pk_fd_ptr 				= OPC_NIL;
	int 						list_size 					= 0;
	int 						list_index 					= 0;
	IpT_Policy_Action_Info*		orig_policy_action_info_ptr	= OPC_NIL;
	IpT_Policy_Action_Info*		copy_policy_action_info_ptr	= OPC_NIL;
	
	/*  Copy the Tracer Packet IP Info field structure.				*/
    FIN (ip_support_tracer_pk_info_copy_proc (orig_fd_ptr));
 
	/*  Allocate memory for packet field structure and copy it.		*/
	if (pk_fd_ptr != OPC_NIL)
		copy_pk_fd_ptr = (IpT_Tracer_Pkt_IP_Info*) op_prg_mem_alloc (sizeof (IpT_Tracer_Pkt_IP_Info));

	if (copy_pk_fd_ptr != OPC_NIL)
		{
		op_prg_mem_copy (pk_fd_ptr, copy_pk_fd_ptr, sizeof(IpT_Tracer_Pkt_IP_Info));
		
		if (pk_fd_ptr->ip_policy_check_info_ptr != OPC_NIL)
			{
			/* Get the Original Policy check info					*/	
			orig_policy_check_info_ptr = pk_fd_ptr->ip_policy_check_info_ptr;
	
			/* Allocate the memory for the policy check				*/
			copy_policy_check_info_ptr = (IpT_Policy_Check_Info*) op_prg_mem_alloc (sizeof (IpT_Policy_Check_Info));
			
			/* Copy the individual fields							*/
			copy_policy_check_info_ptr->demand_id 				= orig_policy_check_info_ptr->demand_id;
			copy_policy_check_info_ptr->record_details			= orig_policy_check_info_ptr->record_details;
			copy_policy_check_info_ptr->reachable				= orig_policy_check_info_ptr->reachable;
			
			/* Copy the actions list if available					*/
			if ((orig_policy_check_info_ptr->ip_policy_action_lptr != OPC_NIL) &&
				(op_prg_list_size (orig_policy_check_info_ptr->ip_policy_action_lptr) > 0))
				{
				/* Create the copy list								*/
				copy_policy_check_info_ptr->ip_policy_action_lptr 	= op_prg_list_create ();
				
				/* Get the original list size						*/
				list_size = op_prg_list_size (orig_policy_check_info_ptr->ip_policy_action_lptr);
				
				/* Copy each element from the list					*/
				for (list_index = 0; list_index < list_size; list_index ++)
					{
					/* Get the next original policy action info		*/	
					orig_policy_action_info_ptr = (IpT_Policy_Action_Info*) op_prg_list_access (orig_policy_check_info_ptr->ip_policy_action_lptr, list_index);
					
					/* Copy the next original policy action info	*/	
					copy_policy_action_info_ptr	= ip_support_policy_action_info_copy (orig_policy_action_info_ptr);
					
					/* Insert the next copied policy action info	*/	
					op_prg_list_insert (copy_policy_check_info_ptr->ip_policy_action_lptr, copy_policy_action_info_ptr, OPC_LISTPOS_TAIL);
					}
				}
			}
		
		/* Copy the demand name if available						*/
		if (pk_fd_ptr->demand_name != OPC_NIL)
			{
			copy_pk_fd_ptr->demand_name = (char*) op_prg_mem_alloc ((strlen (pk_fd_ptr->demand_name) + 1) * sizeof (char));
			strcpy (copy_pk_fd_ptr->demand_name, pk_fd_ptr->demand_name);
			}
		
		/* Copy the policy check info_ptr							*/
		copy_pk_fd_ptr->ip_policy_check_info_ptr = copy_policy_check_info_ptr;
		
		/* Copy the IP address fields.								*/
		copy_pk_fd_ptr->actual_src_addr = inet_address_copy (pk_fd_ptr->actual_src_addr);
		copy_pk_fd_ptr->actual_dest_addr = inet_address_copy (pk_fd_ptr->actual_dest_addr);
		}
			
	FRET (copy_pk_fd_ptr);
	}


DLLEXPORT void
ip_support_tracer_pk_info_dealloc_proc (IpT_Tracer_Pkt_IP_Info* pk_fd_ptr)	
	{
	IpT_Policy_Action_Info* policy_action_info_ptr;

	/** This function destroys the contents of a tracer pkt IP info **/
	/** field.														**/
	FIN (ip_support_tracer_pk_info_dealloc_proc (pk_fd_ptr));
	
	/*  De-Allocate memory for packet field structure if valid.		*/
	if (pk_fd_ptr != OPC_NIL)
		{
		if (pk_fd_ptr->ip_policy_check_info_ptr != OPC_NIL)
			{
			/* De allocate the Ip Policy Check info					*/
			if (pk_fd_ptr->ip_policy_check_info_ptr->ip_policy_action_lptr != OPC_NIL)
				{
				/* Free all the elements of the list				*/
				while (op_prg_list_size (pk_fd_ptr->ip_policy_check_info_ptr->ip_policy_action_lptr) > 0)
					{
					/* Get the next element from the list head		*/	
					policy_action_info_ptr = (IpT_Policy_Action_Info*) 
						op_prg_list_remove (pk_fd_ptr->ip_policy_check_info_ptr->ip_policy_action_lptr, OPC_LISTPOS_HEAD);
					
					/* Free this policy action info					*/
					ip_support_policy_action_info_dealloc (policy_action_info_ptr);
					}
				
				/* Free the list									*/	
				op_prg_mem_free (pk_fd_ptr->ip_policy_check_info_ptr->ip_policy_action_lptr);
				}
			
			/* Free the policy Action info							*/
			op_prg_mem_free (pk_fd_ptr->ip_policy_check_info_ptr);
			}
			
		/* Free the demand name if available						*/
		if (pk_fd_ptr->demand_name != OPC_NIL)
			op_prg_mem_free (pk_fd_ptr->demand_name);
				
		/* Destroy the IP address fields.							*/
		inet_address_destroy (pk_fd_ptr->actual_src_addr);
		inet_address_destroy (pk_fd_ptr->actual_dest_addr);
		
		/* Finally De allocate the packet field itself				*/
		op_prg_mem_free (pk_fd_ptr);
		}

	FOUT;
	}

DLLEXPORT Compcode
inet_support_conv_addresses_choose (Objid src_objid, Objid dest_objid, InetT_Address* src_addr_ptr, InetT_Address* dest_addr_ptr)
	{
	InetT_Addr_Family		addr_family, preference1, preference2;
	IpT_Rte_Module_Data		*src_iprmd_ptr, *dest_iprmd_ptr;
	IpT_Port_Info			port_info;
	InetT_Address_Range*	addr_range_ptr;
	Compcode				status;
	
	/**	This function picks an IP address on the source and destination	**/
	/** to set up a conversation. Takes address families into account.	**/
	/** The input source and/or the destination address may be set to	**/
	/** auto-assigned. If both addr families (v4 and v6) are available,	**/
	/** a simulation attribute is used to break the tie.				**/
	FIN (inet_support_conv_addresses_choose ());

	/* NOTE: The following code segment looks into module data of other	*/
	/* nodes. This may not be MT-SAFE.									*/

	src_iprmd_ptr = ip_support_module_data_get (src_objid);
	dest_iprmd_ptr = ip_support_module_data_get (dest_objid);

	/* If either of the demand end-points is a non-IP node, then quit */
	if ((src_iprmd_ptr == OPC_NIL) || (dest_iprmd_ptr == OPC_NIL))
		FRET (OPC_COMPCODE_FAILURE);

	/* Pre-processing. If the source and/or destination address have	*/
	/* been specified and are IPv6, then they MAY be in EUI-64 format 	*/
	/* and may need to be resolved to a specific interface address.		*/
	if (inet_address_family_get (src_addr_ptr) == InetC_Addr_Family_v6)
		{
		/* If EUI-64 format is being used, then the prefix len should be <= 64	*/
		/* (for good configurations), since the last 64 bits correspond to the	*/
		/* interface ID. If non-EUI-64 is being used, then the address corres	*/
		/* -ponds to all 128 bits. In either case, the given address will		*/
		/* definitely be part of the local network on one of the interfaces.	*/
		status = inet_rte_addr_local_network_core (*src_addr_ptr, src_iprmd_ptr, &port_info, &addr_range_ptr);
		if (OPC_COMPCODE_SUCCESS == status)
			{
			inet_address_destroy (*src_addr_ptr);
			*src_addr_ptr = inet_address_range_addr_get (addr_range_ptr);
			}
		else
			{
			/* This condition will arise only if user selects an address on	the */
			/* demand and then changes the address on the node.					*/
			inet_address_destroy (*src_addr_ptr);
			*src_addr_ptr = INETC_ADDRESS_INVALID;
			*dest_addr_ptr = INETC_ADDRESS_INVALID;
			FRET (OPC_COMPCODE_FAILURE);
			}
		}

	if (inet_address_family_get (dest_addr_ptr) == InetC_Addr_Family_v6)
		{
		/* If EUI-64 format is being used, then the prefix len should be <= 64	*/
		/* (for good configurations), since the last 64 bits correspond to the	*/
		/* interface ID. If non-EUI-64 is being used, then the address corres	*/
		/* -ponds to all 128 bits. In either case, the given address will		*/
		/* definitely be part of the local network on one of the interfaces.	*/
		status = inet_rte_addr_local_network_core (*dest_addr_ptr, dest_iprmd_ptr, &port_info, &addr_range_ptr);
		if (OPC_COMPCODE_SUCCESS == status)
			{
			inet_address_destroy (*dest_addr_ptr);
			*dest_addr_ptr = inet_address_range_addr_get (addr_range_ptr);
			}
		else
			{
			/* This condition will arise only if user selects an address on	the */
			/* demand and then changes the address on the node.					*/
			inet_address_destroy (*dest_addr_ptr);
			*dest_addr_ptr = INETC_ADDRESS_INVALID;
			*src_addr_ptr = INETC_ADDRESS_INVALID;
			FRET (OPC_COMPCODE_FAILURE);
			}
		}	

	if (inet_address_valid (*src_addr_ptr) && inet_address_valid (*dest_addr_ptr))
		{
		/* Both source and dest addresses are valid and resolved. Nothing else to do.	*/
		FRET (OPC_COMPCODE_SUCCESS);
		}
	else if (inet_address_valid (*src_addr_ptr))
		{
		/* Source is valid. Pick dest address from same address family.	*/
		addr_family = inet_address_family_get (src_addr_ptr);
		*dest_addr_ptr = inet_rte_first_loopback_intf_addr_get (dest_iprmd_ptr, addr_family);

		/* If a dest address is not present, then set the source also to invalid.	*/
		if (!inet_address_valid (*dest_addr_ptr))
			{
			inet_address_destroy (*src_addr_ptr);
			*src_addr_ptr = INETC_ADDRESS_INVALID;
			}
		}
	else if (inet_address_valid (*dest_addr_ptr))
		{
		/* Destination is valid. Source address needs to be picked.	*/
		addr_family = inet_address_family_get (dest_addr_ptr);
		*src_addr_ptr =	inet_rte_first_loopback_intf_addr_get (src_iprmd_ptr, addr_family);

		/* If a source address is not present, then set the dest also to invalid.	*/
		if (!inet_address_valid (*src_addr_ptr))
			{
			inet_address_destroy (*dest_addr_ptr);
			*dest_addr_ptr = INETC_ADDRESS_INVALID;
			}
		}
	else
		{
		/* Both addresses are unset. Check supported address families to 	*/
		/* determine which address must be picked.							*/
		ip_support_version_preference_get (&preference1, &preference2);

		if (ip_rte_node_ip_version_active (src_iprmd_ptr, preference1) &&
			ip_rte_node_ip_version_active (dest_iprmd_ptr, preference1))
			{
			addr_family = preference1;
			}
		else if (ip_rte_node_ip_version_active (src_iprmd_ptr, preference2) &&
			ip_rte_node_ip_version_active (dest_iprmd_ptr, preference2))
			{
			addr_family = preference2;
			}
		else 
			{
			addr_family = InetC_Addr_Family_Invalid;
			}

		if (InetC_Addr_Family_Invalid == addr_family)
			{
			*src_addr_ptr = INETC_ADDRESS_INVALID;
			*dest_addr_ptr = INETC_ADDRESS_INVALID;
			}
		else
			{
			/* There is at least one matching address family.	*/
			*src_addr_ptr = inet_rte_first_loopback_intf_addr_get (src_iprmd_ptr, addr_family);
			*dest_addr_ptr = inet_rte_first_loopback_intf_addr_get (dest_iprmd_ptr, addr_family);
			}
		} /* End Else (both addresses are auto-assigned).	*/

	/* Make sure that addresses are not 0.0.0.0. This can happen if src and/or	*/
	/* destination do not have any valid IP addresses (interfaces are set to	*/
	/* "No IP Address".															*/
	if (inet_address_equal (*src_addr_ptr, InetI_Default_v4_Addr))
		{
		inet_address_destroy (*src_addr_ptr);
		*src_addr_ptr = inet_address_copy (INETC_ADDRESS_INVALID);
		}

	if (inet_address_equal (*dest_addr_ptr, InetI_Default_v4_Addr))
		{
		inet_address_destroy (*dest_addr_ptr);
		*dest_addr_ptr = inet_address_copy (INETC_ADDRESS_INVALID);
		}

	status = (inet_address_valid (*src_addr_ptr) && inet_address_valid (*dest_addr_ptr)) ? 
				OPC_COMPCODE_SUCCESS : OPC_COMPCODE_FAILURE;

	FRET (status);
	}
			
DLLEXPORT void
ip_support_version_preference_get (InetT_Addr_Family* preference1_ptr, InetT_Addr_Family* preference2_ptr)
	{
	static InetT_Addr_Family	first_preference = InetC_Addr_Family_Unknown, second_preference = InetC_Addr_Family_Unknown;
	int							preference_attr;	

	/** Reads the sim attribute for IP version preference and returns it.	**/
	FIN (ip_support_version_preference_get ());
	
	/* Read the sim attribute if required.	*/
	if (InetC_Addr_Family_Unknown == first_preference)
		{
		op_ima_sim_attr_get_int32 ("IP Version Preference", &preference_attr);

		if (preference_attr == IPC_VER_PREFER_ATTR_IPV4)
			{
			first_preference = InetC_Addr_Family_v4;
			second_preference = InetC_Addr_Family_v6;
			}
		else
			{
			first_preference = InetC_Addr_Family_v6;
			second_preference = InetC_Addr_Family_v4;
			}
		}

	*preference1_ptr = first_preference;
	*preference2_ptr = second_preference;

	FOUT;
	}
	
static InetT_Address	
ip_support_demand_address_create (const char* addr_str)
	{
	InetT_Address		addr;
	/** Creates an Inet Address from a string. Handles v4 and v6	**/
	/** addresses. If the address is an eui-64 address, we expect 	**/
	/** only half the IPv6 address (A:B:C:D). The interface ID is	**/
	/** set to zero. If the address is non-EUI 64, we expect 8		**/
	/** colons (A:B:C:D:E:F:G:H). No shorthand representations.		**/
	/**																**/
	/** THIS FUNCTION WILL NOT WORK WITH :: SHORTHAND NOTATION 		**/
	/**																**/	
	FIN (ip_support_demand_address_create ());

	if (strchr (addr_str, ':') == OPC_NIL)
		{
		/* IPv4 address. No special handling needed.	*/
		addr = inet_address_create (addr_str, InetC_Addr_Family_v4);
		}
	else
		{
		/* v6 address. Assume it is full 128 bits and see what happens.	*/
	   addr = inet_address_create (addr_str, InetC_Addr_Family_v6);

	   if (!inet_address_valid (addr))
		   {
		   /* Probably EUI-64 address. Use the other function.	*/
		   addr = inet_address_create_from_intf_id (addr_str, 0);
		   }
		}

	FRET (addr);
	}
   	   
DLLEXPORT Compcode
ip_support_demand_info_read (IpT_Conversation_Info* ip_conv_info_ptr, Objid demand_objid, const char** reason_sptr)
	{
	char						src_addr_str [128], dest_addr_str [128], demand_name [512], actual_src_addr_str [128], actual_dest_addr_str [128];
	Objid						src_objid, dest_objid;
	InetT_Address				src_addr, dest_addr, actual_src_addr, actual_dest_addr;
	Compcode					address_status;

	/** Function used by traffic flows and security demands to resolve	**/
	/** source and destination address at the time of sending traffic.	**/
	/** Can handle one or both sides set to "Auto Assigned".			**/
	FIN (ip_support_demand_info_read ());
	
	op_ima_obj_attr_get_str (demand_objid, "Source IP Address", 128, src_addr_str);
	op_ima_obj_attr_get_str (demand_objid, "Destination IP Address", 128, dest_addr_str);

	src_addr = ip_support_demand_address_create (src_addr_str);
	dest_addr = ip_support_demand_address_create (dest_addr_str);

	/* Check for bad IP addresses. Allow for the case where	the		*/
	/* addresses have been left to auto-assigned.					*/
	if ((!inet_address_valid (dest_addr) && (strcmp (dest_addr_str, "Auto Assigned") != 0)) ||
		(!inet_address_valid (src_addr) && (strcmp (src_addr_str, "Auto Assigned") != 0)))
		{
		/* Record the reason for failure. Will be used in DES log 	*/
		/* and route browser.										*/
		*reason_sptr = "Invalid source and/or destination address";

		/* Free up the memory associated with any valid addresses.	*/
		inet_address_destroy (dest_addr);
		inet_address_destroy (src_addr);
		dest_addr = INETC_ADDRESS_INVALID;
		src_addr = INETC_ADDRESS_INVALID;
		}

	/* If the addresses have been specified manually and they 		*/
	/* belong to different families, return failure.				*/
	else if (((inet_address_family_get (&src_addr) == InetC_Addr_Family_v6) && (inet_address_family_get (&dest_addr) == InetC_Addr_Family_v4)) ||
			((inet_address_family_get (&src_addr) == InetC_Addr_Family_v4) && (inet_address_family_get (&dest_addr) == InetC_Addr_Family_v6)))
		{
		/* Record the reason for failure. Will be used in DES log 	*/
		/* and route browser.										*/
		*reason_sptr = "Source and destination belong to different IP versions";

		/* Free up the memory associated with any valid addresses.	*/
		inet_address_destroy (dest_addr);
		inet_address_destroy (src_addr);
		dest_addr = INETC_ADDRESS_INVALID;
		src_addr = INETC_ADDRESS_INVALID;
		}
	else
		{
		/* Call the function that will resolve the addresses for the	*/
		/* source and destination. Resolution MAY be required even if 	*/
		/* the user has selected specific addresses - if the address	*/
		/* selected is an IPv6 address, it may be in EUI-64 format, in	*/
		/* which case it corresponds to only the first 64 bits and not	*/
		/* the complete address.										*/	

		src_objid = op_topo_assoc (demand_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_NDFIX, 0);
		dest_objid = op_topo_assoc (demand_objid, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_NDFIX, 0);
	
		address_status = inet_support_conv_addresses_choose (src_objid, dest_objid, &src_addr, &dest_addr);

		if (OPC_COMPCODE_FAILURE == address_status)
			*reason_sptr = "Unable to obtain valid source and/or destination address from a single IP version";
		}

	if (!inet_address_valid (src_addr) || !inet_address_valid (dest_addr))
		{
		/* This is also a good place to add an entry to the summary log message		*/
		/* that lists misconfigured demands.										*/	
		ip_support_invalid_demand_log_write (demand_objid, *reason_sptr);
		
		/* There is no need to process actual source and actual destination since	*/
		/* this flow is never going to flow. 										*/
		if (op_prg_odb_ltrace_active ("demand_info"))
			{
			op_ima_obj_attr_get_str (demand_objid, "name", 512, demand_name);
			op_prg_odb_print_major (demand_name, "Invalid demand source and destination", *reason_sptr, OPC_NIL);
			}
		ip_conv_info_ptr->src_addr = INETC_ADDRESS_INVALID;
		ip_conv_info_ptr->dest_addr = INETC_ADDRESS_INVALID;
		
		FRET (OPC_COMPCODE_FAILURE);
		}

	/* Check if the source/destination address is a v6 link-local address. This is 	*/
	/* not an error condition, since the demand will be successful inside a single	*/
	/* IP subnet. But we will warn the user that such demands may not work if 		*/
	/* multiple IP subnets are present.												*/
	if (inet_addr_is_ipv6_link_local (src_addr) || inet_addr_is_ipv6_link_local (dest_addr))
		{
		char	src_dest_str [64];
		strcpy (src_dest_str, "");
		
		if (inet_addr_is_ipv6_link_local (src_addr))
			strcat (src_dest_str, "Source \t");

		if (inet_addr_is_ipv6_link_local (dest_addr))
			strcat (src_dest_str, "Destination");
		
		ip_support_demand_v6_ll_endpoint_log_write (demand_objid, src_dest_str);
		}

	/* Read actual source and actual destination and resolve them if necessary.	*/
	op_ima_obj_attr_get_str (demand_objid, "Actual Source IP Address", 128, src_addr_str);
	op_ima_obj_attr_get_str (demand_objid, "Actual Destination IP Address", 128, dest_addr_str);

	/* In most cases, these values will be set to "Same as Source/Destination.	*/
	/* So we will check for this case first.									*/
	if (strcmp (src_addr_str, "Same As Source") == 0)
		actual_src_addr = inet_address_copy (src_addr);
	else
		{
		actual_src_addr = ip_support_demand_address_create (src_addr_str);

		/* If this is an invalid value, reset this to the src address.	*/
		if (!inet_address_valid (actual_src_addr) || 
			(inet_address_family_get (&actual_src_addr) != inet_address_family_get (&src_addr)))
			{
			ip_support_invalid_actual_addr_demand_log_write (demand_objid, "Actual Source IP Address", src_addr_str);
			actual_src_addr = inet_address_copy (src_addr);
			}
		}

	/* Do the same for the actual destination too.	*/
	if (strcmp (dest_addr_str, "Same As Destination") == 0)
		actual_dest_addr = inet_address_copy (dest_addr);
	else
		{
		actual_dest_addr = ip_support_demand_address_create (dest_addr_str);

		/* If this is an invalid value, reset this to the dest address.	*/
		if (!inet_address_valid (actual_dest_addr) ||
			(inet_address_family_get (&actual_dest_addr) != inet_address_family_get (&dest_addr)))
			{
			ip_support_invalid_actual_addr_demand_log_write (demand_objid, "Actual Destination IP Address", dest_addr_str);
			actual_dest_addr = inet_address_copy (dest_addr);
			}
		}

	ip_conv_info_ptr->src_addr = src_addr;
	ip_conv_info_ptr->dest_addr = dest_addr;
	ip_conv_info_ptr->actual_src_addr = actual_src_addr;
	ip_conv_info_ptr->actual_dest_addr = actual_dest_addr;

#ifndef OPD_NO_DEBUG
	if (op_prg_odb_ltrace_active ("demand_info"))
		{
		op_ima_obj_attr_get_str (demand_objid, "name", 512, demand_name);

		inet_address_print (src_addr_str, src_addr);
		inet_address_print (dest_addr_str, dest_addr);
		inet_address_print (actual_src_addr_str, src_addr);
		inet_address_print (actual_dest_addr_str, dest_addr);
		
		op_prg_odb_print_major (demand_name, "Source/Dest Info", src_addr_str, dest_addr_str,
			actual_src_addr_str, actual_dest_addr_str, OPC_NIL);
		}
#endif

	FRET (OPC_COMPCODE_SUCCESS);
	}

DLLEXPORT Compcode
ip_support_mcast_demand_info_read (IpT_Conversation_Info* ip_conv_info_ptr, Objid demand_objid, const char** reason_sptr)
	{
	char						src_addr_str [128], dest_addr_str [128], demand_name [512], actual_src_addr_str [128], actual_dest_addr_str [128];
	Objid						src_objid;
	InetT_Address				src_addr, dest_addr, actual_src_addr;

	/** Function used to resolve end-points of multicast demands.	**/
	/** Destination address must be explicitly set to a multicast	**/
	/** address. Source address may be set to Auto-assigned.		**/
	FIN (ip_support_mcast_demand_info_read ());
	
	op_ima_obj_attr_get_str (demand_objid, "Source IP Address", 128, src_addr_str);
	op_ima_obj_attr_get_str (demand_objid, "Destination IP Address", 128, dest_addr_str);

	src_addr = ip_support_demand_address_create (src_addr_str);
	dest_addr = ip_support_demand_address_create (dest_addr_str);

	/* Source address must be an IPv4 address or "Auto Assigned".		*/
	/* Destination must be an IPv4 multicast address. IPv6 multicast	*/
	/* is not yet supported in DES.										*/	
	if (((inet_address_family_get (&src_addr) != InetC_Addr_Family_v4) && (strcmp (src_addr_str, "Auto Assigned") != 0)) ||
		((inet_address_family_get (&dest_addr) != InetC_Addr_Family_v4) || !inet_address_is_multicast (dest_addr)))
		{
		/* Record the reason for failure. Will be used in DES log 	*/
		/* and route browser.										*/
		*reason_sptr = "Invalid source and/or destination address";

		/* Free up the memory associated with any valid addresses.	*/
		inet_address_destroy (dest_addr);
		inet_address_destroy (src_addr);
		dest_addr = INETC_ADDRESS_INVALID;
		src_addr = INETC_ADDRESS_INVALID;
		FRET (OPC_COMPCODE_FAILURE);
		}

	/* If source address is set to Auto-assigned, pick an IPv4 address.	*/
	if (strcmp (src_addr_str, "Auto Assigned") == 0)
		{
		src_objid = op_topo_assoc (demand_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_NDFIX, 0);
		src_addr = inet_support_address_from_node_id_get (src_objid, InetC_Addr_Family_v4);
		}
	
	if (!inet_address_valid (src_addr) || !inet_address_valid (dest_addr))
		{
		/* This is also a good place to add an entry to the summary log message		*/
		/* that lists misconfigured demands.										*/	
		ip_support_invalid_demand_log_write (demand_objid, *reason_sptr);
		
		/* There is no need to process actual source and actual destination since	*/
		/* this flow is never going to flow. 										*/
		if (op_prg_odb_ltrace_active ("demand_info"))
			{
			op_ima_obj_attr_get_str (demand_objid, "name", 512, demand_name);
			op_prg_odb_print_major (demand_name, "Invalid demand source and destination", *reason_sptr, OPC_NIL);
			}
		ip_conv_info_ptr->src_addr = INETC_ADDRESS_INVALID;
		ip_conv_info_ptr->dest_addr = INETC_ADDRESS_INVALID;
		
		FRET (OPC_COMPCODE_FAILURE);
		}

	/* Read actual source and resolve it if necessary.	*/
	op_ima_obj_attr_get_str (demand_objid, "Actual Source IP Address", 128, src_addr_str);

	/* In most cases, this will be set to "Same as Source.	*/
	/* So we will check for this case first.				*/
	if (strcmp (src_addr_str, "Same As Source") == 0)
		actual_src_addr = inet_address_copy (src_addr);
	else
		{
		actual_src_addr = ip_support_demand_address_create (src_addr_str);

		/* If this is an invalid value, reset this to the src address.	*/
		if (!inet_address_valid (actual_src_addr) || 
			(inet_address_family_get (&actual_src_addr) != inet_address_family_get (&src_addr)))
			{
			ip_support_invalid_actual_addr_demand_log_write (demand_objid, "Actual Source IP Address", src_addr_str);
			actual_src_addr = inet_address_copy (src_addr);
			}
		}

	ip_conv_info_ptr->src_addr = src_addr;
	ip_conv_info_ptr->dest_addr = dest_addr;
	ip_conv_info_ptr->actual_src_addr = actual_src_addr;
	ip_conv_info_ptr->actual_dest_addr = dest_addr;

#ifndef OPD_NO_DEBUG
	if (op_prg_odb_ltrace_active ("demand_info"))
		{
		op_ima_obj_attr_get_str (demand_objid, "name", 512, demand_name);

		inet_address_print (src_addr_str, src_addr);
		inet_address_print (dest_addr_str, dest_addr);
		inet_address_print (actual_src_addr_str, src_addr);
		inet_address_print (actual_dest_addr_str, dest_addr);
		
		op_prg_odb_print_major (demand_name, "Source/Dest Info", src_addr_str, dest_addr_str,
			actual_src_addr_str, actual_dest_addr_str, OPC_NIL);
		}
#endif

	FRET (OPC_COMPCODE_SUCCESS);
	}

static void
ip_support_invalid_demand_log_write (Objid demand_objid, const char* reason_str)
	{
	static OmsT_Log_Handle		log_handle = OMSC_LOG_HANDLE_INVALID;
	char 						msg [1024], demand_name [512];

	FIN (ip_support_invalid_demand_log_write ());
			
	if (OMSC_LOG_HANDLE_INVALID == log_handle)
		{
		/* Create a log handle with an appropriate header.	*/

		strcpy (msg, "The following demands were not routed due to misconfiguration:\n"
					 "==============================================================\n\n");
		
		log_handle = oms_log_handle_create (OpC_Log_Category_Configuration,
											   	"IP" /* class */,  
												"Demands" /* sub-class */, 
												1000 /* no. of entries (arbitrary) */,
												OPC_INTRPT_SCHED_CALL_ENDSIM /* log dump time */,
												msg /* header */, 
												"" /* footer */);
		}

	/* Create the message string containing demand name and reason.	*/
	op_ima_obj_attr_get_str (demand_objid, "name", 512, demand_name);
	oms_log_message_append (log_handle, "Demand: %s \n"
										"Reason: %s \n\n", demand_name, reason_str);

	FOUT;
	}

static void 
ip_support_invalid_actual_addr_demand_log_write (Objid demand_objid, const char* src_dest, const char* addr)
	{
	static OmsT_Log_Handle		log_handle = OMSC_LOG_HANDLE_INVALID;
	char 						msg [1024], demand_name [512];

	FIN (ip_support_invalid_actual_addr_demand_log_write ());

	if (OMSC_LOG_HANDLE_INVALID == log_handle)
		{
		/* Create a log handle with an appropriate header.	*/

		strcpy (msg, "The following Actual Source/Destination IP Address values\n"
		   			 "are not valid, or belong to a version different from the \n"
					 "Source/Destination IP Address configuration. These values\n"
					 "will be set to the addresses resolved for the Source/Destination\n"
					 "IP Addresses. Packet filters and route maps will NOT use \n"
					 "the configured Actual Source/Destination IP Address values.\n"
					"=============================================================\n\n");
		
		log_handle = oms_log_handle_create (OpC_Log_Category_Configuration,
											   	"IP" /* class */,  
												"Demands" /* sub-class */, 
												1000 /* no. of entries (arbitrary) */,
												OPC_INTRPT_SCHED_CALL_ENDSIM /* log dump time */,
												msg /* header */, 
												"" /* footer */);
		}
	/* Create the message string containing demand name and address.	*/
	op_ima_obj_attr_get_str (demand_objid, "name", 512, demand_name);
	oms_log_message_append (log_handle, "Demand: %s \t %s: %s\n", demand_name, src_dest, addr);

	FOUT;
	}
	
static void
ip_support_demand_v6_ll_endpoint_log_write (Objid demand_objid, const char* src_dest_str)
	{
	static OmsT_Log_Handle		log_handle = OMSC_LOG_HANDLE_INVALID;
	char 						msg [1024], demand_name [512];

	FIN (ip_support_demand_v6_ll_endpoint_log_write ());

	if (OMSC_LOG_HANDLE_INVALID == log_handle)
		{
		/* Create a log handle with an appropriate header.	*/

		strcpy (msg, "The following demands are using IPv6 link-local addresses in\n"
					"the source and/or destination fields. These demands will not	\n"
					"be successful if the source and destination belong to different \n"
					"IP subnets. \n"
					"\n"
					"REASON(S):\n"
 					"(1) The source and/or destination nodes do not have IPv6 gobal \n"
					"	 addresses configured on them. \n"
					"\n"
					"SUGGESTION(S):\n"
					"(1) Configure global addresses using the auto-addressing utility \n"
					"    present under Protocols / IP / Addressing. At the very least, \n"
					" 	 IPv6 addresses must be assigned to all router interfaces.  \n"
					" 	 Hosts can auto-compute their addresses from router \n"	
					"    advertisements.\n\n\n"				
					"     Demand Name                Link-Local Address on \n"
					"     ===========                =====================\n\n");
		
		log_handle = oms_log_handle_create (OpC_Log_Category_Configuration,
											   	"IP" /* class */,  
												"Demands" /* sub-class */, 
												1000 /* no. of entries (arbitrary) */,
												OPC_INTRPT_SCHED_CALL_ENDSIM /* log dump time */,
												msg /* header */, 
												"" /* footer */);
		}
	/* Create the message string containing demand name and address.	*/
	op_ima_obj_attr_get_str (demand_objid, "name", 512, demand_name);
	oms_log_message_append (log_handle, "    %-21s          %s\n", demand_name, src_dest_str);

	FOUT;
	}

	
DLLEXPORT void
ip_support_ip_pkt_socket_info_contents_destroy (IpT_Pkt_Socket_Info* socket_info_ptr)
	{
	/* Only source and dest addresses are dynamic memory.	*/
	FIN (ip_support_ip_pkt_socket_info_contents_destroy ());

	inet_address_destroy (socket_info_ptr->source_address);
	inet_address_destroy (socket_info_ptr->dest_address);

	FOUT;
	}

DLLEXPORT void
ip_support_demand_addresses_reresolve_if_v6ll (IpT_Conversation_Info* ip_conv_info_ptr, Objid demand_objid)
	{
	Objid		src_objid, dest_objid;
	/** Resolve source/dest addresses again if they are link-local	**/
	/** v6 addrs, in the hopes of finding a global address.			**/
	FIN (ip_support_demand_addresses_reresolve_if_v6ll ());


	if (inet_addr_is_ipv6_link_local (ip_conv_info_ptr->dest_addr) ||
		inet_addr_is_ipv6_link_local (ip_conv_info_ptr->src_addr))
		{
		if (op_prg_odb_ltrace_active ("demand_info"))
			{
			op_prg_odb_print_major ("Reresolving ll addresses", "Original addresses", OPC_NIL);
			inet_address_print_debug (&ip_conv_info_ptr->src_addr);
			inet_address_print_debug (&ip_conv_info_ptr->dest_addr);
			}

		if (inet_addr_is_ipv6_link_local (ip_conv_info_ptr->dest_addr))
			{
			if (inet_address_equal (ip_conv_info_ptr->dest_addr, ip_conv_info_ptr->actual_dest_addr))
				{
				inet_address_destroy (ip_conv_info_ptr->actual_dest_addr);
				ip_conv_info_ptr->actual_dest_addr = INETC_ADDRESS_INVALID;
				}

			inet_address_destroy (ip_conv_info_ptr->dest_addr);
			ip_conv_info_ptr->dest_addr = INETC_ADDRESS_INVALID;
			}
		if (inet_addr_is_ipv6_link_local (ip_conv_info_ptr->src_addr))
			{
			if (inet_address_equal (ip_conv_info_ptr->src_addr, ip_conv_info_ptr->actual_src_addr))
				{
				inet_address_destroy (ip_conv_info_ptr->actual_src_addr);
				ip_conv_info_ptr->actual_src_addr = INETC_ADDRESS_INVALID;
				}
			
			inet_address_destroy (ip_conv_info_ptr->src_addr);
			ip_conv_info_ptr->src_addr = INETC_ADDRESS_INVALID;
			}

		src_objid = op_topo_assoc (demand_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_NDFIX, 0);
		dest_objid = op_topo_assoc (demand_objid, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_NDFIX, 0);
		inet_support_conv_addresses_choose (src_objid, dest_objid, &ip_conv_info_ptr->src_addr,
			&ip_conv_info_ptr->dest_addr);

		if (!inet_address_valid (ip_conv_info_ptr->actual_src_addr))
			ip_conv_info_ptr->actual_src_addr = inet_address_copy (ip_conv_info_ptr->src_addr);
		
		if (!inet_address_valid (ip_conv_info_ptr->actual_dest_addr))
			ip_conv_info_ptr->actual_dest_addr = inet_address_copy (ip_conv_info_ptr->dest_addr);

		if (op_prg_odb_ltrace_active ("demand_info"))
			{
			op_prg_odb_print_major ("Final addresses", OPC_NIL);
			inet_address_print_debug (&ip_conv_info_ptr->src_addr);
			inet_address_print_debug (&ip_conv_info_ptr->dest_addr);
			}

		}

	FOUT;
	}

DLLEXPORT void
ip_support_dual_msfc_devices_exist_status_set (void)
	{
	FIN (ip_support_dual_msfc_devices_exist_status_set ());

	IpI_Dual_Msfc_Devices_Exist = OPC_TRUE;

	FOUT;
	}
	
DLLEXPORT Boolean
ip_support_dual_msfc_devices_exist (void)
	{
	FIN	(ip_support_dual_msfc_devices_exist());

	FRET (IpI_Dual_Msfc_Devices_Exist);
	}

DLLEXPORT Boolean
ip_support_address_is_msfc_alt_addr (IpT_Address addr, char* node_name, char* intf_name)
	{
	InetT_Address 			inet_addr;
	IpT_Rte_Module_Data*	iprmd_ptr;
	IpT_Interface_Info*		intf_info_ptr;
	int						intf_index;
	Boolean					is_alt_intf;
	
	FIN (ip_support_address_is_msfc_alt_addr ());

	/* If there are no MSFC devices in the network, this cannot be an ALT address.	*/
	if (OPC_FALSE == IpI_Dual_Msfc_Devices_Exist)
		FRET (OPC_FALSE);

	/* We need an inet address to use IP API.	*/
	inet_addr = inet_address_from_ipv4_address_create (addr);

	/* All info is present in the module data.	*/
	iprmd_ptr = ip_support_module_data_get (inet_support_node_id_from_ip_address_get (inet_addr));

	/* If the node is not a dual MSFC, the address cannot be an alt address.	*/
	if (!ip_node_is_dual_msfc_in_drm (iprmd_ptr))
		FRET (OPC_FALSE);

	/* Get the interface that has this address configured on it.	*/
	/* No need to check the return value of this function. If the	*/
	/* function won't return TRUE, then we have bigger problems.	*/	
	inet_rte_is_local_address (inet_addr, iprmd_ptr, &intf_index);
	
	intf_info_ptr = inet_rte_intf_tbl_access (iprmd_ptr, intf_index);

	is_alt_intf = ip_rte_intf_is_msfc_alt (intf_info_ptr);
		
	if (is_alt_intf)
		{
		/* Calling function may have requested for additional information	*/
		/* for logging purposes.											*/
		if (OPC_NIL != node_name)
			strcpy (node_name, iprmd_ptr->node_name);

		if (OPC_NIL != intf_name)
			{
			char*	last_hyphen_ptr;
			strcpy (intf_name, intf_info_ptr->full_name);
			/* Remove the "-ALT" suffix that has been added by the simulation. */
			last_hyphen_ptr = strrchr (intf_name, '-');
			*last_hyphen_ptr = '\0';
			}
		}
		

	FRET (is_alt_intf);
	}
