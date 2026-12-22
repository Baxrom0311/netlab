/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/utilities/oms/oms_log_support.ex.c (9705 bytes, 327 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/**	oms_stat_support.ex.c				**/
/**	OPNET model support sub-package     **/
/**	for simulation log handling.		**/

/****************************************/
/*      Copyright (c) 1987-2008       */
/*     by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)       */
/*    7255 Woodmont Av., Suite 250      */
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.           */
/****************************************/

#define OMSC_EXPORT DLLEXPORT

/****** Include directives ******/
#include <opnet.h>
#include <string.h>
#include <oms_log_support.h>


#if defined (HOST_PC_INTEL_WIN32)
#define vsnprintf  _vsnprintf
#endif


/****** Macros ******/

#define	OmsC_Log_Mem_Limit	       2.0e6 

/****** Structure Definitions ********/
typedef struct OmsT_Log
	{
	Boolean    handle_is_valid;
	int        num_entries;
    int        max_num_entries;
	char *     header;
	char *     tail;
	double     memory_consumed;
	List       log_list;
	Log_Handle loghandle;
	short int  max_entries_reached;
	}OmsT_Log;

/****** Static Function Declarations *******/

EXTERN_C_BEGIN
static void oms_log_dump (void* state_ptr, int PRG_ARG_UNUSED (code));
EXTERN_C_END

/****** Externally Callable Functions ******/

OMSC_EXPORT  OmsT_Log_Handle
oms_log_handle_create (Log_Category category, const char* class_name, const char* subclass, 
	int incident_limit, double log_dump_time, const char* header, const char* tail)
	{
    OmsT_Log *    oms_loghandle;
	
	/**	This function creates an oms_loghandle that 	**/
	/**	can be used for aggregating multiple instances	**/
	/** of the same log message into a single log. The	**/
	/** aggregate log message is dumped to the sim log  **/
	/** at log_dump_time.                               **/

	FIN (oms_log_handle_create (<args>));

	/* Allocate memory for the new oms_loghhandle. */
	oms_loghandle = (OmsT_Log *) op_prg_mem_alloc (sizeof (OmsT_Log));
	
	/* Configure the new oms_loghandle. */
    oms_loghandle->handle_is_valid = OPC_TRUE;
	
	/* Initialize counters. */
	oms_loghandle->num_entries = 0;
	oms_loghandle->memory_consumed = 0.0;

	/* Initialize flags. */
	oms_loghandle->max_entries_reached = 0;
	
	/* Set the muximum number of entries limit. */
	oms_loghandle->max_num_entries = incident_limit;
	
	/* Allocate memory and store the header. */
	oms_loghandle->header = prg_string_copy (header);
		
	/* Allocate memory and store the tail. */
	oms_loghandle->tail = prg_string_copy (tail); 
	
	/* Update the consumed memory counter. */
	oms_loghandle->memory_consumed += (double) strlen (header) + strlen (tail) + 2;
	
	/* Initialize the list that will store the logs. */
	op_prg_list_init (&oms_loghandle->log_list);
	
	/* Create a new kernel loghandle. */
	oms_loghandle->loghandle = op_prg_log_handle_create (category, class_name, subclass, 100); 
	
	/* Schedule an interrupt at log_dump_time. */
	op_intrpt_schedule_call (log_dump_time, 0, 
		oms_log_dump, (void *) oms_loghandle);
	
	FRET (oms_loghandle);
	}

static void 
oms_log_message_add (OmsT_Log_Handle oms_loghandle, const char* msg_str)
	{
	char*	copy_str;
	char    tmp_str [OmsC_Log_Max_Entry_Size];
	
	FIN (oms_log_message_add ());

	if (oms_loghandle->num_entries > oms_loghandle->max_num_entries)
		{
		/* If the maximum entries log is already written then FOUT here		*/
		if (oms_loghandle->max_entries_reached == 1 ) 
			FOUT;

		/* Add a message saying the max num entries limit has been reached. */
		strcpy (tmp_str, "\n");
		strcat (tmp_str, "------------------------------------------------------------\n");
		strcat (tmp_str, "There are additional messages but they will not be recorded\n");
		strcat (tmp_str, "because the maximum number of entries limit has been reached.\n");
		strcat (tmp_str, "------------------------------------------------------------\n");
		oms_loghandle->max_entries_reached = 1; 
		}
	else if (oms_loghandle->memory_consumed + strlen (msg_str) + 1 > OmsC_Log_Mem_Limit)
		{
		/* If the maximum memory log is already written then FOUT here		*/
		if (oms_loghandle->max_entries_reached == 1 ) 
			FOUT;

		/* Add a message saying the memory limit has been reached. 			*/
		strcpy (tmp_str, "\n");
		strcat (tmp_str, "------------------------------------------------------------\n");
		strcat (tmp_str, "There are additional messages but they will not be recorded\n");
		strcat (tmp_str, "because the log maximum memory limit has been reached.\n");
		strcat (tmp_str, "------------------------------------------------------------\n");
		oms_loghandle->max_entries_reached = 1; 
		}
	else
		{
		strncpy (tmp_str, msg_str, OmsC_Log_Max_Entry_Size);
		tmp_str [OmsC_Log_Max_Entry_Size - 1] = '\0';
		
		/* Update counters since a new entry is being added. */
		oms_loghandle->memory_consumed += (double) (strlen (tmp_str) + 1);
		oms_loghandle->num_entries++;
		}
	
	copy_str = prg_string_copy (tmp_str);
	op_prg_list_insert (&oms_loghandle->log_list, copy_str, OPC_LISTPOS_TAIL);

	FOUT;
	}

OMSC_EXPORT void
oms_log_message_append_unique (OmsT_Log_Handle oms_loghandle, const char* format, ...)
	{
	int				log_index;
	char*			ith_log;
	char		    tmp_str [OmsC_Log_Max_Entry_Size];
	va_list 		arg_lptr;

	/** Add a record to a summary log message, only if it is not already present.	**/
	FIN (oms_log_message_append_unique ());

	if (oms_loghandle == OPC_NIL)
		FOUT;
	
	if (!oms_loghandle->handle_is_valid)
		FOUT;

	va_start (arg_lptr, format);
	vsnprintf (tmp_str, OmsC_Log_Max_Entry_Size, format, arg_lptr);
	va_end (arg_lptr);

	/* Search list of logs for a duplicate.	**/

	for (log_index = 0; log_index < oms_loghandle->num_entries; log_index++)
		{
		ith_log = (char *) op_prg_list_access (&oms_loghandle->log_list, log_index);
		
		/* If the entry is already present, we don't need to do anything.	*/
		if (strcmp (ith_log, tmp_str) == 0)
			FOUT;
		}
	
	/* We have searched all logs and have not found a match. Add the latest message to the list of logs.	*/
	oms_log_message_add (oms_loghandle, tmp_str);

	FOUT;
	}	


OMSC_EXPORT void 
oms_log_message_append (OmsT_Log_Handle oms_loghandle, const char* format, ...)
	{
	va_list arg_lptr;
	char    tmp_str [OmsC_Log_Max_Entry_Size];
	
	/**	The function appends a an instance of a log  **/
	/**	message to the aggregate log stored in the 	 **/
	/** oms_loghandle.                            	 **/
	FIN (oms_log_message_append (<args>));

	/* Sanity checks. */	
	if (oms_loghandle == OPC_NIL)	 
		FOUT;	
	
	if (!oms_loghandle->handle_is_valid)
		FOUT;
		
	/* Write the message into a temporary string. */
	va_start (arg_lptr, format);
	vsnprintf (tmp_str, OmsC_Log_Max_Entry_Size, format, arg_lptr);
	va_end (arg_lptr);
	
	oms_log_message_add (oms_loghandle, tmp_str);
	
	FOUT;
	}


OMSC_EXPORT void
oms_log_handle_destroy (OmsT_Log_Handle oms_loghandle)
	{
	/* Destroyes the aggregate oms loghandle. */
	FIN (oms_log_handle_destroy (oms_loghandle));

	/* Free the memory used by the fields. */
	op_prg_mem_free (oms_loghandle->header);
	op_prg_mem_free (oms_loghandle->tail);
	
	op_prg_list_free (&oms_loghandle->log_list);

	/* Free the memory used by oms_handle. */
	op_prg_mem_free	(oms_loghandle); 
		 
	FOUT;
	}


static void 
oms_log_dump (void* state_ptr, int PRG_ARG_UNUSED (code))
    {
	OmsT_Log_Handle        oms_loghandle;
	char *                 instances_string;
	char *  			   msg_str;
	int					   i, num_entries;

	/** Dumps the contents of the aggregate log message stored	**/
	/** in oms_loghandle into a single simulation log.          **/ 
    FIN (oms_log_dump (<args>));
	
	/* Get the log handle from the state_ptr. */
	oms_loghandle = (OmsT_Log_Handle) state_ptr;
	
	/* Sanity check. */
	if (oms_loghandle == OPC_NIL)	 
		FOUT;
		
	/* Get the size of the list.	*/
	num_entries = op_prg_list_size (&oms_loghandle->log_list);
		
	/* Write the log message if there are any entries */
	if (num_entries > 0)
		{
		/* Allocate memory for the body message. */
		msg_str = (char *) op_prg_mem_alloc (sizeof (char) * num_entries * OmsC_Log_Max_Entry_Size);
	
		/* Loop through the list and append a string 	  */
		/* representation of the entries to body message. */
		for (i = 0; i < num_entries; i++)
			{
			/* Get the entry at the top of the list.			*/
			instances_string = (char*)
				op_prg_list_remove (&oms_loghandle->log_list, OPC_LISTPOS_HEAD);
			
			strcat (msg_str, instances_string);
		
			/* Free the memory taken by the list entry. */
			op_prg_mem_free (instances_string);
			}
		
		/* Write the full log message. Summary logs do not refer to any */
		/* particular event, time or node.								*/	
		op_prg_log_entry_write_options (oms_loghandle->loghandle,
			OPC_LOG_ENTRY_OPTION_NO_EVENT | OPC_LOG_ENTRY_OPTION_NO_TIME | OPC_LOG_ENTRY_OPTION_NO_NODE,
			"%s\n%s\n%s\n", oms_loghandle->header, msg_str, oms_loghandle->tail);

		op_prg_mem_free (oms_loghandle->header);
		op_prg_mem_free (oms_loghandle->tail);
		op_prg_mem_free (msg_str);
		}
	
	/* Invalidate the handle. */
	oms_loghandle->handle_is_valid = OPC_FALSE;
	oms_loghandle->header = OPC_NIL;
	oms_loghandle->tail = OPC_NIL;
	
    FOUT;
	}


OMSC_EXPORT void 
oms_log_header_message_create (char * message_str, const char* format, ...)
	{
	va_list arg_lptr;
	
	/** Creates a multi-lined header or tail message for the aggregate log.	**/
    FIN (oms_log_header_message_create (<args>));
	
	/* Write the message into the message_str. */
	va_start (arg_lptr, format);
	vsprintf (message_str, format, arg_lptr);
	va_end (arg_lptr);
	
	FOUT;
	}

OMSC_EXPORT void oms_log_handle_severity_set (OmsT_Log_Handle oms_loghandle, PrgT_Log_Severity_Type severity)
	{
	FIN (oms_log_handle_severity_set ());
	op_prg_log_handle_severity_set (&(oms_loghandle->loghandle), severity);
	FOUT;
	}
