/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/atm/ams_atm_gw.ex.c (24544 bytes, 699 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* ams_atm_gw.ex.c */
/* C file for ATM Model Suite support functions for ATM Graph Walking. */

/****************************************/
/*      Copyright (c) 1986-2008         */
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)        */
/*  7255 Woodmont Av., Suite 250       */
/*     Bethesda, MD 20814, U.S.A.       */
/*         All Rights Reserved.         */
/****************************************/

/* Include Files */
#include "opnet.h"
#include "string.h"
#include "oms_pr.h"
#include "oms_gw.h"
#include "ams_atm_interfaces_v3.h"

/* Structure used to contain the object ID	*/
/* of the module from where the graph walk	*/
/* should begin								*/
typedef struct
	{
	int objid;
	} Obj;

/* Structure used to contain a list of		*/
/* collected objects that have been visited	*/
/* by the "gw" procedure. Once an object 	*/
/* has been visited, the algorithm will 	*/
/* ignore it. This will prevent formation	*/
/* of cycles in the topology				*/
typedef struct
	{
	int coll_objid;
	int visited_flag;
	} Coll;

/* Function Delcarations */
static void 		ams_atm_gw_neighbor_query (void* collection_state_ptr, 
									   void* objptr, void* neighbor_listptr);
static void 		ams_atm_rtemod_object_useful_query (void* collection_state_ptr, 
												void* neighbor_objptr, Boolean* useful_status);
static void 		ams_atm_sigmod_object_useful_query (void* collection_state_ptr, 
												void* neighbor_objptr, Boolean* useful_status);
static void 		ams_atm_layer_object_useful_query (void* collection_state_ptr, 
											   void* neighbor_objptr, Boolean* useful_status);
static void 		ams_atm_gw_through_neighbor_query (void* collection_state_ptr, 
											   void* neighbor_objptr, Boolean* through_status);
static void 		ams_atm_gw_node_collection_handler (void* collection_state_ptr, 
												void* neighbor_objptr);
static void 		ams_atm_gw_dealloc_handler (void* object_ptr);

static void         ams_atm_gw_dealloc (void* object_ptr, void* listptr);

/* Global variable that contains the Object ID of the	*/
/* module that we are trying to locate,  after the "gw" */
/* graph walk algorithm	is executed. 					*/
int final_objid = OPC_INT_UNDEF;

Objid
ams_atm_sigmod_find (Objid src_objid)
    {
    List*   collection_state_ptr;
    Obj*    obj_ptr;
    Obj*    temp_objptr;
    int     list_size, i;
    char    disp_string [128];
 
    /* This function takes as input, the object ID of the module that   */
    /* needs to know the objid of the signaling module in its stack.    */
    /* It then invokes the graph walk algorithm with the corresponding  */
    /* usefule neighbor, through neighbor, walk-to neighbor queries.    */
    FIN (ams_atm_sigmod_find ());
 
	final_objid = OPC_INT_UNDEF;
	
    /* Create the collection state pointer list. This list will be used */
    /* to store object ID's of objects that have been visited by the    */
    /* graph walk algorithm                                             */
    collection_state_ptr = op_prg_list_create ();
    if (collection_state_ptr == OPC_NIL)
        {
        /* Terminate the simulation */
        op_sim_end ("Unable to create a list to store collected objects",
            OPC_NIL, OPC_NIL, OPC_NIL);
        }
 
    /* Create an instance of the structure used to store the src module */
    /* ID. This will be passed to the graph walk algorithm as input     */
    obj_ptr = (Obj* ) op_prg_mem_alloc (sizeof (Obj));
    obj_ptr->objid = src_objid;
 
    /* Print some debugging information                                 */
    if (op_prg_odb_ltrace_active ("ams_atm_gw"))
        {
        sprintf (disp_string, "Starting walk from Object %d", obj_ptr->objid);
        op_prg_odb_print_minor ("Initiating graph walk procedure to find signaling module", 
								disp_string, OPC_NIL);
        }
 
    /* Call the graph walk function                 */
    oms_gw ((void*) obj_ptr, 
		(OmsT_Gw_Neighbor_Query)ams_atm_gw_neighbor_query, 
		(OmsT_Gw_Object_Useful_Query)ams_atm_sigmod_object_useful_query,
        (OmsT_Gw_Collection_Handler)ams_atm_gw_node_collection_handler, 
		(void*) collection_state_ptr, 
		(OmsT_Gw_Through_Neighbor_Query)ams_atm_gw_through_neighbor_query,
        (OmsT_Gw_Dealloc_Handler)ams_atm_gw_dealloc_handler);
 
    /* Once the graph walk procedure is complete,   deallocate the  */
    /* memory that contains all the collected objects during the    */
    /* search                                                       */
    list_size = op_prg_list_size (collection_state_ptr);
    for (i=0; i<list_size; i++)
        {
        /* Access the object within the collection  */
        temp_objptr = (Obj*) op_prg_list_access (collection_state_ptr, i);
 
        /* Print some debugging information         */
        if (op_prg_odb_ltrace_active ("ams_atm_gw"))
            {
            sprintf (disp_string, "Destroying Object %d in the collection list",
                temp_objptr->objid);
            op_prg_odb_print_minor (disp_string, OPC_NIL);
            }
 
        /* Free the associated memory               */
        op_prg_mem_free (temp_objptr);
 
        }
 
	/* Deallocate  the root obj and the collection list */
	ams_atm_gw_dealloc (obj_ptr, collection_state_ptr);

    /* The graph walk procedure would have set the final result */
    /* Within this variable if the search was successful.       */
    /* Return this value to the parent that called this function*/
    FRET (final_objid);
    }
 
