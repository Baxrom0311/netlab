/* PROVENANCE: this file is the reference's own, taken VERBATIM and unmodified.
 *   source: OPNET Modeler 14.5 standard model library, utilities/oms/nato.ex.c
 *   size:   37312 bytes, dated 2008-05-16
 *   taken:  2026-12-21
 * Everything below this header is the reference's; nothing in it is our work. Use of the
 * reference's source is permitted for this project (sim/CONTRACT.md), on the condition that
 * its provenance is marked, which is what this header is for.
 *
 * It supplies nato_num_ipv6_dynamic_addrs for tpal_v3's closure, and twenty-four more procedures
// of the reference's own node-address-table library with it.
 */
/****************************************/
/*     Copyright (c) 1987-2008		*/
/*		by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

/* NATO: numerical address table optimization package. */

/* Define symbolic constant for export. */
#define OMSC_EXPORT     DLLEXPORT

/* Includes */
#include <opnet.h>
#include <nato.h>
#include <string.h>
#include <stdlib.h>
#include "ip_addr_v4.h"
#define _USE_MATH_DEFINES /* Needed for .NET	*/
#include <math.h>
#include <prg_bin_hash.h>
#include <ip_addr_v4.h>

/* Visual C++ 6.0 does not have math constants	*/
#ifndef M_LN2
#define M_LN2		0.69314718055994530942
#endif

/* Data types */
/* Index in the nato table. Can be made	16bit to	*/
/* save memory.										*/
typedef OpT_uInt32		NatoT_Table_Index;

/* Number of address families. IPv4 and IPv6.		*/
#define NATOC_NUM_ADDR_FAMILIES		2

struct NatoT_Table_Entry
    {
    InetT_Address			addr_major;
    int						addr_minor;
	Objid					node_objid;
	OpT_uInt8				is_duplicate;
	NatoT_Table_Index		entry_index;
    OpT_Int64				lower_layer_addr [NATOC_NUM_LOWER_LAYER_ADDRS];
    };

struct NatoT_Table
    {
	List*					address_list;
    NatoT_Table_Entry**		address_array;
    PrgT_Bin_Hash_Table*	hash_tables [NATOC_NUM_ADDR_FAMILIES];
    NatoT_Table_Index		array_size;
    NatoT_Table_Index		alloc_size;
	NatoT_Table_Index		num_ipv4_addresses;
    char*					table_name;
    int						addr_component_count;
	int						table_form;
	PrgT_Mt_Spinlock		spinlock;
    };

typedef struct NatoT_Two_Component_Address
	{
	OpT_uInt32				major_addr;
	int						minor_addr;
	} NatoT_Two_Component_Address;

#define	NATOC_TABLE_FORM_LIST					0
#define	NATOC_TABLE_FORM_ARRAY					1

/* Global Variables */
int						nato_num_ipv6_dynamic_addrs = 0;
static List*			nato_table_list_ptr = OPC_NIL;
static PrgT_Mt_Spinlock	nato_global_spinlock = PRGC_MT_SPINLOCK_INIT;

/* Local functions.		*/
static int					nato_table_entry_add (NatoT_Table* table_ptr, NatoT_Table_Entry* table_entry_ptr);

EXTERN_C_BEGIN

static int					nato_one_comp_addr_compare_proc(const void*, const void*);

EXTERN_C_END

/* Procedures */

OMSC_EXPORT NatoT_Table_Handle
nato_table_build_start (const char* table_name, int addr_component_count)	
	{
	NatoT_Table_Handle	nato_table_handle;
	unsigned int		num_char;

	/* Create an address table with given name. Determine if 	*/
	/* one or two-component addresses will be used for the 		*/
	/* table. The name can be used to "rendez-vous" between		*/
	/* different users of the same table. 						*/
	
	FIN (nato_table_build_start (table_name, addr_component_count));

	prg_mt_spinlock_acquire (&nato_global_spinlock);

	/* If the list of numerical address tables has not been created, it */
	/* is created now. */
	if (nato_table_list_ptr == OPC_NIL)
	    {
	    nato_table_list_ptr = (List*) op_prg_list_create ();
	    }

	/* If the table with a given name has not been created, it is created. */
	if (nato_table_handle_get (table_name) == OPC_NIL)
	    {
	    /* Allocate memory for the table.*/
	    nato_table_handle = (NatoT_Table_Handle) op_prg_mem_alloc (sizeof (NatoT_Table));

	    /* Create a pointer to the list format of the table.*/
	    nato_table_handle->address_list = (List*) op_prg_list_create();

	    /* Initialize the table format to list. */
	    nato_table_handle->table_form = NATOC_TABLE_FORM_LIST;

	    /* Determine the number of characters in the table name and allocate memory for it. */
	    num_char = (strlen (table_name) + 1);
	    nato_table_handle->table_name = (char*) op_prg_mem_alloc (sizeof (char) * num_char);
	    strcpy (nato_table_handle->table_name, table_name);

	    /* Initialize the address component count. */
	    nato_table_handle->addr_component_count = addr_component_count;
	    
		/* Initialize the number of IPv4 addresses to 0.	*/
		nato_table_handle->num_ipv4_addresses = 0;

		/* Setup private mutex to serialize access */
		nato_table_handle->spinlock = PRGC_MT_SPINLOCK_INIT;

	    /* Insert this nato table into the list of tables. */
	    op_prg_list_insert (nato_table_list_ptr, nato_table_handle, OPC_LISTPOS_TAIL);
	    }
	else
	    {
	    nato_table_handle = (NatoT_Table_Handle) nato_table_handle_get (table_name);
	    }

	prg_mt_spinlock_release (&nato_global_spinlock);

	/* Return the nato table handle */
	FRET (nato_table_handle);
	
	}

