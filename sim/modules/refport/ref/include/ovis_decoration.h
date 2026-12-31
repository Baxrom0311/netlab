/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5,
 * C:\Program Files\OPNET\14.5.A\sys\include\ovis_decoration.h on the reference VM, via the local copy at
 * ~/opnet_std/kernel_include/ovis_decoration.h (18390 bytes). Not our work. Used under the permission
 * recorded in sim/CONTRACT.md. The only change is this header.
 *
 * OVIS decorations. Included by ovis.h:19.
 */
/* ovis_decoration.h */
/* Public common definitions for Ovis Decoration API */

/****************************************/
/*  	 Copyright (c) 1986-2007		*/
/*      by OPNET Technologies, Inc.     */
/*      (A Delaware Corporation)        */
/*   7255 Woodmont Av., Suite 250       */
/*     Bethesda, MD 20814, U.S.A.       */
/*          All Rights Reserved.        */
/****************************************/

#ifndef HDR_OVIS_DECORATION_H
#define HDR_OVIS_DECORATION_H

#ifndef HDR_OVIS_BASE_H
#include "ovis_base.h"
#endif

EXTERN_C_BEGIN 

OVIS_EXPORT OvisT_Compcode
Ovis_3D_Position_Geodetic_Set (OvisT_3D_Position * pos_ptr,
	double lat, double lon, double alt);

OVIS_EXPORT OvisT_Compcode
Ovis_3D_Position_Geocentric_Set (OvisT_3D_Position * pos_ptr,
	double x, double y, double z);

OVIS_EXPORT OvisT_Compcode
Ovis_3D_Position_Entity_Set (OvisT_3D_Position * pos_ptr,
	OvisT_Entity * entity_ptr);

OVIS_EXPORT OvisT_Compcode
Ovis_3D_Position_Decoration_Set (OvisT_3D_Position * pos_ptr,
	OvisT_3D_Decoration * deco_ptr, unsigned char ratio);

OVIS_EXPORT OvisT_Compcode
Ovis_3D_Position_Orientation_TaitBryan_Get (OvisT_3D_Position pos,
	double pitch, double yaw, double roll, OvisT_TaitBryan * rot_ptr);

/* Decoration constructors */
OVIS_EXPORT OvisT_2D_Text *
Ovis_Decoration_2D_Text_Create (const char * text, OvisT_2D_Position position,
	PrgT_Color color, OvisT_Layer * layer_ptr,
	OvisT_Decoration_State_Destroy_Proc destroy_proc,
	void * user_state_ptr);

OVIS_EXPORT OvisT_3D_Text *
Ovis_Decoration_3D_Text_Create (const char * text, OvisT_3D_Position position,
	PrgT_Color color, OvisT_Layer * layer_ptr,
	OvisT_Decoration_State_Destroy_Proc destroy_proc,
	void * user_state_ptr);


OVIS_EXPORT OvisT_2D_Line *
Ovis_Decoration_2D_Line_Create (OvisT_2D_Position from, OvisT_2D_Position to,
	PrgT_Color color, unsigned char thickness, OvisT_Layer * layer_ptr,
	OvisT_Decoration_State_Destroy_Proc destroy_proc,
	void * user_state_ptr);

OVIS_EXPORT OvisT_3D_Line *
Ovis_Decoration_3D_Line_Create (OvisT_3D_Position from, OvisT_3D_Position to,
	PrgT_Color color, unsigned char thickness, OvisT_Layer * layer_ptr,
	OvisT_Decoration_State_Destroy_Proc destroy_proc,
	void * user_state_ptr);

OVIS_EXPORT OvisT_2D_Segmented_Line *
Ovis_Decoration_2D_Segmented_Line_Create (OvisT_2D_Position from, OvisT_2D_Position to,
	unsigned char num_segments,
	PrgT_Color color, unsigned char thickness, OvisT_Layer * layer_ptr,
	OvisT_Decoration_State_Destroy_Proc destroy_proc,
	void * user_state_ptr);

