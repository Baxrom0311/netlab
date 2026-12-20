/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/ip_sim_attr_cache.h (1361 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/* ip_sim_attr_cache.h */
/* This file defines the functions that must be used for   */
/* reading in simulation attributes for IP.                */
/* These functions provide caching and improve efficiency. */ 


/****************************************/
/*      Copyright (c) 1986-2008         */
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/


/* Protect against multiple includes. 	*/
#ifndef	_IP_SIM_ATTR_CACHE_H_INCLUDED_
#define _IP_SIM_ATTR_CACHE_H_INCLUDED_

#if defined (__cplusplus)
extern "C" {
#endif


/* Function Declarations */

const char*	ip_net_name_sim_attr_get (Boolean trace_active); /* caller responsible for freeing memory */
const char*	ip_run_name_sim_attr_get (Boolean trace_active); 
Boolean	ip_igmp_sim_eff_sim_attr_get (Boolean trace_active); /* caller responsible for freeing memory */
Boolean	ip_arp_sim_eff_sim_attr_get (Boolean trace_active); /* caller responsible for freeing memory */
int     ip_rte_imp_exp_sim_attr_get (Boolean trace_active);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes.	 */
#endif 	/*_IP_SIM_ATTR_CACHE_H_INCLUDED_		 */
