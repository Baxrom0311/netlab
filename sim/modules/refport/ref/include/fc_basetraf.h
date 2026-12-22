/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/fc_basetraf.h (1648 bytes, 60 lines). Not our work. Used under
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

#ifndef HDR_FC_BASETRAF_H
#define HDR_FC_BASETRAF_H

/** fc_basetraf.h	     									**/
/** Structures and definitions for interfacing FC to    	**/
/** oms_basetraf_src process model.							**/

#include <stdlib.h>
#include <string.h>
#include <fc.h>
#include <fc_supp.h>
#include <oms_basetraf_ext.h>

#if defined (__cplusplus)
extern "C" {
#endif

/* Structure for interfacing between ams_basetraf_src	*/
/* and oms_basetraf_src.								*/
typedef struct
	{
	Packet*           encap_pkptr;
	FcT_Port_Address* pk_dest_fc_addr_ptr;
	char*             pk_dest_tpal_addr;
	int		          pk_agenda_conv_index;
	FcT_Port_Address* port_addr_ptr;
	int               qos_class;
	} FcT_Basetraf_Ptc_Mem;
	
/* Structure for FC-specific information of OmsT_Basetraf_Conversation_Info */
typedef struct
	{
	FcT_Port_Address* dest_addr_ptr;  
    char*             dest_tpal_addr;
	int               qos_class;
	} FcT_Conversation_Info; 
	
/* function to parse attributes and populate the FC-specific info  */
/* of OmsT_Basetraf_Conversation_Info.                             */
	
Boolean fc_basetraf_protocol_parse(void** protocol_info_ptr, Objid dest_objid, Objid bgutil_specs_objid, Objid demand_objid);
	

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif /* ndef HDR_FC_BASETRAF_H */



