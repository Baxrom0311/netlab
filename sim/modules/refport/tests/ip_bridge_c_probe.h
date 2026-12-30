/* The probes of src/ip_rte_bridge.c that have to be C: the procedures it wraps take InetT_Address,
 * declared in ref/include/ip_addr_v4.h, which reaches vos.h, and a C++ translation unit cannot
 * include it (tests/tier4_c_probe.h says why). test_ip_bridge.cpp asserts on what these return.
 *
 * PROVENANCE: ours. */
#ifndef NETLAB_TESTS_IP_BRIDGE_C_PROBE_H
#define NETLAB_TESTS_IP_BRIDGE_C_PROBE_H

#if defined(__cplusplus)
extern "C" {
#endif

/* inet_support_node_id_from_ip_address_get and inet_address_to_nodename for the IPv4 address
 * `v4` (host order). The object id is written to `objid_out`; the name to `name_out`, which must
 * hold 256 bytes, only when `want_name` is non-zero (a name needs the node's `name` attribute, so
 * a Network). */
void ipb_probe_lookup (unsigned int v4, int want_name, long long* objid_out, char* name_out);

/* Gives the reference's `ip_table_handle` a table of its own, holding `v4` for `node_objid`, as
 * ip_dispatch would; ipb_probe_table_remove puts the handle back to OPC_NIL. */
void ipb_probe_table_install (unsigned int v4, long long node_objid);
void ipb_probe_table_remove (void);

/* What a reference routing model does to its node's common route table, through the public names
 * (Ip_Cmn_Rte_Table_Entry_Add and its siblings, ip_cmn_rte_table.h), on the table of the module
 * data ip_support_module_data_get answers for `node_objid`, as igrp.pr.c and rip.pr.c reach it.
 * Addresses are IPv4 in host order; `proto` is an IpT_Rte_Protocol and `as_number` the routing
 * process's; each returns the reference's Compcode (OPC_COMPCODE_SUCCESS is -1, _FAILURE 0), or -2
 * when the node has no module data. */
int ipb_probe_ref_add (long long node_objid, unsigned int dest, int len, unsigned int next_hop, int iface,
                       int metric, int proto, int as_number, int admin_distance);
int ipb_probe_ref_route_delete (long long node_objid, unsigned int dest, int len, int proto, int as_number);
int ipb_probe_ref_entry_delete (long long node_objid, unsigned int dest, int len, unsigned int next_hop, int proto,
                                int as_number);
int ipb_probe_ref_update (long long node_objid, unsigned int dest, int len, unsigned int next_hop, int proto,
                          int as_number, unsigned int new_next_hop, int new_iface, int new_metric);

/* ip_rtab_network_convert, as igrp.pr.c calls it (:1140, :4145, :5361): the index of the IPv4
 * network `v4` (host order) in the network-wide IP networks table, or the reference's invalid
 * index. */
int ipb_probe_network_convert (unsigned int v4);

/* The number of IPv4 interfaces of the module data `iprmd`, and the reference's interface index
 * of the first next hop of its route table's entry for dest/len (-100 when absent). */
int ipb_probe_num_interfaces (void* iprmd);
int ipb_probe_mirror_iface (void* iprmd, unsigned int dest, int len);

/* The module data's first_loopback_intf_index, and the subnet mask of its interface `index`. */
int ipb_probe_first_loopback (void* iprmd);
unsigned int ipb_probe_iface_mask (void* iprmd, int index);

/* hsrp_group's two calls into the address table, as its Initial (ref/src/hsrp_group.pr.c:2309,
 * :2317) and Active (:2744-2755) states make them, for the IPv4 address `v4`, through the names
 * they are renamed to on that file (src/ip_rte_bridge.c). Each returns what the call returned. */
int ipb_probe_hsrp_vip_register (unsigned int v4, long long node_objid);
int ipb_probe_hsrp_vmac_write (unsigned int v4, long long vmac);

#if defined(__cplusplus)
}
#endif

#endif
