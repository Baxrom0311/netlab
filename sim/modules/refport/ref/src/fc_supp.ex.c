/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/fc/fc_supp.ex.c (92425 bytes, 2516 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 * Taken in by the bulk import (sim/tools/opnet/bulk_import.py) for fc_mac.
 */
/** This is a support file for Fibre Channel **/
/** It contains Fibre Channel support functions **/

/****************************************/
/*      Copyright (c) 2002-2008         */
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/


/** Header Files **/
#include <fc_supp.h>
#include <prg_mapping.h>
#include <string.h>

/** Global Variables **/
FcT_Port_Address FcI_Default_Addr = {-1, -1, -1};

/* This is a global list of intf entries to determine if */
/* the interface has been assigned an address or not     */ 
static List*     				fc_global_intf_cache         	= OPC_NIL;
static List*     				fc_global_rte_dev_init_cache 	= OPC_NIL;
static Boolean   				global_list_built      			= OPC_FALSE;
static Boolean 					fc_iface_mapping_init_done		= OPC_FALSE; 
static Pmohandle				fc_link_iface_tbl_info_pmh;
static PrgT_Mapping_Handle		fc_global_iface_table_mapping; 

/** The following are used for assigning the Domain and the **/
/** Area IDs.                                               **/
static int global_domain_id = 0;
static int global_area_id   = 0;


/* Callbacks for Link_Iface_Table_Info mapping. */
void*                     fc_supp_objid_from_iface_info (void* iface_info_void_ptr);
int                       fc_supp_objid_lessthan (void* aptr, void* bptr);      
void                      fc_supp_iface_info_destroy (void* iface_info_void_ptr);  

/* Internal function used only inside this file.	*/
void                      fc_supp_link_iface_table_add (Objid node_objid, List* table_ptr);

/* Definitions.	*/

void
fc_supp_link_iface_table_build (int node_id, List* table_ptr)
	{
	int						i;
	int						in_link_count, out_link_count;
	Objid					link_objid;
	Objid                   intf_objid;
	int						interface_index;

	/* This code is similar to the ip3_link_iface_table_buid ()                     */
	/* For a given node (presumably supporting FC), compute which links correspond	*/
	/* to which FC interfaces. Store this information in a table for future access. */
	FIN (fc_supp_link_iface_table_build (int node_id, List* list_ptr));
	

	/* Find all of the links departing this node (this finds all types of links except taps. */
	out_link_count = op_topo_assoc_count (node_id, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_LINK);

	/* For each of the outbound links, create a structure to hold the link and interface info. 	*/
	for (i = 0; i < out_link_count; i++)
		{
		/* Determine link object ID. */
		link_objid = op_topo_assoc (node_id, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_LINK, i);
		
		/* Determine which interface the link corresponds to. */
		if (fc_supp_interface_from_link (node_id, link_objid, &interface_index, &intf_objid) == OPC_COMPCODE_SUCCESS)
			{
			/* Add the entry to the table. */
			fc_supp_link_iface_entry_add (table_ptr, link_objid, interface_index, intf_objid);
			}
		}

	/* Do the same thing for the inbound links. */
	in_link_count = op_topo_assoc_count (node_id, OPC_TOPO_ASSOC_IN, OPC_OBJMTYPE_LINK);

	/* For each of the inbound links, create a structure to hold the link and interface info. 	*/
	for (i = 0; i < in_link_count; i++)
		{
		/* determine the link object ID. */
		link_objid = op_topo_assoc (node_id, OPC_TOPO_ASSOC_IN, OPC_OBJMTYPE_LINK, i);

		/* Check if it's already in the table. Don't add it if it is. 	*/
		/* This may occur, because duplex links will appear both as 	*/
		/* incoming and outgoing associations. 							*/
		if (fc_supp_link_iface_entry_from_link (table_ptr, link_objid) == OPC_NIL)
			{
			
			/* Determine which interface the link corresponds to. */
			if (fc_supp_interface_from_link (node_id, link_objid, &interface_index, &intf_objid) == OPC_COMPCODE_SUCCESS)
				{
				/* Add the entry to the table. */
				fc_supp_link_iface_entry_add (table_ptr, link_objid, interface_index, intf_objid);
				}
			}
		}

	/* Add this entry to the global iface table mapping. Will be used by fc_arm	*/
	/* processes to retrieve the iface table of the node to which they belong.	*/
	fc_supp_link_iface_table_add (node_id, table_ptr);
	
	FOUT;
	}


Compcode
fc_supp_interface_from_link (Objid node_objid, Objid link_objid, int* interface_index_ptr, Objid* fc_mac_objid_ptr)
	{
	Objid									transceiver_objid = OPC_OBJID_INVALID;
	int										interface_index;
	int                                     traversal_direction;
	Compcode								comp_code;
	int                                     num_objs;
	int                                     index;
	Objid                                   temp_objid;
	Objid                                   temp_link_objid;
	int										num_links;

	/* This function is similar to the ip3_interface_from_link ()                       */
	/* Given a node and a link connected to that node, determine which FC interface is 	*/
	/* used to transfer packets from FC to that link. Success is returned if exactly	*/
	/* one interface is found. Failure is returned if FC is not present in the node, or	*/
	/* if zero or more than one interface is found. 									*/
	FIN (fc_supp_interface_from_link (Objid node_objid, Objid link_objid, int* interface_index, Objid* fc_mac_objid_ptr));
	
	/* Set up the output argument of this function to a value consistent with a			*/
	/* failure to compute it. A number of conditions cause the function to exit while	*/
	/* returning a failure code prior to this output argument being set to a good value.*/
	*interface_index_ptr = -1;

	/* This procedure "walks through" the internal topology of the given node in order	*/
	/* to find a path from a transceiver to the module representing the FC layer, if 	*/
	/* it exists. The transceiver of interest is one which is attached to the specified	*/
	/* link. The FC module is discovered via the walk through the node               	*/
	
	/* For a given node, determine the object id of the transceiver to which this link  */
	/* is connected.                                                                    */
	/* Also,                                                                            */
	/* Determine the type of the transciever and depending upon that get the objid of   */
	/* the fc mac module                                                                */
	/* The traversal direction is based on whether we are departing from a receiver or a 	*/
	/* transmitter. If it's a transmitter, then we want to follow input streams coming from	*/
	/* other modules and eventually from FC. In other words, we are going back up towards	*/
	/* FC against the direction of the streams. If it's a receiver, we want to use output	*/
	/* streams to reach FC. 																*/

	num_objs = op_topo_child_count (node_objid, OPC_OBJMTYPE_XMIT);

	for (index = 0; index < num_objs; index++)
		{
		/* For each object, get the link objid */
		temp_objid = op_topo_child (node_objid, OPC_OBJMTYPE_XMIT, index);
		
		num_links = op_topo_assoc_count (temp_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_LINK);
		
		if (num_links == 0)
			continue;
			
		temp_link_objid = op_topo_assoc (temp_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_LINK, 0);
		
		if (temp_link_objid == link_objid)
			{
			transceiver_objid = temp_objid;
			traversal_direction = OPC_TOPO_ASSOC_IN;
			break;
			}
		}
	
	if (transceiver_objid == OPC_OBJID_INVALID)
		{
		/* If the transceiver_objid is invalid, look for the same for the reecivers         */
		num_objs = op_topo_child_count (node_objid, OPC_OBJMTYPE_RECV);
		
		for (index = 0; index < num_objs; index++)
			{			
			/* For each object, get the link objid */
			temp_objid = op_topo_child (node_objid, OPC_OBJMTYPE_RECV, index);
			
			num_links = op_topo_assoc_count (temp_objid, OPC_TOPO_ASSOC_IN, OPC_OBJMTYPE_LINK);
		
			if (num_links == 0)
				continue;
			
			temp_link_objid = op_topo_assoc (temp_objid, OPC_TOPO_ASSOC_IN, OPC_OBJMTYPE_LINK, 0);
			
			if (temp_link_objid == link_objid)
				{
				transceiver_objid = temp_objid;
				traversal_direction = OPC_TOPO_ASSOC_OUT;
				break;
				}
			}
		}

	if (transceiver_objid == OPC_OBJID_INVALID)
		FRET (OPC_COMPCODE_FAILURE);
	

   	/* Get the module Id of the FC_MAC module which represents the presence of FC layer     */
	*fc_mac_objid_ptr = op_topo_assoc (transceiver_objid, traversal_direction, OPC_OBJMTYPE_QPS, 0);
	
	if (*fc_mac_objid_ptr == OPC_OBJID_INVALID)
		FRET (OPC_COMPCODE_FAILURE);
	
	
	/* The FC module should have an extended attribute specifying which interface it    	*/
	/* corresponds to. Obtain this interface number and set it up as the result of this 	*/
	/* procedure. 															                */
	if (op_ima_obj_attr_exists (*fc_mac_objid_ptr, FC_IFACE_INDEX_ATTR_NAME) == OPC_FALSE)
		comp_code = OPC_COMPCODE_FAILURE;
	else
		{
		op_ima_obj_attr_get (*fc_mac_objid_ptr, FC_IFACE_INDEX_ATTR_NAME, &interface_index);
		comp_code = OPC_COMPCODE_SUCCESS;

		/* Assign the interface index output argument. */
		*interface_index_ptr = interface_index;
		}

	FRET (comp_code);
	}

void
fc_supp_link_iface_entry_add (List* table_ptr, Objid link_objid, int interface_index, Objid intf_objid)
	{
	FcT_Link_Iface_Entry*	entry_ptr;

	FIN (fc_supp_link_iface_entry_add (List* table_ptr, Objid link_objid, int interface_index, Objid intf_objid));

	/* Create the new entry. */
	entry_ptr = fc_supp_link_iface_entry_create ();

	/* Fill in the link object ID and interface. */
	entry_ptr->link_objid = link_objid;
	entry_ptr->interface_index = interface_index;
	entry_ptr->port_type = FcC_Port_Type_Invalid;
	entry_ptr->interface_objid = intf_objid;
	entry_ptr->zones_arr = OPC_NIL;
	entry_ptr->num_zones = 0;
		
	/* Add the entry to the table. */
	op_prg_list_insert (table_ptr, entry_ptr, OPC_LISTPOS_TAIL);

	FOUT;
	}

FcT_Link_Iface_Entry*
fc_supp_link_iface_entry_create (void)
	{
	FcT_Link_Iface_Entry*		entry_ptr;

	FIN (fc_supp_link_iface_entry_create (void));

	entry_ptr = (FcT_Link_Iface_Entry*) op_prg_mem_alloc (sizeof (FcT_Link_Iface_Entry));

	FRET (entry_ptr);
	}

FcT_Link_Iface_Entry*
fc_supp_link_iface_entry_from_link (List* table_ptr, Objid link_objid)
	{
	int							j;
	FcT_Link_Iface_Entry*		entry_ptr;
	int                         max_index = 0;

	/* Find an entry in a link-interface table, given the object id of the link. */
	FIN (fc_supp_link_iface_entry_from_link (List* table_ptr, Objid link_objid));
	
	max_index = op_prg_list_size (table_ptr);

	for (j = 0; j < max_index; j++)
		{
		entry_ptr = (FcT_Link_Iface_Entry*) op_prg_list_access (table_ptr, j);
		if (entry_ptr->link_objid == link_objid)
			FRET (entry_ptr);
		}

	FRET (OPC_NIL);
	}

Compcode
fc_supp_addr_resolve (Objid interface_objid, List* table_ptr, Objid node_objid, Boolean loop_intf, Boolean switch_intf)
	{
	FcT_Node_Type               node_type           = FcC_Node_Type_Invalid;
	FcT_Port_Type               port_type           = FcC_Port_Type_Invalid;
	FcT_Net_Traversal_Object*   root_intf_ptr       = OPC_NIL;
	FcT_Net_Traversal_Object*   iface_object_ptr    = OPC_NIL;
	FcT_Intf_Cache_Entry*       cache_entry_ptr     = OPC_NIL;
	Objid                       link_objid          = OPC_OBJID_INVALID;
	int                         intf_index          = -1;
	FcT_Interface_Collection	interface_collection;
	int                         collection_size     = 0;
	int                         domain_id           = 0;
	int                         loop_domian_id      = 0;
	int                         def_area_id         = 0;
	int                         loop_area_id        = 0;
	int                         port_id             = 0;
	int                         al_pa               = 0;
	int      					i					= 0;
	int                         new_intf            = 0;
	static int                  def_port_id         = 0;
	List*                       temp_table_ptr      = OPC_NIL;
	Boolean                     fl_intf_id_assigned = OPC_FALSE;
	char                        msg [1024];
	int                         gateway_mode        = 0;
	Boolean                     private_loop        = OPC_FALSE;
	Boolean                     found_FL_port       = OPC_FALSE;
	Boolean                     found_Hub_port      = OPC_FALSE;

	/** This function assigns FC Port Address for the given **/
	/** interface object. This function is similar to the   **/
	/** addr_resolve function for IP Auto-Addressing        **/
	/**                                                     **/
	/**                                                     **/
	/** The following are the rules behind the auto-address **/
	/** scheme.                                             **/
	/** 1. All the devices in a subnet are assigned a       **/
	/**    single Domain_ID.                                **/
	/** 2. A subnet is defined as a collection of devices   **/
	/**    which form a Storage Area Network and are bounded**/
	/**    by the switches which have IP interfaces to      **/
	/**    connect to the IP network.                       **/
	/** 3. All the devices which form an FC_AL (Arbitrated  **/
	/**    Loop) have the same Area ID.                     **/
	/** 4. The devices in a domain, which are not part of   **/
	/**    any loop have the default Area ID of zero.       **/
	/** 5. All the devices in an Area will have the unique  **/
	/**    Port ID.                                         **/
	/** 6. For an area which is formed because of an FC_AL  **/
	/**    topology, the FC port will have the lowest port  **/
	/**    ID (also known as the AL_PA for this topology)   **/
	/**    of zero. The rest of the devices will be have    **/
	/**    their AL_PA in the priority of servers to storage**/
	/**    devices. The device with a lower AL_PA has the   **/
	/**    higher priority.                                 **/

	FIN (fc_supp_addr_resolve (Objid interface_objid, List* table_ptr, Objid node_objid));
	
	/* If the current interface has already been visited by */
	/* the auto-addressing algorithm, then there is no need */
	/* make this as the starting point of another graph     */
	/* It should already have been assigned an address      */
	/* presumably, having reached as a result of another    */
	/* search started by the interface in the same subnet   */
	if (fc_supp_intf_already_visited (interface_objid))
		FRET (OPC_COMPCODE_SUCCESS);
	
	/* Does this interface belong to Switch/Hub/Node	*/
	node_type = fc_supp_get_node_type (node_objid);
	
	/* Get the interface info from the table                */
	fc_supp_get_intf_info_from_table (table_ptr, interface_objid, &link_objid, &intf_index, OPC_NIL);

	/* Create the Net Traversal Object for doing the GW     */
	root_intf_ptr = fc_supp_net_trav_interface_create ();	
	root_intf_ptr->node_objid = node_objid;
	root_intf_ptr->link_objid = link_objid;
	root_intf_ptr->intf_objid = interface_objid;
	root_intf_ptr->intf_index = intf_index;
	
	if (LTRACE_FC_ACTIVE)
		printf ("Starting GW: Node objid: %d\tNode type: %d\n", root_intf_ptr->node_objid, node_type);

	/* Set up an interface collection of interfaces attached to the same net. 	*/
	/* This structure also contains a list of already visited interfaces to 	*/
	/* avoid cycles in walking through the network. 							*/
	interface_collection.same_net_interface_listptr = op_prg_list_create ();
	interface_collection.visited_interface_listptr = op_prg_list_create ();
	interface_collection.visited_node_listptr = op_prg_list_create ();
	
	/* Insert the FcT_Net_Traversal_Object object into the list of		*/
	/* interfaces that are part of a single subnetwork.					*/
	op_prg_list_insert (interface_collection.same_net_interface_listptr,
		root_intf_ptr, OPC_LISTPOS_TAIL);

	/* Obtain the list of interfaces attached to the same IP network. 			*/
	/* The specified handlers are used by the 'gw' or graph-walking package to	*/
	/* traverse through the network graph, collect information and stop at 		*/
	/* the appropriate points, which in our case is after one IP-hop is crossed.*/
	/* See comments in the 'gw' package for definitions of each handler. 		*/
	if (loop_intf)
		oms_gw ((void*) root_intf_ptr, 
			(OmsT_Gw_Neighbor_Query)fc_supp_net_trav_loop_neighbor_query, 
			(OmsT_Gw_Object_Useful_Query)fc_supp_net_trav_object_useful_query,
			(OmsT_Gw_Collection_Handler)fc_supp_net_trav_collection_handler, 
			(void*) &interface_collection, 
			(OmsT_Gw_Through_Neighbor_Query)fc_supp_net_trav_through_neighbor_query,
			(OmsT_Gw_Dealloc_Handler)fc_supp_net_trav_interface_dealloc);
	
	else if (switch_intf)
		oms_gw ((void*) root_intf_ptr, 
			(OmsT_Gw_Neighbor_Query)fc_supp_net_trav_switch_neighbor_query, 
			(OmsT_Gw_Object_Useful_Query)fc_supp_net_trav_object_useful_query,
			(OmsT_Gw_Collection_Handler)fc_supp_net_trav_collection_handler, 
			(void*) &interface_collection, 
			(OmsT_Gw_Through_Neighbor_Query)fc_supp_net_trav_through_neighbor_query,
			(OmsT_Gw_Dealloc_Handler)fc_supp_net_trav_interface_dealloc);
	
	else	
		oms_gw ((void*) root_intf_ptr, 
			(OmsT_Gw_Neighbor_Query)fc_supp_net_trav_fabric_neighbor_query, 
			(OmsT_Gw_Object_Useful_Query)fc_supp_net_trav_object_useful_query,
			(OmsT_Gw_Collection_Handler)fc_supp_net_trav_collection_handler, 
			(void*) &interface_collection, 
			(OmsT_Gw_Through_Neighbor_Query)fc_supp_net_trav_through_neighbor_query,
			(OmsT_Gw_Dealloc_Handler)fc_supp_net_trav_interface_dealloc);
	
	/* ### The interface_collection.visited_node_listptr is no longer required		*/
	/* hence can be freed here. 													*/
	op_prg_list_free (interface_collection.visited_node_listptr);
	op_prg_mem_free (interface_collection.visited_node_listptr);
	interface_collection.visited_node_listptr = OPC_NIL;

	
	/* At this point, a collection of interfaces has been found in the form of 		*/
	/* node-link pairs. Each of these uniquely identifies an interface and the 		*/
	/* collection represents a single FC network. No overlap is possible with other	*/
	/* FC networks that are discovered when departing from other interfaces in the	*/
	/* internetwork. The remaining work is to verify and/or assign network and 		*/
	/* host addresses to these interfaces. 											*/

	/* 3 cases are possible. 1) None of the discovered interfaces have assignments;	*/
	/* 2) one or more of the interfaces have assignments and these are consistent; 	*/
	/* 3) more than one interface has an assignment, and these are inconsistent. 	*/

	/* In order to perform the analysis, we need to obtain the interface objects	*/
	/* associated with these interfaces. These will have potential assignments. 	*/
	/* We can use the link-to-interface mapping tables that have been built up		*/
	/* by the FC processes to help us do this. We know these have completed for all	*/
	/* FC objects in the internetwork, because they are in an earlier event-phase	*/

	/* For each of the objects in the collection, find the appropriate interface	*/
	/* and add this information to the objects themselves. 							*/
	collection_size = op_prg_list_size (interface_collection.same_net_interface_listptr);
	
	if (LTRACE_FC_ACTIVE)
		printf ("Collection Size: %d\n\n", collection_size);

	/* We start the pot ID from 1, as the zero is reserved for the FL port          */
	/* If this function has been called by an interface which belongs to the loop   */
	/* topology, then a separate addressing scheme is used. We do the following:    */
	/* 1. Sort the list of interfaces on the basis of priority                      */
	/*    FL has the highest priority, then Servers and then Storage Devices        */
	/* 2. Assign the port ID in the serial order.                                   */
	if (loop_intf)
		{
		/* Get the domain ID for the loop */
		cache_entry_ptr = fc_supp_get_entry_from_global_cache (interface_objid);
		loop_domian_id  = cache_entry_ptr->port_address.domain_id;
		
		/* Get the area ID */
		loop_area_id = fc_supp_get_area_id ();
		
		/* Set the starting value of the port_id for the NL ports */
		al_pa = 1;

		/* Sort the list of interfaces based upon the priority    */
		op_prg_list_sort (interface_collection.same_net_interface_listptr, fc_supp_intf_collection_comp_proc);
		
		for (i = 0; i < collection_size; i++)
			{
			/* Obtain the i_th selected interface. */
			iface_object_ptr = (FcT_Net_Traversal_Object*) 
				op_prg_list_access (interface_collection.same_net_interface_listptr, i);

			/* Determine the interface (port) type in order to correctly assign */
			/* the address.                                                     */
			temp_table_ptr = fc_supp_link_iface_table_get (iface_object_ptr->node_objid);
			
			fc_supp_get_intf_info_from_table (temp_table_ptr, iface_object_ptr->intf_objid, OPC_NIL, OPC_NIL, &port_type);
			
			if ((port_type != FcC_Port_Type_NL) && (port_type != FcC_Port_Type_FL) &&
				(port_type != FcC_Port_Type_Hub_Port))
				continue;

			/* Get access to the cache entry to assign the address for the intf */
			cache_entry_ptr = fc_supp_get_entry_from_global_cache (iface_object_ptr->intf_objid);
			
			if (cache_entry_ptr == OPC_NIL)
				{
	  			/* Create a new entry for the global intf cache. This cache will */
				/* be used to read the value of the interface in the pr. model   */
				cache_entry_ptr = (FcT_Intf_Cache_Entry*) op_prg_mem_alloc (sizeof (FcT_Intf_Cache_Entry));
				
				cache_entry_ptr->intf_objid = iface_object_ptr->intf_objid;
				op_prg_list_insert (fc_global_intf_cache, cache_entry_ptr, OPC_LISTPOS_TAIL);

				/* Get access to the cache entry to assign the address for the intf */
				cache_entry_ptr = fc_supp_get_entry_from_global_cache (iface_object_ptr->intf_objid);
				cache_entry_ptr->visited = OPC_FALSE;
				
				cache_entry_ptr->port_address.domain_id = loop_domian_id;
				}

			/* If this port has already been assigned an address, continue       */
		   	if (fc_supp_intf_already_visited (iface_object_ptr->intf_objid))
				{
				continue;
				}

			
			/* Assign the address */
			cache_entry_ptr->visited                = OPC_TRUE;
			cache_entry_ptr->port_address.area_id   = loop_area_id;
			
			if (port_type == FcC_Port_Type_FL)
				{	
				if (!fl_intf_id_assigned)
					{
					cache_entry_ptr->port_address.port_id = 0;
					al_pa--;
					fl_intf_id_assigned = OPC_TRUE;
					}
				else
					op_sim_end ("We cannot have two FL ports in the same loop", "", "", "");
				}
			else
				{
				if (al_pa == 127)
					op_sim_end ("We cannot have more than 126 end-devices connected to a single loop", "", "", "");
				
				cache_entry_ptr->port_address.port_id = al_pa;
				}
			if (LTRACE_FC_ACTIVE)
				{
				/* Print the address                                             */
				fc_supp_port_addr_print (msg, &(cache_entry_ptr->port_address));
				printf ("Loop: Node: %d \tAddress: %s\n", iface_object_ptr->node_objid, msg);
				}
			
			/* Increase the port id for future assignment                    */
			al_pa++;
			}	
  
		FRET (OPC_COMPCODE_SUCCESS);
		}
	else if (switch_intf)
		{		
		/* This is an extra loop that we are undergoing in order to determine */
		/* how many new unaddressed interfaces we have in the collection. If  */
		/* there are more than one, we will get out of the loop as it does not*/
		/* require any special treatment, but if there is just one we will    */
		/* address it separately.                                             */
		for (i = 0; i < collection_size; i++)
			{
			/* Obtain the i_th selected interface. */
			iface_object_ptr = (FcT_Net_Traversal_Object*) 
				op_prg_list_access (interface_collection.same_net_interface_listptr, i);
			
            /* If this port has already been assigned an address, continue       */
		   	if (!fc_supp_intf_already_visited (iface_object_ptr->intf_objid))
				new_intf++;
			
			/* Also, if all the interfaces in this collection belong to a     */
			/* private loop, then we will not undergo another GW for the      */
			/* addressing. We will simply assign the PRIVATE domain ID        */
			temp_table_ptr = fc_supp_link_iface_table_get (iface_object_ptr->node_objid);
			
			fc_supp_get_intf_info_from_table (temp_table_ptr, iface_object_ptr->intf_objid, OPC_NIL, OPC_NIL, &port_type);
			
			if (port_type == FcC_Port_Type_FL)
				found_FL_port = OPC_TRUE;
			
			if (port_type == FcC_Port_Type_Hub_Port)
				found_Hub_port = OPC_TRUE;			
			}
		
		if (found_Hub_port && !found_FL_port)
			{
			/* Sort the list of interfaces based upon the priority    */
			op_prg_list_sort (interface_collection.same_net_interface_listptr, fc_supp_intf_collection_comp_proc);
			
			private_loop = OPC_TRUE;
			}
		
		if ((new_intf > 1) && !private_loop)
			{
			/* Get the default area ID for this subnet and the domain ID as well */	
			domain_id = fc_supp_get_domain_id ();	
			def_area_id = fc_supp_get_area_id ();
			}

		for (i = 0; i < collection_size; i++)
			{
			/* Obtain the i_th selected interface. */
			iface_object_ptr = (FcT_Net_Traversal_Object*) 
				op_prg_list_access (interface_collection.same_net_interface_listptr, i);
						
			/* Check to see if an address is assigned to this interface or not. */
			/* If the address is not assigned we will proceed further else we   */
			/* will skip the assignment procedure.                              */
			cache_entry_ptr = fc_supp_get_entry_from_global_cache (iface_object_ptr->intf_objid);

			if (cache_entry_ptr == OPC_NIL)
				{
	  			/* Create a new entry for the global intf cache. This cache will */
				/* be used to read the value of the interface in the pr. model   */
				cache_entry_ptr = (FcT_Intf_Cache_Entry*) op_prg_mem_alloc (sizeof (FcT_Intf_Cache_Entry));
				
				cache_entry_ptr->intf_objid = iface_object_ptr->intf_objid;
				op_prg_list_insert (fc_global_intf_cache, cache_entry_ptr, OPC_LISTPOS_TAIL);
				
				/* Get access to the cache entry to assign the address for the intf */
				cache_entry_ptr = fc_supp_get_entry_from_global_cache (iface_object_ptr->intf_objid);
				cache_entry_ptr->visited = OPC_FALSE;
				}

			/* If this port has already been assigned an address, continue       */
		   	if (fc_supp_intf_already_visited (iface_object_ptr->intf_objid))
				{
				continue;
				}
			
			/* We reach here as the interface is not assigned an address.       */
			/* Determine the interface (port) type in order to correctly assign */
			/* the address.                                                     */
			temp_table_ptr = fc_supp_link_iface_table_get (iface_object_ptr->node_objid);
			
			fc_supp_get_intf_info_from_table (temp_table_ptr, iface_object_ptr->intf_objid, OPC_NIL, OPC_NIL, &port_type);
			
			if (LTRACE_FC_ACTIVE)
				printf ("Switch GW: Intf objid: %d\tPort type: %d\t", iface_object_ptr->intf_objid, port_type);
			
			/* Go over the normal procedure for address assignment if there are */
			/* more than one interfaces in the collection list. If there is     */
			/* just one interface in thelist, this implies that the interface   */
			/* is not connected to any of the switches or hubs and is a p2p link*/
			/* In that case, we will assign a default domain and area IDs       */
			if ((new_intf > 1) && !private_loop)
				{
				cache_entry_ptr->port_address.domain_id = domain_id;
				
				/* Assign the address only if the port type is not Nl / FL          */
				/* In those cases, we will do another graph walk to determine the   */
				/* devices in the loop and assign addresses accordingly             */
				if ((port_type != FcC_Port_Type_NL) && (port_type != FcC_Port_Type_FL) && (port_type != FcC_Port_Type_Hub_Port))
					{	
					/* Assign the address and insert the object into the global list */
					cache_entry_ptr->visited                = OPC_TRUE;
					cache_entry_ptr->port_address.area_id   = def_area_id;
					cache_entry_ptr->port_address.port_id   = port_id;
					
					if (LTRACE_FC_ACTIVE)
						{
						/* Print the address                                             */
						fc_supp_port_addr_print (msg, &(cache_entry_ptr->port_address));
						printf ("Node: %d \tAddress: %s\n", iface_object_ptr->node_objid, msg);
						}
					
					/* Increase the port id for future assignment                    */
					port_id++;
					}
				else
					{
					/* Assign the address and insert the object into the global list */
					/* The bool is set to FALSE since the address has not been       */
					/* assigned yet.                                                 */
					cache_entry_ptr->visited                = OPC_FALSE;
					cache_entry_ptr->port_address.area_id   = -1;
					cache_entry_ptr->port_address.port_id   = -1;
					
					/* Call the function to resolve the loop address for this and    */
					/* and the rest of the interfaces in the loop.                   */
					fc_supp_addr_resolve (iface_object_ptr->intf_objid, temp_table_ptr, iface_object_ptr->node_objid, OPC_TRUE, OPC_FALSE);
					}
				}
			else
				{
				/* Assign default addresses to these nodes.                          */
				cache_entry_ptr->visited                = OPC_TRUE;
				cache_entry_ptr->port_address.port_id   = def_port_id++;
				cache_entry_ptr->port_address.area_id   = 0;
				cache_entry_ptr->port_address.domain_id = FCC_DOMAIN_PRIVATE;					
				}
			
			} /* End of the for loop */
		
		FRET (OPC_COMPCODE_SUCCESS);
		} /* end of else */
	else
		{
		/* This is the complete fabric within this gateway region  */
		
		/* Reset the domain ID. This will only be done in case of the iFCP gateway in the */
		/* address translation mode                                                       */
		gateway_mode = fc_supp_get_gateway_mode ();
		if (gateway_mode == FCC_FC_IP_MODE_IFCP_TRANSLATION)
			{
			fc_supp_reset_domain_id ();		
			
			/* Re-initialize the default port ID to be zero. */
			def_port_id = 0;
			}
		
		for (i = 0; i < collection_size; i++)
			{
			/* Obtain the i_th selected interface. */
			iface_object_ptr = (FcT_Net_Traversal_Object*) 
				op_prg_list_access (interface_collection.same_net_interface_listptr, i);
			
			/* Check to see if an address is assigned to this interface or not. */
			/* If the address is not assigned we will proceed further else we   */
			/* will skip the assignment procedure.                              */
			cache_entry_ptr = fc_supp_get_entry_from_global_cache (iface_object_ptr->intf_objid);
			if (cache_entry_ptr != OPC_NIL)
				continue;
			
			/* We reach here as the interface is not assigned an address.       */
			/* Determine the interface (port) type in order to correctly assign */
			/* the address.                                                     */
			temp_table_ptr = fc_supp_link_iface_table_get (iface_object_ptr->node_objid);
			
			fc_supp_get_intf_info_from_table (temp_table_ptr, iface_object_ptr->intf_objid, OPC_NIL, OPC_NIL, &port_type);
			
			if (LTRACE_FC_ACTIVE)
				printf ("Fabric GW: Intf objid: %d\tPort type: %d\n", iface_object_ptr->intf_objid, port_type);
			
			/* Create a new entry for the global intf cache. This cache will */
			/* be used to read the value of the interface in the pr. model   */
			cache_entry_ptr = (FcT_Intf_Cache_Entry*) op_prg_mem_alloc (sizeof (FcT_Intf_Cache_Entry));
			
			/* Set the default values                                        */
			cache_entry_ptr->visited                = OPC_FALSE;
			cache_entry_ptr->port_address.domain_id = -1;
			cache_entry_ptr->port_address.area_id   = -1;
			cache_entry_ptr->port_address.port_id   = -1;
			cache_entry_ptr->intf_objid             = iface_object_ptr->intf_objid;
						
			op_prg_list_insert (fc_global_intf_cache, cache_entry_ptr, OPC_LISTPOS_TAIL);
			
			/* Call the function to resolve the switch address for this and    */
			/* and the rest of the interfaces in the switch.                   */
			fc_supp_addr_resolve (iface_object_ptr->intf_objid, temp_table_ptr, iface_object_ptr->node_objid, OPC_FALSE, OPC_TRUE);		   		
			}
		
		FRET (OPC_COMPCODE_SUCCESS);
		}
	}

void
fc_supp_get_intf_info_from_table (List* table_ptr, Objid intf_objid, Objid* link_objid_ptr, int* intf_index_ptr, FcT_Port_Type* port_type_ptr)
	{
	int							j;
	FcT_Link_Iface_Entry*		entry_ptr;
	int                         max_index = 0;

	/** This function returns the requested values after looking up from the table **/
	FIN (fc_supp_get_intf_info_from_table (List* table_ptr, Objid intf_objid, Objid* link_objid_ptr, int* intf_index_ptr, FcT_Port_Type* port_type_ptr));

	max_index = op_prg_list_size (table_ptr);

	for (j = 0; j < max_index; j++)
		{
		entry_ptr = (FcT_Link_Iface_Entry*) op_prg_list_access (table_ptr, j);
		
		if (entry_ptr->interface_objid == intf_objid)
			{
			if (link_objid_ptr != OPC_NIL)
				*link_objid_ptr = entry_ptr->link_objid;
			if (intf_index_ptr != OPC_NIL)
				*intf_index_ptr = entry_ptr->interface_index;
			if (port_type_ptr != OPC_NIL)
				*port_type_ptr = entry_ptr->port_type;
			break;
			}
		}
	
	if (j == max_index)
		op_sim_end ("Unable to find interface information", "" ,"", "");
	
	FOUT;
	}

void
fc_supp_get_intf_id_from_table (List* table_ptr, Objid* intf_objid_ptr, Objid link_objid)
	{
	int							j;
	FcT_Link_Iface_Entry*		entry_ptr;
	int                         max_index = 0;

	/** This function returns the requested values after looking up from the table **/
	FIN (fc_supp_get_intf_id_from_table (List* table_ptr, Objid* intf_objid_ptr, Objid link_objid));

	max_index = op_prg_list_size (table_ptr);

	for (j = 0; j < max_index; j++)
		{
		entry_ptr = (FcT_Link_Iface_Entry*) op_prg_list_access (table_ptr, j);
		
		if (entry_ptr->link_objid == link_objid)
			{
			if (intf_objid_ptr != OPC_NIL)
				{
				*intf_objid_ptr = entry_ptr->interface_objid;
				break;
				}
			}
		}
	
	if (j == max_index)
		*intf_objid_ptr = OPC_INT_INVALID;
	
	
	FOUT;
	}


Boolean 
fc_supp_link_fc_capable (List* table_ptr, Objid link_objid)
	{
	Boolean                     ret_value = OPC_FALSE;
	int							j;
	FcT_Link_Iface_Entry*		entry_ptr;
	int                         max_index = 0;

	/** Check to see if the entry for this link object exists **/
	/** If yes, return TRUE                                   **/
	FIN (fc_supp_link_fc_capable (List* table_ptr, Objid link_objid));

	max_index = op_prg_list_size (table_ptr);
	
	for (j = 0; j < max_index; j++)
		{
		entry_ptr = (FcT_Link_Iface_Entry*) op_prg_list_access (table_ptr, j);
		
		if (entry_ptr->link_objid == link_objid)
			{
			ret_value = OPC_TRUE;
			break;
			}
		}
	
	FRET (ret_value);
	}



Boolean
fc_supp_intf_already_visited (Objid intf_objid)
	{
	FcT_Intf_Cache_Entry*	entry_ptr	= 	OPC_NIL;
	int                     num_intf    =   0;
	int						intf_index	= 	0;
	
	/** Check to see if this intf has already been visited by **/
	/** the auto-addressing algorithm. If this is the case,   **/
	/** then return true, else false.                         **/
	FIN (fc_supp_intf_already_visited (Objid intf_objid));
	
	num_intf = op_prg_list_size (fc_global_intf_cache);
	
	for (intf_index = 0; intf_index < num_intf; intf_index++)
		{
		entry_ptr = (FcT_Intf_Cache_Entry*) op_prg_list_access (fc_global_intf_cache, intf_index);
		
		if (entry_ptr != OPC_NIL)
			{
			if ((entry_ptr->intf_objid == intf_objid) && entry_ptr->visited)			
				FRET (OPC_TRUE);			
			}
		}

	FRET (OPC_FALSE);
	}

FcT_Intf_Cache_Entry*
fc_supp_get_entry_from_global_cache (Objid intf_objid)
	{
	FcT_Intf_Cache_Entry*	entry_ptr	= 	OPC_NIL;
	int                     num_intf    =   0;
	int						intf_index 	=	0;	
	
	/** This function returns the entry correcponding to **/
	/** the interface object ID provided                 **/
	FIN (fc_supp_get_entry_from_global_cache (Objid intf_objid));
	
	num_intf = op_prg_list_size (fc_global_intf_cache);
	
	for (intf_index = 0; intf_index < num_intf; intf_index++)
		{
		entry_ptr = (FcT_Intf_Cache_Entry*) op_prg_list_access (fc_global_intf_cache, intf_index);
		
		if ((entry_ptr != OPC_NIL) && (entry_ptr->intf_objid == intf_objid))
			{
			FRET (entry_ptr);
			}
		}

	FRET (OPC_NIL);
	}
	

FcT_Node_Type
fc_supp_get_node_type (Objid node_objid)
	{
	FcT_Node_Type  node_type            = FcC_Node_Type_Invalid;
/*	double		   temp_value			= OPC_DBL_INVALID; */
	
	int			module_count 		=	0;
	int			index				=	0;
	Objid		mod_objid;
	char		pr_model_name [1024];
	Boolean     loop_break = OPC_FALSE;
	
	/** This function return the type of node **/
	FIN (fc_supp_get_node_type (Objid node_objid));
	
	module_count = op_topo_child_count (node_objid, OPC_OBJMTYPE_QPS);
	
	for (index = 0; index < module_count; index++)
		{
		/* Get the object ID of the module			*/
		mod_objid = op_topo_child (node_objid, OPC_OBJMTYPE_QPS, index);
		
		if (op_ima_obj_attr_exists (mod_objid, "process model"))
			{
			/* Get the attribute of the module and see 	*/
			/* if ip_dispatch pr model is there			*/
			op_ima_obj_attr_get (mod_objid, "process model", &pr_model_name);
			
			if (strcmp (pr_model_name, "fc_switch") == 0)
				{
				node_type = FcC_Node_Type_Switch;
				loop_break = OPC_TRUE;
				}
			
			if (strcmp (pr_model_name, "fc_hub") == 0)
				{
				node_type = FcC_Node_Type_Hub;
				loop_break = OPC_TRUE;
				}
			}
		if (loop_break)
			break;
		}
	
	if (index == module_count)
		node_type = FcC_Node_Type_End_Device;
	
	FRET (node_type);
	
	/*
	  fc_supp_get_info_from_pr_registry (node_objid, Fc_SuppC_Info_Type_Node_Type, (void *) (&temp_value));
	  
	  FRET ((FcT_Node_Type) temp_value);	
	*/
	}


void
fc_supp_get_info_from_pr_registry (Objid node_objid, int info_type, void* ret_value)
	{
	List*         temp_proc_hndl_lptr;
	OmsT_Pr_Handle proc_hndl;


	/** This function accesses the process registry and provides the **/
	/** requested information                                        **/
	FIN (fc_supp_get_info_from_pr_registry (Objid node_objid, int info_type, void* ret_value));
	
	/* Use Process Discovery for getting this information.   */
	temp_proc_hndl_lptr = op_prg_list_create ();
	op_prg_list_init (temp_proc_hndl_lptr);	
	oms_pr_process_discover (OPC_OBJID_INVALID, temp_proc_hndl_lptr, 
		"process name",	OMSC_PR_STRING, "fc_arm",
		"node objid", 	OMSC_PR_OBJID,	node_objid, 
		OPC_NIL);

	if (op_prg_list_size (temp_proc_hndl_lptr) > 0)
		{
		/* Get the process handle */
		proc_hndl = (OmsT_Pr_Handle) op_prg_list_remove (temp_proc_hndl_lptr, OPC_LISTPOS_HEAD);
		
		switch (info_type)
			{
			case Fc_SuppC_Info_Type_Node_Type:
				{
				oms_pr_attr_get (proc_hndl, 
					"node type",     OMSC_PR_NUMBER,   ret_value,
					OPC_NIL);
				
				break;
				}

			default:
				break;

			}
		
		}
	
	/* Free up the memory */
	op_prg_list_free (temp_proc_hndl_lptr);
	op_prg_mem_free (temp_proc_hndl_lptr);

	FOUT;
	}


Boolean
fc_supp_node_has_ip_module (Objid node_objid)
	{
	Boolean    	ret_value           = OPC_FALSE;
	int			module_count 		=	0;
	int			index				=	0;
	Objid		mod_objid;
	char		pr_model_name [1024];
	
	/** This function determines if the node has an IP **/
	/** module or not.                                 **/
	FIN (fc_supp_node_has_ip_module (Objid node_objid));
	
	module_count = op_topo_child_count (node_objid, OPC_OBJMTYPE_QPS);
	
	for (index = 0; index < module_count; index++)
		{
		/* Get the object ID of the module			*/
		mod_objid = op_topo_child (node_objid, OPC_OBJMTYPE_QPS, index);
		
		if (op_ima_obj_attr_exists (mod_objid, "process model"))
			{
			/* Get the attribute of the module and see 	*/
			/* if ip_dispatch pr model is there			*/
			op_ima_obj_attr_get (mod_objid, "process model", &pr_model_name);
			
			if (strcmp (pr_model_name, "ip_dispatch") == 0)
				ret_value = OPC_TRUE;
			}
		}
	
	FRET (ret_value);
	}

FcT_Net_Traversal_Object*
fc_supp_net_trav_interface_create (void)
	{
	FcT_Net_Traversal_Object*		object_ptr;

	/* Allocates a new network traversal or 'interface' object used to 	*/
	/* collect information during a gw-based network exploration. 		*/
	FIN (fc_supp_net_trav_interface_create (void));

	object_ptr = (FcT_Net_Traversal_Object*) op_prg_mem_alloc (sizeof (FcT_Net_Traversal_Object));

	object_ptr->node_objid = OPC_OBJID_INVALID;
	object_ptr->link_objid = OPC_OBJID_INVALID;
	object_ptr->intf_objid = OPC_OBJID_INVALID;
	object_ptr->intf_index = -1;

	FRET (object_ptr);
	}


Boolean
fc_supp_net_trav_node_already_visited (FcT_Interface_Collection* collection_state_ptr, Objid attached_node_objid)
	{
	Objid*		object_ptr;
	int			i;
	int         max_index = 0;

	/** Determines if a particular node (e.g., a device in the network connected by links),	**/
	/** has already been reached during construction of a particular collection. 			**/
	FIN (fc_supp_net_trav_node_already_visited (FcT_Interface_Collection* collection_state_ptr, Objid attached_node_objid));
	
	max_index = op_prg_list_size (collection_state_ptr->visited_node_listptr);

	for (i = 0; i < max_index; i++)
		{
		/* Access the i_th visited node. */
		object_ptr = (Objid*) op_prg_list_access (collection_state_ptr->visited_node_listptr, i);

		/* ### The value of the node id is pointed to by the object_ptr	*/
		if (object_ptr != OPC_NIL && *object_ptr == attached_node_objid)
			FRET (OPC_TRUE);
		}

	FRET (OPC_FALSE);
	}

Boolean
fc_supp_net_trav_interface_already_visited (FcT_Interface_Collection* collection_state_ptr,
		Objid attached_node_objid, Objid link_objid)
	{
	FcT_Net_Traversal_Object*		object_ptr;
	int								i;
	int                             max_index;

	/* Determines if a particular "interface" (in this case viewed as a node-link pair)	*/
	/* has already been reached during construction of a particular collection. 		*/
	FIN (fc_supp_net_trav_interface_is_visited (FcT_Interface_Collection* collection_state_ptr, ...));

	max_index = op_prg_list_size (collection_state_ptr->visited_interface_listptr);

	for (i = 0; i < max_index; i++)
		{
		/* Access the i_th visited interface. */
		object_ptr = (FcT_Net_Traversal_Object*) op_prg_list_access (
			collection_state_ptr->visited_interface_listptr, i);

		if (object_ptr->node_objid == attached_node_objid &&
			object_ptr->link_objid == link_objid)
			{
			FRET (OPC_TRUE);
			}
		}

	FRET (OPC_FALSE);
	}

void
fc_supp_net_trav_interface_remove (FcT_Interface_Collection* collection_ptr, Objid node_objid, Objid link_objid)
	{
	FcT_Net_Traversal_Object*		object_ptr;
	int								i;
	int                             max_index;
	FcT_Intf_Cache_Entry*           cache_entry_ptr;

	/** This function removes the interface with the given node and link objid **/
	/** It also sets the entry in the global list as FALSE                     **/
	FIN (fc_supp_net_trav_interface_remove (FcT_Interface_Collection* collection_ptr, Objid node_objid, Objid link_objid));
	
	max_index = op_prg_list_size (collection_ptr->visited_interface_listptr);
	
	for (i = 0; i < max_index; i++)
		{
		/* Access the i_th visited interface. */
		object_ptr = (FcT_Net_Traversal_Object*) op_prg_list_access (collection_ptr->visited_interface_listptr, i);
		
		if (object_ptr->node_objid == node_objid &&
			object_ptr->link_objid == link_objid)
			{		
			if (LTRACE_FC_ACTIVE)
				printf ("Removing entry: node: %d link: %d intf: %d\n", object_ptr->node_objid, object_ptr->link_objid, object_ptr->intf_objid);
			
			object_ptr = (FcT_Net_Traversal_Object*) op_prg_list_remove (collection_ptr->visited_interface_listptr, i);
			
			/* Get access to the cache entry and set the visited to be false */
			cache_entry_ptr = fc_supp_get_entry_from_global_cache (object_ptr->intf_objid);
			cache_entry_ptr->visited = OPC_FALSE;
			}
		}

	max_index = op_prg_list_size (collection_ptr->same_net_interface_listptr);
	
	for (i = 0; i < max_index; i++)
		{
		/* Access the i_th visited interface. */
		object_ptr = (FcT_Net_Traversal_Object*) op_prg_list_access (collection_ptr->same_net_interface_listptr, i);
		
		if (object_ptr->node_objid == node_objid &&
			object_ptr->link_objid == link_objid)
			{
			
			if (LTRACE_FC_ACTIVE)
				printf ("Removing entry: node: %d link: %d intf: %d\n", object_ptr->node_objid, object_ptr->link_objid, object_ptr->intf_objid);
			
			object_ptr = (FcT_Net_Traversal_Object*) op_prg_list_remove (collection_ptr->same_net_interface_listptr, i);
			
			/* Get access to the cache entry and set the visited to be false */
			cache_entry_ptr = fc_supp_get_entry_from_global_cache (object_ptr->intf_objid);
			cache_entry_ptr->visited = OPC_FALSE;
			}
		}

	
	FOUT;
	}

Objid
fc_supp_net_trav_get_conn_end_device (Objid node_objid, FcT_Interface_Collection* collection_ptr, Objid* conn_switch_objid_ptr, Objid* conn_hub_objid_ptr)
	{
	Objid                           return_objid             = OPC_OBJID_INVALID;
	FcT_Net_Traversal_Object*		object_ptr;
	int								i;
	int                             max_index;
	int                             num_connections          = OPC_INT_INVALID;             
	FcT_Port_Type                   attached_port_type;
	List*                           link_iface_table_ptr     = OPC_NIL;
	Boolean                         end_device_found         = OPC_FALSE;
	Boolean                         switch_found             = OPC_FALSE;
	Boolean                         hub_found                = OPC_FALSE;
	
	/** This function determines if there is any end-device connected to the given node  **/
	/** from the given list                                                              **/
	FIN (fc_supp_net_trav_get_conn_end_device (Objid node_objid, FcT_Interface_Collection* collection_ptr, ...));
	
	max_index = op_prg_list_size (collection_ptr->visited_interface_listptr);
	
	for (i = 0; i < max_index; i++)
		{
		/* Access the i_th visited interface. */
		object_ptr = (FcT_Net_Traversal_Object*) op_prg_list_access (collection_ptr->visited_interface_listptr, i);

		/* Get the port type of the attached node    */
		link_iface_table_ptr = fc_supp_link_iface_table_get (object_ptr->node_objid);
		
		/* Determine the port type for this interface. */
		fc_supp_get_intf_info_from_table (link_iface_table_ptr, object_ptr->intf_objid, OPC_NIL, OPC_NIL, &attached_port_type);
				
		/* If the port type is that of end-device, check to see if there exist a */
		/* link between this node and the given node                             */
		if (((attached_port_type == FcC_Port_Type_N) || (attached_port_type == FcC_Port_Type_NL)) &&
			(node_objid != object_ptr->node_objid))
			{
			if (!end_device_found)
				{
				num_connections = op_topo_connect_count (object_ptr->node_objid, node_objid, OPC_OBJMTYPE_LINK);
				if (num_connections > 0)
					{
					if (LTRACE_FC_ACTIVE)
						printf ("End Device Entry: Node: %d Attached node: %d link: %d Port: %d\n", node_objid, object_ptr->node_objid, 
							object_ptr->link_objid, attached_port_type);
					
					return_objid = object_ptr->node_objid;
					end_device_found = OPC_TRUE;
					}
				}
			}
		else if ((attached_port_type == FcC_Port_Type_F) && (node_objid != object_ptr->node_objid))
			{
			if (!switch_found)
				{
				num_connections = op_topo_connect_count (object_ptr->node_objid, node_objid, OPC_OBJMTYPE_LINK);
				if (num_connections > 0)
					{
					if (LTRACE_FC_ACTIVE)
						printf ("Switch Entry: Node: %d Attached node: %d link: %d Port: %d\n", node_objid, object_ptr->node_objid, 
							object_ptr->link_objid, attached_port_type);
					
					*conn_switch_objid_ptr = object_ptr->node_objid;
					switch_found = OPC_TRUE;
					}
				}
			}
		else if ((attached_port_type == FcC_Port_Type_Hub_Port) && (node_objid != object_ptr->node_objid) 
			&& (conn_hub_objid_ptr != OPC_NIL))
			{
			if (!hub_found)
				{
				num_connections = op_topo_connect_count (object_ptr->node_objid, node_objid, OPC_OBJMTYPE_LINK);
				if (num_connections > 0)
					{
					if (LTRACE_FC_ACTIVE)
						printf ("Hub Entry: Node: %d Attached node: %d link: %d Port: %d\n", node_objid, object_ptr->node_objid, 
							object_ptr->link_objid, attached_port_type);
					
					*conn_hub_objid_ptr = object_ptr->node_objid;
					hub_found = OPC_TRUE;
					}
				}
			}
		}
		
	FRET (return_objid);
	}

void
fc_supp_net_trav_node_visited_list_add (FcT_Interface_Collection* collection_ptr, Objid node_objid)
	{
	Objid * 	node_objid_ptr;

	/* Adds a record to an interface collection to indicate that a given 	*/
	/* node has already been reached by a gw exploration. 		*/
	FIN (fc_supp_net_trav_node_visited_list_add (collection_ptr, ...));

	/* ### Allocate memory for the objid and store a pointer to it in the list	*/	
	/* instead of directly storing the objid in the list.						*/
	node_objid_ptr = (Objid *) op_prg_mem_alloc (sizeof (Objid));
	*node_objid_ptr = node_objid;
	
	op_prg_list_insert (collection_ptr->visited_node_listptr, (void*) node_objid_ptr, OPC_LISTPOS_TAIL);

	FOUT;
	}

void
fc_supp_net_trav_interface_visited_list_add (FcT_Interface_Collection* collection_ptr,
	Objid attached_node_objid, Objid link_objid)
	{
	FcT_Net_Traversal_Object*		copy_object_ptr;
	List*                           copy_object_table_ptr;

	/* Adds a record to an interface collection to indicate that a given 	*/
	/* node-link pair have already been reached by a gw exploration. 		*/
	FIN (fc_supp_net_trav_interface_visited_list_add (collection_ptr, ...));

	copy_object_ptr = fc_supp_net_trav_interface_create ();
	copy_object_ptr->node_objid = attached_node_objid;
	copy_object_ptr->link_objid = link_objid;

	copy_object_table_ptr = fc_supp_link_iface_table_get (attached_node_objid);
	fc_supp_get_intf_id_from_table (copy_object_table_ptr, &(copy_object_ptr->intf_objid), link_objid);

	op_prg_list_insert (collection_ptr->visited_interface_listptr, (void*) copy_object_ptr,
		OPC_LISTPOS_TAIL);

	FOUT;
	}

void
fc_supp_net_trav_fabric_neighbor_query (void* collection_state_ptr, void* objptr, List* neighbor_listptr)
	{	
	/** This is just a cover function for the actual neighbor query function **/
	/** as we pass in an extra parameter to distinguish between the fabric   **/
	/** and the loop topologies.                                             **/
	FIN (fc_supp_net_trav_fabric_neighbor_query (void* collection_state_ptr, void* objptr, List* neighbor_listptr));

	fc_supp_net_trav_neighbor_query (collection_state_ptr, objptr, neighbor_listptr, OPC_FALSE, OPC_FALSE);
	
	FOUT;
	}

void
fc_supp_net_trav_switch_neighbor_query (void* collection_state_ptr, void* objptr, List* neighbor_listptr)
	{	
	/** This is just a cover function for the actual neighbor query function **/
	/** as we pass in an extra parameters to distinguish between the fabric  **/
	/** and the loop topologies.                                             **/
	FIN (fc_supp_net_trav_switch_neighbor_query (void* collection_state_ptr, void* objptr, List* neighbor_listptr));

	fc_supp_net_trav_neighbor_query (collection_state_ptr, objptr, neighbor_listptr, OPC_FALSE, OPC_TRUE);
	
	FOUT;
	}

void
fc_supp_net_trav_loop_neighbor_query (void* collection_state_ptr, void* objptr, List* neighbor_listptr)
	{	
	/** This is just a cover function for the actual neighbor query function **/
	/** as we pass in an extra parameter to distinguish between the fabric   **/
	/** and the loop topologies.                                             **/
	FIN (fc_supp_net_trav_loop_neighbor_query (void* collection_state_ptr, void* objptr, List* neighbor_listptr));

	fc_supp_net_trav_neighbor_query (collection_state_ptr, objptr, neighbor_listptr, OPC_TRUE, OPC_FALSE);
	
	FOUT;
	}


void
fc_supp_net_trav_neighbor_query (void* collection_state_ptr, void* objptr, List* neighbor_listptr, Boolean loop_intf, Boolean switch_intf)
	{
	FcT_Interface_Collection*	collection_ptr;
	FcT_Net_Traversal_Object*	center_object_ptr;
	FcT_Net_Traversal_Object*	neighbor_object_ptr;
	FcT_Port_Type               port_type;
	Objid						link_objid;
	Objid						attached_node_objid;
	Objid                       attached_node_intf_objid;
	Objid						src_node_objid;
	Objid						dest_node_objid;
	int							attached_node_count;
	int							num_connecting_links;
	int							i, j;
	Boolean						ip_link_restrict;
	Boolean                     loop_link_restrict;
	Boolean                     is_end_device                = OPC_FALSE;
	Boolean                     is_switch                    = OPC_FALSE;
	Objid                       conn_switch_objid            = OPC_OBJID_INVALID;
	Objid                       conn_end_device_objid        = OPC_OBJID_INVALID;
	Objid                       conn_hub_objid               = OPC_OBJID_INVALID;
	Objid						nbr_objid					 = OPC_OBJID_INVALID;
	Boolean                     proceed                      = OPC_FALSE;
	List*						remote_link_iface_table_ptr;
	List*                       attached_node_table_ptr;
	int							assoc_direction;
	int							dir_count;


	/* Handler for FC network traversal using the 'gw' graph walking package. 		*/
	/* Role of this handler is to return all of the nodes attached to the specfied	*/
	/* node, regardless of whether or not they support FC. The link used to reach	*/
	/* each neighbor is also rerturned together with the node. 						*/
	/* One special case is handled for nodes which are IP capable. For IP-capable   */
	/* nodes, we wish to continue traversal only if it is possible to do so through */
    /* the FC capable interfaces on that node.                                      */
	/* In other words, we must not continue through the node to access its neighbors*/
	/* if this is done via an IP interface. Otherwise, there would be no boundary   */
	/* between subnetworks. 					                                    */

	FIN (fc_supp_net_trav_neighbor_query (void* collection_state_ptr, void* objptr, ...));

	/* Cast object back into client (FC package) form. 								*/
	center_object_ptr = (FcT_Net_Traversal_Object*)	objptr;
	collection_ptr = (FcT_Interface_Collection*) collection_state_ptr;

	/* If the node has already been visited, a condition which is entered when it	*/
	/* is subjected to the 'through_query', then we don not want to provide its		*/
	/* neighbrors again. This prevents the number of evaluated nodes from growing	*/
	/* out of control in certain topologies. 										*/
	if (fc_supp_net_trav_node_already_visited (collection_ptr, center_object_ptr->node_objid) == OPC_TRUE)
		{
		/* Return an empty list of neighboring interfaces. */
		op_prg_list_init (neighbor_listptr);
		FOUT;
		}
	else
		{
		/* Add it to the list of visited nodes to avoid retraversing it. */
		fc_supp_net_trav_node_visited_list_add (collection_ptr, center_object_ptr->node_objid);
		}

		
	/* We know that the link-interface table has been built for all nodes because it 	*/
	/* is a prerequisite for the auto addressing phase. Therefore, we can obtain the 	*/
	/* table in order to check each considered link to see if it supports the interface */
	/* of interest. 																	*/
	remote_link_iface_table_ptr = fc_supp_link_iface_table_get (center_object_ptr->node_objid);
	
	/* Determine the port type for this interface. If it is FL type, then we need to    */
	/* restrict the GW so that we do not get into another loop which might be connected */
	/* to this switch via another FL port.                                              */
	fc_supp_get_intf_info_from_table (remote_link_iface_table_ptr, center_object_ptr->intf_objid, OPC_NIL, OPC_NIL, &port_type);
	
	/* We also need to know the type of device for this node. In case this is an end    */
	/* device, we need to restrict the graph walk if the node is connected to more than */
	/* one switch because in that case, all the connected switches will have the same   */
	/* domain ID, which is incorrect.                                                   */
	if ((port_type == FcC_Port_Type_N) || (port_type == FcC_Port_Type_NL))
		{
		is_end_device = OPC_TRUE;
		
        /* If this is an end-device, we want to make sure that during the GW, we do not */
		/* include more than two end-devices in the same domain which are connected to  */
		/* each other without any switch / hub connection as we will not be routing     */
		/* data through end-devices.                                                    */
		
		/* From the given collection of interfaces, check to see if we have and end     */
		/* device already listed in there which is different from this node and is      */
		/* connected to this node. Get the objid for that node.                         */
		/* Also get the objid of the connected switch and hub                           */
		/* If there is already a hub, then we will not add the switch to the list and   */
		/* vice versa                                                                   */
		conn_end_device_objid = fc_supp_net_trav_get_conn_end_device (center_object_ptr->node_objid, collection_ptr, 
			&conn_switch_objid, &conn_hub_objid);

		/* If we have found the connected end device, but don't have the conn switch,   */
		/* we will look for the connected switch of the connected end-device.           */
		if ((conn_end_device_objid != OPC_OBJID_INVALID) && (conn_switch_objid == OPC_OBJID_INVALID))
			{
			fc_supp_net_trav_get_conn_end_device (conn_end_device_objid, collection_ptr, &conn_switch_objid, OPC_NIL);
			}
		
		if (LTRACE_FC_ACTIVE)
			printf ("Connected end-device: %d, switch: %d and hub: %d for the node: %d\n", conn_end_device_objid, conn_switch_objid, 
				conn_hub_objid, center_object_ptr->node_objid);
		
		/* If the returned objid, is INVALID, this implies that no end-device is        */
		/* attached to this end-device or if it is attached, an entry for that is not   */
		/* present. In this case, we will add the first available one if there is any   */
		}
	else if ((port_type == FcC_Port_Type_F) || (port_type == FcC_Port_Type_FL) || (port_type == FcC_Port_Type_E))
		{
		is_switch = OPC_TRUE;
		}
	
	if ((port_type == FcC_Port_Type_FL) && loop_intf)
		loop_link_restrict = OPC_TRUE;
	else
		loop_link_restrict = OPC_FALSE;

	/* Determine if the node is IP capable. If it is, impose a restriction on the outgoing 	*/
	/* interface for reaching neighbors. 													*/	
	if (LTRACE_FC_ACTIVE)
		printf ("Invoking node %d\n", center_object_ptr->node_objid);
	
	if (fc_supp_node_has_ip_module (center_object_ptr->node_objid))
		{
		/* Set a flag so that only neighbors attached via the same interface will be considered. */
		ip_link_restrict = OPC_TRUE;
		}
	else
		{
		/* Turn off the link restriction mechanism. I.e., the links chosen to reach neighbors	*/
		/* do not have to be associated with a particular interface. 							*/
		ip_link_restrict = OPC_FALSE;
		}

	/* The Topo kernel procedure package does not support a concept of 'any' direction, so	*/
	/* the following loop has to be performed twice: once for in, and once for out links. 	*/
	/* Also, it does not support the concept of in-only, out-only, and in-out; therefore	*/
	/* unfortunately, for duplex links, the same neighbor/link pair will be visited twice. 	*/
	/* Fortunately, the code that prvents cycles in the graph walk takes care of ignoring	*/
	/* the second visitation anyway. This complexity is necessary in order to make sure we	*/
	/* cover incoming simplex links and receive-only taps. 									*/
	for (assoc_direction = OPC_TOPO_ASSOC_OUT, dir_count = 0; dir_count < 2; 
		 assoc_direction = OPC_TOPO_ASSOC_IN, dir_count++)
		{
		/* Obtain the nodes attached to this one via any type of link. */
		attached_node_count = op_topo_assoc_count (center_object_ptr->node_objid,
			assoc_direction, OPC_OBJTYPE_NDFIX);

		for (i = 0; i < attached_node_count; i++)
			{
			/* Obtain the i_th attached node. */
			attached_node_objid = op_topo_assoc (center_object_ptr->node_objid,
					assoc_direction, OPC_OBJTYPE_NDFIX, i);
			
			/* If the node is an end-device, then we will walk to the node only if it is connected	*/
			/* via the interface for which this walk is initiated									*/
			if (is_end_device)
				{
				if (fc_supp_is_conn_intf_fc_enable (center_object_ptr->intf_objid, &nbr_objid))
					{
					if (nbr_objid != attached_node_objid)
						continue;
					}
				else
					continue;
				}

			/* The order of the arguments to some topo calls are sensitive to the direction of the	*/
			/* association. Therfore, set up the source and destination nodes as a function of the	*/
			/* current assoc direction.																*/ 
			if (assoc_direction == OPC_TOPO_ASSOC_OUT)
				{
				src_node_objid = center_object_ptr->node_objid;
				dest_node_objid = attached_node_objid;
				}
			else
				{
				src_node_objid = attached_node_objid;
				dest_node_objid = center_object_ptr->node_objid;
				}
			
			/* Determine which links are used to attach the two nodes. */
			num_connecting_links = op_topo_connect_count (src_node_objid, dest_node_objid, OPC_OBJMTYPE_LINK);

			/* for each connecting link, create a new record to add to the neighbor list. If there are 	*/
			/* multiple links, then the neighbor is the same, but each connection is treated separately	*/
			/* because it may make use of a separate FC interface. 										*/
			for (j = 0; j < num_connecting_links; j++)
				{
				link_objid = op_topo_connect (src_node_objid, dest_node_objid, OPC_OBJMTYPE_LINK, j);
	
				/* If neighbors are restricted to being attached via a particular interface, then 		*/
				/* skip those that are not. Note that several links may be attached to a given interface*/
				/* so checking involves actually determining which interface each link supports. 		*/
				if (ip_link_restrict)
					{
					if (!fc_supp_link_fc_capable (remote_link_iface_table_ptr, link_objid))
						{
						continue;
						}
					}
				
				if (loop_intf && loop_link_restrict)
					{
					/* If the link objid for this attached node is not the same as the one of the       */
					/* interface that we came here, then just continue. This will prevent the switch    */
					/* from going into another loop and joining it with this one.                       */
					if (link_objid != center_object_ptr->link_objid)
						continue;
					}
				
				/* Get the link-interface table for this node. Then get the interface objid and     */
				/* then determine the port type of the interface                                    */
				attached_node_table_ptr = fc_supp_link_iface_table_get (attached_node_objid);
				
				/* Get the connected node's interface ID. If this is NIL, then it may be the case	*/
				/* that the connected node is not connected via FC interface. In that case, just	*/
				/* continue.																		*/
				fc_supp_get_intf_id_from_table (attached_node_table_ptr, &attached_node_intf_objid, link_objid);
				
				if (attached_node_intf_objid == OPC_INT_INVALID)
					continue;

				/* Get the port type */
				fc_supp_get_intf_info_from_table (attached_node_table_ptr, attached_node_intf_objid, OPC_NIL,
					OPC_NIL, &port_type);
				
				/* If this is for a loop interface then we are only interested in the interfaces which  */
				/* are of type FL or NL. We will neglect all other interfaces                           */
				if (loop_intf)
					{
					if ((port_type != FcC_Port_Type_NL) && (port_type != FcC_Port_Type_FL) &&
						(port_type != FcC_Port_Type_Hub_Port))
						continue;
					}
				
				/* If the port type of the attached node is of type E, this implies that we have    */
				/* both this and the attached node as switches. In that case, ignore the attached   */
				/* node and for this node, save an entry for the interface as it belong to this     */
				/* domain.                                                                          */
				if ((port_type == FcC_Port_Type_E) && switch_intf)
					{
					/* If the current interace is not added to the list, add it.                    */
					if (!fc_supp_net_trav_interface_already_visited (collection_ptr, center_object_ptr->node_objid, link_objid))
						{
						/* Create a new network traversal object to store the neighbor information. */
						neighbor_object_ptr = fc_supp_net_trav_interface_create ();
						neighbor_object_ptr->node_objid = center_object_ptr->node_objid;
						neighbor_object_ptr->link_objid = link_objid;
						
						fc_supp_get_intf_id_from_table (remote_link_iface_table_ptr, &(neighbor_object_ptr->intf_objid), 
							link_objid);
						
						/* Add the record to the neighbor list which is the result of this procedure. */
						op_prg_list_insert (neighbor_listptr, neighbor_object_ptr, OPC_LISTPOS_TAIL);
						
						/* Also add a similar record to the list of visited interfaces to avoid cycles in the graph walk. */
						fc_supp_net_trav_interface_visited_list_add (collection_ptr, center_object_ptr->node_objid, link_objid);
						}
					continue;
					}
				
				/* Before adding this record to the neighbor list, make sure it has  not already been 	*/
				/* visited by the network traversal. In this case, just skip it. 						*/
				if (!fc_supp_net_trav_interface_already_visited (collection_ptr, attached_node_objid, link_objid))
					{
					/* If this is an end-device, add the interface only if this happens to be the first */
					/* switch, in case the attached node is a switch. Skip the interfaces for the rest  */
					/* of the switches.                                                                 */
					proceed = OPC_FALSE;
					
					if (!switch_intf)
						proceed = OPC_TRUE;
					else /* This is case when we are doing GW on switch boundaries                      */
						{
						if (!is_end_device)
							{
							proceed = OPC_TRUE;
							
							/* If this device is a switch, we would want to add this interface to the list  */
							/* if the connected device is an end-device, as this interface might be lost    */
							/* in the final list that is made. This is a reduntant step and will not do any */
							/* harm                                                                         */
							if (is_switch && (port_type == FcC_Port_Type_N))
								{
								neighbor_object_ptr = fc_supp_net_trav_interface_create ();
								neighbor_object_ptr->node_objid = center_object_ptr->node_objid;
								neighbor_object_ptr->link_objid = link_objid;
								
								fc_supp_get_intf_id_from_table (remote_link_iface_table_ptr, &(neighbor_object_ptr->intf_objid), 
									link_objid);
								
								op_prg_list_insert (neighbor_listptr, neighbor_object_ptr, OPC_LISTPOS_TAIL);
										
								fc_supp_net_trav_interface_visited_list_add (collection_ptr, center_object_ptr->node_objid, link_objid);
								
								if (LTRACE_FC_ACTIVE)
									printf ("Switch redundant interface added: %d\tNode: %d\n", 
										neighbor_object_ptr->intf_objid, center_object_ptr->node_objid);
								}
							}
						else /* This is an end-device */ 
							{
							/* This is an end device. Check what the connected device is                    */
							/* If the connected device is an end-device, we will add this interface to the list   */
							/* and also make sure that the attached device is not added as a nbr because we don't */
							/* want the attached end-device to carry on the GW within the same domain             */
							
							if (port_type == FcC_Port_Type_N)
								{
								proceed = OPC_FALSE;
								/*
								  if ((conn_end_device_objid == attached_node_objid) || (conn_end_device_objid == OPC_OBJID_INVALID))
								  {
								  proceed = OPC_TRUE;
								  conn_end_device_objid = attached_node_objid;
								  
								  neighbor_object_ptr = fc_supp_net_trav_interface_create ();
								  neighbor_object_ptr->node_objid = center_object_ptr->node_objid;
								  neighbor_object_ptr->link_objid = link_objid;
								  
								  fc_supp_get_intf_id_from_table (remote_link_iface_table_ptr, &(neighbor_object_ptr->intf_objid), 
								  link_objid);
								  
								  op_prg_list_insert (neighbor_listptr, neighbor_object_ptr, OPC_LISTPOS_TAIL);
								  
								  fc_supp_net_trav_interface_visited_list_add (collection_ptr, center_object_ptr->node_objid, link_objid);
								  
								  if (LTRACE_FC_ACTIVE)
								  printf ("End device redundant interface added: %d\tNode: %d\n", 
								  neighbor_object_ptr->intf_objid, center_object_ptr->node_objid);
								  
								  }
								  else
								  proceed = OPC_FALSE;
								*/
								}
							else if (port_type == FcC_Port_Type_F)
								{
								/* Attached device is of type Switch to the end-device */
								/* If the node is already connected to a hub, then do not proceed */
								if (conn_hub_objid != OPC_OBJID_INVALID)
									proceed = OPC_FALSE;
								
								else 
									{
									/* There is no hub connected to this node                    */
									if ((conn_switch_objid == attached_node_objid) || (conn_switch_objid == OPC_OBJID_INVALID))
										{
										proceed = OPC_TRUE;
										conn_switch_objid = attached_node_objid;
										}
									else
										{
										proceed = OPC_FALSE;
										
										/* Also make sure that the colletion list does not contain any interfaces (on */
										/* this node) which is connecting to this interface.                          */
										fc_supp_net_trav_interface_remove (collection_ptr, center_object_ptr->node_objid, link_objid); 
										}
									}
								}
							else if (port_type == FcC_Port_Type_Hub_Port)
								{
								/* If we already have a switch connected to this node, then do not proceed            */
								if (conn_switch_objid != OPC_OBJID_INVALID)
									proceed = OPC_FALSE;
								}
							}
						}
					
					if (proceed)
						{
						/* Create a new network traversal object to store the neighbor information. */
						neighbor_object_ptr = fc_supp_net_trav_interface_create ();
						neighbor_object_ptr->node_objid = attached_node_objid;
						neighbor_object_ptr->link_objid = link_objid;
						
						fc_supp_get_intf_id_from_table (attached_node_table_ptr, &(neighbor_object_ptr->intf_objid), link_objid);
						
						/* Add the record to the neighbor list which is the result of this procedure. */
						op_prg_list_insert (neighbor_listptr, neighbor_object_ptr, OPC_LISTPOS_TAIL);
						
						/* Also add a similar record to the list of visited interfaces to avoid cycles in the graph walk. */
						fc_supp_net_trav_interface_visited_list_add (collection_ptr, attached_node_objid, link_objid);
						
						if (LTRACE_FC_ACTIVE)
							printf ("Interface added: %d\tNode: %d\n", 
								neighbor_object_ptr->intf_objid, attached_node_objid);
						} /* End of if - we can proceed now                              */
					}   /* End of if -- the interface is not present in the visited list */
				}
			}
		}

	FOUT;
	}


void
fc_supp_net_trav_interface_dealloc (FcT_Net_Traversal_Object* object_ptr)
	{
	/* Releases memory for a network traversal or 'interface' object. 	*/
	FIN (fc_supp_net_trav_interface_dealloc (FcT_Net_Traversal_Object* object_ptr));

	op_prg_mem_free (object_ptr);

	FOUT;
	}


void
fc_supp_net_trav_object_useful_query (void* PRG_ARG_UNUSED(collection_state_ptr), 
	void* objptr, Boolean* useful_status)
	{
	FcT_Net_Traversal_Object*		interface_object_ptr;
	List*							table_ptr;
	Objid							link_objid;

	/* Handler for FC network traversal using the 'gw' graph walking package. 		*/
	/* Role of this handler is to determine if a node and link (representing an		*/
	/* interface) is of interest to add to the overall collection of interfaces		*/
	/* being constructed in the discovery process. 									*/
	FIN (fc_supp_net_trav_object_useful_query (collection_state_ptr, objptr, useful_status))

	/* Cast object back into client (FC package) form. 	*/
	interface_object_ptr = (FcT_Net_Traversal_Object*)	objptr;

	/* A node/link combination is of interest only if it supports the FC Protocol. 	*/
	/* This can be determined if we have a link object corresponding to the intf    */
	/* objid for this object.                                                       */
	table_ptr = fc_supp_link_iface_table_get (interface_object_ptr->node_objid);
	
	fc_supp_get_intf_info_from_table (table_ptr, interface_object_ptr->intf_objid, &link_objid, OPC_NIL, OPC_NIL);
	
	/* If the resulting link objid is valid, then the node has an FC interface and 	*/
	/* is suitable for being added to the collection. 							    */
	if (link_objid != OPC_OBJID_INVALID)
		*useful_status = OPC_TRUE;
	else
		*useful_status = OPC_FALSE;
	
	FOUT;
	}



void
fc_supp_net_trav_collection_handler (void* collection_state_ptr, void* neighbor_objptr)
	{
	FcT_Net_Traversal_Object*		new_objptr;
	FcT_Net_Traversal_Object*		objptr;
	FcT_Interface_Collection*		collection_ptr;

	/* Add an interface object that has been determined to be of interest, to the collection. */
	FIN (fc_supp_net_trav_collection_handler (void* collection_state_ptr, void* neighbor_objptr));

	/* Cast back into FC package data types. */
	new_objptr = (FcT_Net_Traversal_Object*) neighbor_objptr;
	collection_ptr = (FcT_Interface_Collection*) collection_state_ptr;

	objptr = fc_supp_net_trav_interface_create ();
	objptr->node_objid = new_objptr->node_objid;
	objptr->link_objid = new_objptr->link_objid;
	objptr->intf_objid = new_objptr->intf_objid;
	objptr->intf_index = new_objptr->intf_index;

	op_prg_list_insert (collection_ptr->same_net_interface_listptr, objptr, OPC_LISTPOS_TAIL);
	
	FOUT;
	}

void
fc_supp_net_trav_through_neighbor_query (void* collection_state_ptr, void* neighbor_objptr, Boolean* through_status_ptr)
	{
	FcT_Net_Traversal_Object*		neighbor_ptr;
	FcT_Interface_Collection*		collection_ptr;

	/* Handler for the network traversal mechanism implemented using the 'gw' graph-walking package. 	*/
	/* In this case, our mechanism for limiting the spread of the graph walk is the neighbor query		*/
	/* handler, which may return an empty list. This handler allows the graph walk to traverse any node */
	FIN (fc_supp_net_trav_through_neighbor_query (void* collection_state_ptr, void* neighbor_objptr,...))

	/* Cast back into FC package data types. 															*/
	neighbor_ptr = (FcT_Net_Traversal_Object*) neighbor_objptr;
	collection_ptr = (FcT_Interface_Collection*) collection_state_ptr;

	/* In large star cofnigurations, returning TRUE under all conditions can be dangerous, since		*/
	/* complexity of the overall collection building reaches N-to-the-N. Even if those operations are 	*/
	/* merely tests that allow no work to be performed, this is prohibitive for moderaltely large		*/
	/* star-like topologies (anything highly centralized). To prevent this, don't go through a neighbor	*/
	/* if it's already been visited through the exact same interface -- we can't discover anything new	*/
	/* anyway. 																							*/
	if (!fc_supp_net_trav_node_already_visited (collection_ptr, neighbor_ptr->node_objid))
		*through_status_ptr = OPC_TRUE;
	else
		*through_status_ptr = OPC_FALSE;
	
	FOUT;
	}	

void
fc_supp_reset_domain_id (void)
	{
	/** This function resets the global domain id so that **/
	/** we can do the re-assignment in case of the next   **/
	/** iFCP gateway                                      **/
	FIN (fc_supp_reset_domain_id (void));

	global_domain_id = 0;
	
	FOUT;
	}


int
fc_supp_get_domain_id (void)
	{
	int ret_value = 0;
	int gateway_mode = OPC_INT_INVALID;
	
	/** This function returns the domain ID from the **/
	/** global static variable                       **/
	FIN (fc_supp_get_domain_id (void));

	ret_value = global_domain_id;
	
	/* Check to see if we have exceeded the max. number of */
	/* domains that we can have in the given FC Island     */
	
	/* If we have a gateway in place in the network, then  */
	/* since we are assigning a domain ID to the gateway as*/
	/* well, the max domains can be 240 rather than 239    */
	/* assuming that there is just one gateway per island  */
	gateway_mode = fc_supp_get_gateway_mode ();
	
	if (((gateway_mode == FCC_FC_IP_MODE_NONE) && (global_domain_id > FCC_MAX_LOCAL_DOMAINS)) ||
		((gateway_mode != FCC_FC_IP_MODE_NONE) && (global_domain_id > (FCC_MAX_LOCAL_DOMAINS + 1))))
		op_sim_end ("We cannot have more than 239 domains (switches) in the FC network", "", "", "");
		
	/* Increase its value for future assignments */
	global_domain_id++;

	/* Init the Area ID to be provided for this domain */
	global_area_id = 0;

	FRET (ret_value);
	}

int
fc_supp_get_area_id (void)
	{
	int ret_value = 0;

	/** This function returns the area ID from the **/
	/** global static variable                     **/
	FIN (fc_supp_get_area_id (void));

	ret_value = global_area_id;

	/* Increase its value for future assignments */
	global_area_id++;

	FRET (ret_value);
	}

int 
fc_supp_get_num_domains (void)
	{
	/** Return the number of domains present in the network, without	**/
	/** incrementing the domain ID. This function must not be called	**/
	/** prior to address assigment. If it is called, it will have a 	**/
	/** transient value.												**/
	
	FIN (fc_supp_get_num_domains ());
	
	FRET (global_domain_id);
	}


void
fc_supp_build_global_cache (void)
	{
	/** This function will built a global list **/
	/** to hold the intf addresses and other   **/
	/** global information lists               **/
	FIN (fc_supp_build_global_list (void));
	
	if (!global_list_built)
		{
		fc_global_intf_cache         = op_prg_list_create ();
		fc_global_rte_dev_init_cache = op_prg_list_create ();

		global_list_built = OPC_TRUE;
		}
	
	FOUT;
	}

Boolean
fc_supp_is_entry_present_in_list (List* lptr, Objid node_objid)
	{
	int i, max_index;
	Objid* entry = OPC_NIL;
	
	/** This function check to see if the given objid is present **/
	/** in the list or not.                                      **/
	FIN (fc_supp_is_entry_present_in_list (List* lptr, Objid node_objid));
	
	max_index = op_prg_list_size (lptr);
	
	for (i = 0; i < max_index; i++)
		{
		entry = (Objid*) op_prg_list_access (lptr, i);
		if (*entry == node_objid)
			FRET (OPC_TRUE);
		}
	
	FRET (OPC_FALSE);
	}

void
fc_supp_add_entry_to_list (List* lptr, Objid node_objid)
	{
	Objid* entry_ptr;

	/** This function adds the given objid into the given list **/
	FIN (fc_supp_add_entry_to_list (List* lptr, Objid node_objid));
	
	entry_ptr = (Objid*) op_prg_mem_alloc (sizeof (Objid));
	*entry_ptr = node_objid;
	op_prg_list_insert (lptr, entry_ptr, OPC_LISTPOS_TAIL);
	
	FOUT;
	}

Boolean
fc_supp_is_rte_dev_init_done (Objid node_objid)
	{
	FIN (fc_supp_is_rte_dev_init_done (Objid node_objid));
	
	FRET (fc_supp_is_entry_present_in_list (fc_global_rte_dev_init_cache, node_objid));
	}

void
fc_supp_rte_dev_init_done (Objid node_objid)
	{
	FIN (fc_supp_rte_dev_init_done (Objid node_objid));

	fc_supp_add_entry_to_list (fc_global_rte_dev_init_cache, node_objid);
	
	FOUT;
	}

int
fc_supp_link_iface_table_comp_proc (const void* a_ptr, const void* b_ptr)
	{
	int                       ret_value   =  0;
	FcT_Link_Iface_Entry*     entry_a     = OPC_NIL;
	FcT_Link_Iface_Entry*     entry_b     = OPC_NIL;
	int                       zone_a      =  0;
	int                       zone_b      =  0;

	/** This function compares the two entries of the **/
	/** link_iface table based upon the the zone and  **/
	/** index value and thus the table gets sorted on **/
	/** the zone and interface index value in that    **/
	/** order                                         **/
	FIN (fc_supp_link_iface_table_comp_proc (void* a_ptr, void* b_ptr));

	entry_a = (FcT_Link_Iface_Entry*) a_ptr;
	entry_b = (FcT_Link_Iface_Entry*) b_ptr;

	zone_a  = entry_a->zones_arr [0];
	zone_b  = entry_b->zones_arr [0];

	if (zone_a < zone_b)
		ret_value = 1;
	else if (zone_a > zone_b)
		ret_value = -1;
	else
		{
		/* Both the interfaces belong to the same zone */
		/* Compare the interface indices in this case  */
		if (entry_a->interface_index < entry_b->interface_index)
			ret_value = 1;
		else if (entry_a->interface_index > entry_b->interface_index)
			ret_value = -1;
		else
			ret_value = 0;
		}
	
	FRET (ret_value);
	}

int
fc_supp_intf_collection_comp_proc (const void* a_ptr, const void* b_ptr)
	{
	int                           ret_value   = 0;
	FcT_Net_Traversal_Object*     entry_a     = OPC_NIL;
	FcT_Net_Traversal_Object*     entry_b     = OPC_NIL;
	int                           a_priority  = 0;
	int                           b_priority  = 0;

	/** This function compares the two entries of the **/
	/** interface collection based upon the priority  **/
	/** value and thus the collection gets sorted on  **/
	/** the priority value                            **/ 
	FIN (fc_supp_intf_collection_comp_proc (const void* a_ptr, const void* b_ptr));

	entry_a = (FcT_Net_Traversal_Object*) a_ptr;
	entry_b = (FcT_Net_Traversal_Object*) b_ptr;

	op_ima_obj_attr_get (entry_a->intf_objid, "AL Priority", &a_priority);
	op_ima_obj_attr_get (entry_b->intf_objid, "AL Priority", &b_priority);

	if (a_priority < b_priority)
		ret_value = 1;
	else if (a_priority > b_priority)
		ret_value = -1;
	else
		ret_value = 0;

	FRET (ret_value);
	}

FcT_Hub_Map_Table_Entry*
fc_supp_hub_map_table_entry_create (void)
	{
	FcT_Hub_Map_Table_Entry* entry_ptr = OPC_NIL;
	
	/** This function create a new entry for the hub's **/
	/** mapping table and init it.                     **/
	FIN (fc_supp_hub_map_table_entry_create (void));

	entry_ptr = (FcT_Hub_Map_Table_Entry*) op_prg_mem_alloc (sizeof (FcT_Hub_Map_Table_Entry));

	/* Init the values */
	entry_ptr->incom_intf_index = 0;
	entry_ptr->outgo_intf_index = 0;

	FRET (entry_ptr);
	}

int
fc_supp_hub_get_outgo_intf_index (List* map_table_ptr, int incom_intf_index)
	{
	int                      index = 0;
	int                      ret_value = -1;
	FcT_Hub_Map_Table_Entry* entry_ptr = OPC_NIL;
	int                      max_index = 0;

	/** This function return the outgo_intf_index for the **/
	/** given incom_intf_index                            **/
	FIN (fc_supp_hub_get_outgo_intf_index (List* map_table_ptr, int incom_intf_index));

	max_index = op_prg_list_size (map_table_ptr);

	for (index = 0; index < max_index; index++)
		{
		entry_ptr = (FcT_Hub_Map_Table_Entry*) op_prg_list_access (map_table_ptr, index);
		
		if (incom_intf_index == entry_ptr->incom_intf_index)
			{
			ret_value = entry_ptr->outgo_intf_index;
			break;
			}
		}

	FRET (ret_value);
	}

Boolean
fc_supp_port_addresses_match (FcT_Port_Address add_a, FcT_Port_Address add_b)
	{
	Boolean ret_value = OPC_FALSE;
	
	/** This function checks for the domain, area and the port IDs for the **/
	/** given ports and see if they match or not.                          **/
	FIN (fc_supp_port_addresses_match (FcT_Port_Address add_a, FcT_Port_Address add_b));
	
	if ((add_a.domain_id == add_b.domain_id) &&
		(add_a.area_id   == add_b.area_id  ) &&
		(add_a.port_id   == add_b.port_id  ))
		ret_value = OPC_TRUE;
	else
		ret_value = OPC_FALSE;
	
	FRET (ret_value);
	}

Objid
fc_supp_get_object_id (Objid objid, int direc, int meta_type, int index)
	{
	Objid	ret_objid = OPC_OBJID_INVALID;
	int     num_objs  = 0;
		
	/** Get the associated object ID **/
	FIN (fc_supp_get_object_id (Objid objid, int direc, int meta_type, int index));
	
	if (objid != OPC_OBJID_INVALID)
		{
		/* Get the number of such objects */
		num_objs = op_topo_assoc_count (objid, direc, meta_type);
		if (num_objs > index)
			ret_objid = op_topo_assoc (objid, direc, meta_type, index);
		}
	else
		op_sim_end ("fc_supp.ex.c: Invalid Object ID provided", "", "", "");
	
	FRET (ret_objid);	
	}

List* 
fc_supp_link_iface_table_get (Objid node_objid)
	{
	/** Return the link interface table pointer of the given node.	**/
	/** Return OPC_NIL if not yet created. Initialize data struc	**/
	/** -tures, if first call.										**/		
	FcT_Link_Iface_Table_Info*		iface_table_info_ptr		= OPC_NIL;
	List*							iface_table_ptr				= OPC_NIL;	
	
	FIN (fc_supp_link_iface_table_get (node_objid));
	
	if (fc_iface_mapping_init_done == OPC_FALSE)
		{
		fc_link_iface_tbl_info_pmh = 
			op_prg_pmo_define ("FcT_Link_Iface_Table_Info", 16, sizeof (FcT_Link_Iface_Table_Info));
		
		fc_global_iface_table_mapping = prg_mapping_create (fc_supp_objid_from_iface_info,
			fc_supp_objid_lessthan, fc_supp_iface_info_destroy);
		
		fc_iface_mapping_init_done = OPC_TRUE;
		}
	
	iface_table_info_ptr = (FcT_Link_Iface_Table_Info *) prg_mapping_value_get (fc_global_iface_table_mapping, (void *) &node_objid);
	
	if (iface_table_info_ptr != PRGC_NIL)
		iface_table_ptr = (List *) iface_table_info_ptr->iface_table_ptr;

		
	FRET (iface_table_ptr);
	}


void* 
fc_supp_objid_from_iface_info (void* iface_info_void_ptr)
	{
	/** Retrieve the iface info object corresponding to the given node_objid.	**/
	
	FcT_Link_Iface_Table_Info* iface_tbl_info_ptr = OPC_NIL;
	
	FIN (fc_supp_objid_from_iface_info (iface_info_void_ptr));
	
	iface_tbl_info_ptr = (FcT_Link_Iface_Table_Info *) iface_info_void_ptr;
	
	FRET (&(iface_tbl_info_ptr->node_objid));
	}
		

int 
fc_supp_objid_lessthan (void* aptr, void* bptr)
	{
	/** Determine which Objid is less (callback of Prg package)	**/
	
	Objid	a_objid		= OPC_OBJID_INVALID;
	Objid	b_objid		= OPC_OBJID_INVALID;
	int		lessthan	= 0;		
	
	FIN (fc_supp_objid_lessthan (aptr, bptr));
	
	a_objid = *((Objid *) aptr);
	b_objid = *((Objid *) bptr);
	
	if (a_objid < b_objid)
		lessthan = 1;
	else
		lessthan = 0;
	
	FRET (lessthan);
	}
	
void 
fc_supp_iface_info_destroy (void* iface_info_void_ptr)
	{
	/** Free memory associated with interface information object.	**/
	/** Since the link iface table pointer is used by the processes	**/
	/** throughout the simulation, that element is not freed. Only 	**/
	/** the object maintained in the mapping is freed.				**/
	
	FcT_Link_Iface_Table_Info*	iface_tbl_info_ptr	= OPC_NIL;
	
	FIN (fc_supp_iface_info_destroy (iface_info_void_ptr));
	
	iface_tbl_info_ptr = (FcT_Link_Iface_Table_Info *) iface_info_void_ptr;
	
	op_prg_mem_free (iface_tbl_info_ptr);
	
	FOUT;
	}
	
void 
fc_supp_link_iface_table_add (Objid node_objid, List* iface_table_ptr)
	{
	/** Add the newly built interface table information to the 	**/
	/** global iface table mapping.								**/																  
	FcT_Link_Iface_Table_Info* 	iface_tbl_info_ptr = OPC_NIL;
	
	FIN (fc_supp_link_iface_table_add (node_objid, iface_table_ptr));
	
	iface_tbl_info_ptr = (FcT_Link_Iface_Table_Info *) op_prg_pmo_alloc (fc_link_iface_tbl_info_pmh);
	
	iface_tbl_info_ptr->node_objid = node_objid;
	iface_tbl_info_ptr->iface_table_ptr = (void *) iface_table_ptr;
	
	prg_mapping_value_add (fc_global_iface_table_mapping, (void *) iface_tbl_info_ptr);
	
	FOUT;
	}

FcT_Port_Address*    
fc_supp_port_addr_create (void)
	{
	static int			poolmem_defined = OPC_FALSE;
	static Pmohandle	fc_addr_pmh;
	FcT_Port_Address*	fc_addr_ptr		= OPC_NIL;
	
	FIN (fc_supp_port_addr_create ());

	if (!poolmem_defined)
		{
		fc_addr_pmh = op_prg_pmo_define ("FcT_Port_Address", sizeof (FcT_Port_Address), 16);
		poolmem_defined = OPC_TRUE;
		}
	
	fc_addr_ptr = (FcT_Port_Address *) op_prg_pmo_alloc (fc_addr_pmh);
	
	FRET (fc_addr_ptr);
	}
	
void  
fc_supp_port_addr_print (char* msg_str, FcT_Port_Address* fc_addr_ptr)
	{	
	FIN (fc_supp_port_addr_print (msg_str, fc_addr_ptr));
	
	sprintf (msg_str, "%d.%d.%d",
		fc_addr_ptr->domain_id, fc_addr_ptr->area_id, fc_addr_ptr->port_id);	
	
	FOUT;
	}
	
char* 
fc_supp_str_copy (char* orig_str, int size)
	{	
	char* copy_str = OPC_NIL;
	
	FIN (fc_supp_str_copy (orig_str, size));
	
	copy_str = (char *) op_prg_mem_alloc (size * sizeof (char));
	
	strcpy (copy_str, orig_str);
	
	FRET (copy_str);
	}
		
	
FcT_Port_Address* 
fc_supp_port_addr_copy (FcT_Port_Address* orig_addr_ptr, int size)
	{
	
	FcT_Port_Address* copy_addr_ptr = OPC_NIL;
	
	FIN (fc_supp_port_addr_copy (orig_addr_ptr, size));
	
	copy_addr_ptr = fc_supp_port_addr_create ();
	
	*copy_addr_ptr = *orig_addr_ptr;
	
	FRET (copy_addr_ptr);	
	}

Boolean					  
fc_supp_is_conn_intf_fc_enable (Objid my_mac_objid, Objid* nbr_objid)
	{
	Boolean ret_value	=	OPC_FALSE;
	Objid	my_tx_objid	=	OPC_OBJID_INVALID;
	Objid	nbr_rx_objid =	OPC_OBJID_INVALID;
	Objid   nbr_mac_objid =	OPC_OBJID_INVALID;
	char 	pr_model [1024];
	
	/** This function determines my_tx_objid and then determines	**/
	/** the corresponding node's rx_objid. From that, it gets the 	**/
	/** connected MAC objid. If this mac is of type FC, then TRUE	**/
	/** else FALSE													**/
	FIN (fc_supp_is_conn_intf_fc_enable (Objid my_mac_objid, ...));
	
	/* From the MAC objid, we need to find the objid of the transmitter it is connected to.	*/
	my_tx_objid = op_topo_assoc (my_mac_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTTX, 0);
	
	/* If the transmitter is not connected to any node, then we return right away.	*/
	if (op_topo_assoc_count (my_tx_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTRX) == 0)
		ret_value = OPC_FALSE;
	else
		{
		/* This portion of code is executed only if there is a connected neighbor.	*/
		nbr_rx_objid = op_topo_assoc (my_tx_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTRX, 0);
		
		nbr_mac_objid = op_topo_assoc (nbr_rx_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_QPS, 0);
		
		/* Determine the process model for this mac module			*/
		op_ima_obj_attr_get (nbr_mac_objid, "process model", pr_model);
		
		if (strcmp (pr_model, "fc_mac") == 0)
			{
			*nbr_objid = op_topo_parent (nbr_mac_objid);
			ret_value = OPC_TRUE;
			}
		else
			{
			*nbr_objid = OPC_INT_INVALID;
			ret_value = OPC_FALSE;
			}
		}
	
	FRET (ret_value);
	}


FcT_Link_Iface_Entry*
fc_supp_link_iface_entry_get (List* table_ptr, Objid mac_objid)
	{
	
	int							j				= 0;
	FcT_Link_Iface_Entry*		entry_ptr		= OPC_NIL;
	int                         max_index		= 0;

	/** This function returns the link interface entry, given a table and the MAC objid.	**/
	FIN (fc_supp_link_iface_entry_get (List* table_ptr, Objid mac_objid));

	max_index = op_prg_list_size (table_ptr);

	for (j = 0; j < max_index; j++)
		{
		entry_ptr = (FcT_Link_Iface_Entry*) op_prg_list_access (table_ptr, j);
		
		if (entry_ptr->interface_objid == mac_objid)
			break;
		}
	
	FRET (entry_ptr);
	}


int*
fc_supp_int_create (void)
	{
	
	static 	Boolean			handle_created = OPC_FALSE;
	static	Pmohandle		int_pmh;
	int*					int_ptr			= OPC_NIL;
	
	/** Function to allocate memory for an integer.	**/
	FIN (fc_supp_int_create ());
	
	if (!handle_created)
		{
		int_pmh = op_prg_pmo_define ("fc_supp: int", sizeof (int), 8);
		handle_created = OPC_TRUE;
		}
	
	int_ptr = (int *) op_prg_pmo_alloc (int_pmh);
	
	FRET (int_ptr);
	}


int
fc_supp_get_gateway_mode (void)
	{
	int       ret_value;

	/** This function reads the sim attribute and determine the **/
	/** gateway operation mode if exists                        **/
	FIN (fc_supp_get_gateway_mode (void));
	
	if (op_ima_sim_attr_exists ("FC IP Gateway Mode"))
		{
		op_ima_sim_attr_get (OPC_IMA_INTEGER, "FC IP Gateway Mode", &ret_value);
		}
	else
		ret_value = FCC_FC_IP_MODE_NONE;
	
	FRET (ret_value);
	}

/* Functions for writing the FC port addresses to a sim log message */

/* message buffer shared by the following two functions	*/
static char*		log_message_buf = OPC_NIL;

void                      
fc_supp_add_fc_port_addr_to_log (const char* addr_str)
	{
	static int			current_msg_buf_lgt = 1; /* start with 1 to account for \0	*/
	char*				tmp_buf;

	FIN (fc_supp_add_fc_port_addr_to_log (addr_str));

	current_msg_buf_lgt += strlen (addr_str);

	tmp_buf = (char *) op_prg_mem_alloc (sizeof (char) * current_msg_buf_lgt); 

	strcpy (tmp_buf, (log_message_buf == OPC_NIL ? "" : log_message_buf));
	strcat (tmp_buf, addr_str);

	/* Free the previously allocated memory	*/
	if (log_message_buf != OPC_NIL)
		{
		op_prg_mem_free (log_message_buf);
		}

	log_message_buf = tmp_buf;

	FOUT;
	}

void                      
fc_supp_write_fc_addrs_to_log ()
	{
	Log_Handle			fc_addr_log_hndl;
	static	Boolean 	log_written = OPC_FALSE;
	char				header_line1 [1024];
	char				header_line2 [1024];


	/** Write the log message containing the FC addresses, if not 	**/
	/** already written.											**/
	FIN (fc_supp_write_fc_addrs_to_log ());

	if (log_written == OPC_FALSE)
		{
		log_written = OPC_TRUE;
		
		fc_addr_log_hndl = op_prg_log_handle_create (OpC_Log_Category_Results, 
														"FC", "Port Addresses", 1);
		sprintf (header_line1, "%-32s\t%9s\t%-10s\t%s\n", "Node Name", "Node Type", "Port Type",
												"FC Port Address");

		sprintf (header_line2, "%-32s\t%9s\t%-10s\t%s\n", "---------", "---------", "---------",
												"---------------");

		op_prg_log_entry_write (fc_addr_log_hndl,
			"The following is the list of Fibre Channel port addresses\n"
			"assigned by fc_arm process model. Addresses once assigned\n"
			"will not change for the duration of the simulation\n\n"
			"%s"
			"%s\n"
			"%s",
			header_line1, header_line2, log_message_buf);

		/* free the log message buffer	*/
		op_prg_mem_free (log_message_buf);
		}

	FOUT;
	}