OVIS_EXPORT OvisT_3D_Segmented_Line *
Ovis_Decoration_3D_Segmented_Line_Create (OvisT_3D_Position from, OvisT_3D_Position to,
	unsigned char num_segments,
	PrgT_Color color, unsigned char thickness, OvisT_Layer * layer_ptr,
	OvisT_Decoration_State_Destroy_Proc destroy_proc,
	void * user_state_ptr);

OVIS_EXPORT OvisT_2D_Triangle *
Ovis_Decoration_2D_Triangle_Create (OvisT_2D_Position center, 
	OvisT_2D_Corner a, OvisT_2D_Corner b, OvisT_2D_Corner c,
	PrgT_Color color, OvisT_Boolean filled, OvisT_Layer * layer_ptr,
	OvisT_Decoration_State_Destroy_Proc destroy_proc,
	void * user_state_ptr);

OVIS_EXPORT OvisT_2D_Circle *
Ovis_Decoration_2D_Circle_Create (OvisT_2D_Position center,
	double x_scale, double y_scale,
	PrgT_Color color, OvisT_Boolean filled, OvisT_Layer * layer_ptr,
	OvisT_Decoration_State_Destroy_Proc destroy_proc,
	void * user_state_ptr);

OVIS_EXPORT OvisT_2D_Square *
Ovis_Decoration_2D_Square_Create (OvisT_2D_Position center,
	double x_scale, double y_scale,
	PrgT_Color color, OvisT_Boolean filled, OvisT_Layer * layer_ptr,
	OvisT_Decoration_State_Destroy_Proc destroy_proc,
	void * user_state_ptr);

OVIS_EXPORT OvisT_3D_Triangle *
Ovis_Decoration_3D_Triangle_Create (OvisT_3D_Position a, OvisT_3D_Position b, OvisT_3D_Position c,
	PrgT_Color color, OvisT_Boolean filled, OvisT_Layer * layer_ptr,
	OvisT_Decoration_State_Destroy_Proc destroy_proc,
	void * user_state_ptr);

OVIS_EXPORT OvisT_3D_Sphere *
Ovis_Decoration_3D_Sphere_Create (OvisT_3D_Position center,
	double x_scale, double y_scale, double z_scale, 
	PrgT_Color color, OvisT_Boolean filled, OvisT_Layer * layer_ptr,
	OvisT_Decoration_State_Destroy_Proc destroy_proc,
	void * user_state_ptr);

OVIS_EXPORT OvisT_3D_Cube *
Ovis_Decoration_3D_Cube_Create (OvisT_3D_Position center,
	double x_scale, double y_scale, double z_scale, 
	PrgT_Color color, OvisT_Boolean filled, OvisT_Layer * layer_ptr,
	OvisT_Decoration_State_Destroy_Proc destroy_proc,
	void * user_state_ptr);

OVIS_EXPORT OvisT_3D_Cylinder *
Ovis_Decoration_3D_Cylinder_Create (OvisT_3D_Position from, OvisT_3D_Position to,
	double radius, PrgT_Color color, OvisT_Boolean filled, OvisT_Layer * layer_ptr,
	OvisT_Decoration_State_Destroy_Proc destroy_proc,
	void * user_state_ptr);

OVIS_EXPORT OvisT_3D_Area *
Ovis_Decoration_3D_Area_Create (unsigned int num_points, 
	OvisT_3D_Position * point_array, PrgT_Color color, OvisT_Boolean filled,
	OvisT_Layer * layer_ptr, 
	OvisT_Decoration_State_Destroy_Proc destroy_proc, void * user_state_ptr);

/* Information group template */
OVIS_EXPORT OvisT_Info_Template *
Ovis_Decoration_Info_Template_Create (const char * name);

