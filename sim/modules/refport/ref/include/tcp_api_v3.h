/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/tcp_api_v3.h (5419 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_encap_v4.pr.c.
 */
/* tcp_api.h */
/* Application Programmer's Interface		*/
/* definitions for the TCP example model.	*/

/****************************************/
/*		Copyright (c) 1987-2008			*/
/*		by OPNET Technologies, Inc.		*/
/*		(A Delaware Corporation)		*/
/*	7255 Woodmont Av., Suite 250  		*/
/*     Bethesda, MD 20814, U.S.A.       */
/*			All Rights Reserved.		*/
/****************************************/

#ifndef tcp_api_h
#define tcp_api_h

/***** Includes *****/

#include "oms_data_def.h"
#include <oms_dt.h>
#include <gna_api.h>
#include <llm_support.h>

#if defined (__cplusplus)
extern "C" {
#endif

/***** External Globals *****/

/***** Constants *****/

/* TCP command codes */
#define TCPC_COMMAND_OPEN_ACTIVE		1
#define TCPC_COMMAND_OPEN_PASSIVE		2
#define TCPC_COMMAND_SEND				3
#define TCPC_COMMAND_RECEIVE			4
#define TCPC_COMMAND_CLOSE				5
#define TCPC_COMMAND_ABORT				6

/* Connection status indications. */
#define TCPC_IND_NONE					0
#define TCPC_IND_SEG_FWD				1
#define TCPC_IND_ESTAB					2
#define TCPC_IND_CLOSED					3
#define TCPC_IND_ABORTED				4
#define TCPC_IND_CONNECT_REQUEST		5
#define TCPC_IND_CONNXN_REJECT			6
#define TCPC_IND_CONNXN_ACCEPT			7
#define TCPC_IND_CONNECT				8
#define TCPC_IND_FIN_RECEIVED			9
/* "Unspecified" codes. */
#define TCPC_STRM_INDEX_UNSPEC			0
#define TCPC_CONN_ID_UNSPEC				0
#define TCPC_PORT_UNSPEC				-1

/* "Invalid" codes. */
#define TCPC_CONN_ID_INVALID			-1

/* Reserved port values.		*/
/* TCP port 179 is used by the BGP */
#define TCPC_BGP_RESERVED_PORT			179

/* Boundary values for port numbers	*/
#define TCPC_MIN_ASSIGNABLE_PORT		1024
#define TCPC_MAX_ASSIGNABLE_PORT		(OPC_INT_INFINITY -1)
#define TCPC_NO_AVAIL_PORT				0

/* Options for tcp_data_send_with_options()	*/
#define	TCPC_OPT_NONE					0x00
#define	TCPC_OPT_FIN					0x01
#define	TCPC_OPT_URG					0x20

/* There is a new api function to open a tcp connection	*/
/* with a particular source address. #define the old	*/
/* function to call the new function with the src addr	*/
/* set to an invalid address.							*/
#define					tcp_connection_open(tcp_handle, rem_addr, rem_port, loc_port, command, ip_qos) \
						tcp_connection_with_source_open (tcp_handle, rem_addr, rem_port, IPC_ADDR_INVALID, loc_port, command, ip_qos)
/***** Typedefs *****/

/* TcpT_Port : TCP Port ID */
typedef int					TcpT_Port;

/* TcpT_Conn_Id : Local connection ID  */
typedef int					TcpT_Conn_Id;

/* Structure of an interface handle 	*/
/* which an application can use to		*/
/* communicate with TCP.				*/
typedef struct ApiT_Tcp_App_Handle
    {
    Objid   		app_mod_id;
    Objid   		tcp_mod_id;
	OmsT_Dt_Handle	tcp_dt_handle;
    int     		tcp_stream_index;
    int*    		next_available_port_ptr;
    Ici*    		tcp_ici_ptr;
    } ApiT_Tcp_App_Handle;

typedef struct TcpT_Conn_Open_Options
	{
	InetT_Address	local_address;
	TcpT_Port		local_port;
	int				ip_tos;
	Boolean			inet_support;
	} TcpT_Conn_Open_Options;

/***** Procdecs *****/
ApiT_Tcp_App_Handle 	tcp_app_register (Objid);
int						tcp_connection_with_source_open (ApiT_Tcp_App_Handle*, IpT_Address rem_addr, TcpT_Port rem_port, 
											 IpT_Address local_addr, TcpT_Port loc_port, int command, int ip_qos);
void					tcp_receive_command_send (ApiT_Tcp_App_Handle, int);
int						tcp_api_next_avail_port_get (ApiT_Tcp_App_Handle tcp_intf_hndl);
void					tcp_connection_close (ApiT_Tcp_App_Handle);
void 					tcp_connection_abort (ApiT_Tcp_App_Handle);
#define	tcp_data_send(hndl, pktptr) tcp_data_send_with_options (hndl, pktptr, TCPC_OPT_NONE)
void					tcp_data_send_with_options (ApiT_Tcp_App_Handle, Packet*, int);
void					tcp_api_fatal_error (const char*);
ApiT_Tcp_App_Handle     tcp_intf_hndl_copy (ApiT_Tcp_App_Handle); 
void					tcp_appl_name_from_rem_port_get (GnaT_App remote_port, char* appl_name);
int						tcp_connection_open_with_options_core (ApiT_Tcp_App_Handle*, InetT_Address rem_addr,
							TcpT_Port rem_port, int command, TcpT_Conn_Open_Options* options, int routing_instance);
void					tcp_app_handle_destroy (ApiT_Tcp_App_Handle* tcp_hndl_ptr);
void					tcp_conn_open_default_options_set (TcpT_Conn_Open_Options* options);
InetT_Address			tcp_connection_local_addr_get (ApiT_Tcp_App_Handle* tcp_handle_ptr);

/* Macros to set individual fields in the options structure.	*/
#define	tcp_conn_open_options_local_addr_set(_options_ptr, _local_addr)	((_options_ptr)->local_address = (_local_addr))
#define	tcp_conn_open_options_local_port_set(_options_ptr, _local_port)	((_options_ptr)->local_port = (_local_port))
#define	tcp_conn_open_options_ip_tos_set(_options_ptr, _ip_tos_value)	((_options_ptr)->ip_tos = (_ip_tos_value))
#define	tcp_conn_open_options_inet_support_set(_options_ptr, _inet_sup)	((_options_ptr)->inet_support = (_inet_sup))

/* IpT_Address wrapper to tcp_connection_local_addr_get			*/
#define tcp_connection_local_ip_addr_get(_tcp_handle_ptr)		(inet_ipv4_address_get (tcp_connection_local_addr_get (_tcp_handle_ptr)))

#define tcp_conn_routing_instance_set(tcp_hndl, instance)		op_ici_attr_set_int32 ((tcp_hndl)->tcp_ici_ptr, "routing instance", instance)
#define tcp_connection_open_with_options(tcp_hndl, rem_addr, rem_port, command, options)  \
		tcp_connection_open_with_options_core (tcp_hndl, rem_addr, rem_port, command, options, -1)
/***** Base Globals *****/

/***** Procedures *****/

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif /* ifndef tcp_api_h */
