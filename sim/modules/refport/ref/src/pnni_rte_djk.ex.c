/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/pnni/pnni_rte_djk.ex.c (40000 bytes, 1105 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/** Djk Package: Procedures implementing Dijkstra's shortest path search algorithm. **/

/****************************************/
/*      Copyright (c) 1987-2008         */
/*      by OPNET Technologies, Inc.     */
/*      (A Delaware Corporation)        */
/*  7255 Woodmont Av., Suite 250       */
/*     Bethesda, MD 20814, U.S.A.       */
/*          All Rights Reserved.        */
/****************************************/

#define PNNIC_EXPORT DLLEXPORT

#include <opnet.h>
#include <oms_pr.h>
#include <string.h>
#include <ams_atm_address_support.h>
#include <pnni.h>
#include <pnni_nbr_fsm.h>
#include <pnni_rte_ptypes.h>
#include <pnni_tdb_ptypes.h>
#include <pnni_rte_dtypes.h>

/* ODB Macro */
#define	LTRACE_DJK	op_prg_odb_ltrace_active ("djk")

static void                         pnni_rte_djk_node_print (PnniT_Djk_TDB_Record *, int);
/* static void                         pnni_rte_djk_node_hop_list_print (PrgT_String_Hash_Table*, int);*/
static PnniT_Djk_TDB_Record *   	pnni_rte_djk_node_lookup (List *, PnniT_Djk_TDB_Record *);
static PnniT_Link_IG *              pnni_rte_djk_connect_lookup (List *, PnniT_Djk_TDB_Record *);
static PnniT_Djk_TDB_Record *  		pnni_rte_djk_node_search (List * cand_list, int options, int metric);
static PnniT_Djk_Vertex*			pnni_rte_djk_vertex_add_to_spt (PnniT_Djk_TDB_Record*,PnniT_Djk_TDB_Record*, 
											int, int);		
static PnniT_Djk_Edge*              pnni_rte_djk_edge_create (PnniT_Link_IG*, int, Boolean, PnniT_Vertex_Data*, 
											PnniT_Djk_Vertex*, int, int, AmsT_Traf_Parms*, AmsT_QoS_Parms*);
static Compcode						pnni_rte_djk_ancestor_check_an_pnni (char*, char*, PrgT_String_Hash_Table*);


PNNIC_EXPORT void
pnni_rte_djk_shortest_paths_calc (PnniT_Djk_TDB_Record *root_node_ptr, int qos_class, int metric, 
											AmsT_Traf_Parms* traf_params_ptr, AmsT_QoS_Parms* qos_params_ptr)
	{
	List*					candidate_list_ptr = OPC_NIL;
	char*					root_node_id_str = OPC_NIL;
	char*					root_pg_id_str = OPC_NIL;
	PnniT_Djk_Vertex*		root_node_vertex_ptr = OPC_NIL;
	
	/** Takes as input a list of DjkT_Node.  The client of this procedure creates **/
	/** this list, which represents a graph whose edges are bidirectional.  By    **/
	/** default, this function requires bidirectional edges between two nodes in  **/
	/** order to consider a path for inclusion.  For example, for a path to exist **/
	/** from A to B, a path must exist from B to A.  The representation of the    **/
	/** graph does not enforce this, and this behavior may be changed in the      **/
	/** future.  The input list is modified to contain a hop list of nodes for    **/
	/** each node, as well as the total cost of the path.  All paths are          **/
	/** calculated for the list of nodes given, with root_node_ptr as the         **/
	/** start of all paths.                                                       **/

	/** Note that the options argument exists for further expansion.  Currently   **/
	/** no options are defined.                                                   **/

	FIN (pnni_rte_djk_shortest_paths_calc (root_node_ptr, qos_class, metric));
	
	if (LTRACE_DJK)
		op_prg_odb_print_major ("Creating a new shortest-path tree", OPC_NIL);

	/* Create a candidate list and a shortest path list, and pass it to  */	
	/* an auxillary function.  The candidate list is initially empty and */
	/* the shortest path list contains only the root node.               */
	candidate_list_ptr = op_prg_list_create ();
	

	if (root_node_ptr->shortest_path_tree_htable_array [qos_class][metric] != OPC_NIL)		
		{
		/* If a SPT already exists for requested combination of qos and metric, destroy	*/
		/* the contents (edges and vertices) of SPT and SPT itself.						*/
		pnni_rte_djk_spt_destroy (root_node_ptr->shortest_path_tree_htable_array [qos_class][metric]);
		}
	
	/* Allocate fresh memory for SPT */
	root_node_ptr->shortest_path_tree_htable_array [qos_class][metric] 
								= (PrgT_String_Hash_Table*) prg_string_hash_table_create (10, MAX_ID_LEN);		
		
	
	/* Get the node id string of root node which is the "key" to its entry in the SPT hash table */
	root_node_id_str = root_node_ptr->nodal_ig_ptr->vertex_data_ptr->pnni_node_id_str;
	
	root_node_ptr->root_distance [PNNIC_METRIC_AW]  = 0.0;
	root_node_ptr->root_distance [PNNIC_METRIC_CTD] = 0.0;
	root_node_ptr->root_distance [PNNIC_METRIC_CDV] = 0.0;

	/* Add this node as a vertex to the shortest path tree of the root node. 		*/
	/* Reference to the vertex added to SPT is used to store in edges as back ptrs.	*/
	root_node_vertex_ptr = pnni_rte_djk_vertex_add_to_spt (root_node_ptr, root_node_ptr, qos_class, metric); 

	
	/* Print trace information. */
	if (op_prg_odb_ltrace_active ("djk"))
		{
		printf ("\n\n");
		op_prg_odb_print_major (
			"*** Computing SHORTEST PATH TREE for the following ROOT node. ***",
			OPC_NIL, OPC_NIL, OPC_NIL);
		printf ("Service Category is %d; Topology Metric is %d\n", qos_class, metric);
		pnni_rte_djk_node_print (root_node_ptr, metric); 
		}	

	root_pg_id_str = root_node_vertex_ptr->vertex_data_ptr->pnni_pg_id_str;
	
	/* Compute the shortest path tree for a given node optimized on a given metric supporting qos_class */
	pnni_rte_djk_path_list_calc (candidate_list_ptr, root_node_ptr, root_node_ptr, root_node_vertex_ptr, 
								 qos_class, metric, root_pg_id_str, traf_params_ptr, qos_params_ptr);
	
	/* Print out the SPT if DTL trace is enabled */
	/* pnni_rte_djk_node_hop_list_print (root_node_ptr->shortest_path_tree_htable_array [qos_class][metric], metric); */

	/* Remove the elements from the candidate list and the shortest path */
	/* list, and free the elements and descriptors.						 */
	while (op_prg_list_size (candidate_list_ptr) > 0)
			op_prg_list_remove (candidate_list_ptr, OPC_LISTPOS_HEAD);

	op_prg_mem_free (candidate_list_ptr);
		

	FOUT;
	}



PNNIC_EXPORT void
pnni_rte_djk_path_list_calc (List *candidate_list_ptr, PnniT_Djk_TDB_Record *root_node_ptr, 
							PnniT_Djk_TDB_Record *current_node_ptr,  PnniT_Djk_Vertex* bnode_vertex_ptr,
							int qos_class, int metric, char* root_pg_id_str,
							AmsT_Traf_Parms* traf_params_ptr, AmsT_QoS_Parms* qos_params_ptr)
	{	
	int						num_connects = 0, connect_index = 0;
	List *					connect_list_ptr = OPC_NIL;
	PnniT_Djk_TDB_Record *	cand_node_ptr = OPC_NIL;
	PnniT_Djk_TDB_Record *	best_cand_node_ptr = OPC_NIL;
	PnniT_Djk_TDB*			root_tdb_ptr = OPC_NIL;
	PnniT_Djk_TDB*			nbr_tdb_ptr = OPC_NIL;
	PnniT_Link_IG *			connect_ptr = OPC_NIL;
	PnniT_Link_IG *			back_connect_ptr = OPC_NIL;
	
	double					root_distance [PNNIC_METRIC_COUNT];
	PnniT_Djk_TDB_Record * 	connect_node_ptr = OPC_NIL;
	PnniT_Djk_Edge*			pnni_djk_edge_ptr = OPC_NIL;
	PnniT_Link_IG*			link_ptr = OPC_NIL;
	PnniT_Djk_Vertex*		vertex_ptr = OPC_NIL;
	
	Boolean					nbr_is_complex = OPC_FALSE;
	char*					connect_node_id_str = OPC_NIL;
	char*					nbr_node_id_str = OPC_NIL;
	int						i, count, size;
	AmsT_Rte_Protocol 		rte_protocol = pnni_rte_routing_protocol_get ();
	PrgT_String_Hash_Table*	global_tdb_hash_table_ptr = pnni_rte_support_tdb_htable_get ();

	/** Auxillary procedure to calculate the path list.  The algorithm implemented **/
	/** is described in section 16.1 of RFC 1583.  This procedure is called        **/
	/** recursively, and calculates the path and distance for current_node_ptr.    **/
	FIN (pnni_rte_djk_path_list_calc (<args>));

	/* Print trace information. */
	if (op_prg_odb_ltrace_active ("djk"))
		{
		printf ("--------------------------------------------------------------------\n");
		printf ("*** Processing the following vertex from the shortest path list. ***\n");
		pnni_rte_djk_node_print (current_node_ptr, metric);
		}

	/* Create a reference to the list of connection (link)		*/
	/* objects that correspond to the outgoing "edges" of this	*/
	/* vertex.													*/
	connect_list_ptr = op_prg_list_create ();
	size = op_prg_list_size (current_node_ptr->horz_link_info_lptr);
	for (count = 0; count < size; count++)
		{
		link_ptr = (PnniT_Link_IG*) op_prg_list_access (current_node_ptr->horz_link_info_lptr, count);
		op_prg_list_insert (connect_list_ptr, link_ptr, OPC_LISTPOS_TAIL);
		}
	
	for (i = 0; i < op_prg_list_size (current_node_ptr->uplink_info_lptr); i++)
		{
		link_ptr = (PnniT_Link_IG*) op_prg_list_access (current_node_ptr->uplink_info_lptr, i);
		op_prg_list_insert (connect_list_ptr, link_ptr, OPC_LISTPOS_TAIL);
		}
	
	/* Initialize a place holder with the number of "edges" of this vertex.				*/
	num_connects = op_prg_list_size (connect_list_ptr);
	
	if (rte_protocol == AmsC_Rte_Protocol_Exp_PNNI)
		{
		/* Get a reference to the DJK TDB */
		root_tdb_ptr = pnni_gbl_support_djk_tdb_get();
		}

	/* Take the current node and loop through all the links to transit nodes (nodes with*/
	/* more than one connection).  Stub nodes will be handled in a later phase.         */	
	for (connect_index = 0; connect_index < num_connects; connect_index++)
		{	
		/* Get current connection. */
		connect_ptr = (PnniT_Link_IG *) op_prg_list_access (connect_list_ptr, connect_index);

		/* Do not consider a path through a disabled link */
		if (connect_ptr->edge_data_ptr->link_condition == PnniC_Link_Condition_Down)
			continue;
		
		/* If the specified service category is not supported, proceed to next link 	*/
		if (pnni_rte_djk_supported_category_check (connect_ptr->outgoing_raig_lptr, qos_class) == OPC_COMPCODE_FAILURE)
			continue;			
		
		if ((connect_ptr->edge_data_ptr->link_type == PnniC_Up_Link) || 
			(connect_ptr->edge_data_ptr->link_type == PnniC_Induced_Up_Link))
			{
			/* Being an uplink or induced uplink, it should have supported parameters 	*/
			/* in the incoming direction as well.										*/
			if (connect_ptr->incoming_raig_lptr == OPC_NIL)
				continue;

			/* If the specified service category is not supported, proceed to next link */
			if (pnni_rte_djk_supported_category_check (connect_ptr->incoming_raig_lptr, qos_class) == OPC_COMPCODE_FAILURE)
				continue;			
			}
		
		if (rte_protocol == AmsC_Rte_Protocol_Exp_PNNI)
			{
			/* Create a reference to the DjkT_Node object that is				*/
			/* the vertex at the other end of this "edge".						*/
			connect_node_ptr = (PnniT_Djk_TDB_Record*) prg_string_hash_table_item_get (root_tdb_ptr->nodal_info_htable_ptr, 
																						connect_ptr->nbr_node_id_str_ptr);
			}
		else
			{
			/* Get a reference to the TDB of the nbr node and then the record 	*/
			nbr_tdb_ptr = (PnniT_Djk_TDB*) prg_string_hash_table_item_get (global_tdb_hash_table_ptr, 
																				connect_ptr->nbr_pg_id_str_ptr);
		
			connect_node_ptr = (PnniT_Djk_TDB_Record*) prg_string_hash_table_item_get (nbr_tdb_ptr->nodal_info_htable_ptr, 
																						connect_ptr->nbr_node_id_str_ptr);
			}
		
		/* If we found a stub node, or none at all, continue on. */
		if ((connect_node_ptr == OPC_NIL))
			continue;
		
		/* Do not consider a path thru a disabled node */
		if (connect_node_ptr->nodal_ig_ptr->vertex_data_ptr->node_condition == PnniC_Node_Inactive)
			continue;
		
		/* Do not consider a path through a restricted transit node */
		if (connect_node_ptr->nodal_ig_ptr->restricted_transit)
			continue;

		/* Add check for restricted branching here for pt-to-multipoint connections */
			
		/* We found a transit node.  First check to see if	*/
		/* it's already in the shortest path list.			*/
		connect_node_id_str = connect_node_ptr->nodal_ig_ptr->vertex_data_ptr->pnni_node_id_str;
		
		if (prg_string_hash_table_item_get (root_node_ptr->shortest_path_tree_htable_array [qos_class][metric],
														connect_node_id_str) != OPC_NIL)
			continue;

		if (connect_ptr->edge_data_ptr->link_type == PnniC_Lgn_Horz_Link)
			{
			/* Do not consider an ancestor of the root node as a negihbor node.	*/
			/* It will lead to routing loops.									*/
			if (rte_protocol == AmsC_Rte_Protocol_Exp_PNNI)
				{
				if (pnni_rte_djk_ancestor_check (connect_node_id_str, 
					root_node_ptr->nodal_ig_ptr->vertex_data_ptr->pnni_node_id_str, root_tdb_ptr) == OPC_COMPCODE_SUCCESS)
					continue;
				}
			else
				{
				if (pnni_rte_djk_ancestor_check_an_pnni (connect_node_id_str, root_pg_id_str, 
					global_tdb_hash_table_ptr) == OPC_COMPCODE_SUCCESS)
					continue;
				}
			}
		

		/* Check for backward link if this is not a uplink 			*/
		if ((connect_ptr->edge_data_ptr->link_type == PnniC_Horz_Link) || 
			(connect_ptr->edge_data_ptr->link_type == PnniC_Lgn_Horz_Link))	
			{
			/* Make sure this (neighbor) vertex has an edge			*/
			/* back to the vertex that we are currently processing.	*/
			back_connect_ptr = pnni_rte_djk_connect_lookup (connect_node_ptr->horz_link_info_lptr, current_node_ptr);
			
			/* Proceed to next link if the back connect is NIL 		*/
			if (back_connect_ptr == OPC_NIL)
				continue;
			}
		
		nbr_is_complex = connect_node_ptr->nodal_ig_ptr->vertex_data_ptr->complex_node;	
		
		if (connect_node_ptr->nodal_ig_ptr->vertex_data_ptr->complex_node)
			nbr_is_complex = OPC_TRUE;
		else
			nbr_is_complex = OPC_FALSE;
		
		/* Create a edge in the path with all supported parameters and neighbor information */			
		pnni_djk_edge_ptr = pnni_rte_djk_edge_create (connect_ptr, connect_ptr->edge_data_ptr->local_port_id, nbr_is_complex,
													  connect_node_ptr->nodal_ig_ptr->vertex_data_ptr, bnode_vertex_ptr,
													  qos_class, metric, traf_params_ptr, qos_params_ptr);			

		/* Edge maynot be created if the link does not support the incoming call's traffic parameters */
		if (pnni_djk_edge_ptr == OPC_NIL)
			continue;
		
		
		/* It's not yet in the shortest path list, and there's a bidirectional	*/
		/* connection.  Calculate the cost back to the vertex being processed.	*/
		/* Note that the vertex being processed need not be the router that is	*/
		/* computing the route table - since the shortest path tree computation	*/
		/* is implemented recursively.											*/
		
		/* Costs will be accumulated for all metrics. This SPT will be optimized*/
		/* for the specified metric. However, QoS post processing will be done 	*/
		/* to find if this SPT meets other constraints.							*/
		if (rte_protocol == AmsC_Rte_Protocol_Exp_PNNI)
			{
			root_distance [PNNIC_METRIC_AW]		= current_node_ptr->root_distance [PNNIC_METRIC_AW] + 
														(double) pnni_djk_edge_ptr->ra_ig [qos_class][0]->admin_wt;
			}
		else
			{
			root_distance [PNNIC_METRIC_AW]		= current_node_ptr->root_distance [PNNIC_METRIC_AW] + 
														(double) connect_ptr->admin_wt_array [qos_class];
			}
		
		/* Accumulate the cost of path for CTD metric */
		root_distance [PNNIC_METRIC_CTD] 	= current_node_ptr->root_distance [PNNIC_METRIC_CTD] + 
												(double) pnni_djk_edge_ptr->ra_ig [qos_class][0]->cell_transfer_delay;

		/* Accumulate the cost of path for CDV metric */
		root_distance [PNNIC_METRIC_CDV] 	= current_node_ptr->root_distance [PNNIC_METRIC_CDV] + 
												(double) pnni_djk_edge_ptr->ra_ig [qos_class][0]->cell_delay_variation;
		
		/* Add the cost of the node if the neighbor is a complex node */
		if (nbr_is_complex)
			{
			root_distance [PNNIC_METRIC_AW]	 += connect_node_ptr->nodal_ig_ptr->vertex_data_ptr->ra_ig [qos_class]->admin_wt; 
			root_distance [PNNIC_METRIC_CTD] += connect_node_ptr->nodal_ig_ptr->vertex_data_ptr->ra_ig [qos_class]->cell_transfer_delay;
			root_distance [PNNIC_METRIC_CDV] += connect_node_ptr->nodal_ig_ptr->vertex_data_ptr->ra_ig [qos_class]->cell_delay_variation;
			}
		
		/* First see if the vertex is in the candidate list.	*/
		cand_node_ptr = pnni_rte_djk_node_lookup (candidate_list_ptr, connect_node_ptr); 

		if (cand_node_ptr == OPC_NIL)
			{
			/* Node does not exist, so modify the total cost.	*/
			connect_node_ptr->root_distance [PNNIC_METRIC_AW] 	= root_distance [PNNIC_METRIC_AW];
			connect_node_ptr->root_distance [PNNIC_METRIC_CTD] 	= root_distance [PNNIC_METRIC_CTD];
			connect_node_ptr->root_distance [PNNIC_METRIC_CDV] 	= root_distance [PNNIC_METRIC_CDV];

			/* Initialize the list of backpointers if this node */
			/* is considered as a canditate for the first time 	*/
			/* in this Djk invocation. It could be storing bptrs*/
			/* from its previous Djk invocations.				*/
			if (connect_node_ptr->back_node_lptr != OPC_NIL)
				{				
				op_prg_mem_free (connect_node_ptr->back_node_lptr);		
				connect_node_ptr->back_node_lptr = OPC_NIL;
				}

			/* Print trace information. */
			if (op_prg_odb_ltrace_active ("djk"))
				{
				printf ("*** ADDING the following vertex to CANDIDATE LIST. ***\n");
				pnni_rte_djk_node_print (connect_node_ptr, metric);
				}

			/* Add to candidate list. */
			op_prg_list_insert (candidate_list_ptr, connect_node_ptr, OPC_LISTPOS_TAIL);
			
			if (connect_node_ptr->back_node_lptr == OPC_NIL)
				connect_node_ptr->back_node_lptr = op_prg_list_create ();

			
			/* Maintain a list of backpointers to previous nodes at every node */
			op_prg_list_insert (connect_node_ptr->back_node_lptr, pnni_djk_edge_ptr, OPC_LISTPOS_TAIL);			
			}

		/* The vertex is already in the candidate list, which	*/
		/* means that we have previously visited it on an edge 	*/
		/* from another vertex. =>, there are multiple paths	*/
		/* to this (neighbor) vertex from the root vertex.		*/
		/* Compare the costs of the distances to the root		*/
		/* vertex along both paths. If the path that we have	*/
		/* just used gives a lower cost then.......				*/
		else if ((cand_node_ptr != OPC_NIL) && (root_distance [metric] < cand_node_ptr->root_distance [metric]))
			{
			/* Node does exist, and we found a shorter path than originally */
			/* calculated, so simply modify its components.                 */
			connect_node_ptr->root_distance [PNNIC_METRIC_AW] 	= root_distance [PNNIC_METRIC_AW];
			connect_node_ptr->root_distance [PNNIC_METRIC_CTD] 	= root_distance [PNNIC_METRIC_CTD];
			connect_node_ptr->root_distance [PNNIC_METRIC_CDV] 	= root_distance [PNNIC_METRIC_CDV];

			/* Print trace information. */
			if (op_prg_odb_ltrace_active ("djk"))
				{
				printf ("*** A SHORTER PATH was found to the following vertex. ***\n");
				pnni_rte_djk_node_print (cand_node_ptr, metric);
				}
			
			/* Remove all backpointers from the canditate node entry */
			while (op_prg_list_size (cand_node_ptr->back_node_lptr) > 0)
				op_prg_list_remove (cand_node_ptr->back_node_lptr, OPC_LISTPOS_TAIL);

			
			op_prg_list_insert (cand_node_ptr->back_node_lptr, pnni_djk_edge_ptr, OPC_LISTPOS_TAIL);
			}		
		
		/* Check for the previously computed root distance (via	*/
		/* some other vertex) being equal to the root distance	*/
		/* via the current vertex. This is the case that will	*/
		/* handle the "equal-cost multipath" situation.			*/
		else if ((cand_node_ptr != OPC_NIL) && (root_distance [metric] == cand_node_ptr->root_distance [metric]))
			{			
			/* Print trace information. */
			if (op_prg_odb_ltrace_active ("djk"))
				{
				printf ("*** An EQUAL COST PATH was found to the following vertex. ***\n");
				pnni_rte_djk_node_print (cand_node_ptr, metric);
				}
			
			
			op_prg_list_insert (cand_node_ptr->back_node_lptr, pnni_djk_edge_ptr, OPC_LISTPOS_TAIL);			
			}
	 	} /* end of FOR loop */


	/* After we've finished processing the connections from the current node, */
	/* check the candidate list for the next node to be added to the shortest */
	/* path list.  The node to be added will be the closest node to the root  */
	/* in the candidate list.  This node will also be removed from the        */
	/* candidate list, and the procedure will recurse with the best candidate */
	/* as current_node_ptr.                                                   */

	/* First search for the best candidate. */
	best_cand_node_ptr = pnni_rte_djk_node_search (candidate_list_ptr, PNNIC_RTE_DJK_NODE_SEARCH_LEAST_COST 
		| PNNIC_RTE_DJK_NODE_SEARCH_REMOVE, metric);
	
	/* If none was found, then the algorithm is done.  Otherwise, perform the next */
	/* iteration of the algorithm, using the next best candidate.                  */
	if (best_cand_node_ptr != OPC_NIL)
		{	
		/* This is the closest node to the root on the candidate list, so it */
		/* belongs on the path list.                                         */
		nbr_node_id_str = best_cand_node_ptr->nodal_ig_ptr->vertex_data_ptr->pnni_node_id_str;

		/* Add this node as a vertex to the shortest path tree of the root node */
		vertex_ptr = pnni_rte_djk_vertex_add_to_spt (root_node_ptr, best_cand_node_ptr, qos_class, metric); 
		
		/* Print trace information. */
		if (op_prg_odb_ltrace_active ("djk"))
			{
			printf ("*** ADDING the following vertex to the SHORTEST PATH LIST. ***\n");
			pnni_rte_djk_node_print (best_cand_node_ptr, metric);
			printf ("--------------------------------------------------------------------\n");
			}
		

		pnni_rte_djk_path_list_calc (candidate_list_ptr, root_node_ptr, best_cand_node_ptr, vertex_ptr,
									 qos_class, metric, root_pg_id_str,	traf_params_ptr, qos_params_ptr);
		}

	/* Remove the elements from the combination list */
	/* which holds entries from Horizontal_IG and 	 */
	/* Uplink IG lists 								 */
	while (op_prg_list_size (connect_list_ptr) > 0)
		op_prg_list_remove (connect_list_ptr, OPC_LISTPOS_HEAD);

	/* Free memory allocated for the list 			 */
	op_prg_mem_free (connect_list_ptr);
	
	FOUT;
	}

static PnniT_Djk_Edge *
pnni_rte_djk_edge_create (PnniT_Link_IG* connect_ptr, int PRG_ARG_UNUSED(connect_index), Boolean nbr_is_complex,
							PnniT_Vertex_Data* vertex_data_ptr, PnniT_Djk_Vertex* bnode_vertex_ptr, int qos_class,
							int metric, AmsT_Traf_Parms* traf_params_ptr, AmsT_QoS_Parms* PRG_ARG_UNUSED(qos_params_ptr))
	{
	PnniT_Djk_Edge*		pnni_djk_edge_ptr = OPC_NIL;
	char				msg0 [128];
	
	/** This function creates an edge in the SPT. It	**/
	/** will be stored in the back node list of every	**/
	/** vertex in the shortest path tree.				**/
	FIN (pnni_rte_djk_edge_create (<args>));
	
	/* Allocate memory to store information on that link */
	pnni_djk_edge_ptr = pnni_rte_edge_mem_alloc ();	

	if (pnni_djk_edge_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Obtain the parameters supported by that link */
	pnni_rte_djk_edge_params_get (pnni_djk_edge_ptr, connect_ptr->outgoing_raig_lptr, PNNI_DIR_OUT);
	
	/* Check if the incoming call's traffic contract is supported by this link */	
	if (pnni_sig_gcac_perform (qos_class, metric, traf_params_ptr, nbr_is_complex, vertex_data_ptr, 
								pnni_djk_edge_ptr, PNNI_DIR_OUT) == OPC_COMPCODE_FAILURE)
		{
		if (op_prg_odb_ltrace_active ("gcac"))
			{
			sprintf (msg0, "GCAC failed on the link from this node to %s", connect_ptr->nbr_node_id_str_ptr);
			op_prg_odb_print_major (msg0, OPC_NIL);
			}
		
		/* Free the memory that has been allocated */
		op_prg_mem_free (pnni_djk_edge_ptr);

		FRET (OPC_NIL);
		}	
	
	/*  Copy and store information about the back node DJK vertex */
	pnni_djk_edge_ptr->back_node_djk_vertex_ptr = (PnniT_Djk_Vertex*) op_prg_mem_alloc (sizeof (PnniT_Djk_Vertex));
	op_prg_mem_copy (bnode_vertex_ptr, pnni_djk_edge_ptr->back_node_djk_vertex_ptr, sizeof (PnniT_Djk_Vertex));
	
	pnni_djk_edge_ptr->edge_data_ptr = connect_ptr->edge_data_ptr;
	
	if (connect_ptr->incoming_raig_lptr != OPC_NIL)
		{
		/* This condition holds good for uplinks and induced uplinks */

		/* Obtain the parameters supported by the downlink */
		pnni_rte_djk_edge_params_get (pnni_djk_edge_ptr, connect_ptr->incoming_raig_lptr, PNNI_DIR_IN);
		
		/* Check if the incoming call's traffic contract is supported by the downlink */
		if (pnni_sig_gcac_perform (qos_class, metric, traf_params_ptr, nbr_is_complex, vertex_data_ptr, 
									pnni_djk_edge_ptr, PNNI_DIR_IN) == OPC_COMPCODE_FAILURE)
			{
			if (op_prg_odb_ltrace_active ("gcac"))
				{
				sprintf (msg0, "GCAC failed on the link from %s to this node", connect_ptr->nbr_node_id_str_ptr);
				op_prg_odb_print_major (msg0, OPC_NIL);
				}

			op_prg_mem_free (pnni_djk_edge_ptr);
			
			FRET (OPC_NIL);
			}
		}
	
	FRET (pnni_djk_edge_ptr);
	}


PNNIC_EXPORT PnniT_Djk_Edge*
pnni_rte_edge_mem_alloc (void)
	{
	int i,j;
	PnniT_Djk_Edge* edge_ptr = OPC_NIL;
	
	/** Allocates and initializes the PnniT_Djk_Edge structure	**/
	FIN (pnni_rte_edge_mem_alloc (<args>));

	/* Allocate memory to store information on that link */
	edge_ptr = (PnniT_Djk_Edge *) op_prg_mem_alloc (sizeof (PnniT_Djk_Edge));	
	
	if (edge_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Initialize static array */
	/* array dimensions are [number of Qos clsses] [in and out direction] */
	for (i = 0; i< AMSC_QOS_CLASS_COUNT; i++)
		{
		for (j = 0; j < 2; j++)
			{
			edge_ptr->ra_ig [i][j] = OPC_NIL;
			}
		}
	edge_ptr->back_node_djk_vertex_ptr  = OPC_NIL;
	edge_ptr->edge_data_ptr				= OPC_NIL;
	
	FRET (edge_ptr);
	}

	
	
PNNIC_EXPORT void
pnni_rte_djk_edge_params_get (PnniT_Djk_Edge* edge_ptr, List* raig_lptr, int column_index)
	{
	int						i = OPC_INT_UNDEF;
	int						qos_class;
	void*					resource_ptr = OPC_NIL;
	PnniT_RA_IG 			*ra_ig_ptr = OPC_NIL, *installed_ra_ig_ptr = OPC_NIL;
	
	/** This function is used to obtain the topology link attributes **/
	/** for a specified direction. The function argument column_index**/
	/** takes a value (0 for -> outgoing direction) and 			 **/
	/** 			  (1 for <- incoming direction)					 **/
	FIN (pnni_rte_djk_edge_params_get (<args>));
	
	for (i = 0; i < op_prg_list_size (raig_lptr); i++)
	  {
	  /* Loop through all buffers of the port to which this port is	*/
	  /* connected. For each service category, obtain the highest 	*/
	  /* value for corresponding parameters.						*/
	  resource_ptr = (void*) op_prg_list_access (raig_lptr, i);
	  ra_ig_ptr = pnni_rte_qos_level_to_raig_convert (resource_ptr);
	  
	  if (ra_ig_ptr == OPC_NIL)
		  continue;
	
	  /* Cache the QoS class */
	  qos_class = ra_ig_ptr->service_category;
	  
	  switch (qos_class)
		{
		case AMSC_QOS_CLASS_CBR:
			{
			installed_ra_ig_ptr = edge_ptr->ra_ig [AMSC_QOS_CLASS_CBR][column_index];
			
			if ((installed_ra_ig_ptr == OPC_NIL) ||
				(ra_ig_ptr->max_cell_rate > installed_ra_ig_ptr->max_cell_rate))
				{
				edge_ptr->ra_ig [qos_class][column_index] = ra_ig_ptr;				
				}

			break;
			}
		  
		case AMSC_QOS_CLASS_RT_VBR:
		case AMSC_QOS_CLASS_NRT_VBR:
		case AMSC_QOS_CLASS_ABR:
		  	{
			installed_ra_ig_ptr = edge_ptr->ra_ig [qos_class][column_index];
			
			if ((installed_ra_ig_ptr == OPC_NIL) ||
				(ra_ig_ptr->avail_cell_rate > installed_ra_ig_ptr->avail_cell_rate))
				{
				edge_ptr-> ra_ig [qos_class][column_index] = ra_ig_ptr;
				}

			break;
			}
			
		
		case AMSC_QOS_CLASS_UBR:
		  	{
			installed_ra_ig_ptr = edge_ptr->ra_ig [qos_class][column_index];
			
			if ((installed_ra_ig_ptr == OPC_NIL) ||
				(ra_ig_ptr->max_cell_rate > installed_ra_ig_ptr->max_cell_rate))
				{
				edge_ptr-> ra_ig [qos_class][column_index] = ra_ig_ptr;	
				}

			break;
			}
			
		default:
			{
			break;
			}
			
		}	/* end of switch */
	} /* end of for */
	
	FOUT;
	}

PNNIC_EXPORT Compcode
pnni_rte_djk_supported_category_check (List* raig_lptr, int qos_class)
	{
	int					i;
	void*				resource_ptr = OPC_NIL;
	PnniT_RA_IG*		ra_ig_ptr = OPC_NIL;
	
	/** Function used to check if the requested QoS category is supported **/
	/** by a particular port which connects to a link which is under	  **/
	/** consideration as a vertex of the SPT being built.				  **/
	FIN (pnni_rte_djk_supported_category_check (<args>));
	
	/* Check if the link supports the specified service category */
	for (i = 0; i < op_prg_list_size (raig_lptr); i++)
		{
		resource_ptr = (void*) op_prg_list_access (raig_lptr, i);
		ra_ig_ptr = pnni_rte_qos_level_to_raig_convert (resource_ptr);
		
		if (ra_ig_ptr == OPC_NIL)
			continue;

		if (ra_ig_ptr->service_category == qos_class)
			FRET (OPC_COMPCODE_SUCCESS);
		
		op_prg_mem_free (ra_ig_ptr);
		}
	
	FRET (OPC_COMPCODE_FAILURE);
	}


PNNIC_EXPORT Compcode
pnni_rte_djk_ancestor_check (char* nbr_node_id_str, char* root_node_id_str, PnniT_Djk_TDB* djk_tdb_ptr)
	{
	PnniT_Djk_TDB_Record*	djk_tdb_record_ptr = OPC_NIL;
	char*					check_node_id_str = OPC_NIL;
	
	/** Function to find if neighbor node is an ancestor to	**/
	/** the root node. An ancestor is a parent, grand-parent**/
	/** grand-grand-parent etc.								**/
	FIN (pnni_rte_djk_ancestor_check (<args>));
	
	check_node_id_str = root_node_id_str;
	
	do 
		{
		djk_tdb_record_ptr = (PnniT_Djk_TDB_Record*) prg_string_hash_table_item_get
									(djk_tdb_ptr->nodal_info_htable_ptr, check_node_id_str);
		
		if (djk_tdb_record_ptr == OPC_NIL)
			FRET (OPC_COMPCODE_FAILURE);
		
		check_node_id_str = djk_tdb_record_ptr->nodal_ig_ptr->parent_node_id_str;
		
		if (check_node_id_str == OPC_NIL)
			FRET (OPC_COMPCODE_FAILURE);
	   	   		
		if (!strcmp (check_node_id_str, nbr_node_id_str))
			{
			/* The neigbor has been identified to be an ancestor of the root */
			FRET (OPC_COMPCODE_SUCCESS);
			}
		} while (check_node_id_str != OPC_NIL);
	
	FRET (OPC_COMPCODE_FAILURE);
	}


static Compcode
pnni_rte_djk_ancestor_check_an_pnni (char* nbr_node_id_str, char* root_pg_id_str, PrgT_String_Hash_Table* global_tdb_hash_table_ptr)
	{
	PnniT_Djk_TDB*	tdb_ptr = OPC_NIL;
	char*				lgn_pg_id_str = OPC_NIL;
	
	/** Function to find if neighbor node is an ancestor to	**/
	/** the root node. An ancestor is a parent, grand-parent**/
	/** grand-grand-parent etc.								**/
	FIN (pnni_rte_djk_ancestor_check_an_pnni (<args>));
	
	/* Obtain reference to the TDB of root node */
	tdb_ptr = (PnniT_Djk_TDB*) prg_string_hash_table_item_get (global_tdb_hash_table_ptr, root_pg_id_str);
	
	/* Obtain the LGN PG ID of the root's parent */
	lgn_pg_id_str = tdb_ptr->pgl_pg_id_str_ptr;
	
	/* Loop through all the higher levels of the root node.	*/
	/* At each level check if the neighbor node is the same	*/
	/* as that of parent node.								*/
	while (lgn_pg_id_str!= OPC_NIL)
		{
		if (!strcmp (tdb_ptr->pgl_node_id_str_ptr, nbr_node_id_str))
			{
			/* The neigbor has been identified to be an ancestor of the root */
			FRET (OPC_COMPCODE_SUCCESS);
			}
		else
			{
			/* Step up to next higher level */
			tdb_ptr = (PnniT_Djk_TDB*) prg_string_hash_table_item_get (global_tdb_hash_table_ptr, lgn_pg_id_str);
			
			/* Obtain reference to PG Id to the LGN of that level */
			lgn_pg_id_str = tdb_ptr->pgl_pg_id_str_ptr;
			}
		}
	
	FRET (OPC_COMPCODE_FAILURE);
	}

	
static PnniT_Djk_TDB_Record*
pnni_rte_djk_node_lookup (List *node_list_ptr, PnniT_Djk_TDB_Record *node_ptr)
    {
    PnniT_Djk_TDB_Record  		*cur_node_ptr = OPC_NIL;
    int                     	node_index, node_count;
 
    /** Lookup and return a node that matches the given node. **/
    /** Returns OPC_NIL if no match is found.                 **/
    FIN (pnni_rte_djk_node_lookup (<args>));
 
    /* Loop through the node list and try to find a match. */
    node_count = op_prg_list_size (node_list_ptr);
    for (node_index = 0; node_index < node_count; node_index++)
        {
        /* Get current node. */
        cur_node_ptr = (PnniT_Djk_TDB_Record*) op_prg_list_access (node_list_ptr, node_index);
 
        if (cur_node_ptr == node_ptr)
            FRET (node_ptr);
        }
 
    FRET (OPC_NIL);
    }


static PnniT_Link_IG *
pnni_rte_djk_connect_lookup (List *connect_list_ptr, PnniT_Djk_TDB_Record *node_ptr)
	{	
	PnniT_Link_IG *		connect_ptr;
	int					connect_index, connect_count;
	char*				node_id_str = OPC_NIL;
	
	/** Look for a connection to the given node.  Return OPC_NIL if none exists. **/
	FIN (pnni_rte_djk_connect_lookup (<args>));

	/* Loop through all connections and see if one matches. */
	connect_count = op_prg_list_size (connect_list_ptr);
	for (connect_index = 0; connect_index < connect_count; connect_index++)
		{
		/* Get current connection. */
		connect_ptr = (PnniT_Link_IG *) op_prg_list_access (connect_list_ptr, connect_index);
		
		node_id_str = node_ptr->nodal_ig_ptr->vertex_data_ptr->pnni_node_id_str;
		
		/* Check for a match. */
		if (!strcmp (connect_ptr->nbr_node_id_str_ptr, node_id_str))
			FRET (connect_ptr);
		}

	FRET (OPC_NIL);
	}


static PnniT_Djk_TDB_Record*
pnni_rte_djk_node_search (List *node_list_ptr, int options, int metric)
	{
	PnniT_Djk_TDB_Record*			node_ptr = OPC_NIL;
	PnniT_Djk_TDB_Record*			cur_node_ptr = OPC_NIL;
	int								node_index, node_count, found_index;

	/** Search for a node based on the criteria set in the options argument. **/
	FIN (pnni_rte_djk_node_search (<args>));

	/* Loop through vertices and try to find the best match. */
	node_count = op_prg_list_size (node_list_ptr);

	/* If list is empty, then return a NIL node. */
	if (node_count == 0)
		{
		FRET (OPC_NIL);
		}

	for (node_index = 0; node_index < node_count; node_index++)
		{
		/* Get current node. */
		cur_node_ptr = (PnniT_Djk_TDB_Record*) op_prg_list_access (node_list_ptr, node_index);

		if (options & PNNIC_RTE_DJK_NODE_SEARCH_LEAST_COST)
			{
			if (node_index == 0)
				{
				found_index = node_index;
				node_ptr = cur_node_ptr;
				}
			else
				{
				if (cur_node_ptr->root_distance [metric] < node_ptr->root_distance [metric])
					{
					found_index = node_index;
					node_ptr = cur_node_ptr;
					}
				}
			}
		}

	/* If we found something then we might want to delete it from the input list. */
	if ((options & PNNIC_RTE_DJK_NODE_SEARCH_REMOVE) && (node_ptr != OPC_NIL))
		op_prg_list_remove (node_list_ptr, found_index);

	FRET (node_ptr);
	}

static void
pnni_rte_djk_node_print (PnniT_Djk_TDB_Record* node_ptr, int metric)
	{
	char*						node_id_str = OPC_NIL;
	char*						node_name_str = OPC_NIL;
	char						distance [64];
	PrgT_String_Hash_Table*		gbl_node_name_hash_tbl_ptr = pnni_gbl_support_node_names_table_get ();
		
	/** Print out information about a single node. **/
	FIN (pnni_rte_djk_node_print (<args>));

	node_id_str = node_ptr->nodal_ig_ptr->vertex_data_ptr->pnni_node_id_str;	

	if (node_ptr->root_distance[metric] >= OPC_DBL_INFINITY)
	    strcpy (distance, "Infinity");
	else
		sprintf (distance, "%f", node_ptr->root_distance [metric]);
	
	node_name_str = (char*) prg_string_hash_table_item_get (gbl_node_name_hash_tbl_ptr, node_id_str);
	
	printf ("Node Name: %s\t Node ID: %s\t Distance to root: %s\t Num Links: %d\n", 
					node_name_str, node_id_str, distance, node_ptr->link_count);

	op_prg_mem_free (node_name_str);
	
	FOUT;
	}



static PnniT_Djk_Vertex*
pnni_rte_djk_vertex_add_to_spt (PnniT_Djk_TDB_Record* root_node_ptr, PnniT_Djk_TDB_Record* hop_node_ptr, 
								int qos_class, int metric)
	{
	PnniT_Djk_Vertex*	pnni_djk_vertex_ptr = OPC_NIL;
	PnniT_Djk_Edge*		pnni_djk_edge_ptr = OPC_NIL;
	void*				dummy = OPC_NIL;	
	char				msg0[128];	
	
	/** Function used to add a vertex to shortest path tree of the root node */
	FIN (pnni_rte_djk_vertex_add_to_spt (<args>));
		 
		 
	if (root_node_ptr->shortest_path_tree_htable_array [qos_class][metric] == OPC_NIL)
		{
		root_node_ptr->shortest_path_tree_htable_array [qos_class][metric] 
										= (PrgT_String_Hash_Table*) prg_string_hash_table_create (10, MAX_ID_LEN);
		
		if (op_prg_odb_ltrace_active ("djk"))
			{
			sprintf (msg0, "SPT address is %x", (unsigned int) root_node_ptr->shortest_path_tree_htable_array [qos_class][metric]);
			op_prg_odb_print_major (msg0, OPC_NIL);
			}
		}

	/* Store this hop information as a vertex in the SPT */
	pnni_djk_vertex_ptr = (PnniT_Djk_Vertex *) op_prg_mem_alloc (sizeof (PnniT_Djk_Vertex));		

	pnni_djk_vertex_ptr->vertex_data_ptr	= hop_node_ptr->nodal_ig_ptr->vertex_data_ptr;
		
	pnni_djk_vertex_ptr->back_node_lptr 	= op_prg_list_create ();		
	while ((hop_node_ptr->back_node_lptr != OPC_NIL) && (op_prg_list_size (hop_node_ptr->back_node_lptr) > 0))
		{
		pnni_djk_edge_ptr = (PnniT_Djk_Edge *) op_prg_list_remove (hop_node_ptr->back_node_lptr, OPC_LISTPOS_TAIL);
		op_prg_list_insert (pnni_djk_vertex_ptr->back_node_lptr, pnni_djk_edge_ptr, OPC_LISTPOS_HEAD);
		}

	pnni_djk_vertex_ptr->root_distance [PNNIC_METRIC_AW]	= hop_node_ptr->root_distance [PNNIC_METRIC_AW];	
	pnni_djk_vertex_ptr->root_distance [PNNIC_METRIC_CTD]	= hop_node_ptr->root_distance [PNNIC_METRIC_CTD];	
	pnni_djk_vertex_ptr->root_distance [PNNIC_METRIC_CDV]	= hop_node_ptr->root_distance [PNNIC_METRIC_CDV];	
		
		
	/* Store the vertex in a hash table which represents a SPT (collection of vertices and edges) */
	prg_string_hash_table_item_insert (root_node_ptr->shortest_path_tree_htable_array [qos_class][metric], 
										pnni_djk_vertex_ptr->vertex_data_ptr->pnni_node_id_str, 
										pnni_djk_vertex_ptr, &dummy);			
		
		
	FRET (pnni_djk_vertex_ptr);
	
	}


PNNIC_EXPORT void
pnni_rte_djk_spt_destroy (PrgT_String_Hash_Table* spt_ptr)	
	{
	PrgT_List*			spt_keys_lptr;
	PnniT_Djk_Vertex*	element_ptr = OPC_NIL;
	PnniT_Djk_Edge *	path_ptr = OPC_NIL;
	int					key_count,  i;
	char*				key_str;
	
	/** Function used to destroy the contents of SPT and SPT **/
	FIN (pnni_rte_djk_spt_destroy (<args>));

	/* Introducing sanity check for NIL pointer */
	if (spt_ptr == OPC_NIL)
		FOUT;

	spt_keys_lptr = (PrgT_List *) prg_string_hash_table_keys_get (spt_ptr);
	
	if (spt_keys_lptr == OPC_NIL)
		{
		prg_string_hash_table_free (spt_ptr);
		FOUT;
		}
	
	for (key_count = 0; key_count < op_prg_list_size (spt_keys_lptr); key_count ++)
		{
		key_str = (char*) op_prg_list_access (spt_keys_lptr, key_count);
		
		element_ptr = (PnniT_Djk_Vertex*) prg_string_hash_table_item_get (spt_ptr, key_str);	

		if (element_ptr->back_node_lptr != OPC_NIL)
			{
			for (i = 0; i < op_prg_list_size (element_ptr->back_node_lptr); i ++)
				{
				path_ptr = (PnniT_Djk_Edge *) op_prg_list_remove (element_ptr->back_node_lptr, i);
				
				pnni_rte_djk_edge_mem_free (path_ptr);
				}
			}
		
		op_prg_mem_free (element_ptr);
		}
	
	/* Free the hash key list */
	op_prg_list_free (spt_keys_lptr);
	op_prg_mem_free (spt_keys_lptr);
	
	prg_string_hash_table_free (spt_ptr);
	
	spt_ptr = OPC_NIL;
	
	FOUT;
	}


PNNIC_EXPORT void
pnni_rte_djk_edge_mem_free (PnniT_Djk_Edge* edge_ptr)
	{
	int			i, j;
	
	/** This function frees the memory allocated	**/
	/** to the EDGE in the DJK algorithm			**/
	FIN (pnni_rte_djk_edge_mem_free (<args>));
	
	for (i = 0; i < AMSC_QOS_CLASS_COUNT; i++)
		{
		for (j = 0; j < 2; j++)
			{
			if (edge_ptr->ra_ig [i][j] != OPC_NIL)
				{
				op_prg_mem_free (edge_ptr->ra_ig [i][j]);
				}
			}
		}
	
	op_prg_mem_free (edge_ptr);
	
	edge_ptr = OPC_NIL;
	
	FOUT;
	}
	
#if 0

static void
pnni_rte_djk_node_hop_list_print (PrgT_String_Hash_Table* hop_htable_ptr, int metric)
	{
	PnniT_Djk_Vertex   *hop_node_ptr = OPC_NIL, *back_node_ptr = OPC_NIL;
	PnniT_Djk_Edge	   *path_ptr = OPC_NIL;
	int					hop_index, hop_count;
	List*				hop_list_ptr = OPC_NIL;
	char*				hop_node_str = OPC_NIL;
	int					i;
	
	/** Prints a list of hops. **/
	FIN (pnni_rte_djk_node_hop_list_print (<args>));
	
		
	hop_list_ptr = (PrgT_List *) prg_string_hash_table_keys_get (hop_htable_ptr);	

	hop_count = op_prg_list_size (hop_list_ptr);
		
	
	for (hop_index = 0; hop_index < hop_count; hop_index++)
		{
		/* Get current hop. */
		hop_node_str = (char*) op_prg_list_access (hop_list_ptr, hop_index);
		
		hop_node_ptr = (PnniT_Djk_Vertex*) prg_string_hash_table_item_get (hop_htable_ptr, hop_node_str);		

		if (op_prg_odb_ltrace_active ("djk"))
			{
			printf ("\n=======================\n");

			printf ("Node ID: 		%s\n", hop_node_ptr->vertex_data_ptr->pnni_node_id_str);		
			printf ("Pg ID    		%s\n", hop_node_ptr->vertex_data_ptr->pnni_pg_id_str);		
			printf ("Root Distance	%f\n", hop_node_ptr->root_distance [metric]);
			printf ("\n");
			printf ("List of Back Pointers\n");
		
			for (i = 0; i < op_prg_list_size (hop_node_ptr->back_node_lptr); i ++)
				{
				path_ptr = (PnniT_Djk_Edge *) op_prg_list_access (hop_node_ptr->back_node_lptr, i);
				back_node_ptr = path_ptr->back_node_djk_vertex_ptr;
				
				printf ("Back Node ID: %s\t Link Type: %d\t Port ID: %d \n", 
											back_node_ptr->vertex_data_ptr->pnni_node_id_str, 
											path_ptr->edge_data_ptr->link_type, 
											path_ptr->edge_data_ptr->local_port_id);		
				}
			}
	
		}
	
	/* Free the hash key list */
	op_prg_list_free (hop_list_ptr);
	op_prg_mem_free (hop_list_ptr);	
	
	FOUT;
	}

#endif
	