Objid
ams_atm_rtemod_find (Objid src_objid)
	{
	List*	collection_state_ptr = OPC_NIL;
	Obj* 	obj_ptr = OPC_NIL;
	Obj*	temp_objptr = OPC_NIL;
	int		list_size, i;
	char	disp_string [128];

	/* This function takes as input, the object ID of the module that	*/
	/* needs to know the objid of the routing module in its stack.		*/
	/* It then invokes the graph walk algorithm with the corresponding	*/
	/* usefule neighbor, through neighbor, walk-to neighbor queries.	*/
	FIN (ams_atm_rtemod_find ());

	final_objid = OPC_INT_UNDEF;
	
	/* Create the collection state pointer list. This list will be used	*/
	/* to store object ID's of objects that have been visited by the	*/
	/* graph walk algorithm												*/
	collection_state_ptr = op_prg_list_create ();
	if (collection_state_ptr == OPC_NIL)
		{
		/* Terminate the simulation	*/
		op_sim_end ("Unable to create a list to store collected objects",
			OPC_NIL, OPC_NIL, OPC_NIL);
		}

	/* Create an instance of the structure used to store the src module	*/
	/* ID. This will be passed to the graph walk algorithm as input		*/
	obj_ptr = (Obj* ) op_prg_mem_alloc (sizeof (Obj));
	obj_ptr->objid = src_objid;

	/* Print some debugging information									*/
	if (op_prg_odb_ltrace_active ("ams_atm_gw"))
		{
		sprintf (disp_string, "Starting walk from Object %d", obj_ptr->objid);
		op_prg_odb_print_minor ("Initiating graph walk procedure to find routing module", 
								disp_string, OPC_NIL);
		}

	/* Call the graph walk function					*/
	oms_gw ((void*) obj_ptr, 
		(OmsT_Gw_Neighbor_Query)ams_atm_gw_neighbor_query, 
		(OmsT_Gw_Object_Useful_Query)ams_atm_rtemod_object_useful_query, 
		(OmsT_Gw_Collection_Handler)ams_atm_gw_node_collection_handler, 
		(void*) collection_state_ptr, 
		(OmsT_Gw_Through_Neighbor_Query)ams_atm_gw_through_neighbor_query,
		(OmsT_Gw_Dealloc_Handler)ams_atm_gw_dealloc_handler);

	/* Once the graph walk procedure is complete, 	deallocate the	*/
	/* memory that contains all the collected objects during the 	*/
	/* search														*/
	list_size = op_prg_list_size (collection_state_ptr);
	for (i=0; i<list_size; i++)
		{
		/* Access the object within the collection	*/
		temp_objptr = (Obj*) op_prg_list_remove (collection_state_ptr, OPC_LISTPOS_HEAD);

		/* Print some debugging information			*/
		if (op_prg_odb_ltrace_active ("ams_atm_gw"))
			{
			sprintf (disp_string, "Destroying Object %d in the collection list",
				temp_objptr->objid);
			op_prg_odb_print_minor (disp_string, OPC_NIL);
			}

		/* Free the associated memory				*/
		op_prg_mem_free (temp_objptr);

		}

	/* Deallocate  the root obj and the collection list */
	ams_atm_gw_dealloc (obj_ptr, collection_state_ptr);

	/* The graph walk procedure would have set the final result	*/
	/* Within this variable if the search was successful.		*/
	/* Return this value to the parent that called this function*/
	FRET (final_objid);
	}

