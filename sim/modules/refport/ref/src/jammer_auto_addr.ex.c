/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/jammers/jammer_auto_addr.ex.c (4647 bytes, 135 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 * Taken in by the bulk import (sim/tools/opnet/bulk_import.py) for comm_station.
 */
/****************************************/
/*     Copyright (c) 1987-2008		*/
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

/***** Address Resolution Procedure. *****/

#include <opnet.h>
#include "jammers.h"

List*
jam_address_resolve (Objid module_id, const char * attr_name, int flag)
	{
	Addr_Info*	addr_info_ptr;
	Addr_Info*	tmp_addr_info_ptr;
	int				i, list_size;
	char			error_message [256];
	static List		*address_list = OPC_NIL;
	static int	max_address = 0;

	/** This procedure resolves the  address.  This includes **/
	/** verifying that the address is unique (if statically 	**/
	/** defined) and choices a unique one (if auto-select is 	**/
	/** indicated by a value of -2).  If two statically defined	**/
	/** addresses are determined to be the same, then the 		**/
	/** simulation is terminated with an appropriate error 		**/
 	/** message.							**/

	FIN (jam_address_resolve (module_id, attr_name, flag));

	if (flag == REGISTRATION)
	    {
	    /* Determine if the list is set. */
	    if (address_list == OPC_NIL)
			{
			/* Create the list. */
			address_list = op_prg_list_create();
			}
	    
	    if (address_list == OPC_NIL)
			{
			op_sim_end ("Unable to allocate list.",OPC_NIL,OPC_NIL, OPC_NIL);
			}
		
	    /* Allocate an address info data structure. */
	    addr_info_ptr = (Addr_Info*) op_prg_mem_alloc (sizeof (Addr_Info));
	
	    /* Set address pointer. */
	    op_ima_obj_attr_get (module_id, attr_name, &addr_info_ptr->address);

	    /* Set the module id. */
	    addr_info_ptr->module_id = module_id;

	    /* Determine if the address requires selection. */
	    if (addr_info_ptr->address == ADDR_DYNAMIC)
			{
			/* Set the address to the maximum value and increment. */
			addr_info_ptr->address = max_address;
			max_address++;

			/* Note that this value was chosen dynamically. */
			addr_info_ptr->type = ADDR_DYNAMIC;

			/* Update the "address" attribute value to match. */
			if (op_ima_obj_attr_set (module_id, attr_name, addr_info_ptr->address) == OPC_COMPCODE_FAILURE)
				op_sim_end ("Unable to update address attribute.", "", "", "");
			}
	    else
			{
			/* The address was specified statically.  Verify that is 	*/
			/* is unique.  Update the max address if required.			*/
			if (max_address <= addr_info_ptr->address)
				max_address = addr_info_ptr->address + 1;

			/* Loop through the existing addresses.						*/
			list_size = op_prg_list_size (address_list);
			for (i = 0; i < list_size; i++)
				{
				/* Obtain the i-th address entry. */
				tmp_addr_info_ptr = (Addr_Info*) op_prg_list_access (address_list, i);
		
				/* Check if the addresses match. */
				if (tmp_addr_info_ptr != OPC_NIL && tmp_addr_info_ptr->address == addr_info_ptr->address)
					{
					/* The addresses match; determine the existing address 	*/
					/* was chosen dynamically; if so, change its value.		*/
					if (tmp_addr_info_ptr->type == ADDR_DYNAMIC)
						{
						/* This was chosen dynamically; assign a new unique value. */
						tmp_addr_info_ptr->address = (max_address)++;
						
						/* Update the module's "address" attribute to match. */
						if (op_ima_obj_attr_set (tmp_addr_info_ptr->module_id, attr_name, 
							tmp_addr_info_ptr->address) == OPC_COMPCODE_FAILURE)
							{
							op_sim_end ("Unable to update address attribute.", "", "", "");
							}

						/* Break out of loop, since no other address will	*/
						/* be the same.										*/
						break;
						}
					else
						{
						/* The addresses match, which is an error condition.*/
						/* All Comm Station addresses must be unique within an OPNET network. Issue error	*/
						/* message and terminate simulation.				*/
						sprintf (error_message, 
							"Communication Station modules (object IDs %d and %d) have the same address (%d).", 
							tmp_addr_info_ptr->module_id, module_id, addr_info_ptr->address);
						op_sim_end (error_message,
							"Communication Station addresses must be unique within an OPNET subnet.  One of the addresses must be changed,",
							"so that the models will run properly.", "");
						}
					}		
 				}

			/* There were no conflicting static address assignments. 	*/
			/* Set address type in the data structure.					*/
			addr_info_ptr->type = ADDR_STATIC;
			}

	    /* Store the address information in the address list. */
	    op_prg_list_insert (address_list, addr_info_ptr, OPC_LISTPOS_TAIL);

	    FRET (OPC_NIL)
	    }
	else
	    FRET (address_list)
	}

