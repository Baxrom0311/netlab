/* PROVENANCE: this file is the reference's own, taken VERBATIM and unmodified.
 *   source: OPNET Modeler 14.5 standard model library, utilities/oms/oms_dt.ex.c
 *   size:   12508 bytes, dated 2008-01-21
 *   taken:  2026-12-21
 * Everything below this header is the reference's; nothing in it is our work. Use of the
 * reference's source is permitted for this project (sim/CONTRACT.md), on the condition that
 * its provenance is marked, which is what this header is for.
 *
 * The reference's own distributed-table library. It is here because tcp_support.ex.c needs
// oms_dt_item_info_get and nothing else in the product defines it; seven external procedures.
 */
/* oms_dt.ex.c							*/
/* Opnet Model Support package			*/
/* Dispatch Table Support sub-package	*/

/****************************************/
/*       Copyright (c) 1987-2008		*/
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

/* Define symbolic constant for export. */
#define OMSC_EXPORT     DLLEXPORT

/* ---- (SECTION_INC) Include Directives ---- */
#include	<string.h>
#include	"oms_dt.h"


OMSC_EXPORT OmsT_Dt_Handle
oms_dt_table_create (const char* table_name, int table_incr_size)
	{
	OmsT_Dt_Handle			dt_handle;

	/** Creates a dispatch table to be used to manage searchable	**/
	/** information by the calling procedure. Creates an array of	**/
	/** pointers to pointers. The calling processes uses the table	**/
	/** handle to obtain a unique "key" for every information		**/
	/** "item" that they want to keep track of. This "key" is used	**/
	/** to perform fast lookup for the required information item.	**/
	/** The key is actually composed of a "counter" (to check		**/
	/** against improper reuse) and the actual "index".				**/
	FIN (oms_dt_table_create (table_name, table_incr_size));

	/* Allocate memory for this dispatch table.				*/
	dt_handle = (OmsT_Dispatch_Table* ) prg_mem_alloc (sizeof (OmsT_Dispatch_Table));

	/* Initialize variables to setup the dispatch table.	*/
	dt_handle->name = (char *) prg_mem_alloc ((strlen (table_name) + 1) * sizeof (char));
	strcpy (dt_handle->name, table_name);
	dt_handle->size 		        = table_incr_size;
	dt_handle->table_incr_size      = table_incr_size;
	dt_handle->free_keys_lptr       = prg_list_create ();
	dt_handle->inuse_keys_lptr      = prg_list_create ();
	dt_handle->max_key_index_in_use = -1;

	/* Allocate memory for the connections/sessions maintained	*/
	/* within the specified type.								*/
	dt_handle->item_array = (OmsT_Dt_Item *) prg_mem_alloc (table_incr_size * sizeof (OmsT_Dt_Item));
	dt_handle->counter_array = (int *) prg_mem_alloc (table_incr_size * sizeof (int));

	FRET (dt_handle);
	}


