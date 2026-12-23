/* PROVENANCE: this file is the reference's own, taken VERBATIM and unmodified.
 *   source: OPNET Modeler 14.5 standard model library, ip/ip_vpn_support.ex.c
 *   size:   1649 bytes, dated 2008-01-21
 *   taken:  2026-12-23
 * Everything below this header is the reference's; nothing in it is our work. Use of the
 * reference's source is permitted for this project (sim/CONTRACT.md), on the condition that
 * its provenance is marked, which is what this header is for.
 *
 * The global list of VPN tunnel descriptors (`ip_vpn_list_ptr`) and the constructor of one. Needed by ip/ip_vpn_config.pr.m.
 */
/** ip_vpn_support.ex.c								**/
/** File that defines data structures and constants	**/

/*****************************************************/
/*           Copyright (c) 1987-2008                 */  
/*          by OPNET Technology, Inc.                */  
/*            (A Delaware Corporation)               */  
/*        7255 Woodmont Av., Suite 250              */  
/*     Bethesda, MD 20814, U.S.A.       */
/*              All Rights Reserved.                 */  
/*****************************************************/
#include "ip_vpn_support.h"
#include <string.h>

List* ip_vpn_list_ptr;               /* The global list of tunnel descriptors.       */

VpnT_Tunnel_Desc* oms_ip_vpn_conf_tunnel_create()
	{
	VpnT_Tunnel_Desc* 		tunnel_ptr;
	/** Create an empty tunnel descriptor. Initialize all values to **/
	/** invalid values.                                             **/

	FIN (oms_ip_vpn_conf_tunnel_create ());
    
	tunnel_ptr = (VpnT_Tunnel_Desc *)op_prg_mem_alloc (sizeof (VpnT_Tunnel_Desc));

	/* Initialize all values to invalid */
	tunnel_ptr->src_ip      = inet_address_copy (INETC_ADDRESS_INVALID);
	tunnel_ptr->dest_ip     = inet_address_copy (INETC_ADDRESS_INVALID);
	tunnel_ptr->src_objid   = OPC_OBJID_INVALID;
	tunnel_ptr->dest_objid  = OPC_OBJID_INVALID;
	strcpy (tunnel_ptr->src_name,  "\0");
	strcpy (tunnel_ptr->dest_name, "\0");
	tunnel_ptr->mode        = VpnC_Tunnel_Mode_Invalid;
	tunnel_ptr->delay       = OPC_NIL;
	tunnel_ptr->client_lptr = OPC_NIL;
	tunnel_ptr->background  = OPC_NIL;
	tunnel_ptr->conn_id_src = OPC_INT_INVALID;
	tunnel_ptr->conn_id_dest= OPC_INT_INVALID;

	FRET (tunnel_ptr);
	}
