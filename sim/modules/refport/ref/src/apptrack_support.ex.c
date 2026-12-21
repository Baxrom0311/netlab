/* PROVENANCE: copied verbatim from the reference installation, OPNET Modeler 14.5 standard
 * model library, ~/opnet_std/std/applications/apptrack_support.ex.c (27680 bytes, 920 lines). Not our work. Used under
 * the permission recorded in sim/CONTRACT.md. The only change is this header.
 */
/*	apptrack_support.ex.c				*/

/****************************************/
/*       copyright (c)  2005-2008  		*/
/*      by OPNET Technologies, Inc.     */
/*       (A Delaware Corporation)       */
/*   7255 Woodmont Av., Suite 250       */
/*     Bethesda, MD 20814, U.S.A.       */
/*         All Rights Reserved.         */
/****************************************/

/* OPNET System definitins												*/
#include	<opnet.h>

#include	<apptrack.h>
#include	<prg_string_hash_funcs.h>


/* Constants */

/* Maximum length of the application tracking directory path */
#define		MAX_STRING_ATTR_LENGTH		1024


/* Global variables */
static Apptrackhandle apptrack_hndl = OPC_NIL;

/* Global variables used for Tracking ODB */
static Boolean ltrace_apptrack_full_active 		= OPC_FALSE;
static Boolean ltrace_apptrack_info_active 		= OPC_FALSE;

/* The number of entities that are using apptrack KPs. */
static int num_apptrack_inst = 0;

/* The hash table we use to keep track of our profile-node information. */

static PrgT_String_Hash_Table* apptrack_hash_table_ptr = OPC_NIL;

/* Local functions which shouldn't be visible outside this module.		*/

static void apptrack_ltrace_activate ();

void 
apptrack_init_core (Boolean from_app_process)
	{
	/** PURPOSE:	This function seeks to obtain and set the application tracking folder.		**/ 
	/**				The static variable for apptrack_hndl is set for use by other apptrack_kps.	**/
	/**				Also, the debug option 	for ltrace is activated. Finally, an interrupt 		**/
	/**				is scheduled for the end of the simulation in order to call upon the 		**/
	/**				op_app_destroy kp. Note that this interrupt is scheduled only if the peak 	**/
	/**				usage report option is DISABLED. (If enabled, this interrupt and KP call is **/
	/**				performed in the oms_bgutil code											**/
	/** REQUIRES:	If from_app_process is set, then the KP is called and an end_sim interrupt	**/
	/**				is scheduled to call apptrack_destroy ().  Otherwise we only increment the	**/
	/**				count of the number of times we expect apptrack_destroy () will be called.	**/
	/** EFFECTS:	value of apptrack_hndl set, conditional end_sim interrupt enabled			**/
	/** RETURNS:	NONE																		**/
	
	char 			apptrack_dir [MAX_STRING_ATTR_LENGTH];
	char			apptrack_base_name [MAX_STRING_ATTR_LENGTH];

	FIN (apptrack_init_core ());

	/* activate the relevant ltrace options for apptrack */
	apptrack_ltrace_activate ();

	/* If from_app_process is false, then we can expect that the caller will be calling	*/
	/* apptrack_destroy () at the end of the run, so keep track of how many calls		*/
	/* we can expect.																	*/
	if (OPC_FALSE == from_app_process)
		{
		num_apptrack_inst++;
		if (ltrace_apptrack_full_active)
			{
			op_prg_odb_print_major("apptrack_init_core (): just incrementing count", OPC_NIL);
			}
		FOUT;
		}

	if (apptrack_hndl != OPC_NIL)
		{
		if (ltrace_apptrack_full_active)
			{
			op_prg_odb_print_major("apptrack_init_core (): already initialized", OPC_NIL);
			}
		FOUT;
		}

	/* Obtain the Global attribute that specifies the directory name for storing*/
	/* all the files relating to application delay tracking 					*/
	/* Call KP to set this value												*/	
	
	if (op_ima_sim_attr_exists ("Application Tracking Directory") == OPC_TRUE)
		{
		op_ima_sim_attr_get_str ("Application Tracking Directory", sizeof (apptrack_dir), apptrack_dir);
		}

	if (0 == strcmp ("<Primary Model Directory>", apptrack_dir))
		{
		if (OPC_FALSE == oms_tan_primary_model_dir_name_get (apptrack_dir))
			{
			/* Disaster strikes.  End the simulation.  */
			op_sim_error (OPC_SIM_ERROR_ABORT, "Can not get the Primary Model Directory", OPC_NIL);
			}
		}

	op_ima_sim_attr_get_str ("net_name", sizeof (apptrack_base_name), apptrack_base_name);

	
	apptrack_hndl = op_apptrack_create (apptrack_dir, apptrack_base_name);

	if (apptrack_hndl != OPC_NIL)
		{
		/* Schedule an interrupt for the end of the simulation to take care of clean up issues */
		op_intrpt_schedule_call (OPC_INTRPT_SCHED_CALL_ENDSIM, 0, apptrack_destroy, OPC_NIL);
		/* And remember that we have done so. */
		num_apptrack_inst++;
		if (ltrace_apptrack_full_active)
			{
			op_prg_odb_print_major("apptrack_init_core (): successful initialization, using",
				apptrack_dir, apptrack_base_name, OPC_NIL);
			}
		}
	else
		{
		if (ltrace_apptrack_full_active)
			{
			op_prg_odb_print_major("apptrack_init_core (): initialization FAILED, using",
				apptrack_dir, apptrack_base_name, OPC_NIL);
			}
		/* Disaster strikes.  End the simulation.  */
		op_sim_error (OPC_SIM_ERROR_ABORT, "Can not initialize application tracking, using",
			apptrack_dir);
		}
	
	FOUT;
	}

