/* failrec_prerun.h -- the plain interface between src/failrec_prerun.c, which names the
 * reference's types, and src/refport_failrec.cpp, which names this product's Network.
 *
 * PROVENANCE: ours.
 *
 * The reference's Failure Recovery node (utilities/oms/oms_failrec.pr.m, one module running
 * oms_failrec) reads two schedules at the start of the run and, at each row's time, writes the
 * named node's or link's `condition` (ref/src/oms_failrec_support.ex.c). Here a node or a link can
 * change its `condition` only on a timeline fixed before the run (process::Network::fail /
 * recover), so the schedules are read before the run, by the same procedures, and carried out on
 * paper: every `condition` write the reference's process will make, in the order and at the time it
 * will make it, is handed to the caller, which puts it on the timeline. */
#ifndef NETLAB_REFPORT_FAILREC_PRERUN_H
#define NETLAB_REFPORT_FAILREC_PRERUN_H

#if defined(__cplusplus)
extern "C" {
#endif

typedef struct NetlabFailrecSchedule NetlabFailrecSchedule;

/* One `condition` write: at `time` (seconds), on `objid`, `value` 0 (disabled) or 1 (enabled). */
typedef void (*NetlabFailrecWriteSink) (void* ctx, double time, long long objid, int value);

/* The run's one schedule: the reference keeps one for every Failure Recovery node of the network
 * (oms_failrec_info_record_init's static record, oms_failrec_support.ex.c:69-95). */
NetlabFailrecSchedule* netlab_failrec_schedule_create (void);

/* oms_failrec's `init` for the module `module_objid` (ref/src/oms_failrec.pr.c:126-167): when its
 * `Failure/Recovery Modeling` is on, reads its node schedule and then its link schedule into the
 * schedule, and sets *file_used when its `Link Failure/Recovery Configuration File` is not
 * NOT_USED (whose rows are not read here). Returns 1 when the module models failures, else 0.
 * Call it as that module (process::Network::read_as), in the order the modules' begin-simulation
 * interrupts are delivered. */
int netlab_failrec_schedule_read (NetlabFailrecSchedule* sched, long long module_objid, int* file_used);

/* Carries the schedule out as oms_failrec_schedule_action would, call after call
 * (oms_failrec_support.ex.c:469-529), handing each `condition` write to `sink` in order. Call it
 * as one of the modules read. Empties the schedule. */
void netlab_failrec_schedule_execute (NetlabFailrecSchedule* sched, NetlabFailrecWriteSink sink, void* ctx);

void netlab_failrec_schedule_destroy (NetlabFailrecSchedule* sched);

#if defined(__cplusplus)
} /* extern "C" */
#endif

#endif
