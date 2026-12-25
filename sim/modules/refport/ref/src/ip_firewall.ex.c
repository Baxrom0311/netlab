/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/ip/ip_firewall.ex.c (266348 bytes, 6575 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* ip_firewall.ex.c	*/
/* Support functions for IP Network Address Translation (NAT) and firewall (PIX) implementation.	*/

/****************************************/
/*		Copyright (c) 1987-2008			*/
/*	 	by OPNET Technologies, Inc.		*/
/*		(A Delaware Corporation)		*/
/*	7255 Woodmont Av., Suite 250  		*/
/*     Bethesda, MD 20814, U.S.A.       */
/*			All Rights Reserved.		*/
/****************************************/

#include "ip_firewall.h"
#include "ip_addr_v4.h"
#include "ip_rte_support.h"
#include "oms_string_support.h"	
#include "ip_acl_support.h" 
#include "oms_sv.h"
#include "ip_with_rip_v3.h"
#include "hsrp.h"
#include "mobile_ip_support.h"	
#include "mpls_ldp_support.h"

/* Constants.	*/
#define IpC_Nat_Mode_Static_Symbol_Map				1
#define IpC_Nat_Mode_Overload_Symbol_Map			2

#define IpC_Nat_Starting_Pat_Port					1024
#define IpC_Firewall_Port_Any						0
#define	IpC_Firewall_Port_Max						65535
#define IpC_Firewall_Protocol_Any					0

#define IPC_NAT_XLATE_TIMEOUT_SEC					300
#define IpC_Nat_Xlate_Expiry_Never					-1.0
#define IpC_Nat_Xlate_Expiry_Elapsed				-2.0
#define IPC_FIREWALL_TIME_INVALID					-1

#define IpC_Nat_Addr_Offset_Invalid					-1

#define IpC_Nat_Intf_Index_All						9999
#define IPC_NAT_INTF_STATUS_INSIDE					0
#define IPC_NAT_INTF_STATUS_OUTSIDE					1
#define IPC_NAT_INTF_STATUS_NA						2

#define IPC_PIX_SECURITY_LEVEL_MAX					100
#define IPC_PIX_SECURITY_LEVEL_SAME_AS_PARENT		-1

/* Enumerated Datatypes	*/

typedef enum IpT_Nat_Pool_Type
	{
	IpC_Nat_Pool_NAT,
	IpC_Nat_Pool_PAT
	} IpT_Nat_Pool_Type;

typedef enum IpT_Nat_Xlation_Mode
	{
	IpC_Nat_Xlation_Static,
	IpC_Nat_Xlation_Dynamic,
	IpC_Nat_Xlation_No_Nat		
	} IpT_Nat_Xlation_Mode;

typedef enum IpT_Nat_Orig_Pkt_Info_Type
	{
	IpC_Nat_Pkt_Info_Type_Addr,
	IpC_Nat_Pkt_Info_Type_ACL,
	IpC_Nat_Pkt_Info_Type_Route_Map
	} IpT_Nat_Orig_Pkt_Info_Type;

/* Structures	*/

typedef struct IpT_Nat_Pool_Set
	{
	List*	pool_lptr;
	} IpT_Nat_Pool_Set;

typedef struct IpT_Nat_Pool
	{
	IpT_Nat_Pool_Type 		type;
	Boolean					rotary;
	InetT_Address			min_addr;
	InetT_Address			max_addr;
	InetT_Address			next_addr;
	InetT_Subnet_Mask		smask;
	int						next_port;
	List*					free_elem_lptr;
	} IpT_Nat_Pool;

typedef struct IpT_Nat_Static_Addr_Range
	{
	InetT_Address_Range		addr_range;
	int						port;
	int						protocol;
	} IpT_Nat_Static_Addr_Range;

typedef struct IpT_Nat_Xlate_Element
	{
	InetT_Address					orig_addr;
	int								orig_port;
	InetT_Address					xlated_addr;
	int								xlated_port;
	InetT_Address					secondary_addr;
	int								secondary_port;
	int								protocol;								
	int								out_intf;
	double*							expiry_time_ptr; 		/* Forward and reverse translates point to the same time.	*/
	List*							parent_database_lptr; 	/* Pointer to the database that contains this translate.	*/
	struct IpT_Nat_Xlate_Element*	peer_xlate_ptr;			/* Pointer to the xlate in the reverse direction.			*/
	IpT_Nat_Pool*					pool_ptr;	
	IpT_Acl_List*					acl_ptr;
	char*							route_map_name;
	} IpT_Nat_Xlate_Element;

typedef struct IpT_Nat_Orig_Pkt_Addr_Info
	{
	IpT_Nat_Orig_Pkt_Info_Type	type;
	InetT_Address				addr;
	InetT_Subnet_Mask			smask;
	IpT_Acl_List*				acl_ptr;
	char*						route_map_name;
	} IpT_Nat_Orig_Pkt_Addr_Info;

typedef struct IpT_Nat_Orig_Pkt_Info
	{
	IpT_Nat_Orig_Pkt_Addr_Info*		src_info_ptr;
	IpT_Nat_Orig_Pkt_Addr_Info*		dest_info_ptr;
	OpT_Int32						protocol;
	OpT_Int32						src_port;
	OpT_Int32						dest_port;
	}IpT_Nat_Orig_Pkt_Info;

typedef struct IpT_Nat_Xlated_Pkt_Addr_Info
	{
	InetT_Address					addr;
	char*							pool_name;
	} IpT_Nat_Xlated_Pkt_Addr_Info;

typedef struct IpT_Nat_Xlated_Pkt_Info
	{
	IpT_Nat_Xlated_Pkt_Addr_Info*	src_info_ptr;
	IpT_Nat_Xlated_Pkt_Addr_Info*	dest_info_ptr;
	int								intf_index;	
	OpT_Int32						src_port;
	OpT_Int32						dest_port;
	} IpT_Nat_Xlated_Pkt_Info;

typedef struct IpT_Nat_Xlate_Config
	{
	char*						name;
	IpT_Nat_Orig_Pkt_Info*		orig_pkt_info_ptr;
	IpT_Nat_Xlated_Pkt_Info*	xlated_pkt_info_ptr;
	IpT_Nat_Xlation_Mode		mode;
	} IpT_Nat_Xlate_Config;

typedef struct IpT_Nat_Intf_Info
	{
	List**							xlations_lptr_array;	/* Translation configurations for source/dest address.	*/
	List**							xlate_database_lptr_array;	/* Active translations for source/dest address.			*/	
	int								status;
	char*							name;
	} IpT_Nat_Intf_Info;

typedef struct IpT_Nat_Info
	{
	PrgT_String_Hash_Table*		pool_set_htable_ptr;
	PrgT_String_Hash_Table*		intf_info_htable_ptr;
	PrgT_String_Hash_Table*		xlate_config_htable_ptr;
	double						xlate_timeout_sec;
	/* CheckPoint Specific - List of device level xlations 	*/
	List*						static_xlations_lptr;	
	/* IOS specific global: inside, outside translations	*/
	List*						inside_dest_static_xlations_lptr;
	List*						outside_dest_static_xlations_lptr;
	List**						inside_xlate_database_lptr_array;
	List**						outside_xlate_database_lptr_array; 

	int							max_xlates;
	int							num_xlates;
	int							outside_intf_index;
	Boolean						nat_on_client_side;		/* CheckPoint Specific */
	} IpT_Nat_Info;

/* PIX specific data structures.	*/

typedef enum IpT_Pix_Outbound_Apply_To
	{
	IpC_Pix_Outgoing_Src,
	IpC_Pix_Outgoing_Dest
	} IpT_Pix_Outbound_Apply_To;

typedef enum IpT_Pix_Outbound_Action
	{
	IpC_Pix_Outbound_Action_Permit = 1,
	IpC_Pix_Outbound_Action_Deny,
	IpC_Pix_Outbound_Action_Except
	} IpT_Pix_Outbound_Action;

typedef struct IpT_Pix_Outbound_Filter_Info
	{
	int									id;
	struct IpT_Pix_Outbound_Entry**		entry_array;
	OpT_uInt32							entry_array_size;	
	} IpT_Pix_Outbound_Filter_Info;

typedef struct IpT_Pix_Outbound_Entry
	{
	IpT_Pix_Outbound_Action				action;
	InetT_Address_Range					addr_range;
	int									min_port;
	int									max_port;
	int									protocol;
	struct IpT_Pix_Outbound_Entry**		except_array;
	OpT_uInt32							except_array_size;
	} IpT_Pix_Outbound_Entry;

typedef struct IpT_Pix_Intf_Info
	{
	IpT_Pix_Outbound_Filter_Info**		outgoing_dest_filter_array;
	IpT_Pix_Outbound_Filter_Info**		outgoing_src_filter_array;
	OpT_uInt32							dest_filter_array_size;
	OpT_uInt32							src_filter_array_size;
	OpT_uInt8							security_level;
	OpT_uInt8							verify_reverse_path;
	List*								inside_nets_lptr;	/* List of Network Objects behind this interface */
															/* Used in Anti-Spoof check for CheckPoint Firewall */
	} IpT_Pix_Intf_Info;
	
typedef struct IpT_Pix_Info
	{
	PrgT_String_Hash_Table*		intf_alias_htable_ptr;
	struct IpT_Pix_Intf_Info**	intf_info_array;
	int							outside_intf_index;
	List*						filter_in_lptr; /* List of IpT_Acl_List inbound packet filters at device level */
	List*						filter_out_lptr; /* List of IpT_Acl_List outbound packet filters at device level */
	} IpT_Pix_Info;

/* Data definitions.	*/
static Cmohandle nat_cmo_handle;
static Cmohandle pix_cmo_handle;	
static Pmohandle nat_xlate_pmo_handle;
static Pmohandle nat_port_pmo_handle;

static Boolean	debug_mode;

#define LTRACE_NAT_CONFIG_ACTIVE    (debug_mode && (op_prg_odb_ltrace_active ("ip_nat") || op_prg_odb_ltrace_active ("ip_nat_config")))
#define LTRACE_NAT_ACTIVE 			(debug_mode && op_prg_odb_ltrace_active ("ip_nat"))
#define LTRACE_NAT_XLATE_ACTIVE		(debug_mode && (op_prg_odb_ltrace_active ("ip_nat") || op_prg_odb_ltrace_active ("ip_nat_xlate")))

/* Internally Callable Procedures	*/
static PrgT_String_Hash_Table*				ip_nat_pool_info_read (Objid nat_config_objid, IpT_Rte_Module_Data* iprmd_ptr, PrgT_String_Hash_Table* intf_alias_htable_ptr);
static void									ip_nat_address_range_parse (char* addr_str, InetT_Address* min_addr_ptr, InetT_Address* max_addr_ptr);
static PrgT_String_Hash_Table* 				ip_nat_xlate_config_read (Objid nat_config_objid, IpT_Rte_Module_Data* iprmd_ptr, PrgT_String_Hash_Table* intf_alias_htable_ptr);		
static IpT_Nat_Orig_Pkt_Info*				ip_nat_orig_pkts_config_read (Objid orig_pkts_objid, IpT_Rte_Module_Data* iprmd_ptr, int mode);
static IpT_Nat_Xlated_Pkt_Info*				ip_nat_xlated_pkts_config_read (Objid xlated_pkts_objid, IpT_Rte_Module_Data* iprmd_ptr, PrgT_String_Hash_Table* intf_alias_htable_ptr, int mode, const char* xlate_id_str);
/* static void									ip_nat_xlate_config_destroy (IpT_Nat_Xlate_Config *xlate_config_ptr);
static void									ip_nat_orig_pkt_info_destroy (IpT_Nat_Orig_Pkt_Info *orig_pkt_info_ptr);
static void									ip_nat_orig_pkt_addr_info_destroy (IpT_Nat_Orig_Pkt_Addr_Info *orig_pkt_addr_info_ptr);
static void 								ip_nat_xlated_pkt_info_destroy (IpT_Nat_Xlated_Pkt_Info *xlated_pkt_info_ptr);
static void 								ip_nat_xlated_pkt_addr_info_destroy (IpT_Nat_Xlated_Pkt_Addr_Info *xlated_pkt_addr_info_ptr);*/
static PrgT_String_Hash_Table*				ip_nat_intf_info_read (Objid nat_config_objid, PrgT_String_Hash_Table* xlation_config_htable_ptr, IpT_Rte_Module_Data* iprmd_ptr);
static List*								ip_nat_applied_xlate_info_read (Objid nat_config_objid, IpT_Rte_Module_Data* iprmd_ptr, PrgT_String_Hash_Table* xlation_config_htable_ptr);
static IpT_Nat_Intf_Info*					ip_nat_per_intf_config_read (Objid intf_info_objid, PrgT_String_Hash_Table* xlation_config_htable_ptr, 
												PrgT_String_Hash_Table* intf_info_htable_ptr, int intf_index, IpT_Rte_Module_Data* iprmd_ptr);
static IpT_Nat_Xlate_Element*				ip_nat_xlate_database_lookup (List* xlate_dbase_lptr, IpT_Pkt_Socket_Info* socket_info_ptr, int in_intf, int out_intf, IpT_Nat_Hdr_Fd fd, IpT_Rte_Module_Data* iprmd_ptr);
static IpT_Nat_Xlate_Element*				ip_nat_xlate_create_from_config (IpT_Pkt_Socket_Info* socket_info_ptr, List* xlate_config_lptr, int in_intf, int out_intf, IpT_Nat_Hdr_Fd fd,
												IpT_Rte_Module_Data* iprmd_ptr, char* err_msg, Boolean* xlate_match_found_ptr, IpT_Nat_Xlate_Element** src_xlate_ptr);
static void									ip_nat_xlate_apply (Packet* pkptr, IpT_Pkt_Socket_Info* socket_info_ptr, IpT_Nat_Xlate_Element* xlate_ptr, IpT_Nat_Hdr_Fd fd, IpT_Rte_Module_Data* iprmd_ptr);
static Boolean 								ip_nat_orig_pkt_info_match (IpT_Nat_Orig_Pkt_Info* orig_pkt_info_ptr, IpT_Pkt_Socket_Info* socket_info_ptr, IpT_Rte_Module_Data* iprmd_ptr, 
												IpT_Nat_Hdr_Fd fd, Boolean addr_only);
static IpT_Nat_Xlate_Element*				ip_nat_xlate_create (IpT_Nat_Xlate_Config* xlate_config_ptr, IpT_Pkt_Socket_Info* socket_info_ptr, IpT_Nat_Info* nat_info_ptr, int in_intf, int out_intf, 
												IpT_Nat_Hdr_Fd fd, Boolean match_both, char* err_msg);
static IpT_Nat_Xlate_Element*				ip_nat_xlate_from_pool_set_create (char* pool_name, IpT_Pkt_Socket_Info* socket_info_ptr, IpT_Nat_Info* nat_info_ptr, IpT_Nat_Hdr_Fd fd, 
												int in_intf, int out_intf, Boolean match_both, char* err_msg);
static IpT_Nat_Xlate_Element*				ip_nat_xlate_from_pool_create (IpT_Nat_Pool_Set* pool_set_ptr, IpT_Pkt_Socket_Info* socket_info_ptr, int in_intf, Boolean use_nat_and_pat, IpT_Nat_Hdr_Fd fd, Boolean match_both);
static IpT_Nat_Xlate_Element*				ip_nat_xlate_from_static_config_create (IpT_Nat_Xlate_Config* config_ptr, IpT_Pkt_Socket_Info* socket_info_ptr, IpT_Nat_Hdr_Fd fd, 
												int in_intf, Boolean match_both, char* err_msg);
static void									ip_nat_xlate_database_clean (int intf_index, IpT_Nat_Info* nat_info_ptr, IpT_Nat_Hdr_Fd fd);
static Boolean								ip_nat_addr_in_pool_check (IpT_Nat_Pool_Set* pool_set_ptr, IpT_Pkt_Socket_Info* socket_info_ptr);
static void									ip_nat_xlate_elem_destroy (IpT_Nat_Xlate_Element* xlate_ptr, Boolean destroy_time);
static IpT_Nat_Xlate_Element*				ip_nat_xlate_element_alloc (Boolean fwd_xlate);
static IpT_Nat_Xlate_Element*				ip_nat_xlate_build (IpT_Pkt_Socket_Info* socket_info_ptr, InetT_Address* addr_ptr, int port, 
												int protocol, IpT_Nat_Hdr_Fd fd, int in_intf, IpT_Nat_Pool *pool_ptr, Boolean is_recycled, Boolean match_both);	
static Boolean 								ip_nat_orig_pkt_addr_info_match (IpT_Nat_Orig_Pkt_Addr_Info* addr_info_ptr, 
												IpT_Pkt_Socket_Info *socket_info_ptr, IpT_Nat_Hdr_Fd fd, IpT_Rte_Module_Data* iprmd_ptr);
static InetT_Address						ip_nat_addr_from_offset_get (int offset, InetT_Address* start_addr_ptr, InetT_Subnet_Mask  PRG_ARG_UNUSED (smask));
static int									ip_nat_offset_from_addr_get (InetT_Address* addr_ptr, InetT_Address* start_addr_ptr, InetT_Subnet_Mask PRG_ARG_UNUSED (smask));
static const char*							ip_nat_xlation_mode_name_get (IpT_Nat_Xlation_Mode mode);


EXTERN_C_BEGIN
int 										ip_nat_xlations_compare (const void* aptr, const void* bptr);
int											ip_pix_outbound_entry_compare (const void* aptr, const void* bptr);	
int											ip_pix_outbound_filter_info_compare (const void* aptr, const void* bptr);
PrgT_Compcode								ip_pix_vector_elem_destroy_dummy (void* elem_ptr);
void*										ip_pix_vector_elem_copy_dummy (void* elem_ptr);
EXTERN_C_END
	
static PrgT_String_Hash_Table*				ip_pix_outbound_config_read (Objid outbound_config_objid, IpT_Rte_Module_Data* iprmd_ptr);
static void									ip_pix_except_info_update (List* permit_deny_entry_lptr, List* except_lptr, int* last_permit_deny_entry_index_ptr);
static void									ip_pix_outbound_entry_list_to_array_convert (List* permit_deny_lptr, IpT_Pix_Outbound_Filter_Info* filter_info_ptr);	
static void									ip_pix_outbound_entry_destroy (IpT_Pix_Outbound_Entry *entry_ptr);
static void									ip_pix_outbound_filter_info_list_to_array_convert (List* outgoing_lptr, IpT_Pix_Outbound_Filter_Info*** filter_info_array_ptr, OpT_uInt32* array_size_ptr);
static IpT_Pix_Intf_Info*					ip_pix_per_intf_config_read (Objid intf_info_objid, PrgT_String_Hash_Table* outbound_filter_htable_ptr, IpT_Rte_Module_Data* iprmd_ptr);
static IpT_Pix_Intf_Info**					ip_pix_intf_info_read (IpT_Rte_Module_Data* iprmd_ptr, PrgT_String_Hash_Table* outbound_filter_htable_ptr,
												IpT_Intf_Name_Objid_Table_Handle intf_name_lookup_table);
static Boolean								ip_pix_outbound_apply_filter_array (IpT_Pkt_Socket_Info* socket_info_ptr, IpT_Pix_Outbound_Filter_Info** filter_array,
												int array_size, IpT_Pix_Outbound_Apply_To apply_to);
static Boolean								ip_pix_outbound_entry_match (IpT_Pkt_Socket_Info* socket_info_ptr, IpT_Pix_Outbound_Entry* entry_ptr, 
												IpT_Pix_Outbound_Apply_To apply_to);
static PrgT_String_Hash_Table*				ip_pix_intf_alias_mapping_build (IpT_Rte_Module_Data* iprmd_ptr, IpT_Intf_Name_Objid_Table_Handle intf_name_lookup_table);
static void									ip_pix_intf_alias_mapping_add (PrgT_String_Hash_Table** intf_alias_htable_pptr, Objid intf_info_objid, int intf_tbl_index);
static void									ip_firewall_port_range_parse (char* PRG_ARG_UNUSED (attr_str), int* min_port_ptr, int* max_port_ptr);
static int									ip_firewall_protocol_parse (char* PRG_ARG_UNUSED (attr_str));
static PrgT_String_Hash_Table*				ip_pix_object_group_info_read (Objid object_group_objid);
static void									ip_pix_object_group_per_type_info_read (Objid group_objid, const char* attr_name, const char* config_attr_name, 
												IpT_Acl_Ext_Object_Group_Type type, PrgT_String_Hash_Table* htable_ptr);
static void									ip_pix_outbound_config_print (PrgT_String_Hash_Table* outbound_filter_htable_ptr);
static Objid								ip_pix_parameters_objid_get (IpT_Rte_Module_Data* iprmd_ptr);
static double								ip_firewall_time_str_to_sec	(char* time_str);
static Compcode								ip_nat_xlate_database_insert (Packet* pkptr, IpT_Pkt_Socket_Info* socket_info_ptr, IpT_Nat_Xlate_Element *xlate_ptr, List* xlate_database_ptr, 
												List* peer_xlate_database_ptr, IpT_Nat_Info* nat_info_ptr, int in_intf, int out_intf);
static Compcode								ip_pix_security_level_check (int in_intf, int out_intf, IpT_Rte_Module_Data* iprmd_ptr, 
												Boolean filter_present, char* err_msg);
static int									ip_firewall_outgoing_intf_get (InetT_Address dest_addr, IpT_Rte_Module_Data* iprmd_ptr);
static void									ip_firewall_port_str_from_num (char* str, int num);
static void									ip_firewall_protocol_str_from_num (char* str, int num);
static void									ip_firewall_intf_str_from_num (char* str, int num);
static void									ip_firewall_packet_filters_config_read (Objid pkt_filter_config_objid, IpT_Pix_Info* pix_ptr, IpT_Rte_Module_Data* iprmd_ptr);
static Boolean								ip_pix_object_group_has_sub_groups (IpT_Acl_Ext_Object_Group *object_group_ptr);
static int									ip_pix_object_group_get_num_configuration (IpT_Acl_Ext_Object_Group *object_group_ptr);

void 										ip_nat_xlate_element_print (IpT_Nat_Xlate_Element* xlate_ptr);

/* FUNCTION DEFINITIONS.	*/

void
ip_nat_init (IpT_Rte_Module_Data* iprmd_ptr)
	{
	Objid									nat_config_objid, nat_config_row_objid, intf_info_objid;
	IpT_Nat_Info*							nat_info_ptr;
	static Boolean							first_time 			= OPC_TRUE;
	Boolean									status;
	PrgT_String_Hash_Table*					intf_alias_htable_ptr;
	Objid									pix_config_objid, conn_config_objid, timeout_objid, max_entries_objid;
	Objid									checkpt_config_objid, checkpt_nat_config_objid;
	char									time_str [32];
	OpT_Int32								time_int;
	
	/* Read the attributes and determine node type.	*/
	FIN (ip_nat_init (iprmd_ptr));
	
	iprmd_ptr->nat_info_ptr = OPC_NIL;
	
	op_ima_obj_attr_get (iprmd_ptr->module_id, "NAT Parameters", &nat_config_objid);
	
	/* Only one row will be present in the top-level attribute.	*/
	nat_config_row_objid = op_topo_child (nat_config_objid, OPC_OBJTYPE_GENERIC, 0);
	
	op_ima_obj_attr_get (nat_config_row_objid, "Status", &status);
	
	if (status == OPC_BOOLINT_DISABLED)
		{
		FOUT;
		}
	
	if (first_time)
		{
		nat_cmo_handle = prg_cmo_define ("ip_nat catmem");
		nat_xlate_pmo_handle = op_prg_pmo_define ("IpC_Nat_Xlate_Element", sizeof (IpT_Nat_Xlate_Element), 128);
		nat_port_pmo_handle = op_prg_pmo_define ("Ip Nat Port Dbl", sizeof (double), 32);
		debug_mode = op_sim_debug ();		
		first_time = OPC_FALSE;
		}
	
	/* The NAT configuration table will contain the aliases of the interfaces (inside, outside etc.)	*/
	/* if the machine is a PIX firewall. In that case, we need to use the mapping table inside PIX		*/
	/* parameters. THIS RELIES ON THE FACT THAT PIX INITIALIZATION OCCURS BEFORE NAT INITIALIZATION.	*/
	if (IP_PIX_IS_ENABLED (iprmd_ptr))
		intf_alias_htable_ptr = iprmd_ptr->pix_info_ptr->intf_alias_htable_ptr;
	else
		intf_alias_htable_ptr = OPC_NIL;
	
	/* Check if NAT is enabled on this Node																*/
	if (IP_CHECKPOINT_IS_ENABLED (iprmd_ptr))
		{
		/* Get the number of rows in global "Translations".  											*/
		op_ima_obj_attr_get (nat_config_row_objid, "Translations", &intf_info_objid);
		if (op_topo_child_count (intf_info_objid, OPC_OBJTYPE_GENERIC) == 0)
			FOUT; 		
		}
	else
		{
		/* Get the number of rows in interface information. This tells us if NAT is present on this node.	*/
		op_ima_obj_attr_get (nat_config_row_objid, "Interface Information", &intf_info_objid);
		if (op_topo_child_count (intf_info_objid, OPC_OBJTYPE_GENERIC) == 0)
			FOUT;
		}
	
	/* Allocate memory to hold NAT information.	*/
	nat_info_ptr = (IpT_Nat_Info *) prg_cmo_alloc (nat_cmo_handle, sizeof (IpT_Nat_Info));
	iprmd_ptr->nat_info_ptr = nat_info_ptr;
	nat_info_ptr->outside_intf_index = IPC_INTF_INDEX_INVALID;
	nat_info_ptr->xlate_timeout_sec = IPC_NAT_XLATE_TIMEOUT_SEC;
	nat_info_ptr->num_xlates = 0;
	nat_info_ptr->max_xlates = OPC_INT_INFINITY;
	nat_info_ptr->nat_on_client_side = OPC_TRUE;
	
	/* Translation configurations and translate databases are maintained per interface on PIX firewalls.	*/
	/* On IOS routers, there are global translates for all inside interfaces and all outside interfaces.	*/
	/* For CheckPoint, its one single global list															*/
	if (IP_PIX_IS_ENABLED (iprmd_ptr) || IP_CHECKPOINT_IS_ENABLED (iprmd_ptr))
		{
		nat_info_ptr->inside_dest_static_xlations_lptr = OPC_NIL;
		nat_info_ptr->outside_dest_static_xlations_lptr = OPC_NIL;
		nat_info_ptr->inside_xlate_database_lptr_array = OPC_NIL;
		nat_info_ptr->outside_xlate_database_lptr_array = OPC_NIL;
		}
	else 
		{
		nat_info_ptr->inside_dest_static_xlations_lptr = op_prg_list_create ();
		nat_info_ptr->outside_dest_static_xlations_lptr = op_prg_list_create ();
		
		/* The translate database array consists of two lists (for src and dest).	*/
		nat_info_ptr->inside_xlate_database_lptr_array = (List **) prg_cmo_alloc (nat_cmo_handle, IpC_Nat_Hdr_Fd_Num_Fds * sizeof (List *));
		nat_info_ptr->outside_xlate_database_lptr_array = (List **) prg_cmo_alloc (nat_cmo_handle, IpC_Nat_Hdr_Fd_Num_Fds * sizeof (List *));
		nat_info_ptr->inside_xlate_database_lptr_array [IpC_Nat_Hdr_Fd_Src] = op_prg_list_create ();
		nat_info_ptr->inside_xlate_database_lptr_array [IpC_Nat_Hdr_Fd_Dest] = op_prg_list_create ();
		nat_info_ptr->outside_xlate_database_lptr_array [IpC_Nat_Hdr_Fd_Src] = op_prg_list_create ();
		nat_info_ptr->outside_xlate_database_lptr_array [IpC_Nat_Hdr_Fd_Dest] = op_prg_list_create ();
		}

	nat_info_ptr->static_xlations_lptr = OPC_NIL;
		
		
	/* Read in pool configuration.		*/		
	ip_nat_pool_info_read (nat_config_row_objid, iprmd_ptr, intf_alias_htable_ptr);
	
	/* Read the translation information.	*/
	nat_info_ptr->xlate_config_htable_ptr = ip_nat_xlate_config_read (nat_config_row_objid, iprmd_ptr, intf_alias_htable_ptr);
	
	
	if (IP_CHECKPOINT_IS_ENABLED (iprmd_ptr)) 
		/* Read the device level "Translations" configuration */
		nat_info_ptr->static_xlations_lptr = ip_nat_applied_xlate_info_read (nat_config_row_objid, iprmd_ptr, nat_info_ptr->xlate_config_htable_ptr);

	/* Read the interface information.	*/
	nat_info_ptr->intf_info_htable_ptr = ip_nat_intf_info_read (nat_config_row_objid, nat_info_ptr->xlate_config_htable_ptr, iprmd_ptr);

		
	if (LTRACE_NAT_CONFIG_ACTIVE)
		ip_nat_xlate_config_print (iprmd_ptr);
	
	if (IP_PIX_IS_ENABLED (iprmd_ptr))
		{
		/****************************************************************************/
		/* For PIX firewalls, the xlate timeout will be read from PIX parameters.	*/
		/****************************************************************************/
		pix_config_objid = ip_pix_parameters_objid_get (iprmd_ptr);
		
		op_ima_obj_attr_get (pix_config_objid, "Connection Configuration", &conn_config_objid);		
		/* This will have only one row due to row-count restrictions.	*/
		conn_config_objid = op_topo_child (conn_config_objid, OPC_OBJTYPE_GENERIC, 0);
		
		op_ima_obj_attr_get (conn_config_objid, "Maximum Idle Durations", &timeout_objid);
		/* This will have only one row due to row-count restrictions.	*/
		timeout_objid = op_topo_child (timeout_objid, OPC_OBJTYPE_GENERIC, 0);
		
		op_ima_obj_attr_get_str (timeout_objid, "Translation", sizeof (time_str), time_str);
		
		nat_info_ptr->xlate_timeout_sec = ip_firewall_time_str_to_sec (time_str);
		
		if (nat_info_ptr->xlate_timeout_sec == IPC_FIREWALL_TIME_INVALID)
			nat_info_ptr->xlate_timeout_sec = IPC_NAT_XLATE_TIMEOUT_SEC;
		
		/****************************************************************************/
		/* For PIX firewalls, the outside interface index is stored in PIX info.	*/
		/****************************************************************************/
		nat_info_ptr->outside_intf_index = iprmd_ptr->pix_info_ptr->outside_intf_index;
		}
	else
		{
		/****************************************************************************/
		/* For other devices, the xlate timeout will be read from NAT parameters.	*/
		/****************************************************************************/
		op_ima_obj_attr_get (nat_config_row_objid, "Timeouts", &timeout_objid);
		timeout_objid = op_topo_child (timeout_objid, OPC_OBJTYPE_GENERIC, 0);
		
		/* Currently we support only dynamic translation timeout.	*/
		op_ima_obj_attr_get_int32 (timeout_objid, "Dynamic Translations", &time_int);
		
		nat_info_ptr->xlate_timeout_sec = (double) time_int;
		
		/* The maximum number of translates attribute is also supported.	*/
		op_ima_obj_attr_get (nat_config_row_objid, "Maximum NAT Entries", &max_entries_objid);
		max_entries_objid = op_topo_child (max_entries_objid, OPC_OBJTYPE_GENERIC, 0);
		
		op_ima_obj_attr_get_int32 (max_entries_objid, "General NAT Limit", &nat_info_ptr->max_xlates);
		
		/* Handle the special symbol map value for unlimited.	*/
		if (nat_info_ptr->max_xlates < 0)
			nat_info_ptr->max_xlates = OPC_INT_INFINITY;
		}

	if (IP_CHECKPOINT_IS_ENABLED (iprmd_ptr))
		{
		/****************************************************************************/
		/* For Checkpoint firewalls, read the global NAT preferences.				*/
		/****************************************************************************/
		pix_config_objid = ip_pix_parameters_objid_get (iprmd_ptr);
		
		op_ima_obj_attr_get (pix_config_objid, "CheckPoint Global Properties", &checkpt_config_objid);		
		/* This will have only one row due to row-count restrictions.	*/
		checkpt_config_objid = op_topo_child (checkpt_config_objid, OPC_OBJTYPE_GENERIC, 0);
		
		op_ima_obj_attr_get (checkpt_config_objid, "NAT", &checkpt_nat_config_objid);
		checkpt_nat_config_objid = op_topo_child (checkpt_nat_config_objid, OPC_OBJTYPE_GENERIC, 0); 
		op_ima_obj_attr_get_toggle (checkpt_nat_config_objid, "Translate destination on client side", &nat_info_ptr->nat_on_client_side);
		}
	
	FOUT;
	}

static double
ip_firewall_time_str_to_sec	(char* time_str)
	{
	int				i;
	List*			token_lptr;
	double			sec = 0;
	char*			token;
	
	/** Parses a string in hh:mm:ss format and converts	**/
	/** into the equivalent number of seconds.			**/
	FIN (ip_firewall_time_str_to_sec (time_str));
	
	token_lptr = prg_str_decomp (time_str, ":");
	
	if (op_prg_list_size (token_lptr) != 3)
		sec = IPC_FIREWALL_TIME_INVALID;
	
	else
		{
		for (i = 0; i < 3; i++)
			{
			token = (char *) op_prg_list_remove (token_lptr, OPC_LISTPOS_HEAD);
			sec = 60 * sec + atoi (token);
			op_prg_mem_free (token);
			}
		}
	prg_list_destroy (token_lptr, OPC_TRUE /* destroy contents */);
	
	FRET (sec);
	}

static Boolean
ip_nat_pool_exists (char* pool_id_str, IpT_Rte_Module_Data* iprmd_ptr)
	{
	PrgT_String_Hash_Table*				pool_set_htable_ptr;
	IpT_Nat_Pool_Set*					pool_set_ptr; 
	Boolean								is_present = OPC_FALSE;

	/** This function is used to check of the specified poolset **/
	/** is already been defined									**/
	FIN (ip_nat_pool_exists (pool_id_str, iprmd_ptr)); 
	
	pool_set_htable_ptr = iprmd_ptr->nat_info_ptr->pool_set_htable_ptr; 
	pool_set_ptr = (IpT_Nat_Pool_Set *) prg_string_hash_table_item_get (pool_set_htable_ptr, pool_id_str); 

	if (pool_set_ptr != OPC_NIL)
		is_present = OPC_TRUE;

	FRET (is_present);
	}

static void
ip_nat_pool_create (char* pool_id_str, InetT_Address min_addr, InetT_Address max_addr, const char* mask_str, 
	Boolean rotary_pool, IpT_Rte_Module_Data* iprmd_ptr)
	{
	PrgT_String_Hash_Table*				pool_set_htable_ptr;
	IpT_Nat_Pool*						pool_ptr;
	IpT_Nat_Pool_Set*					pool_set_ptr;
	void*								dummy_ptr;
	IpT_Address							ipv4_smask;
	
	/** This function is used to create a NAT pool on a node.	**/
	/** It assumes that the pool hash table is available for	**/
	/** insertion of the new pool.								**/
	FIN (ip_nat_pool_create (pool_id_str, min_addr, max_addr, mask_str, rotary_pool, iprmd_ptr));

	/* If this function is called from xlated_pkts_info_read () (for overload pools),	*/
	/* the pool set hash table may not be created yet.									*/		
	if (iprmd_ptr->nat_info_ptr->pool_set_htable_ptr == OPC_NIL)
		iprmd_ptr->nat_info_ptr->pool_set_htable_ptr = prg_string_hash_table_create (64, 64);
	
	pool_set_htable_ptr = iprmd_ptr->nat_info_ptr->pool_set_htable_ptr;
	
	pool_ptr = (IpT_Nat_Pool *) prg_cmo_alloc (nat_cmo_handle, sizeof (IpT_Nat_Pool));
	
	pool_set_ptr = (IpT_Nat_Pool_Set *) prg_string_hash_table_item_get (pool_set_htable_ptr, pool_id_str);
		
	/* If a pool set does not exist for this pool-intf pair, create one.	*/
	if (pool_set_ptr == PRGC_NIL)
		{
		pool_set_ptr = (IpT_Nat_Pool_Set *) prg_cmo_alloc (nat_cmo_handle, sizeof (IpT_Nat_Pool_Set));
		pool_set_ptr->pool_lptr = op_prg_list_create ();
		prg_string_hash_table_item_insert (pool_set_htable_ptr, pool_id_str, pool_set_ptr, &dummy_ptr);
		}
	
	pool_ptr->min_addr = inet_address_copy (min_addr);	
	pool_ptr->max_addr = inet_address_copy (max_addr);
	
	ipv4_smask = ip_address_create (mask_str);
	pool_ptr->smask = inet_smask_from_ipv4_smask_create (ipv4_smask);
	
	pool_ptr->rotary = rotary_pool;
	
	if (inet_address_equal (INETC_ADDRESS_INVALID, pool_ptr->max_addr))
		{		
		pool_ptr->type = IpC_Nat_Pool_PAT;
		pool_ptr->next_port = IpC_Nat_Starting_Pat_Port;
		
		/* PAT pools are placed towards the end of the list since NAT pools must be used first.	*/
		op_prg_list_insert (pool_set_ptr->pool_lptr, pool_ptr, OPC_LISTPOS_TAIL);
		}
	else
		{
		pool_ptr->type = IpC_Nat_Pool_NAT;
		pool_ptr->next_addr = inet_address_copy (pool_ptr->min_addr);
		
		/* NAT pools are placed towards the top of the list since NAT pools must be used first.	*/
		op_prg_list_insert (pool_set_ptr->pool_lptr, pool_ptr, OPC_LISTPOS_HEAD);
		}
	
	FOUT;
	}
	
	
static PrgT_String_Hash_Table*
ip_nat_pool_info_read (Objid nat_config_objid, IpT_Rte_Module_Data* iprmd_ptr, PrgT_String_Hash_Table* intf_alias_htable_ptr)
	{
	int									num_pool_defns;
	int									pool_defn_index;
	int									num_pools;
	int									pool_index;
	Objid								pool_config_row_objid;
	Objid								pool_config_cmpd_objid;
	Objid								pool_config_objid;
	Objid								pool_config_parent_objid;
	char								pool_name_str[64];
	char								intf_name_str [64];
	char								hash_key_str [128];
	int									intf_index;
	char								address_str [256], mask_str [32];
	PrgT_String_Hash_Table*				pool_set_htable_ptr;
	IpT_Interface_Info*					ip_intf_info_ptr;
	InetT_Address						intf_addr, min_addr, max_addr;
	int*								intf_tbl_index_ptr;
	Boolean								pool_is_rotary;
		
	/** Read in pool information and create hash table for all pools.	**/
	FIN (ip_nat_pool_info_read (nat_config_objid, iprmd_ptr, intf_alias_htable_ptr));
		
	op_ima_obj_attr_get (nat_config_objid, "Pool Configuration", &pool_config_parent_objid);
	
	num_pool_defns = op_topo_child_count (pool_config_parent_objid, OPC_OBJTYPE_GENERIC);
	
	/* No pool configuration on this node.	*/
	if (num_pool_defns == 0)
		FRET (OPC_NIL);
	
	/* Create a hash table that will store all the pool entries.	*/
	pool_set_htable_ptr = prg_string_hash_table_create (64, 64);
	
	iprmd_ptr->nat_info_ptr->pool_set_htable_ptr = pool_set_htable_ptr;
		
	for (pool_defn_index = 0; pool_defn_index < num_pool_defns; pool_defn_index++)
		{
		pool_config_row_objid  = op_topo_child (pool_config_parent_objid, OPC_OBJTYPE_GENERIC, pool_defn_index);

		op_ima_obj_attr_get_str (pool_config_row_objid, "Pool Name", sizeof (pool_name_str), pool_name_str);
		op_ima_obj_attr_get (pool_config_row_objid, "Pool Configuration", &pool_config_cmpd_objid);
		num_pools = op_topo_child_count (pool_config_cmpd_objid, OPC_OBJTYPE_GENERIC);
						
		/* No pools under this pool name.	*/
		if (num_pools == 0)
			continue;

		for (pool_index = 0; pool_index < num_pools; pool_index++)
			{
			pool_config_objid = op_topo_child (pool_config_cmpd_objid, OPC_OBJTYPE_GENERIC, pool_index);
			op_ima_obj_attr_get_str (pool_config_objid, "Interface Name", sizeof (intf_name_str), intf_name_str);
			
			op_ima_obj_attr_get (pool_config_objid, "Rotary", &pool_is_rotary);
			
			/* If the interface name is set to All, we use a special numerical value for it.	*/
			if (strcmp (intf_name_str, "All") == 0)
				{
				intf_index = IpC_Nat_Intf_Index_All;
				}
			else
				{
				/* This interface name is converted to an index for internal bookkeeping.	*/
				/* The mapping between the interface name (which is the NAT alias) and the	*/
				/* interface table index has been passed to this function.					*/
				intf_tbl_index_ptr = (int *) prg_string_hash_table_item_get (intf_alias_htable_ptr, intf_name_str);
				if (intf_tbl_index_ptr != OPC_NIL)
					intf_index = *intf_tbl_index_ptr;
				else
					intf_index = IpC_Nat_Intf_Index_All;
				
				if (pool_is_rotary && (intf_index != IpC_Nat_Intf_Index_All))
					{
					/* Rotary pools are configured in IOS to facilitate IP level load-balancing	*/
					/* and will be used for traffic coming from outside to inside. In such a	*/
					/* case, the outgoing interface is not known (for outside to inside traffic	*/
					/* NAT happens before routing). Hence we will use the interface	index value	*/
					/* that corresponds to all interfaces for such pools.						*/			
					op_prg_odb_print_major ("Rotary pools must be valid for all interfaces", OPC_NIL);
					intf_index = IpC_Nat_Intf_Index_All;
					}
				}
			
			/* Check if an entry for this pool exists in the pool definition table. 	*/
			/* Pools are indexed using a combination of pool ID and intf index.			*/
			sprintf (hash_key_str, "%s-%d", pool_name_str, intf_index);
						
			/* Parse the address range definition and create a pool element.	*/
			op_ima_obj_attr_get_str (pool_config_objid,"Address", sizeof (address_str), address_str);
			
			if (strcmp (address_str, "Not Assigned") == 0)
				{
				/* This is an invalid configuration. This row must be ignored.	*/
				continue;
				}

			/* If the keyword interface is used, then get the address of the interface	*/
			/* on which the pool is defined. This pool is configured to run PAT.		*/
			if (strcmp (address_str, "Interface") == 0)
				{
				ip_intf_info_ptr = ip_rte_intf_tbl_access (iprmd_ptr, intf_index);
				intf_addr = inet_address_range_addr_get (&(ip_intf_info_ptr->inet_addr_range));
				min_addr = intf_addr;
				max_addr = INETC_ADDRESS_INVALID;
				}
			else
				{			
				/* The address string could be in the form of a range (a - b).	*/
				/* We use a function to break it up into a min address and a	*/
				/* max address. If it is a single address, then the min address	*/
				/* value is set, and max address is set to invalid.				*/
				ip_nat_address_range_parse (address_str, &min_addr, &max_addr);
				}
			
			/* This code assumes that the subnet mask is in the ipv4  (e.g 255.0.0.0) notation	*/
			op_ima_obj_attr_get_str (pool_config_objid, "Mask", sizeof (mask_str), mask_str);
			
			ip_nat_pool_create (hash_key_str, min_addr, max_addr, mask_str, pool_is_rotary, iprmd_ptr);
			
			} /* For all pools with the given pool name	*/
		
		} /* For all pool names configured in the pool configuration	*/
	
	FRET (pool_set_htable_ptr);
	}
			
static void
ip_nat_address_range_parse (char* addr_str, InetT_Address* min_addr_ptr, InetT_Address* max_addr_ptr)
	{
	char	*min_addr_str, *max_addr_str;
	
	/** This function converts an address string into the corresponding	**/
	/** address structure. It can read ranges of the form a-b and set	**/
	/** the min_addr and max_addr. If a single address is specified, 	**/
	/** then max address is set to invalid.								**/
	FIN (ip_nat_address_range_parse (addr_str, min_addr_ptr, max_addr_ptr));
	
	min_addr_str = strtok (addr_str,"-");
	max_addr_str = strtok (OPC_NIL,"-");
	
	*min_addr_ptr = inet_address_create (addr_str, InetC_Addr_Family_v4);
	
	if ((max_addr_str == OPC_NIL) ||(strcmp (min_addr_str, max_addr_str) == 0))
		*max_addr_ptr = INETC_ADDRESS_INVALID;
	
	else
		*max_addr_ptr = inet_address_create (max_addr_str, InetC_Addr_Family_v4);
	
	FOUT;
	}



static PrgT_String_Hash_Table* 
ip_nat_xlate_config_read (Objid nat_config_objid, IpT_Rte_Module_Data* iprmd_ptr, PrgT_String_Hash_Table* intf_alias_htable_ptr)
	{
	PrgT_String_Hash_Table* 	xlate_config_htable_ptr;
	Objid						xlate_config_objid, xlate_row_objid;
	Objid						orig_pkts_objid, orig_pkts_row_objid;
	Objid						xlated_pkts_objid, xlated_pkts_row_objid;
	Objid						xlation_params_objid, xlation_params_row_objid;
	int							num_rows;
	IpT_Nat_Xlate_Config*		xlate_config_ptr;
	char						xlate_id_str [64], dnat_xlate_key_str [80], addr_str [32];
	int							num_xlates, xlate_index;
	OpT_Int32					xlation_mode_attr;			
	void*						dummy_ptr;
	
	/* Read the Translation Configuration information.	*/
	FIN (ip_nat_xlate_config_read (nat_config_objid, iprmd_ptr, intf_alias_htable_ptr));
	
	/* Create a hash table that will contain both NAT and dual NAT translation information.	*/
	xlate_config_htable_ptr = prg_string_hash_table_create (64, 32);
	
	op_ima_obj_attr_get (nat_config_objid, "Translation Configuration", &xlate_config_objid);
	
	num_xlates = op_topo_child_count (xlate_config_objid, OPC_OBJTYPE_GENERIC);
	
	
	for (xlate_index = 0; xlate_index < num_xlates; xlate_index++)
		{
		xlate_row_objid = op_topo_child (xlate_config_objid, OPC_OBJTYPE_GENERIC, xlate_index);
				
		op_ima_obj_attr_get_str (xlate_row_objid, "Translation ID", sizeof (xlate_id_str), xlate_id_str);
		
		/* Read the translation mode from the translation parameters object.	*/
		op_ima_obj_attr_get (xlate_row_objid, "Translation Parameters", &xlation_params_objid);
				
		/* We assume that this has only one row, since that is enforced in the	*/
		/* attribute row-count properties.										*/
		xlation_params_row_objid = op_topo_child (xlation_params_objid, OPC_OBJTYPE_GENERIC, 0);
		op_ima_obj_attr_get_int32 (xlation_params_row_objid, "Translation Mode", &xlation_mode_attr);
		
		/* Read the original packets information	*/
		op_ima_obj_attr_get (xlate_row_objid, "Original Packets", &orig_pkts_objid);
		num_rows = op_topo_child_count (orig_pkts_objid, OPC_OBJTYPE_GENERIC);
		
		/* If original rows have not been defined, then this specification is not valid.	*/
		/* We ignore this translation and move on to the next translation.					*/
		if (num_rows == 0)
			{
			if (LTRACE_NAT_CONFIG_ACTIVE)
				{
				op_prg_odb_print_major ("Invalid Translation Configuration for translation ID",
					xlate_id_str, "No rows defined in Original Packets field", OPC_NIL);			
				}
			continue;
			}
		
		/* If multiple rows have been defined, only the first row will be used.	*/
		if (num_rows > 1)
			{
			if (LTRACE_NAT_CONFIG_ACTIVE)
				{
				op_prg_odb_print_major ("Invalid Translation Configuration for translation ID",
					xlate_id_str, "Multiple rows defined in Original Packets field",
					"Only first row will be used", OPC_NIL);
				}
			}
		
		xlate_config_ptr = (IpT_Nat_Xlate_Config *) prg_cmo_alloc (nat_cmo_handle, sizeof (IpT_Nat_Xlate_Config));
		
		xlate_config_ptr->name = prg_string_copy (xlate_id_str);
		
		orig_pkts_row_objid = op_topo_child (orig_pkts_objid, OPC_OBJTYPE_GENERIC, 0);		
		xlate_config_ptr->orig_pkt_info_ptr = ip_nat_orig_pkts_config_read (orig_pkts_row_objid, iprmd_ptr, xlation_mode_attr);
		
		/* In case of misconfiguration, move to the next translation.	*/
		if (xlate_config_ptr->orig_pkt_info_ptr == OPC_NIL)
			{
			op_prg_mem_free (xlate_config_ptr->name);
			op_prg_mem_free (xlate_config_ptr);
			if (LTRACE_NAT_CONFIG_ACTIVE)
				{
				op_prg_odb_print_major ("Invalid Translation Configuration for translation ID",
					xlate_id_str, "Error in Original Packets configuration", OPC_NIL);
				}

			continue;
			}
		
		/* Read the translated packets information	*/
		op_ima_obj_attr_get (xlate_row_objid, "Translated Packets", &xlated_pkts_objid);
		num_rows = op_topo_child_count (xlated_pkts_objid, OPC_OBJTYPE_GENERIC);
		
		/* Number of rows will be 1 due to row-count restrictions.	*/
			
		/* Read in the translated packet information.	*/
		xlated_pkts_row_objid = op_topo_child (xlated_pkts_objid, OPC_OBJTYPE_GENERIC, 0);
		xlate_config_ptr->xlated_pkt_info_ptr = ip_nat_xlated_pkts_config_read (xlated_pkts_row_objid, iprmd_ptr, 
			intf_alias_htable_ptr, xlation_mode_attr, xlate_id_str);
			
		/* In case of misconfiguration, ignore this translation definition.	*/
		if (xlate_config_ptr->xlated_pkt_info_ptr == OPC_NIL)
			{
			xlate_config_ptr->mode = IpC_Nat_Xlation_No_Nat;
			if (LTRACE_NAT_CONFIG_ACTIVE)
				{
				op_prg_odb_print_major ("The following static translation configuration is being treated as NAT 0",
					xlate_id_str, "This may be intentional, or may be due to misconfiguration",
					"Please check configuration for accuracy", OPC_NIL);
				}			
			}
		else
			{							
			/* The xlation mode has different possible values, but we are interested only in a 	*/
			/* static/dynamic classification.													*/
			if (xlation_mode_attr == IpC_Nat_Mode_Static_Symbol_Map)
				{
				xlate_config_ptr->mode = IpC_Nat_Xlation_Static;
				
				/* If a static mapping refers to an ACL, then we cannot build a reverse mapping.	*/
				/* We print a warning log message to that effect.									*/
				if ((xlate_config_ptr->orig_pkt_info_ptr->src_info_ptr != OPC_NIL) && 
					(xlate_config_ptr->orig_pkt_info_ptr->src_info_ptr->type != IpC_Nat_Pkt_Info_Type_Addr))
					{
					if (LTRACE_NAT_CONFIG_ACTIVE)
						{
						op_prg_odb_print_major ("The following static translation configuration may have problems",
							xlate_id_str, "Static Configurations referring to ACLs will have problems for",
							"traffic coming in the reverse direction", OPC_NIL);
						}
					}
				
				}
			else
				xlate_config_ptr->mode = IpC_Nat_Xlation_Dynamic;				

			/* Make sure that the xlate config is valid. Xlates where the original packet info is	*/
			/* source-based and xlated packet info is dest-based, and vice-vera, are considered		*/
			/* invalid.																				*/
			if (((xlate_config_ptr->orig_pkt_info_ptr->src_info_ptr != OPC_NIL) &&
				(xlate_config_ptr->xlated_pkt_info_ptr->src_info_ptr == OPC_NIL)) ||
				((xlate_config_ptr->orig_pkt_info_ptr->dest_info_ptr != OPC_NIL) &&
				 (xlate_config_ptr->xlated_pkt_info_ptr->dest_info_ptr == OPC_NIL)))
				{
				if (LTRACE_NAT_CONFIG_ACTIVE)
					{
					op_prg_odb_print_major ("The following translation configuration is being ignored", 
						xlate_id_str, "Both original and translated packet information must correspond",
						"either to the source or to the destination", OPC_NIL);
					}
				continue;
				}
			}
				
		/* Insert the translation information into the hash table.	*/
		prg_string_hash_table_item_insert (xlate_config_htable_ptr, xlate_id_str, xlate_config_ptr, &dummy_ptr);
		
		} /* End For all translations defined on this node.	*/
	
	/* Read in any Dual Translations configured. These translations are typically present in IOS routers.	*/
	op_ima_obj_attr_get (nat_config_objid, "Dual NAT Configuration", &xlate_config_objid);
	
	num_xlates = op_topo_child_count (xlate_config_objid, OPC_OBJTYPE_GENERIC);
	
	/* Nothing to do if no translations are defined.	*/
	for (xlate_index = 0; xlate_index < num_xlates; xlate_index++)
		{
		xlate_row_objid = op_topo_child (xlate_config_objid, OPC_OBJTYPE_GENERIC, xlate_index);
		
		op_ima_obj_attr_get_str (xlate_row_objid, "Translation ID", sizeof (xlate_id_str), xlate_id_str);
		
		/* Store dual NAT translations in the same hash table. In order to uniquely identify a DNAT xlation	*/
		/* prepend the ID value with the string "Dual NAT -". This will work if users/DCI do not use a 		*/
		/* similar key in ordinary translation configuration. This is a reasonable assumption.				*/
		sprintf (dnat_xlate_key_str, "Dual NAT - %s", xlate_id_str);
		
		/* The dual NAT translation is similar to a static translation of the destination field of outgoing	*/
		/* packets. This is assumed to be the only use case for dual NAT and this configuration will be 	*/
		/* used in the simulation for that purpose alone.													*/
		xlate_config_ptr = (IpT_Nat_Xlate_Config *) prg_cmo_alloc (nat_cmo_handle, sizeof (IpT_Nat_Xlate_Config));
		xlate_config_ptr->orig_pkt_info_ptr = (IpT_Nat_Orig_Pkt_Info *) prg_cmo_alloc (nat_cmo_handle, sizeof (IpT_Nat_Orig_Pkt_Info));
		xlate_config_ptr->xlated_pkt_info_ptr = (IpT_Nat_Xlated_Pkt_Info *) prg_cmo_alloc (nat_cmo_handle, sizeof (IpT_Nat_Xlated_Pkt_Info));		
		xlate_config_ptr->orig_pkt_info_ptr->src_info_ptr = OPC_NIL;
		xlate_config_ptr->xlated_pkt_info_ptr->src_info_ptr = OPC_NIL;
		xlate_config_ptr->orig_pkt_info_ptr->dest_info_ptr = 
			(IpT_Nat_Orig_Pkt_Addr_Info *) prg_cmo_alloc (nat_cmo_handle, sizeof (IpT_Nat_Orig_Pkt_Addr_Info));
		xlate_config_ptr->xlated_pkt_info_ptr->dest_info_ptr = 
			(IpT_Nat_Xlated_Pkt_Addr_Info *) prg_cmo_alloc (nat_cmo_handle, sizeof (IpT_Nat_Xlated_Pkt_Addr_Info));

		xlate_config_ptr->name = prg_string_copy (dnat_xlate_key_str);		
		xlate_config_ptr->mode = IpC_Nat_Xlation_Static;	
		xlate_config_ptr->orig_pkt_info_ptr->dest_info_ptr->type = IpC_Nat_Pkt_Info_Type_Addr;
		xlate_config_ptr->orig_pkt_info_ptr->dest_info_ptr->acl_ptr = OPC_NIL;
		xlate_config_ptr->orig_pkt_info_ptr->dest_info_ptr->route_map_name = OPC_NIL;
		xlate_config_ptr->xlated_pkt_info_ptr->dest_info_ptr->pool_name = OPC_NIL;
		
		op_ima_obj_attr_get_str (xlate_row_objid, "DNAT IP Address", sizeof (addr_str), addr_str);		
		xlate_config_ptr->orig_pkt_info_ptr->dest_info_ptr->addr = inet_address_create (addr_str, InetC_Addr_Family_v4);
		
		op_ima_obj_attr_get_str (xlate_row_objid, "Foreign IP Address", sizeof (addr_str), addr_str);
		xlate_config_ptr->xlated_pkt_info_ptr->dest_info_ptr->addr = inet_address_create (addr_str, InetC_Addr_Family_v4);
		
		op_ima_obj_attr_get_str (xlate_row_objid, "Subnet Mask", sizeof (addr_str), addr_str);
		if (strcmp (addr_str, "Not Configured") == 0)		
			xlate_config_ptr->orig_pkt_info_ptr->dest_info_ptr->smask = inet_smask_from_length_create (32);
		else
			xlate_config_ptr->orig_pkt_info_ptr->dest_info_ptr->smask = inet_smask_from_ipv4_smask_create (ip_address_create (addr_str));
		
		if (inet_address_equal (xlate_config_ptr->orig_pkt_info_ptr->dest_info_ptr->addr, INETC_ADDRESS_INVALID) ||
			inet_address_equal (xlate_config_ptr->xlated_pkt_info_ptr->dest_info_ptr->addr, INETC_ADDRESS_INVALID))
			{
			op_prg_mem_free (xlate_config_ptr->name);
			op_prg_mem_free (xlate_config_ptr->orig_pkt_info_ptr->dest_info_ptr);
			op_prg_mem_free (xlate_config_ptr->orig_pkt_info_ptr);
			op_prg_mem_free (xlate_config_ptr->xlated_pkt_info_ptr->dest_info_ptr);
			op_prg_mem_free (xlate_config_ptr->xlated_pkt_info_ptr);
			op_prg_mem_free (xlate_config_ptr);
			}
		else
			{
			prg_string_hash_table_item_insert (xlate_config_htable_ptr, dnat_xlate_key_str, xlate_config_ptr, &dummy_ptr);
			}
		}
	
	FRET (xlate_config_htable_ptr);
	}
	

	
static IpT_Nat_Orig_Pkt_Info*
ip_nat_orig_pkts_config_read (Objid orig_pkts_objid, IpT_Rte_Module_Data* iprmd_ptr, int mode)
	{
	IpT_Nat_Orig_Pkt_Info* 			orig_pkt_info_ptr;
	Objid							src_config_objid, src_config_row_objid;
	Objid							dest_config_objid, dest_config_row_objid;
	Objid							port_config_row_objid, port_config_objid;
	char							attr_str [64], hash_key[92];
	IpT_Address						ipv4_smask;
	int								dummy_int;
	IpT_Acl_Ext_Object_Group*		net_obj_group_ptr;
	IpT_Acl_Ext_Addr_Pair*			net_obj_ptr;
	IpT_Acl_Ext_Object_Group*		service_obj_group_ptr;
	IpT_Acl_Ext_Port*				service_obj_ptr;
	OpT_Int32						port;

	/** Read in information corresponding to original packets.	*/
	FIN (ip_nat_orig_pkts_config_read (orig_pkts_objid, iprmd_ptr));
	
	orig_pkt_info_ptr = (IpT_Nat_Orig_Pkt_Info *) prg_cmo_alloc (nat_cmo_handle, sizeof (IpT_Nat_Orig_Pkt_Info));
	orig_pkt_info_ptr->src_info_ptr = (IpT_Nat_Orig_Pkt_Addr_Info *) prg_cmo_alloc (nat_cmo_handle, sizeof (IpT_Nat_Orig_Pkt_Addr_Info));
	orig_pkt_info_ptr->dest_info_ptr = (IpT_Nat_Orig_Pkt_Addr_Info *) prg_cmo_alloc (nat_cmo_handle, sizeof (IpT_Nat_Orig_Pkt_Addr_Info));

	/****************************************/
	/* Step 1: Read the source information.	*/
	/****************************************/	
	op_ima_obj_attr_get (orig_pkts_objid, "Source", &src_config_objid);
	
	/* The number of rows is limited to one by attribute count.	*/
	src_config_row_objid = op_topo_child (src_config_objid, OPC_OBJTYPE_GENERIC, 0);
	
	op_ima_obj_attr_get_str (src_config_row_objid, "IP Address", sizeof (attr_str), attr_str);
	
	if (strcmp (attr_str, "Not Configured") != 0)
		{
		orig_pkt_info_ptr->src_info_ptr->type = IpC_Nat_Pkt_Info_Type_Addr;
		
		/* The string may be set to "Any", in which case we create a default v4 address 0.0.0.0	*/
		/* This must match any packet coming in on the interface.								*/	
		if (strcmp (attr_str, "Any") == 0)
			{
			orig_pkt_info_ptr->src_info_ptr->addr = inet_address_copy (InetI_Default_v4_Addr);
			orig_pkt_info_ptr->src_info_ptr->smask = inet_smask_from_length_create (0);
			}
		else
			{
			orig_pkt_info_ptr->src_info_ptr->addr = inet_address_create (attr_str, InetC_Addr_Family_v4);
		
			/* The addresses and masks are assumed to be IPv4.	*/
			op_ima_obj_attr_get_str (src_config_row_objid, "Subnet Mask", sizeof (attr_str), attr_str);
			if (strcmp (attr_str, "Not Configured") != 0)
				{
				ipv4_smask = ip_address_create (attr_str);
				orig_pkt_info_ptr->src_info_ptr->smask = inet_smask_from_ipv4_smask_create (ipv4_smask);
				}
			else
				{
				/* If the subnet mask is not specified, then the default mask for the address	*/
				/* class is used. This is according to Cisco specification (for both dynamic	*/
				/* and static translations).													*/
				
				/* If the address is invalid (0.0.0.0), then invalid mask is returned. Do not	*/
				/* assume that the invalid mask is going to be zero. That assumption may be 	*/
				/* invalidated in the future.													*/				
				if (inet_address_equal (orig_pkt_info_ptr->src_info_ptr->addr, InetI_Default_v4_Addr))
					{
					orig_pkt_info_ptr->src_info_ptr->smask = inet_smask_from_length_create (0);
					}
				else
					{
					orig_pkt_info_ptr->src_info_ptr->smask = 
						inet_default_smask_create (orig_pkt_info_ptr->src_info_ptr->addr);
					}
				}
			}
		}
	/* Network Object Group is configured */
	else if (op_ima_obj_attr_get_str (src_config_row_objid, "Network Object Group", sizeof (attr_str), attr_str) &&
					(strcmp (attr_str, "Not Configured") != 0))
		{
		/* Get reference to the Object Group definition */
		sprintf(hash_key, "Network-%s", attr_str);
		net_obj_group_ptr = (IpT_Acl_Ext_Object_Group *)
				prg_string_hash_table_item_get (iprmd_ptr->object_group_htable_ptr, hash_key); 		

		if ((net_obj_group_ptr != OPC_NIL) && (net_obj_group_ptr->type == IpC_Acl_Ext_Object_Group_Network)) 
			{
			/* In CheckPoint Source Address can be Overloaded or Statically translated 	*/
			/* Use the Translation type to determine if it is overload or static		*/

			/* Static translation need to be single network - map to Address Range		*/ 
			if (mode == IpC_Nat_Mode_Static_Symbol_Map)
				{
				/* Check if the Network Object Group has only one address range configured */
				if ((ip_pix_object_group_get_num_configuration (net_obj_group_ptr) != 1) ||
					!ip_pix_object_group_has_sub_groups (net_obj_group_ptr))
					{
					/* Get the first configuration element and map to (address, smask)		*/
					net_obj_ptr = (IpT_Acl_Ext_Addr_Pair *) prg_vector_access (net_obj_group_ptr->object_vptr, 0);
					orig_pkt_info_ptr->src_info_ptr->addr = net_obj_ptr->network_address;
					orig_pkt_info_ptr->src_info_ptr->smask = inet_smask_from_ipv4_smask_create (net_obj_ptr->value.wildcard_complement);
					orig_pkt_info_ptr->src_info_ptr->type = IpC_Nat_Pkt_Info_Type_Addr;  					
					}
				else
					{
					/* Mis-configuration */;
					op_prg_mem_free (orig_pkt_info_ptr->src_info_ptr);
					orig_pkt_info_ptr->src_info_ptr = OPC_NIL; 				 					
					}
				}
			/* Overload translation can include group and subgroups - map to ACL		*/ 
			else if (mode == IpC_Nat_Mode_Overload_Symbol_Map)
				{
				/* Map the Network Object Group to an ACL, by setting the Object Group  */
				/* to match on Source Address 											*/
				orig_pkt_info_ptr->src_info_ptr->acl_ptr = ip_pix_get_acl_from_network_object_group (net_obj_group_ptr, OPC_TRUE);
				orig_pkt_info_ptr->src_info_ptr->type = IpC_Nat_Pkt_Info_Type_ACL;
				}
			/* CheckPoint doesnt support Dynamic NAT */
			else
				{
				/* Mis-configuration */
				op_prg_mem_free (orig_pkt_info_ptr->src_info_ptr);
				orig_pkt_info_ptr->src_info_ptr = OPC_NIL; 				
				} 			
			}
		else
			/* Mis-configuration */
			{
			op_prg_mem_free (orig_pkt_info_ptr->src_info_ptr);
			orig_pkt_info_ptr->src_info_ptr = OPC_NIL;
			}
		}
		
	/* Address is not configured, check for other options.	*/
	else
		{
		/* Set the address to default.	*/
		orig_pkt_info_ptr->src_info_ptr->addr = INETC_ADDRESS_INVALID;
		
		op_ima_obj_attr_get_str (src_config_row_objid, "Access Control List", sizeof (attr_str), attr_str);
		
		if (strcmp (attr_str, "Not Configured") != 0)
			{
			orig_pkt_info_ptr->src_info_ptr->type = IpC_Nat_Pkt_Info_Type_ACL;
			orig_pkt_info_ptr->src_info_ptr->acl_ptr = Inet_Acl_Filter_Get (iprmd_ptr, attr_str, IPC_ACL_TYPE_ALL);
			}
		/* ACL is not configured. Look for a Route Map specification.	*/		
		else
			{
			op_ima_obj_attr_get_str (src_config_row_objid, "Route Map", sizeof (attr_str), attr_str);
			if (strcmp (attr_str, "Not Configured") != 0)
				{
				orig_pkt_info_ptr->src_info_ptr->type = IpC_Nat_Pkt_Info_Type_Route_Map;
				orig_pkt_info_ptr->src_info_ptr->route_map_name = (char *) prg_cmo_alloc (nat_cmo_handle, strlen (attr_str) + 1);
				strcpy (orig_pkt_info_ptr->src_info_ptr->route_map_name, attr_str);
				}
			/* Source address is not configured at all. It is not a match criterion.	*/
			else
				{
				op_prg_mem_free (orig_pkt_info_ptr->src_info_ptr);
				orig_pkt_info_ptr->src_info_ptr = OPC_NIL;
				}
			}
		}
	
	/************************************************/
	/* Step 2: Read the destination information		*/
	/************************************************/
	op_ima_obj_attr_get (orig_pkts_objid, "Destination", &dest_config_objid);
	
	/* The number of rows is limited to one by attribute row count.	*/
	dest_config_row_objid = op_topo_child (dest_config_objid, OPC_OBJTYPE_GENERIC, 0);
	
	op_ima_obj_attr_get_str (dest_config_row_objid, "IP Address", sizeof (attr_str), attr_str);
	
	if (strcmp (attr_str, "Not Configured") != 0)
		{
		orig_pkt_info_ptr->dest_info_ptr->type = IpC_Nat_Pkt_Info_Type_Addr;
		orig_pkt_info_ptr->dest_info_ptr->addr = inet_address_create (attr_str, InetC_Addr_Family_v4);
		
		/* The addresses and masks are assumed to be IPv4.	*/
		op_ima_obj_attr_get_str (dest_config_row_objid, "Subnet Mask", sizeof (attr_str), attr_str);
		if (strcmp (attr_str, "Not Configured") != 0)
			{
			ipv4_smask = ip_address_create (attr_str);
			orig_pkt_info_ptr->dest_info_ptr->smask = inet_smask_from_ipv4_smask_create (ipv4_smask);
			}
		else
			{
			/* If the subnet mask is not specified, then the default mask for the address	*/
			/* class is used. This is according to Cisco specification (for both dynamic	*/
			/* and static translations).													*/
			
			/* If the address is invalid (0.0.0.0), then invalid mask is returned. Do not	*/
			/* assume that the invalid mask is going to be zero. That assumption may be 	*/
			/* invalidated in the future.													*/				
			if (inet_address_equal (orig_pkt_info_ptr->dest_info_ptr->addr, InetI_Default_v4_Addr))
				{
				orig_pkt_info_ptr->dest_info_ptr->smask = inet_smask_from_length_create (0);
				}
			else
				{
				orig_pkt_info_ptr->dest_info_ptr->smask = 
					inet_default_smask_create (orig_pkt_info_ptr->dest_info_ptr->addr);
				}
			}
		}
	
	else if (op_ima_obj_attr_get_str (dest_config_row_objid, "Network Object Group", sizeof (attr_str), attr_str) &&
					(strcmp (attr_str, "Not Configured") != 0))
		{
		/* Network Object Group is configured */ 
		/* Get reference to the Object Group definition */
		sprintf(hash_key, "Network-%s", attr_str);
		net_obj_group_ptr = (IpT_Acl_Ext_Object_Group *)
				prg_string_hash_table_item_get (iprmd_ptr->object_group_htable_ptr, hash_key); 		

		if ((net_obj_group_ptr != OPC_NIL) && (net_obj_group_ptr->type == IpC_Acl_Ext_Object_Group_Network)) 
			{
			/* CheckPoint doesnt support Dynamic NAT or Overload NAT for destination 	*/
			/* Static translation need to be single network - map to Address Range		*/ 
			/* Cannot use "mode" to determine whether it is static translation as		*/
			/* "mode" indicates translation mode for source address only				*/
			
			/* Check if the Network Object Group has only one address range configured */
			if ((ip_pix_object_group_get_num_configuration (net_obj_group_ptr) == 1) &&
				!ip_pix_object_group_has_sub_groups (net_obj_group_ptr))
				{
				/* Get the first configuration element and map to (address, smask)		*/
				net_obj_ptr = (IpT_Acl_Ext_Addr_Pair *) prg_vector_access (net_obj_group_ptr->object_vptr, 0);
				orig_pkt_info_ptr->dest_info_ptr->addr = net_obj_ptr->network_address;
				orig_pkt_info_ptr->dest_info_ptr->smask = inet_smask_from_ipv4_smask_create (net_obj_ptr->value.wildcard_complement);
				orig_pkt_info_ptr->dest_info_ptr->type = IpC_Nat_Pkt_Info_Type_Addr;  			 				
				}
			else
				{
				/* Mis-configuration */;
				op_prg_mem_free (orig_pkt_info_ptr->dest_info_ptr);
				orig_pkt_info_ptr->dest_info_ptr = OPC_NIL;  				
				}
			}
		else
			/* Mis-configuration */
			{
			op_prg_mem_free (orig_pkt_info_ptr->dest_info_ptr);
			orig_pkt_info_ptr->dest_info_ptr = OPC_NIL; 
			}
		} 
	
	/* Address is not configured, check for ACL.	*/
	else
		{
		/* Set the address to invalid.	*/
		orig_pkt_info_ptr->dest_info_ptr->addr = INETC_ADDRESS_INVALID;
		
		op_ima_obj_attr_get_str (dest_config_row_objid, "Access Control List", sizeof (attr_str), attr_str);
		
		if (strcmp (attr_str, "Not Configured") != 0)
			{
			orig_pkt_info_ptr->dest_info_ptr->type = IpC_Nat_Pkt_Info_Type_ACL;
			orig_pkt_info_ptr->dest_info_ptr->acl_ptr = Inet_Acl_Filter_Get (iprmd_ptr, attr_str, IPC_ACL_TYPE_ALL);
			}
		else
			{
			op_prg_mem_free (orig_pkt_info_ptr->dest_info_ptr);
			orig_pkt_info_ptr->dest_info_ptr = OPC_NIL;
			}
		}
	
	/************************************************/
	/* Step 3: Read other information				*/
	/************************************************/
	
	/* If neither source nor dest have not been configured properly, ignore this source.	*/
	if ((orig_pkt_info_ptr->src_info_ptr == OPC_NIL) && (orig_pkt_info_ptr->dest_info_ptr == OPC_NIL))
		{
		if (LTRACE_NAT_CONFIG_ACTIVE)
			{
			op_prg_odb_print_major ("Invalid configuration of Original Packets field", 
				"Neither Source nor Destination has been configured correctly", OPC_NIL);
			}
		op_prg_mem_free (orig_pkt_info_ptr);
		orig_pkt_info_ptr = OPC_NIL;
		}
	else
		{
		/* The port value can be a single port or a port group				*/
		op_ima_obj_attr_get (orig_pkts_objid, "Port", &port_config_objid); 
		port_config_row_objid = op_topo_child (port_config_objid, OPC_OBJTYPE_GENERIC, 0); 
		op_ima_obj_attr_get_str (port_config_row_objid, "Service Object Group", sizeof (attr_str), attr_str); 		 		
		if (strcmp(attr_str, "Not Configured") != 0)
			{
			/* Service Object Group is configured */ 
			/* Get reference to the Object Group definition */
			sprintf(hash_key, "Service-%s", attr_str);
			service_obj_group_ptr = (IpT_Acl_Ext_Object_Group *)
					prg_string_hash_table_item_get (iprmd_ptr->object_group_htable_ptr, hash_key); 		

			/* Check if the Service Object Group has only one port configured */ 
			if ((service_obj_group_ptr != OPC_NIL) && (service_obj_group_ptr->type == IpC_Acl_Ext_Object_Group_Service) &&
				(ip_pix_object_group_get_num_configuration (service_obj_group_ptr) == 1) &&
				!ip_pix_object_group_has_sub_groups (service_obj_group_ptr) ) 
				
				{
				/* Get the first configuration element and map to service				   */
				service_obj_ptr = (IpT_Acl_Ext_Port *) prg_vector_access (service_obj_group_ptr->object_vptr, 0);
				if (service_obj_ptr->type == IPC_PIX_ACL_SERVICE_PROTOCOL_TCP)
					orig_pkt_info_ptr->protocol = IpC_Protocol_Tcp;
				else if (service_obj_ptr->type == IPC_PIX_ACL_SERVICE_PROTOCOL_UDP) 
					orig_pkt_info_ptr->protocol = IpC_Protocol_Udp; 
				else if (service_obj_ptr->type == IPC_PIX_ACL_SERVICE_PROTOCOL_TCP_UDP) 
					orig_pkt_info_ptr->protocol = 0;  /* TCP-UDP maps to Any */
				
				if (service_obj_ptr->port_array_size == 1)
					port = service_obj_ptr->value.port_values_array[0].port_value;	
				else /* Mis-Configuration*/ 
					port = IpC_Firewall_Port_Any;  

				/* For CheckPoint the port is always destination port 					*/
				/* For IOS, PIX only source or destination will be specified in a rule 	*/
				/* in which case map to source or dest port respectively */
				if (IP_CHECKPOINT_IS_ENABLED (iprmd_ptr))
					{
					orig_pkt_info_ptr->src_port = IpC_Firewall_Port_Any;
					orig_pkt_info_ptr->dest_port = port;
					}
				else if (orig_pkt_info_ptr->src_info_ptr != OPC_NIL)
					{
					orig_pkt_info_ptr->src_port = port;
					orig_pkt_info_ptr->dest_port = IpC_Firewall_Port_Any;
					}
				else
					{
					orig_pkt_info_ptr->src_port = IpC_Firewall_Port_Any;
					orig_pkt_info_ptr->dest_port = port;
					} 					
				} 				
			else /* Mis-configuration */ 
				{
				orig_pkt_info_ptr->src_port = IpC_Firewall_Port_Any;  
				orig_pkt_info_ptr->dest_port = IpC_Firewall_Port_Any;  
				orig_pkt_info_ptr->protocol = IPC_PIX_ACL_SERVICE_PROTOCOL_INVALID;
				}
			}
		else
			{
			/* Read protocol and port information for this original packet information.	*/
			op_ima_obj_attr_get_int32 (orig_pkts_objid, "Protocol", &(orig_pkt_info_ptr->protocol));
 
			/* The port value is specified as a string. It can be a literal.	*/
			op_ima_obj_attr_get (orig_pkts_objid, "Port", &port_config_objid); 
			port_config_row_objid = op_topo_child (port_config_objid, OPC_OBJTYPE_GENERIC, 0); 
			op_ima_obj_attr_get_str (port_config_row_objid, "Port", sizeof (attr_str), attr_str); 		 			 			
			
			/* We assume that a single value is specified. If a range is specified (misconfiguration)	*/
			/* we pick only the minimum value.															*/
			ip_firewall_port_range_parse (attr_str, &port, &dummy_int);		
			if (IP_CHECKPOINT_IS_ENABLED (iprmd_ptr))
				{
				orig_pkt_info_ptr->src_port = IpC_Firewall_Port_Any;
				orig_pkt_info_ptr->dest_port = port;
				}
			else if (orig_pkt_info_ptr->src_info_ptr != OPC_NIL)
				{
				orig_pkt_info_ptr->src_port = port;
				orig_pkt_info_ptr->dest_port = IpC_Firewall_Port_Any;
				}
			else
				{
				orig_pkt_info_ptr->src_port = IpC_Firewall_Port_Any;
				orig_pkt_info_ptr->dest_port = port;
				} 					 			
			}
		}
	
	FRET (orig_pkt_info_ptr);
	}
	
static IpT_Nat_Xlated_Pkt_Info*
ip_nat_xlated_pkts_config_read (Objid xlated_pkts_objid, IpT_Rte_Module_Data* iprmd_ptr, 
	PrgT_String_Hash_Table* intf_alias_htable_ptr, int mode, const char* xlate_id_str)
	{
	Objid								src_config_objid, src_config_row_objid;
	Objid								dest_config_objid, dest_config_row_objid;
	Objid								port_config_row_objid, port_config_objid;
	char								attr_str [64];
	IpT_Nat_Xlated_Pkt_Info*			xlated_pkt_info_ptr;
	int									outgoing_intf_index;
	IpT_Interface_Info*					intf_info_ptr = OPC_NIL;
	Boolean								intf_flag;	
	int*								intf_tbl_index_ptr;	
	int									dummy_int, num_ipv4_interfaces, intf_index;
	InetT_Address						addr;
	char								pool_id_str [32], pool_hash_key [64];
	IpT_Acl_Ext_Object_Group			*net_obj_group_ptr;
	IpT_Acl_Ext_Addr_Pair*				net_obj_ptr;
	IpT_Acl_Ext_Object_Group*			service_obj_group_ptr;
	IpT_Acl_Ext_Port*					service_obj_ptr; 	
	OpT_Int32							port;
	
	/** Read in information that determines how a packet must be translated.	**/
	FIN (ip_nat_xlated_pkts_config_read ());
	
	xlated_pkt_info_ptr = (IpT_Nat_Xlated_Pkt_Info *) prg_cmo_alloc (nat_cmo_handle, sizeof (IpT_Nat_Xlated_Pkt_Info));
	xlated_pkt_info_ptr->src_info_ptr = (IpT_Nat_Xlated_Pkt_Addr_Info *) prg_cmo_alloc (nat_cmo_handle, sizeof (IpT_Nat_Xlated_Pkt_Addr_Info));
	xlated_pkt_info_ptr->dest_info_ptr = (IpT_Nat_Xlated_Pkt_Addr_Info *) prg_cmo_alloc (nat_cmo_handle, sizeof (IpT_Nat_Xlated_Pkt_Addr_Info));
	
	/****************************************************/
	/* Step 1: Determine the outgoing interface			*/
	/****************************************************/
	op_ima_obj_attr_get_str (xlated_pkts_objid, "Interface", sizeof (attr_str), attr_str);

	/* If no configuration is done, then we assume the translation to be valid 	*/
	/* on all interfaces. The interface specification is used only for dynamic	*/
	/* translations.															*/	
	if ((strcmp (attr_str, "All") == 0)|| (strcmp (attr_str, "Not Configured") == 0))
		outgoing_intf_index = IpC_Nat_Intf_Index_All;

	else
		{
		if (IP_PIX_IS_ENABLED (iprmd_ptr))
			{
			/* The interface name is an alias (inside/outside) if this is a PIX	*/
			/* node. The mapping between the alias an index is present in a 	*/
			/* hash table that has been passed to this function.				*/
			/* The mapping between the interface name (which is the NAT alias)	*/
			/* and the interface table index has been passed to this function.	*/
			intf_tbl_index_ptr = (int *) prg_string_hash_table_item_get (intf_alias_htable_ptr, attr_str);
			if (intf_tbl_index_ptr != OPC_NIL)
				outgoing_intf_index = *intf_tbl_index_ptr;
			else
				outgoing_intf_index = IpC_Nat_Intf_Index_All;
			}
		else
			{
			/* For IOS routers, the name is the physical intf name (IF0/IF1)	*/		
			inet_rte_is_local_intf_name (attr_str, iprmd_ptr, &outgoing_intf_index, &intf_info_ptr, InetC_Addr_Family_v4);
			if (intf_info_ptr == OPC_NIL)
				outgoing_intf_index = IpC_Nat_Intf_Index_All;
			}
			
		}
	
	/****************************************************/
	/* Step 2: Read in source information				*/
	/****************************************************/
	op_ima_obj_attr_get (xlated_pkts_objid, "Source", &src_config_objid);
	
	/* The attribute will have a single row due to row count restrictions.	*/
	src_config_row_objid = op_topo_child (src_config_objid, OPC_OBJTYPE_GENERIC, 0);
	
	op_ima_obj_attr_get_str (src_config_row_objid, "IP Address", sizeof (attr_str), attr_str);
	
	/* If Address Specified and Mode is not Overload map the address for 	*/
	/* static translation													*/
	if ((strcmp (attr_str, "Not Configured") != 0) && (mode != IpC_Nat_Mode_Overload_Symbol_Map ))
		{
		/* A valid address is configured on the attribute. Convert it to correct type.	*/
		xlated_pkt_info_ptr->src_info_ptr->addr = inet_address_create (attr_str, InetC_Addr_Family_v4);		
		}
	/* If address Specified and Mode is Overload, Need to create NAT pool	*/
	/* with overloaded IP Address. For CheckPoint if IP Address = 0.0.0.0	*/
	/* it means need to use outgoing interface IP address, i.e) need to 	*/
	/* create Nat Pool corresponding to each of the active interfaces		*/
	else if ((strcmp (attr_str, "Not Configured") != 0) && (mode == IpC_Nat_Mode_Overload_Symbol_Map ))
		{
		/* Address is not configured. Set the value to invalid.					*/
		xlated_pkt_info_ptr->src_info_ptr->addr = INETC_ADDRESS_INVALID; 


		/* If Address = 0.0.0.0 create one NAT pool corresponding to each of	*/
		/* outgoing interfaces with that interface IP address					*/
		if (strcmp (attr_str, "0.0.0.0") == 0)
			{
			sprintf (pool_id_str, "overload_Hide"); 
			
			/* Create multiple NAT pools corresponding to each of the outgoing itf*/
			num_ipv4_interfaces = ip_rte_num_interfaces_get (iprmd_ptr);

			for (intf_index = 0; intf_index < num_ipv4_interfaces; intf_index++)
				{
				intf_info_ptr = inet_rte_intf_tbl_access (iprmd_ptr, intf_index);

				if (intf_info_ptr == OPC_NIL)
					continue;

				/* Create single NAT pool for this interface						*/
				addr = inet_rte_v4intf_addr_get (intf_info_ptr);

				/* If the interface doesnt have valid IP address do not create  pool*/
				if ((addr.addr_family == InetC_Addr_Family_Invalid) || (addr.address.ipv4_addr == IPC_ADDR_INVALID))
					continue;

				/* The pool hash key must also contain an outgoing interface, which	*/
				/* is set to this interface index						 			*/
				sprintf (pool_hash_key, "%s-%d", pool_id_str, intf_index);
				
				/* Create the Nat Pool. Ensure that this pool doesnt exist already	*/
				if (!ip_nat_pool_exists (pool_hash_key, iprmd_ptr))
					ip_nat_pool_create (pool_hash_key, addr, INETC_ADDRESS_INVALID, "255.255.255.255", 
						OPC_FALSE /* not rotary */,  iprmd_ptr);

				/* pool_name set to "overload_Hide".  In Data plane dynamically 	*/
				/* determine the pool name based on out_intf index					*/
				if (xlated_pkt_info_ptr->src_info_ptr->pool_name == OPC_NIL)
					xlated_pkt_info_ptr->src_info_ptr->pool_name = prg_string_copy (pool_id_str); 			 				
				
				}

			if (xlated_pkt_info_ptr->src_info_ptr->pool_name == OPC_NIL) 
				{
				char msg_str [1024];

				/* Mis-Configuration */
				sprintf (msg_str, 
								"WARNING: \n"
								" Translation configuration %s will be treated as NAT 0 \n"
								" (identity NAT).\n"
								"\n"
								"Reason(s): \n"
								" Invalid configuration of Translated Packets field. Translation mode \n"
								" has been set to \"Overload\" to interface address for the Source field,\n"
								" but there is not valid interface or interface with valid ipv4 address \n"
								"\n"
								"Suggestion(s): \n"
								" Please check the specified translation configuration.\n", 
								xlate_id_str);
				ip_nl_nat_invalid_config_log_write (msg_str);
				op_prg_mem_free (xlated_pkt_info_ptr->src_info_ptr);
				xlated_pkt_info_ptr->src_info_ptr = OPC_NIL; 				
				}
			}
		else
			{
			/* Create single NAT pool with this IP Address						*/
			sprintf (pool_id_str, "overload_%s", attr_str);
			
			/* The pool hash key must also contain an outgoing interface, which	*/
			/* is set to "All", since this overload pool is valid for all		*/
			/* interfaces.														*/
			sprintf (pool_hash_key, "%s-%d", pool_id_str, IpC_Nat_Intf_Index_All);

			/* Create the Nat Pool. Ensure that this pool doesnt exist already	*/
			if (!ip_nat_pool_exists(pool_hash_key, iprmd_ptr))
				ip_nat_pool_create (pool_hash_key, inet_address_create (attr_str, InetC_Addr_Family_v4), 
					INETC_ADDRESS_INVALID, "255.255.255.255", OPC_FALSE /* not rotary */,  iprmd_ptr);

			xlated_pkt_info_ptr->src_info_ptr->pool_name = prg_string_copy (pool_id_str); 			
			}
		}
	/* Network Object Group is configured. It can be either static address  */
	/* or Overload translation												*/
	else if (op_ima_obj_attr_get_str (src_config_row_objid, "Network Object Group", sizeof (attr_str), attr_str) &&
					(strcmp (attr_str, "Not Configured") != 0))
		{
		/* Get reference to the Object Group definition */
		sprintf(pool_hash_key, "Network-%s", attr_str);
		net_obj_group_ptr = (IpT_Acl_Ext_Object_Group *)
				prg_string_hash_table_item_get (iprmd_ptr->object_group_htable_ptr, pool_hash_key); 		

		if ((net_obj_group_ptr != OPC_NIL) && (net_obj_group_ptr->type == IpC_Acl_Ext_Object_Group_Network) &&
			(ip_pix_object_group_get_num_configuration (net_obj_group_ptr) == 1) &&
			!ip_pix_object_group_has_sub_groups (net_obj_group_ptr) ) 
			{
			/* Get the first configuration element and map to (address, smask)		*/
			net_obj_ptr = (IpT_Acl_Ext_Addr_Pair *) prg_vector_access (net_obj_group_ptr->object_vptr, 0); 
				
			/* If CheckPoint Source Address can be Overloaded or Statically translated 	*/
			/* Use the Translation type to determine if it is overload or static		*/ 
			/* Static translation need to be single network - map to Address Range		*/ 
			if (mode == IpC_Nat_Mode_Static_Symbol_Map)
				{
				xlated_pkt_info_ptr->src_info_ptr->addr = net_obj_ptr->network_address;  
				}
			/* Overload translation can include only one host IP Address				*/ 
			else if (mode == IpC_Nat_Mode_Overload_Symbol_Map)
				{
				/* Make sure its a host address (/32)								*/
				if (net_obj_ptr->value.wildcard_complement != IpI_Broadcast_Addr)
					{
					char msg_str [1024];
					
					/* Mis-Configuration */
					sprintf (msg_str, 
									"WARNING: \n"
									" Translation configuration %s will be treated as NAT 0 \n"
									" (identity NAT).\n"
									"\n"
									"Reason(s): \n"
									" Invalid configuration of Translated Packets field. Translation mode \n"
									" has been set to \"Overload\" for the Source field, but translated \n"
									" address is not a host address.\n"
									"\n"
									"Suggestion(s): \n"
									" Please check the specified translation configuration.\n", 
									xlate_id_str);
					ip_nl_nat_invalid_config_log_write (msg_str);
					op_prg_mem_free (xlated_pkt_info_ptr->src_info_ptr);
					xlated_pkt_info_ptr->src_info_ptr = OPC_NIL;
					}

				/* Create single NAT pool with this IP Address						*/
				sprintf (pool_id_str, "overload_%s", net_obj_group_ptr->name);
				
				/* The pool hash key must also contain an outgoing interface, which	*/
				/* is set to "All", since this overload pool is valid for all		*/
				/* interfaces.														*/
				sprintf (pool_hash_key, "%s-%d", pool_id_str, IpC_Nat_Intf_Index_All);

				/* Create the Nat Pool. Ensure that this pool doesnt exist already	*/
				if (!ip_nat_pool_exists(pool_hash_key, iprmd_ptr)) 				
					ip_nat_pool_create (pool_hash_key, net_obj_ptr->network_address, 
						INETC_ADDRESS_INVALID, "255.255.255.255", OPC_FALSE /* not rotary */,  iprmd_ptr);

				xlated_pkt_info_ptr->src_info_ptr->pool_name = prg_string_copy (pool_id_str); 			 
				}
			/* CheckPoint doesnt support Dynamic NAT */
			else
				{
				/* Mis-configuration */ 
				op_prg_mem_free (xlated_pkt_info_ptr->src_info_ptr);
				xlated_pkt_info_ptr->src_info_ptr = OPC_NIL;
				}  			
			}
		else
			/* Mis-configuration */
			{
			op_prg_mem_free (xlated_pkt_info_ptr->src_info_ptr);
			xlated_pkt_info_ptr->src_info_ptr = OPC_NIL;
			}
		}
	else
		{
		/* Address is not configured. Set the value to invalid.	*/
		xlated_pkt_info_ptr->src_info_ptr->addr = INETC_ADDRESS_INVALID;
		
		/* If the interface is set to "yes", then we must resolve the interface value.	*/
		op_ima_obj_attr_get (src_config_row_objid, "Interface", &intf_flag);
		if (intf_flag == OPC_BOOLINT_ENABLED)
			{
			if (outgoing_intf_index != IpC_Nat_Intf_Index_All)
				{
				/* For IOS routers, intf_info_ptr is already resolved.	*/
				if (intf_info_ptr == OPC_NIL)
					intf_info_ptr = ip_rte_intf_tbl_access (iprmd_ptr, outgoing_intf_index);
				
				addr = inet_rte_v4intf_addr_get (intf_info_ptr);
					
				/* The translation is using an interface. It could be static PAT or	*/
				/* overload PAT, depending on the translation mode. 				*/
				if (mode == IpC_Nat_Mode_Overload_Symbol_Map)
					{					
					/* For overload PAT, then we need to create a PAT pool that will be	*/
					/* valid for packets coming in on all interfaces. The name used for	*/
					/* the pool will be a combination of a overloaded intf_index and the*/
					/* keyword overload. A /32 subnet mask is used since a single 		*/
					/* Address is specified.											*/
					sprintf (pool_id_str, "overload%d", outgoing_intf_index);
					
					/* The pool hash key must also contain an outgoing interface, which	*/
					/* is set to "All", since overload pools are valid for all 			*/
					/* interfaces of a given type (inside/outside).						*/
					sprintf (pool_hash_key, "%s-%d", pool_id_str, IpC_Nat_Intf_Index_All);

					/* Create the Nat Pool. Ensure that this pool doesnt exist already	*/
					if (!ip_nat_pool_exists(pool_hash_key, iprmd_ptr)) 					
						ip_nat_pool_create (pool_hash_key, addr, INETC_ADDRESS_INVALID, "255.255.255.255", 
							OPC_FALSE /* not rotary */,  iprmd_ptr);

					xlated_pkt_info_ptr->src_info_ptr->pool_name = prg_string_copy (pool_id_str);
					}
				else
					{
					/* For static PAT, this implies a port address translation for the	*/
					/* interface address. The mask used will be /32 (from orig pkts		*/					
					/* info structure.													*/
					xlated_pkt_info_ptr->src_info_ptr->addr = inet_address_copy (addr);			
					}
				}
			else
				{
				/* Interface is set to "Yes", but an interface name is not specified.	*/
				/* This configuration is not valid. Treat this as NAT 0.				*/
				char msg_str [1024];
				sprintf (msg_str, 
					"WARNING: \n"
					" Translation configuration %s will be treated as NAT 0 \n"
					" (identity NAT).\n"
					"\n"
					"Reason(s): \n"
					" Invalid configuration of Translated Packets field. Interface \n"
					" has been set to \"Yes\" in the Source field, but no \n"
					" interface has been specified.\n"
					"\n"
					"Suggestion(s): \n"
					" Please check the specified translation configuration.\n",
					xlate_id_str);
				
				ip_nl_nat_invalid_config_log_write (msg_str);
					
				if (LTRACE_NAT_CONFIG_ACTIVE)
					op_prg_odb_print_major (msg_str, OPC_NIL); 
				
				op_prg_mem_free (xlated_pkt_info_ptr->src_info_ptr);
			   	op_prg_mem_free (xlated_pkt_info_ptr->dest_info_ptr);
				xlated_pkt_info_ptr->src_info_ptr = OPC_NIL;
				xlated_pkt_info_ptr->dest_info_ptr = OPC_NIL;
				}
			}
		else
			{
			/* Source address/mask have not been specified. Interface keyword has also 	*/
			/* not been specified. Check for a pool definition.							*/
			op_ima_obj_attr_get_str (src_config_row_objid, "Pool", sizeof (attr_str), attr_str);
			if (strcmp (attr_str, "Not Configured") != 0)
				{
				/* The pool ID is stored here. At the time of picking an address, we must	*/
				/* try in two pools, one would be the pool specified on the interface		*/
				/* "<pool_id>-<intf_id>", and the other would be the global pool "<pool-id>"*/
				/* This is because pools may be defined per interface or globally, and at	*/
				/* this point we do not know which pool has been configured and which has	*/
				/* to be used.																*/
				xlated_pkt_info_ptr->src_info_ptr->pool_name = (char *) prg_cmo_alloc (nat_cmo_handle, (strlen (attr_str) + 1)*sizeof (char));
				strcpy (xlated_pkt_info_ptr->src_info_ptr->pool_name, attr_str);
				}
			else
				{
				/* The source information for this translation has not been configured.	*/
				op_prg_mem_free (xlated_pkt_info_ptr->src_info_ptr);
				xlated_pkt_info_ptr->src_info_ptr = OPC_NIL;
				}
			}
		} /* End Else (if source address and mask are NOT configured.)	*/
	
	/****************************************************/
	/* Step 2: Read in destination information			*/
	/****************************************************/

	/* This must be done only if certain misconfigurations have not yet been detected.	*/
	if (OPC_NIL != xlated_pkt_info_ptr->dest_info_ptr)
		{
		op_ima_obj_attr_get (xlated_pkts_objid, "Destination", &dest_config_objid);
		
		/* The attribute will have a single row due to row count restriction.	*/
		dest_config_row_objid = op_topo_child (dest_config_objid, OPC_OBJTYPE_GENERIC, 0);
		
		op_ima_obj_attr_get_str (dest_config_row_objid, "IP Address", sizeof (attr_str), attr_str);
		
		if (strcmp (attr_str, "Not Configured") != 0)
			{
			/* A valid address is configured on the attribute. Convert it to correct type.	*/
			xlated_pkt_info_ptr->dest_info_ptr->addr = inet_address_create (attr_str, InetC_Addr_Family_v4);		
			}
		/* Network Object Group is configured. It can be only static translation*/
		else if (op_ima_obj_attr_get_str (dest_config_row_objid, "Network Object Group", sizeof (attr_str), attr_str) &&
						(strcmp (attr_str, "Not Configured") != 0)) 
			{
			/* Get reference to the Object Group definition */
			sprintf(pool_hash_key, "Network-%s", attr_str);
			net_obj_group_ptr = (IpT_Acl_Ext_Object_Group *)
					prg_string_hash_table_item_get (iprmd_ptr->object_group_htable_ptr, pool_hash_key); 		

			
			/* CheckPoint doesnt support Dynamic NAT or Overload NAT for destination 	*/
			/* Static translation need to be single network - map to Address Range		*/ 
			/* Cannot use "mode" to determine whether it is static translation as		*/
			/* "mode" indicates translation mode for source address only				*/
			
			/* Check if the Network Object Group has only one address range configured */ 		
			if ((net_obj_group_ptr != OPC_NIL) && (net_obj_group_ptr->type == IpC_Acl_Ext_Object_Group_Network) &&
				(ip_pix_object_group_get_num_configuration (net_obj_group_ptr) == 1) &&
				!ip_pix_object_group_has_sub_groups (net_obj_group_ptr) ) 
				{
				/* Get the first configuration element and map to (address, smask)		*/
				net_obj_ptr = (IpT_Acl_Ext_Addr_Pair *) prg_vector_access (net_obj_group_ptr->object_vptr, 0);
				xlated_pkt_info_ptr->dest_info_ptr->addr = net_obj_ptr->network_address; 			
				}
			else
				/* Mis-configuration */
				{
				op_prg_mem_free (xlated_pkt_info_ptr->dest_info_ptr);
				xlated_pkt_info_ptr->dest_info_ptr = OPC_NIL; 			
				}
			}
		else
			{
			/* Destination address has not been set.	*/
			xlated_pkt_info_ptr->dest_info_ptr->addr = INETC_ADDRESS_INVALID;
			
			/* If the interface is set to "yes", then we must resolve the interface value.	*/
			op_ima_obj_attr_get (dest_config_row_objid, "Interface", &intf_flag);
			if (intf_flag == OPC_BOOLINT_ENABLED)
				{
				if (outgoing_intf_index != IpC_Nat_Intf_Index_All)
					{			
					intf_info_ptr = ip_rte_intf_tbl_access (iprmd_ptr, outgoing_intf_index);
					addr = inet_rte_v4intf_addr_get (intf_info_ptr);
			
					/* The translation is using an interface. It could be static PAT or	*/
					/* overload PAT, depending on the translation mode. 				*/
					if (mode == IpC_Nat_Mode_Overload_Symbol_Map)
						{					
						/* For overload PAT, then we need to create a PAT pool that will be	*/
						/* valid for packets coming in on all interfaces. The name used for	*/
						/* the pool will be a combination of a unique integer and the	 	*/
						/* keyword overload. A /32 subnet mask is used since a single 		*/
						/* Address is specified.											*/
						sprintf (pool_id_str, "overload%d", outgoing_intf_index);
						
						/* The pool hash key must also contain an outgoing interface, which	*/
						/* is set to "All", since overload pools are valid for all 			*/
						/* interfaces of a given type (inside/outside).						*/
						sprintf (pool_hash_key, "%s-%d", pool_id_str, IpC_Nat_Intf_Index_All);
						
						if (!ip_nat_pool_exists(pool_hash_key, iprmd_ptr)) 					 
							ip_nat_pool_create (pool_hash_key, addr, INETC_ADDRESS_INVALID, "255.255.255.255", 
								OPC_FALSE /* not rotary */,  iprmd_ptr);
						}
					else
						{
						/* For static PAT, this implies a port address translation for the	*/
						/* interface address. The mask used will be /32 (from orig pkt		*/					
						/* info object).													*/
						xlated_pkt_info_ptr->src_info_ptr->addr = inet_address_copy (addr);
						}
					}
				else
					{
					/* Interface is set to "Yes", but an interface name is not specified.	*/
					/* This configuration is not valid. Treat this as NAT 0.				*/
					char msg_str [1024];
					sprintf (msg_str, 
						"WARNING: \n"
						" Translation configuration %s will be treated as NAT 0 \n"
						" (identity NAT).\n"
						"\n"
						"Reason(s): \n"
						" Invalid configuration of Translated Packets field. Interface \n"
						" has been set to \"Yes\" in the Destination field, but no \n"
						" interface has been specified.\n"
						"\n"
						"Suggestion(s): \n"
						" Please check the specified translation configuration.\n",
						xlate_id_str);

					ip_nl_nat_invalid_config_log_write (msg_str);

					if (LTRACE_NAT_CONFIG_ACTIVE)
						op_prg_odb_print_major (msg_str, OPC_NIL); 

					op_prg_mem_free (xlated_pkt_info_ptr->src_info_ptr);
					op_prg_mem_free (xlated_pkt_info_ptr->dest_info_ptr);
					xlated_pkt_info_ptr->src_info_ptr = OPC_NIL;
					xlated_pkt_info_ptr->dest_info_ptr = OPC_NIL;
					}
				}
			else
				{
				/* Check if a pool name has been specified.	*/
				op_ima_obj_attr_get_str (dest_config_row_objid, "Pool", sizeof (attr_str), attr_str);
				if (strcmp (attr_str, "Not Configured") != 0)
					{
					/* The pool ID is stored here. At the time of picking an address, we must	*/
					/* try in two pools, one would be the pool specified on the interface		*/
					/* "<pool_id>-<intf_id>", and the other would be the global pool "<pool-id>"*/
					/* This is because pools may be defined per interface or globally, and at	*/
					/* this point we do not know which pool has been configured and which has	*/
					/* to be used.																*/
					xlated_pkt_info_ptr->dest_info_ptr->pool_name = (char *) prg_cmo_alloc (nat_cmo_handle, (strlen (attr_str) + 1) * sizeof (char));
					strcpy (xlated_pkt_info_ptr->dest_info_ptr->pool_name, attr_str);
					}
				else
					{
					/* Neither IP address nor Interface keyword has been specified.  	*/
					/* Destination information has not been configured.					*/
					op_prg_mem_free (xlated_pkt_info_ptr->dest_info_ptr);
					xlated_pkt_info_ptr->dest_info_ptr = OPC_NIL;
					}
				}
			}
		}
	
	/* If neither source information nor destination information has been 	*/
	/* correctly specified, then this configuration cannot be used.			*/
	if ((xlated_pkt_info_ptr->src_info_ptr == OPC_NIL) && (xlated_pkt_info_ptr->dest_info_ptr == OPC_NIL))
		{
		if (LTRACE_NAT_CONFIG_ACTIVE)
			{
			op_prg_odb_print_major ("Translated Packets: Source and Destination has been set to Not Configured",
				"or is invalid. This will be treated as a NAT 0 specification", OPC_NIL);
			}
		op_prg_mem_free (xlated_pkt_info_ptr);
		xlated_pkt_info_ptr = OPC_NIL;
		}
	else
		{
		/* The port value can be a single port or a port group				*/
		op_ima_obj_attr_get (xlated_pkts_objid, "Port", &port_config_objid); 
		port_config_row_objid = op_topo_child (port_config_objid, OPC_OBJTYPE_GENERIC, 0); 
		op_ima_obj_attr_get_str (port_config_row_objid, "Service Object Group", sizeof (attr_str), attr_str); 		
		if (strcmp(attr_str, "Not Configured") != 0)
			{
			/* Service Object Group is configured */ 
			/* Get reference to the Object Group definition */
			sprintf(pool_hash_key, "Service-%s", attr_str);
			service_obj_group_ptr = (IpT_Acl_Ext_Object_Group *)
					prg_string_hash_table_item_get (iprmd_ptr->object_group_htable_ptr, pool_hash_key); 		

			if ((service_obj_group_ptr != OPC_NIL) && (service_obj_group_ptr->type == IpC_Acl_Ext_Object_Group_Service) &&
				(ip_pix_object_group_get_num_configuration (service_obj_group_ptr) == 1) &&
				!ip_pix_object_group_has_sub_groups (service_obj_group_ptr) ) 
				{
				/* Get the first configuration element and map to service				   */
				service_obj_ptr = (IpT_Acl_Ext_Port *) prg_vector_access (service_obj_group_ptr->object_vptr, 0);
				
				if (service_obj_ptr->port_array_size == 1)
					port = service_obj_ptr->value.port_values_array[0].port_value;
				else
					/* Mis-Configuration*/
					port = IpC_Firewall_Port_Any; 
				
				/* For CheckPoint the port is always destination port 					*/
				/* For IOS, PIX only source or destination will be specified in a rule 	*/
				/* in which case map to source or dest port respectively */
				if (IP_CHECKPOINT_IS_ENABLED (iprmd_ptr))
					{
					xlated_pkt_info_ptr->src_port = IpC_Firewall_Port_Any;
					xlated_pkt_info_ptr->dest_port = port;
					}
				else if (xlated_pkt_info_ptr->src_info_ptr != OPC_NIL)
					{
					xlated_pkt_info_ptr->src_port = port;
					xlated_pkt_info_ptr->dest_port = IpC_Firewall_Port_Any;
					}
				else
					{
					xlated_pkt_info_ptr->src_port = IpC_Firewall_Port_Any;
					xlated_pkt_info_ptr->dest_port = port;
					} 				 	
				}
			else
				/* Mis-configuration */
				{
				xlated_pkt_info_ptr->src_port = IpC_Firewall_Port_Any;
				xlated_pkt_info_ptr->dest_port = IpC_Firewall_Port_Any;
				} 				
			} 
		else
			{
			/* Set the outgoing interface information.	*/
			xlated_pkt_info_ptr->intf_index = outgoing_intf_index;
			
			/* Read in the port information.	*/
			op_ima_obj_attr_get (xlated_pkts_objid, "Port", &port_config_objid); 
			port_config_row_objid = op_topo_child (port_config_objid, OPC_OBJTYPE_GENERIC, 0); 
			op_ima_obj_attr_get_str (port_config_row_objid, "Port", sizeof (attr_str), attr_str); 		 			
			
			/* The port string will have a single integer/literal.	*/
			ip_firewall_port_range_parse (attr_str, &port, &dummy_int);

			if (IP_CHECKPOINT_IS_ENABLED (iprmd_ptr))
				{
				xlated_pkt_info_ptr->src_port = IpC_Firewall_Port_Any;
				xlated_pkt_info_ptr->dest_port = port;
				}
			else if (xlated_pkt_info_ptr->src_info_ptr != OPC_NIL)
				{
				xlated_pkt_info_ptr->src_port = port;
				xlated_pkt_info_ptr->dest_port = IpC_Firewall_Port_Any;
				}
			else
				{
				xlated_pkt_info_ptr->src_port = IpC_Firewall_Port_Any;
				xlated_pkt_info_ptr->dest_port = port;
				} 				 	 			
			}
		}
		
	
	FRET (xlated_pkt_info_ptr);
	}

#if 0
static void
ip_nat_xlate_config_destroy (IpT_Nat_Xlate_Config *xlate_config_ptr)
	{
	FIN (ip_nat_xlate_config_destroy (xlate_config_ptr));
	
	if (xlate_config_ptr->orig_pkt_info_ptr != OPC_NIL)
		ip_nat_orig_pkt_info_destroy (xlate_config_ptr->orig_pkt_info_ptr);
	
	if (xlate_config_ptr->xlated_pkt_info_ptr != OPC_NIL)
		ip_nat_xlated_pkt_info_destroy (xlate_config_ptr->xlated_pkt_info_ptr);
	
	op_prg_mem_free (xlate_config_ptr);
	
	FOUT;
	}

static void
ip_nat_orig_pkt_info_destroy (IpT_Nat_Orig_Pkt_Info *orig_pkt_info_ptr)
	{
	FIN (ip_nat_orig_pkt_info_destroy (orig_pkt_info_ptr));
	
	if (orig_pkt_info_ptr->src_info_ptr != OPC_NIL)
		ip_nat_orig_pkt_addr_info_destroy (orig_pkt_info_ptr->src_info_ptr);
	
	if (orig_pkt_info_ptr->dest_info_ptr != OPC_NIL)
		ip_nat_orig_pkt_addr_info_destroy (orig_pkt_info_ptr->dest_info_ptr);	
	
	op_prg_mem_free (orig_pkt_info_ptr);
	
	FOUT;
	}

static void
ip_nat_orig_pkt_addr_info_destroy (IpT_Nat_Orig_Pkt_Addr_Info *orig_pkt_addr_info_ptr)
	{
	
	FIN (ip_nat_orig_pkt_addr_info_destroy (orig_pkt_addr_info_ptr));
	
	switch (orig_pkt_addr_info_ptr->type)
		{
		case (IpC_Nat_Pkt_Info_Type_Addr):
			inet_address_destroy (orig_pkt_addr_info_ptr->addr);
			break;
		
		case (IpC_Nat_Pkt_Info_Type_ACL):
			/* A pointer to ACL list structure is stored. This must NOT be freed by ip_nat.	*/
			break;
		
		case (IpC_Nat_Pkt_Info_Type_Route_Map):
			op_prg_mem_free (orig_pkt_addr_info_ptr->route_map_name);
			break;
		
		default:
			break;
		}
	op_prg_mem_free (orig_pkt_addr_info_ptr);
	
	FOUT;
	}

static void 
ip_nat_xlated_pkt_info_destroy (IpT_Nat_Xlated_Pkt_Info *xlated_pkt_info_ptr)
	{
	FIN (ip_nat_xlated_pkt_info_destroy (xlated_pkt_info_ptr));
	
	if (xlated_pkt_info_ptr->src_info_ptr != OPC_NIL)
		ip_nat_xlated_pkt_addr_info_destroy (xlated_pkt_info_ptr->src_info_ptr);
	
	if (xlated_pkt_info_ptr->dest_info_ptr != OPC_NIL)
		ip_nat_xlated_pkt_addr_info_destroy (xlated_pkt_info_ptr->dest_info_ptr);		
	
	op_prg_mem_free (xlated_pkt_info_ptr);
	
	FOUT;
	}

static void 
ip_nat_xlated_pkt_addr_info_destroy (IpT_Nat_Xlated_Pkt_Addr_Info *xlated_pkt_addr_info_ptr)
	{
	FIN (ip_nat_xlated_pkt_addr_info_destroy (xlated_pkt_addr_info_ptr));
	
	inet_address_destroy (xlated_pkt_addr_info_ptr->addr);
	
	if (xlated_pkt_addr_info_ptr->pool_name != OPC_NIL)
		op_prg_mem_free (xlated_pkt_addr_info_ptr->pool_name);
	
	op_prg_mem_free (xlated_pkt_addr_info_ptr);
	
	FOUT;
	}

#endif

static PrgT_String_Hash_Table*
ip_nat_intf_info_read (Objid nat_config_objid, PrgT_String_Hash_Table* xlation_config_htable_ptr, IpT_Rte_Module_Data* iprmd_ptr)	
	{
	Objid								intf_info_objid;
	int									num_intf, intf_index;
	PrgT_String_Hash_Table*				intf_info_htable_ptr;
	List*								intf_info_lptr;
	IpT_Nat_Intf_Info*					intf_info_ptr;
	IpT_Intf_Name_Objid_Table_Handle	intf_name_lookup_table;
	IpT_Interface_Info*					ip_iface_info_ptr;
	
	/** This function sets up the translation information for each incoming	intf.	**/
	FIN (ip_nat_intf_info_read (nat_config_objid, xlation_config_htable_ptr, iprmd_ptr));
	
	/* Create the hash table in which the information will be stored.	*/
	intf_info_htable_ptr = prg_string_hash_table_create (32, 32);
	
	/* Build the intf_name -> objid mapping table. This table will be used	*/
	/* to loop through all interfaces. The table contains physical, sub 	*/
	/* and logical interfaces.												*/
	intf_name_lookup_table = ip_rte_proto_intf_attr_objid_table_build (nat_config_objid);
	
	num_intf = ip_rte_num_interfaces_get (iprmd_ptr);
	
	for (intf_index = 0; intf_index < num_intf; intf_index++)
		{
		ip_iface_info_ptr = ip_rte_intf_tbl_access (iprmd_ptr, intf_index);
		
		intf_info_objid = ip_rte_proto_intf_attr_objid_table_lookup (intf_name_lookup_table, ip_iface_info_ptr);
		
		if (intf_info_objid != OPC_OBJID_INVALID)
			{
			/* Read configured translations.	*/
			intf_info_ptr = ip_nat_per_intf_config_read (intf_info_objid, xlation_config_htable_ptr, intf_info_htable_ptr, 
				intf_index, iprmd_ptr);				
			}
		}
	
	/* The lookup table is no longer needed.	*/
	ip_rte_proto_intf_attr_objid_table_destroy (intf_name_lookup_table);
	
	/* After all the interfaces have been parsed, the translation list in each	*/
	/* interface must be sorted based the xlation type (NAT 0 translations take	*/
	/* priority over static translations which in turn take priority over		*/
	/* dynamic translations.													*/
	intf_info_lptr = prg_string_hash_table_values_get (intf_info_htable_ptr);
	
	/* Get num_intfs again, since there may be reverse mappings created due to	*/
	/* static translations.														*/	
	num_intf = op_prg_list_size (intf_info_lptr);
	
	for (intf_index = 0; intf_index < num_intf; intf_index++)
		{
		intf_info_ptr = (IpT_Nat_Intf_Info *) op_prg_list_remove (intf_info_lptr, OPC_LISTPOS_HEAD);

		/* Sort the source address xlations and the destination address xlations.	*/
		op_prg_list_sort (intf_info_ptr->xlations_lptr_array [IpC_Nat_Hdr_Fd_Src], ip_nat_xlations_compare);
		op_prg_list_sort (intf_info_ptr->xlations_lptr_array [IpC_Nat_Hdr_Fd_Dest], ip_nat_xlations_compare);
		}
	
	/* The cells have been freed by doing an op_prg_list_REMOVE. 	*/
 	/* Free memory associated with the list structure.				*/
	op_prg_mem_free (intf_info_lptr);
			
	FRET (intf_info_htable_ptr);
	}

static IpT_Nat_Intf_Info*
ip_nat_intf_info_get (PrgT_String_Hash_Table* intf_info_htable_ptr, int intf_index, Boolean create_new)
	{
	char						hash_key [16];
	IpT_Nat_Intf_Info*			intf_info_ptr = OPC_NIL;
	void*						dummy_ptr;
	
	/** Retrieve interface information object. Create new one if desired.	*/	
	FIN (ip_nat_intf_info_get (intf_info_htable_ptr, intf_index, create_new));
	
	oms_string_hash_key_from_int32 (hash_key, intf_index);
	
	/* Check to see if an entry exists for this interface. Create one if necessary.	*/
	intf_info_ptr = (IpT_Nat_Intf_Info *) prg_string_hash_table_item_get (intf_info_htable_ptr, hash_key);
	
	if ((intf_info_ptr == OPC_NIL) && (create_new == OPC_TRUE))
		{	
		/* Create a new interface information structure.	*/
		intf_info_ptr = (IpT_Nat_Intf_Info *) prg_cmo_alloc (nat_cmo_handle, sizeof (IpT_Nat_Intf_Info));	
		prg_string_hash_table_item_insert (intf_info_htable_ptr, hash_key, intf_info_ptr, &dummy_ptr);
		intf_info_ptr->xlations_lptr_array = (List **) prg_cmo_alloc (nat_cmo_handle, sizeof (List *) * IpC_Nat_Hdr_Fd_Num_Fds);
		intf_info_ptr->xlate_database_lptr_array = (List **) prg_cmo_alloc (nat_cmo_handle, sizeof (List *) * IpC_Nat_Hdr_Fd_Num_Fds);
		intf_info_ptr->xlations_lptr_array [IpC_Nat_Hdr_Fd_Src] = op_prg_list_create ();
		intf_info_ptr->xlations_lptr_array [IpC_Nat_Hdr_Fd_Dest] = op_prg_list_create ();
		intf_info_ptr->xlate_database_lptr_array [IpC_Nat_Hdr_Fd_Src] = op_prg_list_create ();
		intf_info_ptr->xlate_database_lptr_array [IpC_Nat_Hdr_Fd_Dest] = op_prg_list_create ();
		
		/* By default, we assume the status to be inside. The status field is used only	*/
		/* in the case of regular IOS routers (no PIX parameters on the device).		*/
		intf_info_ptr->status = IPC_NAT_INTF_STATUS_INSIDE;
		}
	
	FRET (intf_info_ptr);
	}
	

static IpT_Nat_Intf_Info* 
ip_nat_per_intf_config_read (Objid intf_info_objid, PrgT_String_Hash_Table* xlation_config_htable_ptr, 
	PrgT_String_Hash_Table* intf_info_htable_ptr, int intf_index, IpT_Rte_Module_Data* iprmd_ptr)
	{	
	IpT_Nat_Intf_Info			*intf_info_ptr, *reverse_intf_info_ptr;
	char						xlation_id [32], dual_xlation_key_str [80], intf_name [64];
	int							reverse_intf_index;
	Objid						xlation_objid, xlation_row_objid;
	int							num_xlations, xlation_index;
	IpT_Nat_Xlate_Config		*xlation_config_ptr, *reverse_xlation_config_ptr;
	IpT_Nat_Xlated_Pkt_Info*	reverse_xlated_pkt_info_ptr;
	IpT_Nat_Orig_Pkt_Info*		reverse_orig_pkt_info_ptr;
	Boolean						invalid_config 		= OPC_FALSE;
	
	/** This function reads the translations and security level of each interface.	**/
	/** For static NAT definitions, a NAT translation in the reverse direction		**/
	/** is also set up.																**/
	FIN (ip_nat_per_intf_config_read (args));

	/* Retrieve the interface information from the index. We can indicate to the 	*/
	/* function if we want to create an object, if one is not found.				*/
	/* A unique string representation of the intf index is used as a hash key for the 	*/
	/* interface information. This makes retrieval easier at the time of processing		*/
	/* data.																			*/	
	intf_info_ptr = ip_nat_intf_info_get (intf_info_htable_ptr, intf_index, OPC_TRUE /* create new if necessary	*/);
	
	/* The name is stored for use in debug traces/reports etc.	*/
	op_ima_obj_attr_get_str (intf_info_objid, "Name", 64, intf_name);
	intf_info_ptr->name = prg_string_copy (intf_name);
	
	/* Read in the statuc field. It is useful for IOS routers.	*/
	op_ima_obj_attr_get_int32 (intf_info_objid, "Status", &(intf_info_ptr->status));
	
	/* If FIREWALL is not enabled on this node (this is an IOS router) and the interface is	*/
	/* neither inside or outside, then log a simulation message and set the interface	*/
	/* type to inside. The choice of default is arbitrary.								*/
	if ((!IP_FIREWALL_IS_ENABLED (iprmd_ptr)) && (intf_info_ptr->status == IPC_NAT_INTF_STATUS_NA))
		{
		ip_nl_nat_ios_intf_status_log_write (intf_info_ptr->name);
		if (LTRACE_NAT_ACTIVE)
			{
			op_prg_odb_print_major ("The interface status under NAT Parameters for the following",
				"interface has been set to N/A. This value is not", 
				"allowed for IOS routers. This interface will be ",
				"treated as an inside interface:",
				intf_info_ptr->name,
				OPC_NIL);
			}
		intf_info_ptr->status = IPC_NAT_INTF_STATUS_INSIDE;
		}
	
	/* The status of the interface is set to Inside, Outside or NA.		*/
	/* We need to store the interface index of the outside interface	*/
	/* in order to later determine if a packet is inbound or outbound.	*/			
	if (intf_info_ptr->status == IPC_NAT_INTF_STATUS_OUTSIDE)
			iprmd_ptr->nat_info_ptr->outside_intf_index = intf_index;
	
	op_ima_obj_attr_get (intf_info_objid, "Translations", &xlation_objid);
	
	num_xlations = op_topo_child_count (xlation_objid, OPC_OBJTYPE_GENERIC);
			
	/* Loop through all the translation IDs configured on this interface.	*/
	for (xlation_index = 0; xlation_index < num_xlations; xlation_index++)
		{
		xlation_row_objid = op_topo_child (xlation_objid, OPC_OBJTYPE_GENERIC, xlation_index);
		op_ima_obj_attr_get_str (xlation_row_objid, "Name", sizeof (xlation_id), xlation_id);
		
		xlation_config_ptr = (IpT_Nat_Xlate_Config *) prg_string_hash_table_item_get (xlation_config_htable_ptr, xlation_id);
		
		if (xlation_config_ptr == OPC_NIL)
			{
			if (LTRACE_NAT_CONFIG_ACTIVE)
				{
				op_prg_odb_print_major ("Invalid Interface Information specification for interface:",
					ip_rte_intf_name_get (inet_rte_intf_tbl_access (iprmd_ptr, intf_index)), 
					"Specified Translation ID does not exist in Translation Configuration",
					xlation_id,
					OPC_NIL);
				}
			continue;
			}
		
		/* If the source address is defined, add to the source xlation list, otherwise add	*/
		/* to the destination xlation list.													*/
		if(xlation_config_ptr->orig_pkt_info_ptr->src_info_ptr != OPC_NIL)
			op_prg_list_insert (intf_info_ptr->xlations_lptr_array [IpC_Nat_Hdr_Fd_Src], xlation_config_ptr, OPC_LISTPOS_TAIL);
		else
			op_prg_list_insert (intf_info_ptr->xlations_lptr_array [IpC_Nat_Hdr_Fd_Dest], xlation_config_ptr, OPC_LISTPOS_TAIL);
		
		if (xlation_config_ptr->mode == IpC_Nat_Xlation_Static)
			{
			/* For static translations, we have to create a reverse translation in the	*/
			/* opposite direction.														*/
			
			/****************************************************************************/
			/* Step 1: Get the interface info in the reverse direction.					*/
			/****************************************************************************/
			
			/* The incoming interface in the reverse direction will be the outgoing		*/
			/* interface of this translation.											*/
			reverse_intf_index = xlation_config_ptr->xlated_pkt_info_ptr->intf_index;
			
			/* Build the reverse mapping only if the outgoing interface is specified.	*/			
			if ((reverse_intf_index == IpC_Nat_Intf_Index_All) && IP_PIX_IS_ENABLED (iprmd_ptr))
				{
				if (LTRACE_NAT_CONFIG_ACTIVE)
					{
					op_prg_odb_print_major ("No reverse mapping for static mapping referring to All outgoing interfaces",
						OPC_NIL);
					}
				}
			else
				{										
				/****************************************************************************/
				/* Step 2: Create and populate the reverse xlation config object			*/
				/****************************************************************************/
				reverse_xlated_pkt_info_ptr = (IpT_Nat_Xlated_Pkt_Info *) prg_cmo_alloc (nat_cmo_handle, sizeof (IpT_Nat_Xlated_Pkt_Info));
				reverse_orig_pkt_info_ptr = (IpT_Nat_Orig_Pkt_Info *) prg_cmo_alloc (nat_cmo_handle, sizeof (IpT_Nat_Xlated_Pkt_Info));
			
				/* The outgoing interface for the reverse translation will be the interface	*/
				/* whose translates are being parsed now.									*/
				reverse_xlated_pkt_info_ptr->intf_index = intf_index;
				
				/* If the source information was changed in the forward mapping, then the	*/
				/* destination information must be changed in the reverse mapping.			*/
				if (xlation_config_ptr->xlated_pkt_info_ptr->src_info_ptr != OPC_NIL)
					{
					if ((xlation_config_ptr->orig_pkt_info_ptr->src_info_ptr == OPC_NIL) ||
						inet_address_equal (INETC_ADDRESS_INVALID, xlation_config_ptr->orig_pkt_info_ptr->src_info_ptr->addr) ||
						inet_address_equal (INETC_ADDRESS_INVALID, xlation_config_ptr->xlated_pkt_info_ptr->src_info_ptr->addr))							
						{
						/* The source information for original and translated packets is not valid	*/
						/* in the forward direction. This mapping cannot be used for reversal.		*/
						invalid_config = OPC_TRUE;
						}
					else
						{
						reverse_orig_pkt_info_ptr->dest_info_ptr = (IpT_Nat_Orig_Pkt_Addr_Info *) 
							prg_cmo_alloc (nat_cmo_handle, sizeof (IpT_Nat_Orig_Pkt_Addr_Info));
						reverse_xlated_pkt_info_ptr->dest_info_ptr = (IpT_Nat_Xlated_Pkt_Addr_Info *) 
							prg_cmo_alloc (nat_cmo_handle, sizeof (IpT_Nat_Xlated_Pkt_Addr_Info));
					
						reverse_orig_pkt_info_ptr->dest_info_ptr->addr = 
							inet_address_copy (xlation_config_ptr->xlated_pkt_info_ptr->src_info_ptr->addr);
						reverse_xlated_pkt_info_ptr->dest_info_ptr->addr =
							inet_address_copy (xlation_config_ptr->orig_pkt_info_ptr->src_info_ptr->addr);

						reverse_orig_pkt_info_ptr->dest_info_ptr->smask = 
							xlation_config_ptr->orig_pkt_info_ptr->src_info_ptr->smask;											
						}
					}
				else
					{
					if ((xlation_config_ptr->orig_pkt_info_ptr->dest_info_ptr == OPC_NIL) ||
						inet_address_equal (INETC_ADDRESS_INVALID, xlation_config_ptr->orig_pkt_info_ptr->dest_info_ptr->addr) ||
						inet_address_equal (INETC_ADDRESS_INVALID, xlation_config_ptr->xlated_pkt_info_ptr->dest_info_ptr->addr))
						{
						/* The destination information for original and translated packets is not	*/
						/* valid in the forward direction. This mapping cannot be used for reversal.*/
						invalid_config = OPC_TRUE;
						}
					else
						{
						reverse_orig_pkt_info_ptr->src_info_ptr = (IpT_Nat_Orig_Pkt_Addr_Info *)
							prg_cmo_alloc (nat_cmo_handle, sizeof (IpT_Nat_Orig_Pkt_Addr_Info));
						reverse_xlated_pkt_info_ptr->src_info_ptr = (IpT_Nat_Xlated_Pkt_Addr_Info *)
							prg_cmo_alloc (nat_cmo_handle, sizeof (IpT_Nat_Xlated_Pkt_Addr_Info));
					
						reverse_orig_pkt_info_ptr->src_info_ptr->addr = 
							inet_address_copy (xlation_config_ptr->xlated_pkt_info_ptr->dest_info_ptr->addr);
						reverse_xlated_pkt_info_ptr->src_info_ptr->addr =
							inet_address_copy (xlation_config_ptr->orig_pkt_info_ptr->dest_info_ptr->addr);

						
						reverse_orig_pkt_info_ptr->src_info_ptr->smask = 
							xlation_config_ptr->orig_pkt_info_ptr->dest_info_ptr->smask;												
						}
					}
				
				if (invalid_config)
					{
					if (LTRACE_NAT_CONFIG_ACTIVE)
						{
						op_prg_odb_print_major ("Not adding reverse mapping for static definition", OPC_NIL);
						}
					op_prg_mem_free (reverse_orig_pkt_info_ptr);
					op_prg_mem_free (reverse_xlated_pkt_info_ptr);
					}
				else
					{
					/* The port information also must be copied (for handling static PAT).	*/
					reverse_xlated_pkt_info_ptr->src_port = xlation_config_ptr->orig_pkt_info_ptr->dest_port;
					reverse_xlated_pkt_info_ptr->dest_port = xlation_config_ptr->orig_pkt_info_ptr->src_port; 
					reverse_orig_pkt_info_ptr->src_port = xlation_config_ptr->xlated_pkt_info_ptr->dest_port;
					reverse_orig_pkt_info_ptr->dest_port = xlation_config_ptr->xlated_pkt_info_ptr->src_port; 
					
					/* The protocol supported in the reverse direction will be the same.	*/
					reverse_orig_pkt_info_ptr->protocol = xlation_config_ptr->orig_pkt_info_ptr->protocol;
					
					/****************************************************************************/
					/* Step 3: Add this object to the xlation list of the reverse interface		*/
					/****************************************************************************/
					reverse_xlation_config_ptr = (IpT_Nat_Xlate_Config *) prg_cmo_alloc (nat_cmo_handle, sizeof (IpT_Nat_Xlate_Config));				
					reverse_xlation_config_ptr->name = prg_string_copy (xlation_config_ptr->name);
					reverse_xlation_config_ptr->orig_pkt_info_ptr = reverse_orig_pkt_info_ptr;
					reverse_xlation_config_ptr->xlated_pkt_info_ptr = reverse_xlated_pkt_info_ptr;
					reverse_xlation_config_ptr->mode = IpC_Nat_Xlation_Static;
					
					if (IP_PIX_IS_ENABLED (iprmd_ptr))
						{
						reverse_intf_info_ptr = ip_nat_intf_info_get (intf_info_htable_ptr, reverse_intf_index, OPC_TRUE /* create new if necessary */);
						
						/* If the source address is being modified, add to the source translation	*/
						/* list, else add to the destination translation list.						*/
						if (reverse_xlation_config_ptr->orig_pkt_info_ptr->src_info_ptr != OPC_NIL)
							op_prg_list_insert (reverse_intf_info_ptr->xlations_lptr_array [IpC_Nat_Hdr_Fd_Src], reverse_xlation_config_ptr, OPC_LISTPOS_TAIL);
						else
							op_prg_list_insert (reverse_intf_info_ptr->xlations_lptr_array [IpC_Nat_Hdr_Fd_Dest], reverse_xlation_config_ptr, OPC_LISTPOS_TAIL);
						}
					else
						{
						/* For IOS routers, only source based translations are expected to be static.	*/
						/* So the reverse translation must always act on the destination.				*/
						if (xlation_config_ptr->orig_pkt_info_ptr->src_info_ptr != OPC_NIL)
							{							
							/* Call a function that will insert the xlation config into the appropriate	*/
							/* list. Since a given translate is referenced on all inside (or outside)	*/
							/* interfaces, we need to ensure that only 									*/
							/* If this is an inside interface, reverse translation must work on outside interfaces.	*/
							if (intf_info_ptr->status == IPC_NAT_INTF_STATUS_INSIDE)
								op_prg_list_insert (iprmd_ptr->nat_info_ptr->outside_dest_static_xlations_lptr, reverse_xlation_config_ptr, OPC_LISTPOS_TAIL);
							else if (intf_info_ptr->status == IPC_NAT_INTF_STATUS_OUTSIDE)
								op_prg_list_insert (iprmd_ptr->nat_info_ptr->inside_dest_static_xlations_lptr, reverse_xlation_config_ptr, OPC_LISTPOS_TAIL);
							}
						else
							{
							op_sim_end ("Error in ip_nat", "IOS routers cannot have static destination mappings", "", "");
							} 
						} /* End Else (if this is NOT a PIX router)	*/
					} /* End Else (if this IS a valid configuration	*/
				} /* End Else (this mapping corresponds to a static mapping between two specific interfaces)	*/			
			} /* End Else if (this mapping corresponds to a static mapping)	*/
		} /* End For (all translations defined on this interface)	*/
	
	/* Read in any Dual NAT configurations for this node.	*/
	op_ima_obj_attr_get (intf_info_objid, "Dual Translations", &xlation_objid);
	
	num_xlations = op_topo_child_count (xlation_objid, OPC_OBJTYPE_GENERIC);
			
	/* Loop through all the translation IDs configured on this interface.	*/
	for (xlation_index = 0; xlation_index < num_xlations; xlation_index++)
		{
		xlation_row_objid = op_topo_child (xlation_objid, OPC_OBJTYPE_GENERIC, xlation_index);
		op_ima_obj_attr_get_str (xlation_row_objid, "Name", sizeof (xlation_id), xlation_id);
		
		/* Dual translations are stored in the hash table with a prefix "Dual NAT - ".	*/
		sprintf (dual_xlation_key_str, "Dual NAT - %s", xlation_id);
		
		xlation_config_ptr = (IpT_Nat_Xlate_Config *) prg_string_hash_table_item_get (xlation_config_htable_ptr, dual_xlation_key_str);
		
		if (xlation_config_ptr == OPC_NIL)
			{
			if (LTRACE_NAT_CONFIG_ACTIVE)
				{
				op_prg_odb_print_major ("Invalid Interface Information specification for interface:",
						ip_rte_intf_name_get (inet_rte_intf_tbl_access (iprmd_ptr, intf_index)), 
						"Specified Translation ID does not exist in Translation Configuration",
						dual_xlation_key_str, OPC_NIL);
				}
			continue;
			}
		/* Dual NAT is functionally equivalent to a destination translation for packets going out of this interface.	*/
		/* Therefore, this translation is added to the destination list. There is no reverse translation added to the	*/
		/* opposite interface since there is no opposite interface. The only implied translation that occurs due to a	*/
		/* dual translation (alias) is the conversion of foreign IP address into DNAT IP address in an incoming DNS		*/
		/* response. Since DNS is not explicitly modeled at this time, no further action is necessary.					*/		
		op_prg_list_insert (intf_info_ptr->xlations_lptr_array [IpC_Nat_Hdr_Fd_Dest], xlation_config_ptr, OPC_LISTPOS_TAIL);
		}
	
	FRET (intf_info_ptr);
	}

static List*
ip_nat_applied_xlate_info_read (Objid nat_config_objid, IpT_Rte_Module_Data* iprmd_ptr, PrgT_String_Hash_Table* xlation_config_htable_ptr)
	{
	int							xlate_index, num_xlates;
	Objid						xlate_row_objid, xlate_config_objid;
	char						xlate_id_str[64];
	IpT_Nat_Xlate_Config*		xlate_config_ptr;
	List*						applied_xlations_lptr = OPC_NIL;

	
	FIN (ip_nat_applied_xlate_info_read (nat_config_row_objid, iprmd_ptr));

	op_ima_obj_attr_get (nat_config_objid, "Translations", &xlate_config_objid);
	
	num_xlates = op_topo_child_count (xlate_config_objid, OPC_OBJTYPE_GENERIC);
	
	
	for (xlate_index = 0; xlate_index < num_xlates; xlate_index++)
		{
		xlate_row_objid = op_topo_child (xlate_config_objid, OPC_OBJTYPE_GENERIC, xlate_index);
				
		op_ima_obj_attr_get_str (xlate_row_objid, "Name", sizeof (xlate_id_str), xlate_id_str); 

		xlate_config_ptr = (IpT_Nat_Xlate_Config *) prg_string_hash_table_item_get (xlation_config_htable_ptr, xlate_id_str);  
		if (xlate_config_ptr == OPC_NIL)
			{
			/* Referenced Translations doesnt exist - Mis-configuration */
			continue;
			}
		if (applied_xlations_lptr == OPC_NIL)
			applied_xlations_lptr = op_prg_list_create ();
		op_prg_list_insert (applied_xlations_lptr, xlate_config_ptr, OPC_LISTPOS_TAIL); 
		}
	FRET (applied_xlations_lptr);
	} 
	
int 
ip_nat_xlations_compare (const void* aptr, const void* bptr)
	{
	IpT_Nat_Xlate_Config		*a_xlation_config_ptr, *b_xlation_config_ptr;
	int							retval = 0;
	
	/** This function orders translations according to Cisco documentation	**/
	/** "Order of NAT Commands Used to Match Local Addresses" from Cisco	**/
	/** PIX 6.3 Command Reference. The order is as follows:					**/
	/** 	1. nat 0 access list (NAT exemption): first match				**/
	/** 	2. static (static NAT): first match								**/
	/**		3. static tcp|udp (static PAT): first match						**/	
	/**		4. nat nat_id acl (policy NAT): first match						**/
	/** 	5. nat (regular NAT).											**/	
	/** By default, the two translations are assumed to be of equal 		**/
	/** priority. Thus we do not have any statements to set retval to zero	**/
	/** inside the body of the function.									**/
	FIN (ip_nat_xlations_compare (aptr, bptr));
	
	a_xlation_config_ptr = (IpT_Nat_Xlate_Config *) aptr;
	b_xlation_config_ptr = (IpT_Nat_Xlate_Config *) bptr;
	
	switch (a_xlation_config_ptr->mode)
		{
		case (IpC_Nat_Xlation_No_Nat):
			{
			switch (b_xlation_config_ptr->mode)
				{
				case (IpC_Nat_Xlation_No_Nat):
					/* If both translations are NAT 0, then the order	*/
					/* does not matter.	Default value of retval is 0.	*/
					break;
				
				case (IpC_Nat_Xlation_Static):
				case (IpC_Nat_Xlation_Dynamic):
					/* NAT 0 is higher priority.	*/
					retval = 1;
					break;
				default:
					break;
				}
			break;
			}
		
		case (IpC_Nat_Xlation_Static):
			{
			switch (b_xlation_config_ptr->mode)
				{
				case (IpC_Nat_Xlation_No_Nat):
					/* NAT 0 is higher priority.	*/
					retval = -1;
					break;
				
				case (IpC_Nat_Xlation_Static):
					/* If both translations are static, then static NAT is of higher priority than static PAT.	*/
					/* Static NAT statements are those in which the protocol information (tcp/udp) is NOT set.	*/
					if (a_xlation_config_ptr->orig_pkt_info_ptr->protocol == IpC_Firewall_Protocol_Any)
						{
						/* A is static NAT whereas B is static PAT.	*/
						if (b_xlation_config_ptr->orig_pkt_info_ptr->protocol != IpC_Firewall_Protocol_Any)
							retval = 1;
						}
					else
						{
						/* A is static PAT whereas B is static NAT.	*/
						if (b_xlation_config_ptr->orig_pkt_info_ptr->protocol == IpC_Firewall_Protocol_Any)
							retval = -1;
						}
							
					break;
				
				case (IpC_Nat_Xlation_Dynamic):
					/* Static is higher than dynamic.	*/
					retval = 1;
					break;
				default:
					break;
				}
			break;
			}
			
		case (IpC_Nat_Xlation_Dynamic):
			{
			switch (b_xlation_config_ptr->mode)
				{
				case (IpC_Nat_Xlation_No_Nat):
				case (IpC_Nat_Xlation_Static):
					/* Dynamic (regular) NAT has least priority.	*/
					retval = -1;
					break;
				
				case (IpC_Nat_Xlation_Dynamic):
					/* If both translations are dynamic, then the one which has ACLs (policy NAT) is higher priority.	*/
					/* This check is valid only for local translations on a PIX device. Therefore we will check only	*/
					/* against the source field, and we will ignore route map specifications.							*/
					if (a_xlation_config_ptr->orig_pkt_info_ptr->src_info_ptr != OPC_NIL)
						{
						if (a_xlation_config_ptr->orig_pkt_info_ptr->src_info_ptr->acl_ptr != OPC_NIL)
							{						
							/* A is a policy NAT translation.	*/
							if (b_xlation_config_ptr->orig_pkt_info_ptr->src_info_ptr != OPC_NIL) 
								{
								if (b_xlation_config_ptr->orig_pkt_info_ptr->src_info_ptr->acl_ptr == OPC_NIL)
									{
									/* B is NOT a policy NAT translation.	*/
									retval = 1;
									}
								}
							}
						else
							{
							/* A is NOT a policy NAT translation.	*/
							if (b_xlation_config_ptr->orig_pkt_info_ptr->src_info_ptr != OPC_NIL)
								{
								if (b_xlation_config_ptr->orig_pkt_info_ptr->src_info_ptr->acl_ptr != OPC_NIL)
									{
									/* B is a policy NAT translation.	*/
									retval = -1;
									}
								else
									{
									/* Both A and B are not policy NAT translations. Since a best-match	criterion is	*/
									/* used to match regular NAT statements, we must sort the translations in the 		*/
									/* descending order of prefix lengths.												*/
									if (a_xlation_config_ptr->orig_pkt_info_ptr->src_info_ptr->smask > 
										b_xlation_config_ptr->orig_pkt_info_ptr->src_info_ptr->smask)
										retval = 1;
									else if (a_xlation_config_ptr->orig_pkt_info_ptr->src_info_ptr->smask < 
										b_xlation_config_ptr->orig_pkt_info_ptr->src_info_ptr->smask)
										retval = -1;
									}
								}
							}
						}
					break;
				default:
					break;
				}
			break;
			}
		default:	
			break;
		}
	
	FRET (retval);
	}

IpT_Nat_Pkt_Dir
ip_nat_pkt_dir_get (Packet* pkptr, int in_intf, IpT_Rte_Module_Data* iprmd_ptr)
	{
	IpT_Nat_Pkt_Dir			dir;
	int						num_pool_sets, pool_set_index;
	Boolean					match_found = OPC_FALSE;
	int						num_xlates, xlate_index;
	IpT_Nat_Intf_Info*		intf_info_ptr;
	IpT_Nat_Xlate_Config*	xlate_config_ptr;
	IpT_Nat_Pool_Set*		pool_set_ptr;	
	IpT_Pkt_Socket_Info		socket_info;
	IpT_Nat_Info* 			nat_info_ptr;
	List*					pool_set_lptr;
	
	/** This function determines the direction of a packet that has reached this node.	**/
	FIN (ip_nat_pkt_dir_get (pkptr, in_intf, iprmd_ptr));
	
	nat_info_ptr = iprmd_ptr->nat_info_ptr;
			
	/* If the packet is coming in from the outside interface, then it is incoming.	*/
	if (in_intf == nat_info_ptr->outside_intf_index)
		FRET (IpC_Nat_Pkt_Dir_Incoming);
	
	
	intf_info_ptr = ip_nat_intf_info_get (nat_info_ptr->intf_info_htable_ptr, in_intf, OPC_FALSE /* do not create new entry */);
	
	if (intf_info_ptr != OPC_NIL)
		{
		if (intf_info_ptr->status == IPC_NAT_INTF_STATUS_INSIDE)
			{
			FRET (IpC_Nat_Pkt_Dir_Outgoing);
			}
		else if (intf_info_ptr->status == IPC_NAT_INTF_STATUS_OUTSIDE)
			{
			FRET (IpC_Nat_Pkt_Dir_Incoming);
			}
		}
	
	/* Create socket information from packet.	*/
	ip_support_ip_pkt_socket_info_extract (pkptr, &socket_info);
	
	/* Go through the list of global pools.	*/
	pool_set_lptr = prg_string_hash_table_values_get (nat_info_ptr->pool_set_htable_ptr);
	
	num_pool_sets = op_prg_list_size (pool_set_lptr);
	
	for (pool_set_index = 0; pool_set_index < num_pool_sets; pool_set_index++)
		{
		/* Get the pool set from the list.	*/
		pool_set_ptr = (IpT_Nat_Pool_Set *) op_prg_list_access (pool_set_lptr, pool_set_index);
		
		/* Check if the destination address of the packet falls in this pool.	*/
		match_found = ip_nat_addr_in_pool_check (pool_set_ptr, &socket_info);
		
		if (match_found)
			break;	
		}
	
	/* Destroy cells and the list itself, but not the contents.	*/
	prg_list_destroy (pool_set_lptr, OPC_FALSE);
	
	if (!match_found)
		{
		/* Go through the list of destination address translations. Some inbound packets	*/
		/* will not have destinations in the address pools. They may be the result of 		*/
		/* implicit reverse static mappings or packets whose inside destinations may be		*/
		/* picked up from (rotary) pools.													*/	
		
		/* If no translations have been found for this incoming interface, we have nothing to do.	*/
		if (intf_info_ptr != OPC_NIL)
			{
			num_xlates = op_prg_list_size (intf_info_ptr->xlations_lptr_array [IpC_Nat_Hdr_Fd_Dest]);
			
			for (xlate_index = 0; xlate_index < num_xlates; xlate_index++)
				{
				xlate_config_ptr = (IpT_Nat_Xlate_Config *) op_prg_list_access (intf_info_ptr->xlations_lptr_array [IpC_Nat_Hdr_Fd_Dest], xlate_index);
				
				/* Check if the given packet passes the xlation. The last argument tells the function 	*/
				/* whether to consider only the address or the port and protocol values also. While		*/
				/* determining the direction of the packet, we are interested in the address only.		*/
				match_found = ip_nat_orig_pkt_info_match (xlate_config_ptr->orig_pkt_info_ptr, &socket_info, iprmd_ptr, 
					IpC_Nat_Hdr_Fd_Dest, OPC_TRUE);
				
				if (match_found)
					break;
				}
			}
		}
	
	if (match_found)
		dir = IpC_Nat_Pkt_Dir_Incoming;
	else
		dir = IpC_Nat_Pkt_Dir_Outgoing;

	ip_support_ip_pkt_socket_info_contents_destroy (&socket_info);
	
	FRET (dir);
	}



Compcode
ip_nat_xlate_pkt (Packet* pkptr, IpT_Nat_Hdr_Fd fd, int in_intf, int out_intf, IpT_Rte_Module_Data* iprmd_ptr, 
	char* err_msg, Boolean filter_present, Boolean pk_is_frag, Boolean* xlate_match_found_ptr)
	{
	Compcode						compcode = OPC_COMPCODE_FAILURE;
	IpT_Nat_Xlate_Element			*xlate_ptr;
	IpT_Nat_Xlate_Element			*src_xlate_ptr = OPC_NIL;
	IpT_Pkt_Socket_Info				socket_info;
	IpT_Nat_Info*					nat_info_ptr;
	char							msg_str [1024], out_intf_str [10];
	IpT_Nat_Intf_Info				*in_intf_info_ptr, *out_intf_info_ptr;
	List							*xlate_database_lptr, *peer_xlate_database_lptr;
	IpT_Nat_Hdr_Fd					peer_fd;
	
	/** This function translates a packet based on various characteristics of the	**/
	/** packet such as source/dest address, incoming and outgoing intf etc.			**/
	FIN (ip_nat_xlate_pkt (pkptr, fd, in_intf, out_intf, iprmd_ptr, err_msg, filter_present, pk_is_frag));
		
	nat_info_ptr = iprmd_ptr->nat_info_ptr;
	
	/* Get the socket information from the packet.	*/
	ip_support_ip_pkt_socket_info_extract (pkptr, &socket_info);
	
	/* NAT operates in the data plane only. We will ignore routing protocol packets	*/
	/* pertaining to RIP, LDP, MIP, HSRP etc.										*/
	if (ip_firewall_pkt_is_control_plane (&socket_info))
		FRET (OPC_COMPCODE_SUCCESS);
		
	/* If this is a fragmented packet, then we cannot translate the packet. If the node	*/
	/* is a router, then we return success, and if the node is a firewall, then we		*/
	/* return failure.																	*/
	if (pk_is_frag)
		{
		if (LTRACE_NAT_ACTIVE)
			op_prg_odb_print_major ("Fragmented packets cannot be NATed", OPC_NIL);
				
		FRET (OPC_COMPCODE_FAILURE);
		}
	
	if (LTRACE_NAT_ACTIVE)
		{
		ip_firewall_intf_str_from_num (out_intf_str, out_intf);
		sprintf (msg_str, "Attempting to NAT %s field: In intf: %d, Out intf: %s",
			(fd == IpC_Nat_Hdr_Fd_Src)? "SOURCE": "DESTINATION",
			in_intf, out_intf_str);		
		op_prg_odb_print_major (msg_str, OPC_NIL);
		}

	/* First, retrieve the interface information.	*/
	in_intf_info_ptr = ip_nat_intf_info_get (nat_info_ptr->intf_info_htable_ptr, in_intf, OPC_FALSE /* don't create new intf */);

	/* For checkpoint firewall NAT defined at device level 		*/
	/* No NAT configuration will be present at interface level 	*/
	/* So create NAT interface if it doesnt exist already		*/
	if ((in_intf_info_ptr == OPC_NIL) && IP_CHECKPOINT_IS_ENABLED(iprmd_ptr))
		{
		in_intf_info_ptr = ip_nat_intf_info_get (nat_info_ptr->intf_info_htable_ptr, in_intf, OPC_TRUE /* create new intf */); 
		}
	
	if (in_intf_info_ptr == OPC_NIL)
		{
		if (LTRACE_NAT_ACTIVE)
			op_prg_odb_print_major ("No translates defined on incoming interface", OPC_NIL);
		
		FRET (OPC_COMPCODE_FAILURE);
		}
	
	/* For IOS routers, the translate database is global. For PIX/CheckPoint firewalls it is per interface.	*/
	if (IP_FIREWALL_IS_ENABLED (iprmd_ptr))
		{
		xlate_database_lptr = in_intf_info_ptr->xlate_database_lptr_array [fd];
		}
	else
		{
		/* For IOS routers, the global translate database is defined per interface type (inside/outside)/	*/
		if (in_intf_info_ptr->status == IPC_NAT_INTF_STATUS_INSIDE)
			xlate_database_lptr = nat_info_ptr->inside_xlate_database_lptr_array [fd];
		else
			xlate_database_lptr = nat_info_ptr->outside_xlate_database_lptr_array [fd];
			
		}
	
	/********************************************/
	/* 1.  CHECK FOR ACTIVE TRANSLATES.			*/
	/********************************************/
	
	xlate_ptr = ip_nat_xlate_database_lookup (xlate_database_lptr, &socket_info, in_intf, out_intf, fd, iprmd_ptr);
	
	if (xlate_ptr != OPC_NIL)
		{
		ip_nat_xlate_apply (pkptr, &socket_info, xlate_ptr, fd, iprmd_ptr);
		FRET (OPC_COMPCODE_SUCCESS);
		}

	/********************************************/
	/* 2 TRANSLATE CONFIGURATION				*/
	/********************************************/
	if (IP_CHECKPOINT_IS_ENABLED (iprmd_ptr))
		xlate_ptr = ip_nat_xlate_create_from_config (&socket_info, nat_info_ptr->static_xlations_lptr,
			in_intf, out_intf, fd, iprmd_ptr, err_msg, xlate_match_found_ptr, &src_xlate_ptr);	 	
	else
		xlate_ptr = ip_nat_xlate_create_from_config (&socket_info, in_intf_info_ptr->xlations_lptr_array [fd],
			in_intf, out_intf, fd, iprmd_ptr, err_msg, xlate_match_found_ptr, &src_xlate_ptr);		
		
	/* For IOS routers, reverse static configurations may be present in the global list of configurations.	*/
	if ((xlate_ptr == OPC_NIL) && (fd == IpC_Nat_Hdr_Fd_Dest))
		{
		if (in_intf_info_ptr->status == IPC_NAT_INTF_STATUS_INSIDE)
			{
			xlate_ptr = ip_nat_xlate_create_from_config (&socket_info, nat_info_ptr->inside_dest_static_xlations_lptr,
				in_intf, out_intf, fd, iprmd_ptr, err_msg, xlate_match_found_ptr, &src_xlate_ptr);
			}
		else 
			{
			xlate_ptr = ip_nat_xlate_create_from_config (&socket_info, nat_info_ptr->outside_dest_static_xlations_lptr,
				in_intf, out_intf, fd, iprmd_ptr, err_msg, xlate_match_found_ptr, &src_xlate_ptr);
			}
		}

	/* If a translation has been found, then apply it.	*/
	if (xlate_ptr != OPC_NIL)
		{
		compcode = OPC_COMPCODE_SUCCESS;
		
		ip_nat_xlate_apply (pkptr, &socket_info, xlate_ptr, fd, iprmd_ptr);
		
		/* If this node is a PIX firewall, then we need to ensure that a filter is	*/
		/* explicitly permitting traffic from low security interface to a high		*/
		/* security interface.	This check will be done only when the source field	*/
		/* is being translated because source field translation happens after 		*/
		/* routing decision has been taken, and we need the outgoing interface		*/
		/* index to compare the security levels.									*/			
		if (IP_FIREWALL_IS_ENABLED (iprmd_ptr))
			{			
			/* Get the outgoing interface. This is required to set up the reverse	*/
			/* translation. It is also needed to perform a security level check.	*/
			if (out_intf == IPC_INTF_INDEX_INVALID)				
				out_intf = ip_firewall_outgoing_intf_get (socket_info.dest_address, iprmd_ptr);
				
			if ((out_intf != IPC_INTF_INDEX_INVALID) && (IP_PIX_IS_ENABLED (iprmd_ptr)))
				compcode = ip_pix_security_level_check (in_intf, out_intf, iprmd_ptr, filter_present, err_msg);
			}
				
		/* Insert the translates into the database. For PIX, do this only if	*/
		/* the security level check is successful. In case of PIX firewalls, 	*/	
		/* the translate is added to the interface. In case of IOS routers, the	*/
		/* translate is added to the node-wide inside or outside translate		*/
		/* database. Similarly, in case of PIX firewalls, the reverse xlate is	*/
		/* added to the outgoing interface. In case of IOS routers, the reverse	*/
		/* xlate gets added to the reverse (outside/inside) global list.		*/
		
		/* Compcode is set to success for IOS routers by default.				*/
		if (compcode == OPC_COMPCODE_SUCCESS)
			{
			peer_fd = (fd == IpC_Nat_Hdr_Fd_Src)? IpC_Nat_Hdr_Fd_Dest: IpC_Nat_Hdr_Fd_Src;

			if (IP_FIREWALL_IS_ENABLED (iprmd_ptr))				
				{
				/* NAT configuration may not have been defined for the interface.	*/
				/* In such a case we need to create an object now, to store the		*/
				/* reverse translate.												*/		
				out_intf_info_ptr = ip_nat_intf_info_get (nat_info_ptr->intf_info_htable_ptr, out_intf, OPC_TRUE /* create new intf */);
				
				if (out_intf_info_ptr == OPC_NIL)
					op_sim_end ("Error in ip_nat", "Unable to find outgoing interface after translation", "", "");
				else
					peer_xlate_database_lptr = out_intf_info_ptr->xlate_database_lptr_array [peer_fd];
				}
			else
				{
				/* For an IOS router, we retrieve the peer global database.	*/
				if (in_intf_info_ptr->status == IPC_NAT_INTF_STATUS_INSIDE)
					peer_xlate_database_lptr = nat_info_ptr->outside_xlate_database_lptr_array [peer_fd];
				else
					peer_xlate_database_lptr = nat_info_ptr->inside_xlate_database_lptr_array [peer_fd];				
				}

			compcode = ip_nat_xlate_database_insert (pkptr, &socket_info, xlate_ptr, xlate_database_lptr, peer_xlate_database_lptr, 
							nat_info_ptr, in_intf, out_intf);

			if (IP_CHECKPOINT_IS_ENABLED (iprmd_ptr) && (src_xlate_ptr != OPC_NIL))
				{
				/* NAT rule has both source and destination translation.  Insert the source tranlsation */
				/* corresponding to this destination translation 										*/

				xlate_database_lptr = in_intf_info_ptr->xlate_database_lptr_array [peer_fd]; 					
				peer_xlate_database_lptr = out_intf_info_ptr->xlate_database_lptr_array [fd]; 
				compcode = ip_nat_xlate_database_insert (pkptr, &socket_info, src_xlate_ptr, xlate_database_lptr, peer_xlate_database_lptr, 
								nat_info_ptr, in_intf, out_intf); 				
				}
			}
		if (compcode == OPC_COMPCODE_FAILURE)	
			{
			ip_nat_xlate_elem_destroy (xlate_ptr, OPC_TRUE /* Destroy time variable also */);
			}		
		}

	ip_support_ip_pkt_socket_info_contents_destroy (&socket_info);

	FRET (compcode);
	}
	
static void
ip_nat_remove_xlate_from_database (IpT_Nat_Xlate_Element* xlate_ptr, int index, IpT_Nat_Info* nat_info_ptr, Boolean remove_peer)
	{
	int						num_xlates, xlate_index;
	List*					peer_database_lptr;
	IpT_Nat_Xlate_Element*	peer_xlate_ptr;
	InetT_Address*			addr_ptr;
	int*					port_ptr;
	/** This function will remove the given xlate from the xlate database list.	**/
	/** In addition to this, it will also free the reverse xlate from ITS		**/
	/** database. The expiry time variable associated with both the xlates is	**/
	/** freed only once.														**/
	FIN (ip_nat_remove_xlate_from_database (xlate_ptr, index, nat_info_ptr, remove_peer));
	
	/* Free the xlate from its database.	*/
	op_prg_list_remove (xlate_ptr->parent_database_lptr, index);
	
	/* If the calling function has asked to remove the peer xlate from	*/
	/* its database, we need to invoke this function for the peer.	*/
	if (remove_peer)
		{
		peer_database_lptr = xlate_ptr->peer_xlate_ptr->parent_database_lptr;
		peer_xlate_ptr = xlate_ptr->peer_xlate_ptr;
		
		num_xlates = op_prg_list_size (peer_database_lptr);
	
		for (xlate_index = 0; xlate_index < num_xlates; xlate_index++)
			{
			/* Since we know the exact address (pointer) of the xlate, we will look	*/
			/* for that element in the list, and free it when it is found.			*/
			if (op_prg_list_access (peer_database_lptr, xlate_index) == peer_xlate_ptr)
				{
				ip_nat_remove_xlate_from_database (peer_xlate_ptr, xlate_index, nat_info_ptr, 
					OPC_FALSE /* do not try to remove *its* peer, this is already the peer */);				
				break;
				}
			}
		/* If we have gone through the list and not found the element, signal an error.	*/
		if (xlate_index == num_xlates)
			op_sim_end ("Error in ip_nat", "Peer xlate not found in its database", "", "");
		}
	
	/* If this belongs to an address pool, put this addresss in the free list.	*/
	/* Addresses in rotary pools are allocated cyclically and hence there is no	*/
	/* concept of a free list in a rotary pool.									*/		
	if ((xlate_ptr->pool_ptr != OPC_NIL) && (xlate_ptr->pool_ptr->rotary == OPC_FALSE))
		{
		/* If there is no free list in this pool, create one.	*/
		if (xlate_ptr->pool_ptr->free_elem_lptr == OPC_NIL)
			xlate_ptr->pool_ptr->free_elem_lptr = op_prg_list_create ();
		
		/* Check the type of the pool that has been used for creating this xlate.	*/
		if (xlate_ptr->pool_ptr->type == IpC_Nat_Pool_NAT)
			{
			/* Create an IP address structure and insert it into the free list of the pool.	*/
			addr_ptr = inet_address_create_dynamic (xlate_ptr->xlated_addr);
			
			op_prg_list_insert (xlate_ptr->pool_ptr->free_elem_lptr, addr_ptr, OPC_LISTPOS_TAIL);
			
			if (LTRACE_NAT_ACTIVE)
				{
				op_prg_odb_print_major ("Returning the following address to free list", OPC_NIL);
				printf ("\t\t");
				inet_address_print_debug (addr_ptr);
				}
			
			}
		else
			{
			/* Allocate memory for the port being freed up and add it to the free list.	*/
			port_ptr = (int *) op_prg_pmo_alloc (nat_port_pmo_handle);
			
			*port_ptr = xlate_ptr->xlated_port;
			
			op_prg_list_insert (xlate_ptr->pool_ptr->free_elem_lptr, port_ptr, OPC_LISTPOS_TAIL);
			
			if (LTRACE_NAT_ACTIVE)
				{
				op_prg_odb_print_major ("Returning the following port to free list", OPC_NIL);
				printf ("\t\t%d\n", *port_ptr);
				}
			}
		}

	/* Free memory associated with the translate. Since the forward and the reverse	*/
	/* translate point to the same expiry time, we must free the expiry time only	*/
	/* once. Use the *remove_peer* flag to determine whether the expiry time must	*/
	/* be freed. 																	*/									
	ip_nat_xlate_elem_destroy (xlate_ptr, remove_peer /* Free the expiry time variable? */);
	
	/* Decrement number of translates on the node. Even though we remove two	*/
	/* translate elements (forward and reverse) they both correspond to one		*/
	/* translate only. The two data structures are an implementation artefact.	*/
	nat_info_ptr->num_xlates--;

	
	FOUT;
	}
		
	
	
static IpT_Nat_Xlate_Element*
ip_nat_xlate_database_lookup (List* xlate_dbase_lptr, IpT_Pkt_Socket_Info* socket_info_ptr, int PRG_ARG_UNUSED (in_intf), 
	int out_intf, IpT_Nat_Hdr_Fd fd, IpT_Rte_Module_Data* iprmd_ptr)
	{
	IpT_Nat_Xlate_Element*			xlate_ptr;
	int								num_xlates, xlate_index;
	Boolean							match_found = OPC_FALSE;
	InetT_Address					*primary_addr_ptr, *secondary_addr_ptr;
	int								primary_port, secondary_port;	
	InetT_Address					next_hop_addr;
	int								tmp_out_intf;
	const char*						intf_name = "Local";
	IpT_Rte_Table_Lookup			table_lookup;	
	
	/** This function goes through all the active translations in the database and tries	**/
	/** to find a matching translation for the given packet. Based on the direction and		**/
	/** type of translation, the src/dest address, port and protocol may be compared.		**/
	FIN (ip_nat_xlate_database_lookup (xlate_dbase_lptr, socket_info_ptr, in_intf, out_intf, fd, iprmd_ptr));
	
	/* Set the fields to be compared based on whether the source address is being 		*/
	/* translated or the dest address is being translated.								*/
	if (fd == IpC_Nat_Hdr_Fd_Src)
		{
		primary_addr_ptr = &(socket_info_ptr->source_address);
		primary_port = socket_info_ptr->source_port;
		secondary_addr_ptr = &(socket_info_ptr->dest_address);
		secondary_port = socket_info_ptr->dest_port;
		}
	else
		{
		primary_addr_ptr = &(socket_info_ptr->dest_address);
		primary_port = socket_info_ptr->dest_port;
		secondary_addr_ptr = &(socket_info_ptr->source_address);
		secondary_port = socket_info_ptr->source_port;
		}
		
	/* Loop through all the xlates that are active on this interface.	*/
	num_xlates = op_prg_list_size (xlate_dbase_lptr);
	
	for (xlate_index = 0; xlate_index < num_xlates; xlate_index++)
		{
		xlate_ptr = (IpT_Nat_Xlate_Element *) op_prg_list_access (xlate_dbase_lptr, xlate_index);

		/* If this translate has expired, then remove this translate and the	*/
		/* reverse translate from the translate database.						*/		
		if ((*xlate_ptr->expiry_time_ptr != IpC_Nat_Xlate_Expiry_Never) &&
			(*xlate_ptr->expiry_time_ptr < op_sim_time ()))
			{
			/* Call the function that will remove this xlate and the	*/
			/* peer xlate from the database.							*/					
			ip_nat_remove_xlate_from_database (xlate_ptr, xlate_index, iprmd_ptr->nat_info_ptr,
				OPC_TRUE /* Remove peer xlate also. */);

			/* Adjust the loop counters since the database size has changed.	*/
			num_xlates--;
			xlate_index--;
			}

		if (LTRACE_NAT_XLATE_ACTIVE)
			{
			char prim_addr_str [INETC_ADDR_STR_LEN], sec_addr_str [INETC_ADDR_STR_LEN], msg_str1 [1024], msg_str2 [1024];
			inet_address_print (prim_addr_str, *primary_addr_ptr);
			inet_address_print (sec_addr_str, *secondary_addr_ptr);
			sprintf (msg_str1, "Packet: %s - %s -  %d - %d - %d",
			prim_addr_str, sec_addr_str, primary_port, secondary_port, socket_info_ptr->protocol);

			inet_address_print (prim_addr_str, xlate_ptr->orig_addr);
			inet_address_print (sec_addr_str, xlate_ptr->secondary_addr);
			sprintf (msg_str2, "Packet: %s - %s -  %d - %d - %d",
			prim_addr_str, sec_addr_str, xlate_ptr->orig_port, xlate_ptr->secondary_port, 
			xlate_ptr->protocol);

			op_prg_odb_print_major ("Matching xlate", msg_str1, msg_str2, OPC_NIL);
			}
	
		/* If the outgoing interface index is known, then it must be used for comparison.	*/
		/* The check for primary address is compulsory. The check for port is optional, 	*/
		/* since it comes into play only if Port Address Translation is used. The check for	*/
		/* secondary address and port is only important in the case of rotary pools, where	*/
		/* the same incoming destination address is used by multiple outside sources and 	*/
		/* will need to be sent to different servers for load balancing purposes.			*/
		if ((xlate_ptr->out_intf == IPC_INTF_INDEX_INVALID) ||
			(out_intf == IPC_INTF_INDEX_INVALID) ||
			(out_intf == xlate_ptr->out_intf))
			{		
			if (inet_address_equal (xlate_ptr->orig_addr, *primary_addr_ptr))
				{
				if ((xlate_ptr->orig_port == IpC_Firewall_Port_Any) ||
					(xlate_ptr->orig_port == primary_port))
					{
					if (inet_address_equal (xlate_ptr->secondary_addr, INETC_ADDRESS_INVALID) ||
						inet_address_equal (xlate_ptr->secondary_addr, *secondary_addr_ptr))
						{
						if ((xlate_ptr->secondary_port == IpC_Firewall_Port_Any) ||
							(xlate_ptr->secondary_port == secondary_port))
							{
							if ((xlate_ptr->protocol == IpC_Firewall_Protocol_Any) ||
								(xlate_ptr->protocol == socket_info_ptr->protocol))
								{
								match_found = OPC_TRUE;
								break;
								}						
							}
						}
					}
				}
			}
		}
			
	/* If the matching xlate was created based on a config that contained an ACL and a route-map,	*/
	/* we need to make sure that this packet also passes that ACL/route-map. There could be other	*/
	/* packets from the same source that may NOT pass the ACL/route-map, and they should not be		*/
	/* allowed to use this xlate to traverse the firewall.											*/
	if (match_found)
		{
		if (OPC_NIL != xlate_ptr->acl_ptr)
			{
			match_found = Inet_Acl_Apply_Socket (iprmd_ptr, xlate_ptr->acl_ptr, socket_info_ptr,
				INETC_ADDRESS_INVALID, &next_hop_addr, &tmp_out_intf, &table_lookup, intf_name);
			}
		else if (OPC_NIL != xlate_ptr->route_map_name)
			{
			/* Currently, we are ignoring the values returned by any set term in the route map.	*/
			match_found = Ip_Rte_Map_Packet_Apply (iprmd_ptr, xlate_ptr->route_map_name, socket_info_ptr->orig_pkptr,
				ip_rte_support_packet_match, ip_rte_support_packet_alter,  &next_hop_addr, &tmp_out_intf,
				&table_lookup, intf_name);
			}
		}
	
	/* If a match has not been found, then we return NIL.	*/
	if (!match_found)
		xlate_ptr = OPC_NIL;		
	
	FRET (xlate_ptr);
	}

static IpT_Nat_Xlate_Element*
ip_nat_xlate_create_from_config (IpT_Pkt_Socket_Info* socket_info_ptr, List* xlations_lptr, int in_intf, int out_intf, 
	IpT_Nat_Hdr_Fd fd, IpT_Rte_Module_Data* iprmd_ptr, char* err_msg, Boolean* xlate_match_found_ptr, IpT_Nat_Xlate_Element** src_xlate_ptr_ptr)
	{
	IpT_Nat_Xlate_Element*			xlate_ptr = OPC_NIL;
	IpT_Nat_Xlate_Element*			src_xlate_ptr = OPC_NIL;
	int								num_xlates, xlate_index;
	IpT_Nat_Xlate_Config*			xlate_config_ptr;
	IpT_Nat_Info*					nat_info_ptr;
	Boolean							src_match_found, dest_match_found;
	Boolean							match_both_src_dest = OPC_FALSE; 
	
	/** This function uses the translates configured on the incoming interface to come up	**/
	/** with a specific translation for the given packet.									**/	
	FIN (ip_nat_xlate_create_from_config (socket_info_ptr, in_intf, out_intf, fd, iprmd_ptr, err_msg, xlate_match_found_ptr, src_xlate_ptr_ptr));
	
	nat_info_ptr = iprmd_ptr->nat_info_ptr;
		
	/* Loop through all the translations configured on this interface.	*/
	num_xlates = op_prg_list_size (xlations_lptr);
	
	for (xlate_index = 0; xlate_index < num_xlates; xlate_index++)
		{
		xlate_config_ptr = (IpT_Nat_Xlate_Config *) op_prg_list_access (xlations_lptr, xlate_index);
		
		if (LTRACE_NAT_XLATE_ACTIVE)
			op_prg_odb_print_major ("Trying translation:", xlate_config_ptr->name, OPC_NIL);
			

		/* Check to see if the outgoing interface corresponds to the one on the translate.	*/
		/* This check must be done only if the outgoing interface is known. For incoming	*/
		/* packets, routing cannot be done till translation occurs. In such a case we don't	*/
		/* perform the outgoing interface check. This will not cause a problem since the	*/
		/* global address (destination of the packet) is assumed to be a unique address		*/
		/* that is being used in this mapping alone. It must not clash with any other 		*/
		/* global address assignment in a static mapping or a dynamic pool.					*/
		/* If NAT 0 is being used, then the xlated packet information will be NIl. In that	*/
		/* case we do not consider the outgoing interface index.							*/
		if ((xlate_config_ptr->xlated_pkt_info_ptr != OPC_NIL) &&
			((xlate_config_ptr->xlated_pkt_info_ptr->intf_index != IpC_Nat_Intf_Index_All) &&
			(xlate_config_ptr->xlated_pkt_info_ptr->intf_index != out_intf) &&
			(IPC_INTF_INDEX_INVALID != out_intf)))
			{
			/* This is not the correct interface. Move on to other xlates.	*/
			continue;
			}
		
		/* The outgoing interface check has succeeded. Now match the original	*/
		/* packet information against the given packet.	If the last argument	*/
		/* is set to FALSE, then address, port and protocol are all matched.	*/
		if (IP_CHECKPOINT_IS_ENABLED (iprmd_ptr))
			{
			src_match_found = OPC_FALSE;
			dest_match_found = OPC_FALSE;
			
			/* For checkpoint both dest, src translation defined in one rule */
			/* Need to match both source and destination if they are defined */
			if (xlate_config_ptr->orig_pkt_info_ptr->src_info_ptr)
				src_match_found = ip_nat_orig_pkt_info_match (xlate_config_ptr->orig_pkt_info_ptr, socket_info_ptr, iprmd_ptr, IpC_Nat_Hdr_Fd_Src, OPC_FALSE); 
			else if (fd == IpC_Nat_Hdr_Fd_Dest)	/* Dest not configured => Assume "Any" */
				src_match_found = OPC_TRUE;

			if (xlate_config_ptr->orig_pkt_info_ptr->dest_info_ptr)
				dest_match_found = ip_nat_orig_pkt_info_match (xlate_config_ptr->orig_pkt_info_ptr, socket_info_ptr, iprmd_ptr, IpC_Nat_Hdr_Fd_Dest, OPC_FALSE); 
			else if (fd == IpC_Nat_Hdr_Fd_Src)  /* Src not configured => Assume "Any" */
				dest_match_found = OPC_TRUE; 			

			if (src_match_found && dest_match_found)
				{
				*xlate_match_found_ptr = OPC_TRUE;
				/* Cisco (IOS, PIX), default:  xlate will attempt to match only source or destination*/
				/* CheckPoint: xlate will attempt to match both source and dest if defined			*/ 				
				if (xlate_config_ptr->orig_pkt_info_ptr->src_info_ptr && xlate_config_ptr->orig_pkt_info_ptr->dest_info_ptr)
					match_both_src_dest = OPC_TRUE; 				
				}
			else
				*xlate_match_found_ptr = OPC_FALSE;

			}
		else
			{
			*xlate_match_found_ptr = ip_nat_orig_pkt_info_match (xlate_config_ptr->orig_pkt_info_ptr, socket_info_ptr, iprmd_ptr, fd, OPC_FALSE);
			}
		
		/* If a match has been found, we try to translate it. If a translation is	*/
		/* not possible (due to full pools), then we will continue to look for 		*/
		/* other matches. Hence we try to perform a translation inside the loop.	*/					
		if (*xlate_match_found_ptr)
			{
			if (LTRACE_NAT_ACTIVE)
				op_prg_odb_print_major ("Original packets information has matched", "Translating packet...", OPC_NIL);
			
			/* If the max number of translates has been reached, then do NOT create a translate.	*/
			if (nat_info_ptr->num_xlates == nat_info_ptr->max_xlates)
				{
				if (LTRACE_NAT_ACTIVE)
					op_prg_odb_print_major ("Maximum translates limit reached", OPC_NIL);
				}
			else
				{
				xlate_ptr = ip_nat_xlate_create (xlate_config_ptr, socket_info_ptr, nat_info_ptr, in_intf, out_intf, fd, match_both_src_dest, err_msg);
			
				if (xlate_ptr != OPC_NIL)
					{
					/* If the original packet has been chosen using an ACL or a route map, this		*/
					/* information is stored in the xlate. This is done to prevent other traffic	*/
					/* from the same source to the same destination that does NOT pass the ACL from	*/
					/* piggybacking on this xlate. When a packet comes in and matches an active		*/
					/* xlate, it is passed through the ACL route map to ensure that it is legal for	*/
					/* the packet to use the xlate.													*/
				
					if (xlate_config_ptr->orig_pkt_info_ptr->src_info_ptr != OPC_NIL)
						{
						xlate_ptr->acl_ptr = xlate_config_ptr->orig_pkt_info_ptr->src_info_ptr->acl_ptr;
						xlate_ptr->route_map_name = xlate_config_ptr->orig_pkt_info_ptr->src_info_ptr->route_map_name;
						}
					
					else if (xlate_config_ptr->orig_pkt_info_ptr->dest_info_ptr != OPC_NIL) 
						{
						xlate_ptr->acl_ptr = xlate_config_ptr->orig_pkt_info_ptr->dest_info_ptr->acl_ptr;
						xlate_ptr->route_map_name = xlate_config_ptr->orig_pkt_info_ptr->dest_info_ptr->route_map_name;
						}

					/* CheckPoint Firewall: Single NAT rule can define both src and dest translation	*/
					/* If both src and dest translation defined for this xlate config,destination xlate */
					/* will be done first.  When attempting for src xlate, the destination address 		*/
					/* already been translated, so need to create xlate to match on the translated 		*/
					/* destination address 																*/
					if (IP_CHECKPOINT_IS_ENABLED (iprmd_ptr) && (fd == IpC_Nat_Hdr_Fd_Dest) &&
						(xlate_config_ptr->xlated_pkt_info_ptr != OPC_NIL) &&
						(xlate_config_ptr->xlated_pkt_info_ptr->src_info_ptr != OPC_NIL) &&
						(xlate_config_ptr->xlated_pkt_info_ptr->dest_info_ptr != OPC_NIL))
						{
						src_xlate_ptr = ip_nat_xlate_create (xlate_config_ptr, socket_info_ptr, nat_info_ptr, in_intf, out_intf, IpC_Nat_Hdr_Fd_Src, match_both_src_dest, err_msg);
						if (src_xlate_ptr != OPC_NIL)
							{
							/* Set destination match address for source translation to translated address	*/
							src_xlate_ptr->secondary_addr = xlate_ptr->xlated_addr;
							src_xlate_ptr->secondary_port = xlate_ptr->xlated_port;

							/* Only need to copy the source ACL	*/
							src_xlate_ptr->acl_ptr = xlate_config_ptr->orig_pkt_info_ptr->src_info_ptr->acl_ptr;
							}
						*src_xlate_ptr_ptr = src_xlate_ptr;
						} 					
					/*
					else
						*src_xlate_ptr = OPC_NIL;
					*/
					}
				}

			/* If a matching configuration has been found, we do not look for another	*/
			/* translate even if this configuration does not work due to lack of 		*/
			/* addresses in the pool etc. This will ensure that we use only the best	*/
			/* match for a given packet.												*/
			break;
			}		
		}
	
	/* If a match has been found but the translate cannot be created, then the appropriate	*/
	/* error message will be filled by xlate_create (). We must fill in a message if a 		*/
	/* matching translate could not be found.												*/
	if (*xlate_match_found_ptr == OPC_FALSE)
		{
		strcpy (err_msg, "NAT: No matching translate configuration found");
		if (LTRACE_NAT_ACTIVE)
			op_prg_odb_print_major (err_msg, OPC_NIL);
		}
		
	
	FRET (xlate_ptr);
	}

static Boolean 
ip_nat_orig_pkt_info_match (IpT_Nat_Orig_Pkt_Info* orig_pkt_info_ptr, IpT_Pkt_Socket_Info* socket_info_ptr, IpT_Rte_Module_Data* iprmd_ptr, 
	IpT_Nat_Hdr_Fd fd, Boolean addr_only)
	{
	Boolean match_found = OPC_FALSE;
	
	FIN (ip_nat_orig_pkt_info_match (orig_pkt_info_ptr, socket_info_ptr, iprmd_ptr, fd, addr_only));
	
	/* Match against source information or destination information as appropriate.	*/
	if (fd == IpC_Nat_Hdr_Fd_Src)
		match_found = ip_nat_orig_pkt_addr_info_match (orig_pkt_info_ptr->src_info_ptr, socket_info_ptr, fd, iprmd_ptr);
	else
		match_found = ip_nat_orig_pkt_addr_info_match (orig_pkt_info_ptr->dest_info_ptr, socket_info_ptr, fd, iprmd_ptr);
	
	/* Port and protocol must also be matched based on the calling function's request.	*/
	/* When this function is called to determine direction of a packet, then we match	*/
	/* address only. When matching to build a translation, we match port & protocol too.*/	
	if (!addr_only)
		{	
		/* If protocol is set, match against protocol.	*/
		if (match_found && (orig_pkt_info_ptr->protocol != IpC_Firewall_Protocol_Any))
			{
			match_found = (orig_pkt_info_ptr->protocol == socket_info_ptr->protocol);
			}
	
		/* If port is set, match against port. The port field is used in the case of static PAT.	*/
		/* This field is used to match the destination port of an incoming packet (to redirect		*/
		/* packets to a server on the inside network. Hence we will match the destination port		*/
		/* of the packet against the configured port.												*/
		if (match_found)
			{
			if ((fd == IpC_Nat_Hdr_Fd_Src) && (orig_pkt_info_ptr->src_port != IpC_Firewall_Port_Any))
				match_found = (orig_pkt_info_ptr->src_port == socket_info_ptr->source_port);
			else if ((fd == IpC_Nat_Hdr_Fd_Dest) && (orig_pkt_info_ptr->dest_port != IpC_Firewall_Port_Any)) 
				match_found = (orig_pkt_info_ptr->dest_port == socket_info_ptr->dest_port); 
			}
		}
		
	FRET (match_found);
	}

static Boolean
ip_nat_orig_pkt_addr_info_match (IpT_Nat_Orig_Pkt_Addr_Info* addr_info_ptr, IpT_Pkt_Socket_Info *socket_info_ptr, IpT_Nat_Hdr_Fd fd, IpT_Rte_Module_Data* iprmd_ptr)
	{
	Boolean							match_found = OPC_FALSE;
	InetT_Address					next_hop_addr;
	int								out_intf;
	const char*						intf_name = "Local";
	IpT_Rte_Table_Lookup			table_lookup;	
	InetT_Address_Range				addr_range;
	
	/** Compares the information of the given packet with an "Original Packets" structure	**/
	/** for a match. The original packet information may be an address/mask, an ACL or a	**/
	/** route map.																			**/
	FIN (ip_nat_orig_pkt_addr_info_match (addr_info_ptr, socket_info_ptr, fd, iprmd_ptr));
	
	/* If the address information is empty, then signal a failure.	*/
	if (addr_info_ptr == OPC_NIL)
		FRET (OPC_FALSE);
	
	switch (addr_info_ptr->type)
		{
		case (IpC_Nat_Pkt_Info_Type_Addr):
			/* Create an address range with address and subnet mask in the address information.	*/
			addr_range = inet_address_range_create (addr_info_ptr->addr, addr_info_ptr->smask);
		
			/* Check against source or destination address, based on input.	*/
			if (fd == IpC_Nat_Hdr_Fd_Src)
				match_found = inet_address_range_check (socket_info_ptr->source_address, &addr_range);
			else 
				match_found = inet_address_range_check (socket_info_ptr->dest_address, &addr_range);
			
			inet_address_range_destroy (&addr_range);
			break;
			
		case (IpC_Nat_Pkt_Info_Type_ACL):
			/* ACL may be NIL in the case of misconfiguration. That is treated as a success.	*/
			if (OPC_NIL == addr_info_ptr->acl_ptr)
				{
				match_found = OPC_TRUE;
				}
			else
				{
				match_found = Inet_Acl_Apply_Socket (iprmd_ptr, addr_info_ptr->acl_ptr, socket_info_ptr,
					INETC_ADDRESS_INVALID, &next_hop_addr, &out_intf, &table_lookup, intf_name);
				}
			break;
		
		case (IpC_Nat_Pkt_Info_Type_Route_Map):
			/* Currently, we are ignoring the values returned by any set term in the route map.	*/
			match_found = Ip_Rte_Map_Packet_Apply (iprmd_ptr, addr_info_ptr->route_map_name, socket_info_ptr->orig_pkptr,
				ip_rte_support_packet_match, ip_rte_support_packet_alter,  &next_hop_addr, &out_intf,
				&table_lookup, intf_name);
			break;		
		
		default:	
			break;
		}
				
	FRET (match_found);
	}
	
	

static IpT_Nat_Xlate_Element*
ip_nat_xlate_create (IpT_Nat_Xlate_Config* xlate_config_ptr, IpT_Pkt_Socket_Info* socket_info_ptr, IpT_Nat_Info* nat_info_ptr, 
	int in_intf, int out_intf, IpT_Nat_Hdr_Fd fd, Boolean match_both, char* err_msg)
	{
	IpT_Nat_Xlate_Element*	xlate_ptr;
	InetT_Address			xlated_addr;
	int						xlated_port;	
	
	FIN (ip_nat_xlate_create (xlate_config_ptr, socket_info_ptr, nat_info_ptr, in_intf, out_intf, fd, err_msg, match_both));

	/* If this config corresponds to an identity NAT, then we do not need to perform	*/
	/* any translation. 																*/
	if (xlate_config_ptr->mode == IpC_Nat_Xlation_No_Nat)
		{
		if (fd == IpC_Nat_Hdr_Fd_Src)			
			{
			xlated_addr = inet_address_copy (socket_info_ptr->source_address);
			xlated_port = socket_info_ptr->source_port;
			}
		else
			{
			xlated_addr = inet_address_copy (socket_info_ptr->dest_address);
			xlated_port = socket_info_ptr->dest_port;
			}
		
		xlate_ptr = ip_nat_xlate_build (socket_info_ptr, &xlated_addr, xlated_port,
			socket_info_ptr->protocol, fd, in_intf, 
			OPC_NIL  	/* pool address	*/, 
			OPC_FALSE	/* is recycled element	*/,
			match_both);
		
		FRET (xlate_ptr);
		}

	/* If source information is set, then create xlate based on source information.	*/
	if (fd == IpC_Nat_Hdr_Fd_Src)
		{
		/* If a pool set is to be used, then look for an address in all NAT pools. 		*/
		if (xlate_config_ptr->xlated_pkt_info_ptr->src_info_ptr->pool_name != OPC_NIL)
			{
			xlate_ptr = ip_nat_xlate_from_pool_set_create (xlate_config_ptr->xlated_pkt_info_ptr->src_info_ptr->pool_name,
				socket_info_ptr, nat_info_ptr, fd, in_intf, out_intf, match_both, err_msg);			
			}
		else
			{
			/* The address will be picked statically.	*/
			
			/* If the subnet mask of the original and translated packets is /32	*/
			/* then the address specified in the translated packets may be used	*/
			/* directly.														*/
			
			/* If the subnet mask of the original and translated packets in NOT	*/
			/* /32, then we must determine the offset of the original packet 	*/
			/* from the base address of the range and use the corresponding		*/
			/* address from the translated packets range.						*/
			
			/* Create the xlate from the source addr.	*/
			xlate_ptr = ip_nat_xlate_from_static_config_create (xlate_config_ptr, 
				socket_info_ptr, fd, in_intf, match_both, err_msg);			
			}						
		}
	else
		{	
		/* Else if the destination information is set, then create xlate based on dest information.	*/
		
		/* The destination information is changed for packets only in two cases. 	*/
		/* - This is the reverse direction mapping that has been generated as a		*/
		/* result of an inside->outside static mapping.								*/
		/* - This is the result of inside destination NAT command, where the local	*/
		/* destination is picked for an incoming packet from a pool.				*/		

		if (xlate_config_ptr->xlated_pkt_info_ptr->dest_info_ptr->pool_name != OPC_NIL)
			{
			xlate_ptr = ip_nat_xlate_from_pool_set_create (xlate_config_ptr->xlated_pkt_info_ptr->dest_info_ptr->pool_name,
				socket_info_ptr, nat_info_ptr, fd, in_intf, out_intf, match_both, err_msg);
					
			}
		else
			{
			/* The xlate will be picked up statically. This case can occur only for	*/
			/* connections originating from outside, bound for a server inside the	*/
			/* network. The matching xlate config is a reverse mapping that has		*/
			/* been constructed and applied on the outside interface based on a		*/
			/* static xlate defined on the inside interface.						*/
			xlate_ptr = ip_nat_xlate_from_static_config_create (xlate_config_ptr, 
				socket_info_ptr, fd, in_intf, match_both, err_msg);
			}			
		}
		
	FRET (xlate_ptr);
	}

static Compcode
ip_nat_xlate_database_insert (Packet* pkptr, IpT_Pkt_Socket_Info* socket_info_ptr, IpT_Nat_Xlate_Element *xlate_ptr, 
	List* xlate_database_lptr, List* peer_xlate_database_lptr, IpT_Nat_Info* nat_info_ptr, int in_intf, int out_intf)
	{
	IpT_Nat_Xlate_Element*			reverse_xlate_ptr;

	/* If an xlate is valid, add it to the list of xlates on this interface.	*/
	/* Element is added to head in an LRU (least recently used) implementation.	*/	
	/* A reverse translate is introduced to the outgoing interface in order to	*/
	/* facilitate traffic returning in the opposite direction. If the forward	*/
	/* translate is being put in the source list of the incoming interface, the	*/
	/* reverse translation will be put in the destination list of the outgoing	*/
	/* interface. Also, the original and the xlated addresses are swapped.		*/	
	FIN (ip_nat_xlate_database_insert (args));
	
	/* If the packet is a reverse bgutil tracer packet, we do not want it to create an	*/
	/* xlate. This is a fake packet. If an xlate is created, then traffic in the 		*/
	/* opposite direction may get around the security level check.						*/
	if ((socket_info_ptr->protocol == IpC_Protocol_Basetraf) &&
		(!op_pk_encap_flag_is_set (pkptr, OMSC_BGUTIL_ENCAP_FLAG_INDEX)) && 
		(!op_pk_encap_flag_is_set (pkptr, OMSC_SECURITY_ENCAP_FLAG_INDEX)))
		{
		ip_nat_xlate_elem_destroy (xlate_ptr, OPC_TRUE /* destroy time variable also */ );
		FRET (OPC_COMPCODE_SUCCESS);
		}
			
	if (xlate_ptr != OPC_NIL)
		{		
		reverse_xlate_ptr = ip_nat_xlate_element_alloc (OPC_FALSE /* is translate fwd? */);

		/* The original and translated fields will be swapped for the reverse xlate.	*/
		reverse_xlate_ptr->orig_addr = inet_address_copy (xlate_ptr->xlated_addr);
		reverse_xlate_ptr->xlated_addr = inet_address_copy (xlate_ptr->orig_addr);
		reverse_xlate_ptr->orig_port = xlate_ptr->xlated_port;
		reverse_xlate_ptr->xlated_port = xlate_ptr->orig_port;
			
		/* The secondary address and port will be the same as the original xlate.	*/
		reverse_xlate_ptr->secondary_addr = inet_address_copy (xlate_ptr->secondary_addr);
		reverse_xlate_ptr->secondary_port = xlate_ptr->secondary_port;
		
		/* The expiry time will be the same for both the xlates.	*/
		/* Both will point to the same memory.						*/	
		reverse_xlate_ptr->expiry_time_ptr = xlate_ptr->expiry_time_ptr;	
		
		/* The reverse translate will not point to any pool. This 	*/
		/* is because the "translated" information in the reverse	*/
		/* translate is actually the "original" information in the	*/
		/* forward direction. Hence, for a reverse translate we 	*/
		/* must be freeing the "original" information and not the	*/
		/* "translated" information. Since the xlate element does	*/
		/* not have a forward or reverse tag, we have no means of	*/
		/* distinguishing a forward xlate and reverse xlate. The	*/
		/* pool information of the reverse xlate is set to OPC_NIL.	*/
		/* The element will be freed from the corresponding forward	*/
		/* translate.												*/
		reverse_xlate_ptr->pool_ptr = OPC_NIL;
		
		/* The translates should contain references to each other, so	*/
		/* that both are destroyed on timer expiry.						*/
		xlate_ptr->peer_xlate_ptr = reverse_xlate_ptr;
		reverse_xlate_ptr->peer_xlate_ptr = xlate_ptr;		
		
		/* The outgoing interface index is also needed to pick the correct	*/
		/* translate. A given address may be translated to different		*/
		/* addresses when going out on different interfaces.				*/
		xlate_ptr->out_intf = out_intf;
		reverse_xlate_ptr->out_intf = in_intf;
		
		op_prg_list_insert (xlate_database_lptr, xlate_ptr, OPC_LISTPOS_HEAD);
		xlate_ptr->parent_database_lptr = xlate_database_lptr;
		op_prg_list_insert (peer_xlate_database_lptr, reverse_xlate_ptr, OPC_LISTPOS_HEAD);
		reverse_xlate_ptr->parent_database_lptr = peer_xlate_database_lptr;
				
		/* If the xlate is not static, then its expiry time must be set correctly.	*/
		/* We do it here (and not in xlate_build) because we have the timeout info	*/
		/* here.																	*/
		if (*xlate_ptr->expiry_time_ptr != IpC_Nat_Xlate_Expiry_Never)
			*xlate_ptr->expiry_time_ptr = op_sim_time () + nat_info_ptr->xlate_timeout_sec;
		
		/* Increment number of translates on the node. Even though we create two	*/
		/* translate elements (forward and reverse) they both correspond to one		*/
		/* translate only. The two data structures are an implementation artefact.	*/
		nat_info_ptr->num_xlates++;
		
		}
	FRET (OPC_COMPCODE_SUCCESS);
	}
	

static IpT_Nat_Xlate_Element*
ip_nat_xlate_from_pool_set_create (char* pool_name, IpT_Pkt_Socket_Info* socket_info_ptr, IpT_Nat_Info* nat_info_ptr, 
	IpT_Nat_Hdr_Fd fd, int in_intf, int out_intf, Boolean match_both, char* err_msg)
	{
	IpT_Nat_Pool_Set		*intf_pool_set_ptr, *global_pool_set_ptr;	
	IpT_Nat_Xlate_Element*	xlate_ptr = OPC_NIL;
	char					pool_hash_key [128];	
	
	/** This function tries to pick an address from a pool given the pool id and	**/
	/** outgoing interface. Since pools may also be defined globally, we look in 	**/
	/** two places "<pool name>-<out_intf>" and "<pool name>-<all_intf>". The order	**/
	/** of querying different pools will be as follows:-							**/
	/**  - Interface specific pool (NAT only)										**/
	/**  - Global pool (NAT only)													**/
	/**  - Recycle expired xlates from the database.								**/
	/**  - Interface specific pool (NAT only)										**/
	/**  - Global pool (NAT only)													**/
	/**  - Interface specific pool (NAT and PAT)									**/	
	/**  - Global pool (NAT and PAT)												**/	
	FIN (ip_nat_xlate_from_pool_set_create (pool_name, socket_info_ptr, nat_info_ptr, fd, in_intf, out_intf, err_msg));
	
	sprintf (pool_hash_key, "%s-%d", pool_name, out_intf);
	intf_pool_set_ptr = (IpT_Nat_Pool_Set *) prg_string_hash_table_item_get (nat_info_ptr->pool_set_htable_ptr, pool_hash_key);		
	
	/* The first time we try to use only NAT. So, the third argument (use PAT) is	*/
	/* set to false.																*/	
	if (intf_pool_set_ptr != OPC_NIL)
		xlate_ptr = ip_nat_xlate_from_pool_create (intf_pool_set_ptr, socket_info_ptr, in_intf, OPC_FALSE, fd, match_both);
	
	if (xlate_ptr == OPC_NIL)						
		{		
		/* Check if there are any global pools that can be used.	*/
		sprintf (pool_hash_key, "%s-%d", pool_name, IpC_Nat_Intf_Index_All);
		global_pool_set_ptr = (IpT_Nat_Pool_Set *) prg_string_hash_table_item_get (nat_info_ptr->pool_set_htable_ptr, pool_hash_key);	
		
		if (global_pool_set_ptr != OPC_NIL)
			xlate_ptr = ip_nat_xlate_from_pool_create (global_pool_set_ptr, socket_info_ptr, in_intf, OPC_FALSE, fd, match_both);			
	
		if (xlate_ptr == OPC_NIL)
			{
			/* No xlate has been found. Recycle any expired xlates from the database and try again.	*/
			ip_nat_xlate_database_clean (in_intf, nat_info_ptr, fd);
			
			/* Try again for NAT in the local and global pool sets.	*/
			if (intf_pool_set_ptr != OPC_NIL)
				xlate_ptr = ip_nat_xlate_from_pool_create (intf_pool_set_ptr, socket_info_ptr, in_intf, OPC_FALSE, fd, match_both);
			
			if (xlate_ptr == OPC_NIL)
				{
				if (global_pool_set_ptr != OPC_NIL)
					xlate_ptr = ip_nat_xlate_from_pool_create (global_pool_set_ptr, socket_info_ptr, in_intf, OPC_FALSE, fd, match_both);			
			
			/* If no xlate has been created, try again in intf and global pool-sets, but use PAT also this time.	*/
				if (xlate_ptr == OPC_NIL)
					{
					if (intf_pool_set_ptr != OPC_NIL)
						xlate_ptr = ip_nat_xlate_from_pool_create (intf_pool_set_ptr, socket_info_ptr, in_intf, OPC_TRUE, fd, match_both);			
					
					if (xlate_ptr == OPC_NIL) 
						{
						if (global_pool_set_ptr != OPC_NIL)
							xlate_ptr = ip_nat_xlate_from_pool_create (global_pool_set_ptr, socket_info_ptr, in_intf, OPC_TRUE, fd, match_both);			
						}
					}
				}
			}
		}
	
	if (xlate_ptr == OPC_NIL)
		{
		strcpy (err_msg, "NAT: No addresses available in pool");
		if (LTRACE_NAT_ACTIVE)
			op_prg_odb_print_major (err_msg, OPC_NIL); 
		}
	
	FRET (xlate_ptr);
	}
	
static IpT_Nat_Xlate_Element*
ip_nat_xlate_from_pool_create (IpT_Nat_Pool_Set* pool_set_ptr, IpT_Pkt_Socket_Info* socket_info_ptr,
	int in_intf, Boolean use_nat_and_pat, IpT_Nat_Hdr_Fd fd, Boolean match_both)
	{
	int						num_pools, pool_index;
	IpT_Nat_Xlate_Element*	xlate_ptr	= OPC_NIL;
	IpT_Nat_Pool*			pool_ptr; 
	InetT_Address*			addr_ptr;
	int*					port_ptr;
	
	FIN (ip_nat_xlate_from_pool_create (pool_set_ptr, socket_info_ptr, int in_intf, use_nat_and_pat, fd, match_both));
	
	/* Loop through all pools of type NAT till a free address is found.	*/
	num_pools = op_prg_list_size (pool_set_ptr->pool_lptr);
	
	for (pool_index = 0; pool_index < num_pools; pool_index++)
		{		
		pool_ptr = (IpT_Nat_Pool *) op_prg_list_access (pool_set_ptr->pool_lptr, pool_index);
		
		/* If we are supposed to look at only NAT pools, and we have reached	*/
		/* the first PAT pool, then we should stop looking. All PAT pools are	*/
		/* stored below the NAT pools in the list.								*/
		if ((use_nat_and_pat == OPC_FALSE) && (pool_ptr->type == IpC_Nat_Pool_PAT))
			break;
		
		/* This is a valid pool to look for addresses (NAT or PAT).	*/
		/* Check to see if there is anything in the free list.		*/
		if ((pool_ptr->free_elem_lptr != OPC_NIL) && (op_prg_list_size (pool_ptr->free_elem_lptr) > 0))
			{		
			/* Write a debug message if the pool is rotary. We do not expect to have any	*/
			/* freeing of rotary pool elements.												*/
			if (pool_ptr->rotary)
				{
				if (LTRACE_NAT_ACTIVE)
					{
					op_prg_odb_print_major ("Invalid pool status", "A rotary pool has an element in the free list",
						"Rotary pools are not expected to recycle addresses", OPC_NIL);
					}
				}				
			
			/* Build an xlate from an element in the free list.	*/
			if (pool_ptr->type == IpC_Nat_Pool_NAT)
				{
				addr_ptr = (InetT_Address *) op_prg_list_remove (pool_ptr->free_elem_lptr, OPC_LISTPOS_HEAD);
				
				/* For dynamic NAT, the port and protocol can be any value.	*/
				/* The last argument indicates if an element from the free	*/
				/* list is being used for this xlate.						*/
				xlate_ptr = ip_nat_xlate_build (socket_info_ptr, addr_ptr, IpC_Firewall_Port_Any, 
					IpC_Firewall_Protocol_Any, fd, in_intf, pool_ptr, OPC_TRUE, match_both);
				
				/* The address in the free list is dynamically allocated memory.	*/
				inet_address_destroy_dynamic (addr_ptr);				
				}
			else
				{
				port_ptr = (int *) op_prg_list_remove (pool_ptr->free_elem_lptr, OPC_LISTPOS_HEAD);
				
				/* For dynamic PAT, the address will be the min_addr in the pool object	*/
				/* and the port value is being allocated from the free list. The		*/
				/* protocol can be any value.											*/
				/* The last argument indicates if an element from the free				*/
				/* list is being used for this xlate.									*/
				xlate_ptr = ip_nat_xlate_build (socket_info_ptr, &(pool_ptr->min_addr), *port_ptr,
					IpC_Firewall_Protocol_Any, fd, in_intf, pool_ptr, OPC_TRUE, match_both);
				
				/* The memory used by the element in the free list must be freed.	*/
				op_prg_mem_free (port_ptr);				
				}
			/* An xlate has been built. No need to look further.	*/
			break;
			} /* End (If there is a free element in the pool)	*/
		else
			{
			/* The free list is empty. Try to allocate something from the pool itself.	*/
			if (pool_ptr->type == IpC_Nat_Pool_NAT)
				{
				/* Check to see if an address is available for using in the xlate.	*/
				/* If no addresses are left, then the next_addr value is set to		*/
				/* invalid by the allocation function.								*/	
				if (!inet_address_equal (pool_ptr->next_addr, INETC_ADDRESS_INVALID))
					{
					xlate_ptr = ip_nat_xlate_build (socket_info_ptr, &(pool_ptr->next_addr), IpC_Firewall_Port_Any,
						IpC_Firewall_Protocol_Any, fd, in_intf, pool_ptr, OPC_FALSE, match_both);
					}
				
				}
			else if (use_nat_and_pat == OPC_TRUE)
				{
				/* Check if a port is available. The port value is set to invalid if it	*/
				/* goes out of bounds.													*/
				if (pool_ptr->next_port != IpC_Firewall_Port_Max + 1)
					{
					xlate_ptr = ip_nat_xlate_build (socket_info_ptr, &(pool_ptr->min_addr), pool_ptr->next_port,
						IpC_Firewall_Protocol_Any, fd, in_intf, pool_ptr, OPC_FALSE, match_both);
					}
				}
			/* If a translate has been built, we need not look in the remaining pools.	*/
			if (xlate_ptr != OPC_NIL)
				break;
			} /* End if the free list is empty.	*/
		} /* End for all pools in the pool set	*/
	
	FRET (xlate_ptr);
	}

static void
ip_nat_xlate_database_clean (int intf_index, IpT_Nat_Info* nat_info_ptr, IpT_Nat_Hdr_Fd fd)
	{
	int						num_xlates, xlate_index;
	IpT_Nat_Xlate_Element*	xlate_ptr;
	double					curr_time;	
	List*					xlate_database_lptr;
	IpT_Nat_Intf_Info*		intf_info_ptr;
	
	/** This function goes through the xlate database and frees elements	**/
	/** that have expired.													**/
	FIN (ip_nat_xlate_database_clean (intf_index, nat_info_ptr, fd));
	
	intf_info_ptr = ip_nat_intf_info_get (nat_info_ptr->intf_info_htable_ptr, intf_index, OPC_FALSE /* do not create new object */);
	
	if (intf_info_ptr == OPC_NIL)
		FOUT;
	
	xlate_database_lptr = intf_info_ptr->xlate_database_lptr_array [fd];

	curr_time = op_sim_time ();
	
	num_xlates = op_prg_list_size (xlate_database_lptr);
	
	for (xlate_index = 0; xlate_index < num_xlates; xlate_index++)
		{
		xlate_ptr = (IpT_Nat_Xlate_Element	*) op_prg_list_access (xlate_database_lptr, xlate_index);
		
		/* Skip this translate if it does not point to any particular pool.	*/
		if (xlate_ptr->pool_ptr == OPC_NIL)
			continue;

		if (*xlate_ptr->expiry_time_ptr < curr_time)
			{					
			
			/* Call the function that will remove the element from the database and */
			/* free up the memory associated with it. This function will also		*/
			/* return the address/port to the free list, if it is coming from a		*/
			/* non-rotary pool.														*/
			ip_nat_remove_xlate_from_database (xlate_ptr, xlate_index, nat_info_ptr,
				OPC_TRUE /* Remove peer xlate also.	*/);
			
			/* Since the list is one smaller than it was before, we need to adjust the counters.	*/
			xlate_index--;
			num_xlates--;
			}
		}
	FOUT;
	}
		
static void
ip_nat_xlate_apply (Packet* pkptr, IpT_Pkt_Socket_Info* socket_info_ptr, IpT_Nat_Xlate_Element* xlate_ptr,
	IpT_Nat_Hdr_Fd fd, IpT_Rte_Module_Data* iprmd_ptr)
	{
	/** This function changes the source/dest addr/port of the packet based on the	**/
	/** translation that has been selected for this packet.							**/
	FIN (ip_nat_xlate_apply (pkptr, socket_info_ptr, xlate_ptr, fd, iprmd_ptr));
	
	if (LTRACE_NAT_XLATE_ACTIVE)
		{
		char src_addr_str [INETC_ADDR_STR_LEN], dest_addr_str [INETC_ADDR_STR_LEN], msg_str [1024];
		inet_address_print (src_addr_str, socket_info_ptr->source_address);
		inet_address_print (dest_addr_str, socket_info_ptr->dest_address);
		sprintf (msg_str, "Source Address: %s Port: %d \t Dest Address: %s Port: %d",
			src_addr_str, socket_info_ptr->source_port, dest_addr_str, socket_info_ptr->dest_port);
		op_prg_odb_print_major ("Original Packet", msg_str, OPC_NIL);
		}
				
	if (fd == IpC_Nat_Hdr_Fd_Src)
		{
		/* If the field to be changed is the source, then the source information is changed.	*/
		/* Port is changed if it is set to a specific (non-wildcard value).						*/		

		/* Update the fields in the socket information.	*/
		socket_info_ptr->source_address = xlate_ptr->xlated_addr;
		
		if (xlate_ptr->xlated_port != IpC_Firewall_Port_Any)
			socket_info_ptr->source_port = xlate_ptr->xlated_port;
		
		/* Apply the socket information on to the given packet.	*/
		ip_support_ip_pkt_socket_info_apply (pkptr, socket_info_ptr,
			OPC_TRUE /* Apply info to IP header and actual source fields (for bgutil packets)	*/,
			OPC_TRUE /* Change the source information */,
			OPC_FALSE /* Leave dest info unchanged.	*/);
		}
	else
		{
		/* If the field to be changed is the dest, then the source information is changed.	*/
		/* Port is changed if it is set to a specific (non-wildcard value).					*/		
		
		/* Update the fields in the socket information.	*/
		socket_info_ptr->dest_address = xlate_ptr->xlated_addr;
		
		if (xlate_ptr->xlated_port != IpC_Firewall_Port_Any)
			socket_info_ptr->dest_port = xlate_ptr->xlated_port;
		
		/* Apply the socket information on to the given packet.	*/
		ip_support_ip_pkt_socket_info_apply (pkptr, socket_info_ptr,
			OPC_TRUE /* Apply info to IP header and actual source fields (for bgutil packets)	*/,
			OPC_FALSE /* Leave source info unchanged */,
			OPC_TRUE /* Change destination information */);
		
		}
	
	if (LTRACE_NAT_XLATE_ACTIVE)
		{
		char src_addr_str [INETC_ADDR_STR_LEN], dest_addr_str [INETC_ADDR_STR_LEN], msg_str [1024];
		inet_address_print (src_addr_str, socket_info_ptr->source_address);
		inet_address_print (dest_addr_str, socket_info_ptr->dest_address);
		sprintf (msg_str, "Source Address: %s Port: %d \t Dest Address: %s Port: %d",
			src_addr_str, socket_info_ptr->source_port, dest_addr_str, socket_info_ptr->dest_port);
		op_prg_odb_print_major ("Translated Packet", msg_str, OPC_NIL);
		}
	
	/* Update the expiry time of this xlate element, if it is not a persistent xlate.	*/
	if (*xlate_ptr->expiry_time_ptr != IpC_Nat_Xlate_Expiry_Never)
		*xlate_ptr->expiry_time_ptr = op_sim_time () + iprmd_ptr->nat_info_ptr->xlate_timeout_sec;
	
	FOUT;
	}


static IpT_Nat_Xlate_Element*
ip_nat_xlate_from_static_config_create (IpT_Nat_Xlate_Config* config_ptr,IpT_Pkt_Socket_Info* socket_info_ptr, 
	IpT_Nat_Hdr_Fd fd, int in_intf, Boolean match_both, char* err_msg)
	{
	IpT_Nat_Xlate_Element*	xlate_ptr;
	int						offset;
	InetT_Address			xlated_addr;
	OpT_Int32				xlated_port;

	/** This function builds an xlate element for a static mapping. If the direction	**/
	/** is outgoing, then the source address will be changed and if the direction is	**/
	/** incoming, then the destination address will be changed. In either case, the		**/
	/** mapped address will have a one-to-one correspondence with the original address.	**/
	FIN (ip_nat_xlate_from_static_config_create (config_ptr, socket_info_ptr, dir, in_intf, err_msg));
	
	/* This is a static NAT configuration. Based on the direction and  address, we 	*/
	/* need to pick the correct address from the range.								*/
	if (fd == IpC_Nat_Hdr_Fd_Src)
		{
		/* Get the offset of the address of this packet in the original set of addresses.	*/
		/* In case of outgoing packets, the address that is being translated is the source	*/
		/* address.																			*/	
		offset = ip_nat_offset_from_addr_get (&(socket_info_ptr->source_address), 
			&(config_ptr->orig_pkt_info_ptr->src_info_ptr->addr),
			config_ptr->orig_pkt_info_ptr->src_info_ptr->smask);
		
		/* Use this offset to pick an address in the translated set of addresses.	*/
		/* Ensure that the global address is not a network address or a broadcast	*/
		/* address.																	*/		
		xlated_addr = ip_nat_addr_from_offset_get (offset, &(config_ptr->xlated_pkt_info_ptr->src_info_ptr->addr),
			config_ptr->orig_pkt_info_ptr->src_info_ptr->smask);
		xlated_port = config_ptr->xlated_pkt_info_ptr->src_port;
	
		}
	else
		{
		/* Get the offset of the address of this packet in the original set of addresses.	*/
		/* In case of incoming packets, the address that is being translated is the dest	*/
		/* address.																			*/	
		offset = ip_nat_offset_from_addr_get (&(socket_info_ptr->dest_address),
			&(config_ptr->orig_pkt_info_ptr->dest_info_ptr->addr),
			config_ptr->orig_pkt_info_ptr->dest_info_ptr->smask);
		
		/* Use this offset to pick an address in the translated set of addresses.	*/
		/* Ensure that the global address is not a network address or a broadcast	*/
		/* address.																	*/
		xlated_addr = ip_nat_addr_from_offset_get (offset, &(config_ptr->xlated_pkt_info_ptr->dest_info_ptr->addr),
			config_ptr->orig_pkt_info_ptr->dest_info_ptr->smask);

		xlated_port = config_ptr->xlated_pkt_info_ptr->dest_port;
		}
				
	/* Build an xlate using this information. The last two arguments are for the dynamic pool	*/
	/* from which the address is picked (which is nil in this static case, and if this xlate	*/
	/* is being built from a recycled element (which is not valid for static configuration).	*/
	if (!inet_address_equal (xlated_addr, INETC_ADDRESS_INVALID))
		xlate_ptr = ip_nat_xlate_build (socket_info_ptr, &xlated_addr, xlated_port,
			config_ptr->orig_pkt_info_ptr->protocol, fd, in_intf, OPC_NIL, OPC_FALSE, match_both);    
	else
		xlate_ptr = OPC_NIL;

	
	if (xlate_ptr == OPC_NIL)
		{
		strcpy (err_msg, "NAT: No matching static address found");
		if (LTRACE_NAT_ACTIVE)
			{
			op_prg_odb_print_major (err_msg, OPC_NIL);
			}
		}
	
	FRET (xlate_ptr);
	}
	


static Boolean
ip_nat_addr_in_pool_check (IpT_Nat_Pool_Set* pool_set_ptr, IpT_Pkt_Socket_Info* socket_info_ptr)
	{
	int					num_pools, pool_index;
	IpT_Nat_Pool*		pool_ptr;
	Boolean				match_found = OPC_FALSE;
		
	/** This function checks to see if the destination address of the given packet matches	**/
	/** any address in the pool. If it does, then that means that this packet is a packet	**/
	/** coming in from an outside network bound for an inside network.						**/
	FIN (ip_nat_addr_in_pool_check (pool_set_ptr, socket_info_ptr));
	
	num_pools = op_prg_list_size (pool_set_ptr->pool_lptr);
	
	for (pool_index = 0; pool_index < num_pools; pool_index++)
		{
		pool_ptr = (IpT_Nat_Pool *) op_prg_list_access (pool_set_ptr->pool_lptr, pool_index);
		
		if (pool_ptr->type == IpC_Nat_Pool_NAT)
			{
			/* If it is a NAT pool, we must check if the address falls within a range.	*/
			if (inet_address_ptr_ge (&(socket_info_ptr->dest_address), &(pool_ptr->min_addr)) &&
				inet_address_ptr_le (&(socket_info_ptr->dest_address), &(pool_ptr->max_addr)))
				{
				match_found = OPC_TRUE;
				break;
				}
			}
		else
			{
			/* If the pool is PAT, then the address must be exactly equal to the min	*/
			/* address.																	*/
			if (inet_address_equal (socket_info_ptr->dest_address, pool_ptr->min_addr))
				{
				match_found = OPC_TRUE;
				break;
				}
			}
		}
	
	FRET (match_found);
	}

static void
ip_nat_xlate_elem_destroy (IpT_Nat_Xlate_Element* xlate_ptr, Boolean destroy_time)
	{
	FIN (ip_nat_xlate_elem_destroy (xlate_ptr, destroy_time));
	
	if (xlate_ptr != OPC_NIL)
		{
		inet_address_destroy (xlate_ptr->orig_addr);
		inet_address_destroy (xlate_ptr->secondary_addr);
		inet_address_destroy (xlate_ptr->xlated_addr);
	
		if (destroy_time)
			{
			op_prg_mem_free (xlate_ptr->expiry_time_ptr);
			}

		/* Other fields are shared memory. Do not free them.	*/

		op_prg_mem_free (xlate_ptr);
		}
	
	FOUT;
	}

static IpT_Nat_Xlate_Element*
ip_nat_xlate_build (IpT_Pkt_Socket_Info* socket_info_ptr, InetT_Address* addr_ptr, int port, 
					int protocol, IpT_Nat_Hdr_Fd fd, int PRG_ARG_UNUSED (in_intf), IpT_Nat_Pool *pool_ptr, Boolean is_recycled, Boolean match_both)	
	{
	IpT_Nat_Xlate_Element*	xlate_ptr;
	PrgT_Compcode			status;	
	
	/** This function builds an xlate element for the xlate database.	**/
	FIN (ip_nat_xlate_build (args));
	
	xlate_ptr = ip_nat_xlate_element_alloc (OPC_TRUE /* translate in the forward direction */);
	
	xlate_ptr->pool_ptr 			= pool_ptr;
	xlate_ptr->protocol 			= protocol;
	xlate_ptr->xlated_addr			= inet_address_copy (*addr_ptr);	
	xlate_ptr->xlated_port			= port;
		
	/* Set the various fields in the xlate element.	*/
	if (fd == IpC_Nat_Hdr_Fd_Src)		
		{
		xlate_ptr->orig_addr 		= inet_address_copy (socket_info_ptr->source_address);		
		
		/* The port value needs to be noted only if it not wildcard.	*/
		if (port != IpC_Firewall_Port_Any)
			xlate_ptr->orig_port = socket_info_ptr->source_port;
		}	
	else
		{		
		xlate_ptr->orig_addr = inet_address_copy (socket_info_ptr->dest_address);
		
		/* The port value needs to be noted only if it not wildcard.	*/
		if (port != IpC_Firewall_Port_Any)
			xlate_ptr->orig_port = socket_info_ptr->dest_port;
		}

	/* If need to match both source and destination for xlate			*/
	/* set the secondary_addr information								*/
	if (match_both)
		{
		if (fd == IpC_Nat_Hdr_Fd_Dest)
			{
			xlate_ptr->secondary_addr = inet_address_copy (socket_info_ptr->source_address);
			xlate_ptr->secondary_port = socket_info_ptr->source_port;
			}
		else
			{
			xlate_ptr->secondary_addr = inet_address_copy (socket_info_ptr->dest_address);
			xlate_ptr->secondary_port = socket_info_ptr->dest_port; 			
			}
		}
	/* If rotary pools are being used, then the secondary address must	*/
	/* also be recorded since a single xlate will be used for a source	*/
	/* dest pair and not just a source.									*/
	else if ((pool_ptr != OPC_NIL) && (pool_ptr->rotary == OPC_TRUE))
		{
		if (fd == IpC_Nat_Hdr_Fd_Dest)
			{
			/* We assume that rotary pools will always be configured from 	*/
			/* outside to inside. Hence the secondary address will be the	*/
			/* source address.												*/
			xlate_ptr->secondary_addr = inet_address_copy (socket_info_ptr->source_address);
			xlate_ptr->secondary_port = socket_info_ptr->source_port;
			}
		else
			op_sim_end ("Error in ip_nat", "Rotary pools cannot be used to go from inside to outside", "", "");
		}
	else
		{
		/* Otherwise, the secondary address is of no consequence.		*/
		/* The secondary port is set to Any during initialization.		*/	
		xlate_ptr->secondary_addr = inet_address_copy (INETC_ADDRESS_INVALID);
		}		
	
	if (pool_ptr == OPC_NIL)
		{
		/* The xlate is not from a dynamic pool. It is static and hence	*/
		/* will not expire for the duration of the simulation.			*/
		*xlate_ptr->expiry_time_ptr = IpC_Nat_Xlate_Expiry_Never;		
		}
	else
		{
		/* Set the timeout to current time. It will be set correctly in the	*/
		/* calling function or its calling function, since this function	*/
		/* does not have access to the timeout value.						*/
		*xlate_ptr->expiry_time_ptr = op_sim_time ();
		
		/* If the address/port used in the xlate is not a recycled element	*/
		/* we need to update the next addr/port that can be used from this	*/
		/* pool. We also need to perform some sanity checks.				*/
		if (!is_recycled)
			{
			if (pool_ptr->type == IpC_Nat_Pool_NAT)
				{				
				/* Pick the next address to be allocated for NAT.		*/
				/* The address must not be out of the pool, a broadcast	*/
				/* address, or a network address.						*/
				do 
					{
					if (inet_address_equal (pool_ptr->next_addr, pool_ptr->max_addr))
						{
						inet_address_destroy (pool_ptr->next_addr);
					
						if (pool_ptr->rotary == OPC_TRUE)
							{
							/* For a rotary pool, we go to the first node if we hit	*/
							/* the max. Also, we make use of the assumption that	*/
							/* the address just allocated is the address in the		*/
							/* next_addr field.										*/
							pool_ptr->next_addr = inet_address_copy (pool_ptr->min_addr);
							}
						else
							{
							/* If we hit the max address in a non-rotary pool, then	*/
							/* no more addresses can be allocated.					*/
							pool_ptr->next_addr = inet_address_copy (INETC_ADDRESS_INVALID);
							}
						/* No more incrementing is required in either case.	*/
						break;
						}
					
					/* A failure status is returned if we hit a broadcast address.	*/
					status = inet_address_increment (&(pool_ptr->next_addr), pool_ptr->smask);
					} 
				while ((status == PrgC_Compcode_Failure)||
					inet_address_is_network (pool_ptr->next_addr, pool_ptr->smask));
				}
			else
				{
				/* This is a PAT pool. Increment the next port of the pool.	*/
				/* The calling function will ensure that this function is 	*/
				/* not called when the next_port value exceeds the max port.*/
				pool_ptr->next_port++;
				}
			}
		}
	FRET (xlate_ptr);
	}
	
static IpT_Nat_Xlate_Element*		
ip_nat_xlate_element_alloc (Boolean fwd_xlate)
	{
	IpT_Nat_Xlate_Element*	xlate_ptr;
	
	/** This function allocates memory for an xlate element and	**/
	/** initializes all the fields.								**/
	FIN (ip_nat_xlate_element_alloc ());
	
	xlate_ptr = (IpT_Nat_Xlate_Element *) op_prg_pmo_alloc (nat_xlate_pmo_handle);
	xlate_ptr->orig_port	 	= IpC_Firewall_Port_Any;
	xlate_ptr->xlated_port 		= IpC_Firewall_Port_Any;
	xlate_ptr->secondary_port 	= IpC_Firewall_Port_Any;
	xlate_ptr->protocol		 	= IpC_Firewall_Protocol_Any;
	xlate_ptr->pool_ptr			= OPC_NIL;
	xlate_ptr->peer_xlate_ptr	= OPC_NIL;
	xlate_ptr->parent_database_lptr	= OPC_NIL;
	xlate_ptr->acl_ptr			= OPC_NIL;
	xlate_ptr->route_map_name 	= OPC_NIL;
	
	/* If the translate is in the forward direction, memory is allocated for	*/
	/* expiry time and reference count. 										*/
	if (fwd_xlate)
		{
		xlate_ptr->expiry_time_ptr = (double *) prg_cmo_alloc (nat_cmo_handle, sizeof (double));
		}
	
	FRET (xlate_ptr);
	}

static int
ip_nat_offset_from_addr_get (InetT_Address* addr_ptr, InetT_Address* start_addr_ptr, InetT_Subnet_Mask PRG_ARG_UNUSED (smask))
	{
	int	offset;
	
	/** This function calculates the offset of an address in a given address range.	**/
	FIN (ip_nat_offset_from_addr_get (addr_ptr, start_addr_ptr, smask));
	
	/* Currently, we cannot perform this operation on v6 addresses.	*/
	if ((addr_ptr->addr_family != InetC_Addr_Family_v4) || (start_addr_ptr->addr_family != InetC_Addr_Family_v4))
		{
		FRET (IpC_Nat_Addr_Offset_Invalid);
		}
	
	/* For v4 addresses, the offset is nothing but the arithmetic difference.	*/
	/* For now, we do not do any error checking using the subnet mask.			*/
	offset = addr_ptr->address.ipv4_addr - start_addr_ptr->address.ipv4_addr;
	
	if (offset < 0)
		offset = IpC_Nat_Addr_Offset_Invalid;
	
	FRET (offset);
	}

static InetT_Address
ip_nat_addr_from_offset_get (int offset, InetT_Address* start_addr_ptr, InetT_Subnet_Mask smask)
	{
	InetT_Address		ret_addr;
	
	/** This function returns an address given a start address and an offset.	**/	
	FIN (ip_nat_addr_from_offset_get (offset, start_addr_ptr, smask));
	
	/* Currently, this function works only with v4 addresses.	*/
	if (start_addr_ptr->addr_family != InetC_Addr_Family_v4)
		{
		ret_addr = INETC_ADDRESS_INVALID;
		}
	else
		{
		ret_addr = inet_address_copy (*start_addr_ptr);
	
		/* The final address will be within the bounds of the subnet since the	*/
		/* original packet has fallen within the range. Only then can a match	*/
		/* occur and this function be invoked.									*/
		ret_addr.address.ipv4_addr = start_addr_ptr->address.ipv4_addr + offset;
	
		if (inet_address_is_network (ret_addr, smask) || inet_address_is_broadcast (ret_addr, smask))
			{
			inet_address_destroy (ret_addr);
			ret_addr = INETC_ADDRESS_INVALID;
			
			if (LTRACE_NAT_ACTIVE)
				{
				op_prg_odb_print_major ("Cannot perform static translation", 
					"Address corresponds to network/broadcast address",	OPC_NIL);
				}
			}
		}
	
	FRET (ret_addr);
	}

static void
ip_nat_xlate_info_print (IpT_Nat_Xlate_Config* xlate_config_ptr)
	{
	const char*				mode_str;
	char					orig_src_addr [128], xlated_src_addr [128];
	char					orig_dest_addr [128], xlated_dest_addr [128];
	char					addr_str [INETC_ADDR_STR_LEN];
	int						out_intf = -1;
	int						orig_src_port = -1, xlated_src_port = -1, protocol = -1;
	int						orig_dest_port = -1, xlated_dest_port = -1;
	char					orig_src_port_str [10], xlated_src_port_str [10], protocol_str [10], out_intf_str [10];
	char					orig_dest_port_str [10], xlated_dest_port_str [10];
	Boolean					src_present = OPC_FALSE;
	Boolean					dest_present = OPC_FALSE;

	
	
	/** This function prints config information for a single translation.	**/
	FIN (ip_nat_xlate_info_print (xlate_config_ptr));
	
	/********************************************************************/
	/* TRANSLATION MODE/PARAMETERS										*/
	/********************************************************************/
	mode_str = ip_nat_xlation_mode_name_get (xlate_config_ptr->mode);			
	
	/********************************************************************/
	/* ORIGINAL PACKET INFORMATION										*/
	/********************************************************************/	
	
	/********************************/
	/* Source						*/
	/********************************/
	if (xlate_config_ptr->orig_pkt_info_ptr->src_info_ptr != OPC_NIL)
		{		
		if (xlate_config_ptr->orig_pkt_info_ptr->src_info_ptr->type == IpC_Nat_Pkt_Info_Type_Addr)
			{			
			inet_address_print (addr_str, xlate_config_ptr->orig_pkt_info_ptr->src_info_ptr->addr);
			sprintf (orig_src_addr, "%s / %d (S)", addr_str, xlate_config_ptr->orig_pkt_info_ptr->src_info_ptr->smask);
			}
		else
			{
			sprintf (orig_src_addr, "ACL / Route-Map");
			}
		src_present = OPC_TRUE;
		}
	
	/********************************/
	/* Destination					*/
	/********************************/
	if (xlate_config_ptr->orig_pkt_info_ptr->dest_info_ptr != OPC_NIL)
		{
		if (xlate_config_ptr->orig_pkt_info_ptr->dest_info_ptr->type == IpC_Nat_Pkt_Info_Type_Addr)
			{		
			inet_address_print (addr_str, xlate_config_ptr->orig_pkt_info_ptr->dest_info_ptr->addr);
			sprintf (orig_dest_addr, "%s / %d (D)", addr_str, xlate_config_ptr->orig_pkt_info_ptr->dest_info_ptr->smask);
			}
		else
			{
			sprintf (orig_dest_addr, "ACL / Route-Map");
			}
		dest_present = OPC_TRUE;
		}
	/* This is valid in CheckPoint */
	/*
	else
		{
		op_prg_odb_print_major ("Translation has both source and destination information",
			"in Original Packets Information. This is not expected", 
			"Please use ACLs in such cases.", OPC_NIL);
		}
	*/
	
	/********************************/
	/* Protocol/Port				*/
	/********************************/
	protocol = xlate_config_ptr->orig_pkt_info_ptr->protocol;
	orig_src_port = xlate_config_ptr->orig_pkt_info_ptr->src_port;
	orig_dest_port = xlate_config_ptr->orig_pkt_info_ptr->dest_port;
	
	/********************************************************************/
	/* TRANSLATED PACKET INFORMATION									*/
	/********************************************************************/
	
	if (xlate_config_ptr->xlated_pkt_info_ptr == OPC_NIL)
		{
		strcpy (xlated_src_addr, "No NAT / Identity NAT");
		}
	else
		{	
		out_intf= xlate_config_ptr->xlated_pkt_info_ptr->intf_index;
	
		/********************************/
		/* Source						*/
		/********************************/
		if (xlate_config_ptr->xlated_pkt_info_ptr->src_info_ptr != OPC_NIL)
			{			
			if (xlate_config_ptr->xlated_pkt_info_ptr->src_info_ptr->pool_name == OPC_NIL)
				{				
				inet_address_print (addr_str,xlate_config_ptr->xlated_pkt_info_ptr->src_info_ptr->addr);
				sprintf (xlated_src_addr, "%s (S)", addr_str);  
				}
			else
				{
				sprintf (xlated_src_addr, "Pool: %s (S)", xlate_config_ptr->xlated_pkt_info_ptr->src_info_ptr->pool_name);
				}
			src_present = OPC_TRUE;
			}
	
		/********************************/
		/* Destination					*/
		/********************************/	
		if (xlate_config_ptr->xlated_pkt_info_ptr->dest_info_ptr != OPC_NIL)
			{
			if (xlate_config_ptr->xlated_pkt_info_ptr->dest_info_ptr->pool_name == OPC_NIL)
				{
				inet_address_print (addr_str,xlate_config_ptr->xlated_pkt_info_ptr->dest_info_ptr->addr);
				sprintf (xlated_dest_addr, "%s (D)", addr_str);  
				}
			else
				{
				sprintf (xlated_dest_addr, "Pool: %s (D)", xlate_config_ptr->xlated_pkt_info_ptr->dest_info_ptr->pool_name);
				}
			dest_present = OPC_TRUE;
			}
		
		/********************************/
		/* Port							*/
		/********************************/
		xlated_src_port = xlate_config_ptr->xlated_pkt_info_ptr->src_port;
		xlated_dest_port = xlate_config_ptr->xlated_pkt_info_ptr->dest_port;
		}
	
	ip_firewall_port_str_from_num (orig_src_port_str, orig_src_port);
	ip_firewall_port_str_from_num (orig_dest_port_str, orig_dest_port);
	ip_firewall_port_str_from_num (xlated_src_port_str, xlated_src_port);
	ip_firewall_port_str_from_num (xlated_dest_port_str, xlated_dest_port);
	ip_firewall_protocol_str_from_num (protocol_str, protocol);
	ip_firewall_intf_str_from_num (out_intf_str, out_intf);
	
	/* Now print all the information in a table.	*/
	printf ("Translate Name: %s, Mode: %s, Protocol: %s, Intf Index: %s\n\n", 
		xlate_config_ptr->name, mode_str, protocol_str, out_intf_str);
	printf ("\tOriginal Packets \t\t Translated Packets\n");
	printf ("\t---------------- \t\t ------------------\n");
	if (src_present)
		{
		printf ("(S)Address: %s \t\t %s\n", orig_src_addr, xlated_src_addr);
		printf ("(S)Port   : %s \t\t\t\t %s\n\n", orig_src_port_str, xlated_src_port_str);
		}
	if (dest_present)
		{
		printf ("(D)Address: %s \t\t %s\n", orig_dest_addr, xlated_dest_addr);
		printf ("(D)Port   : %s \t\t\t\t %s\n\n", orig_dest_port_str, xlated_dest_port_str);
		}
	
	FOUT;
	}

static void
ip_firewall_port_str_from_num (char* str, int num)
	{
	FIN (ip_firewall_port_str_from_num (str, num));
	
	if (num == IpC_Firewall_Port_Any)
		strcpy (str, "Any");
	else
		sprintf (str, "%d", num);
	
	FOUT;
	}

static void 
ip_firewall_protocol_str_from_num (char* str, int num)
	{
	FIN (ip_firewall_protocol_str_from_num (str, num));
	
	if (num == IpC_Firewall_Protocol_Any)
		strcpy (str, "Any");
	else
		sprintf (str, "%d", num);
	
	FOUT;
	}

static void
ip_firewall_intf_str_from_num (char* str, int num)
	{
	FIN (ip_firewall_intf_str_from_num (str, num));
	
	if (num == IpC_Nat_Intf_Index_All)
		strcpy (str, "All");
	else if (num == IPC_INTF_INDEX_INVALID)
		strcpy (str, "Unknown");
	else 
		sprintf (str, "%d", num);
	
	FOUT;
	}

void ip_nat_xlate_element_print (IpT_Nat_Xlate_Element* xlate_ptr)
	{
	char	orig_addr [INETC_ADDR_STR_LEN], xlated_addr [INETC_ADDR_STR_LEN], secondary_addr [INETC_ADDR_STR_LEN];
	char	orig_port [10], xlated_port [10], secondary_port [10];	
	
	FIN (ip_nat_xlate_element_print (xlate_ptr));
	
	inet_address_print (orig_addr, xlate_ptr->orig_addr);
	inet_address_print (xlated_addr, xlate_ptr->xlated_addr);
	inet_address_print (secondary_addr, xlate_ptr->secondary_addr);
	ip_firewall_port_str_from_num (orig_port, xlate_ptr->orig_port);
	ip_firewall_port_str_from_num (xlated_port, xlate_ptr->xlated_port);
	ip_firewall_port_str_from_num (secondary_port, xlate_ptr->secondary_port);
	
	printf ("\n");
	printf ("\t Original \t Translated \t Secondary\n");
	printf ("\t -------- \t ---------- \t ---------\n");
	printf ("Addr: %s \t %s \t %s\n", orig_addr, xlated_addr, secondary_addr);	
	printf ("Port: %s \t\t %s \t\t %s\n\n", orig_port, xlated_port, secondary_port); 
	printf ("Expiry Time: %f\n\n", *xlate_ptr->expiry_time_ptr);
	
	FOUT;
	}

void
ip_nat_xlate_config_print (IpT_Rte_Module_Data*	iprmd_ptr)
	{
	int						num_intf, intf_index;
	IpT_Nat_Intf_Info*		intf_info_ptr;
	List*					intf_info_lptr;
	int						num_xlates, xlate_index;
	IpT_Nat_Xlate_Config*	xlate_config_ptr;
	IpT_Nat_Info*			nat_info_ptr;
	IpT_Nat_Xlate_Element*	xlate_ptr;
	
	/** This function prints out a table listing all configs on all interfaces.	**/
	FIN (ip_nat_xlate_config_print (nat_info_ptr, iprmd_ptr));
	
	op_prg_odb_print_major ("NETWORK ADDRESS TRANSLATION (NAT) CONFIGURATION", OPC_NIL);
	
	nat_info_ptr = iprmd_ptr->nat_info_ptr;
	
	intf_info_lptr = prg_string_hash_table_values_get (nat_info_ptr->intf_info_htable_ptr);
	
	num_intf = op_prg_list_size  (intf_info_lptr);
	
	for (intf_index = 0; intf_index < num_intf; intf_index++)
		{
		intf_info_ptr = (IpT_Nat_Intf_Info *) op_prg_list_remove (intf_info_lptr, OPC_LISTPOS_HEAD);
		
		printf ("\n\n\n*****************************************************************\n");
		printf ("\t\tINTERFACE: %s\n", intf_info_ptr->name);
		printf ("*****************************************************************\n\n");
		
		printf ("=================================================================\n");
		printf ("1. CONFIGURED TRANSLATIONS\n");
		printf ("=================================================================\n");
				
		num_xlates = op_prg_list_size (intf_info_ptr->xlations_lptr_array [IpC_Nat_Hdr_Fd_Src]);
		
		if (num_xlates > 0)
			{			
			printf ("1.1 Source Translations\n");
			printf ("-----------------------------------------------------------------\n");
			
			for (xlate_index = 0; xlate_index < num_xlates; xlate_index++)
				{
				xlate_config_ptr = (IpT_Nat_Xlate_Config *) op_prg_list_access (intf_info_ptr->xlations_lptr_array [IpC_Nat_Hdr_Fd_Src],
					xlate_index);		
				ip_nat_xlate_info_print (xlate_config_ptr);
				}

			printf ("-----------------------------------------------------------------\n");
			}

		num_xlates = op_prg_list_size (intf_info_ptr->xlations_lptr_array [IpC_Nat_Hdr_Fd_Dest]);
		
		if (num_xlates > 0)
			{
			printf ("1.2 Destination Translations\n");
			printf ("-----------------------------------------------------------------\n");
					

			for (xlate_index = 0; xlate_index < num_xlates; xlate_index++)
				{
				xlate_config_ptr = (IpT_Nat_Xlate_Config *) op_prg_list_access (intf_info_ptr->xlations_lptr_array [IpC_Nat_Hdr_Fd_Dest],
					xlate_index);
			
				ip_nat_xlate_info_print (xlate_config_ptr);
				}
				
			printf ("-----------------------------------------------------------------\n");
			}

		num_xlates = op_prg_list_size (intf_info_ptr->xlate_database_lptr_array [IpC_Nat_Hdr_Fd_Src]);
		
		printf ("=================================================================\n");
		printf ("2. ACTIVE TRANSLATE DATABASE\n");
		printf ("=================================================================\n");
				
		
		if (num_xlates > 0)
			{
			printf ("2.1 Source Translations\n");
			printf ("-----------------------------------------------------------------\n");
		
			for (xlate_index = 0; xlate_index < num_xlates; xlate_index++)
				{
				xlate_ptr = (IpT_Nat_Xlate_Element *) op_prg_list_access (intf_info_ptr->xlate_database_lptr_array [IpC_Nat_Hdr_Fd_Src],
					xlate_index);
				ip_nat_xlate_element_print (xlate_ptr);
				}
		
			printf ("-----------------------------------------------------------------\n");
			}
		
		num_xlates = op_prg_list_size (intf_info_ptr->xlate_database_lptr_array [IpC_Nat_Hdr_Fd_Dest]);
		
		if (num_xlates > 0)
			{			
			printf ("2.2 Destination Translations\n");
			printf ("-----------------------------------------------------------------\n");
							
			for (xlate_index = 0; xlate_index < num_xlates; xlate_index++)
				{
				xlate_ptr = (IpT_Nat_Xlate_Element *) op_prg_list_access (intf_info_ptr->xlate_database_lptr_array [IpC_Nat_Hdr_Fd_Dest],
					xlate_index);
				ip_nat_xlate_element_print (xlate_ptr);
				}
			printf ("-----------------------------------------------------------------\n");
			}
		}
		
	op_prg_mem_free (intf_info_lptr);
	
	printf ("\n\n\n=================================================================\n");
	printf ("\t\tGLOBAL TRANSLATIONS\n");
	printf ("=================================================================\n");
		
	num_xlates = op_prg_list_size (nat_info_ptr->inside_dest_static_xlations_lptr);
	
	if (num_xlates > 0)
		{
		printf ("-----------------------------------------------------------------\n");
		printf ("3.1 Inside Static Destination Translations\n");
		printf ("-----------------------------------------------------------------\n");
			
		for (xlate_index = 0; xlate_index < num_xlates; xlate_index++)
			{
			xlate_config_ptr = (IpT_Nat_Xlate_Config *) op_prg_list_access (nat_info_ptr->inside_dest_static_xlations_lptr, xlate_index);
		
			ip_nat_xlate_info_print (xlate_config_ptr);
			}
	
		printf ("\t\t -----------------------------------------------------------------\n");
		}
		
	num_xlates = op_prg_list_size (nat_info_ptr->outside_dest_static_xlations_lptr);
	
	if (num_xlates > 0)
		{
		printf ("3.2 Outside Static Source Translations\n");
		printf ("-----------------------------------------------------------------\n");
			

		for (xlate_index = 0; xlate_index < num_xlates; xlate_index++)
			{
			xlate_config_ptr = (IpT_Nat_Xlate_Config *) op_prg_list_access (nat_info_ptr->outside_dest_static_xlations_lptr, xlate_index);
			
			ip_nat_xlate_info_print (xlate_config_ptr);
			}

		printf ("-----------------------------------------------------------------\n");				
		}
	
	/* PIX nodes do NOT have the global xlate lists.	*/
	if (nat_info_ptr->inside_xlate_database_lptr_array != OPC_NIL)
		{		
		num_xlates = op_prg_list_size (nat_info_ptr->inside_xlate_database_lptr_array [IpC_Nat_Hdr_Fd_Src]);
	
		if (num_xlates > 0)
			{
			printf ("3.3 Inside Source Active Translations\n");
			printf ("-----------------------------------------------------------------\n");
			
			for (xlate_index = 0; xlate_index < num_xlates; xlate_index++)
				{
				xlate_ptr = (IpT_Nat_Xlate_Element *) op_prg_list_access (nat_info_ptr->inside_xlate_database_lptr_array [IpC_Nat_Hdr_Fd_Src], 
					xlate_index);
			
				ip_nat_xlate_element_print (xlate_ptr);
				}

			printf ("-----------------------------------------------------------------\n");				
			}
	

		num_xlates = op_prg_list_size (nat_info_ptr->inside_xlate_database_lptr_array [IpC_Nat_Hdr_Fd_Dest]);
	
		if (num_xlates > 0)
			{
			printf ("3.4 Inside Dest Active Translations\n");
			printf ("-----------------------------------------------------------------\n");
			
			for (xlate_index = 0; xlate_index < num_xlates; xlate_index++)
				{
				xlate_ptr = (IpT_Nat_Xlate_Element *) op_prg_list_access (nat_info_ptr->inside_xlate_database_lptr_array [IpC_Nat_Hdr_Fd_Dest], 
					xlate_index);
			
				ip_nat_xlate_element_print (xlate_ptr);
				}

			printf ("-----------------------------------------------------------------\n");				
			}
		}
	
	/* PIX nodes do NOT have the global xlate lists.	*/
	if (nat_info_ptr->outside_xlate_database_lptr_array != OPC_NIL)
		{		
		num_xlates = op_prg_list_size (nat_info_ptr->outside_xlate_database_lptr_array [IpC_Nat_Hdr_Fd_Src]);
	
		if (num_xlates > 0)
			{
			printf ("3.5 Outside Source Active Translations\n");
			printf ("-----------------------------------------------------------------\n");
			
			for (xlate_index = 0; xlate_index < num_xlates; xlate_index++)
				{
				xlate_ptr = (IpT_Nat_Xlate_Element *) op_prg_list_access (nat_info_ptr->outside_xlate_database_lptr_array [IpC_Nat_Hdr_Fd_Src], 
					xlate_index);
			
				ip_nat_xlate_element_print (xlate_ptr);
				}

			printf ("-----------------------------------------------------------------\n");				
			}
		
		num_xlates = op_prg_list_size (nat_info_ptr->outside_xlate_database_lptr_array [IpC_Nat_Hdr_Fd_Dest]);
	
		if (num_xlates > 0)
			{
			printf ("3.6 Outside Dest Active Translations\n");
			printf ("-----------------------------------------------------------------\n");
			
			for (xlate_index = 0; xlate_index < num_xlates; xlate_index++)
				{
				xlate_ptr = (IpT_Nat_Xlate_Element *) op_prg_list_access (nat_info_ptr->outside_xlate_database_lptr_array [IpC_Nat_Hdr_Fd_Dest], 
					xlate_index);
			
				ip_nat_xlate_element_print (xlate_ptr);
				}

			printf ("-----------------------------------------------------------------\n");				
			}
		}

	FOUT;
	}
	
static const char*
ip_nat_xlation_mode_name_get (IpT_Nat_Xlation_Mode mode)		 
	{
	const char*	mode_str;
	
	FIN (ip_nat_xlation_mode_name_get (mode));
	
	switch (mode)
		{
		case IpC_Nat_Xlation_Static:
			mode_str = "Static";
			break;
		
		case IpC_Nat_Xlation_Dynamic:
			mode_str = "Dynamic";
			break;
		
		case IpC_Nat_Xlation_No_Nat:
			mode_str = "No NAT";
			break;
		
		default:
			mode_str = "Invalid";
		}
	
	FRET (mode_str);
	}
	

static Objid
ip_pix_parameters_objid_get (IpT_Rte_Module_Data* iprmd_ptr)
	{
	Objid 		pix_config_objid = OPC_OBJID_INVALID;
	
	/** This function gets the objid of the PIX Parameters attribute.	**/
	FIN (ip_pix_parameters_objid_get (iprmd_ptr));
	
	if (op_ima_obj_attr_exists (iprmd_ptr->node_id, "Firewall Parameters"))
		{
		op_ima_obj_attr_get (iprmd_ptr->node_id, "Firewall Parameters", &pix_config_objid);
	
		/* There will be only one row due to row-count restrictions.	*/
		pix_config_objid = op_topo_child (pix_config_objid, OPC_OBJTYPE_GENERIC, 0);
		}

	FRET (pix_config_objid);
	}
		 

void
ip_pix_init (IpT_Rte_Module_Data* iprmd_ptr)
	{
	Objid								pix_config_objid; 
	Objid								conn_config_objid, conn_config_row_objid, outbound_config_objid;
	Objid								pkt_filters_config_objid;
	Boolean								status;
	PrgT_String_Hash_Table*				intf_alias_htable_ptr;
	PrgT_String_Hash_Table*				outbound_filter_htable_ptr;
	IpT_Pix_Info*						pix_info_ptr;
	Objid								intf_info_objid;
	IpT_Intf_Name_Objid_Table_Handle	intf_name_lookup_table;
	
	/** This function reads in the PIX specific attributes on this node.	**/
	FIN (ip_pix_init (iprmd_ptr));
	
	iprmd_ptr->pix_info_ptr = OPC_NIL;
	
	/* PIX configuration will always have one row due to row-count restrictions.	*/
	pix_config_objid = ip_pix_parameters_objid_get (iprmd_ptr);
	
	if (pix_config_objid == OPC_OBJID_INVALID)
		{
		FOUT;
		}
	
	intf_name_lookup_table = ip_rte_proto_intf_attr_objid_table_build (pix_config_objid);

	/* If the status is set to disabled, then the configuration must be ignored.	*/
	op_ima_obj_attr_get (pix_config_objid, "Status", &status);
	if (status == OPC_BOOLINT_DISABLED)
		{
		FOUT;
		}
	
	intf_alias_htable_ptr = ip_pix_intf_alias_mapping_build (iprmd_ptr, intf_name_lookup_table);
	
	/* If there are no interfaces in the Interface Information, then there is no PIX on this node.	*/
	if (intf_alias_htable_ptr == OPC_NIL)
		{
		FOUT;
		}
	
	/* Allocate memory for the PIX information.	*/
	pix_info_ptr = (IpT_Pix_Info *) prg_cmo_alloc (pix_cmo_handle, sizeof (IpT_Pix_Info));
	iprmd_ptr->pix_info_ptr = pix_info_ptr;
	pix_info_ptr->intf_alias_htable_ptr = intf_alias_htable_ptr;

	/********************************************/
	/* Read the device level Packet Filters		*/
	/********************************************/ 
	/*PENDING: Do this only for CheckPoint Firewall */
	op_ima_obj_attr_get (pix_config_objid, "Packet Filters", &pkt_filters_config_objid);

	/* Call the function that will parse the Packet Filters list */
	ip_firewall_packet_filters_config_read (pkt_filters_config_objid, pix_info_ptr, iprmd_ptr);

	if (LTRACE_PIX_CONFIG_ACTIVE)
		/* print packet filter info */;
	
	
	/********************************************/
	/* Read the outbound filter definitions.	*/
	/********************************************/	
	op_ima_obj_attr_get (pix_config_objid, "Connection Configuration", &conn_config_objid);
	
	/* Connection configuration will have exactly one row due to row-count restrictions.	*/
	conn_config_row_objid = op_topo_child (conn_config_objid, OPC_OBJTYPE_GENERIC, 0);
	
	/* Get the attribute for outbound list definitions.	*/
	op_ima_obj_attr_get (conn_config_row_objid, "Outbound Configuration", &outbound_config_objid);
	
	/* Call the function that will parse the outbound list information.	*/
	outbound_filter_htable_ptr = ip_pix_outbound_config_read (outbound_config_objid, iprmd_ptr);	
	
	if (LTRACE_PIX_CONFIG_ACTIVE)
		ip_pix_outbound_config_print (outbound_filter_htable_ptr);
	
	/* ACL definitions are read in another function, which is invoked	*/
	/* directly by ip_dispatch. The ACL table must be ready by the timr	*/
 	/* The Routing Parameters -> Interface Information is parsed.		*/
		
	/********************************************/
	/* Read the interface information			*/
	/********************************************/
	op_ima_obj_attr_get (pix_config_objid, "Interface Information", &intf_info_objid);
	pix_info_ptr->intf_info_array = ip_pix_intf_info_read (iprmd_ptr, outbound_filter_htable_ptr, intf_name_lookup_table);

	/* We no longer need the lookup table.	*/
	ip_rte_proto_intf_attr_objid_table_destroy (intf_name_lookup_table);
	
	FOUT;
	}

static void
ip_pix_outbound_config_print (PrgT_String_Hash_Table* outbound_filter_htable_ptr)
	{
	List*							keys_lptr;
	IpT_Pix_Outbound_Filter_Info*	filter_info_ptr;
	IpT_Pix_Outbound_Entry			*entry_ptr, *except_entry_ptr;
	int								num_filters, filter_index;	
	int								entry_index, except_entry_index;
	char*							key;
	char							addr_range_str [64];
	
	/** This function displays the outbound filters.	**/
	FIN (ip_pix_outbound_config_print (outbound_filter_htable_ptr));

	op_prg_odb_print_major ("Outbound List Configuration", OPC_NIL);
	
	keys_lptr = prg_string_hash_table_keys_get (outbound_filter_htable_ptr);
	
	num_filters = op_prg_list_size (keys_lptr);
	
	for (filter_index = 0; filter_index < num_filters; filter_index++)
		{
		key = (char *) op_prg_list_remove (keys_lptr, OPC_LISTPOS_HEAD);
		filter_info_ptr = (IpT_Pix_Outbound_Filter_Info *) prg_string_hash_table_item_get (outbound_filter_htable_ptr, key);
		
		printf ("\nList ID: %s (Reverse Hex)", key);
		
		for (entry_index = 0; entry_index < filter_info_ptr->entry_array_size; entry_index++)
			{
			entry_ptr = filter_info_ptr->entry_array [entry_index];
			
			if (entry_ptr->action == IpC_Pix_Outbound_Action_Permit)
				printf ("\nPermit\t");
			else
				printf ("\nDeny\t");
			
			printf ("%-20s\t", inet_address_range_print (addr_range_str, &(entry_ptr->addr_range)));
			
			printf ("%d\t%d %d\n", entry_ptr->protocol, entry_ptr->min_port, entry_ptr->max_port);
			
			for (except_entry_index = 0; except_entry_index < entry_ptr->except_array_size; except_entry_index++)
				{
				except_entry_ptr = entry_ptr->except_array [except_entry_index];
				
				if (except_entry_ptr->action != IpC_Pix_Outbound_Action_Except)
					op_sim_end ("ip_firewall.ex.c",
						"Error in ip_pix_outbound_config_print",
						"Invalid except statement in list", key) ;
			
				printf ("Except\t");
				
				printf ("%-20s\t", inet_address_range_print (addr_range_str, &(except_entry_ptr->addr_range)));
				
				printf ("%d\t%d %d\n", except_entry_ptr->protocol, except_entry_ptr->min_port, except_entry_ptr->max_port);
				}
			}
		op_prg_mem_free (key);
		}
	op_prg_mem_free (keys_lptr);
	
	FOUT;
	}

static void
ip_firewall_packet_filters_config_read (Objid pkt_filters_config_objid, IpT_Pix_Info *pix_info_ptr, IpT_Rte_Module_Data* iprmd_ptr)
	{
	int								num_filters, list_index, apply_direction;
	Objid							filter_row_objid;
	char							filter_name[256];
	IpT_Acl_List*					filter;


	/* This function parses "Firewall Parameters.Packet Filters" configuration */
	FIN (ip_firewall_packet_filters_config_read (pkt_filters_config_objid, pix_info_ptr));

	pix_info_ptr->filter_in_lptr = OPC_NIL;
	pix_info_ptr->filter_out_lptr = OPC_NIL;

	num_filters = op_topo_child_count (pkt_filters_config_objid, OPC_OBJTYPE_GENERIC);

	if (num_filters == 0)
		{
		FOUT;
		}

	for (list_index = 0; list_index < num_filters; list_index++)
		{
		filter_row_objid = op_topo_child (pkt_filters_config_objid, OPC_OBJTYPE_GENERIC, list_index);

		/* Get the Firewall Packet filter name */
		op_ima_obj_attr_get (filter_row_objid, "Name", filter_name);

		/* Check if the Firewall Packet filter is configured */
		filter = Inet_Acl_Filter_Get (iprmd_ptr, filter_name, IPC_ACL_TYPE_PIX_EXT);

		if(!filter)
			continue;
		
		op_ima_obj_attr_get (filter_row_objid, "Apply", &apply_direction);
		/* Apply InBound */
		if ((apply_direction == 0) || (apply_direction == 2))
			{
			if(!pix_info_ptr->filter_in_lptr)
				pix_info_ptr->filter_in_lptr = op_prg_list_create ();
			
			op_prg_list_insert (pix_info_ptr->filter_in_lptr, filter, PRGC_LISTPOS_TAIL);
			}
		if ((apply_direction == 1) || (apply_direction == 2))
			{
			if(!pix_info_ptr->filter_out_lptr)
				pix_info_ptr->filter_out_lptr = op_prg_list_create ();
			
			op_prg_list_insert (pix_info_ptr->filter_out_lptr, filter, PRGC_LISTPOS_TAIL);
			} 				
		}
	FOUT;
	}
	

static PrgT_String_Hash_Table*
ip_pix_outbound_config_read (Objid outbound_config_objid, IpT_Rte_Module_Data* PRG_ARG_UNUSED (iprmd_ptr))
	{
	int								num_lists, list_index, num_entries, entry_index;
	int								last_permit_deny_entry_index;
	PrgT_String_Hash_Table*			outbound_filter_htable_ptr;
	Objid							outbound_config_row_objid, list_config_objid, entry_config_objid;
	List							permit_deny_list;
	IpT_Pix_Outbound_Filter_Info*	filter_info_ptr;
	IpT_Pix_Outbound_Entry*			entry_ptr;
	List							except_list;
	char							attr_str [64];
	char							hash_key [64];
	IpT_Address						ipv4_smask;
	InetT_Address					addr;
	InetT_Subnet_Mask				smask;
	void*							dummy_ptr;
	OpT_Int32						action;
	
	/** This function parses the outbound list definitions.	**/
	FIN (ip_pix_outbound_config_read (outbound_config_objid, iprmd_ptr));

	num_lists = op_topo_child_count (outbound_config_objid, OPC_OBJTYPE_GENERIC);
	
	if (num_lists == 0)
		{
		FRET (OPC_NIL);
		}
	
	outbound_filter_htable_ptr = prg_string_hash_table_create (16, 8);
	
	for (list_index = 0; list_index < num_lists; list_index++)
		{
		outbound_config_row_objid = op_topo_child (outbound_config_objid, OPC_OBJTYPE_GENERIC, list_index);
		op_ima_obj_attr_get (outbound_config_row_objid, "Configuration", &list_config_objid);
		
		/* Make sure there are some entries in the list configuration.	*/
		num_entries = op_topo_child_count (list_config_objid, OPC_OBJTYPE_GENERIC);
		if (num_entries == 0)
			continue;

		filter_info_ptr = (IpT_Pix_Outbound_Filter_Info *) prg_cmo_alloc (pix_cmo_handle, sizeof (IpT_Pix_Outbound_Filter_Info));
		op_ima_obj_attr_get_int32 (outbound_config_row_objid, "List ID", &(filter_info_ptr->id));
		
		/* We will use a temporary list to read and sort the information. At the end of	*/
		/* parsing, we will transfer the list into an array.							*/
		op_prg_list_init (&permit_deny_list);
		op_prg_list_init (&except_list);
		
		/* Each contiguous set of except statements is valid for all permit/deny statements	*/
		/* that are entered before the except command(s). We will use a marker to identify	*/
		/* the last permit/deny command from where the except pointers need to be updated,	*/
		/* during a forward pass.															*/
		last_permit_deny_entry_index = 0;
		
		/* Go through each entry and build the array.	*/
		for (entry_index = 0; entry_index < num_entries; entry_index++)
			{			
			/****************************/
			/* Read Entry Information	*/
			/****************************/
			
			entry_ptr = (IpT_Pix_Outbound_Entry *) prg_cmo_alloc (pix_cmo_handle, sizeof (IpT_Pix_Outbound_Entry));
			
			entry_config_objid = op_topo_child (list_config_objid, OPC_OBJTYPE_GENERIC, entry_index);
			
			/* Action.	*/
			op_ima_obj_attr_get_int32 (entry_config_objid, "Permit/Deny/Except", &action);
			entry_ptr->action = (IpT_Pix_Outbound_Action) action;
			
			/* Address	*/
			op_ima_obj_attr_get_str (entry_config_objid, "IP Address", sizeof (attr_str), attr_str);			
			addr = inet_address_create (attr_str, InetC_Addr_Family_v4);
			if (inet_address_equal (addr, INETC_ADDRESS_INVALID))
				{
				/* Entry_ptr contains an InetT_Address, but that value has not been set yet.	*/
				/* So nothing else needs to be freed.											*/		
				op_prg_mem_free (entry_ptr);
				continue;
				}
			/* If the address is all zeroes, then the mask is set to zero (all pass).	*/
			if (inet_address_equal (addr, InetI_Default_v4_Addr))
				{
				smask = inet_smask_from_length_create (0);
				}
			else
				{
				/* The assumption is that this is a v4 subnet mask notation.	*/
				op_ima_obj_attr_get_str (entry_config_objid, "Mask", sizeof (attr_str), attr_str);

				/* If a mask is not configured, we look for an exact match.	*/
				if (strcmp (attr_str, "Not Configured") == 0)
					ipv4_smask = IpI_Broadcast_Addr;
				else			
					ipv4_smask = ip_address_create (attr_str);			
			
				smask = inet_smask_from_ipv4_smask_create (ipv4_smask);
				}
			
			entry_ptr->addr_range = inet_address_range_create (addr, smask);
			
			/* Port Information.	*/
			op_ima_obj_attr_get_str (entry_config_objid, "Port Number/Range", sizeof (attr_str), attr_str);			
			ip_firewall_port_range_parse (attr_str, &(entry_ptr->min_port), &(entry_ptr->max_port));
			
			/* Protocol	*/
			op_ima_obj_attr_get_str (entry_config_objid, "Protocol", sizeof (attr_str), attr_str);
			entry_ptr->protocol = ip_firewall_protocol_parse (attr_str);
			
			/****************************/
			/* Process Except statement	*/
			/****************************/
			
			/* If this is a permit/deny statement, then add it to the list of entries.	*/
			if (entry_ptr->action != IpC_Pix_Outbound_Action_Except)
				{
				/* This permit may have terminated a sequence of except statements.	*/
				/* We need to update the previous permit/deny commands with 		*/
				/* pointers to their corresponding set of except commands. 			*/
				/* The calling function handles empty lists.						*/
				ip_pix_except_info_update (&permit_deny_list, &except_list, &last_permit_deny_entry_index);
										
				/* Add the new entry to the permit/deny list.	*/
				op_prg_list_insert (&permit_deny_list, entry_ptr, OPC_LISTPOS_TAIL);
				}
			else
				{
				/* This is an except statement.	Add it to the temporary list of except statements.	*/
				op_prg_list_insert (&except_list, entry_ptr, OPC_LISTPOS_TAIL);
				}			
			} /* End For all entries in the outbound list.	*/
		
		/* If the last entry in the table is an except, then the preceding permit/deny	*/
		/* statements must be updated so that they point to this statement.				*/
		ip_pix_except_info_update (&permit_deny_list, &except_list, &last_permit_deny_entry_index);
		
		/* Convert the outbound entry list into an array.	*/
		ip_pix_outbound_entry_list_to_array_convert (&permit_deny_list, filter_info_ptr);
		
		/* Make a hash key out of the the list ID.	*/
		oms_string_hash_key_from_int32 (hash_key, filter_info_ptr->id);
		
		/* Add the list information to the hash table.	*/
		prg_string_hash_table_item_insert (outbound_filter_htable_ptr, hash_key, filter_info_ptr, &dummy_ptr);
		
		} /* End for all lists in the outbound configuration.	*/
		
	FRET (outbound_filter_htable_ptr);
	}
	
static void	
ip_pix_except_info_update (List* permit_deny_entry_lptr, List* except_lptr, int* last_permit_deny_entry_index_ptr)
	{
	int							except_array_size, except_index;
	IpT_Pix_Outbound_Entry**	except_array;
	int							num_permit_deny_entries;
	IpT_Pix_Outbound_Entry*		entry_ptr;
	
	/** This function applies a list of except statements to a contiguous set of permit/deny statements.	**/	
	FIN (ip_pix_except_info_update (permit_deny_entry_lptr, except_lptr, last_permit_deny_entry_index_ptr));
	
	/* If the except list is empty, then we need not do anything.	*/
	if (op_prg_list_size (except_lptr) == 0)
		{
		FOUT;
		}
	
	num_permit_deny_entries = op_prg_list_size (permit_deny_entry_lptr);
	except_array_size = op_prg_list_size (except_lptr);	

	/* If the permit/deny list is empty, then we have encountered invalid except statements.	*/
	if (num_permit_deny_entries == 0)
		{
		/* Destroy the elements in the list.	*/
		for (except_index = 0; except_index < except_array_size; except_index++)
			{
			entry_ptr = (IpT_Pix_Outbound_Entry *) op_prg_list_remove (except_lptr, OPC_LISTPOS_HEAD);
			ip_pix_outbound_entry_destroy (entry_ptr);
			}
		}
	else
		{	
		/* Sort the elements of the except list on the basis of best-match criteria.	*/
		op_prg_list_sort (except_lptr, ip_pix_outbound_entry_compare);
	
		/* Move the elements from the list into an array.	*/
		except_array = (IpT_Pix_Outbound_Entry **) prg_cmo_alloc (pix_cmo_handle, except_array_size * sizeof (IpT_Pix_Outbound_Entry *));	
		for (except_index = 0; except_index < except_array_size; except_index++)
			except_array [except_index] = (IpT_Pix_Outbound_Entry *) op_prg_list_remove (except_lptr, OPC_LISTPOS_HEAD);
	
		/* Loop through the permit/deny list between the correct indices and point them to	*/
		/* the except statements that will qualify them.									*/

		while (*last_permit_deny_entry_index_ptr < num_permit_deny_entries)
			{
			entry_ptr = (IpT_Pix_Outbound_Entry *) op_prg_list_access (permit_deny_entry_lptr, *last_permit_deny_entry_index_ptr);
			entry_ptr->except_array = except_array;
			entry_ptr->except_array_size = except_array_size;
			(*last_permit_deny_entry_index_ptr)++;
			}
		}
	
	/* Initialize the except list for reuse.	*/
	op_prg_list_init (except_lptr);
	
	FOUT;
	}
	

static void
ip_pix_outbound_entry_list_to_array_convert (List* permit_deny_lptr, IpT_Pix_Outbound_Filter_Info* filter_info_ptr)
	{
	int				 			num_entries, entry_index;
	
	/** This function moves the permit/deny definitions of an outbound filter	**/
	/** into an array for memory savings.										**/
	FIN (ip_pix_outbound_entry_list_to_array_convert (permit_deny_lptr, list_info_ptr));
	
	num_entries = op_prg_list_size (permit_deny_lptr);
	
	filter_info_ptr->entry_array_size = num_entries;
	
	if (num_entries == 0)
		{
		filter_info_ptr->entry_array = OPC_NIL;
		FOUT;
		}
	
	/* Sort the list in the order of best-match criteria.	*/
	op_prg_list_sort (permit_deny_lptr, ip_pix_outbound_entry_compare);
	
	filter_info_ptr->entry_array = (IpT_Pix_Outbound_Entry **) prg_cmo_alloc (pix_cmo_handle, 
												num_entries * sizeof (IpT_Pix_Outbound_Entry *));
	
	for (entry_index = 0; entry_index < num_entries; entry_index++)		
		filter_info_ptr->entry_array [entry_index] = (IpT_Pix_Outbound_Entry *) op_prg_list_remove (permit_deny_lptr, OPC_LISTPOS_HEAD);
	
	FOUT;
	}

int
ip_pix_outbound_entry_compare (const void* aptr, const void* bptr)
	{
	IpT_Pix_Outbound_Entry	*a_entry_ptr, *b_entry_ptr;
	int						retval = 0;
	int						a_port_range, b_port_range;
	int						a_mask_len, b_mask_len;
	
	/** This is a callback used by the op_prg_list package to sort	**/
	/** a list of outbound entries. We sort it in the order of best	**/
	/** match. This is defined as the longest prefix match of the	**/
	/** address field. If the prefixes are same, then the one with	**/
	/** a smaller port range is considered better.					**/
	FIN (ip_pix_outbound_entry_compare (aptr, bptr));
	
	a_entry_ptr = (IpT_Pix_Outbound_Entry *) aptr;
	b_entry_ptr = (IpT_Pix_Outbound_Entry *) bptr;
	a_mask_len = inet_address_range_mask_len_get (&(a_entry_ptr->addr_range));	
	b_mask_len = inet_address_range_mask_len_get (&(b_entry_ptr->addr_range));	
	
	/* If the subnet mask length of a is higher, it must be closer to	*/
	/* the head of the list (longer prefix).							*/
	if (a_mask_len > b_mask_len)
		retval = 1;
	
	/* If the subnet mask length of b is higher, it must be closer to	*/
	/* the head of the list (longer prefix).							*/
	else if (b_mask_len > a_mask_len)
			retval = -1;
		
	else
		{
		/* If both masks are of same length, then we look at the port range.	*/
		/* We assume that the max port is set to the same value as min port		*/
		/* if a single port value is specified.									*/	
		a_port_range = a_entry_ptr->max_port - a_entry_ptr->min_port;
		b_port_range = b_entry_ptr->max_port - b_entry_ptr->min_port;		
		
		/* If a has a smaller range, it is a better match.	*/
		if (a_port_range < b_port_range)
			retval = 1;
			
		/* If b has a smaller range, it is a better match.	*/
		else if (b_port_range > a_port_range)
			retval = -1;
		}
	
	/* The default value of retval is zero (both are equal).	*/
	FRET (retval);
	}
	

static void
ip_pix_outbound_entry_destroy (IpT_Pix_Outbound_Entry *entry_ptr)
	{
	/** Destroy object and dynamic memory OWNED by the object.	**/
	FIN (ip_pix_outbound_entry_destroy (entry_ptr));
	
	inet_address_range_destroy (&(entry_ptr->addr_range));
	
	/* The except array that may be contained in this object is shared	*/
	/* by multiple permit/deny entries. Also, this information is		*/
	/* expected to persist throughout the simulation. The only place	*/
	/* this function is called is when user misconfiguration causes us	*/
	/* to abort reading one outbound filter entry.						*/
	
	/* No other dynamic memory is present.	*/
	op_prg_mem_free (entry_ptr);
	
	FOUT;
	}

static IpT_Pix_Intf_Info**
ip_pix_intf_info_read (IpT_Rte_Module_Data* iprmd_ptr, PrgT_String_Hash_Table* outbound_filter_htable_ptr,
	IpT_Intf_Name_Objid_Table_Handle intf_name_lookup_table)
	{
	int							num_intf, intf_index;
	Objid						intf_info_objid;
	IpT_Pix_Intf_Info**			intf_info_array;
	IpT_Interface_Info*			ip_iface_info_ptr;
	int							security = IPC_PIX_SECURITY_LEVEL_MAX;
	
	/** Parse attributes for all interfaces and subinterfaces.	**/
	FIN (ip_pix_intf_info_read (iprmd_ptr, outbound_filter_htable_ptr, intf_name_lookup_table));
	
	num_intf = ip_rte_num_interfaces_get (iprmd_ptr);
	
	intf_info_array = (IpT_Pix_Intf_Info **) prg_cmo_alloc (pix_cmo_handle, num_intf * sizeof (IpT_Pix_Intf_Info *));
	
	for (intf_index = 0; intf_index < num_intf; intf_index++)		
		{
		ip_iface_info_ptr = ip_rte_intf_tbl_access (iprmd_ptr, intf_index);
		
		intf_info_objid = ip_rte_proto_intf_attr_objid_table_lookup (intf_name_lookup_table, ip_iface_info_ptr);

		if (intf_info_objid != OPC_OBJID_INVALID)
			{
			intf_info_array [intf_index] = ip_pix_per_intf_config_read (intf_info_objid,  outbound_filter_htable_ptr, iprmd_ptr);		

			if (IP_PIX_IS_ENABLED (iprmd_ptr))
				{
				/* If the interface is a sub-interface, the security level may be set to same as parent.	*/
				if (intf_info_array [intf_index]->security_level == (OpT_uInt8) IPC_PIX_SECURITY_LEVEL_SAME_AS_PARENT)
					{
					/* Get the security level of the corresponding physical interface. We can safely assume	*/
					/* that the physical interface information has been parsed since we are going in the	*/
					/* same order as the IP interface table.												*/
					intf_info_array [intf_index]->security_level = 
						intf_info_array [ip_rte_phys_intf_index_from_subintf_index_get (iprmd_ptr, intf_index)]->security_level;
					}
				
				/* If this is the lowest security level seen so far, cache the value of the interface	*/
				/* index. This will be used by NAT as a quick check to determine if a packet is inbound	*/
				/* or outbound.																			*/	
				if (intf_info_array [intf_index]->security_level < security)
					{
					security = intf_info_array [intf_index]->security_level;
					iprmd_ptr->pix_info_ptr->outside_intf_index = intf_index;
					}
				}
			}
		else
			intf_info_array [intf_index] = OPC_NIL;
			
		}
	
	FRET (intf_info_array);
	}

static IpT_Pix_Intf_Info*
ip_pix_per_intf_config_read (Objid intf_info_objid, PrgT_String_Hash_Table* outbound_filter_htable_ptr, IpT_Rte_Module_Data *iprmd_ptr)
	{
	IpT_Pix_Intf_Info*					intf_info_ptr;
	int									num_filters, filter_index, num_inside_nets, net_index;		
	List								outgoing_src_list, outgoing_dest_list;
	Objid								filter_objid, filter_row_objid;
	Objid								inside_nets_objid, inside_net_row_objid;
	int									list_id;
	Boolean								outgoing_src;		
	char								hash_key [96], net_name[96];
	int									temp_int;
	IpT_Pix_Outbound_Filter_Info*		outbound_filter_info_ptr;
	IpT_Acl_Ext_Object_Group*			net_obj_group_ptr;
	
	/** Read interface filters, security level etc.	**/
	FIN (ip_pix_per_intf_config_read (intf_info_objid, intf_info_htable_ptr, outbound_filter_htable_ptr, iprmd_ptr));
	
	op_prg_list_init (&outgoing_src_list);
	op_prg_list_init (&outgoing_dest_list);
	
	intf_info_ptr = (IpT_Pix_Intf_Info *) prg_cmo_alloc (pix_cmo_handle, sizeof (IpT_Pix_Intf_Info));
	intf_info_ptr->inside_nets_lptr = OPC_NIL;

	op_ima_obj_attr_get_toggle (intf_info_objid, "Anti-Spoof Check", &temp_int);	
	/* Verify reverse path has a TRUE/FALSE value.	*/
	intf_info_ptr->verify_reverse_path = (OpT_uInt8) temp_int;

	if (IP_PIX_IS_ENABLED(iprmd_ptr))
		{
		op_ima_obj_attr_get_int32 (intf_info_objid, "Security Level", &temp_int);	
		/* Security is a value between 0 and 100.	*/
		intf_info_ptr->security_level = (OpT_uInt8) temp_int;
		
		op_ima_obj_attr_get (intf_info_objid, "Filter Parameters", &filter_objid);
		
		num_filters = op_topo_child_count (filter_objid, OPC_OBJTYPE_GENERIC);
		for (filter_index = 0; filter_index < num_filters; filter_index++)
			{
			filter_row_objid = op_topo_child (filter_objid, OPC_OBJTYPE_GENERIC, filter_index);
			
			/* Retrieve the filter information from the filter ID.	*/
			op_ima_obj_attr_get_int32 (filter_row_objid, "Outbound List ID", &list_id);
			oms_string_hash_key_from_int32 (hash_key, list_id);
			outbound_filter_info_ptr = (IpT_Pix_Outbound_Filter_Info *) prg_string_hash_table_item_get (outbound_filter_htable_ptr, hash_key);
			
			/* If such a filter does not exist, we have nothing else to do.	*/
			if (outbound_filter_info_ptr != OPC_NIL)
				{
				op_ima_obj_attr_get (filter_row_objid, "Type", &outgoing_src);
				
				if (outgoing_src)
					op_prg_list_insert (&outgoing_src_list, outbound_filter_info_ptr, OPC_LISTPOS_TAIL);
				else
					op_prg_list_insert (&outgoing_dest_list, outbound_filter_info_ptr, OPC_LISTPOS_TAIL);
				}
			}
			
		/* Sort and move the lists into respective arrays.	*/
		ip_pix_outbound_filter_info_list_to_array_convert (&outgoing_src_list, &(intf_info_ptr->outgoing_src_filter_array), 
			&(intf_info_ptr->src_filter_array_size));
		
		ip_pix_outbound_filter_info_list_to_array_convert (&outgoing_dest_list, &(intf_info_ptr->outgoing_dest_filter_array),
			&(intf_info_ptr->dest_filter_array_size));
		}
	else if (IP_CHECKPOINT_IS_ENABLED(iprmd_ptr))
		{
		op_ima_obj_attr_get (intf_info_objid, "Inside Networks", &inside_nets_objid);

		num_inside_nets = op_topo_child_count (inside_nets_objid, OPC_OBJTYPE_GENERIC);
		for (net_index = 0; net_index < num_inside_nets; net_index++)
			{
			inside_net_row_objid = op_topo_child (inside_nets_objid, OPC_OBJTYPE_GENERIC, net_index);

			/* Retrieve name of the inside network */
			op_ima_obj_attr_get_str (inside_net_row_objid, "Network Group Name", sizeof(net_name), net_name);
			sprintf(hash_key, "Network-%s", net_name);
			net_obj_group_ptr = (IpT_Acl_Ext_Object_Group *)
				prg_string_hash_table_item_get (iprmd_ptr->object_group_htable_ptr, hash_key);

			if (!net_obj_group_ptr) /* Mis configuration */
				continue;
			
			if (!intf_info_ptr->inside_nets_lptr)
				intf_info_ptr->inside_nets_lptr = op_prg_list_create ();

			op_prg_list_insert (intf_info_ptr->inside_nets_lptr, net_obj_group_ptr, OPC_LISTPOS_TAIL);
			}
		}
	
	FRET (intf_info_ptr);
	}

static void
ip_pix_outbound_filter_info_list_to_array_convert (List* outgoing_lptr, IpT_Pix_Outbound_Filter_Info*** filter_info_array_ptr, OpT_uInt32* array_size_ptr)
	{	
	int filter_index;
	/** This function sorts the outgoing list and moves it into an array	**/
	/** for efficiency purposes.											**/
	FIN (ip_pix_outbound_filter_info_list_to_array_convert (outgoing_lptr, filter_info_array_ptr, array_size_ptr));

	*array_size_ptr = op_prg_list_size (outgoing_lptr);
	
	if (*array_size_ptr > 0)
		{	
		/* Sort the list based on the list ID.	*/
		op_prg_list_sort (outgoing_lptr, ip_pix_outbound_filter_info_compare);
		
		*filter_info_array_ptr = (IpT_Pix_Outbound_Filter_Info **) prg_cmo_alloc (pix_cmo_handle, 
			(*array_size_ptr) * sizeof (IpT_Pix_Outbound_Filter_Info *));
	
		/* Move the contents into an array.	*/
		for (filter_index = 0; filter_index < *array_size_ptr; filter_index++)
			(*filter_info_array_ptr) [filter_index] = (IpT_Pix_Outbound_Filter_Info *)
				op_prg_list_remove (outgoing_lptr, OPC_LISTPOS_HEAD);
		}
	else
		*filter_info_array_ptr = OPC_NIL;
	
	FOUT;
	}

int
ip_pix_outbound_filter_info_compare (const void* aptr, const void* bptr)
	{
	IpT_Pix_Outbound_Filter_Info	*a_filter_info_ptr, *b_filter_info_ptr;
	int								retval;
	
	/** This function compares two outbound lists and determines which	**/
	/** list must be closer to the head of the list.					**/
	FIN (ip_pix_outbound_filter_info_compare (aptr, bptr));
	
	a_filter_info_ptr  = (IpT_Pix_Outbound_Filter_Info *) aptr;
	b_filter_info_ptr  = (IpT_Pix_Outbound_Filter_Info *) bptr;
	
	if (a_filter_info_ptr->id < b_filter_info_ptr->id)
		retval = 1;
	
	else if (b_filter_info_ptr->id < a_filter_info_ptr->id)
		retval = -1;
	
	else
		retval = 0;
	
	FRET (retval);
	}

Boolean
ip_pix_outbound_apply (Packet* pkptr, int in_intf, int out_intf, IpT_Rte_Module_Data* iprmd_ptr)
	{
	Boolean							permitted = OPC_FALSE;
	IpT_Pix_Intf_Info				*in_intf_info_ptr, *out_intf_info_ptr;
	IpT_Pkt_Socket_Info				socket_info;
	
	/** This function determines what outbound filters must be applied on a packet.	**/
	/** It returns a Yes/No result (is the packet permitted to go through?).		**/		
	FIN (ip_pix_outbound_apply (pkptr, in_intf, out_intf, iprmd_ptr));

	/* If the routing lookup has failed, then the output interface will not be 	*/
	/* resolved. We treat this lookup as a success in that case. The packet 	*/
	/* be dropped due to a routing lookup failure in any case.					*/
	if (out_intf == IPC_INTF_INDEX_INVALID)
		{
		FRET (OPC_TRUE);
		}
	
	/* Retrieve the incoming and outgoing interface information.	*/	
	in_intf_info_ptr = iprmd_ptr->pix_info_ptr->intf_info_array [in_intf];
	out_intf_info_ptr = iprmd_ptr->pix_info_ptr->intf_info_array [out_intf];
	
	/* If either one of the interfaces is not defined, We will fail this packet.	*/
	if ((in_intf_info_ptr == OPC_NIL) || (out_intf_info_ptr == OPC_NIL))
		{
		FRET (OPC_FALSE);
		}
			
	/* Nothing to do if the packet is not an outbound packet.	*/
	/* Outbound packets are defined as those going from an intf	*/
	/* of higher security level to an interface of lower sec.	*/
	/* We also check if any filters have been defined on this	*/
	/* interface.												*/
	if ((in_intf_info_ptr->security_level < out_intf_info_ptr->security_level) ||
		((in_intf_info_ptr->src_filter_array_size == 0) &&
			(in_intf_info_ptr->dest_filter_array_size == 0)))
		{
		FRET (OPC_TRUE);
		}
	
	/* If we are here, that means we must try to apply outbound filters.	*/
	/* We will first apply the outgoing_src filters, and if those filters	*/
	/* permit the packet, we will then apply the outgoing_dest filters.		*/
	ip_support_ip_pkt_socket_info_extract (pkptr, &socket_info);
	
	permitted = ip_pix_outbound_apply_filter_array (&socket_info, in_intf_info_ptr->outgoing_src_filter_array,
		in_intf_info_ptr->src_filter_array_size, IpC_Pix_Outgoing_Src);
	
	/* If the packet has not yet been denied, then look at the destination filters.	*/
	if (permitted)
		{
		permitted = ip_pix_outbound_apply_filter_array (&socket_info, in_intf_info_ptr->outgoing_dest_filter_array,
			in_intf_info_ptr->dest_filter_array_size, IpC_Pix_Outgoing_Dest);
		}

	ip_support_ip_pkt_socket_info_contents_destroy (&socket_info);
		
	FRET (permitted);
	}
	
static Boolean	
ip_pix_outbound_apply_filter_array (IpT_Pkt_Socket_Info* socket_info_ptr, IpT_Pix_Outbound_Filter_Info** filter_array,
	int array_size, IpT_Pix_Outbound_Apply_To apply_to)
	{
	int										filter_index, entry_index;
	Boolean									match_found = OPC_FALSE;
	IpT_Pix_Outbound_Filter_Info*			filter_info_ptr;
	IpT_Pix_Outbound_Entry					*entry_ptr, *except_entry_ptr;
	Boolean									permitted = OPC_TRUE; /* Outbound lists are an implicit permit.	*/
	int										except_entry_index;
	Boolean									except_match_found = OPC_FALSE;
		
	/** This function applies an outgoing_src or an outgoing_dest filter on a packet	**/
	/** coming on an interface. 														**/	
	FIN (ip_pix_outbound_apply_filter_array (socket_info_ptr, filter_array, array_size, apply_to));
	
	for (filter_index = 0; filter_index < array_size; filter_index++)
		{
		filter_info_ptr = filter_array [filter_index];
		
		/* For each filter, go through the list of permit/deny/except statements.	*/
		for (entry_index = 0; entry_index < filter_info_ptr->entry_array_size; entry_index++)
			{
			entry_ptr = (filter_info_ptr->entry_array) [entry_index];
			
			match_found = ip_pix_outbound_entry_match (socket_info_ptr, entry_ptr, apply_to);
			
			if (match_found)
				{
				/* A match has been found in the permit/deny list.	*/
				if (entry_ptr->action == IpC_Pix_Outbound_Action_Permit)
					permitted = OPC_TRUE;
				else
					permitted = OPC_FALSE;
				
				/* Go through any except clauses for the matched permit/deny statement.	*/
				for (except_entry_index = 0; except_entry_index < entry_ptr->except_array_size; except_entry_index++)
					{
					except_entry_ptr = entry_ptr->except_array [except_entry_index];
					except_match_found = ip_pix_outbound_entry_match (socket_info_ptr, except_entry_ptr, apply_to);
					
					/* If a matching except clause has been found, then reverse earlier decision.	*/
					if (except_match_found)
						{
						permitted = !permitted;
						
						/* A matching except has been found. No need to look further.	*/
						break;
						}
					}
				
				/* A matching permit/deny has been found. No need to look further.	*/
				break;
				} /* End If a matching permit/deny has been found.	*/
			} /* End for all permit/deny statements in the filter.	*/
		
		/* If a match has been found in a list, no need to go through other lists.	*/
		if (match_found)
			break;
		} /* End for all lists on the interface.	*/
	
	FRET (permitted);
	}

static Boolean
ip_pix_outbound_entry_match (IpT_Pkt_Socket_Info* socket_info_ptr, IpT_Pix_Outbound_Entry* entry_ptr, 
	IpT_Pix_Outbound_Apply_To apply_to)
	{
	InetT_Address	addr;
	int				port;
	Boolean			match = OPC_FALSE;
	/** This function compares the fields of a packet against a single entry in	**/
	/** the outbound configuration. The source or the destination of the packet	**/
	/** is examined based on the apply_to field (outgoing_src/outgoing_dest) 	**/
	/** and the action (permit/deny/except).									**/
	FIN (ip_pix_outbound_entry_match (socket_info_ptr, entry_ptr, apply_to));
	
	/* If the action is permit or deny, then the source fields are examined for	*/
	/* outgoing_src and the dest fields are examined for outgoing_dest. But the	*/
	/* behavior is opposite in the case of an except statement.					*/
	/* Based on the comparison to be made, the temporary variables are initial-	*/
	/* ized. We must NOT change the fields of the socket_info structure.		*/
	if (apply_to == IpC_Pix_Outgoing_Src)
		{
		if (entry_ptr->action == IpC_Pix_Outbound_Action_Except)
			{
			addr = socket_info_ptr->dest_address;
			port = socket_info_ptr->dest_port;
			}
		else
			{
			addr = socket_info_ptr->source_address;
			port = socket_info_ptr->source_port;
			}
		}
	else
		{
		if (entry_ptr->action == IpC_Pix_Outbound_Action_Except)
			{
			addr = socket_info_ptr->source_address;
			port = socket_info_ptr->source_port;
			}
		else
			{
			addr = socket_info_ptr->dest_address;
			port = socket_info_ptr->dest_port;
			}
		}
	
	/* Now we can compare the fields of the entry.	*/
	
	/* Check if the address is in the range..	*/
	if (inet_address_range_check (addr, &(entry_ptr->addr_range)))
		{		
		/* Address is OK. Check the ports.	*/
		if ((entry_ptr->min_port == IpC_Firewall_Port_Any) ||
			((entry_ptr->min_port <= port) && (entry_ptr->max_port >= port)))
			{
			/* Port is withing range. Check protocol.	*/
			if ((entry_ptr->protocol == IpC_Firewall_Protocol_Any)||
				(entry_ptr->protocol == socket_info_ptr->protocol))
				{
				/* All fields are ok. This is a match.	*/
				match = OPC_TRUE;
				}
			}
		}
	FRET (match);
	}
	
static PrgT_String_Hash_Table*
ip_pix_intf_alias_mapping_build (IpT_Rte_Module_Data* iprmd_ptr, IpT_Intf_Name_Objid_Table_Handle intf_name_lookup_table)
	{
	int									num_intf, intf_index;
	Objid								intf_info_objid;
	PrgT_String_Hash_Table*				intf_alias_htable_ptr = OPC_NIL;
	IpT_Interface_Info*					ip_iface_info_ptr;
	
	/** This function goes through the interface information table and	**/
	/** builds the mapping between an alias and the interface index.	**/	
	FIN (ip_pix_intf_alias_mapping_build (iprmd_ptr intf_name_lookup_table));

	num_intf = ip_rte_num_interfaces_get (iprmd_ptr);
	
	for (intf_index= 0; intf_index < num_intf; intf_index++)
		{
		ip_iface_info_ptr = ip_rte_intf_tbl_access (iprmd_ptr, intf_index);
		
		intf_info_objid = ip_rte_proto_intf_attr_objid_table_lookup	(intf_name_lookup_table, ip_iface_info_ptr);
		
		if (intf_info_objid != OPC_OBJID_INVALID)
			{		
			/* Read the interface alias for NAT (inside, outside, etc.)	*/	
			ip_pix_intf_alias_mapping_add (&intf_alias_htable_ptr, intf_info_objid, intf_index);
			
			}
		}
		
	FRET (intf_alias_htable_ptr);
	}

static void
ip_pix_intf_alias_mapping_add (PrgT_String_Hash_Table** intf_alias_htable_pptr, Objid intf_info_objid, int intf_tbl_index)
	{
	char			intf_alias [64];
	void*			dummy_ptr;
	int*			intf_tbl_index_ptr;

	/** This function takes the objid of an interface or a subintf and reads	**/
	/** in the interface name and the corresponding NAT name (inside, outside).	**/
	/** It then resolves the interface name to the index in the intf table and	**/
	/** creates a mapping between the NAT alias and the intf table index.		**/
	FIN (ip_pix_intf_alias_mapping_add (intf_alias_htable_ptr, intf_info_objid, intf_tbl_index));
	
	if (*intf_alias_htable_pptr == OPC_NIL)
		*intf_alias_htable_pptr = prg_string_hash_table_create (32, 32);
	
	op_ima_obj_attr_get_str (intf_info_objid, "Alias", sizeof (intf_alias), intf_alias);	
	
	/* Create a mapping between the alias name and the interface table index.	*/
	intf_tbl_index_ptr = (int *) prg_cmo_alloc (pix_cmo_handle, sizeof (int));
	*intf_tbl_index_ptr = intf_tbl_index;

	prg_string_hash_table_item_insert (*intf_alias_htable_pptr, intf_alias, intf_tbl_index_ptr, &dummy_ptr);
	
	FOUT;
	}

static void
ip_firewall_port_range_parse (char* attr_str, int* min_port_ptr, int* max_port_ptr)
	{
	OmsT_Sv_Range		port_range;
	
	/** This function uses the oms_sv package to translate the port number/range	**/
	/** string into a range of values. The package can handle literals like "http".	**/
	FIN (ip_firewall_port_range_parse (attr_str, min_port_ptr, max_port_ptr));
	
	port_range = oms_sv_port_range_parse (attr_str);

	if ((port_range.start_value == OMSC_SV_NUMBER_INVALID) || (port_range.end_value == OMSC_SV_NUMBER_INVALID))
		{
		*min_port_ptr = *max_port_ptr = IpC_Firewall_Port_Any;
		}
	else
		{
		*min_port_ptr = (int) port_range.start_value;
		*max_port_ptr = (int) port_range.end_value;
		}
	
	FOUT;
	}

static int
ip_firewall_protocol_parse (char* attr_str)
	{
	OmsT_Sv_Range		protocol_range;
	int					protocol_val;	
	
	/** This function uses the oms_sv package to translate protocol values that	**/
	/** may be specified as numbers or as literals.								**/	
	FIN (ip_firewall_protocol_parse (attr_str));
	
	protocol_range = oms_sv_protocol_range_parse (attr_str);
	
	if (protocol_range.start_value != protocol_range.end_value)
		op_sim_end ("ip_firewall.ex.c", "Error in ip_firewall_protocol_parse", 
			"More than one protocol specified", "");
	
	if (protocol_range.start_value == OMSC_SV_NUMBER_INVALID)
		protocol_val = IpC_Firewall_Protocol_Any;
	else
		protocol_val = (int) protocol_range.start_value;
	
	FRET (protocol_val);
	}

static PrgT_String_Hash_Table*
ip_pix_object_group_info_read (Objid object_group_objid)
	{
	Objid						object_group_row_objid;
	PrgT_String_Hash_Table*		object_group_htable_ptr = OPC_NIL;	
	List*						groups_lptr;
	int							num_groups;
	
	/** Function to read object group information. These object	**/
	/** groups will be referred to in ACLs.						**/
	FIN (ip_pix_object_group_info_read (object_group_objid));
	
	object_group_htable_ptr = prg_string_hash_table_create (10, 70);
	
	/* There will be exactly one row due to row-count restrictions.	*/
	object_group_row_objid = op_topo_child (object_group_objid, OPC_OBJTYPE_GENERIC, 0);

	ip_pix_object_group_per_type_info_read (object_group_row_objid, "Network", "Configuration", IpC_Acl_Ext_Object_Group_Network, object_group_htable_ptr);
	ip_pix_object_group_per_type_info_read (object_group_row_objid, "Protocol", "Protocols", IpC_Acl_Ext_Object_Group_Protocol, object_group_htable_ptr);
	ip_pix_object_group_per_type_info_read (object_group_row_objid, "Service", "Port Configuration", IpC_Acl_Ext_Object_Group_Service, object_group_htable_ptr);
	
	groups_lptr = prg_string_hash_table_values_get (object_group_htable_ptr);
	num_groups = op_prg_list_size (groups_lptr);	
	
	if (num_groups == 0)
		{
		prg_string_hash_table_free (object_group_htable_ptr);
		object_group_htable_ptr = OPC_NIL;
		}
	else
		{
		if (LTRACE_PIX_CONFIG_ACTIVE)
			{
			int								group_index;
			IpT_Acl_Ext_Object_Group*		object_group_ptr;
			int								num_objects, object_index;
			IpT_Acl_Ext_Addr_Pair*			network_object_ptr;
			IpT_Acl_Ext_Protocol*			protocol_ptr;
			IpT_Acl_Ext_Port*				port_ptr;
			char							addr_pair_str [96];
			char							protocol_str [96];
			
			op_prg_odb_print_major ("Object Group Configuration", OPC_NIL);
			
			for (group_index = 0; group_index < num_groups; group_index++)
				{
				object_group_ptr = (IpT_Acl_Ext_Object_Group *) op_prg_list_remove (groups_lptr, OPC_LISTPOS_HEAD);
				printf ("Group name: %s\n", object_group_ptr->name);
				num_objects = prg_vector_size (object_group_ptr->object_vptr);
				for (object_index = 0; object_index < num_objects; object_index++)
					{
					switch (object_group_ptr->type)
						{
						case (IpC_Acl_Ext_Object_Group_Network):
							network_object_ptr = (IpT_Acl_Ext_Addr_Pair *) prg_vector_access (object_group_ptr->object_vptr, object_index);
							ip_acl_ext_addr_pair_print (addr_pair_str, network_object_ptr);
							printf ("\t\t%s\n", addr_pair_str);
							break;
						case (IpC_Acl_Ext_Object_Group_Protocol):
							protocol_ptr = (IpT_Acl_Ext_Protocol *) prg_vector_access (object_group_ptr->object_vptr, object_index);
							if (protocol_ptr->type == IpC_Acl_Ext_Protocol_Value)								
								sprintf (protocol_str, "%d", protocol_ptr->value.protocol);
							else
								sprintf (protocol_str, "Obj Group: %s", (protocol_ptr->value.object_group_ptr->name));
							printf ("\t\t%s\n", protocol_str);
							break;
						case (IpC_Acl_Ext_Object_Group_Service):
							port_ptr = (IpT_Acl_Ext_Port *) prg_vector_access (object_group_ptr->object_vptr, object_index);
							ip_acl_ext_port_info_print ("Port", port_ptr);
							break;
						default:
							/* Not expected.	*/
							op_sim_end ("ip_firewall.ex.c", "Error in ip_pix_object_group_info_read", "Unexpected Object Group Type", "");	
						}
					}
				}
			}
		}
	
	FRET (object_group_htable_ptr);
	}



static void
ip_pix_object_group_per_type_info_read (Objid group_objid, const char* attr_name, const char* config_attr_name, 
	IpT_Acl_Ext_Object_Group_Type type, PrgT_String_Hash_Table* htable_ptr)
	{
	char						group_name_str [64], subgroup_name_str [64], hash_key [96];
	Objid						group_row_objid, subgroup_objid, subgroup_row_objid, config_objid, config_row_objid;
	int							num_objects, object_index, num_subgroups, subgroup_index;
	int							num_configs, config_index;	
	IpT_Acl_Ext_Object_Group   *object_group_ptr, *sub_object_group_ptr;
	void*						dummy_ptr;
	IpT_Acl_Ext_Addr_Pair*		addr_pair_ptr;
	IpT_Acl_Ext_Protocol*		protocol_ptr;
	IpT_Acl_Ext_Port*			port_ptr;
	char						attr_str [64];
	int							protocol_type;
	InetT_Address				addr;
		
	
	/** Function to read object group information of a specific type.	**/
	FIN (ip_pix_object_group_per_type_info_read (group_objid, attr_name, config_attr_name, type, htable_ptr));
	
	op_ima_obj_attr_get (group_objid, attr_name, &group_objid);
	
	num_objects = op_topo_child_count (group_objid, OPC_OBJTYPE_GENERIC);
	
	if (num_objects > 0)
		{
		/* Read all the object names and configuration. Do it in two passes.		*/
		/* In the first pass, read all the object names and allocate memory. In the */
		/* second pass, read in the values. Since object groups can refer to other	*/
		/* object groups, this will enable us to store pointers to the sub-groups	*/
		/* directly, without having to dereference their names.						*/

		for (object_index = 0; object_index < num_objects; object_index++)
			{
			group_row_objid = op_topo_child (group_objid, OPC_OBJTYPE_GENERIC, object_index);
			op_ima_obj_attr_get_str (group_row_objid, "Name", sizeof (group_name_str), group_name_str);
			
			/* Since we are using a single hash table for different types of object	*/
			/* groups, the hash key will have to contain a group identifier.		*/
			sprintf (hash_key, "%s-%s", attr_name, group_name_str);
			
			/* Create an object and put it in the hash table.	*/
			object_group_ptr = (IpT_Acl_Ext_Object_Group *) prg_cmo_alloc (pix_cmo_handle, sizeof (IpT_Acl_Ext_Object_Group));
			object_group_ptr->type = type;
			object_group_ptr->name = prg_string_copy (group_name_str);
			prg_string_hash_table_item_insert (htable_ptr, hash_key, object_group_ptr, &dummy_ptr);
			}
		
		/* The attributes are read in the second pass.	*/
		for (object_index = 0; object_index < num_objects; object_index++)
			{
			group_row_objid = op_topo_child (group_objid, OPC_OBJTYPE_GENERIC, object_index);
			op_ima_obj_attr_get_str (group_row_objid, "Name", sizeof (group_name_str), group_name_str);
			
			/* Create the same key that was used to insert the object.	*/
			sprintf (hash_key, "%s-%s", attr_name, group_name_str);			
			object_group_ptr = (IpT_Acl_Ext_Object_Group *) prg_string_hash_table_item_get (htable_ptr, hash_key);
			
			op_ima_obj_attr_get (group_row_objid, config_attr_name, &config_objid);
			num_configs = op_topo_child_count (config_objid, OPC_OBJTYPE_GENERIC);
			
			/* Read the sub-groups configured for this group.	*/
			op_ima_obj_attr_get (group_row_objid, "Sub-Groups", &subgroup_objid);
			num_subgroups = op_topo_child_count (subgroup_objid, OPC_OBJTYPE_GENERIC);
			
			/* The object group will contain a vector of elements (definitions or sub-groups).	*/
			/* Since the vectors are expected to persist throughout the simulation, and since 	*/
			/* we do not expect to copy and/or destroy the elements, we specify dummy procs		*/
			/* for copying and destroying elements of the vector.								*/
			object_group_ptr->object_vptr = prg_vector_create (num_subgroups + num_configs, ip_pix_vector_elem_destroy_dummy, ip_pix_vector_elem_copy_dummy);
			
			
			for (subgroup_index = 0; subgroup_index < num_subgroups; subgroup_index++)
				{
				subgroup_row_objid = op_topo_child (subgroup_objid, OPC_OBJTYPE_GENERIC, subgroup_index);
				op_ima_obj_attr_get_str (subgroup_row_objid, "Group Names", sizeof (subgroup_name_str), subgroup_name_str);
				
				/* Check to see if this sub-group is actually configured in the table.	*/
				/* The same hash_key variable can be reused.							*/
				sprintf (hash_key, "%s-%s", attr_name, subgroup_name_str);
				sub_object_group_ptr = (IpT_Acl_Ext_Object_Group *) prg_string_hash_table_item_get (htable_ptr, hash_key);
				
				/* If this subgroup has been defined, then add it to the vector.	*/
				if (sub_object_group_ptr  != OPC_NIL)			
					{
					switch (type)
						{
						case (IpC_Acl_Ext_Object_Group_Network):
							
							/* Create an address pair entry and place the object group inside it.	*/
							addr_pair_ptr = (IpT_Acl_Ext_Addr_Pair *) prg_cmo_alloc (pix_cmo_handle, sizeof (IpT_Acl_Ext_Addr_Pair));
							
							/* For address objects containing an object group, the network address is invalid.	*/
							addr_pair_ptr->network_address = inet_address_copy (INETC_ADDRESS_INVALID);
							addr_pair_ptr->value.addr_info_ptr = (IpT_Acl_Ext_Addr_Info *) prg_cmo_alloc (pix_cmo_handle, sizeof (IpT_Acl_Ext_Addr_Info));
							addr_pair_ptr->value.addr_info_ptr->type = IpC_Acl_Ext_Addr_Info_Object_Group;
							addr_pair_ptr->value.addr_info_ptr->info.object_group_ptr = sub_object_group_ptr;
							
							prg_vector_append (object_group_ptr->object_vptr, addr_pair_ptr);
						
							break;
						
						case (IpC_Acl_Ext_Object_Group_Protocol):
						
							/* Create a protocol entry and place the object group inside it.	*/
							protocol_ptr = (IpT_Acl_Ext_Protocol *) prg_cmo_alloc (pix_cmo_handle, sizeof (IpT_Acl_Ext_Protocol));
							protocol_ptr->type = IpC_Acl_Ext_Protocol_Object_Group;
							protocol_ptr->value.object_group_ptr = sub_object_group_ptr;
						
							prg_vector_append (object_group_ptr->object_vptr, protocol_ptr);
						
							break;
						
						case (IpC_Acl_Ext_Object_Group_Service):
						
							/* Create a port entry and place the object group inside it.	*/
							port_ptr = (IpT_Acl_Ext_Port *) prg_cmo_alloc (pix_cmo_handle, sizeof (IpT_Acl_Ext_Port));
							port_ptr->type = IpC_Acl_Ext_Port_Object_Group;
							port_ptr->value.object_group_ptr  = sub_object_group_ptr;
						
							prg_vector_append (object_group_ptr->object_vptr, port_ptr);
							
							break;
						default:
							break;
						}
					}							
				}
			
			/* Read the configuration for the object group. The attribute layout will depend on	*/
			/* the type of group (network/protocol/service).									*/			
			for (config_index = 0; config_index < num_configs; config_index++)
				{
				config_row_objid = op_topo_child (config_objid, OPC_OBJTYPE_GENERIC, config_index);

				switch (type)
					{
					case (IpC_Acl_Ext_Object_Group_Network):
						
						addr_pair_ptr = (IpT_Acl_Ext_Addr_Pair *) prg_cmo_alloc (pix_cmo_handle, sizeof (IpT_Acl_Ext_Addr_Pair));
					
						/* The Network Object definition has an address and a mask.	*/
						op_ima_obj_attr_get_str (config_row_objid, "Address", sizeof (attr_str), attr_str);
						addr = inet_address_create (attr_str, InetC_Addr_Family_v4);

						/* For v4 addresses, the ACL mask is stored in the wild card	*/
						/* complement format. This is nothing but the mask.				*/

						op_ima_obj_attr_get_str (config_row_objid, "Mask", sizeof (attr_str), attr_str);
						if (strcmp (attr_str, "Not Configured") == 0)
							{
							/* If the mask is set to Not Configured, then we need to look for an	*/
							/* it means an exact match (mask = 255.255.255.255).					*/						
							addr_pair_ptr->value.wildcard_complement = IpI_Broadcast_Addr;
							}
						else
							addr_pair_ptr->value.wildcard_complement = ip_address_create (attr_str);

						/* The network address is obtained by masking the address with the mask.	*/
						addr_pair_ptr->network_address = 
							inet_address_mask (addr, inet_smask_from_ipv4_smask_create (addr_pair_ptr->value.wildcard_complement));
					
						prg_vector_append (object_group_ptr->object_vptr, addr_pair_ptr);
					
						break;
					
					case (IpC_Acl_Ext_Object_Group_Protocol):
					
						protocol_ptr = (IpT_Acl_Ext_Protocol *) prg_cmo_alloc (pix_cmo_handle, sizeof (IpT_Acl_Ext_Protocol));
						protocol_ptr->type = IpC_Acl_Ext_Protocol_Value;
					
						/* The protocol definition has just a protocol value.	*/
						op_ima_obj_attr_get_str (config_row_objid, "Protocol", sizeof (attr_str), attr_str);
						protocol_ptr->value.protocol =  ip_firewall_protocol_parse (attr_str);
					
						prg_vector_append (object_group_ptr->object_vptr, protocol_ptr);
					
						break;
					
					case (IpC_Acl_Ext_Object_Group_Service):
						
						op_ima_obj_attr_get_str (config_row_objid, "Port Number/Range", sizeof (attr_str), attr_str);											
						port_ptr = ip_pix_port_range_info_create (attr_str);
					
						/* Port objects have an additional field called the protocol type.	*/
						op_ima_obj_attr_get_int32 (config_row_objid, "Type", &protocol_type);
						port_ptr->protocol_type = protocol_type;
					
						prg_vector_append (object_group_ptr->object_vptr, port_ptr);
				
						break;
					
					default:
					/* This condition is not expected.	*/
						op_sim_end ("Error in ip_firewall", "Function: ip_pix_object_group_per_type_info_read", "Invalid object group type","");
					}
				} /* End for each row inside the object group configuration/protocol/port numbers field.	*/
			} /* End for all object groups in the object group configuration.	*/
		} /* End if there are any object groups in the object group configuration.	*/
	
	FOUT;
	}
		
PrgT_Compcode	
ip_pix_vector_elem_destroy_dummy (void* PRG_ARG_UNUSED (elem_ptr))
	{
	FIN (ip_pix_vector_elem_destroy_dummy (elem_ptr));
	
	FRET (PrgC_Compcode_Success);
	}

void*
ip_pix_vector_elem_copy_dummy (void* elem_ptr)
	{
	FIN (ip_pix_vector_elem_copy_dummy (elem_ptr));
	
	FRET (elem_ptr);
	}

IpT_Acl_Ext_Port*
ip_pix_port_range_info_create (char* attr_str)
	{
	IpT_Acl_Ext_Port*	port_ptr;
	int					min_port, max_port;
	
	/** Converts a Port Number/Range string into an ACL port range structure.	**/
	FIN (ip_pix_port_range_info_create (attr_str));
	
	port_ptr = (IpT_Acl_Ext_Port *) prg_cmo_alloc (pix_cmo_handle, sizeof (IpT_Acl_Ext_Port));						
	port_ptr->type = IpC_Acl_Ext_Port_Range;	
	
	/* Get the string that contains the port range.	*/
	
	ip_firewall_port_range_parse (attr_str, &min_port, &max_port);
	if (min_port == max_port)
		{					
		port_ptr->port_array_size = 1;
		port_ptr->value.port_values_array = (IpT_Acl_Ext_Port_Info *) prg_cmo_alloc (pix_cmo_handle, sizeof (IpT_Acl_Ext_Port_Info));
		
		/* Since there is only one value, we must have an exact match.	*/							
		port_ptr->value.port_values_array [0].opcode = IpC_Acl_Ext_Opcode_Eq;
		port_ptr->value.port_values_array [0].port_value = min_port;
		}
	else
		{
		port_ptr->port_array_size = 2;
		port_ptr->value.port_values_array = (IpT_Acl_Ext_Port_Info *) prg_cmo_alloc (pix_cmo_handle, 2 * sizeof (IpT_Acl_Ext_Port_Info));
		
		/* Since there is a range, the port number must fall within it.	*/
		/* Also, since the border port values are included, we subtract	*/
		/* the min port value and add the max port value by 1 to 		*/
		/* get the correct operation.									*/
		port_ptr->value.port_values_array [0].opcode = IpC_Acl_Ext_Opcode_Gt;
		port_ptr->value.port_values_array [0].port_value = min_port - 1;
		
		port_ptr->value.port_values_array [1].opcode = IpC_Acl_Ext_Opcode_Lt;
		port_ptr->value.port_values_array [1].port_value = max_port + 1;
		}
	
	FRET (port_ptr);
	}

IpT_Acl_Table*
ip_pix_acl_table_build (IpT_Rte_Module_Data* iprmd_ptr)
	{
	IpT_Acl_Table*		acl_table;
	static Boolean		first_time = OPC_TRUE;
	Objid				pix_config_objid, acl_config_objid, acl_defn_objid, object_group_objid;
	Boolean				status;
	
	/** Build the ACL table for ACL definitions under PIX parameters.	**/
	FIN (ip_pix_acl_table_build (iprmd_ptr));
	
	pix_config_objid = ip_pix_parameters_objid_get (iprmd_ptr);
	
	if (pix_config_objid == OPC_OBJID_INVALID)
		{
		FRET (OPC_NIL);
		}
	
	op_ima_obj_attr_get (pix_config_objid, "Status", &status);
	
	if (status == OPC_FALSE)
		{
		FRET (OPC_NIL);
		}
	
	if (first_time)
		{
		pix_cmo_handle = prg_cmo_define	("ip pix catmem");
		debug_mode = op_sim_debug ();
		first_time = OPC_FALSE;
		}
	
	/********************************************/
	/* Read object group definitions			*/
	/********************************************/	
	/* This must be done before reading the ACL definitions.	*/
	/* ACLs may refer to object groups by name.					*/	
	op_ima_obj_attr_get (pix_config_objid, "Object Group Configuration", &object_group_objid);	
	iprmd_ptr->object_group_htable_ptr = ip_pix_object_group_info_read (object_group_objid);

	/********************************************/
	/* Read PIX ACL definitions					*/
	/********************************************/	
	op_ima_obj_attr_get (pix_config_objid, "Access List Configuration", &acl_config_objid);
	
	/* This will have only one row due to row-count restrictions.	*/
	acl_config_objid = op_topo_child (acl_config_objid, OPC_OBJTYPE_GENERIC, 0);
	
	op_ima_obj_attr_get (acl_config_objid, "Access List Definitions", &acl_defn_objid);
	
	acl_table = Inet_Acl_Table_Create (acl_defn_objid, IpC_Acl_Type_Pix_Ext, iprmd_ptr);
	
	FRET (acl_table);
	}

Compcode
ip_pix_verify_reverse_path (Packet* pkptr, int in_intf, IpT_Rte_Module_Data* iprmd_ptr)
	{
	IpT_Port_Info					port_info;
	IpT_Rte_Proc_Id					src_proto;
	InetT_Address					next_hop = INETC_ADDRESS_INVALID;
	Compcode						lookup_status = OPC_COMPCODE_SUCCESS;
	IpT_Pkt_Socket_Info				socket_info;
	
	/** Verify if the source of the packet is a bona-fide sender.	**/
	/** This function will work only if the firewall has a single	**/
	/** route to the source of the packet. If it has multiple paths	**/
	/** and the incoming interface of the packet is different from	**/
	/** the outgoing interface returned in the route table lookup,	**/
	/** then this function will cause a failure. This assumption	**/
	/** seems to be implicit in Cisco device behavior too.			**/
	FIN (ip_pix_verify_reverse_path (pkptr, in_intf, iprmd_ptr));
	
	if ((iprmd_ptr->pix_info_ptr->intf_info_array [in_intf] != OPC_NIL) &&
		(iprmd_ptr->pix_info_ptr->intf_info_array [in_intf]->verify_reverse_path == OPC_TRUE))
		{
		/* Extract the socket information of the packet. In case of demands,	*/
		/* the address specified in the "Actual Source Address" field must be	*/
		/* used for reverse path verification purposes.							*/
		ip_support_ip_pkt_socket_info_extract (pkptr, &socket_info);
		
		/* Look for a route to the source of this packet.	*/
		lookup_status = inet_cmn_rte_table_recursive_lookup (iprmd_ptr->ip_route_table, socket_info.source_address, 
			&next_hop, &port_info, &src_proto, OPC_NIL);
		
		if (lookup_status == OPC_COMPCODE_SUCCESS)
			lookup_status = (port_info.intf_tbl_index == in_intf)? OPC_COMPCODE_SUCCESS: OPC_COMPCODE_FAILURE;
		
		if (inet_address_valid (next_hop))
			{
			inet_address_destroy (next_hop);
			}
		ip_support_ip_pkt_socket_info_contents_destroy (&socket_info);

		}
	
	FRET (lookup_status);
	}

Compcode
ip_checkpoint_antispoof_check (Packet* pkptr, int in_intf, IpT_Rte_Module_Data* iprmd_ptr)
	{
	Compcode					spoof_check_status = OPC_COMPCODE_SUCCESS;
	IpT_Pkt_Socket_Info			socket_info; 
	int							intf_index, num_intf;
	int							num_inside_nets, inside_net_index;
	IpT_Acl_Ext_Object_Group*	inside_net_ptr;
	List*						inside_nets_lptr;

	/** Verify if the souce of the packet is a bona-fide sender. 		**/
	/** This function checks whether the source address on the packet   **/
	/** matches any of the networks defined behind any of the other 	**/
	/** directly connected interfaces.  If it matches the its a spoofed **/
	/** packet.															**/
	FIN (ip_checkpoint_antispoof_check (pkptr, in_intf, iprmd_ptr));

	if ((iprmd_ptr->pix_info_ptr->intf_info_array [in_intf] != OPC_NIL) &&
		(iprmd_ptr->pix_info_ptr->intf_info_array [in_intf]->verify_reverse_path == OPC_TRUE)) 
		{
		/* Extract the Socket information */
		ip_support_ip_pkt_socket_info_extract (pkptr, &socket_info); 
		
		/* Get list of other connected interfaces */
		num_intf = ip_rte_num_interfaces_get (iprmd_ptr);

		for (intf_index = 0; intf_index < num_intf; intf_index++)
			{
			/* Ignore this interface */
			if (intf_index == in_intf)
				continue;

			/* If the other interface doesnt have any configuration ignore it */
			if (iprmd_ptr->pix_info_ptr->intf_info_array [intf_index] == OPC_NIL)
				continue;
			
			/* Check on networks configured behind other interface */
			inside_nets_lptr = 
				iprmd_ptr->pix_info_ptr->intf_info_array [intf_index]->inside_nets_lptr;
			if (inside_nets_lptr == OPC_NIL)
				continue;

			num_inside_nets = op_prg_list_size (inside_nets_lptr);

			for (inside_net_index = 0; inside_net_index < num_inside_nets; inside_net_index++)
				{
				inside_net_ptr = (IpT_Acl_Ext_Object_Group *)
					op_prg_list_access (inside_nets_lptr, inside_net_index);

				/* If source address on packet matches the network */
				/* behind this interface return Failure      	 */
 				if (ip_acl_ext_apply_object (
											inside_net_ptr, socket_info.source_address,
											IpC_Protocol_Unspec, 
											0 /*Port Any */, 
											1 /*Call Count*/
											) == OPC_TRUE)
					{
					spoof_check_status = OPC_COMPCODE_FAILURE;
					break;
					}
				}
			}
		}

	FRET(spoof_check_status);
	}

static int
ip_firewall_outgoing_intf_get (InetT_Address dest_addr, IpT_Rte_Module_Data* iprmd_ptr)
	{
	IpT_Port_Info					port_info;
	IpT_Rte_Proc_Id					src_proto;
	InetT_Address					next_hop;
	Compcode						lookup_status = OPC_COMPCODE_SUCCESS;
	int								outgoing_intf_index = IPC_INTF_INDEX_INVALID;

	/**  Perform a route table lookup and return outgoing interface index.	**/
	FIN (ip_firewall_outgoing_intf_get (dest_addr, iprmd_ptr));
	
	lookup_status = inet_cmn_rte_table_recursive_lookup (iprmd_ptr->ip_route_table, dest_addr, 
			&next_hop, &port_info, &src_proto, OPC_NIL);
	
	if (lookup_status == OPC_COMPCODE_SUCCESS)
		outgoing_intf_index = port_info.intf_tbl_index;
	
	FRET (outgoing_intf_index);
	}
	
static Compcode
ip_pix_security_level_check (int in_intf, int out_intf, IpT_Rte_Module_Data* iprmd_ptr, 
	Boolean filter_present, char* err_msg)	
	{
	
	/** This function ensures that traffic does not flow from a low security interface	**/
	/** to a high security interface without an explicit ACL being configured to permit	**/
	/** such traffic.																	**/
	FIN (ip_pix_security_level_check (args));	

	/* If for some reason, the incoming or the outgoing interface index have not been 	*/
	/* resolved, then this packet is not allowed to go through.							*/
	if ((in_intf < 0) || (out_intf < 0))
		FRET (OPC_COMPCODE_FAILURE);
	
	if ((filter_present == OPC_FALSE) &&	
		(iprmd_ptr->pix_info_ptr->intf_info_array [in_intf]->security_level <=
			iprmd_ptr->pix_info_ptr->intf_info_array [out_intf]->security_level))
		{
		strcpy (err_msg, "Dropped by PIX (traffic from low security intf to high security intf without ACL)");
		
		if (LTRACE_NAT_ACTIVE)
			op_prg_odb_print_major ("Packet has failed security level check",
				"It may be dropped by this PIX node", 
				OPC_NIL);
		
		FRET (OPC_COMPCODE_FAILURE);
		}
	else
		{
		FRET (OPC_COMPCODE_SUCCESS);
		}
	}
			
			
Boolean	
ip_firewall_pkt_is_control_plane (IpT_Pkt_Socket_Info* socket_info_ptr)
	{
	
	/** This function returns TRUE if the packet belongs to the control plane.	**/
	/** Such a packet is not subjected to PIX/NAT.								**/
	FIN (ip_firewall_pkt_is_control_plane (socket_info_ptr));
	
	if ((socket_info_ptr->dest_port == RIPC_PORT_NUMBER) ||
		(socket_info_ptr->dest_port == HSRPC_UDP_PORT) ||
		(socket_info_ptr->dest_port == MipC_Reg_UDP_Port_Num) ||
		(socket_info_ptr->dest_port == MPLSC_LDP_PORT_NUMBER))
		{
		FRET (OPC_TRUE);
		}
	else
		{
		FRET (OPC_FALSE);
		}
	}
		

List*
ip_firewall_filter_in_get (IpT_Rte_Module_Data* iprmd_ptr)
	{

	/* Returns CheckPoint Device level inbound packet filter list */

	FIN (ip_firewall_filter_in_get (iprmd_ptr));

	FRET (iprmd_ptr->pix_info_ptr->filter_in_lptr);
	}
	
List*
ip_firewall_filter_out_get (IpT_Rte_Module_Data* iprmd_ptr)
	{

	/* Returns CheckPoint Device level outbound packet filter list */
	FIN (ip_firewall_filter_in_get (iprmd_ptr));

	FRET (iprmd_ptr->pix_info_ptr->filter_out_lptr);
	} 	
	
static int
ip_pix_object_group_get_num_configuration (IpT_Acl_Ext_Object_Group *object_group_ptr)
	{
	int 					num_configs;

	/* Get Number of Configuration objects in this object group	*/
	FIN (ip_pix_object_group_get_num_configuration (object_group_ptr));
	
	if (object_group_ptr == OPC_NIL)
		FRET (0);

	num_configs = prg_vector_size (object_group_ptr->object_vptr);
	FRET (num_configs);
	}
	
static Boolean
ip_pix_object_group_has_sub_groups (IpT_Acl_Ext_Object_Group *object_group_ptr)
	{
	int						num_objects;
	int						object_index;
	IpT_Acl_Ext_Addr_Pair*	network_object_ptr;
	IpT_Acl_Ext_Protocol*	protocol_ptr;
	IpT_Acl_Ext_Port*		port_ptr; 	
	InetT_Addr_Family		addr_family;
	

	/* Check if this Object Group has sub-groups configured */
	FIN (ip_pix_object_group_has_sub_groups (obj_group_ptr));

	num_objects = prg_vector_size (object_group_ptr->object_vptr);
	for (object_index = 0; object_index < num_objects; object_index++)
		{
		switch (object_group_ptr->type)
			{
			case (IpC_Acl_Ext_Object_Group_Network):
				
				network_object_ptr = (IpT_Acl_Ext_Addr_Pair *) prg_vector_access (object_group_ptr->object_vptr, object_index);


				addr_family = inet_address_family_get (&network_object_ptr->network_address);


				if ((addr_family == InetC_Addr_Family_v4) ||
					(addr_family == InetC_Addr_Family_v4))
					continue;
				else if ((network_object_ptr->value.addr_info_ptr != OPC_NIL) && 
					(network_object_ptr->value.addr_info_ptr->type == IpC_Acl_Ext_Addr_Info_Object_Group))
					FRET (OPC_TRUE);	
				break;
				
			case (IpC_Acl_Ext_Object_Group_Protocol):
				protocol_ptr = (IpT_Acl_Ext_Protocol *) prg_vector_access (object_group_ptr->object_vptr, object_index);

				if (protocol_ptr->type == IpC_Acl_Ext_Protocol_Object_Group)
					FRET (OPC_TRUE);
				
				break;
				
			case (IpC_Acl_Ext_Object_Group_Service):
				port_ptr = (IpT_Acl_Ext_Port *) prg_vector_access (object_group_ptr->object_vptr, object_index);

				if (port_ptr->type == IpC_Acl_Ext_Port_Object_Group)
					FRET (OPC_TRUE);

				break;
				
			default:
				/* Shouldnt have come here */
				FRET (OPC_FALSE);
			}
		}

	/* None of the object configuration had sub-groups */
	FRET (OPC_FALSE);
	}

Boolean
ip_nat_is_on_client_side (IpT_Rte_Module_Data* iprmd_ptr)
	{
	FIN (ip_nat_is_on_client_side (iprmd_ptr));

	FRET (iprmd_ptr->nat_info_ptr->nat_on_client_side);	
	}
	
	
	
	
