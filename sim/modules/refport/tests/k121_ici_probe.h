/* The K121/K2 ICI attribute probe (sim/tools/opnet/probes/k121-ici-struct/NLAKmk.em.c) run against
 * OUR kernel. C because it is the reference probe's own process code, which includes opnet.h, and
 * opnet.h pulls in vos.h, which no C++ translation unit can include (tier4_c_probe.h says why).
 *
 * PROVENANCE: ours. */
#ifndef NETLAB_TESTS_K121_ICI_PROBE_H
#define NETLAB_TESTS_K121_ICI_PROBE_H

#if defined(__cplusplus)
extern "C" {
#endif

/* Runs the probe from a process's executive, as processor `pa' with NLAK_WHICH = which ('s', 'i'
 * or 'k'), and leaves what it printed in buf (NUL-terminated, truncated at cap). Needs the ATM
 * formats registered (register_atm_formats). */
void k121_ici_probe (char which, char* buf, int cap);

#if defined(__cplusplus)
}
#endif

#endif
