/* PROVENANCE: this file is the reference's own, taken VERBATIM and unmodified.
 *   source: OPNET Modeler 14.5 standard model library, utilities/oms/oms_data_def.ex.c
 *   size:   18039 bytes, dated 2008-01-21
 *   taken:  2026-12-21
 * Everything below this header is the reference's; nothing in it is our work. Use of the
 * reference's source is permitted for this project (sim/CONTRACT.md), on the condition that
 * its provenance is marked, which is what this header is for.
 *
 * It supplies oms_data_def_entry_access, which tpal_v3's link closure needs and which nothing in
// this product provided. Two external procedures.
 */
/* oms_data_def.c:                      */
/* Opnet Model Support package          */
/* Data Def sub-package                 */

/****************************************/
/*  	Copyright (c) 1987-2008       */
/*     by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/

/** ------------- Data Def Sub-Package Overview ----------------- **/
/** Opnet Model Support package Data Def(inition) sub-package, in **/
/** other words oms_data_def, is the sub-package that is          **/
/** repsonsible for the management of the network-wide attribute  **/
/** database.                                                     **/
/**                                                               **/
/** Network-wide database can be considered as a public library   **/
/** of the commonly used attributes by the objects in the         **/
/** network. As a result of having one general source of          **/
/** information, the data is not duplicated at each object who    **/
/** needs it; but simply a pointer to the actual data is stored.  **/
/** Consequently significant memory usage savings are achieved.   **/
/** Since the parsing of data is also not repeated, the           **/
/** initialization of the models take less time, which also       **/
/** provides better time efficiency.                              **/
/**                                                               **/
/** The database is accessed for two purposes: to store data and  **/
/** to retrieve data. First the  information should be stored so  **/
/** that later on the database can answer the requests regarding  **/
/** this data. The special node models that contain the details   **/
/** of the commonly used attributes are responsible to collect    **/
/** the information and store them in the database in the         **/
/** beginning of the simulation. The memory is allocated and kept **/
/** by these special node models and only pointers to these       **/
/** memory chunks are stored in the database. Later on any        **/
/** network object that needs this information, sends its request **/
/** to the database. In return it gets a data structure pointer   **/
/** referencing the requested data. The object requesting the     **/
/** data is reponsible to know the data structure of the data is  **/
/** asking for so that it can access to the real data from the    **/
/** pointer it receives. If the requested data is not found, then **/
/** the database returns NIL.                                     **/
/**                                                               **/
/** The oms_data_def_entry_insert() function of the package is    **/
/** used to store data into the database, i.e. to register        **/
/** information about commonly used compound attributes. It has   **/
/** three arguments: category name, entry name and a generic      **/
/** pointer to the actual data structure that contains the data.  **/
/** Category and entry names are used to identify database        **/
/** entries. These two level classification also provides faster  **/
/** seacrh mechanism within the database. Category names are      **/
/** unique names, and also the entry names are unique within a    **/
/** category. Briefly each entry in the database can be uniquely  **/
/** identified with a category and entry name.                    **/
/**                                                               **/
/** The other external function of the package,                   **/
/** oms_data_def_entry_access() is used to retrieve information   **/
/** from the database. It requires two arguments, category name   **/
/** and entry name, to uniquely identify the requested entry, and **/
/** it returns the data structure pointer stored under this       **/
/** entry. NIL is returned if the category, or the entry under    **/
/** the provided category does not exit.                          **/
/**                                                               **/
/** All transactions with the database can be viewed in OPNET     **/
/** Debugger with activating the label trace oms_data_def.        **/
/**                                                               **/
/** As an example, Compression Info attribute used in IP routers  **/
/** is implmented by using this package and attribute database.   **/
/** Under the "IP Compression Info" attribute of the IP Special   **/
/** Object, details of various compression applications are       **/
/** defined with unique names. The process model of this object   **/
/** parses this attribute, creates the data structure based on    **/
/** the definitions in oms_data_def_ds_defs.h file, then fills    **/
/** them with the parsed information, and finally stores the      **/
/** pointers into the attribute database with the corresponding   **/
/** application names. The name of the attribute is used as       **/
/** category name, and the application name as the entry name. In **/
/** the rest of network model, each IP router has a compression   **/
/** application name for each interface, specified in the IP      **/
/** Interface Table. Based on this name, the IP module retrieves  **/
/** the necessary compression information from the database and   **/
/** uses it in its computations.                                  **/
/**                                                               **/
/** To use this package for other attributes this procedure can   **/
/** be followed:                                                  **/
/** 1) Define a special object for the protocol to which the      **/
/**    attribute belongs. If the object already exists then add   **/
/**    the attribute as the process model attribute.              **/
/** 2) For each possible value (combination of sub-attribute      **/
/**    values) enter a row in the attribute table. Each row       **/
/**    should have a unique name.                                 **/
/** 3) Declare the data structure that will internally store the  **/
/**    attribute information in the  oms_data_def_ds_defs.h file. **/
/** 4) Modify the special objects process model's logic in order  **/
/**    to parse this new attribute, fill the data structures and  **/
/**    store the information as pointers to these data structures **/
/**    into attribute database. This code should be executed with **/
/**    the begin-sim interrupt. The name of the attribute can be  **/
/**    used as the category name. The name field of each row      **/
/**    should be used as the entry name.                          **/
/** 5) Any other object in the model now can access this          **/
/**    information from the database. The information should be   **/
/**    accessed after begin-sim inetrrupt and the corresponding   **/
/**    data structure should be known (as declared in             **/
/**    oms_data_def_ds_defs.h file). The process model should     **/
/**    declare the package as external code and include the       **/
/**    header file oms_data_def.h.                                **/

