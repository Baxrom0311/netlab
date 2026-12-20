/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/oms_dist_support.h (3320 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_encap_v4.pr.c.
 */
/* oms_dist_support.h					*/
/* OPNET Model Support package			*/
/* Distribution Modeling sub-package	*/

/****************************************/
/*  	Copyright (c) 1987-2008       */
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

#ifndef _oms_dist_support_h_
#define _oms_dist_support_h_

/***** Includes *****/
#include <opnet.h>
#include <math.h>

#if defined (__cplusplus)
extern "C" {
#endif

#ifndef OMSC_EXPORT
#define OMSC_EXPORT
#endif

/***** Data Structures	*****/

/* Opaque Distribution Handle used by calling functions to load	*/
/* and generate from loaded distributions.					*/
typedef struct OmsT_Distribution OmsT_Distribution;
typedef OmsT_Distribution *OmsT_Dist_Handle;

/***** Function Prototypes *****/

OMSC_EXPORT OmsT_Dist_Handle	oms_dist_load_from_string (const char* dist_string);
OMSC_EXPORT OmsT_Dist_Handle    oms_dist_scaled_load_from_string (const char* dist_string, double scaling_factor);
OMSC_EXPORT void				oms_dist_parameters_get (char* dist_arg_string, double* first_argument_ptr, double* second_argument_ptr);
OMSC_EXPORT OmsT_Dist_Handle	oms_dist_load (const char* dist_name, double dist_arg0, double dist_arg1);
OMSC_EXPORT OmsT_Dist_Handle 	oms_dist_load_from_file (const char* dist_name, const char *file_name);
OMSC_EXPORT double				oms_dist_outcome (OmsT_Distribution* dist_ptr);
OMSC_EXPORT double 				oms_dist_scripted_file_outcome (OmsT_Dist_Handle dist_handle, int* current_index);
OMSC_EXPORT void				oms_dist_destroy (OmsT_Distribution* dist_ptr);

OMSC_EXPORT double				oms_dist_mean_compute (OmsT_Dist_Handle dist_handle);
OMSC_EXPORT double				oms_dist_variance_compute (OmsT_Dist_Handle dist_handle);
OMSC_EXPORT double				oms_dist_max_value_compute (OmsT_Dist_Handle dist_handle);
OMSC_EXPORT void				oms_dist_lognormal_parameters_get (double mean, double variance, 
						double* normal_mean_ptr, double* normal_sdev_ptr);
OMSC_EXPORT double				oms_dist_normal_box_mueller_outcome (double mean, double stdev);
OMSC_EXPORT double				oms_dist_lognormal_from_normal_outcome (double normal_outcome);
OMSC_EXPORT double				oms_dist_exponential_outcome (double expon_mean);

OMSC_EXPORT double				oms_dist_pareto_outcome (double location_parameter, double shape_parameter);
OMSC_EXPORT double				oms_dist_smoothed_pareto_outcome (double location_parameter, double shape_parameter);
OMSC_EXPORT double				oms_dist_smoothed_pareto_first_outcome (double location_parameter, double shape_parameter);

/* Get info from dist handle */
OMSC_EXPORT const char *		oms_dist_name_get (OmsT_Dist_Handle dist_handle);

/* Distribution clipping functions */
OMSC_EXPORT double				oms_dist_positive_outcome (OmsT_Dist_Handle dist_handle);
OMSC_EXPORT double				oms_dist_nonnegative_outcome (OmsT_Dist_Handle dist_handle);
OMSC_EXPORT double				oms_dist_positive_outcome_with_error_msg (OmsT_Dist_Handle dist_handle, 
										char *error_msg);
OMSC_EXPORT double				oms_dist_nonnegative_outcome_with_error_msg (OmsT_Dist_Handle dist_handle, 
										char *error_msg);


#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif /* for _oms_dist_support_h_ */
