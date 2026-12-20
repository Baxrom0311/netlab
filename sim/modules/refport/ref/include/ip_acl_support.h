/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/ip_acl_support.h (21412 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_encap_v4.pr.c.
 */
/****************************************/
/*      Copyright (c) 1987-2008		*/
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

#ifndef _IP_ACL_SUPPORT_H_INCL_
#define _IP_ACL_SUPPORT_H_INCL_

/** Include directives.					**/
#include <opnet.h>
#include <ip_addr_v4.h>
#include <ip_higher_layer_proto_reg_sup.h>
#include <oms_qm.h>
#include <prg_vector.h>
#include <ip_rte_v4.h>

#if defined (__cplusplus)
extern "C" {
#endif

/***** SYMBOLIC CONSTANTS ****/

/* Max length of an named ACL */
#define IPC_ACL_ID_STR_LEN				80

/* Well-known Community values.				*/
#define IPC_COMMUNITY_NO_EXPORT				0xFFFFFF01
#define IPC_COMMUNITY_NO_ADVERTISE			0xFFFFFF02
#define IPC_COMMUNITY_NO_EXPORT_SUBCONFED	0xFFFFFF03
#define IPC_COMMUNITY_INTERNET				0
#define	IPC_COMMUNITY_NONE					-1	
 

/***** DATA TYPES *******/

typedef enum IpT_Acl_Type
	{
	IpC_Acl_Type_Ext,
	IpC_Acl_Type_IPv6_Ext,
	IpC_Acl_Type_Pix_Ext,
	IpC_Acl_Type_Pre,
	IpC_Acl_Type_IPv6_Pre,
	IpC_Acl_Type_AS,
	IpC_Acl_Type_Comm,
	IpC_Acl_Type_Std,
	IpC_Acl_Type_Fw_Filter,
	IpC_Acl_Num_Types /* Keep last */
	} IpT_Acl_Type;

/* Array of strings representing names of different ACL types */
extern const char* acl_type_strs [];

typedef enum IpT_Acl_Result
	{
	IpC_Acl_Result_Deny,
	IpC_Acl_Result_Permit,
	IpC_Acl_Result_NoMatch
	} IpT_Acl_Result;

typedef struct
	{
	char*					acl_list_id;
	union
		{
		void**						acl_list_array;
		struct IpT_Rte_Map_Entry*	firewall_filter;
		} acl_entry;
	int						acl_list_size;
	IpT_Acl_Type			acl_type;
	} IpT_Acl_List;

/* Represent the table of all ACLs */
typedef PrgT_String_Hash_Table		IpT_Acl_Table;

typedef struct IpT_Acl_Filter_Info
	{
	IpT_Acl_List*	pre_filter_in;
	IpT_Acl_List* 	pre_filter_out;
	} IpT_Acl_Filter_Info;

/**************************************************************************************************************/
/***************************** Data types for Extended "EXT" Access Control Lists *****************************/
/**************************************************************************************************************/

/* Data structure that contains a group of (network/protocol/service) object.	*/
typedef enum IpT_Acl_Ext_Object_Group_Type
	{
	IpC_Acl_Ext_Object_Group_Network,
	IpC_Acl_Ext_Object_Group_Protocol,
	IpC_Acl_Ext_Object_Group_Service
	} 	IpT_Acl_Ext_Object_Group_Type;

typedef struct
	{
	IpT_Acl_Ext_Object_Group_Type	type;
	char*							name;
	PrgT_Vector*					object_vptr;
	} IpT_Acl_Ext_Object_Group;

typedef enum IpT_Acl_Ext_Addr_Info_Type
	{
	IpC_Acl_Ext_Addr_Info_Object_Group,
	IpC_Acl_Ext_Addr_Info_Intf_Name
	} IpT_Acl_Ext_Addr_Info_Type;	

/* This structure will be used only by PIX ACLs.	*/
typedef struct IpT_Acl_Ext_Addr_Info
	{
	IpT_Acl_Ext_Addr_Info_Type 		type;
	union
		{
		IpT_Acl_Ext_Object_Group*	object_group_ptr;
		char*						intf_name;
		} info;
	} IpT_Acl_Ext_Addr_Info;

/* Represent and IP Address and Wildcard pair 	*/
/* Can also refer to an object group.			*/
typedef struct IpT_Acl_Ext_Addr_Pair
	{
	InetT_Address			network_address; /* v4 or v6 or invalid (for object groups, etc).	*/
	union
		{
		InetT_Subnet_Mask				prefix_length; 			/* v6	*/
		IpT_Address						wildcard_complement;	/* v4	*/
		IpT_Acl_Ext_Addr_Info*			addr_info_ptr; 			/* Used only for PIX ACLs.	*/
		} value;
	} IpT_Acl_Ext_Addr_Pair;

/* Represent the comparisons for port values */
typedef enum IpT_Acl_Ext_Opcode
	{
	IpC_Acl_Ext_Opcode_None 	= -1,
	IpC_Acl_Ext_Opcode_Neq		= 0,
	IpC_Acl_Ext_Opcode_Eq		= 1,
	IpC_Acl_Ext_Opcode_Gt		= 2,
	IpC_Acl_Ext_Opcode_Lt		= 3
	} IpT_Acl_Ext_Opcode;

/* Data structure representing the port configuration for an ACL entry 	*/
/* May contain port ranges or a service object group.					*/
typedef enum IpT_Acl_Ext_Port_Type
	{
	IpC_Acl_Ext_Port_Range,
	IpC_Acl_Ext_Port_Object_Group,
	IpC_Acl_Ext_Port_Invalid
	} IpT_Acl_Ext_Port_Type;

typedef struct
	{
	IpT_Acl_Ext_Opcode	opcode;
	int					port_value;
	} IpT_Acl_Ext_Port_Info;


typedef struct
	{
	OpT_uInt8				type; 				/* Will be cast from IpT_Acl_Ext_Port_Type.		*/
	OpT_uInt8				protocol_type;		/* TCP, UDP or both		 						*/
	OpT_uInt16				port_array_size; 	/* Will be used for only if type is port range.	*/	

	union
		{
		IpT_Acl_Ext_Port_Info*		port_values_array;
		IpT_Acl_Ext_Object_Group*	object_group_ptr;
		} value;
	} IpT_Acl_Ext_Port;

/* Data structure representing protocol information for an ACL entry.	*/
/* May contain a protocol value or a protocol object group.				*/
typedef enum IpT_Acl_Ext_Protocol_Type
	{
	IpC_Acl_Ext_Protocol_Value,
	IpC_Acl_Ext_Protocol_Object_Group, 
	IpC_Acl_Ext_Protocol_Invalid
	} IpT_Acl_Ext_Protocol_Type;

typedef struct
	{
	IpT_Acl_Ext_Protocol_Type	type;
	union
		{
		int							protocol;
		IpT_Acl_Ext_Object_Group*	object_group_ptr;
		} value;
	} IpT_Acl_Ext_Protocol;

/* Data structure representing a single entry in an ACL */
typedef struct
	{
	Boolean						action;
	Boolean						fragments;
	IpT_Acl_Ext_Protocol		protocol;
	IpT_Acl_Ext_Addr_Pair*  	source_pair_ptr;
	IpT_Acl_Ext_Addr_Pair*		dest_pair_ptr;
	OmsT_Qm_IP_Tos				ip_tos;
	OmsT_Qm_Prec				ip_prec;
	OmsT_Qm_Dscp				dscp;
	IpT_Acl_Ext_Port			source_port;
	IpT_Acl_Ext_Port			dest_port;
	} IpT_Acl_Ext_Entry;

/* Data structure representing a single entry in a standard ACL	*/
typedef struct IpT_Acl_Std_Entry
	{
	Boolean						action;
	IpT_Acl_Ext_Addr_Pair		addr_pair;
	} IpT_Acl_Std_Entry;

/**************************************************************************************************************/
/**************************************** Data types for Prefix Lists  ****************************************/
/**************************************************************************************************************/

/* Represent the possible override actions */
typedef enum IpT_Acl_Pre_Override
	{
	IpC_Acl_Pre_Override_None 	= -1,
	IpC_Acl_Pre_Override_Permit	= 0,
	IpC_Acl_Pre_Override_Deny 	= 1,
	IpC_Acl_Pre_Override_Term	= 2,
	IpC_Acl_Pre_Override_Map   	= 3
	} IpT_Acl_Pre_Override;

/* Data structure representing a single entry in prefix list */
typedef struct
	{
	InetT_Address			network;
	Boolean					action;
	int						net_length;
	int						ge_value;
	int						le_value;
	IpT_Acl_Pre_Override	override;
	} IpT_Acl_Pre_Entry;



/**************************************************************************************************************/
/********************************* Data types for AS Path Access Control Lists ********************************/
/**************************************************************************************************************/

typedef enum IpT_Acl_AS_Match_Condition
	{
	IpC_Path_Match_Condition_Contains = 1,
	IpC_Path_Match_Condition_StartsWith,
	IpC_Path_Match_Condition_EndsWith,
	IpC_Path_Match_Condition_NotSet
	} IpT_Path_Match_Condition;

extern  const char*		as_path_match_array [];

typedef struct IpT_Acl_AS_Path_Term
	{
	Boolean						action;
	char*						match_expression;
	} IpT_Acl_AS_Path_Term;


/**************************************************************************************************************/
/************************************** Data types for Community Control Lists ********************************/
/**************************************************************************************************************/


typedef enum IpT_Acl_Comm_Type
	{
	IpC_Acl_Comm_Type_Standard = 0,
	IpC_Acl_Comm_Type_Expanded 
	} IpT_Acl_Comm_Type;

typedef enum
	{
	IpC_Ext_Comm_Type_IP_Addr = 1,
	IpC_Ext_Comm_Type_AS_Num
	} IpT_Ext_Comm_Type;


/* define a struct to hold a group in the community list.		*/
typedef struct IpT_Acl_Comm_Group
	{
	/* permit or deny							*/
	Boolean							permit;

	/* num of communities.						*/
	int								num_communities;

	/* array of community strings */
	char**						   	comm_str_array;

	/* type of community list */
	IpT_Acl_Comm_Type				comm_list_type;
	} IpT_Acl_Comm_Group;

/* IpT_Rte_Table_Lookup can have three different values depending on*/
/* what set clause is configured for the route maps. It can be:		*/
/* IpC_Bypass_Rte_Table_Lookup: If Rte map alter the out going 		*/
/* interface name or address. In this case there is no need to		*/
/* do a IP Cmn rte table lookup.									*/
/* IpC_Rte_Table_Lookup_Use_No_Defaults: If Rte map alter the 		*/
/* default out going interface name or address. In this case there	*/
/* is need to do a IP Cmn rte table lookup but if it return			*/
/* default or no rte then Rte map defaults will be used				*/
/* IpC_Rte_Table_Lookup: For regular IP Cmn rte table lookup		*/
typedef enum IpT_Rte_Table_Lookup
	{
	IpC_Rte_Table_Lookup 	= 0,
	IpC_Bypass_Rte_Table_Lookup = 1,
	IpC_Rte_Table_Lookup_Use_No_Defaults = 2
	} IpT_Rte_Table_Lookup;

/* Constants	*/
/* Flags to be passed to the Inet_Acl_Filter_Get function	*/
#define IPC_ACL_TYPE_EXT		(((OpT_uInt32) 1) << IpC_Acl_Type_Ext)
#define IPC_ACL_TYPE_IPV6_EXT	(((OpT_uInt32) 1) << IpC_Acl_Type_IPv6_Ext)
#define IPC_ACL_TYPE_PIX_EXT	(((OpT_uInt32) 1) << IpC_Acl_Type_Pix_Ext)
#define IPC_ACL_TYPE_ALL_EXT	(IPC_ACL_TYPE_EXT | IPC_ACL_TYPE_IPV6_EXT | IPC_ACL_TYPE_PIX_EXT)
#define IPC_ACL_TYPE_PRE		(((OpT_uInt32) 1) << IpC_Acl_Type_Pre)
#define IPC_ACL_TYPE_IPV6_PRE	(((OpT_uInt32) 1) << IpC_Acl_Type_IPv6_Pre)
#define IPC_ACL_TYPE_ALL_PRE	(IPC_ACL_TYPE_PRE | IPC_ACL_TYPE_IPV6_PRE)
#define IPC_ACL_TYPE_AS			(((OpT_uInt32) 1) << IpC_Acl_Type_AS)
#define IPC_ACL_TYPE_COMM		(((OpT_uInt32) 1) << IpC_Acl_Type_Comm)
#define IPC_ACL_TYPE_STD		(((OpT_uInt32) 1) << IpC_Acl_Type_Std)
#define IPC_ACL_TYPE_FW_FILTER	(((OpT_uInt32) 1) << IpC_Acl_Type_Fw_Filter)
#define IPC_ACL_TYPE_ALL		((OpT_uInt32) 0xffffffff)

/* Function Prototypes */

#define		Ip_Acl_Ext_Table_Create(acl_config_objid, iprmd_ptr)\
	        Ip_Acl_Table_Create(acl_config_objid, IpT_Acl_Type_Ext, iprmd_ptr)

#define		Ip_Acl_Pre_Table_Create(pre_config_objid, iprmd_ptr)\
			Ip_Acl_Table_Create(pre_config_objid, IpT_Acl_Type_Pre, iprmd_ptr)

#define		Inet_Acl_List_Get(_acl_table, _acl_name) \
				((IpT_Acl_List*) prg_string_hash_table_item_get ((_acl_table), (_acl_name)))

#define		Inet_Acl_Prefix_Filter_List_Get(_iprmd_ptr, _name)	\
				(Inet_Acl_Filter_Get ((_iprmd_ptr), (_name), IPC_ACL_TYPE_ALL_PRE))

#define		Inet_Acl_Extended_Acl_List_Get(_iprmd_ptr, _name)	\
				(Inet_Acl_Filter_Get ((_iprmd_ptr), (_name), IPC_ACL_TYPE_ALL_EXT))

#define		Inet_Acl_Standard_Acl_List_Get(_iprmd_ptr, _name)	\
				(Inet_Acl_Filter_Get ((_iprmd_ptr), (_name), IPC_ACL_TYPE_ALL_STD))

/* The following function looks up a filter with the specified name.	*/
IpT_Acl_List*		Inet_Acl_Filter_Get (struct IpT_Rte_Module_Data* iprmd_ptr, char* filter_name,
						OpT_uInt32 filter_types);

/* The following functions apply an ACL to either a Packet, a route, or an IP Address */

IpT_Acl_Table*		Inet_Acl_Table_Create (Objid acl_config, IpT_Acl_Type type, struct IpT_Rte_Module_Data* iprmd_ptr);
#define Ip_Acl_Table_Create(acl_config, type, iprmd_ptr)	Inet_Acl_Table_Create (acl_config, type, iprmd_ptr)

Boolean				Inet_Acl_Apply_Packet (struct IpT_Rte_Module_Data* iprmd_ptr, IpT_Acl_List* acl_list_ptr,
						Packet* pkptr, InetT_Address* next_hop_ptr, int* out_iface_ptr,
						IpT_Rte_Table_Lookup* rt_lookup_ptr, const char* input_intf_name);

Boolean				Inet_Acl_Apply_Socket (struct IpT_Rte_Module_Data* iprmd_ptr, IpT_Acl_List* acl_list_ptr,
						IpT_Pkt_Socket_Info* socket_info_ptr, InetT_Address ip_address, InetT_Address* next_hop_ptr,
						int* out_iface_ptr, IpT_Rte_Table_Lookup* rt_lookup_ptr, const char* input_intf_name);

Boolean				Inet_Acl_Apply_Route (IpT_Acl_List* acl_list_ptr, InetT_Address dest_net,
						InetT_Subnet_Mask smask, IpT_Acl_Pre_Override* override);
#define	Ip_Acl_Apply_Route(_acl_list_ptr, _addr, _mask, _override)	Inet_Acl_Apply_Route ((_acl_list_ptr), \
						inet_address_from_ipv4_address_create (_addr), inet_smask_from_ipv4_smask_create (_mask), _override)

IpT_Acl_Result		Inet_Acl_Ext_Apply_Packet_Core (IpT_Acl_Table* acl_table, char* acl_label, Packet* pkt_ptr);
#define Inet_Acl_Ext_Apply_Packet (acl_table, acl_label, pkptr) \
					(Inet_Acl_Ext_Apply_Packet_Core (acl_table, acl_label, pkptr) == IpC_Acl_Result_Permit) ? OPC_TRUE:OPC_FALSE
#define	Ip_Acl_Ext_Apply_Packet(acl_table, acl_label, pkptr)	Inet_Acl_Ext_Apply_Packet (acl_table, acl_label, pkptr)

IpT_Acl_Result		Inet_Acl_Ext_List_Apply_Packet_Core (IpT_Acl_List* acl_list_ptr, Packet* pkt_ptr);
#define Inet_Acl_Ext_List_Apply_Packet(ext_acl_list, pkptr) \
					(Inet_Acl_Ext_List_Apply_Packet_Core(ext_acl_list, pkptr) == IpC_Acl_Result_Permit) ? OPC_TRUE:OPC_FALSE
#define	Ip_Acl_Ext_List_Apply_Packet(ext_acl_list, pkptr)	Inet_Acl_Ext_List_Apply_Packet (ext_acl_list, pkptr)

IpT_Acl_Result		Inet_Acl_Ext_List_Apply_Socket_Core (IpT_Acl_List* acl_list_ptr, IpT_Pkt_Socket_Info* socket_info_ptr); 
#define Inet_Acl_Ext_List_Apply_Socket(acl_list_ptr, socket_info_ptr) \
					(Inet_Acl_Ext_List_Apply_Socket_Core(acl_list_ptr, socket_info_ptr) == IpC_Acl_Result_Permit) ? OPC_TRUE:OPC_FALSE  


Boolean				Inet_Acl_Std_Apply_Packet (IpT_Acl_Table* acl_table, char* acl_label, Packet* pkptr);
#define	Ip_Acl_Std_Apply_Packet(acl_table, acl_label, pkptr)	Inet_Acl_Std_Apply_Packet (acl_table, acl_label, pkptr)

Boolean				Inet_Acl_Std_List_Apply_Packet (IpT_Acl_List* extended_acl_list, Packet* pkptr);
#define	Ip_Acl_Std_List_Apply_Packet(ext_acl_list, pkptr)	Inet_Acl_Std_List_Apply_Packet (ext_acl_list, pkptr)

Boolean				Inet_Acl_Std_List_Apply_Address (IpT_Acl_List* acl_list_ptr, InetT_Address ip_address);

Boolean				Inet_Acl_Fw_Filter_Apply_Socket (struct IpT_Rte_Module_Data* iprmd_ptr, IpT_Acl_List* acl_list_ptr,
						IpT_Pkt_Socket_Info* socket_info_ptr, InetT_Address* next_hop_ptr, int* out_iface_ptr,
						IpT_Rte_Table_Lookup* rt_lookup_ptr, const char* input_intf_name);

Boolean				Inet_Acl_Ext_Apply_Route  (IpT_Acl_Table* acl_table, char* acl_label, InetT_Address dest_net,  InetT_Subnet_Mask smask);
#define Ip_Acl_Ext_Apply_Route(acl_table, acl_label, dest_net, smask)	Inet_Acl_Ext_Apply_Route (acl_table, acl_label,\
						inet_address_from_ipv4_address_create (dest_net), inet_smask_from_ipv4_smask_create (smask))

