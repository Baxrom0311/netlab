/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/utilities/oms/oms_stat_support.ex.c (6894 bytes, dated
 * 2008-01-21). Not our work. Used under the permission recorded in sim/CONTRACT.md. The only
 * change is this header; the C below is byte-for-byte the reference's.
 *
 * It is compiled as C against sim/modules/refport/include/opnet.h and reaches this product's
 * kernel through the extern "C" shim in sim/modules/refport/src/opnet_c_shim.cpp. The only
 * kernel procedure it calls is op_prg_mem_alloc.
 */
/**	oms_stat_support.ex.c				**/
/**	OPNET model support sub-package     **/
/**	for statistics collection.			**/

/****************************************/
/*      Copyright (c) 1987-2008       */
/*     by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

#define OMSC_EXPORT DLLEXPORT

/****** Include directives ******/
#include <opnet.h>
#include <oms_stat_support.h>

/****** Externally Callable Functions ******/

OMSC_EXPORT extern OmsT_Stat_Data*
oms_stat_info_create (void)
	{
	OmsT_Stat_Data*		stat_data_ptr;

	/**	Initializes data structure used to store data	**/
	/**	inferred from input sample values to compute	**/
	/**	average and variance statistics.				**/
	FIN (oms_stat_info_create (void));

	/*	Allocate memory to maintain statistic information.	*/
	stat_data_ptr = (OmsT_Stat_Data *) op_prg_mem_alloc (sizeof (OmsT_Stat_Data));

	/*	Initialize the statistics data structure.	*/
	oms_stat_data_init (stat_data_ptr);

	FRET (stat_data_ptr);
	}

OMSC_EXPORT extern void
oms_stat_data_init (OmsT_Stat_Data* stat_data_ptr)
	{
	/**	This procedure intializes the statistics data		**/
	/**	collection data structure.							**/
	FIN (oms_stat_data_init (stat_data_ptr));

	/*	Initialize the data structure.						*/
	stat_data_ptr->sample_sum    = 0.0;
	stat_data_ptr->sample_sq_sum = 0.0;
	stat_data_ptr->sample_count  = 0.0;
	stat_data_ptr->total_weight  = 0.0;

	FOUT;
	}

OMSC_EXPORT extern void
oms_stat_sample_add (OmsT_Stat_Data* stat_data_ptr, double sample_value)
	{
	/**	This procedure adds a sample to the statistical		**/
	/**	data structure by updaing its content.				**/
	FIN (oms_stat_sample_add (stat_data_ptr, sample_value));

	/*	Add the sample and update contents accordingly.		*/
	stat_data_ptr->sample_sum    += sample_value;
	stat_data_ptr->sample_sq_sum += (sample_value * sample_value);
	stat_data_ptr->sample_count++;

	FOUT;
	}

OMSC_EXPORT extern void
oms_stat_weighted_sample_add (OmsT_Stat_Data* stat_data_ptr, double sample_value,
	double weight)
	{
	/** Add data samples after associating the weights */
	FIN (oms_stat_weighted_sample_add (stat_data_ptr, sample_value, weight));

	stat_data_ptr->sample_sum    += sample_value * weight;
	stat_data_ptr->sample_sq_sum += (sample_value * sample_value) * weight;
	stat_data_ptr->total_weight  += weight;	
	stat_data_ptr->sample_count++;

	FOUT;
	}

OMSC_EXPORT extern void
oms_stat_weighted_sample_delete (OmsT_Stat_Data* stat_data_ptr, double sample_value,
	double weight)
	{
	FIN (oms_stat_weighted_sample_delete (stat_data_ptr, sample_value, weight));

	stat_data_ptr->sample_sum 		-= sample_value * weight;
	stat_data_ptr->sample_sq_sum 	-= (sample_value * sample_value) * weight;
	stat_data_ptr->total_weight 	-= weight;
	stat_data_ptr->sample_count--;

	FOUT;
	}

OMSC_EXPORT extern double
oms_stat_weighted_average_obtain (OmsT_Stat_Data* stat_data_ptr)
	{
	double wt_avg;

	/** Return the weighted average **/
	FIN (oms_stat_weighted_average_obtain (stat_data_ptr));

	if (stat_data_ptr->sample_count == 0.0)
		wt_avg = OPC_DBL_INVALID;
	else
		wt_avg = (stat_data_ptr->sample_sum / stat_data_ptr->total_weight);

	FRET (wt_avg);
	}

