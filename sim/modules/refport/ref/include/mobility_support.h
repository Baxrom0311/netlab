/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/mobility_support.h (2247 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of random_mobility_mgr, random_waypoint, taken in by the bulk import (sim/tools/opnet/bulk_import.py).
 */
/* mobility_support.h */
/* Data Structures used by all MOBILITY models.	*/

/****************************************/
/*  	Copyright (c) 1987-2008       */
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)       */
/*     7255 Woodmont Av., Suite 250     */
/*      Bethesda, MD 20814, U.S.A.      */
/*        All Rights Reserved.          */
/****************************************/

/* Protect against multiple includes. 			*/
#ifndef	_MOBILITY_H_INCLUDED_
#define _MOBILITY_H_INCLUDED_

/*** Include Files 			***/		
#include "oms_dist_support.h"
#include "oms_ext_file_support.h"

/*** Enumerated Types 		***/
typedef enum
	{
	Random_Waypoint,
	Gauss_Markov,
	Manhattan,
	Reference_Point_Group_Mobility
	} Mobility_Model;

/*** Data Structures		***/
typedef struct Mobility_Profile_Desc
	{
	char*  Profile_Name;
	char*  Mobility_Model;
	void*  Mobility_Desc_ptr;
	List*  Mobile_entity_id_list;
	} Mobility_Profile_Desc;

typedef struct Mobility_Random_Waypoint_Desc
	{
	Boolean						Record_Trajectory;
	OmsT_Dist_Handle 			Start_Time;
	double 						Stop_Time;
	double 						X_min;
	double 						X_max;
	double 						Y_min;
	double 						Y_max;
	double 						Update_Freq;
	OmsT_Dist_Handle			Speed;
	OmsT_Dist_Handle 			Pause_Time;
	char*               		Mobility_Domain;
	} Mobility_Random_Waypoint_Desc;

typedef struct MobilityT_Movement_Area
	{
	double						x_min;
	double						x_max;
	double						y_min;
	double						y_max;
	double						sub_x_min;
	double						sub_y_min;
	PrgT_Distance_Units_Type	subnet_unit;
	} MobilityT_Movement_Area;

typedef struct MobilityT_Mobile_Node_Rec
	{
	Objid						mobile_entity_objid;	
	int							num_transit_points; /* number of points where direction of a node changes     */
	double 						movement_delay;		/* time between two transit points (including pause time) */
	OmsT_Ext_File_Handle		trj_fhndl;
	MobilityT_Movement_Area*	movement_area_ptr;
	} MobilityT_Mobile_Node_Rec;

/*** Function Prototypes	***/
void mobility_support_print_profile (Mobility_Profile_Desc* profile_defn_ptr);
void mobility_support_print_RW_profile (Mobility_Random_Waypoint_Desc* RW_desc_ptr);

/* End if for protection against multiple		*/
/* includes.	 								*/
#endif 	/*_MOBILITY_H_INCLUDED_		 */