Boolean				Inet_Acl_Ext_List_Apply_Route  (IpT_Acl_List* extended_acl_list, InetT_Address dest_net,  InetT_Subnet_Mask smask);
#define Ip_Acl_Ext_List_Apply_Route(ext_acl_list, dest_net, smask)	Inet_Acl_Ext_List_Apply_Route (ext_acl_list, \
						inet_address_from_ipv4_address_create (dest_net), inet_smask_from_ipv4_smask_create (smask))

Boolean				Inet_Acl_Ext_Apply_Address (IpT_Acl_Table* acl_table, char* acl_label, InetT_Address addr);
#define Ip_Acl_Ext_Apply_Address(acl_table, acl_label, addr)	Inet_Acl_Ext_Apply_Address (acl_table, acl_label, \
						inet_address_from_ipv4_address_create (addr))

Boolean				Inet_Acl_Std_Apply_Route  (IpT_Acl_Table* acl_table, char* acl_label, InetT_Address dest_net);
#define Ip_Acl_Std_Apply_Route(acl_table, acl_label, dest_net)	Inet_Acl_Std_Apply_Route (acl_table, acl_label,\
																	inet_address_from_ipv4_address_create (dest_net))

Boolean				Inet_Acl_Std_List_Apply_Route  (IpT_Acl_List* extended_acl_list, InetT_Address dest_net);
#define Ip_Acl_Std_List_Apply_Route(ext_acl_list, dest_net)	Inet_Acl_Std_List_Apply_Route (ext_acl_list, inet_address_from_ipv4_address_create (dest_net))

