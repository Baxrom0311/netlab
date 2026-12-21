/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/tr_notif_log_support.h (1604 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of tr/tr_mac_op_v2.pr.c.
 */
/** tr_notif_log_support.h					**/
/** TR Model Suite support package for		**/
/** simulation notification logging.			**/

/****************************************/
/*		Copyright (c) 1987-2008		*/
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

#ifndef _TR_NOTIF_LOG_SUPPORT_H_INCL_
#define	_TR_NOTIF_LOG_SUPPORT_H_INCL_

#include <string.h>
#include "oms_tan.h"

#if defined (__cplusplus)
extern "C" {
#endif

/** Macro definitions.			**/
#define		TRC_CONF_LOG_LIMIT		"TR Configuration Log Message Limit"
#define		TRC_PROTO_LOG_LIMIT		"TR Protocol Log Message Limit"
#define		TRC_RESULTS_LOG_LIMIT		"TR Results Log Message Limit"
#define		TRC_LOW_LEV_LOG_LIMIT		"TR Low-Level Log Message Limit"

/** Funtion Declarations.		**/
void		tr_notification_log_init (void);
void		tr_notif_tim_exists_write (void);
void		tr_notif_spawn_token_log_write (int ring_id, Objid node_objid);
void 		tr_notif_propdel_error_log_write (Objid node_objid);
void		tr_notif_hub_llm_log_write (Objid llm_objid);
void		tr_notif_single_trgen_log_write (Objid node_objid);
void		tr_notif_mode_change_log_write (int mode_change);
void		tr_notif_pkt_insertion_log_write (void);
void 		tr_notif_log_handles_init(void);
void		tr_hub_link_drate_change_write (Objid link_objid, double link_rate, double tr_hub_data_rate);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif	/* _TR_NOTIF_LOG_SUPPORT_H_INCL_ */

