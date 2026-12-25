/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/oms_tps_ia_support.h (1068 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of servers/server_mgr.pr.c.
 */
/* oms_tps_ia_support.h							*/
/*	functions that support TPS - Inter-arrival	*/
/*  distribution string						 	*/

/***************************************/
/*       Copyright (c) 1987-2008       */
/*     by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)      */
/*    7255 Woodmont Av., Suite 250     */
/*     Bethesda, MD 20814, U.S.A.       */
/*         All Rights Reserved.        */
/***************************************/

#ifndef _OMS_TPS_IA_SUPPORT_H_
#define _OMS_TPS_IA_SUPPORT_H_

#if defined (__cplusplus)
extern "C" {
#endif

#ifndef OMSC_EXPORT
#define OMSC_EXPORT
#endif

/* Function that converts the TPS string of the form	*/
/*  <dist> (<arg0> [, <arg1>]) TPS (<arg0>)				*/
/* to a string format expected by OMS dist package		*/
/*  <dist> (<arg0> [, <arg1>])							*/
/* The caller has the responsibility of freeing the		*/
/* memory allocated for the return string.				*/

OMSC_EXPORT char *
oms_tps_ia_oms_dist_str_get (const char * tps_dist_str);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif
