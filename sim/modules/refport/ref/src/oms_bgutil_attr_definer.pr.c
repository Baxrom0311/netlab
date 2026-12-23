/* PROVENANCE: the reference's own process model utilities/oms/oms_bgutil_attr_definer.pr.m, OPNET Modeler 14.5 standard model library,
 * turned into its C form by the reference's own tool in the reference VM on 2026-12-22:
 *   op_mko.exe -type pr -m oms_bgutil_attr_definer -mod_dirs C:\Users\Docker\nlgen_pr
 * (22046 bytes, 611 lines as generated; sha256 3c437ab10a4e055f810e6c42d9481d0d27ae4eae482b585e55a3b63bd2be8318).
 * The installation ships this model as a .pr.m only. Manifest row: model `oms_bgutil_attr_definer` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum; eight
 * models that DO ship a .pr.c were regenerated the same way and each differs from the shipped
 * file in the stamp line only. Not our work. Used under the permission recorded in
 * sim/CONTRACT.md. Changes: this header; CR removed.
 */
/* Process model C form file: oms_bgutil_attr_definer.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char oms_bgutil_attr_definer_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2AFA53 6B2AFA53 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

/* Include files.				*/
#include <opnet.h>
#include <oms_bgutil.h>
#include <oms_data_def.h>
#include <stdlib.h> /* for atof */

/* Special value definitions.	*/
#define		BGUTILC_USE_MICROSIM		-1

/* Function prototypes.			*/
static void					attr_def_bgutil_traf_config_parse (const char* category_name);
static OmsT_Bgutil_Pdf		attr_def_bgutil_pdf_from_name (const char* pdf_name);
static void					attr_definer_bgutil_pdf_details_parse (OmsT_Bgutil_Pdf pdf, List* args_lptr, Boolean pk_size_pdf, 
								double* var_over_mean_sq_ptr, double* variance_ptr, double* min_ptr);

/* End of Header Block */

#if !defined (VOSD_NO_FIN)
#undef	BIN
#undef	BOUT
#define	BIN		FIN_LOCAL_FIELD(_op_last_line_passed) = __LINE__ - _op_block_origin;
#define	BOUT	BIN
#define	BINIT	FIN_LOCAL_FIELD(_op_last_line_passed) = 0; _op_block_origin = __LINE__;
#else
#define	BINIT
#endif /* #if !defined (VOSD_NO_FIN) */



/* State variable definitions */
typedef struct
	{
	/* Internal state tracking for FSM */
	FSM_SYS_STATE
	/* State Variables */
	Objid	                  		my_objid                                        ;	/* Object identifier of the surrounding module.  */
	} oms_bgutil_attr_definer_state;