OMSC_EXPORT void
nato_table_build_complete (NatoT_Table_Handle table_handle)
	{
	int							addr_list_size, i, j;
	NatoT_Table_Entry*			table_elem_ptr;
	NatoT_Table_Entry*			old_table_elem_ptr = OPC_NIL;
	IpT_Address					class_addr;
	NatoT_Table_Entry			temp_entry;
	NatoT_Two_Component_Address	two_component_addr;

	/* Moves a NATO table from the construction phase into the	*/
	/* usage phase. This essentially means that the initial 	*/
	/* linked-list form of the table is replaced by an array 	*/
	/* and hash table.											*/

	FIN (nato_table_build_complete (table_handle));

	/* Serialize */
	prg_mt_spinlock_acquire (&table_handle->spinlock);
	
	/* Don't build the table more than once */
	if (table_handle->table_form == NATOC_TABLE_FORM_ARRAY)
		{
		prg_mt_spinlock_release (&table_handle->spinlock);
		FOUT;
		}
	
	/* Obtain the size of the address list. */
	addr_list_size = op_prg_list_size (table_handle->address_list);
	
	/* Adds the classful network address of any subnetted network to the "ip_networks_table"  	*/
	/* This supports auto-summarization of "subnet filtering" as described in RIP 				*/
	if (strcmp (table_handle->table_name,"ip_networks_table") == 0)
		{
		for (j = 0; j < addr_list_size; j++)
			{
			table_elem_ptr = (NatoT_Table_Entry *) op_prg_list_access (table_handle->address_list, j);
			
			/* This does not apply to IPv6 addresses.				*/
			if (InetC_Addr_Family_v6 == inet_address_family_get (&(table_elem_ptr->addr_major)))
				{
				continue;
				}

			/* Obtain the classful address of the address registered in the table 	*/
			class_addr = ip_address_mask (inet_ipv4_address_get (table_elem_ptr->addr_major),
				ip_default_smask_create (inet_ipv4_address_get (table_elem_ptr->addr_major)));
			
			/* If the registered address is a subnetted address, then add the classful address to the table 	*/
			if (! ip_address_equal (inet_ipv4_address_get (table_elem_ptr->addr_major), class_addr))
				{
				/* Check if classful address is already registered */
				temp_entry.addr_major = inet_address_from_ipv4_address_create (class_addr);
				if (OPC_NIL == op_prg_list_elem_find (table_handle->address_list, nato_one_comp_addr_compare_proc,
														&temp_entry, OPC_NIL, OPC_NIL))
					{
					nato_table_inet_address_register (table_handle, &(temp_entry.addr_major), 0,
						table_elem_ptr->node_objid, OPC_OBJID_INVALID);
					addr_list_size++;
					}
				}
			}		
		}

	/* Allocate memory for the array version. */
	/* If this is the IP interface table, allocate some additional space for 	*/
	/* IPv6 addresses created by stateless address auto-configuration.			*/
	if (strcmp (table_handle->table_name,"ip_table") == 0)
		{
		table_handle->alloc_size = addr_list_size + nato_num_ipv6_dynamic_addrs;
		}
	else
		{
		table_handle->alloc_size = addr_list_size;
		}

	/* In a SITL simulation with no sim IP devices, this function can be called with no	*/
	/* IP addresses in the network. 													*/
	if (table_handle->alloc_size == 0)
		{
		table_handle->table_form = NATOC_TABLE_FORM_ARRAY;
		table_handle->array_size = 0;
		FOUT;
		}

	/* Create an array of the appropriate size.									*/
	table_handle->address_array = (NatoT_Table_Entry**) op_prg_mem_alloc
		(sizeof (NatoT_Table_Entry*) * table_handle->alloc_size);

	/* Also create the two hash tables.											*/
	if (table_handle->num_ipv4_addresses)
		{
		if (NATOC_TWO_COMPONENT_ADDR == table_handle->addr_component_count)
			{
			/* Hash key will be a 64 bit value constructed from the major and	*/
			/* minor addresses.													*/
			table_handle->hash_tables[InetC_Addr_Family_v4] = prg_bin_hash_table_create ((int) ceil (log (1.5 * table_handle->alloc_size)/M_LN2), sizeof (NatoT_Two_Component_Address));
			}
		else
			{
			/* Only one component. The hash key is just an IPv4 address.		*/
			table_handle->hash_tables[InetC_Addr_Family_v4] = prg_bin_hash_table_create ((int) ceil (log (1.5 * table_handle->alloc_size)/M_LN2), sizeof (IpT_Address));
			}
		}

	if ((table_handle->alloc_size - table_handle->num_ipv4_addresses) > 0)
		{
		table_handle->hash_tables[InetC_Addr_Family_v6] = prg_bin_hash_table_create ((int) ceil (log (1.5 * (table_handle->alloc_size - table_handle->num_ipv4_addresses))/M_LN2), IPC_V6_ADDR_LEN/8);
		}

	/* Convert the list version into an array and create the hash tables.		*/
	for (i=0; i < addr_list_size; i++)
	    {
		/* Remove the entry at the head of the list.							*/
		table_elem_ptr = (NatoT_Table_Entry*) op_prg_list_remove (table_handle->address_list, OPC_LISTPOS_HEAD);

		/* Add the entry to the array.											*/
		table_handle->address_array[i] = table_elem_ptr;

		/* Store the entry index in the entry.									*/
		table_elem_ptr->entry_index = i;

		/* Add the entry to the appropriate hash table also.					*/
		if (NATOC_TWO_COMPONENT_ADDR == table_handle->addr_component_count)
			{
			/* Create a two component address structure.						*/
			two_component_addr.major_addr = inet_ipv4_address_get (table_elem_ptr->addr_major);
			two_component_addr.minor_addr = table_elem_ptr->addr_minor;

			prg_bin_hash_table_item_insert (table_handle->hash_tables[InetC_Addr_Family_v4],
				&two_component_addr, table_elem_ptr, (void**) &old_table_elem_ptr);
			}
		else
			{
			prg_bin_hash_table_item_insert (table_handle->hash_tables[inet_address_family_get (&(table_elem_ptr->addr_major))],
				inet_address_addr_ptr_get (&(table_elem_ptr->addr_major)), table_elem_ptr, (void**) &old_table_elem_ptr);
			}

		/* If there was an existing entry, set the default flag on both the		*/
		/* entries.																*/
		if (PRGC_NIL != old_table_elem_ptr)
			{
			table_elem_ptr->is_duplicate = (OpT_uInt8) OPC_TRUE;
			old_table_elem_ptr->is_duplicate = (OpT_uInt8) OPC_TRUE;

			/* Reset old_table_elem_ptr	*/
			old_table_elem_ptr = OPC_NIL;
			}
	    }

	/* Free the memory allocated to the list since we no longer need it.		*/
	op_prg_mem_free (table_handle->address_list);
	table_handle->address_list = OPC_NIL;

	/* Update the table form to array.	*/
	table_handle->table_form = NATOC_TABLE_FORM_ARRAY;

	/* Update the array size.			*/
	table_handle->array_size = addr_list_size;

	prg_mt_spinlock_release (&table_handle->spinlock);

	FOUT;
	}