void   				Inet_Acl_Ext_Table_Print (IpT_Acl_Table* acl_table, const char* node_name);
#define Ip_Acl_Ext_Table_Print(acl_table, node_name)				Inet_Acl_Ext_Table_Print (acl_table, node_name)
		
void   				Inet_Acl_Std_Table_Print (IpT_Acl_Table* acl_table, const char* node_name);
#define Ip_Acl_Std_Table_Print(acl_table, node_name)				Inet_Acl_Std_Table_Print (acl_table, node_name)
		
void   				Inet_Acl_Pre_Table_Print (IpT_Acl_Table* acl_table, const char* node_name);
#define Ip_Acl_Pre_Table_Print(acl_table, node_name)				Inet_Acl_Pre_Table_Print (acl_table, node_name)

void 				Inet_Acl_Table_Print (IpT_Acl_Table* acl_table, IpT_Acl_Type acl_type, const char* node_name);
#define Ip_Acl_Table_Print(acl_table, acl_type, node_name)		Inet_Acl_Table_Print (acl_table, acl_type, node_name)

Boolean				Inet_Acl_Pre_Apply_Route (IpT_Acl_Table* acl_table, char* acl_label, InetT_Address addr,
 												InetT_Subnet_Mask mask, IpT_Acl_Pre_Override* override);
