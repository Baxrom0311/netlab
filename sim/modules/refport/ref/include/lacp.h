/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/lacp.h (6113 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/* lacp.h */
/* Header file for declarations commonly used by the	*/
/* process models lacp_l2 and lacp_l3, which are child	*/
/* processes of process models bridge_dispatch_v2 and	*/
/* ip_dispatch, respectively.							*/

/****************************************/
/*      Copyright (c) 2004-2008       	*/
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250       */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/* Protect against multiple includes. 					*/
#ifndef	_LACP_HEADER_H_INCLUDED_
#define _LACP_HEADER_H_INCLUDED_

/** Include files.			**/
#include <bridge_header.h>
#include <ip_addr_v4.h>
#include <prg_bin_hash.h>

#if defined (__cplusplus)
extern "C" {
#endif

/** Special values.			**/

/* Protocol specific constants.				*/
#define		LACPC_FAST_PERIODIC_TIME		1.0	 /* sec */
#define		LACPC_SLOW_PERIODIC_TIME		30.0 /* sec */

/* Stop time for periodic LACP messages		*/
/* when LACP simulation efficiency is		*/
/* enabled. A value below 65 seconds is not	*/
/* recommended for proper initial operation	*/
/* of the LACP protocol.					*/
#define		LACPC_STOP_TIME					65.0 /* sec */

/* Value used when LACP is not deployed.	*/
#define		NO_LACP_ENABLED					-1

/* Default values when partner information	*/
/* is unavailable.							*/
#define		LACPC_PRIORITY_UNASSIGNED		-1
#define		LACPC_ADDRESS_UNASSIGNED		-1

/* Special value indicating undefined port	*/
/* number.									*/
#define		LACPC_NO_PORT					-1

/* Special values for the keys that will be	*/
/* auto-assigned. IMPORTANT: these two		*/
/* values must be negative AND 				*/
/* LACPC_KEY_UNASSIGNED must be greater		*/
/* than LACPC_KEY_UNASSIGNED_IND.			*/
#define		LACPC_KEY_UNASSIGNED			-1
#define		LACPC_KEY_UNASSIGNED_IND		-2

/* Size of the hash table used by the		*/
/* aggregators to search the assigned ports	*/
/* of conversation. The actual size of the	*/
/* table is 2^n where n is the value		*/
/* defined by this constant.				*/
#define		LACPC_AGG_HASH_TBL_LOG_SIZE		6
	
/* Interrupt codes.							*/
#define		LACPC_TX_FAST_PERIODIC			0
#define		LACPC_TX_SLOW_PERIODIC			1

/** Enumarated types.		**/

/* LACP Operation Modes.					*/
typedef enum LacpT_Operation_Mode
	{
	LacpC_On,
	LacpC_Off,
	LacpC_Active,
	LacpC_Passive
	} LacpT_Operation_Mode;

/* LACP port speeds, which determines the	*/
/* timeout duration for partber information	*/
/* and the frequency of partner's periodic	*/
/* LACPDUs.									*/
typedef enum LacpT_Port_Speed
	{
	LacpC_Slow_Port = OPC_BOOLINT_DISABLED,
	LacpC_Fast_Port = OPC_BOOLINT_ENABLED
	} LacpT_Port_Speed;

/* Port Status Information.					*/
typedef enum LacpT_Port_Status
	{
	LacpC_Up,
	LacpC_Down,
	LacpC_Suspended
	} LacpT_Port_Status;

/* Bit maps for the "state" fields of the	*/
/* LACPDU messages.							*/
typedef enum LacpT_State_Bit_Maps
	{
	LacpC_Activity_Bit         = 0x01,
	LacpC_Timeout_Bit   	   = 0x02,
	LacpC_Aggregation_Bit	   = 0x04,
	LacpC_Synchronization_Bit  = 0x08,
	LacpC_Collecting_Bit	   = 0x10,
	LacpC_Distributing_Bit     = 0x20,
	LacpC_Defaulted_Bit        = 0x40,
	LacpC_Expired_Bit 		   = 0x80,
	
	/* Values that represent a group of		*/
	/* these bits.							*/	
	LacpC_State_Info_Bits_0123 = 0x0F
		
	} LacpT_State_Bit_Maps;	

/* Distribution algorithm approaches used	*/
/* by the aggregators.						*/
typedef enum LacpT_Distribution_Approach
	{
	LacpC_Src_Layer2     = 0,
	LacpC_Dst_Layer2     = 1,
	LacpC_Src_Dst_Layer2 = 2,
	LacpC_Src_Layer3     = 3,
	LacpC_Dst_Layer3     = 4,
	LacpC_Src_Dst_Layer3 = 5,
	LacpC_Src_Layer4     = 6,
	LacpC_Dst_Layer4     = 7,
	LacpC_Src_Dst_Layer4 = 8
	} LacpT_Distribution_Approach;

/** Data Structures.		**/

/* Element record of aggregators' port		*/
/* list.									*/
typedef struct LacpT_Port_List_Element
	{
	int								node_port_no;
	int								lacp_port_no;
	Boolean							enabled;
	} LacpT_Port_List_Element;

/* Element record for aggregator's ARP		*/
/* request list, which is implemented as	*/
/* linked list.								*/
typedef struct LacpT_Arp_Req_Record
	{
	OpT_Int64						src_mac_addr;
	IpT_Address						dst_ip_addr;
	int								lacp_port_no;
	struct LacpT_Arp_Req_Record*	next;
	} LacpT_Arp_Req_Record;

/* Aggregator configuration record.			*/
typedef struct LacpT_Aggregator_Config
	{
	int								mac_client_port_no;
	int								oper_key;
	int								partner_oper_key;
	int								partner_system_priority;
	OpT_Int64						partner_system_address;
	int								state;
	int								port_count;
	LacpT_Port_List_Element*		port_list;
	LacpT_Distribution_Approach		dist_approach;
	PrgT_Bin_Hash_Table*			hash_table;
	int								next_port_to_assign;
	LacpT_Arp_Req_Record*			arp_req_list_hptr;  /* Used only by lacp_l2	*/
	LacpT_Arp_Req_Record*			arp_req_list_tptr;	/* Used only by lacp_l2	*/
	} LacpT_Aggregator_Config;

/** Function Prototypes for		**/
/** lacp_notif_log_support.ex.c	**/
extern void		lacp_notification_log_init (void);
extern void		lacp_l2_pagp_enabled_port_log_write (int stream_index);
extern void		lacp_l2_duplicate_group_name_log_write (const char* group_name);
extern void		lacp_l2_missing_group_record_log_write (int stream_index, const char* group_name);
extern void		lacp_l2_duplicate_admin_key_log_write (int admin_key, const char* group1_name, const char* group2_name);
extern void		lacp_l2_suspended_port_log_write (int port_no, const char* group_name, int first_member_port_no);
extern void		lacp_l2_late_suspended_port_log_write (int port_no, const char* group_name);
extern void		lacp_l3_pagp_enabled_intf_log_write (const char* intf_name);
extern void		lacp_l3_duplicate_admin_key_log_write (int admin_key, const char* group1_name, const char* group2_name);
extern void		lacp_l3_suspended_port_log_write (const char* intf_name, const char* group_name, double data_rate);
extern void		lacp_l3_all_suspended_members_log_write (const char* group_name);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif /* _LACP_HEADER_H_INCLUDED_ */
