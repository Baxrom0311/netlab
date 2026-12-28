/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/oms_load_balancer.h (5477 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/* oms_load_balancer.h */
/* OPNET Model Support package - load balancer sub-package */

/* This package describes the basic data structure and     */
/* functions required for a load balancer.  The supported  */
/* balancing algorithms are random, round-robin, server    */
/* load based, and connection count based.                 */

/****************************************/
/*  	  Copyright (c)  2001-2008	    */
/*     by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

/* Protect against multiple includes */
#ifndef HDR_OMS_LOAD_BALANCER_H
#define HDR_OMS_LOAD_BALANCER_H

#ifndef OMSC_EXPORT
#define OMSC_EXPORT
#endif

/* ---- (SECTION_INCLUDE) INCLUDE FILES ---- */
#include "opnet.h"
#include <ip_addr_v4.h>

#if defined (__cplusplus)
extern "C" {
#endif

/* ---- (SECTION_SC) SYMBOLIC CONSTANTS ---- */
#define OMSC_LOAD_BALANCER_ADDRESS_NONE  0
#define OMSC_LOAD_BALANCER_AUTO_ADDRESS -1

/* ---- (SECTION_DT) DATA TYPES ---- */

typedef void* OmsT_Load_Balancer_Handle;

typedef enum 
    {
	OmsC_Load_Balancer_Policy_Random,
	OmsC_Load_Balancer_Policy_Round_Robin,
	OmsC_Load_Balancer_Policy_Load_Based,
	OmsC_Load_Balancer_Policy_Connection_Based
    } OmsT_Load_Balancer_Policy;

typedef enum 
    {
	OmsC_Load_Balancer_Protocol_Custom,
	OmsC_Load_Balancer_Protocol_Database,
	OmsC_Load_Balancer_Protocol_Email,
	OmsC_Load_Balancer_Protocol_FTP,
	OmsC_Load_Balancer_Protocol_HTTP,
	OmsC_Load_Balancer_Protocol_Print,
	OmsC_Load_Balancer_Protocol_Remote_Login,
	OmsC_Load_Balancer_Protocol_Video_Conferencing,
	OmsC_Load_Balancer_Protocol_Voice,
	OmsC_Load_Balancer_Protocol_All,      /* This must be the second */
 	                                      /* to last entry.          */
	OmsC_Load_Balancer_Protocol_None
    } OmsT_Load_Balancer_Protocol;
    
/* ---- (SECTION_FP) FUNCTION PROTOTYPES ---- */
/* Create a new load balancer.  Initially, it contains */
/* no connection information.                          */
OMSC_EXPORT OmsT_Load_Balancer_Handle  oms_load_balancer_create ();

/* Destroy the given load balancer. */
OMSC_EXPORT void  oms_load_balancer_destroy (
    OmsT_Load_Balancer_Handle  load_balancer_handle); 

/* Set the load balancing policy for the given protocol. */
OMSC_EXPORT void  oms_load_balancer_policy_set (
    OmsT_Load_Balancer_Handle    load_balancer_handle,
    OmsT_Load_Balancer_Policy    policy,
    OmsT_Load_Balancer_Protocol  protocol);  

/* Get the policy for a given protocol. */
OMSC_EXPORT OmsT_Load_Balancer_Policy  oms_load_balancer_policy_get (
    OmsT_Load_Balancer_Handle    load_balancer_handle,
    OmsT_Load_Balancer_Protocol  protocol);

/* Register the IP address as a server for the specified protocol. */
OMSC_EXPORT void  oms_load_balancer_address_register (
    OmsT_Load_Balancer_Handle    load_balancer_handle,
    IpT_Address                  ip_address,
    int                          selection_weight,
    OmsT_Load_Balancer_Protocol  protocol);

/* Deregister the IP address.  This server will no longer be available */
/* for the load balancing selection for the given protocol.            */
OMSC_EXPORT void  oms_load_balancer_address_deregister (
    OmsT_Load_Balancer_Handle    load_balancer_handle,
    IpT_Address                  ip_address,
    OmsT_Load_Balancer_Protocol  protocol);

/* Determine if the given IP address is registered for the given */
/* protocol.                                                     */
OMSC_EXPORT Boolean   oms_load_balancer_address_is_registered (
    OmsT_Load_Balancer_Handle    load_balancer_handle,
    IpT_Address                  ip_address,
    OmsT_Load_Balancer_Protocol  protocol);

/* Find the number of servers registered for the given protocol. */
OMSC_EXPORT int   oms_load_balancer_num_addresses_registered (
    OmsT_Load_Balancer_Handle    load_balancer_handle,
    OmsT_Load_Balancer_Protocol  protocol);

/* Return the address most appropriate for handling a request based  */
/* on the protocol and the load balancing policy.                    */
OMSC_EXPORT IpT_Address   oms_load_balancer_server_choose (
    OmsT_Load_Balancer_Handle    load_balancer_handle,
    IpT_Address                  client_address,
    OmsT_Load_Balancer_Protocol  protocol,
    double                       current_time);

/* Take a port number and return the constant for the appropriate protocol. */
OMSC_EXPORT OmsT_Load_Balancer_Protocol  oms_load_balancer_port_number_translate (
    int  port_number);

/* Given a protocol, return the string name */
OMSC_EXPORT const char*  oms_load_balancer_protocol_string_get (
    OmsT_Load_Balancer_Protocol protocol);

/* Mark the given address as enabled and consider it as a candidate. */
OMSC_EXPORT void  oms_load_balancer_address_enable (
    OmsT_Load_Balancer_Handle    load_balancer_handle,
    IpT_Address                  ip_address,
    OmsT_Load_Balancer_Protocol  protocol);

/* Mark the given address as disabled and do not consider it as a candidate. */
OMSC_EXPORT void  oms_load_balancer_address_disable (
    OmsT_Load_Balancer_Handle   load_balancer_handle,
    IpT_Address                 ip_address,
    OmsT_Load_Balancer_Protocol protocol);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif

