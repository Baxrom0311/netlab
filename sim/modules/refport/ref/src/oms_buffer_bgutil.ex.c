/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/utilities/oms/oms_buffer_bgutil.ex.c (40037 bytes, 1222 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 * Taken in by the bulk import (sim/tools/opnet/bulk_import.py) for fc_mac.
 */

/* Opnet Model Support package	*/
/* Buffer sub-package			*/
/* Specialized version for packets and bytes */
/* also aware of background utilization		 */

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

#include "oms_buffer_bgutil.h"
#include "oms_bgutil.h"
#include "oms_buffer_int.h"
#include <string.h>

/* ---- (SECTION_LSC) Local Symbolic Constants ---- */

/* ---- (SECTION_MD) Macro Definitions ---- */

/* ---- (SECTION_LDT) Local Datatypes ---- */

struct OmsT_Buffer_Bgutil_Pool
	{
	OmsT_Buffer_Pool	pool;
	double				bgutil_bytes;
	double				bgutil_packets;
	};

typedef struct OmsT_Buffer_Bgutil_Pool	OmsT_Buffer_Bgutil_Pool;

struct OmsT_Buffer_Bgutil
	{
	OmsT_Buffer					buffer;
	Boolean						do_bgutil;
	Boolean						allow_outgoing;
	OmsT_Bgutil_Routed_State *	bgutil_routed_state_ptr;
	double						bgutil_last_update_time;	
	/* These 3 represent bgutil scattered throughout the buffer */
	double						total_bgutil_bytes;
	double						total_bgutil_packets;
	double						total_bgutil_seconds;
	/* These 3 represent bgutil after last element */
	double						trailing_bgutil_bytes; 
	double						trailing_bgutil_packets;
	double						trailing_bgutil_seconds;
	/* Information passed to bgutil when updating */
	double						bgutil_average_rate;
	Boolean						bgutil_rate_pps;
	};

typedef struct OmsT_Buffer_Bgutil		OmsT_Buffer_Bgutil;

/* Each element is not just a packet but a datastructure that	*/
/* also keeps track of bgutil data.								*/
typedef struct OmsT_Buffer_Bgutil_Element
	{
	Packet *	pkptr;
	double		size;
	/* bgutil before the packet in this element */
	double		bgutil_bytes;	
	double		bgutil_packets;
	double		bgutil_seconds;	
	} OmsT_Buffer_Bgutil_Element;

/* ---- (SECTION_GD) Global Data ---- */

static	Pmohandle	omsi_buffer_bgutil_pmohandle;
static	Pmohandle	omsi_buffer_bgutil_pool_pmohandle;
static	Pmohandle	omsi_buffer_bgutil_element_pmohandle;
static 	int			omsi_buffer_bgutil_pmohandles_defined = OPC_FALSE;

/* ---- (SECTION LP) Local Prototypes ---- */

#define oms_buffer_bgutil_update(buffer_ptr)	\
	oms_buffer_bgutil_update_core (buffer_ptr, op_sim_time(), OPC_NIL, 0.0, OPC_TRUE, OPC_NIL, OPC_NIL)

#define oms_buffer_bgutil_pool_update(pool_ptr)	\
	oms_buffer_bgutil_pool_update_core (pool_ptr, op_sim_time(), \
		OPC_NIL, OPC_NIL, 0.0, 0.0, OPC_NIL, OPC_NIL)

static void 		oms_buffer_bgutil_update_core (OmsT_Buffer_Bgutil * buffer_ptr, 
	double cur_time, Packet * pkptr, double processed_bgutil, 
	Boolean update_pool, double * delta_bytes_ptr, double * delta_packets_ptr);
static void			oms_buffer_bgutil_pool_update_core (OmsT_Buffer_Bgutil_Pool * pool_ptr, 
	double cur_time, OmsT_Buffer_Bgutil_Pool * invoker_pool, 
	OmsT_Buffer_Bgutil * invoker_buffer,
	double delta_bytes, double delta_packets,
	double * delta_bytes_ptr, double * delta_packets_ptr);
static double		oms_buffer_bgutil_element_byte_size_get (void * elemptr);
static void 		oms_buffer_bgutil_element_destroy (void * elemptr);
static const char * oms_buffer_bgutil_element_trace (void * elemptr);

/* ---- (SECTION_ECP) Externally Callable Procedures ---- */

OmsT_Buffer_Bgutil_Pool_Handle	
oms_buffer_bgutil_pool_create (
	double	max_bytes_v, 
	double	max_packets_v,
	OmsT_Buffer_Stats *	 buffer_stat_array,
	const char *		 buffer_name_str,
	void *				 user_data_ptr_v,
	OmsT_Buffer_Create * status_ptr)
	{
	OmsT_Buffer_Bgutil_Pool_Handle	buffer_pool_handle;

	/** Create and initialize a buffer pool for packets and bgutil **/
	FIN (oms_buffer_bgutil_pool_create (max_bytes_size, max_packet_size,
		buffer_stat_ptr, user_data_ptr));

	if (omsi_buffer_bgutil_pmohandles_defined == OPC_FALSE)
		{
		omsi_buffer_bgutil_pool_pmohandle = 
			prg_pmo_define ((char *)"OmsT_Buffer_Bgutil_Pool",
				sizeof (OmsT_Buffer_Bgutil_Pool), 4);
		omsi_buffer_bgutil_pmohandle = 
			prg_pmo_define ((char *)"OmsT_Buffer_Bgutil",
				sizeof (OmsT_Buffer_Bgutil), 10);
		omsi_buffer_bgutil_element_pmohandle = 
			prg_pmo_define ((char *)"OmsT_Buffer_Bgutil_Element",
				sizeof (OmsT_Buffer_Bgutil_Element), 50);
		omsi_buffer_bgutil_pmohandles_defined = OPC_TRUE;
		}

	buffer_pool_handle = (OmsT_Buffer_Bgutil_Pool_Handle)
		prg_pmo_alloc (omsi_buffer_bgutil_pool_pmohandle);
	if (buffer_pool_handle == OPC_NIL)
		{
		if (status_ptr != OPC_NIL)
			*status_ptr = OmsC_Buffer_Create_Memory_Alloc_Failed;
		FRET (OPC_NIL);
		}

	oms_buffer_pool_create_storage (&buffer_pool_handle->pool,
		max_bytes_v, max_packets_v, 
		(OmsT_Buffer_Insertion_Criteria_Proc)OPC_NIL, 
		(OmsT_Buffer_Element_Size_Proc)oms_buffer_bgutil_element_byte_size_get,
		(OmsT_Buffer_Element_Destroy_Proc)oms_buffer_bgutil_element_destroy, 
		(OmsT_Buffer_Element_Trace_Proc)oms_buffer_bgutil_element_trace, 
		buffer_stat_array, buffer_name_str, 
		"packet", "packets", "byte", "bytes",
		user_data_ptr_v, status_ptr);

	buffer_pool_handle->bgutil_bytes = 0.0;
	buffer_pool_handle->bgutil_packets = 0.0;

	FRET (buffer_pool_handle);
	}

OmsT_Buffer_Bgutil_Pool_Handle 
oms_buffer_bgutil_subpool_create (
	OmsT_Buffer_Bgutil_Pool_Handle parent_pool_handle,
	double 				max_bytes, 
	double 				max_packets,
	OmsT_Buffer_Stats *	buffer_stat_array,
	const char *		buffer_pool_name,
	void * 				user_data_ptr, 
	OmsT_Buffer_Create * status_ptr)
	{
	OmsT_Buffer_Bgutil_Pool_Handle	subpool_handle;

	/** Create subpool, which is identical to the default process **/
	FIN (oms_buffer_bgutil_subpool_create (parent_pool_handle, ...));

	subpool_handle = (OmsT_Buffer_Bgutil_Pool_Handle)
		prg_pmo_alloc (omsi_buffer_bgutil_pool_pmohandle);
	if (subpool_handle == OPC_NIL)
		{
		if (status_ptr != OPC_NIL)
			*status_ptr = OmsC_Buffer_Create_Memory_Alloc_Failed;
		FRET (OPC_NIL);
		}

	oms_buffer_subpool_create_storage (&subpool_handle->pool,
		(OmsT_Buffer_Pool_Handle)parent_pool_handle,
		max_bytes, max_packets, 
		(OmsT_Buffer_Insertion_Criteria_Proc)OPC_NIL, 
		buffer_stat_array, buffer_pool_name, 
		user_data_ptr, status_ptr);

	subpool_handle->bgutil_bytes = 0.0;
	subpool_handle->bgutil_packets = 0.0;

	FRET (subpool_handle);
	}

/* Destroy a buffer pool	*/
/* Returns the data pointer set at creation time */
void *			
oms_buffer_bgutil_pool_destroy (
	OmsT_Buffer_Bgutil_Pool_Handle buffer_bgutil_pool_handle)
	{
	void *	user_data_ptr;
	double	delta_bytes;
	double	delta_packets;
	OmsT_Buffer_Bgutil_Pool *	parent_bgutil;
	OmsT_Buffer_Pool *	parent_pool;

	FIN (oms_buffer_bgutil_pool_destroy (buffer_bgutil_pool_handle));

	if (buffer_bgutil_pool_handle == OPC_NIL)
		FRET (OPC_NIL);

	oms_buffer_bgutil_pool_update (buffer_bgutil_pool_handle);
	delta_bytes = buffer_bgutil_pool_handle->bgutil_bytes;
	delta_packets = buffer_bgutil_pool_handle->bgutil_packets;
	parent_pool = buffer_bgutil_pool_handle->pool.parent_pool;
	while (parent_pool != OPC_NIL)
		{
		parent_bgutil = (OmsT_Buffer_Bgutil_Pool *)parent_pool;
		parent_bgutil->bgutil_bytes -= delta_bytes;
		parent_bgutil->bgutil_packets -= delta_packets;
		parent_pool = parent_pool->parent_pool;
		}

	user_data_ptr = oms_buffer_pool_destroy (
		(OmsT_Buffer_Pool_Handle)buffer_bgutil_pool_handle);

	FRET (user_data_ptr);
	}

double			
oms_buffer_bgutil_pool_num_packets_get (
	OmsT_Buffer_Bgutil_Pool_Handle buffer_bgutil_pool_handle,
	double * bgutil_packets_ptr)
	{
	double	num;

	/** Obtain current number of packets in buffer pool, include bgutil 	 **/
	/** bgutil_packets_ptr, if not OPC_NIL, is set with just the bgutil count**/
	FIN (oms_buffer_bgutil_pool_num_packets_get (buffer_bgutil_pool_handle, bgutil_packets_ptr));

	if (buffer_bgutil_pool_handle == OPC_NIL)
		{
		if (bgutil_packets_ptr != OPC_NIL)
			*bgutil_packets_ptr = 0.0;
		FRET (0.0);
		}

	oms_buffer_bgutil_pool_update (buffer_bgutil_pool_handle);

	num = buffer_bgutil_pool_handle->pool.num_elements;
	if (bgutil_packets_ptr != OPC_NIL)
		*bgutil_packets_ptr = buffer_bgutil_pool_handle->bgutil_packets;
	FRET (num);
	}

double			
oms_buffer_bgutil_pool_free_packets_get (
	OmsT_Buffer_Bgutil_Pool_Handle buffer_bgutil_pool_handle)
	{
	/** Obtain available number of element slots in buffer pool **/
	/** Returns OmsC_Buffer_Infinite or positive number	 	 	**/
	FIN (oms_buffer_bgutil_pool_free_packets_get (buffer_bgutil_pool_handle));

	if (buffer_bgutil_pool_handle == OPC_NIL)
		FRET (0.0);

	oms_buffer_bgutil_pool_update (buffer_bgutil_pool_handle);

	FRET (oms_buffer_pool_free_elements_get (&buffer_bgutil_pool_handle->pool));
	}

double			
oms_buffer_bgutil_pool_num_bytes_get (
	OmsT_Buffer_Bgutil_Pool_Handle buffer_bgutil_pool_handle,
	double * bgutil_bytes_ptr)
	{
	double	num;

	/** Obtain current number of units in buffer pool, including bgutil 	**/
	/** bgutil_bytes_ptr, if not OPC_NIL, is set to just tbe bgutil count	**/
	FIN (oms_buffer_bgutil_pool_num_bytes_get (buffer_bgutil_pool_handle, bgutil_bytes_ptr));

	if (buffer_bgutil_pool_handle == OPC_NIL)
		{
		if (bgutil_bytes_ptr != OPC_NIL)
			*bgutil_bytes_ptr = 0.0;
		FRET (0.0);
		}

	oms_buffer_bgutil_pool_update (buffer_bgutil_pool_handle);

	num = buffer_bgutil_pool_handle->pool.num_units;
	if (bgutil_bytes_ptr != OPC_NIL)
		*bgutil_bytes_ptr = buffer_bgutil_pool_handle->bgutil_bytes;
	FRET (num);
	}

double			
oms_buffer_bgutil_pool_free_bytes_get (
	OmsT_Buffer_Bgutil_Pool_Handle buffer_bgutil_pool_handle)
	{
	/** Obtain available number of units in buffer pool	**/
	/** Returns OmsC_Buffer_Infinite or positive number	**/
	FIN (oms_buffer_bgutil_pool_free_bytes_get (buffer_bgutil_pool_handle));

	if (buffer_bgutil_pool_handle == OPC_NIL)
		FRET (0.0);

	oms_buffer_bgutil_pool_update (buffer_bgutil_pool_handle);

	FRET (oms_buffer_pool_free_units_get (&buffer_bgutil_pool_handle->pool));
	}

void			
oms_buffer_bgutil_pool_report (
	OmsT_Buffer_Bgutil_Pool_Handle	buffer_bgutil_pool_handle,
	const char *			header_str)
	{
	/** Generate ODB detailed report on the specified pool **/
	char	line1 [OMSC_BUFFER_TRACE_STR_LEN];
	char	line2 [OMSC_BUFFER_TRACE_STR_LEN];
	char	line3 [OMSC_BUFFER_TRACE_STR_LEN];
	char	line4 [OMSC_BUFFER_TRACE_STR_LEN];
	char	str [100];
	int		num_subpools, num_buffers;
	OmsT_Buffer_Pool * buffer_pool_ptr;

	/** Generate detailed report on the pool for ODB output 	**/
	FIN (oms_buffer_bgutil_pool_report (buffer_pool_handle, header_str));

	if (buffer_bgutil_pool_handle == OPC_NIL)
		FOUT;

	buffer_pool_ptr = &buffer_bgutil_pool_handle->pool;

	if (buffer_pool_ptr->parent_pool == OPC_NIL)
		{
		sprintf (line1, "Oms Buffer Pool %s (no parent pool)",
			oms_buffer_pool_trace_name (buffer_pool_ptr));
		}
	else
		{
		sprintf (line1, "Oms Buffer Subpool %s",
			oms_buffer_pool_trace_name (buffer_pool_ptr));
		if (buffer_pool_ptr->parent_pool->name == OPC_NIL)
			{
			strcat (line1, "(unamed parent pool)");
			}
		else
			{
			strcat (line1, "(parent pool");
			strcat (line1, buffer_pool_ptr->parent_pool->name);
			strcat (line1, ")");
			}
		}
	strcpy (line2, "Capacity: ");
	strcat (line2, oms_buffer_pool_trace_elements (buffer_pool_ptr,
		buffer_pool_ptr->max_elements));
	strcat (line2, ", ");
	strcat (line2, oms_buffer_pool_trace_units (buffer_pool_ptr,
		buffer_pool_ptr->max_units));
	strcpy (line3, "Content: ");
	strcat (line3, oms_buffer_pool_trace_elements (buffer_pool_ptr,
		buffer_pool_ptr->num_elements));
	if (buffer_bgutil_pool_handle->bgutil_packets < OMSC_BUFFER_TRACE_MAX_ULONG)
		sprintf (str, "(%f background)", buffer_bgutil_pool_handle->bgutil_packets);
	else
		sprintf (str, "(%.g background)", buffer_bgutil_pool_handle->bgutil_packets);
	strcat (line3, str);
	strcat (line3, ", ");
	strcat (line3, oms_buffer_pool_trace_units (buffer_pool_ptr,
		buffer_pool_ptr->num_units));
	if (buffer_bgutil_pool_handle->bgutil_bytes < OMSC_BUFFER_TRACE_MAX_ULONG)
		sprintf (str, "(%f background)", buffer_bgutil_pool_handle->bgutil_bytes);
	else
		sprintf (str, "(%.g background)", buffer_bgutil_pool_handle->bgutil_bytes);
	strcat (line3, str);
	
	num_subpools = op_prg_list_size (buffer_pool_ptr->subpool_list);
	num_buffers = op_prg_list_size (buffer_pool_ptr->buffer_list);
	sprintf (line4, "%d subpool%s, %d buffer%s",
		num_subpools, (num_subpools == 1 ? "" : "s"),
		num_buffers, (num_buffers == 1 ? "" : "s"));

	if (header_str != OPC_NIL)
		op_prg_odb_print_major ((char *)header_str, line1, line2, line3, line4, OPC_NIL);
		else
		op_prg_odb_print_major (line1, line2, line3, line4, OPC_NIL);

	FOUT;
	}

OmsT_Buffer_Bgutil_Handle	
oms_buffer_bgutil_create (
	OmsT_Buffer_Bgutil_Pool_Handle	buffer_pool,
	/* Maximum number (>0) or OmsC_Buffer_Infinite */
	double				 max_packets, 
	double				 max_bytes,
	Boolean				 use_bgutil,
	double				 average_bgutil_rate, /* if 'use_bgutil' is true */
	Boolean				 packets_per_second,  /* if 'use_bgutil' is true */
	OmsT_Buffer_Stats *  buffer_stats,
	/* For tracing information. If not OPC_NIL, copied internally */
	const char *		 buffer_name, 
	void *				 user_data_ptr,
	OmsT_Buffer_Create * status_ptr)
	{
	OmsT_Buffer_Bgutil_Handle	buffer_ptr;
	OmsT_Buffer_Create			status;

	/** Create a bgutil-aware buffer for packets **/
	FIN (oms_buffer_bgutil_create (buffer_pool, max_packets, max_bytes,
		use_bgutil, buffer_stats, buffer_name, user_data_ptr, status_ptr));

	buffer_ptr = (OmsT_Buffer_Bgutil_Handle)
		prg_pmo_alloc (omsi_buffer_bgutil_pmohandle);
	if (buffer_ptr == OPC_NIL)
		{
		if (status_ptr != OPC_NIL)
			*status_ptr = OmsC_Buffer_Create_Memory_Alloc_Failed;
		FRET (OPC_NIL);
		}

	/* Perform underlying oms_buffer initialization */
	oms_buffer_create_storage (&buffer_ptr->buffer, 
		(OmsT_Buffer_Pool *)buffer_pool,
		max_packets, max_bytes, (OmsT_Buffer_Insertion_Criteria_Proc)OPC_NIL, 
		buffer_stats, buffer_name, user_data_ptr, &status, OPC_NIL);

	/* Set the status ptr for the benefit of the 	*/
	/* calling proc									*/
	if (status_ptr != OPC_NIL)
		*status_ptr = status;

			*status_ptr = status;

	if (status != OmsC_Buffer_Create_Success)
		{
		prg_mem_free (buffer_ptr);
		FRET (OPC_NIL);
		}


	/* State is initially nil, to be created by bgutil later on */
	buffer_ptr->bgutil_routed_state_ptr = OPC_NIL;
	buffer_ptr->do_bgutil = use_bgutil;
	buffer_ptr->allow_outgoing = OPC_TRUE;
	buffer_ptr->bgutil_rate_pps = packets_per_second;
	buffer_ptr->bgutil_average_rate = average_bgutil_rate;
	buffer_ptr->trailing_bgutil_bytes = 0.0;
	buffer_ptr->trailing_bgutil_packets = 0.0;
	buffer_ptr->trailing_bgutil_seconds = 0.0;
	buffer_ptr->total_bgutil_bytes = 0.0;
	buffer_ptr->total_bgutil_packets = 0.0;
	buffer_ptr->total_bgutil_seconds = 0.0;
	buffer_ptr->bgutil_last_update_time = -1.0;

	FRET (buffer_ptr);
	}

void *			
oms_buffer_bgutil_destroy (OmsT_Buffer_Bgutil_Handle buffer_bgutil_handle)
	{
	void *	user_data_ptr;

	/** Destroy a buffer								**/
	/** Returns the data pointer set at creation time 	**/
	FIN (oms_buffer_bgutil_destroy (buffer_bgutil_handle));

	user_data_ptr = oms_buffer_destroy (&buffer_bgutil_handle->buffer);

	/* ### Don't seem to have any way of destroying bgutil */

	prg_mem_free (buffer_bgutil_handle);
	
	FRET (user_data_ptr);
	}


void
oms_buffer_bgutil_outgoing_flow_control (OmsT_Buffer_Bgutil_Handle buffer_bgutil_handle,
	Boolean allow_flow)
	{
	/** Block/allow outgoing bgutil flow if no explicit packet **/
	FIN (oms_buffer_bgutil_outgoing_flow_control (buffer_bgutil_handle, allow_flow));

	if (buffer_bgutil_handle != OPC_NIL)
		buffer_bgutil_handle->allow_outgoing = allow_flow;

	FOUT;
	}


OmsT_Buffer_Enqueue	
oms_buffer_bgutil_enqueue (OmsT_Buffer_Bgutil_Handle buffer_bgutil_handle, 
	Packet * pkptr)
	{
	OmsT_Buffer_Bgutil_Element *	element_ptr;
	OmsT_Buffer_Enqueue				enqueue_result;
	Boolean							tracer_pkt;

	/** Attempt to enqueue a packet 					**/
	/** Returns appropriate value to indicate result	**/
	FIN (oms_buffer_bgutil_enqueue (buffer_bgutil_handle));

	if (buffer_bgutil_handle == OPC_NIL) 
		FRET (OmsC_Buffer_Enqueue_Null_Handle);
	if (pkptr == OPC_NIL) 
		FRET (OmsC_Buffer_Enqueue_Null_Element);

	oms_buffer_bgutil_update_core (buffer_bgutil_handle, op_sim_time(),
		pkptr, 0.0, OPC_TRUE, OPC_NIL, OPC_NIL);

	/* At this point, the "trailing" bgutil in the buffer	*/
	/* represents what needs to be processed before this	*/
	/* new packet can get its own processing.				*/
	element_ptr = (OmsT_Buffer_Bgutil_Element *)
		prg_pmo_alloc (omsi_buffer_bgutil_element_pmohandle);
	if (element_ptr == OPC_NIL)
		{
		FRET (OmsC_Buffer_Enqueue_Memory_Alloc_Failed);
		}
	element_ptr->pkptr = pkptr;
	element_ptr->bgutil_bytes = buffer_bgutil_handle->trailing_bgutil_bytes;
	element_ptr->bgutil_packets = buffer_bgutil_handle->trailing_bgutil_packets;
	element_ptr->bgutil_seconds = buffer_bgutil_handle->trailing_bgutil_seconds;
	/* Tracer packets are considered 0 size since they do not	*/
	/* exist in real life and thus should not cause buffer		*/
	/* overflow when used in a simulation.						*/
	tracer_pkt = op_pk_encap_flag_is_set (pkptr, OMSC_BGUTIL_ENCAP_FLAG_INDEX);
	if (tracer_pkt)
		element_ptr->size = 0;
	else
		element_ptr->size = (double) op_pk_total_size_get (pkptr)/8;

	/* Attempt to enqueue element */
	enqueue_result = oms_buffer_enqueue (&buffer_bgutil_handle->buffer,
		element_ptr, VOSC_NIL, op_sim_time ());

	if (enqueue_result != OmsC_Buffer_Enqueue_Success)
		{
		/* If unsuccessful, delete element 		*/
		/* No changes to the trailing bgutil	*/
		prg_mem_free (element_ptr);
		}
	else
		{
		/* The packet and its preceeding bgutil have been enqueued	*/
		/* There is no longer any trailing bgutil.					*/
		buffer_bgutil_handle->trailing_bgutil_bytes = 0;
		buffer_bgutil_handle->trailing_bgutil_packets = 0;
		buffer_bgutil_handle->trailing_bgutil_seconds = 0;
		}

	FRET (enqueue_result);
	}

Packet *		
oms_buffer_bgutil_access (OmsT_Buffer_Bgutil_Handle buffer_bgutil_handle,
	int	index, double *	insertion_time_ptr, double * bgutil_bytes_ptr,
	double * bgutil_packets_ptr, double * bgutil_delay_ptr)
	{
	OmsT_Buffer_Bgutil_Element *	element;

	/** Returns address of packet 'index' positions from the head	**/
	/** of the buffer but while leaving the element in the buffer.	**/
	/** Returns OPC_NIL if empty, otherwise the packet ptr and 		**/
	/** fill in the packet insertion time and the number of bgutil	**/
	/** bytes and packets in front of the explicit packet.			**/
	/** The last 3 pointer can be OPC_NIL in which case no values	**/
	/** will be filled in.											**/
	FIN (oms_buffer_bgutil_access (buffer_bgutil_handle, index, 
		insertion_time_ptr, bgutil_bytes_ptr, bgutil_packets_ptr));

	element = (OmsT_Buffer_Bgutil_Element *)
		oms_buffer_access (&buffer_bgutil_handle->buffer, index,
			insertion_time_ptr);

	if (element == OPC_NIL)
		FRET (OPC_NIL);

	if (bgutil_bytes_ptr != OPC_NIL)
		*bgutil_bytes_ptr = element->bgutil_bytes;
	if (bgutil_packets_ptr != OPC_NIL)
		*bgutil_packets_ptr = element->bgutil_packets;
	if (bgutil_delay_ptr != OPC_NIL)
		*bgutil_delay_ptr = element->bgutil_seconds;
		
	FRET (element->pkptr);
	}

Packet *		
oms_buffer_bgutil_dequeue (OmsT_Buffer_Bgutil_Handle buffer_bgutil_handle)
	{
	OmsT_Buffer_Bgutil_Element *	element;
	OmsT_Buffer_Bgutil_Pool *		parent_pool;
	Packet *						pkptr;

	/** Remove packet at the head of the buffer. 	**/
	/** Returns OPC_NIL if empty					**/
	FIN (oms_buffer_bgutil_dequeue (buffer_bgutil_handle));

	if (buffer_bgutil_handle == OPC_NIL)
		FRET (OPC_NIL);

	element = (OmsT_Buffer_Bgutil_Element *)
		oms_buffer_dequeue (&buffer_bgutil_handle->buffer, 0, op_sim_time ());

	if (element == OPC_NIL)
		FRET (OPC_NIL);

	/* Have bgutil before packet considered processed	*/
	/* Deal with potential computation rounding errors 	*/ 
	buffer_bgutil_handle->total_bgutil_bytes -= element->bgutil_bytes;
	if (buffer_bgutil_handle->total_bgutil_bytes < 0.0)
		buffer_bgutil_handle->total_bgutil_bytes = 0.0;
	buffer_bgutil_handle->total_bgutil_packets -= element->bgutil_packets;
	if (buffer_bgutil_handle->total_bgutil_packets < 0.0)
		buffer_bgutil_handle->total_bgutil_packets = 0.0;
	buffer_bgutil_handle->total_bgutil_seconds -= element->bgutil_seconds;
	if (buffer_bgutil_handle->total_bgutil_seconds < 0.0)
		buffer_bgutil_handle->total_bgutil_seconds = 0.0;
	/* update parent pools as well */
	parent_pool = (OmsT_Buffer_Bgutil_Pool *)
		buffer_bgutil_handle->buffer.parent_pool;
	while (parent_pool != OPC_NIL)
		{
		parent_pool->bgutil_bytes -= element->bgutil_bytes;
		if (parent_pool->bgutil_bytes < 0.0)
			parent_pool->bgutil_bytes = 0.0;
		parent_pool->bgutil_packets -= element->bgutil_packets;
		if (parent_pool->bgutil_packets < 0.0)
			parent_pool->bgutil_packets = 0.0;
		parent_pool = (OmsT_Buffer_Bgutil_Pool *)
			parent_pool->pool.parent_pool;
		}
	
	oms_buffer_bgutil_update_core (buffer_bgutil_handle, op_sim_time(),
		OPC_NIL, element->bgutil_seconds, OPC_TRUE, OPC_NIL, OPC_NIL);
	/* Now the buffer correctly contains the total amount of pending	*/
	/* bgutil and the trailing amount correctly represents what has		*/
	/* been received after the last enqueued packet (if any)			*/

	pkptr = element->pkptr;
	prg_mem_free (element);

	FRET (pkptr);
	}

void			
oms_buffer_bgutil_head_trim (OmsT_Buffer_Bgutil_Handle	buffer_bgutil_handle,
	double bgutil_packets, double bgutil_bytes)
	{
	OmsT_Buffer_Bgutil_Element *	element;
	double	max_packets, max_bytes, max_seconds;
	double	delta_seconds;

	/** Remove 'bgutil_packets' or 'bgutil_bytes' from the bgutil		**/
	/** in front of the explicit packet at the head of the queue.		**/
	/** If no explicit packets are present, remove from overall bgutil	**/
	/** bgutil_packets or bgutil_bytes can be 0, in which case the 		**/
	/** amount of bgutil being removed is based on the other value 		**/
	FIN (oms_buffer_bgutil_head_trim (buffer_bgutil_handle, bgutil_packets, bgutil_bytes));

	if (buffer_bgutil_handle == OPC_NIL)
		FOUT;

	/* Can't be used to add bgutil! */
	if ((bgutil_packets < 0) || (bgutil_bytes < 0))
		FOUT;

	if ((bgutil_packets == 0) && (bgutil_bytes == 0))
		FOUT;

	element = (OmsT_Buffer_Bgutil_Element *)
		oms_buffer_access (&buffer_bgutil_handle->buffer, 0, OPC_NIL);

	if (element == OPC_NIL)
		{
		/* Remove from trailing bgutil */
		max_bytes = buffer_bgutil_handle->trailing_bgutil_bytes;
		max_packets = buffer_bgutil_handle->trailing_bgutil_packets;
		max_seconds = buffer_bgutil_handle->trailing_bgutil_seconds;
		}
	else
		{
		/* Remove from preceding bgutil in element */
		max_bytes = element->bgutil_bytes;
		max_packets = element->bgutil_packets;
		max_seconds = element->bgutil_seconds;
		}

	if ((bgutil_bytes >= max_bytes) || (bgutil_packets >= max_seconds))
		{
		/* Can only remove up to what is there */
		bgutil_bytes = max_bytes;
		bgutil_packets = max_seconds;
		}

	if (bgutil_bytes == 0)
		{
		/* Appropriate byte fraction */
		bgutil_bytes = (bgutil_packets * max_bytes) / max_packets;
		}
	else if (bgutil_packets == 0)
		{
		/* A bit trickier, get an appropriate number of packets */
		bgutil_packets = (long)((bgutil_bytes * max_packets ) / max_bytes);
		}

	if (element == OPC_NIL)
		{
		/* Remove from trailing bgutil */
		buffer_bgutil_handle->trailing_bgutil_bytes -= bgutil_bytes;
		buffer_bgutil_handle->trailing_bgutil_packets -= bgutil_packets;
		}
	else
		{
		/* Remove from preceding bgutil in element */
		element->bgutil_bytes -= bgutil_bytes;
		element->bgutil_packets -= bgutil_packets;
		}

	/* The corresponding variation is expressed in second 	*/
	/* for the bgutil package.								*/
	delta_seconds = (bgutil_packets * max_seconds) / max_packets;

	oms_buffer_bgutil_update_core (buffer_bgutil_handle, op_sim_time (),
		OPC_NIL, delta_seconds, OPC_TRUE, OPC_NIL, OPC_NIL);

	FOUT;
	}

int				
oms_buffer_bgutil_packet_find (OmsT_Buffer_Bgutil_Handle buffer_bgutil_handle,
	Packet * pkptr)
	{
	OmsT_Buffer_Bgutil_Element *	element_ptr;
	int								i;

	/** Search for the matching packet in the buffer, returning the			**/
	/** position in the buffer 												**/
	/** Returns OmsC_Buffer_Element_Not_Found if the element is not found	**/
	FIN (oms_buffer_bgutil_packet_find (buffer_bgutil_handle, pkptr));

	if (buffer_bgutil_handle == OPC_NIL)
		FRET (OmsC_Buffer_Element_Not_Found);

	if (pkptr == OPC_NIL)
		FRET (OmsC_Buffer_Element_Not_Found);

	for (i = 0; i < buffer_bgutil_handle->buffer.num_elements; i++)
		{
		element_ptr = (OmsT_Buffer_Bgutil_Element *)
			oms_buffer_access (&buffer_bgutil_handle->buffer, i, OPC_NIL);
		if (element_ptr->pkptr == pkptr)
			{
			FRET (i);
			}
		}

	FRET (OmsC_Buffer_Element_Not_Found);
	}

Boolean			
oms_buffer_bgutil_is_empty (OmsT_Buffer_Bgutil_Handle buffer_bgutil_handle)
	{
	/** Checks if buffer is empty (explicit and bgutil data) **/
	FIN (oms_buffer_bgutil_is_empty (buffer_bgutil_handle));

	if (buffer_bgutil_handle == OPC_NIL)
		FRET (OPC_TRUE);

	oms_buffer_bgutil_update (buffer_bgutil_handle);

	/* If there is at least one packet, it is not empty */
	if (buffer_bgutil_handle->buffer.num_elements != 0)
		{
		FRET (OPC_FALSE);
		}
	else
		{
		/* No explicit packets doesn't mean no bgutil */
		FRET (buffer_bgutil_handle->trailing_bgutil_bytes == 0 ? OPC_TRUE : OPC_FALSE);
		}
	}

double			
oms_buffer_bgutil_num_packets_get (OmsT_Buffer_Bgutil_Handle buffer_bgutil_handle,
	double * bgutil_packets_ptr)
	{
	double	num;

	/** Return current number of explicit and bgutil packets in buffer		**/
	/** bgutil_packets_ptr, if not OPC_NIL, is set to just the bgutil count **/
	FIN (oms_buffer_bgutil_num_packets_get (buffer_bgutil_handle, bgutil_packets_ptr));

	if (buffer_bgutil_handle == OPC_NIL)
		{
		if (bgutil_packets_ptr != OPC_NIL)
			*bgutil_packets_ptr = 0.0;
		FRET (0.0);
		}

	oms_buffer_bgutil_update (buffer_bgutil_handle);

	num = oms_buffer_num_elements_get (&buffer_bgutil_handle->buffer);
	if (bgutil_packets_ptr != OPC_NIL)
		*bgutil_packets_ptr = buffer_bgutil_handle->total_bgutil_packets;
	FRET (num);
	}

double			
oms_buffer_bgutil_free_packets_get (OmsT_Buffer_Bgutil_Handle buffer_bgutil_handle)
	{
	/** Obtain available number of packet slots in buffer 	**/
	/** Returns OmsC_Buffer_Infinite or positive number	 	**/
	FIN (oms_buffer_bgutil_free_packets_get (buffer_bgutil_handle));

	if (buffer_bgutil_handle == OPC_NIL)
		FRET (0.0);

	oms_buffer_bgutil_update (buffer_bgutil_handle);

	FRET (oms_buffer_free_elements_get (&buffer_bgutil_handle->buffer));
	}

double			
oms_buffer_bgutil_num_bytes_get (OmsT_Buffer_Bgutil_Handle buffer_bgutil_handle,
	double * bgutil_bytes_ptr)
	{
	double	num;

	/** Return current number of explicit and bgutil bytes in buffer 	   **/
	/** bgutil_bytes_ptr, if not OPC_NIL, is set to just the bgutil count  **/
	FIN (oms_buffer_bgutil_num_bytes_get (buffer_bgutil_handle, bgutil_bytes_ptr));

	if (buffer_bgutil_handle == OPC_NIL)
		{
		if (bgutil_bytes_ptr != OPC_NIL)
			*bgutil_bytes_ptr = 0.0;
		FRET (0.0);
		}

	oms_buffer_bgutil_update (buffer_bgutil_handle);

	num = oms_buffer_num_units_get (&buffer_bgutil_handle->buffer);
	if (bgutil_bytes_ptr != OPC_NIL)
		*bgutil_bytes_ptr = buffer_bgutil_handle->total_bgutil_bytes;
	FRET (num);
	}

double			
oms_buffer_bgutil_free_bytes_get (OmsT_Buffer_Bgutil_Handle buffer_bgutil_handle)
	{
	/** Obtain available number of bytes in buffer 		**/
	/** Returns OmsC_Buffer_Infinite or positive number	**/
	FIN (oms_buffer_bgutil_free_bytes_get (buffer_bgutil_handle));

	if (buffer_bgutil_handle == OPC_NIL)
		FRET (0.0);

	oms_buffer_bgutil_update (buffer_bgutil_handle);

	FRET (oms_buffer_free_units_get (&buffer_bgutil_handle->buffer));
	}

/* Generate ODB detailed report on the specified buffer */
void			
oms_buffer_bgutil_report (OmsT_Buffer_Bgutil_Handle	buffer_bgutil_handle,
	const char * header_str)
	{
	char	line1 [OMSC_BUFFER_TRACE_STR_LEN];
	char	line2 [OMSC_BUFFER_TRACE_STR_LEN];
	char	line3 [OMSC_BUFFER_TRACE_STR_LEN];
	char	str [100];
	OmsT_Buffer *	buffer_ptr;

	/** Generate detailed report on the buffer for ODB output 	**/
	FIN (oms_buffer_bgutil_report (buffer_handle, header_str));

	if (buffer_bgutil_handle == OPC_NIL)
		FOUT;

	oms_buffer_bgutil_update (buffer_bgutil_handle);

	buffer_ptr = &buffer_bgutil_handle->buffer;

	sprintf (line1, "Oms Buffer (%s background utilization) %s",
		(buffer_bgutil_handle->do_bgutil ? "with" : "without"),
		oms_buffer_trace_name (buffer_ptr));
	if (buffer_ptr->parent_pool->name == OPC_NIL)
		{
		strcat (line1, "(unamed parent pool)");
		}
	else
		{
		strcat (line1, "(parent pool");
		strcat (line1, buffer_ptr->parent_pool->name);
		strcat (line1, ")");
		}
	strcpy (line2, "Capacity: ");
	strcat (line2, oms_buffer_trace_elements (buffer_ptr,
		buffer_ptr->max_elements));
	strcat (line2, ", ");
	strcat (line2, oms_buffer_trace_units (buffer_ptr,
		buffer_ptr->max_units));
	strcpy (line3, "Content: ");
	strcat (line3, oms_buffer_trace_elements (buffer_ptr,
		buffer_ptr->num_elements));
	if (buffer_bgutil_handle->do_bgutil)
		{
		if (buffer_bgutil_handle->total_bgutil_packets < OMSC_BUFFER_TRACE_MAX_ULONG)
			sprintf (str, "(%f background)", buffer_bgutil_handle->total_bgutil_packets);
		else
			sprintf (str, "(%.g background)", buffer_bgutil_handle->total_bgutil_packets);
		strcat (line3, str);
		}

	strcat (line3, ", ");
	strcat (line3, oms_buffer_trace_units (buffer_ptr,
		buffer_ptr->num_units));
	if (buffer_bgutil_handle->bgutil_routed_state_ptr != OPC_NIL)
		{
		if (buffer_bgutil_handle->total_bgutil_bytes < OMSC_BUFFER_TRACE_MAX_ULONG)
			sprintf (str, "(%f background)", buffer_bgutil_handle->total_bgutil_bytes);
		else
			sprintf (str, "(%.g background)", buffer_bgutil_handle->total_bgutil_bytes);
		strcat (line2, str);
		}

	if (header_str != OPC_NIL)
		op_prg_odb_print_major ((char *)header_str, line1, line2, line3, OPC_NIL);
	else
		op_prg_odb_print_major (line1, line2, line3, OPC_NIL);

	FOUT;
	}

/* ---- (SECTION_ICP) Internally Callable Procedures ---- */

static void
oms_buffer_bgutil_pool_update_core (OmsT_Buffer_Bgutil_Pool * pool_ptr,
	double cur_time, OmsT_Buffer_Bgutil_Pool * invoker_pool, 
	OmsT_Buffer_Bgutil * invoker_buffer,
	double invoker_delta_bytes, double invoker_delta_packets, 
	double * delta_bytes_ptr, double * delta_packets_ptr)
	{
	OmsT_Buffer_Bgutil *		buffer_ptr;
	OmsT_Buffer_Bgutil_Pool *	subpool_ptr;
	OmsT_Buffer_Bgutil_Pool *	parent_pool;
	double						delta_bytes, delta_packets;
	double						sum_bytes, sum_packets;
	PrgT_List_Cell *			cell_ptr;

	/** Update bgutil information in the pool as well as its	**/
	/** subpools, parent pool, or buffers.						**/
	/** To break recursion, does not invoke itself for a pool	**/
	/** (parent or child) matching the invoker_pool or a buffer	**/
	/** matching the invoker_buffer.							**/
	/** delta_bytes and delta_packets represent changes from	**/
	/** the invoker (a buffer or a subpool)	for the subtree or	**/
	/** leaf that will not be invoked.							**/
	/** delta_bytes_ptr and delta_packets_ptr are to be filled	**/
	/** with the changes in the pool's subtree for use by the	**/
	/** invoker.												**/
	FIN (oms_buffer_bgutil_pool_update_core (pool_ptr, invoker_pool, invoker_buffer));

	sum_bytes = 0;
	sum_packets = 0;

	/* Iterate through buffers, skipping invoker_buffer */
	/* Sum all changes, including what was passed in if	*/
	/* we match one of the buffers as the invoker.		*/
	for (cell_ptr = prg_list_head_cell_get (pool_ptr->pool.buffer_list);
		 cell_ptr;
		 cell_ptr = prg_list_cell_next_get (cell_ptr))
		{
		buffer_ptr = (OmsT_Buffer_Bgutil *) prg_list_cell_data_get (cell_ptr);
		if (buffer_ptr != invoker_buffer)
			{
			oms_buffer_bgutil_update_core (buffer_ptr, cur_time, OPC_NIL, 0.0, 
				OPC_FALSE, /* no recurse back to here */
				&delta_bytes, &delta_packets);
			sum_bytes += delta_bytes;
			sum_packets += delta_packets;
			}
		else
			{
			/* This is the invoker.  Add its changes to the sum */
			sum_bytes += invoker_delta_bytes;
			sum_packets += invoker_delta_packets;
			}
		}

	/* Iterate through subpools, skipping invoker_pool	*/
	/* The subpool update should not recurse back to us	*/
	for (cell_ptr = prg_list_head_cell_get (pool_ptr->pool.subpool_list);
		 cell_ptr;
		 cell_ptr = prg_list_cell_next_get (cell_ptr))
		{
		subpool_ptr = (OmsT_Buffer_Bgutil_Pool *) prg_list_cell_data_get (cell_ptr);
		if (subpool_ptr != invoker_pool)
			{
			oms_buffer_bgutil_pool_update_core (subpool_ptr, 
				cur_time, pool_ptr, OPC_NIL, /* invoked from pool, not buffer */
				0.0, 0.0, /* no effect on subpool's totals */
				&delta_bytes, &delta_packets);
			sum_bytes += delta_bytes;
			sum_packets += delta_packets;
			}
		else
			{
			/* This is the invoker.  Add its changes to the sum */
			sum_bytes += invoker_delta_bytes;
			sum_packets += invoker_delta_packets;
			}
		}

	/* Update pool count based on what is passed to us 	*/
	/* and what has been obtained from subelements		*/
	pool_ptr->bgutil_bytes += sum_bytes;
	pool_ptr->bgutil_packets += sum_packets;

	/* If the parent is not the invoker, recurse up to it	*/
	/* such that it will not invoke us again.				*/
	parent_pool = (OmsT_Buffer_Bgutil_Pool *)(pool_ptr->pool.parent_pool);
	if ((pool_ptr->pool.parent_pool != OPC_NIL) &&
		(parent_pool != invoker_pool))
		{
		oms_buffer_bgutil_pool_update_core (parent_pool, 
			cur_time, pool_ptr, OPC_NIL, /* invoked from pool, not buffer */
			sum_bytes, sum_packets, /* how much this child changed */
			OPC_NIL, OPC_NIL); /* don't care about parent's changes */
		}

	/* Report changes to invoker if requested */
	if (delta_bytes_ptr != OPC_NIL)
		*delta_bytes_ptr = sum_bytes;
	if (delta_packets_ptr != OPC_NIL)
		*delta_packets_ptr = sum_packets;

	FOUT;
	}

static void
oms_buffer_bgutil_update_core (OmsT_Buffer_Bgutil * buffer_ptr, 
	double cur_time, Packet * pkptr, double processed_bgutil, 
	Boolean update_pool, double * delta_bytes_ptr, double * delta_packets_ptr)
	{
	double	free_space;
	double	bgutil_seconds, bgutil_bytes, bgutil_packets;
	double	delta_bytes = 0.0, delta_packets = 0.0;
	OmsT_Bgutil_Router_Work_Proc_State * pk_work_proc_state_ptr = OPC_NIL;

	
	/** Update bgutil information in the buffer.				**/
    /** Optionally provide an amount of bgutil that is 			**/
	/** considered processed externally and thus needs to be 	**/
	/** removed from the pending amount. If update_pool is true,**/
    /** triggers an update in its parent pool.					**/
	/** delta_bytes_ptr and delta_packets_ptr are to be filled	**/
	/** with the changes in the pool's subtree for use by the	**/
	/** invoker.												**/
	FIN (oms_buffer_bgutil_update_core (buffer_ptr, processed_bgutil, update_pool));

	if (buffer_ptr->do_bgutil)
		{
		/* Only do it once per time value if no processed_bgutil */
		if ((cur_time > buffer_ptr->bgutil_last_update_time) || 
			(processed_bgutil > 0))
			{
			free_space = oms_buffer_free_units_get (&buffer_ptr->buffer);
	
			/** The underlying bgutil keeps track of the current	**/
			/** background flows in term of packets and bytes.		**/
			/** If the buffer is currently empty, we want to use 	**/
			/** the "free-flowing" mode to let the underlying KPs	**/
			/** figure out how much bgutil was produced and 		**/
			/** consumed since the last explicit packet was removed	**/
			/** On the other hand, if the buffer is not empty, we	**/
			/** want to control how bgutil is consumed.				**/
			/** No explicit work is added but some bgutil work		**/
			/** might have been processed.							**/
			
			bgutil_seconds = oms_bgutil_router_delay_calculate_core (pkptr, 
				&buffer_ptr->bgutil_routed_state_ptr,
				cur_time, free_space,
				buffer_ptr->bgutil_average_rate, buffer_ptr->bgutil_rate_pps,
				0,
				(OpT_Boolean) (buffer_ptr->buffer.num_elements == 0 ? buffer_ptr->allow_outgoing : OPC_FALSE),
				processed_bgutil, 
				&bgutil_bytes, &bgutil_packets);

			if (buffer_ptr->bgutil_routed_state_ptr == OPC_NIL)
				{
				bgutil_bytes = 0.0;
				bgutil_packets = 0.0;
				}
			else
				{
				/* Use a local varible pointing to our pk_work_proc_state. */	
				pk_work_proc_state_ptr = (OmsT_Bgutil_Router_Work_Proc_State *)
					buffer_ptr->bgutil_routed_state_ptr->pk_work_proc_state_ptr;
			
				if (buffer_ptr->bgutil_rate_pps)
					{
					/* Forwarding rate is in terms of packets_per_sec */
					if (bgutil_seconds < 1.0/buffer_ptr->bgutil_average_rate)
						{
						/* Remaining work is from a fraction of a bgutil packet */
						bgutil_packets = ((bgutil_seconds == 0.0) ? 0.0 : 1.0);						
						bgutil_bytes = bgutil_packets * pk_work_proc_state_ptr->avg_bytes_per_packet;
						}
					else
						{					
						/* Remaining work is from more than one packet */
						bgutil_packets = bgutil_seconds * buffer_ptr->bgutil_average_rate;
						bgutil_bytes   = pk_work_proc_state_ptr->avg_bytes_per_packet * bgutil_packets;
						}
					}
				else
					{
					/* Forwarding rate is in terms of bits_per_sec */
					if (bgutil_seconds < 
						(pk_work_proc_state_ptr->avg_bytes_per_packet * 8.0 / buffer_ptr->bgutil_average_rate))
						{
						/* Remaining bgutil work is from a fraction of a bgutil packet */
						bgutil_packets = ((bgutil_seconds == 0.0) ? 0.0 : 1.0);
						bgutil_bytes = bgutil_packets * pk_work_proc_state_ptr->avg_bytes_per_packet;
						}
					else
						{
						/* Remaining bgutil work is from more than one packet */
						bgutil_bytes = (bgutil_seconds * buffer_ptr->bgutil_average_rate) / 8.0;
						bgutil_packets = bgutil_bytes / pk_work_proc_state_ptr->avg_bytes_per_packet;
						}
					}
				}
			
			delta_bytes = bgutil_bytes - buffer_ptr->total_bgutil_bytes;
			delta_packets = bgutil_packets - buffer_ptr->total_bgutil_packets;

			/* Any new bgutil goes in the trailing area */
			buffer_ptr->trailing_bgutil_bytes += delta_bytes;
			buffer_ptr->trailing_bgutil_packets += delta_packets;
			buffer_ptr->trailing_bgutil_seconds += 
				(bgutil_seconds - buffer_ptr->total_bgutil_seconds);
			/* deal with possible rounding errors */
			if (buffer_ptr->trailing_bgutil_seconds < 0.0)
				buffer_ptr->trailing_bgutil_seconds = 0.0;
	
			/* The new totals can be updated */
			buffer_ptr->total_bgutil_bytes = bgutil_bytes;
			buffer_ptr->total_bgutil_packets = bgutil_packets;
			buffer_ptr->total_bgutil_seconds = bgutil_seconds;

			buffer_ptr->bgutil_last_update_time = cur_time;
			}
		}

	if (update_pool)
		oms_buffer_bgutil_pool_update_core (
			(OmsT_Buffer_Bgutil_Pool *)buffer_ptr->buffer.parent_pool, 
			cur_time,
			OPC_NIL, buffer_ptr, 		 /* invoked from buffer 		*/
			delta_bytes, delta_packets,  /* provided to pool for change */
			OPC_NIL, OPC_NIL);			 /* don't care about pool changes */
	
	/* Report changes to invoker if requested */
	if (delta_bytes_ptr != OPC_NIL)
		*delta_bytes_ptr = delta_bytes;
	if (delta_packets_ptr != OPC_NIL)
		*delta_packets_ptr = delta_packets;

	FOUT;
	}

static double
oms_buffer_bgutil_element_byte_size_get (void * elemptr_v)
	{
	OmsT_Buffer_Bgutil_Element * elemptr = (OmsT_Buffer_Bgutil_Element *)elemptr_v;

	/** Return the packet total size in bytes 	**/
	FIN (oms_buffer_bgutil_element_byte_size_get (pkptr));

	/* The size is stored in the element since tracer packets	*/
	/* are considered to be of size 0.							*/

	FRET (elemptr->size);
	}

static void
oms_buffer_bgutil_element_destroy (void * elemptr_v)
	{
	OmsT_Buffer_Bgutil_Element * elemptr = (OmsT_Buffer_Bgutil_Element *)elemptr_v;

	/** Destroy packet stored in oms_buffer **/
	FIN (oms_buffer_bgutil_element_destroy (elemptr));

	op_pk_destroy (elemptr->pkptr);
	prg_mem_free (elemptr);

	FOUT;
	}

static const char *
oms_buffer_bgutil_element_trace (void * elemptr_v)
	{
	OmsT_Buffer_Bgutil_Element * elemptr = (OmsT_Buffer_Bgutil_Element *)elemptr_v;
	static char	trace_buffer [40];

	/** Return the packet id for ODB tracing in oms_buffer **/
	FIN (oms_buffer_bgutil_element_trace (pkptr));

	sprintf (trace_buffer, SIMC_PK_ID_FMT, op_pk_id (elemptr->pkptr));

	FRET (trace_buffer);
	}


