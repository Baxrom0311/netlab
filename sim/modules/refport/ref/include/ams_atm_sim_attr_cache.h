/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/ams_atm_sim_attr_cache.h (1753 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of the ATM family's support tier (sim/tools/opnet/census/atm_closure.py).
 */
/* ams_atm_sim_attr_cache.h */
/* This file defines the functions that must be used for   */
/* reading in simulation attributes for ATM.               */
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
#ifndef	_AMS_ATM_SIM_ATTR_CACHE_H_INCLUDED_
#define _AMS_ATM_SIM_ATTR_CACHE_H_INCLUDED_

#if defined (__cplusplus)
extern "C" {
#endif


/* Function Declarations */

AmsT_Rte_Protocol    ams_atm_DRP_sim_attr_get (Boolean trace_active);
const char*	         ams_atm_net_name_sim_attr_get (Boolean trace_active); /* caller responsible for freeing memory */
const char*	         ams_atm_run_name_sim_attr_get (Boolean trace_active); 
Boolean              ams_atm_sim_eff_sim_attr_get (Boolean trace_active);
Boolean              ams_atm_compound_cell_sim_attr_get (Boolean trace_active);
Boolean              ams_atm_sscop_sim_eff_sim_attr_get (Boolean trace_active);
Boolean              ams_atm_vc_rte_sim_attr_get (Boolean trace_active);
Boolean              ams_atm_addr_info_sim_attr_get (Boolean trace_active);
double               ams_atm_sim_duration_sim_attr_get (Boolean trace_active);
double               ams_atm_rte_stop_time_sim_attr_get (Boolean trace_active);


#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes.	 */
#endif 	/*_AMS_ATM_SIM_ATTR_CACHE_H_INCLUDED_		 */