Objid
ams_atm_layer_find (Objid src_objid)
	{
	List*	collection_state_ptr;
	Obj* 	obj_ptr;
	Obj*	temp_objptr;
	int		list_size, i;
	char	disp_string [128];

	/* This function takes as input, the object ID of the module that   */
    /* needs to know the objid of the ATM Layer module in its stack.    */
    /* It then invokes the graph walk algorithm with the corresponding  */
    /* usefule neighbor, through neighbor, walk-to neighbor queries.    */
	FIN (ams_atm_layer_find ());

	final_objid = OPC_INT_UNDEF;
	
	/* Create the collection state pointer list. This list will be used	*/
	/* to store object ID's of objects that have been visited by the	*/
	/* graph walk algorithm												*/
	collection_state_ptr = op_prg_list_create ();
	if (collection_state_ptr == OPC_NIL)
		{
		/* Terminate the simulation	*/
		op_sim_end ("Unable to create a list to store collected objects",
			OPC_NIL, OPC_NIL, OPC_NIL);
		}

	/* Create an instance of the structure used to store the src module's	*/
	/* Object ID. This will be passed to the graph walk algorithm as input	*/
	obj_ptr = (Obj* ) op_prg_mem_alloc (sizeof (Obj));
	obj_ptr->objid = src_objid;

	/* Print some debugging information                                */ 
    if (op_prg_odb_ltrace_active ("ams_atm_gw"))
        {
        sprintf (disp_string, "Starting walk from Object %d", obj_ptr->objid);
        op_prg_odb_print_minor ("Initiating graph walk procedure to find ATM Layer", 
								disp_string, OPC_NIL);
        } 

	/* Call the graph walk function					*/
	oms_gw ((void*) obj_ptr, 
		(OmsT_Gw_Neighbor_Query)ams_atm_gw_neighbor_query, 
		(OmsT_Gw_Object_Useful_Query)ams_atm_layer_object_useful_query, 
		(OmsT_Gw_Collection_Handler)ams_atm_gw_node_collection_handler, 
		(void*) collection_state_ptr, 
		(OmsT_Gw_Through_Neighbor_Query)ams_atm_gw_through_neighbor_query,
		(OmsT_Gw_Dealloc_Handler)ams_atm_gw_dealloc_handler);

	/* Once the graph walk procedure is complete, 	deallocate the	*/
	/* memory that contains all the collected objects during the 	*/
	/* search														*/
	list_size = op_prg_list_size (collection_state_ptr);
	for (i=0; i<list_size; i++)
		{
		/* Access the object within the collection	*/
		temp_objptr = (Obj*) op_prg_list_access (collection_state_ptr, i);

		/* Print some debugging information			*/
		if (op_prg_odb_ltrace_active ("ams_atm_gw"))
			{
			sprintf (disp_string, "Destroying Object %d in the collection list",
				temp_objptr->objid);
			op_prg_odb_print_minor (disp_string, OPC_NIL);
			}

		/* Free the associated memory				*/
		op_prg_mem_free (temp_objptr);

		}

	/* Deallocate  the root obj and the collection list */
	ams_atm_gw_dealloc (obj_ptr, collection_state_ptr);

	/* The graph walk procedure would have set the final result	*/
	/* Within this variable if the search was successful.		*/
	/* Return this value to the parent that called this function*/
	FRET (final_objid);
	}

