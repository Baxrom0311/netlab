/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/frms_topo_interfaces.h (3915 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of frms_mgmt_v2, taken in by the bulk import (sim/tools/opnet/bulk_import.py).
 */
/**				frms_topo_interfaces.h 					**/
/**	File that defines data structures and constants 	**/
/**	used in the frame relay topology creation suite 	**/
/**	examples.											**/


/****************************************/
/*      Copyright (c) 1986-2008       	*/
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250		*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef	_FRMS_TOPO_INTERFACES_H_INCLUDED_
#define _FRMS_TOPO_INTERFACES_H_INCLUDED_

/*	Include header file to use math library functions	*/
/*	used in the model.									*/
#include    <math.h>
#include	"oms_pipeline.h"
#include	"oms_data_def_ds_defs.h"
#include	"ip_addr_v4.h"
#include 	"ip_support.h"

#include 	"ip_rte_support.h"
#include	<prg_graph.h>
/*#include 	<p_topo_cover.h>*/
#include 	<prg_djk.h>
#include 	<oms_rte_interfaces.h>
#include	<frms_interfaces_v2.h>
#if defined (__cplusplus)
extern "C" {
#endif


/* Procedure declarations.								*/

void				frms_topo_network_shortest_path_create 	(FrT_PVC_Link_Desc* link_ptr);
void				frms_topo_network_topology_create 		(Objid src_objid);

void				frms_topo_neighbor_query 				(void * collection_state_ptr, void * objptr, List * neighbor_listptr);
void				frms_topo_neighbor_proc_useful_query 	(void * collection_state_ptr, void * objptr, Boolean * useful_status_ptr);
void				frms_topo_adding_neighbor_handler 		(void * collection_state_ptr, void * objptr);
void				frms_topo_through_neighbor_query			(void * collection_state_ptr, void * objptr, Boolean * through_status_ptr);
void				frms_topo_dealloc_neighbor_handler 		(void * objptr);
Boolean				frms_topo_compare_vertices_state_proc 	(void * state_a_ptr, void * state_b_ptr);
void				frms_topo_edge_weight_set_proc 			(void * src_state_ptr, void * dst_state_ptr, void * link_state_ptr, PrgT_Graph_State_ID state_edge_id);

void *				frms_topo_vertex_copy_proc 				(void * elem_ptr, PrgT_Graph_Element_Type elem_type);
PrgT_Compcode		frms_topo_vertex_destroy_proc 			(void * elem_ptr, PrgT_Graph_Element_Type elem_type);
void *				frms_topo_edge_copy_proc 				(void * elem_ptr, PrgT_Graph_Element_Type elem_type);
PrgT_Compcode		frms_topo_edge_destroy_proc 				(void * elem_ptr, PrgT_Graph_Element_Type elem_type);

void *				frms_topo_connection_info_copy_proc 		(void *elem_ptr);
PrgT_Compcode		frms_topo_connection_info_destroy_proc 	(void *elem_ptr);
Boolean 			frms_topo_link_valid_proc 				(void* link_info_ptr, char* link_attribute);

void				frms_topo_network_graph_print 			(void);
void				frms_topo_pvc_rte_create 				(List* pvc_lptr);
void				frms_topo_catch_processor_objid 			(Objid mod_objid, Objid* proc_objid_ptr);
Objid				frms_topo_prev_link_id_get 				(OmsT_Rte_Route * graph_route_ptr);
void				frms_topo_route_print					(OmsT_Rte_Route * route_ptr);
void				frms_topo_pvc_print 						(List*  pvc_lptr);
	
void				frms_topo_pk_graph_route_set 			(Packet * admin_pkptr, OmsT_Rte_Route * route);  	
Boolean				frms_topo_check_edge_vector_index 		(OmsT_Rte_Route * route, Objid link_objid);	
Objid				frms_topo_next_link_id_get 				(OmsT_Rte_Route * route);							

void				frms_topo_add_edge 						(Objid src_objid, Objid dst_objid);
void    			frms_create_virtual_links	 			();

Objid				frms_topo_catch_child_proc_id 			(Objid node_objid);


PrgT_Djk_Consider_Result frms_topo_consider_proc 			(PrgT_Graph_Vertex *vertex_from_ptr,
														PrgT_Graph_Vertex *vertex_to_ptr, PrgT_Graph_Edge *edge_ptr, double old_val,
														double new_val, void *client_state_ptr);
	
Objid				frms_topo_dest_node_id_get 				(OmsT_Rte_Route * route);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif /* _FRMS_TOPO_INTERFACES_H_INCLUDED_ */
