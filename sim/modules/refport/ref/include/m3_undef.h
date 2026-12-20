/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5,
 * C:\Program Files\OPNET\14.5.A\sys\include\m3_undef.h on the reference VM, via the local copy at
 * ~/opnet_std/kernel_include/m3_undef.h (640 bytes). Not our work. Used under the permission recorded
 * in sim/CONTRACT.md. The only change is this header.
 *
 * Part of the m3 macro layer reached from m3_language.h.
 */
/* m3_undef.h */

/****************************************/
/*  	  Copyright (c) 1986-2007		*/
/*    by OPNET Technologies, Inc.       */
/*      (A Delaware Corporation)        */
/*  7255 Woodmont Av., Suite 250       */
/*     Bethesda, MD 20814, U.S.A.       */
/*          All Rights Reserved.        */
/****************************************/

/* This file is meant to be included by various headers files 	*/
/* This should end a header that include m3_export.h or 		*/
/* m3_import.h to clear out the definitions for the next include*/

/* Read 'GUIDELINES' for explanation and examples */

#undef M3_GLOBAL_VAR
#undef M3_FUNC

