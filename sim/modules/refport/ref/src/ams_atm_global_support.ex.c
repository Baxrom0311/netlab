/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/atm/ams_atm_global_support.ex.c (10228 bytes, 405 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* ams_atm_global_support.ex.c */

/****************************************/
/*		Copyright (c) 1987-2008			*/
/*		by OPNET Technologies, Inc.		*/
/*		(A Delaware Corporation)		*/
/*	7255 Woodmont Av., Suite 250  		*/
/*     Bethesda, MD 20814, U.S.A.       */
/*			All Rights Reserved.		*/
/****************************************/


/***** Includes *****/
#include <opnet.h>
#include <ams_atm_interfaces_v3.h>

/*----- (SECTION - GLOBAL VARIABLE DECLARATIONS)------------------*/
/* Following variables are visible to functions in this file only */
/* An external function needs to call xxx_get () functions in this*/
/* file to obtain reference to following variables.				  */
/*----------------------------------------------------------------*/

/* This flag is set to export the ATM VC Routes	*/
static Boolean		atm_vc_routes_export = OPC_FALSE;

/* This flag is set to export the ATM SPVX Routed connections	*/
static Boolean		atm_spvx_routed_conn_export = OPC_FALSE;

/* This flag is set to export the ATM SPVX Unrouted connections	*/
static Boolean		atm_spvx_unrouted_conn_export = OPC_FALSE;

/* This flag is set to record the ATM VC 	*/
/* routes to be able to display the routes	*/
/* using the protocols menu					*/
static Boolean		atm_vc_record_routes = OPC_TRUE;

/* Total number of calls attempted to be setup in the network	*/
static int			calls_attempted_global_count = 0;

/* Total number of calls rejected in the network	*/
static int			calls_rejected_global_count = 0;

/* Type of setup mode for SPVX connections	*/
static int			spvx_setup_mode;

/* Flag to indicate whether to print out the SPVX	*/
/* setup order according to the demand sequence		*/
static Boolean		spvx_demand_sequencing_output = OPC_FALSE;

/* Flag to indicate that the routing simulation		*/
/* efficiency log message has been written			*/
static Boolean		routing_sim_efficiency_log_flag = OPC_FALSE;

/* Flag to indicate that no per-VC queues exist if	*/
/* the VSVD mode is ON, on a node.					*/
static Boolean		per_vc_with_vsvd_mode_required_log_flag = OPC_FALSE;

/* Flag to indicate that all the demands have been parsed	*/
/* by an ATM Config node (in case there are multiple)		*/
static Boolean		demands_parsed_flag = OPC_FALSE;



/***** Procedures *****/

ATMC_EXPORT void
ams_atm_vc_routes_export_set (Boolean export_flag)
	{
	/** This function sets the flag to export	**/
	/** the ATM VC Routes to a GDF file			**/
	FIN (ams_atm_vc_routes_export_set (<args>));
	
	atm_vc_routes_export = export_flag;
	
	FOUT;
	}


ATMC_EXPORT Boolean
ams_atm_vc_routes_export_get ()
	{
	/** This function returns the flag to 		**/
	/** export the ATM VC Routes to a GDF file	**/
	FIN (ams_atm_vc_routes_export_get ());
	
	FRET (atm_vc_routes_export);
	}
	

ATMC_EXPORT void
ams_atm_spvx_routed_conn_export_set (Boolean export_flag)
	{
	/** This function sets the flag to export	**/
	/** the ATM SPVX Routed Connections			**/
	FIN (ams_atm_spvx_routed_conn_export_set (<args>));
	
	atm_spvx_routed_conn_export = export_flag;
	
	FOUT;
	}


ATMC_EXPORT Boolean
ams_atm_spvx_routed_conn_export_get ()
	{
	/** This function returns the flag to 		**/
	/** export the ATM SPVX Routed Connections	**/
	FIN (ams_atm_spvx_routed_conn_export_get ());
	
	FRET (atm_spvx_routed_conn_export);
	}

	
ATMC_EXPORT void
ams_atm_spvx_unrouted_conn_export_set (Boolean export_flag)
	{
	/** This function sets the flag to export	**/
	/** the ATM SPVX Unrouted Connections			**/
	FIN (ams_atm_spvx_unrouted_conn_export_set (<args>));
	
	atm_spvx_unrouted_conn_export = export_flag;
	
	FOUT;
	}


ATMC_EXPORT Boolean
ams_atm_spvx_unrouted_conn_export_get ()
	{
	/** This function returns the flag to 		**/
	/** export the ATM SPVX Unrouted Connections**/
	FIN (ams_atm_spvx_unrouted_conn_export_get ());
	
	FRET (atm_spvx_unrouted_conn_export);
	}


ATMC_EXPORT void
ams_atm_record_routes_set (Boolean export_flag)
	{
	/** This function sets the flag to record	**/
	/** the ATM VC routes taken					**/
	FIN (ams_atm_record_routes_set (<args>));
	
	atm_vc_record_routes = export_flag;
	
	FOUT;
	}


ATMC_EXPORT Boolean
ams_atm_record_routes_get ()
	{
	/** This function returns the flag to 	**/
	/** record the ATM VC routes taken		**/	
	FIN (ams_atm_record_routes_get ());
	
	FRET (atm_vc_record_routes);
	}


ATMC_EXPORT void
ams_atm_total_calls_attempted_increment ()
	{
	/** This function increments the total	**/
	/** number of calls attempted			**/
	FIN (ams_atm_total_calls_attempted_increment ());
	
	calls_attempted_global_count++;
	
	FOUT;
	}


ATMC_EXPORT int
ams_atm_total_calls_attempted_get ()
	{
	/** This function returns the total	**/
	/** number of calls attempted		**/
	FIN (ams_atm_total_calls_attempted_get ());
	
	FRET (calls_attempted_global_count);
	}


ATMC_EXPORT void
ams_atm_total_calls_rejected_increment ()
	{
	/** This function increments the total	**/
	/** number of calls rejected			**/
	FIN (ams_atm_total_calls_rejected_increment ());
	
	calls_rejected_global_count++;
	
	FOUT;
	}


ATMC_EXPORT int
ams_atm_total_calls_rejected_get ()
	{
	/** This function returns the total 	**/
	/** number of calls rejected			**/
	FIN (ams_atm_total_calls_rejected_get ());
	
	FRET (calls_rejected_global_count);
	}


ATMC_EXPORT void
ams_atm_spvx_setup_mode_set (int mode)
	{
	/** This function sets the type of SPVX	**/
	/** setup mode of the SPVX connections	**/
	FIN (ams_atm_spvx_setup_mode_set (int));
	
	spvx_setup_mode = mode;
	
	FOUT;
	}


ATMC_EXPORT int
ams_atm_spvx_setup_mode_get ()
	{
	/** This function returns the type of SPVX	**/
	/** setup mode of the SPVX connections		**/
	FIN (ams_atm_spvx_setup_mode_set (<args>));
	
	FRET (spvx_setup_mode);
	}


ATMC_EXPORT void
ams_atm_spvx_demand_seq_log_export_set (Boolean output)
	{
	/** This function sets the flag as to	**/
	/** whether export the order of the		**/
	/** SPVX setup to a log					**/
	FIN (ams_atm_spvx_demand_seq_log_export_set (<args>));
	
	spvx_demand_sequencing_output = output;
	
	FOUT;
	}


ATMC_EXPORT Boolean
ams_atm_spvx_demand_seq_log_export_get ()
	{
	/** This function returns the flag as 	**/
	/** to whether export the order of the	**/
	/** SPVX setup to a log					**/
	FIN (ams_atm_spvx_demand_seq_log_export_get ());
	
	FRET (spvx_demand_sequencing_output);
	}

ATMC_EXPORT void
ams_atm_rte_sim_eff_log_set (Boolean export_flag)
	{
	/** This function sets the flag to indicate	**/
	/** whether the log has been written		**/
	FIN (ams_atm_rte_sim_eff_log_set (<args>));
	
	routing_sim_efficiency_log_flag = export_flag;
	
	FOUT;
	}


ATMC_EXPORT Boolean
ams_atm_rte_sim_eff_log_get ()
	{
	/** This function returns the flag to indicate	**/
	/** whether the log has been written.			**/
	FIN (ams_atm_rte_sim_eff_log_get ());
	
	FRET (routing_sim_efficiency_log_flag);
	}


ATMC_EXPORT void
ams_atm_per_vc_with_vsvd_mode_log_set (Boolean export_flag)
	{
	/** This function sets the flag to indicate	**/
	/** whether the log has been written		**/
	FIN (ams_atm_per_vc_with_vsvd_mode_log_set (<args>));
	
	per_vc_with_vsvd_mode_required_log_flag = export_flag;
	
	FOUT;
	}


ATMC_EXPORT Boolean
ams_atm_per_vc_with_vsvd_mode_log_get ()
	{
	/** This function returns the flag to indicate	**/
	/** whether the log has been written.			**/
	FIN (ams_atm_per_vc_with_vsvd_mode_log_get ());
	
	FRET (per_vc_with_vsvd_mode_required_log_flag);
	}


ATMC_EXPORT void
ams_atm_demands_parsed_flag_set (void)
	{
	/** Sets the flag to true to indicate	**/
	/** that all the demands have been		**/
	/** parsed. This is so that if there	**/
	/** are multiple ATM config nodes, only	**/
	/** the first one parses the demands	**/
	FIN (ams_atm_demands_parsed_flag_set (void));
	
	demands_parsed_flag = OPC_TRUE;
	
	FOUT;
	}
	

ATMC_EXPORT Boolean
ams_atm_demands_parsed_flag_get (void)
	{
	/** Returns the demands parsed flag	**/
	FIN (ams_atm_demands_parsed_flag_get (void));
	
	FRET (demands_parsed_flag);
	}


ATMC_EXPORT void
ams_atm_check_missing_spvx_conf (void)
	{
	static Boolean 	first_time_check = OPC_TRUE; 
	List  			proc_record_handle_list; 
	int 			total_conn_num, i; 
	Objid 			conn_objid; 
   	char			read_str [50]; 
	
	/* Check whether an instance of the process "oms_atm_spvx_conf" */
	/* has registered with the model-wide process_registry. If no   */
	/* such process registered, we will print a warning in the log. */
	FIN(ams_atm_check_missing_spvx_conf ()); 
	
	/* Prevent the look-up for being unncessarily repeated */
	if (first_time_check == OPC_TRUE)
		{
		/* Look if there are any ATM VCs setup in this network */
		total_conn_num = op_topo_object_count (OPC_OBJTYPE_DEMAND_CONN); 
		
		if (total_conn_num > 0)
			{
			/* There are some connection demands in the network - */
			/* some of them may be ATM VCs ... */
			
			/* Check if the oms_atm_spvx_conf process model has */ 
			/* registered with the model-wide registry.         */
			op_prg_list_init (&proc_record_handle_list);			
			oms_pr_process_discover (OPC_OBJID_INVALID, &proc_record_handle_list, 
				"process name", OMSC_PR_STRING, "oms_atm_spvx_conf", OPC_NIL); 
			
			if (op_prg_list_size (&proc_record_handle_list) > 0)
				{
				/* There is at least one instance of the  */
				/* oms_atm_spvx_conf process model in the */ 
				/* network, so no further action is taken */
				
				first_time_check = OPC_FALSE; 
				}
			else
				{
				/* There is no instance of the oms_atm_spvx_conf */
				/* process model in the network. In case such an */
				/* instance is needed (i.e. if there are any ATM */
				/* VCs to parse), a warning will be logged.      */
				
				/* Check if there are any ATM VCs to parse */
				for (i = 0; i < total_conn_num; i++)
					{
					conn_objid = op_topo_object (OPC_OBJTYPE_DEMAND_CONN, i); 
					op_ima_obj_attr_get (conn_objid, "technology", read_str);
					if (strstr(read_str, "ATM") != NULL)
						{
						/* Found at least one ATM VC */
						ams_atm_missing_spvx_conf_log_write (); 	
						break; 
						}
					}
				}
			
			/* Free the list used to discover oms_atm_spvx_conf processes */
			while (op_prg_list_size (&proc_record_handle_list) > 0)
				op_prg_list_remove (&proc_record_handle_list, OPC_LISTPOS_HEAD);
				
			}
		
		/* Avoid unnecessarily repeating this check */
		first_time_check = OPC_FALSE; 
		}
	
	FOUT; 
	}

