/* The probes of the tail models that have to be C: oms_data_def_ds_defs.h, which declares what
 * oms_bgutil_attr_definer leaves in the network-wide attribute database, reaches vos.h through
 * ip_addr_v4.h, and a C++ translation unit cannot include it (tests/tier4_c_probe.h says why).
 * The record is read in tests/tail_c_probe.c and copied into this plain one, which
 * test_tail_models.cpp asserts on.
 *
 * PROVENANCE: ours. */
#ifndef NETLAB_TESTS_TAIL_C_PROBE_H
#define NETLAB_TESTS_TAIL_C_PROBE_H

#if defined(__cplusplus)
extern "C" {
#endif

/* OmsT_Bgutil_Traf_Config_Info, as oms_data_def_entry_access ("Bgutil Traffic Config", ...) answers
 * it, and the congestion-area records it points to. `found` is 0 when there is no entry. */
typedef struct TailBgutilSeen {
    int found;
    int long_duration;
    int micro_duration;
    int cnvg_intvl_incr_limit;
    double mean_tolerance;
    double std_dev_tolerance;
    int do_scaling;
    int flow_mixing_enabled;
    int ip_flow_mixing_enabled;
    int atm_flow_mixing_enabled;
    char pk_pdf_name[32];
    char ia_pdf_name[32];
    int pk_pdf_is_exponential;
    int ia_pdf_is_exponential;
    double pk_var_over_mean_sq;
    double ia_var_over_mean_sq;
    double pk_variance;
    double pk_min;
    int congestion_areas_enabled;
    double report_time_bucket;
    int match_all;
    double utilization;
    int num_flows;
} TailBgutilSeen;

void tail_bgutil_probe(TailBgutilSeen* out);

#if defined(__cplusplus)
}
#endif

#endif