/* Scalar element displays a single numeric value next to element name */
OVIS_EXPORT OvisT_Compcode
Ovis_Decoration_Info_Template_Scalar_Element_Add (OvisT_Info_Template * tmpl_ptr,
	const char * element_name);

/* Range displays a bar with portion filled according to current value */
/* Element value is scalar */
OVIS_EXPORT OvisT_Compcode
Ovis_Decoration_Info_Template_Range_Element_Add (OvisT_Info_Template * tmpl_ptr,
	const char * element_name, double min_value, double max_value);

/* Graph displays a small set of x,y value pairs */
OVIS_EXPORT OvisT_Compcode
Ovis_Decoration_Info_Template_Graph_Element_Add (OvisT_Info_Template * tmpl_ptr,
	const char * element_name);


/* Create instance of the element group */
OVIS_EXPORT OvisT_Info_Group *
Ovis_Decoration_Info_Group_Create (OvisT_Info_Template * tmpl_ptr,
	OvisT_3D_Position position, PrgT_Color color, OvisT_Layer * layer_ptr,
	OvisT_Decoration_State_Destroy_Proc destroy_proc,
	void * user_state_ptr);

/* Set values of grouped elements */
OVIS_EXPORT OvisT_Compcode
Ovis_Decoration_Info_Group_Scalar_Element_Value_Set (OvisT_Info_Group * group_ptr,
	const char * element_name, double value);

OVIS_EXPORT OvisT_Compcode
Ovis_Decoration_Info_Group_Vector_Element_Value_Set (OvisT_Info_Group * group_ptr,
	const char * element_name, double x, double y);


/* Common decoration APIs */
OVIS_EXPORT OvisT_Decoration_Type
Ovis_Decoration_Type_Get (OvisT_Decoration * dec_ptr);

OVIS_EXPORT OvisT_Id
Ovis_Decoration_Id_Get (OvisT_Decoration * dec_ptr);

OVIS_EXPORT void
Ovis_Decoration_Destroy (OvisT_Decoration * dec_ptr);

OVIS_EXPORT OvisT_Decoration_State_Destroy_Proc 
Ovis_Decoration_Destroy_Proc_Set (OvisT_Decoration * dec_ptr,
	OvisT_Decoration_State_Destroy_Proc destroy_proc);

OVIS_EXPORT void *
Ovis_Decoration_State_Set (OvisT_Decoration * dec_ptr, void * user_state_ptr);

OVIS_EXPORT void *
Ovis_Decoration_State_Get (OvisT_Decoration * dec_ptr);

OVIS_EXPORT OvisT_Compcode
Ovis_Decoration_Color_Set (OvisT_Decoration * dec_ptr, PrgT_Color color);

OVIS_EXPORT OvisT_Compcode
Ovis_Decoration_Color_Get (OvisT_Decoration * dec_ptr, PrgT_Color * color_ptr);

/* Transparency is a value from 0 to 100, with 0 opaque & 100 being completely transparent (and thus invisible) */
OVIS_EXPORT OvisT_Compcode
Ovis_Decoration_Transparency_Set (OvisT_Decoration * dec_ptr, unsigned char transparency);

OVIS_EXPORT OvisT_Compcode
Ovis_Decoration_Transparency_Get (OvisT_Decoration * dec_ptr, unsigned char * transparency_ptr);

OVIS_EXPORT OvisT_Compcode
Ovis_Decoration_Flashing_Set (OvisT_Decoration * dec_ptr, OvisT_Boolean flashing);

OVIS_EXPORT OvisT_Compcode
Ovis_Decoration_Flashing_Get (OvisT_Decoration * dec_ptr, OvisT_Boolean * flashing_ptr);

OVIS_EXPORT OvisT_Compcode
Ovis_Decoration_Show (OvisT_Decoration * dec_ptr);

OVIS_EXPORT OvisT_Compcode
Ovis_Decoration_Hide (OvisT_Decoration * dec_ptr);

