/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/oms_tps_ia_ets_support.h (10341 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/*	oms_tps_is_ets_support.h					*/
/*	functions that convert TPS to Inter-arrival	*/
/*  and vice-versa. Also API for the workload	*/
/*	scalar.										*/

/***************************************/
/*       Copyright (c) 1987-2008       */
/*     by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)      */
/*    7255 Woodmont Av., Suite 250     */
/*     Bethesda, MD 20814, U.S.A.       */
/*         All Rights Reserved.        */
/***************************************/

#ifndef _SERVER_TPS_IA_FUNCS_H_
#define	_SERVER_TPS_IA_FUNCS_H_ 


/***** Includes *****/

#if defined (__cplusplus)
extern "C" {
#endif

/***** Constants *****/
#define ITC_EXTREME_CONSTANT					(0.5772)

/** Default values for the 2-variate distributions										**/
#define	ITC_ERLANG_DEFAULT_SHAPE				2.0		/* TBD	*/
#define ITC_EXTREME_DEFAULT_SCALE				0.001	/* TBD	*/
#define	ITC_FAST_NORMAL_DEFAULT_VARIANCE		0.001
#define	ITC_GAMMA_DEFAULT_SHAPE					1.0 	/* TBD	*/
#define	ITC_LAPLACE_DEFAULT_SCALE				1.0		/* TBD	*/
#define	ITC_LOGISTIC_DEFAULT_SCALE				1.0		/* TBD	*/
#define	ITC_LOGNORMAL_DEFAULT_VARIANCE			0.001 	/* TBD	*/
#define	ITC_NORMAL_DEFAULT_VARIANCE				0.001
#define	ITC_PARETO_DEFAULT_SHAPE				1.1
#define	ITC_POWER_FUNCTION_DEFAULT_SCALE		1.0		/* TBD	*/
#define	ITC_TRIANGULAR_DEFAULT_WIDTH_PERCENT	10.0
#define	ITC_UNIFORM_DEFAULT_WIDTH_PERCENT		10.0
	
/** The tolerance threshold is 0.1% of the specified TPS value							**/
#define	ITC_TPS_DIFFERENCE_THRESHOLD			0.001	

/** constants used by the tps_ia_atof function											**/
#define ITC_DIST_ALREADY_UNLOCALIZED 			1   
#define ITC_DIST_UNLOCALIZE						2   

#define DIST_KEYWORD_TPS						"TPS"
#define	JOB_IA_SAVE_DISABLED_TPS_FIELD			"Unknown"


/***** Typedefs *****/

/** The various modes in which TPS to interarrival conversion takes place				**/	
typedef enum ItT_IA_Compute_Type
	{
	ItC_IA_Compute_TPS_Default = 0,
	ItC_IA_Compute_TPS_Second_Arg,
	ItC_IA_Compute_TPS_Variance
	} ItT_IA_Compute_Type;

/***** Prototypes ******/

/*****************************************************************************************/
/**																						**/
/**								API for the Workload Scalar								**/
/**																						**/
/*****************************************************************************************/

/**																						**/
/** Parses distribution string of the following format:									**/
/**																						**/
/** 	1. <dist_name> (<arg1>[, <arg2>]) TPS (<tps_value>)								**/
/**		2. <dist_name> (<arg1>[, <arg2>])												**/
/**																						**/
/** And returns the distribution name, the distribution arguments and TPS as double 	**/
/** values. For format 2 the TPS value is computed.										**/
/**																						**/
DLLEXPORT int
tps_ia_parse_tps_dist_str (const char * dist_str, 
				char ** dist_str_ptr, double * arg1_value_ptr, double * arg2_value_ptr, 
				double * tps_value_ptr);	

/**																						**/
/** Parses distribution string of the following format:									**/
/**																						**/
/** 	1. <dist_name> (<arg1>[, <arg2>]) TPS (<tps_value>)								**/
/**		2. <dist_name> (<arg1>[, <arg2>])												**/
/**																						**/
/** And writes the string "TPS (<tps_value>)" in an allcoated string (callers 			**/
/** responsibilty to free after use. And returns 1 for if successful, 0 otherwise.		**/
/**																						**/
DLLEXPORT int
tps_ia_get_tps_str_from_dist_str (const char * dist_str, char ** tps_str_ptr);

/**																						**/
/** Parses distribution string of the following format:									**/
/**																						**/
/**		1. <dist_name> (<arg1>[, <arg2>])												**/
/**																						**/
/** And returns the mean value of the distribution                           			**/
/**																						**/
DLLEXPORT double
tps_ia_get_mean_for_dist_str (const char* dist_str);

/**																						**/
/** Obtains the TPS value, scales it by the specified percentage and obtains the new	**/
/** interarrival parameters and writes it to an allocated string. Returns 1 for if 		**/
/** successful, 0 otherwise.															**/		
/**																						**/
DLLEXPORT int
tps_ia_scale_tps_using_dist_str (const char * dist_str, double scale_by_percent, char ** new_dist_str);	

/**																						**/
/** Obtains the TPS value, sets it to new specified value and obtains the new			**/
/** interarrival parameters and writes it to an allocated string. Returns 1 for if 		**/
/** successful, 0 otherwise.															**/		
/**																						**/
DLLEXPORT int
tps_ia_set_tps_using_dist_str (const char * dist_str, double new_tps_value, char ** new_dist_str);	



/*****************************************************************************************/
/**																						**/
/**			API for the TPS to interarrival conversion (and vice versa)					**/
/**																						**/
/*****************************************************************************************/

/** Given a string, unlocalizes it and returns the double value in the string		 	**/
/** If there is any error this function return VOSC_NA_DBL_INVALID						**/
/**																						**/
DLLEXPORT double
tps_ia_atof (const char * arg_str, int unlocalize);

/**																						**/
/** Computes the inter-arrival distribution parameters depending on the compute_type	**/
/**																						**/
/** 1. ItC_IA_Compute_TPS_Default:	Use default values for the second argument			**/
/** 2. ItC_IA_Compute_TPS_Second_Arg: Use the current second argument (not the default)	**/
/** 3. ItC_IA_Compute_TPS_Variance: Use the variance value to obtain the arguments		**/
/**																						**/
DLLEXPORT int
tps_ia_compute_inter_arrival_parameters (ItT_IA_Compute_Type compute_type, 
				double average_tps, double * var_in_out_ptr, const char * prev_dist_str,
				const char * cur_dist_str, double * arg1_in_out_ptr, double * arg2_in_out_ptr,
				char * msg_buf);

/**																						**/
/** Computes the average TPS  given the distribution name (string) and 					**/
/** the arguments as double values. Returns the TPS as a double value.					**/
/**																						**/
DLLEXPORT double
tps_ia_compute_transaction_rate (const char * ia_dist_str, double arg1_value, double arg2_value);

/**																						**/
/** Computes the average TPS  given the distribution name (string) and 					**/
/** the arguments as strings. Returns the TPS as a double value.						**/
/** If the variance_ptr is not NIL, it returns the variance value in it					**/
/**																						**/
DLLEXPORT double
tps_ia_compute_transaction_rate_from_str_args (const char * dist_name, const char * arg1_str, 
				const char * arg2_str, int unlocalize, double * variance_ptr);
/**																						**/
/** Computes the average TPS  given the distribution name (string) and 					**/
/** the arguments as strings. Returns the TPS as a string, the buffer passed to the		**/
/** function. It the caller's responsibility to allocate memory for the buffer.			**/
/** If the variance_ptr is not NIL, it returns the variance value in it					**/
/**																						**/
DLLEXPORT int
tps_ia_compute_transaction_rate_str (
				const char * dist_name, const char * arg0_str, const char * arg1_str, 
				int unlocalize, char * ret_str_buf, double * variance_ptr);

/**																						**/
/** Computes the variance of the given distribution name (string) with the specified	**/
/** arguments (double values)															**/
/**																						**/
DLLEXPORT double
tps_ia_dist_variance_compute (const char * ia_dist_str, double arg1_value, double arg2_value);

/**																						**/
/** Returns the error message to be displayed when default value is used for second arg	**/
/** message buffer is assumed to be allocated by the caller								**/
/**																						**/
DLLEXPORT void
tps_ia_using_default_error_msg (const char * ia_dist_str, char * msg_buf);	

/**																						**/
/** Removes the leading and trailing spaces from the value string, and copies it over 	**/
/** to the same array.																	**/
/**																						**/
DLLEXPORT void
tps_ia_inplace_trim_spaces (char * value_str);


/**																						**/
/** Writes the distribution name, arguments and the TPS value in the following format	**/
/** 	<dist_name> (<arg1>[, <arg2>]) TPS (<tps_value>)								**/
/**																						**/
DLLEXPORT void
tps_ia_construct_tps_dist_str_all_str (char * new_dist_str, const char * dist_name_str, 
			const char *  dist_arg0_str, const char *  dist_arg1_str, const char *  tps_value_str);

/**																						**/
/** Writes the distribution name, arguments and the TPS value in the following format	**/
/** 	<dist_name> (<arg1>[, <arg2>]) TPS (<tps_value>)								**/
/**																						**/
DLLEXPORT void
tps_ia_construct_tps_dist_str_tps_dbl (char * new_dist_str, const char * dist_name_str, 
				const char *  dist_arg0_str, const char *  dist_arg1_str, double tps_value);

/**																						**/
/** Writes the distribution name, arguments and the TPS value in the following format	**/
/** 	<dist_name> (<arg1>[, <arg2>]) TPS (<tps_value>)								**/
/**																						**/
DLLEXPORT void
tps_ia_construct_tps_dist_str_all_dbl (char * new_dist_str, const char * dist_name_str, 
								double ia_arg0_value, double ia_arg1_value, double tps_value);


/**																						**/
/** Parses distribution string of the following format:									**/
/**																						**/
/**		<dist_name> (<arg1>[, <arg2>])													**/
/**																						**/
/** And returns the distribution name, and the distribution arguments as double values 	**/
/**																						**/
DLLEXPORT int
tps_ia_parse_normal_dist_str (const char * dist_str, 
				char ** dist_str_ptr, double * arg1_value_ptr, double * arg2_value_ptr);

/**																						**/
/** Parses the TPS distribution string, and if possible inverts its parameters to 		**/
/** identify a interarrival distribution.												**/
/**																						**/
DLLEXPORT int
tps_ia_convert_tps_dist_ia_dist (const char * tps_dist_str, char * ia_dist, char * error_msg);


#if defined (__cplusplus)
} /* extern "C" */
#endif

#endif /* _SERVER_TPS_IA_FUNCS_H_ */

