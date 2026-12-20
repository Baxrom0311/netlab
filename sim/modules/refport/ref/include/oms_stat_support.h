/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/oms_stat_support.h (3 KB, dated 2008-01-21). Not our
 * work. Used under the permission recorded in sim/CONTRACT.md. The only change is this header.
 * It compiles here against sim/modules/refport/include/opnet.h, which is OURS (reconstructed).
 */
/**	oms_stat_support.h					**/
/**	OPNET model support sub-package     **/
/**	for statistics collection.			**/

/****************************************/
/*      Copyright (c) 1987-2008       */
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

#ifndef _OMS_STAT_SUPPORT_H_INCL_
#define _OMS_STAT_SUPPORT_H_INCL_

/****** Include directives ******/
#include <opnet.h>
#include <math.h>

#if defined (__cplusplus)
extern "C" {
#endif

#ifndef OMSC_EXPORT
#define OMSC_EXPORT
#endif

/****** Data Structures ******/
typedef struct
	{
	double		sample_sum;
	double		sample_sq_sum;
	double		sample_count;
	double		total_weight;
	} OmsT_Stat_Data;


/****** Externally Callable Functions ******/
OMSC_EXPORT extern OmsT_Stat_Data* 	oms_stat_info_create (void);
OMSC_EXPORT extern void 			oms_stat_data_init (
	OmsT_Stat_Data* stat_data_ptr);
OMSC_EXPORT extern void 			oms_stat_sample_add (
	OmsT_Stat_Data* stat_data_ptr, double sample_value);

OMSC_EXPORT extern void 			oms_stat_weighted_sample_add (
	OmsT_Stat_Data* stat_data_ptr, double sample_value, double weight);

OMSC_EXPORT extern void 			oms_stat_weighted_sample_delete (
	OmsT_Stat_Data* stat_data_ptr, double sample_value, double weight);

OMSC_EXPORT extern double 			oms_stat_average_obtain (
	OmsT_Stat_Data* stat_data_ptr);

OMSC_EXPORT extern double			oms_stat_variance_obtain (
	OmsT_Stat_Data* stat_data_ptr);

OMSC_EXPORT extern double 			oms_stat_normalized_variance_obtain (
	OmsT_Stat_Data* stat_data_ptr);

OMSC_EXPORT extern double 			oms_stat_weighted_average_obtain (
	OmsT_Stat_Data* stat_data_ptr);

OMSC_EXPORT extern double 			oms_stat_weighted_variance_obtain (
	OmsT_Stat_Data* stat_data_ptr);

OMSC_EXPORT extern double 			oms_stat_point_deviance_obtain (
	OmsT_Stat_Data* stat_data_ptr, double sample_value); 


#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif
