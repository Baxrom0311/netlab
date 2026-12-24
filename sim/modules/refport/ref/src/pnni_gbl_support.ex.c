/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/pnni/pnni_gbl_support.ex.c (5598 bytes, 169 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* pnni_gbl_support.ex.c */

/****************************************/
/*      Copyright (c) 2002-2008         */
/*      by OPNET Technologies, Inc.     */
/*      (A Delaware Corporation)        */
/*      7255 Woodmont Av., Suite 250    */
/*     Bethesda, MD 20814, U.S.A.       */
/*         All Rights Reserved.         */
/****************************************/


#include <opnet.h>
#include <ams_interfaces_v2.h>
#include <ams_atm_interfaces_v3.h>
#include <ams_atm_address_support.h>
#include <pnni.h>
#include <pnni_nbr_fsm.h>
#include <pnni_tdb_ptypes.h>
#include <pnni_rte_dtypes.h>

/*----- (SECTION - MACROS) ------- */
#define DJK_TDB_NODE_HTABLE_SIZE        10

/*----- (SECTION - GLOBAL VARIABLE DECLARATIONS)------------------*/
/* Following variables are visible to functions in this file only */
/* An external function needs to call xxx_get () functions in this*/
/* file to obtain reference to following variables.				  */
/*----------------------------------------------------------------*/ 

/* A global list of address and port mapping of all end stations */
static List*	global_end_station_address_map_lptr = OPC_NIL;

/* Hash table of ATM Node ID (key) to the Node Name	*/
static PrgT_String_Hash_Table*	gbl_node_name_hash_tbl_ptr = OPC_NIL;

/* Global hash table of DJK TDBs per node, indexed by node_objid */
static PrgT_String_Hash_Table*  gbl_djk_tdb_hash_tbl_ptr = OPC_NIL;

/* Global hash table of load balancing attribute on node	*/
/* The key is the ATM Node ID of the node					*/
static PrgT_String_Hash_Table* 	gbl_load_balancing_hash_tbl_ptr = OPC_NIL;

/* Flag to indicate the the hello efficiency mode log has been written	*/
static Boolean		hello_eff_mode_log_flag = OPC_FALSE;

/*************************************************************/
/*															 */
/* Function to obtain reference to End Station Address Map	 */
/*															 */
/*************************************************************/
List*
pnni_gbl_support_address_map_get (void)
	{
	FIN (pnni_gbl_support_address_map_get (void));

	if (global_end_station_address_map_lptr == OPC_NIL)
		global_end_station_address_map_lptr = op_prg_list_create ();

	FRET (global_end_station_address_map_lptr);
	}


PrgT_String_Hash_Table*
pnni_gbl_support_node_names_table_get (void)
	{
	FIN (pnni_gbl_support_node_names_table_get ());
	
	if (gbl_node_name_hash_tbl_ptr == OPC_NIL)
		gbl_node_name_hash_tbl_ptr = (PrgT_String_Hash_Table *) prg_string_hash_table_create (20, 420);

	FRET (gbl_node_name_hash_tbl_ptr);
	}

void
pnni_gbl_support_load_balancing_scheme_set (char* node_id_str, int type)
	{
	int*	scheme = OPC_NIL;
	void*	old_contents = OPC_NIL;
	
	/** Sets the type of load balancing scheme on 	**/
	/** a node in the global hash table. The key of	**/
	/** the hash table is the node ID string		**/
	FIN (pnni_gbl_support_load_balancing_scheme_set (<args>));
	
	if (gbl_load_balancing_hash_tbl_ptr == OPC_NIL)
		gbl_load_balancing_hash_tbl_ptr = (PrgT_String_Hash_Table *) prg_string_hash_table_create (20, 420);
	
	scheme = (int*) op_prg_mem_alloc (sizeof (int));
	op_prg_mem_copy (&type, scheme, sizeof (int));
	prg_string_hash_table_item_insert (gbl_load_balancing_hash_tbl_ptr, node_id_str, scheme, &old_contents);
	
	FOUT;
	}

int
pnni_gbl_support_load_balancing_scheme_get (char* node_id_str)
	{
	int*		load_bal_scheme = OPC_NIL;
	
	/** Returns the value of the load balancing	**/
	/** schemen on a node given its Node ID		**/
	FIN (pnni_gbl_support_load_balancing_scheme_get (<args>));
	
	if (gbl_load_balancing_hash_tbl_ptr != OPC_NIL)
		load_bal_scheme = (int*) prg_string_hash_table_item_get (gbl_load_balancing_hash_tbl_ptr, node_id_str);
	else
		FRET (PNNIC_LOAD_BAL_MAX);

	FRET (*load_bal_scheme);
	}


PnniT_Djk_TDB*
pnni_gbl_support_djk_tdb_get(void)
	{
    PnniT_Djk_TDB*          gbl_djk_tdb_ptr = OPC_NIL;
    char                    key_str[MAX_ID_LEN];
    void*          			old_record = OPC_NIL;
        
    /** Function to obtain reference to the global DJK TDB for a node.      **/
    /** DJK TDBs are kept in a hash table indexed by node_id of the         **/
    /** node which owns the DJK TDB.                                        **/
    FIN (pnni_gbl_support_djk_tdb_get ());
        
    if (gbl_djk_tdb_hash_tbl_ptr == OPC_NIL)
    	gbl_djk_tdb_hash_tbl_ptr = (PrgT_String_Hash_Table*) prg_string_hash_table_create (20, 420);
     
    sprintf (key_str, "%d", op_topo_parent(op_id_self()));
                
    gbl_djk_tdb_ptr = (PnniT_Djk_TDB*) prg_string_hash_table_item_get (gbl_djk_tdb_hash_tbl_ptr, key_str);
   
    if (gbl_djk_tdb_ptr == OPC_NIL)
    	{
        gbl_djk_tdb_ptr = (PnniT_Djk_TDB*) op_prg_mem_alloc (sizeof (PnniT_Djk_TDB));

        gbl_djk_tdb_ptr->peer_group_id_ptr = OPC_NIL;
        gbl_djk_tdb_ptr->node_count = 0;
        gbl_djk_tdb_ptr->nodal_info_htable_ptr = 
        		(PrgT_String_Hash_Table *) prg_string_hash_table_create (DJK_TDB_NODE_HTABLE_SIZE, MAX_ID_LEN);
        prg_string_hash_table_item_insert (gbl_djk_tdb_hash_tbl_ptr, key_str, gbl_djk_tdb_ptr, &old_record);
        }
        
    FRET (gbl_djk_tdb_ptr);
    }


void
pnni_rte_hello_sim_eff_log_set (Boolean export_flag)
	{
	/** This function sets the flag to indicate	**/
	/** whether the log has been written		**/
	FIN (pnni_rte_hello_sim_eff_log_set (<args>));
	
	hello_eff_mode_log_flag = export_flag;
	
	FOUT;
	}


Boolean
pnni_rte_hello_sim_eff_log_get ()
	{
	/** This function returns the flag to indicate	**/
	/** whether the log has been written.			**/
	FIN (pnni_rte_hello_sim_eff_log_get ());
	
	FRET (hello_eff_mode_log_flag);
	}
