/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/oms_gw.h (2096 bytes, dated 2008-01-21). Not our work. Used
 * under the permission recorded in sim/CONTRACT.md. The only change is this header. It compiles
 * here against sim/modules/refport/include/opnet.h, which is OURS (reconstructed), and takes its
 * List type from there.
 */
/* oms_gw.h: 					*/
/* Opnet Model Support package	*/
/* Graph Walking sub-package	*/

/****************************************/
/*     Copyright (c) 1987-2008		*/
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef	_OMS_GW_H_INCLUDED_
#define _OMS_GW_H_INCLUDED_

#if defined (__cplusplus)
extern "C" {
#endif

/* ---- (SECTION_SC) SYMBOLIC CONSTANTS ---- */

/* For export	*/
#ifndef OMSC_EXPORT
#define OMSC_EXPORT
#endif

/* ---- (SECTION_DT) DATA TYPES ---- */

typedef void (*OmsT_Gw_Neighbor_Query)(void * collection_state_ptr,
	void * objptr, List * neighbor_listptr);
typedef void (*OmsT_Gw_Object_Useful_Query)(void * collection_state_ptr,
	void * objptr, Boolean * useful_status_ptr);
typedef void (*OmsT_Gw_Collection_Handler)(void * collection_stat_ptr,
	void * objptr);
typedef void (*OmsT_Gw_Through_Neighbor_Query)(void * collection_state_ptr,
	void * objptr, Boolean * through_status_ptr);
typedef void (*OmsT_Gw_Dealloc_Handler)(void * objptr);

typedef  void (*vproc) ();

/* ---- (SECTION_FP) FUNCTION PROTOTYPES ---- */

OMSC_EXPORT extern void		oms_gw (void* objptr, 
	OmsT_Gw_Neighbor_Query neighbor_query, 
	OmsT_Gw_Object_Useful_Query object_useful_query, 
   	OmsT_Gw_Collection_Handler	collection_handler, 
	void* collection_state_ptr, 
	OmsT_Gw_Through_Neighbor_Query through_neighbor_query, 
	OmsT_Gw_Dealloc_Handler dealloc_handler);

OMSC_EXPORT extern void		oms_bf_gw (void* objptr, 
	OmsT_Gw_Neighbor_Query neighbor_query, 
	OmsT_Gw_Object_Useful_Query object_useful_query, 
   	OmsT_Gw_Collection_Handler	collection_handler, 
	void* collection_state_ptr, 
	OmsT_Gw_Through_Neighbor_Query through_neighbor_query, 
	OmsT_Gw_Dealloc_Handler dealloc_handler);


#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif /* _OMS_GW_H_INCLUDED_ */
