/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/oms_data_def.h (1111 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_encap_v4.pr.c.
 */
/* oms_data_def.h               */
/* Definitions file for         */
/* Opnet Model Support package  */
/* Data Def sub-package         */

/****************************************/
/* 	     Copyright (c) 1987-2008      	*/
/*		by OPNET Technologies, Inc.		*/
/*	   (A Delaware Corporation)     	*/
/*	7255 Woodmont Av., Suite 250   	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*	     All Rights Reserved.       	*/
/****************************************/

/* Symbolic constant for export */
#ifndef OMSC_EXPORT
#define OMSC_EXPORT
#endif
 
#ifndef _OMS_DATA_DEF_H_INCL_
#define _OMS_DATA_DEF_H_INCL_

/* Include the database data structures. */
#include "oms_data_def_ds_defs.h"

#if defined (__cplusplus)
extern "C" {
#endif

/** -------- Data Structures --------- **/

/** ------ External Functions --------- **/

OMSC_EXPORT void
oms_data_def_entry_insert (const char* category_name, const char* entry_name, void* entry_ds_ptr);

OMSC_EXPORT void*
oms_data_def_entry_access (const char* category_name, const char* entry_name);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif
