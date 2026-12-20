/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5,
 * C:\Program Files\OPNET\14.5.A\sys\include\m3_export.h on the reference VM, via the local copy at
 * ~/opnet_std/kernel_include/m3_export.h (903 bytes). Not our work. Used under the permission recorded
 * in sim/CONTRACT.md. The only change is this header.
 *
 * Part of the m3 macro layer reached from m3_language.h.
 */
/* m3_export.h */

/****************************************/
/*  	  Copyright (c) 1986-2007		*/
/*    by OPNET Technologies, Inc.       */
/*      (A Delaware Corporation)        */
/*  7255 Woodmont Av., Suite 250       */
/*     Bethesda, MD 20814, U.S.A.       */
/*          All Rights Reserved.        */
/****************************************/

/* This file is meant to be included by various headers files 	*/
/* This should be paired with a #include "m3_undef.h" to 		*/
/* clear out the definitions for the next include				*/

/* Read 'GUIDELINES' for explanation and examples */

/* This are empty.  The actual definitions will appear in the file	*/
/* that includes m3_export.h										*/
#if defined (HOST_PC_INTEL_WIN32)
#define M3_GLOBAL_VAR(type_and_name)
#else
#define M3_GLOBAL_VAR(type_and_name)	extern type_and_name;	
#endif

#define M3_FUNC(returntype)				DLLEXPORT returntype

