/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/rrp/hsrp.pr.c (75134 bytes, 1874 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* Process model C form file: hsrp.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char hsrp_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_runsim 7 6B12F4DF 6B12F4DF 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                 ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

#include <stdlib.h>
#include <opnet.h>
#include <hsrp.h>
#include <oms_pr.h>
#include <oms_tan.h>
#include <ip_observer.h>
#include <oms_string_support.h>
#include <bridge_support.h>
#include <ip_support.h>

/* Define traces to be used																	*/
#define		LTRACE_ACTIVE					(op_sim_debug () && op_prg_odb_ltrace_active ("hsrp"))


/* Variables visible to all HSRP processes.	*/
static Boolean		hsrp_init_tasks_done			= OPC_FALSE;
	
/* Function declarations.	*/
	
static void								hsrp_ifaces_parse (void);
static void								hsrp_process_packet_arrival (void);
static void								hsrp_event_info_get (void);
static void								hsrp_process_link_fail_rec (void);
static void								hsrp_invoke_all_groups (void);
static int								hsrp_total_groups_on_sub_ifaces_get (int num_hsrp_ifaces, 
											Objid hsrp_params_comp_objid);

static HsrpT_Virtual_Addr_Info** 		hsrp_groups_start (int num_hsrp_ifaces, Objid hsrp_params_comp_objid, 
											char* phy_iface_name, int total_phy_iface_groups, int* num_hsrp_groups_ptr);

static HsrpT_Virtual_Addr_Info** 		hsrp_virtual_addr_array_register (Prohandle hsrp_group_prohandle,
											int num_groups, const char* iface_name);

static HsrpT_Group_Node_Stathandles*	hsrp_node_stathandles_get (char* hsrp_group_string);
static HsrpT_Group_Stathandles* 	 	hsrp_group_stathandles_get (char* annotate_str);
static Boolean							hsrp_check_iface_is_vlan (char* iface_name, int* num_vlan_ifaces_ptr);
static HsrpT_Virtual_Addr_Info**		hsrp_virtual_addrs_array_for_rsm_iface_get (int num_hsrp_ifaces, Objid hsrp_params_comp_objid);
static int								hsrp_num_hsrp_groups_on_vlan_get (int num_hsrp_ifaces, Objid hsrp_params_comp_objid);
static void								hsrp_add_process_interested_in_iface (PrgT_String_Hash_Table* interested_procs_hash_table_ptr, 
											char* iface_name, Prohandle* groups_prohandle_ptr);
static Objid							hsrp_msfc_non_designated_group_objid_get (Objid hsrp_objid, const char* parent_iface_name,
											const char* iface_name, int group_number);


/* End of Header Block */

#if !defined (VOSD_NO_FIN)
#undef	BIN
#undef	BOUT
#define	BIN		FIN_LOCAL_FIELD(_op_last_line_passed) = __LINE__ - _op_block_origin;
#define	BOUT	BIN
#define	BINIT	FIN_LOCAL_FIELD(_op_last_line_passed) = 0; _op_block_origin = __LINE__;
#else
#define	BINIT
#endif /* #if !defined (VOSD_NO_FIN) */



/* State variable definitions */
typedef struct
	{
	/* Internal state tracking for FSM */
	FSM_SYS_STATE
	/* State Variables */
	PrgT_String_Hash_Table*			hsrp_group_hash_table                           ;
	HsrpT_Event	            		event_info                                      ;
	PrgT_String_Hash_Table*			hsrp_group_stathandle_hash_table                ;
	Ici*	                   		udp_com_ici_ptr                                 ;
	Prohandle	              		my_prohandle                                    ;
	HsrpT_Virtual_Addr_Info**			rsm_iface_virtual_addrs_array_ptr               ;
	List*	                  		vlan_names_lptr                                 ;
	int	                    		num_vlan_groups                                 ;
	} hsrp_state;

#define hsrp_group_hash_table   		op_sv_ptr->hsrp_group_hash_table
#define event_info              		op_sv_ptr->event_info
#define hsrp_group_stathandle_hash_table		op_sv_ptr->hsrp_group_stathandle_hash_table
#define udp_com_ici_ptr         		op_sv_ptr->udp_com_ici_ptr
#define my_prohandle            		op_sv_ptr->my_prohandle
#define rsm_iface_virtual_addrs_array_ptr		op_sv_ptr->rsm_iface_virtual_addrs_array_ptr
#define vlan_names_lptr         		op_sv_ptr->vlan_names_lptr
#define num_vlan_groups         		op_sv_ptr->num_vlan_groups

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	hsrp_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((hsrp_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void
hsrp_ifaces_parse ()
	{
	int							num_hsrp_ifaces					= 0;
	Objid						hsrp_params_comp_objid			= OPC_OBJID_INVALID;
	HsrpT_Event*				ev_ptr 							= OPC_NIL;
	char						node_hname [OMSC_HNAME_MAX_LEN];
	Objid						module_objid;
	Objid						node_objid;
	int							num_hsrp_groups 				= 0;
	char						msg1 [256];
	
	/** This function checks if there are any HSP interfaces, and then	**/
	/** call a function hsrp_groups_start to parse the interfaces and	**/
	/** start hsrp_group prcess for each group							**/
	FIN (hsrp_ifaces_parse (<args>));
	
	/* Obtain the process id of this module.							*/
	module_objid 	= op_id_self ();
	
	/* Obtain the node ID of the node where this process resides.		*/
	node_objid = op_topo_parent (module_objid);
	
	/* Get the HSRP parameters' object ID								*/
	op_ima_obj_attr_get (module_objid, "HSRP Parameters", &hsrp_params_comp_objid);
	
	/* Get the number of HSRP interfaces								*/
	num_hsrp_ifaces = op_topo_child_count (hsrp_params_comp_objid, OPC_OBJTYPE_GENERIC);
	
	/* If the number of hsrp interfaces is more than 0 then parse		*/
	/* the interface and start hsrp_group process for wach group		*/
	if (num_hsrp_ifaces > 0)
		{
		/* Start all the HSRP Groups configured							*/
		hsrp_groups_start (num_hsrp_ifaces, hsrp_params_comp_objid, OPC_NIL, OPC_INT_INVALID, &num_hsrp_groups);
		
		/* Set the event info pointer									*/
		ev_ptr 					= (HsrpT_Event*) op_prg_mem_alloc (sizeof(HsrpT_Event));
		ev_ptr->ev_type 		= HsrpC_Event_Node_Fail_Rec;
		ev_ptr->pkt_ptr 		= OPC_NIL;
		ev_ptr->group_info_ptr 	= OPC_NIL;
		ev_ptr->intf_index 		= IPC_INTF_INDEX_INVALID;
		ev_ptr->iface_name 		= OPC_NIL;	
		ev_ptr->prohandle_lptr	= OPC_NIL;
	
		/* If number of groups is greater than 0 then register with		*/
		/* the observer package 										*/
		if (num_hsrp_groups > 0)
			{
			/* Get the heirarchical name for this node					*/
			oms_tan_hname_get (node_objid, node_hname);
			
			ip_observer_client_register (node_objid, IPC_INTRPT_TYPE_FAILREC_SPECIFIC_NODE, OPC_NIL, 
				node_hname, my_prohandle, module_objid, (void*) ev_ptr);
		
			/* Write debug info											*/
			if (op_prg_odb_ltrace_active ("hsrp_fail_rec"))
				{
				sprintf (msg1, "Registering Node Name <%s> with IP Observer Package", node_hname);
			
				op_prg_odb_print_major ("HSRP: <hsrp_ifaces_parse>", msg1, OPC_NIL);
				}
			}
		
		/* Read the simulation efficiency attributes (read once and		*/
		/* cache the value). Stop time is initialized to -1 and read	*/
		/* in once from global attribute.								*/
		if (hsrp_init_tasks_done == OPC_FALSE)
			{
			hsrp_log_handles_init ();
			
			/* Create well known HSRP multicast address					*/	
			HsrpI_Mcast_Address = ip_address_create ("224.0.0.2");
			hsrp_init_tasks_done = OPC_TRUE;
			}

		}
	
	/* The group stathandles hash table is no longer required.	*/
	prg_string_hash_table_free (hsrp_group_stathandle_hash_table);
	
	/* Make sure that HSRP is configured on this node. If no then 		*/
	/* destroy this process as it is not required on this node			*/
	if ((num_hsrp_ifaces <= 0) || (num_hsrp_groups <= 0))
		{
		/* Before destroying self, free up any allocated memory.	*/		
		prg_string_hash_table_free (hsrp_group_hash_table);
		
		op_pro_destroy_options (my_prohandle, OPC_PRO_DESTROY_OPT_NONE);
		}
			
	FOUT;
	}

static HsrpT_Virtual_Addr_Info**
hsrp_groups_start (int num_hsrp_ifaces, Objid hsrp_params_comp_objid, char* phy_iface_name, int total_phy_iface_groups, int* num_hsrp_groups_ptr)
	{
	void*						dummy_argument;
	int							group_id						= 255;
	int							iface_priority					= 0;
	int							total_hsrp_groups			 	= 0;
	int							num_hsrp_sub_ifaces				= 0;
	int							index							= 0;
	int							num_groups						= 0;
	int							group_index						= 0;
	int							tracking_index					= 0;
	int							num_ifaces_tracked				= 0;
	int							hsrp_tracked_iface_priority		= 0;
	int							iface_addr_array_index			= 0;
	int							total_iface_addr_array_cells	= 0;
	int							num_vlan_ifaces					= -1;	
	char						hsrp_group_string 				[HSRPC_SIZEOF_CHAR_ARRAY];
	char						iface_name 						[HSRPC_SIZEOF_CHAR_ARRAY];
	char						tracked_iface_name 				[HSRPC_SIZEOF_CHAR_ARRAY];
	char						virtual_ip_addr_str 			[HSRPC_SIZEOF_CHAR_ARRAY];
	char						virtual_mac_addr_str 			[HSRPC_SIZEOF_CHAR_ARRAY];
	char						virtual_sec_ip_addr_str 		[HSRPC_SIZEOF_CHAR_ARRAY];
	char						group_name 						[HSRPC_SIZEOF_CHAR_ARRAY];
	char						msg1 [256], msg2 [256];
	double						hsrp_groups_hold_time			= 0.0;
	double						hsrp_groups_hello_interval		= 0.0;
	double						hsrp_groups_preempt_delay 		= -1.0;
	double						hsrp_groups_iface_delay			= -1.0;
	double						hsrp_groups_rtr_reload_delay	= -1.0;
	Boolean						hsrp_groups_preempt_status 		= OPC_FALSE;
	Boolean						hsrp_standby_delay_status		= OPC_FALSE;
	Boolean						iface_hsrp_status 				= OPC_FALSE;
	HsrpT_Group_Info*			hsrp_group_info_ptr 			= OPC_NIL;
	HsrpT_Tracking_Info**		iface_tracking_array_ptr 		= OPC_NIL;
	HsrpT_Tracking_Info*		iface_tracking_info_ptr 		= OPC_NIL;
	HsrpT_Virtual_Addr_Info*	virtual_addrs_info_ptr 			= OPC_NIL;
	HsrpT_Virtual_Addr_Info**	iface_virtual_addrs_array_ptr	= OPC_NIL;
	InetT_Address*				virtual_sec_ip_addr_ptr			= OPC_NIL;
	HsrpT_Event*				ev_ptr 							= OPC_NIL;
	Objid						module_objid;
	Objid						node_objid;
	Objid						hsrp_iface_row_objid			= OPC_OBJID_INVALID;
	Objid						hsrp_standby_delay_comp_objid	= OPC_OBJID_INVALID;
	Objid						hsrp_standby_delay_objid		= OPC_OBJID_INVALID;
	Objid						hsrp_iface_groups_comp_objid	= OPC_OBJID_INVALID;
	Objid						hsrp_iface_group_row_objid		= OPC_OBJID_INVALID;
	Objid						hsrp_groups_vaddr_comp_objid	= OPC_OBJID_INVALID;
	Objid						hsrp_group_vaddr_row_objid		= OPC_OBJID_INVALID;
	Objid						hsrp_prempt_params_comp_objid	= OPC_OBJID_INVALID;
	Objid						hsrp_prempt_params_row_objid	= OPC_OBJID_INVALID;
	Objid						hsrp_groups_timers_comp_objid	= OPC_OBJID_INVALID;
	Objid						hsrp_groups_timers_row_objid	= OPC_OBJID_INVALID;
	Objid						hsrp_groups_tracking_comp_objid	= OPC_OBJID_INVALID;
	Objid						hsrp_groups_tracking_row_objid	= OPC_OBJID_INVALID;
	Objid						hsrp_sub_iface_comp_objid		= OPC_OBJID_INVALID;
	PrgT_String_Hash_Table*		interested_procs_hash_table_ptr;
	int							num_hash_entries, hash_entry_index;
	PrgT_List*					iface_names_lptr;
	char*						ith_iface;
	List*						interested_procs_lptr;
	Objid						alt_hsrp_objid = OPC_OBJID_INVALID, alt_group_objid, alt_attrs_objid;
	int							alt_priority;
	IpT_Rte_Module_Data*		ip_module_data_ptr;
	Boolean						iface_is_vlan = OPC_FALSE;	
	int							vlan_iface_addr_array_cells = -1;
	
	/*********************************************************************/
	/** This function parse all HSRP attributes configured on the node,	**/
	/** creates a data structure out of it, and spawns hsrp_group		**/
	/** for each group configured										**/
	/**																	**/
	/** This function creates HSRP Group process and invokes it with 	**/
	/** proper attributes.											  	**/
	/**																	**/
	/** This function is used by both physical interfaces and by		**/
	/** Subinterfaces. As per our HSRP implementation, one HSRP's		**/
	/** virtual	address info array is published for each physical iface	**/
	/** which is used by both ARP and MAC layer for packet acceptance	**/
	/**																	**/
	/** Thus, the same array should be used by a physical iface and all	**/
	/** its subifaces. 													**/
	/** 																**/
	/** This is acheived by doing the following on each physical iface:	**/
	/** 	1. Get the total number of HSRP groups configured on an 	**/
	/** 		interface. This includes the number of groups on 		**/
	/** 		the physical interface and also the number of groups	**/
	/**			on all its subifaces.									**/
	/** 	2. First iface, (usually the first subiface) that will		**/
	/** 		spawn a child hsrp_group process will create			**/
	/** 		the virtual addrs array of size of total num of groups.	**/
	/** 	3. All the rest of the ifaces use same virtual addrs array.	**/
 	/** 	4. Index of array for each group is decided as follows		**/
	/** 		a. The parent physical inetraface start assigning		**/
	/** 			the index from first cell onwards, upto num_groups	**/
	/**			b. All subinterfaces, start assigning array index from 	**/
	/** 			last cell and come upto the number of groups on 	**/
	/**				physical interface.									**/
	/** 																**/
	/**	With this approach we get the following:						**/
	/** 	A. There is just one virtual addrs array for each			**/
	/** 		physical interface. So that ARP layer can get handle	**/
	/** 		to this array easily.									**/
	/** 	B. Each array size is equal to the total number of groups	**/
	/** 		on that physical interface.								**/
	/**		C. Each hsrp_group process on this physical interface, has	**/
	/** 		its own cell in the virtual addrs array, where			**/
	/** 		the group can store its virtual addr information.		**/
	/** 	D. ARP layer, will just discover virtual addrs array for	**/
	/** 		its interface, based on physical iface name, and will	**/
	/** 		give this array to MAC layer in an ICI.					**/
	/** 	E. MAC layer can use this array to lookup and decide if it	**/
	/**			should accept any packet destined to one of its virtual	**/
	/**			address.(No matter physical or subiface virtual address)**/
	/*********************************************************************/
	
	FIN (hsrp_groups_start (<args>));
		
	module_objid 	= op_id_self ();
	node_objid = op_topo_parent (module_objid);

	/* Create a hash table that will store the list of processes that	*/
	/* are interested in the status of each interface. All groups on	*/
	/* an interface are interested in the interface status. Also, 		*/
	/* groups on other interfaces may be tracking this particular 		*/
	/* interface (to increment/decrement priority).						*/
	interested_procs_hash_table_ptr = prg_string_hash_table_create (20, 20);
	
	/* If this is a dual MSFC device in dual-router mode, HSRP configuration	*/
	/* for the non-designated MSFC must also be taken into account.				*/
	if (ip_support_dual_msfc_devices_exist ())
		{
		ip_module_data_ptr = ip_support_module_data_get (node_objid);
		if (ip_node_is_dual_msfc_in_drm (ip_module_data_ptr))
			{
			/* We need to examine the alt HSRP configuration also, since that 	*/
			/* may contain groups with higher priority.							*/	
			op_ima_obj_attr_get_objid (node_objid, "Non-Designated MSFC Configuration", &alt_attrs_objid);
			alt_attrs_objid = op_topo_child (alt_attrs_objid, OPC_OBJTYPE_GENERIC, 0);
			op_ima_obj_attr_get_objid (alt_attrs_objid, "HSRP Parameters", &alt_hsrp_objid);
			}
		}

	/* Initialize the number of cells in interface's virtual addr array	*/
	total_iface_addr_array_cells = total_phy_iface_groups;

	
	/* Loop through all the ifaces and create hsrp_group process for	*/
	/* each group on the interfaces										*/
	for (index = 0; index < num_hsrp_ifaces; index++)
		{
		/* Initialize the interface HSRP status and standby delay		*/
		iface_hsrp_status 				= OPC_FALSE;
		hsrp_standby_delay_status		= OPC_FALSE;
		hsrp_groups_iface_delay			= -1.0;	
		num_groups 						= 0;
		iface_is_vlan					= OPC_FALSE;
		
		/* Get the next interface row object id							*/
		hsrp_iface_row_objid = op_topo_child (hsrp_params_comp_objid, OPC_OBJTYPE_GENERIC, index);
	
		/* Initialize the Virtual addrs array only if the interface is 	*/
		/* not a subinterface. phy_iface_name will be nill for all		*/
		/* physical interfaces											*/
		if (phy_iface_name == OPC_NIL)
			{
			/* As explained in point# 3 above							*/
			/* Initialize this interfaces virtual address array pointer	*/
			iface_virtual_addrs_array_ptr	= OPC_NIL;
			
			/* Get the iface name										*/
			op_ima_obj_attr_get_str (hsrp_iface_row_objid, "Interface Name", HSRPC_SIZEOF_CHAR_ARRAY, iface_name);
			
			/* Check if this interface is a VLAN interface, if yes we	*/
			/* may want to treat it diferently							*/
			if ((num_vlan_ifaces != 0) && 
				(hsrp_check_iface_is_vlan (iface_name, &num_vlan_ifaces) == OPC_TRUE))
				{
				iface_is_vlan = OPC_TRUE;
				
				/* Get the virtual addrs array that will be used for	*/
				/* RSM interface										*/
				iface_virtual_addrs_array_ptr = hsrp_virtual_addrs_array_for_rsm_iface_get (num_hsrp_ifaces, hsrp_params_comp_objid);				

				/* If uninitialized */
				if (vlan_iface_addr_array_cells == -1)
					vlan_iface_addr_array_cells = num_vlan_groups;
				}
			}
		else
			{
			/* Get the Sub-iface name									*/
			op_ima_obj_attr_get_str (hsrp_iface_row_objid, "Name", HSRPC_SIZEOF_CHAR_ARRAY, iface_name);
			}
				
		/* Get the interface HSRP status								*/
		op_ima_obj_attr_get (hsrp_iface_row_objid, "Status", &iface_hsrp_status);
		
		/* If HSRP is enabled then get the total number of groups		*/
		/* configured on this node										*/
		if (iface_hsrp_status == OPC_TRUE)
			{
			/* Get the iface HSRP groups information Object ID			*/
			op_ima_obj_attr_get (hsrp_iface_row_objid, "Group Information", &hsrp_iface_groups_comp_objid);
		
			/* Get the number of HSRP groups on this interface			*/
			num_groups = op_topo_child_count (hsrp_iface_groups_comp_objid, OPC_OBJTYPE_GENERIC);
			}
		
		/* First thing to do is parse the subinterfaces and spawn		*/
		/* any HSRP group for subinterface								*/
		/* If subinterface information exist then parse sub ifaces		*/
		if (op_ima_obj_attr_exists (hsrp_iface_row_objid, "Subinterface Information"))
			{
			/* Get the iface HSRP groups timers params Object ID		*/
			op_ima_obj_attr_get (hsrp_iface_row_objid, "Subinterface Information", &hsrp_sub_iface_comp_objid);
			
			/* Get the number of groups subinterfaces					*/
			num_hsrp_sub_ifaces = op_topo_child_count (hsrp_sub_iface_comp_objid, OPC_OBJTYPE_GENERIC);
			
			/* If the number of hsrp sub interfaces is more than 0		*/
			/* then parse the subinterfaces interface and start			*/
			/* hsrp_group process for each group						*/
			if (num_hsrp_sub_ifaces > 0)
				{
				/* As explained in point# 1 above						*/
				/* Get the total number of groups configured on this 	*/
				/* physical interface. This total number of groups will	*/
				/* be used to allocate memory for the virtual addresses	*/
				/* array, that will be used by ARP and MAC layer later	*/
				total_hsrp_groups = num_groups + (hsrp_total_groups_on_sub_ifaces_get (num_hsrp_sub_ifaces, hsrp_sub_iface_comp_objid));
				
				/* Start HSRP groups on each interface					*/
				iface_virtual_addrs_array_ptr = hsrp_groups_start (num_hsrp_sub_ifaces, hsrp_sub_iface_comp_objid, 
																	iface_name, total_hsrp_groups, num_hsrp_groups_ptr);
				}
			}
		
		/* If HSRP is disabled on this interface then continue with		*/
		/* next interface												*/
		if (iface_hsrp_status == OPC_FALSE)
			continue;
		
		/* Get the iface HSRP groups standby delay information			*/
		op_ima_obj_attr_get (hsrp_iface_row_objid, "Standby Delay", &hsrp_standby_delay_comp_objid);
		
		/* Get the first row of HSRP groups Standby delay on this iface	*/
		hsrp_standby_delay_objid = op_topo_child (hsrp_standby_delay_comp_objid, OPC_OBJTYPE_GENERIC, 0);
	
		/* Get the iface HSRP groups standby status						*/
		op_ima_obj_attr_get (hsrp_standby_delay_objid, "Status", &hsrp_standby_delay_status);
			
		/* Get the iface HSRP groups standby delay	 					*/
		if (hsrp_standby_delay_status == OPC_TRUE)
			{
			op_ima_obj_attr_get_dbl (hsrp_standby_delay_objid, "Interface Delay", &hsrp_groups_iface_delay);
			op_ima_obj_attr_get_dbl (hsrp_standby_delay_objid, "Router Reload Delay", &hsrp_groups_rtr_reload_delay);
			}
			
		/* Loop through all the groups configured on this interface		*/
		/* and create hsrp_group process for each group					*/
		for (group_index = 0; group_index < num_groups; group_index++)
			{
			/* Initialize the groups preemption status and delay		*/
			hsrp_groups_preempt_status 	= OPC_FALSE;
			hsrp_groups_preempt_delay	= -1.0;
		
			/* Initialize the interface tracking array					*/
			iface_tracking_array_ptr = OPC_NIL;
			
			/* Get the next groups row object id						*/
			hsrp_iface_group_row_objid = op_topo_child (hsrp_iface_groups_comp_objid, OPC_OBJTYPE_GENERIC, group_index);
		
			/* Get the Group's ID/Number								*/
			op_ima_obj_attr_get_int32 (hsrp_iface_group_row_objid, "Number", &group_id);
		
			/* Create a string from HSRP groups ID						*/
			sprintf (hsrp_group_string, "%s:%d", iface_name, group_id);
			
			/* Make sure that this group has not already been spawned	*/
			hsrp_group_info_ptr = (HsrpT_Group_Info*) prg_string_hash_table_item_get 
												(hsrp_group_hash_table, hsrp_group_string);
			
			/* If hsrp_group_info_ptr exist for this group id then do	*/
			/* not spwan this group again								*/
			if (hsrp_group_info_ptr != OPC_NIL)
				continue;
			
			/* Allocate memory for the structure which will be used to	*/
			/* store process handle and other information about hsrp	*/
			/* group sourced from this node in the HSRP hash table. 	*/
			/* Prepare a struct that'll be passed to hsrp_group process	*/
			hsrp_group_info_ptr = (HsrpT_Group_Info*) op_prg_mem_alloc (sizeof (HsrpT_Group_Info));
			
			/* Create an hsrp_group to start the HSRP election process	*/
			hsrp_group_info_ptr->prohandle = op_pro_create ("hsrp_group", OPC_NIL);
		
			/* Indicate that we are interested in the interface status changes.	*/
			/* All interested processes will be registered with the ip_observer	*/
		   	/* package later, so that failrec intimations are received.			*/
			hsrp_add_process_interested_in_iface (interested_procs_hash_table_ptr, 
				iface_name, &(hsrp_group_info_ptr->prohandle));

			/* Get the Group's Name										*/
			op_ima_obj_attr_get_str (hsrp_iface_group_row_objid, "Name", HSRPC_SIZEOF_CHAR_ARRAY, group_name);
		
			/* Get the iface HSRP groups Virtual address Object ID		*/
			op_ima_obj_attr_get (hsrp_iface_group_row_objid, "Virtual Address Information", &hsrp_groups_vaddr_comp_objid);
			
			/* Get the groups virtual address first row object id		*/
			hsrp_group_vaddr_row_objid = op_topo_child (hsrp_groups_vaddr_comp_objid, OPC_OBJTYPE_GENERIC, 0);
			
			/* Get the iface HSRP groups Virtual IP address 			*/
			op_ima_obj_attr_get_str (hsrp_group_vaddr_row_objid, "Primary IP Address", HSRPC_SIZEOF_CHAR_ARRAY, virtual_ip_addr_str);
			
			/* Get the iface HSRP groups Virtual MAC address 			*/
			op_ima_obj_attr_get_str (hsrp_group_vaddr_row_objid, "MAC Address", HSRPC_SIZEOF_CHAR_ARRAY, virtual_mac_addr_str);
			
			/* Get the iface HSRP groups Virtual Secondary IP address 	*/
			op_ima_obj_attr_get_str (hsrp_group_vaddr_row_objid, "Secondary IP Addresses", HSRPC_SIZEOF_CHAR_ARRAY, virtual_sec_ip_addr_str);
			
			/* Get the iface priority for this Group					*/
			op_ima_obj_attr_get_int32 (hsrp_iface_group_row_objid, "Interface Priority", &iface_priority);
		
			/* Read the preemption configuration.	*/
			op_ima_obj_attr_get (hsrp_iface_group_row_objid, "Preemption Parameters", &hsrp_prempt_params_comp_objid);
			hsrp_prempt_params_row_objid = op_topo_child (hsrp_prempt_params_comp_objid, OPC_OBJTYPE_GENERIC, 0);
			op_ima_obj_attr_get (hsrp_prempt_params_row_objid, "Status", &hsrp_groups_preempt_status);
			if (hsrp_groups_preempt_status == OPC_TRUE)
				op_ima_obj_attr_get_dbl (hsrp_prempt_params_row_objid, "Delay", &hsrp_groups_preempt_delay);

			/* If this node is a dual MSFC operating in the dual router mode, 	*/
			/* the interface priority and preemption configuration may come		*/
			/* from the non-designated MSFC, since both MSFCs are active.		*/
			/* In the real world, both HSRP processes will be active, but in 	*/
			/* the model, we will model the process with the higher priority 	*/
			/* only. This is sufficient because we are not modeling failrec of	*/
			/* a single MSFC.													*/
			if (alt_hsrp_objid != OPC_OBJID_INVALID)
				{
				alt_group_objid = hsrp_msfc_non_designated_group_objid_get (alt_hsrp_objid, phy_iface_name, iface_name, group_id);
				if (alt_group_objid != OPC_OBJID_INVALID)
					{
					op_ima_obj_attr_get (alt_group_objid, "Interface Priority", &alt_priority);
					if (alt_priority > iface_priority)
						{
						iface_priority = alt_priority;
						op_ima_obj_attr_get (alt_group_objid, "Preemption Parameters", &hsrp_prempt_params_comp_objid);
						hsrp_prempt_params_row_objid = op_topo_child (hsrp_prempt_params_comp_objid, OPC_OBJTYPE_GENERIC, 0);
						op_ima_obj_attr_get (hsrp_prempt_params_row_objid, "Status", &hsrp_groups_preempt_status);
						if (hsrp_groups_preempt_status == OPC_TRUE)
							op_ima_obj_attr_get_dbl (hsrp_prempt_params_row_objid, "Delay", &hsrp_groups_preempt_delay);	
						else
							hsrp_groups_preempt_delay = -1.0;
						}
					}
				}
			
			/* Get the iface HSRP groups timers params Object ID		*/
			op_ima_obj_attr_get (hsrp_iface_group_row_objid, "Timers", &hsrp_groups_timers_comp_objid);
			
			/* Get the groups timers first row object id				*/
			hsrp_groups_timers_row_objid = op_topo_child (hsrp_groups_timers_comp_objid, OPC_OBJTYPE_GENERIC, 0);
			
			/* Get the iface HSRP groups timers for hello interval		*/
			op_ima_obj_attr_get_dbl (hsrp_groups_timers_row_objid, "Hello Interval", &hsrp_groups_hello_interval);
			
			/* Get the iface HSRP groups timers for hold time			*/
			op_ima_obj_attr_get_dbl (hsrp_groups_timers_row_objid, "Hold Time", &hsrp_groups_hold_time);
			
			/* Get the iface HSRP groups Tracking information Object ID	*/
			op_ima_obj_attr_get (hsrp_iface_group_row_objid, "Tracking Information", &hsrp_groups_tracking_comp_objid);
			
			/* Get the number of ifaces being tracked					*/
			num_ifaces_tracked = op_topo_child_count (hsrp_groups_tracking_comp_objid, OPC_OBJTYPE_GENERIC);
	
			/* If there are some interfaces tracked then allocate		*/
			/* array to store the information							*/
			if (num_ifaces_tracked > 0)
				iface_tracking_array_ptr = (HsrpT_Tracking_Info**) 
								op_prg_mem_alloc (sizeof (HsrpT_Tracking_Info*) * num_ifaces_tracked);
				
			/* loop through all the tracking information and store		*/
			/* them in the array										*/
			for (tracking_index = 0; tracking_index < num_ifaces_tracked; tracking_index++)
				{
				/* Get the groups tracking information of next interface*/
				hsrp_groups_tracking_row_objid = op_topo_child (hsrp_groups_tracking_comp_objid, OPC_OBJTYPE_GENERIC, tracking_index);
				
				/* Get the iface HSRP groups tracking iface name		*/
				op_ima_obj_attr_get_str (hsrp_groups_tracking_row_objid, "Interface Name", HSRPC_SIZEOF_CHAR_ARRAY, tracked_iface_name);
				
				/* Get the iface HSRP groups tracked iface's priority	*/
				op_ima_obj_attr_get_int32 (hsrp_groups_tracking_row_objid, "Priority Decrement", &hsrp_tracked_iface_priority);
				
				/* Allocate the memory for this iface priority info		*/
				iface_tracking_info_ptr 					= (HsrpT_Tracking_Info*) op_prg_mem_alloc (sizeof (HsrpT_Tracking_Info));
				iface_tracking_info_ptr->iface_name 		= (char*) op_prg_mem_alloc (sizeof (char) * (strlen (tracked_iface_name) + 1));
				strcpy (iface_tracking_info_ptr->iface_name, tracked_iface_name);
				iface_tracking_info_ptr->iface_dec_priority	= hsrp_tracked_iface_priority;
				
				/* Store this tracking info into the array				*/
				iface_tracking_array_ptr [tracking_index] 	= iface_tracking_info_ptr;
				
				hsrp_add_process_interested_in_iface (interested_procs_hash_table_ptr, tracked_iface_name,
				 &(hsrp_group_info_ptr->prohandle));
				}
			
			/* Allocate memory for the virtual Address Info				*/
			virtual_addrs_info_ptr 	= (HsrpT_Virtual_Addr_Info*) op_prg_mem_alloc (sizeof (HsrpT_Virtual_Addr_Info));
						
			/* Store all the virtual address information				*/	
			virtual_addrs_info_ptr->virtual_ip_address	= inet_address_create (virtual_ip_addr_str, InetC_Addr_Family_Unknown);
			virtual_addrs_info_ptr->virtual_mac_address = (HsrpT_Mac_Address) group_id;
			
			/* Create secondary address information and store it		*/
			virtual_sec_ip_addr_ptr			= (InetT_Address*) op_prg_mem_alloc (sizeof (InetT_Address));
			*virtual_sec_ip_addr_ptr		= inet_address_create (virtual_sec_ip_addr_str, InetC_Addr_Family_Unknown);
			virtual_addrs_info_ptr->secondary_addr_lptr = (List*) op_prg_list_create ();
			op_prg_list_insert (virtual_addrs_info_ptr->secondary_addr_lptr, virtual_sec_ip_addr_ptr, OPC_LISTPOS_TAIL);
				
			/* If this interfaces virtual address array have not been	*/
			/* created and registered yet then do it now				*/
			/* Same array will be used by all groups on the same iface	*/
			if (iface_virtual_addrs_array_ptr == OPC_NIL)
				{
				/* As explained in point# 2 above						*/
				/* If physical iface name is not there then use this	*/
				/* iface name, else use physical iface name and total 	*/
				/* number of groups on this physical interface			*/
				if (phy_iface_name == OPC_NIL)
					iface_virtual_addrs_array_ptr = hsrp_virtual_addr_array_register (hsrp_group_info_ptr->prohandle, num_groups, iface_name);
				else
					iface_virtual_addrs_array_ptr = hsrp_virtual_addr_array_register (hsrp_group_info_ptr->prohandle, total_phy_iface_groups, phy_iface_name);
				}
			
			/* Set the Virtual addrs array index to group index only if	*/
			/* the interface is not a subinterface. phy_iface_name will	*/
			/* be nill for all physical interfaces.	This will start		*/
			/* index for physical interfaces from first cell to			*/
			/* the number of cells as num of groups on this phy iface	*/
			/* Set it to total_iface_addr_array_cells-- for all			*/
			/* subinterfaces, as for subinterfaces we will start index	*/
			/* from the last cell and the go upwards					*/
			if (phy_iface_name == OPC_NIL)
				{
				/* As explained in point# 4a above						*/
				/* This is a physical iface as physical iface name is	*/
				/* nill													*/

				if (iface_is_vlan)
					{
					vlan_iface_addr_array_cells--;
					iface_addr_array_index = vlan_iface_addr_array_cells;
					}
				else
					{
					iface_addr_array_index			= group_index;
					}
				}
			else
				{
				/* As explained in point# 4b above						*/
				/* This is a subinterface as physical iface name is		*/
				/* not nill												*/
				total_iface_addr_array_cells--;
				iface_addr_array_index			= total_iface_addr_array_cells;
				}
			
			/* Store the info about this group in the hash table for	*/
			/* future lookup											*/
			prg_string_hash_table_item_insert (hsrp_group_hash_table, 
				hsrp_group_string, hsrp_group_info_ptr, &dummy_argument);
		
			/* Write the trace message									*/
			if (op_prg_odb_ltrace_active ("hsrp"))
				{
				sprintf (msg1, "HSRP: Function <hsrp_groups_start> For Group <%s:%d>, Interface Name <%s>, Interface Num <Invalid>, Address Array Index <%d>", 
																		group_name, group_id, iface_name, iface_addr_array_index);
				op_prg_odb_print_major (msg1, OPC_NIL);
				}
			
			/* Set all the HSRP group information that will be required	*/
			/* by the hsrp_group process to start the group election	*/
			hsrp_group_info_ptr->groups_virtual_addr_info_ptr	= virtual_addrs_info_ptr;
			hsrp_group_info_ptr->interface_num					= IPC_INTF_INDEX_INVALID;
			
			/* This interface being parsed is a physical			*/
			/* interface so use this iface's name					*/
			hsrp_group_info_ptr->interface_name					= prg_string_copy (iface_name);
			hsrp_group_info_ptr->virtual_addrs_array_ptr		= iface_virtual_addrs_array_ptr;
			hsrp_group_info_ptr->virtual_addrs_array_index		= iface_addr_array_index;
			hsrp_group_info_ptr->group_id						= group_id;
			hsrp_group_info_ptr->group_name						= prg_string_copy (group_name);
			hsrp_group_info_ptr->iface_delay					= hsrp_groups_iface_delay;
			hsrp_group_info_ptr->rtr_reload_delay				= hsrp_groups_rtr_reload_delay;
			hsrp_group_info_ptr->iface_priority					= iface_priority;
			hsrp_group_info_ptr->preempt_delay					= hsrp_groups_preempt_delay;
			hsrp_group_info_ptr->hello_interval					= hsrp_groups_hello_interval;
			hsrp_group_info_ptr->hold_time						= hsrp_groups_hold_time;
			hsrp_group_info_ptr->iface_tracking_array_ptr		= iface_tracking_array_ptr;
			hsrp_group_info_ptr->num_ifaces_tracked 			= num_ifaces_tracked;
			hsrp_group_info_ptr->udp_command_ici_pptr			= &udp_com_ici_ptr;
			
			/* Create and register the stathandles for this group		*/
			/* for this node											*/
			hsrp_group_info_ptr->group_stathandles_ptr			= hsrp_node_stathandles_get (hsrp_group_string);
			
			/* Write the trace message									*/
			if (op_prg_odb_ltrace_active ("hsrp_process"))
				{
				sprintf (msg1, "Invoking child group process for group id <%d> and group pro id <%d>, group string <%s>", 
													hsrp_group_info_ptr->group_id, op_pro_id (hsrp_group_info_ptr->prohandle), hsrp_group_string);
				sprintf (msg2, "Priority: %d, Preemption Delay: %f",
					hsrp_group_info_ptr->iface_priority, hsrp_group_info_ptr->preempt_delay);
				op_prg_odb_print_major ("HSRP: Function <hsrp_groups_start>", msg1, msg2, OPC_NIL);
				}

			/* Increment the hsrp_group child counter 					*/
			(*num_hsrp_groups_ptr)++;
			
			/* Set the HSRP group info in event info					*/
			event_info.group_info_ptr = hsrp_group_info_ptr;
			
			/* Invoke HSRP group										*/
			op_pro_invoke (hsrp_group_info_ptr->prohandle, &event_info);
			}
		}

	/* Register with IP observer so that we are notified whenever an interface of interest goes up or down.	*/
	/* The interface names were used as the hash keys.														*/
	iface_names_lptr = prg_string_hash_table_keys_get (interested_procs_hash_table_ptr);
	num_hash_entries = prg_list_size (iface_names_lptr);

	for (hash_entry_index = 0; hash_entry_index < num_hash_entries; hash_entry_index++)
		{
		ith_iface = (char *) prg_list_remove (iface_names_lptr, PRGC_LISTPOS_HEAD);
		interested_procs_lptr = (List *) prg_string_hash_table_item_remove (interested_procs_hash_table_ptr, ith_iface);
		
		ev_ptr 					= (HsrpT_Event*) op_prg_mem_alloc (sizeof(HsrpT_Event));
		ev_ptr->ev_type 		= HsrpC_Event_Link_Fail_Rec;
		ev_ptr->pkt_ptr 		= OPC_NIL;
		ev_ptr->group_info_ptr 	= OPC_NIL;
		ev_ptr->intf_index 		= IPC_INTF_INDEX_INVALID;
		ev_ptr->iface_name 		= prg_string_copy (ith_iface);
		ev_ptr->prohandle_lptr	= interested_procs_lptr;
					
		/* Register with observer package that will inform 		*/
		/* if anything happens to this iface.					*/
		ip_observer_client_register (node_objid, IPC_INTRPT_TYPE_FAILREC_SPECIFIC_LINK, 
												ith_iface, OPC_NIL, my_prohandle, module_objid, 
												(void*) ev_ptr);
				
		/* Write debug info										*/
		if (op_prg_odb_ltrace_active ("hsrp_fail_rec"))
			{
			sprintf (msg1, "Registering Tracked Iface Name <%s> with IP Observer Package", ith_iface);
			op_prg_odb_print_major ("HSRP: <hsrp_groups_start>", msg1, OPC_NIL);
			}
		prg_mem_free (ith_iface);
		}
	prg_mem_free (iface_names_lptr);
	prg_string_hash_table_free (interested_procs_hash_table_ptr);
	
	/* Free up the temporarily created list						*/
	if (vlan_names_lptr != OPC_NIL)
		{
		op_prg_list_free (vlan_names_lptr);
		op_prg_mem_free (vlan_names_lptr);
		
		/* Reset the list to OPC_NIL							*/ 
		vlan_names_lptr = OPC_NIL;		
		}
	
	FRET (iface_virtual_addrs_array_ptr);
	}

static HsrpT_Virtual_Addr_Info**
hsrp_virtual_addr_array_register (Prohandle hsrp_group_prohandle, int num_groups, const char* iface_name)
	{
	OmsT_Pr_Handle				own_process_record_handle;
	HsrpT_Virtual_Addr_Info**	iface_virtual_addrs_array_ptr	= OPC_NIL;
	HsrpT_Info*					hsrp_info_ptr;
	Objid						module_objid;
	Objid						node_objid;
	
	/* Create and publish the array of virtual addresses in				*/
	/* the process registry												*/
	FIN (hsrp_virtual_addr_array_create (<args>));
	
	if (num_groups == 0)
		FRET (OPC_NIL);
	
	/* Obtain the process id of this module.						*/
	module_objid 	= op_id_self ();
	
	/* Obtain the node ID of the node where this process resides.	*/
	node_objid = op_topo_parent (module_objid);
	
	/* Allocate memory for the HSRP info								*/
	hsrp_info_ptr = (HsrpT_Info*) op_prg_mem_alloc (sizeof (HsrpT_Info));
	
	/* Allocate memory for the array									*/
	iface_virtual_addrs_array_ptr 	= (HsrpT_Virtual_Addr_Info**) 
											op_prg_mem_alloc (sizeof (HsrpT_Virtual_Addr_Info*) * num_groups);
	
	/* Store the information in HSRP info Ptr							*/
	hsrp_info_ptr->num_groups				= num_groups;
	hsrp_info_ptr->virtual_addrs_array_ptr	= iface_virtual_addrs_array_ptr;
	
	/* Register the process in the process registry.				*/
	own_process_record_handle 		= (OmsT_Pr_Handle) oms_pr_process_register (node_objid, module_objid, 
										hsrp_group_prohandle, "hsrp");

	/* Register the protocol attribute in the registry.				*/
	oms_pr_attr_set (own_process_record_handle, 
		"protocol",				OMSC_PR_STRING,		"hsrp",
		"module id", 			OMSC_PR_OBJID, 		module_objid,
		"node id", 				OMSC_PR_OBJID, 		node_objid,
		"iface name",			OMSC_PR_STRING,		iface_name,
		"HSRP Virtual Addr Info",OMSC_PR_POINTER,	hsrp_info_ptr,
		OPC_NIL);
	
	FRET (iface_virtual_addrs_array_ptr);
	}

static int
hsrp_total_groups_on_sub_ifaces_get (int num_hsrp_subifaces, Objid hsrp_params_comp_objid)
	{
	int		total_sub_iface_groups 			= 0;
	int		num_groups						= 0;
	int		index							= 0;
	Objid	hsrp_subiface_row_objid			= OPC_OBJID_INVALID;
	Objid	hsrp_subiface_groups_comp_objid	= OPC_OBJID_INVALID;
	Boolean	subiface_hsrp_status			= OPC_FALSE;
	
	FIN (hsrp_total_groups_on_sub_ifaces_get (<args>));
	
	/* Loop through all the sub-ifaces and great number of hsrp_groups	*/
	/* configured														*/
	for (index = 0; index < num_hsrp_subifaces; index++)
		{
		/* Initialize the interface HSRP status and standby delay		*/
		subiface_hsrp_status	= OPC_FALSE;
		num_groups				= 0;
		
		/* Get the next sub-interface row object id						*/
		hsrp_subiface_row_objid = op_topo_child (hsrp_params_comp_objid, OPC_OBJTYPE_GENERIC, index);
		
		/* Get the interface HSRP status								*/
		op_ima_obj_attr_get (hsrp_subiface_row_objid, "Status", &subiface_hsrp_status);
		
		/* If HSRP is disabled on this subinterface then continue with	*/
		/* next interface												*/
		if (subiface_hsrp_status == OPC_FALSE)
			continue;
		
		/* Get the iface HSRP groups information Object ID				*/
		op_ima_obj_attr_get (hsrp_subiface_row_objid, "Group Information", &hsrp_subiface_groups_comp_objid);
		
		/* Get the number of HSRP groups on this interface				*/
		num_groups = op_topo_child_count (hsrp_subiface_groups_comp_objid, OPC_OBJTYPE_GENERIC);
		
		/* Add these number of groups to the total groups				*/
		total_sub_iface_groups = total_sub_iface_groups + num_groups;
		}
	
	FRET (total_sub_iface_groups);
	}

static void
hsrp_process_packet_arrival ()
 	{
	HsrpT_Message_Fields*	packet_fields_ptr	= OPC_NIL;
	HsrpT_Group_Info*		hsrp_group_info_ptr	= OPC_NIL;
	char					hsrp_group_string 	[HSRPC_SIZEOF_CHAR_ARRAY];
	char					msg1 [256];
	
	/* This function process the incoming packet and find appropriate	*/
	/* HSRP group child process from the group id inside the packet.	*/
	/* Once the child HSRP group is known, this process gives			*/
	/* the packet to child process										*/
	FIN (hsrp_process_packet_arrival (<args>));
	
	/* Get the fields of the arrived packet.							*/
	op_pk_nfd_access (event_info.pkt_ptr, "fields", &packet_fields_ptr);

	/* Use the group_id to find which HSRP group to handover			*/
	/* this packet to. Create a string from HSRP groups ID				*/
	/* Create a string from HSRP groups ID						*/				
	sprintf (hsrp_group_string, "%s:%d", event_info.pkt_in_iface, packet_fields_ptr->group_id);
			
	/* Make sure that this group has not already been spawned			*/
	hsrp_group_info_ptr = OPC_NIL;
	hsrp_group_info_ptr = (HsrpT_Group_Info*) prg_string_hash_table_item_get 
										(hsrp_group_hash_table, hsrp_group_string);
	
	/* Set the HSRP group info in event info							*/
	event_info.group_info_ptr = hsrp_group_info_ptr;

	/* If hsrp_group_info_ptr does not exist for this group id then		*/
	/* destroy the packet												*/
	/* Else give the packet to the right HSRP group child process.		*/
	if (hsrp_group_info_ptr == OPC_NIL)
		op_pk_destroy (event_info.pkt_ptr);
	else
		{
		/* Write the trace message										*/
		if (op_prg_odb_ltrace_active ("hsrp_process"))
			{
			sprintf (msg1, "Invoking child group process for group id <%d> and group pro id <%d>, group string <%s>", 
												hsrp_group_info_ptr->group_id, op_pro_id (hsrp_group_info_ptr->prohandle), hsrp_group_string);
			op_prg_odb_print_major ("HSRP: Function <hsrp_process_packet_arrival>", msg1, OPC_NIL);
			}
		
		/* Invoke the child process										*/
		if (op_pro_valid (hsrp_group_info_ptr->prohandle) == OPC_TRUE)
			op_pro_invoke (hsrp_group_info_ptr->prohandle, &event_info);
		}
	
	FOUT;
	}

static void
hsrp_event_info_get (void)
	{
	HsrpT_Event*				ev_ptr;
	int							intrpt_code;
	
	/* This function gets the event info that invoked this process		*/
	/* In case of failure or recovery the event info will be stored 	*/
	/* in the event state. Whereas, in case of packet arrival the event	*/ 
	FIN (hsrp_event_info_get (<args>));
	
	/* This process may be invoked by the parent rrp process 			*/
	if (op_intrpt_type () == OPC_INTRPT_SELF)
		{
		/* do nothing */
		}	
	else
		{
		/* Get the event handle containing invocation details.				*/
		ev_ptr = (HsrpT_Event*) op_pro_argmem_access ();
	
		/* If event info is available, store the info in State variable		*/
		if (ev_ptr != OPC_NIL)
			{
		
			/* Get the event info in state variable							*/ 
			event_info = *ev_ptr;
		
			/* Get the interrupt code from IP observer					*/
			intrpt_code = op_intrpt_code ();
		
			/* Switch on interrupt code & set event type accordingly	*/		
			switch (intrpt_code)
				{
				case IPC_INTRPT_TYPE_NODE_FAIL:				
					event_info.ev_type = HsrpC_Event_Node_Fail;
					break;
				
				case IPC_INTRPT_TYPE_NODE_RECOVER:				
					event_info.ev_type = HsrpC_Event_Node_Rec;
					break;
				
				case IPC_INTRPT_TYPE_LINK_FAIL:			
					event_info.ev_type = HsrpC_Event_Link_Fail;
					break;
				
				case IPC_INTRPT_TYPE_LINK_RECOVER:			
					event_info.ev_type = HsrpC_Event_Link_Rec;
					break;
				
				default:
					break;
				}
			}
		}
	
	FOUT;
	}

static void
hsrp_process_link_fail_rec ()
	{
	int				list_size 		= 0;
	int				list_index		= 0;
	List*			prohandle_lptr 	= OPC_NIL;
	Prohandle*		prohandle_ptr	= OPC_NIL;
	char			msg [256], msg1 [256];
	
	FIN (hsrp_process_link_fail_rec ());
	
	/* Write debug info											*/
	if (op_prg_odb_ltrace_active ("hsrp_fail_rec"))
		{
		op_prg_odb_print_major ("HSRP: <hsrp_process_link_fail_rec>", OPC_NIL);
		}
	
	/* Get the list of prohandles that are interested in	*/
	/* this iface at this node								*/
	prohandle_lptr = event_info.prohandle_lptr;
	
	/* If the prohandles list is not available then this	*/
	/* means that no HSRP group is interested in thsi iface	*/
	if (prohandle_lptr == OPC_NIL)
		FOUT;

	/* get the size of the list of prohandles				*/
	list_size = op_prg_list_size (prohandle_lptr);

	/* Write debug info											*/
		if (op_prg_odb_ltrace_active ("hsrp_fail_rec"))
			{
			sprintf (msg, "HSRP: Received an interrupt that link <%s> on this node failed or recovered", event_info.iface_name);
			sprintf (msg1, "Number of groups tracking Iface <%s> is <%d>", event_info.iface_name, list_size);
			op_prg_odb_print_major (msg, msg1, OPC_NIL);
			}
		
	/* Get the prohandles and invoke them					*/
	for (list_index = 0; list_index < list_size; list_index++)
		{
		prohandle_ptr = (Prohandle*) op_prg_list_access (prohandle_lptr, list_index);

		/* Write the trace message									*/
		if (op_prg_odb_ltrace_active ("hsrp_fail_rec"))
			{
			sprintf (msg1, "Invoking child group process group pro id <%d>, at failure of link <%s>", 
												op_pro_id (*(prohandle_ptr)), event_info.iface_name);
			
			op_prg_odb_print_major ("HSRP: Function <hsrp_process_link_fail_rec>", msg1, OPC_NIL);
			}

		if (op_pro_valid (*(prohandle_ptr)) == OPC_TRUE)
			op_pro_invoke (*(prohandle_ptr), &event_info);
		}
				
	FOUT;
	}

static void
hsrp_process_node_fail_rec ()
	{
	/* This function is called when HSRP is invoked by		*/
	/* RRP to inform that this node has failed or recovered	*/
	FIN (hsrp_process_node_fail_rec (<args>));
	
	if (op_prg_odb_ltrace_active ("hsrp_fail_rec"))
		{
		op_prg_odb_print_major ("HSRP: Received an interrupt that this node failed or recovered", OPC_NIL);
		}

	/* Invoke all the groups on this node					*/
	hsrp_invoke_all_groups ();
	
	FOUT;	
	}

static void
hsrp_invoke_all_groups (void)
	{
	HsrpT_Group_Info*	hsrp_group_info_ptr;
	List*				hsrp_groups_lptr;
	int					num_groups;
	int 				group_index;
		
	/* This function invokes all the groups on this node	*/
	/* to inform them about the event.						*/
	FIN (hsrp_invoke_all_groups (<args>));
	
	/* Get all the hash keys for all HSRP groups hash table	*/
	hsrp_groups_lptr = prg_string_hash_table_values_get (hsrp_group_hash_table);

	/* make sure the list is valid							*/
	if (hsrp_groups_lptr != OPC_NIL)
		{
		/* get the number of groups on this node			*/
		num_groups = op_prg_list_size (hsrp_groups_lptr);
		
		/* loop through each group and invoke it			*/
		for (group_index = 0; group_index < num_groups; group_index++)
			{
			/* Get the information about this group			*/
			hsrp_group_info_ptr = (HsrpT_Group_Info *) op_prg_list_remove (hsrp_groups_lptr, OPC_LISTPOS_HEAD);
			
			/* If hsrp_group_info_ptr does not exist for	*/
			/* this group id then continue with next one	*/
			if ((hsrp_group_info_ptr != OPC_NIL) &&	op_pro_valid (hsrp_group_info_ptr->prohandle))
				op_pro_invoke (hsrp_group_info_ptr->prohandle, &event_info);
			}
		op_prg_mem_free (hsrp_groups_lptr);
		}
	
	FOUT;	
	}


static void
hsrp_add_process_interested_in_iface (PrgT_String_Hash_Table* interested_procs_hash_table_ptr,
	char* iface_name, Prohandle* prohandle_ptr)
	{
	List*								prohandle_lptr;
	Prohandle*							copy_prohandle_ptr 	= OPC_NIL;
	void*								dummy_argument;
	char								msg1 [256], msg2 [256];
	
	FIN (hsrp_add_process_interested_in_iface (<args>));
	
	/* Get the list of prohandles that are interested in	*/
	/* this iface at this node								*/
	prohandle_lptr = (List*) prg_string_hash_table_item_get 
								(interested_procs_hash_table_ptr, iface_name);
				
	/* If the prohandles list is not available then create	*/
	/* the list. The list will be unavailable if this is	*/
	/* the first group tracking this iface					*/						
	if (prohandle_lptr == OPC_NIL)
		{
		/* Create the list and store it in the hash table	*/	
		prohandle_lptr = (List*) op_prg_list_create ();
	
		/* Store the list of prohandles in the hash table	*/
		prg_string_hash_table_item_insert (interested_procs_hash_table_ptr, 
									iface_name, prohandle_lptr, &dummy_argument);		
		}
	
	/* Copy the process handle into the list.				*/	
	copy_prohandle_ptr = (Prohandle*) op_prg_mem_alloc (sizeof (Prohandle));
	*copy_prohandle_ptr = *prohandle_ptr;
	op_prg_list_insert (prohandle_lptr, copy_prohandle_ptr, OPC_LISTPOS_TAIL);
	
	/* Write debug info										*/
	if (op_prg_odb_ltrace_active ("hsrp_fail_rec"))
		{
		sprintf (msg1, "Iface = <%s>", iface_name);
		sprintf (msg2, "List = <%x>", (unsigned int) prohandle_lptr);
		op_prg_odb_print_major ("HSRP: <hsrp_prohandle_list_get>", msg1, msg2, OPC_NIL);
		
		if (prohandle_ptr != OPC_NIL)
			{
			sprintf (msg1, "Process	= <%d>", op_pro_id (*prohandle_ptr));
			op_prg_odb_print_major (msg1, OPC_NIL);
			}
		}
		
	FOUT;
	}

static HsrpT_Group_Node_Stathandles*
hsrp_node_stathandles_get (char* hsrp_group_string)
	{
	HsrpT_Group_Node_Stathandles*	node_stathandles_ptr = OPC_NIL;
	char							new_name [512];
	char							annotate_str [512];
	char							underscored_hsrp_group_string [512];
	Objid							module_objid;
	Stathandle*						dummy_stat_handle_ptr = OPC_NIL;
	
	FIN (hsrp_node_stathandles_get (<args>));

	/* Obtain own process ID.								*/
	module_objid = op_id_self ();
	
	/* Allocate the memory for stathandles					*/
	node_stathandles_ptr = (HsrpT_Group_Node_Stathandles*) op_prg_mem_alloc 
									(sizeof (HsrpT_Group_Node_Stathandles));

	/* Change this string to underscored string				*/
	/* Create the annotation string							*/
	strcpy (underscored_hsrp_group_string, hsrp_group_string);
	oms_tan_dotted_hname_to_underscores (underscored_hsrp_group_string);
	
	/* Get the group's global stathandles					*/
	node_stathandles_ptr->group_stat_handles_ptr = hsrp_group_stathandles_get (underscored_hsrp_group_string);
	
	/* Create and register the group's local stathandles	*/
	
	/* Initialize stathandle for Buffer Usage (packets)	*/
	dummy_stat_handle_ptr = OPC_NIL;
	sprintf (new_name, "Traffic Sent (bits/sec) <%s>", underscored_hsrp_group_string);		
	dummy_stat_handle_ptr = (Stathandle*) Oms_Dim_Stat_Reg (module_objid, "HSRP", "Traffic Sent (bits/sec)", underscored_hsrp_group_string, OPC_STAT_LOCAL);
	Oms_Dim_Stat_Rename (dummy_stat_handle_ptr, new_name);
	if (dummy_stat_handle_ptr != OPC_NIL)
		node_stathandles_ptr->traffic_sent_bps_sth = *(dummy_stat_handle_ptr);
	
	dummy_stat_handle_ptr = OPC_NIL;
	sprintf (new_name, "Traffic Sent (packets/sec) <%s>", underscored_hsrp_group_string);		
	dummy_stat_handle_ptr = (Stathandle*) Oms_Dim_Stat_Reg (module_objid, "HSRP", "Traffic Sent (packets/sec)", underscored_hsrp_group_string, OPC_STAT_LOCAL);
	Oms_Dim_Stat_Rename (dummy_stat_handle_ptr, new_name);
	if (dummy_stat_handle_ptr != OPC_NIL)
		node_stathandles_ptr->traffic_sent_pps_sth = *(dummy_stat_handle_ptr);
	
	dummy_stat_handle_ptr = OPC_NIL;
	sprintf (new_name, "Traffic Received (bits/sec) <%s>", underscored_hsrp_group_string);		
	dummy_stat_handle_ptr = (Stathandle*) Oms_Dim_Stat_Reg (module_objid, "HSRP", "Traffic Received (bits/sec)", underscored_hsrp_group_string, OPC_STAT_LOCAL);
	Oms_Dim_Stat_Rename (dummy_stat_handle_ptr, new_name);
	if (dummy_stat_handle_ptr != OPC_NIL)
		node_stathandles_ptr->traffic_received_bps_sth = *(dummy_stat_handle_ptr);
	
	dummy_stat_handle_ptr = OPC_NIL;
	sprintf (new_name, "Traffic Received (packets/sec) <%s>", underscored_hsrp_group_string);		
	dummy_stat_handle_ptr = (Stathandle*) Oms_Dim_Stat_Reg (module_objid, "HSRP", "Traffic Received (packets/sec)", underscored_hsrp_group_string, OPC_STAT_LOCAL);
	Oms_Dim_Stat_Rename (dummy_stat_handle_ptr, new_name);
	if (dummy_stat_handle_ptr != OPC_NIL)
		node_stathandles_ptr->traffic_received_pps_sth = *(dummy_stat_handle_ptr);
	
	/* Create and register the group's local stathandles	*/
	/* for router status, create the annotation string		*/
	/* and annotate the stathandles	with group's name		*/
	
	/* Statistic for Active status							*/
	dummy_stat_handle_ptr = OPC_NIL;
	sprintf (annotate_str, "Active for %s", underscored_hsrp_group_string);
	sprintf (new_name, "Router Status <%s>", annotate_str);		
	dummy_stat_handle_ptr = (Stathandle*) Oms_Dim_Stat_Reg (module_objid, "HSRP", "Router Status", annotate_str, OPC_STAT_LOCAL);
	Oms_Dim_Stat_Rename (dummy_stat_handle_ptr, new_name);
	if (dummy_stat_handle_ptr != OPC_NIL)
		node_stathandles_ptr->router_status_sth	[0] = *(dummy_stat_handle_ptr);
	
	
	/* Statistic for Standby status							*/
	dummy_stat_handle_ptr = OPC_NIL;
	sprintf (annotate_str, "Standby for %s", underscored_hsrp_group_string);
	sprintf (new_name, "Router Status <%s>", annotate_str);		
	dummy_stat_handle_ptr = (Stathandle*) Oms_Dim_Stat_Reg (module_objid, "HSRP", "Router Status", annotate_str, OPC_STAT_LOCAL);
	Oms_Dim_Stat_Rename (dummy_stat_handle_ptr, new_name);
	if (dummy_stat_handle_ptr != OPC_NIL)
		node_stathandles_ptr->router_status_sth	[1] = *(dummy_stat_handle_ptr);
	
	FRET (node_stathandles_ptr);
	}

static HsrpT_Group_Stathandles*
hsrp_group_stathandles_get (char* annotate_str)
	{
	void*							dummy_argument;
	HsrpT_Group_Stathandles*		group_stathandles_ptr = OPC_NIL;
	char							new_name [512];
	Objid							module_objid;
	Stathandle*						dummy_stat_handle_ptr = OPC_NIL;
	
	FIN (hsrp_group_stathandles_get (<args>));

	/* Obtain own process ID.								*/
	module_objid = op_id_self ();
	
	/* Get the stathandles for this HSRP group				*/
	group_stathandles_ptr = (HsrpT_Group_Stathandles*) prg_string_hash_table_item_get 
														(hsrp_group_stathandle_hash_table, annotate_str);
				
	/* If the Stathandles are not available then 			*/
	/* Allocate the memory for group's stathandles			*/
	if (group_stathandles_ptr == OPC_NIL)
		{
		/* Allocate the memory for group's stathandles			*/
		group_stathandles_ptr = (HsrpT_Group_Stathandles*) op_prg_mem_alloc 
									(sizeof (HsrpT_Group_Stathandles));
	
		/* Store the list of prohandles in the hash table	*/
		prg_string_hash_table_item_insert (hsrp_group_stathandle_hash_table, 
									annotate_str, group_stathandles_ptr, &dummy_argument);		
		}
	else
		FRET (group_stathandles_ptr);
				
	/* Create and register the group's global stathandles	*/
	/* Initialize stathandle for Buffer Usage (packets)		*/
	dummy_stat_handle_ptr = OPC_NIL;
	sprintf (new_name, "Traffic Sent (bits/sec) <%s>", annotate_str);		
	dummy_stat_handle_ptr = (Stathandle*) Oms_Dim_Stat_Reg (module_objid, "HSRP", "Traffic Sent (bits/sec)", annotate_str, OPC_STAT_GLOBAL);
	Oms_Dim_Stat_Rename (dummy_stat_handle_ptr, new_name);
	if (dummy_stat_handle_ptr != OPC_NIL)
		group_stathandles_ptr->total_traffic_sent_bps_sth = *(dummy_stat_handle_ptr);
	
	dummy_stat_handle_ptr = OPC_NIL;
	sprintf (new_name, "Traffic Sent (packets/sec) <%s>", annotate_str);		
	dummy_stat_handle_ptr = (Stathandle*) Oms_Dim_Stat_Reg (module_objid, "HSRP", "Traffic Sent (packets/sec)", annotate_str, OPC_STAT_GLOBAL);
	Oms_Dim_Stat_Rename (dummy_stat_handle_ptr, new_name);
	if (dummy_stat_handle_ptr != OPC_NIL)
		group_stathandles_ptr->total_traffic_sent_pps_sth = *(dummy_stat_handle_ptr);
	
	dummy_stat_handle_ptr = OPC_NIL;
	sprintf (new_name, "Traffic Received (bits/sec) <%s>", annotate_str);		
	dummy_stat_handle_ptr = (Stathandle*) Oms_Dim_Stat_Reg (module_objid, "HSRP", "Traffic Received (bits/sec)", annotate_str, OPC_STAT_GLOBAL);
	Oms_Dim_Stat_Rename (dummy_stat_handle_ptr, new_name);
	if (dummy_stat_handle_ptr != OPC_NIL)
		group_stathandles_ptr->total_traffic_received_bps_sth = *(dummy_stat_handle_ptr);
	
	dummy_stat_handle_ptr = OPC_NIL;
	sprintf (new_name, "Traffic Received (packets/sec) <%s>", annotate_str);		
	dummy_stat_handle_ptr = (Stathandle*) Oms_Dim_Stat_Reg (module_objid, "HSRP", "Traffic Received (packets/sec)", annotate_str, OPC_STAT_GLOBAL);
	Oms_Dim_Stat_Rename (dummy_stat_handle_ptr, new_name);
	if (dummy_stat_handle_ptr != OPC_NIL)
		group_stathandles_ptr->total_traffic_received_pps_sth = *(dummy_stat_handle_ptr);
	
	FRET (group_stathandles_ptr);
	}


static Boolean
hsrp_check_iface_is_vlan (char* iface_name, int* num_vlan_ifaces_ptr)
	{
	int			index 							= 0;
	int			num_vlan_ifaces 				= 0;
	Objid		node_objid						= OPC_OBJID_INVALID;
	Objid		ip_routing_params_comp_objid	= OPC_OBJID_INVALID;
	Objid		ip_routing_params_row_objid		= OPC_OBJID_INVALID;
	Objid		vlan_iface_comp_objid			= OPC_OBJID_INVALID;
	Objid		ith_vlan_iface_objid			= OPC_OBJID_INVALID;
	char		vlan_name_str [HSRPC_SIZEOF_CHAR_ARRAY];
	char*		vlan_name_ptr					= OPC_NIL;
	
	/* This function checks if the interface name passed			*/
	/* is that of a VLAN interface. If yes then the function		*/
	/* returns OPC_TRUE.											*/
	FIN (hsrp_check_iface_is_vlan (<args>));
	
	/* Check if we already have the list of VLAN names				*/
	if (vlan_names_lptr == OPC_NIL)
		{
		/* Obtain the node ID of the node where this process resides*/
		node_objid = op_topo_parent (op_id_self ());
		
		/* Get the Row Objid for IP Routing Params					*/
		op_ima_obj_attr_get (node_objid, "ip.ip router parameters", &ip_routing_params_comp_objid);
		ip_routing_params_row_objid = op_topo_child (ip_routing_params_comp_objid, OPC_OBJTYPE_GENERIC, 0);
		
		/* Get the VLAN interface information Object ID				*/
		op_ima_obj_attr_get (ip_routing_params_row_objid, "VLAN Interfaces", &vlan_iface_comp_objid);
		
		/* Get the number of VLAN ifaces on this node				*/
		*num_vlan_ifaces_ptr = num_vlan_ifaces = op_topo_child_count (vlan_iface_comp_objid, OPC_OBJTYPE_GENERIC);
		
		/* Create the list of VLAN ifaces							*/
		if (num_vlan_ifaces > 0)
			vlan_names_lptr = op_prg_list_create ();
		
		/* Get all the VLAN interface's names						*/
		for (index = 0; index < num_vlan_ifaces; index++)
			{
			/* get the next VLAN iface object ID					*/
			ith_vlan_iface_objid = op_topo_child (vlan_iface_comp_objid, OPC_OBJTYPE_GENERIC, index);
			
			/* Get the next VLAn interfaces name					*/
			op_ima_obj_attr_get_str (ith_vlan_iface_objid, "Name", HSRPC_SIZEOF_CHAR_ARRAY, vlan_name_str);
			
			/* Create and copy the VLAN name						*/
			vlan_name_ptr = (char*) op_prg_mem_alloc (sizeof (char) * (strlen (vlan_name_str) + 1));
			strcpy (vlan_name_ptr, vlan_name_str);
			
			/* Store this name to the list of VLAN names			*/
			op_prg_list_insert (vlan_names_lptr, vlan_name_ptr, OPC_LISTPOS_TAIL);
			}
		}
	
	/* loop through the list of VLAN names and check if the passed	*/
	/* in interface is a VLAN iface									*/
	for (index = 0; index < op_prg_list_size (vlan_names_lptr); index++)
		{
		vlan_name_ptr = (char*) op_prg_list_access (vlan_names_lptr, index);
		
		if (strcmp (vlan_name_ptr, iface_name) == 0)
			FRET (OPC_TRUE);
		}
	
	FRET (OPC_FALSE);
	}

static int
hsrp_num_hsrp_groups_on_vlan_get (int num_hsrp_ifaces, Objid hsrp_params_comp_objid)
	{
	int		total_vlan_iface_groups 			= 0;
	int		num_groups							= 0;
	int		index								= 0;
	int		dummy								= -1;
	char	iface_name [HSRPC_SIZEOF_CHAR_ARRAY];
	Objid	hsrp_iface_row_objid				= OPC_OBJID_INVALID;
	Objid	hsrp_vlan_iface_groups_comp_objid	= OPC_OBJID_INVALID;
	Boolean	iface_hsrp_status					= OPC_FALSE;

	/* This function get the total number of active HSRP groups			*/
	/* on all VLAN interfaces on this node 								*/
	FIN (hsrp_num_hsrp_groups_on_vlan_get (<args>));
	
	/* Loop through all the VLAN ifaces and get number of hsrp_groups	*/
	/* configured														*/
	for (index = 0; index < num_hsrp_ifaces; index++)
		{
		/* Initialize the interface HSRP status and standby delay		*/
		iface_hsrp_status	= OPC_FALSE;
		num_groups			= 0;
		
		/* Get the next interface row object id							*/
		hsrp_iface_row_objid = op_topo_child (hsrp_params_comp_objid, OPC_OBJTYPE_GENERIC, index);
		
		/* Get the interface HSRP status								*/
		op_ima_obj_attr_get (hsrp_iface_row_objid, "Status", &iface_hsrp_status);
		
		/* If HSRP is disabled on this interface then continue with		*/
		/* next interface												*/
		if (iface_hsrp_status == OPC_FALSE)
			continue;
		
		/* Get the next iface name										*/
		op_ima_obj_attr_get_str (hsrp_iface_row_objid, "Interface Name", HSRPC_SIZEOF_CHAR_ARRAY, iface_name);
			
		/* continue with next iface if this is not VLAN iface			*/
		if (hsrp_check_iface_is_vlan (iface_name, &dummy) == OPC_FALSE)
			continue;
			
		/* Get the iface HSRP groups information Object ID				*/
		op_ima_obj_attr_get (hsrp_iface_row_objid, "Group Information", &hsrp_vlan_iface_groups_comp_objid);
		
		/* Get the number of HSRP groups on this interface				*/
		num_groups = op_topo_child_count (hsrp_vlan_iface_groups_comp_objid, OPC_OBJTYPE_GENERIC);
		
		/* Add these number of groups to the total groups				*/
		total_vlan_iface_groups = total_vlan_iface_groups + num_groups;
		}
	
	FRET (total_vlan_iface_groups);
	}

static HsrpT_Virtual_Addr_Info**
hsrp_virtual_addrs_array_for_rsm_iface_get (int num_hsrp_ifaces, Objid hsrp_params_comp_objid)
	{
	OmsT_Pr_Handle						own_process_record_handle;
	HsrpT_Info*							hsrp_info_ptr;
	Objid								module_objid;
	Objid								node_objid;
	int									num_groups = 0;
		
	/* Create and publish the array of virtual addresses on all	*/
	/* VLAN ifaces in the process registry						*/
	FIN (hsrp_virtual_addrs_array_for_rsm_iface_get (<args>));
	
	/* Return the RSM virtual addrs array if it has already		*/
	/* been created												*/
	if (rsm_iface_virtual_addrs_array_ptr != OPC_NIL)
		FRET (rsm_iface_virtual_addrs_array_ptr);
	
	/* Get the number of HSRP groups on VLAN ifaces				*/ 
	num_groups = hsrp_num_hsrp_groups_on_vlan_get ( num_hsrp_ifaces, hsrp_params_comp_objid);
	
	/* return the total number of groups configured on all VLAN ifaces to caller */
	num_vlan_groups = num_groups;
	
	if (num_groups == 0)
		FRET (OPC_NIL);
	
	/* Obtain the process id of this module.					*/
	module_objid 	= op_id_self ();
	
	/* Obtain the node ID of the node where this process resides*/
	node_objid = op_topo_parent (module_objid);
	
	/* Allocate memory for the HSRP info						*/
	hsrp_info_ptr = (HsrpT_Info*) op_prg_mem_alloc (sizeof (HsrpT_Info));
	
	/* Allocate memory for the array							*/
	rsm_iface_virtual_addrs_array_ptr 	= (HsrpT_Virtual_Addr_Info**) 
											op_prg_mem_alloc (sizeof (HsrpT_Virtual_Addr_Info*) * num_groups);
	
	/* Store the information in HSRP info Ptr					*/
	hsrp_info_ptr->num_groups				= num_groups;
	hsrp_info_ptr->virtual_addrs_array_ptr	= rsm_iface_virtual_addrs_array_ptr;
	
	/* Register the process in the process registry.			*/
	own_process_record_handle 		= (OmsT_Pr_Handle) oms_pr_process_register (node_objid, module_objid, 
										my_prohandle, "hsrp");

	/* Write debug info												*/
	if (op_prg_odb_ltrace_active ("hsrp_rsm"))
		op_prg_odb_print_major ("HSRP: <hsrp_ifaces_parse>", "Registering RSM address array with Iface Name <RSM>", OPC_NIL);
			
	/* Register the protocol attribute in the registry.			*/
	oms_pr_attr_set (own_process_record_handle, 
		"protocol",				OMSC_PR_STRING,		"hsrp",
		"module id", 			OMSC_PR_OBJID, 		module_objid,
		"node id", 				OMSC_PR_OBJID, 		node_objid,
		"iface name",			OMSC_PR_STRING,		"RSM",
		"HSRP Virtual Addr Info",OMSC_PR_POINTER,	hsrp_info_ptr,
		OPC_NIL);
	
	FRET (rsm_iface_virtual_addrs_array_ptr);
	}

static Objid
hsrp_msfc_non_designated_group_objid_get (Objid hsrp_objid, const char* parent_iface_name, 
	const char* iface_name, int group_number)
	{
	int			num_intf, intf_index, num_groups, group_index, ith_group_number;
	Objid		group_cmpd_objid, group_row_objid, ith_intf_objid, subintf_cmpd_objid;
	char		ith_intf_name [HSRPC_SIZEOF_CHAR_ARRAY];
	
	/** Gets the attribute objid for the group under "Non-Designated MSFC Configuration".	**/
	/** This function must be called only for dual-MSFC devices in dual-router mode.		**/
	/** if the parent_iface_name is NIL, then the attribute is present directly	under HSRP	**/
	/** parameters. If the parent_iface_name is not NIL, then the attribute is present 		**/
	/** under a subinterface under that interface.											**/
	FIN (hsrp_msfc_non_designated_group_objid_get ());

	if (parent_iface_name != OPC_NIL)
		{
		num_intf = op_topo_child_count (hsrp_objid, OPC_OBJTYPE_GENERIC);
		for (intf_index = 0; intf_index < num_intf; intf_index++)
			{
			ith_intf_objid = op_topo_child (hsrp_objid, OPC_OBJTYPE_GENERIC, intf_index);
			op_ima_obj_attr_get_str (ith_intf_objid, "Interface Name", HSRPC_SIZEOF_CHAR_ARRAY, ith_intf_name);
			if (strcmp (ith_intf_name, parent_iface_name) == 0)
				break;
			}

		/* Signal error if interface was not found.	*/
		if (intf_index == num_intf)
			{
			FRET (OPC_OBJID_INVALID);
			}
		else
			{
			/* Use the subinterface information inside this as the starting point.	*/
			op_ima_obj_attr_get_objid (ith_intf_objid, "Subinterface Information", &subintf_cmpd_objid);

			/* Set this value in the hsrp_objid variable so that we have a single code path for	*/
			/* ordinary interfaces and subinterfaces.											*/
			hsrp_objid = subintf_cmpd_objid;
			}
		}

	/* Find the interface with the given name under the interface parameters.	*/
	num_intf = op_topo_child_count (hsrp_objid, OPC_OBJTYPE_GENERIC);
	for (intf_index = 0; intf_index < num_intf; intf_index++)
		{
		ith_intf_objid = op_topo_child (hsrp_objid, OPC_OBJTYPE_GENERIC, intf_index);
		op_ima_obj_attr_get_str (ith_intf_objid, "Interface Name", HSRPC_SIZEOF_CHAR_ARRAY, ith_intf_name);
		if (strcmp (ith_intf_name, iface_name) == 0)
			break;
		}

	/* Look further only if interface with the correct name was found.	*/
	if (intf_index < num_intf)
		{
		/* Find the correct group under this interface configuration.	*/
		op_ima_obj_attr_get_objid (ith_intf_objid, "Group Information", &group_cmpd_objid);
		
		num_groups = op_topo_child_count (group_cmpd_objid, OPC_OBJTYPE_GENERIC);
		for (group_index = 0; group_index < num_groups; group_index++)
			{
			group_row_objid = op_topo_child (group_cmpd_objid, OPC_OBJTYPE_GENERIC, group_index);
			op_ima_obj_attr_get_int32 (group_row_objid, "Number", &ith_group_number);

			if (ith_group_number == group_number)
				{
				FRET (group_row_objid);
				}
			}
		}

	FRET (OPC_OBJID_INVALID);
	}

/* End of Function Block */

/* Undefine optional tracing in FIN/FOUT/FRET */
/* The FSM has its own tracing code and the other */
/* functions should not have any tracing.		  */
#undef FIN_TRACING
#define FIN_TRACING

#undef FOUTRET_TRACING
#define FOUTRET_TRACING

#if defined (__cplusplus)
extern "C" {
#endif
	void hsrp (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_hsrp_init (int * init_block_ptr);
	void _op_hsrp_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_hsrp_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_hsrp_alloc (VosT_Obtype, int);
	void _op_hsrp_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
hsrp (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (hsrp ());

		{
		/* Temporary Variables */
		
		/* End of Temporary Variables */


		FSM_ENTER_NO_VARS ("hsrp")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (init) enter executives **/
			FSM_STATE_ENTER_FORCED_NOLABEL (0, "init", "hsrp [init enter execs]")
				FSM_PROFILE_SECTION_IN ("hsrp [init enter execs]", state0_enter_exec)
				{
				/*****************************************************************/	
				/** This is the main HSRP root process.							**/
				/**																**/
				/** This process is invoked by rrp_mgr, when RRP finds that HSRP**/
				/** is configured on any of the interfaces.						**/
				/** 															**/
				/** This HSRP process performs the following steps:				**/
				/** 		1. Parses all attributes configured					**/
				/** 			under "HSRP->HSRP Parameters" and create		**/
				/** 			information	structure for each group			**/
				/** 			configured on the node.							**/
				/**																**/
				/**			2. Spawns "hsrp_group" process for each group		**/
				/**				configured and pass it all the information		**/
				/** 			parsed for the group.							**/
				/*****************************************************************/	
				
				if (LTRACE_ACTIVE)
					{
					op_prg_odb_print_major ("HSRP: <init> Enter Execs", OPC_NIL);
					}
				
				my_prohandle = op_pro_self ();
				
				/* Initialize the UDP command ICI pointer						*/
				udp_com_ici_ptr = OPC_NIL;
				
				/* Create the hash table to hold all the HSRP groups info		*/
				hsrp_group_hash_table = (PrgT_String_Hash_Table *) prg_string_hash_table_create (20, 100);
				
				/* Create the hash table to hold all the HSRP groups stathandles*/
				hsrp_group_stathandle_hash_table = (PrgT_String_Hash_Table *) prg_string_hash_table_create (20, 100);
				
				/* Initialize other state variables								*/
				vlan_names_lptr 					= OPC_NIL;
				rsm_iface_virtual_addrs_array_ptr	= OPC_NIL;
				
				/* Start all the groups configured on this node. First Parse	*/
				/* the interfaces and start hsrp_group prcess for each group	*/		
				hsrp_ifaces_parse ();
					
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** state (init) exit executives **/
			FSM_STATE_EXIT_FORCED (0, "init", "hsrp [init exit execs]")


			/** state (init) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "init", "wait", "tr_1", "hsrp [init -> wait : default / ]")
				/*---------------------------------------------------------*/



			/** state (wait) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "wait", state1_enter_exec, "hsrp [wait enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"hsrp")


			/** state (wait) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "wait", "hsrp [wait exit execs]")
				FSM_PROFILE_SECTION_IN ("hsrp [wait exit execs]", state1_exit_exec)
				{
				/* Process the event only if the efficiency mode has not been		*/
				/* enabled yet. Once efficiency mode is enabled do not process		*/
				/* any event														*/
				hsrp_event_info_get ();
				
				switch (event_info.ev_type)
					{
					case (HsrpC_Event_Msg_Rcvd):
						hsrp_process_packet_arrival ();
						break;
					
					case (HsrpC_Event_Node_Fail):
					case (HsrpC_Event_Node_Rec):
						hsrp_process_node_fail_rec ();
						break;
					
					case (HsrpC_Event_Link_Fail):
					case (HsrpC_Event_Link_Rec):
						hsrp_process_link_fail_rec ();
						break;
					
					default:
						op_prg_odb_print_major ("Unknown event in HSRP", OPC_NIL);
					}
					
				}
				FSM_PROFILE_SECTION_OUT (state1_exit_exec)


			/** state (wait) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "wait", "wait", "tr_4", "hsrp [wait -> wait : default / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"hsrp")
		}
	}




void
_op_hsrp_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
	/* No Diagnostic Block */
	}




void
_op_hsrp_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_hsrp_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_hsrp_svar function. */
#undef hsrp_group_hash_table
#undef event_info
#undef hsrp_group_stathandle_hash_table
#undef udp_com_ici_ptr
#undef my_prohandle
#undef rsm_iface_virtual_addrs_array_ptr
#undef vlan_names_lptr
#undef num_vlan_groups

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_hsrp_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_hsrp_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (hsrp)",
		sizeof (hsrp_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_hsrp_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	hsrp_state * ptr;
	FIN_MT (_op_hsrp_alloc (obtype))

	ptr = (hsrp_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "hsrp [init enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_hsrp_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	hsrp_state		*prs_ptr;

	FIN_MT (_op_hsrp_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (hsrp_state *)gen_ptr;

	if (strcmp ("hsrp_group_hash_table" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->hsrp_group_hash_table);
		FOUT
		}
	if (strcmp ("event_info" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->event_info);
		FOUT
		}
	if (strcmp ("hsrp_group_stathandle_hash_table" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->hsrp_group_stathandle_hash_table);
		FOUT
		}
	if (strcmp ("udp_com_ici_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->udp_com_ici_ptr);
		FOUT
		}
	if (strcmp ("my_prohandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->my_prohandle);
		FOUT
		}
	if (strcmp ("rsm_iface_virtual_addrs_array_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->rsm_iface_virtual_addrs_array_ptr);
		FOUT
		}
	if (strcmp ("vlan_names_lptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->vlan_names_lptr);
		FOUT
		}
	if (strcmp ("num_vlan_groups" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->num_vlan_groups);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

