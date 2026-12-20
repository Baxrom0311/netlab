/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/oms_pr.h (1880 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_encap_v4.pr.c.
 */
/* oms_pr.h: 					*/
/* Opnet Model Support package	*/
/* Process Registry sub-package	*/

/****************************************/
/*  	Copyright (c) 1987-2008		*/
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/


/* ---- (SECTION_SC) SYMBOLIC CONSTANTS ---- */

/* Symbol for export	*/
#ifndef OMSC_EXPORT
#define OMSC_EXPORT
#endif

/* Prevent multiple inclusions.	*/
#ifndef	_OMS_PR_H_INCL_
#define	_OMS_PR_H_INCL_

#if defined (__cplusplus)
extern "C" {
#endif

typedef enum 
	{
	OMSC_PR_OBJID,
	OMSC_PR_STRING,
	OMSC_PR_NUMBER,
	OMSC_PR_STRINGLIST,
	OMSC_PR_PROHANDLE,
	OMSC_PR_POINTER,
	OMSC_PR_INT32,
	OMSC_PR_INT64,
	OMSC_PR_INVALID
	} OmsC_Attr_Type; 

/* For backward compatibility still maintain a	*/
/* a definition for OMSC_PR_ADDRESS.			*/
#define OMSC_PR_ADDRESS 	OMSC_PR_POINTER

/* ---- (SECTION_DT) DATA TYPES ---- */

/* Opaque registered process handle reference */
typedef struct OmsT_Pr_Process_Record	OmsT_Pr_Process_Record, *OmsT_Pr_Handle;
	

/* ---- (SECTION_FP) FUNCTION PROTOTYPES ---- */

OMSC_EXPORT extern OmsT_Pr_Handle		oms_pr_process_register (Objid node_objid, Objid module_objid, 
							Prohandle op_pro_handle, const char* process_name);

OMSC_EXPORT extern Compcode			oms_pr_process_discover (Objid neighbor_objid, List* pr_handle_list_ptr, 
							const char* attr0_name, ...);

OMSC_EXPORT extern Compcode			oms_pr_attr_set (OmsT_Pr_Handle pr_handle, ...);

OMSC_EXPORT extern Compcode			oms_pr_attr_get (OmsT_Pr_Handle pr_handle, const char* attr_name, 
							OmsC_Attr_Type attr_type, ...);

OMSC_EXPORT extern void				oms_pr_print_registry (Objid node_id);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif
