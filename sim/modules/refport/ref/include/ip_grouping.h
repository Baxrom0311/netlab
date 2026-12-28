/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/ip_grouping.h (3206 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/* ip_grouping.h */
/* Declarations for layer-3 link aggregation protocols.	*/

/****************************************/
/*      Copyright (c) 2004-2008       	*/
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250       */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/* Protect against multiple includes. 					*/
#ifndef	_IP_GROUPING_H_INCLUDED_
#define _IP_GROUPING_H_INCLUDED_

/** Include files.						**/
#include "bridge_header.h"
#include "lacp.h"

#if defined (__cplusplus)
extern "C" {
#endif

/** Constants							**/
#define IPC_MEMBER_INTF_INDEX_INVALID	-20

/** Enumarated types.					**/

/* Layer-2 technology used by the		*/
/* deployed aggregation protocol.		*/	
typedef enum IpT_Intf_Aggregation_Type
	{
	IpC_Intf_Aggregation_Type_Ethernet,
	IpC_Intf_Aggregation_Type_PPP,
	IpC_Intf_Aggregation_Type_ATM
	} IpT_Intf_Aggregation_Type;

/* If any, link aggregation protocol	*/
/* enabled on ports.					*/
typedef enum IpT_Aggregation_Protocol
	{
	IpC_No_Aggregation_Protocol = 0,
	IpC_LACP                    = 1,
	IpC_PAgP                    = 2
	} IpT_Aggregation_Protocol;

/* Reason of the invocation of the		*/
/* aggregation protocol process by IP.	*/
typedef enum IpT_Aggr_Pro_Invoke_Reason
	{
	IpC_Aggr_Pro_Pdu_Arrival,
	IpC_Aggr_Pro_Forwarding_Request
	} IpT_Aggr_Pro_Invoke_Reason;

/** Data Structures.					**/

/* Information record for physical 		*/
/* interface members of aggregate		*/
/* interfaces.							*/
typedef struct IpT_Member_Intf_Info
	{
	Boolean							status;
	Objid							intf_info_objid;
	Objid							connected_link_objid;
	char*							intf_name;
	OpT_Int64						mac_address;
	int								instrm;
	int								outstrm;
	int								addr_index;
	int								slot_index;
	IpT_Aggregation_Protocol		protocol; 
	} IpT_Member_Intf_Info;

/* Grouping specific information of an	*/
/* aggregate interface shared with the	*/
/* aggregation protocol.				*/
typedef struct IpT_Group_Intf_Info
	{
	char*							name;
	IpT_Intf_Aggregation_Type		aggregation_type;
	Objid							grp_intf_row_objid;
	IpT_Member_Intf_Info*			member_intf_array;
	int								num_members;
	
	Prohandle						aggr_prohndl;
	
	int								admin_key;
	LacpT_Distribution_Approach		dist_approach;
	struct LacpT_L3_Port_Config*	lead_lacp_port_ptr;	
	} IpT_Group_Intf_Info;

/* Argument memory associated with the	*/
/* invocations of the aggregation		*/
/* protocols by IP.						*/
typedef struct IpT_Aggr_Pro_Invoke_Info
	{
	IpT_Aggr_Pro_Invoke_Reason		invoke_reason;
	Packet*							pkt_ptr;
	IpT_Group_Intf_Info*			group_info_ptr;
	IpT_Member_Intf_Info*			member_intf_ptr; /* NIL if packet is to be dropped */
	} IpT_Aggr_Pro_Invoke_Info;

/* Grouping specific information to be stored in	*/
/* IP module data.									*/
typedef struct IpT_Grouping_Info
	{
	Prohandle						ip_grouping_prohandle;
	short*							instrm_to_member_index_array;
	} IpT_Grouping_Info;

/** Global Variables.					**/

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif /* _IP_GROUPING_H_INCLUDED_ */

