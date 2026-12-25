/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/ip/ip_observer.ex.c (9186 bytes, 294 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/****************************************/
/*      Copyright (c) 2003-2008         */
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/


#include <ip_observer.h>
#include <string.h>
#include <oms_pr.h>

/* Local function prototypes */
static void
ip_observer_client_insert (PrgT_String_Hash_Table* client_registry_htable_ptr, 
	const char* htable_key, Prohandle client_prohandle, Objid client_mod_id, void* client_state_ptr);

static void
ip_observer_client_delete (PrgT_String_Hash_Table* client_registry_htable_ptr,
	const char* htable_key, Prohandle client_prohandle, Objid client_mod_id);

static Compcode
ip_observer_hash_key_create (char* tmp_str, Objid client_node_objid, int intrpt_type, char* iface_name, 
	char* node_name);
	
PrgT_String_Hash_Table*
ip_observer_registry_obtain (void)
	{
	static PrgT_String_Hash_Table* observer_registry_htable_ptr = OPC_NIL;
	
	/** Function to create a registry and also cache it **/
	FIN (ip_observer_client_registry_obtain (void));

	if (OPC_NIL == observer_registry_htable_ptr)
		{
		List	prohandle_list;
		int		num_ip_nodes;

		/* Typically IP observer clients will register to receive		*/
		/* interrupts on status changes of local-links and also status	*/
		/* change of local-node. So there should be two hash-entries	*/
		/* for each IP-node in the scenario.							*/	
		/* Hence we will set the hash-table size to be 2 * num_ip_nodes	*/
		/* Add 3 to account for those clients registering to receive	*/	
		/* interrupts of type "Any", "Any_Link" and "Any_Node".			*/
		
		/* Find the number of IP-nodes in the network */
		op_prg_list_init (&prohandle_list);
		oms_pr_process_discover (OPC_OBJID_INVALID, &prohandle_list,
			"protocol", OMSC_PR_STRING, "ip",
			OPC_NIL);
		num_ip_nodes = op_prg_list_size (&prohandle_list);
		
		/* Create the hash-table */
		observer_registry_htable_ptr = 	prg_string_hash_table_create (
				(num_ip_nodes * 2) + 3, /* hash_table_size */
				64 						/* key_length */);
		
		while (num_ip_nodes != 0)
			{
			op_prg_list_remove (&prohandle_list, OPC_LISTPOS_TAIL);
			num_ip_nodes --;
			}
		}
				
	FRET (observer_registry_htable_ptr);
	}

void
ip_observer_client_register (Objid client_node_objid, int intrpt_type, char* iface_name, 
	char* node_name, Prohandle client_prohandle, Objid client_mod_id, void* client_state_ptr)
	{
	PrgT_String_Hash_Table* client_registry_htable_ptr;
	char	temp_str [1035];
	Compcode	compcode;
	
	/** Function to be used by observer clients for registration.	**/
	/** iface_name and node_names are expected, only if intrpt_type	**/
	/** is not a wildcard. Memory for client_state_ptr should be 	**/
	/** alloc'ed and dealloc'ed by the observer client.				**/	
	FIN (ip_observer_client_register (<args>));

	/* Obtain handle to the registry */
	client_registry_htable_ptr = ip_observer_registry_obtain ();

	if (OPC_NIL == client_registry_htable_ptr)
		{
		op_sim_error (OPC_SIM_ERROR_RECOVER, "Error: In ip_observer_client_register,",
			"Unable to obtain a handle to the client registry table");

		FOUT;
		}

	/* Insert client-information in hash-table based on intrpt-types */
	compcode = ip_observer_hash_key_create (temp_str, client_node_objid, intrpt_type, iface_name, node_name);
	
	if (compcode == OPC_COMPCODE_SUCCESS)
		ip_observer_client_insert (client_registry_htable_ptr,
			temp_str, client_prohandle, client_mod_id, client_state_ptr);

	FOUT;
	}

void
ip_observer_client_deregister (Objid client_node_objid, int intrpt_type, char* iface_name, 
	char* node_name, Prohandle client_prohandle, Objid client_mod_id)
	{
	PrgT_String_Hash_Table* client_registry_htable_ptr;
	char	temp_str [1035];
	Compcode	compcode;
	
	/** Function to be used by observer clients for registration.	**/
	/** iface_name and node_names are expected, only if intrpt_type	**/
	/** is not a wildcard. Memory for client_state_ptr should be 	**/
	/** alloc'ed and dealloc'ed by the observer client.				**/	
	FIN (ip_observer_client_deregister (<args>));

	/* Obtain handle to the registry */
	client_registry_htable_ptr = ip_observer_registry_obtain ();

	if (OPC_NIL == client_registry_htable_ptr)
		{
		op_sim_error (OPC_SIM_ERROR_RECOVER, "Error: In ip_observer_client_register,",
			"Unable to obtain a handle to the client registry table");

		FOUT;
		}

	/* Insert client-information in hash-table based on intrpt-types */
	compcode = ip_observer_hash_key_create (temp_str, client_node_objid, intrpt_type, iface_name, node_name);
	
	if (compcode == OPC_COMPCODE_SUCCESS)
		ip_observer_client_delete (client_registry_htable_ptr, temp_str, client_prohandle, client_mod_id);

			
	FOUT;
	}



List*
ip_observer_client_info_get (const char* hash_key)
	{
	List*	client_lptr;
	PrgT_String_Hash_Table* client_registry_htable_ptr;

	/** Function used by observer to obtain client_info	on	*/
	/** receiving interrupts.								*/
	FIN (ip_observer_client_info_get (hash_key));

	client_registry_htable_ptr = ip_observer_registry_obtain ();

	client_lptr = (List*) prg_string_hash_table_item_get (
		client_registry_htable_ptr, hash_key);

	FRET (client_lptr);
	}

/*********** SECTION: Internally Called Functions ***********/
static void
ip_observer_client_insert (PrgT_String_Hash_Table* client_registry_htable_ptr, 
	const char* htable_key, Prohandle client_prohandle, Objid client_mod_id,
	void* client_state_ptr)
	{
	List* client_lptr;
	IpT_Observer_Client_Info* client_info_ptr;
	
	/** Function to create and store client-information in hash-table 		**/
	/** Each element in hash-table is a list of IpT_Observer_Client_Info 	**/ 
	/** data-structure.														**/
	FIN (ip_observer_client_insert (<args>));

	/* Check if a list exists for a given hash-key */
	client_lptr = (List*) prg_string_hash_table_item_get (
		client_registry_htable_ptr, htable_key);

	/* If not, create and store it in the hash-table */
	if (OPC_NIL == client_lptr)
		{
		client_lptr = op_prg_list_create ();
		prg_string_hash_table_item_insert (client_registry_htable_ptr,
			htable_key, client_lptr, OPC_NIL);
		}

	/* Allocate memory for client-information and populate it */
	client_info_ptr = (IpT_Observer_Client_Info *) 
		op_prg_mem_alloc (sizeof (IpT_Observer_Client_Info));	
	client_info_ptr->client_phandle	= client_prohandle;
	client_info_ptr->client_mod_id 	= client_mod_id;
	client_info_ptr->client_sptr    = client_state_ptr;
	op_prg_list_insert (client_lptr, client_info_ptr, OPC_LISTPOS_TAIL);

	
	FOUT;
	}

static void
ip_observer_client_delete (PrgT_String_Hash_Table* client_registry_htable_ptr,
	const char* htable_key, Prohandle client_prohandle, Objid client_mod_id)
	{
	List* 						client_lptr;
	IpT_Observer_Client_Info*	client_info_ptr;
	int 						num_clients, client_index;
	FIN (ip_observer_client_delete ());

	/* Check if a list exists for a given hash-key */
	client_lptr = (List*) prg_string_hash_table_item_get (
		client_registry_htable_ptr, htable_key);

	if (OPC_NIL != client_lptr)
		{
		num_clients = op_prg_list_size (client_lptr);

		for (client_index = 0; client_index < num_clients; client_index++)
			{
			client_info_ptr = (IpT_Observer_Client_Info *) op_prg_list_access (client_lptr, client_index);
			if ((client_info_ptr->client_mod_id == client_mod_id) &&
				(op_pro_equal (client_info_ptr->client_phandle, client_prohandle)))
				{
				op_prg_list_remove (client_lptr, client_index);
				op_prg_mem_free (client_info_ptr);
				break;
				}
			}
				
		}

	FOUT;
	}

static Compcode
ip_observer_hash_key_create (char* temp_str, Objid client_node_objid, int intrpt_type, char* iface_name, 
	char* node_name)
	{
	Compcode 	compcode = OPC_COMPCODE_SUCCESS;
	
	FIN (ip_observer_hash_key_create ());

	switch (intrpt_type)
		{
		case IPC_INTRPT_TYPE_FAILREC_ALL:
			sprintf (temp_str, "%d:Any", client_node_objid);
			break;

		case IPC_INTRPT_TYPE_FAILREC_ALL_LINK:
			sprintf (temp_str, "%d:Any_Link", client_node_objid);
			break;

		case IPC_INTRPT_TYPE_FAILREC_ALL_NODE:
			sprintf (temp_str, "%d:Any_Node", client_node_objid);
			break;

		case IPC_INTRPT_TYPE_FAILREC_ALL_LOCAL_LINKS:
			sprintf (temp_str, "%d:Local_Links", client_node_objid);
			break;

		case IPC_INTRPT_TYPE_FAILREC_SPECIFIC_LINK:
			if (OPC_NIL != iface_name)
				{
				sprintf (temp_str, "%d:%s", client_node_objid, iface_name);
				}
			else
				{
				/* Error.	*/
				op_sim_error (OPC_SIM_ERROR_RECOVER, "Error: In ip_observer_client_register,",
					"the interface name was not specified");
				}
			break;

		case IPC_INTRPT_TYPE_FAILREC_SPECIFIC_NODE:
			if (OPC_NIL != node_name)
				{
				sprintf (temp_str, "%d:%s", client_node_objid, node_name);
				}
			else
				{
				/* Error.	*/
				op_sim_error (OPC_SIM_ERROR_RECOVER, "Error: In ip_observer_client_register,",
					"the node name was not specified");
				}
			break;

		default:
			{
			compcode = OPC_COMPCODE_FAILURE;
			op_sim_error (OPC_SIM_ERROR_RECOVER, "Error: In ip_observer_client_register,",
				"the interrupt type specified is invalid");
			}
		} /* End of switch */

	FRET (compcode);
	}
