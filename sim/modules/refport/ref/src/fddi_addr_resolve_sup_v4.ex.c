/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/fddi/fddi_addr_resolve_sup_v4.ex.c (31159 bytes, 880 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/****************************************/
/*     Copyright (c) 1987-2008		*/
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

/** This file is used to assign unique ring ID's to all rings in the model. **/

/* Includes */
#include	<opnet.h>
#include	"fddi_addr_resolve_sup_v4.h"
#include	"fddi_notif_log_support.h"
#include	"oms_pr.h"

List*		fddi_ring_list;	
Boolean		fddi_list_init = OPC_TRUE;

/* Functions	*/


    
double
fddi_sync_bandwidth_assign (const char attr_name[256], List* module_id_list, int ring_identifier)
    {
    int		list_size, i;
    double	sync_bandwidth;
    Objid*	mod_objid_ptr;
    int		auto_calculate = 0;
    double	static_bandwidth = 0.0;
    double	available_bandwidth = 1.0;
    double	sync_bandwidth_assign;
	Objid 	mac_comp_objid;
	Objid 	mac_attr_objid;


    /* This function is used to assign a proportion of synchronous bandwidth to all stations a ring.	*/
    /* It is also verified that the sum of synchronous bandwidth for the entire ring 			*/
    /* does not exceed one. Stations whose synchronous bandwidth is to be auto-calculated		*/
    /* are assigned an equal proportion of the synchronous bandwidth that is not statically assigned.	*/
    FIN (fddi_sync_bandwidth_assign (<args>));

    /* Obtain the list size and traverse through the modules to find out which stations have static	*/
    /* synchronous bandwidth assignments.								*/
    
    list_size = op_prg_list_size (module_id_list);

    for (i=0; i < list_size; i++)
		{
	 	mod_objid_ptr = (Objid*) op_prg_list_access (module_id_list, i);

		/* Retrieve the module MAC attribute id 		*/
		op_ima_obj_attr_get (*mod_objid_ptr, "MAC Parameters",&mac_comp_objid); 
		mac_attr_objid = op_topo_child(mac_comp_objid, OPC_OBJTYPE_GENERIC, 0);
			
	 	/* Obtain the pre-assigned synchronous bandwidth for this station.*/
	 	op_ima_obj_attr_get (mac_attr_objid, attr_name, &sync_bandwidth);

	 	if (sync_bandwidth == AUTO_CALCULATED)
	    	{
	   	  	/* If bandwidth is to be automatically calculated, increment a counter.	*/
	   	  	auto_calculate++;
	   	  	}
		else
	    	{
	     	/* Add up all the statically assigned synchronous bandwidth, and make sure that it does not	*/
	     	/* exceed one. The rest of the synchronous bandwidth is equally divided between stations whose	*/
	     	/* synchronous bandwidth needs assignment.	*/
	     	static_bandwidth += sync_bandwidth;
	    
	     	available_bandwidth -= sync_bandwidth;

	     	}
		}

    if (static_bandwidth > 1.0)
		{
		/* Force equal sync. bandwidth allocation to all the nodes connected to this ring. Also generate	*/
		/* warning message indicating the custom setting override.Simulation will not be terminated.		*/ 
		auto_calculate 		= list_size;
		available_bandwidth = 1.0;

		fddi_notif_sync_bandwidth_error_log_write ((available_bandwidth/auto_calculate), ring_identifier);

		}

    
    /* Now that the number of stations whose synchronous bandwidth needs to be assigned is known, the value for	*/
    /* each station is calculated.	*/
    sync_bandwidth_assign = (available_bandwidth / auto_calculate);

    for (i=0; i < list_size; i++)
		{
		mod_objid_ptr = (Objid*) op_prg_list_access (module_id_list, i);

		/* Retrieve the module MAC attribute id 		*/
		op_ima_obj_attr_get (*mod_objid_ptr, "MAC Parameters",&mac_comp_objid); 
		mac_attr_objid = op_topo_child(mac_comp_objid, OPC_OBJTYPE_GENERIC, 0);
			
	 	/* Obtain the pre-assigned address for this station.*/
	 	op_ima_obj_attr_get (mac_attr_objid, attr_name, &sync_bandwidth);

		if (sync_bandwidth == AUTO_CALCULATED)
	    	{
	    	op_ima_obj_attr_set (mac_attr_objid, attr_name, sync_bandwidth_assign);
	    	}
		}
  
	/* Return total sync bandwidth assigned				*/
	if (available_bandwidth == 1.0)
		{
		FRET (1.0);
		}
	else 
		{
		FRET (1.0-available_bandwidth);
		}
    }



FddiT_Ring_Attrs*
fddi_ring_attr_ptr_get (int ring_identifier)
    {
    int			status_indicator;
    FddiT_Ring_Attrs*	ring_attr_ptr;

    /* This function is used to obtain the ring attribute pointer for this ring. */
    FIN (fddi_ring_attr_ptr_get (ring_identifier));
    
    status_indicator = RING_INFO_QUERY;
    /* Use the ring_id_resolve function to obtain the attribute pointer. */
    ring_attr_ptr = (FddiT_Ring_Attrs*) fddi_ring_id_resolve (&ring_identifier, "Ring ID", OPC_NIL, &status_indicator);
    FRET (ring_attr_ptr);
    }

int
fddi_ring_register_status_get (int ring_identifier, Objid mod_objid)
    {
    int		status_indicator;
    List*	temp_list_ptr;

    /* This function is used to determine whether the ring ID for a specific ring has already */ 
   /*  been registered. */
    FIN (fddi_ring_register_status_get (ring_identifier, mod_objid));
    
    /* Use the ring_id_resolve function to determine whether this ring has already been */
    /* registered. */

    status_indicator = RING_REG_STATUS_QUERY;

    temp_list_ptr = op_prg_list_create ();
    op_prg_list_insert (temp_list_ptr, &mod_objid, OPC_LISTPOS_TAIL);

    fddi_ring_id_resolve (&ring_identifier, "Ring ID", temp_list_ptr, &status_indicator);

    op_prg_mem_free (temp_list_ptr);

    FRET (status_indicator);
    }


FddiT_Ring_Attrs*
fddi_ring_id_resolve (int* ring_id_ptr, const char attr_name[256], List* module_id_list, int* mode_ptr)
    {
    Fddi_Ring_Info*			ring_info_ptr;
    Fddi_Ring_Info*			tmp_ring_info_ptr;
    int						i, list_size, mod_list_size;
    char					error_message [256];
    Boolean					list_created;
    int						ring_id_static;
    Objid*					mod_objid_ptr;
    Objid*					mac_objid_ptr;
    Objid*					this_mac_objid_ptr;
    static int				max_ring_id = 0;
    int						ring_id, mac_list_size, j;
	Objid 					mac_comp_objid;
	Objid					mac_attr_objid;

    /** This procedure resolves the ring id's.  This includes	**/
    /** verifying that the ring id is unique (if statically 	**/
    /** defined) and choosing a unique one (if auto-select is 	**/
    /** indicated by a value of -2).  If two statically defined	**/
    /** ring id's are determined to be the same, then the 		**/
    /** simulation is terminated with an appropriate error 		**/
    /** message.							**/

    /* This function assigns unique ring ID's to all rings in the network. */
    FIN (fddi_ring_id_resolve (ring_id_ptr, attr_name, module_id_list, mode_ptr ));


	/* Determine if the list requires initialization. */
	if (fddi_list_init == OPC_TRUE)
		{
		/* Initialize the list. */
		fddi_ring_list = op_prg_list_create ();

		/* Set the flag to prevent re-initialization of the list. */
		fddi_list_init = OPC_FALSE;
		}

    /* Determine whether the list for this particular identifier requires initialization. */
    list_size = op_prg_list_size (fddi_ring_list);

    /* If no rings are registered, a new structure should be created for this ring. */
    if (list_size == 0)
		{
		list_created = OPC_FALSE;

		if (*mode_ptr == RING_INFO_QUERY)
	    	{
	    	/* An error message should be printed out as the ring has not been registered yet. */
	    	FRET (OPC_NIL);
	    	}
		else if (*mode_ptr == RING_REG_STATUS_QUERY)
	    	{
	    	*mode_ptr = RING_NEEDS_TO_BE_REGISTERED;
	    	FRET (OPC_NIL);
	    	}
		}
   	else
		{
		for (i=0; i < list_size; i++)
	    	{
	    	ring_info_ptr = (Fddi_Ring_Info*) op_prg_list_access (fddi_ring_list, i);
	    
	    	if (ring_info_ptr->identifier == *ring_id_ptr)
				{
				/* The list for this particular identifier has already been created. */
				if (*mode_ptr == RING_INFO_QUERY)
		    		{
		    		/* Simply return a pointer to the corresponding Ring_Info data structure. */
		    		FRET (ring_info_ptr->fddi_ring_attrs_ptr);
		    		}
				else if (*mode_ptr == RING_REG_STATUS_QUERY)
		    		{
		     		/* Search for the MAC object ID in the list.	*/
		    		mac_list_size = op_prg_list_size (ring_info_ptr->mod_objids_list);
		    		this_mac_objid_ptr = (Objid*) op_prg_list_access (module_id_list, OPC_LISTPOS_HEAD);

		    		for (j=0; j < mac_list_size; j++)
						{
						mac_objid_ptr = (Objid*) op_prg_list_access (ring_info_ptr->mod_objids_list, j);
			

						if (*mac_objid_ptr == *this_mac_objid_ptr)
			    			{
			    			/* Simply set the mode to already registered. */
			    			*mode_ptr = RING_ALREADY_REGISTERED;
			    			FRET (ring_info_ptr->fddi_ring_attrs_ptr);
			    			}
						}
		    		*mode_ptr = RING_NEEDS_TO_BE_REGISTERED;
		    		FRET (OPC_NIL);
		    		}
				else 
		    		{
		     		mac_list_size = op_prg_list_size (ring_info_ptr->mod_objids_list);
		    		this_mac_objid_ptr = (Objid*) op_prg_list_access (module_id_list, OPC_LISTPOS_HEAD);

		    		for (j=0; j < mac_list_size; j++)
						{
						mac_objid_ptr = (Objid*) op_prg_list_access (ring_info_ptr->mod_objids_list, j);
			

						if (*mac_objid_ptr == *this_mac_objid_ptr)
			    			{
			    			list_created = OPC_TRUE;
			    			break;
			    			}
						else
			    			list_created = OPC_FALSE;
						}
		   
		    		}
		   
				break;
				}
	     	else
				{
				list_created = OPC_FALSE;
				}
	    	}
		}
    
	
	/* If the list for the particular identifier has not been created, this list is now
	   created and initialized. */
	if (!list_created)
	    {
	   	/* This particular ring has not been registered yet.	*/
	   	if (*mode_ptr == RING_INFO_QUERY)
			{
			/* An error message should be printed out as the ring has not registered yet.	*/
			op_sim_end ("Error: FDDI ring information can not be accessed before the ring is registered", "", "", "");
			}
	   	else if (*mode_ptr == RING_REG_STATUS_QUERY)
			{
			*mode_ptr = RING_NEEDS_TO_BE_REGISTERED;
			FRET (OPC_NIL);
			}

	    /* Allocate memory for the new data structure. */
	    ring_info_ptr = (Fddi_Ring_Info*) op_prg_mem_alloc (sizeof (Fddi_Ring_Info));
	
	    /* Create a FddiT_Ring_Attrs data structure for the particular identifier. */
	    ring_info_ptr->fddi_ring_attrs_ptr = (FddiT_Ring_Attrs*) op_prg_mem_alloc (sizeof (FddiT_Ring_Attrs));
	    /* Initialize the claim_start and num_stations elements to their appropriate values. */
	    (ring_info_ptr->fddi_ring_attrs_ptr)->fddi_claim_start = 1;
	    (ring_info_ptr->fddi_ring_attrs_ptr)->fddi_num_stations = 0;

	    /* Store a list for the module objid's. */
	    ring_info_ptr->mod_objids_list = module_id_list;
	    
	    if (*mode_ptr == RING_REGISTER)
			{
			ring_info_ptr->status = RING_ALREADY_REGISTERED;
			}
		
	    } 


    /* Obtain the assigned ring ID's for all the nodes on a ring by looking up the ring_id attribute of the */
    /* mac modules. */
    list_size = op_prg_list_size (ring_info_ptr->mod_objids_list);

    ring_id_static = RING_NUMBER_DYNAMIC;

    for (i=0; i < list_size; i++)
		{
		mod_objid_ptr = (Objid *)op_prg_list_access (ring_info_ptr->mod_objids_list, i);
		
		/* Get the object id MAC attribute ID									*/ 
	  	op_ima_obj_attr_get (*mod_objid_ptr, "MAC Parameters",&mac_comp_objid); 
		mac_attr_objid = op_topo_child(mac_comp_objid, OPC_OBJTYPE_GENERIC, 0);
		
		/* Obtain the ring ID assigned to the object ID 			*/
		op_ima_obj_attr_get (mac_attr_objid, attr_name, &ring_id);

		/* Several cases are considered in assigning the ring ID: */
		/* 1) If the ring id's of all nodes on a ring are dynamic, a dynamically assigned ring ID is selected for the ring. */
		/* 2) If one or more of the ring id's are the same static value, all the rest are assigned that same
		   static value. */
		/* 3) If two or more nodes on the same ring have been assigned different static ring id's an error */
		/* message should be printed out. */

		if (ring_id != RING_NUMBER_DYNAMIC)
	    	{
	    	if (ring_id_static != RING_NUMBER_DYNAMIC)
				{
				/* If this is not the first static assignment, make sure no static assignments are different. */
				if (ring_id != ring_id_static)
		    		{
		    		/* Print out an error message if two different static assignments are found */
		    		/* on the same ring. */
		    		op_sim_end ("All stations on a ring must have the same ring ID.", "", "", "");
		    		}
				}
	    ring_id_static = ring_id;
			
	    	}
		}

    *ring_id_ptr = ring_id_static;

	/* Determine if the address requires selection. */
	if (*ring_id_ptr == RING_NUMBER_DYNAMIC)
		{
		/* Set the address to the maximum value and increment. */
		*ring_id_ptr = max_ring_id;
		ring_info_ptr->identifier = max_ring_id;
		max_ring_id++;

		/* Note that this value was chosen dynamically. */
		ring_info_ptr->type = RING_NUMBER_DYNAMIC;

		/* Update the "ring_id" attribute value to match for all the nodes on a ring. */
		for (i=0; i < list_size; i++)
		    {
		    mod_objid_ptr = (Objid *)op_prg_list_access (ring_info_ptr->mod_objids_list, i);
			
			/* Retrieve the node MAC attribute ID 		*/
			op_ima_obj_attr_get (*mod_objid_ptr, "MAC Parameters",&mac_comp_objid); 
			mac_attr_objid = op_topo_child(mac_comp_objid, OPC_OBJTYPE_GENERIC, 0);
			
			/* Update the node "ring_id" 					*/
		    if (op_ima_obj_attr_set (mac_attr_objid, attr_name, *ring_id_ptr) == OPC_COMPCODE_FAILURE)
				op_sim_end ("Unable to update ring ID attribute.", "", "", "");
		    }
		}
	else
		{
		/* The address was specified statically.  Verify that is 	*/
		/* is unique.  Update the max address if required.			*/
		if (max_ring_id <= *ring_id_ptr)
			max_ring_id = *ring_id_ptr + 1;	

		/* Loop through the existing addresses.						*/
		list_size = op_prg_list_size (fddi_ring_list);
		for (i = 0; i < list_size; i++)
			{
			/* Obtain the i-th address entry. */
			tmp_ring_info_ptr = (Fddi_Ring_Info*) op_prg_list_access (fddi_ring_list, i);
		
			/* Check if the addresses match. */
			if (tmp_ring_info_ptr != OPC_NIL && tmp_ring_info_ptr->identifier == *ring_id_ptr)
				{
				/* The addresses match; determine whether the existing address 	*/
				/* was chosen dynamically; if so, change its value.		*/
				if (tmp_ring_info_ptr->type == RING_NUMBER_DYNAMIC)
					{
					/* This was chosen dynamically; assign a new unique value. */
					tmp_ring_info_ptr->identifier = max_ring_id++;
					
					if (list_created)
					    {
					    /* Create a new list for the statically assigned ring id. */
					    /* Allocate memory for the new data structure. */
					    ring_info_ptr = (Fddi_Ring_Info*) op_prg_mem_alloc (sizeof (Fddi_Ring_Info));
	
					    /* Create a FddiT_Ring_Attrs data structure for the particular identifier. */
					    ring_info_ptr->fddi_ring_attrs_ptr = (FddiT_Ring_Attrs*) op_prg_mem_alloc (sizeof (FddiT_Ring_Attrs));
					    (ring_info_ptr->fddi_ring_attrs_ptr)->fddi_claim_start = 1;
					    (ring_info_ptr->fddi_ring_attrs_ptr)->fddi_num_stations = 0;

					    /* Store a list for the module objid's. */
					    ring_info_ptr->mod_objids_list = module_id_list;
					    
					    /* Enter the statically assigned ring id. */
					    ring_info_ptr->identifier = *ring_id_ptr;

					    /* Update all the ring id's for this ring. */
					    mod_list_size = op_prg_list_size (ring_info_ptr->mod_objids_list);
					
					    for (i=0; i < mod_list_size; i++)
							{
							mod_objid_ptr = (Objid*) op_prg_list_access (ring_info_ptr->mod_objids_list, i);
							
							/* Retrieve the module object MAC attribute ID 		*/
							op_ima_obj_attr_get (*mod_objid_ptr, "MAC Parameters",&mac_comp_objid); 
							mac_attr_objid = op_topo_child(mac_comp_objid, OPC_OBJTYPE_GENERIC, 0);
							
							/* Update the module object "ring_id" 						*/
							if (op_ima_obj_attr_set (mac_attr_objid, attr_name, 
										 ring_info_ptr->identifier) == OPC_COMPCODE_FAILURE)
							    {
							    op_sim_end ("Unable to update ring id attribute.", "", "", "");
							    }
							}
					    
					    }

					/* All module's with this ring id should be updated. */
					mod_list_size = op_prg_list_size (tmp_ring_info_ptr->mod_objids_list);
				
					for (i=0; i < mod_list_size; i++)
					    {
					    mod_objid_ptr = (Objid*) op_prg_list_access (tmp_ring_info_ptr->mod_objids_list, i);
						
						/* Retrieve the module MAC attribute ID 	 	*/
						op_ima_obj_attr_get (*mod_objid_ptr, "MAC Parameters",&mac_comp_objid); 
						mac_attr_objid = op_topo_child(mac_comp_objid, OPC_OBJTYPE_GENERIC, 0);
							
						/* Update the module object "ring_id" 						   		*/
					    if (op_ima_obj_attr_set (mac_attr_objid, attr_name, 
								tmp_ring_info_ptr->identifier) == OPC_COMPCODE_FAILURE)
							{
							op_sim_end ("Unable to update ring id attribute.", "", "", "");
							}
					    }

					/* Break out of loop, since no other address will	*/
					/* be the same.					   	*/
					break;
					}
				else
					{
					/* The ring id's match, which is an error condition.*/
					/* All ring id's must be unique. Issue error	*/
					/* message and terminate simulation.				*/
					sprintf (error_message, 
						"Two rings have the same ring ID (%d).",  *ring_id_ptr);
					op_sim_end (error_message,
						"Ring id's must be unique.  One of the ring id's must be changed,",
						"so that the FDDI models will run properly.", "");
					}
				}		
 			}

		/* There were no conflicting static address assignments. 	*/
		/* Set address type in the data structure.					*/
		ring_info_ptr->type = RING_NUMBER_STATIC;
		ring_info_ptr->identifier = *ring_id_ptr;
		
		/* Update the "ring_id"  attribute value to match for all the nodes on a ring. */
		list_size = op_prg_list_size (ring_info_ptr->mod_objids_list);

		for (i=0; i < list_size; i++)
		    {
		    mod_objid_ptr = (Objid *)op_prg_list_access (ring_info_ptr->mod_objids_list, i);
			
			/* Retrieve the module object MAC attribute ID 	 	*/
			op_ima_obj_attr_get (*mod_objid_ptr, "MAC Parameters",&mac_comp_objid); 
			mac_attr_objid = op_topo_child(mac_comp_objid, OPC_OBJTYPE_GENERIC, 0);
							
			/* Update the module object "ring_id"								*/ 						
		    if (op_ima_obj_attr_set (mac_attr_objid, attr_name, *ring_id_ptr) == OPC_COMPCODE_FAILURE)
				op_sim_end ("Unable to update ring ID attribute.", "", "", "");
		    }
		
		}

	
	/* Store the ring information  into the main list. */
	op_prg_list_insert (fddi_ring_list, ring_info_ptr, OPC_LISTPOS_TAIL);

	FRET (ring_info_ptr->fddi_ring_attrs_ptr);
	}


int
fddi_address_resolve (List * module_id_list, const char attr_name [256], 
	int index, int PRG_ARG_UNUSED(code))
	{
	Addr_Info*			addr_info_ptr;
	Addr_Info*			tmp_addr_info_ptr;
	Fddi_Ring_Info*		temp_addr_list_ptr;
	Fddi_Ring_Info*		addr_list_ptr;
	int				i, list_size, k, l, j, temp_list_size, ring_list_size;
	int				address, address_static, address_static_index, lowest_address;
	char			error_message [256];
	Objid*			mod_objid_ptr;
	char			error_message_too[256];
	static int		max_address = 0;
	Boolean			list_created;
	Objid			mac_comp_objid;
	Objid			mac_attr_objid;

	/** This procedure resolves the  address.  This includes 	**/
	/** verifying that the address is unique (if statically 	**/
	/** defined) and choosing a unique one (if auto-select is 	**/
	/** indicated by a value of -2).  If two statically defined	**/
	/** addresses are determined to be the same, then the 		**/
	/** simulation is terminated with an appropriate error 		**/
 	/** message. The function returns the lowest address on the	**/
	/** ring if there is at least one static assignment, otherwise	**/
	/** it returns ADDR_DYNAMIC.					**/
	FIN (fddi_address_resolve (module_id_list, attr_name, index, code));

	/* Determine if the list requires initialization. */
	if (fddi_list_init == OPC_TRUE)
		{
		/* Initialize the list. */
		fddi_ring_list = op_prg_list_create ();

		/* Set the flag to prevent re-initialization of the list. */
		fddi_list_init = OPC_FALSE;
		}

	/* Determine whether the list for this particular identifier requires initialization. */
	list_size = op_prg_list_size (fddi_ring_list);

	for (i=0; i < list_size; i++)
	    {
	    temp_addr_list_ptr = (Fddi_Ring_Info*) op_prg_list_access (fddi_ring_list, i);
	    
	    if (temp_addr_list_ptr->identifier == index)
			{
			/* The list for this particular identifier has already been created. */
			list_created = OPC_FALSE;

			break;
			}
	     else
			 {
			 list_created = OPC_FALSE;
			 }
	    }
	
	/* If there are no records in the list, consider the list for this
	   identifier not created. */
	if (list_size == 0)
	    {
	    list_created = OPC_FALSE;
	    }
	
	/* If the list for the particular identifier has not been created, this list is now
	   created and initialized. */
	if (!list_created)
	    {
	
	    /* Create an address list for the particular identifier. */
	    temp_addr_list_ptr->addr_list = op_prg_list_create ();

	    /* Set the identifier and initialize the maximum address to 0. */
	    temp_addr_list_ptr->identifier = index;
	    temp_addr_list_ptr->max_address = 0;
	    temp_addr_list_ptr->highest_addr = ADDR_UNINITIALIZED;
	    temp_addr_list_ptr->lowest_addr = ADDR_UNINITIALIZED;
	    }

	/* Determine the pre-assigned value for each address. */
	list_size = op_prg_list_size (module_id_list);

	address_static = ADDR_DYNAMIC;

	for (i=0; i < list_size; i++)
	    {
	    /* Allocate an address info data structure. */
	    addr_info_ptr = (Addr_Info*) op_prg_mem_alloc (sizeof (Addr_Info));
	
	    mod_objid_ptr = (Objid*) op_prg_list_access (module_id_list, i);

	    /* Set the module id. */
	    addr_info_ptr->module_id = *mod_objid_ptr;
		
		/* Retrieve the module MAC attribute ID 		*/
		op_ima_obj_attr_get (*mod_objid_ptr, "MAC Parameters",&mac_comp_objid); 
		mac_attr_objid = op_topo_child(mac_comp_objid, OPC_OBJTYPE_GENERIC, 0);
												
	    /* Obtain the pre-assigned address for this station.*/
	    op_ima_obj_attr_get (mac_attr_objid, attr_name, &address);

	    /* Two general cases are considered in assigning the station addresses. */
	    /* 1) If the pre-assigned station addresses for all stations on a ring are dynamic, */
	    /* a dynamically assigned address is selected for all the stations on a ring. */
	    /* 2) If any addresses are pre-assigned a static value, obtain the smallest statically */
	    /* pre-assigned address and assign addresses along the ring starting from this smallest */
	    /* address. */

	    if (address != ADDR_DYNAMIC)
			{
			if (address_static != ADDR_DYNAMIC)
			    {
			    /* Store the smallest address found on the ring by comparing against the  */
			    /* smallest address in the last iteration. */
			    if (address_static > address)
					{
					address_static = address;
					address_static_index = i;
					}
			    }
			else
			    {
			    address_static = address;
			    address_static_index = i;
			    }
			}
		    
	    /* Set address pointer. */
	    addr_info_ptr->address = address;

	    /* Store the structure into the list. */
	    op_prg_list_insert (temp_addr_list_ptr->addr_list, addr_info_ptr, OPC_LISTPOS_TAIL);
	    }
	
	/* Store the lowest static address in the list.	*/
	/* If all of them are auto assigned then the	*/
	/* value of the address will be ADDR_DYNAMIC.	*/
	lowest_address = address_static;
	
	/* Determine if the address requires selection. */
	if (address_static == ADDR_DYNAMIC)
		{
		/* Dynamically assign addresses for all the stations on the ring. */
		list_size = op_prg_list_size (temp_addr_list_ptr->addr_list);

		for (i=0; i < list_size; i++)
		    {
		    addr_info_ptr = (Addr_Info*) op_prg_list_access (temp_addr_list_ptr->addr_list, i);
		    
			/* Retrieve the module id compound attribute id 		*/
			op_ima_obj_attr_get (addr_info_ptr->module_id, "MAC Parameters",&mac_comp_objid); 
			mac_attr_objid = op_topo_child(mac_comp_objid, OPC_OBJTYPE_GENERIC, 0);
			
		    /* Set the address to the maximum value and increment. 	*/
		    /* Update the "address" attribute value to match. 		*/
		    if (op_ima_obj_attr_set (mac_attr_objid, attr_name, max_address) == OPC_COMPCODE_FAILURE)
				op_sim_end ("Unable to update address attribute.", "", "", "");

		    /* Update the highest and lowest possible destination addresses on the ring.	*/
		    if (i == 0)
				{
				/* If this is the first address to be assigned, it is also the lowest.	*/
				temp_addr_list_ptr->lowest_addr = max_address;
				}
		    /* Also update the highest address every time a new address is assigned.	*/
 		    temp_addr_list_ptr->highest_addr = max_address;
		    addr_info_ptr->address = max_address;
		    addr_info_ptr->type = ADDR_DYNAMIC;

		    max_address++;
		    }
		}
	else
		{
		/* At least one of the addresses on the ring has been pre-assigned a static value. */

		/* Reorder the list of module object id's so that they match with the MAC id's	*/
		/* along the ring.								*/
		for (i = 0; i < address_static_index; i++)
		    {
		    /* Move the element from top of the list to the end of the list.		*/
		    mod_objid_ptr = (Objid *) op_prg_list_remove (module_id_list, OPC_LISTPOS_HEAD);
		    op_prg_list_insert (module_id_list, mod_objid_ptr, OPC_LISTPOS_TAIL);
		    }

		/* Assign addresses starting from the smallest pre-assigned value and going around the ring. */
		list_size = op_prg_list_size (temp_addr_list_ptr->addr_list);
       	for (i = address_static_index; i < list_size; i++)
		    {
		    addr_info_ptr = (Addr_Info*) op_prg_list_access (temp_addr_list_ptr->addr_list, i);
		    
		    /* Make sure that the pre-assigned address, if static, does not conflict with this */
		    /* assignment. */
		    if (addr_info_ptr->address != ADDR_DYNAMIC)
				{
				if (addr_info_ptr->address != address_static)
				    {
				    /* An error message should be printed out if pre-assigned station addresses are not */
				    /* packed. */
				    op_sim_end ("Error: FDDI addresses must be packed along the direction of the ring.", "", "", "");
				    }
				}

			/* Retrieve the module MAC attribute ID 	  	*/
			op_ima_obj_attr_get (addr_info_ptr->module_id, "MAC Parameters",&mac_comp_objid); 
			mac_attr_objid = op_topo_child(mac_comp_objid, OPC_OBJTYPE_GENERIC, 0);
			
		    /* Assign the address. */
		    if (op_ima_obj_attr_set (mac_attr_objid, attr_name, address_static) == OPC_COMPCODE_FAILURE)
				op_sim_end ("Unable to update address attribute.", "", "", "");

		    /* The lowest destination address is assigned first.	*/
		    if (i == address_static_index)
				{
				temp_addr_list_ptr->lowest_addr = address_static;
				}

		    /* Update the highest destination address also.	*/
		    temp_addr_list_ptr->highest_addr = address_static;
		    addr_info_ptr->address = address_static;
		    addr_info_ptr->type = ADDR_STATIC;

		    /* Update the maximum address.	*/
		    if (max_address <= addr_info_ptr->address)
				max_address = addr_info_ptr->address + 1;

		    /* Incerement address_static. */
		    address_static++;
		    }
	
		if (address_static_index != 0)
		    {
		    for (i=0; i < address_static_index; i++)
				{
			 	addr_info_ptr = (Addr_Info*) op_prg_list_access (temp_addr_list_ptr->addr_list, i);
		    
			 	/* Make sure that the pre-assigned address, if static, does not conflict with this */
			 	/* assignment. */
			 	if (addr_info_ptr->address != ADDR_DYNAMIC)
			     	{
			     	if (addr_info_ptr->address != address_static)
				 		{
				 		/* An error message should be printed out if pre-assigned station addresses are not */
				 		/* packed. */
				 		op_sim_end ("Error: FDDI addresses must be packed along the direction of the ring.", "", "", "");
				 		}
		     		}

				/* Retrieve the module MAC attribute id 		*/
				op_ima_obj_attr_get (addr_info_ptr->module_id, "MAC Parameters",&mac_comp_objid); 
				mac_attr_objid = op_topo_child(mac_comp_objid, OPC_OBJTYPE_GENERIC, 0);
			
			 	/* Assign the address. */
			 	if (op_ima_obj_attr_set (mac_attr_objid, attr_name, address_static) == OPC_COMPCODE_FAILURE)
			     	op_sim_end ("Unable to update address attribute.", "", "", "");

			 	/* Update the highest destination address.	*/
			 	temp_addr_list_ptr->highest_addr = address_static;

				addr_info_ptr->address = address_static;
				addr_info_ptr->type = ADDR_STATIC;

				if (max_address <= addr_info_ptr->address)
				    max_address = addr_info_ptr->address + 1;

				/* Incerement address_static. */
				address_static++;
				}
			}
		
		/* Make sure that these static assignments do not conflict with any previously	*/
		/* dynamically assigned addresses.	*/
		/* First obtain the number of rings in the network.	*/
		temp_list_size = op_prg_list_size (fddi_ring_list);
		
		for (j=0; j < temp_list_size; j++)
		    {
		    addr_list_ptr = (Fddi_Ring_Info*) op_prg_list_access (fddi_ring_list, j);

		    /* Make sure that you are not comparing against the same ring.	*/
		    if (addr_list_ptr != temp_addr_list_ptr)
				{
		    
				ring_list_size = op_prg_list_size (addr_list_ptr->addr_list);
				for (i=0; i < ring_list_size; i++)
				    {
				    tmp_addr_info_ptr = (Addr_Info*) op_prg_list_access (addr_list_ptr->addr_list, i);

				    for (k=0; k < list_size; k++)
						{
						addr_info_ptr = (Addr_Info*) op_prg_list_access (temp_addr_list_ptr->addr_list, k);

						/* Check to make sure that the addresses are not equal.	*/
						if (addr_info_ptr->address == tmp_addr_info_ptr->address)
						    {
						    if (tmp_addr_info_ptr->type == ADDR_DYNAMIC)
								{
								/* Reassign all addresses in the ring.	*/
								for (l=0; l < ring_list_size; l++)
								    {
								    tmp_addr_info_ptr = (Addr_Info*) op_prg_list_access (addr_list_ptr->addr_list, l);
									
									/* Retrieve the MAC attribute ID 		*/
									op_ima_obj_attr_get (tmp_addr_info_ptr->module_id, "MAC Parameters",&mac_comp_objid); 
									mac_attr_objid = op_topo_child(mac_comp_objid, OPC_OBJTYPE_GENERIC, 0);
								    if (op_ima_obj_attr_set (mac_attr_objid, attr_name, max_address) == OPC_COMPCODE_FAILURE)
										op_sim_end ("Unable to update address attribute.", "", "", "");
					    
								    /* Update the address in the address list.	*/
								    tmp_addr_info_ptr->address = max_address;
								    max_address++;
								    }
								i = ring_list_size;
								break;
								}
						     else
							    {
							    /* Two statically assigned addresses match, which is an error condition.	*/
							    /* All FDDI addresses must be unique.	*/
							    sprintf (error_message, 
									"FDDI MAC modules (object ID %d and %d) have the same FDDI", tmp_addr_info_ptr->module_id, addr_info_ptr->module_id);
							    sprintf (error_message_too, "address (%d). FDDI addresses must be unique. One of the", addr_info_ptr->address);
							    op_sim_end (error_message, error_message_too, 
									"addresses must be changed so that the FDDI  models run properly.", "");
							    }
						    }
						}
				    }
				}
		    }
		}
	FRET (lowest_address);
	}

void
fddi_dest_addr_print (FddiT_Valid_Array* valid_aptr)
	{
	int					i;

	FIN (fddi_dest_addr_print (FddiT_Valid_Array* valid_aptr));

	if (valid_aptr == OPC_NIL)
		{
		printf ("Valid Destination Array not yet initialized.\n");
		FOUT;
		}

	printf ("Virtual -> Physical Address\n");
	for (i = 0; i < valid_aptr->num_valid; i++)
		{
		printf ("(%d) -> (%d)\n", i, valid_aptr->valid_addr_array [i]);
		}

	FOUT;
	}

