/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/fddi_notif_log_support.h (1705 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of fddi/fddi_notif_log_support.ex.c.
 */
/** fddi_notif_log_support.h					**/
/** FDDI Model Suite support package for		**/
/** simulation notification logging.			**/

/****************************************/
/*		Copyright (c) 1987-2008		*/
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

#ifndef _FDDI_NOTIF_LOG_SUPPORT_H_INCL_
#define	_FDDI_NOTIF_LOG_SUPPORT_H_INCL_

#if defined (__cplusplus)
extern "C" {
#endif

/** Macro definitions.			**/
#define		FDDIC_CONF_LOG_LIMIT		"FDDI Configuration Log Message Limit"
#define		FDDIC_PROTO_LOG_LIMIT		"FDDI Protocol Log Message Limit"
#define		FDDIC_RESULTS_LOG_LIMIT		"FDDI Results Log Message Limit"
#define		FDDIC_LOW_LEV_LOG_LIMIT		"FDDI Low-Level Log Message Limit"

/** Funtion Declarations.		**/
void		fddi_notification_log_init (void);
void		fddinl_cfgerr_nohub (Objid src_node, Objid neighbor_node);
void		fddi_notif_tim_exists_write (void);
void		fddinl_sim_terminate (void);
void 		fddi_notif_log_handles_init(void);
void 		fddi_notif_hub_llm_log_write(Objid client_node);
void 		fddi_notif_pkt_insertion_log_write(void);

void		fddi_notif_treq_minimum_log_write (int ring_id, double topr_value);
void		fddi_notif_ttrt_error_log_write (double ttrt_value, int cause_value);
void		fddi_notif_mode_change_log_write (int mode_change);
void		fddi_notif_single_fddigen_log_write (Objid node_objid);
void 		fddi_notif_sync_bandwidth_error_log_write (double sync_bw, int ring_id);
#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif	/* _FDDI_NOTIF_LOG_SUPPORT_H_INCL_ */
