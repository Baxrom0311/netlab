/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/ip/ip_rte_slot.ex.c (1732 bytes, 57 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */

/* ip_rte_slot.ex.c */
/* Support routines for slot-based version of ip routing */
/* ip_rte_distrib_cpu.pr.m and ip_rte_slot.pr.m */

/****************************************/
/*      Copyright (c) 1987-2008       */
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/* ---- (SECTION_INC) Include Directives ---- */

#include "ip_rte_slot.h"

/* ---- (SECTION_LP) Local Prototypes ---- */

/* ---- (SECTION_ECP) Externally Callable Procedures ---- */

void
ip_rte_slot_forward (Packet * pkptr, int slotindex,
	IpT_Routing_Slot_Ptc_Mem * memptr)
	{
	/** Forward packet to specified slot, using either a process	**/
	/** interrupt or a direct invocation depending on the fowarding	**/
	/** speed.														**/
	FIN (ip_rte_slot_forward (pkptr, slotindex, memptr));

	if (memptr->forwarding_rate < 0)
		{
		/* No transmission delay between slots	*/
		/* Use a direct invocation.				*/
		op_pro_invoke (memptr->slot_prohandles [slotindex], pkptr);
		}
	else
		{
		/* Take into account how long it takes to transfer	*/
		/* a packet between two physical devices.			*/
		/* Use a process interrupt.							*/
		OpT_Packet_Size	pksize = op_pk_total_size_get (pkptr);
		double	xmit_delay = pksize / memptr->forwarding_rate;
		Ici *	iciptr;

		iciptr = op_ici_create ("ip_rte_slot");
		op_ici_attr_set (iciptr, "packet", pkptr);
		op_ici_install (iciptr);
		op_intrpt_schedule_process (memptr->slot_prohandles [slotindex],
			op_sim_time () + xmit_delay, IPC_ROUTING_SLOT_FORWARD);
		op_ici_install (OPC_NIL);
		}

	FOUT;
	}

