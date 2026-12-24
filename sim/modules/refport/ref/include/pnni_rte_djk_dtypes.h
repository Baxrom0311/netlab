/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/pnni_rte_djk_dtypes.h (1883 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of the ATM family's support tier (sim/tools/opnet/census/atm_closure.py).
 */
/* pnni_rte_djk_dtypes.h */
 
/****************************************/
/*        Copyright (c) 2000-2008       */
/*      by OPNET Technologies, Inc.     */
/*      (A Delaware Corporation)        */
/*  7255 Woodmont Av., Suite 250       */
/*     Bethesda, MD 20814, U.S.A.       */
/*          All Rights Reserved.        */
/****************************************/
 
#ifndef _PNNI_RTE_DJK_DTYPES_H
#define _PNNI_RTE_DJK_DTYPES_H
 
#include <opnet.h>
#include <ams_atm_address_support.h>
#include <pnni.h>
#include <pnni_nbr_fsm.h>
#include <pnni_rte_dtypes.h>
#include <pnni_tdb_ptypes.h>

#if defined (__cplusplus)
extern "C" {
#endif

/* These data structures will be used to store the Shortest */
/* Path Tree at a given node. This tree information will be */
/* used while generating DTLs.                              */
typedef struct
	{
	PnniT_Vertex_Data*		vertex_data_ptr;
    List*           		back_node_lptr;
    double          		root_distance [PNNIC_METRIC_COUNT];     /* For each metric - AW, CTD and CDV */
    } PnniT_Djk_Vertex;

typedef struct
	{
	/* This member holds a pointer to the nbr node 		*/
	PnniT_Djk_Vertex*		back_node_djk_vertex_ptr;

	/* This member stores information about the link 	*/
	/* like type, condition and port information.		*/
	PnniT_Edge_Data*		edge_data_ptr;

    /* Following topology attributes, store values for  */
    /* outgoing and incoming directions as applicable.  */
	/* The attributes are MaxCR, AvCR, CLR and CDV		*/
	PnniT_RA_IG*		    ra_ig [AMSC_QOS_CLASS_COUNT][2]; 

	} PnniT_Djk_Edge;

# define PNNI_DIR_OUT 	0
# define PNNI_DIR_IN	1

/* Constants defining options for pnni_rte_djk_node_search(). */
#define		PNNIC_RTE_DJK_NODE_SEARCH_LEAST_COST	(1<<0)
#define		PNNIC_RTE_DJK_NODE_SEARCH_REMOVE		(2<<0)

#if defined (__cplusplus)
} /* end of 'extern "C"' */
#endif
 
#endif /* !defined _PNNI_RTE_DJK_DTYPES_H */
