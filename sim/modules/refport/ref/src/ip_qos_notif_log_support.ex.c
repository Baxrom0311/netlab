/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/ip/ip_qos_notif_log_support.ex.c (31732 bytes, 1038 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/** ip_qos_notif_log_support.ex.c			**/
/** for simulation notification logging.	**/

/****************************************/
/*		Copyright (c) 1987-2008		*/
/*      by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/


/* ---- (SECTION_ID: Include Directives) ---- 	*/
#include <opnet.h>
#include "ip_addr_v4.h"
#include "nato.h"
#include "oms_tan.h"
#include "ip_notif_log_support.h"
#include "ip_qos_notif_log_support.h"
#include "oms_string_support.h"
#include "oms_log_support.h"


/* ---- (SECTION_MD : Macro Definitions) ---- */
/** Macro definitions. **/
#define		IP_QOS_LOG_LIMIT		2500


/* ---- (SECTION_GV : Global Variables) ---- */	
Log_Handle       ip_qos_cfg_warn_loghndl;
Log_Handle		 ip_qos_config_error_loghndl;


/* Hash table containing log messages for incomplete RSVP config.	*/
static	List*							rsvp_qos_lptr = OPC_NIL;


/* Maps messages to the IpT_QoS_Log_Problem_Type enum. */
static const char*	problem_types_str[] 	= 
	{"Conflicting QoS Scheme", 
	 "Conflicting Scheduling Scheme",
	 "Unsupported scheme in Inbound Traffic Policy",
	 "Flow-Based WFQ is not supported",
	 "Invalid Profile Information"};
	 
/* Maps messages to the IpT_QoS_Log_Unresolved_Info enum. */
static const char*	unresolved_info_str[] 	= 
	{"Profile/Value", 
	 "Interface Name",
	 "Match Interface",
	 "ACL"};


/* ---- (SECTION_EF: External Functions) ----- */
void
ip_qos_notif_log_handles_init (void)
	{
    static Boolean	ip_qos_notif_log_handles_init = OPC_FALSE;
	int				ip_proto_log_limit		= 25;
	int				ip_results_log_limit	= 25;	

	/** This function initializes Log_Handle global vars. and as	**/
	/** a result sets up <Category, Class, Subclass> tuple instances**/
	/** that will be used to output messages to the simulation log	**/
	/** by the ip3_rte process model.				**/
	FIN (ip_qos_notif_log_handles_init (void))
		
	if (ip_qos_notif_log_handles_init == OPC_FALSE)
		{
		/* If present, obtain the values set for the maximum	*/
		/* number of log entries on a per "category" basis.	*/
		if (op_ima_sim_attr_exists (IPC_RESULTS_LOG_LIMIT))
			{
			op_ima_sim_attr_get (
				OPC_IMA_INTEGER, IPC_CONF_LOG_LIMIT, &ip_results_log_limit);
			}

		/* Initialize the log handle placeholders.			*/
		ip_qos_cfg_warn_loghndl		= op_prg_log_handle_create (
										OpC_Log_Category_Configuration,
										"IP",
										"QoS",
										ip_results_log_limit);
		
		/* Initialize the log handle for config errors.	*/
		ip_qos_config_error_loghndl		= op_prg_log_handle_create (
										OpC_Log_Category_Configuration,
										"RSVP",
										"Model_Configuration_Error",
										ip_proto_log_limit);
		
		ip_qos_notif_log_handles_init = OPC_TRUE;
		}

	FOUT
	}

void
wfqnl_protwarn_pkdropped (SimT_Pk_Id pkid, SimT_Pk_Id pktreeid)
	{
	/** Description of the condition flagged by this	**/
	/** notification log message.				**/
	FIN (wfqnl_protwarn_pkdropped (pkid, pktreeid))

	op_prg_log_entry_write (
		ip_prot_warning_loghndl,
	/**	 123456789_123456789_123456789_123456789_12	**/
		"WARNING(S):\n"
		"Packets have been dropped in the router\n"
		"for congestion reasons.		\n"
		"\tRcvd. Packet ID\t\t\t= " SIMC_PK_ID_FMT "		\n"
		"\tRcvd. Packet Tree ID\t= " SIMC_PK_ID_FMT "		\n"		
		"\n"
	/**	 123456789_123456789_123456789_123456789_12	**/
		"POSSIBLE CAUSE(S):\n"
		"1) The congestion attributes such as the\n"
		"   maximum number of buffered packets or\n"
		"   the queue sizes are too small.\n"
		"2) There is too much traffic on the     \n"
		"   interface and the link connected to  \n"
		"   this interface has a too small data  \n"
		"   rate				 \n"
		"\n"
		"SUGGESTION(S):				 \n"
		"Look at the statistic 'Traffic Dropped' \n"
		"in IP Interface.					 \n"
		"\n"
	/**	 123456789_123456789_123456789_123456789_12	**/
		"This message will not be repeated.     \n"
		"\n",
		pkid, pktreeid);

	FOUT
	}

void
wfqnl_protwarn_missing_port (OpT_Packet_Id pkid, OpT_Packet_Id pktreeid)
	{
	/** Description of the condition flagged by this	**/
	/** notification log message.				**/
	FIN (wfqnl_protwarn_missing_port (pkid, pktreeid))

	op_prg_log_entry_write (
		ip_prot_warning_loghndl,
	/**	 123456789_123456789_123456789_123456789_12	**/
		"WARNING(S):\n"
		"A packet might be put in the default   \n"
		"queue by WFQ. A criterion is the	\n"
		"source or destination TCP/UDP port, but\n"
		"they are unknown for the following	\n"
		"packet:				\n"
		"\n"
		"\tRcvd. Packet ID\t\t\t= " SIMC_PK_ID_FMT "\n"
		"\tRcvd. Packet Tree ID\t= " SIMC_PK_ID_FMT "\n"		
		"\n"
	/**	 123456789_123456789_123456789_123456789_12	**/
		"CAUSE(S):\n"
		"The packet has been fragmented.       \n"
		"\n"
	/**	 123456789_123456789_123456789_123456789_12	**/
		"This message will not be repeated.     \n"
		"\n",
		pkid, pktreeid);

	FOUT
	}

void
wfqnl_configwarn_use_bg_traffic (void )
	{
	/** Description of the condition flagged by this	**/
	/** notification log message.						**/
	FIN (wfqnl_configwarn_use_bg_traffic ())

	op_prg_log_entry_write (
		ip_config_warning_loghndl,
	/**	 123456789_123456789_123456789_123456789_12	**/
		"WARNING(S):\n"
		"Background utilization is being used in\n"
		"conjunction with the WFQ feature. Note \n"
		"that background utilization packets are\n"
		"not prioritized for service by the WFQ \n"
		"function. This combination of 		\n"
		"background traffic and WFQ can lead to \n"
		"undefined behavior and produce 	\n"
                "unexpected results with respect to QoS \n"
                "supplied by WFQ.			\n"
		"\n"
	/**	 123456789_123456789_123456789_123456789_12	**/
		"CAUSE(S):\n"
		"Background traffic is configured in	\n"
		"conjunction with WFQ.			\n"
		"\n"
	/**	 123456789_123456789_123456789_123456789_12	**/
		"SUGGESTION(S):			         \n"
		"1) Disable background traffic when using\n"
		"   the WFQ feature.		         \n"
	 	"\n");

	FOUT
	}

void
carnl_protwarn_pk_fragmented (SimT_Pk_Id pkid, SimT_Pk_Id pktreeid)
	{
    /** Description of the condition flagged by this    **/
	/** notification log message.                       **/
	FIN (carnl_protwarn_pk_fragmented (pkid, pktreeid))

	op_prg_log_entry_write (
	    ip_prot_warning_loghndl,
		/**	 123456789_123456789_123456789_123456789_12	**/
		"WARNING(S):\n"
		"A packet might not be recognized as belonging\n"
		"to a Class of Service (COS) and not be taken\n"
		"into consideration in the traffic contract\n"
		"A criterion is the	application type, but it\n"
		"is unknown for the following packet:	\n"
		"\n"
		"\tRcvd. Packet ID\t\t\t= " SIMC_PK_ID_FMT "\n"
		"\tRcvd. Packet Tree ID\t= " SIMC_PK_ID_FMT "\n"		
		"\n"
		/**	 123456789_123456789_123456789_123456789_12	**/
		"CAUSE(S):\n"
		"The packet has been fragmented.\n"
		/**  123456789_123456789_123456789_123456789_12 **/	
		"SUGGESTION(S):\n"	
		"CAR is usually configured on interfaces at the\n"
		"edge of a network to limit traffic into or out\n"
		"the network.\n"
		"\n"
		/**	 123456789_123456789_123456789_123456789_12	**/
		"This message will not be repeated.     \n"
		"\n",
		pkid, pktreeid);

	FOUT
	}

void
carnl_configwarn_missing_profile (char* missing_profile)
	{
    /** Description of the condition flagged by this    **/
	/** notification log message.                       **/
	FIN (carnl_configwarn_missing_profile (missing_profile))

	op_prg_log_entry_write (
	    ip_config_warning_loghndl,
		/**	 123456789_123456789_123456789_123456789_12	**/
		"WARNING(S):\n"
		" The CAR profile <%s> is unknown. It can not\n"
		" be found in the IP QoS configuration object.\n"
		"\n"
		/**	 123456789_123456789_123456789_123456789_12	**/
		"CAUSE(S):\n"
		"1. The profile is not present in the IP QoS\n"
		"   configuration object.\n"
		"2. The IP configuration object is not present\n"
		"   in the network. It can be found by opening\n"
		"   the 'Utilities' palette.\n"
		/**  123456789_123456789_123456789_123456789_12 **/	
		"\n"
		"SUGGESTION(S):\n"
		"1. Add a row in the CAR profile attribute and\n"
		"   define the <%s> profile.\n"
		"2. Open the 'Utilities' palette, drag and drop\n"
		"   the IP QoS configuration object.\n",
		missing_profile, missing_profile);

	FOUT
	}

void
rednl_confwarn_threshold_misconfiguration (char* profile_name)
    {
	/** Description of the condition flagged by this    **/
	/** notification log message.                       **/
	FIN (rednl_confwarn_threshold_misconfiguration (profile_name))
		 
	op_prg_log_entry_write (
		ip_config_warning_loghndl,
		/**  123456789_123456789_123456789_123456789_12 **/
		"WARNING(S):\n"
		"The maximum threshold and the minimum\n"
		"threshold for the RED dropping mechanism in\n"
		"the profile '%s' have been set to the\n"
		"following default values:\n"
		"\n"
		"Minimum Threshold: 100\n"
		"Maximum Threshold: 200\n"
		"\n"
		/**  123456789_123456789_123456789_123456789_12 **/
		"CAUSE(S):\n"
		"The minimum threshold is higher than the\n"
		"maximum threshold in the queuing profile.\n"
		"\n"
		"SUGGESTION(S):\n"
		"Modify the profile in the IP QoS configuration\n"
		"object and set the maximum threshold to a higher\n"
		"value than the minimum threshold.\n",
		profile_name);

	FOUT
	}

void
rednl_no_support_for_bgutil (void)
	{
	static Boolean is_this_log_written_once = OPC_FALSE;
	
	FIN (rednl_no_support_for_bgutil (void));
	
	if (!is_this_log_written_once)
		{
		is_this_log_written_once = OPC_TRUE;
	
		op_prg_log_entry_write (ip_config_warning_loghndl,
			"WARNING(S):\n"
			" Background traffic has been detected in a queue\n"
			" with RED or WRED mechanism enabled. However,\n"
			" these mechanisms do not honor background traffic\n"
			" at this time.\n"
			"\n"
			"EFFECTS(S):\n"
			" Background traffic flows will not incur any\n"
			" packet loss effects induced by RED or WRED.\n"
			"\n"
			"NOTE(S):\n"
			" This message will not be repeated for every\n"
			" queue undergoing similar effects.\n");
		}
	
	FOUT;
	}

void
qosnl_confwarn_missing_conf_obj ()
	{
	static Boolean		notif_log_is_print = OPC_FALSE;

	/** Description of the condition flagged by this    **/
	/** notification log message.                       **/
	FIN (qosnl_confwarn_missing_conf_obj ());

	if (!notif_log_is_print)
		{
		op_prg_log_entry_write (                                       
			ip_config_warning_loghndl,
			/**  123456789_123456789_123456789_123456789_12 **/
			"WARNING(S):\n"
			"The profiles for FIFO, WFQ, Priority Queuing\n"
			"Custom Queuing or CAR are set to their default\n"
			"values.\n"
			"\n"
			/**  123456789_123456789_123456789_123456789_12 **/
			"CAUSE(S):\n"
			"The configuration object 'IP QoS Configuration\n"
			"is missing in the network.\n"
			"\n"
			"SUGGESTION(S):\n"
			"Open the palette 'Utilities', drag and drop the\n"
			"IP QoS configuration object in your network.\n"
			"This object is user-configurable.\n");
	
		FOUT;
		}
	}

void
qosnl_confwarn_stat_dim_exceed (double time, int dimension)
	{
	static Boolean		stat_dim_notif_log_is_print = OPC_FALSE;

	/** Description of the condition flagged by this	**/
	/** notification log message.						**/
	FIN (qosnl_confwarn_stat_dim_exceed (time, dimension));

	if (!stat_dim_notif_log_is_print)
		{
		op_prg_log_entry_write (
			ip_config_warning_loghndl,
			/**  123456789_123456789_123456789_123456789_12 **/
			"WARNING(S):\n"
			"Queuing statistics under 'IP interface' are\n"
			"no more written after time = %f.\n"
			"\n"
			/**  123456789_123456789_123456789_123456789_12 **/
			"CAUSE(S):\n"
			"The statistic dimension is set to %d.\n"
			"However more queues than this number are\n"
			"created on this router.\n"
			"\n"
			"SUGGESTION(S):\n"
			"(For OPNET Modeler users only)\n"
			"Increase the dimension of the statistic array.\n"
			"Change the value of IP_DIM_STAT_INDEX_MAX in\n"
			"the header block of the ip_output_iface\n"
			"process model. Set the dimension of all the\n"
			"local statistics in the 'Interface' menu of\n"
			"the ip_output_iface process model to the new\n"
			"IP_DIM_STAT_INDEX_MAX value.\n"
			"\n"
			"This message will not be repeated.\n",
			time, dimension);
	
   		/* The message won't be repeated.    */ 
		stat_dim_notif_log_is_print = OPC_TRUE;
		}

	FOUT;
	}

void			
qosnl_proc_rate_unspecified (const char* intf_name, double rate)
	{
	static Boolean	log_written = OPC_FALSE;
	
	/* This message will be called when QoS Processing Rate is set to   */
	/* "Link Speed" while there is no link attached to the interface.   */
	FIN (qosnl_proc_rate_unspecified (int intf_num, double rate));
	
	/* If this log message has been written once, don't do	*/
	/* it again.											*/
	if (log_written)
		{
		FOUT;
		}

	/* Indicate that the log message has been written once	*/
	log_written = OPC_TRUE;

	op_prg_log_entry_write (
		ip_qos_cfg_warn_loghndl,
		"WARNING(S):\n"
		" Unable to determine the QoS processing rate on IP interface \"%s\".\n"	
		" The Reserved Bandwidth Type is set to \"Relative\" which means \n"
	    " the processing rate is calculated as a percentage of the link\n"
	    " bandwidth. However, there is no link attached to this IP\n"
		" interface.\n"
		"\n"
		"ACTION(S):\n"
		" Setting the QoS processing rate to %.0f bps. \n"    
		"\n"
		"SUGGESTION(S):\n"
		" If this is a wireless interface set the \"Reserved \n"
		" Bandwidth Type\" attribute for this IP interface\n"
	    " (under IP QoS Parameters) to \"Absolute\" and specify\n"
		" the \"Maximum Reserved Bandwidth\" in bits per second.\n"
		" \n"
		" This message will not be repeated for other IP interfaces.\n",
		intf_name, rate);
	
	FOUT;
	}

void
rsvpnl_no_intf_support (void)
	{
	/** Informs the user that a packet has been reached	**/
	/** on the interface which does not support RSVP.	**/
	/** This message is logged only if the packet has	**/
	/** reached its destination.						**/
	FIN (rsvpnl_no_intf_support (void));

	op_prg_log_entry_write (
			ip_config_error_loghndl,
			"ERROR(S):\n"
			" RSVP packet has been received on a node\n"
			" which does not support RSVP.\n"
			" The packet destination has been reached.\n" 
			"\n"
			"ACTION(S):\n"
			" The packet will be dropped.\n"
			"\n"
			"CAUSE(S):\n"
			" RSVP was not enabled on the interface\n"
			" on which the packet has been received.\n"
			"\n"
			"SUGGESTION(S):\n"
			" Enable RSVP on interfaces at which\n"
			" you expect to receive RSVP packets.\n"
			" RSVP can be enabled by setting the attribute\n"
			" \"RSVP Protocol Parameters.Interface Information.RSVP Status\"\n"
			" to \"Enabled\".\n"
			" To edit the above attribute you may need\n"
			" an intermediate or advanced node model.\n");
	FOUT;
	}
	

void
qosnl_missing_profile (char* missing_profile)
	{
    /** Description of the condition flagged by this    **/
	/** notification log message.                       **/
	FIN (qosnl_missing_profile (missing_profile));

	op_prg_log_entry_write (
	    ip_config_warning_loghndl,
		/**	 123456789_123456789_123456789_123456789_12	**/
		"WARNING(S):\n"
		" The CAR profile <%s> is unknown. It can not\n"
		" be found in the IP QoS configuration object.\n"
		"\n"
		/**	 123456789_123456789_123456789_123456789_12	**/
		"CAUSE(S):\n"
		"1. The profile is not present in the IP QoS\n"
		"   configuration object.\n"
		"2. The IP configuration object is not present\n"
		"   in the network. It can be found by opening\n"
		"   the 'Utilities' palette.\n"
		/**  123456789_123456789_123456789_123456789_12 **/	
		"\n"
		"SUGGESTION(S):\n"
		"1. Add a row in the CAR profile attribute and\n"
		"   define the <%s> profile.\n"
		"2. Open the 'Utilities' palette, drag and drop\n"
		"   the IP QoS configuration object.\n",
		missing_profile, missing_profile);

	FOUT
	}


void
qosnl_no_queues_configured (Objid module_id, char * profile_name)
	{
	char             header [512] = "";
	char             tail   [512] = ""; 
	
	static Objid     last_module_id = -1;
	static char      node_name [OMSC_HNAME_MAX_LEN]= "";
	static Boolean   loghandle_created = OPC_FALSE;
	
	static OmsT_Log_Handle  oms_loghandle;	
	
    /** Creates an aggregate loghandle for storing warnings  **/
	/** about scheduling profiles with no queues configured. **/
	FIN (qosnl_no_queues_configured (module_id, profile_name));

	/* Initialize the log handle. */
	if (loghandle_created == OPC_FALSE)
		{
		/* Create the log header message. */
		oms_log_header_message_create (&header [0],
	   "No queues configured.\n"
	   "\n"
	   "Node Name                Queueing Profile Name\n"
	   "---------                ---------------------");
		
		/* Create the log tail message. */
		oms_log_header_message_create (&tail [0],
		"\n"
		"WARNING(S):\n"
		" Could not process the specified\n"
		" queueing profile.\n"
		" The entry will be ignored.\n"
		"\n"
   		"CAUSE(S):\n"
		"  The profile has no queues\n"
		"  configured.\n"	
 		"\n"
		"SUGGESTION(S):\n" 
		" Add a new row and configure at\n"
		" least one queue for the profile.\n");
				
		/* Create the aggregate log handle that will store instances of this */
		/* log for all the nodes in the network. The aggregate log will be   */
		/* written as a single entry to the simulation log at time 1.0 sec.  */
		/* All the QoS config  initialization should be finished by then.    */
		oms_loghandle = oms_log_handle_create (OpC_Log_Category_Configuration,
			"IP QoS", "No Queues Configured", IP_QOS_LOG_LIMIT, 1.0, header, tail);
						
		/* Make sure we do this only once. */
		loghandle_created = OPC_TRUE;
		}
	
	/* Obtain the new node name from the module_id if it is different */
	/* from the module_id passed in in the previous call.             */    
	if (module_id != last_module_id)
		{
		last_module_id = module_id;
		op_ima_obj_hname_get (op_topo_parent (module_id), node_name, 256);	
		}
	
	/* Append the new log instance. Shorten the names to make them fit.	*/		
	oms_log_message_append (oms_loghandle, "%-25s%s\n", 
		oms_string_shorten (node_name, 20), profile_name);
	
	FOUT
	}

void
qosnl_invalid_unsupported_qos_info (IpT_QoS_Log_Problem_Type problem_type, Objid module_id, 
	char * interface_name, char * policy_name, char * profile_name, char * scheme_type)
	{
	char             header [512] = "";
	char             tail   [5000] = ""; 
    char             details_str [64] = ""; 	
	
	static Objid     last_module_id = -1;
	static char      node_name [OMSC_HNAME_MAX_LEN]= "";
	static Boolean   loghandle_created = OPC_FALSE;
	
	static OmsT_Log_Handle  oms_loghandle;	
	
	/** Creates an aggregate loghandle for storing **/
	/** warnings about unsupported, invalid or     **/
	/** conflicting Ip QoS configuration entires.  **/
	FIN (qosnl_invalid_unsupported_qos_info (<args>));

	/* Initialize the log handle. */
	if (loghandle_created == OPC_FALSE)
		{
		/* Create the log header message. */
		oms_log_header_message_create (&header [0],
			"Invalid/Conflicting/Unsupported IP QoS information.\n"
			"\n"
			"Node Name                Interface Name           Problem Type\n"
			"---------                --------------           ------------\n");
		
		/* Create the log tail message. */
		oms_log_header_message_create (&tail [0],
			"\n"
			"Problem Types Details:\n"
			"\n"
			"1. %s\n" 
			"\n"
			"WARNING(S):\n"
			" Trying to assign conflicting QoS mechanisms.\n"
			" The interface already has the given type of\n"
			" QoS mechanism specified. The conflicting \n"
    		" profile will be ignored.\n"
			"\n"
			"CAUSE(S):\n"
			" There are multiple mechanisms of the same type\n"
			" configured on the interface either directly or\n"
			" via a policy.\n"	
			"\n"
			"SUGGESTION(S):\n"
			" Check <IP QoS Parameters->Interface Information>\n" 
			" for conflicting entries of the given type.\n"
			"\n"
			"\n"
			"\n"
			"2. %s\n"
			"\n"
			"WARNING(S):\n"
			" Multiple types of scheduling configured in \n" 
			" the policy. The scheduling profile is \n"
			" incompatible with other scheduling profiles\n"
			" in the policy. The conflicting profile \n"
			" will be ignored.\n"	
			"\n"
			"CAUSE(S):\n"
			" The policy uses conflicting scheduling \n"
			" mechanisms.\n"
			"\n"
			"SUGGESTION(S):\n"
			" Check configuration of the given policy \n"
			" in <IP QoS Parameters->Traffic Policies>\n" 
			" for conflicting scheduling entries.\n"
			"\n"
			"\n"
			"\n"
			"3. %s\n"
			"\n"
			"WARNING(S):\n"
			" The Inbound Traffic Policy contains an\n"
			" unsupported QoS scheme. The specified\n"
			" entry/profile will be ignored.\n"
			"\n"
			"CAUSE(S):\n"
			" Policing (CAR) is the only supported \n"
			" QoS mechanisms on incoming interfaces.\n"
			" The specified entry does not correspond\n"
			" to a policing profile.\n"
			"\n"
			"SUGGESTION(S):\n"
			" Check configuration of policy\n"
			" in <IP QoS Parameters->Traffic Policies>\n"
			" for unsupported entries such as RED,\n"
			" scheduling, traffic shaping or remarking.\n"
			"\n"
			"\n"
			"\n"
			"4. %s\n" 
			"\n"
			"WARNING(S):\n"
			" The Flow-Based (D)WFQ profile is not supported.\n"
			" The entry will be ignored.\n"	
			"\n"
		    "CAUSE(S):\n"
			" Flow-Based (D)WFQ is currently not\n"
			" supported.\n"	
			"\n"
			"SUGGESTION(S):\n"	
			" Use a Class-Based (D)WFQ profile instead\n"
			"\n"
			"\n"
			"\n"
			"5. %s\n"
			"\n"
			"WARNING(S):\n"
			" Could not process the given queueing profile.\n"
			" The entry will be ignored.\n"	
			"\n"
			"CAUSE(S):\n"
			"  1. The profile is not configured\n"
			"     properly.\n"	
			"  2. The queuing scheme might not be\n"	
			"  	  supported (e.g. Flow_Based WFQ).\n" 
			"\n"
			"SUGGESTION(S):\n"	
			" Check the profile configuration in\n"
			" the <IP QoS Parameters>.\n",
			problem_types_str [IpC_QoS_Log_Conflict_QoS_Scheme],
			problem_types_str [IpC_QoS_Log_Conflict_Scheduling],
			problem_types_str [IpC_QoS_Log_Unsupport_In_Iface_Scheme],
			problem_types_str [IpC_QoS_Log_Unsupport_Flow_Based],
			problem_types_str [IpC_QoS_Log_Invalid_Profile]);	
			
		
		/* Create the aggregate log handle that will store instances of this */
		/* log for all the nodes in the network. The aggregate log will be   */
		/* written as a single entry to the simulation log at time 1.0 sec.  */
		/* All the QoS config  initialization should be finished by then.    */
		oms_loghandle = oms_log_handle_create (OpC_Log_Category_Configuration,
			"IP QoS", "Invalid/Conflicting/Unsupported Info", IP_QOS_LOG_LIMIT, 1.0, header, tail);
						
		/* Make sure we do this only once. */
		loghandle_created = OPC_TRUE;
		}
	
	/* Obtain the new node name from the module_id if it is different */
	/* from the module_id passed in in the previous call.             */    
	if (module_id != last_module_id)
		{
		last_module_id = module_id;
		op_ima_obj_hname_get (op_topo_parent (module_id), node_name, 256);	
		}
	
	/* Create the details string based on the problem type. */
	switch (problem_type)
			{
			case IpC_QoS_Log_Conflict_QoS_Scheme:
			sprintf (details_str, " [%s/%s]", scheme_type, profile_name);
			break;
									
			case IpC_QoS_Log_Conflict_Scheduling:
			sprintf (details_str, " [%s/%s]", policy_name, profile_name);	
			break;

			case IpC_QoS_Log_Unsupport_In_Iface_Scheme:
			sprintf (details_str, " [%s/%s]", policy_name, profile_name);
			break;
		
			case IpC_QoS_Log_Unsupport_Flow_Based:
			sprintf (details_str, " [%s]", profile_name);
			break;
				
			case IpC_QoS_Log_Invalid_Profile:
			sprintf (details_str, " [%s]", profile_name);
			break;
			}
	
	/* Append the new log instance. Shorten the names to make them fit.	*/		
	oms_log_message_append (oms_loghandle, "%-25s%-25s%s%s\n",
				oms_string_shorten (node_name, 20), 
				oms_string_shorten (interface_name, 20),
				problem_types_str [problem_type],
				details_str);
		      
	FOUT;
	}


void
qosnl_qos_info_not_resolved (IpT_QoS_Log_Unresolved_Info unresolved_info, Objid module_id, 
	char * entry_name, char * attribute_name)
	{
	char             header [512] = "";
	char             tail   [5000] = ""; 
    char             details_str [64] = ""; 	
	
	static Objid     last_module_id = -1;
	static char      node_name [OMSC_HNAME_MAX_LEN]= "";
	static Boolean   loghandle_created = OPC_FALSE;
	
	static OmsT_Log_Handle  oms_loghandle;	
	
	/** Creates an aggregate loghandle for storing **/
	/** warnings about unresolved Ip QoS entries.  **/
	FIN (qosnl_qos_info_not_resolved (<args>));

	
	/* Initialize the log handle. */
	if (loghandle_created == OPC_FALSE)
		{
		/* Create the log header message. */
		oms_log_header_message_create (&header [0],
			"Unresolved IP QoS entry.\n"
			"\n"
			"Node Name                Attribute Name           Unresolved Entry\n"
			"---------                --------------           ----------------");
		
		/* Create the log tail message. */
		oms_log_header_message_create (&tail [0],
			"\n"
            "Unresolved Entry Details:\n"
	        "\n"
	        "1. %s\n"
	        "\n"
			"WARNING(S):\n"
	        " The specified entry is unknown.\n"
	        " It cannot be found in the IP \n"
	        " QoS Parameters->Attribute Name\n"
	        " configuration.\n"		
	        "\n"
	        "CAUSE(S):\n"
	        " The entry is not present in the\n"
	        " IP QoS Parameters configuration.\n"
	        "\n"
	        "SUGGESTION(S):\n"  
	        " Add a row in IP QoS Parameters->\n"
	        " Attribute Name and define a new entry.\n"
	        "\n"
	        "\n"
	        "\n"
	        "2. %s\n"
	        "\n"
            "WARNING(S):\n"
	        " QoS information configured on\n"
	        " the interface will be ignored.\n"
			"\n"
			"CAUSE(S):\n"
			" 1. The interface is unconnected.\n"
			" 2. This interface is non-existent\n"
			"    in this node.\n"	
			"\n"
			"SUGGESTION(S):\n"
			" 1. Check whether there is a link\n"
			"    connected to this interface.\n"
			" 2. Use a valid interface name.\n"
			"    Select one of the interface\n"
			"    names configured in IP Routing\n"
			"    Parameters->Interface Information.\n"
			"\n"
			"\n"
			"\n"
			"3. %s\n"
			"\n"
			"WARNING(S):\n"
			" The specified incoming interface\n"
			" name could not be resolved.\n"
			" The packet classification\n"
			" criterion will be ignored.\n" 
			"\n"
			"CAUSE(S):\n"
			" 1. An unconnected interface is\n"
			"    used as a Match Value for\n"	
			"    packet classification.\n" 	
			"\n"
			" 2. An invalid interface name is\n"
			"    used as a Match Value for\n"
			"    packet classification.\n"   
			"\n"
			"SUGGESTION(S):\n" 
			" 1. Check whether there is a link\n"
			"    connected to this interface.\n"
			" \n"
			" 2. Use a valid interface name.\n"
			"    Select one of the interface\n"
			"    names configured in IP Routing\n"
			"    Parameters->Interface Information.\n"
			"\n"
			"\n"
			"\n"
			"4. %s\n"
			"\n"
			"WARNING(S):\n"
			" The specified IP Access Control\n"
			" List name could not be resolved.\n"
			" The packet classification  \n"
			" criterion will be ignored.\n"
			"\n"
			"CAUSE(S):\n"
			" The IP Access Control List\n"
			" is not configured in IP Routing\n"
			" Parameters->Extended ACL Configuration.\n"
			"\n"
			"SUGGESTION(S):\n"
			" Add a row and configure a new\n"
			" ACL in IP Routing Parameters-> \n"
			" Extended ACL Configuration.\n",
			unresolved_info_str [IpC_QoS_Log_Unresolved_Entry_Name],
		    unresolved_info_str [IpC_QoS_Log_Unresolved_Iface_Name],
		    unresolved_info_str [IpC_QoS_Log_Unresolved_Iface_Match],
		    unresolved_info_str [IpC_QoS_Log_Unresolved_ACL_Name]);
		
		
		
		
		/* Create the aggregate log handle that will store instances of this */
		/* log for all the nodes in the network. The aggregate log will be   */
		/* written as a single entry to the simulation log at time 1.0 sec.  */
		/* All the QoS config  initialization should be finished by then.    */
		oms_loghandle = oms_log_handle_create (OpC_Log_Category_Configuration,
			"IP QoS", "Unresolved Info", IP_QOS_LOG_LIMIT, 1.0, header, tail);
						
		/* Make sure we do this only once. */
		loghandle_created = OPC_TRUE;
		}
	
	/* Obtain the new node name from the module_id if it is different */
	/* from the module_id passed in in the previous call.             */    
	if (module_id != last_module_id)
		{
		last_module_id = module_id;
		op_ima_obj_hname_get (op_topo_parent (module_id), node_name, 256);	
		}
	
	/* Create the details string. */
	sprintf (details_str, "%s [%s]", unresolved_info_str [unresolved_info], entry_name);
		
	/* Append the new log instance. Shorten the names to make them fit.	*/		
	oms_log_message_append (oms_loghandle, "%-25s%-25s%s\n",
				oms_string_shorten (node_name, 20), 
				oms_string_shorten (attribute_name, 20),
				details_str);
		      
	FOUT;
	}


void
ip_qosnl_rsvp_config_missing_msg_add  (char* intf_name, Objid node_objid)
	{
	char							node_name [OMSC_HNAME_MAX_LEN];
	char*							msg_ptr;

	
	/* Add a intf name and node name to the message list.	*/
	FIN (ip_qosnl_rsvp_config_missing_msg_add (intf_name, node_objid));
		
	/* If the list does not exist, create it.		*/
	if (rsvp_qos_lptr == OPC_NIL)
		rsvp_qos_lptr = op_prg_list_create ();	
	
	/* Get the node name.	*/
	oms_tan_hname_get (node_objid, node_name);

	/* Allocate memory for the string.	*/
	msg_ptr = (char*) op_prg_mem_alloc (64);
		
	/* Append the entry to the string. Shorten the node names to make them fit	*/		
	sprintf (msg_ptr, "%-30s  %-10s\n",
	oms_string_shorten (node_name, 30), 
	oms_string_shorten (intf_name, 30));
	
	op_prg_list_insert (rsvp_qos_lptr, msg_ptr, OPC_LISTPOS_TAIL);
		
	FOUT;
	}

void
ip_qosnl_rsvp_config_check_write (void* PRG_ARG_UNUSED (state_ptr), int PRG_ARG_UNUSED (code))
	{
	char								msg_str [250 * 128] = "";
	char								*instances_string;
	int									i, num_entries;

	/* 	Write a log message about invalid RSVP configuration.	*/
	FIN (ip_qosnl_rsvp_config_check_write ());

	/* No messages should be written if the list is empty.	*/
	if (rsvp_qos_lptr == OPC_NIL)
		FOUT;
				
	/* Get the size of the list.	*/
	num_entries = op_prg_list_size (rsvp_qos_lptr);
	
	/* Limit the number of entries to 250	*/
	if (num_entries > 250)
		num_entries = 250;
					
	/* Loop through the list and append a string 			*/
	/* representation of the entries to the list.			*/
	for (i = 0; i < num_entries; i++)
		{
		/* Get the entry at the top of the list.			*/
		instances_string = (char*)
			op_prg_list_remove (rsvp_qos_lptr, OPC_LISTPOS_HEAD);
		
		strcat (msg_str, instances_string);
		}

	if (num_entries > 0)
		{	
		op_prg_log_entry_write (ip_qos_config_error_loghndl,
			"ERROR:\n"
			" This network contains RSVP-enabled interfaces, but\n"
			" IP QoS was not configured to support WFQ or Custom\n"
			" Queuing on these interfaces.\n"
			"\n"
			"POSSIBLE CAUSE:\n"
			" RSVP was enabled on some interfaces while WFQ or\n"
			" Custom Queuing was not configured for these interfaces.\n"
			"\n"
			"ACTION:\n"
			" RSVP will be disabled on the interfaces.\n"
			"\n"	
			"SUGGESTIONS:\n"
			" Configure IP QoS information for each interface\n"
			" supporting RSVP using \"IP QoS Parameters->\n"
			" Interface Information\" attribute:\n"
			" and edit \"QoS Schemes\" to support either\n"
			" WFQ or Custom Queuing.\n"
			"\n"
			" The following is the list of interfaces on which\n"
			" RSVP was enabled, but QoS was not set to WFQ or Custom Queuing:\n"
			"\n"
			"==========================================================\n"
			"\n"
			"Node Name                       Interface Name\n"
			"\n"
			"==========================================================\n"
			"%s\n", msg_str);
		
		/* Free memory allocated to the list and the individual entries in the list.	*/
		op_prg_list_free (rsvp_qos_lptr);
		op_prg_mem_free (rsvp_qos_lptr);
		
		}
		
	FOUT;
	}