static void
ams_atm_gw_neighbor_query (void* collection_state_ptr, void* objptr, void* neighbor_listptr)
	{
	Coll	*coll_ptr;
	Objid	proc_objid;
	int		processor_count, i;
	Obj		*obj_ptr;
	Obj		*my_objptr;
	char	disp_string [128];
	
	/** This function finds a list of useful neighbors to the	**/
	/** IPAL module. Processor modules are considered useful	**/
	FIN (ams_atm_gw_neighbor_query ());

	/* Cast the object pointer back to the original objid form	*/
	my_objptr = (Obj*) objptr;

	/* Print some debugging information							*/
	if (op_prg_odb_ltrace_active ("ams_atm_gw"))
		{
		sprintf (disp_string, "Querying neighbor information for Object %d", my_objptr->objid);
		op_prg_odb_print_minor (disp_string, OPC_NIL);
		}

	/* Obtain the number of processors associated with this		*/
	/* module. Since the ATM Layer is located within a		*/
	/* processor, only processor objects are considered in		*/
	/* this search.												*/
	processor_count = op_topo_assoc_count (my_objptr->objid, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_PROC);

	/* Obtain the processor object ID and store this within		*/
	/* within the neighbors list								*/
	for (i = 0; i < processor_count; i++)
		{
		/* Obtain the object ID of the processor module			*/
		proc_objid = op_topo_assoc (my_objptr->objid, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_PROC, i);

		/* Create a structure to store the object ID			*/
		obj_ptr = (Obj* ) op_prg_mem_alloc (sizeof (Obj));
		obj_ptr->objid = proc_objid;

		/* Print some debugging information */
		if (op_prg_odb_ltrace_active ("ams_ipif_gw"))
			{
			sprintf (disp_string, "Storing Object %d in the neighbors list", obj_ptr->objid);
			op_prg_odb_print_minor (disp_string, OPC_NIL);
			}

		/* Insert this structure into the neighbor list			*/
		op_prg_list_insert ((List*)neighbor_listptr, obj_ptr, OPC_LISTPOS_TAIL);
		}

	/* The current module of interest for which neighbors are being located			*/
	/* has already been visited. Place this module in the list of visited modules	*/
	/* Subsequent invocations of the graph walk algorithm will ignore modules		*/
	/* that have been visited in order to avoin cycles in the topology				*/
	coll_ptr = (Coll*) op_prg_mem_alloc (sizeof (Coll));
	coll_ptr->coll_objid = my_objptr->objid;
	coll_ptr->visited_flag = OPC_TRUE;

	/* Print some debugging information							*/
	if (op_prg_odb_ltrace_active ("ams_atm_gw"))
		{
		sprintf (disp_string, "Inserting current object %d in the collection list", coll_ptr->coll_objid);
		op_prg_odb_print_minor (disp_string, OPC_NIL);
		}

	/* Insert element into the collection state pointer			*/
	op_prg_list_insert ((List*)collection_state_ptr, coll_ptr, OPC_LISTPOS_TAIL);

	FOUT;
	}

static void
ams_atm_sigmod_object_useful_query (void* PRG_ARG_UNUSED(collection_state_ptr),
	void* neighbor_objptr, Boolean* useful_status)
    {
    char                name_str[64];
    Obj*                my_objptr;
    int                 i, record_list_size;
    List*               proc_record_list_ptr;
 
    /* This function determines whether a module is useful or not. A module */
    /* is considered useful if the process model running within the module  */
    /* is the ams_atm_mgmt process                                          */
    FIN (ams_atm_gw_sigmod_object_useful_query ());
 
    /* Cast the object ID pointer to the regular form           */
    my_objptr = (Obj*) neighbor_objptr;
 
    /* Obtain the process model running within this node        */
    op_ima_obj_attr_get (my_objptr->objid, "process model", name_str);
 
    /* Create a list to store all registered atm_mgmt processes */
    proc_record_list_ptr = op_prg_list_create ();
 
    /* Discover all the registered ATM management processes     */
    oms_pr_process_discover (OPC_OBJID_INVALID, proc_record_list_ptr,
            "protocol", 	OMSC_PR_STRING, "atm_sig",
            "module objid", OMSC_PR_OBJID, my_objptr->objid, 
			OPC_NIL);
 
    /* Obtain the number of registered atm_mgmt processes       */
    record_list_size = op_prg_list_size (proc_record_list_ptr);
 
    /* If the associated neighbor has an atm_mgmt process, our 	*/
	/* search has ended                   						*/
    if (record_list_size > 0)
        {
        *useful_status = OPC_TRUE;
        }
    else
        {
        *useful_status = OPC_FALSE;
        }
 
    /* Clean up remove the entries from the process record list */
    for (i=0; i<record_list_size; i++)
        {
        op_prg_list_remove (proc_record_list_ptr,OPC_LISTPOS_HEAD);
        }
 
    /* Free the memory for the list.                            */
    op_prg_mem_free (proc_record_list_ptr);
 
    FOUT;
    }

