/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/mpls/mpls_path_support.ex.c (72673 bytes, 1995 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* OPNET MPLS Model Suite Support package  	*/
/* Support package for Modeling file-based  */
/* Label Switched Path specification		*/

/****************************************/
/* 		Copyright (C) 1986-2008		*/
/*       by OPNET Technologies, Inc.	*/
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

#define MPLSC_EXPORT DLLEXPORT

#include <stdlib.h>
#include <opnet.h>
#include <oms_pr.h>
#include <string.h>
#include <ip_support.h>
#include <oms_path_support.h>
#include <mpls_support.h>
#include <mpls_ldp_support.h>
#include <mpls_path_support.h>
#include <mpls_igp_interface_defs.h>
#include <oms_tan.h>
#include <ip_addr_v4.h>

/* Global variables to this file */

/* Uses various bits of this integer to identify types	*/
/* (static/dynamic) of LSPs present in the network.		*/
static unsigned int	global_lsp_type_catalogue;

#define RESOURCE_CLASS_TYPE_INCLUDE_ALL		0
#define RESOURCE_CLASS_TYPE_INCLUDE_ANY		1
#define RESOURCE_CLASS_TYPE_EXCLUDE_ALL		2
#define RESOURCE_CLASS_TYPE_AFFINITY_MASK 	3


EXTERN_C_BEGIN

/*** PROTOTYPES **/
static void
mpls_path_support_static_lsp_parse (MplsT_Path_Info* path_info_ptr, 
								MplsT_Lsp_State_Info* lsp_state_info_ptr);	

static void
mpls_path_support_dynamic_lsp_parse (MplsT_Path_Info* path_info_ptr, 
								MplsT_Lsp_State_Info* lsp_state_info_ptr);

static void
mpls_path_support_lsp_specs_read (Objid path_objid, OmsT_Path_Table_Info* path_table_handle);

static void
mpls_path_support_lsp_info_from_file_build (const char* spec_file_name, 
								OmsT_Path_Table_Info* path_table_handle);

static void
mpls_path_support_dyn_lsp_parse (Objid path_objid, MplsT_Path_Info** path_info_pptr);

static MplsT_Constraint_Info*
mpls_path_support_lsp_constraint_info_get (Objid path_objid, Objid ingress_node_id);

static void
mpls_path_support_lsp_routes_info_set (Objid path_objid, MplsT_Path_Info* path_info_ptr, Objid ingress_node_id);

MPLS_EXPORT void
mpls_path_support_igp_shortcut_info_in_module_data_set (MplsT_Path_Attrs * lsp_attrs_ptr, IpT_Rte_Module_Data* iprmd_ptr);

static void
mpls_path_support_explicit_route_from_ingress_get (Objid ingress_node_id, 
														MplsT_Route_Info* ith_route_info_ptr, 
														char* lsp_route_name);
static int
mpls_path_support_route_info_compare_proc (const void* a_route_void_ptr, const void* b_route_void_ptr);	

static int
mpls_path_support_tlv_er_compare_proc (const void* a_tlv_void_ptr, const void* b_tlv_void_ptr);	

static void
mpls_path_support_path_details_get (Objid path_objid, MplsT_Route_Info* ith_route_info_ptr, MplsT_Path_Info* path_info_ptr);

EXTERN_C_END

/*** EXTERNALLY CALLABLE PROCEDURES	***/
	
List*
Mpls_Path_Support_Path_List_Get (void)
	{
	PrgT_String_Hash_Table* 	path_table_ptr 		= OPC_NIL;
	List*						keys_list_ptr		= OPC_NIL;
	int							num_keys, index_i;
	char*						ith_key;
	MplsT_Path_Info*			ith_path_info_ptr 	= OPC_NIL;
	static List*				path_list_ptr = OPC_NIL;
	
	/** Returns a list of MPLS Paths	**/
	FIN (Mpls_Path_Support_Path_List_Get ())

	if (path_list_ptr == OPC_NIL)
		{
		/* Initialize few global variables */
		global_lsp_type_catalogue = 0;
		path_list_ptr = op_prg_list_create ();
		
		/* Get the table of paths			*/	
		path_table_ptr = Oms_Path_Support_Path_Table_Get (OmsC_Path_Type_Mpls_Lsp);	

		/* Get a list of keys in this table	*/
		keys_list_ptr  	= prg_string_hash_table_keys_get (path_table_ptr);	
		num_keys		= op_prg_list_size (keys_list_ptr);

		for (index_i = 0; index_i < num_keys; index_i++)
			{
			/* Get the ith key and the path info corresponding to that key  */
			ith_key = (char*) op_prg_list_access (keys_list_ptr, index_i);
			
			ith_path_info_ptr = (MplsT_Path_Info*) 
				prg_string_hash_table_item_get (path_table_ptr, ith_key);

			if (ith_path_info_ptr != OPC_NIL)
				{
				MplsT_Path_Attrs*	path_attrs_p = OPC_NIL;
				path_attrs_p = (MplsT_Path_Attrs*) ith_path_info_ptr->path_attrs;

				/* Store the LSP type in a global catalogue for easy reference */
				global_lsp_type_catalogue |= path_attrs_p->lsp_type;
				
				op_prg_list_insert (path_list_ptr, ith_path_info_ptr, OPC_LISTPOS_TAIL);
				}
			
			/* Continue till all the paths are placed in the list 	*/
			}
		}
	
	/* Free the memory for the list of keys obtained				*/
	if (keys_list_ptr != OPC_NIL)
		{
		/* Free the list members									*/
		op_prg_list_free (keys_list_ptr);
		
		/* Free the list itself										*/
		op_prg_mem_free (keys_list_ptr);
		}
	
	/* Return the list of paths		*/
	FRET (path_list_ptr);
	}

Boolean
Mpls_Path_Support_Lsp_Type_Exists (MplsT_Lsp_Type lsp_type)	
	{
	Boolean		type_exists = OPC_FALSE;
	
	/* Check if a particular LSP type exists in the network using	*/
	/* the global catalogue variable "global_lsp_type_catalogue"	*/
	FIN (Mpls_Path_Support_Lsp_Type_Exists (void));
	
	switch (lsp_type)
		{
		case MplsC_Lsp_Type_Static:
		case MplsC_Lsp_Type_Elsp:
		case MplsC_Lsp_Type_Llsp:
			type_exists = MPLS_IS_STATIC_LSP (global_lsp_type_catalogue);
			break;
		
		case MplsC_Lsp_Type_Dynamic:
		case MplsC_Lsp_Type_Dyn_Elsp:
		case MplsC_Lsp_Type_Dyn_Llsp:
			type_exists = MPLS_IS_DYNAMIC_LSP (global_lsp_type_catalogue);
			break;		
		
		default:
			type_exists = OPC_FALSE;
			break;
		}
	
	FRET (type_exists);
	}


MPLSC_EXPORT void
Mpls_Path_Support_Lsp_Table_Init (const char input_spec_file_name [512])
	{
	int						num_paths, index_i;
	List*					path_lptr 				= OPC_NIL;
	MplsT_Path_Info*		ith_path_info_ptr 		= OPC_NIL;
	MplsT_Path_Attrs*		ith_path_attrs_ptr 		= OPC_NIL;
	MplsT_Lsp_State_Info*	ith_path_state_info_ptr = OPC_NIL;
	static Boolean			lsp_table_initialized	= OPC_FALSE;
	static char*			lsp_spec_file_name		= OPC_NIL;
	int						num_lsps				= 0;
	Boolean					lsp_exist				= OPC_FALSE;
	int						index_j				  	= 0;
	Objid					jth_path_objid;
	
	/** Builds and initializes the table of LSPs				**/
	FIN (mpls_path_support_lsp_table_init ())

	if (lsp_table_initialized == OPC_TRUE)
		{
		/* Initialization has already been done. Exit			*/
		FOUT;
		}

	/* Set the intialization status, so that it is not repeated */
	lsp_table_initialized = OPC_TRUE;

	/* No specification file is set if the string is "Not Used" */
	if (strcmp (input_spec_file_name, "Not Used") != 0)
		{
		/* Create the file name										*/
		lsp_spec_file_name = (char*) op_prg_mem_alloc (sizeof (char) * 
					(strlen(input_spec_file_name)+strlen("-lsp_info")+1));
		sprintf (lsp_spec_file_name, "%s%s", input_spec_file_name, "-lsp_info");
		}
	else
		{
		/* LSP Specification file is not used thus check if atleast	*/
		/* one LSP exist in the network								*/
		
		/* Get all the paths that are in the current network		*/
		num_lsps = op_topo_object_count (OPC_OBJTYPE_PATH);
		
		/* Go through the paths and make sure that MPLS LSP exist	*/
		for (index_j = 0; index_j < num_lsps; index_j++)
			{
			/* Loop through the paths and check for the existance 	*/
			/* the attribute LSP type. This attribute is what we	*/
			/* use to identify if a path is an LSP 					*/
			jth_path_objid = op_topo_object (OPC_OBJTYPE_PATH, index_j);
			
			/* Make sure that the path object id is for an LSP		*/
			/* before processing it									*/							
			if (op_ima_obj_attr_exists (jth_path_objid, "LSP Type") == OPC_TRUE)
				{
				lsp_exist = OPC_TRUE;
				break;
				}
			} /* Continue on with the next path 					*/
		
		/* If there are no LSPs in the network then do nothing 		*/
		/* exit the function 										*/
		if (lsp_exist == OPC_FALSE)
			{
			FOUT;
			}
		}
			
	/* First build the path table from the path objects and the */
	/* specified file											*/
	Oms_Path_Support_Path_Table_Build (OmsC_Path_Type_Mpls_Lsp, lsp_spec_file_name, 
											(OmsT_Path_Support_Path_Object_Parse_Proc) mpls_path_support_lsp_specs_read, 
											(OmsT_Path_Support_Path_File_Parse_Proc) mpls_path_support_lsp_info_from_file_build);

	/* Get the list of paths installed in this scenario			*/
	path_lptr = Mpls_Path_Support_Path_List_Get ();
	num_paths = op_prg_list_size (path_lptr);

	/* Go through the list of all the paths and set the state	*/
	/* information for each of them								*/
	for (index_i = 0; index_i < num_paths; index_i++)
		{
		ith_path_info_ptr = (MplsT_Path_Info*) op_prg_list_access (path_lptr, index_i);

		/* Create the state information data for this path		*/
		ith_path_state_info_ptr = (MplsT_Lsp_State_Info*) 
										op_prg_mem_alloc (sizeof (MplsT_Lsp_State_Info));

		/* Based on the type of the LSP fill up the state info	*/
		ith_path_attrs_ptr = (MplsT_Path_Attrs*) ith_path_info_ptr->path_attrs;

		switch (ith_path_attrs_ptr->lsp_type)
			{
			case MplsC_Lsp_Type_Elsp:
			case MplsC_Lsp_Type_Llsp:
				{
				mpls_path_support_static_lsp_parse (ith_path_info_ptr, ith_path_state_info_ptr);
				break;
				}
			case MplsC_Lsp_Type_Dyn_Elsp:	
			case MplsC_Lsp_Type_Dyn_Llsp:	
				{
				mpls_path_support_dynamic_lsp_parse (ith_path_info_ptr, ith_path_state_info_ptr);
				break;
				}

			} /* End of switch */

		/* Set the client state on the Path info				*/
		Oms_Path_Support_Path_State_Set (OmsC_Path_Type_Mpls_Lsp, ith_path_info_ptr->name, 
										ith_path_state_info_ptr);
		}

	FOUT;
	}

/** INTERNALLY CALLABLE FUNCTIONS **/
static void
mpls_path_support_static_lsp_parse (MplsT_Path_Info* path_info_ptr, MplsT_Lsp_State_Info* lsp_info_ptr)	
	{
	int								num_hops;
	List*							path_details_lptr = OPC_NIL;
	
	/* Parses the parameters of static lsp */
	FIN (mpls_path_support_static_lsp_parse ());

	/* Get the path details information 						*/
	path_details_lptr = path_info_ptr->path_details_lptr; 
	num_hops = op_prg_list_size (path_details_lptr);

	/* The total throughput stats needed is (num_hops - 1) 		*/
	/* Throughput statistics are not longer lists				*/
	lsp_info_ptr->tput_stats_lptr = op_prg_list_create ();

	FOUT;
	}
	
static void
mpls_path_support_dynamic_lsp_parse (MplsT_Path_Info* path_info_ptr, 
											MplsT_Lsp_State_Info* lsp_info_ptr)	
	{
	int								index_i;	
	int								stat_index;	
	int								num_hops;
	List*							path_details_lptr 	= OPC_NIL;
	MplsT_LDP_TLV_ER_Hop*			hop_ptr;
	MplsT_LDP_TLV_ER*				er_tlv_ptr			= OPC_NIL;
	MplsT_Hop_Info*					ith_hop_info_ptr	= OPC_NIL;	
	int								routes_list_size	= 0;
	int								route_index			= 0;
	MplsT_Route_Info*				ith_route_ptr		= 0;	
	
	/* Parses the parameters of dynamic lsp */
	FIN (mpls_path_support_dynamic_lsp_parse ());

	/* Create list which holds information about about te bindings for this lsp */
	lsp_info_ptr->lsp_bindings_lptr = op_prg_list_create ();
	
	/* Indicate that this lsp has not been started yet */
	lsp_info_ptr->proc_started = OPC_FALSE;
	
	/* Create lists for storing traversed hops and links */
	lsp_info_ptr->traversed_nodes_lptr = op_prg_list_create ();
	lsp_info_ptr->traversed_links_lptr = op_prg_list_create ();
	lsp_info_ptr->times_lptr = op_prg_list_create ();
	lsp_info_ptr->current_stat_index = -1;
	
	/* Create a list to hold TLVs of all routes.	*/
	lsp_info_ptr->er_tlv_list_ptr = op_prg_list_create ();
	
	routes_list_size = op_prg_list_size (path_info_ptr->routes_lptr);
	
	for (route_index = 0; route_index < routes_list_size; route_index++)
		{
		ith_route_ptr = (MplsT_Route_Info *) op_prg_list_access (path_info_ptr->routes_lptr, route_index);

		/* Get the path details information 						*/
		path_details_lptr = ith_route_ptr->path_details_lptr;
		num_hops = op_prg_list_size (path_details_lptr);
	
		/* Allocate memory for ER tlv for this route */
		er_tlv_ptr = (MplsT_LDP_TLV_ER*) op_prg_mem_alloc (sizeof (MplsT_LDP_TLV_ER));
		er_tlv_ptr->routes_lptr = op_prg_list_create ();	
		er_tlv_ptr->priority = ith_route_ptr->priority;
		
		for (index_i = 0, stat_index = 0; index_i < num_hops; stat_index++, index_i++)
			{					
			ith_hop_info_ptr = (MplsT_Hop_Info*) op_prg_list_access (path_details_lptr, index_i);

			/* Create hop info pointer */
			hop_ptr = (MplsT_LDP_TLV_ER_Hop*) op_prg_mem_alloc (sizeof (MplsT_LDP_TLV_ER_Hop));				
			hop_ptr->stat_index = 0;
			hop_ptr->link_name 	= OPC_NIL;
		
			/*********************  Parse Explicit Hops in this Dynamic LSP **************/
			/* Get specification type */
			/* Check whether the specification is strict or lose */
			if (ith_hop_info_ptr->hop_type == MPLSC_Node_Specification_Strict)
				{
				/* Node specification is strict */
				hop_ptr->L = 0;				
				
				/* See if link name is specified */
				if (ith_hop_info_ptr->link_name != OPC_NIL)
					{
					/* Copy the link name into the hop structure */
					hop_ptr->link_name = 
					(char*) op_prg_mem_alloc (sizeof (char) * (strlen (ith_hop_info_ptr->link_name) + 1));
					strcpy (hop_ptr->link_name, ith_hop_info_ptr->link_name);
					}
				else
					{
					/* Link name is not going to be used in LSP establishment */
					hop_ptr->link_name = OPC_NIL;
					}
				}
			else
				{														
				/* Node specification is loose */
				hop_ptr->L = 1;	
				
				/* Link name is not going to be used in LSP establishment */
				hop_ptr->link_name = OPC_NIL;		
				}
	
			/* Store the node name in the hop informaiton 					*/	
			strcpy (hop_ptr->hop_address, ith_hop_info_ptr->node_name);			
	   	
			/* Copy the Hop IP Address										*/
			hop_ptr->hop_ip_address = ip_address_copy (ith_hop_info_ptr->hop_ip_address);
		
			/* Insert the node into the explicit route */
			op_prg_list_insert (er_tlv_ptr->routes_lptr, hop_ptr, OPC_LISTPOS_TAIL);						
			
			} /* End recording TLV information for this route.	*/
		
		/* Insert parsed Explicit Route pointer into the lsp structure */
		op_prg_list_insert_sorted (lsp_info_ptr->er_tlv_list_ptr,  er_tlv_ptr, 
			mpls_path_support_tlv_er_compare_proc);

		} /* End recording TLV information for all routes.	*/
	
	/* Set one route as the TLV to use by default. This is being done	*/
	/* so that LSP setup process is initiated. In mpls_ldp_mgr, the		*/
	/* routes are considered in the order they have been added to the	*/
	/* list.															*/
	lsp_info_ptr->er_tlv_ptr = er_tlv_ptr;
		
	FOUT;
	}


static void
mpls_path_support_lsp_specs_read (Objid path_objid, OmsT_Path_Table_Info* path_table_handle)
	{
	MplsT_Path_Info*		path_info_ptr 		=	OPC_NIL;
	MplsT_Path_Info*		temp_path_info_ptr 	=	OPC_NIL;
	MplsT_Path_Attrs*		mpls_path_attrs_ptr	= 	OPC_NIL;
	MplsT_Static_Hop_Info*  ith_hop_info_ptr	= 	OPC_NIL;
	char					path_name [256];
	char					intf_in_str [32];
	Objid					path_details_objid;
	int						num_hops, index_i;
	Objid					ith_hop_info_objid;
	char					hop_node_name [256];
	MplsT_Route_Info*		route_info_ptr 		= OPC_NIL;
	MplsT_Static_Hop_Info*	jth_hop_info_ptr	= OPC_NIL;	
	int						index_j;
	List*					path_details_lptr 	= OPC_NIL;
	List*					node_path_lptr		= OPC_NIL;
	List*					temp_lptr			= OPC_NIL;
	
	/** Read the path details from the path object and return a path info data **/
	FIN (mpls_path_support_lsp_specs_read (Objid path_objid, OmsT_Path_Table_Info* path_table_handle));
	
	/* Make sure that the path object id is for an LSP before processing it	*/		
	if (op_ima_obj_attr_exists (path_objid, "LSP Type") == OPC_FALSE)
		{
		FOUT;
		}
	
	/* This is a path representing an LSP. Read the 	*/
	/* specifications associated with this path and 	*/
	/* store it in the path table 						*/
			
	/* Create a path information data structure 	*/
	path_info_ptr = (OmsT_Path_Info*) op_prg_mem_alloc (sizeof (OmsT_Path_Info));

	/* Parse the path object and store the information	as required				*/
	/* Path Name 		*/
	op_ima_obj_attr_get (path_objid, "name", path_name);
	path_info_ptr->name = (char*) op_prg_mem_alloc ((strlen (path_name)+1)*sizeof(char));
	strcpy (path_info_ptr->name, path_name);	

	/* Path Object ID	*/
	path_info_ptr->object_id = path_objid;

	/* Path Attributes	*/
	mpls_path_attrs_ptr = (MplsT_Path_Attrs*) op_prg_mem_alloc (sizeof (MplsT_Path_Attrs));
	
	/* This variable keeps track of which route is being tried now. It is useful when	*/
	/* multiple explicit routes have been defined on the LSP and we want to try all of 	*/
	/* them before scheduling a retry based on the retry parameters.					*/	
	mpls_path_attrs_ptr->next_attempt_rte = 0;
	
	path_info_ptr->path_attrs = mpls_path_attrs_ptr;

	/* Path details - info on hops	*/
	path_info_ptr->path_details_lptr = op_prg_list_create ();

	/* LSP Type			*/
	op_ima_obj_attr_get (path_objid, "LSP Type", &mpls_path_attrs_ptr->lsp_type);

	switch (mpls_path_attrs_ptr->lsp_type)
		{
		case MplsC_Lsp_Type_Dyn_Elsp:
		case MplsC_Lsp_Type_Dyn_Llsp:
			{
			mpls_path_support_dyn_lsp_parse (path_objid, &path_info_ptr);	
			break;
			}
		case MplsC_Lsp_Type_Elsp:
		case MplsC_Lsp_Type_Llsp:
			{
			/* Read in the path details */
			op_ima_obj_attr_get (path_objid, "Path Details", &path_details_objid);
			num_hops = op_topo_child_count (path_details_objid, OPC_OBJTYPE_GENERIC);
			path_info_ptr->path_details_lptr = op_prg_list_create ();

			for (index_i = 0; index_i < num_hops; index_i++)
				{
				/* Get the ith row - which has the details of the ith hop	*/
				ith_hop_info_objid = op_topo_child (path_details_objid, 
													OPC_OBJTYPE_GENERIC, index_i);

				/* Allocate memory to store the hop information				*/
				ith_hop_info_ptr = (MplsT_Static_Hop_Info*) op_prg_mem_alloc (
															sizeof (MplsT_Static_Hop_Info));

				/* Node that the path goes through							*/
				op_ima_obj_attr_get (ith_hop_info_objid, "Node Name", hop_node_name);
				ith_hop_info_ptr->node_name = (char*) op_prg_mem_alloc ((strlen (hop_node_name)+1)*
																		sizeof (char));
				strcpy (ith_hop_info_ptr->node_name, hop_node_name);

				/* Get the path details										*/
				op_ima_obj_attr_get (ith_hop_info_objid, "Interface In", intf_in_str);
				ith_hop_info_ptr->intf_in = atoi (intf_in_str);

				op_ima_obj_attr_get (ith_hop_info_objid, "Label In", 	 &ith_hop_info_ptr->label_in);
				op_ima_obj_attr_get (ith_hop_info_objid, "Interface Out",&ith_hop_info_ptr->intf_out);
				op_ima_obj_attr_get (ith_hop_info_objid, "Label Out", 	 &ith_hop_info_ptr->label_out);
				op_ima_obj_attr_get (ith_hop_info_objid, "Label Operation",&ith_hop_info_ptr->label_op);
				op_ima_obj_attr_get (ith_hop_info_objid, "EXP <-> PHB Mapping", ith_hop_info_ptr->exp_to_phb);		
				
				/* Insert the hop iformation into the path details list at the tail		*/
				op_prg_list_insert (path_info_ptr->path_details_lptr, 
									ith_hop_info_ptr, OPC_LISTPOS_TAIL);
				}

			break;
			}
		default:
			{
			break;
			}

		} /* End of Switch */

	/* Check if list of routes for this LSP exist		*/
	if (path_info_ptr->routes_lptr != OPC_NIL)
		{
		/* Get the first route in the list and assign	*/
		/* the path details to the LSP					*/
		route_info_ptr = (MplsT_Route_Info*) op_prg_list_access (path_info_ptr->routes_lptr, OPC_LISTPOS_HEAD);
		
		/* Assign the Path Details list that will be	*/
		/* stored in this LSP							*/
		path_info_ptr->path_details_lptr = route_info_ptr->path_details_lptr;
		}
		
	/* Insert the path into the path table				*/
	prg_string_hash_table_item_insert (path_table_handle->path_table, path_info_ptr->name,
					(void*) path_info_ptr, (void**) &temp_path_info_ptr);

	/* The Node Table maintained in path_table_handle	*/
	/* contains all the nodes through which atleast one	*/
	/* path traverses.  Now loop through the hops 		*/
	/* (intermediate nodes that this path traverses 	*/
	/* through and insert the path information into the */
	/* list maintained for each of the component nodes	*/
	
	/* Assign the Path Details list that will be		*/
	/* stored in this LSP								*/
	path_details_lptr = path_info_ptr->path_details_lptr;
	
	num_hops = op_prg_list_size (path_details_lptr);
	for (index_j = 0; index_j < num_hops; index_j++)
		{
		jth_hop_info_ptr = (MplsT_Static_Hop_Info*) op_prg_list_access (path_details_lptr, 
																		index_j);

		node_path_lptr = (List*) prg_string_hash_table_item_get (path_table_handle->node_table, 
														jth_hop_info_ptr->node_name); 
	
		if (node_path_lptr == OPC_NIL) /* This is the first path through this node */
			{
			/* Create a list and insert it into the hash table					*/
			node_path_lptr = op_prg_list_create ();
			prg_string_hash_table_item_insert (path_table_handle->node_table, jth_hop_info_ptr->node_name, (void*) node_path_lptr, (void**) &temp_lptr);
			}

		/* Add the current path information to the list of paths that go through */
		/* this node															 */
		op_prg_list_insert (node_path_lptr, path_info_ptr, OPC_LISTPOS_TAIL);
		}
		
	FOUT;
	}

static void
mpls_path_support_dyn_lsp_parse (Objid path_objid, MplsT_Path_Info** path_info_pptr)	
	{
	Objid							rec_comp_objid, rec_row_objid;
	Objid							row_objid, comp_lsp_params_objid;
	Objid 							ingress_node_id;
	MplsT_Path_Info*				path_info_ptr 			= OPC_NIL;
	MplsT_Path_Attrs*				path_attrs_ptr			= OPC_NIL;
	Objid							metric_comp_objid;
	Objid							metric_row_objid;
	int								metric_type;
	int								metric_value;
	Boolean							igp_shortcuts			= OPC_FALSE;
	char							addr_str [256];
	
	/* Parses the parameters of dynamic lsp 								*/
	FIN (mpls_path_support_dyn_lsp_parse ());

	/* Get the Path Attributes for this LSP									*/
	path_info_ptr = *path_info_pptr;
	path_attrs_ptr = (MplsT_Path_Attrs*) path_info_ptr->path_attrs;

	/* Get object ID of the Ingress of this LSP								*/
	ingress_node_id = op_topo_assoc (path_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_ALL, 0);	
	
	/* Assign these Constraints to the LSp Path Attribute					*/
	path_attrs_ptr->constraint_info_ptr = mpls_path_support_lsp_constraint_info_get (path_objid, ingress_node_id);

	/* Get comp attribute for TE parameters 								*/
	op_ima_obj_attr_get (path_objid, "Recovery Parameters", &rec_comp_objid);
	rec_row_objid = op_topo_child (rec_comp_objid, OPC_OBJTYPE_GENERIC, 0);
	
	/* Get recovery parameters 												*/
	op_ima_obj_attr_get (rec_row_objid, "Retry Timer", &path_attrs_ptr->retry_timer);
	op_ima_obj_attr_get (rec_row_objid, "Number of Attempts", &path_attrs_ptr->max_attempts);
			
	/* Get start and end times 												*/
	op_ima_obj_attr_get (path_objid, "Setup Parameters", &comp_lsp_params_objid);
	row_objid = op_topo_child (comp_lsp_params_objid, OPC_OBJTYPE_GENERIC, 0);
	op_ima_obj_attr_get (row_objid, "Start Time", &path_attrs_ptr->start_time);
	op_ima_obj_attr_get (row_objid, "End Time", &path_attrs_ptr->end_time);

	/* Set the information about Configured routes into Path Info			*/
	mpls_path_support_lsp_routes_info_set (path_objid, path_info_ptr, ingress_node_id);
	
	/* Get the LSP Name fro the LSP info to Path Attrs						*/	
	path_attrs_ptr->lsp_name = (char*) op_prg_mem_alloc (sizeof (char) * (strlen (path_info_ptr->name) + 1));		
	strcpy (path_attrs_ptr->lsp_name, path_info_ptr->name);
	
	/* Initialize Source address for this LSP i.e. address of ingress LER	*/		
	path_attrs_ptr->source_address = IPC_ADDR_INVALID;
	
	/* Read the source address attribute from the LSP path object.	*/
	op_ima_obj_attr_get (path_objid, "Address - Source", &addr_str);
	
	/* Parse the address string if it has been set to an explicit IP address.	*/	
	if (strcmp ("Auto Assigned", addr_str) != 0)
		{
		if (ip_address_string_test (addr_str) == OPC_TRUE)
			{
			/* Convert the addr string to IP internal representation. 		*/		
			path_attrs_ptr->source_address = ip_address_create (addr_str);
			}
		}
	
	/* Initialize Dest address for this LSP i.e. address of the egress LER	*/		
	path_attrs_ptr->dest_address = IPC_ADDR_INVALID;
	
	/* Read the source address attribute from the LSP path object.	*/
	op_ima_obj_attr_get (path_objid, "Address - Destination", &addr_str);
	
	/* Parse the address string if it has been set to an explicit IP address.	*/	
	if (strcmp ("Auto Assigned", addr_str) != 0)
		{
		if (ip_address_string_test (addr_str) == OPC_TRUE)
			{
			/* Convert the addr string to IP internal representation. 		*/		
			path_attrs_ptr->dest_address = ip_address_create (addr_str);
			}
		}
	
	/* Get LSP Metric parameters											*/
	op_ima_obj_attr_get (path_objid, "Announce IGP Shortcuts", &igp_shortcuts);
	path_attrs_ptr->igp_shortcuts = igp_shortcuts;
	
	/* Get LSP Metric parameters											*/
	op_ima_obj_attr_get (path_objid, "LSP Metric", &metric_comp_objid);
	metric_row_objid = op_topo_child (metric_comp_objid, OPC_OBJTYPE_GENERIC, 0);
	
	/* Get recovery parameters 												*/
	op_ima_obj_attr_get (metric_row_objid, "Type", &metric_type);
	op_ima_obj_attr_get (metric_row_objid, "Value", &metric_value);
	
	/* Assign Metric params to the LSP attributes							*/
	path_attrs_ptr->lsp_metric_type = metric_type;
	path_attrs_ptr->lsp_metric_value = metric_value;
	
	FOUT;
	}

static void
mpls_path_support_lsp_info_from_file_build (const char* spec_file_name, 
								OmsT_Path_Table_Info* path_table_handle)
	{
	int							num_path_specs, index_i;
	int							num_path_attrs, index_j;
	int							num_elements;
	int							num_nodes_in_path, index_k;
	List*						path_spec_list_ptr 		= OPC_NIL;
	List*						node_lsp_lptr			= OPC_NIL;
	List*						temp_lsp_lptr 			= OPC_NIL;
	MplsT_Path_Info*			ith_path_info_ptr		= OPC_NIL;
	MplsT_Path_Info*			existing_path_info_ptr	= OPC_NIL;
	MplsT_Path_Info*			temp_path_info_ptr		= OPC_NIL;
	MplsT_Path_Attrs*			path_attrs_ptr			= OPC_NIL;
	MplsT_Static_Hop_Info*		hop_info_ptr			= OPC_NIL;
	MplsT_Static_Hop_Info*		kth_hop_info_ptr		= OPC_NIL;
	List*						path_attrs_lptr 		= OPC_NIL;
	List*						ith_path_attr_props_lptr= OPC_NIL;
	char*						ith_path_spec_str		= OPC_NIL;
	char*						path_name_temp_str		= OPC_NIL;
	char*						hop_name				= OPC_NIL;	
	char*						keyword_str 			= OPC_NIL;
	char*						hop_type_str			= OPC_NIL;

	/** Read the specification and the details of each of the path 	**/
	/** and store them in a hash table of path information			**/
	
	/** The format of the file is keyword:value 					**/
	/** The recognized keywords are Static, Dynamic, Start, End, 	**/
	/** Hop, Retry, Delay, Bandwidth, Max_Attempts and color		**/
	/** if it is not any of the specified keyword, then it taken to **/
	/** to be a node name (hop) through which the path flows		**/
	
	FIN (oms_path_support_lsp_info_table_build (List* path_spec_list_ptr))

	/* Create an lsp file table handle					*/
	/* Read the file. It is a GDF file					*/
	path_spec_list_ptr 	= op_prg_gdf_read (spec_file_name);

	if (path_spec_list_ptr == OPC_NIL)
		{
		/* Error in reading the GDF file. Exit			*/
		FOUT;
		}

	/* Number of paths in the GDF file					*/
	num_path_specs 		= op_prg_list_size (path_spec_list_ptr);

	for (index_i = 0; index_i < num_path_specs; index_i++)
		{
		ith_path_spec_str  = (char*) op_prg_list_access (path_spec_list_ptr, index_i);
	
		/* Create a path attributes structure				*/
		ith_path_info_ptr = (OmsT_Path_Info*) op_prg_mem_alloc (sizeof (OmsT_Path_Info));
		ith_path_info_ptr->object_id = OPC_OBJID_INVALID; /* The paths from the files 	*/
														  /* have no object IDs			*/ 

		/* Decompose the string into individual components		*/
		path_attrs_lptr = op_prg_str_decomp (ith_path_spec_str, ",");
		
		/* Each of these components have a keyword:value or a 	*/
		/* nodename:out_intf format.							*/
		num_path_attrs = op_prg_list_size (path_attrs_lptr);
		path_attrs_ptr = (MplsT_Path_Attrs*) op_prg_mem_alloc (sizeof (MplsT_Path_Attrs));
		ith_path_info_ptr->path_attrs = path_attrs_ptr;

		/* Initialize the LSP type	*/
		path_attrs_ptr->lsp_type = MplsC_Lsp_Type_Unspec; 

		for (index_j = 0; index_j < num_path_attrs; index_j++)
			{
			ith_path_attr_props_lptr = op_prg_str_decomp ((char*) op_prg_list_access (
														path_attrs_lptr, index_j), ":");
			
			/* Find the number of components in the attr:value(s) specification		*/
			num_elements = op_prg_list_size (ith_path_attr_props_lptr);
			keyword_str	 = 	(char*) op_prg_list_access (ith_path_attr_props_lptr, 0);
			
			/* check if the first component is a keyword. 		*/
			/* If not it is a node name							*/
			if (strcmp ("Start", keyword_str) == 0)
				{
				path_attrs_ptr->start_time = atof ((const char*)op_prg_list_access (ith_path_attr_props_lptr, 1));
				continue;
				}
			else if (strcmp ("End", keyword_str) == 0)
				{
				path_attrs_ptr->end_time = atof ((const char*)op_prg_list_access (ith_path_attr_props_lptr, 1));
				continue;
				}
			else if (strcmp ("BW", keyword_str) == 0)
				{
				if (path_attrs_ptr->constraint_info_ptr == OPC_NIL)
					{
					/* Create the constraint info 				*/
					path_attrs_ptr->constraint_info_ptr = (MplsT_Constraint_Info*) \
													op_prg_mem_alloc (sizeof(MplsT_Constraint_Info));
					}

				/* The keyword is bandwidth. Store the value	*/
				path_attrs_ptr->constraint_info_ptr->bandwidth = atof ((const char*)op_prg_list_access (ith_path_attr_props_lptr, 1));
				continue;
				}
			else if (strcmp ("Delay", keyword_str) == 0)
				{
				if (path_attrs_ptr->constraint_info_ptr == OPC_NIL)
					{
					/* Create the constraint info 				*/
					path_attrs_ptr->constraint_info_ptr = (MplsT_Constraint_Info*) \
													op_prg_mem_alloc (sizeof(MplsT_Constraint_Info));
					}
				
				/* The keyword is delay. Store the value	*/
				path_attrs_ptr->constraint_info_ptr->delay = atof ((const char*)op_prg_list_access (ith_path_attr_props_lptr, 1));
				continue;
				}
			else if (strcmp ("Hop", keyword_str) == 0)
				{
				if (path_attrs_ptr->constraint_info_ptr == OPC_NIL)
					{
					/* Create the constraint info 				*/
					path_attrs_ptr->constraint_info_ptr = (MplsT_Constraint_Info*) \
													op_prg_mem_alloc (sizeof(MplsT_Constraint_Info));
					}

				/* Keyword is Hop (maximum hop count). */
				path_attrs_ptr->constraint_info_ptr->max_hop_count = 
												atof ((const char*)op_prg_list_access (ith_path_attr_props_lptr, 1));
				continue;
				}
			else if (strcmp ("Retry", keyword_str) == 0)
				{
				path_attrs_ptr->retry_timer = atof ((const char*)op_prg_list_access (ith_path_attr_props_lptr, 1));
				continue;
				}
			else if (strcmp ("Max_attempts", keyword_str) == 0)
				{
				path_attrs_ptr->max_attempts = atof ((const char*)op_prg_list_access (ith_path_attr_props_lptr, 1));
				continue;
				}
			else if (strcmp ("Color", keyword_str) == 0)
				{
				/* Ignore */
				continue;
				}
			else if (strcmp ("Dynamic", keyword_str) == 0)
				{
				path_attrs_ptr->lsp_type = MplsC_Lsp_Type_Dyn_Elsp;
				path_name_temp_str = (char*) op_prg_list_access (ith_path_attr_props_lptr, 1);
				/* Check if there already exists a path with the same name in the path table */
				existing_path_info_ptr = (OmsT_Path_Info*) prg_string_hash_table_item_get (path_table_handle->path_table,
																		path_name_temp_str);

				if (existing_path_info_ptr != OPC_NIL)
					{
					/* There exists a path with the given name. Abort this LSP Specification */
					op_prg_mem_free (ith_path_info_ptr);
					
					/* Re-initialize the path information to OPC_NIL						*/
					ith_path_info_ptr = OPC_NIL;
					break;
					}

				ith_path_info_ptr->name = (char*) op_prg_mem_alloc (sizeof (char)*strlen (path_name_temp_str)+1);
				strcpy (ith_path_info_ptr->name, path_name_temp_str);
				continue;
				}
			else if (strcmp ("Static", keyword_str) == 0)
				{
				path_attrs_ptr->lsp_type = MplsC_Lsp_Type_Elsp;
				path_name_temp_str = (char*) op_prg_list_access (ith_path_attr_props_lptr, 1);	
				/* Check if there already exists a path with the same name in the path table */
				existing_path_info_ptr = (OmsT_Path_Info*) prg_string_hash_table_item_get (path_table_handle->path_table,
																		path_name_temp_str);

				if (existing_path_info_ptr != OPC_NIL)
					{
					/* There exists a path with the given name. Abort this LSP Specification */
					op_prg_mem_free (ith_path_info_ptr);
					
					/* Re-initialize the path information to OPC_NIL						*/
					ith_path_info_ptr = OPC_NIL;
					break;
					}

				ith_path_info_ptr->name = (char*) op_prg_mem_alloc (sizeof (char)*strlen (path_name_temp_str)+1);
				strcpy (ith_path_info_ptr->name, path_name_temp_str);
				continue;
				}
			else
				{
				/* This would be hop specification 	*/
				/* Check that the LSP Type has been specified. If not abort parsing 		*/
				if (path_attrs_ptr->lsp_type == MplsC_Lsp_Type_Unspec)
					{
					op_prg_mem_free (path_attrs_ptr);
					break; /* Break out of parsing this LSP spec and move on to the next one */
					}

				/* The first component is the node name and the second 	is the out interface */
				/* Create a hop information data structure				*/
				hop_info_ptr = (MplsT_Static_Hop_Info*) op_prg_mem_alloc 
															(sizeof (MplsT_Static_Hop_Info));
				hop_name = (char*) op_prg_list_access (ith_path_attr_props_lptr, 0);

				/* Store the hop information data 		*/
				hop_info_ptr->node_name = (char*) op_prg_mem_alloc ((strlen (hop_name)+1)*sizeof (char));
				strcpy (hop_info_ptr->node_name, hop_name);

				switch (path_attrs_ptr->lsp_type)
					{
					case MplsC_Lsp_Type_Elsp:
						{
						if (num_elements >= 2)
							{
							hop_info_ptr->intf_out = atoi((char*) 
													op_prg_list_access (ith_path_attr_props_lptr, 1));
							}

						if (num_elements >= 3)
							{
							hop_info_ptr->label_out = atoi((char*) 
													op_prg_list_access (ith_path_attr_props_lptr, 2));
							}

						if (num_elements >= 4)
							{
							hop_info_ptr->intf_in = atoi((char*) 
													op_prg_list_access (ith_path_attr_props_lptr, 3));
							}

						if (num_elements >= 5)
							{
							hop_info_ptr->label_in = atoi((char*) 
													op_prg_list_access (ith_path_attr_props_lptr, 4));
							}
						}

					case MplsC_Lsp_Type_Dyn_Elsp:
						{
						if (num_elements >= 2)
							{
							/* The next entry will say if the interface is strict of loose	*/
							hop_type_str = (char*) op_prg_list_access (ith_path_attr_props_lptr, 1);
							if (strcmp (hop_type_str, "L") == 0)
								{
								/* This is Loosely defined specification 					*/
								hop_info_ptr->hop_type = 0; /* MPLSC_Node_Specification_Loose */
								}
							else
								{
								/* There can be nothing other than a strict hop				*/
								hop_info_ptr->hop_type = 1; /* MPLSC_Node_Specification_Strict */
								}
							}

						break;
						}
					default:
						{
						break;
						}

					}/* End of switch statement */

				/* Insert this hop information into the list */
				if (ith_path_info_ptr->path_details_lptr == OPC_NIL)
					ith_path_info_ptr->path_details_lptr = op_prg_list_create ();
				
				op_prg_list_insert (ith_path_info_ptr->path_details_lptr, 
									hop_info_ptr, OPC_LISTPOS_TAIL);
				}
			}

		/* If the path creation was successful insert it into the path table	*/
		if(ith_path_info_ptr != OPC_NIL)
			{
			/* Insert this path into the table of LSPs			*/
			prg_string_hash_table_item_insert (path_table_handle->path_table, ith_path_info_ptr->name,
						(void*)ith_path_info_ptr, (void**)&temp_path_info_ptr); 

			/* Also insert the path information into node table	*/
			num_nodes_in_path = op_prg_list_size (ith_path_info_ptr->path_details_lptr);
			for (index_k = 0; index_k < num_nodes_in_path; index_k++)
				{
				kth_hop_info_ptr = (MplsT_Static_Hop_Info*) op_prg_list_access (ith_path_info_ptr->path_details_lptr, index_k);
				node_lsp_lptr =  (List*) prg_string_hash_table_item_get (path_table_handle->node_table, 
																kth_hop_info_ptr->node_name);

				if (node_lsp_lptr == OPC_NIL)
					{
					/* Create a new list and insert that into the hash table */
					node_lsp_lptr = op_prg_list_create ();
					prg_string_hash_table_item_insert (path_table_handle->node_table, 
							kth_hop_info_ptr->node_name, (void*) node_lsp_lptr, 
							(void**) &temp_lsp_lptr);
					}

				/* Insert the path info into the list of LSPs that this node supports */
				op_prg_list_insert (node_lsp_lptr, ith_path_info_ptr, OPC_LISTPOS_TAIL);
				}
			}
		
		/* Continue with the next path specification					*/
		}

	FOUT;
	}

static MplsT_Constraint_Info*
mpls_path_support_lsp_constraint_info_get (Objid path_objid, Objid ingress_node_id)	
	{
	MplsT_Constraint_Info*			constraint_info_ptr		= OPC_NIL;
	Objid							te_comp_objid, te_row_objid;
	Objid							rc_string_objid;
	Objid							rc_string_row_objid;
	Objid							min_bw_objid;
	Objid							first_min_bw_row_objid;
	char							rc_string_a [2560];
	char							rc_string_b [2560];
	int 							string_a_bits;
	int 							string_b_bits;
	double							delay = 0.0;
	int								type;
	
	FIN (mpls_path_support_lsp_constraint_info_get ());

	/* Get comp attribute for TE parameters 								*/
	op_ima_obj_attr_get (path_objid, "TE Parameters", &te_comp_objid);
	te_row_objid = op_topo_child (te_comp_objid, OPC_OBJTYPE_GENERIC, 0);
	
	/* Get bandwidth, delay and hop count required for this lsp 			*/
	constraint_info_ptr = (MplsT_Constraint_Info*) op_prg_mem_alloc (sizeof (MplsT_Constraint_Info));
	op_ima_obj_attr_get_objid (te_row_objid, "Min Bandwidth", &min_bw_objid);
	if (op_topo_child_count (min_bw_objid, OPC_OBJTYPE_GENERIC) > 0)
		{
		first_min_bw_row_objid = op_topo_child (min_bw_objid, OPC_OBJTYPE_GENERIC, 0);
		op_ima_obj_attr_get_dbl (first_min_bw_row_objid, "Bandwidth", &constraint_info_ptr->bandwidth);
		}
	else
		constraint_info_ptr->bandwidth = 0.0;
	
	op_ima_obj_attr_get (te_row_objid, "Max Delay", &delay);
	op_ima_obj_attr_get (te_row_objid, "Hop Limit", &constraint_info_ptr->max_hop_count);

	/* Store the delay as seconds. Divide the read in delay by 1000 as it	*/
    /* is configured as milliseconds										*/	
	constraint_info_ptr->delay = delay/1000;
	
	/* Initialize the Include and Exclude Resource Class constraints		*/
	constraint_info_ptr->include_rc_bit_stream = constraint_info_ptr->include_rc_bit_stream & 0;
	constraint_info_ptr->exclude_rc_bit_stream = constraint_info_ptr->exclude_rc_bit_stream & 0;
	
	/* Get Object ID of Resource Class Strings configurations				*/
	op_ima_obj_attr_get (te_row_objid, "Resource Class Strings", &rc_string_objid);
	rc_string_row_objid = op_topo_child (rc_string_objid, OPC_OBJTYPE_GENERIC, 0);
	
	/* Get the Resource Class String A specified							*/
	op_ima_obj_attr_get (rc_string_row_objid, "Resource Class String A", rc_string_a);
	
	/* Get the Resource Class String B specified							*/
	op_ima_obj_attr_get (rc_string_row_objid, "Resource Class String B", rc_string_b);

	op_ima_obj_attr_get_int32 (rc_string_row_objid, "Resource Class Type", &type);
	
	/* Initialize the temp bit streams										*/
	string_a_bits = 0;
	string_b_bits = 0;
		
	/* Check if the RC String A is valid then parse it						*/
	if ((strcmp (rc_string_a, "None") != 0) 		&&
		(strcmp (rc_string_a, "Unassigned") != 0) 	&&
		(strcmp (rc_string_a, "0x0") != 0)			&&
		(strcmp (rc_string_a, "0X0") != 0))
		{
		/* Now store the bit strings for this LSP. Consider String A as 	*/
		/* Include List and String B as Exclude list.						*/
		string_a_bits = mpls_support_resource_class_bit_string_get (rc_string_a, ingress_node_id);
		}
	
	/* Check if the RC String B is valid then parse it						*/
	if ((strcmp (rc_string_b, "None") != 0) 		&&
		(strcmp (rc_string_b, "Unassigned") != 0) 	&&
		(strcmp (rc_string_b, "0x0") != 0)			&&
		(strcmp (rc_string_b, "0X0") != 0))
		{
		/* Now store the bit strings for this LSP. Consider String A as 	*/
		/* Include List and String B as Exclude list.						*/
		string_b_bits = mpls_support_resource_class_bit_string_get (rc_string_b, ingress_node_id);
		}

	if (RESOURCE_CLASS_TYPE_AFFINITY_MASK == type)
		{
		/* If this is an affinity mask, the exclude bits can be obtained by XORing	*/
		/* the include bits with the affinity mask.									*/
		string_b_bits = string_b_bits ^ string_a_bits;

		/* In the case of affinity mask, we are interested in matching all include and exclude bits.	*/
		constraint_info_ptr->include_all = OPC_TRUE;
		}
	else if (RESOURCE_CLASS_TYPE_INCLUDE_ANY == type)
		{
		/* String A is already include and string B is already exclude. No more bit magic required. */
		constraint_info_ptr->include_all = OPC_FALSE;
		}
	else if (RESOURCE_CLASS_TYPE_INCLUDE_ALL == type)
		{
		/* String A is already include and string B is already exclude. No more bit magic required. */
		constraint_info_ptr->include_all = OPC_TRUE;
		}
	else
		{
		/* Resource class type is exclude all. There should be no colors on the links.	*/
		string_b_bits = 0xFFFFFFFF;
		}
		
	/* String A is the include bits. String B has been normalized to the exclude bits.	*/
	constraint_info_ptr->include_rc_bit_stream |= string_a_bits;
	constraint_info_ptr->exclude_rc_bit_stream |= string_b_bits;

	FRET (constraint_info_ptr);
	}
	
static void
mpls_path_support_lsp_routes_info_set (Objid path_objid, MplsT_Path_Info* path_info_ptr, Objid ingress_node_id)
	{
	int								index_i;
	char							ith_route_name [OMSC_HNAME_MAX_LEN];
	Objid							current_row_objid;
	int								route_type;
	int 							num_paths = 0;
	Objid							path_cattr_objid;
	MplsT_Route_Info*				ith_route_info_ptr 		= OPC_NIL;

	
	FIN (mpls_path_support_lsp_routes_info_set ());
	
	/* Get obj handle of path details compound attribute   					*/
	op_ima_obj_attr_get (path_objid, "Configured Paths", &path_cattr_objid);
	
	/* Find the number of rows in the path details 							*/
	num_paths = op_topo_child_count (path_cattr_objid, OPC_OBJTYPE_GENERIC);
	
	if (num_paths == 0)
		{
		/* Assume dynamic LSP. Set defaults for some of the route properties (eg: name, type, priority */
		
		/* Allocate memory to store route information */
		ith_route_info_ptr = (MplsT_Route_Info*) op_prg_mem_alloc (sizeof (MplsT_Route_Info));
		
		/* Provide a default name */
		ith_route_info_ptr->route_name = (char*) op_prg_mem_alloc ((sizeof (char) * strlen ("Dynamic LSP")) + 1);
		strcpy (ith_route_info_ptr->route_name, "Dynamic LSP");
		
		/* Set priority */
		ith_route_info_ptr->priority = 0;
		
		/* Set route type */
		ith_route_info_ptr->route_type = MplsC_Route_Dynamic;
		
		/* Call path details function to obtain destination node information */
		mpls_path_support_path_details_get (path_objid, ith_route_info_ptr, path_info_ptr);
		
		FOUT;
		}
		
	/* Loop through the number of routes configured for this LSP			*/
	for (index_i = 0; index_i < num_paths; index_i++)
		{
		/* Create an path information data structure						*/
		ith_route_info_ptr = (MplsT_Route_Info*) op_prg_mem_alloc (sizeof (MplsT_Route_Info));

		/* Get the objid of the current row									*/
		current_row_objid = op_topo_child (path_cattr_objid, OPC_OBJTYPE_GENERIC, index_i);

		/* Get route name 													*/
		op_ima_obj_attr_get (current_row_objid, "Name", ith_route_name);	  	
		ith_route_info_ptr->route_name = (char*) op_prg_mem_alloc (sizeof (char)* (strlen (ith_route_name)+1));
	   	strcpy (ith_route_info_ptr->route_name, ith_route_name);			

		/* Get route priority 												*/
		op_ima_obj_attr_get (current_row_objid, "Priority", &ith_route_info_ptr->priority);
		
		/* Get specification type 											*/
		op_ima_obj_attr_get (current_row_objid, "Type", &route_type);
		ith_route_info_ptr->route_type = (MplsT_Route_Type) route_type;
		
		/* Check if the path configured is Dynamic or Explicit				*/
		if (ith_route_info_ptr->route_type == MplsC_Route_Explicit)
			{
			/* This is an explicit route									*/
			/* Now check on the Ingress node and get all the hops for		*/
			/* the route selected											*/
			mpls_path_support_explicit_route_from_ingress_get (ingress_node_id, ith_route_info_ptr, ith_route_name);
			}
		
		/* call path details function to obtain destination node information	*/
		mpls_path_support_path_details_get (path_objid, ith_route_info_ptr, path_info_ptr);
		}
		
	FOUT;
	}

static void
mpls_path_support_path_details_get (Objid path_objid, MplsT_Route_Info* ith_route_info_ptr, MplsT_Path_Info* path_info_ptr)
	{
	Objid 		egress_node_id;
	Boolean		dest_node_included 		= OPC_FALSE;
	int			list_size 				= 0;	
	char		ith_node_name [256];
	
	MplsT_Hop_Info*	ith_hop_info_ptr	= OPC_NIL;
	
	FIN (mpls_path_support_path_details_get (<args>));
	
	/* Initailize the flags												*/
	dest_node_included = OPC_FALSE;

	/* Get object ID of the Egress of this LSP						*/
	egress_node_id = op_topo_assoc (path_objid, OPC_TOPO_ASSOC_IN, OPC_OBJMTYPE_ALL, 0);	
		
	/* Get Destination node name										*/
	op_ima_obj_attr_get (path_objid, "Address - Destination", ith_node_name);
	
	if (strcmp (ith_node_name, "Auto Assigned") == 0)
		{
		/* Dest name is not assigned it is set to "Auto Assigned"		*/
		/* Therefore get the dest node name from topo assoc				*/
			
		/* Get egress Node name 										*/
		oms_tan_hname_get (egress_node_id, ith_node_name);
		}
			
	/* If route exist then we need to check if the dest node is			*/
	/* already there in the route list									*/
	if (ith_route_info_ptr->path_details_lptr != OPC_NIL)
		{
		/* Get the size of the path list								*/
		list_size = op_prg_list_size (ith_route_info_ptr->path_details_lptr);
			
		/* get the last hop in the path details							*/
		ith_hop_info_ptr = (MplsT_Hop_Info*) 
			op_prg_list_access (ith_route_info_ptr->path_details_lptr, (list_size - 1));
			
		/* Check if this last hop in the list matches the dest node		*/	
		if ((ith_hop_info_ptr->node_name != OPC_NIL) &&
			(strcmp (ith_hop_info_ptr->node_name, ith_node_name) == 0))
			{
			/* Destination node is already there in the list so set		*/
			/* the flag to true											*/
			dest_node_included = OPC_TRUE;
			}
		}
		
	/* If destination node is not there in the path details and if the 	*/
	/* Dest node name is not set to "Auto assigned" then set 			*/
	/* the destination node name										*/
	if ((dest_node_included == OPC_FALSE) &&
		(strcmp (ith_node_name, "Auto Assigned") != 0))
		{
		/* Create an hop information data structure							*/
		ith_hop_info_ptr = (MplsT_Hop_Info*) op_prg_mem_alloc (sizeof (MplsT_Hop_Info));
			
		/* Allocate the memory for Node name and copy the name				*/	
		ith_hop_info_ptr->node_name = (char*) op_prg_mem_alloc (sizeof (char)* (strlen (ith_node_name) + 1));
		strcpy (ith_hop_info_ptr->node_name, ith_node_name);			
		
		/* Check if an IP address is configured instead of node name		*/		
		if (ip_address_string_test (ith_node_name) == OPC_TRUE)
			{
			/* Convert the addr string to IP internal representation. 		*/		
			ith_hop_info_ptr->hop_ip_address = ip_address_create (ith_node_name);
			}
		else
			{
			/* For now store invalid IP address and MPLS will				*/
			/* store the right IP address once invoked						*/
			ith_hop_info_ptr->hop_ip_address = ip_address_create ("0.0.0.0");
			}
								
		/* Node specification is loose 										*/
		ith_hop_info_ptr->hop_type = 1;	
			
		/* Link name is not going tobe used in LSP establishment			*/
		ith_hop_info_ptr->link_name = OPC_NIL;		
			
		/* If route list does not exist then create it						*/
		if (ith_route_info_ptr->path_details_lptr == OPC_NIL)
			ith_route_info_ptr->path_details_lptr = op_prg_list_create ();
				
		/* Insert parsed Explicit Rte pointer into the lsp structure		*/
		op_prg_list_insert (ith_route_info_ptr->path_details_lptr, ith_hop_info_ptr, OPC_LISTPOS_TAIL);
			
		/* Destination node is added now to the list so set the flag to true*/
		dest_node_included = OPC_TRUE;
		}
		
	/* Check if we still do not have a Path for the LSP, then 			*/
	/* log a message													*/
	if ((ith_route_info_ptr->path_details_lptr == OPC_NIL) ||
		(op_prg_list_size (ith_route_info_ptr->path_details_lptr) <= 0) ||
		(dest_node_included == OPC_FALSE))
		{
		/* We could not find a valid route for path ame configured on	*/
		/* this LSP. Thus use Egress node for this LSP as onle one and	*/
		/* final hop													*/
		
		/* Write a sim log notifying the LSP details are not correct so	*/
		/* LSP will be traversing from Ingress to Egress without any	*/
		/* strict hops													*/
		mpls_notify_lsp_path_configured_not_found (path_info_ptr->name);
			
		/* Create an hop information data structure						*/
		ith_hop_info_ptr = (MplsT_Hop_Info*) op_prg_mem_alloc (sizeof (MplsT_Hop_Info));
		
		/* Get egress Node name 										*/
		oms_tan_hname_get (egress_node_id, ith_node_name);	  	
	
		/* Allocate the memory for Node name and copy the name			*/	
		ith_hop_info_ptr->node_name = (char*) op_prg_mem_alloc (sizeof (char) * (strlen (ith_node_name) + 1));
		strcpy (ith_hop_info_ptr->node_name, ith_node_name);			
			
		/* For now store invalid IP address and MPLS will				*/
		/* store the right IP address once invoked						*/
		ith_hop_info_ptr->hop_ip_address = ip_address_create ("0.0.0.0");
				
		/* Node specification is loose 									*/
		ith_hop_info_ptr->hop_type = 1;	
					
		/* Link name is not going to be used in LSP establishment		*/
		ith_hop_info_ptr->link_name = OPC_NIL;		
							
		/* If route list does not exist then create it					*/
		if (ith_route_info_ptr->path_details_lptr == OPC_NIL)
			ith_route_info_ptr->path_details_lptr = op_prg_list_create ();
	
		/* Insert hop into the explicit route object	*/
		op_prg_list_insert (ith_route_info_ptr->path_details_lptr, ith_hop_info_ptr, OPC_LISTPOS_TAIL);
			
		/* Destination node is added now to the list so set the flag to true*/
		dest_node_included = OPC_TRUE;
		}
		
	/* If route list does not exist then create it						*/
	if (path_info_ptr->routes_lptr == OPC_NIL)
		path_info_ptr->routes_lptr = op_prg_list_create ();
		
	/* Insert Route pointer into the lsp structure 						*/
	op_prg_list_insert_sorted (path_info_ptr->routes_lptr, ith_route_info_ptr, 
		mpls_path_support_route_info_compare_proc);
	
		
	FOUT;
	}

MPLS_EXPORT void
mpls_path_support_inform_lsp_change_to_igp (MplsT_Path_Info * lsp_info_ptr, int lsp_status, 
	IpT_Rte_Module_Data* iprmd_ptr)
	{
	MplsT_Path_Attrs * 				lsp_attrs_ptr = OPC_NIL;
	Objid 							egress_node_id;
	Objid 							ingress_node_id;
	Objid 							path_objid;
	MplsT_Support_IGP_Callback_Proc	inform_igp_proc;
	
	/* This function is called whenever there is a change		*/
	/* in state of the LSP. This function then call the IGP		*/
	/* process to inform IGP about change in the LSP status.	*/	
	FIN (mpls_path_support_inform_lsp_change_to_igp ());
	
	/* Get the attributes related to this LSPs					*/		
	lsp_attrs_ptr 	= (MplsT_Path_Attrs*) lsp_info_ptr->path_attrs;
	path_objid		= lsp_info_ptr->object_id;
	
	/* Check the validity of the LSP Attributes pointer			*/
	if (lsp_attrs_ptr != OPC_NIL)
		{
		/* Set the LSP Active field	according to the new status	*/
		if (lsp_status == MPLSC_LSP_ENABLED)
			lsp_attrs_ptr->lsp_active = OPC_TRUE;
		else
			lsp_attrs_ptr->lsp_active = OPC_FALSE;
		
		if ((lsp_attrs_ptr->source_address == IPC_ADDR_INVALID) ||
			(lsp_attrs_ptr->dest_address == IPC_ADDR_INVALID))
			{
			/* Get object ID of the Ingress of this LSP								*/
			ingress_node_id = op_topo_assoc (path_objid, 
				OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_ALL, 0);	
	
			/* Get the Source address for this LSP i.e. address of the ingress LER	*/		
			lsp_attrs_ptr->source_address = ip_support_address_from_node_id_get (ingress_node_id);
						
			/* Get the node ID of the last node associated with thgis LSP. i.e. 	*/
			/* the Egress LER														*/
			egress_node_id = op_topo_assoc (path_objid, 
				OPC_TOPO_ASSOC_IN, OPC_OBJMTYPE_ALL, 0);
			
			/* Get the Dest address for this LSP i.e. address of the egress LER		*/		
			lsp_attrs_ptr->dest_address = ip_support_address_from_node_id_get (egress_node_id);
			}
	
		/* Call a function to store this LSP information into the List of 			*/
		/* IGP_Shortcuts in IP Module data											*/
		mpls_path_support_igp_shortcut_info_in_module_data_set (lsp_attrs_ptr, iprmd_ptr);
		
		/* Get the Call Back proc from IP Module data ptr							*/
		inform_igp_proc = iprmd_ptr->mpls_info_ptr->igp_callback_proc; 
		
		if (inform_igp_proc != OPC_NIL)
			{
			/* Call the IGP Proc to inform about LSP Status change					*/
			inform_igp_proc ((void*) iprmd_ptr);
			}
		}
	
	FOUT;
	}

MPLS_EXPORT void
mpls_path_support_igp_shortcut_info_in_module_data_set (MplsT_Path_Attrs * lsp_attrs_ptr, 
	IpT_Rte_Module_Data* iprmd_ptr)
	{
	int					list_index 	= 0;
	int					list_size	= 0;
	MplsT_Path_Attrs * 	temp_lsp_attrs_ptr = OPC_NIL;
	
	/* This function inserts the LSP into list of IGP Shortcuts		*/
	/* available to IP Module Data. If the LSP already exist in		*/
	/* the list then no change is made to the list					*/
	FIN (mpls_path_support_igp_shortcut_info_in_module_data_set ());
	
	/* Check if MPLS Info in the IP Module Data exist				*/
	if (iprmd_ptr->mpls_info_ptr == OPC_NIL)
		{
		/* MPLS Info does not exist in IP module data so create it	*/	
		iprmd_ptr->mpls_info_ptr = mpls_support_mpls_info_create ();
		}
	
	/* If List of IGP Shorcuts do not exist in MPLS info of			*/
	/* IP Module Data then creat it									*/
	if (iprmd_ptr->mpls_info_ptr->igp_shortcut_lsps_lptr == OPC_NIL)
		iprmd_ptr->mpls_info_ptr->igp_shortcut_lsps_lptr = op_prg_list_create ();
	
	/* Get the size of the IGP Shortcuts list						*/
	list_size = op_prg_list_size (iprmd_ptr->mpls_info_ptr->igp_shortcut_lsps_lptr);
	
	/* Go throut the IGP shortcuts list and see if this LSP is		*/
	/* already there. If its already there then we do not need		*/
	/* to do anything as IP Module Data already has info and		*/
	/* handle to this LSP											*/
	for (list_index = 0; list_index < list_size; list_index++)
		{
		/* Get the Next LSp Attribuites from the List				*/			
		temp_lsp_attrs_ptr = (MplsT_Path_Attrs*) op_prg_list_access (
			iprmd_ptr->mpls_info_ptr->igp_shortcut_lsps_lptr, list_index);
		
		/* Check if there is match for LSP name in the list. 		*/
		/* If yes then exit the function							*/
		if ((temp_lsp_attrs_ptr->lsp_name != OPC_NIL) &&
			(lsp_attrs_ptr->lsp_name != OPC_NIL) &&
			(strcmp (temp_lsp_attrs_ptr->lsp_name, lsp_attrs_ptr->lsp_name) == 0))
			FOUT;		
		}
	
	/* If we reach here then this means that the LSP is not there	*/
	/* in the list of IGP Shortcuts. Insert this LSp into the list	*/
	/* of IGP Short cuts											*/
	op_prg_list_insert (iprmd_ptr->mpls_info_ptr->igp_shortcut_lsps_lptr, 
		lsp_attrs_ptr, OPC_LISTPOS_TAIL);
		
	FOUT;
	}

/** Following set of functions are declared in mpls_igp.h.	**/
/** These functions are used for interfacing with IGPs.		**/

void
mpls_lsp_status_change_inform_proc_register (void* ip_mod_ptr, 
	MplsT_Support_IGP_Callback_Proc	inform_igp_proc)
	{
	IpT_Rte_Module_Data *iprmd_ptr = OPC_NIL;
	
	/** Function used by IGP to register call-back	**/
	/** This call-back will be invoked by MPLS to	**/
	/** inform IGP about a LSP status change. Status**/
	/** change is both LSP connect and release.		**/
	FIN (mpls_lsp_status_change_inform_proc_register (<args>));
	
	iprmd_ptr = (IpT_Rte_Module_Data *) ip_mod_ptr;
	iprmd_ptr->mpls_info_ptr->igp_callback_proc = inform_igp_proc;
	
	
	FOUT;
	}
	
Boolean
mpls_path_list_for_lsps_exists (void)
	{
	List*	path_list_ptr = OPC_NIL;
	
	/** This function is called by IGP (OSPF/IS-IS). Is	**/
	/** a cover function to obscure MPLS dependencies.	**/
	/** It is prototyped in mpls_igp_interfaces.h.		**/
	
	/** Path list contains all LSP details used for LSP	**/
	/** setup. A non-zero path list means that LSPs 	**/
	/** may exist in the network.						**/
	FIN (mpls_path_list_for_lsps_exists (void));

	/* IGPs are interested in dynamic LSPs only */
	if (!Mpls_Path_Support_Lsp_Type_Exists (MplsC_Lsp_Type_Dynamic))
		{
		FRET (OPC_FALSE);
		}
	
	path_list_ptr = Mpls_Path_Support_Path_List_Get ();
	
	if (op_prg_list_size (path_list_ptr) == 0)
		{
		FRET (OPC_FALSE);
		}
	else
		{
		FRET (OPC_TRUE);
		}
	}


Compcode
mpls_lsp_exists (void *ip_mod_ptr)
	{
	List*	lsp_lptr = OPC_NIL;
	IpT_Rte_Module_Data *iprmd_ptr = OPC_NIL;
	
	/** Check if there are any LSPs established from this node.	**/	
	FIN (mpls_lsp_exists (iprmd_ptr));
	
	iprmd_ptr = (IpT_Rte_Module_Data *) ip_mod_ptr;
	
	if (iprmd_ptr->mpls_info_ptr == OPC_NIL)
		{
		FRET (OPC_COMPCODE_FAILURE);
		}
	
	lsp_lptr = iprmd_ptr->mpls_info_ptr->igp_shortcut_lsps_lptr;
	
	if (lsp_lptr == OPC_NIL)
		{
		FRET (OPC_COMPCODE_FAILURE);
		}
	
	/* Get the size of the IGP Shortcuts list */
	if (op_prg_list_size (lsp_lptr) == 0)
		{
		FRET (OPC_COMPCODE_FAILURE);
		}
	
	FRET (OPC_COMPCODE_SUCCESS);
	}
	
Compcode
mpls_lsp_details_get (void* ip_mod_ptr, IpT_Address src_node_address,
	IpT_Address *dest_addr_ptr, char** lsp_name_pstr, int *lsp_metric_p, 
	int* lsp_metric_type_p, int *next_lsp_index_p)
	{	
	int					ith_lsp, lsp_list_size;
	MplsT_Path_Attrs	*lsp_attrs_ptr = OPC_NIL;
	IpT_Rte_Module_Data *iprmd_ptr = OPC_NIL;
	List*				lsp_lptr;
	
	/* This function will be called iteratively with an INDEX. Search	*/
	/* is performed from the INDEX until end of the list. Search for	*/
	/* LSPs with matching source address. Should return failure code if	*/
	/* all LSPs have exhausted.											*/
	FIN (mpls_lsp_details_get (<args>));
	
	/* Check if there are any LSPs out of this node */
	if (mpls_lsp_exists (ip_mod_ptr) == OPC_COMPCODE_FAILURE)
		{
		FRET (OPC_COMPCODE_FAILURE);	
		}
	
	iprmd_ptr = (IpT_Rte_Module_Data *) ip_mod_ptr;
	
	lsp_lptr = iprmd_ptr->mpls_info_ptr->igp_shortcut_lsps_lptr;

	/* Get the size of the LSP list */
	lsp_list_size = op_prg_list_size (lsp_lptr);

	for (ith_lsp = *next_lsp_index_p; ith_lsp < lsp_list_size; ith_lsp ++)
		{
		/* Get the Next LSp Attribuites from the List				*/			
		lsp_attrs_ptr = (MplsT_Path_Attrs*) op_prg_list_access (lsp_lptr, ith_lsp);
		
		if (lsp_attrs_ptr->igp_shortcuts && lsp_attrs_ptr->lsp_active &&
			ip_address_equal (lsp_attrs_ptr->source_address, src_node_address))
			{
			/* There is a LSP out of the node performing this search */
			/* Obtain the LSP details and return the same.		     */
			
			if (dest_addr_ptr != OPC_NIL)
				*dest_addr_ptr = ip_address_copy (lsp_attrs_ptr->dest_address);
			
			if (lsp_name_pstr != OPC_NIL)
				*lsp_name_pstr =  lsp_attrs_ptr->lsp_name;
			
			if (lsp_metric_p != OPC_NIL)
				*lsp_metric_p = (int) lsp_attrs_ptr->lsp_metric_value;
			
			if (lsp_metric_type_p != OPC_NIL)
				*lsp_metric_type_p = (int) lsp_attrs_ptr->lsp_metric_type;
			
			*next_lsp_index_p = ith_lsp;
			
			break;
			}
		}
	
	/* No matches in the list */
	if (ith_lsp == lsp_list_size)
		{
		*next_lsp_index_p = -1;

		FRET (OPC_COMPCODE_FAILURE);
		}
		
	FRET (OPC_COMPCODE_SUCCESS);
	}
	
MPLS_EXPORT void
mpls_path_support_ip_address_for_hop_set (List* dynamic_lsps_lptr, Objid node_id)
	{
	int							index 				= 0;
	int							index_k				= 0;
	int							list_size 			= 0;
	MplsT_LSP_Detail*			lsp_detail_ptr 		= OPC_NIL;
	MplsT_Path_Info*			lsp_info_ptr 		= OPC_NIL;
	MplsT_Hop_Info*				kth_hop_info_ptr 	= OPC_NIL;
	IpT_Address					zero_ip_address;
	Objid 						hop_objid;
	Objid						subnet_id;
	char						hop_name [OMSC_HNAME_MAX_LEN];
	MplsT_Lsp_State_Info*		lsp_state_info_ptr	= OPC_NIL;
	MplsT_LDP_TLV_ER_Hop*		kth_er_tlv_hop_ptr 	= OPC_NIL; 
	int							num_routes			= 0;
	int							route_index			= 0;
	int							num_hops;
	MplsT_Route_Info*			ith_route_ptr		= OPC_NIL;
	MplsT_LDP_TLV_ER*			ith_er_tlv_ptr		= OPC_NIL;
		
	/* This proc will set IP addresses in the hop details for all the LSPs	*/
	/* Path details, Src address and Dest address for an LSP can be either 	*/
	/* configured as IP address or as node names. In any case we need to 	*/
	/* store both IP address and node names. So check the hops in path 		*/
	/* details and lsp_state_infos (for LDP) and if node name is configured	*/
	/* then get the corresponding IP address and store it. Else, if			*/
	/* IP address is configured then get the corresponding node name		*/
	/* and store it in the path details/lsp state info						*/	
	FIN (mpls_path_support_ip_address_for_hop_set (List* dynamic_lsps_lptr, Objid node_id));
		
	/* Get the number of Dynamic LSPs originating from this node			*/
	list_size = op_prg_list_size (dynamic_lsps_lptr);
	
	/* Create a 0.0.0.0 IP address from comparison							*/
	zero_ip_address = ip_address_create ("0.0.0.0");
	
	/* Get the calling node's subnet id										*/
	subnet_id		= op_topo_parent (node_id);
	
	/* For all the LSP review the LSp state info and path details and		*/
	/* convert IP addresses and node names									*/
	for (index = 0; index < list_size; index ++)
		{
		/* Get the lsp_details												*/
		lsp_detail_ptr = (MplsT_LSP_Detail*) op_prg_list_access (dynamic_lsps_lptr, index);
		
		/* Lookup LSP info based on the name 								*/
		lsp_info_ptr = mpls_support_lsp_info_get_from_name (lsp_detail_ptr->lsp_name);
	
		/* If this LSP does not have any routes configured then continue	*/
	    /* with the next LSP												*/
		if (lsp_info_ptr->routes_lptr == OPC_NIL)
			continue;
		
		/* Initialize the number of routes to 0 and get the new num_routes	*/
		num_routes = 0;
		num_routes = op_prg_list_size (lsp_info_ptr->routes_lptr);
		
		for (route_index = 0; route_index < num_routes; route_index++)
			{
			ith_route_ptr = (MplsT_Route_Info *) op_prg_list_access (lsp_info_ptr->routes_lptr, route_index);
			
			/* If Path details exist then update the path details				*/
			if (ith_route_ptr->path_details_lptr != OPC_NIL)
				{
				/* Get the hops in this path and update the details				*/
				for (index_k = 0; index_k < op_prg_list_size (ith_route_ptr->path_details_lptr); index_k ++)
					{
					/* Get the kth hop											*/
					kth_hop_info_ptr = (MplsT_Hop_Info*) op_prg_list_access (ith_route_ptr->path_details_lptr, index_k);
				
					/* Check if IP address is equal to 0.0.0.0.					*/
					if (ip_address_equal (kth_hop_info_ptr->hop_ip_address, zero_ip_address))
						{
						/* IP address is 0.0.0.0 this means that node name was	*/
						/* configured and we should get IP address from this	*/
						/* node name and should store it						*/
						
						/* Get the node id from name							*/
						hop_objid = ip_support_node_id_from_name_get (kth_hop_info_ptr->node_name, subnet_id);
						
						/* Get the Loopback IP address for this node			*/
						kth_hop_info_ptr->hop_ip_address = ip_addr_from_node_id (hop_objid);
						}
					else if (ip_address_string_test (kth_hop_info_ptr->node_name) == OPC_TRUE)
						{
						/* The IP address is not 0.0.0.0 but node name is 		*/
						/* configured as an IP address, so change it to a 		*/
						/* heirarchical node name								*/
						
						/* Get the node id from node IP address					*/
						hop_objid = ip_support_node_id_from_ip_address_get (kth_hop_info_ptr->hop_ip_address);
						
						/* Get Node name from ID if id is valid					*/
						if (hop_objid != OPC_OBJID_INVALID)
							oms_tan_hname_get (hop_objid, hop_name);
						
						/* Free the memory for old node name that was			*/
						/* configured as an IP address							*/
						op_prg_mem_free (kth_hop_info_ptr->node_name);
						
						/* allocate the memory for new node name				*/
						kth_hop_info_ptr->node_name = (char*) op_prg_mem_alloc (sizeof (char) * (strlen (hop_name) + 1));
						
						/* Copy the node's heirarchical name					*/
						strcpy (kth_hop_info_ptr->node_name, hop_name);
						}
					} /* End for all hops in route	*/		
				
				} /* End if path details are present	*/		  
			
			} /* End for all routes in LSP	*/
		
		/* Initialize the LSp State info to Nil								*/
		lsp_state_info_ptr	= OPC_NIL;
		
		/* Find LSP state info from LSP name								*/
		lsp_state_info_ptr	= (MplsT_Lsp_State_Info*) Oms_Path_Support_Path_State_Get (
												OmsC_Path_Type_Mpls_Lsp, lsp_detail_ptr->lsp_name);
		
		/* Check for the validity of LSP state info & the stored route list	*/
		if ((lsp_state_info_ptr != OPC_NIL) &&
			(lsp_state_info_ptr->er_tlv_ptr != OPC_NIL) &&
			(lsp_state_info_ptr->er_tlv_ptr->routes_lptr != OPC_NIL) &&
			(op_prg_list_size (lsp_state_info_ptr->er_tlv_ptr->routes_lptr) > 0))
			{			
			num_routes = op_prg_list_size (lsp_state_info_ptr->er_tlv_list_ptr);
			
			for (route_index = 0; route_index < num_routes; route_index++)
				{
				ith_er_tlv_ptr = (MplsT_LDP_TLV_ER *) op_prg_list_access (lsp_state_info_ptr->er_tlv_list_ptr,
														route_index);
				
				num_hops = op_prg_list_size (ith_er_tlv_ptr->routes_lptr);
				
				/* Get the hops in this route and update the details			*/
				for (index_k = 0; index_k < num_hops; index_k ++)
					{
					/* Get the kth hop											*/
					kth_er_tlv_hop_ptr = (MplsT_LDP_TLV_ER_Hop*) op_prg_list_access (ith_er_tlv_ptr->routes_lptr, index_k);
				
					/* Check if IP address is equal to 0.0.0.0.					*/
					if (ip_address_equal (kth_er_tlv_hop_ptr->hop_ip_address, zero_ip_address))
						{
						/* IP address is 0.0.0.0 this means that node name was	*/
						/* configured and we should get IP address from this	*/
						/* node name and should store it						*/
						hop_objid = ip_support_node_id_from_name_get (kth_er_tlv_hop_ptr->hop_address, subnet_id);
					
						/* Get the Loopback IP address for this node			*/
						kth_er_tlv_hop_ptr->hop_ip_address = ip_addr_from_node_id (hop_objid);
						}
					else if (ip_address_string_test (kth_er_tlv_hop_ptr->hop_address) == OPC_TRUE)
						{
						/* The IP address is not 0.0.0.0 but node name is 		*/
						/* configured as an IP address, so change it to a 		*/
						/* heirarchical node name								*/
					
						/* Get the node id from node IP address					*/
						hop_objid = ip_support_node_id_from_ip_address_get (kth_er_tlv_hop_ptr->hop_ip_address);
						
						/* Get Node name from ID if id is valid				*/
						if (hop_objid != OPC_OBJID_INVALID)
							oms_tan_hname_get (hop_objid, hop_name);
					
						/* Copy the node's heirarchical name					*/
						strcpy (kth_er_tlv_hop_ptr->hop_address, hop_name);
						}
					
					} /* End For all hops in the ith_route.	*/
				
				} /* End For all routes specified on the LSP	*/
			
			} /* End if the LSP information and route list is valid	(present) */
		
		} /* End For all LSPs in the network.	*/
		
	FOUT;
	}


static void
mpls_path_support_explicit_route_from_ingress_get (Objid ingress_node_id, 
														MplsT_Route_Info* ith_route_info_ptr, 
														char* lsp_route_name)
	{
	Objid 							mpls_params_comp_objid;
	Objid 							mpls_params_row_objid;
	Objid 							explicit_rte_objid;
	Objid							current_jth_row_objid;
	Objid							current_kth_row_objid;
	int								index_j, index_k, num_rtes 	= 0;
	MplsT_Hop_Info*					ith_hop_info_ptr 			= OPC_NIL;
	int								num_hops					= 0;
	char							jth_route_name [256];
	Objid							path_details_cattr_objid;
	char							link_name [256];
	char							ith_node_name [256];
	
	/* This is an explicit route									*/
	/* Now check on the Ingress node and get all the hops for		*/
	/* the route selected											*/
	FIN (mpls_path_support_explicit_route_from_ingress_get ());
		
	/* Get objid of Traffic Trunk Profiles attribute 						*/
	op_ima_obj_attr_get (ingress_node_id, "MPLS Parameters", &mpls_params_comp_objid);
	mpls_params_row_objid = op_topo_child (mpls_params_comp_objid, OPC_OBJTYPE_GENERIC, 0);
	op_ima_obj_attr_get (mpls_params_row_objid, "Explicit Routes", &explicit_rte_objid);
	
	/* Find the number of rows in the path details 							*/
	num_rtes = op_topo_child_count (explicit_rte_objid, OPC_OBJTYPE_GENERIC);

	for (index_j = 0; index_j < num_rtes; index_j++)
		{
		/* Get the objid of the current row							*/
		current_jth_row_objid = op_topo_child (explicit_rte_objid, OPC_OBJTYPE_GENERIC, index_j);
		
		/* Get route name 											*/
		op_ima_obj_attr_get (current_jth_row_objid, "Name", jth_route_name);	  	
		
		/* If this is not the route we are looking for then continue*/
		/* with next row											*/
		if (strcmp (jth_route_name, lsp_route_name) != 0)
			continue;
		
		/* Get obj handle of path details compound attribute   		*/
		op_ima_obj_attr_get (current_jth_row_objid, "Path Details", &path_details_cattr_objid);
		
		/* Find the number of rows in the path details 				*/
		num_hops = op_topo_child_count (path_details_cattr_objid, OPC_OBJTYPE_GENERIC);
		
		for (index_k = 0; index_k < num_hops; index_k++)
			{
			/* Create an hop information data structure				*/
			ith_hop_info_ptr = (MplsT_Hop_Info*) op_prg_mem_alloc (sizeof (MplsT_Hop_Info));
	
			/* Get the objid of the current row						*/
			current_kth_row_objid = op_topo_child (path_details_cattr_objid, OPC_OBJTYPE_GENERIC, index_k);
	
			/* Get hop name i.e., Name of the current node			*/
			op_ima_obj_attr_get (current_kth_row_objid, "Node Name/IP Address", ith_node_name);	  	
			ith_hop_info_ptr->node_name = (char*) op_prg_mem_alloc (sizeof (char)* (strlen(ith_node_name)+1));
			strcpy (ith_hop_info_ptr->node_name, ith_node_name);			
		
			/* Check if an IP address is configured instead of 		*/
			/* node name 											*/		
			if (ip_address_string_test (ith_node_name) == OPC_TRUE)
				{
				/* Convert the addr string to IP internal			*/
				/* representation. 									*/		
				ith_hop_info_ptr->hop_ip_address = ip_address_create (ith_node_name);
				}
			else
				{
				/* For now store invalid IP address and MPLS will	*/
			    /* store the right IP address once invoked			*/
				ith_hop_info_ptr->hop_ip_address = ip_address_create ("0.0.0.0");
				}
		
			/**********  Parse Explicit Hops in this Dynamic LSP ****/
			/* Get specification type 								*/
			op_ima_obj_attr_get (current_kth_row_objid, "Hop Type", &ith_hop_info_ptr->hop_type);
			
			/* Check whether the specification is strict or lose 	*/
			if (ith_hop_info_ptr->hop_type == 0 /* Strict */)
				{
				/* See if link name is specified 					*/
				op_ima_obj_attr_get (current_kth_row_objid, "Used Link Name", link_name);
				
				if ((strcmp (link_name, "Enter Name Here...") != 0) &&
					(strcmp (link_name, "Undefined") != 0) &&
					 (strcmp (link_name, "Not Used") != 0))
					{
					/* Copy the link name into the hop structure 	*/
					ith_hop_info_ptr->link_name = 
					(char*) op_prg_mem_alloc (sizeof (char) * (strlen (link_name) + 1));
					strcpy (ith_hop_info_ptr->link_name, link_name);
					}
				else
					{
					/* Link name is not going to be used in LSP		*/
					/* establishment 								*/
					ith_hop_info_ptr->link_name = OPC_NIL;
					}
				}
			else
				{														
				/* Node specification is loose 						*/
				ith_hop_info_ptr->hop_type = 1;	
				
				/* Link name is not going tobe used in LSP			*/
				/* establishment									*/
				ith_hop_info_ptr->link_name = OPC_NIL;		
				}
			
			/* If route list does not exist then create it			*/
			if (ith_route_info_ptr->path_details_lptr == OPC_NIL)
				ith_route_info_ptr->path_details_lptr = op_prg_list_create ();
		
			/* Insert parsed Explicit Rte ptr into the lsp structure*/
			op_prg_list_insert (ith_route_info_ptr->path_details_lptr, ith_hop_info_ptr, OPC_LISTPOS_TAIL);
			}
		}
	
	FOUT;
	}

static int
mpls_path_support_route_info_compare_proc (const void* a_route_void_ptr, const void* b_route_void_ptr)	
	{
	MplsT_Route_Info*				a_route_info_ptr 		= OPC_NIL;
	MplsT_Route_Info*				b_route_info_ptr 		= OPC_NIL;
	int								retval					= 0;
	
	/** This function is used as a callback to the prg_list package.	**/
	/** It will be used to insert the explicit routes on a path in the	**/
	/** decreasing order of priority. A lower number of priority 		**/
	/** implies a path of higher priority.								**/
	FIN (mpls_path_support_route_info_compare_proc (a_route_void_ptr, b_route_void_ptr));
	
	a_route_info_ptr = (MplsT_Route_Info *) a_route_void_ptr;
	b_route_info_ptr = (MplsT_Route_Info *) b_route_void_ptr;

	/* A lower priority route must be closer to the list head.	*/
	if (a_route_info_ptr->priority < b_route_info_ptr->priority)		
		retval = 1;
	
	else if (a_route_info_ptr->priority > b_route_info_ptr->priority)		
		retval = -1;
	
	/* Default value of retval = 0, when both are same.	*/
	FRET (retval);
	}

static int
mpls_path_support_tlv_er_compare_proc (const void* a_tlv_void_ptr, const void* b_tlv_void_ptr)	
	{
	MplsT_LDP_TLV_ER*				a_tlv_er_ptr	 		= OPC_NIL;
	MplsT_LDP_TLV_ER*				b_tlv_er_ptr 			= OPC_NIL;
	int								retval					= 0;
	
	/** This function is used as a callback to the prg_list package.	**/
	/** It will be used to insert the explicit routes on a path in the	**/
	/** decreasing order of priority. A lower number of priority 		**/
	/** implies a path of higher priority.								**/
	FIN (mpls_path_support_tlv_er_compare_proc (a_tlv_void_ptr, b_tlv_void_ptr));
	
	a_tlv_er_ptr = (MplsT_LDP_TLV_ER *) a_tlv_void_ptr;
	b_tlv_er_ptr = (MplsT_LDP_TLV_ER *) b_tlv_void_ptr;

	/* A lower priority route must be closer to the list head.	*/
	if (a_tlv_er_ptr->priority < b_tlv_er_ptr->priority)		
		retval = 1;
	
	else if (a_tlv_er_ptr->priority > b_tlv_er_ptr->priority)		
		retval = -1;
	
	/* Default value of retval = 0, when both are same.	*/
	FRET (retval);
	}
		
