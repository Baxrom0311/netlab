/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/pnni/pnni_tdb_translate.ex.c (27813 bytes, 734 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* FILENAME: pnni_tdb_translate.ex.c 						*/
/* FUNCTIONS: PNNI Topology Database translation functions	*/
/* to convert Flooding TDB information to DJK TDB data.		*/

/****************************************/
/*		Copyright (c) 1987-2008			*/
/*		by OPNET Technologies, Inc.		*/
/*		(A Delaware Corporation)		*/
/*	3400 International Drive,  N.W.		*/
/*		Washington, D.C., U.S.A.		*/
/*			All Rights Reserved.		*/
/****************************************/

#include <opnet.h>
#include <ams_atm_address_support.h>
#include <pnni.h>
#include <pnni_nbr_fsm.h>
#include <pnni_rte_dtypes.h>
#include <pnni_tdb_ptypes.h>

#define	LTRACE_TDB	op_prg_odb_ltrace_active ("tdb")

/***** Local Function Declarations *****/
static void 	pnni_tdb_translate_nodal_state_ig (PnniT_PTSE_TLV*, PnniT_Nodal_State_IG*,
						PnniT_Djk_Nodal_IG*, PnniT_Translate_Code);
static void		pnni_tdb_translate_nodal_ig (PnniT_PTSE_TLV*, PnniT_Nodal_IG*, PnniT_Djk_Nodal_IG*, 
						PnniT_Translate_Code);  
static void 	pnni_tdb_translate_ira_ig (PnniT_PTSE_TLV*, PnniT_IRA_IG*, PnniT_Djk_TDB_Record*, 
						PnniT_Translate_Code);     

/* static void		pnni_tdb_translate_era_ig (PnniT_PTSE_TLV*, PnniT_ERA_IG*, PnniT_Djk_TDB_Record*, 
						PnniT_Translate_Code);	
static void		pnni_tdb_translate_atm_node_id_copy (AtmT_Node_Id*, AtmT_Node_Id*);*/
static void		pnni_tdb_translate_horz_link_ig (PnniT_PTSE_TLV*, PnniT_Horz_Link_IG*, 
						PnniT_Djk_TDB_Record*, PnniT_Translate_Code);
static void		pnni_tdb_translate_uplink_ig (PnniT_PTSE_TLV*, PnniT_Uplink_IG*, PnniT_Djk_TDB_Record*, 
						PnniT_Translate_Code);

static PnniT_Djk_TDB_Record*			pnni_tdb_translate_djk_tdb_record_create (PrgT_String_Hash_Table*, char*);  	  
static void								pnni_tdb_translate_djk_nodal_ig_initialize (PnniT_Djk_Nodal_IG*);		   
static PnniT_Link_IG*					pnni_tdb_translate_link_ig_create (List*);		
static PnniT_End_Station_Address_Map*	pnni_tdb_translate_end_station_address_map_create (List*);			 
static void 							pnni_tdb_translate_error (char*, char*);

/***** Procedures *****/
void
pnni_tdb_translate (AtmT_Node_Id* my_node_id, PnniT_Topology_DB* flooding_tdb_ptr, 
					PnniT_Djk_TDB* djk_tdb_ptr)
	{					
	int						ptse_list_size, i;
	List*					ptse_lptr;				 
	PnniT_TDB_PTSE			*ptse_ptr;

	/** Note: This function is not currently used.								**/
	/** Finds all of the PTSE's in the Flooding TDB of the argument node and	**/
	/** translates them into corresponding DJK TDB data structures.				**/
	FIN (pnni_tdb_translate (my_node_id, flooding_tdb_ptr, djk_tdb_ptr));

	/* Get the Flooding TDB of the node being refreshed */	
	ptse_lptr = pnni_tdb_node_ptse_list_get (flooding_tdb_ptr, my_node_id);	
	ptse_list_size =  op_prg_list_size (ptse_lptr);

	/* Loop through and translate all PTSEs in the Flooding TDB */
	for (i = 0; i < ptse_list_size; i++)
		{
		ptse_ptr = (PnniT_TDB_PTSE*) op_prg_list_remove (ptse_lptr, OPC_LISTPOS_HEAD);			
		pnni_tdb_translate_ptse_to_djk_tdb (ptse_ptr->ptse_tlv_ptr, djk_tdb_ptr, PnniC_Translate_PTSE_Add);
		}
	prg_list_free (ptse_lptr);	

	FOUT;
	}

Compcode
pnni_tdb_translate_ptse_to_djk_tdb (PnniT_PTSE_TLV* ptse_tlv_ptr, PnniT_Djk_TDB* djk_tdb_ptr, 
		PnniT_Translate_Code code)
	{
	PnniT_Djk_TDB_Record*	djk_tdb_record_ptr;
	char*					key_str_ptr;

	/** Main function to translate a PTSE into the corresponding DJK TDB entry **/
	FIN (pnni_tdb_translate_ptse_to_djk_tdb (ptse_tlv_ptr, djk_tdb_ptr, code));
	
	/* Do not translate if the PTSE is expired */
	if ((ptse_tlv_ptr->value_ptr == OPC_NIL) || 
		((code == PnniC_Translate_PTSE_Add) && (ptse_tlv_ptr->ptse_rem_lifetime == EXPIRED_AGE)))
		FRET (OPC_COMPCODE_FAILURE);

	/* Get the node_id key string for the DJK TDB record */
	key_str_ptr = atm_node_id_string_get (ptse_tlv_ptr->orig_node_id);

	/* Obtain the DJK TDB record for the node that built the PTSE */
	djk_tdb_record_ptr = (PnniT_Djk_TDB_Record*) prg_string_hash_table_item_get
				(djk_tdb_ptr->nodal_info_htable_ptr, key_str_ptr);
	
	/* Create a new record if one does not already exist for the node */
	if (djk_tdb_record_ptr == OPC_NIL)
		djk_tdb_record_ptr = pnni_tdb_translate_djk_tdb_record_create (djk_tdb_ptr->nodal_info_htable_ptr,
				key_str_ptr);
	
	op_prg_mem_free (key_str_ptr);
	
	switch (ptse_tlv_ptr->ptse_type)
		{
		case (PnniC_Nodal_IG):			
			pnni_tdb_translate_nodal_ig (ptse_tlv_ptr, (PnniT_Nodal_IG*) ptse_tlv_ptr->value_ptr,
					djk_tdb_record_ptr->nodal_ig_ptr, code);	   
			break;
		case (PnniC_IRA_IG):
			pnni_tdb_translate_ira_ig (ptse_tlv_ptr, (PnniT_IRA_IG*) ptse_tlv_ptr->value_ptr, 
					djk_tdb_record_ptr, code);
			break;
		case (PnniC_ERA_IG):
			/* ###KRAO : No translation needed as ERA IG's are never used for routing	*/
			/* pnni_tdb_translate_era_ig (ptse_tlv_ptr, (PnniT_ERA_IG*) ptse_tlv_ptr->value_ptr, 
					djk_tdb_record_ptr, code); */
			break;
		case (PnniC_Horz_Link_IG):
			pnni_tdb_translate_horz_link_ig (ptse_tlv_ptr, (PnniT_Horz_Link_IG*) ptse_tlv_ptr->value_ptr,
						djk_tdb_record_ptr, code);
			break;			
		case (PnniC_Uplink_IG):
			pnni_tdb_translate_uplink_ig (ptse_tlv_ptr, (PnniT_Uplink_IG*) ptse_tlv_ptr->value_ptr,
						djk_tdb_record_ptr, code);
			break;
		case (PnniC_Nodal_State_IG):
			pnni_tdb_translate_nodal_state_ig (ptse_tlv_ptr, (PnniT_Nodal_State_IG*) ptse_tlv_ptr->value_ptr,
						djk_tdb_record_ptr->nodal_ig_ptr, code);
			break;
		default:
			pnni_tdb_translate_error ("TDB translate: Unknown PTSE type.", OPC_NIL);
			break;
		}

	FRET (OPC_COMPCODE_SUCCESS);
	}

/******* LOCAL FUNCTIONS *******/

static void
pnni_tdb_translate_nodal_state_ig (PnniT_PTSE_TLV* ptse_tlv_ptr, PnniT_Nodal_State_IG* flooding_ig_ptr,
	PnniT_Djk_Nodal_IG* djk_ig_ptr, PnniT_Translate_Code code)
	{
	int				size, count;
	PnniT_RA_IG*	raig_ptr = OPC_NIL;
	PnniT_RA_IG*	incoming_raig_ptr = OPC_NIL;
	
	/** Translates a PTSE Nodal State IG into the DJK TDB format **/
	FIN (pnni_tdb_translate_nodal_state_ig (ptse_tlv_ptr, flooding_ig_ptr, djk_ig_ptr, code));
  	
	/* Copy or deallocate raig info */
	if (code == PnniC_Translate_PTSE_Add)
		{
		size = op_prg_list_size (flooding_ig_ptr->outgoing_raig_lptr);
		
		for (count = 0; count < size; count++)
			{
			raig_ptr = (PnniT_RA_IG*) op_prg_mem_alloc (sizeof (PnniT_RA_IG));
			incoming_raig_ptr = (PnniT_RA_IG*) op_prg_list_access (flooding_ig_ptr->outgoing_raig_lptr, count);
			op_prg_mem_copy (incoming_raig_ptr, raig_ptr, sizeof (PnniT_RA_IG));
			djk_ig_ptr->vertex_data_ptr->ra_ig [incoming_raig_ptr->service_category] = raig_ptr;
			}
		}
	else /* code == PnniC_Translate_PTSE_Destroy */
		{
		for (count = 0; count < AMSC_QOS_CLASS_COUNT; count++)
			{
			op_prg_mem_free (djk_ig_ptr->vertex_data_ptr->ra_ig [count]);
			}
		}
	
	FOUT;
	}
			
static void
pnni_tdb_translate_nodal_ig (PnniT_PTSE_TLV* ptse_tlv_ptr, PnniT_Nodal_IG* flooding_ig_ptr, 
	PnniT_Djk_Nodal_IG* djk_ig_ptr, PnniT_Translate_Code code)
	{	
	/** Translates a PTSE Nodal IG into the DJK TDB record Nodal IG **/
	FIN (pnni_tdb_translate_nodal_ig (ptse_tlv_ptr, flooding_ig_ptr, djk_ig_ptr, code));

	if (code == PnniC_Translate_PTSE_Add)
		{	
		/* Fill in nodal IG data, replacing old information if it exists */
		if (djk_ig_ptr->vertex_data_ptr->pnni_node_id_str != OPC_NIL)
			{
			/* Free the string	*/
			op_prg_mem_free (djk_ig_ptr->vertex_data_ptr->pnni_node_id_str);
			}
		
		djk_ig_ptr->vertex_data_ptr->pnni_node_id_str = atm_node_id_string_get (ptse_tlv_ptr->orig_node_id);
		
		if (djk_ig_ptr->vertex_data_ptr->pnni_pg_id_str != OPC_NIL)
			{
			/* Free the string	*/
			op_prg_mem_free (djk_ig_ptr->vertex_data_ptr->pnni_pg_id_str);
			}
		
		djk_ig_ptr->vertex_data_ptr->pnni_pg_id_str = atm_peer_group_id_string_get(ptse_tlv_ptr->orig_node_pg_id);
		djk_ig_ptr->vertex_data_ptr->node_condition = PnniC_Node_Active;
		djk_ig_ptr->vertex_data_ptr->complex_node = flooding_ig_ptr->nodal_rep;	
		djk_ig_ptr->atm_address = flooding_ig_ptr->orig_node_atm_addr;
		djk_ig_ptr->restricted_transit = flooding_ig_ptr->restricted_transit;	
		/* djk_ig_ptr->restricted_branching = flooding_ig_ptr->restricted_branching */
		/* Check if higher level info is already set before attempting to translate */
		
		if (flooding_ig_ptr->higher_level_info != OPC_NIL)
			{
			djk_ig_ptr->parent_node_id_str = atm_node_id_string_get (flooding_ig_ptr->higher_level_info->parent_node_id);
			djk_ig_ptr->parent_node_pg_id_str = 
					atm_peer_group_id_string_get (flooding_ig_ptr->higher_level_info->parent_node_pg_id);			
			}
		}
	else /* code == PnniC_Translate_PTSE_Destroy */
		{
		djk_ig_ptr->vertex_data_ptr->node_condition = PnniC_Node_Inactive;
		}

	FOUT;
	}

static void
pnni_tdb_translate_ira_ig (PnniT_PTSE_TLV* ptse_tlv_ptr, PnniT_IRA_IG* flooding_ig_ptr, 
	PnniT_Djk_TDB_Record* djk_tdb_record_ptr, PnniT_Translate_Code code)
	{
	Boolean							found = OPC_FALSE;
	int								match_atm_address = OPC_INT_UNDEF;
	int								i = 0;
	PnniT_End_Station_Address_Map*	djk_ig_ptr;
	int								list_size;
	
	/** Translates a PTSE Internal Reachable Address IG into a DJK end station address map **/
	FIN (pnni_tdb_translate_ira_ig (ptse_tlv_ptr, flooding_ig_ptr, djk_tdb_record_ptr, code));

	/* Find corresponding end station address map in the DJK TDB record by matching reachable address */
	if (flooding_ig_ptr->end_stn_node_id != OPC_NIL)
		{
		/* IRA is for an end station.  Match on the end station atm address */
		match_atm_address = flooding_ig_ptr->end_stn_node_id->atm_address;
		list_size = op_prg_list_size (djk_tdb_record_ptr->reachability_info_lptr);
	
		while ((found == OPC_FALSE) && (i < list_size))
			{
			djk_ig_ptr = (PnniT_End_Station_Address_Map*) op_prg_list_access (djk_tdb_record_ptr->reachability_info_lptr, i++);
			if (djk_ig_ptr->nbr_flat_address == match_atm_address)
				found = OPC_TRUE;
			}
		}
	else
		{
		/* IRA is for an NNI node. Match on the network node flat address */
		match_atm_address = ptse_tlv_ptr->orig_node_id->atm_address;
		list_size = op_prg_list_size (djk_tdb_record_ptr->reachability_info_lptr);
	
		while ((found == OPC_FALSE) && (i < list_size))
			{
			djk_ig_ptr = (PnniT_End_Station_Address_Map*) op_prg_list_access (djk_tdb_record_ptr->reachability_info_lptr, i++);
			if (djk_ig_ptr->ntwk_node_flat_address == match_atm_address)
				found = OPC_TRUE;
			}
		}
	
	if (code == PnniC_Translate_PTSE_Add)
		{
		/* Create new RA iG if no matching one was found */
		if (found == OPC_FALSE)
			djk_ig_ptr = pnni_tdb_translate_end_station_address_map_create (djk_tdb_record_ptr->reachability_info_lptr);
	
		/* Update end_station_address_map data */
		if (flooding_ig_ptr->end_stn_node_id != OPC_NIL)
			djk_ig_ptr->nbr_flat_address = flooding_ig_ptr->end_stn_node_id->atm_address;
		djk_ig_ptr->atm_port_id = flooding_ig_ptr->port_id;
		
		/* Incoming and outgoing raig lists are NIL at higher levels */
		if (flooding_ig_ptr->incoming_raig_lptr != OPC_NIL)
			op_prg_list_elems_copy (flooding_ig_ptr->incoming_raig_lptr, djk_ig_ptr->incoming_raig_lptr); 
		if (flooding_ig_ptr->outgoing_raig_lptr != OPC_NIL)
			op_prg_list_elems_copy (flooding_ig_ptr->outgoing_raig_lptr, djk_ig_ptr->outgoing_raig_lptr); 
		
		djk_ig_ptr->link_condition = PnniC_Link_Condition_Up;
		djk_ig_ptr->ntwk_node_flat_address = ptse_tlv_ptr->orig_node_id->atm_address;
		
		if (flooding_ig_ptr->end_stn_node_id != OPC_NIL)
			djk_ig_ptr->reachable_address = pnni_support_node_id_alloc (ptse_tlv_ptr->orig_node_id);
		else
			djk_ig_ptr->reachable_address = OPC_NIL;
		
		/* Only higher level nodes have summarized peer group id info */
		if (flooding_ig_ptr->summarized_pg_id != OPC_NIL)
			djk_ig_ptr->summarized_pg_id = pnni_support_peer_group_id_alloc (flooding_ig_ptr->summarized_pg_id);
		}
	else if (found == OPC_TRUE) /* code == PnniC_Translate_PTSE_Destroy; Check that IG exists */
		{
		djk_ig_ptr->link_condition = PnniC_Link_Condition_Down;
		}
	
	FOUT;
	}

# if 0
static void
pnni_tdb_translate_era_ig (PnniT_PTSE_TLV* ptse_tlv_ptr, PnniT_ERA_IG* flooding_ig_ptr, 
	PnniT_Djk_TDB_Record* djk_tdb_record_ptr, PnniT_Translate_Code code)
   {
	Boolean							found = OPC_FALSE;
	int								match_atm_address = OPC_INT_UNDEF;
   	int								i = 0;
	PnniT_End_Station_Address_Map*	djk_ig_ptr;
	int								list_size;
	
	/** Translates a PTSE external reachable address IG into a DJK end station address map **/
	FIN (pnni_tdb_translate_era_ig (flooding_ig_ptr, djk_tdb_record_ptr));
		 
	/* Find corresponding end station address map in the DJK TDB record by matching reachable address */
	match_atm_address = flooding_ig_ptr->end_stn_node_id->atm_address;
	list_size = op_prg_list_size (djk_tdb_record_ptr->reachability_info_lptr);
	
	while ((found == OPC_FALSE) && (i < list_size))
		{
		djk_ig_ptr = (PnniT_End_Station_Address_Map*) op_prg_list_access (djk_tdb_record_ptr->reachability_info_lptr, i++);
		if (djk_ig_ptr->nbr_flat_address == match_atm_address)
			found = OPC_TRUE;
		}
	
	if (code == PnniC_Translate_PTSE_Add)
		{
		/* Create new RA IG if no matching one was found */
		if (found == OPC_FALSE)
			djk_ig_ptr = pnni_tdb_translate_end_station_address_map_create (djk_tdb_record_ptr->reachability_info_lptr);
	
		/* Update end_station address map data */
		djk_ig_ptr->nbr_flat_address = flooding_ig_ptr->end_stn_node_id->atm_address;
		djk_ig_ptr->atm_port_id = flooding_ig_ptr->port_id;
		
		/* Incoming and outgoing raig lists are NIL at higher levels */
		if (flooding_ig_ptr->incoming_raig_lptr != OPC_NIL)
			op_prg_list_elems_copy (flooding_ig_ptr->incoming_raig_lptr, djk_ig_ptr->incoming_raig_lptr); 
		if (flooding_ig_ptr->outgoing_raig_lptr != OPC_NIL)
			op_prg_list_elems_copy (flooding_ig_ptr->outgoing_raig_lptr, djk_ig_ptr->outgoing_raig_lptr); 
		 
		djk_ig_ptr->link_condition = PnniC_Link_Condition_Up;
		djk_ig_ptr->ntwk_node_flat_address = ptse_tlv_ptr->orig_node_id->atm_address;
		djk_ig_ptr->reachable_address = pnni_support_node_id_alloc (ptse_tlv_ptr->orig_node_id);
		}
	else if (found == OPC_TRUE) /* code == PnniC_Translate_PTSE_Destroy; Check that IG exists */
		{
		djk_ig_ptr->link_condition = PnniC_Link_Condition_Down;
		}
	
	FOUT;
	}

static void
pnni_tdb_translate_atm_node_id_copy (AtmT_Node_Id* orig_node_id, AtmT_Node_Id* copy_node_id)
	{
	int		count;
	int	   	orig_node_current_level_id, orig_node_child_level_id;
	int*	orig_node_group_hierarchy_info_ptr = OPC_NIL;
	int		orig_node_hierarchy_info_size, orig_node_atm_address;
	
	/** Copies an AtmT_Node_Id structure **/
	FIN (pnni_tdb_translate_atm_node_id_copy (orig_node_id, copy_node_id));
	atm_node_id_param_get (orig_node_id, AtmC_Current_Level_Id, &orig_node_current_level_id);
	atm_node_id_param_get (orig_node_id, AtmC_Child_Level_Id, &orig_node_child_level_id);
	atm_node_id_param_get (orig_node_id, AtmC_Group_Hierarchy_Info, &orig_node_group_hierarchy_info_ptr);
	atm_node_id_param_get (orig_node_id, AtmC_Hierarchy_Info_Size, &orig_node_hierarchy_info_size);
	atm_node_id_param_get (orig_node_id, AtmC_Atm_Address, &orig_node_atm_address);
	
	atm_node_id_param_set (copy_node_id, AtmC_Current_Level_Id, orig_node_current_level_id);
	atm_node_id_param_set (copy_node_id, AtmC_Child_Level_Id, orig_node_child_level_id);
	atm_node_id_param_set (copy_node_id, AtmC_Hierarchy_Info_Size, orig_node_hierarchy_info_size);
	atm_node_id_param_set (copy_node_id, AtmC_Atm_Address, orig_node_atm_address);
	
	copy_node_id->group_hierarchy_info_ptr = 
			(int*) op_prg_mem_alloc (sizeof (int) * (orig_node_hierarchy_info_size + 1));
		
	for (count = 0; count <= orig_node_hierarchy_info_size; count++)
		atm_node_id_param_set (copy_node_id, AtmC_Group_Hierarchy_Info, orig_node_group_hierarchy_info_ptr [count]);
	
	FOUT;
	}
	
#endif

static void
pnni_tdb_translate_horz_link_ig (PnniT_PTSE_TLV* ptse_tlv_ptr, PnniT_Horz_Link_IG* flooding_ig_ptr, 
	PnniT_Djk_TDB_Record* djk_tdb_record_ptr, PnniT_Translate_Code code)
	{
	Boolean				found = OPC_FALSE;
	int					match_port_id = OPC_INT_UNDEF;
	int					count;
	PnniT_Link_IG*		djk_ig_ptr = OPC_NIL;	
	int					list_size;
	PnniT_Link_Type		link_type = PnniC_Undef_Link;
	char*				match_node_id = OPC_NIL;
	int					match_aggr_token = OPC_INT_UNDEF;

	/** Translates a Horizontal Link IG into a DJK TDB Link IG **/
	FIN (pnni_tdb_translate_horz_link_ig (<args>));
	
	/* Get the size of the number of horizonal	*/
	/* links already present in the TDB			*/
	list_size = op_prg_list_size (djk_tdb_record_ptr->horz_link_info_lptr);
	
	/* Determine the type of horizontal link	*/
	if (djk_tdb_record_ptr->nodal_ig_ptr->vertex_data_ptr->complex_node == OPC_TRUE)
		link_type = PnniC_Lgn_Horz_Link;
	else
		link_type = PnniC_Horz_Link;
	
	if (link_type == PnniC_Horz_Link)
		{
		/* This is a physical level horizontal link	*/
		/* Find the corresponding link record by	*/
		/* matching the local port ID.				*/
		match_port_id = flooding_ig_ptr->local_port_id;
		
		for (count = 0; count < list_size; count++)
			{
			djk_ig_ptr = (PnniT_Link_IG*) op_prg_list_access (djk_tdb_record_ptr->horz_link_info_lptr, count);
			
			if (djk_ig_ptr->edge_data_ptr->local_port_id == match_port_id)
				{
				/* Found a matching record	*/
				found = OPC_TRUE;
				
				break;
				}
			}
		}
	else
		{
		/* This is a logical horizontal link		*/
		/* Find the corresponding link record by	*/
		/* matching the neighbor node ID and the	*/
		/* aggregation token.						*/
		match_node_id = atm_node_id_string_get (flooding_ig_ptr->remote_node_id);
		match_aggr_token = flooding_ig_ptr->aggregation_token;
		
		for (count = 0; count < list_size; count++)
			{
			djk_ig_ptr = (PnniT_Link_IG*) op_prg_list_access (djk_tdb_record_ptr->horz_link_info_lptr, count);
			
			if ((!strcmp (djk_ig_ptr->nbr_node_id_str_ptr, match_node_id)) && 
				(djk_ig_ptr->aggregation_token == match_aggr_token))
				{
				/* Found a matching record	*/
				found = OPC_TRUE;
				
				break;
				}
			}
		
		op_prg_mem_free (match_node_id);
		}

	if (code == PnniC_Translate_PTSE_Add)
		{
		if (found == OPC_FALSE) 
			{
			/* Create a new Link IG if no matching one was found */
			djk_ig_ptr = pnni_tdb_translate_link_ig_create (djk_tdb_record_ptr->horz_link_info_lptr);
			djk_tdb_record_ptr->link_count++;
			}

		/* Update horizontal link IG data */
		if (djk_ig_ptr->nbr_node_id_str_ptr != OPC_NIL)
			{
			op_prg_mem_free (djk_ig_ptr->nbr_node_id_str_ptr);
			}
		
		djk_ig_ptr->nbr_node_id_str_ptr = atm_node_id_string_get (flooding_ig_ptr->remote_node_id);
		
		if (djk_ig_ptr->nbr_pg_id_str_ptr != OPC_NIL)
			{
			op_prg_mem_free (djk_ig_ptr->nbr_pg_id_str_ptr);
			}
		
		djk_ig_ptr->nbr_pg_id_str_ptr = atm_peer_group_id_string_get (ptse_tlv_ptr->orig_node_pg_id);
		djk_ig_ptr->nbr_port_id = flooding_ig_ptr->remote_port_id;
		djk_ig_ptr->nbr_node_atm_address = flooding_ig_ptr->remote_node_id->atm_address;
		djk_ig_ptr->aggregation_token = flooding_ig_ptr->aggregation_token;
		
		/* Clear and reset raig info */
		op_prg_list_free (djk_ig_ptr->outgoing_raig_lptr);
		op_prg_list_elems_copy (flooding_ig_ptr->outgoing_raig_lptr, djk_ig_ptr->outgoing_raig_lptr);
		if (djk_ig_ptr->incoming_raig_lptr != OPC_NIL)
			{
			/* Hlink does not have incoming raig info */
			op_prg_list_free (djk_ig_ptr->incoming_raig_lptr);   
			op_prg_mem_free (djk_ig_ptr->incoming_raig_lptr); 
			djk_ig_ptr->incoming_raig_lptr = OPC_NIL;
			}
		djk_ig_ptr->edge_data_ptr->local_port_id = flooding_ig_ptr->local_port_id;
		djk_ig_ptr->edge_data_ptr->link_condition = PnniC_Link_Condition_Up;
		
		/* Only lowest level nodes (ie complex_node == OPC_FALSE) have PnniC_Horz_Links */
		djk_ig_ptr->edge_data_ptr->link_type = link_type;
		}
	else if (found == OPC_TRUE) /* code == PnniC_Translate_PTSE_Destroy; Check that IG exists */
		{
		djk_ig_ptr->edge_data_ptr->link_condition = PnniC_Link_Condition_Down;
		}
		   
	FOUT;
	}

static void
pnni_tdb_translate_uplink_ig (PnniT_PTSE_TLV* ptse_tlv_ptr, PnniT_Uplink_IG* flooding_ig_ptr, 
	PnniT_Djk_TDB_Record* djk_tdb_record_ptr, PnniT_Translate_Code code)
	{
	Boolean					found = OPC_FALSE;
	int						match_port_id = OPC_INT_UNDEF;
	int						count;
	PnniT_Link_IG*			djk_ig_ptr = OPC_NIL;
	int						list_size;
	PnniT_Link_Type			link_type = PnniC_Undef_Link;
	char*					match_node_id = OPC_NIL;
	int						match_aggr_token = OPC_INT_UNDEF;
	
	/** Translates an Uplink Link IG into a DJK TDB Link IG **/
	FIN (pnni_tdb_translate_uplink_ig (<args>));
	
	/* Get the size of the number of horizonal	*/
	/* links already present in the TDB			*/
	list_size = op_prg_list_size (djk_tdb_record_ptr->uplink_info_lptr);
	
	/* Determine the type of horizontal link	*/
	if (djk_tdb_record_ptr->nodal_ig_ptr->vertex_data_ptr->complex_node == OPC_TRUE)
		link_type = PnniC_Induced_Up_Link;
	else
		link_type = PnniC_Up_Link;
	
	if (link_type == PnniC_Up_Link)
		{
		/* This is a physical level uplink			*/
		/* Find the corresponding link record by	*/
		/* matching the local port ID.				*/
		match_port_id = flooding_ig_ptr->local_port_id;
		
		for (count = 0; count < list_size; count++)
			{
			djk_ig_ptr = (PnniT_Link_IG*) op_prg_list_access (djk_tdb_record_ptr->uplink_info_lptr, count);
			
			if (djk_ig_ptr->edge_data_ptr->local_port_id == match_port_id)
				{
				/* Found a matching record	*/
				found = OPC_TRUE;
				
				break;
				}
			}
		}
	else
		{
		/* This is an induced uplink				*/
		/* Find the corresponding link record by	*/
		/* matching the neighbor node ID and the	*/
		/* aggregation token.						*/
		match_node_id = atm_node_id_string_get (flooding_ig_ptr->remote_upnode_id);
		match_aggr_token = flooding_ig_ptr->aggregation_token;
		
		for (count = 0; count < list_size; count++)
			{
			djk_ig_ptr = (PnniT_Link_IG*) op_prg_list_access (djk_tdb_record_ptr->uplink_info_lptr, count);
			
			if ((!strcmp (djk_ig_ptr->nbr_node_id_str_ptr, match_node_id)) && 
				(djk_ig_ptr->aggregation_token == match_aggr_token))
				{
				/* Found a matching record	*/
				found = OPC_TRUE;
				
				break;
				}
			}
		
		op_prg_mem_free (match_node_id);
		}

	if (code == PnniC_Translate_PTSE_Add)
		{
		if (found == OPC_FALSE) 
			{
			/* Create a new Link IG if no matching one was found */
			djk_ig_ptr = pnni_tdb_translate_link_ig_create (djk_tdb_record_ptr->uplink_info_lptr);
			djk_tdb_record_ptr->link_count++;
			}

		/* Update uplink IG data */
		if (djk_ig_ptr->nbr_node_id_str_ptr != OPC_NIL)
			{
			op_prg_mem_free (djk_ig_ptr->nbr_node_id_str_ptr);
			}
		
		djk_ig_ptr->nbr_node_id_str_ptr = atm_node_id_string_get (flooding_ig_ptr->remote_upnode_id);
		
		if (djk_ig_ptr->nbr_pg_id_str_ptr != OPC_NIL)
			{
			op_prg_mem_free (djk_ig_ptr->nbr_pg_id_str_ptr);
			}
		
		djk_ig_ptr->nbr_pg_id_str_ptr = atm_peer_group_id_string_get (flooding_ig_ptr->common_pg_id);
		
		/* nbr_port_id is unnecessary for an uplink */
		djk_ig_ptr->nbr_node_atm_address = flooding_ig_ptr->remote_upnode_id->atm_address;
		djk_ig_ptr->aggregation_token = flooding_ig_ptr->aggregation_token;
		op_prg_list_elems_copy (flooding_ig_ptr->outgoing_raig_lptr, djk_ig_ptr->outgoing_raig_lptr); 
		op_prg_list_elems_copy (flooding_ig_ptr->uplink_info_attribute->outgoing_raig_lptr, 
				djk_ig_ptr->incoming_raig_lptr); 
		djk_ig_ptr->edge_data_ptr->local_port_id = flooding_ig_ptr->local_port_id;
		djk_ig_ptr->edge_data_ptr->link_condition = PnniC_Link_Condition_Up;
		
		/* PnniC_Induced_Up_Links are originated by complex (ie higher level) nodes */
		djk_ig_ptr->edge_data_ptr->link_type = link_type;
		}
	else if (found == OPC_TRUE) /* code == PnniC_Translate_PTSE_Destroy; Check that IG exists */
		{
		djk_ig_ptr->edge_data_ptr->link_condition = PnniC_Link_Condition_Down;
		}
	
	FOUT;
	}

static PnniT_Djk_TDB_Record*
pnni_tdb_translate_djk_tdb_record_create (PrgT_String_Hash_Table* djk_tdb_record_htable_ptr, char* key_str_ptr)
	{
	PnniT_Djk_TDB_Record*	djk_tdb_record_ptr = OPC_NIL;
	void*					old_record;

	/** Create and initialize a new DJK TDB record **/
	FIN (pnni_tdb_translate_djk_tdb_record_create (djk_tdb_record_htable_ptr, node_id));

	djk_tdb_record_ptr = (PnniT_Djk_TDB_Record*) op_prg_mem_alloc (sizeof (PnniT_Djk_TDB_Record));
	
	/* Allocate and initialize all memory in the nodal_IG structure of the record */
	djk_tdb_record_ptr->nodal_ig_ptr = (PnniT_Djk_Nodal_IG*) op_prg_mem_alloc (sizeof (PnniT_Djk_Nodal_IG));	
	djk_tdb_record_ptr->nodal_ig_ptr->vertex_data_ptr = (PnniT_Vertex_Data*) op_prg_mem_alloc (sizeof (PnniT_Vertex_Data));	
	pnni_tdb_translate_djk_nodal_ig_initialize (djk_tdb_record_ptr->nodal_ig_ptr);
	
	djk_tdb_record_ptr->link_count = 0;
	djk_tdb_record_ptr->horz_link_info_lptr = op_prg_list_create ();
	djk_tdb_record_ptr->uplink_info_lptr = op_prg_list_create();
	djk_tdb_record_ptr->reachability_info_lptr = op_prg_list_create(); /* List of PnniT_End_Station_Address_Maps */
	
	/* Remaining fields in the record are allocated and used by the Dijkstra's package */

	/* Insert the new record into the DJK TDB hash table for the node */
	prg_string_hash_table_item_insert (djk_tdb_record_htable_ptr, key_str_ptr, djk_tdb_record_ptr, &old_record);
	
	FRET (djk_tdb_record_ptr);
	}

static void
pnni_tdb_translate_djk_nodal_ig_initialize (PnniT_Djk_Nodal_IG* nodal_ig_ptr)
	{
	int			count;
	
	/** Initializea a DJK Nodal IG **/
	FIN (pnni_tdb_translate_nodal_ig_initialize ());
	
	nodal_ig_ptr->atm_address = OPC_INT_UNDEF;
	nodal_ig_ptr->vertex_data_ptr->pnni_node_id_str = OPC_NIL;
	nodal_ig_ptr->vertex_data_ptr->pnni_pg_id_str = OPC_NIL;
	nodal_ig_ptr->vertex_data_ptr->node_condition = PnniC_Node_Undef_Condition;
	nodal_ig_ptr->vertex_data_ptr->complex_node = OPC_FALSE;
	
	for (count = 0; count < AMSC_QOS_CLASS_COUNT; count++)
		{
		nodal_ig_ptr->vertex_data_ptr->ra_ig [count] = OPC_NIL;
		}

	FOUT;
	}

static PnniT_Link_IG*
pnni_tdb_translate_link_ig_create (List* ig_lptr)
	{
	PnniT_Link_IG*		link_ig_ptr = OPC_NIL;

	/** Allocates and initializes a DJK Link IG **/
	FIN (pnni_tdb_translate_link_ig_create (ig_lptr));

	link_ig_ptr = (PnniT_Link_IG*) op_prg_mem_alloc (sizeof (PnniT_Link_IG));

	link_ig_ptr->nbr_node_id_str_ptr = OPC_NIL;
	link_ig_ptr->nbr_pg_id_str_ptr = OPC_NIL;
	link_ig_ptr->nbr_port_id = OPC_INT_UNDEF;
	link_ig_ptr->nbr_node_atm_address = OPC_INT_UNDEF;
	link_ig_ptr->edge_data_ptr = (PnniT_Edge_Data*) op_prg_mem_alloc (sizeof (PnniT_Edge_Data));
	link_ig_ptr->aggregation_token = OPC_INT_UNDEF;
	link_ig_ptr->outgoing_raig_lptr = op_prg_list_create();
	link_ig_ptr->incoming_raig_lptr = op_prg_list_create();
	link_ig_ptr->edge_data_ptr->local_port_id = OPC_INT_UNDEF;
	link_ig_ptr->edge_data_ptr->link_condition = PnniC_Link_Undef_Condition;
	link_ig_ptr->edge_data_ptr->link_type = PnniC_Undef_Link;
	
	/* Insert the Link IG into the DJK record link list */
	op_prg_list_insert (ig_lptr, link_ig_ptr, OPC_LISTPOS_TAIL);
	FRET (link_ig_ptr);
	}
	
static PnniT_End_Station_Address_Map*
pnni_tdb_translate_end_station_address_map_create (List* ig_lptr)
	{
	PnniT_End_Station_Address_Map*		map_ptr = OPC_NIL;

	/** Allocates and initializes a new DJK end station address map **/
	FIN (pnni_tdb_translate_end_station_address_map_create (ig_lptr));

	map_ptr = (PnniT_End_Station_Address_Map*) op_prg_mem_alloc (sizeof (PnniT_End_Station_Address_Map));

	map_ptr->nbr_flat_address = OPC_INT_UNDEF;
	map_ptr->atm_port_id = OPC_INT_UNDEF;
	map_ptr->incoming_raig_lptr = op_prg_list_create();
	map_ptr->outgoing_raig_lptr = op_prg_list_create();
	map_ptr->link_condition = PnniC_Link_Undef_Condition;
	map_ptr->ntwk_node_flat_address = OPC_INT_UNDEF;
	map_ptr->reachable_address = OPC_NIL;

	/* Insert the end station address map into the DJK reachability info list */
	op_prg_list_insert (ig_lptr, map_ptr, OPC_LISTPOS_TAIL);
	FRET (map_ptr);
	}

static void
pnni_tdb_translate_error (char* msg, char* msg1)
	{
	/** Print an error message and end the simulation **/
	FIN (pnni_tdb_translate_error (msg, msg1));
	
	op_sim_end ("Error in PNNI Topology Database translation package.", msg, msg1, OPC_NIL);
	
	FOUT;
	}
