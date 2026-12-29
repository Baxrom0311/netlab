/* The reference TCP's way of addressing a segment to IP, in C because it takes InetT_Address
 * (ref/include/ip_addr_v4.h reaches vos.h, which no C++ translation unit can include;
 * tests/tier4_c_probe.h says why). test_encap_req_pointer.cpp asserts on what these return.
 *
 * PROVENANCE: ours. The three calls are the shape of tcp/tcp_manager_v3.pr.c:226-243 and
 * :707-727 and of tcp/tcp_conn_v3.pr.c:9172-9180 and :3695-3710 (installed line numbers): the
 * addresses of two structs are set in an `inet_encap_req` ONCE, and every send afterwards only
 * assigns the structs, installs the ICI and sends forced. */
#ifndef NETLAB_TESTS_ENCAP_REQ_PTR_PROBE_H
#define NETLAB_TESTS_ENCAP_REQ_PTR_PROBE_H

#if defined(__cplusplus)
extern "C" {
#endif

/* op_ici_create ("inet_encap_req") and the two op_ici_attr_set of the structs' addresses.
 * Returns 1 when all three succeeded. Call once, from a process. */
int erp_tx_setup (void);
/* Assigns the two structs (IPv4, host order), installs the ICI, sends a packet forced on output
 * stream `strm` and uninstalls. No op_ici_attr_set. */
void erp_tx_send (unsigned int dest_v4, unsigned int src_v4, int strm);
/* The same with op_pk_send, which the reference never does with this ICI (finding K147). */
void erp_tx_send_unforced (unsigned int dest_v4, unsigned int src_v4, int strm);
/* What ip_encap_v4 does with the interrupt's ICI (ip/ip_encap_v4.pr.c:331-349): the untyped get
 * of a pointer, then a read through it. Returns 1 when both gets succeeded and neither pointer
 * was nil, and then writes the two IPv4 addresses. */
int erp_rx_read (void* ici, unsigned int* dest_v4, unsigned int* src_v4);
/* The way ospf_interface_v2.ex.c:540-552 writes the same two attributes: op_ici_attr_set_ptr of a
 * pointer for each send, and of nil for a source it leaves to IP. On an ICI of its own: 1 when
 * each set succeeds, op_ici_attr_get_ptr answers the very pointer for `dest_addr` and `src_addr`,
 * and `src_addr` reads nil once nil is set. */
int erp_set_ptr_roundtrip (void);
/* Assigns the two structs and nothing else. */
void erp_tx_assign (unsigned int dest_v4, unsigned int src_v4);
/* 1 when the untyped get of each attribute answers the very pointer that was set. */
int erp_tx_same_pointers (void);
/* Destroys the sender's ICI, creates another `inet_encap_req` and reads its `src_addr`, which
 * nobody set: 1 when the get succeeds with nil, 0 when it answers anything else -- the destroyed
 * ICI's pointer, say, if the new block has its address. The new ICI is destroyed again. */
int erp_fresh_src_is_nil (void);
/* op_ici_destroy of the sender's ICI. */
void erp_tx_destroy (void);

#if defined(__cplusplus)
}
#endif

#endif
