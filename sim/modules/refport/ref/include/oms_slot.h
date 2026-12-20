/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/oms_slot.h (2593 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/* oms_slot.h */
/* Definitions file for slot-based devices	*/

/****************************************/
/* 	     Copyright (c) 1987-2008    	*/
/*		by OPNET Technologies, Inc.		*/
/*		(A Delaware Corporation)		*/
/*	7255 Woodmont Av., Suite 250  		*/
/*     Bethesda, MD 20814, U.S.A.       */
/*			All Rights Reserved.		*/
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef	_OMS_SLOT_H_INCLUDED_
#define _OMS_SLOT_H_INCLUDED_

/* Symbolic constant for export	*/
#ifndef OMSC_EXPORT
#define OMSC_EXPORT
#endif

#include "oms_devices.h"
#include "oms_buffer_bgutil.h"

#if defined (__cplusplus)
extern "C" {
#endif

/* Data structure describing a slot.		*/
typedef struct
	{
	/* Index in list of slots.				*/
	int							index;	

	/* Elements filled in from attribute	*/
	/* settings. These denote the CPU speed,*/
	/* the CPU speed unit (packet/s or 		*/
	/* bit/s), and the memory for a slot	*/
	double						forwarding_rate;
	Boolean						packets_per_second; /* bit/s otherwise */

	/* Variable to track whether slot's CPU	*/
	/* is busy.								*/
	OmsT_Dv_Proc_Status			proc_status;

	/* Global buffer pool based on memory specifications	*/
	/* There will be zero or two subpools, depending on		*/
	/* whether memory is common for everything, or if there	*/
	/* are separate memories for incoming and outgoing pkts	*/
	OmsT_Buffer_Bgutil_Pool_Handle		memory_pool;

	/* Buffers for incoming and outgoing packets	*/
	OmsT_Buffer_Bgutil_Handle			incoming_buffer;
	OmsT_Buffer_Bgutil_Handle			outgoing_buffer;

	/* State for background utilization.	*/
	struct OmsT_Bgutil_Routed_State*	bgutil_routed_state_ptr;

	/* Number of slot's interfaces that are connected	*/
	/* to some link.									*/
	int							num_connected_interfaces;
	} OmsT_Dv_Slot_Info;

/* Constant declarations.					*/
#define 	OMSC_DV_UNSPECIFIED_SLOT	-3
#define		OMSC_DV_LOOPBACK_SLOT		-4
#define		OMSC_DV_IFACE_SLOT_MAP_OK	-1

/* Externally callable procedures.			*/
OMSC_EXPORT void	oms_dv_slot_table_build (List* slot_table_lptr, Objid slot_info_objid, Boolean use_bgutil);
OMSC_EXPORT void	oms_dv_slot_table_print (List* slot_table_lptr);
OMSC_EXPORT int* 	oms_dv_iface_slot_map_create (Objid slot_info_objid, int num_interfaces);
OMSC_EXPORT void	oms_dv_iface_slot_map_verify (int* slot_iface_map_lptr, int num_interfaces);
OMSC_EXPORT void	oms_dv_iface_slot_map_print  (int* slot_iface_map_lptr, int num_interfaces);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif /* _OMS_SLOT_H_INCLUDED_ */
