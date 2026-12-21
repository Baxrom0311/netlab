/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/utilities/oms/oms_ot_support.ex.c (21422 bytes, 647 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/** Model Suite support package to  **/
/** write Object Table (OT).     	**/

/****************************************/
/*		Copyright (c) 1987-2008		*/
/*      by OPNET Technologies, Inc.		*/
/*       (A Delaware Corporation)      	*/
/*    7255 Woodmont Av., Suite 250     	*/
/*     Bethesda, MD 20814, U.S.A.       */
/*       All Rights Reserved.          	*/
/****************************************/


/** Include directives.			**/
#include <opnet.h>
#include <oms_tan.h>
#include <string.h>
#include <oma_ot.h>
#include <oms_ot_support.h>	
#include <oms_sim_attr_cache.h>
	
/* ---- Local Functions ------ */
#if defined (__cplusplus)
extern "C" {
#endif

/* This function sets the flag that OT file is required by other*/
/* clients at EOS & this API should not forcibly close the file	*/
static Boolean			eos_scheduled 					= OPC_FALSE;
static OmaT_Ot_Writer* 	ot_writer_ptr 					= OPC_NIL;
static int				ot_file_open_scheduled_counter 	= 0;

static int				oms_sim_time_compare_proc (const void*, const void*);
	
#if defined (__cplusplus)
} /* end of 'extern "C" {' */
#endif

/* ---- Externally Callable Procedures ---- */
OmaT_Ot_Writer*
Oms_Ot_File_Open ()
	{
	char*					ot_net_name					= OPC_NIL;
	const char*				ot_run_name					= OPC_NIL;
	static Boolean			end_of_sim_call_scheduled 	= OPC_FALSE;
	static Boolean			file_already_open			= OPC_FALSE;
	
	/* This function returns the OT wrotre pointer. If the writer has	*/
	/* already been created then it returnns the existing writer else	*/
	/* it create a new writer and return it 							*/
	/* Note: For every call to this function there should be a call		*/
	/* to the "file close" function "Oms_Ot_File_Close ()"				*/

	/* Ideally client of this API should call Oms_Ot_File_Open just		*/
	/* once, to open the file and then do Oms_Ot_File_Get, to get the 	*/
	/* handle to the file. So the sequence will be as follows:			*/
	/* 1. Oms_Ot_File_Open: Open the file								*/
	/* 2. Oms_Ot_File_Get: Get the file.								*/
	/* 3. Write into the file											*/
	/* 4. Oms_Ot_File_Get: Get the file.								*/
	/* 5. Write into the file											*/
	/* :																*/
	/* End. Oms_Ot_File_Close: Close the file							*/
	
	FIN (Oms_Ot_File_Open (void));

	/* Increment the OT file Close scheduled counter					*/
	/* As whenever user of this API calls this "file open" function		*/
	/* user will call "file close" function	 							*/
	Oms_Ot_File_Open_Count_Increment ();
		
	/* If OT writer already exist then return that						*/
	if (ot_writer_ptr != OPC_NIL)
		FRET (ot_writer_ptr);
	
	/* Make sure that the file was not open before.						*/
	if (file_already_open == OPC_TRUE)
		{
		/* Write the trace message										*/							
		if (op_prg_odb_ltrace_active ("oms_ot") == OPC_TRUE)
			op_prg_odb_print_major ("Trying to open an OT file that is already closed",
										OPC_NIL);
		
		/* If we reach here then this means that output file was once	*/
		/* opened earlier and then closed later. During the simulation	*/
		/* this is the second time that this same file is being open	*/
		/* Do not allow this and just return Nil here, so that 			*/
		/* the calling function will not be able to write into this		*/
		/* "already closed" file.										*/
		FRET (OPC_NIL);
		}
		
	/* Set the flag that the file is open now							*/
	file_already_open = OPC_TRUE;
	
	/* Get the simulation name <project name>.<scenario name>			*/
	ot_net_name = Oms_Sim_Attr_Net_Name_Get ();

	/* If the name of the file could not be obtained then return nil	*/
	if (ot_net_name == OPC_NIL)
		FRET (OPC_NIL);
	
	/* Get project-scenario-DES-# to construct OT file name.			*/	
	ot_run_name = Oms_Sim_Attr_Run_Name_Get ();

	if (ot_run_name == OPC_NIL)
		FRET (OPC_NIL);

	/* If OT file name is available then open it						*/
	ot_writer_ptr = Oma_Ot_Writer_Open (ot_run_name);
	
	/* Write the trace message										*/							
	if (op_prg_odb_ltrace_active ("oms_ot") == OPC_TRUE)
		op_prg_odb_print_major ("Opening the OT file", OPC_NIL);

	/* Set the network model name in the OT writer						*/
	Oma_Ot_Writer_Network_Model_Name_Set (ot_writer_ptr, ot_net_name);

	/* Destroy reference to network name */
	op_prg_mem_free (ot_net_name);
	
	/* If call to close the file is not scheduled yet then, schedule	*/
	/* the call to close the file										*/
	if (end_of_sim_call_scheduled == OPC_FALSE)
		{
		/* Schedule the call to close the file							*/
		op_intrpt_schedule_call (OPC_INTRPT_SCHED_CALL_ENDSIM, 0, Oms_Ot_File_Close_Eos, OPC_NIL);
		
		/* Set the flag to true											*/
		end_of_sim_call_scheduled = OPC_TRUE;
		
		/* Increment the OT file Close scheduled counter				*/
		Oms_Ot_File_Open_Count_Increment ();
		}
	
	FRET (ot_writer_ptr);
	}

OmaT_Ot_Writer*
Oms_Ot_File_Get ()
	{
	/* This function returns the OT writer pointer.						*/
	FIN (Oms_Ot_File_Get (void));

	FRET (ot_writer_ptr);
	}
	
void
Oms_Ot_File_Init ()
	{
	static Boolean		file_initialized = OPC_FALSE;
	
	/* This function initialize the OT file and flush all the results	*/
	/* from previous run.												*/
	FIN (Oms_Ot_File_Init (void));

	/* If file already initialize then return							*/
	if (file_initialized == OPC_TRUE)
		FOUT;
	
	/* Set the falg that file is intialized now							*/
	file_initialized = OPC_TRUE;
	
	/* Write the trace message											*/							
	if (op_prg_odb_ltrace_active ("oms_ot") == OPC_TRUE)
		op_prg_odb_print_major ("Initializing the OT file", OPC_NIL);

	/* Open the Ot file													*/	
	Oms_Ot_File_Open ();

	/* Decrement the OT file Close scheduled counter					*/
	/* As this call to file open was just to initialize the file. No	*/
	/* code will be explicitly closing the file for this open			*/
	Oms_Ot_File_Open_Count_Decrement ();
	
	FOUT;
	}

void
Oms_Ot_File_Close_Eos (void* PRG_ARG_UNUSED(data_ptr), int PRG_ARG_UNUSED(code))
	{
	Boolean			close_file 	= OPC_FALSE;
	double			present_time = 0.0;
 	double			sim_duration = 0.0;
	char			msg_str [256];
	
	/* This function is a cover function to Oms_Ot_Writer_Close		*/
	/* in oms_ot.ex.c and is called at end of simulation to close	*/
	/* the OT file, it is same as Oms_Ot_File_Close, but checks		*/	
	/* if the End-Of-Sim occured before the actual simulation time	*/
	/* i.e. due to some abort or due to user clicked on "Stop Run"	*/
	/* button. If that is the case then this function forcibly 		*/
	/* close the OT file, and do not consider counters				*/
	FIN (Oms_Ot_File_Close_Eos ());
	
	if (op_prg_odb_ltrace_active ("oms_ot"))
		op_prg_odb_print_major ("Executing Oms_Ot_File_Close_Eos", OPC_NIL);
	
	/* Get the simulation time configured							*/
	sim_duration = Oms_Sim_Attr_Duration_Get ();
	
	/* Get the present simulation time								*/
	present_time = op_sim_time ();
	
	/* If present simulation time is less then the sim duration		*/
	/* then we know that this end of sim interrupt has occured 		*/
	/* forcibly, at this point do not consider the remaining		*/
	/* counters and just close the OT file							*/
	/* Also make sure that no other end-of-sim (eos) are scheduled	*/
	/* If yes then do not forcibly close the file as other clients 	*/
	/* might still have to write to this OT file					*/
	if ((present_time < sim_duration) &&
		(eos_scheduled 	== OPC_FALSE))
		{
		/* Write the trace message									*/							
		if (op_prg_odb_ltrace_active ("oms_ot") == OPC_TRUE)
			op_prg_odb_print_major ("Oms_Ot_File_Close_Eos: Closing the OT file before actual simulation end time", OPC_NIL);
	
		/* If OT writer exist then close the Writer and the ot file	*/
		/* Close the writer and set its pointer as nil				*/
		Oma_Ot_Writer_Close (ot_writer_ptr);
		ot_writer_ptr = OPC_NIL;
		FOUT;
		}
			
	/* If OT writer exist then close the Writer and the ot file		*/
	if (ot_writer_ptr == OPC_NIL)
		FOUT;
		
	/* Decrement the OT file Close scheduled counter				*/
	close_file = Oms_Ot_File_Open_Count_Decrement ();
	
	/* If the counter is more then 0 then do not close the file		*/
	/* yet and exit here. As this means that there are more tables	*/
	/* to be written before the file should be closed				*/	
	if (close_file == OPC_FALSE)
		{
		/* Write the trace message										*/							
		if (op_prg_odb_ltrace_active ("oms_ot") == OPC_TRUE)
			{
			sprintf (msg_str, "Oms_Ot_File_Close_Eos: Not Closing the OT file as open counter = %d", ot_file_open_scheduled_counter);
			op_prg_odb_print_major (msg_str, OPC_NIL);
			}
		FOUT;
		}
	
	/* Write the trace message										*/							
	if (op_prg_odb_ltrace_active ("oms_ot") == OPC_TRUE)
		op_prg_odb_print_major ("Oms_Ot_File_Close_Eos: Closing the OT file", OPC_NIL);
		
	/* If OT writer exist then close the Writer and the ot file		*/
	/* Close the writer and set its pointer as nil					*/
	Oma_Ot_Writer_Close (ot_writer_ptr);
	ot_writer_ptr = OPC_NIL;
	
	FOUT;
	}
	
void
Oms_Ot_File_Close ()
	{
	Boolean			close_file = OPC_FALSE;
	char			msg_str [256];
	
	/* This function is a cover function to Oms_Ot_Writer_Close		*/
	/* in oms_ot.ex.c and is called at end of simulation to close	*/
	/* the OT file													*/	
	FIN (Oms_Ot_File_Close ());
	
	/* If OT writer exist then close the Writer and the ot file		*/
	if (ot_writer_ptr == OPC_NIL)
		FOUT;
	
	/* Decrement the OT file Close scheduled counter				*/
	close_file = Oms_Ot_File_Open_Count_Decrement ();
	
	/* If the counter is more then 0 then do not close the file		*/
	/* yet and exit here. As this means that there are more tables	*/
	/* to be written before the file should be closed				*/	
	if (close_file == OPC_FALSE)
		{
		/* Write the trace message										*/							
		if (op_prg_odb_ltrace_active ("oms_ot") == OPC_TRUE)
			{
			sprintf (msg_str, "Oms_Ot_File_Close : Not Closing the OT file as open counter = %d", ot_file_open_scheduled_counter);
			op_prg_odb_print_major (msg_str, OPC_NIL);
			}
		FOUT;
		}
	
	/* Write the trace message										*/							
	if (op_prg_odb_ltrace_active ("oms_ot") == OPC_TRUE)
		op_prg_odb_print_major ("Oms_Ot_File_Close : Closing the OT file", OPC_NIL);
		
	/* If OT writer exist then close the Writer and the ot file		*/
	/* Close the writer and set its pointer as nil					*/
	Oma_Ot_Writer_Close (ot_writer_ptr);
	ot_writer_ptr = OPC_NIL;
	
	FOUT;
	}

List*
Oms_Ot_Table_Export_Time_Get (Objid node_id, const char* table_name)
	{
	Objid						table_export_objid;
	Objid						compound_objid;
	Boolean						table_print_status;
	Objid						time_spec_objid;
	int							i_th_spec, print_count;
	double						print_time;
	double*						print_time_ptr;
	List*						export_time_lptr 	= OPC_NIL;
	double						sim_duration		= 0.0;
	
	/* This function parse the Table export times configured for		*/
	/* the specified table												*/
	FIN (Oms_Ot_Table_Export_Times_Get (<args>));
	
	/* Make sure that this node has the requested table export option	*/ 
	if (op_ima_obj_attr_exists (node_id, table_name) == OPC_FALSE)
		FRET (OPC_NIL);
	
	/* Check the attribute for specifying table print					*/
	/* option and parse through the attribute hierarchy.				*/
	op_ima_obj_attr_get (node_id, table_name, &table_export_objid);
	compound_objid = op_topo_child (table_export_objid, OPC_OBJTYPE_GENERIC, 0);
	op_ima_obj_attr_get (compound_objid, "Status", &table_print_status);
	
	/* If Export status is disabled then exit here						*/
	if (table_print_status == OPC_FALSE)
		FRET (OPC_NIL);
	
	/* Table printing is enabled. Determine the							*/
	/* times at which this needs to be printed.							*/
	op_ima_obj_attr_get (compound_objid, "Export Time(s) Specification", &time_spec_objid);
	print_count = op_topo_child_count (time_spec_objid, OPC_OBJTYPE_GENERIC);
	
	/* Export times have not been specified								*/
	if (print_count <= 0)
		FRET (OPC_NIL);
	
	/* Get the simulation time configured								*/
	op_ima_sim_attr_get (OPC_IMA_DOUBLE, "duration", &sim_duration);
		
	/* Create a list to store the times at which table					*/
	/* needs to be exported.											*/
	export_time_lptr = op_prg_list_create ();
					
	/* Loop through the specified entries and fill in the list			*/
	for (i_th_spec = 0; i_th_spec < print_count; i_th_spec++)
		{
		/* Obtain the i_th time specified.								*/
		compound_objid = op_topo_child (time_spec_objid, OPC_OBJTYPE_GENERIC, i_th_spec);
		op_ima_obj_attr_get (compound_objid, "Time", &print_time);
		
		/* If the time configured for export is more the simulation		*/
		/* duration then do not use that time							*/
		if (print_time > sim_duration)
			continue;
		
		/* If the simulation time is -1 then it menas that this is		*/
		/* for end of simulation export									*/
		if (print_time == -1.0)
			print_time = OPC_DBL_INFINITY;
				
		/* Insert it in a sorted list of times at which the				*/
		/* common route will be printed into a log message.				*/
		print_time_ptr = (double *) op_prg_mem_alloc (sizeof (double));
		*print_time_ptr = print_time;
		op_prg_list_insert_sorted (export_time_lptr, print_time_ptr, oms_sim_time_compare_proc);
		}
	
	FRET (export_time_lptr)
	}

void
Oms_Ot_Table_Export_Time_Eos_Add (List* export_time_lptr)
	{
	double				*print_time_ptr;

	/** Add End of Sim to the of export times if it is not already		**/
	/** present.														**/

	FIN (Oms_Ot_Table_Export_Time_Eos_Add (export_time_lptr));

	/* Check if the list already contains a entry for End of sim.		*/
	if (op_prg_list_size (export_time_lptr) > 0)
		{
		/* The list has at least one entry. The end of sim entry, if it	*/
		/* exists will be at the end of the list.						*/
		print_time_ptr = (double*) op_prg_list_access (export_time_lptr, OPC_LISTPOS_TAIL);

		/* Is this entry End of Sim.									*/
		if (OPC_DBL_INFINITY == *print_time_ptr)
			{
			/* End of sim already exists in the list. Return.			*/
			FOUT;
			}
		}

	/* We need to append a new entry to the list.						*/
	print_time_ptr = (double*) op_prg_mem_alloc (sizeof (double));
	*print_time_ptr = OPC_DBL_INFINITY;
	op_prg_list_insert (export_time_lptr, print_time_ptr, OPC_LISTPOS_TAIL);

	/* Return.															*/
	FOUT;
	}

void
Oms_Ot_Export_Intrpt_Schedule (List* export_time_lptr, OmsT_Table_Export_Proc table_export_proc)
	{
	double*						print_time_ptr;
	int							intrpt_code 	= 0;
	int							list_size 		= 0;
	char						msg_str [256];
	
	/* This function schedules a call for the table export procedure	*/
	/* passed by the calling process									*/
	FIN (Oms_Ot_Export_Intrpt_Schedule (<args>));
	
	/* Check for the validity of the List								*/
	if (export_time_lptr == OPC_NIL)
		FOUT;

	/* Get the export times list size									*/
	list_size		= op_prg_list_size (export_time_lptr);

	if (list_size == 0)
		FOUT;
	
	/* Remove the top element from this list ....						*/
	print_time_ptr 	= (double *) op_prg_list_remove (export_time_lptr, OPC_LISTPOS_HEAD);
	
	/* This time is configured for end of sim table export				*/
	if (*print_time_ptr == OPC_DBL_INFINITY)
		{
		/* Set the time to be end of sim								*/
		*print_time_ptr = OPC_INTRPT_SCHED_CALL_ENDSIM;
		
		/* Call the function to set a flag that end-of-sim (eos)		*/
		/* has been scheduled											*/
		Oms_Ot_EndSim_Close ();
		
		/* Write the trace message										*/							
		if (op_prg_odb_ltrace_active ("oms_ot") == OPC_TRUE)
			op_prg_odb_print_major ("Oms_Ot_Export_Intrpt_Schedule : Scheduling next export at = End-Of-Sim", OPC_NIL);
		}
	else
		{
		/* Write the trace message										*/							
		if (op_prg_odb_ltrace_active ("oms_ot") == OPC_TRUE)
			{
			sprintf (msg_str, "Oms_Ot_Export_Intrpt_Schedule : Scheduling next export at = %f", *print_time_ptr);
			op_prg_odb_print_major (msg_str, OPC_NIL);
			}
		}
		
	/* ... and schedule the next export table event.					*/
	op_intrpt_schedule_call (*print_time_ptr, intrpt_code, table_export_proc, OPC_NIL);
	
	/* Free the memory that was allocated for the time					*/
	op_prg_mem_free (print_time_ptr);
	
	FOUT;
	}

/* ---- Internally Callable Procedures ---- */
static int
oms_sim_time_compare_proc (const void* time_ptr1, const void* time_ptr2)
	{
	double* 	time_a_ptr;
	double* 	time_b_ptr;
    /** Performs comparison between the two input arguments to provide		**/
	/** information necessary for sorting the lists maintained for keeping	**/
	/** common route table print times in a time-ordered manner. Compares	**/
	/** the following three conditions to determine the location of the		**/
	/** elements w.r.t. each other: 1) element should be placed closer to	**/
	/** the headof the list, 2) closer to the tail, or 3) no-op if the two	**/
	/** elements are equal.													**/
	FIN (oms_sim_time_compare_proc (time_a_ptr, time_b_ptr));
	
	time_a_ptr = (double*) time_ptr1;
	time_b_ptr = (double*) time_ptr2;
		
	if (*time_a_ptr < *time_b_ptr)
		{
		/* Pointer a should be included closer to the head of the list. */
		FRET (1);
		}

	else if (*time_a_ptr > *time_b_ptr)
		{
		/* Pointer b should be included closer to the head of the list. */
		FRET (-1);
		}

	else 
		{
		FRET (0);
		}
	}

OmaT_Ot_Template*
Oms_Ot_Template_Create_Options (const char* columns_name_array [], int array_size, int options)
	{
	OmaT_Ot_Template*		ot_template_ptr = OPC_NIL;
	OmaT_Ot_Value_Type  	value_type;
    int						array_index 		= 0;
	
	/* This function creates a new template for the OT file and		*/
	/* add all the columns to the template depending on list of		*/
	/* the columns name passed										*/
	FIN (Oms_Ot_Template_Create_Options (<args>));
	
	/* Check the validity of the writer								*/
	if ((ot_writer_ptr == OPC_NIL) ||
		(array_size <= 0))
		FRET (OPC_NIL);
	
	/* Create a new template for this table							*/
	ot_template_ptr = Oma_Ot_Writer_Template_Add (ot_writer_ptr);
	
	/* At present value type will always be string					*/
	/* This is done for proper left allignment of all the values	*/
	/* even doubles or intergers									*/
	value_type = OmaC_Ot_Value_Type_String;
		
	/* Loop through all the column names and create the columns		*/
	/* in this template												*/
	for (array_index = 0; array_index < array_size; array_index++)
		{
		/* Create the next column in this table						*/
		Oma_Ot_Template_Column_Add (ot_template_ptr,
			columns_name_array [array_index], columns_name_array [array_index], "%s", value_type, options);
		}
		
	FRET (ot_template_ptr);
	}

OmaT_Ot_Template*
Oms_Ot_Template_Create_Core (const char* columns_tag_array [], const char* columns_title_array [], int array_size)
	{
	OmaT_Ot_Template*		ot_template_ptr = OPC_NIL;
	int                  	options			= 0;
	OmaT_Ot_Value_Type  	value_type;
    int						array_index 		= 0;
	
	/* This function creates a new template for the OT file and		*/
	/* add all the columns to the template depending on list of		*/
	/* the columns name passed										*/
	FIN (Oms_Ot_Template_Create_Core (<args>));
	
	/* Check the validity of the writer								*/
	if ((ot_writer_ptr == OPC_NIL) ||
		(array_size <= 0))
		FRET (OPC_NIL);
	
	/* Create a new template for this table							*/
	ot_template_ptr = Oma_Ot_Writer_Template_Add (ot_writer_ptr);
	
	/* Set the options value										*/
	options = OMAC_OT_TABLE_TEMPLATE_OPT_MULTIPLE_VALUES_PER_CELL;
		
	/* At present value type will always be string					*/
	/* This is done for proper left allignment of all the values	*/
	/* even doubles or intergers									*/
	value_type = OmaC_Ot_Value_Type_String;
		
	/* Loop through all the column names and create the columns		*/
	/* in this template												*/
	for (array_index = 0; array_index < array_size; array_index++)
		{
		/* Create the next column in this table						*/
		Oma_Ot_Template_Column_Add (ot_template_ptr,
			columns_tag_array [array_index], columns_title_array [array_index], "%s", value_type, options);
		}
		
	FRET (ot_template_ptr);
	}

void
Oms_Ot_File_Open_Count_Increment ()
	{
	char			msg_str [256];
	
	FIN (Oms_Ot_File_Open_Count_Increment ());
	
	/* Increment the OT file Open counter							*/
	ot_file_open_scheduled_counter++;
	
	/* Write the trace message										*/							
	if (op_prg_odb_ltrace_active ("oms_ot") == OPC_TRUE)
		{
		sprintf (msg_str, "Incrementing counter from %d->%d", (ot_file_open_scheduled_counter - 1), ot_file_open_scheduled_counter);
		op_prg_odb_print_major (msg_str, OPC_NIL);
		}
	
	FOUT;
	}

Boolean
Oms_Ot_File_Open_Count_Decrement ()
	{
	char			msg_str [256];
	Boolean 		ret_val = OPC_FALSE;
	
	FIN (Oms_Ot_File_Open_Count_Decrement ());
	
	/* Increment the OT file Open counter							*/
	ot_file_open_scheduled_counter--;
	
	/* Write the trace message										*/							
	if (op_prg_odb_ltrace_active ("oms_ot") == OPC_TRUE)
		{
		sprintf (msg_str, "Decrementing counter from %d->%d", (ot_file_open_scheduled_counter + 1), ot_file_open_scheduled_counter);
		op_prg_odb_print_major (msg_str, OPC_NIL);
		}
	
	/* If the couter has reached 0 then return True					*/
	if (ot_file_open_scheduled_counter <= 0)
		ret_val = OPC_TRUE;
	else
		ret_val = OPC_FALSE;
		
	FRET (ret_val);
	}

void
Oms_Ot_EndSim_Close ()
	{
	/* This functions is called when trhe client of this API		*/
	/* schedules a call to write into the OT tables at End-Of-Sim	*/
	/* This function sets the flag that OT file is required by other*/
	/* clients at EOS & this API should not forcibly close the file	*/
	FIN (Oms_Ot_EndSim_Close ());

	/* Set the eos_scheduled flag to TRUE							*/
	eos_scheduled = OPC_TRUE;
		
	/* Write the trace message										*/							
	if (op_prg_odb_ltrace_active ("oms_ot") == OPC_TRUE)
		op_prg_odb_print_major ("End-Of-Sim table write call scheduled by the client.", OPC_NIL);
		
	FOUT;
	}