OVIS_EXPORT OvisT_Compcode
Ovis_3D_Decoration_Offset_Set (OvisT_3D_Decoration * dec_ptr,
	double x_meters, double y_meters, double z_meters);

OVIS_EXPORT OvisT_Compcode
Ovis_3D_Decoration_Offset_Get (OvisT_3D_Decoration * dec_ptr,
	double * x_m_ptr, double * y_m_ptr, double * z_m_ptr);

/* Iterating through attached decorations */
OVIS_EXPORT unsigned int
Ovis_Decoration_Attached_Decoration_Count (OvisT_Decoration * dec_ptr);

OVIS_EXPORT OvisT_Decoration *
Ovis_Decoration_Attached_Decoration_Nth (OvisT_Decoration * dec_ptr, unsigned int index);


/* Iterating through layers holding a decoration */
OVIS_EXPORT unsigned int
Ovis_Decoration_Parent_Layer_Count (OvisT_Decoration * dec_ptr);

OVIS_EXPORT OvisT_Layer *
Ovis_Decoration_Parent_Layer_Nth (OvisT_Decoration * dec_ptr, unsigned int parent_index);

/* Decoration type-specific APIs */

/** Text **/
OVIS_EXPORT OvisT_Compcode
Ovis_Text_String_Set (OvisT_Text * text_ptr, const char * text);

OVIS_EXPORT OvisT_Compcode
Ovis_Text_String_Get (OvisT_Text * text_ptr, size_t * buf_size_ptr, char * buffer);

/* positioning at 'position', always facing the viewer */
OVIS_EXPORT OvisT_Compcode
Ovis_2D_Text_Position_Set (OvisT_2D_Text * text_ptr, OvisT_2D_Position position);

OVIS_EXPORT OvisT_Compcode
Ovis_2D_Text_Position_Get (OvisT_2D_Text * text_ptr, OvisT_2D_Position * position_ptr);

OVIS_EXPORT OvisT_Compcode
Ovis_3D_Text_Position_Set (OvisT_3D_Text * text_ptr, OvisT_3D_Position position);

OVIS_EXPORT OvisT_Compcode
Ovis_3D_Text_Position_Get (OvisT_3D_Text * text_dec_ptr, OvisT_3D_Position * position_ptr);


/** Shapes **/
OVIS_EXPORT OvisT_Compcode
Ovis_Shape_Pattern_Set (OvisT_Shape * shape_ptr, unsigned int pattern);

OVIS_EXPORT OvisT_Compcode
Ovis_Shape_Pattern_Get (OvisT_Shape * shape_ptr, unsigned int * pattern_ptr);

/** Line **/
OVIS_EXPORT OvisT_Compcode
Ovis_2D_Line_Endpoints_Set (OvisT_2D_Line * line_dec_ptr,
	OvisT_2D_Position from, OvisT_2D_Position to);

OVIS_EXPORT OvisT_Compcode
Ovis_2D_Line_Endpoints_Get (OvisT_2D_Line * line_dec_ptr,
	OvisT_2D_Position * from_ptr, OvisT_2D_Position * to_ptr);

OVIS_EXPORT OvisT_Compcode
Ovis_3D_Line_Endpoints_Set (OvisT_3D_Line * line_dec_ptr,
	OvisT_3D_Position from, OvisT_3D_Position to);

OVIS_EXPORT OvisT_Compcode
Ovis_3D_Line_Endpoints_Get (OvisT_3D_Line * line_dec_ptr,
	OvisT_3D_Position * from_ptr, OvisT_3D_Position * to_ptr);

OVIS_EXPORT OvisT_Compcode
Ovis_3D_Line_Draw_Mode_Set (OvisT_3D_Line * line_dec_ptr,
	OvisT_3D_Line_Draw_Mode draw_mode);

OVIS_EXPORT OvisT_Compcode
Ovis_3D_Line_Draw_Mode_Get (OvisT_3D_Line * line_dec_ptr, 
	OvisT_3D_Line_Draw_Mode * draw_mode_ptr);