Compcode 
apptrack_pk_type_info_get (Packet* pkptr, int* num_types, OpT_uInt32 ** type_array)
	{
	/** PURPOSE:	Given a packet, obtain the number of application 	**/
	/**				types associated with this packet. Also the 		**/
	/**				individual application ids is returned				**/
	/** REQUIRES:	The packet pointer, the number of application 		**/
	/**				types and the associated application_instance_ids	**/
	/** EFFECTS:	NONE												**/
	/** RETURNS:	SUCCESS or FAILURE									**/
	
	Compcode retval = OPC_COMPCODE_FAILURE;

	FIN (apptrack_pk_type_info_get (Packet* pkptr, int* num_types, OpT_uInt32 ** type_array));

	if (apptrack_hndl != OPC_NIL)
		{
		retval = op_apptrack_pk_type_info_get (apptrack_hndl, pkptr, num_types, type_array);
		}
	else
		{
		retval = OPC_COMPCODE_FAILURE;
		}

	if (ltrace_apptrack_full_active)
		{
		char msg0[500];

		if (retval == OPC_COMPCODE_FAILURE)
			{
			if (apptrack_hndl == OPC_NIL)
				{
				sprintf (msg0, "apptrack_pk_type_info_get (pkid = " SIMC_PK_ID_FMT "): apptrack not initialized, so KP not called", op_pk_id (pkptr));
				op_prg_odb_print_major(msg0, "(FAILURE)", OPC_NIL);
				}
			else
				{
				sprintf (msg0, "apptrack_pk_type_info_get (pkid = " SIMC_PK_ID_FMT "): KP FAILED", op_pk_id (pkptr));
				op_prg_odb_print_major(msg0, OPC_NIL);
				}
			}
		else
			{
			sprintf (msg0, "apptrack_pk_type_info_get (pkid = " SIMC_PK_ID_FMT "): KP successful", op_pk_id (pkptr));
			op_prg_odb_print_major(msg0, OPC_NIL);
			}
		}

	FRET (retval);
	}

char*
apptrack_type_name_get (OpT_uInt32 type_code)
	{
	/** PURPOSE:	Given an application id, determine the application name 	**/
	/** REQUIRES:	The application id											**/
	/** EFFECTS:	NONE														**/
	/** RETURNS: 	The application name										**/
	char* retval;

	FIN (apptrack_type_name_get (OpT_uInt32 type_code));

	if (apptrack_hndl != OPC_NIL)
		{
		retval = op_apptrack_type_name_get (apptrack_hndl, type_code);

		if (ltrace_apptrack_full_active)
			{
			if (retval == OPC_NIL)
				{
				op_prg_odb_print_major("apptrack_type_name_get (): KP FAILED", OPC_NIL);
				}
			else
				{
				op_prg_odb_print_major("apptrack_type_name_get (): KP successful", retval, OPC_NIL);
				}
			}
		}
	else
		{
		retval = OPC_NIL;

		if (ltrace_apptrack_full_active)
			{
			op_prg_odb_print_major("apptrack_type_name_get (): apptrack not initialized, so KP not called",
				"(FAILURE)", OPC_NIL);
			}
		}

	FRET (retval);
	}

