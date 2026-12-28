/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/tpal.h (9293 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/* tpal.h: definitions for transport 	*/
/* protocol adaptation layer 			*/

/****************************************/
/*      Copyright (c) 1986-2008       	*/
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

#ifndef TPAL_H
#define TPAL_H

/* Define an export macro for the tpal suite	*/
#define TPALC_EXPORT	DLLEXPORT

#include "tcp_api_v3.h"
#include "udp_api.h"
#include "tpal_ip_v3.h"

#if defined (__cplusplus)
extern "C" {
#endif


/* Globals: These are initialized in tpal_api.ex.c	*/  	
extern const char*				TpalC_Host_Unspec;
extern const char*				TpalC_Host_Random;
extern const char*				TpalC_Host_Random_Local;
extern const char*				TpalC_Host_Random_Remote;
extern int						TpalC_Port_Unspec;

/***** Variable definitions *****/
extern List				TpalC_Service_List;
extern int     		    TpalC_Service_List_Init;

/***** Type definitions *****/

/* TpalT_Port: TSAP (transport service access point) */
typedef int TpalT_Port;

/* TpalC_Server_Type: Specify the node on which the */
/* server resides.	This is to prevent stand-alone  */
/* clients/servers to request service from itself.  */
typedef enum
	{
	TpalC_Standalone_Server,
	TpalC_LLM_Server
	} TpalC_Server_Type;

/* TpalT_Service: service registry entry */
typedef struct
	{
	char*               host;
	Objid				serv_obj;
	int                 net_id;
	char*               protocol;
	TpalT_Port          port;
	char*               service;
	double              pop;
	TpalC_Server_Type   server_type;
	Objid				tpal_object_id;
	TpalT_Ip_Mode		ip_mode;
	} TpalT_Service;

/* TpalC_Aal_Type: Specifies the AAL type that will be used */
/* for data transfer by the Application. Currently only		*/
/* AAL5 and AAL2 are supported by TPAL.						*/
typedef enum 
	{
	TpalC_Aal_Type_None = 0,
	TpalC_Aal_Type_2 = 2,
	TpalC_Aal_Type_5 = 5
	} TpalT_Aal_Type;

/* TpalT_Trans_Rec: transport protocol record						*/
/* Describes the interface to a particular transport				*/
/* protocol through the following fields:							*/
/*																	*/
/* name:			name of the protocol (e.g., "tcp")				*/
/* prohndl:			handle to the transport interface process		*/
/* stream_idx:		index of the stream through which this 			*/
/*					transport protocol is accessed					*/
/* mod_objid:		Object ID of the transport protocol module		*/
/* net_id:			integer network identifier for this host		*/
/* rsvp_prohndl:	process handle of the RSVP interface process	*/
/*					(tpal_intf_rsvp), it is used only for TCP/UDP 	*/
/*					sessions										*/
typedef struct
	{
	char*				name;
	Prohandle			prohndl;
	Prohandle			rsvp_prohndl;
	int					stream_idx;
	Objid				mod_objid;
	int					net_id;
	int*				num_sess_ptr;
	double*				pk_thru_ptr;
	double*				b_thru_ptr;
	double*				pk_load_ptr;
	double*				b_load_ptr;
	} TpalT_Trans_Rec;


/* TpalT_App_Rec: application module record					*/
/* Objid of an attached application and the stream through	*/
/* which it can be reached.									*/
typedef struct
	{
	Objid				objid;
	int					stream_idx;
	} TpalT_App_Rec;


/* TpalT_Tcp_Session: Session record. */
typedef struct
	{
	Ici*				tcp_ici_ptr;
	Ici*				app_ici_ptr;
	Ici*				req_ici_ptr;
	int					stream_idx;
	int					app_objid;
	int					conn_id;
	TpalT_Port			loc_port;
	int					rem_port;
	InetT_Address		rem_address;
	ApiT_Tcp_App_Handle tcp_interface_hndl;
	int					state;
	Boolean				rsvp_started;
	Boolean				receive_request_pending;
	Boolean             receiver_rsvp_resolved;
	} TpalT_Tcp_Session;


/* TpalT_Udp_Session: Session record. */
typedef struct
	{
	Ici*			udp_ici_ptr;
	Ici*			app_ici_ptr;
	Ici*			req_ici_ptr;
	int				stream_idx;
	int				app_objid;
	char*			rem_addr;
	TpalT_Port		rem_port;
	TpalT_Port		loc_port;
	int				flags;
	int				type_of_service;
	Boolean			rsvp_started;
	InetT_Address	rem_ip_address;
	Boolean         receiver_rsvp_resolved;
	} TpalT_Udp_Session;

/* TpalT_Fc_Session: Session record. */
typedef struct
	{
	Ici*			app_ici_ptr;
	Ici*			req_ici_ptr;
	int				stream_idx;
	int				app_objid;
	TpalT_Port		rem_port;
	TpalT_Port		loc_port;
	char*			rem_addr;
	int				type_of_service;
	int				status;
	} TpalT_Fc_Session;


/* TpalT_Ddp_Session: Session record. */
typedef struct
	{
	Ici*			ddp_ici_ptr;
	Ici*			app_ici_ptr;
	Ici*			req_ici_ptr;
	int				stream_idx;
	int				app_objid;
	char*			rem_addr;
	TpalT_Port		rem_port;
	int				rem_tpal_objid;
	TpalT_Port		loc_port;
	int				flags;
	int				type_of_service;
	Boolean			rsvp_started;
	InetT_Address	rem_ip_addr;
	} TpalT_Ddp_Session;


/* TpalT_Mod_Shared_Mem: Module shared memory. This data structure contains	*/
/* tpal_intf_tcp and tpal_intf_udp session lists, and is accessed by RSVP	*/
/* interface process (tpal_intf_rsvp) when making reservation decision.		*/
typedef struct
	{
	PrgT_Bin_Hash_Table* tcp_sess_table_ptr;
	List*				udp_sess_list_ptr;
	Boolean*			rsvp_status_ptr;
	InetT_Address*		local_addr_ptr;
	} TpalT_Mod_Shared_Mem;


/***** Constants *****/

/* Options */
#define TPALC_OPT_NONE						 0

#define TPALC_OPT_ACTIVE					(1<<0)
#define TPALC_OPT_PASSIVE					(1<<1)

#define TPALC_OPT_EXPEDITED_DATA			(1<<2)

/* Stream index used to deliver packets remotely to the	*/
/* peer TPAL module (in Fast Transmit Mode.)			*/
/* Increasing this number will lead to memory explosion	*/
/* as the kernel tends to create fake streams.			*/
#define	TPALC_DDP_STRM_IDX		10

/* Commands (requests) */
#define TPALC_CMD_UNDEF			   			0
#define TPALC_CMD_OPEN			   			1
#define TPALC_CMD_CLOSE						2
#define TPALC_CMD_ABORT						3
#define TPALC_CMD_SERV_REG					4
#define TPALC_CMD_CLOSE_CONFIRM				5
#define TPALC_CMD_REMOTE_DATA_REQUEST		6


/* Event codes are constructed as bitmasks.  The first 3 bits of the lowest */
/* order nybble gives the operation primitive (REQuest or INDication).      */
/* The last bit of the lowest order nybble and second lowest order nybble   */
/* gives the "service" (OPEN, DATA, CLOSE, etc.).                           */
/* A complete service primitive is a logical 'or' of these:  for instance,	*/
/* MASK_REQ | MASK_CLOSE gives us REQ_CLOSE.  Those events not				*/
/* represented by service primitives (e.g., SERV_REGISTER) are denoted by	*/
/* codes in the third and higher nybbles.									*/

#define TPALC_EV_MASK_REQ					0x0001
#define TPALC_EV_MASK_IND					0x0002
#define TPALC_EV_MASK_CONF					0x0004

#define TPALC_EV_MASK_FIN_RECEIVE			0x0008
#define TPALC_EV_MASK_OPEN					0x0010
#define TPALC_EV_MASK_DATA					0x0020
#define TPALC_EV_MASK_CLOSE					0x0040
#define TPALC_EV_MASK_ABORT					0x0080

#define TPALC_EV_UNKNOWN					0x0000
#define TPALC_EV_SERV_REGISTER				0x0100
#define TPALC_EV_NET_QUERY					0x0200
#define TPALC_EV_REMOTE_DATA				0x0400
#define TPALC_EV_SERVER_BUSY				0x0800
#define TPALC_EV_ERROR						0x1000

#define TPALC_EV_REQ_OPEN					(TPALC_EV_MASK_REQ | TPALC_EV_MASK_OPEN)
#define TPALC_EV_REQ_DATA					(TPALC_EV_MASK_REQ | TPALC_EV_MASK_DATA)
#define TPALC_EV_REQ_CLOSE					(TPALC_EV_MASK_REQ | TPALC_EV_MASK_CLOSE)
#define TPALC_EV_REQ_ABORT					(TPALC_EV_MASK_REQ | TPALC_EV_MASK_ABORT)

#define TPALC_EV_IND_OPEN					(TPALC_EV_MASK_IND | TPALC_EV_MASK_OPEN)
#define TPALC_EV_IND_DATA					(TPALC_EV_MASK_IND | TPALC_EV_MASK_DATA)
#define TPALC_EV_IND_CLOSE					(TPALC_EV_MASK_IND | TPALC_EV_MASK_CLOSE)
#define TPALC_EV_IND_ABORT					(TPALC_EV_MASK_IND | TPALC_EV_MASK_ABORT)
#define TPALC_EV_IND_FIN_RECEIVE			(TPALC_EV_MASK_IND | TPALC_EV_MASK_FIN_RECEIVE)

#define TPALC_EV_CONF_OPEN					(TPALC_EV_MASK_CONF | TPALC_EV_MASK_OPEN)
#define TPALC_EV_CONF_CLOSE					(TPALC_EV_MASK_CONF | TPALC_EV_MASK_CLOSE)


/* These macros test whether an event is an indication or a request. */
#define TPALM_IS_IND(x)						(x & TPALC_EV_MASK_IND)
#define TPALM_IS_REQ(x)						(x & TPALC_EV_MASK_REQ)


/* Special values */
#define TPALC_PORT_UNSPEC					-1
#define TPALC_HOST_UNSPEC_STR_LEN			24

/* Transport protocols.		*/
#define TPALC_TRANSPORT_AAL5				0

/* Output statistic indices */
#define TPALC_OUTSTAT_END_TO_END_DELAY		0
#define TPALC_OUTSTAT_SEND_SIZE_BYTES		1
#define TPALC_OUTSTAT_TPUT_OUT_BYTES		2
#define TPALC_OUTSTAT_SEND_SIZE_PKTS		3
#define TPALC_OUTSTAT_TPUT_OUT_PKTS			4
#define TPALC_OUTSTAT_RCV_SIZE_BYTES		5
#define TPALC_OUTSTAT_TPUT_IN_BYTES			6
#define TPALC_OUTSTAT_RCV_SIZE_PKTS			7
#define TPALC_OUTSTAT_TPUT_IN_PKTS			8
#define TPALC_OUTSTAT_NUM_SESSIONS			9


/* Session state values for TPAL - TCP Interface process */
#define TPALC_TCP_SESS_STATE_UNCONF		0
#define TPALC_TCP_SESS_STATE_BOUND		1
#define TPALC_TCP_SESS_STATE_ESTAB		2
#define TPALC_TCP_SESS_STATE_CLOSING	3
#define TPALC_TCP_SESS_STATE_CLOSE_RCV	4

/* Interface flags used by TPAL - RSVP Interface process.	*/
#define	TPAL_INTF_TCP					0
#define	TPAL_INTF_UDP					1

/* Broadcast addresses for TPAL */
#define TPALC_BROADCAST_ADDRESS			"broadcast"
#define	TPALC_MPLS_BROADCAST_ADDRESS	"mpls_broadcast"

/* Limits for max tries in distribution outcome testing */
#define	TPALC_DIST_LOOP_LIMIT			"Distribution Outcome Loop Limit"
#define TPALC_DIST_DEFAULT_LOOP_LIMIT	1024

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif /* !defined (TPAL_H) */

