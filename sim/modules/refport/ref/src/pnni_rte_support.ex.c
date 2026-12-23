/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/pnni/pnni_rte_support.ex.c (34633 bytes, 973 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/*************************************************************/
/**															**/
/** NOTE: Check that the following functions are not used	**/
/** by DV or PNNI before deleting this file in phase1   	**/
/** 	1. pnni_rte_support_address_map_get					**/
/**		2. pnni_rte_end_station_address_map_find			**/
/**		3. pnni_rte_link_status_find						**/
/**															**/
/*************************************************************/

/* pnni_rte_support.ex.c */

/****************************************/
/*      Copyright (c) 1987-2008         */
/*      by OPNET Technologies, Inc.     */
/*      (A Delaware Corporation)        */
/*  7255 Woodmont Av., Suite 250       */
/*     Bethesda, MD 20814, U.S.A.       */
/*          All Rights Reserved.        */
/****************************************/

#define PNNIC_EXPORT DLLEXPORT

/***** Includes *****/
#include <opnet.h>
#include <ams_atm_interfaces_v3.h>
#include <pnni.h>
#include <pnni_tdb_ptypes.h>
#include <pnni_rte_ptypes.h>
#include <oms_tan.h>

/*----- (SECTION - GLOBAL VARIABLE DECLARATIONS)------------------*/
/* Following variables are visible to functions in this file only */
/* An external function needs to call xxx_get () functions in this*/
/* file to obtain reference to following variables.				  */
/*----------------------------------------------------------------*/ 

/* A global topology map will be maintained to check for reachability */
static Topology*	global_atm_topology_map_ptr = OPC_NIL;
 
/* A global list to indicate the objid's of the links that  */
/* have failed in the network.                              */
static List*	global_link_failure_list_ptr = OPC_NIL;
 
/* Global hash table to maintain TDBs for all peer groups */
static PrgT_String_Hash_Table*	global_tdb_hash_table_ptr = OPC_NIL;

/* A global list of address and port mapping of all end stations */
/* configured as external static routes thru attribute interface */
static List*    global_end_stn_addr_map_ext_lptr = OPC_NIL;

/* A global list of address and port mapping of all end stations */
/* configured as internal static routes, discovered using ILMI   */
static List*    global_end_stn_addr_map_int_lptr = OPC_NIL;
 
/* Global hash table to maintain mapping between the IP network address	*/
/* and the list of ATM addresses in that IP network domain.				*/
static PrgT_String_Hash_Table* gbl_net_addr_htable_ptr = OPC_NIL;

/* Global hash table to maintain the list of PGL 	*/
/* priorities for every group in every level.		*/
static PrgT_String_Hash_Table* global_pgl_prio_htable_ptr = OPC_NIL;

/* Global variable to indicate the type of routing	*/
/* protocol that is being used in the ATM network	*/
static AmsT_Rte_Protocol atm_routing_protocol = AmsC_Rte_Protocol_Undef;


/************************************************/
/*												*/
/* Function to obtain reference to Topology Map */
/*												*/
/************************************************/
PNNIC_EXPORT Topology*
pnni_rte_support_topology_map_get (void)
	{
	/** Function used to return global variable	**/
	/** used to store the topology map.			**/
	FIN (pnni_rte_support_topology_map_get (void));

	if (global_atm_topology_map_ptr == OPC_NIL)
		{
		/* The attribute ATM needs to be defined on all ATM aware nodes and links */
		global_atm_topology_map_ptr = op_rte_topo_from_objids_mask ("ATM", "enabled");

		if (op_prg_odb_ltrace_active ("pnni_rte"))
			op_rte_topo_print (global_atm_topology_map_ptr);
		}
	
	FRET (global_atm_topology_map_ptr);
	}



/*****************************************************/
/*													 */
/* Function to obtain reference to Failed Links list */ 
/*													 */
/*****************************************************/
PNNIC_EXPORT List*
pnni_rte_support_failed_links_list_get (void)
	{
	/** Function used to return reference to 	**/
	/** list that stores the list of failed links*/
	FIN (pnni_rte_support_failed_links_list_get (void));

	if (global_link_failure_list_ptr == OPC_NIL)
		global_link_failure_list_ptr = op_prg_list_create ();

	FRET (global_link_failure_list_ptr);
	}


/*****************************************************/
/*													 */
/* Function to obtain reference to Topology Databases*/ 
/*													 */
/*****************************************************/
PNNIC_EXPORT PrgT_String_Hash_Table*
pnni_rte_support_tdb_htable_get (void)
	{
	FIN (pnni_rte_support_tdb_htable_get (void));

	if (global_tdb_hash_table_ptr == OPC_NIL)
		global_tdb_hash_table_ptr = (PrgT_String_Hash_Table *) prg_string_hash_table_create (20, MAX_ID_LEN);

	FRET (global_tdb_hash_table_ptr);
	}


/*****************************************************/
/*													 */
/* Function to obtain reference to the PGL Priorities*/ 
/*													 */
/*****************************************************/
PNNIC_EXPORT PrgT_String_Hash_Table*
pnni_rte_support_pgl_prio_htable_get (void)
	{
	FIN (pnni_rte_support_tdb_htable_get (void));

	if (global_pgl_prio_htable_ptr == OPC_NIL)
		global_pgl_prio_htable_ptr = (PrgT_String_Hash_Table *) prg_string_hash_table_create (20, MAX_ID_LEN);

	FRET (global_pgl_prio_htable_ptr);
	}


PNNIC_EXPORT void
pnni_rte_routing_protocol_set (AmsT_Rte_Protocol rte_protocol)
	{
	/** Function sets the routing protocol	**/
	/** running in the ATM network.			**/
	FIN (pnni_rte_routing_protocol_set (rte_protocol));
	
	atm_routing_protocol = rte_protocol;
	
	FOUT;
	}


PNNIC_EXPORT AmsT_Rte_Protocol
pnni_rte_routing_protocol_get (void)
	{
	/** Function returns the routing protocol	**/
	/** running in the ATM network.				**/
	FIN (pnni_rte_routing_protocol_get ());
	
	FRET (atm_routing_protocol);
	}


/*************************************************************/
/*															 */
/* Function to obtain reference to End Station Address Map	 */
/*															 */
/*************************************************************/
PNNIC_EXPORT List*
pnni_rte_support_address_map_get (void)
	{
	
	FIN (pnni_rte_support_address_map_get (void));
	
	/* Initialize the list for internal address maps	*/
	if (global_end_stn_addr_map_int_lptr == OPC_NIL)
		global_end_stn_addr_map_int_lptr = op_prg_list_create ();

	/* Initialize the list for external address maps	*/	
	if (global_end_stn_addr_map_ext_lptr == OPC_NIL)
		global_end_stn_addr_map_ext_lptr = op_prg_list_create ();
	
	FRET (global_end_stn_addr_map_int_lptr);
	}


/***********************************************************/
/*														   */
/* Function that creates the global hash table to maintain */
/* a mapping of IP network address and ATM addresses.	   */
/*														   */
/***********************************************************/
PNNIC_EXPORT PrgT_String_Hash_Table*
pnni_rte_net_addr_hash_table_get (void)
	{
	FIN (pnni_rte_net_addr_hash_table_get (void));

	if (gbl_net_addr_htable_ptr == OPC_NIL)
		{
		gbl_net_addr_htable_ptr = (PrgT_String_Hash_Table*) prg_string_hash_table_create (20, 64);
		}

	FRET (gbl_net_addr_htable_ptr);
	}

# if 0
PNNIC_EXPORT Compcode
pnni_rte_end_station_address_map_create (int nbr_faddr, int nni_node_faddr,
                int nni_port_id,            /* port id connected to the end-station */
                Objid nni_node_objid,       /* NNI node connected to end-station    */
                List* last_mile_qos_lptr,   /* Qos levels on the last mile link     */
                Objid last_mile_objid,      /* Objid of the last mile link          */
                PnniT_Rte_Type  rte_type    /* route is either internal or external */)

    {
    PnniT_End_Station_Address_Map*  address_map_ptr = OPC_NIL;

    /** This function creates an end-station address map and inserts into a global list **/
    FIN (pnni_rte_end_station_address_map_create (<args>));

    /* Allocate memory to store end station node address mapping information    */
    address_map_ptr = (PnniT_End_Station_Address_Map*)
                        op_prg_mem_alloc (sizeof (PnniT_End_Station_Address_Map));

    if (address_map_ptr == OPC_NIL)
            FRET (OPC_COMPCODE_FAILURE);

    /* Fill in the address map structure.   */
    address_map_ptr->nbr_flat_address           = nbr_faddr;
    address_map_ptr->atm_port_id                = nni_port_id;
    address_map_ptr->ntwk_node_objid            = nni_node_objid;
    address_map_ptr->link_condition             = pnni_rte_link_status_find (last_mile_objid);
    address_map_ptr->incoming_raig_lptr         = last_mile_qos_lptr;
    address_map_ptr->ntwk_node_flat_address     = nni_node_faddr;

    if (rte_type == PnniC_Rte_Static_Internal)
        {
        /* Insert the reachable address info in a global list. */
        op_prg_list_insert (global_end_stn_addr_map_int_lptr, address_map_ptr, OPC_LISTPOS_HEAD);
        }
    else
        {
        /* Insert the static external route in a global list */
        op_prg_list_insert (global_end_stn_addr_map_ext_lptr, address_map_ptr, OPC_LISTPOS_HEAD);
        }

    FRET (OPC_COMPCODE_SUCCESS);
    }
#endif

PNNIC_EXPORT Compcode
pnni_rte_end_station_address_map_create (int nbr_faddr, int nni_node_faddr,
                int nni_port_id,            			/* port id connected to the end-station */
                Objid nni_node_objid,       			/* NNI node connected to end-station    */
                AtmT_QoS_Level** last_mile_qos_aptr,   	/* Qos levels on the last mile link     */
                Objid last_mile_objid,      			/* Objid of the last mile link          */
                PnniT_Rte_Type  rte_type    			/* route is either internal or external */)

    {
    PnniT_End_Stn_Info*  address_map_ptr = OPC_NIL;

    /** This function creates an end-station address map and inserts into a global list **/
    FIN (pnni_rte_end_station_address_map_create (<args>));

    /* Allocate memory to store end station node address mapping information    */
    address_map_ptr = (PnniT_End_Stn_Info*) op_prg_mem_alloc (sizeof (PnniT_End_Stn_Info));

    if (address_map_ptr == OPC_NIL)
            FRET (OPC_COMPCODE_FAILURE);

    /* Fill in the address map structure.   */
    address_map_ptr->end_stn_atm_addr           = nbr_faddr;
    address_map_ptr->port_id               		= nni_port_id;
    address_map_ptr->ntwk_node_objid            = nni_node_objid;
    address_map_ptr->link_condition             = pnni_rte_link_status_find (last_mile_objid);
    address_map_ptr->outgoing_raig_lptr         = pnni_rte_raig_set (last_mile_qos_aptr);
    address_map_ptr->ntwk_node_atm_addr		    = nni_node_faddr;

    if (rte_type == PnniC_Rte_Static_Internal)
        {
        /* Insert the reachable address info in a global list. */
        op_prg_list_insert (global_end_stn_addr_map_int_lptr, address_map_ptr, OPC_LISTPOS_HEAD);
        }
    else
        {
        /* Insert the static external route in a global list */
        op_prg_list_insert (global_end_stn_addr_map_ext_lptr, address_map_ptr, OPC_LISTPOS_HEAD);
        }

    FRET (OPC_COMPCODE_SUCCESS);
    }


PNNIC_EXPORT PnniT_End_Stn_Info*
pnni_rte_end_station_address_map_find (int end_station_flat_address)
	{
	PnniT_End_Stn_Info* 	end_stn_addr_map_ptr = OPC_NIL;
	int						end_station_list_size, map_size;
	List*					end_stn_addr_map_int_lptr = OPC_NIL;
	List*					end_stn_addr_map_ext_lptr = OPC_NIL;
	AmsT_Rte_Protocol  		rte_protocol = pnni_rte_routing_protocol_get ();

	/** Given a destination flat address, this function locates its	**/
	/** address map. It first searches the list of internal static	**/
	/** routes and then searches in the list of external static rtes**/
	FIN (pnni_rte_end_station_address_map_find (void));
   
	if (rte_protocol == AmsC_Rte_Protocol_Exp_PNNI)
		end_stn_addr_map_int_lptr = pnni_gbl_support_address_map_get();
	else
		end_stn_addr_map_int_lptr = pnni_rte_support_address_map_get ();
	
	if (end_stn_addr_map_int_lptr != OPC_NIL)
		{
		/* Find the match for destination node in the global address map 	*/
		end_station_list_size = op_prg_list_size (end_stn_addr_map_int_lptr);

		/* Loop thru the global map to find the node objid of the network 	*/
		/* node which connects to the source and destination end stations.	*/
		/* Try the list of internal static routes first */
		for (map_size = 0; map_size < end_station_list_size; map_size++)
			{
			/* Obtain next entry in the global map list.					*/
			end_stn_addr_map_ptr = (PnniT_End_Stn_Info*) 
									op_prg_list_access (end_stn_addr_map_int_lptr, map_size);
			
			/* Get the network node's objids if the flat addresses match. 	*/
			if (end_station_flat_address == end_stn_addr_map_ptr->end_stn_atm_addr)
				{
				FRET (end_stn_addr_map_ptr);
				}
			}

		/* Try and locate in the list of external static routes */
		if (end_stn_addr_map_ext_lptr != OPC_NIL)
			{
			/* Find the match for destination node in the global address map 	*/
			end_station_list_size = op_prg_list_size (end_stn_addr_map_ext_lptr);

			/* Loop thru the global map to find the node objid of the network 	*/
			/* node which connects to the source and destination end stations.	*/
			for (map_size = 0; map_size < end_station_list_size; map_size++)
				{
				/* Obtain next entry in the global map list.					*/
				end_stn_addr_map_ptr = (PnniT_End_Stn_Info*) 
										op_prg_list_access (end_stn_addr_map_ext_lptr, map_size);
			
				/* Get the network node's objids if the flat addresses match. 	*/
				if (end_station_flat_address == end_stn_addr_map_ptr->end_stn_atm_addr)
					{
					FRET (end_stn_addr_map_ptr);
					}
				}
			}
	
		/* An address map was not found in the global table */	
		FRET (OPC_NIL);
		}

	/* No end stations exist in the network */
	FRET (OPC_NIL);
	}


PNNIC_EXPORT PnniT_Link_Condition
pnni_rte_link_status_find (Objid connected_link_id)
	{
	Boolean condition;
	
	/** Determine the link condition **/
	FIN (pnni_rte_link_status_find (Objid connected_link_id));

	op_ima_obj_attr_get (connected_link_id, "condition", &condition);
	
	if (condition == OPC_BOOLINT_ENABLED)
		{
		FRET (PnniC_Link_Condition_Up);
		}
	else
		{
		FRET (PnniC_Link_Condition_Down);
		}
	}


PNNIC_EXPORT void
pnni_rte_destination_nni_node_info_set (int dest_end_stn_faddr, Objid dest_nni_node_objid,
										int dest_nni_node_faddr, char* dest_nni_node_id_str, 
										char* dest_nni_pg_id_str, PnniT_DTL** dtl_pptr)
	{
	/** This function is used to set the information to be used by	**/
	/** destination NNI node in the network. 						**/
	FIN (pnni_rte_destination_nni_node_info_set (<args>));

	if (*(dtl_pptr) == OPC_NIL)
		{
		/* If a DTL structure does not exist yet, create one */
		*(dtl_pptr) = pnni_sig_dtl_mem_alloc ();
		}

	/* Start setting the fields in the main DTL stack */		
    (*(dtl_pptr))->dest_ntwk_node_objid 		= dest_nni_node_objid;
	(*(dtl_pptr))->dest_flat_address			= dest_end_stn_faddr;
	(*(dtl_pptr))->dest_ntwk_node_flat_address 	= dest_nni_node_faddr;
	
	if (dest_nni_node_id_str != OPC_NIL)
		{	
		(*(dtl_pptr))->dest_node_id_str     = (char*) op_prg_mem_alloc (strlen (dest_nni_node_id_str) + 1);
		strcpy ((*(dtl_pptr))->dest_node_id_str, dest_nni_node_id_str);
		}

	if (dest_nni_pg_id_str != OPC_NIL)
		{	
		(*(dtl_pptr))->dest_pg_id_str		= (char*) op_prg_mem_alloc (strlen (dest_nni_pg_id_str) + 1);
		strcpy ((*(dtl_pptr))->dest_pg_id_str, dest_nni_pg_id_str);
		}
	
	FOUT;
	}

PNNIC_EXPORT AtmT_ATM_State*
pnni_rte_nbr_node_atm_state_discover (int neighbor_atm_address, Objid neighbor_node_objid)
	{
    List*           proc_record_handle_list_ptr = OPC_NIL;
    int             record_handle_list_size 	= OPC_INT_UNDEF;
    OmsT_Pr_Handle  process_record_handle 		= OPC_NIL;
	AtmT_ATM_State*	nbr_atm_state_ptr			= OPC_NIL;
	
	/** Discover Neighbor Node's State information **/
    FIN (pnni_rte_nbr_node_atm_state_discover (int neighbor_atm_address, Objid neighbor_node_objid));
 
    /* Obtain the process record handle of the ATM Layer process that resides in the local node. */
    proc_record_handle_list_ptr = op_prg_list_create ();
	
    oms_pr_process_discover (OPC_OBJID_INVALID, proc_record_handle_list_ptr,
        "node objid",       OMSC_PR_OBJID,      neighbor_node_objid,
        "protocol",         OMSC_PR_STRING,     "atm_layer",
		"atm_address", 		OMSC_PR_INT32,		neighbor_atm_address,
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
				"atm_state",		   OMSC_PR_POINTER, &nbr_atm_state_ptr) == OPC_COMPCODE_FAILURE)
			op_sim_end ("Unable to obtain ATM State pointer from process registry", OPC_NIL, OPC_NIL, OPC_NIL);
        }

	/* Deallocate the contents of the list */
	while (op_prg_list_size (proc_record_handle_list_ptr))
		op_prg_list_remove (proc_record_handle_list_ptr, OPC_LISTPOS_HEAD);
 
    /* Deallocate memory for the list pointer. */
    op_prg_mem_free (proc_record_handle_list_ptr);

	FRET (nbr_atm_state_ptr);
	}	


