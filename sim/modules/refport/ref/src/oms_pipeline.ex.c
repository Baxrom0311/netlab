/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/utilities/oms/oms_pipeline.ex.c (16042 bytes, 434 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* oms_pipeline.ex.c */
/* Opnet Model Support package - pipeline stage support sub-pacakge. */

/****************************************/
/*  	Copyright (c) 1987-2008		*/
/*     by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

#define OMSC_EXPORT DLLEXPORT

/* ---- (SECTION_INC) Include Directives ---- */
#include "opnet.h"
#include "oms_pipeline.h"
#include "oms_pr.h"
#include "oms_basetraf_ext.h"
#include "oms_tan.h"
#include <math.h>

/* ---- (SECTION_VARS) Global Variables ---- */
/* Notification log for ethernet */
Log_Handle	ethernet_results_log_handle;

/* ---- (SECTION_PROTO) Local Function Prototypes */

/* ---- (SECTION_FUNC) Functions. ---- */


OMSC_EXPORT OmsT_Pipeline_Channel_State*
oms_pipeline_channel_state_create ()
	{
	OmsT_Pipeline_Channel_State*			state_ptr;
	static Pmohandle						channel_state_pmo_handle = OPC_NIL;


	/* Create a structure to hold information related to a channel. This information	*/
	/* allows a pipeline stage to access cached information on a per channel basis 		*/
	/* a) more rapidly than by calling op_ima_obj_attr_get(); and b) where this info.	*/
	/* is private to this channel, may change over time, and is computed by this stage,	*/
	/* and therefore unknown to the simulation kernel. 									*/
	FIN (oms_pipeline_channel_state_create ())

	/* Only register this class of memory on the first call.  */
	if (!channel_state_pmo_handle)
		{
		/* Obtain the memory category's handle. Note that this may also be obtained	*/
		/* in other services using the same category (e.g., other pipeline stages); */
		/* though their calls may be redundant, they will share the memory class, 	*/
		/* since op_prg_pmo offers a rendez-vous by name service. 					*/
		channel_state_pmo_handle = op_prg_pmo_define ("OMS Pipeline Channel State",
			sizeof (OmsT_Pipeline_Channel_State), 25);
		}

	/* Obtain a single channel state object from the pooled memory category. */
	state_ptr = (OmsT_Pipeline_Channel_State*) op_prg_pmo_alloc (channel_state_pmo_handle);

	/* Initialize the channel mode to a neutral value. We need to do    */
	/* that in order to avoid the channel mode for a non-Ethernet link  */
	/* being set to values that inhibit the link stats update at endsim.*/
	state_ptr->chan_mode = EthC_Unknown_Mode; 

    /* Initialize the state values. */
	state_ptr->congestion_area  = OPC_FALSE;
	state_ptr->node_name_str    = OPC_NIL;
    state_ptr->link_name_str    = OPC_NIL;
    state_ptr->tx_name_str      = OPC_NIL;

	/* If link usage OT reports are being written, then peak information may need to be tracked.	*/
	if (OMSC_BGUTIL_LINK_REPORT_ALL_PEAK == oms_bgutil_link_report_sim_attr_get ())
		{
		state_ptr->peak_usage_info_ptr = (OmsT_Bgutil_Link_Usage_Info *) op_prg_mem_alloc (sizeof (OmsT_Bgutil_Link_Usage_Info));
		op_prg_list_init (&(state_ptr->peak_usage_info_ptr->flow_peak_list));
		}
	else
		state_ptr->peak_usage_info_ptr = OPC_NIL;
	
	FRET (state_ptr);
	}


OMSC_EXPORT double
oms_pipeline_prop_delay_calc (Objid link_objid)
    {
	Objid		tx_objid, sender_node_objid;
	Objid		rx_objid, receiver_node_objid;
	double		rx_xpos, rx_ypos, rx_zpos;
	double		tx_xpos, tx_ypos, tx_zpos;
	double		sqr_x_diff, sqr_y_diff, sqr_z_diff;
	double		pt_pt_distance;
	double		link_speed;
	double		prop_delay;

	/** Compute propagation delay for a packet transmitted on a point-to-point link	**/
	FIN (oms_pipeline_prop_delay_calc (link_objid))

	/* Obtain the propagation delay assigned to this link. */
	op_ima_obj_attr_get (link_objid, "delay", &prop_delay);

	/*  Look for a special symbolic value that reprsents a delay that is a function of 	*/
	/* the distance between the link's endpoints. 										*/
	if (prop_delay == OMSC_PIPELINE_PROPDEL_DISTANCE_BASED)
	    {
	    /* Get sending and receiveing node Objid's */
	    rx_objid = op_topo_assoc (link_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTRX, 0);
	    receiver_node_objid = op_topo_parent (rx_objid);

	    tx_objid = op_topo_assoc (link_objid, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_PTTX, 0);
	    sender_node_objid = op_topo_parent (tx_objid);

	    if (receiver_node_objid == sender_node_objid)
			{
			rx_objid = op_topo_assoc (link_objid,OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTRX,1);
			receiver_node_objid = op_topo_parent (rx_objid);
			}

		/* Obtain the signal propagation speed for this link (in meters/sec.)	*/
	    op_ima_obj_attr_get (link_objid,"Propagation Speed", &link_speed);

	    op_ima_obj_attr_get (sender_node_objid, "geo_x", &tx_xpos);
	    op_ima_obj_attr_get (sender_node_objid, "geo_y", &tx_ypos);
	    op_ima_obj_attr_get (sender_node_objid, "geo_z", &tx_zpos);
	    op_ima_obj_attr_get (receiver_node_objid, "geo_x", &rx_xpos);
	    op_ima_obj_attr_get (receiver_node_objid, "geo_y", &rx_ypos);
	    op_ima_obj_attr_get (receiver_node_objid, "geo_z", &rx_zpos);
	
	    /* Compute distance between transmitter and receiver */
	    sqr_x_diff = pow ((fabs (tx_xpos - rx_xpos)), 2.0);
	    sqr_y_diff = pow ((fabs (tx_ypos - rx_ypos)), 2.0);
	    sqr_z_diff = pow ((fabs (tx_zpos - rx_zpos)), 2.0);
	    
		/* Compute the propagation delay for the link based on the distance between the nodes. */
	    pt_pt_distance = sqrt (sqr_x_diff + sqr_y_diff + sqr_z_diff);

	    /* Compute prop delay in seconds and override the value on the link itself so that 	*/
		/* this calculation need not be performed again. 									*/
	    prop_delay = (pt_pt_distance / (double)link_speed);
	    op_ima_obj_attr_set (link_objid, "delay", prop_delay);
	    }
	else
		{
		/* The value is not symbolic. Just use it as specified. */
		}
	
	FRET (prop_delay)
    }


EthT_Pipeline_Tx_Ch_Mode
oms_pipeline_tx_ch_mode_determine (Objid tx_ch_objid)
    {
    Objid						node_objid, comp_channel_objid, tx_objid, mod_objid, link_objid;
	Objid 						mac_comp_objid, mac_attr_objid;
    List						proc_record_handle_list;
	Boolean 					matched_hub, mac_op_mode;
	EthT_Pipeline_Tx_Ch_Mode  	result;
	char						error_msg [256];
	static Boolean				first_call = OPC_TRUE;
	static Boolean				routed_bgutil_possible;
	int							max_index = 0;
	OmsT_Bgutil_Static_Elem*	bgutil_link_array;
	double 					    dummy; 

    /** Uses the tx_ch_objid to determine if the transmitter channel is being	**/
    /** used in a hub.  If the transmitter channel is not in a hub node, this	**/
	/** procedure determines whether it is being used in a full duplex or 		**/
	/** half duplex mode.														**/
    /** Returns EthC_From_Hub, EthC_Not_From_Hub_Full_Duplex, 					**/
	/** EthC_Not_From_Hub_Half_Duplex, EthC_Unknown_Mode.						**/
    FIN (oms_pipeline_tx_ch_mode_determine (Objid tx_ch_objid));

    /* Initialize the process discovery list. */
    op_prg_list_init (&proc_record_handle_list);

    /* First check to see if this transmitter channel is connected to a hub. 		*/
	/* Use the op_topo package to walk the topology of the transmitter channel's	*/
	/* node to get the object id of the module connected to the transmitter.		*/
    comp_channel_objid = op_topo_parent (tx_ch_objid);
    tx_objid = op_topo_parent (comp_channel_objid);
    node_objid = op_topo_parent (tx_objid);
	mod_objid = op_topo_assoc (tx_objid, OPC_TOPO_ASSOC_IN, OPC_OBJMTYPE_MODULE, 0);

    /* Discover if this module is an ethernet hub module by checking if it	*/
    /* has registered a value of 'eth_hub' for the value of					*/
    /* the 'protocol' attribute.											*/
    matched_hub = oms_pr_process_discover (OPC_OBJID_INVALID, &proc_record_handle_list,
		"module objid",   	OMSC_PR_OBJID,  mod_objid,
		"protocol",  		OMSC_PR_STRING, "eth_hub",
		OPC_NIL);

	/* It may be a case that this module is a shared LAN MAC module. Check	*/
	/* if it has registered a value of 'shared_lan' for the value of the	*/
    /* the 'lan_type' attribute.											*/
	if (matched_hub == OPC_COMPCODE_FAILURE)
		{
		matched_hub = oms_pr_process_discover (OPC_OBJID_INVALID, &proc_record_handle_list,
			"module objid",   	OMSC_PR_OBJID,  mod_objid,
			"sub_protocol",  	OMSC_PR_STRING, "shared_lan",
			OPC_NIL);
		}

	/* We are not interested in the actual process registry 				*/
	/* information, but only whether or not it matched an ethernet hub.		*/
	/* Deallocate process registry information. Note that we do not			*/
	/* deallocate the memory referenced by the members of the process		*/
	/* record handle list. This is because the members of this list are		*/
	/* pointers to memory also referenced in the global process registry.	*/
	while (op_prg_list_size (&proc_record_handle_list))
		op_prg_list_remove (&proc_record_handle_list, OPC_LISTPOS_HEAD);

    if (matched_hub == OPC_COMPCODE_SUCCESS)
		{
		/* This transmitter channel is connected to a hub.	*/
		result = EthC_From_Hub;
		}
    else 
		{
		/* This module should be an ethernet mac or llm mac, or at least 	*/
		/* something which supports operational_mode attr specifying		*/
		/* full duplex vs. half duplex modes of operation.					*/
		if (op_ima_obj_attr_exists (mod_objid, "MAC Parameters"))
			{
			/* Check the operational mode. 							*/
			/* It is a toggle attr, where by convention enabled		*/
			/* (OPC_TRUE) means full duplex mode.					*/
			op_ima_obj_attr_get (mod_objid, "MAC Parameters", &mac_comp_objid);
			mac_attr_objid = op_topo_child (mac_comp_objid, OPC_OBJTYPE_GENERIC, 0);
			
			if (op_ima_obj_attr_exists (mac_attr_objid, "Operational Mode"))
				{
				op_ima_obj_attr_get (mac_attr_objid, "Operational Mode", &mac_op_mode);
			
				if (mac_op_mode == OPC_TRUE)
					{
					result = EthC_Not_From_Hub_Full_Duplex;
					}
				else 
					{
					result = EthC_Not_From_Hub_Half_Duplex;
					}
				}
			else	
				{
				/* This module does not have an operational mode attr.	*/
				op_prg_odb_print_major (OPC_NIL);
				sprintf (error_msg, "for transmitter channel (%i)", tx_ch_objid);
				op_sim_message ("Unable to determine ethernet operational mode", error_msg);

				result = EthC_Unknown_Mode;
				}
			}
		else
			{
			/* This module is not a MAC */
			op_prg_odb_print_major (OPC_NIL);
			sprintf (error_msg, "for transmitter channel (%i)", tx_ch_objid);
			op_sim_message ("Unable to determine ethernet operational mode", error_msg);
			result = EthC_Unknown_Mode;
			}
		}

	/** Provide warnings, if necessary, concerning the interaction of Ethernet	**/
	/** and background utilization. 											**/
	
	if (first_call == OPC_TRUE)
		{
		/* Remember for next call. */
		routed_bgutil_possible = (oms_basetraf_set_bgutil_for_demands()) ?
			OPC_TRUE : OPC_FALSE;
		first_call = OPC_FALSE;
		}

	/* When dynamic (or routed) background utilization is present in the network, 	*/
	/* inform the user that s/he may not get the expected impact of the bkgnd util.	*/
	if (routed_bgutil_possible == OPC_TRUE &&
		(result == EthC_From_Hub ||
		 result == EthC_Not_From_Hub_Half_Duplex))
		{
		/* Warn that we might have routed bgutil tracer */
		/* packets cross the channel but we will ignore	*/
		/* them because we are half_duplex.				*/
		oms_pipeline_half_duplex_tim_exists_write ();
		}

	/* Similarly, provide warnings for 'static' background utilization, which can	*/
	/* be assigned to ethernet links, but cannot do anything in half-duplex configs.*/
	if  (result == EthC_From_Hub ||
		result == EthC_Not_From_Hub_Half_Duplex)
		{
		/* Because we are in half duplex mode,			*/
		/* we need to check if we have any background 	*/
		/* utilization specified on this link 			*/
		/* Obtain the object identifier of the link connected to the */
		/* transmitter channel. 									 */
		link_objid = op_topo_assoc (tx_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJMTYPE_LINK, 0);

		/* Check the background link attribute. */
		bgutil_link_array = oms_bgutil_static_attr_get (link_objid, node_objid, &max_index, &dummy);

		/* If the max index is not more than 0, we	*/
		/* are ok and no memeory was allocated.		*/
		/* Otherwise, the link has some				*/
		/* background utilization specified and		*/
		/* we will log that fact.					*/
		if (max_index > 0)
			{
			/* Free the array just returned to us. */
			op_prg_mem_free (bgutil_link_array);
			
			/* Generate a notification log message to indicate that	*/
			/* the background utilization link attribute has data	*/
			/* for an ethernet link in half duplex mode.			*/
			oms_pipeline_half_duplex_bgutil_link_attr_write (tx_objid, link_objid);
			}
		}
	
	FRET (result);
	}

static void
oms_pipeline_notification_log_init (void)
	{
	static Boolean notif_logs_initialized = OPC_FALSE; 
	int 		   ethernet_results_log_limit = 128; 
	/* Initializes needed log handles */
	FIN (oms_pipeline_notification_log_init ()); 
	
	/* Create log handles if not already created */
	if (notif_logs_initialized == OPC_FALSE)
		{
		ethernet_results_log_handle = op_prg_log_handle_create (OpC_Log_Category_Results, 
			"Ethernet", "No Results", ethernet_results_log_limit);
		notif_logs_initialized = OPC_TRUE; 
		}
	
	FOUT; 
	}


void
oms_pipeline_half_duplex_bgutil_link_attr_write (Objid tx_objid, Objid link_objid)
	{
	char        link_hname [OMSC_HNAME_MAX_LEN] = "Unknown";
	char        node_hname [OMSC_HNAME_MAX_LEN] = "Unknown";
	Objid		node_objid;

	/**	Generates a notification log message to indicate that	**/
	/**	the background utilization link attribute has data		**/
	/** for an ethernet link in half duplex mode.				**/
	FIN (oms_pipeline_half_duplex_bgutil_link_attr (Objid link_objid))

	/* Initialize the log handle needed for the log message */
	oms_pipeline_notification_log_init (); 
		
	/* Use the topology analysis package to get the hierarchical name of the link. */
	oms_tan_hname_get (link_objid, link_hname);

	/* Get the node objid. */ 
	node_objid = op_topo_parent (tx_objid);

	/* Use the topology analysis package to get the hierarchical name of the node. */
	oms_tan_hname_get (node_objid, node_hname);
	
	op_prg_log_entry_write (ethernet_results_log_handle,
		"SYMPTOMS(S):\n"
		" Background Load not affecting\n"
		" ethernet delays, throughput, or\n"
		" utilization on ethernet link (%s).\n"
		" Background Load was specified\n"
		" with the \"Background Load\"\n"
		" link attribute.\n"
		"\n"
		"CAUSES(S):\n"
		" Ethernet MAC in node (%s) connected to\n"
		" link (%s) is in \"Half Duplex\" mode.\n"
		" Background Load is unable to affect\n"
		" delays, throughput, or utilization of\n"
		" ethernet links operating in half-duplex mode.\n"
		"\n"
		"REMEDIAL ACTION(S):\n"
		" Use \"Full Duplex\" mode ethernet MACs.\n"
		" Lan Level Models, stations, bridges,\n"
		" switches and routers can have\n"
		" \"Full Duplex\" connections. Hub\n"
		" MACs always operate in \"Half Duplex\"\n"
		" mode.", link_hname, node_hname, link_hname);
	
    FOUT;
    }

void
oms_pipeline_half_duplex_tim_exists_write (void)
	{
    static Boolean	log_message_written = OPC_FALSE;

    FIN (oms_pipeline_half_duplex_tim_exists_write (void));

	/* Initialize the log handle needed for the log message */
	oms_pipeline_notification_log_init ();
	
    if (log_message_written == OPC_FALSE)
		{
		/* Set flag to avaoid duplicate message generaion.		*/
		log_message_written = OPC_TRUE;
		op_prg_log_entry_write (ethernet_results_log_handle,
			"SYMPTOMS(S):\n"
			" Background Traffic not affecting some\n"
			" ethernet link delays, throughput, or\n"
			" utilization.\n"
			"\n"
			"CAUSES(S):\n"
			" Background Traffic will not affect\n"
			" delays, throughput, or utilization of\n"
			" ethernet links connected to a \"Half\n"
			" Duplex\" mode ethernet MAC. Background\n"
			" Traffic exists in this network, and some\n"
			" Ethernet MACs in use in this network\n"
			" are in \"Half Duplex\" mode.\n"
			"\n"
			"REMEDIAL ACTION(S):\n"
			" Use \"Full Duplex\" mode ethernet MACs.\n"
			" Lan Level Models, stations, bridges,\n"
			" switches and routers can have\n"
			" \"Full Duplex\" mode ethernet MACs.  Hub\n"
			" MACs always operate in \"Half Duplex\""
			" mode.");

		}
 
	FOUT;
    }

