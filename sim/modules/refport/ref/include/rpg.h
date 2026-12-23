/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/rpg.h (4369 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * Declares the shared types of traf_gen/rpg_dispatcher.pr.m and its children rpg_mgr, rpg_flow,
 * rpg_source and rpg_onoff_source.
 */
/* rpg.h								*/
/* Definitions for RPG.					*/
/****************************************/
/*  	Copyright (c) 1987-2008       */
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)       */
/*    3400 International Drive, N.W.    */
/*       Washington, D.C., U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef	_RPG_H_INCLUDED_
#define _RPG_H_INCLUDED_

/* Include the header files that are accessed by	*/
/* RPG models.										*/
#include	<math.h>
#include	"oms_dist_support.h"
#include	"oms_auto_addr_support.h"
#include	"oms_tan.h"
#include	"oms_pr.h"
#include	"ip_addr_v4.h"
#include	"ip_rte_v4.h"

#if defined (__cplusplus)
extern "C" {
#endif

/* Enumerated type used to specify the type of the  */
/* ON-OFF point process.                            */
typedef enum
	{
	RpgC_ExpON_PowOFF_PP = 0x1,
	RpgC_PowON_ExpOFF_PP = 0x2,
	RpgC_PowON_PowOFF_PP = 0x3,
	RpgC_H_FSNDP_PP		 = 0x4,
	RpgC_F_FSNDP_EF_PP	 = 0xC,
	RpgC_F_FSNDP_FF_PP	 = 0x14,
	RpgC_Sup_FRP         = 0x20
	} RpgT_Process_Type;

/* Bit filters to determine the type of point		*/
/* process with bitwise logical operations.			*/
#define		RpgC_PowOFF_Bit		0x1
#define		RpgC_PowON_Bit		0x2
#define		RpgC_FSNDP_Bit		0x4
#define		RpgC_Sup_FRP_Bit	0x20

/* Special attribute value definitions.			*/
#define		RPGC_USE_GLOBAL_START_TIME	-1.0

/* Enumerated type used to indicate the module over	*/
/* which the RPG module is operating.				*/
typedef enum
	{
	RpgC_Over_MAC = 0,
	RpgC_Over_IP  = 1
	} RpgT_Operation_Mode;

/* Data structure that composes the destination		*/
/* records array. Each contains the address of the	*/
/* destination and its relative, normalized			*/
/* selection weight among the other destinations.	*/
typedef struct
	{
	unsigned int		address;
	double				weight;
	} RpgT_Dest_Record;

/* Dynamic array for destination records used by	*/
/* RPG process.										*/
typedef struct
	{
	int					num_records;
	RpgT_Dest_Record**	dest_rec_ptr_array;
	} RpgT_Destination_Array;

/* Data structure that contains information about	*/
/* the topology of the RPG module and a handle to	*/
/* the fractal traffic specifications. This			*/
/* information is passed from "rpg_dispatcher"		*/
/* process to its "rpg_mgr" child processes.		*/
typedef struct
	{
	RpgT_Operation_Mode		operation_mode;
	int						outstrm_to_low;
	unsigned int			src_address;
	OmsT_Aa_Address_Handle	aa_addr_hndl;
	Objid					trafgen_params_objid;
	Objid					subnet_objid;
	double					start_time;
	} RpgT_Dispatch_Info;

/* Data structure that contains information about	*/
/* the fractal point process. This information is	*/
/* passed to the child process that are spawned as	*/
/* the independent packet sources by the "rpg_mgr"	*/
/* process.											*/
typedef struct
	{
	char					name [64];
	RpgT_Process_Type		type;
	double					location_parameter;
	double					shape_parameter;
	double					rate_parameter;
	double					exp_mean;
	double					peak_to_mean_ratio;
	OmsT_Dist_Handle		flow_dur_dist_ptr;
	int						type_of_service;
	double					filter_height;
	int						child_index;
	OmsT_Dist_Handle		pksize_dist_ptr;
	RpgT_Operation_Mode		operation_mode;
	int						outstrm_to_low;
	RpgT_Destination_Array*	dest_table_ptr;
	} RpgT_Process_State;

/* Data structure that contains the Stathandles for	*/
/* Traffic Sent statistics to be passed to 			*/
/* rpg_pk_send() function by the child processes.	*/
typedef struct
	{
	Stathandle		local_packets_sent_hndl;
	Stathandle		local_bits_sent_hndl;
	Stathandle		global_packets_sent_hndl;
	Stathandle		global_bits_sent_hndl;
	} RpgT_Sent_Stathandles;

/* Codes of the process interrupts that are used	*/
/* for communication between RPG parent and child	*/
/* processes.										*/
#define		RPGC_SUP_FRP_FLOW_START			-1

/* Special attribute values.						*/
#define		RPGC_DEST_ADDR_NOT_SET			-1
#define		RPGC_USE_GLOBAL_START_TIME		-1.0

/* Function shared by different RPG process models.	*/
extern int
rpg_pk_send (OmsT_Dist_Handle pk_size_dist_ptr, RpgT_Operation_Mode op_mode, unsigned int dest_addr, 
			 Ici* pk_fwd_iciptr, int outstrm, RpgT_Sent_Stathandles* sent_stats_hndl_ptr, int tos);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif /* _RPG_H_INCLUDED_ */
