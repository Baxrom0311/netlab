/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/mpls/mpls_notif_log_support.ex.c (17813 bytes, 583 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/** mpls_notif_log_support.ex.c					**/
/**	MPLS support package for simulation 		**/
/**	notification logging.						**/

/****************************************/
/*      Copyright (c) 1987-2008		*/
/*      by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/


/** Include directives.					**/
#include <opnet.h>
#include <mpls_support.h>
#include <mpls_ldp_support.h>
#include <oms_log_support.h>	

/** Macro definitions.			**/
#define		MPLSC_CONF_LOG_LIMIT		"MPLS Configuration Log Message Limit"
#define		MPLSC_LDP_LOG_LIMIT			"MPLS LDP Log Message Limit"

/* Global variables */

/* Simulation notification log handle.			*/
Log_Handle	mpls_conf_log_handle;

/* Protocol error notification log handles.		*/
Log_Handle	mpls_signaling_protocol_log_handle;


/** Externally Callable Procedures.	**/
MPLS_EXPORT void
mpls_notification_log_init (void)
    {
    int				mpls_conf_log_limit    = 64;
    int				mpls_ldp_log_limit   = 128;
    static Boolean	mpls_notif_log_initialized = OPC_FALSE;

    /**	Initializes handles used for simulation notification	**/
    /**	logging.  Creates a log handle for each distinct tuple	**/
    /**	(i.e., <Category, Class, Subclass>) -- these handles	**/
    /**	are later used by the mpls models to log messages.		**/
    FIN (mpls_notification_log_init ());

    /*	Create log handles if not already created.				*/
    if (mpls_notif_log_initialized == OPC_FALSE)
		{
		/* Set flag to prevent re-initialization.				*/
		mpls_notif_log_initialized = OPC_TRUE;

		/* If specified, obtain the values set for the maximum	*/
		/* number of log entries on a per "category" basis.		*/
		if (op_ima_sim_attr_exists (MPLSC_CONF_LOG_LIMIT))
		    op_ima_sim_attr_get (OPC_IMA_INTEGER, MPLSC_CONF_LOG_LIMIT, &mpls_conf_log_limit);
	
		if (op_ima_sim_attr_exists (MPLSC_LDP_LOG_LIMIT))
		    op_ima_sim_attr_get (OPC_IMA_INTEGER, MPLSC_LDP_LOG_LIMIT, &mpls_ldp_log_limit);
   	
		/* Configuration related notification handles.			*/
		mpls_conf_log_handle = op_prg_log_handle_create (OpC_Log_Category_Configuration, 
	    							"MPLS", "Configuration", mpls_conf_log_limit);
		
		/* LDP log handles*/
		mpls_signaling_protocol_log_handle = op_prg_log_handle_create (OpC_Log_Category_Protocol, 
	    							"MPLS", "LSP Signaling", mpls_ldp_log_limit);   
		}

    FOUT;
    }

MPLS_EXPORT void
mpls_invalid_binding_object_log_write (char* object_name, MplsT_Object_Type object_type)
	{
	char	object_type_str [10];
  	char	action_str [512];
  	char	err_warn_str [64];
	
	/** This log message is written when either LSP name, FEC name or **/
	/** trunk name are improperly specified in the TE Specifications  **/
	/** compound attribute, and binding between fec, trunk and lsp 	  **/
	/** cannot be created.											  **/
	FIN (mpls_invalid_binding_object_log_write (const char* object_name, int object_type))

	switch (object_type)
		{
		case MplsC_FEC:
			{
			strcpy (object_type_str, "FEC");
			strcpy (err_warn_str, "ERROR(S):");
			strcpy (action_str, " FEC-to-Trunk-to-LSP bindings using this object  		\n"
								" will be ignored.										\n");
			break;
			}
		
		case MplsC_Trunk:
			{
			strcpy(object_type_str, "Trunk");
			strcpy (err_warn_str, "WARNING:");
			strcpy (action_str, " A dummy trunk will be installed that will transmit	\n"
			   					" all the traffic with default trunk configurations.	\n");
			break;
			}
			
		case MplsC_LSP:
			{
			strcpy(object_type_str, "LSP");
			strcpy (err_warn_str, "ERROR(S):");
			strcpy (action_str, " FEC-to-Trunk-to-LSP bindings using this object  		\n"
								" will be ignored.										\n");
			break;
			}	
		}
		
	op_prg_log_entry_write (mpls_conf_log_handle,
		"%s\n"
		" Could not locate specification for %s: [%s] in \n"
		" the network.\n"
		"\n"
		"ACTION(S):\n"
		"%s\n"
		"SUGGESTION(S):\n"
		" 1.Make sure that specification for [%s] exists in   	\n"
		"   the network and it's name is properly specified in	\n"
		"   MPLS Parameters->Traffic Mapping Configuration		\n"
		"   attribute.											\n"
		" 2.If TE mappings are not required for the LSP then 	\n"
		" 	remove TE mappings for [%s] from the node.			\n"
		"\n",
		err_warn_str, object_type_str, object_name, action_str, object_name, object_name);

	FOUT;
	}


MPLS_EXPORT void
mpls_lsp_setup_failed (char* node_name, char* lsp_name, double next_attempt_t, int num_attempts_left)
	{
	char	msg [256];
	
	FIN (mpls_lsp_setup_failed (node_name, lsp_name, next attempt_t, num_attempts_left));
	
	if (num_attempts_left > 0)
		{
		sprintf (msg, "Next attempt at time: %f", next_attempt_t);
		}
	else
		strcpy(msg, "This was the last attempt.");
	
	op_prg_log_entry_write (mpls_signaling_protocol_log_handle,
		"ERROR(S):\n"
		" LSP [%s] started from ingress LER [%s] failed	at 			\n"
		" this time.												\n"
		"\n"
		"ACTION(S):\n"
		" LER [%s] will attempt to re-establish this LSP after		\n"
		" retry timer set for this LSP expires. This will be 		\n"
		" attempted until the maximum number of retries set 		\n"
		" for this LSP has been reached.							\n"
		"\n"	
		" Number of retries left: %d								\n"	
		" %s														\n"		
		"\n"	
		"SUGGESTION(S):												\n"
		" LSP establishment failed because no route to egress LER	\n"
		" was found from ingress LER. Read additional log messages 	\n"
		" to see the specific reasons for the failure in LSP	   	\n"
		" establishment.\n"												
		"\n",
		lsp_name, node_name, node_name, (num_attempts_left), msg);
	
	FOUT;
	}

MPLS_EXPORT void
mpls_no_route_found (char* node_name, char* dest_name, char* lsp_name)
	{
	FIN (mpls_no_route_found (node_name, dest_name, lsp_name));
	
	op_prg_log_entry_write (mpls_signaling_protocol_log_handle,
		"ERROR(S):\n"
		" Could not find a route from [%s] to [%s]\n"
		" while trying to establish LSP [%s]	  \n"
		"\n"
		"ACTION(S):\n"
		" Ingress LER for LSP [High] will attempt to re-establish\n"
		" this LSP after retry timer expires. \n"
		"\n"	
		" This will be attempted until the maximum number of retries\n"
		" set for this LSP has been reached.\n"
		" \n"
		"POSSIBLE REASON(S):\n"
		" 1. The destination is unreachable due to network element failures. \n"
		" 2. Insufficient resources on the outgoing link (CSPF only). 	\n"
		" 3. CSPF was selected for routing but OSPF/ISIS was not 		\n"
		"    enabled as a routing protocol on this router.				\n"
		" 4. Loopback interfaces on the nodes along the LSP path 		\n"
		"	 are not configured with either OSPF or IS-IS. 				\n"
		"\n",
		node_name, dest_name, lsp_name);
	
	FOUT;
	}

MPLS_EXPORT void
mpls_discovery_not_configured (void)	
	{
	static Boolean message_printed = OPC_FALSE;
	FIN (mpls_discovery_not_configured (void));
	
	/* Print this message only once */
	if (message_printed == OPC_FALSE)
		{
		message_printed = OPC_TRUE;
		
		op_prg_log_entry_write (mpls_conf_log_handle,
				"ERROR(S):\n"
				" LSPs are configured for this network,\n"	
				" yet LDP Discovery is not configured to start.\n"
				"\n"
				"ACTION(S):\n"
				" LSPs will not be established in the network\n"					
				"\n"	
				"SUGGESTION(S):\n"
				" Please make sure Simulation Attribute 'LDP Start Time' is\n"
				" set to a valid time and is not set to 'Do Not Start.'\n"  											
				"\n");
		}
	
	FOUT;	
	}

MPLS_EXPORT void
mpls_remote_next_hop_not_supported_log_write (IpT_Address remote_next_hop_addr)
	{
	static Boolean message_printed = OPC_FALSE;
	char		   addr_str [IPC_ADDR_STR_LEN];
	/** This log message notifies the user that we **/
	/** do not currently support LDP sessions to   **/
	/** remote next hops. For this reason, all     **/
	/** label requests for remote next hops will   **/
	/** be blocked before being sent. 			   **/	
	FIN (mpls_remote_next_hop_not_supported_log_write ()); 
	
	/* Print this message only once */
	if (message_printed == OPC_FALSE)
		{
		message_printed = OPC_TRUE;
		
		ip_address_print (addr_str, remote_next_hop_addr); 
		op_prg_log_entry_write (mpls_signaling_protocol_log_handle, 
			"WARNING:\n"
			" Label requests to next hop [%s] are not \n"
			" being sent from this node. 			  \n"
			"\n"
			"REASON(S):\n"
			"Adjacencies to remote next hops are not \n"
		 	"supported in the current LDP implementation \n"
			"\n"	
			"SUGGESTION(S):\n"
			"\n", 
			addr_str); 
		}
	
	FOUT; 
	}

MPLS_EXPORT void
mpls_per_iface_label_space_not_supported_log_write ()
	{
	static Boolean message_printed = OPC_FALSE;
	/** This log message notifies the user that we   **/
	/** do not currently support per interface label **/
	/** space in LDP 								 **/
	FIN (mpls_per_iface_label_space_not_supported_log_write ()); 
	
	/* Print this message only once */
	if (message_printed == OPC_FALSE)
		{
		message_printed = OPC_TRUE;
		op_prg_log_entry_write (mpls_signaling_protocol_log_handle, 
			"WARNING:\n"
			" FEC generation based on changes in the \n"
			" IP Forwarding Table is disabled. 		 \n"	
			"\n"
			"REASON(S):\n"
			" Per interface label space allocation \n"
			" is not supported in the current      \n"
			" implementation of LDP. 			   \n"	
			"\n"	
			"SUGGESTION(S):\n"
			" Configure global label space allocation. \n"
			" This message will not be repeated. \n"	
			"\n");
		}
	
	FOUT; 
	}



MPLS_EXPORT void
mpls_invalid_label_space_log_write ()
	{
   
	/** This log message is written when label_space_handle is invalid	**/
	/** and node does not know where to route an MPLS Packet.			**/
	/** This may happen if the LSP Path details table have wrong 		**/
	/** entries in it and the node which logs this message did not build**/
	/** ILM table for the LSP											**/
	FIN (mpls_invalid_label_space_log_write ())

	op_prg_log_entry_write (mpls_conf_log_handle,
		"ERROR(S):\n"
		" Could not locate next hop information in MPLS  	\n"
		" table. Labeled packets have been received at a 	\n"
		" node that could not find a forwarding entry in  	\n"
		" the MPLS Forwarding Table for the incoming label.	\n"
		"\n"
		"REASON(S):\n"
		" 1. LSP Path details have not been configured  	\n"
		" correctly											\n"
		"\n"	
		" 2. Information about an LSP failure has not been 	\n"
		" propagated to the upstream node, which is still 	\n"
		" using the LSP for data transfer. 					\n"
		"\n"
		" 3. This node that logs the error is egress of a	\n"
		" bypass tunnel and the node is using interface 	\n"
		" specific label space allocation.					\n"
		"\n"
		"SUGGESTION(S):\n"
		" 1. Make sure that LSP Path Details are properly 	\n"
		" configured. Update the LSP Path Details by 		\n"
		" selecting Protocols->MPLS->Update LSP Details from\n"
		" the protocols menu.								\n"
		" \n"
		" 2. If this node is egress of a bypass tunnel, then\n"
		" make sure that the node is using Global Label 	\n"
		" Space Allocation (GLA).							\n"
		" \n"
		);

	FOUT;
	}

MPLS_EXPORT void
mpls_bypass_tunnel_not_eligible (char* tunnel_name, char* name, MplsT_Bypass_Tunnel_Err_Code code)
	{
	
	FIN (mpls_bypass_tunnel_not_eligible (char* tunnel_name, char* name, MplsT_Bypass_Tunnel_Err_Code code));
	
	if (code == MplsC_Not_Enough_BW)
		{
		mpls_bypass_tunnel_bw_not_sufficient (tunnel_name, name);
		}
	else if (code == MplsC_Egress_Not_GLA)
		{
		mpls_bypass_tunnel_egress_does_not_use_gla (tunnel_name, name);
		}
	else if (code == MplsC_Bypass_Does_Not_Exist)
		{
		mpls_bypass_tunnel_does_not_exist (tunnel_name, name);
		}
	else
		{
		mpls_bypass_tunnel_hop_not_eligible (tunnel_name, name, code);
		}
			
	FOUT;
	}

MPLS_EXPORT void
mpls_bypass_tunnel_does_not_exist (char* tunnel_name, char* node_name)
	{
	
	FIN (mpls_bypass_tunnel_does_not_exist (char* tunnel_name, char* node_name));
	
	op_prg_log_entry_write (mpls_conf_log_handle,
		"WARNING:\n"
		" Bypass Tunnel [%s], configured on node [%s]\n"
		" does not exist in the network. This Bypass \n"
		" Tunnel configuration will be ignored.		 \n"
		"\n"
		"SUGGESTION(S):\n"
		" Please make sure that the configured bypass \n"
		" tunnel [%s], exist in the network.				  \n"
		"\n",
		tunnel_name, node_name, tunnel_name);
	
	FOUT;
	}

MPLS_EXPORT void
mpls_bypass_tunnel_bw_not_sufficient (char* tunnel_name, char* lsp_name)
	{
	
	FIN (mpls_bypass_tunnel_bw_not_sufficient (char* tunnel_name, char* lsp_name));
	
	op_prg_log_entry_write (mpls_conf_log_handle,
		"WARNING:\n"
		" LSP [%s] cannot be protected \n"
		" by Bypass Tunnel [%s]\n"
		"\n"
		"REASON(S):\n"
		" LSP [%s] has more	\n"
		" bandwidth requirement then what				\n"
		" Bypass Tunnel [%s] can offer.	\n"
		"\n"	
		"SUGGESTION(S):\n"
		" Configure bypass tunnel with equal or more	\n"
		" bandwidth constraints then the LSP that this	\n"
		" bypass is trying to protect					\n"
		"\n",
		lsp_name, tunnel_name, lsp_name, tunnel_name);
	
	FOUT;
	}

MPLS_EXPORT void
mpls_bypass_tunnel_hop_not_eligible (char* tunnel_name, char* lsp_name, MplsT_Bypass_Tunnel_Err_Code code)
	{
	char	msg1 [128];
	char	msg2 [256];
	
	FIN (mpls_bypass_tunnel_hop_not_eligible (char* tunnel_name, char* lsp_name, int code));
	
	if (code == MplsC_Not_Nhop_Nnhop)
		{
		sprintf (msg1, "%s", "NHOP or NNHOP");
		sprintf (msg2, "%s", " ");
		}
	else
		{
		sprintf (msg1, "%s", "NNHOP");
		sprintf (msg2, "%s", "Whereas, LSP is configured to have 'Node Protection Desired'");
		}
				
	op_prg_log_entry_write (mpls_conf_log_handle,
		"WARNING:\n"
		" LSP [%s] cannot be protected \n"
		" by Bypass Tunnel [%s]\n"
		"\n"
		"REASON(S):\n"
		" The end of the Bypass Tunnel [%s], \n"
		" i.e. Merge Node is not a %s for the primary \n"
		" LSP [%s].\n"
		" %s\n"
		"\n"	
		"SUGGESTION(S):\n"
		" Configure bypass tunnel whose end node is %s \n"
		" for this primary LSP that the bypass is trying\n"
		" to protect.											\n"
		"\n",
		lsp_name, tunnel_name, tunnel_name, msg1, lsp_name, msg2, msg1);
	
	FOUT;
	}

MPLS_EXPORT void
mpls_bypass_tunnel_egress_does_not_use_gla (char* tunnel_name, char* lsp_name)
	{
	
	FIN (mpls_bypass_tunnel_egress_does_not_use_gla (char* tunnel_name, char* lsp_name));
	
	op_prg_log_entry_write (mpls_conf_log_handle,
		"WARNING:\n"
		" LSP [%s] cannot be protected \n"
		" by Bypass Tunnel [%s]			\n"
		"\n"
		"REASON(S):\n"
		" The egress node of Bypass Tunnel [%s] 			\n"
		" does not use Global Label Space Allocation (GLA).	\n"
		"\n"	
		"SUGGESTION(S):\n"
		" Configure Egress Node of bypass tunnel [%s]		\n"
		" to use Global Label Space Allocation, by setting 	\n"
		" the attribute called 'Label Space Allocation'		\n"
		" to 'Global' in node's MPLS Parameters. This is	\n"
		" a requirement for Egress node of a Bypass Tunnel.	\n"
		"\n",
		lsp_name, tunnel_name, tunnel_name, tunnel_name);
	
	FOUT;
	}

MPLS_EXPORT void
mpls_notify_fast_reroute_with_ldp (void)
	{
	static Boolean message_printed = OPC_FALSE;
	
	FIN (mpls_notify_fast_reroute_with_ldp (void));
	
	/* Print this message only once */
	if (message_printed == OPC_FALSE)
		{
		message_printed = OPC_TRUE;
		
		op_prg_log_entry_write (mpls_conf_log_handle,
			"WARNING:\n"
			" Fast Reroute will not be used to protect any LSP  \n"
			" in this network. Bypass Tunnels will not be setup.\n"
			"\n"
			"REASON(S):\n"
			" Fast Reroute Status is enabled on some nodes,	\n"	
			" and this simulation is configured to use CR-LDP as\n"
			" LSP signaling protocol. Whereas, Fast Reroute can	\n"
			" only be used with RSVP as LSP Signaling protocol.	\n"
			"\n"	
			"SUGGESTION(S):\n"
			" Either do not configure Fast reroute in the		\n"
			" network when using CR-LDP or use RSVP as LSP		\n"
			" signaling protocol is you need to use Fast Reroute\n"
			" to protect LSPs with Bypass Tunnels.				\n"
			"\n");
		}
	
	FOUT;
	}

MPLS_EXPORT void
mpls_notify_lsp_path_configured_not_found (char* lsp_name)
	{
	FIN (mpls_notify_lsp_path_configured_not_found (char*));
	
	/* Call Notification Init to make sure log handles have		*/
	/* been initialized											*/
	mpls_notification_log_init ();
		
	/* Print this message 										*/
	op_prg_log_entry_write (mpls_conf_log_handle,
			"WARNING:\n"
			" Path details for path configured for LSP [%s]		\n"
			" could not be found at the Ingress LER. Thus, LSP	\n"
			" will be routed from Ingress LER to Egress LER		\n"
			" without any strict hops.							\n"
			"\n"
			"REASON(S):\n"
			" 1. Path Details for LSPs have not been updated yet.\n"
			" 2. Configured path names on the LSP do not match	\n"
			"    Explicit route on the Ingress LER.				\n"
			"\n"	
			"SUGGESTION(S):\n"
			" Update LSP Path details from menu:				\n"
			" \"Protocols->MPLS->Update LSP Details\" option	\n" 
			"\n", lsp_name);
	
	FOUT;
	}

MPLS_EXPORT
void mpls_single_hop_lsp_interference_log_write (const char* single_hop_lsp_name)
	{
	static OmsT_Log_Handle		single_hop_lsp_lh	= OMSC_LOG_HANDLE_INVALID;
	
	/** Write two summary log messages listing the single hop LSPs that interfered	**/
	/** with the setting up of other LSPs since they were present in the IP 		**/
	/** table as IGP shortcuts and hence were unusable by RSVP.						**/
	FIN (mpls_single_hop_lsp_interference_logs_write ());

	/* Create the log handles the first time the function is invoked.	*/
	if (OMSC_LOG_HANDLE_INVALID == single_hop_lsp_lh)
		{
		const char*					single_hop_lsp_header 	= 
			"ERROR: \n"
			" The following single-hop LSPs have hindered \n"
		   	" the setup of other LSPs as they have been \n"
			" advertised as IGP shortcuts. Please  \n"
			" eliminate these LSPs from your network \n"
			" if you want the other LSPs to be set up \n"
			" successfully. \n ";

		single_hop_lsp_lh = oms_log_handle_create (OpC_Log_Category_Results, "MPLS", "LSP Setup", 
			100, OPC_INTRPT_SCHED_CALL_ENDSIM, single_hop_lsp_header, "");
		}

	oms_log_message_append_unique (single_hop_lsp_lh, "\t%s\n", single_hop_lsp_name);

	FOUT;
	}