/* Symbol for export */
#define OMSC_EXPORT     DLLEXPORT

/* ---- (SECTION_INC) Include Directives ---- */
#include "opnet.h"
#include <string.h>
#include "oms_data_def.h"

/* ---- (SECTION_LDT) Local Datatypes ---- */

/* Data structure for an attribute database entry. Entries    */
/* compose the categories and categories compose the databse. */
typedef struct OmsT_Data_Def_Entry OmsT_Data_Def_Entry;

struct OmsT_Data_Def_Entry
    {
	OmsT_Data_Def_Entry	* next_entry_ptr;	/* for chaining entries */
	
    char*     			name;     /* Name of the entry. Unique within the category.*/
    void*     			data_ptr; /* Data stored under the entry. A generic        */
								  /* pointer poiting to the real data of any type. */
    };


/* Data structure for an attribute database category.         */
/* Categories together compose the attribute database.        */
typedef struct
    {
	OmsT_Data_Def_Entry	* top_entry_ptr;	/* chain of data entries */

	PrgT_Mt_Spinlock	spinlock;
	
    } OmsT_Data_Def_Category;    


/* Enumarated type used to specify the return value of the    */
/* operation of inserting an entry into the database.         */
typedef enum
    {
    OmsC_Data_Def_New_Entry,
    OmsC_Data_Def_Entry_Exists
    } OmsT_Data_Def_Insert_Status;

/* Globals */
static PrgT_Mt_Spinlock			OmsI_Data_Spinlock = PRGC_MT_SPINLOCK_INIT;
static PrgT_String_Hash_Table * OmsI_Data_Category_Hash_Ptr = OPC_NIL;

/* ---- (SECTION_LP) Local Prototypes ---- */
static OmsT_Data_Def_Category*
oms_data_def_category_access (const char* category_name, int create);

static OmsT_Data_Def_Insert_Status
oms_data_def_db_entry_insert (OmsT_Data_Def_Category* category_ptr, 
	const char* entry_name, void* entry_ds_ptr);

/* ---- (SECTION_ECP) Externally Callable Procedures ---- */

