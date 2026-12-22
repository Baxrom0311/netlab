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

/* The VC table as the stand-in for call control's hard-PVC set-up on a transit switch left it. */
typedef struct AmPvcSeen {
    int state_found;
    int out_vc_allocated, in_vp_was_free, in_vp_allocated, in_vc_was_free, in_vp_supported, in_vc_allocated;
    int in_next_port, in_next_vpi, in_next_vci, in_forward;
    int out_next_port, out_next_vpi, out_next_vci, out_forward;
    int in_conn_type, out_conn_type, in_call_status;
    int out_port_calls, in_port_calls;
} AmPvcSeen;

/* Cross-connects (in_port, in_vpi, in_vci) to (out_port, AMSC_ATM_DEFAULT_VPI, out_vci) for one
 * UBR PVC with the given peak cell rate, the way ams_atm_call_control.pr.c does on a transit node.
 * Called from a process on the switch's node, after the ATM layer has registered its state. */
void am_pvc_crossconnect(int in_port, int in_vpi, int in_vci, int out_port, int out_vci, double pcr, AmPvcSeen* s);

#if defined(__cplusplus)
}
#endif

#endif
