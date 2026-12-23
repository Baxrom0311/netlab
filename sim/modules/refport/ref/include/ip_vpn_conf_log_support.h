/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/ip_vpn_conf_log_support.h (1526 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * Declares ip/ip_vpn_conf_log_support.ex.c, for ip/ip_vpn_config.pr.m.
 */
/* ip_vpn_conf_log_support.h */
/* Notification logging for IP VPN Configuration */

/****************************************/
/*      Copyright (c) 1987-2008		*/
/*            by MIL 3, Inc.           	*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

#ifndef _H_OMS_IP_VPN_CONF_LOG_SUPPORT_
#define _H_OMS_IP_VPN_CONF_LOG_SUPPORT_

/***** Includes *****/
#include <opnet.h>
#include "ip_addr_v4.h"

#if defined (__cplusplus)
extern "C" {
#endif

/* Configuration log support */
void 	   ip_vpn_conf_notif_log_init ();
void 	   ip_vpn_conf_not_connected_log_write (Objid node_objid, const char* name);
void 	   ip_vpn_conf_src_dest_ip_invalid_log_write (const char*, InetT_Address, const char*, InetT_Address);
void	   ip_vpn_conf_no_client_log_write ();
void	   ip_vpn_conf_client_instream_invalid_log_write (const char* src_name, const char* client_name, int id);
void       ip_vpn_conf_multiple_link_log_write (Objid, Objid, int);	
void       ip_vpn_conf_exceeding_max_num_tunnel_log_write (const char* src_name, const char* dest_name,int max_num_tunnel);

/* Tunneling log support */
void	ip_vpn_tunneling_log_init ();
void	ip_vpn_dup_client_warning_log_write (void*);
void	ip_vpn_datagram_field_error_log_write ();
void 	ip_vpn_packet_segment_log_write (const char*, const char*);

#if defined (__cplusplus)
} /* end of extern "C" { */
#endif
#endif
