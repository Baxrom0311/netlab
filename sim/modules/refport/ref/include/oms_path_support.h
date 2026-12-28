/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/oms_path_support.h (3462 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/* oms_path_support.h: 			*/
/* Opnet Model Support package  */
/* Path Support sub-package. 	*/

/****************************************/
/*  	  Copyright (c)  2001-2008		*/
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef	HDR_OMS_PATH_SUPPORT_H
#define HDR_OMS_PATH_SUPPORT_H

/* ---- (SECTION_INCLUDE) INCLUDE FILES ---- */
#include <opnet.h>

#if defined (__cplusplus)
extern "C" {
#endif

/* ---- (SECTION_SC) SYMBOLIC CONSTANTS ---- */
#define	OMSC_MAX_PATH_TYPES				3


/* ---- (SECTION_DT) DATA TYPES ---- */
typedef enum
	{
	OmsC_Path_Type_Mpls_Lsp,
	OmsC_Path_Type_Atm_Vc,
	OmsC_Path_Type_Atm_Vp
	} OmsT_Path_Type;

typedef struct
	{
	Objid		object_id;			/* Object ID of the path. Will be valid if the 	*/
									/* if the path is present as an object in the	*/
									/* graphical user interface. Else the value is	*/
									/* OPC_OBJID_INVALID							*/

	char*		name;				/* Unique name identifying the path.			*/

	void*		path_attrs;			/* Attributes of the path						*/
	List*		path_details_lptr;	/* Path details - contains the information 		*/
									/* about the path configured by the user		*/

	List*		hop_info_lptr;		/* Hop details - contains the actual hop info	*/

	void*		path_state_ptr;		/* Any client specified state can be stored 	*/

	List*		routes_lptr;			/* List of diff routes that this path can take	*/
	} OmsT_Path_Info; 

typedef struct
	{
	OmsT_Path_Type				path_type; 	/* Identifies the path type LSP or ATM VC */
	PrgT_String_Hash_Table*		path_table;	/* Table containing all the the paths	*/
											/* hashed on their names				*/
	PrgT_String_Hash_Table*		node_table; /* Table of nodes that have atleast one */
											/* path running through it. Easy access */
											/* of paths that traverse thru any node	*/
	} OmsT_Path_Table_Info;

/* ---- (SECTION_DT) DATA TYPES ---- */

typedef void (*OmsT_Path_Support_Path_Object_Parse_Proc) (Objid path_objid, OmsT_Path_Table_Info* path_table_handle);

typedef void (*OmsT_Path_Support_Path_File_Parse_Proc) (const char* spec_file_name,
																OmsT_Path_Table_Info* path_table_handle);

/* ---- (SECTION_FP) FUNCTION PROTOTYPES ---- */
void 					Oms_Path_Support_Path_Table_Build (OmsT_Path_Type path_type, const char* spec_file_name,
   															OmsT_Path_Support_Path_Object_Parse_Proc path_parse_proc,
															OmsT_Path_Support_Path_File_Parse_Proc path_info_from_file_proc);

PrgT_String_Hash_Table* Oms_Path_Support_Path_Table_Get (OmsT_Path_Type path_type);

int 					Oms_Path_Support_Assoc_Count_Get(const char* node_hname, OmsT_Path_Type path_type);

List* 					Oms_Path_Support_Assoc_List_Get (const char* node_hname, OmsT_Path_Type path_type);

OmsT_Path_Info*			Oms_Path_Support_Path_Info_Get  (OmsT_Path_Type path_type, const char* path_name);

void*					Oms_Path_Support_Path_Attrs_Get (OmsT_Path_Type path_type, const char* path_name);

void*					Oms_Path_Support_Path_State_Get (OmsT_Path_Type path_type, const char* path_name);

void					Oms_Path_Support_Path_State_Set (OmsT_Path_Type path_type, const char* path_name, void* path_state_ptr);


#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif
