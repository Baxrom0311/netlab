/* ref_ip_rte_view.c -- a reference-layout view of one node's IP interface table, for the
 * reference models that read ANOTHER node's IP module data (ref/src/serial_hub.pr.c is the first).
 *
 * PROVENANCE: two parts, kept apart.
 *
 *   (1) OURS: netlab_ref_ip_rte_view_create and _destroy. The reference's IpT_Rte_Module_Data is
 *       the module memory of its own ip_dispatch; this product's IP is its own (sim/modules/ip),
 *       so there is no such structure to hand out. These two build one from the rows our C++
 *       seam (src/ref_ip_support.cpp, ip_support_module_data_get) reads off our IP's interface
 *       table. Only the members listed in netlab_ref_ip_rte_view_create are filled; every other
 *       member of the module data and of each interface is zero / OPC_NIL, and a model that reads
 *       one of those reads nothing this product computed. The layouts are the reference's own
 *       headers (ref/include/ip_rte_support.h, ip_rte_v4.h), included and not restated.
 *
 *   (2) THE REFERENCE'S CODE, copied verbatim (indentation and comments included) from
 *       ~/opnet_std/std/ip/ip_rte_support.ex.c: ip_rte_intf_tbl_access (:3671-3696),
 *       inet_rte_intf_tbl_access (:3725-3750) and ip_rte_phys_intf_index_from_link_id_obtain_core
 *       (:3946-4010). Not our work; used under the permission recorded in sim/CONTRACT.md. The only
 *       change is that each is preceded by a line naming its source. The rest of that file is not
 *       ported: with it, serial_hub's link closure is the 30 files sim/tools/opnet/port_rank.py
 *       measures (sim/docs/node-models.md, "serial_hub"); without it, four procedures.
 *
 * (3) OURS: rsvp_hop_in_record_route_set, inet_rte_is_local_intf_name and
 *     ip_qos_tos_value_to_tos_name_convert, refusals by name (at the end of the file).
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
#include <ip_qos_support.h>
#if defined(__clang__)
#  pragma clang diagnostic pop
#endif

#include "ref_ip_rte_view.h"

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
		intf_ptr->subintf_addr_index = IPC_SUBINTF_PHYS_INTF;
		intf_ptr->phys_intf_info_ptr = phys_ptr;

		iprmd_ptr->interface_table.intf_info_ptr_array[i] = intf_ptr;
		}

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
		free (intf_ptr->phys_intf_info_ptr);
		free (intf_ptr);
		}
	free (iprmd_ptr->interface_table.intf_info_ptr_array);
	free (iprmd_ptr);
	}

/* ---- the reference's, verbatim: ip/ip_rte_support.ex.c:3671-3696 ---------------------------- */
IpT_Interface_Info*	
ip_rte_intf_tbl_access (struct IpT_Rte_Module_Data* iprmd_ptr, int i)
	{
	/** This function returns the ith element in the table	**/

	FIN (ip_rte_intf_tbl_access (iprmd_ptr, i));

	/* Make sure that the index specified is less than the	*/
	/* number of interfaces.								*/
	if ((i < ip_rte_num_interfaces_get (iprmd_ptr)) &&
		(i >= 0))
		{
		FRET (iprmd_ptr->interface_table.intf_info_ptr_array[i]);
		}
	else
		{
		/* The interface table index is invalid. Generate a	*/
		/* recoverable error.								*/
		char	msg_str[128];
		sprintf (msg_str, "(%d) is invalid. The interface table size is %d.", i, ip_rte_num_interfaces_get (iprmd_ptr));
		op_sim_error (OPC_SIM_ERROR_RECOVER, "In function ip_rte_intf_tbl_access, the specified index", msg_str);
		}

	/* Dummy return call just to avoid compilation warnings*/
	FRET (OPC_NIL);
	}

/* ---- the reference's, verbatim: ip/ip_rte_support.ex.c:3725-3750 ---------------------------- */
IpT_Interface_Info*	
inet_rte_intf_tbl_access (struct IpT_Rte_Module_Data* iprmd_ptr, int i)
	{
	/** This function returns the ith element in the table	**/

	FIN (inet_rte_intf_tbl_access (iprmd_ptr, i));

	/* Make sure that the index specified is less than the	*/
	/* number of interfaces.								*/
	if ((i < inet_rte_num_interfaces_get (iprmd_ptr)) &&
		(i >= 0))
		{
		FRET (iprmd_ptr->interface_table.intf_info_ptr_array[i]);
		}
	else
		{
		/* The interface table index is invalid. Generate a	*/
		/* recoverable error.								*/
		char	msg_str[128];
		sprintf (msg_str, "(%d) is invalid. The interface table size is %d.", i, inet_rte_num_interfaces_get (iprmd_ptr));
		op_sim_error (OPC_SIM_ERROR_RECOVER, "In function inet_rte_intf_tbl_access, the specified index", msg_str);
		}

	/* Dummy return call just to avoid compilation warnings*/
	FRET (OPC_NIL);
	}

