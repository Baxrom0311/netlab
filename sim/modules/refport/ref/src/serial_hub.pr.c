/* PROVENANCE: the reference's own process model ip/serial_hub.pr.m, OPNET Modeler 14.5 standard model library,
 * turned into its C form by the reference's own tool in the reference VM on 2026-12-22:
 *   op_mko.exe -type pr -m serial_hub -mod_dirs C:\Users\Docker\nlgen_pr
 * (35889 bytes, 1030 lines as generated; sha256 888ade5df2ba99bf097594e16035ce37b206bb146eb0592217788397716bfab2).
 * The installation ships this model as a .pr.m only. Manifest row: model `serial_hub` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum; eight
 * models that DO ship a .pr.c were regenerated the same way and each differs from the shipped
 * file in the stamp line only. Not our work. Used under the permission recorded in
 * sim/CONTRACT.md. Changes: this header; CR removed.
 */
/* Process model C form file: serial_hub.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char serial_hub_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2AFA3A 6B2AFA3A 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

#include <ip_addr_v4.h>
#include <ip_dgram_sup.h>
#include <ip_support.h>
#include <ip_cmn_rte_table.h>
#include <ip_rte_support.h>
#include <oms_pr.h>
#include <rsvp.h>
#include <oms_tan.h>

/* The initialization of this process model relies on	*/
/* the completion of initialization of IP in all the	*/
/* connected nodes.										*/
#define IP_INIT_INTRPT_COUNT	4
#define	IP_INIT_WAIT			-99
#define IP_HUB_INIT_START		-98

#define	INIT_WAIT				(intrpt_code == IP_INIT_WAIT)
#define	IP_INIT_COMPLETE		(intrpt_code == IP_HUB_INIT_START)
#define LTRACE_ACTIVE 			(op_prg_odb_ltrace_active ("ip_hub"))

/* Default size of the fast lookup table.	*/
#define IPC_HUB_RTABLE_SIZE		256

/* Data structure to store the stream indices to	*/
/* which a packet destined to a particular ip 		*/
/* address should be forwarded. For unicast 		*/
/* addresses, there will be only one entry. But		*/
/* subnet level broadcast addresses could have 		*/
/* multiple entries.								*/

typedef struct IpT_Hub_Stream_Index_Table
	{
	short		num_entries;			/* Number of entries in the table		*/
	short		avail_size;				/* Number of entries for which memory	*/
										/* has been allocated. Memory is always	*/
										/* allocated in 32 bit chunks. So if the*/
										/* table contains odd number of entries,*/
										/* avail_size will be one more than the	*/
										/* number of entries.					*/
	short*		stream_index_array;		/* Array of output stream indices		*/
	Boolean		dup_addr_log_written;	/* Flag to check if log is written for	*/
										/* if interfaces with duplicate address	*/	
										/* were detected.						*/
	} IpT_Hub_Stream_Index_Table;

/* Pool memory object handle for IpT_Hub_Stream_Index_Table structures			*/
static Pmohandle	ip_hub_strm_index_table_pmh;
/* Categorized memory object handle for the stream index array in the previous	*/
/* structure.																	*/
static Cmohandle	ip_hub_strm_index_array_cmh;

/* Function Prototypes.	*/
static void 	ip_hub_initialize ();
static void 	ip_hub_forward (int instrm, Packet* pkptr);
static void 	ip_hub_interface_ip_addrs_add (IpT_Rte_Module_Data* iprmd_ptr, Objid link_objid, int strm_index);
static void		ip_hub_forwarding_table_print ();
static void		ip_hub_no_route_log_write (int in_strm_index, InetT_Address dest_addr, InetT_Address next_addr);
static void		ip_hub_duplicate_addresses_log_write (char* addr_str);
static void		ip_hub_error (const char* msg_string1, const char* msg_string2, const char* msg_string3);
static IpT_Hub_Stream_Index_Table* ip_hub_stream_index_table_create (int stream_index);
static void		ip_hub_stream_index_table_add (IpT_Hub_Stream_Index_Table* strm_index_tbl_ptr, int stream_index);
static void		ip_hub_pmh_cmh_init (void);

static void			ip_hub_record_route_in_rsvp_packet (Packet* pkptr);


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
	int	                    		ip_init_intrpt_count                            ;	/* Number of interrupts already executed while waiting for IP initialization.  */
	PrgT_String_Hash_Table*			local_htable_ptr                                ;	/* String hash table used to map next hop ip addresses to a   */
	                        		                                                	/* table of output stream indices. This hash table would     */
	                        		                                                	/* contain entries corresponding to the ip addresses of all  */
	                        		                                                	/* the interfaces and subinterfaces to which this switch is  */
	                        		                                                	/* connected and also the subnet level broadcast addresses   */
	                        		                                                	/* of the IP subnets to which they belong. i.e it will have  */
	                        		                                                	/* an entry for every valid next hop address of a packet     */
	                        		                                                	/* that this node might have to forward.                 */
	} serial_hub_state;

