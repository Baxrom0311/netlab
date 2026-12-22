/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/ams_basetraf_defs.h (2153 bytes, 68 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of utilities/oms/oms_simple_cpu.pr.c and the oms_bgutil cycle.
 */
/****************************************/
/*      Copyright (c) 1987-2008       */
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

#ifndef HDR_AMS_BASETRAF_H
#define HDR_AMS_BASETRAF_H

/** ams_basetraf_defs.h										**/
/** Structures and definitions for interfacing to the		**/
/** ams_basetraf_src process model.							**/

#include <ams_interfaces_v2.h>
#include <ams_atm_interfaces_v3.h>

#if defined (__cplusplus)
extern "C" {
#endif

/* Structure for interfacing between ams_basetraf_src	*/
/* and ams_atm_call_control.							*/
typedef struct
	{
	Packet* 				tracer_pkptr;
	List*					pvx_conn_hndl_lptr;
	AmsT_Neighbor_Data*		neighbor_data_ptr;
	AtmT_ATM_State*			atm_st_ptr;
	} AmsT_Basetraf_CC_Ptc_Mem;

/* Structure for interfacing between ams_basetraf_src	*/
/* and oms_basetraf_src.								*/
typedef struct
	{
	int		num_conversations;
	Packet* encap_pkptr;
	int		pk_dest_atm_addr;
	int		pk_agenda_conv_index;
	} AmsT_Basetraf_Oms_Ptc_Mem;

/* Structure for ATM-specific information of OmsT_Basetraf_Conversation_Info */
typedef struct
	{
	int 	dest_addr; 
	int 	aal_type; 
	int 	qos_class;
	Objid	vc_objid; /* The object id of the ATM VC on which the  */
					  /* the traffic is defined. Traffic defined   */
					  /* on a VC must be mapped to that VC, irres- */
					  /* pective of other criteria.                */
	} AtmT_Conversation_Info; 

/* Function to parse attributes and populate the ATM-specific info */
/* of OmsT_Basetraf_Conversation_Info.                             */
ATMC_EXPORT Boolean atm_basetraf_protocol_parse(void** protocol_info_ptr, Objid dest_objid, Objid bgutil_specs_objid, 
	Objid demand_objid, Boolean is_traffic_from_vc);

/* Function to write a warning log about traffic defined on VCs currently being ignored */
ATMC_EXPORT void ams_basetraf_traffic_on_vp_ignored (char* demand_name);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif /* ndef HDR_AMS_BASETRAF_H */