#define Ip_Acl_Pre_Apply_Route(acl_table, acl_label, addr, mask, override) Inet_Acl_Pre_Apply_Route (acl_table, \
	acl_label, inet_address_from_ipv4_address_create (addr), inet_smask_from_ipv4_smask_create (mask), override)

Boolean				Inet_Acl_Pre_List_Apply_Route (IpT_Acl_List* prefix_filter_list, InetT_Address addr,
 												InetT_Subnet_Mask mask, IpT_Acl_Pre_Override* override);
#define Ip_Acl_Pre_List_Apply_Route(prefix_filter, addr, mask, override) Inet_Acl_Pre_List_Apply_Route (prefix_filter, \
	inet_address_from_ipv4_address_create (addr), inet_smask_from_ipv4_smask_create (mask), override)

Boolean				Inet_Acl_Pre_List_Apply_Packet (IpT_Acl_List* prefix_filter_list, Packet* pkptr);

Boolean				Inet_Acl_Pre_List_Apply_Address (IpT_Acl_List* prefix_filter_ptr, InetT_Address addr);

Boolean				Ip_Acl_List_Comm_Apply_List (IpT_Acl_List* acl_list_ptr, List* comm_list, Boolean exact);

Boolean				Ip_Acl_As_Apply_Path (IpT_Acl_Table* acl_table, char* acl_label, List* as_list);

