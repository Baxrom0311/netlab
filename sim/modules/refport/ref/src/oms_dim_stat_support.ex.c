/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/utilities/oms/oms_dim_stat_support.ex.c (16761 bytes, 437 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* oms_dim_stat_support.ex.c					*/
/* OPNET Model Support package					*/
/* Dimensioned statistic support sub-package	*/

/****************************************/
/*          Copyright (c)  2002-2008          */
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)       */
/*         7255 Woodmont Avenue         */
/*     Bethesda, MD 20814, U.S.A.       */
/*        All Rights Reserved.          */
/****************************************/

/** OPNET Model Support-Dimensioned statistic sub-package Architectural Overview	**/
/**																					**/
/** CAPABILITY:																		**/
/**                                                                                 **/
/**	1. Maintains dimensioned statistic handles for given a given module and a		**/
/**    particular statistic group and statistic name. E.g., for the client module	**/
/**    in a LAN node for all "Client Custom Application.Traffic Sent (bytes/sec)".	**/
/** 2. Allows to register and write into the "Stathandles" for those statistics.	**/
/** 3. Restricts dimension from exceeding maximum dimension as configured.			**/
/**																					**/
/** USAGE and REQUIREMENTS:															**/
/**																					**/
/**	OMS_DIM_STAT_REG																**/
/**	----------------																**/
/** 1. Register a dimensioned statistic by passing the module ID (since all the		**/
/**    processes within a module will share the same statsitic name), group name	**/
/**    and a statistic name.														**/
/** 2. It is required that you supply an unique statistic name for every statistic 	**/
/**    registration. This string will be used as a key-string to determine its		**/
/**    stathandle and also avoid duplicate registrations.							**/
/** 3. Returns a OmsT_Dim_Stat_Handle which should be maintained by client code.	**/
/** 																				**/
/** OMS_DIM_STAT_RENAME/OMS_DIM_STAT_ANNOTATE										**/
/** -----------------------------------------										**/
/** Needs to be called explicitly by client code to rename or annotate or both		**/
/** rename and annotate a registered statistic.										**/
/**																					**/
/** OMS_DIM_STAT_WRITE/OMS_DIM_STAT_WRITE_T											**/
/** ---------------------------------------											**/
/** Procedure calls to write a value to a statistic handle at current time or at	**/
/** at specificed time.																**/
/**																					**/
/** IMPLEMENTATION:																	**/
/**																					**/

#define OMSC_EXPORT DLLEXPORT

/***** Includes *****/

#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <opnet.h>
#include <oms_dim_stat_support.h>
#include <prg_string_hash_funcs.h>
#include <oms_bgutil.h>


/**************** Globals ******************/

/* The following hash table maintains stat registrations from	*/
/* various modules. The key into the has table is a simple		*/
/* combination of the module ID, statistic group, statistic		*/
/* name and the annotation string suuplied while a registration	*/
/* is being performed.											*/
/*   Index 0: for local stats:  OPC_STAT_LOCAL					*/
/*   Index 1: for global stats: OPC_STAT_GLOBAL					*/
static PrgT_String_Hash_Table*	dim_stat_desc_hash_table_ptr [2] = {OPC_NIL, OPC_NIL};

/***** Local Prototypes *****/
static OmsT_Dim_Stat_Desc*
oms_dim_stat_desc_alloc ();

static Stathandle*
oms_dim_stat_register (OmsT_Dim_Stat_Desc* dim_stat_desc_handle_ptr, Objid module_id,
	const char* group_name, const char* stat_name, int stat_type, const char* stat_key_str);

static Stathandle*
oms_dim_stat_alloc ();

/***** Externally Callable Procedures  *****/

