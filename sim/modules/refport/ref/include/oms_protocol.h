/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/oms_protocol.h (714 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of utilities/packet_analyzer/oms_pkt_analyzer.ex.c.
 */
/* oms_protocol.h								*/
/* Defines constant values for protocol types.	*/

/****************************************/
/* 	     Copyright (c) 1987-2008      	*/
/*		by OPNET Technologies, Inc.		*/
/*	   (A Delaware Corporation)     	*/
/*	7255 Woodmont Av., Suite 250   	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*	     All Rights Reserved.       	*/
/****************************************/
#ifndef _OMS_PROTOCOL_H_INCL_
#define _OMS_PROTOCOL_H_INCL_

#if defined (__cplusplus)
extern "C" {
#endif

/* Definitions for different network layer protocols.	*/
#define	OMSC_PROTOCOL_TYPE_IP		0x800
#define	OMSC_PROTOCOL_TYPE_IPX		0x900

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif
