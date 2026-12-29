/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/tpal_notif_log_support.h (2235 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of traffic_engine, taken in by the bulk import (sim/tools/opnet/bulk_import.py).
 */
/** tpal_notif_log_support.h					**/
/** Transport Protocol Adaptation Layer Model	**/
/**	Suite support package for simulation 		**/
/**	notification logging.						**/

/****************************************/
/*      Copyright (c) 1987-2008		*/
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

#ifndef TPAL_LOG_H
#define TPAL_LOG_H


#if defined (__cplusplus)
extern "C" {
#endif

/** Function Declarations.		**/
void		tpal_notification_log_init (void);
void		tpal_auto_addr_dup_log_write (const char* tpal_addr, Objid other_module);
void		tpal_reg_prot_unsupport_log_write (const char* protocol, const char* app_name);
void		tpal_open_prot_unsupport_log_write (const char* protocol, const char* app_name);
void		tpal_random_host_not_found_log_write (const char* random_host, const char* app_name, 
											TpalT_Port port, const char* protocol);
void		tpal_host_not_found_log_write (const char* host_name, const char* app_name, 
											TpalT_Port port, const char* protocol);
void		tpal_remote_host_set_to_random_log_write (const char* app_name);
void		tpal_no_active_port_log_write (int port, const char* protocol, const char* host);
void		tpal_bad_prot_ind_log_write (const char* protocol, Objid source);
void		tpal_bad_source_ind_log_write (Objid source);
void		tpal_open_failed_log_write (const char* protocol);
void		tpal_no_ip_log_write (void);
void		tpal_multi_ip_log_write (void);
void		tpal_multi_ip_addr_log_write (const char* ip_address);
void		tpal_no_tpal_addr_log_write (const char* protocol);
void		tpal_port_unavail_log_write (const char* protocol);
void		tpal_tcp_no_sess_log_write (int conn_id);
void		tpal_tcp_stat_match_log_write (void);
void		tpal_tcp_active_passive_log_write (void);
void		tpal_tcp_closed_send_log_write (void);
void		tpal_tcp_unconf_send_log_write (void);
void		tpal_tcp_tpal_unknown_log_write (InetT_Address ip_addr);
void		tpal_tcp_no_multicast_support_log_write (const char* serv_name);


#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif /* TPAL_LOG_H */