OMSC_EXPORT void
oms_data_def_entry_insert (const char* category_name, const char* entry_name, void* entry_ds_ptr)
	{
    OmsT_Data_Def_Category*      category_ptr;
    OmsT_Data_Def_Insert_Status  insert_status;

    /** This function creates a database entry with the given   **/
    /** name under the given category. The pointer is stored as **/
    /** the data under the entry name. If the entry exists then **/
    /** the data is overwritten. If the category does not exist **/
    /** then it is created, so that the caller code does not    **/
    /** need to worry about also creating the category.         **/
    FIN (oms_data_def_entry_insert (category_name, entry_name, entry_ds_ptr));

    /* Get a handle to the requested category.                   */
    category_ptr = oms_data_def_category_access (category_name, OPC_TRUE);

    /* Now we have access to category, or we just created it.    */
    /* We are ready to insert the entry into the database.       */
    insert_status = oms_data_def_db_entry_insert (category_ptr, entry_name, entry_ds_ptr);

    /* If odb label trace is active then display the result of   */
    /* insertion operation.                                      */
    if (op_prg_odb_ltrace_active ("oms_data_def"))
		{
		char                         odb_message [256];
		
	  	if (insert_status == OmsC_Data_Def_New_Entry)
	   		{
	   		/* Entry not found. New entry is created.            */
	      	sprintf (odb_message, "\"%s\" under the category \"%s\".", entry_name, category_name);
	   		op_prg_odb_print_minor ("Creating new entry in the database with the name ", 
              	odb_message, "\n", OPC_NIL);
	   		}
		else if (insert_status == OmsC_Data_Def_Entry_Exists)
	   		{
	   		/* Entry is already in database. Data is overwritten.*/
	   		sprintf (odb_message, "Updating the database entry \"%s\" under the category \"%s\".", 
              	entry_name, category_name);
	   		op_prg_odb_print_minor (odb_message, "\n", OPC_NIL);
	   		}
		}

   	FOUT;  
	}

        
OMSC_EXPORT void*
oms_data_def_entry_access (const char* category_name, const char* entry_name)
	{
    OmsT_Data_Def_Category*      category_ptr;
	OmsT_Data_Def_Entry*		 entry_ptr;
    char                         odb_message [256];

    /** This function is used to retrieve data from the         **/
    /** attribute database. It returns the data stored under    **/
    /** given category name and entry name, which is a data     **/
    /** structure pointer. If the category, or the entry under  **/
    /** the specified category does not exist then the function **/
    /** returns OPC_NIL.                                        **/
    FIN(oms_data_def_entry_access (category_name, entry_name));

    /* Load the string that is used in odb messages. This part   */
    /* is common to all odb messages generated in this function. */
	if (op_prg_odb_ltrace_active ("oms_data_def"))
		{
		sprintf (odb_message, 
			"Requested entry with name \"%s\" under category \"%s\".", 
			entry_name, category_name);
		}
	
    /* Get a handle to the category to which the requested       */
    /* entry belongs.                                            */ 
    category_ptr = oms_data_def_category_access (category_name, OPC_FALSE);

    /* If category is not found, return NIL and generate and odb */
    /* message, if the label trace is active.                    */
    if (category_ptr == OPC_NIL)
  		{
	  	if (op_prg_odb_ltrace_active ("oms_data_def"))
	    	op_prg_odb_print_minor (odb_message, 
				"Category not found, returning NIL.", "\n", OPC_NIL);
	  	FRET (OPC_NIL);
        }

    /* We successfully obtained a handle to the category that    */
    /* should contain the requested entry. Using this handle     */
    /* retrieve the entry from its category.                     */
	for (entry_ptr = category_ptr->top_entry_ptr; entry_ptr; entry_ptr = entry_ptr->next_entry_ptr)
		{
		if (!strcmp (entry_ptr->name, entry_name))
			{
			/* The requested entry is found under the given category.    */
			/* Return the data stored under the entry and also generate  */
			/* an odb message if label trace is active.                  */
			if (op_prg_odb_ltrace_active ("oms_data_def"))
				op_prg_odb_print_minor (odb_message, 
					"Entry found. Returning reference." "\n", OPC_NIL);

			FRET (entry_ptr->data_ptr);
			}
		}

    /* If entry is not found, return NIL and generate and odb    */
    /* message, if the label trace is active.                    */
	if (op_prg_odb_ltrace_active ("oms_data_def"))
		op_prg_odb_print_minor (odb_message,
			"Entry not found, returning NIL.", "\n", OPC_NIL);
	
	FRET (OPC_NIL);
    }


/* ---- (SECTION_ICP) Internally Callable Procedures ---- */


