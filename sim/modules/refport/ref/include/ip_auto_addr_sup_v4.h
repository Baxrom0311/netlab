/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/ip_auto_addr_sup_v4.h (15912 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_notif_log_support.ex.c.
 */
/* ip3_auto_addr_sup.h: Header file for IP model version 3 auto-addressing scheme. */


/****************************************/
/*      Copyright (c) 1986-2008       	*/
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef	_IP_AUTO_ADDR_SUP_V4_H_INCLUDED_
#define _IP_AUTO_ADDR_SUP_V4_H_INCLUDED_

#if defined (__cplusplus)
extern "C" {
#endif

/* Special enumerated type for determining which type of IP interface	*/
/* addressing is used.													*/
typedef enum IpT_Iface_Addressing_Mode
	{
	IpC_Iface_Addr_Mode_Unset = -1,
	IpC_Iface_Auto_Addressed,
	IpC_Iface_Auto_Address_Export,
	IpC_Iface_Manually_Addressed,
	IpC_Iface_Manual_Address_Export,
	IpC_Iface_Import_Addresses
	} IpT_Iface_Addressing_Mode;

/* Enumerated type for the different Wireless Protocols supported.		*/
typedef enum IpT_Wireless_Protocols
	{
	IpC_Wireless_Protocol_WLAN,
	IpC_Wireless_Protocol_UMTS,
	IpC_Wireless_Protocol_WiMax,
	IpC_Wireless_Protocol_TDMA,
	IpC_Wireless_Protocol_Count
	} IpT_Wireless_Protocols;


/** Symbolic Constants **/


/* These constants represent the threshold beyond which IPAA will 		*/
/* choose to use a new address class when auto-selecting the network	*/
/* address for a collection of interfaces. E.g., if there are fewer than*/
/* 200 interfaces on a network, and no addresses have been explicitly	*/
/* specified, we will choose a class C network address. 				*/
#define IPC_CLASS_C_THRESHOLD	200	
#define IPC_CLASS_B_THRESHOLD	40000


/* name of attribute attached to streams emanating from IP in order	*/
/* to indicate which interface the stream supports. 				*/
#define IPC_IFACE_INDEX_ATTR_NAME		"ip addr index"

/* Directions used in traversal through a node to determine a path 	*/
/* from a transceiver to the IP module. 							*/
#define IPC_TRAV_TOWARDS_IP		0
#define IPC_TRAV_FROM_IP		1
#define	IPC_LAST_BYTE_MASK		0x000000ff


/** Data Types **/

/* IpT_Net_Traversal_Object: used to walk through the IP network as	*/
/* part of the auto-assignment process. 							*/
typedef struct 
	{
	Objid				node_objid;
	Objid				link_objid;
	Objid				ip_objid;
	Objid				interface_objid;
	int					interface_index;
	List*				interface_rte_proto_lptr;
	Boolean				node_is_router;
	} IpT_Net_Traversal_Object;


typedef struct
	{
	Objid				node_objid;
	} IpT_Net_Node_Object;


/* IpT_Interface_Collection: used to gather results of the network		*/
/* traversal. Stores a list of interfaces that share a common network. 	*/
/* An 'interface' for our purposes is a node-link pair as represented	*/
/* by the IpT_Net_Traversal_Object. Note that the same actual IP inter-	*/
/* face could be represented several times in a collection due to the 	*/
/* fact that it is supported by several physical links. 				*/
typedef struct
	{
	List*					same_net_interface_listptr;
	List*					visited_interface_listptr;
	List*					visited_node_listptr;
	} IpT_Interface_Collection;


/* IpT_Node_Traversal_Object: used to walk through the IP node		*/
/* to discover a path to the IP layer module.					 	*/
typedef struct 
	{
	Objid				module_objid;
	Objid				stream_objid;
	} IpT_Node_Traversal_Object;


/* IpT_Node_Traversal_Collection: used to gather results of the node		*/
/* traversal and store other data to suppor the execution of the algorithm. */
/* The result of a node traversal is simply the Object ID of the last stream*/
/* used to reach the destination module (the IP module). 					*/
/* Also maintains a list of visited modules to avoid cycles in the graph	*/
/* walk. 																	*/
/* With the introduction of an IPX stack along with an IP stack in node		*/
/* models, it is now necessary to make sure that paths to the IP module		*/
/* do not go through the IPX module. The ipx_layer_objid is therefore used	*/
/* to allow the detection of this condition. In conditions where dual		*/
/* stacks are not present, this member shoud be set to OPC_OBJID_INVALID.	*/
typedef struct
	{
	Objid					last_stream_objid;
	List*					visited_module_listptr;
	int						traversal_direction;
	Objid					ip_layer_objid;
	Objid					ipx_layer_objid;
	Boolean					search_complete;	
	} IpT_Node_Traversal_Collection;


/* Consituent element of an IP Auto addressing cache used to record	which	*/
/* interfaces have already been visited by the auto-addressing algorithm. 	*/
/* This allows the algorithm to then avoid using these interfaces as 		*/
/* launching points for additional searches into the network graph. 		*/
typedef struct
	{
	Objid					interface_objid;
	} IpT_Auto_Addr_Cache_Element;


/* Interface/Link entry: relates a link to the IP interface it supports. 	*/
/* Constitutent element of an interface/link table maintained by each IP 	*/
/* process for its own node. 												*/
typedef struct
	{
	Objid					link_objid;
	int						interface_index;
	} IpT_Link_Iface_Entry;


/* IpT_Known_Subnet and IpT_Known_Iface: constituent elements of the known	*/
/* address table. This table is used to keep track of all currently assigned*/
/* IP interfaces. Prior to auto-addressing, all explicitly assigned inter-	*/
/* face addresses are registered in this table. This is performed by the 	*/
/* ip3_known_address_table_build () procedure. Subsequently, as addresses	*/
/* are chosen by the auto-addressing process, new entries are added to the 	*/
/* table. The table is organized hierarchically with known interfacs stored	*/
/* within known subnetworks. 												*/
typedef struct
	{
	IpT_Address				address;
	IpT_Address				subnet_mask;
	List*					iface_list_ptr;
	List*					gateway_iface_list_ptr;
	} IpT_Known_Subnet;


typedef struct
	{
	IpT_Address				address;
	Objid					iface_objid;
	} IpT_Known_Iface;

/* The purpose of this data structure is to maintain the radio interface	*/ 
/* objid and node objid in the collection once the auto assignment is		*/
/*  accomplished.	This is used in ip3_radio_address_resolve function.		*/
	typedef struct
	{
	Objid	iface_objid;
	Objid 	ip_objid;
	}
	IpT_Node_Collection_Entry;

/* The purpose of the data structure is to store the domain id and the list */
/* of the nodes that are a part of that domain.                             */ 
typedef struct IpT_Radio_Domain_List_Entry
	{	
	OpT_uInt64	domain_id  		  ;	/* store a particular domain id			*/
	List* 		station_list_ptr  ; /* storing node info in a domain		*/ 
	} IpT_Radio_Domain_List_Entry;

/* Storing radio interface info along with the IP module ID of the node.	*/
typedef struct	IpT_Radio_Station_Entry
	{
	Objid			ip_objid;	    		/* IP address of a station		*/
	List*			radio_intf_list_ptr;	/* List of radio interfaces 	*/
	} IpT_Radio_Station_Entry;

/** Internal Prototypes. **/

#define ip3_num_interfaces_in_subnet_get(subnet_ptr) (op_prg_list_size (subnet_ptr->iface_list_ptr))
#define ip3_node_has_ip(_node_objid)		((Boolean) (OPC_NIL != ip_support_module_data_get (_node_objid)))
IpT_Address 		ip3_next_available_subnet_address (IpT_Address_Class address_class);
IpT_Address 		ip3_next_available_address (IpT_Known_Subnet* subnet_ptr);
void 				ip3_known_address_table_print ();
void 				ip3_known_address_table_build ();
void 				ip3_known_address_table_add (Objid addr_info_attr_objid, Objid iface_objid, Objid ip_module_objid);
IpT_Known_Subnet* 	ip3_known_subnet_add (IpT_Address address, IpT_Address subnet_mask);
IpT_Known_Iface* 	ip3_known_iface_add (Objid iface_objid, IpT_Known_Subnet* subnet_ptr, IpT_Address address, Boolean gateway);
IpT_Known_Subnet* 	ip3_known_subnet_find (IpT_Address net_address, IpT_Address subnet_mask);
IpT_Known_Iface* 	ip3_known_iface_find (IpT_Known_Subnet* subnet_ptr, IpT_Address address);
IpT_Address 		ip3_known_gateway_iface_any (IpT_Address address, IpT_Address subnet_mask, int* gateway_count_ptr);
IpT_Address 		ip3_other_iface_on_subnet (IpT_Address address, IpT_Address subnet_mask);
Compcode 			ip3_interface_from_link (Objid node_objid, Objid link_objid, int* interface_index_ptr);
Compcode 			ip3_interface_from_radio_transceiver (Objid trans_objid, int* interface_index_ptr);
Objid 				ip3_bus_transceiver_find (Objid node_objid, Objid link_objid);
Compcode 			ip3_transceiver_from_link (Objid node_objid, Objid link_objid, Objid* transceiver_objid_ptr);
void 				ip3_auto_addr_cleanup ();
void 				ip3_addr_unconn_node_create (Objid interface_objid, int interface_index, List* link_iface_table_ptr);
Compcode 			ip3_addr_resolve (Objid interface_objid, int interface_index, List* link_iface_table_ptr, 
						List* routing_proto_lptr, Boolean *intf_unnumbered_ptr, char** unnumbered_intf_name_ptr,
						Objid *link_objptr, IpT_Interface_Status intf_status);
void				ip3_radio_address_resolve (List* radio_nodes_list_ptr, Objid subnet_id, Objid self_id);
void                ip3_radio_domain_list_insert (List* domains_lptr, OpT_uInt64 domain_id, Objid ip_objid, int iface_index, 
	                    List* radio_intf_list_ptr);
void				ip3_radio_interface_addr_assign (Objid iface_objid, Objid ip_objid, IpT_Address subnet_address, 
						IpT_Address new_subnet_address, IpT_Address subnet_mask);
void				ip3_radio_subnet_mark (Objid subnet_objid);
int					ip3_radio_subnet_assigned (Objid subnet_id);
Boolean             ip3_interface_is_radio_verify (List* radio_intf_list_ptr, int intf_index, int num_interfaces);
void 				ip3_interface_collection_addr_assign (IpT_Interface_Collection* iface_collection_ptr, IpT_Address subnet_address, 
						IpT_Address subnet_mask);
void 				ip3_interface_collection_free (IpT_Interface_Collection* iface_collection_ptr);
void 				ip3_interface_collection_addr_resolve (IpT_Interface_Collection* iface_collection_ptr,
						IpT_Address subnet_address, IpT_Address subnet_mask);
void 				ip3_interface_addr_assign (IpT_Net_Traversal_Object* iface_object_ptr, IpT_Address address, IpT_Address subnet_mask);
void 				ip3_interface_addr_leave (IpT_Net_Traversal_Object* iface_object_ptr);
void 				ip3_auto_addr_cache_free ();
IpT_Auto_Addr_Cache_Element* ip3_auto_addr_cache_elem_create (Objid interface_objid);
void 				ip3_auto_addr_cache_elem_dealloc (IpT_Auto_Addr_Cache_Element* cache_elem_ptr);
void 				ip3_auto_addr_iface_mark (Objid interface_objid);
Boolean 			ip3_auto_addr_iface_visited (Objid interface_objid);
void 				ip3_addressing_conflict (IpT_Net_Traversal_Object* iface_a_ptr, IpT_Address addr_a,
						IpT_Net_Traversal_Object* iface_b_ptr,  IpT_Address addr_b);
void 				ip3_auto_addr_error (const char *msg1, const char *msg2, const char *msg3);
IpT_Node_Traversal_Object* ip3_node_trav_object_create ();
void 				ip3_node_trav_object_dealloc (IpT_Node_Traversal_Object* object_ptr);
void 				ip3_node_trav_collection_dealloc (IpT_Node_Traversal_Collection* collection_ptr);
void 				ip3_node_trav_collection_handler (void* collection_state_ptr, void* neighbor_objptr);
void 				ip3_node_trav_object_useful_query (void* collection_state_ptr, void* objptr, Boolean* useful_status);
void 				ip3_node_trav_through_neighbor_query (void* collection_state_ptr, void* neighbor_objptr, Boolean* through_status_ptr);
void 				ip3_node_trav_neighbor_query (void* collection_state_ptr, void* objptr, List* neighbor_listptr);
void 				ip3_node_trav_object_print (IpT_Node_Traversal_Object* objptr);
void 				ip3_node_trav_visited_list_add (IpT_Node_Traversal_Collection* collection_ptr, Objid module_objid);
Boolean 			ip3_node_trav_module_is_visited (IpT_Node_Traversal_Collection* collection_ptr, Objid module_objid);
void 				ip3_net_trav_neighbor_query (void* collection_state_ptr, void* objptr, List* neighbor_listptr);
Boolean 			ip3_net_trav_interface_is_visited (IpT_Interface_Collection* collection_state_ptr,
						Objid attached_node_objid, Objid link_objid);
void 				ip3_net_trav_interface_visited_list_add (IpT_Interface_Collection* collection_ptr,
						Objid attached_node_objid, Objid link_objid);
IpT_Net_Traversal_Object* ip3_net_trav_interface_create ();
void 				ip3_net_trav_interface_dealloc (IpT_Net_Traversal_Object* object_ptr);
void 				ip3_net_trav_object_useful_query (void* collection_state_ptr, void* objptr, Boolean* useful_status);
void 				ip3_net_trav_collection_handler (void* collection_state_ptr, void* neighbor_objptr);
void 				ip3_net_trav_through_neighbor_query (void* collection_state_ptr, void* neighbor_objptr, Boolean* through_status_ptr);
void 				ip3_interface_collection_print (IpT_Interface_Collection* interface_collection_ptr);
void 				ip3_net_trav_object_print (IpT_Net_Traversal_Object* objptr);
void 				ip3_net_trav_object_string_print (IpT_Net_Traversal_Object* objptr, char* output_string);
void 				ip3_radio_iface_table_build (Objid node_objid, List* table_ptr, Objid ip_params_objid);
Compcode			ip3_radio_iface_index_lookup (List* table_ptr, int iface_index);
void 				ip3_link_iface_table_build (Objid node_objid, List* table_ptr);
IpT_Link_Iface_Entry* ip3_link_iface_entry_create ();
void 				ip3_link_iface_entry_destroy (IpT_Link_Iface_Entry* entry_ptr);
void 				ip3_link_iface_entry_add (List* table_ptr, Objid link_objid, int iface_index);
IpT_Link_Iface_Entry* ip3_link_iface_entry_from_link (List* table_ptr, Objid link_objid);
int 				ip3_link_iface_index_from_link (List* table_ptr, Objid link_objid);
int 				ip3_link_iface_link_count_from_index (List* table_ptr, int iface_index, int link_index);
Objid 				ip3_link_iface_link_from_index (List* table_ptr, int iface_index, int link_index);
IpT_Net_Node_Object* ip3_net_trav_node_create ();
void 				ip3_net_trav_node_dealloc (IpT_Net_Node_Object* object_ptr);
void 				ip3_net_trav_node_visited_list_add (IpT_Interface_Collection* collection_ptr, Objid node_objid);
Boolean 			ip3_net_trav_node_is_visited (IpT_Interface_Collection* collection_state_ptr, Objid attached_node_objid);
void 				ip_unnumbered_iface_address_assign (int interface_index, int subintf_index, char ip_addr_str [], 
						char subnet_mask_str []);
List*				ip3_interface_routing_protocols_obtain (Objid iface_description_objid, 
						char* rte_protocol_label_ptr, Boolean gtwy_enabled);
Boolean				ip3_rte_proto_list_match (List* lptr_a, List* lptr_b);
int*				ip3_rte_protocol_ptr_create (int rte_protocol_id);


/*	IP auto-addressing functions.	*/
IpT_Iface_Addressing_Mode 	ip_iface_addressing_mode_determine (void);
void						ip_iface_address_export (Objid node_objid, struct IpT_Rte_Module_Data* iprmd_ptr);
void						ipv6_iface_address_export (void* state_ptr, int code);
void						ip3_interface_connectivity (Objid module_id, int ip_address_index, 
								int *iface_attachment, int *dest_subnet_id);
IpT_Address					ip3_next_address_create (IpT_Address_Class addr_class, int curr_addr, 
								Boolean net_addr_inc, Boolean host_addr_inc, Boolean snet_addressing);
IpT_Address					ip3_next_classA_address_create (int curr_addr, Boolean net_addr_inc, 
								Boolean host_addr_inc, Boolean default_address, Boolean snet_addressing);
IpT_Address					ip3_next_classB_address_create (int curr_addr, Boolean net_addr_inc, 
								Boolean host_addr_inc, Boolean default_address, Boolean snet_addressing);
IpT_Address					ip3_next_classC_address_create (int curr_addr, Boolean net_addr_inc, 
								Boolean host_addr_inc, Boolean default_address, Boolean snet_addressing);
void						ip3_subnet_address_assign (List *address_list);
Compcode					ip_unnumbered_address_resolve (Objid interface_objid, int interface_index,
								int subintf_index, List* routing_proto_lptr, Boolean *intf_unnumbered_ptr,
								char** unnumbered_intf_name_ptr, Objid link_objid);
char*						ip_unnumbered_intf_name_get (char* address_str);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif /* _IP_AUTO_ADDR_SUP_V4_H_INCLUDED_ */
