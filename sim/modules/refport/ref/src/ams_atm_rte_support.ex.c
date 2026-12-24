/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/atm/ams_atm_rte_support.ex.c (4575 bytes, 149 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/****************************************/
/*      Copyright (c) 1987-2008         */
/*     by OPNET Technologies, Inc.		*/
/*      (A Delaware Corporation)        */
/*  7255 Woodmont Av., Suite 250       */
/*     Bethesda, MD 20814, U.S.A.       */
/*          All Rights Reserved.        */
/****************************************/

/***** Includes *****/
#include "opnet.h"
#include "ams_interfaces_v2.h"
#include "ams_atm_rte_support.h"
#include "ams_atm_interfaces_v3.h"
#include "ams_pk_support.h"
#include "ams_atm_api.h"

static void
ams_atm_rte_sup_error (const char* msg0, const char* msg1, const char* msg2);

AtmT_Dr_Route*
ams_atm_dr_route_list_query (AtmT_Dr_Route_Table_Handle route_table_hndl, AtmT_Dr_Node_Addr dest_node_addr)
	{
	int				i, num_routes;
	AtmT_Dr_Route*	route_ptr;

	
	FIN (ams_atm_dr_route_list_query (dest_node_addr));

	num_routes = op_prg_list_size (route_table_hndl);
	for (i = 0, route_ptr = OPC_NIL; i < num_routes && route_ptr == OPC_NIL; i++)
		{
		route_ptr = (AtmT_Dr_Route *) op_prg_list_access (route_table_hndl, i);
		if (route_ptr == OPC_NIL || route_ptr->dest_node_addr != dest_node_addr)
			route_ptr = OPC_NIL;
		}

	FRET (route_ptr);
	}

Compcode
ams_atm_route_lookup (AtmT_Dr_Route_Table_Handle route_table_hndl, AtmT_Dr_Node_Addr dest_node_addr,
					  int qos_class, int route_index, int* output_port_ptr)
	{
	AtmT_Dr_Route*		route_ptr		= OPC_NIL;
	List*				cost_list_ptr	= OPC_NIL;
	AtmT_Dr_Cost_Desc*	cost_desc_ptr	= OPC_NIL;
	int					list_size		= 0;
	int					index_i 		= 0;
	
	/** This function returns the least cost route 	**/
	/** to the destination node. If a preferred		**/
	/** output port is specified, a route with the	**/
	/** preferred output port is returned.			**/
	FIN (ams_atm_route_lookup (route_table_hndl, dest_node_addr, qos_class, route_index));	
	
	/* The destination is some other node; Obtain the 	*/
	/* output port to be used from the routing table. 	*/
	route_ptr = ams_atm_dr_route_list_query (route_table_hndl, dest_node_addr);
	
	/* If there is no known route to this node, return special status. */
	if (route_ptr == OPC_NIL)
		FRET (OPC_COMPCODE_FAILURE);

	/* Determine how many possible next hops there are. */
	cost_list_ptr = &route_ptr->cost_list_array [qos_class];
	list_size = op_prg_list_size (cost_list_ptr);

	if (*output_port_ptr != AMSC_ATM_DR_PORT_UNKNOWN &&
		route_index == AMSC_ATM_DR_RTE_INDEX_UNSPEC)
		{
		/* We are looking to reach the destination through a 		*/
		/* specific output port										*/
		for (index_i = 0; index_i < list_size; index_i++)
			{
			cost_desc_ptr = (AtmT_Dr_Cost_Desc*) 
				op_prg_list_access (cost_list_ptr, index_i);
			
			if (cost_desc_ptr == OPC_NIL)
				ams_atm_rte_sup_error ("Unable to get cost description from list.", OPC_NIL, OPC_NIL);
			
			if (cost_desc_ptr->port == *output_port_ptr)
				{
				/* We have found a match - Break					*/
				break;
				}
			}

		if (index_i == list_size)
			{
			/* We have gone through the entire list and did not		*/
			/* find a matching route that goes through the specified*/
			/* output port. Return COMPCODE FAILURE					*/
			FRET (OPC_COMPCODE_FAILURE);
			}
		}
	
	/* Otherwise, return the output port providing the n-th best 	*/
	/* route to the destination for the specified class of service.	*/
	else 
		{
		/* Initialize the output port and route index				*/
		*output_port_ptr = AMSC_ATM_DR_PORT_UNKNOWN;		
		if (route_index < 0)
			route_index = 0;

		/* Verify that the requested n-th route exists. */
		if (route_index >= list_size)
			{
			/* There are not enough ports that are possible */
			/* routes to the specified destination.			*/
			*output_port_ptr = AMSC_ATM_DR_PORT_UNKNOWN;
			}
		else
			{
			/* An index-th port does exist. Obtain the port value. */
			cost_desc_ptr = (AtmT_Dr_Cost_Desc*) 
				op_prg_list_access (cost_list_ptr, route_index);
			if (cost_desc_ptr == OPC_NIL)
				ams_atm_rte_sup_error ("Unable to get cost description from list.", OPC_NIL, OPC_NIL);

			/* Set the port value. */
			*output_port_ptr = cost_desc_ptr->port;
			}
		}

	/* If a trace is requested, print information. */	
	if (*output_port_ptr == AMSC_ATM_DR_PORT_UNKNOWN)
		{
		FRET (OPC_COMPCODE_FAILURE);
		}
	else
		{
		FRET (OPC_COMPCODE_SUCCESS);
		}
	}


static void
ams_atm_rte_sup_error (const char* msg0, const char* msg1, const char* msg2)
	{
	/** Print an error message and exit the simulation. **/
	FIN (ams_atm_dr_error (msg0, msg1, msg2));

	op_sim_end ("Error in ATM route table support external file (ams_atm_rte_support):",
		msg0, msg1, msg2);

	FOUT;
	}
