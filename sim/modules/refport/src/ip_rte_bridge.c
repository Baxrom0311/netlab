/* ip_rte_bridge.c -- where this product's IP and the reference's IP support layer meet, on the
 * reference's side of the line: everything here has to name a type of ref/include, and those reach
 * vos.h, which no C++ translation unit can include (src/oma_ot_shim.c says why).
 *
 * PROVENANCE: ours, with one exception. The reference procedures it wraps are compiled under
 * renamed names on their own files alone (refport/CMakeLists.txt) and called here by those names.
 * The exception is netlab_ipb_fail_rec at the end of the file: its body is the reference's
 * ip_observer_fail_rec_handle and ip_observer_client_invoke (~/opnet_std/std/ip/ip_observer.pr.c,
 * lines 81-245 and 296-322 of the installation's copy), copied and adapted where marked
 * "ADAPTED", and the block is fenced by REFERENCE-COPY BEGIN and END lines.
 *
 * ---- The address table ------------------------------------------------------------------------
 * ip/ip_support.ex.c answers "which node has this address" from the network-wide NATO table
 * `ip_table_handle` (ref/src/ip_rtab_sup_v4.ex.c:31), through inet_rtab_unique_addr_convert, which
 * hands the handle to nato_table_inet_address_to_index with no check (:74), and that dereferences
 * it (nato.ex.c, `table_handle->table_form`). The reference's ip_dispatch builds the table at the
 * start of every run (ip_dispatch.pr.c:4883, ip_rtab_init); this product's IP is its own, so since
 * 2026-12-30 the bridge builds it before the run, beside the IP networks table, for a network that
 * holds a client model of the bridge ("The IP networks table" below; finding K106). For any other
 * network the handle stays OPC_NIL, and the two lookups below refuse by name rather than read
 * through it: no reference reader of the table runs in such a network today.
 *
 * Until 2026-12-23 two stand-ins of ours answered for these names and read the table by name,
 * nato_table_handle_get ("ip_table"), so a table that did not exist answered "absent"; until
 * 2026-12-30 the wrappers below answered "absent" in the same case. */

#include <opnet.h>
#include <string.h>

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wstrict-prototypes"
#endif
#include <ip_addr_v4.h>
#include <nato.h>
#include <ip_rte_v4.h>
#include <ip_support.h>
#include <ip_cmn_rte_table.h>
#include <ip_rte_support.h>
#include <oms_pr.h>
#include <oms_tan.h>
#include <ip_observer.h>
#include <ip_grouping.h>
#include <ip_rte_table_v4.h>
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

#include "ip_rte_bridge.h"
#include "ref_ip_rte_view.h"

/* ip_rtab_sup_v4.ex.c:30-31; no reference header declares them. */
extern NatoT_Table_Handle ip_table_handle;
extern NatoT_Table_Handle ip_networks_table_handle;

/* The reference's, renamed on ip_support.ex.c alone (CMakeLists.txt). */
Objid netlab_ref_inet_support_node_id_from_ip_address_get (InetT_Address node_ip_addr);
char* netlab_ref_inet_address_to_nodename (const InetT_Address ip_address, char* node_name);

extern void netlab_refport_unimplemented (const char* name);

DLLEXPORT Objid
inet_support_node_id_from_ip_address_get (InetT_Address node_ip_addr)
	{
	if (ip_table_handle == OPC_NIL)
		netlab_refport_unimplemented ("inet_support_node_id_from_ip_address_get (the network-wide IP address table, "
			"which is built only for a network that holds a client model of the bridge)");
	return netlab_ref_inet_support_node_id_from_ip_address_get (node_ip_addr);
	}

DLLEXPORT char*
inet_address_to_nodename (const InetT_Address ip_address, char* node_name)
	{
	if (ip_table_handle == OPC_NIL)
		netlab_refport_unimplemented ("inet_address_to_nodename (the network-wide IP address table, which is built "
			"only for a network that holds a client model of the bridge)");
	return netlab_ref_inet_address_to_nodename (ip_address, node_name);
	}

/* ---- The IP networks table ------------------------------------------------------------------
 * The reference's ip_dispatch builds the network-wide NATO table of IP networks: ip_rtab_init
 * creates it at begsim (ip/ip_dispatch.pr.c:653, :4872-4893), and ip_dispatch_init_phase_2
 * registers each interface's network (:2177-2184, through ip_rtab_local_network_register,
 * :5427-5466) and, on a gateway or a passive-RIP node, its static routes' destinations (:2664,
 * through ip_rte_add_routes_to_nato_table). The first read completes it, appending the classful
 * network of every subnetted one (nato.ex.c, nato_table_build_complete). This product's IP does
 * not; the bridge builds it before the run, in the reference's order, from each IP module's
 * configuration (src/ip_rte_bridge.cpp, networks_init, says which order and why), with the
 * procedures below. The address table `ip_table` is built by the same pass ("The address table,
 * before the run", below).
 *
 * The three reference procedures that reach the table are renamed on their files alone
 * (CMakeLists.txt) and wrapped here, so that once the run has started a write is refused, by name,
 * if the table is used from a second partition (finding K50; ref_state_kinds.tsv marks
 * ip_networks_table_handle `guarded`, with this file as the guard). Nothing ported writes it
 * during a run. */
extern Boolean ip_nato_tables_created;
int netlab_ref_inet_rtab_network_convert (InetT_Address addr);
int netlab_ref_ip_rtab_num_networks_registered (void);
void netlab_ref_ip_rte_add_routes_to_nato_table (Objid node_objid, Objid module_objid, Objid attr_objid,
	const char* cmpnd_attr_name, const char* address_attr_name, const char* mask_attr_name,
	const char* auto_assigned_string);

/* How many times the table was looked up, for a test that must know a lookup happened. Being a
 * static of a C file of this library, it is put back to zero with the reference's statics when a
 * Network begins (src/ref_state.cpp). */
static long long ipb_network_convert_calls = 0;

long long
netlab_ipb_network_convert_calls (void)
	{
	return ipb_network_convert_calls;
	}

DLLEXPORT int
inet_rtab_network_convert (InetT_Address addr)
	{
	if (ip_networks_table_handle == OPC_NIL)
		netlab_refport_unimplemented ("inet_rtab_network_convert (the network-wide IP networks table, which is built "
			"only for a network that holds a client model of the bridge)");
	netlab_ipb_networks_table_use (0, "inet_rtab_network_convert");
	++ipb_network_convert_calls;
	return netlab_ref_inet_rtab_network_convert (addr);
	}

DLLEXPORT int
ip_rtab_num_networks_registered (void)
	{
	if (ip_networks_table_handle == OPC_NIL)
		netlab_refport_unimplemented ("ip_rtab_num_networks_registered (the network-wide IP networks table, which is "
			"built only for a network that holds a client model of the bridge)");
	netlab_ipb_networks_table_use (0, "ip_rtab_num_networks_registered");
	return netlab_ref_ip_rtab_num_networks_registered ();
	}

DLLEXPORT void
ip_rte_add_routes_to_nato_table (Objid node_objid, Objid module_objid, Objid attr_objid,
	const char* cmpnd_attr_name, const char* address_attr_name, const char* mask_attr_name,
	const char* auto_assigned_string)
	{
	netlab_ipb_networks_table_use (1, "ip_rte_add_routes_to_nato_table");
	netlab_ref_ip_rte_add_routes_to_nato_table (node_objid, module_objid, attr_objid, cmpnd_attr_name,
		address_attr_name, mask_attr_name, auto_assigned_string);
	}