OMSC_EXPORT OmsT_Dt_Key 
oms_dt_item_insert (OmsT_Dt_Handle dt_handle, OmsT_Dt_Item item)
	{
	OmsT_Dt_Key			free_list_key;
	OmsT_Dt_Key*		free_list_key_ptr;
	int					index;
	int					counter = 0;
	OmsT_Dt_Key			key = OmsC_Dt_Key_Invalid;
	OmsT_Dt_Key*		key_ptr;
	static Pmohandle	key_pmo_hndl	= OPC_NIL;

	/** Returns a "key" to be used to later access the	**/
	/** supplied "item pointer". The key is composed of	**/
	/** a 8-bit "counter" (MSB) and a 24-bit "index".	**/
	FIN (oms_dt_item_insert (dt_handle, item));

	/* First, check the free list to assign a	*/
	/* key, if one is available.				*/
	if (prg_list_size (dt_handle->free_keys_lptr) > 0)
		{
		/* The free list contains keys that can be	*/
		/* reused. Return the first free key from	*/
		/* this list.								*/
		free_list_key_ptr = (OmsT_Dt_Key *) prg_list_remove (dt_handle->free_keys_lptr, PRGC_LISTPOS_HEAD);
		free_list_key = *free_list_key_ptr;
		prg_mem_free (free_list_key_ptr);

		/* Since the key is actually composed of a	*/
		/* "counter" (to check against improper		*/
		/* reusability) and the actual "index", get	*/
		/* the current "counter" of the key.		*/
		counter = (free_list_key & 0xff000000) >> 24;
		index   = free_list_key & 0x00ffffff;

		/* Increment the counter and form the new	*/
		/* key to be returned to the caller.		*/
		counter++;
		key = index | (counter << 24);
		
		/* Make sure that the returned key is not the maximum assignable key,	*/
		/* which is 2^31 - 1. That would mean that they next assigned key would */
		/* wrapp around and the keys are not unique any more. In that case, 	*/
		/* stop the simulation. The maximum assignable key is defined as 		*/
		/* OmsC_Dt_Key_Undefined, which is 4294967295U.							*/
		if (key == OmsC_Dt_Key_Undefined)
			op_sim_end ("Error in OMS DT package", "The maximum assignable key has been reached", PRGC_NIL, PRGC_NIL);

		/* Check if this key index is greater than	*/
		/* the maximum in-use key index.			*/
		if (index > dt_handle->max_key_index_in_use)
			{
			dt_handle->max_key_index_in_use = index;
			}
		}
	else
		{
		/* Check if there are any keys available from	*/
		/* the available pool of unassigned keys.		*/
		if (dt_handle->max_key_index_in_use >= dt_handle->size - 1)
			{
			/* Allocate new entries for the item table.	*/
			oms_dt_item_table_expand (dt_handle);
			}

		/* Assign the next available key. Since we know	*/
		/* for sure that this index has never been		*/
		/* assigned to any other item, no need to set	*/
		/* counter-related information.					*/
		index = dt_handle->max_key_index_in_use + 1;
		key = index;
		dt_handle->max_key_index_in_use++;
		}

	/* Now that we have a unique key, assign the supplied	*/
	/* item information to correspond to this key.			*/
	dt_handle->item_array [index] = item;
	dt_handle->counter_array [index] = counter;
	
	/* Check if the PMO handle is valid */
	if (key_pmo_hndl == OPC_NIL)
		{
		/* Define a cmo handle so that this memory can be tracked by mem_stats */
		key_pmo_hndl = op_prg_pmo_define ("PMO/OMS/OmsT_Dt_Key(Ins)", sizeof (OmsT_Dt_Key), 20);
		}
	
	/* Allocate memory for a new key */
	key_ptr = (OmsT_Dt_Key *) op_prg_pmo_alloc (key_pmo_hndl);
	*key_ptr = key;

	/* Store this key in the inuse list.	*/
	prg_list_insert (dt_handle->inuse_keys_lptr, key_ptr, PRGC_LISTPOS_TAIL);

	FRET (key);
	}


OMSC_EXPORT void
oms_dt_item_table_expand (OmsT_Dt_Handle dt_handle)
	{
	OmsT_Dt_Item*		temp_item_array;
	int*				temp_counter_array;
	int					new_size, current_size;
	
	/** Expands the current size of the item array by	**/
	/** the number of rows specified at the time when	**/
	/** the "dt_handle" was created.					**/
	FIN (oms_dt_item_table_expand (dt_handle));

	/* Obtain the current and the new table size.	*/
	current_size = dt_handle->size;
	new_size     = current_size + dt_handle->table_incr_size;
	
	/* Allocate memory to store the new table.		*/
	temp_item_array = (OmsT_Dt_Item *) prg_mem_alloc (new_size * sizeof (OmsT_Dt_Item));
	temp_counter_array = (int *) prg_mem_alloc (new_size * sizeof (int));
	dt_handle->size = new_size;
	
	/* Copy the existing table entries in this table.	*/
	prg_mem_copy (dt_handle->item_array, temp_item_array, current_size * sizeof (OmsT_Dt_Item));
	prg_mem_copy (dt_handle->counter_array, temp_counter_array, current_size * sizeof (int));

	/* Free the memory associated with the existing		*/
	/* item table.										*/
	prg_mem_free (dt_handle->item_array);
	prg_mem_free (dt_handle->counter_array);

	/* Install the new item table handle.	*/
	dt_handle->item_array = temp_item_array;
	dt_handle->counter_array = temp_counter_array;
	
	FOUT;
	}


