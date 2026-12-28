/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/bridge_header.h (24905 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/****************************************/
/*      Copyright (c) 1986-2008       	*/
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250       */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef	_BRIDGE_HEADER_H_INCLUDED_
#define _BRIDGE_HEADER_H_INCLUDED_

/** Include files.						**/
#include "oms_pr.h"
#include "oms_bgutil.h"
#include "oms_qm.h"
#include "hsrp.h"

#if defined (__cplusplus)
extern "C" {
#endif

/** Special values.						**/

/* General MAC Broadcast address.							*/
#define MAC_BROADCAST_ADDR				-1

/* Broadcast address used for sending BPDU's to all bridges.*/
#define BRIDGE_BROADCAST_ADDR			-2

/* Multicast address used for sending PDUs of the slow		*/
/* protocols like LACP.										*/
#define	STBC_MULTICAST_ADDR				-3

/* Support for PVSTP BPDU address used for sending BPDUs of */
/* PVSTP tunnelled across MSTP or STP regions				*/
#define	PVST_BPE_MCAST_ADDR				-4

/* Constant to indicate that none of the packet queues		*/
/* packets for transmission (i.e., all are empty).			*/
#define	STBC_PACKET_QUEUE_EMPTY			-99

/* Queues in the bridge used to store packets and BPDU's.	*/
#define STBC_BPDU_SUBQ					0
#define STBC_PACKET_SUBQ				1

/* This refers to no port.									*/
#define STBC_NO_PORT                   	0

/* Constant which defines ports not being used.				*/
#define STBC_PORT_NOT_USED             	-99

/* Indicates that currently forwarded packet is a BPDU.		*/
#define STBC_IS_BPDU					-1

/* The filtering database is maintained as a Hash table of	*/
/* linked lists for time efficient search. Define the size	*/
/* of this table, which should be increased for very large	*/
/* networks. Set it to a prime number for even distribution.*/
/* Don't pick a very large number for memory consideration.	*/
#define	STBC_FILTERING_DB_HASH_TBL_SIZE	109

/* Definitions of special attribute values.					*/
#define STBC_LINK_SPEED_BASED_PORT_COST -1
#define STBC_VID_UNSPECIFIED            -1
#define	STBC_UNSUPPORTED_VLAN			-1	
#define STBC_VLAN_NAME_UNSPECIFIED      "Specify..."

/* Special value indicating that the actual value of the	*/
/* MSTI parameter is equal to the value of the same			*/
/* parameter of CIST. 										*/
#define	STBC_MST_SAME_OF_CIST			-1

/* Special value indicating that the actual value of the	*/
/* PVSTP parameter is equal to the value of the same		*/
/* parameter of CIST. 										*/
#define	STBC_PVST_SAME_OF_CIST			-1

/* Special value indicating that the port needs to use the	*/
/* IP Precedence bits of the received untagged packets		*/
/* while determining their user priority.					*/
#define	STBC_IP_PRECEDENCE_BASED_UP		-1

/** Standard specific constants.    	**/

/* Constants that define the range allowed for port cost    */
/* values by the standard.                                  */
#define STBC_MIN_PORT_PATH_COST         1
#define STBC_MAX_PORT_PATH_COST         65535

/* Possible port states.									*/
#define STBC_DISABLED					0
#define STBC_LISTENING					1
#define STBC_LEARNING					2
#define STBC_FORWARDING					3
#define STBC_BLOCKING					4

/* Sizes of some protocol parameters in bits and related 	*/
/* masks.													*/
#define	STBC_BRIDGE_PRIO_BITSIZE			16
#define	STBC_MSTP_BRIDGE_PRIO_BITSIZE		4
#define	STBC_BRIDGE_ADDR_BITSIZE			48
#define	STBC_MSTP_BRIDGE_ID_NO_PRIO_BITSIZE	(STBC_BRIDGE_PRIO_BITSIZE + STBC_BRIDGE_ADDR_BITSIZE - STBC_MSTP_BRIDGE_PRIO_BITSIZE)
#define	STBC_MAX_BRIDGE_ADDR				((OpT_uInt64) 1 << STBC_BRIDGE_ADDR_BITSIZE)

#if defined (HOST_PC_INTEL_WIN32)
#define	STBC_BRIDGE_ADDR_BITMASK			0x0000FFFFFFFFFFFFUi64
#define STBC_32_BIT_BRIDGE_ADDR_PREFIX		0x0000FFFF00000000Ui64
#define	STBC_MSTP_BRIDGE_ID_BITMASK			0xF000FFFFFFFFFFFFUi64
#else
#define	STBC_BRIDGE_ADDR_BITMASK			0x0000FFFFFFFFFFFFULL
#define STBC_32_BIT_BRIDGE_ADDR_PREFIX		0x0000FFFF00000000ULL
#define	STBC_MSTP_BRIDGE_ID_BITMASK			0xF000FFFFFFFFFFFFULL
#endif

#define STBC_PORT_PRIO_BITSIZE			8
#define STBC_MSTP_PORT_PRIO_BITSIZE    	4
#define STBC_PORT_NUMBER_BITSIZE        8
#define	STBC_MSTP_PORT_NUMBER_BITSIZE	12
#define	STBC_MSTP_PORT_NUMBER_BITMASK	0x0FFF

/* Message age increment for the bridge.					*/
#define STBC_MAX_MSG_AGE_INC_OVEREST	1.0

/* Constant that defines the max ethernet,token ring, and	*/ 
/* wlan data size used by the multi-protocol switch to		*/
/* determine whether decapsulation is necessary				*/
#define STBC_ETHERNET_MAX_DATA_SIZE		12000
#define STBC_TOKEN_RING_MAX_DATA_SIZE	35712
#define STBC_WLAN_MAX_DATA_SIZE			18432
#define STBC_TDMA_MAX_DATA_SIZE			18432

/* Classification of bridges based on the types on links	*/
/* used.													*/
#define STBC_TAP_CONNECTED				1
#define STBC_DUPLEX_CONNECTED			2
#define STBC_SIMPLEX_CONNECTED			3
#define STBC_RADIO_CONNECTED			4
#define STBC_IP_CONNECTED				5
#define STBC_MAC_UNCONNECTED			6

/* Port migrate time (hysteresis) between STP and RSTP in	*/
/* seconds.													*/
#define	STBC_RSTP_PORT_MIGRATE_TIME		3.0

/* Transmission limit (TxHoldCount) constant used by RSTP	*/
/* instead of port hold timer.								*/
#define	STBC_TRANSMISSION_LIMIT			3
#define	STBC_TX_HOLD_COUNT				STBC_TRANSMISSION_LIMIT

/* Bit mask for the port role bits set in the flags field	*/
/* of the RST PBDUs.										*/
#define	STBC_RSTP_FLAGS_ROLE_BITS_MASK	0x0C

/* The size of each MST BPDU MSTI configuration message in	*/
/* bytes.													*/
#define	STBC_MSTI_CONF_MESSAGE_SIZE		16

/* The total size (in bytes) of MST BPDU fields that are	*/
/* between the "Version 3 Length" field and MSTI			*/
/* configuration messages.									*/
#define	STBC_MST_BPDU_V3_FIELDS_MIN_SIZE 64

/* Number of different user priority values used by QoS		*/
/* functionality of layer-2 bridge and switche.				*/
#define	STBC_QOS_UP_COUNT				8

/* Efficiency coefficients used by QoS functionality queue	*/
/* management process in order to estimate the service rate	*/
/* of a port that is operating in half duplex mode.			*/
#define	STBC_WIRED_HALF_DUPLEX_MAC_EFFICIENCY		0.6
#define	STBC_WIRELESS_HALF_DUPLEX_MAC_EFFICIENCY	0.5


/** Macros 							**/

/* Macros used for printing bridge addresses and bridge IDs.*/
#define	STBC_BRIDGE_ADDR_PR_FMT			"%04X.%04X.%04X"
#define	STBC_BRIDGE_ID_PR_FMT			"%04X/%04X.%04X.%04X"

#if defined (HOST_PC_INTEL_WIN32)
#define	STBC_BRIDGE_ADDR_PRINT(addr)	((int) ((addr & 0x0000FFFF00000000Ui64) >> 32)),\
										((int) ((addr & 0x00000000FFFF0000Ui64) >> 16)),\
										((int) (addr & 0x000000000000FFFFUi64))
#define	STBC_BRIDGE_ID_PRINT(id)		((int) ((id & 0xFFFF000000000000Ui64) >> 48)),\
										((int) ((id & 0x0000FFFF00000000Ui64) >> 32)),\
										((int) ((id & 0x00000000FFFF0000Ui64) >> 16)),\
										((int) (id & 0x000000000000FFFFUi64))
#else
#define	STBC_BRIDGE_ADDR_PRINT(addr)	((int) ((addr & 0x0000FFFF00000000ULL) >> 32)),\
										((int) ((addr & 0x00000000FFFF0000ULL) >> 16)),\
										((int) (addr & 0x000000000000FFFFULL))
#define	STBC_BRIDGE_ID_PRINT(id)		((int) ((id & 0xFFFF000000000000ULL) >> 48)),\
										((int) ((id & 0x0000FFFF00000000ULL) >> 32)),\
										((int) ((id & 0x00000000FFFF0000ULL) >> 16)),\
										((int) (id & 0x000000000000FFFFULL))
#endif

/** Enumarated types.				**/

/* Possible MAC Types.				*/
typedef enum StbT_Mac_Type
	{
	StbC_Ethernet = 0,
	StbC_Fddi,
	StbC_Token_Ring,
	StbC_Wlan,
	StbC_Tdma,
	StbC_No_Mac
	} StbT_Mac_Type;

/* Possible port link types used by	*/
/* RSTP.							*/
typedef enum RstpT_Link_Type
	{
	RstpC_Auto_Detect         = 0,
	RstpC_Point_To_Point_Link = 1,
	RstpC_Shared_Link         = 2
	} RstpT_Link_Type;

/* Possible VLAN types.				*/
typedef enum StbT_Vlan_Type
	{
	StbC_No_Vlan,
	StbC_Port_Based_Vlan
	} StbT_Vlan_Type;

/* VLAN Address Learning Modes.		*/
typedef enum StbT_Vlan_Learning_Mode
	{
	StbC_IVL = 0,
	StbC_SVL
	} StbT_Vlan_Learning_Mode;

/* Spanning Tree Creation Modes		*/
/* used to determine the spanning	*/
/* tree protocol and learning mode.	*/
typedef enum StbT_Tree_Creation_Mode
	{
	StbC_Multiple = 0,
	StbC_Shared   = 1,
	StbC_Per_VLAN = 2
	} StbT_Tree_Creation_Mode;

/* VLAN Port Types.					*/
typedef enum StbT_Vlan_Port_Type
	{
	StbC_Unspecified_Type = -2,
	StbC_Access_Port      = 0,
	StbC_Trunk_Port       = 1,
	StbC_Hybrid_Port      = 2,
	StbC_Negotiation_Port = 3
	} StbT_Vlan_Port_Type;

/* VLAN Trunk Port Negotiation Mode	*/
/* Values.							*/
typedef enum StbT_Trunk_Negotiation_Mode
	{
	StbC_Trunk_Unspecified = -2,
	StbC_Trunk_On          = 0,
	StbC_Trunk_Off         = 1,
	StbC_Trunk_Desirable   = 2,
	StbC_Trunk_Auto        = 3,
	StbC_Trunk_Nonegotiate = 4
	} StbT_Trunk_Negotiation_Mode;	

/* MAC Client Protocol Types. Start	*/
/* with 1 since 0 may be used as	*/
/* default/unspecified protocol		*/
/* by some layers.					*/
typedef enum StbT_Protocol_Type
	{
	StbC_Spanning_Tree_Protocol    = 1,
	StbC_Link_Aggregation_Protocol = 2
	} StbT_Protocol_Type;

/* Spanning Tree Protocol Version	*/
/* Identifiers.						*/
typedef enum StbT_STP_Version
	{
	StbC_STP  = 0,
	StbC_RSTP = 2,
	StbC_MSTP = 3
	} StbT_STP_Version;

/* "BPDU Type" values used in BPDUs.*/
typedef enum StbT_BPDU_Type
	{
	StbC_Configuration_BPDU = 0x00,
	StbC_RST_BPDU           = 0x02,	
	StbC_TCN_BPDU           = 0x80,
	StbC_LACPDU				= 0x880901
  	} StbT_BPDU_Type;

/* Port Roles used by RSTP.			*/
typedef enum RstpT_Port_Role
	{
	RstpC_Disabled = 0,
	RstpC_Alternate,
	RstpC_Backup,
	RstpC_Designated,
	RstpC_Root,
	RstpC_Master
	} RstpT_Port_Role; 	

/* Bit maps for the "flags" field	*/
/* of the BPDU messages.			*/
typedef enum StbT_Flags_Bit_Maps
	{
	StbC_TC_Bit         		   = 0x01,
	StbC_Proposal_Bit   		   = 0x02,
	StbC_Master_Port_Role_Bits	   = 0x00,
	StbC_Blocked_Port_Bits		   = 0x04,
	StbC_Root_Port_Role_Bits	   = 0x08,
	StbC_Designated_Port_Role_Bits = 0x0C,
	StbC_Learning_Bit   		   = 0x10,
	StbC_Forwarding_Bit 		   = 0x20,
	StbC_Agreement_Bit  		   = 0x40,
	StbC_TCA_Bit        		   = 0x80,	/* Used by STP.	*/	
	StbC_Master_Bit        		   = 0x80	/* Used by MSTP.*/
	} StbT_Flags_Bit_Maps;	

/* Possible values for port			*/
/* attribute "Fast Start Mode".		*/
typedef enum RstpT_Fast_Start_Mode
	{
	RstpC_Fast_Start_Disabled = 0,
	RstpC_Fast_Start_Enabled  = 1,
	RstpC_Fast_Start_Default  = 2
	} RstpT_Fast_Start_Mode;

/* Operational modes of ports' MACs.*/
typedef enum StbT_Mac_Operational_Mode
	{
	StbC_Half_Duplex_Mac,
	StbC_Full_Duplex_Mac
	} StbT_Mac_Operational_Mode;

/* If any, link aggregation			*/
/* protocol enabled on ports.		*/
typedef enum StbT_Aggregation_Protocol
	{
	StbC_No_Aggregation_Protocol = 0,
	StbC_LACP                    = 1,
	StbC_PAgP                    = 2
	} StbT_Aggregation_Protocol;

/* Queuing scheme types used at the	*/
/* output ports of QoS enabled		*/
/* switches.						*/
typedef enum StbT_Queuing_Scheme
	{
	StbC_Use_Default_Scheme = -1,
	StbC_Strict_Priority    = 0,
	StbC_WRR				= 1, 
	StbC_MWRR				= 2, 
	StbC_WRR_with_LLQ       = 3,
	StbC_MWRR_with_LLQ      = 4
	} StbT_Queuing_Scheme;

/* Type of packet that is being		*/
/* sent to the port.				*/
typedef enum StbT_Packet_Type
	{
	StbC_BPDU = -1,
	StbC_Data = -2
	} StbT_Packet_Type;

/* Name of the vendors, for which some customized model	*/
/* behavior	is implemented.								*/
typedef enum StbT_Node_Vendor_Type
	{
	StbC_Cisco_Switch,
	StbC_Generic_Switch
	} StbT_Node_Vendor_Type;

	/* Models can operate with a simulation efficiency mode	*/
/* wherein, spanning tree bridge algorithm will not be	*/
/* run after the first couple of cycles. The following	*/
/* enumeration types define whether this mode is used.	*/
typedef enum StbT_Sim_Eff_Mode
	{
	StbC_Sim_Efficiency_Unset = -1,
	StbC_Sim_Efficiency_Disabled,
	StbC_Sim_Efficiency_Enabled
	} StbT_Sim_Eff_Mode;

/** Data Structures **/

/* Structure that defines the a filtering database entry.			*/
typedef struct StbT_Filtering_Info
	{
	OpT_Int64					station_address;
	int							vlan_id;
	int							port_no;
	Boolean						early_aging;
    double                      time_stamp;
	struct StbT_Filtering_Info* next;
	} StbT_Filtering_Info;

/* Structure that defines bridge related information.				*/
typedef struct
	{
	OpT_uInt64      			bridge_id;
	OpT_uInt64					designated_root;
	int                         root_port;
	double						root_path_cost;
	double						max_age;
	double						hello_time;
	double						forward_delay;
	double						bridge_max_age;
	double						bridge_hello_time;
	double						bridge_forward_delay;
	Boolean						topology_change_detected;
	Boolean						topology_change;
	double						topology_change_time;
	double						hold_time;
	} StbT_Bridge_Data;

/* Structure that defines bridge related information per spanning	*/
/* tree instance for MSTP bridges.									*/
typedef struct
	{
	OpT_uInt64      			bridge_id;
	OpT_uInt64					regional_root_id;
	int                         root_port;
	int							int_root_path_cost;
	int							remaining_hops;
	} MstpT_Bridge_Data;

/* Structure that defines bridge related CIST specific information	*/
/* for MSTP bridges.												*/
typedef struct
	{
	OpT_uInt64					root_id;
	int							ext_root_path_cost;
	Boolean						topology_change;
	} MstpT_Bridge_Cist_Data;

/* Structure that defines the record of each supported VLAN on a	*/
/* port.															*/
typedef struct StbT_Port_Vlan_Record
	{
	Boolean						vlan_tagging;
	int							priority;
	int							cost;
	} StbT_Port_Vlan_Record;

/* Structure to store stathandles for one VLAN.						*/
typedef struct
	{
	OmsT_Dim_Stat_Handle		local_traffic_received_in_pkts_handle;
	OmsT_Dim_Stat_Handle 		local_traffic_dropped_in_pkts_handle;
	OmsT_Dim_Stat_Handle		local_traffic_sent_in_pkts_handle;
	OmsT_Dim_Stat_Handle      	local_broadcast_traffic_dropped_in_pkts_handle;
	OmsT_Dim_Stat_Handle      	local_traffic_received_in_bits_handle;
	OmsT_Dim_Stat_Handle      	local_traffic_dropped_in_bits_handle;
	OmsT_Dim_Stat_Handle      	local_traffic_sent_in_bits_handle;
	OmsT_Dim_Stat_Handle      	local_broadcast_traffic_dropped_in_bits_handle;
	OmsT_Dim_Stat_Handle      	global_traffic_received_in_pkts_handle;
	OmsT_Dim_Stat_Handle      	global_traffic_dropped_in_pkts_handle;
	OmsT_Dim_Stat_Handle      	global_traffic_sent_in_pkts_handle;
	OmsT_Dim_Stat_Handle      	global_broadcast_traffic_dropped_in_pkts_handle;
	OmsT_Dim_Stat_Handle   		global_traffic_received_in_bits_handle;
	OmsT_Dim_Stat_Handle      	global_traffic_dropped_in_bits_handle;
	OmsT_Dim_Stat_Handle   		global_traffic_sent_in_bits_handle;
	OmsT_Dim_Stat_Handle      	global_broadcast_traffic_dropped_in_bits_handle;
	double						traffic_received_last_stat_update_time;
	double						traffic_sent_last_stat_update_time;
	double						traffic_dropped_last_stat_update_time;
	OmsT_Bgutil_Routed_State*	received_bgutil_routed_state_ptr;
	OmsT_Bgutil_Routed_State*	sent_bgutil_routed_state_ptr;
	OmsT_Bgutil_Routed_State*	drop_bgutil_routed_state_ptr;
	} StbT_Vlan_Shdl_Info;

/* Structure that defines the configuration record for supported	*/
/* VLANs.															*/
typedef struct StbT_Vlan_Config
	{
	int							vid;
	char*						name;
	int							bridge_priority;
	StbT_Vlan_Shdl_Info*		stat_info_ptr;
	} StbT_Vlan_Config;

/* Structure that defines the table of the configurations records	*/
/* of all supported VLANs on a bridge/switch.						*/
typedef struct StbT_Vlan_Config_Table
	{
	int							table_size;
	StbT_Vlan_Config*			vlan_config_arr;
	} StbT_Vlan_Config_Table;

/* Structure that contains the parameters of a single output port	*/
/* queue. When QoS support is enabled, forwarded packets are mapped	*/
/* to output port queues based on their user priority and dequeued	*/
/* based on the queuing scheme used by that port.					*/
typedef struct StbT_Port_Queue_Config
	{
	int							row_index;
	int							priority;
	Boolean						llq_flag;	
	int							max_packets;
	double						weight;
	} StbT_Port_Queue_Config;

/* Structure that contains QoS related parameters of a port			*/
/* including the array of the queues used during output queuing.	*/
typedef struct StbT_Port_QoS_Config
	{
	int							port_strm_index;
	int							port_up;		
	int							mac_header_size;
	int							tag_size;
	int							ifs_size;
	StbT_Queuing_Scheme			scheme;
	int							queue_count;
	int							pkt_count;
	double						link_speed;
	double						mac_service_end_time;
	int							up_to_queue_mapping_arr [STBC_QOS_UP_COUNT];
	StbT_Port_Queue_Config**	queue_config_arr;
	OmsT_Qm_Info*				qm_info_ptr;
	} StbT_Port_QoS_Config;

/* Structure that contains RSTP specific port parameters, which		*/
/* will be created and used only by nodes running RSTP.				*/
typedef struct	StbT_RSTP_Port_Config
	{
	RstpT_Port_Role				port_role;
	Boolean						oper_ptp_mac;
	Boolean						oper_edge;
	Boolean						synced;
	Boolean						proposing;
	Boolean						proposed;
	Boolean						sync;
	Boolean						agreed;
	Boolean						new_info;
	int							tx_count;
	double						tx_count_update_time;
	double						protocol_migration_time;
	double						recent_root_time;
	double						recent_backup_time;
	double						root_forward_expiry_time;
	double						tc_time;
	RstpT_Fast_Start_Mode		admin_edge;
	} StbT_RSTP_Port_Config;

/* Structure that defines the port map table.						*/
typedef struct StbT_Port_Map
	{
	int 						mapped_port;
	Boolean		 				connected;
	Boolean 					active;
	char*						name;
	int							priority;
	int							cost;
	StbT_Mac_Type				port_mac_type;
	OmsT_Pr_Handle				mac_proc_record;
	StbT_Vlan_Port_Type			type;
	int							pvid;
	StbT_Port_Vlan_Record**		supported_vlans_arr;
	Objid						connected_link_objid;
	StbT_STP_Version			port_protocol;
	StbT_RSTP_Port_Config*		port_rstp_config_ptr;
	StbT_Port_QoS_Config*		qos_config_ptr;
	StbT_Aggregation_Protocol	aggregation_protocol;
	Boolean						grouped;
	int                         category;
	} StbT_Port_Map;

/* Structure that defines port related information for bridges		*/
/* running STP or RSTP.												*/
typedef struct
	{
	int							port_id;
	int							path_cost;
	OpT_uInt64					designated_root;
	int							designated_cost;
	OpT_uInt64					designated_bridge;
	int							designated_port;
	Boolean						topology_change_acknowledge;
	Boolean						config_pending;
	StbT_RSTP_Port_Config*		port_rstp_config_ptr;
	} StbT_Port_Data;

/* Port parameters used by MSTP that are common for CIST and all	*/
/* MSTIs.															*/	
typedef struct
	{
	Boolean						oper_ptp_mac;
	Boolean						oper_edge;
	RstpT_Fast_Start_Mode		admin_edge;
	Boolean						config_pending;
	Boolean						tc_ack;
	Boolean						info_internal;
	int							tx_count;
	double						tx_count_update_time;	
	double						protocol_migration_time;
	} MstpT_Port_Data;

/* Per port per spanning tree parameters used by MSTP.				*/
typedef struct MstpT_Port_Data_Per_Tree
	{
	int							port_id;
	int							path_cost;
	OpT_uInt64					regional_root;
	OpT_uInt64					designated_bridge;
	int							designated_port;
	int							int_root_path_cost;
	int							remaining_hops;
	OpT_uInt64					rppv_rrid;
	int							rppv_irpc;
	RstpT_Port_Role				port_role;
	int							state;
	Boolean						synced;
	Boolean						proposing;
	Boolean						proposed;
	Boolean						sync;
	Boolean						agree;
	Boolean						agreed;
	Boolean						new_info;
	Boolean						changed_master;
	Boolean						forward_delay_active;
	Boolean						message_age_active;
	int							message_seq_num;
	Evhandle					message_age_evh;
	Evhandle					forward_delay_evh;
	Evhandle					root_forward_evh;
	Evhandle					designated_forward_evh;
	double						recent_root_time;
	double						recent_backup_time;
	double						root_forward_expiry_time;
	double						forward_delay_expiry_time;
	double						tc_time;
	double						message_age_value;
	} MstpT_Port_Data_Per_Tree;

/* Per port CIST specific parameters used by MSTP.					*/
typedef struct MstpT_Port_Cist_Data
	{
	OpT_uInt64					designated_root;
	int							ext_root_path_cost;
	int							rppv_erpc;
	} MstpT_Port_Cist_Data;

/* Data structure that represents MSTI configuration messages used	*/
/* in MST BPDUs.													*/
typedef struct MstpT_MSTI_Config_Msg
	{
	int							msti_flags;
	OpT_uInt64					msti_regional_root_id;
	int							msti_int_root_path_cost;
	int							msti_bridge_priority;
	int							msti_port_priority;
	int							msti_remaining_hops;
	} MstpT_MSTI_Config_Msg;

/* Structure that defines a Configuration BPDU.						*/
typedef struct
	{
	OpT_uInt64					root_id;
	double						root_path_cost;
	OpT_uInt64					bridge_id;
	int							port_id;
	double						message_age;
	double						max_age;
	double						hello_time;
	double						forward_delay;
	Boolean						topology_change_acknowledgement;
	Boolean						topology_change;
	} StbT_Config_Bpdu;

/* Structure that defines a MST BPDU.								*/
typedef struct
	{
	OpT_uInt64					root_id;
	OpT_uInt64					regional_root_id;
	OpT_uInt64					bridge_id;
	int							port_id;
	int							ext_root_path_cost;
	int							int_root_path_cost;
	MstpT_MSTI_Config_Msg*		msti_config_msg_arr;
	int							remaining_hops;
	double						message_age;
	double						max_age;
	double						hello_time;
	double						forward_delay;
	Boolean						topology_change_acknowledgement;
	Boolean						topology_change;
	} StbT_Mst_Bpdu;

/* Structure that specifies the status flag which can be busy/free	*/
/* depending on the process.										*/
typedef struct
	{
	int 						flag;
	} StbT_Busy_Status_Indication;

/* Structure that is used by PVSTP to share vlan index, bpdu list   */
/* pointer and the process busy status indicator between 			*/
/* bridge_dispatch and the pvst_bpe processes.						*/
typedef struct
	{
	int 						vlan_index;
	List* 						bpdu_list;
	StbT_Busy_Status_Indication* bbptr;
	} PvstpT_Vlan_Variables;

/* Data structure used for connected ports. Contained information	*/
/* is shared by all the bridge related processes.					*/
typedef struct
	{
	int							state;
	int							strm_index;
	int*						pvst_state_arr;
	MstpT_Port_Data_Per_Tree*	tree_info;
	} StbT_Port_Data_Shared;

/* Structure that defines general information shared between parent	*/
/* and child processes.												*/
typedef struct StbT_General_Shared
	{
	char*						bridge_name;
	OpT_uInt64					bridge_id;
    int                         num_ports;
    int                         actual_num_ports;
    int                         all_ports;
	int							bridge_max_hops;
	double						bpdu_service_rate;
	double						packet_service_rate;
	double						bridge_max_age;
	double						bridge_forward_delay;
	double						bridge_hello_time;
	double						bridge_hold_time;
	double						bridge_aging_time_def;
	double						bridge_aging_time_cur;
    StbT_Filtering_Info**       filtering_database;     
	StbT_Sim_Eff_Mode			sim_efficiency;
	OmsT_Pr_Handle				own_process_record_handle;
	StbT_STP_Version			stp_version;
	StbT_Vlan_Type              vlan_scheme;
	StbT_Vlan_Learning_Mode		vlan_learning_mode;
	StbT_Tree_Creation_Mode		tree_creation_mode;
	StbT_Vlan_Config_Table*		vlan_config_table;
	Boolean						qos_enabled;
	StbT_Queuing_Scheme			default_queuing_scheme;
	Prohandle					link_aggregation_proh;
	Boolean						pending_failrec_intrpt;
	StbT_Node_Vendor_Type		vendor_info;
	} StbT_General_Shared;

/* Structure that carries pointers to all the shared information.	*/
typedef struct
	{
	StbT_General_Shared 		*g_ptr;
	StbT_Port_Map 				*p_ptr;
	StbT_Port_Data_Shared 		*s_ptr;
	} StbT_Module_Wide_Shared;

/* Structure used as argument memory while invoking the link		*/
/* aggregation protocol to determine the destination stream of a	*/
/* data packet to send.												*/
typedef struct
	{
	Packet*				packet;
	OpT_Int64			src_mac_addr;
	OpT_Int64			dest_mac_addr;
	StbT_Packet_Type	packet_type;
	int					mac_client_port_no;
	int					dest_stream;
	Boolean				distributing;
	} StbT_Agg_Proto_Argmem;

/* Structure that populates the "serviced_pkt_info" field of the	*/
/* "bridge_indication" ICI, which is used to convey information		*/
/* for each packet that are queued, seviced and forwarded by the	*/
/* bridge/switch processes.											*/
typedef struct
	{
	OpT_Int64			src_addr;
	int					port_no;
	OpT_Int64			dest_addr;
	int					protocol_type;
	int					in_strm;
	int					pvid;
	int					user_priority;
	double				time_stamps;
	OpT_Int64			hsrp_vmac_addr;
	HsrpT_Info*			hsrp_info_ptr;
	} StbT_Serviced_Packet_Info;

/* Structure that defines timer related information.				*/
typedef struct
	{
	Boolean		active;
	double		value;
	} StbT_Timer_Info;

/* Structure that specifies the timer code entry.					*/
typedef struct
	{
	int 						code;
	} StbT_Timer_Code_Entry;


/** Global Variables		**/

/* The flag that indicates whether the header of the file into		*/
/* which the spanning tree information is written is created.		*/
extern Boolean	stp_info_header_written;

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif /* _BRIDGE_HEADER_H_INCLUDED_ */
