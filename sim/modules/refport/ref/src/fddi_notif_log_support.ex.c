/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/fddi/fddi_notif_log_support.ex.c (15850 bytes, 568 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/** fddi_notif_log_support.ex.c					**/
/** FDDI Model Suite support package for		**/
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
#include "fddi_notif_log_support.h"

/** Global data.				**/

/* Log handles for model configuration messages.	*/ 
Log_Handle				fddi_config_error_loghndl;
Log_Handle				fddi_config_warning_loghndl;

/* Log handles for protocol event messages.			*/
Log_Handle				fddi_prot_error_loghndl;
Log_Handle				fddi_prot_warning_loghndl;

/* Log handles for messages indicating unexpected	*/
/* results.											*/
Log_Handle				fddi_results_warn_loghndl;

/* Log Handle for messages indicating loss of data  */
Log_Handle				fddi_pkt_drop_loghndl;

/* ---- Externally Callable Procedures ---- */
void
fddi_notif_log_handles_init (void)
	{
    static Boolean	fddi_notif_log_handles_init = OPC_FALSE;
	int				fddi_conf_log_limit			= 25;
	int				fddi_proto_log_limit		= 25;
	int				fddi_results_log_limit		= 25;	

	/** This function initializes Log_Handle global vars. and as	**/
	/** a result sets up <Category, Class, Subclass> tuple instances**/
	/** that will be used to output messages to the simulation log	**/
	/** by the FDDI process model.									**/
	FIN (fddi_notif_log_handles_init (void))

	if (fddi_notif_log_handles_init == OPC_FALSE)
		{
		/* If present, obtain the values set for the maximum	*/
		/* number of log entries on a per "category" basis.		*/
		if (op_ima_sim_attr_exists (FDDIC_CONF_LOG_LIMIT))
			{
			op_ima_sim_attr_get (
				OPC_IMA_INTEGER, FDDIC_CONF_LOG_LIMIT, &fddi_conf_log_limit);
	   	 	}

		if (op_ima_sim_attr_exists (FDDIC_PROTO_LOG_LIMIT))
		    {
			op_ima_sim_attr_get (
				OPC_IMA_INTEGER, FDDIC_PROTO_LOG_LIMIT, &fddi_proto_log_limit);
	    	}

		if (op_ima_sim_attr_exists (FDDIC_RESULTS_LOG_LIMIT))
			{
			op_ima_sim_attr_get (
				OPC_IMA_INTEGER, FDDIC_CONF_LOG_LIMIT, &fddi_results_log_limit);
			}

		/* Initialize the log handle placeholders.			*/
		fddi_prot_error_loghndl		= op_prg_log_handle_create (
										OpC_Log_Category_Protocol,
										"FDDI",
										"Protocol_Error",
										fddi_proto_log_limit);

		fddi_prot_warning_loghndl		= op_prg_log_handle_create (
										OpC_Log_Category_Protocol,
										"FDDI",
										"Protocol_Warning",
										fddi_proto_log_limit);

		fddi_config_error_loghndl		= op_prg_log_handle_create (
										OpC_Log_Category_Configuration,
										"FDDI",
										"Model_Configuration_Error",
										fddi_conf_log_limit);

		fddi_config_warning_loghndl	= op_prg_log_handle_create (
										OpC_Log_Category_Configuration,
										"FDDI",
										"Model_Configuration_Warning",
										fddi_conf_log_limit);

		fddi_results_warn_loghndl		= op_prg_log_handle_create (
										OpC_Log_Category_Results,
										"FDDI",
										"Unexpected_Results",
										fddi_results_log_limit);

		fddi_pkt_drop_loghndl	 		= op_prg_log_handle_create (
										OpC_Log_Category_Protocol,
										"FDDI",
										"Packet Drop",
										fddi_proto_log_limit);

		fddi_notif_log_handles_init = OPC_TRUE;

		}

	FOUT
	}

void
fddi_notif_diff_ringid_log_write (int new_ring_id, int old_ring_id)
	{
	/** Generates a log message when the custom settings		**/
	/** for ring-id are overrided. It is overrided if two 		**/
	/** different nodes connected to the same ring are set		**/
	/** to different ring-ids.									**/
	FIN (fddi_notif_diff_ringid_log_write (<args>));

	op_prg_log_entry_write (fddi_config_warning_loghndl,
		"WARNING(S):\n"
		" Discrepancy in ring-id settings in the\n"
		" nodes connected to ring <%d>.			\n"
		"\n"
		"REASON(S):\n"
		" All the nodes connected to a ring		\n"
		" should have the same ring-id number.	\n"
		"\n"
		"ACTION(S):\n"
		" A default value of <%d> is being set 	\n"
		" for all the nodes connected to this 	\n"
		" ring.									\n"
		"\n",
		old_ring_id, new_ring_id);
	
	FOUT;
	}


void
fddi_notif_sync_bandwidth_error_log_write (double sync_bw, int ring_id) 
	{
	/** Generates a log message if the synchronous bandwidth	**/
	/** setting exceeds 1.										**/
	FIN (fddi_notif_sync_bandwidth_error_log_write (<args>));

	op_prg_log_entry_write (fddi_config_warning_loghndl,
		"WARNING(S):\n"
		" The sum of FDDI Synchronous Bandwidth     \n"
		" request by all the nodes connected to ring\n"
		" ID <%d> exceeds total allowable bandwidth.\n"
		"\n"
		"REASON(S):\n"
		" Total Synchronous Bandwidth cannot exceed\n"
		" 100%%.									\n"
		"\n"
		"ACTION(S):\n"
		" A default value of %3.0f%% is being set to\n"
		" \"FDDI Synchronous Bandwidth\" for		\n"
		" all the nodes connected to this ring.		\n"
		"\n"
		" It ensures equal share to all the nodes	\n"
		" connected to this ring.					\n"
		" This value overrides all static settings  \n"
		" made by the user.                         \n"
		"\n",
		ring_id, sync_bw*100);
	
	FOUT;
	}


void 
fddi_notif_ttrt_error_log_write (double ttrt_value, int cause_value)
	{
	
	/** This is an extract from the book						**/
	/** 	TITLE  : FDDI - Technology and Applications			**/
	/** 	AUTHORS: Mirchandani and Khanna						**/
	/**		ISBN   : 0-471-55896-6								**/
	/**															**/
	/** Generate  a notification log message when the			**/
	/** TTRT value is less than the sum of 						**/
	/** 	1. Total Synchronous Allocation						**/
	/**		2. Maximum Access Delay of largest FDDI ring		**/
	/** 	3. Transmission time for the largest frame			**/
	/**	OR if **/	
	/** TTRT is not in the following range						**/
	/** 		T_min (4ms) < TTRT < T_max (165 ms)				**/
	
	FIN (fddi_notif_ttrt_error_log_write(<args>));

	switch (cause_value)
		{
		case 1:
			{
			op_prg_log_entry_write (fddi_config_error_loghndl,
				"ERROR(S):\n"
				" TTRT should be between 4 msecs and\n"
				" 165 msecs.						\n"
				" This node detected a TTRT value of\n"
				" <%f> msecs.						\n"	
				"\n"
				"REASON(S):\n"
				" 1. A minimum value of 4 msecs will\n"
				"    ensure that the MAC TRT timer will\n"
				"    not expire prematurely for a\n"
				"    maximum-length ring. It also ensures\n"
				"    that the token rotates quickly and\n"
				"    all stations will get a chance to\n"
				"    to transmit often.\n"
				" 2. A maximum value of 165 msecs will\n"
				"    be used to recover the ring when a\n"
				"    a fault is suspected. High Values\n"
				"    also increases network utilization\n"
				"    but may substantially increase\n"
				"    network access delays under heavy\n"
				"    load.\n"
				"\n"
				"SUGGESTION(S):\n"
				" Change the value of FDDI node attribute\n"
				" \"FDDI Requested TTRT\" value to comply\n"
				" to the allowed range of values. \n"
				"\n",
				ttrt_value*1000);
			break;
			}

		case 2:
			{
			op_prg_log_entry_write (fddi_config_error_loghndl,
				"ERROR(S):\n"
				" TTRT value <%f> should be greater than the\n"
				" sum of the total synchronous bandwidth,\n"
				" maximum frame transmission time and 	 \n"
				" total ring latency.					 \n"
				"\n"
				"SUGGESTION(S):\n"
				" Modify the following Simulation Attributes:\n"
				"	1. Reduce Station Latency value.\n"
				"      Default value is 100 nanoseconds.\n"
				"   2. Reduce Propagation Delay value.\n"
				"	   Default value is 3.3 microseconds.\n"
				"\n"
				" Check the Packet size or IP MTU size Attribute:\n"
				"   3. Verify the size of the frame size.\n"
				"      Default setting is 4500 bytes at	\n"
				"      100Mbps.					        \n"
				"\n",
				ttrt_value);
			break;
			}
		}

	/* Terminate simulation */
	fddinl_sim_terminate ();

	FOUT;
	}



void
fddi_notif_hub_llm_log_write (Objid llm_objid)
	{
	char 	llm_name [OMSC_HNAME_MAX_LEN] = "Unknown";

	/** Generates a notification log message when a LAN 		**/
	/** is connected to a hub node. 							**/
	FIN (fddi_notif_hub_llm_log_write (<args>));

	/* Get the name of the LAN and hub node				*/
	oms_tan_hname_get (llm_objid, llm_name);

	op_prg_log_entry_write (fddi_config_error_loghndl,
		"ERROR(S):\n"
		" A LAN node has been found which is		\n"
		" directly connected to a fddi hub.			\n"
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
	fddinl_sim_terminate ();			

	FOUT;
	}

void
fddi_notif_single_fddigen_log_write (Objid node_objid)
	{
	char		node_name   [OMSC_HNAME_MAX_LEN] = "Unknown";

	/** generates a notification log message when only one		**/
	/** FDDI native station is detected in the network.			**/
	/** There should be atleast two native stations in a subnet	**/
	FIN (fddi_notif_single_fddigen_log_write (<args>));

	/* Get the name of the subnet and node names		*/
	oms_tan_hname_get (node_objid,   node_name);

	op_prg_log_entry_write (fddi_config_error_loghndl,
		"ERROR(S):\n"
		" An OPNET subnet has been found that		\n"
		" contains a single FDDI station node.		\n"
		"\n"
		"Node  :\t<%s>\n"
		"\n"
		" FDDI stations are used to source and sink	\n"
		" data traffic without employing protocols	\n"
		" at the network layer (e.g. TCP, IP etc).	\n"
		"\n"
		" FDDI station nodes communicate ONLY with 	\n"
		" peer nodes. 								\n"
		"\n"
		"SUGGESTION(S):\n"
		" There should be AT LEAST TWO FDDI station \n"
		" nodes inside an OPNET subnet to facilitate\n"
		" communication.\n"
		"\n"
		" Add one (or more) FDDI station node(s) in	\n"
		" the subnet.								\n"
		"\n",
		node_name);

	/* Terminate the simulation							*/
	fddinl_sim_terminate();

	FOUT;
	}


void
fddi_notif_mode_change_log_write (int mode_change)
	{
	static  Boolean     log_message_written = OPC_FALSE;
	char 				from_mode[20], to_mode[20];

	/** Generates a notification log message when the FDDI		**/
	/** Operational Mode is changed from Switched to Shared		**/
	/** or vice-versa.											**/
	FIN (fddi_notif_mode_change_log_write (int));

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

		op_prg_log_entry_write (fddi_config_warning_loghndl,
			"WARNING(S):\n"
			" The FDDI Operational Mode is being		\n"
			" changed from \"%s\" mode to \"%s\" mode.	\n"
			"\n"
			"REASON(S):\n"
			" This node is connected to a node which is \n"
			" operating in \"%s\" mode. Nodes that may  \n"
			" operate in \"Shared\" mode are Hubs, or   \n"
			" other stations sharing the media.         \n"
			"\n"
			"NOTE:\n"
			" The Operational mode is changed to 		\n"
			" \"Shared\" mode when it is connected to a \n"
			" hub, which can operate in shared mode		\n" 
			" only.										\n"
			"\n"
			" This message will not be repeated.		\n"
			"\n",
			from_mode, to_mode, to_mode);
		}

	FOUT;
	}

void
fddi_notif_treq_minimum_log_write (int ring_id, double topr_value)
	{
	/** Generates a notification log message to indicate that 	**/
	/** the T_Opr value will be set to the minimum of custom	**/ 
	/** TReq settings, if they are different.					**/
	FIN (fddi_notif_treq_minimum_log_write (void));

	op_prg_log_entry_write (fddi_config_warning_loghndl,
		"WARNING(S):\n"
		" Different values were detected for \"FDDI \n"
		" Requested TTRT\" attribute for the 		\n"
		" nodes connected to a single ring with 	\n"
		" RING ID <%d>.								\n"
		"\n"
		"ACTION(S):\n"
		" The operative value (T_Opr) of TTRT 		\n"
		" is being set to <%f> msecs for all the 	\n"
		" nodes connected to this ring.				\n"
		"\n"
		" This is the minimum and negotiated  		\n"
		" value among all nodes connected to this 	\n"
		" ring.										\n"
		"\n",
		ring_id, topr_value);

	FOUT;
	}


void
fddi_notif_pkt_insertion_log_write (void)
	{
	/** Generates a notification log message to indicate that 	**/
	/** a packet is being destroyed after being unable to be	**/
	/** inserted in the MAC buffer								**/
	FIN (fddi_notif_pkt_insertion_log_write (void));

 	/**	123456789_123456789_123456789_123456789_12		**/
	op_prg_log_entry_write (fddi_pkt_drop_loghndl,
		"ERROR(S):\n"
		" FDDI MAC layer discarded frames due	\n"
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
		"    the queue size of the fddi mac module\n"
		"    in this node.						\n"
		"\n");
	FOUT;
	}

void
fddi_notif_tim_exists_write (void)
	{
    static Boolean	log_message_written = OPC_FALSE;

    /**	Generates a notification log message to indicate that	**/
	/** Background Traffic won't affect the FDDI.				**/
	
    FIN (fddi_notif_tim_exists_write ())

    if (log_message_written == OPC_FALSE)
		{
		/* Set flag to avaoid duplicate message generaion.		*/
		log_message_written = OPC_TRUE;

	 /**	 123456789_123456789_123456789_123456789_12		**/
		op_prg_log_entry_write (fddi_results_warn_loghndl,
			"SYMPTOMS(S):\n"
			" Background Traffic not affecting\n"
			" FDDI link delays, throughput, or\n"
			" utilization.\n"
			"\n"
			"CAUSES(S):\n"
			" Background Traffic is specified in this\n"
			" network, but Background Traffic is unable\n"
			" to affect delays, throughput, or\n"
			" utilization on FDDI links.");
		}

    FOUT;
    }


void
fddinl_cfgerr_nohub (Objid src_node, Objid neighbor_node)
	{
	char		src_node_name [OMSC_HNAME_MAX_LEN] = "Unknown";
	char		neighbor_node_name [OMSC_HNAME_MAX_LEN] = "Unknown";

	/** Description of the condition flagged by this	**/
	/** notification log message.						**/
	FIN (fddinl_cfgerr_nohub (src_node, neighbor_node))

	/*
	 * Map the input object IDs to the corresponding
	 * node names.
	 */
	oms_tan_hname_get (src_node, src_node_name);

	oms_tan_hname_get (neighbor_node, neighbor_node_name);

	op_prg_log_entry_write (
		fddi_config_error_loghndl,
	/*	123456789_123456789_123456789_123456789_12	*/
		"ERROR(S):\n"
		"The FDDI model in the node:\n"
		"[%s]\n"
		"has been set up to operate in \"Hub\"\n"
		"mode. However, the node that it is\n"
		"connected to is NOT a FDDI hub. The\n"
		"(non-hub) neighbor node in question is:\n"
		"[%s]\n"
		"\n"
	/*	123456789_123456789_123456789_123456789_12	*/
		"POSSIBLE CAUSE(S):\n"
		"Same as above.\n"
		"\n"
	/*	123456789_123456789_123456789_123456789_12	*/
		"SUGGESTIONS:\n"
		"1. Make sure that all FDDI based nodes\n"
		"   whose \"FDDI Connection Type\"\n"
		"   attribute is set to \"Hub\" are\n"
		"   connected (first) to FDDI hub nodes.\n"
		"\n",
		src_node_name, neighbor_node_name);

	/* Terminate the simulation. */
	fddinl_sim_terminate ();

	FOUT
	}

void
fddinl_sim_terminate (void)
	{
	/** Print an error message and exit the simulation. **/
	FIN (fddinl_sim_terminate (void));

	op_sim_end (
		"An error has been detected by the FDDI model.",
		"Check the simulation log for details. If the simulation log was not",
		"enabled, rerun the simulation after enabling this feature in the",
		"Project/Simulation Editor.");

	FOUT;
	}

/* ---- (SECTION_ICP) Internally Callable Procedures ---- */