void
netlab_ipb_networks_table_create (void)
	{
	netlab_ipb_addr_pkg_ready ();
	/* REFERENCE-COPY BEGIN ip/ip_dispatch.pr.c:4878-4890, ip_rtab_init */
	/* If the nato tables haven't been created, create them.		*/
	if (OPC_FALSE == ip_nato_tables_created)
		{
		/* Create a table to contain all possible IP interface			*/
		/* addresses in the network.									*/
		ip_table_handle = nato_table_build_start ("ip_table", NATOC_ONE_COMPONENT_ADDR);

		/* Create a tabel to contain possible IP networks in the model.	*/
		ip_networks_table_handle = nato_table_build_start ("ip_networks_table", NATOC_ONE_COMPONENT_ADDR);

		/* Set the flag indicating that the tables have been created.	*/
		ip_nato_tables_created = OPC_TRUE;
		}
	/* REFERENCE-COPY END */
	}

void
netlab_ipb_network_register (unsigned int network, long long node_objid, long long module_objid)
	{
	int					status;
	InetT_Address		ip_network_address;
	InetT_Address*		ip_network_address_ptr = &ip_network_address;

	/* ADAPTED: the reference's argument is an InetT_Address* the caller made from the interface's	*/
	/* network address (ip_dispatch.pr.c:2182), and the node and module are its module_data's.	*/
	ip_network_address = inet_address_from_ipv4_address_create ((IpT_Address) network);

	/* REFERENCE-COPY BEGIN ip/ip_dispatch.pr.c:5449-5463, ip_rtab_local_network_register */
	/* Check to see if this network address has already been registered	*/
	/* If it has been, then do not register it again.					*/
	if (nato_table_one_component_inet_address_entry_exists (ip_networks_table_handle, ip_network_address_ptr) == OPC_FALSE)
		{
		/* The IP network address has not yet been registered.			*/
		status = nato_table_inet_address_register (ip_networks_table_handle, ip_network_address_ptr,
			0, (Objid) node_objid, (Objid) module_objid);	/* ADAPTED: module_data.node_id, module_data.module_id */

		/* If the registration was not successful, return an error.		*/
		if (status == NATOC_TABLE_FORM_INVALID)
			{
			op_sim_end ("Error at function ip_rtab_local_network_register: global ip networks table",
						"is in usage mode and no further registrations can be performed", OPC_NIL, OPC_NIL);
			}
		}
	/* REFERENCE-COPY END */
	}

void
netlab_ipb_static_networks_register (long long node_objid, long long module_objid, long long ip_parameters_objid)
	{
	/* REFERENCE-COPY BEGIN ip/ip_dispatch.pr.c:2664-2666 */
	ip_rte_add_routes_to_nato_table ((Objid) node_objid, (Objid) module_objid,
		(Objid) ip_parameters_objid, "Static Routing Table", "Destination Address",
		"Subnet Mask", IPC_RTE_TABLE_SMASK_CLASS_BASED);
	/* REFERENCE-COPY END */
	}

void
netlab_ipb_networks_table_complete (void)
	{
	/* What the table's first reader does (ip_rtab_sup_v4.ex.c:180, nato.ex.c:595); done here,
	 * before the run, so that no reader during it writes the table. */
	if (ip_networks_table_handle != OPC_NIL)
		nato_table_build_complete (ip_networks_table_handle);
	}

int
netlab_ipb_networks_table_size (void)
	{
	return ip_networks_table_handle == OPC_NIL ? -1 : nato_table_size (ip_networks_table_handle);
	}

unsigned int
netlab_ipb_networks_table_at (int index, long long* node_objid)
	{
	InetT_Address addr = nato_table_index_to_major_inet_address (ip_networks_table_handle, index);
	if (node_objid != OPC_NIL)
		*node_objid = (long long) nato_table_address_node_objid_get (ip_networks_table_handle, index);
	return (unsigned int) inet_ipv4_address_get (addr);
	}

/* ---- The address table, before the run ------------------------------------------------------
 * The reference fills `ip_table` from two places at the first instant (finding K106 has the rest):
 *   - hsrp_group's Initial state registers its group's configured virtual address, once per
 *     address, under the group's node and module (ref/src/hsrp_group.pr.c:2304-2345);
 *   - ip_dispatch_init_phase_2 registers each numbered interface's address through
 *     ip_rtab_local_addr_register (ip/ip_dispatch.pr.c:2177-2184; ref/src/ip_rtab_sup_v4.ex.c:37-62).
 * The bridge does both before the run, in that order (src/ip_rte_bridge.cpp, networks_init, says
 * why that order), then completes the table, which the reference's first reader does
 * (nato.ex.c:589-610). The table then holds every entry it will hold: no registration is made
 * during the run.
 *
 * hsrp_group still runs the reference's statements at both of its sites, and two of the
 * procedures it calls there are renamed on hsrp_group.pr.c alone (CMakeLists.txt) and wrapped
 * below; its lines are the reference's, unchanged:
 *   - :2317, nato_table_inet_address_register. The reference's guard before it, :2313-2314, asks
 *     nato_table_one_component_inet_address_entry_exists, which searches the table's build list
 *     only (nato.ex.c:357); the list is empty once the table is complete, so here the guard
 *     always lets the call through. The wrapper answers NATOC_TABLE_FORM_VALID for an address the
 *     table holds -- the bridge registered it before the run, in this call's place -- and refuses
 *     by name an address it does not hold, a registration the bridge did not make.
 *   - :2755, nato_table_lower_layer_address_register, which writes the group's virtual MAC
 *     address into the entry of its virtual address -- a write of one field during the run, from
 *     the partition hsrp_group runs in (K50 confines it to one), into an entry registered before
 *     it. The index is inet_rtab_addr_convert's (:2752), and for an address the table does not
 *     hold that is IPC_FAST_ADDR_INVALID, -1; the reference's procedure checks only the upper
 *     bound (nato.ex.c:664) and writes address_array[-1] (:672). The wrapper ends the run by name
 *     at that index instead (finding K178). */

/* ref/src/hsrp_group.pr.c's two NATO calls, as renamed on that file (CMakeLists.txt). */
int netlab_hsrp_nato_table_inet_address_register (NatoT_Table_Handle table_handle, InetT_Address* addr_major_ptr,
	int addr_minor, Objid node_objid, Objid module_objid);
int netlab_hsrp_nato_table_lower_layer_address_register (NatoT_Table_Handle table_handle, int index,
	OpT_Int64 lower_layer_address, int lower_layer_addr_type);