PNNIC_EXPORT int
pnni_rte_nbr_port_id_find (AtmT_ATM_State* nbr_atm_state_ptr, Objid common_link_id, Objid nbr_node_objid)
	{
	int					i, num_out_assoc, port_id, trans_in_strm_index;
	Objid				rx_objid, strm_objid;
	
	/** Function to determine the port_id of the neighbor node **/
	FIN (pnni_rte_nbr_port_id_find (nbr_atm_state_ptr, common_link_id, nbr_node_objid));
	
	/* Obtain the number of pt-pt receivers connected to this link */
	num_out_assoc = op_topo_assoc_count (common_link_id, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTRX);
	
	for (i = 0; i < num_out_assoc; i++)
		{
		/* Obtain the objid of the i-th pt-pt receiver */
		rx_objid = op_topo_assoc (common_link_id, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTRX, i);
		
		/* Check if that pt-pt receiver resides in neighbor node */
		if (op_topo_parent (rx_objid) != nbr_node_objid)
			{
			continue;
			}
		else
			{
			/* Get the objid of the stream which connects pt-pt rx to ATM_trans module */
			strm_objid = op_topo_assoc (rx_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_STRM, 0);
			
			/* Get the stream index */
			op_ima_obj_attr_get (strm_objid, "dest stream", &trans_in_strm_index);
			
			/* Obtain the port number from stream_index_to_port_id map maintained in Port_Desc DS */
			port_id = nbr_atm_state_ptr->in_stream_map.port_array [trans_in_strm_index];
			
			FRET (port_id);
			}
		}
	
	/* Terminate simulation with an error message if nbr port ID is not obtained */
	op_sim_end ("Unable to obtain neighbor node's port ID" , OPC_NIL, OPC_NIL, OPC_NIL);
	
	FRET (OPC_INT_UNDEF);
	}


