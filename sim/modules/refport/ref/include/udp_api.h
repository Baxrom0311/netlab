/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/udp_api.h (1425 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/* udp_api.h                                */
/* Application Programmer's Interface       */
/* definitions for the UDP example model.   */

/****************************************/
/*		Copyright (c) 1987-2008			*/
/*		by OPNET Technologies, Inc.		*/
/*		(A Delaware Corporation)		*/
/*	  7255 Woodmont Av., Suite 250 		*/
/*     Bethesda, MD 20814, U.S.A.       */
/*			All Rights Reserved.		*/
/****************************************/

#ifndef _UDP_API_H_INCL_
#define _UDP_API_H_INCL_

/***** Includes *****/

#if defined (__cplusplus)
extern "C" {
#endif

/***** External Globals *****/

/***** Constants *****/

/* UDP command codes */
#define UDPC_COMMAND_CREATE_PORT		1
#define UDPC_COMMAND_SEND				2	
#define UDPC_COMMAND_RECEIVE			3	

/* Connection status indications. */
#define UDPC_IND_NONE					0
#define UDPC_IND_SUCCESS				1
#define UDPC_IND_EADDRINUSE				2

/* "Unspecified" codes. */
#define UDPC_STRM_INDEX_UNSPEC			0
#define UDPC_NET_UNSPEC					-1
#define UDPC_NODE_UNSPEC				-1
#define UDPC_PORT_UNSPEC				-1

/* Maximu payload length in bits */
#define UDPC_MAX_PAYLOAD			524216 /*(65535-8)*8 */

/* Size of the UDP header.	*/
#define UDPC_DGRAM_HEADER_LEN_BYTES		8

/***** Typedefs *****/

/* UdpT_Port : UDP Port ID */
typedef int					UdpT_Port;

/***** Procdecs *****/

/***** Base Globals *****/

/***** Procedures *****/


#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif

