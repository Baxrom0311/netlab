/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/oms_dist_support_base.h (2111 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of utilities/oms/oms_dist_support.ex.c (component 6).
 */
/* oms_dist_support_base.h	  			*/
/* OPNET Model Support package			*/
/* Distribution Modeling sub-package	*/

/****************************************/
/*  	Copyright (c) 2005-2008       */
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

#ifndef _oms_dist_support_base_h_
#define _oms_dist_support_base_h_

/***** Includes *****/

#include "opnet.h"
#include <math.h>

#if defined (__cplusplus)
extern "C" {
#endif

#ifndef OMSC_EXPORT
#define OMSC_EXPORT
#endif

/***** Data Structures	*****/

/* Data structures part of the distribution loading and outcome.	*/

typedef double				(* OmsT_DistOutcome_Proc) (double, double);
typedef double				(* OmsT_FileOutcome_Proc) (void*, int*);

typedef struct
	{
	OmsT_DistOutcome_Proc	dist_outcome_proc;	/* Function to be used to get outcomes.	*/			
	double 					dist_arg0;			/* First argument to the distribution.  */
	double					dist_arg1;			/* Second argument to the distribution. */
	int						num_references;		/* Number of references made to this    */
												/* distribution handle.                 */
	} OmsT_Distribution_Params;

typedef struct
	{
	OmsT_FileOutcome_Proc	file_outcome_proc;	/* Function to be used to get outcomes.	*/			
	double*					file_outcome_ptr;	/* Table to store each outcome.			*/
	int						num_outcomes;		/* Total number of entries in the file.	*/
	int						current_index;		/* Index of the last read value.		*/
	} OmsT_Dist_File_Params;

typedef union
	{
	OmsT_Distribution_Params 	dist_params;	/* Structure holding the distribution	*/
												/* arguments and the number of refs.	*/
												/* of that distribution.				*/
	OmsT_Dist_File_Params		file_params;	/* Structure holding the file list ptr	*/
												/* and the current element index in the	*/
												/* list.								*/
	} OmsT_Dist_Info;


#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif /* for _oms_dist_support_base_h_ */


