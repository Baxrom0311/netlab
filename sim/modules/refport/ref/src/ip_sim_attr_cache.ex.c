/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/ip/ip_sim_attr_cache.ex.c (5230 bytes, 173 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* ip_sim_attr_cache.ex.c */
/* C file for IP Model Suite support functions strictly for the IP level models. */
/* These functions read and cache simulation attributes to improve efficiency.   */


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
#include <string.h>
#include <ip_sim_attr_cache.h>
#include <oms_sim_attr_cache.h>
#include <oms_pr.h>

/***** Constants *****/
#define		IPC_IGMP_SIM_EFF_DEFAULT		OPC_TRUE
#define		IPC_ARP_SIM_EFF_DEFAULT			OPC_TRUE
#define		IPC_RTE_IMPORT_EXPORT_DEFAULT	0

/***** Procedures *****/

const char*
ip_net_name_sim_attr_get (Boolean trace_active)
	{
	const char*	net_name_val = OPC_NIL;
	
	/* This function gets and caches the simulation attribute: 	*/
	/* net_name													*/
	FIN (ip_net_name_sim_attr_get ());
	
	/* Obtain the simulation attribute -- network name */
	net_name_val = Oms_Sim_Attr_Net_Name_Get ();
	
	/* Report error if unable to obtain net_name */
	if ((net_name_val == OPC_NIL) && (trace_active))
		op_prg_odb_print_major ("Unable to obtain simulation attribute: net_name", OPC_NIL);
	
	FRET (net_name_val);
   	} /* End ip_net_name_sim_attr_get () */

const char*
ip_run_name_sim_attr_get (Boolean trace_active)
	{
	const char*	net_name_val = OPC_NIL;

	/* This function gets the cached run-name	*/	
	FIN (ip_run_name_sim_attr_get ());
	
	/* Obtain the simulation attribute -- network name */
	net_name_val = Oms_Sim_Attr_Run_Name_Get ();
	
	/* Report error if unable to obtain net_name */
	if ((net_name_val == OPC_NIL) && (trace_active))
		op_prg_odb_print_major ("Unable to obtain simulation attribute: run name", OPC_NIL);
	
	FRET (net_name_val);
   	} /* End ip_run_name_sim_attr_get () */

Boolean
ip_igmp_sim_eff_sim_attr_get (Boolean trace_active)
	{
	static 	Boolean		sim_attr_val 			= IPC_IGMP_SIM_EFF_DEFAULT;
	static 	Boolean	   	val_already_obtained 	= OPC_FALSE;
	
	/* This function gets and caches the simulation attribute: 	*/
	/* IGMP Sim Efficiency		 								*/
	FIN (ip_igmp_sim_eff_sim_attr_get ());
	
	/* Check if the sim attr has already been read */
	if ( ! val_already_obtained )
		{
		/* Reset flag */
		val_already_obtained = OPC_TRUE;
		
		/* Check if the attr exists */
		if (! op_ima_sim_attr_exists ("IGMP Sim Efficiency") ||
			! op_ima_sim_attr_get (OPC_IMA_TOGGLE, "IGMP Sim Efficiency", &sim_attr_val))
			{
			/* Print an error message */
			if (trace_active)
				op_prg_odb_print_major ("Unable to obtain simulation attribute: IGMP Sim Efficiency", OPC_NIL);
			}
		}
	
	FRET (sim_attr_val);
   	} /* End ip_igmp_sim_eff_sim_attr_get () */


int
ip_rte_imp_exp_sim_attr_get (Boolean trace_active)
	{
	static 	int				sim_attr_val 			= IPC_RTE_IMPORT_EXPORT_DEFAULT;
	static 	Boolean	   		val_already_obtained 	= OPC_FALSE;
	
	/* This function gets and caches the simulation attribute: 	*/
	/* IP Routing Table Export/Import							*/
	FIN (ip_rte_imp_exp_sim_attr_get ());
	
	/* Check if the sim attr has already been read */
	if ( ! val_already_obtained )
		{
		/* Reset flag */
		val_already_obtained = OPC_TRUE;
		
		/* Check if the attr exists */
		if (! op_ima_sim_attr_exists ("IP Routing Table Export/Import") ||
			! op_ima_sim_attr_get (OPC_IMA_INTEGER, "IP Routing Table Export/Import", &sim_attr_val))
			{
			/* Print an error message */
			if (trace_active)
				op_prg_odb_print_major ("Unable to obtain simulation attribute: IP Routing Table Export/Import", OPC_NIL);
			}
		}
	
	FRET (sim_attr_val);
   	} /* End ip_rte_imp_exp_sim_attr_get () */

Boolean
ip_arp_sim_eff_sim_attr_get (Boolean trace_active)
	{
	static 	Boolean		sim_attr_val 			= IPC_ARP_SIM_EFF_DEFAULT;
	static 	Boolean	   	val_already_obtained 	= OPC_FALSE;
	List 			pr_list;

	/* This function gets and caches the simulation attribute: 	*/
	/* ARP Sim Efficiency		 				*/
	FIN (ip_arp_sim_eff_sim_attr_get ());
	
	/* Check if the sim attr has already been read */
	if (!val_already_obtained )
		{
		/* Reset flag */
		val_already_obtained = OPC_TRUE;

		/* Check if the attr exists */
		if (! op_ima_sim_attr_exists ("ARP Sim Efficiency") ||
			! op_ima_sim_attr_get (OPC_IMA_TOGGLE, "ARP Sim Efficiency", &sim_attr_val))
			{
			/* Print an error message */
			if (trace_active)
				op_prg_odb_print_major (
					"Unable to obtain simulation attribute: ARP Sim Efficiency", OPC_NIL);
			}

		/* Examine if a SITL node exists in the network	*/
		op_prg_list_init (&pr_list);
			
		/* Discover all processes, which publishes an attribute SITL_Interaction	*/
		oms_pr_process_discover (OPC_OBJID_INVALID, &pr_list, 
			"SITL Interaction", OMSC_PR_NUMBER, 1.0, OPC_NIL);
		
		/* If a SITL gateway exists in the network, disable ARP Simulation Efficiency */
		if (op_prg_list_size (&pr_list) != 0)
			sim_attr_val = OPC_FALSE;
			
		/* empty the discovery list */
		while (op_prg_list_size (&pr_list))
			op_prg_list_remove (&pr_list, OPC_LISTPOS_HEAD);
		}
	
	FRET (sim_attr_val);
   	} /* End ip_arp_sim_eff_sim_attr_get () */



