/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5,
 * C:\Program Files\OPNET\14.5.A\sys\include\m3_language.h on the reference VM, via the local copy at
 * ~/opnet_std/kernel_include/m3_language.h (912 bytes). Not our work. Used under the permission recorded
 * in sim/CONTRACT.md. The only change is this header.
 *
 * The m3 macro layer oma_ot.h is written against.
 */
/* m3_language.h */

/****************************************/
/*  	  Copyright (c) 1986-2007		*/
/*    by OPNET Technologies, Inc.       */
/*		(A Delaware Corporation)		*/
/*	7255 Woodmont Av., Suite 250  		*/
/*     Bethesda, MD 20814, U.S.A.       */
/*			All Rights Reserved.		*/
/****************************************/
 
#ifndef HDR_M3_LANGUAGE_H
#define HDR_M3_LANGUAGE_H

/* Don't just use HOST_PC_INTEL_WIN32 in case one uses other compilers */
#if defined (_MSC_EXTENSIONS)
/* disabling certain warnings for Visual C++	*/
#  pragma warning( disable : 4244)
#  pragma warning( disable : 4018)
#endif

/* Convenient macros to avoid multi-lines wrappers */
#if defined (__cplusplus)
#  define EXTERN_C_FUNC		extern "C"
#  define EXTERN_C_BEGIN	extern "C" {
#  define EXTERN_C_END		}
#else
#  define EXTERN_C_FUNC
#  define EXTERN_C_BEGIN
#  define EXTERN_C_END
#endif

#endif /* HDR_M3_LANGUAGE_H */