void
apptrack_destroy (void* PRG_ARG_UNUSED (DUMMY_PTR) , int PRG_ARG_UNUSED (DUMMY_VALUE))
	{
	/** PURPOSE:	calls upon the apptrack_destroy kp in order to finish	**/
	/**				processing any remaining application delay tracking 	**/
	/**				operations. This function is invoked by a end of 		**/
	/**				simulation interrupt									**/
	/** REQUIRES:	NONE													**/		
	/** EFFECTS:	NONE													**/
	/** RETURNS: 	NONE													**/
	Compcode retval;

	FIN (apptrack_destroy ());

	num_apptrack_inst--;

	/* This can be called several times.  Destroy the state only on	*/
	/* the very last call.											*/
	if (num_apptrack_inst == 0 && apptrack_hndl != OPC_NIL)
		{
		/* Clean-up operation */
		retval = op_apptrack_destroy (apptrack_hndl); 

		if (ltrace_apptrack_full_active)
			{
			if (retval == OPC_COMPCODE_FAILURE)
				{
				op_prg_odb_print_major("apptrack_destroy (): KP FAILED", OPC_NIL);
				}
			else
				{
				op_prg_odb_print_major("apptrack_destroy (): KP successful", OPC_NIL);
				}
			}
		}
	
	FOUT;
	}



OpT_Int32
apptrack_app_type_id_get (const char* app_type)
	{
	/** PURPOSE:	Record and store the application_type_id associated with	**/
	/**				all the various types of applications supported within		**/
	/**				the simulation.												**/
	/** REQUIRES:	the application type string.								**/
	/** EFFECTS:	Calls upon the register function to create 	a new 			**/
	/**				application type id.										**/
	/** RETURNS: 	the application_type_id associated with this application	**/
	
	OpT_Int32 app_type_id;
	
	FIN (apptrack_app_type_id_get (const char* app_type));

	if (apptrack_hndl != OPC_NIL)
		{
		app_type_id = op_apptrack_type_register (apptrack_hndl, app_type);
	
		/* print out the debug info */
		if (ltrace_apptrack_full_active)
			{
			char	msg0[500];

			sprintf(msg0, "apptrack_app_type_id_get (): returned %d for app_type \"%s\"",
				app_type_id, app_type);
			op_prg_odb_print_major(msg0, OPC_NIL);
			}
		}
	else
		{
		app_type_id = 0;
		/* print out the debug info */
		if (ltrace_apptrack_full_active)
			{
			char	msg0[500];

			sprintf(msg0, "apptrack_app_type_id_get (): apptrack not initialized, so returned 0 for app_type \"%s\"",
				app_type);
			op_prg_odb_print_major(msg0, "(FAILURE)", OPC_NIL);
			}
		}

	FRET (app_type_id);
	}

