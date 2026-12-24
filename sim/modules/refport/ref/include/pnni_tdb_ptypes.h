/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/pnni_tdb_ptypes.h (12479 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of the ATM family's support tier (sim/tools/opnet/census/atm_closure.py).
 */
/* pnni_tdb_ptypes.h */

/****************************************/
/*  	  Copyright (c) 2000-2008		*/
/*      by OPNET Technologies, Inc.     */
/*      (A Delaware Corporation)        */
/*  3400 International Drive,  N.W.     */
/*      Washington, D.C., U.S.A.        */
/*          All Rights Reserved.        */
/****************************************/

#ifndef _PNNI_TDB_PTYPES_H
#define _PNNI_TDB_PTYPES_H

#include "pnni_nbr_fsm.h"
#include <pnni_rte_dtypes.h>

#if defined (__cplusplus)
extern "C" {
#endif

		/*********  Procedure Declarations ***********/
		/**											**/
		/** Includes function prototypes for the	**/
		/** following external files.				**/
		/**		1. pnni_tdb_api.ex.c				**/
		/**		2. pnni_support.ex.c				**/
		/**		3. pnni_gbl_support.ex.x			**/
		/** 	4. pnni_tdb_translate.ex.c			**/
		/**											**/
		/*********************************************/

/*********************************************/
/* FUNCTION PROTOTYPES FOR PNNI_TDB_API.EX.C */
/*********************************************/
/*	The Topology Database is a two layer set of hash tables.  The first is a table of	*/ 
/*	Node IDs.  Fore each Node ID there is a hash table.  This second layer is a table	*/
/*	of PTSE IDs.  The PTSE IDs resolve to the TDB PTSE entries.							*/

/* Build the initial hash table topology database */
PnniT_Topology_DB*			pnni_tdb_build (void);

/* Allocate and set a Topology Database entry structure for the given PTSE. */
PnniT_TDB_PTSE*				pnni_tdb_ptse_entry_create (PnniT_PTSE_TLV* ptse_tlv_ptr);

/* Destroy and deallocate the given Topology Database PTSE entry. */
void						pnni_tdb_ptse_entry_destroy (PnniT_TDB_PTSE* ptse_tdbe_ptr);

/* Create a database entry for the given PTSE and insert it into the topology database.	*/
/* The TDB needs to set the installed time and schedule call interrupts to schedule the */
/* PTSE expiry event and the PTSE Refresh event											*/
Boolean						pnni_tdb_entry_add (PnniT_Topology_DB* tdb_ptr, AtmT_Node_Id* node_id, PnniT_PTSE_TLV* ptse_tlv_ptr);

/*  Remove the given entry from the topology database and destroy it	*/
void						pnni_tdb_entry_destroy (PnniT_Topology_DB* tdb_ptr, AtmT_Node_Id* node_id, int ptse_id);

/* This function returns a list of node ID's for all nodes that */
/* are present in this node's TDB for a particular peer group	*/
List*						pnni_tdb_ptse_node_id_list_get (PnniT_Topology_DB* tdb_ptr, AtmT_Peer_Group_Id* pg_id);

/* This function returns a list of PTSE's for a	particular node	*/
List*						pnni_tdb_node_ptse_list_get (PnniT_Topology_DB* tdb_ptr, AtmT_Node_Id* node_id);

/* This function determines whether the particular PTSE exists	*/
/* in the TDB or not for a particular node.						*/
Boolean						pnni_tdb_ptse_exists (PnniT_Topology_DB* tdb_ptr, AtmT_Node_Id* node_id, int ptse_id);

/* This function returns a specific PTSE in the TLV format 		*/
/* given the originating node ID and the PTSE ID. The function	*/
/* returns an OPC_NIL if the required PTSE cannot be found		*/
PnniT_TDB_PTSE* 			pnni_tdb_entry_get (PnniT_Topology_DB* tdb_ptr, AtmT_Node_Id* node_id, int ptse_id);

/* This function returns a specific PTSE in the TLV format 		*/
/* given the originating node ID and the PTSE ID. The function	*/
/* returns an OPC_NIL if the required PTSE cannot be found		*/
PnniT_PTSE_TLV*				pnni_tdb_ptse_get (PnniT_Topology_DB* tdb_ptr, AtmT_Node_Id* node_id, int ptse_id);

/* This function checks if the PTSE exists in the TDB given the	node ID and PTSE Type	*/
Boolean						pnni_tdb_ptse_exists_from_type (PnniT_Topology_DB* tdb_ptr, AtmT_Node_Id* node_id, PnniC_PTSE_Type type); 

/* Gets the list of available PTSE's of a specified type from a specified node.	*/
List*						pnni_tdb_ptse_list_get (PnniT_Topology_DB* tdb_ptr, AtmT_Node_Id* node_id, PnniC_PTSE_Type type);

/* Gets a list of all PTSE's of a certain type in the TDB from all nodes.	*/
List*						pnni_tdb_ptse_list_from_type (PnniT_Topology_DB* tdb_ptr, AtmT_Peer_Group_Id* peer_group_id, PnniC_PTSE_Type type);

/* Gets a list of all PTSE's of a certain type from the TDB		*/
/* at all levels that the node is represented in.				*/
List*						pnni_tdb_all_ptse_get_from_type (PnniT_Topology_DB* tdb_ptr, PnniC_PTSE_Type type);

/* Sets the flag to delete a PTSE from the TDB	*/
void						pnni_tdb_ptse_flag_set (PnniT_Topology_DB* tdb_ptr, PnniT_PTSE_TLV* tlv_ptr);

/* Get the flag to delete a PTSE from the TDB  */
Boolean						pnni_tdb_ptse_flag_get (PnniT_Topology_DB* tdb_ptr, PnniT_PTSE_TLV* tlv_ptr);

/* Returns the count of the number of PRL's that this PTSE exists in	*/
int							pnni_tdb_prl_count_get (PnniT_Topology_DB* tdb_ptr, PnniT_PTSE_TLV* tlv_ptr);

/* This function either increments or decrements the PRL count based on	*/
/* the input flag "increment". If the flag is true, the count is 		*/
/* incremented, else decremented										*/
void						pnni_tdb_prl_count_set (PnniT_Topology_DB* tdb_ptr, PnniT_PTSE_TLV* tlv_ptr, Boolean increment);

/* Returns the count of the number of PDAL's that this PTSE exists in    */
int							pnni_tdb_pdal_count_get (PnniT_Topology_DB* tdb_ptr, PnniT_PTSE_TLV* tlv_ptr);

/* This function either increments or decrements the PDAL count based 	*/
/* on the input flag "increment". If the flag is true, the count is		*/
/* incremented, else decremented                                        */
void						pnni_tdb_pdal_count_set (PnniT_Topology_DB* tdb_ptr, PnniT_PTSE_TLV* tlv_ptr, Boolean increment);

/* This function returs the installed time associated with a PTSE when	*/
/* it was installed in the topology database.							*/
double						pnni_tdb_installed_time_get (PnniT_Topology_DB* tdb_ptr, PnniT_PTSE_TLV* tlv_ptr);

/* Set the refresh event handle in the TDB associating it with a PTSE	*/
/* using the structure PnniT_TDB_PTSE.									*/
void						pnni_tdb_ptse_refresh_handle_set (PnniT_Topology_DB* tdb_ptr, PnniT_PTSE_TLV* tlv_ptr, Evhandle refresh_handle);

/* Find the list of PTSE's to be deleted based on the delete flag in	*/
/* each PTSE and return the list. The number in the list should			*/
/* correspond to the number in the variable num_ptse_delete in the		*/
/* parent to child memory.												*/
List*						pnni_tdb_ptse_find_to_delete (PnniT_Topology_DB* tdb_ptr, AtmT_Node_Id* orig_node_id);

/* This function destroys the topology database on a node	*/
void						pnni_tdb_destroy (PnniT_Topology_DB* tdb_ptr);

/* This function destroys an hash table entry	*/
void						pnni_tdb_htable_entry_destroy (void* htable_entry_ptr);

/* This function prints the contents of the TDB */
void						pnni_tdb_print (PnniT_Topology_DB* tdb_ptr);

/* This function writes the size of the TDB to the TDB statistic	*/
void						pnni_tdb_size_write (PnniT_Topology_DB* tdb_ptr);

/* This function updates the time at which the TDB got updated last	*/
void						pnni_tdb_last_update_time_set (PnniT_Topology_DB* tdb_ptr);


/******************************************/
/* FUNCTION PROTOTYPES FOR PNNI_SUPPORT.H */
/******************************************/
AtmT_Node_Id*			pnni_support_node_id_alloc (AtmT_Node_Id* node_id);
AtmT_Peer_Group_Id*		pnni_support_peer_group_id_alloc (AtmT_Peer_Group_Id* peer_group_id);

Boolean					pnni_support_change_significant_determine (int port_id, int service_category, 
																	PnniT_Module_Mem* mod_mem_ptr, AtmT_Node_Id* node_id);
void					pnni_support_change_significant_calc (List* raig_lptr, int service_category, PnniT_Module_Mem* mod_mem_ptr, 
																double* lower_avcr_bound, double* upper_avcr_bound);
PnniT_PTSE_TLV*			pnni_support_ptse_build (PnniC_PTSE_Type type, int identifier, int seq_num, 
												PnniT_Argument_Mem* arg_mem_ptr, PnniT_Module_Mem* mod_mem_ptr, 
												PnniT_Ptc_Mem* ptc_mem_ptr);
PnniT_PTSE_TLV*			pnni_support_lgn_ptse_build (PnniC_PTSE_Type type, int identifier, int seq_num, 
												PnniT_Argument_Mem* arg_mem_ptr, PnniT_Module_Mem* mod_mem_ptr, 
												PnniT_Ptc_Mem* ptc_mem_ptr);
PnniT_PTSE_TLV*			pnni_support_ptse_refresh (PnniT_PTSE_TLV* tlv_ptr, PnniT_Module_Mem* mod_mem_ptr, 
													PnniT_Ptc_Mem* ptc_mem_ptr);
List*					pnni_support_raig_list_build (AtmT_ATM_State* atm_state_ptr, int port_id);
List*					pnni_support_lgn_node_raig_list_build (PnniT_Module_Mem* mod_mem_ptr);
List*					pnni_support_lgn_link_raig_list_build (PnniT_Module_Mem* mod_mem_ptr, PnniT_Ptc_Mem* ptc_mem_ptr, 
																int agg_token, AtmT_Node_Id* remote_node_id, Boolean build_ulia);
PnniT_RA_IG*			pnni_support_best_raig_parms_determine (List* raig_lptr, int qos_class, Boolean build_ulia);
PnniT_PTSE_TLV*			pnni_support_ptse_copy_destroy (PnniT_PTSE_TLV* ptse_tlv_ptr, Boolean copy, 
														int* tlv_field_size, Boolean dec_life);
PnniT_PTSE_TLV*			pnni_support_ptse_copy (PnniT_PTSE_TLV* ptse_tlv_ptr, int* tlv_field_size);
void					pnni_support_ptse_destroy (PnniT_PTSE_TLV* ptse_tlv_ptr);
List*					pnni_support_raig_list_copy (List* old_raig_lptr);
void					pnni_support_raig_list_destroy (List* raig_lptr);
PnniT_Argument_Mem*		pnni_support_arg_mem_create (void);
void					pnni_support_arg_mem_destroy (PnniT_Argument_Mem* arg_mem_ptr);
PnniT_Ptc_Mem*			pnni_support_ptc_mem_create (void);
void					pnni_support_ptc_mem_destroy (PnniT_Ptc_Mem* ptc_mem_ptr);
PnniT_TDB_PTSE*			pnni_support_tdb_ptse_alloc (void);
void					pnni_support_ptse_timers_set (PnniT_PTSE_TLV* tlv_ptr, PnniT_Module_Mem* mod_mem_ptr, Prohandle invoke_phandle);
Evhandle				pnni_support_refresh_handle_set (double ptse_refresh_interval, PnniT_Process_PTSE* pro_ptse_ptr);	
Evhandle				pnni_support_expiry_handle_set (double ptse_rem_lifetime, PnniT_Process_PTSE* pro_ptse_ptr);
void					pnni_support_ptse_reoriginate (void* pro_ptr, int code);
void					pnni_support_ptse_delete (void* pro_ptr, int code);
void					pnni_support_ptse_timers_cancel (PnniT_TDB_PTSE* tdb_ptse_ptr);
void					pnni_support_invoke_all_low_level_nbr (PnniT_Module_Mem* mod_mem_ptr, PnniT_Ptc_Mem* ptc_mem_ptr, PnniT_Argument_Mem* arg_mem_ptr);
int						pnni_support_actual_port_get (AtmT_ATM_State* atm_state_ptr, int internal_port_id);
int                     pnni_support_intcmp_ascending (const void* num1, const void* num2);
int                     pnni_support_ptse_id_comp (const void* first_ptse_ptr, const void* second_ptse_ptr);

const char*				pnni_hello_fsm_state_str_get (PnniC_Hello_State hello_state);
const char*				pnni_nbr_fsm_state_str_get (PnniC_Nbr_State nbr_state);
const char*				pnni_pgle_fsm_state_str_get (PnniC_PGLE_State pgle_state);
const char*				pnni_support_ptse_type_get (PnniC_PTSE_Type ptse_type);

void					pnni_support_global_stat_handles_init (PnniT_Module_Mem* mod_mem_ptr);
void					pnni_support_local_stat_handles_init (PnniT_Module_Mem* mod_mem_ptr, int port_id);
void					pnni_support_stat_write (PnniT_Module_Mem* mod_mem_ptr, int port_id, Packet* pkptr, Boolean sent_flag);
void 					pnni_support_node_info_print_parse (Objid, PnniT_Module_Mem*);
void					pnni_support_node_info_print (void*, int);
void 					pnni_support_print_time_schedule (List*, double*, PnniT_Module_Mem*);

/**********************************************/
/* FUNCTION PROTOTYPES FOR PNNI_GBL_SUPPORT.H */
/**********************************************/
List* 					pnni_gbl_support_address_map_get ();
PrgT_String_Hash_Table* pnni_gbl_support_node_names_table_get (void);
PnniT_Djk_TDB*			pnni_gbl_support_djk_tdb_get(void);
void					pnni_gbl_support_load_balancing_scheme_set (char*, int);
int						pnni_gbl_support_load_balancing_scheme_get (char*);
void					pnni_rte_hello_sim_eff_log_set (Boolean);
Boolean					pnni_rte_hello_sim_eff_log_get ();


/************************************************/
/* FUNCTION PROTOTYPES FOR PNNI_TDB_TRANSLATE.H */
/************************************************/
/* The DJK Topology Database is a one layer hash table maintained by each node.
 * The table is indexed by node_id of the node which originally built the PTSE
 * that was translated into the DJK TDB entry.
 */

void
pnni_tdb_translate (AtmT_Node_Id*, PnniT_Topology_DB*, PnniT_Djk_TDB*);
/* Translates all of the given node's PTSEs to the corresponding    */
/* information in the DJK TDB.                                      */
 
Compcode
pnni_tdb_translate_ptse_to_djk_tdb (PnniT_PTSE_TLV*, PnniT_Djk_TDB*, PnniT_Translate_Code);
/* Translates the information in a given PTSE.  */
  

#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif

#endif /* _PNNI_TDB_PTYPES_H */
