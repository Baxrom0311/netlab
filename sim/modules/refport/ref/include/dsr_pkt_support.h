/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/dsr_pkt_support.h (3024 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/* dsr_pkt_support.h */
/* Data Structures for the Options	*/
/* packet field in the DSR header	*/

/****************************************/
/*      Copyright (c) 1986-2008         */
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250       */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef	_DSR_PKT_SUPPORT_H_INCLUDED_
#define _DSR_PKT_SUPPORT_H_INCLUDED_

#include <ip_rte_v4.h>
#include <ip_addr_v4.h>

#if defined (__cplusplus)
extern "C" {
#endif

/********* CONSTANTS ***********/

/* Options Types in the DSR header	*/
#define	DSRC_ROUTE_REQUEST			2
#define	DSRC_ROUTE_REPLY			3
#define	DSRC_ROUTE_ERROR			4
#define	DSRC_ACK_REQUEST			5
#define DSRC_ACKNOWLEDGEMENT		6
#define	DSRC_SOURCE_ROUTE			7
#define	DSRC_PAD_1					0
#define	DSRC_PAD_N					1

/******* ERROR TYPES **********/
#define	DSRC_NODE_UNREACHABLE		1

/******* Packet field sizes ********/
#define DSR_HEADER_OPTIONS			32
#define IP_V4_ADDRESS_LENGTH 		32
#define IP_V6_ADDRESS_LENGTH		128

/***** Enumerated Data Types *******/
typedef enum
	{
	DsrC_Undef_Packet,
	DsrC_Higher_Layer_Packet,
	DsrC_Overheard_Packet,
	DsrC_Broadcast_Packet,
	DsrC_InRoute_Packet,
	DsrC_Destination_Packet
	} DsrT_Packet_Type;


typedef enum
	{
	DsrC_Previous_Hop,
	DsrC_Current_Hop,
	DsrC_Next_Hop
	} DsrT_Hop_Type;

/******** Data Structures *********/

/* Options field in the DSR packet	*/
typedef struct
	{
	int			option_type;
	int			option_length;
	void*		dsr_option_ptr;
	} DsrT_Packet_Option;

/* Route Request Option	*/
typedef struct
	{
	long int		identification;
	InetT_Address	target_address;
	List*			route_lptr;
	} DsrT_Route_Request_Option;

/* Route Reply Option	*/
typedef struct
	{
	Boolean			last_hop_external;
	List*			route_lptr;
	} DsrT_Route_Reply_Option;

/* Route Error Option	*/
typedef struct
	{
	int				error_type;
	int				salvage;
	InetT_Address	error_source_address;
	InetT_Address	error_dest_address;
	InetT_Address	unreachable_node_address;
	} DsrT_Route_Error_Option;

/* Acknowledgement Request Option	*/
typedef struct	
	{
	long int		identification;
	} DsrT_Acknowledgement_Request;

/* Acknowledgement Option	*/
typedef struct
	{
	long int		identification;
	InetT_Address	ack_source_address;
	InetT_Address	ack_dest_address;
	} DsrT_Acknowledgement;

/* DSR Source Route Option	*/
typedef struct
	{
	Boolean			export_route;
	Boolean			first_hop_external;
	Boolean			last_hop_external;
	int				salvage;
	int				segments_left;
	List*			route_lptr;
	} DsrT_Source_Route_Option;

/* ICI field associated with the DSR packet	*/
typedef struct
	{
	InetT_Address			next_hop_addr;
	int						output_table_index;
	IpT_Interface_Info*		interface_info_ptr;
	} DsrT_Route_Info;


#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes.	 */
#endif 	/*_DSR_PKT_SUPPORT_H_INCLUDED_		 */
