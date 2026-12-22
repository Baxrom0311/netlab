/* PROVENANCE: this file is the reference's own, taken VERBATIM and unmodified.
 *   source: OPNET Modeler 14.5 standard model library, ip/ip_vpn_conf_log_support.ex.c
 *   size:   11136 bytes, dated 2008-01-21
 *   taken:  2026-12-23
 * Everything below this header is the reference's; nothing in it is our work. Use of the
 * reference's source is permitted for this project (sim/CONTRACT.md), on the condition that
 * its provenance is marked, which is what this header is for.
 *
 * The VPN configuration object's simulation-log entries. Needed by ip/ip_vpn_config.pr.m.
 */
/* ip_vpn_conf_log_support.ex.c */
/* Notification logging for IP VPN Configuration */

/****************************************/
/*      Copyright (c) 1987-2008		*/
/*            by MIL 3, Inc.           	*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/


/***** Includes *****/
#include <opnet.h>
#include "oms_tan.h"
#include "ip_vpn_conf_log_support.h"

/***** Log Handles *****/
Log_Handle	ip_vpn_conf_log_handle;
Log_Handle	ip_vpn_tunneling_log_handle;

/***** Macros *****/
#define		OMSC_IP_VPN_LOG_LIMIT	"IP VPN Configuration Log Message Limit"

/***** Procedures *****/
void
ip_vpn_conf_notif_log_init (void)
    {
    int				ip_vpn_conf_log_limit    = 64;
    static Boolean	ip_vpn_conf_log_initialized = OPC_FALSE;

    /**	Initializes handles used for simulation notification	**/
    /**	logging.  Creates a log handle for each distinct tuple	**/
    /**	(i.e., <Category, Class, Subclass>) -- these handles	**/
    FIN (ip_vpn_conf_notif_log_init ());

    /*	Create log handles if not already created.				*/
    if (ip_vpn_conf_log_initialized == OPC_FALSE)
		{
		/* Set flag to prevent re-initialization.				*/
		ip_vpn_conf_log_initialized = OPC_TRUE;

		/* If specified, obtain the values set for the maximum	*/
		/* number of log entries on a per "category" basis.		*/
		if (op_ima_sim_attr_exists (OMSC_IP_VPN_LOG_LIMIT))
		    op_ima_sim_attr_get (OPC_IMA_INTEGER, OMSC_IP_VPN_LOG_LIMIT, &ip_vpn_conf_log_limit);
	
		/* Configuration related notification handles.			*/
		ip_vpn_conf_log_handle = op_prg_log_handle_create (OpC_Log_Category_Configuration, 
	    							"IP VPN", "Configuration", ip_vpn_conf_log_limit);

		}

    FOUT;
    }

void
ip_vpn_conf_not_connected_log_write (Objid node_objid, const char* node_name)
	{
	/** This function writes a log indicating	**/
	/** that the node is not connected to any   **/
	/** other node, the ip interface table is   **/
	/** empty.                                  **/
	FIN (ip_vpn_conf_not_connected_log_write (node_objid, node_name));

	/* Write the notification log */
	op_prg_log_entry_write (ip_vpn_conf_log_handle,
		"ERROR(S):\n"
		" The following VPN Configuration is invalid\n"
		" Node Name : %s\n"
		" Node Objid: %d\n"
		"\n"
		"REASON(S):\n"
		" 1. There is no ip interface table on this\n"
		"    Node. The node is not connected to any\n"
		"    other node.\n"
		"\n"
		"SUGGESTION(S):\n"
		" 1. Ensure that the node is connected to the\n"
		"    network and is an IP router.\n"
		"\n"
		"NOTE(S)\n"
		" 1. This VPN entry is BEING IGNORED\n"
		"\n",
		node_name,
		node_objid);

	FOUT;
	}

void
ip_vpn_conf_src_dest_ip_invalid_log_write (const char* src_name, InetT_Address src_ip,
	const char* dest_name, InetT_Address dest_ip)
	{
	char			src_addr  [IPC_ADDR_STR_LEN];
	char			dest_addr [IPC_ADDR_STR_LEN];
	/** This function issues a log message	**/
	/** indicating that the source or dest  **/
	/** IP address are invalid.             **/
	FIN (ip_vpn_conf_src_dest_ip_invalid_log_write (src_name, src_ip, dest_name, dest_ip));

	/* Write the notification log */
	inet_address_print (src_addr,  src_ip);
	inet_address_print (dest_addr, dest_ip);

	op_prg_log_entry_write (ip_vpn_conf_log_handle,
		"Warnings:\n"
		" Invalid IP address for source or destination node\n"
		" Source Node Name : %s\n"
		" Source IP Address: %s\n"
		" Dest Node Name   : %s\n"
		" Dest IP Address  : %s\n"
		"\n"
		"SUGGESTION(S)\n"
		" Make sure that source node and destination node\n"
		" are IP routers and have valid IP addresses.\n"
		"\n"
		"NOTE(S)\n"
		" 1. This VPN entry is BEING IGNORED\n"
		"\n",
		src_name,
		src_addr,
		dest_name,
		dest_addr);

	FOUT;
	}