PNNIC_EXPORT PnniT_RA_IG*
pnni_rte_qos_level_to_raig_convert (void* qos_level_ptr)
	{
	PnniT_RA_IG*			raig_ptr = OPC_NIL;
	PnniT_RA_IG*			copy_raig_ptr = OPC_NIL;
	AtmT_QoS_Level*			qos_ptr = OPC_NIL;
	AmsT_Rte_Protocol  		rte_protocol = pnni_rte_routing_protocol_get ();
	
	/** This function converts the AtmT_QoS_Level struct	**/
	/** to PnniT_RA_IG type. 								**/
	FIN (pnni_rte_qos_level_to_raig_convert (<args>));
	
	if (rte_protocol == AmsC_Rte_Protocol_Exp_PNNI)
		{
		/* Explicit PNNI Routing is being used.	*/
		/* Just return a copy of the input.		*/
		raig_ptr = (PnniT_RA_IG*) qos_level_ptr;
		copy_raig_ptr = (PnniT_RA_IG*) op_prg_mem_alloc (sizeof (PnniT_RA_IG));
		op_prg_mem_copy (raig_ptr, copy_raig_ptr, sizeof (PnniT_RA_IG));
		}
	else
		{
		/* Analytical PNNI Routing is being used*/
		/* Create a new RAIG structure.			*/
		qos_ptr = (AtmT_QoS_Level*) qos_level_ptr;
		
		/* Do not make a RAIG for the signaling queue	*/
		if (qos_ptr->queue_type == AMSC_SIGNALLING_QUEUE)
			FRET (OPC_NIL);
		
		copy_raig_ptr = (PnniT_RA_IG*) op_prg_mem_alloc (sizeof (PnniT_RA_IG));
		
		if (qos_ptr->qos_class == AMSC_QOS_CLASS_CBR)
			{
			/* Based on the type of bandwidth allocation scheme, set	*/
			/* the bandwidth parameters of the queue					*/
			if (qos_ptr->bandwidth_allocation == AtmC_Fixed_Allocation)
				{
				copy_raig_ptr->max_cell_rate = qos_ptr->max_alloc_bw;
				copy_raig_ptr->avail_cell_rate = qos_ptr->max_avail_bw * qos_ptr->oversub_factor;
				}
			else
				{
				copy_raig_ptr->max_cell_rate = qos_ptr->max_alloc_bw;
				copy_raig_ptr->avail_cell_rate = (*(qos_ptr->shared_bw_ptr)) * qos_ptr->oversub_factor;
				}
			}
		else
			{
			/* Based on the type of bandwidth allocation scheme, set	*/
			/* the bandwidth parameters of the queue					*/
			if (qos_ptr->bandwidth_allocation == AtmC_Fixed_Allocation)
				{
				copy_raig_ptr->max_cell_rate = qos_ptr->max_avail_bw;
				copy_raig_ptr->avail_cell_rate = qos_ptr->min_guaran_avail_bw * qos_ptr->oversub_factor;
				}
			else
				{
				copy_raig_ptr->max_cell_rate = qos_ptr->max_avail_bw;
				copy_raig_ptr->avail_cell_rate = (*(qos_ptr->shared_bw_ptr)) * qos_ptr->oversub_factor;
				}
			}
		
		copy_raig_ptr->service_category = qos_ptr->qos_class;
		copy_raig_ptr->cell_transfer_delay = qos_ptr->qos_parms_ptr->out_maxCTD;
		copy_raig_ptr->cell_delay_variation = qos_ptr->qos_parms_ptr->out_ppCDV;
		}
	
	FRET (copy_raig_ptr);
	}