#define ip_init_intrpt_count    		op_sv_ptr->ip_init_intrpt_count
#define local_htable_ptr        		op_sv_ptr->local_htable_ptr

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	serial_hub_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((serial_hub_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void
ip_hub_initialize ()
	{
	int						i;
    int						receiver_count;
    int						est_hash_table_size;
	int						num_nodes;
	Objid					hub_obj_id;
	Objid					strm_objid;
	Objid					receiver_objid;
	Objid					router_tx_objid;
	Objid					router_objid;
	Objid					link_objid;
	Objid					my_node_objid;
	IpT_Rte_Module_Data* 	module_data_ptr;
	int						stream_index;
		
	/** This function initialize a table contains information of 	**/
	/** all the routers that connected to this hub. It stores     	**/
	/** the corresponding routing information of the router and   	**/
	/** assoicated the router with a input stream to the hub module.**/
	FIN (ip_hub_initialize ());

	/* Initialize the pool memory and categorized memory handles	*/
	ip_hub_pmh_cmh_init ();
	/* Obtain the surrounding module and node object identifiers.   */
	hub_obj_id = op_id_self ();
	
	/* Initialize the hash table that will be used to store the		*/
	/* stream indices corresponding to a particular ip address. This*/
	/* hashtable will contain entries corresponding to the interface*/
	/* address and broadcast address of the physical interface and	*/
	/* the subinterfaces that are connected to this node.			*/

	/* The number of entries in the hashtable can be estimated as	*/
	/* follows.														*/
	/* One for the broadcast address of the physical interfaces		*/
	/* One for each of the connected physical interfaces.			*/
	/* Assuming a full mesh of PVCs, number of subinterfaces =		*/
	/* N * (N - 1) where N is number of connected nodes.			*/
	/* N * (N - 1) / 2 entries corresponding to subinterface		*/
	/* broadcast addresses.											*/
	/* So Total number of entries = 1.5 N^2 - 0.5 N + 1				*/
	my_node_objid = op_topo_parent (hub_obj_id);
	num_nodes = op_topo_assoc_count (my_node_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_LINK);
	est_hash_table_size = (1.5 * num_nodes * num_nodes - 0.5 * num_nodes) + 1;
	local_htable_ptr = prg_string_hash_table_create (est_hash_table_size, IPC_ADDR_STR_LEN);

	/* Determine the number of connected clients by counting the 	*/
	/* number of connected receivers								*/
	receiver_count = op_topo_assoc_count (hub_obj_id, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_PTRX);

	for (i = 0; i < receiver_count; i++)
		{
        /* Go through each receiver in turn 						*/
		receiver_objid = op_topo_assoc (hub_obj_id, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_PTRX, i);
	
		if (op_topo_assoc_count (receiver_objid, OPC_TOPO_ASSOC_IN, OPC_OBJMTYPE_LINK) > 0)
			{
			/* Determine the stream index from receiver to the hub  */
			/* Here the stream index for incomming and outgoing is  */
			/* assumed to have the same index number on the switch  */
			/* module. 											    */
			strm_objid = op_topo_assoc (receiver_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_STRM, 0);
			op_ima_obj_attr_get (strm_objid, "dest stream", &stream_index);

			/* Determine the router node id and the link object id  */
			/* connected to this hub node 						    */
			link_objid   = op_topo_assoc (receiver_objid, OPC_TOPO_ASSOC_IN, OPC_OBJMTYPE_LINK, 0);
			router_tx_objid = op_topo_assoc (receiver_objid, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_PTTX, 0);
			router_objid = op_topo_parent (router_tx_objid);
			
			/* Get a pointer to the ip module data of the router	*/
			module_data_ptr = ip_support_module_data_get (router_objid);
			
			if (OPC_NIL == module_data_ptr)
				{
				/* Skip this node since it does not contain an IP 	*/
				/* module.											*/
				continue;
				}
			
			/* Insert addresses of this router into the hashtable	*/
			ip_hub_interface_ip_addrs_add (module_data_ptr, link_objid, stream_index);
			}
		}

	FOUT;
	}

static void
ip_hub_forward (int instrm, Packet* pkptr)
	{
	IpT_Dgram_Fields*		pk_fd_ptr;
	InetT_Address			next_addr;
	char					next_addr_str [IPC_ADDR_STR_LEN];
	int						i;
	Packet*					pk_copy_ptr;
	const IpT_Hub_Stream_Index_Table* output_strm_index_tbl_ptr;
	
	/* For debugging use 											*/
	char 					str1 [128], str2 [128];
	InetT_Address			dest_addr, src_addr;
	char					dest_addr_str [IPC_ADDR_STR_LEN], src_addr_str [IPC_ADDR_STR_LEN];
	
	/** Forwarding the ip packet to the approperiate output stream **/
	/** based on the routing information on the router.			   **/
	FIN (ip_hub_forward (instrm, pkptr));
	
	/* Determine the next hop address in the IP packet. 			*/
	op_pk_nfd_access (pkptr, "fields", &pk_fd_ptr);
	next_addr	= inet_address_copy (pk_fd_ptr->next_addr);
	
	/* Get a string form of the next hop address so that we can look*/
	/* it up in the hash table.										*/
	inet_address_print (next_addr_str, next_addr);

	if (LTRACE_ACTIVE)
		{
		/* Debugging information                            		*/
		dest_addr = inet_address_copy (pk_fd_ptr->dest_addr);
		src_addr  = inet_address_copy (pk_fd_ptr->src_addr);
		inet_address_print (dest_addr_str, dest_addr);
		inet_address_print (src_addr_str, src_addr);
		
		sprintf (str1, "Source IP (%s)  Destination IP (%s)", src_addr_str, dest_addr_str);
		sprintf (str2, "Input stream (%d)  Next Addr (%s)", instrm, next_addr_str);
		op_prg_odb_print_major (str1, str2, OPC_NIL);

		inet_address_destroy (dest_addr);
		inet_address_destroy (src_addr);
		}
	
	/* Get the output streams to which the packet should be 		*/
	/* forwarded from the hashtable.								*/
	output_strm_index_tbl_ptr = (IpT_Hub_Stream_Index_Table*) 
		prg_string_hash_table_item_get (local_htable_ptr, next_addr_str);

	if (OPC_NIL == output_strm_index_tbl_ptr)
		{
		/* We got a packet with an unexpected next hop				*/
		/* Print out a simulation log entry and destroy the packet	*/
		dest_addr = inet_address_copy (pk_fd_ptr->dest_addr);
		ip_hub_no_route_log_write (instrm, dest_addr, next_addr);
		op_pk_destroy (pkptr);
		inet_address_destroy (dest_addr);
		}
	else
		{
		/* Check if the protocol is RSVP for this packet. If yes	*/
		/* then we might need to set this Hub's info into the pkt	*/
		if (pk_fd_ptr->protocol == IpC_Protocol_Rsvp)
			{
			/* The packet is an RSVP packet and there are LSPs in	*/
		    /* the network so we need to record the route in the pkt*/
			ip_hub_record_route_in_rsvp_packet (pkptr);
			}
		
		/* Send a copy of the packet to all but the first stream in	*/
		/* the table. The original packet would be sent out on the	*/
		/* last stream.												*/
		for (i = 1; i < output_strm_index_tbl_ptr->num_entries; i++)
			{
			/* Do not send the packet back on the stream on which	*/
			/* it was received.										*/
			if (instrm != output_strm_index_tbl_ptr->stream_index_array [i])
				{
				pk_copy_ptr = op_pk_copy (pkptr);
				op_pk_send (pk_copy_ptr, output_strm_index_tbl_ptr->stream_index_array [i]);
				}
			}

		/* Send out the original packet on the first stream			*/
		/* Again make sure we do not send the packet back on the 	*/
		/* stream on which it was received.							*/
		if (instrm != output_strm_index_tbl_ptr->stream_index_array [0])
			{
			op_pk_send (pkptr, output_strm_index_tbl_ptr->stream_index_array [0]);
			}
		else
			{
			/* We do not need the original packet anymore.			*/
			op_pk_destroy (pkptr);
			}
		}
	inet_address_destroy (next_addr);
	
	FOUT;
	}

static void
ip_hub_interface_ip_addrs_add (IpT_Rte_Module_Data* iprmd_ptr, Objid link_objid, int strm_index)
	{
	int							i;
	int							phys_intf_index, num_subinterfaces;
	IpT_Interface_Info			*phys_intf_info_ptr = OPC_NIL, *subintf_info_ptr;
	char						addr_str [IPC_ADDR_STR_LEN];
	IpT_Hub_Stream_Index_Table	*strm_index_tbl_ptr, 
								*broadcast_addr_index_tbl_ptr,
								*old_strm_index_tbl_ptr;
	InetT_Address				intf_address;

	/* This function adds entries to the hash table corresponding to	*/
	/* the ip addresses of the physical and subinterfaces of the 		*/
	/* specified router and also the broadcast addresses of the IP		*/
	/* subnet to which each of these interfaces belong. In the case of	*/
	/* broadcast addresses, if an entry already exists in the hashtable	*/
	/* the current stream index is added to the	existing entry			*/

	FIN (ip_hub_interface_ip_addrs_add (iprmd_ptr, link_objid, strm_index));

	/* Find the interface associated with the link object 				*/
	phys_intf_index = ip_rte_phys_intf_index_from_link_id_obtain (iprmd_ptr, link_objid);

	/* Check for validity of Interface index. It might happen that		*/
	/* the interface index is invalid i.e. -50 in special cases			*/
	/* Such as Aggregated interface off type "Multui-PPP"				*/
	if (phys_intf_index < 0)
		FOUT;
		
	/* Get the physical Interface Info									*/
	phys_intf_info_ptr = ip_rte_intf_tbl_access (iprmd_ptr, phys_intf_index);
	
	/* Check the validity of Interface information						*/
	if (phys_intf_info_ptr == OPC_NIL)
		FOUT;
	
	/* Create a stream index table structure containing just the current*/
	/* stream index. In order to conserve memory the entries in the		*/
	/* hashtable corresponding to the the physical and subinterfaces 	*/
	/* can share the same structure.									*/
	strm_index_tbl_ptr = ip_hub_stream_index_table_create (strm_index);

	/* Get the number of subinterfaces									*/
	num_subinterfaces = ip_rte_num_subinterfaces_get (phys_intf_info_ptr);
	
	/* Loop through the physical interface and the subinterface			*/
	for (i = IPC_SUBINTF_PHYS_INTF; i < num_subinterfaces; i++)
		{
		/* Obtain the interface info from the interface table list 		*/
		subintf_info_ptr = ip_rte_intf_tbl_access (iprmd_ptr, 
			ip_rte_subintf_index_get (iprmd_ptr, phys_intf_index, i));
		
		/* If this is a ip interface without an ip addresse, skip it	*/
		intf_address = inet_rte_v4intf_addr_get (subintf_info_ptr);
		if (inet_address_equal (intf_address, InetI_No_Ipv4_Address))
			{
			continue;
			}

		/* Create a string form of the interface address				*/
		inet_address_print (addr_str, intf_address);

		/* Destroy the address now that we no longer need it			*/
		inet_address_destroy (intf_address);

		/* Check if an entry already exisits for this address. If yes,	*/
		/* warn the user using a log and override the contents with		*/
		/* latest finding.												*/
		old_strm_index_tbl_ptr = (IpT_Hub_Stream_Index_Table*) 
			prg_string_hash_table_item_get (local_htable_ptr, addr_str);
		
		if (OPC_NIL != old_strm_index_tbl_ptr)
			{
			if (!old_strm_index_tbl_ptr->dup_addr_log_written)
				{
				/* Write a log to indicate duplicate adrresses only once */
				ip_hub_duplicate_addresses_log_write (addr_str);
				}
			
			/* As we overwrite entries with latest finding, maintain	*/
			/* the boolean flag in the new entry being entered in table.*/
			strm_index_tbl_ptr->dup_addr_log_written = OPC_TRUE;
			}
				
		
		/* Add an entry into the hash table corresponding to the 		*/
		/* interface address											*/
		prg_string_hash_table_item_insert (local_htable_ptr, addr_str, strm_index_tbl_ptr, OPC_NIL);

		/* Now for the subnet level broadcast address.					*/
		/* First check if an entry already exists in the hashtable. If	*/
		/* it does, just add the current stream index to the entry.		*/
		intf_address = inet_rte_v4intf_broadcast_addr_get (subintf_info_ptr);
		inet_address_print (addr_str, intf_address);

		/* Destroy the address now that we no longer need it.			*/
		inet_address_destroy (intf_address);

		/* Look for an existing entry.									*/
		broadcast_addr_index_tbl_ptr = (IpT_Hub_Stream_Index_Table*)
			prg_string_hash_table_item_get (local_htable_ptr, addr_str);
		if (OPC_NIL != broadcast_addr_index_tbl_ptr)
			{
			/* An entry already exists. Just add the current stream		*/
			/* index to it.												*/
			ip_hub_stream_index_table_add (broadcast_addr_index_tbl_ptr, strm_index);
			}
		else
			{
			/* We need to create a new entry. Note that we cannot reuse	*/
			/* because the structure might be modified later.			*/
			broadcast_addr_index_tbl_ptr = ip_hub_stream_index_table_create (strm_index);
			prg_string_hash_table_item_insert (local_htable_ptr, addr_str, broadcast_addr_index_tbl_ptr, OPC_NIL);
			}
		}
	
	FOUT;
	}

static void
ip_hub_duplicate_addresses_log_write (char* addr_str)
	{
	static Boolean 		init_flag = OPC_FALSE;
	static Log_Handle	dup_addr_log_handle;
	
	FIN (ip_hub_duplicate_addresses_log_write (void));
	
	if (init_flag == OPC_FALSE)
		{
		init_flag = OPC_TRUE;
		dup_addr_log_handle = op_prg_log_handle_create (
			OpC_Log_Category_Protocol,
			"IP Switch", "Configuration", 100);
		}

	op_prg_log_entry_write (dup_addr_log_handle,
		"WARNING:\n"
		" This node has detected multiple interfaces\n"
		" with the same IP address (%s).\n"
		"\n"
		" If all those interfaces are active, it can\n"
		" lead to indeterministic routing and/or\n"
		" packet forwarding behavior.\n"	
		"\n"
		"SUGGESTION (s):\n"
		"1. Change the addresses on those interfaces\n"
		"   to be unique (or)\n"
		"2. Set the interface status to be \"Shutdown\"\n"
		"   on all interfaces except one.\n"
		"\n",	
		addr_str);
	
	FOUT;
	}

static void
ip_hub_no_route_log_write (int instrm, InetT_Address dest_addr, InetT_Address next_addr)
	{
	static Boolean 		init_flag = OPC_FALSE;
	static Log_Handle	ip_switch_log_handle;
	char 				dest_addr_str [IPC_ADDR_STR_LEN];
	char 				next_addr_str [IPC_ADDR_STR_LEN];
	
	FIN (ip_hub_destroy_packet_log_write ());

	if (init_flag == OPC_FALSE)
		{
		init_flag = OPC_TRUE;
		ip_switch_log_handle = op_prg_log_handle_create (OpC_Log_Category_Lowlevel,
                                    "IP Switch", "Lowlevel", 100);
		}

	inet_address_print (dest_addr_str, dest_addr);
	inet_address_print (next_addr_str, next_addr);
	
	/* Write the notification log */
   	op_prg_log_entry_write (ip_switch_log_handle,
        "WARNING(S):\n"
        " Packet from input stream (%d) and destined to (%s)\n"
		" with a next hop address of (%s)is destroyed by 	\n"
		" this IP switch.\n"
        "\n"
        "REASON(S)\n"
		" 1. The next hop address does not belong to any\n"
		"    of the ip subnets to which this serial hub\n"
		"    belongs.\n"
        "SUGGESTION(S)\n"
		" Try to find out why the next hop was set to\n"
		" this invalid value. Possible reasons could be\n"
		" Routing protocol misconfiguration, invalid\n"
		" static or default routes\n",
		instrm, dest_addr_str, next_addr_str);

	FOUT;
	}

static void
ip_hub_forwarding_table_print ()
	{
	int  		index, i;
	PrgT_List*	key_list;
	char*		ip_addr_str;
	int			table_size;
	IpT_Hub_Stream_Index_Table* out_strm_tbl_ptr;

	FIN (ip_hub_forwarding_table_print ());
	
	/* Get the list of keys from the hash table		*/
	key_list = prg_string_hash_table_keys_get (local_htable_ptr);
	table_size = prg_list_size (key_list);
	
	printf ("\t\t========== Forwarding Table ========\n\n");
	printf ("Index Next hop IP Address    Output Stream indices\n");

	for (index = 0; index < table_size; index ++)
		{
		ip_addr_str = (char*) prg_list_access (key_list, index);
		out_strm_tbl_ptr = (IpT_Hub_Stream_Index_Table*) 
			prg_string_hash_table_item_get (local_htable_ptr, ip_addr_str);
		
		/* Print the index and the ip address		*/
		printf ("%-5d %-19s    ", index, ip_addr_str);
		/* Now print out the stream indices			*/
		for (i = 0; i < out_strm_tbl_ptr->num_entries; i++)
			{
			printf ("%d ", out_strm_tbl_ptr->stream_index_array[i]);
			}
		printf ("\n");
		}

	/* Free the memory allocated to the key list	*/
	prg_list_free (key_list);
	
	FOUT;
	}

static void
ip_hub_error (const char* msg_string1, const char* msg_string2, const char* msg_string3)
	{
	FIN (ip_hub_error (msg_string1, msg_string2, msg_string3));
	
	op_sim_end ("Error in IP hub:", msg_string1, msg_string2, msg_string3);
	
	FOUT;
	}

static IpT_Hub_Stream_Index_Table* 
ip_hub_stream_index_table_create (int stream_index)
	{
	IpT_Hub_Stream_Index_Table*		new_strm_index_tbl_ptr;
	/** Allocates memory for a new IpT_Hub_Stream_Index_Table structure	**/
	/** containing just the specified element.							**/

	FIN (ip_hub_stream_index_table_create (stream_index));

	new_strm_index_tbl_ptr = (IpT_Hub_Stream_Index_Table*) prg_pmo_alloc (ip_hub_strm_index_table_pmh);
	new_strm_index_tbl_ptr->num_entries = 1;
	new_strm_index_tbl_ptr->avail_size = 2;
	new_strm_index_tbl_ptr->stream_index_array = (short*) prg_cmo_alloc 
		(ip_hub_strm_index_array_cmh, 2 * sizeof (short));
	new_strm_index_tbl_ptr->stream_index_array[0] = (short) stream_index;
	new_strm_index_tbl_ptr->dup_addr_log_written = OPC_FALSE;
	
	FRET (new_strm_index_tbl_ptr);
	}

static void		
ip_hub_stream_index_table_add (IpT_Hub_Stream_Index_Table* strm_index_tbl_ptr, int stream_index)
	{
	short*			new_stream_index_array;

	/** Adds a new element to an existing stream index table.		**/
	
	FIN (ip_hub_stream_index_table_add (strm_index_tbl_ptr, stream_index));

	/* First check if additional memory is avilable. This would		*/
	/* happen if the table currently has an odd number of entries	*/
	if (strm_index_tbl_ptr->avail_size == strm_index_tbl_ptr->num_entries)
		{
		/* We need to create a larger array							*/
		new_stream_index_array = (short*) prg_cmo_alloc 
			(ip_hub_strm_index_array_cmh, (strm_index_tbl_ptr->avail_size + 2) * sizeof (short));
		/* Copy the old entries to the new array					*/
		op_prg_mem_copy (strm_index_tbl_ptr->stream_index_array, new_stream_index_array,
			strm_index_tbl_ptr->num_entries * sizeof (short));
		strm_index_tbl_ptr->avail_size += 2;
		
		/* Free the memory allocated to the old array and replace it*/
		/* with the new one.										*/
		op_prg_mem_free (strm_index_tbl_ptr->stream_index_array);
		strm_index_tbl_ptr->stream_index_array = new_stream_index_array;
		}

	/* Append the new stream index to the end of the array.			*/
	strm_index_tbl_ptr->stream_index_array[strm_index_tbl_ptr->num_entries] = (short) stream_index;
	++(strm_index_tbl_ptr->num_entries);

	FOUT;
	}

static void		
ip_hub_pmh_cmh_init (void)
	{
	static Boolean		initialization_complete = OPC_FALSE;

	/** Function to initialize the Categorized memory object handle	**/
	/** for the stream index array elements in the					**/
	/** IpT_Hub_Stream_Index_Table structure.						**/

	FIN (ip_hub_pmh_cmh_init (void));

	if (OPC_TRUE == initialization_complete)
		{
		FOUT;
		}

	initialization_complete = OPC_TRUE;

	ip_hub_strm_index_array_cmh = prg_cmo_define ("IP hub stream index array");
	ip_hub_strm_index_table_pmh = prg_pmo_define ("IP hub stream index table", 
		sizeof (IpT_Hub_Stream_Index_Table), 50);

	FOUT;
	}

/* The packet is an RSVP packet and there are LSPs in					*/
/* the network so we need to record the route in the pkt				*/
static void
ip_hub_record_route_in_rsvp_packet (Packet* ip_pkptr)
	{
	
	RsvpT_Sender_Descr* 	this_sender_descr_ptr 	= OPC_NIL;
	Packet*					orig_rsvp_pkptr			= OPC_NIL;
	RsvpT_Message_Fields* 	packet_fields_ptr 		= OPC_NIL;
	Objid					hub_obj_id;
	Objid					node_objid;
	static char	            node_name [OMSC_HNAME_MAX_LEN] = "\0";

	/* Function to set the hop info in the sender list					*/
    /* 	being carried with the RSVP Path msg							*/
	FIN ( ip_hub_record_route_in_rsvp_packet (pkptr));

	/* Extract the original rsvp packet and the option   				*/
	if (op_pk_nfd_get (ip_pkptr, "data", &orig_rsvp_pkptr) == OPC_COMPCODE_SUCCESS)
		{
		/* Get the fields of the arrived packet.						*/
		op_pk_nfd_access (orig_rsvp_pkptr, "fields", &packet_fields_ptr);

		/* Check whether this PATH message is being used to setup LSPs	*/
		if (packet_fields_ptr->label_request_obj_ptr != OPC_NIL)
			{
			/* Check if node name is not known yet then get node name	*/
			if (node_name [0] == '\0')
				{
				/* Get the id of the node to find the name of the node		*/
				hub_obj_id = op_id_self ();
				node_objid = op_topo_parent (hub_obj_id);
	
				/* Get this node's name 									*/
				oms_tan_hname_get (node_objid, node_name);
				}
				
			/* Set this hop info in the record route object 			*/
			this_sender_descr_ptr = (RsvpT_Sender_Descr*) op_prg_list_access (packet_fields_ptr->sender_descr_list_ptr, 0);
			rsvp_hop_in_record_route_set (this_sender_descr_ptr, IPC_ADDR_INVALID, node_name);
			}
		/* Set the RSVP packet back into the IP packet					*/
		op_pk_nfd_set (ip_pkptr, "data", orig_rsvp_pkptr);
		}
	
	FOUT;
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
	void serial_hub (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_serial_hub_init (int * init_block_ptr);
	void _op_serial_hub_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_serial_hub_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_serial_hub_alloc (VosT_Obtype, int);
	void _op_serial_hub_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
serial_hub (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (serial_hub ());

		{
		/* Temporary Variables */
		Evhandle		evh;
		int				intrpt_type = OPC_INT_INVALID;
		int				intrpt_code = OPC_INT_INVALID;
		int  			intrpt_strm = OPC_INT_INVALID;
		Packet* 		pkt_ptr;
		/* End of Temporary Variables */


		FSM_ENTER ("serial_hub")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (init_start) enter executives **/
			FSM_STATE_ENTER_UNFORCED (0, "init_start", state0_enter_exec, "serial_hub [init_start enter execs]")
				FSM_PROFILE_SECTION_IN ("serial_hub [init_start enter execs]", state0_enter_exec)
				{
				/* All IP entities should have been properly	*/
				/* initialized by now. Initialize the hub's		*/
				/* forwarding table.		   					*/
				ip_hub_initialize ();
				
				/* Schedule another self interrupt to move to	*/
				/* the packet forwarding state.					*/
				op_intrpt_schedule_self (op_sim_time (), 0);
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (1,"serial_hub")


			/** state (init_start) exit executives **/
			FSM_STATE_EXIT_UNFORCED (0, "init_start", "serial_hub [init_start exit execs]")
				FSM_PROFILE_SECTION_IN ("serial_hub [init_start exit execs]", state0_exit_exec)
				{
				/*	Get interrupt parameters.	*/
				intrpt_type = op_intrpt_type ();
				intrpt_code = op_intrpt_code ();
				}
				FSM_PROFILE_SECTION_OUT (state0_exit_exec)


			/** state (init_start) transition processing **/
			FSM_TRANSIT_FORCE (2, state2_enter_exec, ;, "default", "", "init_start", "pkt_fwd", "tr_28", "serial_hub [init_start -> pkt_fwd : default / ]")
				/*---------------------------------------------------------*/



			/** state (init_wait) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "init_wait", state1_enter_exec, "serial_hub [init_wait enter execs]")
				FSM_PROFILE_SECTION_IN ("serial_hub [init_wait enter execs]", state1_enter_exec)
				{
				/* The initialization of this process model relies on	*/
				/* the completion of initialization of IP in all the	*/
				/* connected nodes.										*/
				if (ip_init_intrpt_count < IP_INIT_INTRPT_COUNT)
					{	
					/* Schedule a self-interrupt to allow lower layers	*/
					/* to be configured.								*/
					evh = op_intrpt_schedule_self (0.0, IP_INIT_WAIT);
					
					/* Generate error if the IP layer synchronization event	*/
					/* event not be scheduled.								*/
					if (op_ev_valid (evh) == OPC_FALSE)
						ip_hub_error ("Unable to schedule self interrupt to wait for IP initialization.", OPC_NIL, OPC_NIL);
				
					/* Increment the count of initialization interrupts	*/
					/* observed.										*/
					ip_init_intrpt_count++;
					}
				else
					{
					/* Schedule an interrupt to move on to performing	*/
					/* its own initialization.							*/
					evh = op_intrpt_schedule_self (op_sim_time (), IP_HUB_INIT_START);
				
					/* Generate error if the self-initialization event	*/
					/* event not be scheduled.							*/
					if (op_ev_valid (evh) == OPC_FALSE)
						ip_hub_error ("Unable to schedule self interrupt to initialize itself.", OPC_NIL, OPC_NIL);
					}
				}
				FSM_PROFILE_SECTION_OUT (state1_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"serial_hub")


			/** state (init_wait) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "init_wait", "serial_hub [init_wait exit execs]")
				FSM_PROFILE_SECTION_IN ("serial_hub [init_wait exit execs]", state1_exit_exec)
				{
				/*	Get interrupt parameters.	*/
				intrpt_type = op_intrpt_type ();
				intrpt_code = op_intrpt_code ();
				}
				FSM_PROFILE_SECTION_OUT (state1_exit_exec)


			/** state (init_wait) transition processing **/
			FSM_PROFILE_SECTION_IN ("serial_hub [init_wait trans conditions]", state1_trans_conds)
			FSM_INIT_COND (IP_INIT_COMPLETE)
			FSM_TEST_COND (INIT_WAIT)
			FSM_TEST_LOGIC ("init_wait")
			FSM_PROFILE_SECTION_OUT (state1_trans_conds)

			FSM_TRANSIT_SWITCH
				{
				FSM_CASE_TRANSIT (0, 0, state0_enter_exec, ;, "IP_INIT_COMPLETE", "", "init_wait", "init_start", "tr_113", "serial_hub [init_wait -> init_start : IP_INIT_COMPLETE / ]")
				FSM_CASE_TRANSIT (1, 1, state1_enter_exec, ;, "INIT_WAIT", "", "init_wait", "init_wait", "tr_115", "serial_hub [init_wait -> init_wait : INIT_WAIT / ]")
				}
				/*---------------------------------------------------------*/



			/** state (pkt_fwd) enter executives **/
			FSM_STATE_ENTER_UNFORCED (2, "pkt_fwd", state2_enter_exec, "serial_hub [pkt_fwd enter execs]")

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (5,"serial_hub")


			/** state (pkt_fwd) exit executives **/
			FSM_STATE_EXIT_UNFORCED (2, "pkt_fwd", "serial_hub [pkt_fwd exit execs]")
				FSM_PROFILE_SECTION_IN ("serial_hub [pkt_fwd exit execs]", state2_exit_exec)
				{
				/*	Get interrupt parameters.	*/
				intrpt_type = op_intrpt_type ();
				
				if (intrpt_type == OPC_INTRPT_STRM)
					{
					/* Extract the packet from the input stream.	*/
					intrpt_strm = op_intrpt_strm ();
					pkt_ptr = op_pk_get (intrpt_strm);
					
					/* Forward this incoming packet.	*/
					ip_hub_forward (intrpt_strm, pkt_ptr);
					}
				else
					{
					ip_hub_error ("Invalid interrupt received. Only stream interrupts expected.", OPC_NIL, OPC_NIL);
					}
				}
				FSM_PROFILE_SECTION_OUT (state2_exit_exec)


			/** state (pkt_fwd) transition processing **/
			FSM_TRANSIT_FORCE (2, state2_enter_exec, ;, "default", "", "pkt_fwd", "pkt_fwd", "tr_15", "serial_hub [pkt_fwd -> pkt_fwd : default / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (1,"serial_hub")
		}
	}




void
_op_serial_hub_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
#if defined (OPD_ALLOW_ODB)
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = __LINE__+1;
#endif

	FIN_MT (_op_serial_hub_diag ())

	if (1)
		{

		/* Diagnostic Block */

		BINIT
		{
		/** Print out the forwarding table **/
		ip_hub_forwarding_table_print ();
		}

		/* End of Diagnostic Block */

		}

	FOUT
#endif /* OPD_ALLOW_ODB */
	}




void
_op_serial_hub_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_serial_hub_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_serial_hub_svar function. */
#undef ip_init_intrpt_count
#undef local_htable_ptr

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_serial_hub_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_serial_hub_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (serial_hub)",
		sizeof (serial_hub_state));
	*init_block_ptr = 2;

	FRET (obtype)
	}

VosT_Address
_op_serial_hub_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	serial_hub_state * ptr;
	FIN_MT (_op_serial_hub_alloc (obtype))

	ptr = (serial_hub_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "serial_hub [init_wait enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_serial_hub_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	serial_hub_state		*prs_ptr;

	FIN_MT (_op_serial_hub_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (serial_hub_state *)gen_ptr;

	if (strcmp ("ip_init_intrpt_count" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->ip_init_intrpt_count);
		FOUT
		}
	if (strcmp ("local_htable_ptr" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->local_htable_ptr);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

