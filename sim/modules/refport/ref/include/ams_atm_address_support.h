/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/ams_atm_address_support.h (4646 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of atm/ams_support_v2.ex.c (component 8).
 */
/* ams_atm_address_support.h */

/****************************************/
/*  	  Copyright (c) 2000-2008		*/
/*      by OPNET Technologies, Inc.     */
/*      (A Delaware Corporation)        */
/*  7255 Woodmont Av., Suite 250       */
/*     Bethesda, MD 20814, U.S.A.       */
/*          All Rights Reserved.        */
/****************************************/

#ifndef _ATM_HIERARCHY_ADDRESS_H
#define _ATM_HIERARCHY_ADDRESS_H

/*----- (SECTION - INCLUDE DIRECTIVES)--------------*/
#include "ams_interfaces_v2.h"

/*----- (SECTION - DATA-TYPE DECLARATIONS)----------*/
#if defined (__cplusplus)
extern "C" {
#endif

typedef enum
	{
	AtmC_Current_Level_Id,
	AtmC_Child_Level_Id,
	AtmC_Level_Hierarchy_Info,
	AtmC_Group_Hierarchy_Info,
	AtmC_Hierarchy_Info_Size,
	AtmC_Atm_Address
	} AtmC_Node_Id;

/* Data structure to hold the ATM Node ID */
/* of any given node.                     */
typedef struct
    {
    int     	current_level_id;
    int     	child_level_id;
	int			*level_hierarchy_info_ptr;		/* Array of level ID's that the node is represented in	*/
    int    	   	*group_hierarchy_info_ptr;   	/* Array of group ID's that the node is represented in	*/
    int     	hierarchy_info_size;        	/* Number of elements in the array 						*/
	int			atm_address;					
    } AtmT_Node_Id;

typedef enum
	{
	AtmC_Level_Id,
	AtmC_Level_Info,
	AtmC_Group_Info,
	AtmC_Group_Info_Size
	} AtmC_Peer_Group_Id;

/* Data structure to hold the Peer Group */
/* Summary information.                  */
typedef struct
    {
    int  		level_id;
	int			*level_info_ptr;				/* Array of level ID's that the node is represented in	*/
    int 		*group_info_ptr;				/* Array of group ID's that the node is represented in	*/
    int 		group_info_size;				/* Number of elements in the array 						*/
    } AtmT_Peer_Group_Id;
 
typedef struct
    {
    int 	*group_id_ptr;
    int 	*level_id_ptr;
	int		*pgl_priority_ptr;
	Boolean	*pgl_status_ptr;
    } AtmT_Level_Info;
 
/* Data structure to hold the ATM Address */
/* Information configured by the user.    */
typedef struct
    {
    int                 level_count;
    int                 atm_address;
    AtmT_Level_Info*    level_info;
    } AtmT_Address_Info;

#include <ams_atm_interfaces_v3.h>

/* Data structure to map flat address of an end-station */
/* to its hierarchical address allocated by the nearest */
/* switching. This DS will be stored in a global list   */
/* called atm_address_map_list.                         */
/* As this list is global, my_flat_address is maintained*/
/* to find the node which makes an entry to this table. */
typedef struct  
    {
    int                 nbr_flat_address;
    int                 my_flat_address;
    AtmT_Node_Id*       hierarchical_address;
    int                 port_id;
    } AtmT_Address_Map;
 
/* Data structure installed by root PNNI process in the */
/* module-wide memory. This memory area will be accessed*/
/* by all child processes for PNNI operation.           */
typedef struct  
    {
    AtmT_Node_Id **         atm_node_id_pointer_array;
    AtmT_Peer_Group_Id**    atm_peer_group_id_pointer_array;
    AtmT_Address_Info*      atm_address_information_sptr;
    AtmT_ATM_State*         atm_state_pointer;
    AmsT_Neighbor_Data*     atm_nbr_data_ptr;
    } AtmT_Pnni_Operation_Info;

/*----- (SECTION - FUNCTION PROTOTYPES)----------*/
AtmT_Address_Info*      atm_address_attribute_parse (int atm_address, Objid module_id);
AtmT_Node_Id*           atm_node_id_create (AtmT_Address_Info*, AtmT_Node_Id*, int);
AtmT_Peer_Group_Id*     atm_peer_group_id_create (AtmT_Node_Id*, int);
char*					atm_node_id_string_get (AtmT_Node_Id*);
char*					atm_peer_group_id_string_get (AtmT_Peer_Group_Id*);
void					atm_address_summary_print (Objid, AtmT_Address_Info*, 
														  AtmT_Node_Id**, AtmT_Peer_Group_Id**);
void    				atm_address_information_export (Objid, AtmT_Address_Info*, 
													AtmT_Node_Id**, AtmT_Peer_Group_Id**);
Boolean 				atm_node_id_equality_check (AtmT_Node_Id*, AtmT_Node_Id*);
Boolean 				atm_peer_group_id_equality_check (AtmT_Peer_Group_Id*, AtmT_Peer_Group_Id*);
Compcode				atm_node_id_param_get (AtmT_Node_Id* node_id, AtmC_Node_Id param, void* value_ptr);
Compcode				atm_peer_group_id_param_get (AtmT_Peer_Group_Id* peer_group_id, AtmC_Peer_Group_Id param, void* value_ptr);
Compcode				atm_node_id_param_set (AtmT_Node_Id* node_id, AtmC_Node_Id param, ...);
Compcode				atm_peer_group_id_param_set (AtmT_Peer_Group_Id* peer_group_id, AtmC_Peer_Group_Id param, ...);

#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif

#endif /* end of _ATM_HIERARCHY_ADDRESS_H */