Boolean				Ip_Acl_List_As_Apply_Path (IpT_Acl_List* acl_list_ptr, List* as_list);

IpT_Acl_Filter_Info*	Inet_Acl_Filter_Read (struct IpT_Rte_Module_Data* iprmd_ptr, Objid rte_filter_objid, IpT_Acl_Filter_Info* rtr_info_ptr);
#define Ip_Acl_Filter_Read(_iprmd_ptr, rte_filter_objid, rtr_info_ptr)		Inet_Acl_Filter_Read (_iprmd_ptr, rte_filter_objid, rtr_info_ptr)

OpT_uInt64			ip_acl_comm_number_create (const char* community_number_str, Boolean* error_ptr);

IpT_Acl_Table*		ip_acl_fw_filter_table_create (struct IpT_Rte_Module_Data* iprmd_ptr);

void				ip_acl_ext_addr_pair_print (char* addr_pair_str, const IpT_Acl_Ext_Addr_Pair* addr_pair_ptr);

void				ip_acl_ext_port_info_print (const char* port_field_str, IpT_Acl_Ext_Port* port_ptr);

Boolean				Inet_Acl_Std_Apply_Address (IpT_Acl_List* acl_list_ptr, InetT_Address dest_net, 
										IpT_Address* ip_addr_ptr, IpT_Address* mask_ptr);


