/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5,
 * C:\Program Files\OPNET\14.5.A\sys\include\p_ets.h on the reference VM, via the local copy at
 * ~/opnet_std/kernel_include/p_ets.h (5198 bytes). Not our work. Used under the permission
 * recorded in sim/CONTRACT.md. The only change is this header.
 *
 * The few ETS names the simulation kernel itself implements, all of them macros over KPs this
 * product has (op_topo_*, op_ima_obj_attr_*, op_id_to_type) and the EtsT_ types. Its six includes
 * resolve to include/opnet.h and the forwarding headers beside it.
 */
/* p_ets.h */
/* Some ETS APIs implemented in the simulation kernel */

/****************************************/
/*  	  Copyright (c) 1986-2007		*/
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)       */
/*   7255 Woodmont Av., Suite 250       */
/*     Bethesda, MD 20814, U.S.A.       */
/*         All Rights Reserved.         */
/****************************************/

/* C-preprocessor commands to prevent multiple includes */
/* of the same header file.								*/
#ifndef HDR_P_ETS_H
#define HDR_P_ETS_H

/* This package is only supported in the simulation context */
#ifdef OPD_DES

/* required header files.	*/
#include "prg.h"
#include "p_objtype_const.h"
#include "p_obj_mtype_const.h"
#include "p_topo_const.h"
#include "p_objid_type.h"
#include "p_kp_type.h"