PNNIC_EXPORT List*
pnni_rte_raig_set (AtmT_QoS_Level** qos_level_aptr)
	{
	List*				raig_lptr = OPC_NIL;
	AtmT_QoS_Level*		qos_level_ptr = OPC_NIL;
	int					count;
	
	/** This function creates the raig list	**/
	/** for PNNI but does not make a copy	**/
	FIN (pnni_rte_raig_set (<args>));
	
	raig_lptr = op_prg_list_create ();
	
	for (count = 0; count < AMSC_QUEUE_COUNT; count++)
		{
		qos_level_ptr = qos_level_aptr [count];
		
		if (qos_level_ptr == OPC_NIL)
			continue;
		
		op_prg_list_insert (raig_lptr, qos_level_ptr, OPC_LISTPOS_TAIL);
		}
	
	FRET (raig_lptr);
	}


PNNIC_EXPORT List*
pnni_rte_raig_alloc (AtmT_QoS_Level** qos_level_aptr)
	{
	List*				raig_lptr = OPC_NIL;
	AtmT_QoS_Level*		qos_level_ptr = OPC_NIL;
	AtmT_QoS_Level*		copy_qos_level_ptr = OPC_NIL;
	int					count;
	
	/** This function creates the raig list	**/
	/** for PNNI and makes a copy			**/
	FIN (pnni_rte_raig_alloc (<args>));
	
	raig_lptr = op_prg_list_create ();
	
	for (count = 0; count < AMSC_QUEUE_COUNT; count++)
		{
		qos_level_ptr = qos_level_aptr [count];
		
		if (qos_level_ptr == OPC_NIL)
			continue;
		
		copy_qos_level_ptr = (AtmT_QoS_Level*) op_prg_mem_alloc (sizeof (AtmT_QoS_Level));
		op_prg_mem_copy (qos_level_ptr, copy_qos_level_ptr, sizeof (AtmT_QoS_Level));
		
		op_prg_list_insert (raig_lptr, copy_qos_level_ptr, OPC_LISTPOS_TAIL);
		}
	
	FRET (raig_lptr);
	}


