/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/oms_tan.h (2413 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_encap_v4.pr.c.
 */
/* oms_tan.h: 						*/
/* Opnet Model Support package		*/
/* Topology Analysis sub-package.	*/

/****************************************/
/*  	Copyright (c) 1987-2008		*/
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

#ifndef _OMS_TAN_H_INCL_
#define _OMS_TAN_H_INCL_

/* ---- (SECTION_INCLUDE) INCLUDE FILES ---- */

#include <ip_addr_v4.h>

#if defined (__cplusplus)
extern "C" {
#endif

/* ---- (SECTION_SC) SYMBOLIC CONSTANTS ---- */

/* Symbol for export	*/
#ifndef OMSC_EXPORT
#define OMSC_EXPORT
#endif

#define OMSC_TAN_STRM_INVALID		-1
#define OMSC_HNAME_MAX_LEN          1024
#define OMSC_OBJNAME_MAX_LEN        256

/* ---- (SECTION_SD) DATA TYPES ---- */


/* ---- (SECTION_FP) FUNCTION PROTOTYPES ---- */

OMSC_EXPORT Compcode
oms_tan_neighbor_streams_find (Objid module_objid, Objid neighbor_objid,
	int* in_strm_ptr, int* out_strm_ptr);

OMSC_EXPORT Compcode
oms_tan_destination_info_obtain (Objid module_objid, int src_strm_index, 
	Objid* dest_objid_ptr, int* dest_strm_index_ptr);
   
OMSC_EXPORT Objid
oms_tan_connected_link_objid_obtain (Objid module_objid, int src_strm_index);

OMSC_EXPORT void
oms_tan_hname_get (Objid node_objid, char* node_hname);

OMSC_EXPORT Boolean
oms_tan_primary_model_dir_name_get (char* model_dir_path);

OMSC_EXPORT void
oms_tan_dotted_hname_to_underscores (char* hname);

OMSC_EXPORT void
oms_tan_dashed_hname_to_underscores (char* hname);

OMSC_EXPORT Boolean
oms_tan_name_is_hierarchical (const char* object_name_value);

/* Old API had mispelled name! */
#define oms_tan_name_is_heirachical	oms_tan_name_is_hierarchical

OMSC_EXPORT Objid
oms_tan_objid_from_hname_get (Objid subnet_id, int object_type, const char* object_name);

OMSC_EXPORT Boolean
oms_tan_name_is_ip_mcast_addr (const char* name_str);

OMSC_EXPORT char*
oms_tan_common_subnet_name_get ();

OMSC_EXPORT int
oms_tan_common_subnet_name_length_get ();

OMSC_EXPORT void
oms_tan_common_subnet_name_remove (char* name, char* short_name);

OMSC_EXPORT Boolean
oms_tan_is_subnet_name_unique (const char* subnet_name);	

OMSC_EXPORT Objid
oms_tan_top_level_attribute_objid_get (Objid attr_objid);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif


#endif /* _OMS_TAN_H_INCL_ */