/* Thickness extends from the line axis based on the from/to locations */
/* in both direction. It results in a "rectangle" that is facing the viewer*/
OVIS_EXPORT OvisT_Compcode
Ovis_Line_Thickness_Set (OvisT_Line * line_dec_ptr, unsigned char thickness);

OVIS_EXPORT OvisT_Compcode
Ovis_Line_Thickness_Get (OvisT_Line * line_dec_ptr, unsigned char * thickness_ptr);

/* Arrow heads */
OVIS_EXPORT OvisT_Compcode
Ovis_Line_Arrows_Set (OvisT_Line * line_dec_ptr,
	OvisT_Boolean head_arrow, OvisT_Boolean tail_arrow);

OVIS_EXPORT OvisT_Compcode
Ovis_Line_Arrows_Get (OvisT_Line * line_dec_ptr,
	OvisT_Boolean * head_arrow_ptr, OvisT_Boolean * tail_arrow_ptr);

/** Segmented line **/
/* Line divided in segments with possible different colors, endings, etc. */
OVIS_EXPORT OvisT_Compcode
Ovis_Segmented_Line_Num_Segments_Set (OvisT_Segmented_Line * seg_line_ptr, unsigned char num);

OVIS_EXPORT OvisT_Compcode
Ovis_Segmented_Line_Num_Segments_Get (OvisT_Segmented_Line * seg_line_ptr, unsigned char * num_ptr);

/* A segment starts at the sum of percentage from prior segments */
OVIS_EXPORT OvisT_Compcode
Ovis_Segmented_Line_Segment_Length_Set (OvisT_Segmented_Line * seg_line_ptr,
	unsigned char index, unsigned char percentage);

OVIS_EXPORT OvisT_Compcode
Ovis_Segmented_Line_Segment_Length_Get (OvisT_Segmented_Line * seg_line_ptr,
	unsigned char index, unsigned char * percentage_ptr);

/* Color of each segment */
OVIS_EXPORT OvisT_Compcode
Ovis_Segmented_Line_Segment_Color_Set (OvisT_Segmented_Line * seg_line_ptr,
	unsigned char index, PrgT_Color color);

OVIS_EXPORT OvisT_Compcode
Ovis_Segmented_Line_Segment_Color_Get (OvisT_Segmented_Line * seg_line_ptr,
	unsigned char index, PrgT_Color * color_ptr);

/* Arrows for each segment */
OVIS_EXPORT OvisT_Compcode
Ovis_Segmented_Line_Segment_Arrows_Set (OvisT_Segmented_Line * seg_line_ptr,
	unsigned char index, OvisT_Boolean head_arrow, OvisT_Boolean tail_arrow);

OVIS_EXPORT OvisT_Compcode
Ovis_Segmented_Line_Segment_Arrows_Get (OvisT_Segmented_Line * seg_line_ptr,
	unsigned char index, OvisT_Boolean * head_arrow_ptr, OvisT_Boolean * tail_arrow_ptr);

/* Thickness of each segment */
OVIS_EXPORT OvisT_Compcode
Ovis_Segmented_Line_Segment_Thickness_Set (OvisT_Segmented_Line * seg_line_ptr,
	unsigned char index, unsigned char thickness);

OVIS_EXPORT OvisT_Compcode
Ovis_Segmented_Line_Segment_Thickness_Get (OvisT_Segmented_Line * seg_line_ptr,
	unsigned char index, unsigned char * thickness_ptr);

/* Pattern for each segment */
OVIS_EXPORT OvisT_Compcode
Ovis_Segmented_Line_Segment_Pattern_Set (OvisT_Segmented_Line * seg_line_ptr,
	unsigned char index, unsigned int pattern);

OVIS_EXPORT OvisT_Compcode
Ovis_Segmented_Line_Segment_Pattern_Get (OvisT_Segmented_Line * seg_line_ptr,
	unsigned char index, unsigned int * pattern_ptr);

