/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/dhcp_pk_support.h (8314 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of dhcp/dhcp_mgr.pr.c.
 */
/* DHCP Protocol Packet support
 *
 ****************************************
 *	    Copyright (c) 2006-2008			*
 *		by OPNET Technologies, Inc.		*
 *       (A Delaware Corporation)      	*
 *    7255 Woodmont Av., Suite 250     	*
 *     Bethesda, MD 20814, U.S.A.       *
 *       All Rights Reserved.          	*
 ****************************************
 *
 * This file contains definitions for all protocol
 * related aspects of DHCP as defined in RFC3315
 * and RFC3633, as well as useful OPNET functions
 * for manipulating DHCP messages
 */

/* Protect from multiple includes: */
#ifndef _DHCP_PROTOCOL_SUPPORT_H_
#define _DHCP_PROTOCOL_SUPPORT_H_


/** Include directives.							**/
#include	<ip_rte_support.h>
#include	<opnet.h>
#include	<oms_pr.h>
#include	<oms_tan.h>


#if defined (__cplusplus)
extern "C" {
#endif


/* For debugging traces: */
#define LTRACE_ACTIVE	(op_prg_odb_ltrace_active ("dhcp"))


/* Multicast addresses: */
#define DHCPC_ADDR_ALL_AGENTS_AND_SERVERS	"FF02:0:0:0:0:0:1:2"
#define DHCPC_ADDR_ALL_SERVERS				"FF05:0:0:0:0:0:1:3"


/* Listening ports: */
#define DHCPC_PORT_CLIENT		546
#define DHCPC_PORT_SERVER		547
#define DHCPC_PORT_RELAY		547

/* Assignment type: */
#define DHCPC_ASSIGN_ADDR		1
#define DHCPC_ASSIGN_PREFIX		2
#define	DHCPC_NO_ADDR_AVAIL		-1
#define	DHCPC_NO_PREFIX_AVAIL	-2



/* Message types: */
#define DHCPC_MSG_SOLICIT		1
#define DHCPC_MSG_ADVERTISE		2
#define DHCPC_MSG_REQUEST		3
#define DHCPC_MSG_CONFIRM		4
#define DHCPC_MSG_RENEW			5
#define DHCPC_MSG_REBIND		6
#define DHCPC_MSG_REPLY			7
#define DHCPC_MSG_RELEASE		8
#define DHCPC_MSG_DECLINE		9
#define DHCPC_MSG_RECONFIGURE	10
#define DHCPC_MSG_INFO_REQUEST	11
#define DHCPC_MSG_RELAY_FORw	12
#define DHCPC_MSG_RELAY_REPLY	13
/* Since the Rapid Commit option effectively changes the
 * function of the Solicit and Reply messages, we include
 * an additional (internal) message type here for better
 * code readability:
 */
#define DHCPC_MSG_SOLICIT_RAPID	20
#define DHCPC_MSG_REPLY_RAPID	21


/* Option types: */
#define DHCPC_OPT_CLIENTID		1
#define DHCPC_OPT_SERVERID		2
#define DHCPC_OPT_IA_NA			3
#define DHCPC_OPT_IA_NA_DATA_LEN	40 /* hardcoded size of actual option data */
#define DHCPC_OPT_IA_TA			4
#define DHCPC_OPT_IAADDR		5
#define DHCPC_OPT_ORO			6
#define DHCPC_OPT_PREFERENCE	7
#define DHCPC_OPT_ELAPSED_TIME	8
#define DHCPC_OPT_RELAY_MSG		9
#define DHCPC_OPT_AUTH			11
#define DHCPC_OPT_UNICAST		12
#define DHCPC_OPT_STATUS_CODE	13
#define DHCPC_OPT_RAPID_COMMIT	14
#define DHCPC_OPT_USER_CLASS	15
#define DHCPC_OPT_VENDOR_CLASS	16
#define DHCPC_OPT_VENDOR_OPTS	17
#define DHCPC_OPT_INTERFACE_ID	18
#define DHCPC_OPT_RECONF_MSG	19
#define DHCPC_OPT_RECONF_ACCEPT	20
#define DHCPC_OPT_IA_PD			25
#define DHCPC_OPT_IA_PD_DATA_LEN	41	/* hardcoded size of actual option data */
#define DHCPC_OPT_IAPREFIX		26
#define DHCPC_OPT_NO_ASSIGN_DATA_LEN	18 /* hardcoded size of IA_NA or IA_PD options with no data */


/* Status codes: */
#define DHCPC_STATUS_SUCCESS		0
#define DHCPC_STATUS_UNSPECFAIL		1
#define DHCPC_STATUS_NOADDRSAVAIL	2
#define DHCPC_STATUS_NOBINDING		3
#define DHCPC_STATUS_NOTONLINK		4
#define DHCPC_STATUS_USEMULTICAST	5
#define DHCPC_STATUS_NOPREFIXAVAIL	6


/* DUID types: */
#define DHCPC_DUID_LLT		1
#define DHCPC_DUID_EN		2
#define DHCPC_DUID_LL		3
#define DHCPC_DUID_LL_LEN	14 /* hardcoded length of the data of this option */


/* Default Transmission and Retransmission Parameter values: */
#define DHCPC_TRP_SOL_MAX_DELAY		1	/* Max delay of first Solicit		*/
#define DHCPC_TRP_SOL_TIMEOUT		1	/* Initial Solicit timeout			*/
#define DHCPC_TRP_SOL_MAX_RT		120	/* Max Solicit timeout value		*/
#define DHCPC_TRP_REQ_TIMEOUT		1	/* Initial Request timeout			*/
#define DHCPC_TRP_REQ_MAX_RT		30	/* Max Request timeout value		*/
#define DHCPC_TRP_REQ_MAX_RC		10	/* Max Request retry attempts		*/
#define DHCPC_TRP_CNF_MAX_DELAY		1	/* Max delay of first Confirm		*/
#define DHCPC_TRP_CNF_TIMEOUT		1	/* Initial Confirm timeout			*/
#define DHCPC_TRP_CNF_MAX_RT		1	/* Max Confirm timeout				*/
#define DHCPC_TRP_CNF_MAX_RD		10	/* Max Confirm duration				*/
#define DHCPC_TRP_REN_TIMEOUT		10	/* Initial Renew timeout			*/
#define DHCPC_TRP_REN_MAX_RT		600	/* Max Renew timeout value			*/
#define DHCPC_TRP_REB_TIMEOUT		10	/* Initial Rebind timeout			*/
#define DHCPC_TRP_REB_MAX_RT		600	/* Max Rebind timeout value			*/
#define DHCPC_TRP_INF_MAX_DELAY		1	/* Max delay of first Info-request	*/
#define DHCPC_TRP_INF_TIMEOUT		1	/* Initial Info-request timeout		*/
#define DHCPC_TRP_INF_MAX_RT		120	/* Max Info-request timeout value	*/
#define DHCPC_TRP_REL_TIMEOUT		1	/* Initial Release timeout			*/
#define DHCPC_TRP_REL_MAX_RC		5	/* Max Release attempts				*/
#define DHCPC_TRP_DEC_TIMEOUT		1	/* Initial Decline timeout			*/
#define DHCPC_TRP_DEC_MAX_RC		5	/* Max Decline attempts				*/
#define DHCPC_TRP_REC_TIMEOUT		2	/* Initial Reconfigure timeout		*/
#define DHCPC_TRP_REC_MAX_RC		8	/* Max Reconfigure attempts			*/
#define DHCPC_TRP_HOP_COUNT_LIMIT	32	/* Max hop count in a Relay-forw message	*/


/* For statistics updates: */
#define DHCPC_CLIENT				1
#define DHCPC_SERVER				2
#define DHCPC_MSG_RETRANSMIT		100
#define DHCPC_COUNT_NEW_PREFIX		101
#define DHCPC_COUNT_NEW_ADDR		102
#define DHCPC_COUNT_RENEW_PREFIX	103
#define DHCPC_COUNT_RENEW_ADDR		104
#define DHCPC_TRANSACTION_DELAY		105


/* For indexing into packet fields by number using the op_pk_fd_*() functions
 * instead of the more costly op_pk_nfd_*() functions:
 */
#define DHCPC_PK_FIELD_MSG_TYPE		0
#define DHCPC_PK_FIELD_TRANS_ID		1
#define DHCPC_PK_FIELD_OPTIONS		2




/* Structure formats for supported DHCP options: */
typedef struct
	{
	int		code;		/* 2 bytes */
	int		length;		/* 2 bytes */
	int		simple_data;
	int		simple_data2;
	void*	complex_data;
	} DhcpT_Opt;

/* Structure for Statistic handles: */
typedef struct
	{
	/* Message type counters: */
	Stathandle	msg_count_solicit;
	Stathandle	msg_count_solicit_rapid;
	Stathandle	msg_count_advertise;
	Stathandle	msg_count_request;
	Stathandle	msg_count_reply;
	Stathandle	msg_count_reply_rapid;
	Stathandle	msg_count_renew;
	Stathandle	msg_count_rebind;
	
	/* Retransmits of any message type: */
	Stathandle	msg_count_retransmits;

	/* Number of new assignments created: */
	Stathandle	assign_count_prefix;
	Stathandle	assign_count_addr;

	/* Number of assignments renewed: */
	Stathandle	assign_renews_prefix;
	Stathandle	assign_renews_addr;
	
	/* Transaction delay: */
	Stathandle	trans_delay;

	} DhcpT_Stathandles;



/*** Function prototypes: ***/
/* DHCP options functions: */
DhcpT_Opt*		dhcp_opt_create(int code);
DhcpT_Opt*		dhcp_opt_copy(DhcpT_Opt* dhcp_opt_ptr);
void			dhcp_opt_destroy(DhcpT_Opt* dhcp_opt_ptr);
PrgT_List*		dhcp_optlist_create(void);
PrgT_List*		dhcp_optlist_copy(PrgT_List* dhcp_optlist_ptr, size_t PRG_ARG_UNUSED(size));
void			dhcp_optlist_destroy(PrgT_List* dhcp_optlist_ptr);
DhcpT_Opt*		dhcp_optlist_get_opt(int code, PrgT_List* dhcp_optlist_ptr);
DhcpT_Opt*		dhcp_opt_create_id(int code, Objid duid);
void*			dhcp_dummy_copyproc(void *ptr, size_t PRG_ARG_UNUSED(size));
void			dhcp_dummy_destroyproc(void *ptr);

/* DHCP message functions: */
Packet*			dhcp_msg_create(int msg_type, int trans_id);
void			dhcp_msg_parse(Packet* pkptr, int* type, int* trans_id);
void			dhcp_msg_finalize(Packet* pkptr, PrgT_List* dhcp_optlist_ptr);

/* DHCP protocol support function: */
double			dhcp_get_retrans_time(double RTprev, int IRT, int MRT);

/* DHCP process support functions: */
void				dhcp_init_pmo(void);
int					dhcp_get_ipv6_table_index_from_name(char* name,
									IpT_Rte_Module_Data* ip_support_module_ptr);
int					dhcp_connect_to_udp(int port_num, Objid module_id, Objid* udp_objid,
									int* input_strm, int* output_strm, Ici* ici_ptr);
DhcpT_Stathandles*	dhcp_get_global_stathandles(void);
DhcpT_Stathandles*	dhcp_get_local_stathandles(int node_type);
void				dhcp_stat_increment(int statistic, int node_type, int opt_value,
									DhcpT_Stathandles* global_stats, DhcpT_Stathandles* local_stats);
void				dhcp_log(const char* message, Boolean log_active, Log_Handle log_handle,
									PrgT_Log_Severity_Type severity);


#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif /* _DHCP_PROTOCOL_SUPPORT_H_ */
