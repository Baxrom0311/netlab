/* PROVENANCE: this file is the reference's own, taken VERBATIM and unmodified.
 *   source: OPNET Modeler 14.5 standard model library, utilities/oms/oms_ext_file_support.ex.c
 *   size:   13505 bytes, dated 2008-01-21
 *   taken:  2026-12-21
 * Everything below this header is the reference's; nothing in it is our work. Use of the
 * reference's source is permitted for this project (sim/CONTRACT.md), on the condition that
 * its provenance is marked, which is what this header is for.
 *
 * The reference's own external-file writer: named output files a model opens once, appends lines
 * to, and closes at the end of a run. Component 7 of the closure in sim/tools/opnet/README.md;
 * it depends on nothing else in that closure. Eight external procedures.
 */
/* oms_ext_file_support.ex.c				*/
/* OPNET Model Support package				*/
/* External Text File support sub-package	*/

/****************************************/
/*          Copyright (c)  2002-2008          */
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)       */
/*         7255 Woodmont Avenue         */
/*     Bethesda, MD 20814, U.S.A.       */
/*        All Rights Reserved.          */
/****************************************/

/** OPNET Model Support-External Text File sub-package Architectural Overview		**/
/**																					**/
/** CAPABILITY:																		**/
/**                                                                                 **/
/** 1. Allows creationof files to record simulation output.							**/
/** 2. Eliminates the need to determine which is the primary model directory (which	**/
/**    is typically the location where a new file is opened to record output).		**/
/** 3. Eliminates the need to determine what is the project-scenario name -- if you	**/
/**    supply OMSC_EXT_FILE_PROJ_SCEN_NAME as the direct argument to				**/
/**    Oms_Ext_File_Handle_Get (), it will automatically start the file name as		**/
/**    <project-scenario>.  The second argument can be used for describing the		**/
/**    functionality in the filename itself -- e.g., if you supply the second		**/
/**    argument as "ip_address", and the third argument as OMSC_EXT_FILE_TYPE_GDF,	**/
/**    the file name created for you in the primary mod_dirs will be:				**/
/**                <project-scenario>-ip_addresses.gdf								**/
/**																					**/

#define OMSC_EXPORT DLLEXPORT

/***** Includes *****/

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <opnet.h>
#include <oms_tan.h>
#include <oms_ext_file_support.h>
#include <prg_string_hash_funcs.h>

/***** Internally callable procedure declration */
static OmsT_Ext_File_Desc*		oms_ext_file_desc_create (void);

#define FILE_HANDLE_CHECK(hndl)		if ((hndl == OPC_NIL) || (hndl->file_ptr == OPC_NIL)) FOUT;


/***** Externally Callable Procedures  *****/

