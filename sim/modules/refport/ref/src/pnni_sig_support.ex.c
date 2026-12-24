/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/pnni/pnni_sig_support.ex.c (140561 bytes, 3895 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
#define PNNIC_EXPORT DLLEXPORT 

/***** Includes *****/
#include <opnet.h>
#include <string.h>
#include <stdlib.h>
#include <ams_atm_address_support.h>
#include <pnni.h>
#include <pnni_nbr_fsm.h>
#include <pnni_rte_ptypes.h>
#include <pnni_tdb_ptypes.h>
#include <pnni_rte_dtypes.h>

/****************************************/
/*      Copyright (c) 1987-2008         */
/*      by OPNET Technologies, Inc.     */
/*      (A Delaware Corporation)        */
/*  7255 Woodmont Av., Suite 250       */
/*     Bethesda, MD 20814, U.S.A.       */
/*          All Rights Reserved.        */
/****************************************/

#define 	PNNIC_GCAC_FAILED				101
#define 	PNNIC_DTL_BUILD_FAILURE			102
#define 	PNNIC_DTL_BUILD_SUCCESS 		103
#define 	PNNIC_PREF_DTL_BUILD_FAILURE	104

/** Procedures required for computing a shortest path **/
static PnniT_Djk_Vertex* 	pnni_sig_optimized_route_compute (PnniT_Djk_TDB_Record*, int, int, 
									AmsT_Traf_Parms*, AmsT_QoS_Parms*, char*, char*, int*);
static PnniT_Djk_Vertex* 	pnni_sig_specific_metric_route_compute (PnniT_Djk_TDB_Record*, int, int, 
									AmsT_Traf_Parms*, AmsT_QoS_Parms*, char*, char*);
static PnniT_Djk_Vertex*	pnni_rte_destination_vertex_obtain (char*, char*, PnniT_Djk_TDB_Record*, int, int);
static PnniT_Djk_Vertex*	pnni_sig_dest_vertex_obtain (char*, char*, PnniT_Djk_TDB_Record*, int, int);
static char*				pnni_sig_get_nbr_on_port (int, PnniT_Djk_TDB_Record*);
static int					pnni_sig_avail_bw_compare_proc (PnniT_Djk_Edge* path_a, PnniT_Djk_Edge* path_b, int qos_class);

/** Procedures required for DTL generation **/
static int					pnni_sig_dtl_generate (PnniT_Djk_TDB_Record*, PnniT_Djk_Vertex*, int, int, AmsT_Traf_Parms*,
									 unsigned int, PnniT_DTL **, int, PnniT_Djk_TDB_Record*, AmsT_QoS_Parms*);

static void					pnni_sig_dtl_one_ie_create (char* node_id_str, char* pg_id_str, PnniT_DTL** dtl_pptr);
static double           	pnni_sig_simple_gcac (double pcr, double scr);
static PnniT_DTL_Info*  	pnni_sig_dtl_info_element_mem_alloc (char*, char*, Boolean);
static void             	pnni_sig_error (const char* msg0, const char* msg1, const char* msg2);
static List*				pnni_sig_obtain_ira_list (void);

/** Procedures required for DTL Processing **/
static void       			pnni_sig_dtl_get_port_id (List* dtl_stack_lptr, int* port, 
													PnniT_DTL_Info* crankback_dtl_ie);
static Boolean				pnni_sig_is_node_complex (List* dtl_stack_lptr);
static Boolean    			pnni_sig_dtl_lowest_level_dtl (List* dtl_stack_lptr, 
													Objid curr_node_objid,PnniT_DTL* dtl_Main_Stack);
static PnniT_DTL* 			pnni_sig_dtl_get_curr_trans_ptr(List* dtl_stack_lptr);
static Boolean    			pnni_sig_dtl_stack_exhausted (List* dtl_stack_lptr);
static void       			pnni_sig_dtl_push_onto_stack (List* dtl_stack_lptr, PnniT_DTL* dtl_entry);
static void					pnni_sig_dtl_pop_from_stack (List* dtl_stack_lptr);
static void       			pnni_sig_dtl_increment_trans_ptr (List* dtl_stack_lptr);
static Boolean				pnni_sig_is_last_ie (PnniT_DTL* dtl_Main_Stack, int* row_count);
static Compcode				pnni_sig_node_traversed_in_dtl (char* pnni_node_id_str, List* current_transit_lptr, int current_transit_pointer);
static void 				pnni_sig_dtl_print_list (List* dtl_stack_lptr);


/**************************************************************/
/***														***/
/***			 	DTL GENERATION CODE 	 				***/
/***														***/
/**************************************************************/

/* ---------- (SECTION [DTL Generation] - External Function Definitions) ------------ */

PNNIC_EXPORT Compcode
pnni_sig_route_find (int src_node_addr, int dest_node_addr, Objid src_node_objid, int qos_class, 
					 int metric, AmsT_Traf_Parms* traf_params_ptr, AmsT_QoS_Parms* qos_params_ptr, 
					 PnniT_DTL** dtl_pptr, int port_id, int final_dest_node_addr, PnniT_Crankback_IE* crankback_ie)
	{
	char							*dest_pg_id_str = OPC_NIL, *dest_node_id_str = OPC_NIL;
	PnniT_End_Stn_Info* 			end_stn_addr_map_ptr = OPC_NIL;
	AtmT_Node_Id*					dest_node_id_ptr = OPC_NIL;
	AtmT_Peer_Group_Id*				dest_pg_id_ptr = OPC_NIL;
	List*							dest_raig_ptr = OPC_NIL;
	PnniT_Djk_Edge*					dest_edge_ptr = OPC_NIL;
	Objid							src_ntwk_node_objid = OPC_OBJID_NULL, dest_ntwk_node_objid = OPC_OBJID_NULL;
 	PnniC_End_Stn_Status			last_mile_link_cond;
	int								dest_ntwk_node_addr = OPC_INT_UNDEF;
	
	/** Function to find a route and generate DTL **/
	FIN (pnni_sig_route_find (<args>));
	
	/* If we are at a UNI switch and that this is not	*/
	/* a crankback, validate the source end station		*/
	if ((*dtl_pptr == OPC_NIL) && ((crankback_ie == OPC_NIL) || (
									crankback_ie->cause == PNNIC_CRANKBACK_UNSET)))
		{
		/* Obtain ingress UNI node details and validate	*/
		end_stn_addr_map_ptr = pnni_rte_end_station_address_map_find (src_node_addr);  
		
		if (end_stn_addr_map_ptr != OPC_NIL)
			{
			/* Cache the ingress node's network node objid */
			src_ntwk_node_objid = end_stn_addr_map_ptr->ntwk_node_objid;
			}
		
		if ((end_stn_addr_map_ptr == OPC_NIL) || (src_ntwk_node_objid == OPC_OBJID_NULL) ||
				(src_ntwk_node_objid != src_node_objid))
			{	   			
			if (op_prg_odb_ltrace_active ("dtl"))
				op_prg_odb_print_major ("Unable to find ingress NNI node objid in global map", OPC_NIL, OPC_NIL);
			
			/* Crankback: Set crankback_ie to be returned with the release message 		*/
			/* No alternate routing will be done since the src end stn cannot be found	*/
			pnni_sig_crankback_ie_set (crankback_ie, PnniC_Blocked_Node, PNNIC_CRANKBACK_NO_ROUTE,
					src_node_objid, OPC_INT_UNDEF);
			
			FRET (OPC_COMPCODE_FAILURE);
			}
		}
	else
		{
		/* This is an NNI node */
		src_ntwk_node_objid = src_node_objid;
		}
	
	/* If the next node is the actual final destination node (and 	*/
	/* not a preferred node) validate the destination node and link */
	if ((dest_node_addr == final_dest_node_addr) &&
		((end_stn_addr_map_ptr = pnni_rte_end_station_address_map_find (dest_node_addr)) != OPC_NIL))
		{
		/* This is a NNI node which has	an 	*/
		/* end-station connected to it		*/
		
		/* Cache the egress node's network node information */	
		dest_ntwk_node_objid = end_stn_addr_map_ptr->ntwk_node_objid;
		dest_ntwk_node_addr = end_stn_addr_map_ptr->ntwk_node_atm_addr;
		
		if (dest_ntwk_node_objid == OPC_OBJID_NULL)
			{
			if (op_prg_odb_ltrace_active ("dtl"))
				op_prg_odb_print_major ("Unable to find egress NNI node objid in global map", OPC_NIL, OPC_NIL);
			
			/* Crankback: Mark as NO_ROUTE instead of DEST_UNREACHABLE	*/
			/* so we do not needlessly attempt alternate routing 		*/
			pnni_sig_crankback_ie_set (crankback_ie, PnniC_Blocked_Node, PNNIC_CRANKBACK_NO_ROUTE,
					src_node_objid, OPC_INT_UNDEF);
			
			FRET (OPC_COMPCODE_FAILURE);
			}

		if (OPC_COMPCODE_FAILURE == (pnni_sig_node_info_get (dest_ntwk_node_objid, &dest_node_id_ptr, &dest_pg_id_ptr)))
			FRET (OPC_COMPCODE_FAILURE);
		
		/* Obtain next destination NNI node id string to feed to the routing function */
		dest_node_id_str 	= atm_node_id_string_get (dest_node_id_ptr);
		dest_pg_id_str		= atm_peer_group_id_string_get (dest_pg_id_ptr);
		
		if (dest_node_id_str == OPC_NIL)
			{
			if (op_prg_odb_ltrace_active ("dtl"))
				op_prg_odb_print_major ("Unable to find a matching egress NNI node in Topology Database", OPC_NIL, OPC_NIL);
			
			/* Crankback: Mark as DEST_UNREACHABLE so an earlier node can try to reroute	*/
			pnni_sig_crankback_ie_set (crankback_ie, PnniC_Blocked_Node, PNNIC_CRANKBACK_DEST_UNREACHABLE,
					src_node_objid, OPC_INT_UNDEF);
			
			FRET (OPC_COMPCODE_FAILURE);
			}		
		
		dest_raig_ptr		 = end_stn_addr_map_ptr->outgoing_raig_lptr;
		last_mile_link_cond	 = end_stn_addr_map_ptr->status;
	
		/* Check if the last mile is enabled */
		if (last_mile_link_cond == PnniC_Not_Reachable)
			{
			pnni_rte_no_route_to_dest_log_write ("Destination user node", qos_class, traf_params_ptr);
			
			/* Crankback: Mark as NO_ROUTE instead of DEST_UNREACHABLE	*/
			/* so we do not needlessly attempt alternate routing		*/
			pnni_sig_crankback_ie_set (crankback_ie, PnniC_Blocked_Node, PNNIC_CRANKBACK_NO_ROUTE,
					src_node_objid, OPC_INT_UNDEF);
			
			FRET (OPC_COMPCODE_FAILURE);
			}
			
		/* Check if the required service category is supported by last mile */
		if (pnni_rte_djk_supported_category_check (dest_raig_ptr, qos_class) == OPC_COMPCODE_FAILURE)
			{
			pnni_rte_no_route_to_dest_log_write ("Destination user node", qos_class, traf_params_ptr);
			
			/* Crankback: Mark as NO_ROUTE instead of DEST_UNREACHABLE	*/
			/* so we do not needlessly attempt alternate routing 		*/
			pnni_sig_crankback_ie_set (crankback_ie, PnniC_Blocked_Node, PNNIC_CRANKBACK_NO_ROUTE,
					src_node_objid, OPC_INT_UNDEF);
			
			FRET (OPC_COMPCODE_FAILURE);
			}
			
		/* Obtain parameters of the link from last mile link	*/
		/* A DJK edge is created to feed to GCAC function.		*/
		dest_edge_ptr = pnni_rte_edge_mem_alloc ();
		dest_edge_ptr->edge_data_ptr = (PnniT_Edge_Data*) op_prg_mem_alloc (sizeof (PnniT_Edge_Data));
		dest_edge_ptr->edge_data_ptr->link_type = PnniC_Horz_Link;
		pnni_rte_djk_edge_params_get (dest_edge_ptr, dest_raig_ptr, 0);			

		/* Perform G-CAC on the last mile link	*/
		if (pnni_sig_gcac_perform (qos_class, metric, traf_params_ptr, OPC_FALSE, OPC_NIL,
				dest_edge_ptr, PNNI_DIR_OUT) == OPC_COMPCODE_FAILURE)
			{
			pnni_rte_gcac_failure_log_write ("Network Node", "Destination user node");
			op_prg_mem_free (dest_edge_ptr->edge_data_ptr);
			op_prg_mem_free (dest_edge_ptr);
			
			/* Crankback: Mark as NO_ROUTE instead of DEST_UNREACHABLE	*/
			/* so we do not needlessly attempt alternate routing 		*/
			pnni_sig_crankback_ie_set (crankback_ie, PnniC_Blocked_Node, PNNIC_CRANKBACK_NO_ROUTE,
					src_node_objid, OPC_INT_UNDEF);
			
			FRET (OPC_COMPCODE_FAILURE);
			}
			
		/* Even if the G-CAC test succeeds, free the memory allocated	*/
		op_prg_mem_free (dest_edge_ptr->edge_data_ptr);
		pnni_rte_djk_edge_mem_free (dest_edge_ptr);
		}
	else
		{
		/* Destination is a preferred node and not necessarily the  */
		/* final UNI node or the destination is a NNI node.			*/
		dest_ntwk_node_objid = ams_atm_obtain_node_objid (dest_node_addr);
		dest_ntwk_node_addr = dest_node_addr;

		if (OPC_COMPCODE_FAILURE == (pnni_sig_node_info_get (dest_ntwk_node_objid, &dest_node_id_ptr, &dest_pg_id_ptr)))
			FRET (OPC_COMPCODE_FAILURE);
		
		/* Obtain next destination NNI node id string to feed to the routing function */
		dest_node_id_str 	= atm_node_id_string_get (dest_node_id_ptr);
		dest_pg_id_str		= atm_peer_group_id_string_get (dest_pg_id_ptr);
		
		if (dest_node_id_str == OPC_NIL)
			{
			if (op_prg_odb_ltrace_active ("dtl"))
				op_prg_odb_print_major ("Unable to find a matching egress NNI node in Topology Database", OPC_NIL, OPC_NIL);
			
			/* Crankback: Mark as DEST_UNREACHABLE so an earlier node can try to reroute	*/
			pnni_sig_crankback_ie_set (crankback_ie, PnniC_Blocked_Node, PNNIC_CRANKBACK_DEST_UNREACHABLE,
					src_node_objid, OPC_INT_UNDEF);
			
			FRET (OPC_COMPCODE_FAILURE);
			}	
		}
	
	if (src_ntwk_node_objid == dest_ntwk_node_objid)
		{
		pnni_sig_dtl_one_ie_create (dest_node_id_str, dest_pg_id_str, dtl_pptr);		
		}
	else
		{
		/* Construct the DTL from the source to destination (or next preferred node) in the NNI domain.	*/
		if (pnni_sig_interim_route_find (src_ntwk_node_objid, dest_node_id_str, dest_pg_id_str, qos_class, metric,
				 		traf_params_ptr, qos_params_ptr, dtl_pptr, port_id, crankback_ie) == OPC_COMPCODE_FAILURE)
			{
			FRET (OPC_COMPCODE_FAILURE);
			}
		}
   	
	/* Set information about the destination in the main DTL stack		*/	
	/* This information is about the next preferred node, if applicable */
	pnni_rte_destination_nni_node_info_set (final_dest_node_addr, dest_ntwk_node_objid, dest_ntwk_node_addr,
			dest_node_id_str, dest_pg_id_str, dtl_pptr);
	  	
	/* Free the memory allocated	*/
	op_prg_mem_free (dest_node_id_str);
	op_prg_mem_free (dest_pg_id_str);
	
	/* Reaching this point means success in finding the route to destination*/
	/* and DTL construction 												*/
	FRET (OPC_COMPCODE_SUCCESS);
	}


PNNIC_EXPORT Compcode
pnni_sig_nni_route_find (int src_node_addr, int dest_node_addr, Objid src_ntwk_node_objid, int qos_class,
		int metric, AmsT_Traf_Parms* traf_params_ptr, AmsT_QoS_Parms* qos_params_ptr,
		PnniT_DTL** dtl_pptr, int port_id, int final_dest_node_addr, PnniT_Crankback_IE* crankback_ie)
    {
    Objid                           dest_ntwk_node_objid = OPC_OBJID_NULL;
    char*                           dest_pg_id_str = OPC_NIL;
    char*                           dest_node_id_str = OPC_NIL;
    AtmT_Node_Id*                   node_id_ptr = OPC_NIL;
	AtmT_Peer_Group_Id*				pg_id_ptr = OPC_NIL;
	PnniT_End_Stn_Info* 			end_stn_addr_map_ptr = OPC_NIL;
	int								dest_ntwk_node_addr = OPC_INT_UNDEF;
	List*                           dest_raig_ptr = OPC_NIL;
    PnniT_Djk_Edge*                 dest_edge_ptr = OPC_NIL;
	PnniC_End_Stn_Status            last_mile_link_cond;

    /** Function to find a route and generate DTL **/
    FIN (pnni_sig_nni_route_find (<args>));
	
	/* Obtain egress NNI node details	*/
	end_stn_addr_map_ptr = pnni_rte_end_station_address_map_find (dest_node_addr);
		
	if (end_stn_addr_map_ptr != OPC_NIL)
		{
		/* Destination is a UNI node. Cache the egress node's network node objid */	
		dest_ntwk_node_objid = end_stn_addr_map_ptr->ntwk_node_objid;
		dest_ntwk_node_addr = end_stn_addr_map_ptr->ntwk_node_atm_addr;
		
		if (dest_ntwk_node_objid == OPC_OBJID_NULL)
			{
			if (op_prg_odb_ltrace_active ("dtl"))
				op_prg_odb_print_major ("Unable to find egress NNI node objid in global map", OPC_NIL, OPC_NIL);

			FRET (OPC_COMPCODE_FAILURE);
			}
		else
			{
			dest_raig_ptr        = end_stn_addr_map_ptr->outgoing_raig_lptr;
			last_mile_link_cond  = end_stn_addr_map_ptr->status;
			}
      
		/* Check if the last mile is enabled */
		if (last_mile_link_cond == PnniC_Not_Reachable)
			{
			pnni_rte_no_route_to_dest_log_write ("Destination user node", qos_class, traf_params_ptr);
			FRET (OPC_COMPCODE_FAILURE);
			}
       
		/* Check if the required service category is supported by last mile */
		if (pnni_rte_djk_supported_category_check (dest_raig_ptr, qos_class) == OPC_COMPCODE_FAILURE)
			{
			pnni_rte_no_route_to_dest_log_write ("Destination user node", qos_class, traf_params_ptr);
			FRET (OPC_COMPCODE_FAILURE);
			}
		
		/* Obtain parameters of the link from last mile link    */
		/* A DJK edge is created to feed to GCAC function.      */
		dest_edge_ptr = pnni_rte_edge_mem_alloc ();
		dest_edge_ptr->edge_data_ptr = (PnniT_Edge_Data*) op_prg_mem_alloc (sizeof (PnniT_Edge_Data));
		dest_edge_ptr->edge_data_ptr->link_type = PnniC_Horz_Link;
		pnni_rte_djk_edge_params_get (dest_edge_ptr, dest_raig_ptr, 0);
		
	    /* Perform G-CAC on the last mile link  */
		if (pnni_sig_gcac_perform (qos_class, metric, traf_params_ptr, OPC_FALSE, OPC_NIL,
                               dest_edge_ptr, PNNI_DIR_OUT) == OPC_COMPCODE_FAILURE)
			{
			pnni_rte_gcac_failure_log_write ("Network Node", "Destination user node");
			op_prg_mem_free (dest_edge_ptr->edge_data_ptr);
			op_prg_mem_free (dest_edge_ptr);
			FRET (OPC_COMPCODE_FAILURE);
			}

		/* Even if the G-CAC test succeeds, free the memory allocated   */
		op_prg_mem_free (dest_edge_ptr->edge_data_ptr);
		pnni_rte_djk_edge_mem_free (dest_edge_ptr);	
		} /* End if destination is UNI node */
	else
		{
		/* Destination is a NNI node. Obtain the destintion NNI node object ID */
		dest_ntwk_node_objid = pnni_sig_nni_node_objid_find (dest_node_addr);
		dest_ntwk_node_addr = dest_node_addr;
		}
	
    /* Obtain destination NNI node information */
	if (OPC_COMPCODE_FAILURE == (pnni_sig_node_info_get (dest_ntwk_node_objid, &node_id_ptr, &pg_id_ptr)))
		FRET (OPC_COMPCODE_FAILURE);

	dest_node_id_str    = atm_node_id_string_get (node_id_ptr);
	dest_pg_id_str		= atm_peer_group_id_string_get (pg_id_ptr);

    if (src_ntwk_node_objid == dest_ntwk_node_objid)
        {
        pnni_sig_dtl_one_ie_create (dest_node_id_str, dest_pg_id_str, dtl_pptr);
        }
    else
        {
        /* Construct the DTL from the source to destination in the NNI domain.  */
        if (pnni_sig_interim_route_find (src_ntwk_node_objid, dest_node_id_str, dest_pg_id_str, qos_class, metric,
                        traf_params_ptr, qos_params_ptr, dtl_pptr, port_id, crankback_ie) == OPC_COMPCODE_FAILURE)
            {
            FRET (OPC_COMPCODE_FAILURE);
            }
        }

    /* Set information in the main DTL stack. This information will be used by  */
    /* the destination NNI node.                                                */
    pnni_rte_destination_nni_node_info_set (final_dest_node_addr, dest_ntwk_node_objid, dest_ntwk_node_addr,
                                            dest_node_id_str, dest_pg_id_str, dtl_pptr);

    /* Free the memory allocated    */
    op_prg_mem_free (dest_node_id_str);
    op_prg_mem_free (dest_pg_id_str);

	/* Reaching this point means success in finding the route to destination*/
    /* and DTL construction                                                 */
    FRET (OPC_COMPCODE_SUCCESS);
    }


PNNIC_EXPORT Compcode
pnni_sig_svcc_route_find (int src_node_addr, int dest_node_addr, Objid src_ntwk_node_objid, int qos_class, 
						int metric, AmsT_Traf_Parms* traf_params_ptr, AmsT_QoS_Parms* qos_params_ptr, 
						PnniT_DTL** dtl_pptr, AtmT_Node_Id* calling_node_id, AtmT_Node_Id* called_node_id)
	{
	Objid						dest_ntwk_node_objid = OPC_OBJID_NULL;
	Objid						dest_border_ntwk_node_objid = OPC_OBJID_NULL;
	char*						dest_pg_id_str = OPC_NIL;
	char*						dest_node_id_str = OPC_NIL;
	char*						src_pg_id_str = OPC_NIL;
	char*						src_node_id_str = OPC_NIL;
	char*						dest_border_node_id_str = OPC_NIL;
	char*						dest_border_pg_id_str = OPC_NIL;
	char*						common_pg_id_str = OPC_NIL;
	char*						calling_node_id_str = OPC_NIL;
	char*						called_node_id_str = OPC_NIL;
	AtmT_Node_Id*				node_id_ptr = OPC_NIL;
	AtmT_Peer_Group_Id*			pg_id_ptr = OPC_NIL;
	PnniT_Djk_TDB*				tdb_ptr = OPC_NIL;
	PnniT_Djk_TDB_Record*		root_node_tdb_record_ptr = OPC_NIL;
	char*						tmp_str = OPC_NIL;
	List*						key_lptr = OPC_NIL;
	char*						key_ptr = OPC_NIL;
	int							num_nodes, count, size;
	int							num_uplinks;
	int							outgoing_port_id = OPC_INT_UNDEF;
	PnniT_Link_IG*				uplink_ig_ptr = OPC_NIL;
	PnniT_DTL*					dtl_ptr = OPC_NIL;
	PnniT_DTL_Info*			 	dtl_ie_ptr = OPC_NIL;
	Boolean						dtl_created = OPC_FALSE;
	
	/** Function to find a route and generate DTL **/
	FIN (pnni_sig_svcc_route_find (<args>));

	/* Obtain the source NNI Node Information	*/
	if (OPC_COMPCODE_FAILURE == (pnni_sig_node_info_get (src_ntwk_node_objid, &node_id_ptr, &pg_id_ptr)))
		FRET (OPC_COMPCODE_FAILURE);

	src_node_id_str 	= atm_node_id_string_get (node_id_ptr);
	
	/* Obtain the destintion NNI node object ID	*/
	dest_ntwk_node_objid = pnni_sig_nni_node_objid_find (dest_node_addr);
	
	/* Obtain destination NNI node information */
	if (OPC_COMPCODE_FAILURE == (pnni_sig_node_info_get (dest_ntwk_node_objid, &node_id_ptr, &pg_id_ptr)))
		FRET (OPC_COMPCODE_FAILURE);

	dest_node_id_str 	= atm_node_id_string_get (node_id_ptr);
	dest_pg_id_str		= atm_peer_group_id_string_get (pg_id_ptr);
		
	/** Find the border node in this peer group to build a DTL to	**/
	/** Access the Uplink IG from the TDB to the remote upnode ID	**/
	/** to which the connection has to be established.				**/
	
	/* Obtain reference to the DJK TDB 	*/ 
	tdb_ptr = pnni_gbl_support_djk_tdb_get();
	
	/* Obtain the string representation of the detination node ID.	*/
	tmp_str = atm_node_id_string_get (called_node_id);
	
	/* Obtain reference to the TDB record of the source network node.		*/
	/* This is required to get access to the shortest path tree.			*/
	key_lptr = prg_string_hash_table_keys_get (tdb_ptr->nodal_info_htable_ptr);
	num_nodes = op_prg_list_size (key_lptr);
	
	for (count = 0; count < num_nodes; count++)
		{
		key_ptr = (char*) op_prg_list_access (key_lptr, count);
		root_node_tdb_record_ptr = (PnniT_Djk_TDB_Record*) prg_string_hash_table_item_get (tdb_ptr->nodal_info_htable_ptr, key_ptr);
		
		/* If the node is a ancestor of the root node do not use it	*/
		/* to compute a route to the destination.					*/
		if (pnni_rte_djk_ancestor_check (root_node_tdb_record_ptr->nodal_ig_ptr->vertex_data_ptr->pnni_node_id_str, 
																	src_node_id_str, tdb_ptr) == OPC_COMPCODE_SUCCESS)
			{
			/* This node is an ancestor of the root node	*/
			continue;
			}
		
		num_uplinks = op_prg_list_size (root_node_tdb_record_ptr->uplink_info_lptr);
		for (size = 0; size < num_uplinks; size++)
			{
			uplink_ig_ptr = (PnniT_Link_IG*) op_prg_list_access (root_node_tdb_record_ptr->uplink_info_lptr, size);
			if (strcmp (uplink_ig_ptr->nbr_node_id_str_ptr, tmp_str) == 0)
				{
				/* Do not consider a path through a disabled link */
				if (uplink_ig_ptr->edge_data_ptr->link_condition == PnniC_Link_Condition_Down)
					continue;
				
				/* This uplink from this border node reaches the	*/
				/* remote upnode. Set the common parent peer group	*/
				common_pg_id_str = uplink_ig_ptr->nbr_pg_id_str_ptr;
				outgoing_port_id = uplink_ig_ptr->edge_data_ptr->local_port_id;
				
				dest_border_ntwk_node_objid = pnni_sig_nni_node_objid_find (root_node_tdb_record_ptr->nodal_ig_ptr->atm_address);
				dest_border_node_id_str = root_node_tdb_record_ptr->nodal_ig_ptr->vertex_data_ptr->pnni_node_id_str;
				dest_border_pg_id_str = root_node_tdb_record_ptr->nodal_ig_ptr->vertex_data_ptr->pnni_pg_id_str;
		
				if (src_ntwk_node_objid == dest_border_ntwk_node_objid)
					{
					/* Create a DTL for just one node	*/
					pnni_sig_dtl_one_ie_create (dest_border_node_id_str, dest_border_pg_id_str, dtl_pptr);
					
					/* Set the flag to indicate that the DTL has been created	*/
					dtl_created = OPC_TRUE;
					
					/* Set the last outgoing border node port ID	*/
					pnni_sig_last_port_set (*dtl_pptr, outgoing_port_id);
					}
				else
					{
					/* Construct the DTL from the source to destination in the NNI domain.	*/
					if (pnni_sig_interim_route_find (src_ntwk_node_objid, dest_border_node_id_str, dest_border_pg_id_str, 
							qos_class, metric, traf_params_ptr, qos_params_ptr, dtl_pptr, AMSC_ATM_DR_PORT_UNKNOWN, 
							OPC_NIL) == OPC_COMPCODE_FAILURE)
						{
						if ((count == (num_nodes - 1)) && (size == (num_uplinks - 1)))
							{
							/* Free the temp list	*/
							op_prg_list_free (key_lptr);
							op_prg_mem_free (key_lptr);
							
							/* printf ("Interim route finder failed\n"); */
							FRET (OPC_COMPCODE_FAILURE);
							}
						}
					else
						{
						/* Set the last outgoing border node port ID	*/
						pnni_sig_last_port_set (*dtl_pptr, outgoing_port_id);
						
						/* Set the flag to indicate that the DTL has been created	*/
						dtl_created = OPC_TRUE;
						}
					}
				
				if (dtl_created == OPC_TRUE)
					{
					/* The DTL has been built to the border node in this peer group	*/
					/* Add on the DTL IE of the two LGN nodes it needs to traverse	*/
					calling_node_id_str = atm_node_id_string_get (calling_node_id);
					called_node_id_str = atm_node_id_string_get (called_node_id);
					
					/* Construct the DTL, remember we are going source to destination  */
					dtl_ptr = pnni_sig_dtl_mem_alloc ();
					op_prg_list_insert ((*dtl_pptr)->dtl_ie_lptr, dtl_ptr, OPC_LISTPOS_TAIL);

					/* Update the size of DTL stack */	
					(*dtl_pptr)->list_size ++;
	
					if (op_prg_odb_ltrace_active ("dtl"))
						{	
						op_prg_odb_print_major ("----- Added new DTL -----", OPC_NIL);
						}
	
					/* Construct the first DTL element. The node is a complex node */
					dtl_ie_ptr = pnni_sig_dtl_info_element_mem_alloc (calling_node_id_str, common_pg_id_str, OPC_TRUE);
	
					dtl_ie_ptr->output_port_id = uplink_ig_ptr->edge_data_ptr->local_port_id;
					
					op_prg_list_insert (dtl_ptr->dtl_ie_lptr, dtl_ie_ptr, OPC_LISTPOS_TAIL);		

					/* Update the size of DTL */
					dtl_ptr->list_size ++;
	
					/* Construct the last DTL element. The node is a complex node */
					dtl_ie_ptr = pnni_sig_dtl_info_element_mem_alloc (called_node_id_str, common_pg_id_str, OPC_TRUE);
	
					dtl_ie_ptr->output_port_id = OPC_INT_UNDEF;
				
					op_prg_list_insert (dtl_ptr->dtl_ie_lptr, dtl_ie_ptr, OPC_LISTPOS_TAIL);

					/* Update the size of DTL */
					dtl_ptr->list_size ++;
						
					break;
					}
				}
			}
		
		if (dtl_created == OPC_TRUE)
			{
			/* DTL has been created. Break out	*/
			break;
			}
		}

	/* Free the temp list	*/
	op_prg_list_free (key_lptr);
	op_prg_mem_free (key_lptr);
	
	/* If no path could be found, return a failure	*/
	if (dtl_created == OPC_FALSE)
		{
		FRET (OPC_COMPCODE_FAILURE);
		}

	/* Set information in the main DTL stack. This information will be used by	*/
	/* the destination NNI node.												*/
	pnni_rte_destination_nni_node_info_set (dest_node_addr, dest_ntwk_node_objid, OPC_INT_UNDEF,
											dest_node_id_str, dest_pg_id_str, dtl_pptr);
	
	/* Free the memory allocated	*/
	op_prg_mem_free (dest_node_id_str);
	op_prg_mem_free (dest_pg_id_str);
	op_prg_mem_free (src_node_id_str);
	op_prg_mem_free (src_pg_id_str);
	op_prg_mem_free (calling_node_id_str);
	op_prg_mem_free (called_node_id_str);
	
	/* Reaching this point means success in finding the route to destination*/
	/* and DTL construction 												*/
	FRET (OPC_COMPCODE_SUCCESS);
	}


PNNIC_EXPORT Objid
pnni_sig_nni_node_objid_find (int atm_address)
	{
	List*           				proc_record_handle_list_ptr = OPC_NIL;
    int             				record_handle_list_size 	= OPC_INT_UNDEF;
    OmsT_Pr_Handle  				process_record_handle 		= OPC_NIL;
	Objid							ntwk_node_objid 			= OPC_OBJID_NULL;
	
	/** This function finds the network node object ID	**/
	/** given the ATM address of that node.				**/
	FIN (pnni_sig_nni_node_objid_find (atm_address));
	
	/* Obtain the process record handle of the ATM Layer process that resides in the local node. */
    proc_record_handle_list_ptr = op_prg_list_create ();
	
    oms_pr_process_discover (OPC_OBJID_INVALID, proc_record_handle_list_ptr,
        "protocol",         OMSC_PR_STRING,     "atm_layer",
		"atm_address", 		OMSC_PR_INT32,		atm_address,
        OPC_NIL);
 
    record_handle_list_size = op_prg_list_size (proc_record_handle_list_ptr);
	
    if (record_handle_list_size != 1)
        {
        /* Error if there are more than one ATM Layer processes in the local node. */
        op_sim_end ("Either zero or several ATM Layer processes in the local node", OPC_NIL, OPC_NIL, OPC_NIL);
        }
    else
        {
        process_record_handle = (OmsT_Pr_Handle) op_prg_list_access (proc_record_handle_list_ptr, OPC_LISTPOS_HEAD);
 
		if (oms_pr_attr_get (process_record_handle,
				"node objid",	OMSC_PR_OBJID, &ntwk_node_objid) == OPC_COMPCODE_FAILURE)
			op_sim_end ("Unable to obtain destination network node objid from process registry", OPC_NIL, OPC_NIL, OPC_NIL);
        }

	/* Deallocate the contents of the list */
	while (op_prg_list_size (proc_record_handle_list_ptr))
		op_prg_list_remove (proc_record_handle_list_ptr, OPC_LISTPOS_HEAD);
 
    /* Deallocate memory for the list pointer. */
    op_prg_mem_free (proc_record_handle_list_ptr);
	
	FRET (ntwk_node_objid);
	}


PNNIC_EXPORT void
pnni_sig_last_port_set (PnniT_DTL* dtl_pptr, int outgoing_port_id)
	{
	List*					dtl_stack_lptr = OPC_NIL;
	PnniT_DTL*				dtl_ptr = OPC_NIL;
	PnniT_DTL_Info*		 	dtl_ie_ptr = OPC_NIL;
	
	/** This function sets the outgoing port ID for the	**/
	/** last element in the DTL stack for SVCC setup.	**/
	FIN (pnni_sig_last_port_set (dtl_pptr, outgoing_port_id));

	dtl_stack_lptr = dtl_pptr->dtl_ie_lptr;
	
	/* Access the last DTL stack	*/
	dtl_ptr = (PnniT_DTL*) op_prg_list_access (dtl_stack_lptr, OPC_LISTPOS_TAIL);
	
	/* Access the last element in the DTL stack	*/
	dtl_ie_ptr = (PnniT_DTL_Info*) op_prg_list_access (dtl_ptr->dtl_ie_lptr, OPC_LISTPOS_TAIL);
   
	/* Set the outgoing port id.	*/
	dtl_ie_ptr->output_port_id = outgoing_port_id;
	
	FOUT;
	}


PNNIC_EXPORT Compcode
pnni_sig_interim_route_find (Objid src_ntwk_node_objid, char* dest_node_id_str, char* dest_pg_id_str, 
							 int qos_class, int metric, AmsT_Traf_Parms* traf_params_ptr, AmsT_QoS_Parms* qos_params_ptr,
							 PnniT_DTL **dtl_pptr, int port_id, PnniT_Crankback_IE* crankback_ie)
	
	{
	PnniT_Djk_TDB*				tdb_ptr = OPC_NIL;
	PnniT_Djk_TDB_Record*		root_node_tdb_record_ptr = OPC_NIL;
	PnniT_Djk_Vertex*			dest_vertex_ptr = OPC_NIL;
	PrgT_String_Hash_Table*		spt_ptr = OPC_NIL;
	AtmT_Node_Id*			 	node_id_ptr = OPC_NIL;
	AtmT_Peer_Group_Id*			pg_id_ptr = OPC_NIL;
	char						msg0 [128] = "Unknown";
	char						*src_pg_id_str = OPC_NIL, *src_node_id_str = OPC_NIL;
	char*						node_name_str = OPC_NIL;
	int							status;
	int							success_metric;
	Boolean						PNNIC_GCAC_PERFORM = OPC_TRUE;
	
	/* Preferred routing */
	char*						nbr_node_id_str_ptr = OPC_NIL;
	PnniT_Djk_TDB_Record*		src_node_tdb_record_ptr = OPC_NIL;
	PrgT_String_Hash_Table*		global_tdb_hash_table_ptr = pnni_rte_support_tdb_htable_get ();
	PrgT_String_Hash_Table*		gbl_node_name_hash_tbl_ptr = pnni_gbl_support_node_names_table_get ();
	AmsT_Rte_Protocol 			rte_protocol = pnni_rte_routing_protocol_get ();

	/** This function is used to construct DTL between two nodes 			**/
	FIN (pnni_sig_interim_route_find (<args>));

	/* Obtain source node information 										*/
	if (OPC_COMPCODE_FAILURE == (pnni_sig_node_info_get (src_ntwk_node_objid, &node_id_ptr, &pg_id_ptr)))
		FRET (OPC_COMPCODE_FAILURE);

	src_node_id_str = atm_node_id_string_get (node_id_ptr);
	src_pg_id_str 	= atm_peer_group_id_string_get (pg_id_ptr);

	op_prg_odb_bkpt ("dtl");
	
	if (op_prg_odb_ltrace_active ("dtl"))
		{
		op_prg_odb_print_major ("************** Start of DTL **************", OPC_NIL);
		
		node_name_str = (char*) prg_string_hash_table_item_get (gbl_node_name_hash_tbl_ptr, src_node_id_str);
		sprintf (msg0, "Source Node is [%s (%s)]", node_name_str, src_node_id_str);
		op_prg_odb_print_major (msg0, OPC_NIL);
		op_prg_mem_free (node_name_str);
		
		node_name_str = (char*) prg_string_hash_table_item_get (gbl_node_name_hash_tbl_ptr, dest_node_id_str);
		sprintf (msg0, "Destination Node is [%s (%s)]", node_name_str, dest_node_id_str);
		op_prg_odb_print_major (msg0, OPC_NIL);
		op_prg_mem_free (node_name_str);
		}
		

	if (rte_protocol == AmsC_Rte_Protocol_Exp_PNNI)
		{
		/* Obtain reference to the DJK TDB 	*/
		tdb_ptr = pnni_gbl_support_djk_tdb_get();
		}
	else
		{
		/* Obtain reference to the TDB of the source network node 				*/ 
		tdb_ptr = (PnniT_Djk_TDB*) prg_string_hash_table_item_get (global_tdb_hash_table_ptr, src_pg_id_str);
		}

	/* Obtain reference to the TDB record of the source network node.		*/
	/* This is required to get access to the shortest path tree.			*/
	root_node_tdb_record_ptr = (PnniT_Djk_TDB_Record *) prg_string_hash_table_item_get (tdb_ptr->nodal_info_htable_ptr, 
																						src_node_id_str);
	
	op_prg_mem_free (src_node_id_str);
	op_prg_mem_free (src_pg_id_str);
	
	/* Initialize the local variable - success metric */
	success_metric = root_node_tdb_record_ptr->success_metric;
	
	/* Preferred routing: If the outgoing port is specified, route from the	*/
	/* neighbor connected to the link off the port. If there is no neighbor	*/
	/* or the port was not specified, route from the source node.			*/
	if (port_id != AMSC_ATM_DR_PORT_UNKNOWN)
		{
		if ((nbr_node_id_str_ptr = pnni_sig_get_nbr_on_port (port_id, root_node_tdb_record_ptr)) != OPC_NIL)
			{
			src_node_tdb_record_ptr = root_node_tdb_record_ptr;
			root_node_tdb_record_ptr = (PnniT_Djk_TDB_Record *) prg_string_hash_table_item_get (tdb_ptr->nodal_info_htable_ptr, 
											nbr_node_id_str_ptr);
			}
		}

	do 
		{		
		/* Always compute the shortest path tree */			
		dest_vertex_ptr = pnni_sig_optimized_route_compute (root_node_tdb_record_ptr, qos_class, metric, traf_params_ptr, 
								qos_params_ptr, dest_node_id_str, dest_pg_id_str, &success_metric);
		
		if (dest_vertex_ptr == OPC_NIL)
			{
			/* Crankback: Set the crankback_ie to be returned with the release	*/
			/* message  unless it already has previous crankback information	*/
			/* && (crankback_ie->cause != PNNIC_CRANKBACK_UNSET) */
			if (crankback_ie != OPC_NIL)
				{
				pnni_sig_crankback_ie_set (crankback_ie, PnniC_Blocked_Node, PNNIC_CRANKBACK_DEST_UNREACHABLE,
						src_ntwk_node_objid, OPC_INT_UNDEF);
				}
			
			FRET (OPC_COMPCODE_FAILURE);
			}
	
		/* Disable the GCAC perform flag. By default it is enabled.	*/
		/* As G-cac is performed already when SPT is constructed, it*/
		/* need not be performed again during DTL construction.		*/
		PNNIC_GCAC_PERFORM = PNNIC_GCAC_PERFORM >> 1;
		
		/* Store the success metric in the root node. Future connections from	*/
		/* this node will use this metric for DTL construction.					*/
		root_node_tdb_record_ptr->success_metric= success_metric;

		/* Obtain reference to the SPT which passed the constraint test (or) */
		/* if SPT has been computed already, obtain reference to the SPT 	 */
		/* requested with the specified metric.								 */														  
		spt_ptr = root_node_tdb_record_ptr->shortest_path_tree_htable_array [qos_class][success_metric];	
		
		/* Build a DTL stack */
		status = pnni_sig_dtl_generate (root_node_tdb_record_ptr, dest_vertex_ptr, qos_class, success_metric, 
					traf_params_ptr, PNNIC_GCAC_PERFORM, dtl_pptr, port_id, src_node_tdb_record_ptr, qos_params_ptr);		
		
		/* && (crankback_ie->cause != PNNIC_CRANKBACK_UNSET) */
		if (status == PNNIC_GCAC_FAILED)
			{
			if (crankback_ie != OPC_NIL)
				{
				pnni_sig_crankback_ie_set (crankback_ie, PnniC_Blocked_Node, PNNIC_CRANKBACK_DEST_UNREACHABLE,
						src_ntwk_node_objid, OPC_INT_UNDEF);
				}		   
				
			FRET (OPC_COMPCODE_FAILURE);
			} 
		
		/* If a preferred port was specified and the DTL failed, try routing 	*/
		/*  with an unspecified port (ie. next hop is not predetermined).		*/
		if (status == PNNIC_PREF_DTL_BUILD_FAILURE)
			{
			if (op_prg_odb_ltrace_active ("dtl"))
				op_prg_odb_print_major ("DTL generation from the specified output port failed.", 
						"Attempting to route from another port.", OPC_NIL);
			root_node_tdb_record_ptr = (PnniT_Djk_TDB_Record *) prg_string_hash_table_item_get (tdb_ptr->nodal_info_htable_ptr, 
											src_node_tdb_record_ptr->nodal_ig_ptr->vertex_data_ptr->pnni_node_id_str);
		
			src_node_tdb_record_ptr = OPC_NIL;
			}
	
		} while ((status == PNNIC_PREF_DTL_BUILD_FAILURE) && (src_node_tdb_record_ptr != OPC_NIL));
	
	if (status == PNNIC_DTL_BUILD_SUCCESS)
		{
		FRET (OPC_COMPCODE_SUCCESS);
		}
	else
		{
		pnni_rte_dtl_build_failure_log_write ("the path to destination has a failed link or a node");
		
		/* && (crankback_ie->cause != PNNIC_CRANKBACK_UNSET) */
		/* Crankback: Set the crankback_ie to be returned with the release	*/
		/* message  unless it already has previous crankback information	*/ 
		if (crankback_ie != OPC_NIL)
			{
			pnni_sig_crankback_ie_set (crankback_ie, PnniC_Blocked_Node, PNNIC_CRANKBACK_DEST_UNREACHABLE,
					src_ntwk_node_objid, OPC_INT_UNDEF);
			}
		
		FRET (OPC_COMPCODE_FAILURE);
		}
	}


PNNIC_EXPORT PnniT_DTL*
pnni_sig_dtl_mem_alloc (void)
	{
	PnniT_DTL*	dtl_ptr;
	static Boolean          dtl_PnniT_DTL_pmo_defined = OPC_FALSE;
	static Pmohandle        dtl_PnniT_DTL_pmh;
	
	
	FIN (pnni_sig_dtl_mem_alloc (void));
	
	
    if (dtl_PnniT_DTL_pmo_defined == OPC_FALSE)
        {
        /* Prevent redundant definition.							*/
        dtl_PnniT_DTL_pmo_defined = OPC_TRUE;
		
		/* Only 10 Row's are allowed... but more will be automatically get allocated if required. */
        dtl_PnniT_DTL_pmh = op_prg_pmo_define ("DTL 'Stack-Row' Memory Pool", sizeof (PnniT_DTL), 10);

        }

    dtl_ptr = (PnniT_DTL*) op_prg_pmo_alloc (dtl_PnniT_DTL_pmh);
		
	dtl_ptr->dtl_ie_lptr = op_prg_list_create ();
	
	/* Transit Pointer will be updated by the DTL processor */
	dtl_ptr->dtl_transit_pointer = 0;
	
	dtl_ptr->list_size = 0; 	
	
	dtl_ptr->dest_ntwk_node_objid = OPC_OBJID_NULL;
	
	FRET (dtl_ptr);
	}

PNNIC_EXPORT Compcode
pnni_sig_gcac_perform (int qos_class, int metric, AmsT_Traf_Parms* traf_params_ptr,	
					   Boolean nbr_is_complex, PnniT_Vertex_Data* vertex_data_ptr,
					   PnniT_Djk_Edge* edge_ptr, int dir)
	{
	double 				c = 0.0;
	double				AvCR = 0.0;
	double				out_pcr, in_pcr, out_scr, in_scr, out_mcr, in_mcr;
	char    			qos_string [5][10] = {"CBR", "RT_VBR", "NRT_VBR", "ABR", "UBR"};
	char				msg0 [128], msg1 [128];
	
	/** Execute the GCAC algorithm on the link of interest. **/
	/** This function currently implements a Simple GCAC 	**/
	/** procedure.											**/
	FIN (pnni_sig_gcac_perform (<args>));
	
	/* Qos Level info is in cps. Value of "c" and complex	*/
	/* node parameters are in bps. Perform appropriate units*/
	/* conversion.											*/
	
	/* Cache the request traffic contract parameters in bps */
	out_mcr = traf_params_ptr->out_mcr * AMSC_ATM_CELL_SIZE;
	in_mcr  = traf_params_ptr->in_mcr  * AMSC_ATM_CELL_SIZE;
	out_pcr = traf_params_ptr->out_pcr * AMSC_ATM_CELL_SIZE;
	in_pcr  = traf_params_ptr->in_pcr  * AMSC_ATM_CELL_SIZE;
	out_scr = traf_params_ptr->out_scr * AMSC_ATM_CELL_SIZE;
	in_scr  = traf_params_ptr->in_scr  * AMSC_ATM_CELL_SIZE;
	
	/* qos level will be NIL if the requested service category is not supported */
	if (edge_ptr->ra_ig [qos_class][dir] == OPC_NIL)
		FRET (OPC_COMPCODE_FAILURE);
	
	switch (qos_class)
		{
		case AMSC_QOS_CLASS_CBR:	
		case AMSC_QOS_CLASS_RT_VBR:
		case AMSC_QOS_CLASS_NRT_VBR:
			{
			/* AvCR in outgoing direction of all links */
			AvCR = edge_ptr->ra_ig [qos_class][dir]->avail_cell_rate;
						
			/* Perform GCAC for the outgoing parameters */
			c = pnni_sig_simple_gcac (out_pcr, out_scr);

			if (AvCR < c )				
				{
 				if (op_prg_odb_ltrace_active ("gcac"))
					{
					sprintf (msg0, "AvCR [%f] is less than c [%f]", AvCR, c);
					sprintf (msg1, "Requested qos category is [%s] with PCR [%f] and SCR [%f] in outgoing direction", 
											qos_string [qos_class], out_pcr, out_scr);
					op_prg_odb_print_major (msg0, msg1, OPC_NIL);
					}
						
				FRET (OPC_COMPCODE_FAILURE);
				}

			/* If a neighbor node is complex, check complex nodal state parameters  */
			/* support outgoing traffic contract parameters.						*/
			if (nbr_is_complex)
				{
				if (vertex_data_ptr->ra_ig [qos_class]->avail_cell_rate < c)
					{
	 				if (op_prg_odb_ltrace_active ("gcac"))
						{
						sprintf (msg0, "CNR: AvCR [%f] is less than c [%f]", vertex_data_ptr->ra_ig [qos_class]->avail_cell_rate, c);
						sprintf (msg1, "Requested qos category is [%s] with PCR [%f] and SCR [%f] in outgoing direction", 
											qos_string [qos_class], out_pcr, out_scr);
						op_prg_odb_print_major (msg0, msg1, OPC_NIL);
						}

					FRET (OPC_COMPCODE_FAILURE);
					}
				}

			/* Perform GCAC for the incoming parameters */
			c = pnni_sig_simple_gcac (in_pcr, in_scr);
			
			if (AvCR < c )				
				{				
				/* TODO - write a log message */				
				/* printf ("gcac failed for incoming direction \n"); */
 				if (op_prg_odb_ltrace_active ("gcac"))
					{
					sprintf (msg0, "AvCR [%f] is less than c [%f]", AvCR, c);
					sprintf (msg1, "Requested qos category is [%s] with PCR [%f] and SCR [%f] in incoming direction", 
											qos_string [qos_class], in_pcr, in_scr);
					op_prg_odb_print_major (msg0, msg1, OPC_NIL);
					}
						 				
				FRET (OPC_COMPCODE_FAILURE);
				}
			
			/* If a neighbor node is complex, check complex nodal state parameters  */
			/* support incoming traffic contract parameters.						*/
			if (nbr_is_complex)
				{
				if (vertex_data_ptr->ra_ig [qos_class]->avail_cell_rate < c)
					{
	 				if (op_prg_odb_ltrace_active ("gcac"))
						{
						sprintf (msg0, "CNR: AvCR [%f] is less than c [%f]", vertex_data_ptr->ra_ig [qos_class]->avail_cell_rate, c);
						sprintf (msg1, "Requested qos category is [%s] with PCR [%f] and SCR [%f] in incoming direction", 
											qos_string [qos_class], in_pcr, in_scr);
						op_prg_odb_print_major (msg0, msg1, OPC_NIL);
						}
					
					FRET (OPC_COMPCODE_FAILURE);
					}
				}
		
			break;			
			}

		case AMSC_QOS_CLASS_ABR:
			{
			/* Check if the requested MCR (in/out) is supported by the link */
			if ((edge_ptr->ra_ig [qos_class][dir]->max_cell_rate  <= 0.0) 		|| 
				(edge_ptr->ra_ig [qos_class][dir]->avail_cell_rate < out_mcr) 	||
				(edge_ptr->ra_ig [qos_class][dir]->avail_cell_rate < in_mcr))
				{
	 			if (op_prg_odb_ltrace_active ("gcac"))
					{
					sprintf (msg0, "AvCR is [%f] and MaxCR is [%f]", 
						edge_ptr->ra_ig [qos_class][dir]->avail_cell_rate, 
						edge_ptr->ra_ig [qos_class][dir]->max_cell_rate);
					
					sprintf (msg1, "Requested qos category is [%s] with MCR(out)[%f] and MCR (in) [%f]", 
											qos_string [qos_class], out_mcr, in_mcr);
					op_prg_odb_print_major (msg0, msg1, OPC_NIL);
					}
				
				FRET (OPC_COMPCODE_FAILURE);
				}

			/* Check if the requested MCR (in/out) is supported by a complex nbr node */
			if (nbr_is_complex)
				{
				if ((vertex_data_ptr->ra_ig [qos_class]->max_cell_rate <= 0.0)    || 
					(vertex_data_ptr->ra_ig [qos_class]->avail_cell_rate  < out_mcr) ||
					(vertex_data_ptr->ra_ig [qos_class]->avail_cell_rate  < in_mcr))
					{
	 				if (op_prg_odb_ltrace_active ("gcac"))
						{
						sprintf (msg0, "CNR: AvCR is [%f] and MaxCR is [%f]", vertex_data_ptr->ra_ig [qos_class]->avail_cell_rate, 
																				vertex_data_ptr->ra_ig [qos_class]->max_cell_rate);
						sprintf (msg1, "Requested qos category is [%s] with MCR(out)[%f] and MCR (in) [%f]", 
											qos_string [qos_class], out_mcr, in_mcr);
						op_prg_odb_print_major (msg0, msg1, OPC_NIL);
						}
					
					FRET (OPC_COMPCODE_FAILURE);
					}
				}			

			break;
			}


		case AMSC_QOS_CLASS_UBR:
			{
			/* Check if the MaxCR > 0.0 */
			if ((edge_ptr->ra_ig [qos_class][dir]->max_cell_rate == 0.0) 	|| 
				(edge_ptr->ra_ig [qos_class][dir]->max_cell_rate < out_pcr) ||
				(edge_ptr->ra_ig [qos_class][dir]->max_cell_rate < in_pcr))
				{
	 			if (op_prg_odb_ltrace_active ("gcac"))
					{
					sprintf (msg0, "MaxCR is [%f]", edge_ptr->ra_ig [qos_class][dir]->max_cell_rate);
					
					sprintf (msg1, "Requested qos category is [%s] with PCR(out)[%f] and PCR(in) [%f]", 
											qos_string [qos_class], out_pcr, in_pcr);
					
					op_prg_odb_print_major (msg0, msg1, OPC_NIL);
					}
				
				FRET(OPC_COMPCODE_FAILURE);
				}
			
			/* Check if the MaxCR > 0.0 for nbr complex nodes */
			if (nbr_is_complex)
				{
				if ((vertex_data_ptr->ra_ig [qos_class]->max_cell_rate == 0.0)    ||
					(vertex_data_ptr->ra_ig [qos_class]->max_cell_rate < out_pcr) ||
					(vertex_data_ptr->ra_ig [qos_class]->max_cell_rate < in_pcr))
					{
	 				if (op_prg_odb_ltrace_active ("gcac"))
						{
						sprintf (msg0, "CNR: MaxCR is [%f]", vertex_data_ptr->ra_ig [qos_class]->max_cell_rate);
						sprintf (msg1, "Requested qos category is [%s] with PCR(out)[%f] and PCR (in) [%f]", 
											qos_string [qos_class], out_pcr, in_pcr);
						op_prg_odb_print_major (msg0, msg1, OPC_NIL);
						}
					
					FRET (OPC_COMPCODE_FAILURE);
					}
				}			
			
			break;
			}
			
		}	/* end of switch */
	
	
	FRET (OPC_COMPCODE_SUCCESS);
	}


/* ---------- (SECTION [DTL Generation] - Internal Function Definitions) ------------ */
	
static int
pnni_sig_dtl_generate (PnniT_Djk_TDB_Record* root_node_tdb_record_ptr, PnniT_Djk_Vertex* vertex_ptr,
					   int qos_class, int metric, AmsT_Traf_Parms* traf_params_ptr, 
					   unsigned int gcac_perform, PnniT_DTL **dtl_pptr, int port_id,
					   PnniT_Djk_TDB_Record* src_node_tdb_record_ptr, AmsT_QoS_Parms* qos_params_ptr)
	{
	PnniT_Djk_TDB*		 	tdb_ptr = OPC_NIL;
	PnniT_Djk_TDB_Record*	tdb_record_ptr = OPC_NIL;
	PnniT_DTL				*dtl_encap_ptr = OPC_NIL;
	PnniT_DTL				*dtl_ptr = OPC_NIL;
	PnniT_DTL_Info*			dtl_ie_ptr = OPC_NIL;
	PnniT_Djk_Edge*			path_ptr = OPC_NIL;
	PnniT_Djk_Edge*			best_path_ptr = OPC_NIL;
	PnniT_Djk_Edge*			path_b_ptr = OPC_NIL;
	
	char					msg0 [128] = "Unknown";
	int						count;
	int						outcome, index, size;
	int						num_backptrs;
	Boolean					gcac_failed = OPC_FALSE;
	int						load_balancing_scheme;
	char*					node_name_str = OPC_NIL;
	List*					temp_lptr = OPC_NIL;
	PnniT_Link_IG*			link_ptr = OPC_NIL;
	PrgT_String_Hash_Table*	global_tdb_hash_table_ptr = OPC_NIL;
	PrgT_String_Hash_Table*	gbl_node_name_hash_tbl_ptr = pnni_gbl_support_node_names_table_get ();
	AmsT_Rte_Protocol  		rte_protocol = pnni_rte_routing_protocol_get ();
	
	/** This function is used to build the DTL stack **/
	FIN (pnni_sig_dtl_generate (<args>));

	if (rte_protocol == AmsC_Rte_Protocol_Exp_PNNI)
		{
		/* Obtain reference to the DJK TDB 	*/
		tdb_ptr = pnni_gbl_support_djk_tdb_get();
		}
	else
		{
		global_tdb_hash_table_ptr = pnni_rte_support_tdb_htable_get ();
		}
	
	/* Get the type of load balancing scheme	*/
	if (src_node_tdb_record_ptr != OPC_NIL)
		node_name_str = (char*) prg_string_hash_table_item_get (gbl_node_name_hash_tbl_ptr, 
								src_node_tdb_record_ptr->nodal_ig_ptr->vertex_data_ptr->pnni_node_id_str);
	else
		node_name_str = (char*) prg_string_hash_table_item_get (gbl_node_name_hash_tbl_ptr, 
								root_node_tdb_record_ptr->nodal_ig_ptr->vertex_data_ptr->pnni_node_id_str);
		
	load_balancing_scheme = pnni_gbl_support_load_balancing_scheme_get (node_name_str);
	
	/* First check if the destination NNI node is not disabled */
	if ((gcac_perform) && (vertex_ptr->vertex_data_ptr->node_condition == PnniC_Node_Inactive))
		{			
		pnni_rte_gcac_failure_log_write (vertex_ptr->vertex_data_ptr->pnni_node_id_str, "Destination end station node");

		FRET (PNNIC_GCAC_FAILED);
		}

	/* Check if the DTL encapsulator already exists, which can occur with preferred routing */
	if (*dtl_pptr == OPC_NIL)
		{
		/* Construct the DTL encapsulator. It is a list of DTLs. DTL and this	*/
		/* encapsulator (stack) are of the same data structures.				*/
		dtl_encap_ptr = pnni_sig_dtl_mem_alloc ();
		}
	else
		{
		dtl_encap_ptr = *dtl_pptr;
		}
	
	/* Construct first DTL, remember we are going destination->source node  */
	dtl_ptr = pnni_sig_dtl_mem_alloc ();
	op_prg_list_insert (dtl_encap_ptr->dtl_ie_lptr, dtl_ptr, OPC_LISTPOS_HEAD);
	
	/* Update the size of DTL stack */	
	dtl_encap_ptr->list_size ++;
	
	if (op_prg_odb_ltrace_active ("dtl"))
		{	
		op_prg_odb_print_major ("----- Added new DTL -----", OPC_NIL);
		}
	
	/* Construct first DTL element */
	dtl_ie_ptr = pnni_sig_dtl_info_element_mem_alloc (vertex_ptr->vertex_data_ptr->pnni_node_id_str,
													  vertex_ptr->vertex_data_ptr->pnni_pg_id_str,
													  vertex_ptr->vertex_data_ptr->complex_node);
	
	op_prg_list_insert (dtl_ptr->dtl_ie_lptr, dtl_ie_ptr, OPC_LISTPOS_TAIL);		

	/* Update the size of DTL */
	dtl_ptr->list_size ++;
		
	if (op_prg_odb_ltrace_active ("dtl"))
		{
		node_name_str = (char*) prg_string_hash_table_item_get (gbl_node_name_hash_tbl_ptr, dtl_ie_ptr->node_id_str);
		
		if (dtl_ie_ptr->output_port_id == OPC_INT_UNDEF)
			sprintf (msg0, "DTL IE: [Node: %s (%s)\t Port:%s]", node_name_str, dtl_ie_ptr->node_id_str, "INF");
		else
			sprintf (msg0, "DTL IE: [Node: %s (%s)\t Port:%d]", node_name_str, dtl_ie_ptr->node_id_str, dtl_ie_ptr->output_port_id);
				
		op_prg_odb_print_minor (msg0, OPC_NIL);
		op_prg_mem_free (node_name_str);
		}
	
	while (OPC_TRUE)
		{
		/* Stop when the root node has been reached	*/
		if (!strcmp (vertex_ptr->vertex_data_ptr->pnni_node_id_str, 
						root_node_tdb_record_ptr->nodal_ig_ptr->vertex_data_ptr->pnni_node_id_str))
			{
			/* Preferred routing: If the source node is not the same as the root node,			*/
			/* then a preferred outgoing port was specified and we need to build the last leg 	*/
			if (src_node_tdb_record_ptr != OPC_NIL)
				{
				/* Obtain reference to the link on the specified port */
				link_ptr = pnni_sig_get_link_on_port (port_id, src_node_tdb_record_ptr);
				if (link_ptr->edge_data_ptr->link_condition ==  PnniC_Link_Condition_Down)
					{
					/* Failure if link from preferred port is not enabled 	*/
					FRET (PNNIC_PREF_DTL_BUILD_FAILURE);
					}
				
				/* Obtain parameters of the link						*/
				/* A DJK edge is created to feed to GCAC function.		*/
				path_ptr = pnni_rte_edge_mem_alloc ();
				path_ptr->edge_data_ptr = link_ptr->edge_data_ptr;
				pnni_rte_djk_edge_params_get (path_ptr, link_ptr->outgoing_raig_lptr, PNNI_DIR_OUT);			
				   			
				if (pnni_sig_gcac_perform (qos_class, metric, traf_params_ptr, 
						src_node_tdb_record_ptr->nodal_ig_ptr->vertex_data_ptr->complex_node,
						src_node_tdb_record_ptr->nodal_ig_ptr->vertex_data_ptr,
						path_ptr, PNNI_DIR_OUT) == OPC_COMPCODE_FAILURE)			   					
					{
					pnni_rte_dtl_stack_destroy (dtl_encap_ptr);			
					op_prg_mem_free (path_ptr);

					FRET (PNNIC_PREF_DTL_BUILD_FAILURE); 
					}
				else
					{
					/* Perform GCAC on the downlink if this link is a uplink*/
					/* or an induced uplink.								*/
					if (path_ptr->edge_data_ptr->link_type > 2) 
						{
						pnni_rte_djk_edge_params_get (path_ptr, link_ptr->incoming_raig_lptr, PNNI_DIR_IN);
						if (pnni_sig_gcac_perform (qos_class, metric, traf_params_ptr, 
								src_node_tdb_record_ptr->nodal_ig_ptr->vertex_data_ptr->complex_node,
								src_node_tdb_record_ptr->nodal_ig_ptr->vertex_data_ptr,
								path_ptr, PNNI_DIR_IN) == OPC_COMPCODE_FAILURE)
							{
							pnni_rte_dtl_stack_destroy (dtl_encap_ptr);		
							op_prg_mem_free (path_ptr);
							
							FRET (PNNIC_PREF_DTL_BUILD_FAILURE);
							}
						}
					}
						
				/* Free memory */
				pnni_rte_djk_edge_mem_free (path_ptr);
		   				
				/* Construct DTL for last leg */
				dtl_ie_ptr = pnni_sig_dtl_info_element_mem_alloc (src_node_tdb_record_ptr->nodal_ig_ptr->vertex_data_ptr->pnni_node_id_str, 
																	src_node_tdb_record_ptr->nodal_ig_ptr->vertex_data_ptr->pnni_pg_id_str,
																	src_node_tdb_record_ptr->nodal_ig_ptr->vertex_data_ptr->complex_node);
	
				dtl_ie_ptr->output_port_id = port_id;  
				
				op_prg_list_insert (dtl_ptr->dtl_ie_lptr, dtl_ie_ptr, OPC_LISTPOS_HEAD);		

				/* Update the size of DTL */
				dtl_ptr->list_size ++;				
				
				if (op_prg_odb_ltrace_active ("dtl"))
					{
					node_name_str = (char*) prg_string_hash_table_item_get (gbl_node_name_hash_tbl_ptr, dtl_ie_ptr->node_id_str);
					sprintf (msg0, "DTL IE: [Node: %s (%s)\t Port:%d]", node_name_str, dtl_ie_ptr->node_id_str, dtl_ie_ptr->output_port_id);		
					op_prg_odb_print_minor (msg0, OPC_NIL);
					op_prg_mem_free (node_name_str);
					}
				}
			
			break;
			}
		
		/* Create a temporary list to process	*/
		/* the backpointer based on the load	*/
		/* balancing scheme. Do this only if	*/
		/* there is more than one backpointer	*/
		temp_lptr = op_prg_list_create ();
		num_backptrs = op_prg_list_size (vertex_ptr->back_node_lptr);
		
		if (num_backptrs > 1)
			{
			switch (load_balancing_scheme)
				{
				case (PNNIC_LOAD_BAL_MAX):
					{
					/* Sort the list of backpointer edges with the highest 		*/
					/* available bandwidth first and then the one with the next	*/
					/* highest and so on 										*/
					
					/* Sort the list of backpointers based	*/
					/* on the available bandwidth			*/
					while (op_prg_list_size (vertex_ptr->back_node_lptr) > 0)
						{
						best_path_ptr = (PnniT_Djk_Edge *) op_prg_list_access (vertex_ptr->back_node_lptr, 0);
						index = 0;
						
						for (count = 1; count < op_prg_list_size (vertex_ptr->back_node_lptr); count++)
							{
							path_b_ptr = (PnniT_Djk_Edge *) op_prg_list_access (vertex_ptr->back_node_lptr, count);
							
							if (pnni_sig_avail_bw_compare_proc (path_b_ptr, best_path_ptr, qos_class) == 1)
								{
								best_path_ptr = path_b_ptr;
								index = count;
								}
							}
				
						best_path_ptr = (PnniT_Djk_Edge*) op_prg_list_remove (vertex_ptr->back_node_lptr, index);
						op_prg_list_insert (temp_lptr, best_path_ptr, OPC_LISTPOS_TAIL);
						}
			
					/* Copy the contents back to the vertex backnode list	*/
					for (count = 0; count < num_backptrs; count++)
						{
						best_path_ptr = (PnniT_Djk_Edge *) op_prg_list_access (temp_lptr, count);
						op_prg_list_insert (vertex_ptr->back_node_lptr, best_path_ptr, OPC_LISTPOS_TAIL);
						}
					
					break;
					}
				
				case (PNNIC_LOAD_BAL_RANDOM):
				case (PNNIC_LOAD_BAL_DISABLED):
					{
					/* Copy the contents back to the vertex backnode list	*/
					for (count = 0; count < num_backptrs; count++)
						{
						best_path_ptr = (PnniT_Djk_Edge *) op_prg_list_access (vertex_ptr->back_node_lptr, count);
						op_prg_list_insert (temp_lptr, best_path_ptr, OPC_LISTPOS_TAIL);
						}
				
					break;
					}
				}
			}
		else
			{
			/* Copy the contents back to the vertex backnode list	*/
			best_path_ptr = (PnniT_Djk_Edge *) op_prg_list_access (vertex_ptr->back_node_lptr, OPC_LISTPOS_HEAD);
			op_prg_list_insert (temp_lptr, best_path_ptr, OPC_LISTPOS_TAIL);
			}
		
		/* Find a link which supports the requested parameters 				*/
		while (op_prg_list_size (temp_lptr) > 0)
			{
			/* Choose the path back to the source	*/
			/* ordered based on the load balancing	*/
			/* scheme								*/
			switch (load_balancing_scheme)
				{
				case (PNNIC_LOAD_BAL_MAX):
				case (PNNIC_LOAD_BAL_DISABLED):
					{
					/* Choose the path back to the source with	*/
					/* the highest available bandwidth first	*/	
					/* The list is already sorted at this point	*/
					path_ptr = (PnniT_Djk_Edge *) op_prg_list_remove (temp_lptr, 0);
				
					break;
					}
					
				case (PNNIC_LOAD_BAL_RANDOM):
					{
					/* Choose one backpointer randomly based	*/
					/* on a uniform distribution				*/
					size = op_prg_list_size (temp_lptr);
					outcome = (int) op_dist_uniform ((double) size);
					path_ptr = (PnniT_Djk_Edge *) op_prg_list_remove (temp_lptr, outcome);
					
					break;
					}
				}

			/* Consider a link iff it is enabled */
			if (path_ptr->edge_data_ptr->link_condition == PnniC_Link_Condition_Down)
				continue;
			
			if (gcac_perform)
				{
				if (pnni_sig_gcac_perform (qos_class, metric, traf_params_ptr, 
											vertex_ptr->vertex_data_ptr->complex_node, vertex_ptr->vertex_data_ptr, 
											path_ptr, PNNI_DIR_OUT) == OPC_COMPCODE_FAILURE)
					{
					gcac_failed = OPC_TRUE;
					
					/* Continue and try other links if there are multiple	*/
					/* paths to the destination node.						*/
					continue;
					}
				else
					{
					/* Perform GCAC on the downlink if this link is a uplink*/
					/* or an induced uplink.								*/
					if ((path_ptr->edge_data_ptr->link_type > 2) &&
						(pnni_sig_gcac_perform (qos_class, metric, traf_params_ptr, 
							vertex_ptr->vertex_data_ptr->complex_node, vertex_ptr->vertex_data_ptr, 
							path_ptr, PNNI_DIR_IN) == OPC_COMPCODE_FAILURE))
						{
						gcac_failed = OPC_TRUE;
					
						/* Continue and try other links if there are multiple	*/
						/* paths to the destination node.						*/
						continue;
						}
						
					/* A path has been identified which passed the GCAC test*/
					gcac_failed = OPC_FALSE;
					break;
					}
				}
			else
				{
				/* Break if a healthy link has  been	*/
				/* identified if GCAC is not performed.	*/
				break;
				}
			}
	
		/* Free the temporary list	*/
		op_prg_mem_free (temp_lptr);
		
		/* Obtain reference to backnode */
		vertex_ptr = path_ptr->back_node_djk_vertex_ptr;

		/* DTL build is a failure if						*/
		/*	- The node connecting the link is disabled or	*/
		/*	- The link is disabled.							*/
		if ((vertex_ptr->vertex_data_ptr->node_condition == PnniC_Node_Inactive) || 
				(path_ptr->edge_data_ptr->link_condition == PnniC_Link_Condition_Down))
			{
			pnni_rte_dtl_stack_destroy (dtl_encap_ptr);			

			if (op_prg_odb_ltrace_active ("dtl"))
				op_prg_odb_print_major ("Aborting DTL build",
										"A failed node/link identified on the path to destination", 
										OPC_NIL);
			
			/* If GCAC perform flag is set, report a node 	*/
			/* or link failure as gcac failure.				*/
			if (gcac_perform)
				{
				FRET (PNNIC_GCAC_FAILED);
				}
			else
				{
				FRET (PNNIC_DTL_BUILD_FAILURE);
				}
			}

		/* GCAC is considered to have failed if 			*/
		/*	- The link did not pass the bandwidth check or 	*/
		/* Special processing required by the invoker if 	*/
		/* G-CAC failed. Pass a flag to the invoker.	 	*/
		if (gcac_failed) 
			{			
			pnni_rte_dtl_stack_destroy (dtl_encap_ptr);			
			
			FRET (PNNIC_GCAC_FAILED);
			}

			
		/* If the link to backnode is a form of uplink, do special processing */
		if ((path_ptr->edge_data_ptr->link_type == PnniC_Up_Link) || 
			(path_ptr->edge_data_ptr->link_type == PnniC_Induced_Up_Link))
			{
			if (rte_protocol == AmsC_Rte_Protocol_An_PNNI)
				{
				/* Find the TDB of back-node also which is now a down-node	*/
				tdb_ptr = (PnniT_Djk_TDB*) prg_string_hash_table_item_get (global_tdb_hash_table_ptr, 
														vertex_ptr->vertex_data_ptr->pnni_pg_id_str);
				}
			
			/* Create an element for downnode's parent in the DTL as previous node	*/
			tdb_record_ptr = (PnniT_Djk_TDB_Record*) prg_string_hash_table_item_get
									(tdb_ptr->nodal_info_htable_ptr, vertex_ptr->vertex_data_ptr->pnni_node_id_str);
			
			if (rte_protocol == AmsC_Rte_Protocol_Exp_PNNI)
				{
				dtl_ie_ptr = pnni_sig_dtl_info_element_mem_alloc (tdb_record_ptr->nodal_ig_ptr->parent_node_id_str,
																	tdb_record_ptr->nodal_ig_ptr->parent_node_pg_id_str,
																	tdb_record_ptr->nodal_ig_ptr->vertex_data_ptr->complex_node);
				}
			else
				{
				dtl_ie_ptr = pnni_sig_dtl_info_element_mem_alloc (tdb_ptr->pgl_node_id_str_ptr, tdb_ptr->pgl_pg_id_str_ptr,
																	tdb_record_ptr->nodal_ig_ptr->vertex_data_ptr->complex_node);
				}
			
			op_prg_list_insert (dtl_ptr->dtl_ie_lptr, dtl_ie_ptr, OPC_LISTPOS_HEAD);			
		
			/* Update the size of DTL */			
			dtl_ptr->list_size ++;
			
			if (op_prg_odb_ltrace_active ("dtl"))
				{
				node_name_str = (char*) prg_string_hash_table_item_get (gbl_node_name_hash_tbl_ptr, dtl_ie_ptr->node_id_str);
				sprintf (msg0, "DTL IE: [Node: %s (%s)\t Port:%s]", node_name_str, dtl_ie_ptr->node_id_str, "INF");
				op_prg_odb_print_minor (msg0, OPC_NIL);
				op_prg_mem_free (node_name_str);
				}
				
			/* Create a new DTL for the new level of the downnode  */
			dtl_ptr = pnni_sig_dtl_mem_alloc ();
			op_prg_list_insert (dtl_encap_ptr->dtl_ie_lptr, dtl_ptr, OPC_LISTPOS_HEAD);
		
			/* Update the size of DTL stack */
			dtl_encap_ptr->list_size ++;
			
			if (op_prg_odb_ltrace_active ("dtl"))
				{
				op_prg_odb_print_major ("----- Added new DTL -----", OPC_NIL);
				}
			}

		/* Insert info about this backnode in the DTL */	
		dtl_ie_ptr = pnni_sig_dtl_info_element_mem_alloc (vertex_ptr->vertex_data_ptr->pnni_node_id_str,
															vertex_ptr->vertex_data_ptr->pnni_pg_id_str,
															vertex_ptr->vertex_data_ptr->complex_node);
		
		if (vertex_ptr->vertex_data_ptr->complex_node)
			{
			dtl_ie_ptr->output_port_id = OPC_INT_UNDEF;
			}
		else
			{
			dtl_ie_ptr->output_port_id = path_ptr->edge_data_ptr->local_port_id;
			}

		op_prg_list_insert (dtl_ptr->dtl_ie_lptr, dtl_ie_ptr, OPC_LISTPOS_HEAD);					

		/* Update the size of DTL */
		dtl_ptr->list_size ++;

		/* Check if the current DTL row has exceeded maximum hops */
		if (dtl_ptr->list_size > PNNIC_MAX_HOPS_IN_DTL)
			{
			if (op_prg_odb_ltrace_active ("dtl"))
				op_prg_odb_print_major ("Aborting DTL build",
										"DTL not constructed as it exceeded 20 hops", 
										OPC_NIL);
			
			pnni_rte_dtl_stack_destroy (dtl_encap_ptr);			
		
			/* sprintf (msg0, "number of hops in peer group %s exceeded 20", dtl_ie_ptr->pg_id_str); */
			pnni_rte_dtl_build_failure_log_write ("number of hops in peer group exceeded 20");
			
			/* Return a failure signal */
			FRET (PNNIC_DTL_BUILD_FAILURE);
			}
			

		if (op_prg_odb_ltrace_active ("dtl"))
			{
			node_name_str = (char*) prg_string_hash_table_item_get (gbl_node_name_hash_tbl_ptr, dtl_ie_ptr->node_id_str);
			if (dtl_ie_ptr->output_port_id == OPC_INT_UNDEF)
				sprintf (msg0, "DTL IE: [Node: %s (%s)\t Port:%s]", node_name_str, dtl_ie_ptr->node_id_str, "INF");
			else	
				sprintf (msg0, "DTL IE: [Node: %s (%s)\t Port:%d]", node_name_str, dtl_ie_ptr->node_id_str, dtl_ie_ptr->output_port_id);
		
			op_prg_odb_print_minor (msg0, OPC_NIL);
			op_prg_mem_free (node_name_str);
			}
		} /* end of while */	

	if (op_prg_odb_ltrace_active ("dtl"))
		op_prg_odb_print_major ("************** End of DTL **************", OPC_NIL);
	
	/* Check if the number of DTLs in the stack have exceeded pre-defined limit */
	if (dtl_encap_ptr->list_size > PNNIC_MAX_DTL_LEVELS)
		{
		if (op_prg_odb_ltrace_active ("dtl"))
			op_prg_odb_print_major ("Aborting DTL build",
									"DTL not constructed as it exceeded 10 levels", OPC_NIL);
			
		pnni_rte_dtl_stack_destroy (dtl_encap_ptr);
		
		pnni_rte_dtl_build_failure_log_write ("number of hierarchical levels exceeded 10");
	
		/* Return a failure signal */
		FRET (PNNIC_DTL_BUILD_FAILURE);
		}

	/* Reaching this point means the DTL has been constructed successfully 	*/
	*(dtl_pptr) = dtl_encap_ptr;

	FRET (PNNIC_DTL_BUILD_SUCCESS);
	}


PNNIC_EXPORT void
pnni_sig_dtl_copy (PnniT_DTL** dtl_pptr, PnniT_DTL* orig_dtl_stack_ptr)
	{
	PnniT_DTL				*dtl_encap_ptr = OPC_NIL;
	PnniT_DTL				*dtl_ptr = OPC_NIL, *orig_dtl_ptr = OPC_NIL;
	PnniT_DTL_Info			*dtl_ie_ptr = OPC_NIL, *orig_dtl_ie_ptr = OPC_NIL;
	int						i, j;
	
	/** Copy the DTL in case crankback returns to this node **/
	FIN (pnni_sig_dtl_copy (<args>));
	
	/* Allocate memory for new dtl stack */
	dtl_encap_ptr = pnni_sig_dtl_mem_alloc ();
	
	/* Copy main stack information */
	dtl_encap_ptr->list_size = orig_dtl_stack_ptr->list_size;
	dtl_encap_ptr->dest_ntwk_node_objid = orig_dtl_stack_ptr->dest_ntwk_node_objid;
	dtl_encap_ptr->dest_node_id_str = orig_dtl_stack_ptr->dest_node_id_str;
	dtl_encap_ptr->dest_pg_id_str = orig_dtl_stack_ptr->dest_pg_id_str;
	dtl_encap_ptr->dest_flat_address = orig_dtl_stack_ptr->dest_flat_address;
	dtl_encap_ptr->dest_ntwk_node_flat_address = orig_dtl_stack_ptr->dest_ntwk_node_flat_address;
	
	/* Copy each DTL and the DTL IEs in them */
	for (i = 0; i < orig_dtl_stack_ptr->list_size; i++)
		{		
		orig_dtl_ptr = (PnniT_DTL*) op_prg_list_access (orig_dtl_stack_ptr->dtl_ie_lptr, i);
		
		/* Allocate memory for the dtl copy */
		dtl_ptr = pnni_sig_dtl_mem_alloc ();
		dtl_ptr->list_size = orig_dtl_ptr->list_size;
		dtl_ptr->dtl_transit_pointer = orig_dtl_ptr->dtl_transit_pointer;
				
		for (j = 0; j < dtl_ptr->list_size; j++)
			{
			orig_dtl_ie_ptr = (PnniT_DTL_Info*) op_prg_list_access (orig_dtl_ptr->dtl_ie_lptr, j);
			
			/* Allocate memory for each dtl IE */
			dtl_ie_ptr = (PnniT_DTL_Info*) op_prg_mem_alloc (sizeof (PnniT_DTL_Info));
   	
			dtl_ie_ptr->node_id_str = (char*) op_prg_mem_alloc (strlen (orig_dtl_ie_ptr->node_id_str) * sizeof (char) + 1);
			strcpy (dtl_ie_ptr->node_id_str, orig_dtl_ie_ptr->node_id_str);
	
			dtl_ie_ptr->pg_id_str = (char*) op_prg_mem_alloc (strlen (orig_dtl_ie_ptr->pg_id_str) * sizeof (char) + 1);
			strcpy (dtl_ie_ptr->pg_id_str, orig_dtl_ie_ptr->pg_id_str);
	
			dtl_ie_ptr->output_port_id = orig_dtl_ie_ptr->output_port_id;
			dtl_ie_ptr->complex_node = orig_dtl_ie_ptr->complex_node;
			
			op_prg_list_insert (dtl_ptr->dtl_ie_lptr, dtl_ie_ptr, j);		
			}
			
		op_prg_list_insert (dtl_encap_ptr->dtl_ie_lptr, dtl_ptr, i);
		}
	
	*(dtl_pptr) = dtl_encap_ptr;
	
	FOUT;
	}


static void
pnni_sig_dtl_one_ie_create (char* node_id_str, char* pg_id_str, PnniT_DTL** dtl_pptr)
	{
	PnniT_DTL					*dtl_encap_ptr = OPC_NIL,
								*dtl_ptr = OPC_NIL;
	PnniT_DTL_Info			   	*dtl_ie_ptr = OPC_NIL;
	char		   				msg0 [128];
	char*						node_name_str = OPC_NIL;
	PrgT_String_Hash_Table*		gbl_node_name_hash_tbl_ptr = pnni_gbl_support_node_names_table_get ();
	
	FIN (pnni_sig_dtl_one_ie_create (char* node_id_str, char* pg_id_str, PnniT_DTL** dtl_pptr));
	
	/* Check if the DTL encapsulator already exists, which can occur with preferred routing */
	if (*dtl_pptr == OPC_NIL)
		{
		/* Construct the DTL encapsulator. It is a list of DTLs. DTL and  this	*/
		/* encapsulator (stack) are of the same data structures.				*/
		dtl_encap_ptr = pnni_sig_dtl_mem_alloc ();
		}
	else
		{
		dtl_encap_ptr = *dtl_pptr;
		}
	
	/* Construct first DTL, remember we are going destination->source node  */
	dtl_ptr = pnni_sig_dtl_mem_alloc ();
	op_prg_list_insert (dtl_encap_ptr->dtl_ie_lptr, dtl_ptr, OPC_LISTPOS_HEAD);

	/* Update the size of DTL stack */	
	dtl_encap_ptr->list_size ++;
	
	if (op_prg_odb_ltrace_active ("dtl"))
		{	
		op_prg_odb_print_major ("----- Added new DTL -----", OPC_NIL);
		}
	
	/* Construct first DTL element */
	dtl_ie_ptr = pnni_sig_dtl_info_element_mem_alloc (node_id_str, pg_id_str, OPC_FALSE);
	
	op_prg_list_insert (dtl_ptr->dtl_ie_lptr, dtl_ie_ptr, OPC_LISTPOS_TAIL);		

	/* Update the size of DTL */
	dtl_ptr->list_size ++;
		
	if (op_prg_odb_ltrace_active ("dtl"))
		{
		node_name_str = (char*) prg_string_hash_table_item_get (gbl_node_name_hash_tbl_ptr, dtl_ie_ptr->node_id_str);
		sprintf (msg0, "DTL IE: [Node: %s (%s)\t Port:%s]", node_name_str, dtl_ie_ptr->node_id_str, "INF");		
		op_prg_odb_print_minor (msg0, OPC_NIL);
		op_prg_mem_free (node_name_str);
		}
		
	*(dtl_pptr) = dtl_encap_ptr;
	
	FOUT;	
	}

PNNIC_EXPORT Compcode
pnni_sig_node_info_get (Objid node_objid, AtmT_Node_Id** node_id_ptr, AtmT_Peer_Group_Id** pg_id_ptr)
	{
    List*           		proc_record_handle_list_ptr = OPC_NIL;
    int            			record_handle_list_size 	= OPC_INT_UNDEF;
    OmsT_Pr_Handle  		process_record_handle 		= OPC_NIL;
	AtmT_Node_Id ** 		atm_node_id_parray			= OPC_NIL;
	AtmT_Peer_Group_Id**	atm_pg_id_parray			= OPC_NIL;
	
	/** Discover State information **/
    FIN (pnni_sig_node_info_get (<args>));
 
    /* Obtain the process record handle of the ATM Layer process that resides in the local node. */
    proc_record_handle_list_ptr = op_prg_list_create ();
    oms_pr_process_discover (OPC_OBJID_INVALID, proc_record_handle_list_ptr,
        "node objid",       OMSC_PR_OBJID,      node_objid,
        "protocol",         OMSC_PR_STRING,     "pnni",
        OPC_NIL);
 
    record_handle_list_size = op_prg_list_size (proc_record_handle_list_ptr);
	
    if (record_handle_list_size != 1)
        {
		/* Return the failure status to tell the caller that PNNI could not be found	*/
		FRET (OPC_COMPCODE_FAILURE);
		
        /* Error if there are more than one ATM Layer processes in the local node. */
		/* pnni_sig_error ("Either zero or several PNNI processes in the network node", OPC_NIL, OPC_NIL); */
        }
    else
        {		
        process_record_handle = (OmsT_Pr_Handle) op_prg_list_access (proc_record_handle_list_ptr, OPC_LISTPOS_HEAD);
		
		if (oms_pr_attr_get (process_record_handle, "node_id_info",			OMSC_PR_POINTER, &atm_node_id_parray) 	== OPC_COMPCODE_FAILURE ||
			oms_pr_attr_get (process_record_handle, "peer_group_id_info",	OMSC_PR_POINTER, &atm_pg_id_parray) 	== OPC_COMPCODE_FAILURE)
			pnni_sig_error ("Unable to obtain Node ID array", OPC_NIL, OPC_NIL);
		}
	
	*(node_id_ptr) = atm_node_id_parray [0];
	*(pg_id_ptr)   = atm_pg_id_parray [0];
	
	/* Deallocate the contents of the list */
	while (op_prg_list_size (proc_record_handle_list_ptr))
		op_prg_list_remove (proc_record_handle_list_ptr, OPC_LISTPOS_HEAD);
 
    /* Deallocate memory for the list pointer. */
    op_prg_mem_free (proc_record_handle_list_ptr);
	
	FRET (OPC_COMPCODE_SUCCESS);
	}


static PnniT_DTL_Info*
pnni_sig_dtl_info_element_mem_alloc (char* node_id_str, char* pg_id_str, Boolean is_complex)
	{
	PnniT_DTL_Info*		dtl_ie_ptr = OPC_NIL;  
	static Boolean      dtl_PnniT_DTL_Info_pmo_defined = OPC_FALSE;
	static Pmohandle    dtl_PnniT_DTL_Info_pmh;
	
	/** Function used to allocate memory and initialize the **/
	/** memory for a DTL Information Element.				**/
	FIN (pnni_sig_dtl_info_element_mem_alloc (<args>));
	
	
    if (dtl_PnniT_DTL_Info_pmo_defined == OPC_FALSE)
        {
        /* Prevent redundant definition.							*/
        dtl_PnniT_DTL_Info_pmo_defined = OPC_TRUE;

		/* Only allowed 20 IE's per row... but more will automatically get allocated if required */
        dtl_PnniT_DTL_Info_pmh = op_prg_pmo_define ("DTL 'IE' Memory Pool", sizeof (PnniT_DTL_Info), 20);

        }

    dtl_ie_ptr = (PnniT_DTL_Info*) op_prg_pmo_alloc (dtl_PnniT_DTL_Info_pmh);
	
	if (dtl_ie_ptr == OPC_NIL)
		pnni_sig_error ("Unable to allocate memory for a DTL Information element", OPC_NIL, OPC_NIL);
	
	/* Separate memory is allocated as DTL IEs are destroyed by the destination node */
	/* or by an interim node or by the node constructing it if a exception occurs.	 */
	dtl_ie_ptr->node_id_str = (char*) op_prg_mem_alloc (strlen (node_id_str) * sizeof (char) + 1);
	strcpy (dtl_ie_ptr->node_id_str, node_id_str);
	
	/* Peer group information is not necessary */
	if (pg_id_str != OPC_NIL)
		{
		dtl_ie_ptr->pg_id_str = (char*) op_prg_mem_alloc (strlen (pg_id_str) * sizeof (char) + 1);
		strcpy (dtl_ie_ptr->pg_id_str, pg_id_str);
		}
	
	dtl_ie_ptr->output_port_id = OPC_INT_UNDEF;
	dtl_ie_ptr->complex_node = is_complex;
	
	FRET (dtl_ie_ptr);
	}


PNNIC_EXPORT void
pnni_rte_dtl_stack_destroy (PnniT_DTL* dtl_stack_to_destroy_ptr)
	{	
	/** This function is used to destroy a DTL stack, including **/
	/** elements in each DTL row of the stack.					**/
	FIN (pnni_rte_dtl_stack_destroy (PnniT_DTL* dtl_stack_to_destroy_ptr));
	
	/* Destroy the constructed DTL stack and its contents */
	while (op_prg_list_size (dtl_stack_to_destroy_ptr->dtl_ie_lptr) > 0)
		{
		/* Destroy each entry in the DTL stack built by this function */
		pnni_sig_dtl_pop_from_stack	(dtl_stack_to_destroy_ptr->dtl_ie_lptr);
		dtl_stack_to_destroy_ptr->list_size--;				
		}

	/* Free the memory allocate to the stack itself */
	op_prg_mem_free (dtl_stack_to_destroy_ptr);

	FOUT;
	}


				
			
static double
pnni_sig_simple_gcac (double pcr, double scr)
	{
	double 	x,c;
	FIN (pnni_sig_simple_gcac (pcr, scr));

	/* Avoid divide-by-zero */
	if (scr > 0.0)
		x = pcr/scr;

	if (x > 39.0)
		{
		c = scr * (0.0145 * x + 4.22);
		}
	else if (x > 5.0)
		{
		c = scr * (0.042 * x + 3.14);
		}
	else
		{
		c = scr * (0.48 * x + 0.52);
		}
	
	/* The value of c is in bps */	
	FRET (c);
	}


static PnniT_Djk_Vertex*
pnni_rte_destination_vertex_obtain (char* dest_node_id_str, char* dest_pg_id_str, PnniT_Djk_TDB_Record* root_node_ptr, 
									int qos_class, int metric)
	{	
	PnniT_Djk_Vertex* 			vertex_ptr = OPC_NIL;
	PnniT_Djk_TDB* 				tdb_ptr = OPC_NIL; 
	PnniT_Djk_TDB_Record*		tdb_record_ptr = OPC_NIL;
	char					    *check_node_id_str = OPC_NIL, *match_node_id_str = OPC_NIL;
	
	/** This function is used to obtain vertex from the SPT	**/
	/** which corresponds to the destination node 			**/
	FIN (pnni_rte_destination_vertex_obtain (<args>));
	
	/* The destination address can be a parent or grandparent. For example	*/
	/* the destination node id can be (A.1 or A) whereas the actual node id */
	/* is A.1.1. So using the TDB reference of the lowest level of the dest */
	/* node, loop thru all its levels, to check if destination node is in 	*/
	/* shortest path of the root node. 										*/

	/* Perform a sanity check for NIL pointer assigned to spt */
	if (root_node_ptr->shortest_path_tree_htable_array [qos_class][metric] == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Get the global DJK TDB for this node */
	tdb_ptr = pnni_gbl_support_djk_tdb_get ();
	check_node_id_str = dest_node_id_str;
	
	/* Get the TDB record of the destination network node 	*/
	tdb_record_ptr = (PnniT_Djk_TDB_Record*) prg_string_hash_table_item_get
									(tdb_ptr->nodal_info_htable_ptr, check_node_id_str);
	
	if ((tdb_record_ptr == OPC_NIL) && 
		(!strcmp (root_node_ptr->nodal_ig_ptr->vertex_data_ptr->pnni_pg_id_str, dest_pg_id_str)))
		{
		/* If the destination is in the same peer group and the current	*/
		/* node being traversed does not know of the destination, do 	*/
		/* not perform a longest prefix match. This may be the case	  	*/
		/* before the routing protocol is converged or if the			*/
		/* destination node is unreachable due to link failure, etc.	*/
		FRET (OPC_NIL);
		}
	
	if (tdb_record_ptr != OPC_NIL)
		{
		do
			{
			/* Get the destination node entry stored in the SPT by DJK algo	*/
			vertex_ptr = (PnniT_Djk_Vertex*) prg_string_hash_table_item_get 
					(root_node_ptr->shortest_path_tree_htable_array [qos_class][metric], check_node_id_str);		
			
			if (vertex_ptr != OPC_NIL)
				{
				/* Break out of the loop if the destination address is in SPT	*/	
				break;
				}
		
			/* Get key to loop to the next higher level */
			tdb_record_ptr = (PnniT_Djk_TDB_Record*) prg_string_hash_table_item_get
									(tdb_ptr->nodal_info_htable_ptr, check_node_id_str);
			check_node_id_str = tdb_record_ptr->nodal_ig_ptr->parent_node_id_str;
				
			} while (check_node_id_str != OPC_NIL);
		}
	else
		{
		/* Longest prefix match for higher level representation of destination.	    */
		/* Boolean flags indicate that we are matching against a string and that	*/
		/* we want information about the node which originated the matching IRA		*/
		match_node_id_str = pnni_sig_longest_prefix_match_dest_find (OPC_INT_UNDEF, dest_node_id_str, OPC_TRUE, OPC_TRUE);
		if (match_node_id_str != OPC_NIL)
			{
			vertex_ptr = (PnniT_Djk_Vertex*) prg_string_hash_table_item_get 
					(root_node_ptr->shortest_path_tree_htable_array [qos_class][metric], match_node_id_str);
			}
		
		op_prg_mem_free (match_node_id_str);
		}
	
	/* Return the reference to the destination node entry.  If all levels 	*/
	/* were checked and the loop ended without finding a vertex_ptr, this	*/
	/* will just return OPC_NIL.											*/	
	FRET (vertex_ptr);
	}


static PnniT_Djk_Vertex*
pnni_sig_dest_vertex_obtain (char* dest_node_id_str, char* dest_pg_id_str, 
									PnniT_Djk_TDB_Record* root_node_ptr, int qos_class, int metric)
	{	
	PnniT_Djk_Vertex* 			vertex_ptr = OPC_NIL;
	PnniT_Djk_TDB* 				tdb_ptr = OPC_NIL; 
	PrgT_String_Hash_Table*	 	global_tdb_hash_table_ptr = pnni_rte_support_tdb_htable_get ();
	
	/** This function is used to obtain vertex from the SPT	**/
	/** which corresponds to the destination node. This 	**/
	/** is called by Analytical PNNI.						**/
	FIN (pnni_sig_dest_vertex_obtain (<args>));
	
	/* The destination address can be a parent or grandparent. For example	*/
	/* the destination node id can be (A.1 or A) whereas the actual node id */
	/* is A.1.1. So using the TDB reference of the lowest level of the dest */
	/* node, loop thru all its levels, to check if destination node is in 	*/
	/* shortest path of the root node. 										*/

	/* Perform a sanity check for NIL pointer assigned to spt */
	if (root_node_ptr->shortest_path_tree_htable_array [qos_class][metric] == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Obtain reference to the TDB of the destination network node 			*/ 
	tdb_ptr = (PnniT_Djk_TDB*) prg_string_hash_table_item_get (global_tdb_hash_table_ptr, dest_pg_id_str);				

	while (tdb_ptr != OPC_NIL)
		{
		/* Obtain reference to the destination node entry stored in SPT 	*/
		/* by DJK algorithm 												*/		
		vertex_ptr = (PnniT_Djk_Vertex*) prg_string_hash_table_item_get 
												(root_node_ptr->shortest_path_tree_htable_array [qos_class][metric],
												 dest_node_id_str);

		if (vertex_ptr != OPC_NIL)
			{
			/* Break out of the loop if the destination address is in SPT	*/	
			break;
			}
		else
			{
			/* If there is no higher level, break out of the loop 			*/
			if (tdb_ptr->pgl_node_id_str_ptr == OPC_NIL)
				{
				FRET (OPC_NIL);
				}
			else
				{
				/* loop to next higher level 								*/
				dest_node_id_str = tdb_ptr->pgl_node_id_str_ptr;
			
				tdb_ptr = (PnniT_Djk_TDB*) prg_string_hash_table_item_get 
													(global_tdb_hash_table_ptr, tdb_ptr->pgl_pg_id_str_ptr);
				}
			}
		
		} /* end of while for destination node find in SPT */

	FRET (vertex_ptr);
	}


static PnniT_Djk_Vertex*
pnni_sig_optimized_route_compute (PnniT_Djk_TDB_Record* root_node_ptr, int qos_class, int metric, 
								  AmsT_Traf_Parms* traf_params_ptr, AmsT_QoS_Parms* qos_params_ptr, 
								  char* dest_node_id_str, char* dest_pg_id_str, int* success_metric_ptr)
	{
	PnniT_Djk_Vertex*	dest_vertex_ptr = OPC_NIL;
	double				ctd_cost = 0.0;
	double				cdv_cost = 0.0;
	
	/** This function is used to compute shortest path tree	**/
	/** where the minimum cost route to the destination  	**/
	/** meets the constrains for all metrics.				**/
	/** For CBR and VBR calls, upto three SPTs are computed	**/
	/** in the following order of precedence (AW - CTD - CDV)*/
	/** For UBR and ABR calls, only one SPT is computed for **/
	/** the metric that is configured on the root node.		**/
	FIN (pnni_sig_optimized_route_compute (<args>));
	
	dest_vertex_ptr = pnni_sig_specific_metric_route_compute (root_node_ptr, qos_class, metric, 
								traf_params_ptr, qos_params_ptr, dest_node_id_str, dest_pg_id_str);
	
	if (dest_vertex_ptr == OPC_NIL)
		{
		/* Write a log message if the destination node is unreachable */
		pnni_rte_no_route_to_dest_log_write (dest_node_id_str, qos_class, traf_params_ptr);

		FRET (OPC_NIL);
		}
	
	*(success_metric_ptr) = metric;
	
	switch (qos_class)
		{
		case AMSC_QOS_CLASS_CBR:
		case AMSC_QOS_CLASS_NRT_VBR:
		case AMSC_QOS_CLASS_RT_VBR:
			{
			/* For these qos classes, we need to roll on other metrics from	*/
			/* AW --> CTD --> CDV if a SPT with configured metric does meet	*/
			/* CTD and CDV constraints.										*/
			switch (metric)
				{
				/* If chosen metric is AW, its SPT should satisfy CTD and CDV.	*/
				/* else compute SPT with CTD as metric, which should satisfy CDV*/
				/* else compute SPT with CDV as metric, which should satisfy CTD*/

				case PNNIC_METRIC_AW:
					{
					ctd_cost = dest_vertex_ptr->root_distance [PNNIC_METRIC_CTD];
				
					/* If required CTD is lesser than CTD of the path */
					/* we have an unacceptable path. Compute a SPT    */
					/* with CTD as the metric.						  */
					if ((qos_params_ptr->out_maxCTD < ctd_cost) ||
					 	(qos_params_ptr->in_maxCTD  < ctd_cost))
						{
						/* Destroy the shortest path tree optimized on AW metric,  if created */
						pnni_rte_djk_spt_destroy (root_node_ptr->shortest_path_tree_htable_array [qos_class][PNNIC_METRIC_AW]);
						root_node_ptr->shortest_path_tree_htable_array [qos_class][PNNIC_METRIC_AW] = OPC_NIL;
						
						/* Compute a shortest path tree optimized on CTD metric */
						dest_vertex_ptr = pnni_sig_specific_metric_route_compute (root_node_ptr, qos_class, PNNIC_METRIC_CTD, 
														traf_params_ptr, qos_params_ptr,
														dest_node_id_str, dest_pg_id_str);	
	
						if (dest_vertex_ptr == OPC_NIL)
							{
							/* Write a log message if the destination node is unreachable */
							pnni_rte_no_route_to_dest_log_write (dest_node_id_str, qos_class, traf_params_ptr);

							FRET (OPC_NIL);
							}
						
						/* Obtain optimized cost */	
						ctd_cost = dest_vertex_ptr->root_distance [PNNIC_METRIC_CTD];

						/* Verfiy if the minimum cost is within CTD constraints */
						if ((qos_params_ptr->out_maxCTD >= ctd_cost) &&
							(qos_params_ptr->in_maxCTD  >= ctd_cost))
								*(success_metric_ptr) = PNNIC_METRIC_CTD;
						}
					
					/* Find the cost of the path w.r.t CDV */						
					cdv_cost = dest_vertex_ptr->root_distance [PNNIC_METRIC_CDV];

					/* If required CDV is lesser than CDV of the path */
					/* we have an unacceptable path. Compute a SPT    */
					/* with CDV as the metric.						  */										
					if ((qos_params_ptr->out_ppCDV < cdv_cost) ||
						(qos_params_ptr->in_ppCDV  < cdv_cost))
						{	
						dest_vertex_ptr = pnni_sig_specific_metric_route_compute (root_node_ptr, qos_class, PNNIC_METRIC_CDV, 
														traf_params_ptr, qos_params_ptr,
														dest_node_id_str, dest_pg_id_str);	
	
						if (dest_vertex_ptr == OPC_NIL)
							{
							/* Write a log message if the destination node is unreachable */
							pnni_rte_no_route_to_dest_log_write (dest_node_id_str, qos_class, traf_params_ptr);
							
							FRET (OPC_NIL);
							}
						
						/* Obtain updated cost */	
						cdv_cost = dest_vertex_ptr->root_distance [PNNIC_METRIC_CDV];
						ctd_cost = dest_vertex_ptr->root_distance [PNNIC_METRIC_CTD];
						
						/* Verfiy if the minimum cost is within constraints */
						if ((qos_params_ptr->out_ppCDV  >= cdv_cost) &&
							(qos_params_ptr->in_ppCDV   >= cdv_cost))
							{
							/* This is a SPT which meets all constraints */
							*(success_metric_ptr) = PNNIC_METRIC_CDV;
							}
						else
							{
							/* Destroy the shortest path tree if created */
							pnni_rte_djk_spt_destroy (root_node_ptr->shortest_path_tree_htable_array [qos_class][PNNIC_METRIC_CDV]);
							root_node_ptr->shortest_path_tree_htable_array [qos_class][PNNIC_METRIC_CDV] = OPC_NIL;
							
							/* This SPT does not meet the constraints. Return */
							/* an invalid destination.						  */
							pnni_rte_no_optimized_route_to_dest_log_write (qos_class, qos_params_ptr, dest_node_id_str,
																		   cdv_cost, ctd_cost);
							dest_vertex_ptr = OPC_NIL;
							}
						}
					
					if ((qos_params_ptr->out_maxCTD < ctd_cost) ||
						(qos_params_ptr->in_maxCTD  < ctd_cost))
						{
						/* Destroy the shortest path tree if created */
						pnni_rte_djk_spt_destroy (root_node_ptr->shortest_path_tree_htable_array [qos_class][PNNIC_METRIC_CTD]);
						root_node_ptr->shortest_path_tree_htable_array [qos_class][PNNIC_METRIC_CTD] = OPC_NIL;
							
						
						/* If a SPT computed with CTD as metric or CDV as metric does 	*/
						/* not meet CTD constraints, it is considered as a failure.		*/
						pnni_rte_no_optimized_route_to_dest_log_write (qos_class, qos_params_ptr, dest_node_id_str,
																	   cdv_cost, ctd_cost);
						dest_vertex_ptr = OPC_NIL;
						}

					
					break;
					}
					
				case PNNIC_METRIC_CTD:
					{
					/* If configured metric is CTD, SPT should satisfy CDV			*/
					/* else compute SPT with CDV as metric, which should satisfy CTD*/
					
					/* Find the cost of the path w.r.t CDV and CTD */						
					cdv_cost = dest_vertex_ptr->root_distance [PNNIC_METRIC_CDV];
					ctd_cost = dest_vertex_ptr->root_distance [PNNIC_METRIC_CTD];

					/* If required CDV is lesser than CDV of the path */
					/* we have an unacceptable path. Compute a SPT    */
					/* with CDV as the metric.						  */										
					if ((qos_params_ptr->out_ppCDV  < cdv_cost) ||
						(qos_params_ptr->in_ppCDV   < cdv_cost) ||
						(qos_params_ptr->out_maxCTD < ctd_cost) ||
						(qos_params_ptr->in_maxCTD  < ctd_cost))
						{
						/* Destroy the shortest path tree if created */
						pnni_rte_djk_spt_destroy (root_node_ptr->shortest_path_tree_htable_array [qos_class][PNNIC_METRIC_CTD]);
						root_node_ptr->shortest_path_tree_htable_array [qos_class][PNNIC_METRIC_CTD] = OPC_NIL;
						
						/* Compute a new SPT based on CDV metric */
						dest_vertex_ptr = pnni_sig_specific_metric_route_compute (root_node_ptr, qos_class, PNNIC_METRIC_CDV, 
														traf_params_ptr, qos_params_ptr,
														dest_node_id_str, dest_pg_id_str);	
	
						if (dest_vertex_ptr == OPC_NIL)
							{
							/* Write a log message if the destination node is unreachable */
							pnni_rte_no_route_to_dest_log_write (dest_node_id_str, qos_class, traf_params_ptr);

							FRET (OPC_NIL);
							}

						/* Obtain updated cost */	
						cdv_cost = dest_vertex_ptr->root_distance [PNNIC_METRIC_CDV];
						ctd_cost = dest_vertex_ptr->root_distance [PNNIC_METRIC_CTD];

						/* Verfiy if the minimum cost is within constraints */
						if ((qos_params_ptr->out_ppCDV  >= cdv_cost) &&
							(qos_params_ptr->in_ppCDV   >= cdv_cost) &&
							(qos_params_ptr->out_maxCTD >= ctd_cost) &&
							(qos_params_ptr->in_maxCTD  >= ctd_cost))
							{
							/* This is a SPT which meets all constraints */
							*(success_metric_ptr) = PNNIC_METRIC_CDV;
							}
						else
							{
							/* Destroy the shortest path tree if created */
							pnni_rte_djk_spt_destroy (root_node_ptr->shortest_path_tree_htable_array [qos_class][PNNIC_METRIC_CDV]);
							root_node_ptr->shortest_path_tree_htable_array [qos_class][PNNIC_METRIC_CDV] = OPC_NIL;
							
							/* This SPT does not meet the constraints. Return */
							/* an invalid destination.						  */
							pnni_rte_no_optimized_route_to_dest_log_write (qos_class, qos_params_ptr, dest_node_id_str,
																		   cdv_cost, ctd_cost);
							dest_vertex_ptr = OPC_NIL;
							}
						}					
					
					break;
					}
					
				case PNNIC_METRIC_CDV:
					{
					/* If configured metric is CTD, SPT should satisfy CDV			*/
					/* else compute SPT with CDV as metric, which should satisfy CTD*/
					
					/* If the configured metric for optimization is CDV, check if it meets */
					/* the CTD constraints too.											   */
					ctd_cost = dest_vertex_ptr->root_distance [PNNIC_METRIC_CTD];
					cdv_cost = dest_vertex_ptr->root_distance [PNNIC_METRIC_CDV];
					
					/* If required CTD is lesser than CTD of the path */
					/* we have an unacceptable path. Compute a SPT    */
					/* with CTD as the metric.						  */
					if ((qos_params_ptr->out_maxCTD < ctd_cost) ||
					 	(qos_params_ptr->in_maxCTD  < ctd_cost) ||
						(qos_params_ptr->out_ppCDV  < cdv_cost) ||
						(qos_params_ptr->in_ppCDV   < cdv_cost))
						{
						/* Destroy the shortest path tree if created */
						pnni_rte_djk_spt_destroy (root_node_ptr->shortest_path_tree_htable_array [qos_class][PNNIC_METRIC_CDV]);
						root_node_ptr->shortest_path_tree_htable_array [qos_class][PNNIC_METRIC_CDV] = OPC_NIL;

						/* Compute a new SPT based on CTD metric */
						dest_vertex_ptr = pnni_sig_specific_metric_route_compute (root_node_ptr, qos_class, PNNIC_METRIC_CTD, 
														traf_params_ptr, qos_params_ptr,
														dest_node_id_str, dest_pg_id_str);	
	
						if (dest_vertex_ptr == OPC_NIL)
							{
							/* Write a log message if the destination node is unreachable */
							pnni_rte_no_route_to_dest_log_write (dest_node_id_str, qos_class, traf_params_ptr);

							FRET (OPC_NIL);
							}
						
						/* Obtain optimized cost */	
						ctd_cost = dest_vertex_ptr->root_distance [PNNIC_METRIC_CTD];
						cdv_cost = dest_vertex_ptr->root_distance [PNNIC_METRIC_CDV];
						
						/* Verfiy if the minimum cost is within constraints */
						if ((qos_params_ptr->out_maxCTD >= ctd_cost) &&
							(qos_params_ptr->in_maxCTD  >= ctd_cost) &&
							(qos_params_ptr->out_ppCDV  >= cdv_cost)  &&
							(qos_params_ptr->in_ppCDV   >= cdv_cost))
							{
							/* This is a SPT which meets all constraints */
							*(success_metric_ptr) = PNNIC_METRIC_CTD;
							}
						else
							{
							/* Destroy the shortest path tree if created */
							pnni_rte_djk_spt_destroy (root_node_ptr->shortest_path_tree_htable_array [qos_class][PNNIC_METRIC_CTD]);
							root_node_ptr->shortest_path_tree_htable_array [qos_class][PNNIC_METRIC_CTD] = OPC_NIL;
							
							/* This SPT does not meet the constraints. Return */
							/* an invalid destination.						  */	
							pnni_rte_no_optimized_route_to_dest_log_write (qos_class, qos_params_ptr, dest_node_id_str,
																		   cdv_cost, ctd_cost);
							dest_vertex_ptr = OPC_NIL;
							}
						}
					
					break;
					}
					
				} /*end of switch for metrics */
			
			break;
			}
			
		case AMSC_QOS_CLASS_ABR:
		case AMSC_QOS_CLASS_UBR:
			{
			/* SPT is computed only for the chosen metric */
			FRET (dest_vertex_ptr);
			}
		} /* end of switch for qos */
	
	FRET (dest_vertex_ptr);
	}


static PnniT_Djk_Vertex* 
pnni_sig_specific_metric_route_compute (PnniT_Djk_TDB_Record* root_node_ptr, int qos_class, int metric, 
										AmsT_Traf_Parms* traf_params_ptr, AmsT_QoS_Parms* qos_params_ptr, 
										char* dest_node_id_str, char* dest_pg_id_str)
	{
	PnniT_Djk_Vertex*			dest_vertex_ptr = OPC_NIL;
	AmsT_Rte_Protocol  			rte_protocol = pnni_rte_routing_protocol_get ();
	
	/** This function invokes Djikstra's package to compute	**/
	/** shortest path tree based on a specific metric.		**/
	FIN (pnni_sig_specific_metric_route_compute (<args>));	
	
	/* Compute the shorest path tree for a given combination*/
	/* of QoS and metric. Generate a new SPT for every call	*/
	pnni_rte_djk_shortest_paths_calc (root_node_ptr, qos_class, metric, traf_params_ptr, qos_params_ptr);

	/* Obtain reference to the destination NNI node vertex 	*/
	/* in the shortest path tree.							*/
	if (rte_protocol == AmsC_Rte_Protocol_Exp_PNNI)
		{
		dest_vertex_ptr = pnni_rte_destination_vertex_obtain (dest_node_id_str, dest_pg_id_str, root_node_ptr, qos_class, metric);
		}
	else
		{
		dest_vertex_ptr = pnni_sig_dest_vertex_obtain (dest_node_id_str, dest_pg_id_str, root_node_ptr, qos_class, metric);
		}
	
	FRET (dest_vertex_ptr);
	}					
					
	
static void
pnni_sig_error (const char* msg0, const char* msg1, const char* msg2)
	{
	FIN (pnni_sig_error (char*, char*, char*));
	
	op_sim_end ("PNNI Manager", msg0, msg1, msg2);
	
	FOUT;
	}


PNNIC_EXPORT char*
pnni_sig_longest_prefix_match_dest_find (Objid dest_ntwk_node_objid, char* dest_node_id_str, 
		Boolean using_str, Boolean return_orig_node_info)
	{
	
	AtmT_Node_Id					*dest_node_id = OPC_NIL, *match_node_id = OPC_NIL;
	AtmT_Peer_Group_Id*				dest_pg_id = OPC_NIL;
	List							*ira_lptr = OPC_NIL, *gid_string_list = OPC_NIL;
	int								list_ctr = 0, list_size = 0;
	int								gid_list_size = 0, gid_index = 0, gid_window_size = 0;
	int								hierarchy_info_size;
	Boolean							match_found = OPC_FALSE, lowest_level_flag = OPC_FALSE;
	PnniT_IRA_Info*					ira_info_ptr = OPC_NIL;
	int								*dest_group_info_ptr = OPC_NIL, *match_group_info_ptr = OPC_NIL;
	int								*dest_level_info_ptr = OPC_NIL, *match_level_info_ptr = OPC_NIL;
	AtmT_Peer_Group_Id*				match_pg_id = OPC_NIL;
	int								dest_atm_address, dest_group_info_size;
	int								match_node_atm_addr;
	char*							match_string = OPC_NIL;
	char							debug_str [128];
	char*							tmp_str = OPC_NIL;
	Boolean							group_match_found = OPC_TRUE;
	Boolean							level_match_found = OPC_TRUE;
	
	/** Finds the node which advertises an IRA with the longest	**/
	/** prefix group ID (GID) match to the destination address.	**/
	FIN (pnni_sig_longest_prefix_match_dest_find (<args>));
	
	if (using_str == OPC_TRUE)
		{
		/* Parse the node_id string into an array of group ids */
		gid_string_list = op_prg_str_decomp (dest_node_id_str, ".");
		
		/* Remove the atm address */
		dest_atm_address = atoi ((const char*) op_prg_list_remove (gid_string_list, OPC_LISTPOS_TAIL));
		
		/* Copy group id list into an array of int */
		dest_group_info_size = op_prg_list_size (gid_string_list) - 1;  /* Window size of zero corresponds to 1 GID */
		hierarchy_info_size = op_prg_list_size (gid_string_list);
		dest_group_info_size = (hierarchy_info_size/2) - 1;
		dest_group_info_ptr = (int*) op_prg_mem_alloc (sizeof (int) * (dest_group_info_size + 1));
		dest_level_info_ptr = (int*) op_prg_mem_alloc (sizeof (int) * (dest_group_info_size + 1));
		for (list_ctr = 0; list_ctr < hierarchy_info_size; list_ctr++)
			{
			if (list_ctr <= dest_group_info_size)
				{
				dest_level_info_ptr [list_ctr] = atoi ((const char*) op_prg_list_access (gid_string_list, list_ctr));
				}
			else
				{
				dest_group_info_ptr [list_ctr - (dest_group_info_size + 1)] = atoi ((const char*) op_prg_list_access (gid_string_list, list_ctr));
				}
			}
		
		/* Free memory */
		op_prg_list_free (gid_string_list);
		op_prg_mem_free (gid_string_list);
		}
	else
		{
		/* Obtain ATM node id information for the destination node */
		if (OPC_COMPCODE_FAILURE == (pnni_sig_node_info_get (dest_ntwk_node_objid, &dest_node_id, &dest_pg_id)))
			FRET (OPC_NIL);
		
		atm_node_id_param_get (dest_node_id, AtmC_Group_Hierarchy_Info, &dest_group_info_ptr);
		atm_node_id_param_get (dest_node_id, AtmC_Level_Hierarchy_Info, &dest_level_info_ptr);
		atm_node_id_param_get (dest_node_id, AtmC_Hierarchy_Info_Size, &dest_group_info_size);
		atm_node_id_param_get (dest_node_id, AtmC_Atm_Address, &dest_atm_address);
		dest_node_id_str = atm_node_id_string_get (dest_node_id);
		}
	
	/* Initialize the size of the GID comparison window	*/
	/* Note: window size of zero corresponds to 1 GID	*/
	gid_window_size = dest_group_info_size;
	
	/* Obtain a list of all nodes in the TDB with an IRA PTSE */  	
	ira_lptr = pnni_sig_obtain_ira_list ();
	list_size = op_prg_list_size (ira_lptr);
	
	/* Loop through the list comparing successively shorter	prefixes 	*/
	/* (by decrementing the window size after each pass)				*/
	while ((match_found == OPC_FALSE) && (gid_window_size >= 0) && (list_size > 0))
		{					   	
		for (list_ctr = 0; list_ctr < list_size; list_ctr++)
			{
			ira_info_ptr = (PnniT_IRA_Info*) op_prg_list_access (ira_lptr, list_ctr);
			
			/* If destination is in another Peer Group segment, the IRA will not  	*/
			/* have a node_id. Instead, match against the peer group id.			*/ 		
			match_node_id = ira_info_ptr->ira_ptr->reachable_address;
			if (match_node_id == OPC_NIL)
				{
				match_pg_id = ira_info_ptr->ira_ptr->summarized_pg_id;
				atm_peer_group_id_param_get (match_pg_id, AtmC_Group_Info, &match_group_info_ptr);
				atm_peer_group_id_param_get (match_pg_id, AtmC_Level_Info, &match_level_info_ptr);
				atm_peer_group_id_param_get (match_pg_id, AtmC_Group_Info_Size, &gid_list_size);
				lowest_level_flag = OPC_FALSE;
				
				/* Debugging */
				if (op_prg_odb_ltrace_active ("prefix"))
					{
					tmp_str = atm_peer_group_id_string_get (match_pg_id);
					sprintf (debug_str, "Considering reachable address %s originated by node %s\n", 
							tmp_str, ira_info_ptr->orig_node_id_str);
					op_prg_odb_print_major (debug_str, OPC_NIL);
					op_prg_mem_free (tmp_str);
					}
				}
			else
				{
				/* Use the group info from the node id */
				atm_node_id_param_get (match_node_id, AtmC_Group_Hierarchy_Info, &match_group_info_ptr);
				atm_node_id_param_get (match_node_id, AtmC_Level_Hierarchy_Info, &match_level_info_ptr);
				atm_node_id_param_get (match_node_id, AtmC_Hierarchy_Info_Size, &gid_list_size);
				lowest_level_flag = OPC_TRUE;
				
				/* Debugging */
				if (op_prg_odb_ltrace_active ("prefix"))
					{
					tmp_str = atm_node_id_string_get (match_node_id);
					sprintf (debug_str, "Considering reachable address %s originated by node %s\n", 
							tmp_str, ira_info_ptr->orig_node_id_str);
					op_prg_odb_print_major (debug_str, OPC_NIL);
					op_prg_mem_free (tmp_str);
					}
				}
			
			if (gid_list_size == gid_window_size)
				{
				/* Compare prefixes of size gid_window_size */
				for (gid_index = 0; gid_index <= gid_window_size; gid_index++)
					{
					if (match_group_info_ptr [gid_index] != dest_group_info_ptr [gid_index])
						{
						/* If the IRA CANNOT be a match because it has a different GID 	*/
						/* within the hierarchy info list, remove it from the list and	*/
						/* decrement the list index counter and list size				*/
						op_prg_list_remove (ira_lptr, list_ctr--);
						list_size--;
						group_match_found = OPC_FALSE;
						break;
						}
					}
								
				/* Check if a match was found (ie. did not have to break out of the for loop) */
				if (group_match_found)
					{
					/* Compare prefixes of size gid_window_size */
					for (gid_index = 0; gid_index <= gid_window_size; gid_index++)
						{
						if (match_level_info_ptr [gid_index] != dest_level_info_ptr [gid_index])
							{
							/* If the IRA CANNOT be a match because it has a different GID 	*/
							/* within the hierarchy info list, remove it from the list and	*/
							/* decrement the list index counter and list size				*/
							op_prg_list_remove (ira_lptr, list_ctr--);
							list_size--;
							level_match_found = OPC_FALSE;
							break;
							}
						}
					
					if (level_match_found)
						{
						atm_node_id_param_get (match_node_id, AtmC_Atm_Address, &match_node_atm_addr);
						
						/* If this is not a summarized address, check if the atm address is a match */
						if ((gid_index == dest_group_info_size) && (lowest_level_flag) &&
							(match_node_atm_addr != dest_atm_address))
							{
							match_found = OPC_FALSE;
							}
						else
							{
							match_found = OPC_TRUE;
							break;
							}
						}
					}
				}
			
			/* Reset	*/
			group_match_found = OPC_TRUE;
			level_match_found = OPC_TRUE;
			} /* end for list_ctr */
		
		/* Decrement the window size in case we need to make another pass */
		gid_window_size--;
		}  /* end while */
	
	if (match_found == OPC_TRUE)
		{
		/* Return node_id of the node which originated the matching IRA */
		match_string = (char*) op_prg_mem_alloc ((strlen (ira_info_ptr->orig_node_id_str) + 1) * sizeof (char));
		strcpy (match_string, ira_info_ptr->orig_node_id_str);
		
		/* Print trace information */
		if (op_prg_odb_ltrace_active ("dtl"))
			{
			op_prg_odb_print_major ("Input string:", dest_node_id_str, OPC_NIL);
			if (return_orig_node_info == OPC_TRUE)
				op_prg_odb_print_major ("Originator of longest prefix match:", match_string, OPC_NIL);
			else
				op_prg_odb_print_major ("Longest prefix match:", match_string, OPC_NIL);
			}
		
		FRET (match_string);
		}
	else
		{
		FRET (OPC_NIL);
		}
	}
		
static List*
pnni_sig_obtain_ira_list ()
	{
	PnniT_Djk_TDB* 					tdb_ptr = OPC_NIL;
	PnniT_Djk_TDB_Record*			tdb_record_ptr = OPC_NIL;
	char*							key_ptr;
	List*							node_key_lptr;
	List*							ira_lptr = OPC_NIL;  /* List of PnniT_Longest_Prefix_IE structs */
	int								num_nodes, node_count, list_size, list_count;
	PnniT_End_Station_Address_Map*	end_stn_ptr = OPC_NIL;
	PnniT_IRA_Info*					ira_info_ptr = OPC_NIL;		
	
	/** Gets a list of all nodes with IRAs in the DJK TDB of the current node. 		**/
	/** (Note: IRAs in the TDB record of nodes marked "Inactive" are not returned) 	**/
	FIN (pnni_sig_obtain_ira_list (<args>));

	/* Obtain reference to the TDB for this node */
	tdb_ptr = pnni_gbl_support_djk_tdb_get();
	
	/* Create a list of nodal IGs to be returned */
	ira_lptr = op_prg_list_create ();
	
	/* Retrieve all the keys from the TDB and then get the TDB records	*/
	/* with each key.  For each node in the reachability list, if it is	*/
	/* an internal reachable address, add the node ID to the list.		*/
	node_key_lptr = prg_string_hash_table_keys_get (tdb_ptr->nodal_info_htable_ptr);
	num_nodes = op_prg_list_size (node_key_lptr);
	
	for (node_count = 0; node_count < num_nodes; node_count++)
		{
		key_ptr = (char*) op_prg_list_access (node_key_lptr, node_count);
		tdb_record_ptr = 
			(PnniT_Djk_TDB_Record*) prg_string_hash_table_item_get (tdb_ptr->nodal_info_htable_ptr, key_ptr);
		
		/* Do not consider IRAs from nodes marked "Inactive" */
		if (tdb_record_ptr->nodal_ig_ptr->vertex_data_ptr->node_condition == PnniC_Node_Inactive)
			continue;
		
		list_size = op_prg_list_size (tdb_record_ptr->reachability_info_lptr);
	
		for (list_count = 0; list_count < list_size; list_count++)
			{
			/* IRA PTSEs are translated into End Station Address Map structures	in the DJK TDB */
			end_stn_ptr = 
				(PnniT_End_Station_Address_Map*) op_prg_list_access (tdb_record_ptr->reachability_info_lptr, list_count);		
			
			if (end_stn_ptr->type_indicator == PnniC_End_Station_Internal)
				{
				/* Create a PnniT_IRA_IE to hold the IRA and the node_id string of the originating node */
				ira_info_ptr = (PnniT_IRA_Info*) op_prg_mem_alloc (sizeof (PnniT_IRA_Info));
				ira_info_ptr->orig_node_id_str = tdb_record_ptr->nodal_ig_ptr->vertex_data_ptr->pnni_node_id_str;
				ira_info_ptr->ira_ptr = end_stn_ptr;
				op_prg_list_insert (ira_lptr, ira_info_ptr, OPC_LISTPOS_TAIL);
				}
			}
		}
	/* Free the hash key list */
	op_prg_list_free (node_key_lptr);
	op_prg_mem_free (node_key_lptr);
	
	FRET (ira_lptr);
	}


static int
pnni_sig_avail_bw_compare_proc (PnniT_Djk_Edge* path_a, PnniT_Djk_Edge* path_b, int qos_class)
	{
	/** This function compares the available bandwidth	**/
	/** on two edges and returns "1" if the first is	**/
	/** higher, "-1" if the second is higher and a "0"	**/
	/** if both have the same value						**/
	FIN (pnni_sig_avail_bw_compare_proc (<args>));
	
	if (path_a->ra_ig [qos_class][0]->avail_cell_rate > path_b->ra_ig [qos_class][0]->avail_cell_rate)
		{
		FRET (1);
		}
	else if (path_a->ra_ig [qos_class][0]->avail_cell_rate < path_b->ra_ig [qos_class][0]->avail_cell_rate)
		{
		FRET (-1);
		}
	else
		{
		FRET (0);
		}
	}


/**************************************************************/
/***														***/
/***			 	DTL PROCESSING CODE 	 				***/
/***														***/
/**************************************************************/


/* ---------- (SECTION [DTL Processing] - External Function Definitions) ------------- */

ATMC_EXPORT Compcode
pnni_sig_process_dtl_list (Objid curr_node_objid, PnniT_DTL* dtl_Main_Stack, int* dest_port_ptr,
				int qos_class, int metric, AmsT_Traf_Parms* traf_parms_ptr, AmsT_QoS_Parms* qos_parms_ptr, 
				PnniT_DTL_Info* crankback_dtl_ie, PnniT_Crankback_IE* crankback_ie, 
				Boolean* dtl_source_flag, Boolean svcc_connection)
	{
	/* Pointer to the List of DTL's */
	List*		 				dtl_stack_lptr		= OPC_NIL;				  
	PnniT_DTL					*dtl_entry_ptr		= OPC_NIL,
								*dtl_rte_stack_ptr  = OPC_NIL,
								*dtl_Row_ptr		= OPC_NIL;
	PnniT_DTL_Info*   			dtl_ie_ptr	= OPC_NIL;
	PnniT_DTL					*next_row_ptr = OPC_NIL;
	PnniT_DTL_Info				*next_node_ptr = OPC_NIL;
	Boolean						last_entry_in_dtl = OPC_FALSE;
	int							outgoing_port_id = OPC_INT_UNDEF;
	PnniT_Vertex_Data*			next_node_vertex_data_ptr = OPC_NIL;
	Boolean						set_port = OPC_FALSE;
	Boolean						port_set_flag = OPC_FALSE;
	Boolean						route_found = OPC_FALSE;
	PnniT_Djk_TDB* 				tdb_ptr = OPC_NIL;
	PnniT_Djk_TDB_Record*		root_node_tdb_record_ptr = OPC_NIL;
	List*						key_lptr = OPC_NIL;
	int							num_nodes, count, num_uplinks, size;
	char*						key_ptr = OPC_NIL;
	PnniT_Link_IG*				uplink_ig_ptr = OPC_NIL;
	AtmT_Node_Id*			 	node_id_ptr = OPC_NIL;
	AtmT_Peer_Group_Id*			pg_id_ptr = OPC_NIL;
	char*						src_node_id_str = OPC_NIL;
	int							row_count;
	
	/** This procedure takes the DTL Stack, determines the next.    **/
	/** destination port and updates the DTL if necessary           **/
	/** Associated trace messages and animation is also provided.	**/ 
	FIN (pnni_sig_process_dtl_list (<args>));
	
	
	if (dtl_Main_Stack == OPC_NIL)
		{
		pnni_sig_error ("=> pnni_sig_process_dtl_list()","ERROR: NULL Stack pointer ! Check code/intent.",OPC_NIL);		
		FRET (OPC_COMPCODE_FAILURE);
		}
	else
		dtl_stack_lptr  = (List*) dtl_Main_Stack->dtl_ie_lptr;  /* Main Stack List pointer  */
	
	/* Assumption :the DTL Pointer always points to the top of the stack */
	if ((dtl_entry_ptr = pnni_sig_dtl_get_curr_trans_ptr (dtl_stack_lptr)) !=  OPC_NIL)
		{
		/*-------------------------------------------------------------------------
		* Scenario 1: Traversing the current Peer Group - at this Heirarchy level.
		*             Current node is low-level and has a usable port value
		*/
		if (pnni_sig_dtl_lowest_level_dtl (dtl_stack_lptr, curr_node_objid, dtl_Main_Stack) == OPC_TRUE)
			{
			pnni_sig_dtl_get_port_id (dtl_stack_lptr, dest_port_ptr, crankback_dtl_ie);
			}
		
		}
	else /* get_curr_trans_ptr() == NULL */
		{	
		/*---------------------------------------------------------------------
		 * Scenario 2: Current DTL is exhausted, go to next DTL on list
		 *             Increment trans pointer in next DTL. If this DTL is
		 *             not lowest level, create a new DTL for this LGN.
		 */

		/*  e.g. [A.1.1 , A.1.2 , A.1.3 ]  => Used up... heading into A.2
	     *
		 *	Given the first time thru' 
		 *
		 *			This DTL is used up... have we got a good one up next ?
		 *		... if not... pop and try again.
		 */
		
		do
			{	
			/* Discard top DTL -> used all nodes in this DTL */
			pnni_sig_dtl_pop_from_stack (dtl_stack_lptr);	
			dtl_Main_Stack->list_size--;
			
			/* Any more entries on the Stack to process...   */
			if (pnni_sig_dtl_stack_exhausted (dtl_stack_lptr) == OPC_TRUE) 
				{
				/***************************************************
				 * TODO - Just return NULL pointer and port = 0 and
				 * let the calling function route using UNI
				 * If is the last node in the last DTL stack entry
				 * ... check that we have reached end-point. 
				 *
				 * if( !dest_addr_local())
				 * {
				 *  HANDLE ERROR !!!!
				 * }
				 *
				 *  THIS SHOULD NEVER HAPPEN. 
				 */
				*dest_port_ptr = 0;
				FRET (OPC_COMPCODE_FAILURE);
				
				}/* Endif */
			else
				{
				/* Now pointing to 	[ *A1*, A2 , A3 ]	
				 *
				 * check next (node) entry in next DTL  => * A2 *	
				 */
				pnni_sig_dtl_increment_trans_ptr (dtl_stack_lptr);	
				pnni_sig_dtl_print_list (dtl_stack_lptr);
				
				}/* End Else */ 
			
			} while (pnni_sig_dtl_get_curr_trans_ptr(dtl_stack_lptr) == OPC_NIL );
		
		}/* Endif ** Scenario 2 **/
	
	/***********************************************************************
	 *
	 * If this is not a Lowest level PG (PHY) then create a (PHY) route.
	 *
	 * Must keep adding DTLs until we get one...
	 */
	while (!pnni_sig_dtl_lowest_level_dtl (dtl_stack_lptr, curr_node_objid, dtl_Main_Stack))	    
		{
		/* Determine the next (logical) node/PG in route. */
		
		/* Get current DTL row (list). */
		dtl_Row_ptr = pnni_sig_dtl_get_curr_trans_ptr (dtl_stack_lptr);
		
		/* Get pointer to the Next PG/Node from DTL IE   */
		/*   - via the Transit pointer.                  */
		
		dtl_ie_ptr = (PnniT_DTL_Info*) op_prg_list_access(dtl_Row_ptr->dtl_ie_lptr, 
																dtl_Row_ptr->dtl_transit_pointer);
		
		/* Using the Current node 'ObjId' and the next PG/Node	*/
		/* generate a DTL to get to that PG/Node.               */
		

		/*****************************************************************/
		/*                                                               */
 		/* Check to see if the current node from the LAST DTL, last IE   */
		/* is a logical/complex node                                     */
		/*                                                               */
     	/*****************************************************************/

		if (dtl_Row_ptr->dtl_transit_pointer == (dtl_Row_ptr->list_size - 1))
			{
			/************************************************************/
			/*                                                          */
			/*  => This is the Last IE of the Last row of the stack     */
			/*                                                          */
			/************************************************************/

			if (dtl_Main_Stack->list_size == 1)
				{
				/* Current Node *IS* last node in DTL.                  */
				/*                                                      */
				/* ... if it's a logical/complex node then need route   */
				/*     from here to the Destination Node.               */
				last_entry_in_dtl = OPC_TRUE;
				
				/* Crankback: Record that this node made a routing decision */
				*dtl_source_flag = OPC_TRUE;
				
				if (pnni_sig_interim_route_find (curr_node_objid, (char*) dtl_Main_Stack->dest_node_id_str,
						 dtl_Main_Stack->dest_pg_id_str, qos_class, 0, traf_parms_ptr, qos_parms_ptr,
						 &dtl_rte_stack_ptr, AMSC_ATM_DR_PORT_UNKNOWN, crankback_ie) == OPC_COMPCODE_FAILURE)
					{
					if (op_prg_odb_ltrace_active ("dtl"))
						op_prg_odb_print_major ("No Route from Last IE of Last DTL to dest.", OPC_NIL);
					
					pnni_rte_dtl_stack_destroy (dtl_Main_Stack);
					FRET (OPC_COMPCODE_FAILURE);
					}
				}
			else
				{				

				/**************************************************************
				 *                                                            *
				 *  => Not the last row But... last entry in this DTL (row).  * 
				 *                                                            *
				 **************************************************************/

				if (pnni_sig_is_last_ie (dtl_Main_Stack, &row_count) == OPC_TRUE)
					{
					/* If we're at the last IE (in the that lower row) then ... 
					 *   .. use the *(transit pointer) as the final destination...
					 *
					 *  ====> Get the DTL for that route.
					 */
					/* Crankback: Record that this node made a routing decision */
					*dtl_source_flag = OPC_TRUE;
					last_entry_in_dtl = OPC_TRUE;
					
					if (pnni_sig_interim_route_find (curr_node_objid, (char*) dtl_Main_Stack->dest_node_id_str,
							 dtl_Main_Stack->dest_pg_id_str, qos_class, 0, traf_parms_ptr, qos_parms_ptr, 
							 &dtl_rte_stack_ptr, AMSC_ATM_DR_PORT_UNKNOWN, crankback_ie) == OPC_COMPCODE_FAILURE)
						{
						if (op_prg_odb_ltrace_active ("dtl"))
							op_prg_odb_print_major  ("Unable to find route to destination node",
													 "from an entry border node within its peer group", OPC_NIL);
						
						pnni_rte_dtl_stack_destroy (dtl_Main_Stack);
						FRET (OPC_COMPCODE_FAILURE);
						}
					}
					
				else
					{
					/* Otherwise use the next Logical Node indicated by the 
					 *   (current transit pointer + 1), in the next DTL row.
					 *
					 *  ====> Get the DTL for that route.
					 */
					next_row_ptr = (PnniT_DTL*) op_prg_list_access (dtl_stack_lptr, row_count);
					
					next_node_ptr = (PnniT_DTL_Info*) 
									 op_prg_list_access (next_row_ptr->dtl_ie_lptr, 
										 				 next_row_ptr->dtl_transit_pointer + 1);
		
					if (svcc_connection == OPC_TRUE)
						{
						/* Obtain reference to the TDB for this node */
						tdb_ptr = pnni_gbl_support_djk_tdb_get();
	
						/* Obtain reference to the TDB record of the source network node.		*/
						/* This is required to get access to the shortest path tree.			*/
						key_lptr = prg_string_hash_table_keys_get (tdb_ptr->nodal_info_htable_ptr);
						num_nodes = op_prg_list_size (key_lptr);
	
						for (count = 0; count < num_nodes; count++)
							{
							key_ptr = (char*) op_prg_list_access (key_lptr, count);
							root_node_tdb_record_ptr = (PnniT_Djk_TDB_Record*) prg_string_hash_table_item_get (tdb_ptr->nodal_info_htable_ptr, key_ptr);
							
							/* If the current node has already been traversed in the route	*/
							/* omit the node and find another node to the destination.		*/
							if (pnni_sig_node_traversed_in_dtl (root_node_tdb_record_ptr->nodal_ig_ptr->vertex_data_ptr->pnni_node_id_str, 
																 dtl_Row_ptr->dtl_ie_lptr, dtl_Row_ptr->dtl_transit_pointer) == OPC_COMPCODE_SUCCESS)
								{
								continue;
								}
							
							num_uplinks = op_prg_list_size (root_node_tdb_record_ptr->uplink_info_lptr);
							for (size = 0; size < num_uplinks; size++)
								{
								uplink_ig_ptr = (PnniT_Link_IG*) op_prg_list_access (root_node_tdb_record_ptr->uplink_info_lptr, size);
								if (strcmp (uplink_ig_ptr->nbr_node_id_str_ptr, next_node_ptr->node_id_str) == 0)
									{
									/* This node has a uplink to the next logical node in the DTL	*/
									outgoing_port_id = uplink_ig_ptr->edge_data_ptr->local_port_id;
									next_node_vertex_data_ptr = root_node_tdb_record_ptr->nodal_ig_ptr->vertex_data_ptr;
									
									/* Obtain source node information	*/
									if (OPC_COMPCODE_FAILURE == (pnni_sig_node_info_get (curr_node_objid, &node_id_ptr, &pg_id_ptr)))
										continue;
									
									src_node_id_str = atm_node_id_string_get (node_id_ptr);
									
									if (pnni_rte_djk_ancestor_check (next_node_vertex_data_ptr->pnni_node_id_str, 
																	src_node_id_str, tdb_ptr) == OPC_COMPCODE_SUCCESS)
										{
										/* This node is an ancestor of the root node	*/
										continue;
										}
									
									if (next_node_vertex_data_ptr == OPC_NIL)
										{
										continue;
										}
									
									/* Crankback: Record that this node made a routing decision */
									*dtl_source_flag = OPC_TRUE;

									if (pnni_sig_interim_route_find (curr_node_objid, (char*) next_node_vertex_data_ptr->pnni_node_id_str,
										next_node_vertex_data_ptr->pnni_pg_id_str, qos_class, 0, traf_parms_ptr, qos_parms_ptr, 
										&dtl_rte_stack_ptr, AMSC_ATM_DR_PORT_UNKNOWN, crankback_ie) == OPC_COMPCODE_FAILURE)
										{
										continue;
									 	}
									else
										{
										/* Indicate to set the outgoing port ID	*/
										set_port = OPC_TRUE;
										
										/* Indicate that a route has been found	*/
										route_found = OPC_TRUE;
										
										break;
										}
									}
								}
							
							if (route_found == OPC_TRUE)
								{
								break;
								}
							}
	
						/* Free the hash key list */
						op_prg_list_free (key_lptr);
						op_prg_mem_free (key_lptr);
						
						if (route_found == OPC_FALSE)
							{
							if (op_prg_odb_ltrace_active ("dtl"))
								op_prg_odb_print_major  ("Unable to find route to a logical node",
														"from an entry border node in an adjacent peer group", OPC_NIL);

							pnni_rte_dtl_stack_destroy (dtl_Main_Stack);
							FRET (OPC_COMPCODE_FAILURE);
							}
						}
					else
						{
						/* Crankback: Record that this node made a routing decision */
						*dtl_source_flag = OPC_TRUE;

						if (pnni_sig_interim_route_find (curr_node_objid, (char*) next_node_ptr->node_id_str,
								next_node_ptr->pg_id_str, qos_class, 0, traf_parms_ptr, qos_parms_ptr, 
								&dtl_rte_stack_ptr, AMSC_ATM_DR_PORT_UNKNOWN, crankback_ie) == OPC_COMPCODE_FAILURE)
							{
							if (op_prg_odb_ltrace_active ("dtl"))
								op_prg_odb_print_major  ("Unable to find route to a logical node",
														"from an entry border node in an adjacent peer group", OPC_NIL);

							pnni_rte_dtl_stack_destroy (dtl_Main_Stack);
							FRET (OPC_COMPCODE_FAILURE);
							}
						}
					}
				}
			
			} /* Endif [dtl_Row_ptr->dtl_transit_pointer ' == (dtl_Row_ptr->list_size -1) ] */
		else
			{
			/**************************************************************
			 *                                                            *
			 *     Not the Last IE of this (top) row of the stack         *
			 *     => Just traversing a PG => Get the DTL in Normal way.  *
			 *                                                            *
			 **************************************************************/
			next_node_ptr = (PnniT_DTL_Info*) 
							 op_prg_list_access (dtl_Row_ptr->dtl_ie_lptr, 
								  				 dtl_Row_ptr->dtl_transit_pointer + 1);

			/* Crankback: Record that this node made a routing decision */
			*dtl_source_flag = OPC_TRUE;
					
			if (pnni_sig_interim_route_find (curr_node_objid, (char*) next_node_ptr->node_id_str,  
					next_node_ptr->pg_id_str, qos_class, 0, traf_parms_ptr, qos_parms_ptr, 
					&dtl_rte_stack_ptr, AMSC_ATM_DR_PORT_UNKNOWN, crankback_ie) == OPC_COMPCODE_FAILURE)
				{
				if (op_prg_odb_ltrace_active ("dtl"))
					op_prg_odb_print_major  ("Unable to find path to next node in DTL", OPC_NIL);
				
				pnni_rte_dtl_stack_destroy (dtl_Main_Stack);
				FRET (OPC_COMPCODE_FAILURE);
				}
			}/* End Else */
					
		/* OPC_LISTPOS_TAIL - needs to be removed. 
		 *
		 *    Only add one DTL row at a time....given...
		 *
		 * If list > 1 => remove tail. && we're the last DTL entry.
		 *
		 */
		if (svcc_connection == OPC_FALSE)
			{
			if ((dtl_rte_stack_ptr->list_size > 1) && !last_entry_in_dtl)
				{
				op_prg_list_remove (dtl_rte_stack_ptr->dtl_ie_lptr, OPC_LISTPOS_TAIL);
				}
			}
		
		while (op_prg_list_size (dtl_rte_stack_ptr->dtl_ie_lptr) > 0)
			{
			dtl_Row_ptr = (PnniT_DTL*) 
				op_prg_list_remove ((List*) dtl_rte_stack_ptr->dtl_ie_lptr,	OPC_LISTPOS_TAIL);
			
			/* If the connection is a SVCC connection, set	*/
			/* the last DTL IE outgoing port ID.			*/
			if ((set_port == OPC_TRUE) && (port_set_flag == OPC_FALSE))
				{
				/* Access the last element in the DTL stack	*/
				dtl_ie_ptr = (PnniT_DTL_Info*) op_prg_list_access (dtl_Row_ptr->dtl_ie_lptr, OPC_LISTPOS_TAIL);
   
				/* Set the outgoing port id.	*/
				dtl_ie_ptr->output_port_id = outgoing_port_id;
				
				port_set_flag = OPC_TRUE;
				}
			
			/* Place the DTL 'row' onto the stack. */
			pnni_sig_dtl_push_onto_stack (dtl_stack_lptr, dtl_Row_ptr);		
			dtl_Main_Stack->list_size++;
			}
		
		/* Free the memory allocated for the 'temp' stack */
		op_prg_mem_free (dtl_rte_stack_ptr);
		
		}
		

	/******************************************************************************
	 *
	 *                      Possibly last node ... Check ?!
	 *
     ******************************************************************************/
	if (dtl_Main_Stack->dest_ntwk_node_objid == curr_node_objid)
		{
		/*  Discard top DTL -> used all nodes in this DTL  */
		if (op_prg_odb_ltrace_active ("dtl"))
			op_prg_odb_print_major ("Arrived at Destination Node in the NNI domain", OPC_NIL);

		if (pnni_sig_get_dest_phy_port (dtl_Main_Stack->dest_ntwk_node_objid, dtl_Main_Stack->dest_flat_address, 
										dest_port_ptr)	== OPC_COMPCODE_FAILURE)
			FRET (OPC_COMPCODE_FAILURE);
			
		pnni_sig_dtl_pop_from_stack (dtl_stack_lptr);		
		dtl_Main_Stack->list_size--;
		
		/* Tidy up ... */
		while(dtl_Main_Stack->list_size > 0)
			{
			/* Discard top DTL -> used all nodes in this DTL */
			pnni_sig_dtl_pop_from_stack (dtl_stack_lptr);	
			dtl_Main_Stack->list_size--;
			}

		}
	else
		{
		/* OR Next node in PG.... hence NSAP address */
		pnni_sig_dtl_get_port_id (dtl_stack_lptr, dest_port_ptr, crankback_dtl_ie);
		pnni_sig_dtl_increment_trans_ptr (dtl_stack_lptr);
	
		}
	
		
	FRET (OPC_COMPCODE_SUCCESS);
	
	}

Compcode 
pnni_sig_get_dest_phy_port (Objid node_objid, int dest_addr, int *dest_port_ptr)
	{
	int						map_size = OPC_INT_UNDEF;
	List*					global_end_station_address_map_lptr = OPC_NIL;
	PnniT_End_Stn_Info*		end_stn_addr_map_ptr = OPC_NIL;
	AmsT_Rte_Protocol  		rte_protocol = pnni_rte_routing_protocol_get ();
	
	/** This function returns the physical port ID	**/
	FIN (pnni_sig_get_dest_phy_port (<args>));
	
	if (rte_protocol == AmsC_Rte_Protocol_Exp_PNNI)
		global_end_station_address_map_lptr = pnni_gbl_support_address_map_get ();
	else
		global_end_station_address_map_lptr = pnni_rte_support_address_map_get ();
	
	/* Loop thru the global map to find the node objid of the network 	*/
	/* node which connects to the source and destination end stations.	*/
	for (map_size = 0; map_size < op_prg_list_size (global_end_station_address_map_lptr); map_size++)
		{
			
		/* Obtain next entry in the global map list.					*/
		end_stn_addr_map_ptr = (PnniT_End_Stn_Info*) 
								op_prg_list_access (global_end_station_address_map_lptr, map_size);

		/* Get the network node's objids if the flat addresses match. 	*/
		if ((node_objid == end_stn_addr_map_ptr->ntwk_node_objid) &&
			(dest_addr 	== end_stn_addr_map_ptr->end_stn_atm_addr))
			{
			*dest_port_ptr = end_stn_addr_map_ptr->port_id;
			
			if (op_prg_odb_ltrace_active ("dtl"))
				op_prg_odb_print_minor ("Determined output port to reach destination node", OPC_NIL);
			
			FRET (OPC_COMPCODE_SUCCESS);
			}
		}
	
	FRET (OPC_COMPCODE_FAILURE);
	}


static Boolean
pnni_sig_is_last_ie (PnniT_DTL* dtl_Main_Stack, int* row_count)
	{
	List*			dtl_stack_lptr = OPC_NIL;
	int				num_rows, count;
	PnniT_DTL*		next_row_ptr = OPC_NIL;
	
	/** This function determines whether we are	**/
	/** pointing to the last element of all 	**/
	/** in the Main DTL Stack.					**/
	FIN (pnni_sig_is_last_ie (<args>));
	
	/* Main Stack List pointer  */
	dtl_stack_lptr  = (List*) dtl_Main_Stack->dtl_ie_lptr;
	
	/* Number of rows in the Main DTL	*/
	num_rows = dtl_Main_Stack->list_size;
	
	for (count = 0; count < num_rows; count++)
		{
		/* Current Node to next node from next DTL ! */
		next_row_ptr = (PnniT_DTL*) op_prg_list_access (dtl_stack_lptr, count);
				
		/* Check the next row's transit pointer position... */
		if (next_row_ptr->dtl_transit_pointer  == next_row_ptr->list_size - 1)
			{
			continue;
			}
		else
			{
			/* Set the row that is not at the last IE	*/
			*row_count = count;
			
			FRET (OPC_FALSE);
			}
		}
	
	FRET (OPC_TRUE);
	}


static Compcode
pnni_sig_node_traversed_in_dtl (char* pnni_node_id_str, List* current_transit_lptr, int current_transit_pointer)
	{
	PnniT_DTL_Info*			prev_node_ptr = OPC_NIL;
	int						count;
	
	/** This function checks if the current node	**/
	/** has already been traversed in the DTL.		**/
	FIN (pnni_sig_node_traversed_in_dtl (<args>));
	
	for (count = (current_transit_pointer - 1); count >= 0; count--)
		{
		prev_node_ptr = (PnniT_DTL_Info*) op_prg_list_access (current_transit_lptr, count);
		
		if (!strcmp (prev_node_ptr->node_id_str, pnni_node_id_str))
			{
			/* A match has been found. The node has	*/
			/* already been traversed by the DTL	*/
			FRET (OPC_COMPCODE_SUCCESS);
			}
		}
	
	/* This node was not previously traversed	*/
	FRET (OPC_COMPCODE_FAILURE);
	}
	


/* ---------- (SECTION [DTL Processing] - Internal Function Definitions) ------------- */

static  void pnni_rte_dtl_print_row (PnniT_DTL* DTL_Row_ptr )
	{
	int 						i=0, iRow_Len = op_prg_list_size(DTL_Row_ptr->dtl_ie_lptr);
    PnniT_DTL_Info*				dtl_ie_ptr;
	char 						msg0[255] = {""},msg_tmp[50] = {""};
	char*						node_name_str = OPC_NIL;
	PrgT_String_Hash_Table*		gbl_node_name_hash_tbl_ptr = pnni_gbl_support_node_names_table_get ();

	/* Function to print the contents of a DTL row */
	FIN (pnni_rte_dtl_print_row (PnniT_DTL*));
	
	if (op_prg_odb_ltrace_active ("dtl"))
		{
		strcpy(msg0,"#");
		
		/**  Print This Row  **/
		for (i = 0; i < iRow_Len ; i++)
			{
			dtl_ie_ptr  = (PnniT_DTL_Info*) 
				op_prg_list_access (DTL_Row_ptr->dtl_ie_lptr, i);
			
			if (dtl_ie_ptr->node_id_str != OPC_NIL)
				{
				node_name_str = (char*) prg_string_hash_table_item_get (gbl_node_name_hash_tbl_ptr, dtl_ie_ptr->node_id_str);
				sprintf (msg_tmp, " [%-20s (%-12s),", node_name_str, dtl_ie_ptr->node_id_str);
				strcat (msg0, msg_tmp);
				op_prg_mem_free (node_name_str);
				
				if ( dtl_ie_ptr->output_port_id != OPC_INT_UNDEF)
					sprintf (msg_tmp,"%3d] ,\n",dtl_ie_ptr->output_port_id);
				else
					strcpy (msg_tmp," <INF>] ,\0");
				
				strcat(msg0, msg_tmp);
				} /*endif */
			
			}/* end for */
		
		strcpy (msg_tmp, " ");
		i = strlen (msg0);
		msg0 [i-1]= '\0';  /* Remove the last comma */
	
		/* The "==>> Trans ==>> .." string is at column 75. 
		*
		* This works for 3 addresses in one DTL row... might have to be changed... or scrapped for more.
		*
		*/
	
		while ( i < 75 ) 
			{
			strcat(msg0, msg_tmp);
			i++;
			}
	
		sprintf(msg_tmp, "==>> Trans ==>> [%d]",DTL_Row_ptr->dtl_transit_pointer);	
		strcat (msg0, msg_tmp);
		printf (msg0);
		printf ("\n");
		
		}/* Endif 'ltrace' */
	
	FOUT;
	}


static void 
pnni_sig_dtl_print_list (List* dtl_stack_lptr)
	{
    PnniT_DTL*        			DTL_Row_ptr;
    PnniT_DTL_Info*   			dtl_ie_ptr;
	int 			  			j=0, iStack_Size = op_prg_list_size(dtl_stack_lptr);	
	char 						msg0[255] = {""}, msg_tmp[255] = {""};
	char*						node_name_str = OPC_NIL;
	PrgT_String_Hash_Table*		gbl_node_name_hash_tbl_ptr = pnni_gbl_support_node_names_table_get ();

		   
	/**  PURPOSE:   For testing purposes, print out the current                **/
	/**             DTL stack entry                                            **/
	FIN (pnni_sig_dtl_print_list (List*));
	
	if (op_prg_odb_ltrace_active ("dtl"))
		{
		if (op_prg_list_size (dtl_stack_lptr) == 0)
			{
			printf("\n ERROR: - Empty Stack !!!!!");
			FOUT;
			}
	
		DTL_Row_ptr  = (PnniT_DTL*) 
					op_prg_list_access (dtl_stack_lptr, OPC_LISTPOS_HEAD);
	
	    printf ("\n");
		printf ("################################################################\n");
		printf ("#\n");
		
		printf ("#  Current Transit Pointer = [%d]      ", DTL_Row_ptr->dtl_transit_pointer);
		
		/* Add to 'msg0' ... */

		if (DTL_Row_ptr->dtl_transit_pointer < DTL_Row_ptr->list_size)
			{
			dtl_ie_ptr  = (PnniT_DTL_Info*) 
				op_prg_list_access (DTL_Row_ptr->dtl_ie_lptr, DTL_Row_ptr->dtl_transit_pointer);

			node_name_str = (char*) prg_string_hash_table_item_get (gbl_node_name_hash_tbl_ptr, dtl_ie_ptr->node_id_str);
			sprintf (msg_tmp, " >>>> [%s (%s),", node_name_str, dtl_ie_ptr->node_id_str);
			strcat  (msg0, msg_tmp);
            strcpy (msg_tmp,"\0");
			op_prg_mem_free (node_name_str);
			
			if (dtl_ie_ptr->output_port_id != OPC_INT_UNDEF)
				sprintf (msg_tmp, " %d] <<<<\n",dtl_ie_ptr->output_port_id);
			else
				strcpy (msg_tmp, " <INF>] <<<<\0");

			strcat (msg0, msg_tmp);
			}
		 else
			{
			strcpy(msg_tmp, " >>>> NEXT DTL <<<<");
			strcat(msg0, msg_tmp);
			}
		 
		printf (msg0);
		printf ("\n");
		printf ("#\n");

		/**********************************************************************/
		
		for (j = 0; j < iStack_Size ; j++)
			{
			DTL_Row_ptr  = (PnniT_DTL*) op_prg_list_access(dtl_stack_lptr,j);
			
			pnni_rte_dtl_print_row (DTL_Row_ptr );
			}
		
		printf ("#\n");
		printf ("################################################################\n");
		printf ("\n");
		
		} /* Endif 'ltrace' */

	FOUT;	
	}



static void 
pnni_sig_dtl_get_port_id (List* dtl_stack_lptr, int* port, PnniT_DTL_Info* crankback_dtl_ie)
	{
    PnniT_DTL* row_lptr;
	PnniT_DTL_Info* dtl_info;

	/**  PURPOSE:   Returns, via the argument list, the current                **/
	/**             port number coressponding to the current DTL node.         **/
	FIN (pnni_sig_dtl_get_port_id (<args>));
	
	if (dtl_stack_lptr == OPC_NIL)
		{
		pnni_sig_error ("=> pnni_sig_dtl_get_port_id(..)", "ERROR: DTL Stack Empty !! ",OPC_NIL);
		*port = OPC_INT_UNDEF;
		}
	
	/*
	 * Need to access the double list with three steps.
	 *
	 * 1)  Retrieve the current ROW/DTL in use
	 */
    row_lptr = (PnniT_DTL*) op_prg_list_access (dtl_stack_lptr, OPC_LISTPOS_HEAD);

	if (row_lptr == OPC_NIL)
		{
		pnni_sig_error ("=> pnni_sig_dtl_get_port_id(..)", "ERROR: DTL Row Empty !!",OPC_NIL);
 
		*port = OPC_INT_UNDEF;
		}	
	
	/* 2)  Retrieve the Node in question */
	 dtl_info = (PnniT_DTL_Info*) op_prg_list_access(row_lptr->dtl_ie_lptr, 
											row_lptr->dtl_transit_pointer);

	/* 3)  Assign the port value stored in this location */
	*port = dtl_info->output_port_id;
	
	if (crankback_dtl_ie != OPC_NIL)
		{
		/* Record the IE information for crankback */
		strcpy (crankback_dtl_ie->node_id_str, dtl_info->node_id_str);
		strcpy (crankback_dtl_ie->pg_id_str, dtl_info->pg_id_str);
		crankback_dtl_ie->output_port_id = dtl_info->output_port_id;
		crankback_dtl_ie->complex_node = dtl_info->complex_node;
		}

	FOUT;
	}


static Boolean
pnni_sig_is_node_complex (List* dtl_stack_lptr)
	{
    PnniT_DTL* row_lptr;
	PnniT_DTL_Info* dtl_info;

	/**  PURPOSE:   Returns, via the argument list, the current                **/
	/**             port number coressponding to the current DTL node.         **/
	FIN (pnni_sig_is_node_complex (<args>));
	
	if (dtl_stack_lptr == OPC_NIL)
		{
		pnni_sig_error ("=> pnni_sig_dtl_get_port_id(..)", "ERROR: DTL Stack Empty !! ",OPC_NIL);
		}
	
	/*
	 * Need to access the double list with three steps.
	 *
	 * 1)  Retrieve the current ROW/DTL in use
	 */
    row_lptr = (PnniT_DTL*) op_prg_list_access (dtl_stack_lptr, OPC_LISTPOS_HEAD);

	if (row_lptr == OPC_NIL)
		{
		pnni_sig_error ("=> pnni_sig_dtl_get_port_id(..)", "ERROR: DTL Row Empty !!",OPC_NIL);
		}	
	
	/* 2)  Retrieve the Node in question */
	 dtl_info = (PnniT_DTL_Info*) op_prg_list_access(row_lptr->dtl_ie_lptr, 
											row_lptr->dtl_transit_pointer);

	FRET (dtl_info->complex_node);
	}


static Boolean 
pnni_sig_dtl_lowest_level_dtl (List* dtl_stack_lptr, Objid curr_node_objid,PnniT_DTL* dtl_Main_Stack)
	{
	Boolean 	result;
	Boolean		complex_node;
	
	/**  PURPOSE:   Returns 'OPC_TRUE' (Boolean) if this is a Physical         **/
	/**             (not Logical) node; else 'OPC_FALSE'                       **/
	FIN (pnni_sig_dtl_lowest_level_dtl(List* dtl_stack_lptr, Objid curr_node_objid));
	
	complex_node = pnni_sig_is_node_complex (dtl_stack_lptr);
	
    if (complex_node == OPC_TRUE)
		{
		/* If the physical port_id is OPC_NIL, this is a LGN and not    */
		/* a physical level node.                                       */
	   
	    if (dtl_Main_Stack->dest_ntwk_node_objid != curr_node_objid) 
			result = OPC_FALSE;   /* Yip, it really is a LGN            */
		else 
			result = OPC_TRUE;    /* Nope, it's actually the Dest Node. */
		
		}
	else
		{
		result = OPC_TRUE;
		}

	FRET (result);
	}

static PnniT_DTL* 
pnni_sig_dtl_get_curr_trans_ptr (List* dtl_stack_lptr)
	{
	PnniT_DTL* dtl_entry;   /* DTL Entry in the stack */

	/**  PURPOSE:   Returns, via the argument list, the current                **/
	/**             DTL Information Element (IE) from the top of               **/
	/**             the DTL stack.                                             **/
	FIN (pnni_sig_dtl_get_curr_trans_ptr (List*));
	
	/* Test for NULL   */
	if (dtl_stack_lptr == OPC_NIL)
		{
		pnni_sig_error ("=> pnni_sig_dtl_get_curr_trans_ptr(..)","ERROR: dtl_stack_lptr == NULL",OPC_NIL);
		}
	
	/* Access the 'dtl_stack' list, position 'dtl_transit_pointer' */
	dtl_entry = 
		(PnniT_DTL*) op_prg_list_access((List*) dtl_stack_lptr,	OPC_LISTPOS_HEAD);

	/* Test for NULL  */
	if (dtl_entry == OPC_NIL)
		{
		pnni_sig_error ("=> pnni_sig_dtl_get_curr_trans_ptr(..)","ERROR: dtl_entry == NULL",OPC_NIL);		
		}
	
	if (dtl_entry->dtl_transit_pointer >= dtl_entry->list_size)
		{
		FRET (OPC_NIL);
		}
	
	FRET (dtl_entry);

	}


static Boolean 
pnni_sig_dtl_stack_exhausted (List* dtl_stack_lptr)
	{
	Boolean result;

	/**  PURPOSE:   Returns 'OPC_FALSE' if there are no more DTL IE's          **/
	/**             remaining on the DTL stack; else 'OPC_TRUE'                **/
	FIN (pnni_sig_dtl_stack_exhausted(List* dtl_stack_lptr));
	
	/* Test for NULL */
	if (dtl_stack_lptr == OPC_NIL)
		{
		pnni_sig_error ("=> pnni_sig_dtl_stack_exhausted()","ERROR: dtl_entry == NULL",OPC_NIL);		
		}

	if (op_prg_list_size (dtl_stack_lptr) == 0)
		{
		result = OPC_TRUE;
		}
	else
		{
		result = OPC_FALSE;
		}
	
	FRET (result);
	}


static void 
pnni_sig_dtl_push_onto_stack (List* dtl_stack_lptr, PnniT_DTL* dtl_entry)
	{
    /**  PURPOSE:   Adds a DTL IE to the top of the DTL stack.                 **/
	FIN (pnni_sig_dtl_push_onto_stack (List*, PnniT_DTL*));
	
	/* Test for NULL  */
	if (dtl_stack_lptr == OPC_NIL)
		{
		pnni_sig_error ("=> pnni_sig_dtl_push_onto_stack()","ERROR: dtl_stack_lptr == NULL",OPC_NIL);		
		}

	/* Test for NULL  */
	if (dtl_entry == OPC_NIL)
		{
		pnni_sig_error ("=> pnni_sig_dtl_push_onto_stack()","ERROR: dtl_entry == NULL",OPC_NIL);		
	  	}
	

	dtl_entry->dtl_transit_pointer = 0;

	/* Insert new dtl on top of the stack */
	op_prg_list_insert (dtl_stack_lptr, dtl_entry, OPC_LISTPOS_HEAD);

	/* Ensure that we are pointing to the first DTL IE of  */
	/* (new) top stack entry.                              */
   	
	dtl_entry->dtl_transit_pointer = 0;
	
	pnni_sig_dtl_print_list (dtl_stack_lptr);
	
	FOUT;
	}

static void
pnni_sig_dtl_pop_from_stack (List* dtl_stack_lptr)
    { 
    PnniT_DTL_Info  *dtl_ie_ptr = OPC_NIL;
    PnniT_DTL       *dtl_row_ptr = OPC_NIL;
    int             Row_Len = 0;

	/**  PURPOSE:   Removes a DTL IE from the top of the DTL stack.  **/
    FIN (pnni_sig_dtl_pop_from_stack(List* dtl_row_lptr));
 
 
    /* Test for NULL  */
    if (dtl_stack_lptr == OPC_NIL)
        {
        pnni_sig_error ("=> pnni_sig_dtl_pop_from_stack()","ERROR: dtl_stack_lptr == NULL",OPC_NIL); 
        }
 
    /* Remove the DTL at the top of the stack */
    dtl_row_ptr = (PnniT_DTL *) op_prg_list_remove ((List*) dtl_stack_lptr, OPC_LISTPOS_HEAD);
 
    Row_Len = op_prg_list_size (dtl_row_ptr->dtl_ie_lptr);
	
    /* Remove the list of DTL IE's which make up this stack Row.*/
    while (Row_Len > 0)
        {
        Row_Len--;
 
        /* Remove this IE entry from the Row ... at pos Row_Len.*/
        dtl_ie_ptr = (PnniT_DTL_Info *) op_prg_list_remove (dtl_row_ptr->dtl_ie_lptr , Row_Len);
 
		op_prg_mem_free (dtl_ie_ptr->node_id_str);
		op_prg_mem_free (dtl_ie_ptr->pg_id_str);
		
        /* Free the memory that IE occupied.*/
        if (dtl_ie_ptr != OPC_NIL)
            op_prg_mem_free (dtl_ie_ptr);
        }
 
    /* Free the memory for the DTL at the top of the stack */
    op_prg_mem_free (dtl_row_ptr);
 
    FOUT;
    }

static void 
pnni_sig_dtl_increment_trans_ptr (List* dtl_stack_lptr)
	{
    PnniT_DTL* dtl_entry;
	
	/**  PURPOSE:   Moves to the Node Transit Pointer from the currnet node,   **/
	/**             to the next node within that DTL IE.                       **/
	FIN (pnni_sig_dtl_increment_trans_ptr (List* dtl_stack_lptr));
	
	/* Test for NULL  */
	if (dtl_stack_lptr == OPC_NIL)
		{
		pnni_sig_error ("=> pnni_sig_dtl_increment_trans_ptr()","ERROR: dtl_stack_lptr == NULL",OPC_NIL);		
		}
	
	/* Access the dtl_stack list, position dtl_transit_pointer */
	dtl_entry = (PnniT_DTL*) op_prg_list_access ((List*) dtl_stack_lptr, OPC_LISTPOS_HEAD);

	/* Test for NULL  */
	if (dtl_entry == OPC_NIL)
		{
		pnni_sig_error ("=> pnni_sig_dtl_increment_trans_ptr()","ERROR: dtl_entry == NULL",OPC_NIL);		
		}
	
	/* Increment the position pointer in the dtl on top of the stack */
	dtl_entry->dtl_transit_pointer++; 
	
	FOUT;	
	}






PNNIC_EXPORT PnniT_Link_IG*
pnni_sig_get_link_on_port (int port_id, PnniT_Djk_TDB_Record* root_node_tdb_record_ptr)
	{
	int					i, list_size;
	PnniT_Link_IG*		link_ptr;
	
	/** Returns the link connected to a given port **/
	FIN (pnni_sig_get_link_on_port (<args>));
	
	/* Check horizontal links */
	list_size = op_prg_list_size (root_node_tdb_record_ptr->horz_link_info_lptr);
	for (i = 0; i < list_size; i++)
		{
		link_ptr = (PnniT_Link_IG*) op_prg_list_access (root_node_tdb_record_ptr->horz_link_info_lptr, i);
		if ((link_ptr->edge_data_ptr->local_port_id == port_id) && 
				(link_ptr->edge_data_ptr->link_condition == PnniC_Link_Condition_Up))
			FRET (link_ptr);
		}
	
	list_size = op_prg_list_size (root_node_tdb_record_ptr->uplink_info_lptr);
	for (i = 0; i < list_size; i++)
		{
		link_ptr = (PnniT_Link_IG*) op_prg_list_access (root_node_tdb_record_ptr->uplink_info_lptr, i);
		if ((link_ptr->edge_data_ptr->local_port_id == port_id) && 
				(link_ptr->edge_data_ptr->link_condition == PnniC_Link_Condition_Up))
			FRET (link_ptr);
		}
	
	/* No node on link to port found */
	FRET (OPC_NIL);
	}	


static char*
pnni_sig_get_nbr_on_port (int port_id, PnniT_Djk_TDB_Record* root_node_tdb_record_ptr)
	{
	PnniT_Link_IG*		link_ptr;
	
	/** Returns the node name of the neighbor	**/
	/** connected to a given port 				**/
	FIN (pnni_sig_get_nbr_on_port (<args>));
	
	link_ptr = pnni_sig_get_link_on_port (port_id,root_node_tdb_record_ptr);
	
	if (link_ptr == OPC_NIL)
		{
		FRET (OPC_NIL);
		}
	else
		{
		FRET (link_ptr->nbr_node_id_str_ptr);
		}	
	}



/**************************************************************/
/***														***/
/***			 		CRANKBACK CODE 	 					***/
/***														***/
/**************************************************************/

PNNIC_EXPORT PnniT_Crankback_IE*
pnni_sig_crankback_ie_init (void)
	{
	PnniT_Crankback_IE*		crankback_ie = OPC_NIL;
	
	/** Allocate memory and initialize a crankback IE structure **/
	FIN (pnni_sig_crankback_ie_init (void));
	
	crankback_ie = (PnniT_Crankback_IE*) op_prg_mem_alloc (sizeof (PnniT_Crankback_IE));
	crankback_ie->blocked_transit_ptr = (PnniT_Transit_Id*) op_prg_mem_alloc (sizeof (PnniT_Transit_Id));
	crankback_ie->cause = PNNIC_CRANKBACK_UNSET;
	crankback_ie->blocked_transit_ptr->pre_node_id_str = OPC_NIL;
	crankback_ie->blocked_transit_ptr->succ_node_id_str = OPC_NIL;
	crankback_ie->blocked_transit_ptr->port_id = OPC_INT_UNDEF;
	crankback_ie->blocked_transit_ptr->vpi = OPC_INT_UNDEF;
	crankback_ie->blocked_transit_ptr->vci = OPC_INT_UNDEF;
	
	FRET (crankback_ie);
	}


PNNIC_EXPORT void
pnni_sig_crankback_ie_set (PnniT_Crankback_IE* crankback_ie, PnniC_Transit_Type type, int cause, 
		int node_objid, int port_id)
	{
	AtmT_Node_Id*			node_id_ptr = OPC_NIL;
	AtmT_Peer_Group_Id*		pg_id_ptr = OPC_NIL;
	char					crankback_msg [25];

	/** Set the crankback IE that will be relayed by the 'release' message.	**/
	FIN (pnni_sig_crankback_ie_set (<args>));
	
	/* Check that the current node suppports crankback procedures before setting */
	if (crankback_ie != OPC_NIL)
		{
		if (OPC_COMPCODE_FAILURE == (pnni_sig_node_info_get (node_objid, &node_id_ptr, &pg_id_ptr)))
			FOUT;
		
		atm_node_id_param_get (node_id_ptr, AtmC_Current_Level_Id, &crankback_ie->level);
		crankback_ie->cause = cause;
		crankback_ie->blocked_transit_type = type;
		
		if (type == PnniC_Blocked_Node)
			{
			/* Delete old information, if any */
			if (crankback_ie->blocked_transit_ptr->succ_node_id_str != OPC_NIL)
				{
				op_prg_mem_free (crankback_ie->blocked_transit_ptr->succ_node_id_str);
				crankback_ie->blocked_transit_ptr->succ_node_id_str = OPC_NIL;
				}
			if (crankback_ie->blocked_transit_ptr->pre_node_id_str != OPC_NIL)
				{
				op_prg_mem_free (crankback_ie->blocked_transit_ptr->pre_node_id_str);
				crankback_ie->blocked_transit_ptr->pre_node_id_str = OPC_NIL;
				}
			
			crankback_ie->blocked_transit_ptr->port_id = OPC_INT_UNDEF;
							
			crankback_ie->blocked_transit_ptr->succ_node_id_str = atm_node_id_string_get (node_id_ptr);
			/* Note: Preceeding node and port info are set when the */
			/* crankback message is received by the preceeding node	*/
			}
		else if (type == PnniC_Blocked_Link)
			{
			/* Delete old information, if any */
			if (crankback_ie->blocked_transit_ptr->pre_node_id_str != OPC_NIL)
				op_prg_mem_free (crankback_ie->blocked_transit_ptr->pre_node_id_str);
			
			crankback_ie->blocked_transit_ptr->pre_node_id_str = atm_node_id_string_get (node_id_ptr);
			crankback_ie->blocked_transit_ptr->port_id = port_id;
			}
		
		if (op_prg_odb_ltrace_active ("crankback"))
			{
			strcpy (crankback_msg, "Crankback IE created. ");
			pnni_sig_crankback_ie_ltrace_print (crankback_ie, crankback_msg);
			}
		
		}
	FOUT;
	}


PNNIC_EXPORT void
pnni_sig_obtain_link_ig_list (List* link_ig_lptr, PnniT_Djk_TDB* tdb_ptr, PnniT_Link_Type link_type)
	{
	PnniT_Djk_TDB_Record*		tdb_record_ptr = OPC_NIL;
	char*						key_ptr;
	List*						node_key_lptr;
	List*						tdb_link_list;
	int							num_nodes, node_count, list_size, list_count;		
	PnniT_Link_IG*				link_ig_ptr;
	
	/** Obtains a list of all link IGs of the specified type. **/
	FIN (pnni_sig_obtain_link_ig_list (<args>));	
	
	/* Retrieve all the keys from the TDB and then get all the TDB records */
	node_key_lptr = prg_string_hash_table_keys_get (tdb_ptr->nodal_info_htable_ptr);
	num_nodes = op_prg_list_size (node_key_lptr);
	
	for (node_count = 0; node_count < num_nodes; node_count++)
		{
		key_ptr = (char*) op_prg_list_access (node_key_lptr, node_count);
		tdb_record_ptr = 
			(PnniT_Djk_TDB_Record*) prg_string_hash_table_item_get (tdb_ptr->nodal_info_htable_ptr, key_ptr);
		
		/* Select the list to consider based on the type of links to search for (hlink	*/
		/* vs uplink; LGN hlinks and induced uplinks will be differentiated later)		*/
		if ((link_type == PnniC_Horz_Link) || (link_type == PnniC_Lgn_Horz_Link))
			tdb_link_list = tdb_record_ptr->horz_link_info_lptr;
		else
			tdb_link_list = tdb_record_ptr->uplink_info_lptr;
		
		list_size = op_prg_list_size (tdb_link_list);
	
		for (list_count = 0; list_count < list_size; list_count++)
			{
			link_ig_ptr = (PnniT_Link_IG*) op_prg_list_access (tdb_link_list, list_count);
			
			/* If the link is the correct type, add it to the list */
			if (link_ig_ptr->edge_data_ptr->link_type == link_type)
				op_prg_list_insert (link_ig_lptr, link_ig_ptr, OPC_LISTPOS_TAIL);
			}
		}
	
	/* Free the hash key list */
	op_prg_list_free (node_key_lptr);
	op_prg_mem_free (node_key_lptr);

	FOUT;
	}


PNNIC_EXPORT void
pnni_sig_crankback_ie_ltrace_print (PnniT_Crankback_IE* crankback_ie, char* crankback_event)
	{
	char			cause_str [128], type_str [50];
	char			msg_str1 [128], msg_str2 [128];
	
	FIN (pnni_sig_crankback_ie_ltrace_print (<args>));
	
	if (crankback_ie != OPC_NIL)
		{
		/* Set the type string */
		if (crankback_ie->blocked_transit_type == PnniC_Blocked_Node)
			strcpy (type_str, "Type: Blocked Node");
		else if (crankback_ie->blocked_transit_type == PnniC_Blocked_Link)
			strcpy (type_str, "Type: Blocked Link");
		else
			strcpy (type_str, "Type: Blocked Succeeding Node");
		
		/* Obtain the cause string */
		pnni_rte_crankback_cause_to_string (crankback_ie->cause, cause_str);
		
		sprintf (msg_str1, "Level: %d", crankback_ie->level);
		sprintf (msg_str2, "Cause: %s", cause_str);
		
		op_prg_odb_print_major (crankback_event, type_str, msg_str1, msg_str2, OPC_NIL);
		}
	
	FOUT;
	}
