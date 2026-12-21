/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/tr/tr_notif_log_support.ex.c (13219 bytes, 472 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/** tr_notif_log_support.ex.c					**/
/** TR Model Suite support package for		**/
/** simulation notification logging.			**/

/****************************************/
/*		Copyright (c) 1987-2008		*/
/*     by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/


/** Include directives.			**/
#include <opnet.h>
#include <string.h>
#include "oms_tan.h"
#include "tr_notif_log_support.h"

/** Global data.				**/

/* Log handles for model configuration messages.	*/ 
Log_Handle				tr_config_error_loghndl;
Log_Handle				tr_config_warning_loghndl;
Log_Handle				tr_hub_link_drate_change_loghndl;

/* Log handles for protocol event messages.			*/
Log_Handle				tr_prot_error_loghndl;
Log_Handle				tr_prot_warning_loghndl;

/* Log handles for messages indicating unexpected	*/
/* results.											*/
Log_Handle				tr_results_warn_loghndl;

/* Log Handle for messages indicating packet drops	*/
Log_Handle				tr_pkt_drop_loghndl;

/* Function Prototypes */
static void 			trnl_sim_terminate (void);

/* ---- Externally Callable Procedures ---- */
void
tr_notif_log_handles_init (void)
	{
    static Boolean	tr_notif_log_handles_init = OPC_FALSE;
	int				tr_conf_log_limit			= 25;
	int				tr_proto_log_limit		= 25;
	int				tr_results_log_limit		= 25;	

	/** This function initializes Log_Handle global vars. and as	**/
	/** a result sets up <Category, Class, Subclass> tuple instances**/
	/** that will be used to output messages to the simulation log	**/
	/** by the TR process model.									**/
	FIN (tr_notif_log_handles_init (void))

	if (tr_notif_log_handles_init == OPC_FALSE)
		{
		/* prevent redundant setup work. */
		tr_notif_log_handles_init = OPC_TRUE;
		
		if (tr_notif_log_handles_init == OPC_FALSE)
		/* If present, obtain the values set for the maximum	*/
		/* number of log entries on a per "category" basis.		*/
		if (op_ima_sim_attr_exists (TRC_CONF_LOG_LIMIT))
			{
			op_ima_sim_attr_get (
				OPC_IMA_INTEGER, TRC_CONF_LOG_LIMIT, &tr_conf_log_limit);
	   	 	}

		if (op_ima_sim_attr_exists (TRC_PROTO_LOG_LIMIT))
		    {
			op_ima_sim_attr_get (
				OPC_IMA_INTEGER, TRC_PROTO_LOG_LIMIT, &tr_proto_log_limit);
	    	}

		if (op_ima_sim_attr_exists (TRC_RESULTS_LOG_LIMIT))
			{
			op_ima_sim_attr_get (
				OPC_IMA_INTEGER, TRC_CONF_LOG_LIMIT, &tr_results_log_limit);
			}

		/* Initialize the log handle placeholders.			*/
		tr_prot_error_loghndl		= op_prg_log_handle_create (
										OpC_Log_Category_Protocol,
										"TR",
										"Protocol_Error",
										tr_proto_log_limit);

		tr_prot_warning_loghndl		= op_prg_log_handle_create (
										OpC_Log_Category_Protocol,
										"TR",
										"Protocol_Warning",
										tr_proto_log_limit);

		tr_config_error_loghndl		= op_prg_log_handle_create (
										OpC_Log_Category_Configuration,
										"TR",
										"Model_Configuration_Error",
										tr_conf_log_limit);

		tr_config_warning_loghndl	= op_prg_log_handle_create (
										OpC_Log_Category_Configuration,
										"TR",
										"Model_Configuration_Warning",
										tr_conf_log_limit);

		tr_results_warn_loghndl		= op_prg_log_handle_create (
										OpC_Log_Category_Results,
										"TR",
										"Unexpected_Results",
										tr_results_log_limit);

		tr_pkt_drop_loghndl			= op_prg_log_handle_create (
										OpC_Log_Category_Protocol,
										"TR",
										"Packets_Dropped",
										tr_proto_log_limit);

		tr_hub_link_drate_change_loghndl = op_prg_log_handle_create (
										OpC_Log_Category_Configuration,
										"TR",
										"Model_Configuration_Error",
										tr_conf_log_limit);

		}

	FOUT
	}

void
tr_notif_spawn_token_log_write (int ring_id, Objid node_objid)
	{
	char node_name [OMSC_HNAME_MAX_LEN];

	/** Generate a log message if more than one station 	**/
	/** connected to the same ring attempts to generate		**/
	/** token.												**/
	FIN (tr_notif_spawn_token_log_write (int, Objid));

	/* Get the name of the node */
	oms_tan_hname_get (node_objid, node_name);

 	/**	123456789_123456789_123456789_123456789_12		**/
	op_prg_log_entry_write (tr_config_warning_loghndl,
		"WARNING(S):\n"
		" More than one node connected to a ring \n"
		" has attempted to generate free tokens \n"
		" in the ring.							 \n"
		"\n"
		" RING ID   :\t[%d]\n"
		" NODE NAME :\t[%s]\n"
		"\n"
		"ACTION(S):\n"
		" Only the first request to spawn a token\n"
		" is honored. Subsequent requests are ignored.\n"
		"\n"
		"SUGGESTION(S):\n"
		" Change the Token Ring Spawn Station Offset\n"
		" attribute	so that only one node has the \n"
		" following setting:						\n"
		"\n"
		" [Ring Minimum Station Address - Offset = 0]\n"
		"\n",
		ring_id, node_name);

	FOUT;
	}


void 
tr_notif_propdel_error_log_write (Objid node_objid)
	{
	char node_name [OMSC_HNAME_MAX_LEN]	= "Unknown";

	/** Generate a log message when a the propogation delay	**/
	/** is less than the transmission delay.				**/
	FIN (tr_notif_propdel_error_log_write (<args>));

	/* Get the name of the node reporting this error	*/
	oms_tan_hname_get (node_objid, node_name);

	op_prg_log_entry_write (tr_config_error_loghndl,
		"ERROR(S):\n"
		" Token ring frame transmission time \n"
		" exceeds the ring latency.\n"
		" Ring Latency includes the individual Hop\n"
		" Propagation Delays and the station latency\n"
		"\n"
		" Node where detected :\t[%s]\n"
		"\n"
		"REASON(S):\n"
		" This node is connected to a token ring LAN\n"
		" emulating wide area span.\n" 
		"\n"
		"SUGGESTION(S):\n"
		" Modify the following Simulation Attributes:\n"
		" 	1. Reduce Hop Propagation Delay and \n"
	    "	2. Reduce Station Latency value\n"
		"\n",
		node_name);

	/* Terminate simulation */
	trnl_sim_terminate ();

	FOUT;

	}


void
tr_notif_hub_llm_log_write (Objid llm_objid)
	{
	char 	llm_name [OMSC_HNAME_MAX_LEN] = "Unknown";

	/** Generates a notification log message when a LAN 		**/
	/** is connected to a hub node. 							**/
	FIN (tr_notif_hub_llm_log_write (<args>));

	/* Get the name of the LAN and hub node				*/
	oms_tan_hname_get (llm_objid, llm_name);

	op_prg_log_entry_write (tr_config_error_loghndl,
		"ERROR(S):\n"
		" A LAN node has been found which is		\n"
		" directly connected to a token ring hub.	\n"
		"\n"
		"LAN node:\t<%s>\n"
		"\n"
		"REASON:\n"
		" The LAN nodes are designed to model an 	\n"
		" entire LAN, including hubs.				\n"
		"\n"
		"SUGGESTION(S):\n"
		" Valid devices that can be connected to a  \n"
		" LAN node are:								\n"
		"	1. Router								\n"
		"	2. Switch								\n"
		"	3. Bridge								\n"
		" 	4. Workstation or						\n"
		"	5. Server								\n"
		"\n",
		llm_name);

	/* Terminate the simulation							*/
	trnl_sim_terminate ();			

	FOUT;
	}

void
tr_notif_single_trgen_log_write (Objid node_objid)
	{
	char		node_name   [OMSC_HNAME_MAX_LEN] = "Unknown";

	/** generates a notification log message when only one		**/
	/** TR native station is detected in the network.			**/
	/** There should be atleast two native stations in a subnet	**/
	FIN (tr_notif_single_trgen_log_write (<args>));

	/* Get the name of the subnet and node names		*/
	oms_tan_hname_get (node_objid,   node_name);

	op_prg_log_entry_write (tr_config_error_loghndl,
		"ERROR(S):\n"
		" An OPNET subnet has been found that		\n"
		" contains a single TR station node.		\n"
		"\n"
		"Node  :\t<%s>\n"
		"\n"
		" TR stations are used to source and sink	\n"
		" data traffic without employing protocols	\n"
		" at the network layer (e.g. TCP, IP etc).	\n"
		"\n"
		" TR station nodes communicate ONLY with 	\n"
		" peer nodes. 								\n"
		"\n"
		"SUGGESTION(S):\n"
		" There should be AT LEAST TWO TR station \n"
		" nodes inside an OPNET subnet to facilitate\n"
		" communication.\n"
		"\n"
		" Add one (or more) TR station node(s) in	\n"
		" the subnet.								\n"
		"\n",
		node_name);

	/* Terminate the simulation							*/
	trnl_sim_terminate();

	FOUT;
	}


void
tr_notif_mode_change_log_write (int mode_change)
    {
    static  Boolean     log_message_written = OPC_FALSE;
    char from_mode[20], to_mode[20];
 
    /** Generates a notification log message when the TR        **/
    /** Operational Mode is changed from Switched to Shared     **/
    /** or vice-versa.                                          **/
    FIN (tr_notif_mode_change_log_write (int));
 
    if (log_message_written == OPC_FALSE)
        {
        log_message_written = OPC_TRUE;
 
        switch (mode_change)
            {
            case 1:
                {
                strcpy (from_mode, "Shared");
                strcpy (to_mode,   "Switched");
                break;
                }
            case 2:
                {
                strcpy (from_mode,  "Switched");
                strcpy (to_mode,    "Shared");
                break;
                }
            default:
                break;
            }
 
        op_prg_log_entry_write (tr_config_warning_loghndl,
            "WARNING(S):\n"
            " The TR Operational Mode is being          \n"
            " changed from \"%s\" mode to \"%s\" mode   \n"
            "\n"
            "REASON(S):\n"
            " This node is connected to a node which is \n"
            " operating in \"%s\" mode. Nodes that may  \n"
            " operate in \"Shared\" mode are Hubs, or   \n"
            " other stations sharing the media.         \n"
            "\n"
            "NOTE:\n"
            " The Operational mode is changed to        \n"
            " \"Shared\" mode when it is connected to a \n"
            " hub, which can operate in shared mode     \n"
            " only.                                     \n"
            "\n",
            from_mode, to_mode, to_mode);
        }
 
    FOUT;
    }

void
tr_notif_pkt_insertion_log_write (void)
	{
	/** Generates a notification log message to indicate that 	**/
	/** a packet is being destroyed after being unable to be	**/
	/** inserted in the MAC buffer								**/
	FIN (tr_notif_pkt_insertion_log_write (void));

	op_prg_log_entry_write (tr_pkt_drop_loghndl,
		"ERROR(S):\n"
		" TR MAC layer discarded frames due	\n"
		" to insufficient buffer capacity.		\n"
		"\n"
		"EFFECTS(S):\n"
		" This may lead to:						\n"
		"	- Application data loss				\n"
		"	- Higher Layer packet retransmissions\n"
		"\n"
		"SUGGESTIONS(S):\n"
		" 1. Reduce network load.				\n" 
		" 2. Increase buffer capacity by increasing\n"
		"    the sub-queue size of the token ring mac\n"
		"    module.							\n"
		"\n");
	FOUT;
	}

void
tr_notif_tim_exists_write (void)
	{
    static Boolean	log_message_written = OPC_FALSE;

    /**	Generates a notification log message to indicate that	**/
	/** Background Traffic won't affect the Token Ring.		    **/
	
    FIN (tr_notif_tim_exists_write ())

    if (log_message_written == OPC_FALSE)
		{
		/* Set flag to avaoid duplicate message generation.		*/
		log_message_written = OPC_TRUE;

		op_prg_log_entry_write (tr_results_warn_loghndl,
			"SYMPTOMS(S):\n"
			" Background Traffic not affecting\n"
			" Token Ring link delays, throughput, or\n"
			" utilization.\n"
			"\n"
			"CAUSES(S):\n"
			" Background Traffic is specified in this\n"
			" network, but Background Traffic is not able\n"
			" to affect delays, throughput, or\n"
			" utilization on Token Ring links.");
		}

    FOUT;
    }

void
tr_hub_link_drate_change_write (Objid link_objid, 
	double link_rate, double tr_hub_data_rate)
	{
	char				link_name [OMSC_HNAME_MAX_LEN];
	static Boolean		log_message_written = OPC_FALSE;

	/** Logs a message when one or more links connected to a	**/
	/** token ring hub is of a different data rate than others.	**/
	FIN (tr_hub_link_drate_change_write (Objid link_objid, 
		double link_rate, double tr_hub_data_rate));

	if (log_message_written == OPC_FALSE)
		{
		/* Set flag to avaoid duplicate message generation.     */
		log_message_written = OPC_TRUE;

		/* Create the link name. */
		oms_tan_hname_get (link_objid, link_name);
						 
		op_prg_log_entry_write (tr_hub_link_drate_change_loghndl, 
			"WARNING(S):\n"
			" The data rate of the following link:\n"
			"    %s\n"
			" connected to this node is set to:\n"
			"    %d bps\n"
			" This is different than data rate\n"
			" of the other links:\n"
			"    %d bps\n"
			"\n"
			"ACTION(S):\n"
			" The data rate is being changed to\n"
			" %d bps for all links\n"
			" connected to this node.\n"
			"\n"
			"NOTE:\n"
			" Links connected across ports of a\n"
			" token ring hub should operate at the\n"
			" same data rate.\n"
			"\n"
			" This message will not be repeated.\n",
			link_name, (int) link_rate, (int) tr_hub_data_rate, (int) tr_hub_data_rate);
		}
	
	FOUT;
	}

/* ---- (SECTION_ICP) Internally Callable Procedures ---- */

static void
trnl_sim_terminate (void)
	{
	/** Print an error message and exit the simulation. **/
	FIN (trinl_sim_terminate (void));

	op_sim_end (
		"An error has been detected by the TR model.",
		"Check the simulation log for details. If the simulation log was not",
		"enabled, rerun the simulation after enabling this feature in the",
		"Project/Simulation Editor.");

	FOUT;
	}

