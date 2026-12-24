/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/atm/ams_atm_notif_log_support_v2.ex.c (62847 bytes, 1964 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/** atm_notif_log_support.ex.c					**/
/** ATM Model Suite								**/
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
#include "oms_tan.h"
#include "ams_interfaces_v2.h"
#include "ams_atm_interfaces_v3.h"

/** Global data.						**/

/* Simulation notification log handle.			*/
Log_Handle	atm_conf_log_handle;
Log_Handle	atm_invalid_dest_conf_log_handle;
Log_Handle  atm_bgutil_pvc_conf_log_handle;
Log_Handle  atm_svc_disabled_log_handle;
Log_Handle	atm_duplicate_vc_log_handle;
Log_Handle	atm_feedback_log_handle;

/* Protocol error notification log handles.		*/
Log_Handle	atm_prot_log_handle;
Log_Handle	atm_cell_loss_log_handle;
Log_Handle	atm_UPC_cell_loss_log_handle;
Log_Handle	atm_buff_overflow_cell_loss_log_handle;

/* Results-oriented error notification log handles.	*/
Log_Handle	atm_results_log_handle;
Log_Handle  atm_butil_conn_log_handle;

/* Handle to SSCOP releated log messages			*/
Log_Handle	atm_sscop_log_handle;

/* Macro definitions. */
#define		ATMC_CONF_LOG_LIMIT	"ATM Configuration Log Message Limit"
#define		ATMC_PROTO_LOG_LIMIT	"ATM Protocol Log Message Limit"
#define		ATMC_RESULTS_LOG_LIMIT	"ATM Results Log Message Limit"
#define		ATMC_LOW_LEV_LOG_LIMIT	"ATM Low-Level Log Message Limit"

/* Externally Callable Procedures.	*/
ATMC_EXPORT void
ams_atm_notification_log_init (void)
    {
    int				atm_conf_log_limit    = 64;
    int				atm_proto_log_limit   = 128;
    int				atm_results_log_limit = 128;
    int				atm_low_lev_log_limit = 32;
    static Boolean	atm_notif_log_initialized = OPC_FALSE;

    /**	Initializes handles used for simulation notification	**/
    /**	logging.  Creates a log handle for each distinct tuple	**/
    /**	(i.e., <Category, Class, Subclass>) -- these handles	**/
    /**	are later used by the ATM  models to log messages.		**/
    FIN (atm_notification_log_init ());

    /*	Create log handles if not already created.				*/
    if (atm_notif_log_initialized == OPC_FALSE)
		{
		/* Set flag to prevent re-initialization.				*/
		atm_notif_log_initialized = OPC_TRUE;

		/* If specified, obtain the values set for the maximum	*/
		/* number of log entries on a per "category" basis.		*/
		if (op_ima_sim_attr_exists (ATMC_CONF_LOG_LIMIT))
		    op_ima_sim_attr_get (OPC_IMA_INTEGER, ATMC_CONF_LOG_LIMIT, &atm_conf_log_limit);
	
		if (op_ima_sim_attr_exists (ATMC_PROTO_LOG_LIMIT))
		    op_ima_sim_attr_get (OPC_IMA_INTEGER, ATMC_PROTO_LOG_LIMIT, &atm_proto_log_limit);
	
		if (op_ima_sim_attr_exists (ATMC_RESULTS_LOG_LIMIT))
		    op_ima_sim_attr_get (OPC_IMA_INTEGER, ATMC_RESULTS_LOG_LIMIT, &atm_results_log_limit);
	
		if (op_ima_sim_attr_exists (ATMC_LOW_LEV_LOG_LIMIT))
		    op_ima_sim_attr_get (OPC_IMA_INTEGER, ATMC_LOW_LEV_LOG_LIMIT, &atm_low_lev_log_limit);
	
		/* Configuration related notification handles.			*/
		atm_conf_log_handle = op_prg_log_handle_create (OpC_Log_Category_Configuration, 
	    							"ATM", "Setup", atm_conf_log_limit);

		atm_invalid_dest_conf_log_handle = op_prg_log_handle_create (OpC_Log_Category_Configuration, 
	    							"ATM", "Call Setup", atm_conf_log_limit);

		atm_bgutil_pvc_conf_log_handle = op_prg_log_handle_create (OpC_Log_Category_Configuration, 
					"ATM", "Bkgrnd Traffic", atm_conf_log_limit);
		
		atm_svc_disabled_log_handle = op_prg_log_handle_create (OpC_Log_Category_Configuration, 
					"ATM", "Call Setup", atm_conf_log_limit);
				
		atm_duplicate_vc_log_handle = op_prg_log_handle_create (OpC_Log_Category_Configuration, 
					"ATM", "Call Setup", atm_conf_log_limit);
		
		atm_feedback_log_handle = op_prg_log_handle_create (OpC_Log_Category_Configuration, 
					"ATM", "Feedback", atm_conf_log_limit);
	
		/* Protocol error notification log handles.				*/
		atm_prot_log_handle = op_prg_log_handle_create (OpC_Log_Category_Protocol, 
	    							"ATM", "Call_Admission", atm_proto_log_limit);
		
		atm_cell_loss_log_handle = op_prg_log_handle_create (OpC_Log_Category_Protocol, 
	    							"ATM", "Cell Loss", atm_proto_log_limit);

		atm_UPC_cell_loss_log_handle = op_prg_log_handle_create (OpC_Log_Category_Protocol, 
	    							"ATM", " UPC Cell Loss", atm_proto_log_limit);

		atm_buff_overflow_cell_loss_log_handle = op_prg_log_handle_create (OpC_Log_Category_Protocol, 
	    							"ATM", " Buffer Cell Loss", atm_proto_log_limit);
	
		/* Results-oriented error notification log handles.		*/
		atm_results_log_handle = op_prg_log_handle_create (OpC_Log_Category_Results, 
	    							"ATM", "No_Results", atm_results_log_limit);
		
		atm_butil_conn_log_handle = op_prg_log_handle_create (OpC_Log_Category_Results,
					"ATM", "Bkgrnd Util", atm_conf_log_limit);

		/* SSCOP releted log handles							*/
		atm_sscop_log_handle  = op_prg_log_handle_create (OpC_Log_Category_Protocol,
									"ATM", "SSCOP", atm_proto_log_limit);
		}

    FOUT;
    }

ATMC_EXPORT void
ams_atm_missing_spvx_conf_log_write ()
	{
	/** This function writes an error log message 	**/
	/** about a missing ATM SPVX Configuration node.**/
	/** Such a node is needed if there are any      **/
	/** demands corresponding to ATM VCs to be      **/
	/** parsed. 									**/
	FIN (ams_atm_missing_spvx_conf_log_write ());
	
	/* Write the log */
	op_prg_log_entry_write (atm_conf_log_handle, 
		"ERROR(S):\n"
		"The ATM VCs defined in this network are \n"
		"ignored. 								 \n"
		"\n"
		"CAUSE(S):\n"
		"No ATM SPVX Configuration Object is part  \n"
		"of this network model. At least one ATM   \n"
		"SPVX Configuration node is required.      \n"	
		"\n"
		"SUGGESTION(S):\n"
		"The ATM SPVX Configuration Object can be  \n"
		"found in the atm palette. Make sure one   \n"
		"such node is part of your network model.  \n"	
		"\n"
		); 	
		
	FOUT;
	}



ATMC_EXPORT void
ams_atm_port_number_mismatch_log_write ()
	{
	/** This function writes a generic log message 		**/
	/** to inform about the possibility of statistics	**/
	/** not being collected due to mismatch in the port	**/
	/** numbers and ATM port numbers while using simplex**/
	/** links											**/
	FIN (ams_atm_port_number_mismatch_log_write ());

	/* Write the log				*/
	op_prg_log_entry_write (atm_results_log_handle,
		"SYMPTOM(S):\n"
		" No results collected for the dimensioned	   \n"
		" statistic \'ATM Queue Length\'.              \n"
		"\n"
		"REASON(S):\n"
		" 1. ATM Simplex Links are used in the network.\n"
		" 2. The physical port numbers might be        \n"
		" different for a particular simplex TX-RX pair\n" 
		" 	Example:\n"
		"     Outgoing Simplex Link: Port # 3          \n"
		"     Incoming Simplex Link: Port # 2          \n"
		"\n"
		"SUGGESTION(S):\n"
		" Use Link Interfaces utility to verify if the \n"
		" port numbers match for a simplex link pair at\n"
		" a given node.                                \n"
		"\n"
		"OPNET-MODELER USERS:						   \n"
		" Change the port numbers on the links.		   \n"
		"\n"
		"OPNET-PLANNER USERS:						   \n"
		" Recreate the links and ensure that the port  \n"
		" numbers match.                               \n"
		"\n"
		"NOTE1: This message will not be repeated.	   \n"
		"\n");
	FOUT;
	}


ATMC_EXPORT void
ams_atm_no_epd_ppd_support_for_bgutil_log_write (int qos_class)
	{
	char    qos_class_string[256];
	
	/** This function writes a log notifying that EDP/PPD	**/
	/** is not supported for queues with background traffic.**/
	FIN (ams_atm_no_epd_ppd_support_for_bgutil_log_write (qos_class));

	/* Obtain the QoS class name */
	ams_qos_class_index_to_string_convert (qos_class, qos_class_string);

	/* Write the log */
	op_prg_log_entry_write (atm_cell_loss_log_handle,
		"WARNING(S):\n"
		" Background traffic has been detected in ATM switch \n"
		" per-vc queue with service category <%s>.\n"
		"\n"	
		" EPD/PPD mechanisms on this queue do not honor\n"
		" background traffic at this time.\n"
		"\n"
		"EFFECTS(S):\n"
		" Background traffic flows will not incur any\n"
		" packet loss effects induced by EPD/PPD.\n"
		"\n"
		"NOTE(S):\n"
		" This message will not be repeated for every\n"
		" queue undergoing similar effects.\n",
		qos_class_string);
		
	FOUT;
	}

ATMC_EXPORT void
ams_atm_sw_cell_loss_log_write (int qos_class)
	{
	char    qos_class_string[256];

	/** This function writes a log notifying that cells	**/
	/** are being discarded by a switch					**/
	FIN (ams_atm_sw_cell_loss_log_write ());

	/* Obtain the QoS class name */
	ams_qos_class_index_to_string_convert (qos_class, qos_class_string);

	/* Write the log */
	op_prg_log_entry_write (atm_cell_loss_log_handle,
		"SYMPTOM(S):\n"
		" The switch is discarding cells\n"
		" for the service category\n"
		" %s\n"
		"\n"
		"CAUSE(S):\n"
		" 1. A suitable buffer could not be\n"
		" located for this category\n"
		" 2. The buffer size is inadequate\n"
		" to hold another cell\n"
		"\n"
		"SUGGESTION(S):\n"
		" 1. Ensure that at least one buffer\n"
		" supports this service category and\n"
		" 2. The port buffer should have adequate\n"
		" capacity to buffer cells\n"
		"\n"
		" The buffer sizes may be measured by\n"
		" selecting a statistic on this node\n"
		"\n"
		" Note: This log will not be repeated\n"
		"\n",
		qos_class_string);

	FOUT;
	}

ATMC_EXPORT void
ams_atm_upc_tagging_cells_log_write (int qos_class)
	{
	char    qos_class_string[256];

	/** This function writes a log notifying that cells	**/
	/** are being tagged by the UPC function			**/
	FIN (ams_atm_upc_tagging_cells_log_write ());

	/* Obtain the QoS class name */
	ams_qos_class_index_to_string_convert (qos_class, qos_class_string);

	/* Write the log */
	op_prg_log_entry_write (atm_UPC_cell_loss_log_handle,
		"SYMPTOM(S):\n"
		" The Usage Parameter Control (UPC) function\n"
		" is tagging cells for the %s\n"
		" service category\n"
		"\n"
		"CAUSE(S):\n"
		" The UPC function polices the requested\n"
		" traffic contract and ensures that the\n"
		" actual cell rate is conforming to the\n"
		" original contract\n"
		" If this is violated, the UPC function\n"
		" can tag or discard cells\n"
		" Since the tag option has been\n"
		" selected for this node, UPC is\n"
		" tagging cells for this category\n"
		" Tagging implies that the CLP bit\n"
		" in the ATM header is being set\n"
		" to a higher priority indicating\n"
		" that the cell is discard eligible\n"
		" in event of congestion\n"
		"\n"
		"SUGGESTION(S):\n"
		" Ensure that the arrival rate of the\n"
		" incoming traffic conforms to the\n"
		" requested traffic contract specified\n"
		" in the \"Traffic Contract\" attribute\n"
		" on the application generating traffic\n"
		" You may also disable the UPC function\n"
		" by changing the \"ATM UPC Function\" \n"
		" attribute on this node to disabled\n"
		"\n"
		" Note: This log will not be repeated\n"
		"\n",
		qos_class_string);

	FOUT;
	}

ATMC_EXPORT void
ams_atm_upc_discarding_cells_log_write (int qos_class)
	{
	char    qos_class_string[256];

	/** This function writes a log notifying that cells	**/
	/** are being discarded by the UPC function			**/
	FIN (ams_atm_upc_discarding_cells_log_write ());

	/* Obtain the QoS class name */
	ams_qos_class_index_to_string_convert (qos_class, qos_class_string);

	/* Write the log */
	op_prg_log_entry_write (atm_UPC_cell_loss_log_handle,
		"SYMPTOM(S):\n"
		" The Usage Parameter Control (UPC) function\n"
		" is discarding cells for the %s\n"
		" service category\n"
		"\n"
		"CAUSE(S):\n"
		" The UPC function polices the requested\n"
		" traffic contract and ensures that the\n"
		" actual cell rate is conforming to the\n"
		" original contract\n"
		" If this is violated, the UPC function\n"
		" can tag or discard cells\n"
		" Since the discard option has been\n"
		" selected for this node, UPC is\n"
		" discarding cells for this category\n"
		"\n"
		"SUGGESTION(S):\n"
		" Ensure that the arrival rate of the\n"
		" incoming traffic conforms to the\n"
		" requested traffic contract specified\n"
		" in the \"Traffic Contract\" attribute\n"
		" on the application generating traffic\n"
		" You may also set the UPC function\n"
		" to optionally tag cells instead of\n"
		" discarding them by changing the\n"
		" \"ATM UPC Function\" attribute on\n"
		" this node\n"
		"\n"
		" Note: This log will not be repeated\n"
		"\n",
		qos_class_string);

	FOUT;
	}


ATMC_EXPORT void
ams_atm_duplicate_vc_log_write (int vpi_value, int vci_value, char* port_id, 
								char* connection_name, AtmT_Conn_Type conn_type, int qos_class)
	{
	char    qos_class_string[256];
	char	conn_type_str [20];
	char	conn_name_str [256];

	/** This function writes a log notifying that a		**/
	/** duplicate VC has been configured on the port	**/
	FIN (ams_atm_duplicate_vc_log_write ());

	/* Obtain the QoS class name */
	ams_qos_class_index_to_string_convert (qos_class, qos_class_string);
	
	/* Obtain the Connection Type	*/
	ams_atm_conn_type_to_string_convert (conn_type, conn_type_str);
	
	if (connection_name == OPC_NIL)
		strcpy (conn_name_str, "Unspecified");
	else
		strcpy (conn_name_str, connection_name);
	
	/* Write the log */
	op_prg_log_entry_write (atm_duplicate_vc_log_handle,
		"ERROR(S):\n"
		"Allocation of VPI/VCI failed. Requested VPI/VCI (%d/%d)\n"
		"is not available on port (%s) of this node. Creation of\n"
		"%s %s (%s) failed.\n"
		"\n"
		"CAUSE(S):\n"
		" A VPC/VCC with the requested VPI/VCI value can be created\n"
		" only if the VPI/VCI values are not used. In this case\n"
		" the requested VPI/VCI was not free as it was being used by\n"
		" another connection.\n"
		"\n"
		"SUGGESTION(S):\n"
		" (1) Ensure that there is no other connection using\n"
		"	 the same VPI/VCI value on port (%s) of this node\n"

		"(2) Change the requested VPI/VCI values of the connection\n"
		" 	 (%s)\n",
		vpi_value, vci_value, port_id, qos_class_string, 
		conn_type_str, conn_name_str, port_id, conn_name_str);

	FOUT;
	}


ATMC_EXPORT void
ams_atm_max_call_count_reached_log_write (int port_number, int max_call_count)
	{
	char 	msg_str [80];
	char	attr_str [80];

	/** Log message indicating that the maximum calls on a specific port **/
	/* on an ATM switch													**/
	FIN (ams_atm_max_call_count_reached_log_write (int port_num))

	/* Create the reason string											*/
	if (port_number == AMSC_ATM_PORT_UNSET)
		{
		strcpy (msg_str, "this node");
		strcpy (attr_str, "ATM Connection Limit");
		}
	else
		{
		sprintf (msg_str, "port [%d] of this node", port_number);
		sprintf (attr_str, "ATM Port Configuration [%d].Connection Limit", port_number);
		}

	op_prg_log_entry_write (atm_prot_log_handle,
		"SYMPTOM(S):\n"
		" An ATM Call is being rejected by Call Admission \n"
		" Control as new calls cannot be supported on 	  \n"
		" %s.											  \n" 
		"\n"
		"CAUSE(S):\n"
		" The maximum number of calls that can be supported\n"
		" on %s is %d. The number of active 			   \n"
		" calls is already at this limit.\n"
		"\n"
		"SUGGESTION(S):\n"
		" Increase the maximum number of concurrent calls \n"
		" allowed %s. This parameter is 				  \n"
		" configurable through the attribute \"%s\".		  \n",
		msg_str, msg_str, max_call_count, msg_str, attr_str);

	FOUT;
	}

ATMC_EXPORT void
ams_atm_cannot_match_qos_parms_log_write (int rev_dir_flag, AmsT_QoS_Parms* req_qos_parms, AmsT_QoS_Parms* sup_qos_parms)
	{
	double	req_ppCDV, req_maxCTD, req_CLR;
	double	sup_ppCDV, sup_maxCTD, sup_CLR;

	FIN (ams_atm_cannot_match_qos_parms_log_write ());

	/* Based on the direction, select the QoS Parameters */
	if (rev_dir_flag)
		{
		req_ppCDV = req_qos_parms->in_ppCDV;
		req_maxCTD = req_qos_parms->in_maxCTD;
		req_CLR = req_qos_parms->in_CLR;
		sup_ppCDV = sup_qos_parms->in_ppCDV;
		sup_maxCTD = sup_qos_parms->in_maxCTD;
		sup_CLR = sup_qos_parms->in_CLR;
		}
	else
		{
		req_ppCDV = req_qos_parms->out_ppCDV;
		req_maxCTD = req_qos_parms->out_maxCTD;
		req_CLR = req_qos_parms->out_CLR;
		sup_ppCDV = sup_qos_parms->out_ppCDV;
		sup_maxCTD = sup_qos_parms->out_maxCTD;
		sup_CLR = sup_qos_parms->out_CLR;
		}

	op_prg_log_entry_write (atm_prot_log_handle,
		"SYMPTOM(S):\n"
		" A QoS Level match comparison has failed\n"
		" The requested QoS parameters cannot be\n"
		" supported by this node. This will result\n"
		" in call admission failure for incoming\n"
		" calls with this QoS request\n"
		"\n"
		"CAUSE(S):\n"
		" The requested QoS parameters\n"
		" specified as part of the application\n"
		" traffic contract are qualitatively \n"
		" superior or quantitatively lesser \n"
		" than the supported QoS parameter.\n"
		"\n"
		" Requested ppCDV: %f\n"
		" Requested maxCTD: %f\n"
		" Requested CLR: %f\n"
		"\n"
		" Supported pCDV: %f\n"
		" Supported maxCTD: %f\n"
		" Supported CLR: %f\n"
		"\n"
		" (Note that extremely small CLR values\n"
		" are displayed as zero in the above list)\n"
		"\n"
		"SUGGESTION(S):\n"
		" Ensure that the application's QoS request\n"
		" specified as part of the application traffic\n"
		" contract is quantitatively higher or equal\n"
		" to what is supported by this device.\n"
		"\n"
		" The attributes that specify the request\n"
		" are the following:\n"
		" -Application Traffic Contract (Workstations)\n"
		" -IP_ATM Traffic Contract (IP Devices)\n"
		" -TPAL_ATM Traffic Contract (ATM UNI Devices)\n"
		"\n"
		" The attribute that specifies the supported\n"
		" parameters is the ATM Port Buffer Configuration\n"
		"\n",
		req_ppCDV,
		req_maxCTD,
		req_CLR,
		sup_ppCDV,
		sup_maxCTD,
		sup_CLR);

	FOUT;
	}

ATMC_EXPORT void
ams_atm_bandwidth_overbook_log_write ()
	{
	FIN (ams_atm_bandwidth_overbook_log_write ());

	/* Write a log indicating bandwidth overbooking	*/
	op_prg_log_entry_write (atm_prot_log_handle,
		"WARNING(S):\n"
		" Bandwidth is being overallocated for all categories.\n"
		" The sum of the maximum allocated bandwidth for CBR\n"
		" and the minimum guaranteed bandwidth for other\n"
		" categories exceeds 100 percent\n"
		"\n"
		"CAUSE(S):\n"
		" The ATM Port Buffer Configuration attribute\n"
		" specifies the maximum allocated bandwidth\n"
		" (Max_Alloc_BW) and minimum guaranteed bandwidth\n"
		" (Min_Guaran_BW) for each category\n"
		" The call admission process uses maximum\n"
		" allocated bandwidth for CBR and minimum\n"
		" guaranteed bandwidth for other categories\n"
		"\n"
		"SUGGESTION(S)\n"
		" Modify the port buffer configuration on\n"
		" this device such that the sum of the\n"
		" maximum allocation for CBR and the minimum\n"
		" for all categories is less than or equal to\n"
		" 100 percent\n"
		"\n"
		" This message will not be repeated\n"
		"\n"
		);

	FOUT;
	}

ATMC_EXPORT void
ams_atm_cannot_match_traf_parms_log_write (int rev_dir_flag, AmsT_Traf_Contract* traf_con_ptr, AmsT_Traf_Parms* traf_parms_ptr)
	{
	double	req_pcr, req_scr, req_mcr, req_mbs;
	double	sup_pcr, sup_scr, sup_mcr, sup_mbs;
	char	conn_name_str [256];

	FIN (ams_atm_cannot_match_traf_parms_log_write ());
	
	/* Get the connection name	*/
	if (traf_con_ptr->connection_name == OPC_NIL)
		sprintf (conn_name_str, "Unspecified");
	else
		strcpy (conn_name_str, traf_con_ptr->connection_name);

	/* Based on the direction, select the Traffic Parameters */
	if (rev_dir_flag)
		{
		req_pcr = traf_con_ptr->called_ctd.src_traf_desc.pcr * AMSC_ATM_CELL_SIZE;
		req_mcr = traf_con_ptr->called_ctd.src_traf_desc.mcr * AMSC_ATM_CELL_SIZE;
		req_scr = traf_con_ptr->called_ctd.src_traf_desc.scr * AMSC_ATM_CELL_SIZE;
		req_mbs = traf_con_ptr->called_ctd.src_traf_desc.mbs;
		sup_pcr = traf_parms_ptr->in_pcr * AMSC_ATM_CELL_SIZE;
		sup_mcr = traf_parms_ptr->in_mcr * AMSC_ATM_CELL_SIZE;
		sup_scr = traf_parms_ptr->in_scr * AMSC_ATM_CELL_SIZE;
		sup_mbs = traf_parms_ptr->in_mbs;
		}
	else
		{
		req_pcr = traf_con_ptr->calling_ctd.src_traf_desc.pcr * AMSC_ATM_CELL_SIZE;
		req_mcr = traf_con_ptr->calling_ctd.src_traf_desc.mcr * AMSC_ATM_CELL_SIZE;
		req_scr = traf_con_ptr->calling_ctd.src_traf_desc.scr * AMSC_ATM_CELL_SIZE;
		req_mbs = traf_con_ptr->calling_ctd.src_traf_desc.mbs;
		sup_pcr = traf_parms_ptr->out_pcr * AMSC_ATM_CELL_SIZE;
		sup_mcr = traf_parms_ptr->out_mcr * AMSC_ATM_CELL_SIZE;
		sup_scr = traf_parms_ptr->out_scr * AMSC_ATM_CELL_SIZE;
		sup_mbs = traf_parms_ptr->out_mbs;
		}

	op_prg_log_entry_write (atm_prot_log_handle,
		"SYMPTOM(S):\n"
		" A traffic parameter comparison has failed\n"
		" for connection (%s).\n"
		" The requested traffic parameters cannot be\n"
		" supported by this device.\n"
		" This will result in a call admission failure\n"
		"\n"
		"CAUSE(S):\n"
		" The requested traffic parameters for connection (%s)\n"
		" specified as part of the requested\n"
		" traffic contract are more than what is supported\n"
		" by this device\n"
		"\n"
		" Requested pcr (Mbps): %f\n"
		" Requested mcr (Mbps): %f\n"
		" Requested scr (Mbps): %f\n"
		" Requested mbs: %f\n"
		"\n"
		" Supported pcr (Mbps): %f\n"
		" Supported mcr (Mbps): %f\n"
		" Supported scr (Mbps): %f\n"
		" Supported mbs: %f\n"
		"\n"
		"SUGGESTION(S):\n"
		" Ensure that the application request\n"
		" specified as part of the application\n"
		" traffic contract is less than or equal\n"
		" to what is supported by this device\n"
		"\n"
		"\n"
		" The attributes that specify the request\n"
		" are the following:\n"
		" -Application Traffic Contract (Workstations)\n"
		" -IP_ATM Traffic Contract (IP Devices)\n"
		" -TPAL_ATM Traffic Contract (ATM UNI Devices)\n"
		" -SPVx/PVx Traffic Contract (for soft and hard PVx connections)\n"
		"\n"
		" The attribute that specifies the supported\n"
		" parameters is the ATM Port Buffer Configuration\n"
		"\n",
		conn_name_str,
		conn_name_str,
		req_pcr/1000000,
		req_mcr/1000000,
		req_scr/1000000,
		req_mbs,
		sup_pcr/1000000,
		sup_mcr/1000000,
		sup_scr/1000000,
		sup_mbs);

	FOUT;
	}

ATMC_EXPORT void
ams_atm_cannot_admit_call_log_write (int qos_class, AmsT_Traf_Contract* traf_con_ptr, AmsT_QoS_Parms* qos_parms_ptr, int rev_dir_flag)
	{
	char 	local_node_name [OMSC_HNAME_MAX_LEN] = "Unknown";
	Objid	local_node_objid;
	char    qos_class_string[256];
	char    direction[10];
	char	conn_name_str [256];

	FIN (ams_atm_cannot_admit_call_log_write ());

	/* Obtain the node id of this process */
	local_node_objid = op_topo_parent (op_id_self ());

	/* Obtain the name of this object */
	oms_tan_hname_get (local_node_objid, local_node_name);

	/* Obtain the QoS class name */
	ams_qos_class_index_to_string_convert (qos_class, qos_class_string);
	
	/* Get the connection name	*/
	if (traf_con_ptr->connection_name == OPC_NIL)
		sprintf (conn_name_str, "Unspecified");
	else
		strcpy (conn_name_str, traf_con_ptr->connection_name);

	/* Set the direction flag */
	if (rev_dir_flag)
		strcpy(direction, "Reverse");
	else
		strcpy(direction, "Forward");

	op_prg_log_entry_write (atm_prot_log_handle,
		"SYMPTOM(S):\n"
		" Failure to admit call (%s).		\n"
		" Call admission control applied    \n"
		" by node \"%s\"					\n"
		" rejected the call in \"%s\" direction.\n"
		"\n"
		"CAUSE(S):\n"
		" 1) Requested and Supported QoS Class   \n"
		"  	 may not match.                      \n"
		" 2) Requested QoS parameter values are  \n"
		"    qualitatively superior or			 \n"
		"    quantitatively lesser than the      \n"
		"    supported QoS parameters on this node.\n"
		" 3) Requested Traffic Contract Parameter\n"
		"    values might not be less than or    \n"
		"    equal to the supported QoS parameter\n"
		"    values.							 \n"
		"\n"
		" Requested parameters are\n"
		" -------------------------\n"
		" QoS Class                   :%s\n"
		" Cell Delay Variation        :%f\n"
		" Maximum Cell Transfer Delay :%f\n"
		" Cell Loss Ratio             :%f\n"
		" Peak Cell Rate (Mbps)       :%f\n"
		" Minimum Cell Rate (Mbps)    :%f\n"
		" Sustainable Cell Rate(Mbps) :%f\n"
		" Maximum Burst Size          :%f\n"
		"\n"
		"SUGGESTIONS:\n"
		" Ensure that this node supports\n"
		" requested parameters. Check its\n"
		" Switch Buffer Requirements\n"
		" attribute for supported parameter\n"
		" values.\n"
		"\n",
		conn_name_str,
		local_node_name, direction,
		qos_class_string,
		qos_parms_ptr->in_ppCDV, qos_parms_ptr->out_maxCTD, qos_parms_ptr->out_CLR,
		traf_con_ptr->calling_ctd.src_traf_desc.pcr * AMSC_ATM_CELL_SIZE/1.0e6,
		traf_con_ptr->calling_ctd.src_traf_desc.mcr * AMSC_ATM_CELL_SIZE/1.0e6,
		traf_con_ptr->calling_ctd.src_traf_desc.scr * AMSC_ATM_CELL_SIZE/1.0e6,
		traf_con_ptr->calling_ctd.src_traf_desc.mbs);

	FOUT;
	}

ATMC_EXPORT void
ams_atm_cannot_admit_category_log_write (int qos_class, AmsT_Traf_Contract* traf_con_ptr, double requested_bandwidth,
															AtmT_QoS_Level* qos_level_ptr, int rev_dir_flag)
	{
	char 					local_node_name [OMSC_HNAME_MAX_LEN] = "Unknown";
	Objid					local_node_objid;
	double  				pcr, mcr, scr, mbs;
	char					intro_string[2500], cause_string[2000];
	char    				call_dir[10];
	char					qos_class_string [256];
	char					conn_name_str [256];
	double					shared_bandwidth = 0.0;
	static const char*		bw_alloc_scheme [] = {"DYNAMIC", "FIXED"};
	
	FIN (ams_atm_cannot_admit_category_log_write ());

	/* Obtain the node id of this process */
	local_node_objid = op_topo_parent (op_id_self ());

	/* Obtain the name of this object */
	oms_tan_hname_get (local_node_objid, local_node_name);

	/* Obtain the QoS class name */
	ams_qos_class_index_to_string_convert (qos_class, qos_class_string);
	
	/* Get the connection name	*/
	if (traf_con_ptr->connection_name == OPC_NIL)
		sprintf (conn_name_str, "Unspecified");
	else
		strcpy (conn_name_str, traf_con_ptr->connection_name);

	if (rev_dir_flag == OPC_FALSE)
		{
		/* This is a call admission for the forward direction */
		pcr = traf_con_ptr->calling_ctd.src_traf_desc.pcr * AMSC_ATM_CELL_SIZE;
		mcr = traf_con_ptr->calling_ctd.src_traf_desc.mcr * AMSC_ATM_CELL_SIZE;
		scr = traf_con_ptr->calling_ctd.src_traf_desc.scr * AMSC_ATM_CELL_SIZE;
		mbs = traf_con_ptr->calling_ctd.src_traf_desc.mbs * AMSC_ATM_CELL_SIZE;
		strcpy (call_dir, "Forward");
		}

	if (rev_dir_flag == OPC_TRUE)
		{
		/* This is a call admission for the reverse direction */
		pcr = traf_con_ptr->called_ctd.src_traf_desc.pcr * AMSC_ATM_CELL_SIZE;
		mcr = traf_con_ptr->called_ctd.src_traf_desc.mcr * AMSC_ATM_CELL_SIZE;
		scr = traf_con_ptr->called_ctd.src_traf_desc.scr * AMSC_ATM_CELL_SIZE;
		mbs = traf_con_ptr->called_ctd.src_traf_desc.mbs * AMSC_ATM_CELL_SIZE;
		strcpy (call_dir, "Reverse");
		}

	sprintf(intro_string,	
		"SYMPTOM(S):\n"
		" Failure to admit call (%s).		\n"
		" Call admission control applied    \n"
		" by node \"%s\"                    \n"
		" rejected the call in \"%s\" 		\n"
		" direction. Requested QoS category \n"
		" is \"%s\" 						\n"
		"\n",
		conn_name_str,
		local_node_name,
		call_dir,
		qos_class_string);

	/* Shared Bandwidth pointer can be NIL for 		*/
	/* qos_level_ptr wihtin PVP or SPVP descriptors.*/
	if (qos_level_ptr->shared_bw_ptr == OPC_NIL)
		shared_bandwidth = 0.0;
	else
		shared_bandwidth = *(qos_level_ptr->shared_bw_ptr)/1000000;
	
	switch (qos_class)	
		{
		case (AMSC_QOS_CLASS_CBR):
			{
			sprintf (cause_string, 
			"CAUSE(S):							\n"
			" Allocation scheme                         : %s     \n"	
			" Requested Peak Bandwidth                  : %f Mbps\n"
			" Max. Available Bandwidth                  : %f Mbps\n"
			" Available Dynamic Shared Bandwidth:       : %f Mbps\n"
			" \n"
			"SUGGESTION(S):						\n"
			" Check the Queue Parameter values  \n"
			" in the Switch Buffer Configuration\n"
			" attribute.						\n"
			" \n",
			bw_alloc_scheme [qos_level_ptr->bandwidth_allocation], 
			requested_bandwidth/1000000, 
			qos_level_ptr->max_avail_bw/1000000, shared_bandwidth);
			break;
			}
		
		case (AMSC_QOS_CLASS_RT_VBR):
			{
			sprintf (cause_string,
			"CAUSE(S):							\n"
			" One of the requested parameters is\n"
			" not supported.					\n"
			"\n"
			" Allocation scheme                         : %s     \n"
			" Requested Peak Bandwidth                  : %f Mbps\n"
			" Requested Mean Bandwidth                  : %f Mbps\n"
			"\n"
			" Maximum Available Bandwidth               : %f Mbps\n"
			" Available Minimum Guarantee Bandwidth     : %f Mbps\n"
			" Available Dynamic Shared Bandwidth        : %f Mbps\n"
			" \n"
			"SUGGESTION(S):						\n"
			" Check the Queue Parameter values  \n"
			" in the Switch Buffer Configuration\n"
			" attribute.						\n"
			" \n",
			bw_alloc_scheme [qos_level_ptr->bandwidth_allocation],
			pcr/1000000, 
			requested_bandwidth/1000000, 
			qos_level_ptr->max_alloc_bw/1000000,
			qos_level_ptr->min_guaran_avail_bw/1000000,
			shared_bandwidth);
			break;
			}

		case (AMSC_QOS_CLASS_NRT_VBR):
			{
			sprintf (cause_string,
			"CAUSE(S):							\n"
			" One of the requested parameters is\n"
			" not supported.					\n"
			"\n"
			" Allocation scheme                         : %s     \n"
			" Requested Peak Bandwidth                  : %f Mbps\n"
			" Requested Mean Bandwidth                  : %f Mbps\n"
			"\n"
			" Maximum Available Bandwidth               : %f Mbps\n"
			" Available Minimum Guarantee Bandwidth     : %f Mbps\n"
			" Available Dynamic Shared Bandwidth        : %f Mbps\n"
			" \n"
			"SUGGESTION(S):						\n"
			" Check the Queue Parameter values  \n"
			" in the Switch Buffer Configuration\n"
			" attribute.						\n"
			" \n",
			bw_alloc_scheme [qos_level_ptr->bandwidth_allocation],
			pcr/1000000, 
			requested_bandwidth/1000000, 
			qos_level_ptr->max_alloc_bw/1000000,
			qos_level_ptr->min_guaran_avail_bw/1000000,
			shared_bandwidth);
			break;
			}

		case (AMSC_QOS_CLASS_ABR):
			{
			sprintf (cause_string,
			"CAUSE(S):							\n"
			" One of the requested parameters is\n"
			" not supported.					\n"
			"\n"
			" Allocation scheme                         : %s     \n"
			" Requested Peak Bandwidth                  : %f Mbps\n"
			" Requested Mean Bandwidth                  : %f Mbps\n"
			"\n"
			" Maximum Available Bandwidth               : %f Mbps\n"
			" Available Minimum Guarantee Bandwidth     : %f Mbps\n"
			" Available Dynamic Shared Bandwidth        : %f Mbps\n"
			" \n"
			"SUGGESTION(S):						\n"
			" Check the Queue Parameter values  \n"
			" in the Switch Buffer Configuration\n"
			" attribute.						\n"
			" \n",
			bw_alloc_scheme [qos_level_ptr->bandwidth_allocation],
			pcr/1000000, 
			requested_bandwidth/1000000, 
			qos_level_ptr->max_alloc_bw/1000000,
			qos_level_ptr->min_guaran_avail_bw/1000000,
			shared_bandwidth);
			break;
			}

		case (AMSC_QOS_CLASS_UBR):
			{
			sprintf (cause_string, 
			"CAUSE(S):							\n"
			" Requested Peak Bandwidth : %f Mbps\n"
			" exceeds							\n"
			" Max. Available Bandwidth : %f Mbps\n"
			" \n"
			"SUGGESTION(S):						\n"
			" Check the Queue Parameter values  \n"
			" in the Switch Buffer Configuration\n"
			" attribute.						\n"
			" \n",
			pcr/1000000, qos_level_ptr->max_avail_bw/1000000);
			break;
			}
		}

		strcat (intro_string, cause_string);

		/* Write to the notification log */
		op_prg_log_entry_write (atm_prot_log_handle,intro_string);

		FOUT;
	}
		

ATMC_EXPORT void
ams_atm_cannot_route_call_log_write (int PRG_ARG_UNUSED(dest_atm_addr), 
	int qos_class, Objid self_id, Objid remote_node_objid, char* connection_name)
	{
	char 	local_node_name [OMSC_HNAME_MAX_LEN] = "Unknown";
	Objid	local_node_objid; 
	const char	* qos_class_string;
	char	remote_node_name [OMSC_HNAME_MAX_LEN] = "Unknown";
	char	conn_name_str [256];

	FIN (ams_atm_cannot_route_call_log_write ());

	/* Obtain the node id of this process */
	local_node_objid = op_topo_parent (self_id);

	/* Obtain the name of this object */
	oms_tan_hname_get (local_node_objid, local_node_name);

	/* Obtain the remote node name	*/	
	if (remote_node_objid != OPC_OBJID_INVALID)
		oms_tan_hname_get (op_topo_parent (remote_node_objid), remote_node_name);

	/* Convert the QoS class to a string */
	switch (qos_class)
		{
		case AMSC_QOS_CLASS_CBR:
			qos_class_string = "CBR CATEGORY"; break;
		case AMSC_QOS_CLASS_RT_VBR:
			qos_class_string = "RT_VBR CATEGORY"; break;
		case AMSC_QOS_CLASS_NRT_VBR:
			qos_class_string = "NRT_VBR CATEGORY"; break;
		case AMSC_QOS_CLASS_ABR:
			qos_class_string = "ABR CATEGORY"; break;
		case AMSC_QOS_CLASS_UBR:
			qos_class_string = "UBR CATEGORY"; break;
		default:
			qos_class_string = "<unknown>"; break;
		}	

	/* Get the connection name	*/
	if (connection_name == OPC_NIL)
		sprintf (conn_name_str, "Unspecified");
	else
		strcpy (conn_name_str, connection_name);

	/* Write to the notification log */
	op_prg_log_entry_write (atm_prot_log_handle,
		"SYMPTOM(S):\n"
		" Cannot route call (%s) to destination\n"
		" From node \"%s\"\n"
		" To node \"%s\"\n"
		" for the requested Quality of\n"
		" Service class \"%s\"\n"
		"\n"
		"CAUSE(S):\n"
		" 1. There may be no route to\n"
		" the destination\n"
		"\n"
		" 2. The routes available may\n"
		" not support the requested\n"
		" QoS class\n"
		"\n"
		" 3. An invalid preferred DTL\n"
		" which causes a route loop\n"
		" may have been specified\n"
		"\n"
		" 4. The routing protocol may\n"
		" not have converged yet\n"	
		"\n"			
		"SUGGESTION(S):\n"
		" 1. Ensure that there is at least\n"
		" one path to the destination\n"
		"\n"
		" 2. Ensure that the path supports\n"
		" the requested QoS. The QoS is\n"
		" is specified in the Application\n"
		" Traffic Contract Attribute\n"
		" at every source node. The \n"
		" Supported QoS parameters are \n"
		" specified in Switch Buffer \n"
		" Configuration Attribute at each \n"
		" one of the intermediate nodes \n"
		" and the source node\n"
		"\n"
		" 3. Ensure that the preferred DTL\n"
		" route specification (if one is\n"
		" used) does not create a loop\n"
		"\n"
		" 4. Try increasing the start time\n"
		" of the connection to a higher value\n"	
		"\n",
		conn_name_str,
		local_node_name,
		remote_node_name,
		qos_class_string);

	FOUT;
	}

ATMC_EXPORT void
ams_atm_discard_unmapped_pkt_log_write (char*	ip_addr_str)
	{
	/** This function notifies that the IPAL	**/
	/** module is unable to map an IP address	**/
	FIN (ams_atm_discard_unmapped_pkt_log_write ());

	/* Write the message to the notification log	*/
	op_prg_log_entry_write (atm_results_log_handle,
		"RESULT(S):\n"
		" Packets are being destroyed since the IP\n"
		" address (%s) cannot be mapped to an ATM\n"
		" address.\n"
		"\n"
		"CAUSE(S):\n"
		" An ATM address cannot be found for\n"
		" the destination IP address on the\n"
		" packet. This can happen if the\n"
		" destination does not exist or\n"
		" is unreachable\n"
		"\n"
		"SUGGESTION(S):\n"
		" 1. If this is a regular ATM workstation\n"
		" there should be a regular ATM server\n"
		" serving the necessary applications.\n"
		" 2. If this is an ATM workstation running\n"
		" LANE, there should be a LANE server\n"
		" with the same ELAN Name as this station\n"
		" 3. A workstation running LANE can only\n"
		" contact a server running LANE on the\n"
		" same emulated LAN\n"
		" 4. A workstation NOT running LANE\n"
		" cannot contact a server running LANE\n"
		"\n"
		" This message will not be repeated\n"
		"\n",
		ip_addr_str);

	FOUT;
	}

ATMC_EXPORT void
ams_atm_link_cell_loss_log_write ()
	{
	/** This function notifies that cell loss	**/
	/** at the links is due to a high BER or low**/
	/** ECC thresholds.							**/
	FIN (ams_atm_link_cell_loss_log_write ());

	/* Write the message to the notification log	*/
	op_prg_log_entry_write (atm_cell_loss_log_handle,
		"SYMPTOM(S):\n"
		" A Cell is being dropped since the    \n"
		" Bit Error Rate on the transmission   \n"
		" link has caused the total bit errors \n"
	    " in to exceed the ECC threshold	   \n"
	 	" (Error Correcting Code Threshold).   \n"	
		"\n"
		"CAUSE(S):\n"
		" Cells can be dropped at the links due\n"
		" to a very high Bit Error Rates with  \n"
	    " very low ECC thresholds. BER is used \n"
		" to model lossy links. ECC threshold  \n"
		" is set based on the algorithm used to\n"
		" the detect and correct bit errors.   \n"
	    "\n"
	    " BER is an attribute settable on the  \n"
	    " the links. The preset value of ECC   \n"
		" threshold at the transceivers is 0.0 \n" 
		"\n"
		"SUGGESTION(S):\n"
	    " 1. Set the Bit Error Rates on the    \n"
	    " links to a lower value. The attribute\n"
		" is available as a promoted value only\n"
		" on the 'int' and 'adv' link models. 	   	 	   \n"
		"\n"
		);

	FOUT;
	}

ATMC_EXPORT void
ams_atm_UPC_cell_loss_log_write (int call_ref)
	{
	/** This function notifies that cell loss	**/
	/** at the links due to non-conformance of      **/
	/** traffic contracts.			 	**/
	FIN (ams_atm_UPC_cell_loss_log_write (int));

	/* Write the message to the notification log	*/
	op_prg_log_entry_write (atm_UPC_cell_loss_log_handle,
		"SYMPTOM(S):\n"
		" A Cell is being dropped since the    \n"
		" as the call (%d) has violated the    \n"
		" traffic contract  		       \n"	
		"\n"
		"CAUSE(S):\n"
		" Cells can be dropped at the end nodes\n"
		" or switches due to non-conformance to\n"
		" the traffic contract established at  \n"
		" the time of connection initiation. At\n"
		" the first violation the cells are    \n"
		" tagged as low priority and discarded \n"
		" at on the subsequent violation.      \n"
	   	"\n"
	   	"SUGGESTION(S):\n"
	   	" 1. Set the ATM VC Incoming PCR and  \n"
	   	" the ATM VC Outgoing PCR at the end  \n"
		" nodes to a value matching the rate  \n"
		" of traffic generation.  These       \n"
		" attributes are available in the 'adv'\n"
		" models.		 	      \n"
		" 2.  If traffic policing is not a    \n"
		" priority, UPC can be disabled at the\n"
		" 'adv' level models.		      \n"
		"\n",
		call_ref
		);

	FOUT;
	}


ATMC_EXPORT void
ams_atm_buff_overflow_cell_loss_log_write (int port_value, int qos_index, int cur_buf_size)
	{
	char     qos_string [64]; 

	/** This function notifies that cell loss	**/
	/** at the links is due to  non-avalability of  **/
	/** buffer space.				**/
	FIN (ams_atm_buff_overflow_cell_loss_log_write (int, int, int));

	/* Convert the class index to a class string */	
	ams_qos_class_index_to_string_convert (qos_index, qos_string);
	
	/* Write the message to the notification log	*/
	op_prg_log_entry_write (atm_buff_overflow_cell_loss_log_handle,
		"SYMPTOM(S):\n"
		" A Cell is being dropped as there is  \n"
		" no available space at output  buffer \n"
		" of port [%d] for the QoS %s          \n"	
		"\n"
		"CAUSE(S):\n"
		" Cells can be dropped at the end nodes\n"
		" or switches due to non-availability  \n"
		" of buffer space at the output ports. \n"
		" The buffers need to be sufficient    \n"
		" to hold cells generated due to a     \n"
		" burst. 			       \n"
	   	"\n"
	    "SUGGESTION(S):\n"
	   	" 1. Set the buffer sizes for QoS  	\n"
		" %s to be greater than 			\n"
		" the present value of %d.			\n"
		"\n",
		port_value,
		qos_string,
		qos_string,
		cur_buf_size
		);

	FOUT;
	}


ATMC_EXPORT void
ams_atm_invalid_dest_log_write (Objid self_id)
	{ 
	char		local_node_name [OMSC_HNAME_MAX_LEN];
	Objid		local_node_objid;

	/** This function notifies that cell loss	**/
	/** at the links is due to  non-avalability of  **/
	/** buffer space.				**/
	FIN (ams_atm_invalid_dest_log_write (Objid));

	/* Obtain the node id of this process */
	local_node_objid = op_topo_parent (self_id);

	/* Obtain the name of this object */
	oms_tan_hname_get (local_node_objid, local_node_name);
	
	/* Write the message to the notification log	*/
	op_prg_log_entry_write (atm_invalid_dest_conf_log_handle,
		"SYMPTOM(S):\n"
		" Cannot route call from %s		  \n"
		" due an invalid destination address.  \n"
		"\n"
		"CAUSE(S):\n"
		" Calls cannot be routed unless the 	\n"
		" application makes the request with a  \n"
		" a valid destination address.	This 	\n"
		" error is highly likely to occur when  \n"
		" working with the atm_uni_src and 	\n"
		" atm_uni_dest node models.		\n"
	   	"\n"
	    "SUGGESTION(S):\n"
	   	" 1. Make sure that the destination  	\n"
		" address specified at the source is a 	\n"
		" valid address. It is possible that it	\n"
		" is has the default value NONE.	\n"
		"\n",
		local_node_name
		);

	FOUT;
	}

ATMC_EXPORT void
ams_ipif_bgutil_over_non_pvc_log_write (Packet * PRG_ARG_UNUSED(pkptr), int atm_dest_addr, IpT_Qos_Matching_Info* pvx_matching_info_ptr)
	{
	char		local_node_name [OMSC_HNAME_MAX_LEN];
	char		dest_node_name [OMSC_HNAME_MAX_LEN];
	Objid		local_node_objid, atm_dest_objid;
	char		src_addr_str [IPC_ADDR_STR_LEN];
	char		dest_addr_str [IPC_ADDR_STR_LEN];
	char		src_port_str [80];
	char		dest_port_str [80];
	const char*	protocol_str;
	
	/** Should be called from a process model. 	**/
	/** pkptr must contain a bgutil tracer pk.	**/
	FIN (ams_ipif_bgtuil_over_non_pvc_log_write (pkptr, atm_dest_addr, pvx_matching_info_ptr));
	
	/* Obtain the node id of this process */
	local_node_objid = op_topo_parent (op_id_self ());

	/* Obtain the name of this object */
	oms_tan_hname_get (local_node_objid, local_node_name);

	/* Obtain the node id of the atm dest */
	atm_dest_objid = ams_atm_obtain_node_objid (atm_dest_addr);

	/* Obtain the name of the atm dest */
	oms_tan_hname_get (atm_dest_objid, dest_node_name);
	
	if (pvx_matching_info_ptr != OPC_NIL)
		{
		/* Create the source and destination IP address strings */
		inet_address_print (src_addr_str, pvx_matching_info_ptr->source_address);
		inet_address_print (dest_addr_str, pvx_matching_info_ptr->dest_address);
		
		/* Create the source & destination port number strings */ 
		if (pvx_matching_info_ptr->source_port < 0)
			strcpy (src_port_str, "Not Used");
		else
			sprintf (src_port_str, "%d", pvx_matching_info_ptr->source_port);
		
		if (pvx_matching_info_ptr->destination_port < 0)
			strcpy (dest_port_str, "Not Used");
		else
			sprintf (dest_port_str, "%d", pvx_matching_info_ptr->destination_port);
		
		/* Obtain the protocol name from the protocol number */
		protocol_str = ip_higher_layer_proto_name_find (pvx_matching_info_ptr->protocol);
		}
		
	op_prg_log_entry_write (atm_bgutil_pvc_conf_log_handle,
		"ERROR:\n"
		" 	Node (%s) is attempting to route IP background \n"
		"	utilization packets to Node (%s) over an SVC with \n"
		"	default characteristics. These packets are being \n"
		"	dropped.\n"
		"\n"
		"CAUSE:\n"
		"	SVCs are disabled on this node, or matching traffic\n"
		"	characteristics are not defined.\n"
		"\n"	
		" 	Routed background utilization needs one of the following:\n"
		"		a. PVC with default characteristics\n"
		"		b. PVC/PVP with matching IP Traffic characteristics \n"
		"		c. SVC with matching IP Traffic characteristics\n"
		"\n"	
		"	All the above options (a, b, c) require the presence of the\n"
		"	'ATM_SPVx_Config' node in the network, since this node hosts\n"
		"	the 'Traffic Characteristics' attribute.\n"
		"\n"
		"	The IP Traffic characteristics of the packets being\n"
		"	dropped are as follows:\n"
		" 		ToS = %d\n"
		" 		Protocol = %s\n"
		" 		Source address = %s\n"
		" 		Destination address = %s\n"
		"\n"		
		"RECOMMENDATIONS:\n"
		"	1. Configure an ATM PVC between nodes (%s) and\n"
		"      (%s) using the ATM_SPVx_Config node available\n"
		"      in the 'atm' and 'utilities' object palette.\n"
		"	   a. Use the Default Characteristics. \n"
		"\n"
		"					OR\n"
		"\n"
		"	   b. In the ATM_SPVx_Config node, define the above\n"
		"	   	  IP Traffic Characteristics in the 'Traffic\n"
		"	   	  Characteristics' attribute.\n"
		"	      Set this Characteristic in the PVC 'Traffic Contract'\n" 		
		"\n"
		"					OR\n"
		"\n"
		"	2. To use SVCs for routed background utilization:\n" 
		"	   a. In the ATM_SPVx_Config node, create the above IP\n"
		"	   	  Traffic Characteristics in the 'Traffic\n"
		"	   	  Characteristics' attribute. By default, the \n"
		"		  ATM_SPVx_Config node contains background traffic\n"
		"		  characteristics defined as 'Background Traffic'.\n"
		"	   b. Set the characteristics defined in (a) on the\n"
		"	   	  node (%s) in the 'SVC Characteristics' attribute,\n"
		"		  found under the 'ATM IP Parameters' compound\n"
		"		  attribute, and map it to the desired Traffic\n"
		"		  contract.\n"
		"\n"
		"					OR\n"
		"\n"
		"	3. To use PVPs for routed background utilization:\n"	
		"	   a. In the ATM_SPVx_Config node :\n"
		"	  	  - define the above IP Traffic Characteristics in \n"
		"			the 'Traffic Characteristics' attribute\n"
		"		  - configure an ATM PVP between nodes (%s) \n"
		"      		and (%s) in the ATM_SPVx_Config node,\n"
		"			and set this characteristic in the PVP 'Traffic\n"
		"			Contract'.\n"	
		"	   b. As in 2b. above, define the traffic contract for\n"
		"	   	  the VCs to be setup within the PVP, mapped to \n"
		"		  the characteristics configured for the PVP.\n"
		"\n"
		"This error message will not be repeated.\n",
		local_node_name, dest_node_name, pvx_matching_info_ptr->tos, 
		protocol_str, src_addr_str, dest_addr_str, local_node_name,
		dest_node_name, local_node_name, local_node_name, dest_node_name);

	FOUT;
	}


ATMC_EXPORT void
ams_atm_acr_less_than_tcr_log_write (double acr, double tcr)
	{ 
	FIN (ams_atm_acr_less_than_tcr_log_write (double, double));

	/* Write the message to the notification log	*/
	op_prg_log_entry_write (atm_results_log_handle,
		"SYMPTOM(S):\n"
		" This device has detected that the allowed cell rate\n"
		" (ACR = %f cells/sec) has fallen below a minimum\n"
		" requirement of %f cells/sec\n"
		" This will result in only feedback cells being generated\n"
		" from this device. All user DATA TRAFFIC will be QUEUED\n"
		" up until feedback indicates that the allowed cell rate\n"
		" has increased above the minimum requirement.\n"
		"\n"
		"REASON(S):\n"
		" When the allowed cell rate falls to a low value\n"
		" (below the minimum requirement), the network\n"
		" attempts to re-gain the cell rate by sending\n"
		" feedback. The network does not have any resources\n"
		" for this call at this point and hence sends feedback\n"
		" traffic out of rate with the hope that the allowed\n"
		" cell rate will increase eventually. In case of\n"
		" transient network congestion, the allowed cell rate\n"
		" should increase and this behavior should stop.\n"
		" However in case of persistent congestion or invalid\n"
		" network configurations, this behavior may last.\n"
		"\n"
		"SUGGESTION(S)\n"
		"1. Ensure that the specified traffic contract\n"
		" allows for at least %f cells/sec as the peak cell\n"
		" rate.\n"
		"2. If the ACR has fallen down due to transient network\n"
		" congestion conditions, this is normal behavior and\n"
		" can be ignored\n"
		"\n"
		"Note: This message will not be repeated\n"
		"\n",
		acr,
		tcr,
		tcr);

	FOUT;
	}

ATMC_EXPORT void
atm_sscop_idle_state_entered_log_write (double no_resp_timer)
	{
	/** The SSCOP process has just entered the IDLE		**/
	/** state due to an error that has been detected	**/
	FIN (atm_sscop_idle_state_entered_log_write (no_resp_time));

	op_prg_log_entry_write (atm_sscop_log_handle,
		"SYMPTOMS:\n"
		" The SSCOP process has entered the idle state \n"
		" due to an error condition encountered. This   \n"
		" process will discard all packets coming in on\n"
		" this connection.							   \n"
		"\n"
		"REASONS:\n"
		" The No Response Timer has expired. There has \n"
		" been no response from the SSCOP peer for a   \n"
		" period equal to the NO RESPONSE timer value. \n"
		" The current value of the timer is %g sec	   \n"
		"\n"
		"SUGGESTION(S):\n"
		" If the round trip time between the SSCOP 	   \n"
		" peers is expected to be greater than the 	   \n"
		" current value for the No Response timer, the \n"
		" timer should be reconfigured. All timers can \n"
		" be configured through the SSCOP Timers Table \n"
		" available under the ATM SSCOP Parameters.	   \n"
		"\n",
		no_resp_timer);

	FOUT;
	}

ATMC_EXPORT void
atm_basetraf_no_matching_conn_found (Objid src_node_objid, Objid dest_node_objid, 
	int qos_class, int aal_type)
	{
	char		qos_class_string [256];
	char		dest_hname [OMSC_HNAME_MAX_LEN];
	char		src_hname  [OMSC_HNAME_MAX_LEN];

	/** AMS_BASETRAF is unable to find an appropriate PVC */
	FIN (atm_basetraf_no_matching_conn_found (<args>));
		
	/* Obtain the QoS class name */
	ams_qos_class_index_to_string_convert (qos_class, qos_class_string);		
	
	/* Obtain source and destination names */
	oms_tan_hname_get (dest_node_objid, dest_hname);
	oms_tan_hname_get (src_node_objid, src_hname);

	op_prg_log_entry_write (atm_conf_log_handle,
		"ERROR:\n"
		" Unable to generate background traffic as\n"
		" there is no appropriate (S)PVC to destination\n"
		" node <%s>.\n"	
		"\n"	
		"REASON(S):\n"
		" 1) No (S)PVC configured between source and\n"
		"	 destination nodes.\n"
		" 2) No (S)PVC found to the destination node with\n"
		"	 requested QoS class <%s>.\n"
		" 3) No (S)PVC found to the destination node with\n"
		"	 requested AAL type <%d>.\n"
		" 4) (S)PVC is in the process of being established.\n"
		" 5) (S)PVC used for background traffic transfer\n"
		"	 earlier, has been destroyed.\n" 	
		"\n"
		"SUGGESTION(S):\n"
		" 1) If there is no (S)PVC configured, use SPVx\n"
		"	 configuration utility to steup a (S)PVC between\n"
		"	 source and destination nodes.\n"
		" 2) Check if the QoS class and AAL type specified\n"
		"	 in SPVx configuration utility matches those\n"
		"	 specified on source node against ATM Background\n"
		"    Traffic Characteristics attribute.\n"
		" 3) Ensure that background traffic start time is\n"
		"	 greater than (S)PVC creation time.\n",
		dest_hname,	qos_class_string, aal_type);
			
	FOUT;
	}


ATMC_EXPORT void
ams_ipif_svc_disabled_log_write (int atm_dest_addr)
	{
	char		local_node_name [OMSC_HNAME_MAX_LEN];
	char		dest_node_name [OMSC_HNAME_MAX_LEN];
	Objid		local_node_objid, atm_dest_objid;
	
	/** Should be called from a process model. 	**/
	/** pkptr must contain a bgutil tracer pk.	**/
	FIN (ams_ipif_svc_disabled_log_write (atm_dest_addr));
	
	/* Obtain the node id of this process */
	local_node_objid = op_topo_parent (op_id_self ());

	/* Obtain the name of this object */
	oms_tan_hname_get (local_node_objid, local_node_name);

    /* Obtain the node id of the atm dest */
	atm_dest_objid = ams_atm_obtain_node_objid (atm_dest_addr);
	
	if (atm_dest_objid != OPC_OBJID_INVALID)
		{
		/* Obtain the name of the atm dest */
		oms_tan_hname_get (atm_dest_objid, dest_node_name);
		}
	else
		{
		/* The destination node of the VC cannot be identified */
		/* - that can happen in case of hard PVCs.             */
		sprintf(dest_node_name, "an unknown node"); 
		}
	
	op_prg_log_entry_write (atm_svc_disabled_log_handle,
		"ERROR:\n"
		"	Unable to create an SVC between Node (%s) \n"
		"	and Node (%s).\n"
		"\n"
		"CAUSE:\n"
		"	SVCs have been disabled on this node by setting\n"
		"	the 'SVC Characteristics' to 'Not Used'.\n" 	
		"\n"		
		"RECOMMENDATIONS:\n"
		"	1. Define valid traffic characteristics in the \n"
		"	   'SVC Characteristics' attribute, found under\n"
		"	   the 'ATM IP Parameters' compound attribute\n"
		"	   of this node.\n"
		"\n"
		"					OR\n"
		"\n"
		"	2. To use PVCs, configure an ATM PVC between nodes\n"
		"	   (%s) and (%s) using \n"
		"	   the ATM_SPVx_Config node available in the 'atm'\n"
		"	   and 'utilities' object palette.\n"
		"\n"
		"This error message will not be repeated.\n",
		local_node_name, dest_node_name, local_node_name,
		dest_node_name);

	FOUT;
	}

ATMC_EXPORT void
ams_ipif_no_vc_in_pvp_log_write (int atm_dest_addr)
	{
	char		local_node_name [OMSC_HNAME_MAX_LEN];
	char		dest_node_name [OMSC_HNAME_MAX_LEN];
	Objid		local_node_objid, atm_dest_objid;
	
	/** Traffic contract must be defined for VC			**/
	/** within a PVP, on the node in SVC characteristics**/
	FIN (ams_ipif_no_vc_in_pvp_log_write (atm_dest_addr));
	
	/* Obtain the node id of this process */
	local_node_objid = op_topo_parent (op_id_self ());

	/* Obtain the name of this object */
	oms_tan_hname_get (local_node_objid, local_node_name);

	/* Obtain the node id of the atm dest */
	atm_dest_objid = ams_atm_obtain_node_objid (atm_dest_addr);

	/* Obtain the name of the atm dest */
	oms_tan_hname_get (atm_dest_objid, dest_node_name);
	
	op_prg_log_entry_write (atm_svc_disabled_log_handle,
		"WARNING:\n"
		"	Unable to create a VC within the PVP configured \n"
		"	between Node (%s) and Node (%s).\n"
		"	Creating an SVC with default characteristics.\n"
		"\n"
		"CAUSE:\n"
		"	VC Traffic Contract has not been defined on this\n"
		"	node.\n" 	
		"\n"		
		"RECOMMENDATIONS:\n"
		"	Define a traffic contract for the VC, mapped to the\n"
		"	PVP's characteristics in the 'SVC Characteristics'\n"
		"	attribute, found under the 'ATM IP Parameters'\n"
		"	compound attribute of this node.\n"
		"\n"
		"This error message will not be repeated.\n",
		local_node_name, dest_node_name);

	FOUT;
	}
	
ATMC_EXPORT void
ams_atm_conn_carrying_bkg_traf_log_write (char* conn_name)
	{
	char	conn_name_str	[256];
	
	/** Cannot delete a SPVC connection since	**/
	/** it is carrying background traffic.		**/
	FIN (ams_atm_conn_carrying_bkg_traf_log_write (<args>));

	if (conn_name == OPC_NIL)
		{
		strcpy (conn_name_str, "Not Used");
		}
	else
		{
		strcpy (conn_name_str, conn_name);
		}
	
	op_prg_log_entry_write (atm_bgutil_pvc_conf_log_handle,
		"SYMPTOM(S):\n"
		"Cannot delete SPVC (%s) as\n"
		"it is carrying background traffic on it\n"
		"\n"
		"REASON(S):\n"
		"SPVC's that are carrying background traffic\n"
		"cannot be deleted for the duration of the\n"
		"simulation.\n"
		"\n"
		"SUGGESTION(S):\n"
		"Set the deletion time of the SPVC (%s) to\n"
		"End of Simulation\n",
		conn_name_str, conn_name_str);
	
	FOUT;
	}

ATMC_EXPORT void
ams_atm_tracer_info_modify_log_write (Objid src_objid, Objid dest_objid,
	double old_pps, double new_pps, double bandwidth)
	{
	char	src_node_name  [OMSC_HNAME_MAX_LEN];
	char	dest_node_name [OMSC_HNAME_MAX_LEN];
	
	FIN (ams_atm_tracer_info_modify_log_write (void));
	
	/* Obtain the name of the source node */
	oms_tan_hname_get (op_topo_parent (src_objid), src_node_name);

	/* Obtain the name of the destination node */
	oms_tan_hname_get (dest_objid, dest_node_name);
	
	op_prg_log_entry_write (atm_bgutil_pvc_conf_log_handle,
		"SYMPTOM(S):\n"
		" Detected background traffic flow between\n"
		"     origination node  --> [%s] and\n"
		"     termination node --> [%s]\n"	
		" whose average packet size is larger than one\n"
		" ATM cell (53 bytes).\n"
		"\n"
		"REASON(S):\n"	
		" Conversation pair traffic information\n"
		" in the traffic browser has this information.\n"
		" It can be inferred by dividing bits/sec\n"
		" over packets/sec.\n"	
		"\n"
		"EFFECT(S):\n"
		" Changing packets/sec from [%f] pps to [%f] pps\n"
		" to reflect configured traffic volume of\n" 
		" [%f] bps from ATM cells (53 bytes or 424 bits).\n"
		"\n"
		" This change is local to the ATM switch and\n"
		" will not reflect on other ATM components\n"
		" like links, VCs etc..\n"
		"\n"
		"SUGGESTION(S):\n"
		" Modify the conversation pair traffic information\n"
		" to reflect ATM cell size.\n",	
		src_node_name, dest_node_name, old_pps, new_pps, bandwidth);
	
	FOUT;
	}
			
		
ATMC_EXPORT void
ams_atm_sim_eff_enabled_log_write (void)
	{
	/** ATM Routing Simulation Efficiency Mode	**/
	/** is enabled when there is a failure		**/
	FIN (ams_atm_sim_eff_enabled_log_write (<args>));
	
	op_prg_log_entry_write (atm_conf_log_handle,
		"SYMPTOM(S):\n"
		"A failure has occurred in the network.\n"
		"However, the ATM Routing Stop Time attribute\n"
		"has a value less than the time of failure.\n"
		"The failure will not be detected by the\n"
		"routing protocol\n"
		"\n"
		"REASON(S):\n"
		"There will be no routing updates after the\n"
		"time (in seconds) specified by the attribute\n"
		"ATM Routing Stop Time\n"
		"\n"
		"SUGGESTION(S):\n"
		"Set this attribute to Disabled so that there\n"
		"routing updates for the entire simulation\n");
	
	FOUT;
	}


ATMC_EXPORT void
ams_atm_diff_atm_domains_log_write (AtmT_Conn_Type conn_type, char* connection_name, int qos_class)
	{
	char	conn_type_str [20];
	char	qos_class_string [256];
	char	conn_name_str [256];
	
	/** This function write a log message when there	**/
	/** is a connection crossing ATM boundries to 		**/
	/** reach the destination like an IP router.		**/
	FIN (ams_atm_diff_atm_domains_log_write (<args>));
	
	/* Obtain the QoS class name */
	ams_qos_class_index_to_string_convert (qos_class, qos_class_string);
	
	/* Obtain the Connection Type	*/
	ams_atm_conn_type_to_string_convert (conn_type, conn_type_str);
	
	/* Assign the name as Unassigned if not specified	*/
	if (connection_name == OPC_NIL)
		strcpy (conn_name_str, "Unspecified");
	else
		strcpy (conn_name_str, connection_name);

	/* Write the log	*/
	op_prg_log_entry_write (atm_prot_log_handle,
		"SYMPTOM(S):\n"
		" Cannot route call (%s) to destination\n"
		" of type (%s) for the requested Quality of\n"
		" Service class (%s)\n"
		"\n"
		"REASON(S):\n"
		" The (%s) connection has encountered a\n"
		" UNI node which is not the destination of the\n"
	   	" connection\n"
		"\n"
		"SUGGESTION(S):\n"
		" Make sure the source and destination of the\n"
		" connection (%s) are within the same\n"
		" ATM domain.\n",
		conn_name_str, conn_type_str, qos_class_string,
		conn_name_str, conn_name_str);
	
	FOUT;
	}

ATMC_EXPORT void
ams_atm_no_per_vc_queues_with_vsvd_mode_log_write (void)
	{
	/** This function writes a log indicating that	**/
	/** there are no per-VC queues of ABR service	**/
	/** category on this node when the VSVD mode is	**/
	/** set to ON for the ABR Feedback Scheme		**/
	FIN (ams_atm_no_per_vc_queues_with_vsvd_mode_log_write (void));
	
	/* Write the log	*/
	op_prg_log_entry_write (atm_feedback_log_handle,
		"SYMPTOM(S):\n"
		" There will be no flow control enabled on\n"
		" this node. This will result in there not\n"
		" being any throttling of traffic by this node.\n"
		"\n"
		"REASON(S):\n"
		" When the VSVD mode is enabled, all nodes along\n"
		" the path of the connection should have an\n"
		" ABR per-VC queue. There is no ABR per-VC\n"
		" queue configured on this node.\n"
		"\n"
		"SUGGESTION(S):\n"
		" Make sure that there are ABR per-VC queues configured\n"
		" on all nodes along the path of every connection that\n"
		" requires feedback with VSVD mode ON.\n"
		" To configure an ABR per-VC queue on this node,\n"
		" go to the Queue Configuration attribute and set the\n"
		" ABR queue number to per-VC.\n"
		"\n"
		" This simulation log will not be repeated\n");
	
	FOUT;
	}


ATMC_EXPORT void
ams_atm_per_vc_with_pq_not_allowed_log_write (void)
	{
	/** This function writes a log indicating that	**/
	/** priority queuing is not allowed with per-VC	**/
	/** queuing and that the per-VC queues have 	**/
	/** been changed to class based queues			**/
	FIN (ams_atm_per_vc_with_pq_not_allowed_log_write ());
	
	/* Write the log	*/
	op_prg_log_entry_write (atm_conf_log_handle,
		"SYMPTOM(S):\n"
		" There will be no per-VC queuing on this node\n"
		" as there is priority queuing enabled. The\n"
		" per-VC queue(s) will been changed to operate as\n"
		" class based queue(s).\n"
		"\n"
		"REASON(S):\n"
		" Priority queuing is not supported when there\n"
	    " are per-VC queue(s) configured on the specific\n"
		" port.\n"
		"\n"
		"SUGGESTION(S):\n"
		" 1. Make sure that there are no per-VC queue(s)\n"
		"    configured on any port on this node where\n"
		"    priority queuing is enabled.\n"
		" 2. If per-VC queue(s) are needed, then change the\n"
		"    queuing scheme on the specific port\n"
		"\n");
	
	FOUT;
	}

ATMC_EXPORT void
ams_ipif_vc_name_obsolete_log_write (Packet* pkptr, InetT_Address dest_address, 
	char* interface_name, char* vc_name)
	{
	static Boolean 	message_logged_once = OPC_FALSE; 
	char 			local_node_name [OMSC_HNAME_MAX_LEN];
	Objid			local_node_objid;
	char			dest_addr_str [INETC_ADDR_STR_LEN]; 
	
	/* A unicast packet in the ATM IPIF layer found a matching */
	/* layer 2 mapping for its destination IP address. However,*/
	/* the name specified in the layer 2 mapping does not      */
	/* correspond to any existing connection. This message will*/
	/* not be repeated. */
	
	FIN (ams_ipif_vc_name_obsolete_log_write (pkptr, vc_name)); 
	
	if (message_logged_once == OPC_FALSE)
		{
		/* Write the log only once. */
		message_logged_once = OPC_TRUE; 
		
		/* Obtain the node id of this process. */
		local_node_objid = op_topo_parent (op_id_self ()); 
	
		/* Obtain the name of the node. */
		oms_tan_hname_get (local_node_objid, local_node_name); 
	
		/* Prepare destination address for printing */
		inet_address_print (dest_addr_str, dest_address); 

		/* Write the log	*/
		op_prg_log_entry_write (atm_conf_log_handle,
		"WARNING(S):\n"
		" Packet destined for address (%s) is dropped \n"
		" at node (%s) at (sub)interface (%s). \n"
		"\n"
		"REASON(S):\n"
		" The VC (%s) configured in the layer 2 mapping  \n"
		" on the (sub)interface above does not correspond\n"
		" to any existent VC. \n"
		"\n"
		"SUGGESTION(S):\n"
		" 1. Re-assign the layer 2 mapping attribute to an existent \n"
		" 	 VC. It could have happened that the layer 2 mapping had\n"
		" 	 been assigned to a VC before the VC was removed.       \n"	
		"\n", dest_addr_str, local_node_name, interface_name, vc_name);	
		}

	FOUT; 
	}	

ATMC_EXPORT void
ams_ipif_no_layer2_map_found_log_write (Packet* pkptr, InetT_Address dest_address, 
	char* interface_name)
	{
	char 		local_node_name [OMSC_HNAME_MAX_LEN];
	Objid		local_node_objid; 
	char		dest_addr_str [INETC_ADDR_STR_LEN]; 
	
	/* A unicast packet in the ATM IPIF layer found no matching */
	/* layer 2 mapping for its destination IP address. Log this */
	/* occurence before dropping the packet. 					*/
	FIN (ams_ipif_no_layer2_map_found_log_write(pkptr)); 
	
	/* Obtain the node id of this process. */
	local_node_objid = op_topo_parent (op_id_self ()); 
	
	/* Obtain the name of the node. */
	oms_tan_hname_get (local_node_objid, local_node_name); 
	
	/* Prepare destination address for printing */
	inet_address_print (dest_addr_str, dest_address); 
	
	/* Write the log	*/
	op_prg_log_entry_write (atm_conf_log_handle,
		"WARNING(S):\n"
		" Unicast packet destined for address (%s) is dropped \n"
		" at node (%s) at (sub)interface (%s). \n"
		"\n"
		"REASON(S):\n"
		" No VC configured in the Layer 2 Mapping matches\n"
		" the packet's destination address. 			 \n"	
		"\n"
		"SUGGESTION(S):\n"
		" 1. Make sure the interface or subinterface mentioned    \n"
		" 	 is configured to match the destination IP address of \n"
		" 	 the packet being dropped.                            \n"	
		" 2. Make sure a catch-all PVC is configured on the       \n"
		"    interface or subinterface mentioned above. \n"	
		"\n", dest_addr_str, local_node_name, interface_name);
	
	FOUT; 
	}
