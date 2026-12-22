/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/igrp_notif_log_support.h (1805 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of igrp/igrp_notif_log_support.ex.c.
 */
/** igrp_notif_log_support.h				**/
/** IGRP Model Suite support package		**/
/** for simulation notification logging.	**/

/****************************************/
/*		Copyright (c) 1987-2008	    */
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

#ifndef _IGRP_NOTIF_LOG_SUPPORT_H_INCL_
#define	_IGRP_NOTIF_LOG_SUPPORT_H_INCL_

#if defined (__cplusplus)
extern "C" {
#endif

/** Macro definitions.			**/
#define		IGRPC_CONF_LOG_LIMIT	"IGRP Configuration Log Message Limit"
#define		IGRPC_PROTO_LOG_LIMIT	"IGRP Protocol Log Message Limit"
#define		IGRPC_RESULTS_LOG_LIMIT	"IGRP Results Log Message Limit"
#define		IGRPC_LOW_LEV_LOG_LIMIT	"IGRP Low-Level Log Message Limit"

/** Function Declarations.		**/
void igrp_notification_log_init (void);
void igrp_silent_attr_log_write (void);
void igrp_sim_eff_log_write (void);
void igrp_sim_eff_attr_log_write (char* sim_eff_attr_value);
void igrp_invalid_metric_for_route_log_write (IpT_Address dest_addr);
void igrp_timeout_attrs_log_write (void);
void igrp_stop_time_attr_log_write (double update_interval, double stop_time, double new_stop_time);
void igrp_ip_conf_err_log_write (void);
void igrp_timeout_log_write (IgrpT_Destination* dest_ptr, int route_index);
void igrp_dest_timeout_log_write (IgrpT_Destination* dest_ptr);
void igrp_intf_table_attr_log_write (void);
void igrp_subintf_table_attr_log_write (const char* intf_name);
void igrp_clear_rte_table_log_write (void);
void igrp_neg_start_time_log_write (double bad_start_time);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif	/* _IGRP_NOTIF_LOG_SUPPORT_H_INCL_ */

