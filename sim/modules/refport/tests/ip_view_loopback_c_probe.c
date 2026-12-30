/* See ip_view_loopback_c_probe.h for why this is C. PROVENANCE: ours. */
#include <opnet.h>
#include <ip_addr_v4.h>
#include <ip_rte_v4.h>
#include <ip_rte_support.h>

#include "ip_view_loopback_c_probe.h"

static IpT_Interface_Info*
ipv_row (void* iprmd, int row)
	{
	return ((IpT_Rte_Module_Data*) iprmd)->interface_table.intf_info_ptr_array[row];
	}

void*
ipv_probe_view_create (int num_rows, const NetlabRefIpRteRow* rows)
	{
	ip_address_pkg_init ();
	return netlab_ref_ip_rte_view_create ((Objid) 1, (Objid) 2, num_rows, rows);
	}

void
ipv_probe_view_destroy (void* iprmd)
	{
	netlab_ref_ip_rte_view_destroy ((IpT_Rte_Module_Data*) iprmd);
	}

int
ipv_probe_first_loopback (void* iprmd)
	{
	return ((IpT_Rte_Module_Data*) iprmd)->first_loopback_intf_index;
	}

int
ipv_probe_first_ipv6_loopback (void* iprmd)
	{
	return ((IpT_Rte_Module_Data*) iprmd)->first_ipv6_loopback_intf_index;
	}

int
ipv_probe_first_loopback_row (void* iprmd)
	{
	IpT_Rte_Module_Data*	iprmd_ptr = (IpT_Rte_Module_Data*) iprmd;
	IpT_Interface_Info*		intf_ptr = ip_rte_first_loopback_intf_info_get (iprmd_ptr);
	int						i;

	if (intf_ptr == OPC_NIL)
		return -1;
	for (i = 0; i < iprmd_ptr->interface_table.total_interfaces; i++)
		if (iprmd_ptr->interface_table.intf_info_ptr_array[i] == intf_ptr)
			return i;
	return -2;
	}

int
ipv_probe_addr_range (void* iprmd, int row, unsigned int* addr_out, unsigned int* mask_out)
	{
	IpT_Interface_Info*	intf_ptr = ipv_row (iprmd, row);
	if (intf_ptr->addr_range_ptr == OPC_NIL)
		return 0;
	*addr_out = (unsigned int) intf_ptr->addr_range_ptr->address;
	*mask_out = (unsigned int) intf_ptr->addr_range_ptr->subnet_mask;
	return 1;
	}

int
ipv_probe_ipv4_active (void* iprmd, int row)
	{
	return ip_rte_intf_ipv4_active (ipv_row (iprmd, row)) ? 1 : 0;
	}

int
ipv_probe_no_ip_address (void* iprmd, int row)
	{
	return ip_rte_intf_no_ip_address (ipv_row (iprmd, row)) ? 1 : 0;
	}

unsigned int
ipv_probe_loopback_address (long long node_objid)
	{
	return (unsigned int) ip_loopback_address_from_node_id ((Objid) node_objid);
	}

unsigned int
ipv_probe_addr_invalid (void)
	{
	return (unsigned int) IPC_ADDR_INVALID;
	}

int
ipv_probe_intf_index_invalid (void)
	{
	return IPC_INTF_INDEX_INVALID;
	}
