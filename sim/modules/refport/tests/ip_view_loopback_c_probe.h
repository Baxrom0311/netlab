/* The probes of src/ref_ip_rte_view.c that have to be C: the view is the reference's
 * IpT_Rte_Module_Data, declared in ref/include/ip_rte_support.h, which reaches vos.h, and a C++
 * translation unit cannot include it (tests/tier4_c_probe.h says why).
 * tests/test_ip_view_loopback.cpp asserts on what these return.
 *
 * PROVENANCE: ours. */
#ifndef NETLAB_TESTS_IP_VIEW_LOOPBACK_C_PROBE_H
#define NETLAB_TESTS_IP_VIEW_LOOPBACK_C_PROBE_H

#include "../src/ref_ip_rte_view.h"

#if defined(__cplusplus)
extern "C" {
#endif

/* netlab_ref_ip_rte_view_create for `num_rows` rows, after the reference's address package is
 * initialised, as src/ref_ip_support.cpp initialises it before it builds a view. */
void* ipv_probe_view_create (int num_rows, const NetlabRefIpRteRow* rows);
void ipv_probe_view_destroy (void* iprmd);

/* The view's first_loopback_intf_index and first_ipv6_loopback_intf_index. */
int ipv_probe_first_loopback (void* iprmd);
int ipv_probe_first_ipv6_loopback (void* iprmd);
/* The row ip_rte_first_loopback_intf_info_get (ip_rte_support.ex.c:8297) answers, or -1 for
 * OPC_NIL. */
int ipv_probe_first_loopback_row (void* iprmd);
/* Row `row`'s addr_range_ptr: 0 when it is OPC_NIL, else 1 with the address and mask written. */
int ipv_probe_addr_range (void* iprmd, int row, unsigned int* addr_out, unsigned int* mask_out);
/* ip_rte_intf_ipv4_active and ip_rte_intf_no_ip_address on row `row` (ip_rte_support.h:638, :720). */
int ipv_probe_ipv4_active (void* iprmd, int row);
int ipv_probe_no_ip_address (void* iprmd, int row);

/* The reference's ip_loopback_address_from_node_id (ip_rte_support.ex.c:9102), called from a
 * process of the run, and IPC_ADDR_INVALID (ip_addr_v4.h:40), what it answers for no loopback. */
unsigned int ipv_probe_loopback_address (long long node_objid);
unsigned int ipv_probe_addr_invalid (void);
/* The reference's IPC_INTF_INDEX_INVALID (ip_rte_support.h:97). */
int ipv_probe_intf_index_invalid (void);

#if defined(__cplusplus)
}
#endif

#endif