void
netlab_ipb_hsrp_vip_register (const char* virtual_ip_addr_str, long long node_objid, long long module_objid)
	{
	int					status;
	NatoT_Table_Handle	temp_ip_table_handle;
	InetT_Address		virtual_ip_address;

	/* REFERENCE-COPY BEGIN rrp/hsrp.pr.c:629 (ref/src/hsrp.pr.c), hsrp_groups_start */
	virtual_ip_address	= inet_address_create (virtual_ip_addr_str, InetC_Addr_Family_Unknown);
	/* REFERENCE-COPY END */

	/* REFERENCE-COPY BEGIN rrp/hsrp_group.pr.c:2304-2345 (ref/src/hsrp_group.pr.c), Initial enter execs */
	if (!inet_address_equal (INETC_ADDRESS_INVALID, virtual_ip_address))
		{
		/* Get handle to IP Networks Nato table							*/
		temp_ip_table_handle = nato_table_handle_get ("ip_table");

		/* Check to see if this network address has already been		*/
		/* registered. If it has been, then do not register it again.   */
		if ((temp_ip_table_handle != OPC_NIL) &&
			(nato_table_one_component_inet_address_entry_exists (temp_ip_table_handle, &(virtual_ip_address)) == OPC_FALSE))
			{
			/* The IP network address has not yet been registered.      */
			/* ADAPTED: the group's node_objid and module_objid state variables are the arguments,	*/
			/* and the trace the reference prints here under LTRACE_ACTIVE is left out.				*/
			status = nato_table_inet_address_register(temp_ip_table_handle,
														&(virtual_ip_address),
														0 /* minor address, not used */, (Objid) node_objid, (Objid) module_objid);

			/* If the registration was not successful, return an error. */
			if (status == NATOC_TABLE_FORM_INVALID)
				{
				op_sim_end ("Error at HSRP while registering Virtual IP and MAC addresses",
							"Global ip table is in usage mode and no further",
							"registrations can be performed", OPC_NIL);
				}
			}
		}
	/* REFERENCE-COPY END */
	}

void
netlab_ipb_address_register (unsigned int address, long long node_objid, long long module_objid)
	{
	InetT_Address			temp_inet_addr;
	IpT_Rte_Module_Data		module_data;

	/* ADAPTED: the reference's caller passes its own module data (ip_dispatch.pr.c:2180-2181), of	*/
	/* which ip_rtab_local_addr_register reads node_id and module_id alone; the reference's own		*/
	/* procedure is called with a zeroed one carrying those two.									*/
	memset (&module_data, 0, sizeof (module_data));
	module_data.node_id = (Objid) node_objid;
	module_data.module_id = (Objid) module_objid;

	/* REFERENCE-COPY BEGIN ip/ip_dispatch.pr.c:2180-2181 */
	temp_inet_addr = inet_address_from_ipv4_address_create ((IpT_Address) address);
	ip_rtab_local_addr_register (&temp_inet_addr, &module_data);
	/* REFERENCE-COPY END */
	}

void
netlab_ipb_address_table_complete (void)
	{
	/* What the table's first reader does (nato.ex.c:595); done here, before the run, so that no
	 * reader during it writes the table. */
	if (ip_table_handle != OPC_NIL)
		nato_table_build_complete (ip_table_handle);
	}

int
netlab_ipb_address_table_size (void)
	{
	return ip_table_handle == OPC_NIL ? -1 : nato_table_size (ip_table_handle);
	}

unsigned int
netlab_ipb_address_table_at (int index, long long* node_objid, long long* lower_layer_addr_0)
	{
	InetT_Address addr = nato_table_index_to_major_inet_address (ip_table_handle, index);
	if (node_objid != OPC_NIL)
		*node_objid = (long long) nato_table_address_node_objid_get (ip_table_handle, index);
	if (lower_layer_addr_0 != OPC_NIL)
		*lower_layer_addr_0 = (long long) nato_table_lower_layer_address_lookup (ip_table_handle, index,
			NATOC_LOWER_LAYER_ADDR_TYPE_0);
	return (unsigned int) inet_ipv4_address_get (addr);
	}

long long
netlab_ipb_address_table_lower (int index, int type)
	{
	return (long long) nato_table_lower_layer_address_lookup (ip_table_handle, index, type);
	}

int
netlab_hsrp_nato_table_inet_address_register (NatoT_Table_Handle table_handle, InetT_Address* addr_major_ptr,
	int addr_minor, Objid node_objid, Objid module_objid)
	{
	/* The table is complete before the run, so a call here holds its address already, under the
	 * node of the group that came first, or the run ends by name. */
	if (table_handle == ip_table_handle && ip_table_handle != OPC_NIL)
		{
		if (nato_table_inet_address_to_index (table_handle, addr_major_ptr, addr_minor) != NATOC_INDEX_INVALID)
			return NATOC_TABLE_FORM_VALID;
		netlab_refport_unimplemented ("nato_table_inet_address_register at hsrp_group.pr.c:2317 (a virtual address "
			"the bridge did not register before the run: the address table would grow during it, finding K106)");
		}
	return nato_table_inet_address_register (table_handle, addr_major_ptr, addr_minor, node_objid, module_objid);
	}

int
netlab_hsrp_nato_table_lower_layer_address_register (NatoT_Table_Handle table_handle, int index,
	OpT_Int64 lower_layer_address, int lower_layer_addr_type)
	{
	if (index < 0)
		netlab_refport_unimplemented ("nato_table_lower_layer_address_register at hsrp_group.pr.c:2755 (index -1 from "
			"inet_rtab_addr_convert: the virtual address is not in the address table, and the reference writes "
			"address_array[-1], finding K178)");
	return nato_table_lower_layer_address_register (table_handle, index, lower_layer_address, lower_layer_addr_type);
	}

/* ---- The module data ------------------------------------------------------------------------
 * The reference's ip_dispatch (ip/ip_dispatch.pr.c, not carried) fills about 117 fields of
 * IpT_Rte_Module_Data. The bridge fills the ones the carried layer and the ported routing models
 * read, from this product's IP, and leaves every other one zero, which is OPC_NIL for a pointer:
 *   identity        module_id, node_id, node_name, gateway_status;
 *   interfaces      interface_table (the IPv4 interfaces, in this product's index order),
 *                   num_interfaces, num_phys_interfaces, first_loopback_intf_index, and for
 *                   ip_cmn_rte_table_create the IPv4-active test that reads the last
 *                   (ip_rte_support.h, ip_rte_node_ipv4_active);
 *   route table     ip_route_table, the mirror, made by the reference's own ip_cmn_rte_table_create;
 *   protocols       rte_proto_oms_pr_info_ptr, the registry records of the node's routing
 *                   processes that the table's backup promotion reads (ip_cmn_rte_table.ex.c:3300),
 *                   allocated zeroed where ip_dispatch.pr.c:5259 leaves its unset fields as the
 *                   allocator gave them.
 * Per interface, what ip_dispatch.pr.c:2150-2305 sets: the address range in both forms, the
 * network address, the name, the MTU, the routing-protocol list (one IpC_Rte_None element for an
 * interface that runs none, as ip_dispatch.pr.c:6355 makes it), load 0, the reliability, the index,
 * IPC_SUBINTF_PHYS_INTF (no subinterfaces: this product's IP has none), and the physical record:
 * type, row, streams, slot, link, link bandwidth, status, link status. `user_metrics` is what
 * ip_intf_metrics_read (ip_dispatch.pr.c) reads from the row's "Metric Information", whose
 * defaults are Bandwidth "Link Bandwidth", Delay "Default", Reliability 255, Load 255
 * (sim/docs/spec-ip-routing-core.md, the attribute table); this product's IP models carry no such
 * attribute, so the defaults are what every interface gets: the link bandwidth in kbps, delay
 * -1.0, which is how igrp.pr.c:3962 reads "Default", and 255 and 255. */

static int
ipb_mask_len (unsigned int mask)
	{
	int n = 0;
	while (mask & 0x80000000u) { ++n; mask <<= 1; }
	return n;
	}

static unsigned int
ipb_len_mask (int len)
	{
	return (len <= 0) ? 0u : (len >= 32 ? 0xFFFFFFFFu : (0xFFFFFFFFu << (32 - len)));
	}

