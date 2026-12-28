/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/mipv6_support.h (5237 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/* mipv6_support.h: Header file for MIPv6 */
/* EXtension Headers processing.					   	*/

/****************************************/
/*      Copyright (c) 2004-2008       */
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*          Bethesda, MD, U.S.A.        */
/*       All Rights Reserved.           */
/****************************************/

#ifndef _MIPV6_SUPPORT_H_INCL_
#define _MIPV6_SUPPORT_H_INCL_

#include <opnet.h>
#include <prg_bin_hash.h>
#include "ip_addr_v4.h"
#ifndef HDR_IP_RTE_SUPPORT_H
#	include "ip_rte_support.h"
#endif
#include "mipv6_defs.h"

/* Value for the next_header fields in the 		*/
/* Mobility Extension Header 					*/
/* (draft-ietf-mobileip-ipv6).					*/
#define	MIPV6C_IPPROTO_NONE		59	

/* Number of Mobility Messages used by the 		*/
/* Mobile IPv6 model.							*/
#define	MIPV6C_MOB_MSG_COUNT	8	

/* Used by MIPv6 data plane to indicate MIPv6 	*/
/* control plane when to start a binding 		*/
/* procedures with correspondent nodes 			*/
/* (interrupt code).							*/
#define MIPV6C_START_BINDING_INTRPT_CODE 2777


EXTERN_C_BEGIN

/********* Binding tables definitions. **********/

/* Binding Cache Table used by HA and CN.		*/
typedef struct
	{
	InetT_Address					co_address;
	Evhandle						lifetime_ev;
	IpT_Interface_Info *			serving_ha_iface_ptr;
	}Mipv6T_Bind_Cache_Entry;

/* Binding Cache Table used by HA and CN.		*/
typedef struct
	{
	InetT_Address						bind_address;
	Evhandle							lifetime_ev;
	Mipv6T_Bind_Update_Entry_Status		status;
	Boolean								home_test_ok;
	Boolean								care_of_test_ok;
	Boolean								home_agent_entry;
	Evhandle							retx_ev;
	double								retx_time;
	}Mipv6T_Bind_Update_Entry;


/********* IPv6 Mobility Header messages. *******/
/* This messages are carried by the mobility 	*/
/* header.										*/
	
/* Binding Update Message.						*/	
typedef struct 
	{
	Mipv6T_Bind_Ack_Status_Value	status;
	OpT_uInt16						seq;
	OpT_uInt16						lifetime;	/* Time units before the binding	*/
												/* MUST be considered expired. One 	*/
												/* time unit => 4sec.				*/	
	} Mipv6T_Bind_Ack_Msg;

/* Binding Acknowledgement Message.				*/
typedef struct 
	{
	OpT_uInt16 		seq;
	Boolean			ack;			/* If set the mobile request a binding 			*/
									/* 	acknoledgement.								*/
	Boolean			home_reg;		/* If set the mobile is requesting Home Agent 	*/
									/* services to the receiving node.				*/
	OpT_uInt16		lifetime;		/* Time units before the binding MUST 			*/
									/* be considered expired. One time unit => 4sec.*/	
	
	InetT_Address	home_address;
	}  Mipv6T_Bind_Update_Msg ;

/* Binding Error Message.						*/
typedef struct Mipv6T_Bind_Error_Msg
	{
	Mipv6T_Bind_Error_Status_Value	status;
	InetT_Address					home_address;	/* The home address contained 	*/
													/* in the destination header.	*/
	} Mipv6T_Bind_Error_Msg;

/* Define a union that represents all mobility	*/
/* messages. The messages included are those 	*/
/* relevant to the simulation (e.g. routability	*/
/* test messages not needed).					*/
typedef union Mipv6T_Mobility_Msg
	{
	Mipv6T_Bind_Update_Msg		bind_update;
	Mipv6T_Bind_Ack_Msg			bind_ack;
	Mipv6T_Bind_Error_Msg		bind_error;
	} Mipv6T_Mobility_Msg;


typedef struct Mipv6T_Bind_Params
	{
	double	timeout;
	OpT_uInt16	max_attempts;
	OpT_uInt16	lifetime_requested;
	} Mipv6T_Bind_Params;

typedef struct Mipv6T_Route_Test_Params
	{
	double			timeout;
	OpT_uInt16		max_attempts;
	} Mipv6T_Route_Test_Params;	

typedef struct Mipv6T_Mobile_Node_Shared_Mem
	{
	Mipv6T_Node_Type		node_type;
	Prohandle				ip_phndl;				/* prohandle for ip_dispatch process. */
	IpT_Interface_Info*		intf_info_ptr;
	Prohandle				pro_hndl;
	InetT_Address			home_agent_address;
	Boolean					route_optimization_enabled;
	Mipv6T_Bind_Params*		bind_params_ptr;
	Mipv6T_Route_Test_Params*	route_test_params_ptr;	
	} Mipv6T_Mobile_Node_Proc_Shared_Mem;

typedef struct Mipv6_Trigger_Route_OpT_Event_Info
	{
	InetT_Address	cn_address;
	}Mipv6_Trigger_Route_OpT_Event_Info;

void	mipv6_proc_mgr_create (IpT_Rte_Module_Data* module_data_ptr);
Boolean	mipv6_configuration_is_enabled (IpT_Rte_Module_Data* module_data_ptr);
void	mipv6_sup_mobile_ipv6_packet_process (IpT_Rte_Module_Data* iprmd_ptr,	IpT_Dgram_Fields** pk_fd_pptr, Packet **pkpptr, Boolean packet_from_lower_layer);
void	mipv6_ctrl_traffic_received_stat_update (IpT_Rte_Module_Data* iprmd_ptr, Packet* pkptr);
void	mipv6_ctrl_traffic_sent_stat_update (IpT_Rte_Module_Data* iprmd_ptr, Packet* pkptr);
void	mipv6_tunnel_traffic_received_stat_update (IpT_Rte_Module_Data* iprmd_ptr, Packet* pkptr);
void	mipv6_tunnel_traffic_sent_stat_update (IpT_Rte_Module_Data* iprmd_ptr, Packet** pkptr, double inner_pkt_size);
void	mipv6_binding_update_list_size_stat_update (IpT_Rte_Module_Data* iprmd_ptr);
void	mipv6_binding_cache_table_size_stat_update (IpT_Rte_Module_Data* iprmd_ptr);
void	mipv6_route_optimization_sent_traffic_stat_update (IpT_Rte_Module_Data* iprmd_ptr, double orig_pkt_size, double new_pkt_size);
void	mipv6_route_optimization_received_traffic_stat_update (IpT_Rte_Module_Data* iprmd_ptr, double pkt_size);

EXTERN_C_END

#endif /* #ifndef _MIPV6_SUPPORT_H_INCL_ */