/* ---- the reference's, verbatim: ip/ip_rte_support.ex.c:3946-4010 ---------------------------- */
int			
ip_rte_phys_intf_index_from_link_id_obtain_core (IpT_Rte_Module_Data * iprmd_ptr, Objid link_objid,
	Boolean group_intf_check, int* member_intf_index_ptr)
	{
	int						i, num_interfaces;
	IpT_Interface_Info*		intf_info_ptr;
	int						member_intf_index, num_member_intfs;
	IpT_Group_Intf_Info*	group_info_ptr;
	IpT_Member_Intf_Info*	member_intf_ptr;

	/** This function returns the index in teh interface table	**/
	/** of the physical interface that is connected to the		**/
	/** specified link.											**/
	
	FIN (ip_rte_phys_intf_index_from_link_id_obtain_core (iprmd_ptr, link_objid));

	num_interfaces = inet_rte_num_interfaces_get (iprmd_ptr);
	
	for (i = 0; i < num_interfaces; i++)
		{
		intf_info_ptr = inet_rte_intf_tbl_access (iprmd_ptr, i);

		/* Check whether this interface is connected to the link*/
		if (ip_rte_intf_conn_link_objid_get (intf_info_ptr) == link_objid)
			{
			/* We have found the correct interface				*/
			FRET (i);
			}

		/* Check if we need to handle group interfaces.			*/
		if ((group_intf_check) && (ip_rte_intf_is_group (intf_info_ptr)))
			{
			/* Get a handle to the group information structure	*/
			group_info_ptr = intf_info_ptr->phys_intf_info_ptr->group_info_ptr;

			/* Get the number of member interfaces.				*/
			num_member_intfs = group_info_ptr->num_members;

			/* Go through the member interfaces of this group	*/
			/* and check if the link is connected to one of them*/
			for (member_intf_index = 0; member_intf_index < num_member_intfs; member_intf_index++)
				{
				/* Get a handle to the ith member.				*/
				member_intf_ptr = &(group_info_ptr->member_intf_array[member_intf_index]);

				/* Check if the link is connected to this		*/
				/* member interface.							*/
				if (link_objid == member_intf_ptr->connected_link_objid)
					{
					/* Fill in the member interface.			*/
					*member_intf_index_ptr = member_intf_index;

					/* Return the index of the interface group	*/
					FRET (i);
					}
				}
			}

		/* Skip subinterfaces									*/
		i += ip_rte_num_subinterfaces_get (intf_info_ptr);
		}

	/* We did not find a matching interface. return undef		*/
	FRET (IPC_INTF_INDEX_INVALID);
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

/* ---- ours: inet_rte_is_local_intf_name ---------------------------------------------------------
 * The reference defines it in ip/ip_rte_support.ex.c (:8639-8703), unported. Its one caller here
 * is dhcp_get_ipv6_table_index_from_name (ref/src/dhcp_pk_support.ex.c:446), which only the two
 * DHCPv6 children call, and dhcp_mgr's spawn of either is itself refused by name
 * (src/opnet_c_shim.cpp, op_pro_create). A second line of the same refusal, so that the archive
 * links whole and no lookup answers as if an interface had been found. */
Boolean
inet_rte_is_local_intf_name (char* intf_name, IpT_Rte_Module_Data* iprmd_ptr, int* intf_index_ptr,
	IpT_Interface_Info** intf_info_pptr, InetT_Addr_Family addr_family)
	{
	(void) intf_name;
	(void) iprmd_ptr;
	(void) intf_index_ptr;
	(void) intf_info_pptr;
	(void) addr_family;
	netlab_refport_unimplemented ("inet_rte_is_local_intf_name (the reference's IPv6 interface lookup, for DHCPv6)");
	return OPC_FALSE;
	}

/* ---- ours: ip_qos_tos_value_to_tos_name_convert ------------------------------------------------
 * The reference defines it in ip/ip_qos_support.ex.c (:2017-2056), unported with the rest of the
 * IP QoS package. Its one caller here is server_mgr_print_advanced_server_configuration
 * (ref/src/server_mgr.pr.c:693), which runs only in the Detailed Server mode and only with the
 * `job_mgr` trace on, for a remote storage partition; and the Detailed Server's children are
 * refused by name in the same invocation. Refused, so that nothing prints a name we did not read. */
char*
ip_qos_tos_value_to_tos_name_convert (OmsT_Qm_Tos tos_value)
	{
	(void) tos_value;
	netlab_refport_unimplemented ("ip_qos_tos_value_to_tos_name_convert (the reference's IP QoS package)");
	return OPC_NIL;
	}
