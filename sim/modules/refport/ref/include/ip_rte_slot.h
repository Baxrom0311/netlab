/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/ip_rte_slot.h (1295 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/* ip_rte_slot.h */
/* Internal definitions file for IP routing in slot-based scheme 	*/
/* This is used by ip_rte_v4.pr.m, ip_rte_distrib_cpu.pr.m 			*/
/* and ip_rte_slot.pr.m 											*/

/****************************************/
/* 	     Copyright (c) 1987-2008    	*/
/*		by OPNET Technologies, Inc.		*/
/*		(A Delaware Corporation)		*/
/*	7255 Woodmont Av., Suite 250  		*/
/*     Bethesda, MD 20814, U.S.A.       */
/*			All Rights Reserved.		*/
/****************************************/

#ifndef HDR_IP_RTE_SLOT_H
#define HDR_IP_RTE_SLOT_H

#include "opnet.h"

#if defined (__cplusplus)
extern "C" {
#endif

/* process interrupt code used when forwarding packets between slots */
#define IPC_ROUTING_SLOT_FORWARD	89

/* Parent-to-child memory between routing cpu and slot */
typedef struct
	{
	int			num_slots;
	Prohandle *	slot_prohandles;
	Prohandle	cpu_prohandle;
	double		forwarding_rate;	/* in bps */
	} IpT_Routing_Slot_Ptc_Mem;

/* Argument memory for invocation of routing cpu by ip_rte_v4 */
typedef struct
	{
	List *		slot_lptr;
	int *		iface_map_array;
	} IpT_Routing_Cpu_Arg_Mem;

void
ip_rte_slot_forward (Packet * pkptr, int slotindex, IpT_Routing_Slot_Ptc_Mem * memptr);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif /* HDR_IP_RTE_SLOT_H */