void
ip_vpn_conf_no_client_log_write ()
	{
	/** This function issues a log message	**/
	/** indicating that the client list is  **/
	/** empty.                              **/ 
	FIN (ip_vpn_conf_no_client_log_write ());

	/* Write the notification log */
	op_prg_log_entry_write (ip_vpn_conf_log_handle,
		"WARNING(S):\n"
		" The VPN entry is invalid.\n"
		"\n"
		"REASON(S)\n"
		" The client list is empty.\n"
		"\n"
		"SUGGESTION(S)\n"
		" Make sure the client list is not empty\n"
		"\n"
		"NOTE(S)\n"
		" This VPN entry is BEING IGNORED\n"
		);

	FOUT;
	}

void
ip_vpn_conf_client_instream_invalid_log_write (const char* src_name, const char* client_name, int id)
	{

	/** This function issues a log message	**/
	/** indicating the instream connected   **/
	/** the client node and the tunnel src  **/
	/** is invalid.                         **/
	FIN (ip_vpn_conf_client_instream_invalid_log_write (src_name, client_name, id));


	/* Write the notification log */
	op_prg_log_entry_write (ip_vpn_conf_log_handle,
		"WARNING(S):\n"
		" The instream number (%d) connected to the IP module\n"
		" from client node (%s) to tunnel source\n"
		" node (%s) is invalid\n"
		"\n"
		"REASON(S):\n"
		" 1. The client is not connected to the tunnel source. \n"
		" 2. The client is connected to the tunnel source with \n"
		"    a bad link. \n"
		"\n"
		"SUGGESTION(S)\n"
		" 1. Ensure that the client and tunnel source are\n"
		"    connected with proper links. Use \"Verify Links\"\n"
		"	 action button to check all links.\n"
		"\n",
		id, client_name, src_name);

	FOUT;
	}

void
ip_vpn_conf_multiple_link_log_write (Objid client_objid, Objid source_objid, int num_link)
	{
	char			src_name    [OMSC_OBJNAME_MAX_LEN];
	char			client_name [OMSC_OBJNAME_MAX_LEN];

	/** This function issues a log message	**/
	/** indicating that there are multiple  **/
	/** links between client node and tunnel**/
	/** souce node.                         **/
	FIN (ip_vpn_conf_multiple_link_log_write (client, source, num_link));

	/* Get the node names of source and destination from objid */
	op_ima_obj_attr_get (client_objid, "name", client_name);
	op_ima_obj_attr_get (source_objid, "name", src_name);

	/* Write the notification log */
	op_prg_log_entry_write (ip_vpn_conf_log_handle,
		"WARNING(S):\n"
		" VPN tunnel will not be set up from source (%s) for \n"
		" client (%s). \n"		
		"\n"
		"REASON(S):\n"
		" Client node (%s) and tunnel source node (%s) \n"
		" are connected by %d links. Please ensure that \n"
		" they are connected by a unique link.\n"	
		"\n"
		"SUGGESTION(S):\n"
		" Ensure that there is only one duplex link between \n"
		" tunnel source and client node.\n"
		"\n",
		src_name,
		client_name, 
		client_name,
		src_name,
		num_link);

	FOUT;
	}


