/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/llm/llms_notif_log_support.ex.c (11509 bytes, 349 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the link closure of llm/llm_mac.pr.c (sim/modules/refport/CMakeLists.txt, "llm/llm_mac.pr.c's link closure").
 */
/** llms_notif_log_support.ex.c					**/
/** LAN Level Model Suite support package		**/
/** for simulation notification logging.		**/

/****************************************/
/*      Copyright (c) 1987-2008		*/
/*     by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

/** Include directives.					**/
#include <opnet.h>
#include <llm_support.h>
#include "llm_mac.h"

/** Global data.						**/
/* Model Configuration error log handles	*/
Log_Handle	llm_config_warn_log_handle;

/* Protocol error notification log handles.		*/
Log_Handle	llm_prot_warn_log_handle;

/* Results-oriented error notification log handles.	*/
Log_Handle	llm_perf_results_log_handle;

/** Macro definitions.			**/
#define		LLMC_CONF_LOG_LIMIT		"LLM Configuration Log Message Limit"
#define		LLMC_PROTO_LOG_LIMIT	"LLM Protocol Log Message Limit"
#define		LLMC_RESULTS_LOG_LIMIT	"LLM Results Log Message Limit"

/** Externally Callable Procedures.	**/
void
llm_notification_log_init ()
    {
    int				llm_conf_log_limit    = 64;
    int				llm_proto_log_limit   = 128;
    int				llm_results_log_limit = 128;
    static Boolean	llm_notif_log_initialized = OPC_FALSE;

    /**	Initializes handles used for simulation notification	**/
    /**	logging.  Creates a log handle for each distinct tuple	**/
    /**	(i.e., <Category, Class, Subclass>) -- these handles	**/
    /**	are later used by the LLM  models to log messages.		**/
    FIN (llm_notification_log_init ());

    /*	Create log handles if not already created.				*/
    if (llm_notif_log_initialized == OPC_FALSE)
		{
		/* Set flag to prevent re-initialization.				*/
		llm_notif_log_initialized = OPC_TRUE;

		/* If specified, obtain the values set for the maximum	*/
		/* number of log entries on a per "category" basis.		*/
		if (op_ima_sim_attr_exists (LLMC_CONF_LOG_LIMIT))
		    op_ima_sim_attr_get (OPC_IMA_INTEGER, LLMC_CONF_LOG_LIMIT, &llm_conf_log_limit);
	
		if (op_ima_sim_attr_exists (LLMC_PROTO_LOG_LIMIT))
		    op_ima_sim_attr_get (OPC_IMA_INTEGER, LLMC_PROTO_LOG_LIMIT, &llm_proto_log_limit);
	
		if (op_ima_sim_attr_exists (LLMC_RESULTS_LOG_LIMIT))
		    op_ima_sim_attr_get (OPC_IMA_INTEGER, LLMC_RESULTS_LOG_LIMIT, &llm_results_log_limit);
	
		/* Configuration related notification handles.			*/
		llm_config_warn_log_handle = op_prg_log_handle_create (OpC_Log_Category_Configuration, 
	    							"LAN Nodes", "Warning", llm_conf_log_limit);
		
		/* Protocol error notification log handles.				*/
		llm_prot_warn_log_handle = op_prg_log_handle_create (OpC_Log_Category_Protocol, 
	    							"LAN Nodes", "Protocol Warning", llm_proto_log_limit);
	
		/* Results-oriented error notification log handles.		*/
		llm_perf_results_log_handle = op_prg_log_handle_create (OpC_Log_Category_Results, 
	    							"LAN Nodes", "Performance", llm_results_log_limit);
		}

    FOUT;
    }


void
llm_mac_incorrect_link_datarate_log_write (double link_speed, double lan_speed)
    {
	static Boolean		incorrect_link_datarate_logged = OPC_FALSE;

    /**	Generates a notification log message to indicate that	**/
    /**	the link data rate is incorrectly specified.			**/
    FIN (llm_mac_incorrect_link_datarate_log_write (link_speed, lan_speed));

	if (incorrect_link_datarate_logged == OPC_FALSE)
		{
        /* This message has not been logged yet; log it and set */
		/* flag to avaoid repetetive logging.                   */
		incorrect_link_datarate_logged = OPC_TRUE;

		/*	Create a configurartion log entry.					*/
		op_prg_log_entry_write (llm_config_warn_log_handle,
			"ERROR(S):\n"
			" Link(s) connected to LAN node(s) operate at\n"
			" different speeds than the LAN speed.\n"
			" Discovered that:\n"
			"\n"
			"      LAN  speed = %d bps\n"
			"      Link speed = %d bps\n"
			"\n"
			"REMEDIAL ACTION(S):\n"
			" None Required.\n"
			"\n"
			" Note that this does not modify any\n"
			" performance results as the LAN computes\n"
			" delays, etc. based on the LAN speed.\n"
			"\n"
			"SUGGESTIONS:\n"
			" The LAN nodes should be connected using\n"
			" links with matching data rates.\n",
			(int) lan_speed, (int) link_speed);
	
		 /*  Create a result-oriented log entry.				*/
		 op_prg_log_entry_write (llm_perf_results_log_handle,
			"SYMPTOM(S):\n"
			" Unexpected network delays.\n"
 			"\n"
			"CAUSE(S):\n"
			" The links connected to the LAN node operate\n"
			" at different speeds than the LAN speed\n"
			" Discovered that:\n"
			"\n"
			"      LAN  speed = %d bps\n"
			"      Link speed = %d bps\n"
			"\n"
			"SUGGESTIONS:\n"
			" Note that links connected to a LAN node\n"
			" does not have any control in performance\n"
			" results -- the transmission and propagation\n"
			" delays are computed within the LAN node\n"
			" itself (based on the LAN speed.)\n",
			(int) lan_speed, (int) link_speed);
		}

  FOUT;
  }


void
llm_mac_invalid_conn_dev_log_write (char* neighbor_node_name, char* myname)
	{
    /**	Generates a notification log message to indicate that	**/
    /**	the connected device is not a valid connection.			**/
    FIN (llm_mac_invalid_conn_dev_log_write (neighbor_node_name, myname));

    /*	Generate a simulation notification log message.	*/
    op_prg_log_entry_write (llm_config_warn_log_handle, 
	"ERROR(S):\n"
		" Node (%s) is not a valid connection\n"
		" to the LAN node (%s).\n"
		"\n"
		"SUGGESTIONS:\n"
		" Connectivity to the following devices\n"
		" is not supported from LAN objects:\n"
		"  1. Hub, and\n"
		"  2. Another LAN object.\n"
		"\n"
		" Valid devices that can be connected to\n"
		" the LAN objects are:\n"
	   	"  1. Router,\n" 
		"  2. Switch,\n" 
		"  3. Bridge,\n" 
		"  4. Workstation or\n" 
		"  5. Server.\n",
		neighbor_node_name, myname);

    FOUT;
    }


void
llm_mac_incorrect_link_delay_log_write ()
	{
	static	Boolean		incorrect_link_delay_logged = OPC_FALSE;

    /**	Generates a notification log message to indicate that	**/
    /**	the delay on the connected link is other than 0.0.		**/
	FIN (llm_mac_incorrect_link_delay_log_write ());

	if (incorrect_link_delay_logged == OPC_FALSE)
		{
		/* This message has not been logged yet; log it and set	*/
		/* flag to avaoid repetetive logging.					*/
		incorrect_link_delay_logged = OPC_TRUE;

	    /*	Generate a simulation notification log message.	*/
  	 	op_prg_log_entry_write (llm_config_warn_log_handle, 
			"ERROR(S):\n"
			" Link(s) connected to LAN node(s) operate\n"
			" at non-zero link propagation delay.\n"
			"\n"
			"REMEDIAL ACTION(S):\n"
			" Setting link delay to zero seconds.\n"
			"\n"
			" This is because any device attached to\n"
			" a LAN is actually part of the LAN; the\n"
			" delays for communicating between devices\n"
			" belonging to the LAN are accounted for\n"
			" in the LAN node.\n");

		 /*  Create a result-oriented log entry.				*/
		 op_prg_log_entry_write (llm_perf_results_log_handle,
			"SYMPTOM(S):\n"
			" 1. Zero utilization on links connected to\n"
			"    a LAN node.\n"
			" 2. No effect of setting propagation delay\n"
			"    on the links connected to a LAN node.\n"
			"\n"
			"CAUSE(S):\n"
			" Data transfer via the links connected to\n"
			" a LAN node does not experience any delays.\n"
			"\n"
			" Because of this, the utilization statistics\n"
			" will not be indicative of the activity on\n"
			" the LAN link.  You may use \"throughput\" and\n"
			" \"busy\" statistics to study some of the\n"
			" link activity.\n"
			"\n"
			" Note that any device attached to a LAN is\n"
			" considered part of the LAN; the transmission\n"
			" and propagation delays for data transfer\n"
			" between devices belonging to the LAN are\n"
			" accounted for in the LAN node.\n");
		}
	
	FOUT;
	}


void
llm_mac_hub_conn_log_write ()
    {
    /**	Generates a notification log message to indicate that	**/
    /**	hub is connected to one of the LLM ports.				**/
    FIN (llm_mac_hub_conn_log_write ());

    /*	Generate a simulation notification log message.			*/
    op_prg_log_entry_write (llm_config_warn_log_handle, 
        "ERROR(S):\n"
        " HUB cannot be connected to the LAN node.\n"
        "\n"
        "SUGGESTION(S):\n"
		" Alternate devices that can be connected to the\n"
	    " LAN node are Router, Switch, LAN node,\n"
		" Workstation or Server. Please reconfigure the\n"
		" network and re-run the simulation.\n");

    FOUT;
    }


void
llm_mac_incorrect_llc_pksize_log_write (OpT_Packet_Size pksize)
	{
	/**	Generates notification log message to indicate that **/
	/**	packet size is greater that the maximum acceptable	**/
	/**	size and the packet is discarded.					**/
	FIN (llm_mac_incorrect_llc_pksize_log_write (pksize));

	/*	Generate log message.								*/
	op_prg_log_entry_write (llm_prot_warn_log_handle,
		"ERROR(S):\n" 
		" Packet size (" OPC_PACKET_SIZE_FMT ") is greater than the maximum acceptable\n"
		" size. As a result, packet is discarded.\n",
		pksize);

	FOUT;
	}


void
llm_mac_fddi_shared_lan_perf_conf_log_write ()
	{
	FIN (llm_mac_fddi_shared_lan_perf_conf_log_write ());

	/*	Generate log message.								*/
	op_prg_log_entry_write (llm_config_warn_log_handle,
		"NOTE:\n" 
		" The FDDI shared LAN node has been set to\n"
		" use \"Load Based\" performance parameters for\n"
		" for the media access delay parameter.\n"
		"\n"
		" \"Load Based\" modeling is not supported for\n"
		" FDDI LAN objects. The following performance\n"
		" parameters are being used:\n"
		"  Mean Media Access Delay = 0.00006084 seconds\n"
		"  Media Access Delay Distribution = exponential\n"
		"\n"
		" These values were obtained by running FDDI hub\n"
		" based simulations (i.e., explicitly modeled LAN)\n"
		" with the following topology:\n"
		"  Number of stations = 25\n"
		"  Load = 10 Mbps (equally distributed)\n"
		"  TTRT = 4 milliseconds\n"
		"  Hop Propagation Delay = 3.3 microseconds\n"
		"\n"
		" You can generate the exact values to set the\n"
		" \"LAN Performance\" attribute by running an\n"
		" explicit simulation with corresponding traffic\n"
		" and collecting the \"FDDI Global Media Access Delay\"\n"
		" statistics in \"All Values\" mode.\n");

	FOUT;
	}

void
llm_mac_tring_shared_lan_perf_conf_log_write ()
	{
	FIN (llm_mac_tring_shared_lan_perf_conf_log_write ());

	/*	Generate log message.								*/
	op_prg_log_entry_write (llm_config_warn_log_handle,
		"NOTE:\n" 
		" The Token Ring shared LAN node has been set to\n"
		" use \"Load Based\" performance parameters for\n"
		" for the media access delay parameter.\n"
		"\n"
		" \"Load Based\" modeling is not supported for\n"
		" Token Ring LAN objects. The following parameters\n"
		" are being used, instead:\n"
		"  Mean Media Access Delay = 0.00006084 seconds\n"
		"  Media Access Delay Distribution = exponential\n"
		"\n"
		" These values were obtained by running hub\n"
		" based simulations (i.e., explicitly modeled LAN)\n"
		" with the following topology:\n"
		"  Number of stations = 25\n"
		"  Load = 2 Mbps (equally distributed)\n"
		"  THT = 1 milliseconds\n"
		"  Hop Propagation Delay = 3.3 microseconds\n"
		"\n"
		" You can generate the exact values to set the\n"
		" \"LAN Performance\" attribute by running an\n"
		" explicit simulation with corresponding traffic\n"
		" and collecting the \"Token Ring Global Media\n"
		" Access Delay\" statistics in \"All Values\" mode.\n");

	FOUT;
	}

/** Internally Callable Procedures.	**/