OpT_Int32
apptrack_instance_create (const char* app_type, const char* app_name)
	{
	/** PURPOSE:	Create a new application instance at a given node. Obtain 	**/
	/**				application instance id associated with this application 	**/
	/**				type. This allows for the grouping of all applications of 	**/
	/**				the same type												**/
	/** REQUIRES:	the app_type and the app_name of the application			**/
	/** EFFECTS:	calls upon apptrack_app_type_id_get to either return		**/
	/**				a newly created application type id or return an id that 	**/
	/**				previously created and stored.								**/
	/** RETURNS: 	The application instance id associated with	this application**/
	
	OpT_Int32 			app_instance_id;
	OpT_Int32 			app_type_id;
	Objid 				node_objid;
	char 				name[1000];
	
	FIN (apptrack_instance_create (const char* app_type, const char* app_name));
	
	app_type_id = apptrack_app_type_id_get (app_type);
	
	node_objid = op_topo_parent (op_id_self ());

	op_ima_obj_attr_get (node_objid, "name", name);
	
	if (apptrack_hndl != OPC_NIL)
		{
		app_instance_id = op_apptrack_instance_create (apptrack_hndl, node_objid, app_type_id, app_name);
	
		if (ltrace_apptrack_full_active)
			{
			char			msg [1000];
			op_prg_odb_print_major ("apptrack_instance_create ():", OPC_NIL);
			
			sprintf (msg, "Node Name = %s, App Type Id = %d, App Instance Id = %d", 
				name, app_type_id, app_instance_id);
			
			op_prg_odb_print_minor (msg, OPC_NIL);
			}
		}
	else
		{
		app_instance_id = 0;

		if (ltrace_apptrack_full_active)
			{
			char			msg [1000];
			op_prg_odb_print_major ("apptrack_instance_create ():", OPC_NIL);
			
			sprintf (msg, "Node Name = %s, App Type Id = %d", name, app_type_id);
			
			op_prg_odb_print_minor (msg, "Core not initialized so KP not called",
				"returning 0 (FAILURE)", OPC_NIL);
			}
		}

	FRET (app_instance_id);
	}


void 
apptrack_pk_tag (Packet* pkptr, OpT_uInt32 app_instance_id)
	{
	/** PURPOSE:	Tag a packet just before sending it out from the application 	**/	
	/**				The packet will now have the app_delay tag associated with it 	**/
	/**				allowing for various happening times to be recorded 			**/
	/** REQUIRES:	pointer to the packet and the app_instance_id of the packet.	**/
	/** EFFECTS:	NONE															**/
	/** RETURNS: 	NONE															**/	
	
	Compcode retval;
	char msg[1000];

	FIN (apptrack_pk_tag (Packet* pk_ptr, OpT_uInt32 app_instance_id));

	if (apptrack_hndl != OPC_NIL)
		{
		retval = op_apptrack_pk_tag (apptrack_hndl, pkptr, app_instance_id);

		if (ltrace_apptrack_full_active)
			{
			sprintf (msg, "pkid = " SIMC_PK_ID_FMT  ", App Instance Id = %d", op_pk_id (pkptr), app_instance_id);
			if (retval == OPC_COMPCODE_FAILURE)
				{
				op_prg_odb_print_major("apptrack_pk_tag (): KP FAILED", msg, OPC_NIL);
				}
			else
				{
				op_prg_odb_print_major("apptrack_pk_tag (): KP successful", msg, OPC_NIL);
				}
			
			op_prg_odb_print_minor (msg, OPC_NIL);
			}
		}
	else
		{
		/* There is no return value. */

		if (ltrace_apptrack_full_active)
			{
			sprintf (msg, "pkid = " SIMC_PK_ID_FMT  ", App Instance Id = %d", op_pk_id (pkptr), app_instance_id);
			op_prg_odb_print_major("apptrack_pk_tag (): apptrack not initialized so KP not called (FAILURE)",
				msg, OPC_NIL);
			}
		}
	

	FOUT;
	}

void 
apptrack_pk_reception_record (Packet* pkptr)
	{
	/** PURPOSE:	Record the reception of the packet at the application	**/
	/**				layer of the destination.								**/
	/** REQUIRES:	The pointer to the packet								**/
	/** EFFECTS:	NONE.													**/
	/** RETURNS: 	NONE													**/	
	
	Compcode retval;
	char msg0[500];

	FIN (apptrack_pk_reception_record (Packet* pkptr));

	if (apptrack_hndl != OPC_NIL)
		{
		retval = op_apptrack_pk_reception_record (apptrack_hndl, pkptr);

		if (ltrace_apptrack_full_active)
			{
			if (retval == OPC_COMPCODE_FAILURE)
				{
				sprintf (msg0, "apptrack_pk_reception_record (pkid = " SIMC_PK_ID_FMT "): KP FAILED", op_pk_id (pkptr));
				op_prg_odb_print_major(msg0, OPC_NIL);
				}
			else
				{
				sprintf (msg0, "apptrack_pk_reception_record (pkid = " SIMC_PK_ID_FMT "): KP successful", op_pk_id (pkptr));
				op_prg_odb_print_major(msg0, OPC_NIL);
				}
			}
		}
	else
		{
		/* There is no return value. */

		if (ltrace_apptrack_full_active)
			{
			sprintf (msg0, "apptrack_pk_reception_record (pkid = " SIMC_PK_ID_FMT "): apptrack not initialized, so KP not called", op_pk_id (pkptr));
			op_prg_odb_print_major(msg0, "(FAILURE)", OPC_NIL);
			}
		}
	
	FOUT;
	}

