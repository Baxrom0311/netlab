/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/oms_buffer_bgutil.h (12573 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_support.ex.c and ip/ip_rte_support.ex.c.
 */
/* oms_buffer_bgutil.h: 	*/
/* Opnet Model Support package  - buffer sub-package. 	*/
/* Specialized version for packets of bytes	and also	*/
/* aware of background utilization.						*/

/****************************************/
/*  	  Copyright (c)  2001-2008		*/
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef	HDR_OMS_BUFFER_BGUTIL_H
#define HDR_OMS_BUFFER_BGUTIL_H

#ifndef OMSC_EXPORT
#  define OMSC_EXPORT
#endif

/* ---- (SECTION_INCLUDE) INCLUDE FILES ---- */

#include "oms_buffer.h"
#include "oms_buffer_pk.h"

#if defined (__cplusplus)
extern "C" {
#endif

/* ---- (SECTION_SC) SYMBOLIC CONSTANTS ---- */

/* ---- (SECTION_DT) DATA TYPES ---- */

/* The bgutil management requires additional work for the buffer	*/
/* One should not be able to use a bgutl buffer directly where a	*/
/* generic oms_buffer is expected without getting a compiler error	*/
struct OmsT_Buffer_Bgutil;
struct OmsT_Buffer_Bgutil_Pool;
typedef struct OmsT_Buffer_Bgutil *	OmsT_Buffer_Bgutil_Handle;
typedef struct OmsT_Buffer_Bgutil_Pool * OmsT_Buffer_Bgutil_Pool_Handle;

/* ---- (SECTION_FP) FUNCTION PROTOTYPES ---- */

/* Create a buffer pool (initially empty of buffers) for packets */
OMSC_EXPORT OmsT_Buffer_Bgutil_Pool_Handle	oms_buffer_bgutil_pool_create (
	double	max_bytes,	  /* Maximum number or OmsC_Buffer_Infinite */
	double	max_packets,  /* Maximum number or OmsC_Buffer_Infinite */
	OmsT_Buffer_Stats *	 buffer_stats,
	const char *		 buffer_name,
	void *				 user_data_ptr,
	OmsT_Buffer_Create * status_ptr);


OMSC_EXPORT OmsT_Buffer_Bgutil_Pool_Handle oms_buffer_bgutil_subpool_create (
	OmsT_Buffer_Bgutil_Pool_Handle pk_pool_handle,

	/* Maximum number (>0) or OmsC_Buffer_Infinite */
	double 				max_bytes, 
	double 				max_packets,

	OmsT_Buffer_Stats *	buffer_stat_array,
	/* For tracing information. If not OPC_NIL, copied internally 	*/
	const char *		buffer_pool_name,

	void * 				user_data_ptr, 
	OmsT_Buffer_Create * status_ptr);

/* Destroy a buffer pool	*/
/* Returns the data pointer set at creation time */
OMSC_EXPORT void *			oms_buffer_bgutil_pool_destroy (
	OmsT_Buffer_Bgutil_Pool_Handle buffer_bgutil_pool_handle);

/* Retrieve user data associated with buffer pool */
#define oms_buffer_bgutil_pool_user_data_get(buffer_bgutil_pool_handle) \
	oms_buffer_pool_user_data_get ((OmsT_Buffer_Pool_Handle)buffer_bgutil_pool_handle)

/* Set user data associated with buffer pool */
#define oms_buffer_bgutil_pool_user_data_set(buffer_bgutil_pool_handle, user_data_ptr)\
	oms_buffer_pool_user_data_set (\
		(OmsT_Buffer_Pool_Handle)buffer_bgutil_pool_handle, user_data_ptr)

/* Obtain number of subools in the pool */
#define oms_buffer_bgutil_pool_num_subpools_get(buffer_bgutil_pool_handle) \
	oms_buffer_pool_num_subpools_get ((OmsT_Buffer_Pool_Handle)buffer_bgutil_pool_handle)

/* Retrieve Nth subpool from the pool */
#define oms_buffer_bgutil_pool_subpool_get(buffer_bgutil_pool_handle, subpool_idx) \
	(OmsT_Buffer_Bgutil_Pool_Handle)oms_buffer_pool_subpool_get (	\
		(OmsT_Buffer_Pool_Handle)buffer_bgutil_pool_handle, subpool_idx)

/* Obtain parent pool of the subpool, or OPC_NIL if none */
#define oms_buffer_bgutil_pool_parent_pool_get(buffer_bgutil_pool_handle) \
	(OmsT_Buffer_Bgutil_Pool_Handle)oms_buffer_pool_parent_pool_get(\
		(OmsT_Buffer_Pool_Handle)buffer_bgutil_pool_handle)																	
/* Obtain number of buffers in the pool */
#define oms_buffer_bgutil_pool_num_buffers_get(buffer_bgutil_pool_handle) \
	oms_buffer_pool_num_buffers_get ((OmsT_Buffer_Pool_Handle)buffer_bgutil_pool_handle)

/* Retrieve Nth buffer from the pool */
#define oms_buffer_bgutil_pool_buffer_get(buffer_bgutil_pool_handle, buffer_idx) \
	(OmsT_Buffer_Bgutil_Handle)oms_buffer_pool_buffer_get ( \
		(OmsT_Buffer_Pool_Handle)buffer_bgutil_pool_handle, buffer_idx)

/* Obtain current number of elements in buffer pool */
OMSC_EXPORT double			oms_buffer_bgutil_pool_num_packets_get (
	OmsT_Buffer_Bgutil_Pool_Handle 	buffer_bgutil_pool_handle,
	double *						bgutil_packets_ptr);

/* Obtain available number of element slots in buffer pool */
/* Returns OmsC_Buffer_Infinite or positive number	 	 */
OMSC_EXPORT double			oms_buffer_bgutil_pool_free_packets_get (
	OmsT_Buffer_Bgutil_Pool_Handle buffer_bgutil_pool_handle);

/* Obtain maximum capacity based on creation specs	*/
/* Note that num+free <= max since several pools	*/
/* might be sharing the same space.					*/
#define oms_buffer_bgutil_pool_max_packets_get(buffer_bgutil_pool_handle) \
	oms_buffer_pool_max_units_get ((OmsT_Buffer_Pool_Handle)buffer_bgutil_pool_handle)

/* Obtain current number of units in buffer pool */
OMSC_EXPORT double			oms_buffer_bgutil_pool_num_bytes_get (
	OmsT_Buffer_Bgutil_Pool_Handle  buffer_bgutil_pool_handle,
	double *						bgutil_bytes_ptr);

/* Obtain available number of units in buffer pool	*/
/* Returns OmsC_Buffer_Infinite or positive number	*/
OMSC_EXPORT double			oms_buffer_bgutil_pool_free_bytes_get (
	OmsT_Buffer_Bgutil_Pool_Handle buffer_bgutil_pool_handle);

/* Obtain maximum capacity based on creation specs	*/
/* Note that num+free <= max since several pools	*/
/* might be sharing the same space.					*/
#define oms_buffer_bgutil_pool_max_bytes_get(buffer_bgutil_pool_handle) \
	oms_buffer_pool_max_units_get ((OmsT_Buffer_Pool_Handle)buffer_bgutil_pool_handle)

/* Set/reset one of the statistic handles associated	*/
/* with the pool.										*/
#define oms_buffer_bgutil_pool_statistic_set(buffer_bgutil_pool_hndl, stat_idx, stat_hdl_ptr) \
	oms_buffer_pool_statistic_set ((OmsT_Buffer_Pool_Handle)buffer_bgutil_pool_hndl, \
		stat_idx, stat_hdl_ptr)

/* Obtain one of the statistic handles associated with the pool */
#define oms_buffer_bgutil_pool_statistic_get(buffer_bgutil_pool_hndl, stat_idx, stat_hdl_ptr) \
	oms_buffer_pool_statistic_get ((OmsT_Buffer_Pool_Handle)buffer_bgutil_pool_hndl, \
		stat_idx, stat_hdl_ptr)

/* Generate ODB detailed report on the specified pool */
OMSC_EXPORT void			oms_buffer_bgutil_pool_report (
	OmsT_Buffer_Bgutil_Pool_Handle	buffer_bgutil_pool_handle,
	const char *			header_str);	/* ignored if OPC_NIL */

/* Create a buffer	*/
OMSC_EXPORT OmsT_Buffer_Bgutil_Handle	oms_buffer_bgutil_create (
	OmsT_Buffer_Bgutil_Pool_Handle	buffer_pool,
	/* Maximum number (>0) or OmsC_Buffer_Infinite */
	double				 max_packets, 
	double				 max_bytes,
	Boolean				 use_bgutil,
	double				 average_bgutil_rate,
	Boolean				 packets_per_second,
	OmsT_Buffer_Stats *  buffer_stats,
	/* For tracing information. If not OPC_NIL, copied internally */
	const char *		 buffer_name, 
	void *				 user_data_ptr,
	OmsT_Buffer_Create * status_ptr);

/* Destroy a buffer	*/
/* Returns the data pointer set at creation time */
OMSC_EXPORT void *			oms_buffer_bgutil_destroy (
	OmsT_Buffer_Bgutil_Handle 	buffer_bgutil_handle);

/* Retrieve user data associated with buffer */
#define oms_buffer_bgutil_user_data_get(buffer_bgutil_handle) \
	oms_buffer_user_data_get((OmsT_Buffer_Handle)buffer_bgutil_handle)

/* Set user data associated with buffer */
#define oms_buffer_bgutil_user_data_set(buffer_bgutil_handle, user_data_ptr) \
	oms_buffer_user_data_set ((OmsT_Buffer_Handle)buffer_bgutil_handle, user_data_ptr)

/* Obtain pool containing a given buffer */
#define oms_buffer_bgutil_pool_get(buffer_bgutil_handle) \
	(OmsT_Buffer_Bgutil_Pool_Handle)oms_buffer_pool_get ((OmsT_Buffer_Handle)buffer_bgutil_handle)

/* Attempt to enqueue an element */
/* Returns appropriate value to indicate result	*/
OMSC_EXPORT OmsT_Buffer_Enqueue	oms_buffer_bgutil_enqueue (
	OmsT_Buffer_Bgutil_Handle 	buffer_bgutil_handle, 
	Packet * 					packet);

/* Returns address of element 'index' positions from the head	*/
/* of the buffer but while leaving the element in the buffer.	*/
/* Returns OPC_NIL if empty, otherwise the element ptr and 		*/
/* fill in the packet insertion time and the number of bgutil	*/
/* bytes and packets in front of the explicit packet.			*/
/* The last 3 pointer can be OPC_NIL in which case no values	*/
/* will be filled in.											*/
OMSC_EXPORT Packet *		oms_buffer_bgutil_access (
	OmsT_Buffer_Bgutil_Handle 	buffer_pk_handle,
	int						index,
	double *				insertion_time_ptr,
	double *				bgutil_bytes_ptr,
	double *				bgutil_packets_ptr,
	double *                bgutil_delay_ptr);

/* Remove element 'index' positions from the head of the buffer. */
/* Returns OPC_NIL if empty (e.g., index >= # elements) 		*/
OMSC_EXPORT Packet *		oms_buffer_bgutil_dequeue (
	OmsT_Buffer_Bgutil_Handle 	buffer_bgutil_handle);

/* Remove 'bgutil_packets' or 'bgutil_bytes' from the bgutil		*/
/* in front of the explicit packet at the head of the queue.		*/
/* If no explicit packets are present, remove from overall bgutil	*/
/* bgutil_packets or bgutil_bytes can be 0, in which case the 		*/
/* amount of bgutil being removed is based on the other value 		*/
OMSC_EXPORT void			oms_buffer_bgutil_head_trim (
	OmsT_Buffer_Bgutil_Handle	buffer_bgutil_handle,
	double						bgutil_packets,
	double						bgutil_bytes);

/* Search for the matching packet in the buffer, returning the		*/
/* position in the buffer and the packet insertion time.			*/
/* Returns OmsC_Buffer_Element_Not_Found if the packet is not found	*/
OMSC_EXPORT int				oms_buffer_bgutil_packet_find (
	OmsT_Buffer_Bgutil_Handle	buffer_bgutil_handle,
	Packet *					pkptr);

/* Control outgoing flow of bgutil */
OMSC_EXPORT void			oms_buffer_bgutil_outgoing_flow_control (
	OmsT_Buffer_Bgutil_Handle	buffer_bgutil_handle,
	Boolean						allow_flow);

/* Obtain parent pool of the buffer, or OPC_NIL if none */
#define oms_buffer_bgutil_parent_pool_get(buffer_bgutil_handle) \
	(OmsT_Buffer_Bgutil_Pool_Handle)oms_buffer_parent_pool_get((OmsT_Buffer_Handle)buffer_bgutil_handle)

/* Checks if buffer is empty */
OMSC_EXPORT Boolean			oms_buffer_bgutil_is_empty (
	OmsT_Buffer_Bgutil_Handle 	buffer_bgutil_handle);

/* Return current number of explicit packets in buffer 	*/
/* and (optionall if bgutil_packets_ptr != OPC_NIL) the	*/
/* number of bgutil packets.							*/
OMSC_EXPORT double			oms_buffer_bgutil_num_packets_get (
	OmsT_Buffer_Bgutil_Handle 	buffer_bgutil_handle,
	double *					bgutil_packets_ptr);

/* Obtain available number of packet slots in buffer */
/* Returns OmsC_Buffer_Infinite or positive number	 */
OMSC_EXPORT double			oms_buffer_bgutil_free_packets_get (
	OmsT_Buffer_Bgutil_Handle 	buffer_bgutil_handle);

/* Obtain maximum capacity based on creation specs	*/
/* Note that num+free <= max since several buffers	*/
/* might be sharing the same space.					*/
#define oms_buffer_bgutil_max_packets_get(buffer_bgutil_handle) \
	oms_buffer_max_elements_get ((OmsT_Buffer_Handle)buffer_bgutil_handle)

/* Return current number of bytes in buffer 		*/
/* and (optionally if bgutil_bytes_ptr != OPC_NIL)	*/
/* the number of bgutil bytes.						*/
OMSC_EXPORT double			oms_buffer_bgutil_num_bytes_get (
	OmsT_Buffer_Bgutil_Handle 	buffer_bgutil_handle,
	double *					bgutil_bytes_ptr);

/* Obtain available number of bytes in buffer 		*/
/* Returns OmsC_Buffer_Infinite or positive number	*/
OMSC_EXPORT double			oms_buffer_bgutil_free_bytes_get (
	OmsT_Buffer_Bgutil_Handle 	buffer_bgutil_handle);

/* Obtain maximum capacity based on creation specs	*/
/* Note that num+free <= max since several buffers	*/
/* might be sharing the same space.					*/
#define oms_buffer_bgutil_max_bytes_get(buffer_bgutil_handle)	\
	oms_buffer_max_units_get ((OmsT_Buffer_Handle)buffer_bgutil_handle)

/* Get one of the statistic handles associated	*/
/* with the buffer.								*/
#define oms_buffer_bgutil_statistic_get(buffer_bgutil_handle, stat_idx, stat_handle_ptr) \
	oms_buffer_statistic_get((OmsT_Buffer_Handle)buffer_bgutil_handle, stat_idx, stat_handle_ptr)

/* Set/reset one of the statistic handles associated	*/
/* with the buffer.										*/
#define oms_buffer_bgutil_statistic_set(buffer_bgutil_handle,stat_idx, stat_handle_ptr) \
	oms_buffer_statistic_set ((OmsT_Buffer_Handle)buffer_bgutil_handle, stat_idx, stat_handle_ptr)

/* Generate ODB detailed report on the specified buffer */
OMSC_EXPORT void			oms_buffer_bgutil_report (
	OmsT_Buffer_Bgutil_Handle	buffer_bgutil_handle,
	const char *			header_str);	/* ignored if OPC_NIL */

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif


