/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5,
 * C:\Program Files\OPNET\14.5.A\sys\include\ovis_base.h on the reference VM, via the local copy at
 * ~/opnet_std/kernel_include/ovis_base.h (10643 bytes). Not our work. Used under the permission
 * recorded in sim/CONTRACT.md. The only change is this header.
 *
 * OVIS base types. Included by every other ovis header.
 */
/* ovis_base.h */
/* Public basic definitions for Ovis API */

/****************************************/
/*  	 Copyright (c) 1986-2007		*/
/*      by OPNET Technologies, Inc.     */
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250       */
/*     Bethesda, MD 20814, U.S.A.       */
/*          All Rights Reserved.        */
/****************************************/

#ifndef HDR_OVIS_BASE_H
#define HDR_OVIS_BASE_H

#ifndef HDR_PRG_COLOR_H
#include "prg_color.h"
#endif

#if defined (OPD_SIM_INTERNAL) || defined (EDPJ_LIB_INTERNAL)
#  define OVIS_EXPORT DLLEXPORT
#else
#  define OVIS_EXPORT DLLIMPORT
#endif /* OVIS_LIB_INTERNAL */

#if !defined (OVIS_HOOK_DEFINE) && !defined (OPD_PARALLEL) && !defined (OPD_64BIT_SPACE)
#  if defined (OPD_DES) && defined (__cplusplus)
#    if defined (OPD_OVIS_VRLINK_API)
// Note: To correctly include the following and compile VR-Link code, one
// should include the following definitions in comp_flags_c++_specific:
// -DOPD_OVIS_VRLINK_API -DDtHLA=1 -DDtRPR=1 -DRTI_USES_STD_FSTREAM -DDT_USE_DLL -DDtDISVERS=5
// For IEEE 1516, also include -DDtHLA_1516=1
#      include <hlaObj.h>
#      include <hObjPub.h>
#    endif /* OPD_OVIS_VRLINK_API */
#    if defined (OPD_OVIS_RTI_API)
// For IEEE 1516, also include -DOPD_OVIS_RTI1516
#      if defined (OPD_OVIS_RTI1516)
#        include "RTI/RTI1516.h"
#        include "RTI/logicalTimeImpl.h"
#      else
#        include <RTI.hh>
#      endif
#    endif /* OPD_OVIS_RTI_API */
#  endif /* OPD_DES && __cplusplus */
#endif /* !OPD_PARALLEL && !OPD_64BIT_SPACE */

