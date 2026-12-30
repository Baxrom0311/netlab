/* ip_rte_bridge.h -- the plain interface between the bridge's two halves: src/ip_rte_bridge.c,
 * which names the reference's types, and src/ip_rte_bridge.cpp, which names this product's IP.
 * Nothing here names a type of either side, so both can include it.
 *
 * PROVENANCE: ours.
 *
 * The ownership rule (sim/docs/node-models.md, "The IP support layer"): this product's IP owns
 * forwarding -- ip::Fib, reached through ip::RouteApi -- and each bridged node's reference
 * IpT_Rte_Module_Data carries a MIRROR of it, an IpT_Cmn_Rte_Table kept in step inside the event
 * that changes either one, the reference's first and then ours. */
#ifndef NETLAB_REFPORT_IP_RTE_BRIDGE_H
#define NETLAB_REFPORT_IP_RTE_BRIDGE_H

#if defined(__cplusplus)
extern "C" {
#endif

/* One interface of this product's interface table that the reference's would hold, in this
 * product's index order. The reference's table omits a physical interface with no output stream
 * (ip/ip_dispatch.pr.c:1585-1592), so its indices are this product's with those removed;
 * src/ip_rte_bridge.cpp maps one to the other wherever an index crosses. */
typedef struct NetlabIpbIface {
    const char* name;
    unsigned int addr;            /* host order; 0 with has_address == 0 */
    unsigned int mask;
    int has_address;
    int status;                   /* IpT_Interface_Status: 0 active, 1 shutdown, 2 loopback */
    int intf_type;                /* IpT_Interface_Type: 0 unspecified, 1 dumb, 2 smart */
    int mtu;
    double link_bandwidth;        /* bps */
    int link_up;
    double reliability;
    unsigned int routing_protocols; /* netlab::ip::rte_proto_bit */
    int in_strm;
    int out_strm;
    int slot_index;
    int addr_index;
    long long link_objid;         /* OPC_OBJID_INVALID when unconnected */
} NetlabIpbIface;

typedef struct NetlabIpbNode {
    long long node_objid;
    long long module_objid;
    const char* node_name;
    int gateway;
    int first_loopback;           /* interface index, or -50 (IPC_INTF_INDEX_INVALID) */
    int num_ifaces;
    const NetlabIpbIface* ifaces;
} NetlabIpbNode;

/* Builds the node's IpT_Rte_Module_Data, its interface table and its mirror route table, and
 * registers it through ip_support_module_data_htable_entry_add (ip_support.ex.c:839). Must run
 * inside the node's IP invocation. Returns the module data, opaque here. */
void* netlab_ipb_build (const NetlabIpbNode* node, void* shell);
/* An IpT_Rte_Module_Data with nothing in it but its node, for a reference model that asks for its
 * node's module data before this product's IP has built its interface table; netlab_ipb_build
 * fills the same structure later, as ip_dispatch fills its own after publishing its address. */
void* netlab_ipb_shell (long long node_objid);

/* This product's table to the mirror: one call of ip::Fib's, made into the reference's table
 * under the same protocol (`proto` is IpT_Rte_Prot_Type, which RouteProto numbers alike) and
 * AS/process number. These call the reference's procedures under their renamed names, so the
 * mirror's own wrappers below do not see them and nothing comes back. */
void netlab_ipb_push_add (void* iprmd, unsigned int dest, int len, unsigned int next_hop, int iface,
                          int minor_port, int metric, int proto, long long source_id, int admin_distance);
void netlab_ipb_push_route_delete (void* iprmd, unsigned int dest, int len, int proto, long long source_id);
void netlab_ipb_push_entry_delete (void* iprmd, unsigned int dest, int len, unsigned int next_hop, int proto,
                                   long long source_id);

/* ip_address_pkg_init, once per image of the reference's statics (src/ref_ip_support.cpp). */
void netlab_ipb_addr_pkg_ready (void);

/* The mirror to this product's table, implemented in src/ip_rte_bridge.cpp: called by the
 * wrappers of Inet_Cmn_Rte_Table_Entry_Add_Options, _Entry_Delete, _Route_Delete and
 * _Entry_Update after the reference's own has run, for a call on a bridged node's own table. */
void netlab_ipb_native_add (long long node_objid, unsigned int dest, int len, unsigned int next_hop, int iface,
                            int minor_port, double metric, int proto, long long source_id, int admin_distance,
                            int indirect_next_hop);
void netlab_ipb_native_route_delete (long long node_objid, unsigned int dest, int len, int proto, long long source_id);
void netlab_ipb_native_entry_delete (long long node_objid, unsigned int dest, int len, unsigned int next_hop, int proto,
                                     long long source_id);
/* The module data the bridge built for `node_objid`, or 0 (src/ip_rte_bridge.cpp). */
void* netlab_ipb_module_data_of (long long node_objid);
/* The same, and for a node that holds a client model but whose IP has not yet built its interface
 * table, the shell its module data will be built in: what a reference reader asking at begsim
 * gets, as from ip_dispatch (src/ip_rte_bridge.cpp). */
void* netlab_ipb_module_data_early (long long node_objid);
/* The reference IP observer's relay of one failure or recovery event this product's IP has
 * classified (src/ip_rte_bridge.c says what is copied and what adapted). */
void netlab_ipb_fail_rec (void* iprmd, int intrpt_type, int intf_index, long long fail_rec_objid);
/* The network-wide IP networks table (src/ip_rte_bridge.c, "The IP networks table"): created,
 * one interface network registered (first registration wins), a node's static routes'
 * destinations registered from its IP parameters compound, completed. Before the run only. */
void netlab_ipb_networks_table_create (void);
void netlab_ipb_network_register (unsigned int network, long long node_objid, long long module_objid);
void netlab_ipb_static_networks_register (long long node_objid, long long module_objid, long long ip_parameters_objid);
void netlab_ipb_networks_table_complete (void);
/* Read back, for tests: the table's size (-1 when it does not exist) and its entry `index`, with
 * the node that registered it. */
int netlab_ipb_networks_table_size (void);
unsigned int netlab_ipb_networks_table_at (int index, long long* node_objid);
/* The network-wide IP address table (src/ip_rte_bridge.c, "The address table, before the run"):
 * created with the networks table; one HSRP group's configured virtual address, as the text
 * `Primary IP Address` holds it, registered as hsrp_group's Initial state does (once per address);
 * one interface address registered as ip_dispatch's phase 2 does; completed. Before the run only. */
void netlab_ipb_hsrp_vip_register (const char* virtual_ip_addr_str, long long node_objid, long long module_objid);
void netlab_ipb_address_register (unsigned int address, long long node_objid, long long module_objid);
void netlab_ipb_address_table_complete (void);
/* Read back, for tests: the size (-1 when it does not exist) and entry `index`, with its node and
 * its lower-layer address of type 0 (NATOC_LOWER_LAYER_ADDR_UNDEFINED, -2, until one is written). */
int netlab_ipb_address_table_size (void);
unsigned int netlab_ipb_address_table_at (int index, long long* node_objid, long long* lower_layer_addr_0);
/* Entry `index`'s lower-layer address of type `type` (0 to 3), -2 until one is written. */
long long netlab_ipb_address_table_lower (int index, int type);
/* A use of the table by a reference procedure, `write` or not (src/ip_rte_bridge.cpp): refused by
 * name once the run has started if the table has been written during it and used from two
 * partitions (finding K50). */
void netlab_ipb_networks_table_use (int write, const char* who);
/* Whether `node_objid` has an IP module of this product's (src/ip_rte_bridge.cpp). */
int netlab_ipb_node_has_ip (long long node_objid);

/* The IpT_Rte_Info a reference table's backup promotion is handed for a protocol of THIS
 * product's (src/ip_rte_bridge.c says what it does). */
void* netlab_ipb_native_rte_info (void);
/* The mirror of a node's route table: what ip_dispatch publishes as IP's "ip route table"
 * (ip_dispatch.pr.c, the address of module_data.ip_route_table), for a reference reader of this
 * product's IP record (igrp.pr.c:4073). */
void* netlab_ipb_route_table (void* iprmd);

/* The mirror's six statistics, invalidated: ip::Fib writes the same six on the same module for
 * the same events. Exposed for the test that asserts it. */
int netlab_ipb_mirror_stats_disabled (void* iprmd);

/* Read back, for tests: the mirror's entry for dest/len -- its owning protocol, admin distance,
 * number of next hops and the first hop's address -- and its entry count. 0 when absent. */
int netlab_ipb_mirror_entry (void* iprmd, unsigned int dest, int len, int* proto, long long* source_id,
                             int* admin_distance, int* num_hops, unsigned int* first_hop);
int netlab_ipb_mirror_size (void* iprmd);
/* How many calls each half has passed to the other (the C count since the Network began, the C++
 * count since the process started); a test reads the
 * change across a call to assert nothing came back. */
long long netlab_ipb_push_calls (void);
/* inet_rtab_network_convert calls since the Network began. */
long long netlab_ipb_network_convert_calls (void);
long long netlab_ipb_native_calls (void);

#if defined(__cplusplus)
}
#endif

#endif
