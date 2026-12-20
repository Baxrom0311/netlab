/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/dci_policy.h (10219 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_encap_v4.pr.c.
 */
/** Support for policies 		**/
/** Common to DES/FLAN/ND		**/

/****************************************/
/*	Copyright (c)   2000-2006    		*/
/*	  by OPNET Technologies, Inc.		*/
/*		 (A Delaware Corporation)		*/
/*	  7255 Woodmont Av., Suite 250  	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*		 All Rights Reserved.			*/
/****************************************/

/* Protect against multiple includes.   */
#ifndef HDR_DCI_POLICY_H
#define HDR_DCI_POLICY_H

/* Includes 							*/

#if defined (OPD_DES)
#include <opnet.h>
#endif
#include <prg.h>
#include <opnet_types.h>
#include <prg_prototypes.h>
#include <stdlib.h>
#include <string.h>
#include <prg_list_funcs.h>
#include <prg_prototypes.h>
#include <prg_string_hash_funcs.h>
#include <ctype.h>
#include <dci.h>

/* Constants 								*/

/* Types */

/* Function for case insensitive comparison */
#if defined (HOST_PC_INTEL_WIN32) 	/* Windows */
#define strnicmp _strnicmp
#else 								/* Unix */
#define strnicmp strncasecmp
#endif

#if defined (__cplusplus)
extern "C"
{
#endif

/* Enumerators								*/
typedef enum DciT_Policy_Property {
	DciC_Policy_Property_None 					= 0,
	DciC_Policy_Property_AS_Path,
	DciC_Policy_Property_AS_Path_Exact,
	DciC_Policy_Property_AS_Path_Length,
	DciC_Policy_Property_AS_Path_Unique_Length,
	DciC_Policy_Property_Community,
	DciC_Policy_Property_Community_In,
	DciC_Policy_Property_Community_Not_In,
	DciC_Policy_Property_Community_All,
	DciC_Policy_Property_Cost,
	DciC_Policy_Property_Dampening,
	DciC_Policy_Property_Destination,
	DciC_Policy_Property_Ext_Community,
	DciC_Policy_Property_Ext_Community_In,
	DciC_Policy_Property_Ext_Community_Not_In,
	DciC_Policy_Property_Ext_Community_All,
	DciC_Policy_Property_Level,
	DciC_Policy_Property_Local_Preference,
	DciC_Policy_Property_Med,
	DciC_Policy_Property_Metric,
	DciC_Policy_Property_Metric_Type,
	DciC_Policy_Property_Next_Hop,
	DciC_Policy_Property_Origin,
	DciC_Policy_Property_Rib_Has_Route,
	DciC_Policy_Property_Route_Type,
	DciC_Policy_Property_Source,
	DciC_Policy_Property_Tag,
	DciC_Policy_Property_Traffic_Index,
	DciC_Policy_Property_Weight,
	DciC_Policy_Property_Eigrp_Metric,
	DciC_Policy_Property_Ext_Community_Cost,
	DciC_Policy_Property_Ext_Community_RT,
	DciC_Policy_Property_Ext_Community_Soo,
	DciC_Policy_Property_Isis_Metric,
	DciC_Policy_Property_Label,
	DciC_Policy_Property_Ospf_Metric,
	DciC_Policy_Property_Rib_Metric,
	DciC_Policy_Property_Rip_Metric,
	DciC_Policy_Property_Rip_Tag,
	DciC_Policy_Property_VPN_Distinguisher,
	DciC_Policy_Property_Path_Type,
	DciC_Policy_Property_Protocol,
	DciC_Policy_Property_RD,
	DciC_Policy_Property_RT,
	DciC_Policy_Property_SOO,
	DciC_Policy_Property_Route_Has_Label,
	DciC_Policy_Property_All
	} DciT_Policy_Property;

typedef enum DciT_Policy_Set_Operation {
	DciC_Policy_Set_Operation_None 				= 0,
	DciC_Policy_Set_Operation_Add,
	DciC_Policy_Set_Operation_Apply,
	DciC_Policy_Set_Operation_Delete,
	DciC_Policy_Set_Operation_Drop,
	DciC_Policy_Set_Operation_Pass,
	DciC_Policy_Set_Operation_Prefix_Set,
	DciC_Policy_Set_Operation_Prepend,
	DciC_Policy_Set_Operation_Set,
	DciC_Policy_Set_Operation_Set_Additive,
	DciC_Policy_Set_Operation_Suppress_Route,
	DciC_Policy_Set_Operation_Unsuppress_Route,
	DciC_Policy_Set_Operation_Replace,
	DciC_Policy_Set_Operation_Conditional_Statement,
	DciC_Policy_Set_Operation_All
	} DciT_Policy_Set_Operation;

typedef enum DciT_Policy_Set_Type {
	DciC_Policy_Set_None 							= 0,
	DciC_Policy_Set_Prefix,
	DciC_Policy_Set_AS_Path,
	DciC_Policy_Set_Community,
	DciC_Policy_Set_Ext_Community,
	DciC_Policy_Set_Ext_Community_Cost,
	DciC_Policy_Set_Ext_Community_RT,
	DciC_Policy_Set_Ext_Community_Soo,
	DciC_Policy_Set_RD
	} DciT_Policy_Set_Type;

typedef enum DciT_Policy_Match_Condition {
	DciC_Policy_Match_Condition_None 				= 0,
	DciC_Policy_Match_Condition_In,
	DciC_Policy_Match_Condition_Is_Local,
	DciC_Policy_Match_Condition_Neighbor_Is,
	DciC_Policy_Match_Condition_Originates_From,
	DciC_Policy_Match_Condition_Passes_Through,
	DciC_Policy_Match_Condition_Is_Empty,
	DciC_Policy_Match_Condition_Matches_Any,
	DciC_Policy_Match_Condition_Matches_Every,
	DciC_Policy_Match_Condition_Eq,
	DciC_Policy_Match_Condition_Is,
	DciC_Policy_Match_Condition_Ge,
	DciC_Policy_Match_Condition_Le,
	DciC_Policy_Match_Condition_All
	} DciT_Policy_Match_Condition;

typedef enum DciT_Policy_Match_Relation {
	DciC_Policy_Match_Relation_None 			= 0,
	DciC_Policy_Match_Relation_And,
	DciC_Policy_Match_Relation_Or
	} DciT_Policy_Match_Relation;

typedef enum DciT_Policy_Dependency {
	DciC_Policy_Dependency_None 					= 0,
	DciC_Policy_Dependency_If,
	DciC_Policy_Dependency_Else_If,
	DciC_Policy_Dependency_Else
	} DciT_Policy_Dependency;

typedef enum DciT_Policy_Ret_Code 
	{
	DciC_Policy_Ret_Code_Failure = 0,
	DciC_Policy_Ret_Code_Success,
	DciC_Policy_Ret_Code_Pass,
	DciC_Policy_Ret_Code_Drop,
	DciC_Policy_Ret_Code_Node_Not_Found,
	DciC_Policy_Ret_Code_Policy_Not_Found,
	DciC_Policy_Ret_Code_Invalid_Statement,
	DciC_Policy_Ret_Code_Params_Do_Not_Match
	} DciT_Policy_Ret_Code;

typedef enum DciT_Policy_Info_Type 
	{
	DciC_Policy_Info_Referenced_Policies = 0,
	DciC_Policy_Info_Referenced_Sets,
	DciC_Policy_Info_Parameters
	} DciT_Policy_Info_Type;

/* Function pointers						*/
typedef DciT_Policy_Ret_Code (*DciT_Policy_Set_Callback)
	(void* target_struct, DciT_Policy_Property property_type,  
	 DciT_Policy_Set_Operation operation_type, PrgT_List* values_lptr);
	
typedef DciT_Policy_Ret_Code (*DciT_Policy_Match_Callback)
	(void* target_struct, DciT_Policy_Property property_type, 
	 DciT_Policy_Match_Condition condition_type, PrgT_List* values_lptr);

/* Data Structures							*/
typedef PrgT_String_Hash_Table DciT_Policy_Language;			/* Hash of DciT_Node_Policy*		*/ 

typedef struct DciT_Node_Policy {
	char*					node_name;
	PrgT_String_Hash_Table*	sets_hash_tbl;				/* Hash of DciT_Policy_Set*			*/
	PrgT_String_Hash_Table* policies_hash_tbl;			/* Hash of DciT_Policy*				*/
	} DciT_Node_Policy;

typedef struct DciT_Policy_Set {
	char*					set_name;
	DciT_Policy_Set_Type	set_type;
	PrgT_List*				set_elements_lptr; 		/* List of char*					*/
	} DciT_Policy_Set;

typedef struct DciT_Policy {
	char*					policy_name;
	PrgT_List*				policy_parameters_lptr; /* List of char*					*/
	PrgT_List*				policy_statements_lptr; /* List of DciT_Policy_Statement* 	*/
	PrgT_List*				referenced_policies_lptr; /* List of char*					*/
	PrgT_List*				referenced_sets_lptr; 	/* List of char*					*/
	} DciT_Policy;

typedef struct DciT_Policy_Condition {
	DciT_Policy_Match_Relation		policy_match_relation;
	DciT_Policy_Property			policy_match_property;
	DciT_Policy_Match_Condition		policy_match_condition;
	int								negation;				/* Denotes if condition is negated	*/
	PrgT_List*						policy_match_value_lptr;  /* List of char*					*/
	} DciT_Policy_Condition;

typedef struct DciT_Policy_Action {
	DciT_Policy_Set_Operation		policy_set_operation;
	DciT_Policy_Property			policy_set_property;
	PrgT_List*						policy_set_value_lptr;  /* List of char*					*/
	PrgT_List*						policy_statements_lptr; /* List of DciT_Policy_Statements* */
	} DciT_Policy_Action;

typedef struct DciT_Policy_Statement {
	DciT_Policy_Dependency	dependency_type;
	PrgT_List*				policy_conditions_lptr; /* List of DciT_Policy_Conditions* 	*/
	DciT_Policy_Action*		policy_action_ptr;
	} DciT_Policy_Statement;

typedef struct DciT_Policy_Callback_Handle 
	{
	char* 							client_name;
	DciT_Policy_Set_Callback 		set_callback_func;
	DciT_Policy_Match_Callback 		match_callback_func;
	} DciT_Policy_Callback_Handle;

/* Global variables										*/
extern DLLIMPORT DciT_Policy_Language* 	rpl_nodes_hash_tbl;
extern DLLIMPORT DciT_Node_Policy*		node_with_policy_ptr;
extern DLLIMPORT DciT_Policy*			new_policy_ptr;

/* External function prototypes */

EXTERN_C_BEGIN

/* Parses Cisco's IOS-XR RPL policies and returns		*/
/* the list of DciT_Policy_Language. This list contains */
/* one element for each node in the network				*/

DLLEXPORT DciT_Policy_Language*
cisco_ios_xr_rpl_parse (const char * filename);

DLLEXPORT void
cisco_ios_xr_rpl_print (DciT_Policy_Language* nodes_hash_tbl);

DLLEXPORT DciT_Policy_Callback_Handle* 
Dci_Policy_Interpreter_Init (const char* client_name, const char* prj_scen_name,
											DciT_Policy_Set_Callback set_action_callback_func, 
											DciT_Policy_Match_Callback match_condition_callback);

DLLEXPORT DciT_Policy_Ret_Code
Dci_Policy_Interpreter_Policy_Apply (DciT_Policy_Callback_Handle*  callback_handle_ptr,  
											const char* node_name,  const char*  policy_name, 
											PrgT_List* params_lptr, void* target_struct);

DLLEXPORT PrgT_List*
Dci_Policy_Node_Policies_Get  (const char* node_name);

DLLEXPORT PrgT_List*
Dci_Policy_Node_Sets_Get  (const char* node_name);

DLLEXPORT PrgT_List*
Dci_Policy_Info_Get  (const char* node_name, const char* policy_name, DciT_Policy_Info_Type info_type);
	
/* Internal function prototypes */
PrgT_Boolean
Dci_Policy_Parser_Init (const char* prj_scen_name);

DciT_Policy_Ret_Code
Dci_Policy_Interpreter_Statements_Execute (DciT_Policy_Callback_Handle* callback_hndl_ptr,
											const char* node_name, PrgT_String_Hash_Table* hash_of_params,
										   	PrgT_List* statements_lptr, void* target_struct);

PrgT_Boolean
Dci_Policy_Interpreter_Conditions_Check (DciT_Policy_Callback_Handle* callback_hndl_ptr,
											PrgT_String_Hash_Table*	hash_of_params, 
											PrgT_List* conditions_lptr, void* target_struct);

PrgT_List*
Dci_Policy_Interpreter_Values_Process (PrgT_List* actual_lptr, PrgT_String_Hash_Table* hash_of_params);

PrgT_List*
Dci_Policy_Referenced_Polcies_Get (PrgT_List* statements_lptr);

PrgT_List*
Dci_Policy_Referenced_Sets_Get (PrgT_List* statements_lptr);

void
Dci_Policy_Parser_Memory_Init ();

void
Dci_Policy_Parser_Policy_Free (DciT_Policy* policy_ptr);

void
Dci_Policy_Parser_Set_Free (DciT_Policy_Set* set_ptr);

void
Dci_Policy_Parser_Statement_Free (DciT_Policy_Statement* policy_statement_ptr);

void
Dci_Policy_Parser_Condition_Free (DciT_Policy_Condition* condition_ptr);

void
Dci_Policy_Parser_Action_Free (DciT_Policy_Action* action_ptr);

EXTERN_C_END

#if defined (__cplusplus)
}
#endif

#endif /* HDR_DCI_POLICY_H */