OMSC_EXPORT OmsT_Dim_Stat_Handle
Oms_Dim_Stat_Reg (Objid module_id, const char* group_name,
	const char* stat_name, const char* stat_key_str, int stat_type)
	{
	char					stat_desc_key_str [1024];
	OmsT_Dim_Stat_Desc*		dim_stat_desc_handle_ptr;
	char					stat_reg_name_str [1024];
	void*					dummy_argument;
	Stathandle*				dim_stathandle_ptr;
	
	/** Registers and returns a dimensioned statistic handle that	**/
	/** can be later used to write values.							**/
	FIN (Oms_Dim_Stat_Reg (module_id, group_name, stat_name, stat_key_str, stat_type));

	/* Initialize the hash table for the statistic type of interest	*/
	/* if not already initalized.									*/
	if (dim_stat_desc_hash_table_ptr [stat_type] == OPC_NIL)
		{
		/* Create a hash table to contain statistic handles. */
		dim_stat_desc_hash_table_ptr [stat_type] = prg_string_hash_table_create (100, 512);
		}

	/* Create a string to key-in with the calling modules' identifier,	*/
	/* statistic group name and the statistic name.						*/
	if (stat_type == OPC_STAT_LOCAL)
		{
		/* Local statistics are "local" to each module. Therefore, it	*/
		/* is important to keep track of them using the module ID.      */
		sprintf (stat_desc_key_str, "%d.%s.%s", module_id, group_name, stat_name);
		}
	else
		{
		/* Global statistics just need to be rendezvoued to the statistic' */
		/* group name and the statistic name as they have significance     */
		/* across all modules.                                             */
		sprintf (stat_desc_key_str, "%s.%s", group_name, stat_name);
		}

	/* Check if this statistic was ever registered.	*/
	if ((dim_stat_desc_handle_ptr = (OmsT_Dim_Stat_Desc *)
		prg_string_hash_table_item_get (dim_stat_desc_hash_table_ptr [stat_type], stat_desc_key_str)) == OPC_NIL)
		{
		/* Create a new record to store dimensioned statistics for this	*/
		/* group/stat name from the supplied module.					*/
		dim_stat_desc_handle_ptr = (OmsT_Dim_Stat_Desc *) oms_dim_stat_desc_alloc ();

		/* The dimesnioned statistics have a finite dimension index using	*/
		/* which stats can be registered/recorded. Determine this limit for	*/
		/* the current statistic.											*/
		sprintf (stat_reg_name_str, "%s.%s", group_name, stat_name);
		
		/* If the statistics is a local statistic, use op_stat_obj_dim_size_get	*/
		/* Else if the statistic is a global statistic use op_stat_dim_size_get	*/
		/* This is due to the fact that op_stat_obj_dim_size_get does not take	*/
		/* in the statistic type (LOCAL or GLOBAL) which returns a 0 dim size 	*/
		/* for global statistics. This is a workaround until the KP is updated 	*/
		/* to take in the statistic type.										*/
		if (stat_type == OPC_STAT_LOCAL)
			op_stat_obj_dim_size_get (stat_reg_name_str, module_id, &dim_stat_desc_handle_ptr->max_dim_size);
		else
			op_stat_dim_size_get (stat_reg_name_str, (SimT_Stat_Scope) stat_type, &dim_stat_desc_handle_ptr->max_dim_size);

		/* Initialize the elements of this newly created data structure	*/
		/* used to maintain dimensioned statistic handle.				*/
		dim_stat_desc_handle_ptr->next_dim_index = 0;

		/* Register a new stahandle with the supplied arguments.	*/
		dim_stathandle_ptr = oms_dim_stat_register (dim_stat_desc_handle_ptr, module_id,
			group_name, stat_name, stat_type, stat_key_str);

		if (dim_stathandle_ptr != OPC_NIL)
			{
			/* Insert this element in the global stathandle descriptor hash	*/
			prg_string_hash_table_item_insert (dim_stat_desc_hash_table_ptr [stat_type],
				stat_desc_key_str, dim_stat_desc_handle_ptr, &dummy_argument);
			}
		else
			{
			op_prg_mem_free (dim_stat_desc_handle_ptr);
			}
		}
	else
		{
		/* Check if the required stathandle is registered -- based on	*/
		/* the supplied annotation string.								*/
		if ((dim_stathandle_ptr = (Stathandle *)
			prg_string_hash_table_item_get (dim_stat_desc_handle_ptr->stathandle_table_ptr, stat_key_str)) == OPC_NIL)
			{
			/* Register a new stahandle with the supplied arguments.	*/
			dim_stathandle_ptr = oms_dim_stat_register (dim_stat_desc_handle_ptr, module_id, group_name,
				stat_name, stat_type, stat_key_str);
			}
		else
			{
			/* The obtained "stat_handle_ptr" is the required statistic	*/
			/* Return the newly reqgistered statistic.	*/
			}
		}

	FRET (dim_stathandle_ptr);
	}