OMSC_EXPORT OmsT_Dt_Item 
oms_dt_item_info_get (OmsT_Dt_Handle dt_handle, OmsT_Dt_Key key)
	{
	char				msg_string [128];
	int					counter;
	int					index;
	OmsT_Dt_Item		item;

	/** Given a key index, this procedure returns the	**/
	/** corresponding item information. If a match does	**/
	/** not occur, then PRGC_NIL is returned.			**/
	FIN (oms_dt_item_info_get (dt_handle, key));

	/* The key is actually composed of a counter)	*/
	/* (to check against improper reusability) and	*/
	/* the actual "index". Obtain the "counter" and	*/
	/* "index" component of the supplied key.		*/
	counter = (key & 0xff000000) >> 24;
	index   = key & 0x00ffffff;
		
	/* Check to verify the validity of the key for		*/
	/* which an item is sought.							*/
	if (index < 0 || index > dt_handle->size)
		{
		sprintf (msg_string, "Unable to find matching item for key (%d)", index);
		op_sim_end ("Error in OMS Dispatch Table Sub-package:", msg_string, PRGC_NIL, PRGC_NIL);
		}
	else
		{
		/* Check if this key index is greater than	*/
		/* the maximum in-use key index.			*/
		if (index > dt_handle->max_key_index_in_use)
			{
			dt_handle->max_key_index_in_use = index;
			}

		/* Check if the item corresponding to the	*/
		/* index is the same as the one indicated	*/
		/* by the supplied key.						*/
		if (counter == dt_handle->counter_array [index])
			{
			/* Return the requested item information.		*/
			item = (OmsT_Dt_Item) dt_handle->item_array [index];
			}
		else
			{
			item = PRGC_NIL;
			}
		}

	FRET (item);
	}


