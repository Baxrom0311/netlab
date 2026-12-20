/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/oms_buffer.h (16346 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * In the include closure of ip/ip_encap_v4.pr.c.
 */
/* oms_buffer.h: 	*/
/* Opnet Model Support package  - buffer sub-package. */

/* This describes a buffer pool data structure.	*/
/* The pool can have a dynamic number of actual	*/
/* buffers and subpools. All the buffers share	*/
/* the same storage space.  Each buffer can be 	*/
/* used to store 'elements' composed of N 'units*/
/* The pools and buffers have size limitations	*/
/* as to how many units and/or elements can be 	*/
/* stored.										*/

/* ODB tracing information enabled with label "oms_buffer" */

/****************************************/
/*       Copyright (c)  2001-2008		*/
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

/* Protect against multiple includes. 	*/
#ifndef	HDR_OMS_BUFFER_H
#define HDR_OMS_BUFFER_H

#ifndef OMSC_EXPORT
#  define OMSC_EXPORT
#endif

/* ---- (SECTION_INCLUDE) INCLUDE FILES ---- */

#include "opnet.h"

#if defined (__cplusplus)
extern "C" {
#endif

/* ---- (SECTION_SC) SYMBOLIC CONSTANTS ---- */

/* Unlimited amount of space in buffer		*/
#define OmsC_Buffer_Infinite		-1.0

/* Up to the limit specified for the pool	*/
#define OmsC_Buffer_Parent_Limit	-2.0

/* Head of the buffer for indexed access	*/
#define OmsC_Buffer_Position_Head	0
	
/* Indicates searched-for element not found	*/
#define OmsC_Buffer_Element_Not_Found	-1

/* ---- (SECTION_DT) DATA TYPES ---- */

/* Data structure representing a buffer pool or	a buffer is not public 	*/
/* These are forward declarations. Only oms_buffer.ex.c has the actual	*/
/* declaration of the type.  But since clients of oms_buffer only need	*/
/* to have pointers to something, this is fine.							*/ 
struct OmsT_Buffer_Pool;
struct OmsT_Buffer;
typedef struct OmsT_Buffer_Pool *		OmsT_Buffer_Pool_Handle;
typedef struct OmsT_Buffer *			OmsT_Buffer_Handle;

/* Status of buffer creation	*/
typedef enum OmsT_Buffer_Create
	{
	/* These values can be generated when creating a buffer pool or a buffer */
	OmsC_Buffer_Create_Success,
	OmsC_Buffer_Create_Invalid_Unit_Size,
	OmsC_Buffer_Create_Invalid_Element_Size,
	OmsC_Buffer_Create_Memory_Alloc_Failed,
	/* These values are only generated when creating a buffer pool */
	OmsC_Buffer_Create_Invalid_Size_Proc,
	/* These values are only generated when creating a buffer */
	OmsC_Buffer_Create_Invalid_Buffer_Pool,
	OmsC_Buffer_Create_Unit_Size_Too_Large,
	OmsC_Buffer_Create_Element_Size_Too_Large
	} OmsT_Buffer_Create;

/* Index of stat handle in provided array */
typedef enum OmsT_Buffer_Stat_Index
	{
	OmsC_Buffer_Stat_Overflows				= 0,
	OmsC_Buffer_Stat_Free_Size_Units 		= 1,
	OmsC_Buffer_Stat_Free_Size_Elements		= 2,
	OmsC_Buffer_Stat_Buffer_Size_Units		= 3,
	OmsC_Buffer_Stat_Buffer_Size_Elements	= 4,
	OmsC_Buffer_Stat_Incoming_Units			= 5,
	OmsC_Buffer_Stat_Incoming_Elements		= 6,
	OmsC_Buffer_Stat_Queuing_Delay			= 7,
    OmsC_Buffer_Stat_Queuing_Delay_Dev      = 8,        
	OmsC_Buffer_Stat_Number					= 9 /* must remain last */
	} OmsT_Buffer_Stat_Index;

typedef struct OmsT_Stathandle
	{
	Boolean		used;
	Stathandle	shandle;	/* Only meaningful if 'used' == OPC_TRUE	*/
	} OmsT_Stathandle;

typedef OmsT_Stathandle OmsT_Buffer_Stats [OmsC_Buffer_Stat_Number];

/* Return value of insertion criteria proc */
typedef enum OmsT_Buffer_Insert
	{
	OmsC_Buffer_Insert_Before,			/* insert new before existing	*/
	OmsC_Buffer_Insert_After,			/* insert new after existing	*/
	OmsC_Buffer_Insert_Continue,		/* keep testing.				*/
	OmsC_Buffer_Insert_Ignore_Element,	/* stop testing, do not insert	*/
	/* These two errors will be automatically checked by the package	*/
	/* But the check takes place after the invocation of the insert		*/
	/* proc so the insert proc can do the check itself if wanted.		*/
	OmsC_Buffer_Insert_Elements_Overflow,/* no more elements allowed	*/
	OmsC_Buffer_Insert_Units_Overflow	/* no more units allowed		*/
	} OmsT_Buffer_Insert;

/* Function used to allow elements to be inserted ahead of existing */
/* elements in the queue											*/
typedef OmsT_Buffer_Insert (*OmsT_Buffer_Insertion_Criteria_Proc)(
	OmsT_Buffer_Handle	buffer_handle,
	void * insert_element,		/* new element to add						*/
	void * existing_element, 	/* some element already in queue			*/
								/* this is OPC_NIL if the queue is empty 	*/
	double existing_queued,		/* when existing element was enqueued 		*/
	void * insert_data_ptr);	/* from oms_buffer_enqueue call				*/

/* Function used to get the multiplicative factor for increasing or         */
/* decreasing the number of elements of the buffer                          */
typedef int (*OmsT_Buffer_Elements_Factor_Proc) (void* element);

/* Possible return values from enqueuing element */
typedef enum OmsT_Buffer_Enqueue
	{
	OmsC_Buffer_Enqueue_Success,
	OmsC_Buffer_Enqueue_Units_Overflow,
	OmsC_Buffer_Enqueue_Elements_Overflow,
	OmsC_Buffer_Enqueue_Insert_Criteria_Ignore,
	OmsC_Buffer_Enqueue_Null_Element,
	OmsC_Buffer_Enqueue_Null_Handle,
	OmsC_Buffer_Enqueue_Memory_Alloc_Failed
	} OmsT_Buffer_Enqueue;

/* Function used to obtain the number of units in an element	*/
typedef double (*OmsT_Buffer_Element_Size_Proc)(void * element);

/* Function used to destroy elements while flushing a queue 	*/
typedef Boolean (*OmsT_Buffer_Element_Flush_Proc)(void * element, 
	double insertion_time, void * user_data_ptr);

/* Function used to destroy an element				*/
typedef void (*OmsT_Buffer_Element_Destroy_Proc)(void * element);

/* Function used to provide a string representation for ODB tracing */
/* The returned string should remain valid till the next invocation	*/
/* of the function.													*/
typedef const char * (*OmsT_Buffer_Element_Trace_Proc)(void * element);

/* ---- (SECTION_FP) FUNCTION PROTOTYPES ---- */

/* Create a buffer pool (initially empty of buffers) */
OMSC_EXPORT OmsT_Buffer_Pool_Handle	oms_buffer_pool_create (
	/* Maximum number (>0) or OmsC_Buffer_Infinite */
	double				max_units,	  
	double				max_elements, 

	OmsT_Buffer_Insertion_Criteria_Proc	insert_proc,
	
	/* Functions to appropriately manage elements */
	OmsT_Buffer_Element_Size_Proc 		size_proc,
	OmsT_Buffer_Element_Destroy_Proc	destroy_proc,
	OmsT_Buffer_Element_Trace_Proc		trace_proc,

	/* Set of statistic to manage */
	OmsT_Buffer_Stats *	buffer_stats,

	/* For tracing information. If not OPC_NIL, copied internally */
	const char *		buffer_pool_name, 
	const char *		element_singular_str, 
	const char * 		elements_plural_str,
	const char *		unit_singular_str, 
	const char * 		units_plural_st,

	void *				user_data_ptr,
	OmsT_Buffer_Create * status_ptr);
	
OMSC_EXPORT OmsT_Buffer_Pool_Handle oms_buffer_subpool_create (
	OmsT_Buffer_Pool_Handle pool_handle,

	/* Maximum number (>0) or OmsC_Buffer_Infinite */
	double 				max_units, 
	double 				max_elements,

	OmsT_Buffer_Insertion_Criteria_Proc insert_proc,
	OmsT_Buffer_Stats *	buffer_stat_array,
	/* For tracing information. If not OPC_NIL, copied internally 	*/
	const char *		buffer_pool_name,

	void * 				user_data_ptr, 
	OmsT_Buffer_Create * status_ptr);

/* Destroy a buffer pool	*/
/* Returns the data pointer set at creation time */
OMSC_EXPORT void *			oms_buffer_pool_destroy (
	OmsT_Buffer_Pool_Handle buffer_pool_handle);

/* Empty a buffer pool, checking each element with the provided function	*/
/* and removing based on the function's output.							*/
OMSC_EXPORT void			oms_buffer_pool_flush (
	OmsT_Buffer_Pool_Handle buffer_pool_handle,
	OmsT_Buffer_Element_Flush_Proc	flush_proc, 
	void * user_data_ptr);

/* Retrieve user data associated with buffer pool */
OMSC_EXPORT void *			oms_buffer_pool_user_data_get (
	OmsT_Buffer_Pool_Handle	buffer_pool_handle);

/* Set user data associated with buffer pool */
OMSC_EXPORT void 			oms_buffer_pool_user_data_set (
	OmsT_Buffer_Pool_Handle	buffer_pool_handle,
	void *					user_data_ptr);

/* Obtain number of subools in the pool */
OMSC_EXPORT int				oms_buffer_pool_num_subpools_get (
	OmsT_Buffer_Pool_Handle	buffer_pool_handle);

/* Retrieve Nth subpool from the pool */
OMSC_EXPORT OmsT_Buffer_Pool_Handle oms_buffer_pool_subpool_get (
	OmsT_Buffer_Pool_Handle buffer_pool_handle,
	int	subpool_index);

/* Obtain parent pool of the subpool, or OPC_NIL if none */
OMSC_EXPORT OmsT_Buffer_Pool_Handle	oms_buffer_pool_parent_pool_get (
	OmsT_Buffer_Pool_Handle buffer_pool_handle);

/* Obtain number of buffers in the pool */
/* NOTE: This number does NOT include buffers in subpools */
OMSC_EXPORT int				oms_buffer_pool_num_buffers_get (
	OmsT_Buffer_Pool_Handle	buffer_pool_handle);

/* Retrieve Nth buffer from the pool */
OMSC_EXPORT OmsT_Buffer_Handle oms_buffer_pool_buffer_get (
	OmsT_Buffer_Pool_Handle buffer_pool_handle,
	int	buffer_index);

/* Obtain current number of elements in buffer pool */
OMSC_EXPORT double			oms_buffer_pool_num_elements_get (
	OmsT_Buffer_Pool_Handle buffer_pool_handle);

/* Obtain available number of element slots in buffer pool */
/* Returns OmsC_Buffer_Infinite or positive number	 	 */
OMSC_EXPORT double			oms_buffer_pool_free_elements_get (
	OmsT_Buffer_Pool_Handle buffer_pool_handle);

/* Obtain maximum capacity based on creation specs	*/
/* Note that num+free <= max since several pools	*/
/* might be sharing the same space.					*/
OMSC_EXPORT double			oms_buffer_pool_max_elements_get (
	OmsT_Buffer_Pool_Handle buffer_pool_handle);

/* Obtain current number of units in buffer pool */
OMSC_EXPORT double			oms_buffer_pool_num_units_get (
	OmsT_Buffer_Pool_Handle buffer_pool_handle);

/* Obtain available number of units in buffer pool	*/
/* Returns OmsC_Buffer_Infinite or positive number	*/
OMSC_EXPORT double			oms_buffer_pool_free_units_get (
	OmsT_Buffer_Pool_Handle buffer_pool_handle);

/* Obtain maximum capacity based on creation specs	*/
/* Note that num+free <= max since several pools	*/
/* might be sharing the same space.					*/
OMSC_EXPORT double			oms_buffer_pool_max_units_get (
	OmsT_Buffer_Pool_Handle buffer_pool_handle);

/* Set/reset one of the statistic handles associated	*/
/* with the pool.										*/
OMSC_EXPORT void			oms_buffer_pool_statistic_set (
	OmsT_Buffer_Pool_Handle	buffer_pool_handle,
	OmsT_Buffer_Stat_Index	statistic_index,
	Stathandle *			statistic_handle_ptr); /* OPC_NIL to reset */

/* Obtain one of the statistic handles associated with the pool */
OMSC_EXPORT Boolean			oms_buffer_pool_statistic_get (
	OmsT_Buffer_Pool_Handle	buffer_pool_handle,
	OmsT_Buffer_Stat_Index	statistic_index,
	Stathandle *			statistic_handle_ptr);

/* Generate ODB detailed report on the specified pool */
OMSC_EXPORT void			oms_buffer_pool_report (
	OmsT_Buffer_Pool_Handle	buffer_pool_handle,
	const char *			header_str);	/* ignored if OPC_NIL */

/* Create a buffer	*/
OMSC_EXPORT OmsT_Buffer_Handle	oms_buffer_create (
	OmsT_Buffer_Pool_Handle	buffer_pool,
	/* Maximum number (>0) or OmsC_Buffer_Infinite */
	double				 max_units, 
	double				 max_elements,
	OmsT_Buffer_Insertion_Criteria_Proc	insert_proc,
	OmsT_Buffer_Stats *  buffer_stats,
	/* For tracing information. If not OPC_NIL, copied internally */
	const char *		 buffer_name, 
	void *				 user_data_ptr,
	OmsT_Buffer_Create * status_ptr,
	OmsT_Buffer_Elements_Factor_Proc elements_factor_proc_v);

/* Special routine to indicate use of buffer pool criteria proc	*/
/* when creating a new buffer.									*/
OMSC_EXPORT OmsT_Buffer_Insert oms_buffer_pool_criteria_proc (
	OmsT_Buffer_Handle buffer_handle, 
	void * insert_element, void * existing_element, 
	double existing_enqueued, void * data_ptr);

/* Destroy a buffer	*/
/* Returns the data pointer set at creation time */
OMSC_EXPORT void *			oms_buffer_destroy (
	OmsT_Buffer_Handle 	buffer_handle);

/* Retrieve user data associated with buffer */
OMSC_EXPORT void *			oms_buffer_user_data_get (
	OmsT_Buffer_Handle 	buffer_handle);

/* Set user data associated with buffer */
OMSC_EXPORT void 			oms_buffer_user_data_set (
	OmsT_Buffer_Handle 	buffer_handle,
	void *				user_data_ptr);

/* Obtain pool containing a given buffer */
OMSC_EXPORT OmsT_Buffer_Pool_Handle oms_buffer_pool_get (
	OmsT_Buffer_Handle 	buffer_handle);

/* Attempt to enqueue an element */
/* Returns appropriate value to indicate result	*/
OMSC_EXPORT OmsT_Buffer_Enqueue	oms_buffer_enqueue (
	OmsT_Buffer_Handle 	buffer_handle, 
	void * 				element, 
	void * 				insert_data_ptr, /* Passed to insertion criteria proc	*/
	double				pkt_enqueue_time);

/* Returns address of element 'index' positions from the head*/
/* of the buffer but while leaving the element in the buffer.*/
/* Returns OPC_NIL if empty, otherwise the element ptr and 	*/
/* fill in the element insertion time.						*/
OMSC_EXPORT void *			oms_buffer_access (
	OmsT_Buffer_Handle 	buffer_handle,
	int					index,
	double *			insertion_time_ptr);

/* Remove element 'index' positions from the head of the buffer. */
/* Returns OPC_NIL if empty (e.g., index >= # elements) 			*/
OMSC_EXPORT void *			oms_buffer_dequeue (
	OmsT_Buffer_Handle 	buffer_handle,
	int					index,
	double				pkt_dequeue_time);

/* Search for the matching element in the buffer, returning the		*/
/* position in the buffer and the element insertion time.			*/
/* Returns OmsC_Buffer_Element_Not_Found if the element is not found	*/
OMSC_EXPORT int				oms_buffer_element_find (
	OmsT_Buffer_Handle	buffer_handle,
	void *				element,
	double *			insertion_time_ptr);

/* Obtain parent pool of the buffer, or OPC_NIL if none */
OMSC_EXPORT OmsT_Buffer_Pool_Handle	oms_buffer_parent_pool_get (
	OmsT_Buffer_Handle buffer_handle);

/* Checks if buffer is empty */
OMSC_EXPORT Boolean			oms_buffer_is_empty (
	OmsT_Buffer_Handle 	buffer_handle);

/* Obtain current number of elements in buffer */
OMSC_EXPORT double			oms_buffer_num_elements_get (
	OmsT_Buffer_Handle 	buffer_handle);

/* Obtain available number of element slots in buffer */
/* Returns OmsC_Buffer_Infinite or positive number	 */
OMSC_EXPORT double			oms_buffer_free_elements_get (
	OmsT_Buffer_Handle 	buffer_handle);

/* Obtain maximum capacity based on creation specs	*/
/* Note that num+free <= max since several buffers	*/
/* might be sharing the same space.					*/
OMSC_EXPORT double			oms_buffer_max_elements_get (
	OmsT_Buffer_Handle buffer_handle);

/* Obtain current number of units in buffer */
OMSC_EXPORT double			oms_buffer_num_units_get (
	OmsT_Buffer_Handle 	buffer_handle);

/* Obtain available number of units in buffer 		*/
/* Returns OmsC_Buffer_Infinite or positive number	*/
OMSC_EXPORT double			oms_buffer_free_units_get (
	OmsT_Buffer_Handle 	buffer_handle);

/* Obtain maximum capacity based on creation specs	*/
/* Note that num+free <= max since several buffers	*/
/* might be sharing the same space.					*/
OMSC_EXPORT double			oms_buffer_max_units_get (
	OmsT_Buffer_Handle buffer_handle);

/* Empty a buffer, checking each element with the provided function	*/
/* and removing based on the function's output.						*/
OMSC_EXPORT void			oms_buffer_flush (
	OmsT_Buffer_Handle 	buffer_handle,
	OmsT_Buffer_Element_Flush_Proc	flush_proc, 
	void * 				user_data_ptr);

/* Get one of the statistic handles associated	*/
/* with the buffer.								*/
OMSC_EXPORT Boolean			oms_buffer_statistic_get (
	OmsT_Buffer_Handle		buffer_handle,
	OmsT_Buffer_Stat_Index	statistic_index,
	Stathandle *			statistic_handle_ptr);

/* Set/reset one of the statistic handles associated	*/
/* with the buffer.										*/
OMSC_EXPORT void			oms_buffer_statistic_set (
	OmsT_Buffer_Handle		buffer_handle,
	OmsT_Buffer_Stat_Index	statistic_index,
	Stathandle *			statistic_handle_ptr); /* OPC_NIL to reset */

/* Generate ODB detailed report on the specified buffer */
OMSC_EXPORT void			oms_buffer_report (
	OmsT_Buffer_Handle	buffer_handle,
	const char *			header_str);	/* ignored if OPC_NIL */

/* Attempt to enqueue an element in a particular location */
/* Returns appropriate value to indicate result	*/
OMSC_EXPORT OmsT_Buffer_Enqueue	oms_buffer_enqueue_with_index (
	OmsT_Buffer_Handle 	buffer_handle, 
	void * 				element, 
	void * 				insert_data_ptr, /* Passed to insertion criteria proc	*/
	double				pkt_enqueue_time,
	int					insert_pos);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* End if for protection against multiple includes. */
#endif


