/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/rrp.h (1123 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of rrp/hsrp.pr.c, rrp/hsrp_group.pr.c and rrp/rrp_mgr.pr.c.
 */
/* rrp.h								*/
/* Definitions of data structures for 	*/
/* Reservation Setup Protocol model.	*/


/****************************************/
/*  	Copyright (c) 1987-2008       */
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef	_RRP_H_INCLUDED_
#define _RRP_H_INCLUDED_

/* Include directives.			*/
#include <opnet.h>
#include <ip_dgram_sup.h>
#include <ip_addr_v4.h>

#if defined (__cplusplus)
extern "C" {
#endif


#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* RrpT_Intrpt_Type: Interrupt type. Enumerates the possible interrupts 	*/
/* handled by Rrp process.													*/
typedef enum RrpT_Intrpt_Type
	{
	/* Notification from IP					*/
	RrpC_Intrpt_Invalid					= 0,
	RrpC_Ip_Notif 						= 1,
	RrpC_Intrpt_Enable_HSRP_Eff_Mode	= 2
	} RrpT_Intrpt_Type;

/* End if for protection against multiple includes. */
#endif /* _RRP_H_INCLUDED_ */
