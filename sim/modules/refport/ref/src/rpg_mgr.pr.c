/* PROVENANCE: the reference's own process model traf_gen/rpg_mgr.pr.m, OPNET Modeler 14.5
 * standard model library, turned into its C form by the reference's own tool in the reference VM on 2026-12-22:
 *   op_mko.exe -type pr -m rpg_mgr -mod_dirs C:\Users\Docker\nlgen_pr
 * (77988 bytes, 1732 lines as generated; sha256 478db559e5aef9ed2395bf18653cdc4dfef1fc7eb76e18c6f731a32b1ffb7d5e).
 * The installation ships this model as a .pr.m only. Manifest row: model `rpg_mgr` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum; eight
 * models that DO ship a .pr.c were regenerated the same way and each differs from the shipped
 * file in the stamp line only. Not our work. Used under the permission recorded in
 * sim/CONTRACT.md. Changes: this header; CR removed.
 */
/* Process model C form file: rpg_mgr.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char rpg_mgr_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2AFA4A 6B2AFA4A 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

/* Include files.					*/
#include <math.h>
#include <oms_dist_support.h>
#include <ip_addr_v4.h>
#include <rpg.h>

/* Interrupt code constants.		*/
#define		RPGC_FLOW_START	    0

/* State transition definitions.	*/
#define		Sup_FRP				type & RpgC_Sup_FRP_Bit

#define		ON_OFF				type & (RpgC_PowON_Bit | RpgC_PowOFF_Bit)

#define		SHOT_NOISE	    	type & RpgC_FSNDP_Bit

#define		FLOW_START			(((op_intrpt_type () == OPC_INTRPT_SELF)    && (op_intrpt_code () == RPGC_FLOW_START)) || \
								 ((op_intrpt_type () == OPC_INTRPT_PROCESS) && (op_intrpt_code () < 0)))

#define		FLOW_END			 ((op_intrpt_type () == OPC_INTRPT_PROCESS) && (op_intrpt_code () >= 0))

/* Function Prototypes. 			*/
static void						rpg_stat_var_init (void);
static void						rpg_sup_FRP_parameters_compute (double average_arrival_rate, double hurst_parameter, double fractal_onset_time_scale, 
										int *num_sources_ptr, double *location_parameter_ptr, double *shape_parameter_ptr);
static void						rpg_powOn_powOff_parameters_compute (double average_arrival_rate, double hurst_parameter, double fractal_onset_time_scale, double source_activity_ratio,
										int *num_sources_ptr, double *rate_parameter_ptr, double *location_parameter_ptr, double *shape_parameter_ptr);
static void						rpg_expOn_powOff_parameters_compute (double average_arrival_rate, double hurst_parameter, double fractal_onset_time_scale, double source_activity_ratio, double peak_to_mean_ratio,
										int *num_sources_ptr, double *rate_parameter_ptr, double *location_parameter_ptr, double *shape_parameter_ptr, double *exp_mean_ptr);
static void						rpg_powOn_expOff_parameters_compute (double average_arrival_rate, double hurst_parameter, double fractal_onset_time_scale, double source_activity_ratio, double peak_to_mean_ratio,
										int *num_sources_ptr, double *rate_parameter_ptr, double *location_parameter_ptr, double *shape_parameter_ptr, double *exp_mean_ptr);
static void						rpg_fractal_flow_duration_parameters_compute (double average_arrival_rate, double hurst_parameter, double average_flow_duration, RpgT_Process_Type type,
										double *fractal_onset_time_scale_ptr, double *location_parameter_ptr, double *shape_parameter_ptr, double *exp_rate_ptr);
static void						rpg_F_FSNDP_input_process_parameters_compute (double average_arrival_rate, double hurst_parameter, double fractal_onset_time_scale, double average_flow_duration, RpgT_Process_Type type,
										int *num_sources_ptr, double *location_parameter_ptr, double *shape_parameter_ptr, double *exp_rate_ptr);
static RpgT_Destination_Array*	rpg_destination_records_array_build (RpgT_Process_Type type, RpgT_Operation_Mode mode, OmsT_Aa_Address_Handle aa_addr_hndl, Objid my_subnet_objid);
static void						rpg_weights_normalize (RpgT_Destination_Array* dest_table_ptr);
static unsigned int				rpg_destination_address_obtain (Objid dest_name_comp_objid, RpgT_Operation_Mode mode, OmsT_Aa_Address_Handle aa_addr_hndl, Objid my_subnet_objid);
static unsigned int				rpg_ip_address_from_node_id (Objid node_objid);
static unsigned int				rpg_mac_address_from_node_id (Objid node_objid);
static void						rpg_mgr_warn (char* msg0, char* msg1, char* msg2);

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
	RpgT_Process_State*	    		process_state_ptr                               ;	/* Data structure that contains the information that  */
	                        		                                                	/* is passed to the source child process during       */
	                        		                                                	/* invokation.                                        */
	OmsT_Dist_Handle	       		in_proc_dist_ptr                                ;	/* The PDF of flow arrivals when H-FSNDPs are used  */
	                        		                                                	/* as the traffic sources.                          */
	OmsT_Dist_Handle	       		filter_height_dist_ptr                          ;	/* The PDF for filter heights when Shot-Noise         */
	                        		                                                	/* processes (FSNDPs) are used. A filter height       */
	                        		                                                	/* defines the packet generation rate within a flow.  */
	List*	                  		flow_child_prh_lptr                             ;	/* Dynamic list of rpg_flow child process handles.  */
	List*	                  		idle_child_index_lptr                           ;	/* Dynamic list of rpg_flow child process handles   */
	                        		                                                	/* that are currently idling, i.e. not modeling a   */
	                        		                                                	/* flow. This lits is used to recycle the rpg_flow  */
	                        		                                                	/* processes from one flow to another.              */
	Stathandle	             		flow_arrival_hndl                               ;	/* Statictic handle for total flow arrival rate.  */
	RpgT_Dispatch_Info*	    		dispatch_info_ptr                               ;	/* Handle to the memory bloack shared with parent process model.  */
	Objid	                  		traffic_gen_params_objid                        ;	/* Object ID of the "RPG Traffic Generation Parameters"  */
	                        		                                                	/* compound attribute row (child), which this model is   */
	                        		                                                	/* responsible to manage and model.                 */
	} rpg_mgr_state;

