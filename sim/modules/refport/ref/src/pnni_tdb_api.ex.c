/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/pnni/pnni_tdb_api.ex.c (36534 bytes, 1111 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* pnni_tdb_api.c */

/****************************************/
/*  	  Copyright (c) 2000-2008		*/
/*      by OPNET Technologies, Inc.     */
/*      (A Delaware Corporation)        */
/*  3400 International Drive,  N.W.     */
/*      Washington, D.C., U.S.A.        */
/*          All Rights Reserved.        */
/****************************************/


/* This package of functions manipulates the Topology Database inside a PNNI node.	*/
/*	These functions should primarily be called by the NBR FSM.						*/


/***** Includes *****/
#include <opnet.h>
#include <ams_interfaces_v2.h>
#include <ams_atm_interfaces_v3.h>
#include <ams_atm_address_support.h>
#include <pnni.h>
#include <pnni_nbr_fsm.h>
#include <pnni_tdb_ptypes.h>
#include <pnni_rte_dtypes.h>


PnniT_Topology_DB*
pnni_tdb_build ()
	{
	PnniT_Topology_DB*		tdb_ptr = OPC_NIL;
	int						max_node = 1000;
	int						max_char = 126;

	/* Create an empty Topology Database. */
	FIN (pnni_node_mgr_tdb_build (refresh_interval));

	tdb_ptr = (PnniT_Topology_DB*) op_prg_mem_alloc (sizeof (PnniT_Topology_DB));
	
	tdb_ptr->node_id_table = prg_string_hash_table_create (max_node, max_char);
	
	/* Initialize the last updated time of the TDB	*/
	tdb_ptr->last_update_time = op_sim_time ();
	
	/* Initialize the statistic handles	*/
	tdb_ptr->tdb_stathandle [PnniC_Tdb_Entry_Add] = 
		op_stat_reg ("PNNI Topology Database.Number of PTSE Additions", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	tdb_ptr->tdb_stathandle [PnniC_Tdb_Entry_Delete] = 
		op_stat_reg ("PNNI Topology Database.Number of PTSE Deletions", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	tdb_ptr->tdb_stathandle [PnniC_Tdb_Any_Update] = 
		op_stat_reg ("PNNI Topology Database.Total Number of Updates", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	tdb_ptr->tdb_stathandle [PnniC_Tdb_Time_Between_Any_Update] = 
		op_stat_reg ("PNNI Topology Database.Time Between Updates (sec)", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	tdb_ptr->tdb_stathandle [PnniC_Tdb_Size] = 
		op_stat_reg ("PNNI Topology Database.Size (number of entries)", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	
	FRET (tdb_ptr);
	}


PnniT_TDB_PTSE*
pnni_tdb_ptse_entry_create (PnniT_PTSE_TLV* ptse_tlv_ptr)
	{
	PnniT_TDB_PTSE*		ptse_tdbe_ptr = OPC_NIL;
	static int			first_time  = OPC_TRUE;
	static Pmohandle	tdb_ptse_pmh;

	/* Create a Topology Database entry structure for the given PTSE. */
	FIN (pnni_tdb_ptse_entry_create (ptse_tlv_ptr));
	
	if (first_time)
		{
		tdb_ptse_pmh = op_prg_pmo_define ("TDB PTSE", sizeof (PnniT_TDB_PTSE), 32);
		first_time = OPC_FALSE;
		}

	if (ptse_tlv_ptr == OPC_NIL)
		FRET (OPC_NIL);

	ptse_tdbe_ptr = (PnniT_TDB_PTSE*) op_prg_pmo_alloc (tdb_ptse_pmh);
	ptse_tdbe_ptr->process_refresh_ptr = OPC_NIL;
	ptse_tdbe_ptr->ptse_prl_count = 0;
	ptse_tdbe_ptr->ptse_pdal_count = 0;
	ptse_tdbe_ptr->delete_ptse = OPC_FALSE;
	ptse_tdbe_ptr->installed_time = OPC_DBL_UNDEF;
	ptse_tdbe_ptr->ptse_tlv_ptr = ptse_tlv_ptr;
	
	FRET (ptse_tdbe_ptr);
	}


void
pnni_tdb_ptse_entry_destroy (PnniT_TDB_PTSE* ptse_tdbe_ptr)
	{
	int			tlv_size;
	
	/* Destroy and deallocate the given Topology Database PTSE entry. */
	FIN (pnni_tdb_ptse_entry_destroy (ptse_tdbe_ptr));

	if (ptse_tdbe_ptr == OPC_NIL)
		FOUT;

	/* Stop the timers.	*/
	pnni_support_ptse_timers_cancel (ptse_tdbe_ptr);
			
	pnni_support_ptse_copy_destroy (ptse_tdbe_ptr->ptse_tlv_ptr, OPC_FALSE, &tlv_size, OPC_FALSE);
	op_prg_mem_free (ptse_tdbe_ptr->process_refresh_ptr);
	op_prg_mem_free (ptse_tdbe_ptr);
	
	FOUT;
	}


Boolean
pnni_tdb_entry_add (PnniT_Topology_DB* tdb_ptr, AtmT_Node_Id* node_id, PnniT_PTSE_TLV* ptse_tlv_ptr)
	{
	PnniT_TDB_PTSE*		ptse_tdbe_ptr = OPC_NIL;
	PnniT_TDB_PTSE*		old_ptse_tdbe_ptr = OPC_NIL;
	PnniT_Djk_TDB*      djk_tdb_ptr = OPC_NIL;
	PnniT_Ptse_Id_DB*	ptse_id_tdbe_ptr = OPC_NIL;
	void*				ignored_ptr = OPC_NIL;
	char				key_str [420];
	char*				key_str1 = OPC_NIL;
	void*				ignore = OPC_NIL;

	/** Create a database entry for the given PTSE and insert it into the topology database.	**/
	/** The TDB needs to set the installed time and schedule call interrupts to schedule the 	**/
	/** PTSE expiry event and the PTSE Refresh event.											**/
	/** If an entry for the given key exists, the old entry will be destroyed.					**/
	FIN (pnni_tdb_entry_add (tdb_ptr, orig_node_id, ptse_tlv_ptr));

	if (tdb_ptr == OPC_NIL || ptse_tlv_ptr == OPC_NIL)
		FRET (OPC_FALSE);

	/* If the node exists in the database, expand its entry,	*/
	/* otherwise, create an entry for this new node. 			*/
	key_str1 = atm_node_id_string_get (ptse_tlv_ptr->orig_node_id);
	ptse_id_tdbe_ptr = (PnniT_Ptse_Id_DB*) prg_string_hash_table_item_get (tdb_ptr->node_id_table, key_str1);
		
	if (ptse_id_tdbe_ptr == OPC_NIL)
		{
		ptse_id_tdbe_ptr = (PnniT_Ptse_Id_DB*) op_prg_mem_alloc (sizeof (PnniT_Ptse_Id_DB));
		ptse_id_tdbe_ptr->ptse_id_table = (PrgT_String_Hash_Table*) prg_string_hash_table_create (10, 10);
		prg_string_hash_table_item_insert (tdb_ptr->node_id_table, key_str1, ptse_id_tdbe_ptr, &ignored_ptr);
		}
	else 
		{
		sprintf (key_str, "%d", ptse_tlv_ptr->ptse_identifier);
		old_ptse_tdbe_ptr = (PnniT_TDB_PTSE*) prg_string_hash_table_item_get (ptse_id_tdbe_ptr->ptse_id_table, key_str);
		if (old_ptse_tdbe_ptr != OPC_NIL)
			{
			/* A PTSE with this identifier does exist	*/
			/* Stop the timers.							*/
			pnni_support_ptse_timers_cancel (old_ptse_tdbe_ptr);
			
			/* Delete the PTSE from the TDB	*/
			/* pnni_support_ptse_copy_destroy (old_ptse_tdbe_ptr->ptse_tlv_ptr, OPC_FALSE, &tlv_size, OPC_FALSE); */
			/* op_prg_mem_free (old_ptse_tdbe_ptr->process_refresh_ptr); */
			/* op_prg_mem_free (old_ptse_tdbe_ptr); */
			pnni_tdb_entry_destroy (tdb_ptr, ptse_tlv_ptr->orig_node_id, ptse_tlv_ptr->ptse_identifier);
			}
		}
	
	op_prg_mem_free (key_str1);
	
	/* Create a TDBEntry for the PTSE.  Then insert the PTSE into the databaase.	*/
	/*	If it already exists, the ptse_tdbe_ptr will catch the old value, and it	*/
	/*	will be deleted. 															*/
	ptse_tdbe_ptr = pnni_tdb_ptse_entry_create (ptse_tlv_ptr);
	if (ptse_tdbe_ptr == OPC_NIL)
		FRET (OPC_FALSE);

	/* Set the timers for the entry and the installed time. */
	ptse_tdbe_ptr->installed_time = op_sim_time ();

	sprintf (key_str, "%d", ptse_tlv_ptr->ptse_identifier);
	prg_string_hash_table_item_insert (ptse_id_tdbe_ptr->ptse_id_table, key_str, ptse_tdbe_ptr, &ignore);
	
	/* Update statistics for this TDB	*/
	op_stat_write (tdb_ptr->tdb_stathandle [PnniC_Tdb_Entry_Add], 1.0);
	op_stat_write (tdb_ptr->tdb_stathandle [PnniC_Tdb_Any_Update], 1.0);
	pnni_tdb_size_write (tdb_ptr);
	pnni_tdb_last_update_time_set (tdb_ptr);

    /* Get the DJK TDB and translate the new PTSE into DJK TDB format */
	djk_tdb_ptr = pnni_gbl_support_djk_tdb_get();
	pnni_tdb_translate_ptse_to_djk_tdb (ptse_tlv_ptr, djk_tdb_ptr, PnniC_Translate_PTSE_Add);
	
	FRET (OPC_TRUE);
	}


void
pnni_tdb_entry_destroy (PnniT_Topology_DB* tdb_ptr, AtmT_Node_Id* node_id, int ptse_id)
	{
	char* 				key_str;
	char				key_str1 [420];
	PnniT_TDB_PTSE*		ptse_tdbe_ptr = OPC_NIL;
	PnniT_Ptse_Id_DB*	ptse_id_tdbe_ptr = OPC_NIL;
	PnniT_Djk_TDB*      djk_tdb_ptr = OPC_NIL;
	void*				tdbe_ptr = OPC_NIL;

	/*  Remove the given entry from the topology database	*/
	/*  and destroy it.										*/
	FIN (pnni_tdb_entry_destroy (tdb_ptr, node_id, ptse_id));

	/* If there is no entry for the node in the TDB, exit. */
	
	key_str = atm_node_id_string_get (node_id);
	
	ptse_id_tdbe_ptr = (PnniT_Ptse_Id_DB*) prg_string_hash_table_item_get (tdb_ptr->node_id_table, key_str);
	op_prg_mem_free (key_str);
	
	if (ptse_id_tdbe_ptr == OPC_NIL)	
		FOUT;


	/* If the PTSE entry does not exist for this node, exit. */
	sprintf (key_str1, "%d", ptse_id);
	ptse_tdbe_ptr = (PnniT_TDB_PTSE*) prg_string_hash_table_item_get (ptse_id_tdbe_ptr->ptse_id_table, key_str1);
	if (ptse_tdbe_ptr == OPC_NIL)
		FOUT;
	
	/* Get the DJK TDB and delete the PTSE's corresponding entry in the DJK TDB */
	djk_tdb_ptr = pnni_gbl_support_djk_tdb_get();
	pnni_tdb_translate_ptse_to_djk_tdb (ptse_tdbe_ptr->ptse_tlv_ptr, djk_tdb_ptr, PnniC_Translate_PTSE_Destroy);

	/* The PTSE exists for this node in the TDB.  	*/
	/* Insert a NIL pointer using the key, then		*/
	/* deallocate the previous entry for the key. 	*/
	prg_string_hash_table_item_insert (ptse_id_tdbe_ptr->ptse_id_table, key_str1, OPC_NIL, &tdbe_ptr);
	ptse_tdbe_ptr = (PnniT_TDB_PTSE*) tdbe_ptr;
	pnni_tdb_ptse_entry_destroy (ptse_tdbe_ptr);
	
	/* Update statistics for this TDB	*/
	op_stat_write (tdb_ptr->tdb_stathandle [PnniC_Tdb_Entry_Delete], 1.0);
	op_stat_write (tdb_ptr->tdb_stathandle [PnniC_Tdb_Any_Update], 1.0);
	pnni_tdb_size_write (tdb_ptr);
	pnni_tdb_last_update_time_set (tdb_ptr);

	FOUT;
	}


List*
pnni_tdb_ptse_node_id_list_get (PnniT_Topology_DB* tdb_ptr, AtmT_Peer_Group_Id* pg_id)
	{
	List*				node_id_lptr = OPC_NIL;
	int					size, ptse_size;
	List*				node_key_lptr = OPC_NIL;
	int					count, num;
	char*				key_str = OPC_NIL;
	char*				key_str1 = OPC_NIL;
	PnniT_Ptse_Id_DB*	ptse_id_tdbe_ptr = OPC_NIL;
	List*				ptse_key_lptr = OPC_NIL;
	PnniT_TDB_PTSE*		ptse_tdbe_ptr = OPC_NIL;

	/** This function returns a list of node ID's	**/
	/** for all nodes that are present in this 		**/
	/** node's TDB for a particular peer group		**/
	FIN (pnni_tdb_ptse_node_id_list_get (tdb_ptr));

	node_key_lptr = prg_string_hash_table_keys_get (tdb_ptr->node_id_table);
	
	size = op_prg_list_size (node_key_lptr);
	node_id_lptr = op_prg_list_create ();
	
	for (count = 0; count < size; count++)
		{
		key_str1 = (char*) op_prg_list_access (node_key_lptr, count);
		ptse_id_tdbe_ptr = (PnniT_Ptse_Id_DB*) prg_string_hash_table_item_get (tdb_ptr->node_id_table, key_str1);
		ptse_key_lptr = prg_string_hash_table_keys_get (ptse_id_tdbe_ptr->ptse_id_table);
		if (ptse_key_lptr != OPC_NIL)
			{
			ptse_size = op_prg_list_size (ptse_key_lptr);
			for (num = 0; num < ptse_size; num++)
				{
				key_str = (char*) op_prg_list_access (ptse_key_lptr, num);
				ptse_tdbe_ptr = (PnniT_TDB_PTSE*) prg_string_hash_table_item_get (ptse_id_tdbe_ptr->ptse_id_table, key_str);
				if (ptse_tdbe_ptr != OPC_NIL)
					{
					op_prg_list_insert (node_id_lptr, ptse_tdbe_ptr->ptse_tlv_ptr->orig_node_id, OPC_LISTPOS_TAIL);
					
					break;
					}
				}
			}
		
		op_prg_list_free (ptse_key_lptr);
		op_prg_mem_free (ptse_key_lptr);
		}
	
	/* Free the hash key lists	*/
	op_prg_list_free (node_key_lptr);
	op_prg_mem_free (node_key_lptr);
		

	FRET (node_id_lptr);
	}


List*
pnni_tdb_node_ptse_list_get (PnniT_Topology_DB* tdb_ptr, AtmT_Node_Id* node_id)
	{
	List*			ptse_entry_lptr = OPC_NIL;
	List*			ptse_key_lptr = OPC_NIL;
	int				num_entries, i;
	char*			key_str = OPC_NIL;
	char*			key_ptr = OPC_NIL;

	PnniT_Ptse_Id_DB*	ptse_id_tdbe_ptr = OPC_NIL;
	PnniT_TDB_PTSE*		ptse_tdbe_ptr = OPC_NIL;
	PnniT_PTSE_TLV*		ptse_tlv_ptr = OPC_NIL;

	/* This function returns a list of PTSE's for a					*/
	/* particular node.												*/
	FIN (pnni_tdb_node_ptse_list_get (tdb_ptr, node_id));

	/* Retrieve all the key from the hash table, then retrieve the entry
	 *	for each key.  Add each entry to the list to be returned. */
	key_str = atm_node_id_string_get (node_id);
	ptse_id_tdbe_ptr = (PnniT_Ptse_Id_DB*) prg_string_hash_table_item_get (tdb_ptr->node_id_table, key_str);
	op_prg_mem_free (key_str);
	
	if (ptse_id_tdbe_ptr == OPC_NIL)
		FRET (OPC_NIL);

	ptse_entry_lptr = op_prg_list_create ();

	ptse_key_lptr = prg_string_hash_table_keys_get (ptse_id_tdbe_ptr->ptse_id_table);
	num_entries = op_prg_list_size (ptse_key_lptr);
	for (i = 0; i < num_entries; i++)
		{
		key_ptr = (char*) op_prg_list_access (ptse_key_lptr, i);
		ptse_tdbe_ptr = (PnniT_TDB_PTSE*) prg_string_hash_table_item_get (ptse_id_tdbe_ptr->ptse_id_table, key_ptr);
		if (ptse_tdbe_ptr != OPC_NIL)
			{
			ptse_tlv_ptr = ptse_tdbe_ptr->ptse_tlv_ptr;
			
			if (ptse_tlv_ptr->ptse_rem_lifetime != EXPIRED_AGE)
				{
				op_prg_list_insert (ptse_entry_lptr, ptse_tlv_ptr, OPC_LISTPOS_TAIL);
				}
			}
		}

	/* Free hash key list */
	op_prg_list_free (ptse_key_lptr);
	op_prg_mem_free (ptse_key_lptr);
	
	FRET (ptse_entry_lptr);
	}


Boolean
pnni_tdb_ptse_exists (PnniT_Topology_DB* tdb_ptr, AtmT_Node_Id* node_id, int ptse_id)
	{
	char				key_str [420];
	char*				key_str1 = OPC_NIL;
	PnniT_TDB_PTSE*		ptse_tdbe_ptr = OPC_NIL;
	PnniT_Ptse_Id_DB*	ptse_id_tdbe_ptr = OPC_NIL;

	/* This function determines whether the particular PTSE exists	*/
	/* in the TDB or not for a particular node.						*/
	FIN (pnni_tdb_ptse_exists (tdb_ptr, node_id, ptse_id));

	/* If there is no entry for the node in the TDB, exit FALSE. */
	key_str1 = atm_node_id_string_get (node_id);
	ptse_id_tdbe_ptr = (PnniT_Ptse_Id_DB*) prg_string_hash_table_item_get (tdb_ptr->node_id_table, key_str1);
	
	op_prg_mem_free (key_str1);
	
	if (ptse_id_tdbe_ptr == OPC_NIL)
		FRET (OPC_FALSE);

	/* If the PTSE entry does not exist for this node, exit FALSE. */
	sprintf (key_str, "%d", ptse_id);
	ptse_tdbe_ptr = (PnniT_TDB_PTSE*) prg_string_hash_table_item_get (ptse_id_tdbe_ptr->ptse_id_table, key_str);
	
	if (ptse_tdbe_ptr == OPC_NIL)
		FRET (OPC_FALSE);

	FRET (OPC_TRUE);
	}


PnniT_TDB_PTSE*
pnni_tdb_entry_get (PnniT_Topology_DB* tdb_ptr, AtmT_Node_Id* node_id, int ptse_id)
	{
	char				key_str [420];
	char*				key_str1 = OPC_NIL;
	PnniT_TDB_PTSE*		ptse_tdbe_ptr = OPC_NIL;
	PnniT_Ptse_Id_DB*	ptse_id_tdbe_ptr = OPC_NIL;

	/* This function returns a specific PTSE in the TLV format 		*/
	/* given the originating node ID and the PTSE ID. The function	*/
	/* returns an OPC_NIL if the required PTSE cannot be found		*/
	FIN (pnni_tdb_entry_get (tdb_ptr, node_id, ptse_id));

	/* If there is no entry for the node in the TDB, exit. */
	key_str1 = atm_node_id_string_get (node_id);
	ptse_id_tdbe_ptr = (PnniT_Ptse_Id_DB*) prg_string_hash_table_item_get (tdb_ptr->node_id_table, key_str1);
	if (ptse_id_tdbe_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	op_prg_mem_free (key_str1);

	/* If the PTSE entry does not exist for this node, exit. */
	sprintf (key_str, "%d", ptse_id);
	ptse_tdbe_ptr = (PnniT_TDB_PTSE*) prg_string_hash_table_item_get (ptse_id_tdbe_ptr->ptse_id_table, key_str);
	if (ptse_tdbe_ptr == OPC_NIL)
		FRET (OPC_NIL);

	FRET (ptse_tdbe_ptr);
	}


PnniT_PTSE_TLV*
pnni_tdb_ptse_get (PnniT_Topology_DB* tdb_ptr, AtmT_Node_Id* node_id, int ptse_id)
	{
	PnniT_TDB_PTSE*		ptse_tdbe_ptr = OPC_NIL;

	/* This function returns a specific PTSE in the TLV format 		*/
	/* given the originating node ID and the PTSE ID. The function	*/
	/* returns an OPC_NIL if the required PTSE cannot be found		*/
	FIN (pnni_tdb_ptse_get (tdb_ptr, node_id, ptse_id));

	/* Get the entry for the desired PTSE.  Then return the TLV* */
	ptse_tdbe_ptr = pnni_tdb_entry_get (tdb_ptr, node_id, ptse_id);
	if (ptse_tdbe_ptr == OPC_NIL)
		{
		FRET (OPC_NIL);
		}
	else
		{
		FRET (ptse_tdbe_ptr->ptse_tlv_ptr);
		}
	}


Boolean
pnni_tdb_ptse_exists_from_type (PnniT_Topology_DB* tdb_ptr, AtmT_Node_Id* node_id, PnniC_PTSE_Type type)
	{
	Boolean			result = OPC_FALSE;
	List*			ptse_key_lptr;
	int				num_entries, i;
	char*			key_str;
	char*			key_ptr;

	PnniT_Ptse_Id_DB*	ptse_id_tdbe_ptr = OPC_NIL;
	PnniT_TDB_PTSE*		ptse_tdbe_ptr = OPC_NIL;

	/* This function checks if the PTSE exists in the TDB given the	*/
	/* node ID and PTSE Type										*/
	FIN (pnni_tdb_ptse_exists_from_type (tdb_ptr, node_id, type));

	/* Retrieve the hash table of PTSEs from using the node id.
	 *	Then examine each PTSE until the proper type is found. */
	key_str = atm_node_id_string_get (node_id);
	ptse_id_tdbe_ptr = (PnniT_Ptse_Id_DB*) prg_string_hash_table_item_get (tdb_ptr->node_id_table, key_str);
	if (ptse_id_tdbe_ptr == OPC_NIL)
		FRET (OPC_FALSE);
	
	op_prg_mem_free (key_str);

	ptse_key_lptr = prg_string_hash_table_keys_get (ptse_id_tdbe_ptr->ptse_id_table);
	num_entries = op_prg_list_size (ptse_key_lptr);
	for (i = 0; i < num_entries; i++)
		{
		key_ptr = (char*) op_prg_list_access (ptse_key_lptr, i);
		ptse_tdbe_ptr = (PnniT_TDB_PTSE*) prg_string_hash_table_item_get (ptse_id_tdbe_ptr->ptse_id_table, key_ptr);
		if ((ptse_tdbe_ptr != OPC_NIL) && (ptse_tdbe_ptr->ptse_tlv_ptr->ptse_rem_lifetime != EXPIRED_AGE))
			{
			if (ptse_tdbe_ptr->ptse_tlv_ptr->ptse_type == type)
				{
				result = OPC_TRUE;
				break;
				}
			}
		}
	
	/* Free hash key list */
	op_prg_list_free (ptse_key_lptr);
	op_prg_mem_free (ptse_key_lptr);
	
	FRET (result);
	}


List*
pnni_tdb_ptse_list_get (PnniT_Topology_DB* tdb_ptr, AtmT_Node_Id* node_id, PnniC_PTSE_Type type)
	{
	List*			ptse_entry_lptr;
	List*			ptse_key_lptr;
	int				num_entries, i;
	char*			key_str;
	char*			key_ptr;

	PnniT_Ptse_Id_DB*	ptse_id_tdbe_ptr = OPC_NIL;
	PnniT_TDB_PTSE*		ptse_tdbe_ptr = OPC_NIL;

	/* Gets the list of available PTSE's of a specified type from	*/
	/* a specified node.											*/
	FIN (pnni_tdb_ptse_list_get (tdb_ptr, node_id, type));

	key_str = atm_node_id_string_get (node_id);
	ptse_id_tdbe_ptr = (PnniT_Ptse_Id_DB*) prg_string_hash_table_item_get (tdb_ptr->node_id_table, key_str);
	if (ptse_id_tdbe_ptr == OPC_NIL)
		FRET (OPC_NIL);
	
	op_prg_mem_free (key_str);

	ptse_entry_lptr = op_prg_list_create ();

	ptse_key_lptr = prg_string_hash_table_keys_get (ptse_id_tdbe_ptr->ptse_id_table);
	num_entries = op_prg_list_size (ptse_key_lptr);
	for (i = 0; i < num_entries; i++)
		{
		key_ptr = (char*) op_prg_list_access (ptse_key_lptr, i);
		ptse_tdbe_ptr = (PnniT_TDB_PTSE*) prg_string_hash_table_item_get (ptse_id_tdbe_ptr->ptse_id_table, key_ptr);
		if ((ptse_tdbe_ptr != OPC_NIL) && (ptse_tdbe_ptr->ptse_tlv_ptr->ptse_rem_lifetime != EXPIRED_AGE))
			{
			if (ptse_tdbe_ptr->ptse_tlv_ptr->ptse_type == type)
				{
				op_prg_list_insert (ptse_entry_lptr, ptse_tdbe_ptr->ptse_tlv_ptr, OPC_LISTPOS_TAIL);
				}
			}
		}

	/* Free hash key list */
	op_prg_list_free (ptse_key_lptr);
	op_prg_mem_free (ptse_key_lptr);
	
	FRET (ptse_entry_lptr);
	}


List*
pnni_tdb_ptse_list_from_type (PnniT_Topology_DB* tdb_ptr, AtmT_Peer_Group_Id* peer_group_id, PnniC_PTSE_Type type)
	{
	List*				ptse_entry_lptr = OPC_NIL;
	List*				ptse_key_lptr = OPC_NIL;
	List*				node_key_lptr = OPC_NIL;
	int					num_nodes, num_entries, i, j;
	char*				key_ptr;
	PnniT_Ptse_Id_DB*	ptse_id_tdbe_ptr = OPC_NIL;
	PnniT_TDB_PTSE*		ptse_tdbe_ptr = OPC_NIL;

	/** Gets a list of all PTSE's of a certain type in the TDB from	**/
	/** all nodes in a peer group									**/
	FIN (pnni_tdb_ptse_list_from_type (tdb_ptr, peer_group_id, type));

	/* Retrieve all the keys from the TDB, then retrieve the node 	*/
	/* entry for each key.  For each node entry, retrieve all the 	*/
	/* keys for the PTSEs. For each PTSE, examine the type.  If the */
	/* type matches the given type, insert the entry into the list  */
	/* to be returned.											   	*/
	ptse_entry_lptr = op_prg_list_create ();

	node_key_lptr = prg_string_hash_table_keys_get (tdb_ptr->node_id_table);
	num_nodes = op_prg_list_size (node_key_lptr);
	for (i = 0; i < num_nodes; i++)
		{
		key_ptr = (char*) op_prg_list_access (node_key_lptr, i);
		ptse_id_tdbe_ptr = (PnniT_Ptse_Id_DB*) prg_string_hash_table_item_get (tdb_ptr->node_id_table, key_ptr);

		ptse_key_lptr = prg_string_hash_table_keys_get (ptse_id_tdbe_ptr->ptse_id_table);
		num_entries = op_prg_list_size (ptse_key_lptr);
		for (j = 0; j < num_entries; j++)
			{
			key_ptr = (char*) op_prg_list_access (ptse_key_lptr, j);
			ptse_tdbe_ptr = (PnniT_TDB_PTSE*) prg_string_hash_table_item_get (ptse_id_tdbe_ptr->ptse_id_table, key_ptr);
			if ((ptse_tdbe_ptr != OPC_NIL) && (ptse_tdbe_ptr->ptse_tlv_ptr->ptse_rem_lifetime != EXPIRED_AGE))
				{
				if (ptse_tdbe_ptr->ptse_tlv_ptr->ptse_type == type)
					{
					if (atm_peer_group_id_equality_check (ptse_tdbe_ptr->ptse_tlv_ptr->orig_node_pg_id, peer_group_id) == OPC_TRUE)
						{
						op_prg_list_insert (ptse_entry_lptr, ptse_tdbe_ptr->ptse_tlv_ptr, OPC_LISTPOS_TAIL);
						}
					}
				}
			}
		/* Free hash key list */
		op_prg_list_free (ptse_key_lptr);
		op_prg_mem_free (ptse_key_lptr);
		}

	/* Free hash key list */
	op_prg_list_free (node_key_lptr);
	op_prg_mem_free (node_key_lptr);
	
	FRET (ptse_entry_lptr);
	}


List*
pnni_tdb_all_ptse_get_from_type (PnniT_Topology_DB* tdb_ptr, PnniC_PTSE_Type type)
	{
	List*				ptse_entry_lptr = OPC_NIL;
	List*				ptse_key_lptr = OPC_NIL;
	List*				node_key_lptr = OPC_NIL;
	int					num_nodes, num_entries, i, j;
	char*				key_ptr;
	PnniT_Ptse_Id_DB*	ptse_id_tdbe_ptr = OPC_NIL;
	PnniT_TDB_PTSE*		ptse_tdbe_ptr = OPC_NIL;
	
	/** This function retrives all PTSE's of a certain	**/
	/** type from the TDB and returns them in a list.	**/
	FIN (pnni_tdb_all_ptse_get_from_type (tdb_ptr, type));
	
	ptse_entry_lptr = op_prg_list_create ();

	node_key_lptr = prg_string_hash_table_keys_get (tdb_ptr->node_id_table);
	num_nodes = op_prg_list_size (node_key_lptr);
	for (i = 0; i < num_nodes; i++)
		{
		key_ptr = (char*) op_prg_list_access (node_key_lptr, i);
		ptse_id_tdbe_ptr = (PnniT_Ptse_Id_DB*) prg_string_hash_table_item_get (tdb_ptr->node_id_table, key_ptr);

		ptse_key_lptr = prg_string_hash_table_keys_get (ptse_id_tdbe_ptr->ptse_id_table);
		num_entries = op_prg_list_size (ptse_key_lptr);
		for (j = 0; j < num_entries; j++)
			{
			key_ptr = (char*) op_prg_list_access (ptse_key_lptr, j);
			ptse_tdbe_ptr = (PnniT_TDB_PTSE*) prg_string_hash_table_item_get (ptse_id_tdbe_ptr->ptse_id_table, key_ptr);
			if ((ptse_tdbe_ptr != OPC_NIL) && (ptse_tdbe_ptr->ptse_tlv_ptr->ptse_rem_lifetime != EXPIRED_AGE))
				{
				if (ptse_tdbe_ptr->ptse_tlv_ptr->ptse_type == type)
					{
					op_prg_list_insert (ptse_entry_lptr, ptse_tdbe_ptr->ptse_tlv_ptr, OPC_LISTPOS_TAIL);
					}
				}
			}
		
		op_prg_list_free (ptse_key_lptr);
		op_prg_mem_free (ptse_key_lptr);
		}

	op_prg_list_free (node_key_lptr);
	op_prg_mem_free (node_key_lptr);
	
	FRET (ptse_entry_lptr);
	}


int
pnni_tdb_num_ptse_get (PnniT_Topology_DB* tdb_ptr)
	{
	List*				node_key_lptr = OPC_NIL;
	List*				ptse_key_lptr = OPC_NIL;
	int					num_nodes, num_entries, i, j;
	int					count = 0;
	char*				key_ptr;
	PnniT_Ptse_Id_DB*	ptse_id_tdbe_ptr = OPC_NIL;
	PnniT_TDB_PTSE*		ptse_tdbe_ptr = OPC_NIL;
	
	/** This function retrives all PTSE's of a certain	**/
	/** type from the TDB and returns them in a list.	**/
	FIN (pnni_tdb_all_ptse_get_from_type (tdb_ptr, type));
	
	node_key_lptr = prg_string_hash_table_keys_get (tdb_ptr->node_id_table);
	num_nodes = op_prg_list_size (node_key_lptr);
	for (i = 0; i < num_nodes; i++)
		{
		key_ptr = (char*) op_prg_list_access (node_key_lptr, i);
		ptse_id_tdbe_ptr = (PnniT_Ptse_Id_DB*) prg_string_hash_table_item_get (tdb_ptr->node_id_table, key_ptr);

		ptse_key_lptr = prg_string_hash_table_keys_get (ptse_id_tdbe_ptr->ptse_id_table);
		num_entries = op_prg_list_size (ptse_key_lptr);
		for (j = 0; j < num_entries; j++)
			{
			key_ptr = (char*) op_prg_list_access (ptse_key_lptr, j);
			ptse_tdbe_ptr = (PnniT_TDB_PTSE*) prg_string_hash_table_item_get (ptse_id_tdbe_ptr->ptse_id_table, key_ptr);
			if (ptse_tdbe_ptr != OPC_NIL)
				{
				count++;
				}
			}

		op_prg_list_free (ptse_key_lptr);
		op_prg_mem_free (ptse_key_lptr);
		}
		
	op_prg_list_free (node_key_lptr);
	op_prg_mem_free (node_key_lptr);
	
	FRET (count);
	}


void
pnni_tdb_ptse_flag_set (PnniT_Topology_DB* tdb_ptr, PnniT_PTSE_TLV* tlv_ptr)
	{
	PnniT_TDB_PTSE*		ptse_tdbe_ptr = OPC_NIL;

	/* Sets the flag to delete a PTSE from the TDB	*/
	FIN (pnni_tdb_ptse_flag_set (tdb_ptr, tlv_ptr));

	/* Retrieve the entry from the TDB, then set the flag. */
	ptse_tdbe_ptr = pnni_tdb_entry_get (tdb_ptr, tlv_ptr->orig_node_id, tlv_ptr->ptse_identifier);
	if (ptse_tdbe_ptr != OPC_NIL)
		{
		ptse_tdbe_ptr->delete_ptse = OPC_TRUE;
		}

	FOUT;
	}


Boolean
pnni_tdb_ptse_flag_get (PnniT_Topology_DB* tdb_ptr, PnniT_PTSE_TLV* tlv_ptr)
	{
	PnniT_TDB_PTSE*		ptse_tdbe_ptr = OPC_NIL;

	/* Get the flag to delete a PTSE from the TDB			*/
	/* If the entry does not exist, FALSE will be returned.	*/
	FIN (pnni_tdb_ptse_flag_get (tdb_ptr, tlv_ptr));

	/* Retrieve the entry from the TDB, then return the flag. */
	ptse_tdbe_ptr = pnni_tdb_entry_get (tdb_ptr, tlv_ptr->orig_node_id, tlv_ptr->ptse_identifier);
	if (ptse_tdbe_ptr == OPC_NIL)
		{
		FRET (OPC_FALSE);
		}
	else
		{
		FRET (ptse_tdbe_ptr->delete_ptse);
		}
	}


int
pnni_tdb_prl_count_get (PnniT_Topology_DB* tdb_ptr, PnniT_PTSE_TLV* tlv_ptr)
	{
	PnniT_TDB_PTSE*		ptse_tdbe_ptr = OPC_NIL;

	/* Returns the count of the number of PRL's that this PTSE exists in	*/
	/* If the entry does not exist, ZERO will be returned.					*/
	FIN (pnni_tdb_prl_count_get (tdb_ptr, tlv_ptr));

	/* Retrieve the entry from the TDB, then return the PRL count. */
	ptse_tdbe_ptr = pnni_tdb_entry_get (tdb_ptr, tlv_ptr->orig_node_id, tlv_ptr->ptse_identifier);
	if (ptse_tdbe_ptr == OPC_NIL)
		{
		FRET (0);
		}
	else
		{
		FRET (ptse_tdbe_ptr->ptse_prl_count);
		}
	}


void
pnni_tdb_prl_count_set (PnniT_Topology_DB* tdb_ptr, PnniT_PTSE_TLV* tlv_ptr, Boolean increment)
	{
	PnniT_TDB_PTSE*		ptse_tdbe_ptr = OPC_NIL;

	/* This function either increments or decrements the PRL count based on	*/
	/* the input flag "increment". If the flag is true, the count is 		*/
	/* incremented, else decremented										*/
	FIN (pnni_tdb_prl_count_set (tdb_ptr, tlv_ptr, increment));

	/* Retrieve the entry from the TDB, then adjust the PRL count. */
	ptse_tdbe_ptr = pnni_tdb_entry_get (tdb_ptr, tlv_ptr->orig_node_id, tlv_ptr->ptse_identifier);
	if (ptse_tdbe_ptr == OPC_NIL)
		FOUT;

	if (increment == OPC_TRUE)
		{
		ptse_tdbe_ptr->ptse_prl_count++;
		}
	else
		{
		ptse_tdbe_ptr->ptse_prl_count--;
		}

	FOUT;
	}


int
pnni_tdb_pdal_count_get (PnniT_Topology_DB* tdb_ptr, PnniT_PTSE_TLV* tlv_ptr)
	{
	PnniT_TDB_PTSE*		ptse_tdbe_ptr = OPC_NIL;

	/* Returns the count of the number of PDAL's that this PTSE exists in	*/
	/* If the entry does not exist, ZERO will be returned.					*/
	FIN (pnni_tdb_pdal_count_get (tdb_ptr, tlv_ptr));

	/* Retrieve the entry from the TDB, then return the PRL count. */
	ptse_tdbe_ptr = pnni_tdb_entry_get (tdb_ptr, tlv_ptr->orig_node_id, tlv_ptr->ptse_identifier);
	if (ptse_tdbe_ptr == OPC_NIL)
		{
		FRET (0);
		}
	else
		{
		FRET (ptse_tdbe_ptr->ptse_pdal_count);
		}
	}


void
pnni_tdb_pdal_count_set (PnniT_Topology_DB* tdb_ptr, PnniT_PTSE_TLV* tlv_ptr, Boolean increment)
	{
	PnniT_TDB_PTSE*		ptse_tdbe_ptr = OPC_NIL;

	/* This function either increments or decrements the PDAL count based on	*/
	/* the input flag "increment". If the flag is true, the count is 			*/
	/* incremented, else decremented											*/
	FIN (pnni_tdb_pdal_count_set (tdb_ptr, tlv_ptr, increment));

	/* Retrieve the entry from the TDB, then adjust the PRL count. */
	ptse_tdbe_ptr = pnni_tdb_entry_get (tdb_ptr, tlv_ptr->orig_node_id, tlv_ptr->ptse_identifier);
	if (ptse_tdbe_ptr == OPC_NIL)
		FOUT;

	if (increment == OPC_TRUE)
		{
		ptse_tdbe_ptr->ptse_pdal_count++;
		}
	else
		{
		ptse_tdbe_ptr->ptse_pdal_count--;
		}

	FOUT;
	}


double
pnni_tdb_installed_time_get (PnniT_Topology_DB* tdb_ptr, PnniT_PTSE_TLV* tlv_ptr)
	{
	PnniT_TDB_PTSE*		ptse_tdbe_ptr = OPC_NIL;

	/* This function returs the installed time associated with a PTSE when	*/
	/* it was installed in the topology database.							*/
	/* If the entry does not exist, ZERO will be returned.					*/
	FIN (pnni_tdb_installed_time_get (tdb_ptr, tlv_ptr));

	/* Retrieve the entry from the TDB, then return the install time. */
	ptse_tdbe_ptr = pnni_tdb_entry_get (tdb_ptr, tlv_ptr->orig_node_id, tlv_ptr->ptse_identifier);
	if (ptse_tdbe_ptr == OPC_NIL)
		{
		FRET (0.0);
		}
	else
		{
		FRET (ptse_tdbe_ptr->installed_time);
		}
	}


void
pnni_tdb_ptse_refresh_handle_set (PnniT_Topology_DB* tdb_ptr, PnniT_PTSE_TLV* tlv_ptr, Evhandle refresh_handle)
	{
	PnniT_TDB_PTSE*		ptse_tdbe_ptr 	= OPC_NIL;
	PnniT_Process_PTSE*	pro_ptse_ptr;	
	int					tlv_size;

	/* Set the refresh event handle in the TDB associating it with a PTSE	*/
	/* using the structure PnniT_TDB_PTSE.									*/
	FIN (pnni_tdb_ptse_refresh_handle_set (tdb_ptr, refresh_handle));

	/* Retrieve the entry from the TDB. */
	ptse_tdbe_ptr = pnni_tdb_entry_get (tdb_ptr, tlv_ptr->orig_node_id, tlv_ptr->ptse_identifier);
	if (ptse_tdbe_ptr == OPC_NIL)
		{
		FOUT;
		}

	/* Update the refresh handle, cancelling any existing event. */
	if ((op_ev_valid (ptse_tdbe_ptr->ptse_refresh_handle)) && (op_ev_pending (ptse_tdbe_ptr->ptse_refresh_handle)))
		{
		op_ev_cancel (ptse_tdbe_ptr->ptse_refresh_handle);
		pro_ptse_ptr = (PnniT_Process_PTSE *) ptse_tdbe_ptr->refresh_ev_state_ptr;
		pnni_support_ptse_copy_destroy (pro_ptse_ptr->ptse_tlv_ptr, OPC_FALSE, &tlv_size, OPC_FALSE);
		op_prg_mem_free (pro_ptse_ptr);
		ptse_tdbe_ptr->refresh_ev_state_ptr = OPC_NIL;
		}
	
	ptse_tdbe_ptr->ptse_refresh_handle = refresh_handle;
	
	/* The TDB object contains an event state that is freed if the event is cancelled.	*/
	/* This event state must contain whatever memory is passed to the schedule_call fn.	*/
	/* Since the timers_cancel function assumes an event state of a specific type, we	*/
	/* store the event state for this event also in that type.							*/
	pro_ptse_ptr = (PnniT_Process_PTSE*) op_prg_mem_alloc (sizeof (PnniT_Process_PTSE));
	
	/* This code assumes that the input tlv_ptr has been passed to the schedule_call 	*/
	/* function prior to the call to this function.										*/		
	/* Note that the prohandle field in pro_ptse_ptr is NOT set. It is not required		*/
	/* because this event handle corresponds to an op_intrpt_schedule_call () which		*/
	/* will directly invoke the function.												*/
	pro_ptse_ptr->ptse_tlv_ptr = tlv_ptr;
	ptse_tdbe_ptr->refresh_ev_state_ptr = (void *) pro_ptse_ptr;

	FOUT;
	}


List*
pnni_tdb_ptse_find_to_delete (PnniT_Topology_DB* tdb_ptr, AtmT_Node_Id* orig_node_id)
	{
	List*			ptse_entry_lptr;
	List*			ptse_key_lptr;
	List*			node_key_lptr;
	int				num_nodes, num_entries, i, j;
	char*			key_ptr;

	PnniT_Ptse_Id_DB*	ptse_id_tdbe_ptr = OPC_NIL;
	PnniT_TDB_PTSE*		ptse_tdbe_ptr = OPC_NIL;

	/* Find the list of PTSE's to be deleted based on the delete flag in	*/
	/* each PTSE and return the list. The number in the list should			*/
	/* correspond to the number in the variable num_ptse_delete in the		*/
	/* parent to child memory.												*/
	FIN (pnni_tdb_ptse_find_to_delete (tdb_ptr, orig_node_id));

	ptse_entry_lptr = op_prg_list_create ();

	node_key_lptr = prg_string_hash_table_keys_get (tdb_ptr->node_id_table);
	num_nodes = op_prg_list_size (node_key_lptr);
	for (i = 0; i < num_nodes; i++)
		{
		key_ptr = (char*) op_prg_list_access (node_key_lptr, i);
		ptse_id_tdbe_ptr = (PnniT_Ptse_Id_DB*) prg_string_hash_table_item_get (tdb_ptr->node_id_table, key_ptr);

		ptse_key_lptr = prg_string_hash_table_keys_get (ptse_id_tdbe_ptr->ptse_id_table);
		num_entries = op_prg_list_size (ptse_key_lptr);
		for (j = 0; j < num_entries; j++)
			{
			key_ptr = (char*) op_prg_list_access (ptse_key_lptr, j);
			ptse_tdbe_ptr = (PnniT_TDB_PTSE*) prg_string_hash_table_item_get (ptse_id_tdbe_ptr->ptse_id_table, key_ptr);
			if (ptse_tdbe_ptr != OPC_NIL)
				{
				if (ptse_tdbe_ptr->delete_ptse == OPC_TRUE)
					{
					op_prg_list_insert (ptse_entry_lptr, ptse_tdbe_ptr->ptse_tlv_ptr, OPC_LISTPOS_TAIL);
					}
				}
			}
		
		op_prg_list_free (ptse_key_lptr);
		op_prg_mem_free (ptse_key_lptr);
		}

	op_prg_list_free (node_key_lptr);
	op_prg_mem_free (node_key_lptr);
	
	FRET (ptse_entry_lptr);
	}


void
pnni_tdb_destroy (PnniT_Topology_DB* tdb_ptr)
	{
	List*				node_id_keys_lptr = OPC_NIL;
	int					count, node_size;
	char*				node_id_str = OPC_NIL;
	PnniT_Ptse_Id_DB*	ptse_id_tdbe_ptr = OPC_NIL;
	
	/** This function destroys the topology database	**/
	FIN (pnni_tdb_destroy (tdb_ptr));
	
	node_id_keys_lptr = prg_string_hash_table_keys_get (tdb_ptr->node_id_table);
	node_size = op_prg_list_size (node_id_keys_lptr);
	for (count = 0; count < node_size; count++)
		{
		/* Destroy the hash table which contains each nodes's PTSE's	*/
		node_id_str = (char*) op_prg_list_access (node_id_keys_lptr, count);
		ptse_id_tdbe_ptr = (PnniT_Ptse_Id_DB*) prg_string_hash_table_item_get (tdb_ptr->node_id_table, node_id_str);
		prg_string_hash_table_free_proc (ptse_id_tdbe_ptr->ptse_id_table, pnni_tdb_htable_entry_destroy);
		}
	
	/* Destroy the hash table which contains the various node's	*/
	prg_string_hash_table_free_proc (tdb_ptr->node_id_table, op_prg_mem_free);
	op_prg_mem_free (tdb_ptr);

	op_prg_list_free (node_id_keys_lptr);
	op_prg_mem_free (node_id_keys_lptr);
	
	FOUT;
	}


void
pnni_tdb_htable_entry_destroy (void* htable_entry_ptr)
	{
	PnniT_TDB_PTSE*		ptse_tdbe_ptr = OPC_NIL;
	
	/** This function destroys an entry in the hash table	**/
	FIN (pnni_tdb_htable_entry_destroy (htable_entry_ptr));
	
	ptse_tdbe_ptr = (PnniT_TDB_PTSE*) htable_entry_ptr;
	
	pnni_tdb_ptse_entry_destroy (ptse_tdbe_ptr);
	
	FOUT;
	}


void
pnni_tdb_print (PnniT_Topology_DB* tdb_ptr)
	{
	List*						ptse_entry_lptr;
	List*						ptse_key_lptr;
	List*						node_key_lptr;
	int							num_nodes, num_entries, i, j;
	char*						key_ptr;
	PrgT_String_Hash_Table*		node_name_table = OPC_NIL;
	PnniT_Ptse_Id_DB*			ptse_id_tdbe_ptr = OPC_NIL;
	PnniT_TDB_PTSE*				ptse_tdbe_ptr = OPC_NIL;
	char*						node_id_str = OPC_NIL;
	Boolean						draw_line = OPC_FALSE;

	/* This function prints the contents of the TDB */
	FIN (pnni_tdb_print (tdb_ptr));

	printf ("\n\n");
	printf ("====================================================================================================\n");
	printf ("-                                    TOPOLOGY DATABASE                                             -\n");
	printf ("====================================================================================================\n");
	printf ("Node ID        Node Name                    PTSE Type                      PTSE ID    Installed Time\n");
	printf ("=======        =========                    =========                      =======    ==============\n");

	/* Retrieve all the keys from the TDB, then retrieve the node entry			*/
	/*	for each key.  For each node entry, retrieve all the keys for the PTSEs	*/
	/*	For each PTSE, print PTSE info, and for the first PTSE of the node,		*/
	/*	print nodal information.												*/
	ptse_entry_lptr = op_prg_list_create ();
	
	/* Get the node name table	*/
	node_name_table = pnni_gbl_support_node_names_table_get();

	node_key_lptr = prg_string_hash_table_keys_get (tdb_ptr->node_id_table);
	num_nodes = op_prg_list_size (node_key_lptr);
	for (i = 0; i < num_nodes; i++)
		{
		draw_line = OPC_FALSE;
		key_ptr = (char*) op_prg_list_access (node_key_lptr, i);
		ptse_id_tdbe_ptr = (PnniT_Ptse_Id_DB*) prg_string_hash_table_item_get (tdb_ptr->node_id_table, key_ptr);

		ptse_key_lptr = prg_string_hash_table_keys_get (ptse_id_tdbe_ptr->ptse_id_table);
		num_entries = op_prg_list_size (ptse_key_lptr);
		for (j = 0; j < num_entries; j++)
			{
			key_ptr = (char*) op_prg_list_access (ptse_key_lptr, j);
			ptse_tdbe_ptr = (PnniT_TDB_PTSE*) prg_string_hash_table_item_get (ptse_id_tdbe_ptr->ptse_id_table, key_ptr);
			
			if ((ptse_tdbe_ptr != OPC_NIL) && (ptse_tdbe_ptr->ptse_tlv_ptr->ptse_rem_lifetime != EXPIRED_AGE))
				{
				node_id_str = atm_node_id_string_get (ptse_tdbe_ptr->ptse_tlv_ptr->orig_node_id);
				printf ("%-15s", node_id_str);
				printf ("%-29s", (char*) prg_string_hash_table_item_get (node_name_table, node_id_str));
				printf ("%-31s", pnni_support_ptse_type_get (ptse_tdbe_ptr->ptse_tlv_ptr->ptse_type));
				printf ("%-11d", ptse_tdbe_ptr->ptse_tlv_ptr->ptse_identifier);
				printf ("%-7.4f\n", ptse_tdbe_ptr->installed_time);
				draw_line = OPC_TRUE;
				}
			}
		
		if (draw_line == OPC_TRUE)
			{
			printf ("------------------------------------------------------------------------------------------------\n");
			}
		
		op_prg_list_free (ptse_key_lptr);
		op_prg_mem_free (ptse_key_lptr);
		}
	
	op_prg_list_free (node_key_lptr);
	op_prg_mem_free (node_key_lptr);

	FOUT;
	}


void
pnni_tdb_size_write (PnniT_Topology_DB* tdb_ptr)
	{
	int			size;
	
	/** Writes the statistic of the	**/
	/** topology database size		**/
	FIN (pnni_tdb_size_write (tdb_ptr));
	
	size = pnni_tdb_num_ptse_get (tdb_ptr);
	
	op_stat_write (tdb_ptr->tdb_stathandle [PnniC_Tdb_Size], (double) size);
	
	FOUT;
	}

void
pnni_tdb_last_update_time_set (PnniT_Topology_DB* tdb_ptr)
	{
	double		current_time;
	
	/** Updates the time at which the topology	**/
	/** database got last updated.				**/
	FIN (pnni_tdb_last_update_time_set (tdb_ptr));
	
	current_time = op_sim_time ();
	op_stat_write (tdb_ptr->tdb_stathandle [PnniC_Tdb_Time_Between_Any_Update], current_time - tdb_ptr->last_update_time);
	tdb_ptr->last_update_time = current_time;
	
	FOUT;
	}
