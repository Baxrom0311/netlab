/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/pnni_hello_fsm.h (2550 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of the ATM family's support tier (sim/tools/opnet/census/atm_closure.py).
 */
/* pnni_hello_fsm.h */

/****************************************/
/*  	  Copyright (c) 2000-2008		*/
/*      by OPNET Technologies, Inc.     */
/*      (A Delaware Corporation)        */
/*  3400 International Drive,  N.W.     */
/*      Washington, D.C., U.S.A.        */
/*          All Rights Reserved.        */
/****************************************/

#ifndef _PNNI_HELLO_FSM_H
#define _PNNI_HELLO_FSM_H

#include "pnni.h"
#include "pnni_nbr_fsm.h"

#if defined (__cplusplus)
extern "C" {
#endif

typedef enum
	{
	PnniC_Init,
	PnniC_Link_Down,
	PnniC_Attempt,
	PnniC_1way_Inside,
	PnniC_2way_Inside,
	PnniC_1way_Outside,
	PnniC_2way_Outside,
	PnniC_Common_Outside
	} PnniC_Hello_State;

/* classification of hello packet received, after comparring to state variables. */
typedef enum
	{
	PnniC_Undef_Type,
	PnniC_Hello_Mismatch,
	PnniC_Hello_Hierarchy_Mismatch,
	PnniC_Hello_1way_Inside,
	PnniC_Hello_2way_Inside,
	PnniC_Hello_1way_Outside,
	PnniC_Hello_2way_Outside,
	PnniC_Hello_Common_Outside
	} PnniC_Hello_Type;


typedef struct
	{
	Prohandle		hello_prohandle;
	} PnniT_Hello_Process;


/****************************/
/* HELLO PACKET INFORMATION	*/
/****************************/

typedef struct
	{
	short int			flags;
	AtmT_Node_Id*		node_id;
	int					atm_address;
	AtmT_Peer_Group_Id*	pg_id;
	AtmT_Node_Id*		remote_node_id;
	int					port_id;
	int					remote_port_id;
	double				hello_intrvl;
	short int			reserved;
	} PnniT_Hello_Header;


typedef struct
	{
	int					agg_tkn;
	} PnniT_Aggregation_Token_Ig;


typedef struct
	{
	int					seq_num;
	short int			reserved;
	short int			level_count;	/* number of known higher level peer groups */		
	List*				level_lptr;		/* A list of PnniT_Nodal_Information_Ig */
	} PnniT_Nodal_Hrchy_List;

typedef struct
	{
	AtmT_Node_Id*		node_id;
	int					atm_address;
	AtmT_Peer_Group_Id*	pg_id;
	} PnniT_Nodal_Hrchy_Entry;

typedef struct
	{
	short int			reserved;
	short int			hlink_count;
	List*				hlink_lptr;		/* A list of PnniT_HLink_Extension_Entry */
	} PnniT_HLink_Extension_IG;

typedef struct
	{
	int					aggregation_token;
	short int			local_port_id;
	short int			remote_port_id;
	} PnniT_HLink_Extension_Entry;

/* Uplink Attribute and Ig defined in NBR FSM */


typedef enum
	{
	PnniC_Hello_TLV_Agg_Token,
	PnniC_Hello_TLV_NHL,
	PnniC_Hello_TLV_ULIA,
	PnniC_Hello_TLV_Horz_Link
	} PnniC_Hello_TLV_Type;

typedef struct
	{
	PnniC_Hello_TLV_Type	type;
	void *					contents;
	} PnniT_Hello_TLV;

#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif

#endif	/* _PNNI_HELLO_FSM_H */
