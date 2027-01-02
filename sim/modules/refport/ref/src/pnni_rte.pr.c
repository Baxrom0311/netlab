/* PROVENANCE: the reference's own process model pnni/pnni_rte.pr.m, OPNET Modeler 14.5 standard model
 * library, turned into its C form by the reference's own tool in the reference VM:
 *   op_mko.exe -type pr -m pnni_rte -mod_dirs C:\Users\Docker\nlgen_pr
 * (175101 bytes, 4637 lines as generated; sha256 89a4c1cccd1021df5acbd03773fecd95a606e8f1cfbab109a31015e2ce02f1c5).
 * The installation ships this model as a .pr.m only. Manifest row: model `pnni_rte` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum.
 * Not our work. Used under the permission recorded in sim/CONTRACT.md. Taken in by the bulk
 * import (sim/tools/opnet/bulk_import.py, sim/docs/bulk-import.md). Changes: this header; CR
 * removed.
 */
/* Process model C form file: pnni_rte.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char pnni_rte_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2AFA43 6B2AFA43 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

#include <stdlib.h>
#include <ams_atm_address_support.h>
#include <pnni.h>
#include <pnni_nbr_fsm.h>
#include <pnni_rte_ptypes.h>
#include <pnni_rte_dtypes.h>
#include <oms_pr.h>
#include <oms_tan.h>
#include "ams_atm_sim_attr_cache.h"
#include <ams_atm_ima_support.h>

/* MACRO DEFINITIONS */
#define OUT_STRM_INDEX 			1
#define IN_STRM_INDEX  			1

#define PNNIC_LEVEL_LOW			100
#define PNNIC_LEVEL_HI			200

/* Macros used during neighbor notification */
#define NEIGHBOR_NOTIFY			(intrpt_type == OPC_INTRPT_REMOTE && \
                                 intrpt_code == AMSC_NEIGHBOR_NOTIFY)

#define NOTIFY_COMPLETE 		(ams_neighbor_notify_is_complete (neighbor_data_ptr) == OPC_TRUE && \
							 	 atm_state_ptr->vp_state_configured == OPC_TRUE)

#define NEIGHBOR_NOTIFY_CHECK	(intrpt_type == OPC_INTRPT_SELF && \
								 intrpt_code == AMSC_ATM_NOTIFY_CHECK)

/* Macros used for FSM transitions */
#define ATM_ADDRESS_RESOLVED 	(atm_state_ptr->atm_address != AMSC_ATM_ADDR_INVALID)

#define FAIL					(intrpt_type == OPC_INTRPT_FAIL)

#define RECOVER                 (intrpt_type == OPC_INTRPT_RECOVER)

#define NHL_INTRPT				((intrpt_type == OPC_INTRPT_REMOTE) && (intrpt_code == PNNIC_NHL_INTRPT))

#define GET_ROUTE				(intrpt_type == OPC_INTRPT_REMOTE && intrpt_code == PNNIC_SIG_INTRPT)

#define LGN_SPAWN				(lgn_instantiated == OPC_TRUE)

#define LGN_HORZ_INTRPT			(intrpt_type == OPC_INTRPT_REMOTE) && (intrpt_code == PNNIC_HORZ_LINK_INTRPT)

#define LGN_NODE				(lgn_src == OPC_TRUE)

#define SELF_INTRPT				(intrpt_type == OPC_INTRPT_SELF)

#define HRCHY_IMBALANCED		(hrchy_imbalanced == OPC_TRUE)

/* Macros for debug traces */
#define LTRACE_ACTIVE 			op_prg_odb_ltrace_active ("pnni_rte")

/* This enumeration defines the type of failure/recovery	*/
/* interrupt a node/link receives.							*/
typedef enum 
    { 
    PnniC_Undef_Intrpt, 
    PnniC_Node_Fail,     
    PnniC_Node_Rec,
    PnniC_Link_Fail,
    PnniC_Link_Rec
    } PnniT_Intrpt_Type;


/* FUNCTION PROTOTYPES */
/* Main functions called from the FSM */
static void					pnni_rte_sv_init (void);
static void					pnni_rte_process_register (void);
static void					pnni_rte_nbr_intrpt_proc (AmsT_Neighbor_Data*, AmsT_Neighbor_Desc*, void*);
static OmsT_Pr_Handle		pnni_rte_state_information_discover (void);
/* static void					pnni_rte_link_failure_recovery_topology_map_update (Objid source_objid);*/
static void					pnni_rte_level_information_build (int atm_address, Objid module_id);
static PnniT_Djk_TDB*		pnni_rte_tdb_create (char* pg_id_string, AtmT_Peer_Group_Id* pg_id_ptr, int level_hi_lo);
static Compcode				pnni_rte_lgn_instantiate (void);
static Ici*					pnni_rte_nhl_create (void);
static void					pnni_rte_nbr_pg_border_node_inform (Ici* nhl_ici_ptr);
static void					pnni_rte_uplink_create (Ici* nhl_ici_ptr);
static void					pnni_rte_node_failure_recovery_handle (PnniT_Intrpt_Type intrpt_type);
static void					pnni_rte_link_failure_recovery_handle (int port_num, PnniT_Intrpt_Type intrpt_type, Boolean node_failure);
static void					pnni_rte_qos_level_changes_update ();
static void					pnni_rte_pgl_prio_set (void);
static void					pnni_rte_pgl_compute (void);

/* Support functions to main functions */
static PnniT_Node_Condition			pnni_rte_node_condition_determine (Objid pnni_node_id);
static OmsT_Pr_Handle				pnni_rte_nbr_node_pnni_proc_handle_get (Objid neighbor_node_id);
static AtmT_Node_Id*				pnni_rte_nbr_node_id_find (OmsT_Pr_Handle process_record_handle, AtmT_Peer_Group_Id* my_node_pg_id_ptr, Objid* nbr_pnni_objid_ptr);
static void							pnni_rte_node_order_set (OmsT_Pr_Handle nbr_node_proc_record_handle, AtmT_ATM_State* nbr_atm_state_ptr, 
																			int neighbor_port_id, int ith_link);
/* static PnniT_Interface_Type			pnni_rte_interface_type_determine (int port_num, Objid nbr_node_objid);*/
static PnniT_Reachable_Address_IG* 	pnni_rte_end_station_address_register (int port_num, AtmT_ATM_State* nbr_atm_state_ptr);
static void							pnni_rte_lgn_tdb_initialize (PnniT_Djk_TDB* lgn_level_tdb_ptr, PnniT_Djk_TDB* child_level_tdb_ptr, \
																		int pgl_level_count, char* lgn_pg_id_str);
static PnniT_Link_IG*				pnni_rte_uplink_element_create (PnniT_Nhl_Info* nhl_ptr, List* incoming_qos_level_list_ptr, int uplink_port_num, PnniT_Djk_TDB* tdb_ptr, char* node_id_str, PnniT_Link_Type link_type, PnniT_Link_IG*);
static void							pnni_rte_pgl_inform (PnniT_Nhl_Info* nhl_ptr, char *pg_id_str, int port_id, Objid pgl_mod_objid, PnniT_Link_IG*);
static void							pnni_rte_lgn_hlink_create (Ici* lgn_hlink_ici_ptr);
static void							pnni_rte_vp_desc_compare (List* new_qos_level_list_ptr, List* existing_qos_level_list_ptr,
																	int* new_admin_wt, int* existing_admin_wt);
static void 						pnni_rte_lgn_hlink_element_create (PnniT_Djk_TDB_Record* tdb_rec_ptr, List* outgoing_qos_level_list_ptr, 
															PnniT_Nhl_Info* remote_lgn_nhl_ptr, int port_id, int aggregation_token, int*, PnniT_Link_IG*);
static void 						pnni_rte_constituent_links_update (PnniT_Link_IG* link_ig_ptr, char* lgn_node_id_str_ptr, PnniT_Link_IG* uplink_ptr);
static void 						pnni_rte_link_condition_update (PnniT_Link_IG* link_ig_ptr);
static char*						pnni_rte_link_failure_recovery_update (int port_num, List* link_info_lptr, Boolean physical_level, PnniT_Intrpt_Type intrpt_type, char* up_node_id_str_ptr);
static void							pnni_rte_aggregated_link_update (PnniT_Link_IG* link_ig_ptr);
static void							pnni_rte_cmplx_node_raig_populate (PnniT_Vertex_Data* vertex_data_ptr);
static int							pnni_rte_pgl_prio_sort (const void* value1, const void* value2);
/* static int							pnni_rte_level_key_list_sort (char* value1, char* value2);*/
static char*						pnni_rte_int_to_str_get (int value);

/* Functions used for memory allocations & initialization*/
static PnniT_Djk_TDB*				pnni_rte_tdb_mem_alloc (AtmT_Peer_Group_Id* pg_id_ptr);
static PnniT_Djk_TDB_Record*		pnni_rte_tdb_record_mem_alloc (void);
static PnniT_Djk_Nodal_IG*			pnni_rte_nodal_ig_mem_alloc (void);
static PnniT_Link_IG*				pnni_rte_link_ig_mem_alloc (void);
static PnniT_Nhl_Info*				pnni_rte_nhl_mem_alloc (void);
static PnniT_PGL_Info*				pnni_rte_pgl_info_mem_alloc (void);
static void*						pnni_rte_array_elements_add (void* array, int count, int elem_size);


/* Functions to print out errors and diagnostic messages */
static void					pnni_rte_error (const char* msg0, const char* msg1, const char* msg2);
/* static void					pnni_rte_global_address_map_print (void);*/
static void					pnni_rte_low_level_tdb_diag (void);
static void					pnni_rte_hi_level_tdb_diag (void);
static void					pnni_rte_tdb_summary_diag (void);
static void					pnni_rte_spt_hop_list_diag (PrgT_String_Hash_Table*);

/* Functions to cache the value of the Sim attributes	*/
static Boolean				pnni_rte_node_info_sim_attr_get (Boolean);
static double				pnni_rte_start_time_sim_attr_get (Boolean);


/* End of Header Block */

#if !defined (VOSD_NO_FIN)
#undef	BIN
#undef	BOUT
#define	BIN		FIN_LOCAL_FIELD(_op_last_line_passed) = __LINE__ - _op_block_origin;
#define	BOUT	BIN
#define	BINIT	FIN_LOCAL_FIELD(_op_last_line_passed) = 0; _op_block_origin = __LINE__;
#else
#define	BINIT
#endif /* #if !defined (VOSD_NO_FIN) */



/* State variable definitions */
typedef struct
	{
	/* Internal state tracking for FSM */
	FSM_SYS_STATE
	/* State Variables */
	Objid	                  		pnni_module_id                                  ;
	Objid	                  		pnni_node_id                                    ;
	int	                    		pnni_port_id                                    ;
	Objid	                  		call_control_module_id                          ;	/* Object ID and streams indices for communication to	 */
	                        		                                                	/* and from call control.								                      */
	int	                    		to_call_control_stream_index                    ;
	int	                    		from_call_control_stream_index                  ;
	AtmT_ATM_State *	       		atm_state_ptr                                   ;
	AtmT_Address_Info *	    		atm_address_info_sptr                           ;
	AtmT_Node_Id **	        		atm_node_id_ptr_array                           ;
	AtmT_Peer_Group_Id	**	  		atm_peer_group_id_ptr_array                     ;
	AmsT_Neighbor_Data*	    		neighbor_data_ptr                               ;
	Objid	                  		aal_module_id                                   ;
	AtmT_Pnni_Operation_Info*			modmem_ptr                                      ;
	OmsT_Pr_Handle	         		own_proc_record_handle                          ;
	OmsT_Pr_Handle	         		layer_proc_record_handle                        ;
	char*	                  		lowest_level_peer_grp_id_string                 ;	/* Variables used for holding keys to hash table entries */
	char*	                  		lowest_level_node_id_string                     ;
	PnniT_Djk_TDB*	         		lowest_level_tdb_ptr                            ;
	Boolean	                		hrchy_imbalanced                                ;
	Evhandle	               		pgl_evh                                         ;
	Objid	                  		pnni_parms_objid                                ;
	List*	                  		gbl_link_failure_list_ptr                       ;
	PrgT_String_Hash_Table*			gbl_tdb_hash_table_ptr                          ;
	List*	                  		gbl_end_station_address_map_list_ptr            ;
	Boolean	                		nhl_sent_already                                ;
	PrgT_String_Hash_Table*			gbl_pgl_prio_htable_ptr                         ;
	PrgT_String_Hash_Table*			node_name_table                                 ;	/* Hash table of node names indexed by the node ID */
	char	                   		my_node_name [512]                              ;	/* Name of this node */
	Objid	                  		sigmod_objid                                    ;	/* Object ID of the signaling module on this stack */
	} pnni_rte_state;