static void
ams_atm_rtemod_object_useful_query (void* PRG_ARG_UNUSED(collection_state_ptr),
	void* neighbor_objptr, Boolean* useful_status)
	{
	char				name_str[64];
	Obj* 				my_objptr;
	int 				i, record_list_size;
	List* 				proc_record_list_ptr;

	/* This function determines whether a module is useful or not. A module	*/
	/* is considered useful if the process model running within the module	*/
	/* is the ams_atm_mgmt process											*/
	FIN (ams_atm_rtemod_object_useful_query ());

	/* Cast the object ID pointer to the regular form			*/
	my_objptr = (Obj*) neighbor_objptr;

	/* Obtain the process model running within this node		*/
	op_ima_obj_attr_get (my_objptr->objid, "process model", name_str);

	/* Create a list to store all registered atm_mgmt processes	*/
	proc_record_list_ptr = op_prg_list_create ();

	/* Discover all the registered ATM management processes     */
    oms_pr_process_discover (OPC_OBJID_INVALID, proc_record_list_ptr,
            "protocol",     OMSC_PR_STRING, "atm_dr",
            "module objid", OMSC_PR_OBJID, my_objptr->objid, 
            OPC_NIL);
 
    /* Obtain the number of registered atm_mgmt processes       */
    record_list_size = op_prg_list_size (proc_record_list_ptr);
 
    /* If the associated neighbor has an atm_mgmt process, our  */
    /* search has ended                                         */
    if (record_list_size > 0)
        {
        *useful_status = OPC_TRUE;
        }
    else
        {
        *useful_status = OPC_FALSE;
        }

	/* Clean up remove the entries from the process record list */
	for (i=0; i<record_list_size; i++)
		{
		op_prg_list_remove (proc_record_list_ptr,OPC_LISTPOS_HEAD);
		}
	
	/* Free the memory for the list.							*/
	op_prg_mem_free (proc_record_list_ptr);

	FOUT;
	}

static void
ams_atm_layer_object_useful_query (void* PRG_ARG_UNUSED(collection_state_ptr),
	void* neighbor_objptr, Boolean* useful_status)
	{
	char				name_str[64];
	Obj* 				my_objptr;
	int 				i, record_list_size;
	List* 				proc_record_list_ptr;

	/* This function determines whether a module is useful or not. A module	*/
	/* is considered useful if the process model running within the module	*/
	/* is the ams_atm_mgmt process											*/
	FIN (atm_layer_find_object_useful_query ());

	/* Cast the object ID pointer to the regular form			*/
	my_objptr = (Obj*) neighbor_objptr;

	/* Obtain the process model running within this node		*/
	op_ima_obj_attr_get (my_objptr->objid, "process model", name_str);

	/* Create a list to store all registered atm_layer processes	*/
	proc_record_list_ptr = op_prg_list_create ();

	/* Discover all the registered ATM management processes     */
    oms_pr_process_discover (OPC_OBJID_INVALID, proc_record_list_ptr,
            "protocol",     OMSC_PR_STRING, AMSC_MOD_PROTO_ATM_LAYER, 
            "module objid", OMSC_PR_OBJID, my_objptr->objid, 
            OPC_NIL);
 
    /* Obtain the number of registered atm_mgmt processes       */
    record_list_size = op_prg_list_size (proc_record_list_ptr);
 
    /* If the associated neighbor has an atm_mgmt process, our  */
    /* search has ended                                         */
    if (record_list_size > 0)
        {
        *useful_status = OPC_TRUE;
        }
    else
        {
        *useful_status = OPC_FALSE;
        }

    /* Clean up remove the entries from the process record list */
    for (i=0; i<record_list_size; i++)
        {
        op_prg_list_remove (proc_record_list_ptr,OPC_LISTPOS_HEAD);
        }
 
    /* Free the memory for the list.                            */
    op_prg_mem_free (proc_record_list_ptr);

	FOUT;
	}

