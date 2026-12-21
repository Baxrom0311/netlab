/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/oms_sim_attr_cache.h (1342 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of utilities/oms/oms_sim_attr_cache.ex.c (component 3) and utilities/oms/oms_ot_support.ex.c (component 4).
 */
/* oms_sim_attr_cache.h */
/* This file defines the functions that must be used for   */
/* reading in common simulation attributes.                */
/* These functions provide caching and improve efficiency. */ 


/****************************************/
/*      Copyright (c) 1986-2008         */
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)        */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/


/* Protect against multiple includes. 	*/
#ifndef	_OMS_SIM_ATTR_CACHE_H_INCLUDED_
#define _OMS_SIM_ATTR_CACHE_H_INCLUDED_

#if defined (__cplusplus)
extern "C" {
#endif


/* Function Declarations */

/* Obtain name of network. 				*/
/* caller responsible for freeing memory*/
DLLEXPORT char*		Oms_Sim_Attr_Net_Name_Get (void); 

/* Obtain run-name of a project-scenario */	
DLLEXPORT const char*		Oms_Sim_Attr_Run_Name_Get (void);

/* Obtain simulation duration */
DLLEXPORT double	Oms_Sim_Attr_Duration_Get (void);

/* Obtain traffic scaling factor */
DLLEXPORT double
Oms_Sim_Attr_Traffic_Scaling_Get (void);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes.	 */
#endif 	/*_OMS_SIM_ATTR_CACHE_H_INCLUDED_		 */
