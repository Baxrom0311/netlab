/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5,
 * C:\Program Files\OPNET\14.5.A\sys\include\oma_export.h on the reference VM, via the local copy at
 * ~/opnet_std/kernel_include/oma_export.h (674 bytes). Not our work. Used under the permission recorded
 * in sim/CONTRACT.md. The only change is this header.
 *
 * Linkage decorations for the Oma layer; included by oma_ot.h.
 */
/* oma_export.h */

/****************************************/
/*  	  Copyright (c) 1986-2007		*/
/*      by OPNET Technologies, Inc.     */
/*      (A Delaware Corporation)        */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*          All Rights Reserved.        */
/****************************************/

#ifndef HDR_OMA_EXPORT_H
#define HDR_OMA_EXPORT_H

#ifndef HDR_VOS_H
#  include "vos.h"
#endif

#if !defined (OMA_DLLEXPORT)
#  if defined (OMA_LIB_INTERNAL) || defined (OPD_SIM_INTERNAL)
#    define OMA_DLLEXPORT  DLLEXPORT
#  else
#    define OMA_DLLEXPORT  DLLIMPORT
#  endif
#endif

#endif /* HDR_OMA_EXPORT_H */
