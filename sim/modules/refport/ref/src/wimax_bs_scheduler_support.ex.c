/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/wimax/wimax_bs_scheduler_support.ex.c (4461 bytes, 139 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 * Taken in by the bulk import (sim/tools/opnet/bulk_import.py) for wimax_attribute_definer.
 */
/** Wimax Model Suite support package  **/

/****************************************/
/*      Copyright (c) 1987-2008       */
/*      by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

#include <opnet.h> 
#include "oms_pr.h"
#include "wimax_support.h"
#include "oms_buffer.h"

Pmohandle 	bw_request_q_element_pmh;
Boolean 	bw_request_pool_memory_ready_flag = OPC_FALSE;

Pmohandle	polling_service_queue_pmh;
Pmohandle	be_service_queue_pmh;
Boolean 	queue_pool_memory_ready_flag = OPC_FALSE;

Pmohandle	map_pmh; 
Boolean		map_pool_memory_ready_flag = OPC_FALSE;

Pmohandle	map_ie_pmh; 
Boolean		map_ie_pool_memory_ready_flag = OPC_FALSE; 

/* Local prototypes.	*/
static double		wimax_bs_sched_buffer_req_bytes_size_get (void * bw_req_vptr);
static void			wimax_bs_sched_buffer_req_destroy (void * bw_req_vptr);
static const char *	wimax_bs_sched_buffer_req_trace (void * bw_req_vptr);
	
OmsT_Buffer_Pool_Handle	
wimax_bs_sched_buffer_request_pool_create (
	double	bwr_size_vptr,   /* Maximum number or OmsC_Buffer_Infinite */
	double	max_req_vptr, /* Maximum number or OmsC_Buffer_Infinite */
	OmsT_Buffer_Insertion_Criteria_Proc	insert_proc_vptr,
	OmsT_Buffer_Stats *	 buffer_stat_array,
	const char *		 buffer_name_str,
	void *				 user_data_vptr,
	OmsT_Buffer_Create * status_ptr)
	{
	OmsT_Buffer_Pool_Handle	buffer_pool_handle;

	/** Create and initialize a buffer pool for packets **/
	FIN (wimax_bs_sched_buffer_pk_pool_create (max_bytes_size, max_packet_size,
		insert_proc, buffer_stat_ptr));

	buffer_pool_handle = oms_buffer_pool_create (bwr_size_vptr, max_req_vptr,
		insert_proc_vptr, 
		(OmsT_Buffer_Element_Size_Proc)wimax_bs_sched_buffer_req_bytes_size_get,
		(OmsT_Buffer_Element_Destroy_Proc)wimax_bs_sched_buffer_req_destroy, 
		(OmsT_Buffer_Element_Trace_Proc)wimax_bs_sched_buffer_req_trace, buffer_stat_array, 
		buffer_name_str, "request", "requests", "byte", "bytes",
		user_data_vptr, status_ptr);

	FRET (buffer_pool_handle);
	}

OMSC_EXPORT OmsT_Buffer_Pool_Handle	
wimax_bs_sched_buffer_request_subpool_create (
	OmsT_Buffer_Pool_Handle parent_pool_ptr,
	double	bwr_size_vptr,  	/* Maximum number or OmsC_Buffer_Infinite */
	double	max_req_vptr, 		/* Maximum number or OmsC_Buffer_Infinite */
	OmsT_Buffer_Insertion_Criteria_Proc	insert_proc_vptr,
	OmsT_Buffer_Stats *	 buffer_stat_array,
	const char *		 buffer_name_str,
	void *				 user_data_vptr,
	OmsT_Buffer_Create * status_ptr)
	{
	OmsT_Buffer_Pool_Handle	buffer_subpool_handle;

	/** Create and initialize a buffer pool for packets **/
	FIN (wimax_bs_sched_buffer_request_subpool_create (max_bytes_size, max_packet_size,
		insert_proc, buffer_stat_ptr));

	buffer_subpool_handle = oms_buffer_subpool_create (parent_pool_ptr,
		bwr_size_vptr, max_req_vptr,
		insert_proc_vptr, buffer_stat_array, 
		buffer_name_str, user_data_vptr, status_ptr);

	FRET (buffer_subpool_handle);
	}




/******** Internally Callable Procedures *********/

static double
wimax_bs_sched_buffer_req_bytes_size_get (void * bw_req_vptr)
	{
	WimaxT_Request_Element*	bw_request_ptr = (WimaxT_Request_Element *)bw_req_vptr;
	double					size;

	/**  Read the size in bytes of the BW request.	**/
	FIN (wimax_bs_sched_buffer_req_byte_size_get (bw_req_vptr));

	/* Access the field containing the BW size.		*/
	size = (double) bw_request_ptr->bwr_size_bits;

	FRET (size);
	}

static void
wimax_bs_sched_buffer_req_destroy (void * bw_req_vptr)
	{
	WimaxT_Request_Element*	bw_request_ptr = (WimaxT_Request_Element *)bw_req_vptr;

	/**  Destroy a BW request element.		**/
	FIN (wimax_bs_sched_buffer_req_destroy (bw_req_vptr));

	/* Just deallocate the memory used by	*/
	/* the BW request element.				*/
	op_prg_mem_free (bw_request_ptr);

	FOUT;
	}

static const char *
wimax_bs_sched_buffer_req_trace (void * bw_req_vptr)
	{
	WimaxT_Request_Element*	bw_request_ptr = (WimaxT_Request_Element *)bw_req_vptr;
	static char	trace_buffer [256];

	/** Trace message for a BW request element.	**/ 
	FIN (wimax_bs_sched_buffer_req_trace (bw_req_vptr));

	sprintf (trace_buffer, "BW Request: Size[(%d)bytes (%d)symbols] | Conn[%d] | SrcObjid[%d]", 
		bw_request_ptr->bwr_size_bits, bw_request_ptr->bwr_size_symbols, 
		bw_request_ptr->conn_id, (int) bw_request_ptr->source_module_objid);

	FRET (trace_buffer);
	}


	
