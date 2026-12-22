/* PROVENANCE: the reference's own process model tr/tr_hub_proc.pr.m, OPNET Modeler 14.5 standard model library,
 * turned into its C form by the reference's own tool in the reference VM on 2026-12-22:
 *   op_mko.exe -type pr -m tr_hub_proc -mod_dirs C:\Users\Docker\nlgen_pr
 * (27318 bytes, 777 lines as generated; sha256 6733306f4fea1bbba7854fdb95c55fbe38c6367a557d2edddc175a9e24a36f70).
 * The installation ships this model as a .pr.m only. Manifest row: model `tr_hub_proc` in
 * ~/netlab-oracles/opnet/generated-pr/manifest.tsv, which also holds the .pr.m's checksum; eight
 * models that DO ship a .pr.c were regenerated the same way and each differs from the shipped
 * file in the stamp line only. Not our work. Used under the permission recorded in
 * sim/CONTRACT.md. Changes: this header; CR removed.
 */
/* Process model C form file: tr_hub_proc.pr.c */
/* Portions of this file copyright 1986-2008 by OPNET Technologies, Inc. */



/* This variable carries the header into the object file */
const char tr_hub_proc_pr_c [] = "MIL_3_Tfile_Hdr_ 145A 30A op_mko 7 6B2AFA49 6B2AFA49 1 DOCKERW-5LKQBAQ Docker 0 0 none none 0 0 none 0 0 0 0 0 0 0 0 1e80 8                                                                                                                                                                                                                                                                                                                                                                                                    ";
#include <string.h>



/* OPNET system definitions */
#include <opnet.h>



/* Header Block */

#include	"oms_tan.h"
#include	"oms_basetraf_ext.h"
#include	"oms_pr.h"
#include	"tr_support.h"
#include 	"tr_notif_log_support.h"

#define PK_ARRIVAL	op_intrpt_type () == OPC_INTRPT_STRM

#define IN_STRM_0 	0
#define IN_STRM_1   1
#define IN_STRM_2	2

#define OUT_STRM_0  0
#define OUT_STRM_1  1
#define OUT_STRM_2	2

/* Indicate */
#define	TRC_HUB_INVALID_MAC_ADDR		-99
#define TRC_HUB_UNINIT_MAC_ADDR			-2

/* Define the data structure for holding the port information. */
typedef struct
	{
	Boolean		connected;				/* Indication whether port is used. It	*/
										/* is considered used if there is a		*/
										/* node on the other side.				*/
	Objid		remote_mod_objid;		/* Object id of the node connected to	*/
										/* this port.							*/
	int			remote_rx_strm_index;	/* Stream index of the packet connected	*/
										/* from the destination's receiver to	*/
										/* the destination's MAC.				*/
	int			tx_strm_index;			/* Output stream index for this port.	*/
	int			rx_strm_index;			/* Input stream index for this port.	*/
	OpT_Int64	remote_mac_addr;		/* MAC address of the node connected	*/
										/* to this port.						*/
	} Tr_Hub_Port_Info;

/***** Function Declaration. */
static void			tr_hub_stats_register ();
static OpT_Int64	tr_hub_remote_mac_addr_obtain (Objid node_objid);
static void			tr_hub_update_stats (Packet* pkptr, int strm_index);
static void			tr_hub_port_info_table_print ();

/* End of Header Block */

#if !defined (VOSD_NO_FIN)
#undef	BIN
#undef	BOUT
#define	BIN		FIN_LOCAL_FIELD(_op_last_line_passed) = __LINE__ - _op_block_origin;
#define	BOUT	BIN
#define	BINIT	FIN_LOCAL_FIELD(_op_last_line_passed) = 0; _op_block_origin = __LINE__;
#else
#define	BINIT
#endif /* #if !defined (VOSD_NO_FIN) */



/* State variable definitions */
typedef struct
	{
	/* Internal state tracking for FSM */
	FSM_SYS_STATE
	/* State Variables */
	int	                    		transceiver_count                               ;	/* Total number of ports for this hub.  */
	Tr_Hub_Port_Info*	      		tr_hub_port_info                                ;	/* Port information table maintained by this hub.  */
	Stathandle	             		tr_ring_util_lshandle                           ;	/* Utilization statistic handle.  */
	Stathandle	             		tr_ring_thru_bps_lshandle                       ;	/* Traffic forwarded (bits/sec) statistic handle  */
	Stathandle	             		tr_ring_thru_pps_lshandle                       ;	/* Traffic forwarded (packets/sec) statistic handle  */
	TrT_Sim_Eff_Mode	       		tr_sim_eff_mode                                 ;	/* Tracks if simulation transmission efficiency is on.  */
	double	                 		tr_hub_data_rate                                ;	/* Data rate of the connected token ring LAN.  */
	} tr_hub_proc_state;

