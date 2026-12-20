/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/ip_te_support.h (1587 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/****************************************/
/* 	     Copyright (c) 1987-2008    	*/
/*		by OPNET Technologies, Inc.		*/
/*		(A Delaware Corporation)		*/
/*	7255 Woodmont Av., Suite 250  		*/
/*     Bethesda, MD 20814, U.S.A.       */
/*			All Rights Reserved.		*/
/****************************************/

#ifndef _IP_TE_SUPPORT_H_INCL_
#define _IP_TE_SUPPORT_H_INCL_

#include "cspf_defs.h"

#if defined (__cplusplus)
extern "C" {
#endif

#define IPTEC_INTRPT_CODE_SIG_CHANGE	31

typedef struct
	{
	void*		state_info_ptr;
	Prohandle	registered_pro_handle;
	double		sig_change_factor;
	double		last_adv_value;	
	} IpT_Te_Notif_Info;

Compcode
ip_te_significant_change_notify_register (IpT_Interface_Info* ip_intf_ptr, 		
										 Prohandle calling_process_handle,
										 void*	state_info_ptr,
										 double	significant_change_factor);

Compcode
ip_te_resource_reserve (IpT_Rte_Module_Data* ipmd_data_ptr, int iface_index, 
					CspfT_Resource_Type resource_type, double resource_value);
Compcode
ip_te_resource_free (IpT_Rte_Module_Data* ipmd_data_ptr, int iface_index, 
					CspfT_Resource_Type resource_type, double resource_value);

Compcode
ip_te_significant_change_notify_deregister (IpT_Interface_Info* ip_intf_ptr, Prohandle calling_process_handle);

Compcode
ip_te_significant_change_notify_list_find (IpT_Interface_Info* ip_intf_ptr, Prohandle calling_process_handle);

double
ip_te_rsvp_max_reservable_bw_get (char *bw_str, double link_bw, double* bw_percent);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif /* for _IP_TE_SUPPORT_H_INCL_ */
