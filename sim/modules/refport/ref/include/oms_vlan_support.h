/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/oms_vlan_support.h (2020 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of tr/tr_mac_op_v2.pr.c.
 */
/** oms_vlan_support.h				**/

/****************************************/
/*      Copyright (c) 1987-2008		*/
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

/* Protect against multiple includes.		*/
#ifndef	_OMS_VLAN_SUPPORT_H_INCLUDED_
#define _OMS_VLAN_SUPPORT_H_INCLUDED_

/** Include directives.	**/
#include <opnet.h>

#if defined (__cplusplus)
extern "C" {
#endif

#ifndef OMSC_EXPORT
#define OMSC_EXPORT
#endif

/* ---- (SECTION_CD) CONSTANT DEFINITIONS ---- */

/* Null VID for undefined/absent VLAN information or	*/
/* classification.										*/
#define	OMSC_VLAN_NULL_VID		0

/* Minimum and maximum values allowed for VIDs by the	*/
/* IEEE 802.1Q standard.								*/
#define	OMSC_VLAN_MIN_VID		1
#define	OMSC_VLAN_MAX_VID		4095

/* --------- (SECTION_DT) DATA TYPES --------- */

/* Data structure for 'tag' in the			*/
/* ethernet, FDDI and token ring packet.	*/
typedef struct
	{
	int		priority;	/* 3 bits: User frame priority.			*/
	int		VID;		/* 12 bits: used to uniquely identify	*/
						/* the VLAN to which the frame belongs	*/
						/* There can be a maximum of 4095 VLANs	*/
						/* A value of "0" indicates No VLAN		*/
						/* specific information (indicates that	*/
						/* tag contains priority information.)	*/
	} OmsT_Vlan_Tag;

/* ---- (SECTION_FP) FUNCTION PROTOTYPES ---- */

OMSC_EXPORT OmsT_Vlan_Tag*		oms_vlan_mac_pk_tagstruct_create (void);
OMSC_EXPORT OmsT_Vlan_Tag*		oms_vlan_mac_pk_tagstruct_copy (OmsT_Vlan_Tag* pk_tag_ptr);
OMSC_EXPORT void				oms_vlan_mac_pk_tagstruct_destroy (OmsT_Vlan_Tag* pk_tagstruct_ptr);
OMSC_EXPORT void				oms_vlan_mac_pk_tag_pkprint (void* structure_ptr, PrgT_List* output_list);


#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif /* _OMS_VLAN_SUPPORT_H_INCLUDED_ */
