/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/utilities/oms/oms_auto_addr_support.ex.c (45970 bytes, 1133 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/** oms_auto_addr_support.ex.c			**/

/****************************************/
/*      Copyright (c) 1987-2008		*/
/*     by OPNET Technologies, Inc.      */
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/


/** ----------- OMS Auto-Addressing (OMS_AA) Architectural Overview -------------- 	**/
/**																					**/
/** CAPABILITY:																		**/
/** 																				**/
/** The objective of the OMS auto-addressing capability is to alleviate the user's 	**/
/** responsibility with respect to the assignment of node addresses in any custom	**/
/** model development effort. The user indicates that an address should be selected	**/
/** by OMS_AA by using a special symbolic value OMSC_ADDR_AUTO_ASSIGN (an integer	**/
/** value of "-1") for the defined attribute (attribute name is user definable) or	**/
/** OMSC_AA_NO_ATTR if an attribute "Address" is not present on the object.			**/
/**																					**/
/** OMS_AA leaves all explicit assignments (or static address assignments) in place	**/
/** and attempts to compute assignments for the auto-addressed attributes to avoid	**/
/** any conflict with the explicit assignments.										**/
/** 																				**/
/** USAGE and REQUIREMENTS:															**/
/** 																				**/
/** OMS_AA is invoked in a distributed manner for each of the objects requiring an	**/
/** address in the network model. The only requirements is that all addresses must	**/
/** of "integer" datatype. While handling auto assignments of addresses, the		**/
/** package also keeps track of explicit address assignments and verifies their		**/
/** uniqueness within the address pool to which they belong.						**/
/**																					**/
/** When this package is used, the network-wide address resolution completes in		**/
/** three phases. None of the objects should start the next phase before all the	**/
/** other ones complete the previous phase. In process models using this package,	**/
/** this requirement is satisfied by implementing each phase at different			**/
/** invocations (interrupts).														**/
/** 																				**/
/** In the first phase, every object that needs to get/verify an address calls the	**/
/** function oms_aa_address_handle_get() and specifies into which address pool it	**/
/** is registering (an object can register within multiple pools). In the second	**/
/** phase, this time an object registers its address by calling the function		**/
/** oms_aa_address_resolve(). If it has an explicit address assignment then this	**/
/** address is recorded in the pool, and if it needs an automatically assigned		**/
/** address, then its initial address assignment is made. The objects that are		**/
/** registered within the address pool but do not need a specific address, for 		**/
/** instance because they are unconnected, need to call the function oms_aa_		**/
/** unconnected_mac_register() instead in this phase. If an object does not have	**/
/** an "Address" attribute and needs to get an address, it will indicate it during	**/
/** this phase using a special address type OMSC_AA_NO_ATTR.						**/
/**																					**/
/** FDDI and Token Ring MACs that are a part of FDDI or Token Ring rings call the	**/
/** functions oms_aa_address_verify_ring() or oms_aa_address_resolve_ring() to		**/
/** resolve their addresses in the second phase. These special functions are		**/
/** necessary for rings, because the addresses along a ring must be packed. These	**/
/** functions are called only once per ring by a randomly picked MAC belonging to	**/
/** that ring.																		**/
/**																					**/
/** In the third phase, each object reads its final address by calling the kernel	**/
/** procedure op_ima_obj_attr_get(), since the package immediately updates the		**/
/** object attribute values if there is a change in the address assignments. The	**/
/** third phase is necessary for the objects whose addresses are auto assigned		**/
/** since they may have new assigned addresses if their initial assigned addresses	**/
/** have been later requested by another object as an explicit address in the		**/
/** second phase. If an object does not have an attribute "Address", it calls		**/
/** oms_aa_addr_get ().																**/
/**																					**/
/** Some of the standard model suites that are using this package for their layer-2	**/
/** address resolution are: Ethernet, Token Ring, FDDI, ATM, LANE, Wireless LAN,	**/
/** Circuit Switch and LAN nodes.													**/
/**																					**/
/** IMPLEMENTATION:																	**/
/** 																				**/


#define OMSC_EXPORT DLLEXPORT

/* Include directives.	*/
#include <opnet.h>
#include <string.h>
#include "oms_auto_addr_support.h"


/* Global data.	*/
static List*	OmsT_Aa_Address_Handle_Table = OPC_NIL;
 
static OmsT_Aa_Address_Handle_Table_Elem*	oms_aa_address_handle_create (const char address_category [128], const char attribute_name [128]);
static void								oms_aa_temp_lists_merge (OmsT_Aa_Address_Handle oms_aa_handle);

OMSC_EXPORT OmsT_Aa_Address_Handle
oms_aa_address_handle_get (const char address_category [128], const char attribute_name [128])
	{
	int										i;
	int										aa_table_size;
	OmsT_Aa_Address_Handle_Table_Elem*		aa_table_elem_ptr;
	char									err_str [256];

	/** Creates an auto-address assignment handle that can be used	**/
	/** while address assignments. A global list maintains all the	**/
	/** address handles, where each handle is a descriptor of type	**/
	/** "OmsT_Auto_Addr_Desc".										**/
	FIN (oms_aa_address_handle_get (address_category [128], attribute_name [128]));

	/* Initialize the global auto-address handle table.				*/
	if (OmsT_Aa_Address_Handle_Table == OPC_NIL)
		OmsT_Aa_Address_Handle_Table = op_prg_list_create ();

	/* Search through the table to determine if an address handle	*/
	/* for the given address class exists in the global table.		*/
	aa_table_size = op_prg_list_size (OmsT_Aa_Address_Handle_Table);
	for (i = 0; i < aa_table_size; i++)
		{
		/* Access the i_th element in the table maintained to store	*/
		/* different address classes.								*/
		aa_table_elem_ptr = (OmsT_Aa_Address_Handle_Table_Elem *) op_prg_list_access (OmsT_Aa_Address_Handle_Table, i);
		
		/* If the passed in object identifier matches, return the	*/
		/* corresponding LAN handle after incrementing the element	*/
		/* count of the handle. The element count is used to find	*/
		/* how many different sources has intended to be registered	*/
		/* as the specified "category" (e.g., for "MAC Addresses"	*/
		/* we may have Ethernet, FDDI, and Token Ring registering	*/
		/* in order to get unique addresses).						*/
		if (strcmp (aa_table_elem_ptr->address_category, address_category) == 0)
			{
			aa_table_elem_ptr->oms_aa_handle->elem_count++;
			
			/* Add a check for incorrect usage of the package.		*/
			/* This function should not be ever called after		*/
			/* calling oms_aa_address_resolve() for the same		*/
			/* address category.									*/
			if (aa_table_elem_ptr->oms_aa_handle->addr_ptr_array != OPC_NIL)
				{				
				/* Incorrect usage! Terminate the simulation.		*/
				sprintf (err_str, "for the address category \"%s\". Calling oms_aa_address_handle_get() is not allowed", address_category);
				op_sim_end ("Error reported by the OMS Auto-Addressing Support (oms_aa) package: Incorrect function call sequence",
							err_str,
							"when oms_aa_address_resolve() was already called at least once for the same address category.",
							"See the comments in the external source model oms_auto_addr_support for usage details of the package.");
				 }
			
			/* Return the handle of the requested category.			*/
			FRET (aa_table_elem_ptr->oms_aa_handle);
			}
		}
	
	/* An auto addressing handle for this address class does		*/
	/* not exist in the global table. Create a new element.			*/
	aa_table_elem_ptr = (OmsT_Aa_Address_Handle_Table_Elem *) 
		oms_aa_address_handle_create (address_category, attribute_name);

	/* Insert the newly created element in the global table.		*/
	op_prg_list_insert (OmsT_Aa_Address_Handle_Table, aa_table_elem_ptr, OPC_LISTPOS_TAIL);

	/*	Return LAN handle.											*/
	FRET (aa_table_elem_ptr->oms_aa_handle);
	}

OMSC_EXPORT void
oms_aa_address_resolve (OmsT_Aa_Address_Handle oms_aa_handle, Objid module_objid, int* address_ptr)
	{
	OmsT_Aa_Address_Info*		aa_info_ptr;
	OmsT_Aa_Address_Info*		temp_aa_info_ptr;
	int							i, list_size;
	char						err_msg1 [128] = "";
	char                        err_msg2 [128];
	OmsT_Aa_Assignment_Mode		address_type;
	char temp_obj_name_str [1024] = "";
	Objid temp_objid = OPC_OBJID_INVALID;

	/** Resolves address assignments. This includes verifying	**/
	/** that the address is unique (if statically defined) and	**/
	/** choosing a unique one (if auto-assigned is indicated	**/
	/** by a value of OMSC_ADDR_AUTO_ASSIGN). If two statically	**/
	/** defined addresses are found to be the same, then the 	**/
	/** simulation is terminated with an appropriate error		**/
	/** message.												**/
	FIN (oms_aa_address_resolve (oms_aa_handle, module_objid, address_ptr));

	/* If this is the first time that an address assignment		*/
	/* requested under this handle, then initialize the address	*/
	/* lists of the handle.						*/
	if (oms_aa_handle->addr_ptr_array == OPC_NIL)
		{
	    /* Allocate memory for the array.				*/
	    oms_aa_handle->addr_ptr_array = (OmsT_Aa_Address_Info **)
			op_prg_mem_alloc (oms_aa_handle->elem_count * sizeof (OmsT_Aa_Address_Info *));

	    /* Initialize the elements of the array.			*/
	    for (i = 0; i < oms_aa_handle->elem_count; i++)
	    	oms_aa_handle->addr_ptr_array [i] = OPC_NIL;
		}

	/* Allocate an address information data structure -- it		*/
	/* contains existing known information about the supplied	*/
	/* address (e.g., static v/s dynamic, module id, etc.)		*/
	aa_info_ptr = (OmsT_Aa_Address_Info *) op_prg_mem_alloc (sizeof (OmsT_Aa_Address_Info));

	/* Store the id of the module, which may be used in future to	*/
	/* inform about changes in dynamically assigned addresses.	*/
	aa_info_ptr->module_objid = module_objid;

	/* For now initialize the address as a valid destination.	*/
	aa_info_ptr->dest_status = OmsC_Aa_Valid_Destination;

	/* Check if the address has been explicitly set or requires	*/
	/* dynamic resolution.										*/
	if (*address_ptr == OMSC_AA_AUTO_ASSIGN)
		{
		/* Indicate that this value was assigned dynamically	*/
		/* and that the attribute "Address" is present.			*/
		aa_info_ptr->type = OmsC_Aa_Dynamic_Assignment;

		/* Find the next available address for auto assignment,	*/
		/* i.e., skip any static assignment if exists.		*/ 
		while (oms_aa_handle->addr_ptr_array [oms_aa_handle->next_dyn_addr] != OPC_NIL)
		    oms_aa_handle->next_dyn_addr++;

		/* Assign the next available address.			*/
		aa_info_ptr->address = oms_aa_handle->next_dyn_addr;

		/* Update the returned address value.			*/
		*address_ptr = aa_info_ptr->address;

		/* Update the address attribute value on the specified	*/
		/* module to reflect the assignment.			*/
		op_ima_obj_attr_set (module_objid, oms_aa_handle->attribute_name, *address_ptr);

		/* Insert the new address record into the array.	*/
		oms_aa_handle->addr_ptr_array [*address_ptr] = aa_info_ptr;

		/* Increment "next_dyn_addr" for the supplied address	*/
		/* handle to be used for future assignments.		*/
		oms_aa_handle->next_dyn_addr++;
		}
	else if (*address_ptr == OMSC_AA_NO_ATTR)
		{
		/* Indicate that this value was assigned dynamically	*/
		/* and that the attribute "Address" is not present, and	*/
		/* thus cannot be modified by the package.				*/
		aa_info_ptr->type = OmsC_Aa_Dynamic_Assignment_No_Attr;

		/* Find the next available address for auto assignment,	*/
		/* i.e., skip any static assignment if exists.		*/ 
		while (oms_aa_handle->addr_ptr_array [oms_aa_handle->next_dyn_addr] != OPC_NIL)
		    oms_aa_handle->next_dyn_addr++;

		/* Assign the next available address.			*/
		aa_info_ptr->address = oms_aa_handle->next_dyn_addr;

		/* Update the returned address value.			*/
		*address_ptr = aa_info_ptr->address;

		/* Insert the new address record into the array.	*/
		oms_aa_handle->addr_ptr_array [*address_ptr] = aa_info_ptr;

		/* Increment "next_dyn_addr" for the supplied address	*/
		/* handle to be used for future assignments.		*/
		oms_aa_handle->next_dyn_addr++;
		}
	else
		{
		/* The address has been specified explicitly.		*/

		/* Set assignment mode and the specified address.	*/
		aa_info_ptr->type    = OmsC_Aa_Static_Assignment;
		aa_info_ptr->address = *address_ptr;

		/* Check whether the static address assignment is	*/
		/* within array boundaries.				*/
		if (*address_ptr < oms_aa_handle->elem_count)
		    {
		    /* The static address falls within our array. Hence	*/
		    /* it already has a reserved spot. Make sure that	*/
		    /* that spot is not occupied by a dynamically	*/
		    /* assigned address.				*/
		    if (oms_aa_handle->addr_ptr_array [*address_ptr] == OPC_NIL)
		        {
				/* Spot is available. Insert into the array.	*/
				oms_aa_handle->addr_ptr_array [*address_ptr] = aa_info_ptr;
				}
			else
		        {
				/* The spot is occupied. Check the type of the	*/
				/* current assignment.							*/

				/* Get a handle to address type for quick access.	*/
				address_type = oms_aa_handle->addr_ptr_array [*address_ptr]->type;
				
				if ((address_type == OmsC_Aa_Dynamic_Assignment) ||
					(address_type == OmsC_Aa_Dynamic_Assignment_No_Attr))
					{
					/* We have pre-assigned this spot		*/
					/* dynamically. Remove this record.		*/
					temp_aa_info_ptr = oms_aa_handle->addr_ptr_array [*address_ptr];

					/* Place the static assignment instead.	*/
					oms_aa_handle->addr_ptr_array [*address_ptr] = aa_info_ptr;

					/* Find a new spot for dynamic assignment.	*/
					while (oms_aa_handle->addr_ptr_array [oms_aa_handle->next_dyn_addr] != OPC_NIL)
						oms_aa_handle->next_dyn_addr++;

					/* Set the new address and update the	*/
					/* address information on the associated	*/
					/* module.					*/
					temp_aa_info_ptr->address = oms_aa_handle->next_dyn_addr;
					
					if (address_type == OmsC_Aa_Dynamic_Assignment)
						{
						/* Modify the assigned address on the attribute.	*/
						op_ima_obj_attr_set (temp_aa_info_ptr->module_objid, oms_aa_handle->attribute_name, temp_aa_info_ptr->address);
						}
					
					/* Insert the new address into the array.	*/
					oms_aa_handle->addr_ptr_array [oms_aa_handle->next_dyn_addr++] = temp_aa_info_ptr;
					}
				else
					{
					/* Error: Overlapping static assignments.	*/
					sprintf (err_msg1, " %d\n", *address_ptr);
					temp_objid = op_topo_parent (oms_aa_handle->addr_ptr_array [*address_ptr]->module_objid);
					if (temp_objid != OPC_OBJID_INVALID)
						{
						op_ima_obj_attr_get_str (temp_objid, "name", 1024, temp_obj_name_str);
						sprintf (err_msg2, "Previously assigned for a MAC in the node: %s.", temp_obj_name_str);
						}
					op_sim_end ("Error: Multiply assigned explicit MAC address :", err_msg1, err_msg2, "");
					}
				}
		    }
		else
		    {
		    /* The static address falls outside of the array	*/
		    /* boundaries. Place it into temporary, sorted	*/
		    /* address list. As an heuristic approach go from	*/
		    /* tail to head, since it is likely that static	*/
		    /* assignment are resolved in increasing order.	*/

		    /* Obtain the list size.				*/
		    list_size = op_prg_list_size (oms_aa_handle->temp_addr_lptr);

		    /* Find the spot for the new static address.	*/
		    for (i = list_size - 1; i >= 0; i--)
		        {
				/* Access the i_th element in the list.		*/
				temp_aa_info_ptr = (OmsT_Aa_Address_Info *) op_prg_list_access (oms_aa_handle->temp_addr_lptr, i);

				/* Compare the address assignments.		*/
				if (aa_info_ptr->address > temp_aa_info_ptr->address)
					{
					/* This is the right spot. Insert into the	*/
					/* list and terminate the loop.		*/
					op_prg_list_insert (oms_aa_handle->temp_addr_lptr, aa_info_ptr, i + 1);
					break;
					}
				else if (aa_info_ptr->address == temp_aa_info_ptr->address)
					{
					/* Error: Overlapping static assignments.	*/
					sprintf (err_msg1, " %d\n", *address_ptr);
					temp_objid = op_topo_parent (oms_aa_handle->addr_ptr_array [*address_ptr]->module_objid);
					if (temp_objid != OPC_OBJID_INVALID)
						{
						op_ima_obj_attr_get_str (temp_objid, "name", 1024, temp_obj_name_str);
						sprintf (err_msg2, "Previously assigned for a MAC in the node: %s.", temp_obj_name_str);
						}
					op_sim_end ("Error: Multiply assigned explicit MAC address :", err_msg1, err_msg2, "");
					}
				}
		    
		    /* If we did not "break" the previous loop that		*/
		    /* means the new static address is smaller than		*/
		    /* every other address in the list. Hence place it	*/
		    /* to the first spot.								*/
		    if (i < 0)
				{
		        op_prg_list_insert (oms_aa_handle->temp_addr_lptr, aa_info_ptr, OPC_LISTPOS_HEAD);
				}
		    }
		}

	/* Increment the number of addresses that has been resolved.	*/
	oms_aa_handle->assign_count++;

	/* If all addresses were resolved then we can merge the		*/
	/* temporary list into the array, if it exists.			*/
	if ((oms_aa_handle->assign_count + oms_aa_handle->unconnected_count == oms_aa_handle->elem_count) && 
	    (op_prg_list_size (oms_aa_handle->temp_addr_lptr) + op_prg_list_size (oms_aa_handle->temp_ring_list_lptr) > 0))
	    oms_aa_temp_lists_merge (oms_aa_handle);

	FOUT;
	}

OMSC_EXPORT void
oms_aa_address_verify_ring (OmsT_Aa_Address_Handle oms_aa_handle, List *module_id_lptr, int first_addr)
	{
	OmsT_Aa_Address_Info**	addr_array;
	OmsT_Aa_Address_Info*	aa_info_ptr;
	OmsT_Aa_Address_Info*	temp_aa_info_ptr;
	Objid*			id_ptr;
	int			list_index = -1;
	int			mac_count, i, list_size, ring_end;
	List*			temp_lptr;
	char			err_msg1 [16], err_msg2 [128];
	Objid			mac_comp_objid;
	Objid			mac_attr_objid;

	/** This function will be called by the MAC rings, that contain	**/
	/** at least one static address assignment, to register all the	**/
	/** address assignments on the ring. Since the ring addresses	**/
	/** must be packed (no gaps in between) and there is at least	**/
	/** one static assignment the package will consider all the	**/
	/** addresses on this ring static.				**/
	FIN (oms_aa_address_verify_ring (oms_aa_handle, module_id_lptr, first_addr));

	/* If this is the first time that an address assignment		*/
	/* requested under this handle, then initialize the address	*/
	/* lists of the handle.										*/
	if (oms_aa_handle->addr_ptr_array == OPC_NIL)
	    {
	    /* Allocate memory for the array.				*/
	    oms_aa_handle->addr_ptr_array = (OmsT_Aa_Address_Info **) 
			op_prg_mem_alloc (oms_aa_handle->elem_count * sizeof (OmsT_Aa_Address_Info *));

	    /* Initialize the elements of the array.			*/
	    for (i = 0; i < oms_aa_handle->elem_count; i++)
	    	oms_aa_handle->addr_ptr_array [i] = OPC_NIL;
	    }

	/* First determine the number of the MACs in the ring.		*/
	mac_count = op_prg_list_size (module_id_lptr);

	/* Get a handle to the record pointer array for quick access.	*/
	addr_array = oms_aa_handle->addr_ptr_array;

	/* Create records for all of the MACs. First check whether we	*/
	/* can place any into the array. We can put all of them into	*/
	/* the array. some of them or none of them. All which we can't	*/
	/* put into the array initially we be placed into the temporary	*/
	/* list.														*/
	for (i = 0; ((first_addr < oms_aa_handle->elem_count) && (i < mac_count)); i++)
	    {
	    /* Obtain a module object id from the list.			*/
	    id_ptr = (Objid *) op_prg_list_access (module_id_lptr, i);
		
		if (op_ima_obj_attr_exists (*id_ptr, "MAC Parameters") == OPC_TRUE)
			{
			/* Obtain the module MAC attribute id 			*/
			op_ima_obj_attr_get (*id_ptr, "MAC Parameters",&mac_comp_objid); 
			mac_attr_objid = op_topo_child(mac_comp_objid, OPC_OBJTYPE_GENERIC, 0);
			}
		else
			{
			mac_attr_objid = *id_ptr;
			}
		
	    /* Create an address record and fill it.			*/
	    aa_info_ptr = (OmsT_Aa_Address_Info *) op_prg_mem_alloc (sizeof (OmsT_Aa_Address_Info));
	   	/* Insert the attribute id in the address record  	*/
	    aa_info_ptr->module_objid = mac_attr_objid; 	
	    aa_info_ptr->address      = first_addr;
	    aa_info_ptr->type         = OmsC_Aa_Static_Assignment;
	    aa_info_ptr->dest_status  = OmsC_Aa_Valid_Destination;

	    /* First check whether the spot is available.		*/
	    if (addr_array [first_addr] == OPC_NIL)
	        {
			/* Spot is available. Fill the record.			*/
			addr_array [first_addr++] = aa_info_ptr;
			}

	    else if (addr_array [first_addr]->type == OmsC_Aa_Dynamic_Assignment)
	        {
			/* The spot is occupied by a dynamic address		*/
			/* assignment. We solve the conflict by redoing the	*/
			/* dynamic assignment. Remove the exiting record.	*/
			temp_aa_info_ptr = addr_array [first_addr];
	
			/* Place the static assignment instead.				*/
			addr_array [first_addr++] = aa_info_ptr;
	
			/* Find a new spot for dynamic assignment. Make sure	*/
			/* that next dynamic address pointer is at least far	*/
			/* enough so that it falls outside of the boundaries	*/
			/* of the ring MACs so that we don't repeat this		*/
			/* re-assignments.										*/
			ring_end = first_addr + mac_count - i - 1;
			if (ring_end > oms_aa_handle->next_dyn_addr)
			    oms_aa_handle->next_dyn_addr = ring_end;
	
			/* Skip any static assignment if exists.			*/
			while (addr_array [oms_aa_handle->next_dyn_addr] != OPC_NIL)
			    oms_aa_handle->next_dyn_addr++;

	        /* Set the new address and update the address		*/
			/* information on the associated module.			*/
			temp_aa_info_ptr->address = oms_aa_handle->next_dyn_addr;
			op_ima_obj_attr_set (temp_aa_info_ptr->module_objid, oms_aa_handle->attribute_name, temp_aa_info_ptr->address);

			/* Insert the new address into the array.			*/
			addr_array [oms_aa_handle->next_dyn_addr++] = temp_aa_info_ptr;
			}
	    else
			{
			/* Error: Overlapping static assignments.			*/
			sprintf (err_msg1, "%d", first_addr);
			sprintf (err_msg2, "Previously assigned for object %d.", addr_array [first_addr]->module_objid);
			op_sim_end ("Error: Multiply assigned explicit MAC address in TR/FDDI ring:", err_msg1, err_msg2, "");
			}
	    }

	/* Place any remaining address into the temporary list. First	*/
	/* find the exact location in the sorted list. Initially check	*/
	/* for special cases so that we may not need to parse the		*/
	/* temporary list.												*/
	if (i < mac_count)
	    {
	    temp_lptr = oms_aa_handle->temp_addr_lptr;
	    list_size = op_prg_list_size (temp_lptr);
	    if (list_size == 0)
	    	list_index = 0;
	    else
	        {
			/* Compare the lowest new address with the highest address	*/
			/* in the temporary list.									*/
			temp_aa_info_ptr = (OmsT_Aa_Address_Info *) op_prg_list_access (temp_lptr, OPC_LISTPOS_TAIL);
			if (temp_aa_info_ptr->address < first_addr)
			    list_index = list_size;
			}

	    /* If we will not append the new addresses to the end of	*/
	    /* the list then find the exact position.					*/
	    if (list_index < 0)
	        {
			for (list_index = 0; list_index < list_size; list_index++)
			    {
			    temp_aa_info_ptr = (OmsT_Aa_Address_Info *) op_prg_list_access (temp_lptr, list_index);

			    /* Compare the addresses.						*/
			    if (first_addr <= temp_aa_info_ptr->address)
			        /* This is the position we are looking for.	*/
			        break;
			    }

			/* Make sure that we have enough place to insert the 	*/
			/* remaining of new addresses, i.e. there are no		*/
			/* conflicting static address assignments.				*/
			if (temp_aa_info_ptr->address <= first_addr + (mac_count - (i + 1)))
			    {
			    /* Error: Overlapping static assignments.			*/
			    sprintf (err_msg1, "%d", temp_aa_info_ptr->address);
			    sprintf (err_msg2, "Previously assigned for object %d.", temp_aa_info_ptr->module_objid);
			    op_sim_end ("Error: Multiply assigned explicit MAC address in TR/FDDI ring:", err_msg1, err_msg2, "");
			    }
			}

	    /* We found the location in the temporary list where to		*/
	    /* insert new addressed and verified that there is no		*/
	    /* conflict. Hence create the records and insert them into	*/
	    /* the list.												*/
	    while (i < mac_count)
	        {
			/* Obtain module object id information from the list.	*/
			id_ptr = (Objid *) op_prg_list_access (module_id_lptr, i++);
			
			if (op_ima_obj_attr_exists (*id_ptr, "MAC Parameters") == OPC_TRUE)			
				{
				/* Obtain the module MAC attribute id				*/
				op_ima_obj_attr_get (*id_ptr, "MAC Parameters",&mac_comp_objid); 
				mac_attr_objid = op_topo_child(mac_comp_objid, OPC_OBJTYPE_GENERIC, 0);
				}
			else
				{
			   	mac_attr_objid = *id_ptr;
				}
			
			/* Create an address record and fill it.				*/
			aa_info_ptr = (OmsT_Aa_Address_Info *) op_prg_mem_alloc (sizeof (OmsT_Aa_Address_Info));
			/* Insert the attribute id in the address record  	*/
			aa_info_ptr->module_objid = mac_attr_objid;
			aa_info_ptr->address      = first_addr++;
			aa_info_ptr->type         = OmsC_Aa_Static_Assignment;
			aa_info_ptr->dest_status  = OmsC_Aa_Valid_Destination;

			/* Insert the new record into the list.			*/
			op_prg_list_insert (temp_lptr, aa_info_ptr, list_index++);
			}
	    }

	/* Finally increase the number of MACs that registered for an	*/
	/* address.							*/
	oms_aa_handle->assign_count += mac_count;

	/* If all addresses were resolved then we can merge the		*/
	/* temporary lists into the array, if they exist.		*/
	if ((oms_aa_handle->assign_count + oms_aa_handle->unconnected_count == oms_aa_handle->elem_count) && 
	    (op_prg_list_size (oms_aa_handle->temp_addr_lptr) + op_prg_list_size (oms_aa_handle->temp_ring_list_lptr) > 0))
	    oms_aa_temp_lists_merge (oms_aa_handle);

	FOUT;
	}

OMSC_EXPORT void
oms_aa_address_resolve_ring (OmsT_Aa_Address_Handle oms_aa_handle, List *module_id_lptr)
	{
	int		i, size;

	/** This function is called by FDDI or TR rings to register the	**/
	/** addresses of the MACs on the ring, only if all the		**/
	/** addresses are dynamically (auto) assigned. For efficiency	**/
	/** purposes, the addresses are assigned only after every other	**/
	/** MAC in the network has also registered for an address, so	**/
	/** that massive address re-assignments are prevented. Until	**/
	/** then the objid lists are stored in a temporary list.	**/
	FIN (oms_aa_address_resolve_ring (oms_aa_handle, module_id_lptr));

    /* If this is the first time that an address assignment		*/
	/* requested under this handle, then initialize the address	*/
	/* lists of the handle.						*/
	if (oms_aa_handle->addr_ptr_array == OPC_NIL)
	    {
	    /* Allocate memory for the array.				*/
	    oms_aa_handle->addr_ptr_array = (OmsT_Aa_Address_Info **) 
			op_prg_mem_alloc (oms_aa_handle->elem_count * sizeof (OmsT_Aa_Address_Info *));

	    /* Initialize the elements of the array.			*/
	    for (i = 0; i < oms_aa_handle->elem_count; i++)
	    	oms_aa_handle->addr_ptr_array [i] = OPC_NIL;
	    }
		   
	/* Insert the list into the temporary list of lists.		*/
	op_prg_list_insert (oms_aa_handle->temp_ring_list_lptr, module_id_lptr, OPC_LISTPOS_TAIL);
	
	/* Update the count of the MACs that have been registered and 	*/
	/* the count of ring MACs requesting a dynamic address.			*/
	size = op_prg_list_size (module_id_lptr);
	oms_aa_handle->assign_count       += size;
	oms_aa_handle->dyn_ring_mac_count += size;

	/* If all addresses were resolved then we can merge the			*/
	/* temporary lists into the array.				*/
	if (oms_aa_handle->assign_count + oms_aa_handle->unconnected_count == oms_aa_handle->elem_count)
	    oms_aa_temp_lists_merge (oms_aa_handle);

	FOUT;
	}

OMSC_EXPORT void
oms_aa_unconnected_mac_register (OmsT_Aa_Address_Handle oms_aa_handle)
	{

	/** This function keeps the count of unconnected MACs in the	**/
	/** network, to which an address is not assigned, and			**/
	/** completes the assignment process if it detects that all the	**/
	/** MACs have registered.										**/
	FIN (oms_aa_unconnected_mac_register (oms_aa_handle));

	/* Increment the count of unconnected MACs.			*/
	oms_aa_handle->unconnected_count++;

	/* If all addresses were resolved then merge the temporary	*/
	/* lists into the array, if they exist.				*/
	if ((oms_aa_handle->assign_count + oms_aa_handle->unconnected_count == oms_aa_handle->elem_count) && 
	    (op_prg_list_size (oms_aa_handle->temp_addr_lptr) + op_prg_list_size (oms_aa_handle->temp_ring_list_lptr) > 0))
	    oms_aa_temp_lists_merge (oms_aa_handle);

	FOUT;
	}

OMSC_EXPORT void
oms_aa_dest_status_set (OmsT_Aa_Address_Handle oms_aa_handle, int address, 
	OmsT_Aa_Destination_Status destination_status)
	{
	int	index;

	/** Assigns the appropriate destination status to a given	**/
	/** address assignment. Note that by default all assigned	**/
	/** addresses can be valid destinations.			**/
	FIN (oms_aa_dest_status_set (oms_aa_handle, address, destination_status));

	/* Search for the record of the given address.			*/
	index = oms_aa_address_find (oms_aa_handle, address);

	/* Make sure the search did not fail.				*/
	if (index < 0)
	    {
	    op_sim_end ("Internal Error: Invalid LAN address to set the destination status.", "", "", "");
	    }
	else
	    {
	    /* Update the destination status of provided address.	*/
	    oms_aa_handle->addr_ptr_array [index]->dest_status = destination_status;
	    }

	FOUT;
	}

OMSC_EXPORT Boolean
oms_aa_dest_addr_check (OmsT_Aa_Address_Handle oms_aa_handle, int dest_address)
	{
	int	index;

	/** Checks if the destination address specified is valid.	**/
	/** The address is valid if it is an existing address in	**/
	/** the address array for this address descriptor. Returns	**/
	/** OPC_TRUE if the destination is a valid address, and		**/
	/** OPC_FALSE if the destination address is invalid.		**/
	FIN (oms_aa_dest_addr_check (oms_aa_handle, dest_address));

	/* Search for the record of the given address.			*/
	index = oms_aa_address_find (oms_aa_handle, dest_address);

	/* Return the destination status based on the address record.	*/
	if ((index >= 0) && (oms_aa_handle->addr_ptr_array [index]->dest_status == OmsC_Aa_Valid_Destination))
	    {
	    FRET (OPC_TRUE);
	    }
	else
	    {
	    FRET (OPC_FALSE);
	    }
	}


OMSC_EXPORT void
oms_aa_dest_addr_get_core (OmsT_Aa_Address_Handle oms_aa_handle, int* dest_address_ptr, int source_addr)
	{
	int	index, array_size;
	int	num_tries = 0;

	/** Determines a destination address from the pool of available	**/
	/** address. If an explicit address is specified, there is no	**/
	/** need for any extra computation -- it's value is simply	**/
	/** returned; otherwise, if the destination address is selected	**/
	/** as random, an address from the list if available ones is	**/
	/** chosen. A trial threshold is introduced to prevent infinite	**/
	/** loops.							**/
	FIN (oms_aa_dest_addr_get_core (oms_aa_handle, dest_address_ptr));

	/* Address handle or address array may not be created if 	*/
	/* the lower layer has unconnected interfaces.Higher layer	*/
	/* ignorant of the same, may still go ahead and send packets*/
	if ((oms_aa_handle == OPC_NIL) ||
		(oms_aa_handle->addr_ptr_array == OPC_NIL))
		{
		*dest_address_ptr = OMSC_AA_UNINIT_ADDR;
		FOUT;
		}
	
	/* Determine a new destination address if the specified address	*/
	/* is dynamic.							*/
	if (*dest_address_ptr == OMSC_AA_AUTO_ASSIGN)
	    {
	    /* Store the array size for quick access.			*/
	    array_size = oms_aa_handle->assign_count;

	    /* Pick a random valid destination. Make sure it is not */
		/* the source, and don't try forever.					*/
	    do
	        {
			index = (int) (array_size * op_dist_uniform (1.0));
			num_tries++;
	        } 
	    while (((oms_aa_handle->addr_ptr_array [index]->dest_status == OmsC_Aa_Invalid_Destination) ||
				(oms_aa_handle->addr_ptr_array [index]->address == source_addr))
				&& (num_tries < 1024)) ;
		   
	    /* If number of trials has expired, then terminate the	*/
	    /* simulation with an appropriate error message.		*/
	    if (num_tries == 1024)
	        {
	        op_sim_end ("Error in oms_auto_addr_support package:",
			    "No random destination can be chosen after 1024 trials.",
			    "Possibly there is no valid destination to choose.", OPC_NIL);
			}

	    /* Return the address of the randomly picked destination.	*/
	    *dest_address_ptr = oms_aa_handle->addr_ptr_array [index]->address;
	    }

	FOUT;
	}

OMSC_EXPORT void
oms_aa_dest_addr_from_range_get_core (OmsT_Aa_Address_Handle oms_aa_handle, int* dest_address_ptr, int low, int high, int source_addr)
	{
	int	index, array_size, num_tries = 0;

	/** Determines a random destination address from a subset of	**/
	/** the pool (array) of available addresses. The range of the	**/
	/** subset is defined with low and high arguments.		**/
	FIN (oms_aa_dest_addr_from_range_get (oms_aa_handle, dest_address_ptr, low, high));

	/* Address handle or address array may not be created if 	*/
	/* the lower layer has unconnected interfaces.Higher layer	*/
	/* ignorant of the same, may still go ahead and send packets*/
	if ((oms_aa_handle == OPC_NIL) ||
		(oms_aa_handle->addr_ptr_array == OPC_NIL))
		{
		*dest_address_ptr = OMSC_AA_UNINIT_ADDR;
		FOUT;
		}
	
	/* Determine the size of the subset.				*/
	array_size = high - low + 1;

	/* Pick a random valid destination.				*/
	do
	    {
	    index = (int) (array_size * op_dist_uniform (1.0)) + low;
		num_tries++;
	    } while (((oms_aa_handle->addr_ptr_array [index]->dest_status == OmsC_Aa_Invalid_Destination) ||
				(oms_aa_handle->addr_ptr_array [index]->address == source_addr))
				&& (num_tries < 1024)) ;
		   
    /* If number of trials has expired, then terminate the	*/
    /* simulation with an appropriate error message.		*/
    if (num_tries == 1024)
        {
        op_sim_end ("Error in oms_auto_addr_support package:",
		    "No random destination can be chosen after 1024 trials.",
		    "Possibly there is no valid destination to choose.", OPC_NIL);
		}

	/* Return the address of the randomly picked destination.	*/
	*dest_address_ptr = oms_aa_handle->addr_ptr_array [index]->address;

	FOUT;
	}

OMSC_EXPORT int
oms_aa_address_find (OmsT_Aa_Address_Handle oms_aa_handle, int address)
    {
    int		low, median, high;
    int		min, max;
    int		median_address;

    /** Performs a binary search to find the index of the	**/
    /** requested address in the address array of the		**/
    /** oms_aa_handle. When found the index is returned,	**/
    /** otherwise a negative value is returned.			**/
    FIN (oms_aa_address_find (oms_aa_handle, address));

	/* Address handle might not be created if lower layer	*/
	/* is unconnected. Perform the sanity check. 			*/
	if ((oms_aa_handle == OPC_NIL) ||
		(oms_aa_handle->addr_ptr_array == OPC_NIL))
		FRET (-1);
	
    /* Store the minimum and maximum address values into local	*/
    /* variables.						*/
    min = oms_aa_handle->addr_ptr_array [0]->address;
    max = oms_aa_handle->addr_ptr_array [oms_aa_handle->assign_count - 1]->address;

    /* Check a special case: are all addresses are consecutive	*/
    /* in the array?						*/
    if (max - min + 1 == oms_aa_handle->assign_count)
        {
		/* All addresses are consecutive in the array. Then	*/
		/* simply the requested address exists if it is between	*/
		/* lowest and highest addresses and its index is its	*/
		/* difference with the lowest address.			*/
		if ((address >= min) && (address <= max))
		    {
		    FRET (address - min);
		    }
		else
		    {
		    FRET (-1);
		    }
        }

    /* Make a binary search over the array for requested	*/
    /* address.							*/
    high   = oms_aa_handle->assign_count - 1;
    low    = 0;
    while (high > low)
        {
		/* Determine the middle of the current array portion	*/
		/* and obtain its address for quicker access.		*/ 
		median = ((high - low) / 2 ) + low;
		median_address = oms_aa_handle->addr_ptr_array [median]->address;
	
		/* Compare the searched address with the address of the	*/
		/* median. If they match the return the median since we */
		/* found it, otherwise continue searching in the 	*/
		/* correct half.					*/
		if (median_address == address)
		    {
		    FRET (median);
		    }
		else if (median_address > address)
		    {
		    high = median - 1;
		    }
		else
		    {
		    low = median + 1;
		    }
   	   	}

    /* We have only one cell left to compare.			*/
    if (oms_aa_handle->addr_ptr_array [low]->address == address)
        {
        FRET (low);
		}
    else
        {
        /* The given address is not found in the array.		*/
        FRET (-1);
		}
    }

OMSC_EXPORT int
oms_aa_addr_get (OmsT_Aa_Address_Handle oms_aa_handle, Objid module_objid)
	{
	int			i;
	
	/** This function is called to get an assigned address by objects that	**/
	/** do not have an attribute "Address." It should be called in the 3rd	**/
	/** initialization phase when the auto-addressing process has been		**/
	/** completed. Please note that normally the auto-addressing package 	**/
	/** operates on the model attribute "Address", and once the assignment	**/
	/** is complete, objects can get their addresses using op_ima_obj_attr_	**/
	/** get () kernel procedure. This function should be used when the		**/
	/** attribute is not present.											**/
	/** A search is done to go over all assigned addresses to find the one	**/
	/** that was created for object with the given module object ID.		**/
	FIN (oms_aa_addr_get (oms_aa_handle, module_objid));
	
	for (i = 0; i < oms_aa_handle->elem_count; i++)
		{
		if ((oms_aa_handle->addr_ptr_array [i] != OPC_NIL) &&
			(oms_aa_handle->addr_ptr_array [i]->module_objid == module_objid) &&
			(oms_aa_handle->addr_ptr_array [i]->type == OmsC_Aa_Dynamic_Assignment_No_Attr))
			{
			FRET (oms_aa_handle->addr_ptr_array [i]->address);
			}
		}

	FRET (OPC_INT_INVALID);
	}
	
	
/** ----------- Internally called procedures	----------- **/
	
static OmsT_Aa_Address_Handle_Table_Elem *
oms_aa_address_handle_create (const char address_category [128], const char attribute_name [128])
	{
	OmsT_Aa_Address_Handle_Table_Elem*	aa_table_entry_ptr;

	/**	Creates a new element for the global auto-address table.	**/
	FIN (oms_aa_address_handle_create (address_category, attribute_name));

	/* Allocate memory for storing OMS_AA handle for the given	*/
	/* address class.											*/
	aa_table_entry_ptr = (OmsT_Aa_Address_Handle_Table_Elem *) 
		op_prg_mem_alloc (sizeof (OmsT_Aa_Address_Handle_Table_Elem));
	
	/* Initialize the contents of the address handle.	*/
	strcpy (aa_table_entry_ptr->address_category, address_category);
	aa_table_entry_ptr->oms_aa_handle = (OmsT_Aa_Address_Desc *) 
					op_prg_mem_alloc (sizeof (OmsT_Aa_Address_Desc));
	strcpy (aa_table_entry_ptr->oms_aa_handle->attribute_name, attribute_name);
	aa_table_entry_ptr->oms_aa_handle->elem_count          = 1;
	aa_table_entry_ptr->oms_aa_handle->addr_ptr_array      = OPC_NIL;
	aa_table_entry_ptr->oms_aa_handle->temp_addr_lptr      = op_prg_list_create ();
	aa_table_entry_ptr->oms_aa_handle->assign_count        = 0;
	aa_table_entry_ptr->oms_aa_handle->next_dyn_addr       = 0;
	aa_table_entry_ptr->oms_aa_handle->temp_ring_list_lptr = op_prg_list_create ();
	aa_table_entry_ptr->oms_aa_handle->dyn_ring_mac_count  = 0;
	aa_table_entry_ptr->oms_aa_handle->unconnected_count   = 0;
	
	/* Return the newly created OMS address descriptor.	*/
	FRET (aa_table_entry_ptr);
	}


static void
oms_aa_temp_lists_merge (OmsT_Aa_Address_Handle oms_aa_handle)
    {
    OmsT_Aa_Address_Info*	aa_info_ptr;
    OmsT_Aa_Address_Info**	addr_array;
    int				shift_elem_count, temp_list_size, objid_list_size;
    int				i, j;
    int				next_static_addr, next_addr, current_dyn_addr;
    List*			objid_lptr;
    Objid*			id_ptr;
	Objid			mac_comp_objid; 
	Objid 			mac_attr_objid;

    /** After all the expected stations under a certain		**/
    /** aa_handle are assigned (or registered) an address, this	**/
    /** function is called to shift the records in the address	**/
    /** array to the left in order to fill the empty gaps, if	**/
    /** exist, and then then to fill the empty right side of	**/
    /** the array with the sorted records of temporary address	**/
    /** list which contains the addresses that could not be	**/
    /** initially placed into the array; and finally, again if	**/
    /** exists, to assign dynamic addresses for ring MACs, 	**/
    /** which are waiting for everybody else to complete, that	**/
    /** will fill the rightmost part of the array. When this	**/
    /** function terminates, all cells of the address array are	**/
    /** filled with increasing order of addresses and the	**/
    /**  temporary array is destroyed.				**/
    FIN (oms_aa_temp_lists_merge (oms_aa_handle));

    /* Get handles to the record pointer array and next dynamic	*/
    /* address location for quick access throughout the			*/
    /* function.												*/
    addr_array = oms_aa_handle->addr_ptr_array;
    next_addr  = oms_aa_handle->next_dyn_addr;

    /* Find first empty spot in the array.			*/
    while (addr_array [next_addr] != OPC_NIL)
        next_addr++;

    /* Obtain the size of the temporary array for quick access.	*/
    temp_list_size = op_prg_list_size (oms_aa_handle->temp_addr_lptr);

    /* Determine how many records we need to shift to left in	*/
    /* the address record array.								*/
    shift_elem_count = oms_aa_handle->assign_count - next_addr - temp_list_size - oms_aa_handle->dyn_ring_mac_count;
	
    /* Shift these elements to fill the gaps before merging.	*/
    next_static_addr = next_addr + 1;
    while (shift_elem_count > 0)
        {
		/* Find the next static address in the array.		*/
		while (addr_array [next_static_addr] == OPC_NIL)
		    next_static_addr++;
		
		/* Move this address record to the first empty spot and	*/
		/* move the empty spot pointer to the next cell.	*/
		addr_array [next_addr++] = addr_array [next_static_addr];
		
		/* Reset the emptied cell to OPC_NIL and move the next	*/
		/* cell to search for the next static address.		*/
		addr_array [next_static_addr++] = OPC_NIL;
		
		/* Decrement the counter of static addresses to be	*/
		/* shifted.						*/
		shift_elem_count--;
		}
	
    /* We are done with shifting the static addresses to left	*/
    /* to fill the gaps. Now on the right side of the array we	*/
    /* have space for the records in the temporary list. Hence	*/
    /* merge the list, which is already sorted, into the array.	*/
    for (i = 0; i < temp_list_size; i++)
        {
		/* Remove from the list and insert into the array.	*/
		aa_info_ptr = (OmsT_Aa_Address_Info *) op_prg_list_remove (oms_aa_handle->temp_addr_lptr, OPC_LISTPOS_HEAD);
		addr_array [next_addr++] = aa_info_ptr;
		}

    /* Final step will be filling the rightmost part of the	*/
    /* array with dynamic address assignments of MACs that	*/
    /* belong to an FDDI or TR ring, if they exist.		*/
    if (oms_aa_handle->dyn_ring_mac_count > 0)
        {
		/* Determine the first dynamic address, which is	*/
		/* greater than any address in the array so far.	*/ 
		if (next_addr > 0)
			current_dyn_addr = addr_array [next_addr - 1]->address + 1;
		else
			current_dyn_addr = 0;
	
		/* Go over the list of lists.				*/
		temp_list_size = op_prg_list_size (oms_aa_handle->temp_ring_list_lptr);
		for (i = 0; i < temp_list_size; i++)
		    {
			/* Go over the elements of the current objid list,	*/
		    /* create a record for each of them and assign an	*/
		    /* address to each of them.							*/
		    objid_lptr = (List *) op_prg_list_remove (oms_aa_handle->temp_ring_list_lptr, OPC_LISTPOS_HEAD);
		    objid_list_size = op_prg_list_size (objid_lptr);
		    for (j = 0; j < objid_list_size; j++)
		        {
				/* Obtain the current module object ID.			*/
				id_ptr = (Objid *) op_prg_list_access (objid_lptr, j);
				
				/* Create an address record and fill it.	 	*/
				aa_info_ptr = (OmsT_Aa_Address_Info *) op_prg_mem_alloc (sizeof (OmsT_Aa_Address_Info));

				if (op_ima_obj_attr_exists (*id_ptr, "MAC Parameters") == OPC_TRUE)
					{
					/* Obtain the MAC attribute id */
					op_ima_obj_attr_get (*id_ptr, "MAC Parameters",&mac_comp_objid); 
					mac_attr_objid = op_topo_child (mac_comp_objid, OPC_OBJTYPE_GENERIC, 0);
					/* Insert the MAC attribute id into the record	*/
					aa_info_ptr->module_objid = mac_attr_objid;
					}
				else
					{
					aa_info_ptr->module_objid = *id_ptr;
					}
				
				/* Fill in the rest of the info into the address record */
				aa_info_ptr->address      = current_dyn_addr++;
				aa_info_ptr->type         = OmsC_Aa_Dynamic_Assignment;   
				aa_info_ptr->dest_status  = OmsC_Aa_Valid_Destination;
				
				/* Place the record into the array.		*/
				addr_array [next_addr++] = aa_info_ptr;
		
				/* Update the address information on the 	*/
				/* associated module.				*/
				op_ima_obj_attr_set (aa_info_ptr->module_objid, oms_aa_handle->attribute_name, aa_info_ptr->address);
		        }
		    }
        }
	
    /* Adjust the number of the valid addresses in the array	*/
    /* since no address is assigned to the unconnected MACs	*/
    /* in the network.						*/
    oms_aa_handle->next_dyn_addr = next_addr;

    /* Finally destroy the temporary lists since we are done 	*/
    /* with them.						*/
    op_prg_mem_free (oms_aa_handle->temp_addr_lptr);
    op_prg_mem_free (oms_aa_handle->temp_ring_list_lptr);

    /* Reset the temporary lists to NIL.			*/
    oms_aa_handle->temp_addr_lptr = OPC_NIL;
    oms_aa_handle->temp_ring_list_lptr = OPC_NIL;

    FOUT;
    }

