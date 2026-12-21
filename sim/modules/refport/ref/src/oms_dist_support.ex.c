/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/utilities/oms/oms_dist_support.ex.c (43156 bytes, 1334 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* oms_dist_support.ex.c				*/
/* OPNET Model Support package			*/
/* Distribution Modeling sub-package	*/

/****************************************/
/*          Copyright (c)  2001-2008          */
/*     by OPNET Technologies, Inc.      */
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*        All Rights Reserved.          */
/****************************************/

/** OPNET Model Support-Distribution Modeling Sub-package Architectural Overview	**/
/**																					**/
/** CAPABILITY:																		**/
/**	Current capabilities include:													**/
/**                                                                                 **/
/**	1. Generates normally distributed random numbers given a desired mean and		**/
/**	   standard deviation.															**/
/**	2. Computes "normal" mean and variance required to generate "lognormal" outcome	**/
/**	3. Allows addition of custom distributions (e.g., "smoothed pareto").			**/
/**																					**/
/** USAGE and REQUIREMENTS:															**/
/**																					**/
/** IMPLEMENTATION:																	**/
/**																					**/


#define OMSC_EXPORT DLLEXPORT

/***** Includes *****/

#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <oms_dist_support.h>
#include <oms_string_support.h>
#include "oms_dist_support_base.h"
#include <prg_mapping.h>

/* A simulation attribute for loop limits. This is used while drawing outcomes	*/
/* from distributions which need to be "purely" positive or non-negative values	*/
#define	OMSC_DIST_LOOP_LIMIT			"Distribution Outcome Loop Limit"
#define OMSC_DIST_DEFAULT_LOOP_LIMIT	1024

/* lgamma not necessarily defined in math.h */
extern 
#if defined (__cplusplus)
"C"
#endif
double lgamma (double x);

/*** Private data types ***/
struct OmsT_Distribution
	{
	const char		*const_dist_name;	/* Name of the loaded distribution.		*/
	Distribution*	distribution_ptr;	/* Distribution pointer.				*/
	OmsT_Dist_Info 	dist_info;			/* A union of the dist parameters struct*/
										/* and the file parameters structure.	*/
	};

/**************** Globals ******************/

/* Define a global mapping for the package that will store		*/
/* the information about the known distributions.			*/
static PrgT_Mapping_Handle known_dist_handle_mapping = OPC_NIL;

/***** Local Prototypes *****/
static OmsT_Dist_Handle		oms_dist_mem_alloc ();
static void					oms_dist_outcome_threshold_reached_with_error_msg (OmsT_Dist_Handle dist_handle, 
								char *error_msg);
static int 					oms_dist_get_max_count ();
static double				oms_dist_try_positive_outcome_max_count_times (OmsT_Dist_Handle dist_handle, 
								int max_count, char *error_msg);
static double				oms_dist_try_nonnegative_outcome_max_count_times (OmsT_Dist_Handle dist_handle, 
								int max_count, char *error_msg);

/* Local Utilities */

/* Known dist mapping KOV procedure */
static void *
oms_dist_mapping_kov (void * value_ptr)
	{
	// value is a key
	return value_ptr;
	}

/* Known dist mapping lessthan procedure */
static int
oms_dist_mapping_lessthan (void * a, void * b)
	{
	// return 1 is a less than b, 0 otherwise
	OmsT_Dist_Handle d1 = (OmsT_Dist_Handle) a;
	OmsT_Dist_Handle d2 = (OmsT_Dist_Handle) b;

	// no need to compare actual string content (same names should have the same pointers)
	if (d1->const_dist_name < d2->const_dist_name)
		return 1;
	
	if (d1->dist_info.dist_params.dist_arg0 < d2->dist_info.dist_params.dist_arg0)
		return 1;
	
	if (d1->dist_info.dist_params.dist_arg1 < d2->dist_info.dist_params.dist_arg1)
		return 1;

	return 0;
	}


/***** Externally Callable Procedures  *****/

OMSC_EXPORT const char *
oms_dist_name_get (OmsT_Dist_Handle dist_handle)
	{
	FIN (oms_dist_name_get);
	FRET (dist_handle->const_dist_name);
	}

OMSC_EXPORT OmsT_Dist_Handle
oms_dist_load_from_string (const char* dist_string)
	{
	const char*				dist_name;
	int						input_arg_count;
	int						dist_i;
	int						dist_arg_count;
	const char*				dist_arg0_string = "";
	const char*				dist_arg1_string = "";
	const char*				file_name		 = "";
	OmsT_Dist_Handle		dist_handle;
	Prg_List*				dist_string_lptr;
	char					msg_string1 [128];
	char *					str_w_spaces;

	/** Takes a string of the form "dist_name (arg0, arg1)",	**/
	/** and retruns a OmsT_Dist_Handle. This handle contains	**/
	/** distribution-related information or a script file		**/
	/** information.											**/
	FIN (oms_dist_load_from_string (dist_string));

	/* Determine the components of the supplied string.	*/
	dist_string_lptr = prg_str_decomp (dist_string, "(,)");

	/* Is the input specification a valid distribution?	*/
	input_arg_count = prg_list_size (dist_string_lptr);

	/* Remove spaces from all strings	*/
	if (input_arg_count >= 1)
		{
		/* Handle the distribution name in a slightly different way	*/
		str_w_spaces = (char *) prg_list_access (dist_string_lptr, 0);
		oms_string_white_space_trim (str_w_spaces);
		if (strcmp (str_w_spaces, "power_function") == 0)
			strcpy (str_w_spaces, "powerfunction");

		/* For all other elements, trim the leading and trailing spaces	*/
		for (dist_i = 1; dist_i < input_arg_count; dist_i++)
			{
			str_w_spaces = (char *) op_prg_list_access (dist_string_lptr, dist_i);
			oms_string_leading_and_trailing_spaces_remove (str_w_spaces);
			}
		}
	
	if (input_arg_count == 0)
		{
		dist_handle = OPC_NIL;
		}
	else
		{
		/* Determine the number of supplied arguments. Note	*/
		/* that the first element in the list is the name.	*/
		dist_arg_count = input_arg_count - 1;

		/* The first element should be the distribution name.	*/
		dist_name = (const char *) prg_list_access (dist_string_lptr, 0);

		/* Check if a proper distribution has been specified.	*/
		if (strcmp (dist_name, "unset") == 0)
			{
			/* A proper distribution has not been specified.	*/
			dist_handle = OPC_NIL;
			}

		else if (strcmp (dist_name, "scripted") == 0)
			{
			/* Obtain the file name from the string list		*/
            if (dist_arg_count == 1)
                {
                /* Get the first argument (Filename).			*/
                file_name = (const char *) prg_list_access (dist_string_lptr, 1);

				/* Call the procedure to create a distribution	*/
				/* handle and load the specified file contents.	*/
				dist_handle = oms_dist_load_from_file (dist_name, file_name);
                }
			}

		else
			{
			/* The next two, if applicable, are the arguments using	*/
			/* which the distribution will be loaded.				*/
			if (dist_arg_count >= 1)
				{
				/* Get the first argument.	*/
				dist_arg0_string = (const char *) prg_list_access (dist_string_lptr, 1);
				}

			if (dist_arg_count >= 2)
				{
				/* Get the first argument.	*/
				dist_arg1_string = (const char *) prg_list_access (dist_string_lptr, 2);
				}

			/* Check if proper arguments have been specified.	*/
			if ((strcmp (dist_arg0_string, "mean") == 0)  || (strcmp (dist_arg0_string, "order") == 0) ||
				(strcmp (dist_arg0_string, "min") == 0)   || (strcmp (dist_arg0_string, "location") == 0) ||
				(strcmp (dist_arg0_string, "shape") == 0) || (strcmp (dist_arg1_string, "variance") == 0) ||
				(strcmp (dist_arg1_string, "shape") == 0) || (strcmp (dist_arg1_string, "max") == 0) ||
				(strcmp (dist_arg1_string, "scale") == 0))
				{
				dist_handle = OPC_NIL;
				}
			else
				{
				/* Load the requested distribution.	*/
				dist_handle = oms_dist_load (dist_name, 
					(double) oms_string_to_double_unlocalize (dist_arg0_string), 
					(double) oms_string_to_double_unlocalize (dist_arg1_string));
				}
			}

		/* Deallocate any memory used by the list used to	*/
		/* temporarily contain input arguments.				*/
		prg_list_free (dist_string_lptr);
		prg_mem_free (dist_string_lptr);
		}

	/* Check if a valid distribution handle was created.	*/
	if (dist_handle == OPC_NIL)
		{
		/* A valid distribution handle was not created.	*/
		/* Generate an error message and terminate the	*/
		/* simulation.									*/
		sprintf (msg_string1, "Error loading distribution \"%s\"", dist_string);
		op_sim_end (msg_string1, "Please check the input string .....", OPC_NIL, OPC_NIL);
		}

	/* Return the loaded distribution.	*/
	FRET (dist_handle);
	}


OMSC_EXPORT OmsT_Dist_Handle
oms_dist_scaled_load_from_string (const char* dist_string, double scaling_factor)
	{
	const char*				dist_name;
	int						input_arg_count;
	int						dist_arg_count;
	const char*				dist_arg0_string = "";
	const char*				dist_arg1_string = "";
	const char*				file_name		 = "";
	OmsT_Dist_Handle		dist_handle;
	Prg_List*				dist_string_lptr;
	char					msg_string1 [128];
	double					scaled_mean;

	/** Takes a string of the form "dist_name (arg0, arg1)",	**/
	/** and retruns a OmsT_Dist_Handle. This handle contains	**/
	/** distribution-related information or a script file		**/
	/** information.											**/
	FIN (oms_dist_scaled_load_from_string (dist_string, scaling_factor));

	/* Determine the components of the supplied string.	*/
	dist_string_lptr = prg_str_decomp (dist_string, " (,)");

	/* Is the input specification a valid distribution?	*/
	input_arg_count = prg_list_size (dist_string_lptr);
	if (input_arg_count == 0)
		{
		dist_handle = OPC_NIL;
		}
	else
		{
		/* Determine the number of supplied arguments. Note	*/
		/* that the first element in the list is the name.	*/
		dist_arg_count = input_arg_count - 1;

		/* The first element should be the distribution name.	*/
		dist_name = (const char *) prg_list_access (dist_string_lptr, 0);

		/* Check if a proper distribution has been specified.	*/
		if (strcmp (dist_name, "unset") == 0)
			{
			/* A proper distribution has not been specified.	*/
			dist_handle = OPC_NIL;
			}

		else if (strcmp (dist_name, "scripted") == 0)
			{
			/* Obtain the file name from the string list		*/
            if (dist_arg_count == 1)
                {
                /* Get the first argument (Filename).			*/
                file_name = (const char *) prg_list_access (dist_string_lptr, 1);

				/* Call the procedure to create a distribution	*/
				/* handle and load the specified file contents.	*/
				dist_handle = oms_dist_load_from_file (dist_name, file_name);
                }
			}

		else
			{
			/* The next two, if applicable, are the arguments using	*/
			/* which the distribution will be loaded.				*/
			if (dist_arg_count >= 1)
				{
				/* Get the first argument.	*/
				dist_arg0_string = (const char *) prg_list_access (dist_string_lptr, 1);
				}

			if (dist_arg_count >= 2)
				{
				/* Get the first argument.	*/
				dist_arg1_string = (const char *) prg_list_access (dist_string_lptr, 2);
				}

			/* Check if proper arguments have been specified.	*/
			if ((strcmp (dist_arg0_string, "mean") == 0)  || (strcmp (dist_arg0_string, "order") == 0) ||
				(strcmp (dist_arg0_string, "min") == 0)   || (strcmp (dist_arg0_string, "location") == 0) ||
				(strcmp (dist_arg0_string, "shape") == 0) || (strcmp (dist_arg1_string, "variance") == 0) ||
				(strcmp (dist_arg1_string, "shape") == 0) || (strcmp (dist_arg1_string, "max") == 0) ||
				(strcmp (dist_arg1_string, "scale") == 0) || (strcmp (dist_arg1_string, "success_prob") == 0))
				{
				dist_handle = OPC_NIL;
				}
			else
				{
				/* For traffic scaling, the mean is multiplied by	*/
				/* the scaling factor.								*/
				scaled_mean = (double) oms_string_to_double_unlocalize (dist_arg0_string);
				scaled_mean = scaled_mean * scaling_factor;

				/* Load the requested distribution with scaling.	*/
				/* If the distribution is either uniform or 		*/
				/* uniform_int, we need to scale the second 		*/
				/* argument also.									*/
				if ((strcmp (dist_name, "uniform") == 0 || strcmp (dist_name, "uniform_int") == 0) &&
					(dist_arg_count >= 2))
					{
					dist_handle = oms_dist_load (dist_name, (double) scaled_mean, 
													(double) (scaling_factor * ((double) oms_string_to_double_unlocalize (dist_arg1_string))));
					}
				else
					{
					dist_handle = oms_dist_load (dist_name, (double) scaled_mean, 
														(double) oms_string_to_double_unlocalize (dist_arg1_string));
					}
				}
			}

		/* Deallocate any memory used by the list used to	*/
		/* temporarily contain input arguments.				*/
		prg_list_free (dist_string_lptr);
		prg_mem_free (dist_string_lptr);
		}

	/* Check if a valid distribution handle was created.	*/
	if (dist_handle == OPC_NIL)
		{
		/* A valid distribution handle was not created.	*/
		/* Generate an error message and terminate the	*/
		/* simulation.									*/
		sprintf (msg_string1, "Error loading distribution \"%s\"", dist_string);
		op_sim_end (msg_string1, "Please check the input string .....", OPC_NIL, OPC_NIL);
		}

	/* Return the loaded distribution.	*/
	FRET (dist_handle);
	}


OMSC_EXPORT void
oms_dist_parameters_get (char* dist_arg_string, double* first_argument_ptr, double* second_argument_ptr)
	{
	double			pdf_arg0 = 0.0;
	double			pdf_arg1 = 0.0;
	char*			token_ptr;
	const char *	delimit = ", :;";
	int				arg_num = 1;

	/**	Decomposes the argument string into two componenets.	**/
	FIN (oms_dist_parameters_get (dist_arg_string, first_argument_ptr, second_argument_ptr));

	/* Decompose the supplied argument string.	*/
	token_ptr = (char *) strtok (dist_arg_string, delimit);
	while ((token_ptr != NULL) && (arg_num <= 2))
		{
		if (arg_num == 1)
			{
			sscanf (token_ptr, "%lf", &pdf_arg0);
			}
		else
			{
			sscanf (token_ptr, "%lf", &pdf_arg1);
			}

		token_ptr = (char *) strtok (NULL, delimit);
		arg_num++;
		}

	*first_argument_ptr  = pdf_arg0;
	*second_argument_ptr = pdf_arg1;

	FOUT;
	}


OMSC_EXPORT OmsT_Dist_Handle
oms_dist_load_from_file (const char* dist_name, const char *file_name)
	{
	OmsT_Dist_Handle		dist_handle;
	char					msg_string1 [128];
	char					msg_string2 [128];
	List*					file_content_lptr;
	int						i, list_size;
	const char*				params_str = "";

	/** Reads in the specified file and loads it in a list. 	**/
	/** Allocates and fills in the dist_handle data structure	**/
	/** to be used later on for obtaining distribution outcomes	**/ 
	/** If the file reaches the end it again starts from the	**/
	/** first element of the list (cylic manner).				**/
	FIN (oms_dist_load_from_file (dist_name, file_name));

	/* Create a new distribution to store relavent information	*/
	dist_handle = oms_dist_mem_alloc ();
	
	/* Store the distribution name and the file name for later	*/
	/* references.												*/
	dist_handle->const_dist_name = prg_string_const (dist_name);
	
	/* Start reading in the specified file.	*/
	if ((file_content_lptr = op_prg_gdf_read (file_name)) == OPC_NIL)
        {
		sprintf (msg_string1, 
			"Unable to read file: \"%s\". Please check the name of the file you entered", file_name);
		sprintf (msg_string2, "Use \"op_manfile -find -m %s\" to verify that", file_name); 
		op_prg_odb_print_minor (msg_string1, msg_string2, 
			"file is contained in one of the directories in your \"mod_dirs\".", OPC_NIL);
        }
	else
		{
		/* Store the file content list inside the distribution handle	*/
		/* so that it can be used to fetch each parameter which is		*/
		/* an element in this list.										*/
		dist_handle->dist_info.file_params.file_outcome_proc = (OmsT_FileOutcome_Proc ) oms_dist_scripted_file_outcome;
		dist_handle->dist_info.file_params.current_index	 = 0;

		/* Parse contents in the specified file and store the values in	*/
		/* a distribution outcome list.									*/
		list_size = op_prg_list_size (file_content_lptr);
		dist_handle->dist_info.file_params.num_outcomes = list_size;
		dist_handle->dist_info.file_params.file_outcome_ptr = 
				(double *) op_prg_mem_alloc (list_size * sizeof (double));;
		for (i = 0; i < list_size; i++)
			{
			/* Obtain the parameter string from the file content list	*/
			params_str = (const char *) op_prg_list_access (file_content_lptr, i);
		
			/* Convert the string representation of a double variable	*/
			/* into an actual double variable. Store this value in the	*/
			/* distribution outcome list.								*/
			dist_handle->dist_info.file_params.file_outcome_ptr [i] = (double) oms_string_to_double_unlocalize (params_str);
			}

		/* Free the memeory allocated for the read-in file contents.	*/
		op_prg_list_free (file_content_lptr);
		op_prg_mem_free (file_content_lptr);
		}
		
	/* Return the loaded distribution.	*/	
	FRET (dist_handle);
	}


OMSC_EXPORT OmsT_Dist_Handle
oms_dist_load (const char* dist_name, double dist_arg0, double dist_arg1)
	{
	static int				builtin_pdf_list_size  = 0;
	static int				last_hit_index = 0;
	static List*			builtin_dist_name_lptr = OPC_NIL;
	int						i_th_pdf;
	const char*				i_th_pdf_name = "";
	OmsT_Dist_Handle		dist_handle;
	char					msg_string1 [128];
	char					msg_string2 [128];

	/** Loads and returns an OmsT_Dist_Handle handle that can	**/
	/** be later used to generate random outcomes based on the	**/
	/** supplied distribution name and arguments.				**/
	FIN (oms_dist_load (dist_name, dist_arg0, dist_arg1));

	/* pipe dist_name through unquie strings hash */
	dist_name = prg_string_const (dist_name);

	/* If there are any known distributions (that have already	*/
	/* been created as a result of previous calls) go through	*/
	/* them to find a matching distribution.					*/
	if (known_dist_handle_mapping == OPC_NIL)
		{
		/* This is the first call to "oms_dist_load ()". Create	*/
		/* a mapping to contain the distribution to be created.	*/
		known_dist_handle_mapping = prg_mapping_create (oms_dist_mapping_kov,
			oms_dist_mapping_lessthan, VOSC_NIL);

		/* Also create a list to store the names of all the		*/
		/* builtin distributions. These also include various	*/
		/* distributions created using the MVI feature or by	*/
		/* using the PDF editor.								*/
		builtin_dist_name_lptr = prg_tfile_name_list_get (PrgC_Tfile_Type_Pdf_Sim);
		builtin_pdf_list_size  = prg_list_size (builtin_dist_name_lptr);
		}

	else
		{
		OmsT_Distribution	match_dist;
		
		/* Go through the list of already created distributions	*/
		/* to see if a matching distribution has already been	*/
		/* created.												*/
		/* For efficiency this list is ordered */
		match_dist.dist_info.dist_params.dist_arg0 = dist_arg0;
		match_dist.dist_info.dist_params.dist_arg1 = dist_arg1;
		match_dist.const_dist_name = dist_name;

		dist_handle = (OmsT_Distribution *) prg_mapping_value_get (known_dist_handle_mapping, &match_dist);

		if (dist_handle)
			{
			/* The requested distributed exists. Increement	*/
			/* the number of references to this handle.		*/
			dist_handle->dist_info.dist_params.num_references++;

			/* Return the distribution handle.		*/
			FRET (dist_handle);
			}
		}

	/* The requested distribution does not exist in the list of	*/
	/* already created distributions. Create a new custom		*/
	/* distribution pointer.									*/
	dist_handle = oms_dist_mem_alloc ();

	/* This is the first request made for this distribution.	*/
	dist_handle->dist_info.dist_params.num_references = 1;

	/* Set the arguments to be used for creating distribution outcomes.	*/
	dist_handle->const_dist_name = dist_name;
	dist_handle->dist_info.dist_params.dist_arg0 = dist_arg0;
	dist_handle->dist_info.dist_params.dist_arg1 = dist_arg1;

	/* Set elements of the distribution pointer. First check if	*/
	/* the asked distribution is a builtin distribution or a	*/
	/* custom distribution.	Start the search from the point		*/
	/* where we made the hit last time, since it is	very likely	*/
	/* that we are again loading the same PDF, but with			*/
	/* different arguments this time.							*/
	for (i_th_pdf = 0; i_th_pdf < builtin_pdf_list_size; i_th_pdf++)
		{
		/* Access the i_th PDF name.	*/
		i_th_pdf_name = (const char *) prg_list_access (builtin_dist_name_lptr,
			(i_th_pdf + last_hit_index) % builtin_pdf_list_size);

		/* Check if this is one of the standard PDF names.		*/
		if (strcmp (dist_name, i_th_pdf_name) == 0)
			{
			/* We found it. Load it and switch the flags.		*/
			dist_handle->distribution_ptr = op_dist_load (dist_name, dist_arg0, dist_arg1);
			last_hit_index = (i_th_pdf + last_hit_index) % builtin_pdf_list_size;
			break;
			}
		}

	/* Check if a valid distribution has been loaded or not.	*/
	if (dist_handle->distribution_ptr == (Distribution *) OPC_NIL)
		{
		if (strcmp (dist_name, "oms_pareto") == 0)
			{
			dist_handle->distribution_ptr  = (Distribution *) OPC_NIL;
			dist_handle->dist_info.dist_params.dist_outcome_proc = (OmsT_DistOutcome_Proc ) oms_dist_pareto_outcome;
			}

		else if (strcmp (dist_name, "smoothed pareto") == 0)
			{
			dist_handle->distribution_ptr  = (Distribution *) OPC_NIL;
			dist_handle->dist_info.dist_params.dist_outcome_proc = (OmsT_DistOutcome_Proc ) oms_dist_smoothed_pareto_outcome;
			}

		else
			{
			/* Unknown distribution specified. Using constant, instead.	*/
			sprintf (msg_string1, "Unable to load specified distribution \"%s (%.2f, %.2f)\".", 
				dist_name, dist_arg0, dist_arg1);
			sprintf (msg_string2, "Loading a \"constant (%.2f)\" distribution instead.", dist_arg0);

			/* Load a constant distribution.	*/
			dist_handle->distribution_ptr  = op_dist_load ("constant", dist_arg0, 0.0);

			/* Pint a message to indicate this.	*/
			op_sim_message (msg_string1, msg_string2);
			}
		}

	/* Add the loaded distribution to the mapping	*/
	/* of known distributions.					*/
	prg_mapping_value_add (known_dist_handle_mapping, dist_handle);
	
	/* Return the loaded distribution.	*/	
	FRET (dist_handle);
	}


OMSC_EXPORT double
oms_dist_outcome (OmsT_Dist_Handle dist_handle)
	{
	double						dist_outcome;
	OmsT_Distribution_Params	dist_params;

	/** For builtin distributions (e.g., exponential, normal, etc.)	**/
	/** this function uses the "op_dist_outcome" KP, and for the	**/
	/** custom-defined distributions, it uses the functions defined	**/
	/** for generating distribution outcomes.						**/
	FIN (oms_dist_outcome (dist_handle));

	if (dist_handle->distribution_ptr != OPC_NIL)
		{
		/* This must be built-in distribution.	*/
		dist_outcome = op_dist_outcome (dist_handle->distribution_ptr);
		}
	else if (strcmp (dist_handle->const_dist_name, "scripted") == 0)
		{
		/* The outcome has to be fetched from the specified file.	*/
		dist_outcome = dist_handle->dist_info.file_params.file_outcome_proc 
			(dist_handle, &dist_handle->dist_info.file_params.current_index);
		}

	else
		{
		/* Avoid deferencing the complete structure by storing the	*/
		/* dereferenced value in a local strcuture.					*/ 
		dist_params = dist_handle->dist_info.dist_params;

		/* This must be custom distribution.	*/
		dist_outcome = dist_handle->dist_info.dist_params.dist_outcome_proc 
			(dist_params.dist_arg0, dist_params.dist_arg1);
		}

	FRET (dist_outcome);
	}


OMSC_EXPORT double
oms_dist_scripted_file_outcome (OmsT_Dist_Handle dist_handle, int* current_index)
	{
	double			outcome = 0.0;

	/** For the current element index specified in the outcome table,	**/
	/** determine the outcome and resturn its value. ALso increment the	**/
	/** current index in cyclic manner.									**/
	FIN (oms_dist_scripted_file_outcome (dist_handle, current_index));

	/* Obtain the parameter string from the file outcome table. */
	outcome = dist_handle->dist_info.file_params.file_outcome_ptr [*current_index];
		
	/* Increment the current index and when it reaches the rock	*/
	/* bottom reset it to the start again.						*/	
	*current_index = (*current_index + 1) % dist_handle->dist_info.file_params.num_outcomes;

	FRET (outcome);
	}

OMSC_EXPORT double
oms_dist_positive_outcome_with_error_msg (OmsT_Dist_Handle dist_handle, char *error_msg)
	{
	double		dist_value;
	static int	max_count = -1;
	
	/** This function ensures a distribution returns a positive value 		**/
	/** (greater than zero). Unfortunately, this may skew the actual		**/
	/** distribution a little, so alternative aproaches can be examined		**/
	/** Uses the app_name and attr_name to generate appropriate error msg 	**/
	FIN (oms_dist_positive_outcome_with_error_msg (dist_handle, error_msg));
	
	if (max_count <= 0)
		{
		max_count = oms_dist_get_max_count ();
		}

	dist_value = oms_dist_try_positive_outcome_max_count_times (dist_handle, max_count, error_msg);
	
	FRET (dist_value);
	}


static int 
oms_dist_get_max_count ()
	{
	int return_value;
	
	/* Gets the max repetition count from the simulation attribute, if it exists */
	FIN (oms_dist_get_max_count ());

	return_value = OMSC_DIST_DEFAULT_LOOP_LIMIT;
	
	if (op_ima_sim_attr_exists (OMSC_DIST_LOOP_LIMIT) == OPC_TRUE)
		op_ima_sim_attr_get (OPC_IMA_INTEGER, OMSC_DIST_LOOP_LIMIT, &return_value);
		
	FRET (return_value);
	}


static double
oms_dist_try_positive_outcome_max_count_times (OmsT_Dist_Handle dist_handle, 
	int max_count, char *error_msg)
	{
	
	double dist_value;
	int num_tries =0;
	
	/* This function tries to get a valid outcome in a loop for max_count times */
	/* If failed, writes out a sim log and does an op_sim_end ()				*/
	FIN (oms_dist_try_positive_outcome_max_count_times (dist_handle, max_count, app_name, attr_name));
	
	do 
        {
        /* Increment the try counter.  This will prevent an infinite loop.  */
        num_tries++;

        /* Pick a random return value until we get a positive outcome.      */
        dist_value = oms_dist_outcome (dist_handle);
        } while ((dist_value <= 0.0) && (num_tries < max_count));

    if (num_tries == max_count)
        {
        /* We have a reached a threshold for generating outcomes. Generate  */
        /* an error indicating this and stop the simulation.				*/
		/* writes out a log with detailed error message and does an op_sim_end () */
		oms_dist_outcome_threshold_reached_with_error_msg (dist_handle, error_msg);
        }
	
	FRET (dist_value);
	}

static double
oms_dist_try_nonnegative_outcome_max_count_times (OmsT_Dist_Handle dist_handle, 
	int max_count, char *error_msg)
	{
	
	double dist_value;
	int num_tries =0;
	
	/* This function tries to get a valid outcome in a loop for max_count times */
	/* If failed, writes out a sim log and does an op_sim_end ()				*/
	FIN (oms_dist_try_positive_outcome_max_count_times (dist_handle, max_count, app_name, attr_name));
	
	do 
        {
        /* Increment the try counter.  This will prevent an infinite loop.  */
        num_tries++;

        /* Pick a random return value until we get a positive outcome.      */
        dist_value = oms_dist_outcome (dist_handle);
        } while ((dist_value < 0.0) && (num_tries < max_count));

    if (num_tries == max_count)
        {
        /* We have a reached a threshold for generating outcomes. Generate  */
        /* an error indicating this and stop the simulation.				*/
		/* writes out a log with detailed error message and does an op_sim_end () */
		oms_dist_outcome_threshold_reached_with_error_msg (dist_handle, error_msg);
        }
	
	FRET (dist_value);
	}

OMSC_EXPORT double
oms_dist_positive_outcome (OmsT_Dist_Handle dist_handle)
	{
	double			dist_value;
	
	/** This function ensures a distribution returns a positive value 	**/
	/** (greater than zero). Unfortunately, this may skew the actual	**/
	/** distribution a little, so alternative aproaches can be examined	**/
	FIN (oms_dist_positive_outcome (dist_handle));

	dist_value = oms_dist_positive_outcome_with_error_msg (dist_handle, OPC_NIL);
	
	FRET (dist_value);
	}


OMSC_EXPORT double
oms_dist_nonnegative_outcome (OmsT_Dist_Handle dist_handle)
	{
	double			dist_value;
	
	/** This function ensures a distribution returns a positive value 	**/
	/** (greater than zero). Unfortunately, this may skew the actual	**/
	/** distribution a little, so alternative aproaches can be examined	**/
	FIN (oms_dist_nonnegative_outcome (dist_handle));

	dist_value = oms_dist_nonnegative_outcome_with_error_msg (dist_handle, OPC_NIL);
	
	FRET (dist_value);
	}

OMSC_EXPORT double
oms_dist_nonnegative_outcome_with_error_msg (OmsT_Dist_Handle dist_handle, char *error_msg)
	{
	double			dist_value;
	static int		max_count = -1;
	
	/** This function ensures a distribution returns a positive value 	**/
	/** Unfortunately, this may skew the distribution a little, so		**/
	/** alternative aproaches should be examined.						**/
	FIN (oms_dist_nonnegative_outcome (dist_handle));

	/* Initialize max_count if not yet done. It stores maximum number	*/
	/* of loop iterations allowed before we declare an infinite loop.	*/
	if (max_count <= 0)
		{
		max_count = oms_dist_get_max_count ();
		}

	dist_value = oms_dist_try_nonnegative_outcome_max_count_times (dist_handle, max_count, error_msg);
	
	FRET (dist_value);
	}



OMSC_EXPORT void
oms_dist_destroy (OmsT_Dist_Handle dist_handle)
	{
	/** Destroys an OmsT_Dist_Handle pointer that	**/
	/**	is no longer referenced.					**/
	FIN (oms_dist_destroy (dist_handle));

	/* Decrement the reference counter.				*/
	dist_handle->dist_info.dist_params.num_references--;

	/* If the distribution is not referenced		*/
	/* anymore, destroy it.							*/
	if (dist_handle->dist_info.dist_params.num_references == 0)
		{
		/* Remove the distribution from the list of	*/
		/* the known ones.							*/
		prg_mapping_key_remove (known_dist_handle_mapping, dist_handle);
		
		/* Release builtin distribution */
		if (dist_handle->distribution_ptr)
			op_dist_unload (dist_handle->distribution_ptr);
		
		/* Free the occupied memory.				*/
		op_prg_mem_free (dist_handle);
		}

	FOUT;
	}


OMSC_EXPORT double
oms_dist_mean_compute (OmsT_Dist_Handle dist_handle)
	{
	double 						mean = 0.0;
	OmsT_Distribution_Params	dist_params;

	/** This function computes the mean of a distribution **/
	FIN (oms_dist_mean_compute (OmsT_Dist_Handle));

	dist_params = dist_handle->dist_info.dist_params;
	if (strcmp (dist_handle->const_dist_name, "chi_square") == 0)
		{
		FRET (dist_params.dist_arg0);
		}

	else if (strcmp (dist_handle->const_dist_name, "constant") == 0)
		{
		FRET (dist_params.dist_arg0);
		}

	else if (strcmp (dist_handle->const_dist_name, "exponential") == 0)
		{
		FRET (dist_params.dist_arg0);
		}

	else if (strcmp (dist_handle->const_dist_name, "normal") == 0)
		{
		FRET (dist_params.dist_arg0);
		}

	else if (strcmp (dist_handle->const_dist_name, "poisson") == 0)
		{
		FRET (dist_params.dist_arg0);
		}

	else if (strcmp (dist_handle->const_dist_name, "uniform") == 0)
		{
		/* Compute the mean as [a+b / 2] */
		FRET ((dist_params.dist_arg0 + dist_params.dist_arg1)/2.0);
		}

	else if (strcmp (dist_handle->const_dist_name, "fast_normal") == 0)
		{
		FRET (dist_params.dist_arg0);
		}

	else if (strcmp (dist_handle->const_dist_name, "erlang") == 0)
		{
		FRET (dist_params.dist_arg1);
		}

	else if (strcmp (dist_handle->const_dist_name, "weibull") == 0)
		{
		/* Mean is computed as b/a |~(1/a) */
		mean = (dist_params.dist_arg1/dist_params.dist_arg0) * exp (lgamma (1/dist_params.dist_arg0));
		FRET (mean);
		}

	else
		{
		op_sim_message ("Unknown Distribution: Returning first argument as mean", OPC_NIL); 
		FRET (dist_params.dist_arg0);
		}
	}


OMSC_EXPORT double
oms_dist_variance_compute (OmsT_Dist_Handle dist_handle)
	{
	double 						variance = 0.0;
	OmsT_Distribution_Params	dist_params;

	/** This functions computes the variance of a distribution **/
	FIN (oms_dist_variance_compute (dist_handle));
	
	dist_params = dist_handle->dist_info.dist_params;

	if (strcmp (dist_handle->const_dist_name, "chi_square") == 0)
		{
		FRET (2 * dist_params.dist_arg0);
		}

	else if (strcmp (dist_handle->const_dist_name, "constant") == 0)
		{
		FRET (0.0);
		}

	else if (strcmp (dist_handle->const_dist_name, "exponential") == 0)
		{
		FRET (dist_params.dist_arg0 * dist_params.dist_arg0);
		}

	else if (strcmp (dist_handle->const_dist_name, "normal") == 0)
		{
		FRET (dist_params.dist_arg1);
		}

	else if (strcmp (dist_handle->const_dist_name, "poisson") == 0)
		{
		FRET (dist_params.dist_arg0);
		}

	else if (strcmp (dist_handle->const_dist_name, "uniform") == 0)
		{
		/* Variance is computed as [b-a]^2/12 */
		variance = ((dist_params.dist_arg1 - dist_params.dist_arg0) * 
						(dist_params.dist_arg1 - dist_params.dist_arg0))/12.0;

		FRET (variance);
		}

	else if (strcmp (dist_handle->const_dist_name, "fast_normal") == 0)
		{
		FRET (dist_params.dist_arg1);
		}

	else if (strcmp (dist_handle->const_dist_name, "erlang") == 0)
		{
		/* Variance [n/a^2] is computed as [n/a]^2  * [1/n] */
		variance = (dist_params.dist_arg1 * dist_params.dist_arg1 / dist_params.dist_arg0);

		FRET (variance);
		}

	else if (strcmp (dist_handle->const_dist_name, "weibull") == 0)
		{
		/* Variance is obtained as b^2/a * (2*|~(2/a) - (1/a)(|~(1/a))^2 */
		variance = (dist_params.dist_arg1*dist_params.dist_arg1/dist_params.dist_arg0) * \
					(2.0 * exp(lgamma(2.0 / dist_params.dist_arg0)) - 						\
					 (exp(lgamma(1.0/dist_params.dist_arg0)) * 							\
						  exp(lgamma(1.0/dist_params.dist_arg0))/dist_params.dist_arg0));
		FRET (variance);
		}

	else
		{
		op_sim_message ("Unknown Distribution: Returning seconds argument as variance", OPC_NIL); 
		FRET (dist_params.dist_arg1);
		}
	}

OMSC_EXPORT double
oms_dist_max_value_compute (OmsT_Dist_Handle dist_handle)
	{
	OmsT_Distribution_Params	dist_params;
	double						max_value;
	int							i;

	/** This function returns the maximum value of a distribution	**/
	/** If the maximum value is unbounded, the function returns		**/
	/** OPC_DBL_INFINITY.											**/

	FIN (oms_dist_max_value_compute (OmsT_Dist_Handle));

	dist_params = dist_handle->dist_info.dist_params;
	if (strcmp (dist_handle->const_dist_name, "constant") == 0)
		{
		FRET (dist_params.dist_arg0);
		}
	else if (strcmp (dist_handle->const_dist_name, "uniform") == 0)
		{
		FRET (dist_params.dist_arg1);
		}
	else if (strcmp (dist_handle->const_dist_name, "uniform_int") == 0)
		{
		FRET (dist_params.dist_arg1);
		}
	else if (strcmp (dist_handle->const_dist_name, "bernoulli") == 0)
		{
		FRET (1.0);
		}
	else if (strcmp (dist_handle->const_dist_name, "binomial") == 0)
		{
		FRET (dist_params.dist_arg0);
		}
	else if (strcmp (dist_handle->const_dist_name, "triangular") == 0)
		{
		FRET (dist_params.dist_arg1);
		}
	else if (strcmp (dist_handle->const_dist_name, "scripted") == 0)
		{
		max_value = OPC_DBL_NEG_INFINITY;

		/* Use a high watermark algorithm to compute the maximum value	*/
		for (i = 0; i < dist_handle->dist_info.file_params.num_outcomes; i++)
			{
			if (dist_handle->dist_info.file_params.file_outcome_ptr [i] > max_value)
				{
				max_value = dist_handle->dist_info.file_params.file_outcome_ptr [i];
				}
			}

		FRET (max_value);
		}
	else
		{
		/* The maximum value of the distribution is unbounded. return	*/
		/* infinity.													*/
		FRET (OPC_DBL_INFINITY);
		}
	}


OMSC_EXPORT void
oms_dist_lognormal_parameters_get (double lognormal_mean, double lognormal_variance, 
	double* normal_mean_ptr, double* normal_sdev_ptr)
	{
	double		normal_variance;

	/** Compute parameters needed to set up a normal distribution that	**/
	/** supports the desired lognormal distribution.					**/
	FIN (oms_dist_lognormal_parameters_get (lognormal_mean, lognormal_variance, 
		normal_mean_ptr, normal_sdev_ptr));

    /* Check if this is a special-case of zero mean -- prevent			*/
	/* potential divide-by zero problem in the variance calculation.    */
	if (lognormal_mean == 0.0)
		{
		*normal_mean_ptr = 0.0;
		*normal_sdev_ptr = 0.0;
		}
	else
		{
		/* Compute the variance required for a normal distribution to	*/
		/* generate the desired lognormal outcomes.						*/
		normal_variance = log (1.0 + lognormal_variance / (lognormal_mean * lognormal_mean));

		/* Compute the corresponding "normal" standard deviation and	*/
		/* mean values.													*/
		*normal_sdev_ptr = sqrt (normal_variance);
		*normal_mean_ptr = log (lognormal_mean) - (normal_variance / 2.0);
		}

	FOUT;
	}

OMSC_EXPORT double
oms_dist_lognormal_from_normal_outcome (double normal_outcome)
	{
	double		lognormal_outcome;

	/** Computes the lognormal outcome based on the supplied normal	**/
	/** outcome.													**/
	FIN (oms_dist_lognormal_from_normal_outcome (normal_outcome));

	/* The lognormal outcome is the values obtained after raising	*/
	/* "e" to the power of the normal outcome.						*/
	lognormal_outcome = exp (normal_outcome);

	FRET (lognormal_outcome);
	}

OMSC_EXPORT double
oms_dist_normal_box_mueller_outcome (double normal_mean, double normal_stddev)
	{
	double		uniform_rv1;
	double		uniform_rv2;
	double		normal_rv1;
	double		normal_outcome;

	/** Generates a normally distributed random variable with given	**/
	/** mean and standard deviation. It uses the "Box-Mueller"		**/
	/** method (e.g., described on page 494 of "The Art of Computer	**/
	/** Systems Performance Analysis", by Raj Jain)					**/
	FIN (oms_dist_normal_box_mueller_outcome (normal_mean, normal_stddev));

	/* Use the Box-Mueller transformation method to obtain a	*/
	/* normally distributed outcome. For that we need two		*/
	/* uniformly distributed variates in ]0, 1].   				*/
	while ((uniform_rv1 = op_dist_uniform (1.0)) == 0.0) {}
	while ((uniform_rv2 = op_dist_uniform (1.0)) == 0.0) {}

	/* Generate one of the normally distributed outcomes; there	*/
	/* is no need to generate the second one since we are		*/
	/* 'sacrificing' it in this implementation.					*/
	normal_rv1 = sqrt (-2.0 * log (uniform_rv1)) * cos (6.2831852 * uniform_rv2);

	/* Compute the normally distributted outcome.	*/
	normal_outcome = normal_mean + normal_stddev * normal_rv1;

	FRET (normal_outcome);
	}

OMSC_EXPORT double
oms_dist_exponential_outcome (double expon_mean)
	{
	double		expon_outcome;
	double		uniform_rv1;

	FIN (oms_dist_exponential_outcome (expon_mean));

	/* Compute the exponentially distributed outcome.	*/
	while ((uniform_rv1 = op_dist_uniform (1.0)) == 0.0) {}
	expon_outcome = -expon_mean * (log (uniform_rv1));

	FRET (expon_outcome);
	}


OMSC_EXPORT double
oms_dist_pareto_outcome (double location_parameter, double shape_parameter)
	{
	double		uniform_outcome;
	double		pareto_outcome;

	FIN (oms_dist_pareto_outcome (distribution_ptr));

	/* Generate a uniform random number greater than 0.0.	*/
	while ((uniform_outcome = op_dist_uniform (1.0)) == 0.0) {}

	/* Generate the pareto outcome.	*/
	pareto_outcome  = location_parameter * pow (uniform_outcome, (-1.0 / shape_parameter));

	FRET (pareto_outcome);
	}


OMSC_EXPORT double
oms_dist_smoothed_pareto_outcome (double location_parameter, double shape_parameter)
	{
	double		uniform_outcome;
	double		smoothed_pareto_outcome;
	double		neg_expon_shape_param;

	FIN (oms_dist_smoothed_pareto_outcome (dist_ptr));
	
	/* Generate a uniform random number greater than 0.0.	*/
	while ((uniform_outcome = op_dist_uniform (1.0)) == 0.0) {}

	/* Compute the negative exponential shape parameter.	*/
	neg_expon_shape_param = exp (-1.0 * shape_parameter);

	/* Generate the pareto outcome.	*/
	if (uniform_outcome >= neg_expon_shape_param)
		{
		smoothed_pareto_outcome  = -1.0 * log (uniform_outcome) * location_parameter / shape_parameter;
		}
	else
		{
		smoothed_pareto_outcome = location_parameter * exp (-1.0) * pow (uniform_outcome, (-1.0 / shape_parameter));
		}

	FRET (smoothed_pareto_outcome);
	}


OMSC_EXPORT double
oms_dist_smoothed_pareto_first_outcome (double location_parameter, double shape_parameter)
	{
	double		uniform_outcome;
	double		smoothed_pareto_first_outcome;
	double		V;

	FIN (oms_dist_smoothed_pareto_first_outcome (dist_ptr));
	
	/* Generate a uniform random number greater than 0.0.	*/
	while ((uniform_outcome = op_dist_uniform (1.0)) == 0.0) {}

	V = (1.0 + (shape_parameter - 1.0) * exp (shape_parameter)) * uniform_outcome / shape_parameter;

	/* Generate the pareto outcome.	*/
	if (V >= 1.0)
		{
		smoothed_pareto_first_outcome  = location_parameter * (-1.0) / shape_parameter * 
			log (uniform_outcome * (shape_parameter * V - 1.0) / (shape_parameter * V - uniform_outcome));
		}
	else
		{
		smoothed_pareto_first_outcome = location_parameter * pow (V, 1.0 / (1.0 - shape_parameter));
		}

	FRET (smoothed_pareto_first_outcome);
	}


/***** Internally Callable Procedures *****/

static OmsT_Dist_Handle
oms_dist_mem_alloc ()
	{
	static Boolean			dist_poolmem_created = OPC_FALSE;
	static Pmohandle		dist_poolmem_handle;
	OmsT_Dist_Handle		dist_handle;

	/** Allocates a new distribution handle from a pool mainatined	**/
	/** for this type of allocation.								**/
	FIN (oms_dist_mem_alloc ());

	/* Check if a pool memory has been created for distribution handles.	*/
	if (dist_poolmem_created == OPC_FALSE)
		{
		/* Create a pooled memory type for various distribution handles.	*/
		dist_poolmem_handle = op_prg_pmo_define ("OMS Distribution Handles", sizeof (OmsT_Distribution), 64);
		
		/* Set flag to indicate that a pooled memory has been created.		*/
		dist_poolmem_created = OPC_TRUE;
		}
	
	/* Create a new distribution to store relavent information.		*/
	dist_handle = (OmsT_Dist_Handle) op_prg_pmo_alloc (dist_poolmem_handle);

	/* Initialize the distribution pointer element of this handle.	*/
	dist_handle->distribution_ptr = (Distribution *) OPC_NIL;

	FRET (dist_handle);
	}

static void
oms_dist_outcome_threshold_reached_with_error_msg (OmsT_Dist_Handle dist_handle, char *error_msg)
	{
	Log_Handle 			dist_thresh_log_handle;
	char				final_msg [1024];
	
	/** This function is called when a distribution has reached	**/
	/** a limit on drawing outcomes to be within the called		**/
	/** constraints -- positive or non-negative values.			**/
	FIN (oms_dist_outcome_threshold_reached (dist_handle));

	/* Initialize a simulation log handle.		*/
	dist_thresh_log_handle = op_prg_log_handle_create (OpC_Log_Category_Results, "Distributions", "Results", 100);

	/* If a detailed error message is passed in, add it to the standard error message */
	sprintf (final_msg, 
		"ERROR(S):\n"
		" Unable to draw requested outcome from \"%s\" with \n"
		" arguments %f and %f.\n",
			dist_handle->const_dist_name, dist_handle->dist_info.dist_params.dist_arg0, dist_handle->dist_info.dist_params.dist_arg1);
	
	if (error_msg != OPC_NIL)
		strcat (final_msg, error_msg);
	
	/* Add more details for the log entry */
	strcat (final_msg, 
		"\nPOSSIBLE CAUSE(S):\n"
		" 1. The above distribution with the specified arguments \n"
		"    does not generate positive (>0) or non-negative outcomes. \n"
		" 2. The threshold for the number of attempts to generate the \n"
		"    positive outcomes for this distribution (default = 1024) \n"
		"    has reached. \n"
		"\n"
		"SUGGESTIONS:\n"
		" 1. For some attribute values, the outcome requested is \n"
		"	a positive (>0) number. For example, inter-request time, \n"
		"	packet size etc. For such attributes, specify a different  \n"
		"	distribution/arguments. \n"
		"\n"	
		" 2. Using a simulation attribute (using an .ef file) \n"
		"    set \"Distribution Outcome Loop Limit\" to be \n"
		"    greater than 1024. \n"
		"\n");
		
	op_prg_log_entry_write (dist_thresh_log_handle,
		final_msg);

	/* Terminate the simualtion. */
	op_sim_end ("Simulation terminated by OMS distribution sub-package",
		"Refer to a simulation log  under the \"Distributions\" category",
		"for more details on the cause of this termination.", "");

	FOUT;
	}

