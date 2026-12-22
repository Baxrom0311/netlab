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

/* A SMART MAC contention record, as a smart_mac process would register it under "contention
 * record" (smart_mac_support.h's SmacT_Contention_Member_Info), owned by the test. */
void* tail_smac_member_new(unsigned mac_addr_objid, const char* name);
void tail_smac_member_free(void* member);

enum { TAIL_SMAC_MAX = 8 };

/* What smart_mac_config published under "contention_domain_info". */
typedef struct TailSmacSeen {
    int total_nodes;
    int fix_count;
    int mobile_count;
    unsigned fix_mac[TAIL_SMAC_MAX];
    int fix_index[TAIL_SMAC_MAX];
    unsigned mobile_mac[TAIL_SMAC_MAX];
    int mobile_index[TAIL_SMAC_MAX];
    int bitmap_segments_count;
    int last_fix_nodes_segment_index;
    unsigned long long last_fix_nodes_segment_mask;
    int avg_num_contenders;
    int table_rows;
    int row0_nodes;
    double row0_rate_bps;
    double row5_unicast_drop;
    double row5_retx_avg;
    double reach_update_time;
    int hidden_node_check_flag;
    int phy_overhead;
    int ack_overhead;
    int max_retransmission_count;
    double phy_chnl_data_rate;
} TailSmacSeen;

void tail_smac_domain_probe(const void* domain, TailSmacSeen* out);

/* What docsis_attribute_definer inserted into oms_data_def; -1 for an entry that is absent. */
typedef struct TailDocsisSeen {
    double phs_default;          /* "PHS Profiles" "Default" header_suppress_size, in bits */
    double phs_all;              /* "Suppress All" */
    double phs_tcp;              /* "Suppress TCP Only" */
    double phs_udp;              /* "Suppress UDP Only" */
    double phs_fallback;         /* "DefaultPHS#", the entry the definer adds itself */
    int pmd_req_preamble;        /* "Physical Media Overhead Profiles" "Request Frames Overhead" */
    int pmd_long_codeword;       /* "Long Data Frames Overhead" FEC_codeword */
    int mod_points_at_pmd;       /* "Modulation Profiles" "Default" points at those very entries */
    double dn_64qam_rate;        /* "Downstream Channel Profiles" "64QAM" */
    double dn_64qam_width;
    char long_name[96];          /* the name of the PHS entry stored for a too-long row name */
    double long_name_bits;
} TailDocsisSeen;

void tail_docsis_probe(const char* long_name_prefix, TailDocsisSeen* out);

#if defined(__cplusplus)
}
#endif

#endif
