/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/rsvp.h (26082 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_encap_v4.pr.c.
 */
/* rsvp.h								*/
/* Definitions of data structures for 	*/
/* Reservation Setup Protocol model.	*/


/****************************************/
/*  	Copyright (c) 1987-2008       */
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef	_RSVP_H_INCLUDED_
#define _RSVP_H_INCLUDED_

/* Include directives.			*/
#include "opnet.h"
#include "ip_dgram_sup.h"
#include "ip_addr_v4.h"
#include "mpls_support.h"

#if defined (__cplusplus)
extern "C" {
#endif

#define RSVP_ANY_SENDER_OBJID					-1;
#define RSVP_TIMER_UNDEF						-1.0
#define RSVPC_NOT_USED							-1
	
/* Flags to denote Fast reroute configurations	*/
/* in session object							*/
#define	RSVPC_LOCAL_PROTECTION_DESIRED		(1<<0)
#define	RSVPC_LABEL_RECORDING_DESIRED		(1<<1)
#define	RSVPC_BANDWIDTH_PROTECTION_DESIRED	(1<<2)
#define	RSVPC_NODE_PROTECTION_DESIRED		(1<<3)

/* Flags to denote Fast reroute configurations	*/
/* in record route hop object					*/
#define	RSVPC_LOCAL_PROTECTION_AVAILABLE	(1<<0)
#define	RSVPC_LOCAL_PROTECTION_IN_USE		(1<<1)
#define	RSVPC_BANDWIDTH_PROTECTION			(1<<2)
#define	RSVPC_NODE_PROTECTION				(1<<3)

#define RSVPC_INITIALIZE_FLAGS				0
	
/** Data structures to construct RSVP messages and RSVP states.			       **/


/* RsvpT_LSP_Label: Label used for entry into ILM for LSP setup	*/
typedef unsigned int RsvpT_LSP_Label;

#define RsvpT_Tunnel_Type MplsT_Tunnel_Type

/* RsvpT_LSP_Identifier: Identifies an LSP									*/
typedef struct
	{
    char*		              	lsp_name;			/* LSP Name							*/
    Objid               		lsp_objid;			/* LSP ObjID This may be NULL when 	*/
													/* we read LSP from a file			*/
	}RsvpT_LSP_Identifier;


/* RSVP Session: Rsvp session is defined by destination address, port, and protocol ID.	*/
/* It is carried in all RSVP messages, and saved in all RSVP states.					*/
typedef struct 
	{
	IpT_Address				dest_address;   /* Destination address of the session.		*/
	
	int						dest_port;		/* Destination port.						*/
	
	IpT_Protocol_Type		protocol_id;    /* Protocol ID of the protocol to which		*/
											/* IP will deliver data messages for this	*/
											/* session.									*/
	
	RsvpT_LSP_Identifier*	lsp_id_ptr; 	/* Identifies LSP originating for			*/
											/* this session.							*/ 

	char						fast_reroute_flags;
											/* Holds the flags to denote different 		*/
											/* Fast Reroute options configured			*/

											/* First bit: 								*/	
											/* Indicates if Ingress	LER is requesting	*/
											/* transit nodes for local protection.		*/
											/* Can be Enabled/Disabled					*/

											/* Second bit: 								*/	
											/* Indicates if Ingress	LER is requesting	*/
											/* to record all the labels being assigned	*/
											/* at each hop. This flag indicates that	*/
											/* label information should be included		*/
											/* when doing a route record 				*/

											/* Third bit: 								*/	
											/* This flag indicates to the PLRs along	*/
											/* the primary LSP path that they must		*/
											/* select a backup tunnel providing the		*/
											/* same bandwidth guarantee as the			*/
											/* protected LSP							*/

											/* Fourth bit: 								*/	
											/* This flag indicates to the PLRs along	*/
											/* the primary LSP path that they must		*/
											/* select a NNHOP backup tunnel				*/

	} RsvpT_Session;


/* Rsvp Sender: RsvpT_Sender structure defines a host sender of RSVP message*/
/* It is also referred to (RFC 2205) as Sender_Template	and	Filter_Spec		*/
/* It is used to build RSVP messages (sender descriptor list) and contained	*/
/* in RSVP state information.												*/
typedef struct
	{
	IpT_Address					sender_addr;  		/* Sender IP address.				*/

	int							sender_port;  		/* Port used by sender.				*/

	RsvpT_LSP_Identifier*   	lsp_id_ptr;			/* Identifies LSP originating from	*/
													/* this sender. If RSVP is not used	*/
													/* to signal LSPs this field is NULL*/
	} RsvpT_Sender;



/* RsvpT_Explicit_Route: This object is added to PATH Message to explicitly define the 	*/
/* route to be traversed by LSPs setup by RSVP.											*/
typedef struct
	{
	List*               explicit_routes_lptr; 		/* List of RsvpT_Route_Hop.			*/
	}RsvpT_Explicit_Route;


/* RsvpT_Record_Route: This object is added to PATH and RESV Message to record the 		*/
/* route actually traversed by RSVP messages while setting UP the LSPs.					*/
typedef struct
	{
	List*               record_routes_lptr; 		/* List of RsvpT_Route_Hop.			*/
	}RsvpT_Record_Route;


/* RsvpT_Route_Hop: This data structure represents each hop in the route explicitly 			*/
/* specified in ER object, which is added to the PATH message while using RSVP to set up LSPs. 	*/
typedef struct
	{
	int             	L;						 	/* If set it Indicates that node 			*/
													/* specification is strict else loose. 		*/

    int             	type;						/* 1 = IPv4 prefix, 2 = IPv6 prefix, 		*/
													/* 32 AS number.							*/
            
	IpT_Address         hop_address;				/* IPv4 Address of this hop node.			*/

	char*				node_name;					/* OPNET Specific Node Name 				*/

	RsvpT_LSP_Label		incoming_label; 			/* Incoming label at this hop. To be used	*/
													/* to establish Bypass tunnels, if 			*/
													/* configured.								*/

	char					frr_flags;					/* Holds the flags to denote different 		*/
													/* Fast Reroute options configured			*/

													/* First bit: 								*/	
													/* Indicates that the link downstream of	*/
													/* this node is protected via a local 		*/
													/* repair mechanism.  This flag can only be	*/
													/* set if the Local protection flag was set	*/	
													/* in the SESSION_ATTRIBUTE object of the	*/
													/* corresponding Path message. 				*/

													/* Second bit: 								*/	
													/* Indicates that a local repair mechanism	*/
													/* is in use to maintain this tunnel		*/
													/* (usually in the face of an outage of the	*/
													/* link it was previously routed over) 		*/

													/* Third bit: 								*/	
													/* When set, this indicates that the PLR	*/
													/* could select a bypass tunnel providing	*/
													/* the same bandwidth guaranty as the		*/
													/* protected LSP for the protected section	*/

													/* Fourth bit: 								*/	
													/* When set, this indicates that the PLR	*/
													/* could find a NNHOP backup tunnel			*/
													/* providing protection against link and	*/
													/* node failure on the corresponding path	*/
													/* section. In case the PLR could just find	*/
													/* a NHOP backup tunnel, the "Local			*/
													/* protection available" bit will be set	*/
													/* but the "Node protection" bit will be	*/
													/* cleared									*/
	}RsvpT_Route_Hop;





/* RsvpT_Tspec: This data structure represents two objects in RFC 2205 and						*/
/* RFC 2210 - Sender_Tspec and Flowspec. It defines the traffic generated by					*/
/* sender (when used as Sender_Tspec) or the reservation request parameters						*/
/* when present in flow descriptor of resv message.												*/
/* This DS is present in all rsvp messages and rsvp states.										*/
typedef struct
	{
	double				bucket_rate;			/* Token bucket rate.							*/
	
	double	   			bucket_size;			/* Token bucket size.							*/

	double				delay;					/* Maximum delay constraint on an MPLS LSP		*/
												/* Delay constraints are currently not being	*/
												/* used when signaling LSPs with RSVP			*/

	RsvpT_LSP_Label     lsp_label;				/* Label used for entry into ILM for LSP setup	*/
	} RsvpT_Tspec;



/* RsvpT_ATM_label: This data structure represents ATM Label range.Specifies the min/max 		*/
/* VPI/VCI range.																				*/
typedef struct
	{
	 int             	M;						/* Setting this bit to one indicates that the	*/
	 											/* node is capable of merging in the data plane */

	 int                min_vci;
	 int             	max_vci;
     int           		min_vpi;
     int                max_vpi;
	}RsvpT_ATM_label;


/* RsvpT_FR_label: This data structure represents FR Label range.Specifies the min/max DLCI range*/
typedef struct
	{
     int           		min_dlci;
     int                max_dlci;
	}RsvpT_FR_label;


/* RsvpT_Label_Request: This data structure represents the Label request object to be			*/
/* added PATH message while using RSVP to setup LSPs.											*/
typedef struct
	{
	 int             	type;					/* Label range: 0 = No range, 1 = ATM, 2 = FR	*/

     int                layer_3_protocol_id;	/* an identifier of the layer 3 protocol using	*/
	 											/* this path. Standard Ethertype values are used*/

     RsvpT_ATM_label*   atm_label_range_ptr;	/* Specifies the min/max VPI/VCI range 			*/

     RsvpT_FR_label*    fr_label_range_ptr;		/* Specifies the min/max DLCI range 			*/
	}RsvpT_Label_Request;



/* RsvpT_Error_Code: Enumeration type gives the details of the possible 	*/
/* reservation errors in OPNET. 											*/  
typedef enum RsvpT_Error_Code
	{
	RsvpC_Err_Confirmation 			= 0,
	RsvpC_Err_Admis_Cntrl_Fail,
	RsvpC_Err_No_Path_Inf		 	= 3,
	RsvpC_Err_No_Sender 			= 4,
	RsvpC_Err_Confl_Resv_Style 		= 5,
	RsvpC_Err_LSPs_Not_Supported	= 6,
	RsvpC_Err_LSP_Res_Not_Avail		= 7,
	RsvpC_Err_Not_Used				= -1
	} RsvpT_Error_Code;


/* RsvpT_Error: The information carried in Resv_Error messages to indicate a 		*/
/* problem with the reservation; and in confirmation messages to indicate that the 	*/
/* reservation was	(probabilistically) successful. It contains the IP address of 	*/
/* the node that detected the error (or confirmed a reservation) and the error 		*/
/* details.																			*/
typedef struct
	{
	IpT_Address			node_address; 		/* IP address of the node that detected */
											/* the error.							*/
	
	RsvpT_Error_Code	error_code;	 		/* Reason for this error to be reported.*/

	Boolean				in_place_flag;		/* Specifies whether there is a 		*/
											/* reservation already in place.		*/
	

	} RsvpT_Error;


/* RsvpT_Style: Enumeration defining the reservation style.	*/
typedef enum RsvpT_Style
	{
	RsvpC_Style_Undef 		= 0,
	RsvpC_Wild_Card,
	RsvpC_Fixed_Filter,
	RsvpC_Shared_Explicit
	} RsvpT_Style;


/* RsvpT_Message_Type: This structure enumerates the types of RSVP messages.	*/
typedef enum RsvpT_Message_Type
	{
	RsvpC_Path 				= 1,
	RsvpC_Resv,
	RsvpC_Path_Error,
	RsvpC_Resv_Error,
	RsvpC_Path_Tear,
	RsvpC_Resv_Tear,
	RsvpC_Resv_Conf,
	RsvpC_Set_LSP,
	RsvpC_Message_Type_Undef = -1 
	} RsvpT_Message_Type;


/* RsvpT_Header: Header of RSVP  Message. 	*/
typedef struct 
	{
	RsvpT_Message_Type	message_type;			/* Message type.							*/
	
	int					message_length;			/* Total message length in bytes including	*/
												/* the header.								*/
	} RsvpT_Header;



/* RsvpT_Message_Fields: Data structure defining RSVP message fields (excluding the header. */
/* There is	one message format for all RSVP message types, and the fields that are not used */
/* for a particular message type are not initialized in this data structure and do not		*/
/* contribute to the total message size.													*/
typedef struct
	{
	RsvpT_Session*			session_ptr;				/* Session information.  					*/
	
	IpT_Address				hop;						/* Next hop adddress for resv messages and 	*/
														/* previou hop address for path messages.	*/
	
	double					time_values;				/* Refresh period of the hop node.			*/
	
	RsvpT_Explicit_Route*   explicit_route_obj_ptr;		/* Specifies the explicit route defined by	*/
   														/* LSP 										*/

    RsvpT_Label_Request*    label_request_obj_ptr;		/* Indicates if the labels are requested 	*/
														/* for this session i.e. are LSPs needed to	*/
   														/* be setup.								*/


	RsvpT_Error*			error_spec_ptr;				/* Reservation error specification.			*/
	
	List*					scope_list_ptr;				/* Scope information - list of IP addresses	*/
														/* to which the rsvp message is to be sent.	*/
	
	RsvpT_Style				style;						/* Reservation style.						*/
	
	IpT_Address				nd_to_confirm;				/* IP address of the node that requested 	*/
														/* resv confirmation.						*/
	
	List*					sender_descr_list_ptr;		/* List of sender descriptors, each of 		*/
														/* RsvpT_Sender_Descr* type.  				*/
														/* In Path messages this list contain 		*/
														/* sender template and sender traff. specs.	*/
	
	/* The following fields are used for simulation purposes. These fields are 				*/
	/* OPNET-specific, and do not contribute to the packet size. 							*/
	RsvpT_Tspec*			in_tspec_ptr;				/* Traffic specification that will be send	*/
														/* in Path message from the destination	to	*/
														/* the source. 								*/
	
	Objid					sender_nd_objid;			/* Object ID of the sender.					*/

	Objid					downstream_nd_objid;		/* Object ID of the downstream node. This 	*/
														/* will be used by the nodes to keep track	*/
														/* of their directly connected nodes		*/
														/* downstream of an  LSP					*/

	 RsvpT_Tunnel_Type			msg_tunnel_type;			/* Flag that indicates if the message is	*/
														/* for bypass tunnel. If set the LSRs will	*/
														/* assign labels accordingly 				*/

	List*					route_data_lptr;			/* MPLS Layer-2 support	*/
														/* Information about traversed route,	*/
														/* including Layer-2 hops.				*/
	} RsvpT_Message_Fields;


/* RsvpT_Message: RSVP message consists of a header and fields. All RSVP objects except for			*/
/* header are included in fields data structure.													*/
typedef struct
	{
	RsvpT_Header*			header_ptr;					/* Message header.							*/
	
	RsvpT_Message_Fields*	message_fields_ptr;			/* Packet fields.							*/
	} RsvpT_Message;


/* RsvpT_Sender_Descr: Sender descriptor defines the details of the reservation - 					*/
/* the reservation parameters and the list of senders for which the reservation 					*/
/* is requested. This structure is a part of the rsvp messages, and is also carried 				*/
/* in Path message.																					*/
typedef struct 
	{
	RsvpT_Tspec*			traff_spec_ptr;				/* Traffic parameters.						*/
	
	List*					sender_list_ptr;			/* List of senders, each sender 			*/
														/* is of RsvpT_Sender type.					*/


	RsvpT_Record_Route* 	record_route_obj_ptr;		/* Records the actual route 				*/
														/* taken by the Path/RESV Message 			*/
	} RsvpT_Sender_Descr;


/* RsvpT_Intf_Info: This data structure is used to describe outgoing interface for		*/
/* path messages. It contains information needed by RSVP (intf address), and the 		*/
/* information needed by IP (interface index and next hop) to know how to route 		*/
/* packets without searching routing table.												*/
typedef struct
    {
    IpT_Address			intf_addr;					/* Interface address.				*/
	
    int					intf_index;					/* Index of the interface.			*/
	
    IpT_Address			next_hop_addr;				/* Next hop address.				*/
    } RsvpT_Intf_Info;



/** RSVP states. They are defined as specified in RFC 2209.								**/

/* RsvpT_Path_State. Path state block is created based on Path message					*/
/* received by this node. It holds information for  (session, sender, 					*/
/* incoming interface) tripple. There may be more than one Path state for a 			*/
/* (session, sender) pair. At most one of these, which will have the  					*/
/* local_only_flag off will be used to forward Path messages.							*/
typedef struct
	{
	double					exp_time;					/* Expiration time.				*/
	
	RsvpT_Session*			session_ptr;				/* Session information.			*/
	
	RsvpT_Sender*			sender_ptr;					/* Sender information.			*/
	
	RsvpT_Tspec*			tspec_ptr;					/* Traffic generated by sender.	*/
	
	IpT_Address				previous_hop;				/* IP address of previous hop.	*/
	
	Boolean					local_only_flag;			/* This flag is on if this  	*/
														/* state is used for forwarding	*/
														/* Path messages.				*/
	
	List*					out_intf_list_ptr;			/* List of interfaces to which	*/
														/* the path message will be for-*/
														/* warded. Non-empty only for	*/
														/* forwarding state.			*/
														/* Each entry in the list is of	*/
														/* type RsvpT_Intf_Info*.		*/
	
	int						in_intf;					/* Interface on which Path		*/
														/* message is expected. 		*/
														/* Initialized only for			*/
														/* multicast sessions.			*/
	
	IpT_Address				in_intf_addr;				/* The address of the incoming	*/
														/* interface.					*/

	IpT_Address				rndv_rtr_addr;				/* The address of rendezvous 	*/
														/* router. Used only for 		*/
														/* multicast destinations.		*/

	RsvpT_Tspec*			in_tspec_ptr;				/* Incoming traffic.			*/
	
	Objid					sender_nd_objid;			/* Object ID of the sender.		*/

	RsvpT_Label_Request*    label_request_obj_ptr;		/* Indicates if the labels were	*/
   														/* requested for this session	*/
   														/* i.e. were LSPs setup.		*/

	RsvpT_Explicit_Route*   explicit_route_obj_ptr;		/* Specifies the explicit route	*/
   														/* defined by LSP 				*/

	RsvpT_Record_Route* 	record_route_obj_ptr;		/* Records the actual route 	*/
														/* taken by the Path/RESV Msg	*/

	RsvpT_Tunnel_Type	mpls_tunnel_type; 		/* Flag that indicates if the	*/
														/* state  is for bypass tunnel.	*/
														/* If set the LSRs will assign	*/
														/* labels accordingly			*/
	
	List*				route_data_lptr;				/* MPLS Layer-2 support	*/
														/* Route info with layer-2 hops	*/
														/* for LSP path visualization.	*/	
	} RsvpT_Path_State;


/* RsvpT_Resv_State: Reservation state block (RSB). Each RSB holds a 					*/
/* reservation request that arrived in a particular RESV message 						*/
/* for a tripple (session, next_hop, Sender_list).										*/
/* Depending upon a style one reservation message can create several RSBs.				*/
typedef struct
	{
	double					exp_time;					/* Expiration time.				*/
	
	RsvpT_Session*			session_ptr;				/* Session information.			*/
		
	IpT_Address				next_hop;				/* Next hop IP address. 		*/
		
	int						resv_interface;				/* Interface on which resv		*/
														/* message was received and the	*/
														/* reservation is made.			*/

	IpT_Address				resv_interface_addr;		/* Address of the reservation 	*/
														/* interface.					*/
	
	List*					sender_list_ptr;			/* List of senders for which	*/
														/* the reservation req. arrived.*/
														/* Each list entry is of the 	*/
														/* type RsvpT_Sender.			*/
	
	RsvpT_Style				style;						/* Reservation style.			*/
	
	RsvpT_Tspec* 			flowspec_ptr;				/* Flow specification. Parame-	*/
														/* ters of resv request.		*/
	
	List*					scope_list_ptr;				/* List of IP addresses of the	*/
														/* nodes where the resv request */
														/* should be forwarded. Used    */
														/* for multicast sessions with  */
														/* wild-scope reservations.		*/
	
	IpT_Address				nd_to_confirm;				/* IP address of the node that	*/
														/* requested confirmation.		*/
	
	void*  					profile_ptr;				/* Profile which was used to	*/
														/* make the reservation. Used 	*/
														/* only on hosts.				*/

	RsvpT_LSP_Label     	lsp_label;					/* Label used for entry into 	*/
														/* ILM for LSP setup.			*/
	} RsvpT_Resv_State;
  

/* RsvpT_Traff_Cntrl_State: Each Traffic Control State Block (TCSB) holds a 	*/
/* reservation specification that has been handed (after reservation requests	*/
/* have been merged) to traffic control for a specific outgoing	interface.		*/
/* In general, TCSB is derived from RSBs for the same outgoing intf. 			*/
/* Each TCSB defines a single reservation for a particular tripple: (session,	*/
/* outgoing interface, sender_list).											*/
typedef struct 
	{
	RsvpT_Session*	session_ptr;			/* Session destination.			*/

	int				resv_interface;			/* Interface on which resv		*/
											/* is to be made.				*/

	IpT_Address		resv_interface_addr;	/* Address of the resv 			*/
											/* interface.					*/
	
	IpT_Address		next_hop;				/* Next hop IP address. 		*/
	
	List*			sender_list_ptr;		/* List of senders for which	*/
											/* the reservation is made		*/
	
	RsvpT_Tspec* 	flowspec_ptr;			/* The effective flow spec.		*/
	
	Boolean			merge_pol_flag;			/* Merge police flag.			*/
	
	void*			rhandle_ptr;			/* Handle to a queue that was  	*/
											/* created or modified based on */
											/* this request.				*/
	
	IpT_Address		nd_to_confirm;			/* Address of the node that 	*/
											/* requested confirmation.		*/
	} RsvpT_Traff_Cntrl_State;


/* RsvpT_Blockade_State: Each Blockade State Block (BSB) contains an element 	*/
/* of blocked resv state. Depending upon a resv style in use, the BSB may be per*/
/* (session, sender) or per (session, previous hop) pair.						*/
typedef struct RsvpT_Blockade_State
	{
	double				exp_time;			/* Expiration time.				*/
	
	RsvpT_Session*		session_ptr;		/* Session information.			*/
	
	RsvpT_Sender*		sender_ptr;			/* Sender information.			*/

	IpT_Address			previous_hop;		/* Previous hop	IP address.		*/
	
	RsvpT_Tspec*		block_tspec_ptr;	/* Resv parameters for which 	*/
											/* the reservation failed.		*/
	} RsvpT_Blockade_State;


/* RsvpT_TC_Downcall_Type: Enumerates the downcalls issued by rsvp process to a */
/* local traffic module.														*/
typedef enum RsvpT_TC_Downcall_Type
	{
	RsvpC_TC_Add_Flowspec = 1,
	RsvpC_TC_Mod_Flowspec,
	RsvpC_TC_Del_Flowspec,
	RsvpC_TC_Add_Filter,
	RsvpC_TC_Del_Filter,
	/* Special invalid value to indicate that no type is stored in a var */
	RsvpC_Invalid = -1
	} RsvpT_TC_Downcall_Type;


/* RsvpT_TC_Ici_Struc: Contains information exchanged between RSVP and traffic */
/* control process.																*/
typedef struct
	{
	RsvpT_TC_Downcall_Type	call_type;			/* Call Type.							*/
	
	Compcode			call_status;			/* Call Status. Set by Traffic Control.	*/
	
	int					intf_index;				/* Index of the interface on which the	*/
												/* reservation is to be made.			*/
	
	RsvpT_Session*		session_ptr;			/* Session information.					*/
	
	RsvpT_Tspec*		tspec_ptr;				/* Traffic specification.				*/
	
	void*				tc_handle;				/* Handle returned by TC after the 		*/
												/* queue has been created. Used by RSVP	*/
												/* to refer to a particular queue.		*/
	
	RsvpT_Sender*		sender_ptr;				/* Sender information.					*/
	} RsvpT_TC_Ici_Struct;


/* RsvpT_Rte_Ici_Struct: Contains information needed by IP to route RSVP packet. The 	*/
/* data structure is set by RSVP and read by IP.										*/
typedef struct
	{
	int					intf_index;				/* Index on the interface on which the	*/
												/* packet should be forwarded.			*/
	
	IpT_Address			next_hop_addr;			/* Next hop address. Needed to be set	*/
												/* for unicast destinations.			*/ 
	} RsvpT_Rte_Ici_Struct;

/* RsvpT_Intrpt_Type: Interrupt type. Enumerates the possible interrupts 	*/
/* handled by RSVP process.													*/
typedef enum RsvpT_Intrpt_Type
	{
	/* Notification from IP					*/
	RsvpC_Ip_Notif 					= 0,
	/* Downcalls from the application.		*/
	RsvpC_Sender,
	RsvpC_Reserve,
	RsvpC_Resv_Release,
	RsvpC_Path_Release,
	RsvpC_State_Refresh,
	RsvpC_Resv_State_Refresh,
	RsvpC_Setup_Lsp,
	RsvpC_Send_Label,
	RsvpC_Lsps_exist,
	RsvpC_Wait,
	RsvpC_Intrpt_Invalid,
	RsvpC_Reroute_LSP,
	RsvpC_Setup_Bypass_Tunnel,					/* Interrupt code to indicate that		*/
												/* this interrupt is to signal a 		*/
	RsvpC_Lsp_End,
												/* Bypass LSP							*/	
	RsvpC_Mpls_Ingress_Ler_Notif	= 100,		/* Ingress LER Notification from MPLS	*/
	RsvpC_Mpls_Notif				= 101		/* Notification from MPLS				*/
	} RsvpT_Intrpt_Type;


/* RsvpT_Appl_Upcall_Type: Enumerates the upcalls from rsvp process to the 		*/
/* local application - RSVP interface process.									*/  
typedef enum RsvpT_Upcall_Type
	{
	RsvpC_Appl_Path_Event = 1,
	RsvpC_Appl_Resv_Error = 4
	} RsvpT_Appl_Upcall_Type;

/* RsvpT_Event_Info: Contains the information about the event occured in idle state		*/
/* of RSVP process model. This information will be used in functions called at during	*/
/* various transitions from idle state.													*/
typedef struct
	{
	RsvpT_Intrpt_Type		intrpt_code;		/* Holds the value of interrupt code	*/
	IpT_Address				address;			/* Ptr to hold addresses				*/
	int						intrpt_type;		/* Holds the value of type of interrupt */
	RsvpT_Session*			session_ptr;		/* Holds pointer to the current session	*/
	Packet*					packet_ptr;			/* Holds ptr to packet received at node	*/
	RsvpT_Header*			packet_header_ptrL;	/* Holds ptr to header of pkt received	*/  
	RsvpT_Message_Type		message_type;		/* Type of the arrived message			*/
	int 					in_interface;		/* Iface number where msg is received	*/
	Ici* 					appl_rsvp_ici;		/* ICI received from the application 	*/
	IpT_Address				source_addr;		/* Ptr to hold src addr of the session	*/
	IpT_Address				dest_addr;			/* Ptr to hold dest addr of the session	*/
	RsvpT_Sender_Descr*		sender_descr_ptr;	/* Ptr to hold sender descriptor info	*/
	RsvpT_Sender*			sender_ptr; 		/* Ptr to hold sender info				*/
	Boolean					intf_supports_rsvp;	/* Flag to indicate if iface where the	*/
												/* packet is received support RSVP		*/
	} RsvpT_Event_Info;

/* Function to set the hop info in the sender list being carried with teh RSVP Path msg	*/
void rsvp_hop_in_record_route_set (RsvpT_Sender_Descr* sender_descr_ptr, IpT_Address ip_address, char* node_name);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif /* _RSVP_H_INCLUDED_ */

