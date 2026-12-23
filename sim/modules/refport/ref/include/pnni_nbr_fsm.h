/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/pnni_nbr_fsm.h (5180 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of the ATM family's support tier (sim/tools/opnet/census/atm_closure.py).
 */
/* pnni_nbr_fsm.h */

/****************************************/
/*  	  Copyright (c) 2000-2008		*/
/*      by OPNET Technologies, Inc.     */
/*      (A Delaware Corporation)        */
/*  3400 International Drive,  N.W.     */
/*      Washington, D.C., U.S.A.        */
/*          All Rights Reserved.        */
/****************************************/

#ifndef _PNNI_NBR_FSM_H
#define _PNNI_NBR_FSM_H

#include "pnni.h"

#if defined (__cplusplus)
extern "C" {
#endif

/****************************************/
/* DATABASE SUMMARY PACKET INFORMATION	*/
/****************************************/

typedef enum
	{
	PnniC_Undef_IG,
	PnniC_Nodal_IG,
	PnniC_Nodal_State_IG,
	PnniC_IRA_IG,
	PnniC_ERA_IG,
	PnniC_Horz_Link_IG,
	PnniC_Uplink_IG
	} PnniC_PTSE_Type;

typedef struct
	{
	Boolean					initialize;
	Boolean					more;
	Boolean					master;
	int						ds_seq_num;
	int						atm_address;
	} PnniT_DBS_Header;

typedef struct
	{
	int						type;
	int						length;
	AtmT_Node_Id*			orig_node_id;
	AtmT_Peer_Group_Id*		orig_node_pg_id;
	int						ptse_summary_count;
	List*					ptse_summary_lptr;	/* Contains a list of PTSE Summary IG	*/
	} PnniT_DB_Summary_IG;

typedef struct
	{
	PnniC_PTSE_Type			ptse_type;
	int						ptse_identifier;
	int						ptse_seq_num;
	double					ptse_rem_lifetime;
	} PnniT_PTSE_Summary_IG;


/************************************/
/* PTSE REQUEST PACKET INFORMATION	*/
/************************************/

typedef struct
	{
	int					type;
	int					length;
	AtmT_Node_Id*		orig_node_id;
	int					ptse_request_count;
	List*				ptse_identifier_lptr;	/* List of PTSE Identifiers	*/
	} PnniT_PTSE_Request_IG;


/********************/
/* PTSP INFORMATION */
/********************/

typedef struct
	{
	AtmT_Node_Id*			orig_node_id;
	AtmT_Peer_Group_Id*		orig_node_pg_id;
	} PnniT_PTSP_Header;

typedef struct
	{
	AtmT_Node_Id*			orig_node_id;
	AtmT_Peer_Group_Id*		orig_node_pg_id;
	PnniC_PTSE_Type			ptse_type;
	int						ptse_identifier;
	int						ptse_seq_num;
	double					ptse_rem_lifetime;
	void*					value_ptr;
	} PnniT_PTSE_TLV;

/* PNNI Nodal State Parameters IG	*/

typedef struct
	{
	int						mem_count;
	Boolean					vp_capability_flag;
	int						input_port_id;
	int						output_port_id;
	List*					outgoing_raig_lptr; /* Repeated for each service category */
	} PnniT_Nodal_State_IG;

/* Resource Availability IG */

typedef struct
	{
	int						service_category;
	int						admin_wt;
	double					max_cell_rate;
	double					avail_cell_rate;
	double					cell_transfer_delay;
	double					cell_delay_variation;
	int						clp_0;
	int						clp_01;
	} PnniT_RA_IG;

/* Nodal IG */

typedef struct
	{
	AtmT_Node_Id*				parent_node_id;
	int							parent_lgn_atm_addr;
	AtmT_Peer_Group_Id*			parent_node_pg_id;
	AtmT_Node_Id*				parent_pg_pgl_node_id;
	} PnniT_Higher_Level_Info;

typedef struct
	{
	int							mem_count;
	int							orig_node_atm_addr;
	int							leader_priority;
	Boolean						leader;
	Boolean						restricted_transit;
	Boolean						nodal_rep;
	Boolean						restricted_branching;
	Boolean						non_transit_pgle;
	AtmT_Node_Id*				preferred_pgl_node_id;
	PnniT_Higher_Level_Info*	higher_level_info;
	} PnniT_Nodal_IG;

/* Internal Reachable Address IG */

typedef struct
	{
	int							mem_count;
	Boolean						vp_capability_flag;
	int							port_id;
	int							scope;
	AtmT_Node_Id*				end_stn_node_id;
	AtmT_Peer_Group_Id*			summarized_pg_id;
	List*						outgoing_raig_lptr;  /* For each service category */
	List*						incoming_raig_lptr;
	} PnniT_IRA_IG;

/* Exterior Reachable Address IG */

typedef struct
	{
	int							mem_count;
	Boolean						vp_capability_flag;
	int							port_id;
	int							scope;
	AtmT_Node_Id*				end_stn_node_id;	
	List*						outgoing_raig_lptr;
	List*						incoming_raig_lptr;
	} PnniT_ERA_IG;

/* Horizontal Link IG */

typedef struct
	{
	int							mem_count;
	Boolean						vp_capability_flag;
	AtmT_Node_Id*				remote_node_id;
	int							remote_port_id;
	int							local_port_id;
	int							aggregation_token;
	List*						outgoing_raig_lptr;
	} PnniT_Horz_Link_IG;

/* Uplink IG */

typedef struct
	{
	int							sequence_num;
	List*						outgoing_raig_lptr;
	} PnniT_Uplink_Attribute;

typedef struct
	{
	int							mem_count;
	Boolean						vp_capability_flag;
	AtmT_Node_Id*				remote_upnode_id;
	AtmT_Peer_Group_Id*			common_pg_id;
	int							local_port_id;
	int							aggregation_token;
	int							upnode_atm_address;
	List*						outgoing_raig_lptr;
	PnniT_Uplink_Attribute*		uplink_info_attribute;
	} PnniT_Uplink_IG;


/*******************************************/
/* PTSE ACKNOWLEDGEMENT PACKET INFORMATION */
/*******************************************/

typedef struct
	{
	int							type;
	AtmT_Node_Id*				node_id;
	int							ack_count;
	List*						pnni_ack_overhead_lptr;
	} PnniT_PTSE_Ack_IG;

typedef struct
	{
	int							ptse_id;
	int							ptse_seq_num;
	double						ptse_rem_lifetime;
	} PnniT_Ack_Overhead;



/************************/
/* GENERAL INFORMATION	*/
/************************/

typedef struct
	{
	PnniT_PTSE_TLV*		ptse_tlv_ptr;
	Prohandle			pro_phandle;
	} PnniT_Process_PTSE;


#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif

#endif /* end of _PNNI_NBR_FSM_H */

