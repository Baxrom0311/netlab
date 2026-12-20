/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5,
 * C:\Program Files\OPNET\14.5.A\sys\include\osys_random.h on the reference VM, via the local copy at
 * ~/opnet_std/kernel_include/osys_random.h (2927 bytes). Not our work. Used under the permission recorded
 * in sim/CONTRACT.md. The only change is this header.
 *
 * Random-stream handles. atc.h includes it; it also typedefs PrgT_Random_Gen.
 */
/* osys_random.h */
/* definitions supporting the random package */

/****************************************/
/*  	  Copyright (c) 1986-2007		*/
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*         All Rights Reserved.         */
/****************************************/

/* C-preprocessor commands to prevent multiple includes */
/* of the same header file.								*/
#ifndef HDR_OSYS_RANDOM_H
#define HDR_OSYS_RANDOM_H

#ifndef HDR_PRG_H
#include "prg.h"
#endif

#include "m3_language.h"
#include "vos.h"

/* #if defined (OSYS_LIB_INTERNAL) */
#if defined (PRG_LIB_INTERNAL) || defined (OPD_SIM_INTERNAL)
#  define OSYS_RANDOM_EXPORT	DLLEXPORT
#else
#  define OSYS_RANDOM_EXPORT	DLLIMPORT
#endif

EXTERN_C_BEGIN

/* Opaque random generator data type */
typedef struct OsysT_Random_Stream_Handle	OsysT_Random_Stream_Handle;

/* Opaque random distribution data type */
typedef struct OsysT_Random_Distribution_Handle OsysT_Random_Distribution_Handle;

/* Public APIs */

/* Create / destroy random numbers generator */
OSYS_RANDOM_EXPORT OsysT_Random_Stream_Handle *
Osys_Random_Stream_Handle_Create (int seed, int options);

OSYS_RANDOM_EXPORT void
Osys_Random_Stream_Handle_Destroy (OsysT_Random_Stream_Handle * gen_ptr);

/* Generate random floating point number in [0, 1.0[ interval */
OSYS_RANDOM_EXPORT double
Osys_Random_Stream_Double_Generate (OsysT_Random_Stream_Handle * gen_ptr);

/* Generate random integer number in [0, 0x7FFFFFFF] interval */
OSYS_RANDOM_EXPORT int
Osys_Random_Stream_Integer_Generate (OsysT_Random_Stream_Handle * gen_ptr);

OSYS_RANDOM_EXPORT OsysT_Random_Distribution_Handle *
Osys_Random_Distribution_Handle_Create (
	const char * dist_name, double dist_arg0, double dist_arg1, int options);

OSYS_RANDOM_EXPORT void
Osys_Random_Distribution_Handle_Destroy (
	OsysT_Random_Distribution_Handle * distptr);

OSYS_RANDOM_EXPORT double
Osys_Random_Distribution_Value_Generate (OsysT_Random_Distribution_Handle * dist_ptr, OsysT_Random_Stream_Handle * gen_ptr);

OSYS_RANDOM_EXPORT VosT_Boolean
Osys_Random_Distribution_Name_Exists (const char * dist_name);

/* OLD API for compatibility */

typedef OsysT_Random_Stream_Handle			PrgT_Random_Gen;
typedef OsysT_Random_Distribution_Handle	PrgT_Distrib;

#define prg_random_gen_create(seed)	Osys_Random_Stream_Handle_Create ((seed), 0)
#define prg_random_gen_destroy Osys_Random_Stream_Handle_Destroy
#define prg_random_double_gen Osys_Random_Stream_Double_Generate
#define prg_random_integer_gen Osys_Random_Stream_Integer_Generate

#define prg_dist_load(d,a0,d1) 	Osys_Random_Distribution_Handle_Create ((d),(a0), (a1), 0)
#define prg_dist_unload			Osys_Random_Distribution_Handle_Destroy
#define prg_dist_outcome_gen	Osys_Random_Distribution_Value_Generate

EXTERN_C_END

#endif  /* #ifndef HDR_OSYS_RANDOM_H */

