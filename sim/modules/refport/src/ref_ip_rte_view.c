/* ref_ip_rte_view.c -- a reference-layout view of one node's IP interface table, for the
 * reference models that read ANOTHER node's IP module data (ref/src/serial_hub.pr.c is the first).
 *
 * PROVENANCE: ours, in two parts, with one procedure ADAPTED from the reference.
 *
 *   (1) netlab_ref_ip_rte_view_create and _destroy. The reference's IpT_Rte_Module_Data is
 *       the module memory of its own ip_dispatch; this product's IP is its own (sim/modules/ip),
 *       so there is no such structure to hand out. These two build one from the rows our C++
 *       seam (src/ref_ip_support.cpp, netlab_ref_ip_rte_view_get) reads off our IP's interface
 *       table. Only the members listed in netlab_ref_ip_rte_view_create are filled; every other
 *       member of the module data and of each interface is zero / OPC_NIL, and a model that reads
 *       one of those reads nothing this product computed. The layouts are the reference's own
 *       headers (ref/include/ip_rte_support.h, ip_rte_v4.h), included and not restated. The view
 *       is what ip_support_module_data_get answers for an IP node the bridge to the IP support
 *       layer built no module data for (src/ip_rte_bridge.c; finding K102).
 *       Until the merge with the IP support layer (2026-12-24) this file also held verbatim
 *       copies of three procedures of ip/ip_rte_support.ex.c -- ip_rte_intf_tbl_access,
 *       inet_rte_intf_tbl_access and ip_rte_phys_intf_index_from_link_id_obtain_core -- which the
 *       reference's whole file, now in the build (ref/src/ip_rte_support.ex.c), defines.
 *
 *   (2) rsvp_hop_in_record_route_set, a refusal by name (at the end of the file).
 *
 *   ADAPTED: view_first_loopback, whose conditions are those of ip/ip_dispatch.pr.c,
 *   ip_dispatch_intf_table_create (:8427-8742), over the interfaces this file builds; the comment
 *   above it gives the lines and what is left out.
 *
 * This is C and not C++ because ip_rte_support.h reaches the reference's vos.h, which cannot be
 * compiled as C++ (vos.h:1779); oma_ot_shim.c says the same.
 */

#include <stdlib.h>
#include <stdio.h>

#include <opnet.h>
/* The reference's headers below declare nineteen procedures with an open parameter list
 * (ip_dgram_sup.h:284-304, mpls_support.h, oms_basetraf_ext.h, llm_support.h, oms_bgutil.h,
 * udp_dgram_sup.h). Clang has -Wstrict-prototypes on for this module's own C and GCC does not, so
 * the warning is silenced for these includes alone, as include/opnet.h does for its one typedef:
 * the code of this file keeps the full bar, and the headers are not edited. */
#if defined(__clang__)
#  pragma clang diagnostic push
#  pragma clang diagnostic ignored "-Wstrict-prototypes"
#endif
#include <ip_addr_v4.h>
#include <ip_rte_v4.h>
#include <ip_rte_support.h>
#include <ip_grouping.h>
#include <rsvp.h>
#if defined(__clang__)
#  pragma clang diagnostic pop
#endif

#include "ref_ip_rte_view.h"

static IpT_Address
view_mask_of (int prefix_length)
	{
	if (prefix_length <= 0)
		return (IpT_Address) 0;
	if (prefix_length >= 32)
		return (IpT_Address) 0xFFFFFFFFu;
	return (IpT_Address) (0xFFFFFFFFu << (32 - prefix_length));
	}

/* first_loopback_intf_index, as ip_dispatch sets it (ip/ip_dispatch.pr.c,
 * ip_dispatch_intf_table_create: the start value at :8427, the loopback test at :8542-8562, the
 * candidate at :8611-8625, the fallback at :8727-8742). ADAPTED from those lines: the conditions
 * are the reference's, over the interfaces built above, with the reference's own macros; what is
 * left out is what this product's IP has none of, and says so.
 *   1. The first loopback that is not shut down, is IPv4-active and has an address, among the
 *      interfaces with no input stream: the loopback test is the `else` of the input-stream test
 *      at :8519. (The reference also passes over a dual-MSFC alternate address; this product has
 *      none.)
 *   2. Failing one, the first interface that is not shut down, is IPv4-active, is not unnumbered
 *      and has an address -- the "candidate". (Unnumbered interfaces never reach a view:
 *      src/ref_ip_support.cpp refuses them by name. Subinterfaces, which the reference also walks
 *      at :8690-8705, this product has none of.)
 *   3. Failing that, inet_first_ipv4_intf_index_get, which is 0 (ip_rte_support.h:622), when
 *      the node has an IPv4 interface at all; otherwise IPC_INTF_INDEX_INVALID
 *      (IPC_MCAST_MAJOR_PORT_INVALID, ip_rte_support.h:104, is the same value).
 * So a node whose only loopback has no address answers a physical interface, or row 0, and
 * ip_loopback_address_from_node_id, which takes the address only of an interface whose status is
 * Loopback, answers IPC_ADDR_INVALID for it (ip_rte_support.ex.c:9120-9141), as the reference's
 * does for the same table. Each row of the view is IPv4: this product's IP is IPv4 only. */
