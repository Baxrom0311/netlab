/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/oms_micro_sim.h (2537 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of utilities/oms/oms_micro_sim.ex.c.
 */
/* oms_micro_sim.h                      */
/* Opnet Model Support package          */

/****************************************/
/*      Copyright (c) 1987-2008       */
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/* Protect against multiple includes.   */
#ifndef _OMS_MICRO_SIM_H_INCLUDED_
#define _OMS_MICRO_SIM_H_INCLUDED_

#include <opnet.h>
#include <oms_qm.h>
#include <oms_bgutil.h>
#include <oms_buffer_bgutil.h>

#if defined (__cplusplus)
extern "C" {
#endif

#define 	MU_SIM_STATE_RETENTION_LIMIT	10
#define		MU_SIM_LAST_STATE_INDEX			MU_SIM_STATE_RETENTION_LIMIT - 1
#define		MU_SIM_NUM_PKTS_IN_TAU			10.0
#define		NO_UPDATE_ON_RESIDUAL_WORK		10
#define		BACKFILL_DURING_SERVICE			20

#define 	NUM_SNAPSHOTS_ROW		3
#define		NUM_SNAPSHOTS_COL		0
#define		RAND_Q_SIZE_ROW			3
#define		RAND_Q_SIZE_COL			1
#define		MIN_CGENCE_STATS_REQD	2.0
#define		MAX_CGENCE_STATS_REQD	3

#define		MU_SIM_TRACE_ACTIVE(iface_index)	(op_prg_odb_ltrace_active ("micro_sim") ||\
	oms_qm_is_trace_for_interface_active (iface_index, "micro_sim"))

/* Externall callable procedures */
OMSC_EXPORT extern void
oms_micro_sim_vars_init (OmsT_Qm_Info* q_intf_mgmt_ptr,	
	OmsT_Qm_Queue_Info* q_info_ptr, double current_time);

OMSC_EXPORT extern void
oms_micro_sim_next_pkt_arrv_time_compute (OmsT_Qm_Info* q_intf_mgmt_ptr,	
	OmsT_Qm_Queue_Info* q_info_ptr, double current_time, Packet* pkptr,
	const char* bgutil_state, int queue_id);

OMSC_EXPORT extern Packet*
oms_micro_sim_packet_generate (OmsT_Qm_Queue_Info* q_info_ptr, double pkt_gen_time,
	double micro_sim_end_time);

OMSC_EXPORT extern void
oms_micro_sim_queue_backfill (OmsT_Qm_Info* qm_intf_mgmt_ptr, 
	OmsT_Qm_Queue_Info* q_info_ptr, double q_clock_time, OmsT_Qm_Pkt_Info pk_info,
	int enqueue_q_id);


OMSC_EXPORT extern int
oms_micro_sim_system_update(OmsT_Qm_Info* qm_intf_mgmt_ptr, OmsT_Qm_Queue_Pool** qpool_pptr,
	Boolean update_on_residual_work);

OMSC_EXPORT void
oms_micro_sim_queue_forwardfill (OmsT_Qm_Info* qm_intf_mgmt_ptr, double cur_time);

OMSC_EXPORT double
oms_micro_sim_random_time_find (double low_val, double high_val);

OMSC_EXPORT double*
oms_micro_sim_snapshot_data_alloc (double num_t);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif


/* End if for protection against multiple includes. */
#endif /* _OMS_MICRO_SIM_H_INCLUDED_ */

