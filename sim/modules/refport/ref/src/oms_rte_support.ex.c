/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/utilities/oms/oms_rte_support.ex.c (14983 bytes, 413 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 * Taken in by the bulk import (sim/tools/opnet/bulk_import.py) for frms_mgmt_v2.
 */
/**	oms_rte_support.ex.c								**/

/********************************************/
/*		  Copyright (c) 1987-2008			*/
/*		  by OPNET Technologies, Inc.		*/
/*	 		(A Delaware Corporation)		*/
/*		7255 Woodmont Av., Suite 250  		*/
/*     Bethesda, MD 20814, U.S.A.       	*/
/*			  All Rights Reserved.			*/
/********************************************/

/** ----- OPNET Model Support-Routing procedures in a graph.             ------ **/
/**																				**/
/** CAPABILITY:																	**/
/** 																			**/
/**                                                                            	**/
/**                                    											**/
/** 																			**/
/** USAGE and REQUIREMENTS:														**/
/** 																			**/
/**                                                                        		**/
/**                                                                       		**/
/**           																	**/
/** 																			**/
/** IMPLEMENTATION:																**/
/** 																			**/

/**	Includes **/
#include 	<opnet.h>
#include 	<oms_rte_interfaces.h>
#include	<oms_gw.h>

static OmsT_Rte_Flags* graph_flags_ptr;

DLLEXPORT void
Oms_Rte_Network_Topology_Create (void * 	caller_state_ptr,
		PrgT_Graph * 					   	rte_graph_ptr,
		OmsT_Gw_Neighbor_Query 				neighbor_query,
		OmsT_Gw_Object_Useful_Query 		neighbor_proc_useful_query,
		OmsT_Gw_Collection_Handler			adding_neighbor_handler,
		OmsT_Gw_Through_Neighbor_Query 		through_neighbor_query,
		OmsT_Gw_Dealloc_Handler 			dealloc_neighbor_handler,
		PrgT_Vector_Destroy_Proc			destroy_in_vector_id_proc,
		PrgT_Vector_Copy_Proc				copy_in_vector_id_proc,
		OmsT_Rte_Vertex_Compare_Proc		compare_vertices_state_proc,
		OmsT_Rte_Weight_Set_Proc			edge_weight_set_proc,
		PrgT_Graph_State_ID					state_vertex_id,
		PrgT_Graph_State_ID					state_edge_id,
		OmsT_Rte_Link_Valid_Proc 			link_valid_proc,
		int									vertex_state_size)
	{

	int								neighbors_index;
	int								vertex_vector_index;
	int								num_vertex;
	int								num_neighbors;

	OmsT_Rte_Connect_Info *			neighbor_i_ptr;
	
	PrgT_Graph_Vertex *				caller_vertex_ptr;
	PrgT_Graph_Vertex *				neighbor_i_vertex_ptr;	
	PrgT_Graph_Vertex *				vertex_j_in_graph_ptr;
	
	PrgT_Graph_Edge *				edge_i_ptr;

	PrgT_Vector *					neighbors_vector_ptr;
	PrgT_Vector *					vertex_vector_ptr;

	Boolean							nbr_i_in_graph;
	Boolean							caller_in_graph = OPC_FALSE;
	
	void *							neighbor_i_state_ptr;
	void *							vertex_j_state_ptr;
	
	/**	This function adds the caller node to the graph (if it is not in yet),	**/
	/**	do the same for its neighbors and adds the edges between these vertices.**/
	/**	It sets the cost of each new edge that is added to the graph.			**/
	/**	-----------------------------------------------------------------------	**/
	/**	caller_state_ptr			  	:	pointer to the state of the caller	**/ 
	/**									:	node.								**/
	/**																			**/
	/**	rte_graph_ptr				 	:	graph representing the network.		**/
	/**																			**/
	/**	neighbor_query					:	sets the collection of 				**/
	/**									:	OmsT_Rte_Connect_Info elements		**/
	/**									:	representing the neighbors and their**/
	/**									:	links to the caller node.			**/
	/**									   										**/
	/**	neighbor_proc_useful_query		:	determines if the neighbors in the 	**/
	/**									:	collection are useful.				**/
	/**																			**/
	/**	adding_neighbor_handler			:	adds a neighbor to the collection.	**/
	/**																			**/
	/**	through_neighbor_query			:	determines if the function has to be**/
	/**									:	applied to the neighbors.			**/
   	/**																			**/
	/**	dealloc_neighbor_handler		:	deallocs memory for a state pointer	**/
	/**																			**/
	/**	destroy_in_vector_id_proc		:	removes a OmsT_Rte_Connect_Info		**/
	/**										element from the collection.		**/ 
	/**																			**/
	/**	copy_in_vector_id_proc			:	copies a OmsT_Rte_Connect_Info		**/
	/**										element from the collection.		**/ 
	/**																			**/
	/**	compare_vertices_state_proc		:	compares 2 states and returns TRUE	**/
	/**									:	if they are the same.				**/
	/**																			**/
	/**	edge_weight_set_proc			:	sets the weight of an edge of the	**/
	/**										graph.								**/
	/**																			**/
	/**	state_vertex_id					:	PrgT_Graph_State_ID representing the**/
	/**									:	state that is used to characterize	**/
	/**									:	each vertex.						**/
	/**																			**/
	/**	state_edge_id					:	PrgT_Graph_State_ID representing the**/
	/**									:	state that is used to characterize	**/
	/**									:	each edge.							**/

	FIN (Oms_Rte_Network_Topology_Create (caller_state_ptr, rte_graph_ptr, 
			neighbor_query, neighbor_proc_useful_query, adding_neighbor_handler,
			through_neighbor_query, dealloc_neighbor_handler, 
			destroy_in_vector_id_proc, copy_in_vector_id_proc,
			compare_vertices_state_proc, edge_weight_set_proc, state_vertex_id,
			state_edge_id, vertex_state_size));

	/*	Creates the vectors containing the ID of the edges and vertices			*/
	neighbors_vector_ptr	= prg_vector_create (10, destroy_in_vector_id_proc, 
		copy_in_vector_id_proc);
 
	oms_gw (caller_state_ptr, neighbor_query, neighbor_proc_useful_query, 
		adding_neighbor_handler,neighbors_vector_ptr, through_neighbor_query,
		dealloc_neighbor_handler);

	
	/*	Get the number of neighbors connected to this module.					*/
	num_neighbors =prg_vector_size ((PrgT_Vector *) neighbors_vector_ptr) ;
	
	if (num_neighbors != 0)
		{ 		
		/*	Returns the number of neighbors in the collection_state.			*/
		num_neighbors = prg_vector_size ((PrgT_Vector *) neighbors_vector_ptr);
		
		for (neighbors_index = 0; neighbors_index < num_neighbors; 
			 neighbors_index++)
			{
			/*	Return a vector with all the vertices of the graph.				 	*/
			vertex_vector_ptr = prg_graph_vertex_all_get (rte_graph_ptr);

			/*	Return the number of vertices of the graph.							*/
			num_vertex = prg_vector_size (vertex_vector_ptr);

			/*	Initialisation of the pointer to the structure that contains 	*/
			/*	the connection informations.									*/
			neighbor_i_ptr = (OmsT_Rte_Connect_Info *) prg_vector_access (
				(PrgT_Vector *) neighbors_vector_ptr, neighbors_index);
			
			/*	Return the state of the ith neighbor of the collection.			*/
			neighbor_i_state_ptr = neighbor_i_ptr->connecting_node_info_ptr;
	
			nbr_i_in_graph = OPC_FALSE;
			for (vertex_vector_index = 0; vertex_vector_index < num_vertex; 
				 vertex_vector_index++)
				{
				/*	Give a pointer to the jth vertex of the graph.				*/
				vertex_j_in_graph_ptr = (PrgT_Graph_Vertex *) prg_vector_access (vertex_vector_ptr, 
				vertex_vector_index);
				
				/*	Return the state of the jth vertex of the graph.			*/
				vertex_j_state_ptr = (void*) prg_vertex_client_state_get (
				vertex_j_in_graph_ptr, state_vertex_id);
				
				
				/*	Compare the Objid of the jth vertex and of the ith neighbor.*/
				if (compare_vertices_state_proc (vertex_j_state_ptr,
					neighbor_i_state_ptr))
					{
					neighbor_i_vertex_ptr = vertex_j_in_graph_ptr;
					nbr_i_in_graph = OPC_TRUE;
					continue;
					}
				
				if ((compare_vertices_state_proc (vertex_j_state_ptr, 
					caller_state_ptr)) && (caller_in_graph == OPC_FALSE))
					{
					caller_vertex_ptr = vertex_j_in_graph_ptr;
					caller_in_graph = OPC_TRUE;
					}
				
				if ((nbr_i_in_graph == OPC_TRUE) && (caller_in_graph == OPC_TRUE))
					break;
				}
		   		
			/*	If the ith neighbor is not in the graph, it is added.			*/
			if (nbr_i_in_graph == OPC_FALSE)
				{
				neighbor_i_vertex_ptr = prg_graph_vertex_insert (rte_graph_ptr);
				prg_vertex_client_state_set (neighbor_i_vertex_ptr, 
					state_vertex_id, prg_mem_copy_create (neighbor_i_state_ptr, 
						vertex_state_size));
				num_vertex = prg_vector_size (vertex_vector_ptr);
				}				
				
			
			/*	If the caller is not in the graph, it is added.					*/
			if (caller_in_graph == OPC_FALSE)
				{
				caller_vertex_ptr = prg_graph_vertex_insert (rte_graph_ptr);
				prg_vertex_client_state_set (caller_vertex_ptr, state_vertex_id, 
					prg_mem_copy_create (caller_state_ptr, vertex_state_size));
				caller_in_graph = OPC_TRUE;
				num_vertex = prg_vector_size (vertex_vector_ptr);
				}
			
			/*	Add the edge between the caller and the ith neighbor.			*/
			/*	Check before that the link is not failed.						*/
			if (link_valid_proc (neighbor_i_ptr->connecting_link_info_ptr, 
				"condition") == OPC_TRUE)
				{
				edge_i_ptr = prg_graph_edge_insert (rte_graph_ptr, caller_vertex_ptr,
					neighbor_i_vertex_ptr, PrgC_Graph_Edge_Simplex);
				prg_edge_client_state_set (edge_i_ptr, state_edge_id,
					neighbor_i_ptr->connecting_link_info_ptr);
			
				/*	Set the weight of the edge.									*/
				edge_weight_set_proc (caller_state_ptr, neighbor_i_state_ptr, 
					neighbor_i_ptr->connecting_link_info_ptr, state_edge_id);
				}
			}
		}

	FOUT;
	}


OmsT_Rte_Route *
Oms_Rte_Network_Shortest_Path_Create (	void * 			src_state_ptr,
					   void * 							dst_state_ptr, 
					   PrgT_Graph * 					rte_graph_ptr,
					   PrgT_Graph_State_ID 				state_vertex_id, 
					   OmsT_Rte_Vertex_Compare_Proc 	compare_vertices_state_proc)
	{
	PrgT_Vector *			edges_vector_ptr;
	PrgT_Vector *			vertices_vector_ptr;
	PrgT_Vector *		  	vect_routes_ptr;
	PrgT_Graph_Vertex *		vertex_i_ptr;
	PrgT_Graph_Vertex *		src_vertex_ptr = OPC_NIL;
	PrgT_Graph_Vertex *		dst_vertex_ptr = OPC_NIL;
	int						num_vertex;
	int						vertex_index;
	int						vect_size;
	void *					vertex_i_state_ptr;
	OmsT_Rte_Route * 		route_ptr;
	Boolean					src_state_found = OPC_FALSE;
	Boolean					dst_state_found = OPC_FALSE;
	static Pmohandle		rte_pmh;
	static Boolean			initialize_flags = OPC_FALSE;
	
	/**	This function find for a given PVC the shortest path to the				**/
	/**	destination Node, and sets the cost of links of the network.			**/
	FIN(Oms_Rte_Network_Shortest_Path_Create (src_state_ptr,dst_state_ptr,
		rte_graph_ptr, state_vertex_id));
	
	if (initialize_flags == OPC_FALSE)
		{
		/* Allocate memory to store the flags	*/
		graph_flags_ptr = (OmsT_Rte_Flags*) op_prg_mem_alloc (sizeof (OmsT_Rte_Flags));
		graph_flags_ptr->path_creation_status = PrgC_Compcode_Failure;
		graph_flags_ptr->graph_init_already_done = OPC_FALSE;
		graph_flags_ptr->graph_recompute_flag = OPC_FALSE;
		
		/* Define a pooled memory for the route	*/
		rte_pmh = prg_pmo_define ("Oms Rte Route",
			sizeof (OmsT_Rte_Route), 1);
		
		initialize_flags = OPC_TRUE;
		}
	
	vertices_vector_ptr = prg_graph_vertex_all_get (rte_graph_ptr);
	num_vertex = prg_vector_size (vertices_vector_ptr);
	
	/* On change in network topology, eg. failure/recovery, the DJK graph 		*/
	/* needs to be recomputed. If the flag is set, then recompute the graph		*/
	if (graph_flags_ptr->graph_recompute_flag == OPC_TRUE)
		{
		prg_djk_graph_cache_disable (rte_graph_ptr);
		graph_flags_ptr->graph_init_already_done = OPC_FALSE;
		graph_flags_ptr->graph_recompute_flag = OPC_FALSE;
		}
	
	/*	Initialisation of the DJK tool with the Graph of the network,			*/
	/*	Memory allocation for the route, Runs Dijkstra's shortest path 			*/
	/*	algorithm and builds up a routing table at the source that includes		*/
	/*	next hops to all destinations in the graph.						 		*/
	if (graph_flags_ptr->graph_init_already_done == OPC_FALSE)
		{
		prg_djk_graph_init (rte_graph_ptr);
		prg_djk_graph_cache_enable (rte_graph_ptr);
		
		graph_flags_ptr->path_creation_status = prg_djk_all_sources_compute (rte_graph_ptr);
		
		graph_flags_ptr->graph_init_already_done = OPC_TRUE;
		}
	
	if (graph_flags_ptr->path_creation_status == PrgC_Compcode_Failure)
		{
		/* Impossible to compute the routes. Send a NIL vector. This error		*/
		/* will be handle by the caller of this function.						*/
		FRET (OPC_NIL);
		}
	
	/*	Catch pointers to the vertices that correspond to the src_state			*/
	/* and to the dst_state.													*/

	/*	Catch a vector containing all the vertices of the graph.				*/
	vertices_vector_ptr = prg_graph_vertex_all_get (rte_graph_ptr);
	
	/*	Get the number of vertices in the graph.								*/
	num_vertex = prg_vector_size (vertices_vector_ptr);
	
	/*	Find the vertices that correspond to the state values of the src and	*/
	/*	dst nodes.																*/
	for (src_state_found = OPC_FALSE, dst_state_found = OPC_FALSE, vertex_index = 0; vertex_index < num_vertex; vertex_index ++)
		{
		/*	Catch a pointer to the ith vertex.									*/
		vertex_i_ptr = (PrgT_Graph_Vertex *)prg_vector_access (vertices_vector_ptr,vertex_index);

		/*	Catch the state value of the ith vertex.								*/
		vertex_i_state_ptr =  prg_vertex_client_state_get (vertex_i_ptr, 
			state_vertex_id);
		
		if (!src_state_found && compare_vertices_state_proc (vertex_i_state_ptr, 
					src_state_ptr))
			{
			src_vertex_ptr = vertex_i_ptr;
			src_state_found = OPC_TRUE;
			}
		
		if (!dst_state_found && compare_vertices_state_proc (vertex_i_state_ptr, 
					dst_state_ptr))
			{
			dst_vertex_ptr = vertex_i_ptr;
			dst_state_found = OPC_TRUE;
			}
		
		if ((dst_state_found == OPC_TRUE) && (src_state_found == OPC_TRUE))
			{
			break;
			}
		}
		
	if (!dst_state_found || !src_state_found)
		FRET (OPC_NIL);
	
	route_ptr = (OmsT_Rte_Route *) op_prg_pmo_alloc (rte_pmh); 
	
	/* Get the vector of routes (it is supposed to contain only one element.	*/
	vect_routes_ptr = prg_djk_path_get_options (src_vertex_ptr, 
		dst_vertex_ptr, PRGC_DJK_PATH_GET_OPT_FIRST_FOUND);
	
	/* Check if the vector containing all the routes is not empty.				*/
	vect_size = prg_vector_size (vect_routes_ptr);
	
	if (vect_size == 0)
		FRET (OPC_NIL);
	
	/*	Initialisation of the route between src and dst vertices.				*/
	edges_vector_ptr = (PrgT_Vector *) prg_vector_access (vect_routes_ptr, 0);
	
	route_ptr->edges_vector_ptr = edges_vector_ptr;
	route_ptr->next_edge_index 	= 0;
	
	FRET (route_ptr);
	}


OmsT_Rte_Route *
Oms_Rte_Route_Copy (OmsT_Rte_Route *original_route_ptr, int size_route)
	{
	OmsT_Rte_Route *					copied_route_ptr;
	
	/**	Copy an OmsT_Rte_Route element	**/
	FIN (Oms_Rte_Route_Copy (original_route_ptr, size_route));
	
	copied_route_ptr = (OmsT_Rte_Route *) op_prg_mem_alloc (size_route);
	copied_route_ptr->edges_vector_ptr = prg_vector_copy (original_route_ptr->edges_vector_ptr);
	copied_route_ptr->next_edge_index = original_route_ptr->next_edge_index;
	
	FRET (copied_route_ptr);
	}


void
Oms_Rte_Route_Free (OmsT_Rte_Route * route_ptr)
	{
	/**	Destroy an OmsT_Rte_Route element	**/
	FIN (Oms_Rte_Route_Free (route_ptr));
	prg_vector_destroy (route_ptr->edges_vector_ptr, PRGC_FALSE);
	op_prg_mem_free (route_ptr);
	FOUT;
	}

void
Oms_Rte_Graph_Recompute_Set (void)
	{
	/** Sets the flag to recompute the DJK graph	**/
	/** on the next route calculation				**/
	FIN (Oms_Rte_Graph_Recompute_Set ());
	
	/* Set the flag to recompute the DJK graph	*/
	graph_flags_ptr->graph_recompute_flag = OPC_TRUE;
	
	FOUT;
	}