OMSC_EXPORT void
Oms_Dim_Stat_Write (OmsT_Dim_Stat_Handle dim_stathandle, double stat_value)
	{
	/** Checks if the handle is valid; if yes, then writes the	**/
	/** supplied value, otherwise, does nothing.				**/
	FIN (Oms_Dim_Stat_Write (dim_stathandle, stat_value));

	/* Check if the supplied dimensioned statistic handle is valid.	*/
	if (dim_stathandle != OPC_NIL)
		{
		op_stat_write (*dim_stathandle, (double) stat_value);
		}
	
	FOUT;
	}


OMSC_EXPORT void
Oms_Dim_Stat_Write_T (OmsT_Dim_Stat_Handle dim_stathandle, double stat_value, double time)
	{
	/** Checks if the handle is valid; if yes, then writes the	**/
	/** supplied value, otherwise, does nothing.				**/
	FIN (Oms_Dim_Stat_Write (dim_stathandle, stat_value, time));

	/* Check if the supplied dimensioned statistic handle is valid.	*/
	if (dim_stathandle != OPC_NIL)
		{
		op_stat_write_t (*dim_stathandle, (double) stat_value, (double) time);
		}
	
	FOUT;
	}


OMSC_EXPORT void
Oms_Dim_Stat_Rename (OmsT_Dim_Stat_Handle dim_stathandle, const char* stat_rename_str)
	{
	/** This function renames the stat                         **/
	FIN (Oms_Dim_Stat_Rename (Oms_Dim_Stat_Handle dim_stathandle, const char* stat_rename_str));
	
	if (dim_stathandle != OPC_NIL)
		{
		op_stat_rename (*dim_stathandle, stat_rename_str);
		}
	
	FOUT;
	}

OMSC_EXPORT void
Oms_Dim_Stat_Annotate (OmsT_Dim_Stat_Handle dim_stathandle, const char* stat_annotation_str)
	{
	/** This function renames the stat                         **/
	FIN (Oms_Dim_Stat_Annotate (OmsT_Dim_Stat_Handle dim_stathandle, const char*stat_annotation_str));
	
	if (dim_stathandle != OPC_NIL)
		{
		op_stat_annotate (*dim_stathandle, stat_annotation_str);
		}
	
	FOUT;
	}

OMSC_EXPORT Boolean
Oms_Dim_Stat_Handle_Is_Valid (OmsT_Dim_Stat_Handle dim_stathandle)
	{
	Boolean is_valid = OPC_FALSE;
	
	FIN (Oms_Dim_Stat_Handle_Is_Valid (OmsT_Dim_Stat_Handle dim_stathandle));
	
	if (dim_stathandle != OPC_NIL)
		is_valid = OPC_TRUE;
	
	FRET (is_valid);
	}

