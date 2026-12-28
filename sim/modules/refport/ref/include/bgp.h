/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/bgp.h (30054 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/** This header file includes all predefined values and data structures **/
/** used in the bgp_dispatch and bgp4_conn process models.				**/


/****************************************/
/*      Copyright (c) 1986-2008       	*/
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef	_BGP_H_INCLUDED_
#define _BGP_H_INCLUDED_

#include "tcp_api_v3.h"
#include "ip_cmn_rte_table.h"
#include "ip_rte_support.h"
#include <oms_routing_convergence.h>
#include <math.h>
#include <prg_bin_hash.h>

/* Visual C++ 6.0 does not have math constants	*/
#ifndef M_LN2
#define M_LN2		0.69314718055994530942
#endif


#if defined (__cplusplus)
extern "C" {
#endif

#define BGPC_TCP_ABORT					 	0
#define BGPC_PROCESS_START					-11
#define BGPC_CONNECT_RETRY_TIMER_EXPIRY		-12
#define BGPC_KEEP_ALIVE_TIMER_EXPIRY		-13
#define BGPC_HOLD_TIMER_EXPIRY				-14
#define BGPC_DUPLICATE_CONN_CLOSE			-15
#define BGPC_RECOVERY_WAIT_EXPIRY			-16
#define BGPC_RESTART_TIMER_EXPIRY			-17
#define BGPC_SCAN_NEIGHBOR_DOWN				-18

/**** Invalid and Unspecified values. ********/
#define BGPC_AS_NUM_AUTO_ASSGN			-1
#define BGPC_DEFAULT_AS_NUMBER			0
#define BGPC_INVALID_CONFED_ID			-1

/** Symbol maps for the EBGP multihop field **/
#define BGPC_NO_EBGP_MULTIHOP			-1
#define BGPC_DEFAULT_EBGP_MULTIHOP		-2

/* Default values of Hold timer and Multi exit discriminator.			*/
#define	BGPC_DEFAULT_LOCAL_PREF			100
#define BGPC_LOCAL_PREF_UNSET			-1	
#define BGPC_DEFAULT_MULTI_EXIT_DISC	0
#define	BGPC_MULTI_EXIT_DISC_UNSET		-1	
#define BGPC_DEFAULT_DEGREE_OF_PREF		100
#define BGPC_IGP_LOCAL_PREF				100
#define BGPC_DEFAULT_LOCAL_RTE_WEIGHT	32768

/* Well-known Community values.				*/
#define BGPC_COMMUNITY_NO_EXPORT		0xFFFFFF01
#define BGPC_COMMUNITY_NO_ADVERTISE		0xFFFFFF02
#define BGPC_COMMUNITY_NO_EXPORT_SUBCONFED	0xFFFFFF03
#define BGPC_COMMUNITY_INTERNET			0

/* Possible values for the next hop self attribute */
#define BGPC_NEXT_HOP_SELF_DEFAULT		0
#define BGPC_NEXT_HOP_SELF_ENABLED		1
#define BGPC_NEXT_HOP_SELF_DISABLED		2

/* Typical timer values.												*/
#define BGPC_INITIAL_HOLD_TIMER_VALUE	240.0

/* Maximum number of retry attempts			*/
#define MAX_CONNECT_RETRY_COUNT			3

/* Peer id values for network reachability routes and redistributed routes*/
#define BGPC_NETWORK_REACHABILITY_PEER_ID 	-1
#define BGPC_REDIST_ROUTE_PEER_ID 			-2
#define BGPC_INITIAL_PEER_ID				 0
	
/* Size in bits of various fields inside the path attributes and other fields.			*/	
#define BGPC_PATH_ATTR_TYPE_SIZE		16	/* 1 byte of flags and 1 byte of type code.	*/
#define BGPC_PATH_ATTR_LENGTH_SIZE		8	/* We assume we do not have attributes that	*/
											/* need two octets of length. 				*/		
#define BGPC_SEGMENT_TYPE_SIZE			8	/* AS_SET or AS_SEQ - 1 octet				*/
#define BGPC_SEGMENT_LENGTH_SIZE		8	/* V = 1 octet								*/	
#define BGPC_AS_NUMBER_SIZE				16	/* V = 2 octets								*/
#define	BGPC_IPV4_NEXT_HOP_SIZE			32	/* V = 4									*/
#define BGPC_IPV6_NEXT_HOP_SIZE			128	/* V = 16									*/		
#define BGPC_LOCAL_PREF_SIZE			32	/* V = 4									*/
#define	BGPC_MED_SIZE					32	/* V = 4									*/
#define BGPC_PATH_ORIGIN_SIZE			32	/* V = 1									*/
#define BGPC_ORIGINATOR_ID_SIZE			32  /* V = 4									*/
#define BGPC_CLUSTER_ID_SIZE			32	/* V = 4 									*/	 
#define BGPC_STD_COMM_NUMBER_SIZE		32	/* V = 4									*/
#define BGPC_EXT_COMM_NUMBER_SIZE		64  /* V = 8									*/	

#define BGPC_PREFIX_LEN_SIZE			8
#define BGPC_MP_AFI_SAFI_SIZE			24	/* AFI - 2 octets, SAFI - 1 octet			*/	
#define BGPC_MP_NEXT_HOP_LEN_SIZE		8	
#define BGPC_MP_RTE_DIST_SIZE			64 
#define BGPC_MP_NLRI_LEN_SIZE			8
#define BGPC_MP_VPNV4_NLRI_LABEL_SIZE	24 /* Defined in RFC-3107						*/	
	
/* Packet formats used by BGP.											*/
#define BGPC_OPEN_PACKET				"bgp_open_packet"
#define BGPC_UPDATE_PACKET				"bgp_update_packet"
#define BGPC_KEEPALIVE_PACKET			"bgp_keepalive_packet"
#define BGPC_NOTIFICATION_PACKET		"bgp_notification_packet"

/* Define the MRAI timer for IBGP - hardwired for now */ 
#define 	BGPC_MRAI_TIMER_FOR_IBGP			30
#define		BGPC_MRAI_TIMER_JITTER				0.001

/* Define symbol mapping for fast-external-fallover */
#define     BGPC_FAST_EXTERNAL_FALLOVER			0

/* Macro defined to compare return values of a MRAI compliance checker */
#define BGPC_MRAI_COMPLIANT 	OPC_TRUE
#define BGPC_MRAI_NONCOMPLIANT  OPC_FALSE

/* Address family IDs (assigned by IANA)	*/
#define	BGPC_AFI_IPV4				1
#define BGPC_AFI_IPV6				2
#define BGPC_SAFI_VPNV4				128
#define BGPC_SAFI_UNICAST			1		

/* Macros defining the hash key sizes for the different binary hashes   */
/* we maintain each Address Family type within the MRAI delayed hash.   */
/* When introducing the MP-BGP support for new Address Family, first    */
/* define the key size for a new hash here. As long as the hash keys    */
/* are of different lengths, maintaining separate binary hashes for     */
/* address family is more memory-efficient. 							*/
#define IPV4_MRAI_HASH_KEY_SIZE  	8 	/* 32 bits addr, 32 bits mask	*/
#define VPNV4_MRAI_HASH_KEY_SIZE 	16 /* 64 bits prefix, 64 bits RD	*/
#define IPV6_MRAI_HASH_KEY_SIZE		16 /* 128-bit v6 address			*/	

/* We also define the maximum dimension of an integer array used to      */
/* to build the key. This dimension will be the maximum key length in    */
/* bytes, divided by the size of integer (in bytes). We will use the     */
/* dimension to set aside an integer array spanning a contiguous area    */
/* memory big enough to contain any binary key we may need to generate.  */
/* This array will be statically allocated memory, since we want to      */
/* avoid using dynamic memory for structures as short-lived as a hash    */
/* lookup. Being static, we need to hardwire its dimension before runtime*/
#define MAX_MRAI_KEY_BUFFER_DIM 	4


/* A BGP connection process is started between each neighbor who wish 	*/
/* to exchange routing information. A new data type which can contain	*/
/* the different status indicators is defined here.						*/
typedef enum BgpT_Tcp_Conn_Status
	{
	BgpC_TcP_Conn_None = TCPC_IND_NONE,
	BgpC_TcP_Conn_OpenRequested = TCPC_IND_SEG_FWD,
	BgpC_TcP_Conn_Established = TCPC_IND_ESTAB,
	BgpC_TcP_Conn_Closed = TCPC_IND_CLOSED,
	BgpC_TcP_Conn_Aborted = TCPC_IND_ABORTED,
	BgpC_TcP_Fin_Received = TCPC_IND_FIN_RECEIVED
	} BgpT_Tcp_Conn_Status;

/* The BGP connection process can be in any of the Six states at any 	*/
/* given time. It is always use to know the current state of any BGP	*/
/* process. This datatype will be define the different states that a 	*/
/* process could be in.													*/
typedef enum BgpT_Connection_State
	{
	BgpC_Connection_State_Idle,
	BgpC_Connection_State_Connect,
	BgpC_Connection_State_Active,
	BgpC_Connection_State_OpenSent,
	BgpC_Connection_State_OpenConfirm,
	BgpC_Connection_State_Established
	} BgpT_Connection_State;

/* A mapping of the state of the peer process from its internal 		*/ 
/* representation (stored as BgpT_Connection_State) to a printable		*/
/* character string format. Note that the index to the array matches 	*/
/* the value of corresponding enumerated constants.						*/
/* E.g., conn_state_array [BgpC_Connection_State_Idle] = "IDLE"			*/
extern  const char*	conn_state_array[];

/* The BGP process can receive different types of process from its 		*/
/* neighbor. This data type defines a enumerated list of all possible	*/
/* packet formats that the process could receive.						*/
typedef enum BgpT_Packet_Type
	{
	BgpC_Packet_Type_None,
	BgpC_Packet_Type_Open,
	BgpC_Packet_Type_KeepAlive,
	BgpC_Packet_Type_Update,
	BgpC_Packet_Type_Notification
	} BgpT_Packet_Type;

/* Define a enumerated type that lists the various unforced states		*/
/* in which the bgp process model can be								*/
typedef enum BgpT_State
	{
	BgpC_State_Init,
	BgpC_State_Init_Too,
	BgpC_State_Node_Failure,
	BgpC_State_Active
	} BgpT_State;

/* When a OPEN message is received, the parameters can either be		*/
/* acceptable or in acceptable for the receiver. The values of this		*/
/* data type indicate the acceptabilty status returned by the evaluating*/
/* function.															*/
typedef enum BgpT_Accept_Status
	{
	BgpC_Accept_Failure,
	BgpC_Accept_Success
	} BgpT_Accept_Status;

/* The BGP processes schedule different timers at different phases of	*/
/* connections. This datatype contains the enumerated values of all the	*/
/* Bgp timers.															*/
typedef enum BgpT_Timer_Type
	{
	BgpC_Timer_Connect_Retry,
	BgpC_Timer_Hold,
	BgpC_Timer_Keep_Alive,
	BgpC_Timer_Restart
	} BgpT_Timer_Type;

/* Notification Codes used when sending the notification message to peer*/
/* Specified in section 4.5 of RFC 1771.								*/
typedef enum BgpT_Error_Code
	{
	BgpC_Error_Code_Message_Header,
	BgpC_Error_Code_Open_Message,
	BgpC_Error_Code_Update_Message,
	BgpC_Error_Code_Hold_Time_Expiry,
	BgpC_Error_Code_FSM,
	BgpC_Error_Code_Max_Retries,
	BgpC_Error_Code_Tcp_Abort,/* VS*/
	BgpC_Error_Code_Fast_Fallover, 
	BgpC_Error_Code_Cease
	} BgpT_Error_Code;

/* Constants that indicate the type of BGP connection that is being		*/
/* established with the neighbor. If the AS numbers of the neighbors	*/
/* match then it is IBGP or else it is EBGP.							*/
/* The value BgpC_Conn_Type_Confed_Ebgp is used when the neighbor       */
/* belongs to another member AS in the same confederation.				*/
typedef enum BgpT_Conn_Type
	{
	BgpC_Conn_Type_None,
	BgpC_Conn_Type_Ibgp,
	BgpC_Conn_Type_Ebgp,
	BgpC_Conn_Type_Confed_Ebgp
	} BgpT_Conn_Type;

/* Constants that indicate the neighbor type. These are applicable only	*/
/* in a router that is configured to be a route reflector.				*/
typedef enum BgpT_Neighbor_Type
	{
	BgpC_Neighbor_Type_None,
	BgpC_Neighbor_Type_Client,
	BgpC_Neighbor_Type_Non_Client
	} BgpT_Neighbor_Type;

/* List of constants used with setting up route maps and other policy 	*/
/* information.															*/
typedef enum BgpT_Rtmap_Match_Property
	{
	BgpC_Rtmap_Match_Property_None,
	BgpC_Rtmap_Match_Property_IpAddress,
	BgpC_Rtmap_Match_Property_AsPath,
	BgpC_Rtmap_Match_Property_Community
	} BgpT_Rtmap_Match_Property;



/* Constants that define the attribute whose value could be changed		*/
/* based on the policy.													*/
typedef enum BgpT_Rtmap_Set_Attr
	{
	BgpC_Rtmap_Set_Attr_None,
	BgpC_Rtmap_Set_Attr_LocalPref,
	BgpC_Rtmap_Set_Attr_Med,
	BgpC_Rtmap_Set_Attr_DegreeOfPref,
	BgpC_Rtmap_Set_Attr_Community
	} BgpT_Rtmap_Set_Attr;

/* Constants that define the various set operations possible in a route map	*/
typedef enum BgpT_Rtmap_Set_Oper
	{
	BgpC_Rtmap_Set_Oper_SetAs,
	BgpC_Rtmap_Set_Oper_AddTo,
	BgpC_Rtmap_Set_Oper_SubtractFrom
	} BgpT_Rtmap_Set_Oper;


/* Ways the the value of the specified attribute can to match the 		*/
/* policy information													*/
typedef enum BgpT_Match_Condition
	{
	BgpC_Match_Condition_Equals,
	BgpC_Match_Condition_Contains,
	BgpC_Match_Condition_StartsWith,
	BgpC_Match_Condition_EndsWith
	} BgpT_Match_Condition;

typedef enum BgpT_Rtmap_Action
	{
	BgpC_Rtmap_Action_Permit,
	BgpC_Rtmap_Action_Deny,
	BgpC_Rtmap_Action_Default
	} BgpT_Rtmap_Action;


typedef enum BgpT_Update_Dir
	{
	BgpC_Update_Dir_In,
	BgpC_Update_Dir_Out
	} BgpT_Update_Dir;

#define	BGPC_CONN_AF_FLAG_SEND_COMM_EBGP			((OpT_uInt32) (0x01 << 0))
#define BGPC_CONN_AF_FLAG_SEND_COMM_IBGP			((OpT_uInt32) (0x01 << 1))
#define BGPC_CONN_AF_FLAG_SEND_EXTCOMM_EBGP			((OpT_uInt32) (0x01 << 2))
#define BGPC_CONN_AF_FLAG_SEND_EXTCOMM_IBGP			((OpT_uInt32) (0x01 << 3))
#define BGPC_CONN_AF_FLAG_NHS						((OpT_uInt32) (0x01 << 4))
#define BGPC_CONN_AF_FLAG_DIO						((OpT_uInt32) (0x01 << 5))
#define BGPC_CONN_AF_FLAG_RR_CLIENT					((OpT_uInt32) (0x01 << 6))
#define BGPC_CONN_AF_FLAG_CLI_TO_CLI_REFL			((OpT_uInt32) (0x01 << 7))	
#define BGPC_CONN_FLAG_ALLOW_AS_IN			((OpT_uInt32) (0x01 << 1))
#define BGPC_CONN_FLAG_AS_OVERRIDE			((OpT_uInt32) (0x01 << 2))

/* AFI: Address Family Identifier used for MP-BGP and should be		*/
/* set to "1", while using BGP/MPLS VPNs.				*/
/* Values set as defined in RFC1700/3232				*/
typedef enum BgpT_Addr_Family
	{
	BgpC_Ipv4_Address	= 0,
	BgpC_Vpnv4_Address	= 1,
	BgpC_Ipv6_Address, 
	BgpC_Addr_Family_Count /* always keep last */
	}BgpT_Addr_Family;

/* Enumerator for different Extended communities in BGP 		*/
typedef enum BgpT_Ext_Com_Type
	{
	BgpC_Route_Origin		= 0,
	BgpC_Route_Target
	}BgpT_Ext_Com_Type;

typedef InetT_Address_Range		BgpT_Ip_Prefix;	

/* VPNv4 address used for BGP/MPLS VPNs RFC 2547bis, made from		*/
/* IPv4 address and Route distinguisher configured.					*/

typedef struct  BgpT_Vpnv4_Prefix
	{
	/* Ipv4 Address							*/
	BgpT_Ip_Prefix*			ipv4_address;

	/* VPN Route Distinguisher, configured by the Service Provider	*/
	/* VPN-Route Distinguisher, used while using BGP/MPLS VPNs	*/
	/* Consists of:							*/
	/* Autonomous System number or IP address configured		*/
	/* IP Address converted to Int using ip_address_to_int_convert	*/	
	/* And,								*/
	/* Administrative Number assigned by the Service Provider	*/	
	struct IpT_Route_Distinguisher*	route_distinguisher;
	}BgpT_Vpnv4_Prefix;

typedef struct BgpT_Mp_Prefix
	{
	BgpT_Addr_Family		address_family_id; 	
	union
		{
		BgpT_Ip_Prefix*		ip_address;
		BgpT_Vpnv4_Prefix*	vpnv4_address;
		} address;

	MplsT_Label				bottom_label;
	} BgpT_Mp_Prefix;

typedef struct BgpT_Mp_Reach_Nlri 
	{
	OpT_uInt16				address_family_id; 
	OpT_uInt8				sub_address_family_id;
	InetT_Address			nhop_address;				/* next hop address.	*/
	List*					dest_mp_addr_lptr;
	} BgpT_Mp_Reach_Nlri;
	
typedef struct BgpT_Mp_Unreach_Nlri 
	{
	OpT_uInt16				address_family_id; 
	OpT_uInt8				sub_address_family_id;
	List*					dest_mp_addr_lptr;
	} BgpT_Mp_Unreach_Nlri;

/* A data structure containing all local and global non-dimensioned		*/
/* BGP statistic handles.												*/
typedef struct 
	{
	Stathandle		traffic_sent_local_stat_hndl;
	Stathandle		traffic_rcvd_local_stat_hndl;
	Stathandle		pkts_sent_local_stat_hndl;
	Stathandle		pkts_rcvd_local_stat_hndl;
	Stathandle		updates_rcvd_local_stat_hndl;
	Stathandle		updates_sent_local_stat_hndl;
	Stathandle		keepalives_sent_local_stat_hndl;
	Stathandle		keepalives_rcvd_local_stat_hndl;
	Stathandle		notifications_sent_local_stat_hndl;
	Stathandle		notifications_rcvd_local_stat_hndl;	
	Stathandle		num_policy_discards_local_stat_hndl;
	Stathandle		num_rte_entries_local_stat_hndl;
	} BgpT_Stat_Handle;


/* Define a type used to differentiate between BGP */
/* routing table types: Loc-RIB, RIB-in, RIB-out.  */
typedef enum BgpT_Route_Table_Type
	{
	BgpC_Route_Table_Type_RIB_In = 0, 
	BgpC_Route_Table_Type_RIB_Out, 
	BgpC_Route_Table_Type_Loc_RIB
	} BgpT_Route_Table_Type; 


/* Define a BGP routing table to be of type list. Each entry in this	*/
/* list will have a single destination/mask pair, next hop and route	*/
/* specific attributes like metric, preference, AS path and so on.		*/
typedef struct BgpT_Rte_Table
	{
	Boolean					decision_proc_reqd;
	int						num_new_routes;
	int						owner_as_number;
	IpT_Rte_Proc_Id			routeproc_id;
	IpT_Rte_Proc_Id			ibgp_routeproc_id;
	int						ibgp_admin;
	List*					rte_list_ptr;
	List*					new_routes_lptr;
	BgpT_Route_Table_Type	table_type; 
	OmsT_Convergence_Handle convergence_handle; /* Handle for BGP convergence */
												/* statistics. 				  */
	InetT_Prefix_Distance**	bgp_per_prefix_distance_array_pptr;
	int						bgp_per_prefix_distance_array_size;
	} BgpT_Rte_Table;

/* Define a struct to store the list of confederate peers of a  router. */
typedef struct BgpT_Confed_Peer_List
	{
	int							num_of_peers;
	int*						confed_peer_array;
	} BgpT_Confed_Peer_List;

/* Define a struct to store the route reflector configuration info. */
typedef struct BgpT_Route_Reflector_Info
	{
	IpT_Address			cluster_id;
	} BgpT_Route_Reflector_Info;

/* Use 64 bits to code BGP communities (32 bits) as well as 	*/
/* BGP extended communities (64 bits). The first two octets 	*/
/* are set to an invalid value of FFFF to signify ordinary 		*/
/* communities.													*/
typedef OpT_uInt64 BgpT_Community_Number;

/* define a struct to hold a group in the community list.		*/
typedef struct BgpT_Community_Group
	{
	/* permit or deny							*/
	Boolean							permit;

	/* num of communities.						*/
	int								num_communities;

	/* array of communities						*/
	BgpT_Community_Number*			communities_array;
	} BgpT_Community_Group;
	
/* Define a struct to store a community list that is defined.	*/
typedef struct BgpT_Community_List
	{
	/* The community list number of this community list.	*/
	int								community_list_number;

	/* The number of elements in this list.					*/
	int								num_groups;

	/* array of elements.									*/
	BgpT_Community_Group*			group_array;
	} BgpT_Community_List;

/* There might be several community lists defined in a rtr	*/
/* define a struct to store all of them.					*/

typedef struct BgpT_Community_Lists
	{
	/* The number of community lists.						*/
	int						num_community_lists;

	BgpT_Community_List*	community_list_array;
	} BgpT_Community_Lists;

/* Ways the the value of the specified attribute can to match the 		*/
/* policy information													*/
typedef enum BgpT_Path_Match_Condition
	{
	BgpC_Path_Match_Condition_Contains = 1,
	BgpC_Path_Match_Condition_StartsWith,
	BgpC_Path_Match_Condition_EndsWith
	} BgpT_Path_Match_Condition;

typedef struct BgpT_Path_Term
	{
	Boolean						action;
	BgpT_Path_Match_Condition	match_condition;
	int							path;
	} BgpT_Path_Term;

typedef struct BgpT_Path_List
	{
	char*			path_list_name;
	int				num_of_terms;
	BgpT_Path_Term*	term_array;
	} BgpT_Path_List;

typedef struct BgpT_Path_Lists
	{
	int				num_of_lists;
	BgpT_Path_List*	path_list_array;
	} BgpT_Path_Lists;

typedef struct BgpT_Acl_Filter_Info
	{
	IpT_Acl_List*	pre_filter_in;
	IpT_Acl_List* 	pre_filter_out;
	IpT_Acl_List*	path_filter_in;
	IpT_Acl_List*	path_filter_out;
	} BgpT_Acl_Filter_Info;

/* Structure to store information that is common for all connections	*/
typedef struct BgpT_Local_System_Info
	{
	int						as_number;
	int						confed_id;
	BgpT_Confed_Peer_List*	confed_peer_lptr;
	BgpT_Route_Reflector_Info* rr_info_ptr;
	IpT_Address				my_bgp_identifier;
	BgpT_Stat_Handle		bgp_local_stats;
	BgpT_Community_Lists*	community_lists_ptr;
	IpT_Rte_Module_Data*	iprmd_ptr;
	IpT_Cmn_Rte_Table*		cmn_rte_table_ptr;	
	Boolean					external_as_node;
	List*					conn_lptr;
	} BgpT_Local_System_Info;

typedef struct BgpT_Conn_Addr_Family_Info
	{
	BgpT_Addr_Family		family;
	OpT_uInt32				flags;
	double					mrai_timer_value;
	List*					incoming_update_pib;
	List*					outgoing_update_pib;
	BgpT_Acl_Filter_Info*	filter_opts_ptr;
	int						weight;
	PrgT_Bin_Hash_Table*	mrai_delayed_rte_hash_ptr;
	} BgpT_Conn_Addr_Family_Info;
	
	
/* The BGP manager and the child process bgp_conn share information like*/
/* neighbor's IP Address, neighbor's Autonomous System number etc. This	*/
/* data structure is used to aggregate all the information that is being*/
/* shared.																*/
typedef struct BgpT_Conn_Info
	{
	/* Neighbor specific information.				*/
	InetT_Address			neighbor_ip_address;
	int						neighbor_as_number;
	IpT_Address				neighbor_bgp_id;

	/* Type of BGP connection IBGP or EBGP			*/
	BgpT_Conn_Type			bgp_connection_type;

	BgpT_Conn_Addr_Family_Info*		af_info_array [BgpC_Addr_Family_Count];

	/* Store the information on what would be 		*/
	/* next hop information on the updates that are */
	/* sent out of this peer. This information 		*/
	/* matches up with the Update Source command	*/
	InetT_Address			update_source_addr;
	
	/* Local System information.					*/
	BgpT_Local_System_Info*	local_info_ptr;

	/* A copy of the handle to interface with 	*/
	/* TCP. This handle has to be passed as an	*/
	/* argument to calls to the TCP APIs.		*/
	ApiT_Tcp_App_Handle		tcp_intf_handle;

	/* Timer values									*/
	double					hold_timer_value;
	double					keepalive_timer_sec;
	double					connect_retry_timer_value;

	/* References to the routing tables maintained 	*/
	/* by the neighbor processes. The Local table 	*/
	/* is maintained by the root bgp. 				*/
	BgpT_Rte_Table*			adj_rib_in_ptr;
	BgpT_Rte_Table*			adj_local_rib_ptr;
	BgpT_Rte_Table*			adj_rib_out_ptr;

	/* Name of the file that contains the list of 	*/
	/* routes to be advertised to the neighbor. 	*/
	/* Used only in the case of external AS nodes.	*/
	char*					route_file_name;

	/* Number of Updates sent by this connection	*/
	/* process.					*/
	int						num_updates_sent;

	/* Message area for communication between		*/
	/* the parent and the child.					*/
	Boolean					unreachable_rte_exists;
    List*					unreachable_rte_list_ptr;		

	/* connection specific Information.				*/
	int						peer_id;
	BgpT_Connection_State	bgp_connection_state;
	BgpT_Error_Code			error_code;	
	Prohandle				bgp_connection_prohandle;
	int						tcp_connection_id;

	/* Flags for allow_as_in,  NHS					*/
	/* and AS override.								*/
	OpT_uInt32				flags;
	
	/* Boolean value that stores information on 	*/
	/* whether this connection was initiated by		*/
	/* this router or its neighbor.					*/
	Boolean					locally_initiated;
	
	/* Flag to indicate if the fast-external-fallover */
	/* feature is enabled (TRUE) or not (FALSE)   	  */
	Boolean					fast_external_fallover; 
   
	/* Used for BGP/MPLS VPNs, to hold the name		*/
	/* of VPN for CE BGP Peer						*/	
	char*			neighbor_site_vrf_name;
	} BgpT_Conn_Info;

typedef struct BgpT_Intrpt_Info
	{
	/* The message received from the peer.		*/
	BgpT_Packet_Type		msg_type;
	Packet*					msg_pkptr;
	} BgpT_Intrpt_Info;


/* The BGP path origin attribute can assume 	*/
/* values based on the source of the routing	*/
/* Information. If the route was learned from a	*/
/* EGP, the value is 0, if it is learned from a	*/
/* IGP it is 1. If it learned by some other 	*/
/* means then the value is set to 2.			*/
typedef enum BgpT_Path_Origin
	{
	BgpC_Path_Origin_Igp,
	BgpC_Path_Origin_Egp,
	BgpC_Path_Origin_Incomplete
	} BgpT_Path_Origin;

/* The BGP Path segment type can take either of	*/
/* two values AS_SET or AS_SEQUENCE. An AS_SET 	*/
/* is an unordered sequence of AS numbers thru	*/
/* which the update message has traversed and	*/
/* AS_SEQUENCE is an ordered list of AS numbers	*/
typedef enum BgpT_Path_Seg_Type
	{
	BgpC_Path_Seg_Type_As_Set,
	BgpC_Path_Seg_Type_As_Sequence,
	BgpC_Path_Seg_Type_As_Confed_Set,
	BgpC_Path_Seg_Type_As_Confed_Sequence
	} BgpT_Path_Seg_Type;


/* The AS path segment is represented by a 		*/
/* triple path_segment_type, segment_length and	*/
/* segment_value. The attribute AS_path is a	*/
/* list of path_segments.						*/
typedef struct BgpT_Path_Segment
	{
	/* Each path segment takes 4 octets.1 octet */
	/* each for the first two members and 2		*/
	/* octets for the member segment_value.		*/
	BgpT_Path_Seg_Type	segment_type;

	/* Specifies the count of AS numbers in the	*/
	/* in the segment value list.				*/
	int				segment_length;

	/* Holds teh list of AS number the update 	*/
	/* message has traversed through.			*/
	int*				segment_value_array;
	} BgpT_Path_Segment;

/* Define a new structure to store the 			*/
/* communities carried by a route.				*/
typedef struct BgpT_Community_Set
	{
	/* The number of communities				*/
	int				num_communities;

	/* Array of community numbers				*/
	BgpT_Community_Number*	communities_array;
	} BgpT_Community_Set;

/* Path attributes of route entries as stored	*/
/* in the BGP tables. When sent out in updates,	*/
/* this structure is translated into BgpT_Path_	*/
/* Attrs_In_Pkt, which contains MP_REACH and	*/
/* MP_UNREACH_NLRI.								*/
typedef struct BgpT_Path_Attrs
	{
	/* The origin attribute is i octet in length*/
	/* and can assume values based on the source*/
	/* of the route information.				*/
	BgpT_Path_Origin		origin;

	/* The AS_PATH is a sequenceof path segments*/
	/* whose data structure is defined above.	*/
	List*					as_path_list_ptr;
	
	/* The number of AS numbers in the AS path	*/
	/* Note that AS numbers in the Confed_sequence*/
	/* segment do not contribute to the AS path	*/
	/* length.									*/
	int						as_path_length;

	/* Defines the IP address of the border 	*/
	/* router that should be used as NEXT_HOP 	*/
	/* when trying to reach the address in the	*/
	/* reachability information field.			*/
	InetT_Address			next_hop;

	/* NOTE: EVEN THOUGH LOCPREF AND MED ARE	*/
	/* UNSIGNED INTEGERS IN REAL WORLD, WE USE	*/
	/* A 64 BIT INT IN ORDER TO SET SOME 		*/
	/* SPECIAL VALUES (FOR UNSET). 				*/
	/* WE NEED A SPECIAL VALUE FOR UNSET IN		*/
	/* ORDER TO COMPUTE THE SIZE OF THE PATH	*/
	/* ATTRIBUTES CORRECTLY. NOTE THAT THE SIZE	*/
	/* OF THESE FIELDS IN THE PACKET IS STILL 	*/
	/* 32 BITS.									*/		

	/* The local pref is a non_negative integer	*/
	/* that is used to advertise the originating*/
	/* speakers preference for a route.			*/
	OpT_Int64			local_pref;
	
	/* Multi exit discriminator is a optional	*/
	/* field that may be used to discriminate 	*/
	/* between multiple exit points of an AS.	*/
	OpT_Int64			multi_exit_disc;

	/* In order to avoid routing loops, route-	*/
	/* reflectors use two attributes, originator*/
	/* ID and cluster list.						*/
	/* The originator Id is set to the router ID*/
	/* of the RR that originated the route.		*/
	IpT_Address				originator_id;

	/* The cluster list contains a list of		*/
	/* clusters through which the routing 		*/
	/* information has passed.					*/
	List*					cluster_list_ptr;

	/* The list of communities is carried in a	*/
	/* struct of type BgpT_Community_Set.		*/
	BgpT_Community_Set*		community_set_ptr;

	/* The same path attributes can be used by	*/
	/* set of route entries. When a route entry	*/
	/* is being destroyed the num references is	*/
	/* decremented and checked against zero to 	*/
	/* make sure that all the entries that hold	*/
	/* a reference to this path attribute have	*/
	/* been destroyed.							*/
	int						num_references;
	} BgpT_Path_Attrs;

/* The following structure denotes the BGP path	*/
/* attributes sent in the update message. This	*/
/* field contains all the fields contained in	*/
/* BgpT_Path_Attrs. In addition, it contains	*/
/* MP_REACH and UNREACH_NLRI. All BGP nodes 	*/
/* store the path attributes in BgpT_Path_Attrs	*/
/* and translate it into this structure just	*/
/* before sending the packet out.				*/

typedef struct BgpT_Path_Attrs_In_Pkt
	{
	BgpT_Path_Attrs*				base_path_attrs_ptr;
	BgpT_Mp_Reach_Nlri*				mp_reach_nlri_ptr;
	BgpT_Mp_Unreach_Nlri*			mp_unreach_nlri_ptr;	
	} BgpT_Path_Attrs_In_Pkt;

	
/* Structure to store an entry from a route file*/
/* Each entry consists of a destination prefix	*/
/* and the path attributes to reach it.			*/
typedef struct BgpT_Rte_File_Entry
	{
	BgpT_Ip_Prefix*			dest_prefix_ptr;			
	BgpT_Path_Attrs*		path_attrs_ptr;
	} BgpT_Rte_File_Entry;

/* Structure that stores the routes specified in*/
/* a route file. 								*/
typedef struct BgpT_Rte_File
	{
	int						num_entries;
	BgpT_Rte_File_Entry* 	rte_file_entry_array;
	} BgpT_Rte_File;

 
/* Each entry of the routing table points to a 	*/
/* points to a destination mask pair, the next	*/
/* hop and other associated attributes like		*/
/* metric, AS_path etc.							*/
typedef struct BgpT_Rte_Entry
	{
	/* Need an MP entry to handle VPNs and IPv6	*/
	BgpT_Mp_Prefix*			dest_prefix_ptr;			
	BgpT_Path_Attrs*		path_attrs_ptr;

	/* Degree of preference is a non_negtive	*/
	/* integer used to set the preference of a 	*/
	/* specific route.							*/
	int						degree_of_preference;

	/* Weight is a Cisco specific attribute		*/
	/* used in the route selection process. Note*/
	/* that weight value is local to this node	*/
	/* and will not be advertised to neighboring*/
	/* nodes.									*/
	int						weight;

	/* ID of the peer from whom this route was	*/
	/* received. Locally significant value.		*/
	int						local_adv_receive_peer_id;

	/* The AS number and BGP ID  of the remote	*/
	/* peer that is advertising this route 		*/
	/* are required to resolve ties. 			*/ 
	IpT_Address				advertising_rtr_bgp_id;
	int						advertising_rtr_as_number;
	BgpT_Neighbor_Type		advertising_neighbor_type;

	/* There can be more than one routing table	*/
	/* holding this entry. Before this entry is	*/
	/* destroyed the num_reference count should	*/
	/* be decremented and checked against zero.	*/
	int						num_references;

	/* The admin distance used when this entry	*/
	/* is inserted into the IP common route		*/
	/* table depends on whether or not the		*/
	/* advertising rtr belongs to the same AS or*/
	/* confederation. 							*/
	int						admin;
	} BgpT_Rte_Entry;

/* The Policy information bases are arranged as	*/
/* as a setof route maps which can be used to	*/
/* effect various administrative policies. Each	*/
/* route map has amatch criteria and the value	*/
/* to be matched against. The selected routes	*/
/* can either be chosen to be denied or to 		*/
/* undergo certain changes in their attributes.	*/
typedef struct BgpT_Route_Map
	{
	char*					map_label;
	List*					match_list_ptr;
	List*					set_list_ptr;
	BgpT_Rtmap_Action		action;
	char*					next_label;
	struct BgpT_Route_Map*	next_rte_map_ptr;
	} BgpT_Route_Map;

typedef struct
	{
	BgpT_Rtmap_Match_Property	match_property;
	BgpT_Match_Condition		match_condition;
	int							match_value1;
	int							match_value2;
	} BgpT_Match_Info;

typedef struct
	{
	BgpT_Rtmap_Set_Attr		set_attr;
	BgpT_Rtmap_Set_Oper		set_oper;
	int						set_attr_value;
	} BgpT_Set_Info;

typedef struct BgpT_Prefix_Info
	{
	OpT_uInt8				list_format; /* Boolean that indicates whether the 			*/
   										 /* structure is a single element or a list.	*/
	union
		{
		BgpT_Mp_Prefix*		prefix_ptr;
		List*				prefix_list_ptr;
		} info;
	} BgpT_Prefix_Info;

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif /* _BGP_H_INCLUDED_ */