void 
apptrack_instance_complete (OpT_uInt32 app_instance_id)
	{
	/** PURPOSE:	To call the apptrack KP torecord the fact that a given 	**/
	/**				transaction is complete.								**/
	/** REQUIRES:	The app_instance_id associated with the application		**/
	/** EFFECTS:	NONE													**/
	/** RETURNS: 	NONE													**/	
	
	Compcode retval;

	FIN (apptrack_instance_complete (OpT_uInt32 app_instance_id));

	if (apptrack_hndl != OPC_NIL)
		{
		retval = op_apptrack_instance_complete (apptrack_hndl, app_instance_id);
		
		if (ltrace_apptrack_full_active)
			{
			if (retval == OPC_COMPCODE_FAILURE)
				{
				op_prg_odb_print_major("apptrack_instance_complete (): KP FAILED", OPC_NIL);
				}
			else
				{
				op_prg_odb_print_major("apptrack_instance_complete (): KP successful", OPC_NIL);
				}
			}
		}
	else
		{
		/* There is no return value. */
		if (ltrace_apptrack_full_active)
			{
			op_prg_odb_print_major("apptrack_instance_complete (): apptrack not initialized, so KP not called",
				"(FAILURE)", OPC_NIL);
			}
		}
		
	FOUT;
	}

void
apptrack_tx_enqueue_flag (Packet* pkptr)
	{
	/** PURPOSE:	Call this kp to tag the packet at the MAC layer itself 	**/
	/** 			This will allow queueing delays at the MAC layer before	**/
	/**				to be captured 											**/
	/** REQUIRES:	the packet pointer										**/
	/** EFFECTS:	NONE													**/
	/** RETURNS: 	NONE													**/

	Compcode retval = OPC_COMPCODE_FAILURE;
	char msg0[500];

	FIN (apptrack_tx_enqueue_flag (Packet* pkptr));
	
	if (apptrack_hndl != OPC_NIL)
		{
		retval = op_apptrack_tx_enqueue_flag (pkptr);

		if (ltrace_apptrack_full_active)
			{
			if (retval == OPC_COMPCODE_FAILURE)
				{
				sprintf (msg0, "apptrack_tx_enqueue_flag (pkid = " SIMC_PK_ID_FMT "): KP FAILED", op_pk_id (pkptr));
				op_prg_odb_print_major(msg0, OPC_NIL);
				}
			else
				{
				sprintf (msg0, "apptrack_tx_enqueue_flag (pkid = " SIMC_PK_ID_FMT "): KP successful", op_pk_id (pkptr));
				op_prg_odb_print_major(msg0, OPC_NIL);
				}
			}	
		}
	else
		{
		/* There is no return value. */

		if (ltrace_apptrack_full_active)
			{
			sprintf (msg0, "apptrack_tx_enqueue_flag (pkid = " SIMC_PK_ID_FMT "): apptrack not initialized, so KP not called", op_pk_id (pkptr));
			op_prg_odb_print_major(msg0, "(FAILURE)", OPC_NIL);
			}
		}
		
	FOUT;
	}

void
apptrack_rx_processing_disable (Objid rx_objid)
	{
	/** PURPOSE:	This function will call the KP to disable the automatic 	**/
	/** 			tagging of packets at the receiver channel. Assumption is 	**/
	/** 			that these packets will be tagged when accepted at the MAC 	**/
	/**				layer														**/
	/** REQUIRES:	The objid of either the receiver or the receiver channel	**/			
	/** EFFECTS:	If recevier object is passed in, all channels for this 		**/
	/**				recevier are disabled										**/	
	/** RETURNS: 	NONE														**/

	Compcode retval = OPC_COMPCODE_FAILURE;
	FIN (apptrack_rx_processing_disable (Objid rx_objid));

	/* activate the relevant ltrace options for apptrack */
	apptrack_ltrace_activate ();
	
	retval = op_apptrack_rx_processing_disable (rx_objid);
	
	if (ltrace_apptrack_full_active)
		{
		char	msg0[50];

		sprintf(msg0, "rx_objid = %d", rx_objid);
		if (retval == OPC_COMPCODE_FAILURE)
			{
			op_prg_odb_print_major("apptrack_rx_processing_disable (): KP FAILED", msg0, OPC_NIL);
			}
		else
			{
			op_prg_odb_print_major("apptrack_rx_processing_disable (): KP successful", msg0, OPC_NIL);
			}
		}		
	
	FOUT;
	}