OpT_uInt64			ip_acl_comm_number_from_string_create (const char* comm_str, Boolean is_rt, Boolean* error_ptr);

void*				ip_acl_list_create (char* list_id, int list_size, IpT_Acl_Type type);

IpT_Acl_Comm_Group*	ip_acl_comm_entry_create (void);

char*				ip_acl_comm_num_to_string (OpT_uInt64 comm_number);

Compcode			ip_acl_comm_str_parse (IpT_Acl_Comm_Group* comm_group_ptr, char* comm_number_list_str);

void				ip_acl_comm_list_print (IpT_Acl_List* acl_list_ptr);

/* MSVC does not like ULL suffix. Linux needs it. .NET does not mind it.	*/
#ifdef HOST_PC_INTEL_WIN32
	#define ZERO_HEX_64BIT				0x0000000000000000
	#define	EIGHT_HEX_64BIT				0x00000000000000FF
	#define SIXTEEN_HEX_64BIT			0x000000000000FFFF
	#define THIRTY_TWO_HEX_64BIT		0x00000000FFFFFFFF
	#define EXT_COMM_FLAG_64BIT			0xFFFFFFFF00000000
	#define RT_EXT_COMM_FLAG_64BIT		0x0002000000000000
#else
	#define ZERO_HEX_64BIT				0x0000000000000000ULL
	#define	EIGHT_HEX_64BIT				0x00000000000000FFULL
	#define SIXTEEN_HEX_64BIT			0x000000000000FFFFULL
	#define THIRTY_TWO_HEX_64BIT		0x00000000FFFFFFFFULL
	#define EXT_COMM_FLAG_64BIT			0xFFFFFFFF00000000ULL
	#define RT_EXT_COMM_FLAG_64BIT		0x0002000000000000ULL
