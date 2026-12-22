/* The probes of the ATM family's process-model round. C for the reason atm_tier1_c_probe.h gives.
 *
 * PROVENANCE: ours. */
#ifndef NETLAB_TESTS_ATM_MODELS_C_PROBE_H
#define NETLAB_TESTS_ATM_MODELS_C_PROBE_H

#if defined(__cplusplus)
extern "C" {
#endif

typedef struct AmCellSeen {
    int created, fresh_bits, set_rc, set_bits;
    int access_rc, access_same, after_write_vpi;
    int copy_vpi, copy_vci, orig_vpi, orig_vci, orig_port, copy_call_ref;
    int get_rc, get_vpi, bits_after_get, access_after_get_rc;
} AmCellSeen;

void am_cell_probe(AmCellSeen* s);

#if defined(__cplusplus)
}
#endif

#endif
