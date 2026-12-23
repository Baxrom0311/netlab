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
    int port_count, in_port, out_port, out_vp_count, out_vp_supported;
    int out_vc_allocated, in_vp_was_free, in_vp_allocated, in_vc_was_free, in_vp_supported, in_vc_allocated;
    int in_next_port, in_next_vpi, in_next_vci, in_forward;
    int out_next_port, out_next_vpi, out_next_vci, out_forward;
    int in_conn_type, out_conn_type, in_call_status;
    int out_port_calls, in_port_calls;
} AmPvcSeen;

/* Cross-connects (in_port, in_vpi, in_vci) to (out_port, AMSC_ATM_DEFAULT_VPI, out_vci) for one
 * UBR PVC with the given peak cell rate, the way ams_atm_call_control.pr.c does on a transit node
 * (:2742-3209 for the hard-PVX row, :1187-1364 for the incoming half). Called from a process on the
 * switch's node, after the ATM layer has registered its state. Not reproduced, and not reachable
 * through this interface, which is UBR, a hard PVC and the forward direction only: the soft-PVC
 * branch (:1316-1320), the two ATM addresses (:1311-1312) and the party addresses (:1331-1332),
 * which a transit hard PVC copies and nothing on this path reads, the vc_objid reset
 * (:1341-1344), already invalid here, and ABR initialisation (:1362-1363, :3201-3202). In the
 * outgoing half: the addresses (:3039-3040, :3066-3067), the VC objid and circuit name
 * (:3060-3064), the source- and destination-only setup (:3088-3152) and the PVP and destination
 * branches (:2980-3021, :3048-3052, :3163-3176). */
void am_pvc_crossconnect(const char* in_port_name, int in_vpi, int in_vci, const char* out_port_name, int out_vci, double pcr, AmPvcSeen* s);

/* The far end of a switch port, a stand-in for an ATM end system. The switch accepts a port only
 * if the module behind the far receiver's first module is registered as `atm_layer` with an
 * `atm_state` (ams_atm_sw_v3.pr.c ams_atm_sw_nbr_atm_address_find); am_end_register makes that
 * registration with a state that holds nothing but the address. am_end_send_cell sends one cell
 * built as the layer builds one (ams_atm_layer_v3.pr.c:1416-1435) on stream 0; am_end_take takes
 * the cell on `strm` and reads its header. */
void am_end_register(int atm_address);
void am_end_send_cell(int vpi, int vci);
int am_end_take(int strm, int* vpi, int* vci);

#if defined(__cplusplus)
}
#endif

#endif
