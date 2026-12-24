/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/lane_v2.h (12306 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ref/src/ams_ipif_v4.pr.c.
 */


/****************************************/
/*      Copyright (c) 1986-2008       	*/
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/


/* Protect against multiple includes. 	*/
#ifndef	_LANE_H_INCLUDED_
#define _LANE_H_INCLUDED_

#include <ams_interfaces_v2.h>
#include <ams_atm_interfaces_v3.h>
#include <ams_atm_api.h>

#if defined (__cplusplus)
extern "C" {
#endif

/* The Aging time is used in order to age	*/
/* the ARP cache entries in the client		*/
/* When an LEC is ready to send a packet,	*/
/* it checks the cache entry time stamp		*/
/* with the current time. If this exceeds	*/
/* the aging time, the entry is deleted 	*/
/* and is assumed not to exist				*/
#define	LANEC_AGING_TIME			120.0
#define	LANEC_FORWARD_DELAY_TIME	15.0

/* Maximum number of retries in order to 	*/
/* resolve an unknown destination in an LEC	*/
#define LANEC_MAX_RETRY_COUNT		0

/* Timeout value before another ARP request	*/
/* should be sent from the LEC to the LES	*/
#define	LANEC_ARP_RESPONSE_TIMER	1

/* Peak cell rate used to setup a traffic	*/
/* contract for control connections			*/
#define	LANEC_CONTROL_MAX_DATA_RATE	100.0

/* Timeout used for most control request	*/
/* and responses in all the LANE entities	*/
#define	LANEC_CONTROL_TIMER			120.0

/* Initial value of the retry counter		*/
#define	LANEC_INITIAL_RETRY_COUNT	0

/* Jitter interval to the start time of the	*/
/* LANE client								*/
#define LANEC_CONTROL_VCC_START_TIME_JITTER	0.5

#define	LANEC_MAX_UNK_FRAME_COUNT	10.0
#define	LANEC_MAX_UNK_FRAME_TIME	1.0

/* Timeout for data direct VCC's			*/
#define	LANEC_INACTIVE			-10
#define	LANEC_VCC_TIMER			120.0

#define	LANEC_MAC_PROXY			-99

/* Constants used for the LAN types */
#define	LMSC_LAN_TYPE_ETHERNET					15
#define	LMSC_LAN_TYPE_TOKEN_RING				25

/* Constants used in LAN destination 		*/
/* formats to indicate whether the enclosed	*/
/* address is a MAC address or a route desc.*/
#define LANEC_TAG_MAC_ADDRESS		1 
#define	LANEC_TAG_ROUTE_DESCR		2

/* Special MAC Address used for the BUS		*/
#define	LANEC_BUS_MAC_ADDRESS	1111

/* Special broadcast addresses				*/
#define	LANEC_BROADCAST				-1
#define	LANEC_BRIDGE_BROADCAST		-2

/* LEC Status indication values				*/
#define	LEC_UNINITIALIZED			15
#define	LEC_INITIALIZED				35
#define	LEC_UNABLE_TO_INIT			55

/* Interrupt Codes							*/
#define	LM_LEC_INITIALIZE			100
#define	LM_LEC_REGISTER				101
#define	LM_LEC_TOPOLOGY				102
#define	LEC_DATA_IND				103
#define	LANEC_BRIDGE_DB_CHECK 		104

/* Default CBR QoS Parameters				*/
#define LANEC_DEFAULT_CBR_CDV		10
#define LANEC_DEFAULT_CBR_MAXCTD	200
#define LANEC_DEFAULT_CBR_CLR		3e-07

/* Standard MACROS used in all LANE models	*/
#define	BEGSIM	(op_intrpt_type () == OPC_INTRPT_BEGSIM)
#define	STRM	(op_intrpt_type () == OPC_INTRPT_STRM)
#define	SELF	(op_intrpt_type () == OPC_INTRPT_SELF)
#define	REMOTE	(op_intrpt_type () == OPC_INTRPT_REMOTE)
#define	STAT	(op_intrpt_type () == OPC_INTRPT_STAT)

/* Control Frame Flag Values				*/
#define	LANEC_FLAG_REMOTE_ADDR		40
#define	LANEC_FLAG_PROXY			41
#define	LANEC_TOPO_CHANGE			42
#define	LANEC_NO_TOPO_CHANGE		43	

/* Different VCC types						*/
#define	LANEC_CONT_DIRECT_VCC		400
#define	LANEC_MCAST_SEND_VCC		401
#define	LANEC_MCAST_FOR_VCC			402
#define	LANEC_DATA_DIRECT_VCC		403

/* Event Codes								*/
#define	LANEC_INITIALIZE			1000
#define	LANEC_REGISTER				1001
#define	LANEC_UNREGISTER			1002
#define	LANEC_PROXY					1003
#define	LANEC_CONT_DIREC_CONN_IND	1004
#define	LANEC_MCAST_FOR_SETUP_REQ	1005
#define	LANEC_MCAST_SEND_CONN_IND	1006
#define	LANEC_JOIN_RESPONSE			1007
#define	LANEC_ARP_RESPONSE			1008
#define	LANEC_RELEASE				1009
#define	LANEC_TIMEOUT				1010
#define	LANEC_BEGIN					1011

/* Connection status indicators 			*/
#define	LANEC_CONNECTED				2001
#define	LANEC_ESTAB_CONF_WAIT		2002
#define	LANEC_RELEASE_CONF_WAIT		2003
#define	LANEC_RELEASED				2004

/* Flag that indicate a PVC or SCV			*/
#define	LANEC_PVC					3001
#define	LANEC_SVC					3002

/* OP_CODE values in the control frames		*/
#define	LE_JOIN_REQUEST				1
#define	LE_JOIN_RESPONSE			2
#define	READY_QUERY					3
#define	READY_IND					4
#define	LE_REGISTER_REQUEST			5
#define	LE_REGISTER_RESPONSE		6
#define	LE_UNREGISTER_REQUEST		7
#define	LE_UNREGISTER_RESPONSE		8
#define	LE_ARP_REQUEST				9		
#define	LE_ARP_RESPONSE				10
#define	LE_TOPOLOGY_REQUEST			11

/* Attributes for unspecified settings		*/
#define LANEC_STATUS_UNSPEC			-1
#define	LANEC_LECID_UNSPEC			-2
#define	LANEC_ROUTE_UNSPEC			-3
#define	LANEC_CONN_TYPE_UNSPEC		-4
#define	LANEC_ADDRESS_UNSPEC		-5
#define	LANEC_SAP_ID_ANY			-6
#define	LANEC_CONN_UNSPEC			-7
#define	LANEC_MAC_ADDR_UNSPEC		-8
#define	LANEC_RETRY_COUNT_UNSPEC	-9
#define	LANEC_TIMER_UNSPEC			-10

/* Status codes used in the control frames	*/
#define	LANEC_SUCCESS				0
#define	LANEC_INV_REQ				2
#define	LANEC_DUPL_LD				3
#define	LANEC_DUPL_ATM_ADDR			4
#define	LANEC_INSUFF_RESOUR			5
#define	LANEC_ACCESS_DENIED			6
#define	LANEC_INV_REQID				7
#define	LANEC_INV_LD				8
#define	LANEC_INV_ATM_ADDR			9
#define	LANEC_NO_CONF				10
#define	LANEC_INSUFF_INFO			11

/* Different address types for registration	*/
#define	LANEC_UNICAST				40
#define	LANEC_MULTICAST				41

/* Animation colors */
#define	LANEC_BLUE					0
#define	LANEC_RED					1
#define	LANEC_YELLOW				2
#define	LANEC_GREEN					3

/* Connection reference shared by all LANE	*/
/* processes								*/
extern int		lane_conn_ref;

/* Global VCC count for statistics			*/
extern int		global_vcc_count;

/* Structure that contains information		*/
/* shared between the LEC and the LEC_Join	*/
/* process									*/
typedef struct
	{
	int			le_status;
	int			le_client_atm_address;
	int			le_lan_type;
	int			le_max_frame_size;
	int			le_client_mac_address;
	char		le_elan_name[50];
	int			le_control_timeout;
	int			le_les_atm_address;
	int			le_bus_atm_address;
	int			le_max_unknown_frame_count;
	double		le_max_unknown_frame_time;
	double		le_vcc_timeout_period;
	int			le_max_retry_count;
	int			le_lecid;
	double		le_aging_time;
	double		le_forward_delay_time;
	Boolean		le_topology_change;
	double		le_arp_response_time;
	double		le_path_switching_delay;
	int			le_mcast_send_VCC_type;
	int			le_mcast_send_VCC_avgrate;
	int			le_mcast_send_VCC_pkrate;
	double		le_connection_completion_timer;
	List*		le_vcc_list;
	double		le_join_timeout;
	Objid		le_call_control_objid;
	int			le_aal_type;
	int			le_qos_class;
	AmsT_Neighbor_Data* nbr_data_ptr;
	AmsT_Traf_Parms*	le_traf_parms;
	AmsT_QoS_Parms*		le_qos_parms;
	int			le_to_call_control_stream;
	Objid		le_high_objid;
	} LaneT_LEC_Info;

/* Structure used to store the event type 	*/
/* and the packet that has to be passed		*/
/* between the LEC and LEC_Join during an 	*/
/* event 									*/
typedef struct
	{
	int 		event;
	Packet*		pkptr;
	} LaneT_Event;

/* Structure used to store information 		*/
/* about every connection					*/
typedef struct
    {
    int                     conn_ref;
    int                     conn_status;
    AtmT_Connection_Handle  atm_conn_handle;
    int                     dest_atm_address;
    int                     conn_type;
    List*                   packet_queue_ptr;
    Evhandle                conn_timer;
    Ici*                    lane_handle_iciptr;
    int                     timer_code;
    int                     pvc_status_flag;
	double					spvx_deletion_time;
    } LaneT_Connection;

/* Structure used for storing an ELAN name	*/
typedef struct
	{
	char		elan_name [550];
	} LaneT_Elan_Container;

/* Structure used to store the descriotion	*/
/* of a LAN destination						*/
typedef struct
	{
	int			tag;
	int			mac_address;
	int			route_descriptor;
	} LaneT_LD_Format;

/* Members of the emulated LAN				*/
typedef struct
	{
	int			elan_mac_address;
	int			elan_atm_address;
	} LaneT_Elan_Element;

/* Addresses registered per emulated LAN	*/
typedef struct
	{
	int			reg_mac_address;
	int			reg_atm_address;
	} LaneT_Reg_Element;

/* ARP cache entries at the LEC				*/
typedef struct
	{
	int			dest_mac_address;
	int			dest_atm_address;
	double		time_stamp;
	} LaneT_ARP_Cache;

/* Main packet queue at the LEC				*/
typedef struct
	{
	List*		stored_pkt_list;
	int			retry_count;
	int			dest_mac_address;
	Evhandle	timer_handle;
	int			timer_code;
	} LaneT_Packet_Queue;


/* Functions that are in the external file	*/
void				lane_error (const char proc_model_name[50], int pid, const char *msg0, const char *msg1, const char *msg2);
LaneT_Connection*	lane_conn_find (List* conn_set, int dest_addr, int qos_type, int aal_num, int vcc_type);
LaneT_Connection*	lane_conn_find_ref (List* conn_set, int conn_ref);
void 				lane_send_setup_request (AtmT_Connection_Handle, int dest_addr, 
							int vcc_type, int conn_ref, List* vcc_lptr, 
							AmsT_Traf_Contract* traf_con_ptr, char* PRG_ARG_UNUSED(elan_name), 
							int source_atm_addr, int qos_class, 
							AmsT_QoS_Parms* qos_params_ptr, int aal_type,
							int dest_sap, int pvc_status, double spvx_deletion_time);
Packet* 			lane_create_control_frame (int frame_type, int trans_id, int lan_type, int status,
						int req_lecid, int flag, int source_ld_tag, int source_ld_mac_addr,
						int dest_ld_tag, int dest_ld_mac_addr, int max_frame_size,
						int source_addr, int send_addr);
void 				lane_send_frame (Packet* data_pkptr, List* vcc_lptr, int dest_atm_addr,
						int qos_type, int aal_type, int vcc_type);
LaneT_Connection* 	lane_connection_open (List* conn_list, int conn_ref, int conn_status, 
										  int dest_addr, int conn_type, int pvc_status_flag);
LaneT_LD_Format* 	lane_create_ld_format (int tag_value, int mac_address, int route_desc);
void 				lane_sap_id_obtain (int atm_address, const char * proto_name, 
										const char * elan_name, int* sap_id);
void 				lane_conn_set_print (List* conn_list);
void 				lane_neighbor_objid_obtain (Objid object_id, int* object_id1, 
												int* object_id2, const char * proto_name);
void 				lane_convert_type_to_string (int conn_type, char* name_str);
void				lane_issue_release_request (int conn_ref, List* conn_lptr);
void				lane_send_release_request(int lane_conn_ref, List* conn_list);
void				lane_conn_delete_ref(List* conn_list, int conn_ref);
void				lane_destroy_control_frame(Packet* ptr);

/** Lane notification log support **/
void 				lane_notification_log_init (void);
void 				lane_cannot_find_les_log_write (const char* proto_name, const char* elan_name);
void 				lane_destroy_packets_existing_conn_log_write (void);
void 				lane_destroy_packet_log_write (const char* elan_name);
void 				lane_received_release_control_vcc (const char* elan_name);
void 				lane_join_failure_log_write (const char* elan_name, int lan_type);
void		 		lane_found_many_servers_log_write (const char* elan_name);
void				lane_invalid_frame_received_log_write (const char* pk_format, SimT_Pk_Id pk_id);
/** lane_gw.ex.c function prototype */
int 				lane_atm_layer_find (int lane_objid);
void 				lane_neighbor_query (void* collection_state_ptr, void* objptr, void* neighbor_listptr);
void				lane_object_useful_query (void* collection_state_ptr, void* neighbor_objptr, Boolean* useful_status);
void 				lane_through_neighbor_query (void* collection_state_ptr, void* neighbor_objptr, Boolean* through_status);
void 				lane_node_collection_handler (void* collection_state_ptr, void* neighbor_objptr);
void 				lane_dealloc_handler (void* object_ptr);
int					lane_link_tx_rx_find  (int mac_objid, Boolean tx_ind);
void 				lane_link_neighbor_query (void* collection_state_ptr, void* objptr, void* neighbor_listptr);
void 				lane_link_object_useful_query (void* collection_state_ptr, void* neighbor_objptr, Boolean* useful_status);
void 				lane_link_through_neighbor_query (void* collection_state_ptr, void* neighbor_objptr, Boolean* through_status);
void 				lane_link_node_collection_handler (void* collection_state_ptr, void* neighbor_objptr);
void 				lane_link_dealloc_handler (void* object_ptr);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif /* _LANE_H_INCLUDED_ */
