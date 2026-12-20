/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/ipv6_extension_headers_defs.h (1777 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/* ipv6_extension_headers_defs.h: Header file for MIPv6 */
/* Extension Headers processing.					   	*/

/****************************************/
/*      Copyright (c) 2004-2008       */
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*          Bethesda, MD, U.S.A.        */
/*       All Rights Reserved.           */
/****************************************/

#ifndef _IPV6_EXTENSION_HEADERS_DEFS_H_
#define _IPV6_EXTENSION_HEADERS_DEFS_H_

#include <opnet.h>
#include <mipv6_support.h>
#include <ip_addr_v4.h>

EXTERN_C_BEGIN
	
/* Data structure that represents the mobility	*/
/* header body.									*/
typedef struct Ipv6T_Mobility_Hdr_Info
	{
	IpT_Protocol_Type			next_hdr;
	Mipv6T_Mobity_Hdr_Type		mh_type;		/* Mobility header	*/
												/* type.			*/	
	Mipv6T_Mobility_Msg			msg_data;		/* Actual mobility	*/
												/* message.			*/
	} Ipv6T_Mobility_Hdr_Info;

/* Routing header infromation.					*/
typedef struct Ipv6T_Routing_Hdr_Info
	{

	IpT_Protocol_Type	next_hdr;
	OpT_uInt8			routing_type;
	InetT_Address		home_address;
	} Ipv6T_Routing_Hdr_Info;

/* Destination header infromation.				*/
typedef struct Ipv6T_Destination_Hdr_Info
	{
	IpT_Protocol_Type	next_hdr;
	OpT_uInt8			option_type;	/* Use 0xC9 for MIPv6.	*/
	InetT_Address		home_address;	/* Home Address option	*/
										/* (used by MIPv6).		*/
	} Ipv6T_Destination_Hdr_Info;

/* Used by the MIPv6 manager to pass mobility	*/
/* message information to the child.			*/
typedef struct Mipv6T_Mob_Msg_Proc_Comm
	{
	Ipv6T_Mobility_Hdr_Info *mob_hdr_ptr;
	InetT_Address			src_addr;
	InetT_Address			dest_addr;	
	}  Mipv6T_Mob_Msg_Proc_Comm;

EXTERN_C_END

#endif /* #ifndef _IPV6_EXTENSION_HEADERS_DEFS_H_ */