#if defined (__cplusplus)
extern "C" {
#endif

/* Data Types */
typedef enum EtsT_Compcode
	{
	EtsC_Compcode_Failure = OPC_COMPCODE_FAILURE,
	EtsC_Compcode_Success = OPC_COMPCODE_SUCCESS
	} EtsT_Compcode;

typedef VosT_Boolean EtsT_Boolean;

#define EtsC_False	VOSC_FALSE
#define EtsC_True	VOSC_TRUE

typedef enum EtsT_Model_Type
	{
    EtsC_Model_Nt
	
	} EtsT_Model_Type;

typedef enum
	{
	EtsC_Obj_Mtype_All					= OPC_OBJMTYPE_ALL,
    EtsC_Obj_Mtype_Site					= OPC_OBJMTYPE_SITE,
    EtsC_Obj_Mtype_Node					= OPC_OBJMTYPE_NODE,
    EtsC_Obj_Mtype_Subnet				= OPC_OBJMTYPE_SUBNET,
    EtsC_Obj_Mtype_Link					= OPC_OBJMTYPE_LINK,
	EtsC_Obj_Mtype_Demand				= OPC_OBJMTYPE_DEMAND,
    EtsC_Obj_Type_Subnet_Fix			= OPC_OBJTYPE_SUBNET_FIX,
    EtsC_Obj_Type_Subnet_Mob			= OPC_OBJTYPE_SUBNET_MOB,
    EtsC_Obj_Type_Subnet_Sat			= OPC_OBJTYPE_SUBNET_SAT,
    EtsC_Obj_Type_Node_Fix				= OPC_OBJTYPE_NODE_FIX,
    EtsC_Obj_Type_Node_Mob				= OPC_OBJTYPE_NODE_MOB,
    EtsC_Obj_Type_Node_Sat				= OPC_OBJTYPE_NODE_SAT,
    EtsC_Obj_Type_Lksimp				= OPC_OBJTYPE_LKSIMP,
    EtsC_Obj_Type_Lkdup 				= OPC_OBJTYPE_LKDUP,
    EtsC_Obj_Type_Lkbus					= OPC_OBJTYPE_LKBUS,
    EtsC_Obj_Type_Lktap					= OPC_OBJTYPE_LKTAP,
	EtsC_Obj_Type_Path					= OPC_OBJTYPE_PATH,
	EtsC_Obj_Type_Flow					= OPC_OBJTYPE_DEMAND_FLOW,
	EtsC_Obj_Type_Connection			= OPC_OBJTYPE_DEMAND_CONN,
	EtsC_Obj_Type_Wireless_Domain		= OPC_OBJTYPE_WDOMAIN,

	EtsC_Obj_Type_Comp					= OPC_OBJTYPE_COMP,
    EtsC_Obj_Mtype_Generic				= OPC_OBJTYPE_GENERIC,

	/* Items only existing in the GUI space */
    EtsC_Obj_Mtype_Annot,
    EtsC_Obj_Mtype_Annot_Shape,
    EtsC_Obj_Type_Annot_Line,
    EtsC_Obj_Type_Annot_Text,
    EtsC_Obj_Type_Annot_Shape_Rect,
    EtsC_Obj_Type_Annot_Shape_Ellipse,
	EtsC_Obj_Type_Annot_Map,				
	EtsC_Obj_Type_Annot_Background_Image,
   	EtsC_Obj_Type_Annot_Graph, 
	EtsC_Obj_Type_Annot_Icon, 
    EtsC_Obj_Type_Generic_Orphaned,
    EtsC_Obj_Type_Generic_Referenced,
	EtsC_Obj_Type_Generic_Editor,
	EtsC_Obj_Mtype_Trajectory,
	EtsC_Obj_Type_Trajectory,
	EtsC_Obj_Type_Orbit,
	EtsC_Obj_Type_Design_Action,
	EtsC_Obj_Type_Shared_Risk_Group,
	EtsC_Obj_Type_Service_Group,
	EtsC_Obj_Type_Service,
	EtsC_Obj_Mtype_Grouping, 
	EtsC_Obj_Type_Bundle,
	EtsC_Obj_Type_Max,

    EtsC_Obj_Type_Invalid				= OPC_OBJTYPE_INVALID
    } EtsT_Obj_Type;

typedef enum
	{
	EtsC_Topo_Assoc_Dir_In		= OPC_TOPO_ASSOC_IN,
    EtsC_Topo_Assoc_Dir_Out 	= OPC_TOPO_ASSOC_OUT,
	EtsC_Topo_Assoc_Dir_Through	= OPC_TOPO_ASSOC_THROUGH
    } EtsT_Topo_Assoc_Dir;

typedef void *	EtsT_Model_Handle;
typedef Objid	EtsT_Obj_Handle;

typedef void *	EtsT_Obj_Desc;
typedef VosT_Ll_Desc	EtsT_Obj_List;
typedef VosT_V_Proc		EtsT_Obj_Proc;
typedef int		EtsT_Nt_Grid_Unit;
typedef int 	EtsT_Ma_File_Apply_Config;
typedef int		EtsT_Pj_DES_Presim_Result;
typedef int		EtsT_An_Panel_Handle;
typedef int		EtsT_Node_Alias_Sug_Reason;

/* Available ETS APIs */
/* Macro implementation of some APIs */

/* noop */
#define	Ets_Api_Init()

/* since sim is always dealing with just one model... */
#define Ets_Model_Current_Get(mdl_type)		((EtsT_Model_Handle) -1)
#define Ets_Obj_Type_Get(o)					op_id_to_type (o)

#define Ets_Obj_Equal(a,b)					((a) == (b))
#define Ets_Obj_Invalid(o)					((o) == OPC_OBJID_INVALID)
#define Ets_Obj_Invalid_Get()				(OPC_OBJID_INVALID)
#define	Ets_Obj_Attr_Exists(o,a)			op_ima_obj_attr_exists ((o), (a))
#define	Ets_Obj_Attr_Get(o,a,v)				op_ima_obj_attr_get ((o), (a), (v))
#define	Ets_Obj_Attr_Get_Int(o,a,v)			op_ima_obj_attr_get_int32 ((o), (a), (v))
#define Ets_Obj_Attr_Set					prim_ima_obj_attr_set

/* Top subnet id is always 0 */
#define Ets_Topo_Top_Get(m)					(0)

#define Ets_Topo_Parent_Get(a)				op_topo_parent (a)
#define	Ets_Topo_Child_Count_Get(p,t)		op_topo_child_count ((p), (t))
#define Ets_Topo_Child_Get(p,t,i)			op_topo_child ((p), (t), (i))
#define Ets_Topo_Object_Count_Get(m,t)		op_topo_object_count (t)
#define Ets_Topo_Object_Get(m,t,i)			op_topo_object ((t), (i))
#define Ets_Topo_Assoc_Count_Get(o,d,a)		op_topo_assoc_count((o), (d), (a))
#define Ets_Topo_Assoc_Get(o,d,a,i)			op_topo_assoc ((o), (d), (a), (i))
#define Ets_Topo_Connect_Count_Get(s,d,t)	op_topo_connect_count ((s), (d), (t))
#define Ets_Topo_Connect_Get(s,d,t,i)		op_topo_connect ((s), (d), (t), (i))

#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif

#endif	/* OPD_DES */

#endif  /* #ifndef HEADER_FILE */
