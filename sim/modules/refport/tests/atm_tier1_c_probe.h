/* The probes of the ATM family's first tier. They are C for the reason tier4_c_probe.h gives:
 * ams_atm_interfaces_v3.h and the pnni headers pull in vos.h, which no C++ file can include. The
 * calls are made from atm_tier1_c_probe.c and what they saw comes back in these plain records,
 * which test_atm_tier1.cpp asserts on.
 *
 * PROVENANCE: ours. */
#ifndef NETLAB_TESTS_ATM_TIER1_C_PROBE_H
#define NETLAB_TESTS_ATM_TIER1_C_PROBE_H

#if defined(__cplusplus)
extern "C" {
#endif

typedef struct A1AttrSeen {
    double stop_first, stop_second, duration;
    int vc_rte_first, vc_rte_second, drp, sscop_eff, sim_eff, compound, addr_info;
    int drp_default;
} A1AttrSeen;

typedef struct A1RteSeen {
    int unknown_dest, unknown_dest_port;
    int best, best_port, second, second_port, third, third_port, negative_index_port;
    int preferred, preferred_port, preferred_absent, preferred_absent_port;
    int other_class, other_class_port;
    int port_unknown, index_unspec;
} A1RteSeen;

typedef struct A1GblSeen {
    int map_same, map_size, names_same;
    int lb_before, lb_max, lb_after_a, lb_after_b;
    int tdb_same, tdb_count, tdb_peer_nil, tdb_table_set;
    int hello_before, hello_after;
} A1GblSeen;

typedef struct A1PkSeen {
    int frame_all_minus_one, frame_copy_equal, frame_copy_distinct;
    int cell_gfc, cell_vpi, cell_vci, cell_pt, cell_clp, cell_port, cell_in_port, cell_in_vpi, cell_in_vci;
    int cell_copy_vpi, cell_copy_distinct;
    int route_lists_nil, route_copy_size, route_copy_equal_text, route_copy_distinct_strings, route_nil_list_copy_nil;
    int frame_print_lines, cell_print_lines;
    char frame_first_line[128], cell_third_line[128];
} A1PkSeen;

typedef struct A1QmSeen {
    int map[4], labels_after[4];
    int map_llq[4];
    double dequeue, dequeue_default_rate;
    int delta, delta_overflow, max_int;
    int row_set_before, row_set_after, row_is_attr_get;
} A1QmSeen;

typedef struct A1SscopSeen {
    char name_sd[32], name_erak[32], name_high[32], name_negative[32];
    int sd_type, stat_type, bgn_type;
    int copy_sd_ns, copy_sd_distinct;
    int stat_copy_list_distinct, stat_copy_size, stat_copy_first, stat_copy_shares_elements;
    int queue_after_insert, queue_after_reset;
} A1SscopSeen;

typedef struct A1ImaSeen {
    int rr[6], rr_index[6];
    int failed_stream, failed_index;
    int active_ports;
    int cmp_equal, cmp_less, cmp_greater;
    double out_first, out_again, out_other_flow, out_other_port;
    int lists_allocated, list0_size, list1_size;
} A1ImaSeen;

typedef struct A1GwSeen {
    int undef;
    int from_script, from_a, from_blocked, from_layer_itself;
} A1GwSeen;

typedef struct A1LogSeen {
    char cause_no_route[128], cause_unknown[128];
} A1LogSeen;

/* All are to be called from a process's executive. */
void a1_attr_probe(A1AttrSeen* s);
void a1_rte_probe(A1RteSeen* s);
void a1_gbl_probe(A1GblSeen* s);
void a1_pk_probe(A1PkSeen* s);
void a1_qm_probe(A1QmSeen* s);
void a1_sscop_probe(A1SscopSeen* s);
void a1_ima_probe(A1ImaSeen* s);
/* a, layer, ip and behind_ip are the object ids of four more modules of the script's node. */
void a1_gw_probe(A1GwSeen* s, int a, int layer, int ip, int behind_ip, int lone);
void a1_log_probe(A1LogSeen* s);

#if defined(__cplusplus)
}
#endif
#endif