/* Tunneling log support */
void
ip_vpn_tunneling_log_init (void)
    {
    int				ip_vpn_tunneling_log_limit    = 64;
    static Boolean	ip_vpn_tunneling_log_initialized = OPC_FALSE;

    /**	Initializes handles used for simulation notification	**/
    /**	logging.  Creates a log handle for each distinct tuple	**/
    /**	(i.e., <Category, Class, Subclass>) -- these handles	**/
    FIN (ip_vpn_tunneling_log_init ());

    /*	Create log handles if not already created.				*/
    if (ip_vpn_tunneling_log_initialized == OPC_FALSE)
		{
		/* Set flag to prevent re-initialization.				*/
		ip_vpn_tunneling_log_initialized = OPC_TRUE;

		/* If specified, obtain the values set for the maximum	*/
		/* number of log entries on a per "category" basis.		*/
		if (op_ima_sim_attr_exists (OMSC_IP_VPN_LOG_LIMIT))
		    op_ima_sim_attr_get (OPC_IMA_INTEGER, OMSC_IP_VPN_LOG_LIMIT, &ip_vpn_tunneling_log_limit);
	
		/* Configuration related notification handles.			*/
		ip_vpn_tunneling_log_handle = op_prg_log_handle_create (OpC_Log_Category_Lowlevel, 
	    							"IP VPN", "Performance", ip_vpn_tunneling_log_limit);

		}

    FOUT;
    }


void
ip_vpn_dup_client_warning_log_write (void* PRG_ARG_UNUSED(temp_ptr))
	{
	/** Warning message print for duplicate client definition **/
	/** in VPN tunnel description. The later definition will  **/
	/** replace the previous ones                             **/
	FIN (ip_vpn_warn_dup_client (temp_ptr));

	FOUT;
	}

void
ip_vpn_datagram_field_error_log_write()
	{
	/** The tunneled datagram should have the tunnel_ptr **/
	/** and the net_addr_tunneled field set in the data- **/
	/** gram fields. This error occurs if the data gram  **/
	/** has reached its tunnel end but the above fields  **/
	/** is not set properly.                             **/
	FIN (ip_vpn_datagram_field_error_log_write ());
	
	FOUT;
	}

void 	
ip_vpn_packet_segment_log_write (const char* source_name, const char* dest_name)
	{
	static Boolean			warning_written = OPC_FALSE;

	/** The packet from a tunnel has been sagmented      **/
	/** Further processing of the packet is meaninglesss **/
	/** due to the restriction that NAPT can only handle **/
	/** unsagmented ip packet.                           **/
	FIN (ip_vpn_packet_segment_log_write (source_name, dest_name));
	if (warning_written == OPC_FALSE)
		{  

		/* Write the notification log */
		op_prg_log_entry_write (ip_vpn_tunneling_log_handle,
			"WARNING(S):\n"
			" IP packet coming from tunnel has been segmented\n"
			" during the course to reach this tunnel end.\n"
			" Tunnel Source is      : (%s)\n"
			" Tunnel destination is : (%s)\n"
			"\n"
			"REASON(S):\n"
			" The MTU of links along the tunnel path is smaller\n"
			" than the packet size of the tunneled packets.\n"
			"\n"
			"SUGGESTION(S):\n"
			" Make sure that the MTU of the traffic source is not\n"
			" larger than the smallest MTU along the path. Please\n"
			" note that the outer IP header requires an additional\n"
			" 20 bytes.\n"	

			"\n"
			"NOTE:\n"
			" The L2TP VPN models are not currently equipped to	\n"
			" handle fragmented IP datagrams. You will see loss \n"
			" of data in the network.\n"	
			"\n"
			" This message will not be written again.\n"
			"\n",
			source_name,
			dest_name
			);
	
		warning_written = OPC_TRUE;
		}
	FOUT;

	}

void
ip_vpn_conf_exceeding_max_num_tunnel_log_write (const char* source_name, const char* dest_name,int max_num_tunnel)
	{
    /** Write a log message warning that maximum number of tunnel supported on single **/
    /** node has been reached.                                                        **/
    FIN (ip_vpn_exceeding_max_num_tunnel_log_write (src_name, dest_name,max_num_tunnel));
    /* Write the notification log */
    op_prg_log_entry_write (ip_vpn_tunneling_log_handle,
			"WARNING(S):\n"
			" Maximum number of supported tunnels (%d) on a single \n"
            " node has been exceeded. No statistics will be available\n"
			" for the tunnel configured. The configured tunnel is:\n"
			" Tunnel Source is      : (%s)\n"
			" Tunnel destination is : (%s)\n"
			"\n"
			"REASON(S):\n"
			" The maximum number of tunnels supported on a single\n"
			" node is hard coded to be (%d).\n"
			"\n"
			"SUGGESTION(S):\n"
			" 1. Configure less than (%d) tunnels per node.\n"
			" 2. Modify the source code of ip_vpn process model\n"
            "    to increase maximum number of tunnels supported.\n"
			"\n",
			max_num_tunnel,
		    source_name,
	    	dest_name,
		    max_num_tunnel,
            max_num_tunnel
			);
    FOUT;
    } 

