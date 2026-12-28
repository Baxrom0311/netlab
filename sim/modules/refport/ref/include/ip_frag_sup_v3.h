/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/ip_frag_sup_v3.h (1189 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/* ip_frag_sup_v3.h */
/* Definitions for Fragmentation and Reassembly	*/
/* support procedures for the IP example model	*/

/****************************************/
/*  	Copyright (c) 1987-2008			*/
/*		by OPNET Technologies, Inc.		*/
/*		(A Delaware Corporation)		*/
/*	7255 Woodmont Av., Suite 250  		*/
/*     Bethesda, MD 20814, U.S.A.       */
/*			All Rights Reserved.		*/
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef	_IP_FRAG_SUP_V3_H_INCLUDED_
#define _IP_FRAG_SUP_V3_H_INCLUDED_

#include <opnet.h>

#if defined (__cplusplus)
extern "C" {
#endif

/* Defines macro for IP retransmission timeout.	*/
/* The IP reassembly record will be removed		*/
/* if the packet is not completed before 		*/
/* the timeout. The default value can be		*/
/* obtained in RFC 1122 section 3-3-2.			*/
#define IPC_REASSEMBLY_TIMEOUT	120	

/* Procedure Declarations */
Packet*				ip_frag_sup_insert (Sbhandle rsm_buf_ptr, Packet* pkptr);
void				ip_frag_sup_print (Sbhandle  rsm_buf_ptr);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif /* _IP_FRAG_SUP_V3_H_INCLUDED_ */
