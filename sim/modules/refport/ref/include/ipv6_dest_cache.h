/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/ipv6_dest_cache.h (2475 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/* ipv6_dest_cache.h: Header file for IPv6 */
/* Destination Cache.					   */

/****************************************/
/*      Copyright (c) 1987-2008       */
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*          Bethesda, MD, U.S.A.        */
/*       All Rights Reserved.           */
/****************************************/

#ifndef HEADER_FILE_ipv6_dest_cache_h
#define HEADER_FILE_ipv6_dest_cache_h

#include <opnet.h>
#include "ip_addr_v4.h"
#include "ip_rte_v4.h"

EXTERN_C_BEGIN


typedef struct
	{

	Evhandle			entry_timer;	/* Used to call function that will	*/
										/* remove this entry.				*/
	InetT_Address		dest_addr;
	InetT_Address		next_hop;
	IpT_Interface_Info*	intf_ptr;
	int					intf_index;
	int					outstrm;
	} Ipv6T_Dc_Nh_Entry;

typedef struct
	{
	Evhandle			entry_time;

	InetT_Address		rtr_addr;
	} Ipv6T_Dc_Rtr_Entry;

typedef struct
	{
	List*	next_hop_lptr;
	List*	default_rtr_lptr;
	} Ipv6T_Dest_Cache;

typedef Ipv6T_Dest_Cache* Ipv6T_Dest_Cache_Handle;

/* Function will check the destination cache for dest_addr, if its found will set the output_intf_index_ptr, interface_pptr, */
/* outstream, and next hop and then return SUCCESS. If its not found return FAILURE											 */
Compcode	   	ipv6_dest_cache_check (Ipv6T_Dest_Cache* dc_ptr, InetT_Address dest_addr, int* output_intf_index_ptr,
									 IpT_Interface_Info** interface_pptr, int* outstrm, InetT_Address* next_addr_ptr);

/* Create an entry in next_hop_list */
Compcode	   	ipv6_dest_cache_entry_create (Ipv6T_Dest_Cache* dc_ptr, InetT_Address dest_addr, InetT_Address next_hop, 
									IpT_Interface_Info* intf_ptr,int intf_index, int outstrm);

/* Search for a default router entry. IPV6C_ADDRESS_INVALID */
/* will be returned if default router list is empty.		*/
Compcode		ipv6_dest_cache_rtr_find (Ipv6T_Dest_Cache* dc_ptr,  InetT_Address* next_addr_ptr);

/* Create a new entry in default router list */
/* This will be done after router solicitation messages are received */
/* The rtr address is added to the default router list if it is not  */
/* already in it, otherwise, just ignore.                            */
Compcode		ipv6_dest_cache_rtr_entry_add (Ipv6T_Dest_Cache* dc_ptr, InetT_Address rtr_addr);

/* Initialize destination cache */
void			ipv6_dest_cache_init (Ipv6T_Dest_Cache* dc_ptr);


EXTERN_C_END

#endif /* #ifndef HEADER_FILE_ipv6_dest_cache_h */