#define process_state_ptr       		op_sv_ptr->process_state_ptr
#define in_proc_dist_ptr        		op_sv_ptr->in_proc_dist_ptr
#define filter_height_dist_ptr  		op_sv_ptr->filter_height_dist_ptr
#define flow_child_prh_lptr     		op_sv_ptr->flow_child_prh_lptr
#define idle_child_index_lptr   		op_sv_ptr->idle_child_index_lptr
#define flow_arrival_hndl       		op_sv_ptr->flow_arrival_hndl
#define dispatch_info_ptr       		op_sv_ptr->dispatch_info_ptr
#define traffic_gen_params_objid		op_sv_ptr->traffic_gen_params_objid

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	rpg_mgr_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((rpg_mgr_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void
rpg_stat_var_init (void)
	{
	/** This function initializes the state variables of the		**/
	/** process model and registers its statistics.					**/
	FIN (rpg_stat_var_init());

	/* Initialize each state variable.								*/
	process_state_ptr      = OPC_NIL;
	in_proc_dist_ptr       = OPC_NIL;
	filter_height_dist_ptr = OPC_NIL;
	flow_child_prh_lptr    = OPC_NIL;
	idle_child_index_lptr  = OPC_NIL;

	/* Register the statistics.										*/
	flow_arrival_hndl = op_stat_reg ("RPG.Flow Arrival Rate (flows/sec)", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	FOUT;
	}

static void				
rpg_sup_FRP_parameters_compute (double average_arrival_rate, double hurst_parameter, double fractal_onset_time_scale, 
                                int *num_sources_ptr, double *location_parameter_ptr, double *shape_parameter_ptr)
	{
	double	new_location_parameter, new_fractal_onset_time_scale;
	double	shape, num_sources;
	double	temp_value1, temp_value2;
	char	trace_str [1024];
	char 	warning_msg [256];
	
	/** This function computes the three parameters, namely shape	**/
	/** parameter, location parameter and number of sources (gamma,	**/
	/** A and M), of a Sup-FRP process based on the values of its	**/
	/** input parameters, namely average arrival rate, Hurst		**/
	/** parameter and fractal onset time scale(lambda, H and T). 	**/
	/** Following the computations, M is rounded to the closest 	**/
	/** integer since it represents the number of independent 		**/
	/** sources. To reduce the effects of this approximation, also	**/
	/** the computed value of the location parameter is adjusted	**/
	/** with the new M value.										**/
	FIN (rpg_sup_FRP_parameters_compute (average_arrival_rate, hurst_parameter, fractal_onset_time_scale, num_sources_ptr, location_parameter_ptr, shape_parameter_ptr));

	/* Compute the shape parameter by using the Hurst parameter.	*/
	*shape_parameter_ptr = 3.0 - 2.0 * hurst_parameter;

	/* Store the shape parameter in a local variable since it will	*/
	/* be frequently used in the following computations.			*/
	shape = *shape_parameter_ptr;

	/* Next compute the location parameter (A). The computation is	*/
	/* sub-divided into parts to increase its readibility.			*/
	temp_value1 =  2.0 * pow (shape, 2.0) * (shape - 1.0) * (exp (shape));
	temp_value1 *= 1 / ((2.0 - shape) * (3.0 - shape));
	temp_value2 =  1.0 + (shape - 1.0) * exp (shape);
	temp_value1 *= pow (temp_value2, -2.0);
	*location_parameter_ptr = pow(temp_value1, 1.0 / (2.0 - shape)) * fractal_onset_time_scale;

	/* Finally compute the number of sources (M).					*/
	num_sources = average_arrival_rate * (1.0 + 1.0 / ((shape - 1.0) * exp (shape))) * (*location_parameter_ptr) / shape;

	/* Round the M value to the closest integer.					*/
	*num_sources_ptr = (int) (num_sources + 0.5);

	/* Make sure that we did not end up with zero sources.			*/	
	if (*num_sources_ptr == 0 ) 
		op_sim_end ("Number of sources (M) is zero! Try a different combination of input.", "", "", "");

	/* Also generate a warning if the number of sources are too		*/
	/* high.														*/
	else if (*num_sources_ptr >= OPC_INT_INFINITY)
		{
		sprintf (warning_msg, "parameters, is too high: %d", OPC_INT_INFINITY);
		rpg_mgr_warn ("The number of independent Sup-FRP sources, computed based on input", warning_msg,
				      "This will cause significant slow down in simulation performance");
		
		/* Adjust the source count to the highest allowed value.	*/
		*num_sources_ptr = OPC_INT_INFINITY;
		}

	/* Since M was rounded off, adjust the location parameter (A)	*/
	/* so that the avg_arrival_rate stays intact.					*/
	new_location_parameter =  (*num_sources_ptr) * shape;
	new_location_parameter /= (1.0 + 1.0 / ((shape - 1.0) * exp (shape))) * average_arrival_rate;
	
	/* Compute the new fractal onset time scale with the new		*/
	/* location parameter. This will be different from the input	*/
	/* value.														*/
	new_fractal_onset_time_scale = pow (temp_value1, -1.0 / (2.0 - shape)) * new_location_parameter;
	
	/* Display the input parameters and computed output parameters,	*/
	/* if the relevant ODB trace is enabled.						*/
	if (op_prg_odb_ltrace_active ("rpg") == OPC_TRUE)
		{
		sprintf (trace_str,
				"Sup-FRP Parameters:\n"
				"Average Arrival Rate          = %lf (packets/sec)\n"
				"Hurst Parameter               = %lf\n"
				"Fractal Onset Time Scale      = %lf (org), %lf (adjust) (secs)\n"
				"Shape Parameter               = %lf\n"
				"Location Parameter            = %lf (org), %lf (adjust)\n"
				"Num Sources (M)               = %d\n",
				average_arrival_rate, hurst_parameter, fractal_onset_time_scale, new_fractal_onset_time_scale,
				*shape_parameter_ptr, (*location_parameter_ptr), new_location_parameter, (*num_sources_ptr));
		op_prg_odb_print_major (trace_str, OPC_NIL);
		}

	/* Load the adjusted location parameter to be used by the		*/
	/* sources during packet generation.							*/  
	*location_parameter_ptr = new_location_parameter;

	FOUT;
	}

static void
rpg_powOn_powOff_parameters_compute (double average_arrival_rate, double hurst_parameter, double fractal_onset_time_scale, double source_activity_ratio,
									 int *num_sources_ptr, double *rate_parameter_ptr, double *location_parameter_ptr, double *shape_parameter_ptr)
	{
	double		num_sources, shape;
	double		temp_value;
	char		trace_str [1024];
	char		warning_msg [128];

	/** This function computes the four parameters, namely shape	**/
	/** parameter, location parameter, rate parameter and number of	**/
	/** sources (gamma, A, R and M), of a  PowON-PowOFF Fractal		**/
	/** Point Process (FPP) based on the values of its input 		**/
	/** parameters, namely average arrival rate, Hurst parameter, 	**/
	/** fractal onset time scale and source activity ratio (lambda,	**/
	/** H, T and SAR). Please note that, after initial computation,	**/
	/** the value of M is rounded to the closest integer since it	**/
	/** represents the number of independent resources.				**/
	FIN (rpg_powOn_powOff_parameters_compute (average_arrival_rate, hurst_parameter, fractal_onset_time_scale, source_activity_ratio,
										 	  num_sources_ptr, rate_parameter_ptr, location_parameter_ptr, shape_parameter_ptr));

	/* Compute the shape parameter by using the Hurst parameter.	*/
	*shape_parameter_ptr = 3.0 - 2.0 * hurst_parameter;

	/* Compute the number of sources (M) by using the source		*/
	/* activity ratio value.										*/
	num_sources = log (100.0 / (100.0 - source_activity_ratio)) / log (2.0);

	/* Round the M value to the closest integer.					*/
	*num_sources_ptr = (int) (num_sources + 0.5);

	/* Make sure that we did not end up with zero sources.			*/	
	if (*num_sources_ptr == 0 ) 
		op_sim_end ("Number of ON-OFF sources (M) is zero! Try a different combination of input.", "", "", "");

	/* Also generate a warning if the number of sources are too		*/
	/* high.														*/
	else if (*num_sources_ptr >= OPC_INT_INFINITY)
		{
		sprintf (warning_msg, "parameters, is too high: %d", OPC_INT_INFINITY);
		rpg_mgr_warn ("The number of independent PowON-PowOFF sources, computed based on input", warning_msg,
				      "This will cause significant slow down in simulation performance");
		
		/* Adjust the source count to the highest allowed value.	*/
		*num_sources_ptr = OPC_INT_INFINITY;
		}

	/* Compute the rate parameter by using M and average arrival	*/
	/* rate.														*/
	*rate_parameter_ptr = 2.0 * average_arrival_rate / (*num_sources_ptr);

	/* Finally, compute the value of the location parameter. Store	*/
	/* the value of the shape parameter in local variable since it	*/
	/* is heavily used in the computation.							*/
	shape = *shape_parameter_ptr;
	temp_value = (2.0 - shape) * (3.0 - shape) * (1.0 + (shape - 1.0) * exp (shape));
	*location_parameter_ptr = pow (fractal_onset_time_scale, 2.0 - shape) * (*rate_parameter_ptr) * shape / temp_value;
	*location_parameter_ptr = pow (*location_parameter_ptr, 1.0 / (1.0 - shape));

	/* Display the input parameters and computed output parameters,	*/
	/* if "rpg" trace is active.									*/
	if (op_prg_odb_ltrace_active ("rpg") == OPC_TRUE)
		{
		sprintf (trace_str,
				"PowON-PowOFF Parameters:\n"
				"Average Arrival Rate          = %lf (packets/sec)\n"
				"Hurst Parameter               = %lf\n"
				"Fractal Onset Time Scale      = %lf (secs)\n"
				"Source Activity Ratio         = %lf %% (org), %lf %% (adjust)\n"
				"Shape Parameter               = %lf\n"
				"Location Parameter            = %lf\n"
				"Rate Parameter                = %lf (packets/sec)\n"
				"Num Sources (M)               = %d\n",
    			average_arrival_rate, hurst_parameter, fractal_onset_time_scale,
				source_activity_ratio, 100.0 * (1.0 - pow (0.5, *num_sources_ptr)), *shape_parameter_ptr,
				*location_parameter_ptr, *rate_parameter_ptr, *num_sources_ptr);
		op_prg_odb_print_major (trace_str, OPC_NIL);
		}

	FOUT;
	}

static void
rpg_expOn_powOff_parameters_compute (double average_arrival_rate, double hurst_parameter, double fractal_onset_time_scale, double source_activity_ratio, double peak_to_mean_ratio,
									 int *num_sources_ptr, double *rate_parameter_ptr, double *location_parameter_ptr, double *shape_parameter_ptr, double *exp_mean_ptr)
	{
	double		num_sources;
	double		shape;
	double		k1, k2, k3;
	double		new_source_activity_ratio;
	char		trace_str [1024];
	char		warning_msg [128];

	/** This function computes the five parameters, namely shape	**/
	/** parameter, location parameter, rate parameter, exponential	**/
	/** mean and number of sources (gamma, A, R, exp-mean and M),	**/
	/** of a  ExpON-PowOFF Fractal Point Process (FPP) based on the	**/
	/** values of its input parameters, namely average arrival		**/
	/** rate, Hurst parameter, fractal onset time scale, source		**/
	/** activity ratio and peak-to-mean ratio (lambda, H, T, SAR	**/
	/** and PtMR).	Please note that, after initial computation,	**/
	/** the value of M is rounded to the closest integer since it	**/
	/** represents the number of independent resources.				**/
	FIN (rpg_expOn_powOff_parameters_compute (average_arrival_rate, hurst_parameter, fractal_onset_time_scale, source_activity_ratio, peak_to_mean_ratio,
											  num_sources_ptr, rate_parameter_ptr, location_parameter_ptr, shape_parameter_ptr, exp_mean_ptr));

	/* Compute the shape parameter by using the Hurst parameter.	*/
	*shape_parameter_ptr = 3.0 - 2.0 * hurst_parameter;

	/* Store the value of the shape parameter into a local			*/
	/* variable for simplicity.										*/
	shape = *shape_parameter_ptr;

	/* Compute the number of sources (M) by using the traffic 		*/
	/* activity ration and the peak-to-mean ratio.					*/
	num_sources  = log (1.0 - source_activity_ratio / 100.0) / log (1.0 - 1.0 / peak_to_mean_ratio);

	/* Round the M value to the closest integer.					*/
	*num_sources_ptr = (int) (num_sources + 0.5);

	/* Make sure that we did not end up with zero sources.			*/	
	if (*num_sources_ptr == 0 ) 
		op_sim_end ("Number of ON-OFF sources (M) is zero! Try a different combination of input.", "", "", "");

	/* Also generate a warning if the number of sources are too		*/
	/* high.														*/
	else if (*num_sources_ptr >= OPC_INT_INFINITY)
		{
		sprintf (warning_msg, "parameters, is too high: %d", OPC_INT_INFINITY);
		rpg_mgr_warn ("The number of independent ExpON-PowOFF sources, computed based on input", warning_msg,
				      "This will cause significant slow down in simulation performance");
		
		/* Adjust the source count to the highest allowed value.	*/
		*num_sources_ptr = OPC_INT_INFINITY;
		}
	
	/* Compute the new source activity ratio with the adjusted		*/
	/* value of M.													*/
	new_source_activity_ratio = 100.0 * (1.0 - pow (1.0 - 1.0 / peak_to_mean_ratio, *num_sources_ptr));

	/* Compute the value of the rate parameter (R) by using M,		*/
	/* average arrival rate and peak-to-mean ratio.					*/
	*rate_parameter_ptr = (average_arrival_rate * peak_to_mean_ratio) / (*num_sources_ptr);

	/* Compute the coefficient of the location parameter for 		*/
	/* power-law OFF period.										*/
	k1 = (1.0 + 1.0 / ((shape - 1.0) * exp (shape))) / shape;

	/* Compute the coefficient that defines the ratio between the	*/
	/* location parameter and the exponential mean (i.e. 			*/
	/* A = k2 * exp_mean).											*/
	k2 = (peak_to_mean_ratio - 1.0) / k1;

	/* Compute the value of the exponential mean by using the rate	*/
	/* parameter and fractal onset time scale. First compute a		*/
	/* temporary coefficient value (k3) sub-divide this complex		*/
	/* formula into steps.											*/
	k3 =  exp (shape) * (3.0 - shape) * (2.0 - shape) * (shape - 1.0) / (2.0 * (*rate_parameter_ptr));
	*exp_mean_ptr = k3 * pow (peak_to_mean_ratio, 2.0) / (pow (fractal_onset_time_scale, 2.0 - shape) * pow (k2, shape));
	*exp_mean_ptr = pow (*exp_mean_ptr, 1 / (shape - 1.0));

	/* Since we know the exponential mean value now, we can also	*/
	/* compute the location parameter.								*/
	*location_parameter_ptr = k2 * (*exp_mean_ptr);

	/* Display the input parameters and computed output parameters,	*/
	/* if "rpg" trace is active.									*/
	if (op_prg_odb_ltrace_active ("rpg") == OPC_TRUE)
		{
		sprintf (trace_str,
				"ExpON-PowOFF Parameters:\n"
				"Average Arrival Rate          = %lf (packets/sec)\n"
				"Hurst Parameter               = %lf\n"
				"Fractal Onset Time Scale      = %lf (secs)\n"
				"Source Activity Ratio         = %lf %% (org), %lf %% (adjust)\n"
				"Peak-to-Mean Ratio            = %lf\n"
				"Shape Parameter               = %lf\n"
				"Location Parameter            = %lf\n"
				"Rate Parameter                = %lf (packets/sec)\n"
				"Average ON Duration           = %lf (secs)\n"
				"Num Sources (M)               = %d\n",
				average_arrival_rate, hurst_parameter, fractal_onset_time_scale, source_activity_ratio,
				new_source_activity_ratio, peak_to_mean_ratio, *shape_parameter_ptr, *location_parameter_ptr,
				*rate_parameter_ptr, *exp_mean_ptr, *num_sources_ptr);
		op_prg_odb_print_major (trace_str, OPC_NIL);
		}
		
	/* All the parameters we need have been computed. Terminate the	*/
	/* function.													*/
	FOUT;
	}

static void
rpg_powOn_expOff_parameters_compute (double average_arrival_rate, double hurst_parameter, double fractal_onset_time_scale, double source_activity_ratio, double peak_to_mean_ratio,
									 int *num_sources_ptr, double *rate_parameter_ptr, double *location_parameter_ptr, double *shape_parameter_ptr, double *exp_mean_ptr)
	{
	double		num_sources;
	double		shape;
	double		k1, k2, k3;
	double		new_source_activity_ratio;
	char		trace_str [1024];
	char		warning_msg [128];

	/** This function computes the five parameters, namely shape	**/
	/** parameter, location parameter, rate parameter, exponential	**/
	/** mean and number of sources (gamma, A, R, exp-mean and M),	**/
	/** of a  PowON-ExpOFF Fractal Point Process (FPP) based on the	**/
	/** values of its input parameters, namely average arrival		**/
	/** rate, Hurst parameter, fractal onset time scale, source		**/
	/** activity ratio and peak-to-mean ratio (lambda, H, T, SAR	**/
	/** and PtMR). Please note that, after initial computation, the	**/
	/** value of M is rounded to the closest integer since it		**/
	/** represents the number of independent resources.				**/
	FIN (rpg_expOn_powOff_parameters_compute (average_arrival_rate, hurst_parameter, fractal_onset_time_scale, source_activity_ratio, peak_to_mean_ratio,
											  num_sources_ptr, rate_parameter_ptr, location_parameter_ptr, shape_parameter_ptr, exp_mean_ptr));

	/* Compute the shape parameter by using the Hurst parameter.	*/
	*shape_parameter_ptr = 3.0 - 2.0 * hurst_parameter;

	/* Store the value of the shape parameter into a local			*/
	/* variable for simplicity.										*/
	shape = *shape_parameter_ptr;

	/* Compute the number of sources (M) by using the traffic 		*/
	/* activity ration and the peak-to-mean ratio.					*/
	num_sources  = log (1.0 - source_activity_ratio / 100.0) / log (1.0 - 1.0 / peak_to_mean_ratio);

	/* Round the M value to the closest integer.					*/
	*num_sources_ptr = (int) (num_sources + 0.5);

	/* Make sure that we did not end up with zero sources.			*/	
	if (*num_sources_ptr == 0 ) 
		op_sim_end ("Number of ON-OFF sources (M) is zero! Try a different combination of input.", "", "", "");

	/* Also generate a warning if the number of sources are too		*/
	/* high.														*/
	else if (*num_sources_ptr >= OPC_INT_INFINITY)
		{
		sprintf (warning_msg, "parameters, is too high: %d", OPC_INT_INFINITY);
		rpg_mgr_warn ("The number of independent PowON-ExpOFF sources, computed based on input", warning_msg,
				      "This will cause significant slow down in simulation performance");
		
		/* Adjust the source count to the highest allowed value.	*/
		*num_sources_ptr = OPC_INT_INFINITY;
		}
	
	/* Compute the new source activity ratio with the adjusted		*/
	/* value of M.													*/
	new_source_activity_ratio = 100.0 * (1.0 - pow (1.0 - 1.0 / peak_to_mean_ratio, *num_sources_ptr));

	/* Compute the value of the rate parameter (R) by using M,		*/
	/* average arrival rate and peak-to-mean ratio.					*/
	*rate_parameter_ptr = (average_arrival_rate * peak_to_mean_ratio) / (*num_sources_ptr);

	/* Compute the coefficient of the location parameter for 		*/
	/* power-law ON period.											*/
	k1 = (1.0 + 1.0 / ((shape - 1.0) * exp (shape))) / shape;

	/* Compute the coefficient that defines the ratio between the	*/
	/* location parameter and the exponential mean (i.e. 			*/
	/* A = k2 * exp_mean).											*/
	k2 = 1.0 / ((peak_to_mean_ratio - 1.0) * k1);

	/* Compute the value of the exponential mean by using the rate	*/
	/* parameter and fractal onset time scale. First compute a		*/
	/* temporary coefficient value (k3) sub-divide this complex		*/
	/* formula into steps.											*/
	k3 =  exp (shape) * (3.0 - shape) * (2.0 - shape) * (shape - 1.0) / (2.0 * (*rate_parameter_ptr));
	*exp_mean_ptr = k3 * pow (peak_to_mean_ratio, 2.0) / (pow (fractal_onset_time_scale, 2.0 - shape) * pow (k2, shape) * pow (peak_to_mean_ratio - 1.0, 3));
	*exp_mean_ptr = pow (*exp_mean_ptr, 1 / (shape - 1.0));

	/* Since we know the exponential mean value now, we can also	*/
	/* compute the location parameter.								*/
	*location_parameter_ptr = k2 * (*exp_mean_ptr);

	/* Display the input parameters and computed output parameters,	*/
	/* if "rpg" trace is active.									*/
	if (op_prg_odb_ltrace_active ("rpg") == OPC_TRUE)
		{
		sprintf (trace_str,
				"PowON-ExpOFF Parameters:\n"
				"Average Arrival Rate          = %lf (packets/sec)\n"
				"Hurst Parameter               = %lf\n"
				"Fractal Onset Time Scale      = %lf (secs)\n"
				"Source Activity Ratio         = %lf %% (org), %lf %% (adjust)\n"
				"Peak-to-Mean Ratio            = %lf\n"
				"Shape Parameter               = %lf\n"
				"Location Parameter            = %lf\n"
				"Rate Parameter                = %lf (packets/sec)\n"
				"Average OFF Duration          = %lf (secs)\n"
				"Num Sources (M)               = %d\n",
				average_arrival_rate, hurst_parameter, fractal_onset_time_scale, source_activity_ratio,
				new_source_activity_ratio, peak_to_mean_ratio, *shape_parameter_ptr, *location_parameter_ptr,
				*rate_parameter_ptr, *exp_mean_ptr, *num_sources_ptr);
		op_prg_odb_print_major (trace_str, OPC_NIL);
		}

	/* All the parameters we need have been computed. Terminate the	*/
	/* function.													*/
	FOUT;
	}

static void
rpg_fractal_flow_duration_parameters_compute (double average_arrival_rate, double hurst_parameter, double average_flow_duration, RpgT_Process_Type type,
								double *fractal_onset_time_scale_ptr, double *location_parameter_ptr, double *shape_parameter_ptr, double *exp_rate_ptr)
	{
	double		shape;
	double		mean_height;
	char		err_msg_str [128];
	char		trace_str [1024];

	/** This function computes the two parameters, namely shape		**/
	/** parameter and location parameter, of the smoothed pareto	**/
	/** PDF, which will be used in determining the duration of the	**/
	/** flows, based on the values of its input parameters average	**/
	/** flow duration and Hurst parameter. The function also		**/
	/** computes fractal onset time scale and expected total		**/
	/** traffic rate values of the FSNDP arrival process for		**/
	/** display purposes.											**/
	FIN (rpg_fractal_flow_duration_parameters_compute (average_arrival_rate, hurst_parameter, average_flow_duration, type
										 fractal_onset_time_scale_ptr, location_parameter_ptr, shape_parameter_ptr, exp_rate_ptr));

	/* Compute the shape parameter by using the Hurst parameter.	*/
	*shape_parameter_ptr = 3.0 - 2.0 * hurst_parameter;

	/* Store the shape parameter value in a local variable for		*/
	/* quick access.												*/
	shape = *shape_parameter_ptr;

	/* Compute the expected total packet generation rate for the 	*/
	/* poisson point process generator.								*/
	mean_height   = oms_dist_mean_compute (filter_height_dist_ptr);
	*exp_rate_ptr = average_arrival_rate * average_flow_duration * mean_height;

	/* Make sure that the condition of expecting at least one 		*/
	/* packet per flow is satisfied.								*/
	if (mean_height * average_flow_duration <= 1.0)
		{
		sprintf (err_msg_str, "is too low: %lf. ", mean_height * average_flow_duration);
		op_sim_end ("Expected number of packets per flow (filter height * average flow duration) ", 
					err_msg_str, 
					"This value must be greater than 1.0.", OPC_NIL);
		}

	/* Compute the location parameter using shape parameter and		*/
	/* average flow duration.										*/
	*location_parameter_ptr = shape * average_flow_duration / (1.0 + 1.0 / ((shape - 1.0) * exp (shape)));

	/* Compute the fractal onset scale time using location and		*/
	/* shape parameters. Although we will not use in the rest of	*/
	/* the model, we compute it to display the result.				*/
	*fractal_onset_time_scale_ptr  = 0.5 * exp (shape) * (3.0 - shape) * (2.0 - shape) * (shape - 1.0) / pow (*location_parameter_ptr, shape);
	if (type == RpgC_H_FSNDP_PP)
		*fractal_onset_time_scale_ptr *= average_flow_duration *  mean_height / (oms_dist_variance_compute (filter_height_dist_ptr) + pow (mean_height, 2.0));
	else
		*fractal_onset_time_scale_ptr /= oms_dist_variance_compute (filter_height_dist_ptr) + pow (mean_height, 2.0);
	*fractal_onset_time_scale_ptr  = pow (*fractal_onset_time_scale_ptr, 1.0 / (2.0 - shape));

	/* Display the input parameters and computed output parameters	*/
	/* with an appropriate header, if "rpg" trace is active.		*/
	if (op_prg_odb_ltrace_active ("rpg") == OPC_TRUE)
		{
		sprintf (trace_str,
				"FSNDP and Flow Duration (B) parameters:\n"
				"Average Arrival Rate          = %lf (flows/sec)\n"
				"Average Flow Duration         = %lf (sec)\n"
				"Hurst Parameter (B)           = %lf\n"
				"Fractal Onset Time Scale (B)  = %lf (secs)\n"
				"Mean Filter Window Height     = %lf (packets/sec)\n"
				"Shape Parameter (B)           = %lf\n"
				"Location Parameter (B)        = %lf\n"
				"Expected Total Traffic Rate   = %lf (packets/sec)\n",
				average_arrival_rate, average_flow_duration, hurst_parameter, *fractal_onset_time_scale_ptr,
				oms_dist_mean_compute (filter_height_dist_ptr), *shape_parameter_ptr, *location_parameter_ptr,
				*exp_rate_ptr);

		/* Start with correct header based on the process type.		*/
		if (type ==  RpgC_H_FSNDP_PP)
			op_prg_odb_print_major ("H-FSNDP Parameters: ", OPC_NIL);
		else
			op_prg_odb_print_major ("F-FSNDP-FF Parameters: ", OPC_NIL);
		op_prg_odb_print_major (trace_str, OPC_NIL);		
		}

	FOUT;
	}

static void
rpg_F_FSNDP_input_process_parameters_compute (double average_arrival_rate, double hurst_parameter, double fractal_onset_time_scale, double average_flow_duration, RpgT_Process_Type type,
								   int *num_sources_ptr, double *location_parameter_ptr, double *shape_parameter_ptr, double *exp_rate_ptr)
	{
	double		shape, mean_height;
	double		k;
	double		fractal_onset_time_scale_t0;
	char		err_msg_str [128];
	Boolean		trace_active = op_prg_odb_ltrace_active ("rpg");
	char		trace_str [512];

	/** This function is called to compute the parameters, namely	**/
	/** shape parameter, location parameter and number of sources	**/
	/** (gamma, A and M), of a Sup-FRP process, which is used as	**/
	/** the flow generation processes by F-FSNDPs, based on the		**/
	/** values of its input parameters average arrival rate, Hurst	**/
	/** parameter and fractal onset time scale (lambda, H and T). 	**/
	/** The function also computes and displays the fractal onset	**/
	/** time scale value of the entire F-FSNDP.						**/ 
	FIN (rpg_F_FSNDP_input_process_parameters_compute (average_arrival_rate, hurst_parameter, fractal_onset_time_scale, average_flow_duration, type,
										    num_sources_ptr, location_parameter_ptr, shape_parameter_ptr, exp_rate_ptr));

	/* Store mean filter height into a local variable for quick		*/
	/* access.														*/
	mean_height = oms_dist_mean_compute (filter_height_dist_ptr);

	/* Compute the expected total packet generation rate for the 	*/
	/* poisson point process generator.								*/
	*exp_rate_ptr = average_arrival_rate * average_flow_duration * mean_height;

	/* Make sure that the condition of expecting at least one 		*/
	/* packet per flow is satisfied.								*/
	if (mean_height * average_flow_duration <= 1.0)
		{
		sprintf (err_msg_str, "is too low: %lf. ", mean_height * average_flow_duration);
		op_sim_end ("Expected number of packets per flow (filter height * average flow duration) ", 
					err_msg_str, 
					"This value must be greater than 1.0.", OPC_NIL);
		}

	/* In case of exponential filter place an inital line for the	*/
	/* header of displayed information, when "rpg" trace is active.	*/
	if ((trace_active == OPC_TRUE) && (type == RpgC_F_FSNDP_EF_PP))
		op_prg_odb_print_major ("F-FSNDP-EF Parameters: ", OPC_NIL);

	/* Obtain the parameters for Sup-FRP process that will be used	*/
	/* as the input process. If "rpg" trace is active place a		*/
	/* header beginning to distinguish it from regular Sup-FRPs.	*/
	if (trace_active == OPC_TRUE)
		op_prg_odb_print_major ("Flow Input Process: ", OPC_NIL);
	rpg_sup_FRP_parameters_compute (average_arrival_rate, hurst_parameter, fractal_onset_time_scale, num_sources_ptr, location_parameter_ptr, shape_parameter_ptr);

	/* Store the shape parameter value in a local variable for		*/
	/* quick access.												*/
	shape = *shape_parameter_ptr;

	/* In case of exponential filter display the input and output	*/
	/* parameters that are not displayed while computing the 		*/
	/* parameters of input Sup-FRP process.							*/
	if ((trace_active == OPC_TRUE) && (type == RpgC_F_FSNDP_EF_PP))
		{
		sprintf (trace_str,
				"FSNDP and Flow parameters:\n"
				"Average Arrival Rate          = %lf (flows/sec)\n"
				"Average Flow Duration         = %lf (sec)\n"
				"Mean Filter Window Height     = %lf (packets/sec)\n"
				"Expected Total Traffic Rate   = %lf (packets/sec)\n\n",
				average_arrival_rate, average_flow_duration, oms_dist_mean_compute (filter_height_dist_ptr), *exp_rate_ptr);
		op_prg_odb_print_major (trace_str, OPC_NIL);
		}

	/* Compute the fractal onset time scale parameter for the		*/
	/* entire F-FSNDP process, T(0). This parameter is computed		*/
	/* just to display its value. First compute the coefficient		*/
	/* that represents the ratio between T(0) and T(0,1). The value	*/
	/* of the coefficient differs based on the type of the filter	*/
	/* we use. Initially make sure that "E[B] < E[K] / 2E[K^2]"		*/
	/* condition is satisfied. We check this condition only in case	*/
	/* of exponential filter.										*/
	if (process_state_ptr->type == RpgC_F_FSNDP_EF_PP)
		if (average_flow_duration >= mean_height / (2.0 * (oms_dist_variance_compute (filter_height_dist_ptr) + pow (mean_height, 2.0))))
			/* Condition is not satisfied. We can return from the	*/
			/* function since we will not compute the fractal onset	*/
			/* time scale for the entire process.					*/
			FOUT;

	/* Compute the coefficient.										*/
	if (process_state_ptr->type == RpgC_F_FSNDP_EF_PP)
		{
		/* We are using an exponential filter.						*/
		k = mean_height - (2.0 * (oms_dist_variance_compute (filter_height_dist_ptr) + pow (mean_height, 2.0)) * average_flow_duration);
		k = k / (pow (mean_height, 2.0) * average_flow_duration);
		}
	else if (process_state_ptr->type == RpgC_F_FSNDP_FF_PP)
		{
		/* We are using a fractal filter.							*/
		k = 1.0 / pow (mean_height * average_flow_duration, 2.0);
		}

	/* Now compute T(0) using k and T(0,1).							*/
	fractal_onset_time_scale_t0 = pow (k, 2.0 - shape) * fractal_onset_time_scale;

	/* Display the computed T(0) value for the F-FSNDP, if "rpg"	*/
	/* trace is active.												*/
	if (trace_active == OPC_TRUE)
		printf ("Fractal Onset Time Scale T(0) = %lf (secs)\n", fractal_onset_time_scale_t0);

	FOUT;
	}

static RpgT_Destination_Array*
rpg_destination_records_array_build (RpgT_Process_Type type, RpgT_Operation_Mode mode, OmsT_Aa_Address_Handle aa_addr_hndl, Objid my_subnet_objid)
	{
	RpgT_Destination_Array*		dest_table_ptr;
	RpgT_Dest_Record*			dest_rec_ptr;
	Objid						dest_info_comp_objid, dest_attr_objid, dest_name_comp_objid;
	int							dest_count, i;

	/** This function builds the destination table for the arrival	**/
	/** process by parsing the compound attribute "Destination		**/
	/** Information", which is a sub-attribute of the attribute		**/
	/** "Traffic Generation Parameters" on this node.				**/
	FIN (rpg_destination_records_array_build (type, mode, aa_addr_hndl, my_subnet_objid));

	/* Figure out the row count of the destination information		*/
	/* compound attribute.											*/
	op_ima_obj_attr_get (traffic_gen_params_objid, "Destination Information", &dest_info_comp_objid);
	dest_count = op_topo_child_count (dest_info_comp_objid, OPC_OBJTYPE_GENERIC);

	/* We require at least one row of destination information.		*/
	if (dest_count == 0)
		op_sim_end ("Error: No destination information is provided for RPG traffic source.", "Terminating the simulation.", "", "");

	/* Unless we use a flow-based traffic generator we ignore all	*/
	/* other rows except the first row.								*/
	if (!(type & RpgC_FSNDP_Bit))
		dest_count = 1;

	/* Create the destination record array with the size of			*/
	/* "dest_count".												*/
	dest_table_ptr = (RpgT_Destination_Array *) op_prg_mem_alloc (sizeof (RpgT_Destination_Array));
	dest_table_ptr->num_records        = dest_count;
	dest_table_ptr->dest_rec_ptr_array = (RpgT_Dest_Record **) op_prg_mem_alloc (dest_count * sizeof (RpgT_Dest_Record *));
 
	/* Loop over the destination information entries and  build the	*/
	/* destination array.											*/
	for (i = 0; i < dest_count; i++)
		{
		/* Allocate memory for the destination record.				*/
		dest_rec_ptr = (RpgT_Dest_Record *) op_prg_mem_alloc (sizeof (RpgT_Dest_Record));

		/* Get handles to the attribute identifiers.				*/
		dest_attr_objid = op_topo_child (dest_info_comp_objid, OPC_OBJTYPE_GENERIC, i);
		op_ima_obj_attr_get (dest_attr_objid, "Destination Name", &dest_name_comp_objid);

		/* Fill the destination information into the record.		*/
		op_ima_obj_attr_get (dest_attr_objid, "% Traffic", &(dest_rec_ptr->weight));
		dest_rec_ptr->address = rpg_destination_address_obtain (dest_name_comp_objid, mode, aa_addr_hndl, my_subnet_objid);

		/* Place the destination record into the array.				*/
		dest_table_ptr->dest_rec_ptr_array [i] = dest_rec_ptr;
		}

	/* Normalize the weights of the destination in the table.		*/
	rpg_weights_normalize (dest_table_ptr);		

	/* Return the table that has just been built.					*/
	FRET (dest_table_ptr);
	}

static void
rpg_weights_normalize (RpgT_Destination_Array* dest_table_ptr)
	{
	RpgT_Dest_Record**		dest_rec_ptr_array;
    double					total_weight = 0.0, k;
	int						i;
	
	/** Normalizes the weights in the destination records table.	**/
	FIN (rpg_weights_normalize (dest_table_ptr));

	/* First check for the special case of having only one record.	*/
	if (dest_table_ptr->num_records == 1)
		{
		/* Then this destination has the full weight.				*/
		dest_table_ptr->dest_rec_ptr_array [0]->weight = 1.0;
		FOUT;
		}

	/* Get a handle to the pointer array for quicker access.		*/
	dest_rec_ptr_array = dest_table_ptr->dest_rec_ptr_array;

	/* Compute the current total weight.							*/
	for (i = 0; i < dest_table_ptr->num_records; i++)
		total_weight += dest_rec_ptr_array [i]->weight;

	/* Compute the normalization coefficient.						*/
	k = 1.0 / total_weight;

	/* Normalize the weights.										*/
	if (k != 1.0)
		for (i = 0; i < dest_table_ptr->num_records; i++)
			dest_rec_ptr_array [i]->weight *= k;	 

	FOUT;
	}

static unsigned int
rpg_destination_address_obtain (Objid dest_name_comp_objid, RpgT_Operation_Mode mode, OmsT_Aa_Address_Handle aa_addr_hndl, Objid my_subnet_objid)
	{
	char		hname_str [256];
	char		ip_addr_str [IPC_ADDR_STR_LEN];
	int			mac_addr;
	Objid		dest_name_objid, dest_node_objid;
	Boolean		dest_addr_valid;

	/** This function parses the destination information provided	**/
	/** under "Destination Name" compound attribute and determines	**/
	/** the specific IP address or MAC address of the destination	**/
	/** based on the operational mode of the RPG module (over MAC	**/
	/** or over IP) if that destination exists in the network.		**/
	FIN (rpg_destination_address_obtain (dest_name_comp_objid, mode, aa_addr_hndl, my_subnet_objid));

	/* Get a handle to attribute identifier.						*/
	dest_name_objid = op_topo_child (dest_name_comp_objid, OPC_OBJTYPE_GENERIC, 0);

	/* Read the provided information.								*/
	op_ima_obj_attr_get (dest_name_objid, "Node Name",   hname_str);
	op_ima_obj_attr_get (dest_name_objid, "IP Address",  ip_addr_str);
	op_ima_obj_attr_get (dest_name_objid, "MAC Address", &mac_addr);

	/* Continue based on whether we are operating over a MAC module	*/
	/* or an IP module.												*/
	if (mode == RpgC_Over_MAC)
		{
		/* We are running over a MAC module. Specific address		*/
		/* assignments have precedence over hierarchical			*/
		/* destination names.										*/
		if (mac_addr != RPGC_DEST_ADDR_NOT_SET)
			{
			/* Destination address is specificly provided as a MAC	*/
			/* address. Checks its validity.						*/
			dest_addr_valid = oms_aa_dest_addr_check (aa_addr_hndl, mac_addr);
            if (dest_addr_valid == OPC_TRUE)
				{
				/* We have a valid address. Return it.				*/
				FRET ((unsigned int) mac_addr);
				}
			else
				/* Invalid address. Terminate the simulation.		*/
				op_sim_end ("Error: Non-existing MAC address is provided as the destination address,",
							"or the MAC at that address is registered as invalid destination (e.g. a switch MAC).",
							"Please set the MAC Address to \"Not Used\" if also a \"Node Name\" is provided.",
							"Use one of \"Node Name\" or \"IP Address\" fields if RPG module is operating over IP module.");	
			}
		else
			{
			/* A specific MAC address in not provided. Look for a	*/
			/* node name or hierarchical name specification.		*/
			if (strcmp (hname_str, "Not Used") == 0)
				op_sim_end ("Error: No destination MAC address or destination node name is provided",
							"for RPG module running over MAC module.", "", "");

			/* Check whether it is a hierarchical name, or just the	*/
			/* name of a node in the same subnet.					*/
			if (oms_tan_name_is_heirachical (hname_str) == OPC_TRUE)
				{
				/* The destination name is heirarchical. Obtain the	*/
				/* the object identifier of that node.				*/
				dest_node_objid = oms_tan_objid_from_hname_get (0, OPC_OBJTYPE_NDFIX, hname_str);
				}
			else
				{
				/* The name is not heirarchical. This mean that the	*/
				/* destination to be pinged must reside in the		*/
				/* surrounding subnet.								*/
            	dest_node_objid = op_id_from_name (my_subnet_objid, OPC_OBJTYPE_NDFIX, hname_str);
            	}

			/* Make sure we have a valid object ID.					*/
			if (dest_node_objid == OPC_OBJID_INVALID)
				op_sim_end ("Error: Unresolvable (hierarchical) node name specified as destination :", hname_str, "", "");

			/* Pick one IP address on the node whose object ID we	*/
			/* just learned and return this address.				*/
			FRET (rpg_mac_address_from_node_id (dest_node_objid));		 
			}
		}
	else
		{
		/* We are running over an IP module. Obtain the destination	*/
		/* IP address. Specific address assignments have precedence	*/
		/* over hierarchical destination names.						*/
		if (strcmp (ip_addr_str, "Not Used") == 0)
			{
			/* A specific IP address has not been specified. Look	*/
			/* for a hierarchical node name and convert it to an IP	*/
			/* address.												*/
			if (strcmp (hname_str, "Not Used")== 0)
				op_sim_end ("Error: No destination IP address or destination node name is provided",
							"for RPG module running over IP module.", "", "");

			/* Check whether it is a hierarchical name, or just the	*/
			/* name of a node in the same subnet.					*/
			if (oms_tan_name_is_heirachical (hname_str) == OPC_TRUE)
				{
				/* The destination name is heirarchical. Obtain the	*/
				/* the object identifier of that node.				*/
				dest_node_objid = oms_tan_objid_from_hname_get (0, OPC_OBJTYPE_NDFIX, hname_str);
				}
			else
				{
				/* The name is not heirarchical. This mean that the	*/
				/* destination to be pinged must reside in the		*/
				/* surrounding subnet.								*/
            	dest_node_objid = op_id_from_name (my_subnet_objid, OPC_OBJTYPE_NDFIX, hname_str);
            	}

			/* Make sure we have a valid object ID.					*/
			if (dest_node_objid == OPC_OBJID_INVALID)
				op_sim_end ("Error: Unresolvable (hierarchical) node name specified as destination :", hname_str, "", "");

			/* Pick one IP address on the node whose object ID we	*/
			/* just learned and return this address.				*/
			FRET (rpg_ip_address_from_node_id (dest_node_objid));		 
			}
        else
			{
			/* A specific IP address is provided. Convert the input	*/
			/* string into an IP address and return it.				*/
			FRET (ip_address_create (ip_addr_str));
			}
		}

	/* This line should be never executed since we always return	*/
	/* within the "if" statement.									*/
	FRET (RPGC_DEST_ADDR_NOT_SET);
	}

static unsigned int
rpg_ip_address_from_node_id (Objid node_objid)
	{
	List*				proc_record_handle_list_ptr;
	OmsT_Pr_Handle		process_record_handle;
	IpT_Info*			ip_info_ptr;
	List*				iface_table_ptr;
	IpT_Interface_Info*	ip_iface_elem_ptr;
	unsigned int		ip_address;

	/** Given a node object ID, this function returns the first		**/
	/** valid IP address available in that node. It uses process	**/
	/** registry to  get a handle on the IP interface table for the	**/
	/** specified node, and then objtains an address on that node.	**/		
	FIN (rpg_ip_address_from_node_id (node_objid));

	/* Obtain the process record handle of the ip process that		*/
	/* resides in the specified node.								*/
	proc_record_handle_list_ptr = op_prg_list_create ();
	oms_pr_process_discover (OPC_OBJID_INVALID, proc_record_handle_list_ptr,
			"node objid",	OMSC_PR_OBJID,		node_objid,
			"protocol",		OMSC_PR_STRING,		"ip",
			OPC_NIL);

	/* Get the process record handle for this process.				*/
	if (op_prg_list_size (proc_record_handle_list_ptr) != 0)
		process_record_handle = (OmsT_Pr_Handle) op_prg_list_access (proc_record_handle_list_ptr, OPC_LISTPOS_HEAD);
	else
		{
		/* The specified node does not contain an IP layer -- so it	*/
		/* is not a valid destination for IP traffic. 				*/
		op_sim_end ("Error: The node specified as the destination of IP traffic ", "does not contain an IP module.","","");
		}
 
	/* Obtain the interface information from this record -- this	*/
	/* contains the address information for each of the interfaces	*/
	/* configured on that node.										*/
	oms_pr_attr_get (process_record_handle, "interface information", OMSC_PR_POINTER, &ip_info_ptr);

	/* Obtain the pointer to the IP interface table.				*/
	iface_table_ptr = ip_info_ptr->ip_iface_table_ptr;

	/* Obtain the first valid IP interface element.					*/
	if (op_prg_list_size (iface_table_ptr) > 0)
		{
		/* Get a handle on the first entry in the interface table.	*/
		ip_iface_elem_ptr = (IpT_Interface_Info *) op_prg_list_access (iface_table_ptr, OPC_LISTPOS_HEAD);
 
		/* Get the interface IP address. 							*/
		ip_address = (unsigned int) ip_address_copy (ip_iface_elem_ptr->addr_range_ptr->address);
		}
	else
		{
		/* Terminate simulation with an error message.				*/
		op_sim_end ("Error: The node specified as the destination of IP traffic ",
					"does not have any IP interfaces in use, or",
					"does not have an valid IP address assignment for its interfaces.","");
		}

	FRET (ip_address);
	}

static unsigned int
rpg_mac_address_from_node_id (Objid node_objid)
	{
	List*				proc_record_handle_list_ptr;
	OmsT_Pr_Handle		process_record_handle;
	double				mac_address;

	/** Given a node object ID, this function returns the MAC		**/
	/** address of the MAC module in that node. It uses process		**/
	/** registry to obtain this information.						**/		
	FIN (rpg_mac_address_from_node_id (node_objid));

	/* Obtain the process record handle of the mac process that		*/
	/* resides in the specified node.								*/
	proc_record_handle_list_ptr = op_prg_list_create ();
	oms_pr_process_discover (OPC_OBJID_INVALID, proc_record_handle_list_ptr,
			"node objid",	OMSC_PR_OBJID,		node_objid,
			"protocol",		OMSC_PR_STRING,		"mac",
			OPC_NIL);

	/* Get the process record handle for this process.				*/
	if (op_prg_list_size (proc_record_handle_list_ptr) != 0)
		process_record_handle = (OmsT_Pr_Handle) op_prg_list_access (proc_record_handle_list_ptr, OPC_LISTPOS_HEAD);
	else
		{
		/* A valid destination must have only one MAC module.		*/
		op_sim_end ("Error: The node specified as the destination of MAC traffic ", 
					"does have zero or multiple MAC modules.",
					"Valid destinations should have only one MAC module.","");
		}
 
	/* Obtain the interface information from this record -- this	*/
	/* contains the address information for each of the interfaces	*/
	/* configured on that node.										*/
	oms_pr_attr_get (process_record_handle, "address", OMSC_PR_NUMBER, &mac_address);

	/* Return this address as the destination address.				*/
	FRET ((unsigned int) mac_address);
	}

static void
rpg_mgr_warn (char* msg0, char* msg1, char* msg2)
	{

	/** Print a warning message and resume. 						**/
	FIN (rpg_mgr_warn (msg0, msg1, msg2));

	op_prg_odb_print_major (
		"Warning from self-similar traffic source model (rpg):",
		msg0, msg1, msg2, OPC_NIL);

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
	void rpg_mgr (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_rpg_mgr_init (int * init_block_ptr);
	void _op_rpg_mgr_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_rpg_mgr_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_rpg_mgr_alloc (VosT_Obtype, int);
	void _op_rpg_mgr_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
rpg_mgr (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (rpg_mgr ());

		{
		/* Temporary Variables */
		double				start_time;
		Objid				arrival_proc_comp_objid;
		Objid				arrival_proc_objid;
		Objid				in_proc_params_comp_objid;
		Objid				in_proc_params_objid;
		char				pksize_pdf_info [256];
		RpgT_Destination_Array*	dest_table_ptr;
		
		/* Input Parameters.			*/
		char				proc_name [64];
		double				average_arrival_rate;
		double				hurst_parameter;
		double				fractal_onset_time_scale;
		double				source_activity_ratio;
		double				peak_to_mean_ratio;
		double				average_flow_duration;
		char				filter_height_pdf_str [256];
		int					tos;
		
		/* FPP Parameters.				*/
		int					num_sources        = 1;
		double				location_parameter = 0.0;
		double				shape_parameter    = 0.0;
		double				rate_parameter     = 0.0;
		double				exp_mean		   = 0.0;
		double				exp_rate		   = 0.0;
		RpgT_Process_Type	type               = RpgC_ExpON_PowOFF_PP;
		
		int					i;
		int*				index_ptr;
		Prohandle			source_prh;
		Prohandle*			prh_ptr;
		/* End of Temporary Variables */


		FSM_ENTER ("rpg_mgr")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (init) enter executives **/
			FSM_STATE_ENTER_UNFORCED_NOLABEL (0, "init", "rpg_mgr [init enter execs]")
				FSM_PROFILE_SECTION_IN ("rpg_mgr [init enter execs]", state0_enter_exec)
				{
				/* Initialize the state variables.										*/
				rpg_stat_var_init ();
				
				/* Get a handle to the information provided by our parent at the		*/
				/* invocation time.														*/
				dispatch_info_ptr = (RpgT_Dispatch_Info *) op_pro_argmem_access ();
				
				/* Obtain the identifier of our traffic parameters object.				*/
				traffic_gen_params_objid = dispatch_info_ptr->trafgen_params_objid;
				
				/* Determine our start time. The start time could be locally set or we	*/
				/* may be configured in order to use global RPG start time.				*/
				op_ima_obj_attr_get (traffic_gen_params_objid, "Start Time", &start_time);
				if (start_time == RPGC_USE_GLOBAL_START_TIME)
					{
					/* We are configured to use global RPG start time also as our start	*/
					/* time. Obtain global start time provided by the parent process.	*/
					start_time = dispatch_info_ptr->start_time;
					}
				
				/* Schedule the self interrupt that will make us to move out of "init"	*/
				/* state and start doing our tasks.										*/
				op_intrpt_schedule_self (start_time, 0);
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (1,"rpg_mgr")


			/** state (init) exit executives **/
			FSM_STATE_EXIT_UNFORCED (0, "init", "rpg_mgr [init exit execs]")
				FSM_PROFILE_SECTION_IN ("rpg_mgr [init exit execs]", state0_exit_exec)
				{
				/* Read the values of the input parameters of the arrival process.		*/
				/* Compute the parameters of the raw packet generator model based on	*/
				/* this values and the type of the arrival process. Finally, populate	*/
				/* the shared memory that will be passed to the child processes at the	*/
				/* initial invocation.													*/
				
				/* Obtain the compound object ID of the arrival process.				*/
				op_ima_obj_attr_get (traffic_gen_params_objid, "Arrival Process", &arrival_proc_comp_objid);
				
				/* Again, this compound attribute should have only one row.				*/
				arrival_proc_objid = op_topo_child (arrival_proc_comp_objid, OPC_OBJTYPE_GENERIC, 0);
				
				/* Read the arrival process related parameters.							*/
				op_ima_obj_attr_get (arrival_proc_objid, "Name",                     proc_name);
				op_ima_obj_attr_get (arrival_proc_objid, "Average Arrival Rate",     &average_arrival_rate);
				op_ima_obj_attr_get (arrival_proc_objid, "Hurst Parameter",          &hurst_parameter);
				op_ima_obj_attr_get (arrival_proc_objid, "Fractal Onset Time Scale", &fractal_onset_time_scale);
				op_ima_obj_attr_get (arrival_proc_objid, "Source Activity Ratio",    &source_activity_ratio);
				op_ima_obj_attr_get (arrival_proc_objid, "Peak-to-Mean Ratio",       &peak_to_mean_ratio);
				op_ima_obj_attr_get (arrival_proc_objid, "Average Flow Duration",    &average_flow_duration);
				op_ima_obj_attr_get (arrival_proc_objid, "Filter Window Height",     filter_height_pdf_str);
				
				/* Get the size information to be used when generating packets.			*/
				op_ima_obj_attr_get (traffic_gen_params_objid, "Packet Size", pksize_pdf_info);
				
				/* Similarly obtain the Type of Service value that will be assigned to	*/
				/* the generated packets.												*/
				op_ima_obj_attr_get (traffic_gen_params_objid, "Type of Service", &tos);
				
				/* Based on the Fractal Point Process model we use, compute the number	*/
				/* of traffic sources (M) and/or their parameters by using the input	*/
				/* parameters.															*/
				if (strcmp (proc_name, "Sup-FRP") == 0)
					{
					/* We use a Superposition FRP (Fractal-Rate Process).				*/
					rpg_sup_FRP_parameters_compute (average_arrival_rate, hurst_parameter, fractal_onset_time_scale, 
													&num_sources, &location_parameter, &shape_parameter);
				
					/* Store the type information of the process.						*/
					type = RpgC_Sup_FRP; 
					}
				
				else if (strcmp (proc_name, "PowON-PowOFF") == 0)
					{
					/* We use an ON-OFF FMPP whose both ON and OFF periods are drawn	*/
					/* from power-law distributions.									*/
					rpg_powOn_powOff_parameters_compute (average_arrival_rate, hurst_parameter, fractal_onset_time_scale, source_activity_ratio,
														 &num_sources, &rate_parameter, &location_parameter, &shape_parameter);
				
					/* Store the type information of the process.						*/
					type = RpgC_PowON_PowOFF_PP;
					}
				
				else if (strcmp (proc_name, "ExpON-PowOFF") == 0)
					{
					/* We use an ON-OFF FMPP whose OFF periods are drawn from power-law	*/
					/* distributions and ON periods from exponential distribution.		*/
					rpg_expOn_powOff_parameters_compute (average_arrival_rate, hurst_parameter, fractal_onset_time_scale, source_activity_ratio, peak_to_mean_ratio,
														 &num_sources, &rate_parameter, &location_parameter, &shape_parameter, &exp_mean);
				
					/* Store the type information of the process.						*/
					type = RpgC_ExpON_PowOFF_PP;
					}
				
				else if (strcmp (proc_name, "PowON-ExpOFF") == 0)
					{
					/* We use an ON-OFF FMPP whose ON periods are drawn from power-law	*/
					/* distributions and OFF periods from exponential distribution.		*/
					rpg_powOn_expOff_parameters_compute (average_arrival_rate, hurst_parameter, fractal_onset_time_scale, source_activity_ratio, peak_to_mean_ratio,
														 &num_sources, &rate_parameter, &location_parameter, &shape_parameter, &exp_mean);
				
					/* Store the type information of the process.						*/
					type = RpgC_PowON_ExpOFF_PP;
					}
				
				else if (strcmp (proc_name, "H-FSNDP") == 0)
					{
					/* We use a Homogenous Fractal Shot-Noise Driven Poisson Point		*/
					/* Process for trafic generation. Compute the flow duration			*/
					/* distribution parameters based on the input values.				*/
					filter_height_dist_ptr = oms_dist_load_from_string (filter_height_pdf_str);
					rpg_fractal_flow_duration_parameters_compute (average_arrival_rate, hurst_parameter, average_flow_duration, RpgC_H_FSNDP_PP,
													   			  &fractal_onset_time_scale, &location_parameter, &shape_parameter, &exp_rate);
				
					/* Store the type information of the process.						*/
					type = RpgC_H_FSNDP_PP;
					}
				
				else if (strcmp (proc_name, "F-FSNDP-EF") == 0)
					{
					/* We use a Fractal Shot-Noise Driven Poisson Point Process with 	*/
					/* Sup-FRP packet arrivals and exponential filter. Load the 		*/
					/* distribution that will be used in determining the filter			*/
					/* heights. We don't need to do any further computation at this		*/
					/* point. The parameters of the Sup-FRP process will be computed	*/
					/* later.															*/
					filter_height_dist_ptr = oms_dist_load_from_string (filter_height_pdf_str);
				
					/* Store the type information of the process.						*/
					type = RpgC_F_FSNDP_EF_PP;
					}
				
				else if (strcmp (proc_name, "F-FSNDP-FF") == 0)
					{
					/* We use a Fractal Shot-Noise Driven Poisson Point Process with 	*/
					/* Sup-FRP packet arrivals and fractal filter. Compute the			*/
					/* parameters of the fractal distribution that will be used in		*/
					/* determining flow durations by using the input parameters. The	*/
					/* parameters of the input Sup-FRP process will be computed later.	*/
					filter_height_dist_ptr = oms_dist_load_from_string (filter_height_pdf_str);
					rpg_fractal_flow_duration_parameters_compute (average_arrival_rate, hurst_parameter, average_flow_duration, RpgC_F_FSNDP_FF_PP,
													   			  &fractal_onset_time_scale, &location_parameter, &shape_parameter, &exp_rate);
				
					/* Store the type information of the process.						*/
					type = RpgC_F_FSNDP_FF_PP;
					}
				
				else
					/* Unknown FPP name. Terminate the simulation.						*/
					op_sim_end ("Unknown Fractal Point Process name:", proc_name, "Terminating the simulation.", OPC_NIL);
				
				/* Parse the destination information and create the destination record	*/
				/* table, which will be used to determine the destinations of the 		*/
				/* generated packets by this self similar traffic source.				*/
				dest_table_ptr = rpg_destination_records_array_build (type, dispatch_info_ptr->operation_mode, dispatch_info_ptr->aa_addr_hndl, dispatch_info_ptr->subnet_objid);
				
				/* Spawn the M children that will generate the packets as independent 	*/
				/* sources.																*/
				
				/* Allocate memory for the parent-to-child memory block.				*/
				process_state_ptr = (RpgT_Process_State *) op_prg_mem_alloc (sizeof (RpgT_Process_State));
				
				/* Fill the data to be passed to the spawned processed.					*/
				strcpy (process_state_ptr->name, proc_name);
				process_state_ptr->type               = type;
				process_state_ptr->location_parameter = location_parameter;
				process_state_ptr->shape_parameter    = shape_parameter;
				process_state_ptr->rate_parameter     = rate_parameter;
				process_state_ptr->exp_mean     	  = exp_mean;
				process_state_ptr->peak_to_mean_ratio = peak_to_mean_ratio;
				process_state_ptr->pksize_dist_ptr	  = oms_dist_load_from_string (pksize_pdf_info);
				process_state_ptr->operation_mode     = dispatch_info_ptr->operation_mode;
				process_state_ptr->outstrm_to_low     = dispatch_info_ptr->outstrm_to_low;
				process_state_ptr->dest_table_ptr     = dest_table_ptr;
				process_state_ptr->type_of_service    = tos;
				
				/* Also initialize the optional fields that may not be set later.		*/
				process_state_ptr->flow_dur_dist_ptr  = OPC_NIL;
				process_state_ptr->filter_height      = 0.0;
				process_state_ptr->child_index        = -1;
				}
				FSM_PROFILE_SECTION_OUT (state0_exit_exec)


			/** state (init) transition processing **/
			FSM_PROFILE_SECTION_IN ("rpg_mgr [init trans conditions]", state0_trans_conds)
			FSM_INIT_COND (Sup_FRP || ON_OFF )
			FSM_TEST_COND (SHOT_NOISE)
			FSM_TEST_LOGIC ("init")
			FSM_PROFILE_SECTION_OUT (state0_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 1, state1_enter_exec, ;, "Sup_FRP || ON_OFF ", "", "init", "spawn_sources", "tr_0", "rpg_mgr [init -> spawn_sources : Sup_FRP || ON_OFF  / ]")
				FSM_CASE_TRANSIT (1, 2, state2_enter_exec, ;, "SHOT_NOISE", "", "init", "FSNDP_init", "tr_3", "rpg_mgr [init -> FSNDP_init : SHOT_NOISE / ]")
				}
				/*---------------------------------------------------------*/



			/** state (spawn_sources) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "spawn_sources", state1_enter_exec, "rpg_mgr [spawn_sources enter execs]")
				FSM_PROFILE_SECTION_IN ("rpg_mgr [spawn_sources enter execs]", state1_enter_exec)
				{
				/* Spawn M children that will represent the independent packet sources.	*/
				/* After creating these M children the parent process will be done with	*/
				/* its processing.														*/ 
				for (i = 0; i < num_sources; i++)
					{
					/* Choose the child process based on the type of the point process.	*/
					if ((type >= RpgC_ExpON_PowOFF_PP) && (type <= RpgC_PowON_PowOFF_PP))
						source_prh = op_pro_create ("rpg_onoff_source", OPC_NIL);
					else
						source_prh = op_pro_create ("rpg_source", OPC_NIL);
				
					/* Spawn the child process.											*/
					op_pro_invoke (source_prh, process_state_ptr);
					}
				}
				FSM_PROFILE_SECTION_OUT (state1_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"rpg_mgr")


			/** state (spawn_sources) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "spawn_sources", "rpg_mgr [spawn_sources exit execs]")


			/** state (spawn_sources) transition processing **/
			FSM_TRANSIT_MISSING ("spawn_sources")
				/*---------------------------------------------------------*/



			/** state (FSNDP_init) enter executives **/
			FSM_STATE_ENTER_FORCED (2, "FSNDP_init", state2_enter_exec, "rpg_mgr [FSNDP_init enter execs]")
				FSM_PROFILE_SECTION_IN ("rpg_mgr [FSNDP_init enter execs]", state2_enter_exec)
				{
				/* Load the distribution that will be used to determine the durations	*/
				/* of the flows.														*/
				if (type == RpgC_F_FSNDP_EF_PP)
					/* The shot-noise process has an exponential filter. Hence we will	*/
					/* use exponential distribution for flow durations.					*/
					process_state_ptr->flow_dur_dist_ptr = oms_dist_load ("exponential", average_flow_duration, 0.0);
				else
					/* The process has a fractal filter. Use pareto for flow durations.	*/
					process_state_ptr->flow_dur_dist_ptr = oms_dist_load ("smoothed pareto", process_state_ptr->location_parameter, process_state_ptr->shape_parameter);
				
				/* Packet generation within the flows will be handled by child			*/
				/* processes. Create the lists that will keep the record of these		*/
				/* processes and the indexes of idling ones since they will re-used.	*/
				flow_child_prh_lptr   = op_prg_list_create ();
				idle_child_index_lptr = op_prg_list_create (); 
				
				/* In case we are using Shot-Noise processes with power-law input 		*/
				/* process, then we still need to get the parameters for this input		*/
				/* process.																*/
				if (type != RpgC_H_FSNDP_PP)
					{
					/* Get the object id of the sub-compound attribute.					*/
					op_ima_obj_attr_get (arrival_proc_objid, "Input Sup-FRP Parameters",  &in_proc_params_comp_objid);
				
					/* Make sure that at least one set of input parameters exists. If	*/
					/* there are multiple rows, we will ignore the ones below the first.*/
					if (op_topo_child_count (in_proc_params_comp_objid, OPC_OBJTYPE_GENERIC) == 0)
						op_sim_end ("Error: Missing input parameters for input Sup-FRP point process",
									"of the Shot-Noise process (F-FSNDP) configured on this node.","","");
				
					/* Get the input parameters.										*/
					in_proc_params_objid = op_topo_child (in_proc_params_comp_objid, OPC_OBJTYPE_GENERIC, 0);
					op_ima_obj_attr_get (in_proc_params_objid, "Hurst Parameter",          &hurst_parameter);
					op_ima_obj_attr_get (in_proc_params_objid, "Fractal Onset Time Scale", &fractal_onset_time_scale);
				
					/* Using the input parameters, compute the parameters of the		*/
					/* Superposition FRP (Fractal-Rate Process), which we will use as	*/
					/* the input process of the rectengular filter.						*/	
					rpg_F_FSNDP_input_process_parameters_compute (average_arrival_rate, hurst_parameter, fractal_onset_time_scale, average_flow_duration, type,
													   &num_sources, &location_parameter, &shape_parameter, &exp_rate);
				
					/* Spawn the child processes that will represent independent		*/
					/* sources of our Sup-FRP input process. Each input from these		*/
					/* child processes will indicate the start of a flow for us.		*/
				
					/* Update the data block shared with the child processes. We can	*/
					/* safely overwrite the location and shape parameter values since	*/
					/* we have already used them above to load the pareto distribution	*/
					/* that will be used for flow duration computation.					*/
					process_state_ptr->location_parameter = location_parameter;
					process_state_ptr->shape_parameter    = shape_parameter;	
				
					/* Create the sources by spawning the child processes.				*/ 
					for (i = 0; i < num_sources; i++)
						{
						/* Create the child process.									*/
						source_prh = op_pro_create ("rpg_source", OPC_NIL);
				
						/* And invoke it.												*/
						op_pro_invoke (source_prh, process_state_ptr);
						}
					}
				
				else
					{
					/* We are using an exponential input process instead. Then we, not	*/
					/* child processes, generate the interrupts that will indicate the	*/
					/* input arrivals.													*/
				
					/* Load the exponential distribution that will be used to determine	*/
					/* the input arrivals.												*/
					in_proc_dist_ptr = oms_dist_load ("exponential", 1.0 / average_arrival_rate, 0.0);
				
					/* Schedule the arrival of the first flow.							*/
					op_intrpt_schedule_self (op_sim_time () + oms_dist_outcome (in_proc_dist_ptr), RPGC_FLOW_START);
					}
				}
				FSM_PROFILE_SECTION_OUT (state2_enter_exec)

			/** state (FSNDP_init) exit executives **/
			FSM_STATE_EXIT_FORCED (2, "FSNDP_init", "rpg_mgr [FSNDP_init exit execs]")


			/** state (FSNDP_init) transition processing **/
			FSM_TRANSIT_FORCE (3, state3_enter_exec, ;, "default", "", "FSNDP_init", "generate_flows", "tr_9", "rpg_mgr [FSNDP_init -> generate_flows : default / ]")
				/*---------------------------------------------------------*/



			/** state (generate_flows) enter executives **/
			FSM_STATE_ENTER_UNFORCED (3, "generate_flows", state3_enter_exec, "rpg_mgr [generate_flows enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (7,"rpg_mgr")


			/** state (generate_flows) exit executives **/
			FSM_STATE_EXIT_UNFORCED (3, "generate_flows", "rpg_mgr [generate_flows exit execs]")
				FSM_PROFILE_SECTION_IN ("rpg_mgr [generate_flows exit execs]", state3_exit_exec)
				{
				/* Interrupts received in this state indicate either beginning or end	*/
				/* of the packet flows. In case of starting a new flow, we activate an	*/
				/* idling child process, or spawn a new one if none of them is idling,	*/
				/* which will handle the packet generation during the flow. In case of	*/
				/* flow end, we just change the status of the child process that was	*/
				/* handlign that flow to idle to be able to re-use it later.			*/
				if (FLOW_START)
					{
					/* Time to start a packet flow. Invoke a child process, which will	*/
					/* handle the packet generation during the flow. If all the child	*/
					/* processes we spawned are already busy, then spwan a new one.		*/
					if (op_prg_list_size (idle_child_index_lptr) == 0)
						{
						/* No idling child process. Hence we need a new one.			*/
						prh_ptr = (Prohandle *) op_prg_mem_alloc (sizeof (Prohandle));
						*prh_ptr = op_pro_create ("rpg_flow", OPC_NIL);
				
						/* Insert the new child into the flow processes list.			*/
						op_prg_list_insert (flow_child_prh_lptr, prh_ptr, OPC_LISTPOS_TAIL);
				
						/* Update the fields of the data structure that is shared		*/
						/* between parent and child processes.							*/
						process_state_ptr->child_index  = op_prg_list_size (flow_child_prh_lptr) - 1;
						process_state_ptr->filter_height = oms_dist_outcome (filter_height_dist_ptr);
				
						/* Invoke the flow child process.								*/
						op_pro_invoke (*prh_ptr, process_state_ptr);
						}
					else
						{
						/* We have some idling child process that we can re-use. Get	*/
						/* the index of one of them.									*/
						index_ptr = (int *) op_prg_list_remove (idle_child_index_lptr, OPC_LISTPOS_HEAD);
				
						/* Update the fields of the data structure that is shared		*/
						/* between parent and child processes.							*/
						process_state_ptr->filter_height = oms_dist_outcome (filter_height_dist_ptr);
				
						/* Invoke the flow child process.								*/
						prh_ptr = (Prohandle *) op_prg_list_access (flow_child_prh_lptr, *index_ptr);
						op_pro_invoke (*prh_ptr, process_state_ptr);
				
						/* Free the memory occupied by the list element.				*/
						op_prg_mem_free (index_ptr);
						}
				
					/* Update the flow arrival statistic.								*/
					op_stat_write (flow_arrival_hndl, 1.0);
					op_stat_write (flow_arrival_hndl, 0.0);
				
					/* If we are using an exponential process for flow arrivals then	*/
					/* schedule the start of the next flow.								*/
					if (process_state_ptr->type == RpgC_H_FSNDP_PP)
						op_intrpt_schedule_self (op_sim_time () + oms_dist_outcome (in_proc_dist_ptr), RPGC_FLOW_START);
					}
				
				else if (FLOW_END)
					{
					/* One of our child process completed a packet flow period and		*/
					/* notified us with a process interrupt. The code of the interrupt	*/
					/* contains the index of the child process. Get this information.	*/
					index_ptr = (int *) op_prg_mem_alloc (sizeof (int));
					*index_ptr = op_intrpt_code ();
				
					/* Insert the index number of the child process into the list of 	*/
					/* idling process so that we can re-use it later for another flow.	*/
					op_prg_list_insert (idle_child_index_lptr, index_ptr, OPC_LISTPOS_TAIL);
					}
				}
				FSM_PROFILE_SECTION_OUT (state3_exit_exec)


			/** state (generate_flows) transition processing **/
			FSM_TRANSIT_ONLY ((FLOW_START || FLOW_END), 3, state3_enter_exec, ;, generate_flows, "FLOW_START || FLOW_END", "", "generate_flows", "generate_flows", "tr_11", "rpg_mgr [generate_flows -> generate_flows : FLOW_START || FLOW_END / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"rpg_mgr")
		}
	}




void
_op_rpg_mgr_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_rpg_mgr_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_rpg_mgr_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_rpg_mgr_svar function. */
#undef process_state_ptr
#undef in_proc_dist_ptr
#undef filter_height_dist_ptr
#undef flow_child_prh_lptr
#undef idle_child_index_lptr
#undef flow_arrival_hndl
#undef dispatch_info_ptr
#undef traffic_gen_params_objid

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_rpg_mgr_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_rpg_mgr_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (rpg_mgr)",
		sizeof (rpg_mgr_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_rpg_mgr_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	rpg_mgr_state * ptr;
	FIN_MT (_op_rpg_mgr_alloc (obtype))

	ptr = (rpg_mgr_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "rpg_mgr [init enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_rpg_mgr_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	rpg_mgr_state		*prs_ptr;

	FIN_MT (_op_rpg_mgr_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (rpg_mgr_state *)gen_ptr;

	if (strcmp ("process_state_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->process_state_ptr);
		FOUT
		}
	if (strcmp ("in_proc_dist_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->in_proc_dist_ptr);
		FOUT
		}
	if (strcmp ("filter_height_dist_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->filter_height_dist_ptr);
		FOUT
		}
	if (strcmp ("flow_child_prh_lptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->flow_child_prh_lptr);
		FOUT
		}
	if (strcmp ("idle_child_index_lptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->idle_child_index_lptr);
		FOUT
		}
	if (strcmp ("flow_arrival_hndl" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->flow_arrival_hndl);
		FOUT
		}
	if (strcmp ("dispatch_info_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->dispatch_info_ptr);
		FOUT
		}
	if (strcmp ("traffic_gen_params_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->traffic_gen_params_objid);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