/* Transparency for each segment */
OVIS_EXPORT OvisT_Compcode
Ovis_Segmented_Line_Segment_Transparency_Set (OvisT_Segmented_Line * seg_line_ptr,
	unsigned char index, unsigned char transparency);

OVIS_EXPORT OvisT_Compcode
Ovis_Segmented_Line_Segment_Transparency_Get (OvisT_Segmented_Line * seg_line_ptr,
	unsigned char index, unsigned char * transparency_ptr);

/** Polygons **/
OVIS_EXPORT OvisT_Compcode
Ovis_2D_Polygon_Center_Set (OvisT_2D_Polygon * poly_ptr, OvisT_2D_Position center);

OVIS_EXPORT OvisT_Compcode
Ovis_2D_Polygon_Center_Get (OvisT_2D_Polygon * poly_ptr, OvisT_2D_Position * center_ptr);

OVIS_EXPORT OvisT_Compcode
Ovis_2D_Polygon_Rotation_Set (OvisT_2D_Polygon * poly_ptr, double z_rotation);

OVIS_EXPORT OvisT_Compcode
Ovis_2D_Polygon_Rotation_Get (OvisT_2D_Polygon * poly_ptr, double * z_rotation_ptr);

OVIS_EXPORT OvisT_Compcode
Ovis_3D_Polygon_Rotation_Set (OvisT_3D_Polygon * poly_ptr, OvisT_TaitBryan rotation);

OVIS_EXPORT OvisT_Compcode
Ovis_3D_Polygon_Rotation_Get (OvisT_3D_Polygon * poly_ptr, OvisT_TaitBryan * rotation_ptr);

OVIS_EXPORT OvisT_Compcode
Ovis_2D_Polygon_Scale_Set (OvisT_Polygon * poly_ptr, 
	double x_scale, double y_scale);

OVIS_EXPORT OvisT_Compcode
Ovis_2D_Polygon_Scale_Get (OvisT_Polygon * poly_ptr,
	double * x_scale_ptr, double * y_scale_ptr);

OVIS_EXPORT OvisT_Compcode
Ovis_3D_Polygon_Scale_Set (OvisT_Polygon * poly_ptr, 
	double x_scale, double y_scale, double z_scale);

OVIS_EXPORT OvisT_Compcode
Ovis_3D_Polygon_Scale_Get (OvisT_Polygon * poly_ptr,
	double * x_scale_ptr, double * y_scale_ptr, double * z_scale_ptr);

OVIS_EXPORT OvisT_Compcode
Ovis_Polygon_Fill_Set (OvisT_Polygon * poly_ptr, OvisT_Boolean fill);

OVIS_EXPORT OvisT_Compcode
Ovis_Polygon_Fill_Get (OvisT_Polygon * poly_ptr, OvisT_Boolean * fill_ptr);

/** Sphere, 0.5m radius **/
OVIS_EXPORT OvisT_Compcode
Ovis_3D_Sphere_Center_Set (OvisT_3D_Sphere * sphere_dec_ptr, OvisT_3D_Position center);

OVIS_EXPORT OvisT_Compcode
Ovis_3D_Sphere_Center_Get (OvisT_3D_Sphere * sphere_dec_ptr, OvisT_3D_Position * center_ptr);

/** Cube, 1m radius **/
OVIS_EXPORT OvisT_Compcode
Ovis_3D_Cube_Center_Set (OvisT_3D_Cube * cube_dec_ptr, OvisT_3D_Position center);

OVIS_EXPORT OvisT_Compcode
Ovis_3D_Cube_Center_Get (OvisT_3D_Cube * cube_dec_ptr, OvisT_3D_Position * center_ptr);

/** Cylinder **/
/* Rotation axis stretches between 'from' and 'to' */
OVIS_EXPORT OvisT_Compcode
Ovis_3D_Cylinder_Endpoints_Set (OvisT_3D_Cylinder * cylinder_dec_ptr,
	OvisT_3D_Position from, OvisT_3D_Position to);

