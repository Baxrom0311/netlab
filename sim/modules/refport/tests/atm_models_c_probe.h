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

/* What the self-description lookups of ams_atm_layer_v3.pr.c:254 (sizeof 128), ospf_lsa_v3.ex.c:294
 * (20, lower-case "vendor") and ip_dispatch.pr.c:909-916 (64) are answered on the script's node.
 * Each *_rc is 1 for OPC_COMPCODE_SUCCESS and 0 for OPC_COMPCODE_FAILURE. */
typedef struct AmSelfdescSeen {
    int vendor_rc, vendor_type;
    char vendor[128];
    int lower_rc, lower_type;
    char lower[20];
    int mtype_rc, mtype_type;
    char mtype[64];
    int missing_rc, missing_type, missing_buffer_kept;
} AmSelfdescSeen;

void am_selfdesc_probe(AmSelfdescSeen* s);

#if defined(__cplusplus)
}
#endif

#endif
