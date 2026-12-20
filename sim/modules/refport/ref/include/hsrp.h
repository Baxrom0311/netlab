/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/hsrp.h (5599 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/* hsrp.h								*/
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
#ifndef	_HSRP_H_INCLUDED_
#define _HSRP_H_INCLUDED_

/* Include directives.			*/
#include <opnet.h>
#include <ip_dgram_sup.h>
#include <ip_addr_v4.h>
#include <ip_mcast_support.h>

#if defined (__cplusplus)
extern "C" {
#endif

#define			HSRPC_UDP_PORT				1985
#define			HSRPC_MCAST_PORT			IP_MCAST_NO_PORT
#define			HSRPC_SIZEOF_CHAR_ARRAY		256

extern IpT_Address	HsrpI_Mcast_Address;

typedef OpT_Int64 HsrpT_Mac_Address;

/**************** ENUMERATOR TYPES ***************/

/* HsrpT_Intrpt_Type: Interrupt type. Enumerates the possible interrupts 	*/
/* handled by Hsrp process.													*/
typedef enum HsrpT_Intrpt_Code
	{
	/* Notification from IP					*/
	HsrpC_Intrpt_Invalid		= 0,
	HsrpC_Intrpt_Hsrp			= 1,
	HsrpC_Intrpt_Listen			= 2,
	HsrpC_Intrpt_Learn			= 3,
	HsrpC_Intrpt_Speak			= 4,
	HsrpC_Intrpt_Standby		= 5,
	HsrpC_Intrpt_Active			= 6,
	HsrpC_Intrpt_Initial		= 7,
	HsrpC_Intrpt_Active_Expire	= 8,
	HsrpC_Intrpt_Standby_Expire = 9,
	HsrpC_Intrpt_Hello_Expire 	= 10,
	HsrpC_Intrpt_Start_Preempt	= 11,
	HsrpC_Intrpt_Restart		= 12
	} HsrpT_Intrpt_Code;

typedef enum HsrpT_State
	{
	HsrpC_State_Initial			= 0,
	HsrpC_State_Learn			= 1,
	HsrpC_State_Listen			= 2,
	HsrpC_State_Speak			= 4,
	HsrpC_State_Standby			= 8,
	HsrpC_State_Active			= 16,
	HsrpC_State_Not_Active		= 32
	} HsrpT_State;

typedef enum HsrpT_Op_Code
	{
	HsrpC_Op_Code_Hello			= 0,
	HsrpC_Op_Code_Coup			= 1,
	HsrpC_Op_Code_Resign		= 2,
	HsrpC_Op_Code_None
	} HsrpT_Op_Code;

typedef enum
    {
	HsrpC_Event_Invalid			= 0,
	HsrpC_Event_Init			= 1,
	HsrpC_Event_Msg_Rcvd		= 2,
	HsrpC_Event_Node_Fail		= 3,
    HsrpC_Event_Node_Rec		= 4,
    HsrpC_Event_Node_Fail_Rec	= 5,
	HsrpC_Event_Link_Fail		= 6,
    HsrpC_Event_Link_Rec		= 7,		
	HsrpC_Event_Link_Fail_Rec	= 8,
	HsrpC_Event_Stop_Time		= 9
	} HsrpT_Event_Type;

/********************** STRUCTURE TYPES *********************/
/************ Layout Order for Memory Compaction ************/
/***													   **/
/*** Double -> Pointer ->Long ->Int/Float -> Short -> Char **/
/***													   **/
/************************************************************/

typedef struct HsrpT_Virtual_Addr_Info
	{
	InetT_Address		virtual_ip_address;
	List*				secondary_addr_lptr;
	HsrpT_Mac_Address	virtual_mac_address;
	Boolean				addr_active;
	} HsrpT_Virtual_Addr_Info;

typedef struct HsrpT_Info
	{
	HsrpT_Virtual_Addr_Info**	virtual_addrs_array_ptr;
	int							num_groups;
	} HsrpT_Info;

typedef struct HsrpT_Group_Stathandles
	{
	Stathandle					total_traffic_sent_bps_sth;
	Stathandle					total_traffic_sent_pps_sth;
	Stathandle					total_traffic_received_bps_sth;
	Stathandle					total_traffic_received_pps_sth;
	} HsrpT_Group_Stathandles;

typedef struct HsrpT_Group_Node_Stathandles
	{
	HsrpT_Group_Stathandles*	group_stat_handles_ptr;
	Stathandle					traffic_sent_bps_sth;
	Stathandle					traffic_sent_pps_sth;
	Stathandle					traffic_received_bps_sth;
	Stathandle					traffic_received_pps_sth;
	Stathandle					router_status_sth [2];
	} HsrpT_Group_Node_Stathandles;

typedef struct HsrpT_Tracking_Info
	{
	char*						iface_name;
	int							iface_dec_priority;
	} HsrpT_Tracking_Info;

typedef struct HsrpT_Group_Info
	{
	Prohandle 					prohandle;
	double						iface_delay;
	double						rtr_reload_delay;
	double						preempt_delay;
	double						hello_interval;
	double						hold_time;
	char*						group_name;
	char*						interface_name;
	HsrpT_Virtual_Addr_Info*	groups_virtual_addr_info_ptr;
	HsrpT_Virtual_Addr_Info**	virtual_addrs_array_ptr;
	HsrpT_Tracking_Info**		iface_tracking_array_ptr;
	HsrpT_Group_Node_Stathandles* group_stathandles_ptr;
	Ici**						udp_command_ici_pptr;	
	int							num_ifaces_tracked;
	int							interface_num;
	int							virtual_addrs_array_index;
	int							group_id;
	int							iface_priority;
	} HsrpT_Group_Info;

typedef struct HsrpT_Message_Fields
	{
	double						hello_time;
	double						hold_time;
	HsrpT_Virtual_Addr_Info*	virtual_address_info_ptr;
	InetT_Address				iface_address;
	HsrpT_State					state;	
	HsrpT_Op_Code				op_code;
	int							version;
	int							priority;
	int							group_id;
	} HsrpT_Message_Fields;

typedef struct HsrpT_Event
	{
	Packet*                		pkt_ptr;
	HsrpT_Group_Info*			group_info_ptr;
	List*						prohandle_lptr;
	char*						iface_name;
	char						pkt_in_iface [512];
    HsrpT_Event_Type      		ev_type;
	int					   		intf_index; /* Used as the index of failed link	*/
											/* so that child process does not	*/
   											/* need to find it again.			*/
	} HsrpT_Event;

HsrpT_Virtual_Addr_Info*	hsrp_virtual_address_info_copy (HsrpT_Virtual_Addr_Info* virtual_addr_info_ptr);
void						hsrp_virtual_address_info_dealloc (HsrpT_Virtual_Addr_Info* addr_info_ptr);
HsrpT_Message_Fields*		hsrp_support_message_fields_copy (HsrpT_Message_Fields* orig_msg_fields_ptr);
void						hsrp_support_message_fields_dealloc (HsrpT_Message_Fields* msg_fields_ptr);
void 						hsrp_log_handles_init (void);
void						hsrp_switch_sim_eff_log_write (void);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif /* _HSRP_H_INCLUDED_ */
