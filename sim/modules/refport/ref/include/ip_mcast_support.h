/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/ip_mcast_support.h (3435 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/* ip_mcast_support.h: Header file for IP multicasting. */

/****************************************/
/*      Copyright (c) 1987-2008       */
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

#ifndef HEADER_FILE_ip_mcast_support_h
#define HEADER_FILE_ip_mcast_support_h

#include <opnet.h>
#include <ip_addr_v4.h>
#include <ip_rte_support.h>
#include <ip_support.h>

#if defined (__cplusplus)
extern "C" {
#endif

/* Constant Definitions		*/
#define IP_MCAST_NO_PORT									-1
#define IP_MCAST_ALL_INTFS									-1

/* Structure definitions	*/

/* Definition of the data structure containing IP group address information	*/
typedef struct
	{
	InetT_Address	ip_grp_addr; 	/* The IP group address the node has joined	*/
	int				ip_intf;		/* The IP interface on which the node has	*/
									/* joined the IP group 						*/
	int             app_port;		/* The application port on which the node 	*/
	                                /* has joined the IP group.				 	*/
	} InetT_Mcast_Addr_Info;

/* Fucntion prototypes.		*/
void		Inet_Address_Multicast_Register (InetT_Address addr, int ip_intf, int app_port, IpT_Rte_Module_Data* iprmd_ptr);
void		Inet_Address_Multicast_Deregister (InetT_Address addr, int ip_intf, int app_port, IpT_Rte_Module_Data* iprmd_ptr);

InetT_Mcast_Addr_Info *	inet_mcast_addr_info_get (List* list_ptr, InetT_Address ip_grp_addr, int ip_intf, int app_port);

#define		inet_address_multicast_accept(_iprmd_ptr, _addr, _intf, _port) \
				((Boolean) (inet_mcast_addr_info_get ((_iprmd_ptr)->mcast_addr_list_ptr, _addr, _intf, _port) != OPC_NIL))
#define		inet_mcast_dest_addr_is_local(_addr_list, _addr, _intf) \
				((Boolean) (inet_mcast_addr_info_get (_addr_list, _addr, _intf, IP_MCAST_NO_PORT) != OPC_NIL))

/* Macros that can be used by IPv6 protocols	*/
#define		Ipv6_Address_Multicast_Register(_addr, _ipv6_intf, _port, _iprmd_ptr) \
				(Inet_Address_Multicast_Register (_addr, inet_ipv6_intf_index_to_inet_index_convert (_iprmd_ptr, _ipv6_intf), \
												  _port, _iprmd_ptr))
#define		Ipv6_Address_Multicast_Deregister(_addr, _ipv6_intf, _port, _iprmd_ptr) \
				(Inet_Address_Multicast_Deregister (_addr, inet_ipv6_intf_index_to_inet_index_convert (_iprmd_ptr, _ipv6_intf), \
												  _port, _iprmd_ptr))

/* Macros for backward compatibility.	*/
#define		Ip_Address_Multicast_Register(_addr, _intf, _port, _node_objid)	\
				(Inet_Address_Multicast_Register (inet_address_from_ipv4_address_create (_addr), _intf, _port, \
												  ip_support_module_data_get (_node_objid)))
#define		Ip_Address_Multicast_Deregister(_addr, _intf, _port, _node_objid)	\
				(Inet_Address_Multicast_Deregister (inet_address_from_ipv4_address_create (_addr), _intf, _port, \
													ip_support_module_data_get (_node_objid)))
#define		ip_address_multicast_accept(_iprmd_ptr, _addr, _intf, _port) \
				(inet_address_multicast_accept (_iprmd_ptr, inet_address_from_ipv4_address_create (_addr), _intf, _port))
#define		ip_mcast_dest_addr_is_local(_addr_list, _addr, _intf) \
				(inet_mcast_dest_addr_is_local (_addr_list, inet_address_from_ipv4_address_create (_addr), _intf))

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif /* for HEADER_FILE_ip_mcast_support_h */
