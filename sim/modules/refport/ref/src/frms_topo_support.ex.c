/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/frelay/frms_topo_support.ex.c (51764 bytes, 1608 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 * Taken in by the bulk import (sim/tools/opnet/bulk_import.py) for frms_mgmt_v2.
 */
/** frms_topo_support.ex.c: 					**/
/** Frame Relay Model topology creation support **/
/**	package.									**/

/****************************************/
/*      Copyright (c) 2003-2008         */
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/


/* ---- (SECTION_INC) Include Directives ---- 									*/
#include 	<opnet.h>
#include	<frms_topo_interfaces.h>
#include 	<oms_rte_interfaces.h>
#include 	<frms_interfaces_v2.h>


/* Value that contains the network graph.										*/	
static PrgT_Graph*		frms_rte_graph_ptr = PRGC_NIL;
static Objid			num_virtual_links = 0;


/* ---- (SECTION_ECP) Externally Callable Procedures ---- 						*/

void				
frms_topo_network_topology_create (Objid src_objid)
	{
	static Boolean					static_vertex_id_already_done 	= OPC_FALSE;
	static Boolean					static_edge_id_already_done 	= OPC_FALSE;

	static PrgT_Graph_State_ID		state_vertex_id;
	static PrgT_Graph_State_ID		state_edge_id;
	
	char						  	node_name [50];
	
	/**	This function calls the oms_rte package to add the caller module to 	**/
	/**	the graph representing the network topology.							**/
	FIN (frms_topo_network_topology_create (src_objid));
	
	if (static_vertex_id_already_done == OPC_FALSE)
		{
		static_vertex_id_already_done = OPC_TRUE;
		state_vertex_id = prg_graph_state_handler_register ("Frame_Relay_Topology", 
			"objid", frms_topo_vertex_destroy_proc, frms_topo_vertex_copy_proc);
		}
	
	if (static_edge_id_already_done == OPC_FALSE)
		{
		static_edge_id_already_done = OPC_TRUE;
		state_edge_id = prg_graph_state_handler_register ("Frame_Relay_Topology", 
			"objid", frms_topo_edge_destroy_proc, frms_topo_edge_copy_proc);
		}
	
	/*	Check if the graph exists and create it if necessary.					*/
	if (frms_rte_graph_ptr == PRGC_NIL)
		{
		frms_rte_graph_ptr = prg_graph_create ("Frame_Relay_Topology");
		/* setup DJK graph's state */
		prg_djk_graph_init (frms_rte_graph_ptr);
		}
	
	/* Call to the oms_rte function to add the caller and its neighbors			*/
	/* to the graph.															*/
	op_ima_obj_attr_get (op_topo_parent (src_objid), "name", &node_name);
	Oms_Rte_Network_Topology_Create ((void*) &src_objid, frms_rte_graph_ptr, 
			frms_topo_neighbor_query, frms_topo_neighbor_proc_useful_query, 
			frms_topo_adding_neighbor_handler,frms_topo_through_neighbor_query, 	
			frms_topo_dealloc_neighbor_handler, frms_topo_connection_info_destroy_proc, 
			frms_topo_connection_info_copy_proc, frms_topo_compare_vertices_state_proc, 
			frms_topo_edge_weight_set_proc, state_vertex_id, state_edge_id,
			frms_topo_link_valid_proc,  sizeof (Objid));
	
	FOUT;
	}


void
frms_topo_network_shortest_path_create (FrT_PVC_Link_Desc* link_ptr)
	{
	PrgT_Graph_State_ID		state_id;
	
	PrgT_Graph_Edge *		edge_ptr;
	
	Objid *					src_objid;
	Objid *					dst_objid;
	
	static Boolean			src_objid_defined = OPC_FALSE;
	static Boolean			dst_objid_defined = OPC_FALSE;
	static Pmohandle		src_objid_pmh;
	static Pmohandle		dst_objid_pmh;
	
	char					src_str [255];
	char					dst_str [255];
	
	/**	This fonction finds for a given PVC the shortest path to the			**/
	/**	destination node.														**/
	FIN (frms_topo_network_shortest_path_create (link_ptr));
	
	/* Check if the src and dst modules were initialized.						*/
	if (link_ptr->src_frad_mod_id == OPC_OBJID_INVALID)
		{
		link_ptr->src_frad_mod_id= frms_topo_catch_child_proc_id (
			link_ptr->src_frad_id);
		}
	
	if (link_ptr->dest_frad_mod_id == OPC_OBJID_INVALID)
		{
		link_ptr->dest_frad_mod_id= frms_topo_catch_child_proc_id (
			link_ptr->dest_frad_id);
		}
	
	/*	Initialisation of source objid.											*/
	if (src_objid_defined == OPC_FALSE)
		{
		src_objid_pmh = prg_pmo_define ("Vertex_Objid",
			sizeof (Objid), 1);

		/* Prevent redundant definition. 										*/
		src_objid_defined = OPC_TRUE;
		}
	
	src_objid = (Objid *) op_prg_pmo_alloc (src_objid_pmh); 
	*src_objid 	= link_ptr->src_frad_mod_id;
	
	/*	Initialisation of destination objid.									*/
	if (dst_objid_defined == OPC_FALSE)
		{
		dst_objid_pmh = prg_pmo_define ("Vertex_Objid",
			sizeof (Objid), 1);

		/* Prevent redundant definition. 										*/
		dst_objid_defined = OPC_TRUE;
		}
	
	dst_objid = (Objid *) op_prg_pmo_alloc (dst_objid_pmh);
	*dst_objid	= link_ptr->dest_frad_mod_id;
	
	/*	associate the objid of nodes to the graph as a state of this graph.		*/
	state_id = prg_graph_state_handler_register ("Frame_Relay_Topology",
		"objid", frms_topo_edge_destroy_proc , frms_topo_edge_copy_proc);

	/* Get the names of the src and dst nodes.									*/
	op_ima_obj_attr_get (op_topo_parent (*src_objid), "name", src_str);
	op_ima_obj_attr_get (op_topo_parent (*dst_objid), "name", dst_str);
	
	/*	Compute the shortest path from the source to the destination.			*/
	link_ptr->pvc_graph_route_ptr = 
		Oms_Rte_Network_Shortest_Path_Create ((void *) src_objid, 
			(void *) dst_objid, frms_rte_graph_ptr, state_id, 
			frms_topo_compare_vertices_state_proc);
	

	if (link_ptr->pvc_graph_route_ptr == OPC_NIL)
		{
		frms_pvc_route_not_found_write (link_ptr->pvc_name);
		link_ptr->link_objid = OPC_OBJID_INVALID;
		FOUT;
		}
	
	/*	catch the edge representing the link between src and the 2nd node		*/
	/*	on the route.															*/
	edge_ptr = (PrgT_Graph_Edge *) 
		prg_vector_access (link_ptr->pvc_graph_route_ptr->edges_vector_ptr,0);
	
	/*	Setting of the link_objid in the PVC link Structure.					*/
	link_ptr->link_objid = * (Objid *)prg_edge_client_state_get (edge_ptr,
		state_id);

	/*	Memory releasing.														*/
	op_prg_mem_free (src_objid);
	op_prg_mem_free (dst_objid);
	FOUT;
	}


void
frms_topo_pvc_rte_create (List* pvc_lptr)
	{
	PrgT_Graph_State_ID		state_id;
	FrT_PVC_Link_Desc*		link_ptr;
	int						i, num_pvcs;								
	int						current_dlci = 0;
	
	/**	Compute the shortest path for all the PVC of in the network 			**/
	FIN (frms_topo_pvc_rte_create (pvc_lptr));
	
	/*	associate the objid of nodes to the graph as a state of this graph.		*/
	state_id = prg_graph_state_handler_register ("Frame_Relay_Topology",
		"objid", frms_topo_edge_destroy_proc , frms_topo_edge_copy_proc);
	
	/* Sets a consider procedure callback to accept or reject shorter 			*/
	/* paths as they are found.													*/
	prg_djk_consider_proc_register (frms_rte_graph_ptr, 
		frms_topo_consider_proc, (void *) &current_dlci);
	
	/* Loop through all the specified source-destination pairs.					*/	
	num_pvcs = op_prg_list_size (pvc_lptr);
	
	for (i = 0; i < num_pvcs; i++)	
		{
		link_ptr = (FrT_PVC_Link_Desc *) op_prg_list_access (pvc_lptr, i);	
		
		/* the state_id points on the dlci of the current PVC that is treated. 	*/
		current_dlci = link_ptr->dlci;
		
		/* call of the function that computes the shortest path for one PVC.	*/
		frms_topo_network_shortest_path_create (link_ptr);
		}
	FOUT;
	}


void
frms_topo_neighbor_query (void * PRG_ARG_UNUSED (collection_state_ptr), void * objptr, 
	List * neighbor_listptr)
	{
	Objid *							src_objid_ptr;
	Objid *							neighbor_proc_objid_ptr;
	Objid *							link_to_neighbor_objid_ptr;
	
	OmsT_Rte_Connect_Info *			neighbor_ptr;
	
	Objid							neighbor_proc_objid;	
	Objid 							main_objid;
	Objid							link_to_neighbor_objid;
	Objid							neighbor_rx_objid;
	Objid							tx_i_objid;

	int								num_queue;
	int								num_tx_to_main;
	int								num_link_from_tx = 0;
	int								tx_to_main_index;
	
	static Boolean					neighbor_defined 				= OPC_FALSE;
	static Boolean					neighbor_proc_objid_defined		= OPC_FALSE;
	static Boolean					link_to_neighbor_objid_defined 	= OPC_FALSE;
	
	static Pmohandle				neighbor_pmh;
	static Pmohandle				neighbor_proc_objid_pmh;
	static Pmohandle				link_to_neighbor_objid_pmh;
	
	char							err_msg_str [100];
	
	/**	this function sets the PrgT_Vector collection_state_ptr with pointers to**/
	/**	the objids of the neighbors processors.									**/									
	FIN (frms_topo_neighbor_query (collection_state_ptr, objptr, neighbor_listptr));
	
	/*	Cast the objptr as an objid.											*/
	src_objid_ptr = (Objid *) objptr;

	/*	CHECK FOR OUTGOING LINKS FROM THIS MODULE : 		  		 			*/
	/*	Check if the module that is calling the function is a 					*/
	/*	frms_mgrt_v2 (that is to say a processor in a switch or a cloud).		*/
	/*	Get the immediate modules which are connected to the transmitters.		*/
	/*	If the calling module is a frms_mgrt_v2(switch or cloud), the searched	*/
	/*	module is a queue, otherwise the module is a frms_frad_mgr_v2(the FRAD	*/
	/*	processor in routers).													*/
	
	/*	Return the number of queue modules connected to the src module.			*/
	num_queue = op_topo_assoc_count (*src_objid_ptr, OPC_TOPO_ASSOC_OUT, 
		OPC_OBJTYPE_QUEUE);

	/*	If the num_queue is different from 0, the calling module is a  			*/
	/*	frms_mgrt_v2 (that is to say a part of a switch or a cloud object).		*/
	if (num_queue != 0)
		{
		main_objid = op_topo_assoc (*src_objid_ptr, OPC_TOPO_ASSOC_OUT, 
			OPC_OBJTYPE_QUEUE, 0);
		}
	
	/*	There are no queue module connected to the calling processor, that 		*/
	/*	means that the src is a FRAD.There is no queue module.				   	*/
	else
		{
		main_objid = *src_objid_ptr;
		}
	
	/*	Get the number of transmitters connected to the main module.			*/
	num_tx_to_main = op_topo_assoc_count (main_objid, OPC_TOPO_ASSOC_OUT, 
		OPC_OBJTYPE_PTTX);
	
	for (tx_to_main_index = 0; tx_to_main_index < num_tx_to_main; 
		 tx_to_main_index++)
		{		
		/*	Get the immediate transmitter indexed "tx_to_main_index".			*/
		tx_i_objid = op_topo_assoc (main_objid, OPC_TOPO_ASSOC_OUT,
			OPC_OBJTYPE_PTTX, tx_to_main_index);
		
		/*	Error in catching the transmitter objid.							*/
		if (tx_i_objid ==  OPC_OBJID_INVALID)
			{
			sprintf (err_msg_str, 
				"\n Error in assoc a TX object index #%d to the current module ID #%d\n",
				tx_to_main_index,*src_objid_ptr);
			op_prg_odb_print_major (err_msg_str, "Terminating simulation.", 
				OPC_NIL, OPC_NIL, OPC_NIL);
			
			op_sim_end ("	frms_topo_neighbor_query () :",
				" 	Unable to find the transmitter module. ","","");			
			}

		/* 	Check if there are any connected links from the transmitter that has*/
		/*	been found.															*/
		if ((op_topo_assoc_count (tx_i_objid, OPC_TOPO_ASSOC_OUT,  
			OPC_OBJTYPE_LKDUP) != 0) ||(op_topo_assoc_count (tx_i_objid, 
			OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_LKSIMP) != 0))
			{
			/*	Allocation of memory for one of the OmsT_Rte_Connect_Info 		*/
			/* variables that will be used to create the vertices and the links	*/
			/* in the graph.													*/
			if (neighbor_defined == OPC_FALSE)
				{
				neighbor_pmh = prg_pmo_define ("OmsT_Rte_Connect_Info",
					sizeof (OmsT_Rte_Connect_Info), 1);

				/* Prevent redundant definition. 								*/
				neighbor_defined = OPC_TRUE;
				}
			neighbor_ptr = (OmsT_Rte_Connect_Info *) 
				op_prg_pmo_alloc (neighbor_pmh);

			if (neighbor_proc_objid_defined == OPC_FALSE)
				{
				neighbor_proc_objid_pmh = prg_pmo_define ("Vertex_Objid",
					sizeof (Objid), 1);

				/* Prevent redundant definition. 								*/
				neighbor_proc_objid_defined = OPC_TRUE;
				}
			neighbor_proc_objid_ptr = (Objid *) 
				op_prg_pmo_alloc (neighbor_proc_objid_pmh);
			
			if (link_to_neighbor_objid_defined == OPC_FALSE)
				{
				link_to_neighbor_objid_pmh = prg_pmo_define ("Edge_Objid",
					sizeof (Objid), 1);

				/* Prevent redundant definition.								 */
				link_to_neighbor_objid_defined = OPC_TRUE;
				}
			link_to_neighbor_objid_ptr = (Objid *) 
				op_prg_pmo_alloc (link_to_neighbor_objid_pmh);
			
			/*	catch objIDs of the links connected to the transmitter 			*/
			/*	interface.														*/ 
			/*	[(src_objid) tx_i_objid] --(link_to_neighbor_objid)--> 			*/
			/*	[neighbor_rx_objid (neighbor_proc_objid)]						*/
			num_link_from_tx = op_topo_assoc_count (tx_i_objid, 
				OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_LKDUP);
		
			/*	If there is no duplex link from the transmitter, search for 	*/
			/*	simplex output links.											*/
			if (num_link_from_tx == 0)	
				{
				num_link_from_tx = op_topo_assoc_count (tx_i_objid, 
					OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_LKSIMP);
				
				/*	If a simplex output link was found from the transmitter.	*/
				if (num_link_from_tx != 0)	
					link_to_neighbor_objid = op_topo_assoc	(tx_i_objid, 
						OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_LKSIMP,0);
					
				/*	If there is no simplex output link neither duplex link, 	*/
				/*	returns a invalid value.									*/
				else
					{				
					link_to_neighbor_objid = OPC_OBJID_INVALID;
					}
				}
			
				/*	If a duplex link was found from the transmitter.			*/
			else
				{
				link_to_neighbor_objid = op_topo_assoc	(tx_i_objid, 
					OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_LKDUP,0);
				}
			
			/*	If there is a link, catch OBJID of the destination rx module.	*/
			if (link_to_neighbor_objid != OPC_OBJID_INVALID)
				{
				neighbor_rx_objid = op_topo_assoc (link_to_neighbor_objid, 
					OPC_TOPO_ASSOC_OUT , OPC_OBJTYPE_PTRX,0);
				
				if (op_topo_parent (neighbor_rx_objid) == op_topo_parent (
					*src_objid_ptr))
					neighbor_rx_objid = op_topo_assoc (link_to_neighbor_objid, 
						OPC_TOPO_ASSOC_OUT , OPC_OBJTYPE_PTRX,1);
				}
			
			/*	If there is nothing connected to this transmitter.				*/
			else
				neighbor_rx_objid = OPC_OBJID_INVALID;
			
			/*	catch the objid of the processor connected to the dest_tx  		*/
			/*	if there is no connection, the returned objid is  				*/
			/*	OPC_OBJID_INVALID.												*/ 
			frms_topo_catch_processor_objid (neighbor_rx_objid, &neighbor_proc_objid);
			*neighbor_proc_objid_ptr = neighbor_proc_objid;
			
			/*	If the destination rx is connected to a processor.				*/
			if (*neighbor_proc_objid_ptr != OPC_OBJID_INVALID)
				{
				*link_to_neighbor_objid_ptr = link_to_neighbor_objid;
				neighbor_ptr->connecting_node_info_ptr = neighbor_proc_objid_ptr;
				neighbor_ptr->connecting_link_info_ptr = link_to_neighbor_objid_ptr;
				
				prg_list_insert (neighbor_listptr, neighbor_ptr, 
					op_prg_list_size (neighbor_listptr));	
				}
			}
		}	
	FOUT;
	}


void 
frms_topo_neighbor_proc_useful_query (void* PRG_ARG_UNUSED (collection_state_ptr), void* PRG_ARG_UNUSED (objptr), 
	Boolean* useful_status_ptr)
	{
	/**	This function just returnS TRUE because all the elements of the List 	**/
	/**	have to be added to the vector containing the neighbors.				**/
	FIN (frms_topo_neighbor_proc_useful_query (collection_state_ptr, objptr, 
		useful_status_ptr));
	
	*useful_status_ptr = OPC_TRUE;

	FOUT;
	}

void
frms_topo_adding_neighbor_handler (void * collection_state_ptr, void * objptr)
	{
	OmsT_Rte_Connect_Info *					objid_ptr;
	static Boolean							objid_defined = OPC_FALSE;
	static Pmohandle						objid_pmh;
	
	/**	This function adds the objptr to the PrgT_vector collection_state_ptr	**/
	/**	and allocates memory for this element.									**/
	FIN (frms_topo_adding_neighbor_handler (collection_stat_ptr, objptr));
	
	if (objid_defined == OPC_FALSE)
		{
		objid_pmh = prg_pmo_define ("OmsT_Rte_Connect_Info_in_Vector_Objid",
			sizeof (OmsT_Rte_Connect_Info), 1);

		/* Prevent redundant definition. */
		objid_defined = OPC_TRUE;
		}
	objid_ptr = (OmsT_Rte_Connect_Info*) op_prg_pmo_alloc (objid_pmh);

	*objid_ptr = *(OmsT_Rte_Connect_Info *) objptr;
	
	prg_vector_insert ((PrgT_Vector *) collection_state_ptr, objid_ptr,
			prg_vector_size ((PrgT_Vector *) collection_state_ptr));
	
	FOUT;
	}


void
frms_topo_through_neighbor_query (void * PRG_ARG_UNUSED (collection_state_ptr), void * PRG_ARG_UNUSED (objptr), 
	Boolean * through_status_ptr)
	{
	/**	This function just returns FALSE because we don't need to go through 	**/
	/**	the neighbors.															**/
	FIN (frms_topo_through_neighbor_query (collection_state_ptr, objptr, 
		through_status_ptr));	 
	
	*through_status_ptr = OPC_FALSE; 
		 
	FOUT;
	}


void
frms_topo_dealloc_neighbor_handler (void * objptr)
	{
	/**	This function frees memory for the objptr object.						**/
	FIN (frms_topo_dealloc_neighbor_handler ());
	
	op_prg_mem_free (objptr);
	
	FOUT;
	}


void
frms_topo_pvc_print (List* pvc_lptr)
	{
	int						i,j;
	int						num_pvcs;
	int						dlci;
	
	char					src_name		[30];
	char					src_mod_name	[30];
	char					dest_name		[30];
	char					dest_mod_name	[30];
	
	PrgT_Graph_Edge *		edge_j_ptr;
	
	PrgT_Graph_Vertex*		dest_vertex_ptr;
	
	PrgT_Graph_State_ID		state_id;
	
	Objid *					dest_vertex_objid_ptr;	
	
	FrT_PVC_Link_Desc*		link_ptr;
	
	/**	This function prints the shortest path									**/
	/**	computes by the DJK package for each									**/
	/**	PVC which was initialized.												**/
	FIN (frms_topo_pvc_print (pvc_table_ptr));
	
	state_id = prg_graph_state_handler_register ("Frame_Relay_Topology", 
			"objid", frms_topo_edge_destroy_proc , frms_topo_edge_copy_proc);
	
	printf ("\n\n|------------------------------------------------");
	printf ("-----------------------------|");
	printf ("\n|************************ FR PVC CONFIGURATION *****");
	printf ("**************************|");  
	printf ("\n|---------------------------------------------------");
	printf ("--------------------------|");
	
	num_pvcs = op_prg_list_size (pvc_lptr);
	
	for (i = 0; i < num_pvcs; i++)
		{
		link_ptr = (FrT_PVC_Link_Desc *) op_prg_list_access (pvc_lptr, i);
		
		if (link_ptr->pvc_graph_route_ptr != OPC_NIL)
			{
			dlci=link_ptr->dlci;
		
			/*	Return the source name.			*/
			op_ima_obj_attr_get (op_topo_parent (link_ptr->src_frad_mod_id), "name",
				&src_name);
			op_ima_obj_attr_get (link_ptr->src_frad_mod_id, "name", &src_mod_name);
		
			/*	Return the destination name.	*/
			op_ima_obj_attr_get (op_topo_parent (link_ptr->dest_frad_mod_id), "name",
				&dest_name);
			op_ima_obj_attr_get (link_ptr->dest_frad_mod_id, "name", &dest_mod_name);

			printf ("\n\n|------------------------------------------------");
			printf ("-----------------------------|");
			printf ("\n|   DLCI #%-3d  %-40s                       |", dlci, 
			link_ptr->pvc_name);	
			printf ("\n|---------------------------------------------------");
			printf ("--------------------------|");
				
			for (j = 0; j < prg_vector_size (
				link_ptr->pvc_graph_route_ptr->edges_vector_ptr); j++)
				{
				edge_j_ptr = (PrgT_Graph_Edge *)prg_vector_access (
					link_ptr->pvc_graph_route_ptr->edges_vector_ptr, j);
			
				dest_vertex_ptr 		= prg_edge_vertex_b_get (edge_j_ptr);			
				dest_vertex_objid_ptr 	= (Objid *) 
					prg_vertex_client_state_get (dest_vertex_ptr, state_id);
			
				op_ima_obj_attr_get (op_topo_parent (*dest_vertex_objid_ptr),
					"name", &dest_name);
				op_ima_obj_attr_get (*dest_vertex_objid_ptr,
					"name", &dest_mod_name);
			
				if (j == 0)
					{				
					printf ("\n|  %-15s (  %-8s) --> ", src_name, src_mod_name);
					printf ("%-15s (  %-8s", dest_name, dest_mod_name);
					printf (")              |");
					}
				else
					{
					printf ("\n|                               --> %-15s ", dest_name);
					printf ("(  %-8s)              |", dest_mod_name);
					}
				}
		
			printf ("\n|--------------------------------------------------");
			printf ("---------------------------|");
			}
		}
	
	if (num_pvcs == 0)
		{
		printf ("\n\n|-----------------------------------------------------");
		printf ("------------------------|");
		printf ("\n|                    No FR PVC configured in the network");
		printf ("                      |");
		printf ("\n|-----------------------------------------------------");
		printf ("------------------------|");
		}
	
	printf ("\n\n|-----------------------------------------------------");
	printf ("------------------------|");
	printf ("\n|********************** END OF FR PVC CONFIGURATION ****");
	printf ("**********************|");  
	printf ("\n|-------------------------------------------------------");
	printf ("----------------------|\n");

	FOUT;
	}	
	

void
frms_topo_network_graph_print (void)
	{
	PrgT_Vector *					edge_vector_ptr;
	PrgT_Vector *					vertex_vector_ptr;
	
	PrgT_Graph_Vertex*				src_vertex_ptr;
	PrgT_Graph_Vertex*				dst_vertex_ptr;
	
	int								i;
	int								num_edge;
	int								num_vertex;
	
	Objid *							src_id;
	Objid *							dst_id;
	
	char							src_name	[50];
	char							src_mod_name[50];
	char							dst_name	[50];
	char							dst_mod_name[50];
	
	static Boolean					static_vertex_id_already_done 	= OPC_FALSE;
	static Boolean					static_edge_id_already_done 	= OPC_FALSE;

	static PrgT_Graph_State_ID		state_vertex_id;
	static PrgT_Graph_State_ID		state_edge_id;
	
	/**	this fonction prints the topology graph in the console.					**/
	FIN (frms_topo_network_graph_print ());
		
	if (static_vertex_id_already_done == OPC_FALSE)
		{
		static_vertex_id_already_done = OPC_TRUE;
		state_vertex_id = prg_graph_state_handler_register ("Frame_Relay_Topology", 
			"objid", frms_topo_vertex_destroy_proc, frms_topo_vertex_copy_proc);
		}
	
	if (static_edge_id_already_done == OPC_FALSE)
		{
		static_edge_id_already_done = OPC_TRUE;
		state_edge_id = prg_graph_state_handler_register ("Frame_Relay_Topology", 
			"objid", frms_topo_edge_destroy_proc, frms_topo_edge_copy_proc);
		}
	
	/*	returns a vector with all the edges of the graph						*/
	edge_vector_ptr = prg_graph_edge_all_get (frms_rte_graph_ptr);
	
	/*	returns the number of edges of the graph								*/
	num_edge = prg_vector_size (edge_vector_ptr);
	
	/*	returns a vector with all the vertices of the graph						*/
	vertex_vector_ptr = prg_graph_vertex_all_get (frms_rte_graph_ptr);

		/*	returns the number of vertices of the graph							*/
	num_vertex = prg_vector_size (vertex_vector_ptr);
	printf ("\n\n|------------------------------------------------");
	printf ("-----------------------------|");
	printf ("\n|*************************** FRAME RELAY TOPOLOGY **");
	printf ("**************************|");  
	printf ("\n|---------------------------------------------------");
	printf ("--------------------------|\n");
	printf ("\n|---------------------------------------------------");
	printf ("--------------------------|\n");
	printf ("| Nb of edges in graph    : %-50d|\n" ,num_edge);
	printf ("| Nb of vertices in graph : %-50d|\n" ,num_vertex);
	printf ("|                                                                             |\n");
	
	/*	For each edge, prints the src and dst nodes.   							*/
	for (i = 0; i < num_edge; i++)
		{
		/*	Returns a pointer to the source vertex and returns its 				*/
		/*	objid and name.														*/
		src_vertex_ptr = prg_edge_vertex_a_get ((PrgT_Graph_Edge *)
			prg_vector_access (edge_vector_ptr, i));
		src_id = (Objid *) 
			prg_vertex_client_state_get (src_vertex_ptr, state_vertex_id);
		op_ima_obj_attr_get (op_topo_parent (*src_id), "name", &src_name);
		op_ima_obj_attr_get (*src_id, "name", &src_mod_name);
		
		/*	Returns a pointer to the destination vertex and returns its			*/
		/*	objid and name.														*/
		dst_vertex_ptr = prg_edge_vertex_b_get ((PrgT_Graph_Edge *)
			prg_vector_access (edge_vector_ptr,i));
		
		dst_id = (Objid *) prg_vertex_client_state_get (dst_vertex_ptr,
			state_vertex_id);
		
		op_ima_obj_attr_get (op_topo_parent (*dst_id), "name", &dst_name);
		op_ima_obj_attr_get (*dst_id, "name", &dst_mod_name);
		
		printf ("| %-15s <%-8s> ------> %-15s <%-8s>               |\n",
			src_name, src_mod_name, dst_name, dst_mod_name);
		}
	printf ("|---------------------------------------------------");
	printf ("--------------------------|");
	printf ("\n\n|-----------------------------------------------------");
	printf ("------------------------|");
	printf ("\n|********************** END OF FRAME RELAY TOPOLOGY ****");
	printf ("**********************|");  
	printf ("\n|-------------------------------------------------------");
	printf ("----------------------|\n");
	FOUT;
	}


Boolean				
frms_topo_check_edge_vector_index (OmsT_Rte_Route *	route, Objid link_objid)
	{
	
	static PrgT_Graph_State_ID		state_id;
	
	/**	this function tests the current node is the destination node			**/
	/**	by checking the destination vertex of the next link.					**/
	/**	This function is called only by FRAD module.							**/
	FIN (frms_topo_check_edge_vector_index (route, link_objid));

	state_id = prg_graph_state_handler_register ("Frame_Relay_Topology",
		"objid", frms_topo_edge_destroy_proc , frms_topo_edge_copy_proc);
	
	if (link_objid == * ((Objid *) prg_edge_client_state_get (
			(PrgT_Graph_Edge *) prg_vector_access (route->edges_vector_ptr, 
			prg_vector_size (route->edges_vector_ptr)-1), state_id)))
		{
		FRET (OPC_TRUE);
		}
	
	else
		{
		FRET (OPC_FALSE);
		}
	}

Objid
frms_topo_next_link_id_get (OmsT_Rte_Route *	route)
	{
	
	PrgT_Vector *					edges_vector_ptr;
	PrgT_Graph_Edge *				next_edge_ptr;
	Objid 							next_edge_objid;
	int								next_edge_index;
	static PrgT_Graph_State_ID		state_id;
	static Boolean					static_id_already_done	= OPC_FALSE;
	
	/**	This function returns the objid of the next edge that will be			**/
	/**	used by the administrative packet.										**/
	/**	More, it sets the next_edge_index in the OmsT_Rte_Route structure.		**/
	/**	This function is only call by tranferring devices, that is to 			**/
	/**	say SWITCH or CLOUD.													**/
	FIN	(frms_topo_next_link_id_get (route));
	
	/*	Associate the objid of edges to the graph								*/
	/*	as a state of this graph : the objid state.								*/
	if (static_id_already_done == OPC_FALSE)
		{
		static_id_already_done = OPC_TRUE;
		state_id = prg_graph_state_handler_register ("Frame_Relay_Topology",
			"objid", frms_topo_edge_destroy_proc , frms_topo_edge_copy_proc);
		}
	
	edges_vector_ptr 	= route->edges_vector_ptr; 
	next_edge_index 	= route->next_edge_index;
   
	/*	catch the next_edge.			 										*/
	next_edge_ptr 		= (PrgT_Graph_Edge *) 
		prg_vector_access (edges_vector_ptr,next_edge_index);

	next_edge_objid = * ((Objid *) prg_edge_client_state_get (next_edge_ptr,
		state_id));
	
	FRET (next_edge_objid);
	}


void
frms_topo_pk_graph_route_set (Packet * admin_pkptr, OmsT_Rte_Route * route_ptr)
	{
	
	/**	this function sets the route_info field of a packet frms_admin_frame.	**/	
	FIN (frms_topo_pk_graph_route_set (admin_pkptr, route_ptr));
	
	op_pk_nfd_set (admin_pkptr, "route_info", route_ptr, Oms_Rte_Route_Copy,
		Oms_Rte_Route_Free, sizeof (OmsT_Rte_Route));
	
	FOUT;
	}


Objid
frms_topo_prev_link_id_get (OmsT_Rte_Route * graph_route_ptr)
	{
	Objid							link_id;
	PrgT_Graph_State_ID				state_id;
				
	/**	Returns the id of the previous edge indexed in the graph.				**/
	/**	This edge represents the link that the packet has just passed.			**/
	FIN (frms_topo_prev_link_id_get (graph_route_ptr));
	
	state_id = prg_graph_state_handler_register ("Frame_Relay_Topology", 
		"objid", frms_topo_edge_destroy_proc , frms_topo_edge_copy_proc);
	 
	link_id = * ((Objid *) prg_edge_client_state_get ((PrgT_Graph_Edge *) 
		prg_vector_access (graph_route_ptr->edges_vector_ptr,
		graph_route_ptr->next_edge_index), state_id));
   
   FRET (link_id);
   }

void
frms_topo_route_print (OmsT_Rte_Route * route_ptr)
	{
	int 							i;
	int 							edges_vector_size;
	static PrgT_Graph_State_ID		state_id;
	
	/**	Print on the console the informations concerning the choosen 			**/
	/**	OmsT_Rte_Route Element.													**/
	FIN (frms_topo_route_print (route_ptr));
	
	state_id = prg_graph_state_handler_register ("Frame_Relay_Topology", 
		"objid", frms_topo_edge_destroy_proc , frms_topo_edge_copy_proc);
	
	edges_vector_size = prg_vector_size (route_ptr->edges_vector_ptr);
	
	printf ("\n\n||-------------------------- EDGES IN ROUTE -------------");
	printf ("---------------------||\n");
	printf ("Number of edges = %d\n",edges_vector_size);
	printf ("Index           = %d\n",route_ptr->next_edge_index);
	
	for (i = 0; i < edges_vector_size; i++)
		{
		if (prg_edge_client_state_get ((PrgT_Graph_Edge *) prg_vector_access (
			route_ptr->edges_vector_ptr,i), state_id) == PRGC_NIL)
			printf ("   edge #%-5d empty\n",i);
		else
			printf ("   edge #%-5d = %d\n",i,
				*((Objid *) prg_edge_client_state_get ((PrgT_Graph_Edge *)
					prg_vector_access (route_ptr->edges_vector_ptr,i), state_id)));
		}

	printf ("\n||---------------------------------------------------------");
	printf ("-------------------||\n");
	
	FOUT;
	}


void
frms_topo_catch_processor_objid (Objid	mod_objid, Objid* proc_objid_ptr)
	{
	int			num_proc;
 
	Objid		queue_objid	= OPC_OBJID_INVALID; 	
	
	/**	this fonction sets the objid of the closest processor to the 			**/
	/**	interface mod_objid.													**/
	FIN (frms_topo_catch_processor_objid (mod_objid));
	
	if (mod_objid != OPC_OBJID_INVALID)
		{
		num_proc = op_topo_assoc_count (mod_objid, OPC_TOPO_ASSOC_OUT, 
			OPC_OBJTYPE_PROC);
		
		if (num_proc != 0)
			{
			/* check for a direct connection with a processor (case of a FRAD)	*/	   
			*proc_objid_ptr = op_topo_assoc (mod_objid, OPC_TOPO_ASSOC_OUT,
				OPC_OBJTYPE_PROC, 0);
			}
		
		/* there is no direct connection (case of a switch or a cloud object)	*/
		else
			{
			queue_objid = op_topo_assoc (mod_objid, OPC_TOPO_ASSOC_OUT, 
				OPC_OBJTYPE_QUEUE, 0);

			/* if there is no processor connected to the queue					*/
			if (queue_objid == OPC_OBJID_INVALID)
				{
				*proc_objid_ptr = OPC_OBJID_INVALID;
				FOUT;
				}
				
			/*	catch the objid of the processor connected to the queue			*/
			*proc_objid_ptr = op_topo_assoc (queue_objid, OPC_TOPO_ASSOC_OUT,
				OPC_OBJTYPE_PROC, 0);
			}
		FOUT;
		}
	else
		{
		*proc_objid_ptr = OPC_OBJID_INVALID;
		FOUT;
		}
	}


void *
frms_topo_vertex_copy_proc (void *elem_ptr, 
	PrgT_Graph_Element_Type PRG_ARG_UNUSED (elem_type))
	{
	Objid *					copied_elem_ptr;
	static Boolean						copied_elem_defined = OPC_FALSE;
	static Pmohandle					copied_elem_pmh;
	
	FIN (frms_topo_vertex_copy_proc (elem_ptr, elem_type));
	
	if (copied_elem_defined == OPC_FALSE)
		{
		copied_elem_pmh = prg_pmo_define ("Vertex",
			sizeof (Objid), 1);

		/* Prevent redundant definition. */
		copied_elem_defined = OPC_TRUE;
		}
	copied_elem_ptr = (Objid *) op_prg_pmo_alloc (copied_elem_pmh);
	*copied_elem_ptr = *((Objid *) elem_ptr);
	
	FRET(copied_elem_ptr);
	}


PrgT_Compcode
frms_topo_vertex_destroy_proc (void *elem_ptr, 
	PrgT_Graph_Element_Type PRG_ARG_UNUSED (elem_type))
	{
	FIN (frms_topo_vertex_destroy_proc (elem_ptr, elem_type));   
	
	FRET (prg_graph_vertex_remove (frms_rte_graph_ptr,
		(PrgT_Graph_Vertex*) elem_ptr, 0));
	}


void *
frms_topo_edge_copy_proc (void *elem_ptr, 
	PrgT_Graph_Element_Type PRG_ARG_UNUSED (elem_type))
	{
	Objid *					copied_elem_ptr;
	static Boolean						copied_elem_defined = OPC_FALSE;
	static Pmohandle					copied_elem_pmh;
	
	FIN (frms_topo_edge_copy_proc (elem_ptr, elem_type));
	if (copied_elem_defined == OPC_FALSE)
		{
		copied_elem_pmh = prg_pmo_define ("Edge",
			sizeof (Objid), 1);

		/* Prevent redundant definition. */
		copied_elem_defined = OPC_TRUE;
		}
	copied_elem_ptr = (Objid*) op_prg_pmo_alloc (copied_elem_pmh);
	*copied_elem_ptr = *((Objid*) elem_ptr);
	
	FRET (copied_elem_ptr);
	}


PrgT_Compcode
frms_topo_edge_destroy_proc (void *elem_ptr, 
	PrgT_Graph_Element_Type PRG_ARG_UNUSED (elem_type))
	{
	FIN (frms_topo_edge_destroy_proc (elem_ptr, elem_type));   
	
	FRET (prg_graph_edge_remove (frms_rte_graph_ptr,
		(PrgT_Graph_Edge*) elem_ptr, 0));
	}


void *
frms_topo_connection_info_copy_proc (void *elem_ptr)
	{
	OmsT_Rte_Connect_Info *				copied_elem_ptr;
	
	static Boolean						copied_elem_defined = OPC_FALSE;
	static Pmohandle					copied_elem_pmh;
	
	Objid *								copied_elem_neighbor_ptr;
	Objid *								copied_elem_link_ptr;
	
	static Boolean						copied_elem_neighbor_defined = OPC_FALSE;
	static Pmohandle					copied_elem_neighbor_pmh;
	
	static Boolean						copied_elem_link_defined = OPC_FALSE;
	static Pmohandle					copied_elem_link_pmh;
	
	/**	Copy an OmsT_Rte_Connect_Info element.									**/
	FIN (frms_topo_connection_info_copy_proc (elem_ptr));
	if (copied_elem_defined == OPC_FALSE)
		{
		copied_elem_pmh = prg_pmo_define ("OmsT_Rte_Connect_Info",
			sizeof (OmsT_Rte_Connect_Info), 1);

		/* Prevent redundant definition. */
		copied_elem_defined = OPC_TRUE;
		}
	copied_elem_ptr = (OmsT_Rte_Connect_Info *) op_prg_pmo_alloc (copied_elem_pmh);
	
	if (copied_elem_defined == OPC_FALSE)
		{
		copied_elem_neighbor_pmh = prg_pmo_define ("Vertex_Objid",
			sizeof (Objid), 1);

		/* Prevent redundant definition. */
		copied_elem_neighbor_defined = OPC_TRUE;
		}
	copied_elem_neighbor_ptr = (Objid *) 
		op_prg_pmo_alloc (copied_elem_neighbor_pmh);
	copied_elem_neighbor_ptr = (Objid *) 
		((OmsT_Rte_Connect_Info *)elem_ptr)->connecting_node_info_ptr;
	copied_elem_ptr->connecting_node_info_ptr = copied_elem_neighbor_ptr;
	
	if (copied_elem_link_defined == OPC_FALSE)
		{
		copied_elem_link_pmh = prg_pmo_define ("Edge_Objid",
			sizeof (Objid), 1);

		/* Prevent redundant definition. */
		copied_elem_link_defined = OPC_TRUE;
		}
	copied_elem_link_ptr = (Objid *) op_prg_pmo_alloc (copied_elem_link_pmh);
	copied_elem_link_ptr = (Objid *) 
		((OmsT_Rte_Connect_Info *)elem_ptr)->connecting_link_info_ptr;
	copied_elem_ptr->connecting_link_info_ptr = copied_elem_link_ptr;
	
	FRET (copied_elem_ptr);
	}


PrgT_Compcode
frms_topo_connection_info_destroy_proc (void *elem_ptr)
	{
	FIN (frms_topo_connection_info_destroy_proc (elem_ptr));   
	
	op_prg_mem_free (((OmsT_Rte_Connect_Info*)elem_ptr)->connecting_node_info_ptr);
	op_prg_mem_free (((OmsT_Rte_Connect_Info*)elem_ptr)->connecting_link_info_ptr);
	op_prg_mem_free ((OmsT_Rte_Connect_Info*)elem_ptr);
	
	FRET (PrgC_Compcode_Success);
	}


Boolean
frms_topo_compare_vertices_state_proc (void * state_a_ptr, void * state_b_ptr)
	{
	/**	This function compare the two objid state_a and state_b and returns 	**/
	/** OPC_TRUE if they are the same.											**/
	FIN (frms_topo_compare_vertices_state_proc (void * state_a_ptr, void * state_b_ptr));
	
	/*	If the Objid are the same.												*/
	if (*((Objid *) state_a_ptr) == *((Objid *) state_b_ptr))
		{
		FRET (OPC_TRUE);	
		}
	
	else
		{
		FRET (OPC_FALSE);
		}
	}

void
frms_topo_edge_weight_set_proc (void * PRG_ARG_UNUSED (src_state_ptr), 	void * PRG_ARG_UNUSED (dst_state_ptr), 
	void * link_state_ptr, PrgT_Graph_State_ID state_edge_id)
	{
	int								num_edges;
	int								edges_index;
	
	Objid *							edge_i_state_ptr;
	
	PrgT_Vector *					edges_vector_ptr;
	
	PrgT_Graph_Edge *				edge_i_ptr;
	
	Boolean							link_state_found = OPC_FALSE;
	
	/**	This function sets the weight of a like to the value 1.					**/
	FIN (frms_topo_edge_weight_set_proc (src_state_ptr, dst_state_ptr, link_state_ptr));

	/*	Set a vector containing all the edges of the Graph.						*/
	edges_vector_ptr = prg_graph_edge_all_get (frms_rte_graph_ptr);

	/*	Get the number of edges.												*/
	num_edges = prg_vector_size (edges_vector_ptr);

	for (edges_index = 0; edges_index < num_edges; edges_index ++)
		{
		/*	Catch a pointer to the ith edge.									*/
		edge_i_ptr = (PrgT_Graph_Edge *) prg_vector_access (edges_vector_ptr,
			edges_index);

		/*	Catch the state value of the ith edge.								*/
		edge_i_state_ptr = (Objid *) prg_edge_client_state_get (edge_i_ptr, 
			state_edge_id);
		
		if ( *((Objid *)link_state_ptr) == *((Objid *)edge_i_state_ptr) )
			{

			link_state_found = OPC_TRUE;
			break;
			}
		}
	
	if (link_state_found == OPC_FALSE)
		{
		op_sim_end ("	frms_topo_edge_weight_set_proc () :",
			" 	Unable to find the link to set. ","","");
		}
	else
		{

		prg_djk_edge_weight_set (edge_i_ptr, 1);
		}
	FOUT;
	}

Boolean frms_topo_link_valid_proc (void* link_info_ptr, char* link_attribute)
	{
	Boolean			link_condition;
	
	/**	Procedure that checks if the attribute link_attribute of the link 		**/
	/**	link_info_ptr is true or not.											**/
	FIN (frms_topo_link_valid_proc (link_info_ptr, link_attribute));
	
	op_ima_obj_attr_get (*((Objid *)link_info_ptr), 
				link_attribute, &link_condition);
	
	FRET (link_condition);
	}
	

void 
frms_create_virtual_links ()
	{
	int				num_demands;
	int				demand_index;
	int				atm_pvc_index;
	int				atm_pvc_list_size = 0;
	int				demand_i_type = -1;
	int				num_children;
	int				children_index;
	int				type;
	
	Objid			demand_i_objid;
	Objid *			demand_atm_objid_ptr;
	Objid			src_objid;
	Objid			dst_objid;
	Objid			pvc_i_objid;
	Objid			children_i_objid;
	Objid			interworking_objid;
	
	List *			atm_pvc_list;
	List *			iwf_handle_lptr;
	
	char			demand_i_model_str [30];
	char			atm_pvc_name [128];
	char			ith_pvc_name [128];
	
	Boolean			src_is_iwf = OPC_FALSE;
	Boolean			dst_is_iwf = OPC_FALSE;
	
	/** This function catches all the ATM PVCs, and check if these PVC sources	**/
	/** and destinations are FR_ATM_IWF.										**/
	FIN (frms_create_virtual_links ());
	
	/* Create a list that will contain the ATM PVCs.							*/
	atm_pvc_list = op_prg_list_create ();
	op_prg_list_init (atm_pvc_list);
	
	/* Catch the number of demands in the network.								*/
	num_demands = op_topo_object_count (OPC_OBJTYPE_DEMAND_CONN);
    
	/* Add each ATM PVC in the list of ATM PVC that we've just created.			*/
	for (demand_index = 0; demand_index < num_demands; demand_index++)
		{
		demand_i_objid = op_topo_object (OPC_OBJTYPE_DEMAND_CONN, demand_index);
		op_ima_obj_attr_get (demand_i_objid, "model",  demand_i_model_str);
		
		/* This demand is an ATM PVX, we have to check if it is a PVC and not a	*/
		/* a PVP.																*/
		demand_i_type = -1;
		if (strcmp (demand_i_model_str, "atm_pvx") == 0)
			op_ima_obj_attr_get (demand_i_objid, "PVX Type", &demand_i_type);	
		
		else if	(strcmp (demand_i_model_str, "atm_spvx") == 0)
			op_ima_obj_attr_get (demand_i_objid, "SPVX Type", &demand_i_type);	
			
		/* This is a PVC, so we add it to the list.							*/
		if (demand_i_type == 0)
			{
			demand_atm_objid_ptr = (Objid *) op_prg_mem_alloc (sizeof (Objid));
			*demand_atm_objid_ptr = demand_i_objid;
			
			op_prg_list_insert (atm_pvc_list, demand_atm_objid_ptr, 
				atm_pvc_list_size);
			atm_pvc_list_size ++;
			}
		}	
		
	iwf_handle_lptr = op_prg_list_create ();
	
	/* Now we have a list of all the ATM PVCs. We have to check if their sources*/
	/* and destinations nodes are IWF devices.									*/
	for (atm_pvc_index = 0; atm_pvc_index < atm_pvc_list_size; atm_pvc_index++)
		{
		/* take the ith element in the list.									*/
		pvc_i_objid = * ((Objid *) prg_list_access (atm_pvc_list, atm_pvc_index));
						 
		/* Catch one extremity of the ith PVC , that we will call src. We choose*/
		/* the index 0 because it must have only one.							*/
		src_objid = op_topo_assoc (pvc_i_objid, 
			OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_NODE_FIX, 0);
		
		/* Catch the other extremity of the ith PVC , that we will call dst. We	*/
		/* choose the index 0 because it must have only one.					*/
		dst_objid = op_topo_assoc (pvc_i_objid, 
			OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_NODE_FIX, 0);

		/* check if these nodes are IWF or not:									*/
		/* ...The src.															*/
		op_prg_list_init (iwf_handle_lptr);
		oms_pr_process_discover (OPC_OBJID_INVALID, iwf_handle_lptr,
			"node objid",   OMSC_PR_OBJID,  src_objid,
			"type", OMSC_PR_STRING, "iwf", OPC_NIL);
		
		if (op_prg_list_size (iwf_handle_lptr) == 1)
			{
			src_is_iwf = OPC_TRUE;
			}	
		
		/* ...The dst.															*/
		op_prg_list_init (iwf_handle_lptr);
		oms_pr_process_discover (OPC_OBJID_INVALID, iwf_handle_lptr,
			"node objid",   OMSC_PR_OBJID,  dst_objid,
			"type", OMSC_PR_STRING, "iwf", OPC_NIL);
		
		if (op_prg_list_size (iwf_handle_lptr) == 1)
			{
			dst_is_iwf = OPC_TRUE;
			}	
		
		/* If both dst and src are IWFs, check if the ATM PVC will be used in a	*/
		/* FRF5 mode (if it is in FRF5, it must be on both, so we just need to	*/
		/* verify one of them).													*/
		if ((src_is_iwf == OPC_TRUE) && (dst_is_iwf == OPC_TRUE))
			{
			
			/* Get the name of the ATM PVC.										*/
			op_ima_obj_attr_get (pvc_i_objid, "name", 
				atm_pvc_name);
			
			/* Get the Objid of the compound attribute: FR/ATM Interworking 	*/
			/* Informations.													*/
			op_ima_obj_attr_get (src_objid, "IWF.Interworking Parameters", 
				&interworking_objid);
	
			/* Count the number of compound children of this compound.			*/
			num_children = op_topo_child_count (interworking_objid, 
				OPC_OBJTYPE_GENERIC);
	
			for (children_index = 0; children_index < num_children;
				 children_index ++)
				{
				/* Get the ith child of the compound "IWF.Interworking Parameters".*/
				children_i_objid = op_topo_child (interworking_objid, 
					OPC_OBJTYPE_GENERIC, children_index);
			
				/* Get the name of the ATM PVC that is set at this position.	*/
				op_ima_obj_attr_get (children_i_objid, "ATM PVC name", 
					ith_pvc_name);
				
				/* Check if the current DLCI corresponds to the one that is 	*/
				/* passed to this function.										*/
				if (strcmp (atm_pvc_name, ith_pvc_name) == 0)
					{
					/* Get the Interworking type.								*/
					op_ima_obj_attr_get (children_i_objid, "Interworking Type",
						&type);
										
					if (type == FRMSC_IWF_FRF5)
						{
						frms_topo_add_edge (
							frms_topo_catch_child_proc_id (src_objid), 
							frms_topo_catch_child_proc_id (dst_objid));
						}
					}
				}
			
			
			}
		src_is_iwf = OPC_FALSE;
		dst_is_iwf = OPC_FALSE;
	   	}
	
	FOUT;
	} /* end of frms_create_virtual_links ()								 	*/
	

void
frms_topo_add_edge (Objid src_objid, Objid dst_objid)
	{	
	static PrgT_Graph_State_ID		state_edge_id;
	static PrgT_Graph_State_ID		state_vertex_id;
	
	PrgT_Vector *					all_vertex_vect_ptr = OPC_NIL;
	
	PrgT_Graph_Vertex *				vertex_i_ptr 	= OPC_NIL;
	PrgT_Graph_Vertex *				src_vertex_ptr 	= OPC_NIL;
	PrgT_Graph_Vertex *				dst_vertex_ptr 	= OPC_NIL;
	
	PrgT_Graph_Edge *				edge_a_ptr 	= OPC_NIL;
	PrgT_Graph_Edge *				edge_b_ptr 	= OPC_NIL;
	
	Boolean							src_found = OPC_FALSE;
	Boolean							dst_found = OPC_FALSE;
	
	int								all_vertex_vect_size;
	int 							vertex_index;	
	
	Objid							vertex_i_objid;
	Objid *							link_objid_ptr;
	
	/** This function adds an edge between the two vertices defined by their	**/
	/** object ids.																**/
	FIN (frms_topo_add_edge (src_objid, dst_objid));
	
	/* We need to initialize the state handler registers of both edges and 		*/
	/* vertices.																*/
	state_edge_id = prg_graph_state_handler_register ("Frame_Relay_Topology", 
		"objid", frms_topo_edge_destroy_proc , frms_topo_edge_copy_proc); 
  
	state_vertex_id = prg_graph_state_handler_register ("Frame_Relay_Topology", 
		"objid", frms_topo_vertex_destroy_proc , frms_topo_vertex_copy_proc);
	
	/* To associate objids with vertices, we need to perform a search in all the*/
	/* vertices to find the ones corresponding to the source and the dest objids*/
	all_vertex_vect_ptr = prg_graph_vertex_all_get (frms_rte_graph_ptr);

	/* Catch the number of vertices to be able to perform the loop.				*/
	all_vertex_vect_size = prg_vector_size (all_vertex_vect_ptr);
	
	/* Try to find src and dst through the vector of vertices. Once both are 	*/
	/* found, it exits the loop. If one of the 2 objid is not in the graph, 	*/
	/* returns an error and terminates the simulation.							*/
	for (vertex_index = 0; vertex_index < all_vertex_vect_size; vertex_index++)
		{
		/* both vertices were found, exit the loop.								*/
		if ((src_found == OPC_TRUE) && (dst_found == OPC_TRUE))
			break;
		
		/* Set a pointer to the vertex #i in the graph.							*/
		vertex_i_ptr = (PrgT_Graph_Vertex *) 
			prg_vector_access (all_vertex_vect_ptr, vertex_index);
		
		/* Catch its objid.														*/
		vertex_i_objid = *(Objid *) 
			prg_vertex_client_state_get (vertex_i_ptr, state_vertex_id);
		
		/* This vertex is the src. We don't need to check if it is also the dst,*/
		/* it is impossible. So go on to the next value of index.				*/
		if (vertex_i_objid == src_objid)
			{
			src_vertex_ptr = vertex_i_ptr;
			src_found = OPC_TRUE;
			continue;
			}
		
		/* This vertex is the destination.										*/
		if (vertex_i_objid == dst_objid) 
			{
			dst_vertex_ptr = vertex_i_ptr;
			dst_found = OPC_TRUE;
			}
		}
		
	/* The search is done, both vertices should have been found. If it is not	*/
	/* the case, display an error message and end the simulation.				*/
	if ((dst_found == OPC_FALSE) || (src_found == OPC_FALSE))
		{
		op_sim_end ("Error in ATM/FR interface:",
		"Impossible to create Frame Relay additional edges in graph",
		"The source and destination vertices where not found in the graph", OPC_NIL);
		}
	
	/* We found succesfully the 2 vertices. Create the edges between them.		*/
	else
		{
		/* This value represents the number of ghost links. We affect a negative*/
		/* value to these links to be sure not to take an existing value of 	*/
		/* the network. It is also a way to caracterise them.					*/
		num_virtual_links--;
		
		/* The links are duplex links. Add 2 simplex links to represent a duplex*/
		edge_a_ptr = prg_graph_edge_insert (frms_rte_graph_ptr, src_vertex_ptr, 
			dst_vertex_ptr, PrgC_Graph_Edge_Simplex);
		
		link_objid_ptr = (Objid *) op_prg_mem_alloc (sizeof (Objid));
		*link_objid_ptr = num_virtual_links;
		
		prg_edge_client_state_set (edge_a_ptr, state_edge_id, (void *)
			link_objid_ptr);
	
		edge_b_ptr = prg_graph_edge_insert (frms_rte_graph_ptr, dst_vertex_ptr, 
			src_vertex_ptr, PrgC_Graph_Edge_Simplex);
		
		prg_edge_client_state_set (edge_b_ptr, state_edge_id, (void *)
			link_objid_ptr);
		}
	
	FOUT;
	}

Objid
frms_topo_catch_child_proc_id (Objid node_objid)
	{
	Objid			child_i_objid;
	
	int 			num_child_process;
	int			   	child_i;
	
	char			child_i_model[30];
	
	/**		This fonction finds the unique FRAD in the current node.			**/

	FIN (frms_topo_catch_child_proc_id (node_objid));
	
	num_child_process = op_topo_child_count (node_objid, OPC_OBJTYPE_PROC);
	
	/*	Go through all the child processors to find the good one : a csms_switch*/
	/*	or a voice_dispatch.													*/
	for (child_i = 0; child_i < num_child_process; child_i ++)
		{
		child_i_objid = op_topo_child (node_objid, OPC_OBJTYPE_PROC, child_i);
		op_ima_obj_attr_get (child_i_objid, "process model", child_i_model); 
		
		/*	compare the process model of the ith child with the ones we are		*/
		/*	searching.															*/
		if ((strcmp (child_i_model, "frms_frad_mgr_v2") == 0))
			{
			FRET (child_i_objid);
			}
		}
	FRET (OPC_OBJID_INVALID);
	}


PrgT_Djk_Consider_Result
frms_topo_consider_proc (PrgT_Graph_Vertex *vertex_from_ptr,
PrgT_Graph_Vertex * PRG_ARG_UNUSED (vertex_to_ptr), PrgT_Graph_Edge *edge_ptr, double PRG_ARG_UNUSED (old_val),
double PRG_ARG_UNUSED (new_val), void *client_state_ptr)
	{
	static PrgT_Graph_State_ID					state_vertex_id;
	static PrgT_Graph_State_ID					state_edge_id;
	
	static Boolean								static_id_already_done = OPC_FALSE;

	Objid										src_mod_objid;
	Objid										src_node_objid;
	Objid										link_objid;
	Objid										interworking_objid;
	Objid									  	children_i_objid;
	
	char										type_str[50];
	
	int 										num_children;
	int											children_index;
	int											dlci;
	
	/** Callback: Consider a new shortest path between two vertices.			**/
	/** This function has to return true all the time. The only restriction is	**/
	/** in the case of a ghost link, the function has to check if this edge can	**/
	/** be used by the DJK engin. Indeed, a ghost link can be used only if an 	**/
	/** association exists between an ATM PVC and the FR PVC on the src and dst	**/
	/** IWF devices.															**/
	FIN (frms_topo_consider_proc (vertex_from_ptr, vertex_to_ptr, edge_ptr, old_val, 
		new_val, client_state_ptr));
	
	/* Initialize the state handlers for edges and vertices.					*/
	if (static_id_already_done == OPC_FALSE)
		{
		static_id_already_done = OPC_TRUE;
		state_vertex_id = prg_graph_state_handler_register ("Frame_Relay_Topology",
			"objid", frms_topo_vertex_destroy_proc , frms_topo_vertex_copy_proc);
		
		state_edge_id = prg_graph_state_handler_register ("Frame_Relay_Topology",
			"objid", frms_topo_edge_destroy_proc , frms_topo_edge_copy_proc);
		}
	
	/* Get the objid of the edge. If this link is fictive, its objid will be <0.*/
	link_objid = * ((Objid *) prg_edge_client_state_get (edge_ptr, 
		state_edge_id));
   	
	if (link_objid >= 0)
		{
		/* This link is a normal link. So it can be used by DJK without any 	*/
		/* restriction.															*/
		FRET (PrgC_Djk_Consider_Accept);
		}
	
	/* The current edge is a fictive edge. We have to perform tests on it before*/
	/* allowing DJK to use it .													*/	

	/* Get the objid of the source FRAD.										*/
	src_mod_objid = * ((Objid *) prg_vertex_client_state_get (vertex_from_ptr, 
		state_vertex_id));
	
	/* Get the node objid of the source.										*/
	src_node_objid = op_topo_parent (src_mod_objid);
		
	/* We have to verify if the DLCI value that is passed through the			*/
	/* client_state_ptr is recorded in the source node as a DLCI of a FR PVC 	*/
	/* used in FRF5 mode.														*/
	
	/* Get the Objid of the compound attribute: FR/ATM Interworking 			*/
	/* Informations.															*/
	op_ima_obj_attr_get (src_node_objid, "IWF.Interworking Parameters", 
		&interworking_objid);
	
	/* Count the number of compound children of this compound.					*/
	num_children = op_topo_child_count (interworking_objid, 
		OPC_OBJTYPE_GENERIC);
	
	for (children_index = 0; children_index < num_children;
		children_index ++)
		{
		/* Get the ith child of the compound "IWF.Interworking Parameters".		*/
		children_i_objid = op_topo_child (interworking_objid, 
			OPC_OBJTYPE_GENERIC, children_index);
			
		/* Get the DLCI.														*/
		op_ima_obj_attr_get (children_i_objid, "Frame Relay PVC DLCI", 
			&dlci);
			
		/* Check if the current DLCI corresponds to the one that is passed 		*/
		/* to this function.													*/
		if (dlci == *((int *) client_state_ptr))
			{
			/* Get the Interworking type.										*/
			op_ima_obj_attr_get (children_i_objid, "Interworking Type",
				type_str);
				
			if (strcmp (type_str, "Network (FRF5)") == 0)
				{
				/* This PVC is supposed to pass through this link, so the link 	*/
				/* can be used by DJK.											*/
				FRET (PrgC_Djk_Consider_Accept);
				}
			}
		}
		
	/* We didn't find a corresponding DLCI, so the link has to be ignored.		*/
	FRET (PrgC_Djk_Consider_Ignore);
	}


Objid
frms_topo_dest_node_id_get (OmsT_Rte_Route * route)
	{
	
	PrgT_Vector *							edges_vector_ptr;
	PrgT_Graph_Edge *						last_edge_ptr;
	PrgT_Graph_Vertex *						last_vertex_ptr;
	Objid 									dest_node_objid;
	
	static PrgT_Graph_State_ID				state_id;
	static Boolean							static_id_already_done	= OPC_FALSE;
	
	/**	This function returns the objid of the last module of the route.		**/
	FIN	(frms_topo_dest_node_id_get (route));
	
	if (route == OPC_NIL)
		{
		FRET (OPC_OBJID_INVALID);
		}
	
	else
		{
		/*	Associate the objids of the network nodes as the vertex state.			*/
		if (static_id_already_done == OPC_FALSE)
			{
			static_id_already_done = OPC_TRUE;
			state_id = prg_graph_state_handler_register ("Frame_Relay_Topology",
				"objid", frms_topo_vertex_destroy_proc , frms_topo_vertex_copy_proc);
			}
	
		/*	Catch the vector of edges in the route.									*/
		edges_vector_ptr = route->edges_vector_ptr; 
   
		/*	catch the last_edge of this vector.										*/
		last_edge_ptr = (PrgT_Graph_Edge*) prg_vector_access (edges_vector_ptr,
			prg_vector_size(edges_vector_ptr)-1);

		/*	Catch the last vertex, which is the destination vertex of the last 		*/
		/*	edge. Then catch its Objid.												*/
		last_vertex_ptr = prg_edge_vertex_b_get (last_edge_ptr);
		dest_node_objid = *(Objid *) prg_vertex_client_state_get (last_vertex_ptr,
			state_id);
	
		FRET (dest_node_objid);
		}
	}