OMSC_EXPORT Stathandle
Oms_Dim_Stat_Core_Stathandle_Get (OmsT_Dim_Stat_Handle dim_stathandle)
	{
	Stathandle		sh;
	Stathandle *	sh_ptr;
	/** Given an OmsT_Dim_Stat_Handle, return the corresponding Stathandle.	**/
	/** NOTE: This function assumes that the OmsT_Dim_Stat_Handle passed in	**/
	/** to this function is valid (non-NIL). If a NIL pointer is passed in	**/
	/** THIS FUNCTION WILL CAUSE A PROGRAM ABORT.							**/
	FIN (Oms_Dim_Stat_Core_Stathandle_Get (OmsT_Dim_Stat_Handle dim_stathandle));

	/* The caller must call Oms_Dim_Stat_Handle_Is_Valid() before calling 	*/
	/* this function to make sure the given handle is valid. If the given	*/
	/* OmsT_Dim_Stat_Handle is NIL, this code will cause a PROGRAM ABORT.	*/
   	/* We could protect against this, but this behavior is intentional. 	*/
	/* Since there is no way to validate a Stathandle, we want clients of 	*/
	/* this API to validate the OmsT_Dim_Stat_Handle, and not use an 		*/
	/* invalid OmsT_Dim_Stat_Handle or invalid Stathandle.					*/
	sh_ptr = Oms_Dim_Stat_Core_Stathandle_Pointer_Get (dim_stathandle);
	sh = *sh_ptr;
	FRET (sh);
	}

OMSC_EXPORT Stathandle *
Oms_Dim_Stat_Core_Stathandle_Pointer_Get (OmsT_Dim_Stat_Handle dim_stathandle)
	{
	Stathandle *		sh_ptr;

	/** Given an OmsT_Dim_Stat_Handle, return the Stathandle Pointer.	    **/
	/** NOTE: This function assumes that the OmsT_Dim_Stat_Handle passed in	**/
	/** to this function is valid (non-NIL). If a NIL pointer is passed in	**/
	/** THIS FUNCTION WILL CAUSE A PROGRAM ABORT.							**/
	FIN (Oms_Dim_Stat_Core_Stathandle_Get (OmsT_Dim_Stat_Handle dim_stathandle));

	/* The caller must call Oms_Dim_Stat_Handle_Is_Valid() before calling 	*/
	/* this function to make sure the given handle is valid. If the given	*/
	/* OmsT_Dim_Stat_Handle is NIL, this code will cause a PROGRAM ABORT.	*/
   	/* We could protect against this, but this behavior is intentional. 	*/
	/* Since there is no way to validate a Stathandle, we want clients of 	*/
	/* this API to validate the OmsT_Dim_Stat_Handle, and not use an 		*/
	/* invalid OmsT_Dim_Stat_Handle or invalid Stathandle.					*/
	
	sh_ptr = (Stathandle *) dim_stathandle;
	FRET (sh_ptr);
	}


/***** Internally callable functions. *****/

static OmsT_Dim_Stat_Desc*
oms_dim_stat_desc_alloc ()
	{
	static	Pmohandle		dim_stat_desc_poolmem_handle = OPC_NIL;
	OmsT_Dim_Stat_Desc*		dim_stat_desc_ptr;

	/** Creates memory for storing entries in the global hash table	**/
	/** used to store statistic descriptors for dimensioned stats	**/
	/** (one per group_name.stat_name for a given module).			**/
	FIN (oms_dim_stat_desc_alloc ());

	if (dim_stat_desc_poolmem_handle == OPC_NIL)
		{
		dim_stat_desc_poolmem_handle =
			op_prg_pmo_define ("OMS Dimensioned Stathandle Descriptors", sizeof (OmsT_Dim_Stat_Desc), 64);
		}
	
	dim_stat_desc_ptr = (OmsT_Dim_Stat_Desc *) op_prg_pmo_alloc (dim_stat_desc_poolmem_handle);
	
	FRET (dim_stat_desc_ptr);
	}

