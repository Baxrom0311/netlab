/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/pnni_level_mgr.h (1476 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ref/src/pnni_support.ex.c, which ref/src/ams_atm_rte.pr.c needs.
 */
/* pnni_level_mgr.h */

/****************************************/
/*  	  Copyright (c) 2000-2008		*/
/*      by OPNET Technologies, Inc.     */
/*      (A Delaware Corporation)        */
/*  3400 International Drive,  N.W.     */
/*      Washington, D.C., U.S.A.        */
/*          All Rights Reserved.        */
/****************************************/

#ifndef _PNNI_LEVEL_MGR_H
#define _PNNI_LEVEL_MGR_H

#if defined (__cplusplus)
extern "C" {
#endif


/* The level manager maintains the various Hello FSM	*/
/* and Neighbor FSM child processes at its level.		*/
typedef struct
	{
	Prohandle				hello_prohandle;
	PnniT_Ptc_Mem*			hello_ptc_mem_ptr;
	Prohandle				nbr_prohandle;
	PnniT_Ptc_Mem*			nbr_ptc_mem_ptr;
	AtmT_Connection_Handle	atm_conn_handle;
	} PnniT_Level_Mgr_Child;


/* The level manager maintains a list of neighbor FSM	*/
/* processes at its level. Each entry in the list 		*/
/* contains the structure below.						*/
typedef struct
	{
	Prohandle		nbr_prohandle;
	PnniT_Ptc_Mem*	nbr_ptc_mem_ptr;
	int				port_id;
	AtmT_Node_Id*	nbr_node_id;
	} PnniT_Nbr_Process;


/* The node manager maintains a hash table of level manager	*/
/* FSM processes that exist on the node. Each entry in the	*/
/* hash table contains the structure below.					*/
typedef struct
	{
	Prohandle			level_mgr_phandle;
	PnniT_Ptc_Mem*		level_mgr_ptc_mem_ptr;
	} PnniT_Level_Mgr_Desc;

#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif

#endif  /*_PNNI_LEVEL_MGR_H */