#define pnni_module_id          		op_sv_ptr->pnni_module_id
#define pnni_node_id            		op_sv_ptr->pnni_node_id
#define pnni_port_id            		op_sv_ptr->pnni_port_id
#define call_control_module_id  		op_sv_ptr->call_control_module_id
#define to_call_control_stream_index		op_sv_ptr->to_call_control_stream_index
#define from_call_control_stream_index		op_sv_ptr->from_call_control_stream_index
#define atm_state_ptr           		op_sv_ptr->atm_state_ptr
#define atm_address_info_sptr   		op_sv_ptr->atm_address_info_sptr
#define atm_node_id_ptr_array   		op_sv_ptr->atm_node_id_ptr_array
#define atm_peer_group_id_ptr_array		op_sv_ptr->atm_peer_group_id_ptr_array
#define neighbor_data_ptr       		op_sv_ptr->neighbor_data_ptr
#define aal_module_id           		op_sv_ptr->aal_module_id
#define modmem_ptr              		op_sv_ptr->modmem_ptr
#define own_proc_record_handle  		op_sv_ptr->own_proc_record_handle
#define layer_proc_record_handle		op_sv_ptr->layer_proc_record_handle
#define lowest_level_peer_grp_id_string		op_sv_ptr->lowest_level_peer_grp_id_string
#define lowest_level_node_id_string		op_sv_ptr->lowest_level_node_id_string
#define lowest_level_tdb_ptr    		op_sv_ptr->lowest_level_tdb_ptr
#define hrchy_imbalanced        		op_sv_ptr->hrchy_imbalanced
#define pgl_evh                 		op_sv_ptr->pgl_evh
#define pnni_parms_objid        		op_sv_ptr->pnni_parms_objid
#define gbl_link_failure_list_ptr		op_sv_ptr->gbl_link_failure_list_ptr
#define gbl_tdb_hash_table_ptr  		op_sv_ptr->gbl_tdb_hash_table_ptr
#define gbl_end_station_address_map_list_ptr		op_sv_ptr->gbl_end_station_address_map_list_ptr
#define nhl_sent_already        		op_sv_ptr->nhl_sent_already
#define gbl_pgl_prio_htable_ptr 		op_sv_ptr->gbl_pgl_prio_htable_ptr
#define node_name_table         		op_sv_ptr->node_name_table
#define my_node_name            		op_sv_ptr->my_node_name
#define sigmod_objid            		op_sv_ptr->sigmod_objid

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	pnni_rte_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((pnni_rte_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

			/**********************************************************/
			/*                                                        */
			/* 						MAIN FUNCTIONS  				  */
			/*------------------------------------------------------- */
			/*      (Functions called from various states in FSM.)	  */
			/**********************************************************/

static void
pnni_rte_sv_init (void)
	{
	Objid					pnni_parms_comp_attr_objid;
	Objid					atm_rte_params, atm_rte_child_parms;
	int						load_balancing_scheme;
	
	FIN (pnni_rte_sv_init ());

	aal_module_id 				= OPC_OBJID_NULL;
	atm_address_info_sptr 		= OPC_NIL;
	atm_node_id_ptr_array 		= OPC_NIL;
	atm_peer_group_id_ptr_array = OPC_NIL;

	neighbor_data_ptr 			= OPC_NIL;

	/* Find the Object ID of the surrounding processor */
	pnni_module_id 	= op_id_self ();

	/* Find the node ID in which this process is resident */
	pnni_node_id	= op_topo_parent (pnni_module_id);
	
	/* Get the node name	*/
	oms_tan_hname_get (pnni_node_id, my_node_name);

	/* Initialize the variables used for neighbor module communication */
	call_control_module_id 			= OPC_OBJID_NULL;
	to_call_control_stream_index 	= OPC_INT_UNDEF;
	from_call_control_stream_index 	= OPC_INT_UNDEF;

	lowest_level_peer_grp_id_string = OPC_NIL;
	lowest_level_node_id_string = OPC_NIL;
	
	lowest_level_tdb_ptr = OPC_NIL;
	
	hrchy_imbalanced = OPC_FALSE;
	nhl_sent_already = OPC_FALSE;
	
	/* Get the ATM routing parameters attribute	*/
	op_ima_obj_attr_get (pnni_module_id, "ATM Routing Parameters", &atm_rte_params);
	atm_rte_child_parms = op_topo_child (atm_rte_params, OPC_OBJTYPE_GENERIC, 0);
	
	op_ima_obj_attr_get (atm_rte_child_parms, "PNNI Parameters", &pnni_parms_comp_attr_objid);
	pnni_parms_objid = op_topo_child (pnni_parms_comp_attr_objid, OPC_OBJTYPE_GENERIC, 0);
	
	/* Read the load balancing scheme. pnni_node_mgr will log errors. This process will not.	*/
	load_balancing_scheme = pnni_rte_load_bal_scheme_get (pnni_parms_objid, OPC_FALSE /* don't log errors */);
	
	pnni_gbl_support_load_balancing_scheme_set (my_node_name, load_balancing_scheme);
	load_balancing_scheme = pnni_gbl_support_load_balancing_scheme_get (my_node_name);
	
	gbl_pgl_prio_htable_ptr = pnni_rte_support_pgl_prio_htable_get ();
		
	FOUT;
	}

static void
pnni_rte_process_register (void)
	{
	Prohandle		own_prohandle;
	char			proc_model_name [MAX_ID_LEN] = "Unknown";
	int				pnni_metric;
	
	/* Register this process in the network-wide registry */
	FIN (pnni_rte_process_register ());

	/* Obtain the value of PNNI start time attribute 		*/
	op_ima_obj_attr_get (pnni_parms_objid, "PNNI Metric", &pnni_metric);

	/* Obtain the process's prohandle	*/
	own_prohandle = op_pro_self ();

	/* Obtain the name of the process.  It is the "process model" attribute */
	/* of the module. 														*/
	op_ima_obj_attr_get (pnni_module_id, "process model", proc_model_name);

	/* Register the process in the model-wide registry. */
	own_proc_record_handle = (OmsT_Pr_Handle) oms_pr_process_register (pnni_node_id,
			pnni_module_id, own_prohandle, proc_model_name);

	/* Register the protocol attribute and the address	*/
	/* in the process registry							*/
	oms_pr_attr_set (own_proc_record_handle, 
			"protocol", 		OMSC_PR_STRING, "pnni",
			"interface_number", OMSC_PR_INT32,	pnni_port_id,
			"metric",           OMSC_PR_INT32,	pnni_metric,
			OPC_NIL);
	
	FOUT;
	}

static void
pnni_rte_nbr_intrpt_proc (AmsT_Neighbor_Data* ndata_ptr, AmsT_Neighbor_Desc* ndesc_ptr, void* state_ptr)
	{

	AmsT_Neighbor_Verify_Desc		vdesc;

	FIN (pnni_rte_nbr_intrpt_proc (ndata_ptr, ndesc_ptr, state_ptr));

	/* Switch based on the AMS type. */
	switch (ndesc_ptr->module_amstype)
		{
		case AMSC_MTYPE_CALL_CONTROL:
			{
			/* Build the verify desc data structure. */
			vdesc.mod_id 		= pnni_module_id;
			vdesc.nbr_id 		= ndesc_ptr->module_objid;
			vdesc.nbr_id_ptr 	= &call_control_module_id;
			vdesc.mod_name 		= "ATM Routing";
			vdesc.nbr_name 		= "ATM Call Control";
			vdesc.nbr_type 		= AMSC_MTYPE_CALL_CONTROL;
			vdesc.from_nbr_strm_cnt 		= 1;
			vdesc.from_nbr_strm_index_ptr 	= &from_call_control_stream_index;
			vdesc.to_nbr_strm_cnt 			= 1;
			vdesc.to_nbr_strm_index_ptr 	= &to_call_control_stream_index;

			/* Verify that the neighbor has the correct characteristics. */
			ams_neighbor_verify (&vdesc);

			/* Discover ATM	state information from process */
			/* registry as published by ATM Layer.		   */
			layer_proc_record_handle = pnni_rte_state_information_discover ();
			
			break;
			}

		default:
			{
			/* This is an unexpected neighbor notification.  Issue error message. */
			pnni_rte_error ("Received a neighbor notification from a module",
				"of an unexpected type.", OPC_NIL);

			break;
			}
		}

	FOUT;
	}

static OmsT_Pr_Handle
pnni_rte_state_information_discover (void)
    {
    List*           proc_record_handle_list_ptr = OPC_NIL;
    int             record_handle_list_size 	= OPC_INT_UNDEF;
    OmsT_Pr_Handle  process_record_handle 		= OPC_NIL;
 
	/** Discover State information **/
    FIN (pnni_rte_state_information_discover ());
 
    /* Obtain the process record handle of the ATM Layer process that resides in the local node. */
    proc_record_handle_list_ptr = op_prg_list_create ();
    oms_pr_process_discover (OPC_OBJID_INVALID, proc_record_handle_list_ptr,
        "node objid",       OMSC_PR_OBJID,      pnni_node_id,
        "protocol",         OMSC_PR_STRING,     "atm_layer",
        OPC_NIL);
 
    record_handle_list_size = op_prg_list_size (proc_record_handle_list_ptr);
    if (record_handle_list_size != 1)
        {
        /* Error if there are more than one ATM Layer processes in the local node. */
        pnni_rte_error ("Either zero or several ATM Layer processes in the local node", OPC_NIL, OPC_NIL);
        }
    else
        {
        process_record_handle = (OmsT_Pr_Handle) op_prg_list_access (proc_record_handle_list_ptr, OPC_LISTPOS_HEAD);
 
		oms_pr_attr_get (process_record_handle,
			"atm_state",		   OMSC_PR_POINTER, &atm_state_ptr,
			"interface_number",	   OMSC_PR_INT32,	&pnni_port_id);
        }

	/* Deallocate the contents of the list */
	while (op_prg_list_size (proc_record_handle_list_ptr))
		op_prg_list_remove (proc_record_handle_list_ptr, OPC_LISTPOS_HEAD);
 
    /* Deallocate memory for the list pointer. */
    op_prg_mem_free (proc_record_handle_list_ptr);

    FRET (process_record_handle);
    }

#if 0
static void
pnni_rte_link_failure_recovery_topology_map_update (Objid source_objid)
	{
	int				size = OPC_INT_UNDEF;
	int				count = OPC_INT_UNDEF;
	Objid*			link_objid_ptr;	
	Boolean			topology_updated_flag = OPC_FALSE;
	
	/** This function updates the global topology map whenever a link	**/
	/** failure occurs.													**/
	FIN (pnni_rte_link_failure_recovery_topology_map_update (Objid source_objid));
	
	if (gbl_link_failure_list_ptr != OPC_NIL)
		{
		size = op_prg_list_size (gbl_link_failure_list_ptr);
		
		/* Access each element in the list to check whether an update	*/
		/* has already been made for that link failure. For each link	*/
		/* failure both connected nodes will receive the interrupt. We	*/
		/* need to update the topology on only one of the nodes.		*/
		for (count = 0; count < size; count++)
			{
			link_objid_ptr = (Objid *) op_prg_list_access (gbl_link_failure_list_ptr, count);
			
			if (*link_objid_ptr == source_objid)
				{
				/* The topology has already been updated for this link 	*/
				/* failure. Remove the link from the list. Do not		*/
				/* update the topology.									*/
				topology_updated_flag = OPC_TRUE;
				link_objid_ptr = (Objid *) op_prg_list_remove (gbl_link_failure_list_ptr, count);
				op_prg_mem_free (link_objid_ptr);
				break;
				}
			}
		}
	
	if (topology_updated_flag == OPC_FALSE)
		{
		/* The topology has not been updated for this link failure. 	*/
		/* Update the topology and insert the link objid in the list so	*/
		/* that the other node connected to this link will not update	*/
		/* the topology.												*/
		link_objid_ptr  = (Objid *) op_prg_mem_alloc (sizeof (Objid));
		*link_objid_ptr = source_objid;
		op_prg_list_insert (gbl_link_failure_list_ptr, link_objid_ptr, OPC_LISTPOS_TAIL);
		
		if (LTRACE_ACTIVE)
			{
			op_prg_odb_print_major ("Recreating Topology Map due to link failure or recovery", OPC_NIL);
			}
		}
	
	FOUT;
	}
#endif

static void
pnni_rte_level_information_build (int atm_address, Objid module_id)
	{
	int 		row_count;
	char*		node_id_str = OPC_NIL;
	void*		ignore = OPC_NIL;

	/** This function parses Level Information attribute and builds	**/
	/** Node Id and Peer Group Id for various level representations **/
	/** of this node in a routing hierarchy.						**/
	FIN (pnni_rte_level_information_build (atm_address, module_id));

	/* Parse the Level Information compound attribute to */
	/* get ATM Address component information.            */
	atm_address_info_sptr = atm_address_attribute_parse (atm_address, module_id);
	
	/* Get the hash table to store the node name	*/
	node_name_table = pnni_gbl_support_node_names_table_get();

	/* Create the Node ID for the lowest level physical node */
	/* The nodes in the lowest level peer groups of the 	 */
	/* hierarchy are in Level 0. The highest level is also 	 */
	/* call the root peer group.                             */  

	atm_node_id_ptr_array = (AtmT_Node_Id **) op_prg_mem_alloc (sizeof (AtmT_Node_Id*) * atm_address_info_sptr->level_count);
	atm_peer_group_id_ptr_array = (AtmT_Peer_Group_Id **) op_prg_mem_alloc (sizeof (AtmT_Peer_Group_Id*) * atm_address_info_sptr->level_count);

	/* Create Node IDs and Peer Groups IDs for this node at all levels of the routing hierarchy */
	for (row_count = 0; row_count < atm_address_info_sptr->level_count; row_count ++)
		{
		if (row_count == 0)
			{
			/* Create Node ID and Peer Group ID and assign the same to pointers indexed 0 which */
			/* corresponds to Level 0 or the nodes at the lowest level of the hierarchy.        */
			atm_node_id_ptr_array [0]       = atm_node_id_create (atm_address_info_sptr, OPC_NIL, 0);
			atm_peer_group_id_ptr_array [0] = atm_peer_group_id_create (atm_node_id_ptr_array [0], 0);
			
			/* Set the node name in the global hash table	*/
			node_id_str = atm_node_id_string_get (atm_node_id_ptr_array [0]);
			prg_string_hash_table_item_insert (node_name_table, node_id_str, my_node_name, &ignore);
			op_prg_mem_free (node_id_str);
			}
		else
			{
			atm_node_id_ptr_array [row_count]       = atm_node_id_create (atm_address_info_sptr, atm_node_id_ptr_array [0], row_count);
			atm_peer_group_id_ptr_array [row_count] = atm_peer_group_id_create (atm_node_id_ptr_array [row_count], row_count);
			
			/* Set the node name in the global hash table	*/
			node_id_str = atm_node_id_string_get (atm_node_id_ptr_array [row_count]);
			prg_string_hash_table_item_insert (node_name_table, node_id_str, my_node_name, &ignore);
			op_prg_mem_free (node_id_str);
			}
		}

	/* Set the Process Tag for Debugging Purposes */
	op_pro_tag_set (op_pro_self (), "Address Information Built");

	/* Check if the ATM Address Information should be exported to an external file */
	if (ams_atm_addr_info_sim_attr_get (OPC_FALSE) == OPC_BOOLINT_ENABLED)
		{
		atm_address_information_export (op_topo_parent (pnni_module_id), atm_address_info_sptr, atm_node_id_ptr_array, atm_peer_group_id_ptr_array);
		}
	
	/* Register hierarchical address information in the process registry */
	/* Register the protocol attribute and the address		*/
	oms_pr_attr_set (own_proc_record_handle, 
		"hierarchy_address_info", 	OMSC_PR_POINTER, atm_address_info_sptr,
		"node_id_info", 			OMSC_PR_POINTER, atm_node_id_ptr_array,
		"peer_group_id_info", 		OMSC_PR_POINTER, atm_peer_group_id_ptr_array,
		OPC_NIL);

	FOUT;
	}


static PnniT_Djk_TDB*
pnni_rte_tdb_create (char* pg_id_string, AtmT_Peer_Group_Id* pg_id_ptr, int level_hi_lo)
	{
	PnniT_Djk_TDB*		tdb_ptr = OPC_NIL;
	void				*dummy;
	char				disp_str [128] = "\0";
	
	/** This function is responsible for: 					**/
	/** 1) Initializing and creating a TDB for this node's 	**/
	/** peer group if not created yet.						**/
	/** TDBs are indexed by the peer_group_id string. They  **/
	/** stored in a global hash table.						**/
	FIN (pnni_rte_tdb_create (pg_id_string, pg_id_ptr));
	
	if (LTRACE_ACTIVE)
		{
		sprintf (disp_str, "PG ID = %s, PG String Length = %d\n", pg_id_string, strlen (pg_id_string));
		op_prg_odb_print_major (disp_str, OPC_NIL);
		}
	
	/* Check if an item with this key exists already in the hash table */
	tdb_ptr = (PnniT_Djk_TDB*) prg_string_hash_table_item_get (gbl_tdb_hash_table_ptr, pg_id_string);

	/* Create an entry in the hash table if does not exist yet */
	if (tdb_ptr == OPC_NIL)
		{
		/* Allocate memory for the item to be inserted */
		tdb_ptr = pnni_rte_tdb_mem_alloc (pg_id_ptr);

		if (LTRACE_ACTIVE)
			{
			if (level_hi_lo == PNNIC_LEVEL_LOW)
				sprintf (disp_str, "Created low-level TDB for Peer Group ID %s", lowest_level_peer_grp_id_string);
			else
				sprintf (disp_str, "Created high-level TDB for Peer Group ID %s", pg_id_string);
			
			op_prg_odb_print_major (disp_str, OPC_NIL);
			}
		
		/* Insert the item into the hash table */
		prg_string_hash_table_item_insert (gbl_tdb_hash_table_ptr, pg_id_string,
										   tdb_ptr, &dummy);		
		}

	FRET (tdb_ptr);
	}


static void
pnni_rte_tdb_lowest_level_populate (PnniT_Djk_TDB* tdb_ptr)
	{
	PnniT_Djk_TDB_Record*		tdb_record_ptr = OPC_NIL;
	PnniT_Link_IG*				horz_link_ig_ptr = OPC_NIL;
	PnniT_Reachable_Address_IG*	reachable_address_ig_ptr = OPC_NIL;
	int							num_links = OPC_INT_UNDEF;
	
	/*PnniT_Interface_Type		intf_type = PnniC_Unknown_Interface;*/
	int							ith_link = OPC_INT_UNDEF;
	AtmT_ATM_State*				nbr_atm_state_ptr = OPC_NIL;
	
	void						*dummy = OPC_NIL;
	int							neighbor_port_id = OPC_INT_UNDEF;
	int							neighbor_atm_address = OPC_INT_UNDEF;
	AtmT_Node_Id*				neighbor_node_id_ptr = OPC_NIL;
	Objid						neighbor_node_objid = OPC_OBJID_NULL;
	Objid						neighbor_pnni_objid = OPC_OBJID_NULL;
	OmsT_Pr_Handle				nbr_node_proc_record_handle = OPC_NIL;
	PnniT_Border_Node_Info      *nbr_pg_border_node_info_ptr = OPC_NIL;
	AtmT_Port_Desc*				port_desc_ptr = OPC_NIL;
	AtmT_VP_Desc*				vp_desc_ptr = OPC_NIL;
	char						node_name [128] = "\0", disp_string [128] = "\0";

	/** This function is used to populate TDB entries for **/
	/** lowest level of the routing hierarchy.			  **/
	FIN (pnni_rte_tdb_lowest_level_populate (tdb_ptr));
	
	/* Allocate memory to store information for this node in the TDB */
	tdb_record_ptr = pnni_rte_tdb_record_mem_alloc ();

	if (LTRACE_ACTIVE)
		{
		sprintf (disp_string, "Nodal IG: Node Id is %s", atm_node_id_string_get (atm_node_id_ptr_array [0]));
		
		op_prg_odb_print_major (disp_string, OPC_NIL);
		}
	
	/* ---------------------------- */
 	/* Fill in Nodal IG information */
	/* ---------------------------- */
    tdb_record_ptr->nodal_ig_ptr->vertex_data_ptr->pnni_node_id_str	= lowest_level_node_id_string;
    tdb_record_ptr->nodal_ig_ptr->vertex_data_ptr->pnni_pg_id_str   = lowest_level_peer_grp_id_string;	
	tdb_record_ptr->nodal_ig_ptr->vertex_data_ptr->node_condition	= pnni_rte_node_condition_determine (pnni_node_id);
	pnni_rte_cmplx_node_raig_populate (tdb_record_ptr->nodal_ig_ptr->vertex_data_ptr);
	
	tdb_record_ptr->nodal_ig_ptr->atm_address      		= atm_address_info_sptr->atm_address;
	tdb_record_ptr->nodal_ig_ptr->pnni_node_objid		= pnni_node_id;

	
	/* Find the number of connected links to this node. The port count in 		*/
	/* Port Description DS of ATM_State_ptr is the number of connected link.	*/
	num_links = atm_state_ptr->port_data.port_count;
	
	for (ith_link = 0; ith_link < num_links; ith_link ++)
		{		
		port_desc_ptr = &atm_state_ptr->port_data.port_array [ith_link];
		vp_desc_ptr = &port_desc_ptr->vp_data.vp_array [AMSC_ATM_DEFAULT_VPI];
		
		/* Obtain the port id of the neighbor node attached to ith_link of this node*/
		neighbor_node_objid 	= port_desc_ptr->node_id;
		neighbor_atm_address 	= *(port_desc_ptr->nbr_atm_address_ptr);
		
		/* Obtain a process record handle of the neighbor node, given the neighbor 	*/
		/* node Objid and neighbor node port id 									*/
		nbr_node_proc_record_handle = pnni_rte_nbr_node_pnni_proc_handle_get (neighbor_node_objid);

		/* Obtain the ATM State DS of the end-station connected to this port */
		nbr_atm_state_ptr = pnni_rte_nbr_node_atm_state_discover (neighbor_atm_address, neighbor_node_objid);

		neighbor_port_id = pnni_rte_nbr_port_id_find (nbr_atm_state_ptr, port_desc_ptr->link_id [0], neighbor_node_objid);
		
		pnni_rte_node_order_set (nbr_node_proc_record_handle, nbr_atm_state_ptr, neighbor_port_id, ith_link);

		if (nbr_node_proc_record_handle != OPC_NIL)
			{
			/* -------------------------------------- */
			/* Fill in Horizontal Link IG information */
			/* -------------------------------------- */
		
			/* Check if the neighbor node belongs to the same peer group as this node 	*/
			/* Create a horizontal link IG if it belongs to same peer group else store	*/
			/* pnni module id of the border node in nbr's peer group.				  	*/
			neighbor_node_id_ptr = pnni_rte_nbr_node_id_find (nbr_node_proc_record_handle, 
															tdb_ptr->peer_group_id_ptr, &neighbor_pnni_objid);
		
			if (neighbor_node_id_ptr == OPC_NIL)
				{
				/* This nbr node does not belong to the same peer group as this node */
			
				/* Store the nbr peer grp's border node information in a list visible */
				/* to all nodes in this node's peer group.							  */
				nbr_pg_border_node_info_ptr = (PnniT_Border_Node_Info*) op_prg_mem_alloc (sizeof (PnniT_Border_Node_Info));
				nbr_pg_border_node_info_ptr->pnni_objid 			= neighbor_pnni_objid;
				nbr_pg_border_node_info_ptr->remote_port_id			= neighbor_port_id;
				nbr_pg_border_node_info_ptr->local_port_id  		= ith_link;
				nbr_pg_border_node_info_ptr->incoming_raig_lptr 	= pnni_rte_raig_set (vp_desc_ptr->qos_level_aptr);
				
				op_prg_list_insert (tdb_ptr->nbr_grp_border_node_objid_lptr, nbr_pg_border_node_info_ptr, 
															OPC_LISTPOS_TAIL);
			
				if (LTRACE_ACTIVE)
					{
					sprintf (disp_string, "Remote border node port ID is %d with aggr tk %d", neighbor_port_id, 
														port_desc_ptr->aggregation_token);
					op_prg_odb_print_major (disp_string, OPC_NIL);
					}
			
				}
			else
				{
				/* This nbr node belongs to the same peer group as this node */
			
				/* Allocate memory to store Hlink IG for an inside link */
				horz_link_ig_ptr = pnni_rte_link_ig_mem_alloc ();
		
				/* Fill in Horizontal Link IG information */
				horz_link_ig_ptr->nbr_port_id     	 	= neighbor_port_id;
				horz_link_ig_ptr->nbr_node_id_str_ptr	= atm_node_id_string_get (neighbor_node_id_ptr);
				horz_link_ig_ptr->nbr_pg_id_str_ptr  	= lowest_level_peer_grp_id_string;
				horz_link_ig_ptr->aggregation_token  	= port_desc_ptr->aggregation_token;

				horz_link_ig_ptr->edge_data_ptr->local_port_id 	 = ith_link;
				horz_link_ig_ptr->edge_data_ptr->link_condition	 = pnni_rte_link_status_find (atm_state_ptr->port_data.port_array[ith_link].link_id [0]);
				horz_link_ig_ptr->edge_data_ptr->link_type		 = PnniC_Horz_Link;
			
				/* Obtain reference to the admin weight integer array. Each element */
				/* in the array stores admin weights for each service category.		*/
				horz_link_ig_ptr->admin_wt_array	 = port_desc_ptr->admin_weight_array;
			
				/* Buffer_Data is an array of Cell_Buffer DS for cell_buffer_count 			*/
				/* number of times. The Cell_buffer DS contains complete RAIG information.	*/
				horz_link_ig_ptr->outgoing_raig_lptr = pnni_rte_raig_set (vp_desc_ptr->qos_level_aptr);
			
				op_prg_list_insert (tdb_record_ptr->horz_link_info_lptr, horz_link_ig_ptr, OPC_LISTPOS_TAIL);	
			
				/* Increment the counter for number of connected inside links */
				tdb_record_ptr->link_count ++; 
				
				if (LTRACE_ACTIVE)
					{
					sprintf (disp_string, "Horizontal Link IG: Neighbor node name is [%s] thru port id [%d]", 
														horz_link_ig_ptr->nbr_node_id_str_ptr, horz_link_ig_ptr->edge_data_ptr->local_port_id);					
					op_prg_odb_print_major (disp_string, OPC_NIL);
					}
				}
			}
		
		else
			{
			/* ------------------------------------------- */
			/* Fill in Reachability Address IG information */
			/* ------------------------------------------- */
	
			/* Looping through all connected ports to determine if it is a user or network	*/
			/* interface. PNNI protocol will operate on a NETWORK interface only. An USER 	*/
			/* interface will discover neighbor's flat address and register it as an 		*/
			/* hierarchical address.It will also register the local port number to reach the*/
			/* neighbor node (end-station).													*/

			/* Determine if this port is a network or user interface */
			/* intf_type = pnni_rte_interface_type_determine (ith_link, neighbor_node_objid);*/
			
			reachable_address_ig_ptr = pnni_rte_end_station_address_register (ith_link, nbr_atm_state_ptr);
			
			tdb_record_ptr->num_of_connected_end_stations ++;
			
			op_prg_list_insert (tdb_record_ptr->reachability_info_lptr, reachable_address_ig_ptr, OPC_LISTPOS_TAIL);
			
			if (LTRACE_ACTIVE)
				{
				oms_tan_hname_get (neighbor_node_objid, node_name);
				sprintf (disp_string, "Reachable Address IG: End-Station node name is %s", node_name);
				op_prg_odb_print_major (disp_string, OPC_NIL);
				}
			}
		}

	
	
	/* Insert Topology DB record into nodal info hash table */
	prg_string_hash_table_item_insert (tdb_ptr->nodal_info_htable_ptr, lowest_level_node_id_string, 
									   tdb_record_ptr, &dummy);
		
	FOUT;
	}


static Compcode
pnni_rte_lgn_instantiate (void)
	{
	char*  				lgn_level_peer_grp_id_string = OPC_NIL;
	char* 				child_level_peer_grp_id_string = OPC_NIL;
	PnniT_Djk_TDB*		lgn_level_tdb_ptr  = OPC_NIL;
	PnniT_Djk_TDB*  	child_level_tdb_ptr = OPC_NIL;
	Compcode			lgn_instantiated_flag = OPC_COMPCODE_FAILURE;
	int					level_num = OPC_INT_UNDEF;
	
	/** This function is used to instantiate LGN processes. A node cannot be **/
	/** LGN for a peer group if it is not a PGL in its child peer group. If  **/
	/** this node is found to be capable of being a LGN at any configured    **/
	/** level, create LGN info in its TDB instance.							 **/
	FIN (pnni_rte_lgn_instantiate ());
	
	if (atm_address_info_sptr->level_count <= 1)
		{
		/* There are no higher levels configured for this node */
		FRET (OPC_COMPCODE_FAILURE);
		}

	/* Loop from the lowest level to the last but one highest level and spawn	*/
	/* LGNs if needed. The highest level cannot spawn LGNs.						*/
	for (level_num = 0; level_num < atm_address_info_sptr->level_count - 1; level_num++)
		{
		/* Check if this node is configured to be a PGL at a given level */
		if (*(atm_address_info_sptr->level_info->pgl_status_ptr + level_num) == OPC_TRUE)
			{
			/* Get the Peer Group ID string which will be used as a key to index TDB of LGN */
			lgn_level_peer_grp_id_string = atm_peer_group_id_string_get (atm_peer_group_id_ptr_array [level_num + 1]);

			/* Create a TDB for this higher level Peer Group if not created yet. */
			lgn_level_tdb_ptr = pnni_rte_tdb_create (lgn_level_peer_grp_id_string, atm_peer_group_id_ptr_array [level_num + 1], PNNIC_LEVEL_HI);
				
			/* Get the Peer Group ID of the child level peer group */
			child_level_peer_grp_id_string = atm_peer_group_id_string_get (atm_peer_group_id_ptr_array [level_num]);
				
			/* Obtain TDB of the child level peer group */
			child_level_tdb_ptr = (PnniT_Djk_TDB*) prg_string_hash_table_item_get (gbl_tdb_hash_table_ptr, child_level_peer_grp_id_string);
			
			/* Free the string	*/
			op_prg_mem_free (child_level_peer_grp_id_string);
			
			if (child_level_tdb_ptr->pgl_node_id_str_ptr == OPC_NIL)
				{
				/* Initialize TDB variables of the LGN */
				pnni_rte_lgn_tdb_initialize (lgn_level_tdb_ptr, child_level_tdb_ptr, level_num + 1, 
												lgn_level_peer_grp_id_string);
					
				/* Set a flag even if one LGN is instantiated */
				lgn_instantiated_flag = OPC_COMPCODE_SUCCESS;
				}
			else
				{
				/* Free the string	*/
				op_prg_mem_free (lgn_level_peer_grp_id_string);
				
				break;
				}
			}
		else
			{
			/* The node is not a leader at this level	*/
			/* It cannot be a leader at any higher		*/
			/* levels of the hierarchy.					*/
			break;
			}
		}
	
	FRET (lgn_instantiated_flag);
	}
	

 static Ici*
 pnni_rte_nhl_create  (void)
	 {
	 PnniT_Djk_TDB*			tdb_ptr = OPC_NIL;
	 PnniT_Nhl_Info*		nhl_ptr = OPC_NIL;
	 List*					nhl_lptr= OPC_NIL;
	 Ici*					nhl_ici_ptr = OPC_NIL;
	 char					disp_string [128] ="\0";
	 
	 /** This function is used to create an ICI **/
	 /** which will be used as NHL.				**/
	 FIN (pnni_rte_nhl_create  (void));
	 
	 
     if ((hrchy_imbalanced) && (nhl_sent_already))
         {
         if (op_prg_odb_ltrace_active ("pnni_rte"))
             {
             /* An hierarchically imbalanced node can also be a PGL */
             /* It would have sent a NHL as a PGL and it can be     */
             /* requested to send a NHL for a second time as it is  */
             /* hierarchically imbalanced.							*/
             op_prg_odb_print_major ("NHL already sent when hrchy imbalanced", OPC_NIL);
             }
         FRET (OPC_NIL);
         }

	 /* Set the flag */
     nhl_sent_already = OPC_TRUE;

	 /* Obtain reference to the lowest level TDB */
     tdb_ptr = lowest_level_tdb_ptr;

	 /* Create an empty list to store the higher level binding information */
	 nhl_lptr = op_prg_list_create ();
	 
	 if ((hrchy_imbalanced) && (LTRACE_ACTIVE))
		 {
		 op_prg_odb_print_major ("Hierarchy Imbalanced", OPC_NIL);
		 }
	 
	 /* Allocate memory and initialize a NHL DS */ 
	 nhl_ptr = (PnniT_Nhl_Info*) pnni_rte_nhl_mem_alloc ();
	 nhl_ptr->lgn_pg_id_str_ptr   = lowest_level_peer_grp_id_string;
	 nhl_ptr->lgn_node_id_str_ptr = lowest_level_node_id_string;
 
	 /* Insert this DS into the list */
	 op_prg_list_insert (nhl_lptr, nhl_ptr, OPC_LISTPOS_TAIL);

	 while (tdb_ptr != OPC_NIL && tdb_ptr->pgl_pg_id_str_ptr != OPC_NIL) 
		 {			 
		 /* Allocate memory and initialize a NHL DS */ 
		 nhl_ptr = (PnniT_Nhl_Info*) pnni_rte_nhl_mem_alloc ();
		 nhl_ptr->lgn_pg_id_str_ptr   = tdb_ptr->pgl_pg_id_str_ptr;
		 nhl_ptr->lgn_node_id_str_ptr = tdb_ptr->pgl_node_id_str_ptr;
		 
		 /* Insert this DS into the list */
		 op_prg_list_insert (nhl_lptr, nhl_ptr, OPC_LISTPOS_TAIL);
		 
		 if (LTRACE_ACTIVE)
			 {
			 sprintf (disp_string, "NHL IG: Hi Level PG ID is %s", nhl_ptr->lgn_pg_id_str_ptr);
			 op_prg_odb_print_minor (disp_string, OPC_NIL);
			 }
			 
		 /* Obtain reference to next higher level TDB */
		 tdb_ptr = (PnniT_Djk_TDB*) prg_string_hash_table_item_get (gbl_tdb_hash_table_ptr, nhl_ptr->lgn_pg_id_str_ptr);
		 }
	 
	 /* Create a NHL ICI */
	 nhl_ici_ptr = op_ici_create ("pnni_nhl_ici");
	 
	 /* Insert the list into the ICI */
	 op_ici_attr_set (nhl_ici_ptr, "nodal_hierarchy_list", nhl_lptr);
	 
	 FRET (nhl_ici_ptr);
	 }

 
static void
pnni_rte_nbr_pg_border_node_inform (Ici* nhl_ici_ptr)
	{
	int							num_nbr_border_nodes, node_count;
	PnniT_Border_Node_Info*		border_node_info_ptr = OPC_NIL;
	char						disp_str [128] = "\0";
	
	/** This function sends remote interrupts to border nodes **/
	/** of all neighboring peer groups.						  **/
	FIN (pnni_rte_nbr_pg_border_node_inform (nhl_ici_ptr));
	
	num_nbr_border_nodes = op_prg_list_size (lowest_level_tdb_ptr->nbr_grp_border_node_objid_lptr);

	if (LTRACE_ACTIVE)
		{
		sprintf (disp_str, "Sending NHL Interrupts to %d border nodes", num_nbr_border_nodes);
		op_prg_odb_print_major (disp_str, OPC_NIL);
		}		
	
	for (node_count = 0; node_count < num_nbr_border_nodes; node_count ++)
		{
		border_node_info_ptr = (PnniT_Border_Node_Info*) op_prg_list_access (lowest_level_tdb_ptr->nbr_grp_border_node_objid_lptr, node_count);

		op_ici_install (nhl_ici_ptr);

		/* The port_id is that Port number thru which the */
		/* border node is attached to this peer group	  */
		
		/* This information changes for every border node.*/
		/* Hence we send forced interrupt.			  	  */ 
		op_ici_attr_set (nhl_ici_ptr, "remote_port_id", border_node_info_ptr->remote_port_id);
		op_ici_attr_set (nhl_ici_ptr, "incoming_qos_level_list_ptr", border_node_info_ptr->incoming_raig_lptr);
		
		if (LTRACE_ACTIVE)
			{
			sprintf (disp_str, "Remote border node port ID is %d", border_node_info_ptr->remote_port_id);

			op_prg_odb_print_major (disp_str, OPC_NIL);
			}

		
		op_intrpt_force_remote (PNNIC_NHL_INTRPT, border_node_info_ptr->pnni_objid);
		}
	
	FOUT;
		
	}
 
static void
pnni_rte_uplink_create (Ici* nhl_ici_ptr)
	{
	List* 						nhl_lptr = OPC_NIL;
	PnniT_Nhl_Info* 			nhl_ptr = OPC_NIL;
	int							nhl_size = OPC_INT_UNDEF, listpos = OPC_INT_UNDEF;
	char* 						pg_id_str = OPC_NIL;
	char*						node_id_str = OPC_NIL;
	PnniT_Djk_TDB*				tdb_ptr = OPC_NIL;
	PnniT_Djk_TDB_Record*		tdb_rec_ptr = OPC_NIL;
	int							local_port_id = OPC_INT_UNDEF;
	PnniT_Link_IG*				uplink_ig_ptr = OPC_NIL;
	PnniT_Uplink_Inducer_Info*	uplink_inducer_ptr = OPC_NIL;
	char						disp_str [128] = "\0", disp_str1 [128] = "\0";
	Boolean						uplink_created = OPC_FALSE;
	List*						uplink_stack_lptr = OPC_NIL;
	Boolean						physical_level = OPC_FALSE;
	List*						incoming_qos_level_list_ptr = OPC_NIL;
	Boolean						create_induced_uplink_flag = OPC_TRUE;
	int							aggregation_token = OPC_INT_UNDEF;
	int*						admin_wt_array = OPC_NIL;
	AtmT_Port_Desc*				port_desc_ptr = OPC_NIL;
	AtmT_VP_Desc*				outgoing_vp_desc_ptr = OPC_NIL;
	int							link_count = OPC_INT_UNDEF, link_index = OPC_INT_UNDEF;
	PnniT_Link_IG*				link_record_ptr = OPC_NIL;
	List*						outgoing_qos_level_list_ptr = OPC_NIL;
	Objid						pgl_mod_objid	= OPC_OBJID_NULL;
	
	/* A border node receives NHL interrupt. Use NHL info to find */
	/* common parent peer groups and create uplinks to all of them*/
	FIN (pnni_rte_uplink_create (nhl_ici_ptr));
	
    if (op_ici_attr_get (nhl_ici_ptr, "nodal_hierarchy_list", &nhl_lptr) == OPC_COMPCODE_FAILURE)
		pnni_rte_error ("Unable to obtain nodal hierarchy list from NHL ICI", OPC_NIL, OPC_NIL);
	

	/* Obtain my_port_id to reach the LGN */
	if (op_ici_attr_get (nhl_ici_ptr, "remote_port_id", &local_port_id) == OPC_COMPCODE_FAILURE)
		pnni_rte_error ("Unable to obtain remote port id from NHL ICI", OPC_NIL, OPC_NIL);
	
	if (LTRACE_ACTIVE)
		{
		sprintf (disp_str, "Local node's port ID is %d", local_port_id);
		op_prg_odb_print_major (disp_str, OPC_NIL);
		}

	/* Obtain the incoming VP Description */
	if (op_ici_attr_get (nhl_ici_ptr, "incoming_qos_level_list_ptr", &incoming_qos_level_list_ptr) == OPC_COMPCODE_FAILURE)
		pnni_rte_error ("Unable to obtain incoming resource availability information from NHL ICI", OPC_NIL, OPC_NIL);
	
	nhl_size = op_prg_list_size (nhl_lptr);

	if (LTRACE_ACTIVE)
		{
		op_prg_odb_print_major ("Received NHL Interrupt", OPC_NIL);
		}
	
	for (listpos = 0; listpos < nhl_size; listpos++)
		{
		/* Loop thru NHL to find a common parent peer group */
		nhl_ptr = (PnniT_Nhl_Info*) op_prg_list_access (nhl_lptr, listpos);

		/* Comparison starts from lowest level as this node can be a peer to a LGN */
		tdb_ptr 			= lowest_level_tdb_ptr;
		pg_id_str 			= lowest_level_peer_grp_id_string;		
		node_id_str 		= lowest_level_node_id_string;
		pgl_mod_objid		= lowest_level_tdb_ptr->pgl_pnni_module_objid;
		physical_level 		= OPC_TRUE;
		uplink_stack_lptr 	= op_prg_list_create ();
		
		while (1)
			{
			tdb_rec_ptr = (PnniT_Djk_TDB_Record*) prg_string_hash_table_item_get 
																(tdb_ptr->nodal_info_htable_ptr, node_id_str);
			
			/* Loop thru the TDB of this node's LGNs to find a match */
			if (!strcmp (pg_id_str, nhl_ptr->lgn_pg_id_str_ptr))
				{
				/* A common parent peer group has been identified */
				
				if (physical_level)
					{
					port_desc_ptr = &atm_state_ptr->port_data.port_array [local_port_id];
					aggregation_token = port_desc_ptr->aggregation_token;
					admin_wt_array	  = port_desc_ptr->admin_weight_array;
					outgoing_vp_desc_ptr = &port_desc_ptr->vp_data.vp_array [AMSC_ATM_DEFAULT_VPI];
					outgoing_qos_level_list_ptr = pnni_rte_raig_set (outgoing_vp_desc_ptr->qos_level_aptr);
					link_count = op_prg_list_size (tdb_rec_ptr->horz_link_info_lptr);
					
					/* If this node's physical level is the same as that of LGN in NHL */
					/* we have imbalance in hierarchy. We need to send NHL interrupt   */
					/* to the border nodes of neighboring peer groups. An uplink is not*/
					/* created as physical level node is a peer to LGN.				   */
					
					/* Check is there already exists a horizontal link between the 		*/
					/* physical node and lgn.											*/
					pnni_rte_lgn_hlink_element_create (tdb_rec_ptr, outgoing_qos_level_list_ptr, nhl_ptr, 
													   local_port_id, aggregation_token, admin_wt_array, OPC_NIL);
					
					/* Set a flag to indicate that this lowest-level node is a peer to LGN */
					hrchy_imbalanced = OPC_TRUE;
					
					FOUT;
					}
					
				uplink_ig_ptr = pnni_rte_uplink_element_create (nhl_ptr, incoming_qos_level_list_ptr, local_port_id, 
											lowest_level_tdb_ptr, lowest_level_node_id_string, PnniC_Up_Link, OPC_NIL);
				
				/* Send interrupts to PGLs to create hlink between LGNs in the common peer group */
				pnni_rte_pgl_inform (nhl_ptr, pg_id_str, local_port_id, pgl_mod_objid, uplink_ig_ptr);

				/* Set a flag to stop searching for more common peer groups */
				uplink_created = OPC_TRUE;
								
				/* Break out of WHILE loop */
				break;
				}
			else
				{
				if (tdb_ptr->pgl_pg_id_str_ptr == OPC_NIL)
					{
					/* There are'nt any higher levels */
					/* Break out of the WHILE loop.	  */
					break;
					}
				
				if (tdb_ptr != lowest_level_tdb_ptr)
					{
					/* Start stacking up the TDBs being traversed while attempting	*/
					/* to find a common parent peer group. This stack will be used 	*/
					/* to create induced uplinks. Stack will contain TDBs from all	*/
					/* levels except the TDB of the common peer group and phy.level	*/
					uplink_inducer_ptr = (PnniT_Uplink_Inducer_Info*) op_prg_mem_alloc (sizeof (PnniT_Uplink_Inducer_Info));
					uplink_inducer_ptr->interim_lgn_tdb_ptr = tdb_ptr;
					uplink_inducer_ptr->interim_lgn_node_id = node_id_str;
					uplink_inducer_ptr->interim_lgn_tdb_rec_ptr = tdb_rec_ptr;
					op_prg_list_insert (uplink_stack_lptr, uplink_inducer_ptr, OPC_LISTPOS_TAIL);
					}
				
				/* There are higher level peer groups 			  */
				/* Obtain a reference to the TDB of an higher LGN */
				pg_id_str 		= tdb_ptr->pgl_pg_id_str_ptr;				
				node_id_str		= tdb_ptr->pgl_node_id_str_ptr;		
				pgl_mod_objid	= tdb_ptr->pgl_pnni_module_objid;
				physical_level 	= OPC_FALSE;
				tdb_ptr 		= (PnniT_Djk_TDB*) prg_string_hash_table_item_get (gbl_tdb_hash_table_ptr,
																		pg_id_str);	
				
				}
			
			} /* end of while loop */
		
		if (uplink_created)
			{
			/* Check if there are any induced uplinks to be created */
			while (op_prg_list_size (uplink_stack_lptr) > 0)
				{
				/* Pop the uplink inducer information */
				uplink_inducer_ptr = (PnniT_Uplink_Inducer_Info*) op_prg_list_remove (uplink_stack_lptr, OPC_LISTPOS_TAIL);
				
				/* Obtain reference to TDB and node ID for indexing the record */
				tdb_ptr 	= uplink_inducer_ptr->interim_lgn_tdb_ptr;
				node_id_str = uplink_inducer_ptr->interim_lgn_node_id;
				tdb_rec_ptr = uplink_inducer_ptr->interim_lgn_tdb_rec_ptr;
				
				link_count = op_prg_list_size (tdb_rec_ptr->uplink_info_lptr);
				
				/* Check is there already exists a induced uplink link between the lgn's*/
				/* Update constituent link for each of the induced uplink to nbr LGN.	*/
				for (link_index = 0; link_index < link_count; link_index++)
					{	
					link_record_ptr = (PnniT_Link_IG *) op_prg_list_access (tdb_rec_ptr->uplink_info_lptr, link_index);
			
					/* Check if an induced uplink exists between the LGNs */
					if (!strcmp (nhl_ptr->lgn_node_id_str_ptr, link_record_ptr->nbr_node_id_str_ptr))
						{
						port_desc_ptr = &atm_state_ptr->port_data.port_array [local_port_id];
						aggregation_token = port_desc_ptr->aggregation_token;
							
						/* Check whether the aggregation tokens are the same. We create only one link  	*/
						/* for each aggregation token. For different values of aggregation tokens, we 	*/
						/* will create new link's between the nodes.									*/
						if (aggregation_token == link_record_ptr->aggregation_token)
							{
							outgoing_vp_desc_ptr = &port_desc_ptr->vp_data.vp_array [AMSC_ATM_DEFAULT_VPI];
							outgoing_qos_level_list_ptr = pnni_rte_raig_set (outgoing_vp_desc_ptr->qos_level_aptr);
								
							/* Add a new element to the constituent links array	*/
							pnni_rte_constituent_links_update (link_record_ptr, nhl_ptr->lgn_node_id_str_ptr, uplink_ig_ptr);
							
							/* Compare the VP Desc of the new link that needs to be created and the existing link	*/
							pnni_rte_vp_desc_compare (outgoing_qos_level_list_ptr, link_record_ptr->outgoing_raig_lptr, 
													  port_desc_ptr->admin_weight_array, link_record_ptr->admin_wt_array);
							pnni_rte_vp_desc_compare (incoming_qos_level_list_ptr, link_record_ptr->incoming_raig_lptr, 
													  port_desc_ptr->admin_weight_array, link_record_ptr->admin_wt_array);
								
							create_induced_uplink_flag = OPC_FALSE;
							
							if (LTRACE_ACTIVE)
								{
								sprintf (disp_str, "Induced Uplink IG from %s to Upnode %s in peer group %s", 
												node_id_str, link_record_ptr->nbr_node_id_str_ptr,
												link_record_ptr->nbr_pg_id_str_ptr);
		
								sprintf (disp_str1, "abstracts [%d] links with aggregation token %d", 
												link_record_ptr->constituent_links_count, aggregation_token);

								op_prg_odb_print_minor (disp_str, disp_str1, OPC_NIL);		
								}
							
							break;
							}
						}
					}
				
				if (create_induced_uplink_flag)
					{
					/* Create induced uplinks from LGN (node_id_str) to the upnode specified in NHL */
					pnni_rte_uplink_element_create (nhl_ptr, incoming_qos_level_list_ptr, local_port_id, 
						 							tdb_ptr, node_id_str, PnniC_Induced_Up_Link, uplink_ig_ptr);
					}
				
				/* Reset the flag	*/
				create_induced_uplink_flag = OPC_TRUE;
				}
			
			/* Once a common peer group has been identified */
			/* and uplinks created, ignore all higher common*/
			/* peer groups.									*/
			
			/* Break out of the FOR loop */	
			break;
			}
		else
			{
			/* Free the memory used by Uplink Inducer Stack information */
			while (op_prg_list_size (uplink_stack_lptr) > 0)
				op_prg_list_remove (uplink_stack_lptr, OPC_LISTPOS_TAIL);
			
			/* Free the memory used by the stack itself */
			op_prg_mem_free (uplink_stack_lptr);
			}
		
		} /* end of FOR loop for listpos */
	
	FOUT;
	}


static void
pnni_rte_node_failure_recovery_handle (PnniT_Intrpt_Type intrpt_type)
	{
	int					count = OPC_INT_UNDEF;
	int					port_count = OPC_INT_UNDEF;
	AtmT_Port_Desc*		port_desc_ptr = OPC_NIL;
	
	/* This function handles node failure and recovery. It sets the condition	*/
	/* of all links connected to it based on the intrpt_type and recalculates	*/
	/* the qos level bandwidths for aggregated links.							*/
	FIN (pnni_rte_node_failure_recovery_handle (PnniT_Intrpt_Type intrpt_type));
	
	port_count = atm_state_ptr->port_data.port_count;
	
	/* Go through all the connected ports in this node	*/
	for (count = 0; count < port_count; count++)
		{
		port_desc_ptr = &atm_state_ptr->port_data.port_array [count];
		
		if (port_desc_ptr != OPC_NIL)
			{
		 	/* Port is connected to a link.		*/
			if (intrpt_type == PnniC_Node_Fail)
				{
				/* Fail all links connected to this node	*/
				pnni_rte_link_failure_recovery_handle (count, PnniC_Link_Fail, OPC_TRUE);
				}
			else
				{
				/* Recover all links connected to this node	*/
				pnni_rte_link_failure_recovery_handle (count, PnniC_Link_Rec, OPC_TRUE);
				}
			}
		}
	
	FOUT;
	}
	

static void
pnni_rte_link_failure_recovery_handle (int port_num, PnniT_Intrpt_Type intrpt_type, Boolean node_failure)
	{
	PnniT_Djk_TDB*					tdb_ptr = OPC_NIL;
	PnniT_Djk_TDB_Record*			tdb_rec_ptr = OPC_NIL;
	char*							node_id_str = OPC_NIL;
	char*							pg_id_str = OPC_NIL;
	Boolean							physical_level;
	char*							link_upnode_id_str_ptr = OPC_NIL;
	Boolean							fail_recover_next_level = OPC_FALSE;
	int								map_index;
	PnniT_End_Stn_Info*				end_stn_map_ptr = OPC_NIL;
	
	/* This function handles link failure-recovery. It sets the conditions of the 	*/
	/* links and recalculates the qos level bandwidths for aggregated links.		*/
	FIN (pnni_rte_link_failure_recovery_handle (int port_num, PnniT_Intrpt_Type intrpt_type, Boolean node_failure));
	
	tdb_ptr = lowest_level_tdb_ptr;
	node_id_str = lowest_level_node_id_string;
	pg_id_str = lowest_level_peer_grp_id_string;
	physical_level = OPC_TRUE;
	
	while (1)
		{
		/* Access the TDB Record	*/
		tdb_rec_ptr = (PnniT_Djk_TDB_Record*) prg_string_hash_table_item_get 
																(tdb_ptr->nodal_info_htable_ptr, node_id_str);
		
		if (physical_level)
			{			
			/** --------------------------------------------------------**/			
			/**	Update link conditions for the physical layer. 			**/
			/** Physical layer links include inside horizontal links, 	**/
			/** uplinks and links to end stations.						**/
			/** --------------------------------------------------------**/
			
			/* Update link conditions for physical level horizontal links */
			pnni_rte_link_failure_recovery_update (port_num, tdb_rec_ptr->horz_link_info_lptr, 
													physical_level, intrpt_type, OPC_NIL);
			
			/* Update condition of uplinks from the lowest level */
			link_upnode_id_str_ptr = pnni_rte_link_failure_recovery_update (port_num, tdb_rec_ptr->uplink_info_lptr, 
															physical_level, intrpt_type, OPC_NIL);
			
			/* Update the condition of last mile link if there are any */
			for (map_index = 0; map_index < op_prg_list_size (gbl_end_station_address_map_list_ptr); map_index++)
				{
				end_stn_map_ptr = (PnniT_End_Stn_Info*) 
									op_prg_list_access (gbl_end_station_address_map_list_ptr, map_index);
				
				/* Check if there is an entry for this node and failed port */
				if ((end_stn_map_ptr->ntwk_node_objid == pnni_node_id) &&
					(end_stn_map_ptr->port_id == port_num))
					{
					end_stn_map_ptr->link_condition = 
						(intrpt_type == PnniC_Link_Fail) ? PnniC_Link_Condition_Down:PnniC_Link_Condition_Up;

					}
				}
			}
		else
			{
			if (link_upnode_id_str_ptr != OPC_NIL)
				{
				/* If a uplink failed, LGN horizontal links and	*/
				/* induced uplinks at higher levels need to be	*/
				/* updated also.								*/
				pnni_rte_link_failure_recovery_update (port_num, tdb_rec_ptr->uplink_info_lptr, 
										OPC_FALSE, intrpt_type, link_upnode_id_str_ptr);

				pnni_rte_link_failure_recovery_update (port_num, tdb_rec_ptr->horz_link_info_lptr, 
					 					OPC_FALSE, intrpt_type, link_upnode_id_str_ptr);
				
				}
			}
		
		/* If we are failing links due to node failure, we need to set the condition of the nodes.*/
		if ((node_failure) && ((physical_level) || (fail_recover_next_level)))
			{
			if (intrpt_type == PnniC_Link_Fail)
				{
				tdb_rec_ptr->nodal_ig_ptr->vertex_data_ptr->node_condition = PnniC_Node_Inactive;
				}
			else
				{
				tdb_rec_ptr->nodal_ig_ptr->vertex_data_ptr->node_condition = PnniC_Node_Active;
			   	}
			}
		
		/* Check whether we need to fail the higher node at the next level when we receive a node	*/
		/* failure. Higher level node is only failed if this node is the PGL.						*/
		if ((node_failure) && (tdb_ptr->pgl_pnni_module_objid == pnni_module_id))
			{
			fail_recover_next_level = OPC_TRUE;
			}
		else
			{
			fail_recover_next_level = OPC_FALSE;
			}
			
		if (tdb_ptr->pgl_node_id_str_ptr == OPC_NIL)
			{
			/* There are no more higher levels	*/
			break;
			}
		else
			{
			/* Access the TDB record of the next higher level	*/
			pg_id_str 		= tdb_ptr->pgl_pg_id_str_ptr;				
			node_id_str		= tdb_ptr->pgl_node_id_str_ptr;		
			physical_level 	= OPC_FALSE;
			tdb_ptr 		= (PnniT_Djk_TDB*) prg_string_hash_table_item_get (gbl_tdb_hash_table_ptr,
																					pg_id_str);
			}
		}
	
	FOUT;
	}
	

static void
pnni_rte_qos_level_changes_update (void)
	{
	char*							node_id_str = OPC_NIL;
	char*							pg_id_str = OPC_NIL;	
	int								size = OPC_INT_UNDEF;
	int								count = OPC_INT_UNDEF;
	PnniT_Link_IG*					uplink_ig_ptr = OPC_NIL;
	PnniT_Link_IG*					hlink_ig_ptr = OPC_NIL;
	PnniT_Djk_TDB*					tdb_ptr = OPC_NIL;
	PnniT_Djk_TDB_Record*			tdb_rec_ptr = OPC_NIL;
	
	/** This function updates the changes in the qos level bandwidths	**/
	/** on the ports at all higher level aggregated links.				**/
	FIN (pnni_rte_qos_level_changes_update (void));
	
	/* As this update needs to be done for higher levels only, we will */
	/* start an indefinite loop from first higher level if one exists. */
	node_id_str 	= lowest_level_tdb_ptr->pgl_node_id_str_ptr;
	pg_id_str 		= lowest_level_tdb_ptr->pgl_pg_id_str_ptr;
	

	if (pg_id_str == OPC_NIL)
		{
		/* Do nothing */
		FOUT;
		}
	else
		{
		/* Obtain reference to the TDB of the first parent level */
		tdb_ptr = (PnniT_Djk_TDB*) prg_string_hash_table_item_get (gbl_tdb_hash_table_ptr, pg_id_str);
		}
	
	while (1)
		{
		/* Access the TDB Record	*/
		tdb_rec_ptr = (PnniT_Djk_TDB_Record*) prg_string_hash_table_item_get 
														(tdb_ptr->nodal_info_htable_ptr, node_id_str);
		
		/* Update QoS levels for induced uplinks */
		if (tdb_rec_ptr->uplink_info_lptr != OPC_NIL)
			{
			size = op_prg_list_size (tdb_rec_ptr->uplink_info_lptr);
		
			for (count = 0; count < size; count++)
				{
				uplink_ig_ptr = (PnniT_Link_IG *) op_prg_list_access (tdb_rec_ptr->uplink_info_lptr, count);
			
				pnni_rte_aggregated_link_update (uplink_ig_ptr);
				}
			}
		
		/* Update QoS levels for LGN horizontal links */
		if (tdb_rec_ptr->horz_link_info_lptr != OPC_NIL)
			{
			size = op_prg_list_size (tdb_rec_ptr->horz_link_info_lptr);
			
			for (count = 0; count < size; count++)
				{
				hlink_ig_ptr = (PnniT_Link_IG *) op_prg_list_access (tdb_rec_ptr->horz_link_info_lptr, count);
				
				pnni_rte_aggregated_link_update (hlink_ig_ptr);
				}
			}
		
		/* Check if there are higher levels to this node */
		if (tdb_ptr->pgl_node_id_str_ptr == OPC_NIL)
			{
			/* There are no more higher levels	*/
			break;
			}
		else
			{
			/* Access the TDB record of the next higher level	*/
			pg_id_str 		= tdb_ptr->pgl_pg_id_str_ptr;				
			node_id_str		= tdb_ptr->pgl_node_id_str_ptr;		
			tdb_ptr 		= (PnniT_Djk_TDB*) prg_string_hash_table_item_get (gbl_tdb_hash_table_ptr,
																					pg_id_str);
			}
		
		} /* end of while */
	
	FOUT;
	}
				

static void
pnni_rte_pgl_prio_set (void)
	{
	int							row_count;
	int							level_id, group_id, pgl_prio;
	char						*level_id_str = OPC_NIL, *group_id_str = OPC_NIL;
	PrgT_String_Hash_Table*		group_id_htable_ptr = OPC_NIL;
	List*						pgl_info_lptr = OPC_NIL;
	PnniT_PGL_Info*				pgl_info_ptr = OPC_NIL;
	void*						old_ptr = OPC_NIL;
	
	/** This function stores the list of PGL priorities	**/
	/** of a node at all levels it is represented in.	**/
	FIN (pnni_rte_pgl_prio_set (void));
	
	if (atm_address_info_sptr->level_count > 1)
		{
		for (row_count = 0; row_count < atm_address_info_sptr->level_count; row_count++)
			{
			level_id = *(atm_address_info_sptr->level_info->level_id_ptr + row_count);
			group_id = *(atm_address_info_sptr->level_info->group_id_ptr + row_count);
			pgl_prio = *(atm_address_info_sptr->level_info->pgl_priority_ptr + row_count);
			
			level_id_str = pnni_rte_int_to_str_get (level_id);
			group_id_str = pnni_rte_int_to_str_get (group_id);
			
			/* Get the hash table entry for this level	*/
			group_id_htable_ptr = (PrgT_String_Hash_Table*) prg_string_hash_table_item_get (gbl_pgl_prio_htable_ptr, level_id_str);
			
			if (group_id_htable_ptr == OPC_NIL)
				{
				group_id_htable_ptr = (PrgT_String_Hash_Table*) prg_string_hash_table_create (20, 20);
				prg_string_hash_table_item_insert (gbl_pgl_prio_htable_ptr, level_id_str, group_id_htable_ptr, &old_ptr);
				}
		
			/* Get the hash table entry for this group	*/
			pgl_info_lptr = (List*) prg_string_hash_table_item_get (group_id_htable_ptr, group_id_str);
			
			if (pgl_info_lptr == OPC_NIL)
				{
				/* There does not exist an entry for this group ID at this level	*/
				/* Create a list to store the priorities of all nodes in this		*/
				/* group and insert the list in the hash table.						*/
				pgl_info_lptr = op_prg_list_create ();
				prg_string_hash_table_item_insert (group_id_htable_ptr, group_id_str, pgl_info_lptr, &old_ptr);
				}
		
			/* Insert the PGL priority for this node at this level in the list	*/
			pgl_info_ptr = pnni_rte_pgl_info_mem_alloc ();
			pgl_info_ptr->atm_address_info_array = atm_address_info_sptr;
			pgl_info_ptr->pgl_prio = pgl_prio;
			pgl_info_ptr->index = row_count;
		
			/* Insert the PGL priority in the sorted list	*/
			/* The head of the list contains the node with	*/
			/* the highest leadeship priority.				*/
			op_prg_list_insert_sorted (pgl_info_lptr, pgl_info_ptr, pnni_rte_pgl_prio_sort);
			}
		}
	
	FOUT;
	}


static void
pnni_rte_pgl_compute (void)
	{
	List*						level_keys_lptr = OPC_NIL;
	List*						group_keys_lptr = OPC_NIL;
	char						*level_key = OPC_NIL, *group_key = OPC_NIL;
	PrgT_String_Hash_Table*		group_id_htable_ptr = OPC_NIL;
	int							count, size, num_levels, num_groups, num, num_nodes;
	List*						pgl_info_lptr = OPC_NIL;
	PnniT_PGL_Info*				pgl_info_ptr = OPC_NIL;
	
	/** This function sets the peer group leader	**/
	/** in each group at every level.				**/
	FIN (pnni_rte_pgl_compute (void));
	
	/* Get the number of levels	*/
	level_keys_lptr = prg_string_hash_table_keys_get (gbl_pgl_prio_htable_ptr);
	
	/* num_levels = op_prg_list_size (level_keys_lptr); */
	
	
	/* Do not set the highest level PGL				*/
	/* Sort the list of keys so that the list is 	*/
	/* sorted from the lowest level to the highest	*/
	/* op_prg_list_sort (level_keys_lptr, pnni_rte_level_key_list_sort); */
	
	num_levels = op_prg_list_size (level_keys_lptr);
	
	for (count = 0; count < num_levels; count++)
		{
		level_key = (char*) op_prg_list_access (level_keys_lptr, count);
		
		/* Get the hash table entry for this level	*/
		group_id_htable_ptr = (PrgT_String_Hash_Table*) prg_string_hash_table_item_get (gbl_pgl_prio_htable_ptr, level_key);

		/* Get the number of groups at this level	*/
		group_keys_lptr = prg_string_hash_table_keys_get (group_id_htable_ptr);
		
		num_groups = op_prg_list_size (group_keys_lptr);
		
		for (size = 0; size < num_groups; size++)
			{
			group_key = (char*) op_prg_list_access (group_keys_lptr, size);
			
			/* Get the hash table entry for this group	*/
			pgl_info_lptr = (List*) prg_string_hash_table_item_get (group_id_htable_ptr, group_key);
			
			num_nodes = op_prg_list_size (pgl_info_lptr);
			
			for (num = 0; num < num_nodes; num++)
				{
				/* Set the leader in this group at this level	*/
				/* The node with the highest leadership			*/
				/* priority is at the head of the list.			*/
				pgl_info_ptr = (PnniT_PGL_Info*) op_prg_list_access (pgl_info_lptr, num);
				
				/* For all logical levels, check if the node is	*/
				/* a leader at its lower level.					*/
				if (pgl_info_ptr->index != 0)
					{
					/* Check if the node is a leader at its		*/
					/* lower level.								*/
					if (*(pgl_info_ptr->atm_address_info_array->level_info->pgl_status_ptr + (pgl_info_ptr->index - 1)) != OPC_TRUE)
						{
						/* This node is not a leader at its		*/
						/* lower level peer group. Hence it		*/
						/* cannot be leader in this higher		*/
						/* level. Look at other nodes in this	*/
						/* group to elect leader.				*/
						continue;
						}
					else
						{
						/* Set this node to be the leader in this group	*/
						/* at this level if its a leader at its lower	*/
						/* level peer groups.							*/
						*(pgl_info_ptr->atm_address_info_array->level_info->pgl_status_ptr + pgl_info_ptr->index) = OPC_TRUE;
						
						/* The node with the highest priority that is	*/
						/* the leader at its lower level has been set.	*/
						/* Break out of the loop for this peer group.	*/
						break;
						}
					}
				else
					{
					/* Set this node to be the leader in this group	*/
					/* at this level if its a leader at its lower	*/
					/* level peer groups.							*/
					*(pgl_info_ptr->atm_address_info_array->level_info->pgl_status_ptr + pgl_info_ptr->index) = OPC_TRUE;
					
					/* The node with the highest priority that is	*/
					/* the leader at its lower level has been set.	*/
					/* Break out of the loop for this peer group.	*/
					break;
					}
				}
			}
		/* Free hash key list */
		op_prg_list_free (group_keys_lptr);
		op_prg_mem_free (group_keys_lptr);
		}
	/* Free hash key list */
	op_prg_list_free (level_keys_lptr);
	op_prg_mem_free (level_keys_lptr);
		
	FOUT;
	}


	
			/**********************************************************/
			/*                                                        */
			/* 					SUPPORT FUNCTIONS					  */
			/*------------------------------------------------------- */
			/* 			(Functions called by main functions)          */
			/**********************************************************/

static PnniT_Node_Condition
pnni_rte_node_condition_determine (Objid node_objid)
	{
	Boolean 	node_condition;
	
	/** Function to determine the condition of any specified node **/
	FIN (pnni_rte_node_condition_determine (node_objid));

	op_ima_obj_attr_get (node_objid, "condition", &node_condition);
	
	if (node_condition == OPC_BOOLINT_ENABLED)
		{
		FRET (PnniC_Node_Active);
		}
	else
		{
		FRET (PnniC_Node_Inactive);
		}
	}

static OmsT_Pr_Handle
pnni_rte_nbr_node_pnni_proc_handle_get (Objid neighbor_node_id)
	{
    List*           		proc_record_handle_list_ptr = OPC_NIL;
    int             		record_handle_list_size = OPC_INT_UNDEF;
    OmsT_Pr_Handle  		process_record_handle = OPC_NIL;

	FIN (pnni_rte_nbr_node_pnni_proc_handle_get (Objid neighbor_node_id));
	
	/* Obtain the process record handle of the ATM Layer process that resides 	*/
	/* in the neighbor node in the desired interface							*/
    proc_record_handle_list_ptr = op_prg_list_create ();
    oms_pr_process_discover (OPC_OBJID_INVALID, proc_record_handle_list_ptr,
        "node objid",       OMSC_PR_OBJID,      neighbor_node_id,
        "protocol",         OMSC_PR_STRING,     "pnni",
        OPC_NIL);
 
    record_handle_list_size = op_prg_list_size (proc_record_handle_list_ptr);
	
	if (record_handle_list_size == 0)
		{
		FRET (OPC_NIL);
		}
    else if (record_handle_list_size > 1)
        {
        /* Error if there are more than one PNNI processes in the neighbor node's interface. */
        pnni_rte_error ("Several PNNI processes exist on the specified interface of the neighbor node", 
						OPC_NIL, OPC_NIL);	
		
		FRET (OPC_NIL);
        }
    else
        {
        process_record_handle = (OmsT_Pr_Handle) op_prg_list_access (proc_record_handle_list_ptr, OPC_LISTPOS_HEAD);
			
		/* Deallocate the contents of the list */
		while (op_prg_list_size (proc_record_handle_list_ptr))
		   op_prg_list_remove (proc_record_handle_list_ptr, OPC_LISTPOS_HEAD);
	
		/* Deallocate the memory allocated to the list */
		op_prg_mem_free (proc_record_handle_list_ptr);
		
		FRET (process_record_handle);
		}
	}

	
static AtmT_Node_Id*
pnni_rte_nbr_node_id_find (OmsT_Pr_Handle process_record_handle, AtmT_Peer_Group_Id* my_node_pg_id_ptr, Objid* nbr_pnni_objid_ptr)
	{
	AtmT_Node_Id**			neighbor_atm_node_id_ptr_array = OPC_NIL;
	AtmT_Peer_Group_Id**	neighbor_atm_pg_id_ptr_array = OPC_NIL;
	
	/** Obtain the hierarchical node ID of neighbor node in the same peer group **/
	FIN (pnni_rte_nbr_node_id_find (process_record_handle, my_node_pg_id_ptr, nbr_pnni_objid_ptr));
	
    /* Obtain the address of the ATM_Layer module. */
    oms_pr_attr_get (process_record_handle, 
		"node_id_info", 		OMSC_PR_POINTER, &neighbor_atm_node_id_ptr_array);

    oms_pr_attr_get (process_record_handle, 
		"peer_group_id_info", 	OMSC_PR_POINTER, &neighbor_atm_pg_id_ptr_array);

	oms_pr_attr_get (process_record_handle,
		"module objid", 			OMSC_PR_OBJID,	nbr_pnni_objid_ptr);
	
	/* Check if neighbor node belongs to the same peer group as that of my node */
	if (atm_peer_group_id_equality_check (neighbor_atm_pg_id_ptr_array [0], my_node_pg_id_ptr) == OPC_FALSE)
		{
		FRET (OPC_NIL);
		}
	else
		{
		/* Return the lowest level */
		FRET (neighbor_atm_node_id_ptr_array [0]);
		}
	}

static void
pnni_rte_node_order_set (OmsT_Pr_Handle nbr_node_proc_record_handle, AtmT_ATM_State* nbr_atm_state_ptr, 
									int neighbor_port_id, int ith_link)
	{
	AtmT_Port_Desc		*nbr_port_desc_ptr = OPC_NIL, *port_desc_ptr = OPC_NIL;
	
	/** This function is used to set the node order precedences **/
	FIN (pnni_rte_node_order_set (nbr_node_proc_record_handle, nbr_atm_state_ptr, neighbor_port_id, ith_link));
	
	nbr_port_desc_ptr 	= &nbr_atm_state_ptr->port_data.port_array [neighbor_port_id];
	port_desc_ptr 		= &atm_state_ptr->port_data.port_array [ith_link];
	
	if ((nbr_node_proc_record_handle != OPC_NIL) &&
		(atm_state_ptr->atm_address < nbr_atm_state_ptr->atm_address))
		{
		/* If the neighbor node is a NNI node and has ATM address 		*/
		/* higher than this node, then this node has lower precedence.	*/
		nbr_port_desc_ptr->next_node_order 	= AMSC_ATM_NEXT_NODE_ORDER_LOWER;			
		port_desc_ptr->next_node_order 		= AMSC_ATM_NEXT_NODE_ORDER_HIGHER;

		FOUT;		
		}

	/* This node has higher precedence if							*/
	/* 	1) If the neighbor node is a NNI node and has lower ATM		*/
	/*     address than this node. (or)								*/
	/*	2) Neighbor node is not a NNI node.							*/	
	nbr_port_desc_ptr->next_node_order 	= AMSC_ATM_NEXT_NODE_ORDER_HIGHER;
	port_desc_ptr->next_node_order 		= AMSC_ATM_NEXT_NODE_ORDER_LOWER;
	
	FOUT;
	}

#if 0
static PnniT_Interface_Type
pnni_rte_interface_type_determine (int port_num, Objid nbr_node_objid)
	{
    List*           		proc_record_handle_list_ptr = OPC_NIL;
    int             		record_handle_list_size = OPC_INT_UNDEF;
	PnniT_Interface_Type	interface_type = PnniC_Unknown_Interface;

	/** This function is used to determine if this interface is on the	**/
	/** User side or Network side. The method used to determine is by	**/
	/** finding if the neighbor node has processes that have been		**/
	/** registered to be of type PNNI.									**/										 
	FIN (pnni_rte_interface_type_determine (int port_num, Objid nbr_node_objid));

	/* Check if there are any PNNI processes which have been registered */
	/* in the neighbor node.											*/
    proc_record_handle_list_ptr = op_prg_list_create ();
    oms_pr_process_discover (OPC_OBJID_INVALID, proc_record_handle_list_ptr,
        "node objid",       OMSC_PR_OBJID,      nbr_node_objid,
        "protocol",         OMSC_PR_STRING,     "pnni",
        OPC_NIL);
	
    record_handle_list_size = op_prg_list_size (proc_record_handle_list_ptr);

	/* Determine the interface type */
    if (record_handle_list_size < 1)
        {
		/* Neighbor node is an end-station (wkstn, server or router).	*/
		/* Hence this port will not operate PNNI protocol.				*/
		interface_type = PnniC_User_Interface;
		}
	else
		{
		/* Neighbor node is a switching node. So this port will operate	*/
		/* PNNI protocol.												*/
		interface_type = PnniC_Network_Interface;
		}

	/* Deallocate the contents of the list */
	while (op_prg_list_size (proc_record_handle_list_ptr))
		op_prg_list_remove (proc_record_handle_list_ptr, OPC_LISTPOS_HEAD);
	
	/* Deallocate the memory allocated to the list */
	op_prg_mem_free (proc_record_handle_list_ptr);

	FRET (interface_type);
	}
#endif

static PnniT_Reachable_Address_IG*
pnni_rte_end_station_address_register (int port_num, AtmT_ATM_State* nbr_atm_state_ptr)
	{
	AtmT_Node_Id*					end_station_node_id = OPC_NIL;
	PnniT_Reachable_Address_IG*		reachable_address_ig_ptr = OPC_NIL;
	AtmT_Port_Desc*					nbr_port_desc_ptr = OPC_NIL;
	AtmT_VP_Desc*					nbr_vp_desc_ptr = OPC_NIL;
	
	/** This function assigns a hierarchical address to the end-station node.	**/
	/** It also registers the end-station's flat address : hierarchical address	**/
	/** in a network-wide table.												**/ 
	FIN (pnni_rte_end_station_address_register (port_num, nbr_atm_state_ptr));

	/* Obtain the Node Id of this node	*/
	end_station_node_id = (AtmT_Node_Id*) op_prg_mem_alloc (sizeof (AtmT_Node_Id));
	
	op_prg_mem_copy (atm_node_id_ptr_array [0], end_station_node_id, sizeof (AtmT_Node_Id));

	/* Replace the ATM address part of this Node Id with end-station's 	*/
	/* ATM address. This will be the new hierarchical address for the 	*/
	/* end station.														*/
    end_station_node_id->atm_address = nbr_atm_state_ptr->atm_address;

	/* Allocate memory to store reachable address information */
	reachable_address_ig_ptr  = (PnniT_Reachable_Address_IG*) op_prg_mem_alloc (sizeof (PnniT_Reachable_Address_IG));
	if (reachable_address_ig_ptr == OPC_NIL)
		pnni_rte_error ("Unable to allocate memory for Reachable Address IG creation", OPC_NIL, OPC_NIL);

	reachable_address_ig_ptr->nbr_flat_address 		= nbr_atm_state_ptr->atm_address;
	reachable_address_ig_ptr->my_flat_address 		= atm_address_info_sptr->atm_address;
	reachable_address_ig_ptr->reachable_address 	= end_station_node_id;
	reachable_address_ig_ptr->port_id				= port_num;

	/* Obtain the RAIG parameters of the end station for its only port (#0) and main data VP (#1) */	
	nbr_port_desc_ptr 				= &nbr_atm_state_ptr->port_data.port_array [0];
	nbr_vp_desc_ptr   				= &nbr_port_desc_ptr->vp_data.vp_array [AMSC_ATM_DEFAULT_VPI];
	

	if (pnni_rte_end_station_address_map_create (nbr_atm_state_ptr->atm_address, OPC_INT_UNDEF, 
							 port_num, pnni_node_id, nbr_vp_desc_ptr->qos_level_aptr,   
							 atm_state_ptr->port_data.port_array[port_num].link_id [0], 
							 PnniC_Rte_Static_Internal) == OPC_COMPCODE_FAILURE)
		{
		pnni_rte_error ("Unable to create End Station Address Map", OPC_NIL, OPC_NIL);
		}

	FRET (reachable_address_ig_ptr);
	}

static void
pnni_rte_lgn_tdb_initialize (PnniT_Djk_TDB* lgn_level_tdb_ptr, PnniT_Djk_TDB* child_level_tdb_ptr, 
								int pgl_level_count, char* lgn_pg_id_str)
	{
	PnniT_Djk_TDB_Record		*tdb_record_ptr = OPC_NIL;
	void						*dummy = OPC_NIL;
	PnniT_Node_Condition		node_condition;
	char						disp_string [128] = "\0";
	
	/** This function is used to initialize variables inside a TDB record **/
	FIN (pnni_rte_lgn_tdb_initialize (lgn_level_tdb_ptr, child_level_tdb_ptr, pgl_level_count, lgn_pg_id_str));
	
	/* This node is declared leader for child level peer group */
	child_level_tdb_ptr->pgl_pnni_module_objid = pnni_module_id;

	/* Set the pgl_node_id_string in its child level TDB. This string will be used */
	/* as a key to access parent_level_node  by the child while traversing paths   */
	child_level_tdb_ptr->pgl_node_id_str_ptr = atm_node_id_string_get (atm_node_id_ptr_array [pgl_level_count]);

	/* Set the pgl_pg_id_string in its child level TDB. This string will be used */
	/* as key to access parent level TDB while building nodal hierarchy list.	 */
	child_level_tdb_ptr->pgl_pg_id_str_ptr = lgn_pg_id_str;
		
	/* Allocate memory to create a new record in TDB. Make entries for */
	/* 				1) Nodal IG										   */
 	/* 				2) Nodal State Parameters 						   */
	tdb_record_ptr = pnni_rte_tdb_record_mem_alloc ();
	node_condition = pnni_rte_node_condition_determine (pnni_node_id);
	
 	/* Fill in Nodal IG information */
    tdb_record_ptr->nodal_ig_ptr->vertex_data_ptr->pnni_node_id_str	= atm_node_id_string_get (atm_node_id_ptr_array [pgl_level_count]);
    tdb_record_ptr->nodal_ig_ptr->vertex_data_ptr->pnni_pg_id_str   = lgn_pg_id_str;	
	tdb_record_ptr->nodal_ig_ptr->vertex_data_ptr->node_condition	= node_condition;
	tdb_record_ptr->nodal_ig_ptr->vertex_data_ptr->complex_node		= OPC_TRUE;
	pnni_rte_cmplx_node_raig_populate (tdb_record_ptr->nodal_ig_ptr->vertex_data_ptr);
	
	tdb_record_ptr->nodal_ig_ptr->atm_address      		= atm_address_info_sptr->atm_address;
	tdb_record_ptr->nodal_ig_ptr->pnni_node_objid		= pnni_node_id;
	
	/* QUES: Fill in Nodal State Parameter Information */
	/* Not sufficient information on the values to be set for topology state params */
	
	/* Insert the record into this level's TDB */
	prg_string_hash_table_item_insert (lgn_level_tdb_ptr->nodal_info_htable_ptr, 
										child_level_tdb_ptr->pgl_node_id_str_ptr,
										tdb_record_ptr,
										&dummy);
	if (LTRACE_ACTIVE)
		{
		sprintf (disp_string, "LGN Node IG: Node ID is %s", child_level_tdb_ptr->pgl_node_id_str_ptr);
		op_prg_odb_print_major (disp_string, OPC_NIL);
		}
	
	FOUT;
	}

static PnniT_Link_IG*
pnni_rte_uplink_element_create (PnniT_Nhl_Info* nhl_ptr, List* incoming_qos_level_list_ptr, 
								int uplink_port_num, PnniT_Djk_TDB* tdb_ptr, 
								char* node_id_str, PnniT_Link_Type link_type, PnniT_Link_IG* uplink_ptr)
	{
	PnniT_Link_IG*				uplink_ig_ptr = OPC_NIL;
	PnniT_Djk_TDB_Record*		tdb_rec_ptr = OPC_NIL;
	AtmT_Port_Desc*				port_desc_ptr = OPC_NIL;
	AtmT_VP_Desc*				vp_ptr = OPC_NIL;
	char						disp_str1 [128] = "\0",
								disp_str2 [128] = "\0";	
	int							count;
	
	/** Creates an uplink to be stored in the TDB. An uplink maybe	**/
	/** an uplink or an induced uplink.								**/
	FIN (pnni_rte_uplink_element_create (<args>));
	
	/* Allocate memory for the data structure */
	uplink_ig_ptr = pnni_rte_link_ig_mem_alloc ();
	
	/* Initialize neighbor information */
	uplink_ig_ptr->nbr_node_id_str_ptr 	= nhl_ptr->lgn_node_id_str_ptr;				
	uplink_ig_ptr->nbr_pg_id_str_ptr 	= nhl_ptr->lgn_pg_id_str_ptr;
	
	/* Initialize Edge Data	*/
	uplink_ig_ptr->edge_data_ptr->local_port_id	=  uplink_port_num;	
	uplink_ig_ptr->edge_data_ptr->link_type 	= link_type;
	
	/* Obtain reference to the QoS List on the port of interest */
	port_desc_ptr 	= &atm_state_ptr->port_data.port_array [uplink_port_num];		
	vp_ptr 			= &port_desc_ptr->vp_data.vp_array [AMSC_ATM_DEFAULT_VPI];

	/* Initialize Port Information */
	if (link_type == PnniC_Induced_Up_Link)
		{
		/* Copy outgoing QoS levels of the physical link to this link IG */
		uplink_ig_ptr->outgoing_raig_lptr = op_prg_list_create ();
		uplink_ig_ptr->outgoing_raig_lptr = pnni_rte_raig_alloc (vp_ptr->qos_level_aptr);

		/* Copy incoming QoS levels of the physical link to this link IG */		
		uplink_ig_ptr->incoming_raig_lptr = op_prg_list_create ();		
		op_prg_list_elems_copy (incoming_qos_level_list_ptr, uplink_ig_ptr->incoming_raig_lptr);
		
		/* Create an array for admin weigths and initialize them */
		uplink_ig_ptr->admin_wt_array = (int*) op_prg_mem_alloc (AMSC_QOS_CLASS_COUNT * sizeof (int));		
		for (count = 0; count < AMSC_QOS_CLASS_COUNT; count++)
			{
			uplink_ig_ptr->admin_wt_array [count] = port_desc_ptr->admin_weight_array [count];
			}
		
		uplink_ig_ptr->aggregation_token = port_desc_ptr->aggregation_token;
		
		/* This being the first uplink from this node, store this information as */
		/* part of the constituent links array also.							 */
		pnni_rte_constituent_links_update (uplink_ig_ptr, nhl_ptr->lgn_node_id_str_ptr, uplink_ptr);
		
		/* Determine the condition of this link */
		pnni_rte_link_condition_update (uplink_ig_ptr);
		

		if (LTRACE_ACTIVE)
			{
			sprintf (disp_str1, "Induced Uplink IG from %s to Upnode %s in peer group %s", 
								node_id_str, uplink_ig_ptr->nbr_node_id_str_ptr,
								uplink_ig_ptr->nbr_pg_id_str_ptr);
		
			sprintf (disp_str2, "created link on port id [%d] with aggregation token %d", 
							uplink_port_num,
							uplink_ig_ptr->aggregation_token);

			op_prg_odb_print_minor (disp_str1, disp_str2, OPC_NIL);		
			}
		
		}
	else
		{
		/* This is an ordinary Uplink */
		
		/* Obtain reference to incoming/outgoing QoS Level lists */
		uplink_ig_ptr->outgoing_raig_lptr = pnni_rte_raig_set (vp_ptr->qos_level_aptr);		
		uplink_ig_ptr->incoming_raig_lptr = incoming_qos_level_list_ptr;
		
		/* Determine the condition of this link */
		uplink_ig_ptr->edge_data_ptr->link_condition = pnni_rte_link_status_find (port_desc_ptr->link_id [0]);
		
		/* Obtain reference to the admin weight array which has weights for all the QoS classes */
		uplink_ig_ptr->admin_wt_array	 = port_desc_ptr->admin_weight_array;
		
		uplink_ig_ptr->aggregation_token = port_desc_ptr->aggregation_token;

		if (LTRACE_ACTIVE)
			{
			sprintf (disp_str1, "Uplink IG from %s to Upnode %s in peer group %s", 
								node_id_str, uplink_ig_ptr->nbr_node_id_str_ptr,
								uplink_ig_ptr->nbr_pg_id_str_ptr);

			op_prg_odb_print_minor (disp_str1, OPC_NIL);		
			}		
		}
	
	/* Obtain reference to the record of this node in its lowest level TDB  */
	tdb_rec_ptr = (PnniT_Djk_TDB_Record*) prg_string_hash_table_item_get (tdb_ptr->nodal_info_htable_ptr,
													 node_id_str);
																							
	/* Insert Uplink IG into TDB as a record */
	op_prg_list_insert (tdb_rec_ptr->uplink_info_lptr, uplink_ig_ptr, OPC_LISTPOS_TAIL);

	
	FRET (uplink_ig_ptr);
	}		

	
static void
pnni_rte_pgl_inform (PnniT_Nhl_Info* nhl_ptr, char *pg_id_str, int port_id, Objid pgl_mod_objid, 
					 PnniT_Link_IG* uplink_ptr)
	{
	Ici*				lgn_horz_link_ici_ptr = OPC_NIL;
	PnniT_Djk_TDB*		lgn_tdb_ptr = OPC_NIL;
	AtmT_VP_Desc*		vp_desc_ptr = OPC_NIL;
	AtmT_Port_Desc*		port_desc_ptr = OPC_NIL;
	int					aggregation_token = OPC_INT_UNDEF;
	int*				admin_wt_array = OPC_NIL;
	
	/* Inform the PGL of this nodes peer group about the creation	*/
	/* of an uplink from this node. This information is sent as a	*/
 	/* remote interrupt. The PGL receives this information and 		*/
	/* creates a LGN horizontal link in the common parent peer group*/  
	FIN (pnni_rte_pgl_inform (nhl_ptr, pg_id_str, port_id));

	/* Send out a remote interrupt to the PGL node within this group */
	lgn_horz_link_ici_ptr = op_ici_create ("lgn_horz_link_ici");
	
	if (op_ici_attr_set (lgn_horz_link_ici_ptr, "remote_lgn_info", nhl_ptr) == OPC_COMPCODE_FAILURE)
		pnni_rte_error ("Unable to set remote lgn info in its horizontal link ICI", OPC_NIL, OPC_NIL);
	
	if (op_ici_attr_set (lgn_horz_link_ici_ptr, "uplink_ptr", uplink_ptr) == OPC_COMPCODE_FAILURE)
		pnni_rte_error ("Unable to set uplink information in horizontal link ICI", OPC_NIL, OPC_NIL);
	
	/* Obtain reference to the TDB where the LGN exists */
	lgn_tdb_ptr = (PnniT_Djk_TDB*) prg_string_hash_table_item_get (gbl_tdb_hash_table_ptr, pg_id_str);
	
	if (op_ici_attr_set (lgn_horz_link_ici_ptr, "local_lgn_tdb", lgn_tdb_ptr) == OPC_COMPCODE_FAILURE)
		pnni_rte_error ("Unable to set local lgn tdb in its horizontal link ICI", OPC_NIL, OPC_NIL);
	
	if (op_ici_attr_set (lgn_horz_link_ici_ptr, "local_port_id", port_id) == OPC_COMPCODE_FAILURE)
		pnni_rte_error ("Unable to set local port ID in horizontal link ICI", OPC_NIL, OPC_NIL);
	
	port_desc_ptr 		= &atm_state_ptr->port_data.port_array [port_id];
	aggregation_token 	= port_desc_ptr->aggregation_token;
	admin_wt_array 	  	= port_desc_ptr->admin_weight_array;
	vp_desc_ptr 		= &port_desc_ptr->vp_data.vp_array [AMSC_ATM_DEFAULT_VPI];
	
	if (op_ici_attr_set (lgn_horz_link_ici_ptr, "aggregation_token", aggregation_token) == OPC_COMPCODE_FAILURE)
		pnni_rte_error ("Unable to set aggregation token in horizontal link ICI", OPC_NIL, OPC_NIL);
	
	if (op_ici_attr_set (lgn_horz_link_ici_ptr, "admin_wt_array", admin_wt_array) == OPC_COMPCODE_FAILURE)
		pnni_rte_error ("Unable to set administrative weight array in horizontal link ICI", OPC_NIL, OPC_NIL);
	
	if (op_ici_attr_set (lgn_horz_link_ici_ptr, "outgoing_vp_desc_ptr", vp_desc_ptr) == OPC_COMPCODE_FAILURE)
		pnni_rte_error ("Unable to set outgoing resource availability information in horizontal link ICI", OPC_NIL, OPC_NIL);
	
	op_ici_install (lgn_horz_link_ici_ptr);
	
	/* PGL need not be in the same peer group as the border node which is scheduling	*/
	/* this interrupt. This can be the case when the common parent peer group is not	*/
	/* the immediate parent peer group.													*/
	op_intrpt_schedule_remote (op_sim_time (), PNNIC_HORZ_LINK_INTRPT, pgl_mod_objid);
		
	FOUT;
	}
	
static void
pnni_rte_lgn_hlink_create (Ici* lgn_hlink_ici_ptr)
	{
	PnniT_Djk_TDB*				my_lgn_tdb_ptr = OPC_NIL;
	PnniT_Nhl_Info*				remote_lgn_nhl_ptr = OPC_NIL;
	PnniT_Link_IG*				uplink_ig_ptr = OPC_NIL;
	List*						node_key_lptr = OPC_NIL;
	int							rec_index = OPC_INT_UNDEF;
	int							port_id = OPC_INT_UNDEF;
	int							aggregation_token = OPC_INT_UNDEF;
	char*						rec_key = OPC_NIL;
	AtmT_VP_Desc*				outgoing_vp_desc_ptr = OPC_NIL;
	PnniT_Djk_TDB_Record*		tdb_rec_ptr = OPC_NIL;
	char						disp_str [128] = "\0";
	List*						outgoing_qos_level_list_ptr = OPC_NIL;
	int*						admin_wt_array = OPC_NIL;
	
	FIN (pnni_rte_lgn_hlink_create (lgn_hlink_ici_ptr));
	
	if (op_ici_attr_get (lgn_hlink_ici_ptr, "remote_lgn_info", &remote_lgn_nhl_ptr) == OPC_COMPCODE_FAILURE)
		pnni_rte_error ("Unable to get Remote LGN Info from LGN Hlink ICI", OPC_NIL, OPC_NIL);
	
	if (op_ici_attr_get (lgn_hlink_ici_ptr, "uplink_ptr", &uplink_ig_ptr) == OPC_COMPCODE_FAILURE)
		pnni_rte_error ("Unable to get uplink information from LGN Hlink ICI", OPC_NIL, OPC_NIL);

	if (op_ici_attr_get (lgn_hlink_ici_ptr, "local_lgn_tdb", &my_lgn_tdb_ptr) == OPC_COMPCODE_FAILURE)
		pnni_rte_error ("Unable to get Local LGN Info from LGN Hlink ICI", OPC_NIL, OPC_NIL);
	
	if (op_ici_attr_get (lgn_hlink_ici_ptr, "local_port_id", &port_id) == OPC_COMPCODE_FAILURE)
		pnni_rte_error ("Unable to obtain Local Port ID from LGN Hlink ICI", OPC_NIL, OPC_NIL);
	
	if (LTRACE_ACTIVE)
		{
		sprintf (disp_str, "Creating hlink on port id %d", port_id);
		op_prg_odb_print_major (disp_str, OPC_NIL);
		}
	
	if (op_ici_attr_get (lgn_hlink_ici_ptr, "aggregation_token", &aggregation_token) == OPC_COMPCODE_FAILURE)
		pnni_rte_error ("Unable to obtain the aggregation token from LGN Hlink ICI", OPC_NIL, OPC_NIL);
	
	if (op_ici_attr_get (lgn_hlink_ici_ptr, "admin_wt_array", &admin_wt_array) == OPC_COMPCODE_FAILURE)
		pnni_rte_error ("Unable to obtain the administrative weight from LGN Hlink ICI", OPC_NIL, OPC_NIL);
	
	if (op_ici_attr_get (lgn_hlink_ici_ptr, "outgoing_vp_desc_ptr", &outgoing_vp_desc_ptr) == OPC_COMPCODE_FAILURE)
		pnni_rte_error ("Unable to obtain outgoing resource availability information from LGN Hlink ICI", OPC_NIL, OPC_NIL);
	
	/* Search in the TDB for the TDB record that corresponds to LGN of this PGL node*/	
	node_key_lptr = prg_string_hash_table_keys_get (my_lgn_tdb_ptr->nodal_info_htable_ptr);
	
	for (rec_index = 0; rec_index < op_prg_list_size (node_key_lptr); rec_index ++)
		{
		rec_key = (char*) op_prg_list_access (node_key_lptr, rec_index);
		
		tdb_rec_ptr = (PnniT_Djk_TDB_Record *) 
			prg_string_hash_table_item_get (my_lgn_tdb_ptr->nodal_info_htable_ptr, rec_key);

		/* A record has been located */
		if (tdb_rec_ptr->nodal_ig_ptr->atm_address == atm_state_ptr->atm_address)
			break;
		}
	
	/* Free hash key list */
	op_prg_list_free (node_key_lptr);
	op_prg_mem_free (node_key_lptr);
	
	outgoing_qos_level_list_ptr = pnni_rte_raig_set (outgoing_vp_desc_ptr->qos_level_aptr);
	
	/* Create a LGN Horizontal link for the uplink specified */
	pnni_rte_lgn_hlink_element_create (tdb_rec_ptr, outgoing_qos_level_list_ptr, remote_lgn_nhl_ptr,
									   port_id, aggregation_token, admin_wt_array, uplink_ig_ptr);
	
	FOUT;
	}

static void
pnni_rte_lgn_hlink_element_create (PnniT_Djk_TDB_Record* tdb_rec_ptr, List* outgoing_qos_level_list_ptr, 
								   PnniT_Nhl_Info* remote_lgn_nhl_ptr, int port_id, 
								   int aggregation_token, int* admin_wt_array, PnniT_Link_IG* uplink_ptr)
	{
	PnniT_Link_IG*				horz_link_ig_ptr = OPC_NIL;
	PnniT_Link_IG*				hlink_record_ptr = OPC_NIL;
	AtmT_Port_Desc*				port_desc_ptr = OPC_NIL;
	int							hlink_index = OPC_INT_UNDEF;
	Boolean						create_hlink_between_lgn_flag = OPC_TRUE;
	char						disp_str [128]  = "\0",
								disp_str1 [128] = "\0";
	int							count = OPC_INT_UNDEF;
	
	/** This function will create a horizontal link between lgn's.	**/
	/** If there does exist another link and the aggregation tokens **/
	/** are the same, link aggregation is done.						**/
	FIN (pnni_rte_lgn_hlink_element_create (<args>)); 
	
	/* Check is there already exists a horizontal link between the lgn's	*/
	for (hlink_index = 0; hlink_index < tdb_rec_ptr->link_count; hlink_index++)
		{
		/* Do not attempt aggregation if	*/
		/* uplink is invalid.				*/
		if (uplink_ptr == OPC_NIL)
			break;
		
		hlink_record_ptr = (PnniT_Link_IG*) op_prg_list_access (tdb_rec_ptr->horz_link_info_lptr, hlink_index);
			
		/* Check whether the hlink is between the same lgn's	*/
		if (!strcmp (remote_lgn_nhl_ptr->lgn_node_id_str_ptr, hlink_record_ptr->nbr_node_id_str_ptr))
			{
			/* Check whether the aggregation tokens are the same. We create only one link  	*/
			/* for each aggregation token. For different values of aggregation tokens, we 	*/
			/* will create new hlink's between the lgn's.									*/
			if (aggregation_token == hlink_record_ptr->aggregation_token)
				{
				/* Add a new element to the constituent links array	*/
				pnni_rte_constituent_links_update (hlink_record_ptr, remote_lgn_nhl_ptr->lgn_node_id_str_ptr, 
												   uplink_ptr);
					
				if (hlink_record_ptr->edge_data_ptr->link_condition == PnniC_Link_Down)
					{
					/* Update the condition of the abstract link from the constituent links */
					pnni_rte_link_condition_update (hlink_record_ptr);
					}
					
				/* Compare the VP Desc of the new link that needs to be created and the existing link	*/
				pnni_rte_vp_desc_compare (outgoing_qos_level_list_ptr, 
										  hlink_record_ptr->outgoing_raig_lptr, 
										  admin_wt_array, hlink_record_ptr->admin_wt_array);
					
				create_hlink_between_lgn_flag = OPC_FALSE;
					
				if (LTRACE_ACTIVE)
					{
					sprintf (disp_str, "LGN Hlink IG: from %s to remote LGN %s",
									tdb_rec_ptr->nodal_ig_ptr->vertex_data_ptr->pnni_node_id_str, 
									remote_lgn_nhl_ptr->lgn_node_id_str_ptr);
					
					sprintf (disp_str1, " abstracts [%d] links with aggregation token [%d]",
									hlink_record_ptr->constituent_links_count, hlink_record_ptr->aggregation_token);
					
					op_prg_odb_print_major (disp_str, disp_str1, OPC_NIL);
					}
				
				break;
				}
			}
		}

	
	/* If a link does not exist or if they have different aggregation tokens, 	*/
	/* create a new hlink between the lgn's.									*/
	if (create_hlink_between_lgn_flag)
		{
		/* Allocate memory to store Hlink IG for an inside link */
		horz_link_ig_ptr = pnni_rte_link_ig_mem_alloc ();
		
		/* Fill in Horizontal Link IG information */
		horz_link_ig_ptr->nbr_node_id_str_ptr			= remote_lgn_nhl_ptr->lgn_node_id_str_ptr;
		horz_link_ig_ptr->nbr_pg_id_str_ptr 			= remote_lgn_nhl_ptr->lgn_pg_id_str_ptr;
		horz_link_ig_ptr->aggregation_token  			= aggregation_token;
		
		/* Intialize the edge data of the hlink DS */
		horz_link_ig_ptr->edge_data_ptr->local_port_id  = port_id;		
		horz_link_ig_ptr->edge_data_ptr->link_type		= PnniC_Lgn_Horz_Link;
		
		/* Initialize the Admin Weight array */
		horz_link_ig_ptr->admin_wt_array 	 = (int*) op_prg_mem_alloc (AMSC_QOS_CLASS_COUNT * sizeof (int));		
		for (count = 0; count < AMSC_QOS_CLASS_COUNT; count++)
			{
			horz_link_ig_ptr->admin_wt_array [count] = admin_wt_array [count];
			}
		
		/* Create a list of QoS levels and copy the levels from the physical link */
		horz_link_ig_ptr->outgoing_raig_lptr = op_prg_list_create ();
		op_prg_list_elems_copy (outgoing_qos_level_list_ptr, horz_link_ig_ptr->outgoing_raig_lptr);
		
		if (uplink_ptr == OPC_NIL)
			{
			/* If this is a pysical node and has a LGN as its peer,*/
			/* it is hierarchicaly imbalanced. It creates LGN Horz */
			/* link at the physical level and hence no constituents*/
			port_desc_ptr = &atm_state_ptr->port_data.port_array [port_id];
			
			/* Determine the condition of this link */
			horz_link_ig_ptr->edge_data_ptr->link_condition = 
					pnni_rte_link_status_find (port_desc_ptr->link_id [0]);
			}
		else
			{
			/* First hlink from this node should be stored as part of constituent link list also */
			pnni_rte_constituent_links_update (horz_link_ig_ptr, remote_lgn_nhl_ptr->lgn_node_id_str_ptr, 
											   uplink_ptr);
		
			/* Determine the condition of the abstract link from the constituent links */
			pnni_rte_link_condition_update (horz_link_ig_ptr);
			}
			
		/* Store the hlink info in TDB */
		op_prg_list_insert (tdb_rec_ptr->horz_link_info_lptr, horz_link_ig_ptr, OPC_LISTPOS_TAIL);	

		/* Increment the counter for number of LGN horizontal links */
		tdb_rec_ptr->link_count ++; 
		
		if (LTRACE_ACTIVE)
			{
			sprintf (disp_str, "LGN Hlink IG: from %s to remote LGN %s",
							tdb_rec_ptr->nodal_ig_ptr->vertex_data_ptr->pnni_node_id_str, 
							remote_lgn_nhl_ptr->lgn_node_id_str_ptr);
					
			sprintf (disp_str1, "created new link on port id [%d] with aggregation token %d",
							port_id, aggregation_token);
					
			op_prg_odb_print_major (disp_str, disp_str1, OPC_NIL);
			}
		}
	
	FOUT;
	}
	

static void
pnni_rte_vp_desc_compare (List* new_qos_level_list_ptr, List* existing_qos_level_list_ptr, int* new_admin_wt, int* existing_admin_wt)
	{
	AtmT_QoS_Level*		existing_qos_level_ptr = OPC_NIL;
	AtmT_QoS_Level*		new_qos_level_ptr = OPC_NIL;
	int					qos_data, ex_qos_data;
	int					existing_list_size, new_list_size;
	
	/** This function compares the max_avail_bw and the min_guaran_avail_bw	**/
	/** of the qos levels a new VP description pointer and an existing 		**/
	/** VP description ptr. If the new values are greater, the existing		**/
	/** values are replaced with the new values.							**/
	FIN (pnni_rte_vp_desc_compare (new_vp_desc_ptr, existing_vp_desc_ptr, new_admin_wt, existing admin_wt));
	
	existing_list_size 	= op_prg_list_size (existing_qos_level_list_ptr);
	new_list_size 		= op_prg_list_size (new_qos_level_list_ptr);
	
	/* For each qos level on the existing VP, compare it with all the qos	*/
	/* levels of the new VP for a specific qos class.						*/
	for (ex_qos_data = 0; ex_qos_data < existing_list_size; ex_qos_data++)
		{
		existing_qos_level_ptr = (AtmT_QoS_Level*) op_prg_list_access (existing_qos_level_list_ptr, ex_qos_data);
		
		for (qos_data = 0; qos_data < new_list_size; qos_data++)
			{
			/* Access the qos level of the new VP and compare the max_avail_bw and the	*/
			/* min_guaran_avail_bw with that of the existing VP.						*/
			new_qos_level_ptr = (AtmT_QoS_Level*) op_prg_list_access (new_qos_level_list_ptr, qos_data);
			
			/* Check if only the qos_classes are the same in the two qos lists.			*/
			if (existing_qos_level_ptr->qos_class == new_qos_level_ptr->qos_class)
				{
				switch (existing_qos_level_ptr->qos_class)
					{
					case (AMSC_QOS_CLASS_CBR) :
						{
						if (new_qos_level_ptr->max_avail_bw > existing_qos_level_ptr->max_avail_bw)
							{
							/* The max_avail_bw of the qos class for the new VP is greater than	*/
							/* that for the existing VP. Replace.								*/
							existing_qos_level_ptr->max_avail_bw = new_qos_level_ptr->max_avail_bw;
							existing_admin_wt [existing_qos_level_ptr->qos_class] = new_admin_wt [existing_qos_level_ptr->qos_class];
							}
						
						break;
						}
				
					case (AMSC_QOS_CLASS_RT_VBR) 	: 
					case (AMSC_QOS_CLASS_NRT_VBR) 	:
					case (AMSC_QOS_CLASS_ABR) 		:
						{
						if (new_qos_level_ptr->min_guaran_avail_bw > existing_qos_level_ptr->min_guaran_avail_bw)
							{
							/* The min_guaran_avail_bw of the qos class for the new VP is 	*/
							/* greater than that for the existing VP. Replace.				*/
							existing_qos_level_ptr->min_guaran_avail_bw = new_qos_level_ptr->min_guaran_avail_bw;
							existing_admin_wt [existing_qos_level_ptr->qos_class] = new_admin_wt [existing_qos_level_ptr->qos_class];
							}
						
						break;
						}
				
					case (AMSC_QOS_CLASS_UBR) :	
						{
						if (new_qos_level_ptr->max_alloc_bw > existing_qos_level_ptr->max_alloc_bw)
							{
							/* The max_alloc_bw of the qos class for the new VP is greater than	*/
							/* that for the existing VP. Replace.								*/
							existing_qos_level_ptr->max_alloc_bw = new_qos_level_ptr->max_alloc_bw;
							existing_admin_wt [existing_qos_level_ptr->qos_class] = new_admin_wt [existing_qos_level_ptr->qos_class];
							}
						
						break;
						}
						
					} /* end if SWITCH on qos_class */
				
				} /* qos class match */
			
			} /* end of FOR for new qos level list */
		
		} /* end of FOR for existing qos level list */
	
	FOUT;
	}
	


static void
pnni_rte_constituent_links_update (PnniT_Link_IG* abstract_link_ig_ptr, char* lgn_node_id_str_ptr, PnniT_Link_IG* const_link_ptr)
	{
	void*							constituent_links_array = OPC_NIL;
	PnniT_Link_IG**					temp_constituent_links_array = OPC_NIL;
	
	/** This function adds a new element to the constituent list array	**/
	/** of induced uplinks or LGN horizontal links (abstract link types)**/
	FIN (pnni_rte_constituent_links_update (link_ig_ptr, lgn_node_id_str_ptr));
	
	
	/* Add a new array element to the abstract link to store reference to constituent link */
	constituent_links_array = (void*) pnni_rte_array_elements_add (abstract_link_ig_ptr->constituent_links_array, 
																   abstract_link_ig_ptr->constituent_links_count, 
																   sizeof (PnniT_Link_IG*));
	
	/* Typecast the array as it is declared void * in the Link_IG DS */
	temp_constituent_links_array = (PnniT_Link_IG**) constituent_links_array;

	/* Store the reference to constituent link */
	temp_constituent_links_array [abstract_link_ig_ptr->constituent_links_count] = const_link_ptr;

	/* Update variables in the abstract link */
	abstract_link_ig_ptr->constituent_links_array = constituent_links_array;
	abstract_link_ig_ptr->constituent_links_count++;
			
	
	FOUT;
	}

static void
pnni_rte_link_condition_update (PnniT_Link_IG* link_ig_ptr)
	{
	PnniT_Link_IG*		constituent_links_ptr = OPC_NIL;
	PnniT_Link_IG**		temp_constituent_links_array = OPC_NIL;
	int					count = OPC_INT_UNDEF;
	char				msg1 [128] = "\0", msg2 [128] = "\0";
	
	/** This function updates the link condition for aggregated links	**/
	/** such as induced uplinks and lgn horizontal links. An aggregated	**/
	/** link is set to condition UP even if one constituent link is UP.	**/
 	FIN (pnni_rte_link_condition_update (PnniT_Link_IG* link_ig_ptr));
	
	/* Obtain reference to the array of constituent links */
	temp_constituent_links_array = (PnniT_Link_IG**) link_ig_ptr->constituent_links_array;

	/* Look through all the constituent links for the particular	*/
	/* aggregated link. If we find any of its constituent links up	*/
	/* we set its status to be up.									*/
	for (count = 0; count < link_ig_ptr->constituent_links_count; count++)
		{
		/* Obtain reference to the count-th link in the array */
		constituent_links_ptr = (PnniT_Link_IG*) temp_constituent_links_array [count];
		
		if (constituent_links_ptr->edge_data_ptr->link_condition == PnniC_Link_Condition_Up)
			{
			/* Print out trace information only if the condition of a link changes */
			if (LTRACE_ACTIVE && link_ig_ptr->edge_data_ptr->link_condition == PnniC_Link_Condition_Down)
				{
				strcpy (msg2, (link_ig_ptr->edge_data_ptr->link_type == PnniC_Lgn_Horz_Link)?
														"LGN Horizontal":"Induced Uplink");
				sprintf (msg1, "Enabling %s link connected to node %s", msg2, 
														link_ig_ptr->nbr_node_id_str_ptr);
				op_prg_odb_print_major (msg1, OPC_NIL);
				}
			
			/* Found a constituent link that is up. 	*/
			/* Set the status of this link to be up.	*/
			link_ig_ptr->edge_data_ptr->link_condition = PnniC_Link_Condition_Up;
			
			FOUT;
			}
		}

	/* Print out trace information only if the condition of a link changes */
	if (LTRACE_ACTIVE && link_ig_ptr->edge_data_ptr->link_condition == PnniC_Link_Condition_Up)
		{
		strcpy (msg2, (link_ig_ptr->edge_data_ptr->link_type == PnniC_Lgn_Horz_Link)?
														"LGN Horizontal":"Induced Uplink");
		sprintf (msg1, "Disabling %s link connected to node %s", msg2, 
														link_ig_ptr->nbr_node_id_str_ptr);
		op_prg_odb_print_major (msg1, OPC_NIL);
		}
	
	/* Could not find a constituent link that is up.	*/
	/* Set the status of this link as down.				*/
	link_ig_ptr->edge_data_ptr->link_condition = PnniC_Link_Condition_Down;
	
	FOUT;
	}


static char*
pnni_rte_link_failure_recovery_update (int port_num, List* link_info_lptr, Boolean physical_level, 
									   PnniT_Intrpt_Type intrpt_type, char* up_node_id_str_ptr)
	{
	int					count = OPC_INT_UNDEF;
	int					link_size = OPC_INT_UNDEF;
	PnniT_Link_IG*		link_ig_ptr = OPC_NIL;
	char*				node_id_str_ptr = OPC_NIL;
	char				msg1 [128], msg2 [128];
	
	/** This function updates the link condition (up or down) and recalculates	**/
	/** the qos level bandwidths for the aggregated links at all higher levels.	**/
	FIN (pnni_rte_link_failure_recovery_update (<args>));
	
	link_size = op_prg_list_size (link_info_lptr);
		
	for (count = 0; count < link_size; count++)
		{
		/* Access the link record pointer.	*/
		link_ig_ptr = (PnniT_Link_IG *) op_prg_list_access (link_info_lptr, count);
	
		if (physical_level)
			{
			if (port_num == link_ig_ptr->edge_data_ptr->local_port_id)
				{
				/* The link port is the same as the failed port	*/
				if (intrpt_type == PnniC_Link_Fail)
					{
					link_ig_ptr->edge_data_ptr->link_condition = PnniC_Link_Condition_Down;
					
					strcpy (msg1, "Disabling Link");
					}
				else
					{
					link_ig_ptr->edge_data_ptr->link_condition = PnniC_Link_Condition_Up;
					
					strcpy (msg1, "Enabling Link");
					}
				
				node_id_str_ptr = link_ig_ptr->nbr_node_id_str_ptr;
				
				if (LTRACE_ACTIVE)
					{
					sprintf (msg2, "connecting to node %s", node_id_str_ptr);
					op_prg_odb_print_major (msg1, msg2, OPC_NIL);
					}
				
				FRET (node_id_str_ptr);
				}
			}
		else
			{
			if (!strcmp (up_node_id_str_ptr, link_ig_ptr->nbr_node_id_str_ptr))
				{
				/* Both the uplink and the aggregated link are connected to */
				/* the same upnode.	Update the link condition.				*/
				pnni_rte_link_condition_update (link_ig_ptr);
				
				if (link_ig_ptr->edge_data_ptr->link_condition == PnniC_Link_Condition_Up)
					{
					/* Update the qos level bandwidth of this link by going	*/
					/* through all its constituent links.					*/
					pnni_rte_aggregated_link_update (link_ig_ptr);
					}
				}
			}
		}
	
	FRET (OPC_NIL);
	}

static void
pnni_rte_aggregated_link_update (PnniT_Link_IG* link_ig_ptr)
	{
	int					size = OPC_INT_UNDEF;
	PnniT_Link_IG*		constituent_links_ptr = OPC_NIL;
	PnniT_Link_IG**		temp_constituent_links_array = OPC_NIL;
	
	/** This function updates the qos level bandwidth for aggregated links	**/
	/** This is mainly done when there is a failure recovery or changes in 	**/
	/** the qos level bandwidth on the ports due to a new call.				**/
	FIN (pnni_rte_aggregated_link_update (PnniT_Link_IG* link_ig_ptr));

	/* Typecast the links array as it is declared as void* in the DS */
	temp_constituent_links_array = (PnniT_Link_IG**) link_ig_ptr->constituent_links_array;

	/* Loop thru each constituent link */
	for (size = 0; size < link_ig_ptr->constituent_links_count; size++)
		{
		/* Obtain reference to the constituent link */
		constituent_links_ptr = (PnniT_Link_IG*) temp_constituent_links_array [size];
		
		/* Do not consider a constituent link if it is disabled */
		if (constituent_links_ptr->edge_data_ptr->link_condition == PnniC_Link_Condition_Up)
			{
			if (size == 0)
				{
				/* No special processing required if there is only one constituent link */
				link_ig_ptr->outgoing_raig_lptr = constituent_links_ptr->outgoing_raig_lptr;
				
				if (link_ig_ptr->edge_data_ptr->link_type == PnniC_Induced_Up_Link)
					{
					/* Obtain QoS Levels of neighbor node if this is an induced uplink */
					link_ig_ptr->incoming_raig_lptr = constituent_links_ptr->incoming_raig_lptr;
					}
				}
			else
				{
				/*If there many constituent links, aggregate to the maximum available bandwidth */
				pnni_rte_vp_desc_compare (constituent_links_ptr->outgoing_raig_lptr, 
										  link_ig_ptr->outgoing_raig_lptr, 
										  constituent_links_ptr->admin_wt_array, 
										  link_ig_ptr->admin_wt_array);
				
				if (link_ig_ptr->edge_data_ptr->link_type == PnniC_Induced_Up_Link)
					{
					/* Obtain QoS Levels of neighbor node if this is an induced uplink */
					pnni_rte_vp_desc_compare (constituent_links_ptr->incoming_raig_lptr, 
											  link_ig_ptr->incoming_raig_lptr, 
											  constituent_links_ptr->admin_wt_array, 
											  link_ig_ptr->admin_wt_array);
					}
				
				} /* >1 constituent links */
			
			} /* enabled links only */
		
		} /* end of FOR loop */ 
	
	FOUT;
	}
	

static void
pnni_rte_cmplx_node_raig_populate (PnniT_Vertex_Data* vertex_data_ptr)
	{
	/** This function populates the complex node parameters	**/
	/** of this node into the Vertex Data.					**/
	FIN (pnni_rte_cmplx_node_raig_populate (<args>));
	
	vertex_data_ptr->ra_ig [AMSC_QOS_CLASS_CBR] = 
		pnni_rte_support_cmplx_node_parms_populate (pnni_parms_objid, AMSC_QOS_CLASS_CBR);
	
	vertex_data_ptr->ra_ig [AMSC_QOS_CLASS_RT_VBR] = 
		pnni_rte_support_cmplx_node_parms_populate (pnni_parms_objid, AMSC_QOS_CLASS_RT_VBR);
	
	vertex_data_ptr->ra_ig [AMSC_QOS_CLASS_NRT_VBR] = 
		pnni_rte_support_cmplx_node_parms_populate (pnni_parms_objid, AMSC_QOS_CLASS_NRT_VBR);
	
	vertex_data_ptr->ra_ig [AMSC_QOS_CLASS_ABR] = 
		pnni_rte_support_cmplx_node_parms_populate (pnni_parms_objid, AMSC_QOS_CLASS_ABR);
	
	vertex_data_ptr->ra_ig [AMSC_QOS_CLASS_UBR] = 
		pnni_rte_support_cmplx_node_parms_populate (pnni_parms_objid, AMSC_QOS_CLASS_UBR);
	
	FOUT;
	}


static int
pnni_rte_pgl_prio_sort (const void* value1, const void* value2)
	{
	PnniT_PGL_Info*		a_pgl_info_ptr = OPC_NIL;
	PnniT_PGL_Info*		b_pgl_info_ptr = OPC_NIL;
	
	/** This function sorts the list based on	**/
	/** the node with higher priority			**/
	FIN (pnni_rte_pgl_prio_sort (value1, value2));
	
	a_pgl_info_ptr = (PnniT_PGL_Info*) value1;
	b_pgl_info_ptr = (PnniT_PGL_Info*) value2;
	
	if (a_pgl_info_ptr->pgl_prio > b_pgl_info_ptr->pgl_prio)
		{
		FRET (1);
		}
	else if (a_pgl_info_ptr->pgl_prio < b_pgl_info_ptr->pgl_prio)
		{
		FRET (-1);
		}
	else
		{
		FRET (0);
		}
	}

#if 0
static int
pnni_rte_level_key_list_sort (char* value1, char* value2)
	{
	int		val1, val2;
	
	/** This function returns a 1 for the	**/
	/** larger interger.					**/
	FIN (pnni_rte_level_key_list_sort (<args>));
	
	val1 = (int) atoi (value1);
	val2 = (int) atoi (value2);
	
	if (val1 > val2)
		{
		FRET (1);
		}
	else if (val1 < val2)
		{
		FRET (-1);
		}
	else
		{
		FRET (0);
		}
	}
	
#endif 

static char*
pnni_rte_int_to_str_get (int value)
	{
	char	temp_str1 [20];
	char*	temp_str;
	
	FIN (pnni_rte_int_to_str_get (value));
	
	sprintf (temp_str1, "%d", value);
	
	/* Allocate memory for exact length of the string */
	temp_str = (char*) op_prg_mem_alloc ((strlen (temp_str1) + 1) * sizeof (char));
	strcpy (temp_str, temp_str1);

	FRET (temp_str);
	}


			/**********************************************************/
			/*                                                        */
			/* 					SUPPORT FUNCTIONS					  */
			/*------------------------------------------------------- */
			/*(Functions used for memory allocation  & initialization)*/
			/**********************************************************/

static PnniT_Djk_TDB*
pnni_rte_tdb_mem_alloc (AtmT_Peer_Group_Id* pg_id_ptr)
	{
	PnniT_Djk_TDB*	tdb_ptr = OPC_NIL;
	
	/* Memory allocation for topology DB */
	FIN (pnni_rte_tdb_mem_alloc (pg_id_ptr));
	
	tdb_ptr = (PnniT_Djk_TDB*) op_prg_mem_alloc (sizeof (PnniT_Djk_TDB));
	
	if (tdb_ptr == OPC_NIL)
		pnni_rte_error ("Unable to allocate memory for TDB creation", OPC_NIL, OPC_NIL);
	
	tdb_ptr->peer_group_id_ptr  	= pg_id_ptr;
	tdb_ptr->node_count      		= 1;
	tdb_ptr->pgl_pnni_module_objid  = OPC_OBJID_NULL;
	
	tdb_ptr->pgl_node_id_str_ptr	= OPC_NIL;
	
	tdb_ptr->pgl_pg_id_str_ptr 		= OPC_NIL;
	
	/* Create an hash table to store TDB records indexed by the Node ID string */
	tdb_ptr->nodal_info_htable_ptr 	= (PrgT_String_Hash_Table *) prg_string_hash_table_create (20, 64);

	tdb_ptr->nbr_grp_border_node_objid_lptr = op_prg_list_create ();

	if (tdb_ptr->nbr_grp_border_node_objid_lptr == OPC_NIL)
		pnni_rte_error ("Unable to allocate memory to create a list to store Objids of border node in nbr grp", OPC_NIL, OPC_NIL);
	
	FRET (tdb_ptr);	
	}

static PnniT_Djk_TDB_Record*
pnni_rte_tdb_record_mem_alloc (void)
	{
	PnniT_Djk_TDB_Record*		tdb_record_ptr = OPC_NIL;
	
	/* Memory allocation for a TDB record */
	FIN (pnni_rte_tdb_record_mem_alloc ());
	
	tdb_record_ptr = (PnniT_Djk_TDB_Record*) op_prg_mem_alloc (sizeof (PnniT_Djk_TDB_Record));

	if (tdb_record_ptr == OPC_NIL)
		pnni_rte_error ("Unable to allocate memory for TDB Record creation", OPC_NIL, OPC_NIL);

	tdb_record_ptr->nodal_ig_ptr = pnni_rte_nodal_ig_mem_alloc ();
		
	tdb_record_ptr->link_count = 0;
	
	tdb_record_ptr->horz_link_info_lptr	= op_prg_list_create ();

	tdb_record_ptr->uplink_info_lptr	= op_prg_list_create ();
	
	if (tdb_record_ptr->horz_link_info_lptr == OPC_NIL)
		pnni_rte_error ("Unable to allocate memory to create a list to store Horizontal Link IGs", OPC_NIL, OPC_NIL);
	
	tdb_record_ptr->num_of_connected_end_stations = 0;
	
	tdb_record_ptr->reachability_info_lptr = op_prg_list_create ();

	if (tdb_record_ptr->reachability_info_lptr == OPC_NIL)
		pnni_rte_error ("Unable to allocate memory to create a list to store Reachability Address IGs", OPC_NIL, OPC_NIL);

	tdb_record_ptr->root_distance [PNNIC_METRIC_AW]  = 0.0;
	tdb_record_ptr->root_distance [PNNIC_METRIC_CTD] = 0.0;
	tdb_record_ptr->root_distance [PNNIC_METRIC_CDV] = 0.0;
	
	tdb_record_ptr->back_node_lptr = OPC_NIL;
	
	FRET (tdb_record_ptr);
	}

static PnniT_Djk_Nodal_IG*
pnni_rte_nodal_ig_mem_alloc (void)
	{
	int						count;
	PnniT_Djk_Nodal_IG*		temp_nodal_ig_ptr = OPC_NIL;
	PnniT_Vertex_Data*		temp_vertex_data_ptr = OPC_NIL;
	
	/** Allocates and initialize memory for a Nodal IG DS. It also	**/
	/** allocates memory for its member DS called vertex_data_ptr.	**/	
	FIN (pnni_rte_nodal_ig_mem_alloc ());
	
	temp_nodal_ig_ptr = (PnniT_Djk_Nodal_IG*) op_prg_mem_alloc (sizeof (PnniT_Djk_Nodal_IG));  	
	if (temp_nodal_ig_ptr == OPC_NIL)
		pnni_rte_error ("Unable to allocate memory for Nodal IG creation", OPC_NIL, OPC_NIL);

	temp_vertex_data_ptr = (PnniT_Vertex_Data*) op_prg_mem_alloc (sizeof (PnniT_Vertex_Data));
	if (temp_vertex_data_ptr == OPC_NIL)
		pnni_rte_error ("Unable to allocate memory for Vertex Data creation", OPC_NIL, OPC_NIL);

	/* Initialize variables of Vertex Data DS */
	temp_vertex_data_ptr->pnni_node_id_str = OPC_NIL;
	temp_vertex_data_ptr->pnni_pg_id_str	= OPC_NIL;
	temp_vertex_data_ptr->node_condition   = PnniC_Node_Undef_Condition;
	temp_vertex_data_ptr->complex_node     = OPC_FALSE;
	
	for (count = 0; count < AMSC_QOS_CLASS_COUNT; count++)
		{
		temp_vertex_data_ptr->ra_ig [count] = OPC_NIL;
		}
	
	/* Initialize variables of Nodal IG DS */
	temp_nodal_ig_ptr->vertex_data_ptr  = temp_vertex_data_ptr;
	temp_nodal_ig_ptr->pnni_node_objid  = OPC_OBJID_NULL;
	temp_nodal_ig_ptr->atm_address      = OPC_INT_UNDEF;
	temp_nodal_ig_ptr->parent_node_id_str = OPC_NIL;
	temp_nodal_ig_ptr->parent_node_pg_id_str = OPC_NIL;
	temp_nodal_ig_ptr->restricted_transit = OPC_FALSE;
	temp_nodal_ig_ptr->restricted_branching = OPC_FALSE;

	FRET (temp_nodal_ig_ptr);
	}


static PnniT_Link_IG*
pnni_rte_link_ig_mem_alloc (void)
	{
	PnniT_Link_IG*		link_ig_ptr = OPC_NIL;
	PnniT_Edge_Data*	edge_data_ptr = OPC_NIL;
	
	/** Allocates memory for a link IG DS. It also allocates	**/
	/** memory for one of its member DS called vertex_data_ptr.	**/
	FIN (pnni_rte_link_ig_mem_alloc ());
	
	link_ig_ptr = (PnniT_Link_IG*) op_prg_mem_alloc (sizeof (PnniT_Link_IG));
	if (link_ig_ptr  == OPC_NIL)
		pnni_rte_error ("Unable to allocate memory for Link IG creation", OPC_NIL, OPC_NIL);
	

	edge_data_ptr	= (PnniT_Edge_Data*) op_prg_mem_alloc (sizeof (PnniT_Edge_Data));	
	if (edge_data_ptr == OPC_NIL)
		pnni_rte_error ("Unable to allocate memory for Edge Data creation", OPC_NIL, OPC_NIL);
	
	/* Initialize the member of Edge Data DS */
	edge_data_ptr->local_port_id	= OPC_INT_UNDEF;
	edge_data_ptr->link_condition	= PnniC_Link_Undef_Condition;
	edge_data_ptr->link_type		= PnniC_Undef_Link;

	/* Initialize the members of Link IG DS */
	link_ig_ptr->nbr_node_id_str_ptr		= OPC_NIL;
	link_ig_ptr->nbr_pg_id_str_ptr			= OPC_NIL;
	link_ig_ptr->nbr_port_id				= OPC_INT_UNDEF;
	link_ig_ptr->nbr_node_atm_address		= OPC_INT_UNDEF;
	link_ig_ptr->edge_data_ptr				= edge_data_ptr;
	link_ig_ptr->aggregation_token 			= OPC_INT_UNDEF;
	link_ig_ptr->admin_wt_array			  	= OPC_NIL;
	link_ig_ptr->outgoing_raig_lptr			= OPC_NIL;
	link_ig_ptr->incoming_raig_lptr			= OPC_NIL;
	link_ig_ptr->constituent_links_count	= 0;
	link_ig_ptr->constituent_links_array 	= OPC_NIL;
	
	FRET (link_ig_ptr);
	}


static PnniT_Nhl_Info*
pnni_rte_nhl_mem_alloc (void)
	{
	PnniT_Nhl_Info*		nhl_ptr = OPC_NIL;
	
	FIN (pnni_rte_nhl_mem_alloc ());
	
	nhl_ptr = (PnniT_Nhl_Info*) op_prg_mem_alloc (sizeof (PnniT_Nhl_Info));
	
	nhl_ptr->lgn_pg_id_str_ptr = OPC_NIL;
	nhl_ptr->lgn_node_id_str_ptr = OPC_NIL;
	
	FRET (nhl_ptr);
	}


static PnniT_PGL_Info*
pnni_rte_pgl_info_mem_alloc (void)
	{
	PnniT_PGL_Info*		pgl_info_ptr = OPC_NIL;
	
	FIN (pnni_rte_pgl_info_mem_alloc ());
	
	pgl_info_ptr = (PnniT_PGL_Info*) op_prg_mem_alloc (sizeof (PnniT_PGL_Info));
	pgl_info_ptr->atm_address_info_array = OPC_NIL;
	pgl_info_ptr->pgl_prio = 0;
	pgl_info_ptr->index = OPC_INT_UNDEF;
	
	FRET (pgl_info_ptr);
	}


static void*
pnni_rte_array_elements_add (void* array, int count, int elem_size)
	{
	void*       new_array;

    /** This procedure allocates a new array of size old 	**/
    /** size plus one and copies the elements of the   		**/
    /** original array into the new array.  The old array   **/
    /** is deallocated and the new array is returned.       **/
    FIN (pnni_rte_array_elements_add (array, count, elem_size));

    /* Allocate the array. If this fails, the called    */
    /* procedure will handle the error.                 */
    new_array = (void *) op_prg_mem_alloc ((count + 1) * elem_size);

    /* If there were any elements previously, copy      */
    /* them into the new array.                         */
    if (count != 0)
        {
        /* Copy the old array into the new array. */
        op_prg_mem_copy (array, new_array, count * elem_size);

        /* Deallocate the old array. */
        op_prg_mem_free (array);
        }

    /* Return the new array pointer. */
    FRET (new_array);
    }





			/**********************************************************/
			/*                                                        */
			/* 					SUPPORT FUNCTIONS					  */
			/*--------------------------------------------------------*/
			/* Functions to print out errors and diagnostic messages  */
			/**********************************************************/

static void
pnni_rte_error (const char* msg0, const char* msg1, const char* msg2)
	{
	FIN (pnni_rte_error (char*, char*, char*));
	
	op_sim_end ("PNNI Manager: ", msg0, msg1, msg2);
	
	FOUT;
	}
 

#if 0
static void
pnni_rte_global_address_map_print (void)
	{
#if 0	
	int 					index = 0;
	AtmT_Address_Map*		address_map_ptr = OPC_NIL;
	char *					msg = OPC_NIL;
#endif

	FIN (pnni_rte_global_address_map_print ());

#if 0	
	if (atm_address_map_list_ptr == OPC_NIL)
		FOUT;

	printf ("\n--------------------------------------------------------\n");
	printf ("                ATM Address Translation Table            \n");
	printf ("---------------------------------------------------------\n");
	printf (" ATM Flat Address         |      ATM Hierarchical Address\n");                    	
	printf ("---------------------------------------------------------\n");

	for (index = 0; index < op_prg_list_size (atm_address_map_list_ptr); index++)
		{
		address_map_ptr = (AtmT_Address_Map*) op_prg_list_access (atm_address_map_list_ptr, index);

		printf ("%-30d", address_map_ptr->flat_address);

		msg = atm_node_id_string_get (address_map_ptr->hierarchical_address);
		printf ("%s\n", msg);
		
		op_prg_mem_free (msg);
		}
#endif
	
	FOUT;
	}
		
#endif 


static void
pnni_rte_low_level_tdb_diag (void)
	{
	
	List*						node_key_lptr = OPC_NIL;
	int							rec_index = OPC_INT_UNDEF;
	PnniT_Djk_Nodal_IG*			nodal_ig_ptr = OPC_NIL;
	char 						temp_str [128] = "\0";
	char*						rec_key = OPC_NIL;
	PnniT_Djk_TDB_Record*		tdb_rec_ptr = OPC_NIL;
	int							index = OPC_INT_UNDEF;
	PnniT_Link_IG*				hlink_ptr = OPC_NIL;
	PnniT_Reachable_Address_IG*	raddr_ptr = OPC_NIL;
	
	FIN (pnni_rte_low_level_tdb_diag ());
	
	if (lowest_level_tdb_ptr == OPC_NIL)
		{
		printf ("There are no entries in the Global TDB list\n");
		FOUT;
		}
	
	node_key_lptr = 
		prg_string_hash_table_keys_get (lowest_level_tdb_ptr->nodal_info_htable_ptr);
	
	for (rec_index = 0; rec_index < op_prg_list_size (node_key_lptr); rec_index ++)
		{
		rec_key = (char*) op_prg_list_access (node_key_lptr, rec_index);
		
		tdb_rec_ptr = (PnniT_Djk_TDB_Record *) 
			prg_string_hash_table_item_get (lowest_level_tdb_ptr->nodal_info_htable_ptr, rec_key);
		
		if (tdb_rec_ptr == OPC_NIL)
			continue;
		
		printf ("Nodal Information Group\n");
		printf ("-----------------------\n");
		
		nodal_ig_ptr = tdb_rec_ptr->nodal_ig_ptr;
		printf ("\t");
		printf ("Node ID is 		: %s\n", nodal_ig_ptr->vertex_data_ptr->pnni_node_id_str);
		
		printf ("\t");
		printf ("Node Address is 	: %d\n", nodal_ig_ptr->atm_address);
		
		strcpy (temp_str, ((nodal_ig_ptr->vertex_data_ptr->node_condition == PnniC_Node_Active) ? "Active":"Inactive"));
		printf ("\t");
		printf ("Node Condition is	: %s\n", temp_str);
		
		printf ("\t");
		strcpy (temp_str, ((nodal_ig_ptr->vertex_data_ptr->complex_node == OPC_TRUE)? "Complex":"Simple"));
		printf ("Node Type is 		: %s\n", temp_str);

		printf ("\n\n");
		
		if (tdb_rec_ptr->link_count > 0)
			{
			printf ("Horizontal Link Information Group\n");
			printf ("---------------------------------\n");
			}
		
		for (index = 0; index < tdb_rec_ptr->link_count; index ++)
			{
			hlink_ptr = (PnniT_Link_IG *) op_prg_list_access (tdb_rec_ptr->horz_link_info_lptr, index);
			
			printf ("\t");
			printf ("Neighbor Node is	: %s\n", hlink_ptr->nbr_node_id_str_ptr);

			strcpy (temp_str, ((hlink_ptr->edge_data_ptr->link_condition == PnniC_Link_Condition_Up)?"Active":"Inactive"));			
			printf ("\t");
			printf ("Link Condition is	: %s\n", temp_str);
					
			printf ("\t");
			printf ("Local Port ID is	: %d\n", hlink_ptr->edge_data_ptr->local_port_id);
					
			printf ("\t");
			printf ("Neighbor Port ID is	: %d\n", hlink_ptr->nbr_port_id);
		
			printf ("\n");
			}
		
		printf ("\n\n");
		
		if (tdb_rec_ptr->num_of_connected_end_stations)
			{
			printf ("Reachable Address Information Group\n");
			printf ("-----------------------------------\n");
			}
		
		for (index = 0; index < tdb_rec_ptr->num_of_connected_end_stations; index ++)
			{
			raddr_ptr = (PnniT_Reachable_Address_IG*) op_prg_list_access (tdb_rec_ptr->reachability_info_lptr, index);
			
			printf ("\t");
			printf ("Reachable Address is	: %s\n", atm_node_id_string_get (raddr_ptr->reachable_address));
			
			printf ("\t");
			printf ("Local Port ID is  		: %d\n", raddr_ptr->port_id);
			
			printf ("\n");
			}
		
		printf ("\n");
		
		}

		op_prg_list_free (node_key_lptr);
		op_prg_mem_free (node_key_lptr);

	FOUT;
	}
	
static void
pnni_rte_hi_level_tdb_diag (void)
	{

	char 						temp_str [128] = "\0";
	int							index = OPC_INT_UNDEF;
	int							count;
	char						*pg_id_str, *node_id_str;
	
	PnniT_Djk_TDB*				tdb_ptr = OPC_NIL;
	PnniT_Djk_TDB_Record*		tdb_rec_ptr = OPC_NIL;
	PnniT_Djk_Nodal_IG*			nodal_ig_ptr = OPC_NIL;
	PnniT_Link_IG**				temp_array;
	PnniT_Link_IG				*hlink_ptr = OPC_NIL, 
								*uplink_ptr = OPC_NIL,
								*const_link_ptr = OPC_NIL;

	FIN (pnni_rte_hi_level_tdb_diag ());
	
	tdb_ptr = lowest_level_tdb_ptr;
	
	pg_id_str 	= tdb_ptr->pgl_pg_id_str_ptr;
	node_id_str = tdb_ptr->pgl_node_id_str_ptr;
	
	if (pg_id_str == OPC_NIL)
		{
		printf ("This node has no representation at higher layers\n");
		
		FOUT;
		}
			
	tdb_ptr = (PnniT_Djk_TDB*) prg_string_hash_table_item_get (gbl_tdb_hash_table_ptr, pg_id_str);
	
	while (1)
		{
		tdb_rec_ptr = (PnniT_Djk_TDB_Record *) prg_string_hash_table_item_get (tdb_ptr->nodal_info_htable_ptr, node_id_str);
		
		if (tdb_rec_ptr == OPC_NIL)
			break;
		
		printf ("Nodal Information Group\n");
		printf ("-----------------------\n");
		
		nodal_ig_ptr = tdb_rec_ptr->nodal_ig_ptr;
		printf ("\t");
		printf ("Node ID is 		: %s\n", nodal_ig_ptr->vertex_data_ptr->pnni_node_id_str);
		
		printf ("\t");
		printf ("Peer Group ID is	: %s\n", nodal_ig_ptr->vertex_data_ptr->pnni_pg_id_str);
		
		printf ("\t");
		printf ("Node Address is 	: %d\n", nodal_ig_ptr->atm_address);
		
		strcpy (temp_str, ((nodal_ig_ptr->vertex_data_ptr->node_condition == PnniC_Node_Active) ? "Active":"Inactive"));
		printf ("\t");
		printf ("Node Condition is	: %s\n", temp_str);
		
		printf ("\t");
		strcpy (temp_str, ((nodal_ig_ptr->vertex_data_ptr->complex_node == OPC_TRUE)? "Complex":"Simple"));
		printf ("Node Type is 		: %s\n", temp_str);

		printf ("\n\n");
		
		if (tdb_rec_ptr->link_count > 0)
			{
			printf ("LGN Horizontal Links\n");
			printf ("--------------------\n");
			
		
			for (index = 0; index < tdb_rec_ptr->link_count; index ++)
				{
				hlink_ptr = (PnniT_Link_IG *) op_prg_list_access (tdb_rec_ptr->horz_link_info_lptr, index);
			
				printf ("\t");
				printf ("Neighbor Node is	: %s\n", hlink_ptr->nbr_node_id_str_ptr);

				strcpy (temp_str, ((hlink_ptr->edge_data_ptr->link_condition == PnniC_Link_Condition_Up)?"Active":"Inactive"));			
				printf ("\t");
				printf ("Link Condition is	: %s\n", temp_str);
					
				printf ("\t");
				printf ("Local Port ID is	: %d\n", hlink_ptr->edge_data_ptr->local_port_id);
					
				printf ("\t");
				printf ("Abstracts links connected to following nodes\n");

				for (count = 0; count < hlink_ptr->constituent_links_count; count++)
					{
					temp_array = (PnniT_Link_IG**) hlink_ptr->constituent_links_array;
					
					const_link_ptr = (PnniT_Link_IG*) temp_array [count];
					
					printf ("\t\t");
					printf ("%d) %s from port %d\n", count, const_link_ptr->nbr_node_id_str_ptr,
															const_link_ptr->edge_data_ptr->local_port_id);
					}
						
				printf ("\n");
				}
		
			printf ("\n\n");
			}
		
		if (op_prg_list_size (tdb_rec_ptr->uplink_info_lptr) > 0)
			{
			printf ("Induced Uplink List\n");
			printf ("-------------------\n");
			
			for (index = 0; index < op_prg_list_size (tdb_rec_ptr->uplink_info_lptr); index ++)
				{
				uplink_ptr = (PnniT_Link_IG*) op_prg_list_access (tdb_rec_ptr->uplink_info_lptr, index);
				printf ("\t");
				printf ("Neighbor Node is	: %s\n", uplink_ptr->nbr_node_id_str_ptr);

				strcpy (temp_str, ((uplink_ptr->edge_data_ptr->link_condition == PnniC_Link_Condition_Up)?"Active":"Inactive"));			
				printf ("\t");
				printf ("Link Condition is	: %s\n", temp_str);
					
				printf ("\t");
				printf ("Local Port ID is	: %d\n", uplink_ptr->edge_data_ptr->local_port_id);
					
				printf ("\t");
				printf ("Neighbor Port ID is	: %d\n", uplink_ptr->nbr_port_id);

				printf ("\t");
				printf ("Abstracts links connected to following nodes\n");

				for (count = 0; count < uplink_ptr->constituent_links_count; count++)
					{
					temp_array = (PnniT_Link_IG**) uplink_ptr->constituent_links_array;
					
					const_link_ptr = (PnniT_Link_IG*) temp_array [count];
					
					printf ("\t\t");
					printf ("%d) %s\n", count, const_link_ptr->nbr_node_id_str_ptr);
					}
						
				printf ("\n");
				}
			
			printf ("\n\n");
				
			}
		
		pg_id_str 	= tdb_ptr->pgl_pg_id_str_ptr;
		node_id_str = tdb_ptr->pgl_node_id_str_ptr;
	
		if (pg_id_str == OPC_NIL)
			{
			/* Exit the while loop */
			break;
			}
			
		tdb_ptr = (PnniT_Djk_TDB*) prg_string_hash_table_item_get (gbl_tdb_hash_table_ptr, pg_id_str);
		
		} /* end of while */

	FOUT;
	}

static void
pnni_rte_tdb_summary_diag (void)
	{
	List*	tdb_key_lptr = OPC_NIL;
	int		total_tdbs;
	int		index;
	
	FIN (pnni_rte_tdb_summary_diag ());
	
	/* Print out hi-level info on the global TDB list */
	tdb_key_lptr = prg_string_hash_table_keys_get (gbl_tdb_hash_table_ptr);
	
	total_tdbs = op_prg_list_size (tdb_key_lptr);
	
	printf ("Total Number of TDBs is	:%d\n", total_tdbs);
	
	for (index = 0; index < total_tdbs; index ++)
		{
		printf ("TDB peer group id is %s\n", (char*) op_prg_list_access (tdb_key_lptr, index));
		}
	
	op_prg_list_free (tdb_key_lptr);
	op_prg_mem_free (tdb_key_lptr);

	FOUT;
	}

static void
pnni_rte_spt_hop_list_diag (PrgT_String_Hash_Table* hop_htable_ptr)
	{
	PnniT_Djk_Vertex   *hop_node_ptr, *back_node_ptr;
	PnniT_Djk_Edge	   *path_ptr;
	int					hop_index, hop_count;
	List*				hop_list_ptr;
	char*				hop_node_str = OPC_NIL;
	int					i;
	
	/** Prints a list of hops. **/
	FIN (pnni_rte_spt_hop_list_diag (hop_list_ptr));
	
		
	hop_list_ptr = (PrgT_List *) prg_string_hash_table_keys_get (hop_htable_ptr);	

	hop_count = op_prg_list_size (hop_list_ptr);
		
	
	for (hop_index = 0; hop_index < hop_count; hop_index++)
		{
		/* Get current hop. */
		hop_node_str = (char*) op_prg_list_access (hop_list_ptr, hop_index);
		
		hop_node_ptr = (PnniT_Djk_Vertex*) prg_string_hash_table_item_get (hop_htable_ptr, hop_node_str);		

		printf ("\n=======================\n");

		printf ("Node ID: 		%s\n", hop_node_ptr->vertex_data_ptr->pnni_node_id_str);		
		printf ("Pg ID    		%s\n", hop_node_ptr->vertex_data_ptr->pnni_pg_id_str);		
		printf ("Root Distance	%f\n", hop_node_ptr->root_distance [0]);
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

	op_prg_list_free (hop_list_ptr);
	op_prg_mem_free (hop_list_ptr);
	

	FOUT;
	}

static Boolean				
pnni_rte_node_info_sim_attr_get (Boolean trace_active)
	{
	static 	Boolean		sim_attr_val 			= OPC_FALSE;
	static 	Boolean	   	val_already_obtained 	= OPC_FALSE;
	
	/* This function gets and caches the simulation attribute: 	*/
	/* ATM VC Routes Export		 								*/
	FIN (pnni_rte_node_info_sim_attr_get ());
	
	/* Check if the sim attr has already been read */
	if ( ! val_already_obtained )
		{
		/* Reset flag */
		val_already_obtained = OPC_TRUE;
		
		/* Check if the attr exists */
		if (! op_ima_sim_attr_exists ("PNNI Node Information") ||
			! op_ima_sim_attr_get (OPC_IMA_TOGGLE, "PNNI Node Information", &sim_attr_val))
			{
			/* Print an error message */
			if (trace_active)
				op_prg_odb_print_major ("Unable to obtain simulation attribute: PNNI Node Information", OPC_NIL);
			}
		}
	
	FRET (sim_attr_val);
   	} /* End pnni_rte_node_info_sim_attr_get () */


double
pnni_rte_start_time_sim_attr_get (Boolean trace_active)
	{
	static 	double		sim_attr_val 			= 0.1;
	static 	Boolean	   	val_already_obtained 	= OPC_FALSE;
	
	/* This function gets and caches the simulation attribute: 	*/
	/* ATM Routing Stop Time	 								*/
	FIN (pnni_rte_start_time_sim_attr_get ());
	
	/* Check if the sim attr has already been read */
	if ( ! val_already_obtained )
		{
		/* Reset flag */
		val_already_obtained = OPC_TRUE;
		
		/* Check if the attr exists */
		if (! op_ima_sim_attr_exists ("PNNI Start Time") ||
			! op_ima_sim_attr_get (OPC_IMA_DOUBLE, "PNNI Start Time", &sim_attr_val))
			{
			/* Print an error message */
			if (trace_active)
				op_prg_odb_print_major ("Unable to obtain simulation attribute: PNNI Start Time", OPC_NIL);
			}
		}
	
	FRET (sim_attr_val);
   	} /* End pnni_rte_start_time_sim_attr_get () */




/* End of Function Block */

/* Undefine optional tracing in FIN/FOUT/FRET */
/* The FSM has its own tracing code and the other */
/* functions should not have any tracing.		  */
#undef FIN_TRACING
#define FIN_TRACING

#undef FOUTRET_TRACING
#define FOUTRET_TRACING

#if defined (__cplusplus)
extern "C" {
#endif
	void pnni_rte (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_pnni_rte_init (int * init_block_ptr);
	void _op_pnni_rte_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_pnni_rte_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_pnni_rte_alloc (VosT_Obtype, int);
	void _op_pnni_rte_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
pnni_rte (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (pnni_rte ());

		{
		/* Temporary Variables */
		Evhandle							evh;
		
		/* Variables used for interrupt handling */
		int									intrpt_type;
		int									intrpt_code;
		Boolean								lgn_src = OPC_FALSE;
		Boolean								lgn_instantiated = OPC_FALSE;
		
		Ici*  								nhl_ici_ptr = OPC_NIL;
		Ici*								lgn_hlink_ici_ptr = OPC_NIL;
		
		Objid								ext_rte_comp_attr_objid;
		Objid								ext_rte_child_objid;
		int									num_ext_routes;
		int									num_routes;
		int									end_stn_atm_addr;
		int									outgoing_port_id;
		
		AtmT_VP_Desc*						vp_desc_ptr = OPC_NIL;
		
		/* Variables for handling failure or recovery	*/
		PnniT_Intrpt_Type					type_of_intrpt;
		Objid								source_objid = OPC_OBJID_NULL;
		int									port_count = OPC_INT_UNDEF;
		int									count = OPC_INT_UNDEF;
		int									failed_port_num = OPC_INT_UNDEF;
		AtmT_Port_Desc*						port_desc_ptr = OPC_NIL;
		Boolean								neighbor_node_failed = OPC_FALSE;
		Boolean								complete_failure = OPC_FALSE;
		/* End of Temporary Variables */


		FSM_ENTER ("pnni_rte")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (ext_rte_config) enter executives **/
			FSM_STATE_ENTER_UNFORCED (0, "ext_rte_config", state0_enter_exec, "pnni_rte [ext_rte_config enter execs]")
				FSM_PROFILE_SECTION_IN ("pnni_rte [ext_rte_config enter execs]", state0_enter_exec)
				{
				/* Schedule a self interrupt to wait for all the nodes	*/
				/* to complete populating their TDB's. This is done so  */
				/* that we can start configuration of static external	*/
				/* routes.												*/
				op_intrpt_schedule_self (op_sim_time (), 0);
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (1,"pnni_rte")


			/** state (ext_rte_config) exit executives **/
			FSM_STATE_EXIT_UNFORCED (0, "ext_rte_config", "pnni_rte [ext_rte_config exit execs]")
				FSM_PROFILE_SECTION_IN ("pnni_rte [ext_rte_config exit execs]", state0_exit_exec)
				{
				intrpt_type = op_intrpt_type ();
				intrpt_code = op_intrpt_code ();
				type_of_intrpt = PnniC_Undef_Intrpt;
				
				/* Find if this node is a possible LGN and instantiate	*/
				if (pnni_rte_lgn_instantiate () == OPC_COMPCODE_SUCCESS)
					{
				
					if (LTRACE_ACTIVE)
					op_prg_odb_print_major ("Atleast one LGN Instantiated", OPC_NIL);
				
					lgn_instantiated = OPC_TRUE;	
					}
				
				/************** External Static Route Configuration **********/
						
				/* Get the objid for the compound attribute that store external routes */
				op_ima_obj_attr_get (pnni_parms_objid, "Static External Routes", &ext_rte_comp_attr_objid);
								
				/* Coun the number of external routes configured on this node */
				num_ext_routes = op_topo_child_count (ext_rte_comp_attr_objid, OPC_OBJTYPE_GENERIC);
						
				/* Read and store each external route information in a global address map list */
				for (num_routes = 0; num_routes < num_ext_routes; num_routes++)
					{
					/* Obtain external static route information */
					ext_rte_child_objid = op_topo_child (ext_rte_comp_attr_objid, OPC_OBJTYPE_GENERIC, num_routes);	
					op_ima_obj_attr_get (ext_rte_child_objid, "End Station ATM Address", &end_stn_atm_addr);
					op_ima_obj_attr_get (ext_rte_child_objid, "Port ID", &outgoing_port_id);
									
					if (gbl_end_station_address_map_list_ptr != OPC_NIL)
						{		
						/* Loop thru the global address map list and ensure that end-stn addr	*/
						/* specified in the external route attribute has been identified as an	*/
						/* internally reachable address by someother NNI node.					*/						
						if (pnni_rte_end_station_address_map_find (end_stn_atm_addr) != OPC_NIL)
							{
							if (LTRACE_ACTIVE)
								{
								op_prg_odb_print_major ("Configuring an external route on node", OPC_NIL);
								}
											
							/* Obtain the RAIG parameters for the link leading to external end-station node */	
							port_desc_ptr = &atm_state_ptr->port_data.port_array [outgoing_port_id];
							vp_desc_ptr   = &port_desc_ptr->vp_data.vp_array [AMSC_ATM_DEFAULT_VPI];
											
							/* Create an address map and store in a global table */
							if (pnni_rte_end_station_address_map_create (end_stn_atm_addr, OPC_INT_UNDEF, 
											 atm_state_ptr->in_stream_map.port_array [outgoing_port_id],
											 pnni_node_id, vp_desc_ptr->qos_level_aptr,
											 port_desc_ptr->link_id [0], PnniC_Rte_Static_External) == OPC_COMPCODE_FAILURE)
								{
								pnni_rte_error ("Unable to create address map for external static route", OPC_NIL, OPC_NIL);
								}		
							}
						else
							{
							pnni_rte_error ("No end station configured with specified external ATM address", OPC_NIL, OPC_NIL);
							}
										
						} /* (if gbl_end_station_address_map_list_ptr == OPC_NIL) */
									
					} 
				}
				FSM_PROFILE_SECTION_OUT (state0_exit_exec)


			/** state (ext_rte_config) transition processing **/
			FSM_PROFILE_SECTION_IN ("pnni_rte [ext_rte_config trans conditions]", state0_trans_conds)
			FSM_INIT_COND (NHL_INTRPT)
			FSM_TEST_COND (FAIL || RECOVER)
			FSM_TEST_COND (LGN_SPAWN)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("ext_rte_config")
			FSM_PROFILE_SECTION_OUT (state0_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 5, state5_enter_exec, ;, "NHL_INTRPT", "", "ext_rte_config", "border_node", "tr_24", "pnni_rte [ext_rte_config -> border_node : NHL_INTRPT / ]")
				FSM_CASE_TRANSIT (1, 2, state2_enter_exec, ;, "FAIL || RECOVER", "", "ext_rte_config", "topology_update", "tr_25", "pnni_rte [ext_rte_config -> topology_update : FAIL || RECOVER / ]")
				FSM_CASE_TRANSIT (2, 7, state7_enter_exec, ;, "LGN_SPAWN", "", "ext_rte_config", "pgl_node", "tr_38", "pnni_rte [ext_rte_config -> pgl_node : LGN_SPAWN / ]")
				FSM_CASE_TRANSIT (3, 1, state1_enter_exec, ;, "default", "", "ext_rte_config", "idle", "tr_0", "pnni_rte [ext_rte_config -> idle : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (idle) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "idle", state1_enter_exec, "pnni_rte [idle enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"pnni_rte")


			/** state (idle) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "idle", "pnni_rte [idle exit execs]")
				FSM_PROFILE_SECTION_IN ("pnni_rte [idle exit execs]", state1_exit_exec)
				{
				intrpt_type = op_intrpt_type ();
				intrpt_code = op_intrpt_code ();
				type_of_intrpt = PnniC_Undef_Intrpt;
				
				if ((intrpt_type == OPC_INTRPT_REMOTE) && (intrpt_code == PNNIC_UPDATE_INTRPT))
					{
					/* The pnni module received a remote interrupt from the signaling	*/
					/* module indicating that there is a change in the available		*/
					/* bandwidth on its port. This can be either due to setup of a new	*/
					/* call or the teardown of a call.									*/
					pnni_rte_qos_level_changes_update ();
					}
				
				/* Print the Nodal information to a file if requested 	*/
				/* when we receive an endsim interrupt.					*/
				if ((intrpt_type == OPC_INTRPT_ENDSIM) && (pnni_rte_node_info_sim_attr_get (OPC_FALSE) == OPC_TRUE))
					{	
					pnni_rte_node_information_print (lowest_level_tdb_ptr, pnni_module_id, gbl_tdb_hash_table_ptr);
					}
				}
				FSM_PROFILE_SECTION_OUT (state1_exit_exec)


			/** state (idle) transition processing **/
			FSM_PROFILE_SECTION_IN ("pnni_rte [idle trans conditions]", state1_trans_conds)
			FSM_INIT_COND (FAIL || RECOVER)
			FSM_TEST_COND (NHL_INTRPT)
			FSM_TEST_COND (LGN_HORZ_INTRPT)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("idle")
			FSM_PROFILE_SECTION_OUT (state1_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 2, state2_enter_exec, ;, "FAIL || RECOVER", "", "idle", "topology_update", "tr_2", "pnni_rte [idle -> topology_update : FAIL || RECOVER / ]")
				FSM_CASE_TRANSIT (1, 5, state5_enter_exec, ;, "NHL_INTRPT", "", "idle", "border_node", "tr_21", "pnni_rte [idle -> border_node : NHL_INTRPT / ]")
				FSM_CASE_TRANSIT (2, 8, state8_enter_exec, ;, "LGN_HORZ_INTRPT", "", "idle", "lgn_node", "tr_47", "pnni_rte [idle -> lgn_node : LGN_HORZ_INTRPT / ]")
				FSM_CASE_TRANSIT (3, 1, state1_enter_exec, ;, "default", "", "idle", "idle", "tr_8", "pnni_rte [idle -> idle : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (topology_update) enter executives **/
			FSM_STATE_ENTER_FORCED (2, "topology_update", state2_enter_exec, "pnni_rte [topology_update enter execs]")
				FSM_PROFILE_SECTION_IN ("pnni_rte [topology_update enter execs]", state2_enter_exec)
				{
				/* -------------------------------------------------------- */
				/* WHICH NODE ATTAINS THIS STATE:                           */
				/*      - This state is attained by all physical level      */
				/*        nodes.                                            */
				/* -------------------------------------------------------- */
				/* WHEN IS THIS STATE ATTAINED:                             */
				/*      - A Link or a Node fails/recovers in the network.   */
				/*      - A significant change in resource availability     */
				/*        has occured.                                      */
				/* -------------------------------------------------------- */
				/* WHAT DOES THIS STATE DO:                                 */
				/*      - Update TDB with state of links and nodes.         */
				/*                                                          */
				/*      - Update TDB with latest resource availability      */
				/*        parameters. Updation should take care of low      */
				/*        level nodes, LGNs, aggregation in LGN Horz links, */
				/*        Uplinks and Induced uplinks.                      */
				/* -------------------------------------------------------- */
				
				/* Get the source of the interrupt	*/
				source_objid = op_intrpt_source ();
				
				/* Check whether the source is this node in	*/
				/* which case a node failure or recovery 	*/
				/* has occured.								*/
				if (pnni_node_id == source_objid)
					{
					if (intrpt_type == OPC_INTRPT_FAIL)
						{
						type_of_intrpt = PnniC_Node_Fail;
						}
					else
						{
						type_of_intrpt = PnniC_Node_Rec;
						}
				
					pnni_rte_node_failure_recovery_handle (type_of_intrpt);
							
					if (LTRACE_ACTIVE)
						{
						if (type_of_intrpt == PnniC_Node_Fail)
							{
							op_prg_odb_print_major ("Failing Node", OPC_NIL);
							}
						else
							{
							op_prg_odb_print_major ("Recovering Node", OPC_NIL);
							}
						}
					}
				else
					{
					/* If a node failure or recovery did not 	*/
					/* occur, check whether a link failure or 	*/
					/* recovery occured to any links connected 	*/
					/* to this node.							*/
					
					port_count = atm_state_ptr->port_data.port_count;
					
					/* Go through all the connected ports in this node	*/
					for (count = 0; count < port_count; count++)
						{
						port_desc_ptr = &atm_state_ptr->port_data.port_array [count];
						
						if (!port_desc_ptr->logical_port)
							{
							/* Physical port. */
							if (source_objid == port_desc_ptr->link_id [0])
								{
								/* Found the link that failed or recovered	*/
								failed_port_num = count;
							
								if (intrpt_type == OPC_INTRPT_FAIL)
									{
									type_of_intrpt = PnniC_Link_Fail;
									
									/* Signals the ATM_sig process to drop	*/
									/* all calls through the port. 			*/
									ams_atm_failure_signal_to_sigmod (sigmod_objid, failed_port_num, source_objid);
									}
								else
									{
									type_of_intrpt = PnniC_Link_Rec;
									}
								
								/* we need to update the topology database.			*/		
								pnni_rte_link_failure_recovery_handle (failed_port_num, type_of_intrpt, OPC_FALSE);
						
								break;
								}
							}
						else
							{
							/* Logical port. */
							if (intrpt_type == OPC_INTRPT_FAIL)
								{	
								type_of_intrpt = PnniC_Link_Fail;
								
								if (ams_atm_ima_check_link_failure (port_desc_ptr, source_objid, 
									&complete_failure) == OPC_COMPCODE_SUCCESS)
									{
									/* The logical port was affected. If not complete failure we will only reset the calls. */
									ams_atm_failure_signal_to_sigmod (sigmod_objid, count, source_objid);
									
									if (complete_failure)
										{
										/* we need to update the topology database.			*/		
										pnni_rte_link_failure_recovery_handle (count, type_of_intrpt, OPC_FALSE);
										}
									
									break;
									}
								}
							else
								{
								type_of_intrpt = PnniC_Link_Rec;
										
								if (ams_atm_ima_check_link_recovery (port_desc_ptr, source_objid, &complete_failure)
									== OPC_COMPCODE_SUCCESS)
									{
									/* we need to update the topology database.			*/		
									pnni_rte_link_failure_recovery_handle (count, type_of_intrpt, OPC_FALSE);
									
									break;
									}
								}
							}
							
						if (source_objid == port_desc_ptr->node_id)
							{
							/* The neighboring node connected to	*/
							/* this port has failed.				*/
							neighbor_node_failed = OPC_TRUE;				
							}
						}
					}
				
				if (neighbor_node_failed)
					{
					/* The neighboring node has failed	*/
					/* Determine all ports connected to	*/
					/* the neighboring node.			*/
					port_count = atm_state_ptr->port_data.port_count;
					
					/* Go through all the connected ports in this node	*/
					for (count = 0; count < port_count; count++)
						{
						port_desc_ptr = &atm_state_ptr->port_data.port_array [count];
						
						if (source_objid == port_desc_ptr->node_id)
							{
							/* Signals the ATM_sig process to drop all calls through the port. */
							ams_atm_failure_signal_to_sigmod (sigmod_objid, count, OPC_OBJID_INVALID);
							}
						}
					}
				}
				FSM_PROFILE_SECTION_OUT (state2_enter_exec)

			/** state (topology_update) exit executives **/
			FSM_STATE_EXIT_FORCED (2, "topology_update", "pnni_rte [topology_update exit execs]")


			/** state (topology_update) transition processing **/
			FSM_PROFILE_SECTION_IN ("pnni_rte [topology_update trans conditions]", state2_trans_conds)
			FSM_INIT_COND (LGN_NODE)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("topology_update")
			FSM_PROFILE_SECTION_OUT (state2_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 7, state7_enter_exec, ;, "LGN_NODE", "", "topology_update", "pgl_node", "tr_68", "pnni_rte [topology_update -> pgl_node : LGN_NODE / ]")
				FSM_CASE_TRANSIT (1, 1, state1_enter_exec, ;, "default", "", "topology_update", "idle", "tr_96", "pnni_rte [topology_update -> idle : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (init) enter executives **/
			FSM_STATE_ENTER_FORCED_NOLABEL (3, "init", "pnni_rte [init enter execs]")
				FSM_PROFILE_SECTION_IN ("pnni_rte [init enter execs]", state3_enter_exec)
				{
				/* Initialize state variables */
				pnni_rte_sv_init ();
				
				/* Publish  this process in a registry */
				pnni_rte_process_register ();
				
				/* Obtain neighbor information */
				neighbor_data_ptr = ams_neighbor_data_build ();
				ams_neighbor_notify (neighbor_data_ptr, AMSC_MTYPE_ATM_CLIENT);
				
				}
				FSM_PROFILE_SECTION_OUT (state3_enter_exec)

			/** state (init) exit executives **/
			FSM_STATE_EXIT_FORCED (3, "init", "pnni_rte [init exit execs]")


			/** state (init) transition processing **/
			FSM_TRANSIT_FORCE (4, state4_enter_exec, ;, "default", "", "init", "notif", "tr_11", "pnni_rte [init -> notif : default / ]")
				/*---------------------------------------------------------*/



			/** state (notif) enter executives **/
			FSM_STATE_ENTER_UNFORCED (4, "notif", state4_enter_exec, "pnni_rte [notif enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (9,"pnni_rte")


			/** state (notif) exit executives **/
			FSM_STATE_EXIT_UNFORCED (4, "notif", "pnni_rte [notif exit execs]")
				FSM_PROFILE_SECTION_IN ("pnni_rte [notif exit execs]", state4_exit_exec)
				{
				intrpt_type = op_intrpt_type ();
				intrpt_code = op_intrpt_code ();
				
				if (NEIGHBOR_NOTIFY)
					{
					/* This is a 'neighbor notify' signal */
					if (LTRACE_ACTIVE)
						{
				    	op_prg_odb_print_major ("Received neighbor notification.", OPC_NIL);
						}
				
					/* Handle the neighbor notification */
					ams_neighbor_interrupt_handle (neighbor_data_ptr, pnni_rte_nbr_intrpt_proc, OPC_NIL);
				
					/* Be on the loop until the ATM State Pointer is inialized by ATM Switch module */
					if ((ams_neighbor_notify_is_complete (neighbor_data_ptr) == OPC_TRUE) &&
				        (atm_state_ptr->vp_state_configured != OPC_TRUE))
						{
						/* The ATM state information is not yet configured. Schedule self interrupt.*/
						evh = op_intrpt_schedule_self (op_sim_time (), AMSC_ATM_NOTIFY_CHECK);
						if (op_ev_valid (evh) == OPC_FALSE)
							pnni_rte_error ("Unable to schedule self interrupt for configuration.",	OPC_NIL, OPC_NIL);
						}	
				
					}
				
				else if (NEIGHBOR_NOTIFY_CHECK)
					{
					/* This is a self interrupt that was scheduled to have this	*/
					/* process wake up and determine if the ATm state is 		*/
					/* configured yet.											*/
					if (ams_neighbor_notify_is_complete (neighbor_data_ptr) == OPC_TRUE &&
						atm_state_ptr->vp_state_configured != OPC_TRUE)
						{
						/* The ATM state is not yet configured. Schedule self	*/
						/* interrupt.											*/
						evh = op_intrpt_schedule_self (op_sim_time (), AMSC_ATM_NOTIFY_CHECK);
						if (op_ev_valid (evh) == OPC_FALSE)
							pnni_rte_error ("Unable to schedule self interrupt for configuration.",
								OPC_NIL, OPC_NIL);
						}
					}
				
				}
				FSM_PROFILE_SECTION_OUT (state4_exit_exec)


			/** state (notif) transition processing **/
			FSM_PROFILE_SECTION_IN ("pnni_rte [notif trans conditions]", state4_trans_conds)
			FSM_INIT_COND (NOTIFY_COMPLETE)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("notif")
			FSM_PROFILE_SECTION_OUT (state4_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 6, state6_enter_exec, ;, "NOTIFY_COMPLETE", "", "notif", "layer_sync", "tr_32", "pnni_rte [notif -> layer_sync : NOTIFY_COMPLETE / ]")
				FSM_CASE_TRANSIT (1, 4, state4_enter_exec, ;, "default", "", "notif", "notif", "tr_14", "pnni_rte [notif -> notif : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (border_node) enter executives **/
			FSM_STATE_ENTER_FORCED (5, "border_node", state5_enter_exec, "pnni_rte [border_node enter execs]")
				FSM_PROFILE_SECTION_IN ("pnni_rte [border_node enter execs]", state5_enter_exec)
				{
				/* -------------------------------------------------------- */
				/* WHICH NODE ATTAINS THIS STATE:                           */
				/* This state is attained by a physical level node if       */
				/*      - It is a Border Node of a peer group               */
				/* -------------------------------------------------------- */
				/* WHEN IS THIS STATE ATTAINED:                             */
				/*      - A PGL of an adjacent peer group sends out a NHL   */
				/*        interrupt as a forced interrupt.                  */
				/* -------------------------------------------------------- */
				/* WHAT DOES THIS STATE DO:                                 */
				/*      - Create Uplinks to Upnodes.                        */
				/*                                                          */
				/*      - Create Induced Uplinks to Upnodes that are not    */
				/*        in immediate parent peer groups.                  */
				/*                                                          */
				/*      - Create LGN Hlinks if this node is hierarchically  */
				/*        imbalanced and hence a peer to a LGN.             */
				/* -------------------------------------------------------- */
				
				nhl_ici_ptr  = op_intrpt_ici ();
				
				if (nhl_ici_ptr == OPC_NIL)
					pnni_rte_error ("Unable to obtain reference to NHL ICI", OPC_NIL, OPC_NIL);
				
				/* Handle the NHL interrupt by creating a uplink */
				pnni_rte_uplink_create (nhl_ici_ptr);
				
				}
				FSM_PROFILE_SECTION_OUT (state5_enter_exec)

			/** state (border_node) exit executives **/
			FSM_STATE_EXIT_FORCED (5, "border_node", "pnni_rte [border_node exit execs]")


			/** state (border_node) transition processing **/
			FSM_PROFILE_SECTION_IN ("pnni_rte [border_node trans conditions]", state5_trans_conds)
			FSM_INIT_COND (LGN_NODE || HRCHY_IMBALANCED)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("border_node")
			FSM_PROFILE_SECTION_OUT (state5_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 7, state7_enter_exec, ;, "LGN_NODE || HRCHY_IMBALANCED", "", "border_node", "pgl_node", "tr_70", "pnni_rte [border_node -> pgl_node : LGN_NODE || HRCHY_IMBALANCED / ]")
				FSM_CASE_TRANSIT (1, 1, state1_enter_exec, ;, "default", "", "border_node", "idle", "tr_86", "pnni_rte [border_node -> idle : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (layer_sync) enter executives **/
			FSM_STATE_ENTER_UNFORCED (6, "layer_sync", state6_enter_exec, "pnni_rte [layer_sync enter execs]")
				FSM_PROFILE_SECTION_IN ("pnni_rte [layer_sync enter execs]", state6_enter_exec)
				{
				op_prg_odb_bkpt ("pnni_rte_nbr_notif_complete");
				
				/* Schedule a dummy interrupt to allow ATM Layer */
				/* to complete address auto-assignment			 */
				op_intrpt_schedule_self (op_sim_time (), 0);
				}
				FSM_PROFILE_SECTION_OUT (state6_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (13,"pnni_rte")


			/** state (layer_sync) exit executives **/
			FSM_STATE_EXIT_UNFORCED (6, "layer_sync", "pnni_rte [layer_sync exit execs]")
				FSM_PROFILE_SECTION_IN ("pnni_rte [layer_sync exit execs]", state6_exit_exec)
				{
				if (ATM_ADDRESS_RESOLVED)
					{
					/* Get a handle to the global hash table of the PGL priorities	*/
					gbl_pgl_prio_htable_ptr = pnni_rte_support_pgl_prio_htable_get ();
				
					/* Parse Hierarchial Address information. Create Node Id */
					/* and Peer Group Ids at various levels of the hierarchy.*/
					pnni_rte_level_information_build (atm_state_ptr->atm_address, pnni_parms_objid);
				
					/* Set the PGl priorities in the global hash table so 	*/
					/* that computation can be done on which node in each	*/
					/* group at each level is going to be the leader.		*/
					pnni_rte_pgl_prio_set ();
					}
				}
				FSM_PROFILE_SECTION_OUT (state6_exit_exec)


			/** state (layer_sync) transition processing **/
			FSM_PROFILE_SECTION_IN ("pnni_rte [layer_sync trans conditions]", state6_trans_conds)
			FSM_INIT_COND (ATM_ADDRESS_RESOLVED)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("layer_sync")
			FSM_PROFILE_SECTION_OUT (state6_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 9, state9_enter_exec, ;, "ATM_ADDRESS_RESOLVED", "", "layer_sync", "pnni_start", "tr_98", "pnni_rte [layer_sync -> pnni_start : ATM_ADDRESS_RESOLVED / ]")
				FSM_CASE_TRANSIT (1, 6, state6_enter_exec, ;, "default", "", "layer_sync", "layer_sync", "tr_36", "pnni_rte [layer_sync -> layer_sync : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (pgl_node) enter executives **/
			FSM_STATE_ENTER_UNFORCED (7, "pgl_node", state7_enter_exec, "pnni_rte [pgl_node enter execs]")
				FSM_PROFILE_SECTION_IN ("pnni_rte [pgl_node enter execs]", state7_enter_exec)
				{
				/* -------------------------------------------------------- */
				/* WHICH NODE ATTAINS THIS STATE:                           */
				/* This state is attained if this node is                   */
				/*      - A Peer group leader (OR)                          */
				/*      - A hierarchically imbalanced node.                 */
				/*      - A Peer group leader and hierarchically imbalanced */
				/* -------------------------------------------------------- */
				/* WHAT DOES THIS STATE DO:                                 */
				/*      Send NHL interrupts to all border nodes.            */
				/* -------------------------------------------------------- */
				/* A self-interrupt is scheduled because:                   */
				/*      1) A PGL has to wait until all lower-level TDBs are */
				/*         initialized before we start sending NHL          */
				/*         interrupts to remote border nodes.               */
				/*                                                          */
				/*      2) Consider a remote node sending NHL to this hrchy */
				/*         imbalanced node to be a PGL too. This state is   */
				/*         attained by a forced interrupt from remote PGL.  */
				/*         We have to wait to get off the process invocation*/
				/*         of remote node before this node can send NHL to  */
				/*         that remote node as a forced interrupt.          */
				/* -------------------------------------------------------- */
				
				pgl_evh = op_intrpt_schedule_self (op_sim_time (), 0);
				}
				FSM_PROFILE_SECTION_OUT (state7_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (15,"pnni_rte")


			/** state (pgl_node) exit executives **/
			FSM_STATE_EXIT_UNFORCED (7, "pgl_node", "pnni_rte [pgl_node exit execs]")
				FSM_PROFILE_SECTION_IN ("pnni_rte [pgl_node exit execs]", state7_exit_exec)
				{
				intrpt_type = op_intrpt_type ();
				intrpt_code = op_intrpt_code ();
				lgn_src  	= OPC_TRUE;
				type_of_intrpt = PnniC_Undef_Intrpt;
				
				if (SELF_INTRPT)
				    {
				    /* Create Nodal Hierarchy List (NHL) */
				    nhl_ici_ptr = pnni_rte_nhl_create ();
				
				     /* NHLs can be NIL if this node is trying to send       */
					 /* NHL for a second time. This can happen if this node  */
				     /* is a PGL and hierarchically imbalanced.              */
				     if (nhl_ici_ptr != OPC_NIL)
						 {
				         if (LTRACE_ACTIVE)
							 op_prg_odb_print_major ("NHL Created", OPC_NIL);
				
				             /* Send remote interrupts to border nodes of        */
				             /* neighboring peer groups.                         */
				             pnni_rte_nbr_pg_border_node_inform (nhl_ici_ptr);
				         }
					}
				
				/* Print the Nodal information to a file if requested 	*/
				/* when we receive an endsim interrupt.					*/
				if ((intrpt_type == OPC_INTRPT_ENDSIM) && (pnni_rte_node_info_sim_attr_get (OPC_FALSE) == OPC_TRUE))
					{
					pnni_rte_node_information_print (lowest_level_tdb_ptr, pnni_module_id, gbl_tdb_hash_table_ptr);
					}
				}
				FSM_PROFILE_SECTION_OUT (state7_exit_exec)


			/** state (pgl_node) transition processing **/
			FSM_PROFILE_SECTION_IN ("pnni_rte [pgl_node trans conditions]", state7_trans_conds)
			FSM_INIT_COND (FAIL || RECOVER)
			FSM_TEST_COND (NHL_INTRPT)
			FSM_TEST_COND (LGN_HORZ_INTRPT)
			FSM_TEST_COND (SELF_INTRPT)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("pgl_node")
			FSM_PROFILE_SECTION_OUT (state7_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 2, state2_enter_exec, ;, "FAIL || RECOVER", "", "pgl_node", "topology_update", "tr_52", "pnni_rte [pgl_node -> topology_update : FAIL || RECOVER / ]")
				FSM_CASE_TRANSIT (1, 5, state5_enter_exec, ;, "NHL_INTRPT", "", "pgl_node", "border_node", "tr_56", "pnni_rte [pgl_node -> border_node : NHL_INTRPT / ]")
				FSM_CASE_TRANSIT (2, 8, state8_enter_exec, ;, "LGN_HORZ_INTRPT", "", "pgl_node", "lgn_node", "tr_60", "pnni_rte [pgl_node -> lgn_node : LGN_HORZ_INTRPT / ]")
				FSM_CASE_TRANSIT (3, 1, state1_enter_exec, ;, "SELF_INTRPT", "", "pgl_node", "idle", "tr_72", "pnni_rte [pgl_node -> idle : SELF_INTRPT / ]")
				FSM_CASE_TRANSIT (4, 7, state7_enter_exec, ;, "default", "", "pgl_node", "pgl_node", "tr_79", "pnni_rte [pgl_node -> pgl_node : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (lgn_node) enter executives **/
			FSM_STATE_ENTER_FORCED (8, "lgn_node", state8_enter_exec, "pnni_rte [lgn_node enter execs]")
				FSM_PROFILE_SECTION_IN ("pnni_rte [lgn_node enter execs]", state8_enter_exec)
				{
				/* -------------------------------------------------------- */
				/* WHICH NODE ATTAINS THIS STATE:                           */
				/* This state is attained by a physical level node if       */
				/*      - It is a Peer Group Leader                         */
				/* -------------------------------------------------------- */
				/* WHEN IS THIS STATE ATTAINED:                             */
				/*      - When the border nodes of this group send out a    */
				/*        LGN_HORZ_LINK interrupt after the border node     */
				/*        has sent out a NHL interrupt.                     */
				/* -------------------------------------------------------- */
				/* WHAT DOES THIS STATE DO:                                 */
				/*      - Create LGN Horizontal Links at higher levels      */
				/* -------------------------------------------------------- */
				
				/* Obtain reference to the ICI */
				lgn_hlink_ici_ptr = op_intrpt_ici ();
				
				if (lgn_hlink_ici_ptr == OPC_NIL)
					pnni_rte_error ("Unable to obtain reference to LGN Hlink ICI", OPC_NIL, OPC_NIL);
				
				
				/* Create a LGN Horizontal Link */
				pnni_rte_lgn_hlink_create (lgn_hlink_ici_ptr);
				
				/* Destroy the ICI */
				op_ici_destroy (lgn_hlink_ici_ptr);
				}
				FSM_PROFILE_SECTION_OUT (state8_enter_exec)

			/** state (lgn_node) exit executives **/
			FSM_STATE_EXIT_FORCED (8, "lgn_node", "pnni_rte [lgn_node exit execs]")


			/** state (lgn_node) transition processing **/
			FSM_PROFILE_SECTION_IN ("pnni_rte [lgn_node trans conditions]", state8_trans_conds)
			FSM_INIT_COND (LGN_NODE)
			FSM_DFLT_COND
			FSM_TEST_LOGIC ("lgn_node")
			FSM_PROFILE_SECTION_OUT (state8_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 7, state7_enter_exec, ;, "LGN_NODE", "", "lgn_node", "pgl_node", "tr_65", "pnni_rte [lgn_node -> pgl_node : LGN_NODE / ]")
				FSM_CASE_TRANSIT (1, 1, state1_enter_exec, ;, "default", "", "lgn_node", "idle", "tr_84", "pnni_rte [lgn_node -> idle : default / ]")
				}
				/*---------------------------------------------------------*/



			/** state (pnni_start) enter executives **/
			FSM_STATE_ENTER_UNFORCED (9, "pnni_start", state9_enter_exec, "pnni_rte [pnni_start enter execs]")
				FSM_PROFILE_SECTION_IN ("pnni_rte [pnni_start enter execs]", state9_enter_exec)
				{
				/* Obtain reference to global variables */
				gbl_link_failure_list_ptr 	= pnni_rte_support_failed_links_list_get ();
				gbl_tdb_hash_table_ptr 		= pnni_rte_support_tdb_htable_get ();
				gbl_end_station_address_map_list_ptr
											= pnni_rte_support_address_map_get ();
				
				/* Schedule an interrupt to start PNNI routing 			*/
				op_intrpt_schedule_self (op_sim_time () + pnni_rte_start_time_sim_attr_get (OPC_FALSE), 0);
				}
				FSM_PROFILE_SECTION_OUT (state9_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (19,"pnni_rte")


			/** state (pnni_start) exit executives **/
			FSM_STATE_EXIT_UNFORCED (9, "pnni_start", "pnni_rte [pnni_start exit execs]")
				FSM_PROFILE_SECTION_IN ("pnni_rte [pnni_start exit execs]", state9_exit_exec)
				{
				/* Get the signaling module object ID	*/
				/* for this stck that the routing 		*/
				/* module is connected to.				*/
				sigmod_objid = ams_atm_sigmod_find (pnni_module_id);
				
				/* Get the Peer Group ID string which will be used as a key to index TDBs */
				lowest_level_peer_grp_id_string = atm_peer_group_id_string_get (atm_peer_group_id_ptr_array [0]);
				
				/* Get the Node ID string which will be used as key to index records within a TDB */
				lowest_level_node_id_string = atm_node_id_string_get (atm_node_id_ptr_array [0]);
				
				/* Create a TDB for this Peer Group if not created yet 	*/
				lowest_level_tdb_ptr = pnni_rte_tdb_create (lowest_level_peer_grp_id_string, atm_peer_group_id_ptr_array [0], PNNIC_LEVEL_LOW);
				
				/* Update entries in the TDB for the lowest level 		*/
				pnni_rte_tdb_lowest_level_populate (lowest_level_tdb_ptr);
				
				/* Compute the peer group leaders for each group and each level	*/
				pnni_rte_pgl_compute ();
				}
				FSM_PROFILE_SECTION_OUT (state9_exit_exec)


			/** state (pnni_start) transition processing **/
			FSM_TRANSIT_FORCE (0, state0_enter_exec, ;, "default", "", "pnni_start", "ext_rte_config", "tr_100", "pnni_rte [pnni_start -> ext_rte_config : default / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (3,"pnni_rte")
		}
	}




void
_op_pnni_rte_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
#if defined (OPD_ALLOW_ODB)
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = __LINE__+1;
#endif

	FIN_MT (_op_pnni_rte_diag ())

	if (1)
		{

		/* Diagnostic Block */

		BINIT
		{
		if (op_prg_odb_ltrace_active ("haddr") == OPC_TRUE)
			{
			if (atm_address_info_sptr != OPC_NIL)
				{	
				atm_address_summary_print (pnni_module_id, atm_address_info_sptr, atm_node_id_ptr_array, atm_peer_group_id_ptr_array);
				}	
			else
				{
				printf ("----------------------------------------\n");
				printf ("The Address Information is not built yet\n");
				printf ("----------------------------------------\n");
				}
			}
		
		if (op_prg_odb_ltrace_active ("tdb") == OPC_TRUE)
			{
			/* Prints out a summary on TDBs */
			pnni_rte_tdb_summary_diag ();
			}
		
		if (op_prg_odb_ltrace_active ("tdbhi") == OPC_TRUE)
			{
			/* Prints out node's information from hi-level PGs */
			pnni_rte_hi_level_tdb_diag ();
			}
			
		if (op_prg_odb_ltrace_active ("tdblow") == OPC_TRUE)
			{
			/* Print out information for the lowest_level TDB */
			/* for this node's peer group.					  */
			pnni_rte_low_level_tdb_diag ();
			}
		
		if (op_prg_odb_ltrace_active ("spt00") == OPC_TRUE)
			{
			PnniT_Djk_TDB_Record * tdb_rec_ptr = (PnniT_Djk_TDB_Record *) 
				prg_string_hash_table_item_get (lowest_level_tdb_ptr->nodal_info_htable_ptr, 
												lowest_level_node_id_string);	
		
			pnni_rte_spt_hop_list_diag (tdb_rec_ptr->shortest_path_tree_htable_array [0][0]);
			}
		}

		/* End of Diagnostic Block */

		}

	FOUT
#endif /* OPD_ALLOW_ODB */
	}




void
_op_pnni_rte_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_pnni_rte_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_pnni_rte_svar function. */
#undef pnni_module_id
#undef pnni_node_id
#undef pnni_port_id
#undef call_control_module_id
#undef to_call_control_stream_index
#undef from_call_control_stream_index
#undef atm_state_ptr
#undef atm_address_info_sptr
#undef atm_node_id_ptr_array
#undef atm_peer_group_id_ptr_array
#undef neighbor_data_ptr
#undef aal_module_id
#undef modmem_ptr
#undef own_proc_record_handle
#undef layer_proc_record_handle
#undef lowest_level_peer_grp_id_string
#undef lowest_level_node_id_string
#undef lowest_level_tdb_ptr
#undef hrchy_imbalanced
#undef pgl_evh
#undef pnni_parms_objid
#undef gbl_link_failure_list_ptr
#undef gbl_tdb_hash_table_ptr
#undef gbl_end_station_address_map_list_ptr
#undef nhl_sent_already
#undef gbl_pgl_prio_htable_ptr
#undef node_name_table
#undef my_node_name
#undef sigmod_objid

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_pnni_rte_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_pnni_rte_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (pnni_rte)",
		sizeof (pnni_rte_state));
	*init_block_ptr = 6;

	FRET (obtype)
	}

VosT_Address
_op_pnni_rte_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	pnni_rte_state * ptr;
	FIN_MT (_op_pnni_rte_alloc (obtype))

	ptr = (pnni_rte_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "pnni_rte [init enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_pnni_rte_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	pnni_rte_state		*prs_ptr;

	FIN_MT (_op_pnni_rte_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (pnni_rte_state *)gen_ptr;

	if (strcmp ("pnni_module_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->pnni_module_id);
		FOUT
		}
	if (strcmp ("pnni_node_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->pnni_node_id);
		FOUT
		}
	if (strcmp ("pnni_port_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->pnni_port_id);
		FOUT
		}
	if (strcmp ("call_control_module_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->call_control_module_id);
		FOUT
		}
	if (strcmp ("to_call_control_stream_index" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->to_call_control_stream_index);
		FOUT
		}
	if (strcmp ("from_call_control_stream_index" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->from_call_control_stream_index);
		FOUT
		}
	if (strcmp ("atm_state_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->atm_state_ptr);
		FOUT
		}
	if (strcmp ("atm_address_info_sptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->atm_address_info_sptr);
		FOUT
		}
	if (strcmp ("atm_node_id_ptr_array" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->atm_node_id_ptr_array);
		FOUT
		}
	if (strcmp ("atm_peer_group_id_ptr_array" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->atm_peer_group_id_ptr_array);
		FOUT
		}
	if (strcmp ("neighbor_data_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->neighbor_data_ptr);
		FOUT
		}
	if (strcmp ("aal_module_id" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->aal_module_id);
		FOUT
		}
	if (strcmp ("modmem_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->modmem_ptr);
		FOUT
		}
	if (strcmp ("own_proc_record_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->own_proc_record_handle);
		FOUT
		}
	if (strcmp ("layer_proc_record_handle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->layer_proc_record_handle);
		FOUT
		}
	if (strcmp ("lowest_level_peer_grp_id_string" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->lowest_level_peer_grp_id_string);
		FOUT
		}
	if (strcmp ("lowest_level_node_id_string" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->lowest_level_node_id_string);
		FOUT
		}
	if (strcmp ("lowest_level_tdb_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->lowest_level_tdb_ptr);
		FOUT
		}
	if (strcmp ("hrchy_imbalanced" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->hrchy_imbalanced);
		FOUT
		}
	if (strcmp ("pgl_evh" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->pgl_evh);
		FOUT
		}
	if (strcmp ("pnni_parms_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->pnni_parms_objid);
		FOUT
		}
	if (strcmp ("gbl_link_failure_list_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->gbl_link_failure_list_ptr);
		FOUT
		}
	if (strcmp ("gbl_tdb_hash_table_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->gbl_tdb_hash_table_ptr);
		FOUT
		}
	if (strcmp ("gbl_end_station_address_map_list_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->gbl_end_station_address_map_list_ptr);
		FOUT
		}
	if (strcmp ("nhl_sent_already" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->nhl_sent_already);
		FOUT
		}
	if (strcmp ("gbl_pgl_prio_htable_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->gbl_pgl_prio_htable_ptr);
		FOUT
		}
	if (strcmp ("node_name_table" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->node_name_table);
		FOUT
		}
	if (strcmp ("my_node_name" , var_name) == 0)
		{
		*var_p_ptr = (void *) (prs_ptr->my_node_name);
		FOUT
		}
	if (strcmp ("sigmod_objid" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->sigmod_objid);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

