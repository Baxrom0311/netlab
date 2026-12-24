/* The probes of the ATM family's second tier. C for the reason atm_tier1_c_probe.h gives.
 *
 * PROVENANCE: ours. */
#ifndef NETLAB_TESTS_ATM_TIER2_C_PROBE_H
#define NETLAB_TESTS_ATM_TIER2_C_PROBE_H

#if defined(__cplusplus)
extern "C" {
#endif

typedef struct A2GlobalSeen {
    int attempted_before, attempted_after, rejected_after;
    int vc_export_before, vc_export_after, record_routes_before, record_routes_after;
    int setup_mode_after, demands_before, demands_after;
} A2GlobalSeen;

typedef struct A2AddrSeen {
    char text[64], nil_text[16];
    int equal_self, equal_copy, differ_group, differ_address, nil_nil, nil_one;
} A2AddrSeen;

typedef struct A2TmSeen {
    double calling_pcr, called_pcr, calling_scr, called_mbs, calling_cdvt, called_cdvt;
    int pvc_not_set, names_nil, copy_distinct, copy_equal;
    int fits_forward, fits_reverse, exceeds_forward;
} A2TmSeen;

typedef struct A2ApiSeen {
    int apl_invalid, cc_invalid, vci_unset, vpi, in_strm_unset, out_strm_unset, reg_status;
    int ingress_vpi, egress_vci;
    char ingress[32], egress[32];
} A2ApiSeen;

typedef struct A2StateSeen {
    int invalid_nil, none_nil, one_found;
} A2StateSeen;

typedef struct A2CauseSeen {
    char none[64], no_route[64], unknown[64];
} A2CauseSeen;

/* All are to be called from a process's executive. */
void a2_global_probe(A2GlobalSeen* s);
void a2_addr_probe(A2AddrSeen* s);
void a2_tm_probe(A2TmSeen* s);
void a2_api_probe(A2ApiSeen* s);
/* `lone` is the object id of a module of the script's node that registers nothing. */
void a2_state_probe(A2StateSeen* s, int lone);
void a2_cause_probe(A2CauseSeen* s);

/* ams_atm_vc_gcra on one connection's CLP=0+1 bucket: reset it, then test one cell at the
 * current simulation time. Returns AMSC_ATM_CONFORM_TRUE or _FALSE. */
void a2_gcra_reset(double increment, double limit);
/* Schedules one self interrupt at each of `n` times. */
void a2_schedule(const double* times, int n);
int a2_gcra_cell(void);
/* For a self interrupt: the cell's time in *t and a2_gcra_cell's answer; -1 otherwise. */
int a2_gcra_on_intrpt(double* t);

#if defined(__cplusplus)
}
#endif
#endif
