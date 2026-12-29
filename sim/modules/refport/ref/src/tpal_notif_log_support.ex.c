/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/tpal/tpal_notif_log_support.ex.c (30886 bytes, 1099 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 * Taken in by the bulk import (sim/tools/opnet/bulk_import.py) for traffic_engine.
 */
/** tpal_notif_log_support.ex.c					**/
/** Transport Protocol Adaptation Layer Model	**/
/**	Suite support package for simulation 		**/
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
#include <string.h>
#include <tpal.h>
#include <oms_tan.h>
#include <ip_addr_v4.h>
#include <gna_support.h>
#include <tpal_notif_log_support.h>

/** Global data.						**/

/* Simulation notification log handle.			*/
Log_Handle	tpal_conf_log_handle;

/* Protocol error notification log handles.		*/
Log_Handle	tpal_prot_log_handle;

/* Results-oriented error notification log handles.	*/
Log_Handle	tpal_results_log_handle;

/** Macro definitions.			**/
#define		TPALC_CONF_LOG_LIMIT	"TPAL Configuration Log Message Limit"
#define		TPALC_PROTO_LOG_LIMIT	"TPAL Protocol Log Message Limit"
#define		TPALC_RESULTS_LOG_LIMIT	"TPAL Results Log Message Limit"
#define		TPALC_LOW_LEV_LOG_LIMIT	"TPAL Low-Level Log Message Limit"

/** Externally Callable Procedures.	**/
void
tpal_notification_log_init (void)
    {
    int				tpal_conf_log_limit    = 64;
    int				tpal_proto_log_limit   = 128;
    int				tpal_results_log_limit = 128;
    int				tpal_low_lev_log_limit = 32;
    static Boolean	tpal_notif_log_initialized = OPC_FALSE;

    /**	Initializes handles used for simulation notification	**/
    /**	logging.  Creates a log handle for each distinct tuple	**/
    /**	(i.e., <Category, Class, Subclass>) -- these handles	**/
    /**	are later used by the TPAL  models to log messages.		**/
    FIN (tpal_notification_log_init ());

    /*	Create log handles if not already created.				*/
    if (tpal_notif_log_initialized == OPC_FALSE)
		{
		/* Set flag to prevent re-initialization.				*/
		tpal_notif_log_initialized = OPC_TRUE;

		/* If specified, obtain the values set for the maximum	*/
		/* number of log entries on a per "category" basis.		*/
		if (op_ima_sim_attr_exists (TPALC_CONF_LOG_LIMIT))
		    op_ima_sim_attr_get (OPC_IMA_INTEGER, TPALC_CONF_LOG_LIMIT, &tpal_conf_log_limit);
	
		if (op_ima_sim_attr_exists (TPALC_PROTO_LOG_LIMIT))
		    op_ima_sim_attr_get (OPC_IMA_INTEGER, TPALC_PROTO_LOG_LIMIT, &tpal_proto_log_limit);
	
		if (op_ima_sim_attr_exists (TPALC_RESULTS_LOG_LIMIT))
		    op_ima_sim_attr_get (OPC_IMA_INTEGER, TPALC_RESULTS_LOG_LIMIT, &tpal_results_log_limit);
	
		if (op_ima_sim_attr_exists (TPALC_LOW_LEV_LOG_LIMIT))
		    op_ima_sim_attr_get (OPC_IMA_INTEGER, TPALC_LOW_LEV_LOG_LIMIT, &tpal_low_lev_log_limit);
	
		/* Configuration related notification handles.			*/
		tpal_conf_log_handle = op_prg_log_handle_create (OpC_Log_Category_Configuration, 
	    							"Transport_Interface", "Setup", tpal_conf_log_limit);
		
		/* Protocol error notification log handles.				*/
		tpal_prot_log_handle = op_prg_log_handle_create (OpC_Log_Category_Protocol, 
	    							"Transport_Interface", "Data_Transmission", tpal_proto_log_limit);
	
		/* Results-oriented error notification log handles.		*/
		tpal_results_log_handle = op_prg_log_handle_create (OpC_Log_Category_Results, 
	    							"Transport_Interface", "No_Results", tpal_results_log_limit);
		}

    FOUT;
    }


void		
tpal_auto_addr_dup_log_write (const char* tpal_addr, Objid other_module)
	{
	char	local_node [OMSC_HNAME_MAX_LEN] = "Unknown";
	char	duplicate_node [OMSC_HNAME_MAX_LEN] = "Unknown";
	Objid	local_node_objid;
	Objid	remote_node_objid;


	FIN (tpal_auto_addr_dup_log_write (tpal_addr, other_module));

	/*	Format the node names for the error message.	*/
	local_node_objid = op_topo_parent (op_id_self ());
	remote_node_objid = op_topo_parent (other_module);

	oms_tan_hname_get (local_node_objid, local_node);
	oms_tan_hname_get (remote_node_objid, duplicate_node);

	op_prg_log_entry_write (tpal_conf_log_handle,
		"ERROR(S):\n"
		" Duplicate TPAL Address specified: \"%s\"\n"
		"\n"
		" Set in nodes:\n"
		" %s &\n"
		" %s\n"
		"\n"
		" Note: TPAL Address is promoted as \"Client Address\" on workstations\n"
		" and \"Server Address\" on servers in the standard node models.\n"
		"\n"
		"CAUSE(S):\n"
		" The same TPAL Address was assigned\n"
		" to two (or more) nodes in the network.\n"
		"\n"
		"SUGGESTIONS:\n"
		" Modify the TPAL Address attribute \n"
		" in either of the two nodes listed above,\n"
		" so that the names no longer conflict\n"
		"\n"
		" Ensure that if the TPAL Address attribute \n"
		" is set for any nodes, that it is unique\n"
		" in that network\n"
		"\n",
		tpal_addr,
		local_node,
		duplicate_node);

	FOUT;
	}


void		
tpal_reg_prot_unsupport_log_write (const char* protocol, const char* app_name)
	{
	const char	* unknown = "Unknown";

	FIN (tpal_reg_prot_unsupport_log_write (protocol, app_name));

	/* If any of the strings are not specified use "Unknown.	*/
	if (app_name == OPC_NIL)
		app_name = unknown;
	if (protocol == OPC_NIL)
		protocol = unknown;

	op_prg_log_entry_write (tpal_conf_log_handle,
		"ERROR(S):\n"
		" Server was unable to register\n"
		" for application \"%s\"\n"
		" with the protocol \"%s\"\n"
		"\n"
		"CAUSE(S):\n"
		" The protocol \"%s\"\n"
		" is not supported on this node\n"
		"\n"
		"SUGGESTIONS:\n"
		" Change the \"Transport Protocol\"\n"
		" attribute on this node to reflect\n"
		" only supported protocols for this\n"
		" node\n",
		app_name,
		protocol,
		protocol);

	op_prg_log_entry_write (tpal_results_log_handle,
		"SYMPTOM(S):\n"
		" 1) Application load for \"%s\"\n"
		"    is lower than expected\n"
		" 2) Server usage on this node is\n"
		"    lower than expected\n"
		"\n"
		"CAUSE(S):\n"
		" The protocol \"%s\"\n"
		" is not supported on this node\n"
		"\n"
		"SUGGESTIONS:\n"
		" Change the \"Transport Protocol\"\n"
		" attribute on this node to reflect\n"
		" only supported protocols for this\n"
		" node\n",
		app_name,
		protocol);

	FOUT;
	}



void		
tpal_open_prot_unsupport_log_write (const char* protocol, const char* app_name)
	{
	const char	* unknown = "Unknown";

	FIN (tpal_open_prot_unsupport_log_write (protocol, app_name));

	/* If any of the strings are not specified use "Unknown.	*/
	if (app_name == OPC_NIL)
		app_name = unknown;
	if (protocol == OPC_NIL)
		protocol = unknown;

	/*	There should be a check in here to ensure that this error	*/
	/*	is written only once for each application/node combination.	*/

	op_prg_log_entry_write (tpal_conf_log_handle,
		"ERROR(S):\n"
		" Unable to open transport connection\n"
		" for application \"%s\"\n"
		" with the protocol \"%s\"\n"
		"\n"
		"CAUSE(S):\n"
		" The protocol \"%s\"\n"
		" is not supported on this node\n"
		"\n"
		"SUGGESTIONS:\n"
		" Change the \"Transport Protocol\"\n"
		" attribute on this node to reflect\n"
		" only supported protocols for this\n"
		" node\n",
		app_name,
		protocol,
		protocol);

	op_prg_log_entry_write (tpal_results_log_handle,
		"SYMPTOM(S):\n"
		" 1) Application load for \"%s\"\n"
		"    is lower than expected\n"
		" 2) If Server, usage on this node is\n"
		"    lower than expected\n"
		"\n"
		"CAUSE(S):\n"
		" Server application \"%s\" \n"
		" specified the protocol \"%s\",\n"
		" which is not supported on this node\n"
		"\n"
		" This application is disabled on this\n"
		" node\n"
		"\n"
		"SUGGESTIONS:\n"
		" Change the \"Transport Protocol\"\n"
		" attribute on this node to reflect\n"
		" only supported protocols for this\n"
		" node\n",
		app_name,
		app_name,
		protocol);

	FOUT;
	}


void
tpal_remote_host_set_to_random_log_write (const char* app_name)
	{
	/** If the remote host address is blank, set it to	**/
	/** Random and continue with the simulation.		**/
	FIN (tpal_remote_host_set_to_random_log_write (char*)); 

	op_prg_log_entry_write (tpal_conf_log_handle,
		"WARNING(S):\n"
		" The application \"%s\"\n"
		" is trying to open a connection to an\n"
		" invalid destination node.\n"
		"\n"
		"CAUSE(S):\n"
		" No value has been specified for the\n"
		" Destination Address or Server Name in\n"
		" the Application Configuration attribute.\n"
		"\n"
		"SUGGESTION(S):\n"
		" Please check if any of the following\n"
		" values have been specified for the\n"
		" destination address of the application.\n"
		" 	1. Random\n"
		"	2. Remote Net\n"
		"	3. Local Net\n"
		"\n"
		"ACTION(S):\n"
		" This simulation will make this application\n"
		" choose a random host in this network that	\n"
		" provides the desired service.\n"
		"\n",
		app_name);

	FOUT;
	}

void		
tpal_random_host_not_found_log_write (const char* random_host, 
	const char* app_name, TpalT_Port port, const char* protocol)
	{
	const char *	unknown = "Unknown";

	FIN (tpal_random_host_not_found_log_write (random_host, app_name, port, protocol));

	/* If any of the strings are not specified use "Unknown.	*/
	if (app_name == OPC_NIL)
		app_name = unknown;
	if (random_host == OPC_NIL)
		random_host = unknown;
	if (protocol == OPC_NIL)
		protocol = unknown;

	/* Depending on which random host was specified, print a different message.	*/
	if (strcmp (random_host, TpalC_Host_Random) == 0)
		{
		op_prg_log_entry_write (tpal_conf_log_handle,
			"ERROR(S):\n"
			" Unable to open transport connection\n"
			" for application \"%s\"\n"
			" on port number \"%d\"\n"
			" with the protocol \"%s\"\n"
			"\n"
			"CAUSE(S):\n"
			" No host was found to respond to the\n"
			" opening of this client session\n"
			"\n"
			" A random host was specified, but\n"
			" none were found anywhere in the\n"
			" network to match the specifications\n"
			"\n"
			"SUGGESTIONS:\n"
			" Configure a server on the network\n"
			" for supporting \"%s\" using\n"
			" \"%s\" as the transport protocol\n",
			app_name,
			port,
			protocol,
			app_name,
			protocol);
		}
	else if (strcmp (random_host, TpalC_Host_Random_Local) == 0)
		{
		op_prg_log_entry_write (tpal_conf_log_handle,
			"ERROR(S):\n"
			" Unable to open transport connection\n"
			" for application \"%s\"\n"
			" on port number \"%d\"\n"
			" with the protocol \"%s\"\n"
			"\n"
			"CAUSE(S):\n"
			" No host was found to respond to the\n"
			" opening of this client session\n"
			" A local host, \"Local Net\", was\n"
			" specified for the application:\n"
			" \"%s\", but none were found in the\n"
			" same subnet which matched the\n"
			" specifications\n"
			"\n"
			"SUGGESTIONS:\n"
			" 1) Configure a server on the same\n"
			"    subnet for the application: \"%s\"\n"
			"    utilizing the \"%s\" protocol\n"
			" 2) Change the server specification\n"
			"    to \"Random\" or \"Remote Net\" if\n"
			"    there are other servers in the\n"
			"    network for that application\n"
			"    and protocol\n",
			app_name,
			port,
			protocol,
			app_name,
			app_name,
			protocol);
		}
	else if (strcmp (random_host, TpalC_Host_Random_Remote) == 0)
		{
		op_prg_log_entry_write (tpal_conf_log_handle,
			"ERROR(S):\n"
			" Unable to open transport connection\n"
			" for application \"%s\"\n"
			" on port number \"%d\"\n"
			" with the protocol \"%s\"\n"
			"\n"
			"CAUSE(S):\n"
			" No host was found to respond to the\n"
			" opening of this client session\n"
			" A  remote host, \"Remote Net\", was\n"
			" specified for the application:\n"
			" \"%s\", but none were found outside\n"
			" the subnet which matched the\n"
			" specifications\n"
			"\n"
			"SUGGESTIONS:\n"
			" 1) Configure a server outside the \n"
			"    subnet for the application: \"%s\"\n"
			"    utilizing the \"%s\" protocol\n"
			" 2) Change the server specification\n"
			"    to \"Random\" or \"Local Net\" if\n"
			"    there are servers in the same\n"
			"    subnet for that application\n"
			"    and protocol\n",
			app_name,
			port,
			protocol,
			app_name,
			app_name,
			protocol);
		}
	
	/* Create a single entry in the results log	*/
	op_prg_log_entry_write (tpal_results_log_handle,
		"SYMPTOM(S):\n"
		" Application load is lower than expected\n"
		" for application \"%s\"\n"
		"\n"
		"CAUSE(S):\n"
		" No host was found to serve this\n"
		" application\n"
		"\n"
		"SUGGESTIONS:\n"
		" Check configuration entries in this\n"
		" simulation log for suggestions\n",
		app_name);

	FOUT;
	}

void		
tpal_host_not_found_log_write (const char* host_name, const char* app_name, TpalT_Port port, const char* protocol)
	{
	const char * unknown = "Unknown";

	/* Create a log message because an OPEN failed for an		*/
	/* application specified host name.							*/
	FIN (tpal_host_not_found_log_write (host_name, app_name, port, protocol));

	/* If any of the strings are not specified use "Unknown.	*/
	if (app_name == OPC_NIL)
		app_name = unknown;
	if (host_name == OPC_NIL)
		host_name = unknown;
	if (protocol == OPC_NIL)
		protocol = unknown;

	/* $DD */
	/* if (strcmp (app_name, GNAC_APP_SCRIPTED) == 0)*/
	if (strcmp (app_name, "Custom") == 0)
		{
		op_prg_log_entry_write (tpal_conf_log_handle,
        "ERROR(S):\n"
        " Unable to open transport connection\n"
        " to host: \"%s\"\n"
        " for application: \"%s\"\n"
        " on port number: \"%d\"\n"
        " with the protocol: \"%s\"\n"
        "\n"
        "CAUSE(S):\n"
        " 1) No server was configured with a\n"
        "    \"Server Address\" of \"%s\"\n"
		" 2) In case of using LAN nodes, the\n"
		" 	 LAN server is not supporting \n"
		" 	 \"Multi-tier Application\" ,if it is\n"
		"    specified as a destination address\n"
		"    for any record in the profile\n"
        " 3) The server was not configured\n"
        "    with the application: \"%s\"\n"
        "    or the protocol: \"%s\"\n"
        " 4) The wrong \"Transport Protocol\"\n"
        "    was specified at the client\n"
        "\n"
        "SUGGESTIONS:\n"
        " 1) Verify that there is a server\n"
        "    with the attributes \"Server\n"
        "    Address\" set as \"%s\"\n"
        "    and \"Transport Protocol\" for\n"
        "    the application \"%s\"\n"
        "    set to \"%s\"\n"
		" 2) In case of LAN node support the\n"
		" 	 \"Multi-tier Application\" service\n"
		"	 on the LAN node\'s server\n"
        " 3) Change the server name specified\n"
        "    in this client to refer to a\n"
        "    valid server, or if the\n"
        "    \"Server Address\" for the\n"
        "    server is not set, specify one\n"
        "    appropriate random server\n",
        host_name,
        app_name,
        port,
        protocol,
        host_name,
        app_name,
        protocol,
        host_name,
        app_name,
        protocol);
		} 
	
	else
		{
		op_prg_log_entry_write (tpal_conf_log_handle,
			"ERROR(S):\n"
			" Unable to open transport connection\n"
			" to host: \"%s\"\n"
			" for application: \"%s\"\n"
			" on port number: \"%d\"\n"
			" with the protocol: \"%s\"\n"
			"\n"
			"CAUSE(S):\n"
			" 1) No server was configured with a\n"
			"    \"Server Address\" of \"%s\"\n"
			" 2) The server was not configured\n"
			"    with the application: \"%s\"\n"
			"    or the protocol: \"%s\"\n"
			" 3) The wrong \"Transport Protocol\"\n"
			"    was specified at the client\n"
			"\n"
			"SUGGESTIONS:\n"
			" 1) Verify that there is a server\n"
			"    with the attributes \"Server\n" 
			"    Address\" set as \"%s\"\n"
			"    and \"Transport Protocol\" for\n"
			"    the application \"%s\"\n"
			"    set to \"%s\"\n"
			" 2) Change the server name specified\n"
			"    in this client to refer to a\n"
			"    valid server, or if the\n"
			"    \"Server Address\" for the\n"
			"    server is not set, specify one\n"
			"    appropriate random servers\n",
			host_name,
			app_name,
			port,
			protocol,
			host_name,
			app_name,
			protocol,
			host_name,
			app_name,
			protocol);
		}

	FOUT;
	}


void		
tpal_bad_prot_ind_log_write (const char* protocol, Objid source)
	{
	const char * unknown = "Unknown";

	/* Create a log message for interrupts which specify	*/
	/* unknown protocols.									*/
	FIN (tpal_bad_prot_ind_log_write (protocol, source));

	/* If any of the strings are not specified use "Unknown.	*/
	if (protocol == OPC_NIL)
		protocol = unknown;

	op_prg_log_entry_write (tpal_prot_log_handle,
		"ERROR(S):\n"
		" Unable to forward an interrupt to\n"
		" the appropriate application\n"
		"\n"
		"CAUSE(S):\n"
		" The interrupt from %d was for a\n"
		" protocol: \"%s\", which is not\n"
		" configured on this node\n"
		"\n"
		"SUGGESTIONS:\n"
		" 1) For custom built node models,\n"
		"    ensure the the protocol modules\n"
		"    are directly connect the TPAL\n"
		"    module, and they are correctly\n"
		"    registered using OMS_PR\n"
		" 2) For standard or device_creator\n"
		"    models, please contact your\n"
		"    OPNET support representative\n",
		source,
		protocol);

	FOUT;
	}


void		
tpal_bad_source_ind_log_write (Objid source)
	{
	/* Create a log message for interrupts for which the	*/
	/* only information is the source, but which cannot be	*/
	/* routed.												*/
	FIN (tpal_bad_source_ind_log_write (source));

	op_prg_log_entry_write (tpal_prot_log_handle,
		"ERROR(S):\n"
		" Unable to forward an interrupt to\n"
		" the appropriate application\n"
		"\n"
		"CAUSE(S):\n"
		" The interrupt from %d was not able\n"
		" to be routed to a transport interface\n"
		"\n"
		"SUGGESTIONS:\n"
		" 1) For custom built node models,\n"
		"    ensure the the protocol modules\n"
		"    are correctly using the ICI\n"
		"    interfaces\n"
		" 2) For standard or device_creator\n"
		"    models, please contact your\n"
		"    OPNET support representative\n",
		source);

	FOUT;
	}

void
tpal_open_failed_log_write (const char* protocol)
	{
	/* Called from the enter execs of the open state of any	*/
	/* tpal interface process, this function will generate	*/
	/* a log message because the OPEN failed.  The reason	*/
	/* is unknown, so check the simulation log. This is a 	*/
	/* non-fatal error.										*/
	FIN (tpal_open_failed_log_write (protocol));
	op_prg_log_entry_write (tpal_prot_log_handle,
		"ERROR(S):\n"
		" The application detected that the %s Open\n"
		" failed\n"
		"\n"
		"CAUSE(S):\n"
		" %s was unable to process this request\n"
		"\n"
		"SUGGESTIONS:\n"
		" Please check the Simulation Log for\n"
		" %s errors at this same time\n"
		"\n"
	   	,protocol
		,protocol
		,protocol);

	op_prg_log_entry_write (tpal_results_log_handle,
		"SYMPTOM(S):\n"
		" %s Application traffic is lower than\n"
		" expected\n"
		"\n"
		"CAUSE(S):\n"
		" %s was unable to process an open request\n"
		" from the application\n"
		"\n"
		"SUGGESTIONS:\n"
		" Please check the Simulation Log for\n"
		" %s errors at this same time\n"
		"\n"
	   	,protocol
		,protocol
		,protocol);

	FOUT;
	}

void
tpal_no_ip_log_write (void)
	{
	/* Called from the exit execs of the init state, this	*/
	/* function will generate a log message because there 	*/
	/* were no IP stacks in the same node.  This is a fatal	*/
	/* error.												*/
	FIN (tpal_no_ip_log_write (void));
	op_prg_log_entry_write (tpal_conf_log_handle,
		"ERROR(S):\n"
		" Attempting to run an application over\n"
		" TCP/IP, on a node which does not have\n"
		" an IP stack\n"
		"\n"
		"CAUSE(S):\n"
		" Setting the \"Transport\" attribute to\n"
		" \"TCP\" or \"UDP\" on this node\n"
		"\n"
		"SUGGESTIONS:\n"
		" Choose appropriate \"Transport\" settings\n"
		" for the *_wrkstn and *_server nodes in\n"
		" this network\n"
	   	);

	FOUT;
	}

void
tpal_multi_ip_log_write (void)
	{
	/* Called from the exit execs of the init state, this	*/
	/* function will generate a log message because there 	*/
	/* were multiple IP stacks in the same node.  This is 	*/
	/* not a fatal error.									*/
	FIN (tpal_multi_ip_log_write (void));
	op_prg_log_entry_write (tpal_conf_log_handle,
		"SYMPTOM(S):\n"
		" Application sessions may not be\n"
		" established\n"
		"\n"
		"CAUSE(S):\n"
		" Multiple IP stacks were present in this\n"
		" node model, and only one (randomly) was\n"
		" used for the applications on this node\n"
		"\n"
		"SUGGESTIONS:\n"
		" 1) Verify the correct node model is being \n"
		"    used\n"
		" 2) Choose a node model with a single TCP/IP\n"
		"    stack\n"
	   	);

	FOUT;
	}

void
tpal_multi_ip_addr_log_write (const char* ip_address)
	{
	/* Called from the exit execs of the init state, this	*/
	/* function will generate a log message because there 	*/
	/* were multiple IP addresses to choose from in the		*/
	/* local node.  The first is used.  This is a not a		*/
	/* fatal error.												*/
	FIN (tpal_multi_ip_addr_log_write (ip_address));
	op_prg_log_entry_write (tpal_conf_log_handle,
		"ERROR(S):\n"
		" Multiple IP addresses were specified for a \n"
		" node which is running TCP/IP applications\n"
		"\n"
		" This first IP address was used: %s\n"
		"\n"
		" This may cause problems if this node does not\n"
		" have IP routing enabled\n"
		"\n"
		"CAUSE(S):\n"
		" There were multiple IP addresses configured\n"
		" on this node\n"
		"\n"
		"SUGGESTIONS:\n"
		" 1) Check that there are indeed multiple IP\n"
		"    interfaces on this node, and if not\n"
		"    configure only a single IP address\n"
		"\n"
		" 2) If the node does have multiple IP addresses\n"
		"    ensure that the \"IP Routing Function\" is\n"
		"    enabled\n"
	   	,ip_address);

	op_prg_log_entry_write (tpal_results_log_handle,
		"SYMPTOM(S):\n"
		" 1) Application and TCP or UDP connections\n"
		"    are not being established\n"
		"\n"
		" 2) Application traffic is lower than expected\n"
		"\n"
		"CAUSE(S):\n"
		" There were multiple IP addresses configured\n"
		" on this node, but only a single interface\n"
		" can be used by the applications\n"
		"\n"
		" This first IP address was used: %s\n"
		"\n"
		"SUGGESTIONS:\n"
		" 1) Check that there are indeed multiple IP\n"
		"    interfaces on this node, and if not\n"
		"    configure only a single IP address\n"
		"\n"
		" 2) If the node does have multiple IP addresses\n"
		"    ensure that the \"IP Routing Function\" is\n"
		"    enabled\n"
	   	,ip_address);

	FOUT;
	}

void
tpal_no_tpal_addr_log_write (const char* protocol)
	{
	/* Called from the enter execs of the open state, this	*/
	/* function will generate a log message because the		*/
	/* IP address of the remote address could not be found	*/
	/* from the TPAL address, but the simulation will 		*/
	/* continue. 											*/
	FIN (tpal_no_tpal_addr_log_write (protocol));
	op_prg_log_entry_write (tpal_prot_log_handle,
		"ERROR(S):\n"
		" %s application open failed because the\n"
		" local IP address could not be located in\n"
		" the host file (application registry)\n"
		"\n"
		"CAUSE(S):\n"
		" Initialization problems with the TPAL\n"
		" application\n"
		"\n"
		"SUGGESTIONS:\n"
		" Contact your OPNET support representative\n"
	   	,protocol);

	FOUT;
	}

void
tpal_tcp_no_multicast_support_log_write (const char* serv_name)
	{
	/* Called from the enter execs of the open state, this		*/
	/* function will generate a log message because the			*/
	/* IP address of the remote address is a multicast address	*/
	/* and TCP applications are hence not supported, but the	*/	
	/* simulation will continue.					 			*/
	FIN (tpal_tcp_no_multicast_support_log_write (serv_name));
	op_prg_log_entry_write (tpal_prot_log_handle,
		"ERROR(S):\n"
		" %s application open failed because the\n"
		" the destination is a multicast address\n"
		" and application runs over TCP\n"
		"\n"
		"CAUSE(S):\n"
		" TCP applications are not supported over IP multicast\n"
		"\n"
		"SUGGESTIONS:\n"
		" Use UDP instead of TCP\n", serv_name);

	FOUT;
	}


void
tpal_port_unavail_log_write (const char* protocol)
	{
	/* Called from the enter execs of the open state, this	*/
	/* function will generate a log message because there 	*/
	/* were no available ephemeral ports, to match the 		*/
	/* unspecified local port.  The open will fail, but the	*/
	/* simulation wil continue. 							*/
	FIN (tpal_port_unavail_log_write (protocol));
	op_prg_log_entry_write (tpal_prot_log_handle,
		"ERROR(S):\n"
		" %s Open failed - all ephemeral ports are in\n"
		" use\n"
		"\n"
		"CAUSE(S):\n"
		" 1) A large number of %s session are active\n"
		"    on this node\n"
		" 2) %s close indications are not being\n"
		"    received\n"
		"\n"
		"SUGGESTIONS:\n"
		" 1) Keep fewer %s application sessions active\n"
		"    by reducing the number of applications on\n"
		"    this node, or reducing the session length\n"
		"    for these sessions\n"
		"\n"
		" 2) Contact your OPNET support representative\n"
		"    for additional help\n"
	   	,protocol
		,protocol
		,protocol
		,protocol);

	op_prg_log_entry_write (tpal_results_log_handle,
		"SYMPTOM(S):\n"
		" Application traffic is lower than expected\n"
		"\n"
		"CAUSE(S):\n"
		" %s open failed - all ephemeral ports are in\n"
		" use, because:\n"
		" 1) A large number of %s session are active\n"
		"    on this node\n"
		" 2) %s close indications are not being\n"
		"    received\n"
		"\n"
		"SUGGESTIONS:\n"
		" 1) Keep fewer %s application sessions active\n"
		"    by reducing the number of applications on\n"
		"    this node, or reducing the session length\n"
		"    for these sessions\n"
		"\n"
		" 2) Contact your OPNET support representative\n"
		"    for additional help\n"
	   	,protocol
		,protocol
		,protocol
		,protocol);

	FOUT;
	}


void
tpal_tcp_no_sess_log_write (int conn_id)
	{
	/* Called from the exit execs of the wait state, this	*/
	/* function will generate a log message because there 	*/
	/* was no session which matched the connection ID which	*/
	/* we received from TCP. This is not a fatal error.		*/
	FIN (tpal_tcp_no_sess_log_write (conn_id));
	op_prg_log_entry_write (tpal_conf_log_handle,
		"ERROR(S):\n"
		" Received data or indication from TCP for nonexistent\n"
		" session\n"
		"\n"
		" The connection ID does not match any known \n"
		" application sessions\n"
		" Connection ID: %d\n"
		"\n"
		"CAUSE(S):\n"
		" There are multiple application layers above IP\n"
		"\n"
		"SUGGESTIONS:\n"
		" 1) If this is a custom built node, modify\n"
		"    this model to have only a single TCP and\n"
		"   TPAL layer\n"
		"\n"
		" 2) If this node model was provided, please\n"
		"    contact your OPNET support representative\n"
		"    for additional help\n"
		,conn_id
	   	);

	FOUT;
	}

void
tpal_tcp_stat_match_log_write (void)
	{
	static Boolean	message_written = OPC_FALSE;
	/* Called from the exit execs of the wait state, this	*/
	/* function will generate a log message because there 	*/
	/* was no session which matched the connection ID from	*/
	/* the connection port statistic.  This statistic will	*/
	/* identify connections for open indications. This is	*/
	/* not a fatal error.									*/
	FIN (tpal_tcp_stat_match_log_write (void));

	/*	Write thie message to the log file only once.		*/
	if (message_written == OPC_FALSE)
		{
		message_written = OPC_TRUE; 

		op_prg_log_entry_write (tpal_conf_log_handle,
			"ERROR(S):\n"
			" Received open indication from TCP for unknown\n"
			" session\n"
			"\n"
			"CAUSE(S):\n"
			" There are multiple application layers above\n"
			" TCP in this node model\n"
			"\n"
			"SUGGESTIONS:\n"
			" If this node model was provided, please\n"
			" contact your OPNET support representative\n"
			" for additional help\n"
		   	);
		}
	FOUT;
	}


void
tpal_tcp_active_passive_log_write (void)
	{
	/* Called from the enter execs of the open state, this	*/
	/* function will generate a log message because both 	*/
	/* ACTIVE and PASSIVE option were specified in the OPEN	*/
	/* commend.  Active will be used, and the simulation	*/
	/* will continue. 										*/
	FIN (tpal_tcp_active_passive_log_write (void));
	op_prg_log_entry_write (tpal_prot_log_handle,
		"ERROR(S):\n"
		" A TCP open was received which specified\n"
		" both passive and active options\n"
		"\n"
		"CAUSE(S):\n"
		" Incorrect protocol in application layer\n"
		" above TPAL\n"
		"\n"
		"SUGGESTIONS:\n"
		" If the application is custom built,\n"
		" verify that the interfaces with TPAL are\n"
		" correct\n"
		"\n"
	   	);

	FOUT;
	}



void
tpal_tcp_closed_send_log_write (void)
	{
	static Boolean		message_written = OPC_FALSE;
	/* Called from the enter execs of the data_rcv state,	*/
	/* this	function will generate a log message because 	*/
	/* the TCP send was issued for a closed session. This	*/
	/* may be normal behavior. This is a non-fatal error.	*/
	FIN (tpal_tcp_closed_send_log_write (void));

	if (message_written == OPC_FALSE)
		{
		message_written = OPC_TRUE;

		op_prg_log_entry_write (tpal_prot_log_handle,
			"ERROR(S):\n"
			" The application issued a SEND command\n"
			" for a closed session\n"
			"\n"
			"CAUSE(S):\n"
			" The application has not yet processed the\n"
			" CLOSE from TCP\n"
			"\n"
			"SUGGESTIONS:\n"
			" This may be normal behavior for some\n"
			" applications\n"
	   		);
		}

	FOUT;
	}


void
tpal_tcp_unconf_send_log_write (void)
	{
	static Boolean		message_written = OPC_FALSE;
	/* Called from the enter execs of the data_rcv state,	*/
	/* this	function will generate a log message because 	*/
	/* the TCP send was issued for a closed session. This	*/
	/* may be normal behavior. This is a non-fatal error.	*/
	FIN (tpal_tcp_unconf_send_log_write (void));

	if (message_written == OPC_FALSE)
		{
		message_written = OPC_TRUE;

		op_prg_log_entry_write (tpal_prot_log_handle,
			"WARNING(S):\n"
			" The application issued a SEND command\n"
			" for an unconfirmed session\n"
			"\n"
			"CAUSE(S):\n"
			" The application has not waited for the\n"
			" OPEN indication to be received from TCP\n"
			" before attempting to send data\n"
			"\n"
			"SUGGESTIONS:\n"
			" This may be normal behavior for some\n"
			" applications\n"
			"\n"
			" This data will be queued and sent if\n"
			" and when the session later becomes fully\n"
			" established\n"
			"\n"
	   		);
		}

	FOUT;
	}


void
tpal_tcp_tpal_unknown_log_write (InetT_Address ip_addr)
	{
	static Boolean	log_written = OPC_FALSE;
	
	char	ip_addr_str[INETC_ADDR_STR_LEN];
	/* Called from the enter execs of the ind state,	 	*/
	/* this function will generate a log message because	*/
	/* a TCP indication or confirmation was received, but	*/
	/* the TPAL address could not be found from the IP		*/
	/* address. This is a non-fatal error.					*/
	FIN (tpal_tcp_tpal_unknown_log_write (ip_addr));

	inet_address_print (ip_addr_str, ip_addr);	

	if (!log_written)
		{		
		op_prg_log_entry_write (tpal_prot_log_handle,
			"WARNING:\n"
			" An indication was received for an IP\n"
			" address which was not found in the host\n"
			" file (address registry)\n"
			"\n"
			" IP address: %s\n"
			"\n"
			"CAUSE(S):\n"
			" (1) The source address of the packet may have\n"
			"     been translated to another address by\n"
			"     Network Address Translation (NAT). \n"	
			"\n"			
	   	,ip_addr_str);
		log_written = OPC_TRUE;
		}

	FOUT;
	}