static InetT_Address
ipb_inet_v4 (unsigned int v4)
	{
	InetT_Address a;
	memset (&a, 0, sizeof (a));
	a.addr_family = InetC_Addr_Family_v4;
	a.address.ipv4_addr = v4;
	return a;
	}

static IpT_Interface_Info*
ipb_iface_build (const NetlabIpbIface* f, short index)
	{
	static const int bit_to_rte[7] = {IpC_Rte_Rip, IpC_Rte_Igrp, IpC_Rte_Ospf, IpC_Rte_Bgp,
		IpC_Rte_Eigrp, IpC_Rte_Isis, IpC_Rte_Ripng};
	IpT_Interface_Info*			intf;
	IpT_Phys_Interface_Info*	phys;
	IpT_Address					addr, mask;
	int							bit;
	size_t						name_len;

	intf = (IpT_Interface_Info*) op_prg_mem_alloc (sizeof (IpT_Interface_Info));
	memset (intf, 0, sizeof (IpT_Interface_Info));
	phys = (IpT_Phys_Interface_Info*) op_prg_mem_alloc (sizeof (IpT_Phys_Interface_Info));
	memset (phys, 0, sizeof (IpT_Phys_Interface_Info));

	/* A row with no address: 0.0.0.0 with the mask 255.255.255.255, as ip_dispatch gives it	*/
	/* (ip_dispatch.pr.c:1816-1822, :2893-2899). The mask was 0 here until 2026-12-30.			*/
	addr = f->has_address ? (IpT_Address) f->addr : IpI_No_Ip_Address;
	mask = f->has_address ? (IpT_Address) f->mask : IpI_Broadcast_Addr;
	intf->addr_range_ptr = (IpT_Address_Range*) op_prg_mem_alloc (sizeof (IpT_Address_Range));
	intf->addr_range_ptr->address = addr;
	intf->addr_range_ptr->subnet_mask = mask;
	intf->inet_addr_range = inet_ipv4_address_range_create (addr, mask);
	intf->network_address = addr & mask;

	name_len = strlen (f->name != OPC_NIL ? f->name : "");
	intf->full_name = (char*) op_prg_mem_alloc ((unsigned int) name_len + 1);
	memcpy (intf->full_name, f->name != OPC_NIL ? f->name : "", name_len + 1);
	intf->mtu = f->mtu;

	intf->routing_protocols_lptr = op_prg_list_create ();
	for (bit = 0; bit < 7; ++bit)
		{
		if (f->routing_protocols & (1u << bit))
			{
			int* p = (int*) op_prg_mem_alloc (sizeof (int));
			*p = bit_to_rte[bit];
			op_prg_list_insert (intf->routing_protocols_lptr, p, OPC_LISTPOS_TAIL);
			}
		}
	if (op_prg_list_size (intf->routing_protocols_lptr) == 0)
		{
		int* p = (int*) op_prg_mem_alloc (sizeof (int));
		*p = IpC_Rte_None;
		op_prg_list_insert (intf->routing_protocols_lptr, p, OPC_LISTPOS_HEAD);
		}

	intf->load_bits = 0.0;
	intf->load_bps = 0.0;
	intf->reliability = f->reliability;
	intf->intf_index = index;
	intf->subintf_addr_index = IPC_SUBINTF_PHYS_INTF;

	intf->user_metrics = (IpT_Intf_User_Metrics*) op_prg_mem_alloc (sizeof (IpT_Intf_User_Metrics));
	intf->user_metrics->bandwidth = (int) (f->link_bandwidth / 1000.0);
	intf->user_metrics->delay = -1.0;
	intf->user_metrics->reliability = 255;
	intf->user_metrics->load = 255;

	phys->intf_type = (IpT_Interface_Type) f->intf_type;
	phys->ip_addr_index = (short) f->addr_index;
	phys->port_num = (short) f->out_strm;
	phys->in_port_num = (short) f->in_strm;
	phys->slot_index = (short) f->slot_index;
	phys->connected_link_objid = (Objid) f->link_objid;
	phys->link_bandwidth = f->link_bandwidth;
	phys->intf_status = (IpT_Interface_Status) f->status;
	phys->link_status = (short) (f->link_up ? 1 : 0);
	phys->num_subinterfaces = 0;
	phys->subintf_pptr = OPC_NIL;
	intf->phys_intf_info_ptr = phys;
	return intf;
	}

void*
netlab_ipb_shell (long long node_objid)
	{
	IpT_Rte_Module_Data* iprmd = (IpT_Rte_Module_Data*) op_prg_mem_alloc (sizeof (IpT_Rte_Module_Data));
	memset (iprmd, 0, sizeof (IpT_Rte_Module_Data));
	iprmd->node_id = (Objid) node_objid;
	iprmd->first_loopback_intf_index = IPC_INTF_INDEX_INVALID;
	iprmd->first_ipv6_loopback_intf_index = IPC_INTF_INDEX_INVALID;
	return iprmd;
	}

void*
netlab_ipb_build (const NetlabIpbNode* node, void* shell)
	{
	IpT_Rte_Module_Data*	iprmd;
	size_t					name_len;
	int						i;
	IpT_Cmn_Rte_Table*		table;

	netlab_ipb_addr_pkg_ready ();
	iprmd = (shell != OPC_NIL) ? (IpT_Rte_Module_Data*) shell : (IpT_Rte_Module_Data*) netlab_ipb_shell (node->node_objid);
	iprmd->module_id = (Objid) node->module_objid;
	iprmd->node_id = (Objid) node->node_objid;
	name_len = strlen (node->node_name != OPC_NIL ? node->node_name : "");
	iprmd->node_name = (char*) op_prg_mem_alloc ((unsigned int) name_len + 1);
	memcpy (iprmd->node_name, node->node_name != OPC_NIL ? node->node_name : "", name_len + 1);
	iprmd->gateway_status = node->gateway ? OPC_TRUE : OPC_FALSE;

	iprmd->interface_table.intf_info_ptr_array = (IpT_Interface_Info**)
		op_prg_mem_alloc ((unsigned int) (sizeof (IpT_Interface_Info*) * (size_t) (node->num_ifaces > 0 ? node->num_ifaces : 1)));
	for (i = 0; i < node->num_ifaces; ++i)
		iprmd->interface_table.intf_info_ptr_array[i] = ipb_iface_build (&node->ifaces[i], (short) i);
	iprmd->interface_table.total_interfaces = (unsigned short) node->num_ifaces;
	iprmd->interface_table.num_ipv4_interfaces = (unsigned short) node->num_ifaces;
	iprmd->interface_table.num_ipv6_interfaces = 0;
	iprmd->interface_table.first_ipv6_intf_ptr = iprmd->interface_table.intf_info_ptr_array + node->num_ifaces;
	iprmd->num_interfaces = node->num_ifaces;
	iprmd->num_phys_interfaces = node->num_ifaces;
	iprmd->first_loopback_intf_index = node->first_loopback;
	iprmd->first_ipv6_loopback_intf_index = IPC_INTF_INDEX_INVALID;

	iprmd->rte_proto_oms_pr_info_ptr = (IpT_Rte_Proto_Oms_Pr_Info*) op_prg_mem_alloc (sizeof (IpT_Rte_Proto_Oms_Pr_Info));
	memset (iprmd->rte_proto_oms_pr_info_ptr, 0, sizeof (IpT_Rte_Proto_Oms_Pr_Info));

	table = ip_cmn_rte_table_create (iprmd->node_id, iprmd, OPC_NIL);
	/* ip::Fib writes these six on this module for the same events; the mirror must not write
	 * them a second time. A write through an invalid handle is dropped (src/opnet_c_shim.cpp). */
	memset (table->update_stathandle, 0, sizeof (table->update_stathandle));
	iprmd->ip_route_table = table;

	ip_support_module_data_htable_entry_add (iprmd);
	return iprmd;
	}