OMSC_EXPORT Boolean
nato_table_one_component_address_entry_exists (NatoT_Table_Handle table_handle, int addr_major)
	{
	InetT_Address			inet_major_addr;
	Boolean					entry_exists;

	/** Wrapper to nato_table_one_component_inet_address_entry_exists**/
	/** for backward compatibility.									**/

	FIN (nato_table_one_component_address_entry_exists (table_handle, addr_major, addr_minor));

	/* Convert the given address into Inet form.					*/
	inet_major_addr = inet_address_from_ipv4_address_create (addr_major);

	entry_exists = nato_table_one_component_inet_address_entry_exists (table_handle, &inet_major_addr);

	/* Return the table index.										*/
	FRET (entry_exists);
	}

OMSC_EXPORT Boolean
nato_table_one_component_inet_address_entry_exists (NatoT_Table_Handle nato_table, InetT_Address* ip_addr_ptr)
	{
	Boolean				entry_exists;
	NatoT_Table_Entry	temp_entry;

	FIN (nato_table_one_component_inet_address_entry_exists (nato_table, ip_addr_ptr));

	/* Checks whether the specified entry already exists.		*/
	temp_entry.addr_major = *ip_addr_ptr;
	entry_exists =  (Boolean) (OPC_NIL != op_prg_list_elem_find (nato_table->address_list,
		nato_one_comp_addr_compare_proc, &temp_entry, OPC_NIL, OPC_NIL));

	FRET (entry_exists);
	}

OMSC_EXPORT NatoT_Table_Handle
nato_table_handle_get (const char* table_name)
	{
	int			i, nato_table_list_size;
	NatoT_Table_Handle	nato_table_handle;

	/* Given a table name, obtain the table's handle for 		*/
	/* efficient access to the table by other NATO functions.	*/
	FIN (nato_table_handle_get (table_name));

	/* Obtain the size of the nato table list. */
	nato_table_list_size = op_prg_list_size (nato_table_list_ptr);

	/* Search the list for the given table name. */
	for (i=0; i < nato_table_list_size; i++)
	    {
	    nato_table_handle = (NatoT_Table_Handle) op_prg_list_access (nato_table_list_ptr, i);
	    
	    if (strcmp (nato_table_handle->table_name, table_name) == 0)
			{
			/* Return the table handle corresponding to the table name. */
			FRET (nato_table_handle);
			}
	    }

	/* If no match is found, return the NIL pointer */
	FRET (OPC_NIL);
	}

OMSC_EXPORT int
nato_table_address_register (NatoT_Table_Handle table_handle, int addr_major,
	int addr_minor, Objid node_objid, Objid module_objid)
	{
	InetT_Address			inet_major_addr;
	int						table_index;

	/** Wrapper to nato_table_inet_address_register for backward	**/
	/** compatibility.												**/

	FIN (nato_table_address_register (table_handle, addr_major, addr_minor, node_objid, module_objid));

	/* Convert the given address into Inet form.					*/
	inet_major_addr = inet_address_from_ipv4_address_create (addr_major);

	table_index = nato_table_inet_address_register (table_handle,
		&inet_major_addr, addr_minor, node_objid, module_objid);

	/* Return the table index.										*/
	FRET (table_index);
	}

