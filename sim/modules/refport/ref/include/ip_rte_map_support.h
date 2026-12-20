/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/ip_rte_map_support.h (15942 bytes). Not our work. Used under the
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

#ifndef _IP_RTE_MAP_SUPPORT_H_INCL_
#define _IP_RTE_MAP_SUPPORT_H_INCL_

/** Include directives.					**/
#include <opnet.h>
#include <ip_acl_support.h>
#include <oms_sv.h>
#include <dci_policy.h>

#if defined (__cplusplus)
extern "C" {
#endif

/******* SYMBOLIC CONSTANTS ****/

#define	IPC_RTE_MAP_STR_LEN	50

#define IPC_MAX_AS_NUMBER	65535

typedef enum IpT_Rte_Map_Type
	{
	IpC_Rte_Map_Type_Route_Map,
	IpC_Rte_Map_Type_Firewall_Filter,
	IpC_Rte_Map_Type_RPL,
	IpC_Rte_Map_Num_Types /* Keep last */
	} IpT_Rte_Map_Type;

typedef int IpT_Rte_Map_Community_Number;

typedef enum IpT_Rte_Map_Metric_Comp
	{
	IpC_Rte_Map_Metric_Comp_Band = 0,
	IpC_Rte_Map_Metric_Comp_Delay,
	IpC_Rte_Map_Metric_Comp_Rel,
	IpC_Rte_Map_Metric_Comp_Load,
	IpC_Rte_Map_Metric_Comp_MTU
	} IpT_Rte_Map_Metric_Comp;


typedef enum IpT_Rte_Map_Route_Type
	{
	IpC_Rte_Map_Route_Type_Int,
	IpC_Rte_Map_Route_Type_Ext
	} IpT_Rte_Map_Route_Type;

/* List of constants used with setting up route maps and other policy 	*/
/* information.															*/
typedef enum IpT_Rte_Map_Match_Prop
	{
	IpC_Rte_Map_Match_Property_None 			= 0,
	IpC_Rte_Map_Match_Property_IpAddress 		= 1,
	IpC_Rte_Map_Match_Property_AsPath 			= 2,
	IpC_Rte_Map_Match_Property_Community 		= 3,
	IpC_Rte_Map_Match_Property_Path_Length 		= 4,
	IpC_Rte_Map_Match_Property_MED 				= 5,
	IpC_Rte_Map_Match_Property_Next_Hop 		= 6,
	IpC_Rte_Map_Match_Property_Origin 			= 7,
	IpC_Rte_Map_Match_Property_Route_Type 		= 8,
	IpC_Rte_Map_Match_Property_Redist_Protocol	= 9,
	IpC_Rte_Map_Match_Property_Route_Tag 		= 10,
	IpC_Rte_Map_Match_Property_Metric 			= 11,
	IpC_Rte_Map_Match_Property_LSA_Type			= 12,
	IpC_Rte_Map_Match_Property_Packet_Length 	= 13,
	IpC_Rte_Map_Match_Property_Source_IpAddress = 14,
	IpC_Rte_Map_Match_Property_Dest_IpAddress 	= 15,
	IpC_Rte_Map_Match_Property_NA				= 16,
	IpC_Rte_Map_Match_Property_Source_Port 		= 17,
	IpC_Rte_Map_Match_Property_Dest_Port 		= 18,
	IpC_Rte_Map_Match_Property_Tos 				= 19,
	IpC_Rte_Map_Match_Property_Precedence 		= 20,
	IpC_Rte_Map_Match_Property_Neighbor			= 21,
	IpC_Rte_Map_Match_Property_Interface		= 22,
	IpC_Rte_Map_Match_Property_Dest_Mac         = 30,
	IpC_Rte_Map_Match_Property_Dscp             = 31,
	IpC_Rte_Map_Match_Property_Fragment_Offset  = 32,
	IpC_Rte_Map_Match_Property_Icmp_Code		= 33,
	IpC_Rte_Map_Match_Property_Icmp_Type		= 34,
	IpC_Rte_Map_Match_Property_Protocol 		= 35,
	IpC_Rte_Map_Match_Property_Fragment_Flags	= 36,
	IpC_Rte_Map_Match_Property_Ip_Options		= 37,
	IpC_Rte_Map_Match_Property_Tcp_Flags		= 38,
	IpC_Rte_Map_Match_Property_Keyword			= 39,
	IpC_Rte_Map_Match_Property_Port             = 40,
	IpC_Rte_Map_Match_Property_Source_Mac       = 41
	} IpT_Rte_Map_Match_Prop;

extern const char* match_prop_array [];

/* Ways the the value of the specified attribute can to match the 		*/
/* policy information													*/
typedef enum IpT_Rte_Map_Match_Cond
	{
	IpC_Rte_Map_Match_Condition_Equals = 0 ,
	IpC_Rte_Map_Match_Condition_Contains = 1,
	IpC_Rte_Map_Match_Condition_StartsWith = 2,
	IpC_Rte_Map_Match_Condition_EndsWith = 3,
	IpC_Rte_Map_Match_Condition_IsOneOf = 4,
	IpC_Rte_Map_Match_Condition_IsNotOneOf = 5,
	IpC_Rte_Map_Match_Condition_Ext_Acl = 6,
	IpC_Rte_Map_Match_Condition_Path_List = 7,
	IpC_Rte_Map_Match_Condition_Comm_List = 8,
	IpC_Rte_Map_Match_Condition_Prefix_List = 9, 
	IpC_Rte_Map_Match_Condition_Less_Than = 10,
	IpC_Rte_Map_Match_Condition_Greater_Than = 11, 
	IpC_Rte_Map_Match_Condition_Not_Equals = 12,
	IpC_Rte_Map_Match_Condition_Pre_or_Acc_List = 13
	} IpT_Rte_Map_Match_Cond;

extern const char* match_cond_array [];

/* Constants that define the attribute whose value could be changed		*/
/* based on the policy.													*/
typedef enum IpT_Rte_Map_Set_Attr
	{
	IpC_Rte_Map_Set_Attr_None 				= 0,
	IpC_Rte_Map_Set_Attr_LocalPref 			= 1,
	IpC_Rte_Map_Set_Attr_Med 				= 2,
	IpC_Rte_Map_Set_Attr_Metric 			= 3,
	IpC_Rte_Map_Set_Attr_Community 			= 4,
	IpC_Rte_Map_Set_Attr_Next_Hop 			= 5,
	IpC_Rte_Map_Set_Attr_Origin 			= 6,
	IpC_Rte_Map_Set_Attr_Weight				= 7,
	IpC_Rte_Map_Set_Attr_Route_Tag 			= 8,
	IpC_Rte_Map_Set_Attr_Interface 			= 9,
	IpC_Rte_Map_Set_Attr_IP_Precedence 		= 10,
	IpC_Rte_Map_Set_Attr_IP_ToS 			= 11,
	IpC_Rte_Map_Set_Attr_IP_Source 			= 12,
	IpC_Rte_Map_Set_Attr_IP_Destination 	= 13,
	IpC_Rte_Map_Set_Attr_IP_Source_Port 	= 14,
	IpC_Rte_Map_Set_Attr_IP_Dest_Port 		= 15,
	IpC_Rte_Map_Set_Attr_Metric_Type 		= 16,
	IpC_Rte_Map_Set_Attr_AsPath 			= 17,
	IpC_Rte_Map_Set_Attr_Igrp_Eigrp_Metric 	= 18,
	IpC_Rte_Map_Set_Attr_Default_Next_Hop 	= 19,
	IpC_Rte_Map_Set_Attr_Default_Interface 	= 20,
	IpC_Rte_Map_Set_Attr_Dscp				= 21,
	IpC_Rte_Map_Set_Attr_Forwarding_Class	= 30,
	IpC_Rte_Map_Set_Attr_Loss_Priority		= 31,
	IpC_Rte_Map_Set_Attr_Policer			= 32,
	IpC_Rte_Map_Set_Attr_IpSec_sa			= 33,
	IpC_Rte_Map_Set_Attr_Syslog				= 34,
	IpC_Rte_Map_Set_Attr_Sample				= 35,
	IpC_Rte_Map_Set_Attr_Count				= 36,
	IpC_Rte_Map_Set_Attr_Log				= 37
	} IpT_Rte_Map_Set_Attr;

extern const char* set_attr_array [];

/* Constants that define the various set operations possible in a route map	*/
typedef enum IpT_Rte_Map_Set_Oper
	{
	IpC_Rte_Map_Set_Oper_SetAs,
	IpC_Rte_Map_Set_Oper_AddTo,
	IpC_Rte_Map_Set_Oper_SubtractFrom,
	IpC_Rte_Map_Set_Oper_Prepend
	} IpT_Rte_Map_Set_Oper;

extern const char* set_oper_array [];

typedef enum IpT_Rte_Map_Action
	{
	IpC_Rte_Map_No_Action = -1,
	IpC_Rte_Map_Permit = 0,
	IpC_Rte_Map_Deny,
	IpC_Rte_Map_Next_Term,
	IpC_Rte_Map_Next_Map,
	IpC_Rte_Map_Accept = 5,
	IpC_Rte_Map_Discard,
	IpC_Rte_Map_Reject
	} IpT_Rte_Map_Action;

/* If multiple prefix filters/access lists are specified in the		*/
/* same Match condition, they will be stored in an array. The		*/
/* structure below represents one element in the array.				*/

/* The filter_ptr element might point to an access list, a prefix	*/
/* list, an as path list or a community list depending on the		*/
/* match property.													*/
typedef struct IpT_Rte_Map_Filter_Table_Entry
	{
	char*					filter_name;
	IpT_Acl_List*			filter_ptr;
	} IpT_Rte_Map_Filter_Table_Entry;

typedef struct IpT_Address_And_Mask
	{
	Boolean				except;
	IpT_Address_Range	address_range;
	} IpT_Address_And_Mask;

/* Structure to store the entire array.								*/
typedef struct IpT_Rte_Map_Value_Array
	{
	int								num_entries;
	union
		{
		IpT_Rte_Map_Filter_Table_Entry*	filter_array;
		IpT_Address_And_Mask*			match_address;
		OmsT_Sv_Range*					number_range_array;
		} value_array;
	} IpT_Rte_Map_Value_Array;

extern const char* term_action_array [];

/********* DATA TYPES *********/

typedef struct
	{
	IpT_Rte_Map_Match_Prop	match_property;
	IpT_Rte_Map_Match_Cond	match_condition;

	union
		{
		int							match_int;
		char*						match_str;
		IpT_Rte_Map_Value_Array		match_value_array;
		} match_term;
	
	} IpT_Rte_Map_Match_Info;

typedef struct
	{
	IpT_Rte_Map_Set_Attr	set_attr;
	IpT_Rte_Map_Set_Oper	set_oper;
	void*					set_value_ptr;
	} IpT_Rte_Map_Set_Info;

/* Represent the table of all Route Maps */
typedef PrgT_String_Hash_Table		IpT_Rte_Map_Table;

typedef struct IpT_Rte_Map_Term
	{
	char*					term_name;
	IpT_Rte_Map_Match_Info*	match_info_array;
	IpT_Rte_Map_Set_Info*	set_info_array;
	IpT_Rte_Map_Action		action;
	int						match_info_size;
	int						set_info_size;
	} IpT_Rte_Map_Term;

typedef struct IpT_Rte_Map_Entry
	{
	char*				label;
	IpT_Rte_Map_Term**	term_array;
	int					term_size;
	char*				next_label;
	} IpT_Rte_Map_Entry;

/* Structure to store the AS number list to be prepended in an AS path	*/
/* Prepend statement.													*/
typedef struct IpT_Rte_Map_AsPath_List
	{
	int			num_as_numbers;
	int*		as_number_array;
	} IpT_Rte_Map_AsPath_List;

typedef struct IpT_Rte_RPL_Entry
	{
	const char*		name;
	PrgT_List*		params_lptr;
	} IpT_Rte_RPL_Entry;

typedef struct IpT_Rte_Policy
	{
	IpT_Rte_Map_Type 	type;
	union
		{
		IpT_Rte_Map_Entry*	rte_map_entry_ptr;
		IpT_Rte_RPL_Entry*	rpl_entry_ptr;
		} value;	
	}IpT_Rte_Policy;

typedef struct IpT_Rte_RPL_State 
	{
	struct IpT_Rte_Module_Data*	iprmd_ptr;
	int							src_proto;
	int							dest_proto;
	int							is_edited;
	int							is_redist;
	void*						orig_entry_ptr;
	void*						new_entry_ptr;
	void*						protocol_state;
	} IpT_Rte_RPL_State;

typedef void (*IpT_Rte_Entry_Print_Proc) (void *);

/* This function will take a routing protocol entry, a Set Attribute,	*/
/* a Set Operation, and a value and apply the value to the route entry	*/
/* with respect to the attribute and operation provided.				*/
typedef Compcode	(* IpT_Rte_Map_Entry_Alter_Proc) (void*, int, int, const void*);
	
/* This function takes the routing protocol entry and Match property */
/* and returns a pointer to the information requested, the information returned */
/* is dependent on the the type of information requested.						*/
typedef void*	(* IpT_Rte_Map_Entry_Access_Proc) (void*, int);

/* This function takes the routing protocol entry, Match property 				*/
/* And other match tables. Finds a match and return Boolean resulting on match	*/
typedef Boolean	(* IpT_Rte_Map_Entry_Match_Proc) (void*, IpT_Rte_Map_Match_Info*, 
													IpT_Acl_Table*, IpT_Acl_Table*, 
													IpT_Acl_Table*, IpT_Acl_Table*, 
													IpT_Acl_Pre_Override*);

/* This function will take a Packet ptr, a Set Attribute,				*/
/* a Set Operation, and a value and apply the value to the packet		*/
/* with respect to the attribute and operation provided.				*/
typedef Compcode	(* IpT_Rte_Map_Packet_Alter_Proc) (Packet*, int, int, const void*, 
															struct IpT_Rte_Module_Data*, InetT_Address*, int*, 
															IpT_Rte_Table_Lookup*, char* rte_map_name, const char* iface_name_str);
	
/* This function takes the Packet Ptr, Match property 				*/
/* And other match tables. Finds a match and return Boolean resulting on match	*/
typedef Boolean	(* IpT_Rte_Map_Packet_Match_Proc) (Packet*, IpT_Rte_Map_Match_Info*, 
													IpT_Acl_Table*);

/* This structure holds the functions for each routing protocol that will allow */
/* an external file to access information about a specific route entry			*/
typedef struct IpT_Rte_Map_Access
	{
	IpT_Rte_Map_Entry_Access_Proc	rip_access_proc;
	IpT_Rte_Map_Entry_Access_Proc	bgp_access_proc;
	IpT_Rte_Map_Entry_Access_Proc	ospf_access_proc;
	IpT_Rte_Map_Entry_Access_Proc	igrp_access_proc;
	IpT_Rte_Map_Entry_Access_Proc	eigrp_access_proc;
	} IpT_Rte_Map_Access;

/* This structure holds the functions for each routing protocol that will allow */
/* an external file to Match information about a specific route entry			*/
typedef struct IpT_Rte_Map_Match
	{
	IpT_Rte_Map_Entry_Match_Proc	rip_match_proc;
	IpT_Rte_Map_Entry_Match_Proc	bgp_match_proc;
	IpT_Rte_Map_Entry_Match_Proc	ospf_match_proc;
	IpT_Rte_Map_Entry_Match_Proc	igrp_match_proc;
	IpT_Rte_Map_Entry_Match_Proc	eigrp_match_proc;
	} IpT_Rte_Map_Match;

/********* PROTOTYPES *********/
IpT_Rte_Map_Table*	Ip_Rte_Map_Table_Create (struct IpT_Rte_Module_Data* iprmd_ptr, Objid rte_map_config_objid, IpT_Rte_Map_Type rte_map_type);
void				Ip_Rte_Map_Table_Print (IpT_Rte_Map_Table* rte_map_table, char* name_str);

Boolean		Ip_Rte_Map_To_Route_Apply (IpT_Rte_Map_Table* rte_map_table, IpT_Rte_Map_Entry* rte_map_entry_ptr, void* orig_entry_ptr, void* new_entry_ptr,
					Boolean redist, IpT_Acl_Table* path_list_table, IpT_Acl_Table* comm_list_table, IpT_Acl_Table* ext_acl_table,
					IpT_Acl_Table* prefix_table, int src_proto, int dest_proto, Boolean* is_edited);

IpT_Rte_Map_Action	Ip_Rte_Map_To_Route_Apply_Core (IpT_Rte_Map_Table* rte_map_table, IpT_Rte_Map_Entry* rte_map_entry_ptr, void* orig_entry_ptr, void* new_entry_ptr,
					Boolean redist, IpT_Acl_Table* path_list_table, IpT_Acl_Table* comm_list_table, IpT_Acl_Table* ext_acl_table,
					IpT_Acl_Table* prefix_table, int src_proto, int dest_proto, Boolean* is_edited);

Boolean		Ip_Rte_Map_Packet_Apply (struct IpT_Rte_Module_Data* iprmd_ptr, char* rte_map_name, Packet* pkt_ptr,
							IpT_Rte_Map_Packet_Match_Proc packet_match_proc, 
							IpT_Rte_Map_Packet_Alter_Proc packet_alter_proc,
						   	InetT_Address* next_hop_ptr, int* out_iface_ptr, IpT_Rte_Table_Lookup* rt_lookup_ptr,
							const char* iface_name_str);

Boolean		ip_rte_support_packet_match (Packet* pkt_ptr, IpT_Rte_Map_Match_Info* match_info_ptr, 
								IpT_Acl_Table* acl_table);

Compcode	ip_rte_support_packet_alter (Packet* pkt_ptr, int set_attr, int set_oper, 
												const void* value_ptr, struct IpT_Rte_Module_Data* iprmd_ptr, 
												InetT_Address* next_hop_ptr, int* out_iface_ptr, 
												IpT_Rte_Table_Lookup* rt_lookup_ptr, char* rte_map_name, const char* iface_name_str);

Boolean		inet_rte_map_ip_address_match (InetT_Address ip_address, InetT_Subnet_Mask subnet_mask,
				IpT_Rte_Map_Match_Info* match_info_ptr, IpT_Acl_Pre_Override* override);
#define		ip_rte_map_ip_address_match(_addr, _mask, _match_info_ptr, _override)	inet_rte_map_ip_address_match \
				(inet_address_from_ipv4_address_create(_addr), inet_smask_from_ipv4_smask_create (_mask), (_match_info_ptr), (_override))

Boolean		ip_rte_map_ip_address_packet_match (IpT_Pkt_Socket_Info* socket_info_ptr,
				IpT_Rte_Map_Match_Info* match_info_ptr);

IpT_Rte_Map_Entry*	Ip_Rte_Map_From_Label_Get 
						(IpT_Rte_Map_Table* rte_map_table_ptr, const char* rte_map_label);

Boolean		Ip_Rte_Map_Has_Set_Metric_Statement (IpT_Rte_Map_Entry* rte_map_entry_ptr);

void		ip_rte_map_callbacks_register (int proto, IpT_Rte_Map_Entry_Match_Proc match_proc, IpT_Rte_Map_Entry_Alter_Proc alter_proc);
void		ip_rte_rpl_callbacks_register (int proto, DciT_Policy_Match_Callback match_proc, DciT_Policy_Set_Callback set_proc);
void		ip_rte_print_proc_register (int proto, IpT_Rte_Entry_Print_Proc print_proc);

IpT_Rte_Policy*	Ip_Rte_Policy_Info_Get (const char* policy_name, struct IpT_Rte_Module_Data* iprmd_ptr);

void		Ip_Rte_Policy_Info_Print (IpT_Rte_Policy* policy_ptr);

Boolean		Ip_Rte_Policy_Apply (struct IpT_Rte_Module_Data* iprmd_ptr, IpT_Rte_Policy* policy_ptr, void* orig_entry_ptr, void* new_entry_ptr,
					Boolean redist, int src_proto, int dest_proto, Boolean* is_edited,
					void* protocol_state);	

IpT_Rte_Map_Action	Ip_Rte_Policy_Apply_Core (struct IpT_Rte_Module_Data* iprmd_ptr, IpT_Rte_Policy* policy_ptr, void* orig_entry_ptr, void* new_entry_ptr,
					Boolean redist, int src_proto, int dest_proto, Boolean* is_edited,
					void* protocol_state);	

Boolean		Ip_Rte_Policy_List_Apply (struct IpT_Rte_Module_Data* iprmd_ptr, List* policy_list_ptr, void* orig_entry_ptr, void* new_entry_ptr,
					Boolean redist, int src_proto, int dest_proto, Boolean* is_edited,
					void* protocol_state);	

Boolean		ip_rte_rpl_prefix_match (InetT_Address_Range* addr_range_ptr, PrgT_List* prefix_str_lptr);
Boolean		ip_rte_rpl_address_match (InetT_Address* addr_ptr, PrgT_List* prefix_str_lptr);
Boolean		ip_rte_rpl_integer_string_match (unsigned int incoming_value, DciT_Policy_Match_Condition cond, const char* match_value_str);


void				Ip_Rte_RPL_Match_Cond_To_String (char* str, DciT_Policy_Match_Condition);
void				Ip_Rte_RPL_Set_Oper_To_String (char* str, DciT_Policy_Set_Operation);
void				Ip_Rte_RPL_Property_To_String (char* str, DciT_Policy_Property);
void				Ip_Rte_RPL_Value_List_To_String (char* str, PrgT_List*);
void				Ip_Rte_RPL_Ret_Code_To_String (char* str, DciT_Policy_Ret_Code);	
	
IpT_Rte_Map_Entry*	Ip_Rte_Map_Entry_Default_Create (const char* name, IpT_Rte_Map_Action action);
IpT_Rte_Policy*		Ip_Rte_Policy_Default_Create (const char* name, IpT_Rte_Map_Action action);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif /* for _IP_RTE_MAP_SUPPORT_H_INCL_ */
