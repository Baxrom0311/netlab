/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/pnni/pnni_rte_notif_log_support.ex.c (11972 bytes, 389 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/** pnni_rte_notif_log_support.ex.c				**/
/** PNNI Model Suite							**/
/**	Suite support package for simulation 		**/
/**	notification logging.						**/

/****************************************/
/*      Copyright (c) 1987-2008         */
/*      by OPNET Technologies, Inc.     */
/*      (A Delaware Corporation)        */
/*  7255 Woodmont Av., Suite 250       */
/*     Bethesda, MD 20814, U.S.A.       */
/*          All Rights Reserved.        */
/****************************************/

#define ATMC_EXPORT DLLEXPORT
#define PNNIC_EXPORT DLLEXPORT

/* Include directives.					   */
#include <pnni_rte_ptypes.h>

/* Simulation notification log handle.	   */
Log_Handle	pnni_conf_log_handle;

/* Protocol error notification log handles */
Log_Handle	pnni_prot_log_handle;


/* Macro definitions. 					   */
#define		PNNI_CONF_LOG_LIMIT	    "PNNI Configuration Log Message Limit"
#define		PNNI_PROTO_LOG_LIMIT	"PNNI Protocol Log Message Limit"
#define		PNNI_RESULTS_LOG_LIMIT	"PNNI Results Log Message Limit"
#define		PNNI_LOW_LEV_LOG_LIMIT	"PNNI Low-Level Log Message Limit"



/* Externally Callable Procedures.		   */
ATMC_EXPORT void
pnni_rte_notification_log_init (void)
    {
    int				pnni_conf_log_limit    = 64;
    int				pnni_proto_log_limit   = 128;
    int				pnni_low_lev_log_limit = 32;
    static Boolean	pnni_notif_log_initialized = OPC_FALSE;

    /**	Initializes handles used for simulation notification	**/
    /**	logging.  Creates a log handle for each distinct tuple	**/
    /**	(i.e., <Category, Class, Subclass>) -- these handles	**/
    /**	are later used by the PNNI models to log messages.		**/
    FIN (pnni_rte_notification_log_init ());

    /*	Create log handles if not already created.				*/
    if (pnni_notif_log_initialized == OPC_FALSE)
		{
		/* Set flag to prevent re-initialization.				*/
		pnni_notif_log_initialized = OPC_TRUE;

		/* If specified, obtain the values set for the maximum	*/
		/* number of log entries on a per "category" basis.		*/
		if (op_ima_sim_attr_exists (PNNI_CONF_LOG_LIMIT))
		    op_ima_sim_attr_get (OPC_IMA_INTEGER, PNNI_CONF_LOG_LIMIT, &pnni_conf_log_limit);
	
		if (op_ima_sim_attr_exists (PNNI_PROTO_LOG_LIMIT))
		    op_ima_sim_attr_get (OPC_IMA_INTEGER, PNNI_PROTO_LOG_LIMIT, &pnni_proto_log_limit);

		if (op_ima_sim_attr_exists (PNNI_LOW_LEV_LOG_LIMIT))
		    op_ima_sim_attr_get (OPC_IMA_INTEGER, PNNI_LOW_LEV_LOG_LIMIT, &pnni_low_lev_log_limit);

		
		/* Configuration related notification handles.			*/
		pnni_conf_log_handle = op_prg_log_handle_create (OpC_Log_Category_Configuration, 
	    							"PNNI", "Setup", pnni_conf_log_limit);
		
		/* Protocol error notification log handles.				*/
		pnni_prot_log_handle = op_prg_log_handle_create (OpC_Log_Category_Protocol, 
	    							"PNNI", "Routing Information", pnni_proto_log_limit);
	
		}
    FOUT;
    }

ATMC_EXPORT void
pnni_rte_no_route_to_dest_log_write (const char* dest_node_id_str, int qos_class, 
	AmsT_Traf_Parms* traf_params_ptr)
	{
	char	qos_string [5][10] = {"CBR", "RT_VBR", "NRT_VBR", "ABR", "UBR"};

	FIN (pnni_rte_no_route_to_dest_log_write (<args>));
		 
	op_prg_log_entry_write (pnni_conf_log_handle,
		"WARNING(S):\n"
		"Unable to reach destination NNI node with\n" 
		"address [%s].\n"
		"\n"	
		"Following are the traffic requirements of\n"
		"the calling node.\n"
		"\n"	
		"   Service Category          : %s\n"
		"\n"
		"   Requested PCR (Outgoing)  : %f Mbps\n"
		"                 (Incoming)  : %f Mbps\n"
		"   Requested SCR (Outgoing)  : %f Mbps\n"
		"                 (Incoming)  : %f Mbps\n"
		"   Requested MCR (Outgoing)  : %f Mbps\n"
		"                 (Incoming)  : %f Mbps\n"
		"\n"
		"REASON(S):\n"
		" 1. There might be no valid path to the destination node\n"
		"    due to failed links and nodes en route.\n"
		"\n"	
		" 2. The destination node might be configured to be a part\n"
		"    of a peer group whose LGN has connectivity to the\n"
		"    the LGN of calling node or calling node directly. However,\n"
		"    the destination node physically might not have connectivity.\n"
		"\n"
		" 3. Requested QoS service category might not be supported\n"
		"    by one of the links in the path including the last mile link.\n"
		"\n"	
		" 4. An invalid preferred DTL route which causes a route loop\n"
		"    may have been specified.\n"	
		"\n"
		"SUGGESTION(S):\n"
		" 1. Check for link connectivity to the destination node.\n"
		" 2. Check for supported traffic parameters on intermediate nodes.\n"
		"\n",
		dest_node_id_str, 
		qos_string [qos_class],
		traf_params_ptr->out_pcr * AMSC_ATM_CELL_SIZE * 1.0e-6,
		traf_params_ptr->in_pcr  * AMSC_ATM_CELL_SIZE * 1.0e-6,
		traf_params_ptr->out_scr * AMSC_ATM_CELL_SIZE * 1.0e-6,
		traf_params_ptr->in_scr  * AMSC_ATM_CELL_SIZE * 1.0e-6,
		traf_params_ptr->out_mcr * AMSC_ATM_CELL_SIZE * 1.0e-6,
		traf_params_ptr->in_mcr  * AMSC_ATM_CELL_SIZE * 1.0e-6);
		 
	FOUT;
	}

ATMC_EXPORT void
pnni_rte_no_optimized_route_to_dest_log_write (int qos_class, AmsT_QoS_Parms* qos_params_ptr, 
	const char* dest_node_id_str, double cdv_cost, double ctd_cost)
	{
	char	qos_string [5][10] = {"CBR", "RT_VBR", "NRT_VBR", "ABR", "UBR"};
	
	FIN (pnni_rte_no_optimized_route_to_dest_log_write (<args>));
	
	op_prg_log_entry_write (pnni_prot_log_handle,
		"ERROR (S):\n"
		"Unable to find a route to the destination node\n"
		"with [%s] service category, optimized on following\n"
		"Qos parameters requested by the calling node.\n"
		"\n"
		"	Cell Transfer Delay  (Outgoing): %f msec\n"
		"	Cell Transfer Delay  (Incoming): %f msec\n"			
		"	Cell Delay Variation (Outgoing): %f msec\n"
		"	Cell Delay Variation (Incoming): %f msec\n"			
		"\n"
		"The destination NNI node address is [%s].\n"
		"\n"
		"Path selected by PNNI has following properties:\n"
		"\n"
		"  	Total Cell Transfer Delay	: %f msec\n"
		"  	Total Cell Delay Variation  : %f msec\n"
		"\n"
		"REASON (S):\n"
		"The maxCTD and ppCDV of the traffic contract should \n"
		"be greater than or equal to the total CTD and CDV\n"
		"respectively of the minimum cost path to the destination.\n"
		"\n"	
		" SUGGESTION (S):\n"
		" 1. Increase the values of maxCTD and ppCDV QoS Parameters\n"
		"    in the traffic contract on the calling node.\n"
		" 2. Decrease the values of maxCTD and ppCDV QoS Parameters\n"
		"    in the Port Buffer Configuration of the intermediate nodes.\n"
		"\n",
		qos_string [qos_class],
		qos_params_ptr->out_maxCTD, qos_params_ptr->in_maxCTD,
		qos_params_ptr->out_ppCDV, qos_params_ptr->in_ppCDV,
		dest_node_id_str,
		ctd_cost, cdv_cost);
	
	FOUT;			
	}

ATMC_EXPORT void
pnni_rte_gcac_failure_log_write (const char* src_node_str, const char* dest_node_str)
	{
	FIN (pnni_rte_gcac_failure_log_write (<args>));
	
	if (src_node_str == OPC_NIL)
		{
		src_node_str = "Unknown";
		}
	
	if (dest_node_str == OPC_NIL)
		{
		dest_node_str = "Unknown";
		}
	
	op_prg_log_entry_write (pnni_prot_log_handle,
		"ERROR (S):\n"
		"G-CAC failed for the link from\n" 
		"node [%s] to [%s].\n"	
		"\n"
		"REASON (S):\n"
		"	1. One of the nodes is not enabled or\n"
		"	2. The link connecting those nodes is inactive or \n"
		"	3. The gcac algorithm failed.\n"	
		"\n",
		src_node_str,
		dest_node_str);
	
	FOUT;
	}

ATMC_EXPORT void
pnni_rte_dtl_build_failure_log_write (const char* msg)
	{
	FIN (pnni_rte_dtl_build_failure_log_write (msg));
	
	op_prg_log_entry_write (pnni_prot_log_handle,
		"ERROR (S):\n"
		"Unable to construct designated transit list as\n"
		"%s.\n"	
		"\n", msg);
	
	FOUT;
	}

PNNIC_EXPORT void
pnni_rte_crankback_received_log_write (int call_ref, int cause_value)
	{
	char	cause_string [128];
	
	/* Print a log message when a crankback is received */
	FIN (pnni_rte_crankback_received_log_write (call_ref, cause_value));
	
	pnni_rte_crankback_cause_to_string (cause_value, cause_string);
	
	op_prg_log_entry_write (pnni_conf_log_handle,
		"WARNING:\n"
		"Crankback received from call with reference # = %d\n"
		"\n"
		"CAUSE: %s\n",
		call_ref, cause_string);
	
	FOUT;
	}

PNNIC_EXPORT void
pnni_rte_crankback_log_write (const char* dest_node_id_str, int qos_class, 
									 AmsT_Traf_Parms* traf_params_ptr, int cause_value)
	{
	char	qos_string [5][10] = {"CBR", "RT_VBR", "NRT_VBR", "ABR", "UBR"};
	char	cause_string [128];

	FIN (pnni_rte_crankback_begin_log_write (<args>));
	
	/* Create a message explaining the cause for crankback */
	pnni_rte_crankback_cause_to_string (cause_value, cause_string);
		 
	op_prg_log_entry_write (pnni_conf_log_handle,
		"WARNING(S):\n"
		"Unable to reach destination NNI node with\n" 
		"address [%s].\n"
		"\n"	
		"Following are the traffic requirements of\n"
		"the calling node.\n"
		"\n"	
		"   Service Category          : %s\n"
		"\n"
		"   Requested PCR (Outgoing)  : %f Mbps\n"
		"                 (Incoming)  : %f Mbps\n"
		"   Requested SCR (Outgoing)  : %f Mbps\n"
		"                 (Incoming)  : %f Mbps\n"
		"   Requested MCR (Outgoing)  : %f Mbps\n"
		"                 (Incoming)  : %f Mbps\n"
		"\n"
		"REASON(S): %s\n"		
		"\n"
		"SUGGESTION(S):\n"
		" 1. Check for link connectivity to the destination node.\n"
		" 2. Check for supported traffic parameters on intermediate nodes.\n"
		"\n",
		dest_node_id_str, 
		qos_string [qos_class],
		traf_params_ptr->out_pcr * AMSC_ATM_CELL_SIZE * 1.0e-6,
		traf_params_ptr->in_pcr  * AMSC_ATM_CELL_SIZE * 1.0e-6,
		traf_params_ptr->out_scr * AMSC_ATM_CELL_SIZE * 1.0e-6,
		traf_params_ptr->in_scr  * AMSC_ATM_CELL_SIZE * 1.0e-6,
		traf_params_ptr->out_mcr * AMSC_ATM_CELL_SIZE * 1.0e-6,
		traf_params_ptr->in_mcr  * AMSC_ATM_CELL_SIZE * 1.0e-6,
		cause_string);
		 
	FOUT;
	}

PNNIC_EXPORT void
pnni_rte_crankback_cause_to_string (int cause_value, char* disp_string)
	{
	/** This procedure converts a crankback cause value to a string value. **/
	FIN (ams_atm_release_cause_to_string (cause_value, disp_string));

	switch (cause_value)
		{
		case PNNIC_CRANKBACK_NO_ROUTE:
			{
			strcpy (disp_string, "No route from source to destination");
			break;
			}

		case PNNIC_CRANKBACK_DEST_UNREACHABLE:
			{
			strcpy (disp_string, "Destination is unreachable from this node");
			break;
			}

		case PNNIC_CRANKBACK_USER_CELL_RATE_NA:
			{
			strcpy (disp_string, "User cell rate unavailable");
			break;
			}	   

		default:
			{
			sprintf (disp_string, "Unknown value (%d)", cause_value);
			break;
			}
		}
	
	FOUT;
	}


PNNIC_EXPORT void
pnni_rte_hello_sim_eff_enabled_log_write (void)
	{
	/** PNNI Hello Efficiency Mode is enabled	**/
	/** when there is a failure					**/
	FIN (pnni_rte_hello_sim_eff_enabled_log_write (<args>));
	
	op_prg_log_entry_write (pnni_conf_log_handle,
		"SYMPTOM(S):\n"
		"A failure has occurred in the network.\n"
		"However, the PNNI Hello Stop Time attribute\n"
		"has a value less than the time of failure.\n"
		"The failure will not be detected by the\n"
		"routing protocol.\n"
		"\n"
		"REASON(S):\n"
		"There will be no hello updates after the\n"
		"time (in seconds) specified by the attribute\n"
		"PNNI Hello Stop Time.\n"
		"\n"
		"SUGGESTION(S):\n"
		"Set this attribute to Disabled so that there\n"
		"are routing updates for the entire simulation.\n");
	
	FOUT;
	}

PNNIC_EXPORT void
pnni_rte_load_bal_scheme_unsupported_log_write (void)
	{
	static Boolean first_time = OPC_TRUE;
	FIN (pnni_rte_load_bal_scheme_unsupported_log_write ());
	
	if (first_time)
		{
		op_prg_log_entry_write (pnni_conf_log_handle,
			"WARNING:\n"
			"Load balancing scheme is being changed to\n"
		    "\"Random Uniform\"."
			"\n"
			"REASON(S):\n"
			"There is at least one node in the network \n"
			"configured with a load balancing technique that \n"
			"is not currently supported by Discrete Event \n"
		   	"Simulation. The load balancing technique on \n"
			"these nodes will be set to Random. \n"
			"\n"
			"Note:\n"
			"- Discrete Event Simulation currently supports \n"
			"  Random and Widest Path techniques only. \n"
			"- This message will appear only once for all nodes. \n");

		first_time = OPC_FALSE;
		}

	FOUT;
	}
