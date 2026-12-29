/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/umts/umts_support.ex.c (205075 bytes, 5417 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 * Taken in by the bulk import (sim/tools/opnet/bulk_import.py) for umts_layer1_mgr.
 */
/* umts_support.ex.c */
/* This file contains implementations for functions that are called	*/
/* by various process and pipeline stage models of UMTS model suite.*/

/****************************************/
/*      Copyright (c) 1987-2008         */
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

#include "umts_support.h"
#include "umts_defs.h"
#include "umts_gtp_support.h"
#include "umts_pathloss_file_support.h"
#include "oms_pr.h"
#include "oms_wireless_support.h"

/** Global variables and their initializations.		**/

/* Declare a global array for Node-B index to		*/
/* Node-B Objid mapping.							*/
Objid* 	global_node_b_objid_array = OPC_NIL;

/* Declare a global variable to store the total 	*/
/* number of UEs in the entire network.				*/
int		global_ue_count = 0;

/* Declare a global variable to store a pointer to	*/
/* gmm process registry.							*/
List*   discovered_gmm_proc_record_lptr = OPC_NIL;

/* Declare a global variable to store the total		*/
/* number of Node-B nodes in the entire network.	*/
int		global_node_b_count = 0;

/* Declare a global variable to store the total		*/
/* number of cells in the entire network.			*/
int		global_cell_count = 0;

/* Declare a global variable to store the mapping	*/
/* of Cell ID Indexes to Node B Indexes.			*/
int*	global_list_cellidindex_to_nodebindex = OPC_NIL;

/* Declare a global variable to store the mapping	*/
/* of Node B Indexes to Cell ID Indexes.			*/
int**	global_list_nodebindex_to_cellidindexes = OPC_NIL;

/* Array to store mapping of cell_id_indexes to RNC	*/
/* IDs of the RNCs that they are connected to.	Used*/
/* until inter-RNC handovers are supported.			*/
int*	global_list_cellid_index_to_rnc_id = OPC_NIL;

/* Flag to determine if memory is already allocated	*/
/* for list or not.	Used until inter-RNC handovers 	*/
/* are supported.									*/
Boolean	global_cellid_to_rncid_list_created = OPC_FALSE;

/* Declare a global variable that store the closest	*/
/* Node-B for each UE.								*/
UmtsT_List_Ues_Per_Node_B*	global_list_ues_per_node_b;

/* Define the global array for UE index to UE node	*/
/* object ID mapping and initialize it.				*/
Objid* 	global_ue_objid_array = OPC_NIL;

/* Do the same for UE index to UE IMSI mapping		*/
/* array.											*/
int*	global_ue_imsi_array = OPC_NIL;

/* Declare a global variable to store the total 	*/
/* number of RNCs in the entire network.			*/
int global_rnc_count = 0;
int global_rnc_index = -1;

/* Declare a global array for RNC index to NC Objid	*/
/* mapping.											*/
Objid* 	global_rnc_objid_array = OPC_NIL;

/* Declare a global variable that will hold the 	*/
/* HLR information.									*/	
extern PrgT_String_Hash_Table	*hlr_dbase_hash_table;

/* The following flag is used to determine if the global arrays have been initialized	*/
/* when the dummy packet method is used for initial cell selection.						*/
Boolean		Global_dummy_packet_initializations_done	= OPC_FALSE;
Boolean		Global_dummy_packet_setup_done	= OPC_FALSE;

/* Globals to maintain the CN IDs of the UEs and	*/
/* the Node Bs. These are used initially to make	*/
/* sure that UEs are only assigned to Node Bs		*/
/* in the same CN domain (same CN ID). They are 	*/
/* then destroyed.									*/
int**				global_cell_cnid_list;
int* 				global_cell_cnid_count_list;
int*				global_ue_cnid_list;

/* Mapping that matches a receiver module object ID	*/
/* to the cell ID index at the node_b_cell. It is 	*/
/* used in the pipeline stages to find the			*/
/* cell_id_index for a packet.						*/
PrgT_Mapping_Handle	global_cell_ctrl_tx_params;
PrgT_Mapping_Handle	global_cell_ctrl_rx_params;
PrgT_Mapping_Handle global_cell_idtxrx_mapping;
PrgT_Mapping_Handle global_rxobjid_cellidindex_mapping;

/* Pipeline and Interference related global spaces 	*/
Boolean Global_initializations_done;
Boolean Global_Tx_Info_Initializations_done;
Boolean Global_Pipeline_Initializations_done;
Boolean Global_Node_B_Signaling_Conf_done;
int 	Global_Sim_Eff_Mode; 

UmtsT_Global_Tx_Info* global_ue_tx_info;
UmtsT_Global_Tx_Info* global_node_b_tx_info;

UmtsT_Ue_Ra_Params*     global_ue_params;
UmtsT_Node_B_Ra_Params* global_node_b_params;

Global_Gain* global_uplink_gain;
Global_Gain* global_downlink_gain;

Global_Connection* global_uplink_connection;
Global_Connection* global_downlink_connection;

double**	global_initial_downlink_params;

/* Globals used to support UMTS Repeater.			*/

/*  Declare a global variable to store the total	*/
/*  number of repeaters in the entire network.		*/
int 					global_repeater_count = 0;

/*  Declare a global array to store globally-		*/
/*  relevant repeater information for all repeaters	*/
/*  in the entire network.  (Indexed by repeater.)	*/
UmtsT_Repeater_Info*	global_repeater_info = OPC_NIL;

/*  Declare a global array to store the one-to-many	*/
/*  mapping of Node-B cells to associated repeaters.*/
UmtsT_Associated_Repeaters*	global_repeaters_per_nodeb_cell = OPC_NIL;

/* 	Connection Information														*/
/*  Stores propagation delay and pathloss for each link in downlink and uplink	*/
Global_Connection* 		global_repeater_to_ue_connection 	= OPC_NIL;
Global_Connection*		global_ue_to_repeater_connection 	= OPC_NIL;
Global_Connection*		global_repeater_to_nodeb_connection = OPC_NIL;
Global_Connection*		global_nodeb_to_repeater_connection = OPC_NIL;

/*  Gain Information												*/
/*  Stores tagain and ragain for each link in downlink and uplink	*/
Global_Gain*				global_repeater_to_ue_gain 		= OPC_NIL;
Global_Gain*				global_ue_to_repeater_gain 		= OPC_NIL;
Global_Gain*				global_repeater_to_nodeb_gain 	= OPC_NIL;
Global_Gain*				global_nodeb_to_repeater_gain 	= OPC_NIL;


/* Globals used to support duplicate packets		*/
UmtsT_Duplicate_Packets_Log*	global_ue_duplicate_pks_logs	= OPC_NIL;
UmtsT_Duplicate_Packets_Log*	global_nodeb_duplicate_pks_logs	= OPC_NIL;

Boolean	Global_Duplicate_Packet_Initializations_done = OPC_FALSE;

/** RLC layer functions.											**/

List*
umts_rlc_sufi_lptr_copy_create (List* source_lptr, int size)
	{
	List* 			dest_lptr;
	int				i;
	UmtsT_Sufi*		src_sufi_ptr;	
	UmtsT_Sufi*		dest_sufi_ptr;	

	/** This function retrieves a list of SUFIs and creates an		**/
	/** identical copy of it. This function is used as the			**/
	/** copy-create function for the SUFI_list field of RLC			**/
	/** Status PDUs.												**/
	FIN (umts_rlc_sufi_lptr_copy_create (source_lptr, size));

	/* Create the copy.												*/
	dest_lptr = op_prg_list_create ();

	/* Copy every element in the input list.						*/
	for (i = 0; i < size; i++)
		{
		/* Create a copy of the SUFI and insert it into the new		*/
		/* list.													*/
		src_sufi_ptr  = (UmtsT_Sufi *) op_prg_list_access (source_lptr, i);
		dest_sufi_ptr = (UmtsT_Sufi *) op_prg_mem_alloc (sizeof (UmtsT_Sufi));
		dest_sufi_ptr->type  = src_sufi_ptr->type;
		dest_sufi_ptr->value = src_sufi_ptr->value;
		op_prg_list_insert (dest_lptr, dest_sufi_ptr, i);
		}

	/* Return the new list.											*/
	FRET (dest_lptr);
	}

void
umts_rlc_sufi_lptr_destroy (List* source_lptr)
	{
	int				i;
	UmtsT_Sufi*		sufi_ptr;	

	/** This function accepts a list of SUFIs as input and			**/
	/** destroys this list and its elements. This function is		**/
	/** used as the destroy function for the SUFI_list field of		**/
	/** RLC Status PDUs.											**/
	FIN (umts_rlc_sufi_lptr_destroy (source_lptr));

	/* Retrieve each SUFI in the list and destroy it.				*/
	for (i = op_prg_list_size (source_lptr); i > 0; i--)
		{
		sufi_ptr = (UmtsT_Sufi *) op_prg_list_remove (source_lptr, i - 1);
		op_prg_mem_free (sufi_ptr);
		}
	
	/* Finally destroy the list itself.								*/
	op_prg_mem_free (source_lptr);
	
	FOUT;
	}

void
umts_support_gtp_no_resources_error_log_write (Log_Handle log_handle)
	{
	
	/** This funciton will write a simulation log message that		**/
	/** informs the user that there are no more PDP contexts 		**/
	/** available at the current GSN node.							**/
	/** allowed when in transparent mode.                     	 	**/
	FIN (umts_support_gtp_no_resources_error_log_write (Log_Handle log_handle));

	op_prg_log_entry_write (log_handle,
		"SYMPTOM(S):                                           	\n"
		"  GGSN node has reached the maximum number of PDP		\n"
		"  contexts supported. 					              	\n"
		"                                                      	\n"
		"CAUSE(S):                                             	\n"
		"  The maximum PDP context number configured is not 	\n"
		"  enough for the number of create PDP requests received\n"
		"  at this GGSN node.									\n"
		"                                                      	\n"
		"SUGGESTION(S):                                        	\n"
		"  1. Increase the maximum PDP context supported by the	\n"
		"  GGSN node.                                          	\n"
		"                                                      	\n"
		"EFFECT(S):                                            	\n"
		"  Application sessions will not be established for the	\n"
		"  failed PDP contexts.									\n");
	FOUT;
	}

void
umts_support_gtp_wrong_core_config_log_write (Log_Handle log_handle, UmtsT_Gtp_Gsn_Node_Type gsn_node_type, int gsn_node_id)
	{
	char this_gsn_node_type [16];
	char other_gsn_node_type [16];	

	/** This funciton will write a simulation log message that		**/
	/** informs the user of a wrong core network configuration.		**/
	FIN (umts_support_gtp_wrong_core_config_log_write (Log_Handle log_handle, UmtsT_Gtp_Gsn_Node_Type gsn_node_type, int gsn_node_id));

	/* Copy the names of the type of GSN nodes.						*/
	strcpy (this_gsn_node_type, (gsn_node_type == UmtsC_Gtp_Sgsn)? "SGSN" : "GGSN");
	strcpy (other_gsn_node_type, (gsn_node_type == UmtsC_Gtp_Sgsn)? "GGSN" : "SGSN");

	op_prg_log_entry_write (log_handle,
		"SYMPTOM(S):                                           	\n"
		"  No corresponding GTP modules have been found. There	\n"
		"  is a wrong core network configuration.              	\n"
		"                                                      	\n"
		"CAUSE(S):                                             	\n"
		"  1. There is no %s node with a matching GSN ID (%d) 	\n"
		"  for this %s node.									\n"
		"  2. There is no %s node placed in the network.		\n"
		"  3. This can be a CN node (SGSN and GGSN together) 	\n"
		"  with SGSN Behavior set to enable.					\n"
		"                                                      	\n"
		"SUGGESTION(S):                                        	\n"
		"  1. Configure the GSN ID on all the nodes in the UMTS \n"
		"  core network.                                       	\n"
		"  2. Place a %s node in the core network.				\n"
		"  3. Make sure that CN nodes have the SGSN Behavior	\n"
		"  set to disable.										\n"
		"                                                      	\n"
		"EFFECT(S):                                            	\n"
		"  Simulation will stop.								\n",
		other_gsn_node_type, gsn_node_id, this_gsn_node_type, other_gsn_node_type,other_gsn_node_type);
	FOUT;
	}

void
umts_support_gtp_sgsn_to_many_ggsn_nodes_log_write (Log_Handle log_handle)
	{

	/** This funciton will write a simulation log message that		**/
	/** informs the user that there are two or more GGSN nodes		**/
	/** connected to the same SGSN.									**/
	FIN (umts_support_gtp_sgsn_to_many_ggsn_nodes_log_write (Log_Handle log_handle));

	op_prg_log_entry_write (log_handle,
		"SYMPTOM(S):                                           	\n"
		"  Two GGSN nodes connected to the same SGSN node is not\n"
		"  a supported configuration.			              	\n"
		"                                                      	\n"
		"CAUSE(S):                                             	\n"
		"  1. This SGSN node is connected to more than one GGSN	\n"
		"  nodes.	`											\n"
		"  2. Two or more GGSN nodes have the same GSN ID value.\n"
		"                                                      	\n"
		"SUGGESTION(S):                                        	\n"
		"  1. Connect this SGSN node to a single GGSN, and 		\n"
		"  configure the GSN ID attribute accordingly.        	\n"
		"  2. Make sure every GGSN uses a unique GSN ID value.	\n"
		"                                                      	\n"
		"EFFECT(S):                                            	\n"
		"  Simulation will stop.								\n");
	FOUT;
	}

void
umts_rlc_sdu_size_error_log_write (Log_Handle log_handle)
	{
	/** This funciton will write a simulation log message that		**/
	/** informs the user that the SDU size exceeds the maximum 		**/
	/** allowed when in transparent mode.                     	 	**/
	FIN (umts_rlc_sdu_size_error_log_write (log_handle));

	op_prg_log_entry_write (log_handle,
		"SYMPTOM(S):                                           	\n"
		"  RLC cannot handle the SDU received.              	\n"
		"                                                      	\n"
		"CAUSE(S):                                             	\n"
		"  The RLC is operating in transparent mode while the	\n"
		"  SDU received exceeds the maximum SDU size on	a		\n"
		"  transport channel. Note that when operating in 		\n"
		"  transparent mode, the maximum SDU size on a       	\n"
		"  transport channel equals transmission time interval 	\n"
		"  multiplied by information data rate on that         	\n"
		"  channel. Per standard, all the RLC PDUs carrying one	\n"
		"  SDU shall be sent in one TTI in transparent mode.	\n"
		"  Therefore higher layer packets greater than maximum	\n"
		"  SDU size are not acceptable in transparent mode.		\n"
		"                                                      	\n"
		"SUGGESTION(S):                                        	\n"
		"  1. Increase the maximum SDU size by increasing the  	\n"
		"  transmission time interval and/or the maximum bit   	\n"
		"  rate on the transport channel.                      	\n"
		"  2. Limit the size of the SDU arriving at the RLC 	\n"
		"  from the IP layer by adjusting the MTU of the		\n"
		"  interface properly. 									\n"
		"  3. If TCP is used configure the TCP Maximum Segment	\n"
		"  Size attribute to decrease the size of TCP segments.	\n"	
		"  4. Decrease the size of the packets that are			\n"
		"  generated by the application layer.					\n"
		"  5. Use another mode (unacknowledged or acknowledged)	\n"
		"  at RLC.												\n"	
		"                                                      	\n"
		"ACTION(S):                                            	\n"
		"  Reporting process model will terminate the			\n"
		"  simulation.											\n");
	
	FOUT;
	}

void
umts_rlc_unsuccessful_rach_log_write (Log_Handle log_handle)
	{
	static Boolean	unsuccesful_rach_log_flag = OPC_FALSE;

	/** This funciton will write a simulation log message that		**/
	/** informs the user that the RACH procedure was unsuccessful.	**/
	FIN (umts_rlc_unsuccessful_rach_log_write (log_handle));

	if (!unsuccesful_rach_log_flag)
		{
		/* Disable printing of this message for a second time.		*/
		unsuccesful_rach_log_flag = OPC_TRUE;
			
		op_prg_log_entry_write (log_handle,
			"SYMPTOM(S):\n"
			"  RLC/MAC received an unsuccessful RACH channel 		\n"
			"  indication. This is sent when RACH has reached the 	\n"
			"  maximum number of preamble cycles allowed, without 	\n"
			"  receiving an ACK Acquisition Indicator from Node B.	\n"
			"  This will cause unsuccessful attempts to transmit	\n"
			"  data from the UE to the network.						\n"
			"														\n"	
			"CAUSE(S):                                             	\n"
			"  1. RACH channel is experiencing congestion. Use of 	\n"
			"  RACH for sending data is intended for a very low 	\n"
			"  data rates.											\n"
			"  2. Access Service Class parameters are not set 		\n"
			"  properly. ASC parameters define the behavior of the 	\n"
			"  RACH ramp up contention procedure. ASC values like 	\n"
			"  Max number of preamble cycles, Max number of preamble\n"
			"  retransmissions, etc., may not let the preambles to 	\n"
			"  reach the Node B or to support high delays.			\n"		
			"  3. The UE is to far from the Node B.					\n"
			"                                                      	\n"
			"SUGGESTION(S):                                        	\n"
			"  1. Reduce the amount of data traffic being sent over	\n"
			"  RACH.												\n"
			"  2. Set appropriate values for the ASC parameters at 	\n"
			"  the RNC node.										\n"	
			"  3. Place the UE at an appropriate distance from 		\n"
			"  Node B.												\n"	
			"                                                      	\n"
			"ACTION(S):                                            	\n"
			"  RLC/MAC will invoke another RACH ramp up procedure.	\n"
			"  However packets at RLC/MAC buffers may be dropped due\n"
			"  to aging.											\n"
			"  This message will not be repeated at this UE.		\n");
		}
	FOUT;
	}

int
global_node_b_index (Objid node_b_id)	
	{
	int nb;
	
	/** This function finds the global Node-B index 				**/
	/** corresponding to the Node-B object id.						**/
	FIN (global_node_b_index (node_b_id));
	
	for (nb = 0; nb < global_node_b_count; nb++)
		if (global_node_b_objid_array [nb] == node_b_id)
			FRET (nb);
	
	FRET(-1);
	}

int
global_ue_index (Objid ue_id)	
	{
	int ue;
	
	/** This function finds the global UE node object id			**/
	/** corresponding to the UE node object id.						**/
	FIN (global_ue_index (ue_id));
	
	for (ue = 0; ue < global_ue_count; ue++)
		if (global_ue_objid_array[ue] == ue_id)
			FRET (ue);
	
	FRET(-1);
	}

int
global_repeater_index (Objid repeater_node_objid)	
	{
	int repeater_idx;

	/** This function finds the global repeater id					**/
	/** corresponding to the repeater node object id.				**/
	FIN (global_repeater_index (repeater_node_objid));

	for (repeater_idx = 0; repeater_idx < global_repeater_count; repeater_idx++)
		if (global_repeater_info[repeater_idx].repeater_node_objid == repeater_node_objid)
			FRET (repeater_idx);

	FRET(-1);
	}

UmtsT_Global_Tx_Info *
umts_global_tx_info_struct_init (int num_entries, int num_channels)
{
	UmtsT_Global_Tx_Info*	tx_info_ptr	= OPC_NIL;
	int						i, j, b;
	
	/** This function initializes an array of tx_info_structs. 		**/
	FIN (umts_global_tx_info_struct_init (num_entries, num_channels))

	tx_info_ptr = (UmtsT_Global_Tx_Info *) op_prg_mem_alloc (num_entries * sizeof (UmtsT_Global_Tx_Info));
	for(i = 0; i < num_entries; i++)
		{
		tx_info_ptr[i].chnl_status = (UmtsT_Tx_Chnl_Status *) op_prg_mem_alloc (num_channels * sizeof (UmtsT_Tx_Chnl_Status));
		tx_info_ptr[i].max_active_ch_index = -1;
		for(j = 0; j < num_channels; j++)
			{
			tx_info_ptr[i].chnl_status[j].currently_active			= 0;
			tx_info_ptr[i].chnl_status[j].current_bin				= 0;
			tx_info_ptr[i].chnl_status[j].current_ebno_target_dB 	= 0.0;
			tx_info_ptr[i].chnl_status[j].current_tx_power			= 0.0;
			tx_info_ptr[i].chnl_status[j].proc_gain					= 0.0;
			tx_info_ptr[i].chnl_status[j].tti_msec					= 0.0;			
			for(b = 0; b < UMTSC_TX_MAX_BINS; b++)
				{
				tx_info_ptr[i].chnl_status[j].start[b]    = 0.0;
				tx_info_ptr[i].chnl_status[j].tx_power[b] = 0.0;
				}
			}
		}

	FRET (tx_info_ptr)
}

void
umts_global_ue_tx_info_init (void)
	{	
	/** This function Initializes the global ue_tx_status 			**/
	/** tables.														**/
	FIN (umts_global_ue_tx_info_init ());
	
	global_ue_tx_info = umts_global_tx_info_struct_init (global_ue_count, UMTSC_MAX_NB_UL_PHYCHNLS);
	
	FOUT;
	}

void
umts_global_ue_params_init (void)
	{
	/** This function initializes the global ue paramameters 		**/
	/** space. It is called after the ue_tx_info_init function.		**/
	FIN (umts_global_ue_params_init ());
	
	global_ue_params = (UmtsT_Ue_Ra_Params *) op_prg_mem_alloc (global_ue_count * sizeof (UmtsT_Ue_Ra_Params));

	FOUT;
	}

void
umts_global_ue_params_setup (void)
	{
	int		ue;
	Objid	ue_node_id, ue_tx_id, ue_txchnl_id, txchn_cmpdid, ue_rx_id, ue_rxchnl_id, rxchn_cmpdid;
	double	tx_base_freq, tx_bandwidth;
	double	tx_base_freq_Hz, tx_bandwidth_Hz, tx_center_freq_Hz;
	double	rx_base_freq, rx_bandwidth;
	double	rx_base_freq_Hz, rx_bandwidth_Hz, rx_center_freq_Hz;
		

	/** This function sets up the global ue paramaters space		**/
	FIN (umts_global_ue_params_setup ());
	
	for (ue = 0; ue < global_ue_count; ue++)
		{
		ue_node_id = global_ue_objid_array [ue];

		ue_tx_id  = op_id_from_name (ue_node_id, OPC_OBJTYPE_RATX, "rt_0");
		op_ima_obj_attr_get (ue_tx_id, "channel", &txchn_cmpdid);
		
		ue_txchnl_id = op_topo_child (txchn_cmpdid, OPC_OBJTYPE_RATXCH, (UMTSC_NB_RACH_CHNLS + UMTSC_NB_CPCH_CHNLS));			
		op_ima_obj_attr_get (ue_txchnl_id, "bandwidth", &tx_bandwidth);
		op_ima_obj_attr_get (ue_txchnl_id, "min frequency", &tx_base_freq);

		ue_rx_id  = op_id_from_name (ue_node_id, OPC_OBJTYPE_RARX, "rr_0");
		op_ima_obj_attr_get (ue_rx_id, "channel", &rxchn_cmpdid);
		
		ue_rxchnl_id = op_topo_child (rxchn_cmpdid, OPC_OBJTYPE_RARXCH, UMTSC_NB_FACH_CHNLS);			
		op_ima_obj_attr_get (ue_rxchnl_id, "bandwidth", &rx_bandwidth);
		op_ima_obj_attr_get (ue_rxchnl_id, "min frequency", &rx_base_freq);

		tx_base_freq_Hz		= tx_base_freq * 1e6;
		tx_bandwidth_Hz		= tx_bandwidth * 1e3;
		tx_center_freq_Hz	= tx_base_freq_Hz + (tx_bandwidth_Hz / 2.0);

		rx_base_freq_Hz		= rx_base_freq * 1e6;
		rx_bandwidth_Hz		= rx_bandwidth * 1e3;
		rx_center_freq_Hz	= rx_base_freq_Hz + (rx_bandwidth_Hz / 2.0);
	
		global_ue_params[ue].tx_base_freq_Hz	 = tx_base_freq_Hz;
		global_ue_params[ue].tx_bandwidth_Hz	 = tx_bandwidth_Hz;
		global_ue_params[ue].tx_lambda			 = C / tx_center_freq_Hz;
		global_ue_params[ue].rx_base_freq_Hz	 = rx_base_freq_Hz;
		global_ue_params[ue].rx_bandwidth_Hz	 = rx_bandwidth_Hz;
		global_ue_params[ue].rx_lambda			 = C / rx_center_freq_Hz;
		
		global_ue_params[ue].rx_active_set_count = 1;
		}	

	FOUT;
	}

void
umts_global_ue_objid_info_param_setup (void)
	{
	/** This function calls the functions for initialization of		**/  
	/** global UE transmission info and parameter configuration.	**/
	FIN (umts_global_ue_objid_info_param_setup ());

	/* Set the size of the global transmission status structure		*/
	umts_global_ue_tx_info_init ();
	
	/* Set and fill the global parameters for all the UEs.			*/
	umts_global_ue_params_init ();
	umts_global_ue_params_setup ();
	
	FOUT;
	}

void
umts_global_node_b_params_init (void)
	{	
	/** This function initializes the global node_b paramaters		**/
	/** space.														**/
	FIN (umts_global_node_b_params_init ());
	
	global_node_b_params = (UmtsT_Node_B_Ra_Params *) op_prg_mem_alloc (global_cell_count * sizeof (UmtsT_Node_B_Ra_Params));

	FOUT;
	}

void
umts_global_node_b_params_setup (void)
	{
	int		cell, i;
	Objid	attr_id, cmpd_attr_id;
	Objid	cell_rx_id, cell_rxchnl_id, rxchn_cmpdid, cell_tx_id, cell_txchnl_id, txchn_cmpdid;	
	double	rx_base_freq, rx_bandwidth;
	double	rx_base_freq_Hz, rx_bandwidth_Hz, rx_center_freq_Hz;
	double	tx_base_freq, tx_bandwidth;
	double	tx_base_freq_Hz, tx_bandwidth_Hz, tx_center_freq_Hz;
	int		env_type = 0;	
	int		nb_floors = 0;

	double	sigma;
	Objid	cell_ant_id;
	Objid*	full_cellctrl_module_objid_list;
	Objid	cellctrl_module_objid;
	double	dbl_cell_id_index;
	List*	discovered_proc_record_lptr = OPC_NIL;
	OmsT_Pr_Handle				process_record_hdl;
	
	/** This function sets up the global Cell paramaters 			**/
	/** space.														**/
	FIN (umts_global_node_b_params_setup ());

	/* Discovered the process model who registered 			 		*/
	/* itself with "umts_protocol = node-b".						*/
	discovered_proc_record_lptr = op_prg_list_create ();
	oms_pr_process_discover (OPC_OBJID_INVALID, discovered_proc_record_lptr,
		"umts_protocol",	OMSC_PR_STRING,		"node_b",
		OPC_NIL);
	
	/* Allocate memory for the list that will store the module IDs	*/
	/* of the cell controllers.	This list is used later in the		*/
	/* function.													*/
	full_cellctrl_module_objid_list = (Objid *) op_prg_mem_alloc (global_cell_count * sizeof (Objid));

	for (i = 0; i < global_cell_count; i++)
		{
		/* Retrieve the process record.								*/
		process_record_hdl = (OmsT_Pr_Handle) op_prg_list_remove (discovered_proc_record_lptr, OPC_LISTPOS_HEAD);
		
		/* Obtain the advertised node-b objid and cell id index.	*/
		oms_pr_attr_get (process_record_hdl, "cell_id_index",	OMSC_PR_NUMBER,	&dbl_cell_id_index);
		oms_pr_attr_get (process_record_hdl, "module id",		OMSC_PR_OBJID,	&cellctrl_module_objid);
		
		/* Store node-b objid and cell id index temporarily.		*/
		full_cellctrl_module_objid_list [(int) dbl_cell_id_index] = cellctrl_module_objid;
		}

	/* Free the memory allocated by the temporary list.				*/
	op_prg_mem_free (discovered_proc_record_lptr);

	for (cell = 0; cell < global_cell_count; cell++)
		{
		/* Retrieve the module ID of this Cell Controller. We will	*/
		/* discover its connected transmitter and receiver and 		*/
		/* retrieve the parameters from them.						*/
		
		cellctrl_module_objid = full_cellctrl_module_objid_list [cell];

		/* Discover the receiver connected to this cell controller.	*/
		cell_rx_id  = op_topo_assoc (cellctrl_module_objid, OPC_TOPO_ASSOC_IN, OPC_OBJTYPE_RARX, 0);	
		
		/* Check to make sure that the returned Object ID is valid.	*/
		if (cell_rx_id == OPC_OBJID_INVALID)
			op_sim_end ("There is no radio receiver connected to this cell.", "", "", "");
		
		op_ima_obj_attr_get (cell_rx_id, "Pathloss Parameters", &attr_id);
		cmpd_attr_id = op_topo_child (attr_id, OPC_OBJTYPE_GENERIC, 0);
		op_ima_obj_attr_get (cmpd_attr_id, "Shadow Fading Standard Deviation", &sigma);		
		op_ima_obj_attr_get (cmpd_attr_id, "Pathloss Model", &env_type);
		if (env_type == UMTSC_INDOOR_OFFICE)
			{	
			op_ima_obj_attr_get (cmpd_attr_id, "Number of Floors", &nb_floors);
			if (nb_floors < 1)
				nb_floors = 1;
			}
		
		op_ima_obj_attr_get (cell_rx_id, "channel", &rxchn_cmpdid);
		cell_rxchnl_id = op_topo_child (rxchn_cmpdid, OPC_OBJTYPE_RARXCH, (UMTSC_NB_RACH_CHNLS + UMTSC_NB_CPCH_CHNLS));			
		op_ima_obj_attr_get (cell_rxchnl_id, "bandwidth", &rx_bandwidth);
		op_ima_obj_attr_get (cell_rxchnl_id, "min frequency", &rx_base_freq);
		
		/* Discover the transmitter connected to this cell controller.	*/
		cell_tx_id  = op_topo_assoc (cellctrl_module_objid, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_RATX, 0);	
		
		/* Check to make sure that the returned Object ID is valid.	*/
		if (cell_tx_id == OPC_OBJID_INVALID)
			op_sim_end ("There is no radio transmitter connected to this cell.", "", "", "");
		
		op_ima_obj_attr_get (cell_tx_id, "channel", &txchn_cmpdid);
		cell_txchnl_id = op_topo_child (txchn_cmpdid, OPC_OBJTYPE_RATXCH, (global_list_ues_per_node_b[cell].num_of_ues + UMTSC_NB_FACH_CHNLS));	
		op_ima_obj_attr_get (cell_txchnl_id, "bandwidth", &tx_bandwidth);
		op_ima_obj_attr_get (cell_txchnl_id, "min frequency", &tx_base_freq);
		
		rx_base_freq_Hz		= rx_base_freq * 1e6;
		rx_bandwidth_Hz		= rx_bandwidth * 1e3;
		rx_center_freq_Hz	= rx_base_freq_Hz + (rx_bandwidth_Hz / 2.0);
	
		tx_base_freq_Hz		= tx_base_freq * 1e6;
		tx_bandwidth_Hz		= tx_bandwidth * 1e3;
		tx_center_freq_Hz	= tx_base_freq_Hz + (tx_bandwidth_Hz / 2.0);

		global_node_b_params[cell].tx_base_freq_Hz 	= tx_base_freq_Hz;
		global_node_b_params[cell].tx_bandwidth_Hz 	= tx_bandwidth_Hz;
		global_node_b_params[cell].tx_lambda		= C / tx_center_freq_Hz;				
		global_node_b_params[cell].rx_base_freq_Hz 	= rx_base_freq_Hz;
		global_node_b_params[cell].rx_bandwidth_Hz 	= rx_bandwidth_Hz;
		global_node_b_params[cell].rx_lambda    	= C / rx_center_freq_Hz;
		global_node_b_params[cell].sigma     		= sigma;
		global_node_b_params[cell].env_type  		= env_type;
		global_node_b_params[cell].nb_floors 		= nb_floors;

		/* We'll set the actual value for CPICH and FACH			*/
		/* transmission power later in each Cell individually.		*/
		global_node_b_params[cell].cpich_tx_power   = 0.0; 		
		global_node_b_params[cell].fach_tx_power	= 0.0; 		
		
		/* Discover the Antenna module id associated with this cell.*/
		cell_ant_id  = op_topo_assoc (cell_tx_id, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_ANT, 0);	
		
		/* Check to make sure that the returned Object ID is valid.	*/
		if (cell_ant_id == OPC_OBJID_INVALID)
			op_sim_end ("There is no antenna module connected to this cell.", "", "", "");

		/* Obtain the antenna boresight and reference values.		*/
		op_ima_obj_attr_get (cell_ant_id, "pointing ref. theta", 	&(global_node_b_params[cell].boresight_theta));
		op_ima_obj_attr_get (cell_ant_id, "pointing ref. phi", 		&(global_node_b_params[cell].boresight_phi));
		op_radio_antenna_point_info_get (cell_ant_id, &(global_node_b_params[cell].pointing_ref_phi), &(global_node_b_params[cell].pointing_ref_theta));

		/* Get a reference to the antenna pattern of this cell.		*/
		global_node_b_params[cell].antenna_model_id  = (void *) op_tbl_pattern_get (cell_ant_id);
		}	

	/* Free memory.													*/
	op_prg_mem_free (full_cellctrl_module_objid_list);
	
	FOUT;
	}

void
umts_global_node_b_tx_info_init (void)
	{
	/** This function initializes the global node_b_tx_status 		**/
	/** tables.														**/
	FIN (umts_global_node_b_tx_info_init ());
	
	global_node_b_tx_info = umts_global_tx_info_struct_init (global_cell_count, UMTSC_MAX_NB_TRCHNLS);
	
	FOUT;
	}

void
umts_global_node_b_objid_info_param_setup (void)
	{
	/** This function calls all the functions required to 			**/
	/** initialize Node-B paramaters.								**/
	FIN (umts_global_node_b_objid_info_param_setup ());

	/* Set the size of the global transmission status structure		*/
	umts_global_node_b_tx_info_init ();
	
	/* Set and fill the global parameters for all the Node-Bs.		*/
	umts_global_node_b_params_init ();
	umts_global_node_b_params_setup ();
	
	FOUT;
	}

void
umts_global_tx_info_related_setup (void)
	{
	/** This function calls all functions required to 				**/
	/** initialize power control if ON and all objids and 			**/
	/** paramaters setup. Power control can be turned ON or OFF		**/
	/** using a global constant defined in umts_defs.h called		**/
	/** UMTSC_POWER_CONTROL_PRESENT.								**/
	FIN (umts_global_tx_info_related_setup ());

	if (Global_Tx_Info_Initializations_done == OPC_FALSE)
		{
		/* Access simulation attributes that decide the link-layer 	*/
		/* model that will be used: 								*/
		/* a. Constant BLER (=> no power control),					*/
		/* b. No power control,										*/
		/* c. Explicit BLER and power control modeling.				*/
		if (op_ima_sim_attr_exists ("UMTS Sim Efficiency Mode"))
			{
			if (op_ima_sim_attr_get (OPC_IMA_INTEGER, "UMTS Sim Efficiency Mode", &Global_Sim_Eff_Mode) == OPC_COMPCODE_FAILURE)
				op_sim_end ("Unable to obtain sim. attribute", "UMTS Sim Efficiency Mode", "", "");
			
			if (Global_Sim_Eff_Mode < 0 || Global_Sim_Eff_Mode > 1)
				op_sim_end ("Illegal value for sim. attribute", "UMTS Sim Efficiency Mode", "Legal values: 0 (None) and 1 (Constant BLER).", "");
			}

		umts_global_node_b_objid_info_param_setup ();
		umts_global_ue_objid_info_param_setup ();
		Global_Tx_Info_Initializations_done = OPC_TRUE;
		}
				
	FOUT;
	}

Global_Gain *
umts_support_gain_struct_init (int src_count, int dest_count)
	{
	Global_Gain *	gain_struct_ptr	= OPC_NIL;
	int				src;

	/** This function initializes a global gain struct, given		**/
	/** the number of source nodes and the number of dest nodex		**/
	/** to be put in the two-dimensional array.						**/
	FIN (umts_support_gain_struct_init (src_count, dest_count));
	
	gain_struct_ptr = (Global_Gain *) op_prg_mem_alloc (sizeof (Global_Gain));
	gain_struct_ptr->tagain = (double **) op_prg_mem_alloc (src_count * sizeof (double*));
	gain_struct_ptr->ragain = (double **) op_prg_mem_alloc (src_count * sizeof (double*));	
	for (src = 0; src < src_count; src++)
		{
		gain_struct_ptr->tagain[src] = (double *) op_prg_mem_alloc (dest_count * sizeof (double));
		gain_struct_ptr->ragain[src] = (double *) op_prg_mem_alloc (dest_count * sizeof (double));
		}
	
	FRET (gain_struct_ptr);
	}

void
umts_support_uplink_gain_init (void)
	{
	/** This function initialize the uplink gain global space.		**/
	FIN (umts_support_uplink_gain_init ());

	global_uplink_gain = umts_support_gain_struct_init (global_ue_count, global_cell_count);

	FOUT;
	}

void
umts_support_downlink_gain_init (void)
	{
	/** This function initialize the downlink gain global space 	**/
	FIN (umts_support_downlink_gain_init ());
	
	global_downlink_gain = umts_support_gain_struct_init (global_cell_count, global_ue_count);
	
	FOUT;
	}

void
umts_support_repeater_gain_init (void)
	{
	/** This function initializes the global repeater gain structs 	**/
	FIN (umts_support_repeater_gain_init ());

	global_repeater_to_ue_gain = umts_support_gain_struct_init (global_repeater_count, global_ue_count);
	global_ue_to_repeater_gain = umts_support_gain_struct_init (global_ue_count, global_repeater_count);

	global_repeater_to_nodeb_gain = umts_support_gain_struct_init (global_repeater_count, global_cell_count);
	global_nodeb_to_repeater_gain = umts_support_gain_struct_init (global_cell_count, global_repeater_count);

	FOUT;
	}

void
umts_support_ue_gain_setup (void)
	{
	int					ue, cell;

	Objid				ue_node_id;
	double				ue_x_pos, ue_y_pos, ue_z_pos;
	Objid				ue_ant_id;
	double				ue_pointing_ref_phi, ue_pointing_ref_theta, ue_bore_theta, ue_bore_phi;	
	void* 				ue_ant_pattern_model_id_ptr;	
	double				ue_latitude, ue_longitude, ue_altitude;
	
	Objid				node_b_node_id;
	double				node_b_x_pos, node_b_y_pos, node_b_z_pos;
	double				node_b_latitude, node_b_longitude, node_b_altitude;
	
	/** This function populates the UE related parts of the global	**/
	/** antenna gain tables (i.e. uplink tagain and downlink		**/
	/** ragain) for all UE - Node-B combinations in the network		**/
	/** based on the initial locations of the UEs.					**/
	FIN (umts_support_ue_gain_setup ());
	
	for (ue = 0; ue < global_ue_count; ue++)
		{
		ue_node_id = global_ue_objid_array [ue];
		op_ima_obj_pos_get (ue_node_id, &ue_latitude, &ue_longitude, &ue_altitude, &ue_x_pos, &ue_y_pos, &ue_z_pos);

		/* Obtain the antenna's related attributes that will be 	*/
		/* stored as part of the UE's global information.			*/		 
		ue_ant_id = op_id_from_name (ue_node_id, OPC_OBJTYPE_ANT, "a_0");
		ue_ant_pattern_model_id_ptr = (void *) op_tbl_pattern_get (ue_ant_id);
		op_ima_obj_attr_get (ue_ant_id, "pointing ref. phi", &ue_bore_phi);	
		op_ima_obj_attr_get (ue_ant_id, "pointing ref. theta", &ue_bore_theta);
		op_radio_antenna_point_info_get (ue_ant_id, &ue_pointing_ref_phi, &ue_pointing_ref_theta);

		/* Store the antenna information to be used later on.		*/
		global_ue_params[ue].antenna_model_id   = (void *) ue_ant_pattern_model_id_ptr;
		global_ue_params[ue].pointing_ref_phi   = ue_bore_phi;
		global_ue_params[ue].pointing_ref_theta = ue_bore_theta;
		
		for (cell = 0 ; cell < global_cell_count; cell++)
			{
			node_b_node_id = global_node_b_objid_array [cell];
			op_ima_obj_pos_get (node_b_node_id, &node_b_latitude, &node_b_longitude, &node_b_altitude, &node_b_x_pos, &node_b_y_pos, &node_b_z_pos);
						
			/* Compute the initial gain values at the current UE	*/
			/* from/to current Node-B.								*/
			umts_support_ue_gain_update (cell, node_b_latitude, node_b_longitude, node_b_altitude, ue, ue_latitude, ue_longitude, ue_altitude);
			}		
		}

	FOUT;	
	}

void
umts_support_node_b_gain_setup (void)
	{
	int					ue, cell;
	
	Objid				node_b_node_id;
	double				node_b_x_pos, node_b_y_pos, node_b_z_pos;
	double				node_b_latitude, node_b_longitude, node_b_altitude;
	
	Objid				ue_node_id;
	double				ue_x_pos, ue_y_pos, ue_z_pos;
	double				ue_latitude, ue_longitude, ue_altitude;
	
	/** This function populates the Node-B related parts of the		**/
	/** global antenna gain tables (i.e. downlink tagain and uplink	**/
	/** ragain) for all Node-B - UE combinations in the network		**/
	/** based on the initial locations of the UEs.					**/
	FIN (umts_global_downlink_tagain_setup ());
	
	for (cell = 0; cell < global_cell_count; cell++)
		{
		/* This function no longer needs to populate the			*/
		/* global_node_b_params array since this is done in the 	*/
		/* pipeline stage umts_dra_tagain.ps.c						*/
		node_b_node_id = global_node_b_objid_array [cell];
		op_ima_obj_pos_get (node_b_node_id, &node_b_latitude, &node_b_longitude, &node_b_altitude, &node_b_x_pos, &node_b_y_pos, &node_b_z_pos);

		for (ue = 0 ; ue < global_ue_count; ue++)
			{
			ue_node_id = global_ue_objid_array [ue];
			op_ima_obj_pos_get (ue_node_id, &ue_latitude, &ue_longitude, &ue_altitude, &ue_x_pos, &ue_y_pos, &ue_z_pos);
			
			/* Compute the initial gain values at the current		*/
			/* Node-B from/to current UE.							*/
			umts_support_node_b_gain_update (cell, node_b_x_pos, node_b_y_pos, node_b_z_pos, ue, ue_x_pos, ue_y_pos, ue_z_pos);
			}		
		}

	FOUT;
	}

void
umts_support_repeater_gain_setup (void)
	{
	int					repeater, ue, cell;
	
	double				repeater_x_pos, repeater_y_pos, repeater_z_pos;
	double				repeater_latitude, repeater_longitude, repeater_altitude;

	double				ue_x_pos, ue_y_pos, ue_z_pos;
	double				ue_latitude, ue_longitude, ue_altitude;

	double				node_b_x_pos, node_b_y_pos, node_b_z_pos;
	double				node_b_latitude, node_b_longitude, node_b_altitude;
	
	/** This function populates the repeater global antenna gain tables	**/
	/** for all repeater-UE and repeater-Node-B combinations 			**/
	/** in the network based on the initial locations of the UEs.		**/
	FIN (umts_support_repeater_gain_setup ());

	for (repeater = 0; repeater < global_repeater_count; repeater++)
		{
		/* Get the repeater position.									*/
		op_ima_obj_pos_get (global_repeater_info[repeater].repeater_node_objid,
							&repeater_latitude, &repeater_longitude, &repeater_altitude,
							&repeater_x_pos, &repeater_y_pos, &repeater_z_pos);

		/* For each UE, update the gain between it and the repeater.	*/
		for (ue = 0; ue < global_ue_count; ue++)
			{
			op_ima_obj_pos_get (global_ue_objid_array [ue], 
							&ue_latitude, &ue_longitude, &ue_altitude, 
							&ue_x_pos, &ue_y_pos, &ue_z_pos);

			umts_support_repeater_ue_gain_update (
							repeater, repeater_x_pos, repeater_y_pos, repeater_z_pos,
							ue, ue_x_pos, ue_y_pos, ue_z_pos);
			}

		/* For each cell, update the gain between it's Node-B and the repeater.	*/
		for (cell = 0; cell < global_cell_count; cell++)
			{
			op_ima_obj_pos_get (global_node_b_objid_array [cell], 
							&node_b_latitude, &node_b_longitude, &node_b_altitude, 
							&node_b_x_pos, &node_b_y_pos, &node_b_z_pos);

			umts_support_repeater_node_b_gain_update (
							repeater, repeater_x_pos, repeater_y_pos, repeater_z_pos,
							cell, node_b_x_pos, node_b_y_pos, node_b_z_pos);
			}
		}

	FOUT;
	}

void
umts_support_ue_gain_update (int cell_index, double nb_x, double nb_y, double nb_z, 
								 int ue_index, double ue_x, double ue_y, double ue_z)
	{
	double		point_phi, point_theta;
	double		bore_phi, bore_theta;
	double		lookup_theta, lookup_phi;
	double		ue_node_b_gain;

	/** This function computes the antenna gain at the		**/
	/** given Node-B from the given UE based on the antenna	**/
	/** pattern of the UE, and updates the global gain		**/
	/** tables with the computed uplink tagain and downlink	**/
	/** ragain values.										**/	
	FIN (umts_support_ue_gain_update ());
	
	/* If pathloss is from datafiles, gains are	included	*/
	/* with the pathloss values; so set to untiy here.		*/
	if (global_pathloss_mode == UmtsC_Pathloss_Datafile_Based)
		{
		/* Update the global tables with the gain: 1.0;		*/
		global_uplink_gain->tagain[ue_index][cell_index]   = 1.0;
		global_downlink_gain->ragain[cell_index][ue_index] = 1.0;
		
		FOUT;
		}

	/* Getting the antenna angles for reference.			*/
	point_theta		= global_ue_params [ue_index].pointing_ref_theta;
	point_phi 		= global_ue_params [ue_index].pointing_ref_phi;
	bore_theta		= global_ue_params [ue_index].boresight_theta;
	bore_phi		= global_ue_params [ue_index].boresight_phi;
		
	/* Obtain gain of antenna gain at given coordinates. 	*/
	if (oms_wrls_support_lookup_phi_theta_get (ue_x, ue_y, ue_z, 
		nb_x, nb_y, nb_z, point_theta, point_phi, 
		bore_theta, bore_phi, &lookup_theta, &lookup_phi))
		{
		/* Obtain gain of antenna pattern at given angles.	*/
		ue_node_b_gain = op_tbl_pat_gain (global_ue_params [ue_index].antenna_model_id, lookup_phi, lookup_theta);			
		}
	else
		{
		/* No lookup is needed, there is zero gain.			*/
		ue_node_b_gain =  0;
		}
							
	/* Update the global tables with the new gain values.	*/
	global_uplink_gain->tagain[ue_index][cell_index]   = ue_node_b_gain;
	global_downlink_gain->ragain[cell_index][ue_index] = ue_node_b_gain;  
	
	FOUT;	
	}

void
umts_support_node_b_gain_update (int cell_index, double nb_x, double nb_y, double nb_z, int ue_index, double ue_x, double ue_y, double ue_z)
	{
	double		node_b_ue_gain;
	double		point_theta, point_phi;
	double		bore_theta, bore_phi;
	double		lookup_theta, lookup_phi;
	
	/** This function computes the antenna gain at the		**/
	/** given UE from the given Node-B based on the antenna	**/
	/** pattern of the Node-B, and updates the global gain	**/
	/** tables with the computed downlink tagain and uplink	**/
	/** ragain values.										**/
	FIN (umts_support_node_b_gain_update ());
	
	/* If pathloss is coming from the datafiles, gains are	*/
	/* incorporated with the pathloss values.				*/
	if (global_pathloss_mode == UmtsC_Pathloss_Datafile_Based)
		{
		/* Update the global tables with the gain: 1.0;		*/
		global_downlink_gain->tagain[cell_index][ue_index] = 1.0;
		global_uplink_gain->ragain[ue_index][cell_index] = 1.0;
		
		FOUT;
		}

	/* Getting the antenna angles for reference.			*/
	point_theta		= global_node_b_params[cell_index].pointing_ref_theta;	
	point_phi	 	= global_node_b_params[cell_index].pointing_ref_phi;	
	bore_theta		= global_node_b_params[cell_index].boresight_theta;	
	bore_phi	 	= global_node_b_params[cell_index].boresight_phi;	

	/* Obtain gain of antenna at given coordinates. 	*/
	if (oms_wrls_support_lookup_phi_theta_get (nb_x, nb_y, nb_z, 
		ue_x, ue_y, ue_z, point_theta, point_phi, 
		bore_theta, bore_phi, &lookup_theta, &lookup_phi))
		{
		/* Obtain gain of antenna pattern at given angles. 		*/
		node_b_ue_gain = op_tbl_pat_gain (global_node_b_params[cell_index].antenna_model_id, lookup_phi, lookup_theta);			
		}
	else
		{
		/* No lookup is needed, there is zero gain.			*/
		node_b_ue_gain =  0;
		}		

	/* Update the global tables with the new gain values.	*/
	global_downlink_gain->tagain[cell_index][ue_index] 	= node_b_ue_gain;
	global_uplink_gain->ragain[ue_index][cell_index] 	= node_b_ue_gain;

	FOUT;
	}

void
umts_support_repeater_ue_gain_update (int repeater_index, double r_x, double r_y, double r_z,
									  int ue_index, double ue_x, double ue_y, double ue_z)
	{
	double		point_phi, point_theta;
	double		bore_phi, bore_theta;
	double		lookup_theta, lookup_phi;
	double		ue_repeater_gain, repeater_ue_gain;

	/** This function computes the antenna gain between		**/
	/** given repeater and given UE based on the antenna	**/
	/** pattern of the UE, and updates the global gain		**/
	/** tables appropriately.								**/	
	FIN (umts_support_repeater_ue_gain_update (repeater_index, r_x, r_y, r_z,
									  ue_index, ue_x, ue_y, ue_z));
	
	/* If pathloss is from datafiles, gains are	included	*/
	/* with the pathloss values; so set to unity here.		*/
	/* CURRENTLY: datafile method is not supported with repeaters.*/
	if (global_pathloss_mode == UmtsC_Pathloss_Datafile_Based)
		{
		/* Update the global tables with the gain: 1.0;		*/
		global_repeater_to_ue_gain->tagain[repeater_index][ue_index] = 1.0;
		global_repeater_to_ue_gain->ragain[repeater_index][ue_index] = 1.0;

		global_ue_to_repeater_gain->tagain[ue_index][repeater_index] = 1.0;
		global_ue_to_repeater_gain->ragain[ue_index][repeater_index] = 1.0;
		
		FOUT;
		}

	/* Get antenna gain information from UE antenna.		*/
	/*  Getting the antenna angles for reference.			*/
	point_theta		= global_ue_params [ue_index].pointing_ref_theta;
	point_phi 		= global_ue_params [ue_index].pointing_ref_phi;
	bore_theta		= global_ue_params [ue_index].boresight_theta;
	bore_phi		= global_ue_params [ue_index].boresight_phi;
		
	/*  Obtain gain of antenna gain at given coordinates. 	*/
	if (oms_wrls_support_lookup_phi_theta_get (ue_x, ue_y, ue_z, 
		r_x, r_y, r_z, point_theta, point_phi, 
		bore_theta, bore_phi, &lookup_theta, &lookup_phi))
		{
		/*  Obtain gain of antenna pattern at given angles.	*/
		ue_repeater_gain = op_tbl_pat_gain (global_ue_params [ue_index].antenna_model_id, lookup_phi, lookup_theta);
		}
	else
		{
		/*  No lookup is needed, there is zero gain.		*/
		ue_repeater_gain =  0;
		}
							
	/* Update the global tables with the new gain values.	*/
	global_ue_to_repeater_gain->tagain[ue_index][repeater_index] = ue_repeater_gain;
	global_repeater_to_ue_gain->ragain[repeater_index][ue_index] = ue_repeater_gain;

	
	/* Get antenna gain information from repeater antenna.	*/
	/*  Getting the antenna angles for reference.			*/
	point_theta		= global_repeater_info [repeater_index].pointing_ref_theta;
	point_phi 		= global_repeater_info [repeater_index].pointing_ref_phi;
	bore_theta		= global_repeater_info [repeater_index].boresight_theta;
	bore_phi		= global_repeater_info [repeater_index].boresight_phi;
		
	/*  Obtain gain of antenna gain at given coordinates. 	*/
	if (oms_wrls_support_lookup_phi_theta_get (r_x, r_y, r_z, 
		ue_x, ue_y, ue_z, point_theta, point_phi, 
		bore_theta, bore_phi, &lookup_theta, &lookup_phi))
		{
		/*  Obtain gain of antenna pattern at given angles.	*/
		repeater_ue_gain = op_tbl_pat_gain (global_repeater_info [repeater_index].antenna_model_id, lookup_phi, lookup_theta);
		}
	else
		{
		/*  No lookup is needed, there is zero gain.		*/
		repeater_ue_gain =  0;
		}
							
	/* Update the global tables with the new gain values.	*/
	global_repeater_to_ue_gain->tagain[repeater_index][ue_index] = repeater_ue_gain;
	global_ue_to_repeater_gain->ragain[ue_index][repeater_index] = repeater_ue_gain;
	
	FOUT;	
	}

void
umts_support_repeater_node_b_gain_update (int repeater_index, double r_x, double r_y, double r_z,
										  int cell_index, double nb_x, double nb_y, double nb_z)
	{
	double		point_theta, point_phi;
	double		bore_theta, bore_phi;
	double		lookup_theta, lookup_phi;
	double		node_b_repeater_gain, repeater_node_b_gain;
	
	/** This function computes the antenna gain between		**/
	/** given repeater and given Node-B based on the antenna**/
	/** pattern of the Node-B and the gain of the repeater, **/
	/** and updates the global gain tables appropriately.	**/	
	FIN (umts_support_repeater_node_b_gain_update (repeater_index, r_x, r_y, r_z,
										  cell_index, nb_x, nb_y, nb_z));
	
	/* If pathloss is from datafiles, gains are	included	*/
	/* with the pathloss values; so set to unity here.		*/
	/* CURRENTLY: datafile method is not supported with repeaters.*/
	if (global_pathloss_mode == UmtsC_Pathloss_Datafile_Based)
		{
		/* Update the global tables with the gain: 1.0;		*/
		global_repeater_to_nodeb_gain->tagain[repeater_index][cell_index] = 1.0;
		global_repeater_to_nodeb_gain->ragain[repeater_index][cell_index] = 1.0;
		
		FOUT;
		}

	/* Only calculate gain between repeater and donor cell.	*/
	if (global_repeater_info[repeater_index].donor_nodeb_cell_index != cell_index)
		{
		/* There is no gain between repeater and cell that	*/
		/* is not its donor cell.							*/
		global_repeater_to_nodeb_gain->tagain[repeater_index][cell_index] = 0.0;
		global_repeater_to_nodeb_gain->ragain[repeater_index][cell_index] = 0.0;
		
		FOUT;
		}
	
	/* Getting the antenna angles for reference.			*/
	point_theta		= global_node_b_params[cell_index].pointing_ref_theta;	
	point_phi	 	= global_node_b_params[cell_index].pointing_ref_phi;	
	bore_theta		= global_node_b_params[cell_index].boresight_theta;	
	bore_phi	 	= global_node_b_params[cell_index].boresight_phi;	

	/* Obtain gain of antenna at given coordinates. 	*/
	if (oms_wrls_support_lookup_phi_theta_get (nb_x, nb_y, nb_z, 
		r_x, r_y, r_z, point_theta, point_phi, 
		bore_theta, bore_phi, &lookup_theta, &lookup_phi))
		{
		/* Obtain gain of antenna pattern at given angles. 		*/
		node_b_repeater_gain = op_tbl_pat_gain (global_node_b_params[cell_index].antenna_model_id, lookup_phi, lookup_theta);
		}
	else
		{
		/* No lookup is needed, there is zero gain.			*/
		node_b_repeater_gain =  0;
		}		

	/* Gain at repeater is set as an attribute of the 		*/
	/* directional link to the donor Node-B cell.			*/
	repeater_node_b_gain = global_repeater_info[repeater_index].antenna_gain_with_donor;
	
	/* Update the global tables with the new gain values.	*/
	global_repeater_to_nodeb_gain->tagain[repeater_index][cell_index] = repeater_node_b_gain;
	global_repeater_to_nodeb_gain->ragain[repeater_index][cell_index] = node_b_repeater_gain;

	global_nodeb_to_repeater_gain->tagain[cell_index][repeater_index] = node_b_repeater_gain;
	global_nodeb_to_repeater_gain->ragain[cell_index][repeater_index] = repeater_node_b_gain;

	FOUT;
	}

Global_Connection*
umts_global_connection_struct_init (int src_count, int dest_count)
	{
	int					src;
	Global_Connection*	global_connection_ptr	= OPC_NIL;
	
	/** This function initializes a global connection struct, given	**/
	/** the number of source nodes and the number of dest nodex		**/
	/** to be put in the two-dimensional array.						**/
	FIN (umts_global_connection_struct_init (src_count, dest_count));
	
	global_connection_ptr = (Global_Connection *) op_prg_mem_alloc (sizeof (Global_Connection));
	global_connection_ptr->prop_dist    = (double **) op_prg_mem_alloc (src_count * sizeof (double*));
	global_connection_ptr->path_loss    = (double **) op_prg_mem_alloc (src_count * sizeof (double*));
	global_connection_ptr->shadow_fade  = (double **) op_prg_mem_alloc (src_count * sizeof (double*));
	global_connection_ptr->band_overlap = (double **) op_prg_mem_alloc (src_count * sizeof (double*));
	for (src = 0; src < src_count; src++)
		{
		global_connection_ptr->prop_dist[src]    = (double *) op_prg_mem_alloc (dest_count * sizeof (double));
		global_connection_ptr->path_loss[src]    = (double *) op_prg_mem_alloc (dest_count * sizeof (double));
		global_connection_ptr->shadow_fade[src]  = (double *) op_prg_mem_alloc (dest_count * sizeof (double));		
		global_connection_ptr->band_overlap[src] = (double *) op_prg_mem_alloc (dest_count * sizeof (double));		
		}
	global_connection_ptr->cell_power_status = (Stathandle *) op_prg_mem_alloc (global_cell_count * sizeof (Stathandle));	

	FRET (global_connection_ptr);
	}

void
umts_global_uplink_connection_init (void)
	{
	/** This function initializes the uplink connection space.		**/
	FIN (umts_global_uplink_connection_init ());
	
	/* If using pathloss from datafiles, then this initialization	*/
	/* should be already done -- from fn:							*/
	/* umts_global_uplink_downlink_pathloss_setup ()				*/
	
	if (global_uplink_connection != OPC_NIL)
		FOUT;

	global_uplink_connection = umts_global_connection_struct_init (global_ue_count, global_cell_count);

	FOUT;
	}

void
umts_global_uplink_connection_setup (void)
	{
	int	 ue, cell;
	
	Objid	ue_node_id;
	double	ue_x_pos, ue_y_pos, ue_z_pos, ue_altitude;
	
	Objid	node_b_node_id;
	double	node_b_x_pos, node_b_y_pos, node_b_z_pos, node_b_altitude;
	
	double	latitude, longitude;
	double	dist_x_sq, dist_y_sq, dist_z_sq, prop_distance;
	
	double 	tx_base_freq, tx_bandwidth;
	double 	rx_base_freq, rx_bandwidth;
	double	band_overlap, band_max, band_min;
	
	/** This function setup the uplink connection space				**/
	FIN (umts_global_uplink_connection_setup ());

	/* If pathloss is from the pathloss datafiles, then uplink and	*/
	/* downlink connection pathloss values have already been set --	*/
	/* in the function umts_global_uplink_downlink_connection_setup	*/
	/* -- so don't set up pathloss values here.						*/

	for (ue = 0; ue < global_ue_count; ue++)
		{
		ue_node_id = global_ue_objid_array [ue];
		op_ima_obj_pos_get (ue_node_id, &latitude, &longitude, &ue_altitude, &ue_x_pos, &ue_y_pos, &ue_z_pos);
		
		tx_base_freq		= global_ue_params[ue].tx_base_freq_Hz;
		tx_bandwidth		= global_ue_params[ue].tx_bandwidth_Hz;
		
		for (cell = 0; cell < global_cell_count; cell++)
			{
			node_b_node_id = global_node_b_objid_array [cell];
	
			op_ima_obj_pos_get (node_b_node_id, &latitude, &longitude, &node_b_altitude, &node_b_x_pos, &node_b_y_pos, &node_b_z_pos);			
			dist_x_sq = (ue_x_pos - node_b_x_pos) * (ue_x_pos - node_b_x_pos);
			dist_y_sq = (ue_y_pos - node_b_y_pos) * (ue_y_pos - node_b_y_pos);
			dist_z_sq = (ue_z_pos - node_b_z_pos) * (ue_z_pos - node_b_z_pos);
			prop_distance = sqrt (dist_x_sq + dist_y_sq + dist_z_sq);						
			global_uplink_connection->prop_dist[ue][cell] = prop_distance;
			
			/* Compute the path loss in uplink direction. This		*/
			/* function will update the global_uplink_connection	*/
			/* table with the new value.							*/
			if (global_pathloss_mode != UmtsC_Pathloss_Datafile_Based)
				{
				umts_support_pathloss_update (cell, ue, node_b_altitude, ue_altitude, 
					prop_distance, UmtsC_Uplink); 
				}

			/* Determine the shadowing value for this uplink		*/
			/* connection.											*/
			if (Global_Sim_Eff_Mode == UMTSC_SIMEFF_CONST_BLER ||
				global_pathloss_mode == UmtsC_Pathloss_Datafile_Based)
				global_uplink_connection->shadow_fade[ue][cell] = 0.0;
			else
				global_uplink_connection->shadow_fade[ue][cell] = global_node_b_params[cell].sigma * op_dist_uniform (1);

			/* Compute the band overlap for the link.				*/
			rx_base_freq		= global_node_b_params[cell].rx_base_freq_Hz;
			rx_bandwidth		= global_node_b_params[cell].rx_bandwidth_Hz;	
						
			if (rx_base_freq > tx_base_freq) 
				band_min = rx_base_freq;
			else
				band_min = tx_base_freq;
	
			if (rx_base_freq + rx_bandwidth > tx_base_freq + tx_bandwidth)
				band_max = tx_base_freq + tx_bandwidth;
			else
				band_max = rx_base_freq + rx_bandwidth;

			band_overlap = (band_max - band_min) / tx_bandwidth;
			global_uplink_connection->band_overlap[ue][cell] = band_overlap;
			}
		}
	
	FOUT;
	}

void
umts_global_downlink_connection_init (void)
	{
	/** This function initializes the downlink connection space.	**/
	FIN (umts_global_downlink_connection_init ());

	/* If using pathloss from datafiles, then this initialization	*/
	/* should be already done -- from fn:							*/
	/* umts_global_uplink_downlink_pathloss_setup ()				*/
	
	if (global_downlink_connection != OPC_NIL)
		FOUT;

	global_downlink_connection = umts_global_connection_struct_init (global_cell_count, global_ue_count);

	FOUT;
	}

void
umts_global_downlink_connection_setup (void)
	{
	int	 	ue, cell;
	
	Objid	ue_node_id;
	double	ue_x_pos, ue_y_pos, ue_z_pos, ue_altitude;
	
	Objid	node_b_node_id;
	double	node_b_x_pos, node_b_y_pos, node_b_z_pos, node_b_altitude;
	
	double	latitude, longitude;
	double	dist_x_sq, dist_y_sq, dist_z_sq, prop_distance;
	
	double 	tx_base_freq, tx_bandwidth;
	double 	rx_base_freq, rx_bandwidth;
	double	band_overlap, band_max, band_min;
	
	/** This function setup the downlink connection space.			**/
	FIN (umts_global_downlink_connection_setup ());

	/* If pathloss is from the pathloss datafiles, then uplink and	*/
	/* downlink connection pathloss values have already been set --	*/
	/* in the function umts_global_uplink_downlink_connection_setup	*/
	/* -- so don't set up pathloss values here.						*/

	for (cell = 0; cell < global_cell_count; cell++)
		{
		node_b_node_id = global_node_b_objid_array [cell];
		op_ima_obj_pos_get (node_b_node_id, &latitude, &longitude, &node_b_altitude, &node_b_x_pos, &node_b_y_pos, &node_b_z_pos);
		
		tx_base_freq		= global_node_b_params[cell].tx_base_freq_Hz;
		tx_bandwidth		= global_node_b_params[cell].tx_bandwidth_Hz;
		
		for (ue = 0; ue < global_ue_count; ue++)
			{
			ue_node_id = global_ue_objid_array [ue];
	
			op_ima_obj_pos_get (ue_node_id, &latitude, &longitude, &ue_altitude, &ue_x_pos, &ue_y_pos, &ue_z_pos);			
			dist_x_sq = (ue_x_pos - node_b_x_pos) * (ue_x_pos - node_b_x_pos);
			dist_y_sq = (ue_y_pos - node_b_y_pos) * (ue_y_pos - node_b_y_pos);
			dist_z_sq = (ue_z_pos - node_b_z_pos) * (ue_z_pos - node_b_z_pos);
			prop_distance = sqrt (dist_x_sq + dist_y_sq + dist_z_sq);						
			global_downlink_connection->prop_dist[cell][ue] = prop_distance;
						
			/* Compute the path loss in downlink direction. This	*/
			/* function will update the global_downlink_connection	*/
			/* table with the new value.							*/
			if (global_pathloss_mode != UmtsC_Pathloss_Datafile_Based)
				{
				umts_support_pathloss_update (cell, ue, node_b_altitude, ue_altitude, 
					prop_distance, UmtsC_Downlink); 
				}

			/* Determine the shadowing value for this downlink		*/
			/* connection.											*/
			if (Global_Sim_Eff_Mode == UMTSC_SIMEFF_CONST_BLER ||
				global_pathloss_mode == UmtsC_Pathloss_Datafile_Based)

				global_downlink_connection->shadow_fade[cell][ue] = 0.0;
			else
				global_downlink_connection->shadow_fade[cell][ue] = global_node_b_params[cell].sigma * op_dist_uniform (1);
			
			/* Compute the band overlap for the link.				*/
			rx_base_freq		= global_ue_params[ue].rx_base_freq_Hz;
			rx_bandwidth		= global_ue_params[ue].rx_bandwidth_Hz;	

			if (rx_base_freq > tx_base_freq) 
				band_min = rx_base_freq;
			else
				band_min = tx_base_freq;
	
			if (rx_base_freq + rx_bandwidth > tx_base_freq + tx_bandwidth)
				band_max = tx_base_freq + tx_bandwidth;
			else
				band_max = rx_base_freq + rx_bandwidth;

			band_overlap = (band_max - band_min) / tx_bandwidth;
			global_downlink_connection->band_overlap[cell][ue] = band_overlap;
			}
		}
	
	FOUT;
	}

void
umts_global_repeater_connection_init (void)
	{
	/** This function initializes the global repeater connection structs.	**/
	FIN (umts_global_repeater_connection_init ());
	
	global_repeater_to_ue_connection = umts_global_connection_struct_init (global_repeater_count, global_ue_count);
	global_ue_to_repeater_connection = umts_global_connection_struct_init (global_ue_count, global_repeater_count);

	global_repeater_to_nodeb_connection = umts_global_connection_struct_init (global_repeater_count, global_cell_count);
	global_nodeb_to_repeater_connection = umts_global_connection_struct_init (global_cell_count, global_repeater_count);

	FOUT
	}

void
umts_global_repeater_connection_setup (void)
	{
	int	 	repeater, donor_cell_index, ue;

	double	repeater_x_pos, repeater_y_pos, repeater_z_pos, repeater_altitude;
	double	ue_x_pos, ue_y_pos, ue_z_pos, ue_altitude;
	double	nb_x_pos, nb_y_pos, nb_z_pos, nb_altitude;	
	double	latitude, longitude;
	double	dist_x_sq, dist_y_sq, dist_z_sq, prop_distance;
		
	/** This function populates the repeater global connection tables	**/
	/** for all repeater-UE and repeater-Node-B combinations 			**/
	/** in the network based on the initial locations of the UEs.		**/
	FIN (umts_global_repeater_connection_setup ());

	for (repeater = 0; repeater < global_repeater_count; repeater++)
		{
		/* Get relevant repeater information from global tables.		*/
		donor_cell_index = global_repeater_info[repeater].donor_nodeb_cell_index;

		op_ima_obj_pos_get (global_repeater_info[repeater].repeater_node_objid, 
			&latitude, &longitude, &repeater_altitude,
			&repeater_x_pos, &repeater_y_pos, &repeater_z_pos);
		
		/* For each UE, update the connection information between it 	*/
		/* and the repeater.											*/
		for (ue = 0; ue < global_ue_count; ue++)
			{
			/* Set propagation distance.								*/
			op_ima_obj_pos_get (global_ue_objid_array [ue],
				&latitude, &longitude, &ue_altitude, 
				&ue_x_pos, &ue_y_pos, &ue_z_pos);			
			dist_x_sq = (ue_x_pos - repeater_x_pos) * (ue_x_pos - repeater_x_pos);
			dist_y_sq = (ue_y_pos - repeater_y_pos) * (ue_y_pos - repeater_y_pos);
			dist_z_sq = (ue_z_pos - repeater_z_pos) * (ue_z_pos - repeater_z_pos);
			prop_distance = sqrt (dist_x_sq + dist_y_sq + dist_z_sq);						

			global_repeater_to_ue_connection->prop_dist[repeater][ue] = prop_distance;
			global_ue_to_repeater_connection->prop_dist[ue][repeater] = prop_distance;
			
			/* Calculate and set path loss.								*/
			if (global_pathloss_mode != UmtsC_Pathloss_Datafile_Based)
				{
				umts_support_repeater_ue_pathloss_update (repeater, ue, repeater_altitude, ue_altitude, 
					prop_distance); 
				}
			
			/* Determine the shadowing value.							*/
			/*  If using constant BLER or datafile method, set to 0.	*/
			if (Global_Sim_Eff_Mode == UMTSC_SIMEFF_CONST_BLER ||
				global_pathloss_mode == UmtsC_Pathloss_Datafile_Based)
				{
				global_repeater_to_ue_connection->shadow_fade[repeater][ue] = 0.0;
				global_ue_to_repeater_connection->shadow_fade[ue][repeater] = 0.0;
				}
			/*  Otherwise, just use the repeater's shadowing value.		*/
			else
				{
				global_repeater_to_ue_connection->shadow_fade[repeater][ue] = 
					global_repeater_info[repeater].sigma * op_dist_uniform (1);
				global_ue_to_repeater_connection->shadow_fade[ue][repeater] =
					global_repeater_info[repeater].sigma * op_dist_uniform (1);
				}
			
			/* Compute the band overlap for the connection.						*/
			/* For repeaters, assume band overlap of 1 (i.e., complete overlap).*/
			global_repeater_to_ue_connection->band_overlap[repeater][ue] = 1.0;
			global_ue_to_repeater_connection->band_overlap[ue][repeater] = 1.0;
			}
		
		/* For cells, only update the connection information between 	*/
		/* the repeater and its DONOR Node-B cell.						*/
		/* Set propagation distance.								*/
		op_ima_obj_pos_get (global_node_b_objid_array [donor_cell_index],
			&latitude, &longitude, &nb_altitude, 
			&nb_x_pos, &nb_y_pos, &nb_z_pos);			
		dist_x_sq = (nb_x_pos - repeater_x_pos) * (nb_x_pos - repeater_x_pos);
		dist_y_sq = (nb_y_pos - repeater_y_pos) * (nb_y_pos - repeater_y_pos);
		dist_z_sq = (nb_z_pos - repeater_z_pos) * (nb_z_pos - repeater_z_pos);
		prop_distance = sqrt (dist_x_sq + dist_y_sq + dist_z_sq);						

		global_repeater_to_nodeb_connection->prop_dist[repeater][donor_cell_index] = prop_distance;
		global_nodeb_to_repeater_connection->prop_dist[donor_cell_index][repeater] = prop_distance;
			
		/* Calculate and set path loss.								*/
		if (global_pathloss_mode != UmtsC_Pathloss_Datafile_Based)
			{
			umts_support_repeater_node_b_pathloss_update (repeater, donor_cell_index, repeater_altitude, nb_altitude, 
				prop_distance); 
			}
			
		/* Determine the shadowing value.							*/
		/*  If using constant BLER or datafile method, set to 0.	*/
		if (Global_Sim_Eff_Mode == UMTSC_SIMEFF_CONST_BLER ||
			global_pathloss_mode == UmtsC_Pathloss_Datafile_Based)
			{
			global_repeater_to_nodeb_connection->shadow_fade[repeater][donor_cell_index] = 0.0;
			global_nodeb_to_repeater_connection->shadow_fade[donor_cell_index][repeater] = 0.0;
			}
		/*  Otherwise, just use the donor cell's shadowing value.	*/
		else
			{
			global_repeater_to_nodeb_connection->shadow_fade[repeater][donor_cell_index] =
				global_node_b_params[donor_cell_index].sigma * op_dist_uniform (1);
			global_nodeb_to_repeater_connection->shadow_fade[donor_cell_index][repeater] =
				global_node_b_params[donor_cell_index].sigma * op_dist_uniform (1);
			}
			
		/* Compute the band overlap for the connection.						*/
		/* For repeaters, assume band overlap of 1 (i.e., complete overlap).*/
		global_repeater_to_nodeb_connection->band_overlap[repeater][donor_cell_index] = 1.0;
		global_nodeb_to_repeater_connection->band_overlap[donor_cell_index][repeater] = 1.0;
		}
	
	FOUT
	}

double
umts_support_pathloss_calc (double alt1, double alt2, double distance, 
							double lambda, double tx_center_freq_Mhz, int env_type, int nb_floors)
	{
	double			path_loss = 1.0;
	double			path_loss_free_space;
	double			hbs, hsu, delta_hb;
	double			antenna_correction;
	
	FIN (umts_support_pathloss_calc (alt1, alt2, distance, lambda, tx_center_freq_Mhz, env_type, nb_floors));

	/* Get the heights of the two antennas (in meters) and pick		*/
	/* highest antenna.												*/
	if (alt1 >= alt2)
		{
		hbs = alt1;
		hsu = alt2;
		}
	else
		{
		hbs = alt2;
		hsu = alt1;
		}
	
	/* Compute the path-loss based on the environment type and the	*/
	/* distance between UE and Node-B.								*/
	if (distance > 0.0)
		{
		switch (env_type)
			{
			case UMTSC_VEHICULAR_OUTDOOR:
				{
				/* Compute the height difference between the base	*/
				/* station and the mean building rooftop height.	*/
				/* Assume 4-store building and 4 meters per floor.	*/
				delta_hb = hbs - (4 * 4); 
				if ((delta_hb < 0) || (delta_hb > 50))
					op_sim_end ("The vehicular environment pathloss model can only support", "the height difference between the base station", "and the mean building rooftop between 0 and 50 meters.", "Adjust the base station height or pick another pathloss model.");
				else
					{
					/* Compute path loss for vehicular model.		*/
					path_loss = (pow((double)(distance / 1000.0), 4 * (1 - (4 * pow(10.0,-3) * delta_hb))) * pow((double) tx_center_freq_Mhz, 2.1) * pow(10.0, 8)) / (pow((double) delta_hb, 1.8));
					}
				break;
				}
			case UMTSC_PEDESTRIAN_OUTDOOR:
				{
				/* Compute path loss for the pedestrian model.		*/
				path_loss = pow((distance / 1000.0), 4) * pow(tx_center_freq_Mhz, 3) * pow(10, 4.9);

				break;
				}
			case UMTSC_INDOOR_OFFICE:
				{
				/* Compute path loss for the indoor office model.	*/
				if (distance > 1000.0)
					op_sim_message ("WARNING: The distance between the UE and UTRAN seems large", "for using the indoor office environment pathloss model.");
				path_loss = pow(distance, 3) * pow(10, 3.7) * pow(10, (1.83 * pow(nb_floors, (((nb_floors + 2) / (nb_floors + 1)) - 0.46))));

				break;
				}
			case UMTSC_HATA_SMALL_TO_MEDIUM_CITY:
			case UMTSC_HATA_LARGE_CITY:
				{
				/* Before computing the path loss, make sure that	*/
				/* all parameters used are within the range			*/
				/* supported by the Hata model.						*/
				if ((hsu < 1.0) || (hsu > 10.0) || (hbs < 30.0) || (hbs > 200.0) || (tx_center_freq_Mhz < 1500.0) || (tx_center_freq_Mhz > 2000.0))
					op_sim_end ("The Hata pathloss model can only support frequency between 1500-2000 MHz,", "and antenna height between 1-10 m at receiver and 30-200 m at transmitter.", "", "");

				/* Compute the mobile antenna correction factor		*/
				/* based on the city type.							*/
				if (env_type == UMTSC_HATA_SMALL_TO_MEDIUM_CITY)
					antenna_correction = (1.1 * log10 (tx_center_freq_Mhz) - 0.7) * hsu - (1.56 * log10 (tx_center_freq_Mhz) - 0.8);
				else
					antenna_correction = 3.2 * pow ((double) (log10 (11.75 * hsu)), 2) - 4.97;

				/* Compute the path loss using Hata model.			*/
				path_loss = 46.3 + 33.9 * log10 (tx_center_freq_Mhz) - 13.82 * log10(hbs) - antenna_correction + (44.9 - 6.55 * log10 (hbs)) * log10 (distance / 1000.0);
				if (env_type == UMTSC_HATA_LARGE_CITY)
					path_loss = path_loss + 3;				
				path_loss = pow (10.0, path_loss / 10.0);
				
				break;
				}
			default:	
				{
				/* If unknown environment type, then set the path	*/
				/* loss to the path loss in free space.				*/
				path_loss = (distance * distance * SIXTEEN_PI_SQ) / (lambda * lambda);
				
				break;
				}
			}
		}
		   
	/* Make sure that the computed path loss is not less than the	*/
	/* path loss in free space.										*/
	path_loss_free_space = (distance * distance * SIXTEEN_PI_SQ) / (lambda * lambda);
	if (path_loss < path_loss_free_space)
		path_loss = path_loss_free_space;				
	
	FRET (path_loss)
	}

void
umts_support_pathloss_update (int cell_index, int ue_index, double nb_altitude, double ue_altitude,
									   double distance, UmtsT_Comm_Direction comm_dir)
	{
	double			path_loss = 1.0;
	double			tx_base_freq, tx_bandwidth, tx_center_freq_Mhz;
	double			lambda;
	int				env_type, nb_floors;
	
	/** This fucntion computes the path loss between the given UE	**/
	/** and Node-B for the given communication direction (i.e.		**/
	/** uplink or downlink), and updates the global connection		**/
	/** tables with the newly computed path loss value.				**/
	FIN (umts_support_pathloss_update (nb_index, ue_index, nb_altitude, ue_altitude, distance, comm_dir));
	
	/* Store important Node-B parameters in local variables for		*/
	/* quick access during the computations.						*/
	env_type  = global_node_b_params[cell_index].env_type;
	nb_floors = global_node_b_params[cell_index].nb_floors;
	
	/* Compute the center frequency in Mhz to be used in the path	*/
	/* loss equations based on the direction of the communication.	*/
	if (comm_dir == UmtsC_Downlink)
		{
		tx_base_freq = global_node_b_params[cell_index].tx_base_freq_Hz;
		tx_bandwidth = global_node_b_params[cell_index].tx_bandwidth_Hz;
		lambda		 = global_node_b_params[cell_index].tx_lambda;
		}
	else
		{
		tx_base_freq = global_ue_params[ue_index].tx_base_freq_Hz;
		tx_bandwidth = global_ue_params[ue_index].tx_bandwidth_Hz;
		lambda       = global_ue_params[ue_index].tx_lambda;
		}
	tx_center_freq_Mhz 	= (tx_base_freq + (tx_bandwidth / 2.0))/1000000.0;	

	/*  Calculate path loss using these parameters.					*/
	path_loss = umts_support_pathloss_calc (nb_altitude, ue_altitude, distance, 
						lambda, tx_center_freq_Mhz, env_type, nb_floors);

	/* Update the correct global connection table with the new		*/
	/* pathloss value we computed.									*/
	if (comm_dir == UmtsC_Downlink)
		global_downlink_connection->path_loss[cell_index][ue_index] = path_loss;
	else
		global_uplink_connection->path_loss[ue_index][cell_index] = path_loss;
	
	FOUT;
	}

void
umts_support_repeater_ue_pathloss_update (int repeater_index, int ue_index, double repeater_alt, double ue_alt, double distance)
	{
	int				donor_cell_index;
	double			path_loss;
	double			tx_base_freq, tx_bandwidth, tx_center_freq_Mhz;
	double			lambda;
	int				env_type, nb_floors;

	/** This function computes the path loss between the given 		**/
	/** repeater and UE and updates the global connection tables	**/
	/** with the newly computed path loss value.					**/
	FIN (umts_support_repeater_ue_pathloss_update (repeater_index, ue_index, repeater_alt, ue_alt, distance));

	donor_cell_index = global_repeater_info[repeater_index].donor_nodeb_cell_index;

	/* Use the repeater's path loss parameters 						*/
	env_type  = global_repeater_info[repeater_index].env_type;
	nb_floors = global_repeater_info[repeater_index].nb_floors;
	

	/* Compute path loss from UE to repeater.						*/

	/*  Compute the center frequency in Mhz to be used in the path	*/
	/*  loss equations.  Just use UE's frequency information.		*/
	tx_base_freq 		= global_ue_params[ue_index].tx_base_freq_Hz;
	tx_bandwidth 		= global_ue_params[ue_index].tx_bandwidth_Hz;
	lambda       		= global_ue_params[ue_index].tx_lambda;
	tx_center_freq_Mhz 	= (tx_base_freq + (tx_bandwidth / 2.0))/1000000.0;	

	/*  Calculate path loss using these parameters.					*/
	path_loss = umts_support_pathloss_calc (ue_alt, repeater_alt, distance, 
						lambda, tx_center_freq_Mhz, env_type, nb_floors);
	
	/* Update the correct global connection table with the new		*/
	/* pathloss value.												*/
	global_ue_to_repeater_connection->path_loss[ue_index][repeater_index] = path_loss;


	/* Compute path loss from repeater to UE.						*/

	/*  Compute the center frequency in Mhz to be used in the path	*/
	/*  loss equations.  Just use cell's frequency information.		*/
	tx_base_freq 		= global_node_b_params[donor_cell_index].tx_base_freq_Hz;
	tx_bandwidth 		= global_node_b_params[donor_cell_index].tx_bandwidth_Hz;
	lambda       		= global_node_b_params[donor_cell_index].tx_lambda;
	tx_center_freq_Mhz 	= (tx_base_freq + (tx_bandwidth / 2.0))/1000000.0;	

	/*  Calculate path loss using these parameters.					*/
	path_loss = umts_support_pathloss_calc (repeater_alt, ue_alt, distance, 
						lambda, tx_center_freq_Mhz, env_type, nb_floors);

	/* Update the correct global connection table with the new		*/
	/* pathloss value.												*/
	global_repeater_to_ue_connection->path_loss[repeater_index][ue_index] = path_loss;
		
	FOUT;
	}

void
umts_support_repeater_node_b_pathloss_update (int repeater_index, int cell_index, double repeater_alt, double nb_alt, double distance)
	{
	double			path_loss;
	double			tx_base_freq, tx_bandwidth, tx_center_freq_Mhz;
	double			lambda;
	int				env_type, nb_floors;

	/** This function computes the path loss between the given 		**/
	/** repeater and cell and updates the global connection tables	**/
	/** with the newly computed path loss value.					**/
	FIN (umts_support_repeater_node_b_pathloss_update (repeater_index, cell_index, repeater_alt, nb_alt, distance));
	
	/* Only calculate path loss between repeater and donor cell.	*/
	if (global_repeater_info[repeater_index].donor_nodeb_cell_index != cell_index)
		{
		/* Repeaters cannot interfere with, hear from, or send to	*/
		/* cells that are not their donor cells.					*/
		/* Ignore path loss for this cell.							*/
		global_repeater_to_nodeb_connection->path_loss[repeater_index][cell_index] = 0;
		global_nodeb_to_repeater_connection->path_loss[cell_index][repeater_index] = 0;
		
		FOUT;
		}
	
	/* For link between repeater and donor Node-B, always use Free 	*/
	/* Space (since no other path loss models are appropriate).		*/
	env_type 	= UMTSC_FREE_SPACE;
	nb_floors 	= 0;
	

	/* Compute path loss from repeater to cell.						*/

	/*  Compute the center frequency in Mhz to be used in the path	*/
	/*  loss equations.  Just use cell's frequency information.		*/
	tx_base_freq 		= global_node_b_params[cell_index].tx_base_freq_Hz;
	tx_bandwidth 		= global_node_b_params[cell_index].tx_bandwidth_Hz;
	lambda       		= global_node_b_params[cell_index].tx_lambda;
	tx_center_freq_Mhz 	= (tx_base_freq + (tx_bandwidth / 2.0))/1000000.0;	

	/*  Calculate path loss using these parameters.					*/
	path_loss = umts_support_pathloss_calc (repeater_alt, nb_alt, distance, 
						lambda, tx_center_freq_Mhz, env_type, nb_floors);

	/* Update the correct global connection table with the new		*/
	/* pathloss value.												*/
	global_repeater_to_nodeb_connection->path_loss[repeater_index][cell_index] = path_loss;
	global_nodeb_to_repeater_connection->path_loss[cell_index][repeater_index] = path_loss;
	
	FOUT;
	}

void
umts_support_pathloss_from_datafile_update (int cell_index, int ue_index, 
	double ue_long, double ue_lat, UmtsT_Comm_Direction comm_dir)
	{
	double	path_loss = 1.0;

	/** This fucntion computes the path loss between the given UE	**/
	/** and Node-B for the given communication direction (i.e.		**/
	/** uplink or downlink), and updates the global connection		**/
	/** tables with the newly computed path loss value.				**/
	FIN (umts_support_pathloss_from_datafile_update (cell_index, ue_index, ue_long, ue_lat, comm_dir));

	path_loss = umts_pathloss_array_value_get (cell_index, ue_index, ue_long, ue_lat, comm_dir);

	if (comm_dir == UmtsC_Downlink)
		global_downlink_connection->path_loss[cell_index][ue_index] = path_loss;
	else
		global_uplink_connection->path_loss[ue_index][cell_index] = path_loss;

	FOUT;
	}

void
umts_global_pipeline_related_setup (void)	
	{
	
	/** This function calls all functions required to initialize 	**/
	/** pipeline stages, power control, objids, and paramaters 		**/
	/** setup.														**/
	FIN (umts_global_pipeline_related_setup ());

	umts_support_uplink_gain_init ();
	umts_support_downlink_gain_init ();
	if (global_repeater_count > 0)
		umts_support_repeater_gain_init ();

	umts_support_ue_gain_setup ();
	umts_support_node_b_gain_setup ();		
	if (global_repeater_count > 0)
		umts_support_repeater_gain_setup ();

	umts_global_uplink_connection_init ();
	umts_global_uplink_connection_setup ();
	umts_global_downlink_connection_init ();
	umts_global_downlink_connection_setup ();
	if (global_repeater_count > 0)
		{
		umts_global_repeater_connection_init ();
		umts_global_repeater_connection_setup ();
		}
	
	FOUT;
	}

Boolean
umts_support_closure_calc (double tx_x, double tx_y, double tx_z, double tx_alt,
						   double rx_x, double rx_y, double rx_z, double rx_alt)
	{
	Boolean		occlude = OPC_FALSE;
	double		dif_x, dif_y, dif_z, dot_rx_dif;
	double		dot_tx_dif, rx_mag, dif_mag, cos_rx_dif, sin_rx_dif;
	double		orth_drop;
	
	/* Implement a 'ray-tracing' closure model for radio	*/
	/* transmissions, testing the line segment joining tx	*/
	/* and rx for intersection with the earth (modeled as a	*/
	/* sphere). This model does not account for any wave	*/
	/* bending.												*/
	/* Returns Boolean indicating if path occluded.			*/
	FIN (umts_support_closure_calc (tx_x, tx_y, tx_z, tx_alt,
						   rx_x, rx_y, rx_z, rx_alt));
	
	/* Calculate difference vector (transmitter to			*/
	/* receiver). 											*/
	dif_x = rx_x - tx_x;
	dif_y = rx_y - tx_y;
	dif_z = rx_z - tx_z;

	/* Calculate dot product of (rx) and (dif) vectors. 	*/
	dot_rx_dif = rx_x * dif_x + rx_y * dif_y + rx_z * dif_z;

	/* If angle (rx, dif) > 90 deg., there is no occlusion. */
	if (dot_rx_dif <= 0.0) 
		occlude = OPC_FALSE;
	else
		{
		/* Calculate dot product of (tx) and (dif) vectors. */
		dot_tx_dif = tx_x * dif_x + tx_y * dif_y + tx_z * dif_z;

		/* If angle (tx, dif) < 90) there is no occlusion.	*/
		if (dot_tx_dif >= 0.0) 
			{
			if ((tx_alt < 0) || (rx_alt < 0))
				{
				occlude = OPC_TRUE;
				}
			else
				{
				occlude = OPC_FALSE;
				}
			}
		else
			{
			/* Calculate magnitude of (rx) and (dif)		*/
			/* vectors.										*/
			rx_mag  = sqrt (rx_x * rx_x + rx_y * rx_y + rx_z * rx_z);
			dif_mag = sqrt (dif_x * dif_x + dif_y * dif_y + dif_z * dif_z);

			/* Calculate sin (rx, dif). 					*/
			cos_rx_dif = dot_rx_dif / (rx_mag * dif_mag);
			sin_rx_dif = sqrt (1.0 - (cos_rx_dif * cos_rx_dif));

			/* Calculate length of orthogonal drop from		*/
			/* (dif) to earth center.						*/
			orth_drop = sin_rx_dif * rx_mag;

			/* The satellites are occluded iff this			*/
			/* distance is less that the earth's radius.	*/
			/* Depending on the characteristics of your		*/
			/* radio model, you may wish to scale this		*/
			/* radius by 4/3 to	account for atmospheric		*/
			/* refraction.									*/
			if (orth_drop < VOSC_EARTH_RADIUS_METERS)
				occlude = OPC_TRUE;
			else
				occlude = OPC_FALSE;
			}
		}
	
	FRET (occlude)
	}

double
umts_support_initial_pathloss_measure_calc (int cell_index, Objid cell_tx_objid, Objid cell_rx_objid, Objid rcvr_node_objid, Boolean rcvr_is_repeater)
	{
	Objid						cell_node_objid;
	double						cell_lat, cell_long, cell_alt;
	double						cell_x, cell_y, cell_z;
	double						rcvr_lat, rcvr_long, rcvr_alt;
	double						rcvr_x, rcvr_y, rcvr_z;
	double						dist_x_sq, dist_y_sq, dist_z_sq;
	double						prop_dist;
	UmtsT_Cell_Ctrl_Rx_Params*	cell_rx_params;
	UmtsT_Cell_Ctrl_Tx_Params*	cell_tx_params;
	int							env_type;
	int							nb_floors;
	double						tx_base_freq, tx_bandwidth, tx_center_freq_Mhz, tx_center_freq_Hz;
	double						lambda;
	double						path_loss = 1.0;
	double						cell_gain, cell_gain_raw;
	static Distribution*		normal_dist = OPC_NIL;
	double						shadow_fade;
	double						sigma;
	double						lookup_phi, lookup_theta;
	double						pathloss_measure, new_pathloss_measure;
	int							repeater_count;
	int							repeater_index;
	double						repeater_lat, repeater_long, repeater_alt;
	double						repeater_x, repeater_y, repeater_z;
	double						hop_1_path_loss, hop_2_path_loss;
	double						repeater_gain_raw, repeater_tagain, repeater_tagain_raw;

	/** This function is called if the pathloss method is used			**/
	/** for initial UE cell selection.  If there are repeaters, then 	**/
	/** it is called once for each repeater also.  This function will	**/
	/** retrieve attributes from global mappings. These attributes 		**/
	/** are required for initial pathloss and gain calculations. 		**/
	/** The pathloss measure value returned by this function indicates	**/
	/** the relative strength of the signal from the specified Node-B	**/
	/** cell transmitter to the specified UE or repeater receiver.		**/
	/** This is used to do the initial associations of these devices.	**/
	FIN (umts_support_initial_pathloss_measure_calc (cell_index, cell_tx_objid, cell_rx_objid, rcvr_node_objid, rcvr_is_repeater));

	/* Retrieve the cell's node object id and its location.				*/
	cell_node_objid = op_topo_parent (cell_tx_objid);
	op_ima_obj_pos_get (cell_node_objid, &cell_lat, &cell_long, &cell_alt, &cell_x, &cell_y, &cell_z);
		
	/* Retrieve the destination node's location.						*/
	op_ima_obj_pos_get (rcvr_node_objid, &rcvr_lat, &rcvr_long, &rcvr_alt, &rcvr_x, &rcvr_y, &rcvr_z);
			
	/* Calculate the propagation distance between the cell and receiver.*/
	dist_x_sq = (rcvr_x - cell_x) * (rcvr_x - cell_x);
	dist_y_sq = (rcvr_y - cell_y) * (rcvr_y - cell_y);
	dist_z_sq = (rcvr_z - cell_z) * (rcvr_z - cell_z);
	prop_dist = sqrt (dist_x_sq + dist_y_sq + dist_z_sq);
	
	/* Retrieve the attributes that we will require for gain			*/
	/* and pathloss computations from the global mappings.				*/
	cell_rx_params = (UmtsT_Cell_Ctrl_Rx_Params*) prg_mapping_value_get (global_cell_ctrl_rx_params, &cell_rx_objid);
	cell_tx_params = (UmtsT_Cell_Ctrl_Tx_Params*) prg_mapping_value_get (global_cell_ctrl_tx_params, &cell_tx_objid);

	/* Obtain the values used for computing downlink pathloss.			*/
	env_type			= cell_rx_params->env_type;
	nb_floors			= cell_rx_params->nb_floors;
	sigma				= cell_rx_params->sigma;
	tx_base_freq		= UMTSC_DL_MIN_FREQ * 1e6;
	tx_bandwidth		= (UMTSC_WCDMA_BANDWIDTH / 1000) * 1e3;
	tx_center_freq_Hz	= tx_base_freq + (tx_bandwidth / 2.0);
	lambda				= C / tx_center_freq_Hz;
	tx_center_freq_Mhz 	= tx_center_freq_Hz / 1000000.0;

	/* Calculate path loss.									*/
	path_loss = umts_support_pathloss_calc (cell_alt, rcvr_alt, prop_dist, 
					lambda, tx_center_freq_Mhz, env_type, nb_floors);

	/* Compute shadow fading.								*/
	if (rcvr_is_repeater == OPC_TRUE)
		shadow_fade = 1.0;
	else
	{
	if (normal_dist == OPC_NIL)
		normal_dist = op_dist_load ("fast_normal", 0, 1);
	shadow_fade = pow (10.0, (sigma * op_dist_uniform (1)) / 10.0);
	}
	
	/* Compute downlink gain.								*/
	oms_wrls_support_lookup_phi_theta_get (cell_x, cell_y, cell_z, rcvr_x, rcvr_y, rcvr_z, 
		cell_tx_params->ref_theta, cell_tx_params->ref_phi, 
		cell_tx_params->bore_theta, cell_tx_params->bore_phi, 
		&lookup_theta, &lookup_phi);

	/* Obtain gain of antenna pattern at given angles. 		*/
	cell_gain = op_tbl_pat_gain (cell_tx_params->antenna_pattern_tbl_id, lookup_phi, lookup_theta);
	cell_gain_raw = pow (10.0, cell_gain / 10);

	if (Global_Sim_Eff_Mode == UMTSC_SIMEFF_CONST_BLER)
		pathloss_measure = cell_gain_raw / (path_loss);
	else
		pathloss_measure = cell_gain_raw / (path_loss * shadow_fade);
	
	
	/* If the receiver is a UE, then there may be better 	*/
	/* paths via a repeater.  Check all cell's repeaters.	*/
	/* If a repeater in this cell gives a better value, 	*/
	/* then use it.											*/
	if (rcvr_is_repeater == OPC_FALSE && 
		global_repeater_count > 0 && global_repeaters_per_nodeb_cell != OPC_NIL)
		{
		for (repeater_count = 0; repeater_count < global_repeaters_per_nodeb_cell[cell_index].num_associated_repeaters; repeater_count++)
			{
			repeater_index = global_repeaters_per_nodeb_cell[cell_index].associated_repeater_indices[repeater_count];

			op_ima_obj_pos_get (global_repeater_info[repeater_index].repeater_node_objid, 
				&repeater_lat, &repeater_long, &repeater_alt, 
				&repeater_x, &repeater_y, &repeater_z);

			/* Get cell antenna gain to repeater.			*/
			oms_wrls_support_lookup_phi_theta_get (cell_x, cell_y, cell_z, repeater_x, repeater_y, repeater_z,
				cell_tx_params->ref_theta, cell_tx_params->ref_phi, 
				cell_tx_params->bore_theta, cell_tx_params->bore_phi, 
				&lookup_theta, &lookup_phi);
			cell_gain = op_tbl_pat_gain (cell_tx_params->antenna_pattern_tbl_id, lookup_phi, lookup_theta);
			cell_gain_raw = pow (10.0, cell_gain / 10);
					
			/* Calculate path loss from cell to repeater.	*/
			/* ALWAYS use Free Space for this hop, since no	*/
			/* other UMTS pathloss models apply.			*/
			dist_x_sq = (cell_x - repeater_x) * (cell_x - repeater_x);
			dist_y_sq = (cell_y - repeater_y) * (cell_y - repeater_y);
			dist_z_sq = (cell_z - repeater_z) * (cell_z - repeater_z);
			prop_dist = sqrt (dist_x_sq + dist_y_sq + dist_z_sq);

			hop_1_path_loss = umts_support_pathloss_calc (cell_alt, repeater_alt, prop_dist, 
					lambda, tx_center_freq_Mhz, UMTSC_FREE_SPACE, nb_floors);
					
			/* Get repeater gain.							*/
			repeater_gain_raw = global_repeater_info[repeater_index].downlink_gain_raw;
					
			/* Get repeater antenna gain to UE.				*/
			oms_wrls_support_lookup_phi_theta_get (repeater_x, repeater_y, repeater_z, rcvr_x, rcvr_y, rcvr_z,
				global_repeater_info[repeater_index].pointing_ref_theta, global_repeater_info[repeater_index].pointing_ref_phi, 
				global_repeater_info[repeater_index].boresight_theta, global_repeater_info[repeater_index].boresight_phi, 
				&lookup_theta, &lookup_phi);
			repeater_tagain = op_tbl_pat_gain (global_repeater_info[repeater_index].antenna_model_id, lookup_phi, lookup_theta);
			repeater_tagain_raw = pow (10.0, repeater_tagain / 10);
					
			/* Get path loss from repeater to UE.			*/
			dist_x_sq = (rcvr_x - repeater_x) * (rcvr_x - repeater_x);
			dist_y_sq = (rcvr_y - repeater_y) * (rcvr_y - repeater_y);
			dist_z_sq = (rcvr_z - repeater_z) * (rcvr_z - repeater_z);
			prop_dist = sqrt (dist_x_sq + dist_y_sq + dist_z_sq);

			hop_2_path_loss = umts_support_pathloss_calc (rcvr_alt, repeater_alt, prop_dist, 
					lambda, tx_center_freq_Mhz, global_repeater_info[repeater_index].env_type, global_repeater_info[repeater_index].nb_floors);
					
			/* Calculate the new path loss measure.			*/
            if (global_repeater_info[repeater_index].donor_nodeb_connection_type == UmtsC_Repeater_Conn_Fiber)
	           {
	           new_pathloss_measure = 1.0;
	           }
            else
	           {
	           new_pathloss_measure = (cell_gain_raw) / (hop_1_path_loss);
	           }
			new_pathloss_measure *= (repeater_gain_raw * repeater_tagain_raw) / (hop_2_path_loss);
			if (Global_Sim_Eff_Mode != UMTSC_SIMEFF_CONST_BLER)
				{
				if (normal_dist == OPC_NIL)
					normal_dist = op_dist_load ("fast_normal", 0, 1);
				shadow_fade = pow (10.0, (global_repeater_info[repeater_index].sigma * op_dist_uniform (1)) / 10.0);

				new_pathloss_measure /= shadow_fade;
				}
					
			/* For this ratio, larger is better, so replace the		*/
			/* current measure if the new one is larger.			*/
			if (new_pathloss_measure > pathloss_measure)
				pathloss_measure = new_pathloss_measure;
			}
		}
	
	FRET (pathloss_measure);
	}

void
umts_global_uplink_downlink_pathloss_setup (void)
	{
	int			ue, cell;
	double		longitude, latitude, altitude;
	double		x_pos, y_pos, z_pos;
	Objid		ue_node_id;
	
	/** This function will fill the uplink and downlink	**/
	/** pathloss values.								**/
	FIN (umts_global_uplink_downlink_pathloss_setup (void));

	umts_global_uplink_connection_init ();
	umts_global_downlink_connection_init ();

	/* Now that the global uplink and downlink connection	*/
	/* have been allocated, set the pathloss values. The	*/
	/* other data members of the global uplink and			*/
	/* downlink connection pointers will be setup later --	*/
	/* from umts_global_pipeline_related_setup --.			*/

	for (ue = 0; ue < global_ue_count; ue++)
		{
		ue_node_id = global_ue_objid_array [ue];
		op_ima_obj_pos_get (ue_node_id, &latitude, &longitude, &altitude, &x_pos, &y_pos, &z_pos);
		
		for (cell = 0; cell < global_cell_count; cell++)
			{
			umts_support_pathloss_from_datafile_update (cell, ue, longitude, latitude, UmtsC_Uplink);
			}
		}

	for (cell = 0; cell < global_cell_count; cell++)
		{
		for (ue = 0; ue < global_ue_count; ue++)
			{
			ue_node_id = global_ue_objid_array [ue];
			op_ima_obj_pos_get (ue_node_id, &latitude, &longitude, &altitude, &x_pos, &y_pos, &z_pos);
		
			umts_support_pathloss_from_datafile_update (cell, ue, longitude, latitude, UmtsC_Downlink);
			}
		}

	FOUT;
	}

double
umts_support_initial_ebno_calc (UmtsT_Rlc_Ordered_Config* rlc_ptr, int active_set_count)
	{
	double 								ebno_target_dB;
	double								bler;
	UmtsT_Rlc_Coding_Type				coding_scheme;
	UmtsT_Rlc_Coding_Rate				coding_rate;
	double								sdu_length;
	double								proc_gain;

	/** This function calculates the initial ebno_target that 		**/
	/** should be used.												**/	
	FIN (umts_support_initial_ebno_calc (rlc_ptr, active_set_count));

	bler			= rlc_ptr->block_error_rate;
	coding_scheme	= rlc_ptr->d_coding_type;
	coding_rate		= rlc_ptr->d_coding_rate;
	sdu_length	  	= (rlc_ptr->d_time_intvl * rlc_ptr->d_info_data_rate);
	proc_gain		= (UMTSC_WCDMA_CHIP_RATE / (rlc_ptr->d_info_data_rate * 1000.0));
	
	/* Adjust the requested BLER during soft handovers to take soft	*/
	/* handover gain into account.									*/
	if (active_set_count > 1)
		{
		bler = pow (bler, (1.0 / (double) active_set_count));
		
		/* Also update the RLC profile to use the new BLER at the	*/
		/* power control algorithm.									*/
		rlc_ptr->current_bler = bler;
		}

	if (coding_scheme == UmtsC_Rlc_Convolutional)
		{
		if (coding_rate == UmtsC_Rlc_Rate_Half)
			ebno_target_dB = (1 / 1.71) * (0.35 + log10 (sdu_length) - log10 (bler));
		else if (coding_rate == UmtsC_Rlc_Rate_Third)
			ebno_target_dB = (1 / 1.54) * (-0.67 + log10 (sdu_length) - log10 (bler));
		}

	if (Global_Sim_Eff_Mode == UMTSC_SIMEFF_NONE)
		{
		/* Adjust the Eb/No target for assuming perfect power 		*/
		/* control. Count ~1.8 dB for short-term power control 		*/
		/* loop.													*/
		ebno_target_dB = ebno_target_dB + 1.8;
		}
	else 
		{
		/* Adjust Eb/No target for assuming perfect power control	*/
		/* Count ~1.8 dB for short-term power control loop.			*/
		/* Count ~1   dB for long -term power control loop.			*/		
		ebno_target_dB = ebno_target_dB + 3;
		}

	FRET (ebno_target_dB);
	}

void
umts_support_partial_ue_tx_info_conf (int ue_index, int channel_index, UmtsT_Rlc_Ordered_Config* rlc_ptr, int active_set_count)
	{
	double ebno_target_dB;
	
	/** This function stores the initial ebno_target and proc_gain	**/
	/** that should be used.										**/
	FIN (umts_support_partial_ue_tx_info_conf (ue_index, channel_index, rlc_ptr, active_set_count));
	
	ebno_target_dB = umts_support_initial_ebno_calc (rlc_ptr, active_set_count);

	global_ue_tx_info[ue_index].chnl_status[channel_index].current_ebno_target_dB	= ebno_target_dB;
	global_ue_tx_info[ue_index].chnl_status[channel_index].proc_gain				= (UMTSC_WCDMA_CHIP_RATE / (rlc_ptr->u_info_data_rate * 1000.0));
	global_ue_tx_info[ue_index].chnl_status[channel_index].tti_msec					= (double)(rlc_ptr->u_time_intvl);

	FOUT;
	}

void
umts_support_partial_node_b_tx_info_conf (int cell_index, int channel_index, UmtsT_Rlc_Ordered_Config* rlc_ptr, int active_set_count)
	{
	double ebno_target_dB;
	
	/** This function stores the initial ebno_target and proc_gain	**/
	/** that should be used.										**/	
	FIN (umts_support_partial_node_b_tx_info_conf (cell_index, channel_index, rlc_ptr, active_set_count));
	
	ebno_target_dB = umts_support_initial_ebno_calc (rlc_ptr, active_set_count);
	
	global_node_b_tx_info[cell_index].chnl_status[channel_index].current_ebno_target_dB	= ebno_target_dB;
	global_node_b_tx_info[cell_index].chnl_status[channel_index].proc_gain				= (UMTSC_WCDMA_CHIP_RATE / (rlc_ptr->d_info_data_rate * 1000.0));
	global_node_b_tx_info[cell_index].chnl_status[channel_index].tti_msec				= (double)(rlc_ptr->u_time_intvl);

	FOUT;
	}

void
umts_support_repeater_channel_attrs_update (int cell_index, Boolean is_tx, int channel_index,
									double spread_code, double dr, double bw, double min_freq, double power)
	{
	int		repeater_count;
	int		repeater_index;
	Objid	chnl_id;
	
	/** This function sets the specified channel attributes on	**/
	/** repeaters associated with the passed cell.				**/
	FIN (umts_support_repeater_channel_attrs_update (cell_index, is_tx, channel_index,
									spread_code, dr, bw, min_freq, power));

	/* Step through the repeaters associated with this cell		*/
	/* and set their attributes to look like the cell's.		*/
	if (global_repeater_count > 0 && global_repeaters_per_nodeb_cell != OPC_NIL)
		{
		for (repeater_count = 0; repeater_count < global_repeaters_per_nodeb_cell[cell_index].num_associated_repeaters; repeater_count++)
			{
			repeater_index = global_repeaters_per_nodeb_cell[cell_index].associated_repeater_indices[repeater_count];

			/* Grab the appropriately-indexed transmitter or receiver channel.	*/
			if (is_tx == OPC_TRUE)
				chnl_id = op_topo_child (global_repeater_info[repeater_index].tx_chn_cmpd_id, OPC_OBJTYPE_RATXCH, channel_index);
			else
				chnl_id = op_topo_child (global_repeater_info[repeater_index].rx_chn_cmpd_id, OPC_OBJTYPE_RARXCH, channel_index);

			/* Set the channel attributes as specified by caller.				*/
			op_ima_obj_attr_set (chnl_id, "spreading code", spread_code );
			if (dr >= 0)
				op_ima_obj_attr_set (chnl_id, "data rate"     , dr		);
			if (bw >= 0)
				op_ima_obj_attr_set (chnl_id, "bandwidth"     , bw		);
			if (min_freq >= 0)
				op_ima_obj_attr_set (chnl_id, "min frequency" , min_freq);
			if (is_tx == OPC_TRUE && power >= 0)
				{
				if (power > global_repeater_info[repeater_index].max_downlink_power)
					power = global_repeater_info[repeater_index].max_downlink_power;
				op_ima_obj_attr_set (chnl_id, "power"         , power	);
				}
			}
		}

	FOUT;
	}

double
umts_support_bkgnoise_compute (double noise_figure, double rx_bw)
	{
	double	rx_noisefig, rx_temp;
	double	bkg_temp, bkg_noise;
	
	/** Generic function to calculate background noise given		**/
	/** a noise figure and a bandwidth value in Hz.					**/
	FIN (umts_support_bkgnoise_compute (noise_figure, rx_bw));
	
	/* Convert noise figure from dB to absolute value.				*/
	rx_noisefig = pow (10.0, (noise_figure / 10.0));

	/* Calculate effective receiver temperature.					*/
	rx_temp = (rx_noisefig - 1.0) * BKG_TEMP;

	/* Set the effective background temperature.					*/
	bkg_temp = BKG_TEMP;

	/* Calculate in-band noise from both background and thermal		*/
	/* sources.														*/
	bkg_noise = (rx_temp + bkg_temp) * rx_bw * BOLTZMANN;

	FRET (bkg_noise)
	}

double
umts_support_ue_rx_bkgnoise_compute (int ue_index, double noise_figure)
	{
	double	bkg_noise;
	
	/** This function calculates the initial interference that 		**/
	/** should be used for the UE.									**/
	FIN (umts_support_ue_rx_bkgnoise_compute (ue_index, noise_figure));

	/* Calculate in-band noise from both background and thermal		*/
	/* sources.														*/
	bkg_noise = umts_support_bkgnoise_compute (noise_figure, global_ue_params[ue_index].rx_bandwidth_Hz);

	FRET (bkg_noise);
	}

double
umts_global_ue_power_calc (int cell_index, int ue_index, double proc_gain, double new_ebno_target, double interference)
	{
	double new_power;

	/** This function calculates the power that should be used by	**/
	/** the UE.														**/
	FIN (umts_global_ue_power_calc (cell_index, ue_index, proc_gain, new_ebno_target, interference));

	new_power = umts_support_pipeline_stage_best_new_power_calc (ue_index, cell_index, UmtsC_Uplink, proc_gain, new_ebno_target, 
						interference);
		
	FRET (new_power);
	}

double
umts_global_ue_initial_power_calc (int cell_index, int ue_index, int channel_index)
	{
	double	proc_gain;
	double	ebno_dB, interference, tx_power;
	
	/** This function calculate the initial power that should be 	**/
	/** used for the UE.											**/	
	FIN (umts_global_ue_initial_power_calc (cell_index, ue_index, channel_index));

	ebno_dB		= global_ue_tx_info[ue_index].chnl_status[channel_index].current_ebno_target_dB;
	proc_gain 	= global_ue_tx_info[ue_index].chnl_status[channel_index].proc_gain;
	
	/* Calculate the initial interference (noise).					*/
	interference = umts_global_node_b_initial_interference_calc (cell_index, UMTSC_UTRAN_NOISE_FIGURE);
	
	/* Calculate the corresponding transmit power requirement at	*/
	/* the UE.														*/
	tx_power = umts_global_ue_power_calc (cell_index, ue_index, proc_gain, ebno_dB, interference);

	FRET (tx_power);	
	}

double
umts_global_ue_power_limit_check (int ue_index,  double tx_power, int channel_index, double* target_ebno_ptr)
	{
	UmtsT_Global_Tx_Info*	ue_tx_info_ptr;
	int						highest_active_ch_index;
	int 					ch;	
	double 					total_power;
	double					adjusted_tx_power;
	double					adjusted_target_ebno;
	
	/** This function checks whether using tx_power is pushing the	**/
	/** limit for the UE.											**/
	FIN (umts_global_ue_power_limit_check (ue_index, tx_power, channel_index, target_ebno_ptr));

	/* Use local variables for quick execution.						*/
	ue_tx_info_ptr          = &(global_ue_tx_info[ue_index]);
	highest_active_ch_index = ue_tx_info_ptr->max_active_ch_index;
	
	/* Compute the total transmission power of UE's all active		*/
	/* channels excluding the one whose power is being adjusted.	*/
	total_power = 0;
	for (ch = 0; ch <= highest_active_ch_index; ch++)
		if ((ue_tx_info_ptr->chnl_status[ch].currently_active == 1) && (ch != channel_index))
			total_power += ue_tx_info_ptr->chnl_status[ch].current_tx_power;
	
	/* Make sure that the new total will not exceed the maximum		*/
	/* power after adding the planned power for the channel. If		*/
	/* this is the case then adjust the planned power value.		*/
	if (total_power + tx_power > UMTSC_UE_MAX_TX_POWER)
		{
		/* Requested power makes the total power exceed the limit.	*/
		/* Compute the maximum power that can be granted. If even	*/
		/* the limit is still reached grant at least 1 microWatts.	*/
		adjusted_tx_power = UMTS_MAX_MACRO (UMTSC_UE_MAX_TX_POWER - total_power, 0.000001);
		
		/* Also adjust the target Eb/No since the requested			*/
		/* transmission power could not be fully granted. Do this	*/
		/* only if the last transmission has failed or if it is not	*/
		/* the initially computed target Eb/No value.				*/
		if (target_ebno_ptr != OPC_NIL)
			{
			adjusted_target_ebno = 10.0 * log10 (pow (10.0, *target_ebno_ptr / 10.0) * (adjusted_tx_power / tx_power));
			
			/* Make sure that we don't lower the target Eb/No more	*/
			/* than 1.0 dB, i.e. we don't make it even less than	*/
			/* previous target value.								*/
			if (*target_ebno_ptr - adjusted_target_ebno > 1.0)
				*target_ebno_ptr -= 1.0;
			else
				*target_ebno_ptr = adjusted_target_ebno;
			}
		
		/* Return the transmission power that could be granted.		*/
		FRET (adjusted_tx_power);
		}
	else	
		FRET (tx_power);	
	}

void
umts_global_ue_power_set (int ue_index, int channel_index, int start_bin, double tx_power)
	{
	int 	b, end_bin, temp_end_bin, wrap_around_end_bin;
	double 	tti_msec;
	
	/** This function changes the power of UE in ue_tx_info.		**/
	FIN (umts_global_ue_power_set (ue_index, channel_index, start_bin, tx_power));

	/* Check whether tx_power is going to push the power limit for	*/
	/* this UE.														*/
	tx_power = umts_global_ue_power_limit_check (ue_index, tx_power, channel_index, OPC_NIL);
	
	tti_msec = global_ue_tx_info[ue_index].chnl_status[channel_index].tti_msec;
	
	global_ue_tx_info[ue_index].chnl_status[channel_index].current_bin			 	= start_bin;	
	global_ue_tx_info[ue_index].chnl_status[channel_index].current_tx_power			= tx_power;

	end_bin  = start_bin + (int)(tti_msec/10.0);
	if (end_bin < UMTSC_TX_MAX_BINS)
		{
		for (b=start_bin; b < end_bin; b++)
			global_ue_tx_info[ue_index].chnl_status[channel_index].tx_power[b]  = tx_power;
		}
	else
		{	   
		temp_end_bin = UMTSC_TX_MAX_BINS;
		wrap_around_end_bin = end_bin - UMTSC_TX_MAX_BINS;

		for (b=start_bin; b < temp_end_bin; b++)
			global_ue_tx_info[ue_index].chnl_status[channel_index].tx_power[b]	= tx_power;

		for (b=0; b < wrap_around_end_bin; b++)
			global_ue_tx_info[ue_index].chnl_status[channel_index].tx_power[b]	= tx_power;
		}
	
	FOUT;
	}

Boolean
umts_support_repeater_power_cache_valid_check (int repeater_index, UmtsT_Comm_Direction comm_dir, double current_time)
	{
	Boolean	cache_is_valid	= OPC_TRUE;
	
	/** This function determines if the repeater power values		**/
	/** cached in the repeater are recent enough to be valid.		**/
	/** If they are too old, then the repeater has not seen packets	**/
	/** in a frame or so and the values should be asssumed to be 0.	**/
	/** Returns OPC_TRUE only if the cached values can be used.		**/
	FIN (umts_support_repeater_power_cache_valid_check (repeater_index, comm_dir, current_time));
	
	if (comm_dir == UmtsC_Uplink)
		{
		if (current_time < global_repeater_info[repeater_index].last_uplink_power_update_time + (2 * UMTSC_FRAME_LENGTH))
			cache_is_valid = OPC_TRUE;
		else
			cache_is_valid = OPC_FALSE;
		}
	else
		{
		if (current_time < global_repeater_info[repeater_index].last_downlink_power_update_time + (2 * UMTSC_FRAME_LENGTH))
			cache_is_valid = OPC_TRUE;
		else
			cache_is_valid = OPC_FALSE;
		}
	
	FRET (cache_is_valid);
	}

double
umts_support_rcvd_power_calc (int src_index, int dest_index, double tx_power,
						Global_Connection* global_connection_ptr, Global_Gain* global_gain_ptr)
	{
	double	rcvd_power;
	double	path_loss, band_overlap;
	double  rx_power_comp_in_db = 0.0;

	/** Generic function to calculate received power given a source,**/
	/** dest, transmit power, and the global tables needed to look 	**/
	/** up connection and gain characteristics.						**/
	FIN (umts_support_rcvd_power_calc (src_index, dest_index, tx_power,
						global_connection_ptr, global_gain_ptr));

	/* Get the path_loss between UE and Node-B.						*/
	path_loss = global_connection_ptr->path_loss [src_index][dest_index];

	/* Get the shadow fading value.									*/
	rx_power_comp_in_db -= global_connection_ptr->shadow_fade [src_index][dest_index];

	/* Similarly obtain the pre-computed band overlap value.		*/
	band_overlap = global_connection_ptr->band_overlap [src_index][dest_index];

	/* Finally retrieve the antenna gain values, too (raw form,		*/
	/* not in dB).													*/
    rx_power_comp_in_db += global_gain_ptr->tagain [src_index][dest_index];
    rx_power_comp_in_db += global_gain_ptr->ragain [src_index][dest_index];

	/* Calculate received power (which will be desired power)		*/
	rcvd_power = tx_power * band_overlap * pow (10.0, rx_power_comp_in_db / 10.0) / path_loss;

	FRET (rcvd_power);
	}
	
double
umts_support_tx_power_calc (int src_index, int dest_index, double rcvd_power,
							Global_Connection* global_connection_ptr, Global_Gain* global_gain_ptr)
	{
	double 	tx_power;
	double  tx_power_comp_in_db = 0.0;

	/** Generic function to calculate tx power needed to produce 	 **/
	/** given received power, given a source, dest, and the global	 **/
	/** tables needed to look up connection and gain characteristics.**/
	FIN (umts_support_tx_power_calc (src_index, dest_index, rcvd_power,
							global_connection_ptr, global_gain_ptr));

	/* Initialize to received power, then compensate for connection	*/
	/* effects and gain characteristics.							*/
	tx_power = rcvd_power;

	/* Compensate for the receiver antenna gain						*/
	tx_power_comp_in_db -= global_gain_ptr->ragain[src_index][dest_index];

	/* Compensate for the shadow fading loss						*/
	tx_power_comp_in_db += global_connection_ptr->shadow_fade[src_index][dest_index];

    /* Compensate for the transmitter antenna gain					*/
	tx_power_comp_in_db -= global_gain_ptr->tagain[src_index][dest_index];

	/* Compensate for the path loss									*/
	tx_power = tx_power * global_connection_ptr->path_loss[src_index][dest_index] *
                pow (10.0, tx_power_comp_in_db / 10.0);

	FRET (tx_power);
	}

double
umts_support_rcvd_power_through_repeater_calc (int src_index, int dest_index, int repeater_index, double tx_power, UmtsT_Comm_Direction comm_dir,
												double* repeater_bkgnoise_raw_ptr, double* repeater_rcvd_power_ptr, double* repeater_tx_power_ptr)
	{
	double				rcvd_power;
	Global_Connection*	first_hop_global_conn_ptr	= OPC_NIL;
	Global_Connection*	second_hop_global_conn_ptr	= OPC_NIL;
	Global_Gain*		first_hop_global_gain_ptr	= OPC_NIL;
	Global_Gain*		second_hop_global_gain_ptr	= OPC_NIL;
	
	Boolean				using_fiber;
	double				repeater_bkgnoise_raw, repeater_rcvd_power, repeater_tx_power;
	double				bkgnoise_at_repeater_raw;
	double				rx_bw;
	double				repeater_gain_raw;
	double				max_repeater_tx_power;
	double				power_scale_factor;
	
	/** This function calculates received power at destination		**/
	/** given a source, transmit power, and a repeater through 		**/
	/** which the transmission is to pass.							**/
	/** Also fills in background noise, received power at			**/
	/** repeater, and transmit power from repeater.					**/
	/** If this function is called with destination = -1, then		**/
	/** it only calculates up to repeater tx power and returns 0.	**/
	/** This function preserves tx/rx power over fiber link, instead**/
	/** of setting them to 0.  It is up to caller to determine if	**/
	/** repeater tx/rx power and rcvd_power should be 0 or not.		**/
	FIN (umts_support_rcvd_power_through_repeater_calc (src_index, dest_index, repeater_index, tx_power, comm_dir,
												repeater_bkgnoise_raw_ptr, repeater_rcvd_power_ptr, repeater_tx_power_ptr));
	
	/* Determine if repeater has a fiber connection to donor Node-B.*/
	/* If so, then there will be no pathloss over that hop.			*/
	if (global_repeater_info[repeater_index].donor_nodeb_connection_type == UmtsC_Repeater_Conn_Fiber)
		using_fiber = OPC_TRUE;
	else
		using_fiber = OPC_FALSE;

	/* Determine which global tables to use based on direction.		*/
	if (comm_dir == UmtsC_Downlink)
		{
		/* DOWNLINK: Node-B to repeater to UE						*/
		first_hop_global_conn_ptr 	= global_nodeb_to_repeater_connection;
		first_hop_global_gain_ptr 	= global_nodeb_to_repeater_gain;
		
		second_hop_global_conn_ptr 	= global_repeater_to_ue_connection;
		second_hop_global_gain_ptr 	= global_repeater_to_ue_gain;

		repeater_gain_raw 			= global_repeater_info[repeater_index].downlink_gain_raw;
		max_repeater_tx_power 		= global_repeater_info[repeater_index].max_downlink_power;

		if (dest_index != -1)
			rx_bw 					= global_ue_params[dest_index].rx_bandwidth_Hz;
		else
			rx_bw 					= 0.0;
		}
	else
		{
		/* UPLINK: UE to repeater to Node-B							*/
		first_hop_global_conn_ptr 	= global_ue_to_repeater_connection;
		first_hop_global_gain_ptr 	= global_ue_to_repeater_gain;
		
		second_hop_global_conn_ptr 	= global_repeater_to_nodeb_connection;
		second_hop_global_gain_ptr 	= global_repeater_to_nodeb_gain;

		repeater_gain_raw 			= global_repeater_info[repeater_index].uplink_gain_raw;
		max_repeater_tx_power 		= global_repeater_info[repeater_index].max_uplink_power;

		if (dest_index != -1)
			rx_bw 					= global_node_b_params[dest_index].rx_bandwidth_Hz;
		else
			rx_bw 					= 0.0;
		}
	
	/* First calculate received power at repeater from sender.		*/
	/* Also calculate background noise at repeater.					*/
	if (comm_dir == UmtsC_Downlink && using_fiber == OPC_TRUE)
		{
		/* If using FIBER link to donor, this is just tx_power.		*/
		repeater_rcvd_power 		= tx_power;

		bkgnoise_at_repeater_raw	= 0.0;
		}
	else
		{
		/* If using AIR link, need to calculate received power 		*/
		/* and repeater background noise.							*/
		repeater_rcvd_power 	= umts_support_rcvd_power_calc (src_index, repeater_index, tx_power,
									first_hop_global_conn_ptr, first_hop_global_gain_ptr);

		bkgnoise_at_repeater_raw = umts_support_bkgnoise_compute (
									global_repeater_info[repeater_index].noise_figure, 
									rx_bw);		
		}

	/* Only apply gain and max power if this repeater is not using fiber.*/
	if (using_fiber == OPC_TRUE)
		{
		repeater_tx_power 		= repeater_rcvd_power;
		repeater_bkgnoise_raw 	= bkgnoise_at_repeater_raw;
		}
	else
		{
		/* Apply repeater gain to received signal to get tx_power.		*/
		repeater_tx_power = repeater_rcvd_power * repeater_gain_raw;

		/* Also apply gain to repeater's noise.							*/
		repeater_bkgnoise_raw = bkgnoise_at_repeater_raw * repeater_gain_raw;
	
		/* If repeater tx power is too large, throttle to max.			*/
		if (repeater_tx_power > max_repeater_tx_power)
			{
			power_scale_factor = max_repeater_tx_power / repeater_tx_power;
		
			repeater_tx_power = max_repeater_tx_power;
	
			/* Need to scale down noise too.							*/
			repeater_bkgnoise_raw *= power_scale_factor;
			}
		}
	
	/* Calculate received power at destination from repeater.		*/
	/* If destination is not specified, skip this step.				*/
	if (dest_index == -1)
		{
		rcvd_power = 0.0;
		}
	else
		{
		if (comm_dir == UmtsC_Uplink && using_fiber == OPC_TRUE)
			{
			/* If using FIBER link to donor, this is just tx_power at repeater.*/
			rcvd_power = repeater_tx_power;
			}
		else
			{
			/* If using AIR link, need to calculate received power.		*/
			rcvd_power = umts_support_rcvd_power_calc (repeater_index, dest_index, repeater_tx_power,
										second_hop_global_conn_ptr, second_hop_global_gain_ptr);

			/* Also calculate this for repeater's noise, to get the 	*/
			/* noise that the repeater passes along to the receiver.	*/
			repeater_bkgnoise_raw = umts_support_rcvd_power_calc (
								repeater_index, dest_index, repeater_bkgnoise_raw,
								second_hop_global_conn_ptr, second_hop_global_gain_ptr);
			}
		}

	/* Fill values for background noise and repeater powers.	*/
	if (repeater_bkgnoise_raw_ptr != OPC_NIL)
		*repeater_bkgnoise_raw_ptr 	= repeater_bkgnoise_raw;
	if (repeater_rcvd_power_ptr != OPC_NIL)
		*repeater_rcvd_power_ptr 	= repeater_rcvd_power;
	if (repeater_tx_power_ptr != OPC_NIL)
		*repeater_tx_power_ptr 		= repeater_tx_power;
	
	FRET (rcvd_power)
	}

double
umts_support_tx_power_through_repeater_calc (int src_index, int dest_index, int repeater_index, double rcvd_power, UmtsT_Comm_Direction comm_dir, double snr_target)
	{
	double				src_tx_power;
	double				repeater_rcvd_power;
	double				repeater_tx_power;
	Global_Connection*	first_hop_global_conn_ptr	= OPC_NIL;
	Global_Connection*	second_hop_global_conn_ptr	= OPC_NIL;
	Global_Gain*		first_hop_global_gain_ptr	= OPC_NIL;
	Global_Gain*		second_hop_global_gain_ptr	= OPC_NIL;

	Boolean				using_fiber;
	double				repeater_gain_raw;

	double				repeater_bkgnoise;
	double				max_actual_snr;
	double				rx_bw;
	
	/** This function calculates transmit power at source given		**/
	/** a destination, received power, and a repeater through 		**/
	/** which the transmission is to pass.							**/
	FIN (umts_support_tx_power_through_repeater_calc (src_index, dest_index, repeater_index, rcvd_power, comm_dir, snr_target));
	
	/* Determine if repeater has a fiber connection to donor Node-B.*/
	/* If so, then there will be no pathloss over that hop.			*/
	if (global_repeater_info[repeater_index].donor_nodeb_connection_type == UmtsC_Repeater_Conn_Fiber)
		using_fiber = OPC_TRUE;
	else
		using_fiber = OPC_FALSE;

	/* Determine which global tables to use based on direction.		*/
	if (comm_dir == UmtsC_Downlink)
		{
		/* DOWNLINK: Node-B to repeater to UE						*/
		first_hop_global_conn_ptr 	= global_nodeb_to_repeater_connection;
		first_hop_global_gain_ptr 	= global_nodeb_to_repeater_gain;
		
		second_hop_global_conn_ptr 	= global_repeater_to_ue_connection;
		second_hop_global_gain_ptr 	= global_repeater_to_ue_gain;

		repeater_gain_raw 			= global_repeater_info[repeater_index].downlink_gain_raw;
		
		rx_bw						= global_ue_params[dest_index].rx_bandwidth_Hz;
		}
	else
		{
		/* UPLINK: UE to repeater to Node-B							*/
		first_hop_global_conn_ptr 	= global_ue_to_repeater_connection;
		first_hop_global_gain_ptr 	= global_ue_to_repeater_gain;
		
		second_hop_global_conn_ptr 	= global_repeater_to_nodeb_connection;
		second_hop_global_gain_ptr 	= global_repeater_to_nodeb_gain;

		repeater_gain_raw 			= global_repeater_info[repeater_index].uplink_gain_raw;

		rx_bw						= global_node_b_params[dest_index].rx_bandwidth_Hz;
		}

	/* Start with SECOND HOP.										*/
	/* Calculate transmit power from repeater needed to produce		*/
	/* the given received power at the receiver.					*/
	if (comm_dir == UmtsC_Uplink && using_fiber == OPC_TRUE)
		{
		/* Tracing backwards from Node-B to repeater over FIBER link.*/
		/* Since using FIBER link to donor, this is just rcvd_power. */
		repeater_tx_power = rcvd_power;
		}
	else
		{
		/* If using AIR link, need to calculate transmit power.		*/
		repeater_tx_power = umts_support_tx_power_calc (repeater_index, dest_index, rcvd_power, 
								second_hop_global_conn_ptr, second_hop_global_gain_ptr);
		}

	/* Only apply gain and max power if this repeater is not using fiber.*/
	if (using_fiber == OPC_TRUE)
		{
		repeater_rcvd_power = repeater_tx_power;
		}
	else
		{
		/* Compensate for repeater gain.							*/
		repeater_rcvd_power = repeater_tx_power / repeater_gain_raw;
		}
	
	/* Make sure that the max SNR at the repeater isn't lower 		*/
	/* than the target SNR.  If it is, increase repeater rcvd power.*/
	/* Max SNR at this proposed power considers only bkgnoise.		*/
	repeater_bkgnoise =	umts_support_bkgnoise_compute (global_repeater_info[repeater_index].noise_figure, rx_bw);
	max_actual_snr = repeater_rcvd_power / repeater_bkgnoise;
	if (max_actual_snr < snr_target)
		{
		repeater_rcvd_power = repeater_bkgnoise * snr_target;
		}
	
	/* Now do FIRST HOP.											*/
	/* Calculate transmit power from source needed to produce		*/
	/* the given received power at the repeater.					*/
	if (comm_dir == UmtsC_Downlink && using_fiber == OPC_TRUE)
		{
		/* Tracing backwards from repeater to Node-B over FIBER link.*/
		/* Since using FIBER link to donor, this is just rcvd_power. */
		src_tx_power = repeater_rcvd_power;
		}
	else
		{
		/* If using AIR link, need to calculate transmit power.		*/
		src_tx_power = umts_support_tx_power_calc (src_index, repeater_index, repeater_rcvd_power, 
								first_hop_global_conn_ptr, first_hop_global_gain_ptr);
		}
	
	FRET (src_tx_power);
	}

double
umts_support_pipeline_stage_node_b_power_interference_calculate (Packet* pkptr, UmtsT_Physical_Channel_Settings* chnlid_ptr, int cell_index)
	{
	double 	   	   	curr_time, start_time, bin_start_time;
	double 	   	   	tti;
	int    	   	   	desired_index;
	int    	   	   	pb;
	double	   	   	total_interference, average_interference;
	double			current_ue_power = 0;
	double			tmp_ue_power;
	double			received_total_power;	
	int	 	   	   	num_int_bins;

	int				i, repeater_index;
	double			total_repeater_tx_power;
	double			cell_from_repeater_rcvd_power;
	double			repeater_tx_power_from_current_ue;
	double			repeater_tx_power_interference;
	double			repeater_interference_power;
	
	double			tx_power;
	double			best_rx_power;

	UmtsT_Duplicate_Packet_Info* duplicate_pk_info_ptr	= OPC_NIL;
	
	/** This function is called by EITHER the Node-B power pipeline **/
	/** stage OR the Node-B process when it has received a packet	**/
	/** from a repeater (via delivery).  It calculates total rcvd	**/
	/** interference at a given Node-B at the current time.			**/
	/** It also records power and interference statistics.			**/
	FIN (umts_support_pipeline_stage_node_b_power_interference_calculate (pkptr, chnlid_ptr, cell_index));

	/* Before beginning this calculation, see if we can use a		*/
	/* cached interference value instead.							*/
	duplicate_pk_info_ptr = umts_support_duplicate_packet_info_find (cell_index, UmtsC_Uplink, pkptr);
	if (duplicate_pk_info_ptr != OPC_NIL)
		{
		average_interference = duplicate_pk_info_ptr->interference;
		
		FRET (average_interference);
		}
	
	desired_index = chnlid_ptr->ue_index;
	tti		  	  = chnlid_ptr->tti_msec;
	curr_time  	  = op_sim_time ();
	start_time 	  = (op_sim_time () - (tti/1000.0));
	num_int_bins  = (int) (tti/10.0);

	/* Compute the interference for each frame separately.					*/
	/* Only includes direct transmissions from UE to Node-B.				*/
	for (pb = 0; pb < num_int_bins; pb++)
		{
		bin_start_time = start_time + (pb * (10.0 / 1000.0));

		chnlid_ptr->interference[pb] = umts_support_uplink_interference_compute (desired_index, cell_index, bin_start_time, &tmp_ue_power);
		current_ue_power += tmp_ue_power;
		}
		
	/* For the DCH packets, the interference bins have been filled with   	*/
	/* the interference levels (including the scrambling separation).     	*/
	/* An average value of this interferece is calculated for the packet  	*/
	/* and that value is stored in the NOISE_ACCUM field so that the next 	*/
	/* dra_snr pipeline block utilizes it to calculate the SNR            	*/
	total_interference	= 0.0;
	for (pb=0; pb < num_int_bins; pb++)
		total_interference += chnlid_ptr->interference[pb];
	
	average_interference = total_interference / (double)num_int_bins;
		
	/* The total interference + the current UE tx power is the Total Wide	*/
	/* Band Power received at the current Node B. (The total interference 	*/
	/* represents the transmission power of all the uplink channels from	*/
	/* all the cells, except the channels of the current UE).				*/
	received_total_power = (total_interference + current_ue_power) / (double)num_int_bins;

	/* Make sure repeater power information is up-to-date.					*/
	/* If this is only called by repeater, then there may be cases of 		*/
	/* underestimating uplink interference if the desired sender is closer	*/
	/* to the Node-B than the interfering sender is to the repeater.		*/
	for (i = 0; global_repeater_count > 0 && i < global_repeaters_per_nodeb_cell[cell_index].num_associated_repeaters; i++)
		{
		repeater_index = global_repeaters_per_nodeb_cell[cell_index].associated_repeater_indices[i];
		
		umts_support_repeater_uplink_power_update (repeater_index, start_time, op_sim_time ());
		}
	
	/* Add interference from repeaters onto average interference.  Add total  */
	/* repeater power onto total received power.  Only check repeaters in	  */
	/* the same cell as current cell, since only donor cell can hear repeater.*/
	for (i = 0; global_repeater_count > 0 && i < global_repeaters_per_nodeb_cell[cell_index].num_associated_repeaters; i++)
		{
		repeater_index = global_repeaters_per_nodeb_cell[cell_index].associated_repeater_indices[i];

		/* If repeater uses FIBER link to cell, it causes no interference.	*/
		if (global_repeater_info[repeater_index].donor_nodeb_connection_type == UmtsC_Repeater_Conn_Fiber)
			continue;
		
		/* Calculate power from repeater to current cell.					*/
		/* Make sure repeater tx power info is recent.						*/
		if (umts_support_repeater_power_cache_valid_check (repeater_index, UmtsC_Uplink, op_sim_time ()) == OPC_TRUE)
			{
			/* Calculate power received at Node-B cell from  this repeater.	*/
			total_repeater_tx_power = global_repeater_info[repeater_index].total_uplink_tx_power;
			cell_from_repeater_rcvd_power = umts_support_rcvd_power_calc (repeater_index, cell_index, total_repeater_tx_power,
												global_repeater_to_nodeb_connection, global_repeater_to_nodeb_gain);
			
			/*!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!*/
			/* Add all power from repeater onto total received power.		*/
			/*!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!*/
			received_total_power += cell_from_repeater_rcvd_power;
			

			/* Compute tx power from repeater NOT due to current UE.		*/
			/* This will cause interference at Node-B for this cell.		*/
			repeater_tx_power_from_current_ue 	= global_repeater_info[repeater_index].total_uplink_tx_power_per_ue[desired_index];
			repeater_tx_power_interference 		= total_repeater_tx_power - repeater_tx_power_from_current_ue;
			if (repeater_tx_power_interference < 0.0)
				repeater_tx_power_interference = 0.0;
			
			/* Compute received power at cell that this tx power causes		*/
			/* with transmissions from other UEs.							*/
			repeater_interference_power = umts_support_rcvd_power_calc (repeater_index, cell_index, repeater_tx_power_interference,
												global_repeater_to_nodeb_connection, global_repeater_to_nodeb_gain);

			/*!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!*/
			/* Add to interference the difference between total repeater 	*/
			/* uplink power and repeater uplink power caused by current UE.	*/
			/*!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!*/
			average_interference += repeater_interference_power;
			}
		}

	/* Write the statistic Received Total Wide Band Power. Specified in		*/
	/* 3GPP TS 25.215.														*/
	if (received_total_power != 0.0)
		op_stat_write (global_uplink_connection->cell_power_status [cell_index],10.0 * log10 (received_total_power * 1000));
	
	/* Update the uplink physical channel interference statistics with		*/
	/* the measured interference power.										*/	
	if (average_interference != 0.0)
		op_stat_write (chnlid_ptr->ul_phy_chnl_shdls_ptr->avg_intfrnc_shdl_arr [UMTSC_NB_SIGN_CHNLS_PER_UE + chnlid_ptr->qos],
			10.0 * log10 (average_interference * 1000));

	/* Write the statistic Uplink Reception Power (dBm).  This records		*/
	/* instantaneous received power for a given packet.						*/
	tx_power 		= global_ue_tx_info[chnlid_ptr->ue_index].chnl_status[chnlid_ptr->channel].tx_power[chnlid_ptr->current_bin];
	best_rx_power 	= umts_support_pipeline_stage_best_rcvd_power_calc (chnlid_ptr->ue_index, cell_index, tx_power,
							UmtsC_Uplink);
	/*  Compensate for the orthogonality factor in CDMA.					*/
	best_rx_power 	= (1.0 - (1.0/(chnlid_ptr->proc_gain))) * best_rx_power;

	op_stat_write (chnlid_ptr->ul_phy_chnl_shdls_ptr->tx_power_shdl_arr [UMTSC_NB_SIGN_CHNLS_PER_UE + chnlid_ptr->qos], 
		10.0 * log10 (tx_power * 1000));
	op_stat_write (chnlid_ptr->ul_phy_chnl_shdls_ptr->rx_power_shdl_arr [UMTSC_NB_SIGN_CHNLS_PER_UE + chnlid_ptr->qos], 
		10.0 *log10 (best_rx_power * chnlid_ptr->proc_gain * 1000));

	FRET (average_interference);
	}

void
umts_support_pipeline_stage_node_b_long_term_power_control (int cell_index, Packet* pkptr, double interference, Boolean was_successful_reception)
	{
	UmtsT_Physical_Channel_Settings*	chnlid_ptr;
	int									ue_index;
	int									desired_ch;
	double								ebno_target_dB;
	int									do_not_drop;
	
	Boolean								changed_power	= OPC_FALSE;
	
	/** This function is called by EITHER the Node-B power pipeline **/
	/** stage OR the Node-B process when it has received a packet	**/
	/** from a repeater (via delivery).  It tries to do power 		**/
	/** control and records some Eb/No statistics.					**/
	FIN (umts_support_pipeline_stage_node_b_long_term_power_control (cell_index, pkptr, interference, was_successful_reception));
	
	op_pk_nfd_access (pkptr, "L1_channel_settings", &chnlid_ptr);

	/* Try to do power control.  May not get applied if there have been		*/
	/* duplicate versions of this current packet already received here.		*/
	changed_power = umts_support_pipeline_stage_power_control_try (pkptr, chnlid_ptr, cell_index, 
							UmtsC_Uplink, interference, was_successful_reception);

   	/* Update the physical channel target Eb/No statistic with the new		*/
	/* computed value.														*/
	do_not_drop = chnlid_ptr->do_not_drop;
	chnlid_ptr->changed_target_ebno	= OPC_FALSE;
	if (do_not_drop != 1 && changed_power == OPC_TRUE)
		{
		chnlid_ptr->changed_target_ebno	= OPC_TRUE;
	
		ue_index		= chnlid_ptr->ue_index;
		desired_ch		= chnlid_ptr->channel;
		ebno_target_dB	= global_ue_tx_info[ue_index].chnl_status[desired_ch].current_ebno_target_dB;
		
	   	if (Global_Sim_Eff_Mode == UMTSC_SIMEFF_NONE)
			{
			/* Adjust eb_no for errors due to short term power control that	*/
			/* has not been modeled (~1.8 dB).								*/
			chnlid_ptr->next_target_ebno = ebno_target_dB - 1.8;
			}
		else 
			{
			/* Adjust eb_no for errors due to power control that has not	*/
			/* been modeled (~3 dB).										*/
			chnlid_ptr->next_target_ebno = ebno_target_dB - 3.0;
			}
		}
	
	FOUT;
	}

void
umts_support_pipeline_stage_node_b_prev_power_maintain (int cell_index, Packet* pkptr)
	{
	UmtsT_Physical_Channel_Settings*	chnlid_ptr;
	double								tti;
	int									do_not_drop;
	int									desired_ch, prev_start_bin, start_bin, wrap_around_start_bin;
	int									ue_index;
	double								current_ebno_target_dB, current_tx_power;

	/** This function is called by EITHER the Node-B power pipeline **/
	/** stage OR the Node-B process when it has received a packet	**/
	/** from a repeater (via delivery).  It sets the transmission	**/
	/** characteristics of the next frame to match the current one.	**/
	FIN (umts_support_pipeline_stage_node_b_prev_power_maintain (cell_index, pkptr));
	
	op_pk_nfd_access (pkptr, "L1_channel_settings", &chnlid_ptr);
	ue_index			= chnlid_ptr->ue_index;
	desired_ch			= chnlid_ptr->channel;
	prev_start_bin		= chnlid_ptr->current_bin;
	tti					= chnlid_ptr->tti_msec;
	do_not_drop			= chnlid_ptr->do_not_drop;
	
	current_ebno_target_dB	= global_ue_tx_info[ue_index].chnl_status[desired_ch].current_ebno_target_dB;
	current_tx_power		= global_ue_tx_info[ue_index].chnl_status[desired_ch].current_tx_power;

	start_bin  = prev_start_bin + (int)(tti/10.0);
	if(start_bin < UMTSC_TX_MAX_BINS)
		{
		/* Do Nothing. This is fine	*/
		}
	else
		{	   
		wrap_around_start_bin	= start_bin - UMTSC_TX_MAX_BINS;
		start_bin				= wrap_around_start_bin;
		}

	umts_support_pipeline_stage_new_power_set (ue_index, cell_index, UmtsC_Uplink, current_ebno_target_dB, 
												current_tx_power, desired_ch, start_bin, tti);
	
   	/* Update the physical channel target Eb/No statistic with the new		*/
	/* target Eb/No value.													*/
	if (do_not_drop != 1)
		{
		op_stat_write (chnlid_ptr->ul_phy_chnl_shdls_ptr->target_ebno_shdl_arr [UMTSC_NB_SIGN_CHNLS_PER_UE + chnlid_ptr->qos],
			current_ebno_target_dB - 3.0);			
		}

	FOUT;
	}

double
umts_support_pipeline_stage_rcvd_power_calc (UmtsT_Physical_Channel_Settings* chnlid_ptr, int rcvr_index, double tx_power, UmtsT_Comm_Direction comm_dir,
											 Boolean rcvr_is_repeater, double* repeater_bkgnoise_raw_ptr)
	{
	double	rcvd_power = 0.0;

	char	error_str [256];
	
	/** This function is called by the pipeline stages to calculate **/
	/** received power of packets that may or may not travel through**/
	/** a repeater.  If the packet DOES go through a repeater, this	**/
	/** function needs to make sure that the transmission power of	**/
	/** the repeater was throttled so total transmissions through	**/
	/** the repeater are below MAX repeater power.  This affects	**/
	/** the received power of transmissions from the repeater.		**/
	/** Also returns raw background noise value from repeater.		**/
	FIN (umts_support_pipeline_stage_rcvd_power_calc (chnlid_ptr, rcvr_index, tx_power, comm_dir,
											 rcvr_is_repeater, repeater_bkgnoise_raw_ptr));

	/* Initialize repeater noise to 0.  (May not use repeater.)		*/
	*repeater_bkgnoise_raw_ptr = 0.0;
	
	/* If no repeater was in the middle, then handle like default.	*/
	if (chnlid_ptr->last_repeater_index == -1)
		{
		if (comm_dir == UmtsC_Uplink)
			{
			/* Uplink may have either repeater or Node-B as rcvr.	*/
			if (rcvr_is_repeater == OPC_TRUE)
				{
				/* UE to Repeater									*/
				rcvd_power = umts_support_rcvd_power_calc (
								chnlid_ptr->ue_index, rcvr_index, tx_power, 
								global_ue_to_repeater_connection, global_ue_to_repeater_gain);
				}
			else
				{
				/* UE to Node-B										*/
				rcvd_power = umts_support_rcvd_power_calc (
								chnlid_ptr->ue_index, rcvr_index, tx_power, 
								global_uplink_connection, global_uplink_gain);
				}
			}
		else
			{
			/* Downlink may NOT have repeater as rcvr, since there	*/
			/* are no pipeline stages between repeater and Node-B.	*/
			if (rcvr_is_repeater == OPC_TRUE)
				{
				/* Node-B to Repeater								*/
				/********************************************************/
				/* This should not happen, since pipeline stages are	*/
				/* not used between repeater and Node-B.				*/
				/********************************************************/
				sprintf (error_str, "Repeater (%s) thinks it is receiving from Node-B.",
						global_repeater_info[rcvr_index].repeater_node_name);
				op_sim_error (OPC_SIM_ERROR_ABORT,
						"Error reported from repeater pipeline stages.",
						error_str);
				}
			else
				{
				/* Node-B to UE										*/
				rcvd_power = umts_support_rcvd_power_calc (
								chnlid_ptr->node_b_index, rcvr_index, tx_power, 
								global_downlink_connection, global_downlink_gain);
				}
			}
		}
	/* If transmission went through a repeater, need to calculate	*/
	/* received power through repeater.								*/
	else
		{
		if (comm_dir == UmtsC_Uplink)
			{
			/* UE to Node-B via Repeater							*/
			/********************************************************/
			/* This should not happen, since pipeline stages are	*/
			/* not used between repeater and Node-B.				*/
			/********************************************************/
			sprintf (error_str, "Node-B thinks it is receiving from repeater: %s.",
					global_repeater_info[chnlid_ptr->last_repeater_index].repeater_node_name);
			op_sim_error (OPC_SIM_ERROR_ABORT,
						"Error reported from Node-B pipeline stages.",
						error_str);
			}
		else
			{
			/* Node-B to UE via Repeater							   */
			/* This may need to be throttled by some power_scale_factor*/
			/* if total downlink tx power at repeater exceeds max.	   */
			rcvd_power = umts_support_rcvd_power_through_repeater_calc (
							chnlid_ptr->node_b_index, rcvr_index, chnlid_ptr->last_repeater_index, 
							tx_power, comm_dir, repeater_bkgnoise_raw_ptr, OPC_NIL, OPC_NIL);
			}
		}
	
	FRET (rcvd_power);
	}

double
umts_support_pipeline_stage_tx_power_calc (int ue_index, int cell_index, int repeater_index, 
											double rcvd_power, UmtsT_Comm_Direction comm_dir, double snr_target)
	{
	double	tx_power;
	
	/** This function is called by the power pipeline stages to		**/
	/** calculate transmit power of packets that may or may not 	**/
	/** travel through a repeater.  This is used to adjust transmit **/
	/** power to match new Eb/No target numbers.					**/
	FIN (umts_support_pipeline_stage_tx_power_calc (ue_index, cell_index, repeater_index,
											rcvd_power, comm_dir, snr_target));
	
	/* If no repeater was in the middle, then handle like default.	*/
	if (repeater_index == -1)
		{
		if (comm_dir == UmtsC_Uplink)
			{
			/* UE to Node-B											*/
			tx_power = umts_support_tx_power_calc (
								ue_index, cell_index, rcvd_power, 
								global_uplink_connection, global_uplink_gain);
			}
		else
			{
			/* Node-B to UE											*/
			tx_power = umts_support_tx_power_calc (
								cell_index, ue_index, rcvd_power, 
								global_downlink_connection, global_downlink_gain);
			}
		}
	/* If transmission went through a repeater, need to calculate	*/
	/* power through repeater.										*/
	else
		{
		if (comm_dir == UmtsC_Uplink)
			{
			/* UE to Node-B via Repeater							*/
			tx_power = umts_support_tx_power_through_repeater_calc (
						ue_index, cell_index, repeater_index,
						rcvd_power, comm_dir, snr_target);
			}
		else
			{
			/* Node-B to UE via Repeater							*/
			tx_power = umts_support_tx_power_through_repeater_calc (
						cell_index, ue_index, repeater_index,
						rcvd_power, comm_dir, snr_target);
			}
		}
	
	FRET (tx_power);
	}

void
umts_support_pipeline_stage_power_control_apply (UmtsT_Physical_Channel_Settings* chnlid_ptr, int rcvr_index, 
							UmtsT_Comm_Direction comm_dir, double interference, Boolean got_successful_reception)
	{
	double							tti, proc_gain;
	int								do_not_drop;
	int								desired_ch, prev_start_bin, start_bin, wrap_around_start_bin;
	int								ue_index, cell_index;
	double							current_ebno_target_dB, next_ebno_target_dB;
	double							next_tx_power;

	/** This function is used to apply power control to the sender's**/
	/** transmission settings.  It changes the Eb/No target, 		**/
	/** determines what power the source needs to send at to meet 	**/
	/** this target, and sets the transmit power for the next set 	**/
	/** of frames appropriately.									**/
	FIN (umts_support_pipeline_stage_power_control_apply (chnlid_ptr, rcvr_index, 
							comm_dir, interference, got_successful_reception));

	/* Populate the local variables.								*/
	desired_ch	   = chnlid_ptr->channel;
	prev_start_bin = chnlid_ptr->current_bin;
	tti			   = chnlid_ptr->tti_msec;
	proc_gain 	   = chnlid_ptr->proc_gain;
	do_not_drop	   = chnlid_ptr->do_not_drop;

	if (comm_dir == UmtsC_Uplink)
		{
		ue_index	= chnlid_ptr->ue_index;
		cell_index	= rcvr_index;
		}
	else
		{
		cell_index	= chnlid_ptr->node_b_index;
		ue_index	= rcvr_index;
		}
	
	start_bin  = prev_start_bin + (int)(tti/10.0);
	if(start_bin < UMTSC_TX_MAX_BINS)
		{
		/* Do Nothing. This is fine.										*/
		}
	else
		{	   
		wrap_around_start_bin	= start_bin - UMTSC_TX_MAX_BINS;
		start_bin				= wrap_around_start_bin;
		}

	if (comm_dir == UmtsC_Uplink)
		{
		current_ebno_target_dB = 
			global_ue_tx_info[ue_index].chnl_status[desired_ch].current_ebno_target_dB;
		}
	else
		{
		current_ebno_target_dB = 
			global_node_b_tx_info[cell_index].chnl_status[desired_ch].current_ebno_target_dB;
		}

	/* If the block (this TTI) is in error, then the snr_target for this	*/
	/* transmitter has to be raised by "delta" dB.							*/
	/* If the block (this TTI) is not in error, then the snr_target for		*/
	/* this transmitter has to be lowered by "(1/nominal_fer)-1" dB.		*/
	/* These changes in the snr_targets will in-turn change the transmitted	*/
	/* power for the next TTI. Proper checks have to be implemented before	*/
	/* the power is increased or decreased									*/
	if (got_successful_reception == OPC_FALSE)
		{
		/* Packet is in Error. Need to increase ebno_target and tx power.	*/
		next_ebno_target_dB = current_ebno_target_dB + EB_NO_STEP_SIZE;
		}
	else
		{
		/* Packet reception is successful. We can decrease the target Eb/No	*/
		/* and the transmission power.										*/
		next_ebno_target_dB = current_ebno_target_dB - EB_NO_STEP_SIZE * chnlid_ptr->bler;
		}
	
	/* Find the BEST (i.e., lowest) tx power through all available			*/
	/* repeaters and directly from src to dest.								*/
	next_tx_power = umts_support_pipeline_stage_best_new_power_calc (ue_index, cell_index, 
						comm_dir, proc_gain, next_ebno_target_dB, interference);
		
	/* Check whether increasing the target (and the tx_power) is not		*/
	/* crossing the total limits											*/
	if (comm_dir == UmtsC_Uplink)
		{
		if (got_successful_reception == OPC_FALSE)
			next_tx_power = umts_global_ue_power_limit_check (ue_index, next_tx_power, chnlid_ptr->channel, &next_ebno_target_dB);
		else
			next_tx_power = umts_global_ue_power_limit_check (ue_index, next_tx_power, chnlid_ptr->channel, OPC_NIL);
		}
	else
		{
		if (got_successful_reception == OPC_FALSE)
			next_tx_power = umts_global_node_b_power_limit_check (cell_index, next_tx_power, chnlid_ptr->channel, &next_ebno_target_dB);
		else
			next_tx_power = umts_global_node_b_power_limit_check (cell_index, next_tx_power, chnlid_ptr->channel, OPC_NIL);
		}
	
	/* Set the power														*/
	umts_support_pipeline_stage_new_power_set (ue_index, cell_index, comm_dir, next_ebno_target_dB, next_tx_power, 
						desired_ch, start_bin, tti);
	
	FOUT;
	}

void
umts_support_pipeline_stage_power_control_readjust (UmtsT_Physical_Channel_Settings* chnlid_ptr, int rcvr_index, 
							UmtsT_Comm_Direction comm_dir, double interference)
	{
	double	current_ebno_target_dB;
	int		desired_ch;
	int		ue_index, cell_index;

	/** This function is used to readjust the sender's transmission	**/
	/** settings and reapply power control.  It is called when a 	**/
	/** duplicate packet is	successfully received where an earlier 	**/
	/**	version of the same packet failed and caused power settings **/
	/** to change.													**/
	FIN (umts_support_pipeline_stage_power_control_readjust (chnlid_ptr, rcvr_index, 
							comm_dir, interference));

	/* Populate the local variables.								*/
	desired_ch	   = chnlid_ptr->channel;

	if (comm_dir == UmtsC_Uplink)
		{
		ue_index	= chnlid_ptr->ue_index;
		cell_index	= rcvr_index;
		}
	else
		{
		cell_index	= chnlid_ptr->node_b_index;
		ue_index	= rcvr_index;
		}
	
	/* First undo change to Eb/No caused by failed packet.			*/
	if (comm_dir == UmtsC_Uplink)
		{
		current_ebno_target_dB = 
			global_ue_tx_info[ue_index].chnl_status[desired_ch].current_ebno_target_dB;
		
		global_ue_tx_info[ue_index].chnl_status[desired_ch].current_ebno_target_dB = current_ebno_target_dB - EB_NO_STEP_SIZE;
		}
	else
		{
		current_ebno_target_dB = 
			global_node_b_tx_info[cell_index].chnl_status[desired_ch].current_ebno_target_dB;
		
		global_node_b_tx_info[cell_index].chnl_status[desired_ch].current_ebno_target_dB = current_ebno_target_dB - EB_NO_STEP_SIZE;
		}

	/* Then calculate new power values and overwrite the old ones.	*/
	umts_support_pipeline_stage_power_control_apply (chnlid_ptr, rcvr_index, comm_dir, interference, OPC_TRUE);
	
	FOUT;
	}

Boolean
umts_support_pipeline_stage_power_control_try (Packet* pkptr, UmtsT_Physical_Channel_Settings* chnlid_ptr, int rcvr_index, 
							UmtsT_Comm_Direction comm_dir, double interference, Boolean got_successful_reception)
	{
	UmtsT_Duplicate_Packet_Info*	duplicate_pk_info_ptr	= OPC_NIL;
	Boolean							changed_power			= OPC_FALSE;

	/** This function is called by the error pipeline stages to		**/
	/** try to do power control.  If duplicates of the given packet	**/
	/** have already been received, then power control for this		**/
	/** packet has already been done and should only be changed if	**/
	/** this packet was received successfully and the other were	**/
	/** not.  If this is the first instance, then power control is	**/
	/** calculated and applied to the transmitter by default.		**/
	/** Returns TRUE only if the power was changed.					**/
	FIN (umts_support_pipeline_stage_power_control_try (pkptr, chnlid_ptr, rcvr_index, 
							comm_dir, interference, got_successful_reception));
	
	/* IF this is a duplicate packet...										*/
	/* Only do power control if this packet was the first to be received	*/
	/* successfully and all of the other duplicate packets failed.			*/
	duplicate_pk_info_ptr = umts_support_duplicate_packet_info_find (rcvr_index, comm_dir, pkptr);
	if (duplicate_pk_info_ptr != OPC_NIL)
		{
		/* A copy of this packet has already been received here.			*/
		
		/* If this is the first copy to be received successfully, need to	*/
		/* UNDO the power calculation from previous bad reception and		*/
		/* recalculate power control (done with single call below).			*/
		if (duplicate_pk_info_ptr->was_successful == OPC_FALSE &&
			got_successful_reception == OPC_TRUE)
			{
			umts_support_pipeline_stage_power_control_readjust (chnlid_ptr, rcvr_index, 
													comm_dir, interference);
			changed_power = OPC_TRUE;
			}					
		/* Otherwise, do not recalculate power control.						*/
		else
			{
			changed_power = OPC_FALSE;
			}
		}
	else
		{
		/* This is the first copy of this packet, so do power control.		*/
		umts_support_pipeline_stage_power_control_apply (chnlid_ptr, rcvr_index, comm_dir, 
													interference, got_successful_reception);
		changed_power = OPC_TRUE;
		}
	
	FRET (changed_power);
	}

double
umts_support_pipeline_stage_best_new_power_calc (int ue_index, int cell_index, UmtsT_Comm_Direction comm_dir, double proc_gain, double next_ebno_target_dB,
							double interference)
	{
	double 	new_ebno_target_linear;
	double	new_snr_target_linear;
	double	desired_rcvd_power;
	
	double	new_tx_power, tmp_tx_power;

	int		i, repeater_index;
	
	/** This function steps through all valid paths from src to dest (direct**/
	/** and through repeaters) and finds the best (i.e., lowest) tx power	**/
	/** yielded by any of the paths.  This is the tx power that will be		**/
	/** set as part of power control.  Returns this tx power.				**/
	FIN (umts_support_pipeline_stage_best_new_power_calc (ue_index, cell_index, comm_dir, proc_gain, next_ebno_target_dB, 
							interference));

	/* Convert the new_target to linear scale								*/
	new_ebno_target_linear = pow (10.0, next_ebno_target_dB/10.0);

	/* Convert the ebno_target to snr_target								*/
	new_snr_target_linear = new_ebno_target_linear / proc_gain;

	/* Assign new power as the product of interference and the target		*/
	desired_rcvd_power = interference * new_snr_target_linear;

	/* Compensate for the despreading loss that will occur at the receiver	*/
	desired_rcvd_power = (desired_rcvd_power / (1.0 - (1.0/proc_gain)));

	/* Calculate tx power for direct path between UE and Node-B.			*/
	/* Compensate for path loss, shadow fading loss, and antenna gains.		*/
	repeater_index = -1;
	new_tx_power = umts_support_pipeline_stage_tx_power_calc (ue_index, cell_index, repeater_index, desired_rcvd_power, comm_dir, new_snr_target_linear);
	
	/* Calculate tx power for paths through available repeaters, see if		*/
	/* any repeater yields a lower required  tx power.						*/
	if (global_repeater_count > 0)
		{
		for (i = 0; i < global_repeaters_per_nodeb_cell[cell_index].num_associated_repeaters; i++)
			{
			repeater_index = global_repeaters_per_nodeb_cell[cell_index].associated_repeater_indices[i];
		
			/* Calculate tx power for path between UE and Node-B via repeater.	*/
			tmp_tx_power = umts_support_pipeline_stage_tx_power_calc (ue_index, cell_index, repeater_index, desired_rcvd_power, comm_dir, new_snr_target_linear);

			/* If the required tx power through the repeater is lower, use it.	*/
			if (tmp_tx_power < new_tx_power)
				new_tx_power = tmp_tx_power;
			}
		}

	FRET (new_tx_power);
	}

void
umts_support_pipeline_stage_new_power_set (int ue_index, int cell_index, UmtsT_Comm_Direction comm_dir, double ebno, double tx_power, 
							int channel_index, int start_bin, double tti)

	{
	UmtsT_Global_Tx_Info*	tx_info_ptr	= OPC_NIL;
	int 					b, end_bin, temp_end_bin, wrap_around_end_bin;

	/** This function applies the passed transmission parameters to the		**/
	/** appropriate transmission info struct.  It is called during power	**/
	/** control in order to update the Eb/No and power settings.			**/
	FIN (umts_support_pipeline_stage_new_power_set (ue_index, cell_index, comm_dir, ebno, tx_power, 
							channel_index, start_bin, tti));

	/* Grab the proper global transmitter information.						*/
	if (comm_dir == UmtsC_Uplink)
		tx_info_ptr = global_ue_tx_info + ue_index;
	else
		tx_info_ptr = global_node_b_tx_info + cell_index;
		
	/* Set the channel-wide fields.											*/
	tx_info_ptr->chnl_status[channel_index].currently_active		= 1;
	tx_info_ptr->chnl_status[channel_index].current_ebno_target_dB 	= ebno;
	tx_info_ptr->chnl_status[channel_index].current_tx_power		= tx_power;

	/* Set the power in the bins for the next set of frames.				*/
	end_bin  = start_bin + (int) (tti/10.0);
	if (end_bin < UMTSC_TX_MAX_BINS)
		{
		for (b = start_bin; b < end_bin; b++)
			tx_info_ptr->chnl_status[channel_index].tx_power[b] 	= tx_power;
		}
	else
		{	   
		temp_end_bin = UMTSC_TX_MAX_BINS;
		wrap_around_end_bin = end_bin - UMTSC_TX_MAX_BINS;

		for (b = start_bin; b < temp_end_bin; b++)
			tx_info_ptr->chnl_status[channel_index].tx_power[b] 	= tx_power;

		for (b = 0; b < wrap_around_end_bin; b++)
			tx_info_ptr->chnl_status[channel_index].tx_power[b] 	= tx_power;
		}
	
	FOUT;
	}

double
umts_support_pipeline_stage_best_rcvd_power_calc (int ue_index, int cell_index, double tx_power,
							UmtsT_Comm_Direction comm_dir)
	{
	double				best_rx_power, tmp_rx_power;
	int					src_index, dest_index;
	Global_Connection*	global_conn_ptr = OPC_NIL;
	Global_Gain*		global_gain_ptr	= OPC_NIL;
	int					i, repeater_index;
	
	/** This function steps through all valid paths from src to dest (direct**/
	/** and through repeaters) and finds the best (i.e., highest) rx power	**/
	/** yielded by any of the paths.  This is the rx power that will be		**/
	/** written to the uplink reception power stat.  Returns this rx power.	**/
	FIN (umts_support_pipeline_stage_best_rcvd_power_calc (ue_index, cell_index, tx_power,
							comm_dir));

	/* Determine source and destination indices.							*/
	if (comm_dir == UmtsC_Uplink)
		{
		src_index 	= ue_index;
		dest_index	= cell_index;
		
		global_conn_ptr = global_uplink_connection;
		global_gain_ptr = global_uplink_gain;
		}
	else
		{
		src_index	= cell_index;
		dest_index	= ue_index;

		global_conn_ptr = global_downlink_connection;
		global_gain_ptr = global_downlink_gain;
		}
	
	/* Calculate rx power for direct path between UE and Node-B.			*/
	best_rx_power 	= umts_support_rcvd_power_calc (src_index, dest_index, tx_power, 
						global_conn_ptr, global_gain_ptr);
	
	/* Calculate rx power for paths through available repeaters, see if		*/
	/* any repeater yields a higher rx power.								*/
	if (global_repeater_count > 0)
		{
		for (i = 0; i < global_repeaters_per_nodeb_cell[cell_index].num_associated_repeaters; i++)
			{
			repeater_index = global_repeaters_per_nodeb_cell[cell_index].associated_repeater_indices[i];
			
			/* If concerned with the uplink direction, disqualify repeaters	*/
			/* that use fiber link to donor Node-B.							*/
			if (comm_dir == UmtsC_Uplink && global_repeater_info[repeater_index].donor_nodeb_connection_type == UmtsC_Repeater_Conn_Fiber)
				continue;
		
			/* Calculate rx power for path between src and dest via repeater.*/
			tmp_rx_power = umts_support_rcvd_power_through_repeater_calc (src_index, dest_index, repeater_index, tx_power, comm_dir,
												OPC_NIL, OPC_NIL, OPC_NIL);

			/* Throttle the value if needed (i.e., if repeater is sending	*/
			/* on uplink at max uplink tx power).							*/
			if (comm_dir == UmtsC_Uplink)
				{
				/* Only apply scale factor if cached value is recent.  If it */
				/* is old, this means repeater hasn't seen a packet recently.*/
				if (umts_support_repeater_power_cache_valid_check (repeater_index, UmtsC_Uplink, op_sim_time ()) == OPC_TRUE)
					{
					tmp_rx_power *= global_repeater_info[repeater_index].last_uplink_power_scale_factor;
					}
				}
			else
				{
				/* Only apply scale factor if cached value is recent.  If it */
				/* is old, this means repeater hasn't seen a packet recently.*/
				if (umts_support_repeater_power_cache_valid_check (repeater_index, UmtsC_Downlink, op_sim_time ()) == OPC_TRUE)
					{
					tmp_rx_power *= global_repeater_info[repeater_index].last_downlink_power_scale_factor;
					}
				}

			/* If this rx power through the repeater is higher, use it.		*/
			if (tmp_rx_power > best_rx_power)
				best_rx_power = tmp_rx_power;
			}
		}
		
	FRET (best_rx_power);
	}

void
umts_support_repeater_uplink_power_update (int repeater_index, double start_time, double end_time)
	{
	double	total_repeater_rcvd_power;
	double	total_repeater_tx_power;
	double	repeater_rcvd_power_from_ue;
	double	repeater_tx_power_from_ue;
	double	repeater_rcvd_power;
	double	repeater_tx_power;
	
	int		src_index, dest_index, curr_ch;
	
	double	tx_power;
	double	power_scale_factor;
	
	/** This function updates the uplink power information in given			**/
	/** repeater's global info.  Needs to be called at Node-B before		**/
	/** calculating uplink repeater interference, so the most up-to-date	**/
	/** values can be used.  If this is only called by repeater, then there	**/
	/** may be cases of underestimating uplink interference if the desired	**/
	/** sender is closer to the Node-B than the interfering sender is to	**/
	/** the repeater.														**/
	FIN (umts_support_repeater_uplink_power_update (repeater_index, start_time, end_time));

	/* Only calculate if global initializations done.						*/
	if (Global_initializations_done == OPC_FALSE)
		FOUT;

	/* Use tx information from each UE to calculate uplink received and 	*/
	/* transmitted power at repeater.										*/
	total_repeater_rcvd_power	= 0.0;
	total_repeater_tx_power		= 0.0;
	for (src_index = 0; src_index < global_ue_count; src_index++)
		{
		/* Store repeater power from each UE separately.	*/
		repeater_rcvd_power_from_ue	= 0.0;
		repeater_tx_power_from_ue 	= 0.0;
		
		/* Do not need to calculate received power at cell.	*/
		dest_index 	= -1;
		
		/* Go over the list of active channels of current UE.*/
		for (curr_ch = 0; curr_ch <= global_ue_tx_info[src_index].max_active_ch_index; curr_ch++)
			{
			if (global_ue_tx_info[src_index].chnl_status[curr_ch].currently_active == 1)
				{
				/* Grab current instantaneous transmit power.	*/
				tx_power = global_ue_tx_info[src_index].chnl_status[curr_ch].current_tx_power;

				/* Use this UE tx power to calculate power		*/
				/* received and transmitted at repeater.		*/
				umts_support_rcvd_power_through_repeater_calc (src_index, dest_index, repeater_index, tx_power, UmtsC_Uplink,
												OPC_NIL, &repeater_rcvd_power, &repeater_tx_power);
			
				total_repeater_rcvd_power 	+= repeater_rcvd_power;
				total_repeater_tx_power		+= repeater_tx_power;

				repeater_rcvd_power_from_ue	+= repeater_rcvd_power;
				repeater_tx_power_from_ue	+= repeater_tx_power;
				}
			}

		/* If using fiber link to donor Node-B, transmit power	*/
		/* in the uplink at the repeater should be set to 0.	*/
		if (global_repeater_info[repeater_index].donor_nodeb_connection_type == UmtsC_Repeater_Conn_Fiber)
			{
			total_repeater_tx_power 	= 0.0;
			repeater_tx_power_from_ue	= 0.0;
			}
	
		/* This is used for uplink interference to isolate		*/
		/* power from individual UEs.							*/
		global_repeater_info[repeater_index].total_uplink_rcvd_power_per_ue[src_index] 	= repeater_rcvd_power_from_ue;
		global_repeater_info[repeater_index].total_uplink_tx_power_per_ue[src_index] 	= repeater_tx_power_from_ue;
		}

	/* Throttle transmit power to max supported by repeater.	*/
	if (total_repeater_tx_power > global_repeater_info[repeater_index].max_uplink_power)
		{
		power_scale_factor = global_repeater_info[repeater_index].max_uplink_power / total_repeater_tx_power;

		/* Throttle total repeater tx power.					*/
		total_repeater_tx_power = global_repeater_info[repeater_index].max_uplink_power;

		/* Throttle tx power from each UE individually too.		*/
		for (src_index = 0; src_index < global_ue_count; src_index++)
			{
			global_repeater_info[repeater_index].total_uplink_tx_power_per_ue[src_index] *= power_scale_factor;
			}
		}
	else
		{
		power_scale_factor = 1.0;
		}

	/* Cache tx power and scale factor information for use	*/
	/* when calculating interference at destination.		*/
	global_repeater_info[repeater_index].last_uplink_power_scale_factor 	= power_scale_factor;
	global_repeater_info[repeater_index].last_uplink_power_update_time 		= op_sim_time ();
	global_repeater_info[repeater_index].total_uplink_rcvd_power 			= total_repeater_rcvd_power;
	global_repeater_info[repeater_index].total_uplink_tx_power 				= total_repeater_tx_power;

	FOUT;
	}

double
umts_tx_info_max_overlap_power_get (UmtsT_Global_Tx_Info* global_tx_info, int src_index, int curr_ch, double start_time, double end_time)
	{
	double					max_tx_power	= 0.0;

	UmtsT_Tx_Chnl_Status* 	chnl_status_ptr	= OPC_NIL;
	int						bin_index;
	double					bin_start_time, bin_end_time;
	double					tmp_tx_power;
	
	FIN (umts_tx_info_max_overlap_power_get (global_tx_info, src_index, curr_ch, start_time, end_time));
	
	/* Get channel status of current channel.				*/
	chnl_status_ptr = &(global_tx_info[src_index].chnl_status[curr_ch]);

	/* Step through bins and find highest overlapping tx power.*/
	max_tx_power = 0.0;
	for (bin_index = 0; bin_index < UMTSC_TX_MAX_BINS; bin_index++)
		{
		bin_start_time 	= chnl_status_ptr->start[bin_index];
		bin_end_time 	= bin_start_time + UMTSC_FRAME_LENGTH;

		/* This checks if bin overlaps with passed interval.*/
		if (start_time < bin_end_time && end_time > bin_start_time)
			{
			/* If overlap, update max tx power if this		*/
			/* bin's tx power is greater than current max.	*/
			tmp_tx_power = chnl_status_ptr->tx_power[bin_index];
			if (tmp_tx_power > max_tx_power)
				max_tx_power = tmp_tx_power;
			}
		}
	
	FRET (max_tx_power);
	}

Boolean
umts_support_duplicate_packet_handle (Packet* pkptr, int rcvr_index, UmtsT_Comm_Direction comm_dir, int spread_code, double inoise, Boolean was_successful)
	{
	Boolean							drop_duplicate			= OPC_FALSE;

	UmtsT_Duplicate_Packet_Info* 	duplicate_pk_info_ptr	= OPC_NIL;
	Boolean							overwrote_old_entry		= OPC_FALSE;
	UmtsT_Duplicate_Packet_Stats	stats_info;
	int								base_spread_code;
	
	/** This function enters the packet information into the duplicates		**/
	/** log.  If a previous packet has expired, this function retrieves		**/
	/** the statistic values for the previous packet and writes them.		**/
	FIN (umts_support_duplicate_packet_handle (pkptr, rcvr_index, comm_dir, spread_code, inoise, was_successful));
	
	/* If a duplicate of this packet was already received successfully,		*/	
	/* then this copy should be dropped, even if it is successful.			*/	
	duplicate_pk_info_ptr = umts_support_duplicate_packet_info_find (rcvr_index, comm_dir, pkptr);
	if (duplicate_pk_info_ptr != OPC_NIL &&
		duplicate_pk_info_ptr->was_successful == OPC_TRUE)
		{
		drop_duplicate = OPC_TRUE;
		}
	else
		{
		drop_duplicate = OPC_FALSE;
		}

	/* Add packet information to duplicate table.						*/
	overwrote_old_entry = umts_support_duplicate_packet_add (rcvr_index, comm_dir, pkptr, was_successful, inoise,
								&stats_info);
	
	/* If an old entry was overwritten, need to write its statistics.	*/
	if (overwrote_old_entry == OPC_TRUE)
		{
		/* Update Uplink stats.											*/
		if (comm_dir == UmtsC_Uplink)
			{
			/* Update the physical channel actual Eb/No statistic with 	*/
			/* the measured value.										*/
			base_spread_code = (spread_code) % UMTSC_NUM_SPREAD_CODES;
			if (base_spread_code >= UMTSC_NB_RACH_CHNLS && base_spread_code != UMTSC_PRE_RACH_SPREAD_CODE)
				{
				op_stat_write (stats_info.max_actual_ebno_stathndl, stats_info.max_actual_ebno);
				op_stat_write (stats_info.min_target_ebno_stathndl, stats_info.min_target_ebno);
				}
			}
		}
	
	FRET (drop_duplicate);
	}

UmtsT_Duplicate_Packets_Log*
umts_support_duplicate_packet_log_array_init (int num_entries)
	{
	UmtsT_Duplicate_Packets_Log*	duplicate_pks_log_ptr	= OPC_NIL;
	int 							log_index, spread_code;

	/** Generic function to initialize array of duplicate packet	**/
	/** log information.											**/
	FIN (umts_support_duplicate_packet_log_array_init (num_entries));

	duplicate_pks_log_ptr = (UmtsT_Duplicate_Packets_Log*)
		op_prg_mem_alloc (num_entries * sizeof (UmtsT_Duplicate_Packets_Log));

	for (log_index = 0; log_index < num_entries; log_index++)
		{
		/* Initialize list entries to OPC_NIL.  Create as needed.	*/
		for (spread_code = 0; spread_code < UMTSC_NUM_SPREAD_CODES; spread_code++)
			{
			duplicate_pks_log_ptr[log_index].duplicate_pk_array[spread_code] = OPC_NIL;
			}
		}
	
	FRET (duplicate_pks_log_ptr);
	}

void
umts_support_duplicate_packet_structs_init (void)
	{
	/** This function initializes the arrays that hold duplicate	**/
	/** packet information for all UEs and Node-B cells.			**/
	FIN (umts_support_duplicate_packet_structs_init ());

	if (Global_Duplicate_Packet_Initializations_done == OPC_FALSE)
		{
		global_ue_duplicate_pks_logs = 
			umts_support_duplicate_packet_log_array_init (global_ue_count);
		global_nodeb_duplicate_pks_logs = 
			umts_support_duplicate_packet_log_array_init (global_cell_count);

		Global_Duplicate_Packet_Initializations_done = OPC_TRUE;
		}
	
	FOUT;
	}

Boolean
umts_support_duplicate_packet_add (int rcvr_index, UmtsT_Comm_Direction comm_dir, Packet* pkptr, Boolean was_successful, double interference,
							UmtsT_Duplicate_Packet_Stats* stats_info_ptr)
	{
	UmtsT_Physical_Channel_Settings*	chnlid_ptr					= OPC_NIL;
	int									base_spread_code;
	int									cell_index;
	
	UmtsT_Duplicate_Packets_Log*		log_array_ptr				= OPC_NIL;
	UmtsT_Duplicate_Packet_Info*		duplicate_pk_info_ptr		= OPC_NIL;
	UmtsT_Duplicate_Packet_Info*		tmp_duplicate_pk_info_ptr	= OPC_NIL;

	List*								pk_info_lptr;
	int									pk_index;
	
	Boolean								overwrote_old_entry			= OPC_FALSE;
	
	/** This function puts information about the passed packet		**/
	/** into the global duplicate packet log.						**/
	FIN (umts_support_duplicate_packet_add (rcvr_index, comm_dir, pkptr, was_successful, interference,
							stats_info_ptr));

	/* Initialize the duplicate packet tables if needed.			*/
	if (Global_Duplicate_Packet_Initializations_done == OPC_FALSE)
		{
		umts_support_duplicate_packet_structs_init ();

		Global_Duplicate_Packet_Initializations_done = OPC_TRUE;
		}
	
	op_pk_nfd_access (pkptr, "L1_channel_settings", &chnlid_ptr);

	/* See if the entry already exists for this packet.				*/
	duplicate_pk_info_ptr = umts_support_duplicate_packet_info_find (rcvr_index, comm_dir, pkptr);
	if (duplicate_pk_info_ptr != OPC_NIL)
		{
		/* Update existing duplicate packet info.					*/
		/* Only update success if it goes from NO to YES.			*/
		if (duplicate_pk_info_ptr->was_successful == OPC_FALSE)
			{
			duplicate_pk_info_ptr->was_successful = was_successful;
			}
		
		/* Update statistics caches, if appropriate.				*/
		/*  Only update ACTUAL EB/NO stat if new value is HIGHER.	*/
		if (chnlid_ptr->actual_ebno > duplicate_pk_info_ptr->stats_info.max_actual_ebno)
			duplicate_pk_info_ptr->stats_info.max_actual_ebno = chnlid_ptr->actual_ebno;
		/*  Only update TARGET EB/NO stat if new value is LOWER.	*/
		if (chnlid_ptr->changed_target_ebno == OPC_TRUE &&
			chnlid_ptr->next_target_ebno < duplicate_pk_info_ptr->stats_info.min_target_ebno)
			duplicate_pk_info_ptr->stats_info.min_target_ebno = chnlid_ptr->next_target_ebno;
		}
	else
		{
		/* Create new duplicate packet info entry for this packet.	*/

		/* Pick the array with the proper receiver type.			*/
		if (comm_dir == UmtsC_Uplink)
			log_array_ptr = global_nodeb_duplicate_pks_logs;
		else
			log_array_ptr = global_ue_duplicate_pks_logs;

		/* Determine base spread code. (Convert received spread code	*/
		/* to one in the range [0, UMTSC_SPREAD_CODE_MAX).)				*/
		base_spread_code 	= (chnlid_ptr->spread_code) % UMTSC_NUM_SPREAD_CODES;

		/* Determine cell index (used to distinguish identical base		*/
		/* spread codes during soft handover).							*/
		cell_index 			= (chnlid_ptr->spread_code) / UMTSC_NUM_SPREAD_CODES;
		
		/* Pick the list corresponding to this base spread code.		*/
		pk_info_lptr = log_array_ptr[rcvr_index].duplicate_pk_array[base_spread_code];
		
		/* Find the existing entry to overwrite, if it exists.			*/
		if (pk_info_lptr == OPC_NIL)
			{
			pk_info_lptr = op_prg_list_create ();
			log_array_ptr[rcvr_index].duplicate_pk_array[base_spread_code] = pk_info_lptr;
			}
		duplicate_pk_info_ptr = OPC_NIL;
		for (pk_index = 0; pk_index < op_prg_list_size (pk_info_lptr); pk_index++)
			{
			tmp_duplicate_pk_info_ptr = (UmtsT_Duplicate_Packet_Info*)
				op_prg_list_access (pk_info_lptr, pk_index);
			
			if (tmp_duplicate_pk_info_ptr->cell_index == cell_index)
				{
				duplicate_pk_info_ptr = tmp_duplicate_pk_info_ptr;
				break;
				}
			}
		
		/* If no entry was found, create a new one.						*/
		if (duplicate_pk_info_ptr == OPC_NIL)
			{
			duplicate_pk_info_ptr = (UmtsT_Duplicate_Packet_Info*)
				op_prg_mem_alloc (sizeof (UmtsT_Duplicate_Packet_Info));
			op_prg_list_insert (pk_info_lptr, duplicate_pk_info_ptr, OPC_LISTPOS_HEAD);
			}
		/* If an old entry is getting overwritten, pass statistic info	*/
		/* to user, so user can write to them.							*/
		else
			{
			if (stats_info_ptr != OPC_NIL)
				*stats_info_ptr = duplicate_pk_info_ptr->stats_info;
			
			overwrote_old_entry = OPC_TRUE;
			}
		
		/* Overwrite the current entry.									*/
		duplicate_pk_info_ptr->spread_code 		= base_spread_code;
		duplicate_pk_info_ptr->cell_index 		= cell_index;
		duplicate_pk_info_ptr->pk_tree_id 		= op_pk_tree_id (pkptr);
		duplicate_pk_info_ptr->current_bin 		= chnlid_ptr->current_bin;
		duplicate_pk_info_ptr->was_successful 	= was_successful;
		/*  CACHE this so later duplicates can use it.					*/
		duplicate_pk_info_ptr->interference 	= interference;
		
		/* Make sure stats information is initialized.					*/
		duplicate_pk_info_ptr->stats_info.max_actual_ebno = chnlid_ptr->actual_ebno;
		duplicate_pk_info_ptr->stats_info.min_target_ebno = chnlid_ptr->next_target_ebno;
		if (comm_dir == UmtsC_Uplink)
			{
			if (base_spread_code >= UMTSC_NB_RACH_CHNLS && base_spread_code != UMTSC_PRE_RACH_SPREAD_CODE)
				{
				duplicate_pk_info_ptr->stats_info.max_actual_ebno_stathndl = 
					chnlid_ptr->ul_phy_chnl_shdls_ptr->actual_ebno_shdl_arr [UMTSC_NB_SIGN_CHNLS_PER_UE + chnlid_ptr->qos];
				duplicate_pk_info_ptr->stats_info.min_target_ebno_stathndl =
					chnlid_ptr->ul_phy_chnl_shdls_ptr->target_ebno_shdl_arr [UMTSC_NB_SIGN_CHNLS_PER_UE + chnlid_ptr->qos]; 
				}
			}
		}

	FRET (overwrote_old_entry);
	}

UmtsT_Duplicate_Packet_Info*
umts_support_duplicate_packet_info_find (int rcvr_index, UmtsT_Comm_Direction comm_dir, Packet* pkptr)
	{
	UmtsT_Physical_Channel_Settings*	chnlid_ptr				= OPC_NIL;
	int									base_spread_code;
	int									cell_index;
	
	UmtsT_Duplicate_Packets_Log*		log_array_ptr			= OPC_NIL;
	UmtsT_Duplicate_Packet_Info*		duplicate_pk_info_ptr	= OPC_NIL;

	List*								pk_info_lptr;
	int									pk_index;
	UmtsT_Duplicate_Packet_Info*		tmp_pk_info_ptr			= OPC_NIL;
	
	/** This function tries to find the duplicate info associated 	**/
	/** with a given packet.  If this is the first such packet, it	**/
	/** returns OPC_NIL.											**/
	FIN (umts_support_duplicate_packet_info_find (rcvr_index, comm_dir, pkptr));

	if (Global_Duplicate_Packet_Initializations_done == OPC_TRUE)
		{
		/* Pick the array with the proper receiver type.				*/
		if (comm_dir == UmtsC_Uplink)
			log_array_ptr = global_nodeb_duplicate_pks_logs;
		else
			log_array_ptr = global_ue_duplicate_pks_logs;
		
		op_pk_nfd_access (pkptr, "L1_channel_settings", &chnlid_ptr);

		/* Determine base spread code. (Convert received spread code	*/
		/* to one in the range [0, UMTSC_SPREAD_CODE_MAX).)				*/
		base_spread_code 	= (chnlid_ptr->spread_code) % UMTSC_NUM_SPREAD_CODES;

		/* Determine cell index (used to distinguish identical base		*/
		/* spread codes during soft handover).							*/
		cell_index 			= (chnlid_ptr->spread_code) / UMTSC_NUM_SPREAD_CODES;

		/* Get the list of duplicate packets for this base spread code.	*/
		pk_info_lptr = log_array_ptr[rcvr_index].duplicate_pk_array[base_spread_code];
		if (pk_info_lptr != OPC_NIL)
			{
			/* Find the entry that matches this cell index.  In soft	*/
			/* handover, packets from different cells could have same	*/
			/* base spread code.										*/
			for (pk_index = 0; pk_index < op_prg_list_size (pk_info_lptr); pk_index++)
				{
				tmp_pk_info_ptr = (UmtsT_Duplicate_Packet_Info*)
					op_prg_list_access (pk_info_lptr, pk_index);
				
				if (tmp_pk_info_ptr->cell_index == cell_index)
					{
					duplicate_pk_info_ptr = tmp_pk_info_ptr;
					break;
					}
				}
			
			/* Check this cell's entry to see if this packet matches.	*/
			if (duplicate_pk_info_ptr != OPC_NIL)
				{
				/* Duplicate packets have the same tree ID, the same current*/
				/* bin, and the same spreading code.  This current bin is 	*/
				/* needed to distinguish unwanted duplicate packets (created*/
				/* by pipeline stages) from retransmitted packets (created 	*/
				/* by endpoints).											*/
				if (duplicate_pk_info_ptr->pk_tree_id  == op_pk_tree_id (pkptr) &&
					duplicate_pk_info_ptr->current_bin == chnlid_ptr->current_bin)
					{
					/* It is a MATCH.									*/
					}
				else
					{
					duplicate_pk_info_ptr = OPC_NIL;
					}
				}
			}
		}
	
	FRET (duplicate_pk_info_ptr);
	}

Boolean
umts_support_duplicate_packets_check (Packet* pkptr1, Packet* pkptr2)
	{
	Boolean	are_duplicates	= OPC_FALSE;

	/** This function checks whether or not two passed packets are	 **/
	/** duplicates.  Duplicates can occur when repeaters are in		 **/
	/** the network, copying and transmitting downlink packets.		 **/
	/** Only need to check tree IDs, since these packets are known	 **/
	/** to be at the same place at the same time when this is called.**/
	FIN (umts_support_duplicate_packets_check (pkptr1, pkptr2));

	/* Since duplicates are made by copying packets at the repeater,*/
	/* check if the packets have the same tree ID.					*/
	if (op_pk_tree_id (pkptr1) == op_pk_tree_id (pkptr2))
		are_duplicates = OPC_TRUE;
	else
		are_duplicates = OPC_FALSE;
	
	FRET (are_duplicates);
	}

double
umts_utran_dra_power_interf_power_get (int iU, int iC, int iB, int utran_index)
	{
	double	tx_power;
	double	rcvd_interference;

	/** Function to get the received power of the interferer Code	**/
	/** derived from this file.                         			**/
	FIN (umts_utran_dra_power_interf_power_get (iU, iC, iB, utran_index));
	
	/* Get Tx power of interferer for that bin						*/
	tx_power = global_ue_tx_info[iU].chnl_status[iC].tx_power[iB];

	/* Calculate received power (which will be interference)		*/
	rcvd_interference = umts_support_rcvd_power_calc (iU, utran_index, tx_power, 
							global_uplink_connection, global_uplink_gain);
	
	FRET (rcvd_interference);
	}

double
umts_global_node_b_initial_interference_calc (int cell_index, double noise_figure)
	{
	double	bkg_noise;
	
	/** This function calculates the initial interference that 		**/
	/** should be used for this Node-B								**/	
	FIN (umts_global_node_b_initial_interference_calc (cell_index, noise_figure));

	/* Calculate in-band noise from both background and thermal		*/
	/* sources.														*/
	bkg_noise = umts_support_bkgnoise_compute (noise_figure, global_node_b_params[cell_index].rx_bandwidth_Hz);

	FRET (bkg_noise);
	}

double
umts_support_bin_overlap_compute (double bin1_start, double bin2_start)
	{
	double		delta_t;
	
	/** This function computes the percentage of overlap between	**/
	/** two bins, whose start times are provided. It assumes that	**/
	/** the bins have the same size which is equal to the UMTS		**/
	/** frame length (i.e. 10 ms). The return value is a value		**/
	/** between 0.0 and 1.0, where 1.0 means full overlap and 0.0	**/
	/** means no overlap.											**/
	FIN (umts_support_bin_overlap_compute (bin1_start, bin2_start));

	/* Compute the phase difference between the two bins.			*/
	delta_t = fabs (bin1_start - bin2_start); 
	
	/* Compute the overlap by comparing the phase difference with	*/
	/* frame length.												*/
	if (delta_t >= UMTSC_FRAME_LENGTH)
		{
		FRET (0.0);
		}
	else
		{
		FRET (1.0 - delta_t / UMTSC_FRAME_LENGTH);
		}
	}

double
umts_support_channel_interference_compute (UmtsT_Tx_Chnl_Status* chnl_status_ptr, int src_index, int dest_index, int repeater_index,
									double start_time, UmtsT_Comm_Direction comm_dir, Global_Connection* global_connection_ptr, Global_Gain* global_gain_ptr)
	{
	int		last_bin, curr_bin;
	double	bin_overlap;
	double	tx_power;
	double	repeater_bkgnoise_raw = 0.0;
	double	max_interference, scaled_interference;
	double	repeater_rcvd_power, repeater_tx_power;

	/** This function computes the total interference experienced	**/
	/** at a specified destination due to transmission on the 		**/
	/** specified channel by the specified source.					**/
	/** If a non-negative repeater index is specified, then 		**/
	/** interference is calculated from the source to the dest		**/
	/** via the repeater in the specified comm direction.			**/
	/** If a repeater is not specified, then the specified global	**/
	/** tables are used to calculate interference directly from		**/
	/** source to destination.**/
	FIN (umts_support_channel_interference_compute (chnl_status_ptr, src_index, dest_index, repeater_index,
									start_time, comm_dir, global_connection_ptr, global_gain_ptr));

	scaled_interference = 0.0;
	
	/* Check for recent activity. Find the bin of last actual		*/
	/* transmission. Don't forget to wrap around if necessary.		*/
	last_bin = (chnl_status_ptr->current_bin - 1 + UMTSC_TX_MAX_BINS) % UMTSC_TX_MAX_BINS;
	
	/* Skip if last transmission ended before the start time.		*/
	if (start_time < chnl_status_ptr->start[last_bin] + UMTSC_FRAME_LENGTH)
		{
		/* Go over the list of the bins.		   					*/
		for (curr_bin = 0; curr_bin < UMTSC_TX_MAX_BINS; curr_bin++)
			{
			/* Check whether this bin overlaps with	our bin of		*/
			/* interest. The function will return a ratio between	*/
			/* 0.0 and 1.0.											*/
			bin_overlap = umts_support_bin_overlap_compute (chnl_status_ptr->start[curr_bin], start_time);

			/* In case of overlap, add the interference from this	*/
			/* active channel bin to the computed interference.		*/
			if (bin_overlap != 0.0)
				{
				/* Get transmission power of interferer for this bin.	*/
				tx_power = chnl_status_ptr->tx_power[curr_bin];
				
				/* Calculate received power = max interference.		*/
				/*  If repeater specified, path is via repeater.	*/
				if (repeater_index != -1)
					{
					/* If this is an uplink interference calculation*/
					/* and the repeater communicates with the donor	*/
					/* cell using a Fiber link, then there is no	*/
					/* interference in the uplink.					*/
					if (comm_dir == UmtsC_Uplink && global_repeater_info[repeater_index].donor_nodeb_connection_type == UmtsC_Repeater_Conn_Fiber)
						{
						max_interference = 0.0;
						}
					else
						{
						max_interference = umts_support_rcvd_power_through_repeater_calc (src_index, dest_index, repeater_index, 
											tx_power, comm_dir, &repeater_bkgnoise_raw, &repeater_rcvd_power, &repeater_tx_power);
						}
					}
				/*  If repeater not specified, use passed tables.	*/
				else
					{
					max_interference = umts_support_rcvd_power_calc (src_index, dest_index, tx_power, 
											global_connection_ptr, global_gain_ptr);
					}

				/* Scale interference down using bin overlap factor.				*/
				scaled_interference += (bin_overlap * max_interference);
				}
			}
		}
	
	FRET (scaled_interference);
	}

double
umts_support_downlink_interference_compute (int cell_index, int ue_index, double start_time)
	{
	double					interference = 0.0;
	int						curr_cell, curr_ch;
	UmtsT_Tx_Chnl_Status*	chnl_status_ptr;
	
	/** This function computes and returns the interference in		**/
	/** Watts experienced by the frame that is transmitted from		**/
	/** given Node-B cell to given UE, and whose reception started	**/
	/** at the UE's receiver at the given time.   					**/
	/** Only includes direct transmissions from Node-B to UE.		**/
	FIN (umts_support_downlink_interference_compute (cell_index, ue_index, start_time));

	/* Loop over the list of the cells in the network.				*/
	/* Do not skip any, since collecting repeater power statistics.	*/
	for (curr_cell = 0; curr_cell < global_cell_count; curr_cell++)
		{
		/* NO INTERFERENCE from transmissions from same cell.		*/
		if (curr_cell != cell_index)
			{
			/* Go over the channels of the current cell.			*/
			for (curr_ch = 0; curr_ch < UMTSC_MAX_NB_TRCHNLS; curr_ch++)
				{
				/* Choose the ones that are active in the cell.		*/
				if (global_node_b_tx_info[curr_cell].chnl_status[curr_ch].currently_active == 1)
					{
					/* Get a handle to the status record of the		*/
					/* active channel for quicker access.			*/
					chnl_status_ptr = &(global_node_b_tx_info[curr_cell].chnl_status[curr_ch]);
					
					/* Calculate interference due to this channel		*/
					/* being transmitted by this Node-B cell.			*/
					interference += umts_support_channel_interference_compute (chnl_status_ptr, curr_cell, ue_index, -1,
										start_time, UmtsC_Downlink, global_downlink_connection, global_downlink_gain);
					}
				}
			}
		}
	
	/* Return the computed total interference value in Watts.		*/
	FRET (interference);
	}

double
umts_support_uplink_interference_compute (int ue_index, int cell_index, double start_time, double* current_ue_power_ptr)
	{
	double					interference = 0.0;
	int						curr_ue, curr_ch;
	UmtsT_Tx_Chnl_Status*	chnl_status_ptr;
	double					rcvd_power;
	
	/** This function computes and returns the interference in		**/
	/** Watts experienced by the frame that is transmitted from		**/
	/** given UE to given Node-B cell, and whose reception started	**/
	/** at the Node-B cell's receiver at the given time.   			**/
	FIN (umts_support_uplink_interference_compute (ue_index, cell_index, start_time, current_ue_power_ptr));

	/* This is used to store total tx power of specified UE.		*/
	*current_ue_power_ptr	= 0.0;
	
	/* Every active UE is a source of interference.					*/
	for (curr_ue = 0; curr_ue < global_ue_count; curr_ue++)
		{
		/* Go over the list of active channels.						*/
		for (curr_ch = 0; curr_ch <= global_ue_tx_info[curr_ue].max_active_ch_index; curr_ch++)
			{
			if (global_ue_tx_info[curr_ue].chnl_status[curr_ch].currently_active == 1)
				{
				/* Get a handle to channel's status record for quick*/
				/* access.											*/
				chnl_status_ptr = &(global_ue_tx_info[curr_ue].chnl_status[curr_ch]);

				/* Calculate interference due to this channel		*/
				/* being transmitted by this UE directly to Node-B.	*/
				rcvd_power = 	umts_support_channel_interference_compute (chnl_status_ptr, curr_ue, cell_index, -1,
									start_time, UmtsC_Uplink, global_uplink_connection, global_uplink_gain);
				
				/* Active channels of the same UE don't interfere	*/
				/* with each other.									*/
				if (curr_ue != ue_index)
					{
					interference 			+= rcvd_power;
					}
				else
					{
					/* Acumulate the total power for the current UE.*/
					/* It's needed so we can compute the received	*/
					/* total power at the specified Node-B.			*/
					*current_ue_power_ptr 	+= rcvd_power;
					}
				}
			}
		}			

	FRET (interference);
	}

double
umts_support_uplink_repeater_interference_compute (int ue_index, int repeater_index, double start_time, double *current_ue_power_ptr)
	{
	double					interference = 0.0;
	int						curr_ue, curr_ch;
	UmtsT_Tx_Chnl_Status*	chnl_status_ptr;
	double					rcvd_power;
	
	/** This function computes and returns the interference in		**/
	/** Watts experienced by the frame that is transmitted from		**/
	/** given UE to given repeater, and whose reception started		**/
	/** at the repeater's receiver at the given time.   			**/
	FIN (umts_support_uplink_repeater_interference_compute (ue_index, repeater_index, start_time, current_ue_power_ptr));
	
	/* This is used to store total tx power of specified UE.		*/
	*current_ue_power_ptr	= 0.0;
	
	/* Every active UE is a source for interference.				*/
	for (curr_ue = 0; curr_ue < global_ue_count; curr_ue++)
		{
		/* Go over the list of active channels.						*/
		for (curr_ch = 0; curr_ch <= global_ue_tx_info[curr_ue].max_active_ch_index; curr_ch++)
			{
			if (global_ue_tx_info[curr_ue].chnl_status[curr_ch].currently_active == 1)
				{
				/* Get a handle to channel's status record for quick*/
				/* access.											*/
				chnl_status_ptr = &(global_ue_tx_info[curr_ue].chnl_status[curr_ch]);

				/* Calculate interference due to this channel		*/
				/* being transmitted by this UE.					*/
				rcvd_power = umts_support_channel_interference_compute (chnl_status_ptr, curr_ue, repeater_index, -1,
									start_time, UmtsC_Uplink, global_ue_to_repeater_connection, global_ue_to_repeater_gain);
				
				/* Active channels of the same UE don't interfere	*/
				/* with each other.									*/
				if (curr_ue != ue_index)
					{
					interference 			+= rcvd_power;
					}
				else
					{
					/* Acumulate the total power for the current UE.*/
					/* It's needed so we can compute the received	*/
					/* total power at the specified repeater.		*/
					*current_ue_power_ptr 	+= rcvd_power;
					}
				}
			}
		}			

	FRET (interference);
	}

double
umts_global_node_b_power_calc (int ue_index, int cell_index, double proc_gain, double new_ebno_target, double interference)
	{
	double new_power;

	/** This function calculates the power that should be used by	**/
	/** this Node-B.												**/	
	FIN (umts_global_node_b_power_calc (ue_index, cell_index, proc_gain, new_ebno_target, interference));

	new_power = umts_support_pipeline_stage_best_new_power_calc (ue_index, cell_index, UmtsC_Downlink, proc_gain, new_ebno_target, 
						interference);
	
	FRET (new_power);
	}

double
umts_global_node_b_initial_power_calc (int ue_index, int cell_index, int channel_index)
	{
	double	proc_gain;
	double	ebno_dB, interference, tx_power;
	
	/** This function calculates the initial power that should be 	**/
	/** used for this Node-B.										**/	
	FIN (umts_global_node_b_initial_power_calc (ue_index, cell_index, channel_index));

	ebno_dB		= global_node_b_tx_info[cell_index].chnl_status[channel_index].current_ebno_target_dB;
	proc_gain 	= global_node_b_tx_info[cell_index].chnl_status[channel_index].proc_gain;
		   
	/* Calculate the initial interference (noise).					*/
	interference = umts_support_ue_rx_bkgnoise_compute (ue_index, UMTSC_UE_NOISE_FIGURE);
	
	/* Calculate the corresponding transmit power requirement at 	*/
	/* the Node-B.													*/
	tx_power = umts_global_node_b_power_calc (ue_index, cell_index, proc_gain, ebno_dB, interference);
	
	FRET (tx_power);	
	}

double
umts_global_node_b_power_limit_check (int cell_index, double tx_power, int channel_index, double* target_ebno_ptr)
	{
	int 	ch;	
	double 	total_power = 0;
	double	adjusted_tx_power;
	double	adjusted_target_ebno;
	double	txed_carrier_power_ratio;
	
	/** This function checks whether using tx_power is pushing the	**/
	/** limit for this Node-B.										**/
	FIN (umts_global_node_b_power_limit_check (cell_index, tx_power, channel_index, target_ebno_ptr));

	/* Add the transmission power of all active downlink channels	*/
	/* except the adjusted one.										*/
	for (ch = 0; ch < UMTSC_MAX_NB_TRCHNLS; ch++)
		{
		if ((global_node_b_tx_info[cell_index].chnl_status[ch].currently_active == 1) && (ch != channel_index))
			{
			total_power += global_node_b_tx_info[cell_index].chnl_status[ch].current_tx_power;
			}
		}
	
	/* Add the transmission power of CPICH to the current sum.		*/
	total_power += global_node_b_params [cell_index].cpich_tx_power;

	/* Make sure that the new total will not exceed the maximum		*/
	/* power after adding the planned power for the channel. If		*/
	/* this is the case then adjust the planned power value.		*/
	if (total_power + tx_power > UMTSC_NODE_B_MAX_TX_POWER)
		{
		/* Requested power makes the total power exceed the limit.	*/
		/* Compute the maximum power that can be granted. If even	*/
		/* the limit is still reached grant at least 1 microWatts.	*/
		adjusted_tx_power = UMTS_MAX_MACRO (UMTSC_NODE_B_MAX_TX_POWER - total_power, 0.000001);
		
		/* Also adjust the target Eb/No since the requested			*/
		/* transmission power could not be fully granted. Do this	*/
		/* only if the last transmission has failed or if it is not	*/
		/* the target Eb/No value that is initially computed for	*/
		/* channel.													*/
		if (target_ebno_ptr != OPC_NIL)
			{
			adjusted_target_ebno = 10.0 * log10 (pow (10.0, *target_ebno_ptr / 10.0) * (adjusted_tx_power / tx_power));
			
			/* Make sure that we don't lower the target Eb/No more	*/
			/* than 1.0 dB, i.e. we don't make it even less than	*/
			/* previous target value.								*/
			if (*target_ebno_ptr - adjusted_target_ebno > 1.0)
				*target_ebno_ptr -= 1.0;
			else
				*target_ebno_ptr = adjusted_target_ebno;
			}
		
		/* Assign the transmission power that could be granted.		*/
		tx_power = adjusted_tx_power;
		}

	/* Compute the Transmitted Carrier Power as specified in 		*/
	/* 3GPP TS 25.215. This measure is the ratio 					*/
	/* "total_transmitted_power / max_cell_power". Obtain the total	*/
	/* transmitted power by adding the total power + the 			*/
	/* transmission power of the adjusted channel.					*/
	txed_carrier_power_ratio = (total_power + tx_power) / UMTSC_NODE_B_MAX_TX_POWER;

	/* Write the Transmitted Carrier Power statistic value.			*/
	op_stat_write (global_downlink_connection->cell_power_status [cell_index], txed_carrier_power_ratio);
	
	/* Return the transmission power.								*/	
	FRET (tx_power);	
	}

void
umts_global_node_b_power_set (int cell_index, int channel_index, int start_bin, double tx_power)
	{
	int 	b, end_bin, temp_end_bin, wrap_around_end_bin;
	double 	tti_msec;
	
	/** This function changes the power of UE in ue_tx_info.		**/
	FIN (umts_global_node_b_power_set (cell_index, channel_index, start_bin, tx_power));

	/* Check whether tx_power is going to push the power limit for	*/
	/* this Node-B.													*/
	tx_power = umts_global_node_b_power_limit_check (cell_index, tx_power, channel_index, OPC_NIL);
	
	tti_msec = global_node_b_tx_info[cell_index].chnl_status[channel_index].tti_msec;
	
	global_node_b_tx_info[cell_index].chnl_status[channel_index].currently_active	= 1;
	global_node_b_tx_info[cell_index].chnl_status[channel_index].current_bin		= start_bin;	
	global_node_b_tx_info[cell_index].chnl_status[channel_index].current_tx_power	= tx_power;

	end_bin  = start_bin + (int)(tti_msec/10.0);
	if (end_bin < UMTSC_TX_MAX_BINS)
		{
		for (b = start_bin; b < end_bin; b++)
			global_node_b_tx_info[cell_index].chnl_status[channel_index].tx_power[b]  = tx_power;
		}
	else
		{	   
		temp_end_bin = UMTSC_TX_MAX_BINS;
		wrap_around_end_bin = end_bin - UMTSC_TX_MAX_BINS;

		for (b = start_bin; b < temp_end_bin; b++)
			global_node_b_tx_info[cell_index].chnl_status[channel_index].tx_power[b]	= tx_power;

		for (b = 0; b < wrap_around_end_bin; b++)
			global_node_b_tx_info[cell_index].chnl_status[channel_index].tx_power[b]	= tx_power;
		}
	
	FOUT;
	}

void
umts_global_node_b_channel_reset (int cell_index, int channel_index)
	{

	/** This function resets the channel in node_b_tx_info.			**/
	FIN (umts_global_node_b_channel_reset (cell_index, channel_index));
	
	global_node_b_tx_info[cell_index].chnl_status[channel_index].currently_active = 0;

	FOUT;	
	}

void
umts_support_integer_list_insert (List* lptr, int value, int position)
	{
	int*	int_ptr;

	/** This function provides an easy way of inserting integers	**/
	/** into the kernel's generic data structure lists for other	**/
	/** functions.													**/ 
	FIN (umts_support_integer_list_insert (lptr, value, position));

	/* Allocate memory for the integer list element.				*/
	int_ptr = (int *) op_prg_mem_alloc (sizeof (int));

	/* Copy the integer to be inserted, and insert the copy into	*/
	/* the list.													*/
	*int_ptr = value;
	op_prg_list_insert (lptr, int_ptr, position);

	FOUT;
	}

int
umts_support_integer_list_remove (List* lptr, int position)
	{
	int*	int_ptr;
	int		int_value;	

	/** This function provides an easy way of removing an entry		**/
	/** from an integer list that is implemented by using the		**/
	/** kernel's built-in List structures.							**/
	FIN (umts_support_integer_list_remove (lptr, position));

	/* Remove the requested element from the list.					*/
	int_ptr = (int *) op_prg_list_remove (lptr, position);
	
	/* Copy the value.												*/
	int_value = *int_ptr;
	
	/* Free the memory occupied by the list entry.					*/
	op_prg_mem_free (int_ptr);

	/* Return the value of the removed entry.						*/
	FRET (int_value);
	}

List*
umts_support_int_lptr_copy_create (List* source_lptr, int size)
	{
	List* 	dest_lptr;
	int*	value_ptr;
	int		i;

	/** This function retrieves a list of integers and creates	**/
	/** an identical copy of it. This function is used by the	**/
	/** kernel while copying UMTS packet fields of type			**/
	/** structure that contain an integer list.					**/
	FIN (umts_support_int_lptr_copy_create (source_lptr, size));

	/* Create the copy.											*/
	dest_lptr = op_prg_list_create ();

	/* Copy every element in the input list.					*/
	for (i = 0; i < size; i++)
		{
		value_ptr = (int *) op_prg_list_access (source_lptr, i);
		umts_support_integer_list_insert (dest_lptr, *value_ptr, i);
		}

	/* Return the new list.										*/
	FRET (dest_lptr);
	}

void
umts_support_int_lptr_destroy (List* source_lptr)
	{
	int		i;
	int*	int_ptr;	

	/** This function accepts a list of integers as input and	**/
	/** destroys this list and its elements. This function is	**/
	/** defined as the "destroy" function for the UMTS packet	**/
	/** fields of type structure that contain integer lists.	**/
	FIN (umts_support_int_lptr_destroy (source_lptr));

	/* Retrieve each entry in the list and destroy it.			*/
	for (i = op_prg_list_size (source_lptr); i > 0; i--)
		{
		int_ptr = (int *) op_prg_list_remove (source_lptr, i - 1);
		op_prg_mem_free (int_ptr);
		}

	/* Finally destroy the list itself.							*/
	op_prg_mem_free (source_lptr);
	
	FOUT;
	}

List*
umts_support_lptr_copy_create (List* source_lptr, int size)
	{
	List* 	dest_lptr;
	void*	value_ptr;
	void*	dest_value_ptr;
	int		list_size;
	int		i;

	/** This function retrieves a list of data structures and	**/
	/** creates an identical copy of it. The second parameter	**/
	/** "size" defines the memory size of the list elements'	**/
	/** data structure. This function is used by the kernel		**/
	/** while copying UMTS packet fields of type structure that	**/
	/** contain an integer list.								**/
	FIN (umts_support_lptr_copy_create (source_lptr, size));

	/* Create the copy.											*/
	dest_lptr = op_prg_list_create ();

	/* Get the size of the source list.							*/
	list_size = op_prg_list_size (source_lptr);
	
	/* Copy every element in the input list.					*/
	for (i = 0; i < list_size; i++)
		{
		/* Create a copy of the current entry.					*/
		value_ptr = (void *) op_prg_list_access (source_lptr, i);
		dest_value_ptr = (void *) op_prg_mem_copy_create (value_ptr, size);
		
		/* Insert the copy into the new list.					*/
		op_prg_list_insert (dest_lptr, dest_value_ptr, i);
		}

	/* Return the new list.										*/
	FRET (dest_lptr);
	}

void
umts_support_lptr_destroy (List* source_lptr)
	{
	int		i;
	void*	int_ptr;	

	/** This function accepts a list of structures as input and	**/
	/** destroys this list and its elements. This function is	**/
	/** defined as the "destroy" function for the UMTS packet	**/
	/** fields of type structure that contain integer lists.	**/
	FIN (umts_support_lptr_destroy (source_lptr));

	/* Retrieve each entry in the list and destroy it.			*/
	for (i = op_prg_list_size (source_lptr); i > 0; i--)
		{
		int_ptr = (void *) op_prg_list_remove (source_lptr, i - 1);
		op_prg_mem_free (int_ptr);
		}

	/* Finally destroy the list itself.							*/
	op_prg_mem_free (source_lptr);
	
	FOUT;
	}

void*
umts_support_blank_copy_create (void* data_ptr, int PRG_ARG_UNUSED(size))
	{
	/** This function is used as the "copy create" function of	**/
	/** the packet fields that convey a memory address, which	**/
	/** has the field type STRUCT.								**/
	FIN (umts_support_blank_copy_create (data_ptr, size));
	FRET (data_ptr);
	}

void 
umts_support_blank_mem_free (void* PRG_ARG_UNUSED(data_ptr))
	{
	/** This function is used as the "memory free" function of	**/
	/** the packet fields that convey a memory address, which	**/
	/** has the field type STRUCT.								**/
	FIN (umts_support_blank_mem_free (data_ptr));
	FOUT;
	}

/* The following functions are required to be used for the		*/
/* creation and maintenance of the mappings that will be		*/
/* created if the dummy packet method is used for initial UE	*/
/* cell selection.												*/

void*
umts_support_dummy_pkt_tx_key_of_value_proc (void* value_ptr)
	{
	UmtsT_Cell_Ctrl_Tx_Params*	temp_value_ptr;
		
	/** This function is used to return a key value to the		**/
	/** mapping whenever a value is inserted into it.			**/
	FIN (umts_support_dummy_pkt_tx_key_of_value_proc (void* value));
	
	temp_value_ptr = (UmtsT_Cell_Ctrl_Tx_Params*) value_ptr;
	
	FRET ((void *) &(temp_value_ptr->tx_objid));
	}

int
umts_support_dummy_pkt_tx_keylessthan_proc (void* key_a, void* key_b)
	{
	int	less_than;
	
	/** This function is used to determine whether key a is less	**/
	/** than key b.													**/
	FIN (umts_support_dummy_pkt_tx_keylessthan_proc (void* key_a, void* key_b));
	
	if (*((int*) key_a) < *((int*) key_b))
		less_than = 1;
	else
		less_than = 0;
	
	FRET (less_than);
	}

void
umts_support_dummy_pkt_tx_destroy_proc (void* value_ptr)
	{
	/** This function is used to destroy the value in a mapping.	**/
	/** cell_ctrl_tx_params.										**/
	FIN (umts_support_dummy_pkt_tx_destroy_proc (void* value_ptr));

	op_prg_mem_free (value_ptr);
	
	FOUT;
	}

void*
umts_support_dummy_pkt_rx_key_of_value_proc (void* value_ptr)
	{
	UmtsT_Cell_Ctrl_Rx_Params*	temp_value_ptr;
	
	/** This function is used to return a key value to the	**/
	/** mapping whenever a value is inserted into it.		**/
	FIN (umts_support_dummy_pkt_rx_key_of_value_proc (void* value_ptr));
	
	temp_value_ptr = (UmtsT_Cell_Ctrl_Rx_Params*) value_ptr;
	
	FRET ((void *) &(temp_value_ptr->rx_objid));
	}

int
umts_support_dummy_pkt_rx_keylessthan_proc (void* key_a, void* key_b)
	{
	int	less_than;
	
	/** This function is used to determine whether key a is less	**/
	/** than key b.													**/
	FIN (umts_support_dummy_pkt_rx_keylessthan_proc (void* key_a, void* key_b));
	
	if (*((int *) key_a) < *((int *) key_b))
		less_than = 1;
	else
		less_than = 0;
	
	FRET (less_than);
	}

void
umts_support_dummy_pkt_rx_destroy_proc (void* value_ptr)
	{
	/** This function is used to destroy the value in a mapping.	**/
	/** cell_ctrl_rx_params.										**/
	FIN (umts_support_dummy_pkt_rx_destroy_proc (void* value_ptr));

	op_prg_mem_free (value_ptr);
	
	FOUT;
	}

void*
umts_support_dummy_pkt_cellidtxrx_key_of_value_proc (void* value_ptr)
	{
	UmtsT_Cell_IDTXRX_Map*	temp_value_ptr;
	
	/** This function is used to return a key value to the		**/
	/** mapping whenever a value is inserted into it.			**/
	FIN (umts_support_dummy_pkt_cellidtxrx_key_of_value_proc (void* value));
	
	temp_value_ptr = (UmtsT_Cell_IDTXRX_Map*) value_ptr;
	
	FRET ((void *) &(temp_value_ptr->cellid_index));
	}

int
umts_support_dummy_pkt_cellidtxrx_keylessthan_proc (void* key_a, void* key_b)
	{
	int	less_than;
	
	/** This function is used to determine whether key a is less	**/
	/** than key b.													**/
	FIN (umts_support_dummy_pkt_cellidtxrx_keylessthan_proc (void* key_a, void* key_b));
	
	if (*((int*) key_a) < *((int*) key_b))
		less_than = 1;
	else
		less_than = 0;
	
	FRET (less_than);
	}

void
umts_support_dummy_pkt_cellidtxrx_destroy_proc (void* value_ptr)
	{
	/** This function is used to destroy the value in a mapping.	**/
	FIN (umts_support_dummy_pkt_cellidtxrx_destroy_proc (void* value_ptr));

	op_prg_mem_free (value_ptr);
	
	FOUT;
	}

/* The following three functions are used for the mapping that maps a receiver	*/
/* module's object ID to its connected node_b_cell's cell_id_index. This 		*/
/* mapping is used in the pipeline stages whenever it is necessary to determine	*/
/* the cell_id_index for a packet.												*/

void*
umts_support_rxobjid_cellidindex_key_of_value_proc (void* value_ptr)
	{
	UmtsT_RxObjid_CellIDIndex_Map*	temp_value_ptr;
	
	/** This function is used to return a key value to the	**/
	/** mapping whenever a value is inserted into it.		**/
	FIN (umts_support_rxobjid_cellidindex_key_of_value_proc (void* value_ptr));
	
	temp_value_ptr = (UmtsT_RxObjid_CellIDIndex_Map*) value_ptr;
	
	FRET ((void *) &(temp_value_ptr->rx_objid));
	}

int
umts_support_rxobjid_cellidindex_keylessthan_proc (void* key_a, void* key_b)
	{
	int	less_than;
	
	/** This function is used to determine whether key a is less	**/
	/** than key b.													**/
	FIN (umts_support_rxobjid_cellidindex_keylessthan_proc (void* key_a, void* key_b));
	
	if (*((int*) key_a) < *((int*) key_b))
		less_than = 1;
	else
		less_than = 0;
	
	FRET (less_than);
	}

void
umts_support_rxobjid_cellidindex_destroy_proc (void* value_ptr)
	{
	/** This function is used to destroy the value in a mapping.	**/
	FIN (umts_support_rxobjid_cellidindex_destroy_proc (void* value_ptr));

	op_prg_mem_free (value_ptr);
	
	FOUT;
	}

int
umts_support_get_cell_id_index_from_nodeb_receiver_objid (Objid rx_objid)
	{
	UmtsT_RxObjid_CellIDIndex_Map*	rxobjid_cellidindex_map;

	/** This function accepts as argument the object ID of the	**/
	/** receiver module of a Node B and returns the particlar	**/
	/** cell ID index of that receiver module.					**/
	FIN (umts_support_get_cell_id_index_from_nodeb_receiver_objid (Objid rx_objid));
	
	/* Get the module ID of the receiver object. We then lookup	*/
	/* the global mapping that maps the receiver object ID to	*/
	/* the cell_id_index of its connected node_b_cell module	*/
	/* and return that value.									*/
	rxobjid_cellidindex_map = (UmtsT_RxObjid_CellIDIndex_Map*) prg_mapping_value_get (global_rxobjid_cellidindex_mapping, &rx_objid);
	
	if (rxobjid_cellidindex_map == PRGC_NIL)
		op_sim_end ("Could not find a cell_id_index for the passed receiver module object ID.", "", "", "");

	FRET (rxobjid_cellidindex_map->cellid_index);	
	}

double
umts_support_pdcp_header_comp_size_compute (UmtsC_Pdcp_Compression_Info* comp_info, IpT_Dgram_Fields* ip_header_fields_ptr, Packet* pkptr)
	{
	double				size;
	double				header_size_to_compress;
	double				comp_ratio;
	double				max_comp_ratio;
	double				minimum_header_size;
	OmsT_Dist_Handle	comp_ratio_dist_handler;		

	/** This function computes the size of a packet after applying PDCP	**/
	/** compression to its headers. The compression ratio is based on a	**/
	/** PDF passed to this function as part of the compression 			**/
	/** information. The function detects if the compression is applied	**/
	/** to and IP packet (UMTS/IP models) or to a generic packet (UMTS 	**/
	/** station models. The return value is the total size of the 		**/
	/** packet after compression of the headers. In case of an invalid	**/
	/** computation 0 is returned.										**/
	FIN (umts_support_pdcp_header_comp_size_compute (UmtsC_Pdcp_Compression_Info* comp_info_ptr, IpT_Dgram_Fields* ip_header_fields_ptr, Packet* pkptr));
	
	/* Check the type of PDCP header compression (IP or generic).		*/
	if (comp_info->mode == UmtsC_Pdcp_Ip_Traffic_Compression)
		{
		/* Make sure the IP datagram fields information is available.	*/
		if (ip_header_fields_ptr == OPC_NIL)
			op_sim_end ("Error accessing IP datagram fields.", "Simulation will stop.", "Please contact model developer.", "");
	
		/* Since IP support is active on the UMTS model obtain the 		*/
		/* protocol from the datagram fields and set the header size to	*/
		/* be compressed accordingly (TCP/IP or UDP/IP).				*/
		if (ip_header_fields_ptr->protocol == IpC_Protocol_Tcp)
			{
			/* Set the header size as TCP/IP.							*/
			header_size_to_compress = (double) UMTSC_TCP_IP_COMPRESSABLE_HEADER_SIZE;
			max_comp_ratio 			= UMTSC_MAX_TCP_IP_COMPRESSION_RATIO;
			minimum_header_size 	= UMTSC_MINIMUM_TCP_IP_COMPRESSABLE_SIZE;		
			comp_ratio_dist_handler	= comp_info->tcp_ip_comp_ratio_dist_handle;		
			}
		else if (ip_header_fields_ptr->protocol == IpC_Protocol_Udp)
			{
			/* Set the header size as UDP/IP.							*/				
			header_size_to_compress = (double) UMTSC_UDP_IP_COMPRESSABLE_HEADER_SIZE;
			max_comp_ratio 			= UMTSC_MAX_UDP_IP_COMPRESSION_RATIO;	
			minimum_header_size 	= UMTSC_MINIMUM_UDP_IP_COMPRESSABLE_SIZE;
			comp_ratio_dist_handler	= comp_info->udp_ip_comp_ratio_dist_handle;		
			}
		else
			{
			/* Compression is just applied over TCP/IP or UDP/IP 		*/
			/* headers, ignore compression operation.					*/
			FRET ((double) UMTSC_INVALID_COMPRESSABLE_HEADER_SIZE);
			}
		}
	else
		{
		/* For non-IP UMTS models assume UDP/IP header compression.		*/
		header_size_to_compress = (double) UMTSC_UDP_IP_COMPRESSABLE_HEADER_SIZE;
		max_comp_ratio 			= UMTSC_MAX_UDP_IP_COMPRESSION_RATIO;		
		minimum_header_size		= UMTSC_MINIMUM_UDP_IP_COMPRESSABLE_SIZE;
		comp_ratio_dist_handler	= comp_info->udp_ip_comp_ratio_dist_handle;		
		}
	
	/* Obtain the packet size.											*/
	size = op_pk_total_size_get (pkptr);
	
	/* Get the compression ratio. 										*/
	comp_ratio = oms_dist_outcome (comp_ratio_dist_handler);

	/* Compression ratio must be between max_com_ratio and 1.0. 		*/
	/* Reassign its value if it is out of boundaries. For values < 		*/
	/* max_com_ratio return a compress size using the minumum header 	*/
	/* size possible. For values > 1.0 assign 1.0 (return original 		*/
	/* packet size).													*/
	if (comp_ratio < max_comp_ratio)
		{
		/* The compressed header size will be 4 bytes for TCP/IP or 2 	*/
		/* bytes for UDP/IP.											*/
		size = size - (header_size_to_compress - minimum_header_size);
		}
	else if (comp_ratio > 1.0)	
		{
		/* Keep the header size as it is.								*/
		FRET (size);
		}
	else
		{
		/* Compute the size of the packet after compression its header.	*/
		size = size - (header_size_to_compress * (1 - comp_ratio));
		}

	/* Make sure the compressed size is not negative.					*/
	if (size > 0)
		{
		FRET (size);
		}
	else
		{
		FRET (UMTSC_INVALID_COMPRESSABLE_HEADER_SIZE);
		}
	}

void
umts_support_pdcp_comp_attr_get (UmtsC_Pdcp_Compression_Info* pdcp_comp_info, Boolean ip_support_active, Objid proc_objid)
	{
	Boolean			pdcp_comp_active;
	Objid			compound_attr_objid;
	Objid			comp_attr_child_objid;
	char			dist_args_str [256];
	
	/** This function reads the PDCP Header Compression attribute values 	**/
	/** at the corresponding process models (umts_gmm for UE or umts_rnc 	**/
	/** for RNC).															**/
	FIN (umts_support_pdcp_comp_attr_get (UmtsC_Pdcp_Compression_Info* comp_info, Boolean comp_type));
	
	/* Read the PDCP Header cOmpression compound attribute. 				*/
	op_ima_obj_attr_get (proc_objid, "PDCP Compression", &compound_attr_objid);

	/* The compound attribute has only a single row.						*/
	comp_attr_child_objid = op_topo_child (compound_attr_objid, OPC_OBJTYPE_GENERIC, 0);
	
	/* Get the status of the PDCP protocol.									*/
	op_ima_obj_attr_get (comp_attr_child_objid, "Status", &pdcp_comp_active);

	/* Initialize the PDCP header compression mode value.					*/
	pdcp_comp_info->mode = UmtsC_Pdcp_No_Compression;

	/* Also, set PDCP header compression information if needed.				*/
	if (pdcp_comp_active == OPC_TRUE)
		{
		if (ip_support_active == OPC_TRUE)
			pdcp_comp_info->mode = UmtsC_Pdcp_Ip_Traffic_Compression;
		else
			pdcp_comp_info->mode = UmtsC_Pdcp_Generic_Traffic_Compression;
	
		/* Obtain the distribution function used to produce the TCP/IP		*/
		/* compression ratio values.										*/
		op_ima_obj_attr_get (comp_attr_child_objid, "TCP/IP Header Compression Ratio", dist_args_str);
		pdcp_comp_info->tcp_ip_comp_ratio_dist_handle = oms_dist_load_from_string (dist_args_str);

		/* Obtain the distribution function used to produce the UDP/IP		*/
		/* compression ratio values.										*/
		op_ima_obj_attr_get (comp_attr_child_objid, "UDP/IP Header Compression Ratio", dist_args_str);
		pdcp_comp_info->udp_ip_comp_ratio_dist_handle = oms_dist_load_from_string (dist_args_str);
		}
	FOUT;
	}

void
umts_rlc_am_mrw_update_receiver_state_variables (UmtsT_Rlc_Profile *rlc_prof_ptr, int discard_sn, Boolean *discard_flag)
	{
	int 		rx_wnd_size;
	Boolean		sn_larger_equal_than_vrh = OPC_FALSE;
	
	/** This function will:									**/
	/** A) Verify that the sequence number (SN) indicated	**/
	/** by the MRW command is contained within the rx window**/
	/** VR(R) <= SN VR(MR) (where VR(MR) is VR(R) + 		**/
	/** WND_SIZE). If it is not, no update to the state 	**/
	/** variables will be performed.						**/
	/** B) For a valid SN the function will evaluate 		**/
	/** SN >= VR(H) and update VR(R) and VR(H) acccordingly.**/
	/** The function takes into that the rx window may be	**/
	/** wrapped around.										**/
	FIN (umts_rlc_am_update_receiver_state_variables (UmtsT_Rlc_Profile *rlc_prof_ptr, int discard_sn, Boolean *discard_flag));

	/* Use a local variable for simplicity.					*/
	rx_wnd_size = rlc_prof_ptr->config_para.rx_window_size;
		
	/* First separate the evaluation of the state variables	*/
	/* (VR(R), VR(H)) against the sequence number (SN) 		*/
	/* indicated in the MRW command into two intial cases:	*/
	/* 1) The whole receiver window is contained within the	*/
	/* maximum sequence number: VR(R) + WND_SIZE < 4096.	*/
	/* 2) The receiver window crosses the maximum sequence 	*/
	/* number and is wrapped around.						*/
	if ((rlc_prof_ptr->VR_R + rlc_prof_ptr->config_para.rx_window_size) < 4096)
		{
		/* Case 1. The receiver window is not splitted.		*/
		/* Now verify that the sequence number (SN) is 		*/
		/* within the receiver window: VR(R) <= SN < VR(MR).*/
		if ((discard_sn >= rlc_prof_ptr->VR_R) && 
			(discard_sn < (rlc_prof_ptr->VR_R + rx_wnd_size)))
			{
			/* Since SN is valid and the window is not 		*/
			/* splited, compare straight SN and VR(H).		*/	
			/* MRW indicates that the receiver window should*/			
			/* be moved after SN.							*/
			sn_larger_equal_than_vrh = (discard_sn >= rlc_prof_ptr->VR_H) ? OPC_TRUE : OPC_FALSE;
			}
		else
			{
			/* SN is not within the receiver window, there 	*/
			/* is no need to update VR(R) and/or VR(H).		*/
			FOUT;
			}
		}
	else
		{
		/* Case 2. The receiver window is wrapped around.	*/
		/* Now verify that the sequence number (SN) is 		*/
		/* within the receiver window: VR(R) <= SN < VR(MR).*/
		/* Since the window wraps around the check is:		*/
		if ((discard_sn >= rlc_prof_ptr->VR_R)  ||
			(discard_sn <  ((rlc_prof_ptr->VR_R + rx_wnd_size) % 4096)))
			{
			/* Valid SN value (within the wrapped around 	*/
			/* window).										*/
			/* Now compare SN and VR(H), first check if they*/
			/* are both in the same window section: one 	*/
			/* window section is between VR(R) and 4095 and */
			/* the other between 0 and VR(MR).				*/
			/*   ----------	                 ------------ 	*/    
			/*      Sec2   |                |  Sec1       	*/ 
			/*   =======================================  	*/
			/*             |                |              	*/
			/*   ----------                  ------------  	*/
			/*  0         VR(MR)	       VR(R)       4095 */
			if (((discard_sn >= rlc_prof_ptr->VR_R) && (rlc_prof_ptr->VR_H >= rlc_prof_ptr->VR_R)) ||
				((discard_sn <  rlc_prof_ptr->VR_R) && (rlc_prof_ptr->VR_H <  rlc_prof_ptr->VR_R)))
				{
				/* Both (VR(H) and SN) are in the same 		*/
				/* section. They can be compared straight. 	*/
				sn_larger_equal_than_vrh = (discard_sn >= rlc_prof_ptr->VR_H) ? OPC_TRUE : OPC_FALSE;
				}
			else
				{
				/* VR(H) and SN are in different sections.	*/
				/* The result of a stright comparison will 	*/
				/* be reversed as explained below. Notice 	*/
				/* that at this point they cannot be equal.	*/
				
				/* If the stright comparison indicates 		*/
				/* "SN < VR(H)":							*/
				/*   ----------	          ------------ 		*/    
				/*      Sec2   |         |  Sec1       		*/ 
				/*   ================================ 		*/
				/*       SN    |         |   VR(H)     		*/
				/*   ----------           ------------ 		*/
				/*  0         VR(MR)    VR(R)       4095	*/
				/*											*/
				/* Then, since the window is wrapped 		*/
				/* around, SN is in fact larger than VR(H).	*/
				
				/* if the stright comparison indicates 		*/
				/* "VR(H) <  SN":							*/
				/*   ----------	          ------------ 		*/    
				/*      Sec2   |         |  Sec1       		*/ 
				/*   ===============================  		*/
				/*       VR(H) |         |   SN      		*/
				/*   ----------           ------------ 		*/
				/*  0         VR(MR)   VR(R)       4095 	*/
				/* 											*/
				/* Then, since the window is wrapped 		*/
				/* around, VR(H) is in fact larger than SN.	*/
				
				/* Now compute an upside down comparison:	*/
				sn_larger_equal_than_vrh = (rlc_prof_ptr->VR_H > discard_sn) ? OPC_TRUE : OPC_FALSE;
				}
			}
		else
			{
			/* SN is not within the receiver window, there 	*/
			/* is no need to update VR(R) and/or VR(H).		*/
			FOUT;
			}
		}

	/* At this point SN has a valid value (within the 		*/
	/* window) and it has been compared against VR(H)		*/
	/* considering all different cases due to the the fact	*/
	/* that the receiver window may be wrapped around.		*/
	/* Shift VR(R) for now to the new lower bound of the  	*/
	/* window: SN +1. Make sure to apply modulo operation.	*/
	rlc_prof_ptr->VR_R = (discard_sn + 1) % 4096;
	
	/* Just check the result of the comparison and also 	*/
	/* update VR(H) if needed.								*/
	if (sn_larger_equal_than_vrh)
		{
		/* SN goes beyond the highest expected sequence 	*/
		/* number (VR(H)), then also adjust VR(H) to the  	*/
		/* the new window lower bound. Notice that (VR(R)	*/
		/* is already pointing there.						*/
		rlc_prof_ptr->VR_H = rlc_prof_ptr->VR_R;
				
		/* Indicate the caller that the window was moved 	*/
		/* beyond VR(H).									*/
		*discard_flag = OPC_TRUE;
		}
	
	FOUT;
	}
		
void
umts_support_packet_and_ici_destroy (Packet * pkptr)
	{
	Ici * 		ici_ptr 	= OPC_NIL;

	/** This function destroys the packet along **/
    /** with the associated ICI.				**/
	FIN (umts_support_packet_and_ici_destroy (pkptr));

	if (pkptr != OPC_NIL)
		{
		/* Destroy the packet together with its */
        /* ICI.									*/
		ici_ptr = op_pk_ici_get (pkptr);
		/* Verify if the ICI is valid.		*/
		if (ici_ptr != OPC_NIL && 
			op_ici_id (ici_ptr) != OPC_UINT64_INVALID)
			op_ici_destroy (ici_ptr);

		op_pk_destroy (pkptr);
		}

	FOUT;
	}