OMSC_EXPORT int
nato_table_inet_address_register (NatoT_Table_Handle table_handle, InetT_Address* addr_major_ptr,
	int addr_minor, Objid node_objid, Objid PRG_ARG_UNUSED (module_objid))
	{
	NatoT_Table_Entry*	table_elem_ptr;
	int					i;
	char				addr_str [INETC_ADDR_STR_LEN];
	int					ret_value;

	/* Add a new address to a NATO table. Address may consist of	*/
	/* one or two components and will be interpreted based on this 	*/
	/* property of the table (addr minot will be ignored if	table	*/
	/* does not support 2-component addresses).						*/

	/* In initial implementation, should return an error if table	*/
	/* is already in usage-form (nt_table_build_complete() has been	*/
	/* called. 														*/
	FIN (nato_table_inet_address_register (table_handle, addr_major, addr_minor));

	/* Allocate memory for a new entry */
	table_elem_ptr = (NatoT_Table_Entry*) op_prg_mem_alloc (sizeof (NatoT_Table_Entry));

	/* In any case, the major address is entered. 				*/
	/* Note that we do not need to use inet_address_copy, 		*/
	/* because for IPv6 addresses the pointer inside the 		*/
	/* structure will point to memory that will be persistent	*/
	/* till the end of the simualation.							*/
	table_elem_ptr->addr_major = *addr_major_ptr;

	/* If 2-component addresses are supported, enter the minor address as well. */
	if (table_handle->addr_component_count == NATOC_TWO_COMPONENT_ADDR)
		{
		table_elem_ptr->addr_minor = addr_minor;
		}

	/* Set the node object ID field of the table entry to that being associated	*/
	/* with this address entry in the NATO table.								*/
	table_elem_ptr->node_objid = node_objid;
	
	/* All types of lower layer addresses are initialized to undefined, as they	*/
	/* the values will be entered later.					*/
	for (i=0; i < NATOC_NUM_LOWER_LAYER_ADDRS; i++)
		{
		table_elem_ptr->lower_layer_addr[i] = NATOC_LOWER_LAYER_ADDR_UNDEFINED;
		}

	/* If the table is in the array mode, call the appropriate		*/
	/* function.													*/
	if(table_handle->table_form == NATOC_TABLE_FORM_ARRAY)
	    {
		ret_value = nato_table_entry_add (table_handle, table_elem_ptr);
	    FRET (ret_value);
	    }
	else
	    {
		/* Serialize */
		prg_mt_spinlock_acquire (&table_handle->spinlock);
		
		/* Insert the element at the end of the list.			*/
	    op_prg_list_insert (table_handle->address_list, table_elem_ptr, OPC_LISTPOS_TAIL);

		/* If this is an IPv4 address, increment the number of IPv4 addresses.		*/
		if (InetC_Addr_Family_v4 == inet_address_family_get (addr_major_ptr))
			{
			++(table_handle->num_ipv4_addresses);
			}

		/* Print out a trace message.												*/
#ifndef OPD_NO_DEBUG
		if (op_prg_odb_ltrace_active ("nato"))
			{
			char		trace_msg [256];
			sprintf (trace_msg, "Adding an entry to the %s Nato table", table_handle->table_name);
			op_prg_odb_print_major (trace_msg, OPC_NIL);
			inet_address_print (addr_str, *addr_major_ptr);
			sprintf (trace_msg, "Major Address: %s", addr_str);
			if (table_handle->addr_component_count == NATOC_TWO_COMPONENT_ADDR)
				{
				sprintf (trace_msg, "Minor Address: %d", addr_minor);
				op_prg_odb_print_minor (trace_msg, OPC_NIL);
				}
			op_prg_odb_print_minor (trace_msg, OPC_NIL);
			sprintf (trace_msg, "Node Objid: %d", node_objid);
			op_prg_odb_print_minor (trace_msg, OPC_NIL);
			}
#endif 

		prg_mt_spinlock_release (&table_handle->spinlock);
		
	    FRET (NATOC_TABLE_FORM_VALID);
	    }

	}

static int
nato_table_entry_add (NatoT_Table* table_ptr, NatoT_Table_Entry* table_entry_ptr)
	{
	NatoT_Table_Entry*			old_table_elem_ptr = OPC_NIL;
	NatoT_Two_Component_Address	two_component_addr;

	/** The table is in the usage mode. Add a new entry to the table*/

	FIN (nato_table_entry_add (table_ptr, table_entry_ptr));

	/* Resize the array if necessary.								*/
	if (table_ptr->alloc_size == table_ptr->array_size)
		{
		/* Allocate enough memory.									*/
		table_ptr->alloc_size = 1.1 * table_ptr->alloc_size + 9;

		/* Use realloc to resize the array.							*/
		table_ptr->address_array = (NatoT_Table_Entry**) op_prg_mem_realloc
			(table_ptr->address_array, table_ptr->alloc_size * sizeof (NatoT_Table_Entry*));
		}

	/* Append the new entry to the array.							*/
	table_ptr->address_array [table_ptr->array_size] = table_entry_ptr;

	/* Store the entry index in the entry.							*/
	table_entry_ptr->entry_index = table_ptr->array_size;

	/* Increment the array size also.								*/
	++(table_ptr->array_size);

	/* Add the entry to the hash table also.						*/
	if (NATOC_TWO_COMPONENT_ADDR == table_ptr->addr_component_count)
		{
		/* Create a two component address structure.						*/
		two_component_addr.major_addr = inet_ipv4_address_get (table_entry_ptr->addr_major);
		two_component_addr.minor_addr = table_entry_ptr->addr_minor;

		prg_bin_hash_table_item_insert (table_ptr->hash_tables[InetC_Addr_Family_v4],
			&two_component_addr, table_entry_ptr, (void**) &old_table_elem_ptr);
		}
	else
		{
		prg_bin_hash_table_item_insert (table_ptr->hash_tables[inet_address_family_get (&(table_entry_ptr->addr_major))],
			inet_address_addr_ptr_get (&(table_entry_ptr->addr_major)), table_entry_ptr, (void**) &old_table_elem_ptr);
		}

	/* If there was an existing entry, set the default flag on both the		*/
	/* entries.																*/
	if (PRGC_NIL != old_table_elem_ptr)
		{
		table_entry_ptr->is_duplicate = (OpT_uInt8) OPC_TRUE;
		old_table_elem_ptr->is_duplicate = (OpT_uInt8) OPC_TRUE;

		/* Reset old_table_elem_ptr	*/
		old_table_elem_ptr = OPC_NIL;
		}

	FRET (NATOC_TABLE_FORM_VALID);
	}

