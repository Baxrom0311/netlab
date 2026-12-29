/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/frms_interfaces_v2.h (23444 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of frms_mgmt_v2, frms_traf_gen, taken in by the bulk import (sim/tools/opnet/bulk_import.py).
 */
/**				frms_interfaces_v2.h 					**/
/**	File that defines data structures and constants 	**/
/**	used in the frame relay modeling suite examples.	**/


/****************************************/
/*      Copyright (c) 1986-2008       	*/
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250		*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef	_FRMS_INTERFACES_V2_H_INCLUDED_
#define _FRMS_INTERFACES_V2_H_INCLUDED_

/*	Include header file to use math library functions	*/
/*	used in the model.									*/
#include <math.h>
#include "oms_pipeline.h"
#include "oms_data_def_ds_defs.h"
#include "ip_addr_v4.h"
#include "ip_support.h"
#include "ip_rte_support.h"
#include <prg_graph.h>
#include <prg_djk.h>
#include <oms_rte_interfaces.h>
#include <oms_tan.h>

#if defined (__cplusplus)
extern "C" {
#endif

/*	Define symbolic constants used for creating routes	*/
/*	and establishing PVC connections.					*/
#define	FRMSC_PVC_MAX_HOPS				16

/*	Define macros to denote the different types of		*/
/*	packet formats used in the frame relay example		*/
/*	model.							*/
#define	FRMSC_FR_FRAME_PKFMT			"frms_frame_fmt"
#define	FRMSC_FR_ADMIN_PKFMT			"frms_admin_frame"
#define FRMSC_FR_TPAL_SETUP_PKFMT		"frms_tpal_setup_frame"

/*	Define macros to denote the different types of ICI	*/
/*	formats used in the frame relay example model.		*/
#define	FRMSC_FR_APPL_INFO_ICIFMT		"frms_fr_appl_info"
#define	FRMSC_FR_DEST_INFO_ICIFMT		"frms_fr_dest_info"
#define	FRMSC_FR_STRM_INDEX_ICIFMT		"frms_fr_strm_index"

/*	Define macro to indicate that the statistics used	*/
/*	in the example models.								*/
#define	FRMSC_NETWORK_RER_STAT_NAME				"Frame Relay.Residual Error Rate"
#define	FRMSC_FRAD_ETE_GLOBAL_NAME				"Frame Relay.Delay (sec)"
#define	FRMSC_FRAD_ETE_VAR_GLOBAL_NAME			"Frame Relay.Delay Variance"
#define	FRMSC_NET_CONGESTION_STAT_NAME			"Frame Relay.Network Congestion Status"
#define FRMSC_FRAD_LOAD_BITS_GLOBAL_NAME		"Frame Relay.Load (bits)"
#define	FRMSC_FRAD_LOAD_BITS_SEC_GLOBAL_NAME	"Frame Relay.Load (bits/sec)"
#define FRMSC_FRAD_LOAD_PKTS_GLOBAL_NAME		"Frame Relay.Load (packets)"
#define	FRMSC_FRAD_LOAD_PKTS_SEC_GLOBAL_NAME	"Frame Relay.Load (packets/sec)"
#define FRMSC_FRAD_TPUT_BITS_GLOBAL_NAME		"Frame Relay.Throughput (bits)"
#define	FRMSC_FRAD_TPUT_BITS_SEC_GLOBAL_NAME	"Frame Relay.Throughput (bits/sec)"
#define FRMSC_FRAD_TPUT_PKTS_GLOBAL_NAME		"Frame Relay.Throughput (packets)"
#define	FRMSC_FRAD_TPUT_PKTS_SEC_GLOBAL_NAME	"Frame Relay.Throughput (packets/sec)"

/*	Define macro to indicate that the FRAD nodes need	*/
/*	initiate frame relay administrative procedures of	*/
/*	setting up switching tables at all the switching	*/
/*	nodes in the network.								*/
#define	FRMSC_FRAD_STRT_ADM_PROC        90

/*	Define the maximum string size used in this model.	*/
#define MAX_STR_SIZE					128

/*	Define the maximum number of log messages to be		*/
/*	displayed in the simulation log file -- rest will	*/
/*	be just listed in the <summary>.					*/
#define	FRMSC_MAX_NOTIF_LOG_COUNT		64

/*	Macros to distinguish different types of Frame 		*/
/*	Relay applications for the process registry scheme.	*/
#define	FRMSC_REG_PLAIN_APPLICATION		11
#define	FRMSC_REG_IP_APPLICATION		22

/*	Macro to indicate the PVC setup procedures and		*/
/*	network configuration.								*/ 
#define	FRMSC_SAP_UNSET					-1
#define	FRMSC_PVC_CONF_INCOMPLETE		-1
#define	FRMSC_PVC_CONF_IN_PROGRESS		 0
#define	FRMSC_PVC_CONF_COMPLETE			 1
#define	FRMSC_REVERSE_PVC_PARAMS_AA		-1

/*	Macro to indicate the FR Switch port information	*/
/*	and DLC configuration.								*/ 
#define	FRMSC_SWITCH_STRM_IN			0
#define	FRMSC_SWITCH_DLCI_IN			1
#define	FRMSC_SWITCH_STRM_OUT			2
#define	FRMSC_SWITCH_DLCI_OUT			3

/* Define macros used in the Application Configuration compound attribute.	*/
#define FRMSC_APPL_APPL_CONF				"Application Configuration"
#define FRMSC_APPL_GDF_FILE				"External File"
#define FRMSC_APPL_SRC_APPL				"Source Application"
#define FRMSC_APPL_DEST_APPL				"Destination Application"
#define FRMSC_APPL_DEST_FRAD				"Destination FRAD"
#define FRMSC_APPL_START_TIME				"Start Time"
#define FRMSC_APPL_END_TIME				"End Time"
#define FRMSC_APPL_PKSIZE_PDF				"Packet Size Distribution"
#define FRMSC_APPL_PKSIZE_ARG0				"Packet Size Arg0"
#define FRMSC_APPL_PKSIZE_ARG1				"Packet Size Arg1"
#define FRMSC_APPL_IAT_PDF				"Interarrival Distribution"
#define FRMSC_APPL_IAT_ARG0				"Interarrival Arg0"
#define FRMSC_APPL_IAT_ARG1				"Interarrival Arg1"

/* Macro to indicate the the "End Time" attribute is set to	*/
/* the end of the simulation.					*/
#define FRMSC_APPL_END_OF_SIM				-1.0

/* Macros to used for reading PVC Configuration 		*/
#define FRMSC_PVC_CONF					"PVC Configuration"
#define FRMSC_PVC_NAME					"PVC Name"
#define FRMSC_SRC_FRAD					"Source FRAD"
#define FRMSC_FRAD_SRC_APPL				"Source Application"
#define FRMSC_DEST_FRAD					"Destination FRAD"
#define FRMSC_FRAD_DEST_APPL				"Destination Application"
#define FRMSC_SRC_CIR					"Committed Information Rate"
#define FRMSC_SRC_BC					"Committed Burst Size"
#define FRMSC_SRC_BE					"Excess Burst Size"
#define FRMSC_DEST_CIR					"Reverse CIR"
#define FRMSC_DEST_BC					"Reverse Bc"
#define FRMSC_DEST_BE					"Reverse Be"

/* Macro that indicates that the source FRAD is set to the current node.	*/
#define FRMSC_FRAD_SRC_AUTO_ASSIGN			"Auto Assigned"

/* Macros used in the PVC Configuration FILE	*/
#define	FRMSC_FRAD_GDF_PVC_CONF					"PVC Configuration GDF"
#define	FRMSC_FRAD_EXCELL_PVC_CONF				"PVC Configuration EXCELL"
#define	FRMSC_FILE_PVC_CONF					    "PVC Configuration File"
#define	FRMSC_FILE_NUM_HEADER_ROWS				2
#define	FRMSC_FILE_NUM_FIELDS					17	
#define FRMSC_FILE_PVC_NAME_INDEX				0
#define	FRMSC_FILE_SRC_FRAD_INDEX				1
#define	FRMSC_FILE_DEST_FRAD_INDEX				2
#define	FRMSC_FILE_SRC_CIR_INDEX				3
#define	FRMSC_FILE_SRC_BC_INDEX					4
#define	FRMSC_FILE_SRC_BE_INDEX					5
#define	FRMSC_FILE_DEST_CIR_INDEX				6
#define	FRMSC_FILE_DEST_BC_INDEX				7
#define	FRMSC_FILE_DEST_BE_INDEX				8
#define	FRMSC_FILE_OUT_PVC_CHAR_INDEX			9
#define	FRMSC_FILE_IN_PVC_CHAR_INDEX			10
#define FRMSC_FILE_OUT_DELAY					11
#define FRMSC_FILE_IN_DELAY						12
#define FRMSC_FILE_OUT_CIR_PKT_DISCARD_RATIO	13
#define FRMSC_FILE_OUT_EIR_PKT_DISCARD_RATIO	14
#define FRMSC_FILE_IN_CIR_PKT_DISCARD_RATIO		15
#define FRMSC_FILE_IN_EIR_PKT_DISCARD_RATIO		16

/* Define macros used in the PVC Configuration message logging 	*/
/* (whether the wrong PVC is specified in PVC Configuration or 	*/
/* PVC Configuration File)										*/
#define	FRMSC_PVC_CONF_ATTR			0
#define	FRMSC_PVC_CONF_FILE_ATTR	1

/*	Animation display (custom animation) macros.*/
#define	FRMSC_ANIM_OFF_XPOS				350
#define	FRMSC_ANIM_OFF_YPOS				20
#define	FRMSC_ANIM_DEL_XPOS				350
#define	FRMSC_ANIM_DEL_YPOS				45
#define	FRMSC_ANIM_DES_XPOS				350
#define	FRMSC_ANIM_DES_YPOS				70
#define	FRMSC_ANIM_RER_XPOS				350
#define	FRMSC_ANIM_RER_YPOS				95
#define	FRMSC_GRAPH_PROPS1				OPC_ANIM_PIXOP_XOR | OPC_ANIM_RETAIN
#define	FRMSC_GRAPH_PROPS2				OPC_ANIM_PIXOP_XOR | OPC_ANIM_COLOR_RGB131 | OPC_ANIM_FONT_OPEN_18 | OPC_ANIM_ALIGNV_BOTTOM | OPC_ANIM_ALIGNH_CENTER
#define	FRMSC_GRAPH_PROPS3				OPC_ANIM_PIXOP_XOR | OPC_ANIM_COLOR_RGB323 | OPC_ANIM_FONT_OPEN_18 | OPC_ANIM_ALIGNV_BOTTOM | OPC_ANIM_ALIGNH_CENTER

/* This identifier distinguishes the type of address to be translated.	*/
#define	FRMSC_ADDR_TYPE_FR			NATOC_LOWER_LAYER_ADDR_TYPE_2
#define FRMSC_ADDR_TYPE_MINOR_PORT	NATOC_LOWER_LAYER_ADDR_TYPE_3

/* Used for graph walking from FRAD to IP			*/
#define FRAD_OUTPUT_STRM_COUNT		2
#define FRIPIF_OUTPUT_STRM_COUNT	2

/* Used in DLCI assignment	*/
#define FRMSC_DLCI_AUTO_ASSIGN		-1
#define FRMSC_DLCI_USER_MAX			4096
#define FRMSC_DLCI_ABSOLUTE_MAX		8192
#define FRMSC_DLCI_ABSOLUTE_MIN		16

/* Used for FR-ATM IWF definition.	*/
#define FRMSC_IWF_FRF5		5
#define	FRMSC_IWF_FRF8		8

/* Used to identify packets from basetraf child process.*/
#define FRMSC_BASETRAF_PK  -1 

/* Enum to identify if this any node is acting as an 	*/
/* individual switch or a cloud or an end node			*/
typedef enum 
	{
	FrmsC_Node_Type_Unset,
	FrmsC_Node_Type_Cloud,
	FrmsC_Node_Type_Switch,
	FrmsC_Node_Type_Uni
	} FrmsT_Node_Type;

/*	Symbolic constant that stores the objid of the top	*/
/*	subnet												*/
#define FRMSC_OBJID_TOP					0

/*	Data structure to store the contents of selected	*/
/*	routes into array of integers for easy manipulation	*/
/*	within process models.								*/
typedef struct
	{
	int						num_nodes;
	int						subnet_id_array [MAX_STR_SIZE];
	int						node_id_array   [MAX_STR_SIZE];
	} FrT_PVC_Rte_Desc;


/* Frame Relay has the feature of having multiple PVCs between the	*/
/* same source-destination pair. Each PVC between the same pair is	*/
/* distinguished by special characteristics. The data structure 	*/
/* defining the characteristics is defined in ip_support.h.			*/
typedef IpT_Traf_Characteristic_Desc FrT_PVC_Characteristic_Desc;

/* Data structure containing application characteristics 			*/
/* information, used for finding a matching PVC connection.Used		*/
/* only in tpal intf for frame relay, where there is no IP stack.	*/
typedef IpT_Qos_Matching_Info FrT_PVC_Matching_Info;


/*	Data structure to store definitions for PVC link	*/
/*	configuration within the frame relay network.		*/
typedef struct
	{
	char							pvc_name [128];
	Objid							src_snet_id;
	Objid							dest_snet_id;
	Objid							src_frad_id;
	Objid							dest_frad_id;
	Objid							src_frad_mod_id;
	Objid							dest_frad_mod_id;
	Objid							link_objid;
	Objid                           vc_objid;
	char							src_frad_node  [OMSC_HNAME_MAX_LEN];
	char							dest_frad_node [OMSC_HNAME_MAX_LEN];
	char							src_appl_name  [MAX_STR_SIZE];
	char							dest_appl_name [MAX_STR_SIZE];
	int								src_subintf_index;
	int								dest_subintf_index;
	int							    src_SAP;
	int								dest_SAP;
	double							src_CIR;
	double							src_Bc;
	double							src_Be;
	double							dest_CIR;
	double							dest_Bc;
	double							dest_Be;
	char							outgoing_delay [MAX_STR_SIZE];
	char							incoming_delay [MAX_STR_SIZE];
	double							outgoing_cir_pkt_discard_ratio;
	double							outgoing_eir_pkt_discard_ratio;
	double							incoming_cir_pkt_discard_ratio;
	double							incoming_eir_pkt_discard_ratio;
	OmsT_Rte_Route *				pvc_graph_route_ptr;
	FrT_PVC_Rte_Desc*			    pvc_rte_desc_array;
	FrT_PVC_Characteristic_Desc*	src_pvc_characteristic_desc;
	FrT_PVC_Characteristic_Desc*	dest_pvc_characteristic_desc;
	int								dlci;
	} FrT_PVC_Link_Desc;

extern List*			global_pvc_lptr;

/*	Data structure that contains information about the	*/
/*	source and destination FRADs and applications.  	*/
/*	This data structure is embedded in the ICI that is	*/
/*	set to the packet going from the higher layer to	*/
/*	the FRAD layer.										*/
typedef struct
	{
	char				src_FRAD_node  [MAX_STR_SIZE];
	char				dest_FRAD_node [MAX_STR_SIZE];
	char				src_APPL_name  [MAX_STR_SIZE];
	char				dest_APPL_name [MAX_STR_SIZE];
	} FrT_Appl_Dest_Info;


/*	Data structure to store definitions for FRAD connection	*/
/*	descriptor for a node.  This is also used to map the	*/
/*	incoming data traffic from application based on the		*/
/*	SAP number to an outgoing DLCI value.					*/
typedef struct
	{
	char*							pvc_name;
	double							CIR;
	double							Bc;
	double							Be;
	Objid                           vc_objid;
	int								DLCI;
	int								mapped_DLCI;
	int								strm_to_app;
	int								strm_from_app;
	int								strm_to_net;
	int								strm_from_net;
	char							src_appl [MAX_STR_SIZE];
	char							dst_appl [MAX_STR_SIZE];
	char							src_frad [MAX_STR_SIZE];
	char							dst_frad [MAX_STR_SIZE];
	int								src_subintf_index;
	int								dest_subintf_index;
	Boolean							conn_exists;
	Boolean							appl_SAP_set;
	Prohandle						conn_prohandle;
	FrT_PVC_Characteristic_Desc*	pvc_characteristic_desc;
	} FrT_Frad_Conn_Desc;

/*	Data structure to contain information about all the	*/
/*	FRAD connection descriptor arrays.					*/
typedef struct
	{
	int						num_descs;
	FrT_Frad_Conn_Desc*		conn_descriptor;
	} FrT_Frad_Conn_Table;

/* Data structure to store the list of PVCs connected	*/
/* to a particular subinterface.						*/
typedef struct
	{
	int						num_pvcs;
	FrT_Frad_Conn_Desc**	conn_desc_pptr;
	} FrT_Intf_Pvc_Table;

/*	Data structure to contain information used when		*/
/*	running the simulation in the transmission			*/
/*	efficiency mode. Currently, it only contains two	*/
/*	elements which are used to track the time when the	*/
/*	transmitter can handle another packet (in other		*/
/*	words, the time at which the current txn ends.)		*/
typedef struct
	{
	int								src_strm_to_port;		/* outstream index for this port.	*/
	double							curr_pkt_txn_end_time;	/* Time at which current packet		*/
															/* transmission ends on this port.	*/
	Boolean							currently_transmitting;	/* Indicates if a frame is being	*/
															/* transmitted from this port.		*/
	List*							pvc_prohandle_ptr;		/* List of prohandles which have	*/
															/* data to transmit on this port.	*/
	} FrT_Frad_Port_Info;

/*	Each PVC is modeled as a frms_frad_conn process.	*/
/*	The following data structrue is used to share port	*/
/*	information across all PVCs (e.g., how many PVCs	*/
/*	have data to transmit).								*/
typedef struct
	{
	List*		frad_port_lptr;		/* Contains FrT_Frad_Port_Info type	*/
									/* elements.						*/
	} FrT_Frad_Mod_Mem;


/*  Data structure to store cloud specific pvc parameters. */
/*  last_tx_time and last_tx_end_time are used to ensure   */
/*  that packets within one pvc do not get out of sequence */
/*  after having been delayed at the FR cloud.             */
typedef struct
	{
	double					cir_pkt_discard_ratio;
	double					eir_pkt_discard_ratio;
	double					last_tx_time;
	double					last_tx_end_time;
	OmsT_Dist_Handle		delay_disthandle;
	} FrT_Cloud_Parameters;


/*	Data structure to contain information about the		*/
/*	switching ports at the FR switches.					*/
typedef struct
	{
	int						strm_input;
	int						dlci_input;
	int						mapped_dlci_input;
	int						strm_output;
	int						dlci_output;
	int						mapped_dlci_output;
	FrT_Cloud_Parameters*   cloud_params_ptr;
	} FrT_Switch_Port_Desc;

/*	Data structure to contain information about all the	*/
/*	switch port descriptors.							*/
typedef struct
	{
	int						num_ports;
	FrT_Switch_Port_Desc*	port_descriptor;
	} FrT_Switch_Port_Map;

/*	Data structure to contain information about the		*/
/*	DLCI mappings at various nodes in the network.		*/
typedef struct
	{
	int						input_dlci;
	int						mapped_dlci;
	int						input_strm;
	} FrT_DLCI_Mapping;

/*	Data Structure to contain information about the 	*/
/*	statistic collection parameters.					*/
typedef struct
	{
	double					sample_count;
	double					sample_sum;
	double					sample_sq_sum;
	} FrmsT_Ete_Stat_Data;

/*  Data Structure to contain information about the     */
/*  statistic collection parameters.                    */
typedef struct
	{
	double                  num_frames_sent;
	double                  num_frames_rcvd;
	double                  num_frames_destroyed;
	} FrmsT_Rer_Stat_Data;

/*	Data Structure to contain information about the		*/
/*	statistic collection parameters.					*/
typedef struct
	{
	double					sum_pkts;
	double					sum_bits;
	} FrmsT_Ld_Tput_Stat_Data;

/*	Define different efficiency modes for Frame Relay		*/
/*	simulation efficiencies.								*/
#define	FRMSC_TIMER_MGMT_EFF_ON			"Timer Management Efficiency"
#define	FRMSC_TRANSMISSION_EFF_ON		"Transmission Efficiency"
#define	FRMSC_ALL_SIM_EFF_MODES_ON		"All Sim Efficiencies"
#define	FRMSC_ALL_SIM_EFF_MODES_OFF		"No Sim Efficiency"

/*	Define simulation efficiency modes in which the Frame	*/
/*	Relay models may operate.								*/
typedef enum FrmsT_Sim_Eff_Mode
	{
	FrmsC_Sim_Eff_Mode_Unset = -1,
	FrmsC_Timer_Mgmt_Sim_Eff_On = 0,
	FrmsC_Transmission_Eff_On,
	FrmsC_All_Sim_Eff_Modes_On,
	FrmsC_All_Sim_Eff_Modes_Off
	} FrmsT_Sim_Eff_Mode;

typedef enum FrmsT_App_Type
	{
	FrmsC_App_Type_Unset = -1,
	FrmsC_App_Type_Ip = 0,
	FrmsC_App_Type_Tpal = 1,
	FrmsC_App_Type_Gprs = 2
	} FrmsT_App_Type;

/*	Data structure for containing parent to child		*/
/*	application process information between the			*/
/*	frms_frad_mgr and frms_frad_conn process models.	*/
typedef struct
	{
	double							CIR;
	double							Bc;
	double							Be;
	int								conn_index;
	int								DLCI_value;
	int								mapped_DLCI_val;
	int								strm_to_net;
	double							next_link_delay;
	double							next_link_speed;
	int								strm_from_net;
	char							appl_name [MAX_STR_SIZE];
	char							source_frad_name [MAX_STR_SIZE];
	char							dest_frad_name [MAX_STR_SIZE];
	FrmsT_Sim_Eff_Mode				sim_eff_status;
	FrT_PVC_Characteristic_Desc*	src_pvc_char_desc_ptr;
	FrT_PVC_Characteristic_Desc*	dest_pvc_char_desc_ptr;
	Compcode                        traffic_shaping;
	int								vc_queue_size;
	double							measurement_interval;
	int								byte_increment;
	int								traffic_limit;
	} FrT_Frad_Ptc_Mem1;

typedef struct
	{
	int						from_app_strm;
	int						to_app_strm;
	Packet*					fr_pkptr;
	} FrT_Frad_Ptc_Mem2;


/*	Data structure for containing parent to child		*/
/*	application process information between the			*/
/*	frms_frad_mgr and oms_basetraf_src process models.	*/
typedef struct
	{
	FrT_Frad_Conn_Desc**	conn_pptr;		
	Packet*					child_pkptr;			
	Objid                   vc_objid;
	} FrT_Basetraf_Ptc_Mem_Basetraf;

/*  Define port transmission data structure. This will be   */
/*  used to contain information related to port switching   */
/*  and destination information, if transmission simulation */
/*  efficiency is used.                                     */
typedef struct
	{
	/*  Stream index and port transmission speed for a      */
	/*  particular transmitting port.                       */
	int         next_strm_out;
	double      next_port_speed;
					 
	/*  Link propogation delay, destination module (i.e.,   */
	/*  module that eventually receives the transmitted     */
	/*  packet, and the stream index on which it receives   */
	/*  the packet (used if txn eff is used.)               */
	double      next_link_prop_delay;
	Objid       dest_mod_objid;
	int         dest_strm_index;
	} FrT_Sw_Txn_Port_Table;


/* structure that contains the association of ATM PVC and 	*/
/* FR PVC on an IWF node.									*/
typedef struct
	{
	int			iwf_type; /*either 5 for FRF5 or 8 for FRF8	*/
	int 		dlci;
	char *		atm_pvc_name; 
	} FrT_Iwf_Pvc_Assoc_Desc;

typedef struct
	{
	int		  					num_desc;
	FrT_Iwf_Pvc_Assoc_Desc *	pvcs_assoc;
	} FrT_Iwf_Pvc_Assoc_Table;

/* Procedure declarations.								*/
FrmsT_Sim_Eff_Mode	frms_sim_eff_mode_determine (void);
Boolean				frms_is_port_connected (Objid xmtr_objid);
void				frms_stat_rer_data_init (FrmsT_Rer_Stat_Data* stat_data_ptr);
double				frms_stat_rer_value_obtain (FrmsT_Rer_Stat_Data* stat_data_ptr);

Compcode			frms_frad_node_objid_and_subintf_index_get (FrT_PVC_Link_Desc* link_ptr, char** error_str_ptr);
int					frms_frad_ip_addr_index_from_frad_mod_id (Objid frad_mod_id);
void				frms_pvc_default_characteristics_register ();
void 				frms_pvc_conf_table_print (List* pvc_lptr);
void				frms_pvc_info_print (Objid node_objid, FrT_Frad_Conn_Table* frad_conn_table_ptr);
Boolean				frms_sd_pvc_table_append (FrT_PVC_Link_Desc* new_link_ptr);
Boolean				frms_pvc_conf_attr_parse (Objid pvc_conf_objid, FrT_PVC_Link_Desc* link_ptr,
						Boolean extra_parsing); 

FrT_Frad_Conn_Desc*	frms_pvc_choose (FrT_Intf_Pvc_Table* frad_intf_table_ptr,
						IpT_Qos_Matching_Info* pvc_match_info, char* dest_frad_node);

void				frms_switch_transmission_port_table_init (Objid my_objid, List* port_table_lptr, 
						FrmsT_Sim_Eff_Mode fr_sim_eff_mode);
void				frms_transmission_port_info_get (List* txn_port_lptr, int outstrm, 
						double* access_rate_ptr, double* link_del_ptr, Objid* dest_mod_ptr, 
						int* dest_strm_ptr);
Compcode			frms_frame_switching (FrT_Switch_Port_Map* sw_table_ptr,
						int strm_in, int dlci_in, int* strm_out_ptr, int* dlci_out_ptr,
	                    FrT_Cloud_Parameters** pvc_cloud_params_pptr);
FrT_Switch_Port_Map* frms_switching_table_get (Objid fr_mgmt_mod_objid);


/* Prototypes of notification log function calls */
void		frms_notification_log_init ();
void        frms_support_sim_eff_log_write (FrmsT_Sim_Eff_Mode fr_sim_eff_mode);
void        frms_frad_mgr_no_pvc_conf_log_write ();
void        frms_ipif_no_pvc_pkt_drop_log_write (const char* interface_name);
void        frms_frad_mgr_appl_name_spec_log_write (const char* appl_name);

void        frms_frad_mgr_nil_route_ptr_log_write (const char* src_frad, const char* dest_frad, int row_index);
void        frms_frad_mgr_multiple_pvc_spec_log_write (const char* src_frad, const char* src_appl, const char* dst_frad,
				const char* dst_appl, double src_CIR, double src_Bc,
				double src_Be, double dst_CIR, double dst_Bc, double dst_Be);
void        frms_frad_conn_incorrect_pvc_param_log_write (double cir, double cbs, double ebs);
void        frms_frad_conn_pkt_drop_log_write (SimT_Pk_Id pkt_id, const char* dest_name, double cir, double cbs, double ebs);
void        frms_ipif_unmap_ip_addr_pkt_drop_log_write (SimT_Pk_Id pkt_id, const char* dest_ip_addr);
void		frms_frad_unavail_pvc_pkt_drop_log_write (SimT_Pk_Id pkt_id, const char* dest_frad_name, 
				const char* src_frad_name);
void        frms_ipif_unavail_pvc_pkt_drop_log_write (SimT_Pk_Id pkt_id, const char* dest_ip_addr, 
				const char* dest_frad_name, const char* src_frad_name);
void        frms_switch_no_sw_info_pkt_drop_log_write (SimT_Pk_Id pkt_id);
void        frms_switch_no_sw_info_results_log_write ();
void        frms_frad_mgr_missing_pvc_conf_log_write (const char*, const char*);
void        frms_frad_mgr_application_mismatch_log_write (const char*, const char*, const char*, const char*);
void        frms_fr_num_file_fields_log_write (int row_index, int num_fields);
void        frms_fr_frad_name_spec_log_write (int row_index, const char* pvc_name, const char* frad_name, int attr_type );
void        frms_fr_src_frad_name_spec_log_write (int row_index, const char* frad_name, int attr_type);
void        frms_fr_dst_frad_name_spec_log_write (int row_index, const char* frad_name, int attr_type);
void 		frms_switch_buf_capacity_pkt_drop_log_write (SimT_Pk_Id pkt_id, double buffer_capacity);
void		frms_default_pvc_selection_log_write (const char* src_name, const char* dst_name, const char* pvc_char_name);
void		frms_fr_invalid_pvc_spec_log_write (int row_index, const char* frad_name, const char* error_str, int attr_type);
void		frms_pvc_dlci_misconfiguration_log_write (char * pvc_name, int input_dlci);
void		frms_pvc_route_not_found_write (char* pvc_name);
void		frms_pvc_src_invalid_write (char* pvc_name, Boolean source);
void		frms_iwf_misconfiguration_write (char* pvc_name);
void		frms_iwf_misconfiguration_2_write (char* atm_pvc_name);
void		frms_iwf_config_error_write (void);
void		frms_iwf_param_list_error_write (char * err_msg);
#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif /* _FRMS_INTERFACES_V2_H_INCLUDED_ */