#define transceiver_count       		op_sv_ptr->transceiver_count
#define tr_hub_port_info        		op_sv_ptr->tr_hub_port_info
#define tr_ring_util_lshandle   		op_sv_ptr->tr_ring_util_lshandle
#define tr_ring_thru_bps_lshandle		op_sv_ptr->tr_ring_thru_bps_lshandle
#define tr_ring_thru_pps_lshandle		op_sv_ptr->tr_ring_thru_pps_lshandle
#define tr_sim_eff_mode         		op_sv_ptr->tr_sim_eff_mode
#define tr_hub_data_rate        		op_sv_ptr->tr_hub_data_rate

/* These macro definitions will define a local variable called	*/
/* "op_sv_ptr" in each function containing a FIN statement.	*/
/* This variable points to the state variable data structure,	*/
/* and can be used from a C debugger to display their values.	*/
#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE
#define FIN_PREAMBLE_DEC	tr_hub_proc_state *op_sv_ptr;
#define FIN_PREAMBLE_CODE	\
		op_sv_ptr = ((tr_hub_proc_state *)(OP_SIM_CONTEXT_PTR->_op_mod_state_ptr));


/* Function Block */

#if !defined (VOSD_NO_FIN)
enum { _op_block_origin = __LINE__ + 2};
#endif