OMSC_EXPORT int
nato_table_address_to_index (NatoT_Table_Handle table_handle, int addr_major, int addr_minor)
	{
	InetT_Address			inet_major_addr;
	int						table_index;

	/** Wrapper to nato_table_inet_address_to_index for backward	**/
	/** compatibility.												**/

	FIN (nato_table_address_to_index (table_handle, addr_major, addr_minor));

	/* Convert the given address into Inet form.					*/
	inet_major_addr = inet_address_from_ipv4_address_create (addr_major);

	table_index = nato_table_inet_address_to_index (table_handle, &inet_major_addr, addr_minor);

	/* Return the table index.										*/
	FRET (table_index);
	}

OMSC_EXPORT int
nato_table_inet_address_to_index (NatoT_Table_Handle table_handle, InetT_Address* addr_major_ptr, int addr_minor)
	{
	int			index;

	/* Obtain the NATO table index given an arbitrary address. 	*/
	/* Returns NATOC_INDEX_INVALID if address has not yet been	*/
	/* registered. 												*/

	/* Searches through ordered array as through a binary tree	*/
	/* for best performance. 									*/
	
	/* In initial implementation, should return an error if table	*/
	/* is still in constructionphase, (nt_table_build_complete() 	*/
	/* has not yet been called. 									*/

	FIN (nato_table_inet_address_to_index (table_handle, addr_major, addr_minor));

	/* Check to make sure that the table is in an array form. */
	if (table_handle->table_form != NATOC_TABLE_FORM_ARRAY)
	    {
	    /* If the table is not in an array form, complete table building. */
	    nato_table_build_complete (table_handle);
	    }

	/* Search for the table index. */
	index = nato_inet_binary_tree_search (table_handle, addr_major_ptr, addr_minor);

	/* Return the table index. */
	FRET (index);
	}

OMSC_EXPORT InetT_Address
nato_table_index_to_major_inet_address (NatoT_Table_Handle table_handle, int addr_index)
	{
	NatoT_Table_Entry	*nato_entry_ptr = OPC_NIL;
	InetT_Address		major_addr;
	
	/** Given a index in the table, return the major address	**/
	
	/** Client should take responsibility to check if the index	**/
	/** is a valid one.											**/			
	FIN (nato_table_index_to_major_inet_address (table_handle, addr_index));

	/* Check to make sure that the table is in an array form. */
	if (table_handle->table_form != NATOC_TABLE_FORM_ARRAY)
	    {
	    /* If the table is not in an array form, complete table building. */
	    nato_table_build_complete (table_handle);
	    }

	/* Get the entry in the table corresponding to the address index */
	nato_entry_ptr = nato_table_entry_get (table_handle, addr_index);

	/* Fetch the major address from the entry */
	major_addr = nato_table_entry_major_inet_addr_get (nato_entry_ptr);
	
	/* Return the major address */
	FRET (major_addr);
	}


OMSC_EXPORT int
nato_table_lower_layer_address_register (NatoT_Table_Handle table_handle, 
	int index, OpT_Int64 lower_layer_address, int lower_layer_addr_type)
	{
	/* This function is used to enter the lower layer address corresponding
	to the higher layer address index. */
	FIN (nato_table_lower_layer_address_register (table_handle, index, lower_layer_address, lower_layer_addr_type));

	/* Make sure that the address index, as well as the lower layer address type is valid.	*/
	if (lower_layer_addr_type >= NATOC_NUM_LOWER_LAYER_ADDRS)
		{
		/* The lower layer address type is invalid.	*/
		FRET (NATOC_LOWER_LAYER_ADDR_TYPE_INVALID);
		}
	else if (index >= table_handle->array_size)
		{
		/* The address index is invalid.	*/
		FRET (NATOC_INDEX_INVALID);
		}
	else
		{
		/* Enter the lower layer address into the address array. */
		(table_handle->address_array[index])->lower_layer_addr[lower_layer_addr_type] = lower_layer_address;
		}

	/* The registration was successful */
	FRET (NATOC_TABLE_FORM_VALID);
	}