OMSC_EXPORT OmsT_Ext_File_Handle
Oms_Ext_File_Handle_Get (const char* base_name_str1, 
	const char* base_name_str2, const char* file_extn_str)
	{
	static char						model_name [512] = "UNSET";
	static char						ntwk_name [512] = "UNSET";
	char							dir_name [1024] = "UNSET";
	int								dir_name_len;
	char							file_name [1024] = "UNSET";
	Boolean							dir_name_obtained = OPC_FALSE;
	Boolean							file_name_obtained = OPC_FALSE;
	char							requested_file_name [1024];
	char*							last_slash = OPC_NIL;
	OmsT_Ext_File_Desc*				ext_file_desc_ptr;
	void*							dummy_argument;
	static PrgT_String_Hash_Table*	oms_ext_file_hash_table_ptr = OPC_NIL;
	
	/** Registers and/or returns a file pointer that	**/
	/** can be later used to write into a file.			**/
	FIN (Oms_Ext_File_Handle_Get (base_name_str1, base_name_str2, file_extn_str));

	/* Initialize the hash table for storing the file pointers.	*/
	if (oms_ext_file_hash_table_ptr == OPC_NIL)
		{
		/* Create a hash table to contain file pointers.	*/
		oms_ext_file_hash_table_ptr = prg_string_hash_table_create (16, 1024);
		}
	
	/* Obtain the model name for which the current simulation	*/
	/* is being run.											*/
	if (strcmp (model_name, "UNSET") == 0)
		{
       	op_sim_info_get (OPC_STRING, OPC_SIM_INFO_OUTPUT_FILE_NAME, model_name);
		}

	if (strcmp (ntwk_name, "UNSET") == 0)
		{
		op_ima_sim_attr_get (OPC_IMA_STRING, "net_name", ntwk_name);
		}

	/* Check for a special assignment for the filename.	*/
	if (strcmp (base_name_str1, OMSC_EXT_FILE_PROJ_SCEN_NAME) == 0)
		{
		/* Using this default project-scenario name, create the	*/
		/* filename for which a file pointer is required.		*/ 
		sprintf (requested_file_name, "%s-%s.%s", model_name, base_name_str2, file_extn_str);
		}
	else
		{
		/* Use the supplied arguments to create the requested filename.	*/
		sprintf (requested_file_name, "%s-%s.%s", base_name_str1, base_name_str2, file_extn_str);
		}
	
	/***************************************************************************/
	/**** This file will be created in the following order (preference) :  	****/
	/**** 1) If the file already exists, find the directory where the file 	****/
	/****    exists and over-write the file in that directory			   	****/
	/**** 2) If the file does not exist, then find the directory where the 	****/
	/****    network model exists. Create the file in that directory		****/
	/**** 3) If the network model cannot be found, create the file in the   ****/
	/****    primary model directory.										****/
	/***************************************************************************/
	
	/* Check if this file exists in the list of model directories	*/
	if (!strcmp (file_extn_str, OMSC_EXT_FILE_GDF))
		{
		/* Get the entire path where this file exists	*/
		/* including the file name appended				*/
		file_name_obtained = prg_tfile_path_get (requested_file_name, PrgC_Tfile_Type_Gdf, file_name, 1024);

		}
		
	if (file_name_obtained == OPC_FALSE)
		{
		/* Either this is not a GDF file or	the file	*/
		/* does not exist in the model directories. Get	*/
		/* the directory where the network model exists	*/
		dir_name_obtained = prg_tfile_path_get (ntwk_name, PrgC_Tfile_Type_Network, file_name, 1024);
		
		if (dir_name_obtained == OPC_TRUE)
			{
			last_slash = strrchr (file_name, PRGC_PATH_SEPARATOR_CHAR);
		
			if (last_slash != OPC_NIL)
				{
				/* Append the file name to the directory name	*/
				last_slash [1] = '\0';
				strcat (file_name, requested_file_name);
				}
			}
		else
			{
			/* The network model cannot be found in the model	*/
			/* directories. Create the file in the primary 		*/
			/* model directory									*/
			dir_name_obtained = oms_tan_primary_model_dir_name_get (dir_name);

			/* Get the length of the directory string so that	*/
			/* we can concatanate a separator character.		*/
			dir_name_len = strlen (dir_name);

			/* Concatanate a separator character.				*/
			dir_name [dir_name_len] = PRGC_PATH_SEPARATOR_CHAR;
			dir_name [dir_name_len + 1] = '\0';
			
			/* Get the full path name of the file by 			*/
			/* concatanating the file name to the directory name*/
			sprintf (file_name, "%s%s", dir_name, requested_file_name);
			}
		}

	/* Check if a file with the same name exists for this simulation.	*/
	if ((ext_file_desc_ptr = (OmsT_Ext_File_Desc *)
		prg_string_hash_table_item_get (oms_ext_file_hash_table_ptr, requested_file_name)) == OPC_NIL)
		{
		/* Create a new file descriptor.	*/
		ext_file_desc_ptr = oms_ext_file_desc_create ();

		/* Allocate memory to store file names.	*/
		ext_file_desc_ptr->file_name = prg_string_copy (file_name);

		/* Create a new file pointer.	*/
		ext_file_desc_ptr->file_ptr = fopen (ext_file_desc_ptr->file_name, "w");

		if (ext_file_desc_ptr->file_ptr == OPC_NIL)
			{
			char msg_str [1024];
			sprintf (msg_str, "Unable to open file for writing.\n\"%s\"",
				ext_file_desc_ptr->file_name);
			op_sim_error (OPC_SIM_ERROR_WARNING, msg_str,
				"Please ensure that the file is not currently in use\n");

			/* Return the file handle. We want simulation to go on.	*/
			FRET (ext_file_desc_ptr);
			}

		/* Insert this element in the hash table used to track open files.	*/
		prg_string_hash_table_item_insert (oms_ext_file_hash_table_ptr,
			requested_file_name, ext_file_desc_ptr, &dummy_argument);

		/* Close the file -- it will opened by each node for "append"ing    */
		/* more information on a node by node basis.                        */
		fclose (ext_file_desc_ptr->file_ptr);
		}

	FRET (ext_file_desc_ptr);
	}


