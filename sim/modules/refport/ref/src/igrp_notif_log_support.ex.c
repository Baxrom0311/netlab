/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/igrp/igrp_notif_log_support.ex.c (18449 bytes, 561 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/** igrp_notif_log_support.ex.c				**/
/** IGRP model support package		        **/
/** for simulation notification logging.	**/

/****************************************/
/*		Copyright (c) 1987-2008		*/
/*     by OPNET Technologies, Inc.     	*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/


/** Include directives.			**/
#include <opnet.h>
#include <string.h>
#include "ip_addr_v4.h"
#include "ip_cmn_rte_table.h"
#include "igrp.h"
#include "igrp_notif_log_support.h"


/** Global data.			**/

/* Simulation notification log handle.			*/
Log_Handle	igrp_conf_log_handle;
Log_Handle	igrp_attr_setting_log_handle;

/* Protocol error notification log handles.		*/
Log_Handle	igrp_timeout_log_handle;

/* Results-oriented error notification log handles.	*/
Log_Handle	igrp_results_log_handle;

/* Error in imported routing table.			*/
Log_Handle	igrp_rte_import_log_handle;

/** Externally Callable Procedures.	**/
void
igrp_notification_log_init (void)
    {
    int				igrp_conf_log_limit    = 64;
    int				igrp_proto_log_limit   = 128;
    int				igrp_results_log_limit = 128;
    int				igrp_low_lev_log_limit = 32;
    static Boolean		igrp_notif_log_initialized = OPC_FALSE;

    /**	Initializes handles used for simulation notification	**/
    /**	logging.  Creates a log handle for each distinct tuple	**/
    /**	(i.e., <Category, Class, Subclass>) -- these handles	**/
    /**	are later used by the IGRP  models to log messages.	**/
    FIN (igrp_notification_log_init ());

    /*	Create log handles if not already created.		*/
    if (igrp_notif_log_initialized == OPC_FALSE)
		{
		/* Set flag to prevent re-initialization.		*/
		igrp_notif_log_initialized = OPC_TRUE;

		/* If specified, obtain the values set for the maximum	*/
		/* number of log entries on a per "category" basis.	*/
		if (op_ima_sim_attr_exists (IGRPC_CONF_LOG_LIMIT))
		    {
		    op_ima_sim_attr_get (OPC_IMA_INTEGER, IGRPC_CONF_LOG_LIMIT, &igrp_conf_log_limit);
		    }
		if (op_ima_sim_attr_exists (IGRPC_PROTO_LOG_LIMIT))
		    {
		    op_ima_sim_attr_get (OPC_IMA_INTEGER, IGRPC_PROTO_LOG_LIMIT, &igrp_proto_log_limit);
		    }
		if (op_ima_sim_attr_exists (IGRPC_RESULTS_LOG_LIMIT))
		    {
		    op_ima_sim_attr_get (OPC_IMA_INTEGER, IGRPC_CONF_LOG_LIMIT, &igrp_results_log_limit);
		    }
		if (op_ima_sim_attr_exists (IGRPC_LOW_LEV_LOG_LIMIT))
		    {
		    op_ima_sim_attr_get (OPC_IMA_INTEGER, IGRPC_CONF_LOG_LIMIT, &igrp_low_lev_log_limit);
		    }

		/* Configuration related notification handles.		*/
		igrp_attr_setting_log_handle = op_prg_log_handle_create (
		    OpC_Log_Category_Configuration, "IGRP", "Attribute Settings", igrp_conf_log_limit);
	
		igrp_conf_log_handle = op_prg_log_handle_create (
		    OpC_Log_Category_Configuration, "IGRP", "Neighbor Modules", igrp_conf_log_limit);
	
		/* Protocol error notification log handles.		*/
		igrp_timeout_log_handle   = op_prg_log_handle_create (
		    OpC_Log_Category_Protocol, "IGRP", "Timeouts", igrp_proto_log_limit);
	
		/* Results-oriented error notification log handles.	*/
		igrp_results_log_handle = op_prg_log_handle_create (
		    OpC_Log_Category_Results, "IGRP", "Performance", igrp_results_log_limit);

		/* Error in imported routing table log handle.		*/
		igrp_rte_import_log_handle =  op_prg_log_handle_create (
		    OpC_Log_Category_Configuration, "IGRP", "Routing Table", igrp_conf_log_limit);
	
		}
    FOUT;
    }

void
igrp_sim_eff_attr_log_write (char* sim_eff_attr_value)
    {
    static Boolean	igrp_sim_eff_attr_log_displayed = OPC_FALSE;
    
    /** Generates a notification if the IGRP efficiency mode attribute	**/
    /** has an unrecognizable value. The value should be either		**/
    /** Enabled or Disabled.						**/
    FIN (igrp_sim_eff_attr_log_write (char* sim_eff_attr_value));
    
    /* Since the message relates to a simulation attribute, it should only	*/
    /* be displayed once during the simulation.				*/
    
    if (igrp_sim_eff_attr_log_displayed == OPC_FALSE)
	{
	op_prg_log_entry_write (igrp_attr_setting_log_handle,
	    "ERROR(S):\n"
	    " Incorrect value specified for simulation\n"
	    " attribute \"IGRP Sim Efficiency\": %s\n"
	    "\n"
	    "EFFECT(S):\n"
	    " The simulation is terminated because the\n"
	    " simulation attribute value is unrecognizable.\n"
	    "\n"
	    "SUGGESTIONS:\n"
	    " The simulation attribute value must be\n"
	    " either \"Enabled\" or \"Disabled\".\n"
	    " Setting \"IGRP Sim Efficiency\" to\n"
	    " \"Enabled\".\n"
	    "\n",
	    sim_eff_attr_value); 
	
	igrp_sim_eff_attr_log_displayed = OPC_TRUE;
	}
    FOUT;
    }

void
igrp_stop_time_attr_log_write (double update_interval, double stop_time, double new_stop_time)
    {
    /** Generates a notification if the IGRP update interval is less than	**/
    /** the update stop time, in which case no IGRP updates are generated.	**/
    /** This is only applicable when the IGRP simulation efficiency is	**/
    /** enabled.								**/
    
    FIN (igrp_stop_time_attr_log_write (double update_interval, double stop_time));
    op_prg_log_entry_write (igrp_attr_setting_log_handle,
		"ERROR(S):\n"
		" Incorrect combination of values\n"
		" specified for the following attributes:\n"
		" \"IGRP Update Interval\": %.1f\n"
		" \"IGRP Update Stop Time\": %.1f\n" 
		"\n"
		"EFFECT(S):\n"
		" 1. IGRP routing tables may not be properly\n"
		"    built because not enough routing\n"
		"    updates are generated before the IGRP\n"
		"    updates are turned off for simulation\n"
		"    efficiency.\n"
		" 2. Application data packets may be discarded\n"
		"    because the routing tables are not complete.\n"
		"\n"
		"SUGGESTIONS:\n"
		" Change the \"IGRP Update Stop Time\" to be\n"
		" at least twice the \"IGRP Update Interval\".\n"
		" Setting \"IGRP Update Stop Time\" to %.1f (sec).\n"
		" This ensures that three routing updates\n"
		" are generated. Please note that for larger\n"
		" networks, more routing updates may be\n"
		" necessary to complete the routing tables.\n",
		update_interval, stop_time, new_stop_time); 

    FOUT;
    }

void
igrp_invalid_metric_for_route_log_write (IpT_Address dest_addr)
	{
	char			dest_addr_str [IPC_ADDR_STR_LEN];

	/** This function prints out a log message indicating	**/
	/** that a route in the igrp routing table had an		**/
	/** invalid metric.										**/
	
	FIN (igrp_invalid_metric_for_route_log_write (dest_addr));

	/* Get a string representation of the destination address.*/
	ip_address_print (dest_addr_str, dest_addr);

	op_prg_log_entry_write (igrp_conf_log_handle,
		"ERROR(S):\n"
		" The IGRP metric to reach the destination network\n"
		" (%s) is invalid.\n"
		"\n"
		"POSSIBLE CAUSES(S):\n"
		"1. Invalid values for Metric components like\n"
		"   Bandwidth, delay etc. in the redistribution\n"
		"   specification.\n"
		"2. Invalid values for the metric computation\n"
		"   coefficients K1, K2 etc.\n"
		"\n"
		"SUGGESTION(S):\n"
		"1. Verify that all of the above values are valid\n"
		"\n"
		"RESULT(S):\n"
		"1. This route will not be advertised to any\n"
		"   neighbors.\n",
		dest_addr_str);

	FOUT;
	}

void           
igrp_timeout_attrs_log_write (void)
    {
    /** When the IGRP simulation efficiency is disabled, proper, non-zero	**/
    /** values must be specified for the IGRP timeout and garbage collection **/
    /** values must be specified.						**/
    FIN (igrp_timeout_attrs_log_write ());
    
    op_prg_log_entry_write (igrp_attr_setting_log_handle,
		"ERROR(S):\n"
		" One of the following attributes has been\n"
		" incorrectly assigned the value of NOT_USED:\n"
		"    \"IGRP Timeout Value\"\n"
		"    \"IGRP Flush Value\"\n"
		"    \"IGRP Holddown Value\"\n"
		"\n"
		"EFFECT(S):\n"
		" Routing entries will not be properly\n"
		" timed out and deleted from the routing\n"
		" table.\n"
		"\n"
		"SUGGESTIONS:\n"
		" When the IGRP simulation efficiency mode\n"
		" is not enabled, the above attributes must\n"
		" have values other than NOT_USED.\n"
		" Recommended attribute values:\n"
		"    \"IGRP Timeout Value\": 270\n"
		"    \"IGRP Flush Value\": 630\n"
		"    \"IGRP Holddown Value\": 280\n"
		" Setting the attributes to the recommended\n"
		" values.\n"
		"\n"); 
    
    FOUT;
    }

void            
igrp_ip_conf_err_log_write (void)
    {
    /** The IGRP process has discovered that the local node contains **/
    /** more than one ip process.					**/
    FIN (igrp_ip_conf_err_log_write ());
    
    op_prg_log_entry_write (igrp_conf_log_handle,
		"ERROR(S):\n"
		" The node contains more than one IP module.\n"
		"\n"
		"EFFECTS:\n"
		" The simulation is terminated.\n"
		"\n"
		"SUGGESTIONS:\n"
		" Make sure that the node model only has one\n"
		" IP module.\n"
		"\n");
    
    FOUT;
    }

void
igrp_silent_attr_log_write (void)
    {
    /** Although this node is a gateway, IGRP Process Mode	**/
    /** has been set to "Silent". Warn the user of the		**/
    /** possible repercussions of this just in case.		**/
    
    FIN (igrp_silent_attr_log_write());
    
    op_prg_log_entry_write (igrp_attr_setting_log_handle,
		"BEHAVIOR/WARNING(S):\n"
		" The \"IGRP Process Mode\" attribute is set\n"
		" to \"Silent\" even though this node is\n"
		" capable of performing IP routing.\n"
		"\n"
		"EFFECTS:\n"
		" Silent IGRP processes do not send routing\n"
		" updates, therefore, routers that are\n"
		" neighbors of this node will not learn of\n"
		" new routing information through this node.\n"
		"\n"
		"SUGGESTIONS:\n"
		" IF this node is INTENDED as a non-routing\n"
		" station and the behavior mentioned above is\n"
		" desired then you may IGNORE this message.\n"
		"\n"
		" Else, change the value to which the \"IGRP\n"
		" Process Mode\" attribute has been set ON\n"
		" THIS NODE from \"Silent\" to \"Active\".\n");
    
    FOUT;
    }

void
igrp_timeout_log_write (IgrpT_Destination* dest_ptr, int route_index)
    {
    char		dest_addr_str[IPC_ADDR_STR_LEN];
    char		next_addr_str[IPC_ADDR_STR_LEN];
    IgrpT_Route*	route_ptr;
    
    /** The IGRP timeout timer has expired. 		**/
    /** Generate the appropriate notification log message.	**/
    FIN (igrp_timeout_log_write (IgrpT_Route route_ptr));
    
    route_ptr = (IgrpT_Route *)op_prg_list_access (dest_ptr->route_lptr, route_index);
    
    /* Print out the relevant IP address information for this route	*/
    /* entry.							*/
    ip_address_print (dest_addr_str, dest_ptr->dest_net_addr);
    ip_address_print (next_addr_str, route_ptr->next_net_addr);
    
    op_prg_log_entry_write (igrp_timeout_log_handle,
		"ERROR(S):\n"
		" The IGRP timeout timer for the following\n"
		" route entry has expired:\n"
		"     Destination address: %s\n"
		"     Next address: %s\n"
		" This means that no routing updates for\n"
		" the route entry have been received for the\n"
		" duration set by the \"IGRP Timeout Value\"\n"
		" attribute.\n"
		"\n"
		"POSSIBLE CAUSE(S):\n"
		" 1. The \"IGRP Timeout Value\" is set to\n"
		"    a value that is too low. IGRP routing\n"
		"    messages may take longer to travel through\n"
		"    the network because of network congestion.\n"
		" 2. A link or node along the route has failed.\n"
		"\n"
		"SUGGESTIONS:\n"
		" 1. Check the value of the attribute\n"
		"    \"IGRP Timeout Value\".\n"
		" 2. Check the network diagram connectivity\n"
		"    to make sure that all links are consistent.\n"
		"\n",
		dest_addr_str, next_addr_str);

    FOUT;
    }


void
igrp_dest_timeout_log_write (IgrpT_Destination* dest_ptr)
    {
    char		dest_addr_str[IPC_ADDR_STR_LEN];

    /** The IGRP flush timer has expired. 			**/
    /** Generate the appropriate notification log message.	**/
    FIN (igrp_dest_timeout_log_write (dest_ptr));
    
    /* Print out the relevant IP address information for this 	*/
    /* destination entry.					*/
    ip_address_print (dest_addr_str, dest_ptr->dest_net_addr);

    op_prg_log_entry_write (igrp_timeout_log_handle,
		"ERROR(S):\n"
		" The IGRP flush timer for the\n"
		" following destination entry has expired:\n"
		" Destination address: %s\n"
		" This means that the all route entries to this\n"
		" destination are deleted from the routing table.\n"
		"\n"
		"POSSIBLE CAUSE(S):\n"
		" 1. The \"IGRP Flush Value\" is set to\n"
		"    a value that is too low. IGRP routing\n"
		"    messages may take longer to travel through\n"
		"    the network because of network congestion.\n"
		" 2. A link or node along a route has failed.\n"
		"\n"
		"SUGGESTIONS:\n"
		" 1. Check the value of the attribute\n"
		"    \"IGRP Flush Value\".\n"
		" 2. Check the network diagram connectivity\n"
		"    to make sure that all links are consistent.\n"
		"\n",
		dest_addr_str);

    FOUT;
    }


void
igrp_sim_eff_log_write (void)
    {
    static Boolean	igrp_sim_eff_log_displayed = OPC_FALSE;

    /**	Generates a notification log message to indicate the	**/
    /**	impact of enabling the simulation efficiency		**/
    /**	mechanism.						**/
    FIN (igrp_sim_eff_log_write ());

    /*  If the IGRP simulation efficiency mode is enabled,	*/
    /*	generate a notification log message.			*/
    if (igrp_sim_eff_log_displayed == OPC_FALSE)
		{
		/* Set flag to avoid duplicate message generation.	*/
		igrp_sim_eff_log_displayed = OPC_TRUE;
	
		op_prg_log_entry_write (igrp_results_log_handle,
		    "SYMPTOM(S):\n"
		    " 1. No IGRP routing updates past a certain\n"
		    "    simulation time.\n"
		    " 2. Lower than expected throughput or\n"
		    "    utilization of the links.\n"
		    "\n"
		    "CAUSE(S):\n"
		    " \"IGRP Sim Efficiency\" simulation attribute\n"
		    " is set to \"Enabled\".\n"
		    "\n"
		    "SUGGESTIONS:\n"
		    " Set \"IGRP Sim Efficiency\" simulation\n"
		    " attribute to \"Disabled\".\n");
		}

    FOUT;
    }

void
igrp_clear_rte_table_log_write (void)
    {
    
    /**	Generates a notification log message to indicate the	**/
    /**	impact of enabling the simulation efficiency			**/
    /**	mechanism while failing a node.							**/
    FIN (igrp_clear_rte_table_log_write());

	op_prg_log_entry_write (igrp_results_log_handle,
			"WARNING(S):\n"
			"1. IGRP routing table was cleared, and\n"
			"   no entries will be added to it\n"
			"   when the node recovers.\n"
			"2. Routes inserted by IGRP to IP common\n"
			"   routing table were deleted, and IGRP\n"
			"   will not insert new entries upon the\n"
			"   node recovery.\n"
			"\n"
			"POSSIBLE CAUSE(S):\n"
			"This node has recovered from a previous\n"
			"failure, and \"IGRP Recovery Mode\" is set\n"
			"to \"Clear Routing Table\", while\n"
			"\"IGRP Simulation Efficiency\" is\n"
			"enabled.\n"
			"IGRP process will neither be sending, nor\n"
			"processing IGRP update messages.\n"
			"\n"
			"SUGGESTIONS:\n"
			"1. Set \"IGRP Sim Efficiency\" simulation\n"
			"   attribute to \"Disabled\".\n"
			"2. If there are other routing protocols running\n"
			"   on the node, and they are not executed in a\n"
			"   simulation efficiency mode, you may ignore\n"
			"   this message. However, IP may use different routes\n"
			"   after recovery than used before the failure.\n");
    FOUT;
    }

void
igrp_intf_table_attr_log_write (void)
	{
	/** Reports a log messages to indicate that the number of	**/
	/** rows in the IGRP Interface table compound attribute 	**/
	/** is less than that for IP Interface table compound attr	**/
	FIN (igrp_intf_table_attr_log_write (void));

	op_prg_log_entry_write (igrp_attr_setting_log_handle,
		"WARNING(S):\n"
		" The number of rows in \"IGRP Interface Table\"\n"
		" compound attribute is less than that of\n"
		" \"IP Address Information\" compound attribute.\n"
		"\n"
		"ACTION(S):\n"
		" For the additional row(s) the following\n"
		" sub-attribute values are taken:\n"
		"\n"
		" Status = Active\n"
		"\n"
		"SUGGESTION(S):\n"
		" Make sure that the number of rows in the\n"
		" \"IGRP Interface Table\" compound attribute\n"
		" is same as that in \"IP Address Information\"\n"
		" compound attribute. Each row in \"IGRP Interface\n"
		" Table\" specifies IGRP configuration for the\n"
		" corresponding row (i.e., IP Interface) in\n"
		" \"IP Address Information\".\n");

	FOUT;
	}

void
igrp_subintf_table_attr_log_write (const char* intf_name)
	{
	/** Reports a log messages to indicate that the number of	**/
	/** rows in the IGRP Subinterface Info compound attribute 	**/
	/** is less than that for IP Subinterface Info compound attr**/
	FIN (igrp_subintf_table_attr_log_write (intf_tbl_row_num));

	op_prg_log_entry_write (igrp_attr_setting_log_handle,
		"WARNING(S):\n"
		" The number of rows in \"Subinterface Information\"\n"
		" attribute of the row corresponding to the interface\n"
		" \"%s\" under the \"Interface Information\" compound\n"
		" attribute under IGRP Parameters on this router is less\n"
		" than that of the corresponding attribute under\n"
		" IP Routing Parameters.\n"
		"\n"
		"ACTION(S):\n"
		" For the additional row(s) the following\n"
		" sub-attribute values are taken:\n"
		"\n"
		" Status = Active\n"
		"\n"
		"SUGGESTION(S):\n"
		" Make sure that the number of rows in the\n"
		" \"Subinterface Information\" compound attribute\n"
		" under IGRP is same as that of the corresponding\n"
		" attribute under IP. Each row in the \"Subinterface\n"
		" Information\" attribute under IGRP specifies\n"
		" IGRP configuration for the corresponding row\n"
		" (i.e., IP Subinterface) in the \"Subinterface Information\"\n"
		" attribute under IP.\n", intf_name);

	FOUT;
	}

void
igrp_neg_start_time_log_write (double bad_start_time)
	{
	/* Will indicate that a negative start time has been configured */
	/* for the IGRP process and that since this is not possible, the */
	/* default time of 5 secs will be used.							*/
	FIN (igrp_neg_start_time_log_write (bad_start_time));
	
	op_prg_log_entry_write (igrp_attr_setting_log_handle,
		"WARNING: \n"
		" A negative start time has been produced by the \n"
		" distribution chosen in IGRP Start Time, %.1f . \n"
		" IGRP can't be set to start at a negative time. \n"
		" \n"	
		"ACTION: \n"
		" The Start Time for IGRP will be set to its default \n"
		" setting of 5 seconds. \n"
		" \n"	
		"SUGGESTION: \n"
		" Make sure the distribution chosen for the \n"
		" IGRP Start Time will produce a positive number \n",
		bad_start_time);
	
	FOUT;
	}
