/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/frelay/frms_notif_log_support.ex.c (46507 bytes, 1357 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 * Taken in by the bulk import (sim/tools/opnet/bulk_import.py) for frms_mgmt_v2.
 */
/** frms_notif_log_support.ex.c					**/
/** Frame Relay Model Suite support package		**/
/** for simulation notification logging.		**/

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
#include "ip_addr_v4.h"
#include "frms_interfaces_v2.h"

/** Global data.						**/

/* Simulation notification log handle.			*/
Log_Handle	frms_pvc_conf_log_handle;
Log_Handle	frms_attr_setting_log_handle;

/* Protocol error notification log handles.		*/
Log_Handle	frms_congestion_log_handle;
Log_Handle	frms_packet_drop_log_handle;

/* Results-oriented error notification log handles.	*/
Log_Handle	frms_results_log_handle;
Log_Handle	frms_perf_results_log_handle;

Log_Handle	frms_iwf_handle;

/** Macro definitions.			**/
#define		FRMSC_CONF_LOG_LIMIT	"FR Configuration Log Message Limit"
#define		FRMSC_PROTO_LOG_LIMIT	"FR Protocol Log Message Limit"
#define		FRMSC_RESULTS_LOG_LIMIT	"FR Results Log Message Limit"
#define		FRMSC_LOW_LEV_LOG_LIMIT	"FR Low-Level Log Message Limit"

/** Funtion Declarations.		**/

/** Externally Callable Procedures.	**/
void
frms_pvc_dlci_misconfiguration_log_write (char * pvc_name, int input_dlci)
    {
    /**	This function is called when the DLCI values are verified for each 	**/
	/** PVC. It prints a error log message in the case of a value out of	**/
	/** range that was reassigned automatically.		   					**/
	FIN (frms_pvc_dlci_misconfiguration_log_write (pvc_name));

    /*	Generate a log entry.				       							*/
    op_prg_log_entry_write_options (frms_pvc_conf_log_handle,
		OPC_LOG_ENTRY_OPTION_NO_EVENT | OPC_LOG_ENTRY_OPTION_NO_TIME | OPC_LOG_ENTRY_OPTION_NO_NODE,
		"WARNING(S):\n"
		" 1. The Frame Relay PVC <%s> has a DLCI value\n"
		"    that is out of the range (%d through  %d).\n"
		"    This value cannot be accepted and was reassigned.\n"
		"\n"
		"CAUSE(S):\n"
		" The DLCI field in the PVC demand object\n"
		" was configured with a value of %d.\n"
		"\n"
		"SUGGESTIONS:\n"
		" Set a value between %d and %d\n"
		" or choose the Auto-assigned option.\n", 
		pvc_name,
		FRMSC_DLCI_ABSOLUTE_MIN,
		FRMSC_DLCI_USER_MAX,
		input_dlci,
		FRMSC_DLCI_ABSOLUTE_MIN,
		FRMSC_DLCI_USER_MAX
		);

    FOUT;
    }

void
frms_notification_log_init ()
    {
    int				fr_conf_log_limit    = 64;
    int				fr_proto_log_limit   = 128;
    int				fr_results_log_limit = 128;
    int				fr_low_lev_log_limit = 32;
    static Boolean	frms_notif_log_initialized = OPC_FALSE;

    /**	Initializes handles used for simulation notification	**/
    /**	logging.  Creates a log handle for each distinct tuple	**/
    /**	(i.e., <Category, Class, Subclass>) -- these handles	**/
    /**	are later used by the FR  models to log messages.		**/
    FIN (frms_notification_log_init ());

    /*	Create log handles if not already created.				*/
    if (frms_notif_log_initialized == OPC_FALSE)
		{
		/* Set flag to prevent re-initialization.				*/
		frms_notif_log_initialized = OPC_TRUE;

		/* If specified, obtain the values set for the maximum	*/
		/* number of log entries on a per "category" basis.		*/
		if (op_ima_sim_attr_exists (FRMSC_CONF_LOG_LIMIT))
		    op_ima_sim_attr_get (OPC_IMA_INTEGER, FRMSC_CONF_LOG_LIMIT, &fr_conf_log_limit);
	
		if (op_ima_sim_attr_exists (FRMSC_PROTO_LOG_LIMIT))
		    op_ima_sim_attr_get (OPC_IMA_INTEGER, FRMSC_PROTO_LOG_LIMIT, &fr_proto_log_limit);
	
		if (op_ima_sim_attr_exists (FRMSC_RESULTS_LOG_LIMIT))
		    op_ima_sim_attr_get (OPC_IMA_INTEGER, FRMSC_RESULTS_LOG_LIMIT, &fr_results_log_limit);
	
		if (op_ima_sim_attr_exists (FRMSC_LOW_LEV_LOG_LIMIT))
		    op_ima_sim_attr_get (OPC_IMA_INTEGER, FRMSC_LOW_LEV_LOG_LIMIT, &fr_low_lev_log_limit);
	
		/* Configuration related notification handles.			*/
		frms_pvc_conf_log_handle = op_prg_log_handle_create (OpC_Log_Category_Configuration, 
			"Frame_Relay", "PVC_Setup", fr_conf_log_limit);
		frms_attr_setting_log_handle = op_prg_log_handle_create (OpC_Log_Category_Configuration, 
			"Frame_Relay", "Attribute_Settings", fr_conf_log_limit);
		
		/* Protocol error notification log handles.				*/
		frms_congestion_log_handle = op_prg_log_handle_create (OpC_Log_Category_Protocol, 
			"Frame_Relay", "Congestion", fr_proto_log_limit);
		frms_packet_drop_log_handle = op_prg_log_handle_create (OpC_Log_Category_Protocol, 
			"Frame_Relay", "Packet_Drop", fr_proto_log_limit);
	
		/* Results-oriented error notification log handles.		*/
		frms_results_log_handle = op_prg_log_handle_create (OpC_Log_Category_Results, 
			"Frame_Relay", "No_Results", fr_results_log_limit);
		frms_perf_results_log_handle = op_prg_log_handle_create (OpC_Log_Category_Results, 
			"Frame_Relay", "Performance", fr_results_log_limit);
	
		frms_iwf_handle = op_prg_log_handle_create (OpC_Log_Category_Configuration, 
			"Frame_Relay", "ATM Interface", fr_conf_log_limit);
		}

    FOUT;
    }


void
frms_support_sim_eff_log_write (FrmsT_Sim_Eff_Mode fr_sim_eff_mode)
    {
    const char *	log_message;
    static Boolean	frms_support_sim_eff_log_displayed = OPC_FALSE;

    /**	Generates a notification log message to indicate the	**/
    /**	impact of choosing the specified simulation efficiency	**/
    /**	mechanism.												**/
    FIN (frms_support_sim_eff_log_write (fr_sim_eff_mode));

    /*  If a simulation efficiency mode which disables packet   */
    /*  flow over frame relay links is turned on, then			*/
    /*	generate a notification log message.					*/
    if (frms_support_sim_eff_log_displayed == OPC_FALSE)
		{
		/* Set flag to avaoid duplicate message generaion.		*/
		frms_support_sim_eff_log_displayed = OPC_TRUE;
	
		/* Create the log message contents.						*/
		if (fr_sim_eff_mode == FrmsC_All_Sim_Eff_Modes_On)
		    log_message = "All Sim Efficiencies";
		else
		    log_message = "Transmission Efficiency";
	
		op_prg_log_entry_write_options (frms_results_log_handle,
			OPC_LOG_ENTRY_OPTION_NO_EVENT | OPC_LOG_ENTRY_OPTION_NO_TIME | OPC_LOG_ENTRY_OPTION_NO_NODE,
		    "SYMPTOM(S):\n"
		    " 1. No frame relay link statistics.\n"
		    " 2. No packet-flow animation on frame\n"
		    "    relay links.\n"
		    "\n"
		    "CAUSE(S):\n"
		    " \"FR Sim Efficiency\" simulation attribute\n"
		    " is set to \"%s\".\n"
		    "\n"
		    "SUGGESTIONS:\n"
		    " Set \"FR Sim Efficiency\" simulation \n"
			" attribute to either \"Timer Management\n"
			" Efficiency\" or \"No Sim Efficiency\".\n"
		    "\n"
		    " Refer to the properties of the simulation\n"
		    " attribute \"FR Sim Efficiency\" for more\n"
		    " details on the possible settings.\n",
		    log_message);
		}

    FOUT;
    }


void
frms_ipif_no_pvc_pkt_drop_log_write (const char* interface_name)
    {
    static Boolean	ipif_pkt_drop_log_printed = OPC_FALSE;

    /**	Generates a notification log message to indicate that	**/
    /**	no Network PVC Configuration has been specified.		**/
    FIN (frms_frad_mgr_no_pvc_conf_log_write (interface_name));

    /*	Check if the flag to indicate that atleast one PVC		*/
    /*	setup has been specified in the system.					*/
    if (ipif_pkt_drop_log_printed != OPC_TRUE)
		{
		/* Indicate that the error has been printed.			*/
		ipif_pkt_drop_log_printed = OPC_TRUE;
	
		/* None of the nodes in the network specified and PVC	*/
		/* configuration. It is essential for a frame relay		*/
		/* network model to contain PVC definitions.			*/
		op_prg_log_entry_write (frms_pvc_conf_log_handle, 
		    "WARNING:\n"
			" Discarding all IP datagrams going out from\n"
			" the interface %s. \n"	
			"\n"
			"CAUSE(S):\n"
		    " (1) Missing or Incomplete Frame Relay PVC \n"
			"  	  Specification for data transfer from  \n"
			"     this node.   							\n"
		    "\n"
			" (2) If there are multiple routes to the PVC \n"
			"     destination via multiple interfaces, then \n"
			"     only one of the routes will be selected. \n"
			"     In such a case, this log is likely to be \n"
			"     caused due to broadcast routing traffic  \n"
			" 	  and can be ignored. \n"		
			" \n"
		    " It is required to setup PVCs in order\n"
		    " to initiate data transfer through a\n"
		    " Frame Relay network.\n"
		    "\n"
		    "POTENTIAL PROBLEM(S):\n"
		    " 1. No Application-level data transfer.\n"
		    " 2. No packet-flow animation on Frame\n"
		    "    Relay links.\n"
		    "\n"
		    "SUGGESTIONS:\n"
		    " Ensure that any layer-2 mappings specified\n"
			" are accurate. \n"
			"\n"
			" This message will not be repeated.\n",
			interface_name
			);
		}

	FOUT;
	}

void
frms_frad_mgr_missing_pvc_conf_log_write (const char* source_frad, const char* dest_frad)
    {
    /**	Generates a notification log message to indicate that	**/
    /**	the PVC Configuration that was specified has bypassed	**/
	/**	an intermediete FRAD module through which the data needs**/
	/** to be sent.												**/
    FIN (frms_frad_mgr_missing_pvc_conf_log_write (char*, char*));

	/* None of the nodes in the network specified and PVC	*/
	/* configuration. It is essential for a frame relay		*/
	/* network model to contain PVC definitions.			*/
	op_prg_log_entry_write (frms_pvc_conf_log_handle, 
	    "ERROR(S):\n"
		" This node was not specified as a dest \n"
		" FRAD in the PVC configuration table.	\n"
		" Due to the network configuration the  \n"
		" frames originating at <%s> 			\n"
		" have to go through this node to reach	\n"
		" <%s>, the destination.				 \n"
		"\n"
		"CAUSE(S):\n"
	    " Frame Relay PVCs are to be configured \n"
		" between every hop of the route.		\n"
		" The only devices that can be seen as  \n"
		" a transparent nodes are the Frame Relay\n"
		" switches.								\n"
	    "\n"
		" In the present scenario it is possible\n"
		" that the intermediate node is a router\n"
		" and not a switch. Therefore a PVC has \n"
		" to be set up between the previous FRAD\n"
		" in this route and this node. 			\n"
	    "\n"
	    "SUGGESTIONS:\n"
	    " A PVC has to be set up between a source\n"
		" and an intermediate node if the node is\n"
		" is any device other than a Frame Relay \n"
		" switch.			 					\n",
		source_frad,
		dest_frad);

	FOUT;
	}

void
frms_frad_mgr_no_pvc_conf_log_write ()
    {
    static Boolean	frms_pvc_conf_setup_error_printed = OPC_FALSE;

    /**	Generates a notification log message to indicate that	**/
    /**	no Network PVC Configuration has been specified.		**/
    FIN (frms_frad_mgr_no_pvc_conf_log_write ());

    /*	Check if the flag to indicate that atleast one PVC		*/
    /*	setup has been specified in the system.					*/
    if (frms_pvc_conf_setup_error_printed != OPC_TRUE)
		{
		/* Indicate that the error has been printed.			*/
		frms_pvc_conf_setup_error_printed = OPC_TRUE;
	
		/* None of the nodes in the network specified and PVC	*/
		/* configuration. It is essential for a frame relay		*/
		/* network model to contain PVC definitions.			*/
		op_prg_log_entry_write (frms_pvc_conf_log_handle, 
		    "ERROR(S):\n"
		    " Missing Frame Relay PVC Specification.\n" 
		    "\n"
		    " It is required to setup PVCs in order\n"
		    " to initiate data transfer though a\n"
		    " Frame Relay network.\n"
		    "\n"
		    "POTENTIAL PROBLEM(S):\n"
		    " 1. No Application-level data transfer\n"
		    "    can take place.\n"
		    " 2. No packet-flow animation on Frame\n"
		    "    Relay links.\n"
		    "\n"
		    "SUGGESTIONS:\n"
		    " You can setup PVCs locally or globally\n"
		    " on any frame relay node (except switch)\n"
		    " using the \"Network PVC Configuration\"\n"
		    " attribute.");	
		}

    FOUT;
    }


void
frms_default_pvc_selection_log_write (const char* src_name, const char* dst_name, const char* pvc_char_name)
	{
	/**	Generates log messages when an incorrect PVC	**/
	/** characteristic is specified for it.				**/					
	FIN (frms_default_pvc_selection_log_write (src_name, dst_name, pvc_char_name));

	op_prg_log_entry_write_options (frms_attr_setting_log_handle,
		OPC_LOG_ENTRY_OPTION_NO_EVENT | OPC_LOG_ENTRY_OPTION_NO_TIME | OPC_LOG_ENTRY_OPTION_NO_NODE,
		"ERROR(S):\n"
		" Invalid PVC characteristics name specified\n"
		" for the following configuration:\n"
		"   Source Name: %s\n"
		"   Destination Name: %s\n"
		"   Specified Characteristic: %s\n"
		"\n"
		"REMEDIAL ACTION(S):\n"
		" Setting PVC characteristics pattern to\n"
		" a \"Default\" setting. Using this setting\n"
		" all higher layer traffic destined for the\n"
		" above node can be sent on the defined PVC.\n"
		"\n"
		"SUGGESTIONS:\n"
		" Using the \"PVC Characteristics Definition\"\n"
		" attribute on the \"FR PVC Config\" object\n"
		" create a new PVC configuration entry to\n"
		" match the above specifications.\n",
		src_name, dst_name, pvc_char_name);

	FOUT;
	}

void
frms_frad_conn_incorrect_pvc_param_log_write (double cir, double cbs, double ebs)
    {
    /**	Generates a notification log message to indicate that	**/
    /**	the Network PVC Configuration congestion parameters		**/
    /**	are incorrecly specified. Highlights the effect of		**/
    /**	using Zero CIR approach as the result of this.			**/	
    FIN (frms_frad_conn_incorrect_pvc_param_log_write (cir, cbs, ebs));

    /*	Create a log entry.					*/
    op_prg_log_entry_write (frms_attr_setting_log_handle,
        "ERROR(S):\n"
		" Incorrect combination of input parameters\n"
        " specified for PVC subscription:\n"
        "   CIR = %d bits/sec\n"
        "   Bc  = %d bits\n"
        "   Be  = %d bits\n"
        "\n"
		"REMEDIAL ACTION(S):\n"
		" Setting subscription time parameters to\n"
        " follow a \"Zero CIR\" implementation:\n"
        "   CIR = 0 bits/sec\n"
        "   Bc  = 0 bits\n"
        "   Be  = 0 bits\n" 
		"\n"
        "EFFECT(S):\n"
		" As a result of \"Zero CIR\":\n"
		" 1. No frames will be discarded at the\n"
        "    source FRAD.\n"
        " 2. All forwarded packets will be marked\n"
		"    discard eligible (DE).\n"
		"\n"
		"SUGGESTIONS:\n"
        " The congestion parameter values assignment\n"
        " should follow one of the following\n"
        " combinations:\n"
        "         CIR           Bc            Be\n"
        "         ---           --            --\n"
        "  (i)    > 0           > 0        > or = 0\n"
        " (ii)    = 0      > or = 0        > or = 0\n"
        " where:\n"
        "    CIR is the Committed Information Rate,\n"
        "     Bc is the Committed Burst Size,\n"
        "     Be is the Excess Burst Size\n"
        " You may reset the PVC parameters to other\n"
		" values conforming to the above rules and\n"
		" re-run this simulation.\n",
        (int) cir, (int) cbs, (int) ebs);

    FOUT;
    }


void
frms_frad_mgr_appl_name_spec_log_write (const char* appl_name)
    {
    /**	Generates a notification log message to indicate that	**/
    /**	the Network PVC Configuration parameters are not set	**/
    /** correctly.						**/
    FIN (frms_frad_mgr_appl_name_spec_log_write (appl_name));

     /*	Generate a simulation notification log message.	*/
     op_prg_log_entry_write (frms_pvc_conf_log_handle, 
		 "ERROR(S):\n"
		 " Invalid application name (%s) specified\n"
		 " for a PVC specification.\n"
		 "\n"
		 "SUGGESTIONS:\n"
		 " The application name specification is\n"
		 " based on the type of interface directly\n"
		 " above Frame Relay. For example:\n"
		 "   1. \"IP over FR (ip)\"\n"
		 "   2. \"Direct over FR (tpal)\"\n"
		 "   3. \"Generic Application (generic)\"\n"
		 "\n"
		 " This specification should NOT be confused\n"
		 " with the \"Application Layer\" specification\n"
		 " (e.g., E-mail, FTP etc.)\n"
		 "\n"
		 " Thus, for IP-based models set it as:\n"
		 "    \"IP over FR\"\n"
		 " and for Frame Relay station models set it as:\n"
		 "    \"Generic Application\"\n"
		 "\n"
		 " If you are using tailored applications,\n"
		 " then make sure that this application (%s)\n"
		 " has been defined at the higher layer\n"
		 " application attributes.\n",
		 appl_name, appl_name);

     FOUT;
    }

void
frms_fr_frad_name_spec_log_write (int row_index, const char* pvc_name,
	const char* frad_name, int attr_type)
    {
    /**	Generates a notification log message to indicate that	**/
    /**	the Network PVC Configuration or Network PVC		**/
    /** Congifuration File parameters are not set correctly.	**/
    /** Specifically, it logs the case where the source and	**/
    /**	destination of a PVC are set as same node.		**/
    FIN (frms_fr_frad_name_spec_log_write (row_index, frad_name, attr_type))

    /*	Generate a simulation notification log message.	*/
	if (attr_type == FRMSC_PVC_CONF_ATTR)
		{  
		/* row_index is not-applicable, but use pvc_name */
		op_prg_log_entry_write_options (frms_pvc_conf_log_handle, 
		   OPC_LOG_ENTRY_OPTION_NO_EVENT | OPC_LOG_ENTRY_OPTION_NO_TIME | OPC_LOG_ENTRY_OPTION_NO_NODE,
			"ERROR(S):\n"
		    " Invalid source and destination names\n"
		    " specified as end points of PVC [%s].\n"
		    "\n"
		    " The source and destination of a PVC\n"
		    " cannot be the same node.\n"
		    "\n"
		    "SUGGESTIONS:\n"
		    " Currently, these have been set to the\n"
		    " same name - %s. (Note that the\n"
		    " \"Auto-Assigned\" specification\n"
		    " denotes the node at which the PVC\n"
		    " configuration has been specified.)\n",
		    pvc_name, frad_name);
		}
	else if (attr_type == FRMSC_PVC_CONF_FILE_ATTR)		
	    {
		/* row_index specifies i-th entry in file	*/
		/* pvc_name may or may not be specified.	*/		
		op_prg_log_entry_write (frms_pvc_conf_log_handle, 
			"ERROR(S):\n"
		    " Invalid source and destination names\n"
		    " specified as end points of a PVC.\n"
		    "\n"
		    " The source and destination of a PVC\n"
		    " cannot be the same node.\n"
		    "\n"
		    "SUGGESTIONS:\n"
		    " Modify the PVC specification defined by\n"
		    " the [%d] line of the PVC Configuration File\n"
		    " attribute to contain different\n"
		    " source and destination FRAD names.\n"
		    "\n"
		    " Currently, these have been set to the\n"
		    " same name - %s.\n",
		    row_index, frad_name);
		}

    FOUT;
    }


void
frms_fr_src_frad_name_spec_log_write (int row_index, const char* frad_name, int attr_type)
    {
    /**	Generates a notification log message to indicate that	**/
    /**	the Network PVC Configuration parameters are not set	**/
    /** correctly. Specifically, it logs the case where the	**/
    /**	source FRAD of a PVC are set to some unknown name.	**/
    FIN (frms_fr_src_frad_name_spec_log_write (row_index, frad_name, attr_type))

    /*	Generate a simulation notification log message.	*/
	if (attr_type == FRMSC_PVC_CONF_ATTR)
		{
		op_prg_log_entry_write_options (frms_pvc_conf_log_handle, 
		    OPC_LOG_ENTRY_OPTION_NO_EVENT | OPC_LOG_ENTRY_OPTION_NO_TIME | OPC_LOG_ENTRY_OPTION_NO_NODE,
			"ERROR(S):\n"
		    " Invalid source FRAD name (%s)\n"
		    " specified on the line [%d] of the\n"
		    " Network PVC Configuration attribute.\n"
		    "\n"
		    " The source FRAD should be a valid node\n"
		    " in the network representing a Frame Relay\n"
		    " Access Device (FRAD).\n"
		    "\n"
		    "SUGGESTION(S):\n"
		    " Modify the PVC specification defined by\n"
		    " the [%d] line of the PVC Configuration\n"
		    " attribute to contain a valid source\n"
		    " FRAD node name.\n",
		    frad_name, row_index, row_index);
		}
    else if (attr_type == FRMSC_PVC_CONF_FILE_ATTR)
		{
		op_prg_log_entry_write (frms_pvc_conf_log_handle, 
		    "ERROR(S):\n"
		    " Invalid source FRAD name (%s)\n"
		    " specified on the line [%d] of the\n"
		    " Network PVC Configuration File attribute.\n"
		    "\n"
		    " The source FRAD should be a valid node\n"
		    " in the network representing a Frame Relay\n"
		    " Access Device (FRAD).\n"
		    "\n"
		    "SUGGESTION(S):\n"
		    " Modify the PVC specification defined by\n"
		    " the [%d] line of the PVC Configuration File\n"
		    " attribute to contain a valid source\n"
		    " FRAD node name.\n",
		    frad_name, row_index, row_index);
		}

    FOUT;
    }

void
frms_frad_mgr_nil_route_ptr_log_write (const char* src_frad, const char* dest_frad, int row_index)
    {
    /**	Generates a notification log message to indicate that	**/
    /**	the Network PVC Configuration parameters are not set	**/
    /** correctly. Specifically, it logs the case where the	**/
    /**	source FRAD of a PVC are set to some unknown name.	**/
    FIN (frms_frad_mgr_nil_route_ptr_log_write (src_frad, dest_frad, row_index))

    /*	Generate a simulation notification log message.	*/
    op_prg_log_entry_write_options (frms_pvc_conf_log_handle, 
        OPC_LOG_ENTRY_OPTION_NO_EVENT | OPC_LOG_ENTRY_OPTION_NO_TIME | OPC_LOG_ENTRY_OPTION_NO_NODE,
		"ERROR(S):\n"
        " No known route exists between (%s)\n"
        " and (%s) specified in the row [%d]\n"
        " of the Network PVC Configuration  \n"
		" attribute.\n"
		"\n"
		" The source and destination frad   \n"
		" names should be unique across the \n"
		" entire the network. They should be \n"
		" names of valid Frame Relay Access \n"
		" Devices (FRADs) present in the    \n"
		" network.\n"
        "\n"
        "SUGGESTION(S):\n"
		" Modify the PVC specification entry\n"
        " in row [%d] of the PVC Configuration\n"
        " attribute to contain a valid and \n"
		" and unique source and destination \n"
		" FRAD node names.\n",
   	     src_frad, dest_frad, row_index, row_index);

    FOUT;
    }

void
frms_fr_dst_frad_name_spec_log_write (int row_index, const char* frad_name, int attr_type)
    {
    /**	Generates a notification log message to indicate that	**/
    /**	the Network PVC Configuration parameters are not set	**/
    /** correctly. Specifically, it logs the case where the	**/
    /**	destination FRAD of a PVC are set to some unknown name.	**/
    FIN (frms_fr_dst_frad_name_spec_log_write (row_index, frad_name, attr_type));

    /*	Generate a simulation notification log message.			*/
	if (attr_type == FRMSC_PVC_CONF_ATTR)
		{
		op_prg_log_entry_write_options (frms_pvc_conf_log_handle, 
		    OPC_LOG_ENTRY_OPTION_NO_EVENT | OPC_LOG_ENTRY_OPTION_NO_TIME | OPC_LOG_ENTRY_OPTION_NO_NODE,
			"ERROR(S):\n"
		    " Invalid destination FRAD name (%s)\n"
		    " specified on the line [%d] of the\n"
		    " Network PVC Configuration attribute.\n"
		    "\n"
		    " The source FRAD should be a valid node\n"
		    " in the network representing a Frame Relay\n"
		    " Access Device (FRAD).\n"
		    "\n"
		    "SUGGESTIONS:\n"
		    " Modify the PVC specification defined by\n"
		    " the [%d] line of the PVC Configuration\n"
		    " attribute to contain a valid source\n"
		    " FRAD node name.\n",
		    frad_name, row_index, row_index);
		}
	else if (attr_type == FRMSC_PVC_CONF_FILE_ATTR)
		{
		op_prg_log_entry_write (frms_pvc_conf_log_handle, 
		    "ERROR(S):\n"
		    " Invalid destination FRAD name (%s)\n"
		    " specified on the line [%d] of the\n"
		    " Network PVC Configuration File attribute.\n"
		    "\n"
		    " The source FRAD should be a valid node\n"
		    " in the network representing a Frame Relay\n"
		    " Access Device (FRAD).\n"
		    "\n"
		    "SUGGESTIONS:\n"
		    " Modify the PVC specification defined by\n"
		    " the [%d] line of the PVC Configuration File\n"
		    " attribute to contain a valid source\n"
		    " FRAD node name.\n",
		    frad_name, row_index, row_index);
		}


    FOUT;
    }


void
frms_fr_invalid_pvc_spec_log_write (int row_index, const char* pvc_name, 
	const char* error_str, int attr_type)
    {
    /**	Generates a notification log message to indicate that	**/
    /**	the Network PVC Configuration parameters are not set	**/
    /** correctly. Specifically, it logs the case where the	**/
    /**	destination FRAD of a PVC are set to some unknown name.	**/
    FIN (frms_frad_node_objid_and_subintf_index_get (<args>));

    /*	Generate a simulation notification log message.			*/
	if (attr_type == FRMSC_PVC_CONF_ATTR)
		{
		op_prg_log_entry_write_options (frms_pvc_conf_log_handle, 
		    OPC_LOG_ENTRY_OPTION_NO_EVENT | OPC_LOG_ENTRY_OPTION_NO_TIME | OPC_LOG_ENTRY_OPTION_NO_NODE,
			"ERROR(S):\n"
			"   The PVC named [%s]\n" 
			"   is invalid.\n"
			"\n"
			"REASON(S):\n"
			"%s"
		    "\n"
		    "SUGGESTIONS:\n"
		    "  (1) Modify the PVC specification.\n"
			"  (2) Use \"Verify Links...\" to ensure\n"
			"      that all frame relay devices in the \n"
			"      network are properly connected.\n",
		    pvc_name, error_str);
		}
	else if (attr_type == FRMSC_PVC_CONF_FILE_ATTR)
		{
		op_prg_log_entry_write (frms_pvc_conf_log_handle, 
		    "ERROR(S):\n"
			"   The PVC named [%s] with\n"
			"   number [%d] specified in\n"
			"   the PVC Configuration file is invalid\n"
			"\n"
			"REASON(S):\n"
			"%s"
		    "\n"
		    "SUGGESTIONS:\n"
		    "   Modify the PVC specification in the\n"
		    "   file to rectify the problem.\n",
		    pvc_name, row_index, error_str);
		}
    FOUT;
    }


void
frms_frad_conn_pkt_drop_log_write (SimT_Pk_Id pkt_id, const char* dest_name, double cir, double cbs, double ebs)
    {
    static Boolean		frms_frad_conn_pk_drop_logged = OPC_FALSE;

    /**	Generates a notification log message to indicate that	**/
    /**	there is packet discarding somewhere in the network.	**/
    FIN (frms_frad_conn_pkt_drop_log_write (pkt_id, dest_name, cir, cbs, ebs));

    /*	Generate a log entry.				       				*/
    if (frms_frad_conn_pk_drop_logged == OPC_FALSE)
 		{
		/* Set the flag to indicate that for similar subsequent		*/
		/* errors, do not log this big message; instead just	*/
		/* give a one liner.										*/
        frms_frad_conn_pk_drop_logged = OPC_TRUE;

		/* Write the notification log message.			*/
		op_prg_log_entry_write (frms_packet_drop_log_handle, 
		    "BEHAVIOR:\n"
		    " Dropping frame relay packet ID (" SIMC_PK_ID_FMT ") destined\n"
		    " for node (%s).\n"
		    "\n"
		    "POSSIBLE EFFECT(S):\n"
		    " 1. No application-layer data transfer.\n"
		    " 2. Transport layer retransmissions.\n"
 		    "\n"
		    "REASON(S):\n"
		    " Sending this packet will violate this PVC's\n" 
		    " parameters:\n"
		    "\n"
		    "     CIR = %d bits/sec\n"
		    "     Bc  = %d bits, and\n"
		    "     Be  = %d bits.\n"
 		    "\n"
		    " You can only send a maximum of %d bits\n"
		    " in %.2f seconds.\n"
		    "\n"
		    "SUGGESTIONS:\n"
		    " Modify the PVC parameters to allow more\n"
		    " traffic to be transmitted:\n"
		    "\n"
		    " 1. Maximum transfer rate is (Bc + Be) bits\n"
		    "    every (Bc/CIR) seconds.\n"
		    "\n"
		    " 2. Use \"Zero CIR\" specification to avoid\n"
		    "    all packet discards. To specify \"Zero CIR\"\n"
		    "    option, set CIR, Bc, and Be to 0.0. All\n" 
		    "    frames will be marked discard eligible.\n"
			"\n"
			" 3. This message will not be repeated for subsequent\n"
			"    packets being dropped by this node or by other\n"
			"    nodes. View \"Residual Error Rate\" statistic\n"	
			"    to monitor amount of traffic being dropped on a PVC.\n"
		    "\n",
		    pkt_id, dest_name, (int) cir, (int) cbs, (int) ebs, 
			(int) (cbs+ebs), (double) cbs/cir);
        }

    FOUT;
    }


void
frms_ipif_unmap_ip_addr_pkt_drop_log_write (SimT_Pk_Id pkt_id, const char* dest_ip_addr)
    {
    /**	Generates a notification log message to indicate that	**/
    /**	the destination IP address requested by IP cannot be	**/
    /**	mapped into a node supporting frame relay services.		**/
    FIN (frms_ipif_unmap_ip_addr_pkt_drop_log_write (pkt_id, dest_ip_addr));

    /*	Generate a log entry.				       				*/
    op_prg_log_entry_write (frms_packet_drop_log_handle,
		"BEHAVIOR:\n"
		" Discarding IP datagram [packet ID " SIMC_PK_ID_FMT "]\n"
		" destined for the following IP interface\n"
   	    " address:\n"
		"     %s\n"
		"\n"
		"POSSIBLE EFFECTS:\n"
		" 1. No application-layer data transfer.\n"
		" 2. Transport layer retransmissions.\n"
		"\n"
		"CAUSE(S):\n"
		" Unable to translate this IP address\n"
		" to a node supporting Frame Relay.\n"
		"\n"
		"SUGGESTIONS:\n"
		" 1. Make sure that the node with the IP\n"
		"    interface address (%s)\n"
		"    supports Frame Relay.\n"
		"\n"
		" 2. Choose the applications' destination\n"
		"    node to be a node providing Frame\n"
		"    Relay interfaces.\n"
		"\n"
		"3.  This node may have taken a wrong forwarding     \n"
		"    decision. Check the IP forwarding table on      \n"
		"    on this node. For instance, it is possible      \n"  
		"    that a destination address has been incorrectly \n"
		"    summarized. \n",
		pkt_id, dest_ip_addr, dest_ip_addr);
	
    FOUT;
    }


void
frms_frad_unavail_pvc_pkt_drop_log_write (SimT_Pk_Id pkt_id,
	const char* dest_frad_name, const char* src_frad_name)
	{
	static Boolean message_written = OPC_FALSE; 
	/** Generates a notification log message to indicate that **/
	/** a PVC could not be found to handle the packets coming **/
	/** from the layer above the FRAD.    **/
	
	FIN (frms_frad_unavail_pvc_pkt_drop_log_write ()); 
	
	/* Make sure log message is not repeated for each packet. */
	if (message_written == OPC_FALSE)
		{
		message_written = OPC_TRUE; 
		/* Generate a log entry. */
		op_prg_log_entry_write (frms_packet_drop_log_handle,
			"ERROR(S):\n"
			" Discarding packet [packet ID " SIMC_PK_ID_FMT "]\n"
			" destined for FRAD \n"
			" %s. \n"	
			"\n"
			"POSSIBLE EFFECTS:\n"
			" 1. No application-layer data transfer.\n"
			" 2. Transport layer retransmissions.\n"
			"\n"
			"CAUSE(S):\n"
			" A PVC could not be found to forward an\n"	
			" incoming datagram to the destination FRAD\n"
			" specified above.\n"
			"\n"
			"SUGGESTIONS:\n"
			" 1. Create a PVC between the following\n"
			"    FRAD nodes:\n"
			"    \"%s\" and \"%s\"\n"
			"    with the \"Default\" characteristics.\n"
			"\n"
			" 2. The PVC defined for this network may\n"
			"    not be configured yet. Increase the\n"
			"    application \"Start Time\" to allow\n"
			"    network configuration.\n"
			"\n"
			" 3. This message will not be repeated for\n"
			"    packets dropped for the stated reason\n"
			"    at this node or at any other nodes.\n",
			pkt_id, dest_frad_name, src_frad_name, dest_frad_name); 
		}

	FOUT; 
	}



void
frms_ipif_unavail_pvc_pkt_drop_log_write (SimT_Pk_Id pkt_id, const char* dest_ip_addr, 
	const char* dest_frad_name, const char* src_frad_name)
    {
    /**	Generates a notification log message to indicate that	**/
    /**	a PVC could not be found to send higher layer packets	**/
    /**	to the FRAD layer.										**/
    FIN (frms_ipif_unavail_pvc_pkt_drop_log_write (pkt_id, dest_ip_addr, 
		dest_frad_name, src_frad_name));

	/*	Generate a log entry.				   			    	*/
	op_prg_log_entry_write (frms_packet_drop_log_handle,
		"ERROR(S):\n"
		" Discarding IP datagram [packet ID " SIMC_PK_ID_FMT "]\n"
		" destined for the following IP address:\n"
		"     %s\n"
		" This is one of the IP interfaces on\n"
		" the following node:\n"
        "     %s\n"
		"\n"
		"POSSIBLE EFFECTS:\n"
		" 1. No application-layer data transfer.\n"
		" 2. Transport layer retransmissions.\n"
		"\n"
		"CAUSE(S):\n"
		" A PVC could not be found to forward an\n"
		" incoming datagram. There could be many\n"
		" reasons for not finding a PVC:\n"
		"\n"
		" 1. No PVCs have been defined between\n"
		"    \"%s\" and \"%s\".\n"
		" 2. The PVCs defined between these nodes\n"
		"    do not support the characteristics\n"
		"    demanded by the incoming IP datagram\n"
		"\n"
		"SUGGESTIONS:\n"
		" 1. Create a PVC between the following\n"
		"    FRAD nodes:\n"
		"       \"%s\" and \"%s\"\n"
		"    with the \"Default\" characteristics.\n"
		"\n"
		" 2. The PVC defined for this network may\n"
		"    not be configured yet. Increase the\n"
		"    application \"Start Time\" to allow\n"
		"    network configuration.\n",
		pkt_id, dest_ip_addr, dest_frad_name, src_frad_name, 
		dest_frad_name, src_frad_name, dest_frad_name);

    FOUT;
    }



void
frms_switch_no_sw_info_pkt_drop_log_write (SimT_Pk_Id pkt_id)
    {
    /**	Generates a notification log message to indicate that	**/
    /**	a switching table may not be fully configured yet.		**/
    /**	Increasing the "Start Time" specification for the		**/
    /**	application may help avoid this error.		       		**/
    FIN (frms_switch_no_sw_info_pkt_drop_log_write ());

   	 /*	Generate a log entry.				       				*/
   	 op_prg_log_entry_write (frms_packet_drop_log_handle,
		"BEHAVIOR:\n"
		" Dropping frame relay packet ID (" SIMC_PK_ID_FMT ").\n"
		"\n"
		"POSSIBLE EFFECTS:\n"
		" 1. Packet retransmissions from the sending\n"
		"    node.\n"
		" 2. Unexpected simulation results.\n"
		"\n"
		"REASON(S):\n"
		" The switching table does not contain any\n"
		" information on how to switch this frame.\n"
		"\n"
		"SUGGESTIONS:\n"
		" The switching table may not be fully\n"
		" configured yet.\n"
		"\n"
		" Increase the application \"Start Time\"\n"
		" to allow network configuration.\n",
		pkt_id);
	
    FOUT;
    }


void
frms_switch_no_sw_info_results_log_write ()
    {
    /**	Generates a notification log message to indicate that	**/
    /**	a switching table may not be fully configured yet.		**/
    /**	Increasing the "Start Time" specification for the		**/
    /**	application may help avoid this error.		      	 	**/
    FIN (frms_switch_no_sw_info_results_log_write ());

    /*	Generate a log entry.				       				*/
    op_prg_log_entry_write (frms_perf_results_log_handle,
		"SYMPTOM(S):\n"
		" 1. The \"Frame Relay Residual Error Rate\"\n"
		"    statistic shows non-zero values.\n"
		" 2. \"Frame Relay Throughput\" is lower than\n"
		"    expected.\n"
		"\n"
		"CAUSE(S):\n"
		" Frame Relay switch discarding packets\n"
		" due to insufficient information on how\n"
		" to \"switch\" the incoming frames.\n"
		"\n"
		"SUGGESTIONS:\n"
		" The switching table may not be fully\n"
		" configured yet.\n"
		"\n"
		" Increase the application \"Start Time\"\n"
		" to allow network configuration.\n");

    FOUT;
    }

void
frms_switch_buf_capacity_pkt_drop_log_write (SimT_Pk_Id pkt_id, double buffer_capacity)
    {
	static OpT_Int8	buf_capacity_pkt_drop = OPC_FALSE;
	
    /**	Generates a notification log message to indicate that	**/
    /**	an incoming could not be inserted in the switch due to	**/
    /**	insufficient buffer space.				**/
    FIN (frms_switch_buf_capacity_pkt_drop_log_write (pkt_id, buffer_capacity));

	/* Check to avoid writing this log multiple times */
	if (buf_capacity_pkt_drop == OPC_FALSE)
		{
		buf_capacity_pkt_drop = OPC_TRUE;
		}
	else
		{
		FOUT;
		}
	
    /*	Generate a log entry.				       	*/
    op_prg_log_entry_write (frms_packet_drop_log_handle,
		"BEHAVIOR:\n"
		" Dropping frame relay packet ID (" SIMC_PK_ID_FMT ").\n"
		"\n"
		" This may result in:\n"
		" 1. Packet retransmissions from the sending\n"
		"    node.\n"
		" 2. \"Frame Relay Residual Error Rate\"\n"				
		"    statistic shows non-zero values.\n"				
		" 3. \"Frame Relay Throughput\" is lower\n"
		"    than expected.\n"			
		" 4. Unexpected simulation results.\n"
		"\n"
		"CAUSE(S):\n"	
		" Frame Relay switch discarding packets\n"
		" due to insufficient buffer space.\n"
		"\n"
		"SUGGESTIONS:\n"
		" 1. Increase the switch buffer capacity\n"
		"    from its current value (%d bits.)\n"
   	    "    Set the \"Buffer Capacity\" attribute\n"
		"    of the switch to increase it.\n"
		"\n"			
		" 2. Reduce the traffic through the switch.\n"
		"\n"	
		" 3. This message will not be repeated for subsequent\n"
		"    packets being dropped by this node or by other\n"
		"    nodes.\n"
        "\n", 		
		pkt_id, (int) buffer_capacity);

    FOUT;
    }

void
frms_frad_mgr_application_mismatch_log_write (const char* src_frad, const char* src_appl, 
	const char* dest_frad, const char* dest_appl)
    {
    /**	Generates a notification log message to indicate that	**/
    /**	the PVC Configuration that was specified has bypassed	**/
	/**	an intermediete FRAD module through which the data needs**/
	/** to be sent.												**/
    FIN (frms_frad_mgr_application_mismatch_log_write (char*, char*, char*, char*));

	op_prg_log_entry_write (frms_pvc_conf_log_handle, 
	    "ERROR(S):\n"
		" A mismatch was detected in the network configuration.	\n"
		" Node <%s> which has <%s> as the frame relay service is\n"
		" attempting to talk to Node <%s> which has <%s> as the \n"
		" Frame Relay service user.	\n"
	    "\n"
		"CAUSE(S):\n"
		" The frame relay workstations and servers run the 	\n"
		" Generic Network Applications (GNA) on top of <ip> \n"
		" whereas the frame relay uni_clients and uni_servers	\n"
		" run directly over Frame Relay using <tpal> as an 		\n"
		" adaptation layer.	\n"
		"				[OR]\n"
		" The Frame Relay PVC Config node has Application Type	\n"
		" set to <IP over FR> whereas the uni_client and uni_server\n"
		" run <Direct over FR>\n"
		"\n"
		"SUGGESTIONS:\n"
		" Change the Frame Relay \"PVC Config\" node's \"Application\n"
		" Type\" to <Direct over FR> if using fr_wkstn and fr_servers\n"
		" or <IP over FR> if using fr_uni_client and fr_uni_servers\n"
		"				[OR]\n"
		" Substitute the node <%s> which has <%s> on top of FRAD, 	\n"
		" with a node which has <%s> on top of FRAD.		\n"
		"				[OR]\n"	
		" Substitute the node <%s> which has <%s> on top of FRAD, 	\n"
		" with a node which has <%s> on top of FRAD.		\n"
		"\n"
		" This error can be avoided by having only IP based nodes 	\n"
		" in the network or having only the nodes that have tpal	\n"
		" over the FRADs throughout the network.\n"
		"\n"
		" Nodes which have <ip> running over Frame Relay are fr_wkstn,	\n"
		" fr_server, and all frame relay routers. Node models that 	\n"
		" use <tpal> as the Frame Relay service user are fr_uni_client 	\n"
		" and fr_uni_server.		\n",
		src_frad,
		src_appl,
		dest_frad,
		dest_appl,
		src_frad,
		src_appl,
		dest_appl,
		dest_frad,
		dest_appl,
		src_appl);

	FOUT;
	}


void
frms_fr_num_file_fields_log_write (int row_index, int num_fields)
    {
    /**	Generates a notification log message to indicate that		**/
    /**	the Network PVC Configuration parameters are not set		**/
    /** correctly. Specifically, it logs the case where the		**/
    /**	PVC read from file has an incorrect number of			**/
	/** of fields to specify all PVC configuration informtion.	**/
    FIN (frms_fr__num_file_fields_log_write (row_index, num_fields));

    /*	Generate a simulation notification log message.			*/

	op_prg_log_entry_write_options (frms_pvc_conf_log_handle, 
	    OPC_LOG_ENTRY_OPTION_NO_EVENT | OPC_LOG_ENTRY_OPTION_NO_TIME | OPC_LOG_ENTRY_OPTION_NO_NODE,
		"ERROR(S):\n"
	    " Invalid number of fields specified\n"
	    " on the [%d] line of the Network PVC\n"
	    " Configuration File attribute.\n"
	    "\n"
	    " The number of fields specified is %d.\n"
	    " The number of fields required is %d.\n"
	    "\n"
	    "SUGGESTIONS:\n"
	    " Modify the PVC specification defined by\n"
	    " the [%d] line of the PVC Configuration\n"
	    " attribute to contain the correct number of\n"
	    " fields.\n",
	    row_index, num_fields, FRMSC_FILE_NUM_FIELDS, row_index);
    FOUT;
    }

void
frms_fr_no_pvc_pkt_drop_log_write (const char* src_frad, const char* src_app, 
	const char* dest_frad, const char* dest_app)
    {
    /**	Generates a notification log message to indicate that		**/
    /**	the Network PVC Configuration parameters may be not set		**/
    /** correctly. This message will be printed when a client		**/
    /** tries to send a packet to a server and no PVC has been		**/
    /** configured between these two nodes, whereas there is at		**/
    /** least one another server the client can talk to.		**/
    FIN (frms_fr_dest_without_pvc_pkt_drop_log_write (src_frad, src_app, dest_frad, dest_app));

    /*	Generate a simulation notification log message.			*/

	op_prg_log_entry_write (frms_pvc_conf_log_handle, 
	    "WARNING(S):\n"
	    " Traffic may be lower than expected. Cannot find\n"
	    " a Frame Relay connection between these two nodes:\n"
	    "\n"
	    "   Source        FRAD:            '%s'\n"
	    "                 Application:     '%s'\n"
	    "\n"
	    "   Destination   FRAD:            '%s'\n"
	    "                 Application:     '%s'\n"
	    "\n"
	    "\n"
	    "CAUSE(S):\n"
	    " 1. No PVC has been configured between the two nodes.\n"
	    "    PVCs can be set up in the Frame Relay PVC Configuration\n"
	    "    object or in the PVC Configuration attribute of a node.\n"
	    " 2. The server for the application might be set as 'random'\n"
	    "    in the application configuration table of '%s'.\n"
	    "    In such a case any server supporting the required service\n"
	    "    could be selected even if there is no PVC configuration\n"
	    "    between the client and the selected server.\n"
	    "\n"
	    "\n"
	    "SUGGESTION(S):\n"
	    " 1. Set up a PVC between the client '%s'\n"
	    "    and the server '%s'.\n"
	    " 2. Set explicitly the Application Server attribute to the address\n"
	    "    of the server to which PVCs have been set up.\n", 
	src_frad, src_app, dest_frad, dest_app, src_frad, src_frad, dest_frad);
    FOUT;
    }

void
frms_pvc_route_not_found_write (char* pvc_name)
    {
    /**	A PVC route wasn't found. Write a log message.			**/
    FIN (frms_pvc_route_not_found_write (char* pvc_name));

    /*	Generate a simulation notification log message.			*/

	op_prg_log_entry_write (frms_pvc_conf_log_handle, 
	    "ERROR(S):\n"
	    " The PVC <%s> doesn't have a valid route.\n"
		"\n"
	    "\n"
	    "CAUSE(S):\n"
	    " 1. The source or the destination nodes are \n"
		"    not valid FRADs. \n"
	    " 2. The following PVC passes through FR/ATM \n"
		"    Interworking devices and is not associated\n"
		"    to an ATM PVC on these interfaces.\n"
	    "\n"
	    "\n"
	    "SUGGESTION(S):\n"
	    " 1. Verify if the end-points are FRAD elements\n"
		"    and not switches or clouds.\n"
	    " 2. In the case of a Frame Relay PVC that go \n"
		"    through an ATM network, check the Interworking\n"
		"    Parameters on the IWFs that are supposed\n"
	    "    to be the interfaces between FR and ATM.\n", 
		pvc_name);
    FOUT;
    }


void
frms_pvc_src_invalid_write (char* pvc_name, Boolean source)
    {
    /**	The source or the destination of this PVC are invalid. Write a log message.			**/
    FIN (frms_pvc_src_invalid_write (char* pvc_name, Boolean source));

    /*	Generate a simulation notification log message.			*/
	if (source == OPC_TRUE)
		op_prg_log_entry_write (frms_pvc_conf_log_handle, 
			"ERROR(S):\n"
			" The source of the following PVC <%s> is invalid.\n"
			" This Frame Relay PVC will be ignored.\n"
			"\n"
			"\n"
			"CAUSE(S):\n"
			" The source is not a valid FRAD device. Valid FRAD \n"
			" nodes are Frame Relay end-devices, routers with	\n"
			" Frame Relay interfaces and FR-ATM IWF nodes. \n"	
			"\n"
			"\n"
			"SUGGESTION(S):\n"
			" (1) Verify that the source of this PVC is a valid \n"
			" 	  Frame Relay Access Device (FRAD).\n"
			" (2) Ensure that the source and destination are two \n"
			"     distinct Frame Relay devices.\n",
pvc_name);
	
	else
		op_prg_log_entry_write (frms_pvc_conf_log_handle, 
			"ERROR(S):\n"
			" The destination of the following PVC <%s> is invalid.\n"
			" This Frame Relay PVC will be ignored.\n"
			"\n"
			"\n"
			"CAUSE(S):\n"
			" The destination is not a valid FRAD device. Valid FRAD \n"
			" nodes are Frame Relay end-devices, routers with	\n"
			" Frame Relay interfaces and FR-ATM IWF nodes. \n"	

			"\n"
			"\n"
			"SUGGESTION(S):\n"
			" (1) Verify that the destination of this PVC is a valid\n"
			" 	  Frame Relay Access Device (FRAD).\n"
			" (2) Ensure that the source and destination are two \n"
			"     distinct Frame Relay devices.\n",
			pvc_name);
	
    FOUT;
    }

void
frms_iwf_misconfiguration_write (char* pvc_name)
    {
    /**	The source or the destination of this PVC are invalid. Write a log message.			**/
    FIN (frms_iwf_misconfiguration_write  (pvc_name));

    /*	Generate a simulation notification log message.			*/
	op_prg_log_entry_write (frms_pvc_conf_log_handle, 
		"ERROR(S):\n"
		" Misconfiguration at this Interworking Node.\n"
		" A connection wasn't found for the PVC <%s>.\n"
		" All the packets that are supposed to go through this\n"
 		" ATM PVC will be dropped."
		"\n"
		"\n"
		"CAUSE(S):\n"
		" (1) This ATM PVC doesn't start or end on this node. \n"
		" (2) The ATM PVC has not been set up yet. \n"	
		"\n"
		"\n"
		"SUGGESTION(S):\n"
		" (1) Verify the FR PVC <-> ATM PVC mapping under \n"
		"     the attribute \"FR-ATM IWF Parameters\" on this \n"
		"     node.\n"
		" (2) Verify that the ATM PVC is set up before any attempt \n"
		"     to send data on it is made. PVC start time can be \n"
		"     configured on the ATM PVC demand object. \n",	
		pvc_name);
	
    FOUT;
    }

void
frms_iwf_misconfiguration_2_write (char* atm_pvc_name)
    {
    /**	The source or the destination of this PVC are invalid. Write a log message.			**/
    FIN (frms_iwf_misconfiguration_2_write  (atm_pvc_name));

    /*	Generate a simulation notification log message.			*/
	op_prg_log_entry_write (frms_pvc_conf_log_handle, 
		"WARNING(S):\n"
		" Misconfiguration at this Interworking Node.\n"
	    "\n"
		"CAUSE(S):\n"
		" No FR PVC was found for the following ATM PVC <%s>.\n"
		" Destroying the incoming packet.\n"
		"\n"
		"\n"
		"SUGGESTION(S):\n"
		" Verify the association FR PVC <-> ATM PVC at\n"
		" the IWF interface, by editing the Interworking\n"
		" Parameters on this node.", 
		atm_pvc_name);
	
	FOUT;
	}

void
frms_iwf_config_error_write (void)
    {
    /**	The inpu or output streams from the IWF can't be found or are badly set.**/
	FIN (frms_iwf_config_error_write (void));

    /*	Generate a simulation notification log message.			*/
	op_prg_log_entry_write (frms_iwf_handle, 
		"ERROR(S):\n"
		" Misconfiguration at this Interworking Node.\n"
		"\n"
		"CAUSE(S):\n"
		" The IWF module is not attached to other modules.\n");
	
	FOUT;
	}

void
frms_iwf_param_list_error_write (char * err_msg)
	{
	FIN (frms_iwf_param_list_error_write (err_msg));
	
    /*	Generate a simulation notification log message.			*/
	op_prg_log_entry_write (frms_iwf_handle, err_msg);
	
	FOUT;
	}
	
/** Internally Callable Procedures.	**/