OMSC_EXPORT extern double
oms_stat_average_obtain (OmsT_Stat_Data* stat_data_ptr)
	{
	double		average;

	/**	This procedure returns the average value.	**/
	FIN (oms_stat_average_obtain (stat_data_ptr));

	/*	If the sample count is 0, then the average is 	*/
	/*	undefined. Otherwise, it is the computed as the	*/
	/*	sum of all samples divided by the sample count.	*/
	if (stat_data_ptr->sample_count == 0.0)
		average = OPC_DBL_INVALID;
	else
		{
		/*	Calculate the mean value of the samples for	*/
		/*	which statistics has been recorded.			*/
		average = (stat_data_ptr->sample_sum)/(stat_data_ptr->sample_count);
        }
 
	FRET (average);
	}

OMSC_EXPORT extern double
oms_stat_variance_obtain (OmsT_Stat_Data* stat_data_ptr)
	{
	double		average;
	double		variance;

	/**	This procedure returns the variance value.			**/
	FIN (oms_stat_variance_obtain (stat_data_ptr));

	/*	If the sample count is 0, then the variance is 		*/
	/*	undefined. Otherwise, it is the computed as the 	*/
	/*	mean of the squared sample minus the mean squared.	*/
	if (stat_data_ptr->sample_count == 0.0)
		variance = OPC_DBL_INVALID;
	else
		{
		/*	Calculate the mean value of the samples for		*/
		/*	which ETE delay has been recorded.				*/
		average = (stat_data_ptr->sample_sum)/(stat_data_ptr->sample_count);

		/*	Compute the variance.							*/
		variance = 
			((stat_data_ptr->sample_sq_sum)/(stat_data_ptr->sample_count)) - 
						(average * average);
        }
 
	/*	Since very similar sample values may generate round	*/
    /*	off errors that might make the variance very close	*/
	/*	to 0.0, but negative, check for this condition and	*/
	/*	in that case - set the variance to 0.0.  As a 		*/
	/*	sanity check, only set the variance to 0.0 if it 	*/
	/*	is very close to 0.0. 						         */
	if ((variance < 0.0) && (variance > -1E-12))
		variance = 0.0;
 
	FRET (variance);
	}

OMSC_EXPORT extern double
oms_stat_normalized_variance_obtain (OmsT_Stat_Data* stat_data_ptr)
	{
	double variance, norm_variance;
	
	FIN (oms_stat_normalized_variance_obtain (stat_data_ptr));

	variance = oms_stat_variance_obtain (stat_data_ptr);

	norm_variance = variance / stat_data_ptr->sample_count;

	FRET (norm_variance);
	}

OMSC_EXPORT extern double
oms_stat_weighted_variance_obtain (OmsT_Stat_Data* stat_data_ptr)
	{
	double wt_avg, variance;

	FIN (oms_stat_weighted_variance_obtain (stat_data_ptr));

	if (stat_data_ptr->sample_count == 0)
		variance = OPC_DBL_INVALID;
	else
		{
		wt_avg = oms_stat_weighted_average_obtain (stat_data_ptr);

		variance = (stat_data_ptr->sample_sq_sum/stat_data_ptr->total_weight) -
						(wt_avg * wt_avg);
		}

	if ((variance < 0.0) && (variance > -1E-12))
		variance = 0.0;

	FRET (variance);
	}

OMSC_EXPORT extern double  
oms_stat_point_deviance_obtain (OmsT_Stat_Data* stat_data_ptr, double sample_value)
	{
	double avg, deviance;

	/**	This procedure returns the sample point-estimate of variation.	**/
	/** Typical application of this routine is delay variation.			**/
	/** Variation is returned according to the statistical definition 	**/
	/** (x - E(x))^2. The point estimate of variation is the square 	**/
	/** root of the variance. 											**/
	FIN (oms_stat_point_deviance_obtain (stat_data_ptr,sample_value));

	if (stat_data_ptr->sample_count == 0)
		deviance = OPC_DBL_INVALID;
	else
		{
		avg = oms_stat_average_obtain (stat_data_ptr);

		deviance = (sample_value - avg)*(sample_value - avg) ;
		deviance = sqrt(deviance) ;
		}

	if ((deviance < 0.0) && (deviance > -1E-12))
		deviance = 0.0;

	FRET (deviance);
	}



