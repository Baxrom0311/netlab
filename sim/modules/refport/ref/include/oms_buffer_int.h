/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/include/oms_buffer_int.h (4328 bytes). Not our work. Used under the
 * permission recorded in sim/CONTRACT.md. The only change is this header.
 * Included by utilities/oms/oms_buffer.ex.c.
 */
/* Opnet Model Support package	*/
/* Buffer sub-package			*/

/* Internal definitions.  These should only be used by oms_buffer.h	*/
/* and any specialized version (such as oms_buffer_bgutil.h			*/

/****************************************/
/*  	Copyright (c) 1987-2008		*/
/*     by OPNET Technologies, Inc.      */
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

#ifndef HDR_OMS_BUFFER_INT_H
#define HDR_OMS_BUFFER_INT_H

#include "oms_stat_support.h"
#include "oms_buffer.h"

#if defined (__cplusplus)
extern "C" {
#endif

#define	OMSC_BUFFER_TRACE_STR_LEN	200

#define	OMSC_BUFFER_TRACE_MAX_ULONG	4294967295.0

/* Actual representation of buffer pool */
struct OmsT_Buffer_Pool
	{
	struct OmsT_Buffer_Pool *	parent_pool;
	struct OmsT_Buffer_Pool *	root_pool;
	double				max_units;
	double				max_elements;
	double				num_units;
	double				num_elements;
	PrgT_List *			buffer_list;
	PrgT_List *			subpool_list;
	OmsT_Buffer_Stats	stats;
	Boolean				stats_used;
	OmsT_Buffer_Insertion_Criteria_Proc insert_proc;
	OmsT_Buffer_Element_Size_Proc		size_proc;
	OmsT_Buffer_Element_Destroy_Proc	destroy_proc;
	OmsT_Buffer_Element_Trace_Proc		trace_proc;
	void *				user_data_ptr;
	double				overflows;
	char *				name;
	char *				element_str;
	char *				elements_str;
	char *				unit_str;
	char *				units_str;
	int					allocated;
	};

typedef struct OmsT_Buffer_Pool	OmsT_Buffer_Pool;

/* Actual representation of buffer */
struct OmsT_Buffer
	{
	OmsT_Buffer_Pool *	parent_pool;
	OmsT_Buffer_Pool *	root_pool;		/* top-level pool */
	double				max_units;
	double				max_elements;
	double				num_units;
	double				num_elements;
	PrgT_List *			element_list;
	OmsT_Buffer_Stats	stats;
	Boolean				stats_used;
	OmsT_Buffer_Insertion_Criteria_Proc	insert_proc;
	OmsT_Buffer_Elements_Factor_Proc  factor_proc;
	char *				name;
	void *				user_data_ptr;
	double				overflows;
	int					allocated;
    OmsT_Stat_Data * 	stat_data_ptr; 
	};

typedef struct OmsT_Buffer OmsT_Buffer;

/* Special routines that provide actual storage before hand */
/* These should not be used by client code (think of them	*/
/* as 'protected' methods of oms_buffer.)					*/
OmsT_Buffer_Pool_Handle	oms_buffer_pool_create_storage (
	OmsT_Buffer_Pool_Handle	pool_storage,
	double	max_units_v,
	double	max_elements_v,
	OmsT_Buffer_Insertion_Criteria_Proc	insert_proc_v,
	OmsT_Buffer_Element_Size_Proc 		size_proc_v,
	OmsT_Buffer_Element_Destroy_Proc	destroy_proc_v,
	OmsT_Buffer_Element_Trace_Proc		trace_proc_v,
	OmsT_Buffer_Stats *	 buffer_stat_array,
	const char *		 pool_name_str,
	const char *		 element_singular_str, 
	const char * 		 elements_plural_str,
	const char *		 unit_singular_str, 
	const char * 		 units_plural_str,
	void *				 user_data_ptr_v,
	OmsT_Buffer_Create * status_ptr);


OmsT_Buffer_Pool_Handle oms_buffer_subpool_create_storage (
	OmsT_Buffer_Pool_Handle pool_storage,
	OmsT_Buffer_Pool_Handle parent_pool_ptr,
	double 				 max_units_v, 
	double 				 max_elements_v,
	OmsT_Buffer_Insertion_Criteria_Proc insert_proc_v,
	OmsT_Buffer_Stats *	 buffer_stat_array,
	const char *		 pool_name_str,
	void * 				 user_data_ptr_v, 
	OmsT_Buffer_Create * status_ptr);

OmsT_Buffer_Handle	oms_buffer_create_storage (
	OmsT_Buffer_Handle	buffer_storage,
	OmsT_Buffer_Pool_Handle	buffer_pool_ptr,
	double	max_units_v, 
	double	max_elements_v,
	OmsT_Buffer_Insertion_Criteria_Proc	insert_proc_v,
	OmsT_Buffer_Stats *	 buffer_stat_array,
	const char *		 buffer_name_str,
	void *				 user_data_ptr_v,
	OmsT_Buffer_Create * status_ptr,
	OmsT_Buffer_Elements_Factor_Proc elements_factor_proc_v);

const char * oms_buffer_trace_elements (OmsT_Buffer * buffer_ptr, double value);
const char * oms_buffer_trace_units (OmsT_Buffer * buffer_ptr, double value);
const char * oms_buffer_trace_name (OmsT_Buffer * buffer_ptr);
const char * oms_buffer_pool_trace_name (OmsT_Buffer_Pool * pool_ptr);
const char * oms_buffer_pool_trace_elements (OmsT_Buffer_Pool * pool_ptr, double value);
const char * oms_buffer_pool_trace_units (OmsT_Buffer_Pool * pool_ptr, double value);

#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

#endif /* prevent multiple inclusion */














