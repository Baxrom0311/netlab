/* See ip_bridge_c_probe.h for why this is C. PROVENANCE: ours. */
#include <opnet.h>
#include <string.h>
#include <ip_addr_v4.h>
#include <nato.h>
#include <ip_rte_v4.h>
#include <ip_support.h>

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
