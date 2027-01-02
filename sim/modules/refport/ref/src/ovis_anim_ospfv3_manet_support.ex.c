/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/3dnv_examples/ovis_anim_ospfv3_manet_support.ex.c (2996 bytes, 98 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 * Taken in by the bulk import (sim/tools/opnet/bulk_import.py) for ovis_anim_ospfv3_manet.
 */
/* ovis_anim_ospfv3_manet_support.ex.c: Contains support functions for the 3D animation of OSPFv3-MANET protocol. */

/****************************************/
/*      Copyright (c) 2006-2008       	*/
/*     by OPNET Technologies, Inc.      */
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250      	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/


/***** Includes *****/
#include <opnet.h>
#include <ovis_anim_ospfv3_manet_support.h>

/***** External Globals *****/
/* Initialized to appropriate values in init state of ovis_anim_ospfv3_manet.pr.m */
Pmohandle					AnimE_Ospfv3_Manet_Interface_State_Pmh = OPC_PMO_INVALID;
Objid						AnimE_Ospfv3_Manet_Mod_Objid = OPC_OBJID_INVALID;						

/***** Procedures *****/
AnimT_Ospfv3_Manet_Interface_State *
anim_ospfv3_manet_interface_state_create (void)
	{
	AnimT_Ospfv3_Manet_Interface_State			* ret_state_ptr;

	FIN (anim_ospfv3_manet_interface_state_create);
	
	ret_state_ptr = (AnimT_Ospfv3_Manet_Interface_State *)
		prg_pmo_alloc (AnimE_Ospfv3_Manet_Interface_State_Pmh);

	prg_list_init (&ret_state_ptr->adjacency_objid_list);

	FRET (ret_state_ptr);
	}

void
anim_ospfv3_manet_interface_state_destroy (AnimT_Ospfv3_Manet_Interface_State * state_ptr)
	{
	FIN (anim_ospfv3_manet_interface_state_destroy);

	if (state_ptr)
		{
		prg_list_clear (&state_ptr->adjacency_objid_list, PRGC_NIL);
		prg_mem_free (state_ptr);
		}
	
	FOUT;
	}

static const char *
anim_ospfv3_manet_interface_status_stringify (AnimT_Ospfv3_Manet_Interface_Status	status)
	{
	FIN (anim_ospfv3_manet_interface_status_stringify );
	
	switch (status)
		{
		case AnimC_Ospfv3_Manet_Interface_MDR_other:
			FRET ("MDR-other interface");
		case AnimC_Ospfv3_Manet_Interface_BMDR:
			FRET ("BMDR interface");
		case AnimC_Ospfv3_Manet_Interface_MDR:
			FRET ("MDR interface");
		default:
			FRET ("Invalid interface");
		}
	
	/* NOTREACHED */	
	FRET ("Invalid interface");
	}

void 
anim_ospfv3_manet_interface_state_print_proc (const void * ev_state_ptr, PrgT_List *dump_lptr)
	{
	AnimT_Ospfv3_Manet_Interface_State		* state_ptr = (AnimT_Ospfv3_Manet_Interface_State *) ev_state_ptr;
	PrgT_List_Cell							* cell_ptr;
	char									line [1024];
	int										i = 0;
	
	FIN (anim_ospfv3_manet_interface_state_print_proc);

	sprintf (line, "Area ID: %d\tNode ID: %d\tStatus: %-20s\tNum Adjacencies: %d", 
		state_ptr->area_id, state_ptr->node_id, 
		anim_ospfv3_manet_interface_status_stringify (state_ptr->status), 
		prg_list_size (&state_ptr->adjacency_objid_list));
	prg_list_insert (dump_lptr, prg_string_copy (line), PRGC_LISTPOS_TAIL);
	
	for (cell_ptr = prg_list_head_cell_get (&state_ptr->adjacency_objid_list);
		 cell_ptr;
		 cell_ptr = prg_list_cell_next_get (cell_ptr))
		{
		sprintf (line, "Adjacency %d: %d", ++i, (Objid) prg_list_cell_data_get (cell_ptr)); 
		prg_list_insert (dump_lptr, prg_string_copy (line), PRGC_LISTPOS_TAIL);
		}
	
	FOUT;
	}
