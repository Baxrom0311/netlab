/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/mobile_ip_support.h (4756 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/* mobile_ip_support.h */
/* mobile ip related functions and constants. */

/****************************************/
/* 	     Copyright (c) 1987-2008    	*/
/*		by OPNET Technologies, Inc.		*/
/*		(A Delaware Corporation)		*/
/*	7255 Woodmont Av., Suite 250  		*/
/*     Bethesda, MD 20814, U.S.A.       */
/*			All Rights Reserved.		*/
/****************************************/

#ifndef _HDR_MOBILE_IP_SUPPORT_H_
#define _HDR_MOBILE_IP_SUPPORT_H_

#include	<opnet.h>
#include	<ip_rte_v4.h>
#include	<ip_rte_support.h>

#if defined (__cplusplus)
extern "C" {
#endif

#define		MipC_Reg_UDP_Port_Num	434

/* 24 bytes ICMP message. */
#define		MipC_Agent_Ad_Pk_Size	24  
#define		MIP_TRACE			op_prg_odb_ltrace_active ("mobile_ip")

/* Maximum number of log entry. */
#define		MipC_Log_Limit			20  

/* Some of the MIP code field values. */
#define		MipC_Reg_Reply_Code_Accept									0
#define		MipC_Reg_Reply_Code_Accept_No_Simultaneous_Binding			1
#define		MipC_Reg_Reply_Code_HA_Unreachable							88
#define		MipC_Reg_Reply_Code_Insufficient_Resources_FA				66
#define		MipC_Reg_Reply_Code_Insufficient_Resources_HA				130

typedef	enum MipC_Node_Type
	{
	MipC_Node_Type_HA,
	MipC_Node_Type_FA,
	MipC_Node_Type_HA_FA,
	MipC_Node_Type_MR,
	MipC_Node_Type_MN
	} MipC_Node_Type;

typedef	enum IcmpC_Type
	{
	IcmpC_Type_Unspecified,
	IcmpC_Type_Ping,
	IcmpC_Type_IRDP_Ad,
	IcmpC_Type_IRDP_Sol
	} IcmpC_Type;

typedef	enum MipC_Reg_Type
	{
	MipC_Reg_Type_Req,
	MipC_Reg_Type_Reply
	} MipC_Reg_Type;

typedef	enum MipC_Invoke_Type
	{
	MipC_Invoke_Type_IRDP,
	MipC_Invoke_Type_Tunnel_Check,
	MipC_Invoke_Type_IP_Datagram,
	MipC_Invoke_Type_Incoming_Intf_Check,
	MipC_Invoke_Type_Loopback_Intf_HA_Check
	} MipC_Invoke_Type;

typedef	enum MipC_Mn_Mr_Status
	{
	MipC_Mn_Mr_Status_Lost,
	MipC_Mn_Mr_Status_Home,
	MipC_Mn_Mr_Status_Foreign,
	MipC_Mn_Mr_Status_Pending
	} MipC_Mn_Mr_Status;


typedef struct MipT_Proc_Info
	{
	MipC_Node_Type			node_type;
	Prohandle				ip_phndl;				/* prohandle for ip_dispatch process. */
	Prohandle				mip_reg_mgr_phndl;		/* prohandle for reg manager process. */
	Objid					cfg_objid;				/* config attr objid. */
	IpT_Interface_Info*		intf_info_ptr;
	List*					intf_info_lptr;			/* Optional only for MR. */
	List*					intf_bcast_addr_lptr;	/* Optional only for MR. */
	Prohandle				pro_hndl;
	List*					proc_lptr;
	List*					node_visitor_list_lptr;	/* list of visitor lists to support multiple FA procs. */
	double					reg_req_processig_delay;	/* Delay for processing each registration request. */
	} MipT_Proc_Info;

typedef struct MipT_Invocation_Info
	{
	MipC_Invoke_Type		invocation_type;
	Packet*					pk_ptr;
	IpT_Interface_Info*		interface_ptr;
	IpT_Rte_Ind_Ici_Fields*	rte_info_ici_ptr;
	IcmpC_Type				irdp_type;
	Boolean					result;
	} MipT_Invocation_Info;

typedef struct MipT_IP_Invocation_Info
	{
	IpT_Rte_Module_Data*	module_data_ptr;
	Packet*					pk_ptr;
	} MipT_IP_Invocation_Info;

typedef struct MipT_FA_Visitor_List_Entry
	{
	Prohandle				agent_phndl;
	List*					local_visitor_lptr;
	List*					local_rejection_cache_lptr;
	} MipT_FA_Visitor_List_Entry;

typedef	struct MipT_List_Entry
	{
	InetT_Address		home_address;
	InetT_Address		care_of_address;
	double			lifetime;
	} MipT_List_Entry;



/* Procedure Declarartions. */
Boolean		mip_sup_is_mobility_enabled (IpT_Rte_Module_Data module_data);
Packet*		mip_sup_irdp_pkt_encapsulate (Packet*, InetT_Address, InetT_Address, int);
int			mip_sup_network_summary_print (const char*, void*);
Compcode	mip_sup_packet_check (IpT_Rte_Module_Data*, Packet*, IpT_Rte_Ind_Ici_Fields*);
Compcode	mip_sup_IRDP_packet_forward (IpT_Rte_Module_Data*, Packet*, IpT_Rte_Ind_Ici_Fields*, int);
Packet*		mip_sup_ip_in_ip_encapsulate (Packet*, InetT_Address);
Compcode	mip_sup_ip_in_ip_decapsulate (Packet*, Packet**);
Compcode	mip_sup_tunneled_pkt_check (IpT_Rte_Module_Data*, Packet*, IpT_Rte_Ind_Ici_Fields*);
int			mip_sup_tbl_idx_from_int_info_get (IpT_Rte_Module_Data*, IpT_Interface_Info*);
Compcode	mip_sup_incoming_interface_check (IpT_Rte_Module_Data*, int, IpT_Interface_Info**);
void		mip_sup_packet_send_to_ip (IpT_Rte_Module_Data*, Packet*);
double		mip_sup_activation_time_calculate (void);
Compcode	mip_sup_visitor_search_by_addr (List*, InetT_Address, Prohandle*);
void		mip_sup_log_warning (const char*);
void		mip_sup_prepare_animation (void);
void		mip_sup_draw_tunnel (Objid, InetT_Address, InetT_Address, Boolean);
void		mip_sup_agent_register (Objid, InetT_Address, MipC_Node_Type, List*, List*);
void		mip_sup_mn_mr_status_update (Objid, InetT_Address, MipC_Mn_Mr_Status, InetT_Address, InetT_Address);
void		mip_sup_pk_cleanup (MipT_Invocation_Info*);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif


#endif  /* HDR_MOBILE_IP_SUPPORT_H. */
