/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/ipv6_extension_headers_sup.h (3241 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/* mipv6_extension_headers_sup.h: Header file for MIPv6 */
/* EXtension Headers processing.					   	*/

/****************************************/
/*      Copyright (c) 2004-2008       */
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*          Bethesda, MD, U.S.A.        */
/*       All Rights Reserved.           */
/****************************************/

#ifndef _IPV6_EXTENSION_HEADERS_SUP_H_INCL_
#define _IPV6_EXTENSION_HEADERS_SUP_H_INCL_

#include <ip_dgram_sup.h>
#include <mipv6_defs.h>
#include <ipv6_extension_headers_defs.h>
#include <opnet.h>
#include <ip_addr_v4.h>

/* Check if the list pointer used to store the IPv6	*/
/* extension headers is not Nil.					*/
#define	ipv6_extension_header_exists(_pk_fd_ptr) ((Boolean) ((_pk_fd_ptr)->ipv6_extension_hdr_info_ptr != OPC_NIL)) 
#define	ipv6_extension_header_list_get(_pk_fd_ptr) ((List *) ((_pk_fd_ptr)->ipv6_extension_hdr_info_ptr->headers_lptr)) 

EXTERN_C_BEGIN
	

Mipv6T_Mobility_Msg*		mipv6_mob_msg_copy (Ipv6T_Mobility_Hdr_Info* src_mob_hdr_ptr);
void 						ipv6_extension_header_package_init (void);
Boolean						ipv6_protocol_is_extension_header (IpT_Protocol_Type protocol);
Boolean						ipv6_extension_header_process (IpT_Rte_Module_Data* module_data_ptr, Packet **pkpptr, IpT_Dgram_Fields** pk_fd_pptr, IpT_Rte_Ind_Ici_Fields** intf_ici_fdstruct_pptr, Boolean from_tunnel);
void						ipv6_mobility_header_process (IpT_Rte_Module_Data* module_data_ptr, Packet *pkptr, IpT_Rte_Ind_Ici_Fields* intf_ici_fdstruct_ptr);
Ipv6T_Mobility_Hdr_Info*	ipv6_mobility_header_create (Mipv6T_Mobity_Hdr_Type mh_type);
Ipv6T_Mobility_Hdr_Info*	ipv6_mobility_header_copy (Ipv6T_Mobility_Hdr_Info* src_mob_hdr_ptr);
void						ipv6_routing_header_process  (IpT_Dgram_Fields** pkt_fields_pptr);
Ipv6T_Routing_Hdr_Info*		ipv6_routing_header_create (IpT_Protocol_Type next_hdr, InetT_Address address);
Ipv6T_Routing_Hdr_Info*		ipv6_routing_header_copy (Ipv6T_Routing_Hdr_Info* src_routing_hdr_ptr);
void						ipv6_destination_header_process  (IpT_Dgram_Fields** pkt_fields_pptr);
Ipv6T_Destination_Hdr_Info*	ipv6_destination_header_create (IpT_Protocol_Type next_hdr, InetT_Address address);
Ipv6T_Destination_Hdr_Info*	ipv6_destination_header_copy (Ipv6T_Destination_Hdr_Info* src_destination_hdr_ptr);
void 						ipv6_destination_header_destroy (Ipv6T_Destination_Hdr_Info** dest_hdr_info_pptr);
void						ipv6_routing_header_destroy (Ipv6T_Routing_Hdr_Info** route_hdr_info_pptr);
void						ipv6_mobility_header_destroy (Ipv6T_Mobility_Hdr_Info** src_mob_hdr_pptr);
void						ipv6_routing_hdr_insert  (Packet** pkpptr, IpT_Dgram_Fields** pkt_fields_pptr, InetT_Address dest_address);
void						ipv6_destination_hdr_insert (Packet** pkpptr, IpT_Dgram_Fields** pkt_fields_pptr, InetT_Address src_address);
Mipv6T_Bind_Update_Entry_Status		mipv6_bind_update_entry_status_get (IpT_Rte_Module_Data* iprmd_ptr, InetT_Address bind_address);
void						ipv6_mobility_hdr_insert (IpT_Dgram_Fields* ip_dgram_fd_ptr, Ipv6T_Mobility_Hdr_Info* mob_hdr_ptr);
int							ipv6_extension_header_list_size_get (IpT_Dgram_Fields* pk_fd_ptr);
EXTERN_C_END

#endif /* #ifndef _IPV6_EXTENSION_HEADERS_SUP_H_INCL_ */