static Stathandle*
oms_dim_stat_register (OmsT_Dim_Stat_Desc* dim_stat_desc_handle_ptr, Objid module_id,
	const char* group_name, const char* stat_name, int stat_type, const char* stat_key_str)
	{
	Stathandle*			stathandle_ptr;
	char				stat_name_str [1024];
	void*				dummy_argument;

	/** Registers the given statistic description if there are	**/
	/** enough dimensions available.							**/
	FIN (oms_dim_stat_register (dim_stat_desc_handle_ptr, group_name, stat_name, stat_type, stat_key_str));

	/* Check if a new stathandle can be registered -- based on	*/
	/* the current indices being used versus what was defined	*/
	/* for the dimensioned statistic.							*/
	if (dim_stat_desc_handle_ptr->next_dim_index < dim_stat_desc_handle_ptr->max_dim_size)
		{
		/* Allocate memory for a new stathandle and register the stat.	*/
		stathandle_ptr = oms_dim_stat_alloc ();
		sprintf (stat_name_str, "%s.%s", group_name, stat_name);
		
		/* If the statistics is a local statistic, use op_stat_obj_reg	*/
		/* Else if the statistic is a global statistic use op_stat_reg	*/
		/* This is due to the fact that op_stat_obj_reg does not take	*/
		/* in the statistic type (LOCAL or GLOBAL) which causes a 		*/
		/* problem if the local and global statistic have the same		*/
		/* name. This is a workaround until the KP is updated to take	*/
		/* in the statistic type.										*/
		if (stat_type == OPC_STAT_LOCAL)
			*stathandle_ptr = op_stat_obj_reg (stat_name_str, module_id, dim_stat_desc_handle_ptr->next_dim_index);
		else
			*stathandle_ptr = op_stat_reg (stat_name_str, dim_stat_desc_handle_ptr->next_dim_index, (SimT_Stat_Scope) stat_type);

		if (op_sim_debug () &&
			op_prg_odb_ltrace_active ("dim_stat_reg") == OPC_TRUE)
			{
			/* Print a diagnostic message.	*/
			op_prg_odb_print_major ("Registering stat with following name and annotation:",
				stat_name_str, stat_key_str, OPC_NIL);
			}

		/* Increment the indices used so far.	*/
		dim_stat_desc_handle_ptr->next_dim_index++;

		/* Register this statistic with its annotataion string in the	*/
		/* statistic descritor record's hash table.						*/
		if (op_stat_valid (*stathandle_ptr) == OPC_TRUE)
			{
			if (dim_stat_desc_handle_ptr->stathandle_table_ptr == OPC_NIL)
				{
				/* Initialize a hash table maintained internal to the the above	*/
				/* data structure to maintain statistic handles.  This table	*/
				/* will be keyed on the annotation strings and return actual	*/
				/* stathandles (i.e., OPNET "Stathandle" datatype).				*/
				dim_stat_desc_handle_ptr->stathandle_table_ptr = prg_string_hash_table_create (100, 512);
				}
		
			prg_string_hash_table_item_insert (dim_stat_desc_handle_ptr->stathandle_table_ptr,
				stat_key_str, stathandle_ptr, &dummy_argument);
			}
		else
			{
			/* This statistic is not being probed. Dealloc previously allocated memory.	*/
			op_prg_mem_free (stathandle_ptr);
			stathandle_ptr = (Stathandle *) OPC_NIL;
			}
		}
	else
		{
		/* All the decalared indices for this statistic have been used.	*/
		if (op_sim_debug () &&
			op_prg_odb_ltrace_active ("dim_stat_reg") == OPC_TRUE)
			{
			/* Print a diagnostic message.	*/
			op_prg_odb_print_major ("Unable to register stat with following name and annotation:",
				stat_name_str, stat_key_str, "No more dimensions available for registration.", OPC_NIL);
			}
				
		/* Return an invalid handle.	*/
		stathandle_ptr = (Stathandle *) OPC_NIL;
		}

	FRET (stathandle_ptr);
	}

static Stathandle*
oms_dim_stat_alloc ()
	{
	static	Pmohandle		dim_stat_poolmem_handle = OPC_NIL;
	Stathandle*				dim_stat_handle_ptr;

	/** Allocates an OPNET "Stathandle".	**/
	FIN (oms_dim_stat_alloc ());

	if (dim_stat_poolmem_handle == OPC_NIL)
		{
		dim_stat_poolmem_handle = op_prg_pmo_define ("OMS Dimensioned Stathandles", sizeof (Stathandle), 64);
		}
	
	dim_stat_handle_ptr = (Stathandle *) op_prg_pmo_alloc (dim_stat_poolmem_handle);

	FRET (dim_stat_handle_ptr);
	}
