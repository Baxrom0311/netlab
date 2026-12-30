/* The node and link failure probe (sim/tools/opnet/probes/node-link-fail/NLNFmk.em.c) run against
 * OUR kernel: the process text of NLNF<n>P, compiled here.  C because the text is C.
 *
 * PROVENANCE: ours. */
#ifndef NETLAB_TESTS_NLNF_PROBE_H
#define NETLAB_TESTS_NLNF_PROBE_H

#if defined(__cplusplus)
extern "C" {
#endif

/* Before a run: NLNF_WHICH = which (one of "kelmc"), what the process prints goes to buf
 * (NUL-terminated, truncated at cap), and the function block's statics start again. */
void nlnf_probe_reset (char which, char* buf, int cap);
/* The INIT state's enter executive and the IDLE state's exit executive, from a process's
 * executive. */
void nlnf_probe_init (void);
void nlnf_probe_exit (void);

#if defined(__cplusplus)
}
#endif

#endif
