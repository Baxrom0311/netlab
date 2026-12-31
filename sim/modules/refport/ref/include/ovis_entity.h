/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5,
 * C:\Program Files\OPNET\14.5.A\sys\include\ovis_entity.h on the reference VM, via the local copy at
 * ~/opnet_std/kernel_include/ovis_entity.h (11219 bytes). Not our work. Used under the permission
 * recorded in sim/CONTRACT.md. The only change is this header.
 *
 * OVIS entities. Included by ovis_mapping.h:16 and ovis_transmission_anim.h:20.
 */
/* ovis_entity.h */
/* Public common definitions for Ovis Entity API */

/****************************************/
/*  	 Copyright (c) 1986-2007		*/
/*      by OPNET Technologies, Inc.     */
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250       */
/*     Bethesda, MD 20814, U.S.A.       */
/*          All Rights Reserved.        */
/****************************************/

#ifndef HDR_OVIS_ENTITY_H
#define HDR_OVIS_ENTITY_H

#include "ovis_base.h"

#ifndef HDR_ETS_API_H
#include "ets_api.h"
#endif

#if defined (__cplusplus)
extern "C" {
#endif

#if defined (OPD_GUI) || defined (OPD_DES) || defined (OPD_CORE_INTERNAL)
OVIS_EXPORT OvisT_Entity * 
Ovis_Entity_Create (const char * hname, 
	OvisT_Entity_State_Destroy_Proc destroy_proc, void * state_ptr);

OVIS_EXPORT OvisT_Entity * 
Ovis_Entity_From_Hname_Get (const char * hname);
#endif
	
/* *buf_len_ptr set to needed size if buffer too short (returns failure) */
OVIS_EXPORT OvisT_Compcode 
Ovis_Entity_Hname_Get (OvisT_Entity * ent_ptr,
	size_t * buf_len_ptr, char * hname_buffer);

#if defined (OPD_DES) || defined (OPD_SIM_INTERNAL)

OVIS_EXPORT OvisT_Entity * 
Ovis_Entity_From_Objid_Create (Objid des_objid, 
	OvisT_Entity_State_Destroy_Proc destroy_proc, void * state_ptr);

OVIS_EXPORT OvisT_Entity * 
Ovis_Entity_From_Objid_Get (Objid des_objid, int options);

OVIS_EXPORT Objid 
Ovis_Entity_Objid_Get (OvisT_Entity * ent_ptr);

#define Ovis_Entity_From_Objhandle_Create	Ovis_Entity_From_Objid_Create
#define Ovis_Entity_From_Objhandle_Get		Ovis_Entity_From_Objid_Get
#define Ovis_Entity_Objhandle_Get			Ovis_Entity_Objid_Get

#endif /* OPD_DES || OPD_SIM_INTERNAL */

#if defined (OPD_GUI) || (defined (OPD_CORE_INTERNAL) && !defined (OPD_SIM_INTERNAL) && !defined (OPD_DES))

OVIS_EXPORT OvisT_Entity * 
Ovis_Entity_From_Objhandle_Create (EtsT_Obj_Handle ets_obj_handle,
	OvisT_Entity_State_Destroy_Proc destroy_proc, void * state_ptr);

OVIS_EXPORT OvisT_Entity * 
Ovis_Entity_From_Objhandle_Get (EtsT_Obj_Handle ets_handle, int options);

OVIS_EXPORT EtsT_Obj_Handle 
Ovis_Entity_Objhandle_Get (OvisT_Entity * ent_ptr);

#endif /* OPD_GUI */

/* dead_reckoning argument ignored for aggregation representation */
/* Implies enabling the animation */
#if defined (OPD_GUI) || defined (OPD_DES) || defined (OPD_CORE_INTERNAL)
OVIS_EXPORT OvisT_Compcode
Ovis_Entity_Animation_Set (OvisT_Entity * ent_ptr, 
	const char * name, OvisT_Aggregation_Mode aggregation_mode,
	OvisT_DIS_Type type, OvisT_DIS_Force force, 
	OvisT_DIS_Dead_Reckoning dead_reckoning);
#endif

OVIS_EXPORT OvisT_Compcode 
Ovis_Entity_Animation_Get (OvisT_Entity * ent_ptr, 
	size_t * buf_size_ptr, char * name_buffer, 
	OvisT_Boolean * animated_ptr,
	OvisT_Aggregation_Mode * agg_ptr,
	OvisT_DIS_Type * type_ptr, OvisT_DIS_Force * force_ptr, 
	OvisT_DIS_Dead_Reckoning * dead_reckoning_ptr);

OVIS_EXPORT OvisT_Compcode
Ovis_Entity_Animation_Enable (OvisT_Entity * ent_ptr);

OVIS_EXPORT OvisT_Compcode
Ovis_Entity_Animation_Disable (OvisT_Entity * ent_ptr);

OVIS_EXPORT OvisT_Compcode
Ovis_Entity_Aggregate_Dimension_Get (OvisT_Entity * obj_ptr, double * x_ptr, 
	double * y_ptr, double * z_ptr);

OVIS_EXPORT OvisT_Compcode
Ovis_Entity_Aggregate_Dimension_Set (OvisT_Entity * obj_ptr, double x, 
	double y, double z);

#if defined (OPD_GUI) || defined (OPD_DES) || defined (OPD_CORE_INTERNAL)
OVIS_EXPORT OvisT_Compcode
Ovis_Entity_Name_Set (OvisT_Entity * ent_ptr, const char * name);

OVIS_EXPORT OvisT_Compcode
Ovis_Entity_Aggregation_Mode_Set (OvisT_Entity * ent_ptr, OvisT_Aggregation_Mode agg_mode);

OVIS_EXPORT OvisT_Compcode
Ovis_Entity_DIS_Type_Set (OvisT_Entity * ent_ptr, OvisT_DIS_Type type);
#endif

OVIS_EXPORT OvisT_Compcode 
Ovis_Entity_DIS_Force_Set (OvisT_Entity * ent_ptr, OvisT_DIS_Force force);

OVIS_EXPORT OvisT_Compcode 
Ovis_Entity_DIS_Dead_Reckoning_Set (OvisT_Entity * ent_ptr, OvisT_DIS_Dead_Reckoning dr);

#if defined (OPD_DES) && defined (__cplusplus) 
/* The following is only available is an appropriate RTI development		*/
/* environment is available.  OPNET does NOT provide such an environment.	*/
#  if defined (OPD_OVIS_RTI_API)
OVIS_EXPORT OvisT_Compcode
Ovis_Entity_Rti_Object_Get (OvisT_Entity * ent_ptr, RTI::ObjectHandle * handle_ptr);

OVIS_EXPORT OvisT_Entity *
Ovis_Entity_From_Rti_Create (RTI::ObjectHandle obj_handle, SimT_Objid objid,
    OvisT_Entity_State_Destroy_Proc destroy_proc, void * state_ptr);
#  endif /* RTI development environment required */

/* The following is only available is an appropriate VR-Link development	*/
/* environment is available.  OPNET does NOT provide such an environment.	*/
#  if defined (OPD_OVIS_VRLINK_API)
/* For discovered objects */
OVIS_EXPORT DtHlaObject * 
Ovis_Entity_Vrlink_Object_Get (OvisT_Entity * ent_ptr);

/* For OPNET-created objects */
/* Convert to DtEntityPublisher or DtAggregatePublisher based on what	*/
/* the OPNET object maps to (Representation_Get).						*/
OVIS_EXPORT DtObjectPublisher * 
Ovis_Entity_Vrlink_Publisher_Get (OvisT_Entity * objptr);

OVIS_EXPORT OvisT_Entity *
Ovis_Entity_From_Vrlink_Create ();
#  endif /* VR-Link development environment required */

#endif /* OPD_DES && __cplusplus */

OVIS_EXPORT OvisT_Compcode 
Ovis_Entity_Destroy (OvisT_Entity * ent_ptr);

OVIS_EXPORT OvisT_Entity_State_Destroy_Proc
Ovis_Entity_Destroy_Proc_Set (OvisT_Entity * ent_ptr, OvisT_Entity_State_Destroy_Proc destroy_proc);

OVIS_EXPORT OvisT_Compcode 
Ovis_Entity_Attr_Get_Int32 (OvisT_Entity * ent_ptr,
	const char * attr_name, int * value_ptr);
OVIS_EXPORT OvisT_Compcode 
Ovis_Entity_Attr_Get_Dbl (OvisT_Entity * ent_ptr,
	const char * attr_name, double * value_ptr);
/* If fails due to size too small, fill *buf_size_ptr with necessary size */
OVIS_EXPORT OvisT_Compcode 
Ovis_Entity_Attr_Get_Str (OvisT_Entity * ent_ptr,
	const char * attr_name, unsigned int * buf_size_ptr, char * buffer);

OVIS_EXPORT OvisT_Compcode 
Ovis_Entity_State_Set (OvisT_Entity * ent_ptr, void * state_ptr);

OVIS_EXPORT void * 
Ovis_Entity_State_Get (OvisT_Entity * ent_ptr);

OVIS_EXPORT OvisT_Compcode
Ovis_Entity_Property_Set (OvisT_Entity * ent_ptr, OvisT_Entity_Property property, const char * prop_value);

OVIS_EXPORT const char *
Ovis_Entity_Property_Get (OvisT_Entity * ent_ptr, OvisT_Entity_Property property);

OVIS_EXPORT OvisT_Id
Ovis_Entity_Id_Get (OvisT_Entity * eptr);

OVIS_EXPORT OvisT_Compcode
Ovis_Entity_Position_Get (OvisT_Entity * ent_ptr, 
	OvisT_3D_Position * geocentric_pos_ptr, OvisT_3D_Position * geodetic_pos_ptr);

OVIS_EXPORT unsigned int
Ovis_Entity_Attached_Decoration_Count (OvisT_Entity * ent_ptr);

OVIS_EXPORT OvisT_Decoration *
Ovis_Entity_Attached_Decoration_Nth (OvisT_Entity * ent_ptr, unsigned int index);

OVIS_EXPORT OvisT_Entity *
Ovis_Entity_Parent_Get (OvisT_Entity * ent_ptr);

OVIS_EXPORT OvisT_Compcode
Ovis_Entity_Parent_Set (OvisT_Entity * ent_ptr, OvisT_Entity * parent);

OVIS_EXPORT unsigned int
Ovis_Entity_Child_Entity_Count (OvisT_Entity * ent_ptr);

OVIS_EXPORT OvisT_Entity *
Ovis_Entity_Child_Entity_Nth (OvisT_Entity * ent_ptr, unsigned int index);

OVIS_EXPORT unsigned int
Ovis_Entity_Parent_Group_Count (OvisT_Entity * ent_ptr);

OVIS_EXPORT OvisT_Group *
Ovis_Entity_Parent_Group_Nth (OvisT_Entity * ent_ptr, unsigned int parent_index);

#if defined (OPD_DES) || defined (OPD_SIM_INTERNAL)
OVIS_EXPORT OvisT_Layer *
Ovis_Site_Layer_Get (Objid des_objid);
#elif defined (OPD_GUI) || (defined (OPD_CORE_INTERNAL) && !defined (OPD_SIM_INTRERNAL) && !defined (OPD_DES))
OVIS_EXPORT OvisT_Layer *
Ovis_Site_Layer_Get (EtsT_Obj_Handle ets_obj_handle);
#endif

OVIS_EXPORT void
Ovis_Updates_Flush (void);

/* Controlling view mode in 3D Network Visualizer */
OVIS_EXPORT OvisT_Compcode
Ovis_Viewmode_Absolute_Set (OvisT_3D_Position pos, 
	OvisT_TaitBryan orientation);

OVIS_EXPORT OvisT_Compcode
Ovis_Viewmode_Compass_Set (OvisT_Entity * entity, 
	double radius, double azimuth, double elevation);

OVIS_EXPORT OvisT_Compcode
Ovis_Viewmode_Group_Set (unsigned int num, OvisT_Entity ** entity_array,
	double radius, double azimuth, double elevation, 
	OvisT_Boolean wide);

OVIS_EXPORT OvisT_Compcode
Ovis_Viewmode_Mimic_Set (OvisT_Entity * entity, 
	OvisT_3D_Body_Offset offset);

OVIS_EXPORT OvisT_Compcode
Ovis_Viewmode_Mimic_Track_Set (OvisT_Entity * attach, OvisT_Entity * track,
	OvisT_3D_Body_Offset offset);

OVIS_EXPORT OvisT_Compcode
Ovis_Viewmode_Orbit_Set (OvisT_Entity * entity, 
	double radius, double azimuth, double elevation, double azimuth_rate);

OVIS_EXPORT OvisT_Compcode
Ovis_Viewmode_Pivot_Set (OvisT_3D_Position pos, 
	double radius, double azimuth,  double elevation);

OVIS_EXPORT OvisT_Compcode
Ovis_Viewmode_Tether_Set (OvisT_Entity * entity, 
	OvisT_3D_Body_Offset offset, OvisT_TaitBryan orientation);

OVIS_EXPORT OvisT_Compcode
Ovis_Viewmode_Tether_Track_Set (OvisT_Entity * attach, OvisT_Entity * track,
	OvisT_3D_Body_Offset offset);

OVIS_EXPORT OvisT_Compcode
Ovis_Viewmode_Track_Set (OvisT_3D_Position attach, OvisT_Entity * track);

/* Old names */
#define Ovis_Entity_Aggregation_Dimension_Get	Ovis_Entity_Aggregate_Dimension_Get
#define Ovis_Entity_Aggregation_Dimension_Set	Ovis_Entity_Aggregate_Dimension_Set

/*** Grouping of entities ***/

typedef void (*OvisT_Group_State_Destroy_Proc)(OvisT_Group * group_ptr, void * user_state_ptr);

/* Group APIs */
OVIS_EXPORT OvisT_Group *
Ovis_Group_Create (const char * group_name, const char * comment, 
	OvisT_Group * parent_group, OvisT_Boolean show_initially, 
	OvisT_Group_State_Destroy_Proc destroy_callback, void * user_state);

/* Destroying a group destroys all subgroups */
OVIS_EXPORT void
Ovis_Group_Destroy (OvisT_Group * group_ptr);

OVIS_EXPORT OvisT_Group_State_Destroy_Proc 
Ovis_Group_Destroy_Proc_Set (OvisT_Group * group_ptr,
	OvisT_Group_State_Destroy_Proc destroy_proc);

OVIS_EXPORT void *
Ovis_Group_State_Set (OvisT_Group * group_ptr, void * user_state_ptr);

OVIS_EXPORT void *
Ovis_Group_State_Get (OvisT_Group * group_ptr);

OVIS_EXPORT void
Ovis_Group_Show (OvisT_Group * group_ptr);

OVIS_EXPORT void
Ovis_Group_Hide (OvisT_Group * group_ptr);

/* The overall general group */
OVIS_EXPORT OvisT_Group *
Ovis_Root_Group_Get (void);

OVIS_EXPORT OvisT_Id
Ovis_Group_Id_Get (OvisT_Group * group_ptr);

/* Accessing group hierarchy */
OVIS_EXPORT OvisT_Group *
Ovis_Group_Parent_Get (OvisT_Group * group_ptr);

OVIS_EXPORT OvisT_Compcode
Ovis_Group_Parent_Set (OvisT_Group * group_ptr, OvisT_Group * parent_ptr);

OVIS_EXPORT unsigned int
Ovis_Group_Child_Group_Count (OvisT_Group * group_ptr);

OVIS_EXPORT OvisT_Group *
Ovis_Group_Child_Group_Nth (OvisT_Group * group_ptr, unsigned int child_index);

/* Add/Remove entity to/from a group */
OVIS_EXPORT OvisT_Compcode
Ovis_Group_Entity_Add (OvisT_Group * group_ptr, OvisT_Entity * dec_ptr);

OVIS_EXPORT OvisT_Compcode
Ovis_Group_Entity_Remove (OvisT_Group * group_ptr, OvisT_Entity * dec_ptr);

/* Iterating through entities of a group */
OVIS_EXPORT unsigned int
Ovis_Group_Child_Entity_Count (OvisT_Group * group_ptr);

OVIS_EXPORT OvisT_Entity *
Ovis_Group_Child_Entity_Nth (OvisT_Group * group_ptr, unsigned int index);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif /* HDR_OVIS_ENTITY_H */
