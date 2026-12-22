/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/fc_supp.h (7282 bytes, 141 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of utilities/oms/oms_simple_cpu.pr.c and the oms_bgutil cycle.
 */
/** fc_supp.h				               **/
/** Header file for Fibre Channel support functions **/



/****************************************/
/*      Copyright (c) 1987-2008		*/
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef	_FC_SUPP_H_INCLUDED_
#define _FC_SUPP_H_INCLUDED_

/** Include directives.							**/
#include "fc.h"

#if defined (__cplusplus)
extern "C" {
#endif


/*~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~*/
/*										   */	
/*		  FUNCTION DECLARATION	           */		
/*										   */	
/*~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~*/

/* Link Interface Table Functions */
void                      fc_supp_link_iface_table_build (int node_id, List* list_ptr);
Boolean                   fc_supp_intf_already_visited   (Objid intf_objid);
void                      fc_supp_link_iface_entry_add   (List* table_ptr, Objid link_objid, int interface_index, Objid intf_objid);
FcT_Link_Iface_Entry*     fc_supp_link_iface_entry_create    (void);
FcT_Link_Iface_Entry*     fc_supp_link_iface_entry_from_link (List* table_ptr, Objid link_objid);
Compcode                  fc_supp_interface_from_link        (Objid node_objid, Objid link_objid, int* interface_index_ptr, Objid* fc_mac_objid_ptr);
List*				      fc_supp_link_iface_table_get (Objid node_objid);
Compcode				  fc_supp_interface_from_link (Objid node_objid, Objid link_objid, int* interface_index_ptr, Objid* fc_mac_objid_ptr);
FcT_Link_Iface_Entry*	  fc_supp_link_iface_entry_get (List* table_ptr, Objid mac_objid);

/* Address Resolution Function */
Compcode                  fc_supp_addr_resolve (Objid interface_objid, List* table_ptr, Objid node_objid, Boolean loop_intf, Boolean switch_intf);

/* Information Access Functions */
FcT_Intf_Cache_Entry*     fc_supp_get_entry_from_global_cache (Objid intf_objid);
FcT_Node_Type             fc_supp_get_node_type               (Objid node_objid);
void                      fc_supp_get_info_from_pr_registry   (Objid node_objid, int info_type, void* ret_value);
void                      fc_supp_get_intf_info_from_table    (List* table_ptr, Objid intf_objid, Objid* link_objid_ptr, int* intf_index_ptr, FcT_Port_Type* port_type_ptr);
void                      fc_supp_get_intf_id_from_table      (List* table_ptr, Objid* intf_objid_ptr, Objid link_objid);

Boolean                   fc_supp_link_fc_capable      (List* table_ptr, Objid link_objid);
Boolean                   fc_supp_intf_already_visited (Objid intf_objid);
Boolean                   fc_supp_node_has_ip_module   (Objid node_objid);

/* Net Traversal Functions */
FcT_Net_Traversal_Object* fc_supp_net_trav_interface_create (void);
Boolean                   fc_supp_net_trav_node_already_visited (FcT_Interface_Collection* collection_state_ptr, Objid attached_node_objid);
Boolean                   fc_supp_net_trav_interface_already_visited (FcT_Interface_Collection* collection_state_ptr, Objid attached_node_objid, Objid link_objid);
void                      fc_supp_net_trav_node_visited_list_add (FcT_Interface_Collection* collection_ptr, Objid node_objid);
void                      fc_supp_net_trav_interface_visited_list_add (FcT_Interface_Collection* collection_ptr, Objid attached_node_objid, Objid link_objid);
void                      fc_supp_net_trav_switch_neighbor_query (void* collection_state_ptr, void* objptr, List* neighbor_listptr);
void                      fc_supp_net_trav_fabric_neighbor_query (void* collection_state_ptr, void* objptr, List* neighbor_listptr);
void                      fc_supp_net_trav_loop_neighbor_query   (void* collection_state_ptr, void* objptr, List* neighbor_listptr);
void                      fc_supp_net_trav_neighbor_query (void* collection_state_ptr, void* objptr, List* neighbor_listptr, Boolean loop_intf, Boolean switch_intf);
void                      fc_supp_net_trav_interface_dealloc (FcT_Net_Traversal_Object* object_ptr);
void                      fc_supp_net_trav_object_useful_query (void* PRG_ARG_UNUSED(collection_state_ptr), void* objptr, Boolean* useful_status);
void                      fc_supp_net_trav_collection_handler (void* collection_state_ptr, void* neighbor_objptr);
void                      fc_supp_net_trav_through_neighbor_query (void* collection_state_ptr, void* neighbor_objptr, Boolean* through_status_ptr);
Objid                     fc_supp_net_trav_get_conn_end_device (Objid node_objid, FcT_Interface_Collection* collection_ptr, Objid* switch_objid_ptr, Objid* hub_objid_ptr);
void                      fc_supp_net_trav_interface_remove (FcT_Interface_Collection* collection_ptr, Objid node_objid, Objid link_objid);

/* Address Asignment Functions */
void                      fc_supp_reset_domain_id    (void);
int                       fc_supp_get_domain_id      (void);
int                       fc_supp_get_area_id        (void);
void                      fc_supp_build_global_cache (void);

Boolean                   fc_supp_port_addresses_match (FcT_Port_Address add_a, FcT_Port_Address add_b);
FcT_Port_Address*  		  fc_supp_port_addr_create (void);
void            		  fc_supp_port_addr_print (char*, FcT_Port_Address*);
FcT_Port_Address*  		  fc_supp_port_addr_copy (FcT_Port_Address* orig_addr_ptr, int size);

char* 				      fc_supp_str_copy (char* orig_str, int size);		
Boolean                   fc_supp_is_entry_present_in_list (List* lptr, Objid node_objid);
void                      fc_supp_add_entry_to_list        (List* lptr, Objid node_objid);

Boolean                   fc_supp_is_rte_dev_init_done (Objid node_objid);
void                      fc_supp_rte_dev_init_done    (Objid node_objid);

int                       fc_supp_link_iface_table_comp_proc (const void* a_ptr, const void* b_ptr);
int                       fc_supp_intf_collection_comp_proc  (const void* a_ptr, const void* b_ptr);

/* Functions for writing the FC port addresses to a sim log message	*/
void					  fc_supp_add_fc_port_addr_to_log (const char* addr_str);
void					  fc_supp_write_fc_addrs_to_log ();

/* Hub related functions */
FcT_Hub_Map_Table_Entry*  fc_supp_hub_map_table_entry_create (void);
int                       fc_supp_hub_get_outgo_intf_index   (List* map_table_ptr, int incom_intf_index);

/* Generic Functions     */
Objid                     fc_supp_get_object_id (Objid objid, int direc, int meta_type, int index);	
int					      fc_supp_get_num_domains (void);	
int*					  fc_supp_int_create (void);	
int                       fc_supp_get_gateway_mode (void);
Boolean					  fc_supp_is_conn_intf_fc_enable (Objid my_intf_objid, Objid* nbr_objid);

/*~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~*/
/*										   */	
/*		     ENUMERATED TYPE    	       */		
/*										   */	
/*~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~*/

typedef enum
    {
	Fc_SuppC_Info_Type_Node_Type,
	Fc_SuppC_Info_Type_Link_Iface_Table,
	Fc_SuppC_Info_Type_Invalid
    } Fc_SuppT_Info_Type;


#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif /* _FC_SUPP_H_INCLUDED_ */