static int
view_first_loopback (IpT_Rte_Module_Data* iprmd_ptr)
	{
	int						i;
	int						candidate = IPC_MCAST_MAJOR_PORT_INVALID;
	const int				num_rows = (int) iprmd_ptr->interface_table.total_interfaces;
	IpT_Interface_Info*		intf_ptr;

	for (i = 0; i < num_rows; i++)
		{
		intf_ptr = iprmd_ptr->interface_table.intf_info_ptr_array[i];
		if ((IPC_PORT_NUM_INVALID == ip_rte_intf_in_port_num_get (intf_ptr)) &&
			ip_rte_intf_is_loopback (intf_ptr) && ! ip_rte_intf_is_shutdown (intf_ptr) &&
			ip_rte_intf_ipv4_active (intf_ptr) && ! ip_rte_intf_no_ip_address (intf_ptr))
			return i;
		if ((IPC_MCAST_MAJOR_PORT_INVALID == candidate) && ! ip_rte_intf_is_shutdown (intf_ptr) &&
			ip_rte_intf_ipv4_active (intf_ptr) && ! ip_rte_intf_unnumbered (intf_ptr) &&
			! ip_rte_intf_no_ip_address (intf_ptr))
			candidate = i;
		}
	if (iprmd_ptr->interface_table.num_ipv4_interfaces == 0)
		return IPC_INTF_INDEX_INVALID;
	if (IPC_MCAST_MAJOR_PORT_INVALID != candidate)
		return candidate;
	return inet_first_ipv4_intf_index_get (iprmd_ptr);
	}