static void
tr_hub_stats_register ()
	{
	/** Registers statistics collected by this node.	**/
	FIN (tr_hub_stats_register ());

	tr_ring_util_lshandle	  = op_stat_reg ("Token Ring.Utilization",						OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	tr_ring_thru_bps_lshandle = op_stat_reg ("Token Ring.Traffic Forwarded (bits/sec)", 	OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	tr_ring_thru_pps_lshandle = op_stat_reg ("Token Ring.Traffic Forwarded (packets/sec)",	OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
	
	FOUT;
	}

static OpT_Int64
tr_hub_remote_mac_addr_obtain (Objid node_objid)
	{
	OpT_Int64		remote_mac_address = TRC_HUB_INVALID_MAC_ADDR;
	int				integer_remote_mac_address = TRC_HUB_INVALID_MAC_ADDR;
	Objid			mac_comp_objid;
	Objid			mac_attr_objid;
	
	/** Determines the MAC address of the connected remote	**/
	/** node. If it happens to be a hub, then an invalid	**/
	/** address (representing a hub) is returned. The code	**/
	/** which uses this address (statistics collection)		**/
	/** knows how to handle this case.						**/
	FIN (tr_hub_remote_mac_addr_obtain (node_objid));

	/* Check if the remote node has a mac address associated	*/
	/* with it. This check is necessary if a hub is connected	*/
	/* to another hub and the hubs dont have any mac addresses.	*/
	
	if (op_ima_obj_attr_exists (node_objid, "MAC Parameters") == OPC_TRUE)
		{
		/* Obtain the node compound attribute id				*/
		op_ima_obj_attr_get (node_objid, "MAC Parameters",&mac_comp_objid); 
		mac_attr_objid = op_topo_child (mac_comp_objid, OPC_OBJTYPE_GENERIC, 0);
		
		/* Get the address.	*/
		op_ima_obj_attr_get (mac_attr_objid, "Address", &integer_remote_mac_address);
		remote_mac_address = integer_remote_mac_address;
		}

	FRET (remote_mac_address);
	}


static void
tr_hub_update_stats (Packet* pkptr, int strm_index)
	{
	int			i;
	OpT_Int64	remote_mac_address, strm_mac_address;
	double		pk_size;
	Boolean		update_statistics = OPC_FALSE;
	double		transmission_end_time;

	/** Updates statistics based on the incoming packet.	**/
	/** If the packet is from the source node, then update	**/
	/** the statistics; otherwise do not. This is because	**/
	/** of the nature of token ring, the packet circulates	**/
	/** and may com eto the hub multiple times.				**/
	FIN (tr_hub_update_stats (pkptr, strm_index));

	/* Check the source address of the packet.				*/
	op_pk_nfd_get (pkptr, "src_addr", &remote_mac_address);

	/* Store the MAC address associated with the stream 	*/
	/* under a local variable for quicker access.			*/
	strm_mac_address = tr_hub_port_info [strm_index].remote_mac_addr;

	/* Check if the packet is coming from the source node.	*/
	if (strm_mac_address == remote_mac_address)
		{
		/* This is the first instance that the packet is	*/
		/* being inserted in the token ring.				*/
		update_statistics = OPC_TRUE;
		}
	else
		{
		/* Check if the packet came from another hub.		*/
		if (strm_mac_address == TRC_HUB_INVALID_MAC_ADDR)
			{
			/* The remote node is a hub. Check if the source address	*/
			/* in the packet is the address of one its connected port	*/
			/* nodes. Update statistics if the actual source of the		*/
			/* packet is a node from a different hub. Start out by		*/
			/* assuming that we need to update statistics for this node	*/
			update_statistics = OPC_TRUE;

			/* Loop through all the connected nodes to this hub to	*/
			/* see if the originator of this packet is one of them.	*/
			/* If so, then we do not need to update statistics.		*/
			for (i = 0; i < transceiver_count; i++)
				{
				/* Compare the source of the packet with the address of	*/
				/* the station connected to this port.					*/
				if (tr_hub_port_info [i].remote_mac_addr == remote_mac_address)
					{
					/* The incoming packet is from one of the sources	*/
					/* connected to this node. No need to collect any	*/
					/* statistics as they have already been computed.	*/
					update_statistics = OPC_FALSE;
					break;
					}
				}
			}
		
		/* Finally check whether this is the first TR data frame ever	*/
		/* received by this hub. If this is the case, then the MAC		*/
		/* addresses associated with the streams can be still			*/
		/* uninitialized.												*/
		else if ((remote_mac_address != -98) && (strm_mac_address == TRC_HUB_UNINIT_MAC_ADDR))
			{
			/* Set the associated MAC address for each used port, whose	*/
			/* MAC address is not set, yet.								*/
			for (i = 0; i < transceiver_count; i++)
				{
				if ((tr_hub_port_info [i].connected == OPC_TRUE) && (tr_hub_port_info [i].remote_mac_addr == TRC_HUB_UNINIT_MAC_ADDR))
					{
					tr_hub_port_info [i].remote_mac_addr = tr_hub_remote_mac_addr_obtain (tr_hub_port_info [i].remote_mod_objid);
					}
				}
			
			/* Turn on the statistic flag if the packet is coming from	*/
			/* the source node.											*/
			if (tr_hub_port_info [strm_index].remote_mac_addr == remote_mac_address)
				update_statistics = OPC_TRUE;
			}
		}

	if (update_statistics == OPC_TRUE)
		{		
		/* Extract the size of the packet.	*/
		pk_size = (double) op_pk_total_size_get (pkptr);

		/* Given this packet size, determine the time at which the	*/
		/* shared medium will be free.								*/
		transmission_end_time = op_sim_time () + pk_size/tr_hub_data_rate;
		
		/* Update statistics. Write the final value when the packet   */
		/* will actually complete transmission in this shared medium. */
		op_stat_write (tr_ring_thru_bps_lshandle, (double) pk_size);
		op_stat_write_t (tr_ring_thru_bps_lshandle, 0.0, transmission_end_time);
		op_stat_write (tr_ring_thru_pps_lshandle, (double) 1.0);
		op_stat_write_t (tr_ring_thru_pps_lshandle, 0.0, transmission_end_time);
		op_stat_write (tr_ring_util_lshandle, (double) (pk_size / tr_hub_data_rate));
		op_stat_write_t (tr_ring_util_lshandle, 0.0, transmission_end_time);
		}

	FOUT;
	}

static void
tr_hub_port_info_table_print ()
	{
	int			i;
	char		msg [256];

	/*	Prints port information table for this hub.	*/
	FIN (tr_hub_port_info_table_print ());

	for (i = 0; i < transceiver_count; i++)
		{
		if (i == 0)
			{
			printf ("Connected      Remote Mod Objid        Remote Rx Strm Id       Tx Strm Id      Rx Strm Id      Remote Mac Addr\n");
			printf ("=========      ================        =================       ==========      ==========      ===============\n\n");
			}
		
	  	sprintf (msg, "   %3d               %3d                     %3d                 %3d             %3d                "OPC_INT64_FMT"\n", 
					tr_hub_port_info [i].connected,
					tr_hub_port_info [i].remote_mod_objid, tr_hub_port_info [i].remote_rx_strm_index,
					tr_hub_port_info [i].tx_strm_index, tr_hub_port_info [i].rx_strm_index,
					tr_hub_port_info [i].remote_mac_addr);

		printf ("%s", msg);
		}

	FOUT;
	}


/* End of Function Block */

/* Undefine optional tracing in FIN/FOUT/FRET */
/* The FSM has its own tracing code and the other */
/* functions should not have any tracing.		  */
#undef FIN_TRACING
#define FIN_TRACING

#undef FOUTRET_TRACING
#define FOUTRET_TRACING

#if defined (__cplusplus)
extern "C" {
#endif
	void tr_hub_proc (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Obtype _op_tr_hub_proc_init (int * init_block_ptr);
	void _op_tr_hub_proc_diag (OP_SIM_CONTEXT_ARG_OPT);
	void _op_tr_hub_proc_terminate (OP_SIM_CONTEXT_ARG_OPT);
	VosT_Address _op_tr_hub_proc_alloc (VosT_Obtype, int);
	void _op_tr_hub_proc_svar (void *, const char *, void **);


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif




/* Process model interrupt handling procedure */


void
tr_hub_proc (OP_SIM_CONTEXT_ARG_OPT)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	FIN_MT (tr_hub_proc ());

		{
		/* Temporary Variables */
		Objid					my_id, node_objid;
		double					link_rate;
		Packet*					pkptr;
		int						i;
		Objid					tx_objid, rx_objid, link_objid;
		Objid					tx_strm_objid, rx_strm_objid;
		int						tx_strm_index, rx_strm_index;
		Objid					client_node_objid;
		List*					pr_discovery_list;
		/* End of Temporary Variables */


		FSM_ENTER_NO_VARS ("tr_hub_proc")

		FSM_BLOCK_SWITCH
			{
			/*---------------------------------------------------------*/
			/** state (init) enter executives **/
			FSM_STATE_ENTER_UNFORCED_NOLABEL (0, "init", "tr_hub_proc [init enter execs]")
				FSM_PROFILE_SECTION_IN ("tr_hub_proc [init enter execs]", state0_enter_exec)
				{
				/* Determine if the model is to make use of the transmission	*/
				/* efficiency mechanism. If yes, frames will be delivered to the	*/
				/* destination MAC directly without going through the links.	*/
				tr_sim_eff_mode = tr_sim_eff_mode_determine ();
				
				/* Register statistics collected at this node.	*/
				tr_hub_stats_register ();
				
				/* Initialize log handles to enable simulation notification log	*/
				tr_notif_log_handles_init ();
				
				/* Determine if background traffic is in play in this simulation. We will provide	*/
				/* notification to the user that s/he should not expect background traffic to change*/
				/* the utilization, thoughput, and delays of the token ring layers of the network. 	*/
				if (oms_basetraf_set_bgutil_for_demands() == OPC_COMPCODE_SUCCESS)
					{
					/* Obtain access to the simulation log prior to reporting on the 		*/
					/* interaction (or lack thereof) between token ring and bkg traffic.	*/
					/* (Note: these functions are already safe against redundant calls, so 	*/
					/* no need to implement a check for that here. 							*/
					tr_notif_tim_exists_write ();
					}
				
				/* schedule a self-interrupt to initializate the port information. The	*/
				/* initialization needs to wait until then as the MAC addresses may not	*/
				/* be configured at the current simulation time (which is BEGSIM.)		*/	
				op_intrpt_schedule_self (op_sim_time (), 0);
				
				}
				FSM_PROFILE_SECTION_OUT (state0_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (1,"tr_hub_proc")


			/** state (init) exit executives **/
			FSM_STATE_EXIT_UNFORCED (0, "init", "tr_hub_proc [init exit execs]")
				FSM_PROFILE_SECTION_IN ("tr_hub_proc [init exit execs]", state0_exit_exec)
				{
				/* Determine whether or not a module is attached to the transmitter */
				my_id = op_id_self ();
				node_objid = op_topo_parent (my_id);
				
				/* Count the number of connected transceivers.	*/
				transceiver_count = op_topo_assoc_count (my_id, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_PTTX);
				
				/* Allocate memory to hold information about all the connected nodes.	*/
				tr_hub_port_info = (Tr_Hub_Port_Info *) op_prg_mem_alloc (transceiver_count * sizeof (Tr_Hub_Port_Info));
				
				/* Initialize the link rate to a negative value. */
				/* This is done to ensure that the first positive*/
				/* link rate is used to set the data rates of all*/
				/* other links attached.                         */
				tr_hub_data_rate = -1.0;
				
				/* Determine all connections to the hub.	*/
				for (i = 0; i < transceiver_count; i++)
					{
					/* Obtain the connected receiver module object ID.	*/
					rx_objid = op_topo_assoc (my_id, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_PTRX, i);
				
					/* Obtain the connected receiver stream object ID.	*/
					rx_strm_objid = op_topo_connect (rx_objid, my_id, OPC_OBJTYPE_STRM, 0);
				
					/* Obtain the incoming stream index for the receiver stream object ID.	*/
					/* This will be used to index into the connection list.					*/
					op_ima_obj_attr_get (rx_strm_objid, "dest stream", &rx_strm_index);
				
					/* Check to see if a duplex link is connected to the receiver object.	*/
					/* Hubs only support duplex link connections.							*/
					if (op_topo_assoc_count (rx_objid, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_LKDUP) > 0)
						{
						/* A duplex link is connected.  Obtain the link object ID.	*/
						link_objid = op_topo_assoc (rx_objid, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_LKDUP, 0);
				
						/* Obtain the data rate at which this link operates.	*/
						op_ima_obj_attr_get (link_objid, "data rate", &link_rate);
				
						/* Ensure that all the connected links to the hub are of the same	*/
						/* spped. If not, change the speed of the link on-the-fly.			*/
						if (tr_hub_data_rate < 0.0)
							{
							/* Set the operational speed as this link's speed.	*/
							tr_hub_data_rate = link_rate;
							}
						else
							{
							if (link_rate != tr_hub_data_rate)
								{
								/* Set the operational speed of this link.	*/
								op_ima_obj_attr_set (link_objid, "data rate", tr_hub_data_rate);
				
								/* Generate a log message.	*/
								tr_hub_link_drate_change_write (link_objid, link_rate, tr_hub_data_rate);
								}
							}
				
						/* Determine the local transmitter object ID that is connected to the	*/
						/* duplex link.  There are two possibilities - choose the local one.	*/ 
						tx_objid = op_topo_assoc (link_objid, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_PTTX, 0);
						if (op_topo_parent (tx_objid) != node_objid)
							tx_objid = op_topo_assoc (link_objid, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_PTTX, 1);
				
						/* Obtain the connected transmitter stream object ID.	*/
						tx_strm_objid = op_topo_connect (my_id, tx_objid, OPC_OBJTYPE_STRM, 0);
				
						/* Obtain the outgoing stream index for the transmitter stream object ID.   */
						op_ima_obj_attr_get (tx_strm_objid, "src stream", &tx_strm_index);
				
						/* Use the receiver stream index to index into the connection	*/
						/* list and insert the connection information.					*/
						tr_hub_port_info [rx_strm_index].connected = OPC_TRUE;
						oms_tan_destination_info_obtain (my_id, tx_strm_index,
														&(tr_hub_port_info [rx_strm_index].remote_mod_objid),
														&(tr_hub_port_info [rx_strm_index].remote_rx_strm_index));
						tr_hub_port_info [rx_strm_index].tx_strm_index = tx_strm_index;
						tr_hub_port_info [rx_strm_index].rx_strm_index = rx_strm_index;
				
						/* Hub - LAN node connections are not allowed. Make sure that	*/
						/* the client is not a LAN node. First obtain its node id.		*/
						client_node_objid = op_topo_parent (tr_hub_port_info [rx_strm_index].remote_mod_objid);
				
						/* Perform process discovery for the client node to check 		*/
						/* whether it is a LAN node.									*/
						pr_discovery_list = op_prg_list_create ();
						oms_pr_process_discover (OPC_OBJID_INVALID, pr_discovery_list, 
												 "node objid", OMSC_PR_OBJID, client_node_objid,
												 "node_type", OMSC_PR_STRING, "lan_mac",
												 OPC_NIL);
				
						if (op_prg_list_size (pr_discovery_list) > 0)
							{
							/* The hub's client is a LAN node. Log a simulation			*/
							/* notification and terminate the simulation.				*/
							tr_notif_hub_llm_log_write (client_node_objid);
							}
						else
							{
							/* Client is not a LAN node. Destroy the temporary list.	*/
							op_prg_mem_free (pr_discovery_list);
							}
				
						/* Obtain the MAC address of the node connected to this port.	*/
						/* This will be used while computing statistics.				*/
						tr_hub_port_info [rx_strm_index].remote_mac_addr = 
							tr_hub_remote_mac_addr_obtain (tr_hub_port_info [rx_strm_index].remote_mod_objid);
						}
					else
						{
						/* No dulpex link was connected. Mark this port as being disabled.  */
						tr_hub_port_info [rx_strm_index].connected = OPC_FALSE;
						}
					}
				
				}
				FSM_PROFILE_SECTION_OUT (state0_exit_exec)


			/** state (init) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "init", "wait", "tr_0", "tr_hub_proc [init -> wait : default / ]")
				/*---------------------------------------------------------*/



			/** state (wait) enter executives **/
			FSM_STATE_ENTER_UNFORCED (1, "wait", state1_enter_exec, "tr_hub_proc [wait enter execs]")
				FSM_PROFILE_SECTION_IN ("tr_hub_proc [wait enter execs]", state1_enter_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state1_enter_exec)

			/** blocking after enter executives of unforced state. **/
			FSM_EXIT (3,"tr_hub_proc")


			/** state (wait) exit executives **/
			FSM_STATE_EXIT_UNFORCED (1, "wait", "tr_hub_proc [wait exit execs]")
				FSM_PROFILE_SECTION_IN ("tr_hub_proc [wait exit execs]", state1_exit_exec)
				{
				
				}
				FSM_PROFILE_SECTION_OUT (state1_exit_exec)


			/** state (wait) transition processing **/
			FSM_TRANSIT_ONLY ((PK_ARRIVAL), 2, state2_enter_exec, ;, wait, "PK_ARRIVAL", "", "wait", "arrv", "tr_2", "tr_hub_proc [wait -> arrv : PK_ARRIVAL / ]")
				/*---------------------------------------------------------*/



			/** state (arrv) enter executives **/
			FSM_STATE_ENTER_FORCED (2, "arrv", state2_enter_exec, "tr_hub_proc [arrv enter execs]")
				FSM_PROFILE_SECTION_IN ("tr_hub_proc [arrv enter execs]", state2_enter_exec)
				{
				/* Obtain the incoming stream.	*/
				rx_strm_index = op_intrpt_strm ();
				
				/* Obtain the packet off the incoming stream.	*/
				pkptr = op_pk_get (rx_strm_index);
				
				/* Record statistcs.	*/
				tr_hub_update_stats (pkptr, rx_strm_index);
				
				/* To provide the functionality of a ring, the packet will be sent around the ring  */
				/* to the next node connected to the ring.  The next node in the ring has been      */
				/* determined in the initialization state.  The ordering was left up to how OPNET   */
				/* orders associated objects.                                                       */
				while (OPC_TRUE)
					{
					/* Increment the stream index.	*/
					rx_strm_index++;
				
					/* Check to make sure the index is still within range.	*/
					if (rx_strm_index == transceiver_count)
						{
						/* Reset the stream index to 0 (i.e., wrap-around).	*/
						rx_strm_index = 0;
						}
				
					/* Now, send the packet to the next node in the ring.	*/
					if (tr_hub_port_info [rx_strm_index].connected == OPC_TRUE)
						{
						/* There is a remote node connected to this node through this stream index. */
						/* Check whether the transmission efficiency is enabled (pk_deliver or send	*/
						/* the packet accordingly.)													*/
						if (tr_sim_eff_mode == TrC_Trans_Efficiency)
							{
							/* Deliver the packet to the destination.	*/
							op_pk_deliver (pkptr, tr_hub_port_info [rx_strm_index].remote_mod_objid,
												  tr_hub_port_info [rx_strm_index].remote_rx_strm_index);
							}
						else
							{
							/* Send the packet to the destination.	*/
							op_pk_send (pkptr, tr_hub_port_info [rx_strm_index].tx_strm_index);
							}
				
						break;
						}
					}
				
				}
				FSM_PROFILE_SECTION_OUT (state2_enter_exec)

			/** state (arrv) exit executives **/
			FSM_STATE_EXIT_FORCED (2, "arrv", "tr_hub_proc [arrv exit execs]")


			/** state (arrv) transition processing **/
			FSM_TRANSIT_FORCE (1, state1_enter_exec, ;, "default", "", "arrv", "wait", "tr_3", "tr_hub_proc [arrv -> wait : default / ]")
				/*---------------------------------------------------------*/



			}


		FSM_EXIT (0,"tr_hub_proc")
		}
	}




void
_op_tr_hub_proc_diag (OP_SIM_CONTEXT_ARG_OPT)
	{
#if defined (OPD_ALLOW_ODB)
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = __LINE__+1;
#endif

	FIN_MT (_op_tr_hub_proc_diag ())

	if (1)
		{

		/* Diagnostic Block */

		BINIT
		{
		tr_hub_port_info_table_print ();
		}

		/* End of Diagnostic Block */

		}

	FOUT
#endif /* OPD_ALLOW_ODB */
	}




void
_op_tr_hub_proc_terminate (OP_SIM_CONTEXT_ARG_OPT)
	{

	FIN_MT (_op_tr_hub_proc_terminate ())


	/* No Termination Block */

	Vos_Poolmem_Dealloc (op_sv_ptr);

	FOUT
	}


/* Undefine shortcuts to state variables to avoid */
/* syntax error in direct access to fields of */
/* local variable prs_ptr in _op_tr_hub_proc_svar function. */
#undef transceiver_count
#undef tr_hub_port_info
#undef tr_ring_util_lshandle
#undef tr_ring_thru_bps_lshandle
#undef tr_ring_thru_pps_lshandle
#undef tr_sim_eff_mode
#undef tr_hub_data_rate

#undef FIN_PREAMBLE_DEC
#undef FIN_PREAMBLE_CODE

#define FIN_PREAMBLE_DEC
#define FIN_PREAMBLE_CODE

VosT_Obtype
_op_tr_hub_proc_init (int * init_block_ptr)
	{
	VosT_Obtype obtype = OPC_NIL;
	FIN_MT (_op_tr_hub_proc_init (init_block_ptr))

	obtype = Vos_Define_Object_Prstate ("proc state vars (tr_hub_proc)",
		sizeof (tr_hub_proc_state));
	*init_block_ptr = 0;

	FRET (obtype)
	}

VosT_Address
_op_tr_hub_proc_alloc (VosT_Obtype obtype, int init_block)
	{
#if !defined (VOSD_NO_FIN)
	int _op_block_origin = 0;
#endif
	tr_hub_proc_state * ptr;
	FIN_MT (_op_tr_hub_proc_alloc (obtype))

	ptr = (tr_hub_proc_state *)Vos_Alloc_Object (obtype);
	if (ptr != OPC_NIL)
		{
		ptr->_op_current_block = init_block;
#if defined (OPD_ALLOW_ODB)
		ptr->_op_current_state = "tr_hub_proc [init enter execs]";
#endif
		}
	FRET ((VosT_Address)ptr)
	}



void
_op_tr_hub_proc_svar (void * gen_ptr, const char * var_name, void ** var_p_ptr)
	{
	tr_hub_proc_state		*prs_ptr;

	FIN_MT (_op_tr_hub_proc_svar (gen_ptr, var_name, var_p_ptr))

	if (var_name == OPC_NIL)
		{
		*var_p_ptr = (void *)OPC_NIL;
		FOUT
		}
	prs_ptr = (tr_hub_proc_state *)gen_ptr;

	if (strcmp ("transceiver_count" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->transceiver_count);
		FOUT
		}
	if (strcmp ("tr_hub_port_info" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->tr_hub_port_info);
		FOUT
		}
	if (strcmp ("tr_ring_util_lshandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->tr_ring_util_lshandle);
		FOUT
		}
	if (strcmp ("tr_ring_thru_bps_lshandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->tr_ring_thru_bps_lshandle);
		FOUT
		}
	if (strcmp ("tr_ring_thru_pps_lshandle" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->tr_ring_thru_pps_lshandle);
		FOUT
		}
	if (strcmp ("tr_sim_eff_mode" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->tr_sim_eff_mode);
		FOUT
		}
	if (strcmp ("tr_hub_data_rate" , var_name) == 0)
		{
		*var_p_ptr = (void *) (&prs_ptr->tr_hub_data_rate);
		FOUT
		}
	*var_p_ptr = (void *)OPC_NIL;

	FOUT
	}

