/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/pnni_rte_dtypes.h (6364 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of the ATM family's support tier (sim/tools/opnet/census/atm_closure.py).
 */
/* pnni_rte_dtypes.h */

/****************************************/
/*  	  Copyright (c) 2000-2008		*/
/*      by OPNET Technologies, Inc.     */
/*      (A Delaware Corporation)        */
/*  7255 Woodmont Av., Suite 250       */
/*     Bethesda, MD 20814, U.S.A.       */
/*          All Rights Reserved.        */
/****************************************/

#ifndef _PNNI_RTE_DTYPES_H
#define _PNNI_RTE_DTYPES_H

/*----- (SECTION - INCLUDE DIRECTIVES)--------------*/
#include "opnet.h"
#include <ams_interfaces_v2.h>
#include <ams_atm_interfaces_v3.h>
#include <ams_atm_address_support.h>
#include <pnni.h>
#include <pnni_nbr_fsm.h>

#if defined (__cplusplus)
extern "C" {
#endif

/*----- (SECTION - MACRO DEFINITIONS)---------------*/
/* Used only by analytical PNNI	*/
#define PNNIC_NHL_INTRPT        101
#define PNNIC_HORZ_LINK_INTRPT  102
#define PNNIC_SIG_INTRPT        103
#define PNNIC_UPDATE_INTRPT     104
#define MAX_ID_LEN              420

#define PNNIC_METRIC_AW			0
#define PNNIC_METRIC_CTD		1
#define PNNIC_METRIC_CDV		2
#define PNNIC_METRIC_COUNT		3

/*----- (SECTION - DATA-TYPE DECLARATIONS)----------*/
typedef enum
	{
	PnniC_Unknown_Interface,
	PnniC_User_Interface,
	PnniC_Network_Interface
	} PnniT_Interface_Type;

typedef enum
	{
	PnniC_Undef_Link,
	PnniC_Horz_Link,
	PnniC_Lgn_Horz_Link,
	PnniC_Up_Link,
	PnniC_Induced_Up_Link
	} PnniT_Link_Type;

typedef enum
	{
	PnniC_Node_Undef_Condition,
	PnniC_Node_Active,
	PnniC_Node_Inactive
	} PnniT_Node_Condition;

typedef enum
	{
	PnniC_Link_Undef_Condition,
	PnniC_Link_Condition_Up,
	PnniC_Link_Condition_Down
	} PnniT_Link_Condition;

typedef enum
	{
	PnniC_Metric_AW,
	PnniC_Metric_CTD,
	PnniC_Metric_CDV
	} PnniT_Metric;

typedef enum
	{
	PnniC_Rte_Static_External,
	PnniC_Rte_Static_Internal
	} PnniT_Rte_Type;

typedef enum
	{
	PnniC_Translate_PTSE_Add,
	PnniC_Translate_PTSE_Destroy
	} PnniT_Translate_Code;

typedef enum
	{
	PnniC_End_Station_Internal,
	PnniC_End_Station_External
	} PnniT_End_Station_Type;

/* DS to represent some components of a vertex in	*/
/* shortest path tree. See pnni_djk_dtypes.h for	*/
/* all components of a vertex.						*/
typedef struct
	{
	char*					pnni_node_id_str;
	char*					pnni_pg_id_str;
	PnniT_Node_Condition	node_condition;
	Boolean					complex_node;
	PnniT_RA_IG*		    ra_ig [AMSC_QOS_CLASS_COUNT];
	} PnniT_Vertex_Data;

/* DS to represent a node in the TDB */
typedef struct
	{
	Objid                   pnni_node_objid;
	PnniT_Vertex_Data*		vertex_data_ptr;
	char*					parent_node_id_str;
	char* 					parent_node_pg_id_str;		
	Boolean					restricted_transit;
	Boolean					restricted_branching;
	int						atm_address;
	} PnniT_Djk_Nodal_IG;


/* DS to represent some components of an edge	*/
/* in shortest path tree. See pnni_djk_dtypes.h */
/* for all components of an edge.				*/
typedef struct
	{
	int						local_port_id;
	PnniT_Link_Condition	link_condition;
	PnniT_Link_Type			link_type;
	} PnniT_Edge_Data;

/* DS to represent a link in the TDB */
typedef struct
	{
	char*					nbr_node_id_str_ptr;
	char*					nbr_pg_id_str_ptr;
	int						nbr_port_id;
	int						nbr_node_atm_address;

	PnniT_Edge_Data*		edge_data_ptr;
	int						aggregation_token;
	int*                    admin_wt_array;
	List*					outgoing_raig_lptr;		/* Outgoing RAIG */
	List*					incoming_raig_lptr;		/* Incoming RAIG */
	int                     constituent_links_count;
    void*                   constituent_links_array;
	} PnniT_Link_IG;

/* RA IG is currently not used */
typedef struct
	{
	int						nbr_flat_address;				 
	int						my_flat_address;				
	int						port_id;						
	AtmT_Node_Id*			reachable_address;				
	int						type_indicator; 				/* external, internal */
	} PnniT_Reachable_Address_IG;

typedef struct
	{
	int					 nbr_flat_address;					/* end station's flat ATM addr	*/
	int					 atm_port_id;						/* NNI node's port connected to */
															/* the end station				*/
	Objid				 	ntwk_node_objid;				/* Node objid of the NNI node	*/
	List*				 	incoming_raig_lptr;				/* Incoming RAIG 				*/
	List*				 	outgoing_raig_lptr;				/* Outgoing RAIG 				*/
	PnniT_Link_Condition 	link_condition;					/* last mile's link condition   */
	int					 	ntwk_node_flat_address;			/* NNI node's flat ATM addr		*/
	AtmT_Node_Id*		 	reachable_address;				/* NNI node's Atm Node Id		*/
	AtmT_Peer_Group_Id*		summarized_pg_id;				/* Lower level's PG info		*/
	PnniT_End_Station_Type	type_indicator;					/* external, internal 			*/
	} PnniT_End_Station_Address_Map;

typedef struct
	{
	AtmT_Peer_Group_Id*		peer_group_id_ptr;
	Objid                   pgl_pnni_module_objid;          /* PGL's PNNI module Id         */
    char*                   pgl_node_id_str_ptr;            /* PGL's node_id string         */
    char*                   pgl_pg_id_str_ptr;              /* PGL's peer_group_id string   */
	int						node_count;						/* Number of nodes in same PG 	*/
	PrgT_String_Hash_Table*	nodal_info_htable_ptr;			/* Node Information 		    */
	List*                   nbr_grp_border_node_objid_lptr; /* List of objids of nbr PGs    */
	} PnniT_Djk_TDB;

typedef struct
	{
	PnniT_Djk_Nodal_IG*		nodal_ig_ptr;
	int						link_count;
	List*					horz_link_info_lptr;
	List*					uplink_info_lptr;
	int                     num_of_connected_end_stations;
	List*					reachability_info_lptr;
	double					root_distance [PNNIC_METRIC_COUNT];
	List*					back_node_lptr;
	int						success_metric;
	PrgT_String_Hash_Table*	shortest_path_tree_htable_array [AMSC_QOS_CLASS_COUNT][PNNIC_METRIC_COUNT];
	} PnniT_Djk_TDB_Record;

typedef struct
	{
	Objid				pnni_objid;
	int					remote_port_id;
	int					local_port_id;
	List*				incoming_raig_lptr;
	} PnniT_Border_Node_Info;

typedef struct
	{
	char*		lgn_pg_id_str_ptr;
	char*		lgn_node_id_str_ptr;
	} PnniT_Nhl_Info;

typedef struct
	{
	PnniT_Djk_TDB*					interim_lgn_tdb_ptr;
	char*							interim_lgn_node_id;
	PnniT_Djk_TDB_Record*	interim_lgn_tdb_rec_ptr;
	} PnniT_Uplink_Inducer_Info;

/* Structure used for longest prefix matching */
typedef struct
	{
	char*							orig_node_id_str;
	PnniT_End_Station_Address_Map*	ira_ptr;
	} PnniT_IRA_Info;

/* Structure used to compute the PGL	*/
typedef struct
	{
	AtmT_Address_Info*		atm_address_info_array;
	int						pgl_prio;
	int						index;
	} PnniT_PGL_Info;

#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif

#endif /* defined _PNNI_RTE_DTYPES_H */
