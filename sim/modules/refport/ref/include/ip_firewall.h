/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/ip_firewall.h (3414 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/****************************************/
/*      Copyright (c) 1987-2008		*/
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

#ifndef _IP_FIREWALL_H_INCL_
#define _IP_FIREWALL_H_INCL_ 

#include "opnet.h"
#include "ip_rte_support.h"

EXTERN_C_BEGIN

#define IPC_PIX_ACL_SERVICE_PROTOCOL_TCP		1
#define IPC_PIX_ACL_SERVICE_PROTOCOL_UDP		2
#define IPC_PIX_ACL_SERVICE_PROTOCOL_TCP_UDP	3
#define IPC_PIX_ACL_SERVICE_PROTOCOL_INVALID	0

typedef enum IpT_Nat_Pkt_Dir
	{
	IpC_Nat_Pkt_Dir_Unknown,
	IpC_Nat_Pkt_Dir_Outgoing,
	IpC_Nat_Pkt_Dir_Incoming
	} IpT_Nat_Pkt_Dir;


typedef enum IpT_Nat_Hdr_Fd
	{
	IpC_Nat_Hdr_Fd_Src = 0, /* value must always be zero (used to index arrays)	*/
	IpC_Nat_Hdr_Fd_Dest = 1,
	IpC_Nat_Hdr_Fd_Num_Fds = 2, /* Always 2.  Used to determine size of array */
	IpC_Nat_Hdr_Fd_Both
	} IpT_Nat_Hdr_Fd;	 

/* Externally Callable Procedures	*/
#define IP_FIREWALL_IS_ENABLED(_iprmd_ptr)		(_iprmd_ptr->pix_info_ptr != OPC_NIL)
#define IP_PIX_IS_ENABLED(_iprmd_ptr)	(IP_FIREWALL_IS_ENABLED(_iprmd_ptr) && (_iprmd_ptr->vendor_name && (strcmp(_iprmd_ptr->vendor_name, "Cisco PIX") == 0)))
#define IP_CHECKPOINT_IS_ENABLED(_iprmd_ptr) (IP_FIREWALL_IS_ENABLED(_iprmd_ptr) && (_iprmd_ptr->vendor_name && (strcmp(_iprmd_ptr->vendor_name, "Check Point") == 0)))
#define IP_NAT_IS_ENABLED(_iprmd_ptr)		(_iprmd_ptr->nat_info_ptr != OPC_NIL) 
#define IP_NAT_IS_CLIENT_SIDE(_iprmd_ptr)	(_iprmd_ptr->nat_info_ptr->nat_on_client_side)
#define IP_FIREWALL_SUPPORTS_PROTOCOL(protocol)	((protocol == IpC_Protocol_Tcp)||(protocol == IpC_Protocol_Udp)|| \
												(protocol == IpC_Protocol_Icmp)||(protocol == IpC_Protocol_Basetraf))  

#define LTRACE_PIX_CONFIG_ACTIVE    (debug_mode && (op_prg_odb_ltrace_active ("ip_pix") || op_prg_odb_ltrace_active ("ip_pix_config")))
#define LTRACE_PIX_ACTIVE 			(op_sim_debug () && op_prg_odb_ltrace_active ("ip_pix"))	

void								ip_nat_init (IpT_Rte_Module_Data* iprmd_ptr);
IpT_Nat_Pkt_Dir						ip_nat_pkt_dir_get (Packet* pkptr, int in_intf, IpT_Rte_Module_Data* iprmd_ptr);
Compcode							ip_nat_xlate_pkt (Packet* pkptr, IpT_Nat_Hdr_Fd fd, int in_intf, int out_intf, IpT_Rte_Module_Data* iprmd_ptr, 
											char* err_msg, Boolean filter_present, Boolean pk_is_frag, Boolean* xlate_match_ptr);
void								ip_pix_init (IpT_Rte_Module_Data* iprmd_ptr);
Boolean								ip_pix_outbound_apply (Packet* pkptr, int in_intf, int out_intf, IpT_Rte_Module_Data* iprmd_ptr);
IpT_Acl_Ext_Port*					ip_pix_port_range_info_create (char* attr_str);
IpT_Acl_Table*						ip_pix_acl_table_build (IpT_Rte_Module_Data* iprmd_ptr);
Compcode							ip_pix_verify_reverse_path (Packet* pkptr, int in_intf, IpT_Rte_Module_Data* iprmd_ptr);
Compcode 							ip_checkpoint_antispoof_check (Packet* pkptr, int in_intf, IpT_Rte_Module_Data* iprmd_ptr);
void								ip_nat_xlate_config_print (IpT_Rte_Module_Data*	iprmd_ptr);
Boolean								ip_firewall_pkt_is_control_plane (IpT_Pkt_Socket_Info* socket_info_ptr);
List*								ip_firewall_filter_in_get (IpT_Rte_Module_Data* iprmd_ptr);
List*								ip_firewall_filter_out_get (IpT_Rte_Module_Data* iprmd_ptr);
Boolean								ip_nat_is_on_client_side (IpT_Rte_Module_Data* iprmd_ptr);

EXTERN_C_END

#endif	/* for _IP_FIREWALL_H_INCL	*/