OMSC_EXPORT void 
oms_dt_item_remove (OmsT_Dt_Handle dt_handle, OmsT_Dt_Key key)
	{
	int					index;
	int					counter;
	int					i_th_elem;
	int					inuse_keys_list_size;
	OmsT_Dt_Key*		i_th_key_ptr;
	OmsT_Dt_Key			i_th_key;
	OmsT_Dt_Key*		key_ptr;
	static Pmohandle	key_pmo_hndl	= OPC_NIL;

	/** Given a particular key, this procedure releases	**/
	/** the associated item with this key. The supplied	**/
	/** key is made available for reuse (performed by	**/
	/** placing it in the "free keys list").			**/
	FIN (oms_dt_item_remove (dt_handle, key));

	/* The key is actually composed of a counter)	*/
	/* (to check against improper reusability) and	*/
	/* the actual "index". Obtain the "counter" and	*/
	/* "index" component of the supplied key.		*/
	counter = (key & 0xff000000) >> 24;
	index   = key & 0x00ffffff;

	/* Set the "item" referenced by this key as NIL.	*/
	dt_handle->item_array [index] = PRGC_NIL;

	/* Remove the element corresponding to this key	*/
	/* from this "inuse_keys" list.					*/
	inuse_keys_list_size = prg_list_size (dt_handle->inuse_keys_lptr);
	for (i_th_elem = 0; i_th_elem < inuse_keys_list_size; i_th_elem++)
		{
		/* Access the key information maintained by	*/
		/* this i_th_element.						*/
		i_th_key_ptr = (OmsT_Dt_Key *) prg_list_access (dt_handle->inuse_keys_lptr, i_th_elem);
		i_th_key = *i_th_key_ptr;

		/* Does this match the supplied key?		*/
		if (i_th_key == key)
			{
			/* Remove the element from in use list.	*/
			i_th_key_ptr = (unsigned *)prg_list_remove (dt_handle->inuse_keys_lptr, i_th_elem);
			prg_mem_free (i_th_key_ptr);
			break;
			}
		}
	
	/* If this index has been reused 256 times the 	*/
	/* reuse counter will wrap around to 0. This 	*/
	/* will leave the item placed under index under	*/
	/* an ambigous ownership condition. Is it owned	*/
	/* by the process that inserted it when the 	*/
	/* counter was 0 or by the process that inserted*/
	/* it when the counter is 256 ? To remove this	*/
	/* ambiguity the index will not be reused.		*/
	if (counter == 255)
		{
		FOUT;
		}

	/* Check if the PMO handle is valid */
	if (key_pmo_hndl == OPC_NIL)
		{
		/* Define a cmo handle so that this memory can be tracked by mem_stats */
		key_pmo_hndl = op_prg_pmo_define ("PMO/OMS/OmsT_Dt_Key", sizeof (OmsT_Dt_Key), 20);
		}
	
	/* Allocate memory for a new key */
	key_ptr = (OmsT_Dt_Key *) op_prg_pmo_alloc (key_pmo_hndl);
	*key_ptr = key;

	/* Place this key in the free list.	*/
	prg_list_insert (dt_handle->free_keys_lptr, key_ptr, PRGC_LISTPOS_TAIL);

	/* If freeing of this key affects the index maintained	*/
	/* to track the highest key index used, update it.		*/
	if (index == dt_handle->max_key_index_in_use)
		{
		int			temp_key;
		
		/* Search backwards in the dispatch table till	*/
		/* an unused slot is found.						*/
		for (temp_key = index - 1; temp_key >= 0; temp_key--)
			{
			if (dt_handle->item_array [temp_key] != PRGC_NIL)
				{
				dt_handle->max_key_index_in_use = temp_key;
				break;
				}
			}
		
		if (temp_key < 0)
			dt_handle->max_key_index_in_use = -1;
		}

	FOUT;
	}


OMSC_EXPORT PrgT_List*
oms_dt_inuse_keys_list_get (OmsT_Dt_Handle dt_handle)
	{
	/** Returns the list of currently in-use keys for	**/
	/** the supplied OMS_DT handle.						**/
	FIN (oms_dt_inuse_keys_list_get (dt_handle));

	FRET (dt_handle->inuse_keys_lptr);
	}


OMSC_EXPORT void
oms_dt_table_destroy (OmsT_Dt_Handle dt_handle)
	{
	/** Destroys the memory allocated for the dispatch table, and	**/
	/** the various items mainatined by this dispatch table.		**/
	FIN (oms_dt_table_destroy (dt_handle));

	/* Destroy the items and counters maintained in the table.	*/
	prg_mem_free (dt_handle->item_array);
	prg_mem_free (dt_handle->counter_array);
	
	/* Free the elements of the "free_list_ptr".	*/
	prg_list_free (dt_handle->inuse_keys_lptr);
	prg_mem_free  (dt_handle->inuse_keys_lptr);

	/* Free the elements of the free list of keys.	*/
	prg_list_free (dt_handle->free_keys_lptr);
	prg_mem_free  (dt_handle->free_keys_lptr);
	
	/* Destroy memory allocated for the name of this table.	*/
	prg_mem_free (dt_handle->name);

	/* Destroy the table itself.	*/
	prg_mem_free (dt_handle);
	
	FOUT;
	}
