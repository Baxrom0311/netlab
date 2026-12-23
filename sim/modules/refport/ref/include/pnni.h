/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/pnni.h (13897 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of the ATM family's support tier (sim/tools/opnet/census/atm_closure.py).
 */
/* pnni.h */

/****************************************/
/*  	  Copyright (c) 2000-2008		*/
/*      by OPNET Technologies, Inc.     */
/*      (A Delaware Corporation)        */
/*  3400 International Drive,  N.W.     */
/*      Washington, D.C., U.S.A.        */
/*          All Rights Reserved.        */
/****************************************/

#ifndef _PNNI_H
#define _PNNI_H

#include <pnni_nbr_fsm.h>
#include <ams_atm_address_support.h>
#include <pnni_hello_fsm.h>
#include <pnni_rte_dtypes.h>

#if defined (__cplusplus)
extern "C" {
#endif

/* The constants defining the different types 	*/
/* of information groups in the various packets	*/
#define OUTGOING_RA_IG				128
#define	INCOMING_RA_IG				129
#define UPLINK_INFO_ATTR			34
#define	TRANSIT_NET_ID				304
#define AGGR_TOKEN_IG				32
#define	NODAL_HIERARCHY_LIST		33
#define	LGN_HORZ_LINK_IG			35
#define	PTSE_HEADER					64
#define	NODAL_STATE_IG				96
#define	NODAL_IG					97
#define HIGHER_LEVEL_BIND_INFO		192
#define	INTERNAL_REACH_ATM_ADDR		224
#define	EXTERIOR_REACH_ATM_ADDR		256
#define	HORZ_LINK_IG				288
#define	UPLINK_IG					289
#define NODAL_PTSE_SUMMARY_IG		512
#define	NODAL_PTSE_REQUEST_LIST		513
#define NODAL_PTSE_ACK				384


/* Size in bits of the different information	*/
/* groups in the various PNNI packets.			*/
#define	PTSE_SUMMARY_IG_SIZE		352
#define PTSE_SUMMARY_INFO_SIZE		128
#define PNNI_HEADER_SIZE			64
#define PTSE_REQUEST_IG_SIZE		112
#define PTSE_REQUEST_ID_SIZE		32
#define PTSE_HEADER_SIZE			160
#define NODAL_IG_SIZE				384
#define HIGHER_LEVEL_INFO_SIZE		672
#define NODAL_STATE_IG_SIZE			128
#define RESOURCE_AVAIL_IG_SIZE		256
#define IRA_IG_SIZE					128
#define ERA_IG_SIZE					192
#define HORZ_LINK_IG_SIZE			320
#define HORZ_LINK_ENTRY_SIZE		96
#define UPLINK_IG_SIZE				576
#define UPLINK_ATTRIBUTE_SIZE		64
#define NODAL_PTSE_ACK_SIZE			224
#define NODAL_PTSE_ACK_OH_SIZE		96
#define AGG_TOKEN_SIZE				32
#define NODAL_HRCHY_LIST_SIZE		48
#define NODAL_HRCHY_ENTRY_SIZE		224		


/* Constants used by the various PNNI processes	*/ 
#define INITIAL_SEQ_NUM				0
#define	EXPIRED_AGE					0.0
#define PNNIC_REFRESH_PTSE			1	
#define PNNIC_EXPIRED_PTSE			2
#define GROUP_LEADER_INCREMENT		50
#define PNNIC_OVERLOAD_RETRY_TIME	300
#define PNNI_OVERLOAD_START         20
#define PNNI_OVERLOAD_STOP          21
#define	PNNIC_UPDATE_INTRPT			104
#define MAX_ID_LEN              	420
#define PNNIC_PORT_UNDEF			-2
#define FORCE_REORIG				8

/* Traffic and QoS parameters used by the SVCC 	*/
/* RCC's at the complex node level.				*/
#define	PNNIC_RCC_PCR				906
#define PNNIC_RCC_SCR				453
#define PNNIC_RCC_MCR				0
#define PNNIC_RCC_MBS				100
#define PNNIC_RCC_PPCDV				1000
#define PNNIC_RCC_MAXCTD			5000
#define PNNIC_RCC_CLR				0

/* Load Balancing Schemes	*/
#define PNNIC_LOAD_BAL_DISABLED		0
#define PNNIC_LOAD_BAL_MAX			1
#define	PNNIC_LOAD_BAL_RANDOM		2


/* Load Balancing scheme attribute symbol maps.	*/
#define PNNIC_LOAD_BAL_ATTR_DEFAULT		5
#define PNNIC_LOAD_BAL_ATTR_WP			1
#define PNNIC_LOAD_BAL_ATTR_RANDOM		0	

/* Maximum size of dimensioned statistics index */
#define PNNI_MAX_DIMENSION_INDEX    100


/***********************/
/** TOPOLOGY DATABASE **/
/***********************/

/** PnniT_Tdb_Statistics : Used as index for writing	**/
/** statistics into the array of stathandles maintained	**/
/** as part of the PNNI Topology Database				**/
typedef enum
	{
	PnniC_Tdb_Entry_Add,
	PnniC_Tdb_Entry_Delete,
	PnniC_Tdb_Any_Update,
	PnniC_Tdb_Time_Between_Any_Update,
	PnniC_Tdb_Size
	} PnniT_Tdb_Statistics;

/* The topology database is a two-level hash table.	*/
/* The first level of hashing is on the originating	*/
/* node ID of each PTSE. This returns another hash	*/
/* table whose key is the PTSE ID of each PTSE.This	*/
/* returns the PnniT_TDB_PTSE structure which		*/
/* contains the PTSE TLV.							*/
typedef struct
	{
	PrgT_String_Hash_Table*		node_id_table;

	/* Statistics for monitoring TDB updates. The array	*/
	/* of stathandles will record statistics spearately	*/
	/* for All updates, Add, Remove, Changes and also	*/
	/* time between two consecutive updates. Uses 		*/
	/* PnniT_Tdb_Statistics as indices					*/
	Stathandle					tdb_stathandle [5];
	double						last_update_time;
	} PnniT_Topology_DB;

typedef struct
	{
	PrgT_String_Hash_Table*		ptse_id_table;
	} PnniT_Ptse_Id_DB;


/* Structure that encapsulates each PTSE in	*/
/* a node's TDB. When accessing any PTSE in	*/
/* the TDB, this structure is returned.		*/
typedef struct
	{
	int							ptse_prl_count; /* Number of PRL's that this PTSE exists in */
	int							ptse_pdal_count; /* Number of PDAL's that this PTSE exists in */
	Boolean						delete_ptse; /* Flag to indicate that the PTSE should be deleted */
	double						installed_time;
	PnniT_Process_PTSE*			process_refresh_ptr;
	Evhandle					ptse_expiry_handle;
	Evhandle					ptse_refresh_handle;
	void*						expiry_ev_state_ptr;
	void*						refresh_ev_state_ptr;
	PnniT_PTSE_TLV*				ptse_tlv_ptr;
	} PnniT_TDB_PTSE;


/*****************************/
/** END STATION INFORMATION **/
/*****************************/

/* Enumeration defining whether an end station	*/
/* can be reached or not from the NNI node		*/
typedef enum 
	{
	PnniC_Reachable,
	PnniC_Not_Reachable
	} PnniC_End_Stn_Status;


/* Enumeration defining whether an end station	*/
/* is within an ATM domain or external to it	*/
typedef enum
	{
	PnniC_Exterior_Stn,
	PnniC_Interior_Stn
	} PnniC_Stn_Type;


/* End station information of all internal	*/
/* reachable addresses connected to any		*/
/* NNI node in the ATM domain.				*/
typedef struct
	{
	int							port_id;
	AtmT_Node_Id*				end_stn_node_id;
	AtmT_ATM_State*				end_stn_atm_state_ptr;
	int							end_stn_atm_addr;
	List*						incoming_raig_lptr;
	List*						outgoing_raig_lptr;
	PnniC_End_Stn_Status		status;
	PnniC_Stn_Type				type;
	Objid						ntwk_node_objid;
	int							ntwk_node_atm_addr;
	PnniT_Link_Condition    	link_condition;  
	} PnniT_End_Stn_Info;


/*****************************/
/**  TRANSITION CONDITIONS  **/
/*****************************/

/* Enumeration which defines the reason for	*/
/* the various invokes from one process to	*/
/* another. Based on the reason for the		*/
/* invoke, the FSM that is invoked, 		*/
/* performs certain functions.				*/
typedef enum
	{
	PnniC_Undef_Signal,
	PnniC_Spawn_Level,
	PnniC_Outside_Hello_Inform,
	PnniC_Adv_Uplink,
	PnniC_Rmv_Uplink,
	PnniC_Received_Uplink,
	PnniC_Flush_PTSE,
	PnniC_Send_NHL,
	PnniC_Hello_Started,
	PnniC_Hello_TwoWay,
	PnniC_Lost_All_Hello,
	PnniC_Nbrfsm_Full,
	PnniC_Nbrfsm_Not_Full,
	PnniC_Tear_Down_Higher_Level_PGL,
	PnniC_Add_Port,
	PnniC_Drop_Port,
	PnniC_Packet_Received,
	PnniC_PRL_Delete_TLV,
	PnniC_PDAL_Delete_TLV,
	PnniC_PTSE_Flood_All,
	PnniC_PTSE_Flood_Subset,
	PnniC_Significant_Change,
	PnniC_PTSE_Reoriginate,
	PnniC_PTSE_Delete,
	PnniC_Rcvd_Nodal_IG,
	PnniC_SVCCRCC_Create,
	PnniC_Setup_Con,
	PnniC_Setup_Ind,
	PnniC_Release_Con,
	PnniC_Release_Ind,
	PnniC_Link_Failure,
	PnniC_Link_Recovery,
	PnniC_Hlink_Inactive,
	PnniC_Hlink_Ext_Arrival,
	PnniC_Adv_Hlink,     
	PnniC_Rmv_Hlink, 
	PnniC_Add_Induc_Uplink, 
	PnniC_Drop_Induc_Uplink, 
	PnniC_Overload_Change,
	PnniC_Lgnh_Bad_Nbr
	} PnniC_Transition_Execs;


/**********************/
/** ARGUMENT MEMORY  **/
/**********************/

/* Argument memory created at each invoke of any process	*/
/* by another process in the hierarchy. This memory is		*/
/* destroyed at the end of each invoke (event).				*/
typedef struct
	{
	int								port_id;
	int								remote_port_id;
	AtmT_Node_Id*					remote_node_id;
	AtmT_Peer_Group_Id*				common_pg_id;
	PnniT_End_Stn_Info*				end_stn_info_ptr;
	int								service_category;
	Packet*							incoming_pkptr;
	PnniC_Transition_Execs			signal;
	int								lower_level_id;
	AtmT_Connection_Handle			atm_connection_handle;
	PnniT_PTSE_TLV*					ptse_tlv_ptr;
	PnniT_Uplink_Attribute*			uplink_attr_ptr;
	Boolean							sig_change;
	Boolean							nbr_fsm_ptse_set;
	Boolean							lower_level_flood;
	Boolean							nbr_fsm_full;
	Boolean							lgnhello_state_change;
	Boolean							delete_conn_flag;

	/* Variables required for communication at higher levels. */
	int								agg_token;
	PnniT_HLink_Extension_Entry*    hlink_entry_ptr;
	List*                           hlink_info_lptr;
	} PnniT_Argument_Mem;


/********************/
/** MODULE MEMORY  **/
/********************/

/* Module wide memory maintained by the PNNI module */
typedef struct
	{
	int 						atm_address;
	Objid 						module_id;
	Objid						pnni_param_child_objid;
	Objid						sigmod_objid;
	Prohandle					node_manager_handle;
	PnniT_Topology_DB*			tdb_ptr;
	AtmT_ATM_State*				atm_state_ptr;
	AmsT_Neighbor_Data*         neighbor_data_ptr;
	List*						end_stn_info_lptr;    /* List of PnniT_End_Stn_Info's */
	List*						rcc_conn_handle_lptr;
	int							advertisement_scope;
	long int					ptse_identifier;
	AtmT_Node_Id**				node_id_ptr_array;
	AtmT_Peer_Group_Id**		peer_group_id_ptr_array;
	int							level_count;
	int							state_count; /* Number of processes in Exchanging or Loading	*/
	PrgT_String_Hash_Table*		pgle_ptc_mem_table;
	PrgT_String_Hash_Table*		nbr_fsm_pro_table;
	Prohandle					lowest_level_mgr_handle;
	Log_Handle					node_info_print_log_handle;
	PnniT_RA_IG*				cmplx_node_raig_ptr [AMSC_QOS_CLASS_COUNT];

	/* Attributes for Neighbor FSM	*/
	double						ptse_retrans_interval;
	double						ptse_delayed_ack_interval;
	double						ds_retransmit_interval;
	double						request_retrans_interval;
	double						ptse_refresh_interval;
	int							ptse_lifetime_factor;
	double						min_ptse_interval;
	int							avcr_pm;
	int							avcr_mt;

	/* Attribute values for Hello FSM */
	double                      hello_intrvl;
	int                         inactivity_factor;
	double                      hello_holddown;

	/* Attributes for PGLE FSM	*/
	double						pgl_init_time;
	double						override_delay;
	double						reelection_interval;
	Boolean						non_transit_pgle;

	/* Attributes required by SVCC Hello FSM */
	double						init_lgn_svc_interval;
	double						retry_lgn_svc_interval;
	double						svc_called_integrity_interval;
	double                      svc_calling_integrity_interval;
	double                      horzlink_inactivity_intrvl;

	/* Global Statistic handles	*/
	Stathandle					traf_sent_bps_global_shandle;
	Stathandle					traf_recv_bps_global_shandle;
	Stathandle					traf_sent_pktps_global_shandle;
	Stathandle					traf_recv_pktps_global_shandle;

	/* Statistics for traffic sent and received per node, per port */ 
	Stathandle					traf_sent_bps_local_shandle [PNNI_MAX_DIMENSION_INDEX];
	Stathandle					traf_recv_bps_local_shandle [PNNI_MAX_DIMENSION_INDEX];
	Stathandle					traf_sent_pktps_local_shandle [PNNI_MAX_DIMENSION_INDEX];
	Stathandle					traf_recv_pktps_local_shandle [PNNI_MAX_DIMENSION_INDEX];
	} PnniT_Module_Mem;


/* Enumeration of the various states in the	*/
/* Neighbor finite state machine.			*/
typedef enum
	{
	PnniC_Undef_State,
	PnniC_NPDown_State,
	PnniC_Negotiating_State,
	PnniC_Exchanging_State,
	PnniC_Loading_State,
	PnniC_Full_State
	} PnniC_Nbr_State;


/* Enumeration of the various states in the	*/
/* peer group leader election FSM.			*/
typedef enum
	{
	PnniC_State_Undef,
	PnniC_State_Start,
	PnniC_State_Await,
	PnniC_State_Await_Full,
	PnniC_State_Init_Delay,
	PnniC_State_Calculating,
	PnniC_State_Await_Unanimity,
	PnniC_State_Oper_PGL,
	PnniC_State_Hung_Election,
	PnniC_State_Oper_Not_PGL,
	PnniC_State_Await_Reelection
	} PnniC_PGLE_State;


/* Parent-to-child memory maintained between the various	*/
/* parent and child processes. All levels of the hierarchy	*/
/* maintain the same memory structure.						*/
typedef struct
	{
	int							num_ptse_delete; /* Number of PTSE's to be deleted from the TDB */
	AtmT_Node_Id*				own_node_id;
	AtmT_Peer_Group_Id*			own_pg_id;
	AtmT_Peer_Group_Id*			lower_level_pg_id;
	AtmT_Node_Id*				remote_node_id;
	int							remote_port_id;
	PnniC_Nbr_State				nbr_fsm_state;
	List*						nbr_fsm_lptr;
	PnniC_Hello_State			hello_fsm_state;
	PnniC_PGLE_State			pgle_state;
	int							leader_priority;
	Boolean						leader;
	Boolean						restricted_transit;
	Boolean						restricted_branching;
	Boolean						non_transit_pgle;
	Boolean						nodal_rep;
	AtmT_Node_Id*				preferred_pgl_node_id;
	PnniT_Higher_Level_Info*	higher_level_info;
 	PnniT_Nodal_Hrchy_List*		nhl_ptr;
	} PnniT_Ptc_Mem;


/* Enumeration defining the different 	*/
/* packet formats in PNNI				*/
typedef enum
	{
	PnniC_Hello_Pkt = 1,
	PnniC_PTSP_Pkt,
	PnniC_PTSE_Ack_Pkt,
	PnniC_DB_Summary_Pkt,
	PnniC_PTSE_Request_Pkt
	} PnniC_Packet_Type;


/* Each PNNI packet contains the below	*/
/* header defining the type of packet	*/
typedef struct
	{
	PnniC_Packet_Type   packet_type;
	int                 packet_length;
	AtmT_Node_Id*		orig_node_id;
	} PnniT_Header_Fields;


/* Hash table of the various level manager	*/
/* processes under the node manager. This	*/
/* maintained by the node manager. Key to 	*/
/* the hash table is the level ID.			*/
typedef struct
	{
	PrgT_String_Hash_Table*		level_manager_table;
	} PnniT_Node_Manager;


/* Structure maintained by the SVCC Hello	*/
/* FSM process to keep track of the various	*/
/* LGN Hello FSM child processes.			*/
typedef struct
	{
	Prohandle       lgnh_prohandle;
	int             agg_token;
	int				port_id;
	PnniT_Ptc_Mem*  lgnh_ptc_mem_ptr;
	} PnniT_SVCC_LGN_Child;

typedef struct
	{
	PnniC_Transition_Execs      signal;
	int                         remote_port_id;
	int                         local_port_id;
	int                         aggregation_token;
	} PnniT_LGN_Hlink_Info;

/* Structure used to record PNNI overload	*/
/* start and stop times and affected nodes	*/
typedef struct
    {
    Objid   node_objid;
    double  start_time;
    double  stop_time;
    } PnniT_Overload_Desc;

#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif

#endif /* end of _PNNI_H */

