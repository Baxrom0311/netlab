/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/pnni_sig_support_dtypes.h (3801 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of atm/ams_support_v2.ex.c (component 8).
 */
/****************************************/
/*      Copyright (c) 1987-2008       */
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/


/* pnni_sig_support_dtypes.h */

#ifndef _PNNI_SIG_SUPPORT_DTYPES_H
#define _PNNI_SIG_SUPPORT_DTYPES_H

#include <opnet.h>
#include <string.h>

#if defined (__cplusplus)
extern "C" {
#endif

#define PNNIC_MAX_HOPS_IN_DTL	20
#define PNNIC_MAX_DTL_LEVELS	10

/* Crankback cause codes */
#define	PNNIC_CRANKBACK_UNSET					-1	
#define PNNIC_CRANKBACK_NO_ROUTE				1
#define PNNIC_CRANKBACK_DEST_UNREACHABLE		3
#define PNNIC_CRANKBACK_REQUESTED_VPCI_VCI_NA	35   /* This case is not used */
#define PNNIC_CRANKBACK_USER_CELL_RATE_NA		37


/* =============================================================================*/
/*																				*/
/*   {																			*/
/*       {																		*/
/*        |-----------------------------------------------------------------|	*/
/*        |                                                                 |	*/
/*        |  [ PnniT_DTL_Info ],[ PnniT_DTL_Info ], ... ,[ PnniT_DTL_Info ] |	*/
/*        |                                                                 |	*/
/*        |-----------------------------------------------------------------|	*/
/*       }																		*/
/*         - PnniT_DTL (row1)													*/
/*        :::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::	*/
/*       {																		*/
/*        |-----------------------------------------------------------------|	*/
/*        |                                                                 |	*/
/*        |  [ PnniT_DTL_Info ],[ PnniT_DTL_Info ], ... ,[ PnniT_DTL_Info ] |	*/
/*        |                                                                 |	*/
/*        |-----------------------------------------------------------------|	*/
/*       }																		*/
/*         - PnniT_DTL (row n)													*/
/*																				*/
/*    } - PnniT_DTL (main stack)												*/
/*																				*/
/* =============================================================================*/

typedef struct
    {
    List*   dtl_ie_lptr;
    int     dtl_transit_pointer;
    int     list_size;

	/* Information stored in the <main stack> only */
    Objid   dest_ntwk_node_objid;
    char*   dest_node_id_str;
	char* 	dest_pg_id_str;
	int		dest_flat_address;
	int		dest_ntwk_node_flat_address;
    } PnniT_DTL;
 
 
typedef struct
    {
    char*   node_id_str;
    char*   pg_id_str;
    int     output_port_id;
	Boolean	complex_node;
    } PnniT_DTL_Info;

/* Structures used for PNNI Crankback */
typedef enum
	{
	PnniC_Blocked_Succ_End,		/* Succeeding end of link blocked. blocked_transit_ptr = NIL */ 		
	PnniC_Blocked_Node,								
	PnniC_Blocked_Link
	} PnniC_Transit_Type;

typedef struct
	{
	int						direction;				/* 0 - forward, 1 - backward */
	int						port_id;
	double					avail_cell_rate;
	} PnniT_Cause_Diag;

typedef struct
	{
	char*					pre_node_id_str;		/* preceding node identifier */
	int						port_id;				/* port on preceding node */
	char*					succ_node_id_str;		/* succeeding node identifier */
	int						vpi;
	int						vci;
	} PnniT_Transit_Id;

typedef struct
	{
	int						level;   				/* PNNI level at which call is being cranked back */
	PnniC_Transit_Type		blocked_transit_type;	/* blocked node or link */
	PnniT_Transit_Id*		blocked_transit_ptr;  	/* format is dependent on blocked_transit_type */
	int						cause;					/* cause code */
	PnniT_Cause_Diag*		diagnostic;
	} PnniT_Crankback_IE;


#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif

