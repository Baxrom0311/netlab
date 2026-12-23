/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/dhcp/dhcp_pk_support.ex.c (23549 bytes, 743 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* DHCP Protocol Packet support
 *
 ****************************************
 *	    Copyright (c) 2006-2008			*
 *		by OPNET Technologies, Inc.		*
 *       (A Delaware Corporation)      	*
 *    7255 Woodmont Av., Suite 250     	*
 *     Bethesda, MD 20814, U.S.A.       *
 *       All Rights Reserved.          	*
 ****************************************
 */


/* Include directives: */
#include <udp_api.h>
#include "dhcp_pk_support.h"


/* Variables for Pooled memory allocation of DHCP options and lists: */
static Boolean		dhcp_pmo_defined = OPC_FALSE;
static Pmohandle	dhcp_opt_pmo;
static Pmohandle	dhcp_opt_list_pmo;


DhcpT_Opt*
dhcp_opt_create(int code)
	{	
	/* Allocate pooled memory for DHCP options if necessary,
	 * and initialize option fields.  Pool memory is used
	 * here because DHCP options are frequently created and
	 * destroyed during the course of DHCP message exchanges.
	 */
	char		tmp_str[100];
	DhcpT_Opt*	dhcp_opt_ptr;
	
	FIN(dhcp_opt_create(int code));
	
	
	/* Request memory for a single DHCP option: */
	dhcp_opt_ptr = (DhcpT_Opt *)op_prg_pmo_alloc(dhcp_opt_pmo);

	
	if(LTRACE_ACTIVE)
		{
		sprintf(tmp_str, "Creating option type : ");
		if(code == DHCPC_OPT_CLIENTID) strcat(tmp_str, "ClientID");
		if(code == DHCPC_OPT_SERVERID) strcat(tmp_str, "ServerID");
		if(code == DHCPC_OPT_RAPID_COMMIT) strcat(tmp_str, "RapidCommit");
		if(code == DHCPC_OPT_PREFERENCE) strcat(tmp_str, "Preference");
		if(code == DHCPC_OPT_ORO) strcat(tmp_str, "OptionRequest");
		if(code == DHCPC_OPT_IA_NA) strcat(tmp_str, "IANA");
		if(code == DHCPC_OPT_IA_PD) strcat(tmp_str, "IAPD");
		op_prg_odb_print_minor(tmp_str, OPC_NIL);
		}	
	
	/* Initialize the fields in the option: */
	dhcp_opt_ptr->code				= code;
	dhcp_opt_ptr->length			= 0;
	dhcp_opt_ptr->simple_data		= 0;
	dhcp_opt_ptr->simple_data2		= 0;
	dhcp_opt_ptr->complex_data		= OPC_NIL;
	
	FRET(dhcp_opt_ptr);
	}

DhcpT_Opt*
dhcp_opt_copy(DhcpT_Opt* dhcp_opt_ptr)
	{
	/* Copy a DHCP option */
	char		tmp_str[100];
	DhcpT_Opt*	dhcp_opt_copy_ptr;
	
	FIN(dhcp_opt_copy(DhcpT_Opt* dhcp_opt_ptr));

	/* Create a new option: */
	dhcp_opt_copy_ptr = (DhcpT_Opt *)op_prg_pmo_alloc(dhcp_opt_pmo);
	
	if(LTRACE_ACTIVE)
		{
		sprintf(tmp_str, "Copying option type  : ");
		if(dhcp_opt_ptr->code == DHCPC_OPT_CLIENTID) strcat(tmp_str, "ClientID");
		if(dhcp_opt_ptr->code == DHCPC_OPT_SERVERID) strcat(tmp_str, "ServerID");
		if(dhcp_opt_ptr->code == DHCPC_OPT_RAPID_COMMIT) strcat(tmp_str, "RapidCommit");
		if(dhcp_opt_ptr->code == DHCPC_OPT_PREFERENCE) strcat(tmp_str, "Preference");
		if(dhcp_opt_ptr->code == DHCPC_OPT_ORO) strcat(tmp_str, "OptionRequest");
		if(dhcp_opt_ptr->code == DHCPC_OPT_IA_NA) strcat(tmp_str, "IANA");
		if(dhcp_opt_ptr->code == DHCPC_OPT_IA_PD) strcat(tmp_str, "IAPD");
		op_prg_odb_print_minor(tmp_str, OPC_NIL);
		}

	dhcp_opt_copy_ptr->code				= dhcp_opt_ptr->code;
	dhcp_opt_copy_ptr->length			= dhcp_opt_ptr->length;
	dhcp_opt_copy_ptr->simple_data		= dhcp_opt_ptr->simple_data;
	dhcp_opt_copy_ptr->simple_data2		= dhcp_opt_ptr->simple_data2;
	if((dhcp_opt_copy_ptr->code == DHCPC_OPT_IA_NA) || (dhcp_opt_copy_ptr->code == DHCPC_OPT_IA_PD))
		{
		/* Copy the Inet_Address_Range struct: */
		InetT_Address_Range		*tmp_range = inet_address_range_mem_alloc();
		
		*tmp_range = inet_address_range_ptr_copy((InetT_Address_Range *)(dhcp_opt_ptr->complex_data));
		
		dhcp_opt_copy_ptr->complex_data = tmp_range;
		}
	
	FRET(dhcp_opt_copy_ptr);
	}


void
dhcp_opt_destroy(DhcpT_Opt* dhcp_opt_ptr)
	{
	/* Free memory associated with a DHCP option */
	FIN(dhcp_opt_destroy(DhcpT_Opt* dhcp_opt_ptr));
	
	if((dhcp_opt_ptr->code == DHCPC_OPT_IA_NA) && (dhcp_opt_ptr->simple_data2 != DHCPC_NO_ADDR_AVAIL)
		&& (dhcp_opt_ptr->simple_data2 != 0))
		{
		inet_address_range_destroy((InetT_Address_Range*)(dhcp_opt_ptr->complex_data));
		dhcp_opt_ptr->complex_data = OPC_NIL;
		}

	if((dhcp_opt_ptr->code == DHCPC_OPT_IA_PD) && (dhcp_opt_ptr->simple_data2 != DHCPC_NO_PREFIX_AVAIL)
		&& (dhcp_opt_ptr->simple_data2 != 0))	
		{
		inet_address_range_destroy((InetT_Address_Range*)(dhcp_opt_ptr->complex_data));
		dhcp_opt_ptr->complex_data = OPC_NIL;
		}

	op_prg_mem_free(dhcp_opt_ptr);
	
	FOUT;
	}


PrgT_List*
dhcp_optlist_create(void)
	{
	/* Creates a list of DHCP options to be included in a message */
	PrgT_List*	options;

	FIN(dhcp_optlist_create());

	/* Allocate the memory: */
	options = (PrgT_List *)op_prg_pmo_alloc(dhcp_opt_list_pmo);
	
	prg_list_init(options);
		
	FRET(options);
	}


PrgT_List*
dhcp_optlist_copy(PrgT_List* dhcp_optlist_ptr, size_t PRG_ARG_UNUSED(size))
	{
	/* Copies a list of DHCP options */
	PrgT_List*	dhcp_optlist_copy_ptr;
	int			dhcp_optlist_size;
	int			rep;
	DhcpT_Opt*	dhcp_opt_ptr;
	DhcpT_Opt*	dhcp_opt_copy_ptr;
	
	FIN(dhcp_optlist_copy(PrgT_List* dhcp_optlist_ptr));
	
	/* Create the new list: */
	dhcp_optlist_copy_ptr = dhcp_optlist_create();
	
	/* Get the size of the existing list: */
	dhcp_optlist_size = prg_list_size(dhcp_optlist_ptr);
	
	for(rep = 0; rep < dhcp_optlist_size; rep++)
		{
		/* Get the option from the existing list: */
		dhcp_opt_ptr = (DhcpT_Opt *)prg_list_access(dhcp_optlist_ptr, rep);
		
		/* Copy the option: */
		dhcp_opt_copy_ptr = dhcp_opt_copy(dhcp_opt_ptr);
		
		/* Insert the copy into the new list: */
		prg_list_insert(dhcp_optlist_copy_ptr, dhcp_opt_copy_ptr, PRGC_LISTPOS_TAIL);		
		}
	
	FRET(dhcp_optlist_copy_ptr);
	}


void
dhcp_optlist_destroy(PrgT_List* dhcp_optlist_ptr)
	{
	/* Destroys a list of DHCP options */
	DhcpT_Opt*	dhcp_opt_ptr;
	
	FIN(dhcp_optlist_destroy(PrgT_List* dhcp_optlist_ptr));
	
	if(dhcp_optlist_ptr == OPC_NIL)
		FOUT;
	
	while(prg_list_size(dhcp_optlist_ptr))
		{
		dhcp_opt_ptr = (DhcpT_Opt *)prg_list_remove(dhcp_optlist_ptr, PRGC_LISTPOS_HEAD);
		dhcp_opt_destroy(dhcp_opt_ptr);
		}
	
	op_prg_mem_free(dhcp_optlist_ptr);
	
	FOUT;	
	}


DhcpT_Opt*
dhcp_optlist_get_opt(int code, PrgT_List* dhcp_optlist_ptr)
	{
	/* Cycle through the entire list of DHCP options
	 * and return a pointer to a particular option.
	 * This function is used to retrieve a DHCP option which can
	 * appear [0-1] times in a single DHCP message.
	 */
	int			dhcp_optlist_size;
	int			rep;
	DhcpT_Opt*	dhcp_opt_ptr;
	

	FIN(dhcp_optlist_get_opt(int code, PrgT_List* dhcp_optlist_ptr));
	
	/* Get the size of the existing list: */
	dhcp_optlist_size = prg_list_size(dhcp_optlist_ptr);
	
	for(rep = 0; rep < dhcp_optlist_size; rep++)
		{
		dhcp_opt_ptr = (DhcpT_Opt *)prg_list_access(dhcp_optlist_ptr, rep);
		if(dhcp_opt_ptr->code == code)
			FRET(dhcp_opt_ptr);
		}

	FRET(OPC_NIL);
	}


Packet*
dhcp_msg_create(int msg_type, int trans_id)
	{
	/* Create a DHCP header packet, and set the msg_type and
	 * transaction id fields of the header to the specified values.
	 */
	Packet *tmp_pkptr;
	int		tmp_msg_type;
	
	FIN(dhcp_msg_create(int msg_type));
	
	tmp_pkptr = op_pk_create_fmt("dhcp_header");
	
	/* Handle our 2 rapid commit messages appropriately: */
	if(msg_type == DHCPC_MSG_SOLICIT_RAPID)
		tmp_msg_type = DHCPC_MSG_SOLICIT;
	else if(msg_type == DHCPC_MSG_REPLY_RAPID)
		tmp_msg_type = DHCPC_MSG_REPLY;
	else
		tmp_msg_type = msg_type;

	op_pk_fd_set_int32(tmp_pkptr, DHCPC_PK_FIELD_MSG_TYPE, tmp_msg_type, OPC_FIELD_SIZE_UNCHANGED);
	op_pk_fd_set_int32(tmp_pkptr, DHCPC_PK_FIELD_TRANS_ID, trans_id, OPC_FIELD_SIZE_UNCHANGED);

	if(LTRACE_ACTIVE)
		{
		char tmp_str[100];
		sprintf(tmp_str, "Creating message type: ");
		if(tmp_msg_type == DHCPC_MSG_SOLICIT) strcat(tmp_str, "SOLICIT");
		if(tmp_msg_type == DHCPC_MSG_ADVERTISE) strcat(tmp_str, "ADVERTISE");
		if(tmp_msg_type == DHCPC_MSG_REQUEST) strcat(tmp_str, "REQUEST");
		if(tmp_msg_type == DHCPC_MSG_REPLY) strcat(tmp_str, "REPLY");
		if(tmp_msg_type == DHCPC_MSG_RENEW) strcat(tmp_str, "RENEW");
		if(tmp_msg_type == DHCPC_MSG_REBIND) strcat(tmp_str, "REBIND");
		op_prg_odb_print_minor(tmp_str, OPC_NIL);
		}
	
	FRET(tmp_pkptr);
	}


void
dhcp_msg_parse(Packet* pkptr, int* type, int* trans_id)
	{
	/* Description: This function will parse the pkptr, and fill in the
	 * values for the message type, transaction id, and the list of
	 * DHCP options included in the packet.
	 */
	FIN(dhcp_msg_parse(<args>));
	
	op_pk_fd_get_int32(pkptr, DHCPC_PK_FIELD_MSG_TYPE, type);
	op_pk_fd_get_int32(pkptr, DHCPC_PK_FIELD_TRANS_ID, trans_id);
	
	FOUT;
	}

void
dhcp_msg_finalize(Packet* pkptr, PrgT_List* dhcp_optlist_ptr)
	{
	/* Description: This function takes a list of DHCP options,
	 * computes the total "over the wire" size of all the options,
	 * sets the length of the packet to accurately reflect
	 * this calculated length and sets the value of the options
	 * field to point to the list.
	 */
	int			dhcp_optlist_size;
	int			rep;
	DhcpT_Opt*	dhcp_opt_ptr;
	int			total_opt_size = 0;
	
	FIN(dhcp_msg_finalize(<args>));
	
	/* Get the size of the list of options to be added: */
	dhcp_optlist_size = prg_list_size(dhcp_optlist_ptr);
	
	for (rep = 0; rep < dhcp_optlist_size; rep++)
		{
		dhcp_opt_ptr = (DhcpT_Opt *)prg_list_access(dhcp_optlist_ptr, rep);
		total_opt_size += dhcp_opt_ptr->length;
		}
	
	/* Include the data in the options field: */
	op_pk_fd_set_ptr(pkptr, DHCPC_PK_FIELD_OPTIONS, dhcp_optlist_ptr, OPC_FIELD_SIZE_UNCHANGED,
					 dhcp_dummy_copyproc, dhcp_dummy_destroyproc,
					 sizeof(PrgT_List*));

	/* Set the bulk data size to the total size of all the options: */
	op_pk_bulk_size_set(pkptr, total_opt_size * 8);

	FOUT;
	}


void*
dhcp_dummy_copyproc(void *ptr, size_t PRG_ARG_UNUSED(size))
	{
	FIN(dhcp_dummy_copyproc(<args>));
	FRET(ptr);
	}

void
dhcp_dummy_destroyproc(void * PRG_ARG_UNUSED(ptr))
	{
	FIN(dhcp_dummy_destroyproc(<args>));
	FOUT;	
	}



DhcpT_Opt*
dhcp_opt_create_id(int code, Objid duid)
	{
	/* Description: Create a Server or Client ID option,
	 * based on the specified code, and filled in using
	 * the duid specified.
	 * NOTE: Since this is an internal support function,
	 * it will not validate the code- it MUST either
	 * be DHCPC_OPT_CLIENTID or DHCPC_OPT_SERVERID.
	 */
	DhcpT_Opt* dhcp_opt_ptr;
	
	FIN(dhcp_opt_create_id(<args>));
	
	dhcp_opt_ptr = dhcp_opt_create(code);
	dhcp_opt_ptr->length = DHCPC_DUID_LL_LEN;
	dhcp_opt_ptr->simple_data = duid;
		
	FRET(dhcp_opt_ptr);
	}


double
dhcp_get_retrans_time(double RTprev, int IRT, int MRT)
	{
	/* Description: Taken directly out of RFC3315, Section 14,
	 * this function will compute a retransmission time value
	 * based on the inputs:
	 * RTprev: The previous retransmission time.  This should be
	 *		   set to 0 by the caller if a retransmit has not yet
	 *		   occurred.
	 * IRT: Initial retransmission time
	 * MRT: Maximum retransmission time
	 */
	double RT, RAND = 0;
	
	FIN(dhcp_get_retrans_time(<args>));

	
	/* Get a random value, and adjust it's range to match that
	 * specified by the RFC:
	 */
	RAND = (op_dist_uniform(0.2) - 0.1);

	
	/* Get the retransmission time: */
	if(RTprev == 0)
		RT = IRT + RAND * IRT;
	else
		RT = (2 * RTprev) + (RAND * RTprev);

	
	/* If MRT is not 0, and the calculated retransmission time has
	 * exceeded the MRT, restrict the RT to the MRT + a small 
	 * randomization:
	 */
	if((MRT > 0) && (RT > MRT))
		RT = MRT + RAND * MRT;
		
		
	FRET(RT);
	}


void
dhcp_init_pmo(void)
	{
	/* Initialize all the pooled memory handles. */
		
	if (dhcp_pmo_defined == OPC_FALSE)
		{
		dhcp_opt_pmo = op_prg_pmo_define("DHCP Options", sizeof(DhcpT_Opt), 500);
		dhcp_opt_list_pmo = op_prg_pmo_define("DHCP Options", sizeof(PrgT_List), 500);

		dhcp_pmo_defined = OPC_TRUE;
		}
	
	}


int
dhcp_get_ipv6_table_index_from_name(char* name, IpT_Rte_Module_Data* ip_support_module_ptr)
	{
	/* This function will get the index into the internal IP interfaces table,
	 * based on the given name.  DHCP uses this at initialization to create
	 * it's own table of the interfaces it's listening on, and uses this
	 * index for sending/receiving messages.
	 */
	
	int		intf_index;
	Boolean status;
		
	FIN(dhcp_get_iface_idx_from_iface_name(<args>));

	/* Use the Inet API to obtain the interface */
	status = inet_rte_is_local_intf_name (name, ip_support_module_ptr, &intf_index, OPC_NIL, InetC_Addr_Family_v6);
	
	if (!status)
		intf_index = -1;
		
	FRET(intf_index);
	}


int
dhcp_connect_to_udp(int port_num, Objid module_objid, Objid* udp_objid,
	int* input_strm, int* output_strm, Ici* ici_ptr)
	{
	/* Register the application's receive port indicated by port_num
	 * with the UDP process.  Note: DHCP clients and servers listen
	 * on different port numbers.
	 */

	/* Variables to discover the UDP module: */
	List			proc_record_handle_list;
	OmsT_Pr_Handle	process_record_handle;
	
	int			ind;
	
	FIN (dhcp_create_udp_rcv_port(int port_num));

	/* Get a list of all modules with the name UDP: */
	op_prg_list_init (&proc_record_handle_list);

	oms_pr_process_discover (module_objid, &proc_record_handle_list,
		"protocol",		OMSC_PR_STRING,		"udp",
		OPC_NIL);

	
	/* If there's NO modules named UDP, exit now: */
	if (op_prg_list_size (&proc_record_handle_list) != 1)
		op_sim_end ("Error: Unable to obtain UDP ObjId.", "", "", "");
	
	/* Assume there is only one UDP module in the node.
	 * Get the process record handle for the udp process model:
	 */
	process_record_handle = (OmsT_Pr_Handle)
		op_prg_list_remove (&proc_record_handle_list, OPC_LISTPOS_HEAD);

	/* Obtain the module object id of UDP: */
	oms_pr_attr_get (process_record_handle, "module objid", OMSC_PR_OBJID,
		udp_objid);
	
	/* Determine the input and output stream indices: */
	oms_tan_neighbor_streams_find (module_objid, *udp_objid, input_strm, output_strm);
	
	/* Issue the CREATE_PORT command. */
	op_ici_attr_set (ici_ptr, "local_port", port_num);
	op_ici_install (ici_ptr);
	op_intrpt_force_remote (UDPC_COMMAND_CREATE_PORT, *udp_objid);

	/* Get the status indication from the ici */
	op_ici_attr_get (ici_ptr, "status", &ind); 
	FRET (ind);
	}


DhcpT_Stathandles*
dhcp_get_global_stathandles(void)
	{
	/* Registers the global statistic handles for DHCP,
	 * and returns a pointer to the handles struct.
	 */
	
	static Boolean				stat_handles_registered = OPC_FALSE;
	static DhcpT_Stathandles*	stat_handle_ptr = OPC_NIL;
	
	FIN(dhcp_get_global_stathandles());
	
	if(stat_handles_registered == OPC_FALSE)
		{
		/* Nobody has yet called this function to start global stats
		 * logging, so we must register the global handles here.
		 */
		stat_handle_ptr = (DhcpT_Stathandles *)op_prg_mem_alloc(sizeof(DhcpT_Stathandles));
		
		stat_handle_ptr->msg_count_solicit			= op_stat_reg("DHCP.Solicit Message Count", OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
		stat_handle_ptr->msg_count_solicit_rapid	= op_stat_reg("DHCP.Rapid Commit Solicit Message Count", OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
		stat_handle_ptr->msg_count_advertise		= op_stat_reg("DHCP.Advertise Message Count", OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
		stat_handle_ptr->msg_count_request			= op_stat_reg("DHCP.Request Message Count", OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
		stat_handle_ptr->msg_count_reply			= op_stat_reg("DHCP.Reply Message Count", OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
		stat_handle_ptr->msg_count_reply_rapid		= op_stat_reg("DHCP.Rapid Commit Reply Message Count", OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
		stat_handle_ptr->msg_count_renew			= op_stat_reg("DHCP.Renew Message Count", OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
		stat_handle_ptr->msg_count_rebind			= op_stat_reg("DHCP.Rebind Message Count", OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);

		stat_handle_ptr->msg_count_retransmits		= op_stat_reg("DHCP.Total Retransmissions", OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);

		stat_handle_ptr->assign_count_prefix		= op_stat_reg("DHCP.Prefixes Assigned", OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
		stat_handle_ptr->assign_count_addr			= op_stat_reg("DHCP.Addresses Assigned", OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
		
		stat_handle_ptr->assign_renews_prefix		= op_stat_reg("DHCP.Total Prefix Assignment Renewals", OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
		stat_handle_ptr->assign_renews_addr			= op_stat_reg("DHCP.Total Address Assignment Renewals", OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);
		
		stat_handle_ptr->trans_delay				= op_stat_reg("DHCP.Total Transaction Delays", OPC_STAT_INDEX_NONE, OPC_STAT_GLOBAL);

		stat_handles_registered = OPC_TRUE;
		}
	
	FRET(stat_handle_ptr);
	}


DhcpT_Stathandles*
dhcp_get_local_stathandles(int node_type)
	{
	/* Allocates a new handle for local DHCP statistics, names them
	 * appropriately, and returns a pointer to the stats.
	 */
	
	DhcpT_Stathandles*	stat_handle_ptr = OPC_NIL;
	
	FIN(dhcp_get_local_stathandles());
	
	stat_handle_ptr = (DhcpT_Stathandles *)op_prg_mem_alloc(sizeof(DhcpT_Stathandles));
		
	stat_handle_ptr->msg_count_solicit			= op_stat_reg("DHCP.Solicit Message Count", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	stat_handle_ptr->msg_count_solicit_rapid	= op_stat_reg("DHCP.Rapid Commit Solicit Message Count", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	stat_handle_ptr->msg_count_advertise		= op_stat_reg("DHCP.Advertise Message Count", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	stat_handle_ptr->msg_count_request			= op_stat_reg("DHCP.Request Message Count", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	stat_handle_ptr->msg_count_reply			= op_stat_reg("DHCP.Reply Message Count", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	stat_handle_ptr->msg_count_reply_rapid		= op_stat_reg("DHCP.Rapid Commit Reply Message Count", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	stat_handle_ptr->msg_count_renew			= op_stat_reg("DHCP.Renew Message Count", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	stat_handle_ptr->msg_count_rebind			= op_stat_reg("DHCP.Rebind Message Count", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);

	stat_handle_ptr->msg_count_retransmits		= op_stat_reg("DHCP.Retransmissions", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);

	stat_handle_ptr->assign_count_prefix		= op_stat_reg("DHCP.Prefixes Assigned", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	stat_handle_ptr->assign_count_addr			= op_stat_reg("DHCP.Addresses Assigned", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
		
	stat_handle_ptr->assign_renews_prefix		= op_stat_reg("DHCP.Prefix Assignment Renewals", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	stat_handle_ptr->assign_renews_addr			= op_stat_reg("DHCP.Address Assignment Renewals", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	
	stat_handle_ptr->trans_delay				= op_stat_reg("DHCP.Transaction Delay", OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);

	/* Now, rename the stats for clients and servers to better reflect their meaning: */
	if(node_type == DHCPC_CLIENT)
		{
		op_stat_rename(stat_handle_ptr->msg_count_solicit, "Solicit Messages Sent");
		op_stat_rename(stat_handle_ptr->msg_count_solicit_rapid, "Rapid Commit Solicit Messages Sent");
		op_stat_rename(stat_handle_ptr->msg_count_advertise, "Advertise Messages Received");
		op_stat_rename(stat_handle_ptr->msg_count_request, "Request Messages Sent");
		op_stat_rename(stat_handle_ptr->msg_count_reply, "Reply Messages Received");
		op_stat_rename(stat_handle_ptr->msg_count_reply_rapid, "Rapid Commit Reply Messages Received");
		op_stat_rename(stat_handle_ptr->msg_count_renew, "Renew Messages Sent");
		op_stat_rename(stat_handle_ptr->msg_count_rebind, "Rebind Messages Sent");
		}
	else if(node_type == DHCPC_SERVER)
		{
		op_stat_rename(stat_handle_ptr->msg_count_solicit, "Solicit Messages Received");
		op_stat_rename(stat_handle_ptr->msg_count_solicit_rapid, "Rapid Commit Solicit Messages Received");
		op_stat_rename(stat_handle_ptr->msg_count_advertise, "Advertise Messages Sent");
		op_stat_rename(stat_handle_ptr->msg_count_request, "Request Messages Received");
		op_stat_rename(stat_handle_ptr->msg_count_reply, "Reply Messages Sent");
		op_stat_rename(stat_handle_ptr->msg_count_reply_rapid, "Rapid Commit Reply Messages Sent");
		op_stat_rename(stat_handle_ptr->msg_count_renew, "Renew Messages Received");
		op_stat_rename(stat_handle_ptr->msg_count_rebind, "Rebind Messages Received");
		}
	
	FRET(stat_handle_ptr);
	}


void
dhcp_stat_increment(int statistic, int node_type, int opt_value,
				 DhcpT_Stathandles* global_stats, DhcpT_Stathandles* local_stats)
	{
	/* This function will update both the global and local statistic passed
	 * in as the argument.  The node_type will indicate if the node calling
	 * this function is a client or server.  This is necessary because we
	 * want only the sender of any particular message to update the global
	 * statistic (to avoid both the client and server counting the same
	 * message twice), but all nodes update all statistics locally.
	 */
	
	FIN(dhcp_stat_update(<args>));
	
	switch(statistic)
		{
		
		case DHCPC_MSG_SOLICIT:
		op_stat_write(local_stats->msg_count_solicit, 1.0);
		if(node_type == DHCPC_CLIENT)
			op_stat_write(global_stats->msg_count_solicit, 1.0);
		break;
		

		case DHCPC_MSG_SOLICIT_RAPID:
		op_stat_write(local_stats->msg_count_solicit_rapid, 1.0);
		if(node_type == DHCPC_CLIENT)
			op_stat_write(global_stats->msg_count_solicit_rapid, 1.0);
		break;

		
		case DHCPC_MSG_ADVERTISE:
		op_stat_write(local_stats->msg_count_advertise, 1.0);
		if(node_type == DHCPC_SERVER)
			op_stat_write(global_stats->msg_count_advertise, 1.0);
		break;

		
		case DHCPC_MSG_REQUEST:
		op_stat_write(local_stats->msg_count_request, 1.0);
		if(node_type == DHCPC_CLIENT)
			op_stat_write(global_stats->msg_count_request, 1.0);
		break;

		
		case DHCPC_MSG_REPLY:
		op_stat_write(local_stats->msg_count_reply, 1.0);
		if(node_type == DHCPC_SERVER)
			op_stat_write(global_stats->msg_count_reply, 1.0);
		break;
		

		case DHCPC_MSG_REPLY_RAPID:
		op_stat_write(local_stats->msg_count_reply_rapid, 1.0);
		if(node_type == DHCPC_SERVER)
			op_stat_write(global_stats->msg_count_reply_rapid, 1.0);
		break;

		
		case DHCPC_MSG_RENEW:
		op_stat_write(local_stats->msg_count_renew, 1.0);
		if(node_type == DHCPC_CLIENT)
			op_stat_write(global_stats->msg_count_renew, 1.0);
		break;

		
		case DHCPC_MSG_REBIND:
		op_stat_write(local_stats->msg_count_rebind, 1.0);
		if(node_type == DHCPC_CLIENT)
			op_stat_write(global_stats->msg_count_rebind, 1.0);
		break;

		
		case DHCPC_MSG_RETRANSMIT:
		op_stat_write(local_stats->msg_count_retransmits, 1.0);
		if(node_type == DHCPC_CLIENT)
			op_stat_write(global_stats->msg_count_retransmits, 1.0);
		break;

		
		case DHCPC_COUNT_NEW_PREFIX:
		op_stat_write(local_stats->assign_count_prefix, opt_value);
		if(node_type == DHCPC_SERVER)
			op_stat_write(global_stats->assign_count_prefix, opt_value);
		break;
		

		case DHCPC_COUNT_NEW_ADDR:
		op_stat_write(local_stats->assign_count_addr, opt_value);
		if(node_type == DHCPC_SERVER)
			op_stat_write(global_stats->assign_count_addr, opt_value);
		break;

		
		case DHCPC_COUNT_RENEW_PREFIX:
		op_stat_write(local_stats->assign_renews_prefix, opt_value);
		if(node_type == DHCPC_SERVER)
			op_stat_write(global_stats->assign_renews_prefix, opt_value);
		break;

		
		case DHCPC_COUNT_RENEW_ADDR:
		op_stat_write(local_stats->assign_renews_addr, opt_value);
		if(node_type == DHCPC_SERVER)
			op_stat_write(global_stats->assign_renews_addr, opt_value);
		break;


		case DHCPC_TRANSACTION_DELAY:
		op_stat_write(local_stats->trans_delay, opt_value);
		if(node_type == DHCPC_SERVER)
			op_stat_write(global_stats->trans_delay, opt_value);
		break;		
		
		default:
		break;
		}
	
	
	FOUT;
	}

void
dhcp_log(const char* message, Boolean log_active, Log_Handle log_handle, PrgT_Log_Severity_Type severity)
	{
	/* Handle output to various logs. */
	if(op_prg_odb_ltrace_active("dhcp") == OPC_TRUE)
		op_prg_odb_print_minor(message, OPC_NIL);

	if(log_active)
		{
		op_prg_log_handle_severity_set(&log_handle, severity);
		op_prg_log_entry_write(log_handle, message);
		}
	}