OMSC_EXPORT void
Oms_Ext_File_Open (OmsT_Ext_File_Handle file_handle)
	{
	FIN (Oms_Ext_File_Open (file_handle));

	FILE_HANDLE_CHECK (file_handle);
	
	file_handle->file_ptr = fopen (file_handle->file_name, "a");

	FOUT;
	}


OMSC_EXPORT void
Oms_Ext_File_Write (OmsT_Ext_File_Handle file_handle, const char* line_item_str)
	{
	FIN (Oms_Ext_File_Write (file_handle, line_item_str));

	FILE_HANDLE_CHECK (file_handle);
	
	fprintf (file_handle->file_ptr, line_item_str);

	FOUT;
	}


OMSC_EXPORT void
Oms_Ext_File_Close (OmsT_Ext_File_Handle file_handle)
    {
    FIN (Oms_Ext_File_Close (file_handle));

	FILE_HANDLE_CHECK (file_handle);

    fclose (file_handle->file_ptr);

    FOUT;
    }


OMSC_EXPORT void
Oms_Ext_File_Info_Append (OmsT_Ext_File_Handle file_handle, const char* line_item_str)
	{
	/** Checks if the file pointer is valid; if yes, then appends	**/
	/** supplied string in the file, otherwise, does nothing.		**/
	FIN (Oms_Ext_File_Info_Append (file_handle, line_item_str));

	FILE_HANDLE_CHECK (file_handle);

	/* Open the file to append information.	*/
	file_handle->file_ptr = fopen (file_handle->file_name, "a");

	/* Write into the file.	*/
	fprintf (file_handle->file_ptr, line_item_str);

	/* Close this file.	*/
	fclose (file_handle->file_ptr);
	
	FOUT;
	}

OMSC_EXPORT void
Oms_Ext_File_Info_Prepend (OmsT_Ext_File_Handle file_handle, const char* line_item_str)
	{
	FILE * temp_fptr;
	char buffer, temp_filename[1024];
	int char_count;

	/** Prepend supplied string to beginning of supplied file 	**/
	/**		1. Write supplied string to original file			**/
	/** 	2. Copy contents of original file to temp-file		**/
	/**		3. Append temp-file contents back to original file.	**/
	FIN (Oms_Ext_File_Info_Prepend (file_handle, line_item_str));

	FILE_HANDLE_CHECK (file_handle);

	/* Open the file to read information.	*/
	file_handle->file_ptr = fopen (file_handle->file_name, "r");
	strcpy (temp_filename, file_handle->file_name);

	/* Get the number of characters in the filename */
	char_count = strlen (file_handle->file_name);

	/* Set the last character of the new temp file */
	/* as the $ sign and all other characters remain the same */
	temp_filename [char_count-1] ='$';

	/* Open a  new temp file */
	temp_fptr = fopen (temp_filename, "w");

	/* Read from the original file and keep appending */
	/* to the temp file 				           	  */
	while(!feof (file_handle->file_ptr))
		{
		fscanf(file_handle->file_ptr,"%c",&buffer);
		fprintf(temp_fptr,"%c",buffer);
		}

	/* Close both file handles */
	fclose(file_handle->file_ptr);
	fclose(temp_fptr);

	/* Transfer temp-file contents to original file */
	file_handle->file_ptr = fopen (file_handle->file_name, "w");
	temp_fptr = fopen (temp_filename,"r");

	/* Write all the prepend data to original file */
	fprintf (file_handle->file_ptr, line_item_str);

	/* Write remaining data from temp file into original file */
	while (!feof(temp_fptr))
		{
		fscanf(temp_fptr,"%c",&buffer);
		fprintf(file_handle->file_ptr,"%c",buffer);
		}
	
	fclose(file_handle->file_ptr);
	fclose(temp_fptr);

	/* Delete the temporary file */
	remove(temp_filename);
	
	FOUT;
	}



