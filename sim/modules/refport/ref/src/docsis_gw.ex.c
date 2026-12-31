/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/docsis/docsis_gw.ex.c (22541 bytes, 610 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 * Taken in by the bulk import (sim/tools/opnet/bulk_import.py) for docsis_cmts.
 */
/* docsis_gw.ex.c: external support file for DOCSIS to	*/
/* ethernet address mapping.							*/

/****************************************/
/*     Copyright (c) 1987-2008        */
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/* DOCSIS_GW: External pkg for docsis - */
/* ethernet address mapping				*/

/*      ---- (SECTION_INC) Include Directives ---- 			*/
#include	<opnet.h>
#include	<oms_gw.h>
#include	<oms_pr.h>
#include	<docsis_gw.h>
#include 	<string.h>

/*      ---- (SECTION_FSV) File Static Variables ----		*/
static PrgT_String_Hash_Table* DocsisI_Addr_Map_Table = PRGC_NIL;

/*      ---- (SECTION_LP) Local Prototypes ---- 			*/
EXTERN_C_BEGIN

void 					docsis_ethernet_addr_map_initialize (void);
void 					docsis_net_trav_neighbor_query (void* node_collection_ptr, void* node_obj_ptr, List* neighbor_list_ptr);
Boolean					docsis_net_trav_node_is_visited (DocsisT_Node_Collection* collection_ptr, Objid node_objid);
void					docsis_net_trav_node_visited_list_add (DocsisT_Node_Collection* collection_ptr, Objid node_objid);
void 					docsis_net_trav_object_useful_query (void* node_collection_ptr, 
							void* node_obj_ptr, Boolean* useful_status_ptr);
void 					docsis_net_trav_through_neighbor_query (void* node_collection_ptr, 
							void* node_obj_ptr, Boolean* through_status_ptr);
void 					docsis_net_trav_collection_handler (void* node_collection_ptr, void* node_objid_ptr);
void 					docsis_node_dealloc (void* node_object_ptr);
DocsisT_Node_Object* 	docsis_node_object_copy_create (DocsisT_Node_Object* docsis_node_object_ptr);

EXTERN_C_END

/* ---- (SECTION_ECP) Externally Callable Procedures ---- 	*/
void
docsis_ethernet_mac_addr_map_build (int root_node_address)
	{
	Objid						root_node_objid;
	int							num_collected_nodes;
	int							i_th_index;
	DocsisT_Node_Object* 		root_docsis_node_ptr = OPC_NIL;
	DocsisT_Node_Object*		ith_collected_node_ptr;
	char 						addr_str [8];
	int*						docsis_addr_ptr = OPC_NIL;
	void*						temp_ptr;
	DocsisT_Node_Collection		node_collection;
	
	/** Creates and populates the table of ethernet address	**/
	/** to CMTS addresses. Each cable modem can be connected**/
	/** to multiple ethernet addresses. The table needs to  **/
	/** be indexed on the ethernet addresses for a faster 	**/
	/** lookup when ARPing									**/ 
	FIN (docsis_ethernet_mac_addr_map_build (root_node_address))

	/* Initialize the DOCSIS - ETHERNET address map if not	*/
	/* already done											*/
	docsis_ethernet_addr_map_initialize ();
	
	/* Initialize the collection list						*/
	node_collection.useful_node_collection_lptr	= op_prg_list_create ();
	node_collection.visited_node_lptr			= op_prg_list_create ();

	/* Get the root node ID. - The parent of the module 	*/
	/* calling this function								*/
	root_node_objid = op_topo_parent (op_id_self ());
	
	/* Create a DOCSIS specific node out of the neighbor */
    root_docsis_node_ptr = (DocsisT_Node_Object *) op_prg_mem_alloc (sizeof (DocsisT_Node_Object));
    root_docsis_node_ptr->objid = root_node_objid;

	/* Perform raph walking to gather address mapping information.	*/
	oms_gw ((void*) root_docsis_node_ptr,
            (OmsT_Gw_Neighbor_Query)docsis_net_trav_neighbor_query,
            (OmsT_Gw_Object_Useful_Query)docsis_net_trav_object_useful_query,
            (OmsT_Gw_Collection_Handler)docsis_net_trav_collection_handler,
            (void*) &node_collection,
            (OmsT_Gw_Through_Neighbor_Query)docsis_net_trav_through_neighbor_query,
            (OmsT_Gw_Dealloc_Handler)docsis_node_dealloc);

	/* Now the collection should have a list of the ethernet*/
	/* connected to the root node. Create a table entry for */
	/* ethernet MAC address and corresponding DOCSIS address*/
	num_collected_nodes = op_prg_list_size (node_collection.useful_node_collection_lptr);
	for (i_th_index = 0; i_th_index < num_collected_nodes; i_th_index++)
		{
		ith_collected_node_ptr = (DocsisT_Node_Object *) 
			op_prg_list_remove (node_collection.useful_node_collection_lptr, OPC_LISTPOS_HEAD);

		/* Convert the ethernet address to a string			*/
		sprintf (addr_str, "%d", ith_collected_node_ptr->eth_address);
				
		/* Copy the corresponding DOCSIS address to an 		*/
		/* allocated memory space							*/
		docsis_addr_ptr = (int*) op_prg_mem_alloc (sizeof (int));
		*docsis_addr_ptr = root_node_address;		
	
		/* Insert the entry into an hash table with the 	*/
		/* ethernet address as the key						*/
		prg_string_hash_table_item_insert (DocsisI_Addr_Map_Table, addr_str, 
										docsis_addr_ptr, &temp_ptr);
		
		/* Deallocate the memory for the collected node		*/
		docsis_node_dealloc (ith_collected_node_ptr);
		}
		
	FOUT;
	}

int
docsis_ethernet_to_docsis_address_convert (int ethernet_address)
	{
	char		addr_str [8];
	int*		docsis_addr_ptr = OPC_NIL;
	
	/** Look up the hash table for the DOCSIS address		**/
	/** corresponding to the ethernet address and return it	**/
   	FIN (docsis_ethernet_to_docsis_address_convert (int ethernet_addr));
	
	/* Convert the ethernet address to a string			*/
	sprintf (addr_str, "%d", ethernet_address);

	/* Search for this ethernet address in the DOCSIS-ETHERNET	*/
	/* address mapping table.									*/

	/* Check if the hash table has been initialized yet or not.	*/
	docsis_ethernet_addr_map_initialize ();

	docsis_addr_ptr = (int *) prg_string_hash_table_item_get (DocsisI_Addr_Map_Table, addr_str);
	if (docsis_addr_ptr == PRGC_NIL)
		{
		/* This indicates that there is no mapping.	*/
		FRET (DOCSIS_ETH_MAP_ADDR_NULL);
		}
	else
		{
		/* Return the DOCSIS (i.e., cable modem MAC's address)	*/
		/* that should be used to get to the destination.		*/
		FRET (*docsis_addr_ptr);
		}
	}
	
void
docsis_ethernet_to_docsis_addr_map_print ()
	{
	List*		key_lptr		= OPC_NIL;
	char*		ith_key	 		= OPC_NIL;
	int*		docsis_addr_ptr = OPC_NIL;
	int		   	num_mappings;
	int			index_i;
	
	/** Print out the Address map of Ethernet to Docsis 	**/
	FIN (docsis_ethernet_to_docsis_addr_map_print ());

	/* Check if the hash table has been initialized yet or not.	*/
	docsis_ethernet_addr_map_initialize ();
	
	key_lptr = prg_string_hash_table_keys_get (DocsisI_Addr_Map_Table);
	num_mappings = op_prg_list_size (key_lptr);
	
	/* Print the heading 									*/
	printf ("Ethernet - DOCSIS\n");						
	printf ("-----------------\n");
	
	/* Go through each of these entries and print out the 	*/
	/* mapping information									*/
	for (index_i = 0; index_i <  num_mappings; index_i++)
		{
		ith_key  		= (char *) op_prg_list_remove (key_lptr, OPC_LISTPOS_HEAD);
		docsis_addr_ptr = (int *)  prg_string_hash_table_item_get (DocsisI_Addr_Map_Table, ith_key); 
		printf ("%4s %3s | %4d\n", ith_key, "", *docsis_addr_ptr);
		}
		 
	/* Free up the list memory	*/
	op_prg_mem_free (key_lptr);
	
	FOUT;
	}
		  
/* ---- (SECTION_ICP) Internally Callable Procedures ---- 	*/

void
docsis_ethernet_addr_map_initialize (void)
	{
	static 	Boolean			docsis_ethernet_addr_map_inited = OPC_FALSE;
	
	/** Initialize the hash table to store ethernet to DOCSIS address mapping. **/
	FIN (docsis_ethernet_addr_map_initialize ());
	
	if (!docsis_ethernet_addr_map_inited)
		{
		docsis_ethernet_addr_map_inited = OPC_TRUE;
		DocsisI_Addr_Map_Table = prg_string_hash_table_create (512, 8);
		}
	
	FOUT;
	}

void
docsis_net_trav_neighbor_query (void* node_collection_ptr, void* node_obj_ptr, 
							  	List* neighbor_list_ptr)
	{
	DocsisT_Node_Object*		docsis_node_object_ptr 	= OPC_NIL;
	int							num_neighbor_nodes;
	int							index_i;
	DocsisT_Node_Object*		ith_docsis_node_ptr;
	Objid						ith_neighbor_objid;
	DocsisT_Node_Collection*	collection_ptr = OPC_NIL;
	
	/** Find the next node in the network through a call to **/
	/** op topo_assoc ().									**/
	FIN (docsis_net_trav_neighbor_query (node_collection_ptr, node_obj_ptr, neighbor_list_ptr))

	/* Cast the generic node object ptr to DOCSIS type node */
	docsis_node_object_ptr = (DocsisT_Node_Object *) node_obj_ptr;
	collection_ptr         = (DocsisT_Node_Collection *) node_collection_ptr;
	
	/* If the node has already been visited (a condition which is entered when it	*/
	/* is subjected to the 'through_query'), then we do not want to provide its	*/
	/* neighbrors again (preventing unwanted loops). 								*/
	if (docsis_net_trav_node_is_visited (collection_ptr, docsis_node_object_ptr->objid) == OPC_TRUE)
		{
		/* Return an empty list of neighboring interfaces. */
		op_prg_list_init (neighbor_list_ptr);
		FOUT;
		}
	else
		{
		/* Add it to the list of visited nodes to avoid retraversing it. */
		docsis_net_trav_node_visited_list_add (collection_ptr, docsis_node_object_ptr->objid);
		}

	/* Get the number of neigboring nodes					*/
	num_neighbor_nodes = op_topo_assoc_count (docsis_node_object_ptr->objid, OPC_TOPO_ASSOC_OUT, 
											  OPC_OBJMTYPE_NODE);

	/* Go through each of them and add them to the neighbor */
	/* list													*/
	for (index_i = 0; index_i < num_neighbor_nodes; index_i++)
		{
		ith_neighbor_objid = op_topo_assoc (docsis_node_object_ptr->objid, 
								OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_NODE, index_i);

		/* Create a DOCSIS specific node out of the neighbor */
	 	ith_docsis_node_ptr = (DocsisT_Node_Object *) op_prg_mem_alloc (sizeof (DocsisT_Node_Object));
		ith_docsis_node_ptr->objid = ith_neighbor_objid;
		
		/* Store object ID of the previously visited node.	*/
		ith_docsis_node_ptr->prev_nd_objid = docsis_node_object_ptr->objid;
		
		/* Insert it into the neighbor list. and continue on */
		op_prg_list_insert (neighbor_list_ptr, ith_docsis_node_ptr, OPC_LISTPOS_TAIL);
		}
	
	FOUT;
	}

Boolean
docsis_net_trav_node_is_visited (DocsisT_Node_Collection* collection_ptr, Objid node_objid)
	{
	DocsisT_Node_Object*	object_ptr;
	int						i;

	/** Determines if a particular node has already been reached during	**/
	/** the construction of a particular collection. 					**/
	FIN (docsis_net_trav_node_is_visited (collection_ptr, node_objid));

	for (i = 0; i < op_prg_list_size (collection_ptr->visited_node_lptr); i++)
		{
		/* Access the i_th visited interface. */
		object_ptr = (DocsisT_Node_Object *) op_prg_list_access (collection_ptr->visited_node_lptr, i);

		if (object_ptr->objid == node_objid)
			{
			FRET (OPC_TRUE)
			}
		}

	FRET (OPC_FALSE);
	}

void
docsis_net_trav_node_visited_list_add (DocsisT_Node_Collection* collection_ptr, Objid node_objid)
	{
	DocsisT_Node_Object*		object_ptr;

	/** Adds a record to an interface collection to indicate that a given 	**/
	/** node has already been reached by a graph walk exploration. 			**/
	FIN (docsis_net_trav_node_visited_list_add (collection_ptr, node_objid));
	
	/* Create a DOCSIS specific node out of the neighbor */
	object_ptr = (DocsisT_Node_Object *) op_prg_mem_alloc (sizeof (DocsisT_Node_Object));
	object_ptr->objid = node_objid;

	op_prg_list_insert (collection_ptr->visited_node_lptr, (void*) object_ptr, OPC_LISTPOS_TAIL);

	FOUT;
	}

		
void
docsis_net_trav_object_useful_query (void* node_collection_ptr, void* node_obj_ptr,
									 Boolean* useful_status_ptr)
	{
	DocsisT_Node_Collection*	collection_ptr				= OPC_NIL;
	DocsisT_Node_Object*		docsis_node_obj_ptr			= OPC_NIL;
	List*						proc_record_handle_lptr		= OPC_NIL;
	List*						proc_record_handle_lptr2	= OPC_NIL;
	OmsT_Pr_Handle				ith_proc_handle, process_handle;
	double						eth_address;
	char						node_type [16], mac_type [16];

	/** Check if this node has an ethernet MAC and it is not **/
	/** an ethernet switch. We expect only an ethernet end   **/
	/** to have an ethernet mac and not be a switch			 **/
	FIN (docsis_net_trav_object_useful_query (node_collection_ptr, node_obj_ptr, useful_status_ptr))

	/* Initialize the object useful status to OPC_FALSE		 */
	*useful_status_ptr = OPC_FALSE;

	/* Cast the generic node object ptr to DOCSIS type node  */
	collection_ptr      = (DocsisT_Node_Collection *) node_collection_ptr;
    docsis_node_obj_ptr	= (DocsisT_Node_Object *) node_obj_ptr;

	/* Create the process record list						*/
	proc_record_handle_lptr  = op_prg_list_create ();
	
	/* Do an oms_process registry lookup to see if this node */
	/* contains an ethernet MAC								 */	
	if (oms_pr_process_discover (OPC_OBJID_INVALID, proc_record_handle_lptr,
		"node objid", OMSC_PR_OBJID,  docsis_node_obj_ptr->objid,
		"protocol",   OMSC_PR_STRING, "mac",
		OPC_NIL) == OPC_COMPCODE_SUCCESS)
		{
		/* Get process handle. */
		process_handle = (OmsT_Pr_Handle) op_prg_list_access (proc_record_handle_lptr, OPC_LISTPOS_HEAD);

		if ((oms_pr_attr_get (process_handle, "mac_type", OMSC_PR_STRING, &mac_type) == OPC_COMPCODE_SUCCESS) &&
			(strcmp (mac_type, "eth_hub") == 0))
			{
	        /* Create the process record list						*/
			proc_record_handle_lptr2 = op_prg_list_create ();

			/* ASSUMPTION: The attaches nodes will have only one */
			/* ethernet stack. Need to handle multiple ethernet  */
			/* stacks with module level graph walk - VJ			 */ 
			/* This is an useful object only if not an Eth switch*/
			if (oms_pr_process_discover (OPC_OBJID_INVALID, proc_record_handle_lptr2,
				"node objid", OMSC_PR_OBJID,  docsis_node_obj_ptr->objid,
				"protocol",   OMSC_PR_STRING, "bridge",
				OPC_NIL) == OPC_COMPCODE_SUCCESS)
				{
				/* This is a switch and, therefore, is not useful	*/
				*useful_status_ptr = OPC_FALSE;
				}	
			else if (oms_pr_process_discover (OPC_OBJID_INVALID, proc_record_handle_lptr2,
        		 "node objid", OMSC_PR_OBJID,  docsis_node_obj_ptr->objid,
				 "protocol",   OMSC_PR_STRING, "docsis_if",
				  OPC_NIL) == OPC_COMPCODE_SUCCESS)
				{
				/* This is a cable modem and, therefore, is not useful			*/
				*useful_status_ptr = OPC_FALSE;
				}	
			else	
				{
				/* This is an ethernet end station or a router.	*/
				*useful_status_ptr = OPC_TRUE;
				
				/* Find whether this is a router or an end station.	*/
				if (oms_pr_process_discover (OPC_OBJID_INVALID, proc_record_handle_lptr2,
					"node objid", OMSC_PR_OBJID,  docsis_node_obj_ptr->objid,
					"protocol",   OMSC_PR_STRING, "ip",
					"gateway node",	OMSC_PR_STRING,	"gateway",
					OPC_NIL) == OPC_COMPCODE_SUCCESS)
					{
					/* This is a router.															*/
					/* Routers can have several MAC modules, and each of them will have its own mac	*/
					/* address. MAC address can be obtained from the attribute, where it was set by	*/
					/* the auto-addressing package.													*/	
					/* In the following, find object ID of the MAC module connected to this node.	*/
					
					/* We need to find the MAC module connected to the node.	*/
					Objid		conn_link_objid;
										
					/* Get object ID of the connected link.	*/
					conn_link_objid = op_topo_connect (docsis_node_obj_ptr->prev_nd_objid, docsis_node_obj_ptr->objid, OPC_OBJTYPE_LKDUP, 0);
										
					if (conn_link_objid != OPC_OBJID_INVALID)
						{
						/* The nodes are connected. Now find the MAC.	*/
						
						Objid		rx_objid;
						Objid		mac_objid;
						Objid		mac_params_objid, mac_attr_objid;
						int			address;
						
						/* Get receiver object ID.	*/
						rx_objid = op_topo_assoc (conn_link_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTRX, 0);
						
						/* There are 2 RX connected to the link. make sure that we take the one	*/
						/* inside the current node model.										*/
						if (op_topo_parent (rx_objid) != docsis_node_obj_ptr->objid)
							{
							rx_objid = op_topo_assoc (conn_link_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTRX, 1);
							}
												
						/* Get object ID of the connected MAC.		*/
						mac_objid = op_topo_assoc (rx_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_QUEUE, 0);
						
						/* Get a handle to the MAC Parameters attribute. Address is a part of this attribute.	*/
						op_ima_obj_attr_get (mac_objid, "MAC Parameters", &mac_params_objid);
						
						mac_attr_objid = op_topo_child (mac_params_objid, OPC_OBJTYPE_GENERIC, 0);
							
						/* Get and cast the address.	*/
						op_ima_obj_attr_get (mac_attr_objid, "Address", &address); 	
						
						eth_address = (int) address;
						}
					}
				else
					{								
					OpT_Int64		sixty_four_bit_addr;
					/* While we have the process handle for the 	*/
					/* ethernet MAC process get the address			*/
					ith_proc_handle = (OmsT_Pr_Handle) op_prg_list_access (proc_record_handle_lptr, OPC_LISTPOS_HEAD);
				
					oms_pr_attr_get (ith_proc_handle, 
						"address", OMSC_PR_INT64, &sixty_four_bit_addr,
						OPC_NIL);
					eth_address = (int) sixty_four_bit_addr;
					}
										
				/* Convert the ethernet address to an integer.	*/
				docsis_node_obj_ptr->eth_address = (int) eth_address;
				}

			/* Clean up the process record handle list	 			*/
			while (op_prg_list_size (proc_record_handle_lptr2))
				op_prg_list_remove (proc_record_handle_lptr2, OPC_LISTPOS_HEAD);

			/* Free up the list descriptor 						*/
			op_prg_mem_free (proc_record_handle_lptr2);
			}
		else if ((oms_pr_attr_get (process_handle, "node_type", OMSC_PR_STRING, &node_type) == OPC_COMPCODE_SUCCESS) &&
			(strcmp (node_type, "lan_mac") == 0))
			{
			OpT_Int64		sixty_four_bit_addr;
			/* This is an ethernet LAN node.	*/
			*useful_status_ptr = OPC_TRUE;
		
			ith_proc_handle = (OmsT_Pr_Handle) op_prg_list_access (proc_record_handle_lptr, OPC_LISTPOS_HEAD);

			oms_pr_attr_get (ith_proc_handle, 
				"address", OMSC_PR_INT64, &sixty_four_bit_addr,
				OPC_NIL);
			eth_address = (int) sixty_four_bit_addr;
		
			/* Convert the ethernet address to an integer.	*/
			docsis_node_obj_ptr->eth_address = (int) eth_address;
			}
		}


	/* Clean up the process record handle list	 			*/
	while (op_prg_list_size (proc_record_handle_lptr))
		op_prg_list_remove (proc_record_handle_lptr, OPC_LISTPOS_HEAD);


	/* Free up the list descriptor 						*/
	op_prg_mem_free (proc_record_handle_lptr);

	
	FOUT;
	}

void
docsis_net_trav_through_neighbor_query (void* node_collection_ptr, void* node_obj_ptr,
                                     Boolean* through_status_ptr)		
	{
	DocsisT_Node_Collection*	collection_ptr				= OPC_NIL;
	List*						proc_record_handle_lptr		= OPC_NIL;
	List*						proc_record_handle_lptr2	= OPC_NIL;
	DocsisT_Node_Object*		docsis_node_obj_ptr			= OPC_NIL;

	/** Queries the neighbor to find out if it is useful to **/
	/** traverse through this node to find the next node	**/
	/** An object is not useful it is a Cable Modem or if   **/
	/** it is a node with an ethernet mac					**/
	FIN (docsis_net_trav_through_neighbor_query (node_collection_ptr, node_obj_ptr, useful_status_ptr))

	/* Initialize the object through status to OPC_FALSE     */
    *through_status_ptr = OPC_FALSE;

    /* Cast the generic node object ptr to DOCSIS type node  */
	collection_ptr      = (DocsisT_Node_Collection *) node_collection_ptr;
    docsis_node_obj_ptr	= (DocsisT_Node_Object *) node_obj_ptr;

    /* Create the process record list                        */
    proc_record_handle_lptr  = op_prg_list_create ();
    proc_record_handle_lptr2 = op_prg_list_create ();

	/* If this is a node with ethernet MAC do not go through */
	if (oms_pr_process_discover (OPC_OBJID_INVALID, proc_record_handle_lptr,
       	"node objid", OMSC_PR_OBJID,  docsis_node_obj_ptr->objid,
       	"protocol",   OMSC_PR_STRING, "mac",
       	"mac_type",   OMSC_PR_STRING, "eth_hub",
    	OPC_NIL) == OPC_COMPCODE_SUCCESS)
		{
		/* We should go through a switch/bridge node.	*/
		if (oms_pr_process_discover (OPC_OBJID_INVALID, proc_record_handle_lptr2,
        	"node objid", OMSC_PR_OBJID,  docsis_node_obj_ptr->objid,
        	"protocol",   OMSC_PR_STRING, "bridge",
			OPC_NIL) == OPC_COMPCODE_SUCCESS)
			{
			/* This is a switch and, therefore, is not useful	*/
			*through_status_ptr = OPC_TRUE;
			}
		else
			{
			*through_status_ptr = OPC_FALSE;
			}
		}
	
	else if (oms_pr_process_discover (OPC_OBJID_INVALID, proc_record_handle_lptr,
            "node objid", OMSC_PR_OBJID,  docsis_node_obj_ptr->objid,
            "protocol",   OMSC_PR_STRING, "mac",
            "mac_type",   OMSC_PR_STRING, "docsis",
             OPC_NIL) == OPC_COMPCODE_SUCCESS)
		{
		*through_status_ptr = OPC_FALSE;
		}
	
	else
		{
		*through_status_ptr = OPC_TRUE;
		}
	
	/* Clean up the process record handle list.	*/
    while (op_prg_list_size (proc_record_handle_lptr))
        op_prg_list_remove (proc_record_handle_lptr, OPC_LISTPOS_HEAD);
    while (op_prg_list_size (proc_record_handle_lptr2))
        op_prg_list_remove (proc_record_handle_lptr2, OPC_LISTPOS_HEAD);

    /* Free up the list descriptors.	*/
    op_prg_mem_free (proc_record_handle_lptr);
    op_prg_mem_free (proc_record_handle_lptr2);

	FOUT;
	}	
				
void
docsis_net_trav_collection_handler (void* node_collection_ptr, void* node_objid_ptr)
	{
	DocsisT_Node_Collection*	collection_ptr			 = OPC_NIL;
	DocsisT_Node_Object*		docsis_node_obj_ptr		 = OPC_NIL;
	DocsisT_Node_Object* 		copy_docsis_node_obj_ptr = OPC_NIL;

	/** This is a useful object. Place it in the collection	**/
	FIN (docsis_net_trav_collection_handler (node_collection_ptr, node_objid_ptr))

	/* Cast the collection to a list */
	collection_ptr      = (DocsisT_Node_Collection *) node_collection_ptr;
    docsis_node_obj_ptr	= (DocsisT_Node_Object *) node_objid_ptr;

	/* Create a copy of the object */
	copy_docsis_node_obj_ptr = docsis_node_object_copy_create (docsis_node_obj_ptr);
	
	/* Insert the node Object into this list */
	op_prg_list_insert (collection_ptr->useful_node_collection_lptr, copy_docsis_node_obj_ptr, OPC_LISTPOS_HEAD);

	FOUT;
	}

void
docsis_node_dealloc (void* node_object_ptr)
	{
	/** Deallocates the node object if it is not useful anymore **/
	FIN (docsis_node_dealloc (node_object_ptr));
	
	/* Just free the memory that was allocated to the object 	*/
	op_prg_mem_free (node_object_ptr);

	FOUT;
	}

DocsisT_Node_Object*
docsis_node_object_copy_create (DocsisT_Node_Object* docsis_node_object_ptr)
	{
	DocsisT_Node_Object* 	copy_docsis_node_object_ptr = OPC_NIL;

	/** Creates a copy of the orginal node object				**/
	FIN (docsis_node_object_copy_create (DocsisT_Node_Object* docsis_node_object_ptr))

	/* A call to op_prg_copy_create is sufficient as all the	*/
	/* elements are just simple data types and no deep copy		*/
	/* is needed in this case									*/
	copy_docsis_node_object_ptr = (DocsisT_Node_Object*) op_prg_mem_copy_create 
									(docsis_node_object_ptr, sizeof (DocsisT_Node_Object));

	FRET (copy_docsis_node_object_ptr);
	}
