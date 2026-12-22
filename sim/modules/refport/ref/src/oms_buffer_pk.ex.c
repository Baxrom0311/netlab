/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/utilities/oms/oms_buffer_pk.ex.c (3866 bytes, 132 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* Opnet Model Support package	*/
/* Buffer sub-package			*/
/* Specialized version for packets and bytes */

/****************************************/
/*  	Copyright (c) 1987-2008		*/
/*     by OPNET Technologies, Inc.      */
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

/* Define symbolic constant for export. */
#define OMSC_EXPORT     DLLEXPORT

/* ---- (SECTION_INC) Include Directives ---- */

#include "oms_buffer_pk.h"

/* ---- (SECTION_LSC) Local Symbolic Constants ---- */

/* ---- (SECTION_MD) Macro Definitions ---- */

/* ---- (SECTION_LDT) Local Datatypes ---- */

/* ---- (SECTION_GD) Global Data ---- */

/* ---- (SECTION LP) Local Prototypes ---- */

static double			oms_buffer_pk_byte_size_get (void * pkptr);
static void 			oms_buffer_pk_destroy (void * pkptr);
static const char * 	oms_buffer_pk_trace (void * pkptr);

/* ---- (SECTION_ECP) Externally Callable Procedures ---- */

OMSC_EXPORT OmsT_Buffer_Pool_Handle	
oms_buffer_pk_pool_create (
	double	max_bytes_v,   /* Maximum number or OmsC_Buffer_Infinite */
	double	max_packets_v, /* Maximum number or OmsC_Buffer_Infinite */
	OmsT_Buffer_Insertion_Criteria_Proc	insert_proc_v,
	OmsT_Buffer_Stats *	 buffer_stat_array,
	const char *		 buffer_name_str,
	void *				 user_data_ptr_v,
	OmsT_Buffer_Create * status_ptr)
	{
	OmsT_Buffer_Pool_Handle	buffer_pool_handle;

	/** Create and initialize a buffer pool for packets **/
	FIN (oms_buffer_pk_pool_create (max_bytes_size, max_packet_size,
		insert_proc, buffer_stat_ptr));

	buffer_pool_handle = oms_buffer_pool_create (max_bytes_v, max_packets_v,
		insert_proc_v, 
		(OmsT_Buffer_Element_Size_Proc)oms_buffer_pk_byte_size_get,
		(OmsT_Buffer_Element_Destroy_Proc)oms_buffer_pk_destroy, 
		(OmsT_Buffer_Element_Trace_Proc)oms_buffer_pk_trace, buffer_stat_array, 
		buffer_name_str, "packet", "packets", "byte", "bytes",
		user_data_ptr_v, status_ptr);

	FRET (buffer_pool_handle);
	}

OMSC_EXPORT OmsT_Buffer_Pool_Handle	
oms_buffer_pk_subpool_create (
	OmsT_Buffer_Pool_Handle parent_pool_ptr,
	double	max_bytes_v,   /* Maximum number or OmsC_Buffer_Infinite */
	double	max_packets_v, /* Maximum number or OmsC_Buffer_Infinite */
	OmsT_Buffer_Insertion_Criteria_Proc	insert_proc_v,
	OmsT_Buffer_Stats *	 buffer_stat_array,
	const char *		 buffer_name_str,
	void *				 user_data_ptr_v,
	OmsT_Buffer_Create * status_ptr)
	{
	OmsT_Buffer_Pool_Handle	buffer_subpool_handle;

	/** Create and initialize a buffer pool for packets **/
	FIN (oms_buffer_pk_subpool_create (max_bytes_size, max_packet_size,
		insert_proc, buffer_stat_ptr));

	buffer_subpool_handle = oms_buffer_subpool_create (parent_pool_ptr,
		max_bytes_v, max_packets_v,
		insert_proc_v, buffer_stat_array, 
		buffer_name_str, user_data_ptr_v, status_ptr);

	FRET (buffer_subpool_handle);
	}

/* ---- (SECTION_ICP) Internally Callable Procedures ---- */

static double
oms_buffer_pk_byte_size_get (void * pkptr_v)
	{
	Packet *	pkptr = (Packet *)pkptr_v;
	double		size;

	/** Return the packet total size in bytes 	**/
	/** The regular KP returns the size in bits **/
	FIN (oms_buffer_pk_byte_size_get (pkptr));

	size = (double) op_pk_total_size_get (pkptr) / 8;

	FRET (size);
	}

static void
oms_buffer_pk_destroy (void * pkptr_v)
	{
	Packet *	pkptr = (Packet *)pkptr_v;

	/** Destroy packet stored in oms_buffer **/
	FIN (oms_buffer_pk_destroy (pkptr));

	op_pk_destroy (pkptr);

	FOUT;
	}

static const char *
oms_buffer_pk_trace (void * pkptr_v)
	{
	Packet * 	pkptr = (Packet *)pkptr_v;
	static char	trace_buffer [40];

	/** Return the packet id for ODB tracing in oms_buffer **/
	FIN (oms_buffer_pk_trace (pkptr));

	sprintf (trace_buffer, SIMC_PK_ID_FMT, op_pk_id (pkptr));

	FRET (trace_buffer);
	}

