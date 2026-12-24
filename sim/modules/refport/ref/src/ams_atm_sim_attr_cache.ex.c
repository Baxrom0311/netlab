/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/atm/ams_atm_sim_attr_cache.ex.c (8878 bytes, 292 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* ams_atm_sim_attr_cache.ex.c */
/* C file for ATM Model Suite support functions strictly for the ATM level models. */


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
#include <stdlib.h>
#include <ams_atm_interfaces_v3.h>
#include <ams_atm_sim_attr_cache.h>
#include <oms_sim_attr_cache.h>

/***** Constants *****/
#define		AMSC_DYN_RTE_PTOTOCOL_DEFAULT		AmsC_Rte_Protocol_DVDR
#define		AMSC_ATM_SIM_EFF_DEFAULT		   	OPC_FALSE
#define		AMSC_ATM_SSCOP_SIM_EFF_DEFAULT	   	OPC_FALSE
#define		AMSC_COMPOUND_CELL_DEFAULT		   	OPC_FALSE
#define		AMSC_ATM_VC_RTE_EXPORT_DEFAULT		OPC_FALSE
#define		AMSC_ATM_SIM_DURATION_DEFAULT		1000.0
#define		AMSC_ATM_RTE_STOP_TIME_DEFAULT		80.0
/***** Procedures *****/

double
ams_atm_rte_stop_time_sim_attr_get (Boolean trace_active)
	{
	static 	double	sim_attr_val 			= -1.0; 
	
	/* This function gets and caches the simulation attribute: 	*/
	/* ATM Routing Stop Time	 								*/
	FIN (ams_atm_rte_stop_time_sim_attr_get ());
	
	/* Check if the sim attr has already been read */
	if (sim_attr_val == -1.0)
		{
		/* Check if the attr exists */
		if (! op_ima_sim_attr_exists ("ATM Routing Stop Time") ||
			! op_ima_sim_attr_get (OPC_IMA_DOUBLE, "ATM Routing Stop Time", &sim_attr_val))
			{
			sim_attr_val = AMSC_ATM_RTE_STOP_TIME_DEFAULT;
			
			/* Print an error message */
			if (trace_active)
				op_prg_odb_print_major ("Unable to obtain simulation attribute: ATM Routing Stop Time", OPC_NIL);
			}
		}
	
	FRET (sim_attr_val);
   	} /* End ams_atm_rte_stop_time_sim_attr_get () */


double
ams_atm_sim_duration_sim_attr_get (Boolean trace_active)
	{
	double	sim_attr_val = -1.0;
	
	/* This function gets and caches the simulation attribute: 	*/
	/* duration					 								*/
	FIN (ams_atm_sim_duration_sim_attr_get ());

	sim_attr_val = Oms_Sim_Attr_Duration_Get ();
	
	if (sim_attr_val == OPC_DBL_INVALID)
		{
		sim_attr_val = AMSC_ATM_SIM_DURATION_DEFAULT;
		
		if (trace_active)
			op_prg_odb_print_major ("Unable to obtain simulation attribute: duration", OPC_NIL);
		}
	
	FRET (sim_attr_val);
   	} /* End ams_atm_sim_duration_sim_attr_get () */


Boolean
ams_atm_vc_rte_sim_attr_get (Boolean trace_active)
	{
	static 	Boolean		sim_attr_val 			= AMSC_ATM_VC_RTE_EXPORT_DEFAULT;
	static 	Boolean	   	val_already_obtained 	= OPC_FALSE;
	
	/* This function gets and caches the simulation attribute: 	*/
	/* ATM VC Routes Export		 								*/
	FIN (ams_atm_vc_rte_sim_attr_get ());
	
	/* Check if the sim attr has already been read */
	if ( ! val_already_obtained )
		{
		/* Reset flag */
		val_already_obtained = OPC_TRUE;
		
		/* Check if the attr exists */
		if (! op_ima_sim_attr_exists ("ATM VC Routes Export") ||
			! op_ima_sim_attr_get (OPC_IMA_TOGGLE, "ATM VC Routes Export", &sim_attr_val))
			{
			/* Print an error message */
			if (trace_active)
				op_prg_odb_print_major ("Unable to obtain simulation attribute: ATM VC Routes Export", OPC_NIL);
			}
		}
	
	FRET (sim_attr_val);
   	} /* End ams_atm_vc_rte_sim_attr_get () */

Boolean              
ams_atm_addr_info_sim_attr_get (Boolean trace_active)
	{
	static 	Boolean		sim_attr_val 			= OPC_BOOLINT_DISABLED;
	static 	Boolean	   	val_already_obtained 	= OPC_FALSE;
	
	/* This function gets and caches the simulation attribute: 	*/
	/* ATM VC Routes Export		 								*/
	FIN (ams_atm_addr_info_sim_attr_get ());
	
	/* Check if the sim attr has already been read */
	if ( ! val_already_obtained )
		{
		/* Reset flag */
		val_already_obtained = OPC_TRUE;
		
		/* Check if the attr exists */
		if (! op_ima_sim_attr_exists ("ATM Address Information") ||
			! op_ima_sim_attr_get (OPC_IMA_TOGGLE, "ATM Address Information", &sim_attr_val))
			{
			/* Print an error message */
			if (trace_active)
				op_prg_odb_print_major ("Unable to obtain simulation attribute: ATM Address Information", OPC_NIL);
			}
		}
	
	FRET (sim_attr_val);
   	} /* End ams_atm_addr_info_sim_attr_get () */


Boolean
ams_atm_sscop_sim_eff_sim_attr_get (Boolean trace_active)
	{
	static 	Boolean		sim_attr_val 			= AMSC_ATM_SSCOP_SIM_EFF_DEFAULT;
	static 	Boolean	   	val_already_obtained 	= OPC_FALSE;
	
	/* This function gets and caches the simulation attribute: 	*/
	/* ATM SSCOP Sim Efficiency Mode		 								*/
	FIN (ams_atm_sscop_sim_eff_sim_attr_get ());
	
	/* Check if the sim attr has already been read */
	if ( ! val_already_obtained )
		{
		/* Reset flag */
		val_already_obtained = OPC_TRUE;
		
		/* Check if the attr exists */
		if (! op_ima_sim_attr_exists ("ATM SSCOP Sim Efficiency Mode") ||
			! op_ima_sim_attr_get (OPC_IMA_TOGGLE, "ATM SSCOP Sim Efficiency Mode", &sim_attr_val))
			{
			/* Print an error message */
			if (trace_active)
				op_prg_odb_print_major ("Unable to obtain simulation attribute: ATM SSCOP Sim Efficiency Mode", OPC_NIL);
			}
		}
	
	FRET (sim_attr_val);
   	} /* End ams_atm_sscop_sim_eff_sim_attr_get () */


AmsT_Rte_Protocol
ams_atm_DRP_sim_attr_get (Boolean trace_active)
	{
	static 	AmsT_Rte_Protocol	sim_attr_val 			= AMSC_DYN_RTE_PTOTOCOL_DEFAULT;
	static 	Boolean	   			val_already_obtained 	= OPC_FALSE;
	
	/* This function gets and caches the simulation attribute: 	*/
	/* ATM Dynamic Routing Protocol								*/
	FIN (ams_atm_DRP_sim_attr_get ());
	
	/* Check if the sim attr has already been read */
	if ( ! val_already_obtained )
		{
		/* Reset flag */
		val_already_obtained = OPC_TRUE;
		
		/* Check if the attr exists */
		if (! op_ima_sim_attr_exists ("ATM Dynamic Routing Protocol") ||
			! op_ima_sim_attr_get (OPC_IMA_INTEGER, "ATM Dynamic Routing Protocol", &sim_attr_val))
			{
			/* Print an error message */
			if (trace_active)
				op_prg_odb_print_major ("Unable to obtain simulation attribute: ATM Dynamic Routing Protocol", OPC_NIL);
			}
		}
	
	FRET (sim_attr_val);
   	} /* End ams_atm_DRP_sim_attr_get () */

Boolean
ams_atm_sim_eff_sim_attr_get (Boolean trace_active)
	{
	static 	Boolean		sim_attr_val 			= AMSC_ATM_SIM_EFF_DEFAULT;
	static 	Boolean	   	val_already_obtained 	= OPC_FALSE;
	
	/* This function gets and caches the simulation attribute: 	*/
	/* ATM_Sim_Efficiency		 								*/
	FIN (ams_atm_sim_eff_sim_attr_get ());
	
	/* Check if the sim attr has already been read */
	if ( ! val_already_obtained )
		{
		/* Reset flag */
		val_already_obtained = OPC_TRUE;
		
		/* Check if the attr exists */
		if (! op_ima_sim_attr_exists ("ATM_Sim_Efficiency") ||
			! op_ima_sim_attr_get (OPC_IMA_INTEGER, "ATM_Sim_Efficiency", &sim_attr_val))
			{
			/* Print an error message */
			if (trace_active)
				op_prg_odb_print_major ("Unable to obtain simulation attribute: ATM_Sim_Efficiency", OPC_NIL);
			}
		}
	
	FRET (sim_attr_val);
   	} /* End ams_atm_sim_eff_sim_attr_get () */


Boolean
ams_atm_compound_cell_sim_attr_get (Boolean trace_active)
	{
	static 	Boolean		sim_attr_val 			= AMSC_COMPOUND_CELL_DEFAULT;
	static 	Boolean	   	val_already_obtained 	= OPC_FALSE;
	
	/* This function gets and caches the simulation attribute: 	*/
	/* ATM_Sim_Efficiency		 								*/
	FIN (ams_atm_compound_cell_sim_attr_get ());
	
	/* Check if the sim attr has already been read */
	if ( ! val_already_obtained )
		{
		/* Reset flag */
		val_already_obtained = OPC_TRUE;
		
		/* Check if the attr exists */
		if (! op_ima_sim_attr_exists ("compound_cell_enabled") ||
			! op_ima_sim_attr_get (OPC_IMA_INTEGER, "compound_cell_enabled", &sim_attr_val))
			{
			/* Print an error message */
			if (trace_active)
				op_prg_odb_print_major ("Unable to obtain simulation attribute: compound_cell_enabled", OPC_NIL);
			}
		}
	
	FRET (sim_attr_val);
   	} /* End ams_atm_compound_cell_sim_attr_get () */


const char*
ams_atm_net_name_sim_attr_get (Boolean trace_active)
	{
	const char*	sim_attr_val = OPC_NIL;
	
	/* This function gets and caches the simulation attribute: 	*/
	/* ATM Dynamic Routing Protocol								*/
	FIN (ams_atm_net_name_sim_attr_get ());

	sim_attr_val = Oms_Sim_Attr_Net_Name_Get ();

	if ((sim_attr_val == OPC_NIL) && trace_active)
		op_prg_odb_print_major ("Unable to obtain simulation attribute: net_name", OPC_NIL);
			
	FRET (sim_attr_val);
   	} /* End ams_atm_net_name_sim_attr_get () */

const char*
ams_atm_run_name_sim_attr_get (Boolean trace_active)
	{
	const char*	sim_attr_val = OPC_NIL;
	
	/* This function gets and caches the simulation attribute: 	*/
	/* ATM Dynamic Routing Protocol								*/
	FIN (ams_atm_run_name_sim_attr_get ());

	sim_attr_val = Oms_Sim_Attr_Run_Name_Get ();

	if ((sim_attr_val == OPC_NIL) && trace_active)
		op_prg_odb_print_major ("Unable to obtain simulation attribute: run_name", OPC_NIL);
			
	FRET (sim_attr_val);
   	} /* End ams_atm_run_name_sim_attr_get () */