PNNIC_EXPORT PnniT_RA_IG*
pnni_rte_support_cmplx_node_parms_populate (Objid pnni_parms_objid, int qos_class)
	{
	PnniT_RA_IG*			raig_ptr = OPC_NIL;
	Objid					cmplx_parms_objid, cmplx_parms_child_objid;
	Objid					admin_wt_objid, admin_wt_child_objid;
	Objid					ctd_objid, ctd_child_objid;
	Objid					cdv_objid, cdv_child_objid;
	Objid					clr_objid, clr_child_objid;
	double					admin_wt, clr;
	double					max_cell_rate, avail_cell_rate;
	
	/** Reads the complex node parameters for a specified	**/
	/** service category and returns this structure.		**/
	FIN (pnni_rte_support_cmplx_node_parms_populate (<args>));

	/* Allocate memory for the structure	*/
	raig_ptr = (PnniT_RA_IG*) op_prg_mem_alloc (sizeof (PnniT_RA_IG));
	
	op_ima_obj_attr_get (pnni_parms_objid, "Complex Node Parameters", &cmplx_parms_objid);
	cmplx_parms_child_objid = op_topo_child (cmplx_parms_objid, OPC_OBJTYPE_GENERIC, 0);
	
	op_ima_obj_attr_get (cmplx_parms_child_objid, "Administrative Weight", &admin_wt_objid);
	admin_wt_child_objid = op_topo_child (admin_wt_objid, OPC_OBJTYPE_GENERIC, 0);
	
	op_ima_obj_attr_get (cmplx_parms_child_objid, "Cell Transfer Delay (CTD)", &ctd_objid);
	ctd_child_objid = op_topo_child (ctd_objid, OPC_OBJTYPE_GENERIC, 0);
	
	op_ima_obj_attr_get (cmplx_parms_child_objid, "Cell Delay Variation (CDV)", &cdv_objid);
	cdv_child_objid = op_topo_child (cdv_objid, OPC_OBJTYPE_GENERIC, 0);
	
	op_ima_obj_attr_get (cmplx_parms_child_objid, "Cell Loss Ratio (CLR)", &clr_objid);
	clr_child_objid = op_topo_child (cdv_objid, OPC_OBJTYPE_GENERIC, 0);
	
	op_ima_obj_attr_get (cmplx_parms_child_objid, "Maximum Cell Rate", &max_cell_rate);
	op_ima_obj_attr_get (cmplx_parms_child_objid, "Available Cell Rate", &avail_cell_rate);
	
	switch (qos_class)
		{
		case (AMSC_QOS_CLASS_CBR):
			{
			raig_ptr->service_category = AMSC_QOS_CLASS_CBR;
			op_ima_obj_attr_get (admin_wt_child_objid, "CBR", &admin_wt);
			op_ima_obj_attr_get (clr_child_objid, "CBR", &clr);
			op_ima_obj_attr_get (ctd_child_objid, "CBR", &raig_ptr->cell_transfer_delay);
			op_ima_obj_attr_get (cdv_child_objid, "CBR", &raig_ptr->cell_delay_variation);
						
			break;
			}
		
		case (AMSC_QOS_CLASS_RT_VBR):
			{
			raig_ptr->service_category = AMSC_QOS_CLASS_RT_VBR;
			op_ima_obj_attr_get (admin_wt_child_objid, "RT-VBR", &admin_wt);
			op_ima_obj_attr_get (clr_child_objid, "RT-VBR", &clr);
			op_ima_obj_attr_get (ctd_child_objid, "RT-VBR", &raig_ptr->cell_transfer_delay);
			op_ima_obj_attr_get (cdv_child_objid, "RT-VBR", &raig_ptr->cell_delay_variation);
			
			break;
			}
			
		case (AMSC_QOS_CLASS_NRT_VBR):
			{
			raig_ptr->service_category = AMSC_QOS_CLASS_NRT_VBR;
			op_ima_obj_attr_get (admin_wt_child_objid, "NRT-VBR", &admin_wt);
			op_ima_obj_attr_get (clr_child_objid, "NRT-VBR", &clr);
			op_ima_obj_attr_get (ctd_child_objid, "NRT-VBR", &raig_ptr->cell_transfer_delay);
			op_ima_obj_attr_get (cdv_child_objid, "NRT-VBR", &raig_ptr->cell_delay_variation);
			
			break;
			}
			
		case (AMSC_QOS_CLASS_ABR):
			{
			raig_ptr->service_category = AMSC_QOS_CLASS_ABR;
			op_ima_obj_attr_get (admin_wt_child_objid, "ABR", &admin_wt);
			op_ima_obj_attr_get (clr_child_objid, "ABR", &clr);
			op_ima_obj_attr_get (ctd_child_objid, "ABR", &raig_ptr->cell_transfer_delay);
			op_ima_obj_attr_get (cdv_child_objid, "ABR", &raig_ptr->cell_delay_variation);
			
			break;
			}
			
		case (AMSC_QOS_CLASS_UBR):
			{
			raig_ptr->service_category = AMSC_QOS_CLASS_UBR;
			op_ima_obj_attr_get (admin_wt_child_objid, "UBR", &admin_wt);
			op_ima_obj_attr_get (clr_child_objid, "UBR", &clr);
			op_ima_obj_attr_get (ctd_child_objid, "UBR", &raig_ptr->cell_transfer_delay);
			op_ima_obj_attr_get (cdv_child_objid, "UBR", &raig_ptr->cell_delay_variation);
			
			break;
			}
		}
	
	raig_ptr->admin_wt = (int) admin_wt;
	raig_ptr->clp_0 = (int) clr;
	raig_ptr->clp_01 = (int) clr;
	raig_ptr->max_cell_rate = max_cell_rate * 1000000;
	raig_ptr->avail_cell_rate = avail_cell_rate * 1000000;
		
	FRET (raig_ptr);
	}
		