void*
netlab_ipb_route_table (void* iprmd)
	{
	return (iprmd == OPC_NIL) ? OPC_NIL : (void*) ((IpT_Rte_Module_Data*) iprmd)->ip_route_table;
	}

int
netlab_ipb_mirror_stats_disabled (void* iprmd)
	{
	IpT_Cmn_Rte_Table*	table = ((IpT_Rte_Module_Data*) iprmd)->ip_route_table;
	int					i;
	for (i = 0; i < 6; ++i)
		if (op_stat_valid (table->update_stathandle[i]))
			return 0;
	return 1;
	}

/* ---- The registry records backup promotion reads --------------------------------------------
 * ip_cmn_rte_table_rte_list_entry_delete (ip_cmn_rte_table.ex.c:3297-3420) hands a destination
 * that loses its owner to the first protocol in the entry's backup list, through that protocol's
 * "routing information" record on the registry, found by the handle in rte_proto_oms_pr_info_ptr.
 * ip_dispatch fills those handles when it wakes the protocols (ip_dispatch.pr.c:5259-5320); here
 * they are found the same way, by node and "protocol", before every call that can promote, until
 * each has been found. */
static void
ipb_pr_info_refresh (IpT_Rte_Module_Data* iprmd)
	{
	static const char* names[8] = {"rip", "ospf", "igrp", "eigrp", "bgp", "isis", "ripng", "ip"};
	IpT_Rte_Proto_Oms_Pr_Info*	info = iprmd->rte_proto_oms_pr_info_ptr;
	OmsT_Pr_Handle*				slots[8];
	List						found;
	int							k;

	slots[0] = &info->rip_procreg_handle;
	slots[1] = &info->ospf_procreg_handle;
	slots[2] = &info->igrp_procreg_handle;
	slots[3] = &info->eigrp_procreg_handle;
	slots[4] = &info->bgp_procreg_handle;
	slots[5] = &info->isis_procreg_handle;
	slots[6] = &info->ripng_procreg_handle;
	slots[7] = &info->ip_procreg_handle;
	for (k = 0; k < 8; ++k)
		{
		if (*slots[k] != OPC_NIL)
			continue;
		op_prg_list_init (&found);
		oms_pr_process_discover (OPC_OBJID_INVALID, &found,
			"node objid", OMSC_PR_OBJID, iprmd->node_id,
			"protocol", OMSC_PR_STRING, names[k],
			OPC_NIL);
		if (op_prg_list_size (&found) == 1)
			*slots[k] = (OmsT_Pr_Handle) op_prg_list_access (&found, OPC_LISTPOS_HEAD);
		while (op_prg_list_size (&found) > 0)
			op_prg_list_remove (&found, OPC_LISTPOS_HEAD);
		}
	}

/* What the promotion is handed for a protocol of this product's. Its install procedures put
 * nothing in the mirror and answer success: the promotion is ip::Fib's to make, through that
 * protocol's own install hook, in the native half of the same call (the reference's half runs
 * first), and the route it installs then reaches the mirror through netlab_ipb_push_add like any
 * other. Until then the mirror's entry keeps the poisoned distance the promotion gave it
 * (ip_cmn_rte_table.ex.c:3309), which the better-distance branch of Entry_Add replaces. */
static Compcode
ipb_native_install (int dest_index, IpT_Rte_Table_Handle table_handle, IpT_Cmn_Table_Handle cmn_table,
	IpT_Address dest, IpT_Address mask)
	{
	(void) dest_index; (void) table_handle; (void) cmn_table; (void) dest; (void) mask;
	return OPC_COMPCODE_SUCCESS;
	}

static Compcode
ipb_native_inet_install (IpT_Rte_Table_Handle table_handle, IpT_Cmn_Table_Handle cmn_table, IpT_Dest_Prefix dest)
	{
	(void) table_handle; (void) cmn_table; (void) dest;
	return OPC_COMPCODE_SUCCESS;
	}

static const IpT_Rte_Info ipb_native_rte_info = {OPC_NIL, ipb_native_install, ipb_native_inet_install};

void*
netlab_ipb_native_rte_info (void)
	{
	return (void*) &ipb_native_rte_info;
	}

/* ---- This product's table to the mirror -----------------------------------------------------
 * The reference's procedures under their renamed names (CMakeLists.txt, ip_cmn_rte_table.ex.c):
 * calling them, not the wrappers below, is what keeps a write of ours from coming back. */
Compcode netlab_ref_Inet_Cmn_Rte_Table_Entry_Add_Options (IpT_Cmn_Rte_Table* route_table, void* src_obj_ptr,
	IpT_Dest_Prefix dest_prefix, InetT_Address next_hop, IpT_Port_Info port_info,
	int metric, IpT_Rte_Proc_Id proto, int admin_distance, int options);
Compcode netlab_ref_Inet_Cmn_Rte_Table_Entry_Delete (IpT_Cmn_Rte_Table* route_table, IpT_Dest_Prefix dest_prefix,
	InetT_Address next_hop, IpT_Rte_Proc_Id proto);
Compcode netlab_ref_Inet_Cmn_Rte_Table_Route_Delete (IpT_Cmn_Rte_Table* route_table, IpT_Dest_Prefix dest_prefix,
	IpT_Rte_Proc_Id proto);
Compcode netlab_ref_Inet_Cmn_Rte_Table_Entry_Update (IpT_Cmn_Rte_Table* route_table, IpT_Dest_Prefix dest_prefix,
	InetT_Address next_hop, IpT_Rte_Proc_Id proto, InetT_Address new_next_hop, IpT_Port_Info new_port_info,
	int new_metric, void* src_obj_ptr);

/* A count of this product's. Being a static of a C file of this library, it is put back to zero
 * with the reference's statics when a Network begins (src/ref_state.cpp). */
static long long ipb_push_calls = 0;

long long
netlab_ipb_push_calls (void)
	{
	return ipb_push_calls;
	}

static IpT_Rte_Proc_Id
ipb_proc_id (int proto, long long source_id)
	{
	return IP_CMN_RTE_TABLE_UNIQUE_ROUTE_PROTO_ID (proto, (unsigned int) (source_id & 0xFFFFFFFFLL));
	}

static IpT_Dest_Prefix
ipb_prefix (unsigned int dest, int len)
	{
	return ip_cmn_rte_table_v4_dest_prefix_create ((IpT_Address) dest, (IpT_Address) ipb_len_mask (len));
	}

void
netlab_ipb_push_add (void* iprmd_v, unsigned int dest, int len, unsigned int next_hop, int iface,
	int minor_port, int metric, int proto, long long source_id, int admin_distance)
	{
	++ipb_push_calls;
	IpT_Rte_Module_Data*	iprmd = (IpT_Rte_Module_Data*) iprmd_v;
	IpT_Port_Info			port;

	memset (&port, 0, sizeof (port));
	port.intf_tbl_index = (short) iface;
	port.minor_port = (short) minor_port;
	if (iface >= 0 && iface < (int) iprmd->interface_table.num_ipv4_interfaces)
		port.output_info.intf_name = iprmd->interface_table.intf_info_ptr_array[iface]->full_name;
	netlab_ref_Inet_Cmn_Rte_Table_Entry_Add_Options (iprmd->ip_route_table, OPC_NIL, ipb_prefix (dest, len),
		ipb_inet_v4 (next_hop), port, metric, ipb_proc_id (proto, source_id), admin_distance,
		IPC_CMN_RTE_TABLE_ENTRY_NO_OPTION);
	}

