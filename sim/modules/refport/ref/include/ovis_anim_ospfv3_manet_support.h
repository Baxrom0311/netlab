/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/ovis_anim_ospfv3_manet_support.h (1670 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ovis_anim_ospfv3_manet, taken in by the bulk import (sim/tools/opnet/bulk_import.py).
 */
/* ovis_anim_ospfv3_manet_support.h: Data type definitions for 3D animation of OSPFv3-MANET protocol. */

/****************************************/
/*      Copyright (c) 2006-2008       	*/
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250      	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/* Prevent multiple includes. */
#ifndef		HEADER_FILE_ovis_anim_ospfv3_manet_support_h
#define		HEADER_FILE_ovis_anim_ospfv3_manet_support_h

#include <opnet.h>

#ifndef	HEADER_FILE_ospf_defs_h
#include <ospf_defs.h>
#endif

#include <oms_pr.h>

#if defined (__cplusplus)
extern "C" {
#endif

typedef enum AnimT_Ospfv3_Manet_Interface_Status
	{
	AnimC_Ospfv3_Manet_Interface_MDR_other = 0,
	AnimC_Ospfv3_Manet_Interface_BMDR = 1,
	AnimC_Ospfv3_Manet_Interface_MDR = 2
	}AnimT_Ospfv3_Manet_Interface_Status;

typedef struct AnimT_Ospfv3_Manet_Interface_State
	{
	OspfT_Area_Id								area_id;
	Objid										node_id;
	AnimT_Ospfv3_Manet_Interface_Status			status;
	PrgT_List									adjacency_objid_list;
	}AnimT_Ospfv3_Manet_Interface_State;

extern Pmohandle					AnimE_Ospfv3_Manet_Interface_State_Pmh;
extern Objid						AnimE_Ospfv3_Manet_Mod_Objid;						

AnimT_Ospfv3_Manet_Interface_State *
anim_ospfv3_manet_interface_state_create (void);

void
anim_ospfv3_manet_interface_state_destroy (AnimT_Ospfv3_Manet_Interface_State * state_ptr);

void 
anim_ospfv3_manet_interface_state_print_proc (const void * ev_state_ptr, PrgT_List *dump_lptr);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif

