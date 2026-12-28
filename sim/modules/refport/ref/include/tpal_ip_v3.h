/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/tpal_ip_v3.h (2244 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/* tpal_ip.h: TPAL <-> IP address map interface */
/****************************************/
/*		  Copyright (c) 1995-2008		*/
/*		by OPNET Technologies, Inc.		*/
/*		(A Delaware Corporation)		*/
/*	7255 Woodmont Av., Suite 250  		*/
/*     Bethesda, MD 20814, U.S.A.       */
/*			All Rights Reserved.		*/
/****************************************/

#ifndef TPAL_IP_H
#define TPAL_IP_H

#if defined (__cplusplus)
extern "C" {
#endif

#include <ip_addr_v4.h>
#include <ip_rte_v4.h>

/***** Type definitions *****/

/* TpalT_Ip_Addr_Map: Map between TPAL and IP addresses. */
typedef struct
	{
	char*				tpal_addr;
	char*				hier_net;
	InetT_Address		ipv4_addr;
	InetT_Address		ipv6_addr;
	List*				ip_addr_info_lptr; /* List of IP prefixes for a given tpal addr */
	Objid				tpal_objid;
	int					stream_index;
	} TpalT_Ip_Addr_Map;

/* TpalT_Ip_Mode: Used to decide whether to choose an	*/
/* IPv4 address or an IPv6 address. Currently the 		*/
/* structure just stores the 'mode' of the node. i.e	*/
/* whether it supports IPv4 only, IPv6 only or both.	*/
/* The algorithm works like this. If both nodes support */
/* IPv6, pick IPv6. Otherwise pick the one supported 	*/
/* by both the nodes. In future this structure may be	*/
/* enhanced to store additonal information required for	*/
/* for a more complicated user specified algorithm.		*/
typedef IpT_Interface_Mode TpalT_Ip_Mode;

/***** Function declarations *****/
TpalT_Ip_Mode			tpal_ip_mode_get (Objid node_objid);
Boolean					tpal_ip_modes_are_compatible (TpalT_Ip_Mode mode1, TpalT_Ip_Mode mode2);
TpalT_Ip_Addr_Map*		tpal_ip_addr_register (char* tpal_addr, Objid node_objid, 
							Boolean* ip_addr_found, TpalT_Ip_Mode* ip_mode_ptr);
TpalT_Ip_Addr_Map*		tpal_ip_addr_from_name (const char* tpal_addr, const TpalT_Ip_Mode* ip_mode_ptr,
							InetT_Address* ip_addr_ptr);
TpalT_Ip_Addr_Map*		tpal_ip_addr_to_name (InetT_Address ip_addr);
void					tpal_ip_addr_map_print (void);
void 					tpal_ip_error (const char * msg);
void					tpal_ip_address_add (Objid node_objid, InetT_Address ip_address, Boolean make_primary);
void					tpal_dynamic_ip_address_remove (Objid node_objid, InetT_Address ip_address);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif
