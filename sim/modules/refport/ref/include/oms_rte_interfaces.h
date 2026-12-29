/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/oms_rte_interfaces.h (3899 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of frms_mgmt_v2, frms_traf_gen, taken in by the bulk import (sim/tools/opnet/bulk_import.py).
 */
/**				oms_rte_interfaces.h 					**/
/**	File that defines data structures and constants 	**/
/**	used in the routing in a graph suite examples.		**/


/****************************************/
/*      Copyright (c) 1986-2008       	*/
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250		*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/* Protect against multiple includes.   */
#ifndef	_OMS_RTE_INTERFACES_H_INCLUDED_
#define _OMS_RTE_INTERFACES_H_INCLUDED_

/*	Include header file to use math library functions	*/
/*	used in the model.									*/

#include 	<oms_gw.h>
#include 	<prg_graph.h>
#include 	<prg_djk.h>

#if defined (__cplusplus)
extern "C" {
#endif

/*	Data structure that contains the information concerning	*/
/*	neighbors.												*/
typedef struct
	{
	void*	connecting_node_info_ptr; 	/*	contains the state of the neighbor	*/
	void*	connecting_link_info_ptr; 	/*	contains the state of the link 		*/
										/*	beween the caller and its neighbor.	*/
	} OmsT_Rte_Connect_Info;

/*	Data structure that contains the route between 2 nodes.	*/
typedef struct
	{
	PrgT_Vector	*			edges_vector_ptr;	/*	Contains the path from the	*/ 
												/*	source to the destination.	*/
	int						next_edge_index;	/*	Gives the index of the next	*/ 
												/*	edge in the edges vector.	*/
	} OmsT_Rte_Route;

typedef struct
	{
	PrgT_Compcode	path_creation_status;		/* Flag to indicate that a valid graph has been computed	*/
	Boolean			graph_init_already_done;	/* Flag to indicate that the graph initialization has been done	*/
	Boolean			graph_recompute_flag;		/* Flag to indicate to recompute the DJK graph	*/
	} OmsT_Rte_Flags;


/* ---- (SECTION_DT) DATA TYPES ---- 						*/

typedef Boolean (*OmsT_Rte_Vertex_Compare_Proc) 	(void * state_a_ptr, 
	void * state_b_ptr);

typedef void	(*OmsT_Rte_Set_Vertex_State_Proc)	(PrgT_Graph_Vertex* vertex_ptr,
	void * objptr);

typedef void	(*OmsT_Rte_Set_Edge_State_Proc)		(PrgT_Graph_Edge* edge_ptr,
	void * objptr);

typedef void	(*OmsT_Rte_Weight_Set_Proc)			(void * src_state_ptr, 
	void * dst_state_ptr, void * link_state_ptr, PrgT_Graph_State_ID state_edge_id);

typedef Boolean (*OmsT_Rte_Link_Valid_Proc)			(void* link_info_ptr, 
	char* link_attribute);

/* ---- Procedures declarations ---- 					*/
DLLEXPORT void	Oms_Rte_Network_Topology_Create (void* 	caller_state_ptr,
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
						int									vertex_state_size);


OmsT_Rte_Route * 		Oms_Rte_Network_Shortest_Path_Create (void* src_state_ptr,
						void * 							dst_state_ptr, 
						PrgT_Graph * 					rte_graph_ptr,
						PrgT_Graph_State_ID 			state_vertex_id, 
						OmsT_Rte_Vertex_Compare_Proc 	compare_vertices_state_proc);
	
OmsT_Rte_Route *		Oms_Rte_Route_Copy 	(OmsT_Rte_Route * original_route_ptr, 
											 int 			  size_route);

void					Oms_Rte_Route_Free 	(OmsT_Rte_Route * route_ptr);

void					Oms_Rte_Graph_Recompute_Set (void);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. 	*/
#endif /* _OMS_RTE_INTERFACES_H_INCLUDED_ */