static OmsT_Data_Def_Category*
oms_data_def_category_access (const char* category_name, int create)
    {
    OmsT_Data_Def_Category*      category_ptr = OPC_NIL;

    /** This function returns a handle to the database category **/
    /** with the given name. If the category does not exists    **/
    /** then OPC_NIL is returned.                               **/
    FIN(oms_data_def_category_access (category_name));

	/* Create database if necessary */
	if (!OmsI_Data_Category_Hash_Ptr)
		{
		prg_mt_spinlock_acquire (&OmsI_Data_Spinlock);

		/* Create database if it still doesn't exists */
		if (!OmsI_Data_Category_Hash_Ptr)
			{
			OmsI_Data_Category_Hash_Ptr = prg_string_hash_table_create (19, 100);
			if (op_prg_odb_ltrace_active ("oms_data_def"))
				op_prg_odb_print_minor ("Creating attribute database.", "\n", OPC_NIL);
			}
		
		prg_mt_spinlock_release (&OmsI_Data_Spinlock);
		}

	category_ptr = (OmsT_Data_Def_Category*) prg_string_hash_table_item_get (OmsI_Data_Category_Hash_Ptr, category_name);
	if (!category_ptr && create)
		{
		prg_mt_spinlock_acquire (&OmsI_Data_Spinlock);

		/* Try again */
		category_ptr = (OmsT_Data_Def_Category*) prg_string_hash_table_item_get (OmsI_Data_Category_Hash_Ptr, category_name);

		if (!category_ptr)
			{
			/* Create new category */
			category_ptr = (OmsT_Data_Def_Category*) op_prg_mem_alloc (sizeof (*category_ptr));
			category_ptr->top_entry_ptr = OPC_NIL;
			category_ptr->spinlock = PRGC_MT_SPINLOCK_INIT;

			prg_string_hash_table_item_insert (OmsI_Data_Category_Hash_Ptr, category_name,
				category_ptr, OPC_NIL);

			/* Report the creation of category if ltrace is active.  */
			if (op_prg_odb_ltrace_active ("oms_data_def"))
				{
				char	odb_message [256];
				sprintf (odb_message, "Creating new category with the name \"%s\".", category_name);
				op_prg_odb_print_minor (odb_message, "\n", OPC_NIL);
				}
			}
		
		prg_mt_spinlock_release (&OmsI_Data_Spinlock);
		}

	FRET (category_ptr);
   }

static OmsT_Data_Def_Insert_Status
oms_data_def_db_entry_insert (OmsT_Data_Def_Category* category_ptr, 
	const char* entry_name, void* entry_ds_ptr)
    {
    OmsT_Data_Def_Entry* entry_ptr;

    /** This function creates an entry under the given category **/
    /** with the given name. The data is stored under this      **/
    /** entry. If an entry with this name already exists under  **/
    /** this category then the data is overwritten. In this     **/
    /** case the function returns 'OmsC_Data_Def_Entry_Exists'. **/
    /** Otherwise it returns 'OmsC_Data_Def_New_Entry'.         **/
    FIN(oms_data_def_db_entry_insert (category_ptr, entry_name, entry_ds_ptr));

	/* Serialize */
	prg_mt_spinlock_acquire (&category_ptr->spinlock);
	
    /* Loop over the entry list and check whether there exists   */
    /* an entry with the given entry name or not.                */ 
	for (entry_ptr = category_ptr->top_entry_ptr; entry_ptr; entry_ptr = entry_ptr->next_entry_ptr)
		{
 	  	/* Compare the given entry name with the name of the     */
	  	/* current entry. If they are same then the entry        */
	  	/* already exists in the database.                       */
	  	if (strcmp (entry_ptr->name, entry_name) == 0)
	    	{
	      	/* There is already an entry with the given name     */
	      	/* under the given category. Just overwrite the data */
	      	/* stored under this entry.                          */
	      	entry_ptr->data_ptr = entry_ds_ptr;
			prg_mt_spinlock_release (&category_ptr->spinlock);
	      	FRET (OmsC_Data_Def_Entry_Exists);
	     	}
	  	}

    /* An entry with the given name is not found under this      */
    /* category. Create a new entry. An entry consists of a name */
    /* a data part where the data is a pointer to a data         */
    /* structure.                                                */
    entry_ptr = (OmsT_Data_Def_Entry *) op_prg_mem_alloc (sizeof (OmsT_Data_Def_Entry));
	entry_ptr->name = prg_string_copy (entry_name);
	entry_ptr->data_ptr = entry_ds_ptr;
	
    /* Plug new entry into given category. */
	entry_ptr->next_entry_ptr = category_ptr->top_entry_ptr;
	category_ptr->top_entry_ptr = entry_ptr;

	prg_mt_spinlock_release (&category_ptr->spinlock);

    FRET (OmsC_Data_Def_New_Entry);
    }