static void
ams_atm_gw_through_neighbor_query (void* collection_state_ptr1, void* neighbor_objptr, Boolean* through_status)
	{
	char			name_str[64];
	Obj				*my_objptr;
	int 			list_size, i;
	Coll 			*coll_ptr;
	int				record_list_size;
	List			proc_record_list;
	OmsT_Pr_Handle	process_record_handle;
	List* 			collection_state_ptr;
	
	/** This function determines whether the search should	**/
	/** continue beyond the input module or whether this 	**/
	/** module has already been visited						**/
	FIN (atm_through_neighbor_query ());

	/* Cast the object ID pointer to the regular form	*/
	my_objptr = (Obj*) neighbor_objptr;
	
	/* Cast the List pointer to the regular form		*/
	collection_state_ptr = (List*) collection_state_ptr1;
	
	/* Obtain the count of nodes already visited		*/
	list_size = op_prg_list_size (collection_state_ptr);

	/* Initialize a list for storing all the processes 	*/
	/* that we are about to discover during the process	*/
	/* discovery calls in the loop below.				*/
	op_prg_list_init (&proc_record_list);

	/* If a module has been visited, it can be ignored.	*/
	/* If a module has not been visited, and it is the	*/
	/* AAL or ATM layer, return a true status			*/
	for (i=0; i<list_size; i++)
		{
		/* Access the element within the collection list*/
		coll_ptr = (Coll *)op_prg_list_access (collection_state_ptr, i);

		/* Check if the module has already been visited	*/
		if ((coll_ptr->coll_objid == my_objptr->objid) && (coll_ptr->visited_flag == OPC_TRUE))
			{
			/* We should not go through this module		*/
			/* Return a false status and break out of	*/
			/* this function							*/
			*through_status = OPC_FALSE;
			break;
			}

		/* Obtain the process model attribute of the module		*/
		op_ima_obj_attr_get (my_objptr->objid, "process model", name_str);

		/* Discover the process that matches the object ID of interest	*/
		/* If the process is the atm_mgmt process or the IPAL process	*/
		/* we can end this search. We must not cross another IPAL 		*/
		/* boundary since this may result in cycles in the topology		*/
		oms_pr_process_discover (OPC_OBJID_INVALID, &proc_record_list,
			"module objid", OMSC_PR_OBJID, my_objptr->objid, OPC_NIL);

		/* Obtain the list size  of all the registered processes	*/
		record_list_size = op_prg_list_size (&proc_record_list);

		/* If the list size is zero, we must continue the search	*/
		if (record_list_size == 0)
			{
			*through_status = OPC_TRUE;
			}
		else
			{
			/* Access the registered element						*/
			process_record_handle = (OmsT_Pr_Handle) op_prg_list_remove (&proc_record_list, OPC_LISTPOS_HEAD);

			/* Obtain the protocol name that has been published		*/
			oms_pr_attr_get (process_record_handle, "protocol", OMSC_PR_STRING, &name_str);

			/* If this module is an IP Interface module, then do 	*/
			/* not attempt to query its neighbors as there is no 	*/
			/* ATM component beyond IPIF. When looking at IPAL's 	*/
			/* neighbors, do not go beyond IP.						*/
			if ((strcmp (name_str, "ipal") == 0) || (strcmp (name_str, "voice_dispatch") == 0) ||
				(strcmp (name_str, "umts_atm_interface") == 0) || (strcmp (name_str, "ip") == 0))
				{
				*through_status = OPC_FALSE;
				}
			else
				{
				*through_status = OPC_TRUE;
				}
			
			/* Empty the temporary list if necessary.				*/
			while (op_prg_list_size (&proc_record_list))
				op_prg_list_remove (&proc_record_list, OPC_LISTPOS_HEAD);			
			}
		}
	
	FOUT;
	}

static void
ams_atm_gw_node_collection_handler (void* PRG_ARG_UNUSED(collection_state_ptr),
	void* neighbor_objptr)
	{
	Obj		*my_objptr;
	char	disp_string [128];

	/** The final result of the graph walk algorithm is returned	**/
	/** in the form of a global variable containing the object ID	**/
	/** of the ATM management process within this function.			**/
	FIN (atm_node_collection_handler ());

	/* Cast the object pointer to the regular form	*/
	my_objptr = (Obj*) neighbor_objptr;

	/* Set the global variable to contain the		*/
	/* result of the graph walk algorithm			*/
	final_objid = my_objptr->objid;

	/* Print some debugging information */
	if (op_prg_odb_ltrace_active ("ams_atm_gw"))
		{
		sprintf (disp_string, "The graph walk procedure result is Object %d", final_objid);
		op_prg_odb_print_minor (disp_string, OPC_NIL);
		}

	FOUT;
	}

static void
ams_atm_gw_dealloc_handler (void* object_ptr)
	{
	Obj*	my_objptr;

	/** This function deallocated memory for any input objects **/
	FIN (atm_dealloc_handler ());

	/* Cast the object pointer to the regular form	*/
	my_objptr = (Obj*) object_ptr;

	/* Free the associated memory					*/
	op_prg_mem_free (my_objptr);

	FOUT;
	}

static void
ams_atm_gw_dealloc (void* object_ptr, void* list_ptr)
	{
	/** This function deallocated memory for any input objects **/
	FIN (ams_atm_gw_dealloc (object_ptr, listptr));

	/* Free the associated memory                   */
	op_prg_mem_free ((Obj*) object_ptr);
	op_prg_mem_free ((List*) list_ptr);

	FOUT;
	}