void 
apptrack_rx_record (Packet* pkptr)
	{
	/** PURPOSE: 	Record the end of an happening when a packet is			**/
	/** 			finally accepted by the MAC layer.						**/
	/** REQUIRES:	The packet pointer of the packet.						**/
	/** EFFECTS:	The happening associated with this packet is recorded.	**/
	/** RETURNS: 	NONE													**/	
	
	Compcode retval = OPC_COMPCODE_FAILURE;
	char msg0[500];

	FIN (apptrack_rx_record (Packet* pkptr));

	if (apptrack_hndl != OPC_NIL)
		{
		retval = op_apptrack_rx_record (apptrack_hndl, pkptr);
	
		if (ltrace_apptrack_full_active)
			{
			if (retval == OPC_COMPCODE_FAILURE)
				{
				sprintf (msg0, "apptrack_rx_record (pkid = " SIMC_PK_ID_FMT "): KP FAILED", op_pk_id (pkptr));
				op_prg_odb_print_major(msg0, OPC_NIL);
				}
			else
				{
				sprintf (msg0, "apptrack_rx_record (pkid = " SIMC_PK_ID_FMT "): KP successful", op_pk_id (pkptr));
				op_prg_odb_print_major(msg0, OPC_NIL);
				}
			}
		}
	else
		{
		/* There is no return value. */
		if (ltrace_apptrack_full_active)
			{
			sprintf (msg0, "apptrack_rx_record (pkid = " SIMC_PK_ID_FMT "): apptrack not initialized, so KP not called", op_pk_id (pkptr));
			op_prg_odb_print_major(msg0, "(FAILURE)", OPC_NIL);
			}
		}
			
	FOUT;
	}



