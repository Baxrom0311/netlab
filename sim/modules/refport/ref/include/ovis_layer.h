/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5,
 * C:\Program Files\OPNET\14.5.A\sys\include\ovis_layer.h on the reference VM, via the local copy at
 * ~/opnet_std/kernel_include/ovis_layer.h (2626 bytes). Not our work. Used under the permission
 * recorded in sim/CONTRACT.md. The only change is this header.
 *
 * OVIS layers. Included by ovis.h:18.
 */
/* ovis_layer.h */
/* Public common definitions for Ovis Layer API */

/****************************************/
/*  	 Copyright (c) 1986-2007		*/
/*      by OPNET Technologies, Inc.     */
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250       */
/*     Bethesda, MD 20814, U.S.A.       */
/*          All Rights Reserved.        */
/****************************************/

#ifndef HDR_OVIS_LAYER_H
#define HDR_OVIS_LAYER_H

#ifndef HDR_OVIS_BASE_H
#include "ovis_base.h"
#endif

EXTERN_C_BEGIN 

typedef void (*OvisT_Layer_State_Destroy_Proc)(OvisT_Layer * layer_ptr, void * user_state_ptr);

/* Layer APIs */
OVIS_EXPORT OvisT_Layer *
Ovis_Layer_Create (const char * layer_name, const char * comment, OvisT_Layer * parent_layer,
	OvisT_Boolean show_initially, OvisT_Layer_State_Destroy_Proc destroy_callback,
	void * user_state);

/* Destroying a layer destroys all graphical decorations & layers that belong to a layer */
OVIS_EXPORT void
Ovis_Layer_Destroy (OvisT_Layer * layer_ptr);

OVIS_EXPORT OvisT_Layer_State_Destroy_Proc 
Ovis_Layer_Destroy_Proc_Set (OvisT_Layer * layer_ptr,
	OvisT_Layer_State_Destroy_Proc destroy_proc);

OVIS_EXPORT void *
Ovis_Layer_State_Set (OvisT_Layer * layer_ptr, void * user_state_ptr);

OVIS_EXPORT void *
Ovis_Layer_State_Get (OvisT_Layer * layer_ptr);

OVIS_EXPORT void
Ovis_Layer_Show (OvisT_Layer * layer_ptr);

OVIS_EXPORT void
Ovis_Layer_Hide (OvisT_Layer * layer_ptr);

/* The overall general layer */
OVIS_EXPORT OvisT_Layer *
Ovis_Root_Layer_Get (void);

OVIS_EXPORT OvisT_Id
Ovis_Layer_Id_Get (OvisT_Layer * layer_ptr);

/* Accessing layer hierarchy */
OVIS_EXPORT OvisT_Layer *
Ovis_Layer_Parent_Get (OvisT_Layer * layer_ptr);

OVIS_EXPORT OvisT_Compcode
Ovis_Layer_Parent_Set (OvisT_Layer * layer_ptr, OvisT_Layer * parent_ptr);

OVIS_EXPORT unsigned int
Ovis_Layer_Child_Layer_Count (OvisT_Layer * layer_ptr);

OVIS_EXPORT OvisT_Layer *
Ovis_Layer_Child_Layer_Nth (OvisT_Layer * layer_ptr, unsigned int child_index);

/* Add/Remove decoration to/from a layer */
OVIS_EXPORT OvisT_Compcode
Ovis_Layer_Decoration_Add (OvisT_Layer * layer_ptr, OvisT_Decoration * dec_ptr);

/* Decoration that is not owned by any layers will be destroyed */
OVIS_EXPORT OvisT_Compcode
Ovis_Layer_Decoration_Remove (OvisT_Layer * layer_ptr, OvisT_Decoration * dec_ptr);

/* Iterating through decorations of a layer */
OVIS_EXPORT unsigned int
Ovis_Layer_Child_Decoration_Count (OvisT_Layer * layer_ptr);

OVIS_EXPORT OvisT_Decoration *
Ovis_Layer_Child_Decoration_Nth (OvisT_Layer * layer_ptr, unsigned int index);

EXTERN_C_END 

#endif /* HDR_OVIS_LAYER_H */