OVIS_EXPORT OvisT_Compcode
Ovis_3D_Cylinder_Endpoints_Get (OvisT_3D_Cylinder * cylinder_dec_ptr,
	OvisT_3D_Position * from_ptr, OvisT_3D_Position * to_ptr);

/** Triangle **/
OVIS_EXPORT OvisT_Compcode
Ovis_2D_Triangle_Corners_Set (OvisT_2D_Triangle * triangle_dec_ptr,
	OvisT_2D_Corner a, OvisT_2D_Corner b, OvisT_2D_Corner c);

OVIS_EXPORT OvisT_Compcode
Ovis_2D_Triangle_Corners_Get (OvisT_2D_Triangle * triangle_dec_ptr,
	OvisT_2D_Corner * a_ptr, OvisT_2D_Corner * b_ptr, OvisT_2D_Corner * c_ptr);

OVIS_EXPORT OvisT_Compcode
Ovis_3D_Triangle_Corners_Set (OvisT_3D_Triangle * triangle_dec_ptr,
	OvisT_3D_Position a, OvisT_3D_Position b, OvisT_3D_Position c);

OVIS_EXPORT OvisT_Compcode
Ovis_3D_Triangle_Corners_Get (OvisT_3D_Triangle * triangle_dec_ptr,
	OvisT_3D_Position * a_ptr, OvisT_3D_Position * b_ptr, OvisT_3D_Position * c_ptr);

OVIS_EXPORT OvisT_Compcode
Ovis_3D_Area_Point_Array_Set (OvisT_3D_Area * area_dec_ptr,
	unsigned int num_points, OvisT_3D_Position * points);

OVIS_EXPORT OvisT_Compcode
Ovis_3D_Area_Point_Array_Get (OvisT_3D_Area * area_dec_ptr,
	unsigned int * num_points_ptr, OvisT_3D_Position * * points_pptr);

OVIS_EXPORT OvisT_Compcode
Ovis_3D_Area_Point_Count_Get (OvisT_3D_Area * area_dec_ptr,
	unsigned int * num_points_ptr);

OVIS_EXPORT OvisT_Compcode
Ovis_3D_Area_Point_Nth_Set (OvisT_3D_Area * area_dec_ptr,
	unsigned int index, OvisT_3D_Position point);

OVIS_EXPORT OvisT_Compcode
Ovis_3D_Area_Point_Nth_Get (OvisT_3D_Area * area_dec_ptr,
	unsigned int index, OvisT_3D_Position * point_ptr);

OVIS_EXPORT OvisT_Compcode
Ovis_3D_Area_Texture_Set (OvisT_3D_Area * area_dec_ptr,
	const char * texture_dir, const char * texture_file,
	unsigned int tile_count);

OVIS_EXPORT OvisT_Compcode
Ovis_3D_Area_Texture_Get (OvisT_3D_Area * area_dec_ptr,
	char ** texture_dir_pptr, char ** texture_file_pptr,
	unsigned int * tile_count_ptr);

/* Pre-11.5 APIs differentiated between polygon types */
#define Ovis_2D_Circle_Center_Set	Ovis_2D_Polygon_Center_Set
#define Ovis_2D_Square_Center_Set	Ovis_2D_Polygon_Center_Set
#define Ovis_2D_Circle_Center_Get	Ovis_2D_Polygon_Center_Get
#define Ovis_2D_Square_Center_Get	Ovis_2D_Polygon_Center_Get

#define Ovis_Segmented_Line_Segment_Offset_Set Ovis_Segmented_Line_Segment_Length_Set
#define Ovis_Segmented_Line_Segment_Offset_Get Ovis_Segmented_Line_Segment_Length_Get

EXTERN_C_END 

#endif /* HDR_OVIS_DECORATION_H */