ApptrackT_Profile_Info*
apptrack_profile_attr_parse (Objid app_dly_tracking_objid)
	{
	/** PURPOSE: 	Create an ApptrackT_Profile_Info structure by			**/
	/** 			parsing the compound attribute.							**/
	/** REQUIRES:	Object id of the profile attribute.  We now have		**/
	/**				special values for End Time and for Maximum Samples to	**/
	/**				complicate our processing; -1 means infinite.			**/
	/** EFFECTS:															**/
	/** RETURNS: 	Pointer to the ApptrackT_Profile_Info instance.			**/
	/**				OPC_NIL means the feature is disabled.					**/

	Objid					params_objid;
	int						row_count;
	double					start_time;
	double					end_time;
	int						track_every_nth;
	int						max_applications;
	ApptrackT_Profile_Info*	profile_info_ptr;
	char					msg0[200];
	char					msg1[200];
	char					msg2[200];

	FIN (apptrack_profile_attr_parse (app_dly_tracking_objid));

	/* See if we should be tracing.											*/
	apptrack_ltrace_activate ();

	/* Find how many rows are in the "Application Delay Tracking" compound object. */
	row_count = op_topo_child_count (app_dly_tracking_objid, OPC_OBJTYPE_GENERIC);

	if (row_count == 0)
		{
		if (ltrace_apptrack_info_active)
			{
			op_prg_odb_print_major("apptrack_profile_attr_parse (): no rows (disabled)", OPC_NIL);
			}
		FRET (OPC_NIL);
		}
	/* Get the parameters objid 											*/
	params_objid = op_topo_child (app_dly_tracking_objid, OPC_OBJTYPE_GENERIC, 0);

	/* Now get the four parameters.											*/
	op_ima_obj_attr_get (params_objid, "Start Time", &start_time);
	op_ima_obj_attr_get (params_objid, "End Time", &end_time);
	op_ima_obj_attr_get (params_objid, "Sample Every N Applications", &track_every_nth);
	op_ima_obj_attr_get (params_objid, "Maximum Samples", &max_applications);

	if (ltrace_apptrack_info_active)
		{
		op_prg_odb_print_major("apptrack_profile_attr_parse (): ", OPC_NIL);
		sprintf(msg0, "%d rows were found", row_count);
		sprintf(msg1, "Start Time = %f, End Time = %f", start_time, end_time);
		sprintf(msg2, "Sample every %d applications, and do no more than %d",
			track_every_nth, max_applications);
		op_prg_odb_print_minor(msg0, msg1, msg2, OPC_NIL);
		}

	/* If max_applications is -1, this means infinite, so replace with INT_MAX. */
	if (max_applications == -1)
		{
		max_applications = INT_MAX;
		}

	/* If end_time is -1.0, this means End-of-Simulation		*/
	if (end_time == -1.0)
		{
		op_ima_sim_attr_get (OPC_IMA_DOUBLE, "duration", &end_time);
		}

	/* There are no special values for track_every_nth, but don't allow screwy	*/
	/* values to upset us here.													*/
	if (track_every_nth <= 0)
		{
		track_every_nth = 1;
		}

	/* If feature is disabled, simply return OPC_NIL. */
	if ((max_applications <= 0) || (start_time >= end_time))
		{
		if (ltrace_apptrack_info_active)
			{
			op_prg_odb_print_minor("Application Delay Tracking is disabled", OPC_NIL);
			}
		FRET (OPC_NIL);
		}

	profile_info_ptr = (ApptrackT_Profile_Info *) prg_mem_alloc ( sizeof (ApptrackT_Profile_Info));
	if (profile_info_ptr != OPC_NIL)
		{
		profile_info_ptr->start_time = start_time;
		profile_info_ptr->end_time = end_time;
		profile_info_ptr->track_every_nth = track_every_nth;
		profile_info_ptr->max_applications = max_applications;
		profile_info_ptr->current_application_count = 0;
		profile_info_ptr->num_applications_instrumented = 0;
		}
	else
		{
		if (ltrace_apptrack_info_active)
			op_prg_odb_print_minor("prg_mem_alloc () failed", OPC_NIL);
		}

	FRET (profile_info_ptr);
	} /* End of apptrack_profile_attr_parse () */

Boolean
apptrack_new_application_start (ApptrackT_Profile_Info* profile_info_ptr)
	{
	/** PURPOSE: 	Called at start of an application to decide whether		**/
	/** 			to track the transations.								**/
	/** REQUIRES:	Pointer to the ApptrackT_Profile_Info instance.	  Note	**/
	/**				that the special values for End Time and for Maximum	**/
	/**				Samples	have already been transformed.					**/
	/** EFFECTS:	Updates the state.										**/
	/** RETURNS: 	True if we track this application's transactions.		**/

	double					now;
	Boolean					retval;
	char					msg0[200];
	char					msg1[200];
	char					msg2[200];

	FIN (apptrack_new_application_start (profile_info_ptr));

	/* First make sure we weren't passed a nil pointer.						*/
	/* and we haven't done the limit.										*/
	if (profile_info_ptr == OPC_NIL ||
		profile_info_ptr->num_applications_instrumented >= profile_info_ptr->max_applications)
		{
		if (ltrace_apptrack_info_active)
			{
			if (profile_info_ptr == OPC_NIL)
				{
				op_prg_odb_print_major("apptrack_new_application_start (): feature is disabled", OPC_NIL);
				}
			else
				{
				sprintf(msg0, "apptrack_new_application_start (): max apps (%d) reached", 
					profile_info_ptr->max_applications);
				op_prg_odb_print_major(msg0, OPC_NIL);
				}
			}
		retval = OPC_FALSE;
		}
	else
		{
		/* Now see if we are in the right sim time window.					*/
		now = op_sim_time ();

		if (ltrace_apptrack_info_active)
			{
			sprintf(msg0, "apptrack_new_application_start (): time interval is (%f to %f)", 
				profile_info_ptr->start_time, profile_info_ptr->end_time);
			sprintf(msg1, "app count is %d, doing every %d apps", 
				profile_info_ptr->current_application_count, profile_info_ptr->track_every_nth);
			sprintf(msg2, "instrumented %d so far, limit is %d", 
				profile_info_ptr->num_applications_instrumented, profile_info_ptr->max_applications);
			op_prg_odb_print_major(msg0, msg1, msg2, OPC_NIL);
			}

		if (now < profile_info_ptr->start_time || now > profile_info_ptr->end_time)
			{
			retval = OPC_FALSE;
			}

		/* This application is elgible to be tracked, so we can start incrementing the count.	*/
		/* This is in order that we will track the very first instance which is elgible.		*/
		else if ((profile_info_ptr->current_application_count++ % profile_info_ptr->track_every_nth) == 0)
			{
			profile_info_ptr->num_applications_instrumented++;
			retval = OPC_TRUE;
			}
		else
			retval = OPC_FALSE;
		}
		
	if (ltrace_apptrack_info_active)
		{
		sprintf(msg0, "returning %s", retval == OPC_TRUE ? "TRUE" : "FALSE");
		op_prg_odb_print_minor(msg0, OPC_NIL);
		}
	FRET (retval);
	} /* End of apptrack_new_application_start () */


