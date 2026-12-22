/* The probes of the igrp tier that have to be C: oms_qm.h, mpls_support.h and igrp.h reach
 * ip_rte_support.h or oms_bgutil.h, and those pull in vos.h, which a C++ translation unit cannot
 * include (tests/tier4_c_probe.h says why). The calls are made from tests/igrp_tier_c_probe.c
 * and what they saw comes back in these plain records, which test_igrp_tier_support.cpp asserts
 * on.
 *
 * PROVENANCE: ours. */
#ifndef NETLAB_TESTS_IGRP_TIER_C_PROBE_H
#define NETLAB_TESTS_IGRP_TIER_C_PROBE_H

#if defined(__cplusplus)
extern "C" {
#endif

enum { QMP_MAX = 8 };

/* One queuing system: what the queue manager signalled for each arrival, and what left it. */
typedef struct QmSeen {
    int created;                 /* Oms_Qm_Info_Create answered a structure */
    int n_arrivals;
    int signal[QMP_MAX];         /* qm_info->signal after Oms_Qm_Packet_Process, per arrival */
    int queue[QMP_MAX];          /* the queue the classifier's answer was enqueued in */
    int n_sent;
    int sent_tag[QMP_MAX];       /* which arrival left, in the order they left */
    int sent_queue[QMP_MAX];
    double sent_dequeue_t[QMP_MAX];
    double sent_complete_t[QMP_MAX];
    int pool_packets_after_arrivals;
    double pool_bytes_after_arrivals;
    int idle_signal;             /* qm_info->signal after the dequeue that found nothing */
    int idle_busy;               /* qm_info->processor_busy after it */
    double idle_t;
    char scheme_name[64];
} QmSeen;

/* The schemes the probe drives, without the reference's enumeration in this header. */
enum { QMP_FIFO = 0, QMP_PRIORITY = 1 };

/* From the begsim executive: builds a queuing system for `interface_index` at 8000 bit/s whose
 * pool admits three packets, and offers it five. The first is taken into service at once; the
 * probe schedules a self interrupt, code `interface_index`, for each service completion. */
void qmp_begin(QmSeen* s, int which, int interface_index);
/* From the executive that receives that self interrupt. */
void qmp_service_done(QmSeen* s, int which);

/* The notification-log procedures of igrp_notif_log_support.ex.c and
 * mpls_notif_log_support.ex.c, each called from a process's executive. */
void igt_logs_probe(void);

#if defined(__cplusplus)
}
#endif
#endif
