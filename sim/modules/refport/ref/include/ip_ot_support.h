/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/ip_ot_support.h (1411 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/** ip_ot_support.h					   **/
/** IP OT support package			   **/
/** for simulation reports generation  **/

/****************************************/
/*		Copyright (c) 1987-2008		*/
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

#ifndef _IP_OT_SUPPORT_H_INCL_
#define	_IP_OT_SUPPORT_H_INCL_

#include <ip_addr_v4.h>
#include <ip_cmn_rte_table.h>
#include <ip_rte_map_support.h>

#if defined (__cplusplus)
extern "C" {
#endif

#define		IPC_DEFAULT_PROCESS_ID	1	
#define		IPC_OT_FILE_CLOSE		-111

void ip_ot_cmn_rte_table_export (IpT_Rte_Module_Data* ip_module_data_ptr, int code);

void ip_ot_vrf_table_export (IpT_Rte_Module_Data* ip_module_data_ptr);

void ip_ot_icmp_route_table_export (Packet* ip_dgram_pkptr, double response_time, 
										InetT_Address dest_addr, char* dest_name, char* src_name);

void ip_ot_security_demand_results_log (Packet* pkt_ptr, char* node_name, 
													Boolean routable, char* filter_name, char* iface_name_str);
char* ip_ot_file_name_get (void);

void ip_security_ot_file_init ();

Compcode	ip_cmn_rte_table_import_from_ot (IpT_Rte_Module_Data* ip_rmd_ptr);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif	/* _IP_OT_SUPPORT_H_INCL_ */