Compcode
apptrack_profile_info_insert (const char* profile_name, Objid node_objid,
	ApptrackT_Profile_Info* profile_info_ptr)
	{
	/** PURPOSE: 	To insert the tracking info in a globally accessible	**/
	/** 			hash table.												**/
	/** REQUIRES:	Name of the profile, object id of the application		**/
	/**				process, the ApptrackT_Profile_Info instance.			**/
	/** EFFECTS:	Inserts profile in the hash table.						**/
	/** RETURNS: 	Completion code.										**/

	char			key_str[512];

	FIN (apptrack_profile_info_insert (profile_name, node_objid, profile_info_ptr));

	/* If no hash table currently exists, create one.						*/
	if (apptrack_hash_table_ptr == OPC_NIL)
		{
		apptrack_hash_table_ptr = prg_string_hash_table_create (100, 20);
		}

	/* If it still doesn't exist, something is seriously wrong.				*/
	if (apptrack_hash_table_ptr == OPC_NIL)
		FRET (OPC_COMPCODE_FAILURE);

	/* Create the key.														*/
	sprintf(key_str, "%d/%s", node_objid, profile_name);

	prg_string_hash_table_item_insert (apptrack_hash_table_ptr, key_str,
		profile_info_ptr, OPC_NIL);

	FRET (OPC_COMPCODE_FAILURE);
	} /* End of apptrack_profile_info_insert () */


ApptrackT_Profile_Info*
apptrack_profile_info_access (const char* profile_name, Objid node_objid)
	{
	/** PURPOSE: 	Retrieve the tracking info from a globally accessible	**/
	/** 			hash table.												**/
	/** REQUIRES:	Name of the profile, object id of the application		**/
	/**				manager process.										**/
	/** EFFECTS:															**/
	/** RETURNS: 	Pointer to the ApptrackT_Profile_Info instance, if		**/
	/**				found, otherwise OPC_NIL, which means the feature is	**/
	/**				not used for this particular profile-node.				**/

	char			key_str[512];

	FIN (apptrack_profile_info_access (profile_name, node_objid));

	/* If no hash table currently exists, just return nil.					*/
	if (apptrack_hash_table_ptr == OPC_NIL)
		FRET (OPC_NIL);

	/* Create the key.														*/
	sprintf(key_str, "%d/%s", node_objid, profile_name);

	FRET ((ApptrackT_Profile_Info *)prg_string_hash_table_item_get (apptrack_hash_table_ptr, key_str));

	} /* End of apptrack_profile_info_access () */



/*** ltrace related debugging functions ***/
static void 
apptrack_ltrace_activate ()
	{
	/** PURPOSE:	Activate the ltrace option "apptrack_full"				**/
	/** REQUIRES:	NONE													**/
	/** EFFECTS:	the static Boolean variable ltrace_apptrack_full_active **/
	/** RETURNS: 	NONE													**/	
	
	/* This function activates the relevant ltraces */
	/* that the user may have set 					*/
	FIN (apptrack_ltrace_activate ());
	
	/* Set complete debug information */
	ltrace_apptrack_full_active = op_prg_odb_ltrace_active ("apptrack_full");
	ltrace_apptrack_info_active = op_prg_odb_ltrace_active ("apptrack_info");
	
	FOUT;
	} /* End of apptrack_ltrace_activate () */



