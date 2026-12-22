/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/utilities/oms/oms_path_support.ex.c (10550 bytes, 363 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */

/* OPNET Model Support package  */
/* Support package for Modeling */
/* file-based path specification*/

/****************************************/
/* 		Copyright (C) 1986-2008		*/
/*       by OPNET Technologies, Inc.	*/
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

#define OMSC_EXPORT DLLEXPORT


#include <stdlib.h>
#include <opnet.h>
#include <oms_pr.h>
#include <string.h>
#include <oms_path_support.h>

static OmsT_Path_Table_Info*	OmsC_Path_Table_Handle [OMSC_MAX_PATH_TYPES];

void 							oms_path_support_lsp_info_from_obj_build (OmsT_Path_Table_Info* path_table_handle,
																				OmsT_Path_Support_Path_Object_Parse_Proc path_parse_proc);

/** The file based specification mode is an efficient way 	**/
/** of operating with the path objects. The specification 	**/
/** is stored in files and the path objects are installed	**/
/** on the user interface only on user's request. 			**/

/*** Exterally Callable Procedures	***/
void
Oms_Path_Support_Path_Table_Build (OmsT_Path_Type path_type, const char* spec_file_name,
												OmsT_Path_Support_Path_Object_Parse_Proc path_parse_proc, 
												OmsT_Path_Support_Path_File_Parse_Proc path_info_from_file_proc)
	{
	OmsT_Path_Table_Info* 		path_table_handle = OPC_NIL;

	/** Procedure to read in the path specification file for the 	**/
	/** path type and return and table of digested information.		**/
	FIN (Oms_Path_Support_File_Table_Build (OmsT_Path_Type path_type))

	/* Create the path type data structue						*/
	path_table_handle = (OmsT_Path_Table_Info*) op_prg_mem_alloc (sizeof (OmsT_Path_Table_Info));

	/* Based on the path type and the current project scenario 	*/
	/* load up the corresponding specificationf file (GDF).		*/
	switch (path_type)
		{
		case OmsC_Path_Type_Mpls_Lsp:
			{
			path_table_handle->path_type = OmsC_Path_Type_Mpls_Lsp;
			path_table_handle->path_table = prg_string_hash_table_create (512, 80); 	
			path_table_handle->node_table = prg_string_hash_table_create (256, 80); 	


			/* Read and store LSPs present as objects			*/
			oms_path_support_lsp_info_from_obj_build (path_table_handle, path_parse_proc);

			/* Add to the path table information from the file */
			if (spec_file_name != OPC_NIL)
				path_info_from_file_proc (spec_file_name, path_table_handle);
			
			/* Set the newly created path table in the atrray of path table handles */
			OmsC_Path_Table_Handle [OmsC_Path_Type_Mpls_Lsp] = path_table_handle;
		
			break; /* End of case OmsC_Path_Type_Mpls_Lsp */
			}

		default:
			{
			break;
			/* No other paths types are supported for now		*/
			}

		} /* End of switch statement	*/

	FOUT;
	}

PrgT_String_Hash_Table*
Oms_Path_Support_Path_Table_Get (OmsT_Path_Type path_type)
	{
	OmsT_Path_Table_Info*			path_table_info_ptr	= OPC_NIL;

	/** Returns a table of paths of the specified LSP Type	**/
	FIN (Oms_Path_Support_Path_Table_Get (OmsT_Path_Type path_type))
	
	if (path_type >= OMSC_MAX_PATH_TYPES || path_type < 0)
		{
		/* The values is out of bounds of supported path types */
		FRET (0)
		}

	/* Treat each path type accordingly							*/
	switch (path_type)
		{
		case OmsC_Path_Type_Mpls_Lsp:
			{
			/* Get the path table info related to the LSP paths */
			path_table_info_ptr = OmsC_Path_Table_Handle [OmsC_Path_Type_Mpls_Lsp];

			break;
			}
		default:
			{
			break;
			}
		
	  	} /* end of switch */	
	
	/* Return the path table */
	if (path_table_info_ptr != OPC_NIL)
		{
		FRET (path_table_info_ptr->path_table);
		}
	else
		{
		FRET (OPC_NIL);
		}
	}

int
Oms_Path_Support_Assoc_Count_Get (const char* node_hname, OmsT_Path_Type path_type)
	{
	OmsT_Path_Table_Info*			lsp_table_info_ptr	= OPC_NIL;
	List*							path_list_ptr 		= OPC_NIL;
	int								num_paths			= 0;
	/** Returns a count of paths associated with this node	**/
	/** THe node is identified by its hierarchical name		**/
	FIN (Oms_Path_Support_Assoc_Count_Get (node_hname, path_type))

	if (path_type >= OMSC_MAX_PATH_TYPES || path_type < 0)
		{
		/* The values is out of bounds of supported path types */
		FRET (0)
		}

	/* Treat each path type accordingly							*/
	switch (path_type)
		{
		case OmsC_Path_Type_Mpls_Lsp:
			{
			/* Get the path table info related to the LSP paths */
			lsp_table_info_ptr = OmsC_Path_Table_Handle [OmsC_Path_Type_Mpls_Lsp];

			/* Check if the file table handle exists. If not create */
			if (lsp_table_info_ptr == OPC_NIL)
				{
				num_paths = 0;
				break;
				}

			/* Get the path table info related to the LSP paths */
			lsp_table_info_ptr = OmsC_Path_Table_Handle [OmsC_Path_Type_Mpls_Lsp];

			/* Check for the specified node. This node will exist */
			/* in the file handle if had any paths running though */
			path_list_ptr = (List*) prg_string_hash_table_item_get (lsp_table_info_ptr->node_table, node_hname);

			/* If either the path list is NIL or empty, there are	*/
			/* no LSPs through this node							*/
			if (path_list_ptr == OPC_NIL)
				{
				num_paths = 0;
				}
			else
				{
				num_paths =  op_prg_list_size (path_list_ptr);
				}

			/* End of case */
			break;
			}

		default:
			{
			/* Just return 0 	*/
			num_paths = 0;

			break;
			}

		/* End of switch */
		}

	FRET (num_paths);
	}

List*
Oms_Path_Support_Assoc_List_Get (const char* node_hname, OmsT_Path_Type path_type)
	{
	List* 						path_list_ptr = OPC_NIL;
	OmsT_Path_Table_Info*		lsp_table_info_ptr = OPC_NIL;

	/** Returns the assoc_index-th path of type "path_type" that is associated 	**/
	/** with this node. The node is identified by its hierarchical name			**/
	FIN (oms_path_support_assoc_get (OmsT_Path_Type path_type, int assoc_index))

	/* Treat each path accordingly							*/
	switch (path_type)
		{
		case OmsC_Path_Type_Mpls_Lsp:
			{
			/* Get the path table info related to the LSP paths */
			lsp_table_info_ptr = OmsC_Path_Table_Handle [OmsC_Path_Type_Mpls_Lsp];

			/* Check for the specified node. This node will exist */
			/* in the file handle if had any paths running though */
			if (lsp_table_info_ptr != OPC_NIL)
				path_list_ptr = (List*) prg_string_hash_table_item_get (lsp_table_info_ptr->node_table, 
																node_hname);

			break;
			}
		default:
			{
			/* Just return NULL */
			break;
			}

		} /* End of switch statement */

	FRET (path_list_ptr);
	}

/* Getting a handle on the path information */
OmsT_Path_Info*
Oms_Path_Support_Path_Info_Get (OmsT_Path_Type path_type, const char* path_name)
	{
	OmsT_Path_Table_Info*	lsp_table_info_ptr 	= OPC_NIL;
	OmsT_Path_Info*			path_info_ptr		= OPC_NIL;

	/** Returns the handle associated with the path of specified 	**/
	/** type and name												**/
	FIN (Oms_Path_Support_Path_Info_Get (OmsT_Path_Type path_type, const char* path_name))

	switch (path_type)
		{
		case OmsC_Path_Type_Mpls_Lsp:
			{
			/* Get the path table info related to the LSP paths */
			lsp_table_info_ptr = OmsC_Path_Table_Handle [OmsC_Path_Type_Mpls_Lsp];

			if (lsp_table_info_ptr != OPC_NIL)
				{
				/* Get the path table info related to the LSP paths */
				lsp_table_info_ptr = OmsC_Path_Table_Handle [OmsC_Path_Type_Mpls_Lsp];

				/* Get the information on the requested and return it	*/
				path_info_ptr = (OmsT_Path_Info*) 
						prg_string_hash_table_item_get (lsp_table_info_ptr->path_table, path_name);
				}

			break;
			}
		default:
			{
			/* Just return NULL */
			break;
			}

		} /* End of switch statement */

	/* Retunr the path info 		*/
	FRET (path_info_ptr);
	}

/** Getting info on the path attributes	**/
void*
Oms_Path_Support_Path_Attrs_Get (OmsT_Path_Type path_type, const char* path_name)
	{
	OmsT_Path_Info*			path_info_ptr		= OPC_NIL;
	void*					path_attrs_ptr		= OPC_NIL;

	/** Returns the handle associated with the path of specified 	**/
	/** type and name												**/
	FIN (Oms_Path_Support_Path_Attrs_Get (OmsT_Path_Type path_type, const char* path_name))

	path_info_ptr = Oms_Path_Support_Path_Info_Get (path_type, path_name);

	if (path_info_ptr != OPC_NIL)
		path_attrs_ptr = path_info_ptr->path_attrs;
	else
		path_attrs_ptr = OPC_NIL;

	/* Return the path info 		*/
	FRET (path_attrs_ptr);
	}

/** Get and Set client specified path state	**/
void
Oms_Path_Support_Path_State_Set (OmsT_Path_Type path_type, const char* path_name, void* path_state_ptr)
	{
	OmsT_Path_Info*			path_info_ptr		= OPC_NIL;

	/** Returns the handle associated with the path of specified 	**/
	/** type and name												**/
	FIN (Oms_Path_Support_Path_State_Set (OmsT_Path_Type path_type, const char* path_name))

	path_info_ptr = Oms_Path_Support_Path_Info_Get (path_type, path_name);

	if (path_info_ptr != OPC_NIL)
		path_info_ptr->path_state_ptr = path_state_ptr;
	else
		path_info_ptr->path_state_ptr = OPC_NIL;

	FOUT;
	}

void*
Oms_Path_Support_Path_State_Get (OmsT_Path_Type path_type, const char* path_name)
	{
	OmsT_Path_Info*			path_info_ptr		= OPC_NIL;
	void*					path_state_ptr		= OPC_NIL;

	/** Returns the handle associated with the path of specified 	**/
	/** type and name												**/
	FIN (Oms_Path_Support_Path_State_Get (OmsT_Path_Type path_type, const char* path_name))

	path_info_ptr = Oms_Path_Support_Path_Info_Get (path_type, path_name);

	if (path_info_ptr != OPC_NIL)
		path_state_ptr = path_info_ptr->path_state_ptr;
	else
		path_state_ptr = OPC_NIL;

	/* Return the path info 		*/
	FRET (path_state_ptr);
	}


/*** Internally Callable Procedures	***/
void
oms_path_support_lsp_info_from_obj_build (OmsT_Path_Table_Info* path_table_handle, OmsT_Path_Support_Path_Object_Parse_Proc path_parse_proc)
	{
	int 						num_paths, index_i;
	Objid						ith_path_objid;
	
	/** This procedure will scan through all the available path	**/
	/** objects and add paths to the path table. 				**/
	FIN (oms_path_support_lsp_info_from_obj_build (OmsT_Path_Table_Info* path_table_handle))
	
	/* Get all the paths that are in the current network			*/
	num_paths = op_topo_object_count (OPC_OBJTYPE_PATH);

	for (index_i = 0; index_i < num_paths; index_i++)
		{
		/* Loop through the paths and check for the existance 	*/
		/* the attribute LSP type. This attribute is what we	*/
		/* use to identify if a path is an LSP 					*/
		ith_path_objid = op_topo_object (OPC_OBJTYPE_PATH, index_i);

		/* Parse the path object. Parse proc will parse			*/
		/* the path	and enter its info into the Path table	 	*/
		path_parse_proc (ith_path_objid, path_table_handle);
		} /* Continue on with the next path */
	
	FOUT;
	}