OMSC_EXPORT OpT_Int64
nato_table_lower_layer_address_lookup_adv (NatoT_Table_Handle table_handle, int index, int lower_layer_addr_type, Boolean* is_dup)
      {
      /* This function is used to return the lower layer address corresponding 
       to the higher layer address index. */
      FIN (nato_table_lower_layer_address_lookup_adv (table_handle, index, lower_layer_addr_type));
      
       /* Make sure that the address index, as well as the lower layer address type is valid.	*/
       if (lower_layer_addr_type >= NATOC_NUM_LOWER_LAYER_ADDRS)
	   {
	   /* The lower layer address type is invalid.	*/
	   FRET (NATOC_LOWER_LAYER_ADDR_TYPE_INVALID);
	   }
       else if ((index < 0) || (index >= table_handle->array_size))
	   {
	   /* The address index is invalid.	*/
	   FRET (NATOC_INDEX_INVALID);
	   }
       else
	   {
	   /* Return the corresponding lower layer address. If no lower layer address
	      has been entered for the particular index, the constant 
	      NATOC_LOWER_LAYER_ADDR_UNDEFINED is returned. */
	   if (is_dup != OPC_NIL)
		   *is_dup = (table_handle->address_array[index])->is_duplicate;

	   FRET ((table_handle->address_array[index])->lower_layer_addr[lower_layer_addr_type]);
	   }
      }


OMSC_EXPORT Objid
nato_table_address_node_objid_get (NatoT_Table_Handle table_handle, int index)
      {
      /* This function is used to return the object ID associated		*/
      /* with the address whose index is passed in as the second		*/
	  /* parameter. The object ID is stored as part of the table entry	*/
	  /* for the address in question.									*/
      FIN (nato_table_address_node_objid_get (table_handle, index));
      
	   /*
		* Check the index to make sure that it is within the bounds of the
		* array.
		*/
       if (index >= table_handle->array_size)
	   	{
	   	/* The address index is invalid.	*/
	   	FRET (OPC_OBJID_INVALID);
	   	}
       else
	   	{
	   	/*
		 * Return the object ID associated with this address.
		 */
	   	FRET ((table_handle->address_array[index])->node_objid);
	   	}
      }
	  

OMSC_EXPORT int
nato_table_lower_layer_address_exists (NatoT_Table_Handle table_handle, OpT_Int64 lower_layer_addr, int lower_layer_addr_type)
	{
	int				i;

	/* This function is used to determine whether a lower layer address corresponds	*/
	/* to any major and minor address in the nato table.				*/
	FIN (nato_table_lower_layer_address_exists (table_handle, lower_layer_addr));

	/* Search through the nato table until a matching lower layer address is found,	*/
	/* and return constants that specify whether a match was found or not.		*/
      
	/* An error is returned, if the table is not yet in the usage form.		*/
	if (table_handle->table_form == NATOC_TABLE_FORM_LIST)
		{
		/* Return an error constant.	*/
		FRET (NATOC_TABLE_FORM_INVALID);
		}
	else  if (lower_layer_addr_type >= NATOC_NUM_LOWER_LAYER_ADDRS)
		{
		/* The lower layer address type is invalid.	*/
		FRET (NATOC_LOWER_LAYER_ADDR_TYPE_INVALID);
		}
	else
		{
		for (i = 0; i < table_handle->array_size; i++)
			{
			if ((table_handle->address_array[i])->lower_layer_addr[lower_layer_addr_type] == lower_layer_addr)
				{
				/* Return a constant indicating that a match was found.		*/
				FRET (NATOC_LOWER_LAYER_ADDR_EXISTS);
				}
			}

		/* This lower layer address does not correpond to any major and minor address.*/
		FRET (NATOC_LOWER_LAYER_ADDR_DOES_NOT_EXIST);
		}
	} 

OMSC_EXPORT int
nato_table_size (NatoT_Table_Handle table_handle)
	{
	int				table_size;

	/* Obtains the number of addresses registered in a NATO table. */
	FIN (nato_table_size (table_handle));

	if (NATOC_TABLE_FORM_ARRAY == table_handle->table_form)
		{
		table_size = table_handle->array_size;
		}
	else
		{
		table_size = op_prg_list_size (table_handle->address_list);
		}

	FRET (table_size);
	}

OMSC_EXPORT int
nato_binary_tree_search (NatoT_Table_Handle table_handle, int addr_major, int addr_minor)
	{
	InetT_Address			inet_major_addr;
	int						table_index;

	/** Wrapper to nato_inet_binary_tree_search for backward		**/
	/** compatibility.												**/

	FIN (nato_binary_tree_search (table_handle, addr_major, addr_minor));

	/* Convert the given address into Inet form.					*/
	inet_major_addr = inet_address_from_ipv4_address_create (addr_major);

	table_index = nato_inet_binary_tree_search (table_handle, &inet_major_addr, addr_minor);

	/* Return the table index.										*/
	FRET (table_index);
	}

