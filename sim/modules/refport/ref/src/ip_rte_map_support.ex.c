/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/ip/ip_rte_map_support.ex.c (144780 bytes, 4224 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/****************************************/
/*      Copyright (c) 1986-2008		*/
/*      by OPNET Technologies, Inc.    	*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

#include	<opnet.h>
#include	<udp_dgram_sup.h>
#include	<tcp_seg_sup.h>
#include	<ip_addr_v4.h>
#include 	<string.h>
#include 	<oms_tan.h>
#include	<stdlib.h>
#include	<ip_notif_log_support.h>
#include	<ip_rte_support.h>
#include	<ip_rte_map_support.h>
#include	<ip_acl_support.h>
#include	<oms_string_support.h>
#include	<bgp.h>
#include	<ip_dgram_sup.h>
#include	<ip_addr_v4.h>
#include	<ctype.h>
#include 	<oms_sim_attr_cache.h>
#include	<prg_dl.h>

#define		MIN(_x,_y)				((_x)<(_y)? (_x):(_y))
#define		TRACE					(op_prg_odb_ltrace_active ("rte_policy")||op_prg_odb_ltrace_active ("rte_map"))

typedef DciT_Policy_Callback_Handle* (*RPL_Init_Func) (const char*, const char*, DciT_Policy_Set_Callback, DciT_Policy_Match_Callback);
typedef DciT_Policy_Ret_Code	(*RPL_Policy_Func) (DciT_Policy_Callback_Handle*, const char*, const char*, PrgT_List*, void*);			

/*********** Global Variables ***************/
const char* match_prop_array [] = 
	{"None", "IP Address", "AS Path", "Community", "AS Path Length", "MED", "Next Hop", "Origin", "Route Type",
 	 "Protocol", "Route Tag", "Metric", "LSA Type", "Packet Length", "Source IP Address", "Dest IP Address", 
	 "N/A", "Source Port", "Dest Port", "IP ToS", "IP Precedence", "Neighbor", "Interface", OPC_NIL, OPC_NIL, OPC_NIL,OPC_NIL, 
	 OPC_NIL, OPC_NIL, OPC_NIL, OPC_NIL, "Dest MAC", "DSCP", "Fragment Offset", "ICMP Code", "ICMP Type",
	 "Protocol", "Fragment Flags", "IP Options", "TCP Flags", "Keyword", "Port", "Source MAC"};

const char* match_cond_array [] = 
	{"Equals", "Contains", "Starts With", "Ends With", "Is One Of", "Is Not One Of", "Extended ACL", "AS Path List",
	 "Community List", "Prefix List", "Less Than", "Greater Than", "Not Equals", "Prefix Filter/Access List"};

const char* set_attr_array [] = 
	{"None", "Local Preference", "MED", "Metric", "Community", "Next Hop", "Origin", "Weight", "Route Tag",
	 "Interface Name", "IP Precedence", "IP ToS", "Source IP Address", "Dest IP Address", "Source Port", "Dest Port",
	 "Metric Type", "AS Path", "Metric (Eigrp)", "Default Next Hop", "Default Interface Name", "DSCP", OPC_NIL,
	 OPC_NIL, OPC_NIL, OPC_NIL, OPC_NIL, OPC_NIL, OPC_NIL, OPC_NIL, "Forwarding Class", "Loss Priority", "Policer",
	 "IpSec_sa", "Syslog", "Sample", "Count", "Log"};

const char* set_oper_array [] = 
	{"Set As", "Add to", "Subtract From", "Prepend"};

const char* term_action_array [] = {"Permit", "Deny", "Next Term", "Next Map", OPC_NIL, "Accept", "Discard", "Reject"};

const char* route_map_name_attr_name [IpC_Rte_Map_Num_Types] = {"Map Label", "Filter Name"};
const char* route_map_config_attr_name [IpC_Rte_Map_Num_Types] = {"Map Configuration", "Filter Configuration"};
const char* term_name_attr_name [IpC_Rte_Map_Num_Types] = {"Term", "Term Name"};

/* Pool and Categorized memory handles.		*/
static Cmohandle	ip_rte_map_filter_cmh;

/* Array of callbacks for route map match and set procedures.	*/
static IpT_Rte_Map_Entry_Match_Proc 	rte_map_match_proc_array [IPC_DYN_RTE_NUM];
static IpT_Rte_Map_Entry_Alter_Proc		rte_map_alter_proc_array [IPC_DYN_RTE_NUM];

/* Handle to be passed to DCI callback.	*/
static DciT_Policy_Callback_Handle*		rpl_callback_handle_ptr;

static RPL_Policy_Func		Ip_Rte_RPL_Policy_Apply;

/* RPL set and match procs.	*/
static DciT_Policy_Match_Callback		rpl_match_proc_array [IPC_DYN_RTE_NUM];
static DciT_Policy_Set_Callback			rpl_set_proc_array [IPC_DYN_RTE_NUM];

/* Procs to print contents of a route (for logging and debugging.	*/
static IpT_Rte_Entry_Print_Proc	rte_entry_print_proc [IPC_DYN_RTE_NUM];

/********* Internal Declarations ************/ 
static Compcode						ip_rte_map_support_string_decompose (char pdf_args [128], char value1_ptr [64], char value2_ptr [64]);
static IpT_Rte_Map_Entry*			ip_rte_map_construct (IpT_Rte_Module_Data* iprmd_ptr, Objid rte_map_objid, char* map_label, char* next_label, IpT_Rte_Map_Type rte_map_type);
static IpT_Rte_Map_Entry*			ip_rte_map_entry_create (const char* map_label, const char* next_label, int total_terms);
static void							ip_rte_map_entry_destroy (IpT_Rte_Map_Entry *rte_map_entry_ptr);
static void							ip_rte_map_term_destroy (IpT_Rte_Map_Term* rte_map_term_ptr);
static void							ip_rte_map_match_info_free (IpT_Rte_Map_Match_Info* PRG_ARG_UNUSED (match_info_ptr));
static void							ip_rte_map_set_info_free (IpT_Rte_Map_Set_Info* PRG_ARG_UNUSED (set_info_ptr));
static IpT_Rte_Map_Match_Info*		ip_rte_map_match_info_create (IpT_Rte_Module_Data* iprmd_ptr, Objid match_info_objid, int* valid_match_ptr, IpT_Rte_Map_Type rte_map_type);
static Compcode						ip_rte_map_ip_address_match_info_create (IpT_Rte_Module_Data* iprmd_ptr,
										IpT_Rte_Map_Match_Info* match_info_ptr, Objid match_row_objid, IpT_Rte_Map_Type rte_map_type);
static IpT_Address_And_Mask*		ip_rte_map_address_and_mask_string_parse (IpT_Rte_Map_Match_Info* match_info_ptr,
										Objid match_info_objid, IpT_Rte_Map_Type rte_map_type);
static IpT_Rte_Map_Value_Array		ip_rte_map_address_cattr_parse (IpT_Rte_Map_Match_Info* match_info_ptr,
										Objid match_row_objid);
static IpT_Rte_Map_Value_Array		ip_rte_map_filter_table_create (IpT_Rte_Module_Data* iprmd_ptr,
										IpT_Rte_Map_Match_Info* match_info_ptr, Objid match_row_objid, IpT_Rte_Map_Type rte_map_type);
static IpT_Rte_Map_Value_Array		ip_rte_map_match_value_array_create (Objid match_row_objid, IpT_Rte_Map_Match_Info* match_info_ptr, IpT_Rte_Map_Type rte_map_type);
static IpT_Rte_Map_Value_Array		ip_rte_map_match_value_string_parse (IpT_Rte_Map_Match_Info* match_info_ptr,
										char* match_value_str);
static IpT_Rte_Map_Value_Array		ip_rte_map_match_value_cattr_parse (IpT_Rte_Map_Match_Info* match_info_ptr,
										Objid match_value_objid);
static char*						ip_rte_map_filter_table_print (char* filter_table_str, IpT_Rte_Map_Value_Array* filter_table_ptr);
static IpT_Rte_Map_Set_Info*		ip_rte_map_set_info_create (IpT_Rte_Module_Data* iprmd_ptr, const char* rte_map_label_str, const char* term_str,
										Objid set_info_objid, int* valid_match_ptr, IpT_Rte_Map_Type rte_map_type);
static IpT_Rte_Map_Value_Array*		ip_rte_map_community_list_array_create (char* community_number_str, IpT_Rte_Module_Data* iprmd_ptr, Boolean* error_ptr);
static void							ip_rte_map_entry_print (IpT_Rte_Map_Entry* rte_map_entry_ptr);
static char*						ip_rte_map_set_value_print (char* set_value_str, IpT_Rte_Map_Set_Info* set_info_ptr);
static void							ip_rte_map_as_path_list_print (char* output_str, IpT_Rte_Map_AsPath_List* as_path_list_ptr);
static void							ip_rte_map_pmh_and_cmh_init (void);
static Boolean 						ip_rte_map_term_match (IpT_Rte_Map_Term* curr_term_ptr, void* rte_entry_ptr,  IpT_Acl_Table* as_path_table, IpT_Acl_Table* comm_table, 
										IpT_Acl_Table* acl_table, IpT_Acl_Table* prefix_table, IpT_Rte_Map_Entry_Match_Proc match_proc, IpT_Acl_Pre_Override* override);

static Boolean 						ip_rte_map_term_set (IpT_Rte_Map_Term* curr_term_ptr, void* rte_entry, IpT_Rte_Map_Entry_Alter_Proc alter_proc);
static Compcode						ip_rte_map_integer_list_string_parse (const char* integer_list_string,
										const char* separators, int* array_size_ptr, int** integer_array_ptr);
static void							ip_rte_map_integer_list_print (char* output_str, int* integer_array, int array_size,
										const char* separator_str);

static Boolean 						ip_rte_map_term_match_packet (IpT_Rte_Map_Term* curr_term_ptr, Packet* pkt_ptr, IpT_Acl_Table* acl_table,
										IpT_Rte_Map_Packet_Match_Proc packet_match_proc);
	
static Boolean 						ip_rte_map_term_set_packet (IpT_Rte_Map_Term* curr_term_ptr, Packet* pkt_ptr, 
										IpT_Rte_Map_Packet_Alter_Proc packet_alter_proc, IpT_Rte_Module_Data* iprmd_ptr,
										InetT_Address* next_hop_ptr, int* out_iface_ptr, IpT_Rte_Table_Lookup* rt_lookup_ptr, 
										char* rte_map_name, const char* iface_name_str);
static Boolean						ip_rte_map_acl_match (IpT_Pkt_Socket_Info* socket_info_ptr, IpT_Rte_Map_Match_Info* match_info_ptr);
static Boolean						ip_rte_map_addr_range_match (IpT_Pkt_Socket_Info* socket_info_ptr, IpT_Rte_Map_Match_Info* match_info_ptr);
static Boolean						ip_rte_map_addr_mask_array_match (IpT_Rte_Map_Value_Array* addr_mask_array, InetT_Address address);
static PrgT_Vector*					ip_rte_map_redist_proto_str_parse (char* proto_list_str);

static void				Ip_Rte_RPL_Print (IpT_Rte_RPL_Entry* rpl_entry_ptr);
static const char*		Ip_Rte_RPL_Info_Get (const char* string, PrgT_List** arg_lpptr);
static void				Ip_Rte_RPL_Init (void);	


/* Callbacks.	*/
EXTERN_C_BEGIN
int									ip_rte_map_addr_and_mask_prefix_len_compare_proc (const void* addr_mask1_ptr, const void* addr_mask2_ptr);
DciT_Policy_Ret_Code
Ip_Rte_RPL_Match (void* state, DciT_Policy_Property property, DciT_Policy_Match_Condition condition,
  PrgT_List* value_lptr);
DciT_Policy_Ret_Code
Ip_Rte_RPL_Set (void* state, DciT_Policy_Property property, DciT_Policy_Set_Operation operation,
  PrgT_List* value_lptr);
EXTERN_C_END

/******** Internal Functions ***************/
static IpT_Rte_Map_Entry*
ip_rte_map_construct (IpT_Rte_Module_Data* iprmd_ptr, Objid rte_map_objid,
	char* map_label, char* next_label, IpT_Rte_Map_Type rte_map_type)
	{
	Objid					term_objid, match_info_objid, set_info_objid;
	int						total_terms, ith_term;
	int						valid_terms = 0;
	IpT_Rte_Map_Entry*		rte_map_ptr;
	IpT_Rte_Map_Term*		rte_map_term_ptr;
	IpT_Rte_Map_Match_Info*	match_info_array;
	IpT_Rte_Map_Set_Info*	set_info_array;
	char					term_id [256];
	
	IpT_Rte_Map_Action		action 			= IpC_Rte_Map_No_Action;
	int						set_info_size	= 0;
	int						match_info_size = 0;
	
	/* This function will read the attributes for the route map under	   	*/
	/* the given compound attribute objid and return a Route Map pointer   	*/ 
	FIN (ip_rte_map_construct (IpT_Rte_Module_Data* iprmd_ptr, Objid rte_map_objid));
	
	/* Obtain the number of terms in the route map */
	total_terms = op_topo_child_count (rte_map_objid, OPC_OBJTYPE_GENERIC);
	
	if (total_terms > 0)
		{
		/* Create the route map entry and assign values, only if the terms */
		rte_map_ptr = ip_rte_map_entry_create (map_label, next_label, total_terms);
		}
	else
		{
		/* Route map without any terms. Ignore.					*/
		FRET (OPC_NIL);
		}
	
	/* Loop through each term and gather its match info, set info, and action */
	for (ith_term = 0; ith_term < total_terms; ith_term++)
		{
		/* Get the data for the ith_term */
		term_objid = op_topo_child (rte_map_objid, OPC_OBJTYPE_GENERIC, ith_term);
				
		op_ima_obj_attr_get (term_objid, "Action", &action);
		op_ima_obj_attr_get_str (term_objid, term_name_attr_name [rte_map_type], 256, term_id);
		
		/* Obtain the Match Info and Set Info attributes*/
		op_ima_obj_attr_get_objid (term_objid, "Match Info", &match_info_objid);
		match_info_array = ip_rte_map_match_info_create (iprmd_ptr, match_info_objid, &match_info_size, rte_map_type);

		/* Check if there are invalid match infos configured	*/
		/* and there is no single valid match info				*/
		if (match_info_size == -1)
			continue;
		
		op_ima_obj_attr_get_objid (term_objid, "Set Info", &set_info_objid);
		set_info_array = ip_rte_map_set_info_create (iprmd_ptr, map_label, term_id, set_info_objid,
			&set_info_size, rte_map_type);
		
		/* Check if there are invalid set infos configured		*/
		/* and there is no single valid set info				*/
		if (set_info_size < 0)
			{
			/* Free the match info array as this is not			*/
			/* required now and continue with next term			*/
			if (match_info_array != OPC_NIL)
				op_prg_mem_free (match_info_array);
						
			/* Reset the match info and set info counter		*/
			set_info_size 	= 0;
			match_info_size = 0;
			continue;
			}
		
		/* Create the term and get its attributes  				*/
		rte_map_term_ptr = (IpT_Rte_Map_Term *) op_prg_mem_alloc (sizeof (IpT_Rte_Map_Term));
		
		rte_map_term_ptr->action 			= action;
		rte_map_term_ptr->match_info_size 	= match_info_size;
		rte_map_term_ptr->set_info_size		= set_info_size;
		
		/* Valid route map term, set the attributes 			*/
		rte_map_term_ptr->term_name = (char *) op_prg_mem_alloc (sizeof (char) * (strlen (term_id) + 1));
		strcpy (rte_map_term_ptr->term_name, term_id);
		
		rte_map_term_ptr->match_info_array = match_info_array;
		rte_map_term_ptr->set_info_array = set_info_array;
		
		/* Now we have a valid term, enter this term into		*/
		/* the array of terms 									*/			
		rte_map_ptr->term_array [valid_terms++] = rte_map_term_ptr;
		
		/* Reset the match info and set info counter			*/
		set_info_size 	= 0;
		match_info_size = 0;
		}
	
	if (valid_terms > 0)
		{
		/* Give the route map the correct number of terms */
		/* only the valid terms, and return the route map */
		rte_map_ptr->term_size = valid_terms ;
		FRET (rte_map_ptr);
		}
	else
		{
		/* There are no valid terms, destroy the route map */
		ip_rte_map_entry_destroy (rte_map_ptr);
		FRET (OPC_NIL);
		}
	}


static IpT_Rte_Map_Entry*
ip_rte_map_entry_create (const char* map_label, const char* next_label, int total_terms)
	{
	IpT_Rte_Map_Entry*	rte_map_entry_ptr;
	
	/* Create the route map entry structure with space		*/
	/* for a predetermined number of terms in the route map */
	FIN (ip_rte_map_entry_create (char* map_label, char* next_label, int total_terms));
	
	/* Allocate the space for the route map entry */
	rte_map_entry_ptr = (IpT_Rte_Map_Entry *) op_prg_mem_alloc (sizeof (IpT_Rte_Map_Entry));
	
	/* Allocate the size and assign the label for the route map entry */
	rte_map_entry_ptr->label = (char *) op_prg_mem_alloc (sizeof (char) * (strlen (map_label) + 1));
	strcpy (rte_map_entry_ptr->label, map_label);
	
	/* Allocate the size and assign the next label for the route map entry */
	rte_map_entry_ptr->next_label = (char *) op_prg_mem_alloc (sizeof (char) * (strlen (next_label) + 1));
	strcpy (rte_map_entry_ptr->next_label, next_label);
	
	/* Allocate space for the route map terms */
	rte_map_entry_ptr->term_array = (IpT_Rte_Map_Term **) op_prg_mem_alloc (sizeof (IpT_Rte_Map_Term*) * total_terms);
	
	FRET (rte_map_entry_ptr);
	}

static void
ip_rte_map_entry_destroy (IpT_Rte_Map_Entry *rte_map_entry_ptr)
	{
	int	ith_term;
	
	/* Destroy the route map entry and free all the space allocated within */
	FIN (ip_rte_map_entry_destroy (IpT_Rte_Map_Entry *rte_map_entry_ptr));
	
	/* Only attempt to free the route map if it was created */
	if (rte_map_entry_ptr == OPC_NIL)
		{
		FOUT;
		}

	/* Free the label and next label */
	op_prg_mem_free (rte_map_entry_ptr->label);
	op_prg_mem_free (rte_map_entry_ptr->next_label);

	/* Free all the terms within the route map entry */
	for (ith_term = 0; ith_term < rte_map_entry_ptr->term_size; ith_term++)
		{
		/* Free the memory allocated to the ith term*/
		ip_rte_map_term_destroy (rte_map_entry_ptr->term_array [ith_term]);
		}

	/* Free the memory allocated to the array of	*/
	/* terms.										*/
	op_prg_mem_free (rte_map_entry_ptr->term_array);

	/* Free the memory allocated to the route map	*/
	/* structure itself.							*/
	op_prg_mem_free (rte_map_entry_ptr);

	/* Return.	*/
	FOUT;
	}

static void
ip_rte_map_term_destroy (IpT_Rte_Map_Term* rte_map_term_ptr)
	{
	int			ith_match;
	int			ith_set;

	/** Free the memory allocated to a term of a route map	**/

	FIN (ip_rte_map_term_destroy (rte_map_term_ptr));

	/* If the term is not valid, just return.		*/
	if (OPC_NIL == rte_map_term_ptr)
		{
		FOUT;
		}

	/* Go through each element of the match information	*/
	/* and free the memory allocated to it.				*/
	for (ith_match = 0; ith_match < rte_map_term_ptr->match_info_size; ith_match++)
		{
		/* Free the memory allocated to the ith match	*/
		/* statement.									*/
		ip_rte_map_match_info_free (rte_map_term_ptr->match_info_array + ith_match);
		}

	/* Free the memory allocated to the array of		*/
	/* match statements.								*/
	op_prg_mem_free (rte_map_term_ptr->match_info_array);

	/* Go through each set statement and free the		*/
	/* memory allocated to it.							*/
	for (ith_set = 0; ith_set < rte_map_term_ptr->set_info_size; ith_set++)
		{
		/* Free the memory allocated to the ith set		*/
		/* statement.									*/
		ip_rte_map_set_info_free (rte_map_term_ptr->set_info_array + ith_set);
		}

	/* Free the memory allocated to the set array		*/
	op_prg_mem_free (rte_map_term_ptr->set_info_array);

	/* Free the memory allocated to the term structure	*/
	op_prg_mem_free (rte_map_term_ptr);

	/* Return.	*/
	FOUT;
	}

static void
ip_rte_map_match_info_free (IpT_Rte_Map_Match_Info* PRG_ARG_UNUSED (match_info_ptr))
	{
	/** Free the memory allocted to the contents of a	**/
	/** route map match info structure. Note that this	**/
	/** function does not free the memory allocated to	**/
	/** the match info structure itself.				**/

	FIN (ip_rte_map_match_info_free (match_info_ptr));

	/* TODO: Call the appropriate free procs depending	*/
	/* on the match property/match condition.			*/
	
	FOUT;
	}

static void
ip_rte_map_set_info_free (IpT_Rte_Map_Set_Info* PRG_ARG_UNUSED (set_info_ptr))
	{
	/** Free the memory allocated to the contents of	**/
	/** a route map set info structure. Note that this	**/
	/** function does not free the memory allocated to	**/
	/** the set info strucutre itself. So calls like	**/
	/** ip_rte_map_set_info_free (&set_info) are OK.	**/

	FIN (ip_rte_map_set_info_free (set_info_ptr));

	/* TODO: Call the appropriate free proc depending on*/
	/* the set property/set operation.					*/

	FOUT;
	}

static IpT_Rte_Map_Match_Info*
ip_rte_map_match_info_create (IpT_Rte_Module_Data* iprmd_ptr, Objid match_info_objid,
	int* valid_match_ptr, IpT_Rte_Map_Type rte_map_type)
	{
	int						ith_match, total_matches;
	IpT_Rte_Map_Match_Info*	match_array; 
	IpT_Rte_Map_Match_Info*	match_info_ptr; 
	char					match_string [1024];
	Objid					ith_match_objid;
	Boolean					error;
	Objid					match_value_cattr_objid, match_value_row_objid;
	int						num_match_values;
	
	/* Create the match info array from the compound attribute */
	FIN (ip_rte_map_match_info_create (iprmd_ptr, match_info_objid));
	
	total_matches = op_topo_child_count (match_info_objid, OPC_OBJTYPE_GENERIC);
	*valid_match_ptr = 0;
	
	/* If there are no matches configured, return NIL to signify this */
	if (total_matches == 0)
		{
		FRET (OPC_NIL);
		}
	
	match_array = (IpT_Rte_Map_Match_Info *) op_prg_mem_alloc (sizeof (IpT_Rte_Map_Match_Info) * total_matches);
	
	/* Go through each Match setting and obtain the attributes */
	for (ith_match = 0; ith_match < total_matches; ith_match++)
		{
		/* Obtain the ith match info */
		ith_match_objid = op_topo_child (match_info_objid, OPC_OBJTYPE_GENERIC, ith_match);
		
		/* Get a handle to the structure in which the information is to be stored.	*/
		match_info_ptr = match_array + *valid_match_ptr;

		/* Read in the value for the Match Property.					*/
		op_ima_obj_attr_get (ith_match_objid, "Match Property", &(match_info_ptr->match_property));

		/* Read the condition to evaluate the Match Condition			*/
		op_ima_obj_attr_get (ith_match_objid, "Match Condition", &(match_info_ptr->match_condition));

		/* Unless 'Match Value' is a compound attribute, read in the	*/
		/* value for the value of the property to match.				*/
		if (IpC_Rte_Map_Type_Route_Map == rte_map_type)
			{
			op_ima_obj_attr_get_str (ith_match_objid, "Match Value", 1024, match_string);
			}
		else
			{
			/* Set the value string to an empty value.					*/
			match_string[0] = '\0';
			}
		
		/* Parse the match value string appropriately depending on the	*/
		/* values of the Match Property and Match Condition attributes	*/
		switch (match_info_ptr->match_property)
			{
			case IpC_Rte_Map_Match_Property_IpAddress:
			case IpC_Rte_Map_Match_Property_Next_Hop:
			case IpC_Rte_Map_Match_Property_Source_IpAddress:
			case IpC_Rte_Map_Match_Property_Dest_IpAddress:
			case IpC_Rte_Map_Match_Property_NA:
				if (OPC_COMPCODE_SUCCESS == ip_rte_map_ip_address_match_info_create
						(iprmd_ptr, match_info_ptr, ith_match_objid, rte_map_type))
					{
					(*valid_match_ptr)++;
					}
				else
					{
					/* There was an error in the match value specification	*/
					/* Write a log message.									*/
					ipnl_rte_map_invalid_match_value_log_write (match_info_objid,
						match_info_ptr->match_property, match_info_ptr->match_condition,
						match_string, rte_map_type);
					}
				break;

			case IpC_Rte_Map_Match_Property_Community:
				/* If the match property is Community and the condition is	*/
				/* not Equals or contains, set the condition to contains	*/
				/* and write a notification is the simulation log.			*/
				if ((match_info_ptr->match_condition != IpC_Rte_Map_Match_Condition_Equals) &&
					(match_info_ptr->match_condition != IpC_Rte_Map_Match_Condition_Contains) &&
					(match_info_ptr->match_condition != IpC_Rte_Map_Match_Condition_Comm_List))
					{
					/* The condition being used with the match property Community are unsupported 	*/
					/* Write a simulation log and do not enter this match clause into the term		*/
					ipnl_rte_map_invalid_match_combo (match_info_objid, IpC_Rte_Map_Match_Property_Community,
													match_info_ptr->match_condition, rte_map_type);
					continue;
					}
				
				/* The match value will be a space separated list of community*/
				/* list names. Call the function that will parse this information*/
				match_info_ptr->match_term.match_value_array = ip_rte_map_filter_table_create
					(iprmd_ptr, match_info_ptr, ith_match_objid, rte_map_type);

				/* Make sure there were no errors.								*/
				if (0 != match_info_ptr->match_term.match_value_array.num_entries)
					{
					(*valid_match_ptr)++;
					}
				else
					{
					/* There was an error in the match value specification	*/
					/* Write a log message.									*/
					ipnl_rte_map_invalid_match_value_log_write (match_info_objid,
						match_info_ptr->match_property, match_info_ptr->match_condition,
						match_string, rte_map_type);
					}
				break;

			case IpC_Rte_Map_Match_Property_AsPath:
				/* There are multiple match conditions possible.					*/
				switch (match_info_ptr->match_condition)
					{
					case IpC_Rte_Map_Match_Condition_Contains:
					case IpC_Rte_Map_Match_Condition_StartsWith:
					case IpC_Rte_Map_Match_Condition_EndsWith:
						/* The match value will be a single AS number.				*/
						match_info_ptr->match_term.match_int = oms_string_to_int
							(match_string, 0, IPC_MAX_AS_NUMBER, &error);

						/* Check for errors. 										*/
						if (!error)
							{
							/* Valid AS number specification.						*/
							(*valid_match_ptr)++;
							}
						else
							{
							/* Invalid AS number specification.						*/
							/* Write a log message.									*/
							ipnl_rte_map_invalid_match_value_log_write (match_info_objid,
								match_info_ptr->match_property, match_info_ptr->match_condition,
								match_string, rte_map_type);
							}

						break;
					/* Another valid option is to reference one or more AS path lists.	*/
					case IpC_Rte_Map_Match_Condition_Path_List:
						/* The match value will be a space/comma separated list of AS	*/
						/* path list names.												*/

						/* Call the function that will parse the string.				*/
						match_info_ptr->match_term.match_value_array = ip_rte_map_filter_table_create
							(iprmd_ptr, match_info_ptr, ith_match_objid, rte_map_type);

						/* Make sure there were no errors.								*/
						if (0 != match_info_ptr->match_term.match_value_array.num_entries)
							{
							(*valid_match_ptr)++;
							}
						else
							{
							/* There was an error in the match value specification	*/
							/* Write a log message.									*/
							ipnl_rte_map_invalid_match_value_log_write (match_info_objid,
								match_info_ptr->match_property, match_info_ptr->match_condition,
								match_string, rte_map_type);
							}
						break;
					default:
						/* Invalid match condition. Write a log message.			*/
						ipnl_rte_map_invalid_match_combo (match_info_objid,
							match_info_ptr->match_property, match_info_ptr->match_condition, rte_map_type);
						break;
					} /* End of switch (match_condition)	*/
				break;

			case IpC_Rte_Map_Match_Property_Route_Type:
				/* The route type can only be expressed as a string, only accept Equals */
				if (match_info_ptr->match_condition == IpC_Rte_Map_Match_Condition_Equals)
					{
					/* Store the route type as an integer depending on the string entered */
					if ((strcmp (match_string, "Internal") == 0) || (strcmp (match_string, "internal") == 0))
						{
						match_info_ptr->match_term.match_int = IpC_Rte_Map_Route_Type_Int;
						(*valid_match_ptr)++;
						}
					else if ((strcmp (match_string, "External") == 0) || (strcmp (match_string, "external") == 0))
						{
						match_info_ptr->match_term.match_int = IpC_Rte_Map_Route_Type_Ext;
						(*valid_match_ptr)++;
						}
					else
						{
						/* Need sim log message stating this string isn't recognized */
						}
					}
				else 
					{
					/* The match condition being used with Route Type is not supported, don't enter match clause */
					ipnl_rte_map_invalid_match_combo (match_info_objid, match_info_ptr->match_property,
													match_info_ptr->match_condition, rte_map_type);
					}
				break;

			case IpC_Rte_Map_Match_Property_Port:
			case IpC_Rte_Map_Match_Property_Source_Port:
			case IpC_Rte_Map_Match_Property_Dest_Port:
			case IpC_Rte_Map_Match_Property_Tos:
			case IpC_Rte_Map_Match_Property_Precedence:
			case IpC_Rte_Map_Match_Property_Dscp:
			case IpC_Rte_Map_Match_Property_Protocol:
				/* The only supported match condition is Equals.	*/
				if (match_info_ptr->match_condition == IpC_Rte_Map_Match_Condition_Equals)
					{
					/* The match value consists of multiple values	*/
					match_info_ptr->match_term.match_value_array = ip_rte_map_match_value_array_create
						(ith_match_objid, match_info_ptr, rte_map_type);

					/* Make sure there were no errors.							*/
					if (0 != match_info_ptr->match_term.match_value_array.num_entries)
						{
						(*valid_match_ptr)++;
						}
					else
						{
						/* There was an error in the match value specification	*/
						/* Write a log message.									*/
						ipnl_rte_map_invalid_match_value_log_write (match_info_objid,
							match_info_ptr->match_property, match_info_ptr->match_condition,
							match_string, rte_map_type);
						}
					}
				else
					{
					/* The match condition is not equals.						*/
					ipnl_rte_map_invalid_match_combo (match_info_objid, match_info_ptr->match_property,
													match_info_ptr->match_condition, rte_map_type);
					}
				break;

			case IpC_Rte_Map_Match_Property_Metric:
			case IpC_Rte_Map_Match_Property_Fragment_Offset:
				if (match_info_ptr->match_condition == IpC_Rte_Map_Match_Condition_Equals)
					{
					/* The metric is entered as an integer */
					match_info_ptr->match_term.match_int = atoi (match_string);
					(*valid_match_ptr)++;
					}
				else
					{
					/* The match condition being used with Metric is not supported, don't enter match clause */
					ipnl_rte_map_invalid_match_combo (match_info_objid, match_info_ptr->match_property,
													match_info_ptr->match_condition, rte_map_type);
					}
				break;

			case IpC_Rte_Map_Match_Property_Packet_Length:
				if ((match_info_ptr->match_condition == IpC_Rte_Map_Match_Condition_Equals) ||
					(match_info_ptr->match_condition == IpC_Rte_Map_Match_Condition_Less_Than) ||
					(match_info_ptr->match_condition == IpC_Rte_Map_Match_Condition_Greater_Than))
					{
					/* Make sure that the match string is valid							*/ 
					if ((atoi (match_string)) == 0)
						{
						/* Write a sim log that the configuration is not correct so the */
						/* match clause will be ignored									*/
						ipnl_rte_map_invalid_match_info_log_write (match_info_objid, match_info_ptr->match_property, 
							match_info_ptr->match_condition, match_string, rte_map_type);
						}
					else
						{
						/* The Packet Length is entered as an integer */
						match_info_ptr->match_term.match_int = atoi (match_string);
						(*valid_match_ptr)++;
						}
					}
				else
					{
					/* The match condition being used with Metric is not supported, don't enter match clause */
					ipnl_rte_map_invalid_match_combo (match_info_objid, IpC_Rte_Map_Match_Property_Packet_Length,
													match_info_ptr->match_condition, rte_map_type);
					}
				break;

			case IpC_Rte_Map_Match_Property_Redist_Protocol:
				/* TODO: Handle invalid combinations of property and condition.	*/
				match_info_ptr->match_term.match_value_array = ip_rte_map_match_value_array_create
						(ith_match_objid, match_info_ptr, rte_map_type);
				(*valid_match_ptr)++;
				break;
	
		
			default:
				/* For firewall filters, the match value would not have been read in.	*/
				/* Read the first row.													*/
				if (IpC_Rte_Map_Type_Firewall_Filter == rte_map_type)
					{
					op_ima_obj_attr_get_objid (ith_match_objid, "Match Value(s)", &match_value_cattr_objid);

					/* Get the number of rows.											*/
					num_match_values = op_topo_child_count (match_value_cattr_objid, OPC_OBJTYPE_GENERIC);

					/* Get the object ID of the first row if it exists.					*/
					if (num_match_values > 0)
						{
						match_value_row_objid = op_topo_child (match_value_cattr_objid, OPC_OBJTYPE_GENERIC, 0);

						/* Read the match value.										*/
						op_ima_obj_attr_get_str (match_value_row_objid, "Value", 1204, match_string);

						/* If there are more rows, add an ellipsis.						*/
						if (num_match_values > 1)
							{
							strcat (match_string, "...");
							}
						}
					}
					/* Unsupported Match property.											*/
					ipnl_rte_map_invalid_match_prop (iprmd_ptr->node_id, match_info_objid,
						match_info_ptr->match_property, match_info_ptr->match_condition, match_string,
						rte_map_type);
				break;
			}
		}
	
	/* Now that all the match conditions have been read, make sure there is at least one valid set */
	if (*valid_match_ptr > 0)
		{
		/* There are valid matches, return the match array */
		FRET (match_array);
		}
	else
		{
		/* There are matches configured, but none of them is valid,		*/
		/* Set valid_match to -1 to signify this 						*/
		*valid_match_ptr = -1;
		
		/* There are no valid matches, destroy the array and return NIL */
		op_prg_mem_free (match_array);
		FRET (OPC_NIL);
		}
	}

static Compcode
ip_rte_map_ip_address_match_info_create (IpT_Rte_Module_Data* iprmd_ptr,
	IpT_Rte_Map_Match_Info* match_info_ptr, Objid match_row_objid, IpT_Rte_Map_Type rte_map_type)
	{
	Compcode			status;
	/** Parses the information specified in a row of the Match Info		**/
	/** attribute whose Match Property is set to IP Address.			**/

	FIN (ip_rte_map_ip_address_match_info_create (iprmd_ptr, match_info_ptr, match_value));

	switch (match_info_ptr->match_condition)
		{
		case IpC_Rte_Map_Match_Condition_Equals:
		case IpC_Rte_Map_Match_Condition_Not_Equals:
			/* The Match property NA is reserved for use w/ extended	*/
			/* ACLs in the data plane. So the match condition Equals and*/
			/* and Not Equals cannot be used with it.					*/
			if (IpC_Rte_Map_Match_Property_NA == match_info_ptr->match_property)
				{
				ipnl_rte_map_invalid_match_combo (op_topo_parent (match_row_objid),
					match_info_ptr->match_property, match_info_ptr->match_condition, rte_map_type);
				status = OPC_COMPCODE_FAILURE;
				}
			else
				{
				/* Check the type of route map. If it a normal route map,	*/
				/* the match value will be a string of the form				*/
				/* <network address> <mask>									*/
				if (IpC_Rte_Map_Type_Route_Map == rte_map_type)
					{
					/* Parse the Match Value string to extract the address and	*/
					/* subnet mask.												*/
					match_info_ptr->match_term.match_value_array.num_entries = 1;
					match_info_ptr->match_term.match_value_array.value_array.match_address =
						ip_rte_map_address_and_mask_string_parse (match_info_ptr, match_row_objid, rte_map_type);
					}
				else
					{
					/* The match value is a compound attribute.				*/
					match_info_ptr->match_term.match_value_array = ip_rte_map_address_cattr_parse
						(match_info_ptr, match_row_objid);
					}

				/* Make sure the match value was specified correctly.		*/
				status = (OPC_NIL != match_info_ptr->match_term.match_value_array.value_array.match_address) ? OPC_COMPCODE_SUCCESS : OPC_COMPCODE_FAILURE;
				}
			break;

		case IpC_Rte_Map_Match_Condition_Ext_Acl:
		case IpC_Rte_Map_Match_Condition_Prefix_List:
		case IpC_Rte_Map_Match_Condition_Pre_or_Acc_List:
			/* The match value is a comma separated list of Prefix		*/
			/* Filter or ACL names.										*/
			match_info_ptr->match_term.match_value_array = ip_rte_map_filter_table_create
				(iprmd_ptr, match_info_ptr, match_row_objid, rte_map_type);

			/* Make sure the match value was specified correctly.		*/
			status = (0 != match_info_ptr->match_term.match_value_array.num_entries) ? OPC_COMPCODE_SUCCESS : OPC_COMPCODE_FAILURE;
			break;

		default:
			/* Invalid Match Condition.									*/
			/* Write a sim log for invalid condition				*/
			ipnl_rte_map_invalid_match_combo (op_topo_parent (match_row_objid), match_info_ptr->match_property,
											match_info_ptr->match_condition, rte_map_type);
			status = OPC_COMPCODE_FAILURE;
			break;
		}

	FRET (status);
	}

static IpT_Address_And_Mask*
ip_rte_map_address_and_mask_string_parse (IpT_Rte_Map_Match_Info* match_info_ptr,
	Objid match_row_objid, IpT_Rte_Map_Type rte_map_type)
	{
	char					addr_str [64], mask_str [64];
	IpT_Address				address, mask;
	IpT_Address_And_Mask*	addr_mask_ptr;
	char					address_mask_str [128];
	Objid					match_value_objid;

	/** The given string will be of the format <ip address> <subnet mask>	**/
	/** Extract the IP Address and subnet mask from the string.				**/

	FIN (ip_rte_map_address_and_mask_string_parse (address_mask_str, match_row_objid, rte_map_type));

	/* Read the Match value string.											*/
	if (IpC_Rte_Map_Type_Route_Map == rte_map_type)
		{
		op_ima_obj_attr_get_str (match_row_objid, "Match Value", 128, address_mask_str);
		}
	else
		{
		/* For firewall filters Match value is a compound attribute.		*/
		op_ima_obj_attr_get_objid (match_row_objid, "Match Value(s)", &match_value_objid);

		/* There should be only one row										*/
		if (op_topo_child_count (match_value_objid, OPC_OBJTYPE_GENERIC) != 1)
			{
			/* Write a log message.											*/
			ipnl_rte_map_invalid_match_info_log_write (op_topo_parent (match_row_objid),
				match_info_ptr->match_property, match_info_ptr->match_condition, 
				"", rte_map_type);

			/* Return NIL to indicate that the parsing failed.				*/
			FRET (OPC_NIL);
			}

		/* Get the objid of the only row.									*/
		match_value_objid = op_topo_child (match_value_objid, OPC_OBJTYPE_GENERIC, 0);

		/* Read the match value string.										*/
		op_ima_obj_attr_get_str (match_value_objid, "Value", 128, address_mask_str);
		}

	/* Separate the address and mask strings.								*/
	if (ip_rte_map_support_string_decompose (address_mask_str, addr_str, mask_str) == OPC_COMPCODE_SUCCESS)
		{
		/* Both the IP Address and the mask fields are specified.			*/

		/* Make sure that the IP address configured is a valid IP address	*/ 
		if ((ip_address_string_test(addr_str) == OPC_FALSE) ||
			(ip_address_string_test(mask_str) == OPC_FALSE))
			{
			/* Write a sim log that the configuration is not correct so the */
			/* match clause will be ignored									*/
			ipnl_rte_map_invalid_match_info_log_write (op_topo_parent (match_row_objid),
				match_info_ptr->match_property, match_info_ptr->match_condition, address_mask_str, rte_map_type);
							
			/* Return NIL to indicate that the parsing failed.				*/
			addr_mask_ptr = OPC_NIL;
			}
		else
			{
			/* The address and mask are valid.								*/
			address = ip_address_create (addr_str);
			mask = ip_address_create (mask_str);
			/* Allocate enough memory to hold the address and mask.			*/
			addr_mask_ptr = (IpT_Address_And_Mask*) op_prg_mem_alloc (sizeof (IpT_Address_And_Mask));
			/* Store the address and mask.									*/
			addr_mask_ptr->address_range.address = address;
			addr_mask_ptr->address_range.subnet_mask = mask;
			/* If the match condition is Not equals, set the except flag.	*/
			addr_mask_ptr->except = (Boolean) (match_info_ptr->match_condition == IpC_Rte_Map_Match_Condition_Not_Equals);
			}
		}
	else
		{
		/* Only the address field is specified.								*/

		/* Make sure that the IP address configured is a valid IP address	*/ 
		if (ip_address_string_test (address_mask_str) == OPC_FALSE)
			{
			/* Write a sim log that the configuration is not correct so the */
			/* match clause will be ignored									*/
			ipnl_rte_map_invalid_match_info_log_write (op_topo_parent (match_row_objid),
				match_info_ptr->match_property, match_info_ptr->match_condition, address_mask_str, rte_map_type);

			/* Return NIL to indicate that the parsing failed.				*/
			addr_mask_ptr = OPC_NIL;
			}
		else
			{
			/* The specified address is valid.								*/
			address = ip_address_create (address_mask_str);

			/* Use the default mask.										*/
			mask = ip_default_smask_create (address);
			/* Allocate enough memory to hold the address and mask.			*/
			addr_mask_ptr = (IpT_Address_And_Mask*) op_prg_mem_alloc (sizeof (IpT_Address_And_Mask));
			/* Store the address and mask.									*/
			addr_mask_ptr->address_range.address = address;
			addr_mask_ptr->address_range.subnet_mask = mask;
			/* If the match condition is Not equals, set the except flag.	*/
			addr_mask_ptr->except = (Boolean) (match_info_ptr->match_condition == IpC_Rte_Map_Match_Condition_Not_Equals);
			}
		}

	/* Return the addr_mask_ptr.											*/
	FRET (addr_mask_ptr);
	}

static IpT_Rte_Map_Value_Array
ip_rte_map_address_cattr_parse (IpT_Rte_Map_Match_Info* PRG_ARG_UNUSED (match_info_ptr),
	Objid match_row_objid)
	{
	Objid		match_value_objid;
	int			i, num_match_values;
	Objid		ith_row_objid;
	char		ith_addr_str [128];
	IpT_Rte_Map_Value_Array	match_value_array;
	IpT_Address	wildcard, mask, address;
	int			prefix_length;
	char		*slash_ptr, *wildcard_str, *except_ptr;
	Boolean		error;

	/** Parse the Match Value compound attribute containing addresses.		**/
	/** Each row is of the format.											**/
	/** <address>[/<wild card | prefix length>][ except]					**/

	FIN (ip_rte_map_address_cattr_parse (match_info_ptr, match_row_objid));

	/* Get the objid of the match value compound attribute.					*/
	op_ima_obj_attr_get_objid (match_row_objid, "Match Value(s)", &match_value_objid);

	/* Get the number of rows under Match Value.							*/
	num_match_values = op_topo_child_count (match_value_objid, OPC_OBJTYPE_GENERIC);

	/* Allocate enough memory to hold all the addresses.					*/
	match_value_array.value_array.match_address = (IpT_Address_And_Mask*)
		op_prg_mem_alloc (num_match_values * sizeof (IpT_Address_And_Mask));

	/* Initialize the number of entries to 0.								*/
	match_value_array.num_entries = 0;

	/* Loop through all the rows.											*/
	for (i = 0; i < num_match_values; i++)
		{
		/* Get the ith row objid.											*/
		ith_row_objid = op_topo_child (match_value_objid, OPC_OBJTYPE_GENERIC, i);

		/* Get the ith address specification.								*/
		op_ima_obj_attr_get_str (ith_row_objid, "Value", 128, ith_addr_str);

		/* Look for an except clause.										*/
		except_ptr = strstr (ith_addr_str, "except");

		if (NULL != except_ptr)
			{
			/* Set the except flag.											*/
			match_value_array.value_array.match_address[match_value_array.num_entries].except = OPC_TRUE;

			/* Remove the except statement from the string.					*/
			*except_ptr = '\0';
			}
		else
			{
			/* No except clause. Reset the except flags.					*/
			match_value_array.value_array.match_address[match_value_array.num_entries].except = OPC_FALSE;
			}

		/* Look for the slash character.									*/
		slash_ptr = strchr (ith_addr_str, '/');

		/* If a slash character is present, get the prefix length/wildcard	*/
		if (NULL != slash_ptr)
			{
			/* The wildcard follows the / character.						*/
			wildcard_str = slash_ptr + 1;

			/* To figure out if a wild card or a prefix is used, look for a .*/
			if (NULL != strchr (wildcard_str, '.'))
				{
				wildcard = ip_address_create (wildcard_str);

				/* Check for errors.										*/
				if (ip_address_equal (IPC_ADDR_INVALID, wildcard))
					{
					continue;
					}

				/* The mask is the complement of the wildcard.				*/
				mask = ip_address_complement (wildcard);
				}
			else
				{
				/* A prefix length has been specified.						*/
				prefix_length = oms_string_to_int (wildcard_str, 0, IPC_ADDR_STR_LEN, &error);

				/* Check for errors.										*/
				if (error)
					{
					continue;
					}

				/* Conver the prefix length to a mask.						*/
				mask = ip_smask_from_length_create (prefix_length);
				}

			/* Replace the '/' with a null character to isolate the address.*/
			*slash_ptr = '\0';
			}
		else
			{
			/* No slash character. The prefix length/wildcard was not		*/
			/* specified. Assume a /32 mask.								*/
			mask = ip_address_copy (IpI_Broadcast_Addr);
			}

		/* Convert the string to an address.								*/
		address = ip_address_create (ith_addr_str);

		/* Check for errors.												*/
		if (ip_address_equal (IPC_ADDR_INVALID, address))
			{
			continue;
			}

		/* Store the address and mask.										*/
		match_value_array.value_array.match_address[match_value_array.num_entries].address_range.address = address;
		match_value_array.value_array.match_address[match_value_array.num_entries].address_range.subnet_mask = mask;
		
		/* Increment the number of valid entries.							*/
		match_value_array.num_entries++;
		}

	/* Make sure that we have at least one valid entry.						*/
	if (0 == match_value_array.num_entries)
		{
		op_prg_mem_free (match_value_array.value_array.match_address);
		match_value_array.value_array.match_address = OPC_NIL;
		}
	else if (match_value_array.num_entries > 1)
		{
		/* We need to sort the entries in decresing order of prefix			*/
		/* length.															*/
		qsort (match_value_array.value_array.match_address, match_value_array.num_entries,
			sizeof (IpT_Address_And_Mask), ip_rte_map_addr_and_mask_prefix_len_compare_proc);
		}

	FRET (match_value_array);
	}

int
ip_rte_map_addr_and_mask_prefix_len_compare_proc (const void* addr_mask1_ptr, const void* addr_mask2_ptr)
	{
	IpT_Address					mask1, mask2;

	/** Compare two IpT_Address_And_Mask structures and return				**/
	/** -1, if addr_mask1_ptr has a longer prefix length					**/
	/** +1, if addr_mask2_ptr has a longer prefix length					**/
	/**  0, if the prefix lengths are equal.								**/

	FIN (ip_rte_map_addr_and_mask_prefix_len_compare_proc (addr_mask1_ptr, addr_mask2_ptr));

	/* To compare prefix lengths, compare the masks themselves, if the mask	*/
	/* value is greater, it has the longer prefix length.					*/
	mask1 = ((IpT_Address_And_Mask*) addr_mask1_ptr)->address_range.subnet_mask;
	mask2 = ((IpT_Address_And_Mask*) addr_mask2_ptr)->address_range.subnet_mask;

	if (mask1 > mask2)
		{
		/* mask 1 is longer. So it should be closer to the top of the array	*/
		/* return -1.														*/
		FRET (-1);
		}
	else if (mask2 > mask1)
		{
		/* mask 2 is longer. So it should be closer to the top of the array	*/
		/* return +1.														*/
		FRET (+1);
		}
	else
		{
		/* The mask lengths are equal. Return 0.							*/
		FRET (0);
		}
	}

static IpT_Rte_Map_Value_Array
ip_rte_map_filter_table_create (IpT_Rte_Module_Data* iprmd_ptr,
	IpT_Rte_Map_Match_Info* match_info_ptr, Objid match_row_objid, IpT_Rte_Map_Type rte_map_type)
	{
	List*							filter_name_str_lptr;
	int								i, num_filters;
	IpT_Rte_Map_Value_Array			filter_table;
	IpT_Rte_Map_Filter_Table_Entry*	ith_filter_ptr;
	char*							ith_filter_name;
	OpT_uInt32						filter_types;
	IpT_Acl_List*					filter_ptr;
	char							match_value [512];
	Objid							match_value_objid, match_value_row_objid;

	/** Parse the comma separated list of Prefix list, ACL, AS Path List or **/
	/** Community list.														**/
	
	FIN (ip_rte_map_filter_table_create (iprmd_ptr, match_info_ptr, match_row_objid, ...));

	/* The match value consists of a list of strings. In the case of route	*/
	/* maps the list will be a space separated list of filter names. In the	*/
	/* case of firewall filter, the match value attribute will be a compound*/
	/* attribute with a filter name in each row. Parse the match value		*/
	/* into a list of strings.												*/
	if (IpC_Rte_Map_Type_Route_Map == rte_map_type)
		{
		/* Match value is a space separated list of filter names.			*/
		op_ima_obj_attr_get_str (match_row_objid, "Match Value", 512, match_value);

		/* Use op_prg_str_decomp to decompose the string.					*/
		filter_name_str_lptr = op_prg_str_decomp (match_value, ", ");

		/* Find out the number of filters.									*/
		num_filters = op_prg_list_size (filter_name_str_lptr);
		}
	else
		{
		/* This is a firewall filter. Match Value is a compound attribute	*/
		op_ima_obj_attr_get_objid (match_row_objid, "Match Value(s)", &match_value_objid);

		/* Get the number of rows.											*/
		num_filters = op_topo_child_count (match_value_objid, OPC_OBJTYPE_GENERIC);

		/* Create a list to host the filter names.							*/
		filter_name_str_lptr = op_prg_list_create ();

		/* Read in the rows and store them in the list.						*/
		for (i = 0; i < num_filters; i++)
			{
			/* Get the objid of the ith row.								*/
			match_value_row_objid = op_topo_child (match_value_objid, OPC_OBJTYPE_GENERIC, i);

			/* Read the filter name specified in the ith row.				*/
			op_ima_obj_attr_get_str (match_value_row_objid, "Value", 512, match_value);

			/* Insert it into the list.										*/
			op_prg_list_insert (filter_name_str_lptr, prg_string_copy (match_value), OPC_LISTPOS_TAIL);
			}
		}

	/* If no filters were specified. Return NIL.							*/
	if (0 == num_filters)
		{
		op_prg_list_free (filter_name_str_lptr);
		op_prg_mem_free (filter_name_str_lptr);
		filter_table.num_entries = 0;

		FRET (filter_table);
		}

	/* Allocate enough memory for the filter array.							*/
	filter_table.value_array.filter_array = (IpT_Rte_Map_Filter_Table_Entry*) prg_cmo_alloc
		(ip_rte_map_filter_cmh, num_filters * sizeof (IpT_Rte_Map_Filter_Table_Entry));
	
	/* Initialize the number of entries to 0. It will be incremented for	*/
	/* each valid entry.													*/
	filter_table.num_entries = 0;

	/* The type of filter that we should be looking for depends on the		*/
	/* match property.														*/
	switch (match_info_ptr->match_property)
		{
		case IpC_Rte_Map_Match_Property_AsPath:
			/* The individual names should be AS path list names.			*/
			filter_types = IPC_ACL_TYPE_AS;

			break;

		case IpC_Rte_Map_Match_Property_Community:
			/* The individual strings should be community list names.		*/
			filter_types = IPC_ACL_TYPE_COMM;

			break;

		default:
			/* Match property is some kind of address. IP Address, Next Hop	*/
			/* Source IP Address, Dest IP Address or N/A.					*/

			/* The individual strings can either be Extended ACL names, 	*/
			/* standard ACL names or prefix filter names.					*/
			filter_types = IPC_ACL_TYPE_ALL_EXT | IPC_ACL_TYPE_ALL_PRE | IPC_ACL_TYPE_STD;

			break;
		}

	/* Loop through the list of filter names.								*/
	for (i = 0; i < num_filters; i++)
		{
		/* Get a pointer to the structure in which the corresponding		*/
		/* information is to be stored.										*/
		ith_filter_ptr = filter_table.value_array.filter_array + filter_table.num_entries;

		/* Access the ith entry from the list.								*/
		ith_filter_name = (char*) op_prg_list_remove (filter_name_str_lptr, OPC_LISTPOS_HEAD);

		/* Store a handle the filter name. This is used only for debugging	*/
		/* purposes only.													*/
		ith_filter_ptr->filter_name = ith_filter_name;

		/* Remove trailing and leading spaces.								*/
		oms_string_leading_and_trailing_spaces_remove (ith_filter_name);

		/* Look for a filter with the specified name.						*/
		filter_ptr = Inet_Acl_Filter_Get (iprmd_ptr, ith_filter_name, filter_types);

		/* Make sure that the lookup was successful.						*/
		if (OPC_NIL != filter_ptr)
			{
			/* We found a match. Populate the fields in the structure.		*/
			ith_filter_ptr->filter_ptr = filter_ptr;

			/* Increment the number of valid entries.						*/
			++(filter_table.num_entries);
			}
		else
			{
			/* We did not find a match. Write a log message.				*/
			ipnl_rte_map_invalid_filter_in_match_info_log_write (op_topo_parent (match_row_objid),
				ith_filter_name, rte_map_type);

			/* Free the memory allocated to the filter name.			*/
			op_prg_mem_free (ith_filter_name);
			}
		}

	/* Free the memory allocated to the list of strings. No need to call	*/
	/* op_prg_list_free becauase the list will be empty by now.				*/
	op_prg_mem_free (filter_name_str_lptr);

	/* If there were no valid entries, free the memory allocated to the		*/
	/* table and return NIL.												*/
	if (0 == filter_table.num_entries)
		{
		prg_mem_free (filter_table.value_array.filter_array);
		}

	FRET (filter_table);
	}

static IpT_Rte_Map_Value_Array
ip_rte_map_match_value_array_create (Objid match_row_objid,
	IpT_Rte_Map_Match_Info* match_info_ptr, IpT_Rte_Map_Type rte_map_type)
	{
	IpT_Rte_Map_Value_Array		match_value_array;
	char						match_value_str [512];
	Objid						match_value_objid;

	/** The match property is port, dscp or protocol. For normal route	**/
	/** maps the match value will be a space separated list of number	**/
	/** ranges, while for firewall filters, the match value will be a	**/
	/** compound attribute each row of which is a number range.			**/

	FIN (ip_rte_map_match_value_array_create (match_row_objid, match_info_ptr, ...));

	/* Check the route map type.										*/
	if (IpC_Rte_Map_Type_Route_Map == rte_map_type)
		{
		/* Match value is a simple string.								*/
		op_ima_obj_attr_get_str (match_row_objid, "Match Value", 512, match_value_str);

		/* Parse the string.											*/
		match_value_array = ip_rte_map_match_value_string_parse (match_info_ptr, match_value_str);
		}
	else
		{
		/* Firewall filter. Match value is a compound attribute.		*/
		op_ima_obj_attr_get_objid (match_row_objid, "Match Value(s)", &match_value_objid);

		/* Parse the compound attribute.								*/
		match_value_array = ip_rte_map_match_value_cattr_parse (match_info_ptr, match_value_objid);
		}

	/* Return the structure created.									*/
	FRET (match_value_array);
	}

static IpT_Rte_Map_Value_Array
ip_rte_map_match_value_string_parse (IpT_Rte_Map_Match_Info* match_info_ptr,
	char* match_value_str)
	{
	PrgT_Vector*			value_vector;
	IpT_Rte_Map_Value_Array	value_array;
	int						i;
	OmsT_Sv_Range_Spec*		ith_range_spec;

	/** The match value is a space separted list of number ranges. Parse**/
	/** the string.														**/

	FIN (ip_rte_map_match_value_string_parse (match_info_ptr, match_value_str));

	/* Call the appropriate function based on the match property.		*/
	switch (match_info_ptr->match_property)
		{
		case IpC_Rte_Map_Match_Property_Source_Port:
		case IpC_Rte_Map_Match_Property_Dest_Port:
		case IpC_Rte_Map_Match_Property_Port:
			/* Parse the string into a vector.							*/
			value_vector = oms_sv_port_range_list_parse (match_value_str);
			break;

		case IpC_Rte_Map_Match_Property_Protocol:
			/* Parse the string into a vector.							*/
			value_vector = oms_sv_protocol_range_list_parse (match_value_str);
			break;

		case IpC_Rte_Map_Match_Property_Dscp:
			/* Parse the string into a vector.							*/
			value_vector = oms_sv_dscp_range_list_parse (match_value_str);
			break;

		case IpC_Rte_Map_Match_Property_Tos:
			/* Parse the string into a vector.							*/
			value_vector = oms_sv_tos_range_list_parse (match_value_str);
			break;

		case IpC_Rte_Map_Match_Property_Precedence:
			/* Parse the string into a vector.							*/
			value_vector = oms_sv_precedence_range_list_parse (match_value_str);
			break;

		case IpC_Rte_Map_Match_Property_Redist_Protocol:
			/* Parse the string into a vector.							*/
			value_vector = ip_rte_map_redist_proto_str_parse (match_value_str);
			break;

		default:
			/* Should not occur.										*/
			value_vector = PRGC_NIL;
			break;
		}

	/* Check for errors.												*/
	if (PRGC_NIL == value_vector)
		{
		value_array.num_entries = 0;
		value_array.value_array.number_range_array = OPC_NIL;
		FRET (value_array);
		}

	/* Convert the vector into an array.								*/
	value_array.num_entries = prg_vector_size (value_vector);
	value_array.value_array.number_range_array = (OmsT_Sv_Range*)
		op_prg_mem_alloc (value_array.num_entries * sizeof (OmsT_Sv_Range));
	
	/* Loop through the vector and move each element to the array.		*/
	for (i = 0; i < value_array.num_entries; i++)
		{
		/* Access the ith entry.										*/
		ith_range_spec = (OmsT_Sv_Range_Spec*) prg_vector_access (value_vector, i);

		/* Store the contents in the array.								*/
		value_array.value_array.number_range_array [i] = ith_range_spec->number_range;
		}
		
	/* Free the memory allocated to the vector.							*/
	prg_vector_destroy (value_vector, PRGC_TRUE);

	/* Return the value array.											*/
	FRET (value_array);
	}

static IpT_Rte_Map_Value_Array
ip_rte_map_match_value_cattr_parse (IpT_Rte_Map_Match_Info* match_info_ptr,
	Objid match_value_objid)
	{
	IpT_Rte_Map_Value_Array	match_value_array;
	int						i, num_rows;
	char					ith_value_str [64];
	Objid					ith_row_objid;

	/** Each row of the match value compound attribute is a number range.	**/
	/** Read the contents into an array.									**/

	FIN (ip_rte_map_match_value_cattr_parse (match_info_ptr, match_value_objid));

	/* Get the number of rows.												*/
	num_rows = op_topo_child_count (match_value_objid, OPC_OBJTYPE_GENERIC);

	/* Initialize the number of valid entries to 0.							*/
	match_value_array.num_entries = 0;

	/* If the number of rows is 0, return.									*/
	if (0 == num_rows)
		{
		match_value_array.value_array.number_range_array = OPC_NIL;
		FRET (match_value_array);
		}

	/* Allocate enough memory to hold all values.							*/
	match_value_array.value_array.number_range_array = (OmsT_Sv_Range*)
		op_prg_mem_alloc (num_rows * sizeof (OmsT_Sv_Range));

	/* Loop through each row and parse the value specified.					*/
	for (i = 0; i < num_rows; i++)
		{
		/* Get the objid of the ith row.									*/
		ith_row_objid = op_topo_child (match_value_objid, OPC_OBJTYPE_GENERIC, i);

		/* Get the value specified.											*/
		op_ima_obj_attr_get_str (ith_row_objid, "Value", 64, ith_value_str);

		/* Call the appropriate function to convert the string to a value	*/
		switch (match_info_ptr->match_property)
			{
			case IpC_Rte_Map_Match_Property_Source_Port:
			case IpC_Rte_Map_Match_Property_Dest_Port:
			case IpC_Rte_Map_Match_Property_Port:
				match_value_array.value_array.number_range_array [match_value_array.num_entries] =
					oms_sv_port_range_parse (ith_value_str);
				break;

			case IpC_Rte_Map_Match_Property_Protocol:
				match_value_array.value_array.number_range_array [match_value_array.num_entries] =
					oms_sv_protocol_range_parse (ith_value_str);
				break;

			case IpC_Rte_Map_Match_Property_Dscp:
				match_value_array.value_array.number_range_array [match_value_array.num_entries] =
					oms_sv_dscp_range_parse (ith_value_str);
				break;

			case IpC_Rte_Map_Match_Property_Tos:
				match_value_array.value_array.number_range_array [match_value_array.num_entries] =
					oms_sv_tos_range_parse (ith_value_str);
				break;

			case IpC_Rte_Map_Match_Property_Precedence:
				match_value_array.value_array.number_range_array [match_value_array.num_entries] =
					oms_sv_precedence_range_parse (ith_value_str);
				break;

			default:
				/* Should not occur.										*/
				match_value_array.value_array.number_range_array [match_value_array.num_entries] =
					oms_sv_range_invalid;
				break;
			}

		/* Unless the specified value was invalid, increment the number		*/
		/* of valid entries.												*/
		if (oms_sv_range_is_valid (match_value_array.value_array.number_range_array [match_value_array.num_entries]))
			{
			++match_value_array.num_entries;
			}
		}

	/* If there were no valid entries, free the memory allocated to the list*/
	if (0 == match_value_array.num_entries)
		{
		op_prg_mem_free (match_value_array.value_array.number_range_array);
		match_value_array.value_array.number_range_array = OPC_NIL;
		}

	/* Return the array structure.											*/
	FRET (match_value_array);
	}

static char*
ip_rte_map_filter_table_print (char* filter_table_str, IpT_Rte_Map_Value_Array* filter_table_ptr)
	{
	int								i, num_filters;
	IpT_Rte_Map_Filter_Table_Entry*	ith_filter_ptr;
	
	/** Create a comma separated list of filter names in the table.			**/

	FIN (ip_rte_map_filter_table_print (filter_table_str, filter_table_ptr));

	/* Initialize the string to a null string.								*/
	filter_table_str[0] = '\0';

	/* Find out the number of filters in the table.							*/
	num_filters = filter_table_ptr->num_entries;

	/* Loop through the each element in the array.							*/
	for (i = 0; i < num_filters; i++)
		{
		/* Access the ith filter.											*/
		ith_filter_ptr = filter_table_ptr->value_array.filter_array + i;

		/* Unless this is the first entry, append a comma to the existing	*/
		/* string.															*/
		if (i != 0)
			{
			strcat (filter_table_str, ", ");
			}

		/* Append the name of the filter also the string.					*/
		strcat (filter_table_str, ith_filter_ptr->filter_name);
		}

	/* Return the string.													*/
	FRET (filter_table_str);
	}

static IpT_Rte_Map_Set_Info*
ip_rte_map_set_info_create (IpT_Rte_Module_Data* iprmd_ptr, const char* rte_map_label_str, const char* term_str,
	Objid set_info_objid, int* valid_match_ptr, IpT_Rte_Map_Type rte_map_type)
	{
	int						ith_set, total_sets;
	int						ith_metric, total_metrics;
	IpT_Rte_Map_Set_Info*	set_array; 
	IpT_Rte_Map_Set_Info*	ith_set_info_ptr; 
	Objid					ith_set_objid;
	char					set_attr_str [256];
	Boolean					error = OPC_FALSE;
	List*					metric_lptr;
	IpT_Rte_Map_AsPath_List	*as_path_list_ptr;
	IpT_Rte_Map_Set_Oper	set_oper;
	
	int						iface_number = OPC_INT_INVALID;
	IpT_Interface_Info*		intf_info_ptr = OPC_NIL;
	InetT_Address			ip_address;
	BgpT_Path_Origin		origin;
	
	/* Create the set info array from the compound attribute */
	FIN (ip_rte_map_set_info_create (iprmd_ptr, rte_map_label_str, term_str, match_info_objid, valid_match_ptr));
	
	total_sets = op_topo_child_count (set_info_objid, OPC_OBJTYPE_GENERIC);
	*valid_match_ptr = 0;
	
	/* If there are no Sets configured, return NIL to signify this */	
	if (total_sets == 0)
		{
		FRET (OPC_NIL);
		}
	
	set_array = (IpT_Rte_Map_Set_Info *) op_prg_mem_alloc (sizeof (IpT_Rte_Map_Set_Info) * total_sets);
	
	/* Go through each Set and obtain the attributes */
	for (ith_set = 0; ith_set < total_sets; ith_set++)
		{
		/* Get the jth row in the set list						*/
		ith_set_objid = op_topo_child (set_info_objid, OPC_OBJTYPE_GENERIC, ith_set);

		/* Get a pointer to the corresponding set info structure		*/
		ith_set_info_ptr = &(set_array [*valid_match_ptr]);

		/* Loop through the list of Sets and store the information */
		/* Read in the Attribute that needs to be changed.				*/
		op_ima_obj_attr_get (ith_set_objid, "Set Attribute", &(set_array [*valid_match_ptr].set_attr));
		
		/* Find what is the set operation that is to be performed		*/

		/* For firewall filters, there is no Set Operation attribute.	*/
		/* Assume set operateion to be SetAs in such cases.				*/
		if (IpC_Rte_Map_Type_Firewall_Filter == rte_map_type)
			{
			set_oper = IpC_Rte_Map_Set_Oper_SetAs;
			}
		else
			{
			/* Normal rotue map. Read the value of the Set Operation attr*/
			op_ima_obj_attr_get_int32 (ith_set_objid, "Set Operation", (int*) &set_oper);
			}

		/* Store the set operation in the set info structure.			*/
		ith_set_info_ptr->set_oper = set_oper;

		/* Find the value that the attribute needs to be set to.		*/
		op_ima_obj_attr_get_str (ith_set_objid, "Set Value", 256, set_attr_str);
		
		/* Process the attributes accordingly based on the set attribute*/
		switch (ith_set_info_ptr->set_attr)
			{
			case IpC_Rte_Map_Set_Attr_None:
				/* Ignore												*/
				continue;
			case IpC_Rte_Map_Set_Attr_LocalPref:
			case IpC_Rte_Map_Set_Attr_Med:
			case IpC_Rte_Map_Set_Attr_Weight:
				/* Valid Set Operations are Set As, Add to and Subtract from*/
				if ((set_oper != IpC_Rte_Map_Set_Oper_SetAs) &&
					(set_oper != IpC_Rte_Map_Set_Oper_AddTo) &&
					(set_oper != IpC_Rte_Map_Set_Oper_SubtractFrom))
					{
					ipnl_rte_map_invalid_set_combo (set_info_objid, ith_set_info_ptr->set_attr, set_oper, rte_map_type);
					continue;
					}

				/* Convert the string data type to an integer and store it	*/
				ith_set_info_ptr->set_value_ptr =  (void*) op_prg_mem_alloc (sizeof (int));
				*((int*) ith_set_info_ptr->set_value_ptr) = atoi (set_attr_str);
				break;

			case IpC_Rte_Map_Set_Attr_Metric:
				/* Valid Set Operations are Set As, Add to and Subtract from*/
				if ((set_oper != IpC_Rte_Map_Set_Oper_SetAs) &&
					(set_oper != IpC_Rte_Map_Set_Oper_AddTo) &&
					(set_oper != IpC_Rte_Map_Set_Oper_SubtractFrom))
					{
					ipnl_rte_map_invalid_set_combo (set_info_objid, ith_set_info_ptr->set_attr, set_oper, rte_map_type);
					continue;
					}

				/* This value is held in an integer array, it can be 		*/
				/* either a single or composite metric value.				*/
				
				/* Must determine if this is a single or composite metric	*/
				/* If the value contains a comma, it is assumed composite	*/
				if (strchr (set_attr_str, ',') == OPC_NIL)
					{
					/* There is no comma, assume single metric value 		*/
					ith_set_info_ptr->set_value_ptr =  (void*) op_prg_mem_alloc (sizeof (int));
					*((int*) ith_set_info_ptr->set_value_ptr) = atoi (set_attr_str);
					}
				else
					{
					/* This is an eigrp composite metric with upto 5		*/
					/* components. Allocate enough memory to store all of	*/
					/* them.												*/
					ith_set_info_ptr->set_value_ptr =  (void*) op_prg_mem_alloc (sizeof (int) * 5);

					/* Set the set attr to Eigrp metric.					*/
					ith_set_info_ptr->set_attr = IpC_Rte_Map_Set_Attr_Igrp_Eigrp_Metric;

					/* Decompose the string into the components.			*/
					metric_lptr = op_prg_str_decomp (set_attr_str, ",");

					/* Consifer only the first 5 components.				*/
					total_metrics = MIN (op_prg_list_size (metric_lptr), 5);
					
					for (ith_metric = 0; ith_metric < total_metrics; ith_metric++)
						{
						/* Store the component values in an array.			*/
						((int*)(ith_set_info_ptr->set_value_ptr)) [ith_metric] = 
							atoi ((char *) op_prg_list_access (metric_lptr, ith_metric));
						}
					
					/* Set the value of the unspecified components (if any) */
					/* to 0.												*/
					for (;ith_metric < 5; ith_metric++)
						{
						((int*)(ith_set_info_ptr->set_value_ptr)) [ith_metric] = 0;
						}

					/* Free the memory allocated to the list of components	*/
					op_prg_list_free (metric_lptr);
					op_prg_mem_free (metric_lptr);
					}
				break;

			case IpC_Rte_Map_Set_Attr_Community:
				/* Valid Set Operations are Set As, Add to and Subtract from*/
				if ((set_oper != IpC_Rte_Map_Set_Oper_SetAs) &&
					(set_oper != IpC_Rte_Map_Set_Oper_AddTo) &&
					(set_oper != IpC_Rte_Map_Set_Oper_SubtractFrom))
					{
					ipnl_rte_map_invalid_set_combo (set_info_objid, ith_set_info_ptr->set_attr, set_oper, rte_map_type);
					continue;
					}
				/* One or more communities or community lists may be specified.	*/
				/* An array of community lists must be generated.				*/						
				ith_set_info_ptr->set_value_ptr =
					ip_rte_map_community_list_array_create (set_attr_str, iprmd_ptr, &error);
				break;

			case IpC_Rte_Map_Set_Attr_Next_Hop:
			case IpC_Rte_Map_Set_Attr_Default_Next_Hop:
				/* The only valid operation is Set As						*/
				if (set_oper != IpC_Rte_Map_Set_Oper_SetAs)
					{
					ipnl_rte_map_invalid_set_combo (set_info_objid, ith_set_info_ptr->set_attr, set_oper, rte_map_type);
					continue;
					}
				/* Convert the string to an IPv4/IPv6 address and store it.	*/
				ip_address = inet_address_create (set_attr_str, InetC_Addr_Family_Unknown);

				/* Make sure that the address is valid.						*/
				if (! inet_address_valid (ip_address))
					{
					error = OPC_TRUE;
					break;
					}

				/* Store the IP address in the Set Info strucuture.			*/
				ith_set_info_ptr->set_value_ptr = (void*) inet_address_create_dynamic (ip_address);

				/* Free the memory allocated to the temporary variable.		*/
				inet_address_destroy (ip_address);

				break;

			case IpC_Rte_Map_Set_Attr_AsPath:
				/* The Only valid set operation is Prepend					*/
				if (set_oper != IpC_Rte_Map_Set_Oper_Prepend)
					{
					ipnl_rte_map_invalid_set_combo (set_info_objid, ith_set_info_ptr->set_attr, set_oper, rte_map_type);
					continue;
					}
				/* Create a structure to store this information.			*/
				as_path_list_ptr = (IpT_Rte_Map_AsPath_List*) op_prg_mem_alloc (sizeof (IpT_Rte_Map_AsPath_List));
				ith_set_info_ptr->set_value_ptr = (void*) as_path_list_ptr;

				/* Parse the set value string and store the AS numbers in	*/
				/* the IpT_Rte_Map_AsPath_List structure. Valid separators	*/
				/* are commas and spaces.									*/
				error = (Boolean) (OPC_COMPCODE_FAILURE == 
					ip_rte_map_integer_list_string_parse (set_attr_str, " ,",
						&(as_path_list_ptr->num_as_numbers), &(as_path_list_ptr->as_number_array)));
				break;
			
			case IpC_Rte_Map_Set_Attr_Metric_Type:	
			case IpC_Rte_Map_Set_Attr_IP_ToS:
			case IpC_Rte_Map_Set_Attr_IP_Precedence:
			case IpC_Rte_Map_Set_Attr_Dscp:
				/* Valid Set Operations are Set As							*/
				if (set_oper != IpC_Rte_Map_Set_Oper_SetAs)
					{
					ipnl_rte_map_invalid_set_combo (set_info_objid, ith_set_info_ptr->set_attr, set_oper, rte_map_type);
					continue;
					}
				/* Convert the string data type to an integer and store it	*/
				ith_set_info_ptr->set_value_ptr =  (void*) op_prg_mem_alloc (sizeof (int));
				*((int*) ith_set_info_ptr->set_value_ptr) = atoi (set_attr_str);
				break;
	
			case IpC_Rte_Map_Set_Attr_Interface:
			case IpC_Rte_Map_Set_Attr_Default_Interface:
				/* Valid Set Operations are Set As							*/
				if (set_oper != IpC_Rte_Map_Set_Oper_SetAs)
					{
					ipnl_rte_map_invalid_set_combo (set_info_objid, ith_set_info_ptr->set_attr, set_oper, rte_map_type);
					continue;
					}
				/* Get the interface Info from the Interface name			*/
				if ((ip_rte_is_local_intf_name (set_attr_str, iprmd_ptr, &iface_number, &intf_info_ptr)) &&
					(IpC_Intf_Type_Dumb != ip_rte_intf_type_get (intf_info_ptr)))
					{
					/* As this interafec type is smart that means it is		*/
					/* a broadcast interface. So ignore this set clause		*/
					error = OPC_TRUE;
					break;
					}
				
				/* Copy the string to the set value							*/
				ith_set_info_ptr->set_value_ptr = (void*) prg_string_copy (set_attr_str);
				break;
				
			case IpC_Rte_Map_Set_Attr_Origin:
				/* The set operation has to be Set As.						*/
				if (IpC_Rte_Map_Set_Oper_SetAs != set_oper)
					{
					ipnl_rte_map_invalid_set_combo (set_info_objid, ith_set_info_ptr->set_attr, set_oper, rte_map_type);
					continue;
					}

				/* There are three possilbe values for origin: igp, egp and	*/
				/* incomplete. If the origin is set to egp, there will also	*/
				/* be an AS number associated with it, which will be ignored*/
				if (oms_string_compare (set_attr_str, "igp", OMSC_STRING_CMP_CASE_INSENSITIVE) == 0)
					{
					origin = BgpC_Path_Origin_Igp;
					}
				else if (oms_string_compare (set_attr_str, "incomplete", OMSC_STRING_CMP_CASE_INSENSITIVE) == 0)
					{
					origin = BgpC_Path_Origin_Incomplete;
					}
				else
					{
					/* The only other possibility is egp. Since we ignore	*/
					/* the as number, trim the string before performing		*/
					/* the comparison.										*/
					set_attr_str [3] = '\0';

					if (oms_string_compare (set_attr_str, "egp", OMSC_STRING_CMP_CASE_INSENSITIVE) == 0)
						{
						origin = BgpC_Path_Origin_Egp;
						}
					else
						{
						/* Invalid set attribute. Ignore.					*/
						error = OPC_TRUE;
						break;
						}
					}

				/* Allocate enough memory to hold the origin value.			*/
				ith_set_info_ptr->set_value_ptr = op_prg_mem_alloc (sizeof (BgpT_Path_Origin));
				*((BgpT_Path_Origin*) ith_set_info_ptr->set_value_ptr) = origin;
				break;

			case IpC_Rte_Map_Set_Attr_Forwarding_Class:
				/* Uncomment the following line after adding support for	*/
				/* Policier in Qos.											*/
#if 0
			case IpC_Rte_Map_Set_Attr_Policer:
#endif
				/* The set operation has to be Set As.						*/
				if (IpC_Rte_Map_Set_Oper_SetAs != set_oper)
					{
					ipnl_rte_map_invalid_set_combo (set_info_objid, ith_set_info_ptr->set_attr, set_oper, rte_map_type);
					continue;
					}

				/* The set value will be a string representing the name of	*/
				/* of the forwarding or policer class.						*/
				ith_set_info_ptr->set_value_ptr = (void*) prg_string_copy (set_attr_str);
				break;

				/* Uncomment the following line after adding support for	*/
				/* Loss Priority in Qos.									*/
#if 0
			case IpC_Rte_Map_Set_Attr_Loss_Priority:
				/* The set operation has to be Set As.						*/
				if (IpC_Rte_Map_Set_Oper_SetAs != set_oper)
					{
					ipnl_rte_map_invalid_set_combo (set_info_objid, ith_set_info_ptr->set_attr, set_oper);
					continue;
					}

				/* There are only two possible values for the set value:	*/
				/* "low" or "high".											*/
				if (strcmp (set_attr_str, "low") == 0)
					{
					loss_priority = IpC_Dgram_Loss_Priority_Low;
					}
				else if (strcmp (set_attr_str, "high") == 0)
					{
					loss_priority = IpC_Dgram_Loss_Priority_High;
					}
				else
					{
					/* Invalid set attribute. Ignore.						*/
					error = OPC_TRUE;
					break;
					}

				/* Allocate enough memory to hold the loss priority value.	*/
				ith_set_info_ptr->set_value_ptr = op_prg_mem_alloc (sizeof (IpT_Dgram_Loss_Priority));
				*((IpT_Dgram_Loss_Priority*) ith_set_info_ptr->set_value_ptr) = loss_priority;
				break;
#endif
			default:
				/* Unsupported set attribute. Write a log message and move	*/
				/* on to the next set clause.								*/
				ipnl_rte_map_invalid_set_attr_log_write (iprmd_ptr->node_id, set_info_objid,
					rte_map_type, ith_set_info_ptr->set_attr, set_oper, set_attr_str);
				continue;
			} /* End of switch statement */
		
		/* Check if there was an error.										*/
		if (error)
			{
			/* Write a log mesage.											*/
			ipnl_rte_map_invalid_set_info_log_write (rte_map_label_str, term_str,
				ith_set_info_ptr->set_attr, set_oper, set_attr_str);

			/* Reset the error flag.										*/
			error = OPC_FALSE;
			}
		else
			{
			/* This is a valid set operation */
			(*valid_match_ptr)++;
			}
		}
	
	if (*valid_match_ptr > 0)
		{
		/* There are valid matches return the set array */
		FRET (set_array);
		}
	else
		{
		/* There are no valid matches, destroy the array and return NIL */
		op_prg_mem_free (set_array);
		FRET (OPC_NIL);
		}
	}
		

static Compcode
ip_rte_map_support_string_decompose (char pdf_args [128], char value1_ptr [64], char value2_ptr [64])
    {
    char*      temp_value1;
    int        split_point;
 
    /** Decomposes the passed in string and returns its value  **/
    FIN (ip_rte_map_support_string_decompose (pdf_args, value1, value2));

	/* Capture the second argument in value1.	*/
    temp_value1  = strchr (pdf_args, ' ');

	/* If the second argument is NULL, then probably it was not provided.*/
	if (temp_value1 == OPC_NIL)
		{
		FRET (OPC_COMPCODE_FAILURE);
		}
	else
		{
		strcpy(value2_ptr, temp_value1+1);
		}

	/* Compute the speration point of the two arguments.*/
    split_point = strlen (pdf_args) - strlen (value2_ptr);
	pdf_args [split_point-1] = '\0';

	/* Copy them into the return variables.	*/
    strcpy (value1_ptr, pdf_args);
 
    FRET (OPC_COMPCODE_SUCCESS);
    }

static IpT_Rte_Map_Value_Array*
ip_rte_map_community_list_array_create (char* community_number_str, IpT_Rte_Module_Data* iprmd_ptr, Boolean* error_ptr)
	{
	IpT_Rte_Map_Value_Array*	list_array_ptr;
	IpT_Acl_List*				comm_acl_ptr;
	char						list_id_str [128];	
	IpT_Acl_Comm_Group*			acl_entry_ptr;

	/** Parses a string containing community lists and	**/
	/** community numbers. There may be one or more of	**/
	/** either kind.									**/		
	FIN (ip_rte_map_community_list_array_create (community_number_str));
	
	*error_ptr = OPC_FALSE; 
	
	/* TODO: This function currently handles only one	*/
	/* community list or one community number.  		*/
	/* Multiple lists and numbers are not supported.	*/

	oms_string_leading_and_trailing_spaces_remove (community_number_str);
		
	comm_acl_ptr = Inet_Acl_Filter_Get (iprmd_ptr, community_number_str, IPC_ACL_TYPE_COMM);
	
	/* If no community list is found, then treat this as a raw community number.	*/
	if (OPC_NIL == comm_acl_ptr)
		{
		acl_entry_ptr = ip_acl_comm_entry_create ();
		acl_entry_ptr->comm_list_type = IpC_Acl_Comm_Type_Standard;
		acl_entry_ptr->permit = OPC_TRUE;

		if (ip_acl_comm_str_parse (acl_entry_ptr, community_number_str) == OPC_COMPCODE_SUCCESS)
			{
			sprintf (list_id_str, "%s-comm_acl", community_number_str);
			comm_acl_ptr = (IpT_Acl_List *) ip_acl_list_create (list_id_str, 1, IpC_Acl_Type_Comm);
			comm_acl_ptr->acl_entry.acl_list_array [0] = acl_entry_ptr;
			}
		else
			{
			op_prg_mem_free (acl_entry_ptr);
			}
		}

	if (OPC_NIL != comm_acl_ptr)
		{
		/* Allocate memory for array of ACLs. Currently only one ACL is supported.	*/
		list_array_ptr = (IpT_Rte_Map_Value_Array *) op_prg_mem_alloc (sizeof (IpT_Rte_Map_Value_Array));
		list_array_ptr->num_entries = 1;
		list_array_ptr->value_array.filter_array = (IpT_Rte_Map_Filter_Table_Entry *) 
			op_prg_mem_alloc (sizeof (IpT_Rte_Map_Filter_Table_Entry));

		list_array_ptr->value_array.filter_array [0].filter_ptr = comm_acl_ptr;
		list_array_ptr->value_array.filter_array [0].filter_name = prg_string_copy (comm_acl_ptr->acl_list_id);	
		}

	FRET (list_array_ptr);
	}

static void
ip_rte_map_entry_print (IpT_Rte_Map_Entry* rte_map_entry_ptr)
	{
	int							ith_term;
	int							ith_match, ith_set;
	IpT_Rte_Map_Term*			curr_term;
	char						addr_str [IPC_ADDR_STR_LEN];
	char						mask_str [IPC_ADDR_STR_LEN];
	char						filter_table_str [256];
	IpT_Rte_Map_Set_Info*		set_info_ptr;
	char						set_value_str [256];
	IpT_Rte_Map_Match_Prop		match_property;
	IpT_Rte_Map_Match_Cond		match_condition;
	IpT_Rte_Map_Match_Info*		match_info_ptr;
	
	/* TODO: Support redistribution protocol (match condition).	*/
	/* This function will print the contents of 	*/
	/* Specified route map to the standard output.	*/
	FIN (ip_rte_map_entry_print (IpT_Rte_Map_Entry* rte_map_entry_ptr));
	
	printf ("\n\n\nRoute Map: %s \n", rte_map_entry_ptr->label);
	
	for (ith_term = 0; ith_term < rte_map_entry_ptr->term_size; ith_term++)
		{
		curr_term = rte_map_entry_ptr->term_array [ith_term];
		
		printf ("\n\n\tTerm: %s 	%s \n",curr_term->term_name, term_action_array [curr_term->action]);
		
		/* print all match information */
		if (curr_term->match_info_size == 0)
			{
			printf ("\t<No matches for this term, Match by default> \n");
			}
		
		for (ith_match = 0; ith_match < curr_term->match_info_size; ith_match++)
			{
			match_info_ptr = curr_term->match_info_array + ith_match;
			match_property = match_info_ptr->match_property;
			match_condition = match_info_ptr->match_condition;

			
			switch (match_property)
				{
				case IpC_Rte_Map_Match_Property_None:
					printf ("\tMatch   None                 (match all)\n");
					break;
				case IpC_Rte_Map_Match_Property_IpAddress:
					if ((match_condition == IpC_Rte_Map_Match_Condition_Equals) ||
						(match_condition == IpC_Rte_Map_Match_Condition_Not_Equals))
						{
						/* TODO: If there is more than one entry in the array. Print all of them	*/
						ip_address_range_print (addr_str, mask_str, &(match_info_ptr->match_term.match_value_array.value_array.match_address[0].address_range));
						
						printf ("\tMatch   %-20s %-16s %s/%s\n", match_prop_array [match_property],
							match_cond_array [match_condition], addr_str, mask_str);
						}
					else
						{
						ip_rte_map_filter_table_print (filter_table_str, &(match_info_ptr->match_term.match_value_array));
						printf ("\tMatch   %-20s %-16s %s\n", match_prop_array [match_property],
							match_cond_array [match_condition], filter_table_str);
						}
					break;
				case IpC_Rte_Map_Match_Property_AsPath:
					if (match_condition == IpC_Rte_Map_Match_Condition_Path_List)
						{
						printf ("\tMatch   %-20s %-16s %s\n", match_prop_array [match_property],
								match_cond_array [match_condition], curr_term->match_info_array [ith_match].match_term.match_str);
						}
					else
						{
						ip_rte_map_filter_table_print (filter_table_str, &(match_info_ptr->match_term.match_value_array));
						printf ("\tMatch   %-20s %-16s %s\n", match_prop_array [match_property],
								match_cond_array [match_condition], filter_table_str);
						}
					break;
				case IpC_Rte_Map_Match_Property_Community:
					ip_rte_map_filter_table_print (filter_table_str, &(match_info_ptr->match_term.match_value_array));
					printf ("\tMatch   %-20s %-16s %s\n", match_prop_array [match_property],
							match_cond_array [match_condition], filter_table_str);
					break;
				default:
					printf ("\tMatch   %-20s (not currently supported)\n", match_prop_array [curr_term->match_info_array [ith_match].match_property]);
					break;
				}/* End of Switch statement	*/
			}
		printf ("\n");
		
		/* print all set information */
		if (curr_term->set_info_size == 0)
			{
			printf ("\t<No sets to perform for this term> \n");
			}

		
		for (ith_set = 0; ith_set < curr_term->set_info_size; ith_set++)
			{
			set_info_ptr = &(curr_term->set_info_array [ith_set]);
			printf ("\tSet     %-20s %-16s %s\n", set_attr_array [set_info_ptr->set_attr],
				set_oper_array [set_info_ptr->set_oper], ip_rte_map_set_value_print (set_value_str, set_info_ptr));
			}
   
		}
	
	FOUT;
	}

static char*
ip_rte_map_set_value_print (char* set_value_str, IpT_Rte_Map_Set_Info* set_info_ptr)
	{
	int*				metric_array;

	/** Makes a printable form of the set value.			**/

	FIN (ip_rte_map_set_value_print (set_value_str, set_info_ptr));

	switch (set_info_ptr->set_attr)
		{
		case IpC_Rte_Map_Set_Attr_LocalPref:
		case IpC_Rte_Map_Set_Attr_Med:
		case IpC_Rte_Map_Set_Attr_Metric:
		case IpC_Rte_Map_Set_Attr_Weight:
			sprintf (set_value_str, "%d", *((int*) set_info_ptr->set_value_ptr));
			break;
		case IpC_Rte_Map_Set_Attr_Community:
			ip_rte_map_filter_table_print (set_value_str, (IpT_Rte_Map_Value_Array *) (set_info_ptr->set_value_ptr));
			break;
		case IpC_Rte_Map_Set_Attr_Next_Hop:
			ip_address_print (set_value_str, *((IpT_Address*) set_info_ptr->set_value_ptr));
			break;
		case IpC_Rte_Map_Set_Attr_Igrp_Eigrp_Metric:
			metric_array = (int*) set_info_ptr->set_value_ptr;
			sprintf (set_value_str, "%d %d %d %d %d", metric_array [0], metric_array [1],
				metric_array [2], metric_array [3], metric_array [4]);
			break;
		case IpC_Rte_Map_Set_Attr_AsPath:
			ip_rte_map_as_path_list_print (set_value_str, (IpT_Rte_Map_AsPath_List*)
				set_info_ptr->set_value_ptr);
			break;
		default:
			strcpy (set_value_str, "<Unsupported>");
			break;
		}

	FRET (set_value_str);
	}

static void
ip_rte_map_as_path_list_print (char* output_str, IpT_Rte_Map_AsPath_List* as_path_list_ptr)
	{
	/** Print the contents of an array of AS numbers specified under	**/
	/** a set clause in a route map.									**/

	FIN (ip_rte_map_as_path_list_print (output_str, as_path_list_ptr));

	ip_rte_map_integer_list_print (output_str, as_path_list_ptr->as_number_array,
								   as_path_list_ptr->num_as_numbers, " ");
	FOUT;
	}

static Boolean 						
ip_rte_map_term_set (IpT_Rte_Map_Term* curr_term_ptr, void* rte_entry, IpT_Rte_Map_Entry_Alter_Proc alter_proc)
	{
	int	   			ith_set;
	Boolean			is_changed = OPC_FALSE;	
	
	/* This function will apply the Set statements contained in the current Route Map term 	*/
	/* to the given route entry, the value being applied and the function that will be used	*/
	/* to make the change are passed into this function.									*/
	FIN (ip_rte_map_term_set (curr_term_ptr, rte_entry, value_ptr, alter_proc));
	
	/* If there are no set statements, nothing is changed */
	if (curr_term_ptr->set_info_size == 0)
		{
		FRET (OPC_FALSE);
		}
	
	for (ith_set = 0; ith_set < curr_term_ptr->set_info_size; ith_set++)
		{
		/* Call the alter proc to perform the set operation.							*/
		alter_proc (rte_entry, curr_term_ptr->set_info_array [ith_set].set_attr,
							   curr_term_ptr->set_info_array [ith_set].set_oper,
							   curr_term_ptr->set_info_array [ith_set].set_value_ptr);
		/* Set the is_changed flag.								*/
		is_changed = OPC_TRUE;
		}
	
	FRET (is_changed);
	}

static Compcode
ip_rte_map_integer_list_string_parse (const char* integer_list_string, const char* separators,
	int* array_size_ptr, int** integer_array_ptr)
	{
	char*		token;
	char		copy_string [256];
	int			index = 0;
	/** Parses a string consisting of a list of integers and returns**/
	/** the individual values.										**/
	
	FIN (ip_rte_map_integer_list_string_parse (integer_list_string, separators, 
		array_size_ptr, integer_array_ptr));

	/* Create a local copy of the string							*/
	strcpy (copy_string, integer_list_string);
	
	/* Initialize the number of elements to 0.						*/
	*array_size_ptr = 0;

	/* Make a first pass through the string to find out the number	*/
	/* of elements so that we can allocate enough memory.			*/
	token = strtok (copy_string, separators);

	while (token != NULL)
		{
		++(*array_size_ptr);
		token = strtok (NULL, separators);
		}

	/* If the string is empty just set the array to NIL				*/
	if (0 == *array_size_ptr)
		{
		*integer_array_ptr = OPC_NIL;
		FRET (OPC_COMPCODE_SUCCESS);
		}

	/* Allocate enough memory										*/
	*integer_array_ptr =  (int*) op_prg_mem_alloc (*array_size_ptr * sizeof (int));

	/* Make a second pass through the string, this time storing	the	*/
	/* values in the array.											*/
	strcpy (copy_string, integer_list_string);
	token = strtok (copy_string, separators);
	
	while (token != NULL)
		{
		(*integer_array_ptr) [index++] = atoi (token);

		/* Get the next token.										*/
		token = strtok (NULL, separators);
		}

	FRET (OPC_COMPCODE_SUCCESS);
	}

static void
ip_rte_map_integer_list_print (char* output_str, int* integer_array, int array_size,
	const char* separator_str)
	{
	char*			output_str_end_ptr;
	int				i;

	/** Prints out an array of integers onto to a string	**/
	
	FIN (ip_rte_map_integer_list_print (integer_array, array_size, separator));

	/* Initialize the pointer to the end of the string		*/
	output_str_end_ptr = output_str;

	/* Print the first element in the array.				*/
	output_str_end_ptr += sprintf (output_str, "%d", integer_array[0]);

	for (i = 1; i < array_size; i++)
		{
		/* Print the rest of the elements also separated by	*/
		/* the specified separator string.					*/
		output_str_end_ptr += sprintf (output_str_end_ptr, "%s%d",
			separator_str, integer_array[i]);
		}

	FOUT;
	}

static void
ip_rte_map_pmh_and_cmh_init (void)
	{
	static Boolean		initialization_complete;

	/** Initialize all pool and categorized memory handles.		**/

	FIN (ip_rte_map_pmh_and_cmh_init (void));

	/* Don't perform the initialization if it has already been	*/
	/* done.													*/
	if (OPC_FALSE  == initialization_complete)
		{
		initialization_complete = OPC_TRUE;

		ip_rte_map_filter_cmh = prg_cmo_define
			("IP Route Map Filters");
		}

	FOUT;
	}

/******************** External Functions ************************/

IpT_Rte_Map_Table *
Ip_Rte_Map_Table_Create (IpT_Rte_Module_Data* iprmd_ptr, Objid rte_map_config_objid, IpT_Rte_Map_Type rte_map_type)
	{
	IpT_Rte_Map_Table*	rte_map_table_ptr;
	IpT_Rte_Map_Entry*	rte_map_ptr;
	int					ith_rte_map, total_rte_maps;
	int					valid_rte_maps = 0;
	char				map_label [256];
	char				next_map_label [256];
	Objid				ith_rte_map_objid, rte_map_objid;
	
	
	FIN (Ip_Rte_Map_Table_Create (iprmd_ptr, rte_map_config_objid, rte_map_type));
	
	/* Loop through all the children, these represent the total number of Route Maps */
	total_rte_maps = op_topo_child_count (rte_map_config_objid, OPC_OBJTYPE_GENERIC);
	
	if (total_rte_maps > 0)
		{
		/* Create a Hash Table to hold the route maps */
		rte_map_table_ptr = prg_string_hash_table_create (total_rte_maps, IPC_RTE_MAP_STR_LEN);
		}
	else
		{
		FRET (OPC_NIL);
		}
	
	/* Initialize the pool and categorized memory handles.							*/
	ip_rte_map_pmh_and_cmh_init ();

	for (ith_rte_map = 0; ith_rte_map < total_rte_maps; ith_rte_map++)
		{
		/* Obtain the objid of each Route Map and its configuration */
		ith_rte_map_objid = op_topo_child (rte_map_config_objid, OPC_OBJTYPE_GENERIC, ith_rte_map);
		op_ima_obj_attr_get_str (ith_rte_map_objid, route_map_name_attr_name [rte_map_type], 256, map_label);
		
		/* Only if the route map has a valid name  will its configuration be read */
		if (strcmp (map_label, "<Not Set>") == 0 || (strlen (map_label) > IPC_RTE_MAP_STR_LEN))
			{
			/* Need a sim log stating that the route map named "list_id" was not accepted */
			continue;
			}

		/* Obtain the name of the next Route Map label and the associated action*/
		/* For firewall filters this attribute does not exist.					*/
		if (IpC_Rte_Map_Type_Route_Map == rte_map_type)
			{
			op_ima_obj_attr_get_str (ith_rte_map_objid, "Next Map Label", 256, next_map_label);
			}
		else
			{
			strcpy (next_map_label, "Not Used");
			}
		
		/* Obtain the Configuration for this route map and create 	*/
		/* the structure that will hold the route map configuration 	*/
		op_ima_obj_attr_get_objid (ith_rte_map_objid, route_map_config_attr_name [rte_map_type], &rte_map_objid);
		rte_map_ptr = ip_rte_map_construct (iprmd_ptr, rte_map_objid, map_label, next_map_label, rte_map_type);
		
		/* Make sure the List Configuration was valid */
		if (rte_map_ptr != OPC_NIL)
			{
			/* Set the Action and Enter the list into the acl table */
			prg_string_hash_table_item_insert (rte_map_table_ptr, map_label, rte_map_ptr, (void **)OPC_NIL);
			valid_rte_maps++;
			}
		}
	
	/* Make sure there is at least on valid route map configured for this router */
	if (valid_rte_maps == 0)
		{
		/* NO valid route maps, destroy the hash table and return OPC_NIL */
		prg_string_hash_table_free (rte_map_table_ptr);
		FRET (OPC_NIL);
		}
	else
		{
		/* Valid route maps, return the table that has been createed */
		FRET (rte_map_table_ptr);
		}
	}

void
Ip_Rte_Map_Table_Print (IpT_Rte_Map_Table* rte_map_table, char* name_str)
	{
	List*				key_lptr;
	int					ith_key, total_keys;
	char*				curr_key;
	IpT_Rte_Map_Entry*	rte_map_entry_ptr;
	
	FIN (Ip_Rte_Map_Table_Print (IpT_Acl_Table rte_map_table));
	
	key_lptr = prg_string_hash_table_keys_get (rte_map_table);
	
	total_keys = op_prg_list_size (key_lptr);

	printf ("NODE: %s \n", name_str);
	
 	if (total_keys == 0)
		{
		printf ("<No configured Route Maps on this node> \n\n\n");
		}
	
	for (ith_key = 0; ith_key < total_keys; ith_key++)
		{
		curr_key = (char *) op_prg_list_access (key_lptr, ith_key);
		
		rte_map_entry_ptr = Ip_Rte_Map_From_Label_Get (rte_map_table, curr_key);
		
		ip_rte_map_entry_print (rte_map_entry_ptr);
		
		printf (" \n\n");
		}
	
	FOUT;
	}

Boolean
Ip_Rte_Map_To_Route_Apply (IpT_Rte_Map_Table* rte_map_table, IpT_Rte_Map_Entry* rte_map_entry_ptr, void* orig_entry_ptr, void* new_entry_ptr,
	Boolean redist, IpT_Acl_Table* path_list_table, IpT_Acl_Table* comm_list_table, IpT_Acl_Table* ext_acl_table,
	IpT_Acl_Table* prefix_table, int src_proto, int dest_proto, Boolean* is_edited)
	{
	IpT_Rte_Map_Action	action;
	
	FIN (Ip_Rte_Map_To_Route_Apply ());

	action = Ip_Rte_Map_To_Route_Apply_Core (rte_map_table, rte_map_entry_ptr, orig_entry_ptr, new_entry_ptr,
		redist, path_list_table, comm_list_table, ext_acl_table,
		prefix_table, src_proto, dest_proto, is_edited);

	if ((action ==IpC_Rte_Map_Permit) || (action == IpC_Rte_Map_Accept))
		{
		FRET (OPC_TRUE);
		}
	else
		{
		FRET (OPC_FALSE);
		}
	}


IpT_Rte_Map_Action
Ip_Rte_Map_To_Route_Apply_Core (IpT_Rte_Map_Table* rte_map_table, IpT_Rte_Map_Entry* rte_map_entry_ptr, void* orig_entry_ptr, void* new_entry_ptr,
	Boolean redist, IpT_Acl_Table* path_list_table, IpT_Acl_Table* comm_list_table, IpT_Acl_Table* ext_acl_table,
	IpT_Acl_Table* prefix_table, int src_proto, int dest_proto, Boolean* is_edited)
	{
	int						jth_term;
	IpT_Rte_Map_Action		action;
	IpT_Rte_Map_Term*		curr_term_ptr;
	Boolean 				match;
	IpT_Rte_Map_Entry*		next_rte_map_entry_ptr = OPC_NIL;
	IpT_Acl_Pre_Override	override = IpC_Acl_Pre_Override_None;	
	IpT_Rte_Map_Entry_Match_Proc match_proc;
	IpT_Rte_Map_Entry_Alter_Proc alter_proc;
	
	/* This function will apply a route map to either a route being advertised between peers 		*/
	/* using the same protocol or a route being redistributed between different routing protocols. 	*/
	FIN (Ip_Rte_Map_To_Route_Apply_Core (<args>));	

	/* Matching is done on the source protocol route, and altering is done on dest protocol route.	*/
	match_proc = rte_map_match_proc_array [src_proto];	
	alter_proc = rte_map_alter_proc_array [dest_proto];

	/* First check to make sure that this route map is valid		*/
	if (rte_map_entry_ptr == OPC_NIL)
		{
		/* If this route map is not valid, then just pass the route */
		FRET (OPC_TRUE);
		}
	
	/* Initialize the action for the this route map */
	action = IpC_Rte_Map_No_Action;
	
	/* Each term of the current route map must be tested */
	for (jth_term = 0; jth_term < rte_map_entry_ptr->term_size; jth_term++)
		{
		/* Obtain a reference to the current term */
		curr_term_ptr = rte_map_entry_ptr->term_array [jth_term];
		
		/* Determine if the current term is a match for this route entry */
		match = ip_rte_map_term_match (curr_term_ptr, orig_entry_ptr, path_list_table, comm_list_table, 
										ext_acl_table, prefix_table, match_proc, &override);
		
		/* If override has been set, it will take precedence over the route map's action */
		if (override == IpC_Acl_Pre_Override_None)
			{
			action = curr_term_ptr->action;
			}
		else
			{
			action = (IpT_Rte_Map_Action) override;
			}
		
		/* Only continue on to the Set Operations if the route map will be Permitted */
		if (match == OPC_TRUE)
			{
			if (action != IpC_Rte_Map_Deny)
				{
				/* Only apply set parameters if the Route Map action is not Deny */
				if ((redist == OPC_TRUE) || (new_entry_ptr != OPC_NIL))
					{
					/* The route map is being used for redistribution, or client has passed in a 	*/
					/* copy of the route that it wishes to be changed. So apply the changes to the 	*/
					/* new route entry.																*/
					
					/* Term is a match, perform the set operations and perform the action */
					
					*is_edited = ip_rte_map_term_set (curr_term_ptr, new_entry_ptr, alter_proc);
					}
				else
					{
					/* The route map is being used for between peers using the same		*/
					/* routing protocol apply the changes to the original route entry	*/
					*is_edited = ip_rte_map_term_set (curr_term_ptr, orig_entry_ptr, alter_proc); 
					}
				}
			
			/* If the action for this term is Next Term 	*/
			/* simply continue through the loop of terms 	*/
			if (action == IpC_Rte_Map_Next_Term)
				{
				/* The action specifies to continue to the next term */
				continue;
				}
			else
				{
				/* Get out of the loop and perform the assigned action */
				break;
				}
			}
		else 
			{
			/* Term in not a match, continue to the next term 	*/
			/* Reset the action.								*/
			action = IpC_Rte_Map_No_Action;
			continue;
			}
		}
	
	if (action == IpC_Rte_Map_Next_Map)
		{
		/* If the matching term specifies the next map must recursively call this function	*/
		/* First we must find the next route map entry										*/
		next_rte_map_entry_ptr = Ip_Rte_Map_From_Label_Get (rte_map_table, rte_map_entry_ptr->next_label);
			 
		action = (IpT_Rte_Map_Action) Ip_Rte_Map_To_Route_Apply (rte_map_table, next_rte_map_entry_ptr, orig_entry_ptr, new_entry_ptr, redist, 
								 path_list_table, comm_list_table, ext_acl_table, prefix_table, src_proto, dest_proto, is_edited);
		}
	
	
	FRET (action);
	}

static Boolean 						
ip_rte_map_term_match (IpT_Rte_Map_Term* curr_term_ptr, void* rte_entry_ptr,  IpT_Acl_Table* as_path_table, IpT_Acl_Table* comm_table, 
	IpT_Acl_Table* acl_table, IpT_Acl_Table* prefix_table, IpT_Rte_Map_Entry_Match_Proc match_proc, IpT_Acl_Pre_Override* override)
	{
	int								ith_match;
	Boolean							is_match = OPC_FALSE;
	
	/* This function applies the match conditions of the current term to */
	/* determine if this matches the the route entry given as parameter. */
	FIN (ip_rte_map_term_match (IpT_Rte_Map_Term* curr_term_ptr, void* rte_entry,  ....));
	
	/* Initialize the override */
	*override = IpC_Acl_Pre_Override_None;
	
	/* If there are no statements, this is Matched by default 			*/
	if ((curr_term_ptr->match_info_size == 0) ||
		(curr_term_ptr->match_info_array == OPC_NIL))
		{
		FRET (OPC_TRUE);
		}
	
	for (ith_match = 0; ith_match < curr_term_ptr->match_info_size; ith_match++)
		{
		/* Call the Match Proc											*/
		is_match = match_proc (rte_entry_ptr, &curr_term_ptr->match_info_array [ith_match], 
												as_path_table, comm_table, acl_table, prefix_table, override);
		
		/* If the current match is FALSE, stop processing 				*/
		if (is_match == OPC_FALSE)
			break;
		}
	
	/* Return the match status */
	FRET (is_match);
	}


Boolean
Ip_Rte_Map_Packet_Apply (IpT_Rte_Module_Data* iprmd_ptr, char* rte_map_name, Packet* pkt_ptr,
							IpT_Rte_Map_Packet_Match_Proc packet_match_proc, 
							IpT_Rte_Map_Packet_Alter_Proc packet_alter_proc,  
							InetT_Address* next_hop_ptr, int* out_iface_ptr, 
							IpT_Rte_Table_Lookup* rt_lookup_ptr, const char* iface_name_str)
	{
	IpT_Rte_Map_Entry*		rte_map_entry_ptr;
	Boolean					return_status = OPC_TRUE; /* Default, let the packet go	*/
	int						jth_term;
	IpT_Rte_Map_Action		action;
	IpT_Rte_Map_Term*		curr_term_ptr;
	Boolean 				match;
	IpT_Acl_Table* 			ext_acl_table;
	Boolean					set_successful = OPC_TRUE;
	InetT_Address			next_hop = INETC_ADDRESS_INVALID;
	
	/* This function will apply a route map to either a route being advertised between peers 		*/
	/* using the same protocol or a route being redistributed between different routing protocols. 	*/
	FIN (Ip_Rte_Map_Packet_Apply (IpT_Rte_Map_Table* rte_map_table, char* rte_map_name,...));	
	
	/* First check to make sure that this router has set up at least one route map */
	if (((iprmd_ptr->rte_map_table == OPC_NIL) && (iprmd_ptr->firewall_filter_table == OPC_NIL)) ||
		(rte_map_name == OPC_NIL))
		{
		/* If no route maps are configured, just pass the route */
		FRET (OPC_TRUE);
		}
	
	/* Get the Rte Map and ACL Table ptrs							*/
	ext_acl_table = iprmd_ptr->acl_ext_table;
		
	/* Obtain the current route map entry from the table of entries */
	rte_map_entry_ptr = Ip_Rte_Map_From_Label_Get (iprmd_ptr->rte_map_table, rte_map_name);
		
	/* Determine if a valid Route Map has been configured with the given label */
	if (rte_map_entry_ptr == OPC_NIL)
		{
		/* Look for a firewall filter with the specified name.			*/
		rte_map_entry_ptr = Ip_Rte_Map_From_Label_Get (iprmd_ptr->firewall_filter_table, rte_map_name);

		if (rte_map_entry_ptr == OPC_NIL)
			{
			/* If no Route Map was returned, evaluate the next and make		*/
			/* a simulation log indicated the route map was not configured 	*/
			ipnl_rte_map_invalid_label (rte_map_name);
			FRET (OPC_TRUE);
			}
		}
	
	/* Initialize the action for the this route map 		*/
	action = IpC_Rte_Map_No_Action;
	
	/* Each term of the current route map must be tested 	*/
	for (jth_term = 0; jth_term < rte_map_entry_ptr->term_size; jth_term++)
		{
		/* Obtain a reference to the current term 			*/
		curr_term_ptr = rte_map_entry_ptr->term_array [jth_term];
		
		/* Determine if the current term is a match for this route entry */
		match = ip_rte_map_term_match_packet (curr_term_ptr, pkt_ptr, ext_acl_table, packet_match_proc);
		
		/* Set the action to be taken at the match			*/
		action = curr_term_ptr->action;
		
		/* Only continue on to the Set Operations if the route map will be Permitted */
		if (match == OPC_TRUE)
			{
			if ((action != IpC_Rte_Map_Deny) && (action != IpC_Rte_Map_Discard) &&
				(action != IpC_Rte_Map_Reject) && (packet_alter_proc != OPC_NIL))  
				{
				/* Only apply set parameters if the Route Map action is not Deny 	*/
				
				/* The route map is being used for between peers using the same		*/
				/* routing protocol apply the changes to the original route entry	*/
				set_successful = ip_rte_map_term_set_packet (curr_term_ptr, pkt_ptr, 
																packet_alter_proc, iprmd_ptr, 
																&next_hop, out_iface_ptr, 
																rt_lookup_ptr, rte_map_name, 
																iface_name_str); 
				
				
				/* Store the next hop in the InetT_Address structure.				*/
				*next_hop_ptr = inet_address_copy (next_hop);

				/* If Set was unsuccessful the set action to deny packet			*/
				if (set_successful == OPC_FALSE)
					action = IpC_Rte_Map_Deny;
				}
			
			/* If the action for this term is Next Term 	*/
			/* simply continue through the loop of terms 	*/
			if (action == IpC_Rte_Map_Next_Term)
				{
				/* The action specifies to continue to the next term */
				continue;
				}
			else
				{
				/* Get out of the loop and perform the assigned action */
				break;
				}
			}
		else 
			{
			/* Term in not a match, continue to the next term 	*/
			/* Reset the action to No Action as default.		*/
			action = IpC_Rte_Map_Deny;
			continue;
			}
		}
	
	if (action == IpC_Rte_Map_Next_Map)
		{
		/* If the matching term specifies the next map must recursively call this function	*/
		/* First we must create a list containing just the name of the next route map		*/
		action = (IpT_Rte_Map_Action) Ip_Rte_Map_Packet_Apply (iprmd_ptr, rte_map_entry_ptr->next_label, pkt_ptr,
																	packet_match_proc, packet_alter_proc,
																	next_hop_ptr, out_iface_ptr, rt_lookup_ptr,
																	iface_name_str);
		}
	
	/* Return the action, If its deny then drop the packets or let them go	*/
	if ((action == IpC_Rte_Map_Deny) || (action == IpC_Rte_Map_Discard) || (action == IpC_Rte_Map_Reject))
		return_status = OPC_FALSE; 
	
	FRET (return_status);
	}


static Boolean 						
ip_rte_map_term_match_packet (IpT_Rte_Map_Term* curr_term_ptr, Packet* pkt_ptr, IpT_Acl_Table* acl_table,
							IpT_Rte_Map_Packet_Match_Proc packet_match_proc)
	{
	int								ith_match;
	Boolean							is_match = OPC_FALSE;
	
	/* This function applies the match conditions of the current term to */
	/* determine if this matches the the route entry given as parameter. */
	FIN (ip_rte_map_term_match_packet (IpT_Rte_Map_Term* curr_term_ptr, Packet* pkt_ptr, ...));
	
	/* If there are no statements, this is Matched by default 			*/
	if (curr_term_ptr->match_info_size == 0)
		{
		FRET (OPC_TRUE);
		}
	
	for (ith_match = 0; ith_match < curr_term_ptr->match_info_size; ith_match++)
		{
		/* Call the Match Proc											*/
		is_match = packet_match_proc (pkt_ptr, &curr_term_ptr->match_info_array [ith_match], 
												acl_table);
		
		/* If the current match is FALSE, stop processing 				*/
		if (is_match == OPC_FALSE)
			break;
		}
	
	/* Return the match status */
	FRET (is_match);
	}

static Boolean 						
ip_rte_map_term_set_packet (IpT_Rte_Map_Term* curr_term_ptr, Packet* pkt_ptr, IpT_Rte_Map_Packet_Alter_Proc packet_alter_proc,
								IpT_Rte_Module_Data* iprmd_ptr, InetT_Address* next_hop_ptr, int* out_iface_ptr, 
								IpT_Rte_Table_Lookup* rt_lookup_ptr, char* rte_map_name, const char* iface_name_str)
	{
	int	   			ith_set;
	Boolean			is_changed = OPC_FALSE;	
	Compcode		set_result = OPC_COMPCODE_SUCCESS;
	
	/* This function will apply the Set statements contained in the current Route Map term 	*/
	/* to the given route entry, the value being applied and the function that will be used	*/
	/* to make the change are passed into this function.									*/
	FIN (ip_rte_map_term_set_packet (curr_term_ptr, pkt_ptr, ...));
	
	/* If there are no set statements, nothing is changed */
	if (curr_term_ptr->set_info_size == 0)
		{
		FRET (OPC_TRUE);
		}
	
	for (ith_set = 0; ith_set < curr_term_ptr->set_info_size; ith_set++)
		{
		/* Call the alter proc to perform the set operation.							*/
		set_result = packet_alter_proc (pkt_ptr, curr_term_ptr->set_info_array [ith_set].set_attr,
							   curr_term_ptr->set_info_array [ith_set].set_oper,
							   curr_term_ptr->set_info_array [ith_set].set_value_ptr, iprmd_ptr, 
							   next_hop_ptr, out_iface_ptr, rt_lookup_ptr, rte_map_name, iface_name_str);

		/* Set the is_changed flag.								*/
		if (set_result == OPC_COMPCODE_SUCCESS)
			is_changed = OPC_TRUE;
		}
	
	FRET (is_changed);
	}

Boolean
inet_rte_map_ip_address_match (InetT_Address ip_address, InetT_Subnet_Mask subnet_mask,
	IpT_Rte_Map_Match_Info* match_info_ptr, IpT_Acl_Pre_Override* override)
	{
	Boolean							is_match;
	IpT_Rte_Map_Value_Array*		filter_table_ptr;
	int								i;
	IpT_Rte_Map_Filter_Table_Entry*	ith_filter_table_entry;

	/** Check if the given IP address matches the specified	**/
	/** match statement of a route map.						**/

	FIN (inet_rte_map_ip_address_match (ip_address, subnet_mask, match_info_ptr, override));

	/* The processing is done differently depending on the	*/
	/* match condition.										*/
	switch (match_info_ptr->match_condition)
		{
		case IpC_Rte_Map_Match_Condition_Equals:
			/* If the match condition is 'Equals', the match value	*/
			/* will be specified as an address range. Check if the	*/
			/* the given address falls within the specified address	*/
			/* range.												*/
			/* Note that since this route map is being used in the	*/
			/* control plane, it cannot be a firewall filter. So	*/
			/* the array will have only one entry.					*/
			is_match = ip_address_range_check (inet_ipv4_address_get (ip_address),
				&(match_info_ptr->match_term.match_value_array.value_array.match_address[0].address_range));
			break;

		case IpC_Rte_Map_Match_Condition_Not_Equals:
			/* If the match condition is 'Not Equals', the match*/
			/* value will be specified as an address range. Make*/
			/* sure that the given address does not fall in the	*/
			/* specified address range.							*/
			is_match = ! (ip_address_range_check (inet_ipv4_address_get (ip_address),
				&(match_info_ptr->match_term.match_value_array.value_array.match_address[0].address_range)));
			break;

		default:
			/* The match condition is Prefix Filter/Access List	*/
			/* The match value would be specified as an array of*/
			/* prefix filters or access lists. The match		*/
			/* condition is considered true if the given address*/
			/* matches at least one of the given filters.		*/

			/* Get a handle to the filter table.				*/
			filter_table_ptr = &(match_info_ptr->match_term.match_value_array);

			/* Initialize the result to false.					*/
			is_match = OPC_FALSE;

			/* Loop through each element in the list and check	*/
			/* if the given address matches it. If we find a	*/
			/* match, set the result to true and break out of	*/
			/* the loop.										*/
			for (i = 0; i < filter_table_ptr->num_entries; i++)
				{
				/* Get a handle to the ith entry.				*/
				ith_filter_table_entry = filter_table_ptr->value_array.filter_array + i;

				/* Call the function that will match this given	*/
				/* route against the specified filter.			*/
				is_match = Inet_Acl_Apply_Route (ith_filter_table_entry->filter_ptr,
							ip_address, subnet_mask, override);

				/* If we have a match, break out of the loop.	*/
				if (is_match)
					{
					break;
					}
				}
			break;
		} /* End of switch	*/

	/* Return the value of the is_match flag.				*/
	FRET (is_match);
	}

Boolean
ip_rte_map_ip_address_packet_match (IpT_Pkt_Socket_Info* socket_info_ptr,
	IpT_Rte_Map_Match_Info* match_info_ptr)
	{
	Boolean							is_match;

	/** Checks if the given packet matches the specified	**/
	/** match condition.									**/

	FIN (ip_rte_map_ip_address_packet_match (ip_packet_ptr, match_info_ptr));

	/* The processing is done differently depending on the	*/
	/* match condition.										*/
	if ((IpC_Rte_Map_Match_Condition_Equals == match_info_ptr->match_condition) ||
		(IpC_Rte_Map_Match_Condition_Not_Equals == match_info_ptr->match_condition))
		{
		/* Check if the packet matches the specifed address range	*/
		is_match = ip_rte_map_addr_range_match (socket_info_ptr, match_info_ptr);
		}
	else
		{
		/* The match condition is Prefix Filter/Access List	*/
		/* The match value would be specified as an array of*/
		/* prefix filters or access lists. The match		*/
		/* condition is considered true if the given address*/
		/* matches at least one of the given filters.		*/

		is_match = ip_rte_map_acl_match (socket_info_ptr, match_info_ptr);
		}

	/* Return the value of the is_match flag.				*/
	FRET (is_match);
	}

static Boolean
ip_rte_map_acl_match (IpT_Pkt_Socket_Info* socket_info_ptr, IpT_Rte_Map_Match_Info* match_info_ptr)
	{
	Boolean							is_match;
	IpT_Rte_Map_Value_Array*		filter_table_ptr;
	int								i;
	IpT_Rte_Map_Filter_Table_Entry*	ith_filter_table_entry;
	InetT_Address					dummy_next_hop_addr;
	int								dummy_output_intf_index;
	IpT_Rte_Table_Lookup			dummy_route_table_lookup;
	const char*						intf_name = "Local";

	/** Match the packet against a list of ACLs. The access		**/
	/** lists can be standard or extended ACL or prefix filters	**/

	FIN (ip_rte_map_acl_match (socket_info_ptr, match_info_ptr));

	/* Get a handle to the filter table.				*/
	filter_table_ptr = &(match_info_ptr->match_term.match_value_array);

	/* Initialize the result to false.					*/
	is_match = OPC_FALSE;

	/* Loop through each element in the list and check	*/
	/* if the given address matches it. If we find a	*/
	/* match, set the result to true and break out of	*/
	/* the loop.										*/
	for (i = 0; i < filter_table_ptr->num_entries; i++)
		{
		/* Get a handle to the ith entry.				*/
		ith_filter_table_entry = filter_table_ptr->value_array.filter_array + i;

		/* For each filter in the list, call the function that	*/
		/* will match the given packet against the specified ACL*/
		/* It is safe to set iprmd_ptr to NIL here because		*/
		/* Inet_Acl_Apply_Packet uses iprmd_ptr only for		*/
		/* firewall filters and firewall filters cannot be		*/
		/* referenced from route maps.							*/

		switch (match_info_ptr->match_property)
			{
			case IpC_Rte_Map_Match_Property_IpAddress:
				/* If the match property is 'IP Address' we need to	*/
				/* match against both the source and destination	*/
				/* addresses.										*/

				/* Match against the source first.				*/
				is_match = Inet_Acl_Apply_Socket (OPC_NIL, ith_filter_table_entry->filter_ptr, socket_info_ptr,
					socket_info_ptr->source_address, &dummy_next_hop_addr, &dummy_output_intf_index, &dummy_route_table_lookup, intf_name);

				/* If the source address matched, return		*/
				/* immediately.									*/
				if (is_match)
					{
					break;
					}

				/* The source address did not match. Try the	*/
				/* destination address.							*/
				is_match = Inet_Acl_Apply_Socket (OPC_NIL, ith_filter_table_entry->filter_ptr, socket_info_ptr,
					socket_info_ptr->dest_address, &dummy_next_hop_addr, &dummy_output_intf_index, &dummy_route_table_lookup, intf_name);
				break;

			case IpC_Rte_Map_Match_Property_NA:
				/* Match property is NA. So match against the	*/
				/* entire packet.								*/
				is_match = Inet_Acl_Apply_Socket (OPC_NIL, ith_filter_table_entry->filter_ptr, socket_info_ptr,
					INETC_ADDRESS_INVALID, &dummy_next_hop_addr, &dummy_output_intf_index, &dummy_route_table_lookup, intf_name);
				break;

			case IpC_Rte_Map_Match_Property_Source_IpAddress:
				/* Match against the source.					*/
				is_match = Inet_Acl_Apply_Socket (OPC_NIL, ith_filter_table_entry->filter_ptr, socket_info_ptr,
					socket_info_ptr->source_address, &dummy_next_hop_addr, &dummy_output_intf_index, &dummy_route_table_lookup, intf_name);
				break;

			case IpC_Rte_Map_Match_Property_Dest_IpAddress:
				/* Match against the source.					*/
				is_match = Inet_Acl_Apply_Socket (OPC_NIL, ith_filter_table_entry->filter_ptr, socket_info_ptr,
					socket_info_ptr->dest_address, &dummy_next_hop_addr, &dummy_output_intf_index, &dummy_route_table_lookup, intf_name);
				break;

			default:
				/* Should not occur unless the user is trying	*/
				/* match against the next hop in the data plane.*/
				is_match = OPC_FALSE;
				break;
			}

		/* If we have a match, break out of the loop.	*/
		if (is_match)
			{
			break;
			}
		}

	/* Return the value of the is_match flag.				*/
	FRET (is_match);
	}

static Boolean
ip_rte_map_addr_range_match (IpT_Pkt_Socket_Info* socket_info_ptr,
	IpT_Rte_Map_Match_Info* match_info_ptr)
	{
	Boolean			is_match;

	/** This function is used to match a packet against a match	**/
	/** statement containing one or more address range. The		**/
	/** source or destination address of the packet is matched	**/
	/** against the address range depending on the match		**/
	/** property.												**/

	FIN (ip_rte_map_addr_range_match (socket_info_ptr, match_info_ptr));

	/* Look at the match property to decide wheter we should	*/
	/* match against the source or the destination address.		*/
	switch (match_info_ptr->match_property)
		{
		case IpC_Rte_Map_Match_Property_IpAddress:
			/* If the match property is 'IP Address' we need to	*/
			/* match against both the source and destination	*/
			/* addresses.										*/

			/* Match against the source first.				*/
			is_match = ip_rte_map_addr_mask_array_match (&(match_info_ptr->match_term.match_value_array), socket_info_ptr->source_address);

			/* If the source address matched, return		*/
			/* immediately.									*/
			if (is_match)
				{
				break;
				}

			/* The source address did not match. Try the	*/
			/* destination address.							*/
			is_match = ip_rte_map_addr_mask_array_match (&(match_info_ptr->match_term.match_value_array), socket_info_ptr->dest_address);
			break;

		case IpC_Rte_Map_Match_Property_Source_IpAddress:
			/* Match against the source.					*/
			is_match = ip_rte_map_addr_mask_array_match (&(match_info_ptr->match_term.match_value_array), socket_info_ptr->source_address);
			break;

		case IpC_Rte_Map_Match_Property_Dest_IpAddress:
			/* Match against the source.					*/
			is_match = ip_rte_map_addr_mask_array_match (&(match_info_ptr->match_term.match_value_array), socket_info_ptr->dest_address);
			break;
		default:
			/* Should not occur.							*/
			is_match = OPC_FALSE;
			break;
		}

	/* Return the value of the is_match flag.				*/
	FRET (is_match);
	}

static Boolean
ip_rte_map_addr_mask_array_match (IpT_Rte_Map_Value_Array* addr_mask_array, InetT_Address address)
	{
	int						i;
	IpT_Address				ip_address;

	/** Look for a matching entry corresponding to the given	**/
	/** address in the array of address mask structures. If a	**/
	/** match is found, return true or false depending on the	**/
	/** value of the corresponding except flag.					**/

	FIN (ip_rte_map_addr_mask_array_match (addr_mask_array, address));

	/* This option is supported only for IPv4. For non IPv4		*/
	/* packets return false.									*/
	if (InetC_Addr_Family_v4 != inet_address_family_get (&address))
		{
		FRET (OPC_FALSE);
		}

	/* Extract the IPv4 address.								*/
	ip_address = inet_ipv4_address_get (address);

	/* Loop through the elements of the array looking for		*/
	/* a match.													*/
	for (i = 0; i < addr_mask_array->num_entries; i++)
		{
		/* Does the IP address match the ith entry.				*/
		if (ip_address_range_check (ip_address, &(addr_mask_array->value_array.match_address[i].address_range)))
			{
			/* We found a match. If except is false, return		*/
			/* true. If except is true, return false.			*/
			FRET (! (addr_mask_array->value_array.match_address[i].except));
			}
		}

	/* We looped through the entire array without finding a 	*/
	/* match. Return false.										*/
	FRET (OPC_FALSE);
	}

IpT_Rte_Map_Entry*
Ip_Rte_Map_From_Label_Get (IpT_Rte_Map_Table* rte_map_table_ptr, const char* rte_map_label)
	{
	IpT_Rte_Map_Entry*		rte_map_entry_ptr = OPC_NIL;
	
	FIN (Ip_Rte_Map_From_Label_Get (<args>));
	
	/* Obtain the current route map entry from the table of entries 	*/
	rte_map_entry_ptr = (IpT_Rte_Map_Entry *) prg_string_hash_table_item_get 
												(rte_map_table_ptr, rte_map_label);
	
	FRET (rte_map_entry_ptr);
	}


static PrgT_Vector*
ip_rte_map_redist_proto_str_parse (char* proto_list_str)
	{
	PrgT_Vector*	proto_vector_ptr;
	List*			proto_name_lptr;
	char			*proto_str;
	int				num_str, ith_str, ith_proto, proto_val;
	
	/** Parses a list containing a string of space separated protocols	**/
	/** and creates a vetor of OmsT_Sv_Range structures. The number 	**/
   	/** used for each protocol is the enum present in IpT_Rte_Prot_Type	**/	
	FIN (ip_rte_map_redist_proto_str_parse ());

	/* Split the string into a list of protocol names.	*/
	proto_name_lptr = prg_str_decomp (proto_list_str, " ");

	/* Translate all names to numbers.	*/
	num_str = op_prg_list_size (proto_name_lptr);

	/* Vector size is estimated at list size assuming all valid entries.	*/
	proto_vector_ptr = prg_vector_create (num_str, oms_sv_range_spec_free, oms_sv_range_spec_copy);

	for (ith_str = 0; ith_str < num_str; ith_str++)
		{
		proto_val = IPC_DYN_RTE_INVALID;
		
		proto_str = (char *) op_prg_list_remove (proto_name_lptr, OPC_LISTPOS_HEAD);

		/* TODO : Handle IS-IS.												*/
		
		if ((strcmp (proto_str, "connected") == 0) || (strcmp (proto_str, "direct") == 0))
			proto_val = IPC_DYN_RTE_DIRECTLY_CONNECTED;
		else
			{
			/* Loop through all known standard protocols.	*/
			for (ith_proto = 0; ith_proto < IPC_DYN_RTE_NUM; ith_proto++)
				{
				/* Perform case insensitive comparison.	*/
				if (prg_string_order_case_insensitive (proto_str, IpC_Dyn_Rte_Prot_Names [ith_proto]) == 0)
					{
					proto_val = ith_proto;
					break;
					}
				}
			}

		/* If the name corresponds to a valid protocol, add it to the vector.	*/
		if (IPC_DYN_RTE_INVALID != proto_val)
			{
			OmsT_Sv_Range_Spec* range_spec_ptr;
			range_spec_ptr = (OmsT_Sv_Range_Spec *) op_prg_mem_alloc (sizeof (OmsT_Sv_Range));
			range_spec_ptr->number_range.start_value = proto_val;
			range_spec_ptr->number_range.end_value = proto_val;
			prg_vector_append (proto_vector_ptr, range_spec_ptr);
			}	

		op_prg_mem_free (proto_str);
		}

	if (prg_vector_size (proto_vector_ptr) == 0)
		{
		prg_vector_destroy (proto_vector_ptr, OPC_TRUE);
		proto_vector_ptr = OPC_NIL;
		}

	op_prg_mem_free (proto_name_lptr);
	FRET (proto_vector_ptr);
	}
			
Boolean		
Ip_Rte_Map_Has_Set_Metric_Statement (IpT_Rte_Map_Entry* rte_map_entry_ptr)
	{
	IpT_Rte_Map_Term*		curr_term;
	IpT_Rte_Map_Set_Info*	set_info_ptr;
	IpT_Rte_Map_Set_Attr 	set_attr;
	int						term_idx, set_idx;
	int						total_terms, total_set_stmts;
	
	
	/* Check if this Route Map has a "set metric" statements in it		*/
	/* Return TRUE if the route map has the statement, FALSE if not		*/
	FIN (Ip_Rte_Map_Has_Set_Metric_Statement (<args>));

	if (rte_map_entry_ptr == NULL)
		{
		FRET (OPC_FALSE);
		}

	total_terms = rte_map_entry_ptr->term_size;

	for (term_idx = 0; term_idx < total_terms; term_idx++)
		{
		curr_term = rte_map_entry_ptr->term_array [term_idx];
		total_set_stmts = curr_term->set_info_size;

		for (set_idx = 0; set_idx < total_set_stmts; set_idx++)
			{
			set_info_ptr = curr_term->set_info_array + set_idx;
			set_attr = set_info_ptr->set_attr;

			if ((set_attr == IpC_Rte_Map_Set_Attr_Med) ||
				(set_attr == IpC_Rte_Map_Set_Attr_Metric) ||
				(set_attr == IpC_Rte_Map_Set_Attr_Igrp_Eigrp_Metric))
				{
				/* Found a "set metric" statement */
				FRET (OPC_TRUE);
				}
			}
		}
	
	FRET (OPC_FALSE);
	}

void		
ip_rte_map_callbacks_register (int proto, IpT_Rte_Map_Entry_Match_Proc match_proc, IpT_Rte_Map_Entry_Alter_Proc alter_proc)
	{
	FIN (ip_rte_map_callbacks_register ());
	
	rte_map_match_proc_array [proto] = match_proc;
	rte_map_alter_proc_array [proto] = alter_proc;

	FOUT;
	}

void
ip_rte_rpl_callbacks_register (int proto, DciT_Policy_Match_Callback match_proc, DciT_Policy_Set_Callback set_proc)
	{
	FIN (ip_rte_rpl_callbacks_register ());

	rpl_match_proc_array [proto] =  match_proc;
	rpl_set_proc_array [proto] =  set_proc;

	FOUT;
	}

void	
ip_rte_print_proc_register (int proto, IpT_Rte_Entry_Print_Proc print_proc)
	{
	FIN (ip_rte_print_proc_register ());

	rte_entry_print_proc [proto] = print_proc;

	FOUT;
	}
   	


		
IpT_Rte_Policy*	
Ip_Rte_Policy_Info_Get (const char* policy_name, struct IpT_Rte_Module_Data* iprmd_ptr)
	{
	IpT_Rte_Policy*		policy_info_ptr;
	IpT_Rte_Map_Entry*	rte_map_entry_ptr;
	
	/* Return reference to route map or RPL policy based on machine OS.	*/
	FIN (IpT_Rte_Policy_Info_Get ());

	if (ip_node_is_running_ios_xr (iprmd_ptr))
		{
		/* IOS XR means policy is an RPL policy.	*/
		/* RPLs are implemented using external API. This API must be initialized.	*/
		Ip_Rte_RPL_Init ();
		
		policy_info_ptr = (IpT_Rte_Policy *) op_prg_mem_alloc (sizeof (IpT_Rte_Policy));
		policy_info_ptr->type = IpC_Rte_Map_Type_RPL;
		policy_info_ptr->value.rpl_entry_ptr = (IpT_Rte_RPL_Entry *) op_prg_mem_alloc (sizeof (IpT_Rte_RPL_Entry));
		policy_info_ptr->value.rpl_entry_ptr->name = Ip_Rte_RPL_Info_Get (policy_name, 
			&policy_info_ptr->value.rpl_entry_ptr->params_lptr);
		}
	else
		{
		/* Not IOS XR means policy is a regular route map.	*/
		rte_map_entry_ptr = Ip_Rte_Map_From_Label_Get (iprmd_ptr->rte_map_table, policy_name);
		if (rte_map_entry_ptr == OPC_NIL)
			{
			policy_info_ptr = OPC_NIL;
			}
		else
			{
			policy_info_ptr = (IpT_Rte_Policy *) op_prg_mem_alloc (sizeof (IpT_Rte_Policy));
			policy_info_ptr->type = IpC_Rte_Map_Type_Route_Map;
			policy_info_ptr->value.rte_map_entry_ptr = rte_map_entry_ptr;
			}
		}

#ifndef OPD_NO_DEBUG
	if (TRACE)
	   Ip_Rte_Policy_Info_Print (policy_info_ptr);
#endif	

	FRET (policy_info_ptr);
	}

void
Ip_Rte_Policy_Info_Print (IpT_Rte_Policy* policy_ptr)
	{
	FIN (Ip_Rte_Policy_Info_Print ());

	if (policy_ptr->type == IpC_Rte_Map_Type_RPL)
		Ip_Rte_RPL_Print (policy_ptr->value.rpl_entry_ptr);
	else
		ip_rte_map_entry_print (policy_ptr->value.rte_map_entry_ptr);

	FOUT;
	}

Boolean
Ip_Rte_Policy_Apply (struct IpT_Rte_Module_Data* iprmd_ptr, IpT_Rte_Policy* policy_ptr, void* orig_entry_ptr, void* new_entry_ptr,
					Boolean redist, int src_proto, int dest_proto, Boolean* is_edited,
					void* protocol_state)
	{
	Boolean		result;
	IpT_Rte_Map_Action			action;
	
	FIN (Ip_Rte_Policy_Apply ());

	action = Ip_Rte_Policy_Apply_Core (iprmd_ptr, policy_ptr, orig_entry_ptr, new_entry_ptr,
					redist, src_proto, dest_proto, is_edited,protocol_state);
		
	result = (action == IpC_Rte_Map_Permit) || (action == IpC_Rte_Map_Accept);	
	FRET (result);
	}

IpT_Rte_Map_Action
Ip_Rte_Policy_Apply_Core (struct IpT_Rte_Module_Data* iprmd_ptr, IpT_Rte_Policy* policy_ptr, void* orig_entry_ptr, void* new_entry_ptr,
					Boolean redist, int src_proto, int dest_proto, Boolean* is_edited,
					void* protocol_state)
	{
	IpT_Rte_RPL_State			rpl_state;
	DciT_Policy_Ret_Code		ret_code;				
	char*						node_name;
	IpT_Rte_Map_Action			action;
	
	/** The _Core version returns the action specified in the policy, instead of translating it into Yes/No.	**/
	/** The result is still a simple Accept/Deny for RPL policies, but it is the raw action for route maps.		**/
	/** This allows the client to run a custom default policy for "No Match" situations. Some vendors want to 	**/
	/** reject by default, others want to accept.																**/
	FIN (Ip_Rte_Policy_Apply_Core ());

#ifndef OPD_NO_DEBUG
	if (TRACE)
		{
		op_prg_odb_print_major ("Applying policy:", OPC_NIL);
		Ip_Rte_Policy_Info_Print (policy_ptr);
		printf ("Original route: ");
		rte_entry_print_proc [src_proto](orig_entry_ptr);
		}
#endif

	if (policy_ptr->type == IpC_Rte_Map_Type_RPL)
		{
		rpl_state.iprmd_ptr = iprmd_ptr;
		rpl_state.orig_entry_ptr = orig_entry_ptr;
		rpl_state.new_entry_ptr = new_entry_ptr;
		rpl_state.src_proto	= src_proto;
		rpl_state.dest_proto = dest_proto;
		rpl_state.is_redist = redist;
		rpl_state.protocol_state = protocol_state;

		/* Get the node name from the hierarchical name, after the last dot.	*/
		node_name = strrchr (iprmd_ptr->node_name, '.');

		if (node_name != OPC_NIL)
			node_name++;
		else
			node_name = iprmd_ptr->node_name;

		ret_code = Ip_Rte_RPL_Policy_Apply (rpl_callback_handle_ptr, node_name, 
			policy_ptr->value.rpl_entry_ptr->name, policy_ptr->value.rpl_entry_ptr->params_lptr,
			&rpl_state);

		*is_edited = rpl_state.is_edited;

		/* If there is any problem with the policy, then return failure.	*/
		   
		switch (ret_code)
			{
			case DciC_Policy_Ret_Code_Failure:
			case DciC_Policy_Ret_Code_Drop:
			case DciC_Policy_Ret_Code_Node_Not_Found:
			case DciC_Policy_Ret_Code_Policy_Not_Found:
			case DciC_Policy_Ret_Code_Invalid_Statement:
			case DciC_Policy_Ret_Code_Params_Do_Not_Match:	
				action = IpC_Rte_Map_Deny;
				break;
			default:
				/* The remaining two cases are success and pass.	*/
				action = IpC_Rte_Map_Accept;
			}
				
		}
	else
		{
		action = Ip_Rte_Map_To_Route_Apply_Core (iprmd_ptr->rte_map_table, policy_ptr->value.rte_map_entry_ptr,
		   	orig_entry_ptr, new_entry_ptr, redist, iprmd_ptr->acl_as_path_table, iprmd_ptr->acl_comm_table,
	   		iprmd_ptr->acl_ext_table, iprmd_ptr->acl_pre_table, src_proto, dest_proto, is_edited);
		}

#ifndef OPD_NO_DEBUG
	if (TRACE)
		{
		char	msg_str [128] = "";
		printf ("\nAltered route: ");
		/* In some cases, the calling function does not pass a new_entry_ptr if it wants this	*/
		/* function to modify the original entry itself (e.g BGP neighbor policies).			*/
		if (OPC_NIL != new_entry_ptr)
			rte_entry_print_proc [dest_proto] (new_entry_ptr);
		else
			rte_entry_print_proc [dest_proto] (orig_entry_ptr);

		printf ("\nAction: %d\n", action);
		if (policy_ptr->type == IpC_Rte_Map_Type_RPL)
			{
			Ip_Rte_RPL_Ret_Code_To_String (msg_str, ret_code);
			printf ("Ret Code: %s\n", msg_str);
			}
		}
#endif

	FRET (action);
	}

Boolean
Ip_Rte_Policy_List_Apply (struct IpT_Rte_Module_Data* iprmd_ptr, List* policy_list_ptr, void* orig_entry_ptr, void* new_entry_ptr,
					Boolean redist, int src_proto, int dest_proto, Boolean* is_edited, void* protocol_state)
	{
	IpT_Rte_Map_Action	action;
	int 				num_policies, policy_index;
	IpT_Rte_Policy*		policy_ptr;
	
	FIN (Ip_Rte_Policy_List_Apply ());
	
	if (policy_list_ptr == OPC_NIL)
		{
		FRET (OPC_TRUE);
		}

	num_policies = op_prg_list_size (policy_list_ptr);

	for (policy_index = 0; policy_index < num_policies; policy_index++)
		{
		policy_ptr = (IpT_Rte_Policy *) op_prg_list_access (policy_list_ptr, policy_index);

		action = Ip_Rte_Policy_Apply_Core (iprmd_ptr, policy_ptr, orig_entry_ptr, new_entry_ptr, redist,
						src_proto, dest_proto, is_edited, protocol_state);
		
		if ((action == IpC_Rte_Map_Permit) || (action == IpC_Rte_Map_Accept))
			{
			/* One of the policies accepts the route. This is good enough.	*/
			FRET (OPC_TRUE);
			}
		if ((action == IpC_Rte_Map_Deny) || (action == IpC_Rte_Map_Discard) || (action == IpC_Rte_Map_Reject))
			{
			FRET (OPC_FALSE);
			}
		}

	FRET (OPC_FALSE);
	}

static const char*
Ip_Rte_RPL_Info_Get (const char* string, PrgT_List** arg_lpptr)
	{
	char policy_str [1024], *arg_start_pos, *arg_end_pos;
	const char* policy_name;
		
	/** Split a given string into policy name and optional argument list.	**/
	FIN (Ip_Rte_RPL_Info_Get ());

	/* Assumption: no parameter list.	*/
	*arg_lpptr = PRGC_NIL;
	
	/* Make local copy for our parsing.	*/
	strncpy (policy_str, string, 1023);

	/* If there are no brackets, then there are no parameters.	*/
	arg_start_pos = strchr (policy_str, '(');
	if (arg_start_pos == PRGC_NIL)
		{
		oms_string_white_space_trim (policy_str);
		policy_name = prg_string_const (policy_str);
		}
	else
		{
		/* Split the string into policy and arguments.	*/
		*arg_start_pos = '\0';
		oms_string_white_space_trim (policy_str);
		policy_name = prg_string_const (policy_str);

		arg_start_pos++;

		arg_end_pos = strchr (arg_start_pos, ')');
		if (arg_end_pos != PRGC_NIL)
			{
			int			num_args, arg_index;
		   	char*		arg;
			const char*	const_arg;
			
			/* Valid argument list.	*/
			*arg_end_pos = '\0';
		
			/* Parameters are separated by commas.	*/
			*arg_lpptr = prg_str_decomp (arg_start_pos, ",");

			/* Trim whitespaces from all arguments.	*/
			num_args = prg_list_size (*arg_lpptr);

			for (arg_index = 0; arg_index < num_args; arg_index++)
				{
				arg = (char *) prg_list_remove (*arg_lpptr, PRGC_LISTPOS_HEAD);
				oms_string_white_space_trim (arg);
				const_arg = prg_string_const (arg);
				prg_mem_free (arg);

				/* Reuse the same list. Put the treated string at the end	*/
			    /* so that it is not processed again.						*/
				prg_list_insert (*arg_lpptr, (void *) const_arg, PRGC_LISTPOS_TAIL);	
				}
			}
		} /* End if arguments are present	*/
	FRET (policy_name);
	}
	
static void
Ip_Rte_RPL_Print (IpT_Rte_RPL_Entry* rpl_entry_ptr)
	{
	char	arg_list_str [1024];
	FIN (Ip_Rte_RPL_Print ());

	arg_list_str [0] = '\0';
	printf ("RPL Entry: %s\t", rpl_entry_ptr->name);
	Ip_Rte_RPL_Value_List_To_String (arg_list_str, rpl_entry_ptr->params_lptr);
	printf ("%s\n", arg_list_str);

	FOUT;
	}
		   	
static void				
Ip_Rte_RPL_Init (void)
	{
	static Boolean		first_time = OPC_TRUE;
	PrgT_Dl_Shobj		shared_obj;
	RPL_Init_Func		init_func;	
	const char*				net_name;
	
	FIN (Ip_Rte_RPL_Init ());

	if (first_time)
		{
		/* Load the functions needed to initialize and use the external API.	*/
		if (prg_dl_shobj_load ("dci_common_apis", &shared_obj) == PrgC_Compcode_Failure) 	
			{
			op_sim_error (OPC_SIM_ERROR_WARNING, "Unable to load dci_common_apis",
				"in function Ip_Rte_RPL_Init () (in ip_rte_map_support.ex.c)");
			}

		init_func = (RPL_Init_Func) prg_dl_sym_get (&shared_obj, "Dci_Policy_Interpreter_Init");
		Ip_Rte_RPL_Policy_Apply = (RPL_Policy_Func) prg_dl_sym_get (&shared_obj, "Dci_Policy_Interpreter_Policy_Apply");

		net_name = Oms_Sim_Attr_Net_Name_Get ();

		rpl_callback_handle_ptr = init_func ("DES", net_name, Ip_Rte_RPL_Set, Ip_Rte_RPL_Match); 

		if (op_prg_odb_ltrace_active ("rte_policy"))
			{
			op_prg_odb_print_major ("Loading RPL APIs", OPC_NIL);
			printf ("Callback for %s: %p\n", net_name, rpl_callback_handle_ptr);
			}

		first_time = OPC_FALSE;
		}
	FOUT;
	}

DciT_Policy_Ret_Code
Ip_Rte_RPL_Match (void* state, DciT_Policy_Property property, DciT_Policy_Match_Condition condition,
  PrgT_List* value_lptr)
	{
	DciT_Policy_Ret_Code	ret_code;
	IpT_Rte_RPL_State*	rpl_state_ptr;
#ifndef OPD_NO_DEBUG
	char msg_str [2056] = "";
#endif


	FIN (IpT_Rte_RPL_Match ());

	rpl_state_ptr = (IpT_Rte_RPL_State *) state;

#ifndef OPD_NO_DEBUG
	if (TRACE)
		{
		/* Value lptr may be freed during the call to match proc. Hence we must build the string before the call.	*/
		Ip_Rte_RPL_Property_To_String (msg_str, property);
		strcat (msg_str, " ");
		Ip_Rte_RPL_Match_Cond_To_String (msg_str, condition);
		strcat (msg_str, " ");
		Ip_Rte_RPL_Value_List_To_String (msg_str, value_lptr);
		strcat (msg_str, " :  ");
		}
#endif

	/* Call the match proc for the source protocol, since only the protocol can make	*/
	/* sense of the source route entry.													*/
	ret_code = rpl_match_proc_array [rpl_state_ptr->src_proto] (state, property, condition, value_lptr);

#ifndef OPD_NO_DEBUG
	if (TRACE)
		{
		Ip_Rte_RPL_Ret_Code_To_String (msg_str, ret_code);
		printf (msg_str);
		printf ("\n");
		}
#endif

	FRET (ret_code);
	}

DciT_Policy_Ret_Code
Ip_Rte_RPL_Set (void* state, DciT_Policy_Property property, DciT_Policy_Set_Operation operation,
  PrgT_List* value_lptr)
	{
	DciT_Policy_Ret_Code	ret_code;
	IpT_Rte_RPL_State*	rpl_state_ptr;

	FIN (Ip_Rte_RPL_Set ());

	rpl_state_ptr = (IpT_Rte_RPL_State *) state;

	/* Call the set proc for the target protocol, since only the protocol can make	*/
	/* sense of the target route entry.												*/
	ret_code = rpl_set_proc_array [rpl_state_ptr->dest_proto] (state, property, operation, value_lptr);

#ifndef OPD_NO_DEBUG
	if (TRACE)
		{
		char msg_str [2056] = "";

		Ip_Rte_RPL_Property_To_String (msg_str, property);
		strcat (msg_str, " ");
		Ip_Rte_RPL_Set_Oper_To_String (msg_str, operation);
		strcat (msg_str, " ");
		Ip_Rte_RPL_Value_List_To_String (msg_str, value_lptr);
		strcat (msg_str, " : ");
		Ip_Rte_RPL_Ret_Code_To_String (msg_str, ret_code);
		printf (msg_str);
		printf ("\n");
		}
#endif


	FRET (ret_code);
	}

void				
Ip_Rte_RPL_Match_Cond_To_String (char* msg_str, DciT_Policy_Match_Condition match_cond)
	{
	const char*		enum_str;
	/** Append string version of enum to end of given string.	**/
	FIN (Ip_Rte_RPL_Match_Cond_To_String ());

	switch (match_cond)
		{
		case DciC_Policy_Match_Condition_None:
			enum_str = "None";
			break;
			
		case DciC_Policy_Match_Condition_In:
			enum_str = "In";
			break;
			
		case DciC_Policy_Match_Condition_Is_Local:
			enum_str = "Is local";
			break;
			
		case DciC_Policy_Match_Condition_Neighbor_Is:
			enum_str = "Neighbor is";
			break;
			
		case DciC_Policy_Match_Condition_Originates_From:
			enum_str = "Originates from";
			break;
			
		case DciC_Policy_Match_Condition_Passes_Through:
			enum_str = "Passes through";
			break;
			
		case DciC_Policy_Match_Condition_Is_Empty:
			enum_str = "Is empty";
			break;
			
		case DciC_Policy_Match_Condition_Matches_Any:
			enum_str = "Matches any";
			break;
			
		case DciC_Policy_Match_Condition_Matches_Every:
			enum_str = "Matches every";
			break;
			
		case DciC_Policy_Match_Condition_Eq:
			enum_str = "Eq";
			break;
			
		case DciC_Policy_Match_Condition_Is:
			enum_str = "Is";
			break;
			
		case DciC_Policy_Match_Condition_Ge:
			enum_str = "Ge";
			break;
			
		case DciC_Policy_Match_Condition_Le:
			enum_str = "Le";
			break;
			
		case DciC_Policy_Match_Condition_All:
			enum_str = "All";
			break;
		
		default:
			enum_str = "Unknown";	
		}

	strcat (msg_str, enum_str);

	FOUT;
	}
void
Ip_Rte_RPL_Set_Oper_To_String (char* msg_str, DciT_Policy_Set_Operation set_oper)
	{
	const char*		enum_str;
	
	/** Concat string version of enum to given string.	**/
	FIN (Ip_Rte_RPL_Set_Oper_To_String ());

	switch (set_oper)
		{
		case DciC_Policy_Set_Operation_None:
			enum_str = "None";
			break;
		case DciC_Policy_Set_Operation_Apply:
			enum_str = "Apply";
			break;
		case DciC_Policy_Set_Operation_Delete:
			enum_str = "Delete";
			break;
		case DciC_Policy_Set_Operation_Drop:
			enum_str = "Drop";
			break;
		case DciC_Policy_Set_Operation_Pass:
			enum_str = "Pass";
			break;
		case DciC_Policy_Set_Operation_Prefix_Set:
			enum_str = "Prefix set";
			break;
		case DciC_Policy_Set_Operation_Prepend:
			enum_str = "Prepend";
			break;
		case DciC_Policy_Set_Operation_Set:
			enum_str = "Set";
			break;
		case DciC_Policy_Set_Operation_Set_Additive:
			enum_str = "Set additive";
			break;
		case DciC_Policy_Set_Operation_Suppress_Route:
			enum_str = "Suppress route";
			break;
		case DciC_Policy_Set_Operation_Conditional_Statement:
			enum_str = "Conditional statement";
			break;
		case DciC_Policy_Set_Operation_All:
			enum_str = "All";
			break;
		default:
			enum_str = "Unknown";
		}
	strcat (msg_str, enum_str);

	FOUT;
	}
	
void
Ip_Rte_RPL_Property_To_String (char* msg_str, DciT_Policy_Property property)
	{
	const char*		enum_str;
	/** Concat property string value to given string.	**/
	FIN (Ip_Rte_RPL_Property_To_String ());

	switch (property)
		{
		case 	DciC_Policy_Property_None:
			enum_str = "None";
			break;	
		case	DciC_Policy_Property_AS_Path:
			enum_str = "AS Path";
			break;
		case DciC_Policy_Property_AS_Path_Exact:
			enum_str = "AS Path Exact";
			break;
		case DciC_Policy_Property_AS_Path_Length:
			enum_str = "AS Path Length";
			break;
		case DciC_Policy_Property_AS_Path_Unique_Length:
			enum_str = "AS Path Unique Length";
			break;
		case	DciC_Policy_Property_Community:
			enum_str = "Community";
			break;
		case DciC_Policy_Property_Community_In:
			enum_str = "Community In";
			break;
		case DciC_Policy_Property_Community_Not_In:
			enum_str = "Community Not In";
			break;
		case DciC_Policy_Property_Cost:
			enum_str = "Cost";
			break;
		case DciC_Policy_Property_Dampening:
			enum_str = "Dampening";
			break;
		case DciC_Policy_Property_Destination:
			enum_str = "Destination";
			break;
		case DciC_Policy_Property_Ext_Community:
			enum_str = "Ext Community";
			break;
		case DciC_Policy_Property_Ext_Community_In:
			enum_str = "Ext Community In";
			break;
		case DciC_Policy_Property_Ext_Community_Not_In:
			enum_str = "Ext Community Not In";
			break;
		case DciC_Policy_Property_Level:
			enum_str = "Level";
			break;
		case DciC_Policy_Property_Local_Preference:
			enum_str = "Local Preference";
			break;
		case DciC_Policy_Property_Med:
			enum_str = "MED";
			break;
		case DciC_Policy_Property_Metric:
			enum_str = "Metric";
			break;
		case DciC_Policy_Property_Metric_Type:
			enum_str = "Metric Type";
			break;
		case DciC_Policy_Property_Next_Hop:
			enum_str = "Next Hop";
			break;
		case DciC_Policy_Property_Origin:
			enum_str = "Origin";
			break;
		case DciC_Policy_Property_Rib_Has_Route:
			enum_str = "RIB has route";
			break;
		case DciC_Policy_Property_Route_Type:
			enum_str = "Route type";
			break;
		case DciC_Policy_Property_Source:
			enum_str = "Source";
			break;
		case DciC_Policy_Property_Tag:
			enum_str = "Tag";
			break;
		case DciC_Policy_Property_Traffic_Index:
			enum_str = "Traffic Index";
			break;
		case DciC_Policy_Property_Weight:
			enum_str = "Weight";
			break;
		case DciC_Policy_Property_All:
			enum_str = "All";
			break;
		default:
			enum_str = "Unknown";	
		}
	strcat (msg_str, enum_str);

	FOUT;
	}
			

void
Ip_Rte_RPL_Value_List_To_String (char* msg_str, PrgT_List* value_lptr)
	{
	char*	value_str;
	int		num_values, value_index;
   	
	/** Concat list of values to given string.	**/
	FIN (Ip_Rte_RPL_Value_List_To_String ());
	
	if (value_lptr == OPC_NIL)
		FOUT;

	num_values = op_prg_list_size (value_lptr);

	for (value_index = 0; value_index < num_values; value_index++)
		{
		value_str = (char *) op_prg_list_access (value_lptr, value_index);

		if (value_index == 0)
			strcat (msg_str, "(");
		else
			strcat (msg_str, ",");
		
		strcat (msg_str, value_str);

		if (value_index == num_values - 1)
			strcat (msg_str, ")");
		}

	FOUT;
	}
		
void
Ip_Rte_RPL_Ret_Code_To_String (char* msg_str, DciT_Policy_Ret_Code code)
	{
	char*	enum_str;
	FIN (Ip_Rte_RPL_Ret_Code_To_String ());	

	switch (code)
		{
		case DciC_Policy_Ret_Code_Failure:
			enum_str = "Failure";
			break;
		case DciC_Policy_Ret_Code_Success:
			enum_str = "Success";
			break;	
		case DciC_Policy_Ret_Code_Pass:
			enum_str = "Pass";
			break;
		case DciC_Policy_Ret_Code_Drop:
			enum_str = "Drop";
			break;
		case DciC_Policy_Ret_Code_Node_Not_Found:
			enum_str = "Node not found";
			break;
		case DciC_Policy_Ret_Code_Policy_Not_Found:
			enum_str = "Policy not found";
			break;
		case DciC_Policy_Ret_Code_Invalid_Statement:
			enum_str = "Invalid statement";
			break;
		case DciC_Policy_Ret_Code_Params_Do_Not_Match:
			enum_str = "Parameters do not match";
			break;
		default:
			enum_str = "Unknown";
		}
	strcat (msg_str, enum_str);
	
	FOUT;
	}	

Compcode	
ip_rte_rpl_prefix_parse (const char* prefix_str, InetT_Address_Range* addr_range_ptr, OpT_uInt8* ge_value_ptr,
	OpT_uInt8* le_value_ptr)
	{
	char		prefix_str_array [256];
	char*		suffix_str, *ge_str, *le_str, *eq_str, *whitespace;
   	int			le_value = -1, ge_value = -1, eq_value = -1;	
	int			mask_length;
	Compcode	compcode = OPC_COMPCODE_SUCCESS;
	
	FIN (ip_rte_rpl_prefix_parse ());

	/* Copy string for local use.	*/
	strcpy (prefix_str_array, prefix_str);

	/* First portion of the string will be a prefix in CIDR.	*/
	suffix_str = strchr (prefix_str_array, ' ');
	if (suffix_str != OPC_NIL)
		{
		*suffix_str = '\0';
		suffix_str++;
		}

	*addr_range_ptr = inet_address_range_parse (prefix_str_array);
	mask_length = inet_address_range_mask_len_get (addr_range_ptr);

	/* If an eq value is specified, then that is the only one we need.	*/
	if (suffix_str != OPC_NIL)
		{
		eq_str = strstr (suffix_str, "eq");

		if (eq_str != OPC_NIL)
			{
			/* Move the pointer by three positions (e,q, and a space).	*/
			eq_str += 3;
			eq_value = atoi (eq_str);

			/* EQ is implemented by setting both GE and LE to the same value.	*/
		   ge_value = le_value = eq_value;	
			}
		else
			{
			/* No eq value. Look for ge and le values.	*/
			ge_str = strstr (suffix_str, "ge");
			le_str = strstr (suffix_str, "le");
			
			if (ge_str != OPC_NIL)
				{
				/* Some ge value has been specified. Mark the beginning and end of this portion.	*/
				/* Beginning of number is three positions to the right (after g, e and a space).	*/
				ge_str += 3;

				whitespace = strchr (ge_str, ' ');
				if (whitespace != OPC_NIL)
					*whitespace = '\0';

				ge_value = atoi (ge_str);
				}

			if (le_str != OPC_NIL)
				{
				/* Some le value has been specified. Mark the beginning and end of this portion.	*/
				/* Beginning of number is three positions to the right (after l, e and a space).	*/
				le_str += 3;

				whitespace = strchr (le_str, ' ');
				
				if (whitespace != OPC_NIL)
					*whitespace = '\0';

				le_value = atoi (le_str);
				}
			}
		}

	/* Handle defaults....	*/
	if ((ge_value == -1) && (le_value == -1))
		ge_value = le_value = mask_length;
	
	else if (le_value == -1)
		le_value = (inet_address_range_family_get (addr_range_ptr) == InetC_Addr_Family_v4) ? 32 : 128;
	
	else if (ge_value == -1)
		ge_value = 0;

	/* ... and errors.	*/
	if (!inet_address_range_valid (*addr_range_ptr) ||
		(ge_value > le_value) || 
		((inet_address_range_family_get (addr_range_ptr) == InetC_Addr_Family_v4) && (ge_value > 32)) ||
		((inet_address_range_family_get (addr_range_ptr) == InetC_Addr_Family_v6) && (ge_value > 128)))
		{
   		compcode = OPC_COMPCODE_FAILURE;
		
#ifndef OPD_NO_DEBUG 
		if (TRACE)
			op_prg_odb_print_major ("Invalid prefix set element", prefix_str, OPC_NIL);
#endif
		}
	
	*ge_value_ptr = (OpT_uInt8) ge_value;
	*le_value_ptr = (OpT_uInt8) le_value;

	FRET (compcode);
	}
	
Boolean		
ip_rte_rpl_prefix_match (InetT_Address_Range* addr_range_ptr, PrgT_List* prefix_str_lptr)
	{
	Boolean					match = OPC_FALSE;
	int						num_ranges, range_index;
	const char*				range_str;
	InetT_Address_Range		match_addr_range;
	OpT_uInt8				le_value, ge_value;
	InetT_Subnet_Mask		match_mask, incoming_mask_len;
	Compcode				prefix_status;
	InetT_Address			masked_incoming_addr, match_addr, incoming_addr;	
	
	/** Match given address range with each of the ranges present in the string list.	**/
	/** Return TRUE if at least one of the ranges in the list is a match. Ranges in the	**/
	/** string may contain LE/GE values.												**/
	FIN (ip_rte_rpl_prefix_match ());

	num_ranges = prg_list_size (prefix_str_lptr);
	for (range_index = 0; range_index < num_ranges; range_index++)
		{
		range_str = (const char*) prg_list_access (prefix_str_lptr, range_index);

		/* Break the range into a prefix, LE value and a GE value.	*/
		prefix_status = ip_rte_rpl_prefix_parse (range_str, &match_addr_range, &ge_value, &le_value);

		if (prefix_status == OPC_COMPCODE_SUCCESS)
			{
			/* A valid string was specified. This can be used for matching.	*/

			/* First match addresses. The mask specified in the match condition must be 	*/
			/* applied to the incoming and matching addresses.								*/
			match_addr = inet_address_range_addr_get_fast (&match_addr_range);
			match_mask = inet_address_range_mask_get (&match_addr_range);
			incoming_addr = inet_address_range_addr_get_fast (addr_range_ptr);

			masked_incoming_addr = inet_address_mask (incoming_addr, match_mask);

			if (inet_address_equal (masked_incoming_addr, match_addr))
				{
				inet_address_destroy (masked_incoming_addr);
				inet_address_range_destroy (&match_addr_range);
				/* Address check has succeeded. Now check for masks.	*/
				incoming_mask_len = inet_address_range_mask_len_get (addr_range_ptr);

				if ((incoming_mask_len >= ge_value) && (incoming_mask_len <= le_value))
					{
					match = OPC_TRUE;
#ifndef OPD_NO_DEBUG
					if (TRACE)
						{
						char	prefix_str [INETC_ADDR_RANGE_STR_LEN];
						inet_address_range_print (prefix_str, addr_range_ptr);
						op_prg_odb_print_major ("Matched prefix", prefix_str, "against", range_str, OPC_NIL);
						}
#endif
					break;
					}
				}
			inet_address_destroy (masked_incoming_addr);
			inet_address_range_destroy (&match_addr_range);
			}
		}

	FRET (match);
	}
	
	
Boolean		
ip_rte_rpl_address_match (InetT_Address* addr_ptr, PrgT_List* prefix_str_lptr)
	{
	Boolean					match = OPC_FALSE;
	int						num_ranges, range_index;
	const char*				range_str;
	InetT_Address_Range		match_addr_range;
	Compcode				prefix_status;
	OpT_uInt8				le_value, ge_value;
	
	FIN (ip_rte_rpl_address_match ());

	num_ranges = prg_list_size (prefix_str_lptr);
	for (range_index = 0; range_index < num_ranges; range_index++)
		{
		range_str = (const char*) prg_list_access (prefix_str_lptr, range_index);

		/* Break the range into a prefix, LE value and a GE value.	*/
		/* LE and GE values are ignored when matching an address.	*/
		prefix_status = ip_rte_rpl_prefix_parse (range_str, &match_addr_range, &ge_value, &le_value);

		if (prefix_status == OPC_COMPCODE_SUCCESS)
			{
			match = inet_address_range_check (*addr_ptr, &match_addr_range);
			inet_address_range_destroy (&match_addr_range);

			if (match)
				{
#ifndef OPD_NO_DEBUG
				if (TRACE)
					{
					char	addr_str [INETC_ADDR_STR_LEN];
					inet_address_print (addr_str, *addr_ptr);
					op_prg_odb_print_major ("Matched address ", addr_str, "against prefix ", range_str, OPC_NIL);
					}
#endif
				break;
				}
			}
		}

	FRET (match);
	}

Boolean
ip_rte_rpl_integer_string_match (unsigned int incoming_value, DciT_Policy_Match_Condition cond, const char* match_value_str)
	{
	int			match_value;
	Boolean		match;
	
	FIN (ip_rte_rpl_integer_string_match ());

	match_value = atoi (match_value_str);

	/* The condition "is" is the same as condition "eq".	*/
	if (((cond == DciC_Policy_Match_Condition_Eq) && (incoming_value == match_value)) ||
		((cond == DciC_Policy_Match_Condition_Is) && (incoming_value == match_value)) ||
		((cond == DciC_Policy_Match_Condition_Ge) && (incoming_value >= match_value)) ||
		((cond == DciC_Policy_Match_Condition_Le) && (incoming_value <= match_value)))
		match = OPC_TRUE;

	else
		match = OPC_FALSE;

	FRET (match);
	}

		
IpT_Rte_Map_Entry* Ip_Rte_Map_Entry_Default_Create (const char* name, IpT_Rte_Map_Action action)
	{
	IpT_Rte_Map_Entry* entry_ptr;

	/** Create a route map with a default action. Match and set terms will be NIL.	**/
	/** This will be used by routing protocols to create explicit deny-all and 		**/
	/** accept-all route maps.														**/			
	FIN (Ip_Rte_Map_Entry_Default_Create ());

	entry_ptr = ip_rte_map_entry_create (name, "None" /* next label */, 1 /* number of terms */);
	entry_ptr->term_array [0] = (IpT_Rte_Map_Term *) op_prg_mem_alloc (sizeof (IpT_Rte_Map_Term));
	entry_ptr->term_size = 1;
	entry_ptr->term_array [0]->match_info_array = OPC_NIL;
	entry_ptr->term_array [0]->match_info_size = 0;
	entry_ptr->term_array [0]->set_info_array = OPC_NIL;
	entry_ptr->term_array [0]->set_info_size = 0;
	entry_ptr->term_array [0]->action = action;
	entry_ptr->term_array [0]->term_name = prg_string_copy ("_op_default_term");

	FRET (entry_ptr);
	}

IpT_Rte_Policy*		
Ip_Rte_Policy_Default_Create (const char* name, IpT_Rte_Map_Action action)
	{
	IpT_Rte_Policy* policy_info_ptr;
	
	/** This function must be called for route map type policies only.	**/
	FIN (Ip_Rte_Policy_Default_Create ());
	
	policy_info_ptr = (IpT_Rte_Policy *) op_prg_mem_alloc (sizeof (IpT_Rte_Policy));
	policy_info_ptr->type = IpC_Rte_Map_Type_Route_Map;
	policy_info_ptr->value.rte_map_entry_ptr = Ip_Rte_Map_Entry_Default_Create (name, action);

	FRET (policy_info_ptr);
	}
