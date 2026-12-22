/* The two tier-4 probes that have to be C: ip_mcast_support.h and umts_gtp_support.h both take
 * an IpT_Rte_Module_Data, which ref/include/ip_rte_support.h defines, and that header pulls in
 * vos.h, which a C++ translation unit cannot include (it redefines FIN/FOUT and declares
 * `throw (...)` specifications). So the calls are made from tests/tier4_c_probe.c and what they
 * saw comes back in these two plain records, which test_tier4_support.cpp asserts on.
 *
 * PROVENANCE: ours. */
#ifndef NETLAB_TESTS_TIER4_C_PROBE_H
#define NETLAB_TESTS_TIER4_C_PROBE_H

#if defined(__cplusplus)
extern "C" {
#endif

typedef struct T4McastSeen {
    int before, exact, other_port, any_port, other_intf, all_intfs_entry, unicast, after_delete,
        wrong_delete_kept;
    int size_after_two, size_after_duplicate, size_after_unicast, size_end;
} T4McastSeen;

typedef struct T4GtpSeen {
    int self, before, after;
    int info_nil_before, info_set_after, info_objid;
    int rem, dest, tos, msg;
    int hlr_known, hlr_unknown;
    int invalid_objid, strm_constant;
} T4GtpSeen;

/* Both are to be called from a process's executive. */
void t4_mcast_probe(T4McastSeen* s);
/* Ends by handing a packet of format "t4_gtp_pdu" to the calling module through
 * umts_gtp_support_gtp_pdu_send; the caller sees it arrive as a stream interrupt. */
void t4_gtp_probe(T4GtpSeen* s);

#if defined(__cplusplus)
}
#endif
#endif