OMSC_EXPORT int
nato_inet_binary_tree_search (const NatoT_Table_Handle nato_table, const InetT_Address* addr_major_ptr, int addr_minor) 
	{
	NatoT_Table_Entry*			table_entry_ptr;
	NatoT_Two_Component_Address	two_component_addr;
	PrgT_Bin_Hash_Table*		hash_table_ptr;

	FIN (nato_inet_binary_tree_search (nato_table, addr_major, addr_minor));
		
	/* Perform a hash table lookup for the address.			*/
	if (NATOC_TWO_COMPONENT_ADDR == nato_table->addr_component_count)
		{
		/* Create a two component address structure.						*/
		two_component_addr.major_addr = inet_ipv4_address_get (*addr_major_ptr);
		two_component_addr.minor_addr = addr_minor;

		table_entry_ptr = (NatoT_Table_Entry*) prg_bin_hash_table_item_get (nato_table->hash_tables[InetC_Addr_Family_v4],
			&two_component_addr);
		}
	else
		{
		/* Make sure the IP address is valid, otherwise		*/
		/* return an invalid nato index to the caller.		*/
		if (!inet_address_valid (*addr_major_ptr))
			{
			/* No match is found. 							*/
			FRET (NATOC_INDEX_INVALID);
			}
		/* The IPv6 NATO table may be NIL if there are no v6 interfaces in the network.	*/
		/* It is still possible to have v6 addresses in BGP NLRI etc. that could 		*/
		/* result in a call to this function with a v6 address.							*/
		hash_table_ptr = nato_table->hash_tables [inet_address_family_get (addr_major_ptr)];
		table_entry_ptr = (NatoT_Table_Entry*) ((OPC_NIL == hash_table_ptr) ? OPC_NIL : 
			prg_bin_hash_table_item_get (hash_table_ptr, inet_address_addr_ptr_get_const (addr_major_ptr)));
		}
	
	if (OPC_NIL == table_entry_ptr)
		{
		/* No match is found. */
		FRET (NATOC_INDEX_INVALID);
		}
	else
		{
		FRET (table_entry_ptr->entry_index);
		}
	}
 
static int
nato_one_comp_addr_compare_proc (const void* table_elem_pptr_a, const void* table_elem_pptr_b)
	{
	int				ret_value;
	/* This function is used to find an element in a list. */
	FIN (nato_addr_compare_proc (table_elem_pptr_a, table_elem_pptr_b));
       
	/* This function will be used only to find a element in	*/
	/* an unsorted array. So all we have to do is return 0	*/
	/* if the two elements are equal and a non-zero value	*/
	/* otherwise.											*/
	/* Take the inverse of the value returned by			*/
	/* inet_address_ptr_equal.								*/
	ret_value = ! (inet_address_ptr_equal (&(((const NatoT_Table_Entry*) table_elem_pptr_a)->addr_major),
										   &(((const NatoT_Table_Entry*) table_elem_pptr_b)->addr_major)));

	FRET (ret_value);
	}
		   
OMSC_EXPORT int
nato_table_print (NatoT_Table_Handle table_handle)
    {
    int				i, table_size;
	int				j;
    char			str0[512];
    Boolean			two_component_addrs;
	char			major_addr_str [IPC_ADDR_STR_LEN];
	NatoT_Table_Entry*	ith_entry_ptr;
	char			lower_layer_addr_strs [NATOC_NUM_LOWER_LAYER_ADDRS] [64];

    /* This procedure is used to print out the contents of the nato table. */
    FIN (nato_table_print (table_handle));

    two_component_addrs = OPC_FALSE;

	/* Find out the number of entries in the table.							*/
    if (table_handle->table_form == NATOC_TABLE_FORM_LIST)
		{
		table_size = op_prg_list_size (table_handle->address_list);
		}	
    else
		{
		table_size = table_handle->array_size;
		}

	sprintf (str0, "Global Address Table Contents for: (%s)", table_handle->table_name);
	op_prg_odb_print_major (str0, OPC_NIL);

	sprintf (str0, "Total size: %d, Number of IPv4 addresses: %d", table_size, table_handle->num_ipv4_addresses);
	op_prg_odb_print_major (str0, OPC_NIL);

	/*	Determine whether 2-component addresses are used. */
	if (table_handle->addr_component_count == NATOC_TWO_COMPONENT_ADDR)
		{
		op_prg_odb_print_minor ("Internal Addr.	Major Addr.	Minor Addr. Type 0  Type 1  Type 2  Type 3", OPC_NIL);
		two_component_addrs = OPC_TRUE;
		}
	else
		{
		op_prg_odb_print_minor ("Internal Addr.	Major Addr.", OPC_NIL);
		}

	/* Print the contents of the nato table. */
	for (i=0; i < table_size; i++)
		{
		/* Get the ith entry.							*/
		if (table_handle->table_form == NATOC_TABLE_FORM_LIST)
			{
			ith_entry_ptr = (NatoT_Table_Entry*) op_prg_list_access (table_handle->address_list, i);
			}	
		else
			{
			ith_entry_ptr = table_handle->address_array[i];
			}

		inet_address_print (major_addr_str, ith_entry_ptr->addr_major);

		for (j = 0; j < NATOC_NUM_LOWER_LAYER_ADDRS; j++)
			{
			if (NATOC_LOWER_LAYER_ADDR_UNDEFINED == ith_entry_ptr->lower_layer_addr [j])
				{
				strcpy (lower_layer_addr_strs [j], "Undef");
				}
			else
				{
				sprintf (lower_layer_addr_strs [j], OPC_INT64_FMT, ith_entry_ptr->lower_layer_addr [j]);
				}
			}

		if (two_component_addrs == OPC_TRUE)
			{
			sprintf (str0, "%d)		(%s)		(%d)   (%s)   (%s)   (%s)   (%s)", i,
				major_addr_str, ith_entry_ptr->addr_minor, lower_layer_addr_strs [0],
				lower_layer_addr_strs [1], lower_layer_addr_strs [2], lower_layer_addr_strs [2]);
			op_prg_odb_print_minor (str0, OPC_NIL);
			}
		else
			{
			sprintf (str0, "%d)			(%s)   (%s)   (%s)   (%s)   (%s)", i, major_addr_str,
				lower_layer_addr_strs [0], lower_layer_addr_strs [1], lower_layer_addr_strs [2],
				lower_layer_addr_strs [2]);
			op_prg_odb_print_minor (str0, OPC_NIL);
			}
		}
	FRET (NATOC_TABLE_FORM_VALID);
	}