#define my_objid                		op_sv_ptr->my_objid

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	oms_bgutil_attr_definer_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((oms_bgutil_attr_definer_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void
attr_def_bgutil_traf_config_parse (const char* category_name)
	{
	OmsT_Bgutil_Traf_Config_Info*	bgutil_config_info_ptr;
	Objid							approach_comp_objid;
	Objid							approach_objid;
	Objid							cvg_comp_objid;
	Objid							mixing_comp_objid;
	Objid							mixing_objid;
	Objid							cvg_objid;
	Objid                           congestion_area_comp_objid;
	Objid                           congestion_area_objid;
	Objid                           metrics_comp_objid;
	Objid                           metrics_objid;
	char							pksize_str [128];
	char							intarrival_str [128];
	List*							pdf_strs_lptr;
	
	OmsT_Bgutil_Congestion_Area_Metrics *  tmp_metrics_ptr = OPC_NIL;
    OmsT_Bgutil_Congestion_Area_Def *      tmp_congestion_area_def_ptr =  OPC_NIL;
	
	/** This function parses the information defined under the compound	**/
	/** attributes of the background utilization configuration special	**/
	/** object and places this information into the network-wide		**/
	/** attribute database for the access of network objects that model	**/
	/** background utilization.											**/
	FIN (attr_def_bgutil_traf_config_parse (category_name));

	/* Allocate memory for the data structure that will be filled		*/
	/* while we are parsing the bgutil traffic configuration			*/
	/* information, and placed into the attribute database for the		*/
	/* access of background utilization code.							*/
	bgutil_config_info_ptr = (OmsT_Bgutil_Traf_Config_Info *) op_prg_mem_alloc (sizeof (OmsT_Bgutil_Traf_Config_Info));

	/* Initialize the congestion area info file ptr. */
	bgutil_config_info_ptr->congestion_area_file_hndl = OPC_NIL;

	/* Get handles to three compound attributes that are used to		*/
	/* configure background traffic using this object.					*/
	op_ima_obj_attr_get_str (my_objid, "Packet Size Variability",         128, pksize_str);
	op_ima_obj_attr_get_str (my_objid, "Packet Interarrival Variability", 128, intarrival_str);
	op_ima_obj_attr_get (my_objid, "Traffic Modeling Approach",       &approach_comp_objid);
	op_ima_obj_attr_get (my_objid, "Convergence Detection", 		  &cvg_comp_objid);
	op_ima_obj_attr_get (my_objid, "Flow Mixing Mode", 		          &mixing_comp_objid);
	
	op_ima_obj_attr_get (my_objid, "Traffic Shaping", &(bgutil_config_info_ptr->do_scaling));
	
	/* Parse the flow mixing compound attribute 					*/
	mixing_objid = op_topo_child (mixing_comp_objid, OPC_OBJTYPE_GENERIC, 0);
	op_ima_obj_attr_get (mixing_objid, "IP", &(bgutil_config_info_ptr->ip_flow_mixing_enabled));
	op_ima_obj_attr_get (mixing_objid, "ATM", &(bgutil_config_info_ptr->atm_flow_mixing_enabled));
	op_ima_obj_attr_get (mixing_objid, "Links and CPUs", &(bgutil_config_info_ptr->flow_mixing_enabled));
	
	/* Parse background traffic modeling approach info.					*/
	approach_objid = op_topo_child (approach_comp_objid, OPC_OBJTYPE_GENERIC, 0);
	op_ima_obj_attr_get_int32 (approach_objid, "Analytical Threshold",		&(bgutil_config_info_ptr->long_duration));
	op_ima_obj_attr_get_int32 (approach_objid, "Micro-simulation Interval",	&(bgutil_config_info_ptr->micro_duration));

	/* Parse convergence detection compound attribute 					*/
	cvg_objid = op_topo_child (cvg_comp_objid, OPC_OBJTYPE_GENERIC, 0);
	op_ima_obj_attr_get_dbl (cvg_objid, "Mean Value Tolerance",    &(bgutil_config_info_ptr->mean_tolerance));
	op_ima_obj_attr_get_dbl (cvg_objid, "Std Dev Value Tolerance", &(bgutil_config_info_ptr->std_dev_tolerance));
	op_ima_obj_attr_get_int32 (cvg_objid, "Number of Attempts", &(bgutil_config_info_ptr->cnvg_intvl_incr_limit));
	
	/* Convert the percentages to fractional values */
	bgutil_config_info_ptr->mean_tolerance = bgutil_config_info_ptr->mean_tolerance/100.0;
	
	/* If tolerance of std-dev is -1.0, its value should be the same mean tolerance */
	if (bgutil_config_info_ptr->std_dev_tolerance == -1.0)
		bgutil_config_info_ptr->std_dev_tolerance = bgutil_config_info_ptr->mean_tolerance;
	else
		bgutil_config_info_ptr->std_dev_tolerance = bgutil_config_info_ptr->std_dev_tolerance/100.0;

	/* Check for special value assignments.								*/
	if (bgutil_config_info_ptr->long_duration == BGUTILC_USE_MICROSIM)
		{
		bgutil_config_info_ptr->long_duration = OPC_INT_INFINITY;
		}

	/* Make sure that micro-simulation duration is not longer than long	*/
	/* interval duration. If this is the case, then increase the long	*/
	/* interval upto micro-simulation duration.							*/
	if (bgutil_config_info_ptr->long_duration < bgutil_config_info_ptr->micro_duration)
		{
		bgutil_config_info_ptr->long_duration = bgutil_config_info_ptr->micro_duration;
		}

	/* We are done with bgutil modeling approach. Now start parsing the	*/
	/* information about packet size variability in background traffic.	*/
	/* First decompose the string.										*/
	pdf_strs_lptr = op_prg_str_decomp (pksize_str, "(,)");
	
	/* Obtain the name of the distribution, which should be at the top	*/
	/* of the list.														*/
	strcpy (bgutil_config_info_ptr->pk_pdf_name, (char *) op_prg_list_access (pdf_strs_lptr, 0));

	/* Trim the space character at the end.								*/
	bgutil_config_info_ptr->pk_pdf_name [strlen (bgutil_config_info_ptr->pk_pdf_name) - 1] = '\0';

	/* Also store the packet size PDF as an enumarated type for			*/
	/* quicker comparison.												*/
	bgutil_config_info_ptr->pk_pdf = attr_def_bgutil_pdf_from_name (bgutil_config_info_ptr->pk_pdf_name);

	/* Parse further information based on the distribution used to		*/
	/* model packet size variability.									*/
	attr_definer_bgutil_pdf_details_parse (bgutil_config_info_ptr->pk_pdf, pdf_strs_lptr, OPC_TRUE,
		&bgutil_config_info_ptr->pk_var_over_mean_sq, 
		&bgutil_config_info_ptr->pk_variance,
		&bgutil_config_info_ptr->pk_min);

	/* Clean up the decomposition list to prepare it for parsing the	*/
	/* the interarrival variability information.						*/
	op_prg_list_free (pdf_strs_lptr);
	
	/* Similarly parse background traffic interarrival variability		*/
	/* information.														*/
	pdf_strs_lptr = op_prg_str_decomp (intarrival_str, "(,)");

	/* Obtain the name of the distribution, which should be at the top	*/
	/* of the list.														*/
	strcpy (bgutil_config_info_ptr->ia_pdf_name, (char *) op_prg_list_access (pdf_strs_lptr, 0));
	
	/* Trim the space character at the end.								*/
	bgutil_config_info_ptr->ia_pdf_name [strlen (bgutil_config_info_ptr->ia_pdf_name) - 1] = '\0';

	/* Also store the packet size PDF as an enumarated type for			*/
	/* quicker comparison.												*/
	bgutil_config_info_ptr->ia_pdf = attr_def_bgutil_pdf_from_name (bgutil_config_info_ptr->ia_pdf_name);
	
	/* Parse further information based on the distribution used to		*/
	/* model inter-arrival time variability.							*/
	attr_definer_bgutil_pdf_details_parse (bgutil_config_info_ptr->ia_pdf, pdf_strs_lptr, OPC_FALSE,
		&bgutil_config_info_ptr->ia_var_over_mean_sq, 
		&bgutil_config_info_ptr->ia_variance,
		&bgutil_config_info_ptr->ia_min);

	
	/* Obtain the congestion area definition attributes. */
	op_ima_obj_attr_get (my_objid, "Congestion Areas", &congestion_area_comp_objid);
	congestion_area_objid = op_topo_child (congestion_area_comp_objid, OPC_OBJTYPE_GENERIC, 0);

	/* Allocate memory for the congestion area definition pointer. */
	bgutil_config_info_ptr->congestion_area_def_ptr = (OmsT_Bgutil_Congestion_Area_Def *) 
		op_prg_mem_alloc (sizeof (OmsT_Bgutil_Congestion_Area_Def));

	/* Cache the congestion_area_definition pointer. */
	tmp_congestion_area_def_ptr = bgutil_config_info_ptr->congestion_area_def_ptr;
	
	/* Obtain the congestion area status flag. */
	op_ima_obj_attr_get (congestion_area_objid, "Congestion Area Analysis", 
		&(bgutil_config_info_ptr->congestion_areas_enabled));

	/* Obtain the OT reports bucket duration. */
   	op_ima_obj_attr_get_dbl (congestion_area_objid, "Congestion Report Sample Duration",
	  	&(tmp_congestion_area_def_ptr->report_time_bucket));
	
    /* Obtain the threshold metrics objid */
	op_ima_obj_attr_get (congestion_area_objid, "Congestion Thresholds", &metrics_comp_objid);
    metrics_objid = op_topo_child (metrics_comp_objid, OPC_OBJTYPE_GENERIC, 0);
	
	/* Obtain the threshold mode. */
    op_ima_obj_attr_get (metrics_objid, "Threshold Mode",  &(tmp_congestion_area_def_ptr->match_all));
	
	/* Allocate memory for the congestion area metrics pointer. */
	tmp_congestion_area_def_ptr->metrics_ptr = ( OmsT_Bgutil_Congestion_Area_Metrics *) 
		op_prg_mem_alloc (sizeof ( OmsT_Bgutil_Congestion_Area_Metrics));

	/* Cache the metrics pointer. */
	tmp_metrics_ptr = tmp_congestion_area_def_ptr->metrics_ptr;

	/* Get the utilization threshold. */
    op_ima_obj_attr_get_dbl (metrics_objid, "Utilization",  &(tmp_metrics_ptr->utilization));
    if (tmp_metrics_ptr->utilization > 0.0)
		tmp_metrics_ptr->utilization *= 0.01;

	/* Get the number of flows threshold. */
    op_ima_obj_attr_get_int32 (metrics_objid, "Number of Flows",  &(tmp_metrics_ptr->num_flows));

    if (tmp_congestion_area_def_ptr->match_all == OPC_FALSE)
		{
		/* The "Not Used" values should be infinity rather than  -1.0 */
	  	/* because the "Match Any" metric mode is selected. Adjust.   */

        if (tmp_metrics_ptr->utilization < 0.0)
			tmp_metrics_ptr->utilization = OPC_DBL_INFINITY;	
	
	    if (tmp_metrics_ptr->num_flows < 0)
			tmp_metrics_ptr->num_flows = OPC_INT_INFINITY;
		}
	
	/* Finally place the collected information into network-wide 		*/
	/* attribute database. Since we are going to make only one entry	*/
	/* for bgutil, we don't need a specific, unique entry name. Hence	*/
	/* we can also use the category name, as our entry name.			*/
	oms_data_def_entry_insert (category_name, category_name, bgutil_config_info_ptr);

	/* Free the memory occupied by the temporary parsing list and its	*/
	/* elements.														*/
	op_prg_list_free (pdf_strs_lptr);
	op_prg_mem_free  (pdf_strs_lptr);
	
	FOUT;
	}

static OmsT_Bgutil_Pdf
attr_def_bgutil_pdf_from_name (const char* pdf_name)
	{

	/** This fucntion coverts the given PDF name into an enumerated		**/
	/** type value, which is used in the rest of computations for		**/
	/** efficiency purposes.											**/
	FIN (attr_def_bgutil_pdf_from_name (pdf_name));

	/* Use string comparison to determine the PDF index of given PDF 	*/
	/* name. As a heuristic approach, start with most commonly used		*/
	/* PDFs.															*/
	if (strcmp (pdf_name, "exponential") == 0)
		{
		FRET (OmsC_Bgutil_Exponential);
		}
	else if (strcmp (pdf_name, "pareto") == 0)
		{
		FRET (OmsC_Bgutil_Pareto);
		}
	else if (strcmp (pdf_name, "normal") == 0)
		{
		FRET (OmsC_Bgutil_Normal);
		}
	else if (strcmp (pdf_name, "uniform") == 0)
		{
		FRET (OmsC_Bgutil_Uniform);
		}
	else if (strcmp (pdf_name, "constant") == 0)
		{
		FRET (OmsC_Bgutil_Constant);
		}

	/* If no match is found, return unknown PDF.						*/	
	FRET (OmsC_Bgutil_Unknown);
	}

static void
attr_definer_bgutil_pdf_details_parse (OmsT_Bgutil_Pdf pdf, List* args_lptr, Boolean pk_size_pdf,
	double* var_over_mean_sq_ptr, double* variance_ptr, double* min_ptr)
	{
	/** This function parses the details of modeling the variability in	**/
	/** bgutil packet sizes or interarrival times. While doing that it	**/
	/** uses the PDF information in determining which further			**/
	/** information is necessary for the requested variability type.	**/
	FIN (attr_definer_bgutil_pdf_details_parse (pdf, args_lptr, pk_size_pdf, var_over_mean_sq_ptr, variance_ptr, min_ptr));

	/* Initialize the parameter fields of the bgutil info data			*/
	/* structure.														*/
	*var_over_mean_sq_ptr = -1.0;
	*variance_ptr = -1.0;
	*min_ptr = -1.0;

	/* Update these fields based on the distribution.					*/
	switch (pdf)
		{
         case OmsC_Bgutil_Constant:
			{
			/* For constant PDF, the variance, hence the variance over	*/
			/* mean ratio are always zero.								*/
			*var_over_mean_sq_ptr = 0.0;
			*variance_ptr = 0.0;
			break;
			}

		case OmsC_Bgutil_Exponential:
			{
			/* For exponential distribution, variance is equal to		*/
			/* square of the mean.										*/
			*var_over_mean_sq_ptr = 1.0;
			break;
			}

		case OmsC_Bgutil_Normal:
			{
			/* For normal distribution, variance is provided by the user */
			/* as the second parameter of the distribution. The value is */
			/* stored as the third element in the decomposition list.	 */
			*variance_ptr = atof ((char *) op_prg_list_access (args_lptr, 2));

			/* In case of packet size PDF handling, convert the	variance  */
			/* of the packet size from bytes into bits. The variance has  */
			/* a square dependence on the scale, therefore the conversion */
			/* factor is 64.                                              */
			if (pk_size_pdf == OPC_TRUE)
				{
				*variance_ptr *= 64.0;
				}
			
			*min_ptr = *variance_ptr;
 			
			break;
			}
        
	    case OmsC_Bgutil_Pareto:
			{
			/* For Pareto distribution, the location parameter will be	*/
			/* computed using the shape parameter and the mean. Read    */
			/* in the shape parameter from the second argument provided */
			/* by the user and store the value as the third element in  */  
			/* the decomposition list.		     		            	*/
			*variance_ptr = atof ((char *) op_prg_list_access (args_lptr, 2));
			*min_ptr = *variance_ptr;
			
			/* In case of packet size PDF no conversion is needed since */
			/* the change of units from bytes to bits does not affect   */ 
			/* the shape parameter.                                     */ 
			
			break;
			}
			
		case OmsC_Bgutil_Uniform:
			{
			/* For uniform distribution, the variance can be computed  */
			/* using minimum and mean values. Hence, read the minimum  */ 
			/* packet size provided by the user and stored as the      */
			/* second element in the decomposition list.			   */
			*min_ptr = atof ((char *) op_prg_list_access (args_lptr, 1));

			/* In case of packet size PDF handling, convert the	minimum	*/
			/* packet size from bytes into bits.						*/
			if (pk_size_pdf == OPC_TRUE)
				{
				*min_ptr *= 8.0;
				}

			*variance_ptr = *min_ptr;
			
			break;
			}
			
		case OmsC_Bgutil_Unknown:
			{
			/* Unknown distribution. Disable the variability using		*/
			/* constant packet size.									*/
			*var_over_mean_sq_ptr = 0.0;
			*variance_ptr = 0.0;
			break;
			}
			
		default:
			{
			break;
			}
		}

	FOUT;
	}

/* End of Function Block */

/* Undefine optional tracing in FIN/FOUT/FRET */
/* The FSM has its own tracing code and the other */
/* functions should not have any tracing.		  */
#undef FIN_TRACING
#define FIN_TRACING

#undef FOUTRET_TRACING
#define FOUTRET_TRACING

#if defined (__cplusplus)
extern "C" {
#endif
	void oms_bgutil_attr_definer (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_oms_bgutil_attr_definer_init (int * init_block_ptr);
	void _op_oms_bgutil_attr_definer_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_oms_bgutil_attr_definer_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_oms_bgutil_attr_definer_alloc (VosT_Obtype, int);
	void _op_oms_bgutil_attr_definer_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
oms_bgutil_attr_definer (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (oms_bgutil_attr_definer ());

		{


		FSM_ENTER_NO_VARS ("oms_bgutil_attr_definer")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (parse) enter executives **/
			FSM_STATE_ENTER_UNFORCED_NOLABEL (0, "parse", "oms_bgutil_attr_definer [parse enter execs]")
				FSM_PROFILE_SECTION_IN ("oms_bgutil_attr_definer [parse enter execs]", state0_enter_exec)
				{
				/* Obtain commonly used identification information and store them into the 			*/
				/* corresponding state variable.													*/ 
				my_objid = op_id_self ();
				
				/* Parse the compound attribute IP Compression Info, fill the data structures and	*/
				/* register them into network-wide attribute database.								*/
				/* Parse the background traffic configuration attributes, fill the data structure	*/
				/* with the collected information and make it available for the access of			*/
				/* background utilization code.														*/ 
				attr_def_bgutil_traf_config_parse ("Bgutil Traffic Config");
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (1,"oms_bgutil_attr_definer")


			/** state (parse) exit executives **/
			FSM_STATE_EXIT_UNFORCED (0, "parse", "oms_bgutil_attr_definer [parse exit execs]")


			/** state (parse) transition processing **/
			FSM_TRANSIT_MISSING ("parse")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"oms_bgutil_attr_definer")
		}
	}




void
_op_oms_bgutil_attr_definer_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_oms_bgutil_attr_definer_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_oms_bgutil_attr_definer_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_oms_bgutil_attr_definer_svar function. */
#undef my_objid

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_oms_bgutil_attr_definer_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_oms_bgutil_attr_definer_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (oms_bgutil_attr_definer)",
		sizeof (oms_bgutil_attr_definer_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_oms_bgutil_attr_definer_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	oms_bgutil_attr_definer_state * ptr;
	FIN_MT (_op_oms_bgutil_attr_definer_alloc (obtype))

	ptr = (oms_bgutil_attr_definer_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "oms_bgutil_attr_definer [parse enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_oms_bgutil_attr_definer_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	oms_bgutil_attr_definer_state		*prs_ptr;

	FIN_MT (_op_oms_bgutil_attr_definer_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (oms_bgutil_attr_definer_state *)gen_ptr;

	if (strcmp ("my_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_objid);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