OMSC_EXPORT char*
Oms_Ext_File_Name_Get (OmsT_Ext_File_Handle file_handle)
	{
	/** Returns the file name of the file	**/
	FIN (Oms_Ext_File_Name_Get (file_handle));
	
	if (file_handle->file_ptr != OPC_NIL)
		{
		FRET (file_handle->file_name);
		}
	
	FRET (OPC_NIL);
	}


OMSC_EXPORT void
Oms_Ext_File_Clear (const char* base_name_str1, 
	const char* base_name_str2, const char* file_extn_str)
	{
	static char					model_name [512] = "UNSET";
	Compcode					dir_name_obtained = OPC_COMPCODE_FAILURE;
	char						requested_file_name [1024];
	char						file_name [1280];
	FILE*						file_ptr;
	char						dummy_str [2] = "\n";
	
	/** This function clears the given	**/
	/** input file name removing all	**/
	/** the contents of the file		**/
	FIN (Oms_Ext_File_Clear (<args>));
	
	/* Check for a special assignment for the filename.	*/
	if (strcmp (base_name_str1, OMSC_EXT_FILE_PROJ_SCEN_NAME) == 0)
		{
		/* Obtain the model name for which the current simulation	*/
		/* is being run.											*/
		if (strcmp (model_name, "UNSET") == 0)
			{
        	op_sim_info_get (OPC_STRING, OPC_SIM_INFO_OUTPUT_FILE_NAME, model_name);
			}

		/* Using this default project-scenario name, create the	*/
		/* filename for which a file pointer is required.		*/ 
		sprintf (requested_file_name, "%s-%s", model_name, base_name_str2);
		}
	else
		{
		/* Use the supplied arguments to create the requested filename.	*/
		sprintf (requested_file_name, "%s-%s", base_name_str1, base_name_str2);
		}
	
	if (!strcmp (file_extn_str, OMSC_EXT_FILE_GDF))
		{
		/* Get the entire path where this file exists	*/
		dir_name_obtained = (Compcode) prg_tfile_path_get (requested_file_name, PrgC_Tfile_Type_Gdf, file_name, 512);
		
		if (dir_name_obtained == OPC_COMPCODE_FAILURE)
			{
			/* The file could not be found in the	*/
			/* model directories 					*/
			FOUT;
			}
		}
	else
		{
		/* The file extension is not a GDF	*/
		/* Do not process					*/
		FOUT;
		}
		
	/* Get a handle to the file	*/
	file_ptr = fopen (file_name, "w");
		
	/* Clear the file with the dummy variable	*/
	if (file_ptr != OPC_NIL)
		{
		fprintf (file_ptr, dummy_str);
		fclose (file_ptr);
		}
	
	FOUT;
	}
	

/***** Internally called functions.	*****/

static OmsT_Ext_File_Desc*
oms_ext_file_desc_create (void)
	{
    static  Pmohandle		ext_file_poolmem_handle = OPC_NIL;
	OmsT_Ext_File_Desc*		ext_file_handle_ptr;

	FIN (oms_ext_file_desc_create ());

	if (ext_file_poolmem_handle == OPC_NIL)
		{
		ext_file_poolmem_handle = op_prg_pmo_define ("OMS File Descriptors", sizeof (OmsT_Ext_File_Desc), 16);
		}

	ext_file_handle_ptr = (OmsT_Ext_File_Desc *) op_prg_pmo_alloc (ext_file_poolmem_handle);
	ext_file_handle_ptr->file_ptr = OPC_NIL;

	FRET (ext_file_handle_ptr);
	}
