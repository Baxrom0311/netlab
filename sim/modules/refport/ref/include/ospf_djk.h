/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/ospf_djk.h (3609 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/* ospf_djk.h: 										*/
/* Data type definitions and function prototypes 	*/
/* for the Dijkstra support package for OSPF.		*/

/****************************************/
/*      Copyright (c) 1986-2008       	*/
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250       */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

#ifndef	_OSPF_DJK_H_INCL_
#define	_OSPF_DJK_H_INCL_

#include <opnet.h>
#include <prg_graph.h>
#include <prg_djk.h>

#include <ip_addr_v4.h>

#include <ospf_defs.h>
#include <ospf_lsa.h>

EXTERN_C_BEGIN

/***** Constants			*****/
#define OSPFC_DJK_AREA_STATE		0


/***** Data Structures		*****/
/* OspfT_Djk_Node_Type: Enum to define the type of node	*/
/* represented by a vertex in the Dijkstra graph.		*/
typedef enum OspfT_Djk_Node_Type
	{
	OspfC_Djk_Node_Router = 1,
	OspfC_Djk_Node_Transit_Net,
	OspfC_Djk_Node_Stub_Net,
	OspfC_Djk_Node_All
	} OspfT_Djk_Node_Type;

/* OspfT_Djk_Node: Data structure describing a node		*/
/* in the Dijkstra graph representing the area topology	*/
typedef struct OspfT_Djk_Node
	{
	OspfT_Djk_Node_Type			node_type;
	void *						state_ptr;
	} OspfT_Djk_Node;

/* OspfT_Graph: Data strucutre representing a Dijkstra	*/
/* grpah. The hash table is included to locate vertices	*/
/* efficiently. The hash key is constructed from the	*/
/* vertex type and the router id.						*/
typedef struct OspfT_Graph
	{
	OspfT_Version			ospf_version;
	PrgT_Graph*				prg_graph_ptr;
	PrgT_Bin_Hash_Table*	hash_table_ptr;
	} OspfT_Graph;

/***** Function Prototypes	*****/
void							ospf_djk_pkg_init (void);

OspfT_Djk_Node *				ospf_djk_node_create (OspfT_Djk_Node_Type node_type, \
									void* state_ptr);
PrgT_Graph_Vertex *				ospf_djk_graph_vertex_create (OspfT_Graph* graph_ptr, \
									OspfT_Lsa *lsa_ptr, OspfT_Djk_Node_Type node_type);

void							ospf_djk_node_destroy (OspfT_Djk_Node *node_ptr, Boolean destroy_state);
PrgT_Compcode					ospf_djk_graph_destroy_proc (void *elem_ptr, PrgT_Graph_Element_Type elem_type);
 
Boolean							ospf_djk_graph_vertices_equal (PrgT_Graph_Vertex* vertex_a_ptr,
									PrgT_Graph_Vertex* vertex_b_ptr);

OspfT_Graph						ospf_djk_area_graph_build (OspfT_Area *area_ptr);
void							ospf_djk_graph_edges_add (OspfT_Graph* graph, OspfT_Area* area_ptr);
void							ospf_djk_graph_router_edges_add (OspfT_Graph* graph, \
									PrgT_Graph_Vertex *router_vertex_ptr, OspfT_Lsa *router_lsa_ptr);
void							ospf_djk_graph_network_edges_add (OspfT_Graph * graph_ptr, \
									PrgT_Graph_Vertex *network_vertex_ptr, OspfT_Lsa *network_lsa_ptr);
void							ospf_djk_graph_edge_weights_set (OspfT_Graph *area_graph);
void							ospf_djk_graph_setup_for_djk (OspfT_Graph *area_graph_ptr);

OspfT_Djk_Node *				ospf_djk_vertex_node_get (PrgT_Graph_Vertex *vertex_ptr);
OspfT_Lsa_Router_Links_Info *	ospf_djk_edge_router_link_get (PrgT_Graph_Edge *edge_ptr);

PrgT_Graph_Vertex *				ospf_djk_graph_vertex_lookup (OspfT_Graph *graph_ptr, 
									OspfT_Djk_Node_Type node_type, IpT_Address dest_id);
List *							ospf_djk_graph_vertex_list_get (PrgT_Graph *graph_ptr, \
									OspfT_Djk_Node_Type node_type);

PrgT_Djk_Consider_Result		ospf_djk_shorter_path_consider_proc (PrgT_Graph_Vertex *from_vertex_ptr,
									PrgT_Graph_Vertex *to_vertex_ptr, PrgT_Graph_Edge *edge_ptr, 
									double old_val, double new_val, void * client_state_ptr);

void *							ospf_djk_graph_copy_proc (void* elem_ptr, PrgT_Graph_Element_Type elem_type);


EXTERN_C_END

#endif
