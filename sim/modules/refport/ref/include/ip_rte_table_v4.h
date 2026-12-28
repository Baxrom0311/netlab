/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/ip_rte_table_v4.h (2236 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/* ip_rte_table_v4.h: Header file for ip_rte_sup_v4.ex.c.  Contains */
/* definitions for static routing tables.                       */


/****************************************/
/*      Copyright (c) 1986-2008       	*/
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef	_IP_RTE_TABLE_V4_H_INCLUDED_
#define _IP_RTE_TABLE_V4_H_INCLUDED_

#include <ip_addr_v4.h>
#include <ip_cmn_rte_table.h>
#include <ip_rte_support.h>

#if defined (__cplusplus)
extern "C" {
#endif

/***** Constants *****/

#define IPC_RTE_TABLE_INVALID			OPC_NIL
#define IPC_RTE_TABLE_ADDR_ANY			"0.0.0.0"
#define IPC_RTE_TABLE_SMASK_CLASS_BASED "Class Based"	
#define InetI_Null0_Next_Hop_Addr	InetI_Default_v4_Addr
#define IpI_Null0_Next_Hop_Addr		IpI_Default_Addr

/* Global variables.	*/
extern char* ip_null0_intf_name;

/***** Procedure Declarations ******/
IpT_Rte_Table*		ip_rte_table_create (IpT_Rte_Module_Data* iprmd_ptr);
void				ip_rte_table_parse (Objid table_objid, IpT_Cmn_Rte_Table* route_table,
						IpT_Rte_Module_Data* iprmd_ptr, InetT_Addr_Family addr_family);

Compcode			ip_rte_table_route_install (IpT_Rte_Table* rte_table, IpT_Cmn_Rte_Table* cmn_rte_table,
						IpT_Dest_Prefix dest_prefix);

IpT_Rte_Info*		ip_dyn_rte_info_create (void);
int					ip_dyn_rte_protocol_obtain (char* rte_protocol_label_ptr);

InetT_Address		 ip_rte_next_hop_address_from_intf_name_get (IpT_Rte_Module_Data* iprmd_ptr, char* intf_name,
						InetT_Addr_Family addr_family, int* intf_index_p);
InetT_Address		ip_rte_next_hop_address_from_intf_get (IpT_Rte_Module_Data* iprmd_ptr,
						IpT_Interface_Info* intf_info_ptr, InetT_Addr_Family addr_family);

Compcode			inet_rte_addr_contained_in_local_networks (InetT_Address lookup_addr, InetT_Addr_Family addr_family, 
						IpT_Cmn_Rte_Table* route_table, IpT_Port_Info* port_info_ptr);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif /* _IP_RTE_TABLE_V4_H_INCLUDED_ */
