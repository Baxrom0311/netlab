/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5,
 * C:\Program Files\OPNET\14.5.A\sys\include\p_export.h on the reference VM, via the local copy at
 * ~/opnet_std/kernel_include/p_export.h (550 bytes). Not our work. Used under the permission
 * recorded in sim/CONTRACT.md. The only change is this header.
 *
 * The kernel's SIM_EXPORT marker, used by ovis_transmission_anim.h's declarations; DLLIMPORT
 * is empty here (include/opnet.h).
 */
/* Export handling for KPs and related routines */

/****************************************/
/*  	  Copyright (c) 1986-2007		*/
/*      by OPNET Technologies, Inc.     */
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250       */
/*     Bethesda, MD 20814, U.S.A.       */
/*          All Rights Reserved.        */
/****************************************/

#ifndef HDR_P_EXPORT_H
#define HDR_P_EXPORT_H

#if defined (OPD_SIM_INTERNAL)
#  define SIM_EXPORT	DLLEXPORT
#else
#  define SIM_EXPORT	DLLIMPORT
#endif

#endif
