/* ip_rte_bridge.c -- where this product's IP and the reference's IP support layer meet, on the
 * reference's side of the line: everything here has to name a type of ref/include, and those reach
 * vos.h, which no C++ translation unit can include (src/oma_ot_shim.c says why).
 *
 * PROVENANCE: ours. No reference code is in this file; the reference procedures it wraps are
 * compiled under renamed names on their own files alone (refport/CMakeLists.txt) and called here
 * by those names.
 *
 * ---- The address table nobody builds --------------------------------------------------------
 * ip/ip_support.ex.c answers "which node has this address" from the network-wide NATO table
 * `ip_table_handle` (ip_rtab_sup_v4.ex.c:31), through inet_rtab_unique_addr_convert, which hands
 * the handle to nato_table_inet_address_to_index with no check (ip_rtab_sup_v4.ex.c:74), and that
 * dereferences it (nato.ex.c, `table_handle->table_form`). The reference's ip_dispatch builds the
 * table at the start of every run (ip_rte_support.ex.c:10547, from ip_dispatch.pr.c); this
 * product's IP is its own and does not, so in a run here the handle is OPC_NIL.
 *
 * Until 2026-12-23 two stand-ins of ours answered for these names and read the table by name,
 * nato_table_handle_get ("ip_table"), so a table that did not exist answered "absent". The
 * reference's own bodies now run, and with OPC_NIL they would read through a null pointer. The
 * two wrappers below give the absent answer when the table does not exist -- OPC_OBJID_INVALID,
 * and the string "Unknown" that the reference itself writes for an absent address
 * (ip_support.ex.c:95) -- and otherwise call the reference's. inet_address_to_nodename's
 * own call to the lookup is inside ip_support.ex.c and goes to the reference's directly, which is
 * why both are wrapped. */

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
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

/* ip_rtab_sup_v4.ex.c:31; no reference header declares it. */
extern NatoT_Table_Handle ip_table_handle;

/* The reference's, renamed on ip_support.ex.c alone (CMakeLists.txt). */
Objid netlab_ref_inet_support_node_id_from_ip_address_get (InetT_Address node_ip_addr);
char* netlab_ref_inet_address_to_nodename (const InetT_Address ip_address, char* node_name);

DLLEXPORT Objid
inet_support_node_id_from_ip_address_get (InetT_Address node_ip_addr)
	{
	if (ip_table_handle == OPC_NIL)
		return OPC_OBJID_INVALID;
	return netlab_ref_inet_support_node_id_from_ip_address_get (node_ip_addr);
	}

DLLEXPORT char*
inet_address_to_nodename (const InetT_Address ip_address, char* node_name)
	{
	if (ip_table_handle == OPC_NIL)
		{
		strcpy (node_name, "Unknown");
		return node_name;
		}
	return netlab_ref_inet_address_to_nodename (ip_address, node_name);
	}
