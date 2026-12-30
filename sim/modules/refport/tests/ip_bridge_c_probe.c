/* See ip_bridge_c_probe.h for why this is C. PROVENANCE: ours. */
#include <opnet.h>
#include <string.h>
#include <ip_addr_v4.h>
#include <nato.h>
#include <ip_rte_v4.h>
#include <ip_support.h>
#include <ip_cmn_rte_table.h>
#include <ip_rte_support.h>

#include "ip_bridge_c_probe.h"

/* ip_rtab_sup_v4.ex.c:31 */
extern NatoT_Table_Handle ip_table_handle;

static InetT_Address
ipb_v4 (unsigned int v4)
	{
	InetT_Address a;
	memset (&a, 0, sizeof (a));
	a.addr_family = InetC_Addr_Family_v4;
	a.address.ipv4_addr = v4;
	return a;
	}

void
ipb_probe_lookup (unsigned int v4, int want_name, long long* objid_out, char* name_out)
	{
	*objid_out = (long long) inet_support_node_id_from_ip_address_get (ipb_v4 (v4));
	if (want_name)
		inet_address_to_nodename (ipb_v4 (v4), name_out);
	}

void
ipb_probe_table_install (unsigned int v4, long long node_objid)
	{
	InetT_Address a = ipb_v4 (v4);
	ip_table_handle = nato_table_build_start ("ipb_probe_table", NATOC_ONE_COMPONENT_ADDR);
	nato_table_inet_address_register (ip_table_handle, &a, 0, (Objid) node_objid, (Objid) node_objid);
	}

void
ipb_probe_table_remove (void)
	{
	ip_table_handle = OPC_NIL;
	}

static IpT_Cmn_Rte_Table*
ipb_table_of (long long node_objid)
	{
	IpT_Rte_Module_Data* iprmd = ip_support_module_data_get ((Objid) node_objid);
	return (iprmd == OPC_NIL) ? OPC_NIL : iprmd->ip_route_table;
	}

static IpT_Address
ipb_mask (int len)
	{
	return (len <= 0) ? 0u : (len >= 32 ? 0xFFFFFFFFu : (0xFFFFFFFFu << (32 - len)));
	}

static IpT_Port_Info
ipb_port (long long node_objid, int iface)
	{
	IpT_Port_Info			port;
	IpT_Rte_Module_Data*	iprmd = ip_support_module_data_get ((Objid) node_objid);
	memset (&port, 0, sizeof (port));
	port.intf_tbl_index = (short) iface;
	port.minor_port = IPC_SUBINTF_PHYS_INTF;
	port.output_info.intf_name = iprmd->interface_table.intf_info_ptr_array[iface]->full_name;
	return port;
	}

int
ipb_probe_ref_add (long long node_objid, unsigned int dest, int len, unsigned int next_hop, int iface,
	int metric, int proto, int as_number, int admin_distance)
	{
	IpT_Cmn_Rte_Table* table = ipb_table_of (node_objid);
	if (table == OPC_NIL)
		return -2;
	return (int) Ip_Cmn_Rte_Table_Entry_Add (table, OPC_NIL, (IpT_Address) dest, ipb_mask (len), (IpT_Address) next_hop,
		ipb_port (node_objid, iface), metric, IP_CMN_RTE_TABLE_UNIQUE_ROUTE_PROTO_ID (proto, as_number), admin_distance);
	}

int
ipb_probe_ref_route_delete (long long node_objid, unsigned int dest, int len, int proto, int as_number)
	{
	IpT_Cmn_Rte_Table* table = ipb_table_of (node_objid);
	if (table == OPC_NIL)
		return -2;
	return (int) Ip_Cmn_Rte_Table_Route_Delete (table, (IpT_Address) dest, ipb_mask (len),
		IP_CMN_RTE_TABLE_UNIQUE_ROUTE_PROTO_ID (proto, as_number));
	}