PNNIC_EXPORT extern void
pnni_rte_node_information_print (PnniT_Djk_TDB*	tdb_ptr, Objid pnni_module_id, 
								 PrgT_String_Hash_Table* gbl_tdb_hash_table_ptr)
	{
	static Boolean					pnni_node_info_file_created = OPC_FALSE;
	static FILE*					pnni_node_info_file_ptr;
	static char*					pnni_node_info_file_name;
	char            				model_name [256];
    char            				dir_name [256];
    char            				file_name [256];
	Boolean         				dir_name_obtained = OPC_FALSE;
	PnniT_Djk_TDB_Record*			tdb_rec_ptr = OPC_NIL;
	char*							node_id_str = OPC_NIL;
	char*							pg_id_str = OPC_NIL;
	char*							pnni_pg_id_str = OPC_NIL;
	char							temp_str [20] = "Unknown";
	char							node_name [OMSC_HNAME_MAX_LEN];
	List*							record_list;
	int								i;
	int								num_nodes;
	char							pgl_temp_str1 [10] = "NO";
	char							pgl_temp_str2 [10] = "YES";
	char							pgl_temp_str [10];
	char							comp_temp_str1 [10] = "TRUE";
	char							comp_temp_str2 [10] = "FALSE";
	char							comp_temp_str [10];

	/** This function prints the nodal information contained in the topology	**/
	/** database to a file. The file is named <project-scenario>-pnni_node_info **/
	/** It is a gdf file.														**/
	FIN (pnni_rte_node_information_print (tdb_ptr, pnni_module_id, gbl_tdb_hash_table_ptr));

	if (pnni_node_info_file_created == OPC_FALSE)
		{
		op_sim_info_get (OPC_STRING, OPC_SIM_INFO_OUTPUT_FILE_NAME, model_name);

		/* Create the file to contain the routes    */
		strcpy (file_name, model_name);
		strcat (file_name, "-pnni_node_info.gdf");
		/* Obtain the primary model directory so that a file could  */
		/* be opened there.                                         */
		dir_name_obtained = oms_tan_primary_model_dir_name_get (dir_name);
		if (dir_name_obtained == OPC_TRUE)
			{
			/* Append the file to be opened to the directory where  */
			/* it should be created.                                */
			strcat (dir_name, "/");
			strcat (dir_name, file_name);

		 	/* Create the file name to be created along with the    */
			/* directory path.                                      */
			pnni_node_info_file_name = (char *) op_prg_mem_alloc (strlen (dir_name) +1);
			strcpy (pnni_node_info_file_name, dir_name);
			}
		else
			{
			/* Unable to find primary model directory name. Create  */
			/* the file name to be created in the directory from    */
			/* where OPNET was started.                             */
			pnni_node_info_file_name = (char *) op_prg_mem_alloc (strlen (file_name) +1);
			strcpy (pnni_node_info_file_name, file_name);
			}

		pnni_node_info_file_ptr = fopen (pnni_node_info_file_name, "w");
		pnni_node_info_file_created = OPC_TRUE;
		fclose (pnni_node_info_file_ptr);
		}
		
	/* Open the file to append to it	*/
	pnni_node_info_file_ptr = fopen (pnni_node_info_file_name, "a");
	
	while (1)
		{
		/* Check if this is the PGL of the peer group or if this node	*/
		/* has no PGL in its peer group.								*/
		if ((tdb_ptr->pgl_pnni_module_objid == pnni_module_id) || (tdb_ptr->pgl_pnni_module_objid == OPC_OBJID_NULL))
			{
			/* Get a list of the record indices for the hash table. This returns	*/
			/* the indices to all the nodes in a peer group.						*/
			record_list = prg_string_hash_table_keys_get (tdb_ptr->nodal_info_htable_ptr);
		
			num_nodes = op_prg_list_size (record_list);
			
			fprintf (pnni_node_info_file_ptr, "#########################################################################################################\n");
			
			pnni_pg_id_str = atm_peer_group_id_string_get (tdb_ptr->peer_group_id_ptr);
			
			fprintf (pnni_node_info_file_ptr, "PEER GROUP ID\t\t\t: %s\n", pnni_pg_id_str);

			if (tdb_ptr->pgl_node_id_str_ptr != OPC_NIL)
				{
				fprintf (pnni_node_info_file_ptr, "Parent's Node ID\t\t: %s\n", tdb_ptr->pgl_node_id_str_ptr);
				}
			else
				{
				fprintf (pnni_node_info_file_ptr, "Parent's Node ID\t\t: No Parent\n");
				}
	
			if (tdb_ptr->pgl_pg_id_str_ptr != OPC_NIL)
				{
				fprintf (pnni_node_info_file_ptr, "Parent's Peer Group ID\t: %s\n", tdb_ptr->pgl_pg_id_str_ptr);
				}
			else
				{
				fprintf (pnni_node_info_file_ptr, "Parent's Peer Group ID\t: No Parent\n");
				}
		
			fprintf (pnni_node_info_file_ptr, "#########################################################################################################\n");
			fprintf (pnni_node_info_file_ptr, "NODES IN THIS PEER GROUP\n\n");
			fprintf (pnni_node_info_file_ptr, "Node Name\t\t\t\t\t\t\tNode ID\t\t\t\t\t\t\tATM Address  PGL Status  Complex Node\n");
			fprintf (pnni_node_info_file_ptr, "=========\t\t\t\t\t\t\t=======\t\t\t\t\t\t\t===========  ==========  ============\n");
		
			/* Go through the records of all the nodes and print each nodes		*/
			/* information. This is with respect to a particular peer group.	*/
			for (i = 0; i < num_nodes; i++)
				{
				node_id_str = (char*) op_prg_list_access (record_list, i);
			
				/* Get the record of the node.	*/
				tdb_rec_ptr = (PnniT_Djk_TDB_Record*) prg_string_hash_table_item_get 
																(tdb_ptr->nodal_info_htable_ptr, node_id_str);
			
				/* Initialize the node name to Unknown	*/
				strcpy (node_name, temp_str);
			
				/* Get the hierarchical node name.		*/
				oms_tan_hname_get (tdb_rec_ptr->nodal_ig_ptr->pnni_node_objid, node_name);
			
				if (tdb_rec_ptr->nodal_ig_ptr->pnni_node_objid == op_topo_parent (pnni_module_id))
					strcpy (pgl_temp_str, pgl_temp_str2);
				else
					strcpy (pgl_temp_str, pgl_temp_str1);
	
				if (tdb_rec_ptr->nodal_ig_ptr->vertex_data_ptr->complex_node == OPC_TRUE)
					strcpy (comp_temp_str, comp_temp_str1);
				else
					strcpy (comp_temp_str, comp_temp_str2);
	
				fprintf (pnni_node_info_file_ptr, "%-37s%-35s%-13d%-12s%-12s\n", node_name, tdb_rec_ptr->nodal_ig_ptr->vertex_data_ptr->pnni_node_id_str, 
					tdb_rec_ptr->nodal_ig_ptr->atm_address, pgl_temp_str, comp_temp_str);

				}
				
			/* Free the hash key list */
			op_prg_list_free (record_list);
			op_prg_mem_free (record_list);	
	

			fprintf (pnni_node_info_file_ptr, "*********************************************************************************************************\n\n\n");
			
			/* Set the pgl module objid in the TDB so that 	*/
			/* no other node in this peer group will print	*/
			/* the same information. This is done due to 	*/
			/* cases where a peer group has no PGL.			*/
			if (tdb_ptr->pgl_pnni_module_objid == OPC_OBJID_NULL)
				tdb_ptr->pgl_pnni_module_objid = pnni_module_id;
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
			tdb_ptr 		= (PnniT_Djk_TDB*) prg_string_hash_table_item_get (gbl_tdb_hash_table_ptr,
																					pg_id_str);
			}
		}
	
	fclose (pnni_node_info_file_ptr);
	
	FOUT;
	}
			
