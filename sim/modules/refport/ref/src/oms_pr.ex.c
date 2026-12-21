/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/utilities/oms/oms_pr.ex.c (39889 bytes, 1339 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/* Opnet Model Support package	*/
/* Process Registry sub-package	*/

/****************************************/
/*  	Copyright (c) 1987-2008		*/
/*     by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

/* Define symbolic constant for export. */
#define OMSC_EXPORT     DLLEXPORT

/* ---- (SECTION_INC) Include Directives ---- */
#include "opnet.h"
#include "oms_pr.h"

#include <stdarg.h>
#include <string.h>
#include <stddef.h>

/* Private data structures */

struct OmsT_Pr_Process_Record
	{
	PrgT_Mt_Spinlock	spinlock;
	List				attr_list;
	};

typedef List * OmsT_Pr_Process_Registry;	/* list of OmsT_Pr_Process_Record */


typedef union
	{
	Objid					objid;
	char*					string;
	double					number;
	List*					string_list_ptr;
	Prohandle				pro_handle;
	void*					address;
	OpT_Int32				int32;
	OpT_Int64				int64;
	} OmsT_Pr_Attr_Value;


typedef struct
	{
	const char*				const_name;
	OmsC_Attr_Type			type;	
	OmsT_Pr_Attr_Value		value;
	} OmsT_Pr_Attr;


/* ---- (SECTION_GD) Global Data ---- */


/* Process registry, initialized to empty state. */
static OmsT_Pr_Process_Registry  	OmsI_Pr_Process_Registry = OPC_NIL;
static PrgT_Mt_Spinlock				OmsI_Pr_Spinlock = PRGC_MT_SPINLOCK_INIT;

/* Define the hash table. It is a pointer to List*, thus it is List**	*/
static List**						Oms_Pr_Hash_Table = OPC_NIL;

/* ---- (SECTION LP) Local Prototypes ---- */
static Compcode
oms_pr_rec_verify (OmsT_Pr_Process_Record* pr_rec_ptr, 
	List* spec_attr_list_ptr, Objid neighbor_objid, int skip_first);

static int
oms_pr_reg_compare (const void* record_a, const void* record_b);

static OmsT_Pr_Process_Record*
oms_pr_process_record_create (void);

static OmsT_Pr_Attr*
oms_pr_process_attr_create (void);

static int
oms_pr_attr_compare (OmsT_Pr_Attr* attr0_ptr, OmsT_Pr_Attr* attr1_ptr);

static OmsT_Pr_Handle
oms_pr_process_handle_generate (OmsT_Pr_Process_Record* rec_ptr);

static OmsT_Pr_Attr*
oms_pr_attr_find (PrgT_List_Cell ** start_attr_list_cell_pptr,  
	const char* const_attr_name, OmsC_Attr_Type attr_type);

static void
oms_pr_process_record_add (OmsT_Pr_Process_Registry reg_ptr, OmsT_Pr_Process_Record* rec_ptr);

static int
oms_pr_attr_name_type_comp (const void * v1, const void* v2);

static int
oms_pr_process_hash_create (void);

static int
oms_pr_process_hash_insert (Objid node_id, OmsT_Pr_Process_Record* pr_rec_ptr);

static List*
oms_pr_process_hash_get (Objid node_id);

static void
oms_pr_error (const char* msg0, const char* msg1, const char* msg2);

/* ---- (SECTION_ECP) Externally Callable Procedures ---- */


OMSC_EXPORT OmsT_Pr_Handle
oms_pr_process_register (Objid node_objid, Objid module_objid, Prohandle op_pro_handle, const char* process_name)
	{
	OmsT_Pr_Handle				pr_reg_handle;
	OmsT_Pr_Process_Record*		pr_rec_ptr;

	/** Register a process in the model-wide registry. The registration requires	**/
	/** the process' vital attributes to be specified and returns a handle for		**/
	/** subsequent access (i.e., to add or query attributes for this process).		**/
	FIN (oms_pr_process_register (node_objid, module_objid, op_pro_handle, process_name))

	/* Create and initialize a new process record to add to registry. 	*/
	pr_rec_ptr = oms_pr_process_record_create ();

	/* Obtain a process handle for the process record.	*/
	pr_reg_handle = oms_pr_process_handle_generate (pr_rec_ptr);

	/* Add the required attributes (passed to this procedure) to the record. 	*/
	oms_pr_attr_set ((OmsT_Pr_Handle) pr_reg_handle,
		"node objid", 		OMSC_PR_OBJID, 		node_objid,
		"module objid", 	OMSC_PR_OBJID,		module_objid,
		"process handle",	OMSC_PR_PROHANDLE, 	op_pro_handle,
		"process name",		OMSC_PR_STRING,		process_name,
		OPC_NIL);
	
	/* Serialize execution */
	prg_mt_spinlock_acquire (&OmsI_Pr_Spinlock);

	if (!OmsI_Pr_Process_Registry)
		OmsI_Pr_Process_Registry = op_prg_list_create ();

	/* Add the record to the registry.	*/
	oms_pr_process_record_add (OmsI_Pr_Process_Registry, pr_rec_ptr);
	
	/* Create hash table is needed		*/
	if (!Oms_Pr_Hash_Table)
		{
		if (oms_pr_process_hash_create () == OPC_FALSE)
			oms_pr_error ("Unable to allocate memory for array", OPC_NIL, OPC_NIL);
		}
	
	/* Insert into the hash table		*/
	oms_pr_process_hash_insert (node_objid, pr_rec_ptr);

	/* end of serialized block */
	prg_mt_spinlock_release (&OmsI_Pr_Spinlock);
	
	/* Return the process handle which the client can use to access the record.	*/
	FRET (pr_reg_handle);
	}

OMSC_EXPORT Compcode
oms_pr_process_discover (Objid neighbor_objid, List* pr_handle_list_ptr, const char* attr0_name, ...)
	{
	List						spec_attr_list;
	Objid						node_objid = OPC_OBJID_INVALID;
	va_list						alist;
	const char					* const_attr_name;

	static const char	* const_node_objid_str = OPC_NIL;
	static const char	* const_module_objid_str = OPC_NIL;

	/** Obtain a handle for a process matching specific attributes values. 			**/
	/** The arguments are grouped in name-type-value triplets, and all attribute	**/
	/** values must match those in the registry record for a match to be 			**/
	/** returned. Failure status returned if no registered processes match.			**/
	FIN (oms_pr_process_discover (<args>))
	
	/* Initialize the list of process handles (result of this procedure). 	*/
	op_prg_list_init (pr_handle_list_ptr);
	
	/* Check for a specified neighbor_objid, which can be used to 	*/
	/* determine the module objid for a sorted search.				*/
	if (neighbor_objid != OPC_OBJID_INVALID)
		{
		node_objid = op_topo_parent (neighbor_objid);
		}	

	/* Point to the first unnamed argument in the argument list. 	*/
	/* This argument is the value of the first attribute (attr0). 	*/
	va_start (alist, attr0_name);

	/* Construct an attribute list containing the info specified in the args.	*/
	/* A loop will traverse the argument list to build the list. Init the list.	*/
	prg_list_init (&spec_attr_list);

	/* To boot-strap the loop, place attr0's name in generic variables. 	*/
	const_attr_name = prg_string_const (attr0_name);

	if (!const_node_objid_str)
		{
		const_node_objid_str = prg_string_const ("node objid");
		const_module_objid_str = prg_string_const ("module objid");		
		}

	/* Continue traversing the argument list until a NIL attr. name occurs.		*/
	while (const_attr_name != OPC_NIL)
		{
		OmsC_Attr_Type		attr_type;
		OmsT_Pr_Attr		*spec_attr_ptr;
			
		/* At the top of the loop (i.e., here), the next attribute's name is	*/
		/* expected to already have been loaded in the 'attr_name' variable. 	*/

		/* Get the type of the attribute. */
		attr_type = (OmsC_Attr_Type) va_arg (alist, int);

		/* Create an attribute structure to contain the name, type, and value. 	*/
		spec_attr_ptr = oms_pr_process_attr_create ();

		/* Complete the name and type components of the attribute. 	*/
		/* Note: the name can simply be copied as a pointer because	*/
		/* this entire list is only temporary for the purposes of 	*/
		/* comparison with the registry. 							*/
		spec_attr_ptr->const_name = const_attr_name;
		spec_attr_ptr->type = attr_type;

		/* Using the type of the attribute, load its value into the attr. DS.	*/
		switch (attr_type)
			{
			case OMSC_PR_OBJID:
				{
				/* The attribute is an Object ID. Load its value. 	*/
				spec_attr_ptr->value.objid = va_arg (alist, Objid);

				/*	Check to see if this is a node objid or module	*/
				/*	objid, in which case, find the node_objid for a	*/
				/*	sorted search. First check to see if a node	*/
				/*	objid has already been located.					*/
				if (node_objid == OPC_OBJID_INVALID)
					{
					if (const_attr_name == const_node_objid_str)
						node_objid =  spec_attr_ptr->value.objid;
					else if (const_attr_name == const_module_objid_str)
						node_objid =  op_topo_parent (spec_attr_ptr->value.objid);
					}

				break;
				}

			case OMSC_PR_STRING:
				{
				/* The attribute is a string. Load its value. 	*/
				spec_attr_ptr->value.string = va_arg (alist, char*);
				break;
				}

			case OMSC_PR_NUMBER:
				{
				/* The attribute is a number (stored as a double even	*/
				/* if it is a whole number). Load its value. 			*/
				spec_attr_ptr->value.number = va_arg (alist, double);
				break;
				}

			case OMSC_PR_INT32:
				{
				spec_attr_ptr->value.int32 = va_arg (alist, OpT_Int32);
				break;
				}

			case OMSC_PR_INT64:
				{
				spec_attr_ptr->value.int64 = va_arg (alist, OpT_Int64);
				break;
				}

			case OMSC_PR_STRINGLIST:
				{
				/* The attribute is a string list. Load its value. 		*/
				spec_attr_ptr->value.string_list_ptr = va_arg (alist, List*);
				break;
				}

			case OMSC_PR_PROHANDLE:
				{
				/* The attribute is an opnet process handle. Load its value.	*/
				spec_attr_ptr->value.pro_handle = va_arg (alist, Prohandle);
				break;
				}

			case OMSC_PR_POINTER:
				{
				/* The attribute is a memory address. Load its value.	*/
				spec_attr_ptr->value.address = va_arg (alist, void*);
				break;
				}
				
			case OMSC_PR_INVALID:
				break;
			}

		/* Add the specified attribute to the sorted temp. list.	 	*/
		op_prg_list_insert_sorted (&spec_attr_list, spec_attr_ptr, oms_pr_attr_name_type_comp);

		/* Obtain the name of the next attribute; this may be a NIL pointer. 	*/
		/* in which case, the end of the argument list has been reached. 		*/
		const_attr_name = prg_string_const (va_arg (alist, const char*));
		}

	/* Serialize registry access */
	prg_mt_spinlock_acquire (&OmsI_Pr_Spinlock);

	/* No matching records if registry is not setup yet */
	if (!OmsI_Pr_Process_Registry)
		goto nomatch;
	
	/*	If, after parsing the process matching attributes, the node objid	*/
	/*	cannot be determined, a sequential search is required.				*/
	if (node_objid == OPC_OBJID_INVALID)
		{
		PrgT_List_Cell	* cell_ptr;
		
		if (op_prg_odb_ltrace_active ("oms_pr_warn"))
			{
			op_prg_odb_print_minor ("Sequential search", OPC_NIL);
			}
		
		/* Loop through the process registry's list of records. For each	*/
		/* record, look for a match relative to the specified attributes. 	*/
		cell_ptr = prg_list_head_cell_get (OmsI_Pr_Process_Registry);
		while (cell_ptr)
			{
			/* Obtain the i_th process record. 	*/
			OmsT_Pr_Process_Record* pr_rec_ptr =
				(OmsT_Pr_Process_Record*) prg_list_cell_data_get (cell_ptr);
	
			/* Check if all specified attributes match in terms of name, type, and value. 	*/
			if (oms_pr_rec_verify (pr_rec_ptr, &spec_attr_list,
				neighbor_objid, OPC_FALSE) == OPC_COMPCODE_SUCCESS)
				{
				/* Add the process record to the result list. */
				op_prg_list_insert (pr_handle_list_ptr, pr_rec_ptr, OPC_LISTPOS_TAIL);	
				}

			cell_ptr = prg_list_cell_next_get (cell_ptr);
			}	
		}

	/*	Access the list via the the hash table	*/
	else
		{
		List*						process_record_lptr;
		PrgT_List_Cell * 			cell_ptr;
		OmsT_Pr_Process_Record   	test_pr_rec;
		OmsT_Pr_Process_Record*   	test_pr_rec_ptr;
		
		/* Get the list from the hash table, if no hit, returns failure	*/
		process_record_lptr = oms_pr_process_hash_get (node_objid);
		if (!process_record_lptr)
			goto nomatch;
				
		/*	Initialize the test record.										*/
		test_pr_rec_ptr = &test_pr_rec;
		test_pr_rec_ptr->spinlock = PRGC_MT_SPINLOCK_INIT;
		op_prg_list_init (&test_pr_rec_ptr->attr_list);

		/*	Set the node objid, as this will be used for comparison  in the	*/
		/*	sorted list.													*/
		oms_pr_attr_set (test_pr_rec_ptr, "node objid", OMSC_PR_OBJID, node_objid, OPC_NIL);

		/* Loop through the process hash table list of records. For each	*/
		/* record, look for a match relative to the specified attributes. 	*/
		cell_ptr = prg_list_head_cell_get (process_record_lptr);
		while (cell_ptr)
			{
			/* Obtain the i_th process record. 	*/
			OmsT_Pr_Process_Record* pr_rec_ptr =
				(OmsT_Pr_Process_Record*) prg_list_cell_data_get (cell_ptr);

			/* Check if all specified attributes match in terms of name, type, and value. 	*/
			if (oms_pr_rec_verify (pr_rec_ptr, &spec_attr_list,
				neighbor_objid, OPC_FALSE) == OPC_COMPCODE_SUCCESS)
				{
				/* Add the process record to the result list. */
				op_prg_list_insert (pr_handle_list_ptr, pr_rec_ptr, OPC_LISTPOS_TAIL);	
				}
			
			cell_ptr = prg_list_cell_next_get (cell_ptr);
			}	

       	/* Free the memory occupied by the attribute list elements.             */
		prg_list_free (&test_pr_rec_ptr->attr_list);
		}

 nomatch:
	
	/* end of serialized block */
	prg_mt_spinlock_release (&OmsI_Pr_Spinlock);

	/* Free the memory allocated by the temporary list and its elemets.			*/
	prg_list_free (&spec_attr_list);

	/* Return a success code inidicating whether any matches were found at all. 	*/
	if (!op_prg_list_size (pr_handle_list_ptr))
		FRET (OPC_COMPCODE_FAILURE);

	FRET (OPC_COMPCODE_SUCCESS);
	}



static Compcode
oms_pr_rec_verify (OmsT_Pr_Process_Record* pr_rec_ptr, List* spec_attr_list_ptr,
	Objid neighbor_objid, int PRG_ARG_UNUSED(skip_first))
	{
	PrgT_List_Cell		* start_cell_ptr;
	PrgT_List_Cell		* spec_cell_ptr;
	
	/** Determine if a process record matches all of the attributes specified in**/
	/** a list of requested attr-value pairs. Supports an option for rejecting 	**/
	/** a process record that is not for a module that is a neighbor of another	**/
	/** specified module. The 'skip first' option allows the first attribute in	**/
	/** the specified attribute list to not be verified. 						**/
	/** Node: the spec list should be a sorted list by oms_pr_name_type_comp()	**/
	FIN (oms_pr_rec_verify (pr_rec_ptr, spec_attr_list_ptr, neighbor_objid, skip_first));

	/* Serialize record access */
	prg_mt_spinlock_acquire (&pr_rec_ptr->spinlock);

	start_cell_ptr = prg_list_head_cell_get (&pr_rec_ptr->attr_list);

	/* Loop through the specified attribute list. */
	for (spec_cell_ptr = prg_list_head_cell_get (spec_attr_list_ptr);
		 spec_cell_ptr; spec_cell_ptr = prg_list_cell_next_get (spec_cell_ptr))
		{
		OmsT_Pr_Attr*	proc_attr_ptr;
		
		/* Obtain the specified attribute. */
		OmsT_Pr_Attr * spec_attr_ptr =
			(OmsT_Pr_Attr*) prg_list_cell_data_get (spec_cell_ptr);
		
		/* Look for the attribute in the process record's attribute list 	*/
		/* starting from the postion start_index. Since the spec list is	*/
		/* a sorted list, we only need to search any element above  		*/
		/* previous hit postion												*/
		proc_attr_ptr = oms_pr_attr_find (&start_cell_ptr,
			spec_attr_ptr->const_name, spec_attr_ptr->type);
		
 		/* The process record must contain all of the attributes and match their values;	*/
		/* if not, it is of no interest.													*/
		if (proc_attr_ptr == OPC_NIL)
			{
			prg_mt_spinlock_release (&pr_rec_ptr->spinlock);
			FRET (OPC_COMPCODE_FAILURE)
			}

		/* Since a name and type match was found, check the value. 	*/
		if (oms_pr_attr_compare (proc_attr_ptr, spec_attr_ptr) != OPC_TRUE)
			{	
			/* The process record is not of interest. */
			prg_mt_spinlock_release (&pr_rec_ptr->spinlock);
			FRET (OPC_COMPCODE_FAILURE);
			}
		}
	
	/* Moved this after attribute checking, due to relative		*/
	/* cost of op_topo_connect_count (60 times more expensive than 		*/
	/* attribute comparison and list access).							*/
	/* If a module objid has been specified for neighbor testing, only 	*/
	/* consider processes that reside within modules that are neighbors	*/
	/* of the specified processor/queue. 								*/
	if (neighbor_objid != OPC_OBJID_INVALID)
		{
		OmsT_Pr_Attr*		proc_attr_ptr;
		static const char *	const_module_objid_str = OPC_NIL;
		
		/* Obtain the value of the module objid attribute for the process	*/
		/* We should search from the head									*/
		start_cell_ptr = prg_list_head_cell_get (&pr_rec_ptr->attr_list);
		if (!const_module_objid_str)
			const_module_objid_str = prg_string_const ("module objid");
		
		proc_attr_ptr = oms_pr_attr_find (&start_cell_ptr,
			const_module_objid_str, OMSC_PR_OBJID);
		
		/* If no connections exist between the modules (of any type), 	*/
		/* then the process record does not verify successfully. 		*/
		/* PLP 5738 - Check connection in both directions.				*/
		if ((op_topo_connect_count (neighbor_objid, proc_attr_ptr->value.objid, OPC_OBJMTYPE_CONN) == 0) &&
			(op_topo_connect_count (proc_attr_ptr->value.objid, neighbor_objid, OPC_OBJMTYPE_CONN) == 0))
			{
			prg_mt_spinlock_release (&pr_rec_ptr->spinlock);
			FRET (OPC_COMPCODE_FAILURE);
			}
		}
	
	prg_mt_spinlock_release (&pr_rec_ptr->spinlock);

	/* All spec attrs. have been matched. Return a success code. */
	FRET (OPC_COMPCODE_SUCCESS);
	}

static int
oms_pr_attr_name_type_comp (const void * p1, const void * p2)
	{
	ptrdiff_t 		nd;
	OmsT_Pr_Attr* v1 = (OmsT_Pr_Attr* )p1;
	OmsT_Pr_Attr* v2 = (OmsT_Pr_Attr* )p2;
	
	/** This function compares two attributes' name and type.	**/
	/** It compares type first, then name. Returns:				**/
	/** 0 - if node name and type are the same. 				**/
	/** 1 - if recoard v1 < record v2							**/
	/** -1 - if record v1 > record v2							**/
	FIN (oms_pr_attr_name_type_comp (<args>))
	
	nd = v2->const_name - v1->const_name;
	if (nd)
		{
		FRET ((nd > 0) ? 1 : -1);
		}

	nd = v2->type - v1->type;

	FRET ((nd > 0) ? 1 : (nd < 0) ? -1 : 0);
	}

static const char *
oms_pr_attr_type_stringify (OmsC_Attr_Type attr_type)
	{
	const char * str;
	
	/* Return string reporesentation of the attribute type */
	FIN (oms_pr_attr_type_stringify);
	
	switch (attr_type)
		{
		case OMSC_PR_OBJID:		str = "OMSC_PR_OBJID"; break;
		case OMSC_PR_STRING:	str = "OMSC_PR_STRING"; break;
		case OMSC_PR_NUMBER:	str = "OMSC_PR_NUMBER"; break;
		case OMSC_PR_STRINGLIST:str = "OMSC_PR_STRINGLIST"; break;
		case OMSC_PR_PROHANDLE:	str = "OMSC_PR_PROHANDLE"; break;
		case OMSC_PR_POINTER:	str = "OMSC_PR_POINTER"; break;
		case OMSC_PR_INT32:		str = "OMSC_PR_INT32"; break;
		case OMSC_PR_INT64:		str = "OMSC_PR_INT64"; break;
		case OMSC_PR_INVALID:	str = "OMSC_PR_INVALID"; break;
		default:				str = "Unknown"; break;
		}

	FRET (str);
	}

OMSC_EXPORT Compcode
oms_pr_attr_set (OmsT_Pr_Handle pr_handle, ...)
	{
	const char*					const_attr_name;
	OmsC_Attr_Type				attr_type;
	OmsT_Pr_Process_Record*		pr_rec_ptr;
	OmsT_Pr_Attr*				attr_ptr;
	va_list						alist;
	List*						string_list_ptr;
	char*						string;

	/** Assign an attribute of a given process a value. The attribute is created.	**/
	/** for the process if it does not already exist. If it does exist and the 		**/
	/** type does not match, its type and value are changed. 						**/
	FIN (oms_pr_attr_set (pr_handle, attr_value))

	/* Extract the process record's address from the process handle. 	*/
	pr_rec_ptr = pr_handle;

	/* serialize attribute list access */
	prg_mt_spinlock_acquire (&pr_rec_ptr->spinlock);
	
	/* Position the argument pointer at the first argument. 	*/
	va_start (alist, pr_handle);

	/* Obtain the attribute name. Keep processing attrs. until 	*/
	/* the special "end-marker"	attribute name is found. 		*/
	const_attr_name = prg_string_const (va_arg (alist, char*));

	while (const_attr_name != OPC_NIL)
		{
		PrgT_List_Cell	* start_cell_ptr;
		
		/* An additional attr. is present in the arg list. Obtain the attribute type.	*/
		attr_type = (OmsC_Attr_Type) va_arg (alist, int);

		/* Determine if the process record already contains an attribute 	*/
		/* 	with given type and name. 										*/
		start_cell_ptr = prg_list_head_cell_get (&pr_rec_ptr->attr_list);
		attr_ptr = oms_pr_attr_find (&start_cell_ptr, const_attr_name, attr_type);

		/* If not, create one, assign its type and name and install it in	*/
		/* the process record's attribute list. 							*/
		if (attr_ptr == OPC_NIL)
			{
			/* Allocate memory for attr_ptr and assign the value			*/
			attr_ptr = oms_pr_process_attr_create ();
			attr_ptr->type = attr_type;
	
			attr_ptr->const_name = const_attr_name;

			/* We will insert it to a sorted list by attr type & name		*/
			op_prg_list_insert_sorted (&pr_rec_ptr->attr_list, attr_ptr, oms_pr_attr_name_type_comp);
			}
		else
			{
			/* Return failure if new attribute type is different 			*/
			if (attr_ptr->type != attr_type)
				FRET (OPC_COMPCODE_FAILURE); 
			}

		/* At this point an attribute with correct type and name exist; 	*/
		/* Depending on the type, read the attribute value from the arg.	*/
		/* list.															*/

		switch (attr_type)
			{
			case OMSC_PR_OBJID:
				{
				/* The attribute is an Object ID. Load its value. 	*/
				attr_ptr->value.objid = va_arg (alist, Objid);
				break;
				}
	
			case OMSC_PR_STRING:
				{
				/* The attribute is a string. Load its value. 	*/
				string = va_arg (alist, char*);
	
				/* Allocate memory for the string and copy contents. 	*/
				attr_ptr->value.string = (char *)op_prg_mem_alloc (strlen (string) + 1);
				strcpy (attr_ptr->value.string, string);
				break;
				}
	
			case OMSC_PR_NUMBER:
				{
				/* The attribute is a number (stored as a double even	*/
				/* if it is a whole number). Load its value. 			*/
				attr_ptr->value.number = va_arg (alist, double);
				break;
				}
	
			case OMSC_PR_INT32:
				{
				attr_ptr->value.int32 = va_arg (alist, OpT_Int32);
				break;
				}
	
			case OMSC_PR_INT64:
				{
				attr_ptr->value.int64 = va_arg (alist, OpT_Int64);
				break;
				}
	
			case OMSC_PR_STRINGLIST:
				{
				/* The attribute is a string list. Load its value. 		*/
				string_list_ptr = va_arg (alist, List*);
	
				/* If the attribute already has a list, deallocate its elements. 	*/
				if (attr_ptr->value.string_list_ptr != OPC_NIL)
					op_prg_list_free (attr_ptr->value.string_list_ptr);
	
				/* Otherwise, create a list for the attribute.	*/
				else 
					{
					attr_ptr->value.string_list_ptr = op_prg_list_create ();
					}
	
				/* The attribute's string list is now in place and empty; copy the list contents. 	*/
				op_prg_list_elems_copy (string_list_ptr, attr_ptr->value.string_list_ptr);
	
				break;
				}
	
			case OMSC_PR_PROHANDLE:
				{
				/* The attribute is an opnet process handle. Load its value.	*/
				attr_ptr->value.pro_handle = va_arg (alist, Prohandle);
				break;
				}
			
			case OMSC_PR_POINTER:
				{
				/* The attribute is a memory address.  Load its value. 	*/
				attr_ptr->value.address = va_arg (alist, void*);
				break;
				}
			default:
				{
				FRET (OPC_COMPCODE_FAILURE);
				}
			}
		
		/* Obtain the next attribute's name (if any). 	*/
		const_attr_name = prg_string_const (va_arg (alist, char*));
		}
	
	/* Unlock the serialization mutex.					*/
	prg_mt_spinlock_release (&pr_rec_ptr->spinlock);
	
	FRET (OPC_COMPCODE_SUCCESS)
	}

OMSC_EXPORT Compcode
oms_pr_attr_get (OmsT_Pr_Handle pr_handle, const char* attr_name, OmsC_Attr_Type attr_type, ...)
	{
	OmsT_Pr_Process_Record*		pr_rec_ptr;
	OmsT_Pr_Attr*				attr_ptr;
	Prohandle*					pro_handle_ptr;
	va_list						alist;
	List**						string_list_pptr;
	void**						address_ptr;
	Objid*						objid_ptr;
	char*						string;
	Compcode					status;
	PrgT_List_Cell				* start_cell_ptr;

	/** Obtain the value of a single attribute of a registered process. 	**/
	/** A failure code is returned if the attribute does not exist.		**/
	FIN_MT (oms_pr_attr_get (pr_handle, attr_name, attr_type, attr_value_ptr))

	/* Extract the process record's address from the process handle. 	*/
	pr_rec_ptr = pr_handle;

	/* Serialize */
	prg_mt_spinlock_acquire (&pr_rec_ptr->spinlock);
	
	/* Determine if the process record already contains an attribute 	*/
	/* with given type and name. 										*/
	attr_name = prg_string_const (attr_name);
	start_cell_ptr = prg_list_head_cell_get (&pr_rec_ptr->attr_list);
	attr_ptr = oms_pr_attr_find (&start_cell_ptr, attr_name, attr_type);

	/* If not, this call will fail. 	*/
	if (attr_ptr == OPC_NIL)
		{
		status = OPC_COMPCODE_FAILURE;
		}
	else
		{
		/* The attribute was found; We will be able to extract its value. 	*/
		/* Move the argument pointer to the first unnamed argument. 		*/
		va_start (alist, attr_type);

		/* Issue a warning if actual attribute type doesn't match the expectation */
		if (attr_ptr->type != attr_type)
			{
			char	expected_str [512];
			char	req_str [512];

			sprintf (expected_str, "Expected attribute type (%s).",
				oms_pr_attr_type_stringify (attr_ptr->type));
			sprintf (req_str, "Requested attribute type (%s).",
				oms_pr_attr_type_stringify (attr_type));
				
			oms_pr_error ("Requested attribute type doesn't match attribute definition.",
				expected_str, req_str);
			}

		/* use its type to extract its value				*/
		/* and load it into the	specified result memory. 	*/
		switch (attr_ptr->type)
			{
			case OMSC_PR_OBJID:
				{
				/* The attribute is an Object ID. Load its value. */
				objid_ptr =  va_arg (alist, Objid*);
				*objid_ptr = attr_ptr->value.objid;
				break;
				}
	
			case OMSC_PR_STRING:
				{
				/* The attribute is a string. Load its value. 	*/
				string = va_arg (alist, char*);
	
				/* Allocate memory for the string and copy contents. 	*/
				strcpy (string, attr_ptr->value.string);
				break;
				}
	
			case OMSC_PR_NUMBER:
				{
				/* The attribute is a number (stored as a double even	*/
				/* if it is a whole number). Load its value. 			*/
				double * number_ptr = va_arg (alist, double*);
				*number_ptr = attr_ptr->value.number;
				break;
				}
	
			case OMSC_PR_INT32:
				{
				OpT_Int32 * i32_ptr = va_arg (alist, OpT_Int32*);
				*i32_ptr = attr_ptr->value.int32;
				break;
				}
	
			case OMSC_PR_INT64:
				{
				OpT_Int64 * i64_ptr = va_arg (alist, OpT_Int64*);
				*i64_ptr = attr_ptr->value.int64;
				break;
				}
	
			case OMSC_PR_STRINGLIST:
				{
				/* The attribute is a string list. Load its value. 		*/
				string_list_pptr = va_arg (alist, List**);
	
				/* If the string list stored in the attribute is NIL, copy the NIL pointer. 	*/
				if (attr_ptr->value.string_list_ptr == OPC_NIL)
					*string_list_pptr = OPC_NIL;
	
				/* Otherwise, create a list for the result, and copy contents. 	*/
				else 
					{
					OP_SIM_CONTEXT_DECLARE
					OP_SIM_CONTEXT_OBTAIN
					*string_list_pptr = op_prg_list_create ();
					op_prg_list_elems_copy (attr_ptr->value.string_list_ptr, *string_list_pptr);
					}
	
				break;
				}
	
			case OMSC_PR_PROHANDLE:
				{
				/* The attribute is an opnet process handle. Load its value.	*/
				pro_handle_ptr = va_arg (alist, Prohandle*);
				*pro_handle_ptr = attr_ptr->value.pro_handle;
				break;
				}
			
			case OMSC_PR_POINTER:
				{
				/* The attribute is a number. Load its value. */
				address_ptr = va_arg (alist, void**);
				*address_ptr = attr_ptr->value.address;
				break;
				}	
				
			case OMSC_PR_INVALID:
				break;				
			}
			
		/* Return a success code. 	*/
		status = OPC_COMPCODE_SUCCESS;
		}
	
	prg_mt_spinlock_release (&pr_rec_ptr->spinlock);
	
	FRET (status)
	}


/* ---- (SECTION_ICP) Internally Callable Procedures ---- */

static OmsT_Pr_Process_Record*
oms_pr_process_record_create (void)
	{
	static Pmohandle						pr_rec_pmo = OPC_NIL;
	OmsT_Pr_Process_Record*					pr_rec_ptr;	

	/** Allocate a new process record and initialize its contents.	**/
	FIN (oms_pr_process_record_create ());

	/* Setup memory pool of necessary */
	if (!pr_rec_pmo)
		{
		pr_rec_pmo = op_prg_pmo_define ("Oms Process Record", sizeof (OmsT_Pr_Process_Record), 100);
		}
		
	/* Allocate a process record. 	*/
	pr_rec_ptr = (OmsT_Pr_Process_Record*) op_prg_pmo_alloc (pr_rec_pmo);
	op_prg_list_init (&pr_rec_ptr->attr_list);
	pr_rec_ptr->spinlock = PRGC_MT_SPINLOCK_INIT;

	FRET (pr_rec_ptr)
	}


static OmsT_Pr_Attr*
oms_pr_process_attr_create (void)
	{
	static Pmohandle			pr_attr_pmo = OPC_NIL;
	OmsT_Pr_Attr*				attr_ptr;

	/** Allocate a new process attribute and initialize its contents.	**/
	FIN (oms_pr_process_attr_create ());

	/* Setup memory pool of necessary */
	if (!pr_attr_pmo)
		{
		pr_attr_pmo = op_prg_pmo_define ("Oms Process Attribute", sizeof (OmsT_Pr_Attr), 200);
		}
	
	/* Allocate a process attribute. */
	attr_ptr = (OmsT_Pr_Attr*) op_prg_pmo_alloc (pr_attr_pmo); 
	
	FRET (attr_ptr)
	}


static int
oms_pr_attr_compare (OmsT_Pr_Attr* attr0_ptr, OmsT_Pr_Attr* attr1_ptr)
	{
	int						match = OPC_FALSE, list_size0, i;
	char					*string0, *string1;


	/** Determine if two attributes have equal value. 	**/
	FIN (oms_pr_attr_compare (attr0_ptr, attr1_ptr))

	/* To match, the attributes must have same type. 	*/
	if (attr0_ptr->type == attr1_ptr->type)
		{
		/* Compare values based on the type. 	*/
		switch (attr0_ptr->type)
			{
			case OMSC_PR_OBJID:
				{
				if (attr0_ptr->value.objid == attr1_ptr->value.objid)
					match = OPC_TRUE;
				break;
				}
			case OMSC_PR_STRING:
				{
				if (strcmp (attr0_ptr->value.string, attr1_ptr->value.string) == 0)
					match = OPC_TRUE;
				break;
				}
			case OMSC_PR_NUMBER:
				{
				if (attr0_ptr->value.number == attr1_ptr->value.number)
					match = OPC_TRUE;
				break;
				}
			case OMSC_PR_INT32:
				{
				if (attr0_ptr->value.int32 == attr1_ptr->value.int32)
					match = OPC_TRUE;
				break;
				}
			case OMSC_PR_INT64:
				{
				if (attr0_ptr->value.int64 == attr1_ptr->value.int64)
					match = OPC_TRUE;
				break;
				}
			case OMSC_PR_STRINGLIST:
				{
				/* The lists must have identical size to match. 	*/
				list_size0 = op_prg_list_size (attr0_ptr->value.string_list_ptr);
				if (list_size0 == op_prg_list_size (attr1_ptr->value.string_list_ptr))
					{
					/* Loop through the strings in each list. */
					for (i = 0; i < list_size0; i++)
						{
						/* Obtain the strings from each list and compare. 	*/
						string0 = (char*) op_prg_list_access (attr0_ptr->value.string_list_ptr, i);
						string1 = (char*) op_prg_list_access (attr1_ptr->value.string_list_ptr, i);

						/* If the comparison fails, the stringlists are not considered equal. 	*/
						if (strcmp (string0, string1) != 0)
							break;
						else
							{
							/* If the comparison succeeds, and this is the last one, the 	*/
							/* string lists can be considered equal. 						*/
							if (i == list_size0)
								match = OPC_TRUE;
							}
						}
					}
				break;
				}

			case OMSC_PR_PROHANDLE:
				{
				/* Compare the process ID's of the two processes to determine equivalence. 	*/
				if (op_pro_id (attr0_ptr->value.pro_handle) == op_pro_id (attr1_ptr->value.pro_handle))
					match = OPC_TRUE;
				break;
				}
			
			case OMSC_PR_POINTER:
				{
				if (attr0_ptr->value.address == attr1_ptr->value.address)
					match = OPC_TRUE;
				break;
				}
				
			case OMSC_PR_INVALID:
				break;				
			}
		}

	/* Return the computed match status. 	*/
	FRET (match)
	}


static OmsT_Pr_Handle
oms_pr_process_handle_generate (OmsT_Pr_Process_Record* rec_ptr)
	{
	OmsT_Pr_Handle		pr_handle;

	/** Generate a process handle given the necessary component values. **/
	FIN_MT (oms_pr_process_handle_generate (rec_ptr))

	/* A process handle simply is a process record pointer, but this	*/
	/* procedure maintains the abstraction separating the two so that	*/
	/* the handle data strucutre could expand to include more items. 	*/
	pr_handle = rec_ptr;

	FRET (pr_handle)
	}


static OmsT_Pr_Attr*
oms_pr_attr_find (PrgT_List_Cell ** start_attr_list_cell_pptr,  
	const char* const_attr_name, OmsC_Attr_Type attr_type)
	{
	PrgT_List_Cell * cell_ptr;
	
	/** Find an attribute in an attribute list based on its name and type. 	 **/
	/** The function will search the list from index start_index to the tail **/
	/** Return its address. If no match is found return a NIL pointer. 		 **/
	/** Start_index will be updated to hit position plus 1 if there is a hit.**/ 
	FIN_MT (oms_pr_attr_find (attr_list_ptr, const_attr_name, attr_type));

	/* the list of attributes is usually relatively small which means binary */
	/* serach benefits are likely to be less than expenses of random list access */
	/* For this reason use linear (optimized) search */
	cell_ptr = *start_attr_list_cell_pptr;
	while (cell_ptr)
		{
		OmsT_Pr_Attr	*attr_ptr =
			(OmsT_Pr_Attr *) prg_list_cell_data_get (cell_ptr);
		
		ptrdiff_t			nd =
			attr_ptr->const_name - const_attr_name;

		if (nd)
			{
			if (nd > 0)
				break;			// list is sorted so there is no need to look any further
			}
		else
			{
			nd = attr_ptr->type - attr_type;
			if (nd)
				{
				if (nd > 0)
					break;		// list is sorted so there is no need to look any further
				}
			else
				{
				// got a match
				// start next search from the following attribute
				*start_attr_list_cell_pptr = prg_list_cell_next_get (cell_ptr);
				FRET (attr_ptr);
				}
			}
		
		cell_ptr = prg_list_cell_next_get (cell_ptr);
		}

	*start_attr_list_cell_pptr = cell_ptr;
	
	/* If program come to here, it means a miss								*/
	FRET (OPC_NIL)
	}


static void
oms_pr_process_record_add (OmsT_Pr_Process_Registry reg_ptr, OmsT_Pr_Process_Record* rec_ptr)
	{
	/** Insert a process record into a process registry.	 **/
	FIN (oms_pr_process_record_add (reg_ptr, rec_ptr))

	/* Add the process record to the registry's process list. 	*/
	op_prg_list_insert_sorted (reg_ptr, rec_ptr, oms_pr_reg_compare);

	FOUT
	}


OMSC_EXPORT void
oms_pr_print_registry (Objid node_objid)
	{
	List*					proc_list_ptr;
	int 					i, num_processes;
	OmsT_Pr_Process_Record*	ith_rec_ptr;
	int						j, num_attrs;
	OmsT_Pr_Attr*			jth_attr_ptr;
	char					value_str [32];
	const char*				type_str;

	FIN (oms_pr_print_registry ());

	/* If the specified node_id is invalid. Print the	*/
	/* entire process registry.							*/
	if (-1 == node_objid)
		{
		proc_list_ptr = OmsI_Pr_Process_Registry;
		}
	else
		{
		proc_list_ptr = oms_pr_process_hash_get (node_objid);
		}

	/* Find out the number of processes registered.		*/
	num_processes = op_prg_list_size (proc_list_ptr);

	printf ("Total number of processes registered = %d\n\n", num_processes);

	printf ("%16s %16s %s\n", "Attribute Name", "Attribute Type", "Attribute Value");
	
	for (i = 0; i < num_processes; i++)
		{
		/* Get the ith entry in the list.				*/
		ith_rec_ptr = (OmsT_Pr_Process_Record*) op_prg_list_access (proc_list_ptr, i);
		
		num_attrs = op_prg_list_size (&ith_rec_ptr->attr_list);

		for (j = 0; j < num_attrs; j++)
			{
			jth_attr_ptr = (OmsT_Pr_Attr*) op_prg_list_access (&ith_rec_ptr->attr_list, j);

			/* Convert the type and value to printable format	*/
			switch (jth_attr_ptr->type)
				{
				case OMSC_PR_OBJID:
					type_str = "Object ID";
					sprintf (value_str, "%d", jth_attr_ptr->value.objid);
					break;
				case OMSC_PR_STRING:
					type_str = "String";
					strcpy (value_str, jth_attr_ptr->value.string);
					break;
				case OMSC_PR_NUMBER:
					type_str = "Number";
					sprintf (value_str, "%f", jth_attr_ptr->value.number);
					break;
				case OMSC_PR_INT32:
					type_str = "Int32";
					sprintf (value_str, "%d", jth_attr_ptr->value.int32);
					break;
				case OMSC_PR_INT64:
					type_str = "Int64";
					sprintf (value_str, OPC_INT64_FMT, jth_attr_ptr->value.int64);
					break;
				case OMSC_PR_STRINGLIST:
					type_str = "String List";
					sprintf (value_str, "%p", jth_attr_ptr->value.string_list_ptr);
					break;
				case OMSC_PR_PROHANDLE:
					type_str = "Process handle";
					sprintf (value_str, "%d", op_pro_id (jth_attr_ptr->value.pro_handle));
					break;
				case OMSC_PR_POINTER:
					type_str = "Pointer";
					sprintf (value_str, "%p", jth_attr_ptr->value.address);
					break;
				default:
					type_str = "Invalid";
					*value_str = '\0';
					break;
				}
			/* Print the information.								*/
			printf ("%16s %16s %s\n", jth_attr_ptr->const_name, type_str, value_str);
			}
		}

	FOUT;
	}


static int
oms_pr_reg_compare (const void * p1, const void * p2)
	{
	Objid		node_objid_a, node_objid_b;
	OmsT_Pr_Process_Record* record_a = (OmsT_Pr_Process_Record*)p1;
	OmsT_Pr_Process_Record* record_b = (OmsT_Pr_Process_Record*)p2;

	/**	Compare function used in searching the list of process	**/
	/**	records. Receives two process resords, compares on the	**/
	/**	node object identifiers.  Returns:						**/
	/**		0  - if node identifiers are identical or failure,	**/
	/**		1  - if record_a < record_b,						**/
	/**		-1 - if record_a > record_b,						**/
	FIN (oms_pr_reg_compare (record_a, record_b))
	
	if ((oms_pr_attr_get (record_a, "node objid", OMSC_PR_OBJID, &node_objid_a) == OPC_COMPCODE_FAILURE) ||
		(oms_pr_attr_get (record_b, "node objid", OMSC_PR_OBJID, &node_objid_b) == OPC_COMPCODE_FAILURE))
		{
		FRET (0)
		}

	if (node_objid_a > node_objid_b)
		{
		FRET (-1)
		}

	else if (node_objid_a < node_objid_b)
		{
		FRET (1)
		}

	else
		{
		FRET (0)
		}

	}


static int
oms_pr_process_hash_create (void)
	{
	int 	total_num_nodes;
	int		num_fix_nodes, num_mob_nodes, num_sat_nodes;
	/* ASSUME: Objid's are integers */
	int		max_fixnod_objid, max_mobnod_objid, max_satnod_objid;
	int		array_size;

	/** Create an array with index to be the node Objid	**/
	/** Each entry in the array is a process record 	**/
	/** list. The size of the array is based on the 	**/
	/** number of nodes in the network.					**/
	FIN (oms_pr_process_hash_create ());

	/* Get the total number of nodes (of all types-- 	*/
	/* fixed, mobile, satellite) in the network. This 	*/
	/* will be later used check whether the array has 	*/
	/* been sized correctly.  							*/
	total_num_nodes = op_topo_object_count (OPC_OBJMTYPE_NODE);

	/* Get the number of nodes of each type, and the 	*/
	/* largest object ID for that type.					*/
	num_fix_nodes = op_topo_object_count (OPC_OBJTYPE_NDFIX);
	if (num_fix_nodes > 0)
		max_fixnod_objid = op_topo_object (OPC_OBJTYPE_NDFIX, num_fix_nodes - 1);
	else 
		max_fixnod_objid = 0;

	num_mob_nodes = op_topo_object_count (OPC_OBJTYPE_NDMOB);
	if (num_mob_nodes > 0)
		max_mobnod_objid = op_topo_object (OPC_OBJTYPE_NDMOB, num_mob_nodes - 1);
	else 
		max_mobnod_objid = 0;

	num_sat_nodes = op_topo_object_count (OPC_OBJTYPE_NDSAT);
	if (num_sat_nodes > 0)
		max_satnod_objid = op_topo_object (OPC_OBJTYPE_NDSAT, num_sat_nodes - 1);
	else 
		max_satnod_objid = 0;

	/* Get the largest node_objid 						*/
	array_size = max_fixnod_objid > max_mobnod_objid ?  max_fixnod_objid : max_mobnod_objid;
	array_size = array_size > max_satnod_objid ? array_size : max_satnod_objid;

	/* Ensure that the array is atleast as big as the	*/
	/* the total number of nodes (of any kind)			*/
	if (array_size < total_num_nodes)
		oms_pr_error ("Problems sizing array for the hash table", "", "");


	/* Create the hash table by allocate the memory		*/
	/* Each entry will be a list pointer				*/
	if ((Oms_Pr_Hash_Table = (List **) op_prg_mem_alloc ( (array_size + 1) * sizeof (List*))))
		{
		FRET (OPC_TRUE)
		}

	/* If can not allocate memory, return OPC_NIL*/
	FRET (OPC_FALSE)
	}


static int
oms_pr_process_hash_insert (Objid node_id, OmsT_Pr_Process_Record* pr_rec_ptr)
	{
	int 		i = 0;
	
	/** This function insert a new item to the array	**/
	/** If there already exists an entry in the array, 	**/
	/** insert the element to the head of the list. 	**/
	FIN (oms_pr_process_hash_insert (Objid node_id, OmsT_Pr_Process_Record* pr_rec_ptr));
	
	/* Get the postion of the list to insert the new element	*/
	i = (int) node_id;

	/* Insert it into the list and return OPC_TRUE			*/
	if (*(Oms_Pr_Hash_Table + i) == 0)
		*(Oms_Pr_Hash_Table + i) = op_prg_list_create ();
	
	op_prg_list_insert (*(Oms_Pr_Hash_Table + i), pr_rec_ptr, OPC_LISTPOS_HEAD);
	
	FRET (OPC_TRUE);
	}


static List*
oms_pr_process_hash_get (Objid node_id)
	{
	int 		i = 0;
	
	/** This function returns an item	**/
	/** (a List) from the hash table	**/
	FIN (oms_pr_process_hash_get (Objid node_id));
	
	/* Get the postion of the list 									*/
	i = (int) node_id;
	
	if (*(Oms_Pr_Hash_Table + i ) == 0)
		FRET (OPC_NIL);
	
	FRET (*(Oms_Pr_Hash_Table + i));
	}


static void
oms_pr_error (const char* msg0, const char* msg1, const char* msg2)
	{
	/** Print an error message and exit the simulation. **/
	FIN (aoms_pr_error (msg0, msg1, msg2));

	op_sim_end ("warn in oms_pr package:",
		msg0, msg1, msg2);

	FOUT;
	}