int
ipb_probe_ref_entry_delete (long long node_objid, unsigned int dest, int len, unsigned int next_hop, int proto,
	int as_number)
	{
	IpT_Cmn_Rte_Table* table = ipb_table_of (node_objid);
	if (table == OPC_NIL)
		return -2;
	return (int) Ip_Cmn_Rte_Table_Entry_Delete (table, (IpT_Address) dest, ipb_mask (len), (IpT_Address) next_hop,
		IP_CMN_RTE_TABLE_UNIQUE_ROUTE_PROTO_ID (proto, as_number));
	}

int
ipb_probe_ref_update (long long node_objid, unsigned int dest, int len, unsigned int next_hop, int proto,
	int as_number, unsigned int new_next_hop, int new_iface, int new_metric)
	{
	IpT_Cmn_Rte_Table* table = ipb_table_of (node_objid);
	if (table == OPC_NIL)
		return -2;
	return (int) Ip_Cmn_Rte_Table_Entry_Update (table, (IpT_Address) dest, ipb_mask (len), (IpT_Address) next_hop,
		IP_CMN_RTE_TABLE_UNIQUE_ROUTE_PROTO_ID (proto, as_number), (IpT_Address) new_next_hop,
		ipb_port (node_objid, new_iface), new_metric, OPC_NIL);
	}

int
ipb_probe_network_convert (unsigned int v4)
	{
	return ip_rtab_network_convert ((IpT_Address) v4);
	}

int
ipb_probe_num_interfaces (void* iprmd)
	{
	return (int) ((IpT_Rte_Module_Data*) iprmd)->interface_table.num_ipv4_interfaces;
	}

int
ipb_probe_mirror_iface (void* iprmd_v, unsigned int dest, int len)
	{
	IpT_Rte_Module_Data*		iprmd = (IpT_Rte_Module_Data*) iprmd_v;
	IpT_Cmn_Rte_Table_Entry*	entry = OPC_NIL;
	IpT_Next_Hop_Entry*			hop;
	unsigned int				mask = (len <= 0) ? 0u : (len >= 32 ? 0xFFFFFFFFu : (0xFFFFFFFFu << (32 - len)));
	IpT_Dest_Prefix				prefix = ip_cmn_rte_table_v4_dest_prefix_create ((IpT_Address) dest, (IpT_Address) mask);

	if (inet_cmn_rte_table_entry_exists (iprmd->ip_route_table, prefix, &entry) != OPC_COMPCODE_SUCCESS ||
		entry == OPC_NIL || entry->next_hop_list == OPC_NIL || op_prg_list_size (entry->next_hop_list) == 0)
		return -100;
	hop = (IpT_Next_Hop_Entry*) op_prg_list_access (entry->next_hop_list, OPC_LISTPOS_HEAD);
	return hop->port_info.intf_tbl_index;
	}

int
ipb_probe_first_loopback (void* iprmd)
	{
	return (int) ((IpT_Rte_Module_Data*) iprmd)->first_loopback_intf_index;
	}

unsigned int
ipb_probe_iface_mask (void* iprmd, int index)
	{
	return (unsigned int) ip_rte_intf_tbl_access ((IpT_Rte_Module_Data*) iprmd, index)->addr_range_ptr->subnet_mask;
	}

int netlab_hsrp_nato_table_inet_address_register (NatoT_Table_Handle table_handle, InetT_Address* addr_major_ptr,
	int addr_minor, Objid node_objid, Objid module_objid);
int netlab_hsrp_nato_table_lower_layer_address_register (NatoT_Table_Handle table_handle, int index,
	OpT_Int64 lower_layer_address, int lower_layer_addr_type);

int
ipb_probe_hsrp_vip_register (unsigned int v4, long long node_objid)
	{
	InetT_Address a = ipb_v4 (v4);
	return netlab_hsrp_nato_table_inet_address_register (nato_table_handle_get ("ip_table"), &a, 0,
		(Objid) node_objid, (Objid) node_objid);
	}

int
ipb_probe_hsrp_vmac_write (unsigned int v4, long long vmac)
	{
	int fast_addr = inet_rtab_addr_convert (ipb_v4 (v4));
	return netlab_hsrp_nato_table_lower_layer_address_register (nato_table_handle_get ("ip_table"), fast_addr,
		(OpT_Int64) vmac, NATOC_LOWER_LAYER_ADDR_TYPE_0);
	}
