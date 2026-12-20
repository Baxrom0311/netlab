/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/mpls_igp_interface_defs.h (1043 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_encap_v4.pr.c.
 */
/* mpls_igp_interface_defs.h */

/****************************************/
/*      Copyright (c) 1987-2008       */
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

#ifndef _MPLS_IGP_INTERFACE_H_INCLUDED_
#define _MPLS_IGP_INTERFACE_H_INCLUDED_
EXTERN_C_BEGIN

#include <opnet.h>

/** Type definitions */
typedef void (*MplsT_Support_IGP_Callback_Proc) (void*);

void
mpls_lsp_status_change_inform_proc_register (void* iprmd_ptr, 
	MplsT_Support_IGP_Callback_Proc	inform_igp_proc);

Compcode
mpls_lsp_details_get (void* iprmd_ptr, IpT_Address src_node_address,
	IpT_Address *dest_addr_ptr, char** lsp_name_pstr, 
	int *lsp_metric_p, int *lsp_metric_type_p, int *next_lsp_index_p);

Compcode
mpls_lsp_exists (void* iprmd_ptr);

Boolean
mpls_path_list_for_lsps_exists (void);

EXTERN_C_END
#endif /*_MPLS_IGP_INTERFACE_H_INCLUDED_ */
