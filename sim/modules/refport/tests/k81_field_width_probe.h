/* The K81 probe (sim/tools/opnet/probes/k81-field-width/NLFDmk.em.c) run against our kernel.
 * C because it is the reference probe's own process code, which includes opnet.h, and opnet.h
 * pulls in vos.h, which no C++ translation unit can include (tier4_c_probe.h says why).
 *
 * PROVENANCE: ours. */
#ifndef NETLAB_TESTS_K81_FIELD_WIDTH_PROBE_H
#define NETLAB_TESTS_K81_FIELD_WIDTH_PROBE_H

#if defined(__cplusplus)
extern "C" {
#endif

/* Runs the probe from a process's executive and leaves what it printed in buf (NUL-terminated,
 * truncated at cap). Needs the format fddi_mac_fr registered. */
void k81_field_width_probe(char* buf, int cap);

#if defined(__cplusplus)
}
#endif

#endif