#endif

#define 			IP_ACL_EXT_COMM_TYPE_GET(ext_comm)			((OpT_uInt8) ((ext_comm >> 56) & EIGHT_HEX_64BIT))
#define				IP_ACL_EXT_COMM_ADMIN_NUM_GET(ext_comm)		((OpT_uInt32) ((ext_comm >> 16) & THIRTY_TWO_HEX_64BIT))
#define				IP_ACL_EXT_COMM_ASSGN_NUM_GET(ext_comm)		((OpT_uInt16) ((ext_comm) & SIXTEEN_HEX_64BIT))
#define				IP_ACL_STD_COMM_ASSGN_NUM_GET(comm_num)		((OpT_uInt16) ((comm_num) & SIXTEEN_HEX_64BIT))
#define				IP_ACL_STD_COMM_ADMIN_NUM_GET(comm_num)		((OpT_uInt16) ((comm_num >> 16) & SIXTEEN_HEX_64BIT))

/* Standard communities have the first 32 (MSB) bits set to zero.	*/	
#define				IP_ACL_COMM_IS_EXT(ext_comm)				((ext_comm & EXT_COMM_FLAG_64BIT) != ZERO_HEX_64BIT) 

/* Standard well-known communities have first 32 bits set to zero and the next 16 set to FFFF.	*/
#define 			IP_ACL_COMM_IS_STD_WELLKNOWN(comm_num)	(!IP_ACL_COMM_IS_EXT(comm_num) && (IP_ACL_STD_COMM_ADMIN_NUM_GET(comm_num) == 0xFFFF))
/* Route targets have the second octet set to 2.	*/
#define 			IP_ACL_COMM_IS_RT_EXT(ext_comm)				((ext_comm & RT_EXT_COMM_FLAG_64BIT) == RT_EXT_COMM_FLAG_64BIT)

Boolean				ip_acl_ext_apply_object (IpT_Acl_Ext_Object_Group* object_group_ptr, InetT_Address addr, int protocol,
									int port, int call_count); 

/* API for CheckPoint Firewall - In CheckPoint each statement is a seperate ACL */
IpT_Acl_Result		Inet_Acl_Firewall_Rules_Apply_Packet (List* extended_acl_list, Packet* pkptr, IpT_Acl_List **match_acl_ptr);

IpT_Acl_List*		ip_pix_get_acl_from_network_object_group (IpT_Acl_Ext_Object_Group *object_group_ptr, Boolean map_to_source);

struct BgpT_Community_List;

void				ip_acl_bgp_comm_list_print (struct BgpT_Community_List* comm_list_ptr);

char*				ip_acl_regexp_cisco_to_standard_convert (const char * regexp);


#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif /* for _IP_ACL_SUPPORT_H_INCL_ */

