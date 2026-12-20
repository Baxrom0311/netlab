/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/oms_devices.h (3014 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/* oms_devices.h */
/* Definitions file for general device related */
/* structures and procedures.				   */

/****************************************/
/* 	     Copyright (c) 1987-2008    	*/
/*		by OPNET Technologies, Inc.		*/
/*		(A Delaware Corporation)		*/
/*	7255 Woodmont Av., Suite 250  		*/
/*     Bethesda, MD 20814, U.S.A.       */
/*			All Rights Reserved.		*/
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef	_OMS_DEVICES_H_INCLUDED_
#define _OMS_DEVICES_H_INCLUDED_

/* Symbolic constant for export	*/
#ifndef OMSC_EXPORT
#define OMSC_EXPORT
#endif

#include "tcp_seg_sup.h"
#include "udp_dgram_sup.h"
#include "ip_addr_v4.h"
#include "ip_dgram_sup.h"
#include "gna_support.h"
#include "ip_with_rip_v3.h"
#include "tcp_api_v3.h"
#include "oms_dist_support.h"

#if defined (__cplusplus)
extern "C" {
#endif

/*	Enum for transport connection port information. 	 */
typedef enum
	{
	OmsC_Dv_Loc_Port_Unspec = -10,
	OmsC_Dv_Rem_Port_Unspec = -9,
	OmsC_Dv_Other_Applications = -8,
	OmsC_Dv_Ftp_Port = 20,
	OmsC_Dv_Rlogin_Port = 23,
	OmsC_Dv_Email_Port = 25,
	OmsC_Dv_Http_Port = 80,
	OmsC_Dv_Video_Port = GNAC_PORT_BASE,
	OmsC_Dv_Database_Port,
	OmsC_Dv_Print_Port,
	OmsC_Dv_Cust_App_Port = 450,
	OmsC_Dv_Voice_Port
	} OmsT_Dv_Port;

/* Data structure describing the device's CPU usage	status */
typedef enum
	{
	OmsC_Dv_Processor_Idle,
	OmsC_Dv_Processor_Busy
	} OmsT_Dv_Proc_Status;

/* Data structure describing the processing */
/* scheme used by the device.				*/
typedef enum
	{
	OmsC_Dv_Centralized = 0,
	OmsC_Dv_Slot_Based
	} OmsT_Dv_Proc_Scheme;

/* Data structure describing a proxy server.		*/
typedef struct
	{
	/* Application served by the proxy server.      */
	/* Applications are uniquely defined by port    */
	/* numbers in tcp and udp datagrams.            */
	OmsT_Dv_Port         application;

	/* Flag indicating whether a proxy server is    */
	/* deployed for this application. If there is   */
	/* not a proxy server for the application then  */
	/* all datagram containing data of this         */
	/* application will be rejected by the firewall.*/
	Boolean              accept;

	/* Forwarding rate of the proxy server for this */
	/* application.                                 */
	OmsT_Dist_Handle	latency_dhandle;
	} OmsT_Dv_Proxy_Info;

/* Externally callable procedures.			*/
OMSC_EXPORT Boolean             oms_dv_device_is_firewall (Objid node_objid, List** proxy_info_table_lpptr);
OMSC_EXPORT Boolean				oms_dv_device_is_cache_server (Objid node_objid);
OMSC_EXPORT Boolean             oms_dv_device_is_ipcloud  (Objid node_objid, Objid module_objid);
OMSC_EXPORT Boolean             oms_dv_firewall_accept (Packet* pkptr, List* proxy_info_table_lptr, double* delay_ptr);
OMSC_EXPORT OmsT_Dv_Port 		oms_dv_port_from_application_name (const char* application_name);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif /* _OMS_DEVICES_H_INCLUDED_ */
