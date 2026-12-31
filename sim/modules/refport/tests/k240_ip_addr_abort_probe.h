/* inet_address_create with InetC_Addr_Family_Invalid, which its switch sends to ip_addr_error_abort
 * (ip/ip_addr_v4.ex.c:1500-1503). C because the reference's ip_addr_v4.h is C. Finding K240.
 *
 * PROVENANCE: ours. */
#ifndef NETLAB_TESTS_K240_IP_ADDR_ABORT_PROBE_H
#define NETLAB_TESTS_K240_IP_ADDR_ABORT_PROBE_H

#if defined(__cplusplus)
extern "C" {
#endif

void nlk240_inet_address_create_bad_family (void);

#if defined(__cplusplus)
}
#endif

#endif
