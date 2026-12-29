/* The unset-attribute probe (sim/tools/opnet/probes/unset-attrs/NLUAmk.em.c) run against OUR
 * kernel. C for the reason tests/k121_ici_probe.h gives.
 *
 * PROVENANCE: ours. */
#ifndef NETLAB_TESTS_NLUA_PROBE_H
#define NETLAB_TESTS_NLUA_PROBE_H

#if defined(__cplusplus)
extern "C" {
#endif

/* Runs the probe from a process's executive, as processor `pa' with NLUA_WHICH = which (one of
 * "onabpqr"), and leaves what it printed in buf (NUL-terminated, truncated at cap). The packet
 * runs need tcp_seg_v2, gna and bpdu_format registered. */
void nlua_probe (char which, char* buf, int cap);

#if defined(__cplusplus)
}
#endif

#endif