void
netlab_ipb_push_route_delete (void* iprmd_v, unsigned int dest, int len, int proto, long long source_id)
	{
	++ipb_push_calls;
	IpT_Rte_Module_Data* iprmd = (IpT_Rte_Module_Data*) iprmd_v;
	ipb_pr_info_refresh (iprmd);
	netlab_ref_Inet_Cmn_Rte_Table_Route_Delete (iprmd->ip_route_table, ipb_prefix (dest, len),
		ipb_proc_id (proto, source_id));
	}

void
netlab_ipb_push_entry_delete (void* iprmd_v, unsigned int dest, int len, unsigned int next_hop, int proto,
	long long source_id)
	{
	++ipb_push_calls;
	IpT_Rte_Module_Data* iprmd = (IpT_Rte_Module_Data*) iprmd_v;
	ipb_pr_info_refresh (iprmd);
	netlab_ref_Inet_Cmn_Rte_Table_Entry_Delete (iprmd->ip_route_table, ipb_prefix (dest, len),
		ipb_inet_v4 (next_hop), ipb_proc_id (proto, source_id));
	}

/* ---- The mirror to this product's table -----------------------------------------------------
 * The four public names, wrapping the reference's: the reference's runs first, then the same
 * call is made to ip::Fib through netlab_ipb_native_*. Only a call on a bridged node's own table
 * is passed on -- not on a VRF table (ip_vrf_table.ex.c) and not on an IPv6 prefix, which ip::Fib
 * does not hold. The calls ip_cmn_rte_table.ex.c makes to these names itself (:2345, :2396, :2574,
 * :2948, all static-route handling, which is this product's IP's own) go to the reference's
 * directly, because the renaming is of the whole file. */
static IpT_Rte_Module_Data*
ipb_bridged (IpT_Cmn_Rte_Table* route_table, IpT_Dest_Prefix* dest_prefix)
	{
	IpT_Rte_Module_Data* iprmd;
	if (route_table == OPC_NIL || route_table->vrf_table_ptr != OPC_NIL)
		return OPC_NIL;
	if (ip_cmn_rte_table_dest_prefix_addr_family_get (*dest_prefix) != InetC_Addr_Family_v4)
		return OPC_NIL;
	iprmd = (IpT_Rte_Module_Data*) netlab_ipb_module_data_of ((long long) route_table->node_objid);
	if (iprmd == OPC_NIL || iprmd->ip_route_table != route_table)
		return OPC_NIL;
	return iprmd;
	}

static void
ipb_prefix_split (IpT_Dest_Prefix* p, unsigned int* dest, int* len)
	{
	*dest = (unsigned int) ip_cmn_rte_table_dest_prefix_ipv4_addr_get (*p);
	*len = ipb_mask_len ((unsigned int) ip_cmn_rte_table_dest_prefix_ipv4_mask_get (*p));
	}

Compcode
Inet_Cmn_Rte_Table_Entry_Add_Options (IpT_Cmn_Rte_Table* route_table, void* src_obj_ptr,
	IpT_Dest_Prefix dest_prefix, InetT_Address next_hop, IpT_Port_Info port_info,
	int metric, IpT_Rte_Proc_Id proto, int admin_distance, int options)
	{
	Compcode				rc;
	IpT_Rte_Module_Data*	iprmd;
	unsigned int			dest;
	int						len;

	rc = netlab_ref_Inet_Cmn_Rte_Table_Entry_Add_Options (route_table, src_obj_ptr, dest_prefix, next_hop,
		port_info, metric, proto, admin_distance, options);
	iprmd = ipb_bridged (route_table, &dest_prefix);
	if (iprmd != OPC_NIL && next_hop.addr_family == InetC_Addr_Family_v4)
		{
		ipb_prefix_split (&dest_prefix, &dest, &len);
		netlab_ipb_native_add ((long long) iprmd->node_id, dest, len, (unsigned int) next_hop.address.ipv4_addr,
			port_info.intf_tbl_index, port_info.minor_port, (double) metric,
			IP_CMN_RTE_TABLE_ROUTEPROC_PROTOCOL (proto), (long long) IP_CMN_RTE_TABLE_ROUTEPROC_AS_NUMBER (proto),
			admin_distance, (options & IPC_CMN_RTE_TABLE_ENTRY_ADD_INDIRECT_NEXTHOP_OPTION) != 0);
		}
	return rc;
	}

Compcode
Inet_Cmn_Rte_Table_Entry_Delete (IpT_Cmn_Rte_Table* route_table, IpT_Dest_Prefix dest_prefix,
	InetT_Address next_hop, IpT_Rte_Proc_Id proto)
	{
	Compcode				rc;
	IpT_Rte_Module_Data*	iprmd;
	unsigned int			dest;
	int						len;

	iprmd = ipb_bridged (route_table, &dest_prefix);
	if (iprmd != OPC_NIL)
		ipb_pr_info_refresh (iprmd);
	rc = netlab_ref_Inet_Cmn_Rte_Table_Entry_Delete (route_table, dest_prefix, next_hop, proto);
	if (iprmd != OPC_NIL && next_hop.addr_family == InetC_Addr_Family_v4)
		{
		ipb_prefix_split (&dest_prefix, &dest, &len);
		netlab_ipb_native_entry_delete ((long long) iprmd->node_id, dest, len, (unsigned int) next_hop.address.ipv4_addr,
			IP_CMN_RTE_TABLE_ROUTEPROC_PROTOCOL (proto), (long long) IP_CMN_RTE_TABLE_ROUTEPROC_AS_NUMBER (proto));
		}
	return rc;
	}

Compcode
Inet_Cmn_Rte_Table_Route_Delete (IpT_Cmn_Rte_Table* route_table, IpT_Dest_Prefix dest_prefix, IpT_Rte_Proc_Id proto)
	{
	Compcode				rc;
	IpT_Rte_Module_Data*	iprmd;
	unsigned int			dest;
	int						len;

	iprmd = ipb_bridged (route_table, &dest_prefix);
	if (iprmd != OPC_NIL)
		ipb_pr_info_refresh (iprmd);
	rc = netlab_ref_Inet_Cmn_Rte_Table_Route_Delete (route_table, dest_prefix, proto);
	if (iprmd != OPC_NIL)
		{
		ipb_prefix_split (&dest_prefix, &dest, &len);
		netlab_ipb_native_route_delete ((long long) iprmd->node_id, dest, len,
			IP_CMN_RTE_TABLE_ROUTEPROC_PROTOCOL (proto), (long long) IP_CMN_RTE_TABLE_ROUTEPROC_AS_NUMBER (proto));
		}
	return rc;
	}

/* An update moves one next hop of the protocol's entry to another, or re-states its metric. In
 * ip::Fib that is an add of the new hop -- which, for the hop the entry already has, sets the
 * metric, the reference's own update case (src/fib.cpp, finding I17) -- and then, when the hop
 * moved, the delete of the old one. In that order, so the entry is never without a hop. */
