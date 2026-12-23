/* ref_host_shim.c -- the two procedures the host models' files reach in the reference's IP
 * support library, which this product does not carry: each aborts in its own name.
 *
 * PROVENANCE: ours. The signatures come from ref/include/ip_rte_support.h:992 and
 * ref/include/ip_qos_support.h:479, the reference's own headers, included here rather than
 * restated; no reference code is in this file.
 *
 * ref/src/dhcp_pk_support.ex.c and ref/src/server_mgr.pr.c are compiled in for dhcp_mgr and
 * server_mgr (src/refport_host_models.cpp). Each names one procedure of ip/ip_rte_support.ex.c or
 * ip/ip_qos_support.ex.c, and those two files are the IP support layer itself: their link closure
 * is the 27 files and the seven Oma_Ot_* names sim/docs/node-models.md section 2a measured for
 * igrp, which land together or not at all. Neither call is reachable in a run this product can
 * make, and the bodies exist only because netlab_refport_whole_archive_link requires every object
 * of the library to resolve:
 *
 *   inet_rte_is_local_intf_name -- called from dhcp_pk_support.ex.c's interface-table builders,
 *     whose only callers are dhcp_client and dhcp_server; dhcp_mgr creates one of them only when
 *     its `Status` says so, and neither is in this product's registry, so op_pro_create reports
 *     "unknown process model" first (sim/modules/process/src/module.cpp, create_process).
 *   ip_qos_tos_value_to_tos_name_convert -- called at ref/src/server_mgr.pr.c:693 (689 in the
 *     reference's numbering), inside server_mgr_print_advanced_server_configuration, which runs
 *     only in the `Detailed` compatibility mode with the `job_mgr` trace on. That mode creates
 *     server_dispatch, server_cpu and server_disk, none of which is in the registry.
 *
 * When ip_rte_support.ex.c and ip_qos_support.ex.c are ported, these two go, as the nine
 * stand-ins of src/ref_ip_support.cpp node-models.md names do.
 */

#include "opnet.h"
/* The reference headers these two include declare procedures as `foo ()` -- 43 declarations in
 * 16 headers under Clang 21, gna_support.h and oms_ot_support.h with 7 each, then mpls_support.h,
 * ip_dgram_sup.h and oms_basetraf_ext.h -- valid C89 that Clang's -Wpedantic reports as
 * -Wstrict-prototypes. They are the reference's text and are
 * not rewritten here, so the warning is off for the two includes alone, as include/opnet.h does for
 * its one site; this file's own code below keeps the full bar. GCC 15 does not imply the warning. */
#if defined(__clang__)
#  pragma clang diagnostic push
#  pragma clang diagnostic ignored "-Wstrict-prototypes"
#endif
#include "ip_rte_support.h"
#include "ip_qos_support.h"
#if defined(__clang__)
#  pragma clang diagnostic pop
#endif

/* Defined once, in src/opnet_c_shim.cpp, over netlab::refport::unimplemented. */
extern void netlab_refport_unimplemented (const char* name);

Boolean
inet_rte_is_local_intf_name (char* intf_name, IpT_Rte_Module_Data* intf_lptr, int* intf_index_ptr,
	IpT_Interface_Info **intf_info_pptr, InetT_Addr_Family addr_family)
	{
	(void) intf_name; (void) intf_lptr; (void) intf_index_ptr; (void) intf_info_pptr; (void) addr_family;
	netlab_refport_unimplemented ("inet_rte_is_local_intf_name -- ip/ip_rte_support.ex.c is the IP support "
		"layer, not carried (src/ref_host_shim.c)");
	return OPC_FALSE;
	}

char *
ip_qos_tos_value_to_tos_name_convert (OmsT_Qm_Tos tos_value)
	{
	(void) tos_value;
	netlab_refport_unimplemented ("ip_qos_tos_value_to_tos_name_convert -- ip/ip_qos_support.ex.c is the IP "
		"support layer, not carried (src/ref_host_shim.c)");
	return (char *) 0;
	}