#if defined (__cplusplus)
extern "C" {
#endif

#define OvisT_Boolean VosT_Boolean
#define OvisC_True	VOSC_TRUE
#define OvisC_False	VOSC_FALSE

#define OvisT_Id 			VosT_uInt32
#define OVISC_ID_INVALID	VOSC_UINT32_MAX

#define OvisT_Compcode			PrgT_Compcode
#define OvisC_Compcode_Success	PrgC_Compcode_Success
#define OvisC_Compcode_Failure	PrgC_Compcode_Failure

/* Opaque to users */
typedef struct OvisT_Entity 	OvisT_Entity;
typedef struct OvisT_Group		OvisT_Group;
typedef struct OvisT_Decoration OvisT_Decoration;
typedef struct OvisT_Layer 		OvisT_Layer;

/* Meta types */
#define OvisT_3D_Decoration		OvisT_Decoration
#define OvisT_Text		  		OvisT_Decoration
#define OvisT_Shape		  		OvisT_Decoration
#define OvisT_Line		  		OvisT_Shape
#define OvisT_Segmented_Line	OvisT_Line
#define OvisT_Polygon		  	OvisT_Shape
#define OvisT_2D_Polygon	  	OvisT_Polygon
#define OvisT_3D_Polygon	  	OvisT_Polygon /* And OvisT_3D_Decoration */

/* Concrete types */
#define OvisT_2D_Text		  	OvisT_Text
#define OvisT_3D_Text		  	OvisT_Text /* And OvisT_3D_Decoration */
#define OvisT_2D_Line		  	OvisT_Line 
#define OvisT_3D_Line		  	OvisT_Line /* And OvisT_3D_Decoration */
#define OvisT_2D_Segmented_Line	OvisT_Segmented_Line /* And OvisT_2D_Line */
#define OvisT_3D_Segmented_Line	OvisT_Segmented_Line /* And OvisT_3D_Line */
#define OvisT_2D_Circle		  	OvisT_2D_Polygon
#define OvisT_2D_Square		  	OvisT_2D_Polygon
#define OvisT_2D_Triangle	  	OvisT_Polygon
#define OvisT_3D_Sphere		  	OvisT_3D_Polygon
#define OvisT_3D_Cube		  	OvisT_3D_Polygon
#define OvisT_3D_Cylinder	  	OvisT_3D_Polygon
#define OvisT_3D_Triangle	  	OvisT_Polygon
#define OvisT_3D_Area			OvisT_Polygon

/* group of text/graphics attributes attached to an object */
#define OvisT_Info_Group	  	OvisT_Decoration

/* Options for obtaining an entity based on a site reference */
#define OVISC_ENTITY_FROM_SITE_ONLY			(1 << 0)
#define OVISC_ENTITY_FROM_SITE_OR_PARENTS	(1 << 1)

/* Option to apply segment operation to all segments of a segmented line */
#define OVISC_SEGMENTED_LINE_ALL_SEGMENTS	(255)

/* Template for the group of text/graphic attributes */
typedef struct OvisT_Info_Template OvisT_Info_Template;

/* Concrete types */
typedef enum OvisT_Decoration_Type
	{
	OvisC_Decoration_2D_Text = 1,
	OvisC_Decoration_2D_Line = 2,
	OvisC_Decoration_2D_Segmented_Line = 3,
	OvisC_Decoration_2D_Circle = 4,
	OvisC_Decoration_2D_Square = 5,
	OvisC_Decoration_2D_Triangle = 6,
	OvisC_Decoration_3D_Text = 7,
	OvisC_Decoration_3D_Line = 8,
	OvisC_Decoration_3D_Segmented_Line = 9,
	OvisC_Decoration_3D_Sphere = 10,
	OvisC_Decoration_3D_Cube = 11,
	OvisC_Decoration_3D_Cylinder = 12,
	OvisC_Decoration_3D_Triangle = 13,
	OvisC_Decoration_Info_Group = 14,
	OvisC_Decoration_3D_Area = 15,

	OvisC_Decoration_INVALID = -1
	
	} OvisT_Decoration_Type;

/* Client function invoked whenever decoration is about to be destroyed */
typedef void (*OvisT_Decoration_State_Destroy_Proc) (OvisT_Decoration * dec_ptr, void * user_state_ptr);

/* Coordinate / position data types */

/* Flat screen position is in visualizer's display (screen/window) coordinate system and units (pixels) */
typedef struct OvisT_2D_Position
	{
	VosT_Int32	x;
	VosT_Int32	y;
	} OvisT_2D_Position;

/* For 2D triangles, corners are defined as offsets from the "center" position*/
typedef struct OvisT_2D_Corner
	{
	double		x_offset;
	double		y_offset;
	} OvisT_2D_Corner;

/* Position in geocentric coordinates */
typedef struct OvisT_Position_Geocentric
	{
	double		x;
	double		y;
	double		z;
	} OvisT_Position_Geocentric;

typedef struct OvisT_Position_Geodetic
	{
	double		lat;
	double		lon;
	double		alt;
	} OvisT_Position_Geodetic;

/* Position is specified as the end of the segment of specified portion of line or cylinder */
typedef struct OvisT_Position_Attach_Decoration
	{
	OvisT_Decoration	* attach_ptr;
	unsigned char		  ratio;	/* [0 to 100] */
	} OvisT_Position_Attach_Decoration;

typedef enum OvisT_3D_Position_Type
	{
	OvisC_Position_None					= 0,
	OvisC_Position_Geocentric 			= 1,
	OvisC_Position_Geodetic				= 2,
	OvisC_Position_Attach_Decoration	= 3,
	OvisC_Position_Attach_Entity		= 4
	} OvisT_3D_Position_Type;

typedef struct OvisT_3D_Position
	{
	union
		{
		OvisT_Position_Geocentric			geocentric;
		OvisT_Position_Geodetic				geodetic;
		OvisT_Position_Attach_Decoration	decoration;
		OvisT_Entity						*entity_ptr;
		} data;
	OvisT_3D_Position_Type	type;
	} OvisT_3D_Position;

typedef struct OvisT_TaitBryan
	{
	double	psi;	// about reference z
	double	theta;	// about intermediate y
	double	phi;	// about body x
	} OvisT_TaitBryan;

typedef struct OvisT_3D_Body_Offset
	{
	double		forward;
	double		right;
	double		down;
	} OvisT_3D_Body_Offset;

typedef enum OvisT_3D_Line_Draw_Mode
	{		
	// draw through terrain
	OvisC_3D_Line_Draw_Mode_Normal			= 0,
	// project onto terrain instead of crossing
	OvisC_3D_Line_Draw_Mode_Projected		= 1, 
	// stop at first encounter with terrain
	OvisC_3D_Line_Draw_Mode_Line_Of_Sight	= 2
	} OvisT_3D_Line_Draw_Mode;

/* Invoked when the object is destroyed, either programmatically or   */
/* because the associated OPNET object has been eliminated in the GUI */
typedef void (*OvisT_Entity_State_Destroy_Proc)(OvisT_Entity * obj_ptr, void * state_ptr);
#define OvisT_Entity_State_Destroy_Callback	OvisT_Entity_State_Destroy_Proc

typedef enum OvisT_Aggregation_Mode
	{
	OvisC_Aggregation_Aggregate = 0,
	OvisC_Aggregation_Entity	= 1
	} OvisT_Aggregation_Mode;

typedef struct
	{
	VosT_Int32 kind, domain, country, category, sub_category, specific, extra;
	} OvisT_DIS_Type;

typedef enum OvisT_DIS_Force
	{
	OvisC_DIS_Force_Other    = 0,
	OvisC_DIS_Force_Friendly = 1,
	OvisC_DIS_Force_Opposing = 2,
	OvisC_DIS_Force_Neutral  = 3
	} OvisT_DIS_Force;

typedef enum OvisT_DIS_Dead_Reckoning
	{
	OvisC_DIS_DR_Other  = 0,
	OvisC_DIS_DR_Static = 1,
	OvisC_DIS_DR_FPW    = 2,
	OvisC_DIS_DR_RPW    = 3,
	OvisC_DIS_DR_RVW    = 4,
	OvisC_DIS_DR_FVW    = 5,
	OvisC_DIS_DR_FPB    = 6,
	OvisC_DIS_DR_RPB    = 7,
	OvisC_DIS_DR_RVB    = 8,
	OvisC_DIS_DR_FVB    = 9,
	OvisC_DIS_DR_Ignored = 10 /* For aggregates */
	} OvisT_DIS_Dead_Reckoning;

/* Set of properties available for non-aggregate entities */
typedef enum OvisT_Entity_Property
	{
	OvisC_Entity_Property_Damage_State 		=  0,
	OvisC_Entity_Property_Trail_State 		=  1,
	OvisC_Entity_Property_Hatch_State 		=  2,
	OvisC_Entity_Property_Lights_State 		=  3,
	OvisC_Entity_Property_Smoke_Plume 		=  4,
	OvisC_Entity_Property_Engine_Smoke 		=  5,
	OvisC_Entity_Property_Flames_Present 	=  6,
	OvisC_Entity_Property_Camouflage_Type	=  7,
	OvisC_Entity_Property_Primary_Weapon	=  8,
	OvisC_Entity_Property_Secondary_Weapon	=  9,
	OvisC_Entity_Property_Antenna_Raised	= 10
	} OvisT_Entity_Property;

/* This should be 1 above highest value in enum */
#define OVISC_ENTITY_PROPERTY_COUNT	11

/* Property values */
#define OVISC_ENTITY_PROPERTY_DAMAGE_NONE			"None"
#define OVISC_ENTITY_PROPERTY_DAMAGE_SLIGHT			"Slight"
#define OVISC_ENTITY_PROPERTY_DAMAGE_MODERATE		"Moderate"
#define OVISC_ENTITY_PROPERTY_DAMAGE_DESTROYED		"Destroyed"

#define OVISC_ENTITY_PROPERTY_TRAIL_NONE			"None"
#define OVISC_ENTITY_PROPERTY_TRAIL_SMALL			"Small"
#define OVISC_ENTITY_PROPERTY_TRAIL_MEDIUM			"Medium"
#define OVISC_ENTITY_PROPERTY_TRAIL_LARGE			"Large"

#define OVISC_ENTITY_PROPERTY_HATCH_NONE			"None"
#define OVISC_ENTITY_PROPERTY_HATCH_CLOSED			"Closed"
#define OVISC_ENTITY_PROPERTY_HATCH_POPPED			"Popped"
#define OVISC_ENTITY_PROPERTY_HATCH_POPPED_PERSON	"Popped and Person"
#define OVISC_ENTITY_PROPERTY_HATCH_OPEN			"Open"
#define OVISC_ENTITY_PROPERTY_HATCH_OPEN_PERSON		"Open and Person"

#define OVISC_ENTITY_PROPERTY_LIGHTS_NONE			"None"
#define OVISC_ENTITY_PROPERTY_LIGHTS_RUNNING		"Running"
#define OVISC_ENTITY_PROPERTY_LIGHTS_NAVIGATION		"Navigation"
#define OVISC_ENTITY_PROPERTY_LIGHTS_FORMATION		"Formation"

#define OVISC_ENTITY_PROPERTY_CAMOUFLAGE_FOREST		"Forest"
#define OVISC_ENTITY_PROPERTY_CAMOUFLAGE_DESERT		"Desert"
#define OVISC_ENTITY_PROPERTY_CAMOUFLAGE_WINTER		"Winter"

#define OVISC_ENTITY_PROPERTY_WEAPON_STATE_NONE		"None"
#define OVISC_ENTITY_PROPERTY_WEAPON_STATE_STOWED	"Stowed"
#define OVISC_ENTITY_PROPERTY_WEAPON_STATE_DEPLOYED	"Deployed"
#define OVISC_ENTITY_PROPERTY_WEAPON_STATE_IN_FIRE	"In Fire"

/* For smoke plume, engine smoke, flames, or antenna raised  */
#define OVISC_ENTITY_PROPERTY_ON					"On"
#define OVISC_ENTITY_PROPERTY_OFF					"Off"

#if defined (OPD_DES)
#  include "opnet.h"
#else 
#  include "ets_api.h"
#endif

OVIS_EXPORT OvisT_Boolean  
Ovis_Network_Visualization_Is_Enabled (EtsT_Model_Handle network_model);

OVIS_EXPORT void
Ovis_DIS_Type_To_String (OvisT_DIS_Type dis_type, char * buffer, size_t buffer_size);

OVIS_EXPORT const char *
Ovis_DIS_Force_To_String (OvisT_DIS_Force force);

OVIS_EXPORT const char *
Ovis_Dead_Reckoning_To_String (OvisT_DIS_Dead_Reckoning dr);

OVIS_EXPORT const char *
Ovis_Aggregation_Mode_To_String (OvisT_Aggregation_Mode agg);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif /* HDR_OVIS_BASE_H */
