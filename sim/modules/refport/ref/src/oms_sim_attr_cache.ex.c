/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/utilities/oms/oms_sim_attr_cache.ex.c (3242 bytes, 126 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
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
#include <oms_sim_attr_cache.h>

/***** (ECP) Externally Callable Procedures *****/

DLLEXPORT char*
Oms_Sim_Attr_Net_Name_Get (void)
	{
	static char*	sim_attr_val = OPC_NIL;
	char			tmp_val [1024];
	char*			val_copy = OPC_NIL;
	
	/** This function gets and caches the simulation attribute: 	**/
	/** net_name. This function does not return file extensions.	**/	
	/** User is responsible for destroying memory of return ref.	**/
	FIN (Oms_Sim_Attr_Net_Name_Get ());
	
	/* Check if the sim attr has already been read */
	if (sim_attr_val == OPC_NIL)
		{
		/* Check if the attr exists */
		if (op_ima_sim_attr_get (OPC_IMA_STRING, "net_name", &tmp_val) == OPC_COMPCODE_SUCCESS)
			{
			/* Alloc memory to store the value */
			sim_attr_val = (char*) op_prg_mem_alloc (strlen (tmp_val) +1);
			
			/* Save the value */
			strcpy (sim_attr_val, tmp_val);
			}
		}
	
	if (sim_attr_val != OPC_NIL)
		{
		/* Allocate memory for the copy */
		val_copy = (char*) op_prg_mem_alloc (strlen (sim_attr_val) + 1);
			
		/* Create the copy */
		strcpy (val_copy, sim_attr_val);
		}
	
	FRET (val_copy);
   	} /* End oms_sim_attr_net_name_get () */

DLLEXPORT const char*
Oms_Sim_Attr_Run_Name_Get (void)
	{
	static char*	sim_attr_val = OPC_NIL;
	char			tmp_val [1024];

	/** This function obtains the run-name. It is of format			**/
	/** <project>-<scenario>-DES-#. 								**/	
	FIN (Oms_Sim_Attr_Run_Name_Get ());
	
	/* Check if the sim attr has already been read */
	if (sim_attr_val == OPC_NIL)
		{
		/* Check if the attr exists */
		if (op_sim_info_get (OPC_STRING, OPC_SIM_INFO_OUTPUT_FILE_NAME, &tmp_val) == OPC_COMPCODE_SUCCESS)
			{
			/* Alloc memory to store the value */
			sim_attr_val = (char*) op_prg_mem_alloc (strlen (tmp_val) +1);

			/* Save the value */
			strcpy (sim_attr_val, tmp_val);
			}
		}
	
	FRET (sim_attr_val);
   	} /* End oms_sim_attr_run_name_get */


DLLEXPORT double	
Oms_Sim_Attr_Duration_Get (void)
	{
	static double sim_duration = OPC_DBL_INVALID;
	double	tmp_val;
	
	/* Obtain simulation duration */

	FIN (Oms_Sim_Attr_Duration_Get (void));
	
	if (sim_duration == OPC_DBL_INVALID)
		{
		if (op_ima_sim_attr_exists ("duration") &&
			(op_ima_sim_attr_get (OPC_IMA_DOUBLE, "duration", &tmp_val) == OPC_COMPCODE_SUCCESS))
			{
			sim_duration = tmp_val;
			}
		}
	
	FRET (sim_duration);
	} /*End of oms_sim_attr_duration_get */

DLLEXPORT double
Oms_Sim_Attr_Traffic_Scaling_Get (void)
	{
	static double traffic_scaling_factor = -1;
	double tmp_val;
	FIN (Oms_Sim_Attr_Traffic_Scaling_Get (void));

	if (traffic_scaling_factor == -1)
		{
		if (op_ima_sim_attr_exists ("Traffic Scaling Factor") &&
			(op_ima_sim_attr_get (OPC_IMA_DOUBLE, "Traffic Scaling Factor", &tmp_val) == OPC_COMPCODE_SUCCESS))
			{
			traffic_scaling_factor = tmp_val;
			}
		}
	
	if (traffic_scaling_factor == -1)
		FRET (1.0);

	FRET (traffic_scaling_factor);
	}