IpT_Rte_Module_Data*
netlab_ref_ip_rte_view_create (Objid node_objid, Objid module_objid, int num_rows,
	const NetlabRefIpRteRow* rows)
	{
	IpT_Rte_Module_Data*	iprmd_ptr;
	int						i;

	/* Filled, from our IP (sim/modules/ip, ModuleData and its IfaceTable):
	 *   module_id, node_id
	 *   interface_table.intf_info_ptr_array, .total_interfaces, .num_ipv4_interfaces (both the
	 *     row count: this product's IP is IPv4 only), .first_ipv6_intf_ptr (one past the end)
	 * and for each row, in our table's order (physical interfaces by configuration row, then
	 * loopbacks -- the reference's order for a node without subinterfaces):
	 *   inet_addr_range                     our primary address and prefix; a row without an
	 *                                       address carries InetI_No_Ipv4_Address
	 *   subintf_addr_index                  IPC_SUBINTF_PHYS_INTF (this product has no
	 *                                       subinterfaces)
	 *   phys_intf_info_ptr->ip_addr_index, port_num, in_port_num, connected_link_objid,
	 *     link_bandwidth, intf_status, link_status
	 *   phys_intf_info_ptr->num_subinterfaces  0, subintf_pptr OPC_NIL
	 *   addr_range_ptr                      the same address and mask in the IPv4 form, which
	 *                                       the reference's macros read: ip_rte_intf_ipv4_active
	 *                                       is `addr_range_ptr != OPC_NIL`, and
	 *                                       ip_rte_intf_no_ip_address and
	 *                                       ip_loopback_address_from_node_id read through it
	 *                                       (ip_rte_support.h:638, :720; ip_rte_support.ex.c:9130).
	 *                                       A row without an address carries IpI_No_Ip_Address
	 *                                       and IpI_Broadcast_Addr, as ip_dispatch gives an IPv4
	 *                                       interface without one (ip/ip_dispatch.pr.c:3343,
	 *                                       :10722)
	 * and, once the rows are built,
	 *   first_loopback_intf_index           by ip_dispatch's own rule (view_first_loopback above)
	 *   first_ipv6_loopback_intf_index      IPC_INTF_INDEX_INVALID, ip_dispatch's start value
	 *                                       (:8428), which it changes only for a node with an
	 *                                       IPv6 interface (:8744-8745). Left zero, as it was
	 *                                       until 2026-12-30, it said "IPv6 is active on this
	 *                                       node" (ip_rte_support.h:617, ip_rte_node_ipv6_active).
	 */
	iprmd_ptr = (IpT_Rte_Module_Data*) calloc (1, sizeof (IpT_Rte_Module_Data));
	iprmd_ptr->module_id = module_objid;
	iprmd_ptr->node_id = node_objid;
	iprmd_ptr->interface_table.intf_info_ptr_array = (IpT_Interface_Info**)
		calloc ((size_t) (num_rows > 0 ? num_rows : 1), sizeof (IpT_Interface_Info*));
	iprmd_ptr->interface_table.total_interfaces = (unsigned short) num_rows;
	iprmd_ptr->interface_table.num_ipv4_interfaces = (unsigned short) num_rows;
	iprmd_ptr->interface_table.first_ipv6_intf_ptr = iprmd_ptr->interface_table.intf_info_ptr_array + num_rows;

	for (i = 0; i < num_rows; i++)
		{
		IpT_Interface_Info*			intf_ptr = (IpT_Interface_Info*) calloc (1, sizeof (IpT_Interface_Info));
		IpT_Phys_Interface_Info*	phys_ptr = (IpT_Phys_Interface_Info*) calloc (1, sizeof (IpT_Phys_Interface_Info));
		InetT_Address				addr;

		phys_ptr->ip_addr_index = (short) rows[i].addr_index;
		phys_ptr->port_num = (short) rows[i].out_strm;
		phys_ptr->in_port_num = (short) rows[i].in_strm;
		phys_ptr->connected_link_objid = rows[i].link_objid;
		phys_ptr->link_bandwidth = rows[i].link_bandwidth;
		phys_ptr->intf_status = (IpT_Interface_Status) rows[i].status;
		phys_ptr->link_status = (short) (rows[i].link_up ? 1 : 0);
		phys_ptr->num_subinterfaces = 0;
		phys_ptr->subintf_pptr = OPC_NIL;

		if (rows[i].has_address)
			addr = inet_address_from_ipv4_address_create ((IpT_Address) rows[i].address);
		else
			addr = inet_address_copy (InetI_No_Ipv4_Address);
		intf_ptr->inet_addr_range = inet_address_range_create (addr,
			inet_smask_from_length_create (rows[i].has_address ? rows[i].prefix_length : 32));
		inet_address_destroy (addr);
		intf_ptr->addr_range_ptr = rows[i].has_address
			? ip_address_range_create ((IpT_Address) rows[i].address, view_mask_of (rows[i].prefix_length))
			: ip_address_range_create (IpI_No_Ip_Address, IpI_Broadcast_Addr);
		intf_ptr->subintf_addr_index = IPC_SUBINTF_PHYS_INTF;
		intf_ptr->phys_intf_info_ptr = phys_ptr;

		iprmd_ptr->interface_table.intf_info_ptr_array[i] = intf_ptr;
		}

	iprmd_ptr->first_loopback_intf_index = view_first_loopback (iprmd_ptr);
	iprmd_ptr->first_ipv6_loopback_intf_index = IPC_INTF_INDEX_INVALID;

	return iprmd_ptr;
	}

void
netlab_ref_ip_rte_view_destroy (IpT_Rte_Module_Data* iprmd_ptr)
	{
	int		i;

	if (iprmd_ptr == OPC_NIL)
		return;
	for (i = 0; i < iprmd_ptr->interface_table.total_interfaces; i++)
		{
		IpT_Interface_Info*	intf_ptr = iprmd_ptr->interface_table.intf_info_ptr_array[i];
		inet_address_range_destroy (&intf_ptr->inet_addr_range);
		ip_address_range_destroy (intf_ptr->addr_range_ptr);
		free (intf_ptr->phys_intf_info_ptr);
		free (intf_ptr);
		}
	free (iprmd_ptr->interface_table.intf_info_ptr_array);
	free (iprmd_ptr);
	}

/* ---- ours: rsvp_hop_in_record_route_set --------------------------------------------------------
 * The reference defines it in rsvp/rsvp_support.ex.c, unported, over the RSVP message structures
 * of its own rsvp process; this product's RSVP is its own (sim/modules/rsvp) and its messages
 * carry no RsvpT_Sender_Descr. The one caller here is serial_hub, for an RSVP datagram whose
 * message has a label request (ref/src/serial_hub.pr.c, ip_hub_record_route_in_rsvp_packet), and
 * it reaches this only after op_pk_nfd_access has materialised the message's `fields`, which no
 * materialiser does for our RSVP formats -- so that access aborts by name first. This body is the
 * second line of the same refusal, so that the archive links whole and nothing returns as if a
 * hop had been recorded. */
extern void netlab_refport_unimplemented (const char* name);

void
rsvp_hop_in_record_route_set (RsvpT_Sender_Descr* sender_descr_ptr, IpT_Address ip_address, char* node_name)
	{
	(void) sender_descr_ptr;
	(void) ip_address;
	(void) node_name;
	netlab_refport_unimplemented ("rsvp_hop_in_record_route_set (the reference's RSVP message structures)");
	}