/** Procedures to support table iteration. **/

OMSC_EXPORT NatoT_Table_Entry *
nato_table_entry_get (NatoT_Table_Handle table_handle, int index)
	{
	NatoT_Table_Entry *		entry_ptr;

	/** Get a nato table entry for a particular index. **/
	FIN (nato_table_entry_get (table_handle, index));	

	/* First check the form of the table.  The form will guide how */
	/* we access the table entry.                                  */
	if (table_handle->table_form == NATOC_TABLE_FORM_LIST)
		{
		/* Table is in list form, so use the list package to access the entry. */
		entry_ptr = (NatoT_Table_Entry *) op_prg_list_access (table_handle->address_list, index);
		}
	else
		{
		/* Table is in array form, so use index into array to access the entry. */
		entry_ptr = table_handle->address_array [index];
		}

	FRET (entry_ptr);
	}

OMSC_EXPORT InetT_Address
nato_table_entry_major_inet_addr_get (NatoT_Table_Entry *table_entry_ptr)
	{
	/** Extract the major address from a nato table entry. **/
	FIN (nato_table_entry_major_inet_addr_get (table_entry_ptr));
	FRET (table_entry_ptr->addr_major);
	}

OMSC_EXPORT int
nato_table_entry_minor_addr_get (NatoT_Table_Entry *table_entry_ptr)
	{
	/** Extract the minor address from a nato table entry. **/
	FIN (nato_table_entry_minor_addr_get (table_entry_ptr));
	FRET (table_entry_ptr->addr_minor);
	}

OMSC_EXPORT OpT_Int64
nato_table_entry_phys_addr_get (NatoT_Table_Entry *table_entry_ptr, int phys_addr_type)
	{
	/** Extract physical (lower-layer) address of a particular **/
	/** type from nato table entry.                            **/
	FIN (nato_table_entry_phys_addr_get (table_entry_ptr, phys_addr_type));

	/* Make sure the address type is valid. */
	if ((phys_addr_type < 0) || (phys_addr_type >= NATOC_NUM_LOWER_LAYER_ADDRS))
		{
		/* If the address is invalid, return an invalid address constant. */
		FRET (NATOC_LOWER_LAYER_ADDR_TYPE_INVALID);
		}

	FRET (table_entry_ptr->lower_layer_addr [phys_addr_type]);
	}

OMSC_EXPORT Boolean
nato_table_entry_is_duplicate (NatoT_Table* table_handle, int entry_index)
	{
	/** Checks if the given entry is a duplicate entry.			**/

	FIN (nato_table_entry_is_duplicate (table_handle, entry_index));

	FRET ((Boolean) table_handle->address_array[entry_index]->is_duplicate);
	}

OMSC_EXPORT InetT_Address
nato_nbr_ip_addr_in_range_find_unique (InetT_Address_Range* addr_range_ptr, int* num_addrs_in_range)
	{
	NatoT_Table_Handle		address_table;
	NatoT_Table_Entry*		entry_ptr;
	int						num_entries, entry_index;
	InetT_Address			nbr_ip_addr;	
	
	/** Given an address range, this function tries to find a unique address 	**/
	/** in the NATO table that belongs to the same subnet but is not the same	**/
	/** address. This function is useful in resolving an outgoing interface to	**/
	/** a next-hop address for static route configurations.						**/
	
	FIN (nato_nbr_ip_addr_in_range_find_unique ());

	*num_addrs_in_range = 0;

	/* The NATO table is not sorted in any order. Loop through the array and	*/
	/* find an address in the same subnet.										*/
	
	address_table = nato_table_handle_get ("ip_table");

	num_entries = nato_table_size (address_table);

	for (entry_index = 0; entry_index < num_entries; entry_index++)
		{
		entry_ptr = nato_table_entry_get (address_table, entry_index);
		
		if (inet_address_range_check (entry_ptr->addr_major, addr_range_ptr) == OPC_TRUE)
			{
			/* This address falls in the given range. Make sure this address is a 	*/
			/* different address in the range and not the same address. We want to	*/
			/* find the neighbor of an interface, not the interface itself.			*/
			if (inet_address_range_address_equal (addr_range_ptr, &entry_ptr->addr_major) == OPC_FALSE)
				{
				/* The current address belongs to the same range but is not the address itself.	*/
				/* This is a neighbor of the given address range. Increment the neighbor count.	*/
				(*num_addrs_in_range)++;

				/* The calling function is interested only in a unique neighbor. If we have	*/
				/* found multiple neighbors, then return failure. Note that the calling		*/
				/* function does not (must not) care about the actual number of addresses 	*/
				/* in the subnet. It is only interested in knowing if there is one or many	*/
				/* neighbors. Hence the search can be stopped here.							*/
				if (*num_addrs_in_range > 1)
					FRET (INETC_ADDRESS_INVALID);

				/* Cache the matching IP address to return to the calling function.	*/
				nbr_ip_addr = entry_ptr->addr_major;
				}
			}
		}
	
	/* We have gone through all the IP addresses in the table.	*/
	if (*num_addrs_in_range == 0)
		{
		/* No address has been found in the given subnet.	*/
		FRET (INETC_ADDRESS_INVALID);
		}
	else
		{
		/* We have found a unique neighbor in the given range. Return a copy.	*/
		FRET (inet_address_copy (nbr_ip_addr));
		}
	}			
			
	
   	
