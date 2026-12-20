/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/cspf_defs.h (2765 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/* Data type definitions and constants for 	*/
/* Constrained SPF routing table package.   */


/****************************************/
/*      Copyright (c) 1986-2008       	*/
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)        */
/*   3400 International Drive,  N.W.    */
/*       Washington, D.C., U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/* Prevent multiple includes. */
#ifndef		HEADER_FILE_cspf_rte_table_h
#define		HEADER_FILE_cspf_rte_table_h

#include <opnet.h>
#include <prg_graph.h>
#include <prg_vector.h>
#include <ip_addr_v4.h>

#include <ospf_defs.h>
#include <ospf_lsa.h>

/* MPLS Layer-2 Support	*/
/* OSPF and CSPF will use same graph.	*/
#include <ospf_djk.h>

#if defined (__cplusplus)
extern "C" {
#endif

/***** CONSTANTS	*****/
#define CSPFC_GRAPH_STATE		0


/***** Constrained SPF related data types *****/
typedef enum
	{
	CspfC_Resource_Type_Bandwidth = 1,
	CspfC_Resource_Type_Delay,
	CspfC_Resource_Type_Hop_Count,
	CspfC_Resource_Type_RC_Include_Any,
	CspfC_Resource_Type_RC_Include_All,
	CspfC_Resource_Type_RC_Exclude
	} CspfT_Resource_Type;

typedef struct
	{
	CspfT_Resource_Type			resource_type;
	double						resource_value;
	} CspfT_Constraint_Info;

/* Types of CSPF Metric		*/
typedef enum 
	{
	CspfC_Metric_Cost,
	CspfC_Metric_Delay
	} CspfT_Metric;

/* MPLS Layer-2 Support	*/
/* CSPF graph state will include the area also.	*/
/* The area is needed for next hop lookups		*/
/* after the CSPF route is computed.			*/
/*
typedef struct
	{
	PrgT_Graph*  delay_graph_ptr;
	OspfT_Area*  area_ptr;
	} CspfT_Cost_Graph_State;
*/

/***** Procedure Declarations. *****/
PrgT_Vector*				cspf_rte_compute (PrgT_Graph* cspf_graph_ptr, IpT_Address src_address, IpT_Address dest_address, ...);
PrgT_Graph_Vertex*			cspf_lsa_djk_vertex_create (PrgT_Graph* ospf_graph_ptr, OspfT_Lsa* lsa_ptr, OspfT_Djk_Node_Type);
void						cspf_lsa_djk_edge_create (PrgT_Graph* ospf_graph_ptr, OspfT_Lsa* lsa_ptr, 
														Boolean set_weight, CspfT_Metric metric);
void						cspf_lsa_replace (OspfT_Area* area_ptr, OspfT_Lsa* old_lsa_ptr, 
											  OspfT_Lsa* new_lsa_ptr);
PrgT_Graph_Vertex* 			cspf_lsa_djk_vertex_lookup (PrgT_Graph* ospf_graph_ptr, 
														IpT_Address link_state_id);
void						cspf_rte_table_djk_routes_print (PrgT_Graph* ospf_graph_ptr, 
														PrgT_Graph_Vertex* root_vertex_ptr);


/* MPLS Layer-2 Support	*/
void 						cspf_djk_graphs_build (OspfT_Router* router_ptr);
Compcode					cspf_rc_constraint_conformance_check (int intf_rc, int lsp_incl_rc, int lsp_excl_rc);

/*
CspfT_Cost_Graph_State*		cspf_cost_graph_state_create (void);
*/
#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif

