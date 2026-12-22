/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/mpls_ldp_support.h (14110 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of mpls/mpls_notif_log_support.ex.c.
 */
/****************************************/
/*      Copyright (c) 1987-2008       */
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)       */
/*    3400 International Drive, N.W.    */
/*       Washington, D.C., U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/* Protect against multiple includes.   */
#ifndef _MPLS_LDP_SUPPORT_H_INCLUDED_
#define _MPLS_LDP_SUPPORT_H_INCLUDED_

#include <ip_addr_v4.h>
#include <ip_rte_support.h>
#include <mpls_support.h>

#if defined (__cplusplus)
extern "C" {
#endif

/* Targeted Hello Types */
#define 	  MplsC_LDP_No_Targeted_Hellos	   				-1
#define		  MplsC_LDP_Send_Targeted_Hellos				0
#define		  MplsC_LDP_Send_And_Rcv_Targeted_Hellos 		1

/* Port number to use for TCP and UDP connections.	*/
#define		  MPLSC_LDP_PORT_NUMBER				646				

/* Interrupt codes */
#define		  MPLSC_LDP_SESSION_ESTABLISHED	   -1
#define		  MPLSC_LDP_START_LSPS			   -2

/* Define LDP request types - for egress and non-	*/
/* egress routers.								 	*/
#define		  MPLSC_NON_EGRESS_ROUTER_REQUEST	1	
#define		  MPLSC_EGRESS_ROUTER_REQUEST		2

/* Define types of explicit routes - strict and loose */
#define		  MPLSC_Node_Specification_Strict	0
#define		  MPLSC_Node_Specification_Loose	1

/* Define invalid label type. */
#define		  MPLSC_Label_Invalid				-1

/* LDP Message Types */
/*_________________Type__________________________Value____________Used_For______________*/
#define 	  MplsC_Ldp_Notification            0x0001   /* Notification Message		*/
#define 	  MplsC_Ldp_Hello					0x0100   /* Hello Message				*/	
#define       MplsC_Ldp_Initialization          0x0200   /* Initialization Message		*/
#define       MplsC_Ldp_KeepAlive               0x0201   /* KeepAlive Message			*/
#define       MplsC_Ldp_Address                 0x0300   /* Address Message				*/
#define       MplsC_Ldp_Address_Withdraw        0x0301   /* Address Withdraw Message	*/
#define       MplsC_Ldp_Label_Mapping           0x0400   /* Label Mapping Message	   	*/
#define       MplsC_Ldp_Label_Request           0x0401   /* Label Request Message		*/
#define       MplsC_Ldp_Label_Withdraw          0x0402   /* Label Withdraw Message	   	*/
#define       MplsC_Ldp_Label_Release           0x0403   /* Label Release Message 		*/
#define       MplsC_Ldp_Label_Abort_Request     0x0404   /* Label Abort Request Message	*/


/* LDP TLV types */
/*_________________Type_________________________________Value_____________Used_For__________*/
#define 	  MplsC_Ldp_FEC                   	 	  	0x0100   /* FEC TLV 				*/
#define       MplsC_Ldp_Address_List            	 	0x0101   /* Address List TLV		*/
#define       MplsC_Ldp_Hop_Count                		0x0103   /* Hop Count TLV			*/
#define       MplsC_Ldp_Path_Vector              		0x0104   /* Path Vector TLV			*/
#define       MplsC_Ldp_Generic_Label            		0x0200   /* Generic Label TLV		*/
#define       MplsC_Ldp_ATM_Label               		0x0201   /* ATM Label TLV			*/
#define       MplsC_Ldp_Frame_Relay Label        		0x0202   /* Frame Relay Label TLV	*/
#define       MplsC_Ldp_Status                   		0x0300   /* Status TLV				*/
#define       MplsC_Ldp_Extended_Status          		0x0301   /* Notification Message	*/
#define       MplsC_Ldp_Returned_PDU             		0x0302   /* Notification Message	*/
#define       MplsC_Ldp_Returned_Message         		0x0303   /* Notification Message	*/
#define       MplsC_Ldp_Common_Hello_Params            	0x0400   /* Hello Message			*/
#define       MplsC_Ldp_IPv4_Transport Address  		0x0401   /* Hello Message			*/
#define       MplsC_Ldp_Configuration_Sequence_Number  	0x0402   /* Hello Message			*/
#define       MplsC_Ldp_IPv6_Transport Address  		0x0403   /* Hello Message			*/
#define       MplsC_Ldp_Common_Session_Params          	0x0500   /* Initialization Message	*/      
#define       MplsC_Ldp_ATM_Session_Parameters 		 	0x0501   /* Initialization Message	*/
#define       MplsC_Ldp_Frame_Relay_Session_Params      0x0502   /* Initialization Message	*/
#define		  MplsC_Ldp_Label_Request_Message_Id        0x0600   /* Label Mapping Message	*/

/* Mpls Status codes, used by Notification */
/* Messages.							   */
typedef		enum
	{
	MplsC_LDP_Success = 0,
	MplsC_LDP_Bad_LDP_Identifier,
	MplsC_LDP_Bad_Protocol_Version, 
	MplsC_LDP_Bad_PDU_Length,
	MplsC_LDP_Unknown_Message_Type, 
	MplsC_LDP_Bad_Message_Length,
	MplsC_LDP_Unknown_TLV,
	MplsC_LDP_Bad_TLV_Length,
	MplsC_LDP_Malformed_TLV_Value, 
	MplsC_LDP_MplsC_LDP_Hold_Timer_Expired,
	MplsC_LDP_Shutdown,
	MplsC_LDP_Loop_Detected,
	MplsC_LDP_Unknown_FEC,
	MplsC_LDP_No_Route,
	MplsC_LDP_No_Label_Resources,
	MplsC_LDP_Label_Resources_Available, 
	MplsC_LDP_Session_Rejected_No_Hello, 
	MplsC_LDP_Session_Rejected_Parameters_Advertisement_Mode,
	MplsC_LDP_Session_Rejected_Parameters_Max_PDU_Length, 
	MplsC_LDP_KeepAlive_Timer_Expired,
	MplsC_LDP_Label_Request_Aborted, 
	MplsC_LDP_Missing_Message_Parameters,
	MplsC_LDP_Unsupported_Address_Family,
	MplsC_LDP_Session_Rejected_Bad_KeepAlive_Time,
	MplsC_LDP_Internal_Error,
	MplsC_LDP_Route_Recovered
	} MplsT_Status_Code;

/******Internal LDP structures ************/

/* Search types for LDP hello adjacencies */
typedef  enum
	{
	MplsC_LDP_Search_By_Iface = 0,
	MplsC_LDP_Search_By_Address,
	MplsC_LDP_Search_By_LDP_ID,
	MplsC_LDP_Search_By_Link_Name,
	MplsC_LDP_Search_By_LDP_ID_String,
	MplsC_LDP_Search_By_Node_And_Iface
	} MplsT_LDP_Hello_Adj_Search_Type;

/* Three node types which are relevant to LDP */
typedef	enum
	{
	MplsC_LDP_Ingress_LER = 0,
	MplsC_LDP_Egress_LER,
	MplsC_LDP_LSR
	} MplsT_LDP_Node_Type;

/* Commands issued by LDP Mgr */
typedef   enum
	{
	MplsC_LDP_Mgr_Operational = 0,
	MplsC_LDP_Mgr_Internal_Destroy,
	MplsC_LDP_Mgr_Incoming_Packet,
	MplsC_LDP_Mgr_Internal_Init,	
	MplsC_LDP_Mgr_Label_Request,
	MplsC_LDP_Mgr_Label_Request_Switchover,	
	MplsC_LDP_Mgr_Label_Mapping,
	MplsC_LDP_Mgr_Label_Release,
	MplsC_LDP_Mgr_Start_Label_Release,
	MplsC_LDP_Mgr_Ingress_Notification
	} MplsT_LDP_Mgr_Command;

/* This is an identifier for LDP session */
typedef struct
	{
	char		router_name [256];
	int			label_space_id;
	} MplsT_LDP_Identifier;

/* This is an identifier for CR-LSP */
typedef struct
	{
	char		router_name [256];
	int			lsp_id;
	char*		lsp_name;   /* Uniquely identifies a LSP		*/
	Objid		lsp_objid;	/* Opnet specific variable used for */
							/* recording statistics.			*/
	IpT_Address next_hop_addr; /* MPLS Layer-2 Support	*/
	} MplsT_LSP_Identifier;

/* Identifies a HELLO adjacency */
typedef struct
	{	
	MplsT_LDP_Identifier*	   	local_ldp_identifier;	
	MplsT_LDP_Identifier*		remote_ldp_identifier;
	List*						upstream_lsps_lptr;
	char						session_identifier [256];
	Evhandle					hello_timer_evhandle;
	Evhandle					keepalive_timer_evhandle;
	Ici*						session_ici_ptr;
	Prohandle					session_mgr_prohandle;
	char						link_name [256];
	int							iface_index;	
	} MplsT_LDP_Hello_Adjacency;

/* Allows root process to invoke child UPD and TCP */
/* processes 									   */
typedef struct
	{
	Prohandle 	prohandle;
	char*		protocol;	
	} MplsT_LDP_Session;

/* Identifies Session Types */
typedef enum
	{
	LDP_Session_Active = 0,
	LDP_Session_Passive
	} MplsT_LDP_Session_Type;

/* Passed from LDP Manager to Discovery Manager */
/* during invocation.							*/
typedef struct
	{
	char	   	remote_address [256];
	int			target_hello_mode;
	double		hello_interval;
	double		hello_hold_time;
	double		discovery_start_time;
	double		discovery_end_time;
	int			out_strm; 	/* Outgoing stream from LDP to TPAL */
	int			in_strm;	/* Outgoing stream from TPAL to LDP */
	} MplsT_LDP_Discovery_Info;


/* Passed from LDP manager to Session   manager */
/* during invocation.							*/
typedef struct
	{
	MplsT_LDP_Mgr_Command		command;
	double						keepalive_interval;
	double						keepalive_hold_time;
	MplsT_LDP_Identifier*		local_ldp_identifier;
	MplsT_LDP_Identifier*		remote_ldp_identifier;
	MplsT_LDP_Session_Type		session_role;
	PrgT_String_Hash_Table*		hello_adjacency_hash_table;
	Ici*						request_ici_ptr;
	Packet*						incoming_packet;
	int							out_strm; 	/* Outgoing stream from LDP to TPAL */
	int							in_strm;	/* Outgoing stream from TPAL to LDP */
	} MplsT_LDP_Session_Info;

/* Passed from LDP manager to the ldp_topo child as ptc mem */
typedef struct 
	{
	PrgT_String_Hash_Table*		mpls_ldp_session_table; 
	IpT_Rte_Module_Data*		ip_module_dptr; 
	Boolean**					per_iface_ldp_array; /* Array of status flags */
	int							out_strm; /* Outgoing stream from LDP to TPAL */ 
	int							in_strm;  /* Outgoing stream from TPAL to LDP */
	} MplsT_LDP_Topo_Info; 

typedef enum
	{
	MplsC_LDP_Topo_Ev_None, 
	MplsC_LDP_Topo_Ev_Label_Request, 
	MplsC_LDP_Topo_Ev_Label_Release, 
	MplsC_LDP_Topo_Ev_Label_Mapping, 
	MplsC_LDP_Topo_Ev_Adjacency_Up
	} MplsC_LDP_Topo_Ev_Type; 

/* Structure for the memory passed when mpls_ldp_mgr */
/* invokes the mpls_ldp_topo child process.          */
typedef struct
	{
	Packet*						incoming_packet; 
	MplsC_LDP_Topo_Ev_Type		ev_type;
	
	/* The local end of the adjacency on which the packet came */
	MplsT_LDP_Hello_Adjacency*	local_adj_ptr; 
	} MplsT_LDP_Topo_Event; 

/********** LDP Structure Definitions **************/

/*** Type Length Value (TLV) Defs *****/

/* Hello Common TLV */
typedef struct
	{
	double	hello_hold_time;
	int		T;
	int		R;
	} MplsT_LDP_TLV_Hello_Mand;

/* Hello Optional TLV */
typedef struct
	{
	IpT_Address	IPv4_address;
	IpT_Address	IPv6_address;
	int			config_seq_number;
	} MplsT_LDP_TLV_Hello_Opt;

/* Init Common TLV */
typedef struct
	{
	int						protocol_version;
	unsigned int			keep_alive_time;
	int						A;
	int						D;
	int						PVlim;
	int						Max_PDU_Length;
	} MplsT_LDP_TLV_Init_Mand;


/* Status Common TLV */
typedef struct
	{
	int							U;
	int							F;
	int							Error_Bit;
	int							Forward_Bit;
	MplsT_Status_Code			Status_Data;
	int							Message_Id;
	int							Message_Type;	
	} MplsT_LDP_TLV_Status;

/* FEC TLV */
/* Contains one or more fecs */
typedef struct
	{
	List*		fecs_lptr;
	} MplsT_LDP_TLV_FEC;

/* Explicit Hop TLV */
typedef struct
	{
	int			L;
	char		hop_address [256];
	IpT_Address	hop_ip_address;
	char*		link_name;	
	int			stat_index;	 /* Opnet specific stat index 	*/
							 /* of VC which traverses this	*/
							 /* hop.						*/	
	
	} MplsT_LDP_TLV_ER_Hop;

/* Label Mapping TLV in LDP */
typedef struct
	{
	MplsT_LDP_TLV_FEC*  fec_tlv; 
	MplsT_Label		    label_tlv; 
	} MplsT_LDP_TLV_Label_Mapping; 

/* Label Mapping Mandatory	TLV in CR-LDP */
typedef	struct
	{
	MplsT_LDP_TLV_FEC*		fec_tlv;
	int						label_tlv;
	} MplsT_CR_LDP_TLV_Label_Mapping_Mand;

/* Label Request Optional TLV in CR-LDP */
typedef	struct
	{
	MplsT_LDP_TLV_FEC*	fec_tlv;
	MplsT_LDP_TLV_ER*	er_tlv;	
	/* Add more here */	
	} MplsT_CR_LDP_TLV_Label_Request_Opt;

/* Label	TLV */
typedef struct
	{
	MplsT_Label	  				released_label;
	MplsT_LSP_Identifier*		lsp_id_ptr;
	} MplsT_CR_LDP_TLV_Label_Release_Opt;

/* Passed from LDP Manager to LSP Manager */
typedef struct
	{
	MplsT_LDP_Mgr_Command		command;
	MplsT_Status_Code			status_code;
	Prohandle					switchover_prohandle;
	int							request_type;
	MplsT_Label					label;
	List*						fecs_for_ip_lptr;
	MplsT_LDP_TLV_ER*			er_tlv;
	MplsT_LDP_Hello_Adjacency*	upstream_hop_info_ptr;
	MplsT_LDP_Hello_Adjacency*	downstream_hop_info_ptr;
	MplsT_LSP_Identifier*		lsp_identifier;
	MplsT_Label_Space_Handle*	label_space_table_ptr;
	MplsT_LDP_Node_Type			node_type;
	double						weight;
	double						end_time;
	Boolean						last_operational_node;
	int							out_strm; 	/* Outgoing stream from LDP to TPAL */
	int							in_strm;	/* Outgoing stream from TPAL to LDP */
	} MplsT_LSP_Manager_Info;

/* Defines state information saved for eahc lsp */ 
typedef struct
	{
	int 					request_type;
	double 					weight;	
	double					end_time;
	Objid 					lsp_objid;	
	char* 					lsp_name;	
	MplsT_LDP_TLV_ER*  		er_tlv_ptr;
	MplsT_LSP_Identifier* 	lsp_id_ptr;
	MplsT_LDP_Identifier* 	ldp_id_ptr;	
	Prohandle				switchover_prohandle;

	} MplsT_LSP_Start_Params;

typedef struct
	{
	Prohandle					prohandle;
	char						prev_hop_ldp_id_string [256];
	int							node_type;
	MplsT_LSP_Start_Params*		state_ptr;
	MplsT_LSP_Start_Params*		original_state_ptr;
	Boolean						operational_status;
	} MplsT_LSP_Info;


/***************** Function Prototypes *****************/
MPLS_EXPORT Packet*
mpls_support_ldp_packet_create (Ici* ldp_session_ici_ptr, MplsT_LDP_Identifier* passed_loc_ldp_id, int message_type, 
	Boolean is_cr_ldp);

MPLS_EXPORT Boolean mpls_support_ldp_packet_is_cr_ldp (Packet* pk_ptr); 

MPLS_EXPORT void
mpls_support_cr_ldp_tlv_label_request_free (MplsT_CR_LDP_TLV_Label_Request_Opt* optional_params_tlv_ptr);

MPLS_EXPORT void
mpls_support_ldp_fec_tlv_free (MplsT_LDP_TLV_FEC* fec_tlv_ptr);

MPLS_EXPORT void
mpls_support_ldp_er_tlv_free (MplsT_LDP_TLV_ER* er_tlv_ptr);

MPLS_EXPORT void
mpls_support_lsp_id_free (MplsT_LSP_Identifier* lsp_id_ptr);

MPLS_EXPORT void
mpls_support_cr_ldp_tlv_label_mapping_free (MplsT_CR_LDP_TLV_Label_Mapping_Mand* label_map_mand_tlv_ptr);

MPLS_EXPORT void
mpls_support_cr_ldp_tlv_label_release_free (MplsT_CR_LDP_TLV_Label_Release_Opt* optional_params_tlv_ptr);

MPLS_EXPORT MplsT_LDP_TLV_FEC*
mpls_support_ldp_fec_tlv_copy_create (MplsT_LDP_TLV_FEC* fec_tlv_ptr);

MPLS_EXPORT MplsT_LDP_TLV_ER*
mpls_support_ldp_er_tlv_copy_create (MplsT_LDP_TLV_ER* er_tlv_ptr);

MPLS_EXPORT MplsT_CR_LDP_TLV_Label_Request_Opt*
mpls_support_cr_ldp_tlv_label_request_copy_create (MplsT_CR_LDP_TLV_Label_Request_Opt* optional_params_tlv_ptr);

MPLS_EXPORT MplsT_LSP_Identifier*
mpls_support_lsp_id_copy_create (MplsT_LSP_Identifier* lsp_id_ptr);

MPLS_EXPORT MplsT_CR_LDP_TLV_Label_Mapping_Mand*
mpls_support_cr_ldp_tlv_label_mapping_copy_create (MplsT_CR_LDP_TLV_Label_Mapping_Mand* label_map_mand_tlv_ptr);

MPLS_EXPORT MplsT_CR_LDP_TLV_Label_Release_Opt*
mpls_support_cr_ldp_tlv_label_release_copy_create (MplsT_CR_LDP_TLV_Label_Release_Opt* optional_params_tlv_ptr);


#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif /* Protection against multiple includes */
