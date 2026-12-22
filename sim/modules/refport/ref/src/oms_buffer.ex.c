/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/utilities/oms/oms_buffer.ex.c (82703 bytes, 2786 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* Opnet Model Support package	*/
/* Buffer sub-package			*/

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
#include <oms_stat_support.h> 
#include <oms_buffer_int.h>
#include <string.h>

/* ---- (SECTION_LSC) Local Symbolic Constants ---- */

/* ---- (SECTION_MD) Macro Definitions ---- */

#define	OMS_STAT_WRITE(buffer_ptr, stat_index, stat_value)				\
	if (buffer_ptr->stats_used && buffer_ptr->stats [stat_index].used)	\
		op_stat_write (buffer_ptr->stats [stat_index].shandle, stat_value)

#define	OMS_STAT_WRITE_T(buffer_ptr, stat_update_time, stat_index, stat_value)	\
	if (buffer_ptr->stats_used && buffer_ptr->stats [stat_index].used)			\
		op_stat_write_t (buffer_ptr->stats [stat_index].shandle, stat_value, stat_update_time)

/* Providing ODB tracing of the buffer operations */
#define LTRACE_BUFFER	op_prg_odb_ltrace_active ("oms_buffer")

/* ---- (SECTION_LDT) Local Datatypes ---- */

/* Each packet also needs to keep track of its insertion time */
typedef struct
	{
	void *		element;
	double		enqueue_time;
	} OmsT_Buffer_Element;

/* ---- (SECTION_GD) Global Data ---- */

static Pmohandle 	omsi_buffer_pmohandle;
static Pmohandle	omsi_buffer_pool_pmohandle;
static Pmohandle	omsi_buffer_element_pmohandle;
static int			omsi_buffer_pmohandles_defined = OPC_FALSE;

/* ---- (SECTION LP) Local Prototypes ---- */

static void oms_buffer_pool_destroy_core (OmsT_Buffer_Pool * buffer_pool_ptr,
	Boolean remove_from_parent);
static void oms_buffer_destroy_core (OmsT_Buffer * buffer_ptr,
	OmsT_Buffer_Element_Destroy_Proc destroy_proc,
	Boolean update_parent_stats);
static void oms_buffer_subpool_remove (OmsT_Buffer_Pool * parent_pool,
	OmsT_Buffer_Pool * child_pool);
static void oms_buffer_flush_core (OmsT_Buffer * buffer_ptr,
	OmsT_Buffer_Element_Flush_Proc flush_proc, void * user_data_ptr,
	Boolean update_parent_stats);
static void oms_buffer_pool_flush_core (OmsT_Buffer_Pool * buffer_pool_ptr,
	OmsT_Buffer_Element_Flush_Proc flush_proc, void * user_data_ptr,
	Boolean update_parent_stats);

static void oms_buffer_pool_update (OmsT_Buffer_Pool * buffer_pool_ptr,
	int delta_elements, double delta_units);

static void oms_buffer_pool_core_stats_update (
	OmsT_Buffer_Pool * buffer_pool_ptr, Boolean recurse);
static void oms_buffer_pool_core_stats_update_t (OmsT_Buffer_Pool * buffer_pool_ptr,
	Boolean recurse, double stat_update_time);

static void oms_buffer_core_stats_update (OmsT_Buffer * buffer_ptr,
	Boolean update_parent_stats);
static void oms_buffer_core_stats_update_t (OmsT_Buffer * buffer_ptr, 
	Boolean update_parent_stats, double stat_update_time);

static void oms_buffer_pool_overflow_stats_update (
	OmsT_Buffer_Pool * buffer_pool_ptr, Boolean recurse);
static void oms_buffer_overflow_stats_update (OmsT_Buffer * buffer_ptr);

static double oms_buffer_pool_free_elements_get_core (OmsT_Buffer_Pool * pool_ptr);
static double oms_buffer_pool_free_units_get_core (OmsT_Buffer_Pool * pool_ptr);

static const char * oms_buffer_pool_trace_element (OmsT_Buffer_Pool * pool_ptr, void * element_ptr);
static const char * oms_buffer_trace_element (OmsT_Buffer * buffer_ptr, void * element_ptr);

/* ---- (SECTION_ECP) Externally Callable Procedures ---- */

OmsT_Buffer_Pool_Handle	
oms_buffer_pool_create (
	double	max_units_v,     /* Maximum number or OmsC_Buffer_Infinite */
	double	max_elements_v, /* Maximum number or OmsC_Buffer_Infinite */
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
	OmsT_Buffer_Create * status_ptr)
	{
	return oms_buffer_pool_create_storage (OPC_NIL, max_units_v, max_elements_v,
		insert_proc_v, size_proc_v, destroy_proc_v, trace_proc_v,
		buffer_stat_array, pool_name_str, 
		element_singular_str, elements_plural_str,
		unit_singular_str, units_plural_str,
		user_data_ptr_v, status_ptr);
	}

OmsT_Buffer_Pool_Handle	
oms_buffer_pool_create_storage (
	OmsT_Buffer_Pool_Handle	pool_storage,
	double	max_units_v,     /* Maximum number or OmsC_Buffer_Infinite */
	double	max_elements_v, /* Maximum number or OmsC_Buffer_Infinite */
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
	OmsT_Buffer_Create * status_ptr)
	{
	OmsT_Buffer_Pool *	buffer_pool_ptr;
	int 				i;
	const char *		str;

	/** Create and initialize a buffer pool **/
	FIN (oms_buffer_pool_create_storage (max_units_size, max_elements_size, ...));

	if ((max_units_v < 0) && (max_units_v != OmsC_Buffer_Infinite))
		{
		if (status_ptr != OPC_NIL)
			*status_ptr = OmsC_Buffer_Create_Invalid_Unit_Size;
		FRET (OPC_NIL);
		}

	if ((max_elements_v < 0) && (max_elements_v != OmsC_Buffer_Infinite))
		{
		if (status_ptr != OPC_NIL)
			*status_ptr = OmsC_Buffer_Create_Invalid_Element_Size;
		FRET (OPC_NIL);
		}

	if (size_proc_v == (OmsT_Buffer_Element_Size_Proc)OPC_NIL)
		{
		if (status_ptr != OPC_NIL)
			*status_ptr = OmsC_Buffer_Create_Invalid_Size_Proc;
		FRET (OPC_NIL);
		}

	if (omsi_buffer_pmohandles_defined == OPC_FALSE)
		{
		omsi_buffer_pool_pmohandle = 
			prg_pmo_define ((char *)"OmsT_Buffer_Pool",
				sizeof (OmsT_Buffer_Pool), 4);
		omsi_buffer_pmohandle = 
			prg_pmo_define ((char *)"OmsT_Buffer",
				sizeof (OmsT_Buffer), 10);
		omsi_buffer_element_pmohandle = 
			prg_pmo_define ((char *)"OmsT_Buffer_Element",
				sizeof (OmsT_Buffer_Element), 50);
		omsi_buffer_pmohandles_defined = OPC_TRUE;
		}

	if (pool_storage == OPC_NIL)
		{
		buffer_pool_ptr = (OmsT_Buffer_Pool *)
			prg_pmo_alloc (omsi_buffer_pool_pmohandle);
		if (buffer_pool_ptr == OPC_NIL)
			{
			if (status_ptr != OPC_NIL)
				*status_ptr = OmsC_Buffer_Create_Memory_Alloc_Failed;
			FRET (OPC_NIL);
			}
		buffer_pool_ptr->allocated = OPC_TRUE;
		}
	else
		{
		buffer_pool_ptr = pool_storage;
		buffer_pool_ptr->allocated = OPC_FALSE;
		}

	buffer_pool_ptr->parent_pool = OPC_NIL;
	buffer_pool_ptr->root_pool = buffer_pool_ptr;
	buffer_pool_ptr->max_units = max_units_v;
	buffer_pool_ptr->max_elements = max_elements_v;
	buffer_pool_ptr->num_units = 0.0;
	buffer_pool_ptr->num_elements = 0.0;
	buffer_pool_ptr->overflows = 0.0;
	buffer_pool_ptr->user_data_ptr = user_data_ptr_v;
	buffer_pool_ptr->size_proc = size_proc_v;
	buffer_pool_ptr->destroy_proc = destroy_proc_v;
	buffer_pool_ptr->trace_proc = trace_proc_v;
	if (element_singular_str != OPC_NIL)
		str = element_singular_str;
	else
		str = "elements";
	buffer_pool_ptr->element_str = (char *)op_prg_mem_alloc (strlen (str) +1);
	strcpy (buffer_pool_ptr->element_str, str);
	if (elements_plural_str != OPC_NIL)
		str = elements_plural_str;
	else
		str = "elements";
	buffer_pool_ptr->elements_str = (char *)op_prg_mem_alloc (strlen (str) +1);
	strcpy (buffer_pool_ptr->elements_str, str);
	if (unit_singular_str != OPC_NIL)
		str = unit_singular_str;
	else
		str = "unit";
	buffer_pool_ptr->unit_str = (char *)op_prg_mem_alloc (strlen (str) +1);
	strcpy (buffer_pool_ptr->unit_str, str); 
	if (units_plural_str != OPC_NIL)
		str = units_plural_str;
	else
		str = "units";
	buffer_pool_ptr->units_str = (char *)op_prg_mem_alloc (strlen (str) +1);
	strcpy (buffer_pool_ptr->units_str, str);
	if (pool_name_str == OPC_NIL)
		buffer_pool_ptr->name = OPC_NIL;
	else
		{
		buffer_pool_ptr->name = (char *)prg_mem_alloc (strlen (pool_name_str)+4);
		sprintf (buffer_pool_ptr->name, "\"%s\" ", pool_name_str);
		}
			
	/* Prevent unwanted recursion since this is the buffer pool */
	if (insert_proc_v == oms_buffer_pool_criteria_proc)
		buffer_pool_ptr->insert_proc = OPC_NIL;
	else
		buffer_pool_ptr->insert_proc = insert_proc_v;
	buffer_pool_ptr->buffer_list = prg_list_create ();
	buffer_pool_ptr->subpool_list = prg_list_create ();
	if (buffer_stat_array == OPC_NIL)
		{
		/* Is the buffer client maintain its stathandle	*/
		/* in the buffer data structure.				*/
		buffer_pool_ptr->stats_used = OPC_FALSE;
		
		for (i = 0; i < OmsC_Buffer_Stat_Number; ++i)
			buffer_pool_ptr->stats [i].used = OPC_FALSE;
		}
	else
		{
		buffer_pool_ptr->stats_used = OPC_TRUE;
		
		for (i = 0; i < OmsC_Buffer_Stat_Number; ++i)
			{
			buffer_pool_ptr->stats [i].used = (*buffer_stat_array) [i].used;
			buffer_pool_ptr->stats [i].shandle = (*buffer_stat_array) [i].shandle;
			}

		/* Initial stat values */
		OMS_STAT_WRITE (buffer_pool_ptr, OmsC_Buffer_Stat_Overflows, 0.0);
		oms_buffer_pool_core_stats_update (buffer_pool_ptr, OPC_FALSE);
		}

	if (LTRACE_BUFFER)
		{
		char	line1 [OMSC_BUFFER_TRACE_STR_LEN];
		char	line2 [OMSC_BUFFER_TRACE_STR_LEN];

		sprintf (line1, "Oms Buffer Pool %screated",
			oms_buffer_pool_trace_name (buffer_pool_ptr));
		strcpy (line2, "Capacity: ");
		strcat (line2, oms_buffer_pool_trace_elements (buffer_pool_ptr,
			buffer_pool_ptr->max_elements));
		strcat (line2, ", ");
		strcat (line2, oms_buffer_pool_trace_units (buffer_pool_ptr,
			buffer_pool_ptr->max_units));
		op_prg_odb_print_major (line1, line2, OPC_NIL);
		}

	if (status_ptr != OPC_NIL)
		*status_ptr = OmsC_Buffer_Create_Success;
	FRET (buffer_pool_ptr);
	}


OmsT_Buffer_Pool_Handle
oms_buffer_subpool_create (OmsT_Buffer_Pool_Handle parent_pool_ptr,
	double 				 max_units_v, 
	double 				 max_elements_v,
	OmsT_Buffer_Insertion_Criteria_Proc insert_proc_v,
	OmsT_Buffer_Stats *	 buffer_stat_array,
	const char *		 pool_name_str,
	void * 				 user_data_ptr_v, 
	OmsT_Buffer_Create * status_ptr)
	{
	return oms_buffer_subpool_create_storage (OPC_NIL, parent_pool_ptr,
		max_units_v, max_elements_v, insert_proc_v, buffer_stat_array,
		pool_name_str, user_data_ptr_v, status_ptr);
	}

OmsT_Buffer_Pool_Handle
oms_buffer_subpool_create_storage (
	OmsT_Buffer_Pool_Handle	pool_storage,
	OmsT_Buffer_Pool_Handle parent_pool_ptr,
	double 				 max_units_v, 
	double 				 max_elements_v,
	OmsT_Buffer_Insertion_Criteria_Proc insert_proc_v,
	OmsT_Buffer_Stats *	 buffer_stat_array,
	const char *		 pool_name_str,
	void * 				 user_data_ptr_v, 
	OmsT_Buffer_Create * status_ptr)
	{
	OmsT_Buffer_Pool *	subpool_ptr;
	int					i;

	FIN (oms_buffer_subpool_create (parent_pool_handle, max_units, max_elements,
		insert_proc, buffer_stat_array, user_data_ptr, status_ptr));

	if (parent_pool_ptr == OPC_NIL)
		{
		if (status_ptr != OPC_NIL)
			*status_ptr = OmsC_Buffer_Create_Invalid_Buffer_Pool;
		FRET (OPC_NIL);
		}

	/* check validity of arguments */
	if (max_units_v < 0) 
		{
		if ((max_units_v != OmsC_Buffer_Infinite) &&
		 	(max_units_v != OmsC_Buffer_Parent_Limit))
			{
			if (status_ptr != OPC_NIL)
				*status_ptr = OmsC_Buffer_Create_Invalid_Unit_Size;
			FRET (OPC_NIL);
			}
		if ((max_units_v == OmsC_Buffer_Infinite) &&
			(parent_pool_ptr->max_units != OmsC_Buffer_Infinite))
			{
			if (status_ptr != OPC_NIL)
				*status_ptr = OmsC_Buffer_Create_Unit_Size_Too_Large;
			FRET (OPC_NIL);
			}
		}
	else
		{
		if ((parent_pool_ptr->max_units != OmsC_Buffer_Infinite) &&
			(max_units_v > parent_pool_ptr->max_units))
			{
			if (status_ptr != OPC_NIL)
				*status_ptr = OmsC_Buffer_Create_Unit_Size_Too_Large;
			FRET (OPC_NIL);
			}
		}

	if (max_elements_v < 0) 
		{
		if ((max_elements_v != OmsC_Buffer_Infinite) &&
		 	(max_elements_v != OmsC_Buffer_Parent_Limit))
			{
			if (status_ptr != OPC_NIL)
				*status_ptr = OmsC_Buffer_Create_Invalid_Element_Size;
			FRET (OPC_NIL);
			}
		if ((max_elements_v == OmsC_Buffer_Infinite) &&
			(parent_pool_ptr->max_elements != OmsC_Buffer_Infinite))
			{
			if (status_ptr != OPC_NIL)
				*status_ptr = OmsC_Buffer_Create_Element_Size_Too_Large;
			FRET (OPC_NIL);
			}
		}
	else
		{
		if ((parent_pool_ptr->max_elements != OmsC_Buffer_Infinite) &&
			(max_elements_v > parent_pool_ptr->max_elements))
			{
			if (status_ptr != OPC_NIL)
				*status_ptr = OmsC_Buffer_Create_Element_Size_Too_Large;
			FRET (OPC_NIL);
			}
		}

	if (pool_storage == OPC_NIL)
		{
		subpool_ptr = (OmsT_Buffer_Pool *)prg_pmo_alloc (omsi_buffer_pool_pmohandle);
		if (subpool_ptr == OPC_NIL)
			{
			if (status_ptr != OPC_NIL)
				*status_ptr = OmsC_Buffer_Create_Memory_Alloc_Failed;
			FRET (OPC_NIL);
			}
		subpool_ptr->allocated = OPC_TRUE;
		}
	else
		{
		subpool_ptr = pool_storage;
		subpool_ptr->allocated = OPC_FALSE;
		}

	subpool_ptr->parent_pool = parent_pool_ptr;
	subpool_ptr->root_pool = parent_pool_ptr->root_pool;
	prg_list_insert (parent_pool_ptr->subpool_list, subpool_ptr,
		prg_list_size (parent_pool_ptr->subpool_list));
	if (max_units_v == OmsC_Buffer_Parent_Limit)
		subpool_ptr->max_units = parent_pool_ptr->max_units;
	else
		subpool_ptr->max_units = max_units_v;
	if (max_elements_v == OmsC_Buffer_Parent_Limit)
		subpool_ptr->max_elements = parent_pool_ptr->max_elements;
	else
		subpool_ptr->max_elements = max_elements_v;
	subpool_ptr->num_units = 0.0;
	subpool_ptr->num_elements = 0.0;
	subpool_ptr->overflows = 0.0;
	subpool_ptr->user_data_ptr = user_data_ptr_v;
	subpool_ptr->size_proc = parent_pool_ptr->size_proc;
	subpool_ptr->destroy_proc = parent_pool_ptr->destroy_proc;
	subpool_ptr->trace_proc = parent_pool_ptr->trace_proc;
	subpool_ptr->element_str = parent_pool_ptr->element_str;
	subpool_ptr->elements_str = parent_pool_ptr->elements_str;
	subpool_ptr->unit_str = parent_pool_ptr->unit_str;
	subpool_ptr->units_str = parent_pool_ptr->units_str;
	/* Prevent unwanted recursion since this is the buffer pool */
	if (insert_proc_v == oms_buffer_pool_criteria_proc)
		subpool_ptr->insert_proc = parent_pool_ptr->insert_proc;
	else
		subpool_ptr->insert_proc = insert_proc_v;
	subpool_ptr->buffer_list = prg_list_create ();
	subpool_ptr->subpool_list = prg_list_create ();
	if (pool_name_str == OPC_NIL)
		subpool_ptr->name = OPC_NIL;
	else
		{
		subpool_ptr->name = (char *)prg_mem_alloc (strlen (pool_name_str)+4);
		sprintf (subpool_ptr->name, "\"%s\" ", pool_name_str);
		}
	if (buffer_stat_array == OPC_NIL)
		{
		subpool_ptr->stats_used = OPC_FALSE;
		
		for (i = 0; i < OmsC_Buffer_Stat_Number; ++i)
			subpool_ptr->stats [i].used = OPC_FALSE;
		}
	else
		{
		subpool_ptr->stats_used = OPC_TRUE;
		
		for (i = 0; i < OmsC_Buffer_Stat_Number; ++i)
			{
			subpool_ptr->stats [i].used = (*buffer_stat_array) [i].used;
			subpool_ptr->stats [i].shandle = (*buffer_stat_array) [i].shandle;
			}

		/* Initial stat values */
		OMS_STAT_WRITE (subpool_ptr, OmsC_Buffer_Stat_Overflows, 0.0);
		oms_buffer_pool_core_stats_update (subpool_ptr, OPC_FALSE);
		}
	

	if (LTRACE_BUFFER)
		{
		char	line1 [OMSC_BUFFER_TRACE_STR_LEN];
		char	line2 [OMSC_BUFFER_TRACE_STR_LEN];

		sprintf (line1, "Oms Buffer Subpool %screated",
			oms_buffer_pool_trace_name (subpool_ptr));
		if (subpool_ptr->parent_pool->name != OPC_NIL)
			{
			strcat (line1, "(parent pool ");
			strcat (line1, subpool_ptr->parent_pool->name);
			strcat (line1, ")");
			}
		strcpy (line2, "Capacity: ");
		strcat (line2, oms_buffer_pool_trace_elements (subpool_ptr,
			subpool_ptr->max_elements));
		strcat (line2, ", ");
		strcat (line2, oms_buffer_pool_trace_units (subpool_ptr,
			subpool_ptr->max_units));
		op_prg_odb_print_major (line1, line2, OPC_NIL);
		}

	if (status_ptr != OPC_NIL)
		*status_ptr = OmsC_Buffer_Create_Success;
	FRET (subpool_ptr);
	}

void * 
oms_buffer_pool_destroy (OmsT_Buffer_Pool_Handle buffer_pool_ptr)
	{
	void *				ret_data_ptr;

	/** Destroy the buffer pool with all of its buffers			**/
	/** Any element currently held is destroyed using the 		**/
	/** destroy proc provided at buffer pool creation time.		**/
	/** Returns the data pointer provided at creation time.		**/
	/** Note: if one wants to also get back the data pointers	**/
	/** for the various buffer, then one should destroy the		**/
	/** buffers manually before destroying the set.				**/
	FIN (oms_buffer_pool_destroy (buffer_pool_handle));

	if (buffer_pool_ptr == OPC_NIL)
		FRET (OPC_NIL);

	ret_data_ptr = buffer_pool_ptr->user_data_ptr;
	oms_buffer_pool_destroy_core (buffer_pool_ptr, OPC_TRUE);

	FRET (ret_data_ptr);
	}


void 
oms_buffer_pool_flush (OmsT_Buffer_Pool_Handle buffer_pool_ptr,
	OmsT_Buffer_Element_Flush_Proc flush_proc, void * user_data_ptr)
	{
	/** Checks elements in all buffers of the pool using the provided 	**/
	/** function. Anything for which the function returns OPC_TRUE is	**/
	/** removed from the buffers.										**/
	FIN (oms_buffer_pool_flush (buffer_pool_handle, flush_proc, user_data_ptr));

	if (buffer_pool_ptr == OPC_NIL)
		FOUT;

	oms_buffer_pool_flush_core (buffer_pool_ptr, flush_proc, 
		user_data_ptr, OPC_TRUE);

	FOUT;
	}


Boolean
oms_buffer_pool_statistic_get (OmsT_Buffer_Pool_Handle buffer_pool_ptr,
	OmsT_Buffer_Stat_Index statistic_index, Stathandle * statistic_handle_ptr)
	{
	/** Returns the specified statistic.							**/
	/** If OPC_FALSE is returned, 'statistic_handle_ptr' is unfiled	**/
	FIN (oms_buffer_pool_statistic_get (buffer_pool_handle, statistic_index,
		statistic_handle_ptr));

	if (buffer_pool_ptr == OPC_NIL)
		FRET (OPC_FALSE);

	if ((statistic_index < 0) || (statistic_index >= OmsC_Buffer_Stat_Number))
		FRET (OPC_FALSE);

	if (buffer_pool_ptr->stats [statistic_index].used == OPC_FALSE)
		FRET (OPC_FALSE);

	*statistic_handle_ptr = buffer_pool_ptr->stats [statistic_index].shandle;
	FRET (OPC_TRUE);
	}

void
oms_buffer_pool_statistic_set (OmsT_Buffer_Pool_Handle	buffer_pool_ptr,
	OmsT_Buffer_Stat_Index statistic_index, Stathandle * statistic_handle_ptr)
	{
	/** if statistic_handle_ptr is OPC_NIL, stop recording stat			**/
	/** otherwise, replace existing stat (if any) with provided one 	**/
	FIN (oms_buffer_pool_statistic_set (buffer_pool_handle, statistic_index,
		statistic_handle_ptr));

	if (buffer_pool_ptr == OPC_NIL)
		FOUT;

	if ((statistic_index < 0) || (statistic_index >= OmsC_Buffer_Stat_Number))
		FOUT;

	if (statistic_handle_ptr == OPC_NIL)
		buffer_pool_ptr->stats [statistic_index].used = OPC_FALSE;
	else
		{
		/* Enable pool-level flag to indicate that 	*/
		/* atleast one statistic will be updated.	*/
		buffer_pool_ptr->stats_used = OPC_TRUE;
		
		buffer_pool_ptr->stats [statistic_index].used = OPC_TRUE;
		buffer_pool_ptr->stats [statistic_index].shandle = *statistic_handle_ptr;
		
		/* Write appropriate initial value */
		switch (statistic_index)
			{
			case OmsC_Buffer_Stat_Overflows:
				op_stat_write (buffer_pool_ptr->stats [statistic_index].shandle,
					buffer_pool_ptr->overflows);
				break;
			case OmsC_Buffer_Stat_Free_Size_Units:
				if (buffer_pool_ptr->max_units == OmsC_Buffer_Infinite)
					op_stat_write (buffer_pool_ptr->stats [statistic_index].shandle,
						0.0);
				else
					op_stat_write (buffer_pool_ptr->stats [statistic_index].shandle,
						(buffer_pool_ptr->max_units - buffer_pool_ptr->num_units));
				break;
			case OmsC_Buffer_Stat_Free_Size_Elements:
				if (buffer_pool_ptr->max_elements == OmsC_Buffer_Infinite)
					op_stat_write (buffer_pool_ptr->stats [statistic_index].shandle,
						0.0);
				else
					op_stat_write (buffer_pool_ptr->stats [statistic_index].shandle,
						(buffer_pool_ptr->max_elements - buffer_pool_ptr->num_elements));
				break;
			case OmsC_Buffer_Stat_Buffer_Size_Units:
				op_stat_write (buffer_pool_ptr->stats [statistic_index].shandle,
					buffer_pool_ptr->num_units);
				break;
			case OmsC_Buffer_Stat_Buffer_Size_Elements:
				op_stat_write (buffer_pool_ptr->stats [statistic_index].shandle,
					buffer_pool_ptr->num_elements);
				break;
			case OmsC_Buffer_Stat_Incoming_Units:
				op_stat_write (buffer_pool_ptr->stats [statistic_index].shandle,
					0.0);
				break;
			case OmsC_Buffer_Stat_Incoming_Elements:
				op_stat_write (buffer_pool_ptr->stats [statistic_index].shandle,
					0.0);
				break;
			case OmsC_Buffer_Stat_Queuing_Delay:
				op_stat_write (buffer_pool_ptr->stats [statistic_index].shandle,
					0.0);
				break;
			}
		}

	FOUT;
	}

void * 
oms_buffer_pool_user_data_get (OmsT_Buffer_Pool_Handle buffer_pool_ptr)
	{
	/* Returns associated user data pointer, if any **/
	FIN (oms_buffer_pool_user_data_get (buffer_pool_handle));

	if (buffer_pool_ptr == OPC_NIL)
		FRET (OPC_NIL);

	FRET (buffer_pool_ptr->user_data_ptr);
	}

void 
oms_buffer_pool_user_data_set (OmsT_Buffer_Pool_Handle buffer_pool_ptr,
	void * user_data_ptr)
	{
	/** Set associated user data pointer **/
	FIN (oms_buffer_pool_user_data_set (buffer_pool_handle, user_data_ptr));

	if (buffer_pool_ptr != OPC_NIL)
		buffer_pool_ptr->user_data_ptr = user_data_ptr; 

	FOUT;
	}


int 
oms_buffer_pool_num_subpools_get (OmsT_Buffer_Pool_Handle buffer_pool_ptr)
	{
	int					size;

	/** Return the number of subpools in the set **/
	FIN (oms_buffer_pool_num_subpools_get (buffer_pool_handle));

	if (buffer_pool_ptr == OPC_NIL)
		FRET (0);

	size = prg_list_size (buffer_pool_ptr->subpool_list);

	FRET (size);
	}

OmsT_Buffer_Pool_Handle 
oms_buffer_pool_subpool_get (OmsT_Buffer_Pool_Handle buffer_pool_ptr, 
	int	subpool_index)
	{
	OmsT_Buffer_Pool *	subpool_ptr;
	int					size;

	/** Retrieve Nth buffer from the set **/
	FIN (oms_buffer_pool_subpool_get (buffer_pool_handle, subpool_index));

	if (buffer_pool_ptr == OPC_NIL)
		FRET (OPC_NIL);

	size = prg_list_size (buffer_pool_ptr->subpool_list);
	if ((subpool_index < 0) || (subpool_index >= size))
		FRET (OPC_NIL);

	subpool_ptr = (OmsT_Buffer_Pool *)
		prg_list_access (buffer_pool_ptr->subpool_list, subpool_index);

	FRET (subpool_ptr);
	}


OmsT_Buffer_Pool_Handle
oms_buffer_pool_parent_pool_get (OmsT_Buffer_Pool_Handle buffer_pool_ptr)
	{
	/** Return the parent pool if any **/
	FIN (oms_buffer_pool_parent_pool_get (buffer_pool_handle));

	if (buffer_pool_ptr == OPC_NIL)
		FRET (OPC_NIL);

	FRET (buffer_pool_ptr->parent_pool);
	}

int 
oms_buffer_pool_num_buffers_get (OmsT_Buffer_Pool_Handle buffer_pool_ptr)
	{
	int					size;

	/** Return the number of buffers in the set **/
	FIN (oms_buffer_pool_num_buffers_get (buffer_pool_handle));

	if (buffer_pool_ptr == OPC_NIL)
		FRET (0);

	size = prg_list_size (buffer_pool_ptr->buffer_list);

	FRET (size);
	}


OmsT_Buffer_Handle 
oms_buffer_pool_buffer_get (OmsT_Buffer_Pool_Handle buffer_pool_ptr, 
	int	buffer_index)
	{
	OmsT_Buffer *		buffer_ptr;
	int					size;

	/** Retrieve Nth buffer from the set **/
	FIN (oms_buffer_pool_buffer_get (buffer_pool, buffer_index));

	if (buffer_pool_ptr == OPC_NIL)
		FRET (OPC_NIL);

	size = prg_list_size (buffer_pool_ptr->buffer_list);
	if ((buffer_index < 0) || (buffer_index >= size))
		FRET (OPC_NIL);

	buffer_ptr = (OmsT_Buffer *)prg_list_access (buffer_pool_ptr->buffer_list,
		buffer_index);

	FRET (buffer_ptr);
	}


double	
oms_buffer_pool_num_elements_get (OmsT_Buffer_Pool_Handle buffer_pool_ptr)
	{
	/** Obtain current number of elements in buffer_pool **/
	FIN (oms_buffer_pool_num_elements_get (buffer_pool_handle));

	if (buffer_pool_ptr == OPC_NIL)
		FRET (0.0);

	FRET (buffer_pool_ptr->num_elements);
	}

double	
oms_buffer_pool_free_elements_get (OmsT_Buffer_Pool_Handle buffer_pool_ptr)
	{
	double	pool_free, parent_free;

	/** Obtain available number of elements in buffer_pool **/
	FIN (oms_buffer_pool_free_elements_get (buffer_pool_handle));

	if (buffer_pool_ptr == OPC_NIL)
		FRET (0.0);

	if (buffer_pool_ptr->max_elements == OmsC_Buffer_Infinite)
		FRET (OmsC_Buffer_Infinite);

	pool_free = (buffer_pool_ptr->max_elements - buffer_pool_ptr->num_elements);
	if (buffer_pool_ptr->parent_pool != OPC_NIL)
		{
		parent_free = oms_buffer_pool_free_elements_get_core (buffer_pool_ptr->parent_pool);
		if ((parent_free != OmsC_Buffer_Infinite) &&
			(parent_free < pool_free))
			pool_free = parent_free;
		}
	FRET (pool_free);
	}

double
oms_buffer_pool_max_elements_get (OmsT_Buffer_Pool_Handle buffer_pool_ptr)
	{
	/** Obtain maximum capacity based on creation specs **/
	FIN (oms_buffer_pool_max_elements_get (buffer_pool_handle));

	if (buffer_pool_ptr == OPC_NIL)
		FRET (0.0);

	FRET (buffer_pool_ptr->max_elements);
	}

double 
oms_buffer_pool_num_units_get (OmsT_Buffer_Pool_Handle buffer_pool_ptr)
	{
	/** Obtain current number of units in buffer_pool **/
	FIN (oms_buffer_pool_num_units_get (buffer_pool_handle));

	if (buffer_pool_ptr == OPC_NIL)
		FRET (0.0);

	FRET (buffer_pool_ptr->num_units);
	}


double 
oms_buffer_pool_free_units_get (OmsT_Buffer_Pool_Handle buffer_pool_ptr)
	{
	double	pool_free, parent_free;

	/** Obtain available number of units in buffer_pool **/
	/** This will be the minimum available space in		**/
	/** the pool and its parents.						**/
	FIN (oms_buffer_pool_free_units_get (buffer_pool_handle));

	if (buffer_pool_ptr == OPC_NIL)
		FRET (0.0);

	if (buffer_pool_ptr->max_units == OmsC_Buffer_Infinite)
		FRET (OmsC_Buffer_Infinite);

	pool_free = (buffer_pool_ptr->max_units - buffer_pool_ptr->num_units);

	if (buffer_pool_ptr->parent_pool != OPC_NIL)
		{
		parent_free = oms_buffer_pool_free_units_get_core (buffer_pool_ptr->parent_pool);

		if ((parent_free != OmsC_Buffer_Infinite) &&
			(parent_free < pool_free))
			pool_free = parent_free;
		}

	FRET (pool_free);
	}


double
oms_buffer_pool_max_units_get (OmsT_Buffer_Pool_Handle buffer_pool_ptr)
	{
	/** Obtain maximum capacity based on creation specs **/
	FIN (oms_buffer_pool_max_units_get (buffer_pool_handle));

	if (buffer_pool_ptr == OPC_NIL)
		FRET (0.0);

	FRET (buffer_pool_ptr->max_units);
	}

void
oms_buffer_pool_report (OmsT_Buffer_Pool_Handle buffer_pool_ptr,
	const char * header_str)
	{
	char	line1 [OMSC_BUFFER_TRACE_STR_LEN];
	char	line2 [OMSC_BUFFER_TRACE_STR_LEN];
	char	line3 [OMSC_BUFFER_TRACE_STR_LEN];
	char	line4 [OMSC_BUFFER_TRACE_STR_LEN];
	int		num_subpools, num_buffers;

	/** Generate detailed report on the pool for ODB output 	**/
	FIN (oms_buffer_pool_report (buffer_pool_handle, header_str));

	if (buffer_pool_ptr == OPC_NIL)
		FOUT;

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
	strcat (line3, ", ");
	strcat (line3, oms_buffer_pool_trace_units (buffer_pool_ptr,
		buffer_pool_ptr->num_units));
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


OmsT_Buffer_Handle	
oms_buffer_create (
	OmsT_Buffer_Pool_Handle	buffer_pool_ptr,
	double	max_units_v,    /* Maximum number or OmsC_Buffer_Infinite */
	double	max_elements_v, /* Maximum number or OmsC_Buffer_Infinite */
	OmsT_Buffer_Insertion_Criteria_Proc	insert_proc_v,
	OmsT_Buffer_Stats *	 buffer_stat_array,
	const char *		 buffer_name_str,
	void *				 user_data_ptr_v,
	OmsT_Buffer_Create * status_ptr,
	OmsT_Buffer_Elements_Factor_Proc elements_factor_proc_v)
	{
	return oms_buffer_create_storage (OPC_NIL, buffer_pool_ptr,
		max_units_v, max_elements_v, insert_proc_v, buffer_stat_array,
		buffer_name_str, user_data_ptr_v, status_ptr, elements_factor_proc_v);
	}

OmsT_Buffer_Handle	
oms_buffer_create_storage (
	OmsT_Buffer_Handle	buffer_storage,
	OmsT_Buffer_Pool_Handle	buffer_pool_ptr,
	double	max_units_v,    /* Maximum number or OmsC_Buffer_Infinite */
	double	max_elements_v, /* Maximum number or OmsC_Buffer_Infinite */
	OmsT_Buffer_Insertion_Criteria_Proc	insert_proc_v,
	OmsT_Buffer_Stats *	 buffer_stat_array,
	const char *		 buffer_name_str,
	void *				 user_data_ptr_v,
	OmsT_Buffer_Create * status_ptr,
	OmsT_Buffer_Elements_Factor_Proc elements_factor_proc_v)
	{
	OmsT_Buffer *		buffer_ptr;
	int 				i;

	/** Create and initialize a buffer	**/
	FIN (oms_buffer_create (buffer_pool_handle, max_units_size, max_elementst_size,
		insert_proc, buffer_stat_ptr, elements_factor_proc_v));

	if (buffer_pool_ptr == OPC_NIL)
		{
		if (status_ptr != OPC_NIL)
			*status_ptr = OmsC_Buffer_Create_Invalid_Buffer_Pool;
		FRET (OPC_NIL);
		}

	/* check validity of arguments */
	if (max_units_v < 0) 
		{
		if ((max_units_v != OmsC_Buffer_Infinite) &&
		 	(max_units_v != OmsC_Buffer_Parent_Limit))
			{
			if (status_ptr != OPC_NIL)
				*status_ptr = OmsC_Buffer_Create_Invalid_Unit_Size;
			FRET (OPC_NIL);
			}
		if ((max_units_v == OmsC_Buffer_Infinite) &&
			(buffer_pool_ptr->max_units != OmsC_Buffer_Infinite))
			{
			if (status_ptr != OPC_NIL)
				*status_ptr = OmsC_Buffer_Create_Unit_Size_Too_Large;
			FRET (OPC_NIL);
			}
		}
	else
		{
		if ((buffer_pool_ptr->max_units != OmsC_Buffer_Infinite) &&
			(max_units_v > buffer_pool_ptr->max_units))
			{
			if (status_ptr != OPC_NIL)
				*status_ptr = OmsC_Buffer_Create_Unit_Size_Too_Large;
			FRET (OPC_NIL);
			}
		}

	if (max_elements_v < 0) 
		{
		if ((max_elements_v != OmsC_Buffer_Infinite) &&
		 	(max_elements_v != OmsC_Buffer_Parent_Limit))
			{
			if (status_ptr != OPC_NIL)
				*status_ptr = OmsC_Buffer_Create_Invalid_Element_Size;
			FRET (OPC_NIL);
			}
		if ((max_elements_v == OmsC_Buffer_Infinite) &&
			(buffer_pool_ptr->max_elements != OmsC_Buffer_Infinite))
			{
			if (status_ptr != OPC_NIL)
				*status_ptr = OmsC_Buffer_Create_Element_Size_Too_Large;
			FRET (OPC_NIL);
			}
		}
	else
		{
		if ((buffer_pool_ptr->max_elements != OmsC_Buffer_Infinite) &&
			(max_elements_v > buffer_pool_ptr->max_elements))
			{
			if (status_ptr != OPC_NIL)
				*status_ptr = OmsC_Buffer_Create_Element_Size_Too_Large;
			FRET (OPC_NIL);
			}
		}

	if (buffer_storage == OPC_NIL)
		{
		buffer_ptr = (OmsT_Buffer *)prg_pmo_alloc (omsi_buffer_pmohandle);
		if (buffer_ptr == OPC_NIL)
			{
			if (status_ptr != OPC_NIL)
				*status_ptr = OmsC_Buffer_Create_Memory_Alloc_Failed;
			FRET (OPC_NIL);
			}
		buffer_ptr->allocated = OPC_TRUE;
		}
	else
		{
		buffer_ptr = buffer_storage;
		buffer_ptr->allocated = OPC_FALSE;
		}

	if (max_units_v == OmsC_Buffer_Parent_Limit)
		buffer_ptr->max_units = buffer_pool_ptr->max_units;
	else
		buffer_ptr->max_units = max_units_v;
	if (max_elements_v == OmsC_Buffer_Parent_Limit)
		buffer_ptr->max_elements = buffer_pool_ptr->max_elements;
	else
		buffer_ptr->max_elements = max_elements_v;
	buffer_ptr->num_units = 0.0;
	buffer_ptr->num_elements = 0.0;
	buffer_ptr->overflows = 0.0;
	buffer_ptr->user_data_ptr = user_data_ptr_v;
	if (insert_proc_v == oms_buffer_pool_criteria_proc)
		buffer_ptr->insert_proc = buffer_pool_ptr->insert_proc;
	else
		buffer_ptr->insert_proc = insert_proc_v;

	buffer_ptr->factor_proc  = elements_factor_proc_v;

	buffer_ptr->element_list = prg_list_create ();
	if (buffer_name_str == OPC_NIL)
		buffer_ptr->name = OPC_NIL;
	else
		{
		buffer_ptr->name = (char *)prg_mem_alloc (strlen (buffer_name_str)+4);
		sprintf (buffer_ptr->name, "\"%s\" ", buffer_name_str);
		}
			
	if (buffer_stat_array == OPC_NIL)
		{
		buffer_ptr->stats_used = OPC_FALSE;
		
		for (i = 0; i < OmsC_Buffer_Stat_Number; ++i)
			buffer_ptr->stats [i].used = OPC_FALSE;
		}
	else
		{
		buffer_ptr->stats_used = OPC_TRUE;
		
		for (i = 0; i < OmsC_Buffer_Stat_Number; ++i)
			{
			buffer_ptr->stats [i].used = (*buffer_stat_array) [i].used;
			buffer_ptr->stats [i].shandle = (*buffer_stat_array) [i].shandle;

			/* Put a stat data block in place to support delay variation */
			if (i == OmsC_Buffer_Stat_Queuing_Delay_Dev)
				buffer_ptr->stat_data_ptr = oms_stat_info_create () ;
			}
		
		/* Initial stat values */
		OMS_STAT_WRITE (buffer_ptr, OmsC_Buffer_Stat_Overflows, 0.0);
		oms_buffer_core_stats_update (buffer_ptr, OPC_FALSE);
		}

	buffer_ptr->parent_pool = buffer_pool_ptr;
	buffer_ptr->root_pool = buffer_pool_ptr->root_pool;
	prg_list_insert (buffer_pool_ptr->buffer_list, buffer_ptr,
		prg_list_size (buffer_pool_ptr->buffer_list));

	if (LTRACE_BUFFER)
		{
		char	line1 [OMSC_BUFFER_TRACE_STR_LEN];
		char	line2 [OMSC_BUFFER_TRACE_STR_LEN];

		sprintf (line1, "Oms Buffer %screated",
			oms_buffer_trace_name (buffer_ptr));
		if (buffer_ptr->parent_pool->name != OPC_NIL)
			{
			strcat (line1, " (parent pool ");
			strcat (line1, buffer_ptr->parent_pool->name);
			strcat (line1, ")");
			}
		strcpy (line2, "Capacity: ");
		strcat (line2, oms_buffer_trace_elements (buffer_ptr,
			buffer_ptr->max_elements));
		strcat (line2, ", ");
		strcat (line2, oms_buffer_trace_units (buffer_ptr,
			buffer_ptr->max_units));
		op_prg_odb_print_major (line1, line2, OPC_NIL);
		}

	if (status_ptr != OPC_NIL)
		*status_ptr = OmsC_Buffer_Create_Success;
	FRET (buffer_ptr);
	}

OmsT_Buffer_Insert 
#if defined (__cplusplus) /* don't need name of unused arguments */
oms_buffer_pool_criteria_proc (OmsT_Buffer_Handle, void *, void *, double, void *)
#else
oms_buffer_pool_criteria_proc (OmsT_Buffer_Handle buffer_handle, 
	void * insert_element, 
	void * existing_element, double existing_enqueued, void * data_ptr)
#endif
	{
	/** Dummy routine used to indicate that a buffer should use what	**/
	/** was set for the buffer pool.									**/
	/** Shouldn't be invoked, but just in case, just act as FIFO.		**/
	FIN (oms_buffer_pool_criteria_proc (buffer_handle, insert_element, 
		existing_element, existing_enqueud, data_ptr));

	FRET (OmsC_Buffer_Insert_After);
	}

	
void * 
oms_buffer_destroy (OmsT_Buffer_Handle buffer_ptr)
	{
	OmsT_Buffer_Pool *	buffer_pool_ptr;
	void *			ret_data_ptr;

	/** Destroy the buffer	**/
	/** Any packet currently held is destroyed using the provided function	**/
	FIN (oms_buffer_destroy (buffer_handle));

	if (buffer_ptr == OPC_NIL)
		FRET (OPC_NIL);

	buffer_pool_ptr = buffer_ptr->parent_pool;
	ret_data_ptr = buffer_ptr->user_data_ptr;

	oms_buffer_destroy_core (buffer_ptr, 
		buffer_pool_ptr->destroy_proc, OPC_TRUE);

	FRET (ret_data_ptr);
	}


OmsT_Buffer_Pool_Handle
oms_buffer_parent_pool_get (OmsT_Buffer_Handle buffer_ptr)
	{
	/** Return the parent pool if any **/
	FIN (oms_buffer_parent_pool_get (buffer_handle));

	if (buffer_ptr == OPC_NIL)
		FRET (OPC_NIL);

	FRET (buffer_ptr->parent_pool);
	}

Boolean
oms_buffer_statistic_get (OmsT_Buffer_Handle buffer_ptr,
	OmsT_Buffer_Stat_Index statistic_index, Stathandle * statistic_handle_ptr)
	{
	/** Returns the specified statistic.							**/
	/** If OPC_FALSE is returned, 'statistic_handle_ptr' is unfiled	**/
	FIN (oms_buffer_statistic_get (buffer_handle, statistic_index,
		statistic_handle_ptr));

	if (buffer_ptr == OPC_NIL)
		FRET (OPC_FALSE);

	if ((statistic_index < 0) || (statistic_index >= OmsC_Buffer_Stat_Number))
		FRET (OPC_FALSE);

	if (buffer_ptr->stats [statistic_index].used == OPC_FALSE)
		FRET (OPC_FALSE);

	*statistic_handle_ptr = buffer_ptr->stats [statistic_index].shandle;
	FRET (OPC_TRUE);
	}


void
oms_buffer_statistic_set (OmsT_Buffer_Handle buffer_ptr,
	OmsT_Buffer_Stat_Index statistic_index, Stathandle * statistic_handle_ptr)
	{
	/** if statistic_handle_ptr is OPC_NIL, stop recording stat			**/
	/** otherwise, replace existing stat (if any) with provided one 	**/
	FIN (oms_buffer_statistic_set (buffer_handle, statistic_index,
		statistic_handle_ptr));

	if (buffer_ptr == OPC_NIL)
		FOUT;

	if ((statistic_index < 0) || (statistic_index >= OmsC_Buffer_Stat_Number))
		FOUT;

	if (statistic_handle_ptr == OPC_NIL)
		buffer_ptr->stats [statistic_index].used = OPC_FALSE;
	else
		{
		/* Enable a buffer-level flag to indicate	*/
		/* that atleast one statistic will be used.	*/
		buffer_ptr->stats_used = OPC_TRUE;
		
		buffer_ptr->stats [statistic_index].used = OPC_TRUE;
		buffer_ptr->stats [statistic_index].shandle = *statistic_handle_ptr;
		/* Write appropriate initial value */
		switch (statistic_index)
			{
			case OmsC_Buffer_Stat_Overflows:
				op_stat_write (buffer_ptr->stats [statistic_index].shandle,
					buffer_ptr->overflows);
				break;
			case OmsC_Buffer_Stat_Free_Size_Units:
				if (buffer_ptr->max_units == OmsC_Buffer_Infinite)
					op_stat_write (buffer_ptr->stats [statistic_index].shandle,
						0.0);
				else
					op_stat_write (buffer_ptr->stats [statistic_index].shandle,
						(buffer_ptr->max_units - buffer_ptr->num_units));
				break;
			case OmsC_Buffer_Stat_Free_Size_Elements:
				if (buffer_ptr->max_elements == OmsC_Buffer_Infinite)
					op_stat_write (buffer_ptr->stats [statistic_index].shandle,
						0.0);
				else
					op_stat_write (buffer_ptr->stats [statistic_index].shandle,
						(buffer_ptr->max_elements - buffer_ptr->num_elements));
				break;
			case OmsC_Buffer_Stat_Buffer_Size_Units:
				op_stat_write (buffer_ptr->stats [statistic_index].shandle,
					buffer_ptr->num_units);
				break;
			case OmsC_Buffer_Stat_Buffer_Size_Elements:
				op_stat_write (buffer_ptr->stats [statistic_index].shandle,
					buffer_ptr->num_elements);
				break;
			case OmsC_Buffer_Stat_Incoming_Units:
				op_stat_write (buffer_ptr->stats [statistic_index].shandle,
					0.0);
				break;
			case OmsC_Buffer_Stat_Incoming_Elements:
				op_stat_write (buffer_ptr->stats [statistic_index].shandle,
					0.0);
				break;
			case OmsC_Buffer_Stat_Queuing_Delay:
				op_stat_write (buffer_ptr->stats [statistic_index].shandle,
					0.0);
				break;
			}
		}

	FOUT;
	}

void * 
oms_buffer_user_data_get (OmsT_Buffer_Handle buffer_ptr)
	{
	/** Retrieve user data associated with buffer, if any **/
	FIN (oms_buffer_user_data_get (buffer_handle));

	if (buffer_ptr == OPC_NIL)
		FRET (OPC_NIL);

	FRET (buffer_ptr->user_data_ptr);
	}


void 
oms_buffer_user_data_set (OmsT_Buffer_Handle buffer_ptr, void * user_data_ptr)
	{
	/** Set associated user data pointer **/
	FIN (oms_buffer_user_data_set (buffer_handle, user_data_ptr));

	if (buffer_ptr != OPC_NIL)
		buffer_ptr->user_data_ptr = user_data_ptr; 

	FOUT;
	}

OmsT_Buffer_Pool_Handle 
oms_buffer_pool_get (OmsT_Buffer_Handle buffer_ptr)
	{
	/** Obtain set containing a given buffer */
	FIN (oms_buffer_pool_get (buffer_handle));

	if (buffer_ptr == OPC_NIL)
		FRET (OPC_NIL);

	FRET (buffer_ptr->parent_pool);
	}


OmsT_Buffer_Enqueue	
oms_buffer_enqueue (OmsT_Buffer_Handle buffer_ptr, 
	void * element, void * insert_data_ptr, double insert_time)
	{
	OmsT_Buffer_Pool *		buffer_pool_ptr;
	OmsT_Buffer_Pool *		parent_pool_ptr;
	int						insert_pos, elements_x_factor;
	double					element_size;
	OmsT_Buffer_Element *	buffer_element;

	/** Attempt to enqueue an element 					**/
	/** Returns appropriate value to indicate result	**/
	FIN (oms_buffer_enqueue (buffer_handle, element, insert_data_ptr));

	if (buffer_ptr == OPC_NIL)
		FRET (OmsC_Buffer_Enqueue_Null_Handle);

	if (element == OPC_NIL)
		FRET (OmsC_Buffer_Enqueue_Null_Element);

	buffer_pool_ptr = buffer_ptr->parent_pool;

	/* By default, place at the end of the list */
	insert_pos = (int)(buffer_ptr->num_elements);

	if (buffer_ptr->factor_proc != (OmsT_Buffer_Elements_Factor_Proc)OPC_NIL)
		elements_x_factor = (*buffer_ptr->factor_proc)(element);
	else
		elements_x_factor = 1;
	
	/* If needed, use insertion proc to figure out where to insert */
	if (buffer_ptr->insert_proc != (OmsT_Buffer_Insertion_Criteria_Proc)OPC_NIL)
		{
		OmsT_Buffer_Insert	criteria_result;

		if (insert_pos == 0)
			{
			/* buffer currently empty, still invoke the proc	*/
			/* in case the check does not involve an existing	*/
			/* element.											*/
			criteria_result = (*buffer_ptr->insert_proc)(buffer_ptr, 
				element, OPC_NIL, -1.0, insert_data_ptr);
			switch (criteria_result)
				{
				case OmsC_Buffer_Insert_Ignore_Element:
					{
					/* No changes, no stat recording */
					if (LTRACE_BUFFER)
						{
						char	line1 [OMSC_BUFFER_TRACE_STR_LEN];
	
						sprintf (line1, 
							"Oms Buffer %s: enqueuing %s %s: ignored based on criteria proc",
							oms_buffer_trace_name (buffer_ptr),
							buffer_ptr->parent_pool->element_str,
							oms_buffer_trace_element (buffer_ptr, element));
						op_prg_odb_print_major (line1, OPC_NIL);
						}
	
					FRET (OmsC_Buffer_Enqueue_Insert_Criteria_Ignore);
					}
				case OmsC_Buffer_Insert_Elements_Overflow:
					{
					/* No changes, but record the overflow */
					if (buffer_ptr->stats_used)
						oms_buffer_overflow_stats_update (buffer_ptr);
					
					if (LTRACE_BUFFER)
						{
						char	line1 [OMSC_BUFFER_TRACE_STR_LEN];
	
						sprintf (line1, 
							"Oms Buffer %s: enqueuing %s %s: dropped: full queue (%s)",
							oms_buffer_trace_name (buffer_ptr),
							buffer_ptr->parent_pool->element_str,
							oms_buffer_trace_element (buffer_ptr, element),
							buffer_ptr->parent_pool->elements_str);
						op_prg_odb_print_major (line1, OPC_NIL);
						}
					FRET (OmsC_Buffer_Enqueue_Elements_Overflow);
					}
				case OmsC_Buffer_Insert_Units_Overflow:
					{
					/* No changes, but record the overflow */
					if (buffer_ptr->stats_used)
						oms_buffer_overflow_stats_update (buffer_ptr);
					
					if (LTRACE_BUFFER)
						{
						char	line1 [OMSC_BUFFER_TRACE_STR_LEN];
	
						sprintf (line1, 
							"Oms Buffer %s: enqueuing %s %s: dropped: full queue (%s)",
							oms_buffer_trace_name (buffer_ptr),
							buffer_ptr->parent_pool->element_str,
							oms_buffer_trace_element (buffer_ptr, element),
							buffer_ptr->parent_pool->units_str);
						op_prg_odb_print_major (line1, OPC_NIL);
						}
					FRET (OmsC_Buffer_Enqueue_Units_Overflow);
					}
				}
			}
		else
			{
			Boolean	keep_going = OPC_TRUE;
			/* Move towards the head of the queue, stopping as	*/
			/* soon as a definitive position is indicated or 	*/
			/* new element should be dropped.					*/
			while (keep_going && (insert_pos > 0))
				{
				buffer_element = (OmsT_Buffer_Element *)
					prg_list_access (buffer_ptr->element_list, insert_pos-1);
				criteria_result = (*buffer_ptr->insert_proc)(buffer_ptr, 
					element, buffer_element->element, 
					buffer_element->enqueue_time, insert_data_ptr);
				switch (criteria_result)
					{
					case OmsC_Buffer_Insert_Before:
						{
						/* Insert one pos to the left.			*/
						--insert_pos;
						keep_going = OPC_FALSE;
						break;
						}
					case OmsC_Buffer_Insert_After:
						{
						/* Insert at current position.			*/
						keep_going = OPC_FALSE;
						break;
						}
					case OmsC_Buffer_Insert_Continue:
						{
						/* Keep moving towards the head of the	*/
						/* queue.								*/
						--insert_pos;
						break;
						}
					case OmsC_Buffer_Insert_Ignore_Element:
						{
						/* No changes, no stat recording */
						if (LTRACE_BUFFER)
							{
							char	line1 [OMSC_BUFFER_TRACE_STR_LEN];
		
							sprintf (line1, 
								"Oms Buffer %s: enqueuing %s %s: ignored based on criteria proc",
								oms_buffer_trace_name (buffer_ptr),
								buffer_ptr->parent_pool->element_str,
								oms_buffer_trace_element (buffer_ptr, element));
								op_prg_odb_print_major (line1, OPC_NIL);
							}
						FRET (OmsC_Buffer_Enqueue_Insert_Criteria_Ignore);
						}
					case OmsC_Buffer_Insert_Elements_Overflow:
						{
						/* No changes, but record the overflow */
						if (buffer_ptr->stats_used)
							oms_buffer_overflow_stats_update (buffer_ptr);
						
						if (LTRACE_BUFFER)
							{
							char	line1 [OMSC_BUFFER_TRACE_STR_LEN];
		
							sprintf (line1, 
								"Oms Buffer %s: enqueuing %s %s: dropped: full queue (%s)",
								oms_buffer_trace_name (buffer_ptr),
								buffer_ptr->parent_pool->element_str,
								oms_buffer_trace_element (buffer_ptr, element),
								buffer_ptr->parent_pool->elements_str);
							op_prg_odb_print_major (line1, OPC_NIL);
							}
						FRET (OmsC_Buffer_Enqueue_Elements_Overflow);
						}
					case OmsC_Buffer_Insert_Units_Overflow:
						{
						/* No changes, but record the overflow */
						if (buffer_ptr->stats_used)
							oms_buffer_overflow_stats_update (buffer_ptr);
						
						if (LTRACE_BUFFER)
							{
							char	line1 [OMSC_BUFFER_TRACE_STR_LEN];
		
							sprintf (line1, 
								"Oms Buffer %s: enqueuing %s %s: dropped: full queue (%s)",
								oms_buffer_trace_name (buffer_ptr),
								buffer_ptr->parent_pool->element_str,
								oms_buffer_trace_element (buffer_ptr, element),
								buffer_ptr->parent_pool->units_str);
							op_prg_odb_print_major (line1, OPC_NIL);
							}
						FRET (OmsC_Buffer_Enqueue_Units_Overflow);
						}
					}
				}
			}
		}

	/* Check if space sufficient (this is done after the insertion proc	*/
   	/* because it might result in the element being dropped.				*/
	element_size = (*buffer_pool_ptr->size_proc) (element);

	/* Need to be allowed to insert an element, both at the	*/
	/* buffer and at the set level.							*/
	if ((buffer_ptr->num_elements == buffer_ptr->max_elements) ||
		(buffer_pool_ptr->num_elements == buffer_pool_ptr->max_elements))
		{
		if (buffer_ptr->stats_used)
			oms_buffer_overflow_stats_update (buffer_ptr);
		
		if (LTRACE_BUFFER)
			{
			char	line1 [OMSC_BUFFER_TRACE_STR_LEN];

			sprintf (line1, 
				"Oms Buffer %s: enqueuing %s %s: dropped: full queue (%s)",
				oms_buffer_trace_name (buffer_ptr),
				buffer_ptr->parent_pool->element_str,
				oms_buffer_trace_element (buffer_ptr, element),
				buffer_ptr->parent_pool->elements_str);
			op_prg_odb_print_major (line1, OPC_NIL);
			}
		FRET (OmsC_Buffer_Enqueue_Elements_Overflow);
		}

	/* Need to be allowed to insert the units, both at the	*/
	/* buffer and at the set level.							*/
	if (((buffer_ptr->max_units != OmsC_Buffer_Infinite) && 
			(buffer_ptr->num_units + element_size > buffer_ptr->max_units)) ||
		((buffer_pool_ptr->max_units != OmsC_Buffer_Infinite) &&
			(buffer_pool_ptr->num_units + element_size > buffer_pool_ptr->max_units)))
		{
		if (buffer_ptr->stats_used)		
			oms_buffer_overflow_stats_update (buffer_ptr);
		
		if (LTRACE_BUFFER)
			{
			char	line1 [OMSC_BUFFER_TRACE_STR_LEN];

			sprintf (line1, 
				"Oms Buffer %s: enqueuing %s %s: dropped: full queue (%s)",
				oms_buffer_trace_name (buffer_ptr),
				buffer_ptr->parent_pool->element_str,
				oms_buffer_trace_element (buffer_ptr, element),
				buffer_ptr->parent_pool->units_str);
			op_prg_odb_print_major (line1, OPC_NIL);
			}
		FRET (OmsC_Buffer_Enqueue_Units_Overflow);
		}

	buffer_element = (OmsT_Buffer_Element *)
		prg_pmo_alloc (omsi_buffer_element_pmohandle);
	if (buffer_element == OPC_NIL)
		{
		if (LTRACE_BUFFER)
			{
			char	line1 [OMSC_BUFFER_TRACE_STR_LEN];

			sprintf (line1, 
				"Oms Buffer %s: enqueuing %s %s: dropped: memory allocation failure",
				oms_buffer_trace_name (buffer_ptr),
				buffer_ptr->parent_pool->element_str,
				oms_buffer_trace_element (buffer_ptr, element));
			op_prg_odb_print_major (line1, OPC_NIL);
			}
		FRET (OmsC_Buffer_Enqueue_Memory_Alloc_Failed);
		}
	
	/* Update 'in-size' statistics, which measure queue sizes as seen   */
	/* by arriving packets.  This needs to be done before updating		*/
	/* regular size variables.  										*/
	OMS_STAT_WRITE (buffer_ptr, 
		OmsC_Buffer_Stat_Incoming_Units, buffer_ptr->num_units);
	OMS_STAT_WRITE (buffer_ptr, 
		OmsC_Buffer_Stat_Incoming_Elements, buffer_ptr->num_elements);
	
	/* Update all enclosing pools */
	parent_pool_ptr = buffer_pool_ptr;
	do
		{
		OMS_STAT_WRITE (parent_pool_ptr, 
			OmsC_Buffer_Stat_Incoming_Units, parent_pool_ptr->num_units);
		OMS_STAT_WRITE (parent_pool_ptr, 
			OmsC_Buffer_Stat_Incoming_Elements, parent_pool_ptr->num_elements);
		parent_pool_ptr = parent_pool_ptr->parent_pool;
		}
	while (parent_pool_ptr != OPC_NIL);

	/* insert element and update internal counters */
	buffer_element->element 		= element;
	buffer_element->enqueue_time 	= insert_time;
	prg_list_insert (buffer_ptr->element_list, buffer_element, insert_pos);
	
	buffer_ptr->num_elements 		+= 1.0 * (double) elements_x_factor;
	buffer_ptr->num_units 			+= element_size;
	oms_buffer_pool_update (buffer_pool_ptr, elements_x_factor, element_size);

	/* Update usage stats on packet enqueue */
	if (buffer_ptr->stats_used)	
		oms_buffer_core_stats_update_t (buffer_ptr, OPC_TRUE, insert_time);

	if (LTRACE_BUFFER)
		{
		char	line1 [OMSC_BUFFER_TRACE_STR_LEN];
		char	line2 [OMSC_BUFFER_TRACE_STR_LEN];

		sprintf (line1, 
			"Oms Buffer %s: %s %s enqueued",
			oms_buffer_trace_name (buffer_ptr),
			buffer_ptr->parent_pool->element_str,
			oms_buffer_trace_element (buffer_ptr, element));
		strcpy (line2, "Buffer content: ");
		strcat (line2, oms_buffer_trace_elements (buffer_ptr,
			buffer_ptr->num_elements));
		strcat (line2, ", ");
		strcat (line2, oms_buffer_trace_units (buffer_ptr,
			buffer_ptr->num_units));
		op_prg_odb_print_major (line1, line2, OPC_NIL);
		}

	FRET (OmsC_Buffer_Enqueue_Success);
	}

void *
oms_buffer_access (OmsT_Buffer_Handle buffer_ptr, int index,
	double * insertion_time_ptr)
	{
	OmsT_Buffer_Element *	buffer_element;

	/** Returns the element 'index' positions from the head of the buffer	**/
	/** , or OPC_NIL the buffer is empty.									**/
	/** If an element is found, the insertion time is also returned.			**/
	FIN (oms_buffer_access (buffer_handle, index, insertion_time_ptr));

	if (buffer_ptr == OPC_NIL)
		FRET (OPC_NIL);

	if (index < 0)
		FRET (OPC_NIL);

	if (buffer_ptr->num_elements <= index)
		FRET (OPC_NIL);

	buffer_element = (OmsT_Buffer_Element *)
		prg_list_access (buffer_ptr->element_list, index);

	if (insertion_time_ptr != OPC_NIL)
		*insertion_time_ptr = buffer_element->enqueue_time;

	FRET (buffer_element->element);
	}


void * 
oms_buffer_dequeue (OmsT_Buffer_Handle buffer_ptr, int index, 
	double pkt_dequeue_time)
	{
	OmsT_Buffer_Pool *		buffer_pool_ptr;
	OmsT_Buffer_Element *	buffer_element;
	void *					element;
	double					element_size;
	double					queuing_delay;
	double        			del_dev ;
	int                     elements_x_factor;

	/** Remove and return element 'index' position from	**/
	/** from the head of the buffer. 					**/
	/** Returns OPC_NIL if empty 						**/
	FIN (oms_buffer_dequeue (buffer_handle, index));

	if (buffer_ptr == OPC_NIL)
		FRET (OPC_NIL);

	if (index < 0)
		FRET (OPC_NIL);

	if (buffer_ptr->num_elements <= index)
		FRET (OPC_NIL);

	buffer_pool_ptr = buffer_ptr->parent_pool;
	
	buffer_element 	= (OmsT_Buffer_Element *)
		prg_list_remove (buffer_ptr->element_list, index);
	element = buffer_element->element;
	
	/* Determine the element multiplication factor */
	if (buffer_ptr->factor_proc != (OmsT_Buffer_Elements_Factor_Proc)OPC_NIL)
		elements_x_factor = (*buffer_ptr->factor_proc)(element);
	else
		elements_x_factor = 1;
	
	buffer_ptr->num_elements -= (1.0 * (double) elements_x_factor);
	element_size = (*buffer_pool_ptr->size_proc)(element);
	buffer_ptr->num_units -= element_size;
	oms_buffer_pool_update (buffer_pool_ptr, -(elements_x_factor), -element_size);
	queuing_delay = pkt_dequeue_time - buffer_element->enqueue_time;

	/* Update usage stats on packet dequeue */
	if (buffer_ptr->stats_used)
		oms_buffer_core_stats_update_t (buffer_ptr, OPC_TRUE, pkt_dequeue_time);
	
	/* Write statistics for queuing delay */
	OMS_STAT_WRITE_T (buffer_ptr, pkt_dequeue_time,
		OmsC_Buffer_Stat_Queuing_Delay, queuing_delay);

	if (buffer_ptr->stats [OmsC_Buffer_Stat_Queuing_Delay_Dev].used)
		{
		/* Add next sample and get the current point estimate of the mean delay */
		oms_stat_sample_add (buffer_ptr->stat_data_ptr, queuing_delay) ;

		/* Compute the point estimate of delay variation, aka as deviation or jitter */
		del_dev = oms_stat_point_deviance_obtain (buffer_ptr->stat_data_ptr,queuing_delay);
   
		/* Write statistics for queuing delay variation */
		OMS_STAT_WRITE_T (buffer_ptr, pkt_dequeue_time,
			OmsC_Buffer_Stat_Queuing_Delay_Dev, del_dev);
		}
	
	do
		{
		/* Write queuing delay statistic */
		OMS_STAT_WRITE_T (buffer_pool_ptr, pkt_dequeue_time,
			OmsC_Buffer_Stat_Queuing_Delay, queuing_delay);
		
		/* Write queue delay variation statistic */
	    OMS_STAT_WRITE_T (buffer_pool_ptr, pkt_dequeue_time,
		    OmsC_Buffer_Stat_Queuing_Delay_Dev,del_dev);
       
		buffer_pool_ptr = buffer_pool_ptr->parent_pool;
		}
	while (buffer_pool_ptr != OPC_NIL);

	
	if (LTRACE_BUFFER)
		{
		char	line1 [OMSC_BUFFER_TRACE_STR_LEN];
		char	line2 [OMSC_BUFFER_TRACE_STR_LEN];

		sprintf (line1, 
			"Oms Buffer %s: %s %s dequeued",
			oms_buffer_trace_name (buffer_ptr),
			buffer_ptr->parent_pool->element_str,
			oms_buffer_trace_element (buffer_ptr, element));
		strcpy (line2, "Buffer remaining: ");
		strcat (line2, oms_buffer_trace_elements (buffer_ptr,
			buffer_ptr->num_elements));
		strcat (line2, ", ");
		strcat (line2, oms_buffer_trace_units (buffer_ptr,
			buffer_ptr->num_units));
		op_prg_odb_print_major (line1, line2, OPC_NIL);
		}

	prg_mem_free (buffer_element);

	FRET (element);
	}


int
oms_buffer_element_find (OmsT_Buffer_Handle buffer_ptr, 
	void * element, double * insertion_time_ptr)
	{
	OmsT_Buffer_Element *	buffer_element;
	int						i;

	/** Searches for the specified element in the buffer.		**/
	/** If found, returns position in buffer and insertion time	**/
	FIN (oms_buffer_element_find (buffer_handle, element, insertion_time_ptr));

	if (buffer_ptr == OPC_NIL)
		FRET (OmsC_Buffer_Element_Not_Found);

	if (element == OPC_NIL)
		FRET (OmsC_Buffer_Element_Not_Found);

	for (i = 0; i < buffer_ptr->num_elements; ++i)
		{
		buffer_element = (OmsT_Buffer_Element *)
			prg_list_access (buffer_ptr->element_list, i);
		if (buffer_element->element == element)
			{
			if (insertion_time_ptr != OPC_NIL)
				*insertion_time_ptr = buffer_element->enqueue_time;
			FRET (i);
			}
		}

	FRET (OmsC_Buffer_Element_Not_Found);
	}	


Boolean	
oms_buffer_is_empty (OmsT_Buffer_Handle buffer_ptr)
	{
	Boolean			result;

	/** Checks if buffer is empty **/
	FIN (oms_buffer_is_empty (buffer_handle));

	if (buffer_ptr == OPC_NIL)
		FRET (OPC_TRUE);

	result = (buffer_ptr->num_elements == 0 ? OPC_TRUE : OPC_FALSE);

	FRET (result);
	}


double	
oms_buffer_num_elements_get (OmsT_Buffer_Handle buffer_ptr)
	{
	/** Obtain current number of elements in buffer **/
	FIN (oms_buffer_num_elements_get (buffer_handle));

	if (buffer_ptr == OPC_NIL)
		FRET (0.0);

	FRET (buffer_ptr->num_elements);
	}

double	
oms_buffer_free_elements_get (OmsT_Buffer_Handle buffer_ptr)
	{
	double	buffer_free, buffer_pool_free;

	/** Obtain available number of elements in buffer **/
	/** This is bounded by the overall available 	 **/
	/** number in the set.							 **/
	FIN (oms_buffer_free_elements_get (buffer_handle));

	if (buffer_ptr == OPC_NIL)
		FRET (0.0);

	if (buffer_ptr->max_elements == OmsC_Buffer_Infinite)
		FRET (OmsC_Buffer_Infinite);

	buffer_free = buffer_ptr->max_elements - buffer_ptr->num_elements;
	buffer_pool_free = oms_buffer_pool_free_elements_get_core (buffer_ptr->parent_pool);
	if ((buffer_pool_free != OmsC_Buffer_Infinite) &&
		(buffer_pool_free < buffer_free))
		buffer_free = buffer_pool_free;
	FRET (buffer_free);
	}


double
oms_buffer_max_elements_get (OmsT_Buffer_Handle buffer_ptr)
	{
	/** Obtain maximum capacity based on creation specs **/
	FIN (oms_buffer_max_elements_get (buffer_handle));

	if (buffer_ptr == OPC_NIL)
		FRET (0.0);

	FRET (buffer_ptr->max_elements);
	}


double 
oms_buffer_num_units_get (OmsT_Buffer_Handle buffer_ptr)
	{
	/** Obtain current number of bytes in buffer **/
	FIN (oms_buffer_num_units_get (buffer_handle));

	if (buffer_ptr == OPC_NIL)
		FRET (0.0);

	FRET (buffer_ptr->num_units);
	}

double 
oms_buffer_free_units_get (OmsT_Buffer_Handle buffer_ptr)
	{
	double	buffer_free, buffer_pool_free;

	/** Obtain available number of units in buffer 	**/
	/** This is bounded by the overall available 	**/
	/** number in the set.							**/
	FIN (oms_buffer_free_units_get (buffer_handle));

	if (buffer_ptr == OPC_NIL)
		FRET (0.0);

	if (buffer_ptr->max_units == OmsC_Buffer_Infinite)
		FRET (OmsC_Buffer_Infinite);

	buffer_free = buffer_ptr->max_units - buffer_ptr->num_units;

	buffer_pool_free = oms_buffer_pool_free_units_get_core (buffer_ptr->parent_pool);
	if ((buffer_pool_free != OmsC_Buffer_Infinite) &&
		(buffer_pool_free < buffer_free))
		buffer_free = buffer_pool_free;
	FRET (buffer_free);
	}


double
oms_buffer_max_units_get (OmsT_Buffer_Handle buffer_ptr)
	{
	/** Obtain maximum capacity based on creation specs **/
	FIN (oms_buffer_max_units_get (buffer_handle));

	if (buffer_ptr == OPC_NIL)
		FRET (0.0);

	FRET (buffer_ptr->max_units);
	}

void 
oms_buffer_flush (OmsT_Buffer_Handle buffer_ptr,
	OmsT_Buffer_Element_Flush_Proc flush_proc, void * user_data_ptr)
	{
	/** Checks each element in the buffer using the flush_proc		**/
	/** and remove any for which the flush_proc returns VOSC_TRUE	**/
	FIN (oms_buffer_flush (buffer_handle, flush_proc, user_data_ptr));

	if (buffer_ptr == OPC_NIL)
		FOUT;

	oms_buffer_flush_core (buffer_ptr, flush_proc, user_data_ptr, OPC_TRUE);

	/* Reset buffer pool stats */
	if (buffer_ptr->parent_pool->stats_used)
		oms_buffer_pool_core_stats_update (buffer_ptr->parent_pool, OPC_TRUE);

	FOUT;
	}


void
oms_buffer_report (OmsT_Buffer_Handle buffer_ptr, const char * header_str)
	{
	char	line1 [OMSC_BUFFER_TRACE_STR_LEN];
	char	line2 [OMSC_BUFFER_TRACE_STR_LEN];
	char	line3 [OMSC_BUFFER_TRACE_STR_LEN];

	/** Generate detailed report on the buffer for ODB output 	**/
	FIN (oms_buffer_report (buffer_handle, header_str));

	if (buffer_ptr == OPC_NIL)
		FOUT;

	sprintf (line1, "Oms Buffer %s",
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
	strcat (line3, ", ");
	strcat (line3, oms_buffer_trace_units (buffer_ptr,
		buffer_ptr->num_units));

	if (header_str != OPC_NIL)
		op_prg_odb_print_major ((char *)header_str, line1, line2, line3, OPC_NIL);
	else
		op_prg_odb_print_major (line1, line2, line3, OPC_NIL);

	FOUT;
	}


/* ---- (SECTION_ICP) Internally Callable Procedures ---- */

static void
oms_buffer_pool_destroy_core (OmsT_Buffer_Pool * buffer_pool_ptr,
	Boolean remove_from_parent)
	{
	OmsT_Buffer *		buffer_ptr;
	OmsT_Buffer_Pool *	subpool_ptr;
	int					size;

	FIN (oms_buffer_pool_destroy_core (buffer_pool_ptr, remove_from_parent));

	/* Delete each subpool.  They do not have to inform their parent */
	size = prg_list_size (buffer_pool_ptr->subpool_list);
	while (size > 0)
		{
		subpool_ptr = (OmsT_Buffer_Pool *)
			prg_list_remove (buffer_pool_ptr->subpool_list, 0);
		oms_buffer_pool_destroy_core (subpool_ptr, OPC_FALSE);
		--size;
		}
	prg_list_free (buffer_pool_ptr->subpool_list);

	/* Delete each buffer. */
	size = prg_list_size (buffer_pool_ptr->buffer_list);
	while (size > 0)
		{
		buffer_ptr = (OmsT_Buffer *)
			prg_list_remove (buffer_pool_ptr->buffer_list, 0);
		oms_buffer_destroy_core (buffer_ptr, 
			buffer_pool_ptr->root_pool->destroy_proc, OPC_FALSE);
		--size;
		}

	prg_list_free (buffer_pool_ptr->buffer_list);

	/* reset stats */
	if (buffer_pool_ptr->stats_used)
		oms_buffer_pool_core_stats_update (buffer_pool_ptr, remove_from_parent);

	/* If needed, inform parent pool to be removed from its	*/
	/* subpool list.										*/
	if (remove_from_parent && (buffer_pool_ptr->parent_pool != OPC_NIL))
		oms_buffer_subpool_remove (buffer_pool_ptr->parent_pool,
			buffer_pool_ptr);

	if (buffer_pool_ptr->name != OPC_NIL)
		prg_mem_free (buffer_pool_ptr->name);

	/* Root pools have element/unit trace strings */
	if (buffer_pool_ptr->parent_pool == OPC_NIL)
		{
		op_prg_mem_free (buffer_pool_ptr->element_str);
		op_prg_mem_free (buffer_pool_ptr->elements_str);
		op_prg_mem_free (buffer_pool_ptr->unit_str);
		op_prg_mem_free (buffer_pool_ptr->units_str);
		}

	if (buffer_pool_ptr->allocated == OPC_TRUE)
		{
		prg_mem_free (buffer_pool_ptr);
		}

	FOUT;
	}

static void
oms_buffer_subpool_remove (OmsT_Buffer_Pool * parent_pool,
	OmsT_Buffer_Pool * child_pool)
	{
	OmsT_Buffer_Pool *	subpool;
	int					size, i;

	/** Remove the child pool from the parent's list **/
	FIN (oms_buffer_subpool_remove (parent_pool, child_pool));

	size = op_prg_list_size (parent_pool->subpool_list);
	for (i = 0; i < size; ++i)
		{
		subpool = (OmsT_Buffer_Pool *)
			op_prg_list_access (parent_pool->subpool_list, i);
		if (subpool == child_pool)
			{
			/* Remove but do not delete subpool */
			op_prg_list_remove (parent_pool->subpool_list, i);
			FOUT;
			}
		}

	FOUT;
	}

static void 
oms_buffer_destroy_core (OmsT_Buffer * buffer_ptr, 
	OmsT_Buffer_Element_Destroy_Proc destroy_proc,
	Boolean update_parent_stats)
	{
	int						i;
	int						size;
	PrgT_List *				buffer_list;
	OmsT_Buffer_Element *	buffer_element;

	/** Destroy the buffer	**/
	/** Any elements currently held is destroyed using 	**/
	/** the provided function.							**/
	FIN (oms_buffer_destroy_core (buffer_ptr, destroy_proc));

	/* empty buffer */
    size = prg_list_size (buffer_ptr->element_list);
    while (size > 0)
        {
        buffer_element = (OmsT_Buffer_Element *)
			prg_list_remove (buffer_ptr->element_list, 0);
        if (destroy_proc != (OmsT_Buffer_Element_Destroy_Proc)OPC_NIL)
            (*destroy_proc)(buffer_element->element);
		prg_mem_free (buffer_element);
        --size;
        }
	prg_list_free (buffer_ptr->element_list);

	oms_buffer_pool_update (buffer_ptr->parent_pool,
		(int)(-buffer_ptr->num_elements), -buffer_ptr->num_units);
    buffer_ptr->num_elements = 0.0;
    buffer_ptr->num_units = 0.0;

    /* Reset buffer stats */
	if (buffer_ptr->stats_used)
		oms_buffer_core_stats_update (buffer_ptr, update_parent_stats);

	/* Remove buffer from set */
	buffer_list = buffer_ptr->parent_pool->buffer_list;
	size = prg_list_size (buffer_list);
	for (i = 0; i < size; ++i)
		{
		if (buffer_ptr == (OmsT_Buffer *)prg_list_access (buffer_list, i))
			{
			prg_list_remove (buffer_list, i);
			break;
			}
		}
	
	if (buffer_ptr->name != OPC_NIL)
		prg_mem_free (buffer_ptr->name);

	if (buffer_ptr->allocated == OPC_TRUE)
		{
		/* Finish to destroy buffer */
		prg_mem_free (buffer_ptr);
		}

	FOUT;
	}

static void
oms_buffer_pool_flush_core (OmsT_Buffer_Pool * buffer_pool_ptr,
	OmsT_Buffer_Element_Flush_Proc flush_proc, void * user_data_ptr,
	Boolean update_parent_stats)
	{
	OmsT_Buffer_Pool *	subpool_ptr;
	OmsT_Buffer *		buffer_ptr;
	int					i, size;

	FIN (oms_buffer_pool_flush_core (buffer_pool_ptr, flush_proc, 
		user_data_ptr, update_parent_stats));

	/* Flush each buffer */
	size = prg_list_size (buffer_pool_ptr->buffer_list);
	for (i = 0; i < size; ++i)
		{
		buffer_ptr = (OmsT_Buffer *)
			prg_list_access (buffer_pool_ptr->buffer_list, i);
		oms_buffer_flush_core (buffer_ptr, flush_proc, user_data_ptr, 
			OPC_FALSE);
		}
	
	/* Flush each subpool */
	size = prg_list_size (buffer_pool_ptr->subpool_list);
	for (i = 0; i < size; ++i)
		{
		subpool_ptr = (OmsT_Buffer_Pool *)
			prg_list_access (buffer_pool_ptr->subpool_list, i);
		/* Subpools don't need to have their parent pool's stats	*/
		/* updated since this is taken care of here.				*/
		oms_buffer_pool_flush_core (subpool_ptr, flush_proc, 
			user_data_ptr, OPC_FALSE);
		}

	/* Reset buffer pool stats */
	if (buffer_pool_ptr->stats_used)
		oms_buffer_pool_core_stats_update (buffer_pool_ptr, update_parent_stats);

	FOUT;
	}

static void 
oms_buffer_flush_core (OmsT_Buffer * buffer_ptr,
	OmsT_Buffer_Element_Flush_Proc	flush_proc, void * user_data_ptr,
	Boolean update_parent_stats)
	{
	int						count;
	int						index;
	OmsT_Buffer_Element *	buffer_element;
	double					freed_units = 0.0;
	int						freed_elements = 0;
	double					element_size;
	Boolean					remove_element;
	OmsT_Buffer_Pool *		buffer_pool_ptr;

	/** Checks each element in the buffer, removing each one	**/
	/** for which the flush_proc returns VOSC_TRUE.			**/
	FIN (oms_buffer_flush_core (buffer_ptr, flush_proc, user_data_ptr));

	count = prg_list_size (buffer_ptr->element_list);
	index = 0;
	buffer_pool_ptr = buffer_ptr->parent_pool;
	while (count > 0)
		{
		buffer_element = (OmsT_Buffer_Element *)
			prg_list_access (buffer_ptr->element_list, index);
		element_size = (*buffer_pool_ptr->size_proc)(buffer_element->element);
		remove_element = (*flush_proc)(buffer_element->element,
				buffer_element->enqueue_time, user_data_ptr);
	   	if (remove_element == OPC_TRUE)
			{
			/* Flush proc is true, the element is to be removed 	*/
			/* It might have been destroyed.					*/
			prg_list_remove (buffer_ptr->element_list, index);
			prg_mem_free (buffer_element);
			freed_units += element_size;
			++freed_elements;
			}
		else
			++index;
		--count;
		}

	buffer_ptr->num_elements -= freed_elements;
	buffer_ptr->num_units -= freed_units;
	oms_buffer_pool_update (buffer_ptr->parent_pool,
		-freed_elements, -freed_units);

	/* Reset buffer stats */
	if (buffer_ptr->stats_used)
		oms_buffer_core_stats_update (buffer_ptr, update_parent_stats);

	FOUT;
	}

static void
oms_buffer_pool_update (OmsT_Buffer_Pool * buffer_pool_ptr,
	int delta_elements, double delta_units)
	{
	FIN (oms_buffer_pool_update (buffer_pool_ptr, delta_elements, delta_units));

	buffer_pool_ptr->num_elements += delta_elements;
	buffer_pool_ptr->num_units += delta_units;

	if (buffer_pool_ptr->parent_pool != OPC_NIL)
		{
		oms_buffer_pool_update (buffer_pool_ptr->parent_pool,
			delta_elements, delta_units);
		}

	FOUT;
	}

static void 
oms_buffer_pool_core_stats_update (OmsT_Buffer_Pool * buffer_pool_ptr,
	Boolean recurse)
	{
	/** Update the common stats (used and free space) 		**/
	/** If recurse is true, do the same for any parent pool	**/
	FIN (oms_buffer_pool_core_stats_update (buffer_pool_ptr, recurse));

	OMS_STAT_WRITE (buffer_pool_ptr, 
		OmsC_Buffer_Stat_Buffer_Size_Units, buffer_pool_ptr->num_units);
	OMS_STAT_WRITE (buffer_pool_ptr, 
		OmsC_Buffer_Stat_Buffer_Size_Elements, buffer_pool_ptr->num_elements);
	
	if (buffer_pool_ptr->max_units != OmsC_Buffer_Infinite)
		OMS_STAT_WRITE (buffer_pool_ptr, OmsC_Buffer_Stat_Free_Size_Units,
			buffer_pool_ptr->max_units - buffer_pool_ptr->num_units);
	
	if (buffer_pool_ptr->max_elements != OmsC_Buffer_Infinite)
		OMS_STAT_WRITE (buffer_pool_ptr, OmsC_Buffer_Stat_Free_Size_Elements,
			buffer_pool_ptr->max_elements - buffer_pool_ptr->num_elements);

	if (recurse && (buffer_pool_ptr->parent_pool != OPC_NIL))
		oms_buffer_pool_core_stats_update (buffer_pool_ptr->parent_pool, OPC_TRUE);

	FOUT;
	}

static void 
oms_buffer_pool_core_stats_update_t (OmsT_Buffer_Pool * buffer_pool_ptr,
	Boolean recurse, double stat_update_time)
	{
	/** Update the common stats (used and free space) 		**/
	/** If recurse is true, do the same for any parent pool	**/
	FIN (oms_buffer_pool_core_stats_update_t (buffer_pool_ptr, recurse, time));

	OMS_STAT_WRITE_T (buffer_pool_ptr, stat_update_time,
		OmsC_Buffer_Stat_Buffer_Size_Units, buffer_pool_ptr->num_units);
	OMS_STAT_WRITE_T (buffer_pool_ptr, stat_update_time,
		OmsC_Buffer_Stat_Buffer_Size_Elements, buffer_pool_ptr->num_elements);
	
	if (buffer_pool_ptr->max_units != OmsC_Buffer_Infinite)
		OMS_STAT_WRITE_T (buffer_pool_ptr, stat_update_time,
			OmsC_Buffer_Stat_Free_Size_Units,
			buffer_pool_ptr->max_units - buffer_pool_ptr->num_units);
	
	if (buffer_pool_ptr->max_elements != OmsC_Buffer_Infinite)
		OMS_STAT_WRITE_T (buffer_pool_ptr, stat_update_time,
			OmsC_Buffer_Stat_Free_Size_Elements,
			buffer_pool_ptr->max_elements - buffer_pool_ptr->num_elements);

	if (recurse && (buffer_pool_ptr->parent_pool != OPC_NIL))
		oms_buffer_pool_core_stats_update_t (buffer_pool_ptr->parent_pool, 
			OPC_TRUE, stat_update_time);

	FOUT;
	}

static void 
oms_buffer_core_stats_update (OmsT_Buffer * buffer_ptr, Boolean update_parent_stats)
	{
	/** Update the common stats (used and free space) **/
	FIN (oms_buffer_core_stats_update (buffer_ptr, update_parent_stats));

	OMS_STAT_WRITE (buffer_ptr,
		OmsC_Buffer_Stat_Buffer_Size_Units, buffer_ptr->num_units);
	OMS_STAT_WRITE (buffer_ptr, 
		OmsC_Buffer_Stat_Buffer_Size_Elements, buffer_ptr->num_elements);
	
	if (buffer_ptr->max_units != OmsC_Buffer_Infinite)
		OMS_STAT_WRITE (buffer_ptr, OmsC_Buffer_Stat_Free_Size_Units, 
			buffer_ptr->max_units - buffer_ptr->num_units);
	
	if (buffer_ptr->max_elements != OmsC_Buffer_Infinite)
		OMS_STAT_WRITE (buffer_ptr, OmsC_Buffer_Stat_Free_Size_Elements, 
			buffer_ptr->max_elements - buffer_ptr->num_elements);

	if (update_parent_stats)
		oms_buffer_pool_core_stats_update (buffer_ptr->parent_pool, OPC_TRUE);

	FOUT;
	}

static void 
oms_buffer_core_stats_update_t (OmsT_Buffer * buffer_ptr, 
	Boolean update_parent_stats, double stat_update_time)
	{
	/** Update the common stats (used and free space) **/
	FIN (oms_buffer_core_stats_update_t (buffer_ptr, update_parent_stats, update_time));

	OMS_STAT_WRITE_T (buffer_ptr, stat_update_time,
		OmsC_Buffer_Stat_Buffer_Size_Units, buffer_ptr->num_units);
	OMS_STAT_WRITE_T (buffer_ptr, stat_update_time,
		OmsC_Buffer_Stat_Buffer_Size_Elements, buffer_ptr->num_elements);
	
	if (buffer_ptr->max_units != OmsC_Buffer_Infinite)
		OMS_STAT_WRITE_T (buffer_ptr, stat_update_time,
			OmsC_Buffer_Stat_Free_Size_Units, buffer_ptr->max_units - buffer_ptr->num_units);
	
	if (buffer_ptr->max_elements != OmsC_Buffer_Infinite)
		OMS_STAT_WRITE_T (buffer_ptr, stat_update_time,
			OmsC_Buffer_Stat_Free_Size_Elements, 
			buffer_ptr->max_elements - buffer_ptr->num_elements);

	if (update_parent_stats)
		oms_buffer_pool_core_stats_update_t (buffer_ptr->parent_pool, 
			OPC_TRUE, stat_update_time);

	FOUT;
	}

static void
oms_buffer_pool_overflow_stats_update (OmsT_Buffer_Pool * buffer_pool_ptr,
	Boolean recurse)
	{
	/** Record that fact that an overflow occurred on the 	**/
	/** some buffer of the pool.							**/
	FIN (oms_buffer_pool_overflow_stats_update (buffer_ptr, recurse));

	++(buffer_pool_ptr->overflows);
	OMS_STAT_WRITE (buffer_pool_ptr, 
		OmsC_Buffer_Stat_Overflows, buffer_pool_ptr->overflows);

	if (recurse && (buffer_pool_ptr->parent_pool != OPC_NIL))
		oms_buffer_pool_overflow_stats_update (buffer_pool_ptr->parent_pool, 
			OPC_TRUE);
	FOUT;
	}

static void
oms_buffer_overflow_stats_update (OmsT_Buffer * buffer_ptr)
	{
	OmsT_Buffer_Pool *	buffer_pool_ptr;

	/** Record that fact that an overflow occurred on the 	**/
	/** specified buffer.									**/
	FIN (oms_buffer_overflow_stats_update (buffer_ptr));

	++(buffer_ptr->overflows);
	OMS_STAT_WRITE (buffer_ptr, 
		OmsC_Buffer_Stat_Overflows, buffer_ptr->overflows);

	/* Recursively, update parent (sub) pools	*/
	buffer_pool_ptr = buffer_ptr->parent_pool;
	oms_buffer_pool_overflow_stats_update (buffer_pool_ptr, OPC_TRUE);

	FOUT;
	}


static double
oms_buffer_pool_free_units_get_core (OmsT_Buffer_Pool * pool_ptr)
	{
	double	pool_free;

	FIN (oms_buffer_pool_free_units_get_core (pool_ptr));

	if (pool_ptr->max_units == OmsC_Buffer_Infinite)
		FRET (OmsC_Buffer_Infinite);

	pool_free = pool_ptr->max_units - pool_ptr->num_units;
	if (pool_ptr->parent_pool != OPC_NIL)
		{
		double	parent_free;
		parent_free = oms_buffer_pool_free_units_get_core (pool_ptr->parent_pool);
		if ((parent_free != OmsC_Buffer_Infinite) &&
			(parent_free < pool_free))
			pool_free = parent_free;
		}

	FRET (pool_free);
	}


static double
oms_buffer_pool_free_elements_get_core (OmsT_Buffer_Pool * pool_ptr)
	{
	double	pool_free;

	FIN (oms_buffer_pool_free_elements_get_core (pool_ptr));

	if (pool_ptr->max_elements == OmsC_Buffer_Infinite)
		FRET (OmsC_Buffer_Infinite);

	pool_free = pool_ptr->max_elements - pool_ptr->num_elements;
	if (pool_ptr->parent_pool != OPC_NIL)
		{
		double	parent_free;
		parent_free = oms_buffer_pool_free_elements_get_core (pool_ptr->parent_pool);
		if ((parent_free != OmsC_Buffer_Infinite) &&
			(parent_free < pool_free))
			pool_free = parent_free;
		}

	FRET (pool_free);
	}


const char *
oms_buffer_pool_trace_name (OmsT_Buffer_Pool * pool_ptr)
	{
	FIN (oms_buffer_pool_trace_name (pool_ptr));

	if (pool_ptr->name == OPC_NIL)
		FRET ("");

	FRET (pool_ptr->name);
	}


const char *
oms_buffer_pool_trace_elements (OmsT_Buffer_Pool * pool_ptr, double value)
	{
	static char	line [OMSC_BUFFER_TRACE_STR_LEN];

	/** Generate appropriate string representation of 'value' elements 	**/
	/** The returned string is only valid till the next invocation.		**/
	FIN (oms_buffer_pool_trace_elements (pool_ptr, value));

	if (value == OmsC_Buffer_Infinite)
		{
		strcpy (line, "<infinite> ");
		strcat (line, pool_ptr->elements_str);
		}
	else
		{
		if (value < OMSC_BUFFER_TRACE_MAX_ULONG)
			{
			unsigned long vlong = (unsigned long)value;
			sprintf (line, "%lu ", vlong);
			}
		else
			sprintf (line, "%.g ", value);
		if (value == 1)
			strcat (line, pool_ptr->element_str);
		else
			strcat (line, pool_ptr->elements_str);
		}

	FRET (line);
	}


const char *
oms_buffer_pool_trace_units (OmsT_Buffer_Pool * pool_ptr, double value)
	{
	static char	line [OMSC_BUFFER_TRACE_STR_LEN];

	/** Generate appropriate string representation of 'value' units 	**/
	/** The returned string is only valid till the next invocation.		**/
	FIN (oms_buffer_pool_trace_units (pool_ptr, value));

	if (value == OmsC_Buffer_Infinite)
		{
		strcpy (line, "<infinite> ");
		strcat (line, pool_ptr->units_str);
		}
	else
		{
		if (value < OMSC_BUFFER_TRACE_MAX_ULONG)
			{
			unsigned long vlong = (unsigned long)value;
			sprintf (line, "%lu ", vlong);
			}
		else
			sprintf (line, "%.g ", value);
		if (value == 1)
			strcat (line, pool_ptr->unit_str);
		else
			strcat (line, pool_ptr->units_str);
		}

	FRET (line);
	}


static const char * 
oms_buffer_pool_trace_element (OmsT_Buffer_Pool * pool_ptr, void * element_ptr)
	{
	/** Generate appropriate element string, based on possible	**/
	/** trace_proc callback provided at root pool creation.		**/
	FIN (oms_buffer_pool_trace_element (pool_ptr, element_ptr));

	if (pool_ptr->trace_proc == OPC_NIL)
		FRET ("");
	
	FRET ((*pool_ptr->trace_proc)(element_ptr));
	}


const char *
oms_buffer_trace_name (OmsT_Buffer * buffer_ptr)
	{
	FIN (oms_buffer_trace_name (buffer_ptr));

	if (buffer_ptr->name == OPC_NIL)
		FRET ("");

	FRET (buffer_ptr->name);
	}


const char *
oms_buffer_trace_elements (OmsT_Buffer * buffer_ptr, double value)
	{
	static char	line [OMSC_BUFFER_TRACE_STR_LEN];

	/** Generate appropriate string representation of 'value' elements 	**/
	/** The returned string is only valid till the next invocation.		**/
	FIN (oms_buffer_trace_elements (buffer_ptr, value));

	if (value == OmsC_Buffer_Infinite)
		{
		strcpy (line, "<infinite> ");
		strcat (line, buffer_ptr->root_pool->elements_str);
		}
	else 
		{
		if (value < OMSC_BUFFER_TRACE_MAX_ULONG)
			{
			unsigned long vlong = (unsigned long)value;
			sprintf (line, "%lu ", vlong);
			}
		else
			sprintf (line, "%.g ", value);
		if (value == 1)
			strcat (line, buffer_ptr->root_pool->element_str);
		else
			strcat (line, buffer_ptr->root_pool->elements_str);
		}

	FRET (line);
	}


const char *
oms_buffer_trace_units (OmsT_Buffer * buffer_ptr, double value)
	{
	static char	line [OMSC_BUFFER_TRACE_STR_LEN];

	/** Generate appropriate string representation of 'value' units 	**/
	/** The returned string is only valid till the next invocation.		**/
	FIN (oms_buffer_trace_units (buffer_ptr, value));

	if (value == OmsC_Buffer_Infinite)
		{
		strcpy (line, "<infinite> ");
		strcat (line, buffer_ptr->root_pool->units_str);
		}
	else
		{
		if (value < OMSC_BUFFER_TRACE_MAX_ULONG)
			{
			unsigned long vlong = (unsigned long)value;
			sprintf (line, "%lu ", vlong);
			}
		else
			sprintf (line, "%.g ", value);
		if (value == 1)
			strcat (line, buffer_ptr->root_pool->unit_str);
		else
			strcat (line, buffer_ptr->root_pool->units_str);
		}

	FRET (line);
	}

static const char * 
oms_buffer_trace_element (OmsT_Buffer * buffer_ptr, void * element_ptr)
	{
	/** Generate appropriate element string, based on possible	**/
	/** trace_proc callback provided at root pool creation.		**/
	FIN (oms_buffer_trace_element (buffer_ptr, element_ptr));

	if (buffer_ptr->parent_pool->trace_proc == OPC_NIL)
		FRET ("");
	
	FRET ((*buffer_ptr->parent_pool->trace_proc)(element_ptr));
	}

/* WARNING: We assume caller passes a correct value for insert_pos. We do not check for the validity of this position.	*/

OmsT_Buffer_Enqueue	
oms_buffer_enqueue_with_index (OmsT_Buffer_Handle buffer_ptr, 
	void * element, void * insert_data_ptr, double insert_time, int insert_pos)
	{
	OmsT_Buffer_Pool *		buffer_pool_ptr;
	OmsT_Buffer_Pool *		parent_pool_ptr;
	int						elements_x_factor;
	double					element_size;
	OmsT_Buffer_Element *	buffer_element;
 
	/** Attempt to enqueue an element at a given index	**/
	/** Returns appropriate value to indicate result	**/
	FIN (oms_buffer_enqueue_with_index (buffer_handle, element, insert_data_ptr));

	if (buffer_ptr == OPC_NIL)
		FRET (OmsC_Buffer_Enqueue_Null_Handle);

	if (element == OPC_NIL)
		FRET (OmsC_Buffer_Enqueue_Null_Element);

	buffer_pool_ptr = buffer_ptr->parent_pool;

	if (buffer_ptr->factor_proc != (OmsT_Buffer_Elements_Factor_Proc)OPC_NIL)
		elements_x_factor = (*buffer_ptr->factor_proc)(element);
	else
		elements_x_factor = 1;
	
	/* Check if space sufficient 							*/
	element_size = (*buffer_pool_ptr->size_proc) (element);

	/* Need to be allowed to insert an element, both at the	*/
	/* buffer and at the set level.							*/
	if ((buffer_ptr->num_elements == buffer_ptr->max_elements) ||
		(buffer_pool_ptr->num_elements == buffer_pool_ptr->max_elements))
		{
		if (buffer_ptr->stats_used)
			oms_buffer_overflow_stats_update (buffer_ptr);
		
		if (LTRACE_BUFFER)
			{
			char	line1 [OMSC_BUFFER_TRACE_STR_LEN];

			sprintf (line1, 
				"Oms Buffer %s: enqueuing %s %s: dropped: full queue (%s)",
				oms_buffer_trace_name (buffer_ptr),
				buffer_ptr->parent_pool->element_str,
				oms_buffer_trace_element (buffer_ptr, element),
				buffer_ptr->parent_pool->elements_str);
			op_prg_odb_print_major (line1, OPC_NIL);
			}
		FRET (OmsC_Buffer_Enqueue_Elements_Overflow);
		}

	/* Need to be allowed to insert the units, both at the	*/
	/* buffer and at the set level.							*/
	if (((buffer_ptr->max_units != OmsC_Buffer_Infinite) && 
			(buffer_ptr->num_units + element_size > buffer_ptr->max_units)) ||
		((buffer_pool_ptr->max_units != OmsC_Buffer_Infinite) &&
			(buffer_pool_ptr->num_units + element_size > buffer_pool_ptr->max_units)))
		{
		if (buffer_ptr->stats_used)		
			oms_buffer_overflow_stats_update (buffer_ptr);
		
		if (LTRACE_BUFFER)
			{
			char	line1 [OMSC_BUFFER_TRACE_STR_LEN];

			sprintf (line1, 
				"Oms Buffer %s: enqueuing %s %s: dropped: full queue (%s)",
				oms_buffer_trace_name (buffer_ptr),
				buffer_ptr->parent_pool->element_str,
				oms_buffer_trace_element (buffer_ptr, element),
				buffer_ptr->parent_pool->units_str);
			op_prg_odb_print_major (line1, OPC_NIL);
			}
		FRET (OmsC_Buffer_Enqueue_Units_Overflow);
		}

	buffer_element = (OmsT_Buffer_Element *)
		prg_pmo_alloc (omsi_buffer_element_pmohandle);
	if (buffer_element == OPC_NIL)
		{
		if (LTRACE_BUFFER)
			{
			char	line1 [OMSC_BUFFER_TRACE_STR_LEN];

			sprintf (line1, 
				"Oms Buffer %s: enqueuing %s %s: dropped: memory allocation failure",
				oms_buffer_trace_name (buffer_ptr),
				buffer_ptr->parent_pool->element_str,
				oms_buffer_trace_element (buffer_ptr, element));
			op_prg_odb_print_major (line1, OPC_NIL);
			}
		FRET (OmsC_Buffer_Enqueue_Memory_Alloc_Failed);
		}
	
	/* Update 'in-size' statistics, which measure queue sizes as seen   */
	/* by arriving packets.  This needs to be done before updating		*/
	/* regular size variables.  										*/
	OMS_STAT_WRITE (buffer_ptr, 
		OmsC_Buffer_Stat_Incoming_Units, buffer_ptr->num_units);
	OMS_STAT_WRITE (buffer_ptr, 
		OmsC_Buffer_Stat_Incoming_Elements, buffer_ptr->num_elements);
	
	/* Update all enclosing pools */
	parent_pool_ptr = buffer_pool_ptr;
	do
		{
		OMS_STAT_WRITE (parent_pool_ptr, 
			OmsC_Buffer_Stat_Incoming_Units, parent_pool_ptr->num_units);
		OMS_STAT_WRITE (parent_pool_ptr, 
			OmsC_Buffer_Stat_Incoming_Elements, parent_pool_ptr->num_elements);
		parent_pool_ptr = parent_pool_ptr->parent_pool;
		}
	while (parent_pool_ptr != OPC_NIL);

	/* insert element and update internal counters */
	buffer_element->element 		= element;
	buffer_element->enqueue_time 	= insert_time;
	prg_list_insert (buffer_ptr->element_list, buffer_element, insert_pos);
	
	buffer_ptr->num_elements 		+= 1.0 * (double) elements_x_factor;
	buffer_ptr->num_units 			+= element_size;
	oms_buffer_pool_update (buffer_pool_ptr, elements_x_factor, element_size);

	/* Update usage stats on packet enqueue */
	if (buffer_ptr->stats_used)	
		oms_buffer_core_stats_update_t (buffer_ptr, OPC_TRUE, insert_time);

	if (LTRACE_BUFFER)
		{
		char	line1 [OMSC_BUFFER_TRACE_STR_LEN];
		char	line2 [OMSC_BUFFER_TRACE_STR_LEN];

		sprintf (line1, 
			"Oms Buffer %s: %s %s enqueued",
			oms_buffer_trace_name (buffer_ptr),
			buffer_ptr->parent_pool->element_str,
			oms_buffer_trace_element (buffer_ptr, element));
		strcpy (line2, "Buffer content: ");
		strcat (line2, oms_buffer_trace_elements (buffer_ptr,
			buffer_ptr->num_elements));
		strcat (line2, ", ");
		strcat (line2, oms_buffer_trace_units (buffer_ptr,
			buffer_ptr->num_units));
		op_prg_odb_print_major (line1, line2, OPC_NIL);
		}

	FRET (OmsC_Buffer_Enqueue_Success);
	}