Compcode
Inet_Cmn_Rte_Table_Entry_Update (IpT_Cmn_Rte_Table* route_table, IpT_Dest_Prefix dest_prefix,
	InetT_Address next_hop, IpT_Rte_Proc_Id proto, InetT_Address new_next_hop, IpT_Port_Info new_port_info,
	int new_metric, void* src_obj_ptr)
	{
	Compcode				rc;
	IpT_Rte_Module_Data*	iprmd;
	IpT_Cmn_Rte_Table_Entry*	entry = OPC_NIL;
	unsigned int			dest;
	int						len;
	int						admin = 0;

	rc = netlab_ref_Inet_Cmn_Rte_Table_Entry_Update (route_table, dest_prefix, next_hop, proto, new_next_hop,
		new_port_info, new_metric, src_obj_ptr);
	iprmd = ipb_bridged (route_table, &dest_prefix);
	if (iprmd != OPC_NIL && rc == OPC_COMPCODE_SUCCESS && next_hop.addr_family == InetC_Addr_Family_v4 &&
		new_next_hop.addr_family == InetC_Addr_Family_v4)
		{
		if (inet_cmn_rte_table_entry_exists (route_table, dest_prefix, &entry) == OPC_COMPCODE_SUCCESS && entry != OPC_NIL)
			admin = entry->admin_distance;
		ipb_prefix_split (&dest_prefix, &dest, &len);
		netlab_ipb_native_add ((long long) iprmd->node_id, dest, len, (unsigned int) new_next_hop.address.ipv4_addr,
			new_port_info.intf_tbl_index, new_port_info.minor_port, (double) new_metric,
			IP_CMN_RTE_TABLE_ROUTEPROC_PROTOCOL (proto), (long long) IP_CMN_RTE_TABLE_ROUTEPROC_AS_NUMBER (proto),
			admin, 0);
		if (next_hop.address.ipv4_addr != new_next_hop.address.ipv4_addr)
			netlab_ipb_native_entry_delete ((long long) iprmd->node_id, dest, len, (unsigned int) next_hop.address.ipv4_addr,
				IP_CMN_RTE_TABLE_ROUTEPROC_PROTOCOL (proto), (long long) IP_CMN_RTE_TABLE_ROUTEPROC_AS_NUMBER (proto));
		}
	return rc;
	}

/* ---- The module-data lookup -----------------------------------------------------------------
 * ip_support_module_data_get answers OPC_NIL for a node with no entry, which the reference means
 * as "not an IP node" (ip_support.ex.c:873-876). Here a node can have this product's IP and no
 * entry, because the bridge builds module data only for a node that holds a reference model of
 * the layer; answering OPC_NIL for it would tell the caller something false. Such a node is
 * answered with a VIEW of its IP module data in the reference's layout, built from this product's
 * interface table (src/ref_ip_support.cpp, netlab_ref_ip_rte_view_get; src/ref_ip_rte_view.c says
 * which members it fills), which is OPC_NIL only while that IP has no interface table yet. Finding
 * K102. */
IpT_Rte_Module_Data* netlab_ref_ip_support_module_data_get (Objid node_objid);

DLLEXPORT IpT_Rte_Module_Data*
ip_support_module_data_get (Objid node_objid)
	{
	IpT_Rte_Module_Data* iprmd = netlab_ref_ip_support_module_data_get (node_objid);
	if (iprmd == OPC_NIL)
		iprmd = (IpT_Rte_Module_Data*) netlab_ipb_module_data_early ((long long) node_objid);
	if (iprmd == OPC_NIL && netlab_ipb_node_has_ip ((long long) node_objid))
		iprmd = netlab_ref_ip_rte_view_get (node_objid);
	return iprmd;
	}

/* ---- Read back, for tests -------------------------------------------------------------------- */
int
netlab_ipb_mirror_entry (void* iprmd_v, unsigned int dest, int len, int* proto, long long* source_id,
	int* admin_distance, int* num_hops, unsigned int* first_hop)
	{
	IpT_Rte_Module_Data*		iprmd = (IpT_Rte_Module_Data*) iprmd_v;
	IpT_Cmn_Rte_Table_Entry*	entry = OPC_NIL;
	IpT_Next_Hop_Entry*			hop;

	if (inet_cmn_rte_table_entry_exists (iprmd->ip_route_table, ipb_prefix (dest, len), &entry) != OPC_COMPCODE_SUCCESS ||
		entry == OPC_NIL)
		return 0;
	*proto = IP_CMN_RTE_TABLE_ROUTEPROC_PROTOCOL (entry->route_src_proto);
	*source_id = (long long) IP_CMN_RTE_TABLE_ROUTEPROC_AS_NUMBER (entry->route_src_proto);
	*admin_distance = entry->admin_distance;
	*num_hops = (entry->next_hop_list != OPC_NIL) ? op_prg_list_size (entry->next_hop_list) : 0;
	*first_hop = 0;
	if (*num_hops > 0)
		{
		hop = (IpT_Next_Hop_Entry*) op_prg_list_access (entry->next_hop_list, OPC_LISTPOS_HEAD);
		*first_hop = (unsigned int) hop->next_hop.address.ipv4_addr;
		}
	return 1;
	}

int
netlab_ipb_mirror_size (void* iprmd_v)
	{
	return ((IpT_Rte_Module_Data*) iprmd_v)->ip_route_table->num_entries;
	}

/* ---- The IP observer's relay -----------------------------------------------------------------
 * The reference's ip_dispatch creates an ip_observer child (ip_dispatch.pr.c:2751), steers the
 * node's failure and recovery interrupts to it, and the child hands each one to every client that
 * registered for it with ip_observer_client_register (ip/ip_observer.ex.c), as a forced remote
 * interrupt carrying the client's record as the event state. This product's IP is its own and has
 * no such child: it relays to its own clients (ip::ModuleData::fail_rec_clients) and then calls the
 * hook that brings us here (src/ip_rte_bridge.cpp, ip::set_fail_rec_hook), with the event it has
 * already classified -- the code (IPC_INTRPT_TYPE_LINK_FAIL ... _NODE_RECOVER, the same four
 * numbers as this product's ip::kCodeLinkFail ...), the interface index, which is the bridge's
 * interface-table index too, and the failed object.
 *
 * REFERENCE-COPY BEGIN ip/ip_observer.pr.c:81-245 (ip_observer_fail_rec_handle) and :296-322
 * (ip_observer_client_invoke). */
static void
ipb_observer_client_invoke (List* observer_client_info_lptr, int intrpt_code,
	int fail_rec_link_intf_index, int fail_rec_member_intf_index, Objid fail_rec_objid)
	{
	IpT_Observer_Client_Info* 	observer_client_info_ptr;
	int 						i;

	FIN (ipb_observer_client_invoke (observer_client_info_lptr, intrpt_code));

	for (i=0; i < op_prg_list_size (observer_client_info_lptr); i++)
		{
		observer_client_info_ptr = (IpT_Observer_Client_Info*)
			op_prg_list_access (observer_client_info_lptr, i);

		observer_client_info_ptr->interface_index = fail_rec_link_intf_index;
		observer_client_info_ptr->member_intf_index = fail_rec_member_intf_index;
		observer_client_info_ptr->fail_rec_objid = fail_rec_objid;

		/* ADAPTED: the reference's ODB trace of the match is left out, and the print procedure
		 * it installs with the state (ip_observer_clent_info_print_proc) is not: this kernel's
		 * op_ev_state_install discards a print procedure (process/src/kp.cpp:383). */
		op_ev_state_install (observer_client_info_ptr, OPC_NIL);
		op_intrpt_force_remote (intrpt_code, observer_client_info_ptr->client_mod_id);
		op_ev_state_install (NULL, OPC_NIL);
		}

	FOUT;
	}

