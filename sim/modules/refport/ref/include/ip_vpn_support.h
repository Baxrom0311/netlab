/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/ip_vpn_support.h (3637 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/** ip_vpn_support.h								**/
/** File that defines data structures and constants	**/

/*****************************************************/
/*           Copyright (c) 1987-2008                 */  
/*          by OPNET Technology, Inc.                */  
/*            (A Delaware Corporation)               */  
/*        7255 Woodmont Av., Suite 250              */  
/*     Bethesda, MD 20814, U.S.A.       */
/*              All Rights Reserved.                 */  
/*****************************************************/

/* Protect against multiple includes.   */
#ifndef _IP_VPN_SUPPORT_H_INCLUDED_
#define _IP_VPN_SUPPORT_H_INCLUDED_

/****** Include files ******/
#include <opnet.h>
#include <ip_addr_v4.h> 		/* InetT_Address */
#include <oms_dist_support.h>   /* distribution support*/
/* Macros.	*/

#if defined (__cplusplus)
extern "C" {
#endif

/* Data structures                          */

/* Tunnel operation mode data structure     */
typedef enum VpnT_Tunnel_Mode
	{
	VpnC_Tunnel_Mode_Invalid   = -1,        /* Invalid operation mode.   */
	VpnC_Tunnel_Mode_Voluntary,				/* Voluntary operation mode. */
	VpnC_Tunnel_Mode_Compulsory             /* Compulsory operation mode.*/
	} VpnT_Tunnel_Mode;


typedef struct VpnT_Delay_Info
	{
	OmsT_Dist_Handle encryption_delay; 		/* encryption delay distribution       */
	OmsT_Dist_Handle decryption_delay; 		/* decryption delay distribution       */
	} VpnT_Delay_Info;


typedef struct VpnT_Background_Info
	{
	double 			start;    				/* start time in second 				*/
	double 			end;      				/* end   time in second 				*/
	double 			traffic; 				/* backgroud traffics in bits/sec 		*/
	} VpnT_Background_Info;


typedef struct VpnT_Tunnel_Desc
	{
	InetT_Address 		src_ip;     		/* One of ip addresses on tunnel start router 	*/
	InetT_Address 		dest_ip;    		/* One of ip addresses on tunnel end router 	*/
	Objid				src_objid;  		/* Source object id                             */
	Objid				dest_objid; 		/* Destination object id                        */
	char				src_name  [256]; 	/* Source node name.  		                    */
	char				dest_name [256]; 	/* Destination node name.      		            */
	VpnT_Tunnel_Mode 	mode;       		/* tunnel operation mode.						*/
	VpnT_Delay_Info* 	delay;				/* delay distributions 							*/
	List* 				client_lptr;		/* list of incoming stream id of this tunnel 	*/
	List* 				background; 		/* background traffic information 				*/
	int 				conn_id_src;		/* connection id at tunnel source for statistics*/
	int 				conn_id_dest;		/* connection id at tunnel dest  for statistics */
	} VpnT_Tunnel_Desc;

typedef VpnT_Tunnel_Desc* VpnT_Tunnel_Desc_Handle;

typedef enum VpnT_Init_Code_Type
	{
	VpnC_Init_Code 		= 1000	/* Initilization Code for remote interrupt.*/
	} VpnT_Init_Code_Type;

/* Parent/child memory between IP_VPN and its parent */
typedef struct
    {
    Packet *    child_pkptr;
    double      vpn_delay;
    } VpnT_Ptc_Mem;


typedef struct IpT_L2TP_Info
	{
	Prohandle					vpn_process_handle;
	VpnT_Ptc_Mem				vpn_ptc_mem;
	} IpT_L2TP_Info;

/* Global list for VPN configuration */
extern List* ip_vpn_list_ptr;				/* The global list of tunnel descriptors.		*/

/* Externally callable function prototypes */
VpnT_Tunnel_Desc* oms_ip_vpn_conf_tunnel_create();

#define		ip_l2tp_vpn_is_enabled(_iprmd_ptr) ((_iprmd_ptr)->l2tp_info_ptr != OPC_NIL)	
#define 	ip_l2tp_vpn_process_invoke(_iprmd_ptr, argmem) (op_pro_invoke ((_iprmd_ptr)->l2tp_info_ptr->vpn_process_handle, argmem))

#if defined (__cplusplus)
}
#endif
/* Endif for protection against multiple includes. */
#endif /* _IP_VPN_SUPPORT_H_INCLUDED_ */