PNNIC_EXPORT int
pnni_rte_load_bal_scheme_get (Objid pnni_params_objid, Boolean log_err)
	{
	Objid			load_bal_objid;
	int				load_bal_attr, load_bal_scheme;
	
	/** Get the load balancing option configured on this node.	**/
	FIN (pnni_rte_load_bal_scheme_get ());

	op_ima_obj_attr_get (pnni_params_objid, "Load Balancing Parameters", &load_bal_objid);
	load_bal_objid = op_topo_child (load_bal_objid, OPC_OBJTYPE_GENERIC, 0);

	op_ima_obj_attr_get_int32 (load_bal_objid, "Load Balancing Technique", &load_bal_attr);

	switch (load_bal_attr)
		{
		/* For DES, the default is no load balancing.	*/
		case PNNIC_LOAD_BAL_ATTR_DEFAULT:
			load_bal_scheme = PNNIC_LOAD_BAL_DISABLED;
			break;
		
		/* Widest path corresponds to maximum bandwidth.	*/	
		case PNNIC_LOAD_BAL_ATTR_WP:
			load_bal_scheme = PNNIC_LOAD_BAL_MAX;
			break;

		case PNNIC_LOAD_BAL_ATTR_RANDOM:
			load_bal_scheme = PNNIC_LOAD_BAL_RANDOM;
			break;

		default:
			/* Other schemes are not supported. Default to random.	*/
			if (log_err)
				pnni_rte_load_bal_scheme_unsupported_log_write ();
			load_bal_scheme = PNNIC_LOAD_BAL_RANDOM;
		}

	FRET (load_bal_scheme);
	}
	