void
netlab_ipb_fail_rec (void* iprmd_v, int intrpt_type, int fail_rec_link_intf_index, long long fail_rec_objid_ll)
	{
	IpT_Rte_Module_Data*	iprmd_ptr = (IpT_Rte_Module_Data*) iprmd_v;
	Objid					my_node_objid = iprmd_ptr->node_id;
	Objid 					fail_rec_obj_id = (Objid) fail_rec_objid_ll;
	int						fail_rec_link_member_intf_index;
	char*					intf_name;
	char					temp_str [1035];
	List*					observer_client_info_lptr;
	IpT_Interface_Info		*phys_intf_info_ptr, *ith_subintf_ptr;
	IpT_Group_Intf_Info*	group_info_ptr;

	FIN (netlab_ipb_fail_rec (iprmd_v, intrpt_type, fail_rec_link_intf_index, fail_rec_objid_ll));

	/* ADAPTED: the reference tells a link event from a node event by the type of the failed
	 * object, and finds the interface from the link (ip_rte_phys_intf_index_from_link_id_obtain_core);
	 * this product's IP has made both decisions already, and an interface it could not place
	 * comes as IPC_INTF_INDEX_INVALID, where the reference returns without relaying. */
	if (intrpt_type == IPC_INTRPT_TYPE_LINK_FAIL || intrpt_type == IPC_INTRPT_TYPE_LINK_RECOVER)
		{
		if (IPC_INTF_INDEX_INVALID == fail_rec_link_intf_index ||
			!inet_rte_intf_tbl_index_valid (iprmd_ptr, fail_rec_link_intf_index))
			{
			FOUT;
			}

		/* Get a pointer to the corresponding physical interface.	*/
		phys_intf_info_ptr = inet_rte_intf_tbl_access (iprmd_ptr, fail_rec_link_intf_index);

		/* Check if it is an interface group.	*/
		if (ip_rte_intf_is_group (phys_intf_info_ptr))
			{
			/* ADAPTED: the reference has the member index from the link lookup; the bridge
			 * builds no group interface (src/ip_rte_bridge.c, ipb_iface_build), so this is
			 * not reached. */
			fail_rec_link_member_intf_index = 0;
			group_info_ptr = phys_intf_info_ptr->phys_intf_info_ptr->group_info_ptr;
			intf_name = group_info_ptr->member_intf_array[fail_rec_link_member_intf_index].intf_name;
			}
		else
			{
			fail_rec_link_member_intf_index = IPC_INTF_INDEX_INVALID;
			intf_name = ip_rte_intf_name_get (phys_intf_info_ptr);
			}

		/* Obtain clients registered against keyword "Any" and invoke them */
		sprintf (temp_str, "%d:Any", my_node_objid);
		observer_client_info_lptr = ip_observer_client_info_get (temp_str);
		if (observer_client_info_lptr != OPC_NIL)
			ipb_observer_client_invoke (observer_client_info_lptr, intrpt_type,
				fail_rec_link_intf_index, fail_rec_link_member_intf_index, fail_rec_obj_id);

		/* Obtain clients registered against keyword "Any_Link" and invoke them */
		sprintf (temp_str, "%d:Any_Link", my_node_objid);
		observer_client_info_lptr = ip_observer_client_info_get (temp_str);
		if (observer_client_info_lptr != OPC_NIL)
			ipb_observer_client_invoke (observer_client_info_lptr, intrpt_type,
				fail_rec_link_intf_index, fail_rec_link_member_intf_index, fail_rec_obj_id);

		/* Unless the link is connected to a group interface, invoke	*/
		/* any clients registered for the nodes local interfaces.		*/
		if (! ip_rte_intf_is_group (phys_intf_info_ptr))
			{
			sprintf (temp_str, "%d:Local_Links", my_node_objid);
			observer_client_info_lptr = ip_observer_client_info_get (temp_str);
			if (observer_client_info_lptr != OPC_NIL)
				ipb_observer_client_invoke (observer_client_info_lptr, intrpt_type,
					fail_rec_link_intf_index, fail_rec_link_member_intf_index, fail_rec_obj_id);
			}

		/* Obtain clients registered against particular interface-name and invoke them */
		sprintf (temp_str, "%d:%s", my_node_objid, intf_name);
		observer_client_info_lptr = ip_observer_client_info_get (temp_str);
		if (observer_client_info_lptr != OPC_NIL)
			ipb_observer_client_invoke (observer_client_info_lptr, intrpt_type,
				fail_rec_link_intf_index, fail_rec_link_member_intf_index, fail_rec_obj_id);

		/* Unless this is a group interface, obtain clients registered against	*/
		/* the subinterfaces of the interface.									*/
		if (! ip_rte_intf_is_group (phys_intf_info_ptr))
			{
			int		num_subinterfaces, ith_subintf;

			num_subinterfaces = ip_rte_num_subinterfaces_get (phys_intf_info_ptr);
			for (ith_subintf = 0; ith_subintf < num_subinterfaces; ith_subintf++)
				{
				ith_subintf_ptr = ip_rte_ith_subintf_info_get (phys_intf_info_ptr, ith_subintf);
				if (ip_rte_intf_is_shutdown (ith_subintf_ptr))
					continue;
				intf_name = ip_rte_intf_name_get (ith_subintf_ptr);
				sprintf (temp_str, "%d:%s", my_node_objid, intf_name);
				observer_client_info_lptr = ip_observer_client_info_get (temp_str);
				if (observer_client_info_lptr != OPC_NIL)
					ipb_observer_client_invoke (observer_client_info_lptr,
						intrpt_type, fail_rec_link_intf_index, fail_rec_link_member_intf_index, fail_rec_obj_id);
				}
			}
		}
	else
		{
		/* Handle node failure and recovery events */
		char node_name [OMSC_HNAME_MAX_LEN] = "Unknown";

		oms_tan_hname_get (fail_rec_obj_id, node_name);
		if (strcmp (node_name, "Unknown"))
			{
			/* Obtain clients registered against keyword nodename and invoke them */
			sprintf (temp_str, "%d:%s", my_node_objid, node_name);
			observer_client_info_lptr = ip_observer_client_info_get (temp_str);
			if (observer_client_info_lptr != OPC_NIL)
				ipb_observer_client_invoke (observer_client_info_lptr, intrpt_type,
					-1, -1, fail_rec_obj_id);
			}

		/* Obtain clients registered against keyword "Any" and invoke them */
		sprintf (temp_str, "%d:Any", my_node_objid);
		observer_client_info_lptr = ip_observer_client_info_get (temp_str);
		if (observer_client_info_lptr != OPC_NIL)
			ipb_observer_client_invoke (observer_client_info_lptr, intrpt_type,
				-1, -1, fail_rec_obj_id);

		/* Obtain clients registered against keyword "Any_Link" and invoke them */
		sprintf (temp_str, "%d:Any_Node", my_node_objid);
		observer_client_info_lptr = ip_observer_client_info_get (temp_str);
		if (observer_client_info_lptr != OPC_NIL)
			ipb_observer_client_invoke (observer_client_info_lptr, intrpt_type,
				-1, -1, fail_rec_obj_id);
		}

	FOUT;
	}
/* REFERENCE-COPY END */
