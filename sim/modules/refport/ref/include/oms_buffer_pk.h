/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/oms_buffer_pk.h (5534 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_encap_v4.pr.c.
 */
/* oms_buffer_pk.h: 	*/
/* Opnet Model Support package  - buffer sub-package. 	*/
/* Specialized version for packets of bytes				*/

/****************************************/
/*  	  Copyright (c)  2001-2008		*/
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef	HDR_OMS_BUFFER_PK_H
#define HDR_OMS_BUFFER_PK_H

#ifndef OMSC_EXPORT
#  define OMSC_EXPORT
#endif

/* ---- (SECTION_INCLUDE) INCLUDE FILES ---- */

#include "oms_buffer.h"

#if defined (__cplusplus)
extern "C" {
#endif

/* ---- (SECTION_SC) SYMBOLIC CONSTANTS ---- */

/* Redefine various error values for clarity (using Packet/Byte) */
#define OmsC_Buffer_Packet_Not_Found	OmsC_Buffer_Element_Not_Found

#define OmsC_Buffer_Create_Invalid_Byte_Size	OmsC_Buffer_Create_Invalid_Unit_Size
#define OmsC_Buffer_Create_Invalid_Packet_Size	OmsC_Buffer_Create_Invalid_Element_Size
#define OmsC_Buffer_Create_Byte_Size_Too_Large	OmsC_Buffer_Create_Unit_Size_Too_Large
#define OmsC_Buffer_Create_Packet_Size_Too_Large	Omsc_Buffer_Create_Element_Size_Too_Large

#define OmsC_Buffer_Insert_Ignore_Packet		OmsC_Buffer_Insert_Ignore_Element

#define OmsC_Buffer_Enqueue_Bytes_Overflow	OmsC_Buffer_Enqueue_Units_Overflow
#define OmsC_Buffer_Enqueue_Packets_Overflow	OmsC_Buffer_Enqueue_Elements_Overflow
#define OmsC_Buffer_Enqueue_Null_Packet		OmsC_Buffer_Enqueue_Null_Element

#define OmsC_Buffer_Stat_Free_Size_Bytes 	 OmsC_Buffer_Stat_Free_Size_Units
#define OmsC_Buffer_Stat_Free_Size_Packets	 OmsC_Buffer_Stat_Free_Size_Elements
#define OmsC_Buffer_Stat_Buffer_Size_Bytes	 OmsC_Buffer_Stat_Buffer_Size_Units
#define OmsC_Buffer_Stat_Buffer_Size_Packets OmsC_Buffer_Stat_Buffer_Size_Elements
#define OmsC_Buffer_Stat_Incoming_Bytes		 OmsC_Buffer_Stat_Incoming_Units
#define OmsC_Buffer_Stat_Incoming_Packets	 OmsC_Buffer_Stat_Incoming_Elements

/* ---- (SECTION_DT) DATA TYPES ---- */

/* ---- (SECTION_FP) FUNCTION PROTOTYPES ---- */

/* The following are simply redefinition of the underlying	*/
/* oms_buffer functions for simplicity and/or clarity in	*/
/* the context of packets and bytes.						*/

/* Create a buffer pool (initially empty of buffers) for packets */
OMSC_EXPORT OmsT_Buffer_Pool_Handle	oms_buffer_pk_pool_create (
	double	max_bytes,	  /* Maximum number or OmsC_Buffer_Infinite */
	double	max_packets,  /* Maximum number or OmsC_Buffer_Infinite */
	OmsT_Buffer_Insertion_Criteria_Proc	insert_proc,
	OmsT_Buffer_Stats *	 buffer_stats,
	const char *		 buffer_name,
	void *				 user_data_ptr,
	OmsT_Buffer_Create * status_ptr);

/* Create a buffer sub-pool for packets */	
OMSC_EXPORT OmsT_Buffer_Pool_Handle	
oms_buffer_pk_subpool_create (
	OmsT_Buffer_Pool_Handle parent_pool_ptr,
	double	max_bytes_v,   /* Maximum number or OmsC_Buffer_Infinite */
	double	max_packets_v, /* Maximum number or OmsC_Buffer_Infinite */
	OmsT_Buffer_Insertion_Criteria_Proc	insert_proc_v,
	OmsT_Buffer_Stats *	 buffer_stat_array,
	const char *		 buffer_name_str,
	void *				 user_data_ptr_v,
	OmsT_Buffer_Create * status_ptr);

/* Obtain current number of packets in buffer pool */
#define oms_buffer_pool_num_packets_get oms_buffer_pool_num_elements_get

/* Obtain available number of packet slots in buffer pool */
/* Returns OmsC_Buffer_Infinite or positive number	 	 */
#define oms_buffer_pool_free_packets_get oms_buffer_pool_free_elements_get

#define oms_buffer_pool_max_packets_get oms_buffer_pool_max_elements_get

/* Obtain current number of bytes in buffer pool */
#define oms_buffer_pool_num_bytes_get oms_buffer_pool_num_units_get

/* Obtain available number of bytes in buffer pool	*/
/* Returns OmsC_Buffer_Infinite or positive number	*/
#define oms_buffer_pool_free_bytes_get oms_buffer_pool_free_units_get

#define oms_buffer_pool_max_bytes_get oms_buffer_pool_max_units_get

#define oms_buffer_pk_create oms_buffer_create

#define oms_buffer_pk_access (Packet *)oms_buffer_access

#define oms_buffer_pk_dequeue (Packet *)oms_buffer_dequeue

/* Search for the matching packet in the buffer, returning the		*/
/* position in the buffer and the packet insertion time.			*/
/* Returns OmsC_Buffer_Packet_Not_Found if the packet is not found	*/
#define oms_buffer_packet_find oms_buffer_element_find 

/* Obtain current number of packets in buffer */
#define oms_buffer_num_packets_get oms_buffer_num_elements_get

/* Obtain available number of packet slots in buffer */
/* Returns OmsC_Buffer_Infinite or positive number	 */
#define oms_buffer_free_packets_get oms_buffer_free_elements_get

/* Obtain maximum capacity based on creation specs	*/
/* Note that num+free <= max since several buffers	*/
/* might be sharing the same space.					*/
#define oms_buffer_max_packets_get oms_buffer_max_elements_get

/* Obtain current number of bytes in buffer */
#define oms_buffer_num_bytes_get oms_buffer_num_units_get

/* Obtain available number of bytes in buffer 		*/
/* Returns OmsC_Buffer_Infinite or positive number	*/
#define oms_buffer_free_bytes_get oms_buffer_free_units_get

/* Obtain maximum capacity based on creation specs	*/
/* Note that num+free <= max since several buffers	*/
/* might be sharing the same space.					*/
#define oms_buffer_max_bytes_get oms_buffer_max_units_get

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif

